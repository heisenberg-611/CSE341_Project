; ============================================================================
; shared_data.inc - Shared strings, file names, and buffers (.DATA segment)
; ============================================================================

; --- UI Messages ---
MSG_BANNER  DB 0DH, 0AH, '========================================', 0DH, 0AH
            DB '      SIGMA - Typing Speed System       ', 0DH, 0AH
            DB '========================================', 0DH, 0AH, '$'

MSG_MENU    DB 0DH, 0AH, '1. Word Typing Test (Word Count / Timed)'
            DB 0DH, 0AH, '2. Quote-Based Typing Challenge'
            DB 0DH, 0AH, '3. Personal Best, History & Progress Graph'
            DB 0DH, 0AH, '4. Leaderboard & User Rankings'
            DB 0DH, 0AH, '5. Log Out'
            DB 0DH, 0AH, '6. Exit'
            DB 0DH, 0AH, 'Select an option (1-6): $'

MSG_INVALID DB 0DH, 0AH, 'Invalid choice. Please try again.', 0DH, 0AH, '$'
MSG_EXIT    DB 0DH, 0AH, 'Thank you for using SIGMA. Goodbye!', 0DH, 0AH, '$'

; --- DOS 8.3 Filenames (place in emu8086\vdrive\C\) ---
FILE_WORDS   DB 'C:\WORDS.TXT', 0
FILE_QUOTES  DB 'C:\QUOTES.TXT', 0
FILE_HISTORY DB 'C:\HISTORY.TXT', 0
FILE_LEADER  DB 'C:\LEADER.TXT', 0
FILE_USERS   DB 'C:\USERS.TXT', 0

; --- Current User (set by auth.inc; read by history.inc and leader.inc) ---
CUR_USER     DB 16 DUP(0)    ; Logged-in username (letters, digits, underscore)
CUR_USER_LEN DW 0            ; Length of CUR_USER (0 = nobody logged in)

; --- User Accounts (auth.inc) Constants, State & Strings ---
AU_NAME_MIN     EQU 3
AU_NAME_MAX     EQU 16       ; Must match the size of CUR_USER
AU_PASS_MIN     EQU 4
AU_PASS_MAX     EQU 16
AU_LINE_MAX     EQU 32       ; Longest valid line is 16 + 1 + 8 = 25 characters
AU_BUF_SIZE     EQU 256

AU_NAME_BUF     DB 16 DUP(0) ; Username being entered
AU_NAME_LEN     DW 0
AU_PASS_BUF     DB 16 DUP(0) ; Password being entered (wiped after use)
AU_PASS_LEN     DW 0
AU_CONF_BUF     DB 16 DUP(0) ; Password confirmation (wiped after use)
AU_HASH_STR     DB 8 DUP('0'); Hash of the entered password (hex)
AU_FOUND_HASH   DB 8 DUP('0'); Hash stored in USERS.TXT (hex)
AU_FOUND        DB 0         ; 1 once the username was found in USERS.TXT
AU_TAIL         DB 0         ; Last byte of the file being appended to
AU_FILE_HDL     DW 0
AU_LINE_LEN     DW 0
AU_LINE_BUF     DB 32 DUP(0)
AU_READ_BUF     DB 256 DUP(0)

AU_CRLF_STR     DB 0DH, 0AH, '$'
AU_MSG_MENU     DB 0DH, 0AH, '1. Log In'
                DB 0DH, 0AH, '2. Sign Up'
                DB 0DH, 0AH, '3. Exit'
                DB 0DH, 0AH, 'Select an option (1-3): $'
AU_MSG_LOGIN_HDR  DB 0DH, 0AH, 0DH, 0AH, '--- LOG IN ---  [Enter] Confirm  [Esc] Cancel$'
AU_MSG_SIGNUP_HDR DB 0DH, 0AH, 0DH, 0AH, '--- SIGN UP ---  [Enter] Confirm  [Esc] Cancel'
                DB 0DH, 0AH, 'Username: 3-16 letters, digits or _ (start with a letter)'
                DB 0DH, 0AH, 'Password: 4-16 characters, no spaces$'
