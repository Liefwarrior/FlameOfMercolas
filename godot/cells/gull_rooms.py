#!/usr/bin/env python3
"""The Gull's guest floor -- four rooms over the taproom, up the stair by the hearth wall.

A passage down the middle under the eaves, two rooms either side of it, one bed in each and a
strongbox at the foot of the bed. The north-west room is the one Venn lets to whoever asks at the
counter. The other three are kept for the masters the house is named for, and what's in their boxes
is theirs. By day the chambermaid is up here doing the beds. After nine a master comes up to his.

    python cells/gull_rooms.py         writes licensed/scenes/gull_rooms.json
"""
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from roomkit import Room  # noqa: E402

c = Cell("gull_rooms")
H = 2.7                            # under the eaves
PW = 0.7                           # half the passage
X1 = 4.3                           # the outer walls
Z1 = 10.2                          # the south end
SPLIT = 5.15                       # between the north rooms and the south ones
r = Room(c, H, seed=47)
rng = random.Random(47)

OAK = (0.29, 0.195, 0.115)
OAK_D = (0.17, 0.115, 0.07)
OAK_L = (0.43, 0.295, 0.165)
BOARD = (0.335, 0.245, 0.155)
PLASTER = (0.71, 0.67, 0.57)
LINEN = (0.80, 0.77, 0.69)
WOOL = (0.36, 0.17, 0.12)          # a blanket the colour the Gull's sign was once
WOOL_B = (0.20, 0.24, 0.30)
IRON = r.IRON
RAIL = 0.95

# ================================================================ the floor and the shell
c.box(-X1 - 0.3, -0.5, -0.3, X1 + 0.3, -0.03, Z1 + 0.3, OAK_D)
x = -X1
while x < X1 - 0.01:
    z = -rng.uniform(0.0, 2.0)
    while z < Z1:
        z1 = z + rng.uniform(2.2, 3.8)
        c.box(x + 0.007, -0.2, max(z, 0.0) + 0.006, min(x + 0.28, X1) - 0.007, 0.0, min(z1, Z1) - 0.006,
              r.tone(BOARD, 0.03))
        z = z1
    x += 0.28


def wall(x0, z0, x1, z1, top=H):
    """Oak to the elbow, plaster over it."""
    c.box(x0, 0.0, z0, x1, RAIL, z1, OAK)
    c.box(x0, RAIL, z0, x1, top, z1, PLASTER)


wall(-X1 - 0.3, -0.3, X1 + 0.3, 0.0)              # north, over the plaza
wall(-X1 - 0.3, 0.0, -X1, Z1)                     # west
wall(X1, 0.0, X1 + 0.3, Z1)                       # east
wall(-X1 - 0.3, Z1, X1 + 0.3, Z1 + 0.3)           # south
c.box(-X1 - 0.3, H, -0.3, X1 + 0.3, H + 0.25, Z1 + 0.3, OAK_D)    # the ceiling
z = 0.4
while z < Z1:
    c.box(-X1, H - 0.14, z - 0.05, X1, H, z + 0.05, OAK_D)          # rafters' ties
    z += 0.9

# the passage walls, with a doorway into each room near its far end
DOORS = {"nw": (-1, 3.9), "sw": (-1, 9.0), "ne": (1, 3.9), "se": (1, 9.0)}
for side in (-1, 1):
    wx = side * PW
    gaps = sorted(at for s, at in DOORS.values() if s == side)
    u = 0.0
    for g in gaps:
        c.box(min(wx, wx + side * 0.1), 0.0, u, max(wx, wx + side * 0.1), H, g - 0.45, r.tone(PLASTER, 0.01))
        c.box(min(wx, wx + side * 0.1) - 0.02, 2.05, g - 0.45, max(wx, wx + side * 0.1) + 0.02, H, g + 0.45, OAK_D)
        u = g + 0.45
    c.box(min(wx, wx + side * 0.1), 0.0, u, max(wx, wx + side * 0.1), H, Z1, r.tone(PLASTER, 0.01))
# between the north rooms and the south ones
c.box(-X1, 0.0, SPLIT - 0.05, -PW - 0.1, H, SPLIT + 0.05, PLASTER)
c.box(PW + 0.1, 0.0, SPLIT - 0.05, X1, H, SPLIT + 0.05, PLASTER)

# ================================================================ the stair head
r.leaf(0.0, 0.0, wide=1.1, tall=2.2)
c.door("stair", 0.0, 0.0, 0.0, 0, to="gilded_gull", at="stair", label="Down to the taproom", wide=1.1, tall=2.2)
c.place("stair", 0.0, 0.0, 0.9, "spawn", yaw=180)
# no lanterns hung in here, there's not the headroom for one -- a candle on a bracket either end
for bz, glow in ((2.4, 1.4), (7.4, 1.2)):
    c.box(-PW + 0.1, 1.5, bz - 0.12, -PW + 0.3, 1.54, bz + 0.12, OAK)              # the bracket
    c.box(-PW + 0.1, 1.3, bz - 0.03, -PW + 0.13, 1.5, bz + 0.03, OAK)
    r.candle(-PW + 0.2, 1.54, bz, energy=glow, reach=5.0)


