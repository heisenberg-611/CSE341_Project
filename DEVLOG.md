# Development Log — SIGMA (CSE341)

Every change to `src/` or `data/` **must** include an entry here before committing or opening a Pull Request.
Add new entries at the **top** under `## Entries` so the latest updates are always visible first.

## Entry Template

```markdown
### YYYY-MM-DD HH:MM — <Member Name> (`<branch-name>`)
- **Module(s):** `src/<file>.inc`
- **Summary:** Brief description of what was added, changed, or fixed.
- **Shared Interface Changes:** None (or list new variables in `shared_data.inc` / calls in `main.asm`)
- **Tested in emu8086:** Yes / Pending
```

---

## Entries

### 2026-12-29 18:05 — Member 1 (`main`, uncommitted)
- **Module(s):** `data/WORDS.TXT`, `data/QUOTES.TXT`
- **Summary:** Updated `data/WORDS.TXT` with 120 unique, demo-safe Gen-Z and internet meme words and `data/QUOTES.TXT` with 25 fun Gen-Z / CSE341 assembly meme quotes (pure printable ASCII, CRLF) for the Word Typing Test and Quote Challenge.
- **Shared Interface Changes:** None.
- **Tested in emu8086:** Pending

### 2026-12-29 15:42 — Member 1 (`m1/time-limit`)
- **Module(s):** `src/typing.inc`, `src/quotes.inc`, `src/shared_data.inc`
- **Summary:** Time Limit mode is now enforced. Previously `WG_TIME_LIMIT` only chose the word count and typing never stopped. `RUN_TYPING_SESSION` now ends by itself 15 / 30 / 60 seconds after the first keystroke (`TP_NEXT_KEY`, `TP_TIME_UP`), shows the limit on screen (`TP_DRAW_LIMIT`), and waits for `[Enter]` after `Time is up!`. Target text not reached in time is not counted as missing. Untimed tests still use the blocking `INT 16h/00h`; timed tests poll `INT 16h/01h` only after the timer starts. `LOAD_RANDOM_QUOTE` clears `WG_TIME_LIMIT` so quotes stay untimed.
- **Shared Interface Changes:** `src/shared_data.inc`: added `TP_MSG_LIMIT_1`, `TP_MSG_LIMIT_2`, `TP_MSG_TIMEUP`; removed the unused `STUB_*` strings. `typing.inc` now reads `WG_TIME_LIMIT`, and `TARGET_LEN` is reduced to `TYPED_LEN` when time runs out. No changes to `src/main.asm`. Note for Member 2: this edits `src/typing.inc`.
- **Tested in emu8086:** Yes

### 2026-12-28 18:42 — Member 1 (`m1/feature-2-quotes`)
- **Module(s):** `data/USERS.TXT`, `data/HISTORY.TXT`, `data/LEADER.TXT`
- **Summary:** Added sample user account (`Dhrubo`) and initial session record (`6 WPM, 98% accuracy`) generated from emu8086 testing to `data/USERS.TXT`, `data/HISTORY.TXT`, and `data/LEADER.TXT`.
- **Shared Interface Changes:** None.
- **Tested in emu8086:** Yes

### 2026-12-28 18:41 — Member 1 (`m1/feature-2-quotes`)
- **Module(s):** `src/metrics.inc`
- **Summary:** Calibrated `MT_DRAW_RATING` for emu8086's 16-byte keyboard buffer and software emulation speed: switched from `LAST_ACC / 2 + min(LAST_WPM, 50)` to `(LAST_ACC * 7) / 10 + min(LAST_WPM, 15) * 2` (70% accuracy, 30% speed capped at 15 WPM) so 100% accuracy runs in emu8086 earn Advanced (5–9 WPM) or Pro Typist (10+ WPM) instead of Beginner.
- **Shared Interface Changes:** None.
- **Tested in emu8086:** Pending

