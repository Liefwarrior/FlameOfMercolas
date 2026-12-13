# PLAY.md -- Granadad: The Darkstreets

> Note: this was written for the old raylib client (`granadad.exe`), which is gone. The game is the
> Godot project in `godot/` now -- see `godot/README.md` for how to start it.

How to start it, how to build a character, what topic/tone dialogue is, how
to find and finish a piece of faction work, and an honest account of what is
fun and what is not.

Brought up to date for Phase 15+: the title screen, the stepped MAKE YOUR OWN
creation, the notes as five tabs, the quick wheel, paid passage, the options
pages and their difficulty dial, and the sound map. `granadad.exe --version`
names the build you have. Some of the screenshots below are older than the
text around them -- each one says so, or sits under a caption that names what
changed.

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
own build -- see the repro commands at the end of §7.

---

## 1. Start it

```
.\dist\granadad.exe
```

No arguments, no launcher. It opens on the **title screen**: CONTINUE (leads,
and names who and where, once you have a save), NEW GAME, LOAD, OPTIONS,
CREDITS, QUIT. NEW GAME goes to character creation (§2) and then drops you on
the Docks of Granadad at eight in the morning. Your keys, volumes and the rest
of the options live in `granadad-controls.cfg` beside the exe.

**Sanity checks that need no window:**

```
.\dist\granadad.exe --selftest     # nine integer primitives, no display needed
.\dist\granadad.exe --version      # which binary you are holding
.\dist\granadad.exe --help         # every flag, and there are a lot of them
```

---

## 2. Character creation, start to finish

Three doors on one screen, UP/DOWN to move and ENTER to pick: **MAKE YOUR
OWN**, and the two quick starts, **HESK** and **DEVIN**.

![MAKE YOUR OWN, HESK or DEVIN](docs/frames/phase15plus/create/origin-720.png)

**MAKE YOUR OWN** walks five steps under a bar you can go back and forth on
freely (`Q`/`E`, `PgUp`/`PgDn`, `LB`/`RB` on a pad, or click a tab): **NAME,
HOMELAND, OMEN, CALLING, REVIEW.**

- **NAME** -- type it (letters, spaces, hyphens, apostrophes, sixteen
  glyphs; a pad gets an on-screen keyboard), and pick a **LOOK** from the
  ward's own sprite types.
- **HOMELAND** -- where you're from, out of the novel: **Trojian, Mercian,
  Reman or Frandian.** Each leans a couple of attributes and skills a little
  and carries one trait with its line of the novel cited (a Trojian starts the
  Watch a little warmer to your face, for one). No fantasy races.

  ![HOMELAND: the four peoples](docs/frames/phase15plus/create/homeland-720.png)
- **OMEN** -- what you were born under: **THE ECLIPSE** (NOBODY TELLS: once a
  day the first soul who sees you at a crime keeps it to themselves), **THE
  OFFERING NIGHT** (SPARED: once a day a killing blow leaves you on your last
  breath) or **THE ALMIGHTY** (SECOND WIND: once a day your wind comes back
  whole). One small verb, once a day, never a stat bonus.
- **CALLING** -- the ward's nine trades, each a full pre-authored sheet out of
  `content/raws/chargen/callings.json`: Dockhand, Deckhand, Watch Runner,
  Netter, Mudlark, Roof-Tenant, Almsbearer, Stallkeep, Copy-Clerk. Two more
  rows sit under them. **ANSWER FOR YOURSELF** is the ward's ten questions,
  three defensible answers each, ending in a verdict card -- **the verdict is
  never a trap**, take the trade or pick another. **MAKE YOUR OWN** builds a
  calling by hand: pick a register, favour two attributes, name seven majors
  (majors in your register start higher).

  ![CALLING: the nine trades](docs/frames/phase15plus/create/calling-720.png)
- **REVIEW** -- everything on one page, with the homeland's trait and the
  omen's gift spelled out. **YOUR PAST** is an optional row here: the
  twelve-question biography (`content/raws/chargen/biography.json`), each
  answer moving real levers -- skill deltas, the starting purse, faction
  standing, seeded dispositions with named notables, starting heat, hpMax. The
  first question also offers `A PAST AT RANDOM`. If anything's missing, BEGIN
  walks you to the first hole instead of starting.

  ![REVIEW](docs/frames/phase15plus/create/review-720.png)

