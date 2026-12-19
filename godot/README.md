# godot/ -- the new front end

Granadad is moving off the hand-built renderer and onto Godot 4. The sim stays C++ and gets
wired in underneath. This folder is the Godot project.

The world gets built here first, for looks. Then the sim comes in underneath and runs on
whatever ground the cell ended up with -- not the other way round.

## Run it

Godot 4.8. Point it at this folder:

    godot --path godot                                                     the title, then the game
    godot --path godot -- --scene=res://licensed/scenes/tarwalk_gull.json  straight into a cell, as nobody in particular
    godot --path godot -- --scene=res://licensed/scenes/knights_demo.json  walk Synty's Knights town
    godot --path godot -- --mood=noon                                      noon | gold | dusk | cave, and it stays that all day
    godot --path godot -- --hour=23                                        start the clock at eleven at night -- see The hour
    godot --path godot -- --look=toon                                      banded light

WASD, mouse, Shift to run, Space to jump, Ctrl to crouch, F11 fullscreen, Esc is the pause page.
E talks to whoever you're looking at, goes through a door, or reads a thing. J is the casebook.
Left mouse swings (hold it to go in hard), right mouse is your guard -- see Steel.
C opens the crafting you've got to hand, X turns to the next one you know -- see Craftings.
1 through 0 and the mouse wheel are the quick bar -- see The quick bar. M is the map -- see The map.

A pad works too, the old build's layout. Every button just stands in for the key it'd be, so
anything that takes a key takes the pad.

- **In the world:** left stick walks (a gentle push walks slow, press it to run till you let the
  stick go), right stick looks, right trigger swings, left trigger guards, A is E, B crouches,
  Y jumps, right bumper casts, D-pad left and right step the quick bar, D-pad up's the casebook,
  Start's the pause page and Back waits.
- **My calls for what the old build left free:** X turns the ring, left bumper's the pack, the
  right stick pressed is the sheet and D-pad down's the map.
- **On a page:** the D-pad or the left stick picks, A takes, B and Start back out, the bumpers are
  left and right, Y is Space and X is the page's other thing (drops in the pack, takes it all off a
  body, forces a lock).

