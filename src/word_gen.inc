; ============================================================================
; Feature 1 (Member 1): Random Word Generation and Test Mode Selection
; ============================================================================
; Public Entry Point:
;   GENERATE_WORD_TEST
;
; Responsibilities:
; - Prompt user for test mode (Word Count mode or Time Limit mode)
; - Open and read C:\WORDS.TXT via DOS INT 21H (3Dh / 3Fh / 3Eh)
; - Parse all words into WG_WORD_OFF / WG_WORD_LEN index arrays
; - Seed a 16-bit xorshift PRNG from system clock + BIOS ticks + salt
; - Randomly assemble space-separated words into TARGET_TEXT (<= 255 chars)
;   without repeating the same word back-to-back, and set TARGET_LEN
;
; All data/constants live in src/shared_data.inc (no .DATA/.CODE switches).
; All internal labels and helper PROCs use the WG_ prefix.
; ============================================================================

; ----------------------------------------------------------------------------
; GENERATE_WORD_TEST - Interactive mode setup + random word test generator
; IN:  None (reads C:\WORDS.TXT via FILE_WORDS)
; OUT: TARGET_TEXT, TARGET_LEN (0 if cancelled or file error),
;      WG_TEST_MODE, WG_WORD_GOAL, WG_TIME_LIMIT, WG_GEN_COUNT
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
GENERATE_WORD_TEST PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI
    PUSH ES

    ; Reset shared target state and mode outputs
    MOV WORD PTR TARGET_LEN, 0
    MOV BYTE PTR WG_TEST_MODE, 0
    MOV WORD PTR WG_TIME_LIMIT, 0
    MOV WORD PTR WG_GEN_COUNT, 0

    ; Clear TARGET_TEXT buffer (256 bytes = 128 words)
    MOV AX, DS
    MOV ES, AX
    CLD
    LEA DI, TARGET_TEXT
    XOR AX, AX
    MOV CX, 128
    REP STOSW

    ; Step 1: Ask user for test mode (Word Count / Time Limit / Back)
    CALL WG_SELECT_MODE
    CMP AL, 0
    JE WG_GWT_DONE              ; User chose Back to Main Menu

    ; Step 2: Load and index words from C:\WORDS.TXT
    CALL WG_LOAD_WORDS
    CMP AX, 0
    JNE WG_GWT_HAVE_WORDS

    ; File missing/unreadable or no words parsed -> wait for key and return
    LEA DX, WG_MSG_ERR_WAIT
    MOV AH, 09H
    INT 21H
    MOV AH, 00H
    INT 16H
    JMP WG_GWT_DONE

WG_GWT_HAVE_WORDS:
    ; Step 3: Seed PRNG and build randomized TARGET_TEXT
    CALL WG_SEED_RNG
    CALL WG_BUILD_TARGET

    ; Step 4: Print summary and pause briefly before typing screen clears
    CALL WG_PRINT_SUMMARY
    MOV AH, 00H
    INT 16H

WG_GWT_DONE:
    POP ES
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
GENERATE_WORD_TEST ENDP

; ----------------------------------------------------------------------------
; WG_SELECT_MODE - Prompt for test mode and sub-option
; IN:  None
; OUT: AL = 1 if a valid mode was chosen, 0 if cancelled (Back to Menu)
;      Sets WG_TEST_MODE, WG_WORD_GOAL, WG_TIME_LIMIT.
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
WG_SELECT_MODE PROC
    PUSH DX

    LEA DX, WG_MSG_HDR
    MOV AH, 09H
    INT 21H

WG_SM_LOOP:
    LEA DX, WG_MSG_MODE
    MOV AH, 09H
    INT 21H

    MOV AH, 01H
    INT 21H

    CMP AL, '1'
    JE WG_SM_WORD_MODE
    CMP AL, '2'
    JE WG_SM_TIME_MODE
    CMP AL, '3'
    JE WG_SM_CANCEL
    CMP AL, 1BH                 ; Esc also cancels cleanly
    JE WG_SM_CANCEL

    LEA DX, WG_MSG_BAD_OPT
    MOV AH, 09H
    INT 21H
    JMP WG_SM_LOOP

WG_SM_WORD_MODE:
    MOV BYTE PTR WG_TEST_MODE, 1
    MOV WORD PTR WG_TIME_LIMIT, 0
    CALL WG_SELECT_COUNT
    MOV AL, 1
    JMP WG_SM_RET

WG_SM_TIME_MODE:
    MOV BYTE PTR WG_TEST_MODE, 2
    CALL WG_SELECT_TIME
    MOV AL, 1
    JMP WG_SM_RET

