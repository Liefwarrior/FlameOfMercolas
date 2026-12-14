#!/usr/bin/env python3
"""The Mission of the Flame -- Father Maell's almshouse on the waterline, where the case starts.

You come in through the north wall off the Tarwalk. The hall is whitewash over stone: bunks down the
west wall, the soup hearth and the long table down the east, and at the far end the lamp that is not
let go out. The third bunk is stripped. The flag at its foot is where the dead man lay the first
night, and it is a thing you read by standing at it. Past the lamp a door goes through to the back
room, which is cold on purpose, and he is in there on a board under the Mission's sheet.

    python cells/mission.py        writes licensed/scenes/mission.json
"""
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from roomkit import Room  # noqa: E402

c = Cell("mission")
W, HALL, H = 4.2, 12.8, 5.0       # half the width, how deep the hall is, its ceiling
BACK0, BACK1, BH = 13.1, 17.5, 3.1   # the back room: where it starts and ends, and its ceiling
r = Room(c, H, seed=23)
rng = random.Random(29)                # the smoke's own, so the room's tones stay as they were

STONE, STONE_D, TIMBER, TIMBER_D, IRON = r.STONE, r.STONE_D, r.TIMBER, r.TIMBER_D, r.IRON
LIME = (0.70, 0.65, 0.54)         # whitewash, a year old, and a year of tallow in it
LIME_S = (0.62, 0.57, 0.47)       # where it's had a hand or a shoulder on it, or the first of the smoke
LIME_D = (0.53, 0.48, 0.39)       # the same where the smoke gets at it
SMOKE = (0.40, 0.35, 0.28)        # under the roof, where it all goes
BOARD = (0.36, 0.26, 0.17)
TICK = (0.62, 0.54, 0.37)         # a straw mattress
WOOL = (0.37, 0.35, 0.32)         # undyed blanket
LINEN = (0.88, 0.86, 0.80)        # the Mission's white
BRASS = (0.80, 0.58, 0.22)
PAPER = (0.84, 0.78, 0.63)
SOOT = (0.06, 0.055, 0.05)
EMBER = (1.0, 0.40, 0.10)
FLAME = (1.0, 0.80, 0.42)
BROTH = (0.52, 0.40, 0.22)
ICHOR = (0.015, 0.015, 0.02)
SCRUBBED = (0.422, 0.41, 0.392)     # stone that has had lye on it

# ================================================================ the shell
c.box(-W - 0.5, -0.5, -0.5, W + 0.5, -0.03, BACK1 + 0.5, STONE_D)        # what shows between the flags
r.flags(-W, 0.0, W, HALL)
r.flags(-W, BACK0, W, BACK1, col=(0.34, 0.335, 0.33), course=0.9, length=1.0)
c.box(1.6, -0.2, HALL, 2.8, 0.0, BACK0, STONE_D)                          # the sill between them


def wall(x0, z0, x1, z1, top=H + 0.3, foot=1.0):
    """Bare stone to the knee, whitewash above."""
    c.box(x0, 0.0, z0, x1, foot, z1, STONE)
    c.box(x0, foot, z0, x1, top, z1, LIME)


def smoked(along, at, a0, a1, into, top, deep=(0.9, 0.6, 0.32), gaps=(), doors=()):
    """What a year does to whitewash: smoke under the roof, darkest right up under it and thinning
    down the wall, and a grey scuff over the stone where shoulders and benches rub. `along` "x" is a
    wall whose face is z = at, "z" one whose face is x = at; `into` is which way the room is. `gaps`
    are stretches the smoke stops for (a window head), `doors` ones the scuff does."""
    def b(u0, y0, u1, y1, proud, col):
        if along == "x":
            c.box(u0, y0, at, u1, y1, at + proud * into, col)
        else:
            c.box(at, y0, u0, at + proud * into, y1, u1, col)

    def clear(u0, u1, spans):
        return all(u1 <= g0 or u0 >= g1 for g0, g1 in spans)

    u = a0
    while u < a1 - 0.01:
        ua = min(u + rng.uniform(0.7, 1.3), a1)
        if a1 - ua < 0.3:
            ua = a1
        if clear(u, ua, gaps):
            for k, (d, col) in enumerate(zip(deep, (LIME_S, LIME_D, SMOKE))):
                b(u, top - d + rng.uniform(-0.04, 0.04), ua, top, 0.006 * (k + 1), tuple(v * rng.uniform(0.98, 1.02) for v in col))
        if clear(u, ua, doors):
            b(u, 1.0, ua, 1.0 + rng.uniform(0.28, 0.4), 0.006, tuple(v * rng.uniform(0.98, 1.02) for v in LIME_S))
        u = ua