The keys page shows the pad's layout when one's plugged in. The deadzone (18%, the whole push not
an axis at a time), the edge (95%), the triggers (12%) and the cubic look (about 220 degrees a
second all the way over) are the old build's. Which button's which is InputMap's, the same actions
the keys are (`project.godot`'s `[input]`, `game/actions.gd`): a button presses the first key its
action's on. `game/pad.gd` is the rest of it, and this checks it:

    godot --headless --path godot --script res://tools/pad_check.gd

## The art

Everything licensed lives in `godot/licensed/`, which this repo ignores: the Synty packs, the
Malbers clips, the Kenney and LOT sounds, and what gets built out of them (the kit index, the
cells, the baked clips). It's its own private repo, with Git LFS for everything that isn't text,
and it's cloned straight into that folder:

    git clone https://github.com/Liefwarrior/FlameOfMercolas-art godot/licensed

The first time, from the PC that has the art, `tools/art_repo.ps1` makes that repo and pushes it.
On its own it only says how big the push is; `-Go` does it. It stops if the folder's over 9 GiB,
because GitHub's free LFS is 10 GiB stored and 10 GiB downloaded a month. Every clone counts
against the 10 downloaded, so clone it where it's wanted and not on every throwaway checkout.

## Cells

A cell is one Morrowind-style chunk of Granadad. It's a Python file in `cells/` that places kit
pieces by name -- so the file in git is only names and numbers, no art.

    python godot/cells/tarwalk_gull.py        writes godot/licensed/scenes/tarwalk_gull.json

`tools/cellkit.py` is what a cell is written with: `put` a piece, `box` and `ramp` for ground,
`lamp`, `smoke`, `camera`, and `place` for the named spots the sim will be told about (doors,
gates, pier heads, where you come ashore). `boarding` is a run of upright lapped boards, for
anything built of planks (Merle's boathouse, inside and out). A street also wants `c.bounds(x0, z0, x1, z1)`: where
the cell stops for the sim. Past the gates it's backdrop, and without bounds the sim's map runs
on out over it.

Before the first cell, once per machine:

    python godot/tools/kit_index.py <Unity>/Assets/Synty godot/licensed/kit/index.json --stage godot/licensed/synty "^SM_"
    godot --headless --path godot --import
    godot --headless --path godot --script res://tools/kit_catalog.gd

That indexes every prefab in the packs, copies the models in, and measures them. When you don't
know what a piece looks like, `tools/kit_sheet.py` lays a pile of them out with labels.

First cell is `tarwalk_gull`: the Tarwalk at the foot of Saltgate Rise -- the Gilded Gull and its
plaza, the Weighhouse and the crane, the Rise up through Ropewynd to the Inner Wall gate.

### Indoors, off the short list

Most of the ward's doors want a room behind them, and none of them wants one drawn from nothing.
`tools/interiors.py` is the short list of what a Trojian building is on the inside. A cell picks
one, says who keeps it, what's in its boxes and which street door it goes back out of:

| kind | what's in it | boxes you can fill |
|---|---|---|
| `shop` | a counter across the room, stock on the walls, the keeper's cot behind it | `till`, `chest` |
| `taphouse` | a bar down one wall, casks, tables and forms, a hearth, a cot in the corner | `cashbox`, `cellar` |
| `bunkhouse` | hammocks down both walls, the keeper's desk by the door, a stove | `lockbox`, `seachest` |
| `workshed` | benches down the walls, trestles, stock by a big door, a desk nook, bunks | `strongbox`, `toolchest` |
| `house` | a hall with a hearth and a table, a press, a curtained bed | `press`, `coffer` |
| `hut` | one room, a fire on the floor, a pallet | `crock` |

    i = Interior("sailmakers_loft", "workshed", "The Sailmaker's Loft", back=("tarwalk_gull", "loft.door"), work=LINEN)
    i.keeper(HERO % 90, name="Sailmaker Luff", who="luff", job="trade", call="Sailmaker", **plain("m", "02_B", 12, 8))
    i.hand("SM_Gen_Chr_Street_Female_01", "Stitcher")
    i.fill("strongbox", "The loft's strongbox", ["letter"], coin=14, lock="plain")
    i.done()

`keeper` stands them at the room's post by day and sits them on the edge of the bed from nine at
night till six (`abed=`), or `lodges_out=True` for somebody who walks in of a morning. `hand` is
hired help at the next place the room has for one, there six till eight. `fill` puts a stash on
one of the room's boxes -- the cell file carries it, so nothing goes in `searches.json` (a row
there for the cell still wins), and it's the keeper's: lifting from it is thieving. `i.c` is the
cell underneath for whatever makes this one its own (the loft's sail on the floor).

Two things the kit needed from the game, and any cell can use them: `c.stash(...)` for a box the
cell carries itself, and `night=((x, z), (face x, face z), (from, to))` on a `person` for where
they are instead between two hours.

Three more legs a play has: `hours:4` waits that long off the wait page (and won't where the page
wouldn't), `punch:finch` stands you in front of somebody who's only stood about, throws the first one
and keeps on for him and nobody else till he's on the boards, and `hook` presses E on whatever a hook's
put on the prompt. `plays/the_tenant.txt` is the Quiet Tenant with all three, sheet to hand-in. Finch is the Mission's
and wanted breathing, so while the sheet's live he doesn't mean you harm when you go for him
(`Tenant.wanted_alive`, asked by `game/nemesis.gd` on the blow). That keeps it a bar fight however
bloodied he gets, and a man put down in a bar fight is only down. Before that he swung back meaning
harm, the sim called it lethal the moment he was bloodied, and the blow that dropped him killed him.

In a play, `stash:chest` stands you at that box with a clear look, opens it off the real prompt, saves the
page (`stash-chest.png`), takes the lot and shuts it; a locked one says its lock and is left alone
(`plays/the_short_list.txt` does both in the Hardtack Oven: three loaves out of the chest, a plain lock on the till).

Casting: nearly every hero preset in the pack comes in plate, and a baker in plate is no baker.
`plain(sex, cloth, hair, beard)` takes the iron off a preset and puts a shirt and slops on it in one
of the pack's thirteen colourways, so the preset is only the face:

    i.keeper(HERO % 12, name="Baker Hobb Crumb", who="crumb", job="trade", call="Baker", abed=(19, 3), **plain("m", "04_A", 5, 11))

Keep off the presets with pointed ears (10, 27, 29, 76, 96, 107) -- there's nobody like that in the ward.

    python godot/tools/interiors.py           one of each, empty, as licensed/scenes/_interior_<kind>.json
    python godot/cells/sailmakers_loft.py
    godot --path godot -- --title --saves=C:/some/folder --play=res://plays/the_loft.txt
    godot --path godot -- --title --saves=C:/some/folder --play=res://plays/the_short_list.txt
    godot --path godot -- --title --saves=C:/some/folder --play=res://plays/the_east_doors.txt
    godot --path godot -- --title --saves=C:/some/folder --play=res://plays/the_third_batch.txt
    godot --path godot -- --title --saves=C:/some/folder --play=res://plays/the_nine.txt

Off it so far, each a house the street's rows had already rolled with a door hung on it:

| site | room | kind | who | where the door is |
|---|---|---|---|---|
| K26 | the Sailmaker's Loft | workshed | Luff, four stitchers | Ropewynd, next door east of Brann's |
| K27 | the Hardtack Oven | shop | Crumb, two hands | Ropewynd, over the way from Brann's |
| K23 | the Cooper's Shed | workshed | Stave, four journeymen | Ropewynd, two doors up from the Loft |
| K05 | the Lantern Room | taphouse | Sethra, a pot-girl, three drinking | the Tarwalk, west of the Gull's plaza |
| K04 | the Bilge | taphouse | Redda, a potman, three sailors | the Tarwalk, east of the Weighhouse |
| K15 | Fenner's Pawn | shop | Fenner behind a grille, one clerk | the east end, the row behind the working yards |
| K29 | the Long Store | workshed, no beds | Dray, four hands -- nobody after eight | the east end, same row, a door west of Fenner's |
| K19 | the Rows | bunkhouse | Vetch, two lodgers from dusk | the Gullet's back lane, far side |
| K28 | the Slop-Chest | shop | Neddry, two folders | the back lane, next door west of the Rows |
| K18 | Squall's Bathhouse | bunkhouse, half its hammocks out for the plunge | Squall, an attendant, a stoker | the east end, the yards row, west of the Long Store |
| K11 | Salt Row | workshed | Salla, three knife-hands, a curer | the Tarwalk's west run |
| K02 | the impound keeper's hut | hut | Cull | in the impound yard -- the one room with a house built for it (`cells/tarwalk_gull.py`) |
| K36 | the Counting-House | shop, barred to the joists | Gilt at the wicket, a Watch spear at each shoulder, the vault chest behind | Ropewynd, the east corner of the Saltgate crossing |
| -- | Widow Sedge's (the clerks' rooming house) | house | Sedge from dusk (Harl's yard has her by day), three lodgers | Ropewynd, four doors west of the Counting-House |
| C1 | House Quayward | house, dressed up | Ceffa, her heir at her elbow, three kin at the board | Ropewynd, the west corner of the crossing, uphill side |
| K07 | the Ropewalk | workshed, `deep=26` | Hemp, four at the benches, three on the walk | the Tarwalk's west run, two doors past Salt Row |
| C3 | Saltgate Terrace | house | Tarl Saltgate at his baskets, three tenants | the head of the Rise, the first house west of the gate court |
| K09 | Ulwer's Pitchfield | a yard on the street, and a hut for his nights | Ulwer in the gate by day, one boiler | the quay's edge at the Tarwalk's west end; the hut's the door over the way, by the west gate (`cells/tarwalk_gull.py`) |
| K22 | the Netmenders' Arcade | a colonnade on the street, and a house for her nights | Withy on the bench, four menders | against the north row where the west pier comes ashore; hers is the middle door under it |
| C4 | Mag's ruin | built in the street cell, no door | Mag and two squatters, there day and night | the Gullet's landward side, a lot the row rolled a house for and then lost (`cells/east_end.py`) |
| -- | Herdis's goat pen | a pen on the street, and a hut (the lean-to) | Herdis by the hurdle; the goats are shut in the shed, the kit has none | through the old wall at the east end of the Gullet's back lane |

Which house is which is my pick off the gazetteer's clusters, not canon -- move a door by changing one
line in `cells/tarwalk_gull.py` or `cells/east_end.py`. A keeper's first words are a row in
`content/raws/dialogue/greetings_keepers.json`. `Interior(..., beds=False)` racks a workshed where the bunks
would go, for a keeper who lodges out (`lodges_out=True`); `slung=(6.75, 8.55)` hangs fewer hammock rows in a
bunkhouse and leaves the floor for something else; `deep=26` is the same room with the back wall further off, and
the floor between is the cell's to fill (the Ropewalk's walk). A door's `tall` is the way through, not the leaf: under
about 2.2 it sits below the eye and the prompt never comes.

A built room says what kind it is (`"kind"` in its JSON). The things people say as you go by indoors
(`pass.room.*` in the barks) were written for a taproom, so only a taphouse says them now; a shop or a
bunkhouse says its own: `pass.shop`, `pass.workshed`, `pass.bunkhouse`, `pass.house` and `pass.hut`,
new tables on the end of `barks/voice_barks_more.json` (`Street.room_key`, `tools/voices_check.gd`).
A room's windows go by the hour. `roomkit`'s `window()` marks its glass and the light behind it as the
day's (`"day": true` on the block and on the lamp), and the scene turns both with the sun: hot glass and
a wash across the floor by day, a cold slate with a little moon in it after dark, when the room's lit by
its own fire and lanterns and nothing else. Any cell gets it by building its windows through the kit;
`c.box(..., glow=, day=True)` and `c.lamp(..., day=True)` do the same for a one-off.

## People

People are Synty's rigged characters, standing in a cell and moving on clips made for a different
rig. Once per machine, after the kit steps above:

    python godot/tools/kit_people.py <Unity>/Assets/Synty godot/licensed/kit/people.json --stage godot/licensed/synty --clips "<Unity>/Assets/Malbers Animations" godot/licensed/anims
    godot --headless --path godot --import
    godot --headless --path godot --script res://tools/clip_bake.gd

The first line indexes every character prefab (which bodies are switched on, what they wear) and
copies the rigs, their textures and the motion clips in. The last one retargets the clips onto
each Synty rig and writes one clip library per rig into `licensed/anims/baked/`. The clips were
made on a rig that rests with its arms down and Synty's rests with them out, so the baker carries
each limb over by where it points, not by raw joint angles.

In a cell it's one line a head:

    c.person("SM_Chr_Soldier_01_Black", x, y, z, face=(x2, z2), clip="stand", name="Sergeant Vess")

`name` is for the sim's book -- nothing draws it. Clips: idle, idle_look, idle_yawn, stand, walk,
jog, sprint, sit, reach, shake_hands, pick_up, spear_guard. The loader drops everybody onto
whatever is really under their feet, so `y` only has to be close. Somebody sitting gets
`clip="sit", seated=True` so the loader leaves them where you put them -- the sit clip's hips are
about 0.4 m behind the feet, so stand the feet that far in front of the bench.

Give somebody somewhere to be with `beat`:

    c.person(GOODMAN, x, y, z, call="Carter's man", beat=[("gilded_gull.plaza", 7), ((31.0, -9.0), 8)], linger=9)

A stop is a place name or a point -- (x, z) on their own level, (x, y, z) for another -- and
wrapping it as (stop, seconds) says how long they stand there (6 if you don't). They walk the
stops in turn, then home, round and round. `linger` is the wait at home, `pace` scales the walk
(1.0 is 1.3 m/s). Don't end a beat on a door's own spot or a spawn, that's where the player gets
stood. If there's no way between two stops the loader says so and leaves them standing.

The ways come off `game/walk_grid.gd`: the cell read off its own collision in 0.9 m squares --
the sim's tile -- with the real floor height under each one, headroom checked, a step told from
a ledge. Up to 0.36 m is one step and nobody asks how. More than that (up to 0.75 a square) has
to be a stair or a ramp: the ground between the two squares is read in eight strides and no one
stride may rise more than a step. A bench is a ledge. Same eight neighbours in the same order and the same no-cutting-corners rule as the
sim's path finder. Nothing's baked: squares get read as a route asks for them.

`game/sim_map.gd` is the next step down: the same cell written out the way the sim reads a map
-- whole squares, whole 0.9 m levels, one form each (floor, ramp, wall, open). See "The sim's
map" under Checking.

If the sim's been built (see "The sim underneath"), that's who finds the ways: the map goes to
the C++ sim and its own path finder routes every leg, with the squares somebody's stood still
on walled off. The walk line says which it was:

    walk: 4 on a beat, routed by the sim (1582 squares opened, 0 legs it had no way for), 9 ms
    walk: 4 on a beat, 1173 squares read, 17801 questions put, 54 ms

The second is the script's own finder, which is what you get with no sim built, or with
`--no-sim` if you want to see the two side by side. A leg the sim has no way for falls back to
the script's finder and gets counted.

Somebody who shouldn't know the ward's gossip gets `only=True`: they say the lines written for
them (by name or by `call`, see `greetings.json`) and nothing off their trade or the common talk.

`bare=("ShoulderAttach", "KneeAttach")` leaves off every body part with one of those in its
name. The hero presets come dressed for a war, and that's how you get a clerk out of one.
`wear=("Chr_Torso_Male_25", "Chr_HeadCoverings_No_Hair_01")` puts parts back on out of the same
box, by their node names in the rig, in the stuff the rest of them is made of -- `bare` what it
stands in for first. That's the old oil-runner's sea-grey smock and knit cap in the Outfall, the
same rig the old build gave the smuggler, and Finch's plain shirt and slops.

Something that isn't a person and isn't in the kit is `c.critter("rat", x, y, z, face=(x, z),
call="A rat", scale=1.25, foe=dict(kind="rat", hp=4))`. The game builds the body out of plain
shapes (`game/rat.gd`) and it stands in the cell's people like anybody, so steel and the drive
find it. It's got no clips: steel hands it the name of the clip it would've played and it does
what it can (`pose`). A new kind of body is a new script and a line in `_build_critter`.

A foe's `looks` can be cut to size: `looks="SM_Prop_TorchStick_01", looks_scale=(0.9, 0.4, 0.9)`
is a two-metre torch stick made a cudgel.

`tools/people_sheet.py <sheet name> <name regex>...` lines a pile of them up with labels when you
need to pick by eye. `tools/rig_probe.gd` prints a rig's bones, rest pose and clip tracks.

What people say when you haven't asked them anything is `game/voices.gd`, said through the
street (`game/street.gd`), and the lines are `barks/voice_barks.json` as written. It's the old
build's street voice on its old clocks:

- In passing. Walk within a couple of tiles of somebody who can see you and one of them says a
  line to you, from their trade's cell (`job=` is the family, a sailor or a carter in `call=` gets
  their own), then the family's, then anybody's. Indoors it's the room's own cells. A passing line
  every twelve seconds at most, and the same mouth not again for two minutes. Crouched, only
  somebody facing you says anything.
- Overheard. Two people stood still within a tile of each other, in earshot and in sight, talk
  between themselves and you hear one side. Every twenty-four seconds at most. Nobody turns round.
- What they saw. Hit somebody or put them down in front of people and the nearest one who saw it
  says so, by name. With a blade in your hand it's the blade they saw.

A row anybody's said in the last two minutes is passed over, so a crowd that's had its say goes
quiet before it repeats itself. All of it keeps out of the way of a fight and of anything said
to you, for eight seconds after. A line that calls you "he" isn't said to a woman.
`tools/voices_check.gd` checks the picker, the clocks, and a street with a sailor, a pair of
dockhands and a cutpurse in it.

## Talking

Walk up to somebody, look at them, press E. You get their name, what they say, and a list of
things to ask about. Amber words in an answer are new things to ask about -- click one, or pick
it off the list (W/S or the arrows, E to ask). Esc or Tab walks away.

Every line lives in `content/raws/dialogue/` -- the same files the sim reads, so there's one copy
of everything anybody says. Two things are new in there: `greetings.json` (first words, and what
they say when you come back -- by person, or by what the scene calls them, or by trade) and `ask` on a topic (what the list calls it -- "The body at the
grate", not the topic's title). `game/talk.gd` picks the line the way the sim's topic catalog
does: the person, then their trade, then common talk, then a brush-off. It's a stand-in and goes
away when the sim comes in underneath.

To make somebody in a cell speakable give them a trade, and a notable id if they're one of the
forty:

    c.person(HERO % 6, x, y, z, who="venn", job="trade", call="Landlord")

`call` is what the prompt says before you know their name. No `job`, no talking.

The grain for anybody writing lines: the Emperor and the Wielder compete for Granadad (think
Almalexia and King Hlaalu Helseth in Mournhold). Crown people -- the Harbormaster, the Watch, the
Bond -- answer the white cloth because the law says they must, and it costs them. Flame people
are the other camp. Nobody says so to your face. And no two people talk alike: Venn is smooth
and the closest the Docks has to a talker, Crell answers exactly what you asked, Vess is plain and
glad to be rid of it, a serf says six words and leaves.

Keep it short, and let the lengths swing (Eli, 2026-12-13: less verbose, a bigger spread in how
many words each reply has, and nobody tells you their life story the moment you meet them). A
greeting is a name or a job and one beat. An answer says one thing and hands the rest to its
amber words. Some replies are one word; one long answer a person is plenty. The caps, what to cut
and before/after examples are in `docs/design/DIALOGUE-VOICE.md`, and
`python scripts/dialogue-lengths.py --strict` counts them. The lines already in the game were cut
to fit on 2026-12-13; the shortened rows are in `content/raws/dialogue/*_short.json`, laid over
the originals after the `_more` pages. That pass left everybody talking in the same shape, a
label and then a quip on it, so on 2026-12-17 the lines were said again with a build for each
mouth (whole sentences mostly, the clipped stuff kept for Onna and the Watch); those rows are in
`*_said.json`, laid on last.

Play conversations with no hands (same prompt, same panel, same lines), one frame per person
into a folder:

    godot --path godot -- --scene=res://licensed/scenes/tarwalk_gull.json "--talk=door:gull;venn:the-bloodletter,weighhouse-ledger;door:street;vess:the-bloodletter" --snap=C:/some/folder

Leave `--snap` off and the last conversation stays open for you. After touching the lines run
`python scripts/dialogue-lengths.py --strict` and the sim's linter (any native build has it):
`granadad-lint-dialogue <repo>/content`.

A long one's easier kept in a file. `--play=file` takes the same legs, one to a line (or a few
with `;` between), and anything after a `#` is a note to whoever reads it next:

    godot --path godot -- --title --saves=C:/some/folder --snap=C:/some/shots --play=res://plays/creation_to_credits.txt

That file's the whole slice with no hands: the title, somebody made from nothing, the ward, the
Outfall, a save in the Old Stone and a load back into it, the Thin Fellow, Merle, the ring, the
cards, the credits, and out onto the Tarwalk in the morning. About seven minutes. A leg that
can't be done stops the run and says which one, so it's the first thing to run after touching
anything a door, a lead or a fight hangs off.

## The casebook

J opens it. It's the case as you have it: what you've been told to go and look at, what you
found when you did, who pointed you there, and what each thing points to next. A few words in the
corner tell you when something goes in.

The leads and every word on the page come from `content/raws/quests/casebook.json` -- the sim's
own file. The `book` block on each lead is the same text in sentence case for this page (the old
page set everything in capitals).

`game/casebook.gd` keeps a lead the way the sim does (not heard of, heard of, looked at, then
followed or gone cold). It's a stand-in like `talk.gd`, and it bends two rules so the case can be
played by talking before there are rooms to stand in: hearing about a thing puts its lead in the
book, and a lead with a person behind it is read by asking that person everything they have on
it. Grieve is the test of that one -- ask him everything he has on the Bond and the Bond counts
as looked at. (It used to be Crell, until the ledger went on his desk as a thing you read.) Both
bends want a yes or a no when the sim
comes in. The second one switches itself off for any lead that has a thing to stand at (see
"Things you read") -- once the body is in a room, nobody can talk you past looking at it.
The end of the trail is never read by asking either. The Drowned Hold is a place you go into,
and Tolley telling you about it doesn't count as going.

Whoever is sitting on a lead you've heard of gets a small amber mark over their head until
you've read it. It's in the world, it hides behind walls, it marks the person and not the way.
When the rest of a lead is a thing or a place, the mark comes off the person as soon as they've
said everything they have on it, and stays on the thing or the door. So the mark always means
"there's more here", never "you've already had it all".

A dead end can turn around. The Outfall grate reads as corroded shut and goes cold -- struck
through, kept in the book. Once you've read the Drowned Hold, the Outfall comes back under "to
look at" with what it said the first time struck out and "It went nowhere. Look again.", the
corner note says it's back, and the mark goes back on the grate (and on the Hold's door out,
since that's the way to it). Look at the grate a second time and it reads different words, and
the page files what the lead says once it's turned. That's the sim's own rule -- `reopenedBy`,
`reopenFound`, `reopenDetail` in the raws, worked out from the other lead's state, nothing extra
kept. The one new key is `book.reopenSee`, the words for the second look. The sim doesn't read
that one yet.

The no-hands drive knows about all of it: `vess?` walks up and looks without speaking, and a leg
called `book` opens the casebook and turns to the leads you name:

    "--talk=boatman:the-bloodletter;vess?;door:gull;venn:the-bloodletter,weighhouse-ledger;book:weighhouse-ledger,the-outfall"

A leg called `page` puts one of the other pages up, saves how it looks if there's a `--snap`, and
shuts it: `page:grimoire`, `page:journal,letters` (or any other tab), `page:work`, `page:bench`
(which only comes up if you hold the rung, and prints what the priest said if you don't).
`plays/the_pages.txt` is the Mission's flagstones read, the oath and a lesson off Maell so the
grimoire has a crafting in it, and then those four. Anything that stops the world takes the
compass, the bars and the errand plates off the glass -- only the pause page keeps the clock.

### Letters

Some leads keep paper: Maell's three letters to the Cathedral that nobody answered are with the
Mission's flagstones, Crell's memo on the struck line is with the Weighhouse ledger. Other
people's post, read and not received. It's the old build's letters shelf
(`quests/bloodletter_letters.json`), and it lives in the journal (L) under a Letters tab, each
one linked off its lead's entry and back to it.

The gate's the old one too: a letter's yours once you've stood over its lead -- looked at or gone
cold, never just heard of -- because the lead's own words are what tell you the paper's there. The
corner says PAPER WITH IT the first time. One marked `handed` reads the moment its lead's in the
book. The writ's one of those, and it's in your hand the moment Maell hires you. The mission
sheet's the other, and its book isn't in this build yet, so that one doesn't come up.

`game/letters.gd` reads them, with a `_more` page laid over by id.
`quests/bloodletter_letters_more.json` does two things: Crell's address line stops calling the
Wielder "his", and the closing dispatch is rewritten. As it stood it read as Gabri working this
case on the Docks, and that's you, and you're not Gabri. Now it's Gabri writing from away, on the
apprentice's word, and it's on the shelf under the Drowned Hold's lead (`shelved` on a row still
keeps one off).

    godot --headless --path godot --script res://tools/letters_check.gd

### The shelf: the Eviction

A second case, in the same book. `Casebook.SHELF` is the list of cases that sit on the shelf till
somebody hires you for them, and right now it's the one: `quests/eviction.json`, with
`quests/eviction_more.json` laid over it for the page's words (the old build's caps lines in
sentence case, word for word). J shows it under its own title below the Bloodletter's leads, and
the journal lists its leads by what they are, since three of them are in the one compound.

`game/eviction.gd` is the case. Father Maell has a topic, "The Mission's writ". Open Hand under 15
and he says no, with his number and yours in it, and the topic stays for when you come back. Over
it and the writ's in your hand (and under Letters), and the gate at the east end of Ropewynd is
marked. Then:

- the Netters' Compound (`cells/netters.py`): the plaque inside the arch, the court, the stair up
  to the deck the roof people rent, and the Marrow door, which isn't off the court at all. It's
  through under the east wing, on the lane the lamps don't reach. That lane comes out in the
  Gullet's back lane (east_end).
- the Marrow door does something (`act="marrow"` on the clue, `Eviction.act()`). First E is a
  look, like any lead. After that it's Knock, then Serve the writ. They're on the quay by day, so
  it only answers from six in the evening to midnight, and says so otherwise.
- served, walk back in through the Mission's door and that's it: the book shuts, Maell's line
  goes up in the corner, and the Evictor comes off the charity shelf into your pack. Or any time
  before it's served, "Give the writ back" at Maell: the book shuts the other way, nothing's paid,
  and it's a deal walked out on as far as your standing with him goes.

Before you're hired the plaque's a plaque and the door's a door. You can read them, they don't go
in the book, and nobody answers a knock.

The lines are `barks/eviction_barks.json`. Nobody's stood in the Marrow doorway and no light
shows under it yet.

    godot --headless --path godot --script res://tools/eviction_check.gd
    godot --path godot -- --title --saves=C:/some/folder --snap=C:/some/shots --play=res://plays/the_writ.txt

### The shelf: the Quiet Tenant

The Mission's sheet (`quests/mission_sheet.json`, `game/tenant.gd`), the old build's courier
case with the old build's rules. You don't go and get this one -- it comes to you:

- six seconds into a run Onna's at your elbow with paper. The Gull's lead is in the book and
  the sheet's under Letters already. Six more and you're told that's where it is.
- Finch is in the Gull's corner settle from ten at night till three, and at his hut in the
  Gullet the rest of the day. The corner's end board reads as the snug (`gull-door`), the settle
  is him (`snug-stool`), and the travelling box is the strongbox in the south room upstairs,
  the one over the corner (`stair-box`) -- it's read when you get its lid up, lock and all.
  The box isn't needed for the close, same as before.
- put him on the boards with your hands. Steel kills him and a dead man's no use to anybody.
  He's down for six seconds, and while he is, E is "Take him up". He's over your shoulder: gone
  from the room, and he doesn't get up.
- walk in through the Mission's door with him and it's done. The book shuts on the case.
- and then he's gone for the run. No Finch in the Gullet or the Gull, so nobody to fence to,
  no joining the roofs through him and no work off him. That's the price of doing the errand.

The Gull has no partition, so the snug is the corner settle -- it was already the worn place.
Both this case and Finch's own Skyrunner line are called the Quiet Tenant. On purpose.

What it doesn't do yet: there's no putting him down once he's up, nothing's different about
carrying a man through the streets (nobody looks, the Watch doesn't care), killing him just
leaves the case sat open, and the bouncer coming for you on the first swing is whatever the
Gull's door already does about a brawl.

    godot --headless --path godot --script res://tools/tenant_check.gd
    godot --path godot -- --title --saves=C:/some/folder --snap=C:/some/shots --play=res://plays/the_sheet.txt
    godot --path godot -- --title --saves=C:/some/folder --snap=C:/some/shots --play=res://plays/the_tenant.txt

The play is the courier's half. `plays/the_tenant.txt` is the rest: ten o'clock, the punch, Finch on
the boards, up over your shoulder, Kled seeing the pair of you out, and in at the Mission's door.

## Doors

A door is how you get from one cell to the next. Look at it, the prompt names what's behind it,
E fades out and loads the other cell. Everything you've heard and the whole casebook come with
you.

    c.door("weighhouse", 18.2, 0, 2.0, 180, to="weighhouse", at="door",
           label="The Weighhouse", leads=["weighhouse-ledger"], wide=2.1, tall=2.9)

`to` is the cell's file name and `at` is a `place` in it to arrive on. The yaw is the way
you're facing when you stand in front of the door. `leads` is which casebook leads are behind
it -- a door with an open lead behind it gets the same amber mark a person does. A door to a cell
nobody has built yet stays a wall, so you can put doors in ahead of the rooms. Give one of those
`shut="The King's Bond"` and looking at it at least tells you what it is (no E, it still
doesn't open). It carries its mark either way.

A cell says where it is with `c.title = ("The Docks of Granadad", "The Weighhouse", "")` and
that goes up in the corner when you walk in.

Rooms are their own cells with `c.defaults = {"mood": "room"}`: no sky, no sun, a little dust
in the air, and whatever lamps and windows the cell hangs. The shell is plain `box` blocks
(stone, plaster, timber, boards) and the kit is for dressing it. `tools/roomkit.py` has the
bits every room wants -- flagstone floors, a lit window, a hanging lantern, a candle, a plank
door in a stone frame. `cells/mission.py` is the one to copy (the Weighhouse still carries its
own copies of those).

A room under the ground can ask for more of its own murk with `"fill"` (the room's ambient, 0.16
as made) and `"exposure"` in its defaults -- the Outfall's at 0.75 and 1.1. The renderer crushes
the bottom of the curve hard, so a cellar with nothing but its lamps reads as black where the
lamps don't reach. On Forward+ with the bounce on, a fill only gets half its lift.

Three more things a big dark room wants, all in `cells/drowned_hold.py`:

    c.spot((x, y, z), (x, y, z), color=SKY, energy=8, reach=13, angle=9)   a shaft of light, with the dust in it
    c.lamp(x, y, z, ..., fall=0.45)                                        a lamp that carries across the room
    c.box(..., unseen=True)                                                a block nobody sees that still stops you

`spot` is the day coming down through a hole in a roof -- from here, to there. A plain `lamp`
dies off fast (that's right for a candle), `fall` under 1 lets it reach. `unseen` is the kerb
round a hole in a floor: you fall for real in this, so a hole you're meant to look down and
not go down needs one.

The no-hands drive goes through doors too. `door:weighhouse` walks up to that door and uses it
(off the real prompt), `see:hall` takes a frame of wherever you're standing:

    "--talk=boatman:the-bloodletter;door:weighhouse;see:hall;crell?;crell:weighhouse-ledger;read:ledger;crell:vanished-clerk,kings-bond,harls-yard;book:weighhouse-ledger,harls-yard;door:street;see:back"

Point `door:` at one that isn't opening and the drive prints what it says (`door: merles stays
shut: Merle's Boats. Barred on the inside.`), takes the frame and carries on.

Outdoor cells join at gates. Give a door `walk=True` and there's no E -- you walk through the
arch and you're in the next cell, facing the way you were going:

    c.door("east.end", 64.2, 0, -4.5, -90, to="east_end", at="gate",
           label="The Strand and the Gullet", leads=[...], wide=3.2, tall=3.8, walk=True)

A gate only takes you once you've stood clear of it, so arriving next to one doesn't bounce you
straight back. `townkit` has `gate_wall` and `tower` so both sides of a gate are the same wall.

A door can wait on the casebook. `after` is a lead: till that lead's been followed the door isn't
there at all. `over` is the name of a thing you read in the same spot -- once the door's open
it takes the prompt off it, so the grate you leaned on is the grate you go in by. `says` is the
line under the place name when you arrive that way:

    c.door("outfall", OUT_X, y, z, 180, to="outfall", at="grate", label="In through the grate",
           after="the-outfall", over="grate", says="The bars are sawn through ...")

A door can wait on a fight too, and a door can hand you something. `needs="thin"` keeps it
shut till that one's settled -- its `shut` line shows till then and goes when he does.
`gives="ember"` puts Gabri's ember in your hand the first time you go through, and `beat` is
the lines that go up on the glass once you're stood on the far side:

    c.door("west", ..., to="tide_run", at="door", needs="thin", shut="The way on, and he sits where he can see it.")
    c.door("outfall", ..., gives="ember", beat=["GABRI'S AT THE BARS. ...", "FOR THE THIN FELLOW. ..."])

A door can end the case (`ends=True`) and a door can wait on the case being over
(`when="ended"`). Both are in The ending.

Indoors a cell can name its rooms -- `c.room("The Cut", x0, z0, x1, z1)` -- and the corner note
says which one you've walked into, once each (the log line is `room: The Cut`).

## Things you read

Some leads aren't a person, they're a thing in a room. Walk up, the prompt names it, E and you
look at it: the camera settles on it and the box says what you see. Step back when you're done.

    c.clue("body", x, y, z, "The dead man", lead="mission-backroom", size=(2.3, 0.6, 1.1), yaw=180)
    c.clue("roll", x, y, z, "The roll of the fed", size=(0.9, 0.5, 0.7), yaw=180, see="Father Maell's roll. ...")

With a `lead`, looking is what reads that lead in the casebook, and the words come from the
lead's `book.see` in `casebook.json`. Words in `{topic|braces}` work the way they do in talk --
looking at the cuts gives you the cuts to ask about. Without a lead it's just a thing worth
reading and the words are the `see` on the clue. The yaw is the side you stand on. A thing with
an open lead on it gets the amber mark. `back=0.45` is for the no-hands drive: how far off it
stands to read the thing. It works that out itself (further back from a tall thing) and that's
wrong for a box you look down into.

Give a clue `needs="thin"` and it isn't there till he's settled. Then it's wherever he went
down, read from the side you were stood on. That's how the skin works.

In the drive, `read:body` stands you in front of it and reads it off the real prompt:

    "--talk=door:mission;maell:the-bloodletter,mission-body;read:body;onna:mission-body,the-outfall;read:flagstones;book:mission-backroom,mission-flagstones;door:street"

And this one plays the case east from the street -- Crell, out the gate, everybody on the Strand
and up the Gullet, the planking, the grate, the cart doors, and in at the Hold's back door:

    "--talk=boatman:the-bloodletter;door:weighhouse;crell:weighhouse-ledger;read:ledger;crell:vanished-clerk,harls-yard,kings-bond;door:street;door:east.end;grieve:kings-bond,vanished-clerk,the-flame;harl:harls-yard,drowned-hold,wrackhouse-salvage;read:planks;dagny:wrackhouse-salvage,tarry-jek,the-outfall;jek:tarry-jek,wrackhouse-salvage,the-outfall,drowned-hold;cobb:kennel-row,drowned-hold;read:grate;tolley:drowned-hold,kennel-row;read:cartdoors;door:hold;book:drowned-hold"

The end of it, from the east gate (`--scene=res://licensed/scenes/east_end.json --spawn=gate`):
the grate while it's still a dead end, into the Hold, all four things in there, back out, and
the grate again:

    "--talk=cobb:kennel-row,drowned-hold;read:grate;tolley:drowned-hold;door:hold;read:corner;read:bedrolls;read:crate;read:hung;book:drowned-hold,the-outfall;door:out;read:grate;book:the-outfall"

## Things that hang

    c.put("SM_Prop_DeadBody_Nomad_01", x, y, z, yaw=200, pitch=-15, roll=-90, hung=[hx, hy, hz], front=[fx, fz])
    c.box(..., hung=[hx, hy, hz])

`hung` is the point a thing hangs from. It's out of the collision, it turns a little in the
draught, and everything hung from the same point turns as one -- a board on a man's belt goes
round with him. Give it a `front` (the way it faces, x and z) and it's somebody: once a light
you're holding has found them they turn to you, and go on turning to you. The light is the
lantern wisp, and found means well inside it, about six tenths of its throw. Nothing else wakes
them and it's all they do. Stand an unseen box under them or you walk through.

Some of them aren't dead. Give a hung person `foe` with a `trap` in it and he stays on his chain,
out of the fight and off the map, while you're stood in the doorway. Get `clear` metres (6 by
default) in from `door` and he comes down, and the next one `apart` steps (50) after him, one
at a time. The body on the hook goes, a fellow drops to the floor under it with a jolt and a
thud, and he's awake and after you. A save that has him dead loads him off his chain too.

    foe=dict(kind="knife", hp=14, trap=dict(hook=hook, door=[x, z], clear=6.0, apart=50))

`tools/trap_check.gd` stands in the door, walks in, and counts them down:

    godot --headless --path godot --script res://tools/trap_check.gd

`cells/hanging_hall.py` is the one to copy. Of the kit's three dead bodies only `Nomad_01` is laid
out straight enough to hang -- the other two are sprawled, and off one ankle they stick out
sideways. It lies face down, so its front is -x at yaw 0, and a pitch of about -15 brings its
weight under the boot the chain's on.

## Steel

Anybody a cell marks as a `foe` will fight you. Left mouse swings: tap for a quick one, hold it
a quarter second and it goes in hard (twice the blow, more wind, slower getting your arm back).
Right mouse is your guard. E picks up what a man drops when he goes down, and what you had is
left where his was. Two bars bottom left, health over wind, and that's all there is -- no
magicka, no levels.

None of the numbers are Godot's. What a blow does, what a guard keeps of it, what a swing costs
in wind, how long a wind-up runs -- it all comes over the bridge from the sim, so it's the same
fight the tavern has. `game/steel.gd` only has the bodies and the clock. Which means no sim dll,
no fight: everybody just stands there.

Two clocks, both the sim's. A foe on the street swings on the tavern's rhythm. A foe the cell
gives a `kind` (`knife`, `rat`, `merle`, `thin`) is one of the Outfall's and runs on the
dungeon's numbers: he only sees you in front of him (six squares), only hears you close (two),
takes half a second to turn and draw, won't come further off his post than his leash, and a
fight in earshot of his mates brings them in one at a time, a second and a half apart. In reach
he winds up, and for the last half second of it you can see it coming -- step out and he has
to start over. Hit him hard and he's knocked off it.

    c.person(HERO % 71, 2.0, 0, 7.5, face=(20, 7.5), call="A one-scar knife",
             foe=dict(weapon="knife", looks="SM_Wep_Knife_Small_01", kind="knife", sleeve=True, hp=16))

`weapon` is a row in `content/raws/items/items.json`, `looks` is the kit piece in his hand,
`sleeve` keeps it out of sight till he's onto you, and `call` is what the plate names him if he
puts you down. A foe has no `job`, so there's no talking to him.

Lose and the screen goes dark with the sim's own epitaph ("PUT DOWN IN THE OLD STONE. BY A
ONE-SCAR KNIFE. BY STEEL."), holds, and then it depends where you were. Under the ward (the
Outfall, the Old Stone, the Hanging Hall, the Parlour) you're stood back where you came into the
cell with what you were carrying. Anywhere else the plate says A WEEK GOES BY and you come to in
at the Mission's door the morning you're up, whole, with what you had: the days, the link meter
and the Watch's heat have all moved on a week, so the omens' gifts are back too. The list and the
lines are in `game/rest.gd`. When the court's in, hanged won't be one of these -- that's the end.

    godot --headless --path godot --script res://tools/week_check.gd

Who you put down stays down. Leave the cell and come back and they're lying where they fell, and
what they dropped is where it was left unless you took it. It's kept for the run, not saved.

The first room to fight in is `old_stone`: room 6 of the dungeon draft. Ashlar older than the
port, one cracked glowstone, and the three sleeve-knives the sim's own Outfall keeps there, stood
where it stands them -- two at the stone with their backs to you, one on the west door. Walk wide
and they never turn.

    python godot/cells/old_stone.py
    godot --path godot -- --scene=res://licensed/scenes/old_stone.json --spawn=stair

The stair goes up to the Outfall and the west door on to the Hanging Hall. Weapons are kit pieces
like anything else. If a cell can't find `SM_Wep_...`, stage them and import again:

    python godot/tools/kit_index.py <Unity>/Assets/Synty godot/licensed/kit/index.json --stage godot/licensed/synty "^SM_Wep_"
    godot --headless --path godot --import

Two of them talk first. The Thin Fellow and Merle (`kind="thin"`, `kind="merle"`) say their
line the moment you're four squares off and in sight, or the moment you hit them, and only then
come on. The lines are the raws' (`quests/dungeon_outfall.json`), and so is what goes up when
they're settled.

Under the ward there's THE ANSWER, same as the sim's. Catch a blow on a whole guard, or let him
swing at a raised guard and miss, and he's open for a bit under a second. The glass says so. A
blow landed while he's open is three times the blow and it reels him. Not rats, and not on the
street.

The Thin Fellow doesn't go down to steel. He takes half of anything on his blade till he's
under half, then a hard blow or an answer breaks his guard, and nothing you're carrying takes
him below 1. What finishes him is Gabri's ember. It's handed in at the grate (see Doors), it
sits over the bars as GABRI'S EMBER, SHUTTERED, and in arm's reach of him the prompt is
`E    Open the ember`. Open it while he's whole and he slaps it shut and hits you for it, and
you keep the ember. Open it once he's worn to a third, or his guard's broken, and it catches.
He's settled, the case closes in the casebook, and the door he was watching opens.

He teaches the fight the once, like the old build did. The first time he draws back the fight
holds still and GUARD comes up big across the top -- hold the right button, take it on yours.
Your guard coming up lets him swing. His blade turning on yours holds it again for NOW -- SWING,
and the left button answers. Let the window shut and it's back to the guard, but it only holds
the fight the first time round. Land the answer and it says GUARD, THEN ANSWER and that's the
whole of it. It's 180 steps a hold and 150 for the last word, the old build's numbers. Learned is
kept in the save and the carry, so it never asks again; half through, it starts over next time.

    godot --headless --path godot --script res://tools/duel_check.gd

    c.person(HERO % 85, x, 0, z, clip="sit", seated=True, call="The Thin Fellow",
             foe=dict(weapon="sleeve_knife", looks="SM_Wep_Knife_Small_01", kind="thin", sleeve=True,
                      goes="gap", up=(x, z)))

`up` is where he gets to his feet -- he's sat at a table and can't fight from under it. `goes`
is the place what's left of him leaves by. The room is `parlour` (room 8), through the Hanging
Hall's door:

    python godot/cells/parlour.py
    godot --path godot -- --scene=res://licensed/scenes/parlour.json --have=ember

`--have=ember` starts you with it in your hand, for walking the Parlour on its own. The real way
to get it is in through the grate.

No-hands: `fight` is a `--talk` leg. It walks up to the nearest foe and fights till nobody's
standing, or you aren't. If he's a walk off it goes by the cell's own squares, round the
corners, and looks where it's going.

    --spawn=stair --fight-log "--talk=fight:one;take;fight:hard,guard"

`one` stops after the first man down, `hard` holds every swing, `guard` puts the guard up when
he's winding up, `still` keeps its hands down (that's how you see the put-down), and `shots`
saves a frame every time the drive looks up (wants `--snap`). `take` walks up to the nearest
thing somebody dropped and picks it up. Without `shots` the leg ends on a frame-rate line, same
as a drive's.
`--fight-log` prints every blow with the step it landed on:

    steel: 232  A two-scar knife is onto you
    steel: 237  A one-scar knife has heard it and comes in 180 steps
    steel: 276  you hit A one-scar knife for 5, he has 11 of 16
    steel: 335  A two-scar knife hits you for 12, you have 88 of 100
    steel: 720  you hit A two-scar knife hard for 24, he has 0 of 20
    fight: over at step 931 with 38 of 100 health and 146 of 160 wind, 0 still up
    fight: 932 frames, average 239 fps, 1% low 193 fps, 0 frames under 60

Three more for the Parlour. `ember` opens the ember the first step it'll catch, and `soon`
opens it once too early first so you see him slap it shut. `wait:2.5` does nothing for that
long. `stand:corner,41,-12` puts you on a place looking that way, for a frame of something
that isn't in front of you.

    --scene=res://licensed/scenes/parlour.json --have=ember --fight-log "--talk=fight:guard,soon,ember;wait:2.5;read:skin;book"

Merle's the other one who talks first, room 9 (`cells/tide_run.py`). He's a plain fight: no
set guard, no ember, he goes down at nothing like anybody. `gives` on a foe is what comes off
him when he drops, by its id in the item raws:

    foe=dict(weapon="cudgel", looks="SM_Prop_TorchStick_01", looks_scale=(0.9, 0.4, 0.9),
             kind="merle", gives="ring_of_illusion")

A thing whose raws `slot` is `trinket` doesn't go in the hand you hit with. E on it and it's in
your pocket (`steel.trinkets`), what you were holding stays held, and the glass reads its name
and its `desc`. The kit has no ring, so a trinket on the floor is a small lit band
(`steel._trinket`). `steel.took` fires when one's picked up.

With nobody up and after you, what's in your hand hangs at your side, point down, mostly under
the glass. It comes back up the moment somebody turns on you.

    --scene=res://licensed/scenes/tide_run.json --spawn=door --fight-log "--talk=fight:guard;take;take"

    steel: 191  THE THIN FELLOW: GABRI SENDS HIS APPRENTICE. HE MUST BE BUSY.
    steel: 225  HE SLAPS THE SHUTTER SHUT. "TOO SOON, APPRENTICE."
    steel: 316  HIS BLADE TURNED ON YOURS. HE'S OPEN.
    steel: 318  IN UNDER HIS BLADE. HE REELS.
    steel: 438  HE STAGGERS, BLEEDING BLACK. NOW THE EMBER.
    steel: 438  THE FLAME CATCHES HIM ACROSS THE FACE.
    settled: thin at 3.7, 3.7
    case: closed


### The dial

The Difficulty setting is the old build's dial (`difficulty.hpp`), asked over the bridge
(`dial_scale`), and it never decides whether a blow lands -- same roll, same whiff, same crown,
only what came up is worth more or less. At Brutal (+100) what lands on you is doubled and what
you land is three quarters; at Gentle (-100) yours is halved and his gets half again. A blow your
guard caught walks to the hard guard's smaller end on the hard side (1.25x at the top), so the
guard still buys something on Hard. A tavern fighter's wind-up and the Outfall's tell stretch on
the gentle side and shorten on the hard one, and the Outfall keeps its own floor on Hard so a
real hand can still read it. Fair is the game as tuned, to the bit. It turns mid-fight from the
pause page. `--dial=50` sets it for a drive and the page leaves it alone.

`tools/dial_check.gd` stands a dockhand in front of you and checks both ways at each end:

    godot --headless --path godot --script res://tools/dial_check.gd

### Creeping

Ctrl puts you down on your haunches and Ctrl again stands you up. Crouched you go at half the
walk, there's no sprint, your feet are near enough silent, and the eye drops.

Under the ward a crouched step isn't heard at all. A knife with his back to you still turns
round if you walk up on him; creep and he only wakes when he sees you.

Up top it's the sim's one rule for whether somebody made you out (stealth.hpp's `noticeOf`):
how near they are, whether you're in front of them, the light on you, the noise you're making,
crouched or not, your Skyrunning, and whether looking's their job -- the Watch's is. The light on
you is the sky at this hour (a quarter of it under a roof) and every lamp whose reach you're in,
falling off the sim's way. No walls in the light: the sim's own doesn't cast shadows either.

Who can see you at all is the sim's too, not a ray through the cell's collision. Every look (four
a second) the street hands the sim everybody's square on the map the cell bakes (`game/sim_map.gd`,
the same one people are routed on) and which way they're facing, and yours, and the sim says who
has a line to you, how many squares off they are and whether you're in their front half
(`sim/sight.hpp`). The Watch's eight tiles are eight squares, straight across. The line goes eye
to eye over the map's squares: a square with ground under it, a few levels down at most, is open,
and a square nobody can stand in is in the way. So a barrel, a cart, a counter or a low fence
blocks sight all the way up -- the map has no height for them -- and so does open water, and a
line down off a high walk goes over a house as if it had no upper floors. A knife under the ward
waking up asks the sim for the same line. What it doesn't do: where everybody's stood still comes
off where the cell has drawn them, snapped onto the map's squares (the sim doesn't walk the street's
people yet, it only routes them), and the lamps in the light are the cell's own.

