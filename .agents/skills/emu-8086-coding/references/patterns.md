# Audited emu8086 Templates & Idioms

Every snippet below uses pure 16-bit 8086 instructions, preserves modified
registers, guards divisions and `JCXZ`, checks `CF` on DOS file calls, and
avoids all known emu8086 bugs (`PUSH OFFSET`, `DD DUP`, `=`, `STRUCT`, `ORG 100h`
mixing, `INT 21h/08h`).

---

## 1. `.EXE` Project Template (`.MODEL SMALL`)

```asm
.MODEL SMALL
.STACK 200h

.DATA
    MSG_HELLO DB 'Hello, emu8086!', 0Dh, 0Ah, '$'

.CODE
MAIN PROC
    MOV AX, @DATA
    MOV DS, AX
    MOV ES, AX                  ; Needed for MOVSB/STOSB/CMPSB/SCASB

    LEA DX, MSG_HELLO
    MOV AH, 09h
    INT 21h

    MOV AX, 4C00h
    INT 21h
MAIN ENDP

END MAIN
```

## 2. `.COM` Single-File Template

```asm
ORG 100h
    JMP START                   ; Never execute data bytes!

MSG_HELLO DB 'Hello, COM!', 0Dh, 0Ah, '$'

START:
    LEA DX, MSG_HELLO
    MOV AH, 09h
    INT 21h

    MOV AX, 4C00h
    INT 21h
```

---

## 3. Print Unsigned 16-bit Integer (`0..65535`)

```asm
; IN:  AX = unsigned 16-bit value
; OUT: Printed in decimal via INT 21h / AH=02h
; NOTE: Preserves all registers.
PRINT_UINT16 PROC
    PUSH AX
    PUSH BX
    PUSH CX
    PUSH DX

    MOV BX, 10
    XOR CX, CX                  ; Digit count

    TEST AX, AX
    JNZ PUI_DIV_LOOP
    MOV DL, '0'
    MOV AH, 02h
    INT 21h
    JMP PUI_DONE

PUI_DIV_LOOP:
    XOR DX, DX                  ; Clear high word before 16-bit DIV!
    DIV BX                      ; AX = quot, DX = rem (0..9)
    PUSH DX
    INC CX
    TEST AX, AX
    JNZ PUI_DIV_LOOP

PUI_OUT_LOOP:
    POP DX
    ADD DL, '0'
    MOV AH, 02h
    INT 21h
    LOOP PUI_OUT_LOOP           ; CX >= 1 guaranteed here

PUI_DONE:
    POP DX
    POP CX
    POP BX
    POP AX
    RET
PRINT_UINT16 ENDP
```

## 4. Parse Unsigned 16-bit Decimal from ASCIIZ / Delimited Buffer

```asm
; IN:  DS:SI -> ASCII digits (stops at first non-digit)
; OUT: AX = parsed value (0..65535), CF=1 on overflow or no digits,
;      SI -> first non-digit byte
; NOTE: Preserves BX, CX, DX.
PARSE_UINT16 PROC
    PUSH BX
    PUSH CX
    PUSH DX

    XOR AX, AX                  ; Accumulator
    XOR CX, CX                  ; Digit count
    MOV BX, 10

PAR_LOOP:
    MOV DL, [SI]
    CMP DL, '0'
    JB  PAR_END
    CMP DL, '9'
    JA  PAR_END

    SUB DL, '0'
    XOR DH, DH                  ; Zero-extend digit into DX
    PUSH DX                     ; Save digit across MUL

    MUL BX                      ; DX:AX = AX * 10
    TEST DX, DX                 ; Overflow if high word != 0
    POP DX
    JNZ PAR_OVF

    ADD AX, DX
    JC  PAR_OVF                 ; Overflow past 65535

    INC SI
    INC CX
    JMP PAR_LOOP

PAR_END:
    JCXZ PAR_OVF                ; Fail if 0 digits seen
    CLC
    JMP PAR_EXIT

PAR_OVF:
    STC

PAR_EXIT:
    POP DX
    POP CX
    POP BX
    RET
PARSE_UINT16 ENDP
```

---

## 5. Safe Percentage & Scaled Division (No Floats, No `INT 0`)

Compute `(num * 100) / den` safely using full 32-bit intermediate `DX:AX`:

