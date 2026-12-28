; ============================================================================
; Shared Feature: User Accounts (Sign Up, Log In, Log Out)
; ============================================================================
; Public Entry Points (called from src/main.asm):
;   AUTH_MENU        - Log in / sign up screen; returns once a user is logged
;                      in, or with CUR_USER_LEN = 0 if the user chose Exit
;   LOGOUT_USER      - Clear the current user and session state
;   PRINT_CUR_USER   - Print "Logged in as: NAME" above the main menu
;
; Shared helpers (used by history.inc and leader.inc):
;   AU_NAMES_EQUAL   - Case-insensitive username comparison
;   AU_APPEND_LINE   - Append one text line to a file (creates it if missing)
;
; Shared state (src/shared_data.inc):
;   CUR_USER / CUR_USER_LEN - Logged-in username (length 0 = nobody)
;
; File format (data/USERS.TXT, placed in emu8086\vdrive\C\):
;   # Format: USERNAME,PASSWORDHASH
;   Alice,1A2B3C4D
;
; Rules: usernames are 3-16 letters/digits/underscores starting with a letter
;        (not case-sensitive); passwords are 4-16 characters (case-sensitive).
; NOTE:  Passwords are stored as a 32-bit FNV-1a hash salted with the username,
;        never as plain text. This suits a course project, but it is NOT strong
;        cryptography, so do not reuse a real password here.
; ============================================================================

; ----------------------------------------------------------------------------
; AUTH_MENU - Loop until a user logs in / signs up, or chooses Exit
; OUT: CUR_USER, CUR_USER_LEN (0 if the user chose Exit)
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AUTH_MENU PROC
    PUSH AX
    PUSH DX

AU_MENU_LOOP:
    LEA DX, AU_MSG_MENU
    MOV AH, 09H
    INT 21H

    MOV AH, 01H
    INT 21H

    CMP AL, '1'
    JE AU_MENU_LOGIN
    CMP AL, '2'
    JE AU_MENU_SIGNUP
    CMP AL, '3'
    JE AU_MENU_EXIT

    LEA DX, MSG_INVALID
    MOV AH, 09H
    INT 21H
    JMP AU_MENU_LOOP

AU_MENU_LOGIN:
    CALL AU_LOGIN
    JMP AU_MENU_CHECK

AU_MENU_SIGNUP:
    CALL AU_SIGNUP

AU_MENU_CHECK:
    CMP WORD PTR CUR_USER_LEN, 0
    JE AU_MENU_LOOP             ; Failed or cancelled -> show menu again

AU_MENU_EXIT:
    POP DX
    POP AX
    RET
AUTH_MENU ENDP

; ----------------------------------------------------------------------------
; LOGOUT_USER - Forget the current user and any leftover session data
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
LOGOUT_USER PROC
    PUSH AX
    PUSH DX

    MOV WORD PTR CUR_USER_LEN, 0
    MOV WORD PTR TARGET_LEN, 0
    MOV WORD PTR TYPED_LEN, 0
    MOV WORD PTR LAST_WPM, 0
    MOV WORD PTR LAST_ACC, 0

    ; Clear the screen so the next user does not see the previous one's data
    MOV AX, 0003H
    INT 10H

    LEA DX, AU_MSG_LOGOUT
    MOV AH, 09H
    INT 21H

    POP DX
    POP AX
    RET
LOGOUT_USER ENDP

; ----------------------------------------------------------------------------
; PRINT_CUR_USER - Print "Logged in as: NAME" at the cursor
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
PRINT_CUR_USER PROC
    PUSH AX
    PUSH CX
    PUSH DX
    PUSH SI

    LEA DX, AU_MSG_AS
    MOV AH, 09H
    INT 21H

    MOV CX, CUR_USER_LEN
    JCXZ AU_PCU_DONE
    LEA SI, CUR_USER
AU_PCU_LOOP:
    MOV DL, [SI]
    MOV AH, 02H
    INT 21H
    INC SI
    LOOP AU_PCU_LOOP

AU_PCU_DONE:
    LEA DX, AU_CRLF_STR
    MOV AH, 09H
    INT 21H

    POP SI
    POP DX
    POP CX
    POP AX
    RET
PRINT_CUR_USER ENDP

