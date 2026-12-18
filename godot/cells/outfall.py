#!/usr/bin/env python3
"""The Outfall -- the sewer under the east end, in by the grate that was never a grate.

You come in at the north end, at the bars, with the evening behind you. The Grate Arm runs south
under the ward: a brick barrel, a dry channel down its west side and a walk down its east. It
lets into the Junction, where the city's own drain comes in barred from the south and somebody
keeps a lamp. East out of the Junction, a hole knocked through the brick: the cut. Past it the
Cut itself, an old stone cellar full of casks, and two men who run oil. A door in its east wall,
a low passage north and south. North, the cellar under the Drowned Hold, with the hole in its
roof and nobody in it. South, the Holdout: a barricade, a lamp, six beds, one man, and the stair
the crew cut down into the old stone.

North is -z. The walks are y 0. One square of the plan is 1.2, and the plan's north-west corner
is the origin; the arm runs further north than the plan had it, because a sewer is long.

    python cells/outfall.py        writes licensed/scenes/outfall.json
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from roomkit import Room  # noqa: E402

c = Cell("outfall")
TOP = 4.2                                           # how high the ground goes over all of it
# the Grate Arm
AX0, AX1, AZ0, AZ1 = 8.4, 10.8, -6.0, 6.0
ASPRING, ACROWN = 1.5, 2.55
CHAN = -0.28                                        # the channel's bed
KERB = 9.3                                          # where the walk drops into it
MX, MW, MSPRING, MCROWN = 9.6, 0.92, 0.95, 1.55     # the mouth, the size it is from outside
# the Junction
JX0, JX1, JZ0, JZ1, JH = 3.6, 14.4, 6.0, 12.0, 3.4
DX0, DX1, DCROWN = 6.0, 8.4, 1.15                   # the city's drain, in the south wall
BASIN = 9.6                                         # the channel widens to it south of here
# the cut through the brick
PZ0, PZ1, PH = 8.3, 9.7, 2.1
# the Cut
KX0, KX1, KZ0, KZ1, KH = 18.0, 30.0, 6.0, 13.2, 2.9
KD0, KD1 = 9.55, 10.85                              # its east door
# the passage
CX0, CX1, CZ0, CZ1, CH = 31.2, 32.8, 1.2, 13.6, 2.35
RD0, RD1 = 3.55, 4.85                               # the door to the cellar under the Hold
HD0, HD1 = 11.95, 13.25                             # the door to the Holdout
DH = 2.05                                           # a door's head down here
# under the Hold
RX0, RX1, RZ0, RZ1, RH = 34.0, 44.8, 1.2, 7.2, 3.6
BX0, BX1, BZ0, BZ1 = 38.0, 41.2, 1.8, 4.8           # the breach: the hole in the Hold's floor, from under it
# the Holdout
HX0, HX1, HZ0, HZ1, HH = 34.0, 46.0, 10.8, 18.0, 2.8
BAR_Z, BAR_X1 = 14.0, 41.25                         # the barricade, and where it stops
WX0, WX1, WZ0, WZ1, DEEP = 40.8, 45.4, 15.9, 17.1, -2.3   # the stair the crew cut, and how far down it goes

r = Room(c, JH, seed=23)
rng = random.Random(23)
BRICK = (0.34, 0.205, 0.155)
BRICK_D = (0.235, 0.15, 0.118)
STONE = (0.33, 0.325, 0.32)
STONE_D = (0.22, 0.218, 0.215)
r.STONE, r.STONE_D = STONE, STONE_D
r.TIMBER, r.TIMBER_D = (0.27, 0.195, 0.13), (0.17, 0.122, 0.085)
TIMBER, TIMBER_D, IRON = r.TIMBER, r.TIMBER_D, r.IRON
FLAG = (0.27, 0.262, 0.25)
MUD = (0.12, 0.10, 0.08)
SILT = (0.21, 0.18, 0.14)
WET = (0.06, 0.052, 0.045)
EARTH = (0.15, 0.13, 0.11)
DUST = (0.30, 0.28, 0.25)
RUST = (0.42, 0.17, 0.06)
BAR = (0.13, 0.085, 0.06)
CHALK = (0.86, 0.85, 0.80)
BOARD = (0.29, 0.235, 0.175)
BOARD_NEW = (0.62, 0.50, 0.33)
TICK = (0.50, 0.44, 0.30)
WOOL = (0.30, 0.28, 0.25)
SACKING = (0.36, 0.30, 0.20)
LINEN = (0.34, 0.22, 0.15)                          # a strip of it, stiff and brown
HEMP = (0.50, 0.42, 0.28)
SKY = (0.62, 0.74, 1.0)                             # the evening, the way the Hold has it
WARM = (1.0, 0.66, 0.34)
DARK = (0.02, 0.02, 0.022)
KINDS = {"brick": (0.26, 0.5, 1.05, BRICK, 0.03), "stone": (0.52, 0.9, 1.7, STONE, 0.04)}


def tone(col, spread=0.07):
    k = 1.0 + rng.uniform(-spread, spread)
    return tuple(v * k for v in col)


def core(x0, z0, x1, z1, col, y0=-0.6, y1=TOP):
    """The ground a wall is the face of."""
    c.box(x0, y0, z0, x1, y1, z1, col)


def face(axis, at, a0, a1, out, kind, y0=0.0, y1=3.0):
    """Every other course of a wall, standing proud of it, each length its own shade. `axis` "x" is a
    wall whose face is the plane x = at and runs a0..a1 north to south; "z" one that runs west to
    east. `out` is which way it faces."""
    course, lo, hi, col, proud = KINDS[kind]
    y, k = y0, 0
    while y < y1 - 0.06:
        yt = min(y + course, y1)
        if k % 2 == 0:
            a = a0
            half = (k // 2) % 2 == 1                # break joint
            while a < a1 - 0.01:
                b = a + rng.uniform(lo, hi) * (0.5 if half else 1.0)
                half = False
                if a1 - b < 0.4:
                    b = a1
                if axis == "x":
                    c.box(at, y, a + 0.01, at + out * proud, yt, b - 0.01, tone(col))
                else:
                    c.box(a + 0.01, y, at, b - 0.01, yt, at + out * proud, tone(col))
                a = b
        y = yt
        k += 1


def frame(axis, at, a0, a1, head, deep=0.16):
    """A timber frame in a doorway: two posts and a cap. `at` is the middle of the wall it's in."""
    for a in (a0 + 0.07, a1 - 0.07):
        if axis == "x":
            c.box(at - deep, 0.0, a - 0.07, at + deep, head, a + 0.07, tone(TIMBER))
        else:
            c.box(a - 0.07, 0.0, at - deep, a + 0.07, head, at + deep, tone(TIMBER))
    if axis == "x":
        c.box(at - deep, head - 0.16, a0, at + deep, head, a1, tone(TIMBER_D))
    else:
        c.box(a0, head - 0.16, at - deep, a1, head, at + deep, tone(TIMBER_D))