**HESK and DEVIN are quick-start sheets** -- fixed and hand-authored, not
something you spend points on, and they skip every step above. **You are never
Gabri.** Gabri is the Wielder of the Flame and your master; you're his
apprentice, whichever door you pick. HESK is an apprentice he trained, on a
sheet cut the way he'd cut it (blade and grit up front) -- the old GABRI row,
renamed per the owner's 2026-12-10 ruling, same build. DEVIN starts you on
Devin's own. Pick one and the next screen shows the real skill sheet pulled
straight out of `content/raws/companions/hesk.json` or `devin.json`, read-only
(`gabri.json` is Gabri's own sheet, and the one Hesk's is copied from):

![Hesk's fixed sheet and his past](docs/frames/phase15plus/create/hesk-720.png)

The top band says it's a fixed sheet the moment you land on one, so trying
LEFT/RIGHT on a row and having nothing move is not a bug -- you were told why
before you tried. Each sheet is three Primary skills, three Major, six Minor,
all citing a line of the novel in `docs/lore/`. `0` pages to the rest.

Every step is one `--creation=<step>` flag away on your own build (§7 lists
them).

**What actually happens when you press BEGIN:** the game opens on the
Tarwalk with your name and your look, and **your built sheet reaches
your actual playable skills** -- `onCharacterCreated()`
(`native/src/render/character_build.cpp`) writes the sheet
(`spec.chargen.apply()`, or `spec.companion.applyStartingSkills()` for Devin and
Hesk) straight into `session.tavern().dialogue().skills()`, the one live
`SkillTrack` every mechanic in the build reads -- and then applies the rest,
once, through the engine's own public seams: the homeland's leanings and
trait, the omen's gift, your biography's effects (the purse the barter verbs
move, direct faction-row seeds, `SocialLedger::seed` for the named notables
who already know you, starting heat, hpMax). A Devin, whose sheet has
Cracksmanship at Primary, opens a lock measurably faster than a body who never
touched it, tonight, in this build -- not cosmetic.

---

## 3. The first ten minutes

You are on the **Tarwalk**, looking west, the Gilded Gull on your left, the
harbour open on your right. It is eight in the morning and six hundred and
fifty-odd people are already at work -- posts at the warehouses, appetites
that get worse as the day goes on, a Watch that changes shift at six. They
keep those hours whether you watch them or not.

![The Tarwalk at eight in the morning](docs/frames/s10-11-morning.png)

**Every one of them will talk to you.** `E` on anybody standing in front of
you, anywhere in the district -- not just the Gilded Gull's own cast.

The notes are open on your first frame:

> A BODY CAME UP AGAINST THE OUTFALL GRATE AT LOW TIDE.
> THE MISSION TOOK IT IN FOR RITES.
>
> `? THE BODY`

**Walk, and the notes put themselves away.** They never open again on their
own.

**WASD** moves, the **mouse** looks, **shift** sprints, **ctrl** crouches,
**space** jumps, **E** talks. **There is no climb key** -- walk into a ledge
under about 2.7 m and you climb it, hands full, half a second of hauling.
`V` still lines up a deliberate climb or leap if you would rather aim one.

**Sprinting, climbing, swinging and casting all spend the same wind** -- the
amber bar tucked under your health. It comes back while you are easy, slower
while you are walking, and faster as VIGOR and GRIT grow. Run it dry and the
sprint drops to a jog and the walls stop being climbable until you get your
breath back; a tired swing whiffs more and a tired link slips more. Your four
attributes finally do their work here: MIGHT lands harder, AGILITY moves and
climbs cheaper, VIGOR carries the pool, WIT steadies the cast and cools the
link sooner.

**And a held crafting now tunes them.** Cast *Steady the Hand*, *Set the
Shoulders* or *Clear the Head* and the point it lends is real for its whole
quarter-hour -- cheaper climbs, a bigger pool, a sooner link -- with its own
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
| **`TAB`** or **`J`** | **your notes.** Five full-screen tabs: SHEET, PACK (wear or use items, including the Ring of Illusion guise picker), GRIMOIRE, MAP and CASEBOOK. `Q`/`E` flip tabs (`LB`/`RB` on a pad), left/right step the sub-tabs, and the key that opened it closes it. The world holds still while it is up. `I` jumps to the journal index. `D-pad up` on a pad. |
| **`ESC`** | **pause.** Resume, wait, controls, options (controls, video, sound, game), save, load, quit. `START` on a pad. |
| **`M`** | **the ward map.** The district plan, drawn from what you know (see below). Your own position and facing are the light wedge. `M` or `ESC` closes it. On a pad it is a tab of your notes. |
| **`TAB` / `PgUp` / `PgDn`** | **in conversation:** `TAB` or `LEFT`/`RIGHT` moves the keyword cursor across highlighted words in a reply, `ENTER` asks the focused word, `1`-`9` still pick topic rows, and `PgUp`/`PgDn` (`LB`/`RB` on a pad) scrolls the reply history. |

The OPTIONS page (the title's OPTIONS, or PAUSE then OPTIONS) has four tabs: CONTROLS lists every key and rebinds any of them (press the one you want; a key that was something else's comes off it and the page says so; RESET KEYS puts them all back), plus VIDEO, SOUND and GAME. Everything on it is saved to `granadad-controls.cfg` beside the exe. `T` or `SELECT` opens the wait page straight off; the digits ready a quick slot; the wheel or `D-pad` left and right step the bar. **Hold `Q`** (`D-pad down` on a pad) for the quick wheel: the ten quick slots in a ring, lean the mouse toward one, let go to take it up.

**SOUND** is **MASTER**, **EFFECTS** and **MUSIC**, 0 to 10 (music at 0 is off, not just quiet). **VIDEO** has WINDOW (windowed or full screen), WINDOW SIZE, BRIGHTNESS, VIEW ANGLE, TEXT SIZE, SUBTITLES and SUBTITLE SIZE; TEXT SIZE LARGE sets every page a size up. **GAME** has **DAY LENGTH** -- how long a whole day takes: real time (24 hours, the default), 12, 6, 2 or 1 hour, or 30 minutes -- and **DIFFICULTY**. Left and right step them. The sound, video and day rows live in `granadad-controls.cfg`, so they're your machine's, not your save's -- loading somebody else's save won't change how loud your game is or how fast your sun moves. One honest note: a shorter day really does run the world faster (it's the same knob as `--clock=`), so the twin-run numbers only hold at real time. At real time nothing moves.

