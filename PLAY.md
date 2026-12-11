# PLAY.md — Granadad: The Darkstreets

How to start it, how to build a character, what topic/tone dialogue is, how
to find and finish a piece of faction work, and an honest account of what is
fun and what is not.

Written against `0.10.0`, commit `dc47aab` — the build that added character
creation (a calling, the quiz, your own sheet, or the Devin and Hesk quick
starts) *wired into your actual playable skills*, the "TELL ME ABOUT" topic tree, the district map, and the second
and third radiant-quest content packs. It has not been rewritten for every
build since: `granadad.exe --version` names the build you have.

---

## 0. `dist\granadad.exe` is whatever your last gate run built

`dist\` is not in git. `dist\GATE-STAMP.txt` names the commit and the number of
ctest cases of the last gate run on your machine; this document no longer
quotes either, because the numbers it used to carry (commit `dc47aab`, 679
cases) went stale as soon as the next commit landed. Rebuild any time with:

```
powershell -ExecutionPolicy Bypass -File .\scripts\gate.ps1
powershell -ExecutionPolicy Bypass -File .\scripts\verify-windows.ps1
```

(`gate.ps1` is `docker compose run --rm --build build` with the commit you are
on stamped into `dist\GATE-STAMP.txt`; the bare compose command works too and
stamps `unknown`.)

The screenshots in this document live in `docs/frames/`. They were captured
by earlier builds, before the 3D world became the default view on 2026-09-11,
so the world they show is the older software-drawn one (that renderer, and its
`--2d` flag, were removed in phase 7 of `docs/design/OBLIVION-PLAN.md`; the
world is the 3D one now, lit per pixel); the HUD and the screens around it are
the ones the game still draws. Each is one `--screenshot=` flag away on your
own build — see the repro commands at the end of §7.

---

## 1. Start it

```
.\dist\granadad.exe
```

No arguments, no launcher, no config file. It opens a window on the Docks of
Granadad at eight in the morning. **First frame is character creation**, not
the casebook — see §2.

**Sanity checks that need no window:**

```
.\dist\granadad.exe --selftest     # nine integer primitives, no display needed
.\dist\granadad.exe --version      # which binary you are holding
.\dist\granadad.exe --help         # every flag, and there are a lot of them
```

---

## 2. Character creation, start to finish

Five rows, one screen, UP/DOWN to move and ENTER to pick. The top three are
the Daggerfall flow's own doors — make your own; the bottom two are quick
starts:

![A NAME FOR YOURSELF: take a calling, answer for yourself, walk your own path — or the Hesk and Devin quick-start sheets (this frame predates the rename and still reads GABRI)](docs/frames/chargen/after-origin-960.png)

**TAKE A CALLING** lists the ward's nine trades — Dockhand, Deckhand, Watch
Runner, Netter, Mudlark, Roof-Tenant, Almsbearer, Stallkeep, Copy-Clerk, each
a full pre-authored Primary/Major/Minor sheet out of
`content/raws/chargen/callings.json`, previewed whole in the middle of the
screen while you hover it:

![The nine-trade roster, Netter hovered, its whole sheet previewed](docs/frames/chargen/after-calling-960.png)

**ANSWER FOR YOURSELF** is the ward's ten questions — second person, three
defensible answers each, answer order shuffled per question so the axes can't
be pattern-marked. Three identity meters (HAND / MUDLARK / DISCIPLE) fill as
answers land, and the hovered answer is always spelled out in full mid-screen:

![Question five of ten, the meters at a mid-quiz tally](docs/frames/chargen/after-quiz-960.png)

Ten answers become a verdict card — the tally in the header, the offered
trade's whole sheet previewed under it. **The verdict is never a trap**:
`TAKE THE CALLING` or `ANOTHER TRADE`, which drops you on the roster to pick
by eye instead:

![The ward's verdict: HAND 5 MUDLARK 3 DISCIPLE 2 — Deckhand, take it or choose another](docs/frames/chargen/after-verdict-960.png)

Either way you then answer for your past — **the twelve-question biography**
(`content/raws/chargen/biography.json`), each answer moving real levers:
skill deltas, the starting purse, faction standing (zero-sum, enforced at
load), seeded dispositions with named notables, starting heat, hpMax. The
first question also offers `A PAST AT RANDOM`, Daggerfall's own option:

![B4 — the Watch knows your face because…](docs/frames/chargen/after-background-960.png)

All three doors converge on the same review screen with the result
pre-designated — and everything the sheet can't hold (coin, heat, standings,
seeds, hpMax) rides `CreationResult::effects` to the boot seam and is applied
once through the engine's own setters:

![The convergence: a taken Netter reviewed on the customize screen](docs/frames/chargen/after-review-960.png)

**DEVIN and HESK are quick-start sheets** — fixed and hand-authored out of
Eli's own BG3/Divinity: Original Sin 2-style origin templates, not something
you spend points on, and they skip the quiz and the biography entirely. **You
are never Gabri.** Gabri is the Wielder of the Flame and your master; you're
his apprentice, whichever row you pick. HESK is an apprentice he trained, on a
sheet cut the way he'd cut it (blade and grit up front) -- it's the old GABRI
row, renamed per the owner's 2026-12-10 ruling, same build. The DEVIN row
starts you on Devin's own. Pick one and the next screen shows the real skill sheet
pulled straight out of `content/raws/companions/devin.json` or `hesk.json`,
read-only (`gabri.json` is Gabri's own sheet, and the one Hesk's is copied
from):

![Devin's fixed sheet: SIDEARMS 30, SKYRUNNING 30, CRACKSMANSHIP 30, and nine more, paged](docs/frames/s10-14-chargen-devin.png)

The top band says **"A FIXED SHEET — NOT ADJUSTABLE HERE"** the moment you
land on one, so trying LEFT/RIGHT on a row and having nothing move is not a
bug — you were told why before you tried. Devin is three Primary skills
(Sidearms, Skyrunning, Cracksmanship), three Major, six Minor, all citing a
line of the novel in `docs/lore/`. Hesk's sheet is the same shape, built for
a different read of the character (Bladework and Channeling where Devin has
none of either). Press `0` to page to the rest — the row list runs to twelve
skills plus four derived attributes.

**WALK YOUR OWN PATH is the point-bought path** — Daggerfall's own
Primary/Major/Minor sheet, for real, with the difficulty dagger's readout in
the status line (`DAGGER +0 PACE X1.00` — the Q8 advancement multiplier is
live in the sim; the advantage shop that would move it is priced in
`docs/design/CHARGEN-DAGGERFALL-DRAFT.md` §5 and awaits sign-off, so the
points stay honestly at zero):

![The custom builder: slots and points](docs/frames/chargen/after-customize-960.png)

`NAME` (type it — letters, spaces, hyphens, apostrophes, sixteen glyphs), then
`LOOK` (LEFT/RIGHT cycles eleven of the ward's own sprite types — the same
vocabulary the six hundred and fifty-odd bodies in the street are drawn out
of, so a custom apprentice is not a seventeenth kind of person the game invents
just for you), then one row per skill (LEFT/RIGHT steps
NONE → PRIMARY → MAJOR → MINOR → NONE, refused the instant a tier is full —
three Primary slots, three Major, six Minor, exactly like Devin and Hesk's
fixed sheets), then four attribute rows spending a shared point pool. `BEGIN`
is greyed until you have typed a name; it does **not** require every slot
filled, so you can start with an unfinished sheet on purpose. The first
`BEGIN` a make-your-own path presses routes through the biography once —
sheet, then your past, then back here to review, the doc's own order — and
the second one starts the game.

**What actually happens when you press BEGIN:** the game opens on the
Tarwalk with your name and your look, and **your built sheet now reaches
your actual playable skills** — `run_client()` writes `chosen.chargen.apply()`
/ `chosen.companion.applyStartingSkills()` straight into
`session.tavern().dialogue().skills()`, the one live `SkillTrack` every
mechanic in the build reads — and then applies your biography's effects,
once, through the engine's own public seams: the purse the barter verbs
move, direct faction-row seeds, `SocialLedger::seed` for the named notables
who already know you, starting heat, hpMax, and the dagger's Q8 multiplier
onto how fast every skill grinds. A Devin who took Cracksmanship at Primary
opens a lock measurably faster than one who never touched it, tonight, in
this build — not cosmetic. (Attribute points are the one thing left
uncrossed on purpose: nothing downstream reads them yet, so wiring them
would mean inventing a mechanic, not closing a seam.)

---

## 3. The first ten minutes

You are on the **Tarwalk**, looking west, the Gilded Gull on your left, the
harbour open on your right. It is eight in the morning and six hundred and
fifty-odd people are already at work — posts at the warehouses, appetites
that get worse as the day goes on, a Watch that changes shift at six. They
keep those hours whether you watch them or not.

![The Tarwalk at eight in the morning](docs/frames/s10-11-morning.png)

**Every one of them will talk to you.** `E` on anybody standing in front of
you, anywhere in the district — not just the Gilded Gull's own cast.

The notes are open on your first frame:

> A BODY CAME UP AGAINST THE OUTFALL GRATE AT LOW TIDE.
> THE MISSION TOOK IT IN FOR RITES.
>
> `? THE BODY`

**Walk, and the notes put themselves away.** They never open again on their
own.

**WASD** moves, the **mouse** looks, **shift** sprints, **ctrl** crouches,
**space** jumps, **E** talks. **There is no climb key** — walk into a ledge
under about 2.7 m and you climb it, hands full, half a second of hauling.
`V` still lines up a deliberate climb or leap if you would rather aim one.

**Sprinting, climbing, swinging and casting all spend the same wind** — the
amber bar tucked under your health. It comes back while you are easy, slower
while you are walking, and faster as VIGOR and GRIT grow. Run it dry and the
sprint drops to a jog and the walls stop being climbable until you get your
breath back; a tired swing whiffs more and a tired link slips more. Your four
attributes finally do their work here: MIGHT lands harder, AGILITY moves and
climbs cheaper, VIGOR carries the pool, WIT steadies the cast and cools the
link sooner.

**And a held crafting now tunes them.** Cast *Steady the Hand*, *Set the
Shoulders* or *Clear the Head* and the point it lends is real for its whole
quarter-hour — cheaper climbs, a bigger pool, a sooner link — with its own
countdown row in the top-right stack. Recasting refreshes the clock; sleeping
runs it out. The warmth rows still refuse honestly: nothing in the ward reads
heat on a body yet, and a success toast over a no-op is a lie.

Nine verbs are the rest of the game, and the pad has the same nine (`docs/design/CONTROLS-SPEC.md` is the whole table):

| | |
|---|---|
| **`MOUSE1`** | **swing.** Hands down, one press brings them up and hits whoever is in front of you. Hold it to swing hard. `RT` on a pad. |
| **`MOUSE2`** | **guard.** Held. `LT` on a pad. |
| **`C`** | **cast** what the grimoire has readied. `RB` on a pad. |
| **`E`** | **use whatever is in reach.** Talk, open, lift, pick, rob, look, by your stance and what you face. Fists up and nothing in reach, it lowers them. `A` on a pad. |
| **`LCTRL`** | **sneak.** Tap or hold. `B` on a pad, and `B` backs out of every page. |
| **`SPACE`** | **jump.** `Y` on a pad. |
| **`LSHIFT`** | **run.** The stick does it on a pad. |
| **`J`** | **your notes.** The sheet, the pack (wear or use items, including the Ring of Illusion guise picker), the chart, the letters, and the casebook (`I` jumps to the journal index). `[` and `]` page on past them to the ward map and the grimoire. `D-pad up` on a pad, `LB` `RB` to page. |
| **`ESC`** | **pause.** Resume, wait, controls, settings (volume, effects, music, day length, mouse/key bindings), save, load, quit. `START` on a pad. |
| **`M`** | **the ward map.** A full-screen top-down plan of the whole district. Your own position and facing are the light wedge. `M` or `ESC` closes it. On a pad it is a page of your notes, one `RB` past the casebook. |
| **`TAB` / `PgUp` / `PgDn`** | **in conversation:** `TAB` or `LEFT`/`RIGHT` moves the keyword cursor across highlighted words in a reply, `ENTER` asks the focused word, `1`-`9` still pick topic rows, and `PgUp`/`PgDn` (`LB`/`RB` on a pad) scrolls the reply history. |

The controls page (PAUSE, then CONTROLS) lists every key, and SETTINGS rebinds any of them, saved to `granadad-controls.cfg` beside the exe. `T` or `SELECT` opens the wait page straight off; the digits ready a quick slot; the wheel or `D-pad` left and right step the bar.

SETTINGS also has the sound and the clock, under the mouse rows: **VOLUME**, **EFFECTS** and **MUSIC**, 0 to 10 (music at 0 is off, not just quiet), and **DAY** -- how long a whole day takes: real time (24 hours, the default), 12, 6, 2 or 1 hour, or 30 minutes. Left and right step them, `ENTER` nudges up, and the day wraps round. They live in the same `granadad-controls.cfg`, so they're your machine's, not your save's -- loading somebody else's save won't change how loud your game is or how fast your sun moves. One honest note: a shorter day really does run the world faster (it's the same knob as `--clock=`), so the twin-run numbers only hold at real time. At real time nothing moves.

**The ward map, because the owner asked for it in as many words** — "It's
too difficult to locate places like the mission, let's give the player a map
that they can press M to see":

![The ward map from the Tarwalk spawn: the district plan, the harbour, the door and way names, the facing wedge](docs/frames/s14-ward-map.png)

No discovery gating and no fog of war — the ward is home turf and the locals
know it, so everything signed is shown. Way names are the grey register, door
names the bone one, and door names place nearest-you-first, so the door you
are hunting is the one that keeps its label. The plan is drawn at *your* band
(one band down still reads, dimmed; the harbour always shows), so the same
key on a rooftop shows the roof-slum plane instead of the quay.

**Where to go first:** bottom-left reads `CASE 0/1 > MISSION OF THE FLAME`.
It always names the next place the trail wants you. Stand there and press
`Q`. Everything past that is the same investigation the last build had — the
Outfall dead end, the twelve-lead trail, the Gull's own sixteen and now the
whole street besides — and it still holds up; see §5.

---

## 4. Topic/tone dialogue: what it is and how to use it

`E` opens a conversation. What you get depends on who they are and the hour,
but the door into the deep end is the same for everyone: **`TELL ME
ABOUT...`**, always the first topic on the list.

![Root conversation: TELL ME ABOUT..., THE VANISHED, BUY THEM A DRINK, PICK THEIR POCKET, LEAN ON THEM, SAY NO MORE](docs/frames/s10-15-topic-root.png)

Choose it and the list swaps for five branches — Daggerfall's own shape,
built new this morning:

![A PLACE, A PERSON, A THING, THEIR WORK, A QUEST, (BACK)](docs/frames/s10-16-topic-branches.png)

**A PLACE / A PERSON / A THING** ask about a specific named landmark, body or
object and answer out of the most specific line the ward has for it — the
same person, asked the same question at four in the morning instead of noon,
answers differently, because the chain is
`<id>.<family>.<attitude>.<band>` down to the bare fact if nothing more
specific was authored. **THEIR WORK** is shop talk out of their own trade's
mastery table. **A QUEST** is a second, always-valid way to reach the same
casebook-linked topics the root list already carried before this tree
existed — asking here is not a shortcut, it is the identical entry point
asked a second way. **(BACK)** steps up one level; it never closes the
conversation, `SAY NO MORE` still owns that.

**~~One rough edge in this same screen~~ -- fixed on the wip branch, re-verified
2026-10-09:** the conversation surface no longer clips a topic label at all (it
picks its column count from the longest label it holds; `clipLabel()` survives only
on the tiled Menu panels). What this paragraph used to say: topic
labels that overrun their column get hard-cut mid-word and a bare `.`
appended as a "there's more" mark — `clipLabel()` in
`native/src/render/dialogue_view.cpp`, a deliberate choice over a
word-boundary cut that was tried and threw away too much space. On screen it
reads as broken English rather than stylized shorthand: `THE VANISHED.`
(from THE VANISHED CLERK), `SIGN ON: THE.` (from SIGN ON: THE MISSION),
`PICK THEIR POCK.` (from PICK THEIR POCKET) — see the zoomed crop in
`docs/frames/p84-playthrough/30-zoom-topics.png`. It collides with the same
screen's own `TELL ME ABOUT...` ellipsis, so a real "more text" mark and a
"this word got cut off" mark currently look identical. The column-budget
logic can stay; the marker itself is the part worth revisiting.

**Tone -- POLITE / NORMAL / BLUNT (playable since 2026-10-09).** Every root
list ends **TONE: NORMAL**, just above SAY NO MORE. Press it and the register
turns -- NORMAL, POLITE, BLUNT, NORMAL -- with the row always showing the one
you are in, and a line saying what you did (*"YOU MIND YOUR MANNERS."*,
*"YOU DROP THE COURTESIES."*). It is Daggerfall's selector, through the
mechanic this build already had in the simulation (`DialogueDirector::setTone`):

- **It moves the gates, with no roll.** POLITE reads the person as a step
  warmer than they are, BLUNT a step cooler -- so politeness can get a
  stranger who is cool on you to offer an errand, and bluntness withholds one
  a neutral stranger would have offered. The list rebuilds the moment you
  turn the dial.
- **It moves the words** wherever a `.polite`/`.blunt` line is authored (a
  handful today: greetings and the contract brokers' lines), and the plain
  line everywhere else.
- **It counts as how you listened** -- the deed your conversation leaves on
  their memory of you.

The register stays where you left it from one conversation to the next.
`--street=hand --tone=blunt` photographs it.

---

## 5. Finding and finishing a piece of faction work

Here is the part of this file I have to walk back from how it was asked.
There are now **two** things in this codebase that could reasonably be
called "a radiant faction quest," and only one of them is a quest you can
actually go and do.

### What you actually can do tonight: the contract board

Three named people in the Gilded Gull hand out generated work, each tied to
a faction and priced by your standing with it — this is the system that has
been playable since S6 and is still the real thing to try:

- **Watchman Cull**, the impound keeper — `THE WARD'S BOUNTY`. Anybody can
  ask. Mostly scalps.