What it decides is a wire in somebody else's lock and a hand in somebody's coat. Everybody who
can see you gets asked, and only the ones who'd make you out count as having seen it. Nobody did
and Skyrunning goes up a use -- you get better at not being seen by not being seen.

    godot --headless --path godot --script res://tools/stealth_check.gd

### Lifting

Crouched, with somebody's coat in reach (two tiles, the room's kReachQ8), E says Lift instead of
their name. Not a foe, and not with somebody up and after you.

It's the Gull's own lift (`Tavern::liftFrom`), across the bridge as `lift()`: your Cracksmanship
against their Streetwise, and how well they had you (the notice rule above, for them alone) moves
that by up to twelve either way. At arm's length anybody reads you some, so with no craft and no
sneak you get caught every time -- Hesk starts with neither. Caught, they turn round on you, say
so, and it goes down against whoever you look like. Not caught, you come away with a quarter of
the purse and a bit, and the first small thing in there (two drams or less: their purse, a letter,
picks), marked stolen for the fence. Skyrunning goes up a use for getting there, Cracksmanship for
the hand. Anybody else who made you out says so, and that's heat too; nobody did and a few
seconds later the mark finds out on their own.

What's in a coat is `items/pockets.json`: Venn, Maell, Finch, Cull and Wake by name with the
roster's own numbers, everybody else by their job, the pockets out of `carried` in
`items/items.json`. A coat's kept with the bodies and stashes (`game/search.gd`), through doors
and in a save, so it stays emptied. The lines are the tavern's ("LIFTED 4C AND PURSE OFF BRAM.",
"MASTER VENN WAS WATCHING YOUR HANDS.", "BRAM HAS NOTHING ON THEM."), and what people say about
it is `barks/lift_barks.json`.

    godot --headless --path godot --script res://tools/lift_check.gd

## Craftings

C opens the crafting you've got to hand. X turns to the next one you know. You step ashore
knowing one, Knit the Skin, the mend the old build gave you on a new game (R0): in hand, on the
2, with the cudgel on the 1. Father Maell in the Mission teaches the rest -- "Learn a crafting"
on his list -- one a go, in the order the sim's priest hands them over, cheapest link first. What
he says is the `teaching.*` rows in `barks/flame_barks.json`, and when he's out of things you can
carry it's the `teaching.beyond` ones. A person teaches if the cell says `teaches=True`.

It is NOT the Flame. Maell says so himself: the Flame's an office and a vigil, and a crafting is
"a link, an arm, and a little heat moved from where it is to where it is wanted". Small stuff.
You've got no Flame of your own. The one time it's in your hand is Gabri's ember, and that's the
Parlour's (see Steel).

Same deal as the fight: none of the numbers are Godot's. The shelf is `spells/spells.json` and
`spells_core.json` read by the sim's own Spellbook, and the odds a link opens on and what it costs
are the sim's (spellforge.hpp, the link meter), over the bridge. `game/craft.gd` has what you
know, what's to hand, the meter and what's still running off the last one. `game/steel.gd` does
the cast.

Nothing cools (F8). A crafting comes off the link meter, and that's the only thing between one
cast and the next. Open them back to back till it's dry. The meter isn't a bar: the HUD's two bars,
blood and wind, and that's the lot. The crafting in hand is named under them and goes dim when
you haven't the link for it, and the grimoire's top line has the number (LINK 80 OF 80). So:

- the meter's top is 2 x WIT + 2 x LINKCRAFT points. 80 at the chargen base
- a crafting costs its difficulty, 4 at least. A sting's 5, so sixteen of them off a full meter
- slip and it's paid all the same, the way a fizzle always was
- it fills WIT/2 points a minute while you're up and about, and a wait or a sleep fills it by the
  hour. Four minutes from dry to full at the base
- the wind isn't touched. Your wind's your legs and your arm, the meter's the link
- LINKCRAFT rises on links that open, never on a slip, and the meter's top goes up with it
- not enough on it: it says so and what it wants, and you've spent nothing

What this build carries, of the fifteen:

    knit the skin     you start with it. A point back every ten seconds for as long as it runs.
                      Cast it again and it starts over, it doesn't stack
    steady the hand   +1 agility for 15 minutes. All agility's wired to so far is the wind pool
                      (one more point), so right now it's the weakest
    sting             1 off whoever's in front of you, never his last 1 -- a dose can't kill.
                      Only lands on somebody who's already in the fight
    lantern wisp      a light at your shoulder for 10 minutes. It goes through doors with you

The rest get refused with the sim's reason (nothing reads a body's heat, a bolt needs a bridge,
and so on), and Maell won't teach what you can't open, or anybody who isn't a Disciple (see
Standing). Under the bars it names what's to hand, dimmed when the meter can't pay for it.

`tools/link_check.gd` knows the mend without a lesson, opens it back to back off a full meter
till it's short, watches the doses come in and the meter fill a second at a time and over a wait,
and takes it through a save.

    godot --headless --path godot --script res://tools/link_check.gd

No-hands: `lesson` is a topic you can put on a `--talk` leg (after `guild.join`, the oath), `cast[:id]` is a leg of its own
(presses C; with an id it turns to that one first), and `fight:cast` opens what's to hand on the
first man in reach before it swings. The `cast:` line prints what it said and what's left on the
meter.

    --scene=res://licensed/scenes/mission.json --fight-log "--talk=cast;maell:guild.join,lesson,lesson,lesson;cast:lantern_wisp;cast:sting"

## The priest's bench

Past what Maell teaches, you make your own. The bench is the Mission's long table: E at it with
a priest who teaches in the room, or "Compose a crafting" on his list. It opens on the Temple's
Acolyte rung (the `forge` unlock in `factions/ranks.json`); short of that he turns you away in
the Temple's own `blocked` line.

Five questions, the old build's: what's moved (heat, a wound, tuning, light, temper), how (at
once, a trickle, a hold), how much, how long, and across what (yourself, a touch, open air, a
bolt). W S walk them, A D change the answer, Enter strikes it, Esc puts the tools down. Under
them it says what it'd cost against the most your hands hold tonight, which goes by LINKCRAFT.
The sums and the refusals are all the sim's (`sim/spellforge`, over `native/godot/gdext_forge.cpp`),
and a refusal is by name with the bench left up, so you fix the one thing and strike again.

Struck, it's yours: named for what it does ("Mend 1, touch"), on the shelf, on the first free
slot, in hand if nothing was, and LINKCRAFT learns from it. The same composition twice is the
same crafting. The Disciple's Oath wants one for its last stage, and if that's the stage you're
on it's put to the priest there and then. What you made is kept on the shelf (`game/craft.gd`'s
`forged`), so it's in the save and it goes back on every cell's sim as the cell's bound.

G is the grimoire: everything you know, what opening it costs, the slot it's on, IN HAND on the
one C opens, YOURS on one you composed, and the one under the cursor spelled out in the bench's
words. Enter takes it in hand, a number puts it on that slot, the same number again takes it off.

Not here yet: the bench is the Mission's only (`Forge.BENCH`), and a crafting you composed that
this build has no body for (a bolt, a temper, a trickle on somebody else) is struck and shelved
but says so when you go to open it, same as a taught one would.

`tools/forge_check.gd` runs it: the stranger turned away, the rung, E at the table, a refusal, a
strike, the same one twice, through a door onto another sim, the grimoire and the key.

    godot --headless --path godot --script res://tools/forge_check.gd

## Trade

Seven counters come out of the shop raws: Brann's, the Slop-Chest, Fenner's Pawn, the Ropewalk,
the Hardtack Oven, Squall's Apothecary and Harl's Yard. Talk to whoever keeps one and Trade goes
at the top of what you can say. Pick it and the talk steps aside for the counter. Esc steps back into the
talk right where you left it.

None of the numbers are Godot's either. The shelves are `shops/shops.json` and `shops_extra.json`,
the goods are `items/*.json`, and the asking price, the least he'll take, what he'll give you for
a thing and whether he'll touch it at all are the tavern's own counter, over the bridge.
`game/trade.gd` has your purse and your pack and carries them through doors and into a save.
`game/trade_panel.gd` is the counter.

    W / S         pick a row
    A / D         haggle: push the slider down a notch or back. The line under the list says
                  what that comes to, or "Not that far." when he won't go there
    E             strike it. Nothing moves on a deal he won't take
    Tab           what he sells, or what you've got that he'd buy (only where he buys)
    Esc           back to the talk

You come ashore with 40. You're a stranger to everybody and your haggle's 0 till there's a skill
sheet, so a keeper with any streetwise doesn't let you push far. Brann's 25 holds you to about 40
on the slider. Brann and Neddry don't buy. The rest do, and Fenner's the only one who'll take stolen.
Shelves fill back up every morning off the tavern's own restock, and what you buy goes in the
pack, not your hand. Wearing it is the pack's job (below).

`tools/trade_check.gd` drives the counter with real key presses, no cell and no art:

    godot --headless --path godot --script res://tools/trade_check.gd

## The street's purses

Everybody a cell puts up has a coat with coin in it, a belly, a thirst and a day to get through.
That's `native/src/sim/street_economy.cpp` with `content/raws/economy/street_economy.json`, across
the bridge as `street_*` (abi 17), and `game/ward.gd` keeps it going in Godot.

How it goes round, an hour at a time off the clock:

- Work pays by the hour, by the trade (the raws' `jobs`). A starving body doesn't work. A dead
  tired one does half.
- A hungry body buys the cheapest meal it can pay for -- the Hardtack Oven, the Gull's kitchen --
  or takes a bowl at the Mission, or goes hungry. Meal times are seven, noon and seven.
- The quay drinks after five, at whichever tap it can pay.
- At ten everybody beds down. Sailors pay for the Gull's guest floor, then take a Mission cot,
  then the quay. The wastrels go straight for the cots.
- Wastrels beg off whoever's got the most on them that isn't behind a counter.
- At dawn the keepers sweep their tills and buy in what sold. A keeper nobody's met yet just
  fills up and pays what the till runs to.

You're in it too. What you pay across a counter goes in the keeper's coat (and what you sell
comes out of it). What you lift comes out of the mark's coat, and a coat only holds what the
street says it does -- a sailor who drank his wages has nothing left to lift.

The map shows it: hover somebody and it says what they're at ("Drinking, at the Gilded Gull.",
"Sleeping rough on the quay.") and what's on them. Hover nothing and it's the street's houses,
how much is left in each, and how many are out on the quay tonight. A wait, a sleep, a passage
and the week after a death all run the street on with the clock, so you can come back to it.

It's not in the world hash, so the twins don't move. Nobody walks between cells on it yet: a cell
still puts up its own people where they were authored, and the street says what they'd be at.

`tools/street_check.gd` runs a sailor's day, five wastrels after four cots, a counter paying
Crumb and a save round trip, no cell and no art:

    godot --headless --path godot --script res://tools/street_check.gd

## The Gull's guest floor

Up the stair in the Gilded Gull's east wall (`cells/gull_rooms.py`): a passage, and two rooms
either side of it, each with a bed and a strongbox at its foot. The old build's four
(Tavern::rentRoom, crackStrongbox).

- Ask Venn for "A room for the night" and it's 12c (the old kRoomPrice) for the north-west room
  till noon after. Ask in the morning and it runs out at noon that same day. The 12 goes in his
  coat. That's `game/lodging.gd`, off `rent` in `content/raws/rest/beds.json`.
- Your room's bed sleeps you like any bed of yours. The other three are the masters' and it's
  NO BED HERE IS YOURS.
- Your room's box opens without the wire and keeps whatever you put in it, through doors and saves.
  The masters' boxes are locked -- the north ones warded, the south plain -- with 14c and a piece
  in each. Pick one and it's a wire in a lock like anywhere else.
