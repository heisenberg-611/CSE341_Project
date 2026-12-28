; ============================================================================
; Feature 5 (Member 3): Personal Best, Typing History and Progress Tracking
; ============================================================================
; Public Entry Points (called from src/main.asm):
;   SAVE_HISTORY           - Append CUR_USER,LAST_WPM,LAST_ACC to HISTORY.TXT
;   SHOW_HISTORY_AND_GRAPH - Read the current user's HISTORY.TXT lines, find personal best & averages,
;                            and render an 80x25 ASCII progress bar graph
;
; File format (data/HISTORY.TXT):
;   # Format: USERNAME,WPM,ACCURACY
;   Alice,42,95
;   Bob,38,92
; Old "WPM,ACCURACY" lines have no owner and are ignored.
;
; Rendering & emu8086 hygiene:
;   - Uses native BIOS INT 10h (AH=02h / 09h / 13h, AL=00h) so output is fast
;     and immediately visible in emu8086.
;   - Uses safe DOS append-or-create (AH=3Dh first, AH=3Ch only on AX=02h).
;   - Positive file seek (AL=0) when checking trailing newline (no signed -1).
;   - Streaming byte-by-byte parser handles arbitrary file sizes and lines
;     split across 512-byte read chunks without overflowing any buffer.
;   - All data/constants live in src/shared_data.inc (no .DATA/.CODE switches).
;   - All internal labels and helper PROCs use the HS_ prefix.
; ============================================================================

; ----------------------------------------------------------------------------
; SAVE_HISTORY - Safely append "CUR_USER,LAST_WPM,LAST_ACC\r\n" to HISTORY.TXT
; IN:  CUR_USER, CUR_USER_LEN, LAST_WPM, LAST_ACC, TYPED_LEN, TP_ABORTED
; OUT: Updates HISTORY.TXT (skips cancelled or empty sessions); prints status
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
SAVE_HISTORY PROC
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

    ; Do not record cancelled sessions (Esc)
    CMP BYTE PTR TP_ABORTED, 1
    JNE HS_SH_CHK_EMPTY
    JMP HS_SH_EXIT

HS_SH_CHK_EMPTY:
    ; Do not record sessions where nothing was typed
    CMP WORD PTR TYPED_LEN, 0
    JNE HS_SH_CHK_USER
    JMP HS_SH_EXIT

HS_SH_CHK_USER:
    ; Every record needs an owner
    CMP WORD PTR CUR_USER_LEN, 0
    JNE HS_SH_OPEN
    JMP HS_SH_EXIT

HS_SH_OPEN:
    MOV WORD PTR HS_FILE_HDL, 0

    ; 1. Try opening existing HISTORY.TXT for Read/Write (never 3Ch first!)
    MOV AH, 3DH
    MOV AL, 2                   ; Read/Write mode
    LEA DX, FILE_HISTORY
    INT 21H
    JNC HS_SH_OPENED

    ; If error is NOT "file not found" (02h), abort safely
    CMP AX, 02H
    JE HS_SH_CREATE
    JMP HS_SH_FAIL

HS_SH_CREATE:
    ; 2. File does not exist yet -> create a new normal file
    MOV AH, 3CH
    XOR CX, CX                  ; Normal attribute
    LEA DX, FILE_HISTORY
    INT 21H
    JNC HS_SH_OPENED
    JMP HS_SH_FAIL

HS_SH_OPENED:
    MOV HS_FILE_HDL, AX

    ; 3. Seek to EOF (AL=2, offset=0) -> returns file size in DX:AX
    MOV AH, 42H
    MOV AL, 2
    MOV BX, HS_FILE_HDL
    XOR CX, CX
    XOR DX, DX
    INT 21H
    JNC HS_SH_CHECK_SIZE
    JMP HS_SH_CLOSE_FAIL

HS_SH_CHECK_SIZE:
    ; Need a leading CRLF only if file is non-empty AND lacks trailing CR/LF
    ; (e.g. "# Format: WPM,ACCURACY" with no newline at EOF).
    XOR SI, SI                  ; SI = write index into HS_LINE_BUF
    MOV DI, DX
    OR DI, AX                   ; DX:AX == 0 -> empty file
    JZ HS_SH_FORMAT_LINE

    ; Compute (file_size - 1) in DX:AX and seek from START (AL=0)
    SUB AX, 1
    SBB DX, 0
    MOV CX, DX                  ; High word of positive offset
    MOV DX, AX                  ; Low word of positive offset
    MOV AH, 42H
    MOV AL, 0                   ; Seek from beginning of file
    MOV BX, HS_FILE_HDL
    INT 21H
    JNC HS_SH_READ_LAST
    JMP HS_SH_CLOSE_FAIL

HS_SH_READ_LAST:
    ; Read final byte of file into HS_LINE_BUF[0]
    MOV AH, 3FH
    MOV BX, HS_FILE_HDL
    MOV CX, 1
    LEA DX, HS_LINE_BUF
    INT 21H
    JNC HS_SH_LAST_READ_OK
    JMP HS_SH_CLOSE_FAIL

HS_SH_LAST_READ_OK:
    TEST AX, AX
    JZ HS_SH_SEEK_EOF_AGAIN
    MOV AL, HS_LINE_BUF[0]
    CMP AL, 0AH                 ; LF ('\n')
    JE HS_SH_SEEK_EOF_AGAIN
    CMP AL, 0DH                 ; CR ('\r')
    JE HS_SH_SEEK_EOF_AGAIN

    ; Last byte was NOT a newline -> prepend CRLF so our record starts cleanly
    MOV BYTE PTR HS_LINE_BUF[0], 0DH
    MOV BYTE PTR HS_LINE_BUF[1], 0AH
    MOV SI, 2

HS_SH_SEEK_EOF_AGAIN:
    ; Explicitly re-seek to EOF before appending
    MOV AH, 42H
    MOV AL, 2
    MOV BX, HS_FILE_HDL
    XOR CX, CX
    XOR DX, DX
    INT 21H
    JNC HS_SH_FORMAT_LINE
    JMP HS_SH_CLOSE_FAIL

