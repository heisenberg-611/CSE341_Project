; ============================================================================
; Feature 3 (Member 2): Real-Time Typing and Error Detection
; ============================================================================
; Public Entry Point:
;   RUN_TYPING_SESSION
;
; Responsibilities:
; - Display TARGET_TEXT to the user (with built-in sample fallback if empty)
; - Capture keystrokes in real time and record start/end time (INT 21H AH=2CH)
; - Compare typed characters against TARGET_TEXT
; - Detect incorrect, missing, and extra characters with immediate feedback
; - Store results in TYPED_TEXT, TYPED_LEN, CORRECT_CNT, ERROR_CNT, ELAPSED_SEC
;   (plus detailed counts WRONG_CNT, MISS_CNT, EXTRA_CNT, ELAPSED_CS)
;
; Rendering (100% Native BIOS INT 10h — instant & guaranteed visible in emu8086):
; - Uses INT 10h AH=02h / AH=09h / AH=13h (AL=00h) so emu8086's Screen window
;   updates immediately on every keystroke with minimal emulated instructions
;   (no stale/invisible 0B800h direct-memory writes).
; - Uses blocking INT 16h/00h (zero idle CPU spin).
; - Caches TP_FB_LEN & TP_FB_STATE to skip redundant feedback redraws and
;   clear only trailing leftover characters.
;
; NOTE: All data/constants live in shared_data.inc (no .DATA/.CODE switches).
;       All internal labels and helper PROCs use the TP_ prefix.
; ============================================================================

; ----------------------------------------------------------------------------
; RUN_TYPING_SESSION - Interactive real-time typing session
; IN:  TARGET_TEXT, TARGET_LEN (if 0, offers built-in sample text)
; OUT: TYPED_TEXT, TYPED_LEN, CORRECT_CNT, WRONG_CNT, MISS_CNT, EXTRA_CNT,
;      ERROR_CNT, ELAPSED_SEC, ELAPSED_CS, TP_ABORTED
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
RUN_TYPING_SESSION PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    ; Reset all session outputs and UI cache
    MOV WORD PTR TYPED_LEN, 0
    MOV WORD PTR CORRECT_CNT, 0
    MOV WORD PTR WRONG_CNT, 0
    MOV WORD PTR MISS_CNT, 0
    MOV WORD PTR EXTRA_CNT, 0
    MOV WORD PTR ERROR_CNT, 0
    MOV WORD PTR ELAPSED_SEC, 0
    MOV WORD PTR ELAPSED_CS, 0
    MOV BYTE PTR TP_STARTED, 0
    MOV BYTE PTR TP_ABORTED, 0
    MOV BYTE PTR TP_LAST_SEC, 0FFH
    MOV WORD PTR TP_FB_LEN, 0
    MOV BYTE PTR TP_FB_STATE, 0
    MOV BYTE PTR TP_PEND_STAT, 0
    MOV BYTE PTR TP_PEND_FB, 0
    MOV BYTE PTR TP_PEND_EXP, 0
    MOV BYTE PTR TP_PEND_GOT, 0

    ; Check whether a target string was loaded (Features 1 & 2)
    CMP WORD PTR TARGET_LEN, 0
    JNE TP_HAVE_TARGET

    LEA DX, TP_MSG_NO_TGT
    MOV AH, 09H
    INT 21H

    MOV AH, 00H
    INT 16H
    CMP AL, 'S'
    JE TP_USE_SAMPLE
    CMP AL, 's'
    JE TP_USE_SAMPLE
    JMP TP_EXIT

TP_USE_SAMPLE:
    CALL TP_LOAD_SAMPLE

TP_HAVE_TARGET:
    ; Clamp TARGET_LEN to TP_MAX_LEN (255) to prevent buffer overflow
    CMP WORD PTR TARGET_LEN, TP_MAX_LEN
    JBE TP_TGT_OK
    MOV WORD PTR TARGET_LEN, TP_MAX_LEN
TP_TGT_OK:

    ; Fast clear TYPED_TEXT buffer (256 bytes = 128 words)
    PUSH ES
    MOV AX, DS
    MOV ES, AX
    CLD
    LEA DI, TYPED_TEXT
    XOR AX, AX
    MOV CX, 128
    REP STOSW
    POP ES

    ; Enter clean 80x25 16-color text mode once and show normal underline cursor
    MOV AX, 0003H
    INT 10H
    MOV AH, 01H
    MOV CH, 06H
    MOV CL, 07H
    INT 10H

    ; Draw static layout, target text, status bar, and initial feedback
    CALL TP_DRAW_SCREEN
    CALL TP_MOVE_INPUT_CURSOR

; --- Main Real-Time Typing Loop (drains 0/16 keyboard buffer rapidly) ---
TP_MAIN_LOOP:
    MOV AH, 00H
    INT 16H

    ; Ignore extended/special keys (arrows, function keys, etc.)
    CMP AL, 00H
    JE TP_MAIN_LOOP

    ; Esc -> cancel session
    CMP AL, 1BH
    JNE TP_CHK_ENTER
    JMP TP_HANDLE_ESC

TP_CHK_ENTER:
    ; Enter -> finish session and evaluate missing chars
    CMP AL, 0DH
    JNE TP_CHK_BKSP
    JMP TP_HANDLE_ENTER

TP_CHK_BKSP:
    ; Backspace -> remove last typed char
    CMP AL, 08H
    JNE TP_CHK_PRINT
    JMP TP_HANDLE_BKSP