- The chambermaid's about from seven till nine at night, going round the rooms. At nine she's gone
  to bed and Captain Wake of the Kestrel is up in the south-east room till seven -- ask him about
  the dockhands' roll then. Somebody with `hours` on them
  in a cell (cellkit's `person(hours=(from, to))`) is only drawn, solid and watching between
  those hours, so whoever's about is who sees you at a box.

`tools/lodging_check.gd` rents it short and paid, at night and in the morning, and checks the
beds, the boxes, Venn's list, the noon it runs out and the hours:

    godot --headless --path godot --script res://tools/lodging_check.gd

Rerun `cells/gilded_gull.py` (the door's on the east wall now) and `cells/gull_rooms.py` -- both
went in without me seeing them built, so look at the stair door and the room sizes.

## The pack

I anywhere you're on your feet and nobody's up and after you. The world stops under it like the
pause page. Seven worn rows at the top (hand, off hand, head, body, hands, feet, trinket), then
what you're carrying grouped the tavern's way, then your purse, your load and your blood.

    W / S         pick a row
    E             do the row's thing: eat it, drink it, put it on, take it off
    1 - 0         put the row's thing on that number of the quick bar, or take it off
    X             put one down at your feet
    I / Esc       shut it

Every line's the tavern's: "ATE - BREAD. MENDS 12.", "YOU ARE WELL ALREADY.", "COAT - ON.",
"DROPPED - CUDGEL.", "THAT STAYS ON YOU." for the contraband in the sack. What a thing does when
you use it is the sim's too (`pack_use` over the bridge, the same Kit::useItem the tavern runs).
Blood comes back off it, and anything it holds up (the ale's might) goes on the craft's running
list like a casting would, so it shows under the bars and runs out the same way.

The pack's hand is the fight's hand. Put the knife on and it's in view, take it off and it's fists.
E on something lying on the floor puts it in the pack. A thing to hold goes straight in your hand
and what you had goes in the pack, not on the floor. Too much on you and it stays where it is.
X puts it down where you can pick it back up, and it's still there through a door and in a save.
What's held looks like the kit piece the cells already use for it (knife, dagger, sleeve knife,
the cudgel). Anything the kit's not got a piece picked for yet is a plain stick with an iron band,
and anything put down that isn't held is a tied bundle of sacking. Picking pieces for the rest
is art work, not code: it's the `LOOKS` table in `scenes/synty_scene.gd`.

`tools/pack_check.gd` drives it with real key presses, no cell and no art: bread at half blood,
an ale, the coat on, the knife then the cudgel over it, the cudgel down and back up.

    godot --headless --path godot --script res://tools/pack_check.gd

## Searching

Stood over somebody you've put down, E says Search. A stash says what it is, the way a thing
you read does. Either one opens a page split down the middle: what's on him or in it on the
left, your pack on the right. The world stops under it, and it won't open with anybody up and
after you.

    W / S         pick a row
    A / D, Tab    the other side
    E             take one, or put one in
    R             take all of it
    Esc           done

What a body carries is the tavern's corpse kit first (`carried` in `items/items.json`, by his name,
then his job). Failing that, it's `kinds` in `items/searches.json`, by the kind of foe he is.
What was in his hand isn't listed again: it's on the floor by him already. Rats aren't searched.
The lines are the tavern's: "TAKEN - BANDAGE. 4 DRAMS. 22/240.", "TOO MUCH ON YOU ALREADY.",
"PUT BACK - X.", "TAKEN - ALL OF IT. 3 THINGS.". What you take or put back stays that way through
doors and in a save (`game/search.gd`).

The stashes are in `items/searches.json` too, a look-box each over a prop the cell already has:
the stacked sacks by the Cut's door and the tied bedroll at the end of the Holdout's beds in the
Outfall, the pair's crate in the Old Stone, a crate in the Drowned Hold and another along the
Tide-Run, and the camp chest in the Parlour. The Hold's crate and the Parlour's chest are locked (see Locks).

`tools/search_check.gd` drives it with real key presses, no cell and no art:

    godot --headless --path godot --script res://tools/search_check.gd

## Locks

A stash with `lock` on it in `items/searches.json` says so on the prompt -- "A camp chest -- STOUT
LOCK" -- and E puts the wire in before anything else. It's the old build's lock on the sim's own
`Lockpicking` (`lockpick.hpp`, through the bridge's `lock_*` calls), so the pins are the same pins:
a pure hash of the box and a fixed seed, the same lock every run.

    W / S         hold the pick higher or lower
    E, Space      probe where it's held
    F             the boot: open, loud, and half of what's in it bent past use
    Esc           leave it. A lock let go of relocks itself.

Three pins, nine depths. A pin drops when you're at its depth. Wrong, the wire takes strain, and at
the limit the pick snaps, one comes out of your pack and every pin you'd set drops back. The last
pick snapping jams it: the wards are ruined and it's the boot or nothing. The tiers are the old
names, PLAIN / WARDED / STOUT / MASTER'S LOCK for 0 to 3 wards, and more wards is a wider spread
and more strain a probe. The lines are the tavern's: "WIRE IN. 3 PINS, 5 PICKS.", "A PIN DROPS.
1/3.", "THE PICK SNAPS. 4 LEFT.", "IT GIVES. THE BOX IS OPEN.", "THE LID GOES. LOUDLY.".

A fresh body starts with five picks (`kStartingPicks`), and they're in the pack like anything
else: bought, carried, counted, and they don't drop with X. The craft is your CRACKSMANSHIP off the sheet: low,
there's no feel -- a wrong probe says "NOTHING. YOU CANNOT TELL WHERE." and not which way. That's
the apprentice's lock and it's meant to be. Every probe works the skill. Picked, jammed and forced all stay that way through
doors and in a save.

The Hold's crate is a plain lock and the Parlour's chest a stout one, my calls. The lodgers'
strongboxes are on the Gull's guest floor (see The Gull's guest floor).

`tools/lock_check.gd` drives it with real key presses, no cell and no art: picks the chest blind,
boots the crate, jams a master's lock on one pick:

    godot --headless --path godot --script res://tools/lock_check.gd

## The ring

Off Merle's hand and on yours, R turns the Ring of Illusion: a page of faces, your own at the top,
and under each one what the Watch has heard of that name. Who a seen act goes down under, and
what knocks a face off you, is the sim's one rule (`persona.hpp`, `judgeAct`) asked across the
bridge, so it's the old build's ring. The faces are `persona/guises.json`, plus
`persona/guises_extra.json` for the ones added since.

The skyrunner's the new one: soot on the knees, soft boots, a wire in the cuff. It's the one face a
pick fits, and a roof run. Put the wire in a lock with somebody watching and every other face
comes off you on the spot; under the skyrunner's it goes down to the skyrunner and you keep it.
A lock you're seen at counts the same as the Watch's steel for the eclipse's gift. The persona
save is on its second version for the sixth face, and an old save still loads with the
skyrunner's clean.

`tools/sim_check.gd` checks it with the rest of the bridge: the faces load, a skyrunner's seen pick
goes down to the skyrunner, a dockhand's breaks the face, and the save goes round.

## The sheet

K. Who you are on paper, the old build's sheet in three columns: the body (the four numbers you
stepped ashore with, your health and your wind), the skills, and where you stand. K or Esc shuts
it, and the world's stopped while it's up.

The skills are the sim's own `SkillTrack` (`social.hpp`, through the bridge's `skills_*`, `skill`
and `skill_use`), the same one the tavern levels, so they come up the way the old build's did:
Hesk gets `hesk.json`'s sheet whole, and somebody of your own gets their trade's Primary at 30,
Major at 15 and Minor at 5, with the homeland's leanings on top (`character_build.cpp`'s calls).
The sheet lists the six you're best at as major skills, the next six as minor, and the rest under
other skills, each with how far it is to the next level and what governs it. They go through
doors and into saves as the sim's own bytes (`game/sheet.gd`).

You get better at a thing by doing it, and it says so: "CRACKSMANSHIP RISES TO 1.". What reads the
sheet so far:

- the lock: CRACKSMANSHIP is the craft that buys the feel and the slack, every probe works it, and
  a lock that comes open works it three times over (`Tavern::probeLock`'s rule)
- the haggle: STREETWISE
- the priest's shelf: LINKCRAFT

Standing is the five guilds (see Standing), each with what they think of you, your rung or
OUTSIDE, and where the next rung is. Still to come is the rest of the skills getting worked by the
things that work them.

`tools/sheet_check.gd` starts Hesk and a Trojian dockhand off the raws, works a skill till it
rises, takes it through a door, and reads the page:

    godot --headless --path godot --script res://tools/sheet_check.gd

## Standing

The ward's five guilds -- the Watch, the Skyrunners, the Temple of the Flame, the Merchant Row and
the dockhands -- and where you stand with each, on the sim's own `FactionLedger` (`faction.hpp`,
through the bridge's `standings_*`, `standing*` and `faction_for_job`). Same rules as the old
build:

- what they think of you runs -100 to 100. Anything you do to one of theirs they hear about
  secondhand: a deal at their price warms the guild 2, a fair haggle 1, a hard one cools it 1. The
  Watch and the Skyrunners are each other's mirror, so whatever one gains the other loses half of
- every rung is earned, the first one included: so much standing with them and a level in the
  ladder's own skill off the sheet (`ranks.json`). You ask the guild's recruiter to sign on, and
  the same person to be made the next rung up. Short, they tell you what's short, in numbers
- a guild with a written line swears you in with the line's first stage instead (`quests/`): Father
  Maell's is the Disciple's Oath, Finch's is Stop Being a Stranger. The stage's standing goes on,
  then the rung. The rest of those lines aren't over yet
- what a rung opens is by name. The Temple's Disciple opens `teaching`, so Father Maell teaches a
  Disciple and nobody else. Take the oath first
- a counter's prices move by where you stand with its keeper's guild (`guildPricePercent`), and the
  keeper's guild comes out of the owner's `factions.json` by their trade
- a Trojian starts five warmer with the Watch (the homeland's trait), seeded straight on

Who signs you on is a table in `game/standing.gd`, the same as the old tavern's roster: Venn for
the Row, Maell for the Temple, Finch for the Skyrunners, Cull and Sergeant Vess for the Watch,
Captain Wake for the dockhands. Vess is my call -- Cull isn't standing anywhere in the ward yet and
Vess is the Watch you can walk up to. Finch is at the top of the Gullet and Wake's on the Gull's
guest floor of a night, so the Skyrunners and the dockhands can both be joined. Cull still isn't
anywhere: the Impound Yard isn't a cell.

It goes through doors and into saves as the sim's own bytes, and the sheet lists all five.

`tools/standing_check.gd` signs onto the Row and takes the oath, works the deals and the mirror,
takes it through a door and reads the sheet:

    godot --headless --path godot --script res://tools/standing_check.gd

## Rest

Waiting, sleeping and lying up, the old build's (`session_menus.cpp`, `session_combat.cpp`), all
of it in `game/rest.gd`. Where you can lie down is `content/raws/rest/beds.json`.

- T, or Wait off the pause page, brings up the wait page: every hour round the clock, twelve to a
  side, the hour you'd get up at and how far off it is. A pick puts the clock on the top of that
  hour. Waiting mends nothing. It lets the ward forget: the Watch cools a point every five minutes
  of it, the sim's own rate, so you can wait out a warrant the way you always could
- not from the floor, not with your fists or your guard up, not with somebody awake within six
  tiles, five and a half metres (a knife, under the ward), not in mid-air. The page still comes up and says which, and
  it's asked again on the pick, since somebody can come at you while the list is up
- a bed that's yours is the same page as SLEEP. It mends you whole and the game keeps its save.
  The Mission's end bunk is a Disciple's, the `bunk` unlock on the Temple's first rung that the
  old build had on the ladder and never used. Anybody else gets NO BED HERE IS YOURS. The Gull's
  rooms come with its guest floor
- a bedroll is an hour and a basin twenty minutes, no page, you get up whole: the bedroll behind
  the Holdout's barricade, the kept bed in the Drowned Hold's dry corner, and the Thin Fellow's
  basin in the Parlour, not with him up. Nobody awake within eight tiles, and not if you're whole
  already

The Mission's end bunk and the kept bed in the Hold are my picks. The old build lay you up on the
Grate Arm's sacking, and there's no Grate Arm on this ground.

`tools/rest_check.gd` reads the rows and the sums, the refusals, a bedroll and the basin, the end
bunk before and after Maell's oath, and the page off T and off the pause page:

    godot --headless --path godot --script res://tools/rest_check.gd

## Boats and carts

Paid passage, the old build's one fast travel: a waterman rows you stair to stair, a carter lets you
ride the back of his dray. Stand near a stand and the use key says `E    Hire a waterman` or
`E    Ride the carter's dray`. His page has every stage his boat or his dray goes to, the fare and
the hours beside each, and why not where he won't. Pick one, the coin comes out of the purse, the
hours go by, and you're set down at the far stand with where and when said under the cell's name.

The fares, the hours and the refusals are the old build's (sim/passage.hpp), off
`content/raws/passage/stages.json`: fare is the base plus a coin every 40 tiles, hours the base plus
one every 90 (boats) or 60 (carts), the tiles being the Chebyshev ones between the stands on the ward
map. He won't take you under the ward, with a fight on, in the Watch's face (no waterman rows the
Watch, no carter hauls it), somewhere you've never stood in the cell of, or for coin you haven't got.

Where a stage stands in Godot is `Passage.STANDS` in `game/passage.gd`, a place out of its cell:

- **Boats:** the Long Quay's stair at the west pier's head (you come ashore where a new game does),
  Merle's on the quay outside his door, the Beaching Strand mid-shingle.
- **Carts:** the King's Bond at its gate, and the Weighhouse. Only the Bond of the raws' four
  carters' stops is in a cell yet, so the Weighhouse is mine: the rounds load at the docks and the
  Long Quay's crane stands by it. The Long Store, Dawnstalls and the Ropewalk light up once they've
  got cells and a line in STANDS.

A waterman stands outside Merle's and Carter Weyland at the Weighhouse, nobody at the rest yet, but
it's the place that's hired from either way. `tools/passage_check.gd` checks the
fares, the order, the lines and that every stand's on a place its cell has:

    godot --headless --path godot --script res://tools/passage_check.gd

## The HUD

What's on the glass while you walk, `game/hud.gd`, after the old build's street HUD
(`native/src/render/hud.cpp`) and its rule: text prints when it changes, when it's aimed at, or when
you're stood waiting on it, never just because it's true.

- the compass along the top: half the circle at a time under a fixed notch, the eight points, and
  an amber tick over everything the casebook wants you at -- the same people, doors and things
  that carry a lozenge in the world. 0 looks north, the same as the player and the cells
- the clock under it, for a couple of seconds when the hour turns, after a wait or a sleep, and for
  as long as the pause page is up
- the purse under that, for a couple of seconds when coin goes in or out, with how much
- the dot in the middle. It goes amber when there's something on it E would act on

E acts on what's on the dot and nothing else (G7). People, doors, things you read, stashes and beds
always went by what the eye's looking at; something lying on the floor to pick up and a body to
search went by what was near you and roughly in front. Now they're on the dot too, so nothing
beside you gets picked up by mistake. The no-hands drive aims at what it takes, so it still does.

It all goes while a page is up, and it's never in a set of `--shots`.

`tools/hud_check.gd` checks the compass's sums, the clock and the purse coming and going, and the
dot:

    godot --headless --path godot --script res://tools/hud_check.gd

## The quick bar

Ten slots off the number row, 1 through 0, and the mouse wheel steps along them. The old build's
bar (`selectQuickSlot` and `cycleQuick` in `native/src/render/session_menus.cpp`), in
`game/quick.gd`.

- a crafting goes on the first free number the moment the priest hands it over. Press its number
  and it's the one in hand, the same as X turning to it
- a thing for the hand or a thing you eat or drink goes on from the pack (I): pick the row, press
  the number. The same number on the same row takes it off, and the row shows which number it's on
- pressing a thing's number does what E on its row does: the cudgel to hand, the bread eaten
- an empty slot says "SLOT 8 - EMPTY. THE PACK BINDS." and a thing you've put down or eaten the
  last of says "SLOT 5 - BREAD. NOT ON YOU.", because a key that does nothing reads as broken

The strip comes up along the bottom for a couple of seconds every time a slot's picked, the picked
one in amber, and goes again. The first two times it comes up it says WHEEL - STEP under it, which
was the old build's tutor line once the hold-for-a-wheel went. The bar rides on the shelf, so it
goes through doors and into saves with it, and a save from before the bar puts what you know on it
in the order you learned it.

Moving a crafting to another number is the grimoire's job (G, under "The priest's bench").

`tools/quick_check.gd` checks the bar's sums, a crafting going on when it's taught, the pack's
number keys, what each pick does, a save and an old save, and the strip:

    godot --headless --path godot --script res://tools/quick_check.gd

## The map

M, anywhere you're on your feet and nobody's up and after you. `game/map_page.gd`.

The cell you're in from straight above, drawn off the same squares the sim walks people on (the
cell's kept `.simmap`, baked the first time if it isn't there yet), lighter the higher the ground so
the tiers read. Over it:

- the parts of the cell by name: a dungeon's rooms, and on a street the parts a cell names with
  `c.area(name, x0, z0, x1, z1)` (the Tarwalk, the Gull's plaza, Saltgate Rise, Ropewynd and the gate
  court; on the Strand the Tarwalk, Kennel Row, the Beaching Strand and the Gullet). An area is only
  for the map: walking into one says nothing, the way walking into a room does
- every door by what's behind it: the buildings by name, the gates by where they go, a door that
  isn't built yet by its `shut` name, dimmed. A way nobody's found yet (`after`) isn't on it
- everybody in the cell, where they are. Amber is somebody the casebook wants a word with, red is
  somebody up and after you. Somebody lying in wait isn't marked till they're up
- you, as an amber arrow the way you're facing

The world stops under it like the pack, so it's the street as it stood the moment you opened it.
Space lets the street run on under the page, and you watch it from above: people walk their
beats, sit, stand about; the clock in the side runs. Space again stops it. You don't move while
it's up either way.

Put the pointer on somebody and the side says who (a name once you know it, what they look like
till then), what they do and what they're at. On a door it says what's behind it and whether the
casebook wants you in there; on a part of the street, its name. The wheel goes in and out round
the pointer, a drag moves it, M or Esc shuts it.

The street cells' areas are in `cells/tarwalk_gull.py` and `cells/east_end.py`: run those two
again to get the names on the map.

`tools/map_check.gd` checks the page on a made-up street: what it covers, the plan off the floors,
the sums from the world to the sheet and back, what's under the pointer, what the side says, the
wheel, and Space and M:

    godot --headless --path godot --script res://tools/map_check.gd

## The ending

The way out of the Outfall is a door with `ends=True` (the Tide-Run's lift). Go through it and
you get a breath stood on the far side -- four and a half seconds, with the place to look at --
then the light goes and `game/ending.gd` has the glass: the cards, the credits, and what next.

The cards are seven lines on what came of it. Three of them change with the casebook. A lead
you ran down (cold or followed) gets the line that knows more:

    tarry-jek             Tarry Jek sleeps under a roof again ...     or  The Gullet says a thin fellow ...
    weighhouse-ledger     ... the clerk who stopped coming to work    or  ... a counting-house clerk
    mission-flagstones    Father Maell writes a fourth letter ...     or  Father Maell writes to the monastery ...

Then six pages of credits, then the choice. E (or space, or a click) goes on. W and S move at
the choice.

CONTINUE IN THE DISTRICT loads the same cell again with `ended` set on the run. NEW GAME drops
everything and goes to the title, turned to who steps ashore (see The front pages).

The run remembers what's happened in it (only `ended`, so far) and that goes through every door
with you. A cell can be two places on it:

    with c.only("!ended"):      # the evening you come up
        c.lamp(...)
    with c.only("ended"):       # after
        c.box(...)
        c.clue("lift", ..., see="Nailed down. ...")

Anything put, boxed, lit or made readable inside the `with` is only there when that holds. A
door takes `when="ended"` instead. The door's always there, and till it holds, the prompt
says its `shut` line (Merle's street door on the Tarwalk).

    godot --path godot -- --scene=res://licensed/scenes/boathouse.json --run=ended

`--run=` starts you with it already happened, for a look at the after. The drive's leg is
`ending` (or `ending:new`). It waits for the first card, prints each card and page and saves
it as `ending-NN`, and picks. The whole way out, no hands:

    --scene=res://licensed/scenes/tide_run.json --spawn=door --snap=C:/abs/dir
    "--talk=fight:guard;take;take;door:lift;see:up;ending:continue;read:lift;door:street;stand:merles.door,0,4;door:merles;see:inside"

## The front pages

`game/front.gd` is the title, who steps ashore, the pause page, settings, keys, and the save
and load lists. They're one page with several faces: a column down the left, the world left
showing past it. The title sits over the quay you're about to land on (the Tarwalk's `title`
camera, people walking about behind it). The pause page sits over wherever you're stood, and
the world stops while it's up.

Run with nothing asked for and you get the title. `--scene=` skips it and puts you in that
cell as nobody in particular (every number 40), which is what every drive before this did and
still does.

Who steps ashore is Hesk, the quick start, or somebody of your own (`game/making.gd` does the
sums, `front.gd` the pages):

- **Name**, typed.
- **A man or a woman.** The sheet keeps `sex`, and `Making.he/him/his` is how anything that
  talks about you says it.
- **Homeland**, one of the four. Its leanings (two numbers, two skills), its trait as the old
  build had it (the Empire's Own +5 with the Watch, the Mercian draw, the Reman locks, the
  Frandian hide), and now a thing it does once a day as well, like an omen: SHIELD DRILL,
  A STEADY DRAW, A SMALL MACHINE, BLOOD UP (`Making.VERBS`). The page shows all three lines.
- **Born under**, one of the three omens (`chargen/omens.json`), with its gift said under it.
- **Trade**, one of the nine, or **one of your own**: E on it opens the setup. What you lean to
  (the Hand, the Mudlark, the Disciple), two of the four you're strong in (+12 each), and seven
  skills you were taught, three short pages of them, one per leaning. Taught ones start at 20,
  25 inside what you lean to. Those are chargen_origin.hpp's numbers, blessed (C5). It won't
  step ashore till it's whole and says what's still wanting.
- **Your past**, optional. The twelve questions out of `chargen/biography.json`, answer any of
  them or none. Each answer says under it what it does (skills, coin, the guilds, who remembers
  you). "Leave it unsaid" takes one back.

What it comes to when you're ashore: the four numbers as before (the sim gets might, agility
and vigor for your wind), your skills off the trade or your own calling with the homeland's
leanings and the past on top (`skills_add`, abi 12), the guilds seeded once with the trait and
the past summed (`standing_seed`), the past's coin in your purse and its heat on your own name,
and the homeland's and past's health on your most. What the past says somebody thinks of you
is kept on the sheet but nothing reads it yet -- that waits on the living ward.

The gifts go off in play, once a day each (`game/gifts.gd`). Once a day means by the calendar:
the day turns when the hour goes round past midnight, or when a wait or a sleep carries you over
it, and the run keeps which went on which day, so a save does too.

- NOBODY TELLS (the eclipse): the first time the Watch sees you do something they'd stop you
  for, they saw and won't say. That's the Watch's steel and a wire in a lock in front of
  somebody for now, the two crimes the street calls out yet.
- SPARED (the offering night): the blow that'd put you down leaves you on your last breath.
- SECOND WIND (the almighty): the first time you're winded, the wind comes back whole.
- SHIELD DRILL (Trojian): the first blow that'd land on you, you take on your guard.
- A STEADY DRAW (Mercian): your first blow on somebody who hasn't marked you lands twice.
- A SMALL MACHINE (Reman): the pick that'd snap in a lock holds.
- BLOOD UP (Frandian): a blow takes you under half, the next one you land lands twice.

Each says its line on the glass when it goes. Hesk has none of them: they come with somebody
you made, whatever trade they took.

`tools/gifts_check.gd` checks the day, then stands a dockhand in front of you and takes the
blows: drilled, spared, the blood coming up, the wind coming back and the steady draw.

    godot --headless --path godot --script res://tools/gifts_check.gd

Esc pauses, when you're walking free. Not mid-word with somebody, not bent over a thing, not
with the book open. From there: Resume, Wait, Save, Load, Settings, Keys, Back to the title, Quit.
Anything that'd lose something asks twice.

Saves are `game/saves.gd`. Five slots that are yours and one the game keeps for you, written
a breath after you come through any door and when you first step ashore. A save is one text
file (`slot-1.json` .. `slot-5.json`, `slot-auto.json`) in `user://saves`, with a small jpg of
what was on the glass beside it. It holds where you're stood, who you are, what's happened,
what you've heard and who you've asked, the casebook, your health, what's in your hand and
how it's made, your craftings and what's on the link meter, and who's lying where
in every cell you've fought in. It's Godot's typed JSON, so nothing in a save file can make
an object when it's read. You can't save with somebody up and after you.

Loading builds the saved cell again and stands you where you stood. A thing in your hand is
made again from the kit pieces it was made of, so it comes back in a cell that never had one.

Settings are Volume, Effects and Music, 0 to 10, kept in `settings.json` beside the saves.
They set three audio buses (Master, Effects, Music) -- see Sound. Day length is the fourth
row: how long a whole day and night takes, by the clock on
your wall. 24 hours, 12, 6, 2, 1, or 30 minutes, same six the old build had, and 24 hours is
where it starts, same as the old build. See The hour. Difficulty is the fifth: the old build's
dial, -100 to +100 in tens, in the sim's own words for each stop (Gentle, Forgiving, Fair, Hard,
Brutal), Fair to start. See Steel.

Then the old build's VIDEO rows, after a gap, all in `settings.json` too:

- Window: windowed or full screen. F11 flips it anywhere and the row follows.
- Window size: As opened (leave it be), 1280 x 720, 1600 x 900, 1920 x 1080 or 2560 x 1440.
  Only does anything windowed. Picking one sizes and centres the window.
- Brightness: 0 to 10, 5 to start. It's the old build's curve, gamma 1 + 0.1 a step off 5, as a
  colour ramp on the world's Environment. 5 puts no ramp on at all, so the picture's what it was.
- View angle: the camera's FOV, 50 to 100 degrees in twos. 78 to start, which is what it always was.
- Text size: Normal or Large. Large is the window's `content_scale_factor` at 1.25, so every page,
  panel and the HUD come up a size. A page that still runs long goes tighter, then turns over
  (W S at the end of a page goes to the next).
- Subtitles: On or Off. Off hides what a body says over the street. The talk page still has it all.
- Subtitle size: Small or Large, the street's lines.

Every page is laid out on a 1920 x 1080 canvas and the window stretches it (`canvas_items`,
`expand`), so 720 is 1080 shrunk, not 1080's fonts on a smaller glass. That was why pages piled
up on each other at 720. `tools/layout_check.gd` builds every front page and every in-game panel
at 1280x720, 1600x900, 1920x1080 and 2560x1440, in both text sizes, and fails on any two bits of
writing on top of each other or anything off the glass:

    godot --headless --path godot --script res://tools/layout_check.gd

No-hands, `menu` is a `--talk` leg. Bare, it's Esc. With rows after it, it puts the cursor on
each by its id, saves a frame if `--snap` is on, and presses it. `id=value` sets a row that
holds a value. A row that asks twice wants naming twice.

    godot --path godot -- --title --saves=C:/some/folder --snap=C:/some/shots "--talk=menu:new,hesk;boatman:the-bloodletter;door:gull;menu:settings,music=0,back,save,slot-1,back,resume;door:street;menu:load,slot-1,slot-1;menu:title,title;menu:continue"
    godot --path godot -- --title --saves=C:/some/folder "--talk=menu:new,own,name=Ysolde,homeland=reman,calling=mudlark,begin"

The row ids: `continue new load settings keys credits quit` on the title, `hesk own` and
`name sex homeland omen calling past begin` making somebody (`sex=woman`, `omen=eclipse`,
`calling=own`; on your own calling's page `axis fav-AGI taught-A major-grit`, on the past's
`q-B1` then `a-0` or `unsay`), `resume save load settings keys title quit`
paused, `volume effects music day dial window window_size brightness view text subtitles
subtitle_size` in settings, `slot-1` .. `slot-5` and `slot-auto` in the lists,
`back` anywhere. Homelands and trades go by their ids in the raws. `day` in settings goes by
its minutes (`day=30`), `view` by its degrees (`view=90`).

ALWAYS give a drive `--saves=` somewhere of its own. That's where its saves and its settings
go, so it never writes over a real game. A drive without it doesn't autosave at all, but a
`menu:save` in one would still land in the real folder.

## The hour

A run has a clock. You step ashore a bit after six in the evening, which is the hour the quay
was lit for in the first place, so the first thing you see is the same light it's always had.
From there the clock runs, and how fast is the Day length setting. On real time you'll get
from that evening light into dusk over an hour's play. On 30 minutes you'll see the whole
thing go round.

Out on the street the hour shows. The sun comes up in the east at half five, goes over the
water at midday and down in the west at half seven. The sky, the haze, the colour of the
light and the chimney smoke all follow it. After dark there's a moon off over the water and
the lamps are what you see by. By day the lamps are turned most of the way down.

A cell says it's out under the sky with `"sky": "open"` in its defaults, next to the mood and
sun it was lit with. That mood and sun are the day at one hour of it, and everything else is
worked out from there (`_light` in the scene script, the palettes are `MOODS`). The Tarwalk
and the East End both say so. Rooms and the Outfall don't, so indoors is the same at any
hour -- the clock still runs while you're in there.

The hour goes through every door and into every save. CONTINUE after the ending puts the
clock at the morning after, so you walk out of the boathouse into morning light.

    godot --path godot -- --scene=res://licensed/scenes/tarwalk_gull.json --hour=6     dawn on the quay
    godot --path godot -- --shots=C:/some/dir --hour=23 --cams=title,plaza             two cameras, at night
    godot --path godot -- --day=2                                                      a whole day in two minutes, for looking at

`--mood=` or `--sun=` on the command line pins the light and the clock leaves it alone. A set
of `--shots` is all one hour. The clock doesn't move while they're taken.

It's only the light. Nobody on the quay keeps hours yet: the same people are stood in the
same places at three in the morning. That's the sim's clock and the sim's schedules, and
bringing those onto this ground moves baselines, so it's waiting on a yes.

Holding a day in two minutes with the sky changing every frame: 204 fps average, 151 at the
1% low, nothing under 60. On 30 minutes through sundown: 200 and 159.

## Sound

`game/sound.gd`. There's one of it for the whole run, hung off the root and not the cell, so a
door doesn't cut the music. Anything in the game that wants a noise says
`Sound.play("DoorOpen")` or `Sound.play_at("FootstepStone", where)` and that's the whole wiring.

What plays for what isn't in the script. It's the old build's map,
`content/raws/audio/sound_map.json`, read the way the old build read it: an event has tiers,
the first tier with a file on disk wins, and one of its files gets picked each time (never the
same one twice running) at the map's own gain and pitch. Change a sound in the map, not in the
script.

The map has three roots and only one of them is in the repo:

    lr       content/audio/little-robot      committed, CC-BY 3.0
    kenney   godot/licensed/audio/kenney     or content/art/kenney-all-in-1/Audio, where the old build kept it
    lot      godot/licensed/audio/lot        or content/art/lot/audio. This one's the music too

`godot/licensed/` is ignored, so copy the two sets in yourself. Without them a fresh checkout
hears what Little Robot covers (27 of the 72 events: steps, the page taps, the cave's loop, a
few more), no doors, no music, and doesn't complain about it. The first line of a run says
what it found:

    sound: 72 of 72 events have something to play (lot 24, kenney 33, lr 15), 8 of 8 tracks

Three things run on their own.

The air. A cell says what it is in its defaults (`"bed": "underground"`), and a cell that
doesn't say is `harbour` under an open sky and `interior` under a roof. Each is a loop and a
few things that happen now and then, from somewhere round you: drips, a splash and a far bell
on the harbour, a timber creaking indoors, drips under the ward. They sit a touch different
after dark.

Under the loops, the wind and the water are made as it plays (`game/hiss.gd`), the way the old
mixer made them, out of noise, and at the old bed's numbers: brown noise low-passed under a slow
swell for the lapping, white noise low-passed under a slower gust for the wind. The quay gets
both, more water by day and more wind by night. A room gets the wind through the walls and no
water. Under the ward gets neither. `--hiss=0.5` turns the made air down (or up, to 4) for
setting it by ear.

The music. `"music"` in a cell's defaults picks a pair of tracks, one at peace and one in a
fight:

    docks      whispers of the abyss / chains of the damned    the old build's pick
    interior   tomb of echoes, both ways                       the old build's pick
    under      tomb of echoes / chains of the damned           the Outfall, the Old Stone, the hall, the Tide-Run
    parlour    tomb of echoes / the final eclipse              the one the old build kept back and never played

The fight's track comes up when a man comes at you or a blow lands, and gives way ten seconds
after the last of it. Come back to a track and it picks up where it left off.

Your feet. A footfall every metre and a half or so, two a second at a walk and three at a run.
What it is depends on what's under you: a splash below the waterline, boards if you're stood
on a plank piece of the kit or a block painted timber brown, and otherwise what the cell says
it is (`"step": "wet"` in the drain and the Tide-Run) or stone. Everybody else's feet fall
where they are and you hear the near ones.

The rest is one-shots where the thing happens. A door opens on your side and shuts behind you
on the other. The swing, the graze, the clash on a guard, the heavy one in under his blade, a
body going down. A rat squeaking when it's seen you. The ember's shutter. A crafting slipping.
A thing going in your pocket. A page turning when the casebook has something new in it. And a
tap for every move on every page, with a knock for a no.

The three volume rows on the settings page are buses (Master, Effects, Music), and there's a
lid on the master so every dial at ten doesn't crackle.

    godot --path godot -- --sound-log                  print every event as it plays, and which set it came from
    godot --path godot -- --hear=C:/some/run.wav       keep everything that came out, start to quit
    godot --audio-driver Dummy --path godot -- ...     play it to nobody. The mixer still runs and --hear still records

`--shots` runs are silent. `--hear` writes when the game quits itself, so give a `--talk`
script a `--snap` dir or it'll stand there at the end with the tape still running.

## Checking a cell without playing it

    godot --path godot -- --scene=... --spawn=saltgate.foot --drive=ropewynd.crossing,saltgate.gate

`--drive` walks the player from place to place and prints when it gets there, then the frame rate
over the walk (average, 1% low, frames under 60). `--spawn` starts you at any named place.
If any frames fell under 60 it lists when (seconds in, and how long the frame took), so one
hitch can be told from a slow stretch, and where the time went:

    drive: under 60 at 4.9 s (81 ms: step 20.3, script 5.4, draw 0.5 + 1.5)

`step` is one step of the world -- the walking, and what's walked into. `script` is the frame's
own. `draw` is the drawing, the processor's half and then the card's. (The first two are the
engine's own figures and it only brings them up to date about once a second, as the worst of
that second, so read them as "round about then".) `--still` keeps everybody with a beat standing
where the cell put them, and `--walk-log` prints each time one of them reaches a stop.

`--trace` says each step of getting a cell up (`init: pad`, `init: scene list parsed`, and so on),
for when one won't load and you want to know how far it got.

`--weigh` says what there is to walk into, heaviest pieces first (`--weigh=30` for more of them):

    weigh: 2299070 triangles to walk into
    weigh: 243860  SM_Env_Path_Cobble_01  x178, 1370 each, (3.01, 0.07, 2.97) m

In a `--talk` drive, `rate:name` starts keeping the frame times and a bare `rate` prints them the
same way, under that name. Keep `see:` legs out from between the two -- saving a frame is a hitch
of its own.

    "--talk=...;door:west;rate:hall;read:hung;read:watchman;door:parlour;rate"

Every kit piece is solid as its whole model -- a barrel's 1,500 triangles, a flat cobble tile's
1,370. That's why the project runs on Jolt (`project.godot`, `3d/physics_engine`): Godot's older
engine took 10-25 ms a step to walk along a row of casks or across the plaza, and Jolt doesn't
notice. Don't start a walk for the frame rate at `arrival` -- that's the pier head, and a
straight line from it to anywhere is over the water.

### The sim's map

    godot --path godot -- --scene=res://licensed/scenes/tarwalk_gull.json --sim-map

`--sim-map` writes the cell out as the sim would read it, prints what that cost, and lays the
squares over the ground so you can check it by eye. Green is floor. Amber is a ramp: the low
end of a real step up from one level to the next. Blue is a floor nobody can drop onto (the
square over it is walled). Red is a floor given up.

Why anything gets given up: the sim can't say "there's a fence between these two squares". A
wall is a whole square to it, it lets a body step down a level anywhere, and up one only off a
ramp. Kit fences, rails and quay edges sit BETWEEN squares. So the bake floods every floor that
can be walked to from the cell's places and people, picks forms, then puts every single move the
sim's own step rule would allow to the cell's collision. Where the collision says no, a square
goes -- and then it asks again, because a square given up can uncover a drop onto the one
under it. It ends when there are none left.

The line it prints, for the Tarwalk:

    sim map: 7834 floors on 10 levels, 144 x 93 squares; 53 ramps, 20 lidded, 37 given up (of 7871
    walked to); 166 moves refused by the collision before, 0 after; 3 real steps the sim can't
    make, 0 floors it can't get to; every place joined

"0 after" is the one that has to hold, and it does on all seven cells. "every place joined"
means the sim can walk from the first place to every other one on its own rules. A place it
can't get to is named: `CUT OFF` if you can walk there and the sim can't (that's the cell
wanting a wider gap, not the bake wanting a fudge), `apart in the cell itself` if nobody can
(Brann behind his counter, Crell at his desk, the Mission's back room). `no square of their own`
is somebody stood in a gap narrower than a square, so the nearest floor the sim has for them is
across the room: Venn behind the Gull's bar, and one man in the Mission. That IS the cell
wanting changing, if the sim's ever to stand them there.

When a floor has to go, a ramp goes last but for a named place: it's the only way the sim has
up a stair, and the square beside the stair that people would wrongly drop off is the cheaper
loss. (The Name Wall's steps are cut into the quay, one square wide. That's where it mattered.)

With the sim built there's a second line, and it's the one that says the bake isn't just
agreeing with itself. The map is handed to the C++ sim and every step out of every square
(eight ways each) is put to the sim's own rule and to the script's copy of it:

    sim: stands on all 7834 squares; 62672 steps put to its own rule, 0 answered differently

Zero on all seven cells (the east end is 120016 steps).

Baking is about 0.6 s for the Tarwalk and 1.2 s for the east end, under 10 ms for a room. So
the map's kept beside the cell (`licensed/scenes/<cell>.simmap`, ignored like the rest of that
folder) and only baked again when the cell file or its bounds change: 3 ms to read back.
`--bake` forces it. If you change how `walk_grid.gd` or `sim_map.gd` read the ground, bump
`SimMap.VERSION` so every kept map goes stale at once.

Name a walk-through gate as a leg and the drive goes through it; everything after that is a
place in the cell on the other side. This one starts at the Mission door, goes out the east gate
and up the Gullet to the back of the Drowned Hold:

    --spawn=mission.door --drive=east.gate,east.end,tarwalk.mid,kennel.row,gullet.foot,gullet.head,hold.doors,hold.corner,hold.back

## The sim underneath

The C++ sim (`native/`) builds as a Godot extension, `bin/granadad_sim.dll`. It's built, not
committed, and the game runs fine without it -- people just walk by the script's finder.

    pwsh godot/tools/build_sim.ps1 -Godot C:\path\to\Godot_v4.8-stable_win64_console.exe