### 2026-12-28 18:17 — Member 1 (`m1/feature-2-quotes`)
- **Module(s):** `src/quotes.inc`, `src/shared_data.inc`, `src/main.asm`, `data/QUOTES.TXT`
- **Summary:** Implemented Feature 2 (`LOAD_RANDOM_QUOTE` — Quote-Based Typing Challenge) using O(1) random-seek sampling: opens `C:\QUOTES.TXT` once, queries file size via DOS LSEEK (`AH=42h, AL=02h`), seeks to a random byte offset (`AH=42h, AL=00h`), reads a 384-byte chunk (`AH=3Fh`), aligns to the next line boundary (wrapping to offset 0 near EOF), skips comments/blank lines, trims trailing spaces, and copies the quote into `TARGET_TEXT` (`<= 255` chars). Avoids back-to-back repeats, supports `[R]` reroll / `[Esc]` cancel / `[Any key]` start, and expands `data/QUOTES.TXT` to 25 quotes.
- **Shared Interface Changes:** Added `QT_`-prefixed constants, state variables, 384-byte `QT_CHUNK_BUF`, and UI strings in `src/shared_data.inc`. Added a `TARGET_LEN == 0` guard under `DO_QUOTE_TEST` in `src/main.asm` so cancelling or missing `QUOTES.TXT` returns directly to `MENU_LOOP`.
- **Tested in emu8086:** Pending

### 2026-12-28 18:11 — Member 1 (`m1/feature-1-word-gen`)
- **Module(s):** `src/word_gen.inc`, `src/shared_data.inc`
- **Summary:** Optimized Feature 1 (`GENERATE_WORD_TEST`) from O(file size) full-file word parsing to O(K) direct random-seek sampling: opens `C:\WORDS.TXT` once, queries file size via DOS LSEEK (`AH=42h, AL=02h`), and for each requested word seeks to a random byte offset (`AH=42h, AL=00h`), reads only a 64-byte chunk (`AH=3Fh`), aligns to the next line boundary (wrapping to offset 0 near EOF), and copies the word directly into `TARGET_TEXT`. Cuts emulated instructions by >15x and reduces `.DATA` usage by ~2.5 KB.
- **Shared Interface Changes:** Replaced `WG_FILE_BUF` (2048B), `WG_WORD_OFF` (320B), and `WG_WORD_LEN` (160B) in `src/shared_data.inc` with `WG_CHUNK_BUF` (64B) and seek/pick state variables (`WG_FILE_SIZE`, `WG_SEEK_POS`, `WG_CHUNK_LEN`, `WG_LAST_OFF`, `WG_CUR_OFF`, `WG_PICK_OFF`, `WG_PICK_LEN`).
- **Tested in emu8086:** Pending

### 2026-12-28 17:52 — Member 1 (`m1/feature-1-word-gen`)
- **Module(s):** `src/word_gen.inc`, `src/shared_data.inc`, `src/main.asm`, `data/WORDS.TXT`
- **Summary:** Implemented Feature 1 (`GENERATE_WORD_TEST` — Random Word Generation and Test Mode Selection). Added Word Count mode (5 / 10 / 20 / 30 words) and Time Limit mode (15s / 30s / 60s), DOS file reader (`3Dh`/`3Fh`/`3Eh`) for `C:\WORDS.TXT` with comment/whitespace-tolerant word indexing (up to 160 words / 2048 bytes), a pure-8086 16-bit xorshift PRNG seeded from DOS time + BIOS ticks + run salt (with no consecutive word repeats), safe 255-char assembly into `TARGET_TEXT`/`TARGET_LEN`, and expanded `data/WORDS.TXT` to 120 words.
- **Shared Interface Changes:** Added `WG_`-prefixed constants, state variables (`WG_TEST_MODE`, `WG_WORD_GOAL`, `WG_TIME_LIMIT`, `WG_GEN_COUNT`), buffers (`WG_FILE_BUF`, `WG_WORD_OFF`, `WG_WORD_LEN`), and UI strings to `src/shared_data.inc`. Added a 2-line `TARGET_LEN == 0` guard under `DO_WORD_TEST` in `src/main.asm` so choosing Back to Main Menu or hitting a missing-file error returns directly to `MENU_LOOP`.
- **Tested in emu8086:** Pending

