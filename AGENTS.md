---
description: Mandatory team sync, emu8086 modularity, and DEVLOG rules for SIGMA (CSE341)
---

# SIGMA Project Rules (Always Enforced)

Whenever you make changes to this repository on behalf of any team member, you MUST follow all rules below:

1. **Mandatory Development Log (`DEVLOG.md`)**:
   - Every time any file under `src/` or `data/` is created, edited, or deleted, you MUST prepend a new dated and timestamped (`YYYY-MM-DD HH:MM`) entry to `DEVLOG.md` following the exact template in `DEVLOG.md`.
   - Explicitly document any changes to `src/shared_data.inc` or `src/main.asm` under **Shared Interface Changes**.

2. **Branch & Sync Discipline**:
   - Never commit feature work directly to `main`. Check the current branch (`git branch --show-current`) before committing and remind/switch to a feature branch (`<member>/<feature>`) if on `main`.
   - Before starting new feature work, check `git status` and `DEVLOG.md` so you are aware of the latest shared interface changes from teammates.

3. **Strict Module Ownership**:
   - Member 1: `src/word_gen.inc` (`WG_` prefix), `src/quotes.inc` (`QT_` prefix), `data/WORDS.TXT`, `data/QUOTES.TXT`
   - Member 2: `src/typing.inc` (`TP_` prefix), `src/metrics.inc` (`MT_` prefix)
   - Member 3: `src/history.inc` (`HS_` prefix), `src/leader.inc` (`LD_` prefix), `data/HISTORY.TXT`, `data/LEADER.TXT`
   - Shared: `src/auth.inc` (`AU_` prefix), `data/USERS.TXT`
   - Do not modify another member's `.inc` module unless explicitly asked. Keep edits to `src/main.asm` and `src/shared_data.inc` minimal and additive.

4. **emu8086 Assembly Standards**:
   - Prefix every internal label and helper `PROC` with the module's two-letter prefix (`WG_`, `QT_`, `TP_`, `MT_`, `HS_`, `LD_`, `AU_`) to prevent label collisions across `INCLUDE` files.
   - Do not place `.DATA` / `.CODE` segment switches inside `src/*.inc` code modules; put all data variables and strings in `src/shared_data.inc`.
   - Preserve modified registers (`PUSH`/`POP`) inside every `PROC` unless explicitly documented as a return register.
   - Keep all files in `data/` strictly DOS 8.3 compliant (uppercase, `<= 8` char name, `<= 3` char extension).
   - Never commit emu8086 build outputs (`*.exe`, `*.com`, `*.lst`, `*.symbol`, `*.debug`, `*.bin`, `*.obj`).

5. **Guided GitHub Contributing Workflow (`CONTRIBUTING.md`)**:
   - Treat `CONTRIBUTING.md` as the source of truth for contributing to this repository.
   - Whenever a contributor asks in plain language to start a feature, sync with `main`, save/commit work, push changes, contribute, or open a Pull Request (even without mentioning Git terms or commands), read `CONTRIBUTING.md` and `DEVLOG.md` and carry out the workflow step by step, explaining actions in simple, beginner-friendly language:
     1. **One-time setup**: Check `git config --get core.hooksPath`; if it is not `.githooks`, set it with `git config core.hooksPath .githooks`.
     2. **Check status & sync**: Run `git status` and `git branch --show-current`. Protect any uncommitted changes before switching branches or pulling `origin/main` (never discard user work). Sync with `origin/main` when starting new work and before opening a PR.
     3. **Branch safely**: Never commit contributor work directly to `main`. If currently on `main`, confirm the contributor's member role (`m1`, `m2`, or `m3`) and feature name if unknown, then create or switch to `<member>/<feature>`.
     4. **Verify ownership & rules**: Confirm edited files match the member's ownership table in `CONTRIBUTING.md` (ask before modifying another member's `.inc` file). Verify module prefixes, no `.DATA` switches in `.inc` files, register preservation, DOS 8.3 filenames in `data/`, no duplicate `PROC` names across `src/`, and no build artifacts staged (`*.exe`, `*.com`, `*.bin`, `*.lst`, `*.symbol`, `*.debug`, `*.obj`, `*.map`).
     5. **Update `DEVLOG.md`**: Whenever any file under `src/` or `data/` changes, prepend a new entry using the template in `DEVLOG.md`. Ask the user for their name/member and emu8086 test status if unknown — never invent names or mark untested work as tested.
     6. **Stage & commit**: Stage only the intended files (never blindly stage build outputs or unrelated edits), write a clear commit message, and verify the commit passes `.githooks/pre-commit`. Never bypass hooks with `--no-verify` or `ALLOW_MAIN=1` for contributor work.
     7. **Push & open a PR**: Push only when the user asks to push, contribute, or open a PR. Use `git push -u origin <branch>`. Never force-push, rewrite history, delete branches, or merge/push directly to `main` without explicit confirmation. If `gh` CLI is installed and authenticated, open the PR using `.github/pull_request_template.md`; otherwise, give the user the compare/PR URL (`<origin-repo-url>/compare/main...<branch>?expand=1`, derived from `git remote get-url origin`) along with a ready-to-paste PR title and body filled out from `.github/pull_request_template.md`.
   - If a hook fails or a merge conflict occurs, explain the problem in plain language and help fix it safely rather than bypassing checks.
