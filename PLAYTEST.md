# PLAYTEST.md — automated playtest reports

The `playtester` agent (`~/.vibe/agents/playtester.toml`) plays the real game
via `bash tools/playtest.sh tools/scenarios/<name>.txt <seconds>`, which runs
the binary on the live display with scripted input, screenshots every 30
frames into `runs/<name>_<ts>/shots/`, and appends per-frame state to
`state.jsonl`. Scenario syntax and the environment variables behind it are in
`docs/DEBUGGING.md`. Findings from each cycle are appended below, newest last.
A cron loop runs a cycle every 15 minutes while the session is idle.

Scenarios in `tools/scenarios/`: smoke, menu_sweep, solo_play, settings_save,
rapid_clicks, crazy_spins, login_screen. The binary is `./tetorisu-linux`, so
run `./build.bash` first.

## Report format (per cycle)

```
## YYYY-MM-DD HH:MM — <scenario>
Run: runs/<name>_<ts>/ (N screenshots)
- [severity] finding — evidence (screenshot frame / state line / stderr line), repro
Checked: <what was covered with no findings>
```

## 2026-12-14 — initial setup
Harness smoke-tested: menu navigation, state dump, screenshots, auto-quit all
working. No findings yet. Starter scenarios in tools/scenarios/: menu_sweep,
solo_play, settings_save, rapid_clicks.
