# Bots

The vs-bot opponent, how it is configured, and the tools for measuring and
training it. Game rules are in `SPEC.md`. Code: `src/model/bot.c` (search,
presets, difficulty), `src/model/botplan.c` (opener book and PC plans),
`src/model/pcsolver.c` (perfect-clear solver), `src/model/feat63.c` (learned
evaluator).

## How a bot plays

- A Cold Clear-style placement search. Every reachable placement of the
  current piece (and of the held piece) is simulated, then a beam search runs
  over the visible queue.
- Each board is scored by weighted features: landing height, lines cleared,
  row/column transitions, holes, well sums, bumpiness, T-spin, tetorisu,
  perfect clear, combo, attack (the lines the placement would send) and T-slot
  shapes.
- Playstyles add their own rules on top (below).
- The bot plays by the player's rules: its own board, the same stamina, the
  same garbage timer, and its character's abilities, cast by a per-character
  policy in `data/characters.txt`.
- **The incense fuse** (W-360, SPEC §1): a bot's pieces have the same 6 s
  fuse as the player's. A bot (and the online autoplayer) places at once,
  ahead of its pace timer, when 1 s of fuse is left (`FUSE_BOT_MARGIN`,
  `fuseUrgent`); a banking LST Master spends its stamina then too. The pace
  steps never get that far in normal play: `botduel` counts the fuse locks
  and they are 0 at every step (Apprentice to Godmode). Only a bot slowed
  with `/speed` under 0.2 PPS ever leans on the margin, and it still places
  in time. `/bot pause` holds the bot's fuse with it.
- **The festival finale** (W-361, SPEC §5a) applies to bots like to the
  player: the climbing multiplier and the rising rows. Their search does not
  know about either; the rows are ordinary garbage rows to it.
- **No A abilities** (W-350): bots never cast Jiawei's Undo or Lisa's
  Foresight. Both are no help to a search that already sees the queue, so
  `botUseAbilities` skips slot A for every character (the policy's `useA` and
  `chargeA` are read but ignored). This holds for the vs-bot opponent and for
  the online autoplayer (`?autoplay`, `TETORISU_AUTOPLAY`), which plays
  through the same `heuristicBotTick`. Bots still cast S and D.
- **Jiawei's Zen** (SPEC §6): zen lines raise the floor and the stack does
  not come down while Zen runs. The bot starts Zen only when it is safe and
  has at least 6 rows of stack to bank, and releases it in danger (one zen
  line is enough), when garbage threatens with 2+ banked, or once the zen
  lines take half the field. While Zen runs, every search (the beam, the
  4-wide combo, the scripted plans hand over to the beam) treats the top of
  the zen lines as the floor, and the 4-Wide runs its combo at once.

## Playstyles (the Bot screen's seven buttons)

A playstyle sets only the evaluation weights and a strategy. It does not
change speed or the multipliers. Each always plays the same character.

| Playstyle | Character | What it does |
|---|---|---|
| All-rounder | none | Flat stacking with a right well, tetorises, TSDs when offered. The control group. |
| LST Stacker | Lisa | TKI opener, then L/S/T on the left and J/Z on the right (rules from `design-refs/openers/STACKING_RULES.md` §1). |
| 4-Wide | Jiawei | Side 6-4 well. Upstacks until danger, then a depth-first search plays the longest combo it can see. |
| Perfectionist | Lisa | PCO opener, then perfect clears found by the solver; All-rounder play in between. |
| 6-3 Stacker | Lisa | Well at column 7, a 6-wide left block and a 3-wide right block of 3×4 boxes (STACKING_RULES.md §2). |
| Opener Kid | none | SDPC or MS2 opener, then DPC; All-rounder once garbage lands. |
| Downstacker | none | Keeps the stack low and digs: garbage rows and the lowest hole first, any clear over building. Defensive. |

An eighth, hidden playstyle, **6-3 Learned** (index 7, no character; it was
index 6 before the Downstacker), plays
tetris-only 6-3 stacking scored by learned feature weights
(`data/weights/sixthree.txt`). It is not on the Bot screen; the harness and
the trainer use it. See `tools/TUNE63.md`.