; ----------------------------------------------------------------------------
; AU_LOGIN - Ask for username and password, then check them in USERS.TXT
; OUT: CUR_USER / CUR_USER_LEN set on success
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AU_LOGIN PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    LEA DX, AU_MSG_LOGIN_HDR
    MOV AH, 09H
    INT 21H

    CALL AU_ASK_NAME
    JC AU_LI_CANCEL

    LEA DX, AU_MSG_PASS
    LEA DI, AU_PASS_BUF
    CALL AU_ASK_PASS            ; OUT: AX = length, CF = 1 if Esc
    JC AU_LI_CANCEL
    MOV AU_PASS_LEN, AX

    CALL AU_FIND_USER           ; OUT: AX = 0 found, 1 not found, 2 I/O error
    CMP AX, 2
    JE AU_LI_IO_ERR
    CMP AX, 0
    JNE AU_LI_BAD

    ; Hash the typed password and compare it with the stored hash
    CALL AU_HASH_PASS           ; OUT: AU_HASH_STR (8 hex digits)
    XOR SI, SI
    MOV CX, 8
AU_LI_CMP:
    MOV AL, AU_HASH_STR[SI]
    CMP AL, AU_FOUND_HASH[SI]
    JNE AU_LI_BAD
    INC SI
    LOOP AU_LI_CMP

    CALL AU_SET_CURRENT
    LEA DX, AU_MSG_LOGIN_OK
    JMP AU_LI_PRINT

AU_LI_CANCEL:
    LEA DX, AU_MSG_CANCEL
    JMP AU_LI_PRINT

AU_LI_IO_ERR:
    LEA DX, AU_MSG_IO_ERR
    JMP AU_LI_PRINT

AU_LI_BAD:
    ; Same message for unknown user and wrong password
    LEA DX, AU_MSG_BAD_LOGIN

AU_LI_PRINT:
    MOV AH, 09H
    INT 21H
    CALL AU_WIPE_PASS

    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
AU_LOGIN ENDP

; ----------------------------------------------------------------------------
; AU_SIGNUP - Create a new account in USERS.TXT and log the user in
; OUT: CUR_USER / CUR_USER_LEN set on success
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AU_SIGNUP PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    LEA DX, AU_MSG_SIGNUP_HDR
    MOV AH, 09H
    INT 21H

    CALL AU_ASK_NAME
    JNC AU_SU_CHK_NAME
    JMP AU_SU_CANCEL

AU_SU_CHK_NAME:
    ; At least 3 characters, starting with a letter
    LEA DX, AU_MSG_BAD_NAME
    CMP WORD PTR AU_NAME_LEN, AU_NAME_MIN
    JAE AU_SU_CHK_FIRST
    JMP AU_SU_PRINT
AU_SU_CHK_FIRST:
    MOV AL, AU_NAME_BUF[0]
    CALL AU_UPPER
    CMP AL, 'A'
    JB AU_SU_NAME_BAD
    CMP AL, 'Z'
    JBE AU_SU_CHK_TAKEN
AU_SU_NAME_BAD:
    JMP AU_SU_PRINT

AU_SU_CHK_TAKEN:
    CALL AU_FIND_USER           ; OUT: AX = 0 found, 1 not found, 2 I/O error
    LEA DX, AU_MSG_TAKEN
    CMP AX, 0
    JNE AU_SU_CHK_IO
    JMP AU_SU_PRINT
AU_SU_CHK_IO:
    CMP AX, 2
    JNE AU_SU_ASK_PASS
    JMP AU_SU_IO_ERR

AU_SU_ASK_PASS:
    LEA DX, AU_MSG_NEW_PASS
    LEA DI, AU_PASS_BUF
    CALL AU_ASK_PASS
    JNC AU_SU_CHK_PASS
    JMP AU_SU_CANCEL
AU_SU_CHK_PASS:
    MOV AU_PASS_LEN, AX
    LEA DX, AU_MSG_SHORT_PASS
    CMP AX, AU_PASS_MIN
    JAE AU_SU_CONFIRM
    JMP AU_SU_PRINT

AU_SU_CONFIRM:
    LEA DX, AU_MSG_CONFIRM
    LEA DI, AU_CONF_BUF
    CALL AU_ASK_PASS
    JNC AU_SU_COMPARE
    JMP AU_SU_CANCEL

