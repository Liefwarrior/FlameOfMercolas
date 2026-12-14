#!/usr/bin/env python3
"""The Hanging Hall -- past the Old Stone's west door, where the ward's missing went.

A long hall of the same dressed stone, two rows of pillars down it, and it turns out of sight to
the right at the far end. Between the pillars, on chains let into the vault, hang the people
nobody in the ward reported. By the feet, the way the man in the Drowned Hold was hung. Two
glowstones are still alight and that's all the light there is, till you bring your own.

They turn a little in the draught. One your light has found turns to it, and goes on turning to
you after. That's all most of them do. Three aren't dead: once you're clear of the door they come
off their chains one after another and at you, bare-handed, on the Outfall's clock for a knife
(the sim has nobody called the hung, so they borrow the knives' numbers).

Round the turn, one of them still has his tally-board on his belt. Past him is a door with
lamplight under it.

North is -z. The floor is y 0. The origin is the north-west inside corner of the turn.

    python cells/hanging_hall.py        writes licensed/scenes/hanging_hall.json
"""
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell, _basis, _mv  # noqa: E402

c = Cell("hanging_hall")
H = 5.0
FACE = 0.42                         # how far a panel's carved face stands off its back
AX1, AZ0, AZ1 = 25.0, 15.0, 30.0    # the long arm runs east from x 0, three aisles wide
BX1 = 10.0                          # the turn runs north from z 15 to z 0, two wide
LANE = 22.5                         # the middle aisle, and the line in from the Old Stone
rng = random.Random(7)

SAND = (0.50, 0.47, 0.43)
SAND_D = (0.30, 0.285, 0.265)
DARK = (0.02, 0.02, 0.025)
IRON = (0.10, 0.10, 0.11)
TIMBER = (0.20, 0.165, 0.13)
CHALK = (0.74, 0.72, 0.66)
RED = (1.0, 0.32, 0.22)             # glowstone light is red (the novel, L917)
STONE_LIT = (0.62, 0.13, 0.09)
WARM = (1.0, 0.66, 0.36)            # somebody's lamp, behind the door
P = "SM_Env_Dwarf_"


def tone(col, spread=0.08):
    k = 1.0 + rng.uniform(-spread, spread)
    return tuple(v * k for v in col)