### 2026-12-28 — Member 2 (`shared/user-accounts`)
- **Module(s):** `src/metrics.inc`, `src/shared_data.inc`
- **Summary:** `Performance Rating` now uses accuracy and speed instead of speed alone, which gave `Keep Practicing` to every session under 20 WPM. Points = `LAST_ACC / 2 + min(LAST_WPM, 50)`: 90+ Pro Typist, 75+ Advanced, 60+ Intermediate, 40+ Beginner, otherwise Keep Practicing.
- **Shared Interface Changes:** `MT_MSG_R_FAST` text changed from `Fast` to `Advanced`.
- **Tested in emu8086:** Yes

### 2026-12-28 — Shared Feature (`shared/user-accounts`)
- **Module(s):** `src/auth.inc` (new), `src/history.inc`, `src/leader.inc`, `src/main.asm`, `src/shared_data.inc`, `data/USERS.TXT` (new), `data/HISTORY.TXT`
- **Summary:** Added user sign up, log in and log out, required before the main menu. Passwords are masked while typing and stored as a 32-bit FNV-1a hash salted with the username (not strong cryptography). History is now per user: `HISTORY.TXT` lines are `USERNAME,WPM,ACCURACY`, and personal best, averages and the graph only count the logged-in user (old `WPM,ACCURACY` lines are ignored). The leaderboard is now filled automatically: a session that beats the user's best score is appended to `LEADER.TXT`, each user is ranked once by their best record, and the logged-in user's row is marked with `>`. Sessions where nothing was typed are no longer saved.
- **Shared Interface Changes:** `src/main.asm`: login gate before the menu, `5. Log Out`, Exit moved to `6`, calls to `AUTH_MENU`, `LOGOUT_USER`, `PRINT_CUR_USER` and `UPDATE_LEADERBOARD`, and `INCLUDE 'auth.inc'`. `src/shared_data.inc`: added `CUR_USER`, `CUR_USER_LEN`, `FILE_USERS`, `AU_*` data, `HS_CUR_NAME`, `HS_CUR_NLEN`, `HS_MSG_USER`, `LD_ME_SLOT`, `LD_LINE_BUF` and `LD_MSG_*` strings; `HS_LINE_BUF` grew from 16 to 32 bytes. Shared helpers: `AU_NAMES_EQUAL`, `AU_APPEND_LINE`; `leader.inc` now also uses `HS_FMT_UINT_BUF`.
- **Tested in emu8086:** Yes

### 2026-12-28 — Member 2 (`m2/fix-timer-borrow`)
- **Module(s):** `src/typing.inc`
- **Summary:** Fixed borrow handling in `TP_CALC_ELAPSED`: `XOR DI, DI` between `SUB` and `JNS` cleared the sign flag, so centisecond/second/minute borrows never ran (e.g. a 9.20 s session was reported as 10.99 s, lowering WPM). Replaced the three occurrences with `MOV DI, 0`, which leaves flags unchanged. Small backward clock jumps now also reach the existing guard and clamp to `0` instead of `65535s`.
- **Shared Interface Changes:** None
- **Tested in emu8086:** Pending

### 2026-12-28 — Member 1 (`m1/fix-emu8086-include-crlf`)
- **Module(s):** `src/main.asm`, `.gitattributes`
- **Summary:** Moved `INCLUDE 'shared_data.inc'` in `src/main.asm` to column 1 (removed 4 leading spaces) and added `.gitattributes` to enforce Windows `CRLF` line endings on `*.asm`, `*.inc`, and `data/*.TXT` (while keeping `.githooks/*` and `*.sh` as `LF`) so emu8086 reliably parses included files across macOS and Windows.
- **Shared Interface Changes:** Removed leading indentation on `INCLUDE 'shared_data.inc'` in `src/main.asm` (no variable or procedure signature changes).
- **Tested in emu8086:** Pending