def arc(n=8, a=(AX1 - AX0) / 2, b=ACROWN - ASPRING):
    """The barrel's ring in n flats: each one's middle, its length and its lean."""
    pts = [((AX0 + AX1) / 2 + a * math.cos(math.pi * i / n), ASPRING + b * math.sin(math.pi * i / n)) for i in range(n + 1)]
    out = []
    for (xa, ya), (xb, yb) in zip(pts, pts[1:]):
        dx, dy = xb - xa, yb - ya
        run = math.hypot(dx, dy)
        out.append(((xa + xb) / 2, (ya + yb) / 2, run, math.degrees(math.atan2(dy, dx)), (dy / run, -dx / run)))
    return out


# ================================================================ the Grate Arm
core(AX0 - 0.5, AZ0, AX0, JZ0 - 0.5, BRICK_D, y1=ASPRING)                       # west, to the spring of the barrel
core(AX1, AZ0, AX1 + 0.5, JZ0 - 0.5, BRICK_D, y1=ASPRING)
face("x", AX0, AZ0, JZ0 - 0.5, 1, "brick", y0=CHAN, y1=ASPRING - 0.1)
face("x", AX1, AZ0, JZ0 - 0.5, -1, "brick", y0=0.0, y1=ASPRING - 0.1)
for x, out in ((AX0, 1), (AX1, -1)):                                            # the course the barrel springs from
    c.box(x, ASPRING - 0.1, AZ0, x + out * 0.06, ASPRING, JZ0 - 0.5, tone(BRICK, 0.03))
for mx, my, run, lean, (nx, ny) in arc():                                       # the barrel
    for z0, z1 in ((AZ0, -0.1), (-0.1, JZ0 - 0.1)):
        c.box(mx + nx * 0.3 - run / 2 - 0.13, my + ny * 0.3 - 0.3, z0, mx + nx * 0.3 + run / 2 + 0.13, my + ny * 0.3 + 0.3, z1,
              tone(tuple(v * 0.9 for v in BRICK), 0.04), roll=lean)
RIBS = (-4.3, -1.3, 1.7, 4.6)
for rz in RIBS:                                                                 # and its ribs, down to the walk
    for mx, my, run, lean, (nx, ny) in arc():
        c.box(mx + nx * 0.07 - run / 2 - 0.05, my + ny * 0.07 - 0.13, rz - 0.18, mx + nx * 0.07 + run / 2 + 0.05,
              my + ny * 0.07 + 0.13, rz + 0.18, tone(BRICK, 0.05), roll=lean)
    c.box(AX0, CHAN, rz - 0.18, AX0 + 0.06, ASPRING, rz + 0.18, tone(BRICK, 0.05))
    c.box(AX1 - 0.06, 0.0, rz - 0.18, AX1, ASPRING, rz + 0.18, tone(BRICK, 0.05))
# the walk down the east side, and the channel beside it; at the bars the channel is the whole width
c.box(KERB, -0.6, AZ0 + 1.2, AX1, -0.19, JZ0, STONE_D)
r.flags(KERB, AZ0 + 1.2, AX1, JZ0, col=FLAG, course=1.2, length=0.9)
c.box(AX0, -0.9, AZ0 - 0.5, AX1, CHAN, JZ0, MUD)
for sx, sz, sw, sl in ((8.62, -3.9, 0.22, 2.4), (9.0, 0.6, 0.3, 3.1), (8.7, 3.9, 0.26, 1.9), (9.9, -5.4, 0.5, 0.7)):
    c.box(sx - sw / 2, CHAN, sz - sl / 2, sx + sw / 2, CHAN + 0.008, sz + sl / 2, tone(SILT), yaw=rng.uniform(-4, 4))
# what was dragged down it: two heels, side by side, from the dark to the foot of the bars
for off in (-0.11, 0.11):
    c.ramp(8.86 + off, 5.6, 8.8 + off, 1.4, CHAN + 0.012, CHAN + 0.012, 0.06, 0.02, WET)
    c.ramp(8.8 + off, 1.4, 9.0 + off, -3.2, CHAN + 0.012, CHAN + 0.012, 0.06, 0.02, WET)
    c.ramp(9.0 + off, -3.2, 9.45 + off, -5.75, CHAN + 0.012, CHAN + 0.012, 0.06, 0.02, WET)
c.clue("drag", 8.85, CHAN, -1.6, "The channel", size=(3.4, 0.32, 0.9), yaw=90, back=1.0,
       see="Two furrows in the silt, a heel wide, side by side. They come out of the dark behind you and they stop at "
           "the foot of the bars. Nobody walked him here. They meant the ebb to have him, and it would have. The grate "
           "{mission-body|kept him}. Now look at the bars from this side. Five are sawn through, top and bottom, and "
           "bedded back in a paste of rust. That is not a grate. It is a door, and whoever uses it shuts it behind him.")

# the north end: the mouth, the bars in it, and the evening outside
core(AX0 - 0.5, AZ0 - 0.5, MX - MW, AZ0, BRICK_D, y1=3.3)
core(MX + MW, AZ0 - 0.5, AX1 + 0.5, AZ0, BRICK_D, y1=3.3)
core(MX - MW, AZ0 - 0.5, MX + MW, AZ0, BRICK_D, y0=MCROWN, y1=3.3)
for side in (-1, 1):
    c.box(MX + side * MW - 0.3, MCROWN - 0.3, AZ0 - 0.48, MX + side * MW + 0.3, MCROWN + 0.3, AZ0 - 0.02, BRICK_D, roll=45)
    c.box(MX + side * (MW + 0.14) - 0.16, CHAN, AZ0 - 0.02, MX + side * (MW + 0.14) + 0.16, MSPRING - 0.2, AZ0 + 0.06,
          tone(BRICK, 0.04))