```asm
; IN:  AX = numerator (0..65535), BX = denominator (0..65535)
; OUT: AX = floor((num * 100) / den), or 0 if den == 0,
;      CF = 1 if result > 65535 (clamped to 0FFFFh)
; NOTE: Preserves BX, CX, DX.
CALC_PERCENT PROC
    PUSH CX
    PUSH DX

    TEST BX, BX
    JZ  CP_ZERO

    MOV CX, 100
    MUL CX                      ; DX:AX = num * 100 (cannot overflow 32 bits)

    CMP DX, BX                  ; Prevent DIV overflow: quotient fits iff DX < BX
    JAE CP_OVERFLOW

    DIV BX                      ; AX = quotient, DX = remainder
    CLC
    JMP CP_DONE

CP_ZERO:
    XOR AX, AX
    CLC
    JMP CP_DONE

CP_OVERFLOW:
    MOV AX, 0FFFFh
    STC

CP_DONE:
    POP DX
    POP CX
    RET
CALC_PERCENT ENDP
```

For WPM = `(correct_chars * 12) / elapsed_sec` (since `60 / 5 = 12` for standard 5-char words), replace `MOV CX, 100` with `MOV CX, 12`!
For rounded nearest integer, add `den / 2` to `DX:AX` (with `ADC DX, 0`) before checking `CMP DX, BX` and dividing.

---

## 6. Safe DOS File I/O (Read Entire File into Buffer)

```asm
; Assumes in .DATA:
;   FILE_NAME DB 'WORDS.TXT', 0       ; DOS 8.3 ASCIIZ (in MyBuild\ or C:\...\vdrive\C\)
;   FILE_HDL  DW 0                    ; NEVER pass uninitialized handle to 3Eh!
;   FILE_BUF  DB 1024 DUP(0)
;   BYTES_RD  DW 0
;
; OUT: CF=0 success (BYTES_RD = bytes read, FILE_BUF filled),
;      CF=1 error (AX = DOS error code)
; NOTE: Preserves BX, CX, DX.
READ_FILE_ALL PROC
    PUSH BX
    PUSH CX
    PUSH DX

    ; 1. Open existing read-only
    MOV AH, 3Dh
    MOV AL, 0                   ; Read-only
    LEA DX, FILE_NAME
    INT 21h
    JC  RF_ERR                  ; Always test CF, never AX!
    MOV FILE_HDL, AX

    ; 2. Read up to buffer size (use loop if file can exceed buffer chunk)
    MOV AH, 3Fh
    MOV BX, FILE_HDL
    MOV CX, 1024
    LEA DX, FILE_BUF
    INT 21h
    JC  RF_CLOSE_ERR            ; Must still close handle on error!
    MOV BYTES_RD, AX

    ; 3. Close handle
    MOV AH, 3Eh
    MOV BX, FILE_HDL
    INT 21h
    MOV FILE_HDL, 0
    JC  RF_ERR
    CLC
    JMP RF_DONE

RF_CLOSE_ERR:
    PUSH AX                     ; Preserve original read error code
    MOV AH, 3Eh
    MOV BX, FILE_HDL
    INT 21h
    MOV FILE_HDL, 0
    POP AX
    STC

RF_ERR:
    STC

RF_DONE:
    POP DX
    POP CX
    POP BX
    RET
READ_FILE_ALL ENDP
```

### Safe Append-or-Create Pattern

```asm
; Assumes FILE_NAME (ASCIIZ), FILE_HDL (DW 0), WRITE_BUF, WRITE_LEN (DW)
; 1. Try opening existing R/W (do NOT use 3Ch first — it truncates!)
    MOV AH, 3Dh
    MOV AL, 2                   ; Read/Write
    LEA DX, FILE_NAME
    INT 21h
    JNC AP_OPENED

    CMP AX, 02h                 ; File not found?
    JNE AP_ERR

; 2. Only create if missing
    MOV AH, 3Ch
    XOR CX, CX                  ; Normal attribute
    LEA DX, FILE_NAME
    INT 21h
    JC  AP_ERR

AP_OPENED:
    MOV FILE_HDL, AX

; 3. Seek to EOF: AL=2, CX:DX=0
    MOV AH, 42h
    MOV AL, 2
    MOV BX, FILE_HDL
    XOR CX, CX
    XOR DX, DX
    INT 21h
    JC  AP_CLOSE_ERR

; 4. Write bytes from WRITE_BUF
    MOV AH, 40h
    MOV BX, FILE_HDL
    MOV CX, WRITE_LEN
    LEA DX, WRITE_BUF
    INT 21h
    JC  AP_CLOSE_ERR
    CMP AX, CX                  ; Check for short write (disk full)
    JB  AP_CLOSE_ERR

; 5. Close handle
    MOV AH, 3Eh
    MOV BX, FILE_HDL
    INT 21h
    MOV FILE_HDL, 0
    JC  AP_ERR
    CLC
    JMP AP_DONE

AP_CLOSE_ERR:
    PUSH AX                     ; Preserve AX (error code or partial byte count)
    MOV AH, 3Eh
    MOV BX, FILE_HDL
    INT 21h
    MOV FILE_HDL, 0
    POP AX
AP_ERR:
    STC
AP_DONE:
```