### 2026-12-27 — Member 3 (`main`, uncommitted — requested explicitly)
- **Module(s):** `src/leader.inc`, `src/shared_data.inc`
- **Summary:** Implemented Feature 6 (`SHOW_LEADERBOARD`). Streams `C:\LEADER.TXT` in 512-byte chunks via a byte-by-byte parser (`LD_FEED_BYTE`: handles `#` comments, blank lines, trimmed usernames truncated to 16 chars, optional spaces, malformed lines, chunk splits, and EOF without trailing newline), computes combined score `round(WPM * ACC / 100)` using 32-bit `DX:AX` (`LD_CALC_SCORE`), keeps the top 20 records even if the file has more (`LD_FIND_MIN_SLOT`), sorts descending via Bubble Sort over 1-byte index array `LD_ORDER` (tie-break: WPM, then ACC), and renders an 80x25 Top-10 leaderboard with Gold/White/Cyan top-3 highlights, color-coded accuracy, and mini 12-char score bars.
- **Shared Interface Changes:** Added `LD_`-prefixed constants, state variables, buffers, parallel user arrays (`LD_NAMES`, `LD_NAME_LEN`, `LD_WPM_ARR`, `LD_ACC_ARR`, `LD_SCORE_ARR`, `LD_ORDER`), and UI strings in `src/shared_data.inc`. No changes to `src/main.asm` or existing shared procedures.
- **Tested in emu8086:** Pending

