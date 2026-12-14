# The dungeon draft -- under the outfall

For the owner's yes or redline -- nothing gets built until then. Novel cited `L<line>`
(`LordOfTrojia-MVP\Lore\Lord of Trojia (indexable).txt`); the novel wins.

The pitch: in through the grate the body came out of, find out who put him there and why, burn
the thing that fed on him, watch it get away, come up through Merle's floor across the ward
with its knife in your hand.

## 1. Provenance

| Item | Status | Source |
|---|---|---|
| Bloodletters bleed, eat and drink, so they pass as people | CANON | L1962 |
| Five burned wrist-scars = "a full bloodletter"; fewer = the agent's people | CANON / invention | L925 |
| Wears a man's skin, sheds it, black ichor, burns in the Flame | CANON | L2966-2980 |
| Slides through cracks "like a snake" | CANON | L2335 |
| Long thin sleeve-knives | CANON | L915-924 (U'mar's coven, abroad; here, invention) |
| Sewers entered by a grate; red glowstone; the Flame's light blinds and throws | CANON | L2345, L917, L2339-2341 |
| The dead hung by the feet, who wake at light | CANON | L2706-2713 (royal crypts; here, invention) |
| Gabri is the master, the MC his apprentice | CANON + brief | L2406 |
| Passport gate; "no bloodletter can enter the Trojian territory" | CANON | L2410, L2422 |
| The Dezdant war | CANON | L2124-2128; Mercian shortages per `eviction.json` |
| Outfall, Drowned Hold, Merle's lift floor, Brann's night-oil | GAME CANON | gazetteer 2.2, 3; casebook |
| Stave's hoop-marks, Dray's watchman, Weyland, Merle's "other hours" | GAME CANON | gazetteer 4.4 |
| "A thin fellow" through "a gap no man fits" | GAME CANON | casebook `tarry-jek` -- the agent's street name |
| The Docks' own agent; escapes, marked | OWNER | brief |
| Cut grate, crew split by the burn, two crates, the Parlour, the Tide-Run, the ruin | invention | this draft (ruin already placeholder, gazetteer 6) |

Off the July shape (DECISIONS 2026-07-12): the grate is the door, so the outfall comes
before the cellars. Dropped from gazetteer 6: the tide, the darkness, and the clerk's body
(Tam Sedge's fate is reserved, gazetteer 4.6 -- see Q1).

## 2. The rooms, in order

### Level 1 -- the outfall and the cellars (local z9-10)

1. **The Grate Arm.** The brick shelf where the body lay. *Who:* rats. *Clue:* bars sawn and
   set back in rust-paste, drag marks running in. They meant the ebb to take him; the grate kept him.
2. **The Junction.** Grate north, the old city drain south (barred, air moving -- toward the
   Inner City), the cut east. *Who:* a rat nest. *Clue:* the crew's chalk tallies.
3. **The Cut.** A barrel maze. *Who:* two smugglers running war-short Mercian goods; talkable,
   and they hate the burned-wrist crew. *Clue:* Stave's hoop-marks on every barrel.
4. **Under the Hold.** Daylight through the Drowned Hold's floor, choked with boards pulled down
   from below; the hung man's rope dangles through. *Who:* nobody. *Clue:* two crate-beds in the
   dust, one empty. The struck line was **two** crates. (BIG CASE, part one.)
5. **The Holdout.** Bedrolls for six, a barricade, the stair down behind it. *Who:* the last of
   the crew, crossbow, half-mad; he surrenders to the Flame and talks. *Clue:* the **why** -- the
   crew took the thin fellow's coin and most took the burn. The man at the grate wouldn't, and
   said he'd go to the Mission. And the second crate went up Saltgate Rise that night. (BIG CASE,
   part two.)

### Level 2 -- the drowned crypt edge (local z8)

6. **The Old Stone.** The cut breaks into ashlar older than the port; one cracked glowstone.
   *Who:* the agent's people, sleeve-knives. *Clue:* their wrists -- one scar, two. None has five.
7. **The Hanging Hall.** A colonnade of the ward's unreported missing, hung by the feet.
   *Who:* the hung, who wake when your light finds them (the "worse"). *Clue:* Dray's missing
   night-watchman, tally-board still on his belt.
