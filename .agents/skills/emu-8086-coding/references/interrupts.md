# emu8086 Supported Interrupts Reference

Verified against the official emu8086 documentation (`8086_bios_and_dos_interrupts.html`),
HelpPC (`int_21.html`), and OSDev Wiki (Scan Code Set 1).

## Complete Official emu8086 Supported Interrupt List

- **BIOS Video (`INT 10h`)**: `00h`, `01h`, `02h`, `03h`, `05h`, `06h`, `07h`, `08h`, `09h`, `0Ah`, `0Ch`, `0Dh`, `0Eh`, `13h`, `AX=1003h`
- **BIOS System**: `INT 11h`, `INT 12h`, `INT 15h/86h`, `INT 19h`
- **BIOS Disk (`INT 13h`)**: `00h`, `02h`, `03h`
- **BIOS Keyboard (`INT 16h`)**: `00h`, `01h`
- **BIOS Clock (`INT 1Ah`)**: `00h`
- **DOS Exit**: `INT 20h`, `INT 21h/4Ch`
- **DOS Console & Misc (`INT 21h`)**: `01h`, `02h`, `05h`, `06h`, `07h`, `09h`, `0Ah`, `0Bh`, `0Ch`, `0Eh`, `19h`, `25h`, `2Ah`, `2Ch`, `35h`
- **DOS File & Dir (`INT 21h`)**: `39h`, `3Ah`, `3Bh`, `3Ch`, `3Dh`, `3Eh`, `3Fh`, `40h`, `41h`, `42h`, `47h`, `56h`
- **Mouse (`INT 33h`)**: `AX=0000h`, `0001h`, `0002h`, `0003h`

> **Not officially listed in emu8086** (avoid unless verified in your exact build):
> `INT 21h/08h`, `INT 14h` (serial), `INT 16h/02h`, `INT 16h/10h-11h`, `INT 10h/0Fh`,
> `INT 21h/43h` (listed only in later `version.txt`), `INT 21h/4Eh-4Fh`, `INT 21h/59h`.

---

## BIOS Video — `INT 10h`

| `AH`/`AX` | Function | Inputs | Returns | Notes |
| :--- | :--- | :--- | :--- | :--- |
| `00h` | Set video mode | `AL` = mode (`00h`: 40×25 text, `03h`: 80×25 16-color text, `13h`: 320×200 256-color) | — | Clears screen |
| `01h` | Set cursor shape | `CH` = start scanline (bits 0–4; bit 5 = 1 hides cursor), `CL` = end line | — | Hide: `CH=20h`; normal: `CH=6, CL=7`; box: `CH=0, CL=7` |
| `02h` | Set cursor position | `BH` = page (0..7), `DH` = row (0..24), `DL` = col (0..79) | — | Fastest way to update one spot |
| `03h` | Get cursor pos/size | `BH` = page | `DH`=row, `DL`=col, `CH`=start, `CL`=end | — |
| `05h` | Select active page | `AL` = page (0..7) | — | — |
| `06h` | Scroll up / clear | `AL` = lines (`0`=clear window), `BH` = fill attr, `CH,CL` = UL row,col, `DH,DL` = LR row,col | — | Full clear: `AX=0600h, BH=07h, CX=0, DX=184Fh` |
| `07h` | Scroll down | Same as `06h` | — | — |
| `08h` | Read char & attr | `BH` = page | `AH` = attr, `AL` = char | Reads at current cursor |
| `09h` | Write char & attr | `AL`=char, `BH`=page, `BL`=attr, `CX`=repeat count | — | Does **not** advance cursor |
| `0Ah` | Write char only | `AL`=char, `BH`=page, `CX`=repeat count | — | Keeps existing attr; does **not** advance cursor |
| `0Ch` | Put pixel (gfx) | `AL`=color, `CX`=col (x), `DX`=row (y) | — | Mode `13h` |
| `0Dh` | Get pixel (gfx) | `CX`=col (x), `DX`=row (y) | `AL`=color | Mode `13h` |
| `0Eh` | Teletype output | `AL`=char | — | Advances cursor & scrolls; active page |
| `13h` | Write string | `AL`=mode (`bit 0`: move cursor, `bit 1`: string has attr bytes), `BH`=page, `BL`=attr (if bit1=0), `CX`=char count (excluding attr), `DH,DL`=row,col, `ES:BP`=string | — | **Must set `ES` explicitly!** |
| `AX=1003h` | Toggle intensity/blink | `BL`=`0` (bright bg) / `1` (blink), `BH`=`0` | — | Blink **not supported** in emu8086 / Windows CMD |

### Text Mode Attribute Byte (Mode `03h`, 80×25)