HS_SH_FORMAT_LINE:
    ; Format "USERNAME,WPM,ACC\r\n" starting at HS_LINE_BUF[SI]
    LEA DI, HS_LINE_BUF
    ADD DI, SI

    LEA SI, CUR_USER
    MOV CX, CUR_USER_LEN
    REP MOVSB
    MOV AL, ','
    STOSB

    MOV AX, LAST_WPM
    CMP AX, 999
    JBE HS_SH_WPM_OK
    MOV AX, 999
HS_SH_WPM_OK:
    CALL HS_FMT_UINT_BUF        ; Writes digits at ES:DI, advances DI

    MOV AL, ','
    STOSB

    MOV AX, LAST_ACC
    CMP AX, 100
    JBE HS_SH_ACC_OK
    MOV AX, 100
HS_SH_ACC_OK:
    CALL HS_FMT_UINT_BUF        ; Writes digits at ES:DI, advances DI

    MOV AL, 0DH
    STOSB
    MOV AL, 0AH
    STOSB

    ; Total bytes to write = DI - OFFSET HS_LINE_BUF
    MOV CX, DI
    LEA AX, HS_LINE_BUF
    SUB CX, AX

    ; 4. Write record to HISTORY.TXT
    MOV AH, 40H
    MOV BX, HS_FILE_HDL
    LEA DX, HS_LINE_BUF
    INT 21H
    JC HS_SH_CLOSE_FAIL
    CMP AX, CX                  ; Detect short write / disk full
    JB HS_SH_CLOSE_FAIL

    ; 5. Close handle on normal path
    MOV AH, 3EH
    MOV BX, HS_FILE_HDL
    INT 21H
    MOV WORD PTR HS_FILE_HDL, 0
    JC HS_SH_FAIL

    LEA DX, HS_MSG_SAVED
    MOV AH, 09H
    INT 21H
    JMP HS_SH_EXIT

HS_SH_CLOSE_FAIL:
    CMP WORD PTR HS_FILE_HDL, 0
    JE HS_SH_FAIL
    MOV AH, 3EH
    MOV BX, HS_FILE_HDL
    INT 21H
    MOV WORD PTR HS_FILE_HDL, 0

HS_SH_FAIL:
    LEA DX, HS_MSG_SAVE_ERR
    MOV AH, 09H
    INT 21H

HS_SH_EXIT:
    POP ES
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
SAVE_HISTORY ENDP

; ----------------------------------------------------------------------------
; SHOW_HISTORY_AND_GRAPH - Load HISTORY.TXT, compute personal best & averages,
;                          and draw the ASCII progress graph screen (80x25)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
SHOW_HISTORY_AND_GRAPH PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    ; Load and parse HISTORY.TXT -> AX = 0 OK, 1 missing/empty, 2 I/O error
    CALL HS_LOAD_HISTORY

    ; Draw the full 80x25 history & graph screen (handles empty/error too)
    CALL HS_DRAW_SCREEN

    ; Wait for user keypress before returning to main menu
    MOV AH, 00H
    INT 16H

    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
SHOW_HISTORY_AND_GRAPH ENDP

; ----------------------------------------------------------------------------
; HS_LOAD_HISTORY - Stream & parse HISTORY.TXT into summary + last-10 arrays
; OUT: AX = 0 (loaded >= 1 record), 1 (no file / no records), 2 (I/O error)
; NOTE: Preserves BX, CX, DX, SI, DI.
; ----------------------------------------------------------------------------
HS_LOAD_HISTORY PROC
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    CALL HS_RESET_STATS
    MOV WORD PTR HS_FILE_HDL, 0

    ; Open HISTORY.TXT read-only (never use 3Ch here!)
    MOV AH, 3DH
    MOV AL, 0
    LEA DX, FILE_HISTORY
    INT 21H
    JNC HS_LH_OPENED

    ; Missing file (02h) is normal before first completed test
    CMP AX, 02H
    JNE HS_LH_IO_ERR
    MOV AX, 1
    JMP HS_LH_DONE

HS_LH_OPENED:
    MOV HS_FILE_HDL, AX

HS_LH_READ_LOOP:
    ; Read next chunk (up to HS_BUF_SIZE = 512 bytes)
    MOV AH, 3FH
    MOV BX, HS_FILE_HDL
    MOV CX, HS_BUF_SIZE
    LEA DX, HS_READ_BUF
    INT 21H
    JC HS_LH_CLOSE_ERR

    TEST AX, AX                 ; EOF reached when AX == 0
    JZ HS_LH_EOF

    ; Feed every byte in this chunk to the line parser state machine
    MOV CX, AX
    LEA SI, HS_READ_BUF
HS_LH_BYTE_LOOP:
    MOV AL, [SI]
    CALL HS_FEED_BYTE
    INC SI
    DEC CX
    JNZ HS_LH_BYTE_LOOP

    JMP HS_LH_READ_LOOP

HS_LH_EOF:
    ; Commit final line if file ended cleanly without trailing CR/LF
    CMP BYTE PTR HS_STATE, 3
    JNE HS_LH_CLOSE_OK
    CMP BYTE PTR HS_HAVE_WPM, 1
    JNE HS_LH_CLOSE_OK
    CMP BYTE PTR HS_HAVE_ACC, 1
    JNE HS_LH_CLOSE_OK
    CALL HS_COMMIT_REC

HS_LH_CLOSE_OK:
    MOV AH, 3EH
    MOV BX, HS_FILE_HDL
    INT 21H
    MOV WORD PTR HS_FILE_HDL, 0
    JC HS_LH_IO_ERR

    ; Compute averages and graph scaling if at least 1 valid record was found
    MOV BX, HS_TOTAL_CNT
    TEST BX, BX
    JZ HS_LH_EMPTY

    ; HS_AVG_WPM = round(HS_SUM_WPM / HS_TOTAL_CNT)
    MOV AX, HS_SUM_WPM_LO
    MOV DX, HS_SUM_WPM_HI
    MOV CX, BX
    SHR CX, 1
    ADD AX, CX
    ADC DX, 0
    CMP DX, BX
    JAE HS_LH_AW_CLAMP
    DIV BX
    CMP AX, 999
    JBE HS_LH_AW_SAVE
