; ============================================================================
; Feature 6 (Member 3): Leaderboard and User Ranking System
; ============================================================================
; Public Entry Points (called from src/main.asm):
;   UPDATE_LEADERBOARD - After a session, append CUR_USER,LAST_WPM,LAST_ACC to
;                      C:\LEADER.TXT if it beats that user's best score.
;   SHOW_LEADERBOARD - Read user records from C:\LEADER.TXT, compute combined
;                      speed-and-accuracy score, sort descending (Bubble Sort
;                      over index array LD_ORDER), and display the Top 10.
;
; File format (data/LEADER.TXT, placed in emu8086\vdrive\C\):
;   # Format: USERNAME,WPM,ACCURACY
;   Alice,62,97
;   Bob,55,90
;
; A user may have several lines (one per new best); only the best one is ranked.
;
; Combined score formula (no floating point):
;   SCORE = round((WPM * ACC) / 100)   using 32-bit DX:AX intermediate
;   Tie-breakers: higher WPM first, then higher Accuracy.
;
; Rendering & emu8086 hygiene:
;   - Uses native BIOS INT 10h (AH=02h / 09h / 13h, AL=00h).
;   - Streaming byte-by-byte parser handles comments, blank lines, optional
;     spaces, long usernames (truncated to 16 chars), lines split across
;     512-byte read chunks, and EOF without trailing newline.
;   - Sorts 1-byte indices in LD_ORDER instead of copying 16-byte strings.
;   - All data/constants live in src/shared_data.inc (no .DATA/.CODE switches).
;   - All internal labels and helper PROCs use the LD_ prefix.
; ============================================================================

; ----------------------------------------------------------------------------
; SHOW_LEADERBOARD - Load, score, sort, and render the Top 10 leaderboard
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
SHOW_LEADERBOARD PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    ; Load & parse C:\LEADER.TXT -> AX = 0 OK, 1 missing/empty, 2 I/O error
    CALL LD_LOAD_LEADER

    ; Sort descending only when records were loaded (AX == 0)
    TEST AX, AX
    JNZ LD_SL_DRAW
    CALL LD_SORT_RECORDS

LD_SL_DRAW:
    ; Draw the 80x25 leaderboard screen (handles empty/error states too)
    CALL LD_DRAW_SCREEN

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
SHOW_LEADERBOARD ENDP

; ----------------------------------------------------------------------------
; UPDATE_LEADERBOARD - Record the finished session if it is the user's best
; IN:  CUR_USER, CUR_USER_LEN, LAST_WPM, LAST_ACC, TYPED_LEN, TP_ABORTED
; OUT: Appends to C:\LEADER.TXT on a new best score; prints status
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
UPDATE_LEADERBOARD PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI
    PUSH ES

    ; Skip cancelled sessions, empty sessions, and missing users
    CMP BYTE PTR TP_ABORTED, 1
    JE LD_UL_SKIP
    CMP WORD PTR TYPED_LEN, 0
    JE LD_UL_SKIP
    CMP WORD PTR CUR_USER_LEN, 0
    JE LD_UL_SKIP

    CALL LD_LOAD_LEADER         ; OUT: AX = 0 OK, 1 missing/empty, 2 I/O error
    CMP AX, 2
    JNE LD_UL_SCORE
    JMP LD_UL_FAIL
LD_UL_SKIP:
    JMP LD_UL_EXIT

LD_UL_SCORE:
    MOV AX, LAST_WPM            ; Already clamped to 0..999 by metrics.inc
    MOV BX, LAST_ACC            ; Already clamped to 0..100 by metrics.inc
    MOV LD_CUR_WPM, AX
    MOV LD_CUR_ACC, BX
    CALL LD_CALC_SCORE
    MOV DX, AX                  ; DX = this session's score
    TEST DX, DX
    JZ LD_UL_SKIP               ; A zero score is not worth ranking

    ; Compare with the user's best score so far, if any
    LEA SI, CUR_USER
    MOV CX, CUR_USER_LEN
    CALL LD_FIND_NAME           ; OUT: CF = 0 -> BX = slot
    JC LD_UL_BUILD
    CALL LD_CMP_SLOT
    JBE LD_UL_SKIP              ; Not better -> leave the file alone

LD_UL_BUILD:
    ; Build "USERNAME,WPM,ACC\r\n" in LD_LINE_BUF
    MOV AX, DS
    MOV ES, AX
    CLD
    LEA DI, LD_LINE_BUF
    REP MOVSB                   ; SI -> CUR_USER, CX = CUR_USER_LEN
    MOV AL, ','
    STOSB
    MOV AX, LD_CUR_WPM
    CALL HS_FMT_UINT_BUF        ; Writes digits at ES:DI, advances DI
    MOV AL, ','
    STOSB
    MOV AX, LD_CUR_ACC
    CALL HS_FMT_UINT_BUF
    MOV AL, 0DH
    STOSB
    MOV AL, 0AH
    STOSB

    LEA SI, LD_LINE_BUF
    MOV CX, DI
    SUB CX, SI                  ; CX = line length
    LEA DX, FILE_LEADER
    CALL AU_APPEND_LINE
    JC LD_UL_FAIL
    LEA DX, LD_MSG_NEW_BEST
    JMP LD_UL_PRINT

LD_UL_FAIL:
    LEA DX, LD_MSG_SAVE_ERR
LD_UL_PRINT:
    MOV AH, 09H
    INT 21H

LD_UL_EXIT:
    POP ES
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
UPDATE_LEADERBOARD ENDP

; ----------------------------------------------------------------------------
; LD_FIND_NAME - Find a username among the stored slots (ignores case)
; IN:  SI -> name, CX = length
; OUT: CF = 0 and BX = slot index if found; CF = 1 and BX = 0FFFFh if not
; NOTE: Preserves AX, CX, DX, SI, DI.
; ----------------------------------------------------------------------------
LD_FIND_NAME PROC
    PUSH DX
    PUSH DI

    XOR BX, BX
    LEA DI, LD_NAMES            ; DI -> name of slot BX