WG_SM_CANCEL:
    MOV BYTE PTR WG_TEST_MODE, 0
    XOR AL, AL

WG_SM_RET:
    POP DX
    RET
WG_SELECT_MODE ENDP

; ----------------------------------------------------------------------------
; WG_SELECT_COUNT - Prompt for word count (5 / 10 / 20 / 30)
; OUT: Sets WG_WORD_GOAL.
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
WG_SELECT_COUNT PROC
    PUSH AX
    PUSH DX

WG_SC_LOOP:
    LEA DX, WG_MSG_COUNT
    MOV AH, 09H
    INT 21H

    MOV AH, 01H
    INT 21H

    CMP AL, '1'
    JE WG_SC_5
    CMP AL, '2'
    JE WG_SC_10
    CMP AL, '3'
    JE WG_SC_20
    CMP AL, '4'
    JE WG_SC_30

    LEA DX, WG_MSG_BAD_OPT
    MOV AH, 09H
    INT 21H
    JMP WG_SC_LOOP

WG_SC_5:
    MOV WORD PTR WG_WORD_GOAL, 5
    JMP WG_SC_DONE
WG_SC_10:
    MOV WORD PTR WG_WORD_GOAL, 10
    JMP WG_SC_DONE
WG_SC_20:
    MOV WORD PTR WG_WORD_GOAL, 20
    JMP WG_SC_DONE
WG_SC_30:
    MOV WORD PTR WG_WORD_GOAL, 30

WG_SC_DONE:
    POP DX
    POP AX
    RET
WG_SELECT_COUNT ENDP

; ----------------------------------------------------------------------------
; WG_SELECT_TIME - Prompt for time limit (15s / 30s / 60s) and map word count
; OUT: Sets WG_TIME_LIMIT and WG_WORD_GOAL.
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
WG_SELECT_TIME PROC
    PUSH AX
    PUSH DX

WG_ST_LOOP:
    LEA DX, WG_MSG_TIME
    MOV AH, 09H
    INT 21H

    MOV AH, 01H
    INT 21H

    CMP AL, '1'
    JE WG_ST_15
    CMP AL, '2'
    JE WG_ST_30
    CMP AL, '3'
    JE WG_ST_60

    LEA DX, WG_MSG_BAD_OPT
    MOV AH, 09H
    INT 21H
    JMP WG_ST_LOOP

WG_ST_15:
    MOV WORD PTR WG_TIME_LIMIT, 15
    MOV WORD PTR WG_WORD_GOAL, 15
    JMP WG_ST_DONE
WG_ST_30:
    MOV WORD PTR WG_TIME_LIMIT, 30
    MOV WORD PTR WG_WORD_GOAL, 25
    JMP WG_ST_DONE
WG_ST_60:
    MOV WORD PTR WG_TIME_LIMIT, 60
    MOV WORD PTR WG_WORD_GOAL, 35

WG_ST_DONE:
    POP DX
    POP AX
    RET
WG_SELECT_TIME ENDP

; ----------------------------------------------------------------------------
; WG_LOAD_WORDS - Read C:\WORDS.TXT into WG_FILE_BUF and parse word index
; IN:  FILE_WORDS ASCIIZ path
; OUT: AX = WG_WORD_CNT (0 on open/read error or empty word list)
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
WG_LOAD_WORDS PROC
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV WORD PTR WG_FILE_HDL, 0
    MOV WORD PTR WG_FILE_LEN, 0
    MOV WORD PTR WG_WORD_CNT, 0

    ; Open C:\WORDS.TXT read-only (INT 21h / AH=3Dh, AL=00h)
    MOV AH, 3DH
    MOV AL, 00H
    LEA DX, FILE_WORDS
    INT 21H
    JC WG_LW_OPEN_ERR

    MOV WG_FILE_HDL, AX
    XOR SI, SI                  ; SI = total bytes read so far

WG_LW_READ_LOOP:
    MOV CX, WG_BUF_SIZE
    SUB CX, SI                  ; Remaining space in WG_FILE_BUF
    JZ WG_LW_CLOSE              ; Buffer full

    MOV AH, 3FH
    MOV BX, WG_FILE_HDL
    LEA DX, WG_FILE_BUF
    ADD DX, SI
    INT 21H
    JC WG_LW_READ_ERR

    TEST AX, AX                 ; AX == 0 means EOF
    JZ WG_LW_CLOSE

    ADD SI, AX
    JMP WG_LW_READ_LOOP

