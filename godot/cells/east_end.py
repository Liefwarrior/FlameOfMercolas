#!/usr/bin/env python3
"""The east end of the Docks -- the Strand and the Gullet.

The Tarwalk comes in through its east water gate at this cell's west edge and runs on past the King's
Bond, the Wrackhouse and Kennel Row until the cobbles give out. A stone slip goes down to the Beaching
Strand, where Harl has a hull up on the blocks, and at the strand's far end the Outfall drains through
its tide-grate. Past Kennel Row the upper tier comes down to the sea: the Gullet climbs onto it, and
the Drowned Hold stands at its edge over the water. Two tiers: the quay (0) and the rise (2.4).

    python cells/east_end.py        writes licensed/scenes/east_end.json
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from townkit import BOLLARD, CASKS, COBBLE, CRATES, SACKS, Town, face  # noqa: E402

c = Cell("east_end")
rng = random.Random(1313)
sr = random.Random(77)        # the strand's own dice: stones, boats, what the tide left

# ---------------------------------------------------------------- skins
ATLAS = "PolygonKnights/Textures/PolygonKnights_%s.png"
TERRA = c.swatch("kn_terra", "PolyKnights_01", ATLAS % "03_Dark")
TERRA_L = c.swatch("kn_terra_light", "PolyKnights_01", ATLAS % "03")
SLATE = c.swatch("kn_slate", "PolyKnights_01", ATLAS % "02_Dark")      # slate roofs: money and the state
PLAIN = c.swatch("kn_plain", "PolyKnights_01", ATLAS % "01_Dark")
MISSION = c.swatch("kn_pale", "PolyKnights_01", ATLAS % "01")
GREY = c.swatch("kn_grey", "PolyKnights_01", ATLAS % "04_Dark")      # what turns the kit's tan rock to harbour stone
c.house_skin["PolyKnights_01"] = TERRA

EARTH = (0.30, 0.27, 0.24)
STONE = (0.40, 0.385, 0.365)
STONE_D = (0.31, 0.30, 0.29)
TIMBER = (0.27, 0.19, 0.12)
TIMBER_D = (0.17, 0.125, 0.085)
PALE_WOOD = (0.47, 0.37, 0.25)
SHINGLE = (0.37, 0.35, 0.32)
MUD = (0.20, 0.185, 0.165)
IRON = (0.11, 0.11, 0.115)
RUST = (0.42, 0.21, 0.10)
DARK = (0.035, 0.035, 0.04)
GILT = (0.95, 0.70, 0.22)
EMBER = (1.0, 0.60, 0.22)

T1, T2 = 2.4, 4.8
QUAY_Z = -12.0               # the seawall
WATER_Y = -1.1
RISE = 66.0                  # where the upper tier comes down to the sea
SLOT0, SLOT1 = -6.7, -2.9    # the Gullet's mouth, cut up through the rise
RAMP0, RAMP1 = 62.5, 74.5
GULLET_Z = (SLOT0 + SLOT1) / 2
F = "SM_Bld_House_"

t = Town(c, rng, quay_z=QUAY_Z, timber=TIMBER, lamp_skin=PLAIN)
stack, row, pave, pier, heap, post = t.stack, t.row, t.pave, t.pier, t.heap, t.post

# the strand: shingle from the wall's foot down to the mud, mud down under the water
SH_Z0, SH_Y0 = QUAY_Z - 0.4, -0.45
SH_Z1, SH_Y1 = -24.0, -0.95
MUD_Z1, MUD_Y1 = -48.0, -2.58
BX0, BX1 = 30.2, 116.0


def tone(col, lo, hi, dice):
    """The same colour a shade lighter or darker: no two stones or boards quite alike."""
    k = dice.uniform(lo, hi)
    return tuple(v * k for v in col)


def beach(z):
    """How high the strand lies at z."""
    if z >= SH_Z1:
        return SH_Y0 + (SH_Y1 - SH_Y0) * (SH_Z0 - z) / (SH_Z0 - SH_Z1)
    return SH_Y1 + (MUD_Y1 - SH_Y1) * (SH_Z1 - z) / (SH_Z1 - MUD_Z1)


# ================================================================ ground
c.box(-90, -5, QUAY_Z, RISE, -0.02, 17, EARTH)                      # the quay tier
c.box(-90, -5, 17, RISE, T1 - 0.02, 41, EARTH)                      # the tier above it
c.box(RISE, -5, QUAY_Z, 180, T1 - 0.02, SLOT0, EARTH)               # ... which comes down to the sea here
c.box(RISE, -5, SLOT1, 180, T1 - 0.02, 41, EARTH)
c.box(RAMP1, -5, SLOT0, 180, T1 - 0.02, SLOT1, EARTH)
c.box(-90, -5, 41, 180, T2 - 0.02, 54, EARTH)
c.box(-90, -5, 54, 180, 9.0, 150, STONE_D)                          # the Inner City's hill behind the wall
c.box(-300, -8, -400, 400, -2.6, QUAY_Z, MUD)                       # the harbour's bed
c.ramp(RAMP0, GULLET_Z, RAMP1, GULLET_Z, 0.0, T1, SLOT1 - SLOT0, 2.5, STONE_D)   # the Gullet's mouth
for i in range(10):                                                 # ribbed, to give a boot something
    rx = RAMP0 + 0.7 + 1.2 * i
    ry = (rx - RAMP0) / (RAMP1 - RAMP0) * T1
    c.box(rx - 0.17, ry - 0.2, SLOT0 + 0.2, rx + 0.17, ry + 0.045, SLOT1 - 0.2, tone(STONE, 0.95, 1.12, rng))
c.box(RISE - 0.02, -0.4, SLOT0 - 0.02, RAMP1 + 0.3, T1 + 0.42, SLOT0 + 0.2, STONE)   # its two cheeks
c.box(RISE - 0.02, -0.4, SLOT1 - 0.2, RAMP1 + 0.3, T1 + 0.42, SLOT1 + 0.02, STONE)
c.box(-90, 0, 16.6, RISE, T1, 17.2, STONE)                          # retaining faces that show
c.box(-90, T1, 40.6, 180, T2, 41.2, STONE)
c.ramp((BX0 + BX1) / 2, SH_Z1, (BX0 + BX1) / 2, QUAY_Z + 0.2, SH_Y1, beach(QUAY_Z + 0.2), BX1 - BX0, 3.0, SHINGLE)
c.ramp((BX0 + BX1) / 2, MUD_Z1, (BX0 + BX1) / 2, SH_Z1, MUD_Y1, SH_Y1, BX1 - BX0, 3.0, MUD)
c.water = {"y": WATER_Y, "center": [0, QUAY_Z - 2998], "size": [9000, 6000]}


def rough_ew(x0, x1, z, y, toward, tall=1.0, skip=None):
    """Rough stone along a face that runs east-west and looks north or south."""
    n = max(1, round((x1 - x0) / 3.9))
    step = (x1 - x0) / n
    for i in range(n):
        x = x0 + step * (i + 0.5)
        if skip and skip[0] < x < skip[1]:
            continue
        c.put("SM_Bld_Rockwall_Straight_01", x, y + rng.uniform(-0.3, 0.0), z, yaw=90 if toward == "n" else 270,
              scale=(0.6, tall * rng.uniform(1.0, 1.1), step / 3.9))


def rough_ns(x, z0, z1, y, toward, tall=1.0):
    """... and along one that runs north-south and looks west or east."""
    n = max(1, round((z1 - z0) / 3.9))
    step = (z1 - z0) / n
    for i in range(n):
        c.put("SM_Bld_Rockwall_Straight_01", x, y + rng.uniform(-0.3, 0.0), z0 + step * (i + 0.5),
              yaw=0 if toward == "w" else 180, scale=(0.6, tall * rng.uniform(1.0, 1.1), step / 3.9))


rough_ew(-40.0, RISE - 0.5, 16.5, -0.2, "n")
rough_ns(RISE - 0.1, QUAY_Z + 0.2, SLOT0 - 0.1, -0.2, "w")          # the rise's own face, either side of the mouth
rough_ns(RISE - 0.1, SLOT1 + 0.1, 16.8, -0.2, "w")
OUT_X = 101.0                                                       # the Outfall
rough_ew(RISE - 0.6, 180.0, QUAY_Z - 0.1, -2.3, "n", 1.0, (OUT_X - 2.6, OUT_X + 2.6))   # the sea face, two courses
rough_ew(RISE - 0.6, 180.0, QUAY_Z - 0.1, 0.3, "n", 1.0, (OUT_X - 2.6, OUT_X + 2.6))
c.box(RISE - 0.3, -3.0, QUAY_Z - 0.3, 180, T1 - 0.02, QUAY_Z + 0.1, STONE_D)

# the low seawall: the kit's canal edge, its wall facing the water. It breaks for the slip.
SLIP0, SLIP1 = 30.0, 36.0
x = -90.0
while x < RISE:
    if not (SLIP0 - 0.1 < x < SLIP1 - 0.1):
        c.put("SM_Env_Canal_01", x, 0, QUAY_Z)
    x += 3.0
SLIP_Z = -19.8
c.ramp((SLIP0 + SLIP1) / 2, SLIP_Z, (SLIP0 + SLIP1) / 2, QUAY_Z + 0.4, beach(SLIP_Z) - 0.04, 0.0, SLIP1 - SLIP0, 2.6,
       STONE_D)
for i in range(7):                                                  # setts down the slip, worn
    zz = QUAY_Z - 0.2 - 1.05 * i
    yy = (zz - SLIP_Z) / (QUAY_Z + 0.4 - SLIP_Z) * (0.04 - beach(SLIP_Z)) + beach(SLIP_Z) - 0.04
    c.box(SLIP0 + 0.1, yy - 0.05, zz - 0.42, SLIP1 - 0.1, yy + 0.035, zz + 0.42,
          tone(STONE, 0.92, 1.12, rng), pitch=3.6)

# paving: good as far as the Wrackhouse, and after that whatever nobody has carried off
pave(-78, QUAY_Z + 0.2, 45, 0, 0, COBBLE)
x = 45.0
while x < RISE - 0.1:
    z = QUAY_Z + 0.2
    while z < -0.1:
        if rng.random() < 0.72 - (x - 45.0) * 0.027:
            t.tile(rng.choice(COBBLE), x, z, 0, rng.randint(0, 3))
        z += 3.0
    x += 3.0

# ================================================================ the west edge: the Tarwalk's east gate
t.gate_wall(0.0, 0, -12.6, 0.4, -4.5, SLATE)
t.tower(0.0, -2.4, -12.9, 4, 1.1, SLATE)
c.lamp(0.0, 3.6, -4.5, energy=2.2, reach=7.0, shadow=False)
c.place("gate", 3.4, 0, -4.5, "spawn", yaw=-90)
c.place("tarwalk.mid", 30.0, 0, -5.6, "crossing")
c.door("tarwalk", 0.0, 0, -4.5, 90, to="tarwalk_gull", at="east.gate", label="The Tarwalk", wide=3.2, tall=3.8,
       walk=True)
# what stands behind it: the Tarwalk's last houses, the Mission's hall and its lantern, the east pier
WORK = [("jetty", "z", "small"), ("jetty", "z", "tall"), ("rock", "z", "tall"), ("jetty", "x", None),
        ("room", "z", "small"), ("jetty", "z", None), ("rock", "z", "small")]
UP = [("jetty", "x", None), ("jetty", "x", "small"), ("room", "x", None), ("rock", "x", "small"),
      ("jetty", "z", "small"), ("room", "z", "small")]
row(-78, -21.0, 0.6, "n", 0, WORK, [TERRA, TERRA, SLATE])
MX, MZ, MS = -11.4, 6.6, 1.3
MFRONT = MZ - 4.38 * MS
c.put("SM_Bld_Church_Room_03", MX, 0, MZ, scale=MS, mat=MISSION)
TS = 1.25
TX, TZ = MX + 3.21 * MS + 1.49 * TS + 0.05, MFRONT + 1.52 * TS + 0.1
for i in range(3):
    c.put("SM_Bld_Church_TowerBase_01", TX, 3.26 * TS * i, TZ, scale=TS, mat=MISSION)
LY = 3.26 * TS * 3
c.put("SM_Bld_Church_Tower_02", TX, LY, TZ, scale=TS, mat=MISSION)
c.box(TX - 0.36, LY + 1.0, TZ - 0.36, TX + 0.36, LY + 1.6, TZ + 0.36, EMBER, yaw=20, glow=5.0)
c.box(TX - 0.2, LY + 1.45, TZ - 0.2, TX + 0.2, LY + 2.2, TZ + 0.2, (1.0, 0.82, 0.45), yaw=50, glow=7.0)
c.lamp(TX, LY + 1.9, TZ, color=(1.0, 0.70, 0.36), energy=5.0, reach=26.0, shadow=False)
pier(-31.2, 14.0)
for lx in (-14.2, -28.2):
    post(lx, 0, QUAY_Z + 1.2, 0)

# ================================================================ K12 the King's Bond
# Sealed pending tariff. A crown wall across the front of it, the bonded sheds behind, royal padlocks
# on the gate, and the Watch standing where the Emperor's revenue would like the Flame to notice them.
BOND_Z = 2.0
BGATE = 17.0
for bx in (6.2, 11.6, 17.0, 22.4):
    c.put("SM_Bld_Castle_Wall_Gate_01" if bx == BGATE else "SM_Bld_Castle_Wall_01", bx, 0, BOND_Z, mat=SLATE)
    c.put("SM_Bld_Castle_Tower_Wall_Top_01", bx, 5.09, BOND_Z, scale=(1.08, 1, 1), mat=SLATE)
for bz in (5.8, 11.2):
    c.put("SM_Bld_Castle_Wall_01", 25.3, 0, bz, yaw=90, mat=SLATE)
t.tower(3.0, 0, BOND_Z - 0.2, 3, 1.1, SLATE, 1)
t.tower(25.6, 0, BOND_Z - 0.2, 3, 1.1, SLATE, 2)
c.put("SM_Bld_Castle_Door_01", BGATE, 0, BOND_Z - 0.35, mat=SLATE)
c.box(BGATE - 1.6, 1.28, BOND_Z - 0.82, BGATE + 1.6, 1.42, BOND_Z - 0.7, IRON, metal=True)     # the bar
for dx in (-0.5, 0.5):                                                                       # the royal padlocks
    c.box(BGATE + dx - 0.11, 1.02, BOND_Z - 0.88, BGATE + dx + 0.11, 1.3, BOND_Z - 0.78, GILT, metal=True)
c.box(BGATE - 0.3, 1.62, BOND_Z - 0.72, BGATE + 0.3, 2.34, BOND_Z - 0.69, (0.80, 0.74, 0.60))  # the tariff notice
c.box(BGATE - 0.07, 1.66, BOND_Z - 0.735, BGATE + 0.07, 1.8, BOND_Z - 0.7, (0.55, 0.06, 0.05))  # and its seal
for bx in (11.6, 22.4):
    c.put("PolygonKnights/SM_Prop_Banner_01", bx, 4.75, BOND_Z - 1.16, mat=TERRA_L)
for bx, s in ((9.4, 1.32), (19.6, 1.38)):                             # the bonded sheds, slate over stone
    stack(t.frame(bx, 0, 9.6, face("n", "z"), s, SLATE), "rock", "z", "tall", door=False)
c.put("SM_Prop_Brazier_01", BGATE + 3.2, 0, BOND_Z - 1.7)
c.box(BGATE + 3.06, 1.72, BOND_Z - 1.84, BGATE + 3.34, 1.92, BOND_Z - 1.56, EMBER, yaw=30, glow=5.0)
c.lamp(BGATE + 3.2, 2.1, BOND_Z - 1.7, color=(1.0, 0.62, 0.30), energy=2.4, reach=7.5)
c.place("bond.gate", BGATE, 0, BOND_Z - 3.6, "gate", site="K12")

# ================================================================ K14 the Wrackhouse
# Buys what the sea spits up, no questions. An open undercroft with a loft over it, a sorting board
# out front, diving hooks along the beam and a bell on the corner post.
WX, WZ, WS = 34.2, 3.9, 1.25
wrack = t.frame(WX, 0, WZ, face("n"), WS, TERRA)
stack(wrack, "beams")
c.put("SM_Bld_Leanto_01", 40.6, 0, 2.0, yaw=270)
HOOK_Z = WZ - 4.62 * WS / 2 - 0.08
c.box(WX - 3.3, 2.32, HOOK_Z - 0.05, WX + 3.3, 2.42, HOOK_Z + 0.05, TIMBER_D)                 # the hook rail
for i in range(7):
    hx = WX - 2.7 + 0.9 * i
    drop = 0.42 + 0.16 * ((i * 5) % 3)
    c.box(hx - 0.018, 2.32 - drop, HOOK_Z - 0.018, hx + 0.018, 2.32, HOOK_Z + 0.018, IRON, metal=True)
    c.box(hx - 0.018, 2.32 - drop - 0.02, HOOK_Z - 0.16, hx + 0.018, 2.32 - drop + 0.02, HOOK_Z + 0.018, IRON, metal=True)
    c.box(hx - 0.018, 2.32 - drop, HOOK_Z - 0.16, hx + 0.018, 2.32 - drop + 0.13, HOOK_Z - 0.125, IRON, metal=True)
BELL_X, BELL_Z = WX + 3.85, HOOK_Z - 0.1
c.box(BELL_X - 0.09, 0, BELL_Z - 0.09, BELL_X + 0.09, 2.9, BELL_Z + 0.09, TIMBER_D)             # the bell post
c.box(BELL_X - 0.05, 2.62, BELL_Z - 0.75, BELL_X + 0.05, 2.72, BELL_Z + 0.05, TIMBER_D)
c.box(BELL_X - 0.02, 2.4, BELL_Z - 0.62, BELL_X + 0.02, 2.62, BELL_Z - 0.58, IRON)
c.box(BELL_X - 0.1, 2.2, BELL_Z - 0.7, BELL_X + 0.1, 2.42, BELL_Z - 0.5, (0.62, 0.45, 0.20), metal=True)
c.box(BELL_X - 0.15, 2.08, BELL_Z - 0.75, BELL_X + 0.15, 2.2, BELL_Z - 0.45, (0.62, 0.45, 0.20), metal=True)
c.box(BELL_X - 0.012, 1.6, BELL_Z - 0.61, BELL_X + 0.012, 2.1, BELL_Z - 0.59, PALE_WOOD)        # its pull
# the sorting board: planks on two casks, and the morning's takings
SBX, SBZ = 37.0, -1.5
for dx in (-0.85, 0.85):
    c.put("SM_Prop_Barrel_01", SBX + dx, 0, SBZ, yaw=rng.uniform(0, 360))
c.box(SBX - 1.4, 0.98, SBZ - 0.45, SBX + 1.4, 1.04, SBZ + 0.45, PALE_WOOD)
c.box(SBX - 1.0, 1.04, SBZ - 0.2, SBX - 0.7, 1.16, SBZ + 0.05, (0.62, 0.45, 0.20), yaw=20, metal=True)
c.box(SBX - 0.3, 1.04, SBZ - 0.3, SBX + 0.1, 1.1, SBZ + 0.2, IRON, yaw=-15, metal=True)
c.box(SBX + 0.4, 1.04, SBZ - 0.1, SBX + 0.52, 1.3, SBZ + 0.02, (0.25, 0.33, 0.30))
c.box(SBX + 0.8, 1.04, SBZ - 0.25, SBX + 1.2, 1.12, SBZ + 0.25, TIMBER_D, yaw=8)
c.put("SM_Prop_Camp_Lantern_01", WX + 2.6, 2.55, HOOK_Z - 0.4, ghost=True)
c.lamp(WX + 2.6, 2.0, HOOK_Z - 0.5, energy=2.0, reach=6.5, shadow=False)
c.put("SM_Prop_Rowboat_01", 31.2, 0.86, -2.6, yaw=100, roll=180, mat=PLAIN)                               # one for breaking, on trestles
for dx in (-1.3, 1.3):
    c.box(31.2 + dx - 0.08, 0, -3.2, 31.2 + dx + 0.08, 0.62, -2.0, TIMBER_D)
heap(43.7, -0.5, 6, 1.2)
heap(32.6, 2.6, 4, 1.1, 0.0, CASKS + SACKS)
c.put("SM_Gen_Prop_Chain_02", 39.0, 1.2, 0.4, yaw=90, ghost=True)
c.place("wrackhouse", SBX, 0, SBZ - 1.6, "door", site="K14")

# ================================================================ K25 Kennel Row
# The rat-catchers' yard: a stake fence, hutches down two sides of it, cages by the gate.
KX0, KX1, KZ0, KZ1 = 46.0, 60.2, 1.2, 9.0
KGATE = (51.2, 53.6)
x = KX0 + 0.9
while x < KX1:
    if not (KGATE[0] - 0.2 < x < KGATE[1] + 0.2):
        c.put("SM_Prop_Camp_Wood_Fence_0%d" % rng.randint(1, 2), x, rng.uniform(-0.25, 0.0), KZ0, yaw=rng.uniform(-3, 3),
              roll=rng.uniform(-3, 3))
    x += 1.8
for fx in (KX0, KX1):
    z = KZ0 + 0.9
    while z < KZ1:
        c.put("SM_Prop_Camp_Wood_Fence_0%d" % rng.randint(1, 2), fx, rng.uniform(-0.25, 0.0), z, yaw=90 + rng.uniform(-3, 3),
              roll=rng.uniform(-3, 3))
        z += 1.8


def hutch(x, z, yaw):
    """A kennel: a box of boards with a dark mouth, and a roof to shed the rain. It opens to local -z."""
    r = math.radians(yaw)
    cs, sn = math.cos(r), math.sin(r)

    def at(lx, lz):
        return x + lx * cs + lz * sn, z - lx * sn + lz * cs

    c.box(x - 0.55, 0, z - 0.65, x + 0.55, 0.72, z + 0.65, tone(PALE_WOOD, 0.8, 1.05, rng), yaw=yaw)
    mx, mz = at(0, -0.655)
    c.box(mx - 0.24, 0.02, mz - 0.012, mx + 0.24, 0.52, mz + 0.012, DARK, yaw=yaw)
    for side in (-1, 1):
        rx, rz = at(0.3 * side, 0)
        c.box(rx - 0.36, 0.78, rz - 0.75, rx + 0.36, 0.83, rz + 0.75, TIMBER_D, yaw=yaw, roll=-24 * side)


for i in range(4):
    hutch(KX1 - 0.95, KZ0 + 1.5 + 1.75 * i, 90)
for i in range(4):
    hutch(KX0 + 4.4 + 1.9 * i, KZ1 - 0.95, 0)


def cage(x, y, z, s=0.5):
    """A rat cage: slats round a dark middle."""
    c.box(x - s * 0.45, y + 0.02, z - s * 0.45, x + s * 0.45, y + s * 0.74, z + s * 0.45, DARK)
    c.box(x - s / 2, y, z - s / 2, x + s / 2, y + 0.03, z + s / 2, PALE_WOOD)
    c.box(x - s / 2, y + s * 0.76, z - s / 2, x + s / 2, y + s * 0.8, z + s / 2, PALE_WOOD)
    for i in range(5):
        px = x - s / 2 + s * i / 4
        for pz in (z - s / 2, z + s / 2):
            c.box(px - 0.012, y, pz - 0.012, px + 0.012, y + s * 0.78, pz + 0.012, PALE_WOOD)
    for i in range(1, 4):
        pz = z - s / 2 + s * i / 4
        for px in (x - s / 2, x + s / 2):
            c.box(px - 0.012, y, pz - 0.012, px + 0.012, y + s * 0.78, pz + 0.012, PALE_WOOD)


for cx_, cy_, cz_ in ((54.6, 0, 2.2), (55.2, 0, 2.25), (54.9, 0.4, 2.2), (55.8, 0, 2.3), (47.2, 0, 2.6), (47.25, 0.4, 2.62)):
    cage(cx_, cy_, cz_)
c.box(49.3, 0, 4.6, 49.42, 1.5, 4.72, TIMBER_D)                                                # the tally pole, a week's tails
for i in range(5):
    c.box(49.3 - 0.01, 1.42 - 0.03 * i, 4.5 - 0.07 * i, 49.3 + 0.01, 1.45 - 0.03 * i, 4.62, (0.22, 0.18, 0.15), pitch=30)
c.put("SM_Gen_Prop_Chain_02", 57.2, 0.62, 5.0, yaw=40, ghost=True)
# the bench outside the fence, where the yard's master sits with the jug
COBB_X = 48.9
c.put("SM_Prop_Dwarf_Chair_Bench_01", COBB_X, 0, KZ0 - 0.5)
c.box(COBB_X + 0.52, 0.42, KZ0 - 0.6, COBB_X + 0.68, 0.62, KZ0 - 0.44, (0.30, 0.22, 0.16))             # the jug
c.box(COBB_X + 0.57, 0.62, KZ0 - 0.55, COBB_X + 0.63, 0.7, KZ0 - 0.49, (0.30, 0.22, 0.16))
c.place("kennel.row", (KGATE[0] + KGATE[1]) / 2, 0, KZ0 - 2.6, "gate", site="K25")

# the houses behind the Tarwalk's working yards, and the tiers above
row(27.6, RISE - 1.0, 10.0, "n", 0, WORK, [TERRA, TERRA, TERRA_L])
row(-78, RISE - 2.0, 19.4, "n", T1, UP, [TERRA, TERRA_L, SLATE])
row(-78, 150, 30.4, "n", T1, UP + [("jetty", "z", "tall")], [TERRA, TERRA, SLATE])
WALL_Z = 52.2
x = -76.0
while x < 156:
    c.put("SM_Bld_Castle_Wall_01", x, T2, WALL_Z, mat=SLATE)
    c.put("SM_Bld_Castle_Tower_Wall_Top_01", x, T2 + 5.09, WALL_Z, scale=(1.08, 1, 1), mat=SLATE)
    x += 5.4
for tx in (-45.2, -2.0, 41.2, 84.4, 127.6):
    t.tower(tx, T2, WALL_Z - 0.5, 3, 1.12, SLATE, 3)

# ================================================================ Pier Row's last finger: Wormwood Pier
# Condemned. The deck is going plank by plank and the far end is already in the water.
PX = 14.0
DECK = "SM_Prop_Camp_Wood_Floor_%02d"
c.put(DECK % 2, PX, -0.14, QUAY_Z - 3.0, yaw=90 + rng.uniform(-2, 2))
c.put(DECK % 3, PX + 0.2, -0.3, QUAY_Z - 8.6, yaw=90 + rng.uniform(-3, 3), roll=3.0)
c.put(DECK % 4, PX - 1.5, -0.2, QUAY_Z - 12.4, yaw=14, roll=-5)
c.put(DECK % 6, PX + 1.3, -0.62, QUAY_Z - 13.6, yaw=96, pitch=22)
c.put(DECK % 8, PX - 1.9, -0.34, QUAY_Z - 16.4, yaw=4, roll=6)
c.put(DECK % 3, PX - 0.2, -0.86, QUAY_Z - 20.6, yaw=88, pitch=7, roll=-6)
c.put(DECK % 8, PX + 1.0, -1.5, QUAY_Z - 25.2, yaw=-8, pitch=-24)
for i in range(10):
    zz = QUAY_Z - 1.2 - 2.7 * i
    for side in (-2.75, 2.75):
        if i > 5 and rng.random() < 0.35:
            continue
        c.put(BOLLARD, PX + side + rng.uniform(-0.15, 0.15), -1.5 - (rng.uniform(0.3, 1.3) if i > 3 else rng.uniform(0.0, 0.3)),
              zz, yaw=rng.uniform(0, 90), roll=rng.uniform(-9, 9), pitch=rng.uniform(-8, 8))
# barred at the root: two posts, a rail, a board nobody reads
for dx in (-2.6, 2.6):
    c.box(PX + dx - 0.08, 0, QUAY_Z + 0.25, PX + dx + 0.08, 1.25, QUAY_Z + 0.41, TIMBER_D)
c.box(PX - 2.7, 0.92, QUAY_Z + 0.3, PX + 2.7, 1.06, QUAY_Z + 0.36, PALE_WOOD, roll=1.5)
c.box(PX - 2.7, 0.42, QUAY_Z + 0.3, PX + 2.7, 0.54, QUAY_Z + 0.36, PALE_WOOD, roll=-2.0)
c.box(PX - 0.55, 0.58, QUAY_Z + 0.36, PX + 0.55, 0.98, QUAY_Z + 0.39, (0.70, 0.64, 0.50), roll=-3)
c.box(PX - 0.4, 0.62, QUAY_Z + 0.39, PX + 0.4, 0.94, QUAY_Z + 0.4, (0.50, 0.07, 0.05), roll=41)      # the Weighhouse's red stroke
# K33 the Widow's Grief: a hull gone over on her side under the finger
boat = c.prefabs["SM_Veh_SandBoat_01"]
c.prefabs["hull_only"] = dict(boat, parts=[p for p in boat["parts"] if "Sail" not in p["mesh"] and "Bags" not in p["mesh"]])
c.put("hull_only", PX + 5.4, WATER_Y - 0.55, QUAY_Z - 17.5, yaw=12, roll=57, scale=1.1)
c.place("wormwood.root", PX, 0, QUAY_Z + 1.8, "pier_head", site="K33")

# ================================================================ the Beaching Strand
SMALL = ["SM_Prop_Rock_Small_01", "SM_Prop_Rock_Small_02", "SM_Prop_Rock_Small_03", "SM_Prop_Rock_Small_04",
         "SM_Env_Rock_Small_03", "SM_Env_Rock_Small_04", "SM_Env_Rock_Small_05"]
PATCH = ["SM_Env_Rubble_Rocks_01", "SM_Env_Rubble_Rocks_02", "SM_Env_Rubble_Rocks_03"]
MEDIUM = ["SM_Env_Rock_Medium_01", "SM_Env_Rock_Medium_02", "SM_Env_Rock_Medium_03", "SM_Env_Rock_Medium_05"]
for _ in range(150):
    sx, sz = sr.uniform(BX0 + 6.5, BX1 - 1.0), sr.uniform(-27.5, QUAY_Z - 0.9)
    c.put(sr.choice(SMALL), sx, beach(sz) + 0.04, sz, yaw=sr.uniform(0, 360), scale=sr.uniform(0.8, 1.6), ghost=True)
for _ in range(70):
    sx, sz = sr.uniform(BX0 + 6.5, BX1 - 2.0), sr.uniform(-25.0, QUAY_Z - 1.4)
    c.put(sr.choice(PATCH), sx, beach(sz) + 0.02, sz, yaw=sr.uniform(0, 360), scale=sr.uniform(0.9, 1.5), pitch=2.5, ghost=True)
for _ in range(16):
    sx, sz = sr.uniform(BX0 + 8.0, BX1 - 4.0), sr.uniform(-31.0, -21.5)
    c.put(sr.choice(MEDIUM), sx, beach(sz) - 0.1, sz, yaw=sr.uniform(0, 360), scale=sr.uniform(0.7, 1.2))
for i in range(7):                                                  # a groyne of dumped stone off the slip's foot
    c.put(sr.choice(MEDIUM), BX0 + sr.uniform(-0.4, 0.9), beach(SLIP_Z - 1.4 * i) - 0.15, SLIP_Z - 0.6 - 1.4 * i,
          yaw=sr.uniform(0, 360), scale=sr.uniform(1.0, 1.5))
for i in range(9):                                                  # mooring stakes along the ebb
    sx = 40.0 + 8.2 * i + sr.uniform(-1.5, 1.5)
    c.put(BOLLARD, sx, -2.6 + sr.uniform(-0.2, 0.2), -26.5 + sr.uniform(-1.0, 1.0), yaw=sr.uniform(0, 90),
          roll=sr.uniform(-7, 7), pitch=sr.uniform(-7, 7))
c.place("slip.head", 33.0, 0, QUAY_Z + 1.6, "crossing")
c.place("slip.foot", 33.6, beach(SLIP_Z - 1.6), SLIP_Z - 1.6, "crossing")

# ---------------------------------------------------------------- K06 Harl's Yard
# A hull up on the blocks at the slip's foot, the shores under her, plank and a pitch fire.
HULL_X, HULL_Z = 45.2, -17.2
HULL_W, HULL_H, HULL_L = 1.7, 1.9, 2.5
HULL_Y = beach(HULL_Z) + 0.42                                      # the top of the keel blocks
c.put("SM_Prop_Rowboat_01", HULL_X, HULL_Y + 0.165 * HULL_H, HULL_Z, yaw=90, scale=(HULL_W, HULL_H, HULL_L), mat=PLAIN)
for dx in (-3.4, 0.0, 3.4):                                         # the keel blocks, cribbed
    for k in range(2):
        c.box(HULL_X + dx - 0.5 + 0.1 * k, beach(HULL_Z) - 0.3 + 0.36 * k, HULL_Z - 0.4, HULL_X + dx + 0.5 - 0.1 * k,
              beach(HULL_Z) + 0.06 + 0.36 * k, HULL_Z + 0.4, TIMBER_D if k else TIMBER, yaw=90 * k)
for dx in (-3.3, -1.1, 1.1, 3.3):                                   # the shores
    for side in (-1, 1):
        z0, z1 = HULL_Z + side * (1.12 * HULL_W + 1.25), HULL_Z + side * (1.12 * HULL_W - 0.12)
        c.ramp(HULL_X + dx, z0, HULL_X + dx, z1, beach(z0) + 0.05, HULL_Y + 1.35, 0.13, 0.13, PALE_WOOD)
for px_, pz_, n in ((38.6, -14.0, 7), (39.4, -15.7, 5), (51.6, -13.6, 6)):        # plank, stickered to season
    for k in range(n):
        c.put("SM_Gen_Prop_Plank_0%d" % (1 + k % 2), px_ + sr.uniform(-0.05, 0.05), beach(pz_) + 0.08 + 0.13 * k,
              pz_ + 0.3 * (k % 3) - 0.3, yaw=sr.uniform(-4, 4), ghost=True)
for dx in (-0.7, 0.7):                                              # the saw trestles and the baulk on them
    c.box(40.4 + dx - 0.05, beach(-18.4) - 0.1, -19.0, 40.4 + dx + 0.05, beach(-18.4) + 0.7, -17.8, TIMBER_D)
c.box(39.0, beach(-18.4) + 0.7, -18.62, 41.8, beach(-18.4) + 0.98, -18.3, PALE_WOOD, yaw=3)
OLD_X, OLD_Z = 38.4, -21.2                                          # what he took out of her hold, and didn't burn
for dx in (-0.8, 0.8):
    c.box(OLD_X + dx - 0.07, beach(OLD_Z) - 0.06, OLD_Z - 0.45, OLD_X + dx + 0.07, beach(OLD_Z) + 0.1, OLD_Z + 0.45, TIMBER)
for k in range(6):
    c.box(OLD_X - 1.3, beach(OLD_Z) + 0.1 + 0.062 * k, OLD_Z - 0.16 + 0.05 * (k % 3), OLD_X + 1.3,
          beach(OLD_Z) + 0.155 + 0.062 * k, OLD_Z + 0.16 + 0.05 * (k % 3), tone((0.13, 0.11, 0.10), 0.85, 1.25, sr),
          yaw=sr.uniform(-5, 5))
c.clue("planks", OLD_X, beach(OLD_Z), OLD_Z, "The planking out of her hold", lead="harls-yard", size=(2.8, 0.8, 0.9))
FIRE_X, FIRE_Z = 51.0, -15.6                                        # the pitch pot
c.put("SM_Prop_CampFire_01", FIRE_X, beach(FIRE_Z) - 0.05, FIRE_Z, ghost=True)
c.box(FIRE_X - 0.2, beach(FIRE_Z) + 0.3, FIRE_Z - 0.2, FIRE_X + 0.2, beach(FIRE_Z) + 0.62, FIRE_Z + 0.2, IRON, yaw=25)
c.box(FIRE_X - 0.13, beach(FIRE_Z) + 0.06, FIRE_Z - 0.13, FIRE_X + 0.13, beach(FIRE_Z) + 0.2, FIRE_Z + 0.13, EMBER, yaw=40, glow=4.0)
c.lamp(FIRE_X, beach(FIRE_Z) + 0.5, FIRE_Z, color=(1.0, 0.55, 0.25), energy=1.6, reach=5.0, shadow=False)
c.smoke(FIRE_X, beach(FIRE_Z) + 1.2, FIRE_Z, 0.6)
for i in range(5):                                                  # the timber pond: baulks floating in a boom
    c.box(47.0 + 1.1 * i, WATER_Y - 0.16, -30.5 - 0.3 * (i % 2), 47.36 + 1.1 * i, WATER_Y + 0.07, -26.4 + 0.5 * (i % 3),
          TIMBER, yaw=sr.uniform(-6, 6))
c.place("harls.yard", 41.4, beach(-13.0), -13.0, "yard", site="K06")
c.place("strand.west", 54.5, beach(-13.0), -13.0, "crossing")

# ---------------------------------------------------------------- boats on the shingle
for bx, bz, byaw, broll, bs in ((58.5, -17.8, 70, 9, 1.0), (61.4, -21.4, 112, -14, 1.25), (65.0, -13.5, 95, 171, 1.0),
                                (88.6, -19.4, 60, 12, 1.0), (93.0, -22.5, 130, -20, 1.1)):
    c.put("SM_Prop_Rowboat_01", bx, beach(bz) + (0.86 if abs(broll) > 90 else 0.2) * bs, bz, yaw=byaw, roll=broll, scale=bs, mat=PLAIN)
c.place("strand.mid", 71.0, beach(-16.9), -16.9, "crossing")

# ---------------------------------------------------------------- Tarry Jek's hide
# A boat turned over against the foot of the rise, a dead fire, a sack. You have to be looking.
JEK_X = 80.0
c.put("SM_Prop_Rowboat_01", JEK_X, beach(-13.9) + 0.72, -13.9, yaw=84, roll=142, mat=PLAIN)
c.put("SM_Prop_CampFire_01", JEK_X + 2.3, beach(-14.6) - 0.08, -14.6, ghost=True)
c.put(SACKS[0], JEK_X + 1.3, beach(-13.4), -13.4, yaw=40)
c.put(CRATES[0], JEK_X + 3.3, beach(-13.3), -13.3, yaw=12)
c.place("jeks.hide", JEK_X + 2.4, beach(-16.0), -16.0, "spot")

# ---------------------------------------------------------------- the Outfall
# The sewer's mouth in the foot of the rise, under the Drowned Hold, barred by its tide-grate.
OZ = QUAY_Z - 0.5                                                   # the dressed face
OW, OSPRING, OCROWN = 0.92, 0.42, 1.34
FACE = 2.75
c.box(OUT_X - FACE, -2.4, OZ + 0.07, OUT_X - OW, T1 + 0.5, QUAY_Z + 0.2, STONE_D)
c.box(OUT_X + OW, -2.4, OZ + 0.07, OUT_X + FACE, T1 + 0.5, QUAY_Z + 0.2, STONE_D)
c.box(OUT_X - OW, OCROWN, OZ + 0.07, OUT_X + OW, T1 + 0.5, QUAY_Z + 0.2, STONE_D)
cy, k = beach(OZ) - 0.35, 0
while cy < T1 + 0.4:                                                # dressed courses, breaking joint
    cx = OUT_X - FACE - (0.5 if k % 2 else 0.0)
    while cx < OUT_X + FACE:
        x0, x1 = max(cx, OUT_X - FACE), min(cx + 1.0, OUT_X + FACE)
        mouth = abs((x0 + x1) / 2 - OUT_X) < OW + 0.42 and cy + 0.24 < OCROWN + 0.35
        if x1 - x0 > 0.25 and not mouth:
            c.box(x0 + 0.015, cy + 0.015, OZ - sr.uniform(0.0, 0.05), x1 - 0.015, cy + 0.465, OZ + 0.1,
                  tone(STONE, 0.93, 1.1, sr))
        cx += 1.0
    cy += 0.48
    k += 1
c.box(OUT_X - OW, -2.4, QUAY_Z + 0.02, OUT_X + OW, OCROWN, QUAY_Z + 0.3, DARK)
for side in (-1, 1):                                                # the haunches of the arch
    c.box(OUT_X + side * OW - 0.42, OCROWN - 0.42, OZ + 0.02, OUT_X + side * OW + 0.42, OCROWN + 0.42, QUAY_Z + 0.1, STONE,
          roll=45)
for i in range(9):                                                  # and its ring
    a = math.radians(180.0 * i / 8)
    vx, vy = OUT_X + (OW + 0.14) * math.cos(a), OSPRING + (OCROWN - OSPRING + 0.14) * math.sin(a)
    c.box(vx - 0.17, vy - 0.2, OZ - 0.07, vx + 0.17, vy + 0.2, OZ + 0.05,
          tuple(v * (1.12 if i % 2 else 0.98) for v in STONE), roll=90 - 180.0 * i / 8)
for side in (-1, 1):
    c.box(OUT_X + side * (OW + 0.14) - 0.17, beach(OZ) - 0.3, OZ - 0.07, OUT_X + side * (OW + 0.14) + 0.17, OSPRING - 0.2,
          OZ + 0.05, tuple(v * 1.06 for v in STONE))
GH = OCROWN - beach(OZ) + 0.25                                      # the grate, standing in the mouth
c.put("SM_Env_Floor_Grate_01", OUT_X, beach(OZ) - 0.2 + GH / 2, OZ + 0.2, pitch=90, scale=(2.0 * OW / 5.24, 0.45, GH / 5.16))
for dx, top, drop in ((-0.62, 1.0, 0.7), (-0.3, 1.2, 1.1), (0.04, 1.25, 0.55), (0.36, 1.15, 0.95), (0.66, 0.9, 0.6)):
    c.box(OUT_X + dx - 0.03, top - drop, OZ + 0.03, OUT_X + dx + 0.03, top, OZ + 0.06, (0.27, 0.13, 0.07))            # the rust on its bars
c.box(OUT_X - 0.5, beach(OZ) - 0.08, OZ - 0.9, OUT_X + 0.5, beach(OZ) + 0.012, OZ + 0.1, MUD)            # what it lets go
c.ramp(OUT_X + 0.2, SH_Z1, OUT_X, OZ - 0.8, SH_Y1 + 0.012, beach(OZ - 0.8) + 0.012, 0.9, 0.05, MUD)
c.ramp(OUT_X + 1.1, -31.0, OUT_X + 0.2, SH_Z1, beach(-31.0) + 0.012, SH_Y1 + 0.012, 1.5, 0.05, (0.15, 0.14, 0.125))
c.place("outfall", OUT_X, beach(OZ - 2.2), OZ - 2.2, "spot", site="outfall", yaw=0)
c.clue("grate", OUT_X, beach(OZ) - 0.05, OZ - 0.1, "The Outfall", lead="the-outfall", size=(2.3, GH + 0.2, 0.3), yaw=180)
# ...and once you have leaned on it, the way in
c.door("outfall", OUT_X, beach(OZ) - 0.05, OZ - 0.1, 180, to="outfall", at="grate", label="In through the grate",
       after="the-outfall", over="grate", wide=2.3, tall=GH + 0.2,
       says="The bars are sawn through and set back in rust-paste. Not a grate. A door.",
       # Gabri's ember, handed in through the bars the first time you go under. The two lines are the
       # sim's own (kGabriEmberBeat and kGabriEmberLine in sim/dungeon.hpp): change them there, change them here
       gives="ember", beat=["GABRI'S AT THE BARS. HE PUTS A SHUTTERED LANTERN IN YOUR HAND, LIT OFF THE FLAME.",
                            "FOR THE THIN FELLOW. OPEN IT IN HIS FACE."])

# where the strand ends: the rise runs out into the water in a litter of its own stone
for px_, pz_, kind, ps, pyaw, sink in ((BX1 - 1.5, QUAY_Z - 3.4, 3, 1.0, 20, 0.9), (BX1 + 1.5, QUAY_Z - 9.0, 2, 1.3, 75, 1.6),
                                      (BX1 + 3.0, QUAY_Z - 17.0, 1, 1.4, 200, 1.9), (BX1 + 1.0, QUAY_Z - 24.0, 3, 1.3, 110, 2.6),
                                      (BX1 + 6.0, QUAY_Z - 30.0, 2, 1.5, 10, 3.4), (BX1 + 8.5, QUAY_Z - 5.0, 1, 1.5, 150, 1.4)):
    c.put("SM_Env_RockPile_0%d" % kind, px_, -sink, pz_, yaw=pyaw, scale=ps, mat=GREY)
for px_, pz_, kind, ps, pyaw in ((52.0, -29.0, 2, 0.55, 30), (68.5, -27.6, 3, 0.6, 140), (77.0, -30.5, 1, 0.5, 250),
                                 (90.5, -28.2, 2, 0.6, 80), (106.0, -27.4, 3, 0.7, 300)):      # reefs along the ebb
    top = {1: 5.36, 2: 4.9, 3: 4.5}[kind] * ps
    c.put("SM_Env_RockPile_0%d" % kind, px_, WATER_Y + sr.uniform(0.25, 0.6) - top, pz_, yaw=pyaw, scale=ps, mat=GREY)

# ================================================================ the Gullet
# Crooked alleys on the rise, half the doors nailed shut and not a lamp in it.
GUL = [TERRA, TERRA, TERRA_L]


def board(fr, n=3):
    """Nail a house's street door shut (a house built front "x": its door is on local +x)."""
    wx, wy, wz = fr.at(1.76, 0, 0)
    out = -1.0 if math.cos(math.radians(fr.yaw)) < 0 else 1.0       # which way the door looks along z
    r = math.radians(fr.yaw)
    out = 1.0 if -math.sin(r) > 0 else -1.0
    for k in range(n):
        yy = wy + 0.55 + 0.55 * k + rng.uniform(-0.08, 0.08)
        c.box(wx - 0.72, yy - 0.09, wz + out * 0.02, wx + 0.72, yy + 0.09, wz + out * 0.08,
              tone(PALE_WOOD, 0.85, 1.1, rng), roll=rng.uniform(-14, 14))