for i in range(9):
    a = math.radians(180.0 * i / 8)
    vx, vy = MX + (MW + 0.14) * math.cos(a), MSPRING + (MCROWN - MSPRING + 0.14) * math.sin(a)
    c.box(vx - 0.16, vy - 0.2, AZ0 - 0.02, vx + 0.16, vy + 0.2, AZ0 + 0.06,
          tuple(v * (1.1 if i % 2 else 0.95) for v in BRICK), roll=90 - 180.0 * i / 8)
for i in range(7):
    bx = MX + (i - 3) * 0.25
    top = MSPRING + (MCROWN - MSPRING) * math.sqrt(max(0.0, 1.0 - ((bx - MX) / MW) ** 2))
    c.box(bx - 0.022, CHAN - 0.05, AZ0 - 0.27, bx + 0.022, top + 0.05, AZ0 - 0.225, BAR)
    if 0 < i < 6:                                                               # where they were cut, and what holds them
        for cut in (CHAN + 0.16, top - 0.2):
            c.box(bx - 0.042, cut - 0.035, AZ0 - 0.29, bx + 0.042, cut + 0.035, AZ0 - 0.205, tone(RUST, 0.12))
for ry in (0.18, 1.0):
    c.box(MX - MW, ry - 0.02, AZ0 - 0.285, MX + MW, ry + 0.02, AZ0 - 0.21, BAR)
c.box(7.4, -0.9, AZ0 - 2.3, 11.8, CHAN, AZ0 - 0.5, (0.36, 0.31, 0.24), glow=0.16)             # the strand
c.box(7.4, CHAN, AZ0 - 2.4, 11.8, 1.42, AZ0 - 2.3, (0.17, 0.23, 0.30), glow=0.5)              # the harbour
c.box(7.4, 1.42, AZ0 - 2.4, 11.8, 1.66, AZ0 - 2.3, (0.98, 0.70, 0.46), glow=1.3)              # the last of the day on it
c.box(7.4, 1.66, AZ0 - 2.4, 11.8, 3.9, AZ0 - 2.3, (0.56, 0.66, 0.86), glow=1.1)
c.box(7.4, 3.9, AZ0 - 2.4, 11.8, 4.0, AZ0 - 0.5, (0.56, 0.66, 0.86), glow=0.9)
for x in (7.3, 11.8):
    c.box(x, CHAN, AZ0 - 2.4, x + 0.1, 3.9, AZ0 - 0.5, (0.20, 0.25, 0.31), glow=0.4)
c.spot((MX, 1.45, AZ0 - 1.9), (MX - 0.05, CHAN, 0.0), color=SKY, energy=10.0, reach=17.0, angle=27, fall=0.45, dust=1.2)
c.lamp(MX, 1.5, 1.6, color=SKY, energy=0.6, reach=8.0, shadow=False, fall=0.8)
c.door("grate", MX, CHAN, AZ0 - 0.2, 0, to="east_end", at="outfall", label="Out by the grate", wide=2.0 * MW, tall=2.4)
c.place("grate", 9.95, 0.0, AZ0 + 1.9, "spawn", yaw=180)
c.room("The Grate Arm", AX0, AZ0 - 0.5, AX1, JZ0 - 0.3)

# ================================================================ the Junction
core(JX0 - 0.5, JZ0 - 0.5, AX0, JZ0, BRICK_D)                                   # north, either side of the arm
core(AX1, JZ0 - 0.5, JX1 + 0.5, JZ0, BRICK_D)
core(AX0, JZ0 - 0.5, AX1, JZ0, BRICK_D, y0=ACROWN)
face("z", JZ0, JX0, AX0, 1, "brick", y1=JH)
face("z", JZ0, AX1, JX1, 1, "brick", y1=JH)
for i, (mx, my, run, lean, (nx, ny)) in enumerate(arc()):                       # the arm's ring, on this side
    c.box(mx + nx * 0.17 - run / 2 - 0.04, my + ny * 0.17 - 0.17, JZ0, mx + nx * 0.17 + run / 2 + 0.04, my + ny * 0.17 + 0.17,
          JZ0 + 0.07, tuple(v * (1.1 if i % 2 else 0.95) for v in BRICK), roll=lean)
core(JX0 - 0.5, JZ0 - 0.5, JX0, JZ1 + 0.5, BRICK_D)                             # west
face("x", JX0, JZ0, JZ1, 1, "brick", y1=JH)
core(JX0 - 0.5, JZ1, DX0, JZ1 + 0.5, BRICK_D)                                   # south, with the city's drain in it
core(DX1, JZ1, JX1 + 0.5, JZ1 + 0.5, BRICK_D)
core(DX0, JZ1, DX1, JZ1 + 0.5, BRICK_D, y0=DCROWN)
face("z", JZ1, JX0, DX0, -1, "brick", y1=JH)
face("z", JZ1, DX1, JX1, -1, "brick", y1=JH)
face("z", JZ1, DX0, DX1, -1, "brick", y0=DCROWN + 0.26, y1=JH)
for side, x in ((-1, DX0), (1, DX1)):
    c.box(x - 0.3, DCROWN - 0.3, JZ1 + 0.02, x + 0.3, DCROWN + 0.3, JZ1 + 0.48, BRICK_D, roll=45)
    core(x - (0.4 if side < 0 else 0.0), JZ1 + 0.5, x + (0.4 if side > 0 else 0.0), JZ1 + 3.0, BRICK_D, y1=DCROWN + 0.4)
c.box(DX0 - 0.4, DCROWN, JZ1 + 0.5, DX1 + 0.4, DCROWN + 0.4, JZ1 + 3.0, BRICK_D)
c.box(DX0 - 0.4, -0.9, JZ1 + 3.0, DX1 + 0.4, DCROWN + 0.4, JZ1 + 3.2, DARK)
c.box(DX0, -0.9, JZ1, DX1, CHAN, JZ1 + 3.0, MUD)
for i in range(9):                                                              # and its bars, which nobody has cut
    bx = DX0 + 0.15 + i * (DX1 - DX0 - 0.3) / 8
    c.box(bx - 0.028, CHAN - 0.05, JZ1 + 0.16, bx + 0.028, DCROWN + 0.05, JZ1 + 0.215, BAR)
for ry in (0.02, 0.62):
    c.box(DX0, ry - 0.025, JZ1 + 0.14, DX1, ry + 0.025, JZ1 + 0.235, BAR)
# east: the ground between the Junction and the Cut, brick this side and cellar stone that, with the cut through it
MID = 16.2
for z0, z1 in ((JZ0 - 0.5, PZ0), (PZ1, KZ1 + 0.5)):
    core(JX1, z0, MID, z1, BRICK_D)
    core(MID, z0, KX0, z1, STONE_D)
