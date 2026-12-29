# SKILLS.md — agent skills & conventions for this project

LLMTetris is a C + raylib 1v1 Tetorisu game. This file is the index any agent
(or human) working on the repo should read alongside `SPEC.md` (the current
rules, the source of truth for behaviour) and `README.md`. Bots are in
`docs/BOTS.md`, debugging and scripted play in `docs/DEBUGGING.md`.

## Standing rules (read before changing anything)

1. `SPEC.md` is authoritative and describes the game as it is now. A change to
   rules, modes or settings updates the matching SPEC section in the same
   commit. SPEC keeps no changelog: each change gets a new `W-xxx` id at the
   start of its commit subject (never reuse one), so `git log --grep W-xxx`
   is the history.
2. Verify with `bash test.bash` (must print "0 failed" + "sanitizer pass clean")
   and `bash build.bash`. CMake path: `cmake --preset linux && cmake --build --preset linux && ctest --test-dir build`.
3. UI rule: every new visual element must be registered in
   `src/view/layout.c` so the permanent layout sweep test
   (`test_layout_no_overlaps_any_menu`) covers overlaps and on-screen bounds.
4. Commits: subject starts with the W-xxx id; end the message with your own
   agent's co-author trailer. Branch from `lead/integration` (the deployed
   code) unless the user says otherwise.
5. Sounds are generated: edit and run `tools/audio/gen_festival.py`
   (see `tools/audio/SFX_DESIGN.md`). `place.wav` comes from `tools/gen_sounds.py`.
6. **Corrections become skills.** Any time the user corrects me — a preference,
   a convention, a "never do X again", a style rule — I save it as a skill:
   `~/.vibe/skills/<slug>/SKILL.md` for global rules, `.vibe/skills/<slug>/SKILL.md`
   for project-specific ones (see `vibe:skill-creator` for the format). The skill's
   `description` must say when it loads. Then I note the new skill in this file.
   This is how lessons survive context compaction instead of being re-learned
   every session.

## Available skills

Built into Vibe: `vibe:vibe` (Vibe itself), `vibe:skill-creator`,
`vibe:import`, `vibe:worktree` (isolated git worktrees), `vibe:create-plugin`,
`vibe-cli:cli` (CLI commands).

Installed globally in `~/.vibe/skills/` (Lauren Tan's pstack port, MIT — 47
skills). Most relevant here:

| Skill | Use it when |
|---|---|
| `poteto-mode` | default working style: concise, verified, subagents where useful |
| `principle-prove-it-works` | after any change — run the real artifact, not a proxy |
| `principle-test-behavior-not-implementation` | writing/changing tests |
| `principle-fix-root-causes` | debugging — trace to the root cause, no nil-check guards |
| `principle-guard-the-context-window` | large outputs — delegate bulk reads to subagents |
| `tdd` | user explicitly asks for a failing/regression test |
| `blast-radius` | before a change, prove what it could break elsewhere |
| `how` / `why` / `teach` | architecture explanations and walkthroughs |
| `interrogate` / `swarm` / `arena` | adversarial or multi-model review of a change |
| `create-verification-skill` / `maintain-verification-skill` | the project's scripted UI verification (already exists as tests + layout sweep) |
| `show-me-your-work` | long unattended runs — keep a decision log |
| `learn-from-corrections` | user corrections get saved as skills (standing rule 6) |
| `unslop` | any writing: docs, commit messages, PR text |
| `sfx-style` (project, `.vibe/skills/sfx-style/`) | generating/reviewing SFX: festival palette from CC0 recordings, keep the old hard drop, no music, never chiptune or 8-bit retro |

C project, so `typescript-best-practices` and other TS-specific skills don't
apply.

## The playtester agent

A standing playtest subagent (`~/.vibe/agents/playtester.toml`) plays the real game via `tools/playtest.sh` + scenario files in `tools/scenarios/`, screenshots and state-dumps into `runs/`, and appends findings to `PLAYTEST.md`. A cron loop runs a cycle every 15 min while idle.

## The reviewer agent

A standing independent review subagent is configured at
`~/.vibe/agents/reviewer.toml` (spec: `~/.vibe/agents/reviewer/SPEC.md`,
model Mistral Large 4 with high thinking). Ask the main agent to
"spawn the reviewer on <commit/PR>" — it reviews adversarially, runs the
test suite itself, and reports severity-ranked findings without editing code.
