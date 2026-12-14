#!/usr/bin/env python3
"""The Drowned Hold -- the condemned warehouse at the top of the Gullet, where the trail ends.

You come in by the back door, into the dry corner Tolley sleeps in: the old tally room, low and
close, with the inner doors in its north wall. One leaf of those stands open. Past it is the main
floor, two storeys of dark with the roof gone in places. West, under the nailed cart doors, the
camp of whoever was using the place: bedrolls, a dice board, a lamp that is still burning. In the
middle, the long crate. East, the hoist, the place where the floor has gone through into the
undercellar, and what is hanging over it.

North is -z. The floor is y 0. The room's own origin is its north-west inside corner.

    python cells/drowned_hold.py        writes licensed/scenes/drowned_hold.json
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from roomkit import Room  # noqa: E402

c = Cell("drowned_hold")
W, D, H = 15.2, 8.6, 6.8            # the main floor: east-west, north-south, to the ties
CX0, CX1, CZ0, CZ1, CH = 3.8, 9.2, 8.9, 12.0, 2.9   # the dry corner and its ceiling
DOOR_X = 6.4                        # the back door, in the corner's south wall
IN0, IN1 = 5.3, 7.5                 # the inner doors' opening
GZ = 6.3                            # the cart doors, in the west wall
HX0, HX1, HZ0, HZ1 = 10.0, 13.2, 2.8, 5.8           # where the floor has gone
HOIST_X, HOIST_Z = 11.3, 4.3
UNDER = -3.6                        # the undercellar's floor

r = Room(c, H, seed=41)
r.STONE, r.STONE_D = (0.36, 0.355, 0.35), (0.23, 0.228, 0.225)
r.TIMBER, r.TIMBER_D = (0.27, 0.195, 0.13), (0.17, 0.122, 0.085)
STONE, STONE_D, TIMBER, TIMBER_D, IRON = r.STONE, r.STONE_D, r.TIMBER, r.TIMBER_D, r.IRON
rng = random.Random(41)
BOARD = (0.29, 0.235, 0.175)        # floor boards nine years under a bad roof
BOARD_NEW = (0.62, 0.50, 0.33)      # where one has snapped and shows its heart
SLATE = (0.10, 0.105, 0.115)
RUST = (0.42, 0.17, 0.06)
TICK = (0.50, 0.44, 0.30)
WOOL = (0.30, 0.28, 0.25)
SACKING = (0.36, 0.30, 0.20)
TALLOW = (0.84, 0.78, 0.63)
ASH = (0.20, 0.19, 0.18)
BONE = (0.72, 0.68, 0.58)
DUSK = (1.0, 0.70, 0.42)            # the low sun, through the cracks in the west doors
SKY = (0.62, 0.74, 1.0)             # the evening overhead, through the roof
COLD = (0.42, 0.78, 0.72)           # what comes up out of the floor
ICHOR = (0.015, 0.015, 0.02)


def tone(col, spread=0.12):
    k = 1.0 + rng.uniform(-spread, spread)
    return tuple(v * k for v in col)


# ================================================================ the shell
c.box(-0.4, 0.0, -0.4, 0.0, H + 2.6, CZ1 + 0.4, STONE)                    # west
c.box(W, 0.0, -0.4, W + 0.4, H + 2.6, CZ1 + 0.4, STONE)                   # east
c.box(-0.4, 0.0, -0.4, W + 0.4, H + 2.6, 0.0, STONE)                      # north
c.box(-0.4, 0.0, CZ1, W + 0.4, H + 2.6, CZ1 + 0.4, STONE)                 # south
# the partition between the floor and the back range, with the inner doors in it
c.box(0.0, 0.0, D, IN0, H + 2.6, CZ0, STONE)
c.box(IN1, 0.0, D, W, H + 2.6, CZ0, STONE)
c.box(IN0, 2.7, D, IN1, H + 2.6, CZ0, STONE)
# the back range either side of the corner is shut-up store and stays shut
c.box(0.0, 0.0, CZ0, CX0, H + 2.6, CZ1, STONE_D)
c.box(CX1, 0.0, CZ0, W, H + 2.6, CZ1, STONE_D)
c.box(CX0, CH, CZ0, CX1, H + 2.6, CZ1, TIMBER_D)                          # the corner's ceiling
for bz in (CZ0 + 0.9, CZ0 + 2.2):
    c.box(CX0, CH - 0.2, bz - 0.09, CX1, CH, bz + 0.09, TIMBER)
# a course of dressed stone at the foot of every wall, so the walls aren't one flat sheet
for x0, z0, x1, z1 in ((0.0, 0.0, W, 0.09), (0.0, 0.0, 0.09, D), (W - 0.09, 0.0, W, D), (0.0, D - 0.09, IN0, D),
                       (IN1, D - 0.09, W, D)):
    c.box(x0, 0.0, z0, x1, 1.05, z1, tone(STONE_D, 0.05))
    c.box(x0, 1.05, z0, x1, 1.13, z1, STONE)

# ---------------------------------------------------------------- the floor, board by board
c.box(-0.4, -0.5, -0.4, W + 0.4, -0.06, 0.0, STONE_D)                     # the wall heads it sits on
c.box(CX0, -0.5, CZ0, CX1, -0.02, CZ1, STONE_D)
r.flags(CX0, CZ0, CX1, CZ1, col=(0.27, 0.265, 0.26), course=0.8, length=0.95)   # the corner is on stone, which is why it's dry
c.box(IN0, -0.2, D, IN1, 0.0, CZ0, STONE_D)                               # the sill between
BW = 0.31
z = 0.0
row = 0
while z < D - 0.01:
    za = min(z + BW, D)
    x = -rng.uniform(0.0, 2.2)
    while x < W:
        xa = min(x + rng.uniform(2.6, 4.2), W)
        a, b = max(x, 0.0), xa
        # a board stops at the hole's edge, a little short or a little long of it
        if za > HZ0 and z < HZ1 and b > HX0 and a < HX1:
            if a < HX0:
                c.box(a + 0.006, -0.06, z + 0.006, HX0 + rng.uniform(-0.25, 0.3), 0.0, za - 0.006, tone(BOARD))
            if b > HX1:
                c.box(HX1 + rng.uniform(-0.3, 0.25), -0.06, z + 0.006, b - 0.006, 0.0, za - 0.006, tone(BOARD))
        elif b - a > 0.05:
            c.box(a + 0.006, -0.06, z + 0.006, b - 0.006, 0.0, za - 0.006, tone(BOARD))
        x = xa
    z = za
    row += 1
# under the boards: joists east-west, and the dark
for jz in [0.5 + 0.9 * i for i in range(10)]:
    if HZ0 - 0.2 < jz < HZ1 + 0.2:
        c.box(0.0, -0.3, jz - 0.09, HX0 + 0.15, -0.06, jz + 0.09, TIMBER_D)   # snapped off at the hole
        c.box(HX1 - 0.1, -0.3, jz - 0.09, W, -0.06, jz + 0.09, TIMBER_D)
    else:
        c.box(0.0, -0.3, jz - 0.09, W, -0.06, jz + 0.09, TIMBER_D)
c.box(0.0, -0.9, 0.0, HX0 - 0.25, -0.3, D, SLATE)                         # nothing to see under the rest of it
c.box(HX1 + 0.25, -0.9, 0.0, W, -0.3, D, SLATE)
c.box(HX0 - 0.25, -0.9, 0.0, HX1 + 0.25, -0.3, HZ0 - 0.25, SLATE)
c.box(HX0 - 0.25, -0.9, HZ1 + 0.25, HX1 + 0.25, -0.3, D, SLATE)

# ---------------------------------------------------------------- where it has gone through
c.box(HX0 - 0.6, UNDER - 0.4, HZ0 - 0.6, HX1 + 0.6, UNDER, HZ1 + 0.6, (0.05, 0.055, 0.06))      # the undercellar floor, wet
for x0, z0, x1, z1 in ((HX0 - 0.6, HZ0 - 0.6, HX0 - 0.25, HZ1 + 0.6), (HX1 + 0.25, HZ0 - 0.6, HX1 + 0.6, HZ1 + 0.6),
                       (HX0 - 0.6, HZ0 - 0.6, HX1 + 0.6, HZ0 - 0.25), (HX0 - 0.6, HZ1 + 0.25, HX1 + 0.6, HZ1 + 0.6)):
    c.box(x0, UNDER, z0, x1, -0.3, z1, (0.085, 0.09, 0.095))              # its walls, sweating
# boards that went down with it and the ones still hanging on by a nail
for i in range(9):
    bx = rng.uniform(HX0 + 0.3, HX1 - 0.3)
    bz = rng.uniform(HZ0 + 0.3, HZ1 - 0.3)
    c.box(bx - rng.uniform(0.5, 1.1), UNDER, bz - 0.15, bx + rng.uniform(0.5, 1.1), UNDER + 0.06, bz + 0.15, tone(BOARD),
          yaw=rng.uniform(0, 180), roll=rng.uniform(-6, 6))


def hang(edge_x, bz, ln, drop, side):
    """A board still nailed at the hole's edge, its free end gone down. `side` is +1 at the west edge."""
    a = math.radians(drop)
    cx = edge_x + side * (ln / 2) * math.cos(a)
    cy = -0.03 - (ln / 2) * math.sin(a)
    c.box(cx - ln / 2, cy - 0.03, bz - 0.15, cx + ln / 2, cy + 0.03, bz + 0.15, tone(BOARD), roll=-side * drop)


