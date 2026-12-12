#!/usr/bin/env python3
"""Brann's Chandlery -- ship's stores on Ropewynd: lamp oil, biscuit, cordage, and two sets of books.

You come in off the wynd through the north wall. The near half is the shop floor: cordage on the
west wall, biscuit and sacks along the east, lamps hung for sale from a rail. The counter runs
across the room with Brann behind it, and both his books are open on it, turned about to face the
shop. The gray one is the thing you read. Behind him the shelves go up to the joists, with the nest
of drawers the gray book came out of, and the oil is racked in the far corner, as far from the
street door as the room allows. That's the other thing you read.

    python cells/branns.py        writes licensed/scenes/branns.json
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from roomkit import Room  # noqa: E402

c = Cell("branns")
W, D, H = 3.7, 8.6, 3.05           # half the width, how deep the room is, its ceiling
r = Room(c, H, seed=58)
rng = random.Random(58)

IRON = r.IRON
OAK = (0.27, 0.185, 0.11)
OAK_D = (0.155, 0.105, 0.065)
OAK_L = (0.36, 0.265, 0.17)         # a counter a thousand sleeves have polished
TAR = (0.115, 0.095, 0.08)         # the boarding below the rail, pitched against the damp
BOARD = (0.31, 0.23, 0.15)
PLASTER = (0.66, 0.61, 0.50)       # lamp smoke has been at it
MORNING = (0.93, 0.93, 0.91)
PAPER = (0.80, 0.73, 0.56)
INK = (0.13, 0.10, 0.08)
RULE = (0.58, 0.51, 0.40)
CALF = (0.46, 0.21, 0.08)          # the fair book
GRAY = (0.30, 0.32, 0.35)          # the other one
BRASS = (0.62, 0.50, 0.26)
PEWTER = (0.50, 0.50, 0.48)
WAX = (0.84, 0.78, 0.63)
HEMP = (0.60, 0.50, 0.32)
BISCUIT = (0.74, 0.62, 0.40)
SAND = (0.70, 0.62, 0.44)
CHALK = (0.86, 0.85, 0.80)


def top_of(prefab):
    """How far above its own origin a kit piece reaches, and how far below."""
    b = c.catalog[c.prefabs[prefab]["parts"][0]["fbx"]]
    return b["max"][1], b["min"][1]


def hang(prefab, x, y, z, scale=1.0, **kw):
    """A kit piece hung so its top is at y."""
    c.put(prefab, x, y - top_of(prefab)[0] * scale, z, scale=scale, ghost=True, **kw)


# ================================================================ the shell
c.box(-W - 0.5, -0.5, -0.5, W + 0.5, -0.03, D + 0.5, OAK_D)
x = -W
while x < W - 0.01:                                                       # boards, laid the long way
    z = -rng.uniform(0.0, 2.2)
    while z < D:
        z1 = z + rng.uniform(2.4, 4.0)
        c.box(x + 0.007, -0.2, max(z, 0.0) + 0.006, min(x + 0.28, W) - 0.007, 0.0, min(z1, D) - 0.006, r.tone(BOARD, 0.03))
        z = z1
    x += 0.28

RAIL = 1.05


def wall(x0, z0, x1, z1):
    c.box(x0, 0.0, z0, x1, RAIL, z1, TAR)
    c.box(x0, RAIL, z0, x1, H + 0.3, z1, PLASTER)


wall(-W - 0.4, -0.4, W + 0.4, 0.0)                    # north, the wynd
wall(-W - 0.4, 0.0, -W, D)                            # west, the cordage
wall(W, 0.0, W + 0.4, D)                              # east, the dry stores
wall(-W - 0.4, D, W + 0.4, D + 0.4)                   # south, behind the shelves
for wz in (0.035, D - 0.035):                         # the rail the boarding stops at
    c.box(-W, RAIL - 0.04, wz - 0.035, W, RAIL + 0.04, wz + 0.035, OAK_D)
for wx in (-W + 0.035, W - 0.035):
    c.box(wx - 0.035, RAIL - 0.04, 0.0, wx + 0.035, RAIL + 0.04, D, OAK_D)
u = -W + 0.24
while u < W:                                          # board joints, north wall
    if abs(u) > 1.1:
        c.box(u - 0.006, 0.0, 0.0, u + 0.006, RAIL - 0.04, 0.012, OAK_D)
    u += 0.24
u = 0.24
while u < D:                                          # and the two long walls
    c.box(-W, 0.0, u - 0.006, -W + 0.012, RAIL - 0.04, u + 0.006, OAK_D)
    c.box(W - 0.012, 0.0, u - 0.006, W, RAIL - 0.04, u + 0.006, OAK_D)
    u += 0.24

# the floor of the loft over: boards on joists, one long beam under them
c.box(-W - 0.4, H, -0.4, W + 0.4, H + 0.3, D + 0.4, OAK_D)
z = 0.35
while z < D:
    c.box(-W, H - 0.14, z - 0.05, W, H, z + 0.05, OAK_D)
    z += 0.7
c.box(-0.13, H - 0.36, 0.0, 0.13, H - 0.14, D, OAK)

# ================================================================ light off the wynd
for wx in (-2.35, 2.35):
    r.window(wx, 0.0, "x", sill=1.25, wide=1.25, tall=1.25, color=MORNING, energy=3.6, reach=11.0)

# ================================================================ the door you came in by
r.leaf(0.0, 0.0)
c.door("street", 0.0, 0.0, 0.0, 0, to="tarwalk_gull", at="branns.door", label="Ropewynd", wide=1.7, tall=2.5)
c.place("door", 0.0, 0.0, 1.3, "spawn", yaw=180)
c.box(-0.7, 0.0, 0.2, 0.7, 0.012, 1.2, (0.25, 0.21, 0.15))               # a mat
c.box(-0.5, 2.62, 0.0, -0.3, 2.66, 0.34, IRON)                            # the bell on its spring
c.box(-0.47, 2.48, 0.26, -0.33, 2.62, 0.4, BRASS)

# ================================================================ the counter
CX0, CZ0, CZ1, CT = -2.25, 5.0, 5.62, 1.0
c.box(CX0, 0.0, CZ0 + 0.04, W, CT - 0.05, CZ1 - 0.04, OAK)
c.box(CX0 - 0.06, CT - 0.05, CZ0 - 0.06, W, CT, CZ1 + 0.05, OAK_L)
c.box(CX0, 0.0, CZ0 + 0.015, W, 0.13, CZ0 + 0.04, OAK_D)                  # the kick
n = 7
for i in range(n + 1):                                                    # stiles
    sx = CX0 + (W - CX0) * i / n
    c.box(max(sx - 0.05, CX0), 0.13, CZ0 + 0.012, min(sx + 0.05, W), CT - 0.05, CZ0 + 0.04, OAK_D)
c.box(CX0, CT - 0.2, CZ0 + 0.018, W, CT - 0.05, CZ0 + 0.04, OAK_D)
# the flap at the west end, down
c.box(-W, CT - 0.045, CZ0 + 0.01, CX0 - 0.06, CT - 0.005, CZ1 - 0.01, OAK_L)
for hz in (CZ0 + 0.12, CZ1 - 0.12):
    c.box(CX0 - 0.1, CT - 0.006, hz - 0.035, CX0 - 0.02, CT + 0.004, hz + 0.035, IRON)
c.box(-W, 0.0, CZ0 + 0.26, CX0, 0.86, CZ0 + 0.3, OAK)                     # and the gate under it


def book(cx, cz, cover, rows, wide=0.62, deep=0.42, full=(), paper=PAPER):
    """An account book open on the counter, turned to face the shop: you read it from the north
    side, so its left-hand page is the east one. `rows` is how many lines are written on each
    page. Every line has its day, its goods, a measure and a price; the last column is who it was
    sold to, and the lines named in `full` are the only ones that have it. full=None is all of them."""
    y, hw = CT, wide / 2
    c.box(cx - hw - 0.035, y, cz - deep / 2 - 0.035, cx + hw + 0.035, y + 0.02, cz + deep / 2 + 0.035, cover)
    c.box(cx + 0.006, y + 0.02, cz - deep / 2, cx + hw, y + 0.036, cz + deep / 2, paper)
    c.box(cx - hw, y + 0.02, cz - deep / 2, cx - 0.006, y + 0.036, cz + deep / 2, r.tone(paper, 0.01))
    c.box(cx - 0.006, y + 0.014, cz - deep / 2, cx + 0.006, y + 0.03, cz + deep / 2, (0.52, 0.46, 0.35))
    cols = ((0.05, 0.12), (0.17, 0.46), (0.50, 0.57), (0.61, 0.71), (0.76, 0.96))
    for page, count in enumerate(rows):
        left = cx + hw if page == 0 else cx - 0.006                       # the page's left edge, as you read it
        span = hw - 0.006

        def mark(u0, u1, z0, z1, col=INK):
            c.box(left - u1 * span, y + 0.036, z0, left - u0 * span, y + 0.0375, z1, col)

        top = cz + deep / 2 - 0.035
        mark(0.03, 0.97, top + 0.012, top + 0.014, RULE)                  # the head rule
        for u in (0.145, 0.48, 0.59, 0.735):
            mark(u - 0.004, u + 0.004, cz - deep / 2 + 0.02, top + 0.013, RULE)
        for i in range(count):
            lz = top - 0.012 - i * 0.031
            named = full is None or (page, i) in full
            for k, (u0, u1) in enumerate(cols):
                if k == 4 and not named:
                    continue
                if k in (1, 4):                                           # words run ragged, figures don't
                    u1 = u0 + (u1 - u0) * rng.uniform(0.5, 1.0)
                mark(u0, u1, lz - 0.007, lz + 0.007)


# the fair book and the gray one, side by side. In the gray book the lines with nobody against them
# are the oil: one a week when they start, most nights by the bottom of the facing page.
FAIR_X, GRAY_X, BOOK_Z = -0.66, 0.46, CZ0 + 0.31
book(FAIR_X, BOOK_Z, CALF, (11, 8), wide=0.70, deep=0.46, full=None)
NAMED = {(0, 0), (0, 1), (0, 2), (0, 4), (0, 5), (0, 7), (0, 8), (0, 10), (1, 1), (1, 4)}
book(GRAY_X, BOOK_Z, GRAY, (11, 8), full=NAMED, paper=(0.70, 0.69, 0.62))
c.place("branns.ledger", GRAY_X, CT, BOOK_Z, "desk", site="K08")
c.clue("gray", (FAIR_X + GRAY_X) / 2, CT, BOOK_Z, "The gray ledger", lead="branns-grayledger",
       size=(1.8, 0.2, 0.58), yaw=180, back=0.6)

# a pen, the ink, a candle to read figures by
c.box(1.0, CT, CZ0 + 0.16, 1.09, CT + 0.07, CZ0 + 0.25, (0.07, 0.07, 0.08))
c.box(0.86, CT, CZ0 + 0.33, 1.1, CT + 0.008, CZ0 + 0.345, (0.75, 0.74, 0.70), yaw=14)
c.box(1.28, CT, CZ0 + 0.2, 1.42, CT + 0.02, CZ0 + 0.34, PEWTER)
r.candle(1.35, CT + 0.02, CZ0 + 0.27, tall=0.16, energy=1.0, reach=3.4)
# biscuit on a plate at the shop's edge of the counter: nobody's charged for trying it
PX = -1.62
c.box(PX - 0.14, CT, CZ0 + 0.06, PX + 0.14, CT + 0.012, CZ0 + 0.34, PEWTER)
for bx, bz, by, yaw in ((-0.05, 0.14, 0.012, 10), (0.05, 0.24, 0.012, -25), (0.0, 0.19, 0.03, 40), (-0.07, 0.27, 0.012, 5)):
    c.box(PX + bx - 0.045, CT + by, CZ0 + bz - 0.045, PX + bx + 0.045, CT + by + 0.018, CZ0 + bz + 0.045, r.tone(BISCUIT), yaw=yaw)
# the scales, at the east end
SX, SZ = 2.95, CZ0 + 0.3
c.box(SX - 0.13, CT, SZ - 0.09, SX + 0.13, CT + 0.03, SZ + 0.09, OAK_D)
c.box(SX - 0.015, CT + 0.03, SZ - 0.015, SX + 0.015, CT + 0.46, SZ + 0.015, BRASS)
c.box(SX - 0.3, CT + 0.44, SZ - 0.01, SX + 0.3, CT + 0.46, SZ + 0.01, BRASS, roll=4)
for s in (-1, 1):
    py = CT + 0.2 + s * 0.02
    c.box(SX + s * 0.29 - 0.004, py, SZ - 0.004, SX + s * 0.29 + 0.004, CT + 0.45 + s * 0.02, SZ + 0.004, IRON)
    c.box(SX + s * 0.29 - 0.09, py - 0.012, SZ - 0.09, SX + s * 0.29 + 0.09, py, SZ + 0.09, BRASS)
for i, (wx, ww) in enumerate(((2.45, 0.05), (2.36, 0.04), (2.28, 0.03))):  # the weights, in their order
    c.box(wx - ww / 2, CT, SZ + 0.14 - ww / 2, wx + ww / 2, CT + ww * 1.3, SZ + 0.14 + ww / 2, BRASS)

# ================================================================ behind the counter: shelves to the joists
RACK_X0 = 1.55                       # east of this the south wall is the oil
SH = 0.36                            # how deep a shelf is
CUP = 1.0                            # the cupboards under them
c.box(-W, 0.0, D - 0.52, RACK_X0, CUP - 0.04, D, OAK)
c.box(-W, CUP - 0.04, D - 0.56, RACK_X0, CUP, D, OAK_L)
c.box(-W, 0.0, D - 0.535, RACK_X0, 0.1, D - 0.52, OAK_D)
LEVELS = (CUP + 0.52, CUP + 0.98, CUP + 1.42)
ux = -W
while ux <= RACK_X0 + 0.01:                                               # uprights
    c.box(ux - 0.03, CUP, D - SH, ux + 0.03, H - 0.14, D, OAK_D)
    ux += (RACK_X0 + W) / 5
for ly in LEVELS:
    c.box(-W, ly - 0.03, D - SH, RACK_X0, ly, D, OAK)

# the nest of drawers, in the cupboards right behind where he stands. Two across, four down.
NX0, NX1 = -0.35, 1.25
for col in range(2):
    for row in range(4):
        dx0 = NX0 + col * (NX1 - NX0) / 2 + 0.02
        dx1 = NX0 + (col + 1) * (NX1 - NX0) / 2 - 0.02
        dy1 = CUP - 0.07 - row * 0.215
        dy0 = dy1 - 0.19
        second = col == 0 and row == 1
        out = 0.075 if second else 0.0                                    # the second drawer isn't quite shut
        c.box(dx0, dy0, D - 0.56 - out, dx1, dy1, D - 0.52, OAK_L if second else r.tone(OAK_L, 0.04))
        c.box((dx0 + dx1) / 2 - 0.06, (dy0 + dy1) / 2 - 0.012, D - 0.59 - out, (dx0 + dx1) / 2 + 0.06,
              (dy0 + dy1) / 2 + 0.012, D - 0.56 - out, BRASS)
        if second:                                                        # and it's the one with a lock
            c.box(dx1 - 0.16, dy0 + 0.05, D - 0.568 - out, dx1 - 0.08, dy1 - 0.05, D - 0.56 - out, BRASS)
            c.box(dx1 - 0.128, dy0 + 0.085, D - 0.571 - out, dx1 - 0.112, dy0 + 0.115, D - 0.568 - out, IRON)
for dx in (-2.9, -2.0, -1.1):                                             # plain doors on the rest
    c.box(dx - 0.4, 0.14, D - 0.535, dx + 0.4, CUP - 0.08, D - 0.52, r.tone(OAK, 0.04))
    c.box(dx + 0.3, 0.5, D - 0.555, dx + 0.33, 0.6, D - 0.535, BRASS)

# what's on the shelves
POTS = ["SM_Prop_Camp_Pot_03", "SM_Prop_Camp_Pot_04", "SM_Prop_Camp_Pot_01"]
TIN = [(0.30, 0.22, 0.12), (0.20, 0.24, 0.22), (0.38, 0.30, 0.16), (0.24, 0.16, 0.10), (0.33, 0.33, 0.30)]
bay = (RACK_X0 + W) / 5
for lv, ly in enumerate((CUP,) + LEVELS):
    room = (LEVELS[lv] - 0.03 if lv < 3 else H - 0.14) - ly
    for b in range(5):
        bx0 = -W + b * bay + 0.07
        kind = (b * 3 + lv * 2 + (b * lv) % 2) % 6
        if lv == 0 and NX0 - 0.6 < bx0 + bay / 2 < NX1 + 0.3:
            continue                                                      # keep the top over the drawers clear
        x = bx0
        while x < bx0 + bay - 0.2:
            zc = D - SH / 2 - (0.1 if lv == 0 else 0.0) + rng.uniform(-0.03, 0.03)
            if kind == 0:                                                 # tins and boxes
                w, t = rng.uniform(0.12, 0.24), rng.uniform(0.1, min(0.3, room - 0.06))
                c.box(x, ly, zc - 0.1, x + w, ly + t, zc + 0.1, r.tone(rng.choice(TIN), 0.05))
                x += w + rng.uniform(0.015, 0.05)
            elif kind == 1:                                               # jars
                s = rng.uniform(0.42, 0.52)
                c.put(rng.choice(POTS), x + 0.13, ly, zc, yaw=rng.uniform(0, 360), scale=s, ghost=True)
                x += 0.3
            elif kind == 2:                                               # candles by the dozen, tied
                for j in range(5):
                    c.box(x + j * 0.034, ly, zc - 0.11, x + j * 0.034 + 0.03, ly + 0.03, zc + 0.11, WAX)
                    c.box(x + j * 0.034 + 0.002, ly + 0.03, zc - 0.11, x + j * 0.034 + 0.03, ly + 0.058, zc + 0.11, r.tone(WAX))
                c.box(x - 0.003, ly, zc - 0.02, x + 0.175, ly + 0.061, zc + 0.02, (0.25, 0.2, 0.14))
                x += 0.24
            elif kind == 3:                                               # small line, coiled and stacked
                for j in range(rng.randint(2, 4)):
                    c.put("SM_Gen_Prop_Rope_03", x + 0.15, ly + j * 0.012, zc, yaw=rng.uniform(0, 360), scale=0.22, ghost=True)
                x += 0.34
            elif kind == 4:                                               # twine, in balls
                w = rng.uniform(0.1, 0.14)
                c.box(x, ly, zc - w / 2, x + w, ly + w, zc + w / 2, r.tone(HEMP, 0.05), yaw=rng.uniform(0, 90))
                x += w + 0.04
            else:                                                         # lamp glasses, in straw
                c.box(x, ly, zc - 0.09, x + 0.11, ly + min(0.2, room - 0.05), zc + 0.09, (0.50, 0.58, 0.52), metal=0.5)
                c.box(x - 0.01, ly, zc - 0.1, x + 0.12, ly + 0.03, zc + 0.1, SAND)
                x += 0.17
c.put("SM_Gen_Bld_Ladder_01", -2.75, 0.0, D - 0.95, pitch=-10, ghost=True)   # the ladder, for the top shelf

# ================================================================ the oil: racked in the far corner
RACK = "SM_Prop_Barrel_Shelf_Small_01"
RKX, RKZ = (RACK_X0 + W) / 2 + 0.03, D - 0.47
c.put(RACK, RKX, 0.0, RKZ, yaw=180)
c.box(RACK_X0 + 0.12, 0.0, D - 1.02, W - 0.1, 0.035, D - 0.9, OAK_D)      # the drip board
for bx in (RACK_X0 + 0.28, W - 0.42):                                     # sand, either end of it
    c.put("SM_Prop_Camp_Pot_04", bx, 0.0, D - 1.3, scale=0.75)
    c.box(bx - 0.13, 0.22, D - 1.43, bx + 0.13, 0.275, D - 1.17, SAND)
c.box(RACK_X0 + 0.75, 0.0, D - 1.45, RACK_X0 + 0.93, 0.26, D - 1.27, PEWTER)     # the measure
c.box(RACK_X0 + 0.93, 0.16, D - 1.39, RACK_X0 + 0.99, 0.2, D - 1.33, PEWTER)
# the oil slate: a stroke a measure, a row a cask. Three rows. Five casks.
SLX, SLZ = 1.9, CZ0 + 0.4
c.box(SLX - 0.17, CT, SLZ - 0.15, SLX + 0.17, CT + 0.016, SLZ + 0.15, OAK_D)
c.box(SLX - 0.15, CT + 0.016, SLZ - 0.13, SLX + 0.15, CT + 0.02, SLZ + 0.13, (0.13, 0.14, 0.16))
for row, strokes in enumerate((17, 11, 4)):
    rz = SLZ + 0.075 - row * 0.075                                         # the first row is the far one
    for i in range(strokes):
        tx = SLX + 0.135 - i * 0.014 - (i // 5) * 0.008                   # he chalks from his own left
        c.box(tx - 0.003, CT + 0.02, rz - 0.022, tx + 0.003, CT + 0.0215, rz + 0.022, CHALK)
c.box(SLX - 0.26, CT, SLZ - 0.04, SLX - 0.2, CT + 0.022, SLZ - 0.015, CHALK, yaw=20)  # the chalk
c.clue("oil", RKX, CT, CZ1 + 0.02, "The oil rack",
       see="Lamp oil, racked in the cask behind the counter, as far from the street door as the room "
           "allows, with a bucket of sand at either end of the drip board. A chandler sells oil by "
           "the measure and keeps the tally on a slate, a stroke for every measure drawn and a row "
           "for every cask. The slate on the counter has three rows. There are five casks in the "
           "rack. The two on the bottom tier have no row. {gray-ledger|Those go out whole.}",
       size=(1.7, 1.25, 0.16), yaw=180, back=1.05)

# ================================================================ the shop floor: cordage, west
PEG_Y = 2.02
c.box(-W, PEG_Y - 0.06, 1.0, -W + 0.04, PEG_Y + 0.06, 4.5, OAK_D)
for i, pz in enumerate((1.35, 2.1, 2.85, 3.6, 4.3)):
    c.box(-W + 0.04, PEG_Y - 0.02, pz - 0.02, -W + 0.2, PEG_Y + 0.02, pz + 0.02, OAK_L)
    s = (0.40, 0.46, 0.36, 0.44, 0.38)[i]
    c.put("SM_Gen_Prop_Rope_02", -W + 0.11 + (i % 2) * 0.03, PEG_Y - 0.72 * s - 0.1, pz, roll=90, scale=s, ghost=True)
for j in range(4):                                                        # cable, coiled on the floor
    c.put("SM_Gen_Prop_Rope_02", -2.75, j * 0.07, 2.3, yaw=j * 37, scale=0.62 - j * 0.015)
for j in range(3):
    c.put("SM_Gen_Prop_Rope_03", -2.9, j * 0.05, 3.75, yaw=j * 50, scale=0.8)
for hx, hz, s in ((-3.25, 0.55, 0.52), (-2.85, 0.42, 0.6), (-3.3, 4.72, 0.46), (-2.95, 4.78, 0.55)):   # hanks, from the joists
    hang("SM_Gen_Prop_Rope_01", hx, H - 0.14, hz, scale=s)
c.put("SM_Gen_Prop_Chain_01", -1.45, H - 0.14 - 2.29 * 0.62, 0.3, scale=0.62, ghost=True)

# ================================================================ dry stores, east
c.put("SM_Prop_Barrel_01", W - 0.52, 0.0, 1.25, yaw=20)
c.put("SM_Prop_Barrel_01", W - 0.52, 0.0, 2.1, yaw=-35)
c.box(W - 0.8, 0.9, 1.84, W - 0.24, 0.905, 2.36, BISCUIT)                 # this one's open: ship's biscuit
for i in range(11):
    bx, bz = W - 0.52 + rng.uniform(-0.2, 0.2), 2.1 + rng.uniform(-0.2, 0.2)
    c.box(bx - 0.05, 0.905 + (i % 3) * 0.017, bz - 0.05, bx + 0.05, 0.922 + (i % 3) * 0.017, bz + 0.05, r.tone(BISCUIT, 0.04),
          yaw=rng.uniform(0, 90))
c.put("SM_Gen_Prop_Sack_Stack_01", W - 0.6, 0.0, 3.2, yaw=90)
c.put("SM_Gen_Prop_Sack_02", W - 1.35, 0.0, 2.75, yaw=30)
c.put("SM_Gen_Prop_Crate_03", W - 0.52, 0.0, 4.3, yaw=4)
c.put("SM_Gen_Prop_Crate_03", W - 0.55, 0.86, 4.32, yaw=-9, scale=0.72)
c.put("SM_Gen_Prop_Sack_Stack_02", 2.0, 0.0, 0.62, yaw=90)
hang("SM_Prop_Camp_HangingBag_02", 2.75, H - 0.14, 3.75, scale=0.6)
hang("SM_Prop_Camp_HangingBag_03", 3.2, H - 0.14, 0.6, scale=0.6)

# lamps for sale, hung in a row from a rail. None of them lit: nobody burns stock.
LRX = 1.45
c.box(LRX - 0.015, H - 0.42, 0.9, LRX + 0.015, H - 0.39, 4.1, IRON)
for lz in (0.9, 4.1):
    c.box(LRX - 0.012, H - 0.4, lz - 0.012, LRX + 0.012, H - 0.14, lz + 0.012, IRON)
for i, lz in enumerate((1.2, 1.85, 2.5, 3.15, 3.8)):
    s = (0.5, 0.42, 0.5, 0.46, 0.42)[i]
    c.put("SM_Prop_Camp_Lantern_01", LRX, H - 0.46, lz, yaw=i * 70, scale=s, ghost=True)
    c.box(LRX - 0.006, H - 0.46, lz - 0.006, LRX + 0.006, H - 0.39, lz + 0.006, IRON)

# ================================================================ lamps that are lit
def lit(x, z, energy, reach, shadow=True):
    """A small lantern on a hook in the joist. The kit's own is cut for a hall."""
    hang("SM_Prop_Camp_Lantern_01", x, H - 0.2, z, scale=0.56)
    c.box(x - 0.01, H - 0.2, z - 0.01, x + 0.01, H - 0.14, z + 0.01, IRON)
    c.lamp(x, H - 0.66, z, color=(1.0, 0.86, 0.68), energy=energy, reach=reach, shadow=shadow)


