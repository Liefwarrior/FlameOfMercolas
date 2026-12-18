#!/usr/bin/env python3
"""The Gilded Gull -- Master Venn's taproom, the captains' house on the Tarwalk.

You come in through the north wall off the plaza. Oak to the elbow and plaster over it, a boarded
floor, four posts holding the chambers up. The hearth is in the east wall with the masters' table in
front of it. The west wall is the chart wall: true charts, framed, and the harbour's own among them,
which is a thing you read. The counter runs across the south end with the casks racked behind it and
Venn behind that. The table in the south-west corner is empty this morning. It is the other thing
you read.

    python cells/gilded_gull.py        writes licensed/scenes/gilded_gull.json
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from roomkit import Room  # noqa: E402

c = Cell("gilded_gull")
W, D, H = 5.4, 12.0, 3.6          # half the width, how deep the room is, its ceiling
r = Room(c, H, seed=31)
rng = random.Random(31)

STONE, STONE_D, IRON = r.STONE, r.STONE_D, r.IRON
OAK = (0.29, 0.195, 0.115)        # the panelling
OAK_D = (0.17, 0.115, 0.07)
OAK_L = (0.43, 0.295, 0.165)      # a top that gets beeswax
BOARD = (0.335, 0.245, 0.155)     # the floor
PLASTER = (0.71, 0.67, 0.57)
MORNING = (0.94, 0.93, 0.90)      # the plaza, through the glass, before the sun is on this side
PAPER = (0.80, 0.72, 0.54)
INK = (0.10, 0.075, 0.05)
INK_R = (0.50, 0.13, 0.08)
BRASS = (0.80, 0.58, 0.22)
PEWTER = (0.50, 0.50, 0.48)
GLASS = (0.09, 0.20, 0.11)
GLASS_B = (0.20, 0.13, 0.05)
WAX = (0.84, 0.78, 0.63)
EMBER = (1.0, 0.40, 0.10)
FLAME = (1.0, 0.80, 0.42)
SOOT = (0.06, 0.055, 0.05)
WINE = (0.33, 0.05, 0.08)

# ================================================================ the shell
c.box(-W - 0.5, -0.5, -0.5, W + 0.5, -0.03, D + 0.5, OAK_D)              # what shows between the boards
x = -W
while x < W - 0.01:                                                       # boards, laid the long way
    z = -rng.uniform(0.0, 2.4)
    while z < D:
        z1 = z + rng.uniform(2.6, 4.4)
        c.box(x + 0.007, -0.2, max(z, 0.0) + 0.006, min(x + 0.3, W) - 0.007, 0.0, min(z1, D) - 0.006, r.tone(BOARD, 0.03))
        z = z1
    x += 0.3

RAIL = 1.12                                                               # where the oak stops


def wall(x0, z0, x1, z1, top=H + 0.3):
    """Oak to the elbow, plaster over it."""
    c.box(x0, 0.0, z0, x1, RAIL, z1, OAK)
    c.box(x0, RAIL, z0, x1, top, z1, PLASTER)


def panels(along, at, a0, a1, into, gaps=()):
    """The joinery on a wall's inner face: skirting, rail, and a stile every pace. `gaps` are
    stretches of the wall with something else standing in them."""
    def b(u0, y0, u1, y1, proud, col):
        if along == "x":
            c.box(u0, y0, at, u1, y1, at + proud * into, col)
        else:
            c.box(at, y0, u0, at + proud * into, y1, u1, col)

    def clear(u0, u1):
        return all(u1 <= g0 or u0 >= g1 for g0, g1 in gaps)

    runs, u = [], a0
    for g0, g1 in sorted(gaps):
        if g0 > u:
            runs.append((u, g0))
        u = max(u, g1)
    if u < a1:
        runs.append((u, a1))
    for u0, u1 in runs:
        b(u0, 0.0, u1, 0.16, 0.035, OAK_D)
        b(u0, RAIL - 0.05, u1, RAIL + 0.05, 0.05, OAK_D)
    n = round((a1 - a0) / 0.9)
    for i in range(n + 1):
        u = a0 + (a1 - a0) * i / n
        if clear(u - 0.05, u + 0.05):
            b(u - 0.045, 0.16, u + 0.045, RAIL - 0.05, 0.025, OAK_D)


wall(-W - 0.4, -0.4, W + 0.4, 0.0)                    # north, the plaza side
wall(-W - 0.4, 0.0, -W, D)                            # west, the chart wall
wall(W, 0.0, W + 0.4, D)                              # east, the hearth wall
wall(-W - 0.4, D, W + 0.4, D + 0.4)                   # south

HZ = 4.4                                              # the middle of the hearth, along the east wall
FS = 0.66                                             # the kit's hearth is cut for a hall; this one is not
panels("x", 0.0, -W, W, 1, gaps=[(-1.1, 1.1)])
panels("z", -W, 0.0, D, 1)
SZ = 7.9                                             # the stair door, in the hearth wall past the fire
panels("z", W, 0.0, D, -1, gaps=[(HZ - 2.0, HZ + 2.0), (SZ - 0.75, SZ + 0.75)])
panels("x", D, -W, W, -1, gaps=[(-0.9, 3.7)])

# the floor of the chambers over: boards, joists, two long beams on four posts
c.box(-W - 0.4, H, -0.4, W + 0.4, H + 0.3, D + 0.4, OAK_D)
z = 0.4
while z < D:
    c.box(-W, H - 0.15, z - 0.055, W, H, z + 0.055, OAK_D)
    z += 0.8
POSTS_X, POSTS_Z = (-1.95, 1.95), (2.6, 6.2)      # clear of every table
for px in POSTS_X:
    c.box(px - 0.15, H - 0.42, 0.0, px + 0.15, H - 0.15, D, OAK)
    for pz in POSTS_Z:
        c.box(px - 0.13, 0.0, pz - 0.13, px + 0.13, H - 0.42, pz + 0.13, r.tone(OAK))
        c.box(px - 0.17, 0.0, pz - 0.17, px + 0.17, 0.22, pz + 0.17, OAK_D)
        for s in (-1, 1):                                                 # a brace either way along the beam
            c.box(px - 0.05, H - 1.2, pz + s * 0.45 - 0.05, px + 0.05, H - 0.4, pz + s * 0.45 + 0.05, OAK,
                  pitch=s * 40)

# ================================================================ light from the plaza
for wx in (-3.3, 3.3):
    r.window(wx, 0.0, "x", sill=1.3, wide=1.4, tall=1.45, color=MORNING, energy=2.7, reach=10.0)

# ================================================================ the door you came in by
r.leaf(0.0, 0.0)
c.door("street", 0.0, 0.0, 0.0, 0, to="tarwalk_gull", at="gilded_gull.door", label="The Tarwalk", wide=1.7, tall=2.5)
c.place("door", 0.0, 0.0, 1.3, "spawn", yaw=180)
c.box(-0.8, 0.0, 0.2, 0.8, 0.012, 1.3, (0.27, 0.22, 0.15))               # a mat

# the stair to the rooms over, behind a plank door in the hearth wall
c.box(W - 0.07, 0.0, SZ - 0.5, W, 2.2, SZ + 0.5, OAK_D)
for sy in (0.5, 1.3, 1.95):
    c.box(W - 0.095, sy, SZ - 0.5, W - 0.07, sy + 0.08, SZ + 0.5, IRON, metal=True)
c.box(W - 0.13, 1.0, SZ - 0.36, W - 0.095, 1.14, SZ - 0.24, IRON, metal=True)    # the latch
c.box(W - 0.16, 0.0, SZ - 0.68, W, 2.36, SZ - 0.5, OAK)                         # the frame
c.box(W - 0.16, 0.0, SZ + 0.5, W, 2.36, SZ + 0.68, OAK)
c.box(W - 0.16, 2.2, SZ - 0.68, W, 2.36, SZ + 0.68, OAK)
c.door("stair", W - 0.1, 0.0, SZ, -90, to="gull_rooms", at="stair", label="Up to the rooms", wide=1.0, tall=2.2)
c.place("stair", W - 0.9, 0.0, SZ, "spawn", yaw=90)

# no steel is drawn under this roof: it hangs by the door until its owner goes
PEGS = [-2.2, -2.0, -1.8, -1.6, -1.4, -1.2]
c.box(-2.32, 1.62, 0.0, -1.08, 1.76, 0.035, OAK_D)
for i, px in enumerate(PEGS):
    c.box(px - 0.018, 1.67, 0.035, px + 0.018, 1.705, 0.15, OAK_L)
for px, blade in ((-2.2, "SM_Wep_Broadsword_01"), (-1.8, "SM_Wep_Rapier_01"), (-1.4, "SM_Wep_Broadsword_01")):
    c.put(blade, px, 1.60, 0.10, roll=180, ghost=True)
    c.box(px - 0.02, 1.52, 0.06, px + 0.02, 1.70, 0.075, (0.20, 0.13, 0.08))   # the frog it hangs by

# ================================================================ the hearth
c.put("SM_Env_Dwarf_Wall_Fireplace_01", W - 0.95 * FS + 0.05, 0.0, HZ - 2.505 * FS, yaw=-90, scale=FS)
c.box(W - 1.9, 0.0, HZ - 1.5, W - 1.3, 0.035, HZ + 1.5, STONE_D)          # the hearthstone
for i in range(5):                                                        # what is left of the night's fire
    ez = HZ - 0.5 + i * 0.25 + rng.uniform(-0.05, 0.05)
    c.box(W - 0.95, 0.16, ez - 0.16, W - 0.55, 0.27, ez + 0.16, SOOT, yaw=rng.uniform(-25, 25))
    c.box(W - 0.90, 0.25, ez - 0.10, W - 0.62, 0.31, ez + 0.10, EMBER, yaw=rng.uniform(-25, 25), glow=1.5)
for ez, tall, lean in ((HZ - 0.28, 0.30, 8), (HZ - 0.12, 0.42, -6), (HZ + 0.2, 0.26, 10), (HZ + 0.34, 0.16, -12)):
    c.box(W - 0.79, 0.29, ez - 0.035, W - 0.72, 0.29 + tall, ez + 0.035, FLAME, yaw=35, pitch=lean, glow=1.5)
for lz, ly, turn in ((HZ - 0.15, 0.2, 80), (HZ + 0.2, 0.22, 97)):                     # two logs laid on since
    c.box(W - 1.0, ly, lz - 0.07, W - 0.5, ly + 0.14, lz + 0.07, (0.14, 0.09, 0.06), yaw=turn - 90)
c.lamp(W - 1.55, 0.75, HZ, color=(1.0, 0.55, 0.26), energy=2.5, reach=8.5, fall=0.9)
c.put("SM_Prop_Rug_09", W - 3.0, 0.0, HZ, yaw=0, ghost=True)

# ================================================================ tables and what sits at them
CHAIR = "SM_Gen_Prop_Chair_01"
SEAT = 0.46


def table(x, z, along="x"):
    """The kit's board, centred at (x, z) with its length east-west or north-south."""
    if along == "x":
        c.put("SM_Gen_Prop_Table_01", x, 0.0, z + 0.1)
    else:
        c.put("SM_Gen_Prop_Table_01", x + 0.1, 0.0, z, yaw=90)


