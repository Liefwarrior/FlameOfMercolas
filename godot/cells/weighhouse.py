#!/usr/bin/env python3
"""The Weighhouse -- the Harbormaster's hall, behind the big door at the foot of Saltgate Rise.

One room. You come in through the north wall off the quay. The public floor is stone: the great
balance, and bonded cargo waiting on a stamp. Past the rail the floor is boards and a step up, and
that end is Crell's: his desk with the berth ledger open on it, the wall of manifests behind him,
and two clerks' desks, one of which nobody has sat at for a while.

    python cells/weighhouse.py        writes licensed/scenes/weighhouse.json
"""
import os
import math
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402

c = Cell("weighhouse")
rng = random.Random(41)

W, D, H = 5.0, 13.0, 4.4          # half the width, the depth, the ceiling
RAIL_Z, DAIS = 8.6, 0.28          # where the boards start, and how far up they are

STONE = (0.40, 0.385, 0.365)
STONE_D = (0.25, 0.24, 0.23)
PLASTER = (0.66, 0.59, 0.47)
TIMBER = (0.27, 0.19, 0.12)
TIMBER_D = (0.16, 0.11, 0.075)
BOARD = (0.36, 0.26, 0.17)
IRON = (0.13, 0.125, 0.12)
BRASS = (0.86, 0.62, 0.22)
PAPER = (0.84, 0.78, 0.63)
VELLUM = (0.74, 0.66, 0.50)
WAX = (0.55, 0.10, 0.08)
DAY = (1.0, 0.80, 0.52)           # the low sun on the quay, through glass


def tone(col, spread=0.035):
    k = 1.0 + rng.uniform(-spread, spread) * 3
    return tuple(max(0.0, v * k) for v in col)


# ================================================================ the shell
c.box(-W - 0.5, -0.5, -0.5, W + 0.5, -0.03, D + 0.5, STONE_D)            # what shows between the flags
z = 0.0
row = 0
while z < RAIL_Z - 0.01:                                                 # flags on the public floor
    z1 = min(z + 1.2, RAIL_Z)
    x = -W - (0.62 if row % 2 else 0.0)
    while x < W:
        x1 = min(x + 1.25, W)
        if x1 - max(x, -W) > 0.05:
            c.box(max(x, -W) + 0.012, -0.2, z + 0.012, x1 - 0.012, 0.0, z1 - 0.012, tone(STONE, 0.03))
        x = x1
    z = z1
    row += 1
z = RAIL_Z                                                               # boards past the rail
while z < D - 0.01:
    z1 = min(z + 0.36, D)
    c.box(-W, 0.0, z + 0.006, W, DAIS, z1 - 0.006, tone(BOARD, 0.04))
    z = z1
for i in range(2):                                                       # two low steps up
    c.box(-1.5, 0.0, RAIL_Z - 0.26 * (2 - i), 1.5, DAIS * (i + 1) / 3, RAIL_Z, BOARD)


def wall(x0, z0, x1, z1):
    """Stone to the height of a man's belt, lime above it."""
    c.box(x0, 0.0, z0, x1, 1.25, z1, STONE)
    c.box(x0, 1.25, z0, x1, H + 0.3, z1, PLASTER)


wall(-W - 0.4, -0.4, W + 0.4, 0.0)        # north, the quay side
wall(-W - 0.4, D, W + 0.4, D + 0.4)       # south
wall(-W - 0.4, 0.0, -W, D)                # west, the Rise
wall(W, 0.0, W + 0.4, D)                  # east
c.box(-W, 1.2, 0.0, W, 1.3, 0.05, STONE_D)          # the plinth's lip, all the way round
c.box(-W, 1.2, D - 0.05, W, 1.3, D, STONE_D)
c.box(-W, 1.2, 0.0, -W + 0.05, 1.3, D, STONE_D)
c.box(W - 0.05, 1.2, 0.0, W, 1.3, D, STONE_D)

# the roof: boards, and tie beams across the width every couple of strides
c.box(-W - 0.4, H, -0.4, W + 0.4, H + 0.3, D + 0.4, TIMBER_D)
TIES = [0.9, 3.0, 5.1, 7.2, RAIL_Z + 0.1, 10.9, 12.6]
for tz in TIES:
    c.box(-W, H - 0.36, tz - 0.15, W, H, tz + 0.15, TIMBER)