WG_LW_CLOSE:
    MOV WG_FILE_LEN, SI

    ; Close file handle safely
    MOV BX, WG_FILE_HDL
    TEST BX, BX
    JZ WG_LW_AFTER_CLOSE
    MOV AH, 3EH
    INT 21H
    MOV WORD PTR WG_FILE_HDL, 0

WG_LW_AFTER_CLOSE:
    CALL WG_PARSE_WORDS
    MOV AX, WG_WORD_CNT
    TEST AX, AX
    JNZ WG_LW_RET

    LEA DX, WG_MSG_EMPTY
    MOV AH, 09H
    INT 21H
    XOR AX, AX
    JMP WG_LW_RET

WG_LW_READ_ERR:
    ; Close open handle before reporting error
    MOV BX, WG_FILE_HDL
    TEST BX, BX
    JZ WG_LW_OPEN_ERR
    MOV AH, 3EH
    INT 21H
    MOV WORD PTR WG_FILE_HDL, 0

WG_LW_OPEN_ERR:
    LEA DX, WG_MSG_FILE_ERR
    MOV AH, 09H
    INT 21H
    XOR AX, AX

WG_LW_RET:
    POP SI
    POP DX
    POP CX
    POP BX
    RET
WG_LOAD_WORDS ENDP

; ----------------------------------------------------------------------------
; WG_PARSE_WORDS - Index non-comment words in WG_FILE_BUF[0..WG_FILE_LEN-1]
; IN:  WG_FILE_BUF, WG_FILE_LEN
; OUT: WG_WORD_CNT, WG_WORD_OFF[], WG_WORD_LEN[]
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
WG_PARSE_WORDS PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    MOV WORD PTR WG_WORD_CNT, 0
    XOR SI, SI                  ; SI = current byte index in WG_FILE_BUF
    MOV CX, WG_FILE_LEN
    TEST CX, CX
    JZ WG_PW_DONE

WG_PW_SKIP_WS:
    CMP SI, CX
    JAE WG_PW_DONE

    MOV AL, WG_FILE_BUF[SI]
    CMP AL, '#'                 ; Skip comment line starting with '#'
    JE WG_PW_SKIP_COMMENT
    CMP AL, 21H                 ; Whitespace or control char (<= ' ')
    JB WG_PW_ADV_WS
    CMP AL, 7EH                 ; Non-printable (> '~')
    JA WG_PW_ADV_WS
    JMP WG_PW_START_WORD

WG_PW_ADV_WS:
    INC SI
    JMP WG_PW_SKIP_WS

WG_PW_SKIP_COMMENT:
    INC SI
    CMP SI, CX
    JAE WG_PW_DONE
    MOV AL, WG_FILE_BUF[SI]
    CMP AL, 0AH                 ; Stop skipping at LF
    JNE WG_PW_SKIP_COMMENT
    INC SI
    JMP WG_PW_SKIP_WS

WG_PW_START_WORD:
    ; Stop indexing if we reached WG_MAX_WORDS
    MOV DI, WG_WORD_CNT
    CMP DI, WG_MAX_WORDS
    JAE WG_PW_DONE

    MOV DX, SI                  ; DX = start offset of this word
    XOR BX, BX                  ; BX = length of this word

WG_PW_SCAN_WORD:
    CMP SI, CX
    JAE WG_PW_SAVE_WORD

    MOV AL, WG_FILE_BUF[SI]
    CMP AL, 21H                 ; Delimiter (space, CR, LF, tab)
    JB WG_PW_SAVE_WORD
    CMP AL, 7EH
    JA WG_PW_SAVE_WORD

    INC SI
    INC BX
    JMP WG_PW_SCAN_WORD

WG_PW_SAVE_WORD:
    TEST BX, BX
    JZ WG_PW_SKIP_WS

    ; Clamp individual word length to WG_MAX_WORD_LEN (24)
    CMP BX, WG_MAX_WORD_LEN
    JBE WG_PW_LEN_OK
    MOV BX, WG_MAX_WORD_LEN
WG_PW_LEN_OK:

    ; Store WG_WORD_OFF[DI] = DX and WG_WORD_LEN[DI] = BL
    MOV WG_WORD_LEN[DI], BL
    SHL DI, 1                   ; Word array index = DI * 2
    MOV WG_WORD_OFF[DI], DX

    INC WORD PTR WG_WORD_CNT
    JMP WG_PW_SKIP_WS

WG_PW_DONE:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
WG_PARSE_WORDS ENDP

