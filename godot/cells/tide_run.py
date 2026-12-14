#!/usr/bin/env python3
"""The Tide-Run -- the smugglers' passage west under the Tarwalk, and the way up out of the dark.

Out of the Parlour's west door and you're in a brick culvert nobody's run water down in a lifetime.
It goes west, jogs north through a lay-by where the crew stack what's going up tonight, and goes
west again. The rats have the lay-by: a cask of meal went over and nobody swept it.

At the end it comes out in the footing of the seawall. Old masonry, the evening coming in through
a barred tide-arch, a stair up the north wall to a landing, and over the landing a square of
boards with light between them. That's the floor of Merle's boathouse, the piece of it that lifts.

Merle's at the foot of the stair. He says his piece and then it's him or you. When he's down the
floor's clear, and up the ladder is his boathouse and the ward.

North is -z. The floor is y 0. You come in at the east end and go west.

    python cells/tide_run.py        writes licensed/scenes/tide_run.json
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from roomkit import Room  # noqa: E402

c = Cell("tide_run")
TOP = 7.2                                          # how high the ground goes over all of it
# the east leg, from the Parlour's door
AX0, AX1, AZ0, AZ1 = 30.4, 46.0, 8.4, 11.6
# the lay-by, where it jogs north
LX0, LX1, LZ0, LZ1, LH = 26.4, 30.4, 4.0, 11.6, 3.1
# the west leg
BX0, BX1, BZ0, BZ1 = 12.0, 26.4, 4.0, 7.2
SPRING, CROWN = 1.55, 2.7                          # the culvert's barrel
# the footing of the seawall
W, D, H = 12.0, 10.0, 5.6
LAND, LAND_X, STAIR_X, STAIR_Z = 2.4, 3.4, 9.4, 2.6   # the landing's height, where it ends, the stair's foot, its width
LIFT = (0.25, 0.25, 2.45, 2.35)                    # the piece of Merle's floor that lifts: x0, z0, x1, z1
ARCH0, ARCH1, ARCH_H = 4.2, 7.4, 1.7               # the tide-arch in the south wall

r = Room(c, H, seed=31)
rng = random.Random(31)
BRICK = (0.30, 0.205, 0.165)
BRICK_D = (0.21, 0.148, 0.122)
STONE = (0.36, 0.355, 0.34)
STONE_D = (0.235, 0.232, 0.225)
r.STONE, r.STONE_D = STONE, STONE_D
r.TIMBER, r.TIMBER_D = (0.27, 0.195, 0.13), (0.17, 0.122, 0.085)
TIMBER, TIMBER_D, IRON = r.TIMBER, r.TIMBER_D, r.IRON
FLAG = (0.25, 0.24, 0.225)
SILT = (0.20, 0.17, 0.135)
TIDE = (0.115, 0.125, 0.11)                        # where the water used to stand, up the brick
BOARD = (0.30, 0.24, 0.175)
MEAL = (0.62, 0.55, 0.38)
HEMP = (0.50, 0.42, 0.28)
SACKING = (0.36, 0.30, 0.20)
CHALK = (0.86, 0.85, 0.80)
RUST = (0.40, 0.17, 0.07)
DARK = (0.02, 0.02, 0.022)
SKY = (0.62, 0.74, 1.0)                            # the evening, the way the Hold and the grate have it
WARM = (1.0, 0.76, 0.50)                           # oil, trimmed low: paler than a tallow flame
KINDS = {"brick": (0.26, 0.5, 1.05, BRICK, 0.03), "stone": (0.52, 0.9, 1.7, STONE, 0.045)}


def tone(col, spread=0.07):
    k = 1.0 + rng.uniform(-spread, spread)
    return tuple(v * k for v in col)


def core(x0, z0, x1, z1, col=DARK, y0=-0.6, y1=TOP):
    """The ground a wall is the face of."""
    c.box(x0, y0, z0, x1, y1, z1, col)


def face(axis, at, a0, a1, out, kind, y0=0.0, y1=3.0):
    """Every other course of a wall, standing proud of it, each length its own shade. `axis` "x" is a
    wall whose face is the plane x = at and runs a0..a1 north to south; "z" one that runs west to
    east. `out` is which way it faces."""
    course, lo, hi, col, proud = KINDS[kind]
    back = BRICK_D if kind == "brick" else STONE_D
    if axis == "x":                                 # the wall itself, a hand behind the proud courses
        c.box(at - out * 0.3, y0, a0, at, y1, a1, back)
    else:
        c.box(a0, y0, at - out * 0.3, a1, y1, at, back)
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
                shade = tone(TIDE if kind == "brick" and y < 0.62 else col)
                if axis == "x":
                    c.box(at, y, a + 0.01, at + out * proud, yt, b - 0.01, shade)
                else:
                    c.box(a + 0.01, y, at, b - 0.01, yt, at + out * proud, shade)
                a = b
        y = yt
        k += 1


def barrel(axis, a0, a1, lo, hi, n=7, bay=1.3):
    """A brick barrel over a run of passage, in n flats a ring and a ring every `bay`. `axis` "x" is
    a passage that runs east and west between z = lo and z = hi, "z" one that runs north and south
    between x = lo and x = hi. Then the ground on top of it."""
    mid, half, rise = (lo + hi) / 2, (hi - lo) / 2, CROWN - SPRING
    pts = [(mid + half * math.cos(math.pi * i / n), SPRING + rise * math.sin(math.pi * i / n)) for i in range(n + 1)]
    bays = max(1, round((a1 - a0) / bay))
    for j in range(bays):
        b0, b1 = a0 + (a1 - a0) * j / bays, a0 + (a1 - a0) * (j + 1) / bays
        for i, ((ua, ya), (ub, yb)) in enumerate(zip(pts, pts[1:])):
            du, dy = ub - ua, yb - ya
            run = math.hypot(du, dy) + 0.05
            um, ym = (ua + ub) / 2, (ya + yb) / 2
            nu, ny = -dy / run, du / run             # out of the passage, into the ground
            um, ym = um - nu * 0.11, ym - ny * 0.11
            col = tone(tuple(v * (0.9 if (i + j) % 2 else 0.8) for v in BRICK), 0.05)
            if axis == "x":
                c.box(b0, ym - 0.11, um - run / 2, b1, ym + 0.11, um + run / 2, col, pitch=-math.degrees(math.atan2(dy, du)))
            else:
                c.box(um - run / 2, ym - 0.11, b0, um + run / 2, ym + 0.11, b1, col, roll=math.degrees(math.atan2(dy, du)))
    if axis == "x":
        core(a0, lo - 0.6, a1, hi + 0.6, y0=CROWN + 0.05)
    else:
        core(lo - 0.6, a0, hi + 0.6, a1, y0=CROWN + 0.05)


def mouth(at, lo, hi, top, thick=0.3, col=None, n=7):
    """The wall over the end of a barrel, where a passage that runs east and west between z = lo and
    z = hi opens into something taller: stone from the ring up to `top`, in the plane x = at, `thick`
    deep (which way is its sign). Nothing of it comes lower than a head."""
    mid, half, rise = (lo + hi) / 2, (hi - lo) / 2, CROWN - SPRING
    pts = [(mid + half * math.cos(math.pi * i / n), SPRING + rise * math.sin(math.pi * i / n)) for i in range(n + 1)]
    for (ua, ya), (ub, yb) in zip(pts, pts[1:]):
        c.box(at, max(ya, yb) - 0.08, min(ua, ub) - 0.01, at + thick, top, max(ua, ub) + 0.01, tone(col or BRICK_D, 0.04))


def hook_lamp(x, z, side, lit=True, energy=1.3, reach=6.5):
    """A lantern on an iron hook out of the wall. `side` is which way the wall is from it: (dx, dz)."""
    c.box(x - 0.02 + side[0] * 0.02, 1.95, z - 0.02 + side[1] * 0.02, x + 0.02 + side[0] * 0.34, 1.99, z + 0.02 + side[1] * 0.34, IRON)
    c.put("SM_Prop_Camp_Lantern_01", x, 1.28, z, ghost=True)
    if lit:
        c.lamp(x, 1.5, z, color=WARM, energy=energy, reach=reach, shadow=True)


# ================================================================ the east leg
c.box(AX0 - 0.5, -0.8, AZ0 - 1.0, AX1 + 1.0, -0.2, AZ1 + 1.0, DARK)
r.flags(AX0, AZ0, AX1, AZ1, col=FLAG, course=0.8, length=1.1)
c.box(AX0, 0.0, 9.82, AX1, 0.012, 10.18, SILT)                                 # the gutter, dry as the rest
core(AX0, AZ0 - 0.9, AX1 + 0.9, AZ0)                                           # north
face("z", AZ0, AX0, AX1, 1, "brick", y1=SPRING + 0.1)
core(AX0, AZ1, AX1 + 0.9, AZ1 + 0.9)                                           # south
face("z", AZ1, AX0, AX1, -1, "brick", y1=SPRING + 0.1)
barrel("x", AX0, AX1, AZ0, AZ1)
# its east end: the wall the Parlour's door is in, stone where the rest is brick
core(AX1, AZ0 - 0.9, AX1 + 0.9, AZ1 + 0.9)
face("x", AX1, AZ0, AZ1, -1, "stone", y1=CROWN + 0.1)
DOOR_Z = 10.0
c.box(AX1 - 0.07, 0.0, DOOR_Z - 0.85, AX1 - 0.05, 2.3, DOOR_Z + 0.85, DARK)      # the door, stood open into the dark
for dz in (-0.95, 0.95):
    c.box(AX1 - 0.3, 0.0, DOOR_Z + dz - 0.11, AX1 - 0.04, 2.45, DOOR_Z + dz + 0.11, tone(STONE_D))
c.box(AX1 - 0.3, 2.3, DOOR_Z - 1.06, AX1 - 0.04, 2.56, DOOR_Z + 1.06, tone(STONE_D))
c.door("door", AX1 - 0.1, 0.0, DOOR_Z, -90, to="parlour", at="west.door", label="Back to the Parlour", wide=1.7, tall=2.3)
c.place("door", AX1 - 1.6, 0.0, DOOR_Z, "spawn", yaw=90)
# what's stacked along it, waiting on a tide: oil, the way the smugglers in the Cut said
c.put("SM_Prop_Barrel_01", 42.6, 0.0, AZ0 + 0.5, yaw=20)
c.put("SM_Prop_Barrel_02", 41.7, 0.0, AZ0 + 0.48, yaw=75)
c.put("SM_Prop_Barrel_Small_01", 42.2, 0.0, AZ0 + 1.15, yaw=10)
c.put("SM_Gen_Prop_Rope_03", 40.5, 0.0, AZ0 + 0.7, yaw=30, ghost=True)
c.put("SM_Prop_Crate_01", 36.2, 0.0, AZ1 - 0.62, yaw=6)
c.put("SM_Gen_Prop_Crate_02", 35.0, 0.0, AZ1 - 0.6, yaw=-9)
c.put("SM_Gen_Prop_Plank_01", 33.5, 0.0, AZ1 - 0.5, yaw=84, ghost=True)
hook_lamp(43.6, AZ1 - 0.36, (0, 1), energy=1.0, reach=5.5)
hook_lamp(38.6, AZ0 + 0.36, (0, -1), energy=1.4, reach=7.0)
hook_lamp(32.6, AZ1 - 0.36, (0, 1), energy=1.2, reach=6.5)
# the tide's own chalk: a height and a mark for each night they ran one
for s, (cx, cy, tall) in enumerate(((39.9, 1.02, 0.16), (39.98, 1.0, 0.2), (40.06, 1.03, 0.15), (40.14, 1.0, 0.19), (40.26, 1.08, 0.3))):
    c.box(cx - 0.012, cy, AZ0 + 0.032, cx + 0.012, cy + tall, AZ0 + 0.04, CHALK, roll=rng.uniform(-9, 9))
c.room("The Tide-Run", BX0, BZ0 - 0.5, AX1, AZ1 + 0.5)

# ================================================================ the lay-by
c.box(LX0 - 1.0, -0.8, LZ0 - 1.0, LX1 + 0.5, -0.2, LZ1 + 1.0, DARK)
r.flags(LX0, LZ0, LX1, LZ1, col=FLAG, course=0.8, length=1.1)
core(LX0 - 0.9, LZ0 - 0.9, LX1 + 0.9, LZ0)                                     # north
face("z", LZ0, LX0, LX1, 1, "brick", y1=LH)
core(LX0 - 0.9, LZ1, LX1 + 0.9, LZ1 + 0.9)                                     # south
face("z", LZ1, LX0, LX1, -1, "brick", y1=LH)
core(LX1, LZ0 - 0.9, LX1 + 0.9, AZ0)                                           # east, north of the leg you came by
face("x", LX1, LZ0, AZ0, -1, "brick", y1=LH)
core(LX1, AZ0, LX1 + 0.3, AZ1, y0=CROWN + 0.02)                                # and over its mouth
mouth(LX1 - 0.04, AZ0, AZ1, LH, thick=0.34)
core(LX0 - 0.9, BZ1, LX0, LZ1 + 0.9)                                           # west, south of the leg that goes on
face("x", LX0, BZ1, LZ1, 1, "brick", y1=LH)
mouth(LX0 + 0.04, BZ0, BZ1, LH, thick=-0.34)                                   # and over its mouth
c.box(LX0 - 0.6, LH, LZ0 - 0.6, LX1 + 0.6, LH + 0.5, LZ1 + 0.6, BRICK_D)       # a flat roof on two timbers
core(LX0 - 0.9, LZ0 - 0.9, LX1 + 0.9, LZ1 + 0.9, y0=LH + 0.5)
for bz in (6.3, 9.3):
    c.box(LX0, LH - 0.24, bz - 0.12, LX1, LH, bz + 0.12, tone(TIMBER_D))
# the meal: a cask on its side with the head out, and what ran from it
NEST = (28.9, 5.6)
c.put("SM_Prop_Barrel_Broken_01", NEST[0] + 0.5, 0.0, NEST[1] - 0.6, yaw=40)
c.put("SM_Gen_Prop_Sack_Stack_01", LX1 - 0.75, 0.0, LZ0 + 0.7, yaw=8)
c.put("SM_Gen_Prop_Sack_04", NEST[0] - 0.5, 0.0, NEST[1] + 0.2, yaw=-30, ghost=True)
c.put("SM_Gen_Prop_Sack_02", LX1 - 0.6, 0.0, LZ0 + 1.9, yaw=70)
for i in range(11):                                                            # spilled, and trodden about
    a, d = rng.uniform(0, math.tau), rng.uniform(0.1, 0.95)
    s = rng.uniform(0.07, 0.2)
    c.box(NEST[0] + math.cos(a) * d - s, 0.0, NEST[1] + math.sin(a) * d - s, NEST[0] + math.cos(a) * d + s, 0.014,
          NEST[1] + math.sin(a) * d + s, tone(MEAL, 0.1), yaw=rng.uniform(0, 90))
c.put("SM_Prop_Barrel_01", LX0 + 0.55, 0.0, LZ1 - 0.6, yaw=12)                 # the corner they keep tidy
c.put("SM_Prop_Barrel_03", LX0 + 1.45, 0.0, LZ1 - 0.55, yaw=50)
c.put("SM_Prop_Barrel_Stack_01", LX0 + 0.9, 0.0, LZ1 - 1.7, yaw=92)
c.put("SM_Prop_Crate_01", LX1 - 0.7, 0.0, LZ1 - 0.7, yaw=-4)
c.put("SM_Gen_Prop_Crate_03", LX1 - 0.72, 1.1, LZ1 - 0.72, yaw=11)
c.put("SM_Gen_Prop_Rope_02", LX0 + 2.6, 0.0, LZ1 - 0.9, yaw=140, ghost=True)
hook_lamp(LX1 - 0.36, 7.3, (1, 0), energy=1.7, reach=7.5)
r.candle(LX0 + 0.55, c.size("SM_Prop_Barrel_01")[1], LZ1 - 0.6, energy=0.7, reach=3.4)
# the three that have the meal
RAT = dict(kind="rat", hp=4)                                                 # the sim's rat: four, and its teeth
c.critter("rat", NEST[0] - 0.15, 0.0, NEST[1] + 0.05, face=(NEST[0] + 0.4, NEST[1] - 0.5), call="A rat", scale=1.25, foe=RAT)
c.critter("rat", NEST[0] + 0.75, 0.0, NEST[1] + 0.55, face=(NEST[0], NEST[1]), call="A rat", scale=1.15, foe=RAT)
c.critter("rat", LX1 - 1.3, 0.0, LZ0 + 1.4, face=(LX1 - 0.7, LZ0 + 0.7), call="A rat", scale=1.35, foe=RAT)

# ================================================================ the west leg
c.box(BX0 - 0.5, -0.8, BZ0 - 1.0, BX1 + 0.5, -0.2, BZ1 + 1.0, DARK)
r.flags(BX0, BZ0, BX1, BZ1, col=FLAG, course=0.8, length=1.1)
c.box(BX0, 0.0, 5.42, BX1, 0.012, 5.78, SILT)
core(BX0, BZ0 - 0.9, BX1, BZ0)
face("z", BZ0, BX0, BX1, 1, "brick", y1=SPRING + 0.1)
core(BX0, BZ1, BX1, BZ1 + 0.9)
face("z", BZ1, BX0, BX1, -1, "brick", y1=SPRING + 0.1)
barrel("x", BX0, BX1, BZ0, BZ1)
c.put("SM_Prop_Cart_01", 21.4, 0.0, BZ1 - 0.95, yaw=96)                        # what they run it down on
c.put("SM_Prop_Barrel_Small_01", 21.2, 0.62, BZ1 - 0.95, yaw=30, ghost=True)
c.put("SM_Gen_Prop_Sack_05", 22.0, 0.62, BZ1 - 0.9, yaw=80, ghost=True)
c.put("SM_Gen_Prop_Crate_02", 16.0, 0.0, BZ0 + 0.6, yaw=14)
c.put("SM_Prop_Crate_Broken_01", 14.6, 0.0, BZ0 + 0.62, yaw=-20)
hook_lamp(23.4, BZ0 + 0.36, (0, -1), energy=1.3, reach=7.0)
hook_lamp(16.6, BZ1 - 0.36, (0, 1), energy=1.2, reach=6.5)

# ================================================================ the footing of the seawall
c.box(-4.0, -0.8, -4.0, W + 0.5, -0.2, D + 6.0, DARK)
r.flags(0.0, 0.0, W, D, col=tone(STONE_D), course=1.25, length=1.7)
core(-0.9, -0.9, W + 0.9, 0.0)                                                 # north
face("z", 0.0, 0.0, W, 1, "stone", y1=H)
core(-0.9, -0.9, 0.0, D + 0.9)                                                 # west
face("x", 0.0, 0.0, D, 1, "stone", y1=H)
core(W, -0.9, W + 0.9, BZ0)                                                    # east, either side of the way in
face("x", W, 0.0, BZ0, -1, "stone", y1=H)
core(W, BZ1, W + 0.9, D + 0.9)
face("x", W, BZ1, D, -1, "stone", y1=H)
core(W, BZ0, W + 0.3, BZ1, y0=CROWN + 0.02)
mouth(W - 0.05, BZ0, BZ1, H, thick=0.35, col=STONE_D)                          # over the mouth of the run
for k, bz in enumerate((BZ0 - 0.13, BZ1 + 0.13)):                              # and a dressed jamb either side of it
    c.box(W - 0.09, 0.0, bz - 0.17, W + 0.02, SPRING + 0.1, bz + 0.17, tone(STONE))
core(-0.9, D, ARCH0, D + 0.9)                                                  # south: the sea's side of it
face("z", D, 0.0, ARCH0, -1, "stone", y1=H)
core(ARCH1, D, W + 0.9, D + 0.9)
face("z", D, ARCH1, W, -1, "stone", y1=H)
core(ARCH0, D, ARCH1, D + 0.9, y0=ARCH_H)
c.box(ARCH0 - 0.2, ARCH_H, D - 0.05, ARCH1 + 0.2, ARCH_H + 0.42, D + 0.3, tone(STONE))   # the arch's lintel
c.box(ARCH0, ARCH_H + 0.42, D - 0.02, ARCH1, H, D + 0.3, STONE_D)
# the vault: a slab on three stone ribs
c.box(-0.6, H, -0.6, W + 0.6, H + 0.6, D + 0.6, STONE_D)
for bx in (3.4, 6.6, 9.6):
    c.box(bx - 0.25, H - 0.38, 0.0 if bx > LAND_X + 0.3 else STAIR_Z + 0.3, bx + 0.25, H, D, tone(STONE_D))
core(-0.9, -0.9, W + 0.9, D + 0.9, y0=H + 0.6)

# ---------------------------------------------------------------- the tide-arch
# bars as thick as a wrist, the evening and the water outside them. The sill is a step up: at the
# top of a spring tide the sea stands a hand under it.
c.box(ARCH0, 0.0, D - 0.05, ARCH1, 0.34, D + 0.9, tone(STONE))                 # the sill
for i in range(9):
    bx = ARCH0 + 0.2 + i * (ARCH1 - ARCH0 - 0.4) / 8
    c.box(bx - 0.028, 0.34, D + 0.12, bx + 0.028, ARCH_H, D + 0.176, RUST if i in (2, 6) else IRON)
c.box(ARCH0, 1.02, D + 0.1, ARCH1, 1.08, D + 0.19, IRON)
c.box(ARCH0 - 3.0, -0.6, D + 0.9, ARCH1 + 3.0, 0.16, D + 6.0, (0.035, 0.06, 0.075))        # the water, low
c.box(ARCH0 - 3.0, -0.6, D + 5.6, ARCH1 + 3.0, TOP, D + 6.0, (0.24, 0.30, 0.42), glow=0.5)  # and the evening over it
c.spot(((ARCH0 + ARCH1) / 2, 1.5, D + 3.6), ((ARCH0 + ARCH1) / 2 + 0.6, 0.0, D - 5.2), color=SKY, energy=5.5, reach=14.0,
       angle=30, fall=0.5)
c.lamp((ARCH0 + ARCH1) / 2, 1.0, D + 1.6, color=SKY, energy=1.0, reach=5.0, shadow=False)
c.box(ARCH0 + 0.3, 0.0, D - 1.25, ARCH0 + 0.5, 0.5, D - 1.05, IRON)            # a ring-bolt, for a painter
c.put("SM_Gen_Prop_Rope_03", ARCH0 + 0.9, 0.0, D - 1.3, yaw=70, ghost=True)

# ---------------------------------------------------------------- the stair, and the landing it goes to
c.ramp(STAIR_X, STAIR_Z / 2, LAND_X, STAIR_Z / 2, 0.0, LAND, STAIR_Z, 0.5, tone(STONE_D))
N_TREADS = 12
for i in range(N_TREADS):                                                      # the treads, proud of what you walk on
    x1 = STAIR_X - (STAIR_X - LAND_X) * i / N_TREADS
    x0 = STAIR_X - (STAIR_X - LAND_X) * (i + 1) / N_TREADS
    y = LAND * (i + 1) / N_TREADS
    c.box(x0, y - 0.07, 0.0, x0 + 0.2, y - 0.012, STAIR_Z, tone(STONE))
c.box(LAND_X, 0.0, STAIR_Z, STAIR_X, 0.02, STAIR_Z + 0.02, STONE_D)
# what's under the stair is walled up: a string of stone down its open side
n = 10
for i in range(n):
    xa = STAIR_X - (STAIR_X - LAND_X) * i / n
    xb = STAIR_X - (STAIR_X - LAND_X) * (i + 1) / n
    c.box(xb, 0.0, STAIR_Z - 0.3, xa, LAND * (i + 0.5) / n, STAIR_Z, tone(STONE))
c.box(-0.2, 0.0, 0.0, LAND_X, LAND, STAIR_Z + 1.2, tone(STONE))                # the landing, a block of the seawall
c.box(-0.2, LAND - 0.12, 0.0, LAND_X + 0.06, LAND, STAIR_Z + 1.26, tone(STONE, 0.03))
for pz in (STAIR_Z + 1.2,):                                                    # a rail on the side you could fall off
    for px in (0.4, 1.7, 3.0):
        c.box(px - 0.05, LAND, pz - 0.08, px + 0.05, LAND + 0.95, pz + 0.02, tone(TIMBER))
    c.box(0.3, LAND + 0.86, pz - 0.09, 3.1, LAND + 0.95, pz + 0.03, tone(TIMBER_D))
    c.box(0.0, LAND, pz - 0.06, LAND_X, LAND + 1.0, pz, DARK, unseen=True)
# ---------------------------------------------------------------- the lift floor, from under it
LX, LZ = (LIFT[0] + LIFT[2]) / 2, (LIFT[1] + LIFT[3]) / 2
c.box(LIFT[0] - 0.3, H - 0.02, LIFT[1] - 0.3, LIFT[2] + 0.3, H + 0.7, LIFT[3] + 0.3, DARK)   # the hole through the vault
for i in range(7):                                                             # its boards, with the boathouse's light between them
    z0 = LIFT[1] + i * (LIFT[3] - LIFT[1]) / 7
    c.box(LIFT[0], H - 0.07, z0 + 0.03, LIFT[2], H - 0.035, z0 + (LIFT[3] - LIFT[1]) / 7 - 0.03, tone(BOARD, 0.1))
c.box(LIFT[0], H - 0.03, LIFT[1], LIFT[2], H - 0.02, LIFT[3], (0.78, 0.63, 0.42), glow=1.1)   # the light, behind the gaps: not so hot it blows out
for bz in (LIFT[1] + 0.25, LIFT[3] - 0.25):                                    # the two ledgers the boards are nailed to
    c.box(LIFT[0] - 0.1, H - 0.22, bz - 0.06, LIFT[2] + 0.1, H - 0.1, bz + 0.06, tone(TIMBER_D))
c.spot((LX, H + 0.5, LZ), (LX + 0.25, LAND, LZ + 0.2), color=(1.0, 0.82, 0.58), energy=4.5, reach=5.5, angle=26, fall=0.6)
c.put("SM_Gen_Bld_Ladder_01", 0.12, LAND, LZ, yaw=90, pitch=0, ghost=True)        # the ladder up to it
c.box(0.02, LAND, LZ - 0.36, 0.3, LAND + 3.0, LZ + 0.36, DARK, unseen=True)
c.put("SM_Gen_Prop_Rope_01", LIFT[2] - 0.12, H - 3.1, LIFT[3] - 0.12, ghost=True)   # the fall he lets it down on
c.put("SM_Gen_Prop_Rope_01", LIFT[2] - 0.12, H - 3.1, LIFT[1] + 0.12, ghost=True)
c.door("lift", 0.35, LAND, LZ, 90, to="boathouse", at="floor", label="Up through Merle's floor", wide=1.3, tall=3.0,
       needs="merle", shut="Merle holds the lift floor. You'll have to go through him.", ends=True,
       says="You heave Merle's lift floor up and climb out into his boathouse.")
c.place("lift", 1.5, LAND, LZ, "door", yaw=90)
# what's waiting at the top and the bottom of it to go up
c.put("SM_Prop_Crate_01", 2.75, LAND, 3.15, yaw=8)
c.put("SM_Prop_Barrel_Small_01", 1.9, LAND, 3.3, yaw=40)
c.put("SM_Prop_Barrel_02", 10.6, 0.0, 0.6, yaw=15)
c.put("SM_Prop_Barrel_01", 11.3, 0.0, 1.35, yaw=70)
c.put("SM_Gen_Prop_Crate_03", 10.4, 0.0, 1.55, yaw=-12)
c.put("SM_Gen_Prop_Sack_Stack_02", 1.0, 0.0, D - 1.2, yaw=20)
c.put("SM_Prop_Crate_01", 2.3, 0.0, D - 0.85, yaw=-6)
c.put("SM_Gen_Prop_Crate_02", 1.1, 0.0, 6.9, yaw=30)
c.put("SM_Prop_Dwarf_Chair_Stool_01", 8.9, 0.0, 4.3, yaw=35)                   # where he sits out a tide
c.put("SM_Prop_Tankard_01", 9.35, 0.0, 4.55, yaw=10, ghost=True)
# his lamp, on a hook in the stair's string, and a cold breath off the stone up where it doesn't reach
c.box(W - 0.36, 2.6, 2.1, W, 2.64, 2.14, IRON)
c.put("SM_Prop_Camp_Lantern_01", W - 0.36, 1.93, 2.12, ghost=True)
c.lamp(W - 0.42, 2.15, 2.12, color=WARM, energy=3.0, reach=9.5, shadow=True)
c.lamp(6.0, 4.6, 6.0, color=(0.34, 0.42, 0.60), energy=0.75, reach=15.0, shadow=False, fall=0.3)
c.room("Under the Seawall", 0.0, 0.0, W, D)

# ================================================================ Merle
HERO = "Chr_FantasyHero_Preset_%d"
SKIN = "PolygonFantasyHero_Texture_%s"
MERLE = (8.6, 3.5)
c.person(HERO % 38, MERLE[0], 0.0, MERLE[1], face=(W + 2.0, 5.6), call="Merle", skin=SKIN % "04_B",
         foe=dict(weapon="cudgel", looks="SM_Prop_TorchStick_01", looks_scale=(0.9, 0.4, 0.9), kind="merle",
                  gives="ring_of_illusion"),
         bare=("ShoulderAttach", "ElbowAttach", "KneeAttach", "BackAttachment", "HipsAttachment", "Helmet"))

c.place("layby", LX0 + 2.0, 0.0, 9.6, "spot")
c.place("mouth", W - 1.0, 0.0, 5.6, "spot")
c.place("stair", STAIR_X + 0.9, 0.0, STAIR_Z / 2, "spot")
c.place("arch", (ARCH0 + ARCH1) / 2, 0.0, D - 1.6, "spot")

c.camera("in from the Parlour", [AX1 - 1.0, 1.62, DOOR_Z], [AX0, 1.2, DOOR_Z - 0.3], 62)
c.camera("the lay-by", [LX1 - 0.5, 1.62, 10.4], [NEST[0] - 0.6, 0.3, NEST[1]], 62)
c.camera("the rats", [NEST[0] - 1.6, 0.8, NEST[1] + 1.5], [NEST[0] + 0.3, 0.1, NEST[1]], 46)
c.camera("the west leg", [BX1 - 0.4, 1.62, 5.6], [BX0, 1.3, 5.6], 60)
c.camera("under the seawall", [W - 0.7, 1.66, 5.7], [2.4, 2.2, 2.6], 70)
c.camera("merle", [W - 1.4, 1.6, 5.3], [MERLE[0], 1.3, MERLE[1]], 46)
c.camera("the lift floor", [5.6, 1.66, 5.2], [LX, H - 0.6, LZ], 62)
c.camera("the tide-arch", [8.2, 1.66, 4.2], [(ARCH0 + ARCH1) / 2, 0.9, D], 58)
c.camera("from the landing", [1.4, LAND + 1.62, 1.6], [W, 0.8, 6.0], 70)
c.title = ("The Outfall", "The Tide-Run", "")
# under the ward: the cave's air and its drips, and the floor's never dry
c.defaults = {"mood": "room", "bed": "underground", "music": "under", "step": "wet"}

if __name__ == "__main__":
    c.write()