for bz, ln, drop in ((HZ0 + 0.35, 1.1, 38), (HZ0 + 1.0, 0.7, 55), (HZ0 + 1.9, 1.3, 30), (HZ1 - 0.5, 0.9, 47)):
    hang(HX0 - 0.2, bz, ln, drop, 1)
for bz, ln, drop in ((HZ0 + 0.6, 0.9, 42), (HZ0 + 1.6, 1.2, 33), (HZ1 - 0.9, 0.8, 58)):
    hang(HX1 + 0.2, bz, ln, drop, -1)
for jz in (HZ0 + 0.7, HZ1 - 0.7):                                         # two joists down in it, one end still up
    c.box(HX0 + 0.1, UNDER + 0.2, jz - 0.09, HX1 - 0.4, UNDER + 0.44, jz + 0.09, TIMBER_D, roll=-32, yaw=rng.uniform(-8, 8))
for jz in (HZ0 + 0.5, HZ0 + 1.4, HZ0 + 2.3):                              # the pale ends where they broke
    c.box(HX0 + 0.13, -0.29, jz - 0.085, HX0 + 0.16, -0.07, jz + 0.085, BOARD_NEW)
c.lamp(HX0 + 1.9, UNDER + 1.2, HZ0 + 1.6, color=COLD, energy=1.5, reach=5.5, shadow=False, fall=0.9)
# nobody walks into it
for x0, z0, x1, z1 in ((HX0 - 0.3, HZ0 - 0.3, HX0 - 0.22, HZ1 + 0.3), (HX1 + 0.22, HZ0 - 0.3, HX1 + 0.3, HZ1 + 0.3),
                       (HX0 - 0.3, HZ0 - 0.3, HX1 + 0.3, HZ0 - 0.22), (HX0 - 0.3, HZ1 + 0.22, HX1 + 0.3, HZ1 + 0.3)):
    c.box(x0, 0.0, z0, x1, 1.25, z1, STONE, unseen=True)

