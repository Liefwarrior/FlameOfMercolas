#!/usr/bin/env python3
"""Merle's Boats -- the boathouse on the seawall by the Weighhouse (K20). Waterman's hire, by day.

A tarred shed stood out over the water on piles. The landward end is floor: a bench, a slate of
fares, what a waterman keeps. The rest is the slip, a well in the floor with his boat lying in it
and the water gate past that with one leaf stood open. In the corner against the seawall a piece of
the floor lifts on a tackle. That's the way up out of the Tide-Run, and coming up through it is the
end of the case.

There are two of it in the one file. Till the last card's been read it's the evening you came up:
the piece of floor heaved over against the wall, his lamp still lit over the hole, his casks stood
by to go down. After, it's a morning. The lamp's out, the casks are gone and somebody's nailed the
floor shut.

    python cells/boathouse.py        writes licensed/scenes/boathouse.json
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from roomkit import Room  # noqa: E402

c = Cell("boathouse")
W, D = 7.6, 11.0                    # across, and from the water gate (z = 0) back to the street door
EH, RH = 2.75, 4.6                  # the eaves, the ridge
r = Room(c, EH, seed=20)
rng = random.Random(20)

WX0, WX1, WZ1 = 2.35, 5.25, 6.4     # the slip: a well in the floor from the gate back to here
WATER = -1.1
GATE_H = 2.45
LIFT = (0.3, 8.2, 2.5, 10.3)        # the piece of floor that lifts: x0, z0, x1, z1 (the Tide-Run's is this size)
DOOR_X = 5.55                       # the street door, in the south wall

IRON = r.IRON
TAR = (0.105, 0.09, 0.08)           # the boarding, pitched every spring
TAR_L = (0.15, 0.125, 0.105)
FRAME = (0.20, 0.145, 0.10)         # posts, ties, rafters
BOARD = (0.33, 0.25, 0.17)          # the floor, grey where boots go
BOARD_D = (0.20, 0.15, 0.105)
WET = (0.15, 0.125, 0.10)           # timber the tide gets at
ASH = (0.56, 0.47, 0.33)            # oars
NEW = (0.66, 0.56, 0.38)            # wood that was a plank yesterday
DARK = (0.03, 0.028, 0.026)
HEMP = (0.55, 0.46, 0.30)
SLATE = (0.12, 0.13, 0.14)
CHALK = (0.86, 0.85, 0.80)
PITCH = (0.045, 0.04, 0.04)
WARM = (1.0, 0.76, 0.50)            # oil, trimmed low: the same lamp the Tide-Run sees through the boards
DUSK = (0.62, 0.74, 1.0)            # the evening, as the tide-arch has it
DUSK_SKY = (0.11, 0.16, 0.34)
DUSK_LOW = (0.36, 0.42, 0.62)
MORNING = (1.0, 0.94, 0.84)
DAY_SKY = (0.56, 0.70, 0.88)
DAY_LOW = (0.86, 0.88, 0.86)


def tone(col, spread=0.06):
    k = 1.0 + rng.uniform(-spread, spread)
    return tuple(max(0.0, v * k) for v in col)


def boards(x0, z0, x1, z1, y=0.0, wide=0.27, col=BOARD, spread=0.09):
    """Floor boards laid north-south over what holds them up."""
    c.box(x0, y - 0.3, z0, x1, y - 0.035, z1, DARK)
    n = max(1, round((x1 - x0) / wide))
    for i in range(n):
        a, b = x0 + (x1 - x0) * i / n, x0 + (x1 - x0) * (i + 1) / n
        c.box(a + 0.006, y - 0.04, z0, b - 0.006, y - rng.uniform(0.0, 0.006), z1, tone(col, spread))


def wall(axis, at, a0, a1, y0, y1, out, step=0.31):
    """A run of upright tarred boards. `axis` is the way the wall runs, `at` where it stands, and
    `out` the side the weather's on (+1 or -1): the boards show on the other."""
    c.boarding(axis, at, a0, a1, y0, y1, out, TAR, TAR_L, rng, step)