LD_FN_LOOP:
    CMP BX, LD_CNT
    JAE LD_FN_NONE
    XOR DH, DH
    MOV DL, LD_NAME_LEN[BX]
    CALL AU_NAMES_EQUAL         ; OUT: ZF = 1 if equal
    JE LD_FN_FOUND
    INC BX
    ADD DI, LD_NAME_WIDTH
    JMP LD_FN_LOOP

LD_FN_FOUND:
    CLC
    JMP LD_FN_DONE
LD_FN_NONE:
    MOV BX, 0FFFFH
    STC

LD_FN_DONE:
    POP DI                      ; POP does not change CF
    POP DX
    RET
LD_FIND_NAME ENDP

; ----------------------------------------------------------------------------
; LD_CMP_SLOT - Compare the current record with stored slot BX
;               (score first, then WPM, then accuracy)
; IN:  DX = score, LD_CUR_WPM, LD_CUR_ACC, BX = slot index
; OUT: Flags as after CMP current, stored (JA = current record is better)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_CMP_SLOT PROC
    PUSH AX
    PUSH DI

    MOV DI, BX
    SHL DI, 1
    CMP DX, LD_SCORE_ARR[DI]
    JNE LD_CS2_DONE
    MOV AX, LD_CUR_WPM
    CMP AX, LD_WPM_ARR[DI]
    JNE LD_CS2_DONE
    MOV AX, LD_CUR_ACC
    CMP AX, LD_ACC_ARR[DI]

LD_CS2_DONE:
    POP DI                      ; POP does not change flags
    POP AX
    RET
LD_CMP_SLOT ENDP

; ----------------------------------------------------------------------------
; LD_LOAD_LEADER - Stream & parse C:\LEADER.TXT into parallel arrays
; OUT: AX = 0 (>= 1 valid record), 1 (missing / empty), 2 (I/O error)
; NOTE: Preserves BX, CX, DX, SI, DI.
; ----------------------------------------------------------------------------
LD_LOAD_LEADER PROC
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    CALL LD_RESET_STATE
    MOV WORD PTR LD_FILE_HDL, 0

    ; Open C:\LEADER.TXT read-only (never use AH=3Ch when reading!)
    MOV AH, 3DH
    MOV AL, 0
    LEA DX, FILE_LEADER
    INT 21H
    JNC LD_LL_OPENED

    ; Missing file (02h) shows friendly empty-state message
    CMP AX, 02H
    JNE LD_LL_IO_ERR
    MOV AX, 1
    JMP LD_LL_DONE

LD_LL_OPENED:
    MOV LD_FILE_HDL, AX

LD_LL_READ_LOOP:
    MOV AH, 3FH
    MOV BX, LD_FILE_HDL
    MOV CX, LD_BUF_SIZE
    LEA DX, LD_READ_BUF
    INT 21H
    JC LD_LL_CLOSE_ERR

    TEST AX, AX                 ; EOF reached when AX == 0
    JZ LD_LL_EOF

    MOV CX, AX
    LEA SI, LD_READ_BUF
LD_LL_BYTE_LOOP:
    MOV AL, [SI]
    CALL LD_FEED_BYTE
    INC SI
    DEC CX
    JNZ LD_LL_BYTE_LOOP

    JMP LD_LL_READ_LOOP

LD_LL_EOF:
    ; Commit final line if file ended cleanly without trailing CR/LF
    CMP BYTE PTR LD_STATE, 4
    JNE LD_LL_CLOSE_OK
    CMP BYTE PTR LD_HAVE_WPM, 1
    JNE LD_LL_CLOSE_OK
    CMP BYTE PTR LD_HAVE_ACC, 1
    JNE LD_LL_CLOSE_OK
    CALL LD_COMMIT_REC

LD_LL_CLOSE_OK:
    MOV AH, 3EH
    MOV BX, LD_FILE_HDL
    INT 21H
    MOV WORD PTR LD_FILE_HDL, 0
    JC LD_LL_IO_ERR

    CMP WORD PTR LD_CNT, 0
    JZ LD_LL_EMPTY

    XOR AX, AX                  ; Success
    JMP LD_LL_DONE

LD_LL_EMPTY:
    MOV AX, 1
    JMP LD_LL_DONE

LD_LL_CLOSE_ERR:
    CMP WORD PTR LD_FILE_HDL, 0
    JE LD_LL_IO_ERR
    MOV AH, 3EH
    MOV BX, LD_FILE_HDL
    INT 21H
    MOV WORD PTR LD_FILE_HDL, 0

LD_LL_IO_ERR:
    MOV AX, 2

LD_LL_DONE:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    RET
LD_LOAD_LEADER ENDP

; ----------------------------------------------------------------------------
; LD_RESET_STATE - Zero parser state, counts, and user record arrays
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_RESET_STATE PROC
    PUSH ES
    PUSH AX
    PUSH CX
    PUSH DI

    MOV BYTE PTR LD_STATE, 0
    MOV BYTE PTR LD_HAVE_WPM, 0
    MOV BYTE PTR LD_HAVE_ACC, 0
    MOV BYTE PTR LD_CUR_NLEN, 0
    MOV WORD PTR LD_CUR_WPM, 0
    MOV WORD PTR LD_CUR_ACC, 0

    MOV WORD PTR LD_TOTAL_CNT, 0
    MOV WORD PTR LD_CNT, 0
    MOV WORD PTR LD_TOP_SCORE, 0
    MOV WORD PTR LD_SCORE_SCALE, 1

    MOV AX, DS
    MOV ES, AX
    CLD
    XOR AX, AX

    LEA DI, LD_CUR_NAME
    MOV CX, 8                   ; 16 bytes = 8 words
    REP STOSW

    LEA DI, LD_NAMES
    MOV CX, 160                 ; 320 bytes = 160 words
    REP STOSW

    LEA DI, LD_NAME_LEN
    MOV CX, 10                  ; 20 bytes = 10 words
    REP STOSW

    LEA DI, LD_WPM_ARR
    MOV CX, LD_MAX_USERS
    REP STOSW

    LEA DI, LD_ACC_ARR
    MOV CX, LD_MAX_USERS
    REP STOSW

    LEA DI, LD_SCORE_ARR
    MOV CX, LD_MAX_USERS
    REP STOSW

    ; Initialize LD_ORDER[i] = i for i = 0..19
    XOR AX, AX
    LEA DI, LD_ORDER
    MOV CX, LD_MAX_USERS
