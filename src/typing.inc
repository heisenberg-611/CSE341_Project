; ============================================================================
; Feature 3 (Member 2): Typing Session and Post-Session Error Detection
; ============================================================================
; Public Entry Point:
;   RUN_TYPING_SESSION
;
; Updated per faculty feedback:
;   1. Immediate Real-Time Input & Single-Press Backspace:
;      - TP_REFRESH_STEP is set to 1 in src/shared_data.inc so every typed
;        character appears immediately (no invisible buffered chars waiting
;        for a batch). Because TYPED_LEN always matches TP_DISP_LEN on screen,
;        the very first [BkSp] press immediately erases the last visible
;        character right-to-left.
;      - (Note: changing TP_REFRESH_STEP to 5 or 6 switches back to batched
;        updates if desired.)
;   2. Coloring Only on Input Text:
;      - TARGET_TEXT is drawn once in plain light gray (TP_ATTR_NORMAL) and is
;        never recolored during typing or at session end.
;      - TYPED_TEXT is colored green (correct) or red (incorrect / extra).
;        Wrong spaces and extra characters use a red background so they remain
;        clearly visible against the black screen.
;   3. Statistics Only After Session Ends:
;      - No live counters, no ticking clock, and no per-keystroke feedback
;        messages are shown during typing.
;      - Elapsed time and character counts are computed once on [Enter] (or
;        [Esc]), and src/metrics.inc (ANALYZE_PERFORMANCE) renders the full
;        statistics report immediately afterward.
;
;   4. Timed Mode (WG_TIME_LIMIT > 0, set by src/word_gen.inc):
;      - The session ends by itself WG_TIME_LIMIT seconds after the first
;        keystroke. Target text not reached in time is not counted as missing.
;
; Rendering (100% Native BIOS INT 10h - fast & reliable in emu8086):
;   - Uses INT 10h AH=02h / AH=09h / AH=13h (AL=00h) and blocking INT 16h/00h
;     (timed mode polls INT 16h/01h once the timer is running).
;   - All data/constants live in src/shared_data.inc (no .DATA/.CODE switches).
;   - All internal labels and helper PROCs use the TP_ prefix.
; ============================================================================

; ----------------------------------------------------------------------------
; RUN_TYPING_SESSION - Interactive typing session (real-time; configurable step)
; IN:  TARGET_TEXT, TARGET_LEN (if 0, offers built-in sample sentence),
;      WG_TIME_LIMIT (seconds; 0 = untimed)
; OUT: TYPED_TEXT, TYPED_LEN, CORRECT_CNT, WRONG_CNT, MISS_CNT, EXTRA_CNT,
;      ERROR_CNT, ELAPSED_SEC, ELAPSED_CS, TP_ABORTED
;      TARGET_LEN is cut to TYPED_LEN if time ran out before the end
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
RUN_TYPING_SESSION PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    ; Reset all session outputs and batched-refresh tracking variables
    MOV WORD PTR TYPED_LEN, 0
    MOV WORD PTR CORRECT_CNT, 0
    MOV WORD PTR WRONG_CNT, 0
    MOV WORD PTR MISS_CNT, 0
    MOV WORD PTR EXTRA_CNT, 0
    MOV WORD PTR ERROR_CNT, 0
    MOV WORD PTR ELAPSED_SEC, 0
    MOV WORD PTR ELAPSED_CS, 0
    MOV WORD PTR MISTAKE_CNT, 0
    MOV WORD PTR FIXED_CNT, 0
    MOV BYTE PTR TP_STARTED, 0
    MOV BYTE PTR TP_LAST_SEC, 0FFH
    MOV BYTE PTR TP_ABORTED, 0
    MOV BYTE PTR TP_REFRESH_CNT, 0
    MOV WORD PTR TP_DISP_LEN, 0
    MOV WORD PTR TP_DIRTY_FROM, 0

    ; Check whether a target string was already loaded (Features 1 & 2)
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

    ; Clear TYPED_TEXT buffer (256 bytes = 128 words) using REP STOSW
    PUSH ES
    MOV AX, DS
    MOV ES, AX
    CLD
    LEA DI, TYPED_TEXT
    XOR AX, AX
    MOV CX, 128
    REP STOSW
    POP ES

    ; Enter clean 80x25 16-color text mode once and show underline cursor
    MOV AX, 0003H
    INT 10H
    MOV AH, 01H
    MOV CH, 06H
    MOV CL, 07H
    INT 10H

    ; Draw static frame, plain target text, and initial info line
    CALL TP_DRAW_SCREEN
    CALL TP_MOVE_INPUT_CURSOR