---

## 7. Buffered Console Input (`INT 21h / AH=0Ah`) — DOS & emu8086 Safe

```asm
; In .DATA:
;   MAX_IN EQU 20
;   IN_BUF DB MAX_IN, 0, MAX_IN + 1 DUP(0)   ; +1 guards both emu8086 & DOSBox!

    LEA DX, IN_BUF
    MOV AH, 0Ah
    INT 21h

    ; Convert to '$'-terminated string at IN_BUF + 2
    XOR BH, BH
    MOV BL, IN_BUF[1]           ; Actual chars read (excluding CR)
    MOV IN_BUF[BX+2], '$'       ; Or 0 for ASCIIZ
```

---

## 8. Fast Cursor Write & Direct Video Cell (`B800h`)

Avoid clearing the screen inside interactive loops. Move the cursor or write directly to text VRAM:

```asm
; Set cursor to (row=DH, col=DL), page 0
; IN: DH = row (0..24), DL = col (0..79)
SET_CURSOR PROC
    PUSH AX
    PUSH BX
    MOV AH, 02h
    XOR BH, BH                  ; Page 0
    INT 10h
    POP BX
    POP AX
    RET
SET_CURSOR ENDP

; Direct write char + attribute to 80x25 text VRAM (fast, zero flicker)
; IN: DH = row (0..24), DL = col (0..79), AL = ASCII char, AH = attribute
; NOTE: Preserves all registers including DS and ES.
PUT_CELL_VRAM PROC
    PUSH ES
    PUSH AX
    PUSH BX
    PUSH DX
    PUSH DI

    PUSH AX                     ; Save char + attr
    MOV AX, 0B800h
    MOV ES, AX

    ; offset = (row * 80 + col) * 2
    MOV AL, DH
    XOR AH, AH
    MOV BL, 80
    MUL BL                      ; AX = row * 80
    XOR DH, DH                  ; DX = col
    ADD AX, DX
    SHL AX, 1                   ; * 2 bytes per cell (char + attr)
    MOV DI, AX

    POP AX                      ; Restore AL=char, AH=attr
    MOV ES:[DI], AX

    POP DI
    POP DX
    POP BX
    POP AX
    POP ES
    RET
PUT_CELL_VRAM ENDP
```

> **Note**: Direct VRAM writes do not move the hardware cursor; call `SET_CURSOR` once per frame/input update if a visible cursor is desired.

---

## 9. Non-Blocking Keyboard Poll (`INT 16h`)

```asm
; Poll without blocking (useful for timers / games / live typing)
    MOV AH, 01h
    INT 16h
    JZ  NO_KEY                  ; ZF=1 means buffer empty

    MOV AH, 00h                 ; Consume key: AH=scan code, AL=ASCII
    INT 16h
    CMP AL, 00h
    JE  HANDLE_SPECIAL          ; Check AH against scan codes (48h=Up, 50h=Down, etc.)
    ; Otherwise handle ASCII in AL (08h=BkSp, 0Dh=Enter, 1Bh=Esc)
```

---

## 10. Elapsed Seconds Using `INT 21h / AH=2Ch`

Convert `(CH, CL, DH)` to seconds since midnight (`0..86399` -> 32-bit `DX:AX`, or wrap delta `mod 86400`):

- Wait: `86400` exceeds 16-bit (`65535`)! To avoid 16-bit overflow, compute elapsed seconds directly from `(end - start)` using `(dh2 - dh1) + 60*(cl2 - cl1) + 3600*(ch2 - ch1)` with borrows, OR track `32-bit` seconds as `(DX:AX)`.
- Even simpler for short tests (< 18 hours, or wrap-safe):
  ```asm
  ; Delta in seconds = (h2-h1)*3600 + (m2-m1)*60 + (s2-s1)
  ; If negative (crossed midnight), add 24 hours (86400) — or clamp borrow:
  ;   s = s2 - s1; if < 0: s += 60, m2 -= 1
  ;   m = m2 - m1; if < 0: m += 60, h2 -= 1
  ;   h = h2 - h1; if < 0: h += 24
  ; Then for any test under 18 hours (h <= 18), (h*3600 + m*60 + s) fits in 16 bits!
  ```
  (Verify: `18 * 3600 + 12 * 60 + 15 = 65535 = 0FFFFh` — clamp `h > 17` or store 32-bit if longer.)