HS_LH_AW_CLAMP:
    MOV AX, 999
HS_LH_AW_SAVE:
    MOV HS_AVG_WPM, AX

    ; HS_AVG_ACC = round(HS_SUM_ACC / HS_TOTAL_CNT)
    MOV AX, HS_SUM_ACC_LO
    MOV DX, HS_SUM_ACC_HI
    MOV CX, BX
    SHR CX, 1
    ADD AX, CX
    ADC DX, 0
    CMP DX, BX
    JAE HS_LH_AA_CLAMP
    DIV BX
    CMP AX, 100
    JBE HS_LH_AA_SAVE
HS_LH_AA_CLAMP:
    MOV AX, 100
HS_LH_AA_SAVE:
    MOV HS_AVG_ACC, AX

    ; First displayed attempt number = HS_TOTAL_CNT - HS_HIST_CNT + 1
    MOV AX, HS_TOTAL_CNT
    SUB AX, HS_HIST_CNT
    INC AX
    MOV HS_FIRST_NUM, AX

    ; Compute max WPM among the recent displayed bars (min scale = 10)
    XOR AX, AX
    MOV CX, HS_HIST_CNT
    JCXZ HS_LH_SCALE_SET
    XOR SI, SI
HS_LH_MAX_LOOP:
    MOV DX, HS_WPM_ARR[SI]
    CMP DX, AX
    JBE HS_LH_MAX_NEXT
    MOV AX, DX
HS_LH_MAX_NEXT:
    ADD SI, 2
    LOOP HS_LH_MAX_LOOP

HS_LH_SCALE_SET:
    MOV HS_REC_MAX_WPM, AX
    CMP AX, 10
    JAE HS_LH_SCALE_OK
    MOV AX, 10
HS_LH_SCALE_OK:
    MOV HS_SCALE_MAX, AX

    XOR AX, AX                  ; Success (AX = 0)
    JMP HS_LH_DONE

HS_LH_EMPTY:
    MOV AX, 1
    JMP HS_LH_DONE

HS_LH_CLOSE_ERR:
    CMP WORD PTR HS_FILE_HDL, 0
    JE HS_LH_IO_ERR
    MOV AH, 3EH
    MOV BX, HS_FILE_HDL
    INT 21H
    MOV WORD PTR HS_FILE_HDL, 0

HS_LH_IO_ERR:
    MOV AX, 2

HS_LH_DONE:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    RET
HS_LOAD_HISTORY ENDP

; ----------------------------------------------------------------------------
; HS_RESET_STATS - Zero all parser state, summary totals, and recent-10 arrays
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
HS_RESET_STATS PROC
    PUSH ES
    PUSH AX
    PUSH CX
    PUSH DI

    MOV BYTE PTR HS_STATE, 0
    MOV BYTE PTR HS_HAVE_WPM, 0
    MOV BYTE PTR HS_HAVE_ACC, 0
    MOV WORD PTR HS_CUR_NLEN, 0
    MOV WORD PTR HS_CUR_WPM, 0
    MOV WORD PTR HS_CUR_ACC, 0

    MOV WORD PTR HS_TOTAL_CNT, 0
    MOV WORD PTR HS_HIST_CNT, 0
    MOV WORD PTR HS_FIRST_NUM, 1
    MOV WORD PTR HS_BEST_WPM, 0
    MOV WORD PTR HS_BEST_ACC, 0
    MOV WORD PTR HS_BEST_NUM, 0
    MOV WORD PTR HS_LAST_WPM, 0
    MOV WORD PTR HS_LAST_ACC, 0
    MOV WORD PTR HS_REC_MAX_WPM, 0
    MOV WORD PTR HS_SCALE_MAX, 10
    MOV WORD PTR HS_SUM_WPM_LO, 0
    MOV WORD PTR HS_SUM_WPM_HI, 0
    MOV WORD PTR HS_SUM_ACC_LO, 0
    MOV WORD PTR HS_SUM_ACC_HI, 0
    MOV WORD PTR HS_AVG_WPM, 0
    MOV WORD PTR HS_AVG_ACC, 0

    MOV AX, DS
    MOV ES, AX
    CLD
    XOR AX, AX
    LEA DI, HS_WPM_ARR
    MOV CX, HS_MAX_HIST
    REP STOSW
    LEA DI, HS_ACC_ARR
    MOV CX, HS_MAX_HIST
    REP STOSW

    POP DI
    POP CX
    POP AX
    POP ES
    RET
HS_RESET_STATS ENDP

; ----------------------------------------------------------------------------
; HS_FEED_BYTE - Streaming state-machine parser for "USERNAME,WPM,ACC" lines
;                (only lines that belong to CUR_USER are counted)
; IN:  AL = next byte from HISTORY.TXT
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
HS_FEED_BYTE PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    MOV BL, HS_STATE
    CMP BL, 0
    JE HS_FB_S0
    CMP BL, 1
    JE HS_FB_S1
    CMP BL, 2
    JE HS_FB_S2
    CMP BL, 4
    JE HS_FB_S4
    JMP HS_FB_S3

; --- State 0: Start of line ---
HS_FB_S0:
    CMP AL, '#'                 ; Comment line -> skip until CR/LF
    JE HS_FB_SET_SKIP
    CMP AL, ' '
    JE HS_FB_DONE
    CMP AL, 09H                 ; Tab
    JE HS_FB_DONE
    CMP AL, 0DH                 ; CR
    JE HS_FB_DONE
    CMP AL, 0AH                 ; LF
    JE HS_FB_DONE

    CMP AL, ','                 ; Empty username -> skip malformed line
    JE HS_FB_SET_SKIP

    ; First character of username
    MOV HS_CUR_NAME[0], AL
    MOV WORD PTR HS_CUR_NLEN, 1
    MOV WORD PTR HS_CUR_WPM, 0
    MOV WORD PTR HS_CUR_ACC, 0
    MOV BYTE PTR HS_HAVE_WPM, 0
    MOV BYTE PTR HS_HAVE_ACC, 0
    MOV BYTE PTR HS_STATE, 4
    JMP HS_FB_DONE