def chair(x, z, to, out=0.0):
    """A chair at (x, z) turned to face the point `to`; `out` pushes it back from there."""
    dx, dz = to[0] - x, to[1] - z
    d = math.hypot(dx, dz) or 1.0
    c.put(CHAIR, x - dx / d * out, 0.0, z - dz / d * out, yaw=math.degrees(math.atan2(dx, dz)), ghost=True)


def bench(x, z, long, along="z"):
    """A form: a board on two ends, for the side of a table people are sat at."""
    def b(u0, y0, w0, u1, y1, w1, col):   # u runs along the bench, w across it
        if along == "z":
            c.box(x + w0, y0, z + u0, x + w1, y1, z + u1, col)
        else:
            c.box(x + u0, y0, z + w0, x + u1, y1, z + w1, col)
    h = long / 2
    b(-h, SEAT - 0.06, -0.19, h, SEAT, 0.19, OAK_L)
    for s in (-1, 1):
        b(s * (h - 0.24) - 0.04, 0.0, -0.16, s * (h - 0.24) + 0.04, SEAT - 0.06, 0.16, OAK_D)
    b(-h + 0.24, 0.15, -0.03, h - 0.24, 0.23, 0.03, OAK_D)


def cup(x, z, y=0.75, kind="SM_Prop_Goblet_01"):
    c.put(kind, x, y, z, yaw=rng.uniform(0, 360), ghost=True)