# ---------------------------------------------------------------- posts, ties, and what's left of the roof
POSTS_X, POSTS_Z = (3.8, 7.6, HOIST_X), (2.6, 6.0)
for px in POSTS_X:
    for pz in POSTS_Z:
        c.box(px - 0.16, 0.0, pz - 0.16, px + 0.16, H, pz + 0.16, TIMBER)
        c.box(px - 0.22, 0.0, pz - 0.22, px + 0.22, 0.32, pz + 0.22, STONE_D)          # a stone pad
        for s in (-1, 1):
            c.box(px - 0.07, H - 1.2, pz + s * 0.62 - 0.07, px + 0.07, H - 0.2, pz + s * 0.62 + 0.07, TIMBER, pitch=s * 36)
    c.box(px - 0.15, H - 0.36, 0.0, px + 0.15, H, D, TIMBER)                # the tie over them
for pz in POSTS_Z:
    c.box(0.0, H, pz - 0.12, W, H + 0.24, pz + 0.12, TIMBER_D)              # plates along the post heads
# the roof: slate on boards, and the sky where it has slid
HOLES = [(11.0, 3.2, 12.9, 5.0), (2.2, 5.6, 3.3, 6.9), (6.7, 6.7, 7.5, 7.5), (13.6, 7.0, 14.5, 7.9)]
RY = H + 2.3
step = 0.95
x = 0.0
while x < W - 0.01:
    xa = min(x + step, W)
    z = 0.0
    while z < D - 0.01:
        za = min(z + step, D)
        gone = any(xa > h[0] and x < h[2] and za > h[1] and z < h[3] for h in HOLES)
        if gone:
            c.box(x, RY + 0.12, z, xa, RY + 0.16, za, SKY, glow=1.7)        # the evening, through it
        else:
            c.box(x, RY, z, xa, RY + 0.1, za, tone(SLATE, 0.2))
        z = za
    x = xa
for rz in [0.7 + 1.3 * i for i in range(7)]:                               # rafters under the slates
    c.box(0.0, RY - 0.16, rz - 0.06, W, RY, rz + 0.06, TIMBER_D)