TP_CHK_PRINT:
    ; Accept printable ASCII (' ' .. '~') only
    CMP AL, 20H
    JB TP_MAIN_LOOP
    CMP AL, 7EH
    JA TP_MAIN_LOOP

    ; Guard against buffer full (255 chars)
    MOV SI, TYPED_LEN
    CMP SI, TP_MAX_LEN
    JB TP_ACCEPT_CHAR
    MOV BYTE PTR TP_PEND_FB, 4  ; Pending: Full
    CALL TP_FLUSH_FEEDBACK
    JMP TP_MAIN_LOOP

TP_ACCEPT_CHAR:
    ; Start timer on the very first printable character
    CMP BYTE PTR TP_STARTED, 1
    JE TP_TIMER_ON
    CALL TP_START_TIMER
    MOV BYTE PTR TP_STARTED, 1
TP_TIMER_ON:

    ; Save typed character (preserve AL in BL)
    MOV BL, AL
    MOV TYPED_TEXT[SI], BL

    ; Check if beyond TARGET_LEN (extra character)
    CMP SI, TARGET_LEN
    JB TP_COMPARE_CHAR

    ; --- EXTRA CHARACTER ---
    INC WORD PTR EXTRA_CNT
    MOV AX, SI
    MOV DH, TP_INPUT_ROW
    CALL TP_CALC_POS
    MOV AL, BL
    MOV AH, TP_ATTR_EXT_BG
    CALL TP_PUT_CELL

    MOV BYTE PTR TP_PEND_FB, 2  ; Pending: Extra
    MOV AL, 3                   ; Stat changed: Extra
    JMP TP_AFTER_CHAR

TP_COMPARE_CHAR:
    MOV BH, TARGET_TEXT[SI]
    CMP BL, BH
    JE TP_CHAR_MATCH

    ; --- INCORRECT (MISMATCHED) CHARACTER ---
    INC WORD PTR WRONG_CNT

    MOV AX, SI
    MOV CL, TP_ATTR_ERR_BG
    CALL TP_DRAW_PAIR_CELLS

    MOV TP_PEND_EXP, BH
    MOV TP_PEND_GOT, BL
    MOV BYTE PTR TP_PEND_FB, 6  ; Pending: Mismatch
    MOV AL, 2                   ; Stat changed: Wrong
    JMP TP_AFTER_CHAR

TP_CHAR_MATCH:
    ; --- CORRECT CHARACTER ---
    INC WORD PTR CORRECT_CNT

    MOV AX, SI
    MOV CL, TP_ATTR_GOOD
    CALL TP_DRAW_PAIR_CELLS

    ; If exact end of target reached, prompt to press Enter
    MOV AX, TYPED_LEN
    INC AX
    CMP AX, TARGET_LEN
    JNE TP_FEEDBACK_OK
    MOV BYTE PTR TP_PEND_FB, 5  ; Pending: EndHit
    MOV AL, 1                   ; Stat changed: OK
    JMP TP_AFTER_CHAR

TP_FEEDBACK_OK:
    MOV BYTE PTR TP_PEND_FB, 1  ; Pending: OK!
    MOV AL, 1                   ; Stat changed: OK

TP_AFTER_CHAR:
    INC WORD PTR TYPED_LEN

TP_AFTER_EDIT:
    ; Coalesce status/feedback/clock redraws when more keys wait in 0/16 buffer
    CMP BYTE PTR TP_PEND_STAT, 0FFH
    JE TP_AE_PEEK
    MOV TP_PEND_STAT, AL
TP_AE_PEEK:
    MOV AH, 01H
    INT 16H
    JZ TP_FLUSH_UI
    MOV BYTE PTR TP_PEND_STAT, 0FFH
    JMP TP_MAIN_LOOP

TP_FLUSH_UI:
    CMP BYTE PTR TP_PEND_STAT, 0FFH
    JE TP_FLUSH_ALL_STAT
    MOV AL, TP_PEND_STAT
    CALL TP_UPDATE_STAT_ONE
    JMP TP_FLUSH_REST
TP_FLUSH_ALL_STAT:
    CALL TP_UPDATE_STATUS
TP_FLUSH_REST:
    MOV BYTE PTR TP_PEND_STAT, 0
    CALL TP_FLUSH_FEEDBACK
    CALL TP_TICK_CLOCK
    CALL TP_MOVE_INPUT_CURSOR
    JMP TP_MAIN_LOOP

; --- Backspace Handler ---
TP_HANDLE_BKSP:
    MOV SI, TYPED_LEN
    TEST SI, SI
    JNZ TP_DO_BKSP
    JMP TP_MAIN_LOOP

TP_DO_BKSP:
    DEC SI
    MOV TYPED_LEN, SI

    ; Undo running counter for removed position (track changed stat in CL)
    CMP SI, TARGET_LEN
    JB TP_BKSP_IN_TGT
    XOR CL, CL
    TEST WORD PTR EXTRA_CNT, 0FFFFH
    JNZ TP_BKSP_DEC_EX
    JMP TP_BKSP_CLEAR
TP_BKSP_DEC_EX:
    DEC WORD PTR EXTRA_CNT
    MOV CL, 3
    JMP TP_BKSP_CLEAR

TP_BKSP_IN_TGT:
    MOV AL, TYPED_TEXT[SI]
    CMP AL, TARGET_TEXT[SI]
    JNE TP_BKSP_WAS_WRONG
    XOR CL, CL
    TEST WORD PTR CORRECT_CNT, 0FFFFH
    JZ TP_BKSP_RESTORE_TGT
    DEC WORD PTR CORRECT_CNT
    MOV CL, 1
    JMP TP_BKSP_RESTORE_TGT