# ================================================================ four rooms
def room(key, side, z0, z1, blanket, lit):
    """A bed against the outer wall, its head to the north, and the strongbox across its foot."""
    zb = z0 + 0.35
    bx0, bx1 = (-X1 + 0.05, -X1 + 2.0) if side < 0 else (X1 - 2.0, X1 - 0.05)
    c.box(bx0, 0.0, zb, bx1, 0.34, zb + 0.95, OAK_D)                          # the frame
    c.box(bx0 + 0.04, 0.34, zb + 0.04, bx1 - 0.04, 0.5, zb + 0.91, LINEN)     # the tick
    kx0, kx1 = (bx0 + 0.5, bx1 - 0.04) if side < 0 else (bx0 + 0.04, bx1 - 0.5)
    c.box(kx0, 0.5, zb + 0.06, kx1, 0.55, zb + 0.89, blanket)               # the blanket, turned down
    hx0, hx1 = (bx0 - 0.04, bx0 + 0.06) if side < 0 else (bx1 - 0.06, bx1 + 0.04)
    c.box(hx0, 0.0, zb, hx1, 0.95, zb + 0.95, OAK)                           # the headboard
    px = bx0 + 0.32 if side < 0 else bx1 - 0.32
    c.box(px - 0.22, 0.5, zb + 0.12, px + 0.22, 0.62, zb + 0.83, LINEN)      # the bolster
    # the strongbox at the foot: iron-strapped oak, the lock on the side you come at it from
    fx = bx1 + 0.05 if side < 0 else bx0 - 0.55
    c.box(fx, 0.0, zb + 0.18, fx + 0.5, 0.42, zb + 0.78, OAK)
    c.box(fx - 0.01, 0.42, zb + 0.16, fx + 0.51, 0.46, zb + 0.80, OAK_D)
    for s in (zb + 0.3, zb + 0.66):
        c.box(fx - 0.012, 0.0, s - 0.03, fx + 0.512, 0.47, s + 0.03, IRON, metal=True)
    lx0 = fx + 0.48 if side < 0 else fx - 0.03
    c.box(lx0, 0.2, zb + 0.43, lx0 + 0.05, 0.34, zb + 0.53, IRON, metal=True)   # the lock plate
    # a stool and a candle on it
    sx = bx0 + 0.3 if side < 0 else bx1 - 0.3
    sz = zb + 1.35
    c.box(sx - 0.18, 0.0, sz - 0.18, sx + 0.18, 0.45, sz + 0.18, r.tone(OAK_L))
    r.candle(sx, 0.45, sz, lit=lit)
    # a window in the outer wall
    r.window((z0 + z1) / 2 + 0.6, -X1 if side < 0 else X1, "z", sill=1.1, wide=0.8, tall=1.0,
             into=1 if side < 0 else -1, energy=0.8, reach=4.5)
    name = "The %s room" % {"nw": "north-west", "sw": "south-west", "ne": "north-east", "se": "south-east"}[key]
    rx0, rx1 = (-X1, -PW) if side < 0 else (PW, X1)
    c.room(name, rx0, z0, rx1, z1)
    c.area(name, rx0, z0, rx1, z1)


room("nw", -1, 0.0, SPLIT, WOOL, False)            # yours, if you've paid for it
room("sw", -1, SPLIT, Z1, WOOL_B, False)
room("ne", 1, 0.0, SPLIT, WOOL_B, True)
room("se", 1, SPLIT, Z1, WOOL, True)               # the master who comes up at nine
c.area("The passage", -PW, 0.0, PW, Z1)

# ================================================================ who is up here
GOODWIFE = "SM_Gen_Chr_Peasent_Female_01"
HERO = "Chr_FantasyHero_Preset_%d"
c.person(GOODWIFE, 0.0, 0, 5.4, face=(0.0, 9.0), clip="stand", job="serf", call="Chambermaid", hours=(7, 21),
         beat=[((0.0, 3.9), 1), ((-1.6, 3.9), 8), ((0.0, 3.9), 1), ((0.0, 9.0), 1), ((1.6, 9.0), 8), ((0.0, 9.0), 1),
               ((0.0, 1.4), 4)], linger=10)
# the south-east room's the Kestrel's master's when he's ashore, and he's up in it of a night
c.person(HERO % 28, 2.1, 0, 7.0, face=(3.2, 6.2), clip="stand", name="Captain Ivo Wake", who="wake", job="maritime",
         call="Captain", hours=(21, 7))

c.title = ("The Docks of Granadad", "The Gull's guest floor", "")
c.defaults = {"mood": "room"}

c.camera("up the stair", [0.0, 1.66, 0.9], [0.0, 1.2, 9.5], 76)
c.camera("the north-west room", [-0.4, 1.6, 3.9], [-3.6, 0.5, 0.8], 70)
c.camera("the south-east room", [0.4, 1.6, 9.0], [3.6, 0.5, 6.0], 70)

if __name__ == "__main__":
    c.write()