- **Master Venn**, on the stair — `THE HOUSE'S OWN WORK`. Needs the house to
  know you.
- **Finch**, in the snug after ten — `WORK OFF THE ROOFS`. Needs the
  Skyrunners to have sworn you in first.

Talk to whichever one will deal with you, choose **`ASK ABOUT WORK`**, take
what is offered, go get it (carry contraband, or just carry word), and come
back. A scalp bounty needs a priest's mark before Cull will pay it — find
Father Maell and choose **`SIGN FOR THE SACK`** (the `Sanction` topic)
first, then return to Cull to turn in and get paid.

![Watchman Cull, ASK ABOUT WORK on the topic list](docs/frames/s10-17-contract-work.png)

I ran this whole loop with a scripted capture (`--contract=talk`) rather than
just reading the code: it took the job, delivered it, got paid — `open=4
taken=0 paid=1 lost=0 earned=12`. It works end to end, tonight, in this
build.

### The ward's own errands: the radiant board (playable since 2026-10-09)

*(This section used to say the radiant board had no door. The RADIANT BUILD
wired it on the wip branch; the 2026-10-09 session made it something a human
can finish. Status: **BUILT** for word errands end to end; **PARTIAL** for
fetch errands -- see the last paragraph.)*

Four people somewhere in the ward want something done each day -- drawn off
the **whole live roster**, not the Gull's fixed cast, with every name and
place real. How to find and finish one, the way `--radiant=settled` does it:

1. **Ask anybody.** `E` on anyone, `1` TELL ME ABOUT, then **A QUEST**, then
   **WHO NEEDS A HAND?** They name one of today's givers and where they were
   when the board went up: *"PETRA KEDGE, IN THE LANES UP THE SLOPE, WANTS
   SOMEBODY TO CARRY WORD TO ONNA."* Different people name different
   errands; the same person names the same one all day.
2. **Find the giver.** `M`, select the ground they named, and the
   **PEOPLE** tab lists everybody standing there now, by name and trade.
3. **Take it.** Their topic list carries the errand (*CARRY WORD TO ONNA*).
   The brief reads as a sentence -- *"Find Onna, last seen near the
   quayside, and tell them there is no time to walk it twice."*
4. **It stays in your notes.** `J`, then the **CASES** tab: the errand sits
   under your books and questlines with **SAY IT TO** / **BRING IT TO**,
   **LAST SEEN** and **PAYS**.
5. **Settle it.** A word errand pays at its *target*: find them, `E`, **PASS
   THE WORD FROM ...**, and the coin crosses the table. A fetch pays at its
   giver when the sack holds the goods: **HAND OVER 3 DUST**.

**`E` talks to whoever is in front of you** -- in a crowd, look at the one
you mean. It used to answer with whoever stood nearest whatever you faced,
and Onna at the Mission's night pot, with the sick at her elbow, could not be
addressed from any tile a body can stand on. The crosshair's TALK prompt
names the same person the press will.

