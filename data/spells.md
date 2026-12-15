# Spell yells — character call lines (Sound Designer deliverable)

Theme: anime magic-school battle mages; tetris = battle magic (Schell, *Art of
Game Design* 3rd ed., Lens #83 "The Lens of Fantasy" — the spell yell is the
audible proof that clearing lines is casting). Puyo Puyo Tetris style: when a
character clears lines or fires an ability, they "yell" a made-up spell name.

Three parts, all wired through one data file:

1. **Action-text splash** — the spell `spellName` replaces/augments the W-22 action
   text left of the board, styled by `rarity` (styling values in §4; the UI
   wiring itself is game code, out of sound-designer scope).
2. **Voice-ish yell wav** — `data/sounds/<sfx>`, synthesized per character by
   `tools/gen_sounds.py` (no TTS on the build box — espeak/espeak-ng/flite all
   absent — so a pitched formant synth is used, §5).
3. **Call lines per clear type** — `data/spells.txt`, parsed like
   `data/characters.txt`, mapping `(characterId, event) → name/rarity/sfx` (§3).

## 1. Files

| File | Role |
|---|---|
| `data/spells.txt` | Spell table, one `[spell]` block per line |
| `data/spells.md` | This doc: schema, mapping, audit |
| `tools/gen_sounds.py` | `gen_spells()` reads `data/spells.txt` and writes the wavs; `gen_feature_gaps()` adds parry/laststand/emote |
| `data/sounds/spell_c<id>_<event>.wav` | 16 generated yell wavs |
| `data/sounds/parry.wav`, `laststand.wav`, `emote.wav` | Generic gap wavs for the new features |

Regenerate everything with `python3 tools/gen_sounds.py` from the repo root.
Output is deterministic: all 54 wavs regenerate byte-identical across runs
(md5-verified), and the 35 pre-existing wavs are untouched.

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
| `tetris` | 4-line clear ("tetorisu"), no spin |
| `tspin` | any t-spin clear (`<c>-spin [mini] <single..tetorisu/perfect clear>`); `tspin_mini` falls back to `tspin` unless overridden |
| `perfect_clear` | board fully empty after a clear (`perfect clear` / `*-spin [mini] perfect clear`) |
| `parry` | canceling ALL pending garbage (the `SFX_CANCEL` moment in `clearLines`) |
| `ult` | ultimate fires: Jiawei Zen detonation (`zen ...` text), Lisa Clean Stacking |

Runtime contract for the game-code side (parse exactly like
`loadCharacters` in `src/shared/characters.c`: on `[spell]` start a new record,
`key=value` fills fields, EOF flushes the last one). Lookup is by
`(characterId, event)`; fallback chain: exact event → `tspin_mini`→`tspin` →
no yell (base clear sfx only). Combo suffixes (`combo xN`) and the `zen`
prefix do not change the event key. Custom characters (id 0) get no yells.

## 3. Clear-type → line → sfx mapping (shipped defaults)

Action texts are produced in `clearLines` (`src/model/tetrisLogic.c:492`).

| Game action text | event | Jiawei (id 1) line / rarity / wav | Lisa (id 2) line / rarity / wav |
|---|---|---|---|
| `single` | `single` | Gale Sigil / common / `spell_c1_single.wav` | Spark Bolt / common / `spell_c2_single.wav` |
| `double` | `double` | Twin Lotus / common / `spell_c1_double.wav` | Double Flare / common / `spell_c2_double.wav` |
| `triple` | `triple` | Triple Bloom / rare / `spell_c1_triple.wav` | Triple Ember / rare / `spell_c2_triple.wav` |
| `tetorisu` | `tetris` | Skyfall Mantra / epic / `spell_c1_tetris.wav` | Meteor Barrage / epic / `spell_c2_tetris.wav` |
| `t-spin [mini] …` | `tspin` | Cyclone Palm / rare / `spell_c1_tspin.wav` | Vortex Needle / rare / `spell_c2_tspin.wav` |
| `perfect clear` / `t-spin … perfect clear` | `perfect_clear` | Samsara Purge / legendary / `spell_c1_perfect_clear.wav` | Starfall Cascade / legendary / `spell_c2_perfect_clear.wav` |
| (cancel-all garbage, `SFX_CANCEL`) | `parry` | Iron Will Ward / rare / `spell_c1_parry.wav` | Mirror Shield / rare / `spell_c2_parry.wav` |
| Zen detonation / Clean Stacking | `ult` | Zenith Nova / legendary / `spell_c1_ult.wav` | Arcane Reset / legendary / `spell_c2_ult.wav` |

Per-clear-type base sfx (`line/tetris/tspin/perfectclear/comboN`) still play as
before; the yell is layered on top.

## 4. Rarity styling spec for the action-text splash (W-22 pattern)

Values for whoever wires the splash in `src/view/` (registered in
`src/view/layout.c` per the standing UI rule):

| rarity | color | text scale |
|---|---|---|
| `common` | WHITE | 1.0x |
| `rare` | SKYBLUE | 1.1x |
| `epic` | PURPLE | 1.2x |
| `legendary` | GOLD | 1.35x + additive glow pass |