AU_SU_COMPARE:
    ; Both passwords must match exactly (length, then every character)
    LEA DX, AU_MSG_MISMATCH
    CMP AX, AU_PASS_LEN
    JNE AU_SU_PRINT
    MOV CX, AX                  ; >= AU_PASS_MIN, so never 0
    XOR SI, SI
AU_SU_CMP:
    MOV AL, AU_PASS_BUF[SI]
    CMP AL, AU_CONF_BUF[SI]
    JNE AU_SU_PRINT
    INC SI
    LOOP AU_SU_CMP

    ; Build "USERNAME,HASH\r\n" in AU_LINE_BUF
    CALL AU_HASH_PASS
    XOR SI, SI
    MOV CX, AU_NAME_LEN
AU_SU_COPY_NAME:
    MOV AL, AU_NAME_BUF[SI]
    MOV AU_LINE_BUF[SI], AL
    INC SI
    LOOP AU_SU_COPY_NAME
    MOV BYTE PTR AU_LINE_BUF[SI], ','
    INC SI

    XOR DI, DI
    MOV CX, 8
AU_SU_COPY_HASH:
    MOV AL, AU_HASH_STR[DI]
    MOV AU_LINE_BUF[SI], AL
    INC SI
    INC DI
    LOOP AU_SU_COPY_HASH
    MOV BYTE PTR AU_LINE_BUF[SI], 0DH
    INC SI
    MOV BYTE PTR AU_LINE_BUF[SI], 0AH
    INC SI

    MOV CX, SI                  ; CX = line length
    LEA SI, AU_LINE_BUF
    LEA DX, FILE_USERS
    CALL AU_APPEND_LINE
    JC AU_SU_IO_ERR

    CALL AU_SET_CURRENT
    LEA DX, AU_MSG_SIGNUP_OK
    JMP AU_SU_PRINT

AU_SU_CANCEL:
    LEA DX, AU_MSG_CANCEL
    JMP AU_SU_PRINT

AU_SU_IO_ERR:
    LEA DX, AU_MSG_IO_ERR

AU_SU_PRINT:
    MOV AH, 09H
    INT 21H
    CALL AU_WIPE_PASS

    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
AU_SIGNUP ENDP

; ----------------------------------------------------------------------------
; AU_ASK_NAME - Prompt for a username
; OUT: AU_NAME_BUF, AU_NAME_LEN; CF = 1 if cancelled with Esc
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AU_ASK_NAME PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH DI

    LEA DX, AU_MSG_NAME
    MOV AH, 09H
    INT 21H
    LEA DI, AU_NAME_BUF
    MOV CX, AU_NAME_MAX
    MOV BL, 0                   ; Username mode
    CALL AU_READ_FIELD
    MOV AU_NAME_LEN, AX         ; MOV and POP keep CF for the caller

    POP DI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
AU_ASK_NAME ENDP

; ----------------------------------------------------------------------------
; AU_ASK_PASS - Prompt for a password, shown as '*'
; IN:  DX -> '$'-terminated prompt, DI -> buffer (AU_PASS_MAX bytes)
; OUT: AX = length; CF = 1 if cancelled with Esc
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
AU_ASK_PASS PROC
    PUSH BX
    PUSH CX

    MOV AH, 09H
    INT 21H
    MOV CX, AU_PASS_MAX
    MOV BL, 1                   ; Password mode
    CALL AU_READ_FIELD

    POP CX
    POP BX
    RET
AU_ASK_PASS ENDP

; ----------------------------------------------------------------------------
; AU_READ_FIELD - Read a line from the keyboard with Backspace, Enter and Esc
; IN:  DI -> buffer, CX = max length
;      BL = 0 username (letters/digits/underscore, echoed)
;           1 password (any visible character, echoed as '*')
; OUT: AX = number of characters read; CF = 1 if cancelled with Esc
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
AU_READ_FIELD PROC
    PUSH DX
    PUSH SI

    XOR SI, SI                  ; SI = current length