**PARTIAL -- fetch errands.** A fetch brief says the target "keeps" the
goods, but by the Kit ruling (DECISIONS 71) a ward body carries and yields
nothing, so nobody hands them over: the goods come from the ward's own
sources -- the snug's bale, a guest's strongbox, a rat for a scalp. Whether a
fetch target should hand them over when asked is flagged for the owner in
`docs/SESSION-2026-10-09.md`.

```
granadad --radiant=settled --screenshot=x.png   # take, read the shelf, find, pass, paid
granadad --radiant=shelf --screenshot=x.png     # the CASES shelf on the errand's row
```

### Buying and selling: three counters (since 2026-10-09)

*(Status: **BUILT**, placeholder stock -- see the end of this section.)*

Every thing in the Kit has a worth in royals, and three counters in the ward
now deal in them -- the gazetteer's own sites, kept by the notables already
bound to them:

- **Brann's Chandlery** (Brann, the chandler) -- ship stores: a lantern, rope,
  a knife, a boat-hook, a bottle.
- **The Slop-Chest** (Slops Neddry) -- sailors' clothing: a coat, a hood,
  boots, a purse.
- **Fenner's Pawn** (Fenner, the pawnbroker) -- what was never redeemed: a
  cudgel, a dagger, a cutlass, a mace. **And the one counter that buys**:
  PAWN SOMETHING lists what he would take off you, at half its worth.

