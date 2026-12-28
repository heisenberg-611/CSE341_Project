; ============================================================================
; Feature 4 (Member 2): Typing Performance Measurement and Analysis
; ============================================================================
; Public Entry Point:
;   ANALYZE_PERFORMANCE
;
; Responsibilities:
; - Calculate Raw WPM and Net WPM from TYPED_LEN / CORRECT_CNT and elapsed time
; - Calculate typing accuracy percentage: CORRECT_CNT * 100 / max(TARGET, TYPED)
; - Display WPM, accuracy bar, character breakdown, completion time & rating
; - Store computed values in LAST_WPM (Net WPM), RAW_WPM, and LAST_ACC
;
; NOTE: All data/constants live in shared_data.inc (no .DATA/.CODE switches).
;       All internal labels and helper PROCs use the MT_ prefix.
; ============================================================================

; ----------------------------------------------------------------------------
; ANALYZE_PERFORMANCE - Compute metrics and render performance analysis report
; IN:  TARGET_LEN, TYPED_LEN, CORRECT_CNT, WRONG_CNT, MISS_CNT, EXTRA_CNT,
;      ERROR_CNT, ELAPSED_SEC, ELAPSED_CS, TP_ABORTED
; OUT: LAST_WPM (Net WPM), RAW_WPM, LAST_ACC (0..100)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
ANALYZE_PERFORMANCE PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    ; Always initialize computed metrics
    MOV WORD PTR LAST_WPM, 0
    MOV WORD PTR RAW_WPM, 0
    MOV WORD PTR LAST_ACC, 0

    ; Guard: nothing to analyze if no target and no typed characters
    MOV AX, TARGET_LEN
    OR AX, TYPED_LEN
    JNZ MT_HAS_DATA

    LEA DX, MT_MSG_NO_DATA
    MOV AH, 09H
    INT 21H
    JMP MT_EXIT

MT_HAS_DATA:
    ; Ensure ERROR_CNT includes both unfixed and corrected (fixed) mistakes
    MOV AX, WRONG_CNT
    ADD AX, MISS_CNT
    ADD AX, EXTRA_CNT
    ADD AX, FIXED_CNT
    JNC MT_ERR_OK
    MOV AX, 0FFFFH
MT_ERR_OK:
    MOV ERROR_CNT, AX

    ; --- Compute Raw WPM (based on TYPED_LEN) ---
    MOV AX, TYPED_LEN
    CALL MT_CALC_WPM
    MOV RAW_WPM, AX

    ; --- Compute Net WPM (based on CORRECT_CNT) ---
    MOV AX, CORRECT_CNT
    CALL MT_CALC_WPM
    MOV LAST_WPM, AX

    ; --- Compute Accuracy % = round(CORRECT_CNT * 100 / (max(TARGET, TYPED) + FIXED_CNT)) ---
    ; Including FIXED_CNT ensures mistakes fixed with Backspace still lower accuracy.
    MOV BX, TARGET_LEN
    CMP BX, TYPED_LEN
    JAE MT_DEN_BASE
    MOV BX, TYPED_LEN
MT_DEN_BASE:
    ADD BX, FIXED_CNT
    JNC MT_DEN_OK
    MOV BX, 0FFFFH
MT_DEN_OK:
    MOV AX, CORRECT_CNT
    CALL MT_CALC_PERCENT
    MOV LAST_ACC, AX

    ; --- Render Report Screen ---
    CALL MT_DRAW_REPORT

    ; Wait for user keypress before returning to SAVE_HISTORY / menu
    MOV AH, 00H
    INT 16H

MT_EXIT:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
ANALYZE_PERFORMANCE ENDP

; ----------------------------------------------------------------------------
; MT_CALC_WPM - Compute rounded WPM from character count and elapsed time
; IN:  AX = character count (0..65535); reads ELAPSED_SEC, ELAPSED_CS
; OUT: AX = rounded WPM (0 if elapsed time is 0; clamped to 999 on overflow)
; NOTE: Preserves BX, CX, DX.
; ----------------------------------------------------------------------------
MT_CALC_WPM PROC
    PUSH BX
    PUSH CX
    PUSH DX

    TEST AX, AX
    JNZ MT_WPM_NONZERO
    JMP MT_WPM_ZERO
