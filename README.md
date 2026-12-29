# SIGMA — Typing Speed System (CSE341)

An 8086 Assembly Language typing speed test and analytics system built for **CSE341 (Microprocessors)** and designed to run in **emu8086**.

## Features & Team Breakdown

This project is divided among **3 team members**, with **2 features per member**:

| Member | Module Files | Features |
| :--- | :--- | :--- |
| **Member 1** *(Dhrubojyoti Saha / 24101279)* | `src/word_gen.inc`<br>`src/quotes.inc` | **1. Random Word Generation & Test Mode Selection** — Reads predefined words from `WORDS.TXT` and generates randomized tests by word count or time limit (timed tests stop automatically after 15, 30 or 60 seconds).<br>**2. Quote-Based Typing Challenge** — Reads predefined quotes from `QUOTES.TXT` and selects random quotes for sentence typing practice. |
| **Member 2** *(Tasnim Ramjan / 24141016)* | `src/typing.inc`<br>`src/metrics.inc` | **3. Real-Time Typing & Error Detection** — Compares typed input against target text, detecting incorrect, missing, and extra characters with live green/red feedback, and ends timed tests when the limit is reached.<br>**4. Typing Performance Measurement & Analysis** — Computes WPM, accuracy %, correct/incorrect character counts, and completion time. |
| **Member 3** *(Afri Anjum Tutul / 24101416)* | `src/history.inc`<br>`src/leader.inc` | **5. Personal Best, Typing History & Progress Tracking** — Saves past attempts to `HISTORY.TXT`, tracks personal bests, and renders a text-based progress graph.<br>**6. Leaderboard & User Ranking System** — Ranks users in descending order by a combined speed-and-accuracy score stored in `LEADER.TXT`. |

**Shared feature — User accounts** (`src/auth.inc`): sign up, log in and log out. History and personal bests are kept per user, and the leaderboard ranks each user's best score. Passwords are stored in `USERS.TXT` as a simple hash, which is not strong security, so don't reuse a real password.

## Project Structure

```text
CSE341_Project/
├── README.md
├── project.md              # Original feature specification
├── .gitignore
├── src/
│   ├── main.asm            # Main entry point & menu loop
│   ├── shared_data.inc     # Shared data segment definitions & buffers
│   ├── auth.inc            # Shared: Sign up, log in & log out
│   ├── word_gen.inc        # Feature 1: Random words & test modes
│   ├── quotes.inc          # Feature 2: Quote-based typing challenge
│   ├── typing.inc          # Feature 3: Real-time typing & error detection
│   ├── metrics.inc         # Feature 4: WPM, accuracy & performance stats
│   ├── history.inc         # Feature 5: Personal best, history & ASCII graph
│   └── leader.inc          # Feature 6: Sorting & leaderboard display
└── data/
    ├── WORDS.TXT           # Predefined word bank (DOS 8.3 filename)
    ├── QUOTES.TXT          # Predefined quotes (DOS 8.3 filename)
    ├── USERS.TXT           # User accounts (username + password hash)
    ├── HISTORY.TXT         # Stored typing session history
    └── LEADER.TXT          # Stored leaderboard scores
```

## Running in emu8086

1. Copy the files from `data/` (`WORDS.TXT`, `QUOTES.TXT`, `USERS.TXT`, `HISTORY.TXT`, `LEADER.TXT`) into your emu8086 virtual C drive directory (typically `C:\emu8086\vdrive\C\`).
2. Open `src/main.asm` in **emu8086**.
3. Click **Emulate** (or **Compile**) and run the program.

> **Note on emu8086 includes:** Keep all `.inc` files in the same `src/` folder as `main.asm` so emu8086 resolves `INCLUDE` directives without path issues.

## Git Workflow & Team Rules

> **New to Git/GitHub?** Just ask your AI coding agent in plain English (for example: *"I'm Member 1, start my branch"*, *"sync with main"*, or *"commit, push, and help me open a PR"*). [AGENTS.md](AGENTS.md) instructs the agent to follow [CONTRIBUTING.md](CONTRIBUTING.md) step by step for you.

Every team member **must** enable the shared Git hooks once after cloning so team rules and `DEVLOG.md` logging are enforced on every commit:

```bash
git config core.hooksPath .githooks
```

See [CONTRIBUTING.md](CONTRIBUTING.md) for the full sync workflow, module ownership, and emu8086 label-prefix conventions, and log every change in [DEVLOG.md](DEVLOG.md).

Quick workflow:
1. Sync with `main` and create a feature branch:
   ```bash
   git checkout main && git pull origin main
   git checkout -b m1/word-gen
   ```
2. Work inside your assigned `.inc` module(s) and add an entry to `DEVLOG.md`.
3. Commit, push, and open a Pull Request to `main`:
   ```bash
   git add .
   git commit -m "Implement random word generation"
   git push -u origin m1/word-gen
   ```