; --- Main Typing Loop (flushes every TP_REFRESH_STEP; 1 = real-time) ---
TP_MAIN_LOOP:
    ; Wait for the next keystroke, or for the time limit in timed mode
    CALL TP_NEXT_KEY            ; OUT: AL = key, or CF = 1 if time is up
    JNC TP_GOT_KEY
    JMP TP_HANDLE_TIMEUP
TP_GOT_KEY:

    ; Ignore extended/special keys (arrows, function keys, etc.)
    CMP AL, 00H
    JE TP_MAIN_LOOP

    ; Esc -> cancel session
    CMP AL, 1BH
    JNE TP_CHK_ENTER
    JMP TP_HANDLE_ESC

TP_CHK_ENTER:
    ; Enter -> finish session, flush remaining chars, compute final stats
    CMP AL, 0DH
    JNE TP_CHK_BKSP
    JMP TP_HANDLE_ENTER

TP_CHK_BKSP:
    ; Backspace -> delete last typed character
    CMP AL, 08H
    JNE TP_CHK_PRINT
    JMP TP_HANDLE_BKSP

TP_CHK_PRINT:
    ; Accept printable ASCII characters (' ' .. '~') only
    CMP AL, 20H
    JB TP_MAIN_LOOP
    CMP AL, 7EH
    JA TP_MAIN_LOOP

    ; Guard against exceeding the 255-character buffer limit
    MOV SI, TYPED_LEN
    CMP SI, TP_MAX_LEN
    JB TP_ACCEPT_CHAR

    ; Buffer is full: flush any pending characters and show notice once
    CALL TP_FLUSH_INPUT
    MOV DH, 18
    MOV AH, TP_ATTR_NORMAL
    CALL TP_CLEAR_ROW
    MOV DH, 18
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_WARN
    LEA SI, TP_MSG_FULL
    CALL TP_DRAW_STR_AT
    CALL TP_MOVE_INPUT_CURSOR
    JMP TP_MAIN_LOOP

TP_ACCEPT_CHAR:
    ; Start timer on the very first printable character (even before first
    ; screen refresh) so completion time is measured accurately.
    CMP BYTE PTR TP_STARTED, 1
    JE TP_TIMER_ON
    CALL TP_START_TIMER
    MOV BYTE PTR TP_STARTED, 1
TP_TIMER_ON:

    ; Save the typed character in memory
    MOV TYPED_TEXT[SI], AL

    ; Count every wrong or extra keystroke immediately so mistakes remain
    ; visible in post-session stats even if fixed later with [BkSp].
    CMP SI, TARGET_LEN          ; Beyond end of target text?
    JAE TP_REC_MISTAKE          ; Yes -> extra character mistake
    CMP AL, TARGET_TEXT[SI]     ; Matches expected target character?
    JE TP_MISTAKE_OK            ; Exact match -> not a mistake

TP_REC_MISTAKE:
    CMP WORD PTR MISTAKE_CNT, 0FFFFH
    JAE TP_MISTAKE_OK           ; Saturate instead of wrapping to 0
    INC WORD PTR MISTAKE_CNT
TP_MISTAKE_OK:

    ; Mark the earliest index changed since the previous screen refresh
    CMP SI, TP_DIRTY_FROM
    JAE TP_ADD_DIRTY_OK
    MOV TP_DIRTY_FROM, SI
