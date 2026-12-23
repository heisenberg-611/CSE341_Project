# 8086 ISA, Addressing Modes, Flags & emu8086 Syntax

## Legal 8086 Memory Addressing Modes

Only four registers may appear inside `[...]` in 16-bit 8086 mode:

- **Base registers**: `BX` (default `DS`), `BP` (default `SS`)
- **Index registers**: `SI` (default `DS`), `DI` (default `DS`)
- **Allowed combinations** (+ optional signed 8-bit or 16-bit displacement):
  - `[disp]`, `[BX]`, `[BP]`, `[SI]`, `[DI]`
  - `[BX+SI]`, `[BX+DI]`, `[BP+SI]`, `[BP+DI]`
  - Any of the above `+ disp` (e.g., `[BX+SI+4]`, `[BP-2]`, `ARRAY[BX]`)
- **Default segment rule**: Any effective address containing `BP` defaults to **`SS`**, not `DS`! Use `DS:[BP+SI]` if you ever override it.
- **Illegal on 8086**:
  - `[AX]`, `[CX]`, `[DX]`, `[SP]`
  - `[BX+BP]` (two bases), `[SI+DI]` (two indexes)
  - Scaled indexes (`[SI*2]`)
  - Memory-to-memory `MOV`, `ADD`, `SUB`, `CMP` (except string ops `MOVSB`/`CMPSB`)
  - Immediate to segment register (`MOV DS, 0B800h` -> must go through a GPR!)
  - `MOV CS, reg` or `MOV IP, reg`

## Data Size & Prefixes

| Directive | Size | Range (unsigned / signed) |
| :--- | :--- | :--- |
| `DB` | 1 byte | `0..255` / `-128..127` (also strings `'abc', 0`) |
| `DW` | 2 bytes (word) | `0..65535` / `-32768..32767` (little-endian!) |
| `DD` | 4 bytes (dword) | Avoid `DD ... DUP(...)` in emu8086 (known bug!) |

- Use `BYTE PTR [SI]` / `WORD PTR [BX]` whenever operand size is ambiguous (e.g., `MOV BYTE PTR [DI], 0`, `INC WORD PTR [BX]`). Prefer standard `BYTE PTR`/`WORD PTR` over emu8086's `b.`/`w.` shorthand for MASM/TASM portability.
- `LEA DX, msg` and `MOV DX, OFFSET msg` both load the 16-bit offset of a static label. Only `LEA` supports indexed addresses like `LEA SI, [BX+4]`.

## Arithmetic & Flag Rules (Exact)

| Instruction | Operation | Flags Affected | Critical Trap |
| :--- | :--- | :--- | :--- |
| `ADD`/`SUB`/`CMP`/`AND`/`OR`/`XOR`/`TEST` | 2-operand ALU (`CMP`/`TEST` discard result) | `CF, ZF, SF, OF, PF, AF` | `PF` checks only the **low 8 bits** |
| `INC`/`DEC` | `±1` | `ZF, SF, OF, PF, AF` | Does **NOT** modify `CF`! |
| `NOT` | Bitwise invert | **None** | Cannot rely on `ZF` after `NOT` |
| `NEG` | Two's complement (`0 - x`) | `CF, ZF, SF, OF, PF, AF` | `CF=0` iff operand was `0`; `OF=1` iff `-128` (`80h`) or `-32768` (`8000h`) |
| `MUL r/m8` | `AX = AL * r/m8` (unsigned) | `CF, OF` (1 if `AH != 0`) | **No immediate operand!** (`MUL 10` is illegal) |
| `MUL r/m16` | `DX:AX = AX * r/m16` (unsigned) | `CF, OF` (1 if `DX != 0`) | Clobbers **`DX`**! |
| `IMUL r/m8` / `r/m16` | Signed multiply (1-operand form only in emu8086) | `CF, OF` | 2/3-operand `IMUL` rejected by emu8086 |
| `DIV r/m8` | `AL = AX / r/m8`, `AH = rem` (unsigned) | **Undefined** | Clear `AH` first! Triggers `INT 0` if `div==0` or `quot > FFh` |
| `DIV r/m16` | `AX = DX:AX / r/m16`, `DX = rem` (unsigned) | **Undefined** | Clear `DX` first! Triggers `INT 0` if `div==0` or `quot > FFFFh` |
| `IDIV r/m8` / `r/m16` | Signed divide | **Undefined** | Sign-extend with `CBW` (`AL->AX`) or `CWD` (`AX->DX:AX`) first! |
| `SHL`/`SHR`/`SAR`/`ROL`/`ROR` | Shift/rotate by `1` or `CL` | `CF, OF` (shifts: `SF,ZF,PF`; `OF` undefined if count > 1) | `emu8086` accepts `imm`, lowers to repeated `1`-bit shifts; use `CL` for pure 8086 |

## Conditional Jumps & `JCXZ` (Short: `-128..+127` bytes)

