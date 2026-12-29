# tune63: teaching a Tetris bot by trial and error

This folder has a small machine-learning project in it. The **6-3 Learned** bot
looks at a board and gives it a score. It tries every placement of the coming
pieces and plays toward the board with the best score. The score is a
**weighted sum of features**. Nobody hand-picks the weights: `tools/tune63`
finds them with an algorithm called **CMA-ES**.

You don't need to know any maths beyond "multiply and add" to follow it.

---

## 1. The 6-3 shape

The board is 10 columns wide. Column **7** is the **well**: we keep it empty
and drop an I piece into it for a Tetris (four lines at once). Columns 1-6 are
the **left block** and columns 8-10 the **right block**.

```
 1 2 3 4 5 6 7 8 9 10
 # # # # # # . # # #
 # # # # # # . # # #      <- "tetris-ready" rows: full except the well
```

One rule is fixed and never learned: **only a vertical I may go into column 7.**
Any other placement that touches the well is thrown out. If every possible
placement breaks the rule, the bot takes the least bad one so it never gets
stuck.

## 2. Features: numbers that describe a board

After every possible placement the bot measures the board it would leave
(`src/model/feat63.c`):

| feature | what it counts | you would expect |
|---|---|---|
| `holes` | empty cells sealed off from the sky | bad |
| `overhangs` | empty cells under a block that you could still reach from the side | bad |
| `bump_left` / `bump_right` | how jagged the surface is on each side (sum of height steps; the well edges don't count) | bad |
| `i_deps` | columns 3 or more below both neighbours: only an I fills them | bad |
| `jli_deps` | columns exactly 2 below both neighbours (J, L or I) | bad |
| `stairs` | neighbouring columns that differ by exactly 1 (where S, Z and T fit) | good? |
| `fillable` | how many of the 7 piece types fit flat somewhere, with no hole and away from the well (0-7) | good |
| `max_height` | the tallest column | bad |
| `danger` | (max_height - 12)², zero until the stack is past 12 rows | very bad |
| `row_trans`, `col_trans` | how often you switch filled↔empty walking along rows / down columns (a classic Tetris-AI measure of messiness) | bad |
| `tetris_ready` | rows that are full except the well | good |
| `well_blocked` | 1 if something covers the well | very bad |
| `i_visible` | I pieces still in the hold and the preview | good |
| `box_bonus` | 1 if this piece starts one of the listed 3-piece combos that fill a clean 3×4 box on the right (JSL, LZJ, LOJ, JOL, LSL, JZJ, JJO, LLO, IOO, IJJ, ILL), and the next two previews are the rest of it | good |
| `clear_tetris` | 1 if this placement scored a Tetris | very good |
| `clear_nontetris` | lines cleared by a single, double or triple | bad for a Tetris-only bot |

The **score** of a board is

    score = w_holes × holes + w_overhangs × overhangs + … + w_clear_nontetris × clear_nontetris

The list `w` is the **weight vector**, 18 numbers. A negative weight means "avoid
this" and a positive one means "go for this". The size says how much the bot
cares. `data/weights/sixthree.txt` holds the vector the game uses. It is plain
text, one `name value` per line, so you can open it and edit it.

The search: the bot looks at the current piece, the preview pieces it is shown
(3 at the training setting) and the hold. For each first move it plays out the
most promising follow-ups. Each path gets the clear and box rewards it earned on
the way, plus the score of the board it ends on. The bot plays the first move of
the best path.

## 3. How do we find good weights? (CMA-ES in plain words)

Think of the 18 weights as a point in an 18-dimensional space. Each point is one
bot. To test a point, we let that bot play some games and give it a grade (the
**fitness**, below). We want the point with the best grade. We can't use
calculus here, because the grade comes from games with random pieces. The only
thing we can do is try points and look at their grades.

CMA-ES ("Covariance Matrix Adaptation Evolution Strategy") repeats this loop,
one **generation** at a time:

1. **Sample a population.** Around the current best guess (the **mean**, or
   *centre*), draw λ random weight vectors (λ = 16 by default). They form a
   cloud around the centre. The cloud has a **size** (σ, "sigma") and a
   **shape** (the covariance matrix: it can be stretched in some directions
   and tilted).
2. **Grade everyone.** Every candidate plays the same games (same seeds, so the
   comparison is fair).
3. **Keep the best half.** Sort by fitness and keep the top μ = λ/2.
4. **Move the centre.** The new centre is a weighted average of the winners.
   Better winners count more.
5. **Reshape the cloud.**
   *Shape:* if the winners keep showing up along one direction (say "more
   negative holes *and* more positive clear_tetris"), the cloud stretches that
   way. Next generation then samples more along that useful line. This is the
   rank-one and rank-μ update in the code.
   *Size:* if the centre keeps moving the same way generation after generation,
   the steps are too small, so σ grows. If it moves back and forth, we are near
   a good spot, so σ shrinks to look more closely. This is the step-size
   adaptation.

So CMA-ES is a smart random search: it learns *where* to look and *how far*.

One practical detail: the weights have very different natural sizes
(`clear_tetris` ≈ 15, `stairs` ≈ 0.3). The trainer therefore searches in
*scaled* units: weight = (its starting size) × x. That way every direction
starts on the same footing.

### The fitness

One game = 500 pieces, alone (no garbage), no character, no deliberate
mistakes, no speed limit. This experiment is about decisions, not speed.

    fitness = 100 × (tetrises − 0.25 × burned_lines) / 500
            + 5 × pieces_placed / 500
            − 20 × (1 if it topped out)

* the first part is **Tetrises per 100 pieces**, minus a quarter Tetris for
  every line cleared by a single/double/triple ("burned");
* up to **5 points for surviving** (full points for all 500 pieces);
* **−20 for topping out**, so dying is always worse than playing badly.

A perfect 6-3 player gets about 10 Tetrises per 100 pieces (10 pieces per
Tetris), so the ceiling is about 15.

## 4. Training vs validation: overfitting

Pieces are random, so a bot's grade depends on which games it happened to play.
The trainer uses three separate sets of seeds (a seed fixes the piece order of
one game):

* **Training seeds**: new ones every generation, shared by the whole
  population. Sharing makes the comparison inside one generation fair (it is
  called *common random numbers*). Changing them every generation stops the
  bot from learning "the pieces of game #3" instead of Tetris.
* **Validation seeds**: one fixed set (32 games by default, 40 in the run below) the training never learns
  from. Every K generations the trainer grades the current centre, and the
  best-scoring candidate so far, on it. `tune63_best.txt` keeps whichever
  vector has done best here.
* **Test seeds**: a third set, used only by `tune63 compare` for the final
  report. Validation has been used to *pick* a winner, so it is no longer an
  unbiased judge. The test set is.

In the log, look at these columns:

* `best_train`: the best of 16 candidates on 10 games. It is **always too
  optimistic**. Out of 16 noisy grades, the top one is likely high partly by
  luck. That is overfitting at small scale: a lucky result looks like skill.
* `val_best_train`: the same lucky candidate on the 40 validation games.
  Usually lower, and the gap is the luck.
* `center_train` / `validation`: the centre is an average of many good
  candidates, so luck mostly cancels out. Its validation curve is the honest
  "is the bot getting better?" line.

When the training curve keeps rising and the validation curve goes flat or
drops, the optimizer is fitting noise. Stop there, or use more seeds.

## 5. Running it

```bash
tools/tune63.sh                       # just build tools/tune63
nice -n 10 tools/tune63 --gens 60     # train (about 40 s per generation on 12 cores)
```

Options (defaults in brackets):

| option | meaning |
|---|---|
| `--gens G` [50] | generations to run (when resuming: this many more) |
| `--pop L` [16] | population size λ |
| `--seeds N` [8] | training games per candidate per generation |
| `--pieces P` [500] | pieces per game |
| `--val-seeds V` [32] | validation games |
| `--val-every K` [5] | validate every K generations (also on the first and last) |
| `--jobs J` [12] | worker processes |
| `--lookahead D` [3] | preview pieces the bot sees (search depth). 3 ≈ Duelist; 5 costs about 10× more time |
| `--sigma S` [0.3] | starting cloud size, in scaled units |
| `--init FILE` | starting weights (default `data/weights/sixthree.txt`) |
| `--rng SEED` | random seed of the optimizer itself |
| `--out DIR` [tools/out] | where everything goes |
| `--resume` | continue from `DIR/tune63_checkpoint.txt` |

Each generation prints one line:

    gen  12 | train best  13.40  pop mean  11.20  centre  12.90 | validation centre  12.70  best-train  12.10 | sigma 0.231 | 38.2 s

Files in `--out`:

* `tune63_log.csv`: one row per generation: fitness columns, σ, and the
  centre's 18 weights;
* `tune63_mean.txt`: the current centre, as a weight file;
* `tune63_best.txt`: the best validation score so far, as a weight file;
* `tune63_checkpoint.txt`: everything needed to resume.

**Ctrl-C is safe.** The checkpoint is written after each finished generation
(write a temp file, then rename it). An interrupted generation is thrown away.
Run the same command with `--resume` to continue. For an overnight run:

```bash
nohup nice -n 10 tools/tune63 --gens 400 --seeds 12 --val-seeds 60 --out tools/out/night > tools/out/night.log 2>&1 &
tail -f tools/out/night.log
```

**Plot it** (Python standard library only, writes an SVG you open in a browser):

```bash
python3 tools/plot_tune63.py tools/out/tune63_log.csv -o tools/out/tune63.svg
```

Top panel: training vs validation fitness. Bottom panel: each weight of the
centre over time, divided by its starting size (1.0 = unchanged).

**Compare bots** on the held-out test seeds:

```bash
tools/tune63 compare --seeds 40 stacker data/weights/sixthree.txt tools/out/tune63_best.txt
```

`stacker` is the old hand-written 6-3 Stacker. Each file is a 6-3 Learned bot
with those weights. To ship new weights, copy the file to
`data/weights/sixthree.txt`.

## 6. What the learned weights say

The first real run (2026-12-29, about 56 minutes on a shared 12-core machine):
population 16, 10 fresh training games of 500 pieces per candidate per
generation, lookahead 3, validation on 40 fixed games every 5 generations,
stopped with Ctrl-C after generation 45. The shipped
`data/weights/sixthree.txt` is the centre of **generation 30**, the best
validation score (14.28).

### Did it work? (held-out test seeds, never used for training or picking)

Lookahead 3 (the training setting), 100 games × 500 pieces:

| bot | Tetrises / 100 pieces | non-Tetris clears / 100 | burned lines / 100 | top-outs | attack / piece | fitness |
|---|---|---|---|---|---|---|
| old 6-3 Stacker (hand-written) | 3.57 | 16.14 | 24.43 | 1/100 | 0.292 | 2.27 |
| 6-3 Learned, hand-set weights | 7.38 | 4.03 | 8.36 | 17/100 | 0.342 | 6.08 |
| 6-3 Learned, **tuned** (gen 30) | **9.41** | **0.84** | **1.32** | 5/100 | **0.383** | **12.89** |
| 6-3 Learned, last centre (gen 45) | 9.44 | 0.50 | 0.93 | 10/100 | 0.383 | 11.62 |

Lookahead 5 (a deeper search than training ever used), 36 games:

| bot | Tetrises / 100 | non-Tetris clears / 100 | top-outs | attack / piece | fitness |
|---|---|---|---|---|---|
| old 6-3 Stacker | 4.43 | 14.01 | 0/36 | 0.320 | 4.20 |
| hand-set weights | 8.91 | 1.58 | 0/36 | 0.375 | 13.09 |
| **tuned** | **9.72** | **0.19** | 0/36 | **0.393** | **14.66** |

9.7 Tetrises per 100 pieces is close to the ceiling of 10. The tuned bot burns
almost no lines. Its main weak spot is topping out now and then at lookahead 3
(5%): it builds high on purpose to keep the well ready.

### Reading the curves

The validation line jumped from 9.5 to 13.6 in the first **5** generations and
then stayed between about 12.2 and 14.3. The training "best candidate" line sat
at 14-14.8 the whole time. That gap is the optimism of picking the best of 16
noisy scores. Most of the learning happened early. After that, the
differences between generations are mostly luck (one top-out in 40 validation
games moves the score by about 0.6). The last centre (gen 45) is not better
than gen 30 on the test set. This is why we keep the validation winner rather
than "whatever came out last". It is also why the final judgement uses a third,
untouched seed set.

### What the bot learned (tuned vs hand-set)

| feature | hand-set | tuned | what it says |
|---|---|---|---|
| `holes` | -8 | **-12.4** | holes matter even more than I guessed |
| `overhangs` | -3 | **-8.7** | the biggest change: a covered cell is almost as bad as a sealed hole |
| `col_trans` | -1.5 | **-3.3** | "messy columns" doubled. It overlaps with holes/overhangs and backs them up |
| `row_trans` | -0.8 | -0.34 | ...while row messiness mattered less: a 6-3 board always has the well gap in every row |
| `jli_deps` | -2 | -3.8 | 2-deep dents are a real problem (only J, L or I fit) |
| `i_deps` | -6 | -6.6 | about right already |
| `bump_left` | -0.6 | -0.75 | slightly stronger |
| `bump_right` | -1.0 | -0.54 | weaker: on the 3-wide side the dependency features already catch what is bad |
| `stairs` | +0.3 | +0.09 | close to zero: steps of 1 turned out not to be worth chasing |
| `fillable` | +1.0 | +1.2 | keeping every piece placeable helps a bit |
| `tetris_ready` | +1.0 | +1.45 | keep more ready rows: stack first, cash in later |
| `max_height` / `danger` | -0.3 / -1.5 | -0.33 / -1.65 | barely moved |
| `clear_tetris` | +15 | **+11** | **surprise:** a *smaller* Tetris reward gave *more* Tetrises. A clean, ready stack makes Tetrises happen anyway, and a huge reward pushed the old weights into rushing them |
| `clear_nontetris` | -4 | -3.0 | still clearly negative, so burning stays a last resort |
| `i_visible` | +0.5 | **-0.12** | **surprise:** "save your I pieces" was not useful. Hoarding an I in hold costs flexibility |
| `box_bonus` | +2 | +0.7 | the 3x4 box patterns help a little. The general features already produce clean right-side blocks |
| `well_blocked` | -20 | -14.6 | **untrained:** this never happens in solo play (the hard rule keeps the well open), so the optimizer gets no signal and the weight just drifts randomly. Any feature that never changes the outcome behaves like this |

A good habit: read learned weights with suspicion. A weight that drifts with
no trend (`well_blocked`, and `stairs` near zero) tells you that feature does
not matter *in the situations you trained on*. It does not mean the feature is
useless in general: with garbage, a blocked well would matter a lot.

### Ideas for a longer (overnight) run

* More seeds (`--seeds 20 --val-seeds 100`) make each grade less noisy, so
  CMA-ES can fine-tune instead of chasing luck.
* Train at the lookahead you play at (`--lookahead 5` is about 10x slower).
* Add garbage to the fitness if the bot should learn to fight, not just stack.