# each hole lets a shaft down; the big one comes down on the hoist and goes on into the cellar
c.spot((11.95, RY + 0.05, 4.1), (HOIST_X + 0.35, UNDER, HOIST_Z), color=SKY, energy=11.0, reach=17.0, angle=17, fall=0.35)
c.spot((2.75, RY + 0.05, 6.25), (3.0, 0.0, 6.9), color=SKY, energy=5.0, reach=13.0, angle=11, fall=0.35, shadow=False)
# this one slants in from the south and lands in the long crate: on the straw, and up the scored side.
# It starts under the rafters, and its line misses the plate and the tie on the way down.
c.spot((7.1, RY - 0.25, 7.4), (6.5, 0.35, 4.2), color=SKY, energy=8.0, reach=13.5, angle=9, fall=0.35)
c.spot((14.05, RY + 0.05, 7.45), (13.8, 0.0, 7.3), color=SKY, energy=4.5, reach=13.0, angle=10, fall=0.35, shadow=False)
# and what all that sky does to the rest of the room, which is not much
c.lamp(8.4, 5.6, 4.3, color=SKY, energy=1.1, reach=15.0, shadow=False, fall=0.45)
# slates and a rafter end that came down under the big hole and missed the floor's edge
for i in range(7):
    sx, sz = rng.uniform(8.6, 9.8), rng.uniform(2.6, 6.2)
    c.box(sx - 0.2, 0.0, sz - 0.14, sx + 0.2, 0.025, sz + 0.14, tone(SLATE, 0.25), yaw=rng.uniform(0, 180))
c.put("SM_Env_SpiderWeb_01", 0.0, H - 2.0, 0.0, scale=0.4, ghost=True)                  # it spans +x, up, +z from a corner
c.put("SM_Env_SpiderWeb_01", W, H - 2.3, 0.0, yaw=-90, scale=0.46, ghost=True)
c.put("SM_Env_SpiderWeb_01", 0.0, 0.0, D, yaw=90, scale=0.3, ghost=True)

# ================================================================ the cart doors, from inside
c.box(0.0, 0.0, GZ - 1.75, 0.1, 3.5, GZ + 1.75, TIMBER_D)                   # the leaves
c.box(0.0, 3.5, GZ - 2.0, 0.22, 3.84, GZ + 2.0, TIMBER)                     # the lintel
for s in (-1, 1):
    c.box(0.0, 0.0, GZ + s * 1.88 - 0.13, 0.22, 3.5, GZ + s * 1.88 + 0.13, TIMBER)
for by in (0.5, 1.7, 2.9):                                                 # ledges
    c.box(0.1, by, GZ - 1.72, 0.17, by + 0.16, GZ + 1.72, TIMBER)
for s in (-1, 1):                                                          # a brace on each leaf
    c.box(0.1, 0.6, GZ + s * 0.86 - 0.07, 0.16, 2.95, GZ + s * 0.86 + 0.07, TIMBER, pitch=s * 30)
c.box(0.1, 1.2, GZ - 1.6, 0.3, 1.36, GZ + 1.6, TIMBER)                      # the bar, still in its irons
for s in (-1, 1):
    c.box(0.1, 1.12, GZ + s * 1.3 - 0.05, 0.34, 1.44, GZ + s * 1.3 + 0.05, IRON)
c.box(0.095, 0.0, GZ - 0.012, 0.105, 3.5, GZ + 0.012, DUSK, glow=1.6)       # the evening between the leaves
c.box(0.095, 0.06, GZ + 0.62, 0.105, 0.52, GZ + 0.66, DUSK, glow=2.2)       # and through the split, low down
c.lamp(0.7, 0.5, GZ + 0.6, color=DUSK, energy=0.5, reach=3.0, shadow=False)

# ================================================================ the camp, in the north-west
LX, LZ = POSTS_X[0] - 0.9, 1.5                                              # the lamp, on a line from the rafters
r.lantern(LX, 2.95, LZ, energy=3.4, reach=10.0, top=RY)                     # it hangs 1.17 from its ring
c.put("SM_Prop_Barrel_01", 2.9, 0, 1.9, yaw=30)                             # a cask for a table
c.put("SM_Prop_Mug_01", 2.85, 0.91, 1.95, yaw=120, scale=0.5, ghost=True)
ROLLS = [(0.95, 0.75, 86), (0.95, 1.75, 92), (0.95, 2.75, 88), (2.0, 0.6, 2), (3.4, 0.6, -4)]
for i, (bx, bz, yaw) in enumerate(ROLLS):
    long_x = abs(yaw) > 45
    hx, hz = (0.9, 0.36) if long_x else (0.36, 0.9)
    c.box(bx - hx, 0.0, bz - hz, bx + hx, 0.07, bz + hz, tone(TICK, 0.08), yaw=rng.uniform(-5, 5))
    c.box(bx - hx * 0.8, 0.07, bz - hz * 0.9, bx + hx * 0.55, 0.12, bz + hz * 0.9, tone(WOOL, 0.1), yaw=rng.uniform(-14, 14))
c.box(4.3, 0.0, 0.3, 4.56, 0.25, 1.05, tone(TICK, 0.08), yaw=8)             # one never untied
for tz in (0.48, 0.86):
    c.box(4.29, 0.0, tz - 0.02, 4.57, 0.257, tz + 0.02, (0.20, 0.16, 0.10), yaw=8)