# the masters' table, by the fire
MX, MZ = 2.15, HZ
table(MX, MZ, "z")
bench(MX - 0.98, MZ, 1.9)
bench(MX + 0.98, MZ, 1.9)
c.put("SM_Prop_Map_01", MX, 0.76, MZ + 0.15, yaw=84, ghost=True)
c.put("SM_Prop_Compass_01", MX + 0.2, 0.75, MZ - 0.62, yaw=30, ghost=True)
cup(MX - 0.32, MZ - 0.55)
cup(MX + 0.34, MZ + 0.72)
cup(MX - 0.3, MZ + 0.62, kind="SM_Prop_Tankard_01")
r.candle(MX + 0.1, 0.75, MZ - 0.25, energy=0.8, reach=3.0)

# the factors' table, nearer the counter
FX, FZ = 2.6, 7.6
table(FX, FZ, "x")
chair(FX - 0.5, FZ - 0.85, (FX - 0.5, FZ))
bench(FX, FZ + 0.92, 1.9, "x")
c.put("SM_Prop_Scroll_Open_02", FX + 0.35, 0.76, FZ - 0.05, yaw=12, ghost=True)
c.put("SM_Prop_Scroll_Open_01", FX - 0.5, 0.76, FZ + 0.1, yaw=-70, ghost=True)
cup(FX + 0.85, FZ + 0.3)
cup(FX - 0.1, FZ - 0.3)
r.candle(FX - 0.05, 0.75, FZ + 0.25, energy=0.75, reach=2.8)

