# tetorisu

A 1v1 Tetorisu game in C + raylib: solo, vs a heuristic bot, and online multiplayer
(ENet lockstep), with playable characters, abilities, and a tunable post-process
graphics pipeline.

## How to run

### Download a prebuilt release (Linux / Windows / macOS)
Push a tag (`git tag v1.0.0 && git push origin v1.0.0`) or run the **release**
workflow manually — GitHub Actions builds `tetorisu-linux.zip`,
`tetorisu-windows.zip` and `tetorisu-macos.zip` (binary + `data/` folder) and
attaches them to the GitHub Release. Download, unzip, run the binary **from the
extracted folder** (the game loads `data/` relative to the working directory).

### One-command setup from source
```bash
# Linux / macOS:
bash tools/setup.sh            # installs cmake + raylib + enet if missing, then builds
bash tools/setup.sh --vcpkg    # force the vcpkg route (works on any OS)

# Windows (PowerShell, needs git + CMake + VS2022 C++ workload):
powershell -ExecutionPolicy Bypass -File tools\setup.ps1
```
Both scripts install dependencies through vcpkg (see `vcpkg.json`) when system
packages aren't available, then build with the matching `CMakePresets.json`
preset. Result: `build/tetorisu` (system deps) or `build-vcpkg/tetorisu`
(vcpkg; `build-vcpkg/Release/tetorisu.exe` on Windows).

### Manual build
```bash
# Linux (Debian/Ubuntu):  sudo apt install libraylib-dev libenet-dev
# macOS:                  brew install raylib enet
# Windows:                vcpkg install   (uses vcpkg.json)

cmake --preset linux          # or macos / windows-vcpkg / *-vcpkg
cmake --build --preset linux
./build/tetorisu
```

Or the quick one-liner (Linux, system raylib + enet):
```bash
bash build.bash        # produces ./tetorisu-linux
./tetorisu-linux
```

The game reads `data/settings.txt`, `data/characters.txt`, `data/sounds/*.wav` and
`data/shaders/*.fs` **relative to the working directory** — run the binary from the
repo root.

## How to play

| Action | Default key |
|---|---|
| Move left / right | Left / Right arrows (DAS + ARR configurable) |
| Soft drop | Down arrow |
| Shift + soft drop | slow drop (12 cells/s) |
| Hard drop | Space |
| Rotate left / right / 180 | Z / X / V |
| Hold | C |
| Abilities (characters) | A / S / D |
| Hold to restart (solo) / forfeit (vs bot, online) | hold R for 2 s |

Menus: **Play Solo** (Just me / Vs Bot), **Multiplayer** (host/join over ENet),
**Characters** (predefined roster, picked from two duel cards with ← → or A / D and Enter), **Bot** (personality screen — see below),
**Settings** (a left tab rail: Display — screen, board size and position,
sound; Graphics; Handling — DAS/ARR; Controls — every key binding; Colours —
ghost, piece symbols, garbage blink; switch with a click or Tab / Shift+Tab;
a live playable preview board beside it). Piece colours and board styling come
from the Festival Night theme (`include/view/theme.h`) and are not settings.
Settings → Colours → **Piece symbols** (off by default) adds a faint mark for each piece type to every cell,
as a colour-blind aid.

### Graphics presets
Settings → Graphics → **Preset**: Minimal / Low / Medium / High / Custom. Presets
adjust bloom, vignette, screen shake, particles and frame rate in one click
(Minimal = raw render at 60 fps, good for OBS recording). Individual sliders
switch the preset to Custom automatically.

### Characters and abilities
Predefined characters only (custom ones are stat-only). Currently:
- **Jiawei** — passive: +0.05 attack/defence every 30 s; A: Undo last piece (10 s
  cooldown); S: Forget the Theory (3 random pieces drop in per board); D: Zen zone
  ultimate (70 charge, 20 s, stores cleared lines and detonates them).