AU_MSG_NAME     DB 0DH, 0AH, 'Username: $'
AU_MSG_PASS     DB 0DH, 0AH, 'Password: $'
AU_MSG_NEW_PASS DB 0DH, 0AH, 'New password: $'
AU_MSG_CONFIRM  DB 0DH, 0AH, 'Confirm password: $'
AU_MSG_AS       DB 0DH, 0AH, 'Logged in as: $'
AU_MSG_LOGIN_OK DB 0DH, 0AH, 'Login successful.', 0DH, 0AH, '$'
AU_MSG_SIGNUP_OK DB 0DH, 0AH, 'Account created. You are now logged in.', 0DH, 0AH, '$'
AU_MSG_LOGOUT   DB 'You have been logged out.', 0DH, 0AH, '$'
AU_MSG_CANCEL   DB 0DH, 0AH, 'Cancelled.', 0DH, 0AH, '$'
AU_MSG_BAD_LOGIN DB 0DH, 0AH, 'Incorrect username or password.', 0DH, 0AH, '$'
AU_MSG_BAD_NAME DB 0DH, 0AH, 'Invalid username: use 3-16 characters and start with a letter.', 0DH, 0AH, '$'
AU_MSG_TAKEN    DB 0DH, 0AH, 'That username is already taken.', 0DH, 0AH, '$'
AU_MSG_SHORT_PASS DB 0DH, 0AH, 'Password must be at least 4 characters.', 0DH, 0AH, '$'
AU_MSG_MISMATCH DB 0DH, 0AH, 'Passwords do not match.', 0DH, 0AH, '$'
AU_MSG_IO_ERR   DB 0DH, 0AH, 'Error: Could not access C:\USERS.TXT.', 0DH, 0AH, '$'

; --- Shared Buffers & Session Metrics ---
TARGET_TEXT  DB 256 DUP(0)   ; Generated words or selected quote
TARGET_LEN   DW 0            ; Length of TARGET_TEXT

TYPED_TEXT   DB 256 DUP(0)   ; User's typed characters
TYPED_LEN    DW 0            ; Length of TYPED_TEXT

CORRECT_CNT  DW 0            ; Number of correct characters
ERROR_CNT    DW 0            ; Number of incorrect/missing/extra characters
ELAPSED_SEC  DW 0            ; Completion time in seconds
LAST_WPM     DW 0            ; Calculated Words Per Minute
LAST_ACC     DW 0            ; Calculated Accuracy (0-100)

; --- Stub Placeholder Messages (replace as features are implemented) ---
STUB_WORD_GEN DB 0DH, 0AH, '[TODO] Feature 1: Random Word Generation & Mode Selection', 0DH, 0AH, '$'
STUB_QUOTES   DB 0DH, 0AH, '[TODO] Feature 2: Quote-Based Typing Challenge', 0DH, 0AH, '$'
STUB_TYPING   DB 0DH, 0AH, '[TODO] Feature 3: Real-Time Typing & Error Detection', 0DH, 0AH, '$'
STUB_METRICS  DB 0DH, 0AH, '[TODO] Feature 4: Typing Performance Measurement & Analysis', 0DH, 0AH, '$'
STUB_HISTORY  DB 0DH, 0AH, '[TODO] Feature 5: Personal Best, History & Progress Graph', 0DH, 0AH, '$'
STUB_LEADER   DB 0DH, 0AH, '[TODO] Feature 6: Leaderboard & User Ranking System', 0DH, 0AH, '$'

; --- Detailed Session Breakdown (Member 2 - Features 3 & 4) ---
WRONG_CNT    DW 0            ; Incorrect (substituted) characters in final text
MISS_CNT     DW 0            ; Missing (untyped target) characters
EXTRA_CNT    DW 0            ; Extra characters typed beyond TARGET_LEN
ELAPSED_CS   DW 0            ; Sub-second remainder in centiseconds (0-99)
RAW_WPM      DW 0            ; Gross Words Per Minute (all typed chars)
MISTAKE_CNT  DW 0            ; Total wrong/extra keystrokes ever typed (incl. fixed)
FIXED_CNT    DW 0            ; Wrong/extra keystrokes fixed with Backspace

; --- Feature 3 (typing.inc) Constants, State & Strings ---
TP_MAX_LEN      EQU 255
TP_LINE_WIDTH   EQU 76
TP_MARGIN_COL   EQU 2
TP_TARGET_ROW   EQU 4
TP_INPUT_ROW    EQU 10
TP_STATUS_ROW   EQU 16
TP_FEEDBACK_ROW EQU 17