for hx, kind, top, s, shut in ((73.6, "jetty", "small", 1.0, True), (80.6, "rock", "tall", 1.03, False),
                               (87.8, "jetty", None, 0.98, True)):                 # the seaward side
    fr = t.frame(hx, T1, SLOT0 - 0.05 - 5.43 * s / 2, face("s") + rng.uniform(-3, 3), s, rng.choice(GUL))
    stack(fr, kind, "x", top, chimney=False)
    if shut:
        board(fr)
fr = t.frame(73.6, T1, SLOT1 + 0.05 + 5.43 / 2, face("n") + rng.uniform(-3, 3), 1.0, TERRA)   # the landward side
stack(fr, "jetty", "x", "small", chimney=False)
board(fr)
fr = t.frame(79.6, T1, SLOT1 + 0.05 + 6.86 / 2, face("n", "z") + rng.uniform(-2, 2), 1.0, TERRA_L)
_p0, _s0 = len(c.placements), len(c.smokes)
stack(fr, "jetty", "z", "tall", chimney=False)
del c.placements[_p0:], c.smokes[_s0:]                              # ... and down it comes: this lot is Mag's ruin (below)
fr = t.frame(89.2, T1, SLOT1 + 0.05 + 5.43 / 2, face("n") + rng.uniform(-3, 3), 1.0, TERRA)
stack(fr, "rock", "x", "small", chimney=False)
board(fr, 2)
row(66.8, 150, 10.4, "n", T1, UP, GUL)                              # the back lane's far side, and on east
row(119.5, 150, -11.2, "n", T1, UP, GUL)
# the back lane's west end: the old wall, and the gap in it the Netters' back lane comes out of
for wz, ws in ((3.95, 0.5), (9.25, 0.44)):
    c.put("SM_Bld_Ruin_Wall_Broken_01", 67.5, T1 - 0.1, wz, yaw=90, scale=(ws, 0.8, 1))
