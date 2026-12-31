# Yomiya (宵宮)

Shown to players as **Yomiya**. Internally (repo, binary, file names, replay
magic, storage keys) it is still `tetorisu`; those names stay so saved
sessions, replays and the deploy keep working. The 4-line clear is a
"tamaya" (callout **TAMAYA!**, formerly "tetorisu").

A 1v1 falling-block duel in C and raylib, at Puyo Puyo Tetris pace. Play
alone, against a bot, or online against another player. Pick one of three
battle-mage characters, two of them with abilities. It runs natively and in
the browser (WebAssembly).

- Rules and mechanics: [`SPEC.md`](SPEC.md)
- Bots, the harness and the trainer: [`docs/BOTS.md`](docs/BOTS.md)
- Debugging and automated play: [`docs/DEBUGGING.md`](docs/DEBUGGING.md)
- Sound design: [`tools/audio/SFX_DESIGN.md`](tools/audio/SFX_DESIGN.md)
- Art spec: `design-refs/VISUAL_DIRECTION.md` (outside this repo, in the
  ProjectSpace folder)

## Build and run

Run the game **from the repo root**: it loads `data/` relative to the working
directory.

**Linux, quickest** (needs raylib and ENet; libcurl is optional and enables
online login natively):
```bash
sudo apt install libraylib-dev libenet-dev libcurl4-openssl-dev
./build.bash            # -> ./tetorisu-linux (-O3)
./tetorisu-linux
```

**CMake** (presets `linux`, `macos`, `linux-vcpkg`, `macos-vcpkg`, `windows-vcpkg`):
```bash
cmake --preset linux && cmake --build --preset linux
./build/tetorisu
```

**Setup scripts:** these install dependencies (system packages, or vcpkg from
`vcpkg.json`) and then build:
```bash
bash tools/setup.sh            # Linux / macOS
bash tools/setup.sh --vcpkg    # force vcpkg
powershell -ExecutionPolicy Bypass -File tools\setup.ps1   # Windows (git, CMake, VS2022 C++)
```

**Prebuilt releases:** pushing a `v*` tag (or running the `release` workflow
by hand) builds Linux, Windows and macOS zips (binary + `data/`) and attaches
them to a GitHub Release. Unzip and run the binary from the extracted folder.

**Online login** needs `data/config.json` (gitignored) with the Supabase
project URL and its publishable key:
```json
{ "supabaseUrl": "https://<project>.supabase.co", "supabaseAnonKey": "sb_publishable_..." }
```
Without it the game still runs; you can play online as a guest.

## Controls

| Action | Default |
|---|---|
| Move | ← → |
| Soft drop / slow drop | ↓ / Left Shift + ↓ |
| Hard drop | Space |
| Rotate left / right / 180° | Z / X / V |
| Hold | C |
| Abilities 1 / 2 / 3 | A / S / D |
| Restart (solo) / forfeit (vs bot, online) | hold R for 2 s |
| Pause | Esc |
| Chat (in a match) / command line | T / `/` |
| Debug overlay | F3 |

Every key can be rebound in Settings → Controls (a key already in use swaps
with the other bind). DAS and ARR
are in Settings → Handling.

In the online lobby just start typing to chat; the room code chip copies an
invite link (Ctrl+C works too). Offline (solo, vs bot) the match chat takes
cheat commands such as `/send 4`, `/garbage 3`, `/give 50`, `/piece T`,
`/godmode`; `/help` lists them all. A game with cheats is tagged CHEATS and
saves no replay. Commands are disabled online.

## Test

```bash
./test.bash     # builds and runs the suite, then again under ASan/LSan
```
It must end with `sanitizer pass clean`; any failed check, leak or memory
error fails the run. With CMake: `ctest --test-dir build`. The tests are in
`tests/` and the harness is `tests/test.h`. Build `./build.bash` as well before
you commit.

## Web build

```bash
bash web/build-wasm.sh            # -> web/out/tetorisu.html (+ .js .wasm .data)
DEBUG=1 bash web/build-wasm.sh    # -> web/out-debug/, see docs/DEBUGGING.md
```
- Needs emsdk in `~/emsdk` and a raylib web build at
  `~/Downloads/raylib/raylib/src/libraylib.web.a`.
- It bakes the Supabase URL and key from `data/config.json` into the build.
  It refuses a missing key, a placeholder or a non-publishable key, and checks
  that no `sb_secret_` key ends up in the bundle.
- It bundles Trystero (the WebRTC peer-to-peer layer) from `~/pwtest` when
  that exists.

To try it locally, serve `web/out/` with any static server and open
`tetorisu.html`.

## Deploy

The web build runs on the personal website (sibling repo `PersonalWebsite`,
served by Cloudflare Pages):

1. `./build.bash && ./test.bash && bash web/build-wasm.sh`
2. Copy `web/out/*` to `PersonalWebsite/tetorisu/out/`.
3. Commit in PersonalWebsite on `vibe/personal-site-be8551` and push. Pages
   redeploys on push. Hard-refresh the site to check it.

Never commit `data/config.json`.

## Code layout

Includes are layer-qualified (`#include "model/board.h"`), so the direction
of dependencies is visible in the code.

| Layer | Path | What it holds |
|---|---|---|
| Model | `src/model/`, `include/model/` | Rules and state: board, pieces, rotation and kicks, clears and attack (`tetorisuLogic.c`), garbage (`lineSends.c`), randomizer, abilities, bots (`bot.c`, `botplan.c`, `pcsolver.c`, `feat63.c`, `openers.c`), the vs-bot series (`botSeries.c`), replay, game state. No drawing. |
| View | `src/view/`, `include/view/` | All raylib drawing: blocks, boards, hold/next, menus, character cards, HUD and meters, effects, results and score cards, character art (`charArt.c`: manifests, expression sheets, the well tint and watermark) and the duel presentation (`duelFx.c`: cut-in bands, the volley to the garbage meter, the results figure), fonts, theme (`include/view/theme.h`), layout registry (`layout.c`). |
| Controller | `src/controller/` | `main.c` (frame loop, post-processing), `input.c` (poll → queue → 240 Hz step), `autopilot.c` and `selfplay.c` (scripted and bot-driven runs). |
| Net | `src/net/`, `include/net/` | `network.c` (ENet natively, Trystero/WebRTC on the web), `series.c` (the series machine: Bo1/3/5 online, also Bo7 vs bot), `profile.c` (Supabase accounts, ELO). |
| Shared | `src/shared/`, `include/shared/` | Settings, characters, spells, audio, debug log, `definitions.h` (tuning constants). |

Post-processing: the scene renders to a texture, gets a half-resolution blur
for bloom (`data/shaders/blur.fs`), screen-blended back, then a grade pass
(`data/shaders/bloom.fs`: saturation, vignette, shake). The web build uses
the `*_es.fs` versions.

```
src/ include/   the layers above
tests/          test_main.c + one file per area, test.h harness
data/           settings, characters, spells, openers, weights, sounds, shaders, fonts,
                art/characters/<name>/ (character art, see SPEC §10)
tools/          botduel (bot harness), tune63 (trainer), audio/ (sound generation),
                playtest.sh + scenarios/, mp-selfplay.mjs (online harness),
                zen-demo.mjs (fixed-step Zen capture),
                openers_ship.py, subset_fonts.sh, setup scripts, supabase_schema.sql,
                art/prep_character_art.py (character art export → data/art)
web/            build-wasm.sh, shell.html
docs/           BOTS.md, DEBUGGING.md
```