8. **The Parlour.** Kept like a front room: chair, table, lamp, basin. *Who:* **the agent**, in a
   man's shape. It talks first, like the ward talks (`GABRI SENDS HIS APPRENTICE. HE MUST BE
   BUSY.`). Fight. The Flame catches it across the face; it sheds the skin and goes through a gap
   no man fits, south toward the Inner City. **The case closes here.** *Item:* its dropped
   sleeve-knife -- **the thing carried out**. The empty skin stays (Q1).
9. **The Tide-Run.** A dry smugglers' passage, about 85 tiles west under the Tarwalk, to a
   stair in the seawall. *Who:* rats -- the breather. **Exit:** up through Merle's lift floor.

**The close.** Who: the thin fellow fed on him; its crew carried him down the drain for the ebb.
Why: he was crew, refused the burn, and was going to the Mission.

## 3. First line through the grate (pick one)

1. `THE BARS ARE SAWN THROUGH AND SET BACK IN RUST-PASTE. NOT A GRATE. A DOOR.`
   -- Procedural: the dead end flips, and the dread is in what you notice.
2. `SMELLS LIKE THE GULLET. ONLY SOMEBODY'S SWEPT.`
   -- Wry and salted; the wrong thing is how tidy it is, which sets up the Parlour.
3. `THE LAMPS ARE LIT. SOMEBODY DOWN HERE TRIMS THE WICKS.`
   -- Quiet; somebody lives here, and it cashes Brann's nine weeks of night-oil.

## 4. Replacing "THE TRAIL GOES DOWN"

The `drowned-hold` lead's `detail` keeps everything up to Tolley and swaps the last sentence:

- **A:** `...STOPPED TELLING PEOPLE BECAUSE OF HOW THEY LOOKED AT HIM. A HACKSAW UNDER THE BEDROLLS, TEETH RED WITH RUST. THE OUTFALL GRATE WAS NEVER SHUT. IT WAS CUT.`
- **B:** `...STOPPED TELLING PEOPLE BECAUSE OF HOW THEY LOOKED AT HIM. THE BREACH IS CHOKED WITH FLOOR PULLED DOWN FROM BELOW. WHOEVER IS DOWN THERE COMES AND GOES BY THE OUTFALL.`

I lean A: it turns the outfall's dead end into the door. Either way `the-outfall` has to stop
being `deadEnd` once this lead closes -- a casebook change, not just text.

## 5. The exit seam

The three seams, from `tools/scripts/gen_docks_surface.py` (local; global = x+32, y+32, z+8):

| Seam | Local | Global | Role |
|---|---|---|---|
| `dungeon_seam_outfall` | (171,27) z9 | (203,59) z17 | the way in |
| `dungeon_seam_drowned_hold` | (184,40) z10 | (216,72) z18 | stays sealed |
| `dungeon_seam_merles_floor` | (87,21) z11 | (119,53) z19 | **the way out** |

**Merle's floor.** Nothing in the case sends you to K20, so it's new. It's already the ward's
smuggler back door (gazetteer 3: "false floor, night tide-runs"), so it costs no new lore, and
it puts you up by the Weighhouse, 85 tiles west -- the ward feels bigger underneath. Not the
Drowned Hold: you were just there and it's 15 tiles from the grate. It stays sealed, but room 4
looks up at it -- a door saved for a later case.

## 6. Plans

Schematic, north up. `G` cut grate (entry), `D` door, `b` barrels, `x` choked breach overhead,
`|||` barred city drain, `=` barricade, `c` the crate-beds, `>`/`<` stair, `o` columns, `%` the
gap it escapes through, `~//~` compressed run.

**Level 1** (1 char ~ 1 tile; the grate is local x171,y25):

```
#######GG###############################
#######..###################.xxxxxxx.###
#######.1#################.#.........###
#######..#################.D...4.....###
#######..#################.#.....c...###
###.........###..........#.#.........###
###.........###.b.b..b.b.#.#############
###....2....D......3.....#.#############
###.........###..b....b..D.#############
###.........###.b.b..b.b.#.#..........##
####|||########..........#.#..........##
##########################.#.=====....##
##########################.D..........##
############################....5...>.##
############################..........##
########################################
```