TP_BKSP_WAS_WRONG:
    XOR CL, CL
    TEST WORD PTR WRONG_CNT, 0FFFFH
    JZ TP_BKSP_RESTORE_TGT
    DEC WORD PTR WRONG_CNT
    MOV CL, 2

TP_BKSP_RESTORE_TGT:
    MOV AX, SI
    MOV DH, TP_TARGET_ROW
    CALL TP_CALC_POS
    MOV AL, TARGET_TEXT[SI]
    CALL TP_SANITIZE_CH
    MOV AH, TP_ATTR_NORMAL
    CALL TP_PUT_CELL

TP_BKSP_CLEAR:
    MOV BYTE PTR TYPED_TEXT[SI], 0
    MOV AX, SI
    MOV DH, TP_INPUT_ROW
    CALL TP_CALC_POS
    MOV AL, ' '
    MOV AH, TP_ATTR_NORMAL
    CALL TP_PUT_CELL

    MOV BYTE PTR TP_PEND_FB, 3  ; Pending: BkSp
    MOV AL, CL
    JMP TP_AFTER_EDIT

; --- Enter Handler (Complete Session) ---
TP_HANDLE_ENTER:
    CMP BYTE PTR TP_STARTED, 1
    JNE TP_ENTER_NO_TIME
    CALL TP_CALC_ELAPSED
TP_ENTER_NO_TIME:
    CALL TP_RECOUNT_ALL
    CALL TP_HIGHLIGHT_MISSING
    CALL TP_UPDATE_STATUS

    MOV DH, 19
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_CYAN
    MOV CX, 63
    LEA SI, TP_MSG_DONE
    CALL TP_PUT_STR_N

    MOV DH, 19
    MOV DL, 65
    CALL TP_SET_CURSOR
    MOV AH, 00H
    INT 16H
    JMP TP_EXIT

; --- Esc Handler (Cancel Session) ---
TP_HANDLE_ESC:
    MOV BYTE PTR TP_ABORTED, 1
    MOV WORD PTR TYPED_LEN, 0
    MOV WORD PTR CORRECT_CNT, 0
    MOV WORD PTR WRONG_CNT, 0
    MOV WORD PTR EXTRA_CNT, 0
    MOV AX, TARGET_LEN
    MOV MISS_CNT, AX
    MOV ERROR_CNT, AX
    MOV WORD PTR ELAPSED_SEC, 0
    MOV WORD PTR ELAPSED_CS, 0

    CALL TP_UPDATE_STATUS

    MOV DH, 19
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_WARN
    MOV CX, 47
    LEA SI, TP_MSG_CANCEL
    CALL TP_PUT_STR_N

    MOV DH, 19
    MOV DL, 49
    CALL TP_SET_CURSOR
    MOV AH, 00H
    INT 16H

TP_EXIT:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
RUN_TYPING_SESSION ENDP

; ----------------------------------------------------------------------------
; TP_LOAD_SAMPLE - Copy built-in sample sentence into TARGET_TEXT
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_LOAD_SAMPLE PROC
    PUSH ES
    PUSH AX
    PUSH CX
    PUSH SI
    PUSH DI

    MOV AX, DS
    MOV ES, AX
    CLD
    LEA SI, TP_SAMPLE_TEXT
    LEA DI, TARGET_TEXT
    MOV CX, TP_SAMPLE_LEN
    REP MOVSB

    MOV BYTE PTR [DI], 0
    MOV WORD PTR TARGET_LEN, TP_SAMPLE_LEN

    POP DI
    POP SI
    POP CX
    POP AX
    POP ES
    RET
TP_LOAD_SAMPLE ENDP

; ----------------------------------------------------------------------------
; TP_DRAW_PAIR_CELLS - Update target & input cell via native BIOS INT 10h
; IN:  AX = char index (0..254), BH = target char, BL = typed char, CL = attr
; NOTE: Preserves all registers. Avoids parenthesized EQU math for emu8086.
; ----------------------------------------------------------------------------
TP_DRAW_PAIR_CELLS PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    ; Compute row_off (0..3) and col (2..77) from index AX
    XOR DH, DH
    CALL TP_CALC_POS            ; DH = row_off, DL = col

    ; Save base (row_off, col) and (target, typed)
    PUSH DX
    PUSH BX

    ; Draw target character at row (TP_TARGET_ROW + row_off)
    ADD DH, TP_TARGET_ROW
    MOV AL, BH
    CALL TP_SANITIZE_CH
    MOV AH, CL
    CALL TP_PUT_CELL

    ; Restore base (row_off, col) and (target, typed)
    POP BX
    POP DX

    ; Draw typed character at row (TP_INPUT_ROW + row_off)
    ADD DH, TP_INPUT_ROW
    MOV AL, BL
    CALL TP_SANITIZE_CH
    MOV AH, CL
    CALL TP_PUT_CELL

    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_DRAW_PAIR_CELLS ENDP