AU_RF_LOOP:
    MOV AH, 00H
    INT 16H

    CMP AL, 1BH                 ; Esc
    JE AU_RF_ESC
    CMP AL, 0DH                 ; Enter
    JE AU_RF_ENTER
    CMP AL, 08H                 ; Backspace
    JE AU_RF_BKSP

    ; Accept visible characters only (no spaces, no special keys)
    CMP AL, 21H
    JB AU_RF_LOOP
    CMP AL, 7EH
    JA AU_RF_LOOP
    CMP SI, CX                  ; Field already full?
    JAE AU_RF_LOOP

    MOV DL, AL
    CMP BL, 0
    JNE AU_RF_MASK
    CALL AU_IS_NAME_CH
    JC AU_RF_LOOP               ; Not allowed in a username -> ignore
    JMP AU_RF_STORE
AU_RF_MASK:
    MOV DL, '*'
AU_RF_STORE:
    PUSH BX
    MOV BX, SI
    MOV [BX+DI], AL
    POP BX
    INC SI
    MOV AH, 02H                 ; Echo DL
    INT 21H
    JMP AU_RF_LOOP

AU_RF_BKSP:
    CMP SI, 0
    JE AU_RF_LOOP
    DEC SI
    MOV DL, 08H                 ; Move back, overwrite with space, move back
    MOV AH, 02H
    INT 21H
    MOV DL, ' '
    MOV AH, 02H
    INT 21H
    MOV DL, 08H
    MOV AH, 02H
    INT 21H
    JMP AU_RF_LOOP

AU_RF_ESC:
    XOR AX, AX
    STC
    JMP AU_RF_DONE

AU_RF_ENTER:
    MOV AX, SI
    CLC

AU_RF_DONE:
    POP SI                      ; POP does not change CF
    POP DX
    RET
AU_READ_FIELD ENDP

; ----------------------------------------------------------------------------
; AU_IS_NAME_CH - Check whether AL is allowed in a username
; IN:  AL = character
; OUT: CF = 0 if letter, digit or underscore; CF = 1 otherwise
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AU_IS_NAME_CH PROC
    PUSH AX
    CMP AL, '_'
    JE AU_IN_YES
    CMP AL, '0'
    JB AU_IN_NO
    CMP AL, '9'
    JBE AU_IN_YES
    CALL AU_UPPER
    CMP AL, 'A'
    JB AU_IN_NO
    CMP AL, 'Z'
    JA AU_IN_NO
AU_IN_YES:
    CLC
    JMP AU_IN_DONE
AU_IN_NO:
    STC
AU_IN_DONE:
    POP AX
    RET
AU_IS_NAME_CH ENDP

; ----------------------------------------------------------------------------
; AU_UPPER - Convert a lowercase letter to uppercase
; IN/OUT: AL = character
; ----------------------------------------------------------------------------
AU_UPPER PROC
    CMP AL, 'a'
    JB AU_UP_DONE
    CMP AL, 'z'
    JA AU_UP_DONE
    SUB AL, 20H
AU_UP_DONE:
    RET
AU_UPPER ENDP

; ----------------------------------------------------------------------------
; AU_NAMES_EQUAL - Compare two usernames, ignoring upper/lower case
; IN:  SI -> name A, CX = length A, DI -> name B, DX = length B
; OUT: ZF = 1 if equal, ZF = 0 if different
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AU_NAMES_EQUAL PROC
    PUSH AX
    PUSH CX
    PUSH SI
    PUSH DI

    CMP CX, DX
    JNE AU_NE_DONE              ; ZF = 0 -> different
    CMP CX, 0
    JE AU_NE_DONE               ; Both empty -> ZF = 1
AU_NE_LOOP:
    MOV AL, [DI]
    CALL AU_UPPER
    MOV AH, AL
    MOV AL, [SI]
    CALL AU_UPPER
    CMP AL, AH
    JNE AU_NE_DONE
    INC SI
    INC DI
    DEC CX                      ; Last DEC leaves ZF = 1 when all matched
    JNZ AU_NE_LOOP

AU_NE_DONE:
    POP DI                      ; POP does not change ZF
    POP SI
    POP CX
    POP AX
    RET
AU_NAMES_EQUAL ENDP

; ----------------------------------------------------------------------------
; AU_SET_CURRENT - Make AU_NAME_BUF the logged-in user
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AU_SET_CURRENT PROC
    PUSH AX
    PUSH CX
    PUSH SI

    MOV CX, AU_NAME_LEN
    MOV CUR_USER_LEN, CX
    JCXZ AU_SC_DONE
    XOR SI, SI
