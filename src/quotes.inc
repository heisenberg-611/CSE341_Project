; ============================================================================
; Feature 2 (Member 1): Quote-Based Typing Challenge
; ============================================================================
; Public Entry Point:
;   LOAD_RANDOM_QUOTE
;
; Fast O(1) Random-Seek Architecture (optimized for emu8086):
; - Opens C:\QUOTES.TXT once, queries its byte size via DOS LSEEK (AH=42h/AL=2),
;   seeks to a random byte offset (AH=42h/AL=0), reads a 384-byte chunk
;   (AH=3Fh), aligns to the next line boundary (wrapping to offset 0 near EOF),
;   and copies the full quote sentence into TARGET_TEXT (<= 255 chars).
; - Runs in O(1) constant time regardless of how many quotes are in QUOTES.TXT,
;   avoids repeating the previous quote back-to-back, and lets the user press
;   [R] to reroll a fresh quote, [Esc] to cancel, or any other key to start.
;
; All data/constants live in src/shared_data.inc (no .DATA/.CODE switches).
; All internal labels and helper PROCs use the QT_ prefix.
; ============================================================================

; ----------------------------------------------------------------------------
; LOAD_RANDOM_QUOTE - Load a random quote from C:\QUOTES.TXT into TARGET_TEXT
; IN:  None (reads C:\QUOTES.TXT via FILE_QUOTES)
; OUT: TARGET_TEXT, TARGET_LEN (0 if cancelled or file error), WG_TIME_LIMIT = 0
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LOAD_RANDOM_QUOTE PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    ; Reset target state
    MOV WORD PTR TARGET_LEN, 0
    MOV BYTE PTR TARGET_TEXT, 0

    ; Quotes are untimed: clear any limit left over from a timed word test
    MOV WORD PTR WG_TIME_LIMIT, 0

    LEA DX, QT_MSG_HDR
    MOV AH, 09H
    INT 21H

    ; Step 1: Open C:\QUOTES.TXT and query its byte length
    CALL QT_OPEN_QUOTES
    CMP AX, 0
    JNE QT_LRQ_OPEN_OK

    LEA DX, QT_MSG_ERR_WAIT
    MOV AH, 09H
    INT 21H
    MOV AH, 00H
    INT 16H
    JMP QT_LRQ_DONE

QT_LRQ_OPEN_OK:
    ; Step 2: Seed PRNG once
    CALL QT_SEED_RNG

QT_LRQ_PICK_LOOP:
    ; Pick a random quote (retry up to 2 times if same offset as QT_LAST_OFF)
    MOV BL, 3
QT_LRQ_RETRY:
    CALL QT_SAMPLE_QUOTE
    TEST AX, AX
    JZ QT_LRQ_NO_QUOTES
    MOV CX, QT_CUR_OFF
    CMP CX, QT_LAST_OFF
    JNE QT_LRQ_PICK_OK
    DEC BL
    JNZ QT_LRQ_RETRY

QT_LRQ_PICK_OK:
    MOV CX, QT_CUR_OFF
    MOV QT_LAST_OFF, CX

    ; Display loaded char count and quick action prompt
    LEA DX, QT_MSG_READY_1
    MOV AH, 09H
    INT 21H
    MOV AX, TARGET_LEN
    CALL QT_PRINT_UINT
    LEA DX, QT_MSG_READY_2
    MOV AH, 09H
    INT 21H
    LEA DX, QT_MSG_PROMPT
    MOV AH, 09H
    INT 21H

    ; Wait for user action: [R] reroll, [Esc] cancel, any other key starts
    MOV AH, 00H
    INT 16H
    CMP AL, 'R'
    JE QT_LRQ_PICK_LOOP
    CMP AL, 'r'
    JE QT_LRQ_PICK_LOOP
    CMP AL, 1BH                 ; Esc -> cancel cleanly
    JNE QT_LRQ_CLOSE_START

    MOV WORD PTR TARGET_LEN, 0
    MOV BYTE PTR TARGET_TEXT, 0
    CALL QT_CLOSE_QUOTES
    JMP QT_LRQ_DONE