**DIFFICULTY is a dial, -100 to +100**, in steps of ten: GENTLE at the left, FAIR in the middle (the game as tuned, to the bit, and where it starts), BRUTAL at the right. It moves what a blow costs and how long you get to read one, never *whether* a blow lands. At -100 you take half and deal half again, and a man winds up longer before he swings; at +100 you take double, deal three quarters, and he winds up quicker. That reaches the street fights in the Gull and the Outfall's tells (the hard side has its own, steeper curve there), and the answer in the Parlour duel opens for a shorter or longer moment. The dial rides along in each save, so loading one sets it back to what that save was played on. `native/include/granadad/sim/difficulty.hpp` has the numbers.

**The ward map, because the owner asked for it in as many words** -- "It's
too difficult to locate places like the mission, let's give the player a map
that they can press M to see":

![The ward map from the Tarwalk spawn: the district plan, the harbour, the door and way names, the facing wedge](docs/frames/s14-ward-map.png)

The map shows what you know. Places you have stood in are filled, places you
have only heard of are hollow with their name in dim ink, and a place you have
never heard of is not on it at all -- no quest markers, ever. The notes' MAP
tab also has a local view, where only what you actually looked at is lifted
out of the fog, and paid passage stages (Merle's boats, the King's Bond carts)
show as green diamonds. Way names are the grey register, door
names the bone one, and door names place nearest-you-first, so the door you
are hunting is the one that keeps its label. The plan is drawn at *your* band
(one band down still reads, dimmed; the harbour always shows), so the same
key on a rooftop shows the roof-slum plane instead of the quay.

**Where to go first:** bottom-left reads `CASE 0/1 > MISSION OF THE FLAME`.
It always names the next place the trail wants you. Stand there and press
`E`. Everything past that is the same investigation the last build had -- the
Outfall dead end, the twelve-lead trail, the Gull's own sixteen and now the
whole street besides -- and it still holds up; see §5.

---

## 4. Topic/tone dialogue: what it is and how to use it

`E` opens a conversation. What you get depends on who they are and the hour,
but the door into the deep end is the same for everyone: **`TELL ME
ABOUT...`**, always the first topic on the list.