c.box(60.0, T1 - 0.02, 5.2, 67.6, T1 + 0.03, 8.0, (0.20, 0.185, 0.165))                              # the mud through it
c.box(61.0, T1, 2.6, 67.2, T1 + 2.3, 5.2, (0.27, 0.26, 0.25))                                        # the yard walls it runs between
c.box(61.0, T1, 8.0, 67.2, T1 + 2.3, 10.4, (0.27, 0.26, 0.25))
c.box(61.0, T1, 5.2, 61.3, T1 + 2.3, 8.0, (0.16, 0.155, 0.15))                                       # ... and turns behind
c.door("netters", 66.4, T1, 6.6, 90, to="netters", at="lane", label="The Netters' back lane", leads=["family-door"],
       wide=2.8, tall=3.2, walk=True)
c.place("netters.lane", 70.4, T1, 6.6, "spawn", yaw=-90)
c.put("SM_Bld_Ruin_Wall_01", 113.4, T1 - 0.1, 8.2, yaw=90, scale=(0.9, 0.9, 1))   # ... and its east, past the Hold: half of it's the goat pen's gate now
c.put("SM_Bld_Ruin_Wall_Broken_01", 84.0, T1 - 0.1, 9.2, yaw=4, scale=(0.7, 0.55, 1))                   # what is left of a yard wall
for rx, rz, k in ((77.2, -4.2, "SM_Env_Rubble_Slab_02"), (86.4, 0.4, "SM_Env_Rubble_Slab_03"), (83.2, 6.4, "SM_Env_Rubble_Slab_01"),
                  (94.2, -9.6, "SM_Env_Rubble_Slab_03"), (72.0, 6.2, "SM_Env_Rubble_Slab_02")):
    c.put(k, rx, T1 - 0.02, rz, yaw=rng.uniform(0, 360), ghost=True)
