; ============================================================================
; Feature 1 (Member 1): Random Word Generation and Test Mode Selection
; ============================================================================
; Public Entry Point:
;   GENERATE_WORD_TEST
;
; Fast O(K) Random-Seek Architecture (optimized for emu8086):
; - Instead of reading and parsing every word in C:\WORDS.TXT on each test,
;   opens C:\WORDS.TXT once, queries its byte size with DOS LSEEK (AH=42h/AL=2),
;   and for each requested word seeks to a random byte offset (AH=42h/AL=0),
;   reads only a 64-byte chunk (AH=3Fh), aligns to the next line boundary,
;   and copies that word straight into TARGET_TEXT (<= 255 chars).
; - Scales in O(K) regardless of how large WORDS.TXT is, avoids back-to-back
;   duplicate words, and uses only 64 bytes of scratch buffer in .DATA.
;
; All data/constants live in src/shared_data.inc (no .DATA/.CODE switches).
; All internal labels and helper PROCs use the WG_ prefix.
; ============================================================================

; ----------------------------------------------------------------------------
; GENERATE_WORD_TEST - Interactive mode setup + fast random word generator
; IN:  None (samples C:\WORDS.TXT via FILE_WORDS)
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
    MOV BYTE PTR TARGET_TEXT, 0
    MOV BYTE PTR WG_TEST_MODE, 0
    MOV WORD PTR WG_TIME_LIMIT, 0
    MOV WORD PTR WG_GEN_COUNT, 0

    ; Step 1: Ask user for test mode (Word Count / Time Limit / Back)
    CALL WG_SELECT_MODE
    CMP AL, 0
    JE WG_GWT_DONE              ; User chose Back to Main Menu

    ; Step 2: Open C:\WORDS.TXT and determine file size via LSEEK to EOF
    CALL WG_OPEN_WORDS
    CMP AX, 0
    JNE WG_GWT_OPEN_OK

    LEA DX, WG_MSG_ERR_WAIT
    MOV AH, 09H
    INT 21H
    MOV AH, 00H
    INT 16H
    JMP WG_GWT_DONE

WG_GWT_OPEN_OK:
    ; Step 3: Seed PRNG and sample WG_WORD_GOAL random words directly from file
    CALL WG_SEED_RNG
    CALL WG_BUILD_TARGET

    ; Always close file handle immediately after sampling
    CALL WG_CLOSE_WORDS

    ; Verify at least 1 word was generated (guards comment-only/blank files)
    CMP WORD PTR TARGET_LEN, 0
    JNE WG_GWT_READY

    LEA DX, WG_MSG_EMPTY
    MOV AH, 09H
    INT 21H
    LEA DX, WG_MSG_ERR_WAIT
    MOV AH, 09H
    INT 21H
    MOV AH, 00H
    INT 16H
    JMP WG_GWT_DONE

WG_GWT_READY:
    ; Step 4: Print brief summary and pause before typing screen clears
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
; WG_OPEN_WORDS - Open C:\WORDS.TXT and query its byte length via LSEEK
; OUT: AX = WG_FILE_SIZE (0 on open/seek error or empty file)
;      Leaves WG_FILE_HDL open on success; closes it on failure.
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
WG_OPEN_WORDS PROC
    PUSH BX
    PUSH CX
    PUSH DX

    MOV WORD PTR WG_FILE_HDL, 0
    MOV WORD PTR WG_FILE_SIZE, 0

    ; Open C:\WORDS.TXT read-only (INT 21h / AH=3Dh, AL=00h)
    MOV AH, 3DH
    MOV AL, 00H
    LEA DX, FILE_WORDS
    INT 21H
    JC WG_OW_OPEN_ERR

    MOV WG_FILE_HDL, AX

    ; LSEEK to EOF (AL=02h, CX:DX=0) -> DX:AX = file size in bytes
    MOV AH, 42H
    MOV AL, 02H
    MOV BX, WG_FILE_HDL
    XOR CX, CX
    XOR DX, DX
    INT 21H
    JC WG_OW_SEEK_ERR

    ; Clamp file size to 0FFFFh if > 64 KB
    TEST DX, DX
    JZ WG_OW_CHK_EMPTY
    MOV AX, 0FFFFH

WG_OW_CHK_EMPTY:
    TEST AX, AX
    JZ WG_OW_EMPTY

    MOV WG_FILE_SIZE, AX
    JMP WG_OW_RET

WG_OW_EMPTY:
    CALL WG_CLOSE_WORDS
    LEA DX, WG_MSG_EMPTY
    MOV AH, 09H
    INT 21H
    XOR AX, AX
    JMP WG_OW_RET