def oar(x, y, z, long=2.7, lean=0.0):
    """An oar lying north-south, blade to the north."""
    c.box(x - 0.022, y - 0.022, z, x + 0.022, y + 0.022, z + long, tone(ASH), pitch=lean)
    c.box(x - 0.012, y - 0.075, z - 0.62, x + 0.012, y + 0.075, z + 0.02, tone(ASH), pitch=lean)


# ================================================================ the floor, and the slip cut out of it
boards(0.0, 0.0, WX0, WZ1)                                          # the west walk
boards(WX1, 0.0, W, WZ1)                                            # the east walk
boards(0.0, WZ1, LIFT[2], LIFT[1])                                  # the shop floor, round the piece that lifts
boards(LIFT[2], WZ1, W, D)
boards(0.0, LIFT[3], LIFT[2], D)
boards(0.0, LIFT[1], LIFT[0], LIFT[3])
for wx, out in ((WX0, 1), (WX1, -1)):                               # the sides of the well, down into the water
    c.box(wx - 0.09 * out, WATER - 1.2, 0.0, wx + 0.02 * out, -0.02, WZ1, WET)
    for pz in (0.5, 2.5, 4.5, 6.2):
        c.put("SM_Prop_Camp_Wood_Pole_02", wx + 0.08 * out, -2.2 + rng.uniform(-0.1, 0.1), pz, yaw=rng.uniform(0, 90))
c.box(WX0, WATER - 1.2, WZ1 - 0.02, WX1, -0.02, WZ1 + 0.09, WET)    # and its head
for sx in (WX0 - 0.16, WX1 + 0.02):                                 # a kerb a boot finds in the dark
    c.box(sx, 0.0, 0.3, sx + 0.14, 0.09, WZ1, tone(BOARD_D))
c.box(WX0 - 0.16, 0.0, WZ1, WX1 + 0.16, 0.09, WZ1 + 0.14, tone(BOARD_D))
for i in range(3):                                                  # three steps down to the boat, at the head
    y1 = -0.28 * (i + 1)
    c.box(WX0 + 0.1, y1 - 0.06, WZ1 - 0.34 * (i + 1), WX0 + 1.0, y1, WZ1 - 0.34 * i, tone(WET, 0.1))
c.water = {"y": WATER, "center": [W / 2, -80.0], "size": [400, 400]}

# ================================================================ the shed
for z in (0.12, 2.3, 4.5, 6.7, 8.9, D - 0.12):                      # a frame every couple of strides
    for x in (0.08, W - 0.08):
        c.box(x - 0.08, 0.0, z - 0.08, x + 0.08, EH, z + 0.08, tone(FRAME))
    c.box(0.0, EH - 0.2, z - 0.07, W, EH - 0.02, z + 0.07, tone(FRAME))                         # the tie
    run, rise = W / 2, RH - EH
    for s in (-1, 1):                                                                            # and its rafters
        mx = W / 2 + s * run / 2
        c.box(mx - math.hypot(run, rise) / 2, EH + rise / 2 - 0.07, z - 0.05, mx + math.hypot(run, rise) / 2,
              EH + rise / 2 + 0.07, z + 0.05, tone(FRAME), roll=-s * math.degrees(math.atan2(rise, run)))
    c.box(W / 2 - 0.06, EH - 0.02, z - 0.06, W / 2 + 0.06, RH - 0.1, z + 0.06, tone(FRAME))      # the king post
c.box(W / 2 - 0.07, RH - 0.16, 0.0, W / 2 + 0.07, RH, D, FRAME)                                  # the ridge
for x in (0.0, W - 0.14):
    c.box(x, EH - 0.02, 0.0, x + 0.14, EH + 0.12, D, FRAME)                                      # the plates