Find them on the ward map (`M`, the index, or the PEOPLE tab on their
ground), `E` the keeper while they are working their counter, and choose
**SEE THE WARES**. Each row is priced -- the item's authored worth through
the counter's guild term, the same term a mug of ale pays; your haggling
skill does not move it (S3's law: skill decides the price of ale and only
that). Buying puts the thing in your Kit (`J`, the Character tile) and
refuses past your load with TAKE's own numbers. Met in the street at night,
a keeper offers the shelf and tells you to come by the counter.

**The pack** (OBLIVION-PLAN phase 8). `J`, then `[` or `]` to the Character tile, then `TAB`
(`LT`/`RT` on a pad) steps it from the sheet to the pack: what you wear, then what you carry grouped by
what it is, the load across the top, and a pane on the right about the thing under the cursor -- what it
is, its weight and worth, a weapon's span, a piece's DR, what using it does, and `THEIRS` when you lifted
it. `ENTER` wears or bares a worn thing and eats, drinks or binds a consumable; `X` drops one; `LEFT` and
`RIGHT` walk its quick slot. A loaf, a mug of ale and a bandage lie on the quay and in the Gull. `granadad
--pack` plays the line.

**Weapons and armour** (OBLIVION-PLAN phase 9). The pack's WORN block is seven rows, always in the same
order: HAND, OFF-HAND, HEAD, BODY, HANDS, FEET, TRINKET, a `-` on a bare one (a bare hand says what your
fists do). Put the cursor on something you carry and the pane says what wearing it would change before you
press anything, and only what would change: `DR 2 -> 4`, `DMG 11-13 -> 10-16` for a blade or a club,
`REACH LONGER` and `SPEED SLOWER` for a two-hander, then `PUTS DOWN THE CUTLASS` or `TAKES OFF THE BUCKLER`
for whatever comes off. Green is better, orange is worse. Weights read in drams (`80 DRAMS` on the pane,
`80D` in the lists and on a body you search -- "D - DRAMS"); DR only ever means what a piece turns. The number keys pick the rows they're printed
beside -- the headings don't take one. A two-hander takes the shield off
your arm; a shield takes the two-hander out of your hands. Every piece but the one in your hand turns a
blow. Same keys as the pack: `ENTER` wears or bares, `X` drops, `LEFT`/`RIGHT` the quick slot.

```
granadad --gear --screenshot=x.png             # take, wear, compare, a shield, a maul, Ox
granadad --gear=compare --screenshot=x.png     # the maul's comparison line, before the press
granadad --gear=guard --screenshot=x.png       # dressed for the door, back on the spawn at 09:00
granadad --gear=gull --screenshot=x.png        # the same, in the Gull's taproom at 20:00
```

`--gear=light`, `--gear=guard` and `--gear=heavy` finish on the same tile, facing the same way, at the
same hour as a plain `--hold --time=9` run, so the three frames sit beside the before frame.