for px in (-W + 0.11, W - 0.11):                                         # wall posts under every tie
    for tz in TIES:
        c.box(px - 0.11, 0.0, tz - 0.12, px + 0.11, H - 0.36, tz + 0.12, TIMBER)
for tz in (-0.0 + 0.07, D - 0.07):                                       # and along the end walls
    for px in (-2.5, 2.5):
        c.box(px - 0.12, 1.3, tz - 0.07, px + 0.12, H, tz + 0.07, TIMBER)
c.box(-0.16, H - 0.62, 0.0, 0.16, H - 0.36, D, TIMBER_D)                 # the long beam under the ties
for tz in (5.1, RAIL_Z + 0.1):                                           # two pairs of posts carry it
    for px in (-2.9, 2.9):
        c.box(px - 0.14, DAIS if tz > RAIL_Z else 0.0, tz - 0.14, px + 0.14, H - 0.36, tz + 0.14, TIMBER)
        for side in (-1, 1):                                             # knee braces
            c.box(px + side * 0.42 - 0.06, H - 1.0, tz - 0.07, px + side * 0.42 + 0.06, H - 0.3, tz + 0.07, TIMBER,
                  roll=-side * 40)


# ================================================================ light
def window(x, zface, along, sill=1.55, wide=1.15, tall=1.75, into=1, light=True, color=DAY, energy=2.6):
    """A leaded window set in a wall. `along` is "x" for the end walls and "z" for the long ones;
    `into` is which way the room is from the glass."""
    t = 0.035
    if along == "x":
        c.box(x - wide / 2, sill, zface - 0.02 * into, x + wide / 2, sill + tall, zface + t * into, color, glow=2.6)
        for i in range(1, 3):                                            # leads
            lx = x - wide / 2 + wide * i / 3
            c.box(lx - 0.02, sill, zface, lx + 0.02, sill + tall, zface + 0.06 * into, IRON)
        for i in range(1, 4):
            ly = sill + tall * i / 4
            c.box(x - wide / 2, ly - 0.02, zface, x + wide / 2, ly + 0.02, zface + 0.06 * into, IRON)
        c.box(x - wide / 2 - 0.14, sill - 0.14, zface, x + wide / 2 + 0.14, sill, zface + 0.2 * into, STONE)
        c.box(x - wide / 2 - 0.14, sill + tall, zface, x + wide / 2 + 0.14, sill + tall + 0.16, zface + 0.14 * into, TIMBER)
        for sx in (-1, 1):
            c.box(x + sx * (wide / 2 + 0.07) - 0.07, sill, zface, x + sx * (wide / 2 + 0.07) + 0.07, sill + tall,
                  zface + 0.12 * into, TIMBER)
        if light:
            c.lamp(x, sill + tall * 0.55, zface + 0.9 * into, color=color, energy=energy, reach=9.5)
    else:
        c.box(zface - 0.02 * into, sill, x - wide / 2, zface + t * into, sill + tall, x + wide / 2, color, glow=2.6)
        for i in range(1, 3):
            lz = x - wide / 2 + wide * i / 3
            c.box(zface, sill, lz - 0.02, zface + 0.06 * into, sill + tall, lz + 0.02, IRON)
        for i in range(1, 4):
            ly = sill + tall * i / 4
            c.box(zface, ly - 0.02, x - wide / 2, zface + 0.06 * into, ly + 0.02, x + wide / 2, IRON)
        c.box(zface, sill - 0.14, x - wide / 2 - 0.14, zface + 0.2 * into, sill, x + wide / 2 + 0.14, STONE)
        c.box(zface, sill + tall, x - wide / 2 - 0.14, zface + 0.14 * into, sill + tall + 0.16, x + wide / 2 + 0.14, TIMBER)
        for sx in (-1, 1):
            c.box(zface, sill, x + sx * (wide / 2 + 0.07) - 0.07, zface + 0.12 * into, sill + tall,
                  x + sx * (wide / 2 + 0.07) + 0.07, TIMBER)
        if light:
            c.lamp(zface + 0.9 * into, sill + tall * 0.55, x, color=color, energy=energy, reach=9.5, shadow=False)