for rx, rz in ((78.4, -6.0), (90.6, -3.4), (84.4, 2.8), (76.0, 8.8), (92.4, 7.4), (95.0, -2.0), (70.4, 4.6)):
    c.put(rng.choice(["SM_Env_Rubble_Tile_01", "SM_Env_Rubble_Tile_02", "SM_Env_Rubble_Tile_03", "SM_Env_Rubble_Slab_05"]),
          rx, T1, rz, yaw=rng.uniform(0, 360), ghost=True)
heap(88.6, 7.6, 3, 1.0, T1, CRATES + SACKS)
c.put("SM_Prop_Dwarf_Chair_Bench_Broken_01", 78.8, T1, 4.9, yaw=200)
c.put("SM_Bld_Leanto_01", 74.2, T1, 8.9, yaw=90)
c.place("gullet.foot", RAMP0 - 1.5, 0, GULLET_Z, "crossing", site="gullet")
c.place("gullet.head", RAMP1 + 2.0, T1, GULLET_Z, "crossing", site="gullet")
c.place("gullet.back", 84.0, T1, 6.6, "crossing", site="gullet")

# ---------------------------------------------------------------- doors off the short list
# Rooms out of tools/interiors.py, each behind a house the rows had already rolled: only the door is
# new. Two on the ground row behind the working yards, two on the back lane's far side.
# (the house's door as the row put it, its tier, and the line its row is built to)
for key, site, to, label, hx, hz, hy, line in (
        ("fenners", "K15", "fenners_pawn", "Fenner's Pawn", 42.21, 11.59, 0, 10.0),
        ("longstore", "K29", "long_store", "The Long Store", 35.55, 11.24, 0, 10.0),
        ("rows", "K19", "the_rows", "The Rows", 77.21, 11.81, T1, 10.4),
        ("bathhouse", "K18", "squalls_bathhouse", "Squall's Bathhouse", 30.31, 11.2, 0, 10.0),
        ("slopchest", "K28", "slop_chest", "The Slop-Chest", 70.21, 11.74, T1, 10.4)):      # not the next one east: a ruin wall stands across that door
    c.place(key + ".door", hx, hy, min(hz - 1.7, line - 0.7), "door", site=site)
    c.door(key, hx, hy, hz - 0.7, 180, to=to, at="door", label=label, wide=1.4, tall=2.4)

