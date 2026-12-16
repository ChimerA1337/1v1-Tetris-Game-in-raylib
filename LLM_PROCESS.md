# LLM_PROCESS.md — AI/LLM interaction log

Running log of AI-assisted work on this project. For each session: the task given
to the AI, what it produced, what was kept/changed, and observations on where the
AI helped or fell short. This log is evidence of engagement with the AI's output,
not blind acceptance of it.

## Sessions

### Session 1 — architecture choice + MVC restructure
- **Task given:** review the repo, propose architectures for a raylib Tetorisu game, then restructure the project on a new branch.
- **AI produced:** 4 architecture options (screen/state machine, layered + pure logic core, ECS, event bus); user picked layered, then clarified MVC. AI restructured the code on branch `vibe/mvc-restructure-b01a11` (PR #1) into `src/model`, `src/view`, `src/controller`, `src/net`, `src/shared` with layer-qualified includes, updated CMake/build.bash, and opened draft PR #1.
- **Kept:** full restructure, layer-qualified includes, colors.h extraction, forward declarations in gameState.h.
- **Changed/fixed afterwards:** user's local `bash build.bash` failed with duplicate `main` (build.bash listed `src/controller/main.c` twice) and undefined settings symbols (`source/settings.c` was left behind). AI fixed both (moved settings.c to `src/shared/`, removed duplicate glob entry) and verified with a full stubbed compile+link.
- **Observations:** AI initially missed `settings.c` during the file move and introduced the duplicate `main.c` glob — caught only when the user ran the build. Verification in-sandbox used stub raylib/enet headers, so a real link on the user's machine remains the ground truth.

### Session 2 — documentation
- **Task given:** add README architecture docs, SPEC.md (requirements with IDs, AI meta-instructions, update log), and this LLM_PROCESS.md; suggest extra requirements first.
- **AI produced:** README architecture section, SPEC.md with W-01…W-18, this log.
- **Kept:** (to be filled in by the user)
- **Observations:** (to be filled in by the user)

<!-- Append new sessions below this line -->
