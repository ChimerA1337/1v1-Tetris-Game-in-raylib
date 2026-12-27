# Spell call sounds — character spell SFX (Sound Designer deliverable)

Theme: anime magic-school battle mages; tetorisu = battle magic (Schell, *Art of
Game Design* 3rd ed., Lens #83 "The Lens of Fantasy" — the spell call is the
audible proof that clearing lines is casting). Puyo Puyo Tetorisu style: when a
character clears lines or fires an ability, a spell sound plays.

Three parts, all wired through one data file:

1. **Action-text splash** — the spell `spellName` replaces/augments the W-22 action
   text left of the board, styled by `rarity` (styling values in §4; the UI
   wiring itself is game code, out of sound-designer scope).
2. **Spell SFX wav** — `data/sounds/<sfx>`, pure procedural SFX synthesized per
   character by `tools/gen_sounds.py` (`spell_sfx`, §5). No voice, no TTS.
3. **Call lines per clear type** — `data/spells.txt`, parsed like
   `data/characters.txt`, mapping `(characterId, event) → name/rarity/sfx` (§3).

## 1. Files

| File | Role |
|---|---|
| `data/spells.txt` | Spell table, one `[spell]` block per line |
| `data/spells.md` | This doc: schema, mapping, audit |
| `tools/gen_sounds.py` | `gen_spells()` reads `data/spells.txt` and writes the wavs; `gen_feature_gaps()` adds strike/laststand/emote |
| `tools/audio/gen_yells.py` | Spell-only regeneration wrapper around `gen_spells()` (pure SFX, no voice) |
| `data/sounds/spell_c<id>_<event>.wav` | 16 generated spell SFX wavs |
| `data/sounds/strike.wav`, `laststand.wav`, `emote.wav` | Generic gap wavs for the new features (`strike.wav` is the Last Stand hit) |

Regenerate everything with `python3 tools/gen_sounds.py` from the repo root, or
just the spell wavs with `python3 tools/audio/gen_yells.py`.
Output is deterministic: all wavs regenerate byte-identical across runs
(md5-verified), and the non-spell wavs are untouched.

## 2. `data/spells.txt` schema

Same shape as `data/characters.txt`: `[spell]` section headers, `key=value`
lines, no comments. Keys:

| Key | Type | Notes |
|---|---|---|
| `characterId` | int | 1 = Jiawei, 2 = Lisa (matches roster ids in `src/shared/characters.c`) |
| `event` | string | One of the event vocabulary below; this is the lookup key |
| `spellName` | string | Spell name shown as action text. No `=`, no newline, ≤ 24 chars (`actionText` is `char[48]`) |
| `rarity` | enum | `common` \| `rare` \| `epic` \| `legendary` — drives splash styling (§4) |
| `sfx` | filename | Wav inside `data/sounds/`; convention `spell_c<characterId>_<event>.wav` |

Event vocabulary (the `event=` values shipped as defaults):

| event | Fires when (game-side hook) |
|---|---|
| `single` | 1-line clear, no spin |
| `double` | 2-line clear, no spin |
| `triple` | 3-line clear, no spin |
| `tetorisu` | 4-line clear ("tetorisu"), no spin |
| `tspin` | any t-spin clear (`<c>-spin [mini] <single..tetorisu/perfect clear>`); `tspin_mini` falls back to `tspin` unless overridden |
| `perfect_clear` | board fully empty after a clear (`perfect clear` / `*-spin [mini] perfect clear`) |
| `full_cancel` | canceling ALL pending garbage (the `SFX_CANCEL` moment in `clearLines`) |
| `ult` | ultimate fires: Jiawei Zen detonation (`zen ...` text), Lisa Clean Stacking |

Runtime contract for the game-code side (parse exactly like
`loadCharacters` in `src/shared/characters.c`: on `[spell]` start a new record,
`key=value` fills fields, EOF flushes the last one). Lookup is by
`(characterId, event)`; fallback chain: exact event → `tspin_mini`→`tspin` →
no yell (base clear sfx only). Combo suffixes (`combo xN`) and the `zen`
prefix do not change the event key. Custom characters (id 0) get no yells.

## 3. Clear-type → line → sfx mapping (shipped defaults)

Action texts are produced in `clearLines` (`src/model/tetorisuLogic.c:492`).

| Game action text | event | Jiawei (id 1) line / rarity / wav | Lisa (id 2) line / rarity / wav |
|---|---|---|---|
| `single` | `single` | Gale Sigil / common / `spell_c1_single.wav` | Spark Bolt / common / `spell_c2_single.wav` |
| `double` | `double` | Twin Lotus / common / `spell_c1_double.wav` | Double Flare / common / `spell_c2_double.wav` |
| `triple` | `triple` | Triple Bloom / rare / `spell_c1_triple.wav` | Triple Ember / rare / `spell_c2_triple.wav` |
| `tetorisu` | `tetorisu` | Skyfall Mantra / epic / `spell_c1_tetorisu.wav` | Meteor Barrage / epic / `spell_c2_tetorisu.wav` |
| `t-spin [mini] …` | `tspin` | Cyclone Palm / rare / `spell_c1_tspin.wav` | Vortex Needle / rare / `spell_c2_tspin.wav` |
| `perfect clear` / `t-spin … perfect clear` | `perfect_clear` | Samsara Purge / legendary / `spell_c1_perfect_clear.wav` | Starfall Cascade / legendary / `spell_c2_perfect_clear.wav` |
| (cancel-all garbage, `SFX_CANCEL`) | `full_cancel` | Iron Will Ward / rare / `spell_c1_full_cancel.wav` | Mirror Shield / rare / `spell_c2_full_cancel.wav` |
| Zen detonation / Clean Stacking | `ult` | Zenith Nova / legendary / `spell_c1_ult.wav` | Arcane Reset / legendary / `spell_c2_ult.wav` |