c.box(1.9, 0.0, 1.7, 2.5, 0.03, 2.3, TIMBER)                                # the dice board
for dx, dz in ((2.1, 1.95), (2.27, 2.08), (2.2, 1.86)):
    c.box(dx - 0.02, 0.03, dz - 0.02, dx + 0.02, 0.07, dz + 0.02, BONE, yaw=rng.uniform(0, 90))
c.put("SM_Prop_Mug_01", 1.75, 0, 2.2, yaw=40, scale=0.5)
c.put("SM_Prop_Mug_01", 2.55, 0.035, 1.75, yaw=200, scale=0.5, roll=90)     # one on its side
c.put("SM_Gen_Prop_Food_Bread_01", 2.62, 0, 2.25, yaw=25, scale=0.6)
c.put("SM_Prop_Dwarf_Chair_Stool_01", 3.1, 0.22, 3.3, yaw=40, roll=90)      # a stool kicked over
c.put("SM_Prop_Dwarf_Chair_Stool_01", 1.75, 0, 2.95, yaw=10)
for i, bx in enumerate((0.75, 1.35)):                                       # boots, stood where their owners left them
    c.box(bx - 0.05, 0.0, 3.5, bx + 0.05, 0.26, 3.62, (0.09, 0.07, 0.05))
    c.box(bx - 0.05, 0.0, 3.62, bx + 0.05, 0.1, 3.8, (0.09, 0.07, 0.05))
# the hacksaw, half under the nearest roll
SX, SZ = 3.95, 1.32
c.box(SX - 0.02, 0.02, SZ - 0.26, SX + 0.0, 0.06, SZ + 0.26, RUST, yaw=24)             # the blade
c.box(SX + 0.07, 0.02, SZ - 0.27, SX + 0.09, 0.06, SZ + 0.27, IRON, yaw=24)            # the back of the frame
c.box(SX - 0.02, 0.02, SZ + 0.24, SX + 0.09, 0.06, SZ + 0.27, IRON, yaw=24)
c.box(SX - 0.02, 0.02, SZ - 0.27, SX + 0.09, 0.06, SZ - 0.24, IRON, yaw=24)
c.clue("bedrolls", 3.4, 0.0, 1.0, "The camp", size=(2.6, 0.7, 1.6), yaw=0,
       see="Five beds made up along the wall, and a sixth roll never untied. Dice on a board, in the middle of a throw. "
           "The bread has gone hard and has not yet gone green. They left their boots. The lamp over it all is burning, "
           "and somebody has trimmed the wick since. Under the nearest bed, pushed well in, a hacksaw. The teeth "
           "are red. It is not blood, it is rust, the wet orange rust of iron that stands in salt water. There is "
           "{the-outfall|one piece of iron} like that in this ward that a man would want to cut.")
# what they were here to mind: oil, and the goods
for bx, bz, yw in ((5.2, 0.55, 0), (5.95, 0.6, 40), (5.5, 1.25, 80)):
    c.put("SM_Prop_Barrel_01", bx, 0, bz, yaw=yw)
c.put("SM_Prop_Barrel_Small_01", 6.1, 0, 1.35, yaw=15)
c.put("SM_Prop_Crate_Stack_01", 9.2, 0, 0.72, yaw=0)                        # it reaches -1.66..0.58 in x, -0.58..1.64 in z
c.put("SM_Prop_Crate_01", 6.9, 0, 0.75, yaw=12)
c.put("SM_Gen_Prop_Sack_Stack_02", 1.0, 0, 8.0, yaw=180)
c.put("SM_Gen_Prop_Sack_Stack_01", 2.6, 0, 8.05, yaw=170)
c.put("SM_Prop_Crate_Stack_01", 3.0, 0, 7.9, yaw=180)
c.put("SM_Prop_Barrel_Stack_01", 13.2, 0, 8.1, yaw=0)                       # it reaches 1.66 either way along x
c.put("SM_Prop_Crate_Broken_01", 10.4, 0, 7.9, yaw=30)
c.put("SM_Prop_Crate_01", 14.2, 0, 0.9, yaw=-8)
c.put("SM_Prop_Barrel_Broken_01", 13.2, 0, 1.0, yaw=60)

# ================================================================ the long crate
KX, KZ, KYAW = 6.5, 4.2, 14
KL, KW, KH = 2.5, 0.78, 0.72                                               # longer than a man


def crate_box(x0, y0, z0, x1, y1, z1, col, **kw):
    """A block in the crate's own frame: x along it, z across, turned with it."""
    cx, cz = (x0 + x1) / 2, (z0 + z1) / 2
    a = math.radians(KYAW)
    wx = KX + cx * math.cos(a) + cz * math.sin(a)
    wz = KZ - cx * math.sin(a) + cz * math.cos(a)
    hx, hz = abs(x1 - x0) / 2, abs(z1 - z0) / 2
    c.box(wx - hx, y0, wz - hz, wx + hx, y1, wz + hz, col, yaw=KYAW + kw.pop("yaw", 0), **kw)