![Root conversation: TELL ME ABOUT..., THE VANISHED, BUY THEM A DRINK, PICK THEIR POCKET, LEAN ON THEM, SAY NO MORE](docs/frames/s10-15-topic-root.png)

Choose it and the list swaps for five branches -- Daggerfall's own shape,
built new this morning:

![A PLACE, A PERSON, A THING, THEIR WORK, A QUEST, (BACK)](docs/frames/s10-16-topic-branches.png)

**A PLACE / A PERSON / A THING** ask about a specific named landmark, body or
object and answer out of the most specific line the ward has for it -- the
same person, asked the same question at four in the morning instead of noon,
answers differently, because the chain is
`<id>.<family>.<attitude>.<band>` down to the bare fact if nothing more
specific was authored. **THEIR WORK** is shop talk out of their own trade's
mastery table. **A QUEST** is a second, always-valid way to reach the same
casebook-linked topics the root list already carried before this tree
existed -- asking here is not a shortcut, it is the identical entry point
asked a second way. **(BACK)** steps up one level; it never closes the
conversation, `SAY NO MORE` still owns that.

**~~One rough edge in this same screen~~ -- fixed on the wip branch, re-verified
2026-10-09:** the conversation surface no longer clips a topic label at all (it
picks its column count from the longest label it holds; `clipLabel()` survives only
on the tiled Menu panels). What this paragraph used to say: topic
labels that overrun their column get hard-cut mid-word and a bare `.`
appended as a "there's more" mark -- `clipLabel()` in
`native/src/render/dialogue_view.cpp`, a deliberate choice over a
word-boundary cut that was tried and threw away too much space. On screen it
reads as broken English rather than stylized shorthand: `THE VANISHED.`
(from THE VANISHED CLERK), `SIGN ON: THE.` (from SIGN ON: THE MISSION),
`PICK THEIR POCK.` (from PICK THEIR POCKET). It collides with the same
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
a faction and priced by your standing with it -- this is the system that has
been playable since S6 and is still the real thing to try:

- **Watchman Cull**, the impound keeper -- `THE WARD'S BOUNTY`. Anybody can
  ask. Mostly scalps.
- **Master Venn**, on the stair -- `THE HOUSE'S OWN WORK`. Needs the house to
  know you.
- **Finch**, in the snug after ten -- `WORK OFF THE ROOFS`. Needs the
  Skyrunners to have sworn you in first.

Talk to whichever one will deal with you, choose **`ASK ABOUT WORK`**, take
what is offered, go get it (carry contraband, or just carry word), and come
back. A scalp bounty needs a priest's mark before Cull will pay it -- find
Father Maell and choose **`SIGN FOR THE SACK`** (the `Sanction` topic)
first, then return to Cull to turn in and get paid.

![Watchman Cull, ASK ABOUT WORK on the topic list](docs/frames/s10-17-contract-work.png)