window(-3.3, 0.0, "x")                    # either side of the door, full of the quay
window(3.3, 0.0, "x")
COOL = (0.78, 0.80, 0.86)                 # the Rise is in shadow this time of day
window(4.1, -W, "z", sill=2.1, tall=1.3, color=COOL, energy=1.2)
window(10.6, -W, "z", sill=2.1 + DAIS, tall=1.3, color=COOL, energy=1.4)


def lantern(x, y, z, energy=2.4, reach=7.5, shadow=True):
    """The kit's lantern hung at (x, y, z) by its ring, on a chain from the beam."""
    c.put("SM_Prop_Camp_Lantern_01", x, y, z, ghost=True)
    c.box(x - 0.012, y, z - 0.012, x + 0.012, H - 0.3, z + 0.012, IRON)
    c.lamp(x, y - 0.75, z, color=(1.0, 0.66, 0.34), energy=energy, reach=reach, shadow=shadow)


lantern(-1.25, 3.3, 10.3)                 # over the Harbormaster's desk
lantern(0.9, 3.6, 5.1, energy=1.7, reach=7.0, shadow=False)   # off the tie beam past the balance

# ================================================================ the door you came in by
c.box(-0.85, 0.0, 0.0, 0.85, 2.5, 0.07, TIMBER)                          # the leaf
for bx in (-0.43, 0.0, 0.43):
    c.box(bx - 0.008, 0.0, 0.07, bx + 0.008, 2.5, 0.078, TIMBER_D)       # its boards
for by in (0.45, 1.25, 2.05):
    c.box(-0.85, by, 0.07, 0.85, by + 0.09, 0.095, IRON)                 # straps
c.box(0.55, 1.05, 0.095, 0.67, 1.2, 0.14, IRON)              # the ring
c.box(-1.07, 0.0, 0.0, -0.85, 2.72, 0.2, STONE_D)                        # jambs and lintel
c.box(0.85, 0.0, 0.0, 1.07, 2.72, 0.2, STONE_D)
c.box(-1.07, 2.5, 0.0, 1.07, 2.72, 0.2, STONE_D)
c.door("street", 0.0, 0.0, 0.0, 0, to="tarwalk_gull", at="weighhouse.door", label="The Tarwalk",
       wide=1.7, tall=2.5)
c.place("door", 0.0, 0.0, 1.3, "spawn", yaw=180)

# a second door, east wall, shut: the strongroom
c.box(W - 0.07, 0.0, 5.75, W, 2.2, 6.85, TIMBER_D)
for by in (0.35, 1.0, 1.65):
    c.box(W - 0.1, by, 5.75, W - 0.07, by + 0.1, 6.85, IRON)
c.box(W - 0.16, 0.95, 6.6, W - 0.1, 1.2, 6.74, IRON)         # a lock the size of a loaf
c.box(W - 0.2, 0.0, 5.6, W, 2.38, 5.75, STONE_D)
c.box(W - 0.2, 0.0, 6.85, W, 2.38, 7.0, STONE_D)
c.box(W - 0.2, 2.2, 5.6, W, 2.38, 7.0, STONE_D)

# ================================================================ the public floor
# the great balance: a gallows of oak, an iron beam, two boards on chains
BX, BZ = 2.1, 3.3
for px in (-1.35, 1.35):
    c.box(BX + px - 0.13, 0.0, BZ - 0.13, BX + px + 0.13, 3.1, BZ + 0.13, TIMBER)
    c.box(BX + px - 0.13, 0.0, BZ - 0.55, BX + px + 0.13, 0.16, BZ + 0.55, TIMBER)          # feet
    for sz in (-1, 1):
        c.box(BX + px - 0.05, 0.1, BZ + sz * 0.3 - 0.05, BX + px + 0.05, 0.75, BZ + sz * 0.3 + 0.05, TIMBER, pitch=sz * 32)