**Level 2** (1 char ~ 2 tiles E-W; you arrive east, leave west under Merle's at local x87):

```
########################################
########################################
##########################........######
#<########################.o....o.######
#...##############......##........######
#.9......~//~.......8...D..o....o.######
#...##############......##...7....######
##################......##.o....o.######
####################%#####........##.<.#
##########################.o....o.D....#
##########################........##.6.#
##########################........##...#
####################################...#
####################################...#
########################################
########################################
```

**Baking it.** Gazetteer 9.4 rules one 16-z map, so: a dungeon section in `gen_docks_surface.py`
(never hand-edit the .tmx), checked in Tiled, then `import-map` (Java `TiledWorldImporter` ->
`WorldSaver`) writes `docks_surface.trojsav` and `bake_lamps` takes the lights. `TiledValidator`
must pass, `StairRampPass` included (its sealed-stair ledger stays empty).

Anchors: keep `dungeon_seam_outfall`, `dungeon_seam_merles_floor`, `merle_liftfloor_anchor`;
add `dungeon_room_01..09_anchor`, `clue_d1..d6` (gazetteer 8.2), `agent_docks_anchor`,
`agent_people_01..03`, `smuggler_01/02`, `holdout_anchor`, `vermin_nest_01/02`, `hung_01..03`,
`agent_escape_gap`, and `light_source` markers in every room.

Gaps:
- The outfall stub is capped at y30 and wet: uncap it, dry it.
- The Drowned Hold's z10 stub already opens to the surface; wall it off from room 4 or it's a third door.
- Merle's seam is a marker only and there's no lift-floor form: an open floor cell over a stair,
  fluid cleared from the shaft under the deck.
- The 85-tile run at z8 needs checking against anything else down there.
- No verb for "sheds skin, leaves through a gap": the escape is a scripted despawn.
- Rebake moves the world hash: one declared baseline move.
- Plan 8.8 says "one more map", gazetteer 9.4 says one file. I went with the ruling.

## 7. Epilogue hooks (the agent got away, burnt)

- `FATHER MAELL WRITES A FOURTH LETTER TO THE MONASTERY. THIS TIME HE USES THE WORD.`
- `THE GULLET SAYS A THIN FELLOW WITH A BURNT FACE WAS ON THE ROPEWYND ROOFS LAST NIGHT. THE GULLET SAYS A LOT.`
- `MERLE'S LIFT FLOOR IS NAILED DOWN. MERLE ISN'T TALKING ABOUT THAT EITHER.`
- `FOREMAN DRAY STOPS REPORTING HIS NIGHT-WATCHMAN MISSING. HE ASKS THE MISSION FOR RITES.`
- `CARTER WEYLAND SWEARS A CRATE WENT UP THE RISE THAT NIGHT, AND THE GATE NEVER ASKED FOR PAPERS.`

## 8. Open questions

1. **Whose skin is in the Parlour?** Default: a stranger. Or Tam Sedge -- the clerk who
   initialed the struck line, worn to get through the Weighhouse. That answers the Vanished
   Clerk, which gazetteer 4.6 keeps reserved.
2. **How guilty is Merle?** Default: rents the floor by the night, doesn't ask. Or he's crew,
   burn and all.
3. **The street name** is "THE THIN FELLOW" (Jek's words). Should it wear one of the Forty's
   faces next time?

## 9. The owner's rulings (2026-12-10)

Approved by Liefwarrior, question by question:

- **Rooms:** approved as drafted, all nine.
- **First line:** `THE BARS ARE SAWN THROUGH AND SET BACK IN RUST-PASTE. NOT A GRATE. A DOOR.`
- **The drowned-hold lead:** option A, "...THE OUTFALL GRATE WAS NEVER SHUT. IT WAS CUT."
  `the-outfall` stops being a dead end once that lead closes.
- **Exit seam:** Merle's floor (`dungeon_seam_merles_floor`). The Drowned Hold seam stays sealed.
- **The skin in the Parlour is Tam Sedge's.** The agent wore the clerk to get through the
  Weighhouse. That answers the Vanished Clerk (gazetteer 4.6) here, so the gazetteer
  reservation is spent.
- **Merle is crew, burn and all.** The way out through his lift floor is a confrontation,
  not a quiet exit.
- **The agent is always the Thin Fellow** when it comes back. It doesn't wear a Notable's face.