core(JX1, PZ0, MID, PZ1, BRICK_D, y0=PH)
core(MID, PZ0, KX0, PZ1, STONE_D, y0=PH)
face("x", JX1, JZ0, PZ0, -1, "brick", y1=JH)
face("x", JX1, PZ1, JZ1, -1, "brick", y1=JH)
c.box(JX0, JH, JZ0, JX1, JH + 0.5, JZ1, tuple(v * 0.85 for v in BRICK_D))       # overhead
for bz in (7.9, 10.1):
    for x0, x1 in ((JX0, 7.1), (7.1, 10.9), (10.9, JX1)):
        c.box(x0, JH - 0.3, bz - 0.22, x1, JH, bz + 0.22, tone(BRICK, 0.05))
# the floor, and the channel through it: in from the drain, a basin before the bars, then north up the arm
for x0, z0, x1, z1 in ((JX0, JZ0, AX0, BASIN), (JX0, BASIN, DX0, JZ1), (KERB, JZ0, JX1, JZ1)):
    c.box(x0, -0.6, z0, x1, -0.19, z1, STONE_D)
    r.flags(x0, z0, x1, z1, col=FLAG, course=1.2, length=1.5)
c.box(AX0, -0.9, JZ0, KERB, CHAN, BASIN, MUD)
c.box(DX0, -0.9, BASIN, KERB, CHAN, JZ1, MUD)
c.box(6.5, CHAN, 10.2, 8.6, CHAN + 0.008, 11.6, tone(SILT), yaw=8)
# the crew's count, in chalk on the brick beside the drain: fives, and what was left over
TX = 9.75
c.box(TX - 0.12, 1.0, JZ1 - 0.034, TX + 1.62, 1.88, JZ1, tuple(v * 0.88 for v in BRICK))   # the brick it's on, rubbed flat
for row, groups in ((1.62, 5), (1.36, 5), (1.10, 3)):
    for g in range(groups):
        gx = TX + g * 0.3
        for s in range(4):
            c.box(gx + s * 0.045, row, JZ1 - 0.046, gx + s * 0.045 + 0.014, row + 0.16, JZ1 - 0.034, CHALK)
        c.box(gx - 0.02, row + 0.07, JZ1 - 0.05, gx + 0.17, row + 0.084, JZ1 - 0.036, CHALK, roll=-28)
for s in range(2):
    c.box(TX + 0.9 + s * 0.045, 1.10, JZ1 - 0.046, TX + 0.914 + s * 0.045, 1.26, JZ1 - 0.034, CHALK)
c.clue("tallies", TX + 0.7, 0.95, JZ1 - 0.1, "Chalk on the brick", size=(1.7, 0.95, 0.2), yaw=180,
       see="Chalk, in fives, in a hand that has done a great deal of counting. Thirteen fives and two over. It does not "
           "say what of. Tides, or casks, or nights. Beside it is the city's own drain, barred, and nobody has touched "
           "those bars. A draught goes in between them, steady, and on up under the wall to the "
           "{inner-wall-passport|Inner City}.")
r.lantern(11.6, 3.22, 8.9, energy=3.0, reach=10.5, top=JH + 0.3)
c.room("The Junction", JX0, JZ0 + 0.3, JX1, JZ1)

# ================================================================ the cut
c.box(JX1, -0.6, PZ0, KX0, 0.0, PZ1, EARTH)
for fx in (14.75, 16.2, 17.65):
    frame("x", fx, PZ0, PZ1, PH, deep=0.08)
for bx, bz, by in ((15.3, PZ0 + 0.1, 0.0), (15.52, PZ0 + 0.16, 0.0), (15.4, PZ0 + 0.12, 0.13), (16.9, PZ1 - 0.17, 0.0)):
    c.box(bx, by, bz - 0.06, bx + 0.24, by + 0.12, bz + 0.06, tone(BRICK, 0.1), yaw=rng.uniform(-20, 20))   # what came out of the wall

# ================================================================ the Cut
core(KX0 - 0.5, KZ0 - 0.5, CX0, KZ0, STONE_D)                                   # north
core(KX0 - 0.5, KZ1, CX0, KZ1 + 0.5, STONE_D)                                   # south
face("z", KZ0, KX0, KX1, 1, "stone", y1=KH)
face("z", KZ1, KX0, KX1, -1, "stone", y1=KH)
face("x", KX0, KZ0, PZ0, 1, "stone", y1=KH)
face("x", KX0, PZ1, KZ1, 1, "stone", y1=KH)
core(KX1, KZ0, CX0, KD0, STONE_D)                                               # east, and the door in it
core(KX1, KD1, CX0, CZ1 + 0.5, STONE_D)
core(KX1, KD0, CX0, KD1, STONE_D, y0=DH)
face("x", KX1, KZ0, KD0, -1, "stone", y1=KH)
face("x", KX1, KD1, KZ1, -1, "stone", y1=KH)
frame("x", KX1 + 0.6, KD0, KD1, DH, deep=0.6)
c.box(KX1, -0.6, KD0, CX0, 0.0, KD1, STONE_D)
c.box(KX0, KH, KZ0, KX1, KH + 0.4, KZ1, TIMBER_D)                               # the floor of whatever is over it
for i in range(6):
    jx = 19.3 + i * 1.9
    c.box(jx - 0.1, KH - 0.26, KZ0, jx + 0.1, KH, KZ1, tone(TIMBER))
c.box(KX0, -0.6, KZ0, KX1, -0.19, KZ1, STONE_D)
r.flags(KX0, KZ0, KX1, KZ1, col=FLAG, course=1.44, length=1.7)
# the casks, where the plan stood them: a lane down the middle from the cut to the door
CASKS = ("SM_Prop_Barrel_01", "SM_Prop_Barrel_02", "SM_Gen_Prop_Barrel_Wood_01", "SM_Gen_Prop_Barrel_Wood_02")
STOOD = ((19.8, 7.8), (22.2, 7.8), (25.8, 7.8), (28.2, 7.8), (21.0, 10.2), (27.0, 10.2), (19.8, 11.4), (22.2, 11.4),
         (25.8, 11.4), (28.2, 11.4))
