#!/usr/bin/env python3
"""The Parlour -- behind the door at the end of the Hanging Hall, where the lamp is lit.

One square room of the old stone, and somebody has kept it like a front room since: boards laid
over the paving, a rug, a table with a lamp hung low over it, two chairs, a basin on a stand, a
shelf. He's in the chair that faces the door, and the other chair is pulled out.

He says his piece when you come up the room, and then it starts. Steel and fists bleed him and
no further. What finishes it is Gabri's ember, opened in his face once he's bled enough to be
slow (game/steel.gd has the sim's rules for all of it). He leaves by the gap low in the south
wall, and he leaves the skin.

The door west goes on to the Tide-Run, when he's not sat between you and it.

North is -z. The floor is y 0. The origin is the north-west inside corner.

    python cells/parlour.py        writes licensed/scenes/parlour.json
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from roomkit import Room  # noqa: E402

c = Cell("parlour")
H = 5.0
W, D = 10.0, 10.0
FACE = 0.42                         # how far a panel's carved face stands off its back
r = Room(c, H, seed=11)
rng = random.Random(11)

SAND = (0.50, 0.47, 0.43)
SAND_D = (0.30, 0.285, 0.265)
DARK = (0.02, 0.02, 0.025)
BOARD = (0.25, 0.185, 0.125)
BOARD_D = (0.15, 0.11, 0.08)
LINEN = (0.62, 0.59, 0.52)
PEWTER = (0.36, 0.36, 0.35)
WARM = (1.0, 0.66, 0.36)
P = "SM_Env_Dwarf_"
CHAIR = "SM_Gen_Prop_Chair_01"


def tone(col, spread=0.08):
    k = 1.0 + rng.uniform(-spread, spread)
    return tuple(v * k for v in col)


def wall(piece, side, at, line):
    """One five-metre panel with its carved face into the room. `line` is where the wall stands
    (z for a north or south wall, x for a west or east one) and `at` where the panel starts
    along it."""
    if side == "n":
        c.put(P + piece, at, 0.0, line - FACE, yaw=0)
    elif side == "s":
        c.put(P + piece, at + 5.0, 0.0, line + FACE, yaw=180)
    elif side == "w":
        c.put(P + piece, line - FACE, 0.0, at + 5.0, yaw=90)
    else:
        c.put(P + piece, line + FACE, 0.0, at, yaw=-90)


def chair(x, z, to, out=0.0):
    """A chair at (x, z) turned to face the point `to`; `out` pushes it back from there."""
    dx, dz = to[0] - x, to[1] - z
    d = math.hypot(dx, dz) or 1.0
    c.put(CHAIR, x - dx / d * out, 0.0, z - dz / d * out, yaw=math.degrees(math.atan2(dx, dz)), ghost=True)


# ================================================================ the shell
c.box(-4.0, -0.8, -4.0, W + 4.0, -0.2, D + 4.0, SAND_D)                    # what the boards lie on
r.flags(0.0, 0.0, W, D, col=BOARD, y=0.0, course=0.31, length=3.3)        # the boards
wall("Wall_03", "n", 0.0, 0.0)
wall("Wall_Alcove_Small_01", "n", 5.0, 0.0)
wall("Wall_04", "s", 0.0, D)
wall("Wall_01", "s", 5.0, D)
wall("Wall_05", "w", 0.0, 0.0)
wall("Wall_DoorFrame_Double_01", "w", 5.0, 0.0)                           # on to the Tide-Run
wall("Wall_DoorFrame_Double_01", "e", 0.0, W)                             # in from the Hanging Hall
wall("Wall_02", "e", 5.0, W)
# the ground it was cut into, behind every panel
c.box(-4.0, -0.3, -4.0, 5.0, H + 1.0, -0.5, DARK)                         # north,
c.box(5.0, -0.3, -4.0, W + 4.0, H + 1.0, -2.1, DARK)                      # with the niche let into it
c.box(-4.0, -0.3, D + 0.5, W + 4.0, H + 1.0, D + 4.0, DARK)               # south
c.box(-4.0, -0.3, -0.5, -0.5, H + 1.0, 5.0, DARK)                         # west, and behind its door
c.box(-4.0, -0.3, 5.0, -0.78, H + 1.0, D + 0.5, DARK)
c.box(W + 0.78, -0.3, -0.5, W + 4.0, H + 1.0, 5.0, DARK)                  # east, behind the door you came by
c.box(W + 0.5, -0.3, 5.0, W + 4.0, H + 1.0, D + 0.5, DARK)
# the vault: a slab and two ribs crossing under it
c.box(-0.6, H, -0.6, W + 0.6, H + 0.7, D + 0.6, SAND_D)
c.box(0.0, H - 0.3, 5.0 - 0.28, W, H, 5.0 + 0.28, tone(SAND_D))
c.box(5.0 - 0.26, H - 0.36, 0.0, 5.0 + 0.26, H, D, tone(SAND_D))

# ---------------------------------------------------------------- the doors
IN_Z, ON_Z = 2.5, 7.5
c.door("door", W - 0.1, 0.0, IN_Z, -90, to="hanging_hall", at="parlour.door", label="Back to the Hanging Hall",
       wide=2.6, tall=2.9)
c.door("west", 0.1, 0.0, ON_Z, 90, to="tide_run", at="door", label="The door west", wide=2.6, tall=2.9,
       needs="thin", shut="The way on, and he sits where he can see it.")

# ---------------------------------------------------------------- the gap
# low in the south wall, where a course has been let fall out and nobody has put it back: wide
# enough for a dog. The blocks that came out of it are stacked to one side, tidily.
GX = 7.3
c.box(GX - 0.46, 0.0, D - 0.06, GX + 0.46, 0.52, D + 0.5, DARK)
c.box(GX - 0.52, 0.52, D - 0.10, GX + 0.52, 0.60, D + 0.1, tone(SAND_D))  # the course over it, sagged
c.box(GX + 0.62, 0.0, D - 0.62, GX + 1.18, 0.26, D - 0.16, tone(SAND), yaw=4)
c.box(GX + 0.66, 0.26, D - 0.60, GX + 1.14, 0.50, D - 0.18, tone(SAND), yaw=-7)
c.box(GX + 1.26, 0.0, D - 0.58, GX + 1.74, 0.24, D - 0.18, tone(SAND), yaw=11)

# ================================================================ the room he keeps
TX, TZ = 4.6, 5.3                                                          # the table, its length east and west
c.put("SM_Prop_Rug_03", TX, 0.0, TZ, yaw=90, ghost=True)
c.put("SM_Gen_Prop_Table_01", TX, 0.0, TZ + 0.1)
HIS = (TX - 1.3, TZ)
YOURS = (TX + 1.3, TZ)
chair(HIS[0], HIS[1], (TX, TZ))
chair(YOURS[0], YOURS[1] + 0.12, (TX - 0.3, TZ - 0.5), out=0.45)             # pulled out, and turned a little to the door
c.put("SM_Prop_Goblet_01", TX - 0.62, 0.75, TZ - 0.12, yaw=30, ghost=True)   # his
c.put("SM_Prop_Goblet_01", TX + 0.60, 0.75, TZ + 0.10, yaw=200, ghost=True)  # and one poured for whoever comes
c.put("SM_Prop_Tankard_01", TX - 0.05, 0.75, TZ + 0.22, yaw=75, ghost=True)
# the lamp, hung low over the middle of it on a chain from the vault
r.lantern(TX, 2.5, TZ, energy=2.7, reach=9.0, shadow=True, top=H)

# the basin, on its stand by the north wall, and the cloth folded by it
BX, BZ = 1.9, 1.0
c.put("SM_Prop_Dwarf_Table_Small_01", BX, 0.0, BZ, yaw=0)
c.put("SM_Prop_Camp_Pot_02", BX - 0.12, 0.8, BZ, yaw=40, ghost=True)
c.box(BX + 0.22, 0.8, BZ - 0.14, BX + 0.46, 0.835, BZ + 0.12, tone(LINEN), yaw=8)
# the shelf, in the niche
c.put("SM_Prop_Dwarf_Shelf_01", 7.5, 0.0, -0.9, yaw=0)
# a chest against the west wall, and a second lamp he hasn't lit
c.put("SM_Prop_Camp_Chest_01", 0.75, 0.0, 2.6, yaw=90)
c.put("SM_Prop_Camp_Lantern_01", 0.8, 0.62, 3.25, ghost=True)
# a stool by the door you came in at, with nothing on it
c.put("SM_Prop_Dwarf_Chair_Stool_01", W - 0.9, 0.0, 4.4, yaw=20)

# a breath of cold off the stone itself, up where the lamp doesn't reach
c.lamp(5.0, 4.5, 5.0, color=(0.34, 0.42, 0.60), energy=0.85, reach=14.0, shadow=False, fall=0.3)
# and the lamp's own warmth back off the boards, so the far corners aren't flat
c.lamp(TX, 0.5, TZ, color=WARM, energy=0.35, reach=8.0, shadow=False, fall=0.6)

# ================================================================ him
HERO = "Chr_FantasyHero_Preset_%d"
# the sit clip sets the hips half a metre behind the feet, so it's his feet that go under the table
c.person(HERO % 85, HIS[0] + 0.5, 0.0, HIS[1], face=YOURS, clip="sit", seated=True, call="The Thin Fellow",
         foe=dict(weapon="sleeve_knife", looks="SM_Wep_Knife_Small_01", kind="thin", sleeve=True, goes="gap",
                  up=(HIS[0] + 0.4, TZ - 1.6)),   # where he gets to his feet, clear of the table
         bare=("ShoulderAttach", "ElbowAttach", "KneeAttach", "BackAttachment", "HipsAttachment"))   # a clerk's, not a soldier's
# what he leaves. It lies wherever he was stood when he left it: the scene moves this to it.
c.clue("skin", HIS[0], 0.0, HIS[1], "The skin", size=(1.8, 0.5, 1.8), back=0.9, needs="thin",
       see="It lies on the boards the way a coat lies when the man is out of it. The face is Tam Sedge's, the "
           "{weighhouse-ledger|Weighhouse} clerk who stopped coming to work, and there is nothing behind the "
           "face. It is split down the back from the collar. What wore it went out by the gap in the south "
           "wall, and it went burned.")

c.place("door", W - 1.5, 0.0, IN_Z, "spawn", yaw=90)
c.place("west.door", 1.5, 0.0, ON_Z, "door", yaw=-90)
c.place("table", YOURS[0] + 1.3, 0.0, YOURS[1] - 0.4, "spot")
c.place("gap", GX, 0.0, D - 0.25, "spot")
c.place("corner", W - 0.9, 0.0, D - 1.2, "spot")     # the room from its far corner

c.camera("in at the door", [W - 0.7, 1.66, IN_Z + 0.2], [TX - 0.6, 1.1, TZ], 62)
c.camera("across the table", [YOURS[0] + 0.9, 1.5, YOURS[1] - 0.3], [HIS[0], 1.15, HIS[1]], 52)
c.camera("him", [TX + 0.3, 1.25, TZ - 0.9], [HIS[0], 1.2, HIS[1]], 44)
c.camera("the room", [0.9, 1.7, 9.0], [W - 2.0, 1.3, 1.5], 72)
c.camera("the gap", [GX - 2.2, 1.5, D - 3.2], [GX, 0.3, D], 50)
c.camera("the way on", [5.5, 1.66, 3.2], [0.0, 1.5, ON_Z], 60)
c.camera("the basin", [3.6, 1.5, 2.6], [BX, 0.9, BZ], 50)
c.title = ("The Outfall", "The Parlour", "")
# under the ward: the cave's air and its drips, not a room's
c.defaults = {"mood": "room", "bed": "underground", "music": "parlour"}

if __name__ == "__main__":
    c.write()
