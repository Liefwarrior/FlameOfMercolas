#!/usr/bin/env python3
"""The Old Stone -- where the smugglers' cut breaks into something built long before the port.

You come down out of the cut through a wall somebody broke from the wrong side, into a hall of
dressed stone: carved panels, three pillars down the middle, a ceiling on ribs. One glowstone is
still alight, cracked, in a niche in the north wall, and two of the agent's people are stood at it
with their backs to the room. A third keeps the west door, looking straight down the hall at the
way you came in. Walk wide along the south wall and the pair never turn. Fight near them and
they come one after the other. The west door goes on to the Hanging Hall.

Who is stood where, and how they wake, is the sim's own (dungeon.cpp, the Old Stone).

North is -z. The floor is y 0. The room's origin is its north-west inside corner.

    python cells/old_stone.py        writes licensed/scenes/old_stone.json
"""
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402

c = Cell("old_stone")
W, D, H = 20.0, 10.0, 5.0           # the hall: four carved panels long, two wide, one high
FACE = 0.42                         # how far a panel's carved face stands off its back
LANE = 7.5                          # the line from the breach to the west door
GX, GZ = 7.5, -0.2                  # the glowstone, at the mouth of its niche
CUT0, CUT1 = 6.2, 8.8               # the cut, north side and south side
rng = random.Random(6)

SAND = (0.50, 0.47, 0.43)           # the kit's dressed stone, near enough
SAND_D = (0.30, 0.285, 0.265)
ROCK = (0.13, 0.125, 0.12)          # what the cut was dug through
ROCK_L = (0.19, 0.18, 0.17)
TIMBER = (0.20, 0.165, 0.13)
DARK = (0.02, 0.02, 0.025)
RED = (1.0, 0.32, 0.22)             # the glowstone: they burn red (the novel, L917)
WARM = (1.0, 0.62, 0.32)            # the Holdout's lamp, up the cut behind you
P = "SM_Env_Dwarf_"


def tone(col, spread=0.08):
    k = 1.0 + rng.uniform(-spread, spread)
    return tuple(v * k for v in col)


def wall(piece, at, side):
    """One five-metre panel with its carved face into the room. `at` is where it starts along its
    wall: x for the north and south walls, z for the west and east."""
    if side == "n":
        c.put(P + piece, at, 0.0, -FACE, yaw=0)
    elif side == "s":
        c.put(P + piece, at + 5.0, 0.0, D + FACE, yaw=180)
    elif side == "w":
        c.put(P + piece, -FACE, 0.0, at + 5.0, yaw=90)
    else:
        c.put(P + piece, W + FACE, 0.0, at, yaw=-90)


# ================================================================ the shell
c.box(-4.0, -0.8, -4.0, W + 8.0, -0.22, D + 4.0, SAND_D)                  # what the paving lies on
for i in range(4):
    for j in range(2):
        c.put(P + "Floor_%02d" % rng.choice((1, 3, 7, 9, 12, 14, 18, 21)), i * 5.0, 0.0, j * 5.0)
for i, piece in enumerate(("Wall_05", "Wall_Alcove_Small_01", "Wall_03", "Wall_01")):
    wall(piece, i * 5.0, "n")
for i, piece in enumerate(("Wall_02", "Wall_06", "Wall_05", "Wall_04")):
    wall(piece, i * 5.0, "s")
wall("Wall_04", 0.0, "w")
wall("Wall_Archway_01", 5.0, "w")                                         # the west door
wall("Wall_06", 0.0, "e")
wall("Wall_Broken_02", 5.0, "e")                                          # where the cut came through
# the ground the hall was cut into, behind every panel
c.box(-4.0, -0.3, -4.0, 5.0, H + 1.0, -0.5, DARK)                         # north, either side of the niche
c.box(10.0, -0.3, -4.0, W + 8.0, H + 1.0, -0.5, DARK)
c.box(5.0, -0.3, -4.0, 10.0, H + 1.0, -2.1, DARK)
c.box(-4.0, -0.3, D + 0.5, W + 8.0, H + 1.0, D + 4.0, DARK)               # south
c.box(-4.0, -0.3, -0.5, -0.5, H + 1.0, 5.0, DARK)                         # west, north of the door
c.box(W + 0.5, -0.3, -0.5, W + 8.0, H + 1.0, 5.0, DARK)                   # east, north of the breach
# the ceiling, on ribs: one down the middle over the pillars and one across at each
c.box(-0.6, H, -2.2, W + 0.6, H + 0.7, D + 0.6, SAND_D)
c.box(0.0, H - 0.3, 4.72, W, H, 5.28, tone(SAND_D))
for px in (5.0, 10.0, 15.0):
    c.box(px - 0.26, H - 0.36, 0.0, px + 0.26, H, D, tone(SAND_D))