for i, (bx, bz) in enumerate(STOOD):
    c.put(CASKS[i % 4], bx - 0.3, 0, bz + (0.14 if i % 2 else -0.14), yaw=rng.uniform(0, 360))
    c.put(CASKS[(i + 1) % 4], bx + 0.4, 0, bz + (-0.18 if i % 2 else 0.18), yaw=rng.uniform(0, 360))
    if i % 3 == 0:
        c.put("SM_Prop_Barrel_Small_01", bx - 0.28, 0.9, bz + (0.14 if i % 2 else -0.14), yaw=rng.uniform(0, 360), ghost=True)
c.put("SM_Prop_Barrel_Shelf_Large_01", 20.6, 0, KZ0 + 0.46)
c.put("SM_Prop_Barrel_Shelf_Large_01", 26.9, 0, KZ0 + 0.46)
c.put("SM_Prop_Barrel_Stack_01", 24.0, 0, KZ1 - 0.44, yaw=180)
c.put("SM_Gen_Prop_Sack_Stack_01", 29.3, 0, 12.5, yaw=20)
c.put("SM_Prop_Barrel_Small_01", 23.5, 0, 7.55, yaw=40)                         # the one they use for a table
c.put("SM_Prop_Mug_01", 23.42, 0.65, 7.5, yaw=200, scale=0.5, ghost=True)
r.lantern(23.55, 2.84, 7.62, energy=3.2, reach=10.5, top=KH + 0.3)
c.lamp(28.6, 1.7, 10.2, color=WARM, energy=0.5, reach=5.0, shadow=False)
c.clue("hoops", 22.25, 0.0, 7.8, "The casks", size=(1.5, 1.0, 1.0), yaw=0,
       see="Oil casks, and good ones, tight as drums. Every one has the same maker's mark struck into its top hoop. A "
           "cooper knows his own hoops, and whoever made these has not said so to anybody. The oil is "
           "{mercian-war|Mercian}. With the war gone inland there is not much of that coming over the quay with a "
           "paper on it, so it comes in here. None of this is what you came down for. It is only what paid for the lamp.")
HERO = "Chr_FantasyHero_Preset_%d"
SKIN = "PolygonFantasyHero_Texture_%s"
SMOCK = ("Chr_Torso_Male_25", "Chr_HeadCoverings_No_Hair_01", "Chr_Hips_Male_11", "Chr_LegLeft_Male_11",
         "Chr_LegRight_Male_11", "Chr_ArmUpperLeft_Male_04", "Chr_ArmUpperRight_Male_04", "Chr_ArmLowerLeft_Male_04",
         "Chr_ArmLowerRight_Male_04")                                            # sea-grey smock, knit cap, slops
c.person(HERO % 102, 24.4, 0, 7.8, face=(21.6, 9.1), clip="stand", skin=SKIN % "04_A", job="wastrel", call="Old oil-runner",
         only=True, bare=("Attach", "Torso", "Chr_Hair", "Leg", "Hips_", "ArmLower", "ArmUpper"), wear=SMOCK)
c.person(HERO % 52, 24.9, 0, 10.25, face=(22.4, 9.0), clip="idle_look", skin=SKIN % "04_B", job="wastrel",
         call="Young oil-runner", only=True)
c.room("The Cut", KX0, KZ0, KX1, KZ1)

# ================================================================ the passage
core(CX0 - 0.5, CZ0 - 0.5, CX0, KZ0 - 0.5, STONE_D)                             # west, north of the Cut
core(CX0 - 0.5, CZ0 - 0.5, CX1 + 0.5, CZ0, STONE_D)                             # its north end
core(CX0 - 0.5, CZ1, CX1 + 0.5, CZ1 + 0.5, STONE_D)                             # and its south
core(CX1, CZ0 - 0.5, RX0, RD0, STONE_D)                                         # east, and the two doors in it
core(CX1, RD1, RX0, HD0, STONE_D)
core(CX1, HD1, RX0, HZ1 + 0.5, STONE_D)
for d0, d1 in ((RD0, RD1), (HD0, HD1)):
    core(CX1, d0, RX0, d1, STONE_D, y0=DH)
    frame("x", CX1 + 0.6, d0, d1, DH, deep=0.6)
    c.box(CX1, -0.6, d0, RX0, 0.0, d1, STONE_D)
face("x", CX0, CZ0, KD0, 1, "stone", y1=CH)
face("x", CX0, KD1, CZ1, 1, "stone", y1=CH)
face("x", CX1, CZ0, RD0, -1, "stone", y1=CH)
face("x", CX1, RD1, HD0, -1, "stone", y1=CH)
c.box(CX0, CH, CZ0, CX1, CH + 0.4, CZ1, tuple(v * 0.8 for v in STONE_D))
c.box(CX0, -0.6, CZ0, CX1, -0.19, CZ1, STONE_D)
r.flags(CX0, CZ0, CX1, CZ1, col=tuple(v * 0.9 for v in FLAG), course=1.24, length=0.95)
c.box(CX1 - 0.16, 1.32, 8.3, CX1, 1.38, 8.5, tone(STONE))                       # a stone left proud for a light
r.candle(CX1 - 0.08, 1.38, 8.4, energy=0.8, reach=4.5)
c.box(CX0, 1.32, 2.5, CX0 + 0.16, 1.38, 2.7, tone(STONE))
r.candle(CX0 + 0.08, 1.38, 2.6, lit=False)

# ================================================================ under the Hold
core(RX0 - 0.5, RZ0 - 0.5, RX1 + 0.5, RZ0, STONE_D, y1=TOP + 2.2)               # north
core(RX1, RZ0 - 0.5, RX1 + 0.5, RZ1 + 0.5, STONE_D)                             # east
core(RX0, RZ1, HX1 + 0.5, HZ0, STONE_D)                                         # the ground between this and the Holdout
face("z", RZ0, RX0, RX1, 1, "stone", y1=RH)
face("z", RZ1, RX0, RX1, -1, "stone", y1=RH)
face("x", RX1, RZ0, RZ1, -1, "stone", y1=RH)
face("x", RX0, RZ0, RD0, 1, "stone", y1=RH)
face("x", RX0, RD1, RZ1, 1, "stone", y1=RH)
c.box(RX0, -0.6, RZ0, RX1, 0.0, RZ1, DUST)
# the Hold's floor, from underneath, and where it went through
for x0, z0, x1, z1 in ((RX0, RZ0, BX0, RZ1), (BX1, RZ0, RX1, RZ1), (BX0, RZ0, BX1, BZ0), (BX0, BZ1, BX1, RZ1)):
    c.box(x0, RH, z0, x1, RH + 0.25, z1, tone(BOARD, 0.04))