That asks your Godot to write out its own extension header, builds `granadad-sim` plus the glue
(`native/godot/`) against it with clang, drops the dll in `bin/` and
runs `tools/sim_check.gd` on it. Wants cmake and ninja (Visual Studio's get found on their own)
and clang++ on PATH. `-Deps <folder>` if you've got the sim's dependencies fetched already, so
the configure stays off the network. No godot-cpp, nothing of Godot's kept in the repo. Twelve
seconds from nothing on the laptop.

What Godot sees is one class, `GranadadSim`, and `game/sim_bridge.gd` is the only thing that
loads it (`SimBridge.open()` gives you one, or null and `SimBridge.why`):

    load_map(size_x, size_y, size_z, forms)   the map from sim_map.gd; says how many squares it'll stand on
    standable(x, y, z)                        the sim's own answer
    step_band(x, y, z, to_x, to_y)            the sim's own step rule: the level you end on, or -9999
    find(x, y, z, to_x, to_y, to_z, salt)     the sim's own path finder; x, y, z, x, y, z ...
    found()  expansions()  abi()
    strike(weapon, hp, hp_max, roll, bonus, term, charge, guard)   one blow: landed, damage, hp left, bloodied, downed ...
    draw(seed, tick, key, index)              the sim's dice, so a fight replays the same
    npc_swing(roll, professional)             what that swing is: hard or not, guard after, how long the wind-up
    wind_reset()  wind_step()  wind_spend(n)  the wind pool
    melee_bonus()
    rules()  under_rules()                    every step count and distance the fight runs on (tavern's, Outfall's)
    craft_load(json)  craft_find(id)          the sim's Spellbook: put a raws file on the shelf, find a row on it
    craft(i)                                  that row: level, cooldown, shape, range, difficulty, wind, why not, its parts
    craft_offer(level)                        what a priest hands over at that linkcraft, in his order
    cast(i, level, roll)                      one cast: opened / slipped / no wind / can't, the odds, the cooldown, the pool after
    tune(might, agility, vigor, wit)          held tunings laid over the sheet (two a string at most, the sim's cap)
    cast_rules()                              a trickle's period, the floor a dose stops at, a slip's cooldown, steps a second
    link_rules(level)                         the link meter's top at that linkcraft and the sheet's WIT, and what comes back a second
    cast_link(i, level, roll, meter)          one cast off the meter: opened / slipped / short / can't, the odds, the meter after, the cost
    dial_rules()  dial_label(d)  dial_scale(kind, n, d, hard)   the difficulty dial: its reach and step, its word, what it makes of a blow or a wind-up
    stealth_rules()  sky_light(s, in)  notice(q8, los, ahead, light, noise, sneak, crouched, alert)   creeping: what moving costs in noise, the sky's light, and the sim's notice rule
    map_at(x, y, z)  bodies_clear()  body_put(i, x, y, z, facing)  player_put(x, y, z)   who's where, in the cell's squares, for who can see who
    look(squares)  sighting(i)  notice_by(i, light, noise, sneak, crouched, alert)   who has a line to you, nearest first; one of them; the notice rule off their square
    sight_line(x, y, z, to_x, to_y, to_z)     a line between two squares over the map (a foe's)
    items_load(json)  items_add(json)  item_find(id)  item(i)   the sim's ItemRegistry: drams, royals, slot, weapon, span ...
    pack()  pack_give(i, n, stolen)  pack_drop(i, n)          what you carry (the sim's Kit), the load rule on the way in
    pack_wear(i)  pack_bare(slot)  pack_load()                wearing, taking off, the load and what it leaves your legs
    purse(delta)                              your coin; -1 and nothing moves if it won't cover it
    shops_load(json)  shops_add(json)  shop_find(id)  shop_keeper(notable)   the ward's counters and their shelves
    shelf(c, attitude, haggle, keeper, guild) what a counter sells: stock, the price to you, the least it'll take
    pawn(c, attitude, haggle, keeper, guild, heat)   what it'd buy off you: offer, the most, or why not
    buy(c, i, price)  sell(c, i, price)       one over the counter: the purse, the load, the shelf, all or nothing
    haggle(buying, worth, most, attitude, haggle, keeper, guild, slider)   one deal on the slider
    restock(day, supply)                      a day's top-up of every shelf
    pack_keep() pack_take(img)  shelves_keep() shelves_take(img)   save images, the sim's own codecs
    crime_note(act, witnessed)                one act on your own name's ledger (the sim's CrimeLedger): the tally, the heat if seen
    crime_heat(delta)  crime_cool(second)  crime_murder(n)  crime_quash()  crime_lie_low()   the heat and the paper
    crimes()  crime_tallies()  crime_rules()  the ledger at a glance, the six tallies, crime.hpp's numbers
    crime_loot(n)  crime_sell_loot(n, rate)  fence_rate(rank, standing)   what wants a fence, and what one gives
    crimes_keep()  crimes_take(img)           its save image

The glue's one file a part of the sim: `granadad_gdext.cpp` is the class and the loading, and
`gdext_common.hpp` the marshalling every part uses. Each `gdext_<part>.cpp` (map, fight, cast,
sight, ring, trade, lock, skills, standing, street, crime) hands its methods over with
`addMethods({...})` as the library loads, and keeps any state of its own in a `Part` on the
`Sim`. A new part's a new file and one line in `native/CMakeLists.txt`; two parts naming the same
method and the class won't register.

It's a real `content::World` with a real `sim::TileQuery` and `sim::PathFinder` over it, the
same code the sim's tests run, and the fight is the sim's own strike and wind code with the
numbers read out of its headers (see Steel), and the cast is its Spellbook and its cost and odds
code (see Craftings). What it ISN'T yet: no sim people, no clock, no world state. It's the
ground, the rules for walking on it and the rules for a fight and a cast, nothing more. The
glue has a version (`abi()`, 19 now) and `sim_bridge.gd` won't load a dll that's behind
-- build again if it says so. `bin/` has a `.gdignore` so Godot doesn't
go hunting for a dll that might not be there. An exported game finds it in `bin/` beside the exe
instead -- see A build.

Only built and run on Windows so far. The CMake option (`GRANADAD_BUILD_GODOT`) is off unless
you ask, so the normal build and the gate don't see any of it.

## A build

A build you can hand somebody, on Windows:

    powershell -File godot/tools/export.ps1 -Godot C:\path\to\Godot_v4.8-stable_win64_console.exe

It wants Godot's export templates once (in the editor: Editor > Manage Export Templates > Download
and Install) and says so if they aren't there. It builds the sim if there's no dll, exports the
"Windows Desktop" preset, copies in what the game reads off the disk, starts the build headless to
see that it'd run, and zips it. Out comes `dist\godot\windows\` and `dist\godot\Granadad-windows.zip`:

    game\Granadad.exe, Granadad.console.exe, Granadad.pck   the game (the console one shows the log)
    game\bin\                                              the sim
    game\licensed\audio\                                   the Kenney and LOT sounds, from this disk
    content\raws\, content\audio\little-robot\             read off the disk, same as in the repo

The pack takes the cells and the kit index on purpose -- they're JSON, and Godot leaves JSON out
unless it's told. The sounds go in loose. Everything under `licensed/` is licensed: fine to
play, check the licences before handing a build out in public.

Any build, or the editor, says what it can and can't find with `--check-build`: no window,
just the lines, and it quits 1 if the sim, the raws, a cell or the kit is missing.

    dist\godot\windows\game\Granadad.console.exe --headless -- --check-build
    godot --headless --path godot -- --check-build

There's a "Linux" preset too, the same layout. Godot exports it from Windows if the Linux
templates are in; nothing builds the sim's `.so` on Windows yet, so that's for a Linux box.

## Getting one of Synty's own scenes in

The art is licensed. It lives in `godot/licensed/` and never goes in git.

    python godot/tools/unity_scene_to_json.py <Unity>/Assets/Synty <scene.unity> godot/licensed/scenes/<name>.json --stage godot/licensed/synty
    godot --headless --path godot --import

The first line flattens the Unity scene into a placement list and copies only the models and
textures that scene uses. The second lets Godot import them.

## Shots

    godot --path godot -- --shots=C:/some/dir             one PNG per camera in the scene, then quits
    godot --path godot -- --shots=C:/some/dir --eye=x,y,z,yaw,pitch
    godot --path godot -- --shots=C:/some/dir --cams=title,plaza    only these cameras, by name or number

## Where it's at

Newest first. Keep this short -- it's so anybody picking the branch up cold knows where to start.

What the slice still wants, in the order I'd take it. The slice is DECISIONS.md's: "plays from
creation through save/load, the nine-room Outfall Dungeon, and the epilogue and credits".

The notables are all placed now. The last nine went in on 2026-12-18: Gilt, Sedge, Hemp, Quayward and
Saltgate each got a room off the short list (`tools/interiors.py`, under Cells), and Ulwer, Withy, Mag and
Herdis are out of doors where they belong, with a hut or a house for their nights (`plays/the_nine.txt` walks
the lot). Which rolled house is whose is a pick off the gazetteer's clusters, not canon -- move a door if
it's wrong. Merle isn't one of them: his boathouse stands empty on purpose, he's the fight at the top of
the Tide-Run. The priest's bench and the grimoire are across (`tools/forge_check.gd`), and
the Bloodletter's letters (`tools/letters_check.gd`).

- The Quiet Tenant (game/tenant.gd, plays/the_sheet.txt): the mission sheet, Finch taken out of
  the Gull and carried to the Mission, and gone for the run after. No dll change. Run
  gilded_gull.py, gull_rooms.py and east_end.py. `tools/tenant_check.gd`. The sheet as written
  called Finch the "thin fellow" who walked into the Drowned Hold. The raws flagged that as up for
  a veto and it got one: there's one Thin Fellow and he's under the Outfall. So
  `quests/mission_sheet_letters_more.json` lays a third paragraph over the sheet's, and
  `mission_sheet_more.json`'s snug-stool line follows it. Finch is the man who was paid the night
  the crates went in, and that's all the sheet says he is.
- The Eviction (game/eviction.gd, cells/netters.py, plays/the_writ.txt): Maell's writ, the
  Netters' Compound off the end of Ropewynd, the Marrow door. A second case in the one book. No
  dll change. Run netters.py, tarwalk_gull.py and east_end.py. The casting's the old build's and
  was always up for a veto: Maell, the Netters', Widow Annis Netter, Bram Marrow. `tools/eviction_check.gd`.
  Annis Netter's on her own step on the court's north side from ten till ten (mornings she's at
  the Dawnstalls, the raws say so; the hours are mine). No answers are written for her by name, so
  she talks like her trade, and she's got nothing to say on the writ yet.
- Letters (game/letters.gd): the paper the leads keep, in the journal under a Letters tab.
  `tools/letters_check.gd`. No dll change.
- The priest's bench and the grimoire (game/forge.gd, game/forge_panel.gd, game/grimoire_panel.gd,
  native/godot/gdext_forge.cpp): ABI 22, so build the dll again. The bench is the Mission's long
  table once you're an Acolyte, G is the grimoire. `tools/forge_check.gd` runs it.
- The second four landed together (roofs, the deeper talk, work, the weather and maps): ABI 21,
  so build the dll again. A drink stood counts toward the night pot and a climb or a leap toward
  the Tenant's line now. The work page moved to O, the journal kept L. Run east_end.py,
  tarwalk_gull.py and gilded_gull.py again.
- Weather, the map's fog and the ward map (game/weather.gd, game/world.gd, game/ward_map.gd). The
  weather's the old build's sum off the seed, the day and the hour, same pinned days: fog, overcast
  or wind, two to four spells a day with an hour's ramp either end. Under the open sky it thickens
  the fog and flattens the light, and the wind bed gets the old windGain (2.4 in a full blow, 0.65
  in a still fog); indoors you only hear it. Still looks and sound only, the sim never sees it, and
  the lamps aren't touched since the light on you is what the sim's sight reads. `--weather=fog`
  pins one for pictures. The map's clock line says what it's doing.
  The map only shows what you've seen now: the old map_fog (16 squares round you, walls stop it),
  kept by the sim a layer a cell, carried through doors and in the save as "mapfog". Tab on the map
  is the ward: the street cells laid end to end where their gates meet, every inside cell at its
  street door, names off the old plan's signs, open leads in amber with which way and how many
  paces, W and S down the list, E turns you to face it. fog_* is appended, ABI stays 20, build the
  dll again. `tools/world_check.gd` checks the weather's pins, the fog and the ward.
  On the street: a waterman outside Merle's door, Carter Weyland at the Weighhouse stand (he goes
  back and forth to the hay cart, it's his), Sergeant Brakk at the foot of the Rise, Haddie Longline
  on the end of the west pier, and the Gull's two masters at the chart are Bregga and Vane. Run
  `python godot/cells/tarwalk_gull.py` and `gilded_gull.py` again.

- Climbing and the roofs are back (game/climb.gd, native/godot/gdext_vertical.cpp). Space does what
  the old Vertical key did: up onto a ledge no more than a storey up, else over a gap to the far roof
  (three tiles, four with the roofs' rung or at skyrunning 20), else down off the edge, else it's a
  jump. Walking face-on into a ledge you can make hauls you up it unless you're crouched. The sim
  does the sums -- wind (5 a jump, 10 a haul, 8 a leap, winded means no haul and no leap), the old
  fall table (a storey 7, two 50, three 109, less taught, less into water) and a use of SKYRUNNING
  on every climb, leap and drop. A fall off the end of a walk is charged too now, and a fall
  never finishes you. Getting higher than you've been on a marked roof is a ROOF_RUN on the
  ledger -- nobody saw it, the roofs like you 2 better. The east end grew a coal shed and two
  lofts behind the Hold to try it on (`python3 cells/east_end.py` in the art overlay). New
  methods only, the ABI number stays, but build the dll again with `pwsh godot/tools/build_sim.ps1`.
  `tools/climb_check.gd` walks a yard and the east end's boards.
- The deeper talk's across, on the old build's own DialogueDirector (game/social.gd, new glue in
  native/godot/gdext_talk.cpp, so build the dll again with `pwsh godot/tools/build_sim.ps1`).
  Everybody you deal with remembers you now -- a drink stood is +12, a hard haggle -4, a hand in
  their coat -45, and seeing it done to somebody else counts for less -- and the ward hears a
  quarter of what's seen, which the bench and leaning on somebody both read. What they think of
  you picks their greeting once you're no stranger, their price at a counter, whether their guild's
  answer is yours and how they turn you down. Under the keyword list: Tell me about... (a place, a
  person and the feuds they'll talk about, a thing, their work, the vanished clerk), Buy them a
  drink (2c) and the tone dial (Normal, Polite, Blunt -- polite reads you 15 warmer for the gates,
  so the Watch tells you about Harl's Yard a drink sooner). The journal's on L, or I off the
  casebook page: every topic, who told you what and who turned you down, places, and the
  casebook's leads, with tabs, / to search and Shift+letter to jump. Errands and quest stages
  the director would offer in the tree aren't shown, those are the boards'. The goodbye line the
  old build said as you left isn't said yet. tools/talk_depth_check.gd runs it.
- Work's across (game/work.gd, game/work_panel.gd, native/godot/gdext_work.cpp, new glue so build
  the dll again with `pwsh godot/tools/build_sim.ps1`). The sim's own contract board, questline
  journal, legend and tenure roll, not copies of them. Venn talks work with anybody the Row isn't
  down on, Finch only once you're sworn to the roofs, and the Watch's rat bounty is Sergeant Vess's
  to give out (Cull isn't stood in a cell yet). Hand a job's goods over and you get its pay, the
  broker's guild 2 + units/2 and the hands for it; scalps want the Flame's mark first; a job past
  its night is gone, and one whose goods the Watch takes goes with them. A recovery job puts the
  piece in the box you crack. Errands come off whoever's stood in the cell (fetch this, carry word
  to them), and anybody can tell you who else needs a hand. Maell's oath starts the Disciple's line:
  three drinks stood for the night pot, the Captain, the letters, the lamp is his next lesson, the
  forge waits on a crafting of your own (Work.forged(), when the bench lands). Finch's oath starts
  the Tenant's: two purses, a box, a climb, a leap, a fence, a lean, a bale (drinks, climbs and
  leaps are counted with Work.count() from wherever those land). A Skyrunner can go to ground, a
  Sergeant can lose the paper. Any priest reads you the roll, and the Gullet's vacant charge is
  yours for 700. The legend's five tracks climb at 8/25/60/120 with a plate when you go up a rung,
  it's on the sheet and on the work page (O), and the last card says what the quay calls you. The
  sheet says what each rung opens and which tokens nothing reads yet (gang, call, credit, charge,
  muster); the legend's boons (wire picks, flame sight, trade price) are worked out but nothing
  uses them yet. `tools/work_check.gd` runs all of it.
- The four below landed together: ABI 20 (justice, nemesis and goods glue), so build the dll again
  with `pwsh godot/tools/build_sim.ps1`. A killing somebody saw puts the dead man's name on the
  paper the bench reads.
- Thievery's across (game/contraband.gd, game/ground.gd). The Gull's room boxes are somebody's:
  the first hand in one is a burglary on the ledger (seen if anybody makes you out, 18 heat), a
  loot piece for the fence (more as your CRACKSMANSHIP climbs), the coin's the box's plus a
  cracksman's eye (skill / 4, half of it through a stove-in lid), and what comes out is THEIRS; the
  PIECE goes in the sack, not the pack.
  A boot through a lid is 88 noise and whoever hears it puts it against you. Things stood about --
  a bottle, a lantern and a cudgel on the counter, a knife on the masters' table, a coat and a hood
  on the pegs, rope and boots on the Tarwalk -- go with E, TAKE QUIETLY crouched, a lift if they're
  somebody's. A caught hand in a coat sours their guild (Robbed, -8). Finch fences at the old rate
  (35 + rung x 9 + standing / 8) and takes whole rows of THEIRS off you as well, which the old
  fence didn't. Lean on anybody with a purse who isn't the Watch or Finch. Skin a dead rat, get the
  Flame's mark at the Mission, any watchman pays 5 a marked scalp (no contract board for it yet).
  The snug's three bales a night sit by the settle's end, roofs only, 22 when you're out of the
  house with one. Every crime warms the roofs and works the skill the old noteCrime did, bar the
  roof run. tools/thief_check.gd. The sack's illicit read is there for whoever does the frisk.
- The law's across. A watchman with eyes on you looks you over every five seconds, indoors and
  out: paper on whoever you look like and he might know the face, jars or dust in the sack and he
  might find them (if the face is one that gets frisked; the sack's the crime ledger's, same as the
  old build, so whatever ends up carrying contraband fills it or hands it over with
  Justice.goods). Either and he says so and walks over --
  out of his sight a second or twelve seconds of it and he gives up, reach you and you're taken.
  No paper, it's the search at the door: the goods into the impound and the fine out of the purse.
  Paper, it's his line, TAKEN TO THE MISSION, and the bench in the hall: the charge read off the
  ledger, I DID IT / I DID NOT / HEAR THE PAPER (two presses each), the weighing in numbers, and
  all seven answers served for real -- coin, nights, the yard's days, the guilds, the Hand (half of
  what a hand lifts after), COMMUTED, and the rope, which ends the run (last save, a new man, or
  leave). The rules came out of the old Tavern into native/src/sim/justice_desk.cpp, the Tavern
  calls it too, and the twins didn't move. tools/court_check.gd walks every answer. Not across:
  the pause menu at the bench (no way out of it but an answer), and the bench has no table of
  its own in the Mission yet, you're just sat in the hall. The ward keeps no word on you this
  side either, so the priest reads THE WARD as nothing.
- You can hit anybody now, and the nemesis is across. A swing at somebody who isn't out for you
  takes them on (game/nemesis.gd, game/steel.gd's add_folk/enlist): in the Gull they're in it
  with you (brawl.join), on the street a sailor, a cutpurse or the Watch swings back, a shopkeeper
  or the Flame's people cower, everybody else runs (street.routed). You mean to subdue till your
  first hard swing. Steel out, the Watch meaning to kill, or blood with harm meant makes it lethal
  and the crowd near you stands back (crowd.flee). Brawl rules floor a man six seconds and he gets
  up at a quarter; lethal rules kill him, and if anybody saw it that's murder on the ledger. The
  Gull has its two bouncers back (Ox days, Kled nights) and the door: one warning, the Watch's
  rope, walked out, barred five minutes. Put down by somebody with a name and he rises on it --
  a rung on his guild's ladder, his own house at two wins, a quarter of your purse, a taunt -- and
  you come to on the Tarwalk outside the Gull three hours on, not the week at the Mission. After
  that he's got "What they want now". The dead stay where they fell (save part "bodies"). The
  rules are the Tavern's own, lifted into native/src/sim/brawl_roster and bridged with the book in
  gdext_nemesis.cpp; the Tavern still calls them so the twins don't move. tools/brawl_check.gd.
  A barred house doesn't serve you: walk back in inside the five minutes and Trade, a room and
  a drink all get the old counter's line, "You have been put out of this house." Not yet: a
  rival doesn't show the weapon he's carrying, and a hunting rival doesn't come looking (the
  old build didn't either).
- Controls. Settings on the title and the pause page is Controls now: every verb on a row, E and
  the next key, mouse button, pad button or trigger goes on it. A key another verb had comes off
  that one and the page says so, same as the old build, except a verb's last key won't go (the pad
  stands its buttons in as keys, so a keyless verb's dead on the pad too) and it tells you why.
  Reset keys asks twice. Mouse speed 1 to 200 (14's how it always felt), invert Y, pad deadzone
  (18%). It all keeps in `controls.cfg` beside the settings, one `bind` line a verb, fine to edit
  by hand. Crouch is tap or hold like it was. The arrows turn and PgUp/PgDn look up and down
  again in the street (on pages they still read on), Up and Down walk. Q, or holding D-pad down,
  is the quick ring: lean the mouse or the right stick at a slot and let go; a tap of D-pad down
  is still the map. F12 drops a picture in `user://shots`, a new file each time. Backspace (X on
  a pad) on the load or save list deletes one, asked twice, and the door save keeps the run
  before's as its own slot. The making page has Answer for yourself back: the ward's ten
  questions, the old tally to the letter, then take the calling or pick by eye.
  `tools/controls_check.gd`.
- Round two's notes. Pages hide the keys plate, the bars and any old line still up; talk and
  read boxes show whole lines only and PgUp/PgDn or the right stick reads on; the E prompt sits on
  the plate. The Gull's guest floor maps whole now (72 floors, walls across the squares, not on the
  lines between), and walkmap_check walks the chambermaid's round. A hand in a coat at arm's length
  doesn't need a sight line to get felt, same as the Gull's own rule (Harl, behind his hull, was
  blind to it). Thin light under doors is a crack, not a bar. Cells to run again:
  gull_rooms, hanging_hall, drowned_hold, boathouse, east_end, tide_run.
- The seams. Nothing new to look at, it's so the next things go in without the scene being torn
  open each time. The glue's split one file a part of the sim (see The sim underneath), ABI 19 --
  on Windows, `pwsh godot/tools/build_sim.ps1` again or the game won't load the old dll. The sim's
  crime ledger is across (`game/crimes.gd`), and your own name's heat is on it now instead of a
  number the ring kept by hand; an old save's heat goes onto it the first time it loads. A lift's
  the ledger's Lift like it was in the old build: tallied seen or not, and 8 heat if seen, not
  the 10 the Watch's steel puts on you. Every key's an InputMap action in `project.godot`
  (`game/actions.gd`), same keys and pad buttons as before, so a rebinding page is only a page
  now. `game/hooks.gd` says when a blow lands, a crime goes on the books, the Watch takes you, the
  steel puts you down, and takes an E-prompt from anything that wants one. The save has parts
  (`Saves.part`) and talk has topics from elsewhere (`Talk.provide`). `tools/seams_check.gd`.
- A look round. Under the Hold isn't black any more: the dust under the
  breach gives some of the evening back up the walls, and the Outfall asks for more of its own
  murk (a cell can say `fill` and `exposure` in its defaults now; on Forward+ with the bounce on
  it only takes half the lift). The Mission's whitewash is a warm lime with a year of smoke under
  the roof and a scuff over the stone. The wisp's glow was drawing as a lit square on the wall in
  any room with a lamp in it -- its falloff's in the colour now. And the ember's glare is a
  breath at the edges of your eye with him lit in the middle of it, not the whole frame gone
  beige. Rerun `cells/outfall.py` and `cells/mission.py`.
- A pass on the words on the glass. Everything the street, the steel and the casebook put up sits
  on the same plate now (`game/plate.gd`): a dark plate with an amber top edge, the panels' font,
  ordinary casing ("He's open." not "HE'S OPEN."). The words never changed, only how they're set.
  The street's line keeps off a talk or read page, and the steel's story line (Gabri's ember)
  goes on top of a read page, just above its words, so it's read first. The bars go while a page
  is up. Talk starts its words half way down so an answer gets more than two lines, and a long
  thing to ask about breaks onto a second line instead of losing its end. The fight's plates come
  down when the fight does. The casebook note sits under the compass, not on it, and the book's
  dim text is brighter. Stepping ashore the first time puts up a plate of the keys (E, J, I, K, M,
  T, or the pad's buttons with a pad in) that goes after a bit or a row at a time as you use them,
  saved like the duel lesson. The map's on paper now -- soft walls, low ground darker, a frame --
  names don't get cut at its edge, and the side's a list under heads (to eat, to drink, to sleep,
  tonight so far). The pack says "Cudgel 7-9 impact". `tools/layout_check.gd` also looks at the
  street's line and the steel's over a talk page, the keys plate, and words cut at the side.
- Who can see you is the sim's now (see Creeping): the street, a wire in a lock, a hand in a coat
  and a knife waking under the ward all ask the sim for the line, over the cell's own map, and not
  a ray through the collision. The fight's sim is handed the map at the start of every cell, so a
  cell with no kept `.simmap` bakes one the first time. abi 18, so build the dll again. Put side
  by side with the old ray on the East End (everybody against every other floor square in eight),
  the two agree 846 times, the sim sees 2 the ray didn't, and it misses 297 the ray had -- nearly
  all of those across a cart, a stall or a pile of crates, which the map has as squares nobody
  stands on and no height for. If that's too blind, the bake wants a "low" mark for a square whose
  collision tops out under the eyes, and the sim can look over those.

- The old build's video rows are back on the settings page: Window, Window size, Brightness,
  View angle, Text size, Subtitles, Subtitle size (see The front pages). And the pages fit at
  720 now, in both text sizes. `tools/layout_check.gd` keeps them that way.

- The Gull's guest floor is in (see The Gull's guest floor): rent the north-west room off Venn,
  sleep in it, keep things in its box. The masters' boxes are there to pick, with the chambermaid
  about by day and Captain Wake by night. Rerun `cells/gilded_gull.py` and `cells/gull_rooms.py`.
- Finch is at his hut against the old wall at the top of the Gullet (`cells/east_end.py`), so the
  skyrunners have somebody to sign you on, and Wake's on the Gull's guest floor at night for the
  dockhands. Rerun `cells/east_end.py`. Cull's still not placed: his Impound Yard isn't a cell.
- The smuggler's in his sailor's rig (K7): the old oil-runner in the Cut wears a sea-grey smock,
  a knit cap and slops off the licensed rig, and Finch is a man now (he was on a woman's preset).
  The guest floor's passage has candles on brackets, not lanterns at head height. Rerun
  `cells/outfall.py`, `cells/east_end.py` and `cells/gull_rooms.py`.
- You can't walk off the quay and on along the bottom of the harbour any more. Wading's still
  fine, but a step that'd put your feet more than 0.9 under the water stops at the edge and you
  slide along it. And the wait / pause page doesn't throw an error every tick when nothing's
  scripted. Both turned up driving the game with real keys.

- The street's purses are in (see The street's purses): everybody's working, eating, drinking and
  bedding down off the clock, the sailors pay for the Gull's beds or sleep rough, and the map shows
  who's at what. Counters pay the keeper, lifting takes from the mark, shelves restock daily. abi
  17, so build the dll again.

- Lifting's back (see Lifting): crouch at somebody and E is a hand in their coat, the Gull's own
  rule across the bridge (abi 16, so build the dll again). What's in a coat is
  `items/pockets.json`. Hesk can't do it till there's some craft and some sneak on the sheet.

- The dialogue and casebook rewrites from these pages live in `_more.json` files beside the
  originals now, which are back the way they were. Both front ends lay them over the same way.

- The art has a home (see The art): `tools/art_repo.ps1` puts `godot/licensed/` in a private
  repo with LFS, cloned back into the same folder. The game repo stays public and never sees it.

- Two more stashes in the Outfall itself (see Searching): the sacks by the Cut's door and the
  bedroll in the Holdout. Both sit on props the cell already had, so the cell doesn't need
  building again. Rope and bread in the sacks, a bandage and clean linen in the bedroll.

- A build you can hand somebody (see A build): `godot/tools/export.ps1` exports the Windows
  preset, puts the sim, the raws and the sounds beside it, checks it starts, and zips it. The
  game finds what it reads beside the exe when it's exported. It needs the export templates on
  the PC that runs it -- the layout was proven with a pack in the cloud, not with a real .exe yet.

- The wind, the water and the voices are back (see Sound, and People for the voices). The wind
  and the water are made on the spot at the old numbers. People say a line as you pass, a pair
  stood together can be overheard, and somebody who sees you hit a man says so. The loops were
  turned up to stand in for the made air, and they haven't come down for it yet, so the quay
  wants a listen. The voices go on the people the cells have now, and the living ward gets the
  same when it comes.

- Boats and carts are back (see Boats and carts): three boat stairs and two cart stops in the
  cells there are, the old fares and hours and refusals. No waterman or carter stood there yet, and
  the Weighhouse cart stop is my call.

- The pad's back (see under the keys up top): the old build's layout, the sticks, the triggers,
  and the pages work off it. Not felt on a real pad yet. No rebinding, no rumble, and no X-to-turn
  the crafting on it (the quick bar does that job).

- The duel teaches itself again, the once (see Steel, after the Thin Fellow): his first draw-back
  holds the fight for your guard, his blade turning holds it for the answer, and the answer
  landing says that's the whole of it. Keys are named as the mouse buttons, not looked up.

- Making somebody's in, in full (see the front pages): a man or a woman, the omen, the
  homeland's trait and the thing it does, a calling of your own, and the past. The omens' and
  the traits' gifts go off in play, once a day each (see The front pages). You step ashore with
  a cudgel on the 1 and the mend on the 2, and craftings come off the link meter with nothing
  cooling (see Craftings).

- The difficulty dial's back, on the settings page (see The dial, under Steel). The ring's got a
  sixth face, the skyrunner's, the one a pick fits, and a wire in a lock is seen now (see The
  ring). Hesk's in a serf's clothes, not Gabri's white -- his own look when there's art.

- Creeping's in (see Creeping, under Steel): Ctrl crouches, a crouched step isn't heard under the
  ward, and a wire in a lock only counts as seen by whoever the sim's notice rule says made you
  out. Picking pockets isn't in yet.

- Put down up top and a week goes by: you come to at the Mission (see Steel). Under the ward it's
  still back where you came in.

- Three of the Hanging Hall's twelve aren't dead (see Things that hang). Walk clear of the door
  and they come off their chains at you, one after another, with the knives' numbers and no
  blade. Rerun `cells/hanging_hall.py` -- the three bodies and their skin are a guess I've not
  seen, and there's no climb in the kit so they drop.

- The map's in (see The map): M, the cell from above with its parts and doors named, and everybody
  in it this moment, live under Space. NEXT: the living ward and the city's economy (waits on the
  population baseline), meanwhile full creation, the cudgel start, the starting spell and the
  spell meter.

- The quick bar's in (see The quick bar): 1 through 0 and the wheel, craftings on it as they're
  taught, things on it from the pack.

- The HUD's in (see The HUD): the compass with the casebook's ticks, the clock and the purse when
  there's news, and the dot. E only acts on what's on the dot (G7). NEXT: the quick bar and wheel,
  then the map.

- Rest is in (see Rest). T waits any hour round the clock and cools your heat, a Disciple sleeps
  in the Mission's end bunk and gets up whole with a save kept, and under the ward the Holdout's
  bedroll, the Hold's kept bed and the Thin Fellow's basin lie you up. The end bunk and the kept
  bed are my picks. NEXT: the living ward and the city's economy.

- Standings are in (see Standing). The five guilds on the sim's own ledger, SIGN ON and ASK TO BE
  MADE off their recruiters, Maell's oath, deals moving the Row and its prices, the mirror, the
  Trojian's Watch seed, all on the sheet. Maell teaches a Disciple only now (F9), so the play
  takes the oath first. Vess signing for the Watch is my call. NEXT: healing, sleep and wait.

- The sheet's in (see The sheet). K, the body and the skills and the ward. Skills are the sim's
  own off Hesk or your trade and homeland, rise with use, and the lock, the haggle and the priest
  read them. Standings show empty. NEXT: standings and guilds, then healing, sleep and wait.

- Locks are in (see Locks). The wire on the sim's own lock, picks in the pack, the boot, the
  old tiers. The Hold's crate and the Parlour's chest are locked, my calls. Lodgers' strongboxes
  wait on the Gull's guest floor. NEXT: the character sheet, then healing, sleep and wait.

- Searching's in (see Searching). E over a body you've put down or at a stash, take one, take
  all, put back, through doors and saves. Four stashes under the ward, and what the knives and
  Merle carry, are my calls, in `content/raws/items/searches.json`, shout if any's wrong. The
  stash boxes are placed off the cell files' numbers and haven't been looked at in a cell yet.
  NEXT: locks, picks and the lodgers' strongboxes, then the character sheet.

- The pack's in (see The pack). I, the worn rows and what you carry, eat and drink and wear
  and put down off the tavern's own lines, and the fight's hand follows what's worn. Picking
  things up off the floor goes in it now. Checked with key presses headless. Not played in a
  cell yet. NEXT: searching bodies, the strongboxes and stashes, the character sheet.

- Counters are in (see Trade). Brann's shelf, Fenner's pawn, a haggle slider, a purse of 40 and
  a pack, all through doors and into a save. Checked with key presses headless. Not played in a
  cell yet. NEXT: the inventory and sheet, searching bodies and the strongboxes.

The nine rooms, the way out of them, the ending, the title, making somebody, the pause page,
all four settings, save and load, sound, and one run through all of it with no hands are in.

- The no-hands playthrough's in: `plays/creation_to_credits.txt`, run with `--play` (see
  Talking). The title, somebody made from nothing (Moll, Reman, a mudlark), the boatman, the
  Mission and its lesson, the Gull, the Weighhouse, the East End, the Drowned Hold, the grate
  twice, Gabri's ember, the oil runners and the man behind the barricade, the Old Stone's
  three knives, a save there, on into the Hanging Hall, a load back into the Old Stone with
  the three still down and the wisp still burning, the Hall again, the Thin Fellow and the
  ember, the skin, Merle and his rats, the cudgel and the ring, the lift, seven cards, six
  pages of credits, CONTINUE, the boathouse, and the Tarwalk in the morning. 69 legs, 96
  frames, seven minutes, and it quits clean. No fight dropped a frame under 60 (1% lows 206,
  205 and 186). She walks out with 52 of 100: 76 after the Old Stone, 64 after the Parlour,
  52 after Merle. Nothing heals you yet, so that's the whole dungeon on one lot of blood.
  It turned two things up. The grate wants reading a second time after the hold before the
  bars will open, which is how it was built and the first script didn't know it. And every
  woman off the hero sheet had no eyebrows: Synty's presets call the part one thing and the
  model calls it another. They've got them now.
  My calls, shout if any's wrong. The script lives in `godot/plays/`. She's Moll because a
  mudlark's a wastrel and that's a wastrel's name off the name table. The save's taken in the
  Old Stone once the knives are down, because a save's refused while anybody's still up.
  Known rough: nobody walks anywhere in it. A leg puts you at the door or in front of the man,
  so the ground between is only walked in the fights. And the fights go the way the no-hands
  fighter plays them, guard up and answering, which is a good deal more careful than I am.
  NEXT: the Ring of Illusion and act-as.

- Sound's in (see Sound). It reads the old build's sound map as it stands, so what the old
  build played for a thing is what plays for it here. The harbour's air on the street, a
  room's indoors, the cave's under the ward, music under all of it, your feet on stone or
  boards or in the wet, doors, the whole fight, the craftings, the casebook, and a tap on every
  page. The credits got their sound pages back, so that's six pages now.
  Driven with every event logged and the output recorded: the quay and the Gull's door both
  ways, a run over the quay's stone and over the Gull's boards, the Tide-Run (rats, Merle, the
  cudgel, the ring), the Parlour through to the ember, and the title through settings, making
  somebody, a begin with no name, the pause page and a save. Nothing clips and nothing dropped
  under 60. With the licensed sets taken away it runs quiet and clean on what's committed.
  My calls, shout if any's wrong. The levels are set off a meter and a recording, not by ear,
  so they want a proper listen before anybody trusts them. The loops are a good deal louder than
  the old build's numbers because the old build made its own wind and water under them. That's
  made again now (see Sound), and the loops haven't come back down for it yet. Fight music under the ward is new, the old build had none indoors. The Parlour gets
  the final eclipse, which the old build called Climax and never cued. That's the one I'd
  most expect a no on, and it's one word in `cells/parlour.py` to take back. The fight's track
  starts when a man comes at you, not only when a blow lands. You don't cry out when you're
  hit or go down: the old takes are a man's voice and you can be anybody now, so they're left
  out, say the word and they go back. The case closing turns a page and that's all. The map
  has a victory sting for it and it felt wrong over a skin on the floor. A rat dying is a
  smaller hit and a squeak, not the grave blow and a body falling. Doors are a bit under what
  the map says. Boards or stone is decided by the colour a block's painted and the name of the
  kit piece, not by anything the cell says about it. On the credits, Kenney and Little Robot
  have a page each and the licence link is on Little Robot's page. Nobody's named for the
  music because the old credits never named anybody either. If it wants a line, give me the
  line.
  Known rough: no wind and no water lapping, the old build synthesised both and that's not
  here. The harbour's loop is six seconds long and turned up to cover for it, and it might be
  heard going round. A full taproom sounds like an empty room creaking, there's no crowd in
  it. Nobody says a word out loud anywhere. The drips and the bell come from a random side,
  not from a gutter or a tower. The ending's cards have a page-turn and whatever track the
  boathouse had, there's no piece for the ending itself. A `--talk` script puts you at a
  door or in front of somebody without walking you there, so your own steps have only been
  heard in runs made for them and in the fights.
  NEXT: the no-hands playthrough.

- Day length's in, and there's a day for it to be the length of (see The hour). The run has a
  clock, you step ashore a bit after six in the evening, and out on the Tarwalk and the East
  End the sun, the sky, the haze, the smoke and the lamps follow the hour. Dawn's pink, noon's
  blue, dusk goes red, night is a moon over the water and the door lamps. The fourth row on
  the settings page sets how fast: the old build's six lengths, real time first.
  Driven: a 30-minute day set on the title, Hesk ashore, save at 18:24, half a minute on into
  dusk, load, and it's 18:24 again. In the Gull and out and the clock's kept going. Shot at
  6, 8, 12, 16, 18, 19, 20 and 23.
  My calls, shout if any's wrong. You land a few minutes past six in the evening, because
  that's the light the quay was built in. Sunup half five, sundown half seven. Real time is
  the default like it always was, which means most people will only ever see the evening go
  to dusk. If you'd rather the default showed the day off, 2 hours is the one I'd pick.
  CONTINUE after the ending is twenty past seven the next morning. There's no clock on the
  glass and nothing tells you the hour but the sky.
  Known rough: it's only the light. Nobody keeps hours, nobody goes home, no door's barred
  after dark (that's the sim's clock, and baselines). No stars. No lit windows, the kit's
  windows are painted on. Indoors doesn't change -- the Gull's windows have afternoon in them
  at midnight. No waiting or sleeping, so the only way to see noon is to leave it running or
  shorten the day.

- The title, who steps ashore, the pause page, settings, save and load are in (`game/front.gd`,
  `game/saves.gd`, see The front pages). Run it with nothing and you get GRANADAD over the
  quay, pick Hesk or make somebody, and the dark lifts on the west pier with the place's name
  in the corner. Esc anywhere you're walking free is the pause page. Five save slots and one
  the game keeps at every door.
  Driven no-hands four ways. Title, Hesk, the boatman, into the Gull, Venn, music to 0, save,
  out the door, load it back from the street, casebook still has its three leads, back to the
  title, Continue. The Old Stone: three knife men down, one knife taken, up the stair, save,
  back down, load -- 60 of 100 health, the knife in your hand, stood where you saved. The
  Mission: Father Maell's lesson, a cast, save, out, load, and the link's still cooling with
  28 seconds left on it. And somebody made from scratch (Ysolde, Rema, mudlark), ashore, saved.
  My calls, shout if any's wrong. Hesk is the only quick start. Devin's bio in the raws says
  things about him I didn't want on a title screen, so he's not offered. The pages are in
  sentence case like the ending's cards, not the old build's capitals. "Trade" is what the
  page calls a calling. The old title's WAIT and CONTROLS rows are gone: there's no clock to
  wait on, and Keys is a list, you can't rebind. The title looks at the Tarwalk from the boat.
  NEW GAME at the end of the credits now goes to the title, turned to who steps ashore.
  Coming through a door doesn't save if you're being chased. Going down in a fight still does
  what it did (you come round where you fell), it doesn't offer you a save.
  Also fixed on the way: coming back into a cell where you'd taken a dead man's knife threw
  an engine error every time. Harmless, but it's gone.
  Known rough: nothing on the title moves but the people and the camera, and there's no
  music under it. A save's picture has the health bars in it. The mouse works on every page
  but no drive can click, so that's only been tried by hand... which is to say not yet.
  Typing a name takes letters, space, apostrophe and hyphen, 14 at most.

- The way out and the ending are in. Merle's lift floor comes up in his boathouse
  (`cells/boathouse.py`): a tarred shed on piles off the seawall by the Weighhouse, his boat in
  the slip, the water gate stood open on the evening, his lamp still lit over the hole. You get
  a few seconds stood in it, then the light goes and the ward says what came of it: seven
  cards, four pages of credits, CONTINUE IN THE DISTRICT or NEW GAME (`game/ending.gd`, see The
  ending). Continue puts you back in the boathouse the morning after -- lamp out, casks gone,
  the floor nailed down under two new battens -- and the street door lets you out onto the
  Tarwalk, where the shed now stands (K20, between the gantry and the east pier). Before the
  ending that door says it's barred. New game goes back to the title, turned to who steps
  ashore.
  Driven no-hands from the Parlour's door both ways: the fight, the cudgel, the ring, up
  through the floor, every card and page, then CONTINUE and out the street door and back in.
  And again with NEW GAME and a try of the barred door.
  Also: whatever's in your hand hangs at your side now when nobody's up and after you. Merle's
  cudgel was stood up in the middle of the view the whole way home.
  My calls, shout if any's wrong. The cards are the old build's words set in sentence case.
  Card 7 is always the "nobody" one, this build has no legend to pick another by. The credits
  are four pages that are true of THIS build (you; Synty and Malbers; Godot; the thanks). The
  old Kenney / ArtsyStack / Piloto / Little Robot pages are out because none of that's in here
  yet, they come back with the sound. Godot's full licence text wants a screen of its own
  before anything ships. "Monastery" on the priest's card is the old card's word. The
  boathouse sits just west of the east pier, across the Tarwalk from the Weighhouse. "Barred
  on the inside" and the two things you can read in there after (his slate, the nailed floor)
  are my words.
  Known rough: the cards have no sound and nothing behind them but black. You can't go back
  down the hole, and the few seconds before the cards won't let you use a door. The shed's
  street face is in shade most of the day and reads very dark.
- The Tide-Run's in (`cells/tide_run.py`, room 9), through the Parlour's west door once he's
  settled. A dry brick culvert going west, a lay-by where the crew stack what's going up, and
  the footing of the seawall at the end of it: a barred tide-arch with the evening in it, a
  stair up to a landing, and over the landing the boards of Merle's boathouse floor with light
  between them. Three rats have a spilled cask of meal in the lay-by. Merle's at the foot of
  the stair with an oak cudgel. He says the raws' line and then it's him or you, by the sim's
  numbers (40, and THE ANSWER opens him like it opens anybody). When he drops, the cudgel's by
  him and so is the ring: small, warm, lit enough to find. E on it and it's in your pocket and
  the glass reads you its name and what it is. It doesn't DO anything yet, that's item 5.
  Walked no-hands from the Parlour's door: three rats, Merle, the cudgel, the ring. 76 of 100
  left.
  New for it: bodies with no rig (see People, the rats), a held piece cut to size
  (`looks_scale`), things that go in a pocket instead of the hand, and the drive finds its way
  round corners to whoever's next and walks up to what it's told to `take`.
  My calls, shout if any's wrong. The sim keeps its three rats in the Junction and the Old
  Stone, and the draft says the Tide-Run is "rats -- the breather", so that's where I put all
  three and the earlier rooms have none. The rats are seven plain shapes, the kit hasn't got
  one. Merle's hero preset 38 in the drab skin. His cudgel's the kit's torch stick cut down to
  a club, because the kit's only maces are spiked steel and the raws say oak. The ring's a
  brass-coloured band with a bit of glow, I don't know what chromatis looks like. The run's
  about forty metres where the draft has eighty-five tiles. NOT YET (the raws' line for trying
  the lift with the Thin Fellow still up) can't happen down here, the only way in is past him.
  Known rough: a rat dies by falling on its side. Nothing makes a sound. The stair's a ramp
  with treads laid on it.
- The Parlour's in (`cells/parlour.py`, room 8), through the Hanging Hall's door, and the case
  can be closed. The Thin Fellow's sat at a laid table under a hung lamp with the way on behind
  him. He talks first, gets up, and fights the way the sim fights him: his guard, the answer,
  the guard breaking, down to 1 and no further. Gabri's ember comes in through the bars at the
  grate on your way under and it's what ends it -- see Steel. Then the raws' own ending: he
  sheds the skin (it's Tam Sedge's, and you can read it), something low and black with a coal
  still lit on it goes out by the gap in the south wall and leaves a wet smear, his sleeve-knife
  is on the boards to take, the casebook says Closed., and the west door stops being watched.
  Leave and come back and it's all still lying there.
  The glue's abi 5 (eleven more of the dungeon's numbers), so build the dll again.
  Walked no-hands from the east gate: Cobb, the grate, the Hold, the grate again, in, both of
  Gabri's lines on the glass, down the stair, through the Old Stone and the hall, into the
  Parlour, the fight, the skin, the book. Won with 74 of 100 left, 240 average, 239 at the 1%
  low, nothing under 60. Also walked on its own with the ember opened too soon, and out the
  door and back in after.
  My calls, shout if any's wrong. He speaks when you get close and takes two and a half
  seconds before he moves, where the old build had a confront key. Gabri isn't stood at the
  grate -- him handing it over is two lines on the glass once you're through. Those two lines
  and the lines the fight puts up (HE TAKES IT ON THE BLADE and the rest) are the sim's, copied
  by hand into `east_end.py` and `steel.gd`, so change one and change the other. He's hero
  preset 85 with the armour taken off. The words on the skin are mine. The skin is his own
  body pressed flat and the thing that leaves is a black shape, both stand-ins. The knife lies
  there to pick up, it doesn't jump to your hand. The casebook's last word is "Closed." and the
  raws' close line. And the room: tall old stone with boards and a rug put down in it.
  Known rough: he slides out of his chair, he doesn't stand up. The ember's nothing in your
  hand, just a line over the bars, and opening it is a flash on the glass. The thing that
  leaves is a blob. The room's very orange.
