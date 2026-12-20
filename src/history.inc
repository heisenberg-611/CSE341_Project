; ============================================================================
; Feature 5 (Member 3): Personal Best, Typing History and Progress Tracking
; ============================================================================
; Responsibilities:
; - SAVE_HISTORY: Append LAST_WPM and LAST_ACC to HISTORY.TXT
; - SHOW_HISTORY_AND_GRAPH: Read past attempts from HISTORY.TXT,
;   identify personal best performance, and render a text-based
;   improvement graph (ASCII bar/line chart)
; ============================================================================

SAVE_HISTORY PROC
    ; TODO: Persist LAST_WPM and LAST_ACC to HISTORY.TXT
    RET
SAVE_HISTORY ENDP

SHOW_HISTORY_AND_GRAPH PROC
    LEA DX, STUB_HISTORY
    MOV AH, 09H
    INT 21H
    RET
SHOW_HISTORY_AND_GRAPH ENDP