; --- State 4: Collecting username until comma ---
HS_FB_S4:
    CMP AL, ','
    JE HS_FB_NAME_END
    CMP AL, 0DH
    JE HS_FB_RESET
    CMP AL, 0AH
    JE HS_FB_RESET
    MOV BX, HS_CUR_NLEN
    CMP BX, 16                  ; Longer than any valid username -> skip
    JAE HS_FB_SET_SKIP
    MOV HS_CUR_NAME[BX], AL
    INC WORD PTR HS_CUR_NLEN
    JMP HS_FB_DONE

HS_FB_NAME_END:
    ; Skip the line unless it belongs to the logged-in user
    LEA SI, HS_CUR_NAME
    MOV CX, HS_CUR_NLEN
    LEA DI, CUR_USER
    MOV DX, CUR_USER_LEN
    CALL AU_NAMES_EQUAL         ; OUT: ZF = 1 if equal
    JNE HS_FB_SET_SKIP
    MOV BYTE PTR HS_STATE, 2
    JMP HS_FB_DONE

; --- State 1: Skipping comment or malformed line ---
HS_FB_S1:
    CMP AL, 0DH
    JE HS_FB_RESET
    CMP AL, 0AH
    JE HS_FB_RESET
    JMP HS_FB_DONE

; --- State 2: Accumulating WPM digits before comma ---
HS_FB_S2:
    CMP AL, ','
    JE HS_FB_TO_ACC
    CMP AL, ' '
    JE HS_FB_DONE
    CMP AL, 09H
    JE HS_FB_DONE
    CMP AL, 0DH
    JE HS_FB_RESET
    CMP AL, 0AH
    JE HS_FB_RESET

    CMP AL, '0'
    JB HS_FB_SET_SKIP
    CMP AL, '9'
    JA HS_FB_SET_SKIP

    ; HS_CUR_WPM = min(999, HS_CUR_WPM * 10 + digit)
    SUB AL, '0'
    XOR AH, AH
    MOV CX, AX                  ; CX = digit
    MOV AX, HS_CUR_WPM
    MOV BX, 10
    MUL BX                      ; DX:AX = WPM * 10
    TEST DX, DX
    JNZ HS_FB_WPM_CAP
    ADD AX, CX
    JC HS_FB_WPM_CAP
    CMP AX, 999
    JBE HS_FB_WPM_SET
HS_FB_WPM_CAP:
    MOV AX, 999
HS_FB_WPM_SET:
    MOV HS_CUR_WPM, AX
    MOV BYTE PTR HS_HAVE_WPM, 1
    JMP HS_FB_DONE

HS_FB_TO_ACC:
    ; Require at least one WPM digit before advancing to ACC
    CMP BYTE PTR HS_HAVE_WPM, 1
    JNE HS_FB_SET_SKIP
    MOV BYTE PTR HS_STATE, 3
    JMP HS_FB_DONE

; --- State 3: Accumulating ACC digits after comma ---
HS_FB_S3:
    CMP AL, 0DH
    JE HS_FB_EOL
    CMP AL, 0AH
    JE HS_FB_EOL
    CMP AL, ' '
    JE HS_FB_DONE
    CMP AL, 09H
    JE HS_FB_DONE

    CMP AL, '0'
    JB HS_FB_SET_SKIP
    CMP AL, '9'
    JA HS_FB_SET_SKIP

    ; HS_CUR_ACC = min(100, HS_CUR_ACC * 10 + digit)
    SUB AL, '0'
    XOR AH, AH
    MOV CX, AX                  ; CX = digit
    MOV AX, HS_CUR_ACC
    MOV BX, 10
    MUL BX                      ; DX:AX = ACC * 10
    TEST DX, DX
    JNZ HS_FB_ACC_CAP
    ADD AX, CX
    JC HS_FB_ACC_CAP
    CMP AX, 100
    JBE HS_FB_ACC_SET
HS_FB_ACC_CAP:
    MOV AX, 100
HS_FB_ACC_SET:
    MOV HS_CUR_ACC, AX
    MOV BYTE PTR HS_HAVE_ACC, 1
    JMP HS_FB_DONE

HS_FB_EOL:
    CMP BYTE PTR HS_HAVE_WPM, 1
    JNE HS_FB_RESET
    CMP BYTE PTR HS_HAVE_ACC, 1
    JNE HS_FB_RESET
    CALL HS_COMMIT_REC
    JMP HS_FB_RESET

HS_FB_SET_SKIP:
    MOV BYTE PTR HS_STATE, 1
    MOV BYTE PTR HS_HAVE_WPM, 0
    MOV BYTE PTR HS_HAVE_ACC, 0
    JMP HS_FB_DONE

HS_FB_RESET:
    MOV BYTE PTR HS_STATE, 0
    MOV BYTE PTR HS_HAVE_WPM, 0
    MOV BYTE PTR HS_HAVE_ACC, 0

HS_FB_DONE:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
HS_FEED_BYTE ENDP

; ----------------------------------------------------------------------------
; HS_COMMIT_REC - Save parsed (HS_CUR_WPM, HS_CUR_ACC) into totals,
;                 personal best, and the sliding last-10 window
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
HS_COMMIT_REC PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH SI
    PUSH DI

    ; Guard against overflowing 16-bit total count (65535 sessions)
    CMP WORD PTR HS_TOTAL_CNT, 0FFFFH
    JAE HS_CR_EXIT

    INC WORD PTR HS_TOTAL_CNT

    ; Save latest values
    MOV AX, HS_CUR_WPM
    MOV BX, HS_CUR_ACC
    MOV HS_LAST_WPM, AX
    MOV HS_LAST_ACC, BX

    ; 32-bit running sums for exact overflow-free averages
    ADD HS_SUM_WPM_LO, AX
    ADC WORD PTR HS_SUM_WPM_HI, 0
    ADD HS_SUM_ACC_LO, BX
    ADC WORD PTR HS_SUM_ACC_HI, 0

    ; Update Personal Best (highest WPM; tie-break by highest ACC)
    CMP WORD PTR HS_TOTAL_CNT, 1
    JE HS_CR_NEW_BEST
    CMP AX, HS_BEST_WPM
    JA HS_CR_NEW_BEST
    JB HS_CR_STORE_ARR
    CMP BX, HS_BEST_ACC
    JBE HS_CR_STORE_ARR