- The Hanging Hall's in (`cells/hanging_hall.py`, room 7 of the dungeon draft), through the Old
  Stone's west door. Twelve of the ward's missing on chains between the pillars, two glowstones,
  and round the turn Foreman Dray's night-watchman with the tally-board still on his belt. Past
  him is a door with lamplight under it. They turn in the draught.
  Bring the lantern wisp and the ones it finds turn to you, and go on turning to you -- see
  Things that hang.
  My calls, shout if any's wrong. The hung don't fight (three do now -- see Where it's at). The draft has them down as "the worse",
  but the sim's Outfall has four kinds of foe and the hung aren't one, so down here all they do
  is look at you. A fight means a new foe kind in the sim, and that's yours to say. They're
  grown men and women, the draft's "unreported missing", not the novel's children. All twelve
  are the one kit body turned, sized and leaned differently, because it's the only one of the
  three that hangs. And glowstones burn RED now, here and in the Old Stone. I'd built the Old
  Stone's cold blue and the novel says red ("their eerie red light"). There's a breath of cold
  fill under it so the dark isn't one flat colour.
  `--talk` grew a `rate` leg so a stretch of a talked drive gets timed like a `--drive` does.
  Walked no-hands from the Mission: lesson off Maell, street, east end, the Hold, the grate, the
  tallies, down the stair, the wisp lit, the three sleeve-knives put down, west into the hall.
  Nine of the twelve turned to the wisp on the way through, both clues read, the Parlour door
  said its line and stayed shut, and the door back put me in the Old Stone facing the right way.
  The hall holds 240 average, 183 at the 1% low, nothing under 60.
  That walk turned up two things, both fixed. The sleeve-knives were back on their feet when I
  came back through the Old Stone -- now who you put down stays down, where they fell, with what
  they dropped still by them, for as long as the game's running (it isn't saved yet). And every
  clue and every conversation cost a tenth of a second the moment it opened, because each cell
  made the face new and had every letter to draw again. There's one face for the whole run now,
  drawn at load. `rate` also stopped counting the frames a `--snap` picture is saved in.
  Known rough: the kit body is a skeleton in clothes, so "cut four and one" is the casebook
  telling you -- there's nothing on him to see. They turn and they don't make a sound. Without
  the wisp nothing in the hall moves more than the draught, and nothing tells you that's what
  you're missing.
