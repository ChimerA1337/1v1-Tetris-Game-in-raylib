# SPEC.md — Living Requirements: 1v1 Tetris (raylib)

## AI meta-instructions
- This file is the source of truth for what the project must do. Read it before changing code.
- Every requirement has a stable ID (`W-01`, `W-02`, …). Never reuse or delete an ID; mark a replaced requirement as `superseded by W-xx` instead.
- When a requirement is added, changed, or removed, append an entry to the **End-of-session update log** at the bottom of this file.
- New code must respect the architecture in `README.md`: networking, data transformation, state management, and UI are distinct layers.
- Tests must follow the test split in W-03 and cover the categories in W-04.
- The project must always compile (W-01) and be memory-leak free (W-02); verify before finishing any change.

## Requirements

### Build & quality gates
- **W-01** — The code compiles on Linux via both `build.bash` (gcc) and CMake, and CI builds it.
- **W-02** — No memory leaks: every `create*` has a matching `free*`, and a full session (start → play → quit) is valgrind-clean.
- **W-03** — Built-in tests exist, split by layer: **70% unit tests on model logic, 20% data layer, 10% UI**. Implemented in `tests/` (test_model/test_data/test_ui + runner), run via `bash test.bash` or `ctest` (`tetorisu_tests` target).
- **W-04** — Tests cover all of these categories: calculations & rules, parsing & mapping, state changes, edge cases, async & cancellation, UI for a given state, user flows, lifecycle.
- **W-05** — The code is organized so a colleague can read it without asking questions: concerns are separated (networking / data transformation / state management / UI are distinct layers), naming is deliberate, abstractions earn their place, and the architecture is visible from `README.md` + this SPEC before opening an IDE.

### Model — game rules
- **W-06** — 10×24 board (20 playable rows + 4 tinted spawn-buffer rows on top, `BUFFER_ROWS`) with the 7 tetrominoes and a 7-bag randomizer.
- **W-07** — Hold piece, ghost piece, and a 5-piece next queue.
- **W-08** — SRS (Super Rotation System) rotation with the guideline wall-kick tables for JLSTZ and I pieces, DAS auto-shift, soft drop and hard drop. Action text popups left of the board ("t-spin", "double", "triple", "tetorisu", combined "t-spin triple") that fade in/out.
- **W-09** — Line clears including 4-line "Tetris", combo counter, and scoring.
- **W-10** — Death when a locked piece has any block in the 4 buffer rows; a game-over popup resets the board with a new random seed on click/Enter. Pause support.

### Model — multiplayer rules
- **W-11** — 1v1 mode sends garbage lines to the opponent based on clears; opponent board is visible.

### Data layer
- **W-12** — Settings (resolution, frame rate, key bindings, colors) are persisted to `data/settings.txt` and loaded at startup.
- **W-13** — Settings parsing falls back to defaults on missing or corrupt files (parsing & mapping edge cases). Implemented: `loadSettings` seeds defaults before parsing; the settings menu can edit every key in `data/settings.txt`.

### Networking
- **W-14** — ENet-based host/lobby with one reliable and one unreliable channel; state sync between the two players. *Superseded by W-19/W-20 (lockstep protocol).*
- **W-15** — Disconnects and timeouts are handled gracefully (async & cancellation cases): on disconnect during a match, the remaining player returns to the online menu without crashing.
- **W-19** — Host-authoritative lockstep networking: one clear host, all other players are clients. Only discrete input events (`MSG_INPUT`, unreliable channel) are sent per action — never full board copies per action. The host owns the shared RNG seed (`MSG_START`, reliable channel) so both sides simulate deterministically.
- **W-20** — Two-tier state sync: (a) `MSG_STATE` on the unreliable channel every tick (~60 Hz) carrying live opponent state (active mino cells, ghost cells, preview types, hold); (b) `MSG_SNAPSHOT` on the reliable channel every ~1s (60 ticks) carrying the compact board (per-cell occupied flag + color), pending garbage lines, and an FNV-1a checksum for desync detection/resync.

### UI / controller
- **W-16** — Menus: main, online, lobby, settings, gaming, multiplayer; the UI always reflects the current state.
- **W-17** — User flows work end to end: start game → play → pause → quit; host → lobby → match → disconnect (user flows & lifecycle).

### Edge cases (explicitly tested)
- **W-18** — Hold on the very first piece, rotation at board walls/floor, garbage insertion onto a nearly full board, hard drop locking instantly.

### Single-player bot & in-game stats
- **W-21** — "Play Solo" opens a solo submenu with "Just me" (plain single player, one centered board, no second board drawn), "Vs AI" (LLM bot), and "Vs Bot" (built-in heuristic bot, no LLM). Vs AI / Vs Bot give the bot its own board to the right and shift the player's board left of center so neither stats panel nor the preview column overlaps a board (`startVsAiGame`/`stopVsAiGame` in `src/model/bot.c`); the bot plays one move per second on its own `GameState`. The heuristic bot (`heuristicBotTick`) searches all 4 rotations × all columns by simulating hard drops and scores boards with Dellacherie's six features (landing height, lines cleared, row/column transitions, holes, well sums — the classic feature-based design behind zztoj/zetris-style bots; Cold Clear extends this idea with deeper search). The LLM bot uses the Mistral API via curl when `MISTRAL_API_KEY` is set, otherwise falls back to the heuristic. Clears on either side send garbage lines to the other board; when the bot dies, "BOT DIED - YOU WIN" shows and click/Enter restarts both boards. *Supersedes the session-8 behavior where the bot fought over the player's board.*
- **W-24** — Layout safety: on entering a game screen, `checkLayoutOverlaps` (new `src/view/layout.c`) collects every UI element rect (boards, hold, preview boxes, stats panels, timer, back button), logs any overlapping pair to stdout, and `drawLayoutOutlines` draws magenta outlines over all elements for 3 s. The vs-mode layout reserves room for both stats panels and the preview column; "Just me" draws only the centered player board.
- **W-22** — TETR.IO-style stats panel drawn left of each board, below the action-text popups: TIME, PPS (pieces per second, 2 decimals), PIECES, LINES, SENT (lines sent), COMBO. In Vs AI the bot's board gets a real "BOT" panel; in networked multiplayer the opponent panel shows placeholders (remote stats are not synced).
- **W-23** — Top-center game timer counting elapsed match time as `MM:SS`; accumulates only while a game is running and the player is alive, resets on new game/death reset.

