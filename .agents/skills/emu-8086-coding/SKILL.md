---
name: emu-8086-coding
description: >-
  Write, review, refactor, and debug 16-bit Intel 8086 assembly code targeting
  emu8086 (and compatible DOS/BIOS environments). Use this skill whenever a task
  involves .asm or .inc files for emu8086, 16-bit real-mode DOS INT 21h or BIOS
  INT 10h/16h/1Ah programming, .COM/.EXE templates, fixed-point integer math
  without floats, file I/O on emu8086 vdrive/MyBuild, or CSE341-style
  microprocessor projects.
---

# emu8086 Assembly Coding Guide

Use this skill to produce error-free, portable, well-structured 16-bit Intel 8086
assembly code that assembles and runs cleanly inside **emu8086** (with minimal
surprises in DOSBox / MASM / TASM).

## Reference Files (Progressive Disclosure)

Load only the reference file needed for the current task:

- **Interrupt tables, color attributes, scan codes, DOS error codes**:
  [references/interrupts.md](./references/interrupts.md)
- **8086 ISA rules, addressing modes, flags, string ops, directives, `emu8086.inc`**:
  [references/isa_and_syntax.md](./references/isa_and_syntax.md)
- **Audited templates & idioms (`.EXE`, `.COM`, math, parsing, printing, file I/O, UI)**:
  [references/patterns.md](./references/patterns.md)

## Quick Decision: `.EXE` vs `.COM`

| Criteria | `.EXE` (`.MODEL SMALL`) | `.COM` (`ORG 100h`) |
| :--- | :--- | :--- |
| Best for | Multi-module projects, separate `.DATA`/`.STACK`/`.CODE` | Tiny single-file demos (< 64 KB total) |
| Data setup | Must run `MOV AX, @DATA` / `MOV DS, AX` (and `ES` if needed) | `CS = DS = ES = SS` on load; data must not sit at entry point |
| Code/data placement | `.DATA` before `.CODE` is safe | Jump over any inline data, or place data after exit |
| Exit | `MOV AX, 4C00h` / `INT 21h` | `MOV AX, 4C00h` / `INT 21h` (or `RET` if `SP` balanced) |
| **Critical rule** | **Never put `ORG 100h` here** | **Never mix with `.STACK`/`.MODEL`** |

## Verified emu8086 Quirks & Known Bugs (Never Forget)

These are real, documented emu8086 bugs and limitations. Design around every one:

1. **`ORG 100h` forces `.COM` output**: If `ORG 100h` is present, emu8086 emits a `.COM` file and starts execution at offset `100h`. Placing `.DATA` before code causes the CPU to execute data bytes as garbage instructions.
2. **`PUSH OFFSET var` truncation bug**: emu8086 accepts 80186 `PUSH imm`, but encodes offsets in `0080h..00FFh` as signed 8-bit immediates, sign-extending them to `FF80h..FFFFh`. **Fix**: always do `LEA AX, var` (or `MOV AX, OFFSET var`) then `PUSH AX`.
3. **`DD ... DUP(...)` bug**: `DUP` fails/misbehaves with `DD` (doubleword) declarations in emu8086. **Fix**: use `DB` or `DW` with `DUP`, or list explicit `DD` literals.
4. **`=` redefinition bug**: Unlike MASM/TASM, emu8086 keeps the first value assigned with `=` and ignores later redefinitions. Treat constants defined with `=` or `EQU` as immutable.
5. **Unsupported MASM directives**: Do not use `STRUCT`, `UNION`, `PROTO`, `INVOKE`, or rely on `ASSUME`. Use parallel arrays or documented byte offsets (`EQU`) instead.
6. **Virtual drive vs `MyBuild` file path resolution**:
   - Path with drive letter (e.g., `C:\DATA.TXT`) maps to `C:\emu8086\vdrive\C\DATA.TXT`.
   - Path without drive letter and with no `CHDIR` defaults to `C:\emu8086\MyBuild\`.
   - `INT 21h / AH=3Bh` (`CHDIR`) and current-directory handling are buggy in emu8086; prefer simple DOS 8.3 uppercase filenames (`<= 8` char name, `<= 3` char extension, single dot, no spaces).
7. **`INT 1Ah / AH=00h` midnight flag**: Official emu8086 docs state **`AL` is NOT set by the emulator**. Do not rely on `AL` for midnight rollover detection.
8. **`INT 10h / AX=1003h` blinking**: Background blinking is **not supported** by emu8086 (or Windows CMD). Disable blinking with `AX=1003h, BX=0` if targeting real VGA/DOSBox parity.
9. **`INT 21h / AH=09h` terminator limit**: If `'$'` (`24h`) is missing, emu8086 halts with `"error byte 24h not found after 2000 bytes"`.
10. **Unsupported interrupts**: Do **not** assume emu8086 supports `INT 21h / AH=08h` (use `AH=07h` or `INT 16h / AH=00h`), `INT 14h` (serial), `INT 16h / AH=10h-11h` (enhanced keyboard), or `INT 10h / AH=0Fh`. Check [references/interrupts.md](./references/interrupts.md) for the exact official list.
11. **`INT 21h / AH=0Ah` buffer sizing mismatch**: Real DOS / DOSBox reserves 1 byte of `buffer[0]` for the trailing `0Dh`; emu8086 behaves differently. Always allocate `DB MAX, 0, MAX+1 DUP(0)` so overwriting `buffer[bx+2]` with `'$'` or `0` never overflows in either environment.
12. **Instruction set boundary**: emu8086 emulates 8086 plus only a tiny 80186 subset (`PUSHA`/`POPA`, `PUSH imm` [buggy!], `SHL`/`SHR reg, imm` lowered to repeated 1-bit shifts). It **rejects** `MOVZX`, `MOVSX`, `EAX`/32-bit regs, 2/3-operand `IMUL`, `SIDT`, `BSWAP`, etc. Stick to pure 8086 unless emu8086-only shortcuts are explicitly requested.
13. **Short jump & `LOOP` range (`-128..+127` bytes)**: All `Jcc` and `LOOP` instructions encode a signed 8-bit displacement. Newer emu8086 auto-widens `Jcc` (5 bytes), while older builds error with `Condition Jump out of range!`. To be safe everywhere, invert the condition over a near `JMP`. Also remember `LOOP` decrements the **entire `CX` register**, not `CL`.
14. **`INT 21h / AH=3Ch` silently truncates**: `3Ch` wipes existing files to 0 bytes without warning. For read/append, always try `AH=3Dh` (open existing) first; only fall back to `3Ch` if opening failed with file-not-found (`AX=02h`).
15. **File error checking**: Always inspect Carry Flag (`JC err_label`) immediately after `INT 21h` file calls (`3Ch`, `3Dh`, `3Eh`, `3Fh`, `40h`, `41h`, `42h`). Never test `AX != 0` as success—error codes are also non-zero.
16. **Division exceptions (`INT 0`)**: `DIV`/`IDIV` triggers Interrupt 0 (halt/crash) on divisor `0` **or** quotient overflow (`> 0FFh` for 8-bit, `> 0FFFFh` for 16-bit unsigned). Always check divisor `!= 0`, clear `AH` (8-bit) or `DX` (16-bit) before unsigned `DIV`, and use `CBW`/`CWD` before signed `IDIV`.
17. **Avoid `MOV` with `DS` in data/video tricks without restoring**: If you point `DS` or `ES` to `0B800h` for direct text video writes, prefer `ES` and `PUSH ES` / `POP ES` so `DS` always stays pointing to your data segment.
18. **No dynamic allocation or floating point**: Use fixed buffers and scaled integer arithmetic (`(a * 100) / b`, or 32-bit `DX:AX` intermediates checked against overflow).
19. **Stack safety**: `.STACK 100h` gives 256 bytes (128 words). Deeply nested calls, recursive routines, or saving many registers can overflow it silently into data. Use `.STACK 200h` (or larger) for complex multi-module programs.

## Recommended Development Workflow

1. **Check project rules first**: If the repository has `AGENTS.md` or team rules (e.g., module prefixes, `DEVLOG.md`, branch discipline, no `.DATA`/`.CODE` switches inside `.inc` modules), follow them strictly.
2. **Design data layout & ranges before writing code**:
   - Declare exact buffer sizes, terminator convention (`'$'` for `INT 21h/09h`, `0` ASCIIZ for file paths and custom loops, explicit `DW` length for binary/text buffers).
   - Verify worst-case arithmetic intermediates fit in 16-bit (or 32-bit `DX:AX` with quotient `<= 65535`).
3. **Define procedure contracts**: Every `PROC` gets a concise header and preserves modified registers (except documented return registers):
   ```asm
   ; ---------------------------------------------------------------------------
   ; MOD_PROC_NAME - One-line purpose
   ; IN:  AX = ..., BX = ...
   ; OUT: AX = ...
   ; NOTE: Preserves all registers except AX.
   ; ---------------------------------------------------------------------------
   ```
4. **Separate pure logic from I/O**: Keep math/parsing/sorting procedures independent from `INT 10h`/`16h`/`21h` calls so they can be single-stepped with hardcoded test values in emu8086.
5. **Optimize for emu8086's real bottleneck (display I/O)**:
   - Never clear the full screen (`INT 10h / AH=00h` or `06h`) on every keypress.
   - Reposition the cursor (`INT 10h / AH=02h`) and overwrite only changed cells, or write directly to `B800h` via `ES`.
   - Use small test files/datasets during iteration.
6. **Build in vertical slices**: Assemble a minimal menu skeleton first, then add and single-step one `PROC` at a time in emu8086's **Regs / Flags / Vars / Screen** windows.

## Mandatory Pre-Output Audit Checklist

Before presenting or saving any emu8086 `.asm` or `.inc` code, verify every line against this checklist:

- [ ] **No mixed executable modes**: `.MODEL SMALL` + `.STACK` + `.DATA` + `.CODE` has NO `ORG 100h`; `.COM` has `ORG 100h` and no `.STACK`/segment-init boilerplate.
- [ ] **Segment registers initialized**: `.EXE` sets `DS = @DATA` (and `ES = @DATA` before `MOVSB`/`CMPSB`/`SCASB`/`STOSB`, or `ES = CS` before `INT 10h/13h` on code-segment strings).
- [ ] **Only legal 8086 instructions & addressing modes**: No `EAX`/`EBX`, `MOVZX`/`MOVSX`, `MUL imm`, `MOV mem, mem`, `MOV SREG, imm`, `MOV [AX]`, `[BX+BP]`, `[SI+DI]`, or 2/3-operand `IMUL`.
- [ ] **No emu8086 bug triggers**: No `PUSH OFFSET var`, no `DD ... DUP(...)`, no redefining `=`, no `STRUCT`/`ASSUME`, no `INT 21h/08h`, no relying on `INT 1Ah/00h` `AL`.
- [ ] **Operand sizes explicit on memory+immediate**: Use `BYTE PTR [SI]` / `WORD PTR [BX]` (note: prefer `BYTE PTR`/`WORD PTR` over emu8086 shorthand `b.`/`w.` for MASM/TASM compatibility).
- [ ] **Balanced stack**: Every `PUSH` has a matching `POP` in reverse order on **every** exit path (including early error returns!).
- [ ] **Division guarded**: Divisor checked `!= 0`; `AH=0` before 8-bit `DIV` / `DX=0` before 16-bit `DIV`; `CBW`/`CWD` before `IDIV`; quotient checked against overflow (`CMP DX, divisor` -> `JAE overflow` before 16-bit unsigned `DIV`).
- [ ] **Signed vs unsigned jumps match intent**: `JA`/`JAE`/`JB`/`JBE` for unsigned (addresses, lengths, counts, ASCII); `JG`/`JGE`/`JL`/`JLE` for signed.
- [ ] **Direction flag set explicitly**: `CLD` before forward string ops (`LODSB`/`STOSB`/`MOVSB`/`CMPSB`/`SCASB`); `CLD` restored after any `STD`.
- [ ] **File I/O safe**: ASCIIZ (`0`-terminated) DOS 8.3 filenames; `JC` checked after **every** file interrupt; handle saved in a `DW` variable (not left in `AX`); handle closed on both normal and error paths after open succeeds; partial reads (`AX < CX`) and EOF (`AX == 0`) handled.
- [ ] **String terminators match caller**: `'$'` for `INT 21h/09h` (never exceeding 2000 bytes without `'$'`); `0` for ASCIIZ/emu8086.inc `PRINT_STRING`.
- [ ] **`AH=0Ah` buffers sized safely**: `DB MAX, 0, MAX+1 DUP(0)` and `XOR BH, BH` / `MOV BL, buf[1]` before indexing `buf[BX+2]`.
- [ ] **Interrupt clobbers accounted for**: Verify `AX`/`DX`/`CX`/`BX`/`SI`/`DI` are not holding live values across interrupts that overwrite them (e.g., `INT 21h/02h` sets `AL = DL`; `INT 10h/0Eh` alters `AL` on some BIOSes; `INT 21h/3Fh` returns byte count in `AX`).
- [ ] **Loop counters intact**: `CX` is preserved (via `PUSH CX`/`POP CX` or another register) when nesting loops or calling `INT 10h/09h` or `INT 21h/3Fh`/`40h`.
- [ ] **Unique label names / prefixes**: No collisions across `INCLUDE` files; every `PROC` matches its `ENDP`; `END MAIN` (for `.EXE`) or `END` (for `.COM`) appears once at the bottom.
- [ ] **No unescaped data in execution flow**: Variables/strings live in `.DATA`, or after `RET`/`INT 21h 4Ch`, or skipped with `JMP`.
- [ ] **Clean exit**: Program terminates with `MOV AX, 4C00h` / `INT 21h` (not falling off into procedures or `DB` data).
- [ ] **Dry-run boundary cases mentally**: Empty input, max-length input, zero divisor, negative number (if signed), missing file, empty file, backspace at index 0, `CX = 0` before `LOOP` (remember `LOOP` decrements *first*, so `CX = 0` wraps to `65536` iterations — guard with `JCXZ`).