; ----------------------------------------------------------------------------
; TP_DRAW_SCREEN - Draw static UI frame, target text, status & feedback rows
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_DRAW_SCREEN PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    ; Header bar on row 0 (2 BIOS calls total)
    MOV DH, 0
    MOV AH, TP_ATTR_HEADER
    CALL TP_CLEAR_ROW
    MOV DH, 0
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_HEADER
    LEA SI, TP_MSG_HDR
    CALL TP_DRAW_STR_AT

    ; Help line on row 1
    MOV DH, 1
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_NORMAL
    LEA SI, TP_MSG_HELP
    CALL TP_DRAW_STR_AT

    ; Top separator on row 2
    MOV DH, 2
    MOV AH, TP_ATTR_DIM
    CALL TP_DRAW_SEP_ROW

    ; Target label on row 3
    MOV DH, 3
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_CYAN
    LEA SI, TP_MSG_TGT_LBL
    CALL TP_DRAW_STR_AT

    ; Target text in chunks of <= 76 chars via INT 10h/13h (1 call for sample!)
    MOV AX, TARGET_LEN
    LEA SI, TARGET_TEXT
    MOV DH, TP_TARGET_ROW
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_NORMAL
TP_DS_TGT_LOOP:
    TEST AX, AX
    JZ TP_DS_NO_TGT
    MOV CX, TP_LINE_WIDTH
    CMP AX, CX
    JAE TP_DS_TGT_PUT
    MOV CX, AX
TP_DS_TGT_PUT:
    CALL TP_PUT_STR_N
    ADD SI, CX
    SUB AX, CX
    INC DH
    JMP TP_DS_TGT_LOOP

TP_DS_NO_TGT:
    ; Input label on row 9
    MOV DH, 9
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_CYAN
    LEA SI, TP_MSG_IN_LBL
    CALL TP_DRAW_STR_AT

    ; Bottom separator on row 15
    MOV DH, 15
    MOV AH, TP_ATTR_DIM
    CALL TP_DRAW_SEP_ROW

    ; Status line labels on row 16
    MOV DH, TP_STATUS_ROW
    MOV DL, 2
    MOV BL, TP_ATTR_CYAN
    LEA SI, TP_MSG_S_TYPED
    CALL TP_DRAW_STR_AT

    MOV DH, TP_STATUS_ROW
    MOV DL, 11
    MOV AL, '/'
    MOV AH, TP_ATTR_DIM
    CALL TP_PUT_CELL

    MOV DH, TP_STATUS_ROW
    MOV DL, 17
    MOV BL, TP_ATTR_GOOD
    LEA SI, TP_MSG_S_OK
    CALL TP_DRAW_STR_AT

    MOV DH, TP_STATUS_ROW
    MOV DL, 25
    MOV BL, TP_ATTR_BAD
    LEA SI, TP_MSG_S_WRONG
    CALL TP_DRAW_STR_AT

    MOV DH, TP_STATUS_ROW
    MOV DL, 36
    MOV BL, TP_ATTR_WARN
    LEA SI, TP_MSG_S_EXTRA
    CALL TP_DRAW_STR_AT

    MOV DH, TP_STATUS_ROW
    MOV DL, 47
    MOV BL, TP_ATTR_WARN
    LEA SI, TP_MSG_S_MISS
    CALL TP_DRAW_STR_AT

    MOV DH, TP_STATUS_ROW
    MOV DL, 58
    MOV BL, TP_ATTR_CYAN
    LEA SI, TP_MSG_S_TIME
    CALL TP_DRAW_STR_AT

    MOV DH, TP_STATUS_ROW
    MOV DL, 66
    MOV AL, 's'
    MOV AH, TP_ATTR_NORMAL
    CALL TP_PUT_CELL

    ; Initial status numbers
    CALL TP_UPDATE_STATUS

    ; Initial feedback message (45 chars)
    MOV AH, TP_ATTR_WARN
    MOV BL, 0
    MOV CX, 45
    LEA SI, TP_MSG_READY
    CALL TP_SHOW_FEEDBACK_N

    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_DRAW_SCREEN ENDP

; ----------------------------------------------------------------------------
; TP_UPDATE_STATUS - Refresh all numeric counters on TP_STATUS_ROW
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_UPDATE_STATUS PROC
    PUSH AX
    PUSH BX
    PUSH DX

    MOV DH, TP_STATUS_ROW

    MOV AX, TYPED_LEN
    MOV DL, 8
    MOV BL, TP_ATTR_NORMAL
    CALL TP_PUT_UINT3

    MOV AX, TARGET_LEN
    MOV DL, 12
    MOV BL, TP_ATTR_NORMAL
    CALL TP_PUT_UINT3

    MOV AX, CORRECT_CNT
    MOV DL, 20
    MOV BL, TP_ATTR_GOOD
    CALL TP_PUT_UINT3

    MOV AX, WRONG_CNT
    MOV DL, 31
    MOV BL, TP_ATTR_BAD
    CALL TP_PUT_UINT3

    MOV AX, EXTRA_CNT
    MOV DL, 42
    MOV BL, TP_ATTR_WARN
    CALL TP_PUT_UINT3

    MOV AX, MISS_CNT
    MOV DL, 52
    MOV BL, TP_ATTR_WARN
    CALL TP_PUT_UINT3

    MOV AX, ELAPSED_SEC
    MOV DL, 63
    MOV BL, TP_ATTR_NORMAL
    CALL TP_PUT_UINT3

    POP DX
    POP BX
    POP AX
    RET
TP_UPDATE_STATUS ENDP

; ----------------------------------------------------------------------------
; TP_UPDATE_STAT_ONE - Fast update of TYPED_LEN + one changed counter
; IN:  AL = 0 (Typed only), 1 (OK), 2 (Wrong), 3 (Extra)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_UPDATE_STAT_ONE PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    MOV CH, AL
    MOV DH, TP_STATUS_ROW

    MOV AX, TYPED_LEN
    MOV DL, 8
    MOV BL, TP_ATTR_NORMAL
    CALL TP_PUT_UINT3

    CMP CH, 1
    JE TP_USO_OK
    CMP CH, 2
    JE TP_USO_WRONG
    CMP CH, 3
    JE TP_USO_EXTRA
    JMP TP_USO_DONE