# two under the charts, set but not sat at
for tz in (3.0, 6.3):
    table(-3.75, tz, "z")
    chair(-2.85, tz - 0.55, (-3.75, tz - 0.55))
    chair(-2.85, tz + 0.55, (-3.75, tz + 0.55))
    chair(-4.65, tz, (-3.75, tz))
    r.candle(-3.75, 0.75, tz + 0.1, lit=tz > 4, energy=0.7, reach=3.0)
cup(-3.6, 2.6)
cup(-3.9, 6.8, kind="SM_Prop_Tankard_01")

# ================================================================ the corner table
KX, KZ = -4.15, 10.35
def settle(x0, z0, x1, z1, back):
    """A high-backed bench built into the wall. `back` is the side the wall is on: w or s."""
    c.box(x0, 0.0, z0, x1, SEAT - 0.05, z1, OAK_D)
    c.box(x0, SEAT - 0.05, z0, x1, SEAT, z1, OAK_L)
    if back == "w":
        c.box(x0, SEAT, z0, x0 + 0.06, 1.75, z1, OAK)
        c.box(x0, 1.75, z0, x0 + 0.12, 1.81, z1, OAK_D)
    else:
        c.box(x0, SEAT, z1 - 0.06, x1, 1.75, z1, OAK)
        c.box(x0, 1.75, z1 - 0.12, x1, 1.81, z1, OAK_D)


settle(-W, 9.0, -W + 0.5, D, "w")
settle(-W + 0.5, D - 0.5, -2.6, D, "s")
c.box(-W + 0.5, 0.0, 8.94, -W + 0.56, 1.3, 9.0, OAK_D)                    # the settle's end board
c.box(-W, 0.0, 8.94, -W + 0.56, 1.3, 9.0, OAK)
table(KX, KZ, "z")
chair(-3.2, KZ - 0.55, (KX, KZ - 0.55))
chair(-3.25, KZ + 0.7, (KX, KZ + 0.7), out=0.2)
r.candle(KX - 0.1, 0.75, KZ + 0.55, tall=0.05, lit=False)                # burnt to the pan
c.box(KX - 0.2, 0.75, KZ + 0.45, KX, 0.765, KZ + 0.65, PEWTER)
c.box(-W + 0.06, 2.05, KZ - 0.09, -W + 0.2, 2.09, KZ + 0.09, IRON)        # the sconce over it, with a new candle
r.candle(-W + 0.13, 2.09, KZ, tall=0.2, energy=2.1, reach=5.6)
c.clue("corner", KX, 0.0, KZ, "The corner table", size=(1.3, 0.95, 2.2), yaw=90,
       see="The corner table. Two walls at its back and the whole room in front of it, door and counter both. "
           "It has been scrubbed since, the way every board in this house is scrubbed, and the candle in the pan "
           "has been let burn down to nothing and not been changed. Nobody has sat here this morning. Rings in "
           "the wax of the board, more than you can count, lapped over each other like scales: three nights of "
           "cups. One place on the settle is worn paler than the rest. It is the place a man takes who wants to "
           "see who comes in before they see him. A master who drank here until his ship went will have paid his "
           "berth before he paid his score. That much of him is written down, in {weighhouse-ledger|the "
           "Harbormaster's book}.")

# ================================================================ the chart wall
CX = -W + 0.049                                                           # where the ink lies