I ran this whole loop with a scripted capture (`--contract=talk`) rather than
just reading the code: it took the job, delivered it, got paid -- `open=4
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

A counter keeps hours: the reticle on its building and its keeper says OPEN TILL
SIX BELL or SHUT TILL SEVEN BELL, and the map's place page has a TRADE row.

**Bodies and boxes.** Search a body, or pick a lodger's strongbox, and it opens as
a split page: what it holds on one side, your pack on the other. A body takes
things back -- put something on it and it's there to take again, and a thing
that was stolen stays THEIRS. A lodger's strongbox gives up everything at once
and takes nothing: the page says NOTHING GOES IN.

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
| bottom left | health, and `CASE N/M > ...` -- where the trail stands |
| bottom right | the room you are in, and the man who last put you on the floor |
| bottom centre | the lock under your wire, and whatever was just said to you |

The centre of the screen stays empty with every one of the overlay pages up
 --  casebook, keys, options, pause, character, the new district map, creation
 --  that is a rule with a pixel-diff test behind it, not a preference.

---

## 7. Frames

Frames from `docs/frames/`, played rather than described. The `chargen/` ones
are the pre-Phase-15+ creation flow and are no longer linked here; the creation
frames below are the current one, from `docs/frames/phase15plus/create/`. The
street, talk and map frames are older than the HUD and the 3D world behind
them (see §0), so trust the text over the pixels where they differ:

| | |
|---|---|
| `s10-11-morning.png` | the Tarwalk at eight, opening on the case |
| `phase15plus/create/origin-720.png` | the three doors: MAKE YOUR OWN, HESK, DEVIN |
| `phase15plus/create/homeland-720.png` | HOMELAND, the four peoples |
| `phase15plus/create/omen-720.png` | OMEN, the three gifts |
| `phase15plus/create/calling-720.png` | CALLING, the nine trades plus the quiz and your own |
| `phase15plus/create/quiz-720.png` | ANSWER FOR YOURSELF, mid-quiz |
| `phase15plus/create/verdict-1080.png` | the quiz's verdict card |
| `phase15plus/create/background-720.png` | YOUR PAST, the twelve-question biography |
| `phase15plus/create/review-720.png` | REVIEW, whole |
| `phase15plus/create/hesk-720.png`, `devin-720.png` | the fixed quick-start sheets |
| `s10-15-topic-root.png` | a real street conversation -- TELL ME ABOUT is topic 1 |
| `s10-16-topic-branches.png` | the five branches: place / person / thing / work / quest |
| `s10-17-contract-work.png` | Watchman Cull, ASK ABOUT WORK on the list |
| `s10-18-district-map.png` | the casebook's Chart tile -- known ground, one open lead |
| `s14-ward-map.png` | the ward map, older: names on ground |
| `s14-ward-map-midslope.png` | the same map read from Saltgate Rise, band 20 |
| `s14-ward-map-facing-fp.png` | the facing proof, half one: standing on the Tarwalk spawn, compass reading N |
| `s14-ward-map-facing-map.png` | the facing proof, half two: the same stand on the map, wedge pointing up -- NORTH IS UP |

Reproduce any of it:

```
.\dist\granadad.exe --creation=origin --screenshot=x.png
.\dist\granadad.exe --creation=hesk --screenshot=x.png       # also: name, osk,
                                    # homeland, omen, calling, calling-own,
                                    # custom, custom-mid, custom-take, quiz,
                                    # verdict, background, review, review-own,
                                    # review-missing, devin (gabri still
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

It runs eleven scenes at 1920x1080 on a hidden desktop (nothing pops up on
your screen): the street at 08, 16, 19 and 22 with the crowd out, the Gull's
taproom at 20, the piers at 9, the outfall dungeon, a fight under the ward
(guard on his tell, swing when he's open -- the scene fails if no blow
landed), the notes up over the dusk street, the barter page mid-haggle at
Brann's counter, and a walk through the dusk street turning every corner. Each
one is held live for 15 s, **three times, and the table is the worst of the
three** -- the lowest min, the lowest 1% low (the slowest hundredth of frames,
averaged), the lowest average -- and it fails if the min or the 1% low drops
under 60. One lucky run doesn't pass a scene. Each run leaves
`dist\perf\<scene>.<run>.log`: the summary up top, ms per system (sim, hud,
rig, uploads, shadows, world, pieces, people, late, hands, overlay, present,
and `tick` -- the sim's once-a-second tick, inside `sim`), the five worst
frames and what ate them, then one CSV row per frame. When something's slow,
that's where you look.

What it does **not** cover yet: talking, the map, creation, the title, the
grate transition and the save hitch. Nobody has put a number on those.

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

The perf log has a `cpu` column: how long the game's own thread actually ran
that frame. Wall time high and cpu low means the machine took the core off us
(another build, another copy of the game), so that frame isn't ours. Wall high
*and* cpu high is ours. It also has the card's own times per frame (`gpu`,
`gpu_shadows`, `gpu_idle`), so a frame where the card sat idle while the
thread was stuck in the driver says so. The world's once-a-second tick routes
the next second's walks on a worker thread while this second plays, and the
tick takes the answers -- same answers, so same world, the twins don't move.
Vsync is on when you play and off in the check, and there's no frame limiter,
because one would only hide the min.

**Where it stands (94cb5f06, RTX 5090 laptop, 1920x1080, 15 s a run, hidden
desktop, quiet machine, worst of three): the 1% low is 85 or better in every
scene, eight of eleven pass outright, and three miss the min on ONE frame
each.** So `perf-check.ps1` says UNDER, and the 60 fps box stays open.