TP_ADD_DIRTY_OK:

    ; Advance typed length and count this keystroke toward the refresh batch
    INC WORD PTR TYPED_LEN
    INC BYTE PTR TP_REFRESH_CNT

TP_CHECK_FLUSH:
    ; Redraw the input area once TP_REFRESH_CNT reaches TP_REFRESH_STEP
    ; (with TP_REFRESH_STEP = 1, every typed char appears immediately in real time).
    MOV AL, TP_REFRESH_CNT
    CMP AL, TP_REFRESH_STEP
    JB TP_MAIN_LOOP

    CALL TP_FLUSH_INPUT
    JMP TP_MAIN_LOOP

; --- Backspace Handler (flushes immediately so 1 press erases right away) ---
TP_HANDLE_BKSP:
    MOV SI, TYPED_LEN
    TEST SI, SI
    JNZ TP_DO_BKSP
    JMP TP_MAIN_LOOP            ; Nothing to delete at index 0

TP_DO_BKSP:
    ; Remove last character from TYPED_TEXT buffer
    DEC SI
    MOV TYPED_LEN, SI
    MOV BYTE PTR TYPED_TEXT[SI], 0

    ; If we backspaced earlier than TP_DIRTY_FROM, pull TP_DIRTY_FROM back
    ; so the flush syncs everything up to the new TYPED_LEN.
    CMP SI, TP_DIRTY_FROM
    JAE TP_BKSP_DIRTY_OK
    MOV TP_DIRTY_FROM, SI
TP_BKSP_DIRTY_OK:

    ; Refresh immediately instead of waiting for TP_REFRESH_STEP so the
    ; character disappears right away on the first backspace press
    ; (and resets TP_REFRESH_CNT = 0 inside TP_FLUSH_INPUT).
    CALL TP_FLUSH_INPUT
    JMP TP_MAIN_LOOP

; --- Enter Handler (Complete Session & Compute Stats Once) ---
TP_HANDLE_ENTER:
    ; Stop the timer FIRST before flushing/recounting so post-Enter work
    ; never adds extra time to ELAPSED_SEC / ELAPSED_CS.
    CMP BYTE PTR TP_STARTED, 1
    JNE TP_ENTER_NO_TIME
    CALL TP_CALC_ELAPSED
TP_ENTER_NO_TIME:

    ; Always flush any remaining buffered characters (< TP_REFRESH_STEP)
    ; so the user sees their complete colored input before leaving this screen.
    CALL TP_FLUSH_INPUT

    ; Single authoritative pass to compute CORRECT/WRONG/FIXED/MISS/EXTRA/ERROR
    CALL TP_RECOUNT_ALL

    ; Clear row 18 (removes any buffer-full warning) and display done prompt
    MOV DH, 18
    MOV AH, TP_ATTR_NORMAL
    CALL TP_CLEAR_ROW
    MOV DH, 18
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_CYAN
    LEA SI, TP_MSG_DONE
    CALL TP_DRAW_STR_AT

    ; Park cursor right after the message and wait for keypress
    MOV DH, 18
    MOV DL, 65
    CALL TP_SET_CURSOR
    MOV AH, 00H
    INT 16H
    JMP TP_EXIT

; --- Time-Up Handler (Timed Mode: limit reached before Enter) ---
TP_HANDLE_TIMEUP:
    ; Report exactly the limit, not the small polling overshoot
    MOV AX, WG_TIME_LIMIT
    MOV ELAPSED_SEC, AX
    MOV WORD PTR ELAPSED_CS, 0

    CALL TP_FLUSH_INPUT

    ; Text the user had no time to reach is not a mistake: score only the
    ; part of the target that was attempted (if anything was typed).
    MOV AX, TYPED_LEN
    TEST AX, AX
    JZ TP_TU_COUNT
    CMP AX, TARGET_LEN
    JAE TP_TU_COUNT
    MOV TARGET_LEN, AX