QT_LRQ_NO_QUOTES:
    CALL QT_CLOSE_QUOTES
    MOV WORD PTR TARGET_LEN, 0
    MOV BYTE PTR TARGET_TEXT, 0
    LEA DX, QT_MSG_EMPTY
    MOV AH, 09H
    INT 21H
    LEA DX, QT_MSG_ERR_WAIT
    MOV AH, 09H
    INT 21H
    MOV AH, 00H
    INT 16H
    JMP QT_LRQ_DONE

QT_LRQ_CLOSE_START:
    CALL QT_CLOSE_QUOTES

QT_LRQ_DONE:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
LOAD_RANDOM_QUOTE ENDP

; ----------------------------------------------------------------------------
; QT_OPEN_QUOTES - Open C:\QUOTES.TXT and query its byte size via LSEEK
; OUT: AX = QT_FILE_SIZE (0 on open/seek error or empty file)
;      Leaves QT_FILE_HDL open on success; closes it on failure.
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
QT_OPEN_QUOTES PROC
    PUSH BX
    PUSH CX
    PUSH DX

    MOV WORD PTR QT_FILE_HDL, 0
    MOV WORD PTR QT_FILE_SIZE, 0

    ; Open C:\QUOTES.TXT read-only (INT 21h / AH=3Dh, AL=00h)
    MOV AH, 3DH
    MOV AL, 00H
    LEA DX, FILE_QUOTES
    INT 21H
    JC QT_OQ_OPEN_ERR

    MOV QT_FILE_HDL, AX

    ; LSEEK to EOF (AL=02h, CX:DX=0) -> DX:AX = file size in bytes
    MOV AH, 42H
    MOV AL, 02H
    MOV BX, QT_FILE_HDL
    XOR CX, CX
    XOR DX, DX
    INT 21H
    JC QT_OQ_SEEK_ERR

    ; Clamp file size to 0FFFFh if > 64 KB
    TEST DX, DX
    JZ QT_OQ_CHK_EMPTY
    MOV AX, 0FFFFH

QT_OQ_CHK_EMPTY:
    TEST AX, AX
    JZ QT_OQ_EMPTY

    MOV QT_FILE_SIZE, AX
    JMP QT_OQ_RET

QT_OQ_EMPTY:
    CALL QT_CLOSE_QUOTES
    LEA DX, QT_MSG_EMPTY
    MOV AH, 09H
    INT 21H
    XOR AX, AX
    JMP QT_OQ_RET

QT_OQ_SEEK_ERR:
    CALL QT_CLOSE_QUOTES

QT_OQ_OPEN_ERR:
    LEA DX, QT_MSG_FILE_ERR
    MOV AH, 09H
    INT 21H
    XOR AX, AX

QT_OQ_RET:
    POP DX
    POP CX
    POP BX
    RET
QT_OPEN_QUOTES ENDP

; ----------------------------------------------------------------------------
; QT_CLOSE_QUOTES - Close QT_FILE_HDL if currently open
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
QT_CLOSE_QUOTES PROC
    PUSH AX
    PUSH BX

    MOV BX, QT_FILE_HDL
    TEST BX, BX
    JZ QT_CQ_DONE
    MOV AH, 3EH
    INT 21H
    MOV WORD PTR QT_FILE_HDL, 0

QT_CQ_DONE:
    POP BX
    POP AX
    RET
QT_CLOSE_QUOTES ENDP

; ----------------------------------------------------------------------------
; QT_READ_CHUNK_AT - Seek to QT_SEEK_POS and read up to QT_BUF_SIZE bytes
; IN:  QT_FILE_HDL, QT_SEEK_POS
; OUT: AX = QT_CHUNK_LEN (0 on seek/read error or EOF)
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
QT_READ_CHUNK_AT PROC
    PUSH BX
    PUSH CX
    PUSH DX

    MOV WORD PTR QT_CHUNK_LEN, 0

    ; LSEEK from start (AL=00h, CX=0, DX=QT_SEEK_POS)
    MOV AH, 42H
    MOV AL, 00H
    MOV BX, QT_FILE_HDL
    XOR CX, CX
    MOV DX, QT_SEEK_POS
    INT 21H
    JC QT_RC_FAIL

    ; Read up to QT_BUF_SIZE (384) bytes into QT_CHUNK_BUF
    MOV AH, 3FH
    MOV BX, QT_FILE_HDL
    MOV CX, QT_BUF_SIZE
    LEA DX, QT_CHUNK_BUF
    INT 21H
    JC QT_RC_FAIL

    MOV QT_CHUNK_LEN, AX
    JMP QT_RC_RET

