# Yomiya (internally tetorisu): game spec

The player-facing name is **Yomiya** (logo, window and page title, invite
text). Internal identifiers keep `tetorisu`. The 4-line clear's callout name
is **TAMAYA!** (たまや, the crowd's cheer at a big firework); the clear
itself is called a "tamaya", formerly "tetorisu".

What the game does today. Update this file in the same commit as any change
to rules, modes or settings. History is not kept here: commit subjects carry a
`W-xxx` id, so `git log --grep W-271` finds the change and its reasons. Code
layout is in `README.md`, bots in `docs/BOTS.md`, debugging in
`docs/DEBUGGING.md`, the art spec in `design-refs/VISUAL_DIRECTION.md`.

The design target is **Puyo Puyo Tetris pace** (about 1-3 pieces per second).
Stamina enforces it, not delays. Characters vary the pace a little.

## 1. Board and pieces

- 10 columns × 24 rows: 20 visible rows plus 4 buffer rows on top
  (`BUFFER_ROWS`), drawn faded.
- The 7 tetrominoes from a 7-bag. Lisa's passive changes the bag (§6).
- Hold (one slot, no per-drop limit), a ghost piece and a 5-piece next queue.
  Characters set the queue length (`lookahead`) and whether hold exists.
- SRS rotation with the guideline JLSTZ and I kick tables, and a one-step
  180° rotation with its own kick tables (`KICKS_180_*`, `src/model/rotation.c`).
- **No gravity and no lock delay.** A piece moves only when the player moves
  it and locks on hard drop, or when its incense fuse burns out.
  - Soft drop moves the piece straight to the floor without locking.
  - Slow soft drop (hold the Slow soft drop key, Left Shift by default, with
    Soft drop) moves down at 12 cells/s. A Shift bind takes either Shift
    unless the other Shift is bound to something else. Each row clicks a "bead"
    (`slowdrop0..9`), lower in pitch the lower the piece is; the first step
    that cannot move plays one soft pat (`slowland`), re-armed once it falls again.
- **Incense fuse** (the minimum speed, `model/fuse.c`): in versus (vs bot and
  online) each new active piece gets a 6 s fuse of game time. It does not run
  during the countdown, a pause, the menus or Forget the Theory's placement
  stall (§6).
  - Hold refreshes it once per piece: the first hold after a lock gives the
    piece from hold or queue a fresh 6 s; swapping back does not. An undo
    (§6) hands its piece back with a fresh fuse.
  - At 0 the piece hard-drops where it is, the same lock as a hard drop. A
    stamina refusal (§3) does not stop it: the fuse lock still happens and
    costs the usual 20 stamina, floored at 0.
  - Applies to the player, bots and the online autoplayer alike. Bots place
    ahead of their pace when 1 s is left, so they are never fuse-locked in
    normal play (`docs/BOTS.md`).
  - No setting. Just me and the Settings preview have no fuse (they are free
    practice with no opponent to stall against); the offline cheat
    `/nofuse` turns it off (§7a).
- **Top-out:** a side is out when a locked piece has a cell in the buffer
  rows, or when incoming garbage pushes a block into them.

## 2. Handling and input

| Action | Default key |
|---|---|
| Move left / right | ← / → |
| Soft drop | ↓ |
| Slow soft drop (held with soft drop) | Left Shift |
| Hard drop | Space |
| Rotate left / right / 180° | Z / X / V |
| Hold | C |
| Abilities 1 / 2 / 3 | A / S / D (only for characters with abilities) |
| Restart (solo) / forfeit (vs bot, online) | hold R for 2 s |
| Pause (solo, vs bot) | Esc |
| Chat (in a match) / command line | T / `/` |
| Debug overlay | F3 |

- Every game key is rebindable (Settings → Controls): moves, drops, the slow
  soft drop, rotations, the three ability keys, hold, restart and the chat
  key. Esc cannot be bound; it cancels the "Press a key" prompt. A key that
  another bind already holds swaps: that bind takes the old key and both rows
  flash gold for 0.9 s (W-460).
- The ability bar, the character cards and the `/zen` reply name the bound
  ability keys (the key's display name, shortened in the box corner where it
  would not fit: Bksp, N Ent).
- **Chat focus:** while a chat line has the keyboard (§7a), no game key, held
  key, hold-R or Esc-back reaches the game; the match keeps running. Enter
  sends, Esc closes the line (and only that, in that frame).
- DAS defaults to 160 ms and ARR to 0 (instant to the wall). With ARR 0 a held
  direction keeps the piece at the wall after kicks and on every new piece.
- Input is polled each render frame into a queue and applied at a fixed 240 Hz
  step. A press that comes too early (during the countdown, or with no active
  piece) is buffered for 100 ms instead of dropped.
- **Hold R:** a bar fills over 2 s, with a tick sound every 0.5 s. Solo
  restarts the game. Vs bot and online forfeit the round; in a series that is
  one round, not the whole series (online and vs bot alike). Releasing early
  cancels.
- **Finesse:** a placement that took more inputs than needed counts as a
  finesse error. The count shows in the F3 overlay; the whistle is off unless
  Settings → Handling → Finesse sound is on.

## 3. Stamina (the pace limit)

- Every locked piece costs 20 stamina (`STAMINA_COST`). Stamina regenerates
  continuously. A hard drop with less than 20 stamina is refused; a fuse lock
  (§1) is not, and takes stamina down to 0 at worst.
- A refused hard drop plays a soft two-knock "nuh-uh" (`nostamina`), at most
  once per 0.25 s (`NO_STAMINA_SFX_GAP`) so mashing stays quiet. Refusals for
  other reasons (countdown, the placement stall) stay silent.
- Sustained pace = regen / 20. The burst size = max / 20.

| | Max | Regen/s | Sustained PPS | Burst |
|---|---|---|---|---|
| Lisa, no character | 100 | 40 | 2.0 | 5 pieces |
| Jiawei, Blank | 60 | 60 | 3.0 | 3 pieces |

Bots obey the same stamina, except Godmode (`docs/BOTS.md`).

## 4. Clears and attack

Attack follows the TETR.IO base table and multiplier combo, with two changes:
spins are "all-mini", and back-to-back gives no flat bonus: it only charges
Surge. The research behind it is in `design-refs/DAMAGE_TABLES.md`. Code:
`attackLines` in `src/model/tetorisuLogic.c`, Surge in `src/model/surge.c`.

**Base attack**

| Clear | Lines |
|---|---|
| Single / double / triple / tamaya | 0 / 1 / 2 / 4 |
| T-spin single / double / triple | 2 / 4 / 6 |
| T-spin mini, and any S/Z/L/J/I spin | same as the plain clear |
| Perfect clear | 8 flat (replaces the clear's own value) |

- **Spin detection:** after a rotation, any piece except O with 3 of its 4
  anchor corners filled is a spin. The front/back corner rule decides full or
  mini; a rotation that needed the last kick test always counts as full. Only a full T-spin
  sends spin damage.
- **Combo:** the displayed combo N is 1 on the first clear of a chain and
  resets when a piece locks without clearing. With x = N − 1:
  `attack = base × (1 + 0.25x)`. From x = 2 on, a clear sends at least
  `ln(1 + 1.25x)`, so long runs of singles send about 1-2 lines each. The
  result is multiplied by the character's damage multiplier (and Lisa's
  Spike) and by the garbage-clear penalty (§5), then floored once.
- **Perfect clear:** 8 flat while the displayed combo is below 6. From combo 6
  on it blows up: `8 × (1 + 0.5 × (N − 1))`, so 28 at combo 6 and 36 at 8.
  A PC needs at least one piece placed, so the empty starting board never counts.
- No flat back-to-back bonus: a clear sends the same at B2B ×20 as at ×0.
- Attack also charges abilities (§6), counted before cancelling (a surge
  release included).

**Back-to-back and Surge** (TETR.IO's B2B charging, without the Quick Play cap)

- **Streak:** counts difficult clears in a row. A difficult clear is 4+ lines
  or any spin clear: full T-spins, T-spin minis and the all-mini S/Z/L/J/I
  spins. A plain single, double or triple breaks it. A placement that clears
  nothing leaves it alone. A perfect clear adds 2, whatever the clear, and
  never breaks it. The display is "B2B ×N" with N = difficult clears in a row
  − 1, shown from ×1. Zen clears (they bank) leave it alone.
- **Surge:** from ×4 the streak holds a surge of N lines (×4 holds 4, ×25
  holds 25; no cap).
- **Release:** when the streak breaks, the whole surge goes out with the
  breaking clear, through the character's damage multiplier (floored), as
  three segments: N / 3 each, the first and second taking the remainder
  (8 → 3, 3, 2). The clear's own attack and the surge cancel pending garbage
  1:1 like any attack: the clear's own lines first, then segments 1, 2, 3.
  Whatever survives is sent at once.
- A top-out or the end of a round loses an unreleased surge (`resetGame`
  clears the streak).

## 5. Garbage

- **Garbage-clear penalty:** a clear that takes at least one garbage row
  sends half. A row is a garbage row if any cell in it is garbage, so one
  garbage row under three of your own still halves a tamaya. The order is
  one product, floored once: `floor(base × combo × character × Spike × 0.5)`.
  A perfect clear's value is halved too (8 → 4). So a garbage double sends 0,
  a garbage tamaya 2, a garbage T-spin double 2, and with Jiawei's 0.8 a
  garbage tamaya 1. The clear is then cancelled 1:1 as usual. It still
  counts in full for back-to-back and combo. A Surge release is never halved,
  because it is stored charge and not the breaking clear's own attack. The
  big-attack accent (§9) hears the halved value.
  - Why: in guideline games digging through garbage is almost always the
    right play, because a dig clear both removes the threat and attacks. With
    the penalty, building on top of the garbage and attacking from your own
    clean stack is a real alternative. The Downstacker bot (`docs/BOTS.md`)
    takes the other road on purpose: it digs anyway and plays defence.
  - Zen: full rows bank as zen lines whatever they were, and the release
    sends every zen line at full value. Once banked they are Jiawei's own
    rows, and while Zen is on a clear sends nothing by itself.
  - Garbage cells are marked by the garbage slate colour (`THEME_GARBAGE`).
    It moves with the cell through every row shift, undo, Zen move and
    replay, and no piece shares it (`model/garbageClear.c`). Online, the
    clearing side applies the penalty, and the opponent receives what was
    actually sent.
- **Cancel 1:1:** a clear's attack first cancels up to that many of your own
  pending incoming lines. Only the rest is sent.
- **Timer:** sent lines wait in the receiver's queue. While anything is queued
  the receiver's timer counts down from its garbage interval (3 s for every
  character). At 0 the whole queue lands at once. With nothing queued the
  timer refills over the character's drain interval (2.5-5 s), so a quick
  second attack lands sooner.
- Incoming lines are divided by the receiver's defence multiplier (rounded).
- When garbage lands (or a finale row rises), the falling piece moves up by
  the same number of rows, stopping at the top, so a soft-dropped piece never
  ends up inside the stack (`liftActiveMino`).
- The queue is kept as packets, each with one hole column chosen at random
  when it lands: plain attacks share one packet (so a batch of them has one
  hole), each surge segment is a packet of its own. Cancelling takes the
  oldest lines first. Packets land oldest first, so the newest ends lowest.
- In the last second before garbage lands a siren plays and the garbage
  lantern pulses. The optional "Garbage blink" setting also blinks the cells
  above the landing zone.

## 5a. Festival finale (overtime)

"The lanterns burn down": every versus round must end. The clock is the
round's game time from GO; it restarts every round (`resetGame`), also
between the rounds of a series. Code: `model/finale.c`.

- **Heat, from 2:00:** both sides' attack multiplier rises ×1.1 every 15 s,
  compounding: ×1.10 at 2:00, ×1.21 at 2:15, ×1.61 at 3:00, ×2.14 at 3:45,
  capped at ×3.00 from 4:45. It is one more factor of the clear's product
  (base × combo × character × Spike × garbage penalty × finale, floored
  once), and it also multiplies a surge release and a Zen release.
  - Why compounding: each step feels the same size as the last. Why the
    cap: at ×3 a tamaya or a T-spin double already sends 12, so a bigger
    number would only add noise, and the rising rows end the round anyway.
- **Rising rows, from 3:00:** both sides get one garbage row at 3:00, then
  another after 10 s, each gap 0.5 s shorter than the last, down to every
  4 s (from 4:27).
  - The rows are their own stream: they rise at once from the bottom (above
    the zen lines during Zen, like garbage), are never queued and cannot be
    cancelled. An active piece they push into rides up with them.
  - Each has one hole. The column comes from the round's seed and the row's
    number, so both sides get the same holes, online too.
  - They are garbage rows (slate cells), so the garbage-clear penalty (§5)
    applies to a clear that takes one, and landing empties the undo history.
  - A row that pushes a block into the buffer rows tops the side out.
- **Announcements:** every step (2:00, then every 15 s) plays a taiko roll
  and warms the scene a step (§9).
- **Modes:** vs bot both sides read the player's round clock. Online the
  host's clock is the round clock: it rides in the state packets (§8) and
  the joiner runs on it. The finale runs online only once the peer's packets
  carry the clock, so a round against an older build has no finale for
  either side. Just me has none.

## 6. Characters

Picked from duel cards on character select (← → or A / D, Enter). The roster
is fixed in `src/shared/characters.c`; `data/characters.txt` mirrors it and
missing ids are appended on load. Id 0 means "no character". Only bots use it.

| | Jiawei (1) | Lisa (2) | Blank (3) | none (0, bots) |
|---|---|---|---|---|
| Colour | jade `#3FC1B0` | T purple `#B36BE6` | slate (muted) | |
| Lookahead | 5 | 6 | 5 | 5 |
| Damage / defence | 0.8 / 1.2 | 1.0 / 0.5 | 1.0 / 1.0 | 1.0 / 1.0 |
| Stamina max / regen | 60 / 60 | 100 / 40 | 60 / 60 | 100 / 40 |
| Garbage interval / drain | 3 s / 2.5 s | 3 s / 5 s | 3 s / 4 s | 3 s / 5 s |

**Jiawei, Archivist of Stillness**
- A **Undo** (free, 10 charges a round, no cooldown; `model/undo.c`): each
  press takes back the last placed piece and gives it back as the current
  piece. Pressing again steps back one more piece, up to 10 deep.
  - Each step puts back exactly what that lock changed: the board cells (with
    their colours), the piece, hold, the bag and queue, combo, B2B, the stats
    (pieces, lines, attack, max combo, best clear, finesse) and the ability
    charge the clear earned.
  - **Charges:** each undo uses one. A new round or game refills all 10 and
    empties the history; `/cd reset` refills them too. At 0, or with nothing
    to undo, the press whiffs (the fizzle sound, "no undos left" or "nothing
    to undo") and no charge is used. The A box shows the count and one pip per
    charge left; it is shaded at 0.
  - **Cancelled garbage comes back.** A clear whose attack was all cancelled
    is undone with those lines back at the front of the queue, in their old
    packets, and the garbage timer running as if the cancel never happened.
    Lines that arrived after the lock stay queued behind them.
  - **What cannot be undone.** These empty the history, so nothing before
    them can be taken back:
    - a lock that sent lines: the opponent already has them, and putting the
      rows back would let the same clear send twice;
    - garbage landing: the rows it pushed up cannot be lifted out again;
    - a lock that banked a zen line, and the Zen release (they move the
      stack, and the release attacks);
    - a top-out, Forget the Theory's pieces, and the cheats `/clear`,
      `/piece` and a `/godmode` wipe.
  - Stamina spent on a lock is not refunded.
  - Online the undone board, queue, hold and incoming meter reach the
    opponent through the state packets. `linesSent` never goes down, so the
    opponent's garbage is never touched.
  - Bots never use it (`docs/BOTS.md`).
- S **Forget the Theory** (passive): 3 random pieces crash onto his own board
  at match start, one after another (each falls 0.2 s, 0.09 s apart), each
  with its own crash sound, heavier each time. They are never undo targets:
  the history starts empty after them. The game time starts at GO.
  For 0.5 s from GO he cannot place: hard and soft drops wait in the input
  buffer, and his bot or autoplayer (online too) does not move. Moving,
  rotating and holding still work. All three pieces are down by 0.38 s.
- D **Zen** (42 charge): 12 s in which full rows do not clear. Each one
  sinks to the bottom of the board as a **zen line**; the zen lines stack
  there and the rest of the stack sits on them, so the field shrinks from
  below. Rows above a cleared row stay put, rows below it move up.
  - A clear's rows first cancel pending garbage 1:1, as raw lines; those rows
    vanish like a normal clear. Only the rest become zen lines.
  - Garbage that lands during Zen rises from above the zen lines.
  - Clears in Zen still build the combo, but send nothing and get no spin,
    perfect-clear or combo attack.
  - **Release:** when the 12 s run out, D is pressed again, or the zen lines
    fill the field (20), every zen line clears at once and the stack drops.
    The release is one attack of `round(zen lines × damage multiplier)`
    (Jiawei: 0.8 per line, so 10 lines send 8). Like any attack it cancels
    pending garbage first. It adds **no ability charge**, and neither do
    clears during Zen, so a Zen can never pay for the next one. It shows
    as a "ZEN N LINES" callout and can be the match's best clear.
  - The line check runs at once when Zen starts and after the release, so a
    full row never waits for the next piece.
  - From 8 zen lines on, the effects step up a tier (§9).
  - Undo never removes cells from the zen lines: a lock that banked a zen
    line, and the release, empty the undo history.
- Passive: every 30 s, +0.05 damage and defence for the rest of the match.

**Lisa, Librarian of Last Chances**
- A **Foresight** (5 charge, 30 s cooldown): a beam search over the current
  piece and up to 5 queued pieces outlines a T-spin route on her board, each
  cell in its piece colour. A fizzle sound plays if none exists. Bots never
  cast it (`docs/BOTS.md`).
- S **Spike** (12 charge, 20 s cooldown): T-spin attack × 1.5 for 3 s.
- D **Clean Stacking** (30 charge, 120 s cooldown): empties the board. The
  piece queue is kept.
- Passive: after the first 3 bags every bag is an 8-bag with an extra T. The
  bag already shown in the preview is kept, so the queue never changes under you.
- Passive: consecutive T-spins in the same column give +3 charge.

**Blank, Keeper of the Plain Page:** no abilities, no passives.

**Art.** A character has art when `data/art/characters/<lower-case name>/art.txt`
exists (§10). Lisa and Jiawei have it (Jiawei: the "Suizen Wanderer", ink-drop
volley, jade band). Blank has none yet and shows its crest seal wherever art
would go; dropping a folder in needs no code change.

- **Charge** comes from attack (raw lines, before cancelling). Zen sends, the
  clears during Zen and the release, add none.
- The ability bar under the board shows the three abilities with their bound
  keys (A / S / D by default), cost and
  cooldown (Jiawei's A: its undo charges).
- **Spell callouts:** each clear and ult of Jiawei and Lisa has a spell entry in
  `data/spells.txt` (§10).
  - The spell name always shows beside the board, coloured by rarity.
  - Its voice wav plays only when Settings → Sound → Spell voices is on
    (off by default).

## 7. Modes and screens

- **Main menu:** Play Solo, Play Online, Settings, Quit. The menu is a left
  column, worked with the mouse or ↑ ↓ / W S + Enter.
- **Character select:** one duel card per character. A card with art shows
  the full body (neutral) standing on the right, beside the ability rows, with
  the crest as a small badge by the name. Without art the crest is the hero.
- **Play Solo → Just me:** character select, then one centred board with no
  countdown and no garbage. Free practice: no incense fuse and no finale.
- **Play Solo → Vs Bot:**
  - The Bot screen (playstyle, difficulty and the full weight list), then
    character select, then a 3-2-1 countdown. The seven playstyles are
    All-rounder, LST Stacker, 4-Wide, Perfectionist, 6-3 Stacker, Opener Kid
    and Downstacker (`docs/BOTS.md`).
  - The bot plays on its own board to the right.
  - The match stops for both sides when either tops out.
  - Versus rules: the incense fuse (§1) and the festival finale (§5a).
  - **Series** (Bot screen stepper under the rules column: Single game /
    Best of 3 / 5 / 7, saved as `BotSeries`; default Single, which plays one
    game exactly as before). A Bo3/5/7 runs on the online series machine
    (`net/series.c`, `model/botSeries.c`):
    - A "2 - 1  Bo5" record sits right of the match timer, as online.
    - A KO decides the round (a double KO goes to the bot). The round end
      plays (§9 Round end) and a round chip between the boards (ROUND n,
      the score, one pip per needed win, "next round in N", led by "you
      forfeited" after a hold-R forfeit) shows until the next round starts
      at 5 s.
    - Each round then restarts both boards as an online round does: fresh
      boards, stats, garbage and B2B, the 3-2-1 countdown, round-start effects
      (Forget the Theory, all Undo charges), the base damage and defence
      multipliers back (Jiawei's passive grows them only within a round),
      ability charge carried ×0.9 and cooldowns as they are.
      The finale clock starts again from 0:00 and each side gets a fresh fuse.
    - The first side to the needed wins (2 / 3 / 4) takes the series: the
      card turns VICTORY / DEFEAT with the last round's strip and Rematch
      (Enter, the same settings, 0-0) and Menu (Esc) under it. It stays until
      one is chosen. The final card grows out of the chip at 4 s; the
      single game's results card is not used in a series.
    - Esc during a round or between rounds pauses (the score card's clock
      stops too); Quit to menu abandons the series, and the next vs-bot match
      starts at 0-0. Esc on the final card leaves straight away.
- **Play Online:**
  - Login or guest first (§8). Then Host (a 4-letter room code with a copy
    button) or Join (type the code). The lobby keeps the code on a chip with
    its own copy button and has a chat panel (§7a).
  - The lobby shows both names; the host's Start needs a connected player.
  - Online character select shows both picks and the Bo1/Bo3/Bo5 control.
    Both players press Ready.
- **Settings:** a left tab rail (§9) with a live, playable preview board.
  Stacking to the top restarts the preview.
- **Pause:** Esc or Back in a solo or vs-bot match freezes everything and
  shows Resume / Quit to menu. Online has no pause: Esc leaves the match.
- **Match end:**
  - Vs bot and online: the round end (§9) plays on the boards; nothing greys
    out or dims. Solo: the KO hanko lands on the board (no grey, no ring).
  - Solo after 0.45 s, vs bot (Single) after 4 s, a results card slides up
    with time, PPS, APM, sent, max combo and best clear, plus Rematch (Enter)
    and Menu (Esc). When the player lost vs the bot, the KO hanko moves onto
    the card's top edge. The clear callout is hidden while the card shows.
  - Online and a vs-bot series use the series score card instead (§8, §7),
    with a one-row strip of the same numbers.

## 7a. Chat and cheat commands

- **Lobby chat:** a permanent panel in the lobby's bottom-left corner, for host
  and joiner, also between series. The log sits above an always-visible
  "message..." line: click it, or just start typing (with the host popup
  closed). The first line is the system line "Room ABCD · say hi"; joins and
  leaves are logged too. Enter sends and keeps the focus; Esc or a click
  elsewhere leaves the line.
- **Room code chip:** above the chat panel, while in a lobby with a code (and
  for a native host, its address). It never goes away with the host popup.
  The copy button or Ctrl/Cmd+C copies the invite and shows a "copied!" pill
  for 1.6 s. Web invite: `Yomiya room ABCD: <page URL>?room=ABCD`; native:
  the code or host name. Opening the page with `?room=ABCD` puts that code in
  the Join prompt on the Online menu.
- **Match chat:** T (rebindable) opens a slim column at the left edge, with the
  log and the input; `/` opens it with `/` typed (when `/` is not a game key).
  The column fits between the screen edge and the meters/hold (and above the
  stats panel), so it never covers a well, meter, queue, stats, callouts or a
  cut-in band; with a custom layout that leaves no room it does not show.
  Closed, new lines show for 8 s in the column and fade over 1.5 s. Lobby and
  match share one history per series; leaving the room clears it.
- **Online messages:** `MSG_CHAT` on the reliable channel: one length byte and
  up to 120 ASCII bytes. Text is sanitised on both ends (printable ASCII,
  runs of spaces folded, trimmed). Send limit 3 per 2 s ("slow down"); the
  receiver drops past 5 per 2 s. A received line is only text: it is never
  parsed as a command. Settings → Controls → Mute opponent chat hides the
  opponent's lines. Older builds ignore the unknown type.
- **Cheat commands** (solo and vs bot only; typed in the match chat):

  | Command | Effect |
  |---|---|
  | `/help` | lists the commands (not a cheat) |
  | `/send N` | N (1–40) lines into the bot's garbage queue. Solo: refused, use `/garbage` |
  | `/garbage N` | N (1–40) lines into your own queue |
  | `/give N [charge]` | N (1–1000) ability charge, capped at 100 |
  | `/stamina full` | stamina to max |
  | `/nostamina` | toggle: stamina stays full |
  | `/nofuse` | toggle: no incense fuse, yours and the bot's |
  | `/godmode` | toggle: a top-out clears the board instead (hold-R still forfeits) |
  | `/clear` | empties the board, the falling piece stays |
  | `/piece T` | next piece (I O T S Z J L); the bag after it is untouched |
  | `/cd reset` | ability cooldowns to 0, undo charges back to 10 |
  | `/zen` | Jiawei: Zen ready (charge and cooldown) |
  | `/bot pause`, `/bot resume` | freeze the bot |
  | `/speed X` | the bot's pieces per second (0.1–10), stamina off |

  Commands are case-insensitive; a bad argument gets a usage line. Online
  (lobby, character select, match, or any time a peer is connected) every
  `/` line is refused locally with "commands are disabled in multiplayer"
  and never sent. A game where any command ran shows a vermilion CHEATS tag
  on the stats panel and the results card, saves no replay (`replaySave`
  refuses; `replayDump` notes `cheats=1 (not replayable)`) and, being
  offline, never counts toward ELO or profile stats. The next game (rematch,
  restart) is clean again, and `/speed` is undone. In a vs-bot series the
  toggles and `/speed` still end with the round, but the CHEATS tag stays on
  every later round and the final card (so no round of it saves a replay);
  a rematch starts a clean series.
- **Replays and stats, vs bot:** the game never writes a replay or profile
  stats for a vs-bot game, single or series. The in-memory replay (F3 dump,
  `replayDump`) is per game, so in a series per round: each round starts a new
  one with that round's seed.

## 8. Online

- **Transport:**
  - Web: WebRTC peer-to-peer through Trystero (`web/shell.html`). The room
    name is `tetorisu-<code>`.
  - Native: ENet, the host listens on UDP 9000 and the joiner enters an
    address. One reliable and one unreliable channel.
- **Lockstep-style sync:**
  - The host sends the seed in `MSG_START`, so both sides draw the same pieces.
  - Live state (active piece, ghost, queue, hold, meters) goes on the
    unreliable channel every tick.
  - A board snapshot with an FNV-1a checksum goes on the reliable channel
    whenever the board changes, and at least every 60 ticks.
  - Sent lines travel as a running total. Anything stamped with another round
    is ignored, so an old attack never lands in a new round.
  - The state packet ends with the sender's Zen: active, the 8-line tier,
    zen lines banked and time left. These bytes are optional: a packet from
    an older build that ends before them reads as "Zen unknown" (off). The
    zen lines themselves travel in the board snapshot like any other cells.
  - After the Zen bytes come the sender's B2B count and its last surge
    release (a serial and the three segments after cancelling). The lines
    sent total already includes the surge: the receiver carves a new
    release's segments out of the next increase and queues them as their
    own packets. Also optional: an older packet reads as "streak unknown" and
    its lines land as plain garbage.
  - Then the sender's incense fuse (the fraction left, one byte, 255 = no
    fuse running) and its finale: the heat step and its round clock (2 bytes,
    0.1 s). The joiner runs the finale on the host's clock (§5a); both sides
    raise their own rows (the snapshots carry them) and compute the same
    holes from the round seed. Optional too: a packet without the fuse byte
    draws no opponent stick, and one without the clock turns the finale off
    for the round.
  - Last, the sender's garbage landings: a serial (mod 256) and the rows the
    last landing pushed up, then two zero bytes. The receiver plays the
    sender's hurt cut-in when the serial changes (§9). Optional too: an
    older packet plays no hurt band for that side.
- **Series (host-authoritative):**
  - Bo1, Bo3 or Bo5, chosen by either player in character select. The last
    click wins, and the choice locks once a round starts.
  - When a side tops out, the host decides the round and broadcasts the score.
    A double or repeated KO counts once.
  - Between rounds the round end and its chip (§9) play for 5 s
    (`SERIES_SCORE_HOLD`), then the host starts the next round; both clients
    run the beat from the series phase clock, so nothing new is sent. The
    final result card grows out of the chip at 4 s and shows until 8 s,
    then both return to the lobby.
  - Ability charge carries ×0.9 into the next round; cooldowns carry as they are.
- **Leaving:**
  - Back/Esc, closing the tab or a dropped connection cancels the match for
    both. The one who stays sees "opponent left".
  - The host keeps its room code for the next joiner; the joiner returns to
    the Online menu.
- **Accounts (Supabase):**
  - Email + password sign-up and login (password at least 6 characters;
    email confirmation is off).
  - Play as guest: a local session named `Guest-XXXX` that makes no requests.
  - The Profile screen edits the username. The Online menu shows the
    leaderboard (top ELO).
  - Config comes from `data/config.json` (gitignored): `supabaseUrl` and a
    publishable `supabaseAnonKey`. The web build bakes it in.
  - The schema is `tools/supabase_schema.sql`.
- **ELO:** client-trusted, start 1000, K 32. The host reports once per decided
  series. On a mid-series leave the leaver loses a Bo1; in a longer series only
  a strict leader is credited.

## 9. Presentation

- **Festival Night** look (spec: `design-refs/VISUAL_DIRECTION.md`):
  - Indigo sky, lantern strings and a roofline behind every screen, drawn
    procedurally. The Backgrounds setting turns the scene on. A custom
    `data/backgrounds/*.png` replaces it on every screen.
  - **Menu background** (W-450, W-470: `src/view/backgrounds.c`,
    `src/view/menuFx.c`): every menu screen shows the painted plate
    `data/menu/menu_plate.png` (2000x1125, a room looking out over a lake to
    the shrine peak and the moon, four fireworks painted in), cover-fitted;
    the match screens keep the plain stars and roofline (also the fallback if
    the plate is missing). Code overlays bring it to life; everything is
    placed in plate pixels and mapped through the same cover-fit, so it stays
    locked to the painting at every size and aspect.
    - Back to front: the moon's glow breathing; the water (clipped to the lake
      outline, then the plate's railing, dock, inn and bushes redrawn over it
      from a cut-out made once at load, so nothing lands on them): drifting
      shimmer streaks, the floating lanterns' light shivering under them,
      sparkles and glints on the moon's glitter path, and every code firework
      mirrored round the far shore (y 700), squashed to a third, faint and
      rippling; cloud wisps (slate, moonlit rims) drifting left through the
      sky right of the painted T, S and I, thinning to a veil over the moon
      and the gold burst; the painted fireworks twinkle (sparks along their
      rays and trails) and breathe; the floating lanterns flicker; the code
      fireworks; low mist bands over the mountains' foot and the far shore.
      Last, the dark shade behind the button column.
    - Code fireworks: round chrysanthemums (60-70 streaking rays, dotted
      tails) and peonies (fat stars) in gold, red, green, blue, white and
      purple, with a faint rising trail, a core flash, gravity droop, a glitter
      fade and a glow on the sky round them; about 1 in 5 is a katamono with a
      tetromino glowing in the middle in its piece colour (never two in a row).
      Eight measured open-sky spots (round the moon, over the mountains),
      clear of the eaves' lanterns, the fūrin and the painted bursts; bursts in
      a row never share a spot. One every 2-3 beats (1.4-2.1 s) on the menu
      theme's beat (87.5 BPM, 128 beats a loop), a quick double half a beat
      later now and then, a short lull every ten or so. The clock is the
      theme's playback position while it plays (`musicPositionSeconds`), else
      GetTime with the same 87.771 s period; bursts carry on across the loop
      seam.
    - Nothing animated sits left of the calm line, 560 x max(1, min(h/900,
      w/1600)) px (the buttons), except the faint start of the mist; a burst
      takes the next spot that fits right of it, wholly on screen if it can.
    - Graphics preset: Minimal is the plate alone, Low adds the water
      shimmer, the lantern flicker and the mist, Medium and High add
      everything.
    - Pure functions of the clocks over fixed tables and hashed seeds: no
      allocation per frame, no particle state. The soft dot, the cloud wisps,
      the mist and the cut-out are made once when the plate loads and freed
      with it. The painted fireworks are one table (`PAINTED` in
      `menuFx.c`), to delete for a plate without them.
  - A quiet dark well with a faint grid. Soft-bevel pieces in fixed guideline
    colours (`include/view/theme.h`). Slate, hatched garbage.
  - Fonts: Dela Gothic One for display text, Zen Maru Gothic for the UI.
- **Match HUD** per board:
  - PPS / SENT / COMBO left of the board.
  - A stamina candle and a garbage lantern beside the field: one segment per
    incoming line, coloured gold to vermilion by the timer, with a fuse dial
    showing the count.
  - The incense fuse (§1), left of the stamina candle, in versus: a thin
    incense stick on a little ash foot, the visible field's height. It burns
    down from the top with a gold ember and three wisps of smoke rising in the
    part it has burnt. In the last 2 s the ember and the stick glow and pulse,
    gold to vermilion, and a soft woodblock tick (`fuse_tick.wav`) plays every
    half second (the last one higher; only for your own fuse). A fuse lock
    flares the foot. The online opponent's stick follows its state packets.
  - The ability bar below the board; the match timer at top centre.
- **Effects ladder:**
  - Every clear gets a callout beside the board ("T-SPIN DOUBLE",
    "PERFECT CLEAR", then "N COMBO" and the spell name).
  - Fireworks burst behind the board, never over the stack: tier 1 for a full
    TSS, tier 2 for a TSD or tamaya, tier 3 for a TST or PC. A PC also
    flares the sky.
  - Sent attacks fly as comets in the sender's colour to the receiver's lantern,
    except when the clear starts an attack cut-in: its volley replaces the comet.
- **Festival finale** (§5a, `src/view/finaleFx.c`), vs bot and online:
  - Each step warms the playfields: a bottom-heavy amber wash that turns
    vermilion as the steps climb, over each visible field and the meters'
    gutter on its left, and an ember line along each floor. It stays inside
    those rects; there is no full-screen flash. Zen's paper softens it.
  - A step pulses a warm rim around each well for about a second, with the
    taiko roll (`taiko_roll.wav`).
  - The background lanterns' flames grow with the heat: a wider, warmer
    glow, a bigger and brighter flame, a more restless flicker.
  - A small FINALE chip left of the match timer shows the multiplier
    ("FINALE ×1.61") with a lantern flame that grows; its place is kept clear
    of the hanging lanterns all match.
- **Graphics presets** (Minimal / Low / Medium / High / Custom; default High):
  - Presets set bloom, vignette, screen shake, particles and frame rate.
  - Moving any slider switches to Custom. Minimal is a plain render at
    60 fps, good for recording.
  - The fireworks' spark count follows Particles; their rings always draw.
- **Zen** (Jiawei's D, `src/view/zenFx.c`), vs bot and online:
  - The world turns to washi paper for both sides while either side is in
    Zen: the night scene fades under a paper wash, with a faint brushed ensō
    and drifting ink washes. Dark tags stay under the HUD that sits on the
    background (stats, callouts, timer, back button, the online ticker).
  - The Zen player's board is inked: a paper well, sumi-black cells with a
    thin rim in each piece's colour, garbage as grey ink, the ghost as an ink
    outline. The other side keeps its coloured pieces and dark well. Online,
    the opponent's client sees this through the state packet's Zen bytes (§8).
  - On activation the board pops forward (about 8 %, 0.55 s) and its cells
    flash white, then ink in over about half a second. Jiawei's Zen cut-in
    plays big in the middle of his own well at the same time (W-430, see
    Ultimate cut-in below), and his masked face stays in the inked well for
    the rest of Zen. W-480: the same animation also plays in his side band,
    which then holds him with his flute until Zen ends.
  - Each banked row is thrown down: a bright strip slams onto the zen lines
    (0.17 s, rows 35 ms apart), splashes ink and gives a small shake.
  - The zen lines show as a dark indigo slab with a big "N LINES" counter.
    It counts up as each row lands and pops when it rises. Jade sparks
    rise off the slab.
  - From 8 zen lines (the tier): a gold ring flash, gold edge and halo, a
    pure white world, faster gold sparks and darker ink washes.
  - An incense-stick timer burns above the board (jade, gold at the tier),
    with the seconds left. It never covers the well; if the board sits too
    near the top of the screen it moves into the top buffer row.
  - Release: a white flash, every cell bursts into tumbling fragments (zen
    lines as paper, jade and gold), and "ZEN RELEASE · N LINES · +S SENT"
    holds for about 2 s (online, the opponent's total shows without SENT).
  - Containment (both styles): the release fragments, the activation flicks
    and the landing splashes stay in their own board and in the meters'
    column on its left, below the hold. They fall under gravity, glance off
    the edges, settle on the floor just under the board, and are gone within
    0.6 s. They never cross the screen's centre line, the other board, a
    next queue or a hold (a test checks this at every resolution).
  - Cut-ins: the release is one attack event (raw = sent before cancelling),
    so it follows the usual rules: an attack band with volley for a sender
    with cut-in art and 4+ raw lines, otherwise a comet, and the receiver's
    hurt band when 4+ of them land. With 4+ raw lines Jiawei's release fires
    his attack band and an ink-drop volley. Clears during Zen send nothing and
    fire no cut-in.
  - Settings: Particles off drops the fragments, droplets, sparks and ink
    washes (Particles amount scales them). Screen shake off drops the pop and
    the landing shakes. Bloom dims under the paper so it does not wash out.
  - Zen style (Settings → Graphics, Scene): Ink, blended, is the default (also
    for a settings file without the line); Classic is all of the above.
    Ink (`src/view/zenInk.c`) is Jiawei's own look and swaps three things:
    - Activation: a 静 seal (seal red #C8382E, a rough hand-stamped square
      border, uneven ink) slams onto his well, 1.4x to 1x with a slight turn
      in 150 ms, with a small shake. It sits 40 % down the middle of the well,
      as big as fits (62 % of its width); W-430: when his face shows on the
      well (the centre cut-in plays, or the well keeps his masked face), it is
      the painting's seal instead, a third of the stage's width, on the
      stage's lower right (inside the well, clear of the face). With his Zen cut-in up (W-400) the slam
      waits so the seal lands at 0.38 s, on the cut-in's frame-3 beat, with
      its stamp thump: one beat, not two. Without the cut-in (cut-ins off, no
      room for the band) it lands at 0.15 s as before. It holds, then fades over 0.5 s to a 15 %
      watermark under the stack for the rest of Zen. It replaces the small
      "zen" label. The glyph comes from Dela Gothic One (subset with U+9759);
      the seal and the hanko are baked once on the CPU into textures.
    - Release burst, blended: exactly half of the fragments are Classic's
      tumbling cubes in their true colours, the other half sumi splashes
      (blobby, with spikes, flung droplets and a running drip), drips, torn
      cream washi (mostly from the zen lines) and jade flecks. The kept cells
      are shuffled and half of them go each way, so the two mix through the
      stack. Same containment and 0.6 s as Classic.
    - The end: 0.12 s into the release the 静 seal slams down again, a touch
      bigger and turned the other way; 0.2 s after it lands the hanko (a red
      box with a rough edge and a knocked-out inner line) stamps "N LINES /
      +M SENT" in cream. They sit like a painting's signature and seal: the
      hanko in the upper middle of the well, the seal under it to the right,
      both inside the well. Both fade out by 1.45 s. The gold counter in the
      bank stays.
- **Piece symbols** (Settings → Colours, off by default): a faint mark per
  piece type on every cell, as a colour-blind aid.
- **Audio:** a Japanese festival palette rendered from CC0 recordings
  (`tools/audio/SFX_DESIGN.md`). Combo steps climb a
  pentatonic zither scale. Each banked zen line plays the next note of a
  pentatonic zither scale, capped 17 semitones up and a little quieter as it
  rises; a multi-line bank plays one chord.
- **Music (W-410):** one track, the menu theme (`data/music/menu.ogg`,
  OGG Vorbis, 87.8 s, levelled to −16 LUFS, peak −2 dBFS), streamed and
  looped whole from 0 (`src/shared/music.c`).
  - It plays on every menu screen: main, solo, vs bot, character select,
    online, login, profile, the lobby, online character select and Settings.
    Matches are silent, the countdown, round end and results card included.
  - A match starting fades it out over 0.6 s, then the stream stops. Back on
    any menu it starts again from 0 and fades in over 1.0 s. Moving between
    menu screens never restarts or ducks it.
  - Its gain is 0.50 × Music volume / 100 (the SFX run at 1.0), so the
    default 60 (gain 0.30) sits under the hover and click sounds. At 0
    nothing streams.
  - Web: the browser holds audio until the first gesture. miniaudio unlocks
    on the first click or tap, `web/shell.html` on the first key; the fade-in
    waits for that. Focus loss does not pause it (the SFX don't pause either).
- **Clear sounds:** one sound per clear, by type (`clearSfx` in
  `src/model/tetorisuLogic.c`). A tetorisu (4+ lines, an I-spin quad
  included) has its own sound; a full T-spin single, double and triple each
  have their own, rising with the lines; T-spin minis and other pieces' spins
  with lines keep the generic spin sound; plain singles, doubles and triples
  each have their own. A perfect clear adds its own sound on top. Loudness
  rises with the attack: single < double < triple < spin minis and the
  T-spin single < tamaya ≈ T-spin double < T-spin triple < perfect clear
  (`tools/audio/loudness.py`). All follow SFX volume. In Zen a clear plays
  the zen-line notes instead, and the release its own big sound:
  a glass shatter on the burst, a firework boom when the end seal lands and
  a crackle after it, in four sizes by the lines released (1-4, 5-7, 8-15,
  16+). It replaces the cancel chime. In Ink each 静 seal and the hanko land
  with a dull stamp thump.
- **Combo-break gong:** when a combo of 2+ clears that sent more than 10
  raw lines (before cancelling) breaks, the placement that clears nothing
  plays the gong (`bigattack.wav`) over the thunder. Single clears never play
  it, however big.
- **B2B lantern** (spec: `design-refs/SURGE_HUD.md`, `src/view/surgeFx.c`),
  vs bot and online, each side:
  - A paper lantern hangs from the bottom of the side's next queue on a 2 px
    cord. It sits in its own slot (the next panel's width + 8, from 6 px under
    the panel to the bottom of the well) and is anchored at the slot's bottom.
    It shows "B2B ×N" from ×1. When the slot is too small for 0.6× size, a
    "B2B ×N" chip on the stats header row shows it instead. Solo has none.
  - Tiers by N: ×1-3 unlit grey paper, ×4 gold, ×8 orange, ×12 vermilion,
    ×24 the character's colour with its seal (兆 Lisa, 静 Jiawei). Each tier
    is bigger and brighter. The tassel is the character's: Lisa a gold thread
    with a T-piece charm, Jiawei a jade bead, Blank vermilion.
  - Animations: drops in on ×1, the number rolls and pops on each tick,
    tier-ups grow it with a white flash and a spark ring (T3+: a small shake
    of the lantern, never the screen; T4: the seal stamps on), an idle sway
    and flicker with embers from T2, and a fizzle (dims, drops, fades) when a
    streak below ×4 breaks. KO or round end fades it in 0.3 s; a new round
    hides it at once.
  - Release: the lantern flares and pops into paper shards. Three firework
    comets, one per segment, launch 100 ms apart. They rise up the slot's
    outer edge, cross the volley lane above both boards and drop down the
    opponent's gutter onto its garbage meter, so they never enter a well. A
    segment that was fully cancelled hops back to the sender's own meter. The
    comets are cosmetic: the garbage is already queued when they launch. If
    the breaking clear also starts a cut-in band, the band plays without its
    volley, the ordinary attack comet is skipped, and the opponent's hurt
    band waits for the first comet to land.
  - Settings: Particles off drops the sparks, embers, shards and rings (comets
    keep a 3-dot trail), Particle scale scales their counts, Shake off stops
    the lantern shake, Glow off removes the halo (Zen paper halves it).
  - Sounds (`gen_festival.py`): a woodblock tick pitched up a semitone per
    step (`surge_tick0..12`), a cue at each tier (`surge_tier1..4`), three
    launch thumps with rising whistles, a crackle when each comet lands
    (`cancel.wav` for a home hop), and a soft muted drum for a fizzle.
- **Characters in a match** (`src/view/duelFx.c`): no portraits. A character
  appears in a match only in its cut-in bands, as a watermark in its well,
  and (W-430) in its ultimate's centre cut-in on its well. While Jiawei's Zen
  is on, every place his face shows uses his masked `ult_bust`: the inked
  well, his held Zen band (W-480), and any band he plays meanwhile (a hurt band, without the stars'
  usual face spot: they use `ult_bust_face`). The round end's KO and win
  poses are poses, not faces, and stay as they are.
  The full body is on the char-select duel card and beside the results card.
  There is no danger state.
- **Character in the well** (`drawWellCharacter`, `src/view/charArt.c`), vs
  bot, online and solo (the player's character):
  - A faint wash of the character's identity colour (7% alpha) over the well,
    under the grid, the stack, the ghost and the active piece.
  - Characters with art add a watermark: the neutral full-body pose, baked once
    to a white mask, tinted toward the identity colour and drawn at ~9% alpha,
    fitted to the well height and clipped at its sides.
  - Jiawei has the tint only until `data/art/characters/jiawei/` exists; then
    his watermark appears with no code change. Blank and "no character" draw
    nothing, the same as before.
  - Settings: Graphics → Character in board (on by default) turns both off.
  - On a board inked by Zen the paper covers the wash and the watermark as it
    inks in; they return as it fades. The other side's well keeps its own.
  - W-400: on that paper, a character with an `ult_full` pose shows it as a
    faint watermark in its deep band colour (24 %, fading with the ink), under
    the 静 seal's watermark and the stack. Same gate: Character in board.
  - W-430: a character with an `ult_bust` (Jiawei: straw hat, fox mask down,
    shakuhachi up) keeps that face instead, for exactly as long as Zen lasts:
    the bust on the ultimate's stage (below), where the centre cut-in played,
    baked to an ink silhouette in a deeper shade of its band colour at 52 %
    (scaled by the ink), its lower part fading out, under the grid and the
    stack. While the centre cut-in plays it waits under it and settles in as
    the cut-in fades (0.84-1.20 s). Its eyes (`ult_bust_eyes`) breathe a small
    jade glow (a 2.4 s pulse), off with Particles off. When Zen ends it goes
    with the ink (about half a second) and the neutral watermark comes back.
    Online the peer's face follows its Zen bytes.
- **Cut-in bands** (spec: `design-refs/CUTIN_SPEC.md`), vs bot and online,
  for characters with cut-in art (both poses and a projectile):
  - Attack (1.28 s, closes from 1.10 s, the spec's 1100 ms hold): a line clear
    whose raw attack, before cancelling, is 4+ lines. A perfect clear counts by
    its attack value. Spells do not trigger a band. A slanted band wipes open in
    that side's slot (the HUD column under the clear callout), the attack pose
    slides in, and 5 T-pieces leave the book 60 ms apart, from 350 ms.
  - The volley never crosses a well. Each piece rises up the sender's outer
    gutter, crosses the strip above both boards (under the timer, above the
    holds and next queues), drops down the receiver's gutter and lands on the
    receiver's garbage meter, at the top of its lit stack, with a sparkle.
    Flights are 360 ms, so the last piece lands at 950 ms. The lantern bodies
    hang down to ~y 83, so pieces shrink to 10 px while they cruise (thrown far
    off) to pass under them. A piece shrinks again as it lands.
  - Blocked: when cancelling ate the whole attack, the volley makes a short
    hop onto the sender's own meter and sparkles there.
  - Hurt (1.08 s): 4+ garbage rows land on that side's board at once, at the
    moment the queue lands (after cancelling and the defence divide). Lines
    that are only sent or queued never trigger it, so a fully cancelled
    attack never does, and neither do the finale's rising rows. Online the
    opponent's band follows its landing bytes (§8), never its queue. If an
    attack volley is flying at it, the band waits for the first piece to
    land, then flashes and knocks the pose back with impact stars.
    (Before W-390 it fired when 4+ lines were sent at that side, at
    queueing, even if they were then cancelled.)
  - A band never covers either live well: it lives only in its slot, which is
    checked at every resolution and block size; so is every volley path. A
    repeat trigger restarts the hold without a new wipe.
  - Online, the opponent's raw attack is not sent, so its attack band uses the
    lines it sent after cancelling (no protocol change).
  - Purely visual: bands never block input or change timing. Solo has none.
  - Settings: Graphics → Character cut-ins turns them off. Particles off (as in
    the Minimal preset) drops the speed lines and trails; screen shake off
    drops the band shakes.
  - **Ultimate cut-in** (W-400, `cutin_ult` in art.txt; Jiawei's Zen
    activation; W-430: in the middle of his well): when a side's Zen begins,
    for the local player, the bot and the online opponent (from its state
    packet's Zen bytes, §8; no protocol change), once per activation. A
    limited animation with hard cuts, no crossfades, played big on that
    side's own well (W-480: and in the side band as well, on the same clock;
    see the held Zen band below):
    - The stage (`charArtUltStage`): a square as wide as the well (at most
      62 % of its height), centred across it, the face spot 44 % down it and
      35 % down the well, always inside the well. Each frame is drawn 1.22x
      the stage (the busts' margins are empty) with its face
      (`cutin_ult_face` / `ult_bust_face`) on the face spot, clipped to the
      well, its lower 30 % fading out so there is no hard cut across the
      well. It draws over the stack and under the active piece and ghost,
      inside the board's activation pop.
    - 0-60 ms it inks in on a soft wash of the well's paper; the bust grows
      from 92 % to full size round the face (ease-out, 140 ms).
    - Frame 1 (mask on the side of his head, reaching for the hat) to 210 ms;
      frame 2 (hat coming up, mask coming down) to 360 ms, squashed to 97 %
      height for the first frame drawn after the swap.
    - 360 ms frame 3 (hat on, fox mask down, shakuhachi raised): a 35 % white
      flash over the stage fading in 80 ms, and an ensō brushed round his
      head in 100 ms (his trail sprite drawn along the circle, heavy to a dry
      tail). 380 ms: the 静 seal lands on the stage's lower right (Ink style,
      above), like a painting's seal.
    - 600 ms (with an `ult_bust`): a hard cut to his masked face, whose eyes
      light up (a jade glint on each, flaring then settling).
    - 0.84-1.20 s it settles into the paper: it fades out while the inked
      well's masked face fades in under the stack (Character in well, above).
    - Priority: while it plays, an attack band of that side does not start
      (its comet flies instead) and a hurt band waits until it has gone. It
      replaces an attack or hurt band already up; an attack band's volley
      pieces not yet out leave at once, 60 ms apart. The round end fades it
      out like the bands close and no new one starts after the KO.
    - Purely visual: Zen starts at once, as before. Character cut-ins off:
      none (the well's face and the seal still come with the ink). Particles
      off: no flash, ensō or eye glow. A character without `cutin_ult` (Lisa,
      Blank) never plays one; one without `ult_bust` holds frame 3 to the end
      and its well falls back to `ult_full`, or to nothing.
  - **Held Zen band** (W-480, `drawZenBand`): when the ultimate cut-in starts,
    the side band opens in that side's slot too, in the attack and hurt
    bands' frame: the jade band wipes open (60 ms) with its speed lines, the
    bust slides in from the outer edge (140 ms, ease-out), face 42 % down
    the band so the hat fits.
    - Its frames cut at the same t as the centre's (`cutinZenBandFrame`, the
      centre's `cutinUltStageFrame` while that plays): frame 1, frame 2 at
      210 ms (a one-frame squash), frame 3 at 360 ms with a 35 % white flash
      over the band and an ensō brushed round his head, the masked face at
      600 ms with its eyes lighting up. The 静 seal lands once, on the well
      (Ink style), never in the band.
    - Then it holds, instead of sliding out: the masked face (straw hat, fox
      mask, shakuhachi up), or frame 3 for a character without an
      `ult_bust`, for exactly as long as Zen lasts. The speed lines stop when
      the centre has settled (1.20 s), and the ensō fades to a faint ring
      behind him. Held, it breathes: the bust sinks 1.5 px and back every
      4.2 s (downward only, so its cut edge never shows), and the eyes'
      jade glint pulses in step with the well's face (2.4 s). Both off with
      Particles off.
    - When Zen ends (the release, the timer, D) the bust slides out and the
      band wipes shut in 0.18 s, as the other bands close. Online it follows
      the peer's Zen bytes (no protocol change); a packet without them
      closes it too.
    - Other bands during Zen: while the centre cut-in plays, the priority
      above stands (no attack band, a hurt band waits). After it, an attack
      or hurt band of that side takes the open band in place (no new wipe;
      it shows the masked face, the attack's volley still flies), and at the
      start of its close the held pose cuts back with a one-frame squash: the
      slot is never empty while Zen is on. If Zen ends under such a band, that
      band closes as usual and takes the slot with it. The release's own
      attack band (4+ raw lines) lands on the band in the same way: his attack
      pose cuts onto the open band (no new wipe) and closes it as usual. Chosen over hiding
      those bands: a big attack or a big hit during Zen still reads at a
      glance, and the held pose returns at once.
    - The round end (W-391) closes it with the other bands at the KO; no new
      one starts after it, and a new round or series round starts empty.
    - Gates: Character cut-ins (off: no band; turning them on mid-Zen does
      not start one), a side without a slot shows only the centre, Particles
      as above. Lisa, Blank and none never have one.

- **Round end** (vs bot and online; W-391, `view/roundEnd.c`, design
  `ROUND_END_SPEC.md` "The last firework"). One beat from the KO, on the
  boards, with no dimming. Clock: vs bot the time since the KO (it stops
  while paused), online the series phase clock. All of it is cosmetic: the
  boards' model cells stay as they are; the beat draws a copy of them.
  - 0 s: a don and a small shake; the cut-in bands end; the active pieces,
    ghost, lock flash and garbage warning go.
  - The loser's stack tips (to 0.18 s), launches up its well as one shell
    (to 0.62 s) and bursts at the top of the board in a ring, paper cells
    and confetti, which stay in a column 3 blocks either side of the well.
    Particles off: it slides up and fades, the burst at 0.48 s. The burst
    sound starts 0.27 s early so its boom lands on the burst.
  - The winner's field clears with a sweep from the bottom (0.56-0.88 s).
  - KO pose (or medallion) falls into the loser's well at 0.70 s, the
    vermilion KO hanko stamps at 0.98 s with a small shake; win pose (or
    medallion) rises in the winner's well at 0.82 s (mirrored on the right
    board), the WIN tenugui drops over the winner's board at 1.06 s, kept
    within the board so it never covers the meter, hold or next queue.
    Speech bubbles at 1.00 / 1.18 s from art.txt `line_win` / `line_ko`
    (Jiawei "Breathe." / "…Again.", others "Yes!" / "Aww…"; a forfeit's
    loser says "Next time!"). A character without art gets a medallion.
  - Fireworks behind the winner at 1.06, 1.5 and 2.1 s (and the final round
    of a series at 4 s); confetti rains on the banner.
  - "Character in board" off: no poses, medallions or bubbles. Reduced
    effects: no particles (plain launch), Minimal: no banner breeze.
  - Series between rounds: the 280×150 round chip in the gap between the
    boards (the nearest free spot to the spec's, smaller if it must be) from
    1.15 s; the beat fades out from 4.75 s; the next round at 5 s. Final
    round: the VICTORY / DEFEAT card grows out of the chip at 4 s.
  - Single game vs bot: the results card at 4 s; the hanko presses onto
    it when the player lost. Solo keeps its card at 0.45 s.
  - Sounds: `roundend_don`, `_launch`, `_burst`, `_sweep`, `_ko`, `_stamp`,
    `_win`, `_pop` (`tools/audio/gen_festival.py`); each plays once.

## 10. Settings and data files

**Settings tabs** (all fields always visible, each in exactly one tab):

| Tab | Fields |
|---|---|
| Display | Resolution, frame rate · board start X/Y, opponent X, grid width/height, block size |
| Graphics | preset, glow, bloom brightness, vignette, screen shake + strength, particles + amount · backgrounds, character cut-ins, character in board |
| Sound | voice volume, spell voices, sfx volume, music volume (0–100, default 60) |
| Handling | DAS, ARR, finesse sound |
| Controls | every key binding: hard drop, soft drop, slow soft drop, moves, rotations, Ability 1 / 2 / 3, hold, Restart / forfeit and Chat (default T) · Mute opponent chat. Its 15 rows pack to 33 px (a tab that would overflow the list shrinks its rows, never below 28 px). |
| Colours | ghost alpha, piece symbols, garbage blink |

Tab / Shift+Tab switches tabs, unless Tab is bound to a game key. Block size
is clamped so the board, the vs-bot row and the preview always fit the
window. The web canvas is fixed at 1600×900.

**Data files** (read relative to the working directory; the web build preloads `data/`):

| File | Contents |
|---|---|
| `data/settings.txt` | `Key=value` lines for every setting (key binds: `HardDrop`, `SoftDrop`, `SlowDrop`, `MoveLeft`, `MoveRight`, `RotateLeft`, `RotateRight`, `Rotate180`, `Ability1`, `Ability2`, `Ability3`, `Hold`, `Restart`, `ChatKey`, as raylib key codes), plus `BotDifficulty`, `BotPreset`, `BotRoster`, `BotSeries` (1, 3, 5 or 7; anything else reads as 1). `MusicLevel` is the music volume, 0–100 (default 60); the retired 0–1 `MusicVolume` of the old music is ignored. Missing keys fall back to defaults; unknown or retired keys are ignored. Web: localStorage. |
| `data/characters.txt` | `[character]` blocks: stats and bot ability policy. Read-only in game. |
| `data/spells.txt` | `[spell]` blocks: `characterId`, `event` (`single`, `double`, `triple`, `tetorisu` (the tamaya; key kept), `tspin`, `tspin_mini`, `perfect_clear`, `full_cancel`, `ult`), `spellName`, `rarity` (`common`/`rare`/`epic`/`legendary`), `sfx` (a wav in `data/sounds/`, or a comma list of variants: each play picks one at random, never the same twice in a row). Numbered drop-ins: an entry `x.wav` plays from `x_1.wav`..`x_8.wav` when any exist, else from `x.wav` (Lisa: tamaya ×3, tspin ×3, hurt ×3, big_attack ×3). Voice-only events with no row and no callout use `spell_c<id>_<event>.wav` the same way: `hurt` when garbage lands (at most once per 1.5 s), and `big_attack`, which replaces the voice of a clear that sends 5+ lines (the callout stays; tamaya and perfect clear keep their own lines). All voices follow Settings → Voices and the Voice volume. Lookup falls back `tspin_mini` → `tspin`, then to character 0, then to `*`. |
| `data/openers/*.txt` | The bots' opener book (format: `design-refs/openers/FORMAT.md`; built by `tools/openers_ship.py`). |
| `data/weights/sixthree.txt` | Learned weights of the 6-3 Learned bot (`tools/TUNE63.md`). |
| `data/sounds/*.wav` | Generated sound effects. |
| `data/music/menu.ogg` | The menu theme (W-410), streamed. |
| `data/shaders/*.fs` | Bloom blur and grade passes (`*_es.fs` for the web). |
| `data/fonts/` | Subset OFL fonts and their licences (`tools/subset_fonts.sh`). |
| `data/art/characters/<name>/` | A character's art, built by `tools/art/prep_character_art.py` from an export folder. `art.txt` names the full-body sheet (`full`, `full_frame`, `full_cols`, hat and feet lines `full_top` / `full_feet`), the cut-in poses, launch and face points, band colours, the effect sprites and the round end's bubble lines (`line_win`, `line_ko`). Sheets are 3×2 grids, row-major: neutral, attack, hurt, danger, ko, win. Optional (W-400): `cutin_ult` (1-3 bust files, space-separated, the ultimate cut-in's frames), `cutin_ult_face` (the face in them, image fractions; default 0.50 0.42), `ult_full` / `ult_full_top` / `ult_full_feet` (the standing ultimate pose, one frame the size of `full_frame`). The tool writes them when the export has an `ult/` or `zen/` folder with `<name>-<folder>N-bust.png` and `-full.png`. W-430: `ult_bust` (the face the ultimate keeps, a bust framed like the cut-in busts), `ult_bust_face` (its face, image fractions; default 0.50 0.44) and `ult_bust_eyes` (x1 y1 x2 y2, where its eyes glow; optional), from `<name>-<folder>-masked-bust.png`; `<name>-<folder>-masked-full.png`, when present, is the `ult_full` pose. |
| `data/art/fx/roundend-*.png` | The round end's KO hanko, WIN tenugui, confetti and medallions (from `design-refs/sprites/roundend/`). |
| `data/config.json` | Supabase URL and publishable key. Gitignored, never committed. |
| `data/session.txt` | The saved login session (native). Gitignored. |

## 11. Quality gates

- `./build.bash` and the CMake presets build on Linux; CI builds Windows and
  macOS (`.github/workflows/`).
- `./test.bash` runs the suite plain and under ASan/LSan, and fails on any
  failed check, leak or memory error. It also checks that the tests leave
  `data/characters.txt` untouched, and, when `web/out/` exists, that the wasm
  bundle holds the publishable key and no secret key.
- Every on-screen element is registered in `src/view/layout.c`. The layout
  sweep test fails on overlaps or off-screen rects on any screen.
- Removed features stay removed: tests fail if "parry", "last stand" or
  "heartbeat" reappears in source or data files without the removal marker.