run, rise = W / 2 + 0.3, (RH - EH) * (W / 2 + 0.3) / (W / 2)
for s in (-1, 1):                                                                                # the roof, from under
    mx = W / 2 + s * run / 2
    c.box(mx - math.hypot(run, rise) / 2, RH - rise / 2 + 0.1, -0.3, mx + math.hypot(run, rise) / 2,
          RH - rise / 2 + 0.2, D + 0.3, TAR, roll=-s * math.degrees(math.atan2(rise, run)))

wall("z", 0.0, 0.0, D, -0.3, EH, -1)                                # west
wall("z", W, 0.0, D, -0.3, EH, 1)                                   # east
wall("x", D, 0.0, DOOR_X - 0.62, -0.3, EH, 1)                       # south, either side of the street door
wall("x", D, DOOR_X + 0.62, W, -0.3, EH, 1)
wall("x", D, DOOR_X - 0.62, DOOR_X + 0.62, 2.2, EH, 1)
wall("x", 0.0, 0.0, WX0, -0.3, EH, -1)                              # north, either side of the water gate
wall("x", 0.0, WX1, W, -0.3, EH, -1)
wall("x", 0.0, WX0, WX1, GATE_H, EH, -1)
n = 20
for i in range(n):                                                  # the two gables, a board at a time
    a, b = W * i / n, W * (i + 1) / n
    top = EH + (RH - EH) * (1 - max(abs(a - W / 2), abs(b - W / 2)) / (W / 2)) + 0.12
    for z0, z1 in ((-0.14, 0.0), (D, D + 0.14)):
        c.box(a, EH, z0, b, top, z1, tone(TAR, 0.1))
for gx in (WX0, WX1):                                               # the gate posts, down into the water
    c.box(gx - 0.1, WATER - 1.2, -0.1, gx + 0.1, GATE_H + 0.12, 0.1, tone(FRAME))
c.box(WX0 - 0.1, GATE_H, -0.1, WX1 + 0.1, GATE_H + 0.16, 0.1, tone(FRAME))


def gate_leaf(hinge_x, swing):
    """One leaf of the water gate, hung on the post at hinge_x and swung `swing` degrees out over
    the water. It stops short of the water, so the tide goes under it."""
    wide = (WX1 - WX0) / 2
    side = 1 if hinge_x < W / 2 else -1                             # which way it reaches when it's shut
    a = math.radians(swing)
    dx, dz = side * math.cos(a), -math.sin(a)
    mx, mz = hinge_x + dx * wide / 2, dz * wide / 2
    yaw = math.degrees(math.atan2(-dz, dx))
    c.box(mx - wide / 2, WATER + 0.25, mz - 0.035, mx + wide / 2, GATE_H - 0.03, mz + 0.035, tone(TAR_L), yaw=yaw)
    for by in (WATER + 0.5, 0.75, GATE_H - 0.35):                   # its ledges
        c.box(mx - wide / 2, by, mz - 0.07, mx + wide / 2, by + 0.14, mz + 0.07, tone(FRAME), yaw=yaw)


gate_leaf(WX0, 0)                                                   # the west leaf is shut
gate_leaf(WX1, 74)                                                  # the east one stands open on the channel

# the street door: planks and two straps, and the bar that goes across it at night stood by
c.box(DOOR_X - 0.56, 0.0, D - 0.02, DOOR_X + 0.56, 2.14, D + 0.05, tone(BOARD_D))
for i in range(1, 4):
    bx = DOOR_X - 0.56 + 1.12 * i / 4
    c.box(bx - 0.008, 0.0, D - 0.03, bx + 0.008, 2.14, D - 0.02, DARK)
for by in (0.4, 1.6):
    c.box(DOOR_X - 0.56, by, D - 0.045, DOOR_X + 0.56, by + 0.09, D - 0.02, IRON, metal=True)
c.box(DOOR_X + 0.36, 1.0, D - 0.09, DOOR_X + 0.44, 1.14, D - 0.02, IRON, metal=True)
for sx in (DOOR_X - 0.7, DOOR_X + 0.62):
    c.box(sx, 0.0, D - 0.08, sx + 0.08, 2.24, D, tone(FRAME))
