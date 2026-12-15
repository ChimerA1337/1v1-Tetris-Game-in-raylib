# tetorisu — Game Design Document

## 1. Document control

| Field | Value |
|---|---|
| Title | tetorisu — Game Design Document |
| Version | 0.1-draft |
| Date | 2026-12-15 |
| Author | Tetorisu: Designer (standing agent on Orchestator's team) |
| Status | Draft for review (Tim) |
| Source of truth | `README.md`, `SPEC.md` on `wip/spec-wasm-first` (go-forward wasm-first spec, HR-1…HR-10; W-01…W-74 preserved in git history), `src/`, `data/`, and `PersonalWebsite/tetorisu/SPEC.md` + `PersonalWebsite/tetorisu/out/` (shipped web bundle) |

This document describes what the game **actually does today**. Anything not yet implemented is explicitly marked **(planned)**.

## 2. Executive summary

- **One-liner:** a competitive 1v1 Tetris duel — guideline SRS rules, garbage-line combat, playable characters with abilities, and a juiced post-process look — playable in the browser and on the desktop.
- **Elevator pitch:** drop pieces, clear lines, send garbage, and out-stack your opponent. Pick a character (Jiawei can undo a misdrop; Lisa bends the randomizer), duel a tunable heuristic bot or a friend online, and do it all from a browser tab at https://timsergelstam.dev/tetorisu.
- **Genre:** versus puzzle / stacker (Tetris guideline-style).
- **Platforms:** browser / WebAssembly **primary** — a hard requirement (HR-1/HR-2 of the go-forward spec): emscripten + raylib `PLATFORM_WEB` build embedded at timsergelstam.dev/tetorisu and playable today; native desktop **secondary** (Linux / Windows / macOS release zips via GitHub Actions — "keep working if free, never gate a web change").
- **Target audience:** competitive Tetris players (tetr.io-style rules, combos, t-spins, garbage) and casual browser players who join via a 4-letter room code.
- **Unique selling points:**
  1. Browser-playable wasm build with serverless WebRTC multiplayer (trystero-torrent rooms, 4-letter codes) — no install, no account.
  2. Characters with real abilities (Undo, Zen Zone, 8-bag, board reset) on top of strict guideline rules (SRS + wall kicks + 180° rotation, t-spin detection, finesse tracking).
  3. Everything is tunable: bot evaluation weights, colors, keybinds, graphics presets — with a **live playable preview board inside the settings menu**.
  4. Presentation: two-pass bloom, particles, screen shake, procedurally generated SFX (no external assets).

## 3. Core gameplay loop (minute-to-minute)

1. Open the game → main menu → pick **Play Solo**, **Multiplayer**, **Create** (bot/character editor), or **Settings**.
2. Pick a mode (solo "Just me" / "Vs Bot", or online host/join) → pick a character → a **3-2-1 countdown** (vs-bot and online only) with beeps and a "go".
3. Play: move/rotate the falling piece, hold it, soft/hard drop. Locked pieces that clear lines **queue garbage** on the opponent; the garbage lands after a 5 s timer (warning line + alarm in the last second). Clearing lines **cancels** your own pending garbage.
4. Watch the opponent's board (right side): their active piece, ghost, hold and next pieces are streamed live; their stack is synced via snapshots.
5. Win when the opponent tops out (their locked piece or garbage enters the 4 buffer rows). Lose when yours does → game-over popup → click/Enter restarts with a fresh seed and a new countdown.

## 4. Game modes

| Mode | How it works today |
|---|---|
| **Solo — "Just me"** | One centered board, starts instantly (no countdown), no opponent board drawn. Death = game-over popup, click/Enter restarts with a new seed. |
| **Solo — "Vs Bot"** | Opens the bot config menu (every evaluation weight, lookahead 0–10, PPS 0.1–20, hold toggle, character-style stats), then character select, then a 3-2-1 countdown. The bot plays on its own `GameState`/board to the right; the player's board shifts left. Clears on either side send garbage to the other (t-spins send 2×). Bot death → "YOU WIN" popup; click/Enter resets both boards with a new countdown. |
| **Online 1v1 — native (ENet)** | Online menu: enter username, **Host** or **Join** by IP. Host lands in a lobby and presses Start → `MSG_START` carries the shared RNG seed to the client → both sides enter the match with a countdown. Character select happens before start. Disconnect/timeout → remaining player returns to the online menu (no mid-match reconnect). |
| **Online 1v1 — browser (wasm)** | Host creates a **4-letter room code** (trystero-torrent WebRTC, appId `tetorisu-v1`, room `tetorisu-<CODE>`, code shown big with copy-to-clipboard). Guest joins by code (case-insensitive). Lobby shows both player names; character select + **double-ready** starts the match on both sides. Line sends arrive as a `linesSent` delta in the live state update. |

## 5. Mechanics in detail

- **Board:** 10×24 grid — 20 playable rows + 4 tinted spawn-buffer rows on top (`GRID_WIDTH`/`GRID_HEIGHT`/`BUFFER_ROWS` in `include/shared/definitions.h`). 7 tetrominoes.
- **Randomizer:** 7-bag (`src/model/randomizer.c`). Lisa's passive upgrades to an 8-bag with two T pieces after the first 3 bags.
- **Rotation:** SRS with the guideline wall-kick tables for JLSTZ and I (`src/model/rotation.c`). **180° rotation** on the `Rotate180` binding: two atomic 90° clockwise steps; if the second fails the piece reverts exactly. T-spin detection (3-corner rule) drives "t-spin" action text and 2× line sends.
- **Hold:** one hold box per side (can be disabled per character); ghost piece shows the landing position.
- **Preview:** 5-piece next queue by default; equals the character/bot `lookahead` when set.
- **Falling / drops today:** there is **no automatic gravity timer and no lock delay (planned: see §15)** — the active piece does not descend on its own. **Soft drop (Down)** instantly drops the piece to its landing row; **Shift+Down** descends slowly at 12 cells/s; **hard drop (Space)** drops, locks instantly, spawns the next piece, and costs stamina. Hard drop at an illegal moment (countdown / insufficient stamina / dead) is buffered for 100 ms instead of being swallowed.
- **Stamina:** each placed piece costs 20, regen 40/s, max 100 → sustainable max ≈ 2 pieces/s; hard drop is blocked when empty. Applies to the bot too.
- **DAS/ARR:** DAS 0.16 s default; ARR 0 → a single flight to the edge, ARR > 0 → one cell per ARR seconds. Both configurable.
- **Garbage lines:** queued on the opponent on clears; land when the receiver's garbage timer expires (`garbageInterval`, default 5 s; the bar drains over `garbageDrainInterval` when nothing is queued). Each garbage row is full-width grey with **one random hole column**; rows push the stack up. Warning: a red line across the board at the landing row (+ optional blinking red cells, `GarbageWarning` setting, default off) and a quiet alarm in the final second. Garbage that pushes any block into the top 4 buffer rows is an **instant loss**.
- **Line sends:** base = lines cleared (1–4); t-spin clear = 2× lines; **perfect clear = 8**; multiplied by the tetr.io-style **combo multiplier** (1 + 0.5 per consecutive clear; resets on a non-clearing lock) and the side's **damage multiplier**, rounded to whole lines. The side's **defence multiplier** divides incoming garbage.
- **Garbage cancellation:** a tetris or a t-spin of 2+ lines cancels all pending garbage, a t-spin single cancels 2, any other clear cancels as many lines as it cleared; canceling all plays a chime.
- **Scoring:** no numeric score today. Stats panel per side: TIME, PPS, PIECES, LINES, SENT, COMBO (+ FINESSE errors and ability CHARGE). Finesse is judged per placed piece (no-op inputs, extra effective moves/rotations vs. net displacement; 180° counts as one rotation).
- **Levels / speed curve:** none today — gravity is input-driven (see above), so there is no level-based speed increase **(planned)**.
- **Win/lose:** death = a locked piece with any block in the 4 buffer rows, or garbage into the buffer. Vs-bot: bot death = win. Online: last player alive wins; game-over popup + click/Enter = rematch with new seed and countdown.

## 6. Characters & abilities

Defined in `data/characters.txt` and the predefined roster in `src/shared/characters.c`. Custom characters (id 0, e.g. "asd", "Char 2", "Char 3") are **stat-only** (name, lookahead 0–8, stamina max/regen, garbage interval/drain, hold on/off, damage/defence multipliers) — no abilities. Ability keys **A / S / D** are hardcoded and only active for predefined characters, outside the countdown. Charge builds from attack actually sent.

| Character | Stats | Passive | A | S | D (ultimate) |
|---|---|---|---|---|---|
| **Jiawei** (id 1) | lookahead 5, stamina 60/60, garbage 5 s / drain 2.5 s, damage 0.8, defence 1.2 | **Zen State:** +0.05 attack & defence every 30 s. **Forget the Theory:** 3 random pieces drop onto each board at game start (animated) | **Undo** — free, 10 s cooldown: removes the last placed piece and respawns it as the active piece (fanfare fx) | (Forget the Theory is passive) | **Zen Zone** — 70 charge: 20 s zone; cleared lines rest on the board (max 20) instead of being sent, then detonate all at once |
| **Lisa** (id 2) | lookahead 6, stamina 100/40, garbage 7 s / drain 5 s, damage 1.0, defence 0.5 | **Double Efficiency:** first 3 bags are standard 7-bags, then an 8-bag with two Ts; +3 charge for consecutive same-column t-spins | **T-Piece** — 10 charge, 20 s cd: swap the active piece for a T (swapped piece returns as next spawn; swapped T cannot be held) | **Spike** — 20 charge, 20 s cd: 1.5× attack on t-spin clears for 3 s | **Clean Stacking** — 50 charge, 120 s cd: reset board + randomizer with a fresh bag whose first piece is an I |

## 7. Controls & keybindings

Defaults from `setDefaultSettings` in [src/shared/settings.c](/home/chimera/Desktop/tetorisu/1v1-Tetris-Game-in-raylib/src/shared/settings.c) (all rebindable in Settings → Controls except abilities):

| Action | Default key |
|---|---|
| Move left / right | Left / Right arrows (DAS 0.16 s, ARR 0) |
| Soft drop (instant to landing row) | Down arrow |
| Slow drop (12 cells/s) | Shift + Down |
| Hard drop (lock + next piece; stamina-gated) | Space (`KEY_SPACE`) |
| Rotate left / right | Z / X |
| Rotate 180° | V |
| Hold | C |
| Abilities | A / S / D (hardcoded) |

Note: the shipped `data/settings.txt` currently persists `HardDrop=265` (Up arrow) — it differs from the code default (`KEY_SPACE` = 32) and from the README; see §15.

## 8. UI/UX flow

- **Screens** (`WhichMenu` in [include/view/menu.h](/home/chimera/Desktop/tetorisu/1v1-Tetris-Game-in-raylib/include/view/menu.h)): main menu → solo menu ("Just me" / "Vs Bot") → bot config menu; main → online menu (username, Host/Join, IP prompt) → lobby (host sees Start) → match; main → Create menu (Bot settings / Characters) → character menu (select/edit, Play); main → settings menu; in-game: gaming / multiplayer screens.
- **Settings menu:** docked left panel, sectioned (Display / Board / Colors / Gameplay / Controls / Graphics), scrollable, edits all 43 keys of `data/settings.txt` with a **live playable preview board** on the right (real board with ghost, hold, preview, clears; instant reset on death; leaving restores the normal layout).
- **HUD:** stats panel left of each board; top-center MM:SS match timer; stamina bar + garbage-timer bar above each board; hold box left of the board; 5-piece preview column right; action-text popups left of the board ("t-spin", "double", "tetris", "perfect clear", "combo xN"); 3-box ability bar (A/S/D) under the player board; garbage warning line; big countdown number; YOU WIN / GAME OVER popups (click/Enter to rematch).
- **Layout safety:** an overlap checker runs on every screen transition (all menus + vs-bot) and logs any overlapping UI rects; default screen 1600×900 with 30 px blocks, presets up to 2560×1440. In the browser the 1600×900 canvas is scaled to the viewport via CSS transform, with arrow/space keys preventDefaulted so the page never scrolls.

## 9. Art & audio direction

- **Palette:** dark navy board (30,34,52), tinted buffer rows (48,56,88), blue-grey outlines, white board edge, grey garbage; classic tetromino colors (I sky blue, O yellow, T purple, L orange, J dark blue, S green, Z red) — all per-mino colors customizable in settings. Animated drifting gradient background.
- **Presentation:** rounded blocks with bevel highlight; breathing ghost piece; active-piece shimmer; lock squash; line-clear flash-and-shrink; particles (max 600 additive squares — gold on perfect clear, sky blue on tetris); screen shake on hard drop / tetris / perfect clear; menu transition fades.
- **Post-process pipeline:** scene → render texture → half-res gaussian bloom (`data/shaders/blur.fs`) blended back additively (scaled by BloomScale) → grade pass (`data/shaders/bloom.fs`: saturation lift, vignette 0.32, shake UV jitter). On the web build the shaders are GLSL ES 1.00 variants. **Graphics presets:** Minimal / Low / Medium / High / Custom (60 / 120 / 144 / 240 fps; Minimal = raw render, good for recording).
- **Audio:** 35 procedurally generated WAVs (`tools/gen_sounds.py` → `data/sounds/`, no external samples): menu hover/click, line / tetris / t-spin / place / spin, metallic garbage clang, garbage alarm, countdown beeps + "go", hold, undo gliss, zen start/shatter, perfect-clear fanfare, finesse whistle (toggle, default off), cancel chime, thunder (combo break after >10 attack sent), and a 16-step combo scale (combo0–15).

## 10. Technical architecture

- **Stack:** C + raylib (native), emscripten + raylib `PLATFORM_WEB` (browser). ENet for native networking; trystero-torrent (WebRTC) in the browser.
- **MVC layers** with layer-qualified includes (`#include "model/board.h"`): `src/model/` pure rules (board, minos, rotation, randomizer, tetrisLogic, lineSends, abilities, bot, gameState — no rendering); `src/view/` all raylib rendering; `src/controller/` input + main loop; `src/net/` ENet; `src/shared/` settings, characters, audio, definitions.
- **Input:** polled once per render frame into an event queue, consumed at a fixed 240 Hz step (`FIXED_DT`), with a 100 ms press buffer — latency and DAS/ARR independent of render fps.
- **Assets:** loaded relative to the working directory (`data/settings.txt`, `data/characters.txt`, `data/sounds/*.wav`, `data/shaders/*.fs`); on the web, settings persist via localStorage (`fmemopen`/`open_memstream`) and assets ship in `tetorisu.data`.
- **Builds:** CMake presets + `build.bash` (gcc -O3), `vcpkg.json` (raylib, enet), `tools/setup.sh` / `setup.ps1`; CI builds Linux/Windows/macOS release zips on tags. Wasm (primary target): `web/build-wasm.sh` (emscripten, raylib `PLATFORM_WEB`) → `out/tetorisu.{html,js,wasm,data}` — currently maintained on the web port branch and **planned** to be brought into this repo under `web/` (HR-1); the shipped bundle is refreshed by copying `out/*` into `PersonalWebsite/tetorisu/out/`, served by Cloudflare Pages at timsergelstam.dev/tetorisu. **Size budget (HR-9):** `tetorisu.wasm` ≤ 1 MB, js+wasm+data ≤ 2 MB (shipped today: 437 KB wasm + 160 KB js + 662 KB data ≈ 1.26 MB). Native-only code stays behind `WEB_BUILD` guards; the web build has no ENet sockets, no direct FS writes, no threads (HR-8), and must compile warning-free.
- **Quality gates:** built-in test suite (`tests/`, 17,582 checks: model/data/UI/leaks/property tests) via `bash test.bash` + ASan/LSan and `ctest`; always-compiles + leak-free rules (W-01/W-02).

## 11. Online multiplayer design

- **Native (ENet, `src/net/network.c`):** host/join by IP; two channels — reliable (`MSG_START` with the host-owned shared RNG seed; `MSG_SNAPSHOT` every ~1 s: compact per-cell board + pending garbage + FNV-1a checksum) and unreliable (`MSG_INPUT` discrete input events; `MSG_STATE` at ~60 Hz: live remote mino/ghost cells, preview, hold). The host owns the seed so both sides can simulate deterministically; today `MSG_INPUT` is recorded for desync detection / future prediction while the opponent board is rendered from state updates + snapshots (snapshots also act as resync). **Planned:** true lockstep replay of inputs.
- **Browser (wasm):** ENet is replaced by a WebRTC bridge over `EM_JS` (`window.tetorisuNet` in `out/tetorisu.html` → `trystero-torrent.min.js`), appId `tetorisu-v1`, room `tetorisu-<4-LETTER-CODE>`; host generates the code, guest joins by code; lobby shows both names, character select + double-ready starts the match; same message protocol, with line sends carried as a `linesSent` delta in `StateUpdate`.
- **Reconnect:** none today — a disconnect/timeout returns the remaining player to the online menu (W-15). **Planned:** mid-match reconnect/resync.

## 12. Progression & meta

None today: no unlocks, ranks, or account progression. Persistence is limited to local `data/settings.txt` and `data/characters.txt` (localStorage on web). **(Planned)** meta-layer candidates: unlocks for characters, bot difficulty tiers, local leaderboards.

## 13. Monetization

None. Free to play, no ads, no in-app purchases, no accounts; browser players are identified only by their room code.

## 14. Milestones & scope

**Done (game repo `main` @ 13a777d):** full guideline-style rules (SRS + kicks + 180, hold, ghost, 5-preview, t-spins, finesse), garbage combat with timer/warning/cancel, stamina, combos & multipliers, vs-bot with fully configurable heuristic (Cold-Clear-style weights, beam search, lookahead, PPS), ENet online 1v1, two predefined characters with abilities, settings/character persistence, post-process pipeline + presets + procedural audio, 17.5k-check test suite + ASan, CI releases.

**Done (web, tracked in `PersonalWebsite/tetorisu/SPEC.md` W-65…W-69 and shipped in `PersonalWebsite/tetorisu/out/`):** wasm build deployed and playable at timsergelstam.dev/tetorisu — solo, vs bot, and online 1v1 over 4-letter WebRTC codes; verified headless (9/9 browser checks: lobby code, join, no page errors, no scroll).

**Planned / in progress:** the **wasm-first rewrite** by the reviewer is in progress on branch **`wip/spec-wasm-first`** (a0df855, the base of this document): `SPEC.md` is rewritten as the go-forward spec with the browser as the only hard requirement (HR-1…HR-10: wasm build path, embedded run with zero console errors, solo / vs-bot / online in-browser, key names via `keyDisplayName()`, URL-relative assets in `tetorisu.data`, no desktop-only assumptions, size budget, native `test.bash` gate; W-01…W-74 kept in git history) and native desktop explicitly deferred/secondary. Still to land in this repo: the `web/` build script and the `WEB_BUILD` source guards (today they live on the web port branch / are tracked in `PersonalWebsite/tetorisu/SPEC.md` W-65…W-69, with the built bundle shipped in `PersonalWebsite/tetorisu/out/`).

## 15. Risks & open questions

1. **No gravity / lock delay / speed curve.** Pieces descend only via soft drop (instant to bottom) and lock only on hard drop; there is no level-based speed-up. Intended design, or planned for a later milestone?
2. **Keybinding inconsistency:** shipped `data/settings.txt` binds hard drop to `265` (Up arrow) while the code default and README say Space — which is canonical for the web release?
3. **Netcode authority:** `MSG_INPUT` lockstep events are not yet replayed into a shared simulation (remote board = host snapshots); no mid-match reconnect. What is the target for online 1v1 on web?
4. **Divergence risk (mitigated by the wasm-first spec, still open):** two netcode paths (ENet native / WebRTC web) and the `web/` build + `WEB_BUILD` guards not yet merged into the game repo — until `wip/spec-wasm-first` lands on `main`, the wasm source and the native source can drift.
5. Native hosting needs IP reachability (no relay); the web build relies on trystero's public WebRTC trackers.
6. Remote stats are not synced (opponent stats panel shows placeholders).
7. Stamina caps hard drop at ~2 pps sustained (also for the bot) — intentional balance lever or a bug to revisit?
8. Only two predefined characters have abilities; custom characters are stat-only — is a character editor with abilities planned?

## 16. Appendix

**File map (game repo):** `src/model/` (board, minos, rotation, randomizer, tetrisLogic, lineSends, abilities, bot, gameState), `src/view/` (block, hold, layout, menu, particles, preview, stats), `src/controller/` (input, main), `src/net/network.c`, `src/shared/` (settings, characters, audio, definitions), `include/` mirrors with layer-qualified paths, `data/settings.txt`, `data/characters.txt`, `data/shaders/{bloom,blur}.fs`, `data/sounds/*.wav` (35), `tests/`, `tools/gen_sounds.py`, `build.bash`, `test.bash`, `CMakeLists.txt` / `CMakePresets.json`, `vcpkg.json`, `.github/workflows/` (build + release).

**Website embed:** `PersonalWebsite/tetorisu/index.html` → redirects to `out/tetorisu.html` (1600×900 canvas scaled to viewport, `trystero-torrent.min.js`, `window.tetorisuNet` host/join/leave/send/recv); artifacts `out/tetorisu.{html,js,wasm,data}`; served by Cloudflare Pages from the site repo's default branch; web requirements in `PersonalWebsite/tetorisu/SPEC.md` (HR-1…HR-6, W-65…W-69).

**References:** game repo `README.md` and `SPEC.md` — `main` carries the W-01…W-64 living log, `wip/spec-wasm-first` (a0df855) carries the go-forward wasm-first spec (Goal + HR-1…HR-10 + deferred + verify + non-goals); `PersonalWebsite/tetorisu/SPEC.md` (W-65…W-69 web-port log, HR checks); Tetris guideline (SRS wall kicks, 7-bag); tetr.io combo/garbage conventions; Dellacherie/Cold Clear heuristic evaluation (bot); four.lol finesse definition; raylib, ENet, emscripten, trystero-torrent.