wall(-W - 0.4, -0.4, W + 0.4, 0.0)                    # north, the quay side
wall(-W - 0.4, 0.0, -W, BACK1)                        # west
wall(W, 0.0, W + 0.4, BACK1)                          # east
wall(-W - 0.4, BACK1, W + 0.4, BACK1 + 0.4)           # south
wall(-W, HALL, 1.6, BACK0)                            # the partition, with the back-room door in it
wall(2.8, HALL, W, BACK0)
c.box(1.6, 2.2, HALL, 2.8, H + 0.3, BACK0, LIME)
c.box(1.5, 0.0, HALL - 0.04, 1.6, 2.3, BACK0 + 0.04, TIMBER)             # its frame
c.box(2.8, 0.0, HALL - 0.04, 2.9, 2.3, BACK0 + 0.04, TIMBER)
c.box(1.5, 2.2, HALL - 0.04, 2.9, 2.34, BACK0 + 0.04, TIMBER)
smoked("x", 0.0, -W, W, 1, H, doors=[(-0.95, 0.95)])                      # the hall: a fire and a lamp that never goes out
smoked("z", -W, 0.0, HALL, 1, H)
smoked("z", W, 0.0, HALL, -1, H)
smoked("x", HALL, -W, W, -1, H, doors=[(1.5, 2.9)])
BACK = (0.58, 0.4, 0.22)                                                 # the back room: two candles, and only lately
smoked("x", BACK0, -W, W, 1, BH, deep=BACK, doors=[(1.5, 2.9)])
smoked("z", -W, BACK0, BACK1, 1, BH, deep=BACK)
smoked("z", W, BACK0, BACK1, -1, BH, deep=BACK, gaps=[(15.5 - 0.45, 15.5 + 0.45)])
smoked("x", BACK1, -W, W, -1, BH, deep=BACK)
c.box(2.8, 0.0, BACK0 + 0.04, 2.86, 2.15, BACK0 + 1.2, TIMBER_D)         # the leaf, stood open into the back room
for by in (0.4, 1.7):
    c.box(2.78, by, BACK0 + 0.04, 2.8, by + 0.08, BACK0 + 1.2, IRON)

# the roof: an open timber one over the hall, low boards over the back room
c.box(-W - 0.4, H, -0.4, W + 0.4, H + 0.3, HALL + 0.3, TIMBER_D)
c.box(-W - 0.4, BH, HALL + 0.3, W + 0.4, BH + 0.3, BACK1 + 0.4, TIMBER_D)
c.box(-W, BH, BACK0, W, H + 0.3, BACK0 + 0.01, LIME)                      # nothing to see over the back room
TIES = [0.8, 2.9, 5.0, 7.1, 9.2, 11.3]
for tz in TIES:
    c.box(-W, H - 0.34, tz - 0.14, W, H, tz + 0.14, TIMBER)
    for px in (-W + 0.1, W - 0.1):                                         # a wall post under each end
        c.box(px - 0.1, 0.0, tz - 0.11, px + 0.1, H - 0.34, tz + 0.11, TIMBER)
    for side in (-1, 1):                                                   # and a brace
        c.box(side * (W - 0.62) - 0.06, H - 1.15, tz - 0.06, side * (W - 0.62) + 0.06, H - 0.25, tz + 0.06, TIMBER,
              roll=side * 38)
c.box(-0.14, H - 0.58, 0.0, 0.14, H - 0.34, HALL, TIMBER_D)               # the long beam under the ties
for tz in (BACK0 + 1.1, BACK0 + 3.2):
    c.box(-W, BH - 0.26, tz - 0.11, W, BH, tz + 0.11, TIMBER)

