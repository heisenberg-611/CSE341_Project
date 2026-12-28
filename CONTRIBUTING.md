# Team Rules & Contribution Guide — SIGMA (CSE341)

To keep all 3 team members neatly in sync and avoid merge conflicts or emu8086 assembly collisions, every contributor must follow these rules on every change.

> **New to Git or GitHub?** You don't need to memorize Git commands — ask your AI coding agent in plain English and it will follow this guide for you (enforced automatically via [AGENTS.md](AGENTS.md)). Example prompts:
> - *"I'm Member 2. Set up the repo and start my branch for the typing engine."*
> - *"Sync my branch with the latest main."*
> - *"Update DEVLOG, commit my changes, push, and help me open a PR."*

## 1. One-Time Local Setup (Required for Every Member)

After cloning the repository, enable the shared Git hooks so rules are checked automatically before every commit:

```bash
git config core.hooksPath .githooks
```

## 2. Staying in Sync (Branching & Pulling)

- **Never commit directly to `main`.** Always work on a feature branch named `<member>/<feature>` (e.g., `m1/word-gen`, `m2/typing-engine`, `m3/leaderboard`).
- **Sync before you start coding and before opening a PR:**
  ```bash
  git checkout main
  git pull origin main
  git checkout -b <member>/<feature>   # or: git checkout <your-branch> && git merge main
  ```
- **Merge via Pull Request only.** Keep PRs focused on one feature or fix so teammates can review cleanly.

## 3. Strict Module Ownership

| Member | Owned Files | Label Prefix |
| :--- | :--- | :--- |
| **Member 1** | `src/word_gen.inc`, `src/quotes.inc`, `data/WORDS.TXT`, `data/QUOTES.TXT` | `WG_`, `QT_` |
| **Member 2** | `src/typing.inc`, `src/metrics.inc` | `TP_`, `MT_` |
| **Member 3** | `src/history.inc`, `src/leader.inc`, `data/HISTORY.TXT`, `data/LEADER.TXT` | `HS_`, `LD_` |
| **Shared** (coordinate first) | `src/auth.inc`, `data/USERS.TXT` | `AU_` |

- **Do not edit another member's `.inc` file** without coordinating first.
- **Shared files (`src/main.asm`, `src/shared_data.inc`)**: Keep edits minimal and additive. Announce any new shared variables or changed procedure signatures in `DEVLOG.md` under **Shared Interface Changes**.

## 4. emu8086 Assembly Hygiene

Because emu8086 includes all `.inc` files into a single assembly unit:

1. **Prefix all internal labels and helper `PROC`s** with your module prefix (`WG_`, `QT_`, `TP_`, `MT_`, `HS_`, `LD_`, or `AU_` for shared accounts) so two modules never define the same label name.
2. **Preserve registers**: Save and restore any registers your `PROC` modifies (`PUSH AX / BX / CX / DX / SI / DI` ... `POP` in reverse order) unless a register is explicitly documented as a return value.
3. **Keep `.DATA` definitions in `src/shared_data.inc`**: Do not reopen `.DATA` inside `.inc` code modules (emu8086's assembler is strict about segment switching).
4. **Use DOS 8.3 filenames** (max 8 chars + 3 char ext, e.g., `WORDS.TXT`) for all files in `data/`.
5. **Never commit build artifacts** (`*.exe`, `*.com`, `*.lst`, `*.symbol`, `*.debug`, `*.bin`).

## 5. Mandatory Development Log (`DEVLOG.md`)

- **Every change to `src/` or `data/` MUST add an entry at the top of `DEVLOG.md`** using the template inside `DEVLOG.md`.
- Entries must record: date & time (`YYYY-MM-DD HH:MM`), member name, branch, modified module(s), concise summary, any shared interface changes, and whether it was tested in emu8086.

## 6. Automated Enforcement

These rules are automatically enforced at two checkpoints:
1. **Locally on every commit** via `.githooks/pre-commit`:
   - Blocks direct commits to `main`.
   - Blocks commits touching `src/` or `data/` if `DEVLOG.md` is not updated.
   - Blocks committing emu8086 build artifacts.
   - Detects duplicate `PROC` names across `src/`.
2. **On GitHub on every Pull Request** via `.github/workflows/ci.yml`, running the same checks so no unlogged or conflicting change can be merged into `main`.