AU_SC_LOOP:
    MOV AL, AU_NAME_BUF[SI]
    MOV CUR_USER[SI], AL
    INC SI
    LOOP AU_SC_LOOP

AU_SC_DONE:
    POP SI
    POP CX
    POP AX
    RET
AU_SET_CURRENT ENDP

; ----------------------------------------------------------------------------
; AU_WIPE_PASS - Erase typed passwords from memory
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AU_WIPE_PASS PROC
    PUSH CX
    PUSH SI

    XOR SI, SI
    MOV CX, AU_PASS_MAX
AU_WP_LOOP:
    MOV BYTE PTR AU_PASS_BUF[SI], 0
    MOV BYTE PTR AU_CONF_BUF[SI], 0
    INC SI
    LOOP AU_WP_LOOP
    MOV WORD PTR AU_PASS_LEN, 0

    POP SI
    POP CX
    RET
AU_WIPE_PASS ENDP

; ----------------------------------------------------------------------------
; AU_HASH_PASS - Hash UPPER(username) + ':' + password with 32-bit FNV-1a
; IN:  AU_NAME_BUF/AU_NAME_LEN, AU_PASS_BUF/AU_PASS_LEN
; OUT: AU_HASH_STR = 8 uppercase hex digits
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AU_HASH_PASS PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV DX, 811CH               ; DX:BX = FNV offset basis 811C9DC5h
    MOV BX, 9DC5H

    MOV CX, AU_NAME_LEN
    JCXZ AU_HP_SEP
    XOR SI, SI
AU_HP_NAME:
    MOV AL, AU_NAME_BUF[SI]
    CALL AU_UPPER
    CALL AU_HASH_BYTE
    INC SI
    LOOP AU_HP_NAME

AU_HP_SEP:
    MOV AL, ':'
    CALL AU_HASH_BYTE

    MOV CX, AU_PASS_LEN
    JCXZ AU_HP_FORMAT
    XOR SI, SI
AU_HP_PASS:
    MOV AL, AU_PASS_BUF[SI]
    CALL AU_HASH_BYTE
    INC SI
    LOOP AU_HP_PASS

AU_HP_FORMAT:
    XOR SI, SI
    MOV AX, DX                  ; High word first
    CALL AU_HEX_WORD
    MOV AX, BX
    CALL AU_HEX_WORD

    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
AU_HASH_PASS ENDP

; ----------------------------------------------------------------------------
; AU_HASH_BYTE - One FNV-1a step: hash = (hash XOR AL) * 01000193h
; IN:  AL = byte, DX:BX = hash
; OUT: DX:BX = new hash
; NOTE: Preserves AX, CX, SI, DI.
; ----------------------------------------------------------------------------
AU_HASH_BYTE PROC
    PUSH AX
    PUSH CX
    PUSH DI

    XOR BL, AL

    ; new high word = high * 193h + (low byte << 8) + carry from low * 193h
    MOV AX, DX
    MOV CX, 0193H
    MUL CX
    MOV DI, AX
    MOV AH, BL
    MOV AL, 0
    ADD DI, AX

    MOV AX, BX
    MUL CX                      ; DX:AX = low * 193h
    ADD DX, DI
    MOV BX, AX

    POP DI
    POP CX
    POP AX
    RET
AU_HASH_BYTE ENDP

; ----------------------------------------------------------------------------
; AU_HEX_WORD - Write AX as 4 hex digits into AU_HASH_STR[SI]
; OUT: SI advanced by 4
; NOTE: Preserves AX, BX, CX, DX, DI.
; ----------------------------------------------------------------------------
AU_HEX_WORD PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    MOV BX, AX
    MOV DX, 4                   ; 4 digits
AU_HW_LOOP:
    MOV CL, 4
    ROL BX, CL                  ; Bring the next highest digit to the bottom
    MOV AL, BL
    AND AL, 0FH
    ADD AL, '0'
    CMP AL, '9'
    JBE AU_HW_STORE
    ADD AL, 7                   ; 'A'..'F'