# ================================================================ K13 the Drowned Hold
# Condemned these nine years, officially empty, and going into the water a course at a time.
HX0, HX1, HZ0, HZ1 = 96.0, 112.0, -11.5, 1.6
HEAVE = 5.0 * 0.96                                                  # its walls' height
RW = "SM_Bld_Ruin_Wall_01"
RWB = "SM_Bld_Ruin_Wall_Broken_01"
c.box(HX0 + 0.3, T1 - 0.02, HZ0 + 0.3, HX1 - 0.3, T1 + HEAVE + 0.6, HZ1 - 0.3, DARK)
n = 3
for i in range(n):                                                  # south and north walls
    wx = HX0 + (HX1 - HX0) * (i + 0.5) / n
    c.put(RW, wx, T1 - 0.1, HZ1, scale=((HX1 - HX0) / n / 5.04, 1.0, 1))
    c.put(RWB if i == 0 else RW, wx, T1 - 0.55 - 0.2 * (n - 1 - i), HZ0, yaw=180, pitch=5.0 - 1.5 * i,
          scale=((HX1 - HX0) / n / 5.04, 1.0, 1))
for i in range(n):                                                  # west and east
    wz = HZ0 + (HZ1 - HZ0) * (i + 0.5) / n
    c.put(RW, HX0, T1 - 0.1 - 0.12 * (n - 1 - i), wz, yaw=90, scale=((HZ1 - HZ0) / n / 5.04, 1.0, 1))
    c.put(RW, HX1, T1 - 0.1, wz, yaw=90, scale=((HZ1 - HZ0) / n / 5.04, 1.0, 1))