def wall(piece, side, at, line):
    """One five-metre panel with its carved face into the hall. `line` is where the wall stands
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


# ================================================================ the shell
c.box(-4.0, -0.8, -4.0, AX1 + 6.0, -0.22, AZ1 + 4.0, SAND_D)              # what the paving lies on
FLOORS = (1, 3, 7, 9, 12, 14, 18, 21)
for i in range(5):
    for j in range(3, 6):
        c.put(P + "Floor_%02d" % rng.choice(FLOORS), i * 5.0, 0.0, j * 5.0)
for i in range(2):
    for j in range(3):
        c.put(P + "Floor_%02d" % rng.choice(FLOORS), i * 5.0, 0.0, j * 5.0)
# the long arm
for i, piece in enumerate(("Wall_03", "Wall_Alcove_Small_01", "Wall_05")):
    wall(piece, "n", 10.0 + i * 5.0, AZ0)
for i, piece in enumerate(("Wall_04", "Wall_02", "Wall_06", "Wall_01", "Wall_05")):
    wall(piece, "s", i * 5.0, AZ1)
wall("Wall_06", "e", 15.0, AX1)
wall("Wall_Archway_01", "e", 20.0, AX1)                                   # in from the Old Stone
wall("Wall_02", "e", 25.0, AX1)
# the west wall, the whole way up
wall("Wall_DoorFrame_Double_01", "w", 0.0, 0.0)                           # the Parlour
for i, piece in enumerate(("Wall_03", "Wall_Alcove_Small_01", "Wall_01", "Wall_04", "Wall_02")):
    wall(piece, "w", 5.0 + i * 5.0, 0.0)
# the turn
for i, piece in enumerate(("Wall_05", "Wall_01")):
    wall(piece, "n", i * 5.0, 0.0)
for i, piece in enumerate(("Wall_02", "Wall_06", "Wall_04")):
    wall(piece, "e", i * 5.0, BX1)
# the corner the two arms meet on: a pier, so the panels have something to end against
c.box(BX1 - 0.12, 0.0, AZ0 - 0.75, BX1 + 0.75, H, AZ0 + 0.12, tone(SAND))
c.box(BX1 - 0.2, 0.0, AZ0 - 0.83, BX1 + 0.83, 0.3, AZ0 + 0.2, tone(SAND_D))
c.box(BX1 - 0.2, H - 0.36, AZ0 - 0.83, BX1 + 0.83, H, AZ0 + 0.2, tone(SAND_D))
# the ground it was all cut into, behind every panel
c.box(-4.0, -0.3, -4.0, BX1 + 4.5, H + 1.0, -0.5, DARK)                   # north of the turn
c.box(BX1 + 0.5, -0.3, -4.0, 15.0, H + 1.0, AZ0 - 0.5, DARK)              # the block the hall goes round,
c.box(15.0, -0.3, -4.0, 20.0, H + 1.0, AZ0 - 2.1, DARK)                   # with the niche let into it
c.box(20.0, -0.3, -4.0, AX1 + 6.0, H + 1.0, AZ0 - 0.5, DARK)
c.box(-4.0, -0.3, AZ1 + 0.5, AX1 + 6.0, H + 1.0, AZ1 + 4.0, DARK)         # south
c.box(-4.0, -0.3, -0.5, -0.78, H + 1.0, 5.0, DARK)                        # west: behind the door,
c.box(-4.0, -0.3, 5.0, -0.5, H + 1.0, 10.0, DARK)
c.box(-4.0, -0.3, 10.0, -2.1, H + 1.0, 15.0, DARK)                        # behind the niche at the turn,
c.box(-4.0, -0.3, 15.0, -0.5, H + 1.0, AZ1 + 0.5, DARK)                   # and the rest of the way down
c.box(AX1 + 0.5, -0.3, AZ0 - 0.5, AX1 + 6.0, H + 1.0, 20.0, DARK)         # east, either side of the way in
c.box(AX1 + 0.5, -0.3, 25.0, AX1 + 6.0, H + 1.0, AZ1 + 0.5, DARK)
# the vault: a slab, a rib down each row of pillars and one across at every pair
c.box(-0.6, H, -0.6, AX1 + 0.6, H + 0.7, AZ1 + 0.6, SAND_D)
for z in (20.0, 25.0):
    c.box(0.0, H - 0.3, z - 0.28, AX1, H, z + 0.28, tone(SAND_D))
for x in (5.0, 10.0, 15.0, 20.0):
    c.box(x - 0.26, H - 0.36, AZ0, x + 0.26, H, AZ1, tone(SAND_D))
c.box(5.0 - 0.28, H - 0.3, 0.0, 5.0 + 0.28, H, AZ0, tone(SAND_D))
for z in (5.0, 10.0):
    c.box(0.0, H - 0.36, z - 0.26, BX1, H, z + 0.26, tone(SAND_D))

# ---------------------------------------------------------------- the pillars
for x in (5.0, 10.0, 15.0, 20.0):
    for z in (20.0, 25.0):
        c.put(P + "Pillar_04", x, 0.0, z, yaw=rng.choice((0, 90, 180, 270)))
for z in (5.0, 10.0):
    c.put(P + "Pillar_04", 5.0, 0.0, z, yaw=rng.choice((0, 90, 180, 270)))

# ---------------------------------------------------------------- the way in, and the way on
# the Old Stone's door: a short dark throat, and you walk back through it
c.box(AX1 + 0.5, -0.3, 20.9, AX1 + 5.0, 0.0, 24.1, SAND_D)
c.box(AX1 + 0.5, 0.0, 20.0, AX1 + 5.0, H + 1.0, 20.9, DARK)
c.box(AX1 + 0.5, 0.0, 24.1, AX1 + 5.0, H + 1.0, 25.0, DARK)
c.box(AX1 + 0.5, 4.2, 20.9, AX1 + 5.0, H + 1.0, 24.1, DARK)
c.box(AX1 + 5.0, 0.0, 20.0, AX1 + 5.4, H + 1.0, 25.0, DARK)
c.door("east", AX1 + 1.9, 0.0, LANE, -90, to="old_stone", at="west.door", label="Back to the Old Stone", walk=True,
       wide=3.2, tall=3.0)
c.box(AX1 + 2.9, 0.0, 20.9, AX1 + 3.1, H, 24.1, DARK, unseen=True)
# the Parlour's: old stone with a timber door somebody hung in it since, and a lamp lit behind
DOOR_Z = 2.5
c.box(-0.27, 0.0, DOOR_Z - 1.22, -0.16, 0.028, DOOR_Z + 1.22, (1.0, 0.74, 0.42), glow=5.0)   # the light under it
c.lamp(0.55, 0.18, DOOR_Z, color=WARM, energy=1.5, reach=13.0, shadow=True, fall=1.1)
c.door("parlour", 0.1, 0.0, DOOR_Z, 90, to="parlour", at="door", label="The door", wide=2.6, tall=2.9,
       shut="Lamplight under the door. Somebody is at home.")

# ---------------------------------------------------------------- the glowstones
def glowstone(x, z, yaw, into, energy, reach):
    """A cut stone on a plinth at the mouth of a niche, the red the old builders left burning.
    `into` is the way from it into the hall."""
    c.box(x - 0.34, 0.0, z - 0.34, x + 0.34, 0.14, z + 0.34, tone(SAND))
    c.box(x - 0.24, 0.14, z - 0.24, x + 0.24, 1.0, z + 0.24, tone(SAND))
    c.box(x - 0.30, 1.0, z - 0.30, x + 0.30, 1.09, z + 0.30, tone(SAND))
    c.box(x - 0.15, 1.09, z - 0.13, x + 0.15, 1.38, z + 0.13, STONE_LIT, yaw=yaw + 16, roll=2.5, glow=1.5)
    c.lamp(x + into[0] * 0.45, 1.5, z + into[1] * 0.45, color=RED, energy=energy, reach=reach, shadow=True, fall=0.85)


glowstone(17.5, AZ0 - 0.2, 0, (0, 1), 3.2, 15.0)                           # half way down the long arm
glowstone(-0.2, 12.5, 90, (1, 0), 2.6, 12.0)                              # and at the turn
# a breath of cold off the stone itself, so what the red doesn't reach isn't flat black
c.lamp(13.0, 4.4, 22.5, color=(0.34, 0.42, 0.60), energy=0.34, reach=30.0, shadow=False, fall=0.3)
c.lamp(5.0, 4.4, 7.0, color=(0.34, 0.42, 0.60), energy=0.26, reach=22.0, shadow=False, fall=0.3)

# ================================================================ the hung
# The kit has three dead bodies and one of them is laid out straight enough to hang (the other two are
# sprawled, and off one ankle they stick out sideways). It lies face down along x with its head at +x.
BODY = "SM_Prop_DeadBody_Nomad_01"
FOOT = (-0.98, 0.09, 0.17)          # the boot the chain's on, in the body's own space
LEAN = -15.0                        # and the tilt that brings the weight of it under that boot
HUNG = []


def chain(x, ankle, z):
    c.box(x - 0.07, min(H - 0.12, ankle + 2.14), z - 0.07, x + 0.07, H, z + 0.07, IRON, metal=True)   # the staple
    c.put("SM_Gen_Prop_Chain_01", x, ankle + 2.22, z, yaw=rng.uniform(0, 180), ghost=True)   # it hangs 2.25
    c.box(x - 0.06, ankle - 0.05, z - 0.06, x + 0.06, ankle + 0.05, z + 0.06, IRON, metal=True)


def hang(x, z, yaw, ankle=2.9, lean=LEAN, size=1.0, off=0.0):
    """One of them, by an ankle, turned `yaw` on the chain. `off` is how far wide of you they
    look once they've turned (nobody down here looks quite straight at you). Returns the hook,
    which everything hung with them shares."""
    hook = [round(x, 3), round(ankle, 3), round(z, 3)]
    foot = _mv(_basis(yaw, lean, -90.0, size), list(FOOT))
    face = _mv(_basis(yaw + off), [-1.0, 0.0, 0.0])                        # it lies face down, so that's its front
    chain(x, ankle, z)
    c.put(BODY, x - foot[0], ankle - foot[1], z - foot[2], yaw=yaw, pitch=lean, roll=-90, scale=size,
          hung=hook, front=[round(face[0], 3), round(face[2], 3)])
    c.box(x - 0.24, 0.8, z - 0.24, x + 0.24, ankle, z + 0.24, DARK, unseen=True)             # you go round them
    HUNG.append(hook)
    return hook


# down the north row, down the south row, two in the aisle between, and on round the turn
for x, z, yaw, ankle, lean, size, off in (
        (17.6, 20.1, 200, 2.95, -13, 1.00, 14), (12.4, 19.9, 20, 2.85, -18, 0.95, -20), (7.5, 20.0, 150, 3.00, -11, 1.04, 8),
        (22.3, 25.1, 310, 2.90, -16, 0.97, -12), (17.5, 24.9, 170, 3.05, -20, 1.03, 24), (12.6, 25.0, 60, 2.80, -12, 0.93, -6),
        (14.9, 22.1, 265, 2.95, -15, 1.00, 0), (9.4, 23.2, 95, 2.85, -19, 0.96, 18),
        (5.3, 27.6, 30, 2.90, -10, 1.05, -16), (2.6, 17.6, 235, 3.00, -17, 0.98, 10),
        (2.8, 8.2, 340, 2.90, -14, 1.02, -22)):
    hang(x, z, yaw, ankle, lean, size, off)
# THE THREE WHO AREN'T DEAD (F7). Each is one of the hung above, by his hook, and somebody stood
# just off the spot he'll drop to. Till you're clear of the door the body on the chain is all there
# is of him; then the body goes, he's on the floor, and he's at you (game/steel.gd, _spring_traps).
HERO = "Chr_FantasyHero_Preset_%d"
SKIN = "PolygonFantasyHero_Texture_%s"
DOOR = (AX1 - 1.4, LANE)            # where you come in, the east.door place below
TRAPS = ((12.4, 19.9, 71), (9.4, 23.2, 94), (2.6, 17.6, 51))
TRAPPED = set()
for tx, tz, preset in TRAPS:
    hook = next(h for h in HUNG if (h[0], h[2]) == (tx, tz))
    TRAPPED.add((tx, tz))
    # he lands a step into the aisle, clear of the post you walk round
    lz = tz + (0.7 if tz < LANE else -0.7)
    c.person(HERO % preset, tx, 0, lz, face=DOOR, clip="stand", skin=SKIN % "04_C", call="One of the hung",
             foe=dict(kind="knife", hp=14, trap=dict(hook=hook, door=list(DOOR), clear=6.0, apart=50)),
             bare=("ShoulderAttach",))

# and hooks with nobody on them yet
for x, z, ankle in ((22.5, 20.0, 2.6), (7.5, 25.0, 2.7), (7.4, 4.6, 2.65)):
    chain(x, ankle, z)

# Foreman Dray's night-watchman, at the turn, under the second stone
WX, WZ, WYAW, WANKLE = 6.6, 12.4, 115.0, 2.95
hook = hang(WX, WZ, WYAW, WANKLE)
W_FRONT = _mv(_basis(WYAW), [-1.0, 0.0, 0.0])
# his belt, measured down him from the boot the chain's on, and then where that is once he's hung
BELT = _mv(_basis(0.0, LEAN, -90.0), [0.88, -0.13, -0.39])


def on_him(out, down, across, sx, sy, sz, color, **more):
    """A block hung on the watchman: `out` in front of his belt, `down` under it, `across` along it.
    It hangs plumb, the way a board on a cord does, and it turns when he turns."""
    p = _mv(_basis(WYAW), [BELT[0] - out, BELT[1] - down, BELT[2] + across])
    x, y, z = WX + p[0], WANKLE + p[1], WZ + p[2]
    c.box(x - sx / 2, y - sy / 2, z - sz / 2, x + sx / 2, y + sy / 2, z + sz / 2, color, yaw=WYAW, hung=hook, **more)
    return [x, y, z]


on_him(0.0, 0.0, 0.0, 0.05, 0.05, 0.07, IRON, metal=True)                  # the ring on his belt
on_him(0.03, 0.15, 0.0, 0.012, 0.30, 0.012, (0.42, 0.36, 0.26))            # the cord
BOARD = on_him(0.04, 0.46, 0.0, 0.024, 0.32, 0.24, tone(TIMBER))           # the board, past his chest
for i in range(6):                                                         # ruled for a night's rounds
    on_him(0.054, 0.35 + i * 0.045, 0.0, 0.004, 0.008, 0.19, CHALK)
for i in range(3):                                                         # and struck off as far as the middle of it
    on_him(0.055, 0.35 + i * 0.045, 0.06, 0.005, 0.036, 0.014, CHALK)

NUMBER = ("None", "One", "Two", "Three", "Four", "Five", "Six", "Seven", "Eight", "Nine", "Ten", "Eleven",
          "Twelve", "Thirteen", "Fourteen")
BEFORE = sum(1 for h in HUNG if h[2] > AZ0)                               # the ones you pass before it turns
SEE = ("%s of them before the hall turns, hung by the feet from staples let into the vault. The chains are newer "
       "than the stone. Each is cut the way {mission-body|the stevedore} was cut, four and one, and each is as "
       "white as the man in the {drowned-hold|Drowned Hold}. There is no blood under any of them. Nobody in the "
       "ward ever said that they were gone. Some of the hooks are empty." % NUMBER[BEFORE])
for i, h in enumerate(HUNG[:-1]):
    if (h[0], h[2]) in TRAPPED:
        continue   # nothing to read on a hook he's come down off
    # the one hung in the middle of the aisle is the one the no-hands drive reads
    name = "hung" if (h[0], h[2]) == (14.9, 22.1) else "hung.%d" % i
    c.clue(name, h[0], 0.9, h[2], "The hung", size=(0.9, 2.2, 0.9), yaw=-90, back=2.2, see=SEE)
c.clue("watchman", WX, 0.9, WZ, "The one with the tally-board", size=(0.9, 2.2, 0.9), yaw=WYAW, back=1.7,
       see="The tally-board is on his belt still, hanging past his chest on its cord. It is ruled for a night's "
           "rounds, and the rounds are struck off as far as the middle of the night and no further. Foreman Dray "
           "reported his night-watchman gone. He reported it twice, and then he stopped. This is where the man "
           "has been.")

c.place("east.door", AX1 - 1.4, 0.0, LANE, "spawn", yaw=90)
c.place("the.turn", 5.0, 0.0, 17.5, "spot")
c.place("watchman", WX + 1.4, 0.0, WZ + 0.9, "spot")
c.place("parlour.door", 1.6, 0.0, DOOR_Z, "door", yaw=-90)

c.camera("in at the door", [AX1 - 0.6, 1.66, LANE], [10.0, 1.9, LANE - 0.3], 66)
c.camera("down the north row", [23.5, 1.6, 17.6], [6.0, 2.0, 20.6], 62)
c.camera("among them", [16.6, 1.62, 23.4], [11.0, 1.7, 21.6], 70)
c.camera("the turn", [8.5, 1.66, 21.5], [4.5, 1.8, 9.0], 68)
c.camera("the watchman", [WX + W_FRONT[0] * 2.7 + 0.5, 1.6, WZ + W_FRONT[2] * 2.7], [WX, 1.9, WZ], 56)
c.camera("his board", [BOARD[0] + W_FRONT[0] * 0.8, BOARD[1] + 0.05, BOARD[2] + W_FRONT[2] * 0.8], BOARD, 40)
c.camera("the door", [5.6, 1.66, 9.4], [0.0, 1.5, DOOR_Z], 62)
c.camera("back down it", [2.2, 1.66, 26.5], [AX1, 2.0, 21.5], 70)
c.camera("up", [12.5, 1.4, 22.5], [12.5, H, 20.6], 86)
c.title = ("The Outfall", "The Hanging Hall", "")
# under the ward: the cave's air and its drips, not a room's
c.defaults = {"mood": "room", "bed": "underground", "music": "under"}

if __name__ == "__main__":
    c.write()
