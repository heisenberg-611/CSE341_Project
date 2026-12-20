; ============================================================================
; Feature 6 (Member 3): Leaderboard and User Ranking System
; ============================================================================
; Responsibilities:
; - Read user records from LEADER.TXT
; - Compute combined speed-and-accuracy score for each user
; - Sort participants in descending order (e.g., Bubble / Selection Sort)
; - Display the ranked top-performing users
; ============================================================================

SHOW_LEADERBOARD PROC
    LEA DX, STUB_LEADER
    MOV AH, 09H
    INT 21H
    RET
SHOW_LEADERBOARD ENDP
