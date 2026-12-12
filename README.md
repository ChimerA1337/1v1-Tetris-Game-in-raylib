# 1v1-Tetris-Game-in-raylib
tetris game123

## How to run
### Linux
1. run the "tetorisu-linux" file.
### Windows
1. run the "tetorisu-windows" file.
### MacOS
1. run the "tetorisu-macos" file.   

## How to build from source
### Linux
```bash
bash build.bash        # gcc one-liner, needs raylib + enet installed
# or
cmake -B build -S . && cmake --build build
```

## Bot (single player)
Clicking **Play Solo** → **Vs Bot** opens a bot config menu where you can tune every evaluation weight (landing height, lines cleared, row/column transitions, holes, well sums, bumpiness, t-spin / tetris / perfect-clear bonuses), the lookahead depth (1–2 pieces), and the bot speed in PPS (slider + numeric input; combo focus is locked at 0). The bot is a Cold-Clear-style weighted placement search (reference implementation cloned at `/tmp/cold-clear`): it simulates all rotations × columns, can use hold, and detects t-spins. Your board shifts left of center and the bot plays on its own board (with its own hold + preview) to the right; clears send garbage to the other side (t-spin clears send 2×), and when the bot dies, click or Enter to restart. **Just me** is plain single player on one centered board. On entering a game screen the layout is checked for overlapping UI elements (`src/view/layout.c`, overlaps logged to the terminal). With `MISTRAL_API_KEY` exported the LLM bot plays one piece per second via the Mistral API (mistral-small-latest, using curl); without a key it falls back to the heuristic:
```bash
export MISTRAL_API_KEY=sk-...   # from https://console.mistral.ai
```

## Tests
```bash
bash test.bash         # builds and runs tests/run_tests
# or via CMake
cmake -B build -S . && cmake --build build && ctest --test-dir build
```
Tests live in `tests/` and are split by layer: `test_model.c` (game rules), `test_data.c` (settings load/save/fallback), `test_ui.c` (menu structure smoke test).

## Architecture
The code is organized as an MVC-style layered architecture. Each layer has its own
folder under `src/` and `include/`, and includes are layer-qualified
(e.g. `#include "model/board.h"`), so the dependency direction is visible in the code.

| Layer | Path | Responsibility |
|---|---|---|
| Model | `src/model/`, `include/model/` | Pure game rules and state: board grid, tetrominoes (`minos`), rotation, line clears (`tetrisLogic`), 7-bag `randomizer`, garbage `lineSends`, and the aggregate `gameState`. No rendering calls. |
| View | `src/view/`, `include/view/` | All raylib rendering: `block` (cells), board drawing, `preview` (next queue), `hold`, `menu` screens, and `colors.h` (color constants). Reads model state, never changes rules. |
| Controller | `src/controller/`, `include/controller/` | Input handling (`input.c`) and the main loop (`main.c`): translates key presses into model calls and drives view drawing each frame. |
| Net | `src/net/`, `include/net/` | ENet multiplayer (host-authoritative lockstep): `MSG_START` (shared seed) and `MSG_SNAPSHOT` (compact board + checksum) on a reliable channel, `MSG_INPUT` events on an unreliable channel. See SPEC.md W-19/W-20. |
| Shared | `src/shared/`, `include/shared/` | Cross-layer config and constants: `settings` (persisted to `data/settings.txt`) and `definitions.h` (board size, block size, mino IDs). |

### How the layers connect
1. `main.c` (controller) creates the `GameState` (model), initializes ENet (net) and the window.
2. Each frame: `pollNetworkEvents` (net) updates the model → `handleInput` (controller) mutates the model → view functions (`drawBoards`, `drawPreviewCol`, `drawHold`, `drawMino`) render the model inside `BeginDrawing`/`EndDrawing`.
3. Menus (`view/menu.c`) own screen flow; the game screens call back into controller input.

### Key files
- `src/controller/main.c` — entry point and frame loop
- `src/model/gameState.c` — `createGameState`/`freeGameState`, the aggregate every layer receives
- `src/model/tetrisLogic.c` — gravity, locking, line clears, garbage application
- `src/model/rotation.c` — rotation tables and wall kicks
- `src/model/randomizer.c` — 7-bag piece randomizer
- `src/view/menu.c` — menu screens and buttons
- `src/view/stats.c` — TETR.IO-style stats panel left of each board (time, PPS, pieces, lines, sent, combo) and the top-center game timer
- `src/net/network.c` — ENet setup and event polling
- `src/shared/settings.c` — load/save settings from `data/settings.txt`

Living requirements live in [SPEC.md](SPEC.md); the AI interaction log lives in [LLM_PROCESS.md](LLM_PROCESS.md).