# ---------------------------------------------------------------- the pillars
c.put(P + "Pillar_01", 5.0, 0.0, 5.0)
c.put(P + "Pillar_03", 10.0, 0.0, 5.0, yaw=90)
# the one nearest the breach went when the wall did: the stump, and the rest of it across the floor
c.put(P + "Pillar_Half_02", 15.0, 0.0, 5.0)
c.put("SM_Env_Rubble_Pillar_01", 16.1, 1.0, 2.6, yaw=24)
c.put("SM_Env_Rubble_Slab_03", 14.0, 0.0, 3.1, yaw=61)
c.put("SM_Env_Rubble_Rocks_02", 15.6, 0.0, 4.0, yaw=140, ghost=True)

# ---------------------------------------------------------------- the west door, and what's past it
c.box(-5.0, -0.3, 5.9, -0.5, 0.0, 9.1, SAND_D)                            # a short dark throat, and it goes on
c.box(-5.0, 0.0, 5.0, -0.5, H + 1.0, 5.9, DARK)
c.box(-5.0, 0.0, 9.1, -0.5, H + 1.0, D + 0.5, DARK)
c.box(-5.0, 4.2, 5.9, -0.5, H + 1.0, 9.1, DARK)
c.box(-5.4, 0.0, 5.0, -5.0, H + 1.0, D + 0.5, DARK)
c.door("west", -1.9, 0.0, LANE, 90, to="hanging_hall", at="east.door", label="The west door", walk=True,
       wide=3.2, tall=3.0)
c.box(-3.1, 0.0, 5.9, -2.9, H, 9.1, DARK, unseen=True)

# ---------------------------------------------------------------- the cut
# a sloping hole through rock, shored where it meets the stone, with the Holdout's light up it
c.ramp(W + 0.7, LANE, W + 6.4, LANE, 0.0, 1.9, CUT1 - CUT0, 0.5, ROCK_L)
c.box(W + 0.3, -0.3, CUT0, W + 0.9, 0.0, CUT1, ROCK_L)
c.box(W + 0.5, -0.3, 5.0, W + 8.0, H + 1.0, CUT0, ROCK)
c.box(W + 0.5, -0.3, CUT1, W + 8.0, H + 1.0, D + 0.5, ROCK)
c.ramp(W + 0.5, LANE, W + 6.4, LANE, 3.1, 5.0, CUT1 - CUT0 + 0.4, 0.6, ROCK)   # its roof climbs with it
c.box(W + 6.4, 0.0, CUT0, W + 7.0, H + 2.0, CUT1, DARK)
c.door("up", W + 4.4, 1.9 * 3.7 / 5.7, LANE, -90, to="outfall", at="stair", label="Up the cut stair", walk=True,
       wide=CUT1 - CUT0, tall=2.0)
c.box(W + 5.6, 0.0, CUT0, W + 5.8, H + 2.0, CUT1, DARK, unseen=True)     # and no further than the turn of it
for z in (CUT0 + 0.12, CUT1 - 0.12):
    c.box(W + 0.62, 0.0, z - 0.09, W + 0.80, 2.75, z + 0.09, tone(TIMBER))
c.box(W + 0.60, 2.75, CUT0 - 0.1, W + 0.82, 2.95, CUT1 + 0.1, tone(TIMBER))
for name, x, y, z, yaw, s in (("Medium_06", W + 1.6, 0.0, CUT0 - 0.35, 40, 1.0), ("Medium_04", W + 2.9, 0.5, CUT1 + 0.3, 200, 1.1),
                              ("Medium_01", W + 3.4, 0.9, CUT0 - 0.2, 110, 1.0), ("Medium_05", W + 1.4, 0.1, CUT1 + 0.25, 300, 0.9)):
    c.put("SM_Env_Rock_" + name, x, y, z, yaw=yaw, scale=s, ghost=True)
# what came down when they broke through, kicked clear of the way
c.put("SM_Env_Rubble_Rocks_01", W - 1.3, 0.0, 9.1, yaw=15, ghost=True)
c.put("SM_Env_Rubble_Rocks_03", W - 0.9, 0.0, 5.7, yaw=200, ghost=True)
c.put("SM_Env_Rubble_Slab_04", W - 1.9, 0.0, 9.3, yaw=70)
c.put("SM_Env_Rubble_Slab_05", W - 0.8, 0.0, 9.0, yaw=190, ghost=True)
c.lamp(W + 3.4, 3.2, LANE, color=WARM, energy=1.5, reach=9.0, shadow=True)