TP_ATTR_HEADER  EQU 1FH      ; White on Blue
TP_ATTR_DIM     EQU 08H      ; Dark Gray
TP_ATTR_NORMAL  EQU 07H      ; Light Gray
TP_ATTR_CYAN    EQU 0BH      ; Light Cyan
TP_ATTR_GOOD    EQU 0AH      ; Light Green
TP_ATTR_WARN    EQU 0EH      ; Yellow
TP_ATTR_BAD     EQU 0CH      ; Light Red
TP_ATTR_ERR_BG  EQU 4FH      ; White on Red (wrong char)
TP_ATTR_EXT_BG  EQU 4EH      ; Yellow on Red (extra char)
TP_ATTR_MISS_BG EQU 6FH      ; White on Brown (missing char)

TP_STARTED      DB 0         ; 1 once first keystroke starts timer
TP_START_HR     DB 0
TP_START_MIN    DB 0
TP_START_SEC    DB 0
TP_START_CS     DB 0
TP_LAST_SEC     DB 0FFH      ; Last displayed second (prevents redundant redraw)
TP_ABORTED      DB 0         ; 1 if user pressed Esc to cancel
TP_FB_LEN       DW 0         ; Length of text currently shown on feedback row
TP_FB_STATE     DB 0         ; Cached feedback state (0=dynamic, 1=OK, 2=Extra, 3=BkSp, 4=Full, 5=End)
TP_PEND_STAT    DB 0         ; Last changed stat for coalesced redraw (0=Typed, 1=OK, 2=Wrong, 3=Extra)
TP_PEND_FB      DB 0         ; Pending feedback mode (1..5=static, 6=mismatch)
TP_PEND_EXP     DB 0         ; Expected char for pending mismatch message
TP_PEND_GOT     DB 0         ; Typed char for pending mismatch message
TP_FB_BUF       DB 76 DUP(' ')
TP_NUM_BUF      DB 3 DUP('0')
MT_NUM_BUF      DB 5 DUP('0')

TP_SAMPLE_TEXT  DB 'The quick brown fox jumps over the lazy dog.'
TP_SAMPLE_LEN   EQU 44

TP_MSG_HDR      DB 'SIGMA - REAL-TIME TYPING SESSION$'
TP_MSG_HELP     DB 'Type the text below.  [BkSp] Correct   [Enter] Finish   [Esc] Cancel$'
TP_MSG_TGT_LBL  DB 'Target Text:$'
TP_MSG_IN_LBL   DB 'Your Input:$'
TP_MSG_NO_TGT   DB 0DH, 0AH, 'No target text loaded yet (Features 1 & 2 pending).'
                DB 0DH, 0AH, 'Press [S] for a sample typing test, or any other key for menu: $'
TP_MSG_READY    DB 'Ready - timer starts on your first keystroke.$'
TP_MSG_OK       DB 'OK!$'
TP_MSG_EXP      DB 'Mistake! Expected ', 27H, '$'
TP_MSG_GOT      DB 27H, ', got ', 27H, '$'
TP_MSG_ENDQ     DB 27H, '$'
TP_MSG_SPC_TOK  DB '<SPC>$'
TP_MSG_EXTRA    DB 'Extra character! Press [Enter] to finish or [BkSp] to remove.$'
TP_MSG_BKSP     DB 'Character removed.$'
TP_MSG_END_HIT  DB 'Reached end of text! Press [Enter] to finish.$'
TP_MSG_FULL     DB 'Buffer limit (255 chars) reached! Press [Enter] to finish.$'
TP_MSG_DONE     DB 'Session complete! Press any key to view performance analysis...$'
TP_MSG_CANCEL   DB 'Session cancelled. Press any key to continue...$'
TP_MSG_S_TYPED  DB 'Typed:$'
TP_MSG_S_OK     DB 'OK:$'
TP_MSG_S_WRONG  DB 'Wrong:$'
TP_MSG_S_EXTRA  DB 'Extra:$'
TP_MSG_S_MISS   DB 'Miss:$'
TP_MSG_S_TIME   DB 'Time:$'