crate_box(-KL / 2, 0.0, -KW / 2, KL / 2, 0.05, KW / 2, tone(TIMBER, 0.05))                     # the bottom
for s in (-1, 1):
    crate_box(-KL / 2, 0.05, s * KW / 2 - 0.02, KL / 2, KH, s * KW / 2 + 0.02, tone(TIMBER, 0.06))   # the sides
    crate_box(s * KL / 2 - 0.02, 0.05, -KW / 2, s * KL / 2 + 0.02, KH, KW / 2, tone(TIMBER, 0.06))   # the ends
for sx in (-0.85, 0.0, 0.85):                                              # three straps of iron, whole
    for s in (-1, 1):
        crate_box(sx - 0.045, 0.0, s * KW / 2 + (0.02 if s > 0 else -0.032), sx + 0.045, KH + 0.01,
                  s * KW / 2 + (0.032 if s > 0 else -0.02), IRON, metal=True)
crate_box(-KL / 2 + 0.05, 0.05, -KW / 2 + 0.03, KL / 2 - 0.05, 0.12, KW / 2 - 0.03, (0.44, 0.38, 0.22))     # straw, pressed flat
crate_box(-0.7, 0.12, -0.2, 0.75, 0.125, 0.16, (0.33, 0.28, 0.16))                              # the shape that lay in it
# four and four, raked along the inside of both long sides, none of them straight and deepest at the head
for i, (x0, x1, gy, tilt) in enumerate(((-1.12, -0.2, 0.52, -4), (-1.08, 0.1, 0.43, -2), (-1.15, -0.35, 0.33, 3),
                                        (-1.0, 0.3, 0.24, -5))):
    crate_box(x0, gy - 0.016, -KW / 2 + 0.02, x1, gy + 0.016, -KW / 2 + 0.026, BOARD_NEW, roll=tilt)
    crate_box(x0 + 0.1, gy - 0.02, KW / 2 - 0.026, x1 - 0.15, gy + 0.012, KW / 2 - 0.02, BOARD_NEW, roll=-tilt)
crate_box(-KL / 2 + 0.06, 0.05, KW / 2 - 0.1, -KL / 2 + 0.2, 0.123, KW / 2 - 0.03, ICHOR)       # black, in the seams
crate_box(-0.3, 0.05, -KW / 2 + 0.03, 0.2, 0.123, -KW / 2 + 0.07, ICHOR)
# the lid, levered off and lying against it, and the bar that did it
crate_box(-KL / 2 + 0.1, 0.0, -KW / 2 - 0.98, KL / 2 + 0.1, 0.05, -KW / 2 - 0.2, tone(TIMBER, 0.05), yaw=7)
for sx in (-0.75, 0.1, 0.95):
    crate_box(sx - 0.045, 0.05, -KW / 2 - 0.98, sx + 0.045, 0.06, -KW / 2 - 0.2, IRON, yaw=7, metal=True)
crate_box(KL / 2 - 0.3, 0.0, KW / 2 + 0.3, KL / 2 + 0.65, 0.035, KW / 2 + 0.35, IRON, yaw=-28, metal=True)
c.clue("crate", KX, 0.0, KZ, "The long crate", size=(2.9, 0.9, 0.8), yaw=KYAW, back=0.45,   # you stand over it
       see="A crate longer than a man, strapped with iron in three places. The straps are whole. The lid has been "
           "levered off and the bar lies where it was dropped. Inside, both long sides are {harls-yard|scored}, four "
           "cuts and four, and deepest at one end. Straw, pressed flat in the shape of something that lay on its side "
           "with its knees drawn up. In the seams of the boards there is a little {black-ichor|black} that has not dried.")

# ================================================================ the hoist, and the second man
BEAM_Y = 5.3
c.box(HOIST_X - 0.13, BEAM_Y, POSTS_Z[0], HOIST_X + 0.13, BEAM_Y + 0.3, POSTS_Z[1], TIMBER)     # the hoist beam, post to post
for pz in POSTS_Z:
    c.box(HOIST_X - 0.2 - 0.02, BEAM_Y - 0.5, pz - 0.07, HOIST_X - 0.2 + 0.12, BEAM_Y + 0.1, pz + 0.07, TIMBER, roll=40)
