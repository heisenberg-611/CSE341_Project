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

MENU_LOOP:
    ; Display main menu
    LEA DX, MSG_BANNER
    MOV AH, 09H
    INT 21H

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
    JE EXIT_PROGRAM

    LEA DX, MSG_INVALID
    MOV AH, 09H
    INT 21H
    JMP MENU_LOOP

DO_WORD_TEST:
    CALL GENERATE_WORD_TEST
    CALL RUN_TYPING_SESSION
    CALL ANALYZE_PERFORMANCE
    CALL SAVE_HISTORY
    JMP MENU_LOOP

DO_QUOTE_TEST:
    CALL LOAD_RANDOM_QUOTE
    CALL RUN_TYPING_SESSION
    CALL ANALYZE_PERFORMANCE
    CALL SAVE_HISTORY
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
; Feature Modules (3 Members x 2 Features)
; ============================================================================
INCLUDE 'word_gen.inc'      ; Member 1 - Feature 1
INCLUDE 'quotes.inc'        ; Member 1 - Feature 2
INCLUDE 'typing.inc'        ; Member 2 - Feature 3
INCLUDE 'metrics.inc'       ; Member 2 - Feature 4
INCLUDE 'history.inc'       ; Member 3 - Feature 5
INCLUDE 'leader.inc'        ; Member 3 - Feature 6

END MAIN