lit(-0.1, 4.2, 1.5, 6.5)                                                  # over the books
lit(-1.7, 7.0, 1.2, 5.5, shadow=False)                                    # behind the counter
c.lamp(2.6, 2.3, 6.6, color=(0.96, 0.90, 0.80), energy=0.9, reach=4.5, shadow=False)   # so the rack isn't a black hole

# ================================================================ people
HERO = "Chr_FantasyHero_Preset_%d"
c.person(HERO % 97, 0.45, 0, 6.3, yaw=0, clip="stand", name="Brann", who="brann", job="trade", call="Chandler")
# his two hands, each as far from the counter as the shop lets him get
c.person(HERO % 62, -2.3, 0, 7.2, face=(-2.3, D), clip="idle", job="trade", call="Counter-hand")
c.person(HERO % 114, 2.3, 0, 3.55, face=(W, 3.4), clip="idle_look", job="trade", call="Counter-hand")

# ================================================================ cameras
c.camera("in at the door", [-0.5, 1.66, 0.7], [0.5, 1.1, 6.2], 66)
c.camera("the counter", [-2.7, 1.72, 2.9], [1.0, 1.0, 5.7], 62)
c.camera("the books", [-0.1, 1.72, 4.42], [-0.1, 1.0, 5.3], 56)
c.camera("the second drawer", [-1.9, 1.9, 5.95], [0.6, 0.7, D - 0.5], 58)
c.camera("the oil", [1.1, 1.7, 4.5], [2.75, 1.0, D - 0.4], 60)
c.camera("cordage", [2.2, 1.62, 3.7], [-3.7, 1.45, 2.5], 64)
c.camera("dry stores", [-2.3, 1.62, 1.1], [3.5, 0.8, 2.9], 64)
c.camera("from behind it", [2.9, 2.2, 7.6], [-1.4, 1.0, 3.0], 68)

if __name__ == "__main__":
    c.write()