RIDGE_Z = (HZ0 + HZ1) / 2
EAVE = T1 + HEAVE - 0.15
SLOPE = math.hypot((HZ1 - HZ0) / 2 + 0.6, 3.5)
ANG = math.degrees(math.atan2(3.5, (HZ1 - HZ0) / 2 + 0.6))
ROOF = (0.16, 0.165, 0.185)
c.box(HX0 - 0.5, EAVE + 1.75 - 0.11, RIDGE_Z + ((HZ1 - HZ0) / 2 + 0.6) / 2 - SLOPE / 2, HX1 + 0.5, EAVE + 1.75 + 0.11,
      RIDGE_Z + ((HZ1 - HZ0) / 2 + 0.6) / 2 + SLOPE / 2, ROOF, pitch=ANG)                     # the landward slope, whole
NM = RIDGE_Z - ((HZ1 - HZ0) / 2 + 0.6) / 2
c.box(HX0 + 8.2, EAVE + 1.75 - 0.11, NM - SLOPE / 2, HX1 + 0.5, EAVE + 1.75 + 0.11, NM + SLOPE / 2, ROOF, pitch=-ANG)
c.box(HX0 - 0.5, EAVE + 1.1 - 0.11, NM - 0.3 - SLOPE / 2, HX0 + 7.4, EAVE + 1.1 + 0.11, NM - 0.3 + SLOPE / 2,
      tuple(v * 0.9 for v in ROOF), pitch=-ANG - 7, roll=-4)                                    # the seaward slope, going
for gx in (HX0, HX1):                                               # the gables
    for k, (half, y0, y1) in enumerate(((5.2, 0.0, 1.2), (3.5, 1.2, 2.3), (1.8, 2.3, 3.2))):
        c.box(gx - 0.28, EAVE + y0, RIDGE_Z - half, gx + 0.28, EAVE + y1, RIDGE_Z + half, tuple(v * (0.95 + 0.05 * k) for v in STONE_D))
c.put("SM_Bld_Ruin_Tower_Broken_01", HX1 + 2.7, T1 - 0.3, HZ0 + 2.9, yaw=90, scale=0.9)            # the hoist tower
# the cart doors on the Gullet side, nailed, and the door round the back that isn't
c.box(HX0 - 0.42, T1, GULLET_Z - 1.75, HX0 - 0.3, T1 + 3.5, GULLET_Z + 1.75, TIMBER_D)
c.box(HX0 - 0.5, T1 + 3.5, GULLET_Z - 2.0, HX0 - 0.28, T1 + 3.82, GULLET_Z + 2.0, TIMBER)
for side in (-1, 1):
    c.box(HX0 - 0.5, T1, GULLET_Z + side * 1.88 - 0.13, HX0 - 0.28, T1 + 3.5, GULLET_Z + side * 1.88 + 0.13, TIMBER)
c.box(HX0 - 0.44, T1, GULLET_Z - 0.02, HX0 - 0.42, T1 + 3.5, GULLET_Z + 0.02, DARK)
for k, (yy, tilt) in enumerate(((0.9, 9), (1.9, -13), (2.8, 6))):
    c.box(HX0 - 0.5, T1 + yy - 0.11, GULLET_Z - 1.7, HX0 - 0.43, T1 + yy + 0.11, GULLET_Z + 1.7, PALE_WOOD, pitch=tilt)
c.box(HX0 - 0.46, T1, GULLET_Z - 1.5, HX0 - 0.43, T1 + 0.035, GULLET_Z + 1.5, EMBER, glow=2.6)      # light under them
c.lamp(HX0 - 0.9, T1 + 0.2, GULLET_Z, color=(1.0, 0.62, 0.30), energy=0.7, reach=3.2, shadow=False)
SD_X = 102.4                                                        # the back door
c.box(SD_X - 0.6, T1, HZ1 + 0.3, SD_X + 0.6, T1 + 2.2, HZ1 + 0.42, TIMBER_D)
c.box(SD_X - 0.75, T1 + 2.2, HZ1 + 0.28, SD_X + 0.75, T1 + 2.42, HZ1 + 0.48, TIMBER)
for side in (-1, 1):
    c.box(SD_X + side * 0.68 - 0.08, T1, HZ1 + 0.28, SD_X + side * 0.68 + 0.08, T1 + 2.2, HZ1 + 0.48, TIMBER)
c.box(SD_X - 0.5, T1, HZ1 + 0.42, SD_X + 0.5, T1 + 0.03, HZ1 + 0.45, EMBER, glow=2.6)
c.lamp(SD_X, T1 + 0.2, HZ1 + 0.9, color=(1.0, 0.62, 0.30), energy=0.7, reach=3.2, shadow=False)
c.put("SM_Env_Rubble_Slab_02", 107.6, T1, 3.4, yaw=35)
heap(109.6, 6.4, 3, 1.0, T1, CRATES)
c.place("hold.doors", HX0 - 2.4, T1, GULLET_Z, "door", site="K13")
c.clue("cartdoors", HX0 - 0.6, T1, GULLET_Z, "The cart doors", size=(3.4, 3.0, 0.4), yaw=-90,
       see="Cart doors, twice your height, spiked shut from the outside. The spike heads have rusted into the wood. "
           "Nobody has drawn them in years. Low on the left leaf a plank has sprung and left a split you can get three "
           "fingers into, and no more. Somewhere behind it a lamp is burning. The air that comes out of the split is "
           "cold, and it has been a warm evening.")
c.door("hold", SD_X, T1, HZ1 + 0.5, 0, to="drowned_hold", at="door", label="The Drowned Hold", leads=["drowned-hold"],
       wide=1.3, tall=2.3)
c.place("hold.corner", HX0 - 1.9, T1, HZ1 + 2.2, "crossing")
c.place("hold.back", SD_X, T1, HZ1 + 2.6, "door", site="K13")
c.place("hold.overlook", 93.6, T1, -10.2, "spot", site="K13")

# ================================================================ dressing, and what light there is
for lx in (7.0, 21.0, 34.5):
    post(lx, 0, QUAY_Z + 1.2, 0)
post(44.0, 0, 0.4, 180)
x = 4.0
while x <= 62:
    if not (SLIP0 - 1 < x < SLIP1 + 1) and abs(x - PX) > 3.5:
        c.put(BOLLARD, x, -1.45, QUAY_Z + 0.55, yaw=rng.uniform(0, 90), roll=rng.uniform(-3, 3))
    x += 6.0
heap(7.6, -9.4, 5, 1.8)
heap(24.4, -9.8, 6, 2.0)
heap(27.8, -1.2, 4, 1.4)
heap(58.6, -8.4, 3, 1.3)
c.put("SM_Prop_Cart_01", 19.6, 0, -8.0, yaw=-70)
c.put("SM_Prop_Crate_Stack_01", 10.8, 0, -0.6, yaw=12)
c.put("SM_Prop_Rowboat_01", 8.4, WATER_Y - 0.28, -15.0, yaw=96, mat=PLAIN)
c.put("SM_Prop_Rowboat_01", 24.0, WATER_Y - 0.28, -14.6, yaw=80, mat=PLAIN)
c.put("SM_Prop_Rowboat_01", 63.4, 0.86, -9.6, yaw=20, roll=176, mat=PLAIN)
c.put("SM_Veh_SandBoat_02", -4.0, WATER_Y - 0.85, -46.0, yaw=62, scale=1.4)
c.put("SM_Veh_SandBoat_01", 62.0, WATER_Y - 0.75, -70.0, yaw=140, scale=1.3)
c.put("SM_Gen_Prop_Rope_03", 36.6, 0.05, -10.4, ghost=True)