**The purses are real.** What you pay goes into the keeper's own purse in
the ward's ledger; what Fenner pays comes out of his, and a short pawnbroker
says so: *"FENNER HAS NOT GOT IT TODAY."* Worn things are not for sale --
take it off first. Fenner never buys a case's own reward.

**Placeholder, flagged for the owner:** which counter sells what, and
Fenner's half, are read off the gazetteer's lines rather than ruled
(`content/raws/shops/shops.json` says so in its own notes).

```
granadad --shop --screenshot=x.png             # buy at Brann's, sell at Fenner's
granadad --shop=wares --screenshot=x.png       # Brann's shelf
```

---

## 6. What the corners of the screen mean

| Where | What |
|---|---|
| top centre | compass ribbon, and the place you are standing in |
| top right | the hour, your purse, what the ward thinks of you, what the Watch has heard, what is in your sack, and whether anybody can see you |
| bottom left | health, and `CASE N/M > ...` — where the trail stands |
| bottom right | the room you are in, and the man who last put you on the floor |
| bottom centre | the lock under your wire, and whatever was just said to you |

The centre of the screen stays empty with every one of the overlay pages up
— casebook, keys, options, pause, character, the new district map, creation
— that is a rule with a pixel-diff test behind it, not a preference.

---

## 7. Frames

All from `docs/frames/`, captured by earlier builds (see §0 for what that means
for the world behind the HUD), played rather than described:

| | |
|---|---|
| `s10-11-morning.png` | the Tarwalk at eight, opening on the case |
| `chargen/after-origin-960.png` | the five rows: three Daggerfall doors, two quick starts |
| `chargen/after-calling-960.png` | the nine-trade roster, a whole sheet previewed |
| `chargen/after-quiz-960.png` | question five, the meters mid-tally |
| `chargen/after-verdict-960.png` | the tally's verdict card — take it, or another trade |
| `chargen/after-background-960.png` | the biography, question four of twelve |
| `chargen/after-review-960.png` | the convergence: a taken calling on the review screen |
| `chargen/after-customize-960.png` | the point-bought sheet, slots and points |
| `s10-14-chargen-devin.png` | Devin's fixed sheet, read-only, paged |
| `s10-15-topic-root.png` | a real street conversation — TELL ME ABOUT is topic 1 |
| `s10-16-topic-branches.png` | the five branches: place / person / thing / work / quest |
| `s10-17-contract-work.png` | Watchman Cull, ASK ABOUT WORK on the list |
| `s10-18-district-map.png` | the casebook's Chart tile — known ground, one open lead |
| `s14-ward-map.png` | the ward map: the whole district plan under `M`, names on ground |
| `s14-ward-map-midslope.png` | the same map read from Saltgate Rise, band 20 — the mid-slope ground emphasized, the harbour still shown |
| `s14-ward-map-facing-fp.png` | the facing proof, half one: standing on the Tarwalk spawn, compass reading N |
| `s14-ward-map-facing-map.png` | the facing proof, half two: the same stand on the map, wedge pointing up — NORTH IS UP |

Reproduce any of it:

```
.\dist\granadad.exe --creation=origin --screenshot=x.png
.\dist\granadad.exe --creation=quiz --screenshot=x.png       # also: calling,
                                    # verdict, background, review, customize,
                                    # devin, hesk (gabri still
                                    # works, and lands on hesk)
.\dist\granadad.exe --street=hand --time=8 --screenshot=x.png
.\dist\granadad.exe --contract=talk --screenshot=x.png
.\dist\granadad.exe --map --screenshot=x.png
.\dist\granadad.exe --map-overlay --screenshot=x.png
```

---

## 7b. Is it 60? The perf check

60 fps is the floor, not the goal. One command says whether you're on it:

```
pwsh -NoProfile -File .\scripts\perf-check.ps1
pwsh -NoProfile -File .\scripts\perf-check.ps1 -Scene street-19,fight -Seconds 20 -Shots
```