c.box(BX - 1.6, 3.1, BZ - 0.15, BX + 1.6, 3.38, BZ + 0.15, TIMBER)
c.box(BX - 0.03, 2.62, BZ - 0.03, BX + 0.03, 3.1, BZ + 0.03, IRON)                          # the hanger
c.box(BX - 0.95, 2.52, BZ - 0.04, BX + 0.95, 2.62, BZ + 0.04, IRON, roll=-5)    # the beam, not level
c.box(BX - 0.015, 2.62, BZ - 0.05, BX + 0.015, 2.98, BZ - 0.035, BRASS, roll=-5)             # the pointer
for side, drop in ((-1, 0.083), (1, -0.083)):
    hx, hy = BX + side * 0.93, 2.57 + drop
    pan = 0.62 if side < 0 else 0.46                                                        # the loaded side sits low
    c.box(hx - 0.5, pan, BZ - 0.5, hx + 0.5, pan + 0.06, BZ + 0.5, BOARD)
    c.box(hx - 0.012, hy - 0.4, BZ - 0.012, hx + 0.012, hy, BZ + 0.012, IRON)               # link, then a spreader
    c.box(hx - 0.42, hy - 0.43, BZ - 0.015, hx + 0.42, hy - 0.4, BZ + 0.015, IRON)
    c.box(hx - 0.015, hy - 0.43, BZ - 0.42, hx + 0.015, hy - 0.4, BZ + 0.42, IRON)
    for cx, cz in ((-0.41, 0.0), (0.41, 0.0), (0.0, -0.41), (0.0, 0.41)):
        c.box(hx + cx - 0.008, pan, BZ + cz - 0.008, hx + cx + 0.008, hy - 0.4, BZ + cz + 0.008, IRON)
c.put("SM_Gen_Prop_Sack_Stack_01", BX + 0.93, 0.52, BZ, yaw=20, scale=0.8)                  # grain on one board
for i, (wx, wz, s) in enumerate(((-0.2, -0.12, 0.2), (0.1, 0.12, 0.16), (0.28, -0.2, 0.12), (-0.02, 0.3, 0.09))):
    c.box(BX - 0.93 + wx - s / 2, 0.68, BZ + wz - s / 2, BX - 0.93 + wx + s / 2, 0.68 + s * 1.1, BZ + wz + s / 2, IRON)
c.box(BX + 1.75, 0.0, BZ + 0.7, BX + 2.55, 0.5, BZ + 1.3, TIMBER_D)                         # the weights' chest
for i in range(5):
    s = 0.2 - i * 0.025
    c.box(BX + 1.83 + i * 0.15, 0.5, BZ + 0.9, BX + 1.83 + i * 0.15 + s * 0.6, 0.5 + s, BZ + 0.9 + s * 0.6, IRON)

# bonded cargo along the west wall, roped off, every piece chalked
c.put("SM_Prop_Crate_Stack_01", -3.6, 0, 2.2, yaw=90)
c.put("SM_Prop_Barrel_Stack_01", -4.45, 0, 5.6, yaw=90)
c.put("SM_Prop_Crate_01", -3.3, 0, 4.4, yaw=12)
c.put("SM_Prop_Barrel_03", -3.5, 0, 6.9, yaw=70)
c.put("SM_Prop_Barrel_01", -2.7, 0, 6.3, yaw=10)
c.put("SM_Gen_Prop_Sack_Stack_02", -3.9, 0, 7.6, yaw=200)
c.put("SM_Prop_Barrel_Small_01", -3.25, 1.1, 4.42, yaw=40)
for pz in (1.2, 3.4, 5.6, 7.9):                                                             # posts and a rope
    c.box(-2.06, 0.0, pz - 0.05, -1.96, 0.95, pz + 0.05, TIMBER_D)
c.box(-2.025, 0.84, 1.2, -1.995, 0.87, 7.9, VELLUM)
for cx, cy, cz in ((-3.02, 0.62, 4.1), (-2.95, 1.5, 2.05), (-3.02, 0.5, 6.62)):             # the bond's chalk
    c.box(cx, cy, cz, cx + 0.012, cy + 0.2, cz + 0.03, PAPER)
    c.box(cx, cy + 0.08, cz - 0.08, cx + 0.012, cy + 0.11, cz + 0.11, PAPER)

# the waiting bench under the east window, and the board of tariffs by the door
c.box(3.3, 0.42, 0.25, 4.7, 0.5, 0.7, BOARD)
for bx in (3.4, 4.5):
    c.box(bx, 0.0, 0.3, bx + 0.1, 0.42, 0.65, TIMBER_D)
c.box(1.3, 1.35, 0.0, 2.3, 2.5, 0.05, TIMBER_D)
for i in range(7):
    c.box(1.38, 2.34 - i * 0.14, 0.05, 1.38 + rng.uniform(0.45, 0.82), 2.37 - i * 0.14, 0.056, PAPER)