TP_TU_COUNT:
    CALL TP_RECOUNT_ALL

    MOV DH, 18
    MOV AH, TP_ATTR_NORMAL
    CALL TP_CLEAR_ROW
    MOV DH, 18
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_WARN
    LEA SI, TP_MSG_TIMEUP
    CALL TP_DRAW_STR_AT
    MOV DH, 18
    MOV DL, 59
    CALL TP_SET_CURSOR

    ; Require Enter: the user is probably still typing, so other keys
    ; (including any already buffered) must not dismiss this message.
TP_TU_WAIT:
    MOV AH, 00H
    INT 16H
    CMP AL, 0DH
    JNE TP_TU_WAIT
    JMP TP_EXIT

; --- Esc Handler (Cancel Session) ---
TP_HANDLE_ESC:
    ; Flush any remaining buffered characters for visual consistency
    CALL TP_FLUSH_INPUT

    ; Mark session aborted and store cancelled summary metrics
    MOV BYTE PTR TP_ABORTED, 1
    MOV WORD PTR TYPED_LEN, 0
    MOV WORD PTR CORRECT_CNT, 0
    MOV WORD PTR WRONG_CNT, 0
    MOV WORD PTR EXTRA_CNT, 0
    MOV WORD PTR MISTAKE_CNT, 0
    MOV WORD PTR FIXED_CNT, 0
    MOV AX, TARGET_LEN
    MOV MISS_CNT, AX
    MOV ERROR_CNT, AX
    MOV WORD PTR ELAPSED_SEC, 0
    MOV WORD PTR ELAPSED_CS, 0

    MOV DH, 18
    MOV AH, TP_ATTR_NORMAL
    CALL TP_CLEAR_ROW
    MOV DH, 18
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_WARN
    LEA SI, TP_MSG_CANCEL
    CALL TP_DRAW_STR_AT

    MOV DH, 18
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
; TP_NEXT_KEY - Wait for a keystroke or for the time limit to run out
; IN:  WG_TIME_LIMIT (0 = untimed), TP_STARTED
; OUT: CF = 0: AL = ASCII, AH = scan code; CF = 1: time is up (AX undefined)
; NOTE: Blocks on INT 16h/00h unless a timed test is running, because polling
;       is slow in emu8086. Preserves all registers except AX.
; ----------------------------------------------------------------------------
TP_NEXT_KEY PROC
    CMP WORD PTR WG_TIME_LIMIT, 0
    JE TP_NK_READ
    CMP BYTE PTR TP_STARTED, 1  ; The limit counts from the first keystroke
    JNE TP_NK_READ

TP_NK_POLL:
    CALL TP_TIME_UP             ; Checked before every key, so nonstop typing
    JC TP_NK_DONE               ; cannot run past the limit
    MOV AH, 01H
    INT 16H                     ; ZF = 1 if no key is waiting
    JZ TP_NK_POLL

TP_NK_READ:
    MOV AH, 00H
    INT 16H
    CLC
TP_NK_DONE:
    RET
TP_NEXT_KEY ENDP

; ----------------------------------------------------------------------------
; TP_TIME_UP - Check whether WG_TIME_LIMIT seconds have passed since the start
; IN:  WG_TIME_LIMIT (> 0), TP_START_*, ELAPSED_SEC (from the previous check)
; OUT: CF = 1 if the limit is reached, CF = 0 otherwise; updates ELAPSED_*
; NOTE: Does the full calculation only when the clock second changes, or on
;       every call during the last second. Preserves all registers.
; ----------------------------------------------------------------------------
TP_TIME_UP PROC
    PUSH AX
    PUSH CX
    PUSH DX

    MOV AH, 2CH
    INT 21H                     ; DH = current second
    MOV AX, ELAPSED_SEC
    INC AX
    CMP AX, WG_TIME_LIMIT
    JAE TP_TM_CALC              ; Last second -> check precisely
    CMP DH, TP_LAST_SEC
    JE TP_TM_NO                 ; Same second as last check -> nothing new

