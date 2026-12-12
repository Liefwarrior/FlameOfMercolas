# godot/ -- the new front end

Granadad is moving off the hand-built renderer and onto Godot 4. The sim stays C++ and gets
wired in underneath. This folder is the Godot project.

The world gets built here first, for looks. Then the sim comes in underneath and runs on
whatever ground the cell ended up with -- not the other way round.

## Run it

Godot 4.8. Point it at this folder:

    godot --path godot -- --scene=res://licensed/scenes/tarwalk_gull.json  walk the first real cell
    godot --path godot                                                     walk Synty's Knights town
    godot --path godot -- --mood=noon                                      noon | gold | dusk | cave
    godot --path godot -- --look=toon                                      banded light

WASD, mouse, Shift to run, Space to jump, F11 fullscreen, Esc lets go of the mouse (Esc again quits).
E talks to whoever you're looking at, goes through a door, or reads a thing. J is the casebook.

## Cells

A cell is one Morrowind-style chunk of Granadad. It's a Python file in `cells/` that places kit
pieces by name -- so the file in git is only names and numbers, no art.

    python godot/cells/tarwalk_gull.py        writes godot/licensed/scenes/tarwalk_gull.json

`tools/cellkit.py` is what a cell is written with: `put` a piece, `box` and `ramp` for ground,
`lamp`, `smoke`, `camera`, and `place` for the named spots the sim will be told about (doors,
gates, pier heads, where you come ashore).

Before the first cell, once per machine:

    python godot/tools/kit_index.py <Unity>/Assets/Synty godot/licensed/kit/index.json --stage godot/licensed/synty "^SM_"
    godot --headless --path godot --import
    godot --headless --path godot --script res://tools/kit_catalog.gd

That indexes every prefab in the packs, copies the models in, and measures them. When you don't
know what a piece looks like, `tools/kit_sheet.py` lays a pile of them out with labels.

First cell is `tarwalk_gull`: the Tarwalk at the foot of Saltgate Rise -- the Gilded Gull and its
plaza, the Weighhouse and the crane, the Rise up through Ropewynd to the Inner Wall gate.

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

`tools/people_sheet.py <sheet name> <name regex>...` lines a pile of them up with labels when you
need to pick by eye. `tools/rig_probe.gd` prints a rig's bones, rest pose and clip tracks.

## Talking

Walk up to somebody, look at them, press E. You get their name, what they say, and a list of
things to ask about. Amber words in an answer are new things to ask about -- click one, or pick
it off the list (W/S or the arrows, E to ask). Esc or Tab walks away.