c.box(HOIST_X - 0.07, BEAM_Y - 0.3, HOIST_Z - 0.15, HOIST_X + 0.07, BEAM_Y, HOIST_Z + 0.15, IRON, metal=True)       # the block
ANKLE_Y = BEAM_Y - 0.3 - 2.2
c.put("SM_Gen_Prop_Chain_01", HOIST_X, BEAM_Y - 0.28, HOIST_Z, ghost=True)                    # the fall: it hangs 2.25
c.box(HOIST_X - 0.07, ANKLE_Y - 0.06, HOIST_Z - 0.07, HOIST_X + 0.07, ANKLE_Y + 0.04, HOIST_Z + 0.07, IRON, metal=True)  # the hook
# the hauling part, down to its cleat on the post
TOP_Z, CLEAT_Z, CLEAT_Y = HOIST_Z + 0.15, POSTS_Z[1] - 0.18, 1.3
run, rise = CLEAT_Z - TOP_Z, BEAM_Y - 0.15 - CLEAT_Y
ln, my, mz = math.hypot(run, rise), (BEAM_Y - 0.15 + CLEAT_Y) / 2, (TOP_Z + CLEAT_Z) / 2
c.box(HOIST_X - 0.015, my - ln / 2, mz - 0.015, HOIST_X + 0.015, my + ln / 2, mz + 0.015, IRON,
      pitch=-math.degrees(math.atan2(run, rise)))
c.box(HOIST_X - 0.05, CLEAT_Y - 0.1, CLEAT_Z - 0.02, HOIST_X + 0.05, CLEAT_Y + 0.1, CLEAT_Z + 0.04, IRON, metal=True)
# he lies along x in the kit, feet at -1.03 and head at +0.71: rolled over, that is feet up
c.put("SM_Prop_DeadBody_Nomad_01", HOIST_X, ANKLE_Y - 1.0, HOIST_Z - 0.17, yaw=14, roll=-90, ghost=True)   # the one foot, under the hook
c.clue("hung", HOIST_X, 0.9, HOIST_Z, "The man on the hoist", lead="drowned-hold", size=(0.9, 2.3, 0.7), yaw=-90)

# ================================================================ the inner doors
c.box(IN0 - 0.14, 0.0, D - 0.05, IN0, 2.7, CZ0 + 0.05, TIMBER)              # the frame
c.box(IN1, 0.0, D - 0.05, IN1 + 0.14, 2.7, CZ0 + 0.05, TIMBER)
c.box(IN0 - 0.14, 2.56, D - 0.05, IN1 + 0.14, 2.74, CZ0 + 0.05, TIMBER)
MID = (IN0 + IN1) / 2
c.box(IN0, 0.0, D + 0.1, MID, 2.56, D + 0.17, TIMBER_D)                      # the leaf that is shut
for by in (0.4, 1.3, 2.2):
    c.box(IN0, by, D + 0.17, MID, by + 0.1, D + 0.2, IRON)
c.box(IN0 + 0.04, 0.0, D + 0.171, MID - 0.03, 0.022, D + 0.178, (1.0, 0.62, 0.30), glow=1.4)     # the lamp, under it
# the leaf that is not: thrown right back against the wall, so the doorway shows you the floor
c.box(IN1 + 0.02, 0.0, D - 0.225, IN1 + 1.12, 2.56, D - 0.155, TIMBER_D, yaw=5)
for by in (0.4, 1.3, 2.2):
    c.box(IN1 + 0.02, by, D - 0.255, IN1 + 1.12, by + 0.1, D - 0.225, IRON, yaw=5)

# ================================================================ the dry corner
r.leaf(DOOR_X, CZ1, wide=1.3, tall=2.3, into=-1)
c.door("out", DOOR_X, 0.0, CZ1, 180, to="east_end", at="hold.back", label="The Gullet", leads=["the-outfall"],
       wide=1.3, tall=2.3)
c.place("door", DOOR_X, 0.0, CZ1 - 1.1, "spawn", yaw=0)
c.box(DOOR_X - 0.55, 0.0, CZ1 - 0.012, DOOR_X + 0.55, 0.03, CZ1 - 0.002, DUSK, glow=1.5)       # the evening, under it
r.window(8.2, CZ1, "x", sill=1.75, wide=0.6, tall=0.7, into=-1, color=SKY, energy=1.6, reach=6.0, shadow=False)
# two beds: one kept, one not
c.box(CX0 + 0.1, 0.0, CZ0 + 0.3, CX0 + 0.95, 0.14, CZ0 + 2.2, tone(TICK, 0.05))                 # straw in sacking, squared off
c.box(CX0 + 0.14, 0.14, CZ0 + 0.9, CX0 + 0.9, 0.19, CZ0 + 2.15, tone(WOOL, 0.05))
c.box(CX0 + 0.2, 0.14, CZ0 + 0.36, CX0 + 0.85, 0.24, CZ0 + 0.78, SACKING)                       # a coat for a pillow
c.box(CX1 - 1.0, 0.0, CZ1 - 2.1, CX1 - 0.12, 0.1, CZ1 - 0.25, tone(TICK, 0.05), yaw=6)          # the other one's
c.box(CX1 - 0.95, 0.1, CZ1 - 1.6, CX1 - 0.2, 0.18, CZ1 - 0.5, tone(WOOL, 0.08), yaw=-11)
# a hearth of four bricks, cold, and what they own
HX, HZ = CX0 + 2.2, CZ0 + 1.9
for dx, dz, yw in ((-0.22, 0.0, 90), (0.22, 0.0, 90), (0.0, -0.22, 0), (0.0, 0.22, 0)):
    c.box(HX + dx - 0.17, 0.0, HZ + dz - 0.06, HX + dx + 0.17, 0.11, HZ + dz + 0.06, tone((0.36, 0.17, 0.11), 0.1), yaw=yw)