QT_RC_FAIL:
    XOR AX, AX

QT_RC_RET:
    POP DX
    POP CX
    POP BX
    RET
QT_READ_CHUNK_AT ENDP

; ----------------------------------------------------------------------------
; QT_SAMPLE_QUOTE - Pick one random complete quote line directly into TARGET_TEXT
; IN:  QT_FILE_HDL, QT_FILE_SIZE
; OUT: AX = TARGET_LEN (0 if no valid quote found),
;      TARGET_TEXT populated & null-terminated, QT_CUR_OFF = file byte offset
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
QT_SAMPLE_QUOTE PROC
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    MOV WORD PTR TARGET_LEN, 0
    MOV BYTE PTR TARGET_TEXT, 0

    MOV BX, QT_FILE_SIZE
    TEST BX, BX
    JZ QT_SQ_FAIL

    ; Pick random byte offset in [0 .. QT_FILE_SIZE - 1]
    CALL QT_NEXT_RAND
    XOR DX, DX
    DIV BX                      ; DX = random file offset
    MOV QT_SEEK_POS, DX

    ; Up to 2 passes: pass 1 at random offset; pass 2 wraps to offset 0
    ; if the random offset landed inside the last line of the file.
    MOV CL, 2

QT_SQ_TRY_SEEK:
    CALL QT_READ_CHUNK_AT
    TEST AX, AX
    JZ QT_SQ_WRAP

    MOV DX, AX                  ; DX = QT_CHUNK_LEN
    XOR SI, SI                  ; SI = scan index inside QT_CHUNK_BUF

    ; If QT_SEEK_POS > 0, skip past the partial line to the next LF (0Ah)
    CMP WORD PTR QT_SEEK_POS, 0
    JE QT_SQ_SKIP_WS

QT_SQ_FIND_LF:
    CMP SI, DX
    JAE QT_SQ_WRAP              ; Reached end of chunk -> wrap to file start
    MOV AL, QT_CHUNK_BUF[SI]
    INC SI
    CMP AL, 0AH
    JNE QT_SQ_FIND_LF

QT_SQ_SKIP_WS:
    CMP SI, DX
    JAE QT_SQ_WRAP
    MOV AL, QT_CHUNK_BUF[SI]
    CMP AL, '#'                 ; Skip comment line
    JE QT_SQ_SKIP_CMT
    CMP AL, 21H                 ; Skip leading space / CR / LF / tab
    JB QT_SQ_ADV_WS
    CMP AL, 7EH
    JA QT_SQ_ADV_WS
    JMP QT_SQ_COPY_INIT

QT_SQ_ADV_WS:
    INC SI
    JMP QT_SQ_SKIP_WS

QT_SQ_SKIP_CMT:
    INC SI
    CMP SI, DX
    JAE QT_SQ_WRAP
    MOV AL, QT_CHUNK_BUF[SI]
    CMP AL, 0AH
    JNE QT_SQ_SKIP_CMT
    INC SI
    JMP QT_SQ_SKIP_WS

QT_SQ_COPY_INIT:
    ; Record unique file offset of this quote
    MOV AX, QT_SEEK_POS
    ADD AX, SI
    MOV QT_CUR_OFF, AX

    XOR DI, DI                  ; DI = write offset into TARGET_TEXT