| scene | min | 1% low | avg | |
|---|---|---|---|---|
| street-08 | 95.0 | 127.5 | 166.1 | ok |
| street-16 | 99.8 | 108.5 | 134.7 | ok |
| street-19 | 38.3 | 102.9 | 137.8 | UNDER -- one 26 ms frame, run 3 |
| street-22 | 44.3 | 106.9 | 144.6 | UNDER -- one 23 ms frame, run 2 |
| taproom | 88.8 | 134.2 | 181.3 | ok |
| piers | 98.7 | 143.7 | 202.6 | ok |
| dungeon | 161.2 | 375.7 | 687.5 | ok |
| fight | 153.0 | 306.5 | 681.5 | ok |
| journal-19 | 166.1 | 388.8 | 646.5 | ok |
| barter | 98.4 | 132.6 | 162.2 | ok |
| walk-19 | 49.8 | 85.5 | 138.1 | UNDER -- one 20 ms frame, run 1 |

What the three frames are, as far as the log can say:

- **The two street ones are the thread waiting, not working.** 26 and 23 ms of
  wall, about 5 ms of `cpu`, and the card idle for 20-odd ms before it. Ran
  both scenes ten more times each: 19 of 20 clean (min 73-120), one run with
  two more of the same, at different moments. Nothing in the world lines up
  with them. That's the stall in the handoff's "one 60 fps check only he can
  run" -- it wants a run on a real screen to settle.
- **The walk one didn't come back.** 14 ms in the HUD overlay, once. Ten more
  walks: none, and worst of ten passes (min 61.2). But three of those ten had
  a real 15-16 ms frame in the walk's first second (ours: cpu 9-14, card
  13-15), so the walk clears the floor by a hair. That's the next thing to
  shave.
- The one slow frame that DOES come back every run is a 13 ms rig update
  about nine seconds into the dusk street. Ours, and inside the floor.

What's not covered: the check runs on a hidden desktop, vsync off, on one
machine. Nobody has run it on a screen since the merge.

---

## 8. An honest assessment: what is fun, what is not yet, what to try first

### Try first

1. **Build a character and start the case.** Make your own (a homeland, an omen, a calling -- take
   a trade, answer the ward's ten questions, or build one), or take Hesk or Devin. Walk forward on
   the Tarwalk to tuck the notes away.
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
      - Down in the Parlour the Thin Fellow fights you for real. He winds up and shows it -- a red
     ring, and the first time a plate says GUARD and he holds his swing till your guard is up.
     Guard it and his blade turns on yours, the ring goes gold, and he's open: swing, and your
     answer lands three times over. Steel, fists and links wear him right down, and none of them
     finish him. He just grins.
      - Get in close, face him, and when the crosshair says **OPEN THE EMBER** (it reads WEAR HIM
     DOWN FIRST until the ember would catch, then NOW -- HE'S OPEN), hit `E`. That's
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
- **Save and load is real.** Three manual slots and two autosaves (CONTINUE leads, and the LOAD
  page shows each one's name, calling, place, time played and a picture) carry the entire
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
- **Options and feel polish.** Sound, video, text size, subtitles, the day length and the
  difficulty dial live on the OPTIONS page (the per-machine ones saved in
  `granadad-controls.cfg`, the dial in each save), the Gull's door plays open/close sounds, and
  both band-18 leads (`branns-grayledger` and `tarry-jek`) are reachable on foot.
- **A real difficulty dial** (-100 to +100, FAIR in the middle): what a blow costs, and how long
  you get to read one, both ways. See §3.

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
- **No second inn yet.** It needs a picked building and keeper.
- **The dial scales fights only.** Combat damage both ways and how long a swing is telegraphed,
  never Watch detection or anything else; nobody has ruled that it should.
- **Audio is a small committed pack, not the whole sound.** About thirty Little Robot Sound
  Factory sounds (CC-BY 3.0, credits beside them and on the credits pages) are checked in under
  `content/audio/little-robot/`, so a fresh checkout is not silent. The Kenney and Lord of
  Trojia packs the sound map prefers are licensed, ignored by git, and have to be mirrored in;
  where the map has no stand-in a sound stays silent.

### The honest verdict

For the first time, this is a game you can sit down with for an hour, save, come back to, and
finish. The surface investigation pays off in a real nine-room dungeon you walk every step of,
the fight in the Parlour turns on Gabri's lantern instead of a health bar, the Ring of Illusion
points at the kind of weird, social-first magic this setting is actually about, and the ending
hands you back the same district you left when the credits roll.
What is left is depth -- more artifacts, deeper faction/dialogue reactions to who you pretend to
be, and the next district past the Docks.
