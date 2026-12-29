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
- Clears play one sound each, picked by type (`clearSfx`): `tetorisu.wav` for
  4+ lines (a rising zither run over the drums), `tspin_single.wav`,
  `tspin_double.wav` and `tspin_triple.wav` for full T-spins (claves and drum
  with 1, 2 and 3 rising bells; louder and bigger with the lines), `tspin.wav`
  for minis and other pieces' spins, `line.wav` for the rest. They replace
  the line clear rather than stacking on it.