for jx in (35.0, 36.3, 37.6, 41.7, 43.0, 44.3):
    c.box(jx - 0.11, RH - 0.3, RZ0, jx + 0.11, RH, RZ1, tone(TIMBER))
for jx in (38.9, 40.2):                                                         # the two that broke
    c.box(jx - 0.11, RH - 0.3, BZ1 - 0.2, jx + 0.11, RH, RZ1, tone(TIMBER))
    c.box(jx - 0.11, RH - 0.3, RZ0, jx + 0.11, RH, BZ0 + 0.15, tone(TIMBER))
c.ramp(38.9, BZ1 - 1.7, 38.9, BZ1 - 0.1, RH - 1.25, RH - 0.02, 0.22, 0.3, tone(TIMBER))
c.box(38.82, RH - 1.33, BZ1 - 1.78, 38.98, RH - 1.2, BZ1 - 1.66, BOARD_NEW)                 # where it broke, and shows its heart
c.ramp(40.2, BZ0 + 1.4, 40.2, BZ0 + 0.1, RH - 0.8, RH - 0.02, 0.22, 0.3, tone(TIMBER))
for bx, by, bz, ln, yw, pt in ((38.9, RH + 0.02, 2.5, 2.7, 62, 6), (40.3, RH - 0.06, 3.9, 2.9, -48, -9), (39.5, RH + 0.1, 3.2, 3.6, 12, 4),
                               (40.7, RH + 0.14, 2.6, 2.4, 96, 11), (38.6, RH - 0.1, 4.2, 2.2, -74, -14), (39.9, RH + 0.2, 4.4, 3.3, 28, -5),
                               (39.2, RH + 0.26, 2.1, 3.0, -20, 7), (40.2, RH + 0.3, 3.3, 3.5, 80, -3)):
    c.box(bx - 0.13, by - 0.02, bz - ln / 2, bx + 0.13, by + 0.02, bz + ln / 2, tone(BOARD, 0.12), yaw=yw, pitch=pt)
c.ramp(40.85, 6.5, 40.7, BZ1 - 0.1, 0.02, RH + 0.1, 0.26, 0.04, tone(BOARD, 0.1))          # one that came all the way down
for bx, bz, ln, yw in ((39.0, 3.9, 1.5, 40), (40.3, 2.6, 1.1, -65), (39.7, 4.6, 0.9, 100), (40.9, 3.7, 1.3, 15)):
    c.box(bx - 0.12, 0.0, bz - ln / 2, bx + 0.12, 0.04, bz + ln / 2, tone(BOARD, 0.12), yaw=yw)
c.put("SM_Env_Rubble_Rocks_01", 42.0, 0.06, 2.3, yaw=30, scale=0.55, ghost=True)
# what is over the hole: the dark of the Hold, and the evening through its roof a long way up
for x0, z0, x1, z1 in ((BX0 - 0.3, BZ0 - 0.3, BX0, BZ1 + 0.3), (BX1, BZ0 - 0.3, BX1 + 0.3, BZ1 + 0.3),
                       (BX0, BZ0 - 0.3, BX1, BZ0), (BX0, BZ1, BX1, BZ1 + 0.3)):
    c.box(x0, RH + 0.25, z0, x1, RH + 2.9, z1, (0.05, 0.05, 0.055))
c.box(BX0 - 0.3, RH + 2.9, BZ0 - 0.3, BX1 + 0.3, RH + 3.0, BZ1 + 0.3, (0.03, 0.03, 0.035))
c.box(39.0, RH + 2.86, 2.4, 39.5, RH + 2.9, 4.1, SKY, glow=2.6, yaw=10)
c.box(40.3, RH + 2.86, 2.9, 40.5, RH + 2.9, 4.4, SKY, glow=2.2, yaw=-6)
c.spot((39.7, RH + 2.7, 3.2), (39.4, 0.0, 3.7), color=SKY, energy=13.0, reach=11.0, angle=21, fall=0.35, dust=1.8)
c.lamp(39.6, 2.0, 4.4, color=SKY, energy=0.45, reach=8.0, shadow=False, fall=0.7)
c.lamp(39.5, 0.45, 3.7, color=(0.70, 0.68, 0.70), energy=1.1, reach=7.5, shadow=False, fall=0.55)   # and what the dust gives back
# the room's fill, cold off the stone like the Old Stone's and the Hall's, so the walls and the
# beds read. Spots and not lamps on purpose: the sim's light on you only counts the lamps, so this
# is for your eye and nobody else's -- what sees you down here is the shaft and the dust, same as before
c.spot((35.2, RH - 0.25, 4.2), (43.6, 0.5, 4.2), color=(0.40, 0.46, 0.60), energy=0.38, reach=13.0, angle=62, fall=0.3,
       shadow=False, dust=0.0)
c.spot((43.9, RH - 0.25, 4.2), (35.0, 0.7, 4.4), color=(0.40, 0.46, 0.60), energy=0.24, reach=12.0, angle=58, fall=0.3,
       shadow=False, dust=0.0)
# the rope they went up and down by
c.put("SM_Gen_Prop_Rope_01", 39.35, 0.42, 2.95, ghost=True)
c.put("SM_Gen_Prop_Rope_01", 39.35, 3.38, 2.95, ghost=True)
c.put("SM_Gen_Prop_Rope_03", 39.4, 0.012, 3.0, scale=0.45, ghost=True)
# the two beds: timbers to keep a crate off the floor. One is under the rope. The other has been dragged off.
for sx in (38.4, 39.5, 40.6):
    c.box(sx - 0.07, 0.0, 2.35, sx + 0.07, 0.11, 3.55, tone(TIMBER, 0.1))
c.box(38.1, 0.0, 2.5, 40.95, 0.006, 3.4, (0.25, 0.232, 0.205))
for sx, yw, dz in ((38.4, 0, 0.0), (39.5, -7, 0.05), (40.6, 31, 0.22)):
    c.box(sx - 0.07, 0.0, 5.0 + dz, sx + 0.07, 0.11, 6.2 + dz, tone(TIMBER, 0.1), yaw=yw)
c.box(38.1, 0.0, 5.15, 40.95, 0.006, 6.05, EARTH)
for off in (-0.32, 0.32):
    c.ramp(38.2, 5.6 + off, 35.9, 4.6 + off * 0.8, 0.012, 0.012, 0.09, 0.02, EARTH)
    c.ramp(35.9, 4.6 + off * 0.8, RX0 + 0.1, 4.2 + off * 0.7, 0.012, 0.012, 0.09, 0.02, EARTH)
