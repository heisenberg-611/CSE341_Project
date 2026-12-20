; ============================================================================
; Feature 2 (Member 1): Quote-Based Typing Challenge
; ============================================================================
; Responsibilities:
; - Open and read QUOTES.TXT using DOS INT 21H
; - Select a random quote from the file
; - Populate TARGET_TEXT and TARGET_LEN for the typing session
; ============================================================================

LOAD_RANDOM_QUOTE PROC
    LEA DX, STUB_QUOTES
    MOV AH, 09H
    INT 21H
    RET
LOAD_RANDOM_QUOTE ENDP