TP_USO_OK:
    MOV AX, CORRECT_CNT
    MOV DL, 20
    MOV BL, TP_ATTR_GOOD
    CALL TP_PUT_UINT3
    JMP TP_USO_DONE

TP_USO_WRONG:
    MOV AX, WRONG_CNT
    MOV DL, 31
    MOV BL, TP_ATTR_BAD
    CALL TP_PUT_UINT3
    JMP TP_USO_DONE

TP_USO_EXTRA:
    MOV AX, EXTRA_CNT
    MOV DL, 42
    MOV BL, TP_ATTR_WARN
    CALL TP_PUT_UINT3

TP_USO_DONE:
    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_UPDATE_STAT_ONE ENDP

; ----------------------------------------------------------------------------
; TP_SHOW_FEEDBACK_N - Draw feedback message via INT 10h/13h; skip if cached
; IN:  DS:SI -> string, CX = exact length, AH = attr, BL = cache ID (0=none)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_SHOW_FEEDBACK_N PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    TEST BL, BL
    JZ TP_SF_DRAW
    CMP BL, TP_FB_STATE
    JE TP_SF_DONE

TP_SF_DRAW:
    MOV TP_FB_STATE, BL

    MOV DH, TP_FEEDBACK_ROW
    MOV DL, TP_MARGIN_COL
    MOV BL, AH                  ; Attr for TP_PUT_STR_N
    CALL TP_PUT_STR_N

    CALL TP_PAD_FB_TAIL

TP_SF_DONE:
    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_SHOW_FEEDBACK_N ENDP

; ----------------------------------------------------------------------------
; TP_FLUSH_FEEDBACK - Render pending feedback mode with 1 INT 10h/13h call
; IN:  TP_PEND_FB (1..5 static, 6 mismatch), TP_PEND_EXP, TP_PEND_GOT
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_FLUSH_FEEDBACK PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH SI

    MOV AL, TP_PEND_FB
    CMP AL, 1
    JNE TP_FFB_C2
    JMP TP_FFB_OK
TP_FFB_C2:
    CMP AL, 2
    JNE TP_FFB_C3
    JMP TP_FFB_EXTRA
TP_FFB_C3:
    CMP AL, 3
    JNE TP_FFB_C4
    JMP TP_FFB_BKSP
TP_FFB_C4:
    CMP AL, 4
    JNE TP_FFB_C5
    JMP TP_FFB_FULL
TP_FFB_C5:
    CMP AL, 5
    JNE TP_FFB_C6
    JMP TP_FFB_END
TP_FFB_C6:
    CMP AL, 6
    JNE TP_FFB_SKIP
    JMP TP_FFB_MIS
TP_FFB_SKIP:
    JMP TP_FFB_DONE

TP_FFB_OK:
    MOV AH, TP_ATTR_GOOD
    MOV BL, 1
    MOV CX, 3
    LEA SI, TP_MSG_OK
    CALL TP_SHOW_FEEDBACK_N
    JMP TP_FFB_DONE

TP_FFB_EXTRA:
    MOV AH, TP_ATTR_WARN
    MOV BL, 2
    MOV CX, 61
    LEA SI, TP_MSG_EXTRA
    CALL TP_SHOW_FEEDBACK_N
    JMP TP_FFB_DONE

TP_FFB_BKSP:
    MOV AH, TP_ATTR_NORMAL
    MOV BL, 3
    MOV CX, 18
    LEA SI, TP_MSG_BKSP
    CALL TP_SHOW_FEEDBACK_N
    JMP TP_FFB_DONE

TP_FFB_FULL:
    MOV AH, TP_ATTR_WARN
    MOV BL, 4
    MOV CX, 58
    LEA SI, TP_MSG_FULL
    CALL TP_SHOW_FEEDBACK_N
    JMP TP_FFB_DONE

TP_FFB_END:
    MOV AH, TP_ATTR_GOOD
    MOV BL, 5
    MOV CX, 45
    LEA SI, TP_MSG_END_HIT
    CALL TP_SHOW_FEEDBACK_N
    JMP TP_FFB_DONE

TP_FFB_MIS:
    MOV AL, TP_PEND_EXP
    MOV AH, TP_PEND_GOT
    CALL TP_SHOW_MISMATCH

TP_FFB_DONE:
    POP SI
    POP CX
    POP BX
    POP AX
    RET
TP_FLUSH_FEEDBACK ENDP

; ----------------------------------------------------------------------------
; TP_SHOW_MISMATCH - Build "Mistake! Expected 'X', got 'Y'" in TP_FB_BUF and
;                    emit in ONE single INT 10h/13h call (replaces 11 calls!)
; IN:  AL = expected char, AH = typed char
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_SHOW_MISMATCH PROC
    PUSH ES
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    MOV BX, AX                  ; BL = expected, BH = typed
    MOV BYTE PTR TP_FB_STATE, 0

    MOV AX, DS
    MOV ES, AX
    CLD
    LEA DI, TP_FB_BUF

    ; "Mistake! Expected '" (19)
    LEA SI, TP_MSG_EXP
    MOV CX, 19
    REP MOVSB

    ; Expected char (or "<SPC>")
    CMP BL, ' '
    JNE TP_SM_EXP_CH
    LEA SI, TP_MSG_SPC_TOK
    MOV CX, 5
    REP MOVSB
    JMP TP_SM_MID
TP_SM_EXP_CH:
    MOV AL, BL
    CALL TP_SANITIZE_CH
    STOSB