| Group | Mnemonics | Condition | Opposite |
| :--- | :--- | :--- | :--- |
| Single flag | `JE`/`JZ`, `JNE`/`JNZ` | `ZF=1` / `ZF=0` | each other |
| Single flag | `JC`/`JB`/`JNAE`, `JNC`/`JNB`/`JAE` | `CF=1` / `CF=0` | each other |
| Single flag | `JS`/`JNS`, `JO`/`JNO`, `JP`/`JPE`, `JNP`/`JPO` | `SF`, `OF`, `PF` | each other |
| **Unsigned** | `JA`/`JNBE` (`>`) | `CF=0 && ZF=0` | `JBE`/`JNA` |
| **Unsigned** | `JAE`/`JNB`/`JNC` (`>=`) | `CF=0` | `JB`/`JNAE`/`JC` |
| **Unsigned** | `JB`/`JNAE`/`JC` (`<`) | `CF=1` | `JAE`/`JNB`/`JNC` |
| **Unsigned** | `JBE`/`JNA` (`<=`) | `CF=1 \|\| ZF=1` | `JA`/`JNBE` |
| **Signed** | `JG`/`JNLE` (`>`) | `ZF=0 && SF=OF` | `JLE`/`JNG` |
| **Signed** | `JGE`/`JNL` (`>=`) | `SF=OF` | `JL`/`JNGE` |
| **Signed** | `JL`/`JNGE` (`<`) | `SF!=OF` | `JGE`/`JNL` |
| **Signed** | `JLE`/`JNG` (`<=`) | `ZF=1 \|\| SF!=OF` | `JG`/`JNLE` |

### Safe Long Conditional Jump Pattern (works on all emu8086 versions)

```asm
    CMP AX, BX
    JNE SKIP_LONG       ; Short jump over the 3-byte near JMP
    JMP FAR_TARGET      ; Near JMP covers ±32 KB in CS
SKIP_LONG:
```

### `LOOP` Caveats

- `LOOP label`: decrements **full `CX`**, jumps if `CX != 0`. If `CX == 0` on entry, it wraps to `0FFFFh` and runs **65,536** times! Guard unknown counts with `JCXZ done_label`.
- `LOOPE`/`LOOPZ`: decrements `CX`, jumps if `CX != 0 && ZF == 1`.
- `LOOPNE`/`LOOPNZ`: decrements `CX`, jumps if `CX != 0 && ZF == 0`.
- `LOOP` range is `-128..+127` bytes. For large loop bodies, use `DEC CX` + `JNZ` (with long jump inversion if needed).

## String Instructions (Always set `DF` with `CLD` first!)

| Instruction | Operation | Segment:Index | Updates |
| :--- | :--- | :--- | :--- |
| `LODSB` / `LODSW` | `AL` / `AX` ← `[SI]` | `DS:SI` | `SI ±= 1/2` |
| `STOSB` / `STOSW` | `[DI]` ← `AL` / `AX` | **`ES:DI`** | `DI ±= 1/2` |
| `MOVSB` / `MOVSW` | `[DI]` ← `[SI]` | `DS:SI` → **`ES:DI`** | `SI, DI ±= 1/2` |
| `CMPSB` / `CMPSW` | `CMP [SI], [DI]` | `DS:SI` vs **`ES:DI`** | `SI, DI ±= 1/2` |
| `SCASB` / `SCASW` | `CMP AL/AX, [DI]` | **`ES:DI`** | `DI ±= 1/2` |

- `REP` repeats `CX` times (`MOVS`, `STOS`, `LODS`).
- `REPE`/`REPZ` repeats while `CX != 0 && ZF == 1` (`CMPS`, `SCAS`).
- `REPNE`/`REPNZ` repeats while `CX != 0 && ZF == 0` (`CMPS`, `SCAS`).
- **Remember**: In `.EXE` programs, `ES` initially points to the **PSP**, NOT `@DATA`! Set `MOV AX, @DATA` / `MOV ES, AX` before any `STOS`/`MOVS`/`CMPS`/`SCAS`.

## `INCLUDE` & `emu8086.inc`

- `INCLUDE 'file.inc'` searches the **same directory as the main `.asm`**, then emu8086's `Inc\` folder. Keep all project `.inc` files in the same folder as `main.asm`.
- If you choose to use `INCLUDE 'emu8086.inc'` (not required when writing pure DOS/BIOS code):
  - **Inline macros**: `PUTC char`, `GOTOXY col, row`, `PRINT 'str'`, `PRINTN 'str'`, `CURSOROFF`, `CURSORON`.
  - **Procedures** (declare `DEFINE_*` before `END`):
    - `DEFINE_PRINT_STRING` → `CALL PRINT_STRING` (`DS:SI` → ASCIIZ)
    - `DEFINE_PTHIS` → `CALL PTHIS` followed by inline `DB '...', 0`
    - `DEFINE_GET_STRING` → `CALL GET_STRING` (`DS:DI` buffer, `DX` size)
    - `DEFINE_CLEAR_SCREEN` → `CALL CLEAR_SCREEN`
    - `DEFINE_SCAN_NUM` → `CALL SCAN_NUM` (signed result in `CX`)
    - `DEFINE_PRINT_NUM_UNS` → `CALL PRINT_NUM_UNS` (unsigned `AX`)
    - `DEFINE_PRINT_NUM` → `CALL PRINT_NUM` (signed `AX`; **also requires `DEFINE_PRINT_NUM_UNS`**)
  - Note: For strict MASM/TASM portability or clean CSE341 submissions, prefer explicit `INT 10h`/`16h`/`21h` routines over `emu8086.inc`.

## Number Literals in emu8086

- Decimal: `42`, `-5`
- Hex: `0FFh`, `2Ah`, `0B800h` (**must start with digit `0-9`**!)
- Binary: `10101100b` (emu8086 also allows underscores like `0011_1011b`; avoid underscores if MASM/TASM compatibility matters)
- Octal: `77o`
- Char: `'A'` (`41h`)
