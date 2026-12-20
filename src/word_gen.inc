; ============================================================================
; Feature 1 (Member 1): Random Word Generation and Test Mode Selection
; ============================================================================
; Responsibilities:
; - Prompt user for test mode (word count vs. time limit)
; - Open and read WORDS.TXT using DOS INT 21H (AH=3DH, 3FH, 3EH)
; - Randomly select words (e.g., seeded from system clock INT 21H AH=2CH)
; - Populate TARGET_TEXT and TARGET_LEN
; ============================================================================

GENERATE_WORD_TEST PROC
    LEA DX, STUB_WORD_GEN
    MOV AH, 09H
    INT 21H
    RET
GENERATE_WORD_TEST ENDP