def stroke(z0, y0, z1, y1, col=INK, t=0.006):
    """A pen line on the west wall from one point to another."""
    cz, cy, long = (z0 + z1) / 2, (y0 + y1) / 2, math.hypot(z1 - z0, y1 - y0) + 0.004
    c.box(CX, cy - t, cz - long / 2, CX + 0.003, cy + t, cz + long / 2, col, pitch=-math.degrees(math.atan2(y1 - y0, z1 - z0)))


def sheet(zc, y0, wide, tall):
    """A framed chart on the west wall. Returns a pen that draws in the chart's own measure:
    u runs left to right as you face it (which is north along this wall), v runs up."""
    c.box(-W, y0 - 0.07, zc - wide / 2 - 0.07, -W + 0.035, y0 + tall + 0.07, zc + wide / 2 + 0.07, OAK_D)
    c.box(-W + 0.035, y0, zc - wide / 2, -W + 0.046, y0 + tall, zc + wide / 2, r.tone(PAPER, 0.02))

    def pen(u0, v0, u1, v1, col=INK, t=0.006):
        stroke(zc + wide / 2 - u0, y0 + v0, zc + wide / 2 - u1, y0 + v1, col, t)

    return pen


def rose(pen, u, v, reach, rays=8, long=0.0):
    """A wind rose, and its rhumbs run out across the sheet if `long` is given."""
    for i in range(rays):
        a = math.pi * 2 * i / rays
        pen(u, v, u + math.cos(a) * reach * (1.0 if i % 2 == 0 else 0.6), v + math.sin(a) * reach * (1.0 if i % 2 == 0 else 0.6),
            INK if i % 2 == 0 else INK_R, 0.007)
    if long:
        for i in range(rays * 2):
            a = math.pi * 2 * i / (rays * 2) + 0.1
            pen(u + math.cos(a) * reach * 1.2, v + math.sin(a) * reach * 1.2, u + math.cos(a) * long, v + math.sin(a) * long,
                INK_R, 0.0025)


def coast(pen, pts, t=0.008):
    for (u0, v0), (u1, v1) in zip(pts, pts[1:]):
        pen(u0, v0, u1, v1, INK, t)


def wander(u0, v0, u1, v1, steps, rough, seed):
    """A coast nobody ruled: from one point to another, by way of every inlet."""
    k = random.Random(seed)
    pts = []
    for i in range(steps + 1):
        f = i / steps
        swing = 0.0 if i in (0, steps) else k.uniform(-rough, rough)
        pts.append((u0 + (u1 - u0) * f - (v1 - v0) * swing, v0 + (v1 - v0) * f + (u1 - u0) * swing))
    return pts


def scribble(pen, u, v, words, k):
    """A place name, at the size nobody can read from across a room."""
    for n in range(words):
        long = k.uniform(0.05, 0.11)
        pen(u, v, u + long, v, INK, 0.004)
        u += long + 0.025


CH_Y, CH_W, CH_T = 1.5, 1.75, 1.2

# a sea road: two coasts and the water between them
pen = sheet(2.7, CH_Y, CH_W, CH_T)
k = random.Random(5)
coast(pen, wander(0.05, 0.95, 0.62, 0.05, 14, 0.09, 11))
coast(pen, wander(1.02, 1.15, 1.70, 0.42, 12, 0.10, 12))
for (iu, iv, ir) in ((0.92, 0.42, 0.06), (1.12, 0.26, 0.04), (0.74, 0.70, 0.035)):
    ring = [(iu + math.cos(a / 5 * math.pi * 2) * ir * k.uniform(0.7, 1.2), iv + math.sin(a / 5 * math.pi * 2) * ir * k.uniform(0.7, 1.2)) for a in range(5)]
    coast(pen, ring + ring[:1], 0.006)
rose(pen, 1.38, 0.24, 0.13, long=0.0)
rose(pen, 0.80, 0.98, 0.07, long=0.9)
scribble(pen, 0.10, 0.30, 3, k)
scribble(pen, 1.25, 0.86, 2, k)
scribble(pen, 0.12, 0.62, 2, k)

# the harbour, which is the one people stand in front of
HB_Z = 6.0
pen = sheet(HB_Z, CH_Y, CH_W, CH_T)
k = random.Random(9)
SEA = 0.62                                                                # the waterline, up the sheet
pen(0.10, SEA, 0.74, SEA, INK, 0.011)                                     # the Long Quay, ruled
pen(0.10, SEA - 0.035, 0.74, SEA - 0.035, INK, 0.004)
for bu in (0.20, 0.40, 0.60):                                             # three berths
    pen(bu, SEA, bu, SEA + 0.07, INK, 0.006)
    pen(bu - 0.05, SEA + 0.07, bu + 0.05, SEA + 0.07, INK, 0.004)