- Bits `0..3`: foreground color (`0h..Fh`).
- Bits `4..7`: background color (`0h..Fh` when blink disabled, or `0h..7h` + blink bit 7 on real VGA).
- Direct video RAM: segment `0B800h`, offset = `(row * 80 + col) * 2`.
  Even byte = ASCII char, odd byte = attribute byte (`MOV WORD PTR ES:[DI], AX` where `AL`=char, `AH`=attr).

| Hex | Bin | Color | Hex | Bin | Color |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `0h` | `0000` | Black | `8h` | `1000` | Dark Gray |
| `1h` | `0001` | Blue | `9h` | `1001` | Light Blue |
| `2h` | `0010` | Green | `Ah` | `1010` | Light Green |
| `3h` | `0011` | Cyan | `Bh` | `1011` | Light Cyan |
| `4h` | `0100` | Red | `Ch` | `1100` | Light Red |
| `5h` | `0101` | Magenta | `Dh` | `1101` | Light Magenta |
| `6h` | `0110` | Brown | `Eh` | `1110` | Yellow |
| `7h` | `0111` | Light Gray | `Fh` | `1111` | White |

---

## BIOS Keyboard — `INT 16h`

| `AH` | Function | Returns | Notes |
| :--- | :--- | :--- | :--- |
| `00h` | Wait & read key (no echo) | `AH` = scan code, `AL` = ASCII (`00h` for special keys) | Removes key from buffer |
| `01h` | Peek key buffer (non-blocking) | `ZF=1` empty; `ZF=0` available (`AH`=scan, `AL`=ASCII) | Does **not** remove key — follow with `AH=00h` |

### Common BIOS Scan Codes (`AH` — Scan Code Set 1)

| Key | Scan (`AH`) | ASCII (`AL`) | Key | Scan (`AH`) | ASCII (`AL`) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| Esc | `01h` | `1Bh` | F1..F10 | `3Bh`..`44h` | `00h` |
| Backspace | `0Eh` | `08h` | Home | `47h` | `00h` |
| Tab | `0Fh` | `09h` | Up Arrow | `48h` | `00h` |
| Enter | `1Ch` | `0Dh` | Page Up | `49h` | `00h` |
| Space | `39h` | `20h` | Left Arrow | `4Bh` | `00h` |
| Right Arrow | `4Dh` | `00h` | End | `4Fh` | `00h` |
| Down Arrow | `50h` | `00h` | Page Down | `51h` | `00h` |
| Insert | `52h` | `00h` | Delete | `53h` | `00h` |

> **Tip**: Check `AL == 00h` first to distinguish special keys (e.g., Up Arrow `AH=48h`) from printable characters (note: ASCII `'H'` is `48h` in `AL`, while Up Arrow has `AH=48h, AL=00h`!).

---

## BIOS Timer & Wait

- **`INT 1Ah / AH=00h`** — Get system tick count:
  - Returns: `CX:DX` = clock ticks since midnight (~`18.20648` ticks/s, `1800B0h`/24h).
  - **`emu8086` quirk**: `AL` (midnight rollover counter) is **NOT set** by emu8086.
- **`INT 15h / AH=86h`** — BIOS Wait:
  - Input: `CX:DX` = microseconds (~977 µs resolution).
  - Returns: `CF=0` elapsed, `CF=1` error/busy. (Always fails on Windows XP.)

---

## DOS Services — `INT 21h`

> Remember: `INT 21h` returns errors via **`CF=1`** and error code in `AX` (for DOS 2+ handle functions). `AX` is not guaranteed preserved across calls.

### Console I/O

| `AH` | Function | Inputs | Returns | Echo? | Ctrl-C? | Notes |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `01h` | Read char | — | `AL` = char (`0` → call again for ext code) | Yes | Yes | Blocking |
| `02h` | Write char | `DL` = char | `AL = DL` | — | Yes | Sends to stdout |
| `06h` | Direct console I/O | `DL`=`0..FEh` (write) or `FFh` (read) | Write: `AL=DL`. Read: `ZF=1` empty; `ZF=0, AL`=char | No | No | Non-blocking poll when `DL=FFh` |
| `07h` | Direct char input | — | `AL` = char (`0` → call again for ext code) | No | No | Blocking; supported in emu8086 (unlike `08h`) |
| `09h` | Print `$`-string | `DS:DX` → string ending in `'$'` | — | — | Yes | emu8086 errors if no `'$'` within 2000 bytes |
| `0Ah` | Buffered string input | `DS:DX` → `[max, ?, buf...]` | `buf[1]`=actual len (excl. `0Dh`), `buf[2..]`=chars+`0Dh` | Yes | Yes | Does **not** add `'$'`; allocate `MAX+1` data bytes |
| `0Bh` | Check stdin status | — | `AL=00h` none / `0FFh` ready | — | Yes | Non-blocking |
| `0Ch` | Flush & invoke input | `AL` = `01h`/`06h`/`07h`/`0Ah` (other = flush only) | Per invoked fn | — | — | Avoid `AL=08h` in emu8086 |
| `2Ah` | Get date | — | `CX`=year (1980–2099), `DH`=month, `DL`=day, `AL`=DOW (`0`=Sun) | — | — | — |
| `2Ch` | Get time | — | `CH`=hour (0–23), `CL`=min (0–59), `DH`=sec (0–59), `DL`=1/100s | — | — | `DL` ticks at ~18.2 Hz resolution on PC/DOS |
| `4Ch` | Exit process | `AL` = return code (`0` = success) | Does not return | — | — | Preferred exit for `.EXE` and `.COM` |

