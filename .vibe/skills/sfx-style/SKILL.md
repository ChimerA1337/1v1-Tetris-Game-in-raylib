---
name: sfx-style
description: Load whenever generating, reviewing, or approving sound effects in tetorisu (tools/gen_sounds.py, data/sounds/). Voice callouts must sound human; all other SFX crispy/cool like Puyo Puyo Tetorisu — never 8-bit retro.
---

# tetorisu SFX style

Governed by the standing `art-direction` skill (anime / Touhou / Puyo Puyo
Tetorisu; 80s/90s retro and chiptune-as-identity banned in every direction).
This skill adds the audio-specific rules below.

1. Voice-like sounds (spell yells, character callouts) must sound human, not robotic:
   - glottal pulse source (Rosenberg-style) through cascaded 2-pole formant
     resonators, with formant frequencies gliding between vowels (~70 ms
     transitions) — static formants and pure sine stacks read as kazoo/machine
   - pitch with a natural contour plus per-syllable stress accents, cycle-to-cycle
     jitter (~±1%) and shimmer (~±5%); a perfectly periodic vibrato is a tell
   - fast attack (5–20 ms), natural decay, a little breath/aspiration noise
   - deterministic seeded RNG only, byte-identical regeneration; no network or
     TTS downloads inside tools/
2. All other SFX: crispy and cool, inspired by Puyo Puyo Tetorisu — fast attack
   (1–5 ms), a short noise snap at onset, bright upper harmonics that decay
   quickly, resonator noise sweeps for whooshes. Never square-wave/chiptune/8-bit
   retro.
3. Verify without ears in CI: blip attack time to 50% peak under 10 ms; yells
   show strong periodicity (autocorrelation peak at the pitch lag) alongside the
   jitter; every wav is 22050 Hz 16-bit mono, peak at or under 0.95, and two
   consecutive runs are byte-identical.
