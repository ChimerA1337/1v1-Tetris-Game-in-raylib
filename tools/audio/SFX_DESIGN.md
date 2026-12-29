# Sound design

The game uses a Japanese-festival palette: woodblock, claves, hand drum, big
drum, gong, bells and plucked zither. The user picked it over synthesized
sounds and chose to keep the old hard drop. There is no music.

| file | made by |
|---|---|
| `place.wav` (hard drop) | `python3 tools/gen_sounds.py`, synthesized |
| everything else | `python3 tools/audio/gen_festival.py`, needs `numpy` and `soundfile` |

`gen_festival.py` downloads its recordings once into `tools/audio/vcsl_cache/`
(gitignored) and its output is repeatable. Pass `-v` to list lengths and levels.

## Source and licence

All recordings are from the [Versilian Community Sample Library](https://github.com/sgossner/VCSL),
pinned to commit `c1ea7bc`, released under CC0 1.0. That allows committing and
selling them with no credit. This repo is public, so only add CC0 recordings:
many "royalty-free" licences forbid redistributing the files.

## Rules

- Each sound's loudness is set in dB relative to `place.wav`. Move and rotate
  stay far below it because they play constantly.
- Tuned sounds use the zither's pentatonic scale, so overlapping combo, clear
  and spell notes do not clash.
- Spell sounds layer over the clear sound, so they are quieter. Jiawei is low
  with a hand drum; Lisa is an octave higher with a bell. They play only when
  Settings → Display → Spell voices is on (off by default).
- Filenames must match `soundFiles[]` in `src/shared/audio.c` and the `sfx=`
  rows in `data/spells.txt`. Lisa's `tspin` and `ability` share one file.
- Clears play one sound each, picked by type (`clearSfx`): `tetorisu.wav`
  for 4+ lines (a rising zither run over the big drum), `tspin_single.wav`,
  `tspin_double.wav` and `tspin_triple.wav` for full T-spins, `tspin.wav`
  for minis and other pieces' spins, and `line.wav`, `line_double.wav`,
  `line_triple.wav` for plain clears (the clap and zither slide, with a
  muted hand drum, then an open one and claves, under the bigger ones).
- **The clear ladder is levelled by loudness, not by peak.** These sounds
  take a momentary-loudness target in LUFS ("L" in `game_sounds`: BS.1770
  K-weighting, the loudest 400 ms) instead of the 50 ms RMS the other sounds
  use, so the strength of a clear is what you hear: single −19, double −18,
  triple −17, spin minis −16.5, T-spin single −15.5, tetorisu −14.5 (−13.6
  with the gong), T-spin double −14 (−13.1), T-spin triple −12.8 (−12.1),
  perfect clear −12.4 on top of the clear. The ceiling is 0.72 peak so the
  gong and the combo note fit on top: with the gong, no clear peaks above
  −1 dBFS. A sound too peaky to reach its target under the ceiling is glued
  with a gentle tanh soft clip first. `python3 tools/audio/loudness.py`
  (standard library only) prints the table as the game layers it.
- **Full T-spins** keep their claves, drum and rising bells (one bell per
  line, a fourth apart), with a little saturation, over power layers that
  grow with the lines (`tspin_power`): a taiko thump (small, big, big and
  lower), a sine sub drop falling to 42 Hz, and a bit-crushed woodblock crack
  on the hit. No reverse swell: it would make the hit late.
- **The gong** (`bigattack.wav`): VCSL Gong 1 struck forte, up 2 semitones,
  60 ms after a woodblock crack. It used to be inside `tetorisu.wav`; now it
  plays on top of any clear that sends 4+ lines before cancelling and before
  the character's multiplier (`bigAttackAccent`), so a tetorisu, T-spin
  double, T-spin triple, perfect clear or surge release all ring it, and
  nothing smaller does. It sits at −19.5 LUFS, under the clear, so it adds
  weight (about 1 dB) rather than doubling the level. Never in Zen.
- **B2B lantern** (`design-refs/SURGE_HUD.md` §7): `surge_tick0`–`12` (a
  woodblock click a semitone up per B2B step, 14 dB under the old line
  level), `surge_tier1`–`4` (one bell and chimes; two bells a fifth apart;
  three bells over a hand drum; a big drum then a firework crackle),
  `surge_launch` (a short taiko and a rising whistle, played once per comet,
  the second and third pitched up 2 and 4 semitones), `surge_burst` (five
  high cracks when a comet lands) and `surge_fizzle` (a muted hand drum, a
  streak of ×1-×3 going out). The tick and tier sounds play with the clear;
  the launches follow the comets, after the gong. Ticks load outside
  `soundFiles[]`, like the zen notes.
- Zen (Jiawei's D) keeps quiet until it ends: `zenstart` is a soft whoosh
  (falling wind chimes over a low zither slide), 8 dB under the hard drop.
  Each zen line banked plays `zenbank0`–`zenbank7` in place of the clear
  sound above: one zither note per step,
  0-2-5-7-9 semitones up from C#4 (inside the zither's F# pentatonic), capped
  at F#5, 17 semitones up. `src/shared/audio.c` picks the step from the
  banked count, holds it at the cap and turns it down about 0.2 dB per
  semitone. A clear that banks several lines plays one chord (lowest, middle
  and top new step, the lower voices quieter), not stacked copies. The
  release, `zenshatter`, is the big one: big drum, gong, cymbal and a run up
  the scale. All of them follow the SFX volume. These files load outside
  `soundFiles[]`: `zenbank%d.wav` in `initAudio`.