- **Lisa** — passive: 8-bag (extra T) after the first 3 bags; A: swap current piece
  for a T (10 charge / 20 s); S: 1.5x attack on t-spins for 3 s (20 charge / 20 s);
  D: Clean Stacking — reset board + randomizer with an I first (50 charge / 120 s),
  plus +3 charge for consecutive same-column t-spins.

### Bot (single player)
The main-menu **Bot** screen (also via **Vs Bot**) shows every evaluation weight
(landing height, lines cleared, row/column transitions, holes, well sums,
bumpiness, t-spin/tetorisu/perfect-clear bonuses), lookahead depth, and bot speed in
PPS — always visible. Personality presets (Balanced /
Downstacker / T-spin Spiker / Garbage Tank / Aggro) set the weights in one click and
stay fully tweakable afterwards. A character picker lets the bot play as a roster
character (Jiawei / Lisa): its abilities fire from a per-character policy (undo /
t-piece / spike on utility conditions, ult only when the stack is in danger). The bot
is a Cold-Clear-style weighted placement search with hold support and t-spin
detection; clears send garbage to your side (t-spins send 2x). With
`MISTRAL_API_KEY` set it can instead play via the Mistral API (one piece/sec, falls
back to the heuristic without a key):
```bash
export MISTRAL_API_KEY=sk-...   # https://console.mistral.ai
```

## Tests
```bash
bash test.bash        # gcc build + run, then an ASan/LSan pass (fails on leaks)
# or via CMake:
cmake -B build -S . && cmake --build build && ctest --test-dir build
```
Tests live in `tests/` (`test_model.c` game rules + input, `test_data.c` settings,
`test_ui.c` menu structure, `test_leaks.c` lifecycle). Input is fixed-timestep
(240 Hz) with a polled event queue and buffered presses — see SPEC.md W-56.

## Architecture
MVC-style layered layout; includes are layer-qualified (`#include "model/board.h"`)
so the dependency direction is visible in the code.

| Layer | Path | Responsibility |
|---|---|---|
| Model | `src/model/`, `include/model/` | Pure game rules/state: board grid, minos, rotation + wall kicks, line clears & finesse judging (`tetorisuLogic`), 7/8-bag randomizer, garbage (`lineSends`), characters & abilities, bot, `gameState`. No rendering. |
| View | `src/view/`, `include/view/` | All raylib rendering: blocks (rounded + bevel), boards, preview, hold, menus, stats/ability bar, particles, fx, fonts (`fonts.c`: bundled OFL faces, type scale, tabular digits). Reads model, never changes rules. |
| Controller | `src/controller/`, `include/controller/` | `input.c` (poll → queue → fixed-step consume) and `main.c` (frame loop, post-process pipeline). |
| Net | `src/net/`, `include/net/` | ENet multiplayer: shared-seed start, board snapshots with checksum (reliable), input events (unreliable). |
| Shared | `src/shared/`, `include/shared/` | `settings` (persisted to `data/settings.txt`), `definitions.h`, `audio.h` (generated wavs), `characters`. |

Post-process: the scene renders into a render texture, gets a half-res gaussian
bloom pass (`data/shaders/blur.fs`) blended back additively, then a grade pass
(`data/shaders/bloom.fs`: saturation, vignette, screen shake). All of it is
toggleable/scalable from Settings → Graphics.

## Repo layout
```
src/ include/   the layers above
tests/          test_main.c + per-layer test files, test.h harness
data/           settings.txt, characters.txt, sounds/ (tools/audio/SFX_DESIGN.md), shaders/, fonts/ (OFL, subset)
tools/          audio/gen_festival.py (all wavs but place.wav), gen_sounds.py (place.wav), subset_fonts.sh (data/fonts), setup.sh / setup.ps1 (dep install + build)
build.bash      quick gcc one-liner build (Linux, system raylib + enet)
test.bash       tests + sanitizer pass
SPEC.md         full changelog/spec of every feature (W-xx entries)
```