MT_WPM_NONZERO:

    ; Standard typing-test WPM formula (pure 8086, zero tenths complexity):
    ;   words   = chars / 5
    ;   minutes = ELAPSED_SEC / 60
    ;   WPM     = (chars * 12) / ELAPSED_SEC   (since 60 / 5 = 12)
    MOV BX, ELAPSED_SEC
    TEST BX, BX
    JNZ MT_WPM_HAVE_SEC

    ; Finished in under 1 second: avoid divide-by-zero (INT 0)
    CMP WORD PTR ELAPSED_CS, 0
    JE MT_WPM_ZERO
    MOV BX, 1

MT_WPM_HAVE_SEC:
    MOV CX, 12                  ; 60 s/min / 5 chars/word = 12
    MUL CX                      ; DX:AX = chars * 12

MT_WPM_ROUND_DIV:
    ; Add BX / 2 to DX:AX for nearest-integer rounding
    MOV CX, BX
    SHR CX, 1
    ADD AX, CX
    ADC DX, 0

    ; Overflow guard before 16-bit unsigned DIV
    CMP DX, BX
    JAE MT_WPM_CLAMP

    DIV BX                      ; AX = rounded WPM
    CMP AX, 999
    JBE MT_WPM_DONE

MT_WPM_CLAMP:
    MOV AX, 999
    JMP MT_WPM_DONE

MT_WPM_ZERO:
    XOR AX, AX

MT_WPM_DONE:
    POP DX
    POP CX
    POP BX
    RET
MT_CALC_WPM ENDP

; ----------------------------------------------------------------------------
; MT_CALC_PERCENT - Compute rounded (AX * 100) / BX using 32-bit intermediate
; IN:  AX = numerator, BX = denominator
; OUT: AX = percentage (0..100 clamped; 0 if BX == 0)
; NOTE: Preserves BX, CX, DX.
; ----------------------------------------------------------------------------
MT_CALC_PERCENT PROC
    PUSH CX
    PUSH DX

    TEST BX, BX
    JZ MT_CP_ZERO

    MOV CX, 100
    MUL CX                      ; DX:AX = numerator * 100

    ; Nearest-integer rounding: add BX / 2
    MOV CX, BX
    SHR CX, 1
    ADD AX, CX
    ADC DX, 0

    ; Overflow guard before DIV
    CMP DX, BX
    JAE MT_CP_MAX

    DIV BX                      ; AX = percentage
    CMP AX, 100
    JBE MT_CP_DONE

MT_CP_MAX:
    MOV AX, 100
    JMP MT_CP_DONE

MT_CP_ZERO:
    XOR AX, AX

MT_CP_DONE:
    POP DX
    POP CX
    RET
MT_CALC_PERCENT ENDP