HS_CR_NEW_BEST:
    MOV HS_BEST_WPM, AX
    MOV HS_BEST_ACC, BX
    MOV CX, HS_TOTAL_CNT
    MOV HS_BEST_NUM, CX

HS_CR_STORE_ARR:
    ; Push into sliding window HS_WPM_ARR / HS_ACC_ARR (max 10 entries)
    MOV CX, HS_HIST_CNT
    CMP CX, HS_MAX_HIST
    JB HS_CR_APPEND

    ; Window full (10 entries): shift indices 1..9 left into 0..8
    XOR DI, DI                  ; Destination offset (0, 2, ..., 16)
    MOV SI, 2                   ; Source offset (2, 4, ..., 18)
    MOV CX, 9                   ; HS_MAX_HIST - 1 (literal avoids emu8086 EQU quirk)
HS_CR_SHIFT:
    MOV DX, HS_WPM_ARR[SI]
    MOV HS_WPM_ARR[DI], DX
    MOV DX, HS_ACC_ARR[SI]
    MOV HS_ACC_ARR[DI], DX
    ADD DI, 2
    ADD SI, 2
    LOOP HS_CR_SHIFT

    ; Write newest entry at slot 9 (byte offset 18)
    MOV DI, 18
    MOV HS_WPM_ARR[DI], AX
    MOV HS_ACC_ARR[DI], BX
    JMP HS_CR_EXIT

HS_CR_APPEND:
    MOV DI, CX
    SHL DI, 1                   ; Word offset = index * 2
    MOV HS_WPM_ARR[DI], AX
    MOV HS_ACC_ARR[DI], BX
    INC WORD PTR HS_HIST_CNT

HS_CR_EXIT:
    POP DI
    POP SI
    POP CX
    POP BX
    POP AX
    RET
HS_COMMIT_REC ENDP

; ----------------------------------------------------------------------------
; HS_DRAW_SCREEN - Render full 80x25 History & ASCII Progress Graph screen
; IN:  AX = load status (0 = OK, 1 = no history, 2 = I/O error)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
HS_DRAW_SCREEN PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV BX, AX                  ; Save load status in BX

    ; Reset to clean 80x25 16-color text mode
    MOV AX, 0003H
    INT 10H

    ; Header bar (row 0)
    MOV DH, 0
    MOV AH, HS_ATTR_HEADER
    CALL HS_CLEAR_ROW
    MOV DH, 0
    MOV DL, 2
    MOV AH, HS_ATTR_HEADER
    LEA SI, HS_MSG_HDR
    CALL HS_DRAW_STR_AT

    ; Top border (row 2)
    MOV DH, 2
    MOV DL, 2
    MOV AH, HS_ATTR_BORDER
    LEA SI, HS_MSG_RULE
    CALL HS_DRAW_STR_AT

    ; Whose history this is (row 3)
    MOV DH, 3
    MOV DL, 4
    MOV AH, HS_ATTR_VALUE
    LEA SI, HS_MSG_USER
    CALL HS_DRAW_STR_AT_ADV
    MOV CX, CUR_USER_LEN
    JCXZ HS_DS_STATUS
    LEA SI, CUR_USER
HS_DS_USER_LOOP:
    MOV AL, [SI]
    CALL HS_PUT_CELL            ; AH = attribute (still HS_ATTR_VALUE)
    INC DL
    INC SI
    LOOP HS_DS_USER_LOOP

HS_DS_STATUS:
    ; Handle empty history / I/O error states cleanly
    CMP BX, 2
    JE HS_DS_IO_ERR
    CMP BX, 1
    JE HS_DS_EMPTY
    CMP WORD PTR HS_HIST_CNT, 0
    JE HS_DS_EMPTY
    JMP HS_DS_CONTENT

HS_DS_IO_ERR:
    MOV DH, 6
    MOV DL, 4
    MOV AH, HS_ATTR_BAD
    LEA SI, HS_MSG_IO_ERR
    CALL HS_DRAW_STR_AT
    JMP HS_DS_FOOTER

HS_DS_EMPTY:
    MOV DH, 6
    MOV DL, 4
    MOV AH, HS_ATTR_WARN
    LEA SI, HS_MSG_NO_HIST
    CALL HS_DRAW_STR_AT
    MOV DH, 8
    MOV DL, 4
    MOV AH, HS_ATTR_LABEL
    LEA SI, HS_MSG_NO_HINT
    CALL HS_DRAW_STR_AT
    JMP HS_DS_FOOTER