TP_TM_CALC:
    MOV TP_LAST_SEC, DH
    CALL TP_CALC_ELAPSED
    MOV AX, ELAPSED_SEC
    CMP AX, WG_TIME_LIMIT
    JAE TP_TM_YES
TP_TM_NO:
    CLC
    JMP TP_TM_DONE
TP_TM_YES:
    STC
TP_TM_DONE:
    POP DX                      ; POP does not change CF
    POP CX
    POP AX
    RET
TP_TIME_UP ENDP

; ----------------------------------------------------------------------------
; TP_DRAW_LIMIT - Show the time limit under the hint line (timed mode only)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_DRAW_LIMIT PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    CMP WORD PTR WG_TIME_LIMIT, 0
    JE TP_DL_DONE

    MOV DH, TP_FEEDBACK_ROW
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_WARN
    LEA SI, TP_MSG_LIMIT_1
    CALL TP_DRAW_STR_AT

    MOV AX, WG_TIME_LIMIT       ; Always two digits (15 / 30 / 60)
    MOV CL, 10
    DIV CL                      ; AL = tens, AH = ones
    MOV CH, AH
    MOV DL, 47                  ; Column right after TP_MSG_LIMIT_1
    ADD AL, '0'
    MOV AH, TP_ATTR_WARN
    CALL TP_PUT_CELL
    INC DL
    MOV AL, CH
    ADD AL, '0'
    MOV AH, TP_ATTR_WARN
    CALL TP_PUT_CELL
    INC DL
    LEA SI, TP_MSG_LIMIT_2
    CALL TP_DRAW_STR_AT

TP_DL_DONE:
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_DRAW_LIMIT ENDP

; ----------------------------------------------------------------------------
; TP_FLUSH_INPUT - Draw all buffered input changes in one batched screen update
;
; How batching works:
;   - TP_DIRTY_FROM : lowest index changed since the last refresh
;   - TYPED_LEN     : current number of characters stored in TYPED_TEXT
;   - TP_DISP_LEN   : number of characters currently visible on screen
;
;   Step 1: Redraw TYPED_TEXT[TP_DIRTY_FROM .. TYPED_LEN - 1] with green/red
;           color depending on whether each character matches TARGET_TEXT.
;   Step 2: If the user backspaced past previously shown characters
;           (TYPED_LEN < TP_DISP_LEN), erase indices from right to left
;           [TP_DISP_LEN - 1 .. TYPED_LEN] so characters disappear naturally
;           (e.g. "brown" -> erase 'n', then 'w', then 'o').
;   Step 3: Sync TP_DISP_LEN & TP_DIRTY_FROM to TYPED_LEN, reset
;           TP_REFRESH_CNT = 0, and move the hardware cursor to TYPED_LEN.
;
; NOTE: Target text is NEVER touched here. Preserves all registers.
; ----------------------------------------------------------------------------
TP_FLUSH_INPUT PROC
    PUSH AX
    PUSH DX
    PUSH SI

    ; Step 1: Draw newly typed or modified characters [TP_DIRTY_FROM .. TYPED_LEN-1]
    MOV SI, TP_DIRTY_FROM
TP_FI_DRAW_LOOP:
    CMP SI, TYPED_LEN
    JAE TP_FI_ERASE

    CALL TP_GET_CHAR_ATTR       ; OUT: AL = sanitized char, AH = green/red attr
    PUSH AX                     ; Save char + attr while calculating position

    MOV AX, SI
    MOV DH, TP_INPUT_ROW
    CALL TP_CALC_POS            ; OUT: DH = screen row, DL = screen col

    POP AX                      ; Restore AL = char, AH = color attribute
    CALL TP_PUT_CELL

    INC SI
    JMP TP_FI_DRAW_LOOP