AU_HW_STORE:
    MOV AU_HASH_STR[SI], AL
    INC SI
    DEC DX
    JNZ AU_HW_LOOP

    POP DX
    POP CX
    POP BX
    POP AX
    RET
AU_HEX_WORD ENDP

; ----------------------------------------------------------------------------
; AU_FIND_USER - Look up AU_NAME_BUF in USERS.TXT
; OUT: AX = 0 found, 1 not found (or no file yet), 2 I/O error
;      When found: AU_FOUND_HASH is filled in, and AU_NAME_BUF is replaced by
;      the name as it was spelled at sign up
; NOTE: Preserves all registers except AX.
; ----------------------------------------------------------------------------
AU_FIND_USER PROC
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI

    MOV BYTE PTR AU_FOUND, 0
    MOV WORD PTR AU_LINE_LEN, 0

    MOV AH, 3DH
    MOV AL, 0                   ; Read only
    LEA DX, FILE_USERS
    INT 21H
    JNC AU_FU_OPENED
    CMP AX, 02H                 ; File not found = no accounts yet
    JNE AU_FU_IO_ERR
    MOV AX, 1
    JMP AU_FU_DONE

AU_FU_OPENED:
    MOV AU_FILE_HDL, AX

AU_FU_READ:
    MOV AH, 3FH
    MOV BX, AU_FILE_HDL
    MOV CX, AU_BUF_SIZE
    LEA DX, AU_READ_BUF
    INT 21H
    JC AU_FU_READ_ERR
    CMP AX, 0
    JE AU_FU_EOF

    MOV CX, AX
    LEA SI, AU_READ_BUF
AU_FU_BYTE:
    MOV AL, [SI]
    CALL AU_FEED_BYTE
    INC SI
    LOOP AU_FU_BYTE
    JMP AU_FU_READ

AU_FU_READ_ERR:
    MOV AH, 3EH
    MOV BX, AU_FILE_HDL
    INT 21H
AU_FU_IO_ERR:
    MOV AX, 2
    JMP AU_FU_DONE

AU_FU_EOF:
    CALL AU_CHECK_LINE          ; Last line may have no line ending
    MOV AH, 3EH
    MOV BX, AU_FILE_HDL
    INT 21H

    MOV AX, 1
    CMP BYTE PTR AU_FOUND, 1
    JNE AU_FU_DONE
    MOV AX, 0

AU_FU_DONE:
    POP SI
    POP DX
    POP CX
    POP BX
    RET
AU_FIND_USER ENDP

; ----------------------------------------------------------------------------
; AU_FEED_BYTE - Collect USERS.TXT bytes into AU_LINE_BUF, one line at a time
; IN:  AL = next byte
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AU_FEED_BYTE PROC
    PUSH BX

    CMP AL, 0DH
    JE AU_FD_EOL
    CMP AL, 0AH
    JE AU_FD_EOL

    MOV BX, AU_LINE_LEN
    CMP BX, AU_LINE_MAX         ; Too long to be valid -> stop storing; the
    JAE AU_FD_DONE              ; length check in AU_CHECK_LINE rejects it
    MOV AU_LINE_BUF[BX], AL
    INC WORD PTR AU_LINE_LEN
    JMP AU_FD_DONE

AU_FD_EOL:
    CALL AU_CHECK_LINE
    MOV WORD PTR AU_LINE_LEN, 0

AU_FD_DONE:
    POP BX
    RET
AU_FEED_BYTE ENDP

; ----------------------------------------------------------------------------
; AU_CHECK_LINE - Test whether AU_LINE_BUF is "AU_NAME_BUF,XXXXXXXX"
; OUT: On a match sets AU_FOUND, AU_FOUND_HASH and AU_NAME_BUF
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AU_CHECK_LINE PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    CMP BYTE PTR AU_FOUND, 1    ; First match wins
    JE AU_CL_DONE

    ; Name length = line length - 9 (comma + 8 hex digits)
    MOV BX, AU_LINE_LEN
    CMP BX, 10
    JB AU_CL_DONE
    SUB BX, 9
    CMP BX, AU_NAME_MAX
    JA AU_CL_DONE
    CMP BYTE PTR AU_LINE_BUF[BX], ','
    JNE AU_CL_DONE

    LEA SI, AU_LINE_BUF
    MOV CX, BX
    LEA DI, AU_NAME_BUF
    MOV DX, AU_NAME_LEN
    CALL AU_NAMES_EQUAL
    JNE AU_CL_DONE

    MOV BYTE PTR AU_FOUND, 1

    ; Keep the spelling used at sign up (same length)
    XOR SI, SI