c.box(DOOR_X - 0.7, 2.14, D - 0.08, DOOR_X + 0.7, 2.26, D, tone(FRAME))
c.box(DOOR_X - 1.1, 0.0, D - 0.16, DOOR_X - 1.0, 1.5, D - 0.06, tone(FRAME), roll=-7)   # the bar, leant by it
c.door("street", DOOR_X, 0.0, D - 0.04, 180, to="tarwalk_gull", at="merles.door", label="The Tarwalk", wide=1.2, tall=2.2)
c.place("door", DOOR_X, 0.0, D - 1.3, "spawn", yaw=0)

# ================================================================ the boat, and what goes with a boat
# she rides higher here than the ones out on the Tarwalk: stood over her, you'd see the tide in her
c.put("SM_Prop_Rowboat_01", (WX0 + WX1) / 2 + 0.12, WATER + 0.08, 3.1, yaw=3)
oar((WX0 + WX1) / 2 - 0.2, WATER + 0.92, 1.9, 2.6)                  # his oars, shipped
oar((WX0 + WX1) / 2 + 0.34, WATER + 0.92, 2.0, 2.6)
c.box(WX0 + 0.02, -0.02, 5.0, WX0 + 0.05, 0.1, 5.03, IRON, metal=True)                   # the ring she's made fast to
c.box(WX0 + 0.03, WATER + 0.95, 5.0, WX0 + 0.05, 0.02, 5.02, HEMP, roll=-14)
for i, oy in enumerate((1.5, 1.72)):                                # the spare pair, on pegs along the west wall
    oar(0.2, oy, 1.6 + 0.3 * i, 2.7)
    for pz in (2.1, 3.9):
        c.box(0.14, oy - 0.07, pz + 0.3 * i - 0.02, 0.3, oy - 0.03, pz + 0.3 * i + 0.02, tone(FRAME))
c.box(0.17, 2.0, 0.7, 0.21, 2.04, 3.5, tone(ASH))                   # a boathook over them
c.box(0.17, 1.9, 0.62, 0.2, 2.06, 0.72, IRON, metal=True)
for pz in (1.2, 3.0):
    c.box(0.14, 1.94, pz - 0.02, 0.3, 1.98, pz + 0.02, tone(FRAME))
c.put("SM_Gen_Prop_Rope_02", 1.15, 0.0, 5.2, yaw=rng.uniform(0, 360), scale=0.8)
c.put("SM_Gen_Prop_Rope_03", W - 1.0, 0.0, 1.5, yaw=rng.uniform(0, 360))
c.put("SM_Gen_Prop_Rope_03", 1.0, 0.02, 0.9, yaw=rng.uniform(0, 360), scale=0.8)
c.put("SM_Prop_Barrel_01", W - 0.62, 0.0, 4.6, yaw=rng.uniform(0, 360))                 # pitch, for the seams
c.box(W - 0.84, 0.91, 4.38, W - 0.4, 0.93, 4.82, PITCH)
c.put("SM_Prop_Bucket_01" if "SM_Prop_Bucket_01" in c.prefabs else "SM_Prop_Barrel_Small_01", W - 0.7, 0.0, 3.6,
      yaw=rng.uniform(0, 360))
c.put("SM_Gen_Prop_Sack_Stack_01", W - 0.85, 0.0, 5.75, yaw=90 + rng.uniform(-8, 8))

