; ============================================================================
; SIGMA - Typing Speed System (CSE341 Microprocessor Project)
; Target Assembler: emu8086 (.MODEL SMALL)
; ============================================================================

.MODEL SMALL
.STACK 100H

.DATA
INCLUDE 'shared_data.inc'

.CODE
MAIN PROC
    MOV AX, @DATA
    MOV DS, AX

AUTH_GATE:
    ; Nobody reaches the main menu without logging in or signing up
    LEA DX, MSG_BANNER
    MOV AH, 09H
    INT 21H
    CALL AUTH_MENU
    CMP WORD PTR CUR_USER_LEN, 0
    JNE MENU_LOOP
    JMP EXIT_PROGRAM            ; User chose Exit

MENU_LOOP:
    ; Display main menu
    LEA DX, MSG_BANNER
    MOV AH, 09H
    INT 21H

    CALL PRINT_CUR_USER

    LEA DX, MSG_MENU
    MOV AH, 09H
    INT 21H

    ; Read user choice
    MOV AH, 01H
    INT 21H

    CMP AL, '1'
    JE DO_WORD_TEST
    CMP AL, '2'
    JE DO_QUOTE_TEST
    CMP AL, '3'
    JE DO_HISTORY
    CMP AL, '4'
    JE DO_LEADERBOARD
    CMP AL, '5'
    JE DO_LOGOUT
    CMP AL, '6'
    JE DO_EXIT

    LEA DX, MSG_INVALID
    MOV AH, 09H
    INT 21H
    JMP MENU_LOOP

DO_EXIT:
    JMP EXIT_PROGRAM

DO_LOGOUT:
    CALL LOGOUT_USER
    JMP AUTH_GATE

DO_WORD_TEST:
    CALL GENERATE_WORD_TEST
    CMP WORD PTR TARGET_LEN, 0
    JNE DO_WORD_RUN
    JMP MENU_LOOP
DO_WORD_RUN:
    CALL RUN_TYPING_SESSION
    CALL ANALYZE_PERFORMANCE
    CALL SAVE_HISTORY
    CALL UPDATE_LEADERBOARD
    JMP MENU_LOOP

DO_QUOTE_TEST:
    CALL LOAD_RANDOM_QUOTE
    CMP WORD PTR TARGET_LEN, 0
    JNE DO_QUOTE_RUN
    JMP MENU_LOOP
DO_QUOTE_RUN:
    CALL RUN_TYPING_SESSION
    CALL ANALYZE_PERFORMANCE
    CALL SAVE_HISTORY
    CALL UPDATE_LEADERBOARD
    JMP MENU_LOOP

DO_HISTORY:
    CALL SHOW_HISTORY_AND_GRAPH
    JMP MENU_LOOP

DO_LEADERBOARD:
    CALL SHOW_LEADERBOARD
    JMP MENU_LOOP

EXIT_PROGRAM:
    LEA DX, MSG_EXIT
    MOV AH, 09H
    INT 21H

    MOV AX, 4C00H
    INT 21H
MAIN ENDP

; ============================================================================
; Feature Modules (Shared User Accounts + 3 Members x 2 Features)
; ============================================================================
INCLUDE 'auth.inc'          ; Shared   - Sign up, log in, log out
INCLUDE 'word_gen.inc'      ; Dhrubojyoti - Feature 1
INCLUDE 'quotes.inc'        ; Dhrubojyoti - Feature 2
INCLUDE 'typing.inc'        ; Tasnim - Feature 3
INCLUDE 'metrics.inc'       ; Tasnim - Feature 4
INCLUDE 'history.inc'       ; Tutul - Feature 5
INCLUDE 'leader.inc'        ; Tutul - Feature 6

END MAIN