# ================================================================ light
r.window(-2.7, 0.0, "x", sill=1.5, wide=0.95, tall=2.2)                   # either side of the door, full of the quay
r.window(2.7, 0.0, "x", sill=1.5, wide=0.95, tall=2.2)
r.window(6.2, -W, "z", sill=2.7, wide=1.0, tall=1.3, color=r.COOL, energy=1.7, reach=8.0, shadow=True)   # over the third bunk
r.window(10.3, -W, "z", sill=2.7, wide=1.0, tall=1.3, color=r.COOL, energy=0.0)
r.window(8.4, W, "z", sill=2.7, wide=1.0, tall=1.3, into=-1, color=r.COOL, energy=0.9, reach=6.0)
r.lantern(1.7, 3.5, 8.3, energy=1.5, reach=6.5, shadow=False)             # over the long table

# ================================================================ the door you came in by
r.leaf(0.0, 0.0)
c.door("street", 0.0, 0.0, 0.0, 0, to="tarwalk_gull", at="mission.door", label="The Tarwalk", wide=1.7, tall=2.5)
c.place("door", 0.0, 0.0, 1.3, "spawn", yaw=180)
c.box(-0.8, 0.0, 0.2, 0.8, 0.012, 1.3, (0.30, 0.25, 0.18))               # a rush mat, trodden flat

# ================================================================ the lamp that is not let go out
LZ = 11.7
c.box(-1.0, 0.0, LZ - 0.75, 1.0, 0.16, HALL, STONE)                       # a step
c.box(-0.3, 0.16, LZ - 0.3, 0.3, 1.02, LZ + 0.3, r.tone(STONE))           # the plinth
c.box(-0.36, 1.02, LZ - 0.36, 0.36, 1.08, LZ + 0.36, STONE_D)
c.box(-0.26, 1.08, LZ - 0.26, 0.26, 1.2, LZ + 0.26, BRASS)                # the bowl
c.box(-0.30, 1.2, LZ - 0.30, 0.30, 1.235, LZ + 0.30, BRASS)
c.box(-0.24, 1.235, LZ - 0.24, 0.24, 1.25, LZ + 0.24, (0.25, 0.16, 0.06))   # oil
c.box(-0.07, 1.25, LZ - 0.07, 0.07, 1.42, LZ + 0.07, EMBER, yaw=20, glow=3.5)
c.box(-0.045, 1.30, LZ - 0.045, 0.045, 1.56, LZ + 0.045, FLAME, yaw=50, glow=6.0)
c.box(-0.02, 1.44, LZ - 0.02, 0.02, 1.66, LZ + 0.02, (1.0, 0.92, 0.7), glow=7.0)
c.lamp(0.0, 1.75, LZ - 0.25, color=(1.0, 0.76, 0.44), energy=3.0, reach=11.0)
c.box(-0.8, 1.3, HALL - 0.03, 0.8, 4.3, HALL, LINEN)                      # white cloth on the wall behind it
c.box(-0.86, 4.3, HALL - 0.06, 0.86, 4.38, HALL, TIMBER)                  # and the pole it hangs from
c.box(-0.8, 1.3, HALL - 0.035, 0.8, 1.34, HALL - 0.03, LIME_D)

# ================================================================ the bunks, down the west wall
BUNKS = [1.9, 3.9, 6.2, 8.3, 10.3]
STRIPPED = 2                                                               # nobody will sleep in the third