### File, Directory & Vector Services

| `AH` | Function | Inputs | Returns (`CF=0`) | Returns (`CF=1`) |
| :--- | :--- | :--- | :--- | :--- |
| `0Eh` | Select default drive | `DL` (`0`=A, `1`=B, `2`=C...) | `AL` = highest drive count | — |
| `19h` | Get default drive | — | `AL` (`0`=A, `1`=B, `2`=C...) | — |
| `25h` | Set interrupt vector | `AL`=int#, `DS:DX`=ISR | — | — |
| `35h` | Get interrupt vector | `AL`=int# | `ES:BX`=current ISR | — |
| `39h` | Make directory | `DS:DX`→ASCIIZ path | `AX` destroyed | `AX`=error (`03h`, `05h`) |
| `3Ah` | Remove directory | `DS:DX`→ASCIIZ path (must be empty) | `AX` destroyed | `AX`=error (`03h`, `05h`, `10h`) |
| `3Bh` | Set current directory | `DS:DX`→ASCIIZ path (max 64B) | `AX` destroyed | `AX`=error (`03h`) — **buggy in emu8086** |
| `3Ch` | Create / **truncate** file | `CX`=attr (`0`=normal, `1`=RO, `2`=hidden, `4`=sys, `16`=archive), `DS:DX`→ASCIIZ | `AX`=handle (R/W) | `AX`=error (`03h`, `04h`, `05h`) |
| `3Dh` | Open existing file | `AL`=mode (`0`=R, `1`=W, `2`=R/W), `DS:DX`→ASCIIZ | `AX`=handle (pos=0) | `AX`=error (`01h`,`02h`,`03h`,`04h`,`05h`,`0Ch`) |
| `3Eh` | Close file | `BX`=handle | `AX` destroyed | `AX`=error (`06h`) |
| `3Fh` | Read file | `BX`=handle, `CX`=max bytes, `DS:DX`→buf | `AX`=bytes read (`0`=EOF) | `AX`=error (`05h`, `06h`) |
| `40h` | Write file | `BX`=handle, `CX`=bytes (`0`=truncate/extend to pos), `DS:DX`→data | `AX`=bytes written | `AX`=error (`05h`, `06h`) |
| `41h` | Delete file | `DS:DX`→ASCIIZ (no wildcards) | `AX` destroyed | `AX`=error (`02h`, `03h`, `05h`) |
| `42h` | Seek (LSEEK) | `AL`=origin (`0`=start, `1`=cur, `2`=EOF), `BX`=handle, `CX:DX`=signed 32-bit offset | `DX:AX`=new byte pos | `AX`=error (`01h`, `06h`) |
| `47h` | Get current directory | `DL` (`0`=default, `1`=A:...), `DS:SI`→64B buf | ASCIIZ path (no drive or leading `\`) | `AX`=error (`0Fh`) |
| `56h` | Rename / move file | `DS:DX`→old ASCIIZ, `ES:DI`→new ASCIIZ | — | `AX`=error (`02h`,`03h`,`05h`,`11h`) |

> **Pre-defined DOS handles**: `0` = STDIN, `1` = STDOUT, `2` = STDERR. Never close them by accident (e.g., passing an uninitialized `HANDLE DW 0` to `AH=3Eh`!).

### Common DOS Error Codes (`AX` when `CF=1`)

| Code | Meaning |
| :--- | :--- |
| `01h` | Invalid function number |
| `02h` | File not found |
| `03h` | Path not found |
| `04h` | Too many open files (no handle available) |
| `05h` | Access denied |
| `06h` | Invalid handle |
| `0Ch` | Invalid access code |
| `0Fh` | Invalid drive |
| `10h` | Cannot remove current directory |
| `11h` | Not same device (rename across drives) |

---

## Mouse Driver — `INT 33h`

| `AX` | Function | Returns |
| :--- | :--- | :--- |
| `0000h` | Initialize mouse (hides cursor) | `AX=FFFFh` success (`BX`=button count); `AX=0` failed |
| `0001h` | Show mouse cursor | — |
| `0002h` | Hide mouse cursor | — |
| `0003h` | Get position & buttons | `BX`: bit 0 = left, bit 1 = right; `CX`=X, `DX`=Y (in 320×200 mode, `CX` is doubled: 0..639) |