### 2026-12-27 — Member 3 (`main`, uncommitted — requested explicitly)
- **Module(s):** `src/history.inc`, `src/shared_data.inc`
- **Summary:** Implemented Feature 5 (`SAVE_HISTORY` and `SHOW_HISTORY_AND_GRAPH`). `SAVE_HISTORY` safely appends `LAST_WPM,LAST_ACC\r\n` to `HISTORY.TXT` (open `3Dh` first, create `3Ch` only if `AX=02h`, positive `AL=0` seek to check trailing newline, skips cancelled/empty sessions). `SHOW_HISTORY_AND_GRAPH` streams `HISTORY.TXT` in 512-byte chunks via a byte-by-byte parser (handles `#` comments, blank lines, lines split across chunks, missing trailing newline, clamps WPM `0..999` & ACC `0..100`), computes 32-bit-safe averages and all-time personal best (tie-break by accuracy), and renders an 80x25 summary + 40-column scaled ASCII progress bar graph of the last 10 attempts using native BIOS `INT 10h`.
- **Shared Interface Changes:** Prefixed `FILE_WORDS`, `FILE_QUOTES`, `FILE_HISTORY`, and `FILE_LEADER` with `C:\` so emu8086 maps them to `emu8086\vdrive\C\` (matching `README.md`); added `HS_`-prefixed constants, state variables, buffers, recent-10 arrays, and UI strings in `src/shared_data.inc`. No changes to `src/main.asm` or existing shared procedures.
- **Tested in emu8086:** Pending

### 2026-12-27 — Member 2 (`main`, uncommitted — move to a feature branch before committing)
- **Module(s):** `src/typing.inc`, `src/metrics.inc`, `src/shared_data.inc`
- **Summary:** Fixed three post-session stats issues: (1) added cumulative mistake tracking (`MISTAKE_CNT`, `FIXED_CNT`) recorded on every wrong/extra keystroke so mistakes fixed with `[BkSp]` remain visible under `Corrected (Fixed)`, count toward `Total Errors`, and lower `Typing Accuracy`; (2) changed the completion message so `Good job!!!` (bright green) appears **only** when accuracy is `100%` with zero errors (including zero fixed mistakes) and exact target length; (3) stopped the timer at the very start of `TP_HANDLE_ENTER` (before flush/recount), guarded backward clock jitter in `TP_CALC_ELAPSED` to clamp to `0` instead of `65535s`, and simplified `MT_CALC_WPM` to pure 8086 `(chars * 12) / ELAPSED_SEC` (rounded, with `< 1s` zero-divide guard and `999` clamp).
- **Shared Interface Changes:** Added `MISTAKE_CNT`, `FIXED_CNT`, `MT_MSG_FIXED`, `MT_MSG_PERFECT`, and `MT_MSG_NICE` in `src/shared_data.inc`. No changes to `src/main.asm` or existing shared symbols.
- **Tested in emu8086:** Pending

### 2026-12-27 — Member 2 (`m2/faculty-typing-updates`)
- **Module(s):** `src/typing.inc`, `src/shared_data.inc`
- **Summary:** Updated Feature 3 per faculty feedback and emu8086 testing: (1) set `TP_REFRESH_STEP EQU 1` so typed letters appear immediately in real time (keeping the configurable constant so it can be raised to 5/6 later if needed) and eliminated invisible buffered chars that made the first `[BkSp]` press appear to do nothing; `[BkSp]` flushes immediately and erases right-to-left (`TP_DISP_LEN-1` down to `TYPED_LEN`) so the very first press removes the last visible letter; (2) removed all coloring from `TARGET_TEXT` (plain light gray only) and applied green/red coloring solely to `Your Input:` via `TP_GET_CHAR_ATTR` (with red background for wrong spaces and extra chars so they remain visible); (3) removed real-time status counters, ticking clock, and live feedback messages during typing so statistics are calculated once at session end and shown in `src/metrics.inc` (`ANALYZE_PERFORMANCE`). Added explanatory comments throughout.
- **Shared Interface Changes:** Added `TP_REFRESH_STEP`, `TP_REFRESH_CNT`, `TP_DISP_LEN`, `TP_DIRTY_FROM`, `TP_MSG_HDR_SIM`, `TP_MSG_HELP_SIM`, and `TP_MSG_INFO_SIM` in `src/shared_data.inc`. No changes to `src/main.asm` or existing shared symbols.
- **Tested in emu8086:** Pending

### 2026-12-23 — Member 2 (`m2/typing-and-metrics`)
- **Module(s):** `src/typing.inc`, `src/shared_data.inc`
- **Summary:** Fixed invisible `Your Input:` row in emu8086 by removing parenthesized `EQU` arithmetic (`ADD DH, (TP_INPUT_ROW - TP_TARGET_ROW)` in `TP_DRAW_PAIR_CELLS`, plus `EQU` math in `TP_HIGHLIGHT_MISSING`/`TP_MOVE_INPUT_CURSOR`), computing `row_off` explicitly with `ADD DH, TP_TARGET_ROW` / `ADD DH, TP_INPUT_ROW`. Cut mismatch feedback from 11 BIOS `INT 10H` calls to 1 via `TP_FB_BUF`, enabled underline cursor (`INT 10H/01H`), and added `INT 16H/01H` keyboard-burst coalescing so emu8086's 16-byte keyboard buffer (`0/16`) drains immediately without falling behind.
- **Shared Interface Changes:** Added `TP_PEND_STAT`, `TP_PEND_FB`, `TP_PEND_EXP`, `TP_PEND_GOT`, and `TP_FB_BUF` (76 bytes) in `src/shared_data.inc`. No changes to `src/main.asm` or existing shared symbols.
- **Tested in emu8086:** Pending (retest needed after input-row & burst-coalescing fix)

### 2026-12-23 — Member 2 (`m2/typing-and-metrics`)
- **Module(s):** `src/typing.inc`, `src/metrics.inc`, `src/shared_data.inc`
- **Summary:** Replaced all direct `0B800H` VRAM writes in Features 3 & 4 with native BIOS `INT 10H` services (`AH=02H`, `AH=09H`, `AH=13H` with `AL=00H`) so typed letters are immediately visible and fast inside emu8086's Screen window without relying on raw RAM refresh. Also verified exact string lengths and kept `INT 16H/00H` blocking wait and feedback caching (`TP_FB_LEN`, `TP_FB_STATE`).
- **Shared Interface Changes:** Added `TP_NUM_BUF` (3 bytes) and `MT_NUM_BUF` (5 bytes) in `src/shared_data.inc`. No changes to `src/main.asm` or existing shared symbols.
- **Tested in emu8086:** Yes (target text & feedback visible; screenshot revealed invisible `Your Input:` row and 0/16 buffer lag on mistakes — fixed above)

### 2026-12-23 — Member 2 (`m2/typing-and-metrics`)
- **Module(s):** `src/typing.inc`, `src/metrics.inc`, `src/shared_data.inc`
- **Summary:** Fixed severe emu8086 input lag in Feature 3 (and sped up Feature 4 rendering) by switching `TP_MAIN_LOOP` from busy-polling `INT 16H/01H` + `INT 21H/2CH` to blocking `INT 16H/00H`, replacing per-cell `TP_CLEAR_ROW`/`TP_PUT_CELL` loops with `REP STOSW` and `LODSB`/`STOSW`, caching feedback row length/state (`TP_FB_LEN`, `TP_FB_STATE`) so unchanged `OK!` messages and full-row clears are skipped, updating only changed status counters per keystroke, and batching target/input pair cell writes in `TP_DRAW_PAIR_CELLS`.
- **Shared Interface Changes:** Added `TP_FB_LEN` and `TP_FB_STATE` in `src/shared_data.inc`. No changes to `src/main.asm` or existing shared symbols.
- **Tested in emu8086:** Yes (loaded faster, but direct `0B800H` writes were slow/invisible on keypress in emu8086; replaced above)

### 2026-12-23 — Member 2 (`m2/typing-and-metrics`)
- **Module(s):** `src/typing.inc`, `src/metrics.inc`, `src/shared_data.inc`
- **Summary:** Implemented Feature 3 (real-time typing session with color-coded VGA text VRAM feedback, backspace correction, incorrect/missing/extra character detection, live ticking timer via `INT 21H/2CH`, and built-in sample fallback when `TARGET_LEN == 0`) and Feature 4 (rounded Raw/Net WPM, accuracy percentage, ASCII accuracy bar, detailed character breakdown, elapsed time formatting, performance rating tier, and feedback tip).
- **Shared Interface Changes:** Added `WRONG_CNT`, `MISS_CNT`, `EXTRA_CNT`, `ELAPSED_CS`, `RAW_WPM`, plus `TP_`- and `MT_`-prefixed constants, state variables, and UI strings to `src/shared_data.inc`. No changes to `src/main.asm` or existing shared symbols.
- **Tested in emu8086:** Yes (found severe per-keystroke lag in emu8086; fixed above)

### 2026-12-21 — Project Setup (`main`)
- **Module(s):** `CONTRIBUTING.md`, `AGENTS.md`, `DEVLOG.md`, `.githooks/pre-commit`, `.github/workflows/ci.yml`, `.github/pull_request_template.md`
- **Summary:** Added team sync rules, module ownership boundaries, emu8086 naming conventions, mandatory development log enforcement via Git pre-commit hook and GitHub Actions CI, and AI agent rules in `AGENTS.md`.
- **Shared Interface Changes:** None.
- **Tested in emu8086:** N/A (workflow & repo setup)

### 2026-12-21 — Project Setup (`main`)
- **Module(s):** `src/main.asm`, `src/shared_data.inc`, `src/word_gen.inc`, `src/quotes.inc`, `src/typing.inc`, `src/metrics.inc`, `src/history.inc`, `src/leader.inc`, `data/*.TXT`
- **Summary:** Initialized repository scaffold for SIGMA Typing Speed System with 6 modular `.inc` stubs (3 members x 2 features), starter DOS 8.3 data files, `.gitignore`, and `README.md`.
- **Shared Interface Changes:** Defined initial shared buffers (`TARGET_TEXT`, `TYPED_TEXT`, `CORRECT_CNT`, `ERROR_CNT`, `ELAPSED_SEC`, `LAST_WPM`, `LAST_ACC`) and file names in `src/shared_data.inc`.
- **Tested in emu8086:** Pending
