# Debugging and automated play

Every debug facility here is opt-in. The release build path is unchanged.

## F3 overlay

Press F3 in any screen to toggle a text overlay. It shows:
- fps and frame time, the current menu, the input queue and buffer;
- combo, lines, pieces, sent, finesse errors, ability charge, match time;
- shake, bloom, graphics preset, resolution;
- in vs bot, the bot's plan state (`docs/BOTS.md`);
- the last lines of `dbgLog`.

## Native debug binary

```bash
./build.bash                 # release: ./tetorisu-linux (-O3)
DEBUG=1 ./build.bash         # debug:   build/tetorisu_debug (-g -O0, ASan + UBSan)
gdb --args build/tetorisu_debug
ulimit -c unlimited          # keep core dumps: gdb build/tetorisu_debug core
```

The debug binary installs SIGSEGV/SIGABRT/SIGFPE handlers. On a crash it
writes the input replay ring, the RNG seed and the last `dbgLog` lines to
`runs/crash_<timestamp>/replay.txt` (and stderr), then re-raises.

## Replays (headless)

```bash
./run_tests --replay-record runs/my_session.txt   # record a scripted session
./run_tests --replay-check  runs/my_session.txt   # replay it twice + the script, compare hashes
```

- `run_tests` is built by `./test.bash`.
- A replay file is plain text: the seed, the event count, then one
  `frame input` line per event.
- Same seed + same inputs gives the same final state hash
  (`test_replay_determinism_same_seed_same_hash`).

## Web debug build and crash overlay

```bash
DEBUG=1 bash web/build-wasm.sh    # -> web/out-debug/ (web/out/ untouched)
```

- Builds with `-O1 -g -s ASSERTIONS=2 -s SAFE_HEAP=1 -s STACK_OVERFLOW_CHECK=2`
  and DWARF sections, so devtools map traps to C source lines.
- Serve the folder and open `tetorisu.html?debug=1`. Errors and unhandled
  rejections then show an overlay with the error, the replay ring and the
  last 100 `dbgLog` lines.
- `window.__tetorisuCrashDump()` returns the same dump as a string.
- The debug build runs the same key checks as the release build:
  no `sb_secret_`, exactly one `sb_publishable_`.

## Scripted playtests

```bash
./build.bash
bash tools/playtest.sh tools/scenarios/smoke.txt 30    # scenario, max seconds
```

- Runs the real binary on the live display (`DISPLAY=:0`).
- A scenario is a list of `<seconds> <kind> <arg>` lines (`click x y`,
  `key NAME`, …), see `tools/scenarios/`.
- Output goes to `runs/<name>_<time>/`: a screenshot every 30 frames in
  `shots/`, one JSON state line per frame in `state.jsonl`, and `stderr.log`.
- Under the hood these are environment variables: `TETORISU_SCENARIO`,
  `TETORISU_SHOTS`, `TETORISU_STATE`, `TETORISU_MAXTIME`.
- `TETORISU_AUTOPLAY=<pps>` (web: `?autoplay=<pps>`) lets the built-in bot play
  your own board (online, and vs bot in the web build). Self-play never casts
  an ability by itself vs bot; the harness does.

## Zen demo capture (fixed step)

```bash
node tools/zen-demo.mjs --style ink|classic --out DIR [--web web/out] [--pps 2.6]
```

- Records Jiawei vs a Lisa bot (LST Stacker) in headless Chrome, muted: about
  a second of play, Zen, rows banked past the 8-line tier, the release and its
  total. Writes 270 PNGs (9 s at 30 fps) and `log.txt`.
- The page's clock is virtual (`performance.now`, `Date.now`,
  `requestAnimationFrame` are replaced before load). raylib's frame limiter
  then fills each frame to exactly 1/60 s, and `time(NULL)` (the piece seed)
  is fixed. The video plays at true speed however slowly the browser draws,
  and both styles play the same game (the log's board hashes match).
- Zen hooks (`tetorisuTestZen`): 1 start, 2 release, 3 bank a line, 4 a
  ragged stack, 5 bank up to the tier (+10 for the bot's board), 6 / 7 Zen
  style Classic / Ink, 8 pin the frame rate to 60.


## Online self-play

```bash
node tools/mp-selfplay.mjs [--build] [--only NAME[,NAME]] [--out DIR]
node tools/mp-selfplay.mjs --only accounts      # sign-up / login checks, one browser
```

- Needs Node 22 or newer and Chrome. It serves `web/out` locally and drives
  two headless Chromes as guests through host, join, character select, a Bo3
  series, rematch, hold-R forfeits and leaving from each side.
- Signalling uses Trystero's public trackers, so it needs internet.
- It logs every step and screenshot, and exits 0 only if every check passed.
- Web test hooks (exported from the wasm): `tetorisuTestState`,
  `tetorisuTestTopOut`, `tetorisuTestFx`, `tetorisuTestFxFreeze`
  (pose the clear effects for screenshots). `tetorisuTestFx` codes are listed
  above it in `src/controller/main.c`. For the character art: 14 / 4 make a
  4-line player → bot / 5-line bot → player attack (attack and hurt cut-ins),
  24 a 4-line player attack that cancelling ate whole (the blocked volley),
  8 / 18 build a ragged mixed stack (the well watermark behind it), 7 / 17
  stack a board to the top rows, 5 / 15 top out the player / bot, and 20 / 21
  hold the match still / release it. `tetorisuTestFxFreeze(ms)` advances the
  effects by exactly `ms` (16 ms steps and the rest) and holds them, for
  frame-by-frame captures. `tetorisuTestState` reports `duel` (characters,
  results faces, bands, band times, pieces in flight, `impacts` showing and
  each side's volley `target`) and click targets for the solo, bot-preset and
  character-select buttons.
- Menu background (W-420, W-470): `tetorisuTestMenuScene(ms)` pins the
  overlays' clocks at `ms` into the 87.771 s loop (-1 lets them run), and
  `tetorisuTestMenuSceneSetup(preset, w, h)` sets the graphics preset (0-3,
  -1 keeps it) and the canvas size (0 keeps it). On the main menu: 1200 a
  gold chrysanthemum at full bloom, 4514 a katamono (L), 38850 a katamono
  (I), 25000 quiet (nothing in the air), 2100 + n x 100 a shell climbing and
  bursting (for frame strips).

## Bots

Headless bot-vs-bot runs (`tools/botduel`) and the weight trainer
(`tools/tune63`) are in `docs/BOTS.md`.