## End-of-session update log
| Date | Session | Changes |
|---|---|---|
| (initial) | project setup | SPEC.md created with W-01 … W-18 after MVC restructure (branch `vibe/mvc-restructure-b01a11`, PR #1) |
| (session 2) | networking redesign | W-14 superseded by W-19/W-20: lockstep input protocol (MSG_START/MSG_INPUT/MSG_SNAPSHOT, reliable + unreliable channels); `src/net/` refactored to compact throttled snapshots with checksums instead of per-action board/preview/hold copies; W-15 disconnect now returns to online menu |
| (session 3) | settings menu + net fixes | Settings menu rebuilt as a table-driven editor for all 38 keys in settings.txt (numeric edit inline, key rebind via existing bind listener); fixed saveSettings writing BoardEdgeColor into GarbageColor keys; loadSettings now seeds defaults first (W-13); MSG_STATE added for 60 Hz live opponent state (W-20) |
| (session 4) | settings menu UX | Settings menu now sectioned (Display/Board/Colors/Gameplay/Controls) and scrollable (mouse wheel); PreviewMinoCount removed from the menu (model still supports it); colors edited via RGB R-G plane + B slider picker modal; keybinds shown as key names (GetKeyName); MSG_STATE sending is now time-based (60 Hz regardless of FrameRate) and FrameRate applies live via SetTargetFPS each frame |
| (session 5) | death + colors | Board is 24 rows with 4 tinted buffer rows (TopRowsColor setting, new in settings.txt); locking a piece into the buffer sets dead and shows a game-over popup that resets with a new seed on click/Enter (W-06/W-10); settings.txt colors reset to a pleasant palette; UI font loads at 64px with bilinear filter after InitWindow |
| (session 7) | SRS + action text | rotation.c now uses guideline SRS wall-kick tables (JLSTZ + I) instead of ad-hoc offsets; successful rotations set pendingSpinType and show "<piece>-spin"; clearLines combines into "t-spin tetorisu" etc.; action text drawn left of the board with fade in/out; 2 new tests (282 checks, 0 failed) |
| (session 6) | tests + board layout | Added tests/ suite (37 checks: model 7, data 3, UI 1) wired into CMake (tetorisu_tests + ctest) and test.bash — closes W-03/W-04; ASan caught and fixed two real bugs (ghost bounds read past board, preview off-by-one); board offset +150px (StartX=350), buffer tint re-applied after every line clear/garbage insert, separator bar under the 4 buffer rows |
| (session 8) | solo bot + stats + timer | New W-21/W-22/W-23: Solo menu forces BotEnabled on for a 1 piece/sec LLM-bot game; GameState tracks elapsedTime/piecesPlaced/linesCleared/linesSent (incremented in commitMinoToBoard/clearLines, reset in resetGame); new src/view/stats.c draws a TETR.IO-style stats panel left of each board under the action text (opponent panel shows placeholders in multiplayer) plus a top-center MM:SS timer; 1 new model test (301 checks, 0 failed); gcc + CMake builds clean |
| (session 9) | real vs-AI + solo submenu | Solo button now opens a solo submenu (Just me / Vs AI); Vs AI runs the bot on its own GameState/board to the right while the player's board is centered (new setBoardStartX in board.c, startVsAiGame/stopVsAiGame in bot.c), with garbage exchanged both ways on clears; offline heuristic fallback in botTick when MISTRAL_API_KEY is unset; PPS shown with 2 decimals; fixed latent crash: createGameState now NULLs bags/mino/ghostMino before any resetGame/freeGameState; 1 new model test (309 checks, 0 failed); gcc + CMake builds clean |
| (session 10) | heuristic bot + vs-bot option + UI fixes | W-21 gains a third solo option "Vs Bot" backed by a real heuristic bot (heuristicBotTick: rotation × column placement search scored Dellacherie-style, botMode dispatch via botTickAuto, 1 piece/sec); bot can rotate again; fixed preview/hold boxes staying at the old StartX after the board is centered (new layoutPreviewCol/layoutHold, re-applied on mode entry/exit); stats panels and win text now share the loaded UI font (Font passed into drawStatsPanel); win (bot dead) now restarts both boards on click/Enter; 1 new model test (312 checks, 0 failed); gcc + CMake builds clean |
| (session 11) | layout safety + bot correctness | New W-24: src/view/layout.c overlap checker runs on entering game screens (logs overlapping element pairs, draws magenta outlines for 3 s); vs-mode layout shifts the player board left with reserved room for stats panels + preview (bot stats no longer overlap the player board); "Just me" draws a single centered board (no right board/preview/hold); fixed root causes of bots stacking right: occ grid was declared [24][10] but indexed [x][y] (out-of-bounds scramble, now [10][24]), pieceCells never advanced mino->rotation so simulated rotations were degenerate, and stale Mino* was used after rotateRight in both bot paths; heuristic evaluation upgraded to Dellacherie's six weighted features (landing height, lines, row/col transitions, holes, well sums); 4 new bot/layout tests (330 checks, 0 failed, stable across runs); gcc + CMake builds clean |