LD_RS_ORD:
    STOSB
    INC AL
    LOOP LD_RS_ORD

    POP DI
    POP CX
    POP AX
    POP ES
    RET
LD_RESET_STATE ENDP

; ----------------------------------------------------------------------------
; LD_FEED_BYTE - Streaming parser for "USERNAME,WPM,ACC" lines
; IN:  AL = next byte from C:\LEADER.TXT
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_FEED_BYTE PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV BL, LD_STATE
    CMP BL, 0
    JE LD_FB_S0
    CMP BL, 1
    JE LD_FB_S1
    CMP BL, 2
    JE LD_FB_S2
    CMP BL, 3
    JE LD_FB_S3
    JMP LD_FB_S4

; --- State 0: Start of line (skip leading spaces/tabs/blank lines) ---
LD_FB_S0:
    CMP AL, '#'                 ; Comment line -> skip until CR/LF
    JE LD_FB_SET_SKIP
    CMP AL, ' '
    JE LD_FB_DONE
    CMP AL, 09H
    JE LD_FB_DONE
    CMP AL, 0DH
    JE LD_FB_DONE
    CMP AL, 0AH
    JE LD_FB_DONE
    CMP AL, ','                 ; Empty username -> skip malformed line
    JE LD_FB_SET_SKIP

    ; First character of username
    CALL LD_SANITIZE_CH
    MOV LD_CUR_NAME[0], AL
    MOV BYTE PTR LD_CUR_NLEN, 1
    MOV WORD PTR LD_CUR_WPM, 0
    MOV WORD PTR LD_CUR_ACC, 0
    MOV BYTE PTR LD_HAVE_WPM, 0
    MOV BYTE PTR LD_HAVE_ACC, 0
    MOV BYTE PTR LD_STATE, 2
    JMP LD_FB_DONE

; --- State 1: Skipping comment or malformed line ---
LD_FB_S1:
    CMP AL, 0DH
    JE LD_FB_RESET
    CMP AL, 0AH
    JE LD_FB_RESET
    JMP LD_FB_DONE

; --- State 2: Collecting username until comma ---
LD_FB_S2:
    CMP AL, ','
    JE LD_FB_TO_WPM
    CMP AL, 0DH
    JE LD_FB_RESET
    CMP AL, 0AH
    JE LD_FB_RESET

    ; Store up to 16 chars; discard overflow chars cleanly until comma
    XOR BH, BH
    MOV BL, LD_CUR_NLEN
    CMP BL, LD_NAME_WIDTH
    JAE LD_FB_DONE
    CALL LD_SANITIZE_CH
    MOV LD_CUR_NAME[BX], AL
    INC BYTE PTR LD_CUR_NLEN
    JMP LD_FB_DONE

LD_FB_TO_WPM:
    MOV BYTE PTR LD_STATE, 3
    JMP LD_FB_DONE

; --- State 3: Accumulating WPM digits before second comma ---
LD_FB_S3:
    CMP AL, ','
    JE LD_FB_TO_ACC
    CMP AL, ' '
    JE LD_FB_DONE
    CMP AL, 09H
    JE LD_FB_DONE
    CMP AL, 0DH
    JE LD_FB_RESET
    CMP AL, 0AH
    JE LD_FB_RESET

    CMP AL, '0'
    JB LD_FB_SET_SKIP
    CMP AL, '9'
    JA LD_FB_SET_SKIP

    ; LD_CUR_WPM = min(999, LD_CUR_WPM * 10 + digit)
    SUB AL, '0'
    XOR AH, AH
    MOV CX, AX
    MOV AX, LD_CUR_WPM
    MOV BX, 10
    MUL BX
    TEST DX, DX
    JNZ LD_FB_WPM_CAP
    ADD AX, CX
    JC LD_FB_WPM_CAP
    CMP AX, 999
    JBE LD_FB_WPM_SET
LD_FB_WPM_CAP:
    MOV AX, 999
LD_FB_WPM_SET:
    MOV LD_CUR_WPM, AX
    MOV BYTE PTR LD_HAVE_WPM, 1
    JMP LD_FB_DONE

LD_FB_TO_ACC:
    ; Require at least one WPM digit before advancing to ACC
    CMP BYTE PTR LD_HAVE_WPM, 1
    JNE LD_FB_SET_SKIP
    MOV BYTE PTR LD_STATE, 4
    JMP LD_FB_DONE

; --- State 4: Accumulating ACC digits until CR/LF ---
LD_FB_S4:
    CMP AL, 0DH
    JE LD_FB_EOL
    CMP AL, 0AH
    JE LD_FB_EOL
    CMP AL, ' '
    JE LD_FB_DONE
    CMP AL, 09H
    JE LD_FB_DONE

    CMP AL, '0'
    JB LD_FB_SET_SKIP
    CMP AL, '9'
    JA LD_FB_SET_SKIP

    ; LD_CUR_ACC = min(100, LD_CUR_ACC * 10 + digit)
    SUB AL, '0'
    XOR AH, AH
    MOV CX, AX
    MOV AX, LD_CUR_ACC
    MOV BX, 10
    MUL BX
    TEST DX, DX
    JNZ LD_FB_ACC_CAP
    ADD AX, CX
    JC LD_FB_ACC_CAP
    CMP AX, 100
    JBE LD_FB_ACC_SET