QT_SQ_COPY_LOOP:
    CMP SI, DX
    JAE QT_SQ_TRIM
    CMP DI, QT_MAX_LEN          ; Guard 255-byte limit
    JAE QT_SQ_TRIM

    MOV AL, QT_CHUNK_BUF[SI]
    CMP AL, 0DH                 ; End of line (CR)
    JE QT_SQ_TRIM
    CMP AL, 0AH                 ; End of line (LF)
    JE QT_SQ_TRIM

    ; Accept printable ASCII (' ' .. '~') only; skip stray control bytes
    CMP AL, 20H
    JB QT_SQ_COPY_NEXT
    CMP AL, 7EH
    JA QT_SQ_COPY_NEXT

    MOV TARGET_TEXT[DI], AL
    INC DI

QT_SQ_COPY_NEXT:
    INC SI
    JMP QT_SQ_COPY_LOOP

QT_SQ_TRIM:
    ; Trim trailing spaces if any
    TEST DI, DI
    JZ QT_SQ_WRAP
    DEC DI
    CMP BYTE PTR TARGET_TEXT[DI], ' '
    JE QT_SQ_TRIM
    INC DI

    MOV TARGET_LEN, DI
    MOV BYTE PTR TARGET_TEXT[DI], 0
    MOV AX, DI
    JMP QT_SQ_RET

QT_SQ_WRAP:
    DEC CL
    JZ QT_SQ_FAIL
    MOV WORD PTR QT_SEEK_POS, 0
    JMP QT_SQ_TRY_SEEK

QT_SQ_FAIL:
    MOV WORD PTR TARGET_LEN, 0
    MOV BYTE PTR TARGET_TEXT, 0
    XOR AX, AX

QT_SQ_RET:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    RET
QT_SAMPLE_QUOTE ENDP

; ----------------------------------------------------------------------------
; QT_SEED_RNG - Mix DOS time + BIOS clock ticks + run salt into QT_RNG_SEED
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
QT_SEED_RNG PROC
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
    INC WORD PTR QT_RNG_SALT
    MOV AX, QT_RNG_SEED
    XOR AX, BX
    ADD AX, QT_RNG_SALT
    TEST AX, AX
    JNZ QT_SR_STORE
    MOV AX, 5A3CH               ; xorshift seed must never be 0

QT_SR_STORE:
    MOV QT_RNG_SEED, AX

    ; Warm up PRNG twice to diffuse low-entropy clock bits
    CALL QT_NEXT_RAND
    CALL QT_NEXT_RAND

    POP DX
    POP CX
    POP BX
    POP AX
    RET
QT_SEED_RNG ENDP

; ----------------------------------------------------------------------------
; QT_NEXT_RAND - Advance 16-bit xorshift PRNG (pure 8086, period 65535)
; OUT: AX = next pseudo-random 16-bit unsigned integer (1..65535)
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
QT_NEXT_RAND PROC
    PUSH BX
    PUSH CX

    MOV AX, QT_RNG_SEED
    TEST AX, AX
    JNZ QT_NR_OK
    MOV AX, 5A3CH
QT_NR_OK:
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
    JNZ QT_NR_SAVE
    MOV AX, 5A3CH
QT_NR_SAVE:
    MOV QT_RNG_SEED, AX

    POP CX
    POP BX
    RET
QT_NEXT_RAND ENDP

; ----------------------------------------------------------------------------
; QT_PRINT_UINT - Print unsigned 16-bit integer in AX to stdout (INT 21h/02h)
; IN:  AX = unsigned value (0..65535)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
QT_PRINT_UINT PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    XOR CX, CX
    MOV BX, 10

    TEST AX, AX
    JNZ QT_PU_DIV
    MOV DL, '0'
    MOV AH, 02H
    INT 21H
    JMP QT_PU_DONE

QT_PU_DIV:
    XOR DX, DX
    DIV BX                      ; AX = quotient, DX = remainder (0..9)
    PUSH DX
    INC CX
    TEST AX, AX
    JNZ QT_PU_DIV

QT_PU_OUT:
    POP DX
    ADD DL, '0'
    MOV AH, 02H
    INT 21H
    LOOP QT_PU_OUT

QT_PU_DONE:
    POP DX
    POP CX
    POP BX
    POP AX
    RET
QT_PRINT_UINT ENDP
