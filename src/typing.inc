; ============================================================================
; Feature 3 (Member 2): Real-Time Typing and Error Detection
; ============================================================================
; Responsibilities:
; - Display TARGET_TEXT to the user
; - Capture keystrokes in real time and record start/end time (INT 21H AH=2CH)
; - Compare typed characters against TARGET_TEXT
; - Detect incorrect, missing, and extra characters with immediate feedback
; - Store results in TYPED_TEXT, TYPED_LEN, CORRECT_CNT, ERROR_CNT, ELAPSED_SEC
; ============================================================================

RUN_TYPING_SESSION PROC
    LEA DX, STUB_TYPING
    MOV AH, 09H
    INT 21H
    RET
RUN_TYPING_SESSION ENDP