Every line lives in `content/raws/dialogue/` -- the same files the sim reads, so there's one copy
of everything anybody says. Two things are new in there: `greetings.json` (first words, and what
they say when you come back) and `ask` on a topic (what the list calls it -- "The body at the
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
are the other camp. Nobody says so to your face. And no two people talk alike: Venn is long and
smooth, Crell answers exactly what you asked, Vess is plain and glad to be rid of it, a serf says
six words and leaves.

Play conversations with no hands (same prompt, same panel, same lines), one frame per person
into a folder:

    godot --path godot -- --scene=res://licensed/scenes/tarwalk_gull.json "--talk=venn:the-bloodletter,weighhouse-ledger;vess:the-bloodletter" --snap=C:/some/folder

Leave `--snap` off and the last conversation stays open for you. After touching the lines run
the sim's linter (any native build has it): `granadad-lint-dialogue <repo>/content`.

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
it. Crell is the test of that one -- he gives up the berth ledger and then the struck line, and
only then does the Weighhouse count as looked at. Both bends want a yes or a no when the sim
comes in. The second one switches itself off for any lead that has a thing to stand at (see
"Things you read") -- once the body is in a room, nobody can talk you past looking at it.
The end of the trail is never read by asking either. The Drowned Hold is a place you go into,
and Tolley telling you about it doesn't count as going.

Whoever is sitting on a lead you've heard of gets a small amber mark over their head until
you've read it. It's in the world, it hides behind walls, it marks the person and not the way.
When the rest of a lead is a thing or a place, the mark comes off the person as soon as they've
said everything they have on it, and stays on the thing or the door. So the mark always means
"there's more here", never "you've already had it all".

The no-hands drive knows about all of it: `vess?` walks up and looks without speaking, and a leg
called `book` opens the casebook and turns to the leads you name:

    "--talk=boatman:the-bloodletter;vess?;venn:the-bloodletter,weighhouse-ledger;book:weighhouse-ledger,the-outfall"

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
`shut="The Drowned Hold"` and looking at it at least tells you what it is (no E, it still
doesn't open). It carries its mark either way.

A cell says where it is with `c.title = ("The Docks of Granadad", "The Weighhouse", "")` and
that goes up in the corner when you walk in.

Rooms are their own cells with `c.defaults = {"mood": "room"}`: no sky, no sun, a little dust
in the air, and whatever lamps and windows the cell hangs. The shell is plain `box` blocks
(stone, plaster, timber, boards) and the kit is for dressing it. `tools/roomkit.py` has the
bits every room wants -- flagstone floors, a lit window, a hanging lantern, a candle, a plank
door in a stone frame. `cells/mission.py` is the one to copy (the Weighhouse still carries its
own copies of those).

The no-hands drive goes through doors too. `door:weighhouse` walks up to that door and uses it
(off the real prompt), `see:hall` takes a frame of wherever you're standing:

    "--talk=boatman:the-bloodletter;door:weighhouse;see:hall;crell?;crell:weighhouse-ledger,vanished-clerk;door:street;see:back"

Point `door:` at one with nothing behind it and the drive says it stays shut, takes the frame
and carries on.

Outdoor cells join at gates. Give a door `walk=True` and there's no E -- you walk through the
arch and you're in the next cell, facing the way you were going:

    c.door("east.end", 64.2, 0, -4.5, -90, to="east_end", at="gate",
           label="The Strand and the Gullet", leads=[...], wide=3.2, tall=3.8, walk=True)

A gate only takes you once you've stood clear of it, so arriving next to one doesn't bounce you
straight back. `townkit` has `gate_wall` and `tower` so both sides of a gate are the same wall.

## Things you read

Some leads aren't a person, they're a thing in a room. Walk up, the prompt names it, E and you
look at it: the camera settles on it and the box says what you see. Step back when you're done.

    c.clue("body", x, y, z, "The dead man", lead="mission-backroom", size=(2.3, 0.6, 1.1), yaw=180)
    c.clue("roll", x, y, z, "The roll of the fed", size=(0.9, 0.5, 0.7), yaw=180, see="Father Maell's roll. ...")

With a `lead`, looking is what reads that lead in the casebook, and the words come from the
lead's `book.see` in `casebook.json`. Words in `{topic|braces}` work the way they do in talk --
looking at the cuts gives you the cuts to ask about. Without a lead it's just a thing worth
reading and the words are the `see` on the clue. The yaw is the side you stand on. A thing with
an open lead on it gets the amber mark.

In the drive, `read:body` stands you in front of it and reads it off the real prompt:

    "--talk=door:mission;maell:the-bloodletter,mission-body;read:body;onna:mission-body,the-outfall;read:flagstones;book:mission-backroom,mission-flagstones;door:street"

And this one plays the case east from the street -- Crell, out the gate, everybody on the Strand
and up the Gullet, the planking, the grate, the cart doors, and the Hold's back door at the end:

    "--talk=boatman:the-bloodletter;door:weighhouse;crell:weighhouse-ledger,vanished-clerk,harls-yard,kings-bond;door:street;door:east.end;grieve:kings-bond,vanished-clerk,the-flame;harl:harls-yard,drowned-hold,wrackhouse-salvage;read:planks;dagny:wrackhouse-salvage,tarry-jek,the-outfall;jek:tarry-jek,wrackhouse-salvage,the-outfall,drowned-hold;cobb:kennel-row,drowned-hold;read:grate;tolley:drowned-hold,kennel-row;read:cartdoors;door:hold;book:drowned-hold"

## Checking a cell without playing it

    godot --path godot -- --scene=... --spawn=saltgate.foot --drive=ropewynd.crossing,saltgate.gate

`--drive` walks the player from place to place and prints when it gets there, then the frame rate
over the walk (average, 1% low, frames under 60). `--spawn` starts you at any named place.

Name a walk-through gate as a leg and the drive goes through it; everything after that is a
place in the cell on the other side. This one starts at the Mission door, goes out the east gate
and up the Gullet to the back of the Drowned Hold:

    --spawn=mission.door --drive=east.gate,east.end,tarwalk.mid,kennel.row,gullet.foot,gullet.head,hold.doors,hold.corner,hold.back

## Getting one of Synty's own scenes in

The art is licensed. It lives in `godot/licensed/` and never goes in git.

    python godot/tools/unity_scene_to_json.py <Unity>/Assets/Synty <scene.unity> godot/licensed/scenes/<name>.json --stage godot/licensed/synty
    godot --headless --path godot --import

The first line flattens the Unity scene into a placement list and copies only the models and
textures that scene uses. The second lets Godot import them.

## Shots

    godot --path godot -- --shots=C:/some/dir             one PNG per camera in the scene, then quits
    godot --path godot -- --shots=C:/some/dir --eye=x,y,z,yaw,pitch

## Where it's at

Newest first. Keep this short -- it's so anybody picking the branch up cold knows where to start.

- The case plays east now, all the way to the Hold's back door. Grieve, Harl, Dagny, Cobb, Jek
  and Tolley have new lines (25 rows marked "the east end rewrite", plus a greeting each) and
  they're meant to sound like six different people: Grieve talks like a man reading his own
  day-book aloud, Harl in measures, Dagny in prices, Cobb goes round twice before he gets there,
  Jek in bursts, Tolley watches your face. Grieve is where the crown-and-Flame thing shows --
  he opens the Bond because the law says he must, and he writes down the hour you came because
  the book goes up the hill. Nobody says it outright. Three new things to read: the planking
  Harl took out of the coaster's hold (that's what reads Harl's Yard now), the Outfall grate
  with its own words, and the Hold's nailed cart doors. The Hold's back door carries the mark
  and its name and doesn't open -- there's no inside yet. Drive line is in "Things you read".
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
- The Tarwalk cell is walkable and has 21 people standing in it on idle clips: the watch, Venn at
  the Gull, stallholders, dockhands. Nobody walks yet.
- There's a casebook (J) and it fills up as people tell you things. Leads open when you hear of
  them, the Weighhouse reads once Crell has given up both the ledger and the struck line, and
  that opens Harl's Yard, the King's Bond and Brann's. The amber mark sits over whoever holds an
  open lead.
- NEXT, in this order: the inside of the Drowned Hold (the dry corner, the inner doors, the
  main floor, what's hanging there, the hole in the floor) so the trail has an end you walk
  into; the casebook reopening a cold lead (the Outfall grate is worth a second look once
  you've seen the Hold); the Gull's taproom (Venn goes inside); the ledger on Crell's desk as a
  thing you read; then the sim underneath
  (walk grid baked off the cell, the C++ sim as a GDExtension) so people keep their own hours;
  then steel and the Outfall.
- Known rough: nothing in the kit is a cloth, so the dead man lies on his sheet and not under
  it. The corner note is hard to read over a bright wall. The talk panel's typeface is whatever old-style serif Windows has, it needs a
  face we can ship. Anything you've heard of shows on everybody's list and most people only
  have a brush-off for most of it. Realms and dwarf characters are missing hair, hoods and beards (those are loose
  meshes hung off bones in Unity, the indexer doesn't carry them yet). The hero kit wears one
  ready-made colour atlas instead of the pack's recolour shader. Two idle clips (scratch, kick)
  don't bake because their files import as a skeleton, not a node tree. The Watch has no spears
  (nothing hangs off a hand yet). No dogs, cages or bells in the kits, so Kennel Row's cages and
  the Wrackhouse bell are plain blocks. Harl's hull is a rowboat stretched big and looks it. Everybody's face paint and stubble comes
out blue (that's the one ready-made atlas again).
- Not decided: the sim baselines for a Godot-authored map (they only move on a yes).