; --- Batched Refresh & Simplified UI (Faculty Feedback Updates) ---
TP_REFRESH_STEP EQU 1        ; 1 = real-time update per keystroke (change to 5/6 to batch)
TP_REFRESH_CNT  DB 0         ; Pending input count since last screen refresh (0..TP_REFRESH_STEP)
TP_DISP_LEN     DW 0         ; Number of input chars currently displayed on screen
TP_DIRTY_FROM   DW 0         ; Lowest char index modified since last screen refresh
TP_MSG_HDR_SIM  DB 'SIGMA - TYPING SESSION$'
TP_MSG_HELP_SIM DB '[BkSp] Correct  [Enter] Finish  [Esc] Cancel  (Real-time input)$'
TP_MSG_INFO_SIM DB 'Timer starts on first keystroke. Stats are shown after you press [Enter].$'

; --- Feature 4 (metrics.inc) Constants, State & Strings ---
MT_ATTR_HEADER  EQU 1FH      ; White on Blue
MT_ATTR_BORDER  EQU 03H      ; Cyan
MT_ATTR_LABEL   EQU 07H      ; Light Gray
MT_ATTR_VALUE   EQU 0FH      ; Bright White
MT_ATTR_GOOD    EQU 0AH      ; Light Green
MT_ATTR_WARN    EQU 0EH      ; Yellow
MT_ATTR_BAD     EQU 0CH      ; Light Red
MT_ATTR_CYAN    EQU 0BH      ; Light Cyan
MT_ATTR_DIM     EQU 08H      ; Dark Gray

MT_MSG_HDR      DB 'SIGMA - PERFORMANCE ANALYSIS REPORT$'
MT_MSG_NO_DATA  DB 0DH, 0AH, 'No typing session data to analyze yet.', 0DH, 0AH, '$'
MT_MSG_RULE     DB '============================================================================$'
MT_MSG_THIN     DB '----------------------------------------------------------------------------$'
MT_MSG_SEC_CHAR DB 'CHARACTER BREAKDOWN$'
MT_MSG_SEC_PERF DB 'SPEED & ACCURACY$'
MT_MSG_TARGET   DB 'Target Length       : $'
MT_MSG_TYPED    DB 'Typed Length        : $'
MT_MSG_CORRECT  DB 'Correct Characters  : $'
MT_MSG_WRONG    DB 'Incorrect (Wrong)   : $'
MT_MSG_MISSING  DB 'Missing (Untyped)   : $'
MT_MSG_EXTRA    DB 'Extra Characters    : $'
MT_MSG_TOTALERR DB 'Total Errors        : $'
MT_MSG_TIME     DB 'Completion Time     : $'
MT_MSG_RAW_WPM  DB 'Raw WPM (all chars) : $'
MT_MSG_NET_WPM  DB 'Net WPM (accurate)  : $'
MT_MSG_ACC      DB 'Typing Accuracy     : $'
MT_MSG_RATING   DB 'Performance Rating  : $'
MT_MSG_UNIT_WPM DB ' WPM$'
MT_MSG_UNIT_PCT DB '%$'
MT_MSG_UNIT_SEC DB ' s$'
MT_MSG_UNIT_MIN DB 'm $'
MT_MSG_TIP_ACC  DB 'Tip: Focus on accuracy first to build lasting speed!$'
MT_MSG_TIP_FAST DB 'Great job! Keep practicing to maintain consistency.$'
MT_MSG_PRESS    DB 'Press any key to continue...$'
MT_MSG_R_PRO    DB 'Pro Typist$'
MT_MSG_R_FAST   DB 'Advanced$'
MT_MSG_R_INT    DB 'Intermediate$'
MT_MSG_R_BEG    DB 'Beginner$'
MT_MSG_R_PRAC   DB 'Keep Practicing$'
MT_MSG_ABORTED  DB 'Note: Session was cancelled early (Esc).$'
MT_MSG_FIXED    DB 'Corrected (Fixed)   : $'
MT_MSG_PERFECT  DB 'Good job!!!$'
MT_MSG_NICE     DB 'Nice effort! Avoid mistakes to reach 100% accuracy.$'