HS_DS_CONTENT:
    ; --- Section 1: Personal Best & Summary ---
    MOV DH, 4
    MOV DL, 4
    MOV AH, HS_ATTR_CYAN
    LEA SI, HS_MSG_SEC_SUM
    CALL HS_DRAW_STR_AT

    ; Row 5: Total Sessions + Latest
    MOV DH, 5
    MOV DL, 4
    MOV AH, HS_ATTR_LABEL
    LEA SI, HS_MSG_TOTAL
    CALL HS_DRAW_STR_AT_ADV
    MOV AX, HS_TOTAL_CNT
    MOV BL, HS_ATTR_VALUE
    CALL HS_PRINT_UINT

    MOV DH, 5
    MOV DL, 36
    MOV AH, HS_ATTR_LABEL
    LEA SI, HS_MSG_LATEST
    CALL HS_DRAW_STR_AT_ADV
    MOV AX, HS_LAST_WPM
    MOV BL, HS_ATTR_VALUE
    CALL HS_PRINT_UINT
    MOV AH, HS_ATTR_LABEL
    LEA SI, HS_MSG_WPM_U
    CALL HS_DRAW_STR_AT_ADV
    LEA SI, HS_MSG_OPEN_P
    CALL HS_DRAW_STR_AT_ADV
    MOV AX, HS_LAST_ACC
    MOV BL, HS_ATTR_VALUE
    CALL HS_PRINT_UINT
    MOV AH, HS_ATTR_LABEL
    LEA SI, HS_MSG_CLOSE_P
    CALL HS_DRAW_STR_AT_ADV

    ; Row 6: Personal Best (highlighted green)
    MOV DH, 6
    MOV DL, 4
    MOV AH, HS_ATTR_GOOD
    LEA SI, HS_MSG_BEST
    CALL HS_DRAW_STR_AT_ADV
    MOV AX, HS_BEST_WPM
    MOV BL, HS_ATTR_GOOD
    CALL HS_PRINT_UINT
    MOV AH, HS_ATTR_GOOD
    LEA SI, HS_MSG_WPM_U
    CALL HS_DRAW_STR_AT_ADV
    LEA SI, HS_MSG_OPEN_P
    CALL HS_DRAW_STR_AT_ADV
    MOV AX, HS_BEST_ACC
    MOV BL, HS_ATTR_GOOD
    CALL HS_PRINT_UINT
    MOV AH, HS_ATTR_GOOD
    LEA SI, HS_MSG_CLOSE_P
    CALL HS_DRAW_STR_AT_ADV
    LEA SI, HS_MSG_ATT_OPEN
    CALL HS_DRAW_STR_AT_ADV
    MOV AX, HS_BEST_NUM
    MOV BL, HS_ATTR_GOOD
    CALL HS_PRINT_UINT
    MOV AH, HS_ATTR_GOOD
    LEA SI, HS_MSG_ATT_CLS
    CALL HS_DRAW_STR_AT_ADV

    ; Row 7: Average Speed + Average Accuracy
    MOV DH, 7
    MOV DL, 4
    MOV AH, HS_ATTR_LABEL
    LEA SI, HS_MSG_AVG_WPM
    CALL HS_DRAW_STR_AT_ADV
    MOV AX, HS_AVG_WPM
    MOV BL, HS_ATTR_CYAN
    CALL HS_PRINT_UINT
    MOV AH, HS_ATTR_LABEL
    LEA SI, HS_MSG_WPM_U
    CALL HS_DRAW_STR_AT_ADV

    MOV DH, 7
    MOV DL, 36
    MOV AH, HS_ATTR_LABEL
    LEA SI, HS_MSG_AVG_ACC
    CALL HS_DRAW_STR_AT_ADV
    MOV AX, HS_AVG_ACC
    MOV BL, HS_ATTR_CYAN
    CALL HS_PRINT_UINT
    MOV AH, HS_ATTR_LABEL
    LEA SI, HS_MSG_PCT
    CALL HS_DRAW_STR_AT_ADV

    ; Thin divider (row 8)
    MOV DH, 8
    MOV DL, 2
    MOV AH, HS_ATTR_DIM
    LEA SI, HS_MSG_THIN
    CALL HS_DRAW_STR_AT

    ; --- Section 2: ASCII Progress Bar Graph ---
    MOV DH, 9
    MOV DL, 4
    MOV AH, HS_ATTR_CYAN
    LEA SI, HS_MSG_SEC_GRP
    CALL HS_DRAW_STR_AT

    ; Draw up to 10 bars on rows 10..19
    XOR SI, SI                  ; Slot index (0..HS_HIST_CNT-1)
    MOV DH, 10                  ; Starting screen row
HS_DS_BAR_LOOP:
    CMP SI, HS_HIST_CNT
    JAE HS_DS_FOOTER
    CALL HS_DRAW_ROW
    INC SI
    INC DH
    JMP HS_DS_BAR_LOOP

HS_DS_FOOTER:
    ; Bottom border (row 21)
    MOV DH, 21
    MOV DL, 2
    MOV AH, HS_ATTR_BORDER
    LEA SI, HS_MSG_RULE
    CALL HS_DRAW_STR_AT

    MOV DH, 22
    MOV DL, 4
    MOV AH, HS_ATTR_CYAN
    LEA SI, HS_MSG_PRESS
    CALL HS_DRAW_STR_AT

    MOV DH, 22
    MOV DL, 39
    CALL HS_SET_CURSOR

    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
HS_DRAW_SCREEN ENDP

; ----------------------------------------------------------------------------
; HS_DRAW_ROW - Render one progress graph row on screen row DH for slot SI
; IN:  SI = slot index (0..9), DH = screen row (10..19)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
HS_DRAW_ROW PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    ; Compute word offset DI = SI * 2 and 1-based attempt number CX
    MOV BX, HS_FIRST_NUM
    ADD BX, SI                  ; BX = attempt # for this row
    MOV CX, SI
    SHL CX, 1                   ; CX = word offset into arrays
    MOV SI, CX                  ; SI = word offset

    ; Determine if this row is the all-time Personal Best (save flag in CH)
    XOR CH, CH
    CMP BX, HS_BEST_NUM
    JNE HS_DR_NOT_BEST
    MOV CH, 1
HS_DR_NOT_BEST:

    ; Label "#NNN | " starting at col 4
    MOV DL, 4
    MOV AL, '#'
    MOV AH, HS_ATTR_DIM
    CALL HS_PUT_CELL
    INC DL

    PUSH CX                     ; Save best flag in CH across call
    MOV AX, BX
    MOV BL, HS_ATTR_VALUE
    TEST CH, CH
    JZ HS_DR_NUM_CLR
    MOV BL, HS_ATTR_GOOD
HS_DR_NUM_CLR:
    CALL HS_PRINT_UINT_RJ       ; Prints 3-char right-aligned number (advances DL +3)
    POP CX

    ; Separator " | "
    MOV AH, HS_ATTR_DIM
    PUSH SI
    LEA SI, HS_MSG_BAR_SEP
    CALL HS_DRAW_STR_AT_ADV
    POP SI

    ; Load WPM & ACC for this slot
    MOV AX, HS_WPM_ARR[SI]
    MOV BX, HS_ACC_ARR[SI]      ; Keep ACC in BX

    ; Draw 40-char scaled bar starting at DL (= col 11)
    CALL HS_DRAW_BAR            ; Advances DL by HS_BAR_WIDTH (40) -> col 51

    ; Space before WPM value
    INC DL

    ; Print WPM right-aligned (3 chars) + " WPM  "
    PUSH BX                     ; Save ACC
    MOV BL, HS_ATTR_VALUE
    TEST CH, CH
    JZ HS_DR_WPM_CLR
    MOV BL, HS_ATTR_GOOD