; ----------------------------------------------------------------------------
; MT_DRAW_REPORT - Render clean formatted performance analysis screen (80x25)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
MT_DRAW_REPORT PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    ; Clear screen into 80x25 text mode
    MOV AX, 0003H
    INT 10H

    ; Header bar (row 0)
    MOV DH, 0
    MOV AH, MT_ATTR_HEADER
    CALL MT_CLEAR_ROW
    MOV DH, 0
    MOV DL, 2
    MOV AH, MT_ATTR_HEADER
    LEA SI, MT_MSG_HDR
    CALL MT_DRAW_STR_AT

    ; Top rule (row 2)
    MOV DH, 2
    MOV DL, 2
    MOV AH, MT_ATTR_BORDER
    LEA SI, MT_MSG_RULE
    CALL MT_DRAW_STR_AT

    ; Section 1: Character Breakdown
    MOV DH, 4
    MOV DL, 4
    MOV AH, MT_ATTR_CYAN
    LEA SI, MT_MSG_SEC_CHAR
    CALL MT_DRAW_STR_AT

    ; Target Length
    MOV DH, 6
    MOV DL, 4
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_TARGET
    CALL MT_DRAW_STR_AT_ADV
    MOV AX, TARGET_LEN
    MOV BL, MT_ATTR_VALUE
    CALL MT_PRINT_UINT

    ; Typed Length
    MOV DH, 7
    MOV DL, 4
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_TYPED
    CALL MT_DRAW_STR_AT_ADV
    MOV AX, TYPED_LEN
    MOV BL, MT_ATTR_VALUE
    CALL MT_PRINT_UINT

    ; Correct Characters
    MOV DH, 8
    MOV DL, 4
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_CORRECT
    CALL MT_DRAW_STR_AT_ADV
    MOV AX, CORRECT_CNT
    MOV BL, MT_ATTR_GOOD
    CALL MT_PRINT_UINT

    ; Incorrect (Wrong)
    MOV DH, 9
    MOV DL, 4
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_WRONG
    CALL MT_DRAW_STR_AT_ADV
    MOV AX, WRONG_CNT
    MOV BL, MT_ATTR_BAD
    CALL MT_PRINT_UINT

    ; Corrected (Fixed) Mistakes (row 10)
    MOV DH, 10
    MOV DL, 4
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_FIXED
    CALL MT_DRAW_STR_AT_ADV
    MOV AX, FIXED_CNT
    MOV BL, MT_ATTR_WARN
    TEST AX, AX
    JNZ MT_DR_FIX_CLR
    MOV BL, MT_ATTR_GOOD
MT_DR_FIX_CLR:
    CALL MT_PRINT_UINT

    ; Missing (Untyped) (row 11)
    MOV DH, 11
    MOV DL, 4
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_MISSING
    CALL MT_DRAW_STR_AT_ADV
    MOV AX, MISS_CNT
    MOV BL, MT_ATTR_WARN
    CALL MT_PRINT_UINT

    ; Extra Characters (row 12)
    MOV DH, 12
    MOV DL, 4
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_EXTRA
    CALL MT_DRAW_STR_AT_ADV
    MOV AX, EXTRA_CNT
    MOV BL, MT_ATTR_WARN
    CALL MT_PRINT_UINT

    ; Total Errors (unfixed + missing + extra + fixed) (row 13)
    MOV DH, 13
    MOV DL, 4
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_TOTALERR
    CALL MT_DRAW_STR_AT_ADV
    MOV AX, ERROR_CNT
    MOV BL, MT_ATTR_BAD
    TEST AX, AX
    JNZ MT_DR_ERR_CLR
    MOV BL, MT_ATTR_GOOD
MT_DR_ERR_CLR:
    CALL MT_PRINT_UINT

    ; Thin divider (row 14)
    MOV DH, 14
    MOV DL, 2
    MOV AH, MT_ATTR_DIM
    LEA SI, MT_MSG_THIN
    CALL MT_DRAW_STR_AT

    ; Section 2: Speed & Accuracy (right column starts at col 42 for balanced layout)
    MOV DH, 4
    MOV DL, 42
    MOV AH, MT_ATTR_CYAN
    LEA SI, MT_MSG_SEC_PERF
    CALL MT_DRAW_STR_AT

    ; Completion Time (row 6, col 42)
    MOV DH, 6
    MOV DL, 42
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_TIME
    CALL MT_DRAW_STR_AT_ADV
    CALL MT_DRAW_TIME

    ; Raw WPM (row 7, col 42)
    MOV DH, 7
    MOV DL, 42
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_RAW_WPM
    CALL MT_DRAW_STR_AT_ADV
    MOV AX, RAW_WPM
    MOV BL, MT_ATTR_VALUE
    CALL MT_PRINT_UINT
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_UNIT_WPM
    CALL MT_DRAW_STR_AT_ADV

    ; Net WPM (row 8, col 42)
    MOV DH, 8
    MOV DL, 42
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_NET_WPM
    CALL MT_DRAW_STR_AT_ADV
    MOV AX, LAST_WPM
    MOV BL, MT_ATTR_GOOD
    CALL MT_PRINT_UINT
    MOV AH, MT_ATTR_GOOD
    LEA SI, MT_MSG_UNIT_WPM
    CALL MT_DRAW_STR_AT_ADV

    ; Typing Accuracy (row 9, col 42)
    MOV DH, 9
    MOV DL, 42
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_ACC
    CALL MT_DRAW_STR_AT_ADV
    MOV AX, LAST_ACC
    MOV BL, MT_ATTR_GOOD
    CMP AX, 90
    JAE MT_DR_ACC_CLR
    MOV BL, MT_ATTR_WARN
    CMP AX, 70
    JAE MT_DR_ACC_CLR
    MOV BL, MT_ATTR_BAD