# ================================================================ who is out at the east end
HERO = "Chr_FantasyHero_Preset_%d"
SKIN = "PolygonFantasyHero_Texture_%s"
WATCH = "SM_Chr_Soldier_0%d_Black"
GOODWIFE, GOODMAN = "SM_Gen_Chr_Peasent_Female_01", "SM_Gen_Chr_Peasent_Male_01"

# the King's Bond: two spears on the gate, and the bondsman in the crown's red where he can be seen
c.person(WATCH % 1, BGATE - 2.5, 0, BOND_Z - 1.6, yaw=0, clip="stand", job="watch", call="Watchman")
c.person(WATCH % 2, BGATE + 2.1, 0, BOND_Z - 1.6, yaw=0, clip="stand", job="watch", call="Watchman")
c.person(HERO % 50, BGATE - 0.3, 0, BOND_Z - 2.5, face=(6.0, -5.0), clip="stand", skin=SKIN % "02_A", name="Bondsman Grieve",
         who="grieve", job="trade", call="Bondsman")

# the Wrackhouse: Dagny at the sorting board, somebody with a find to sell
c.person(HERO % 113, SBX + 0.1, 0, SBZ + 1.0, yaw=0, clip="idle_look", skin=SKIN % "04_A", name="Dagny", who="dagny",
         job="trade", call="Wrack-buyer")
c.person(GOODMAN, SBX - 0.6, 0, SBZ - 1.5, face=(SBX, SBZ), job="wastrel", call="Mudlark")

# Kennel Row: the old man on his bench
c.person(HERO % 21, COBB_X - 0.15, 0, KZ0 - 0.9, yaw=0, clip="sit", seated=True, skin=SKIN % "04_A", name="Old Cobb", who="cobb",
         job="trade", call="Rat-catcher")

# Harl's Yard: Harl under his hull, a hand at the trestles
c.person(HERO % 20, 43.0, beach(-14.6), -14.6, face=(HULL_X, HULL_Z), clip="stand", skin=SKIN % "04_B", name="Harl", who="harl",
         job="maritime", call="Shipwright")
c.person(GOODMAN, 40.3, beach(-17.4), -17.3, face=(40.4, -18.4), job="serf", call="Yard hand")

# the strand: Tarry Jek behind his boat
c.person(HERO % 115, JEK_X + 1.6, beach(-15.0), -15.0, face=(JEK_X + 6.0, -22.0), clip="idle_look", skin=SKIN % "04_C",
         name="Tarry Jek", who="jek", job="wastrel", call="Mudlark")

# the Gullet: Mad Tolley, where he can see the Hold's back door
c.person(HERO % 31, 99.2, T1, 6.2, face=(SD_X, HZ1), clip="idle_look", skin=SKIN % "04_A", name="Mad Tolley", who="tolley",
         job="wastrel", call="Beggar")
c.person(GOODWIFE, 81.8, T1, 5.4, face=(84.0, -4.0), job="wastrel", call="Gullet woman")
# Finch, at the hut against the old wall he shares, keeping himself to himself (game/tenant.gd takes him out of it)
c.person(HERO % 9, 75.6, T1, 7.3, face=(79.0, 2.0), clip="idle_look", skin=SKIN % "04_C", name="Finch", who="finch",
         job="wastrel", call="Quiet tenant", bare=("Attach", "Torso", "Leg", "Hips_", "ArmLower", "ArmUpper", "Hand", "HeadCoverings"),
         wear=("Chr_Torso_Male_21", "Chr_Hips_Male_11", "Chr_LegLeft_Male_11", "Chr_LegRight_Male_11",
               "Chr_ArmUpperLeft_Male_04", "Chr_ArmUpperRight_Male_04", "Chr_ArmLowerLeft_Male_04",
               "Chr_ArmLowerRight_Male_04", "Chr_HandLeft_Male_01", "Chr_HandRight_Male_01"),     # a shirt, slops, no iron on him
         hours=(3, 22))                                                                           # ten till three he's in the Gull's corner

# and the quay: a carter, hands, a sailor with nothing better to look at than the Bond
c.person(GOODMAN, 21.4, 0, -9.0, face=(19.6, -8.0), job="serf", call="Carter's man")
c.person(HERO % 8, 26.6, 0, -9.0, face=(17.0, 2.0), clip="idle_look", job="maritime", call="Sailor")
c.person(HERO % 46, 9.2, 0, -8.2, face=(7.6, -9.4), job="serf", call="Stevedore")

# ================================================================ eyes
c.camera("through the gate", [4.6, 1.7, -5.0], [40.0, 2.4, -3.0], 66)
c.camera("the king's bond", [10.2, 1.7, -8.6], [BGATE + 1.0, 3.4, BOND_Z], 62)
c.camera("wormwood pier", [9.0, 1.7, -10.2], [PX + 3.0, -0.6, -27.0], 62)
c.camera("the wrackhouse", [42.6, 1.7, -7.6], [WX + 1.0, 2.0, 1.0], 62)
c.camera("kennel row", [47.6, 1.7, -6.4], [54.0, 0.8, 4.6], 62)
c.camera("harl's yard", [36.4, 1.1, -12.9], [HULL_X + 1.5, 1.0, HULL_Z + 0.4], 62)
c.camera("the strand", [55.0, 1.2, -21.0], [100.0, 1.6, -13.0], 62)
c.camera("the outfall", [97.6, 0.6, -19.2], [OUT_X + 0.4, 1.3, QUAY_Z], 60)
c.camera("the gullet's mouth", [57.0, 1.7, -6.6], [RAMP1, T1 + 2.2, GULLET_Z], 60)
c.camera("the gullet", [RAMP1 + 0.6, T1 + 1.7, GULLET_Z + 0.2], [HX0, T1 + 2.4, GULLET_Z], 62)
c.camera("the drowned hold", [89.6, T1 + 1.7, 7.4], [HX0 + 9.0, T1 + 4.2, HZ1 - 4.0], 66)
c.camera("the netters lane", [78.0, T1 + 1.7, 6.9], [66.0, T1 + 1.4, 6.6], 60)
c.camera("the hold from the strand", [84.0, 0.7, -25.5], [HX0 + 7.0, T1 + 3.5, HZ0 + 3.0], 62)
c.camera("the tarwalk west", [58.0, 1.75, -7.0], [8.0, 3.0, -3.0], 62)
c.camera("overview", [20.0, 34.0, -70.0], [62.0, 0.0, 4.0], 55)
c.camera("overview east", [128.0, 26.0, -52.0], [84.0, 0.0, -2.0], 55)
# ================================================================ C4 the Gullet's roofless ruin
# Where a landward house stood (the dice still roll it; it's taken down again). Three squatters, a
# fire, and Mag, who is paid in good-days.
from interiors import plain  # noqa: E402
RUX, RUZ = 79.6, 0.58
CHAR, RSTRAW, RSTONE = (0.17, 0.14, 0.115), (0.50, 0.44, 0.27), (0.30, 0.29, 0.27)
c.put(RW, RUX, T1 - 0.1, 3.8, scale=(1.05, 0.8, 1))
c.put(RW, 77.15, T1 - 0.1, RUZ, yaw=90, scale=(1.3, 0.9, 1))
c.put(RWB, 82.05, T1 - 0.1, RUZ, yaw=90, scale=(1.3, 0.7, 1))
c.put(RWB, 78.0, T1 - 0.1, -2.65, scale=(0.42, 0.45, 1))                               # what's left of the front, either side of the door
c.put(RWB, 81.6, T1 - 0.1, -2.65, yaw=180, scale=(0.28, 0.3, 1))
for dx in (79.02, 80.8):
    c.box(dx, T1, -2.8, dx + 0.18, T1 + 2.1 - (dx - 79.0) * 0.3, -2.56, CHAR)
c.box(79.3, T1, -1.9, 81.2, T1 + 0.16, -1.72, CHAR, yaw=24)                             # the lintel, where it came down
c.box(77.45, T1 - 0.02, -2.4, 81.75, T1 + 0.03, 3.5, (0.2, 0.185, 0.165))
for px in (77.6, 79.5):                                                                 # a scrap of roof in the dry corner
    c.box(px - 0.05, T1, 1.85, px + 0.05, T1 + 1.36, 1.95, CHAR)
for k in range(5):
    if k != 3:
        c.box(77.45 + k * 0.42, T1 + 1.66, 1.8, 77.83 + k * 0.42, T1 + 1.7, 3.7, (0.24 + k * 0.01, 0.19, 0.13), pitch=-20)
for x0, z0, x1, z1 in ((77.5, 2.1, 78.35, 3.5), (80.5, 2.55, 81.75, 3.35), (80.85, -1.9, 81.7, -0.5)):   # three pallets
    c.box(x0, T1, z0, x1, T1 + 0.12, z1, RSTRAW)
    if x1 - x0 > z1 - z0:
        c.box(x0 + 0.3, T1 + 0.12, z0 + 0.03, x1 - 0.03, T1 + 0.16, z1 - 0.03, (0.26, 0.24, 0.27))
    else:
        c.box(x0 + 0.03, T1 + 0.12, z0 + 0.03, x1 - 0.03, T1 + 0.16, z1 - 0.35, (0.27, 0.22, 0.2))
c.put("SM_Prop_CampFire_01", 79.7, T1, 0.5)
c.lamp(79.7, T1 + 0.6, 0.5, color=(1.0, 0.6, 0.32), energy=2.2, reach=6.5)
c.smoke(79.7, T1 + 1.2, 0.5, size=0.8)
c.box(79.45, T1, 1.45, 79.95, T1 + 0.42, 1.9, RSTONE)                                   # her seat, and one other
c.box(78.2, T1, 0.0, 78.65, T1 + 0.4, 0.45, RSTONE, yaw=15)
c.box(78.55, T1, 3.15, 78.9, T1 + 0.4, 3.5, (0.45, 0.30, 0.20))                         # the crock the good-days go in
c.box(78.53, T1 + 0.4, 3.13, 78.92, T1 + 0.43, 3.52, (0.25, 0.18, 0.12))
c.stash("mags_crock", "Mag's crock", 78.72, T1, 3.32, size=(0.42, 0.46, 0.42), items=["bottle", "flower"], coin=5,
        room="east_end")                                                              # it's hers: lifting it is lifting