def bunk(z, made=True, slept=False):
    x0, x1 = -W + 0.06, -W + 2.02
    for lx in (x0, x1 - 0.07):
        for lz in (z - 0.4, z + 0.33):
            c.box(lx, 0.0, lz, lx + 0.07, 0.5 if lx == x0 else 0.38, lz + 0.07, TIMBER_D)
    c.box(x0, 0.28, z - 0.4, x1, 0.36, z + 0.4, TIMBER)                    # the frame
    c.box(x0, 0.36, z - 0.4, x0 + 0.05, 0.62, z + 0.4, TIMBER)             # a headboard
    c.box(x0 + 0.05, 0.36, z - 0.37, x1 - 0.03, 0.47, z + 0.37, r.tone(TICK, 0.03))   # the straw tick
    if made:
        c.box(x0 + 0.08, 0.47, z - 0.27, x0 + 0.42, 0.55, z + 0.27, LINEN)             # a bolster
        c.box(x0 + (0.75 if slept else 0.5), 0.47, z - 0.38, x1 - 0.04, 0.515, z + 0.38, r.tone(WOOL, 0.04),
              yaw=3 if slept else 0)
    else:
        c.box(x1 - 0.5, 0.47, z - 0.3, x1 - 0.08, 0.6, z + 0.3, WOOL)      # the blanket, folded at the foot
    c.box(x0, 1.75, z - 0.25, x0 + 0.04, 1.8, z + 0.25, TIMBER)            # a peg rail over the head
    for pz in (-0.15, 0.15):
        c.box(x0 + 0.04, 1.74, z + pz - 0.015, x0 + 0.12, 1.77, z + pz + 0.015, TIMBER_D)


for i, bz in enumerate(BUNKS):
    bunk(bz, made=i != STRIPPED, slept=i in (0, 3))
c.box(-W + 0.06, 1.2, BUNKS[0] - 0.24, -W + 0.2, 1.74, BUNKS[0] - 0.06, (0.24, 0.27, 0.36))   # a coat on a peg
c.box(-W + 0.06, 1.3, BUNKS[3] + 0.08, -W + 0.18, 1.74, BUNKS[3] + 0.22, (0.33, 0.24, 0.18))
c.box(-W + 0.06, 1.38, BUNKS[4] - 0.2, -W + 0.22, 1.74, BUNKS[4] - 0.08, (0.30, 0.30, 0.27))
c.put("SM_Prop_Camp_Basket_01", -W + 2.45, 0, BUNKS[0] + 0.95, yaw=30, scale=0.5)
c.box(-W + 2.1, 0.0, BUNKS[3] + 0.6, -W + 2.5, 0.3, BUNKS[3] + 1.1, BOARD, yaw=8)   # somebody's sea-box

# ---- the flag at the foot of the third bunk: scrubbed white in a ring, and still black in the middle
SX, SZ = -1.3, BUNKS[STRIPPED] + 0.05
for i, (dx, dz, w, d, yw) in enumerate(((0.0, 0.0, 1.0, 0.8, 8), (0.08, -0.1, 0.75, 1.1, -14), (-0.12, 0.08, 0.9, 0.95, 31),
                                        (0.2, 0.16, 0.6, 0.7, 52), (-0.26, -0.2, 0.55, 0.6, -38))):
    c.box(SX + dx - w / 2, 0.0, SZ + dz - d / 2, SX + dx + w / 2, 0.003 + i * 0.0004, SZ + dz + d / 2, SCRUBBED, yaw=yw)
for i, (dx, dz, w, d, yw) in enumerate(((0.0, 0.0, 0.34, 0.2, 22), (0.07, -0.08, 0.2, 0.26, -17), (-0.1, 0.07, 0.24, 0.17, 40),
                                        (0.13, 0.09, 0.13, 0.1, 63), (-0.17, -0.06, 0.1, 0.13, -30), (0.3, 0.2, 0.05, 0.06, 10),
                                        (-0.02, 0.24, 0.07, 0.04, 75), (-0.31, 0.12, 0.04, 0.05, 20))):
    c.box(SX + dx - w / 2, 0.0, SZ + dz - d / 2, SX + dx + w / 2, 0.006 + i * 0.0004, SZ + dz + d / 2, ICHOR, yaw=yw)
c.put("SM_Prop_Barrel_Small_01", -W + 2.5, 0, SZ + 0.95, yaw=15, scale=0.8)   # the lye bucket, left where it was put down
c.box(-W + 2.2, 0.0, SZ + 0.5, -W + 2.42, 0.05, SZ + 0.64, (0.50, 0.44, 0.30), yaw=30)   # and the brush
c.clue("flagstones", SX, 0.0, SZ, "The flag by the third bunk", lead="mission-flagstones", size=(1.5, 0.45, 1.5), yaw=90)

