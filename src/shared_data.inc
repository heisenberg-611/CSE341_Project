; ============================================================================
; shared_data.inc - Shared strings, file names, and buffers (.DATA segment)
; ============================================================================

; --- UI Messages ---
MSG_BANNER  DB 0DH, 0AH, '========================================', 0DH, 0AH
            DB '      SIGMA - Typing Speed System       ', 0DH, 0AH
            DB '========================================', 0DH, 0AH, '$'

MSG_MENU    DB 0DH, 0AH, '1. Word Typing Test (Word Count / Timed)'
            DB 0DH, 0AH, '2. Quote-Based Typing Challenge'
            DB 0DH, 0AH, '3. Personal Best, History & Progress Graph'
            DB 0DH, 0AH, '4. Leaderboard & User Rankings'
            DB 0DH, 0AH, '5. Exit'
            DB 0DH, 0AH, 'Select an option (1-5): $'

MSG_INVALID DB 0DH, 0AH, 'Invalid choice. Please try again.', 0DH, 0AH, '$'
MSG_EXIT    DB 0DH, 0AH, 'Thank you for using SIGMA. Goodbye!', 0DH, 0AH, '$'

; --- DOS 8.3 Filenames (place in emu8086\vdrive\C\) ---
FILE_WORDS   DB 'WORDS.TXT', 0
FILE_QUOTES  DB 'QUOTES.TXT', 0
FILE_HISTORY DB 'HISTORY.TXT', 0
FILE_LEADER  DB 'LEADER.TXT', 0

; --- Shared Buffers & Session Metrics ---
TARGET_TEXT  DB 256 DUP(0)   ; Generated words or selected quote
TARGET_LEN   DW 0            ; Length of TARGET_TEXT

TYPED_TEXT   DB 256 DUP(0)   ; User's typed characters
TYPED_LEN    DW 0            ; Length of TYPED_TEXT

CORRECT_CNT  DW 0            ; Number of correct characters
ERROR_CNT    DW 0            ; Number of incorrect/missing/extra characters
ELAPSED_SEC  DW 0            ; Completion time in seconds
LAST_WPM     DW 0            ; Calculated Words Per Minute
LAST_ACC     DW 0            ; Calculated Accuracy (0-100)

; --- Stub Placeholder Messages (replace as features are implemented) ---
STUB_WORD_GEN DB 0DH, 0AH, '[TODO] Feature 1: Random Word Generation & Mode Selection', 0DH, 0AH, '$'
STUB_QUOTES   DB 0DH, 0AH, '[TODO] Feature 2: Quote-Based Typing Challenge', 0DH, 0AH, '$'
STUB_TYPING   DB 0DH, 0AH, '[TODO] Feature 3: Real-Time Typing & Error Detection', 0DH, 0AH, '$'
STUB_METRICS  DB 0DH, 0AH, '[TODO] Feature 4: Typing Performance Measurement & Analysis', 0DH, 0AH, '$'
STUB_HISTORY  DB 0DH, 0AH, '[TODO] Feature 5: Personal Best, History & Progress Graph', 0DH, 0AH, '$'
STUB_LEADER   DB 0DH, 0AH, '[TODO] Feature 6: Leaderboard & User Ranking System', 0DH, 0AH, '$'