# ================================================================ the rail, and what's past it
for x0, x1 in ((-W, -1.5), (1.5, W)):
    c.box(x0, DAIS + 0.92, RAIL_Z + 0.02, x1, DAIS + 1.0, RAIL_Z + 0.16, TIMBER)
    c.box(x0, DAIS + 0.1, RAIL_Z + 0.06, x1, DAIS + 0.16, RAIL_Z + 0.12, TIMBER_D)
    x = x0 + 0.18
    while x < x1 - 0.05:
        c.box(x - 0.03, DAIS, RAIL_Z + 0.06, x + 0.03, DAIS + 0.92, RAIL_Z + 0.12, TIMBER_D)
        x += 0.3
for px in (-1.5, 1.5):
    c.box(px - 0.09, 0.0, RAIL_Z, px + 0.09, DAIS + 1.12, RAIL_Z + 0.18, TIMBER)
    c.box(px - 0.12, DAIS + 1.12, RAIL_Z - 0.03, px + 0.12, DAIS + 1.18, RAIL_Z + 0.21, BRASS)

# the Harbormaster's desk: oak, panelled to the floor, wide enough to keep a captain at arm's length
DZ0, DZ1, DT = 10.0, 10.95, DAIS + 1.0
c.box(-1.45, DT - 0.07, DZ0 - 0.06, 1.45, DT, DZ1 + 0.06, TIMBER)
c.box(-1.38, DAIS, DZ0, 1.38, DT - 0.07, DZ0 + 0.06, TIMBER_D)
for sx in (-1.38, 1.32):
    c.box(sx, DAIS, DZ0, sx + 0.06, DT - 0.07, DZ1, TIMBER_D)
for px in (-0.9, 0.0, 0.9):
    c.box(px - 0.36, DAIS + 0.14, DZ0 - 0.012, px + 0.36, DT - 0.2, DZ0, TIMBER)          # panels
# the berth ledger, open: a line to a keel, ruled in columns, and the line struck through.
# Pages dip to the gutter, and the ink lies on them.
LZ0, LZ1, TILT = 10.23, 10.79, 2.5
INK, RULE = (0.15, 0.12, 0.10), (0.60, 0.53, 0.42)
c.box(-0.47, DT, 10.2, 0.47, DT + 0.035, 10.82, (0.22, 0.07, 0.06))                       # boards
c.box(-0.44, DT + 0.035, LZ0, -0.01, DT + 0.075, LZ1, PAPER, roll=-TILT)
c.box(0.01, DT + 0.035, LZ0, 0.44, DT + 0.075, LZ1, PAPER, roll=TILT)
c.box(-0.012, DT + 0.035, LZ0, 0.012, DT + 0.062, LZ1, (0.50, 0.44, 0.34))                # the gutter


def ink(x0, z0, x1, z1, col=INK):
    """A mark on whichever page it's over, lying at that page's tilt."""
    xc = (x0 + x1) / 2
    side = 1 if xc > 0 else -1
    y = DT + 0.0755 + side * (xc - side * 0.225) * math.tan(math.radians(TILT))
    c.box(x0, y, z0, x1, y + 0.003, z1, col, roll=side * TILT)


# hour, keel, nights, tariff, the inspecting clerk's tick, and where a struck thing was carried
COLS = ((0.000, 0.045), (0.065, 0.225), (0.245, 0.262), (0.282, 0.330), (0.348, 0.362), (0.378, 0.405))
STEP = 0.052
STRUCK = {(-1, 2): True, (1, 5): False}        # page, line -> was it written down where it went


def entry(page, i):
    x0 = 0.022 if page > 0 else -0.428
    z = LZ0 + 0.075 + i * STEP
    struck = (page, i) in STRUCK
    for k, (a, b) in enumerate(COLS):
        if k == 5 and not STRUCK.get((page, i), False):
            continue                                                       # nothing was carried anywhere
        if struck and k in (0, 2, 3):
            continue                                                       # a line of her manifest, under her entry
        if k == 1:
            a += 0.02 if struck else 0.0
            b = a + rng.uniform(0.09, 0.15)
        ink(x0 + a, z, x0 + b, z + 0.011)
    if struck:
        ink(x0 + 0.05, z + 0.003, x0 + 0.372, z + 0.009, WAX)             # ruled through, tick and all
        for j in range(2):                                                 # and initialed
            ink(x0 + 0.004 + j * 0.016, z - 0.002, x0 + 0.014 + j * 0.016, z + 0.013, WAX)