TP_SM_MID:
    ; "', got '" (8)
    LEA SI, TP_MSG_GOT
    MOV CX, 8
    REP MOVSB

    ; Typed char (or "<SPC>")
    CMP BH, ' '
    JNE TP_SM_GOT_CH
    LEA SI, TP_MSG_SPC_TOK
    MOV CX, 5
    REP MOVSB
    JMP TP_SM_END
TP_SM_GOT_CH:
    MOV AL, BH
    CALL TP_SANITIZE_CH
    STOSB

TP_SM_END:
    ; "'" (1)
    MOV AL, 27H
    STOSB

    ; new_len = DI - OFFSET TP_FB_BUF
    MOV DX, DI
    LEA AX, TP_FB_BUF
    SUB DX, AX                  ; DX = new_len

    ; Pad trailing spaces inside TP_FB_BUF up to old TP_FB_LEN (<= 76)
    MOV CX, DX                  ; CX = draw_len (at least new_len)
    CMP CX, TP_FB_LEN
    JAE TP_SM_DRAW
    MOV AX, TP_FB_LEN
    CMP AX, 76
    JBE TP_SM_PAD_OK
    MOV AX, 76
TP_SM_PAD_OK:
    MOV BX, AX                  ; BX = min(old_len, 76)
    SUB AX, CX                  ; AX = trailing spaces to append
    PUSH CX
    MOV CX, AX
    MOV AL, ' '
    REP STOSB
    POP CX
    MOV CX, BX                  ; draw_len = min(old_len, 76)

TP_SM_DRAW:
    MOV TP_FB_LEN, DX           ; Save real text length

    MOV DH, TP_FEEDBACK_ROW
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_BAD
    LEA SI, TP_FB_BUF
    CALL TP_PUT_STR_N

    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    POP ES
    RET
TP_SHOW_MISMATCH ENDP

; ----------------------------------------------------------------------------
; TP_PAD_FB_TAIL - Blank only leftover chars past new feedback length CX
; IN:  CX = new feedback length
; OUT: Updates TP_FB_LEN = CX
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_PAD_FB_TAIL PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    CMP CX, TP_FB_LEN
    JAE TP_PF_SAVE

    MOV AX, TP_FB_LEN
    SUB AX, CX                  ; AX = trailing spaces to erase
    MOV DH, TP_FEEDBACK_ROW
    MOV DL, TP_MARGIN_COL
    ADD DL, CL
    CALL TP_SET_CURSOR

    MOV CX, AX
    MOV AH, 09H
    MOV AL, ' '
    XOR BH, BH
    MOV BL, TP_ATTR_NORMAL
    INT 10H

TP_PF_SAVE:
    POP DX
    POP CX
    MOV TP_FB_LEN, CX
    POP BX
    POP AX
    RET
TP_PAD_FB_TAIL ENDP

; ----------------------------------------------------------------------------
; TP_START_TIMER - Snapshot system time into TP_START_* via INT 21h / AH=2Ch
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_START_TIMER PROC
    PUSH AX
    PUSH CX
    PUSH DX

    MOV AH, 2CH
    INT 21H
    MOV TP_START_HR, CH
    MOV TP_START_MIN, CL
    MOV TP_START_SEC, DH
    MOV TP_START_CS, DL
    MOV TP_LAST_SEC, DH

    POP DX
    POP CX
    POP AX
    RET
TP_START_TIMER ENDP

; ----------------------------------------------------------------------------
; TP_TICK_CLOCK - Update only the 3-digit seconds counter when second changes
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_TICK_CLOCK PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    MOV AH, 2CH
    INT 21H
    CMP DH, TP_LAST_SEC
    JE TP_TC_DONE
    MOV TP_LAST_SEC, DH

    CALL TP_CALC_ELAPSED

    MOV AX, ELAPSED_SEC
    MOV DH, TP_STATUS_ROW
    MOV DL, 63
    MOV BL, TP_ATTR_NORMAL
    CALL TP_PUT_UINT3

TP_TC_DONE:
    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_TICK_CLOCK ENDP

; ----------------------------------------------------------------------------
; TP_CALC_ELAPSED - Compute elapsed seconds & centiseconds since TP_START_*
; OUT: ELAPSED_SEC (0..65535), ELAPSED_CS (0..99)
; NOTE: Midnight-safe; preserves all registers.
; ----------------------------------------------------------------------------
TP_CALC_ELAPSED PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    MOV AH, 2CH
    INT 21H

    ; Centiseconds diff: dl - TP_START_CS
    XOR AX, AX
    MOV AL, DL
    XOR BX, BX
    MOV BL, TP_START_CS
    SUB AX, BX
    XOR DI, DI
    JNS TP_CE_CS_OK
    ADD AX, 100
    MOV DI, 1
TP_CE_CS_OK:
    MOV ELAPSED_CS, AX

    ; Seconds diff: dh - TP_START_SEC - borrow
    XOR AX, AX
    MOV AL, DH
    XOR BX, BX
    MOV BL, TP_START_SEC
    SUB AX, BX
    SUB AX, DI
    XOR DI, DI
    JNS TP_CE_SEC_OK
    ADD AX, 60
    MOV DI, 1
TP_CE_SEC_OK:
    PUSH AX                     ; Save sec_diff on stack

    ; Minutes diff: cl - TP_START_MIN - borrow
    XOR AX, AX
    MOV AL, CL
    XOR BX, BX
    MOV BL, TP_START_MIN
    SUB AX, BX
    SUB AX, DI
    XOR DI, DI
    JNS TP_CE_MIN_OK
    ADD AX, 60
    MOV DI, 1