- Craftings are in. C casts, X turns, Father Maell teaches -- see Craftings. All the numbers are
  the sim's: the glue grew seven functions (abi 4, so build the dll again) and `sim_check.gd`
  checks them. This was on the list as "the Flame as a cast" and that was wrong. Maell's own
  lesson line says a crafting isn't the Flame, so it's craftings everywhere now. The Flame's own
  beat down there is Gabri's ember -- the shuttered lantern he puts in your hand at the grate,
  opened in the Thin Fellow's face (`dungeon.hpp`, F2: the MC has no Flame of their own). That's
  the Parlour's job.
  My calls, shout if any's wrong. No Mission rank needed for a lesson (the sim wants Disciple;
  nobody's got standings here yet). He only teaches the three this build can carry. Linkcraft's
  stuck at 0, no skill gain. The lesson reuses the `teaching.*` rows, paired up so "This one
  first" is lesson one, and the disciple's lamp and oath rows are left alone -- they're written
  for a recruit. Sting only lands on somebody already in the fight (in the sim, stinging a
  bystander is assault, and there's no law down here yet). The lines on the glass are the sim's
  with the dashes taken out. And the big one: a link cools for MINUTES. That's the raws and the
  old build's clock and I've left it, but in a ten-second knife fight it means one cast. If
  that's not the game, it's a number in `spells.json` or a dial on the clock, not a rewrite.
  Known rough, craftings: the wisp is a plain shadowed light and a dot, no hand, no sound. No
  first-person arm doing anything on a cast. Steady the hand barely matters till agility's wired
  to more than the pool. Nothing tells you a hold's about to run out except the light dimming.
- It holds 60 everywhere it's been walked, and the street dip that's been on the list since the
  first cell is gone. The Outfall walk came in at 1% low 51 and I had it down as the drawing
  (1283 blocks, every lamp's shadow). Wrong. Made the drive say where a slow frame's time goes
  and it was the world's step, 20 ms of it, with the drawing at 2: the walker was scraping two
  casks, and a kit cask is 1,500 triangles to walk into. `--weigh` then said the Tarwalk is
  2.3 million triangles of it, cobbles and all, which is the old pier-and-plaza dip too. So the
  project's on Jolt now (one line in `project.godot`). Same walks, before and after:

      the Outfall, grate to camp       232 average, 1% low 51, 14 under 60   ->  240, 238, none
      the Cut three times over         stuck on a cask at 5 fps              ->  240, 239, none
      plaza and foot of the Rise x3    156 average, 1% low 50, 10 under 60   ->  199, 132, none
      Mission door to the Hold's back  (not run before)                      ->  237, 175, none

  Everything that drives itself still does on Jolt: the long street drive, the Outfall chain,
  the Mission, the Weighhouse, the Gull, and the fight ends on the same step with the same
  health and wind as it did (931, 38 of 100, 146 of 160). The Tarwalk bakes to the same sim map
  square for square; the east end comes out 5 squares short of 15,002 at the edges and the sim
  still agrees with every step on it. A cell's blocks are also drawn as one batch now (two draws
  where the Outfall had 1283) -- didn't turn out to be the problem, frames are the same to the
  pixel in the Outfall, kept it because it's less to draw.
- Known rough, from that: the old `--spawn=arrival --drive=saltgate.foot,...` line never walked
  the quay. It ran off the pier head, through the side of the rowboat and into the sea, and the
  fall-rescue dropped it back on the plaza. On Jolt the boat holds you. Not tried by hand, but
  the pier's about 0.86 m up from in there and a jump's about 0.76, so that boat may be a hole
  to get stuck in till there's swimming. The kit pieces are still far heavier to walk into than
  they need be; Jolt doesn't care, but a barrel wants to be a barrel-shaped lump if that ever
  matters again.

- The Outfall's in and the slice is one piece. `cells/outfall.py` is rooms 1-5 of the dungeon
  draft (the Grate Arm, the Junction, the Cut, Under the Hold, the Holdout). Read the grate and
  it's a dead end; find the man hung in the Hold; come back, lean on it, it gives, and E takes you
  in. Five things to read down there, the two oil-runners and the man behind the barricade to
  talk to (three voices -- one counts, one can't stop, one says it twice), the cut stair down into
  the Old Stone and back up, and out by the grate again. No-hands, the lot, from
  `--scene=res://licensed/scenes/east_end.json --spawn=gate`:

      "--talk=cobb:kennel-row,drowned-hold;read:grate;tolley:drowned-hold;door:hold;read:hung;door:out;read:grate;door:outfall;see:in;read:drag;read:tallies;old_oil_runner:the-bloodletter,mission-body,the-outfall;young_oil_runner:mission-body,the-bloodletter;read:hoops;read:beds;man_behind_the_barricade:mission-body,the-bloodletter,drowned-hold;read:beds6;door:down;see:below;door:up;see:back;door:grate;see:out"

  The walk for the frame rate is
  `--scene=res://licensed/scenes/outfall.json --spawn=grate --drive=arm,junction,cut,cut.door,passage,passage.north,under.hold,passage.north,passage.south,holdout,holdout.east,camp`.
  (What was NEXT here, the cast, is done -- top of the list.)
- Known rough, the Outfall: the arm's brick is banded blocks and reads a bit like boarding up close.
  Coming back up the stair you land facing the wall. No rats and no crossbow on the holdout (no
  models for either). The second crate going up Saltgate Rise doesn't open anything in the book
  yet -- it's where the case goes next and there's no lead for it.
- My calls in the Outfall, shout if any's wrong. Both crate-beds under the breach are bare (the
  old stage had a full one and an empty one): the near crate went up the hoist and is the one on
  the Hold's floor, the far one was dragged to the door. "Most took the burn" is a strip of
  stiff linen by four of the six beds; one bed's made up square (the stevedore's) and one's been
  slept in with no strip, so the holdout never took it and that's why he's behind a barricade.
  He says there was scratching in the second crate (the gazetteer has the cache crate scratched
  from the inside). The young runner has seen "a thin one" going about with the crew (Jek's thin
  fellow). The chalk doesn't say what it's counting. The casks have a maker's mark and the page
  doesn't name Stave -- clue_d3 does, but nothing up top has shown you his mark yet. Room 5's
  door is two tiles north of the plan, the barricade runs to the west wall and you talk across
  it or walk round the east end, the stair goes down westward, and the arm's 7 m longer than the
  plan so the bars are a way off when you come in. Nobody down there has a name. Faces are hero
  presets 102, 52 and 72.

- You can fight. Left mouse, right mouse, two bars, and every number in it is the sim's (see
  Steel). The first room for it is the Old Stone (`cells/old_stone.py`, room 6 of the dungeon
  draft) with the sim's own three sleeve-knives stood where the sim stands them. Run no-hands
  from the stair: bare fists put the first one down, his knife comes off the floor, the other two
  go down to it hard (38 of 100 health left), and hands-down two of them put you down in eight
  seconds and the plate says who and with what. Holds 60 with room (239 average, 1% low 193,
  nothing under 60). The street's talk drive and the frame-rate walk are where they were.
- Known rough, the fight: there's no arm, what you carry floats at the bottom right and bare
  fists show nothing at all. A man swinging leans right into the camera. No crouch yet, so
  there's no creeping up on the two at the stone -- they hear you at two squares whatever you do.
  Sight and hearing are measured straight-line in metres, the sim counts squares. The wrist clue
  (one scar, two, none has five) is only in what they're called so far, nothing to read off a
  downed man. You start bare-handed. Bodies stay where they fall and nothing but the weapon
  comes off them. The catalog hasn't measured the weapons (`c.size()` says zero for them till
  `kit_catalog.gd` is run again).

- The sim is in. The C++ sim builds as a Godot extension (one command, see "The sim underneath"),
  loads when it's there, takes the map the street writes out, and its own path finder walks the
  four beats on the Tarwalk. Proof it's the same ground: on all seven cells the sim stands on
  exactly the squares the bake says, and every step out of every square, put to the sim's own
  rule, gets the answer the bake expected (Tarwalk 62672 steps, east end 120016, none
  different). The frame-rate walk hasn't moved (230 average, 1% low 142, nothing under 60).
  No sim built? Same game, the script's finder walks them. The map's kept beside the cell now
  so it isn't baked every load. That's the ground and the walking rules only -- no sim people,
  no clock yet.
- Looking at the Gull's overlay turned up that the bake had benches, tables and the bar top
  down as floor. Two causes, both fixed: a 0.45 m bench passed for a stair (a climb is read
  stride by stride now, see People), and anybody sat down seeded the map onto the furniture
  under them (a seed takes the floor at its own height first). So the note below about the
  Gull's counter being too tight was wrong -- `gull.counter` is joined. What IS true in there:
  Venn's aisle behind the bar is narrower than a square, and the report says so now.
- The street now writes itself out as a map the sim can stand on. `--sim-map` (see Checking)
  turns the cell's own collision into the sim's squares and levels -- floor, ramp, wall, open --
  and proves it: every move the sim's step rule would allow is put to the collision, and it
  doesn't stop till none are refused. Tarwalk: 7837 floors on 10 levels, 52 ramps, 35 squares
  given up for fences and edges the sim can't express, every named place still joined. The
  overlay draws it over the ground. `c.bounds(...)` is new in the cell file: where the street stops.
  The walk grid's neighbours are in the sim's order now (they weren't, the note below said they
  were). All seven cells bake clean. (It said the Gull's counter was cut off. It wasn't, see above.)
- People walk. Four on the Tarwalk have a beat: a watchman from the west bar to the foot of the
  Rise and back, another off the post down the Rise and up again, a dockhand between the east
  pier and the Weighhouse, the carter's man over to the Gull's plaza. One `beat=[...]` on a
  `c.person` line is all it takes (see People). The ways are found on `game/walk_grid.gd`, which
  is the cell in the sim's own 0.9 m squares with the sim's neighbour order and corner rule --
  so when the sim comes in underneath it's standing on the same squares. The whole street reads
  in about 55 ms at load (1173 squares). They stop for you: speak to one, face one from talking
  distance, or stand in their road, and they wait. Frame rate is the same with them or without
  (the README's Rise walk: 0 frames under 60, 1% low ~185, both ways). Check it with
  `--spawn=weighhouse.door --walk-log "--talk=see:a;see:b;see:c;see:d;see:e;see:f;dockhand?;dockhand:the-bloodletter;see:after"`.
  A drive leg like `dockhand?` now means the nearest one answering to it, not the first in the
  file. Calls wanting a yes/no: who walks and where; that they stand for as long as you're
  facing them; the pace.
- Brann's has an inside: `cells/branns.py`, and a front on Ropewynd -- second door east of the
  Rise on the upper side, a lamp on the sign, a cask and cable by the step. One long low room.
  Cordage down the west wall, biscuit and sacks east, lanterns for sale on a rail, the counter
  across the back with the shelves and the nest of drawers behind it and the oil racked in the
  far corner with sand either end. Both books are open on the counter when you walk in, turned
  to face you -- the gazetteer has a shopkeeper's deference as open books and the gray ledger
  coming out only for him, so it's already out. The calf one has every line named. The gray
  one does too until nine weeks back, then the last column goes white, a line or two a week on
  the first page and most of the facing one. Looking at the gray book is what reads the lead
  (`book.see`, new found and detail). The oil rack reads too: the slate on the counter has
  three rows and there's five casks. Brann has a greeting and three rows of his own
  (gray-ledger rewritten, drowned-hold and wrackhouse-salvage new) -- he reckons everything
  out loud and he doesn't have a name to give, on purpose. His two hands keep well away from
  the counter and say so.
  New in the talk code: a greeting can be keyed by what the scene calls somebody (`call`:
  "Counter-hand") and that row can carry `says`, their own answers by topic, ahead of their
  trade's. That's the fix for people indoors talking like they're on the street. Only Brann's
  hands use it so far. Drive:
  `--spawn=ropewynd.crossing "--talk=door:branns;see:shop;brann?;read:gray;brann:gray-ledger,drowned-hold;read:oil;counter_hand?;counter_hand:gray-ledger,drowned-hold;book:branns-grayledger,drowned-hold;door:street;see:back"`
  Calls I made that want a yes or a no: the gray book already lying out when you come in; the
  second drawer stood open and the only one with a lock; nobody else in the shop; silver as
  the thing that marks those lines out (nothing else in the book is paid in it); Brann's read
  that the buyers quit buying biscuit and cordage when the oil started ("men who mean to sail
  buy biscuit"); Brann knowing no name at all; the Hold as a house he's sold to and never been
  in; the slate and the two casks with no row; the plate of biscuit for the free samples;
  which lot on Ropewynd it is; the hero rig he wears.
- The berth ledger on Crell's desk is a thing you read now, and reading it is what reads the
  Weighhouse. The pages are ruled and written up line by line -- hour, keel, nights, tariff, the
  clerk's tick -- with the coaster's manifest line ruled through in red and initialed, and one
  on the facing page struck the proper way, with where it was carried written in the last
  column. On hers that column's empty. Crell still gives it up a question at a time if you'd
  rather ask, but asking doesn't read the lead any more; once he's said his piece the mark
  comes off him and sits on the book. The lead has `book.see` words and a new note (found and
  detail). Drive line is the first one in "Doors". Also fixed in the no-hands drive: stood
  close to where it was going next, its ray down to find the floor found the top of the
  player's own head and stood them up there, so the look came down too steep and missed.
  When a read misses now the drive says what the look landed on.
  Calls I made that want a yes or a no: what the page shows (the stroke running on across the
  tick, so you can see it was struck after inspection; the second struck line on the facing
  page as the one done properly; the initialing hand writing nothing further down).
- The Gull has an inside: `cells/gilded_gull.py`. The porch door on the Tarwalk opens and Venn
  has gone in behind his counter. One long taproom: oak to the rail and plaster over it, a
  hearth on the east wall with two masters arguing over a chart in front of it, factors, a
  tapster, a potboy, casks and bottles behind the counter, and blades hung on pegs by the door
  (Venn's own line -- no steel drawn under this roof). The west wall is the charts. Three of
  them, drawn line by line, and the middle one is the harbour: the Long Quay and its three
  berths, the four piers with the last struck through in red, the Strand, the seawall running
  out to a small black arch with no depth written by it. Two things to read -- that chart, and
  the corner table (three nights of cup rings, a candle nobody's changed, the seat a man takes
  who wants to see the door first). Both hand you the Harbormaster's book. Venn has a new
  greeting from behind the counter (the old one said what you were wearing, and "monastery"),
  his coaster line points at the table, and the two old job lines about the Gull are redone
  (rows marked "the Gull taproom"). The whole visit with no hands:

      --scene=res://licensed/scenes/tarwalk_gull.json --spawn=arrival "--talk=door:gull;venn?;venn:gilded-gull,the-bloodletter,weighhouse-ledger;read:corner;read:chart;book:weighhouse-ledger;door:street"

  Runs clean, linter clean, sim dialogue and casebook tests green (157 of 157).
  Calls I made in there that want a yes or a no: the room (hearth east, charts west, counter
  across the back, the corner table in the south-west). What's on the harbour chart -- it's
  the gazetteer's waterfront west to east and nothing else, but the black arch with no
  sounding is mine. The corner table read: the rings, the candle, the worn seat. The pegs by
  the door. The penny Venn lost to a carter.
- The trail has an end you walk into: `cells/drowned_hold.py`. The Hold's back door opens. First
  the dry corner -- stone floor, a bed somebody squared off this morning and a candle, and from
  the pillow you're looking straight at the foot of the inner doors. Step into the inner
  doorway and the main floor is in front of you: a man hung by one ankle from the hoist, under
  the hole in the roof and over the place where the floor has gone through into the
  undercellar. The smugglers' camp is under the cart doors with the lamp still burning, and the
  long crate lies in its own shaft of light with the lid levered off. Four things to read (the
  corner, the camp, the crate, the man), and the man is what reads the Drowned Hold. The light
  is the cold day down through the roof against the camp lamp and the low sun in the cracks of
  the cart doors. The hole is a real hole -- there's a kerb you can't see, so you can stand on
  the edge. Then the casebook turns the Outfall around (see "The casebook") and the grate reads
  differently the second time. That's the sawn bars, which is the way down. Drive line is the
  last one in "Things you read"; it runs clean, linter clean, sim dialogue and casebook tests
  green (157 of 157).
  Calls I made in there that want a yes or a no: the layout (the dry corner as a walled-off
  room behind the main floor, the camp at the cart-door end, the hoist right over the hole).
  The camp lamp still burning with the wick trimmed, so somebody still comes. The man on the
  hoist cut the way the stevedore was cut, and bled the same -- the old note only says "a
  second body, hung by the feet". He's never named. The hacksaw's rust being the wet orange
  kind you get off iron standing in salt water, which is what points it at the grate. The
  second look at the grate (`reopenSee`) is new words of mine on top of the old note.
- The case plays east now, all the way to the Hold's back door. Grieve, Harl, Dagny, Cobb, Jek
  and Tolley have new lines (25 rows marked "the east end rewrite", plus a greeting each) and
  they're meant to sound like six different people: Grieve talks like a man reading his own
  day-book aloud, Harl in measures, Dagny in prices, Cobb goes round twice before he gets there,
  Jek in bursts, Tolley watches your face. Grieve is where the crown-and-Flame thing shows --
  he opens the Bond because the law says he must, and he writes down the hour you came because
  the book goes up the hill. Nobody says it outright. Three new things to read: the planking
  Harl took out of the coaster's hold (that's what reads Harl's Yard now), the Outfall grate
  with its own words, and the Hold's nailed cart doors. Drive line is in "Things you read".
  Linter clean, sim dialogue and casebook tests green.
  Calls I made in those lines that want a yes or a no: the coaster SAILED (Crell says so), so
  what's left to look at in Harl's Yard is her old hold planking stacked on the shingle, not
  the ship (the gazetteer has it both ways). One long crate strapped in iron, carried up the
  Gullet by cart. Dagny's buy off the dead man is a hauler's ring, brass over tin, three
  pennies. Things have been turning up on the shingle by the grate that never came in on a
  tide (that's the hint the grate isn't what it looks). Jek's thin fellow goes in by a split in
  the cart doors. Cobb will draw you what's under the Hold but won't go in. Cobb and Tolley got
  recast as plain bearded men (the presets they had were a woman's build, and Tolley's had
  elf ears).
- The east end is a place now: `cells/east_end.py`, "The Strand". Walk out the Tarwalk's east
  gate and it's there (and walk back). On the quay: the King's Bond behind its own wall with
  the gate barred and padlocked, the Wrackhouse with its hook rail and sorting board, Kennel
  Row. Wormwood Pier with the planks gone. Down the slip: the Beaching Strand, Harl's Yard with
  a hull on the blocks, Tarry Jek's upturned boat, and the Outfall grate in the foot of the
  seawall (a thing you read). Up the ramp: the Gullet, half of it boarded, and the Drowned Hold
  at the end of it with the cart doors nailed and a light under them. Grieve, Dagny, Cobb, Harl,
  Jek and Tolley are all standing where the case wants them. Both walks in "Checking a cell"
  run clean, 1% low well over 60.
  A lot of this layout is a guess and wants a yes or a no: Harl's Yard down on the strand at
  the foot of the slip; the ground rising east so the Gullet sits a storey up and the Hold
  stands right over the Outfall; the order Bond -> Wrackhouse -> Kennel Row along the quay;
  crown colours as red and gold (the Bond's banners, Grieve in red and black); Tolley hanging
  about the Hold's back door; calling the cell "The Strand".
- The Drowned-Name Wall is on the seawall across the quay from the Mission: a tide stair down to
  a landing, the niche, the candle stubs, and two names cut fresh among the old ones. It's a
  thing you read, and it's what the flagstones lead points at. The player climbs steps now
  (anything up to about a foot, with the eye following a moment behind), so stairs can be built as
  stairs and not as ramps.
- The Mission of the Flame is in. It stands at the east end of the Tarwalk front with its
  lantern turret (that spot is a guess off the lines that put it "at the waterline" -- say so if
  it belongs somewhere else). Inside: the hall, the bunks, the pot, Father Maell, Onna, and the
  dead man in the back room. The body and the black on the flagstones are things you read by
  standing at them, and that's what reads those two leads now. Maell's and Onna's lines and the
  two casebook notes are rewritten (rows marked "the Mission rewrite"). The drive line in
  "Things you read" plays the whole visit with no hands. Linter clean, sim dialogue and casebook
  tests green.
- Doors work and there's a first room behind one: the Weighhouse. Crell has moved inside to
  his desk, the berth ledger is open on it with the line struck, and one clerk's desk hasn't
  been sat at. The whole first beat plays through doors now (boatman -> the Weighhouse door ->
  Crell -> back out) and the drive line in "Doors" above runs it with no hands.
- You can talk. Everybody in the Tarwalk answers, and the opening of the case plays as talk:
  the boatman and the eel-sellers point you at the sergeant and the Mission, Venn gives you the
  grain coaster and sends you to the Harbormaster's book, Crell gives up the ledger and the
  struck line one question at a time, Vess hands you the dead man with both hands. Those lines
  are rewritten (rows marked "the Tarwalk opening rewrite"); everything else in the raws is
  still the old pass and wants the same treatment. Linter clean, sim dialogue tests green.
- The Tarwalk cell is walkable and has 21 people standing in it on idle clips: the watch,
  stallholders, dockhands (Venn's inside the Gull now). Four of them walk now, see the top.
- There's a casebook (J) and it fills up as people tell you things. Leads open when you hear of
  them, the Weighhouse reads when you look at the ledger on Crell's desk, and that opens Harl's
  Yard, the King's Bond and Brann's. The amber mark sits over whoever holds an
  open lead.
- NEXT, in this order: the sim's own people and clock on this ground, so the street keeps its
  own hours instead of four beats written in the cell file (that's a map the sim's never had, so
  its baselines are a decision before it's a job); then steel and the Outfall.
- Known rough, the sim's map: furniture is still ground if you can get onto it a step at a
  time. The Gull's hearth has a 0.17 m base, the bench beside it is 0.29 over that and the
  masters' table 0.29 over the bench, so those few squares bake as floor with two ramps up to
  them. Wants a "not ground" mark on furniture in the cell file. And Venn has no square (above).
- Known rough, walking: they don't step round each other or round you -- one waits if you're in
  front of him, two whose roads cross walk through each other. A long walk over open ground is a
  dogleg, not a straight line (no string-pulling yet). Nobody inside a building walks. (The
  17-30 ms frames between the pier, the plaza and the foot of the Rise were the collision, and
  went with the move to Jolt -- see the top of this list.) Sending the drive back to `arrival`
  as a leg leaves you stood 27 m up in the air over it: that's the fall-rescue, the line goes
  over the water.
- Known rough: the Gull is firelight-orange everywhere the windows don't reach, and the people
  sat in it are on forms because the sit clip leans back further than a chair lets them. A
  master or a factor in there answers with the same trade lines as one on the street ("bad for
  the stalls") -- `call` rows fix that now, they just aren't written for the Gull yet. Venn's
  rig reads armoured, and so do Brann's and both his hands' (a chandler in pauldrons). Nothing in the kit is a cloth, so the dead man lies on his sheet and not under
  it. The man on the hoist is the kit's one clothed corpse -- skull-faced, in a purple tunic,
  arms out stiff -- so he reads as hung and not as cut or white. The shape in the crate's straw
  is a plain dark patch. The corner note runs a step behind in a fast no-hands drive (it's
  still showing the last lead when the next thing is read). The corner note is hard to read over a bright wall. The talk panel's typeface is whatever old-style serif Windows has, it needs a
  face we can ship. Anything you've heard of shows on everybody's list and most people only
  have a brush-off for most of it. Realms and dwarf characters are missing hair, hoods and beards (those are loose
  meshes hung off bones in Unity, the indexer doesn't carry them yet). The hero kit wears one
  ready-made colour atlas instead of the pack's recolour shader. Two idle clips (scratch, kick)
  don't bake because their files import as a skeleton, not a node tree. The Watch has no spears
  (nothing hangs off a hand yet). No dogs, cages or bells in the kits, so Kennel Row's cages and
  the Wrackhouse bell are plain blocks. Harl's hull is a rowboat stretched big and looks it. Everybody's face paint and stubble comes
out blue (that's the one ready-made atlas again).
- Not decided: the sim baselines for a Godot-authored map (they only move on a yes).
- Not decided, the fight: whether you start with something in your hand or take the first knife
  off a man like now. What a put-down costs (now: nothing, you're stood back at the door). The
  Old Stone's look and layout. Calling the knife-men "A one-scar knife" / "A two-scar knife" on
  sight, which is the sim's own name for them. "The Outfall" as the line over the room's name.