# ================================================================ the hearth and the pot, east wall
HZ, FS = 4.3, 0.56
c.put("SM_Env_Dwarf_Wall_Fireplace_01", W - 0.42, 0, HZ - 2.505 * FS, yaw=270, scale=FS)
c.box(W - 2.3, 0.0, HZ - 1.3, W - 0.9, 0.06, HZ + 1.3, STONE_D)           # the hearthstone
for i, (ez, s) in enumerate(((-0.3, 0.2), (-0.05, 0.26), (0.2, 0.2), (0.38, 0.14), (0.0, 0.14))):
    c.box(W - 0.95 - (0.12 if i == 4 else 0), 0.06, HZ + ez - s / 2, W - 0.95 + s, 0.06 + s * 0.6, HZ + ez + s / 2,
          EMBER, yaw=i * 23, glow=3.0)
c.lamp(W - 1.6, 0.75, HZ, color=(1.0, 0.50, 0.20), energy=2.1, reach=7.0)
PX = W - 1.55                                                              # the night pot, hung over the front of the fire
c.put("SM_Prop_CampFire_01", PX, 0.06, HZ, yaw=30, scale=1.3)
# the serving board beside it: bowls in stacks, bread
c.box(W - 1.5, 0.82, HZ + 1.45, W - 0.1, 0.87, HZ + 2.25, BOARD)
for lx in (W - 1.44, W - 0.2):
    c.box(lx, 0.0, HZ + 1.5, lx + 0.06, 0.82, HZ + 1.56, TIMBER_D)
    c.box(lx, 0.0, HZ + 2.14, lx + 0.06, 0.82, HZ + 2.2, TIMBER_D)
for i, (bx, n) in enumerate(((W - 1.3, 5), (W - 1.08, 4), (W - 0.86, 6), (W - 1.19, 2))):
    bz = HZ + (1.68 if i < 3 else 1.98)
    for k in range(n):
        c.box(bx - 0.085, 0.87 + k * 0.035, bz - 0.085, bx + 0.085, 0.9 + k * 0.035, bz + 0.085, r.tone(BOARD, 0.05),
              yaw=k * 11)
c.put("SM_Gen_Prop_Food_Bread_01", W - 0.5, 0.87, HZ + 1.75, yaw=70)
c.put("SM_Gen_Prop_Sack_Stack_01", W - 0.75, 0, HZ - 2.2, yaw=270, scale=0.8)   # meal for the pot
c.put("SM_Prop_Barrel_01", W - 0.55, 0, HZ - 3.1, yaw=40)
c.put("SM_Prop_Camp_Pot_02", W - 0.5, 0, HZ + 2.75, yaw=10, scale=0.8)        # water
c.put("SM_Prop_Camp_Pot_04", W - 0.45, 0.87, HZ + 2.05, yaw=50, scale=0.7)

# ================================================================ the long table
TX0, TX1, TZ0, TZ1 = 1.2, 2.15, 6.9, 10.3
c.box(TX0, 0.72, TZ0, TX1, 0.78, TZ1, BOARD)
for tz in (TZ0 + 0.35, TZ1 - 0.42):
    c.box(TX0 + 0.1, 0.0, tz, TX1 - 0.1, 0.72, tz + 0.07, TIMBER_D)       # trestles
    c.box(TX0 + 0.42, 0.3, tz - 0.3, TX0 + 0.52, 0.36, tz + 0.37, TIMBER_D)
for bx in (TX0 - 0.55, TX1 + 0.22):                                         # a bench down each side
    c.box(bx, 0.4, TZ0 + 0.1, bx + 0.33, 0.45, TZ1 - 0.1, BOARD)
    for tz in (TZ0 + 0.3, (TZ0 + TZ1) / 2, TZ1 - 0.37):
        c.box(bx + 0.04, 0.0, tz, bx + 0.29, 0.4, tz + 0.06, TIMBER_D)
for i, (bx, bz) in enumerate(((1.42, 7.4), (1.95, 7.9), (1.45, 8.75), (1.9, 9.6))):   # bowls, some of them emptied
    c.box(bx - 0.09, 0.78, bz - 0.09, bx + 0.09, 0.83, bz + 0.09, r.tone(BOARD, 0.05), yaw=i * 17)
    if i % 2 == 0:
        c.box(bx - 0.07, 0.825, bz - 0.07, bx + 0.07, 0.835, bz + 0.07, BROTH, yaw=i * 17)