# ---------------------------------------------------------------- the glowstone
# a cut stone on a plinth at the mouth of its niche, split corner to corner and still alight
c.box(GX - 0.38, 0.0, GZ - 0.38, GX + 0.38, 0.16, GZ + 0.38, tone(SAND))
c.box(GX - 0.28, 0.16, GZ - 0.28, GX + 0.28, 0.92, GZ + 0.28, tone(SAND))
c.box(GX - 0.34, 0.92, GZ - 0.34, GX + 0.34, 1.02, GZ + 0.34, tone(SAND))
STONE_LIT = (0.62, 0.13, 0.09)
c.box(GX - 0.20, 1.02, GZ - 0.16, GX - 0.015, 1.36, GZ + 0.16, STONE_LIT, yaw=18, roll=3.5, glow=1.3)   # one half
c.box(GX + 0.015, 1.02, GZ - 0.16, GX + 0.19, 1.33, GZ + 0.16, STONE_LIT, yaw=18, roll=-5.0, glow=1.3)  # and the other, sat a little lower
c.box(GX - 0.02, 1.03, GZ - 0.14, GX + 0.02, 1.31, GZ + 0.14, (1.0, 0.60, 0.42), yaw=18, glow=9.0)       # what shows in the crack
c.lamp(GX, 1.55, GZ + 0.45, color=RED, energy=4.6, reach=17.0, shadow=True, fall=0.8)
c.lamp(10.0, 4.3, 6.0, color=(0.34, 0.42, 0.60), energy=0.40, reach=24.0, shadow=False, fall=0.35)   # cold off the stone, so the far end isn't a black wall

# the pair's post: something to sit on, something to drink
c.put("SM_Gen_Prop_Crate_02", 10.4, 0.0, 0.75, yaw=12)
c.put("SM_Prop_Dwarf_Chair_Stool_01", 9.3, 0.0, 1.15, yaw=40)
c.put("SM_Gen_Prop_Sack_02", 11.2, 0.0, 0.6, yaw=75)

# ================================================================ who's here
HERO = "Chr_FantasyHero_Preset_%d"
SKIN = "PolygonFantasyHero_Texture_%s"
KNIFE = dict(weapon="knife", looks="SM_Wep_Knife_Small_01", kind="knife", sleeve=True)
# one keeps the west door, watching the way down. The other two have their hands to the stone.
c.person(HERO % 71, 2.0, 0, LANE, face=(W, LANE), clip="stand", skin=SKIN % "04_C", call="A one-scar knife",
         foe=dict(KNIFE, hp=16))
c.person(HERO % 51, GX - 0.95, 0, 1.15, face=(GX, GZ), clip="idle", skin=SKIN % "04_B", call="A two-scar knife",
         foe=dict(KNIFE, hp=20))
c.person(HERO % 94, GX + 0.95, 0, 1.25, face=(GX, GZ), clip="stand", skin=SKIN % "04_C", call="A one-scar knife",
         foe=dict(KNIFE, hp=16))

c.place("stair", W - 1.4, 0.0, LANE, "spawn", yaw=90)
c.place("glowstone", GX, 0.0, 2.2, "spot")
c.place("west.door", 1.4, 0.0, LANE, "door", yaw=-90)

c.camera("down out of the cut", [W + 2.6, 2.45, LANE + 0.1], [9.0, 0.9, 3.4], 64)
c.camera("the old stone", [W - 1.5, 1.7, 8.7], [5.0, 1.6, 3.0], 78)
c.camera("at the glowstone", [10.8, 1.6, 4.4], [GX, 1.1, 0.0], 62)
c.camera("the west door", [8.6, 1.66, 7.9], [0.0, 1.7, LANE], 60)
c.camera("back at the breach", [5.5, 1.7, 6.4], [W, 1.9, LANE], 70)
c.camera("up", [10.0, 1.5, 7.2], [10.0, H, 4.0], 84)
c.camera("what they carry", [GX + 0.1, 1.15, 2.6], [GX - 0.95, 0.85, 1.15], 38)
c.title = ("The Outfall", "The Old Stone", "")
# under the ward: the cave's air and its drips, not a room's
c.defaults = {"mood": "room", "bed": "underground", "music": "under"}

if __name__ == "__main__":
    c.write()
