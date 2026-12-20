---
description: Mandatory team sync, emu8086 modularity, and DEVLOG rules for SIGMA (CSE341)
---

# SIGMA Project Rules (Always Enforced)

Whenever you make changes to this repository on behalf of any team member, you MUST follow all rules below:

1. **Mandatory Development Log (`DEVLOG.md`)**:
   - Every time any file under `src/` or `data/` is created, edited, or deleted, you MUST prepend a new dated entry to `DEVLOG.md` following the exact template in `DEVLOG.md`.
   - Explicitly document any changes to `src/shared_data.inc` or `src/main.asm` under **Shared Interface Changes**.

2. **Branch & Sync Discipline**:
   - Never commit feature work directly to `main`. Check the current branch (`git branch --show-current`) before committing and remind/switch to a feature branch (`<member>/<feature>`) if on `main`.
   - Before starting new feature work, check `git status` and `DEVLOG.md` so you are aware of the latest shared interface changes from teammates.

3. **Strict Module Ownership**:
   - Member 1: `src/word_gen.inc` (`WG_` prefix), `src/quotes.inc` (`QT_` prefix), `data/WORDS.TXT`, `data/QUOTES.TXT`
   - Member 2: `src/typing.inc` (`TP_` prefix), `src/metrics.inc` (`MT_` prefix)
   - Member 3: `src/history.inc` (`HS_` prefix), `src/leader.inc` (`LD_` prefix), `data/HISTORY.TXT`, `data/LEADER.TXT`
   - Do not modify another member's `.inc` module unless explicitly asked. Keep edits to `src/main.asm` and `src/shared_data.inc` minimal and additive.

4. **emu8086 Assembly Standards**:
   - Prefix every internal label and helper `PROC` with the module's two-letter prefix (`WG_`, `QT_`, `TP_`, `MT_`, `HS_`, `LD_`) to prevent label collisions across `INCLUDE` files.
   - Do not place `.DATA` / `.CODE` segment switches inside `src/*.inc` code modules; put all data variables and strings in `src/shared_data.inc`.
   - Preserve modified registers (`PUSH`/`POP`) inside every `PROC` unless explicitly documented as a return register.
   - Keep all files in `data/` strictly DOS 8.3 compliant (uppercase, `<= 8` char name, `<= 3` char extension).
   - Never commit emu8086 build outputs (`*.exe`, `*.com`, `*.lst`, `*.symbol`, `*.debug`, `*.bin`, `*.obj`).