It runs the expensive scenes at 1920x1080 on a hidden desktop (nothing pops
up on your screen) -- the street at 08, 16, 19 and 22 with the crowd out, the
Gull's taproom at 20, the piers at 9, the outfall dungeon, and a fight under
the ward -- holds each one live for 15 s, and fails if the worst frame or the
1% low (the slowest hundredth of frames, averaged) drops under 60. Each scene
leaves `dist\perf\<scene>.log`: the summary up top, ms per system (sim, hud,
rig, uploads, shadows, world, pieces, people, late, hands, overlay, present,
and `tick` -- the sim's once-a-second tick, inside `sim`), the five worst
frames and what ate them, then one CSV row per frame. When something's slow,
that's where you look.

The same log on any run you like: `--perf-log=<file>` (and `--perf-seconds=N`)
on top of any scripted line. Off by default, costs nothing when off.

Two things worth knowing:

- **Laptops with two GPUs**: the game now asks for the fast one (the
  NVIDIA/AMD export flags). Before that, a 5090 laptop ran it on the Intel
  chip at 5-10 fps. The log's second line names the renderer -- if it says
  `Intel`, that's your problem.
- **Measure on a quiet machine.** Another build, a gate, or another copy of
  the game on the same GPU shows up as `present` spikes of 100 ms+ and
  wrecks the min. Rerun before you believe a bad number.

Where it stands (RTX 5090 laptop, Core Ultra 9 275HX, 1920x1080), fps as
min / 1% low / average, three 20 s runs each:

| scene | run 1 | run 2 | run 3 |
|---|---|---|---|
| street-08 | 122.3 / 142.8 / 179 | 80.5 / 89.1 / 164 | 95.5 / 153.3 / 198 |
| street-16 | 80.6 / 87.1 / 177 | 79.5 / 87.2 / 153 | 134.5 / 143.8 / 173 |
| street-19 | 71.9 / 88.6 / 158 | 56.8 / 91.0 / 168 | 39.9 / 145.6 / 208 |
| street-22 | 62.7 / 74.7 / 137 | 71.7 / 123.1 / 154 | 106.3 / 136.5 / 170 |
| taproom | 82.1 / 88.0 / 161 | 126.1 / 144.1 / 177 | 116.7 / 167.4 / 214 |

Street-19 got three more runs: 103.3, 111.8 and 42.1 min. The two misses
are one frame each, at a different moment every time (frame 1762, 3513,
100), with the time in `shadows` or in nobody's section -- the card or the
machine, not the game. A stall that comes back at the same frame every run
is ours; those don't.

Then five more 20 s runs each of street-19 and -22 (min / 1% low): 19 went
119 / 162, 115 / 170, 39 / 156, 120 / 176, 113 / 155; 22 went 113 / 152,
116 / 157, 114 / 145, 36 / 136, 83 / 145. The two misses are one frame each
(26 and 28 ms). The perf log now has the card's own times per frame too
(`gpu`, `gpu_shadows`, `gpu_idle` columns, and on the worst-frames lines),
and on those two frames the card did ~2.5 ms of work and sat idle ~24 ms
before it -- it was waiting on the CPU, which was stuck in the driver
before the frame got to the card. Take the shadow pass out and the stall
just moves to the next pass. Not the drawing, not the card; most likely the
present path on a desktop nobody's looking at. See LANE-NOTES.

The world's once-a-second tick used to be the stall (17-42 ms right after a
load, the whole ward routing at once). Now the next second's routes get
worked out on a worker thread while this second plays, and the tick takes
the answers -- same answers, so same world, the twins don't move. `tick`
doesn't make the five worst anywhere any more.

The perf log also has a `cpu` column now: how long the game's own thread
actually ran that frame. Wall time high and cpu low means the machine took
the core off us (another build, another copy of the game), so that frame
isn't ours. The audit's 35 fps barter and 51 fps walk were mostly that,
taken with five other lanes building. On a quieter machine barter's clean
runs are 85-90 min. The walk had a real cost too: the first five seconds of
any walk drew hundreds of shadow pieces one at a time while the shadow cells
caught up with the moving camera. That's fixed, and the walk went from 52.7
to 86.4 min. Still ours: street-16 at dusk is about 3 ms each of shadows,
pieces and people, and the barter page's HUD is 2-5 ms. Vsync is on when you
play and off in the check, and there's no frame limiter, because one would
only hide the min.

---

## 8. An honest assessment: what is fun, what is not yet, what to try first

### Try first

1. **Build a character and start the case.** Pick Devin, Hesk, a calling, or roll your own sheet
   through the ward quiz and biography. Walk forward on the Tarwalk to tuck the notes away.
2. **Talk to people and follow the highlighted keywords.** Press `E` on a stranger or someone in
   the Gilded Gull, use `TAB` / arrows to hop across highlighted keywords in their answer, and
   hit `ENTER` to press them on it. Open `J` -> `I` to browse what everyone told you (and what
   they refused to say) in the journal index.
3. **Save, quit, and come back.** Pause (`ESC`), pick SAVE, and write a slot (or sleep at the
   Gull to trigger an autosave). Reload from the title or pause menu -- the whole ward, clock,
   your kit, and your casebook come back bit for bit.
4. **Walk the surface trail, then go under the Outfall.** Follow the leads from the Mission's
   back room to the Drowned Hold (`IT WAS CUT.`). That turns the Outfall around: go back, look
   at the grate again, and the sawn bars are a door. `E` on them and you're down.
5. **Take Gabri's ember, and keep it.** Gabri's at the bars when you drop. He hands you a
   shuttered lantern, lit off the Flame at the grate, for the Thin Fellow -- it sits in your left
   hand from then on. You don't have the Flame yourself; this is the only bit of it you get.
   - Down in the Parlour the Thin Fellow fights you for real. Steel, fists and links wear him
     right down, and none of them finish him. He just grins.
   - Get in close, face him, and when the crosshair says **OPEN THE EMBER**, hit `E`. That's
     the Flame catching him. He sheds the skin he's wearing (Tam Sedge's), goes out through the
     gap in the wall with the mark across his face, and the case closes right there.
   - Then Merle. His lift says NOT YET until the Thin Fellow's gone. After that it's a fight
     for his floor and the **Ring of Illusion**, and the lift takes you up into his boathouse,
     then the epilogue and the credits (LEFT/RIGHT turns their pages).