TP_FI_ERASE:
    ; Step 2: Erase leftover characters right-to-left when TYPED_LEN shrank
    ;         (e.g. for "brown" with 3 backspaces: erase 'n', then 'w', then 'o').
    MOV SI, TP_DISP_LEN
TP_FI_ERASE_LOOP:
    CMP SI, TYPED_LEN
    JBE TP_FI_COMMIT            ; Unsigned stop when SI <= TYPED_LEN (never underflows 0)

    DEC SI                      ; Step backward to the rightmost remaining leftover char
    MOV AX, SI
    MOV DH, TP_INPUT_ROW
    CALL TP_CALC_POS            ; OUT: DH = screen row, DL = screen col
    MOV AL, ' '
    MOV AH, TP_ATTR_NORMAL
    CALL TP_PUT_CELL
    JMP TP_FI_ERASE_LOOP

TP_FI_COMMIT:
    ; Step 3: Record that screen now matches TYPED_TEXT[0 .. TYPED_LEN-1]
    MOV AX, TYPED_LEN
    MOV TP_DISP_LEN, AX
    MOV TP_DIRTY_FROM, AX
    MOV BYTE PTR TP_REFRESH_CNT, 0

    ; Move blinking underline cursor to the end of the displayed input
    CALL TP_MOVE_INPUT_CURSOR

    POP SI
    POP DX
    POP AX
    RET
TP_FLUSH_INPUT ENDP

; ----------------------------------------------------------------------------
; TP_GET_CHAR_ATTR - Decide display char & green/red color for TYPED_TEXT[SI]
; IN:  SI = character index (0..254)
; OUT: AL = printable character (20h..7Eh)
;      AH = VGA color attribute:
;           - TP_ATTR_GOOD   (0Ah, light green)  : matches TARGET_TEXT[SI]
;           - TP_ATTR_BAD    (0Ch, light red)    : wrong non-space character
;           - TP_ATTR_ERR_BG (4Fh, white on red) : wrong space (visible block)
;           - TP_ATTR_EXT_BG (4Eh, yellow on red): extra char past TARGET_LEN
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
TP_GET_CHAR_ATTR PROC
    MOV AL, TYPED_TEXT[SI]      ; Load the character the user typed

    CMP SI, TARGET_LEN          ; Beyond end of target text?
    JAE TP_GCA_EXTRA            ; Yes -> extra character

    CMP AL, TARGET_TEXT[SI]     ; Compare typed char with expected target char
    JE TP_GCA_CORRECT           ; Match -> green

    ; Mismatch: a red space on a black background would be invisible, so use
    ; a red background for wrong spaces and bright red text for other chars.
    CMP AL, ' '
    JE TP_GCA_WRONG_SPC
    MOV AH, TP_ATTR_BAD
    JMP TP_GCA_SANITIZE

TP_GCA_WRONG_SPC:
    MOV AH, TP_ATTR_ERR_BG
    JMP TP_GCA_SANITIZE

TP_GCA_EXTRA:
    MOV AH, TP_ATTR_EXT_BG
    JMP TP_GCA_SANITIZE

TP_GCA_CORRECT:
    MOV AH, TP_ATTR_GOOD

TP_GCA_SANITIZE:
    CALL TP_SANITIZE_CH         ; Guarantee printable ASCII (20h..7Eh)
    RET
TP_GET_CHAR_ATTR ENDP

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
; TP_DRAW_SCREEN - Draw static UI frame, plain target text, and hint line
;                  (no real-time stats or live feedback row)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_DRAW_SCREEN PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    ; Header bar on row 0
    MOV DH, 0
    MOV AH, TP_ATTR_HEADER
    CALL TP_CLEAR_ROW
    MOV DH, 0
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_HEADER
    LEA SI, TP_MSG_HDR_SIM
    CALL TP_DRAW_STR_AT

    ; Help line on row 1
    MOV DH, 1
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_NORMAL
    LEA SI, TP_MSG_HELP_SIM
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

    ; Target text drawn ONCE in plain light gray (never colored!)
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

    ; Static note on row 16 (statistics are shown only after session ends)
    MOV DH, TP_STATUS_ROW
    MOV DL, TP_MARGIN_COL
    MOV BL, TP_ATTR_NORMAL
    LEA SI, TP_MSG_INFO_SIM
    CALL TP_DRAW_STR_AT
    CALL TP_DRAW_LIMIT

    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_DRAW_SCREEN ENDP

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

    POP DX
    POP CX
    POP AX
    RET
