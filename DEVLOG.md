# Development Log — SIGMA (CSE341)

Every change to `src/` or `data/` **must** include an entry here before committing or opening a Pull Request.
Add new entries at the **top** under `## Entries` so the latest updates are always visible first.

## Entry Template

```markdown
### YYYY-MM-DD — <Member Name> (`<branch-name>`)
- **Module(s):** `src/<file>.inc`
- **Summary:** Brief description of what was added, changed, or fixed.
- **Shared Interface Changes:** None (or list new variables in `shared_data.inc` / calls in `main.asm`)
- **Tested in emu8086:** Yes / Pending
```

---

## Entries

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