# ================================================================ the landward end: the bench, the slate
BX, BZ = W - 0.72, 8.35
c.put("SM_Gen_Prop_Table_01", BX, 0.0, BZ, yaw=90)
c.put("SM_Prop_Toolstrap_01", BX + 0.05, 0.76, BZ - 0.55, yaw=rng.uniform(60, 120))
c.put("SM_Prop_Forge_Hammer_02", BX - 0.1, 0.78, BZ + 0.35, yaw=rng.uniform(0, 360), pitch=90)
c.box(BX - 0.2, 0.75, BZ + 0.6, BX + 0.02, 0.93, BZ + 0.82, PITCH)                       # the pitch pot
c.box(BX - 0.1, 0.93, BZ + 0.7, BX - 0.08, 1.1, BZ + 0.72, tone(ASH))                    # and its stick
r.candle(BX + 0.25, 0.75, BZ + 0.1, tall=0.09, lit=False)
c.put("SM_Prop_Dwarf_Chair_Stool_01", BX - 1.0, 0.0, BZ + 0.2, yaw=rng.uniform(0, 360))
c.put("SM_Gen_Prop_Plank_01", W - 0.3, 0.9, 6.9, pitch=84, yaw=4)                         # two planks waiting on a job
c.put("SM_Gen_Prop_Plank_02", W - 0.34, 0.92, 7.12, pitch=86, yaw=-3)
# the slate: what he charges, by where. On the south wall, where anybody coming in for a boat reads it.
SX = DOOR_X + 1.25
c.box(SX - 0.3, 1.1, D - 0.045, SX + 0.3, 1.9, D - 0.02, SLATE)
c.box(SX - 0.34, 1.06, D - 0.05, SX + 0.34, 1.1, D - 0.02, tone(FRAME))
for i in range(5):
    cy = 1.78 - 0.14 * i
    c.box(SX - 0.24, cy, D - 0.05, SX - 0.24 + rng.uniform(0.2, 0.34), cy + 0.022, D - 0.045, CHALK)
    c.box(SX + 0.14, cy, D - 0.05, SX + 0.14 + rng.uniform(0.04, 0.1), cy + 0.022, D - 0.045, CHALK)
c.box(SX - 0.24, 1.17, D - 0.052, SX + 0.24, 1.2, D - 0.045, CHALK)                       # the last line, gone over twice
c.box(SX - 0.24, 1.215, D - 0.052, SX + 0.22, 1.235, D - 0.045, CHALK)
c.clue("slate", SX, 1.05, D - 0.1, "Merle's slate", size=(0.75, 0.9, 0.2), yaw=180, back=1.0,
       see="Fares, in chalk, by where: the coasters lying off, the west pier, the strand. The last line says no hire "
           "after dark. It's the only one that's been gone over twice.")

# ================================================================ the piece of floor that lifts
LX, LZ = (LIFT[0] + LIFT[2]) / 2, (LIFT[1] + LIFT[3]) / 2
BEAM_Z = 8.9                                                        # the tie it's rove to
c.box(LX - 0.07, EH - 0.46, BEAM_Z - 0.05, LX + 0.07, EH - 0.2, BEAM_Z + 0.05, tone(FRAME))     # the block
c.box(LX - 0.085, EH - 0.5, BEAM_Z - 0.03, LX + 0.085, EH - 0.44, BEAM_Z + 0.03, IRON, metal=True)
c.box(0.14, 1.05, LIFT[1] - 0.5, 0.26, 1.11, LIFT[1] - 0.2, IRON, metal=True)                    # the cleat its fall makes off to
LAMP = (LX + 0.5, 3.5)                                              # his lamp, hung off the rafter over the hole
c.put("SM_Prop_Camp_Lantern_01", LAMP[0], LAMP[1], BEAM_Z, ghost=True)
c.box(LAMP[0] - 0.012, LAMP[1], BEAM_Z - 0.012, LAMP[0] + 0.012, LAMP[1] + 0.12, BEAM_Z + 0.012, IRON)