TP_CE_MIN_OK:
    MOV SI, AX                  ; SI = min_diff

    ; Hours diff: ch - TP_START_HR - borrow (midnight wrap +24)
    XOR AX, AX
    MOV AL, CH
    XOR BX, BX
    MOV BL, TP_START_HR
    SUB AX, BX
    SUB AX, DI
    JNS TP_CE_HR_OK
    ADD AX, 24
TP_CE_HR_OK:

    ; Clamp if >= 18 hours to avoid 16-bit overflow (17*3600 + 59*60 + 59 = 64799)
    CMP AX, 18
    JB TP_CE_COMBINE
    POP AX                      ; Balance stack
    MOV WORD PTR ELAPSED_SEC, 0FFFFH
    MOV WORD PTR ELAPSED_CS, 99
    JMP TP_CE_DONE

TP_CE_COMBINE:
    MOV BX, 3600
    MUL BX
    MOV BX, AX

    MOV AX, SI
    MOV CX, 60
    MUL CX
    ADD BX, AX

    POP AX
    ADD BX, AX
    MOV ELAPSED_SEC, BX

TP_CE_DONE:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_CALC_ELAPSED ENDP

; ----------------------------------------------------------------------------
; TP_RECOUNT_ALL - Authoritative pass comparing TARGET_TEXT vs TYPED_TEXT
; OUT: CORRECT_CNT, WRONG_CNT, MISS_CNT, EXTRA_CNT, ERROR_CNT
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_RECOUNT_ALL PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    XOR AX, AX
    XOR BX, BX

    MOV CX, TARGET_LEN
    CMP CX, TYPED_LEN
    JBE TP_RC_MIN_OK
    MOV CX, TYPED_LEN
TP_RC_MIN_OK:
    XOR SI, SI
    JCXZ TP_RC_OVERLAP_DONE
TP_RC_LOOP:
    MOV DL, TYPED_TEXT[SI]
    CMP DL, TARGET_TEXT[SI]
    JNE TP_RC_BAD
    INC AX
    JMP TP_RC_NEXT
TP_RC_BAD:
    INC BX
TP_RC_NEXT:
    INC SI
    LOOP TP_RC_LOOP

TP_RC_OVERLAP_DONE:
    MOV CORRECT_CNT, AX
    MOV WRONG_CNT, BX

    MOV AX, TARGET_LEN
    MOV CX, TYPED_LEN
    CMP CX, AX
    JB TP_RC_HAS_MISS
    JA TP_RC_HAS_EXTRA

    MOV WORD PTR MISS_CNT, 0
    MOV WORD PTR EXTRA_CNT, 0
    JMP TP_RC_SUM

TP_RC_HAS_MISS:
    SUB AX, CX
    MOV MISS_CNT, AX
    MOV WORD PTR EXTRA_CNT, 0
    JMP TP_RC_SUM

TP_RC_HAS_EXTRA:
    SUB CX, AX
    MOV EXTRA_CNT, CX
    MOV WORD PTR MISS_CNT, 0

TP_RC_SUM:
    MOV AX, WRONG_CNT
    ADD AX, MISS_CNT
    ADD AX, EXTRA_CNT
    MOV ERROR_CNT, AX

    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_RECOUNT_ALL ENDP

; ----------------------------------------------------------------------------
; TP_HIGHLIGHT_MISSING - Color untyped target characters via INT 10h/13h
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_HIGHLIGHT_MISSING PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV SI, TYPED_LEN
    MOV AX, TARGET_LEN
    CMP SI, AX
    JB TP_HM_START
    JMP TP_HM_DONE
TP_HM_START:
    SUB AX, SI                  ; Remaining missing chars (>= 1)

    PUSH AX
    MOV AX, SI
    MOV DH, TP_TARGET_ROW
    CALL TP_CALC_POS            ; DH = row, DL = col
    POP AX

    ADD SI, OFFSET TARGET_TEXT
    MOV BL, TP_ATTR_MISS_BG

TP_HM_LOOP:
    TEST AX, AX
    JZ TP_HM_DONE

    ; Remaining space on current line = 78 - DL (no EQU arithmetic)
    XOR CH, CH
    MOV CL, 78
    SUB CL, DL
    CMP AX, CX
    JAE TP_HM_PUT
    MOV CX, AX
TP_HM_PUT:
    CALL TP_PUT_STR_N
    ADD SI, CX
    SUB AX, CX
    INC DH
    MOV DL, TP_MARGIN_COL
    JMP TP_HM_LOOP

TP_HM_DONE:
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_HIGHLIGHT_MISSING ENDP

; ----------------------------------------------------------------------------
; TP_MOVE_INPUT_CURSOR - Place hardware cursor at current input position
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_MOVE_INPUT_CURSOR PROC
    PUSH AX
    PUSH DX

    MOV AX, TYPED_LEN
    CMP AX, TP_MAX_LEN
    JB TP_MIC_OK
    MOV AX, 254
TP_MIC_OK:
    MOV DH, TP_INPUT_ROW
    CALL TP_CALC_POS
    CALL TP_SET_CURSOR

    POP DX
    POP AX
    RET
TP_MOVE_INPUT_CURSOR ENDP

; ----------------------------------------------------------------------------
; TP_CALC_POS - Convert linear char index to (row, col) inside 76-col band
; IN:  AX = index (0..254), DH = base_row
; OUT: DH = screen row, DL = screen col (2..77)
; NOTE: Preserves BX, CX, SI, DI.
; ----------------------------------------------------------------------------
TP_CALC_POS PROC
    PUSH BX
    MOV BL, TP_LINE_WIDTH
    DIV BL
    ADD DH, AL
    MOV DL, AH
    ADD DL, TP_MARGIN_COL
    POP BX
    RET