c.put("SM_Prop_Mug_01", 1.7, 0.78, 7.6, yaw=40, scale=0.5)
c.put("SM_Prop_Mug_01", 1.6, 0.78, 9.3, yaw=200, scale=0.5)
c.put("SM_Gen_Prop_Food_Bread_01", 1.75, 0.78, 8.3, yaw=25)

# ================================================================ Father Maell's roll, west of the lamp
RX, RZ = -2.6, HALL - 0.45
c.box(RX - 0.4, 0.0, RZ - 0.25, RX + 0.4, 1.0, RZ + 0.3, TIMBER)          # a standing desk
c.box(RX - 0.46, 1.0, RZ - 0.32, RX + 0.46, 1.05, RZ + 0.34, TIMBER_D, pitch=-9)
c.box(RX - 0.3, 1.06, RZ - 0.2, RX + 0.0, 1.085, RZ + 0.2, PAPER, pitch=-9)   # the roll, open
c.box(RX + 0.0, 1.06, RZ - 0.2, RX + 0.3, 1.08, RZ + 0.2, PAPER, pitch=-9)
c.box(RX - 0.005, 1.06, RZ - 0.2, RX + 0.005, 1.09, RZ + 0.2, (0.2, 0.08, 0.06), pitch=-9)
for i in range(7):                                                         # the strokes, in fives
    c.box(RX - 0.26 + i * 0.033, 1.089, RZ - 0.1, RX - 0.25 + i * 0.033, 1.09, RZ + 0.1, (0.1, 0.09, 0.08), pitch=-9)
for i in range(4):                                                         # the years of it, on a shelf
    c.box(RX - 0.4 + i * 0.13, 1.72, HALL - 0.2, RX - 0.3 + i * 0.13, 2.02, HALL - 0.02, r.tone((0.22, 0.10, 0.07), 0.08))
c.box(RX - 0.5, 1.68, HALL - 0.24, RX + 0.5, 1.72, HALL, TIMBER)
r.candle(RX + 0.36, 1.05, RZ + 0.2, energy=0.8, reach=2.8)
c.clue("roll", RX, 0.95, RZ, "The roll of the fed", size=(0.9, 0.5, 0.7), yaw=180,
       see="Father Maell's roll. A stroke for every bowl, set down in fives, midday and night. The years of it are "
           "on the shelf behind. Two nights gone the night count stops at eleven, and nobody has made it up since.")

# ================================================================ the back room
BX, BZ = 0.9, 15.5                                                         # the middle of the board
r.window(BZ, W, "z", sill=1.7, wide=0.5, tall=1.1, into=-1, color=r.COOL, energy=1.5, reach=6.5, shadow=True)
BW = 0.52                                                                  # half the board's width
for tx in (BX - 0.75, BX + 0.68):                                          # trestles
    c.box(tx, 0.0, BZ - 0.4, tx + 0.07, 0.78, BZ + 0.4, TIMBER_D)
    c.box(tx - 0.2, 0.0, BZ - 0.4, tx + 0.27, 0.06, BZ - 0.33, TIMBER_D)
    c.box(tx - 0.2, 0.0, BZ + 0.33, tx + 0.27, 0.06, BZ + 0.4, TIMBER_D)
c.box(BX - 1.1, 0.78, BZ - BW, BX + 1.1, 0.83, BZ + BW, BOARD)            # the board
LINEN_S = (0.70, 0.69, 0.65)                                              # the same cloth where it turns from the light
c.box(BX - 1.04, 0.83, BZ - BW - 0.012, BX + 1.04, 0.845, BZ + BW + 0.012, LINEN)   # one of the Mission's sheets, under him
for x0, x1, drop in ((-1.04, -0.5, 0.13), (-0.5, 0.2, 0.19), (0.2, 0.62, 0.11), (0.62, 1.04, 0.17)):
    c.box(BX + x0, 0.845 - drop, BZ - BW - 0.014, BX + x1, 0.845, BZ - BW, LINEN_S)        # its hem, each side
    c.box(BX - x1, 0.845 - drop * 0.8, BZ + BW, BX - x0, 0.845, BZ + BW + 0.014, LINEN_S)