for page in (-1, 1):
    x0 = 0.022 if page > 0 else -0.428
    ink(x0, LZ0 + 0.045, x0 + 0.405, LZ0 + 0.049, RULE)                    # the head rule
    for a, b in COLS[1:]:
        ink(x0 + a - 0.011, LZ0 + 0.03, x0 + a - 0.009, LZ1 - 0.03, RULE)
    for i in range(9):
        if page > 0 and i > 6:
            continue                                                       # the page is not full yet
        entry(page, i)
c.put("SM_Prop_Scroll_01", 0.95, DT, 10.45, yaw=70)
c.put("SM_Prop_Scroll_Open_02", -0.98, DT, 10.6, yaw=8, scale=0.8)
c.box(0.62, DT, 10.2, 0.72, DT + 0.09, 10.3, IRON)                                        # ink
c.box(0.66, DT + 0.09, 10.24, 0.675, DT + 0.3, 10.255, PAPER, roll=-18)                   # the pen
c.box(0.78, DT, 10.66, 0.9, DT + 0.05, 10.78, WAX)                                        # wax, and his seal
c.box(0.81, DT + 0.05, 10.69, 0.87, DT + 0.15, 10.75, BRASS)
for i, h in enumerate((0.07, 0.11, 0.05)):                                                # the morning's tariffs, counted
    c.box(-0.72 + i * 0.07, DT, 10.24, -0.665 + i * 0.07, DT + h, 10.295, BRASS)
c.put("SM_Prop_Chair_01", 0.55, DAIS, 11.95, yaw=160, scale=1.1)

# the wall of manifests: every hull that ever paid a tariff here, rolled and shelved
MX0, MX1, MY0, MY1 = -3.2, 3.2, DAIS + 0.5, DAIS + 3.35
c.box(MX0 - 0.08, DAIS, D - 0.42, MX1 + 0.08, MY0, D, TIMBER_D)                           # cupboard under
for i in range(8):
    kx = MX0 + 0.4 + i * 0.8
    c.box(kx - 0.32, DAIS + 0.08, D - 0.435, kx + 0.32, MY0 - 0.08, D - 0.42, TIMBER)
    c.box(kx - 0.03, DAIS + 0.24, D - 0.45, kx + 0.03, DAIS + 0.3, D - 0.435, BRASS)
c.box(MX0 - 0.08, MY0, D - 0.04, MX1 + 0.08, MY1, D, TIMBER_D)                            # its back
cols, rows = 20, 9
cw, ch = (MX1 - MX0) / cols, (MY1 - MY0) / rows
for i in range(cols + 1):
    c.box(MX0 + i * cw - 0.02, MY0, D - 0.36, MX0 + i * cw + 0.02, MY1, D - 0.04, TIMBER)
for j in range(rows + 1):
    c.box(MX0 - 0.02, MY0 + j * ch - 0.02, D - 0.36, MX1 + 0.02, MY0 + j * ch + 0.02, D - 0.04, TIMBER)
for i in range(cols):
    for j in range(rows):
        fill = rng.random()
        if fill < 0.14:
            continue                                                                       # an empty hole
        n = 1 if fill < 0.4 else (2 if fill < 0.8 else 3)
        for k in range(n):
            r = rng.uniform(0.05, 0.075)
            rx = MX0 + i * cw + 0.045 + k * (cw - 0.09) / max(n, 2) + rng.uniform(0, 0.02)
            ry = MY0 + j * ch + 0.022 + (r * 1.6 if k == 2 else 0.0)
            c.box(rx, ry, D - rng.uniform(0.33, 0.37), rx + r * 1.5, ry + r * 1.5, D - 0.06,
                  tone(PAPER if rng.random() < 0.7 else VELLUM, 0.05))
c.put("SM_Gen_Bld_Ladder_01", 2.55, DAIS, D - 0.62, yaw=180, pitch=-9)