TP_CALC_POS ENDP

; ----------------------------------------------------------------------------
; TP_SANITIZE_CH - Replace non-printable ASCII bytes with space for safe display
; IN:  AL = character
; OUT: AL = printable ASCII (20h..7Eh)
; ----------------------------------------------------------------------------
TP_SANITIZE_CH PROC
    CMP AL, 20H
    JB TP_SC_FIX
    CMP AL, 7EH
    JA TP_SC_FIX
    RET
TP_SC_FIX:
    MOV AL, ' '
    RET
TP_SANITIZE_CH ENDP

; ----------------------------------------------------------------------------
; TP_SET_CURSOR - Move BIOS hardware cursor on page 0
; IN:  DH = row (0..24), DL = col (0..79)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_SET_CURSOR PROC
    PUSH AX
    PUSH BX
    MOV AH, 02H
    XOR BH, BH
    INT 10H
    POP BX
    POP AX
    RET
TP_SET_CURSOR ENDP

; ----------------------------------------------------------------------------
; TP_PUT_CELL - Write single char + attr immediately via BIOS INT 10h/02h+09h
; IN:  DH = row (0..24), DL = col (0..79), AL = char, AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_PUT_CELL PROC
    PUSH AX
    PUSH BX
    PUSH CX

    PUSH AX
    MOV AH, 02H
    XOR BH, BH
    INT 10H
    POP AX

    MOV BL, AH                  ; Attribute
    MOV AH, 09H
    XOR BH, BH
    MOV CX, 1
    INT 10H

    POP CX
    POP BX
    POP AX
    RET
TP_PUT_CELL ENDP

; ----------------------------------------------------------------------------
; TP_CLEAR_ROW - Clear an entire 80-col row via single INT 10h/09h (CX=80)
; IN:  DH = row (0..24), AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_CLEAR_ROW PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    MOV BL, AH
    XOR DL, DL
    MOV AH, 02H
    XOR BH, BH
    INT 10H

    MOV AH, 09H
    MOV AL, ' '
    XOR BH, BH
    MOV CX, 80
    INT 10H

    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_CLEAR_ROW ENDP

; ----------------------------------------------------------------------------
; TP_DRAW_SEP_ROW - Draw a 76-char '-' divider via single INT 10h/09h (CX=76)
; IN:  DH = row, AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_DRAW_SEP_ROW PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    MOV BL, AH
    MOV DL, TP_MARGIN_COL
    MOV AH, 02H
    XOR BH, BH
    INT 10H

    MOV AH, 09H
    MOV AL, '-'
    XOR BH, BH
    MOV CX, TP_LINE_WIDTH
    INT 10H

    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_DRAW_SEP_ROW ENDP

; ----------------------------------------------------------------------------
; TP_PUT_STR_N - Write CX chars from DS:SI at (DH, DL) with attr BL (INT 10h/13h)
; IN:  DS:SI -> string, CX = char count, DH = row, DL = col, BL = attr
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_PUT_STR_N PROC
    PUSH ES
    PUSH BP
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    TEST CX, CX
    JZ TP_PSN_DONE

    MOV AX, DS
    MOV ES, AX
    MOV BP, SI
    XOR BH, BH
    MOV AX, 1300H               ; AL=00h: don't move cursor, attr in BL
    INT 10H

TP_PSN_DONE:
    POP DX
    POP CX
    POP BX
    POP AX
    POP BP
    POP ES
    RET
TP_PUT_STR_N ENDP

; ----------------------------------------------------------------------------
; TP_DRAW_STR_AT - Draw '$'-terminated string at (DH, DL) with attr BL
; IN:  DS:SI -> '$'-terminated string, DH = row, DL = col, BL = attr
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_DRAW_STR_AT PROC
    PUSH ES
    PUSH AX
    PUSH CX
    PUSH DI

    MOV AX, DS
    MOV ES, AX
    CLD
    MOV DI, SI
    MOV AL, '$'
    MOV CX, 80
    REPNE SCASB
    JNE TP_DSA_DRAW_FULL
    MOV AX, 79
    SUB AX, CX
    MOV CX, AX
    JMP TP_DSA_CALL
TP_DSA_DRAW_FULL:
    MOV CX, 80
TP_DSA_CALL:
    CALL TP_PUT_STR_N

    POP DI
    POP CX
    POP AX
    POP ES
    RET
TP_DRAW_STR_AT ENDP

; ----------------------------------------------------------------------------
; TP_PUT_UINT3 - Format 0..999 into TP_NUM_BUF and print via 1 INT 10h/13h
; IN:  AX = value, DH = row, DL = col, BL = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_PUT_UINT3 PROC
    PUSH AX
    PUSH CX
    PUSH SI

    CMP AX, 999
    JBE TP_PU3_OK
    MOV AX, 999
TP_PU3_OK:
    MOV CL, 100
    DIV CL                      ; AL = hundreds, AH = rem
    MOV CH, AH
    ADD AL, '0'
    MOV TP_NUM_BUF[0], AL

    XOR AH, AH
    MOV AL, CH
    MOV CL, 10
    DIV CL                      ; AL = tens, AH = ones
    ADD AL, '0'
    ADD AH, '0'
    MOV TP_NUM_BUF[1], AL
    MOV TP_NUM_BUF[2], AH

    LEA SI, TP_NUM_BUF
    MOV CX, 3
    CALL TP_PUT_STR_N

    POP SI
    POP CX
    POP AX
    RET
TP_PUT_UINT3 ENDP