; ----------------------------------------------------------------------------
; WG_SEED_RNG - Mix DOS time + BIOS clock ticks + run salt into WG_RNG_SEED
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
WG_SEED_RNG PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    ; DOS Get Time: CH=hr, CL=min, DH=sec, DL=1/100s
    MOV AH, 2CH
    INT 21H
    MOV BX, CX
    XOR BX, DX

    ; BIOS Get Clock Ticks: CX:DX = ticks since midnight (ignore AL per quirk)
    MOV AH, 00H
    INT 1AH
    XOR BX, DX
    XOR BX, CX

    ; Mix with previous seed and incrementing salt so immediate retries differ
    INC WORD PTR WG_RNG_SALT
    MOV AX, WG_RNG_SEED
    XOR AX, BX
    ADD AX, WG_RNG_SALT
    TEST AX, AX
    JNZ WG_SR_STORE
    MOV AX, 0ACE1H              ; xorshift seed must never be 0

WG_SR_STORE:
    MOV WG_RNG_SEED, AX

    ; Warm up PRNG twice to diffuse low-entropy clock bits
    CALL WG_NEXT_RAND
    CALL WG_NEXT_RAND

    POP DX
    POP CX
    POP BX
    POP AX
    RET
WG_SEED_RNG ENDP

; ----------------------------------------------------------------------------
; WG_NEXT_RAND - Advance 16-bit xorshift PRNG (pure 8086, period 65535)
; OUT: AX = next pseudo-random 16-bit unsigned integer (1..65535)
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
WG_NEXT_RAND PROC
    PUSH BX
    PUSH CX

    MOV AX, WG_RNG_SEED
    TEST AX, AX
    JNZ WG_NR_OK
    MOV AX, 0ACE1H
WG_NR_OK:
    ; x ^= x << 7
    MOV BX, AX
    MOV CL, 7
    SHL BX, CL
    XOR AX, BX

    ; x ^= x >> 9
    MOV BX, AX
    MOV CL, 9
    SHR BX, CL
    XOR AX, BX

    ; x ^= x << 8
    MOV BX, AX
    MOV CL, 8
    SHL BX, CL
    XOR AX, BX

    TEST AX, AX
    JNZ WG_NR_SAVE
    MOV AX, 0ACE1H
WG_NR_SAVE:
    MOV WG_RNG_SEED, AX

    POP CX
    POP BX
    RET
WG_NEXT_RAND ENDP

; ----------------------------------------------------------------------------
; WG_RAND_INDEX - Pick random word index in [0 .. WG_WORD_CNT - 1]
; OUT: AX = random index (avoids repeating WG_LAST_IDX when WG_WORD_CNT > 1)
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
WG_RAND_INDEX PROC
    PUSH BX
    PUSH DX

    MOV BX, WG_WORD_CNT
    TEST BX, BX
    JZ WG_RI_ZERO

    CALL WG_NEXT_RAND
    XOR DX, DX                  ; Clear DX before 16-bit unsigned DIV
    DIV BX                      ; DX = AX mod WG_WORD_CNT (0 .. BX-1)
    MOV AX, DX

    ; Avoid picking the exact same word twice in a row when > 1 word exists
    CMP BX, 1
    JBE WG_RI_STORE
    CMP AX, WG_LAST_IDX
    JNE WG_RI_STORE

    INC AX
    CMP AX, BX
    JB WG_RI_STORE
    XOR AX, AX

WG_RI_STORE:
    MOV WG_LAST_IDX, AX
    JMP WG_RI_RET

WG_RI_ZERO:
    XOR AX, AX

WG_RI_RET:
    POP DX
    POP BX
    RET
WG_RAND_INDEX ENDP

; ----------------------------------------------------------------------------
; WG_BUILD_TARGET - Concatenate WG_WORD_GOAL random words into TARGET_TEXT
; IN:  WG_WORD_GOAL, WG_WORD_CNT, WG_WORD_OFF[], WG_WORD_LEN[], WG_FILE_BUF
; OUT: TARGET_TEXT, TARGET_LEN, WG_GEN_COUNT
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
WG_BUILD_TARGET PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI
    PUSH ES

    MOV AX, DS
    MOV ES, AX
    CLD

    MOV WORD PTR TARGET_LEN, 0
    MOV WORD PTR WG_GEN_COUNT, 0
    MOV WORD PTR WG_LAST_IDX, 0FFFFH

    XOR DI, DI                  ; DI = current write offset in TARGET_TEXT
    MOV DX, WG_WORD_GOAL        ; DX = remaining words to append
    TEST DX, DX
    JZ WG_BT_DONE