Per-clear-type base sfx (`line/tetorisu/tspin/perfectclear/comboN`) still play as
before; the spell sfx is layered on top.

## 4. Rarity styling spec for the action-text splash (W-22 pattern)

Values for whoever wires the splash in `src/view/` (registered in
`src/view/layout.c` per the standing UI rule):

| rarity | color | text scale |
|---|---|---|
| `common` | WHITE | 1.0x |
| `rare` | SKYBLUE | 1.1x |
| `epic` | PURPLE | 1.2x |
| `legendary` | GOLD | 1.35x + additive glow pass |

## 5. Spell SFX synthesis (`tools/gen_sounds.py`)

Spell sounds are pure SFX — no voice, no TTS. `spell_sfx(cid, event, rarity, seed)`
builds each event from the crisp palette (`blip`/`sweep`/`metal`/`rumble`/
`shatter`/`mix`): 1–5 ms attacks, onset noise snap, bright decaying harmonics,
resonator noise sweeps — Puyo Puyo Tetorisu-inspired, never 8-bit/square-wave retro
(encoded in the `sfx-style` skill).

Per-event recipe (all frequencies scaled by the character):

| event | recipe |
|---|---|
| `single` | one rising blip (520→780 Hz) |
| `double` | two rising blips |
| `triple` | three rising blips |
| `tetorisu` | big down-sweep + metallic hit, layers mixed |
| `tspin` / `tspin_mini` | swirl up-down sweep + high blip |
| `perfect_clear` | glass shatter mixed under a two-step rising arpeggio |
| `full_cancel` | short sharp inharmonic metal ping |
| `ult` | rumble + wide up-sweep + shatter, all mixed (0.9 s) |
| other (`ability`, …) | blip + small sweep |

Per-character identity comes from `CHARACTER_SCALE` keyed by `characterId`:
Jiawei (1) = 0.8 (deeper), Lisa (2) = 1.25 (brighter). Rarity adds a layer:
`rare` + sparkle blip, `epic` + metal hit, `legendary` + shatter. Per-spell
variation comes from a deterministic seed
(`stable_seed(characterId, event, spellName)`, FNV-1a). Adding a character =
one `CHARACTER_SCALE` entry + its `[spell]` blocks; rerun the script.

## 6. Audit: the 35 shipped wavs vs features

All 35 pre-existing wavs are wired and regenerate byte-identical:

| wav | trigger | status |
|---|---|---|
| hover / click | menu hover edge / press | ok |
| line / tetorisu / tspin / perfectclear | clear sfx layers | ok |
| combo0–15 | combo x2..x17 scale | ok |
| place / spin / hold | lock / rotation-kick / hold | ok |
| garbage / alarm / cancel | garbage land / warning / cancel-all | ok (cancel doubles as full-cancel base) |
| count / go | countdown | ok |
| finesse | finesse error whistle | ok |
| zenstart / zenshatter / undo | Jiawei D / detonation / A | ok |
| thunder | big combo break | ok |

Gaps found and filled in this pass (54 wavs total now):

| gap | resolution |
|---|---|
| hit cue had no dedicated sfx | `strike.wav` (inharmonic metallic ping, 0.22 s) |
| `last stand` feature had no cue | `laststand.wav` (rising minor motif, 0.66 s) |
| `emote` feature had no chirp | `emote.wav` (two ascending chirps, 0.19 s) |
| no per-character spell sounds | 16 × `spell_c<id>_<event>.wav` (0.12–0.90 s) |

Remaining gaps noted for future game features (not generated yet — no hook
exists): Forget-the-Theory cast stinger, Lisa A (T-swap) / S (spike) cast
stingers, win/lose stingers, and a dedicated `tspin_mini` line (currently
falls back to `tspin`).

Art-direction compliance (standing `art-direction` rule: anime/Touhou/Puyo,
retro/8-bit banned): audited against `tools/gen_sounds.py` — no square/saw
waveforms, no voice/TTS content anywhere; the 16 spell wavs are pure SFX from
the crisp palette and the other wavs are bright punchy impacts (all peaks
0.900, none clipped, regen byte-identical). `data/music/` is the Musician's
task per the same rule; the sounds/spells side is compliant.

## 7. Verification (SFX-only pass — all voice/TTS removed)

- `python3 tools/audio/gen_yells.py` → 16 spell wavs regenerated.
- All 57 wavs in `data/sounds/`: 22050 Hz, 16-bit, mono, peak < 1.0 (max 0.900).
- Spell wav durations 0.12–0.90 s; Jiawei (scale 0.8) and Lisa (scale 1.25)
  spell wavs are distinct per file (md5-verified).
- Ran twice: all spell wavs byte-identical across runs (deterministic seeds).
- `bash test.bash` → 1595 checks, 0 failed, sanitizer pass clean.
- `bash build.bash` → rc=0.