HS_DR_WPM_CLR:
    CALL HS_PRINT_UINT_RJ
    MOV AH, HS_ATTR_LABEL
    PUSH SI
    LEA SI, HS_MSG_WPM_U
    CALL HS_DRAW_STR_AT_ADV
    POP SI
    POP BX                      ; Restore ACC

    ; Two spaces then ACC%
    ADD DL, 2
    MOV AX, BX
    MOV BL, HS_ATTR_GOOD
    CMP AX, 90
    JAE HS_DR_ACC_CLR
    MOV BL, HS_ATTR_WARN
    CMP AX, 70
    JAE HS_DR_ACC_CLR
    MOV BL, HS_ATTR_BAD
HS_DR_ACC_CLR:
    CALL HS_PRINT_UINT_RJ
    MOV AH, HS_ATTR_LABEL
    PUSH SI
    LEA SI, HS_MSG_PCT
    CALL HS_DRAW_STR_AT_ADV
    POP SI

    ; Optional " [BEST]" tag on the all-time personal best row
    TEST CH, CH
    JZ HS_DR_DONE
    MOV AH, HS_ATTR_GOOD
    LEA SI, HS_MSG_BEST_TAG
    CALL HS_DRAW_STR_AT_ADV

HS_DR_DONE:
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
HS_DRAW_ROW ENDP

; ----------------------------------------------------------------------------
; HS_DRAW_BAR - Draw 40-cell scaled ASCII WPM bar at (DH, DL)
; IN:  AX = WPM, CH = 1 if Personal Best row (else 0), DH = row, DL = col
; OUT: DL = updated col (DL + 40)
; NOTE: Preserves AX, BX, CX, DH, SI, DI.
; ----------------------------------------------------------------------------
HS_DRAW_BAR PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH SI
    PUSH DI

    MOV SI, AX                  ; Save WPM in SI
    MOV DI, DX                  ; Save caller (DH=row, DL=col) across MUL/DIV!
    PUSH CX                     ; Save caller CH (best flag) across math

    ; Compute filled = round(WPM * HS_BAR_WIDTH / HS_SCALE_MAX)
    MOV BX, HS_SCALE_MAX
    TEST BX, BX
    JNZ HS_DB_SCALE_OK
    MOV BX, 10
HS_DB_SCALE_OK:
    MOV CX, HS_BAR_WIDTH
    MUL CX                      ; DX:AX = WPM * 40 (clobbers DX!)
    MOV CX, BX
    SHR CX, 1
    ADD AX, CX
    ADC DX, 0
    CMP DX, BX
    JAE HS_DB_FULL
    DIV BX                      ; AX = filled (0..40) (clobbers DX!)
    CMP AX, HS_BAR_WIDTH
    JBE HS_DB_FILLED_OK
HS_DB_FULL:
    MOV AX, HS_BAR_WIDTH
HS_DB_FILLED_OK:
    ; Ensure any non-zero WPM draws at least 1 visible '#'
    TEST SI, SI
    JZ HS_DB_MIN_OK
    TEST AX, AX
    JNZ HS_DB_MIN_OK
    MOV AX, 1
HS_DB_MIN_OK:
    MOV BH, AL                  ; BH = filled count (0..40)
    POP CX                      ; Restore caller CH (best flag)
    MOV DX, DI                  ; Restore caller (DH=row, DL=col)

    ; Choose bar color: green if BEST, cyan if >= avg WPM, yellow otherwise
    MOV BL, HS_ATTR_GOOD
    TEST CH, CH
    JNZ HS_DB_CLR_OK
    MOV BL, HS_ATTR_CYAN
    CMP SI, HS_AVG_WPM
    JAE HS_DB_CLR_OK
    MOV BL, HS_ATTR_WARN
HS_DB_CLR_OK:

    XOR CH, CH                  ; Slot counter (0..39)
    MOV CL, HS_BAR_WIDTH
HS_DB_LOOP:
    CMP CH, BH
    JB HS_DB_FILL
    MOV AL, '-'
    MOV AH, HS_ATTR_DIM
    CALL HS_PUT_CELL
    JMP HS_DB_NEXT
HS_DB_FILL:
    MOV AL, '#'
    MOV AH, BL
    CALL HS_PUT_CELL
HS_DB_NEXT:
    INC DL
    INC CH
    DEC CL
    JNZ HS_DB_LOOP

    POP DI
    POP SI
    POP CX
    POP BX
    POP AX
    RET
HS_DRAW_BAR ENDP

; ----------------------------------------------------------------------------
; HS_FMT_UINT_BUF - Write unsigned 16-bit integer AX as ASCII digits at ES:DI
; IN:  AX = value (0..65535), ES:DI = output buffer
; OUT: DI = updated pointer after last digit
; NOTE: Preserves AX, BX, CX, DX, SI.
; ----------------------------------------------------------------------------
HS_FMT_UINT_BUF PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    MOV BX, 10
    XOR CX, CX

    TEST AX, AX
    JNZ HS_FUB_DIV
    MOV AL, '0'
    STOSB
    JMP HS_FUB_DONE

HS_FUB_DIV:
    XOR DX, DX
    DIV BX
    PUSH DX
    INC CX
    TEST AX, AX
    JNZ HS_FUB_DIV

HS_FUB_OUT:
    POP AX
    ADD AL, '0'
    STOSB
    LOOP HS_FUB_OUT             ; CX >= 1 guaranteed here

HS_FUB_DONE:
    POP DX
    POP CX
    POP BX
    POP AX
    RET
HS_FMT_UINT_BUF ENDP