with c.only("!ended"):      # ---------------------------- the evening you come up
    # the hole, and the top of the ladder in it
    c.box(LIFT[0], -3.3, LIFT[1], LIFT[2], -3.2, LIFT[3], (0.16, 0.15, 0.14))
    for x0, z0, x1, z1 in ((LIFT[0] - 0.02, LIFT[1] - 0.02, LIFT[2] + 0.02, LIFT[1]), (LIFT[0] - 0.02, LIFT[3], LIFT[2] + 0.02, LIFT[3] + 0.02),
                           (LIFT[0] - 0.02, LIFT[1], LIFT[0], LIFT[3]), (LIFT[2], LIFT[1], LIFT[2] + 0.02, LIFT[3])):
        c.box(x0, -3.2, z0, x1, -0.04, z1, DARK)
        c.box(x0, 0.0, z0, x1, 1.1, z1, DARK, unseen=True)          # nobody goes back down it
    c.put("SM_Gen_Bld_Ladder_01", LIFT[2] - 0.5, -2.75, LIFT[1] + 0.12, pitch=-6, ghost=True)
    # the piece itself, heaved over on its seaward edge and stood against the wall
    for i in range(7):
        z0 = LIFT[1] + i * (LIFT[3] - LIFT[1]) / 7
        c.box(LIFT[0] + 0.06, 0.02, z0 + 0.012, LIFT[0] + 0.1, 2.2, z0 + (LIFT[3] - LIFT[1]) / 7 - 0.012, tone(BOARD, 0.1), roll=4)
    for by in (0.3, 1.9):                                           # its ledgers, that were underneath
        c.box(LIFT[0] + 0.1, by, LIFT[1] - 0.06, LIFT[0] + 0.19, by + 0.12, LIFT[3] + 0.06, tone(BOARD_D), roll=4)
    c.box(LIFT[0] + 0.16, 2.14, LZ - 0.012, LIFT[0] + 0.184, EH - 0.46, LZ + 0.012, HEMP, roll=-24)   # the fall, taut
    # his lamp, lit
    c.box(LAMP[0] - 0.04, LAMP[1] - 0.92, BEAM_Z - 0.04, LAMP[0] + 0.04, LAMP[1] - 0.8, BEAM_Z + 0.04, WARM, glow=5.0)
    c.lamp(LAMP[0], LAMP[1] - 0.75, BEAM_Z, color=WARM, energy=3.6, reach=11.0)
    c.lamp(LX, -1.4, LZ, color=WARM, energy=0.5, reach=3.6, shadow=False)                 # what of it gets down the hole
    # three casks stood by to go down, chalked the way the ones below are
    for kx, kz in ((3.05, 9.9), (3.75, 10.25), (3.2, 10.5)):
        c.put("SM_Prop_Barrel_Small_01", kx, 0.0, kz, yaw=rng.uniform(0, 360))
    # the evening, through the open leaf and between the boards
    c.box(-80, WATER, -60.4, 90, 60, -60, DUSK_SKY, glow=1.0)
    c.box(-80, WATER, -59.8, 90, 2.6, -59.4, DUSK_LOW, glow=1.3)
    c.spot([6.4, 2.6, -7.0], [3.4, 0.0, 6.2], color=DUSK, energy=2.2, reach=24.0, angle=17.0, dust=1.2)
    c.lamp(4.6, 0.9, -1.6, color=DUSK, energy=0.9, reach=7.0, shadow=False, fall=0.8)
    for wx, wz, tall in ((0.004, 3.36, 1.7), (0.004, 6.14, 1.2), (W - 0.004, 2.74, 1.9), (W - 0.004, 5.2, 1.4)):
        c.box(wx - 0.004, 0.5, wz - 0.006, wx + 0.004, 0.5 + tall, wz + 0.006, DUSK_LOW, glow=0.6)