TP_START_TIMER ENDP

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
    MOV DI, 0                   ; DI = borrow flag (MOV keeps SF; XOR would clear it)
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
    MOV DI, 0                   ; MOV keeps SF for JNS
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
    MOV DI, 0                   ; MOV keeps SF for JNS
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

    ; Guard against backward clock jitter (end slightly before start -> wrap to 23h)
    ; so we never show a bogus 18h/65535s completion time.
    CMP AX, 18
    JB TP_CE_COMBINE
    POP AX                      ; Balance stack
    MOV WORD PTR ELAPSED_SEC, 0
    MOV WORD PTR ELAPSED_CS, 0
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
; TP_RECOUNT_ALL - Single post-session pass comparing TARGET_TEXT vs TYPED_TEXT
; OUT: CORRECT_CNT, WRONG_CNT, MISS_CNT, EXTRA_CNT, ERROR_CNT
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_RECOUNT_ALL PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    XOR AX, AX                  ; AX = correct count
    XOR BX, BX                  ; BX = wrong count

    ; Overlap length = min(TARGET_LEN, TYPED_LEN)
    MOV CX, TARGET_LEN
    CMP CX, TYPED_LEN
    JBE TP_RC_MIN_OK
    MOV CX, TYPED_LEN
TP_RC_MIN_OK:
    XOR SI, SI
    JCXZ TP_RC_OVERLAP_DONE     ; Guard LOOP against CX == 0 (would wrap 65536)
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

    ; Compare lengths to find missing or extra characters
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
    ; Compute mistakes that were typed during the session and later fixed via [BkSp]:
    ;   FIXED_CNT = max(0, MISTAKE_CNT - (WRONG_CNT + EXTRA_CNT))
    MOV AX, WRONG_CNT
    ADD AX, EXTRA_CNT
    JC TP_RC_FIX_ZERO
    MOV BX, MISTAKE_CNT
    CMP BX, AX
    JBE TP_RC_FIX_ZERO
    SUB BX, AX
    MOV FIXED_CNT, BX
    JMP TP_RC_ERR_SUM

TP_RC_FIX_ZERO:
    MOV WORD PTR FIXED_CNT, 0

TP_RC_ERR_SUM:
    ; Total errors = unfixed wrong + missing + extra + corrected (fixed) mistakes
    MOV AX, WRONG_CNT
    ADD AX, MISS_CNT
    ADD AX, EXTRA_CNT
    ADD AX, FIXED_CNT
    JNC TP_RC_ERR_OK
    MOV AX, 0FFFFH
TP_RC_ERR_OK:
    MOV ERROR_CNT, AX

    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
TP_RECOUNT_ALL ENDP

; ----------------------------------------------------------------------------
; TP_MOVE_INPUT_CURSOR - Place hardware cursor at current TYPED_LEN position
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
TP_MOVE_INPUT_CURSOR PROC
    PUSH AX
    PUSH DX

    MOV AX, TYPED_LEN
    CMP AX, TP_MAX_LEN
    JB TP_MIC_OK
    MOV AX, 254                 ; Keep cursor inside valid 0..254 cell range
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
    MOV BL, TP_LINE_WIDTH       ; 76 columns per row (max 254/76 = 3, fits AL)
    DIV BL                      ; AL = row offset, AH = col offset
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
; TP_PUT_CELL - Write single char + color attribute via BIOS INT 10h/02h+09h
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