c.put("SM_Env_Rubble_Slab_02", 81.2, T1, 1.6, yaw=40, scale=0.45)
c.person(HERO % 89, 79.7, T1, 1.62, face=(79.8, -4.0), clip="sit", seated=True, name="Gullet Mag", who="mag", job="wastrel",
         call="Old woman", night=((77.92, 2.8), (79.7, 0.5), (22, 5)), **plain("f", "03_A"))
c.person(GOODMAN, 78.43, T1, 0.22, face=(79.7, 0.5), clip="sit", seated=True, job="wastrel", call="Squatter",
         night=((81.1, 2.95), (79.7, 0.5), (22, 5)))
c.person(GOODWIFE, 80.9, T1, 0.9, face=(79.7, 0.5), job="wastrel", call="Squatter", night=((81.28, -1.2), (79.7, 0.5), (23, 5)))
c.camera("mags ruin", [79.9, T1 + 1.7, -6.2], [79.7, T1 + 0.9, 1.0], 62)

# ================================================================ Herdis's goat pen
# East of the compounds, through what used to be the lane's end wall. Four goats (shut in today),
# and a lean-to against the row that she calls a house.
GX0, GX1, GZ0, GZ1 = 113.4, 122.0, 1.75, 10.75
GWOOD, GPLANK = (0.30, 0.22, 0.14), (0.36, 0.27, 0.18)
c.put(RW, 115.65, T1 - 0.1, GZ0, scale=(0.9, 0.6, 1))                                   # the old compound's walls close it
c.put(RW, 120.0, T1 - 0.1, GZ0, yaw=180, scale=(0.9, 0.6, 1))
for rz in (3.9, 8.2):
    c.put(RW, GX1, T1 - 0.1, rz, yaw=90, scale=(0.9, 0.6, 1))
c.put(RWB, 119.45, T1 - 0.1, 10.7, scale=(0.3, 0.6, 1))
c.put(RWB, GX0, T1 - 0.1, 5.2, yaw=90, scale=(0.3, 0.6, 1))                             # the stub the gate hangs off
c.put("SM_Prop_Fence_01", GX0, T1, 1.65, yaw=-90, scale=(1, 0.8, 1))
for gz in (3.2, 4.33):
    c.box(GX0 - 0.08, T1, gz, GX0 + 0.08, T1 + 1.5, gz + 0.16, GWOOD)
for y in (0.3, 0.6, 0.9):                                                               # the gate, stood open
    c.box(GX0 + 0.15, T1 + y, 4.5, GX0 + 1.3, T1 + y + 0.07, 4.56, GWOOD)
for gx in (GX0 + 0.15, GX0 + 0.7, GX0 + 1.24):
    c.box(gx, T1 + 0.1, 4.49, gx + 0.06, T1 + 1.05, 4.57, GWOOD)
c.box(GX0 + 0.3, T1 - 0.02, GZ0 + 0.35, GX1 - 0.3, T1 + 0.025, GZ1 - 0.1, (0.24, 0.21, 0.16))
IFX = 117.4                                                                             # the goats' side of it, and the hurdle
for fz in (2.1, 3.69, 5.28, 8.0):
    c.put("SM_Prop_Fence_01", IFX, T1, fz, yaw=-90, scale=(1, 0.75, 1))
c.box(IFX - 0.06, T1, 9.59, IFX + 0.06, T1 + 1.15, GZ1, GWOOD)
for y in (0.3, 0.6, 0.9):
    c.box(IFX - 0.03, T1 + y, 6.9, IFX + 0.03, T1 + y + 0.07, 7.98, GWOOD)
for hz in (6.87, 7.43, 7.95):
    c.box(IFX - 0.04, T1 + 0.0, hz, IFX + 0.04, T1 + 1.1, hz + 0.07, GWOOD)
c.box(IFX - 0.07, T1 + 0.92, 7.9, IFX + 0.07, T1 + 1.0, 8.06, (0.12, 0.12, 0.13), metal=True)   # the latch
c.box(IFX + 0.5, T1 + 0.02, 3.7, GX1 - 1.2, T1 + 0.05, 6.4, RSTRAW, yaw=7)
c.box(IFX + 1.6, T1 + 0.02, 6.0, GX1 - 0.5, T1 + 0.045, 7.9, (0.46, 0.41, 0.25), yaw=-12)
c.box(118.9, T1, 2.15, 121.5, T1 + 1.2, 3.5, GPLANK)                                    # the goat shed, shut
c.box(118.75, T1 + 1.2, 2.05, 121.65, T1 + 1.28, 3.7, (0.2, 0.16, 0.12))
c.box(119.8, T1 + 0.05, 3.5, 120.6, T1 + 1.05, 3.54, (0.26, 0.19, 0.12))
c.box(119.7, T1 + 0.55, 3.54, 120.7, T1 + 0.63, 3.58, GWOOD)
c.box(119.0, T1 + 0.95, 3.5, 119.6, T1 + 1.0, 3.52, (0.04, 0.04, 0.04))
c.box(119.7, T1 + 0.02, 3.5, 120.7, T1 + 0.07, 3.9, RSTRAW)
c.box(118.0, T1, 5.0, 118.4, T1 + 0.3, 6.4, GPLANK)                                     # the trough
c.box(118.05, T1 + 0.3, 5.05, 118.35, T1 + 0.31, 6.35, (0.10, 0.14, 0.17))
c.put("SM_Prop_CartHay_01", 119.9, T1, 8.9, yaw=90)
c.box(113.9, T1, 8.2, 116.9, T1 + 2.0, 8.3, GPLANK)                                     # the lean-to
for wx in (113.9, 116.8):
    c.box(wx, T1, 8.3, wx + 0.1, T1 + 2.05, 9.5, GPLANK)
    c.box(wx, T1, 9.5, wx + 0.1, T1 + 2.33, GZ1, GPLANK)
c.box(113.7, T1 + 2.29, 7.9, 117.1, T1 + 2.37, 10.9, (0.2, 0.16, 0.12), pitch=-13)
c.box(114.95, T1, 8.16, 115.85, T1 + 1.8, 8.2, (0.26, 0.19, 0.12))
c.box(116.0, T1 + 0.4, 7.72, 116.8, T1 + 0.45, 8.12, GPLANK)                            # the milk, on a board by the door
for lx in (116.03, 116.71):
    c.box(lx, T1, 7.76, lx + 0.06, T1 + 0.4, 8.08, GWOOD)
for k in range(2):
    c.box(116.12 + k * 0.36, T1 + 0.45, 7.8, 116.36 + k * 0.36, T1 + 0.69, 8.04, (0.52, 0.44, 0.30))
    c.box(116.15 + k * 0.36, T1 + 0.69, 7.83, 116.33 + k * 0.36, T1 + 0.7, 8.01, (0.86, 0.85, 0.80))
c.put("SM_Prop_Barrel_01", 114.3, T1, 7.75)
c.box(116.5, T1 + 1.6, 8.1, 116.62, T1 + 1.78, 8.2, (1.0, 0.7, 0.4), glow=1.5)
c.lamp(116.56, T1 + 1.7, 7.85, energy=1.3, reach=5.0)
c.place("herdis.door", 115.4, T1, 7.0, "door", site="PEN_GOATS")
c.door("herdis", 115.4, T1, 8.2, 180, to="herdis_hut", at="door", label="Herdis's lean-to", wide=1.0, tall=2.2)
c.person(HERO % 92, 116.3, T1, 6.2, face=(GX0, 3.9), clip="stand", name="Herdis the Goatwife", who="herdis", job="husbandry",
         call="Goatwife", hours=(6, 20), **plain("f", "03_B"))
c.camera("the goat pen", [114.3, T1 + 1.7, 3.6], [119.5, T1 + 0.8, 7.5], 64)
c.area("Mag's ruin", 76.9, -2.85, 82.3, 4.0)
c.area("The goat pen", GX0, GZ0, GX1, GZ1)

# the parts of the street the map names (M)
c.area("The Tarwalk", 0, QUAY_Z, RAMP0, 0)
c.area("Kennel Row", KX0, KZ0, KX1, KZ1)
c.area("The Beaching Strand", BX0, -30, BX1, QUAY_Z)
c.area("The Gullet", RAMP0, -12, 96, 4)
c.title = ("The Docks of Granadad", "The Strand", "")
# lit for the evening you step ashore in; "sky": "open" lets the hour move it from there
c.defaults = {"mood": "gold", "sun": "-112,19", "sky": "open"}

# ================================================================ the roofs' boards
# Where the Gullet goes up. A coal shed against the back lane's houses, and over it the boards the roofs
# keep: two lofts stood on the lane a long stride apart, tarred black, nothing on their tops but planks.
# Up the shed, up the loft, over the gap, and off the far one back into the lane (game/climb.gd). Both
# loft tops are roofs: the first time you're up there, that's a roof run.
rr = random.Random(2121)
TAR = (0.16, 0.13, 0.10)
BOARDS_Y = T1 + 4.6                                                 # a storey and more off the lane
t.shack(103.5, 7.6, 106.5, 10.3, T1 - 0.02, T1 + 2.3, boards=TIMBER, rng=rr)                 # the coal shed
t.shack(106.5, 7.6, 109.0, 10.3, T1 - 0.02, BOARDS_Y, boards=TAR, roof="the boards", rng=rr)
t.shack(110.8, 7.6, 113.2, 10.3, T1 - 0.02, BOARDS_Y, boards=TAR, roof="the boards", rng=rr)
c.put(SACKS[2], 104.4, T1 + 2.3, 9.4, yaw=rr.uniform(0, 360))      # what the shed keeps on its lid
c.put(CASKS[5], 108.3, BOARDS_Y, 9.7, yaw=rr.uniform(0, 360))      # and somebody's left a keg up top
c.place("boards.foot", 104.8, T1, 6.4, "crossing", site="gullet")
c.place("boards.top", 107.6, BOARDS_Y, 9.0, "spot", site="gullet")
c.roof("the hold", HX0 - 0.5, HZ0 - 0.6, HX1 + 0.5, HZ1 + 0.6, EAVE, EAVE + 3.6)   # the Drowned Hold's own, if you get up there
c.camera("the boards", [101.2, T1 + 1.7, 3.4], [109.6, T1 + 4.0, 9.0], 62)

if __name__ == "__main__":
    c.write()