c.clue("beds", 39.5, 0.0, 4.3, "Timbers in the dust", size=(4.0, 0.35, 3.0), yaw=-90, back=1.5,
       see="Timbers laid in the dust in two sets, to keep two crates up off a wet floor. Over the near set a rope comes "
           "down through the broken boards, and dust has had days to settle where its crate stood: that one went up on "
           "the hoist, and it is on the {drowned-hold|floor over your head} with its lid off. The far set is only bare. "
           "Two furrows go from it to the door. {weighhouse-ledger|The line that was struck} was two crates. One of "
           "them is not anywhere you have been.")
c.room("Under the Hold", RX0, RZ0, RX1, RZ1)

# ================================================================ the Holdout
core(HX0 - 0.5, HZ1, HX1 + 0.5, HZ1 + 0.5, STONE_D)                             # south
core(HX1, HZ0 - 0.5, HX1 + 0.5, HZ1 + 0.5, STONE_D)                             # east
face("z", HZ0, HX0, HX1, 1, "stone", y1=HH)
face("z", HZ1, HX0, HX1, -1, "stone", y1=HH)
face("x", HX1, HZ0, HZ1, -1, "stone", y1=HH)
face("x", HX0, HZ0, HD0, 1, "stone", y1=HH)
face("x", HX0, HD1, HZ1, 1, "stone", y1=HH)
c.box(HX0, HH, HZ0, HX1, HH + 0.4, HZ1, TIMBER_D)
for i in range(6):
    jx = 35.0 + i * 2.0
    c.box(jx - 0.1, HH - 0.24, HZ0, jx + 0.1, HH, HZ1, tone(TIMBER))
# the floor, round the head of the stair
for x0, z0, x1, z1, deep in ((HX0, HZ0, HX1, WZ0, -0.6), (HX0, WZ0, WX0, HZ1, -0.34), (WX0, WZ1, HX1, HZ1, -0.6),
                             (WX1, WZ0, HX1, WZ1, -0.6)):
    c.box(x0, deep, z0, x1, -0.19, z1, STONE_D)
    r.flags(x0, z0, x1, z1, col=FLAG, course=1.3, length=1.5)
# the stair the crew cut, down west under the floor to the old stone
WEST = WX0 - 1.8
c.box(WEST, DEEP - 0.3, WZ0 - 0.4, WX1 + 0.4, -0.19, WZ0, STONE_D)
c.box(WEST, DEEP - 0.3, WZ1, WX1 + 0.4, -0.19, WZ1 + 0.4, STONE_D)
c.box(WX1, DEEP - 0.3, WZ0, WX1 + 0.4, -0.19, WZ1, STONE_D)
c.box(WEST - 0.2, DEEP - 0.3, WZ0, WEST, -0.34, WZ1, DARK)
c.box(WEST, DEEP - 0.3, WZ0, WX0, DEEP, WZ1, EARTH)
STEPS = 9
for i in range(STEPS):
    x1 = WX1 - i * (WX1 - WX0) / STEPS
    x0 = x1 - (WX1 - WX0) / STEPS
    c.box(x0, DEEP - 0.3, WZ0, x1, (i + 1) * DEEP / STEPS, WZ1, tone(STONE_D, 0.05))
slope = math.degrees(math.atan2(-DEEP, WX1 - WX0))
c.box((WX0 + WX1) / 2 - math.hypot(WX1 - WX0, DEEP) / 2, DEEP / 2 - 0.11, WZ0, (WX0 + WX1) / 2 + math.hypot(WX1 - WX0, DEEP) / 2,
      DEEP / 2 - 0.01, WZ1, STONE_D, roll=slope, unseen=True)                   # and what your feet find on it
for s, (cx, cy) in enumerate(((43.9, -0.5), (43.95, -0.62), (44.0, -0.5), (44.05, -0.62), (44.25, -0.56))):   # their tide-chalk
    c.box(cx, cy, WZ0 + 0.002, cx + 0.014, cy + 0.15, WZ0 + 0.012, CHALK)
c.door("down", WX0 - 0.6, DEEP + 1.1, (WZ0 + WZ1) / 2, 90, to="old_stone", at="stair", label="Down the cut stair", walk=True,
       wide=WZ1 - WZ0, tall=2.0)
c.place("stair", 43.4, 0.5 * (43.4 - WX1), (WZ0 + WZ1) / 2, "spawn", yaw=-90)
c.lamp(WX0 + 0.4, DEEP + 1.1, (WZ0 + WZ1) / 2, color=(0.42, 0.78, 0.72), energy=0.9, reach=5.5, shadow=False)
# the barricade: whatever was in the room, and boards across the face of it
c.put("SM_Prop_Crate_01", 34.62, 0, BAR_Z, yaw=4)
c.put("SM_Gen_Prop_Crate_02", 35.75, 0, BAR_Z + 0.05, yaw=92)
c.put("SM_Prop_Barrel_01", 36.75, 0, BAR_Z - 0.05, yaw=70)
c.put("SM_Prop_Crate_Broken_01", 37.65, 0, BAR_Z + 0.08, yaw=-6)
c.put("SM_Gen_Prop_Crate_03", 38.62, 0, BAR_Z, yaw=12)
c.put("SM_Prop_Barrel_02", 39.42, 0, BAR_Z + 0.04, yaw=200)
c.put("SM_Prop_Crate_01", 40.4, 0, BAR_Z - 0.02, yaw=-3)
c.put("SM_Gen_Prop_Crate_03", 34.7, 1.1, BAR_Z + 0.05, yaw=30)
c.put("SM_Gen_Prop_Sack_Stack_01", 41.2, 0, BAR_Z + 0.1, yaw=15)
c.put("SM_Prop_Barrel_Small_01", 40.35, 1.1, BAR_Z, yaw=50)
c.put("SM_Gen_Prop_Sack_01", 36.2, 0.88, BAR_Z + 0.05, yaw=80, ghost=True)
for py, x0, x1, tilt in ((0.42, HX0 + 0.05, 38.3, 2.0), (0.78, 36.6, 41.0, -1.5), (1.02, HX0 + 0.05, 37.4, -2.5)):
    c.box(x0, py - 0.07, BAR_Z - 0.62, x1, py + 0.07, BAR_Z - 0.585, tone(BOARD, 0.1), roll=tilt)