WG_OW_SEEK_ERR:
    CALL WG_CLOSE_WORDS

WG_OW_OPEN_ERR:
    LEA DX, WG_MSG_FILE_ERR
    MOV AH, 09H
    INT 21H
    XOR AX, AX

WG_OW_RET:
    POP DX
    POP CX
    POP BX
    RET
WG_OPEN_WORDS ENDP

; ----------------------------------------------------------------------------
; WG_CLOSE_WORDS - Close WG_FILE_HDL if currently open
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
WG_CLOSE_WORDS PROC
    PUSH AX
    PUSH BX

    MOV BX, WG_FILE_HDL
    TEST BX, BX
    JZ WG_CW_DONE
    MOV AH, 3EH
    INT 21H
    MOV WORD PTR WG_FILE_HDL, 0

WG_CW_DONE:
    POP BX
    POP AX
    RET
WG_CLOSE_WORDS ENDP

; ----------------------------------------------------------------------------
; WG_READ_CHUNK_AT - Seek to WG_SEEK_POS and read up to WG_CHUNK_SIZE bytes
; IN:  WG_FILE_HDL, WG_SEEK_POS
; OUT: AX = WG_CHUNK_LEN (0 on seek/read error or EOF)
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
WG_READ_CHUNK_AT PROC
    PUSH BX
    PUSH CX
    PUSH DX

    MOV WORD PTR WG_CHUNK_LEN, 0

    ; LSEEK from start (AL=00h, CX=0, DX=WG_SEEK_POS)
    MOV AH, 42H
    MOV AL, 00H
    MOV BX, WG_FILE_HDL
    XOR CX, CX
    MOV DX, WG_SEEK_POS
    INT 21H
    JC WG_RC_FAIL

    ; Read up to WG_CHUNK_SIZE (64) bytes into WG_CHUNK_BUF
    MOV AH, 3FH
    MOV BX, WG_FILE_HDL
    MOV CX, WG_CHUNK_SIZE
    LEA DX, WG_CHUNK_BUF
    INT 21H
    JC WG_RC_FAIL

    MOV WG_CHUNK_LEN, AX
    JMP WG_RC_RET

WG_RC_FAIL:
    XOR AX, AX

WG_RC_RET:
    POP DX
    POP CX
    POP BX
    RET
WG_READ_CHUNK_AT ENDP

; ----------------------------------------------------------------------------
; WG_SAMPLE_WORD - Pick one random complete word from C:\WORDS.TXT via LSEEK
; IN:  WG_FILE_HDL, WG_FILE_SIZE
; OUT: AX = WG_PICK_LEN (0 if no valid word found),
;      WG_PICK_OFF = start index inside WG_CHUNK_BUF,
;      WG_CUR_OFF  = file byte offset of picked word
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
WG_SAMPLE_WORD PROC
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV WORD PTR WG_PICK_LEN, 0
    MOV BX, WG_FILE_SIZE
    TEST BX, BX
    JZ WG_SW_FAIL

    ; Pick random byte offset in [0 .. WG_FILE_SIZE - 1]
    CALL WG_NEXT_RAND
    XOR DX, DX
    DIV BX                      ; DX = random file offset
    MOV WG_SEEK_POS, DX

    ; Up to 2 passes: pass 1 at random offset; pass 2 wraps to offset 0 if
    ; the random offset landed on the last line of the file.
    MOV CL, 2

WG_SW_TRY_SEEK:
    CALL WG_READ_CHUNK_AT
    TEST AX, AX
    JZ WG_SW_WRAP

    MOV DX, AX                  ; DX = WG_CHUNK_LEN
    XOR SI, SI                  ; SI = scan index inside WG_CHUNK_BUF

    ; If WG_SEEK_POS > 0, skip past the partial line to the next LF (0Ah)
    CMP WORD PTR WG_SEEK_POS, 0
    JE WG_SW_SKIP_WS

WG_SW_FIND_LF:
    CMP SI, DX
    JAE WG_SW_WRAP              ; Reached end of chunk -> wrap to file start
    MOV AL, WG_CHUNK_BUF[SI]
    INC SI
    CMP AL, 0AH
    JNE WG_SW_FIND_LF

WG_SW_SKIP_WS:
    CMP SI, DX
    JAE WG_SW_WRAP
    MOV AL, WG_CHUNK_BUF[SI]
    CMP AL, '#'                 ; Skip comment line
    JE WG_SW_SKIP_CMT
    CMP AL, 21H                 ; Skip space / CR / LF / tab
    JB WG_SW_ADV_WS
    CMP AL, 7EH
    JA WG_SW_ADV_WS
    JMP WG_SW_FOUND_START