## 5. Yell synthesis (`tools/gen_sounds.py`)

No TTS binary exists on this box (`espeak`, `espeak-ng`, `flite` all absent), so
each yell is a Klatt-style human voice synth (`voice_yell`): a Rosenberg glottal
pulse (open quotient ~0.7, jittered) is differentiated (lip radiation) and pushed
through three cascaded 2-pole formant resonators whose frequencies glide between
vowels over ~70 ms, so the timbre actually moves like speech. Pitch follows a
shout contour with per-syllable stress accents plus cycle-to-cycle jitter (~±1%)
and shimmer (~±6%); a little breath noise is mixed in. 2–4 syllables with short
closures. Per-character identity comes from `VOICE_PROFILES` keyed by
`characterId`:

| characterId | base pitch | formant scale | syllables | duration |
|---|---|---|---|---|
| 1 (Jiawei) | 145 Hz | 0.85 (deeper) | 2–3 | 0.65 s |
| 2 (Lisa) | 215 Hz | 1.15 (brighter) | 3–4 | 0.60 s |
| other/0 | 180 Hz | 1.00 | 2–3 | 0.60 s |

Per-spell variation comes from a deterministic seed
(`stable_seed(characterId, event, spellName)`, FNV-1a), so each spell name gets its
own syllable pattern and pitch contour while the character's voice stays
consistent. Adding a character = one `VOICE_PROFILES` entry + its `[spell]`
blocks; rerun the script. The human-voice bar is encoded as a project skill
(`.vibe/skills/sfx-style/`): glottal source + resonators + jitter, never a
static sine stack.

All non-voice SFX use the same file's crisp palette (`blip`/`sweep`/`metal`):
1–5 ms attacks, an onset noise snap, bright decaying harmonics, resonator noise
sweeps for whooshes — Puyo Puyo Tetris-inspired, never 8-bit/square-wave retro
(also encoded in the `sfx-style` skill).

## 6. Audit: the 35 shipped wavs vs features

All 35 pre-existing wavs are wired and regenerate byte-identical:

| wav | trigger | status |
|---|---|---|
| hover / click | menu hover edge / press | ok |
| line / tetris / tspin / perfectclear | clear sfx layers | ok |
| combo0–15 | combo x2..x17 scale | ok |
| place / spin / hold | lock / rotation-kick / hold | ok |
| garbage / alarm / cancel | garbage land / warning / cancel-all | ok (cancel doubles as parry base) |
| count / go | countdown | ok |
| finesse | finesse error whistle | ok |
| zenstart / zenshatter / undo | Jiawei D / detonation / A | ok |
| thunder | big combo break | ok |

Gaps found and filled in this pass (54 wavs total now):

| gap | resolution |
|---|---|
| `parry` feature had no dedicated deflect sfx | `parry.wav` (inharmonic metallic ping, 0.22 s) |
| `last stand` feature had no cue | `laststand.wav` (rising minor motif, 0.66 s) |
| `emote` feature had no chirp | `emote.wav` (two ascending chirps, 0.19 s) |
| no per-character spell yells | 16 × `spell_c<id>_<event>.wav` (0.45–0.50 s) |

Remaining gaps noted for future game features (not generated yet — no hook
exists): Forget-the-Theory cast stinger, Lisa A (T-swap) / S (spike) cast
stingers, win/lose stingers, and a dedicated `tspin_mini` line (currently
falls back to `tspin`).

Art-direction compliance (standing `art-direction` rule: anime/Touhou/Puyo,
retro/8-bit banned): audited against `tools/gen_sounds.py` — no square/saw
waveforms anywhere (grep-clean); the 16 yells are voiced glottal-pulse shouts
(autocorr r 0.22–0.62, Jiawei f0 ≈ 113–220 Hz vs Lisa ≈ 168–324 Hz) and the 38
other wavs are bright punchy impacts (attack-to-50% 0.0–16.9 ms, spectral
centroid 219–5651 Hz, all peaks ≤ 0.90, none clipped, regen byte-identical).
`data/music/` chiptune rework is the Musician's task per the same rule; the
sounds/spells side is compliant.

## 7. Verification (v2 pass, after the "more human / crisper, never 8-bit" feedback)

- `python3 tools/gen_sounds.py` → `wrote 54 wav files to data/sounds`.
- All 54 wavs: 22050 Hz, 16-bit, mono; durations 0.035–1.42 s; yells 0.60–0.65 s.
- No clipping: every wav peak-normalized, max peak 0.900, none at the int16 rail.
- All 16 spell wavs pairwise distinct; voiced: max autocorrelation over the
  90–320 Hz lag range is 0.29–0.75 per yell (periodic glottal source + jitter).
- Crisp SFX attacks: time to 50% peak is 0.0–1.5 ms on line/tetris/place/click/
  parry/combo/tspin.
- Ran twice: all 54 wavs byte-identical across runs (deterministic seeds).
- `bash test.bash` → 1120 checks, 0 failed, sanitizer pass clean.
- `bash build.bash` → rc=0, `tetorisu-linux` produced.