AU_CL_NAME:
    MOV AL, AU_LINE_BUF[SI]
    MOV AU_NAME_BUF[SI], AL
    INC SI
    LOOP AU_CL_NAME

    INC BX                      ; BX -> first hash digit
    XOR SI, SI
    MOV CX, 8
AU_CL_HASH:
    MOV AL, AU_LINE_BUF[BX]
    MOV AU_FOUND_HASH[SI], AL
    INC BX
    INC SI
    LOOP AU_CL_HASH

AU_CL_DONE:
    POP DI
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
AU_CHECK_LINE ENDP

; ----------------------------------------------------------------------------
; AU_APPEND_LINE - Append a line to a text file, creating the file if missing.
;                  Adds CR/LF first if the file does not end with a newline.
; IN:  DX -> ASCIIZ path, SI -> line (including its own CR/LF), CX = length
; OUT: CF = 0 on success, CF = 1 on error
; NOTE: Preserves all registers.
; ----------------------------------------------------------------------------
AU_APPEND_LINE PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX
    PUSH SI
    PUSH DI

    MOV DI, CX                  ; DI = line length

    ; Open existing file first (3Ch would wipe it)
    MOV AH, 3DH
    MOV AL, 2                   ; Read/write
    INT 21H
    JNC AU_AL_OPENED
    CMP AX, 02H                 ; Only create when the file does not exist
    JNE AU_AL_FAIL
    MOV AH, 3CH
    XOR CX, CX
    INT 21H
    JC AU_AL_FAIL

AU_AL_OPENED:
    MOV BX, AX                  ; BX = handle

    CALL AU_SEEK_END            ; OUT: DX:AX = file size
    JC AU_AL_CLOSE_FAIL
    MOV CX, DX
    OR CX, AX
    JZ AU_AL_WRITE              ; Empty file -> no newline needed

    ; Read the last byte to see whether the file ends with a newline
    SUB AX, 1
    SBB DX, 0
    MOV CX, DX
    MOV DX, AX
    MOV AH, 42H
    MOV AL, 0
    INT 21H
    JC AU_AL_CLOSE_FAIL
    MOV AH, 3FH
    MOV CX, 1
    LEA DX, AU_TAIL
    INT 21H
    JC AU_AL_CLOSE_FAIL

    CALL AU_SEEK_END
    JC AU_AL_CLOSE_FAIL
    CMP BYTE PTR AU_TAIL, 0AH
    JE AU_AL_WRITE
    CMP BYTE PTR AU_TAIL, 0DH
    JE AU_AL_WRITE

    MOV AH, 40H
    MOV CX, 2
    LEA DX, AU_CRLF_STR
    INT 21H
    JC AU_AL_CLOSE_FAIL

AU_AL_WRITE:
    MOV AH, 40H
    MOV CX, DI
    MOV DX, SI
    INT 21H
    JC AU_AL_CLOSE_FAIL
    CMP AX, DI                  ; Short write = disk full
    JB AU_AL_CLOSE_FAIL

    MOV AH, 3EH
    INT 21H
    JC AU_AL_FAIL
    CLC
    JMP AU_AL_DONE

AU_AL_CLOSE_FAIL:
    MOV AH, 3EH
    INT 21H
AU_AL_FAIL:
    STC

AU_AL_DONE:
    POP DI                      ; POP does not change CF
    POP SI
    POP DX
    POP CX
    POP BX
    POP AX
    RET
AU_APPEND_LINE ENDP

; ----------------------------------------------------------------------------
; AU_SEEK_END - Move the file pointer to the end of the file
; IN:  BX = file handle
; OUT: DX:AX = file size; CF = 1 on error
; NOTE: Preserves BX, CX, SI, DI.
; ----------------------------------------------------------------------------
AU_SEEK_END PROC
    PUSH CX
    MOV AH, 42H
    MOV AL, 2
    XOR CX, CX
    XOR DX, DX
    INT 21H
    POP CX
    RET
AU_SEEK_END ENDP