WG_SW_ADV_WS:
    INC SI
    JMP WG_SW_SKIP_WS

WG_SW_SKIP_CMT:
    INC SI
    CMP SI, DX
    JAE WG_SW_WRAP
    MOV AL, WG_CHUNK_BUF[SI]
    CMP AL, 0AH
    JNE WG_SW_SKIP_CMT
    INC SI
    JMP WG_SW_SKIP_WS

WG_SW_FOUND_START:
    MOV WG_PICK_OFF, SI
    MOV AX, WG_SEEK_POS
    ADD AX, SI
    MOV WG_CUR_OFF, AX          ; Absolute file offset of this word

    XOR BX, BX                  ; BX = word length
WG_SW_SCAN_WORD:
    CMP SI, DX
    JAE WG_SW_FINISH_WORD
    MOV AL, WG_CHUNK_BUF[SI]
    CMP AL, 21H
    JB WG_SW_FINISH_WORD
    CMP AL, 7EH
    JA WG_SW_FINISH_WORD
    INC SI
    INC BX
    JMP WG_SW_SCAN_WORD

WG_SW_FINISH_WORD:
    TEST BX, BX
    JZ WG_SW_WRAP

    CMP BX, WG_MAX_WORD_LEN
    JBE WG_SW_LEN_OK
    MOV BX, WG_MAX_WORD_LEN
WG_SW_LEN_OK:
    MOV WG_PICK_LEN, BX
    MOV AX, BX
    JMP WG_SW_RET

WG_SW_WRAP:
    DEC CL
    JZ WG_SW_FAIL
    MOV WORD PTR WG_SEEK_POS, 0
    JMP WG_SW_TRY_SEEK

WG_SW_FAIL:
    XOR AX, AX

WG_SW_RET:
    POP SI
    POP DX
    POP CX
    POP BX
    RET
WG_SAMPLE_WORD ENDP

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
; WG_BUILD_TARGET - Sample WG_WORD_GOAL random words directly into TARGET_TEXT
; IN:  WG_FILE_HDL, WG_FILE_SIZE, WG_WORD_GOAL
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
    MOV WORD PTR WG_LAST_OFF, 0FFFFH

    XOR DI, DI                  ; DI = current write offset in TARGET_TEXT
    MOV DX, WG_WORD_GOAL        ; DX = remaining words to append
    TEST DX, DX
    JZ WG_BT_DONE

WG_BT_LOOP:
    ; Sample a random word; retry up to 2 times if it matches WG_LAST_OFF
    MOV BL, 3
WG_BT_PICK:
    CALL WG_SAMPLE_WORD
    TEST AX, AX
    JZ WG_BT_DONE               ; File has no valid words
    MOV CX, WG_CUR_OFF
    CMP CX, WG_LAST_OFF
    JNE WG_BT_PICK_OK
    DEC BL
    JNZ WG_BT_PICK

WG_BT_PICK_OK:
    MOV CX, WG_CUR_OFF
    MOV WG_LAST_OFF, CX

    ; AX = WG_PICK_LEN (1..24); calculate needed bytes (+ 1 space if DI > 0)
    MOV CX, AX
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
    ; Source = OFFSET WG_CHUNK_BUF + WG_PICK_OFF
    LEA SI, WG_CHUNK_BUF
    ADD SI, WG_PICK_OFF

    ; Destination = OFFSET TARGET_TEXT + DI
    PUSH DI
    MOV AX, DI
    LEA DI, TARGET_TEXT
    ADD DI, AX
    REP MOVSB
    POP DI

    ADD DI, WG_PICK_LEN
    INC WORD PTR WG_GEN_COUNT

    DEC DX
    JNZ WG_BT_LOOP

WG_BT_DONE:
    MOV TARGET_LEN, DI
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
; WG_PRINT_SUMMARY - Display generated word/char counts & selected test mode
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
WG_PRINT_SUMMARY PROC
    PUSH AX
    PUSH DX

    LEA DX, WG_MSG_READY_1
    MOV AH, 09H
    INT 21H

    MOV AX, WG_GEN_COUNT
    CALL WG_PRINT_UINT

    LEA DX, WG_MSG_READY_2
    MOV AH, 09H
    INT 21H

    MOV AX, TARGET_LEN
    CALL WG_PRINT_UINT

    LEA DX, WG_MSG_READY_3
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