for i, pu in enumerate((0.84, 0.94, 1.04, 1.14)):                         # four piers
    pen(pu, SEA, pu, SEA + 0.26, INK, 0.010)
pen(0.74, SEA, 1.20, SEA, INK, 0.008)
pen(1.09, SEA + 0.05, 1.19, SEA + 0.24, INK_R, 0.007)                     # and the last struck through
pen(1.19, SEA + 0.05, 1.09, SEA + 0.24, INK_R, 0.007)
coast(pen, [(1.20, SEA), (1.27, SEA - 0.04), (1.36, SEA - 0.065), (1.45, SEA - 0.06), (1.52, SEA - 0.02), (1.56, SEA + 0.03)])   # the Strand
pen(1.56, SEA + 0.03, 1.68, SEA + 0.03, INK, 0.011)                       # the seawall runs out
for a0, a1 in ((0.0, 0.33), (0.33, 0.67), (0.67, 1.0)):                   # a small black arch at the end of it
    pen(1.645 - math.cos(a0 * math.pi) * 0.035, SEA + 0.03 + math.sin(a0 * math.pi) * 0.045,
        1.645 - math.cos(a1 * math.pi) * 0.035, SEA + 0.03 + math.sin(a1 * math.pi) * 0.045, INK, 0.009)
pen(0.10, SEA - 0.16, 1.50, SEA - 0.16, INK, 0.004)                       # one street, and then hatching
pen(0.28, SEA - 0.035, 0.28, SEA - 0.16, INK, 0.004)
pen(0.24, SEA - 0.13, 0.36, SEA - 0.13, INK, 0.004)                       # the Weighhouse: a square with a balance in it
pen(0.24, SEA - 0.05, 0.36, SEA - 0.05, INK, 0.004)
pen(0.24, SEA - 0.13, 0.24, SEA - 0.05, INK, 0.004)
pen(0.36, SEA - 0.13, 0.36, SEA - 0.05, INK, 0.004)
pen(0.27, SEA - 0.085, 0.33, SEA - 0.085, INK_R, 0.004)
pen(0.30, SEA - 0.115, 0.30, SEA - 0.065, INK_R, 0.004)
for hu in [0.14 + 0.055 * i for i in range(26)]:
    pen(hu, SEA - 0.20, hu + 0.07, SEA - 0.20 - k.uniform(0.12, 0.34), INK, 0.003)
for su, sv in ((0.20, 0.16), (0.40, 0.17), (0.60, 0.15), (0.32, 0.30), (0.55, 0.36), (0.80, 0.42), (1.00, 0.40),
               (1.30, 0.20), (1.45, 0.24), (1.20, 0.42), (0.14, 0.40), (1.55, 0.44)):   # soundings, in fathoms
    pen(su, SEA + sv, su + 0.02, SEA + sv, INK, 0.006)
    pen(su + 0.035, SEA + sv, su + 0.05, SEA + sv, INK, 0.006)
rose(pen, 0.17, 1.03, 0.09)
scribble(pen, 0.22, SEA + 0.115, 2, k)
scribble(pen, 0.86, SEA + 0.32, 2, k)
scribble(pen, 1.30, SEA - 0.115, 1, k)
c.clue("chart", -W, CH_Y, HB_Z, "The harbour chart", size=(CH_W, CH_T, 0.12), yaw=90, back=1.05,
       see="The harbour, drawn by a hand that has brought a keel into it. Reading from the west: the Long Quay, "
           "three berths, and at each a number for the water under it at the ebb. The four piers, the last of "
           "them struck through in red. The Strand, where hulls are laid over to be scraped. Past the Strand the "
           "seawall runs out, and at the end of it somebody has inked a small black arch and written no depth "
           "beside it at all. Inland the chartmaker loses interest. {weighhouse-ledger|The Weighhouse} is a "
           "square with a balance drawn in it. The rest of the ward is hatching.")

# a far coast, mostly sea
pen = sheet(8.4, CH_Y + 0.12, 1.2, 0.95)
k = random.Random(21)
coast(pen, wander(0.05, 0.22, 1.15, 0.30, 16, 0.07, 23))
rose(pen, 0.60, 0.66, 0.10, long=0.5)
scribble(pen, 0.2, 0.10, 3, k)