LD_FB_ACC_CAP:
    MOV AX, 100
LD_FB_ACC_SET:
    MOV LD_CUR_ACC, AX
    MOV BYTE PTR LD_HAVE_ACC, 1
    JMP LD_FB_DONE

LD_FB_EOL:
    CMP BYTE PTR LD_HAVE_WPM, 1
    JNE LD_FB_RESET
    CMP BYTE PTR LD_HAVE_ACC, 1
    JNE LD_FB_RESET
    CALL LD_COMMIT_REC
    JMP LD_FB_RESET

LD_FB_SET_SKIP:
    MOV BYTE PTR LD_STATE, 1
    MOV BYTE PTR LD_HAVE_WPM, 0
    MOV BYTE PTR LD_HAVE_ACC, 0
    MOV BYTE PTR LD_CUR_NLEN, 0
    JMP LD_FB_DONE

LD_FB_RESET:
    MOV BYTE PTR LD_STATE, 0
    MOV BYTE PTR LD_HAVE_WPM, 0
    MOV BYTE PTR LD_HAVE_ACC, 0
    MOV BYTE PTR LD_CUR_NLEN, 0

LD_FB_DONE:
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
LD_FEED_BYTE ENDP

; ----------------------------------------------------------------------------
; LD_COMMIT_REC - Trim name, compute combined score, and store up to 20 users
;                 (one slot per user, holding that user's best record)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_COMMIT_REC PROC
    PUSH ES
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    ; Trim trailing spaces/tabs from LD_CUR_NAME
    XOR CH, CH
    MOV CL, LD_CUR_NLEN
LD_CR_TRIM:
    TEST CL, CL
    JZ LD_CR_EXIT               ; Empty username after trimming -> reject
    MOV BX, CX
    DEC BX
    CMP BYTE PTR LD_CUR_NAME[BX], ' '
    JE LD_CR_TRIM_DEC
    CMP BYTE PTR LD_CUR_NAME[BX], 09H
    JNE LD_CR_TRIM_DONE
LD_CR_TRIM_DEC:
    DEC CL
    JMP LD_CR_TRIM
LD_CR_TRIM_DONE:
    MOV LD_CUR_NLEN, CL

    ; Compute combined score = round(WPM * ACC / 100) via 32-bit DX:AX
    MOV AX, LD_CUR_WPM
    MOV BX, LD_CUR_ACC
    CALL LD_CALC_SCORE          ; OUT: AX = score (0..999)
    MOV DX, AX                  ; Save score in DX

    ; User already has a slot -> keep only their better record
    LEA SI, LD_CUR_NAME
    CALL LD_FIND_NAME           ; IN: CX = name length; OUT: BX = slot if CF = 0
    JC LD_CR_NEW_USER
    CALL LD_CMP_SLOT
    JA LD_CR_USE_SLOT
    JMP LD_CR_EXIT

LD_CR_NEW_USER:
    CMP WORD PTR LD_TOTAL_CNT, 0FFFFH
    JAE LD_CR_CHK_SLOT
    INC WORD PTR LD_TOTAL_CNT

LD_CR_CHK_SLOT:
    ; Store if slot available (LD_CNT < 20)
    MOV SI, LD_CNT
    CMP SI, LD_MAX_USERS
    JB LD_CR_STORE

    ; Buffer full (20): replace current lowest-score slot if new score is higher
    ; (so a high scorer at line 25 of LEADER.TXT is never dropped!).
    CALL LD_FIND_MIN_SLOT       ; OUT: BX = slot index (0..19) of lowest record
    CALL LD_CMP_SLOT
    JBE LD_CR_EXIT

LD_CR_USE_SLOT:
    MOV SI, BX                  ; Overwrite lowest slot
    JMP LD_CR_WRITE

LD_CR_STORE:
    INC WORD PTR LD_CNT

LD_CR_WRITE:
    ; Save name length (1..16)
    MOV LD_NAME_LEN[SI], CL

    ; Copy username into LD_NAMES[SI * 16]
    PUSH DX                     ; Save score across MUL/REP MOVSB
    MOV AX, DS
    MOV ES, AX
    CLD
    MOV AX, SI
    MOV BX, 16
    MUL BX                      ; AX = SI * 16 (<= 304)
    LEA DI, LD_NAMES
    ADD DI, AX
    PUSH SI
    LEA SI, LD_CUR_NAME
    XOR CH, CH                  ; CX = LD_CUR_NLEN (1..16)
    REP MOVSB
    POP SI
    POP DX                      ; Restore score

    ; Save WPM, ACC, and Score into parallel word arrays
    MOV DI, SI
    SHL DI, 1
    MOV AX, LD_CUR_WPM
    MOV LD_WPM_ARR[DI], AX
    MOV AX, LD_CUR_ACC
    MOV LD_ACC_ARR[DI], AX
    MOV LD_SCORE_ARR[DI], DX

LD_CR_EXIT:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    POP ES
    RET
LD_COMMIT_REC ENDP

; ----------------------------------------------------------------------------
; LD_FIND_MIN_SLOT - Return index (0..19) of lowest-ranked stored record
; OUT: BX = slot index (0..LD_CNT-1)
; NOTE: Preserves AX, CX, DX, SI, DI.
; ----------------------------------------------------------------------------
LD_FIND_MIN_SLOT PROC
    PUSH AX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    XOR BX, BX                  ; Assume slot 0 is minimum
    MOV CX, 1                   ; Candidate slot index (1..19)
LD_FMS_LOOP:
    CMP CX, LD_MAX_USERS
    JAE LD_FMS_DONE

    MOV SI, BX
    SHL SI, 1                   ; Min word offset
    MOV DI, CX
    SHL DI, 1                   ; Candidate word offset

    ; Candidate < Min? (compare SCORE, then WPM, then ACC)
    MOV AX, LD_SCORE_ARR[DI]
    CMP AX, LD_SCORE_ARR[SI]
    JB LD_FMS_NEW_MIN
    JA LD_FMS_NEXT

    MOV AX, LD_WPM_ARR[DI]
    CMP AX, LD_WPM_ARR[SI]
    JB LD_FMS_NEW_MIN
    JA LD_FMS_NEXT

    MOV AX, LD_ACC_ARR[DI]
    CMP AX, LD_ACC_ARR[SI]
    JAE LD_FMS_NEXT

LD_FMS_NEW_MIN:
    MOV BX, CX

LD_FMS_NEXT:
    INC CX
    JMP LD_FMS_LOOP

LD_FMS_DONE:
    POP DI
    POP SI
    POP DX
    POP CX
    POP AX
    RET
LD_FIND_MIN_SLOT ENDP

; ----------------------------------------------------------------------------
; LD_CALC_SCORE - Compute rounded (WPM * ACC) / 100 using 32-bit DX:AX
; IN:  AX = WPM (0..999), BX = ACC (0..100)
; OUT: AX = combined score (0..999)
; NOTE: Preserves BX, CX, DX.
; ----------------------------------------------------------------------------
LD_CALC_SCORE PROC
    PUSH CX
    PUSH DX

    MUL BX                      ; DX:AX = WPM * ACC (max 99900 -> needs 32 bits!)
    ADD AX, 50                  ; Round to nearest integer
    ADC DX, 0

    MOV CX, 100
    CMP DX, CX                  ; Overflow guard before 16-bit DIV
    JAE LD_CS_CAP
    DIV CX                      ; AX = score (0..999)
    CMP AX, 999
    JBE LD_CS_DONE

LD_CS_CAP:
    MOV AX, 999

LD_CS_DONE:
    POP DX
    POP CX
    RET
LD_CALC_SCORE ENDP

; ----------------------------------------------------------------------------
; LD_SORT_RECORDS - Bubble Sort LD_ORDER[0..LD_CNT-1] descending by score
;                   (tie-break: higher WPM, then higher ACC)
; Also updates LD_TOP_SCORE and LD_SCORE_SCALE for mini chart bars.
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_SORT_RECORDS PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    ; Reset identity order for active slots 0..LD_CNT-1
    MOV CX, LD_CNT
    XOR SI, SI
LD_SR_INIT:
    CMP SI, CX
    JAE LD_SR_CHECK_N
    MOV AX, SI
    MOV LD_ORDER[SI], AL
    INC SI
    JMP LD_SR_INIT

LD_SR_CHECK_N:
    ; Need at least 2 records to sort
    CMP CX, 2
    JB LD_SR_SET_TOP

    DEC CX                      ; Outer pass counter (N-1 passes)
LD_SR_OUTER:
    PUSH CX
    XOR BX, BX                  ; Inner index j = 0 .. CX-1
LD_SR_INNER:
    CMP BX, CX
    JAE LD_SR_END_INNER

    ; Load slot indices A = LD_ORDER[j], B = LD_ORDER[j+1]
    XOR AH, AH
    MOV AL, LD_ORDER[BX]
    MOV SI, AX
    SHL SI, 1                   ; Word offset for A

    MOV AL, LD_ORDER[BX+1]
    MOV DI, AX
    SHL DI, 1                   ; Word offset for B

    ; Swap if B should rank BEFORE A (descending order)
    MOV DX, LD_SCORE_ARR[DI]
    CMP DX, LD_SCORE_ARR[SI]
    JA LD_SR_SWAP
    JB LD_SR_NO_SWAP

    MOV DX, LD_WPM_ARR[DI]
    CMP DX, LD_WPM_ARR[SI]
    JA LD_SR_SWAP
    JB LD_SR_NO_SWAP

    MOV DX, LD_ACC_ARR[DI]
    CMP DX, LD_ACC_ARR[SI]
    JBE LD_SR_NO_SWAP

LD_SR_SWAP:
    MOV AL, LD_ORDER[BX]
    MOV AH, LD_ORDER[BX+1]
    MOV LD_ORDER[BX], AH
    MOV LD_ORDER[BX+1], AL

LD_SR_NO_SWAP:
    INC BX
    JMP LD_SR_INNER

LD_SR_END_INNER:
    POP CX
    LOOP LD_SR_OUTER

LD_SR_SET_TOP:
    ; Top score is LD_ORDER[0]
    CMP WORD PTR LD_CNT, 0
    JE LD_SR_DONE
    XOR AH, AH
    MOV AL, LD_ORDER[0]
    MOV SI, AX
    SHL SI, 1
    MOV AX, LD_SCORE_ARR[SI]
    MOV LD_TOP_SCORE, AX
    TEST AX, AX
    JNZ LD_SR_SCALE_OK
    MOV AX, 1
LD_SR_SCALE_OK:
    MOV LD_SCORE_SCALE, AX

LD_SR_DONE:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
LD_SORT_RECORDS ENDP

; ----------------------------------------------------------------------------
; LD_DRAW_SCREEN - Render full 80x25 Leaderboard screen
; IN:  AX = load status (0 = OK, 1 = missing/empty, 2 = I/O error)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_DRAW_SCREEN PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV BX, AX                  ; Save load status

    ; Clean 80x25 16-color text mode
    MOV AX, 0003H
    INT 10H

    ; Header bar (row 0)
    MOV DH, 0
    MOV AH, LD_ATTR_HEADER
    CALL LD_CLEAR_ROW
    MOV DH, 0
    MOV DL, 2
    MOV AH, LD_ATTR_HEADER
    LEA SI, LD_MSG_HDR
    CALL LD_DRAW_STR_AT

    ; Top border (row 2)
    MOV DH, 2
    MOV DL, 2
    MOV AH, LD_ATTR_BORDER
    LEA SI, LD_MSG_RULE
    CALL LD_DRAW_STR_AT

    ; Empty / I/O error handling
    CMP BX, 2
    JE LD_DS_IO_ERR
    CMP BX, 1
    JE LD_DS_EMPTY
    CMP WORD PTR LD_CNT, 0
    JE LD_DS_EMPTY
    JMP LD_DS_TABLE

LD_DS_IO_ERR:
    MOV DH, 6
    MOV DL, 4
    MOV AH, LD_ATTR_BAD
    LEA SI, LD_MSG_IO_ERR
    CALL LD_DRAW_STR_AT
    JMP LD_DS_FOOTER

LD_DS_EMPTY:
    MOV DH, 6
    MOV DL, 4
    MOV AH, LD_ATTR_GOLD
    LEA SI, LD_MSG_NO_DATA
    CALL LD_DRAW_STR_AT
    MOV DH, 8
    MOV DL, 4
    MOV AH, LD_ATTR_LABEL
    LEA SI, LD_MSG_NO_HINT
    CALL LD_DRAW_STR_AT
    JMP LD_DS_FOOTER

LD_DS_TABLE:
    ; Row 4: Scoring formula + total player count
    MOV DH, 4
    MOV DL, 4
    MOV AH, LD_ATTR_LABEL
    LEA SI, LD_MSG_FORMULA
    CALL LD_DRAW_STR_AT_ADV
    MOV AX, LD_CNT
    MOV BL, LD_ATTR_VALUE
    CALL LD_PRINT_UINT
    CMP WORD PTR LD_TOTAL_CNT, LD_MAX_USERS
    JBE LD_DS_COL_HDR
    MOV AH, LD_ATTR_DIM
    LEA SI, LD_MSG_TOP_NOTE
    CALL LD_DRAW_STR_AT_ADV

LD_DS_COL_HDR:
    ; Row 6: Column headers
    MOV DH, 6
    MOV DL, 4
    MOV AH, LD_ATTR_CYAN
    LEA SI, LD_MSG_COL_HDR
    CALL LD_DRAW_STR_AT

    ; Row 7: Thin divider
    MOV DH, 7
    MOV DL, 2
    MOV AH, LD_ATTR_DIM
    LEA SI, LD_MSG_THIN
    CALL LD_DRAW_STR_AT

    ; Remember the current user's slot so their row can be marked with '>'
    LEA SI, CUR_USER
    MOV CX, CUR_USER_LEN
    CALL LD_FIND_NAME           ; OUT: BX = slot, or 0FFFFh if not ranked
    MOV LD_ME_SLOT, BX
    JC LD_DS_ROWS
    MOV DH, 18
    MOV DL, 4
    MOV AH, LD_ATTR_GOOD
    LEA SI, LD_MSG_ME
    CALL LD_DRAW_STR_AT

LD_DS_ROWS:
    ; Display up to LD_MAX_SHOW (10) ranked users on rows 8..17
    MOV CX, LD_CNT
    CMP CX, LD_MAX_SHOW
    JBE LD_DS_CNT_OK
    MOV CX, LD_MAX_SHOW
LD_DS_CNT_OK:
    XOR SI, SI                  ; Rank index (0..CX-1)
    MOV DH, 8                   ; Starting screen row
LD_DS_ROW_LOOP:
    CMP SI, CX
    JAE LD_DS_FOOTER
    CALL LD_DRAW_ROW
    INC SI
    INC DH
    JMP LD_DS_ROW_LOOP

LD_DS_FOOTER:
    ; Bottom border (row 19)
    MOV DH, 19
    MOV DL, 2
    MOV AH, LD_ATTR_BORDER
    LEA SI, LD_MSG_RULE
    CALL LD_DRAW_STR_AT

    ; Prompt (row 20)
    MOV DH, 20
    MOV DL, 4
    MOV AH, LD_ATTR_CYAN
    LEA SI, LD_MSG_PRESS
    CALL LD_DRAW_STR_AT

    MOV DH, 20
    MOV DL, 39
    CALL LD_SET_CURSOR

    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
LD_DRAW_SCREEN ENDP

; ----------------------------------------------------------------------------
; LD_DRAW_ROW - Render one ranked user row at screen row DH
; IN:  SI = 0-based rank index (0..9), DH = screen row (8..17)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_DRAW_ROW PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    ; Pick row highlight color in CH: #1 Gold, #2 Bright White, #3 Cyan, #4+ Gray
    MOV CH, LD_ATTR_LABEL
    CMP SI, 0
    JNE LD_DR_CHK2
    MOV CH, LD_ATTR_GOLD
    JMP LD_DR_CLR_SET
LD_DR_CHK2:
    CMP SI, 1
    JNE LD_DR_CHK3
    MOV CH, LD_ATTR_VALUE
    JMP LD_DR_CLR_SET
LD_DR_CHK3:
    CMP SI, 2
    JNE LD_DR_CLR_SET
    MOV CH, LD_ATTR_CYAN
LD_DR_CLR_SET:

    ; Rank number (1..10) right-aligned at cols 4..6
    MOV DL, 4
    MOV AX, SI
    INC AX
    MOV BL, CH
    CALL LD_PRINT_UINT_RJ

    ; Look up sorted slot index in BX (0..19) and word offset in DI (BX * 2)
    XOR BH, BH
    MOV BL, LD_ORDER[SI]
    MOV DI, BX
    SHL DI, 1

    ; Mark the logged-in user's row with '>' at col 8
    CMP BX, LD_ME_SLOT
    JNE LD_DR_NAME
    MOV DL, 8
    MOV AL, '>'
    MOV AH, LD_ATTR_GOOD
    CALL LD_PUT_CELL
LD_DR_NAME:

    ; Username at col 10 (up to 16 chars, highlighted with CH)
    MOV DL, 10
    MOV AL, CH
    CALL LD_DRAW_USERNAME

    ; WPM at col 28..34 ("NNN WPM")
    MOV DL, 28
    MOV AX, LD_WPM_ARR[DI]
    MOV BL, CH
    CALL LD_PRINT_UINT_RJ
    MOV AH, LD_ATTR_LABEL
    LEA SI, LD_MSG_WPM_U
    CALL LD_DRAW_STR_AT_ADV

    ; Accuracy at col 40..43 ("NNN%", color-coded)
    MOV DL, 40
    MOV AX, LD_ACC_ARR[DI]
    MOV BL, LD_ATTR_GOOD
    CMP AX, 90
    JAE LD_DR_ACC_CLR
    MOV BL, LD_ATTR_GOLD
    CMP AX, 70
    JAE LD_DR_ACC_CLR
    MOV BL, LD_ATTR_BAD
LD_DR_ACC_CLR:
    CALL LD_PRINT_UINT_RJ
    MOV AH, LD_ATTR_LABEL
    LEA SI, LD_MSG_PCT
    CALL LD_DRAW_STR_AT_ADV

    ; Combined Score at col 48..54 ("NNN pts")
    MOV DL, 48
    MOV AX, LD_SCORE_ARR[DI]
    MOV BL, CH
    CMP CH, LD_ATTR_LABEL
    JNE LD_DR_SCR_CLR
    MOV BL, LD_ATTR_GOOD
LD_DR_SCR_CLR:
    CALL LD_PRINT_UINT_RJ
    MOV AH, LD_ATTR_LABEL
    LEA SI, LD_MSG_PTS_U
    CALL LD_DRAW_STR_AT_ADV

    ; Mini 12-char score bar at col 58..71 ("[############]")
    MOV DL, 58
    MOV AX, LD_SCORE_ARR[DI]
    MOV BL, CH
    CALL LD_DRAW_MINI_BAR

    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
LD_DRAW_ROW ENDP

; ----------------------------------------------------------------------------
; LD_DRAW_USERNAME - Draw stored username for slot BX at (DH, DL) with attr AL
; IN:  BX = slot index (0..19), DH = row, DL = col, AL = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_DRAW_USERNAME PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV CH, AL                  ; Save attribute in CH
    XOR AX, AX
    MOV AL, LD_NAME_LEN[BX]     ; Exact length (1..16)
    TEST AX, AX
    JZ LD_DU_DONE
    MOV CL, AL                  ; Save length in CL

    PUSH DX                     ; Save (DH, DL) across MUL
    MOV AX, BX
    MOV SI, 16
    MUL SI                      ; AX = slot * 16 (clobbers DX!)
    POP DX                      ; Restore (DH, DL)

    LEA SI, LD_NAMES
    ADD SI, AX                  ; DS:SI -> username bytes
    MOV BL, CH                  ; Attribute for LD_PUT_STR_N
    XOR CH, CH                  ; CX = exact length (1..16)
    CALL LD_PUT_STR_N

LD_DU_DONE:
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
LD_DRAW_USERNAME ENDP

; ----------------------------------------------------------------------------
; LD_DRAW_MINI_BAR - Draw 12-cell scaled bar [######------] at (DH, DL)
; IN:  AX = score, BL = fill attribute, DH = row, DL = col
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_DRAW_MINI_BAR PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    MOV SI, AX                  ; Save score in SI
    MOV DI, DX                  ; Save (DH, DL) across MUL/DIV
    PUSH BX                     ; Save fill attribute in BL

    ; filled = round(score * 12 / LD_SCORE_SCALE)
    MOV BX, LD_SCORE_SCALE
    TEST BX, BX
    JNZ LD_DMB_SC_OK
    MOV BX, 1
LD_DMB_SC_OK:
    MOV CX, LD_BAR_WIDTH
    MUL CX                      ; DX:AX = score * 12 (clobbers DX!)
    MOV CX, BX
    SHR CX, 1
    ADD AX, CX
    ADC DX, 0
    CMP DX, BX
    JAE LD_DMB_FULL
    DIV BX                      ; AX = filled (0..12)
    CMP AX, LD_BAR_WIDTH
    JBE LD_DMB_OK
LD_DMB_FULL:
    MOV AX, LD_BAR_WIDTH
LD_DMB_OK:
    ; Any non-zero score shows at least 1 '#'
    TEST SI, SI
    JZ LD_DMB_ZERO_OK
    TEST AX, AX
    JNZ LD_DMB_ZERO_OK
    MOV AX, 1
LD_DMB_ZERO_OK:
    MOV BH, AL                  ; BH = filled count (0..12)
    POP AX                      ; Recover fill attribute into AL
    MOV BL, AL                  ; BL = fill attribute
    MOV DX, DI                  ; Restore (DH, DL)

    MOV AL, '['
    MOV AH, LD_ATTR_DIM
    CALL LD_PUT_CELL
    INC DL

    XOR CH, CH                  ; Slot counter (0..11)
    MOV CL, LD_BAR_WIDTH
LD_DMB_LOOP:
    CMP CH, BH
    JB LD_DMB_FILL
    MOV AL, '-'
    MOV AH, LD_ATTR_DIM
    CALL LD_PUT_CELL
    JMP LD_DMB_NEXT
LD_DMB_FILL:
    MOV AL, '#'
    MOV AH, BL
    CALL LD_PUT_CELL
LD_DMB_NEXT:
    INC DL
    INC CH
    DEC CL
    JNZ LD_DMB_LOOP

    MOV AL, ']'
    MOV AH, LD_ATTR_DIM
    CALL LD_PUT_CELL

    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
LD_DRAW_MINI_BAR ENDP

; ----------------------------------------------------------------------------
; LD_SANITIZE_CH - Replace non-printable ASCII bytes with space
; IN:  AL = character
; OUT: AL = printable ASCII (20h..7Eh)
; ----------------------------------------------------------------------------
LD_SANITIZE_CH PROC
    CMP AL, 20H
    JB LD_SC_FIX
    CMP AL, 7EH
    JA LD_SC_FIX
    RET
LD_SC_FIX:
    MOV AL, ' '
    RET
LD_SANITIZE_CH ENDP

; ----------------------------------------------------------------------------
; LD_PRINT_UINT - Print unsigned 16-bit integer AX at (DH, DL), advances DL
; IN:  AX = value, DH = row, DL = col, BL = attribute
; OUT: DL = updated col
; NOTE: Preserves AX, BX, CX, DH, SI, DI.
; ----------------------------------------------------------------------------
LD_PRINT_UINT PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV SI, DX
    MOV CL, BL
    MOV BX, 10
    XOR CH, CH

    TEST AX, AX
    JNZ LD_PU_DIV
    MOV AL, '0'
    MOV AH, CL
    CALL LD_PUT_CELL
    INC DL
    JMP LD_PU_DONE

LD_PU_DIV:
    XOR DX, DX
    DIV BX
    PUSH DX
    INC CH
    TEST AX, AX
    JNZ LD_PU_DIV

    MOV DX, SI
LD_PU_OUT:
    POP AX
    ADD AL, '0'
    MOV AH, CL
    CALL LD_PUT_CELL
    INC DL
    DEC CH
    JNZ LD_PU_OUT

LD_PU_DONE:
    MOV BL, DL
    POP SI
    POP DX
    MOV DL, BL
    POP CX
    POP BX
    POP AX
    RET
LD_PRINT_UINT ENDP

; ----------------------------------------------------------------------------
; LD_PRINT_UINT_RJ - Print 0..999 right-aligned in 3 columns at (DH, DL)
; IN:  AX = value (clamped to 999), DH = row, DL = col, BL = attribute
; OUT: DL = updated col (+3)
; NOTE: Preserves AX, BX, CX, DH, SI, DI.
; ----------------------------------------------------------------------------
LD_PRINT_UINT_RJ PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH SI

    CMP AX, 999
    JBE LD_PRJ_OK
    MOV AX, 999
LD_PRJ_OK:
    MOV CL, 0
    CMP AX, 100
    JAE LD_PRJ_PAD
    MOV CL, 1
    CMP AX, 10
    JAE LD_PRJ_PAD
    MOV CL, 2

LD_PRJ_PAD:
    TEST CL, CL
    JZ LD_PRJ_NUM
    PUSH AX
    MOV AL, ' '
    MOV AH, BL
    CALL LD_PUT_CELL
    POP AX
    INC DL
    DEC CL
    JMP LD_PRJ_PAD

LD_PRJ_NUM:
    CALL LD_PRINT_UINT

    POP SI
    POP CX
    POP BX
    POP AX
    RET
LD_PRINT_UINT_RJ ENDP

; ----------------------------------------------------------------------------
; LD_SET_CURSOR - Move BIOS hardware cursor on page 0
; IN:  DH = row (0..24), DL = col (0..79)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_SET_CURSOR PROC
    PUSH AX
    PUSH BX
    MOV AH, 02H
    XOR BH, BH
    INT 10H
    POP BX
    POP AX
    RET
LD_SET_CURSOR ENDP

; ----------------------------------------------------------------------------
; LD_PUT_CELL - Write single char + attribute via BIOS INT 10h/02h+09h
; IN:  DH = row (0..24), DL = col (0..79), AL = char, AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_PUT_CELL PROC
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
LD_PUT_CELL ENDP

; ----------------------------------------------------------------------------
; LD_CLEAR_ROW - Clear an entire 80-col row via single INT 10h/09h (CX=80)
; IN:  DH = row (0..24), AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_CLEAR_ROW PROC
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
LD_CLEAR_ROW ENDP

; ----------------------------------------------------------------------------
; LD_PUT_STR_N - Write CX chars from DS:SI at (DH, DL) with attr BL (INT 10h/13h)
; IN:  DS:SI -> string, CX = char count, DH = row, DL = col, BL = attr
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_PUT_STR_N PROC
    PUSH ES
    PUSH BP
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    TEST CX, CX
    JZ LD_PSN_DONE

    MOV AX, DS
    MOV ES, AX
    MOV BP, SI
    XOR BH, BH
    MOV AX, 1300H               ; AL=00h: don't move cursor, attr in BL
    INT 10H

LD_PSN_DONE:
    POP DX
    POP CX
    POP BX
    POP AX
    POP BP
    POP ES
    RET
LD_PUT_STR_N ENDP

; ----------------------------------------------------------------------------
; LD_DRAW_STR_AT - Draw '$'-terminated string at (DH, DL) with attribute AH
; IN:  DS:SI -> string, DH = row, DL = col, AH = attribute
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LD_DRAW_STR_AT PROC
    PUSH AX
    PUSH DX
    PUSH SI
    CALL LD_DRAW_STR_AT_ADV
    POP SI
    POP DX
    POP AX
    RET
LD_DRAW_STR_AT ENDP

; ----------------------------------------------------------------------------
; LD_DRAW_STR_AT_ADV - Draw '$'-string via INT 10h/13h, advances DL
; IN:  DS:SI -> string, DH = row, DL = col, AH = attribute
; OUT: DL = next column after string
; NOTE: Preserves AX, BX, CX, DH, SI, DI.
; ----------------------------------------------------------------------------
LD_DRAW_STR_AT_ADV PROC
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
    JNE LD_DSA_FULL
    MOV AX, 79
    SUB AX, CX
    MOV CX, AX
    JMP LD_DSA_DRAW
LD_DSA_FULL:
    MOV CX, 80

LD_DSA_DRAW:
    TEST CX, CX
    JZ LD_DSA_DONE
    MOV BP, SI
    XOR BH, BH
    MOV AX, 1300H               ; AL=00h: don't move cursor, attr in BL
    INT 10H
    ADD DL, CL

LD_DSA_DONE:
    POP DI
    POP CX
    POP BX
    POP AX
    POP BP
    POP ES
    RET
LD_DRAW_STR_AT_ADV ENDP