WG_BT_LOOP:
    ; Pick random word index -> AX
    CALL WG_RAND_INDEX
    MOV BX, AX

    ; Load word length into CX (zero-extended)
    XOR CH, CH
    MOV CL, WG_WORD_LEN[BX]
    TEST CX, CX
    JZ WG_BT_NEXT               ; Safety guard against 0-length entry

    ; Calculate needed bytes: CX (+ 1 space if DI > 0)
    MOV AX, CX
    TEST DI, DI
    JZ WG_BT_CHK_FIT
    INC AX                      ; Account for separating space

WG_BT_CHK_FIT:
    MOV SI, DI
    ADD SI, AX
    CMP SI, WG_MAX_TARGET       ; Must stay <= 255 bytes
    JA WG_BT_DONE               ; Stop cleanly rather than truncating a word

    ; Insert separating space if not the first word
    TEST DI, DI
    JZ WG_BT_COPY_WORD
    MOV BYTE PTR TARGET_TEXT[DI], ' '
    INC DI

WG_BT_COPY_WORD:
    ; Source pointer = OFFSET WG_FILE_BUF + WG_WORD_OFF[BX * 2]
    SHL BX, 1
    LEA SI, WG_FILE_BUF
    ADD SI, WG_WORD_OFF[BX]

    ; Destination pointer = OFFSET TARGET_TEXT + DI
    PUSH DI
    MOV AX, DI
    LEA DI, TARGET_TEXT
    ADD DI, AX
    REP MOVSB
    POP DI

    ; Advance DI by word length (re-read length via BX/2)
    SHR BX, 1
    XOR AX, AX
    MOV AL, WG_WORD_LEN[BX]
    ADD DI, AX

    INC WORD PTR WG_GEN_COUNT

WG_BT_NEXT:
    DEC DX
    JNZ WG_BT_LOOP

WG_BT_DONE:
    MOV TARGET_LEN, DI
    ; Null-terminate TARGET_TEXT[DI] (TARGET_TEXT has 256 bytes, DI <= 255)
    MOV BYTE PTR TARGET_TEXT[DI], 0

    POP ES
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
WG_BUILD_TARGET ENDP

; ----------------------------------------------------------------------------
; WG_PRINT_SUMMARY - Display loaded/generated counts & selected test mode
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
WG_PRINT_SUMMARY PROC
    PUSH AX
    PUSH DX

    LEA DX, WG_MSG_READY_1
    MOV AH, 09H
    INT 21H

    MOV AX, WG_WORD_CNT
    CALL WG_PRINT_UINT

    LEA DX, WG_MSG_READY_2
    MOV AH, 09H
    INT 21H

    MOV AX, WG_GEN_COUNT
    CALL WG_PRINT_UINT

    LEA DX, WG_MSG_READY_3
    MOV AH, 09H
    INT 21H

    MOV AX, TARGET_LEN
    CALL WG_PRINT_UINT

    LEA DX, WG_MSG_READY_4
    MOV AH, 09H
    INT 21H

    CMP BYTE PTR WG_TEST_MODE, 2
    JE WG_PS_TIMED

    LEA DX, WG_MSG_WC_MODE
    MOV AH, 09H
    INT 21H
    JMP WG_PS_PRESS

WG_PS_TIMED:
    LEA DX, WG_MSG_TIMED_1
    MOV AH, 09H
    INT 21H

    MOV AX, WG_TIME_LIMIT
    CALL WG_PRINT_UINT

    LEA DX, WG_MSG_TIMED_2
    MOV AH, 09H
    INT 21H

WG_PS_PRESS:
    LEA DX, WG_MSG_PRESS
    MOV AH, 09H
    INT 21H

    POP DX
    POP AX
    RET
WG_PRINT_SUMMARY ENDP

; ----------------------------------------------------------------------------
; WG_PRINT_UINT - Print unsigned 16-bit integer in AX to stdout (INT 21h/02h)
; IN:  AX = unsigned value (0..65535)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
WG_PRINT_UINT PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    XOR CX, CX
    MOV BX, 10

    TEST AX, AX
    JNZ WG_PU_DIV
    MOV DL, '0'
    MOV AH, 02H
    INT 21H
    JMP WG_PU_DONE

WG_PU_DIV:
    XOR DX, DX
    DIV BX                      ; AX = quotient, DX = remainder (0..9)
    PUSH DX
    INC CX
    TEST AX, AX
    JNZ WG_PU_DIV

WG_PU_OUT:
    POP DX
    ADD DL, '0'
    MOV AH, 02H
    INT 21H
    LOOP WG_PU_OUT

WG_PU_DONE:
    POP DX
    POP CX
    POP BX
    POP AX
    RET
WG_PRINT_UINT ENDP