# six beds behind it, heads to the wall
BEDS = [HX0 + 0.62 + i * 1.0 for i in range(6)]
for i, bx in enumerate(BEDS):
    c.box(bx - 0.36, 0.0, HZ1 - 1.95, bx + 0.36, 0.09, HZ1 - 0.12, tone((TICK, SACKING)[i % 2], 0.08))
    if i == 4:                                                                  # the one nobody has slept in
        c.box(bx - 0.36, 0.09, HZ1 - 1.95, bx + 0.36, 0.13, HZ1 - 0.6, tone(WOOL, 0.08))
        c.box(bx - 0.3, 0.09, HZ1 - 0.55, bx + 0.3, 0.17, HZ1 - 0.2, tone(SACKING, 0.08))
    else:
        c.box(bx - 0.4, 0.09, HZ1 - 1.9 + 0.2 * (i % 3), bx + 0.33, 0.15, HZ1 - 0.75, tone(WOOL, 0.1), yaw=rng.uniform(-9, 9))
        if i != 1:                                                              # a strip of linen, the width of a wrist
            c.box(bx + 0.4, 0.0, HZ1 - 1.2, bx + 0.45, 0.012, HZ1 - 0.86, tone(LINEN, 0.15), yaw=rng.uniform(-40, 40))
c.put("SM_Prop_Camp_Roll_02", BEDS[5] + 0.75, 0.07, HZ1 - 0.3, yaw=4, scale=0.34, ghost=True)
c.put("SM_Prop_Camp_Pot_01", 40.75, 0, 15.7, yaw=30, scale=0.45)                # the grease
c.put("SM_Prop_Mug_01", 36.15, 0, 15.75, yaw=70, scale=0.5)
c.put("SM_Gen_Prop_Food_Bread_01", 37.2, 0, 15.6, yaw=25, scale=0.6)
c.put("SM_Gen_Prop_Crate_03", 40.25, 0, 15.25, yaw=8)                           # and the lamp, on a box, low
c.put("SM_Prop_Camp_Lantern_01", 40.25, 0.86 + 0.64, 15.25, scale=0.54, ghost=True)
c.lamp(40.25, 1.2, 15.25, color=WARM, energy=3.3, reach=10.0, fall=1.1)
c.lamp(36.4, 1.8, 12.6, color=WARM, energy=0.6, reach=6.5, shadow=False)
c.clue("beds6", 37.1, 0.0, HZ1 - 1.05, "The beds", size=(5.6, 0.4, 1.9), yaw=180,
       see="Six beds behind the barricade, heads to the wall. By most of them there is a strip of linen gone stiff and "
           "brown, cut to wind once round a wrist, and by the lamp a pot of grease with finger marks in it. The "
           "{the-bloodletter|burning} was done here, a man at a time. Two beds have no strip. One of the two was slept "
           "in last night. The other is made up square, the way a man leaves a bed he means to come back to.")
c.person(HERO % 72, 38.35, 0, 14.95, face=(38.35, 10.0), clip="idle_look", skin=SKIN % "04_C", job="wastrel",
         call="Man behind the barricade", only=True)
c.room("The Holdout", HX0, HZ0, HX1, HZ1)

# ================================================================ where things are, and where to look from
c.place("arm", 9.95, 0.0, 0.5, "spot", site="outfall")
c.place("junction", 10.0, 0.0, 8.8, "spot", site="outfall")
c.place("cut", 21.0, 0.0, 9.0, "spot", site="outfall")
c.place("cut.door", 29.0, 0.0, (KD0 + KD1) / 2, "spot", site="outfall")
c.place("passage", 32.0, 0.0, (KD0 + KD1) / 2, "spot", site="outfall")
c.place("passage.north", 32.0, 0.0, (RD0 + RD1) / 2, "spot", site="outfall")
c.place("under.hold", 36.4, 0.0, (RD0 + RD1) / 2, "spot", site="outfall")
c.place("passage.south", 32.0, 0.0, (HD0 + HD1) / 2, "spot", site="outfall")
c.place("holdout", 35.6, 0.0, (HD0 + HD1) / 2, "spot", site="outfall")
c.place("holdout.east", 43.2, 0.0, 12.8, "spot", site="outfall")
c.place("camp", 42.8, 0.0, 15.0, "spot", site="outfall")

c.camera("in by the grate", [9.95, 1.66, AZ0 + 1.6], [9.5, 0.9, 5.0], 74)
c.camera("the bars from inside", [9.9, 1.5, -2.2], [MX, 0.7, AZ0], 62)
c.camera("the channel", [10.3, 1.66, 2.6], [8.8, CHAN, -1.8], 70)
c.camera("the junction", [10.0, 1.66, 5.4], [8.4, 1.0, 11.8], 80)
c.camera("the chalk and the drain", [10.6, 1.66, 9.4], [8.6, 0.9, JZ1], 66)
c.camera("the cut through the brick", [11.4, 1.66, 9.9], [KX0, 1.1, 9.0], 62)
c.camera("the Cut", [KX0 + 0.3, 1.66, 9.0], [26.0, 1.1, 9.2], 78)
c.camera("the oil-runners", [21.4, 1.66, 9.2], [24.5, 1.2, 8.8], 62)
c.camera("the casks", [22.3, 1.66, 9.3], [22.3, 0.7, 7.8], 60)
c.camera("the passage", [32.0, 1.6, 12.6], [32.0, 1.3, 2.0], 70)
c.camera("under the Hold", [RX0 + 0.5, 1.66, 4.2], [39.8, 1.5, 3.6], 78)
c.camera("the breach", [37.3, 1.5, 5.6], [39.8, RH + 0.4, 3.2], 76)
c.camera("the beds of the crates", [37.2, 1.66, 4.3], [39.6, 0.0, 4.3], 68)
c.camera("the Holdout", [HX0 + 0.5, 1.66, 12.6], [38.6, 1.2, 15.2], 76)
c.camera("round the end of it", [43.2, 1.66, 12.6], [38.6, 0.6, 16.4], 76)
c.camera("the stair down", [45.6, 1.66, 15.0], [42.6, -1.4, 16.5], 76)
c.title = ("The Docks of Granadad", "The Outfall", "")
# under the ward: the cave's air and its drips, and the floor's never dry
c.defaults = {"mood": "room", "bed": "underground", "music": "under", "step": "wet", "fill": 0.75, "exposure": 1.1}

if __name__ == "__main__":
    c.write()