**Downstacker** (W-341).
- Weights: no Tetris, T-spin, T-slot or combo bonus, so it never builds a
  well, a T-slot or a combo on purpose. It still takes a Tetris or a T-spin
  when a placement clears that way anyway (the attack term counts it).
  Lines cleared count for it (+3 a line), so singles and doubles are welcome.
- Its own board term (`downstackTerm`): every row of stack costs (0.4 a column
  cell), every filled cell over a hole costs 1.5, the cover over the lowest
  hole costs 1.5 more, and each row with a hole in it costs 3. Holes cost 12,
  more than any other playstyle, so it never trades a new hole for a clear.
- Each garbage row it clears earns 6. Garbage always fills the bottom rows,
  so the lookahead tracks how many are left and counts its digs too.
- It accepts the 0.5x garbage-clear penalty (SPEC §5): it digs anyway.
- It ignores the back-to-back streak (a single that breaks it is fine); a
  released surge still counts toward cancelling.
- Character: none. Its clears are mostly dig clears, already halved, and
  Jiawei's 0.8 damage on top cut its attack per piece from 0.18 to 0.12 in
  `botduel chars 6 3 24` (Lisa's 0.5 defence doubles what it has to dig and it
  topped out 19% of the time). Zen did not make up for it.
- At Adept (`roundrobin 3 10`, with the finale): average stack 5.3 rows
  against 8.7-12.6 for the others, 2.1 garbage rows on the board against
  3.1-7.3, and 33% of its clears take garbage against 15-27%. That share is
  capped by the garbage that actually lands, because its own attack cancels
  much of it. It tops out in 1 game in 5, under spikes of 10+ lines.
- The finale suits it. Before W-361 it lost most of its long games on the
  300 s timeout's raw-attack count (37% overall at Adept); now those games
  run into the rising rows, which it digs while the stackers drown, and it
  wins 80% overall, the best of the seven (All-rounder 78%, Opener Kid
  77%). Its attack per piece rose from 0.17 to 0.22 with the multiplier.

**Opener book.**
- `data/openers/*.txt` holds the verified opener and PC setups (TKI, PCO,
  SDPC, SDPC-Spin, MS2, DPC).
- `tools/openers_ship.py` copies them from `design-refs/openers/`, keeping only
  the blocks `VERIFY.md` marks PASS.
- The planner searches the visible queue with one hold. It only commits a
  placement that rests on the target cells and is reachable from spawn with
  the game's own kicks.
- If a plan breaks (garbage, a missing piece), the bot falls back to the
  normal search.
- The PC solver is capped at 120k nodes per call, so a browser frame never
  stalls.

## Difficulty ladder

Difficulty is skill and speed. It comes from `design-refs/FOUR_LOL_GUIDE.md`
§A and assumes Puyo Puyo Tetris pace.

| Step | PPS | Lookahead | Hold | Misdrop | Garbage reaction | Think jitter |
|---|---|---|---|---|---|---|
| Apprentice | 0.40 | 1 | off | 12% | 0 | ±0.2 s |
| Student | 0.70 | 2 | on | 7% | 0.25 | ±0.2 s |
| **Duelist** (default) | 1.00 | 3 | on | 4% | 0.5 | ±0.2 s |
| Adept | 1.30 | 4 | on | 2.5% | 0.7 | – |
| Mage | 1.60 | 5 | on | 1.5% | 0.85 | – |
| Archmage | 1.85 | 6 | on | 0.7% | 1.0 | – |
| LST Master | stamina cap | 6 | on | 0.2% | 1.0 | – |
| Godmode | 4.00, ignores stamina | 7 | on | 0% | 1.0 | – |

- **Misdrop:** the chance per piece of taking a good but not best placement.
- **Garbage reaction:** how much the bot weighs cancelling and the danger of
  queued garbage.