# ================================================================ the counter
BX0, BX1, BZ0, BZ1, BTOP = -0.9, 4.1, 9.45, 10.1, 1.04
c.box(BX0, 0.0, BZ0 + 0.05, BX1, BTOP - 0.05, BZ1, OAK)
c.box(BX0 - 0.07, BTOP - 0.05, BZ0 - 0.04, BX1 + 0.07, BTOP, BZ1 + 0.05, OAK_L)
c.box(BX0, 0.0, BZ0 + 0.02, BX1, 0.14, BZ0 + 0.05, OAK_D)
c.box(BX0, 0.16, BZ0 - 0.06, BX1, 0.20, BZ0 + 0.05, BRASS, metal=True)    # the rail your boot goes on
n = 6
for i in range(n + 1):
    sx = BX0 + (BX1 - BX0) * i / n
    c.box(sx - 0.05, 0.14, BZ0 + 0.02, sx + 0.05, BTOP - 0.05, BZ0 + 0.05, OAK_D)
c.box(BX0 - 0.02, 0.0, BZ0 + 0.05, BX0, BTOP - 0.05, BZ1, OAK_D)
for bx, kind in ((-0.4, "SM_Prop_Goblet_01"), (-0.2, "SM_Prop_Goblet_01"), (0.0, "SM_Prop_Goblet_01"), (3.3, "SM_Prop_Tankard_01"),
                 (3.55, "SM_Prop_Tankard_01")):
    cup(bx, BZ1 - 0.2, y=BTOP, kind=kind)
c.box(0.8, BTOP, BZ0 + 0.22, 1.1, BTOP + 0.02, BZ0 + 0.44, (0.55, 0.52, 0.45), yaw=12)   # the cloth he has been at the cups with
c.put("SM_Prop_Barrel_Small_01", 3.75, BTOP, BZ0 + 0.33, ghost=True)      # the day's cask, tapped
c.box(3.73, BTOP + 0.2, BZ0 + 0.02, 3.77, BTOP + 0.24, BZ0 + 0.1, BRASS, metal=True)

# behind it: the casks, and the bottles nobody asks the price of
c.put("SM_Prop_Barrel_Shelf_Large_01", 0.25, 0.0, D - 0.44)
c.put("SM_Prop_Barrel_Shelf_Small_01", 2.45, 0.0, D - 0.47)
for sy in (1.2, 1.62, 2.04):
    c.box(3.75, sy, D - 0.26, 5.3, sy + 0.035, D, OAK_D)
    bx = 3.85
    while bx < 5.22:
        tall = rng.uniform(0.17, 0.24)
        col = r.tone(GLASS if rng.random() < 0.7 else GLASS_B, 0.06)
        c.box(bx - 0.04, sy + 0.035, D - 0.17, bx + 0.04, sy + 0.035 + tall, D - 0.09, col)
        c.box(bx - 0.015, sy + 0.035 + tall, D - 0.145, bx + 0.015, sy + 0.035 + tall + 0.09, D - 0.115, col)
        bx += rng.uniform(0.13, 0.22)
c.box(3.75, 1.2, D - 0.26, 3.79, 2.08, D, OAK_D)
c.box(5.26, 1.2, D - 0.26, 5.3, 2.08, D, OAK_D)
r.lantern(0.3, 3.0, BZ0 + 0.3, energy=1.5, reach=6.0, shadow=False)
r.lantern(2.9, 3.0, BZ0 + 0.3, energy=1.5, reach=6.0, shadow=False)
r.lantern(-3.1, 3.0, 4.6, energy=1.5, reach=6.5, shadow=False)            # and one for the men reading the wall

# ================================================================ who is in
HERO = "Chr_FantasyHero_Preset_%d"
SKIN = "PolygonFantasyHero_Texture_%s"
GOODWIFE, GOODMAN = "SM_Gen_Chr_Peasent_Female_01", "SM_Gen_Chr_Peasent_Male_01"

c.person(HERO % 6, 1.7, 0, BZ1 + 0.65, yaw=0, clip="stand", name="Master Venn", who="venn", job="trade", call="Landlord")
# two masters with a chart between them, and a third who would rather have the fire
# -- Bregga of the Promise and Vane of the Deep Keel, the fishbone's two big hulls, who don't like each other
c.person(HERO % 17, MX - 0.98, 0, MZ - 0.45, face=(MX, MZ - 0.45), clip="sit", seated=True, name="Captain Wull Bregga",
         who="bregga", job="maritime", call="Ship's master")