with c.only("ended"):       # ---------------------------- after
    # the floor's down, and nailed: two new battens across it and spikes through them
    c.box(LIFT[0], -0.3, LIFT[1], LIFT[2], -0.045, LIFT[3], DARK)
    for i in range(7):
        z0 = LIFT[1] + i * (LIFT[3] - LIFT[1]) / 7
        c.box(LIFT[0] + 0.01, -0.04, z0 + 0.012, LIFT[2] - 0.01, -0.002, z0 + (LIFT[3] - LIFT[1]) / 7 - 0.012, tone(BOARD, 0.1))
    for bx, turn in ((LIFT[0] + 0.55, 3.0), (LIFT[2] - 0.6, -4.0)):
        c.box(bx - 0.09, 0.0, LIFT[1] - 0.3, bx + 0.09, 0.045, LIFT[3] + 0.3, tone(NEW, 0.04), yaw=turn)
        for k in range(6):
            sz = LIFT[1] - 0.2 + k * (LIFT[3] - LIFT[1] + 0.4) / 5
            c.box(bx - 0.02 + rng.uniform(-0.03, 0.03), 0.045, sz - 0.02, bx + 0.02 + rng.uniform(-0.03, 0.03), 0.058, sz + 0.02,
                  IRON, metal=True, yaw=rng.uniform(0, 45))
    c.box(LX - 0.012, EH - 0.95, BEAM_Z - 0.012, LX + 0.012, EH - 0.46, BEAM_Z + 0.012, HEMP)     # the fall, cut
    c.put("SM_Gen_Prop_Rope_03", LIFT[0] + 0.75, 0.0, LIFT[1] - 0.75, yaw=rng.uniform(0, 360), scale=0.7)
    c.clue("lift", LX, 0.0, LZ, "The lift floor", size=(2.0, 0.35, 1.9), back=0.2,
           see="Nailed down. New spikes, driven in a hurry, and not by a joiner.")
    # a morning
    c.box(-80, WATER, -60.4, 90, 60, -60, DAY_SKY, glow=1.5)
    c.box(-80, WATER, -59.8, 90, 3.4, -59.4, DAY_LOW, glow=1.7)
    c.spot([7.2, 3.4, -7.5], [3.2, 0.0, 6.6], color=MORNING, energy=11.0, reach=26.0, angle=19.0, dust=1.6)
    c.lamp(4.4, 1.0, -1.2, color=(0.80, 0.88, 1.0), energy=1.6, reach=9.0, shadow=False, fall=0.7)
    c.lamp(W / 2, 2.3, 7.6, color=(0.86, 0.88, 0.92), energy=0.5, reach=8.0, shadow=False, fall=0.6)
    for wx, wz, tall in ((0.004, 3.36, 1.7), (0.004, 6.14, 1.2), (W - 0.004, 2.74, 1.9), (W - 0.004, 5.2, 1.4),
                         (W - 0.004, 9.44, 1.6)):
        c.box(wx - 0.004, 0.5, wz - 0.006, wx + 0.004, 0.5 + tall, wz + 0.006, MORNING, glow=2.0)
    c.box(DOOR_X - 0.56, 0.0, D - 0.022, DOOR_X + 0.56, 0.012, D - 0.016, MORNING, glow=3.0)      # under the street door

# a coaster lying off, past the gate
c.put("SM_Veh_SandBoat_01", 13.0, WATER - 0.75, -34.0, yaw=118, scale=1.25, ghost=True)

c.place("floor", LIFT[2] + 0.75, 0.0, LZ + 0.1, "spawn", yaw=-28)

c.camera("up through the floor", [LIFT[2] + 0.75, 1.68, LZ + 0.1], [4.6, 0.9, 0.0], 68)
c.camera("the slip", [W - 0.9, 1.7, D - 0.8], [1.6, 0.2, 1.0], 66)
c.camera("the lift floor", [4.9, 1.7, 7.0], [LX, 0.5, LZ], 62)
c.camera("from the water gate", [W - 1.0, 1.7, 0.8], [1.6, 0.6, D - 1.0], 68)
c.camera("the bench and the slate", [3.9, 1.6, 8.2], [W - 0.5, 1.1, 9.9], 60)
c.camera("the boat", [1.1, 1.7, 6.0], [4.2, WATER + 0.2, 2.2], 62)

c.title = ("The Docks of Granadad", "Merle's Boats", "")
c.defaults = {"mood": "room"}

if __name__ == "__main__":
    c.write()