c.put("SM_Prop_DeadBody_Nomad_02", BX, 0.845 + 0.085, BZ, yaw=90, scale=1.04, ghost=True)
for cz in (BZ - 0.86, BZ + 0.86):                                          # a candle each side of his head, on iron
    c.box(BX - 0.98, 0.0, cz - 0.02, BX - 0.94, 1.1, cz + 0.02, IRON)
    c.box(BX - 1.04, 1.1, cz - 0.08, BX - 0.88, 1.12, cz + 0.08, IRON)
    c.box(BX - 1.06, 0.0, cz - 0.1, BX - 0.86, 0.03, cz + 0.1, IRON)
    r.candle(BX - 0.96, 1.12, cz, tall=0.22, energy=0.75, reach=3.0)
c.clue("body", BX - 0.1, 0.8, BZ, "The dead man", lead="mission-backroom", size=(2.3, 0.6, 1.1), yaw=180)
# what the Mission keeps cold in here the rest of the year
c.put("SM_Prop_Barrel_Stack_01", -3.3, 0, 16.6, yaw=90)
c.put("SM_Gen_Prop_Sack_Stack_02", -3.4, 0, 14.2, yaw=95)
c.put("SM_Prop_Crate_01", -2.2, 0, 16.9, yaw=8)
c.box(-0.2, 0.0, 17.0, 0.5, 0.42, 17.42, BOARD)                           # a basin stand, and the cloths
c.box(-0.12, 0.42, 17.05, 0.42, 0.52, 17.4, (0.30, 0.29, 0.28))
c.box(0.56, 0.0, 17.1, 0.9, 0.2, 17.4, LINEN)

# ================================================================ who is here
HERO = "Chr_FantasyHero_Preset_%d"
GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"
WHITE = "PolygonFantasyHero_Texture_03_A"                                  # the garb the ward does not trust
# Names are for the simulation's book. Nothing in the cell draws them.
c.person(HERO % 110, -0.75, 0, 10.2, yaw=0, clip="stand", skin=WHITE, name="Father Maell", who="maell", job="clergy",
         call="Priest of the Flame", teaches=True)
c.person(HERO % 45, 3.45, 0, 11.9, face=(0.0, 6.0), clip="idle_yawn", skin=WHITE, name="Onna", who="onna",
         job="clergy", call="Disciple")
c.person(HERO % 98, PX - 1.05, 0, HZ + 0.5, face=(PX, HZ), clip="stand", skin=WHITE, job="clergy", call="Disciple")
c.person(GOODMAN, 1.22, 0, 8.3, face=(2.2, 8.3), clip="sit", seated=True, job="wastrel", call="Almsman")
c.person(GOODWIFE, 0.9, 0, 5.6, face=(PX, HZ), clip="idle_look", job="wastrel", call="Almswoman")

c.place("mission.hall", 0.0, 0, 6.0, "hall", site="K17")
c.place("mission.backroom", 2.2, 0, 14.2, "room", site="K17")

c.camera("in at the door", [0.0, 1.68, 1.3], [0.0, 1.5, 11.0], 74)
c.camera("the bunks", [1.0, 1.7, 3.2], [-3.2, 0.5, 7.6], 70)
c.camera("the flag", [0.3, 1.65, 6.3], [-1.6, 0.0, 6.25], 60)
c.camera("the pot", [-0.6, 1.65, 6.6], [3.6, 0.9, 4.3], 68)
c.camera("the lamp", [0.9, 1.65, 7.6], [-0.3, 1.5, 12.4], 62)
c.camera("the back room", [2.3, 1.62, 13.6], [0.7, 0.9, 15.6], 70)
c.camera("back to the door", [-0.6, 1.9, 11.0], [0.4, 1.3, 0.0], 72)
c.title = ("The Docks of Granadad", "The Mission of the Flame", "")
c.defaults = {"mood": "room"}

if __name__ == "__main__":
    c.write()