c.person(HERO % 25, MX + 0.98, 0, MZ + 0.45, face=(MX, MZ + 0.45), clip="sit", seated=True, name="Captain Sorrel Vane",
         who="vane", job="maritime", call="Ship's master")
c.person(HERO % 34, W - 2.0, 0, HZ + 1.75, face=(W - 0.8, HZ + 0.3), clip="stand", job="maritime", call="Ship's mate")
# a factor with his papers, and one reading the harbour off the wall
c.person(HERO % 19, FX + 0.4, 0, FZ + 0.92, face=(FX + 0.4, FZ), clip="sit", seated=True, job="trade", call="Factor")
c.person(HERO % 43, -3.9, 0, 4.7, face=(-W, 4.7), clip="idle_look", job="trade", call="Factor")
# the house
c.person(GOODWIFE, -0.4, 0, 7.0, face=(2.6, 7.6), job="serf", call="Tapster")
c.person(GOODMAN, 4.7, 0, 10.9, face=(2.4, 9.0), job="serf", call="Potboy")
# and the door's two, the old Gull's: Ox on days, Kled on nights, an hour or two both (game/nemesis.gd)
c.person(HERO % 50, -1.3, 0, 1.5, face=(0.0, 5.0), clip="stand", name="Ox Gullbane", job="serf", call="Bouncer",
         hours=(11, 20))
c.person(HERO % 71, 1.4, 0, 1.4, face=(0.0, 5.0), clip="stand", name="Kled Tarbeck", job="serf", call="Bouncer",
         hours=(18, 3))
# Finch, ten till three, in the worn place on the corner settle: the snug the Mission's sheet means
# (game/tenant.gd). The same man as the east end's, in the same shirt.
c.person(HERO % 9, -W + 0.78, 0, 9.5, face=(KX, 9.5), clip="sit", seated=True, skin=SKIN % "04_C", name="Finch",
         who="finch", job="wastrel", call="Quiet tenant", hours=(22, 3),
         bare=("Attach", "Torso", "Leg", "Hips_", "ArmLower", "ArmUpper", "Hand", "HeadCoverings"),
         wear=("Chr_Torso_Male_21", "Chr_Hips_Male_11", "Chr_LegLeft_Male_11", "Chr_LegRight_Male_11",
               "Chr_ArmUpperLeft_Male_04", "Chr_ArmUpperRight_Male_04", "Chr_ArmLowerLeft_Male_04",
               "Chr_ArmLowerRight_Male_04", "Chr_HandLeft_Male_01", "Chr_HandRight_Male_01"))
c.clue("snug", -W + 0.28, 0.0, 8.97, "The snug", lead="gull-door", size=(0.62, 1.3, 0.16))
c.clue("settle", -W + 0.08, SEAT, 11.0, "The corner settle", lead="snug-stool", size=(0.2, 1.25, 1.0))

c.place("gull.floor", 0.0, 0, 5.5, "hall", site="K03")
c.place("gull.counter", 1.7, 0, 8.7, "counter", site="K03")

c.title = ("The Docks of Granadad", "The Gilded Gull", "")
c.defaults = {"mood": "room"}

c.camera("in at the door", [0.0, 1.68, 1.3], [0.6, 1.3, 10.0], 76)
c.camera("the hearth", [-0.6, 1.66, 2.4], [4.6, 1.1, 4.8], 70)
c.camera("the masters", [0.2, 1.66, 6.3], [3.2, 0.9, 4.0], 66)
c.camera("the chart wall", [0.6, 1.66, 4.2], [-5.2, 1.7, 5.2], 78)
c.camera("the harbour chart", [-3.6, 1.66, HB_Z + 0.1], [-5.4, 2.08, HB_Z], 56)
c.camera("the counter", [0.6, 1.66, 6.6], [2.0, 1.25, 10.6], 70)
c.camera("across the counter", [1.7, 1.62, 8.85], [1.7, 1.45, 10.75], 62)
c.camera("the corner", [-1.4, 1.66, 8.3], [-4.6, 0.7, 10.9], 70)
c.camera("the snug", [-3.3, 1.5, 8.0], [-5.0, 0.85, 9.6], 60)
c.camera("back to the door", [1.2, 1.9, 9.0], [-0.6, 1.3, 0.0], 78)
c.camera("the pegs", [-0.2, 1.6, 2.2], [-1.8, 1.4, 0.0], 60)

if __name__ == "__main__":
    c.write()