; ----------------------------------------------------------------------------
; HS_PRINT_UINT - Print unsigned 16-bit integer AX at (DH, DL), advances DL
; IN:  AX = value, DH = row, DL = col, BL = attribute
; OUT: DL = updated col
; NOTE: Preserves AX, BX, CX, DH, SI, DI.
; ----------------------------------------------------------------------------
HS_PRINT_UINT PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV SI, DX                  ; Save DH, DL
    MOV CL, BL                  ; Save attribute
    MOV BX, 10
    XOR CH, CH

    TEST AX, AX
    JNZ HS_PU_DIV
    MOV AL, '0'
    MOV AH, CL
    CALL HS_PUT_CELL
    INC DL
    JMP HS_PU_DONE

HS_PU_DIV:
    XOR DX, DX
    DIV BX
    PUSH DX
    INC CH
    TEST AX, AX
    JNZ HS_PU_DIV

    MOV DX, SI
HS_PU_OUT:
    POP AX
    ADD AL, '0'
    MOV AH, CL
    CALL HS_PUT_CELL
    INC DL
    DEC CH
    JNZ HS_PU_OUT

HS_PU_DONE:
    MOV BL, DL
    POP SI
    POP DX
    MOV DL, BL
    POP CX
    POP BX
    POP AX
    RET
HS_PRINT_UINT ENDP

; ----------------------------------------------------------------------------
; HS_PRINT_UINT_RJ - Print 0..999 right-aligned in 3 columns at (DH, DL)
; IN:  AX = value (clamped to 999), DH = row, DL = col, BL = attribute
; OUT: DL = updated col (+3)
; NOTE: Preserves AX, BX, CX, DH, SI, DI.
; ----------------------------------------------------------------------------
HS_PRINT_UINT_RJ PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH SI

    CMP AX, 999
    JBE HS_PRJ_OK
    MOV AX, 999
HS_PRJ_OK:
    ; Count digits: <10 -> 2 spaces, <100 -> 1 space, >=100 -> 0 spaces
    MOV CL, 0
    CMP AX, 100
    JAE HS_PRJ_PAD
    MOV CL, 1
    CMP AX, 10
    JAE HS_PRJ_PAD
    MOV CL, 2

HS_PRJ_PAD:
    TEST CL, CL
    JZ HS_PRJ_NUM
    PUSH AX
    MOV AL, ' '
    MOV AH, BL
    CALL HS_PUT_CELL
    POP AX
    INC DL
    DEC CL
    JMP HS_PRJ_PAD

HS_PRJ_NUM:
    CALL HS_PRINT_UINT

    POP SI
    POP CX
    POP BX
    POP AX
    RET
HS_PRINT_UINT_RJ ENDP

; ----------------------------------------------------------------------------
; HS_SET_CURSOR - Move BIOS hardware cursor on page 0
; IN:  DH = row (0..24), DL = col (0..79)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
HS_SET_CURSOR PROC
    PUSH AX
    PUSH BX
    MOV AH, 02H
    XOR BH, BH
    INT 10H
    POP BX
    POP AX
    RET
HS_SET_CURSOR ENDP

; ----------------------------------------------------------------------------
; HS_PUT_CELL - Write single char + attribute via BIOS INT 10h/02h+09h
; IN:  DH = row (0..24), DL = col (0..79), AL = char, AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
HS_PUT_CELL PROC
    PUSH AX
    PUSH BX
    PUSH CX

    PUSH AX
    MOV AH, 02H
    XOR BH, BH
    INT 10H
    POP AX

    MOV BL, AH
    MOV AH, 09H
    XOR BH, BH
    MOV CX, 1
    INT 10H

    POP CX
    POP BX
    POP AX
    RET
HS_PUT_CELL ENDP

; ----------------------------------------------------------------------------
; HS_CLEAR_ROW - Clear an entire 80-col row via single INT 10h/09h (CX=80)
; IN:  DH = row (0..24), AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
HS_CLEAR_ROW PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    MOV BL, AH
    XOR DL, DL
    MOV AH, 02H
    XOR BH, BH
    INT 10H

    MOV AH, 09H
    MOV AL, ' '
    XOR BH, BH
    MOV CX, 80
    INT 10H

    POP DX
    POP CX
    POP BX
    POP AX
    RET
HS_CLEAR_ROW ENDP

; ----------------------------------------------------------------------------
; HS_DRAW_STR_AT - Draw '$'-terminated string at (DH, DL) with attribute AH
; IN:  DS:SI -> string, DH = row, DL = col, AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
HS_DRAW_STR_AT PROC
    PUSH AX
    PUSH DX
    PUSH SI
    CALL HS_DRAW_STR_AT_ADV
    POP SI
    POP DX
    POP AX
    RET
HS_DRAW_STR_AT ENDP

; ----------------------------------------------------------------------------
; HS_DRAW_STR_AT_ADV - Draw '$'-string via INT 10h/13h, advances DL
; IN:  DS:SI -> string, DH = row, DL = col, AH = attribute
; OUT: DL = next column after string
; NOTE: Preserves AX, BX, CX, DH, SI, DI.
; ----------------------------------------------------------------------------
HS_DRAW_STR_AT_ADV PROC
    PUSH ES
    PUSH BP
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DI

    MOV BL, AH

    MOV AX, DS
    MOV ES, AX
    CLD
    MOV DI, SI
    MOV AL, '$'
    MOV CX, 80
    REPNE SCASB
    JNE HS_DSA_FULL
    MOV AX, 79
    SUB AX, CX
    MOV CX, AX
    JMP HS_DSA_DRAW
HS_DSA_FULL:
    MOV CX, 80

HS_DSA_DRAW:
    TEST CX, CX
    JZ HS_DSA_DONE
    MOV BP, SI
    XOR BH, BH
    MOV AX, 1300H               ; AL=00h: don't move cursor, attr in BL
    INT 10H
    ADD DL, CL

HS_DSA_DONE:
    POP DI
    POP CX
    POP BX
    POP AX
    POP BP
    POP ES
    RET
HS_DRAW_STR_AT_ADV ENDP