MT_DR_ACC_CLR:
    CALL MT_PRINT_UINT
    MOV AH, BL
    LEA SI, MT_MSG_UNIT_PCT
    CALL MT_DRAW_STR_AT_ADV

    ; ASCII Accuracy Bar (row 10, col 42): [################----]
    MOV DH, 10
    MOV DL, 42
    CALL MT_DRAW_ACC_BAR

    ; Performance Rating (row 12, col 42)
    MOV DH, 12
    MOV DL, 42
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_RATING
    CALL MT_DRAW_STR_AT_ADV
    CALL MT_DRAW_RATING

    ; Bottom rule (row 15)
    MOV DH, 15
    MOV DL, 2
    MOV AH, MT_ATTR_BORDER
    LEA SI, MT_MSG_RULE
    CALL MT_DRAW_STR_AT

    ; Feedback message or aborted note (row 17)
    MOV DH, 17
    MOV DL, 4
    CMP BYTE PTR TP_ABORTED, 1
    JNE MT_DR_TIP
    MOV AH, MT_ATTR_WARN
    LEA SI, MT_MSG_ABORTED
    CALL MT_DRAW_STR_AT
    JMP MT_DR_FOOTER

MT_DR_TIP:
    ; Say "Good job!!!" ONLY if 100% accurate with ZERO errors (incl. 0 fixed)
    CMP WORD PTR LAST_ACC, 100
    JNE MT_DR_NOT_PERF
    CMP WORD PTR ERROR_CNT, 0
    JNE MT_DR_NOT_PERF
    MOV AX, TYPED_LEN
    CMP AX, TARGET_LEN
    JNE MT_DR_NOT_PERF
    TEST AX, AX
    JZ MT_DR_NOT_PERF

    MOV AH, MT_ATTR_GOOD
    LEA SI, MT_MSG_PERFECT
    CALL MT_DRAW_STR_AT
    JMP MT_DR_FOOTER

MT_DR_NOT_PERF:
    CMP WORD PTR LAST_ACC, 80
    JAE MT_DR_TIP_NICE
    MOV AH, MT_ATTR_WARN
    LEA SI, MT_MSG_TIP_ACC
    CALL MT_DRAW_STR_AT
    JMP MT_DR_FOOTER

MT_DR_TIP_NICE:
    MOV AH, MT_ATTR_WARN
    LEA SI, MT_MSG_NICE
    CALL MT_DRAW_STR_AT

MT_DR_FOOTER:
    MOV DH, 19
    MOV DL, 4
    MOV AH, MT_ATTR_CYAN
    LEA SI, MT_MSG_PRESS
    CALL MT_DRAW_STR_AT

    ; Place hardware cursor after prompt
    MOV DH, 19
    MOV DL, 33
    CALL MT_SET_CURSOR

    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
MT_DRAW_REPORT ENDP

; ----------------------------------------------------------------------------
; MT_DRAW_TIME - Print elapsed time as "SS.CC s" or "Mm SS s" at (DH, DL)
; IN:  DH = row, DL = col
; OUT: DL = updated col
; NOTE: Preserves AX, BX, CX, DH, SI, DI.
; ----------------------------------------------------------------------------
MT_DRAW_TIME PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    ; Save col in CL (wait: MT_PRINT_UINT preserves CX)
    MOV AX, ELAPSED_SEC
    CMP AX, 60
    JB MT_DT_SEC_ONLY

    ; Split into minutes and seconds
    PUSH DX
    XOR DX, DX
    MOV BX, 60
    DIV BX                      ; AX = minutes, DX = seconds
    MOV CX, DX                  ; CX = seconds
    POP DX

    MOV BL, MT_ATTR_VALUE
    CALL MT_PRINT_UINT
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_UNIT_MIN
    CALL MT_DRAW_STR_AT_ADV

    MOV AX, CX
    MOV BL, MT_ATTR_VALUE
    CALL MT_PRINT_UINT2
    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_UNIT_SEC
    CALL MT_DRAW_STR_AT_ADV
    JMP MT_DT_DONE

MT_DT_SEC_ONLY:
    MOV BL, MT_ATTR_VALUE
    CALL MT_PRINT_UINT

    MOV AL, '.'
    MOV AH, MT_ATTR_VALUE
    CALL MT_PUT_CELL
    INC DL

    MOV AX, ELAPSED_CS
    CMP AX, 99
    JBE MT_DT_CS_OK
    MOV AX, 99
MT_DT_CS_OK:
    MOV BL, MT_ATTR_VALUE
    CALL MT_PRINT_UINT2

    MOV AH, MT_ATTR_LABEL
    LEA SI, MT_MSG_UNIT_SEC
    CALL MT_DRAW_STR_AT_ADV

MT_DT_DONE:
    MOV BL, DL                  ; Return updated col via stack patch
    POP SI
    POP DX
    MOV DL, BL
    POP CX
    POP BX
    POP AX
    RET
MT_DRAW_TIME ENDP

; ----------------------------------------------------------------------------
; MT_DRAW_ACC_BAR - Draw 20-cell ASCII progress bar [#####-----] for LAST_ACC
; IN:  DH = row, DL = start col
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
MT_DRAW_ACC_BAR PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    ; Compute filled count = LAST_ACC / 5 (0..20)
    MOV AX, LAST_ACC
    CMP AX, 100
    JBE MT_AB_OK
    MOV AX, 100
MT_AB_OK:
    MOV BL, 5
    DIV BL                      ; AL = filled (0..20)
    MOV BH, AL                  ; BH = filled count

    ; Choose bar color based on accuracy
    MOV BL, MT_ATTR_GOOD
    CMP WORD PTR LAST_ACC, 90
    JAE MT_AB_CLR
    MOV BL, MT_ATTR_WARN
    CMP WORD PTR LAST_ACC, 70
    JAE MT_AB_CLR
    MOV BL, MT_ATTR_BAD
MT_AB_CLR:

    MOV AL, '['
    MOV AH, MT_ATTR_DIM
    CALL MT_PUT_CELL
    INC DL

    XOR CH, CH                  ; Current bar slot (0..19)
    MOV CL, 20
MT_AB_LOOP:
    CMP CH, BH
    JB MT_AB_FILL
    MOV AL, '-'
    MOV AH, MT_ATTR_DIM
    CALL MT_PUT_CELL
    JMP MT_AB_NEXT
MT_AB_FILL:
    MOV AL, '#'
    MOV AH, BL
    CALL MT_PUT_CELL
MT_AB_NEXT:
    INC DL
    INC CH
    DEC CL
    JNZ MT_AB_LOOP

    MOV AL, ']'
    MOV AH, MT_ATTR_DIM
    CALL MT_PUT_CELL

    POP DX
    POP CX
    POP BX
    POP AX
    RET
MT_DRAW_ACC_BAR ENDP

; ----------------------------------------------------------------------------
; MT_DRAW_RATING - Display performance tier from accuracy AND speed at (DH, DL)
;   Calibrated for emu8086's 16-byte keyboard buffer & emulation speed:
;   Points (0..100) = (LAST_ACC * 7) / 10 + min(LAST_WPM, 15) * 2
;   >= 90 Pro Typist, >= 75 Advanced, >= 60 Intermediate, >= 40 Beginner,
;   otherwise Keep Practicing
; IN:  LAST_ACC, LAST_WPM, DH = row, DL = col
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
MT_DRAW_RATING PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    ; Speed gives up to 30 points (saturates at 15 WPM for emu8086)
    MOV BX, LAST_WPM
    CMP BX, 15
    JBE MT_DRT_WPM_OK
    MOV BX, 15
MT_DRT_WPM_OK:
    SHL BX, 1                   ; BX = min(LAST_WPM, 15) * 2 (0..30)

    ; Accuracy gives up to 70 points: (LAST_ACC * 7) / 10 (8-bit ops keep DX intact)
    MOV AX, LAST_ACC
    CMP AX, 100
    JBE MT_DRT_ACC_OK
    MOV AX, 100
MT_DRT_ACC_OK:
    MOV CL, 7
    MUL CL                      ; AX = AL * 7 (0..700)
    MOV CL, 10
    DIV CL                      ; AL = AX / 10 (0..70), AH = remainder
    XOR AH, AH
    ADD AX, BX                  ; AX = total points (0..100)

    CMP AX, 90
    JAE MT_DRT_PRO
    CMP AX, 75
    JAE MT_DRT_FAST
    CMP AX, 60
    JAE MT_DRT_INT
    CMP AX, 40
    JAE MT_DRT_BEG

    MOV AH, MT_ATTR_BAD
    LEA SI, MT_MSG_R_PRAC
    JMP MT_DRT_PRINT

MT_DRT_BEG:
    MOV AH, MT_ATTR_CYAN
    LEA SI, MT_MSG_R_BEG
    JMP MT_DRT_PRINT

MT_DRT_INT:
    MOV AH, MT_ATTR_WARN
    LEA SI, MT_MSG_R_INT
    JMP MT_DRT_PRINT

MT_DRT_FAST:
    MOV AH, MT_ATTR_GOOD
    LEA SI, MT_MSG_R_FAST
    JMP MT_DRT_PRINT

MT_DRT_PRO:
    MOV AH, MT_ATTR_GOOD
    LEA SI, MT_MSG_R_PRO

MT_DRT_PRINT:
    CALL MT_DRAW_STR_AT

    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
MT_DRAW_RATING ENDP

; ----------------------------------------------------------------------------
; MT_PRINT_UINT - Print unsigned 16-bit integer (0..65535) at (DH, DL)
; IN:  AX = value, DH = row, DL = col, BL = attribute
; OUT: DL = updated col after last digit
; NOTE: Preserves AX, BX, CX, DH, SI, DI.
; ----------------------------------------------------------------------------
MT_PRINT_UINT PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV SI, DX                  ; Save DH (row), DL (col)
    MOV CL, BL                  ; Save attribute in CL
    MOV BX, 10
    XOR CH, CH                  ; Digit count

    TEST AX, AX
    JNZ MT_PU_DIV
    MOV AL, '0'
    MOV AH, CL
    CALL MT_PUT_CELL
    INC DL
    JMP MT_PU_DONE

MT_PU_DIV:
    XOR DX, DX                  ; Clear high word before 16-bit DIV
    DIV BX                      ; AX = quot, DX = rem (0..9)
    PUSH DX
    INC CH
    TEST AX, AX
    JNZ MT_PU_DIV

    MOV DX, SI                  ; Restore DH (row), DL (col)
MT_PU_OUT:
    POP AX                      ; AL = digit (0..9)
    ADD AL, '0'
    MOV AH, CL
    CALL MT_PUT_CELL
    INC DL
    DEC CH
    JNZ MT_PU_OUT

MT_PU_DONE:
    MOV BL, DL                  ; Preserve updated col
    POP SI
    POP DX                      ; Restore caller DH
    MOV DL, BL                  ; Return updated col in DL
    POP CX
    POP BX
    POP AX
    RET
MT_PRINT_UINT ENDP

; ----------------------------------------------------------------------------
; MT_PRINT_UINT2 - Print unsigned byte value (0..99, clamped) as 2 digits
; IN:  AX = value, DH = row, DL = col, BL = attribute
; OUT: DL = updated col (+2)
; NOTE: Preserves AX, BX, CX, DH, SI, DI.
; ----------------------------------------------------------------------------
MT_PRINT_UINT2 PROC
    PUSH AX
    PUSH BX
    PUSH CX

    CMP AX, 99
    JBE MT_PU2_OK
    MOV AX, 99
MT_PU2_OK:
    MOV CL, 10
    DIV CL                      ; AL = tens (0..9), AH = ones (0..9)
    MOV CH, AH
    ADD AL, '0'
    MOV AH, BL
    CALL MT_PUT_CELL
    INC DL

    MOV AL, CH
    ADD AL, '0'
    MOV AH, BL
    CALL MT_PUT_CELL
    INC DL

    POP CX
    POP BX
    POP AX
    RET
MT_PRINT_UINT2 ENDP

; ----------------------------------------------------------------------------
; MT_SET_CURSOR - Move BIOS hardware cursor on page 0
; IN:  DH = row (0..24), DL = col (0..79)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
MT_SET_CURSOR PROC
    PUSH AX
    PUSH BX
    MOV AH, 02H
    XOR BH, BH
    INT 10H
    POP BX
    POP AX
    RET
MT_SET_CURSOR ENDP

; ----------------------------------------------------------------------------
; MT_PUT_CELL - Write single char + attr immediately via BIOS INT 10h/02h+09h
; IN:  DH = row (0..24), DL = col (0..79), AL = char, AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
MT_PUT_CELL PROC
    PUSH AX
    PUSH BX
    PUSH CX

    PUSH AX
    MOV AH, 02H
    XOR BH, BH
    INT 10H
    POP AX

    MOV BL, AH
    MOV AH, 09H
    XOR BH, BH
    MOV CX, 1
    INT 10H

    POP CX
    POP BX
    POP AX
    RET
MT_PUT_CELL ENDP

; ----------------------------------------------------------------------------
; MT_CLEAR_ROW - Clear an entire 80-col row via single INT 10h/09h (CX=80)
; IN:  DH = row (0..24), AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
MT_CLEAR_ROW PROC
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
MT_CLEAR_ROW ENDP

; ----------------------------------------------------------------------------
; MT_DRAW_STR_AT - Draw '$'-terminated string at (DH, DL) with attribute AH
; IN:  DS:SI -> string, DH = row, DL = col, AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
MT_DRAW_STR_AT PROC
    PUSH AX
    PUSH DX
    PUSH SI
    CALL MT_DRAW_STR_AT_ADV
    POP SI
    POP DX
    POP AX
    RET
MT_DRAW_STR_AT ENDP

; ----------------------------------------------------------------------------
; MT_DRAW_STR_AT_ADV - Draw '$'-string via single INT 10h/13h, advances DL
; IN:  DS:SI -> string, DH = row, DL = col, AH = attribute
; OUT: DL = next column after string
; NOTE: Preserves AX, BX, CX, DH, SI, DI.
; ----------------------------------------------------------------------------
MT_DRAW_STR_AT_ADV PROC
    PUSH ES
    PUSH BP
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DI

    MOV BL, AH                  ; Save attr in BL

    ; Find length up to '$' (max 80)
    MOV AX, DS
    MOV ES, AX
    CLD
    MOV DI, SI
    MOV AL, '$'
    MOV CX, 80
    REPNE SCASB
    JNE MT_DSA_FULL
    MOV AX, 79
    SUB AX, CX
    MOV CX, AX
    JMP MT_DSA_DRAW
MT_DSA_FULL:
    MOV CX, 80

MT_DSA_DRAW:
    TEST CX, CX
    JZ MT_DSA_DONE
    MOV BP, SI
    XOR BH, BH
    MOV AX, 1300H               ; AL=00h: don't move cursor, attr in BL
    INT 10H
    ADD DL, CL

MT_DSA_DONE:
    POP DI
    POP CX
    POP BX
    POP AX
    POP BP
    POP ES
    RET
MT_DRAW_STR_AT_ADV ENDP