# two clerks' desks under the west window. One is worked at. One has not been for a while.
def clerk_desk(z, used):
    x0, x1, top = -W + 0.12, -W + 0.95, DAIS + 0.82
    c.box(x0, top - 0.05, z - 0.55, x1, top, z + 0.55, TIMBER)
    c.box(x0, top, z - 0.55, x0 + 0.3, top + 0.16, z + 0.55, TIMBER, roll=0)              # the raised back
    for lz in (z - 0.5, z + 0.44):
        c.box(x1 - 0.1, DAIS, lz, x1 - 0.03, top - 0.05, lz + 0.06, TIMBER_D)
        c.box(x0 + 0.02, DAIS, lz, x0 + 0.09, top - 0.05, lz + 0.06, TIMBER_D)
    stool = x1 + (0.38 if used else 0.02)                                                  # the empty one is pushed in
    c.box(stool, DAIS + 0.44, z - 0.17, stool + 0.34, DAIS + 0.5, z + 0.17, BOARD)
    for sx, sz in ((0.03, -0.14), (0.26, -0.14), (0.03, 0.1), (0.26, 0.1)):
        c.box(stool + sx, DAIS, z + sz, stool + sx + 0.05, DAIS + 0.44, z + sz + 0.05, TIMBER_D)
    if used:
        c.box(x0 + 0.36, top, z - 0.3, x0 + 0.74, top + 0.012, z + 0.2, PAPER, yaw=6)
        c.box(x0 + 0.42, top + 0.012, z - 0.26, x0 + 0.72, top + 0.03, z + 0.12, PAPER, yaw=-4)
        c.put("SM_Prop_Scroll_01", x0 + 0.5, top, z + 0.4, yaw=95, scale=0.8)
        c.box(x0 + 0.12, top + 0.16, z + 0.3, x0 + 0.2, top + 0.34, z + 0.38, PAPER)       # a candle, lit
        c.box(x0 + 0.145, top + 0.34, z + 0.325, x0 + 0.175, top + 0.4, z + 0.355, (1.0, 0.72, 0.3), glow=4.0)
        c.lamp(x0 + 0.3, top + 0.55, z + 0.34, color=(1.0, 0.62, 0.3), energy=0.9, reach=3.2, shadow=False)
        c.box(x0 + 0.1, top + 0.16, z - 0.42, x0 + 0.19, top + 0.24, z - 0.33, IRON)
    else:
        c.box(x0 + 0.12, top + 0.16, z + 0.3, x0 + 0.2, top + 0.2, z + 0.38, PAPER)        # a candle burnt to the dish
        c.box(x0 + 0.4, top, z - 0.2, x0 + 0.72, top + 0.05, z + 0.24, (0.20, 0.07, 0.06), yaw=3)   # his book, shut


clerk_desk(9.75, False)
clerk_desk(11.6, True)

# a strongbox by the Harbormaster's chair
c.put("SM_Prop_Camp_Chest_01", -2.3, DAIS, 12.0, yaw=95)

# ================================================================ who is here
HERO = "Chr_FantasyHero_Preset_%d"
GOODMAN = "SM_Gen_Chr_Peasent_Male_01"
# Names are for the simulation's book. Nothing in the cell draws them.
c.person(HERO % 44, 0.0, DAIS, 11.5, yaw=0, clip="stand", name="Ottavan Crell", who="crell", job="trade", call="Harbormaster")
c.person(GOODMAN, 2.6, 0, 7.4, face=(0.0, 10.5), clip="idle_look", job="serf", call="Carter's man")   # waiting on a stamp

c.place("weighhouse.desk", 0.0, DAIS, 9.5, "counter", site="K01")
c.place("weighhouse.ledger", 0.0, DT, 10.5, "clue", site="K01", lead="weighhouse-ledger")
# you read it from the public side of the desk, over the top of it
c.clue("ledger", 0.0, DT, 10.51, "The berth ledger", lead="weighhouse-ledger", size=(1.1, 0.2, 0.74), yaw=180, back=0.62)

c.camera("in at the door", [0.0, 1.68, 1.3], [0.2, 1.5, 11.0], 74)
c.camera("the balance", [-1.2, 1.6, 6.9], [2.4, 1.7, 3.0], 66)
c.camera("the desk", [1.3, DAIS + 1.62, 8.9], [-0.4, DAIS + 1.3, 11.4], 62)
c.camera("back to the door", [-2.2, DAIS + 1.9, 12.2], [1.0, 1.2, 0.0], 72)
c.title = ("The Docks of Granadad", "The Weighhouse", "")
c.defaults = {"mood": "room"}

if __name__ == "__main__":
    c.write()