; --- Feature 5 (history.inc) Constants, State & Strings ---
HS_BUF_SIZE     EQU 512      ; Chunk size for streaming reads from HISTORY.TXT
HS_MAX_HIST     EQU 10       ; Number of recent attempts displayed in progress graph
HS_BAR_WIDTH    EQU 40       ; Maximum width (columns) of each WPM ASCII bar

HS_ATTR_HEADER  EQU 1FH      ; White on Blue
HS_ATTR_BORDER  EQU 03H      ; Cyan
HS_ATTR_CYAN    EQU 0BH      ; Light Cyan
HS_ATTR_LABEL   EQU 07H      ; Light Gray
HS_ATTR_VALUE   EQU 0FH      ; Bright White
HS_ATTR_GOOD    EQU 0AH      ; Light Green
HS_ATTR_WARN    EQU 0EH      ; Yellow
HS_ATTR_BAD     EQU 0CH      ; Light Red
HS_ATTR_DIM     EQU 08H      ; Dark Gray

HS_FILE_HDL     DW 0         ; Active DOS file handle (0 = closed)
HS_READ_BUF     DB 512 DUP(0)
HS_LINE_BUF     DB 32 DUP(0) ; Output buffer for "[\r\n]USERNAME,WPM,ACC\r\n" (max 28)
HS_NUM_BUF      DB 6 DUP('0')

HS_STATE        DB 0         ; Parser state: 0=SOL, 1=skip, 2=WPM, 3=ACC, 4=name
HS_CUR_NAME     DB 16 DUP(0) ; Username on the line being parsed
HS_CUR_NLEN     DW 0         ; Length of HS_CUR_NAME (0..16)
HS_HAVE_WPM     DB 0         ; 1 once at least one WPM digit seen on current line
HS_HAVE_ACC     DB 0         ; 1 once at least one ACC digit seen on current line
HS_CUR_WPM      DW 0
HS_CUR_ACC      DW 0

HS_TOTAL_CNT    DW 0         ; Current user's valid attempts found in HISTORY.TXT
HS_HIST_CNT     DW 0         ; Count stored in HS_WPM_ARR/HS_ACC_ARR (0..10)
HS_FIRST_NUM    DW 1         ; 1-based attempt number of HS_WPM_ARR[0]
HS_BEST_WPM     DW 0         ; All-time highest WPM (tie-break by accuracy)
HS_BEST_ACC     DW 0         ; Accuracy of the personal-best WPM attempt
HS_BEST_NUM     DW 0         ; 1-based attempt number of personal best
HS_LAST_WPM     DW 0         ; Most recent attempt WPM
HS_LAST_ACC     DW 0         ; Most recent attempt accuracy
HS_REC_MAX_WPM  DW 0         ; Highest WPM among the recent 10 attempts (for scaling)
HS_SCALE_MAX    DW 10        ; Safe bar-scaling denominator (min 10)
HS_SUM_WPM_LO   DW 0         ; 32-bit running sum of WPM (low word)
HS_SUM_WPM_HI   DW 0         ; 32-bit running sum of WPM (high word)
HS_SUM_ACC_LO   DW 0         ; 32-bit running sum of accuracy (low word)
HS_SUM_ACC_HI   DW 0         ; 32-bit running sum of accuracy (high word)
HS_AVG_WPM      DW 0         ; Average WPM across all attempts
HS_AVG_ACC      DW 0         ; Average accuracy across all attempts

HS_WPM_ARR      DW 10 DUP(0) ; Recent 10 WPM values (oldest -> newest)
HS_ACC_ARR      DW 10 DUP(0) ; Recent 10 accuracy values (oldest -> newest)