- **Back-to-back** (SPEC §4): for the placement it plays now, a difficult
  clear that grows the streak earns half a line of attack. A streak of N
  counts as about N + 1 lines of future surge, so breaking it at ×1-3 costs
  that much, and breaking it at ×4+ trades it for the surge it releases.
  The released surge also counts toward cancelling queued garbage. The
  4-wides are exempt, because their combos break the streak by design, and
  so are Zen and the Downstacker.
- **Garbage-clear penalty** (SPEC §5): for each placement it plays now, the
  bot checks whether the clear takes a garbage row of the live board. If it
  does, the bot counts the clear's attack (and what it cancels) at half. The
  lookahead keeps no row history, so deeper placements use the full value.
  In Zen the check is off, because banked rows keep their full value.
  `botduel` reports "dig clears %" (clears that took a garbage row),
  "attack from dig %" (their share of all attack, before cancelling), and,
  sampled after every piece, "avg stack" (rows) and "avg garbage rows" on
  the board, plus "top-outs %" of the games played.
- **LST Master** plays at its character's stamina cap (2.0 PPS, 3.0 for
  Jiawei): it banks stamina and bursts during combos or just before garbage
  lands.
- **Godmode** is the only step that cheats.

The Bot screen shows the playstyle, a difficulty stepper ("3/8 Duelist -
1.00 PPS"), the character it plays as, every weight with a slider and a
number field, and a Series stepper (Single game, Best of 3 / 5 / 7; SPEC §7).
The playstyle, difficulty and series are saved to `settings.txt`. In a series
the bot keeps its playstyle and settings every round; like the player it
restarts each round with its base multipliers and 90 % of its ability charge.

## Harness: `tools/botduel`

Headless bot-vs-bot games: no window, no audio, seeded and reproducible, run
in forked worker processes.

```bash
tools/botduel.sh                                   # build tools/botduel
tools/botduel.sh roundrobin <diff> <games> [jobs]  # every playstyle vs every other, one step
tools/botduel.sh ladder <games> [jobs]             # each step vs the step below
tools/botduel.sh pair <presetA> <diffA> <presetB> <diffB> <games> [jobs]
tools/botduel.sh chars <preset> <diff> <games> [jobs]  # None vs Jiawei vs Lisa, same bot
tools/botduel.sh solo <preset> <diff> <pieces> <seeds> # one bot, no garbage
tools/botduel.sh stamina                           # sustained PPS per character
```

- Presets are numbered 0-7 in the table order above (7 = 6-3 Learned).
  `roundrobin` plays the seven menu playstyles.
  Difficulties are 0-7.
- Games are versus games: the incense fuse and the festival finale (SPEC §1,
  §5a) are on, so from 3:00 rows rise and almost every game ends by a
  top-out. A game that is still going at 480 s (the backstop) goes to the
  side with more raw attack. `BOTDUEL_NOFINALE=1` plays without the finale.
- The round robin prints how many games ended by a top-out before 300 s,
  the old timeout, and the total fuse locks. At Adept (`roundrobin 3 10 12`):
  172 of 210 before the finale (38 timeouts), 209 of 210 with it (no
  timeouts, mean length 121 s to 105 s, 0 fuse locks). Without the finale
  (fuse only), 30 games still reach the 480 s backstop.
- `solo` and `stamina` play one bot alone with the finale off.
- Seats swap for half the games.
- Each table also prints attack per piece and per minute, charge per minute,
  T-spins, PCs and openers completed.
- `BOTDUEL_W<preset>="attack=3,holes=-9"` overrides one preset's weights for a
  run; `BOTDUEL_ALL=...` overrides every bot. The shipped weights stay in bot.c.
- `BOTPLAN_DEBUG=1` prints the planner's candidate scores.

In game, the F3 overlay shows the bot's plan state (e.g. `TKI 1/1`,
`DPC 1/2 pc-solve`, `fallback (all-rounder), garbage`).

## Trainer: `tools/tune63`

CMA-ES training of the 6-3 Learned weights, with a training/validation/test
split and plots. `tools/TUNE63.md` is a beginner's guide covering the features,
how to run it and what the first run learned.
