; ============================================================================
; Feature 4 (Member 2): Typing Performance Measurement and Analysis
; ============================================================================
; Responsibilities:
; - Calculate Words Per Minute (WPM) from CORRECT_CNT / TYPED_LEN and ELAPSED_SEC
; - Calculate typing accuracy percentage
; - Display WPM, accuracy, correct/incorrect counts, and completion time
; - Store computed values in LAST_WPM and LAST_ACC
; ============================================================================

ANALYZE_PERFORMANCE PROC
    LEA DX, STUB_METRICS
    MOV AH, 09H
    INT 21H
    RET
ANALYZE_PERFORMANCE ENDP