HS_MSG_HDR      DB 'SIGMA - TYPING HISTORY & PROGRESS TRACKER$'
HS_MSG_RULE     DB '============================================================================$'
HS_MSG_THIN     DB '----------------------------------------------------------------------------$'
HS_MSG_USER     DB 'User: $'
HS_MSG_SEC_SUM  DB 'PERSONAL BEST & SUMMARY$'
HS_MSG_TOTAL    DB 'Total Sessions : $'
HS_MSG_LATEST   DB 'Latest : $'
HS_MSG_BEST     DB 'Personal Best  : $'
HS_MSG_AVG_WPM  DB 'Average Speed  : $'
HS_MSG_AVG_ACC  DB 'Avg Acc: $'
HS_MSG_SEC_GRP  DB 'PROGRESS GRAPH - WPM OVER RECENT ATTEMPTS (LAST 10)$'
HS_MSG_NO_HIST  DB 'No typing history found yet.$'
HS_MSG_NO_HINT  DB 'Complete a Word or Quote typing test to record your first attempt.$'
HS_MSG_IO_ERR   DB 'Error: Could not read HISTORY.TXT.$'
HS_MSG_SAVED    DB 0DH, 0AH, 'Session saved to HISTORY.TXT.', 0DH, 0AH, '$'
HS_MSG_SAVE_ERR DB 0DH, 0AH, 'Warning: Could not save session to HISTORY.TXT.', 0DH, 0AH, '$'
HS_MSG_WPM_U    DB ' WPM$'
HS_MSG_BEST_TAG DB ' [BEST]$'
HS_MSG_ATT_OPEN DB '  [Attempt #$'
HS_MSG_ATT_CLS  DB ']$'
HS_MSG_PRESS    DB 'Press any key to return to menu...$'
HS_MSG_OPEN_P   DB ' ($'
HS_MSG_CLOSE_P  DB '%)$'
HS_MSG_PCT      DB '%$'
HS_MSG_BAR_SEP  DB ' | $'

; --- Feature 6 (leader.inc) Constants, State & Strings ---
LD_BUF_SIZE     EQU 512      ; Chunk size for streaming reads from LEADER.TXT
LD_MAX_USERS    EQU 20       ; Max user records buffered and sorted
LD_MAX_SHOW     EQU 10       ; Top N ranked users displayed on screen
LD_NAME_WIDTH   EQU 16       ; Max displayed characters per username
LD_BAR_WIDTH    EQU 12       ; Width of mini score bar per row