6. **Put on a guise.** Wear the Ring of Illusion from your pack (`J` -> pack -> `ENTER`) and
   pick Dockhand, Watchman, Priest of the Flame, or Shopkeeper. Your sleeve and the `AS` row
   take the face's colour. Walk past a watchman or a crowd and the Watch, witnesses, crime and
   the street all read the face -- people step aside for a priest and say so. Stay in
   character: a priest of the Flame who can see you sees straight through it (Father Maell in
   the Gull of an evening, or a priest on the street), a watchman lifting a purse in front of
   the street breaks it, and so would picking a lock where anyone could see -- no face picks
   locks (nobody's up on the Gull's guest floor to catch you at it yet, though).

### What works now

- **The full loop finishes.** Creation -> exploring -> talking -> trading and equipping ->
  fighting, casting, and resting -> saving and reloading -> the nine-room Outfall Dungeon ->
  epilogue, credits, and continuing in the district all run end to end without a dead end.
  `.\dist\granadad.exe --playthrough=shots` drives the whole thing and shoots every beat, and
  it plays it the way you would: it presses through the creation screen (DEVIN's card, then
  BEGIN), walks to Brann's and buys a knife with Devin's own coin, puts down a rat in the Gull,
  opens a link, rents a room off Master Venn and sleeps in it, then walks the dungeon on foot.
  (A fresh Devin's 40C won't stretch to Fenner's cutlass and a bed both -- the cutlass is 43C
  on the ticket and still mid-thirties after a haggle.)
- **The dungeon is walkable, start to finish.** Two levels, a rock roof over the first, one
  stair between them (the use key takes it), no walls to scramble out over and no teleports. A
  test walks a real body from the grate, down the stair, through the Parlour and Merle's fight
  and out of the lift, and checks every step lands next to the last.
- **The fights are fights.** The Thin Fellow, Merle, three of the agent's sleeve-knives in the
  Old Stone and its rats wake when they see you, close on you, face you and swing back. Your
  blow lands on whoever's actually in front of you, at your weapon's reach.
- **You can read them.** Every swing is told: a foe in reach draws back for half a second
  before it lands, and never while he's still closing; a reeling one looks it. That's enough
  to get the guard up a quarter second late. The tests fight off that pose with that lag and
  a hand that turns a full circle a second, on a fresh MC's own blood -- no top-ups.
- **The ending's in order.** Only Gabri's ember finishes the Thin Fellow, the case closes in
  the Parlour (not at the Drowned Hold), the lift stays shut till he's gone, and you come up
  on Merle's floor in his boathouse, not somewhere handy on the quay.
- **The ward keeps.** Go down and the surface waits for you; come back up (the bars go both
  ways until you leave through Merle's) and it's the ward you left -- the dead, the shops, your
  room at the Gull -- wound on by however long you were below. The dungeon keeps too: nobody
  respawns. Once you're out through Merle's the grate's wired shut.
- **Save and load is real.** Three manual slots plus a rotating autosave carry the entire
  simulation state across runs, verified to the exact hash on both toolchains. Saves from
  Phase 14 still load, and one that finished the trail comes back with the case open and the
  dungeon ahead of you.
- **Conversation and journal memory feel like an RPG.** Inline keywords, `NEW` topic marks,
  scrolling reply history, attitude-sensitive deflections, and a searchable journal index that
  remembers who said what and where you met them.
- **The Ring of Illusion gives you a real social verb.** Not a "+5 damage" trinket -- wearing a
  guise changes who the Watch frisks, who parts on the street, and whose name a witnessed crime
  lands on, with honest rules for breaking it. You can see which face you've got on, on your
  sleeve and in the HUD.
- **Settings and feel polish.** Volume, effects, music, and day length live on the pause settings
  page (saved per machine in `granadad-controls.cfg`), the Gull's door plays open/close sounds,
  and both band-18 leads (`branns-grayledger` and `tarry-jek`) are reachable on foot.

### What is still thin or owed

- **Dialogue and faction reactions to your guise wait for the next artifact pass.** Right now
  the Watch, witnesses, crime, and street deference read your presented guise; NPC topic answers
  and faction standings still read who you really are.
- **One Reman artifact is in (the Ring of Illusion).** The rest of the artifact roster (like the
  Hiring Pin) waits for the artifact phase.
- **The Thin Fellow gets away, and that's it for now.** He's meant to come back as the Docks'
  own nemesis, marked; the system that brings him back isn't built yet.
- **One dungeon.** The Outfall's the only one, and once you've come out through Merle's it's
  done.
- **No difficulty setting and no second inn yet.** Difficulty needs a call on what it scales
  (combat damage, Watch detection, or both), and a second inn needs a picked building and keeper.
- **Generated audio is not checked into git yet.** A fresh checkout without the licensed audio
  packs runs silent until the audio generation pass lands.

### The honest verdict

For the first time, this is a game you can sit down with for an hour, save, come back to, and
finish. The surface investigation pays off in a real nine-room dungeon you walk every step of,
the fight in the Parlour turns on Gabri's lantern instead of a health bar, the Ring of Illusion
points at the kind of weird, social-first magic this setting is actually about, and the ending
hands you back the same district you left when the credits roll.
What is left is depth -- more artifacts, deeper faction/dialogue reactions to who you pretend to
be, and the next district past the Docks.