c.box(HX - 0.16, 0.0, HZ - 0.16, HX + 0.16, 0.03, HZ + 0.16, ASH)
c.put("SM_Prop_Camp_Pot_01", HX + 0.55, 0, HZ - 0.3, yaw=30, scale=0.6)
c.put("SM_Prop_Mug_01", CX0 + 1.15, 0, CZ0 + 0.5, yaw=70, scale=0.5)
c.box(CX0 + 1.1, 0.0, CZ0 + 0.75, CX0 + 1.3, 0.02, CZ0 + 0.95, IRON)                            # a saucer of tallow
r.candle(CX0 + 1.2, 0.02, CZ0 + 0.85, tall=0.09, energy=1.0, reach=4.2)
c.put("SM_Gen_Prop_Sack_01", CX1 - 0.4, 0, CZ0 + 0.4, yaw=20)
# a shelf of nothing much over the kept bed
c.box(CX0, 1.5, CZ0 + 0.5, CX0 + 0.2, 1.54, CZ0 + 1.7, TIMBER)
c.box(CX0 + 0.04, 1.54, CZ0 + 0.7, CX0 + 0.14, 1.7, CZ0 + 0.8, TALLOW)
c.box(CX0 + 0.03, 1.54, CZ0 + 1.2, CX0 + 0.17, 1.6, CZ0 + 1.5, (0.24, 0.27, 0.36))
c.clue("corner", CX0 + 0.6, 0.0, CZ0 + 1.2, "The dry corner", size=(1.2, 0.5, 2.0), yaw=90,
       see="Straw in sacking, squared off, and a blanket folded on it the way a man folds one who was taught to. A "
           "saucer of tallow. The other bed across the room is a heap. From where the pillow is you would lie looking "
           "straight at the foot of the inner doors.")

c.place("corner", DOOR_X, 0.0, CZ0 + 1.6, "spot", site="K13")
c.place("inner.doors", 6.95, 0.0, D - 0.9, "door", site="K13")
c.place("floor", 7.0, 0.0, 6.4, "spot", site="K13")
c.place("camp", 3.6, 0.0, 2.9, "spot", site="K13")
c.place("crate", 6.2, 0.0, 5.7, "spot", site="K13")
c.place("edge", 9.2, 0.0, 4.3, "spot", site="K13")
c.place("far.side", 14.2, 0.0, 4.4, "spot", site="K13")

c.camera("in at the back door", [DOOR_X, 1.66, CZ1 - 0.5], [6.9, 1.2, D - 0.5], 72)
c.camera("the dry corner", [CX1 - 0.5, 1.6, CZ1 - 0.5], [CX0 + 0.8, 0.3, CZ0 + 1.0], 72)
c.camera("through the inner doors", [6.95, 1.66, D + 0.15], [11.0, 2.4, 4.3], 74)
c.camera("the floor", [6.6, 1.7, 7.9], [10.4, 2.3, 3.9], 78)
c.camera("the camp", [5.6, 1.66, 3.9], [1.9, 0.5, 1.4], 70)
c.camera("the long crate", [7.1, 1.66, 6.3], [KX, 0.3, KZ], 62)
c.camera("the hoist", [8.3, 1.66, 5.7], [HOIST_X, 2.6, HOIST_Z], 66)
c.camera("the man on the hoist", [9.2, 1.66, 4.1], [HOIST_X, 2.0, HOIST_Z], 60)
c.camera("where it has gone through", [9.5, 1.75, 3.1], [HOIST_X + 0.5, -2.6, HOIST_Z + 0.5], 74)
c.camera("the cart doors from inside", [4.6, 1.66, 5.4], [0.0, 1.6, GZ], 66)
c.camera("from the far side", [14.3, 1.7, 7.3], [6.0, 1.6, 2.6], 76)
c.camera("up", [7.6, 1.5, 4.3], [9.5, RY, 4.0], 84)
c.title = ("The Docks of Granadad", "The Drowned Hold", "")
c.defaults = {"mood": "room"}

if __name__ == "__main__":
    c.write()