LD_ATTR_HEADER  EQU 1FH      ; White on Blue
LD_ATTR_BORDER  EQU 03H      ; Cyan
LD_ATTR_CYAN    EQU 0BH      ; Light Cyan
LD_ATTR_LABEL   EQU 07H      ; Light Gray
LD_ATTR_VALUE   EQU 0FH      ; Bright White
LD_ATTR_GOOD    EQU 0AH      ; Light Green
LD_ATTR_GOLD    EQU 0EH      ; Yellow (Rank #1)
LD_ATTR_BAD     EQU 0CH      ; Light Red
LD_ATTR_DIM     EQU 08H      ; Dark Gray

LD_FILE_HDL     DW 0         ; Active DOS file handle (0 = closed)
LD_READ_BUF     DB 512 DUP(0)

LD_STATE        DB 0         ; Parser: 0=SOL, 1=skip, 2=name, 3=WPM, 4=ACC
LD_HAVE_WPM     DB 0         ; 1 once >= 1 WPM digit seen on current line
LD_HAVE_ACC     DB 0         ; 1 once >= 1 ACC digit seen on current line
LD_CUR_NAME     DB 16 DUP(0) ; Username being parsed for current line
LD_CUR_NLEN     DB 0         ; Stored length of LD_CUR_NAME (0..16)
LD_CUR_WPM      DW 0
LD_CUR_ACC      DW 0

LD_TOTAL_CNT    DW 0         ; Times a new name was added (> 20 means the list overflowed)
LD_CNT          DW 0         ; Stored records in arrays (0..20)
LD_TOP_SCORE    DW 0         ; Highest combined score (for bar scaling)
LD_SCORE_SCALE  DW 1         ; Safe bar-scaling denominator (min 1)

LD_ME_SLOT      DW 0FFFFH    ; Current user's slot (0FFFFh = not ranked)
LD_LINE_BUF     DB 32 DUP(0) ; Output buffer for "USERNAME,WPM,ACC\r\n" (max 26)

LD_NAMES        DB 320 DUP(0); 20 slots x 16 bytes each (no STRUCT in emu8086)
LD_NAME_LEN     DB 20 DUP(0) ; Length of each stored username (1..16)
LD_WPM_ARR      DW 20 DUP(0) ; User WPM values (0..999)
LD_ACC_ARR      DW 20 DUP(0) ; User accuracy values (0..100)
LD_SCORE_ARR    DW 20 DUP(0) ; Combined score = round(WPM * ACC / 100)
LD_ORDER        DB 20 DUP(0) ; Sorted slot indices (descending rank order)

LD_MSG_HDR      DB 'SIGMA - LEADERBOARD & USER RANKINGS$'
LD_MSG_RULE     DB '============================================================================$'
LD_MSG_THIN     DB '----------------------------------------------------------------------------$'
LD_MSG_FORMULA  DB 'Score = round(WPM x ACC / 100)   |   Players Ranked: $'
LD_MSG_TOP_NOTE DB ' (top 20)$'
LD_MSG_COL_HDR  DB 'RANK  USERNAME            WPM     ACCURACY   SCORE     CHART$'
LD_MSG_NO_DATA  DB 'No leaderboard entries found yet.$'
LD_MSG_NO_HINT  DB 'Complete a typing test to get on the leaderboard.$'
LD_MSG_ME       DB '> marks your rank$'
LD_MSG_NEW_BEST DB 'New best score! Leaderboard updated.', 0DH, 0AH, '$'
LD_MSG_SAVE_ERR DB 'Warning: Could not update LEADER.TXT.', 0DH, 0AH, '$'
LD_MSG_IO_ERR   DB 'Error: Could not read C:\LEADER.TXT.$'
LD_MSG_WPM_U    DB ' WPM$'
LD_MSG_PCT      DB '%$'
LD_MSG_PTS_U    DB ' pts$'
LD_MSG_PRESS    DB 'Press any key to return to menu...$'

; --- Feature 1 (word_gen.inc) Constants, State & Strings ---
WG_CHUNK_SIZE   EQU 64       ; Bytes read per random-seek sample (fits 2+ words)
WG_MAX_WORD_LEN EQU 24       ; Max accepted length of a single word
WG_MAX_TARGET   EQU 255      ; Must match TP_MAX_LEN (TARGET_TEXT is 256 bytes)

WG_TEST_MODE    DB 0         ; 0=cancelled, 1=Word Count, 2=Time Limit
WG_WORD_GOAL    DW 10        ; Target number of words to generate
WG_TIME_LIMIT   DW 0         ; Time limit in seconds (0=untimed, 15/30/60=timed)
WG_GEN_COUNT    DW 0         ; Actual number of words placed in TARGET_TEXT

WG_FILE_HDL     DW 0         ; Active DOS file handle (0 = closed)
WG_FILE_SIZE    DW 0         ; Size of C:\WORDS.TXT in bytes (clamped <= 65535)
WG_SEEK_POS     DW 0         ; Current seek offset for random chunk read
WG_CHUNK_LEN    DW 0         ; Actual bytes read into WG_CHUNK_BUF
WG_RNG_SEED     DW 0ACE1H    ; 16-bit xorshift PRNG state (non-zero)
WG_RNG_SALT     DW 0         ; Increments each run so fast repeats still vary
WG_LAST_OFF     DW 0FFFFH    ; File offset of previous picked word (avoids repeats)
WG_CUR_OFF      DW 0         ; File offset of candidate word in current pick
WG_PICK_OFF     DW 0         ; Offset inside WG_CHUNK_BUF of picked word
WG_PICK_LEN     DW 0         ; Length of picked word (1..WG_MAX_WORD_LEN)

WG_CHUNK_BUF    DB 64 DUP(0) ; Tiny 64-byte scratch buffer for O(K) seek reads

WG_MSG_HDR      DB 0DH, 0AH, 0DH, 0AH, '========================================', 0DH, 0AH
                DB '      WORD TYPING TEST - MODE SETUP     ', 0DH, 0AH
                DB '========================================', 0DH, 0AH, '$'
WG_MSG_MODE     DB 0DH, 0AH, 'Select Test Mode:'
                DB 0DH, 0AH, '  1. Word Count Mode (choose number of words)'
                DB 0DH, 0AH, '  2. Time Limit Mode (choose duration)'
                DB 0DH, 0AH, '  3. Back to Main Menu'
                DB 0DH, 0AH, 'Choice (1-3): $'
WG_MSG_COUNT    DB 0DH, 0AH, 0DH, 0AH, 'Select Word Count:'
                DB 0DH, 0AH, '  1. 5 Words   (Quick)'
                DB 0DH, 0AH, '  2. 10 Words  (Short)'
                DB 0DH, 0AH, '  3. 20 Words  (Medium)'
                DB 0DH, 0AH, '  4. 30 Words  (Long)'
                DB 0DH, 0AH, 'Choice (1-4): $'
WG_MSG_TIME     DB 0DH, 0AH, 0DH, 0AH, 'Select Time Limit:'
                DB 0DH, 0AH, '  1. 15 Seconds (15 words)'
                DB 0DH, 0AH, '  2. 30 Seconds (25 words)'
                DB 0DH, 0AH, '  3. 60 Seconds (35 words)'
                DB 0DH, 0AH, 'Choice (1-3): $'
WG_MSG_BAD_OPT  DB 0DH, 0AH, 'Invalid choice. Please try again.', 0DH, 0AH, '$'
WG_MSG_FILE_ERR DB 0DH, 0AH, 'Error: Could not open C:\WORDS.TXT.'
                DB 0DH, 0AH, 'Copy data\WORDS.TXT to emu8086\vdrive\C\ and retry.', 0DH, 0AH, '$'
WG_MSG_EMPTY    DB 0DH, 0AH, 'Error: C:\WORDS.TXT contains no valid words.', 0DH, 0AH, '$'
WG_MSG_READY_1  DB 0DH, 0AH, 0DH, 0AH, 'Generated $'
WG_MSG_READY_2  DB ' random words ($'
WG_MSG_READY_3  DB ' chars) from C:\WORDS.TXT.$'
WG_MSG_TIMED_1  DB 0DH, 0AH, 'Mode: Time Limit ($'
WG_MSG_TIMED_2  DB ' seconds)$'
WG_MSG_WC_MODE  DB 0DH, 0AH, 'Mode: Word Count$'
WG_MSG_PRESS    DB 0DH, 0AH, 'Press any key to start typing...$'
WG_MSG_ERR_WAIT DB 'Press any key to return to menu...$'

; --- Feature 2 (quotes.inc) Constants, State & Strings ---
QT_BUF_SIZE     EQU 384      ; Bytes read per random-seek sample (fits 2+ quotes)
QT_MAX_LEN      EQU 255      ; Must match TP_MAX_LEN (TARGET_TEXT is 256 bytes)

QT_FILE_HDL     DW 0         ; Active DOS file handle (0 = closed)
QT_FILE_SIZE    DW 0         ; Size of C:\QUOTES.TXT in bytes (clamped <= 65535)
QT_SEEK_POS     DW 0         ; Current seek offset for random chunk read
QT_CHUNK_LEN    DW 0         ; Actual bytes read into QT_CHUNK_BUF
QT_RNG_SEED     DW 5A3CH     ; 16-bit xorshift PRNG state (non-zero)
QT_RNG_SALT     DW 0         ; Increments each run so consecutive quotes vary
QT_LAST_OFF     DW 0FFFFH    ; File offset of previous quote (avoids repeats)
QT_CUR_OFF      DW 0         ; File offset of currently picked quote

QT_CHUNK_BUF    DB 384 DUP(0); Scratch buffer for O(1) random-seek quote reads

QT_MSG_HDR      DB 0DH, 0AH, 0DH, 0AH, '========================================', 0DH, 0AH
                DB '      QUOTE-BASED TYPING CHALLENGE      ', 0DH, 0AH
                DB '========================================', 0DH, 0AH, '$'
QT_MSG_FILE_ERR DB 0DH, 0AH, 'Error: Could not open C:\QUOTES.TXT.'
                DB 0DH, 0AH, 'Copy data\QUOTES.TXT to emu8086\vdrive\C\ and retry.', 0DH, 0AH, '$'
QT_MSG_EMPTY    DB 0DH, 0AH, 'Error: C:\QUOTES.TXT contains no valid quotes.', 0DH, 0AH, '$'
QT_MSG_READY_1  DB 0DH, 0AH, 'Random quote loaded ($'
QT_MSG_READY_2  DB ' chars) from C:\QUOTES.TXT.$'
QT_MSG_PROMPT   DB 0DH, 0AH, '[Any key] Start   [R] New Quote   [Esc] Main Menu$'
QT_MSG_ERR_WAIT DB 'Press any key to return to menu...$'
