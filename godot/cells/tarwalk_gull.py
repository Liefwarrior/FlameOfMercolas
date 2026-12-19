#!/usr/bin/env python3
"""The Tarwalk at Saltgate Foot -- the first Granadad cell.

The Long Quay and the Tarwalk run east-west along the water (north is -z). The Gilded Gull sits back
behind its small plaza, the Weighhouse and the crane gantry hold the foot of Saltgate Rise across from
it, and the Rise climbs south past the Ropewynd crossing to the Inner Wall gate. Three tiers: the quay
(0), Ropewynd (2.4), the gate court under the wall (4.8).

    python cells/tarwalk_gull.py        writes licensed/scenes/tarwalk_gull.json
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from townkit import BOLLARD, CASKS, COBBLE, FLAGS, Town, face  # noqa: E402

c = Cell("tarwalk_gull")
rng = random.Random(1107)

# ---------------------------------------------------------------- skins
ATLAS = "PolygonKnights/Textures/PolygonKnights_%s.png"
TERRA = c.swatch("kn_terra", "PolyKnights_01", ATLAS % "03_Dark")      # weathered tile, the ward's default
TERRA_L = c.swatch("kn_terra_light", "PolyKnights_01", ATLAS % "03")
SLATE = c.swatch("kn_slate", "PolyKnights_01", ATLAS % "02_Dark")      # slate roofs: money and the state
SLATE_L = c.swatch("kn_slate_light", "PolyKnights_01", ATLAS % "02")
PLAIN = c.swatch("kn_plain", "PolyKnights_01", ATLAS % "01_Dark")     # the pack's own colours: leaves, glass
c.house_skin["PolyKnights_01"] = TERRA

EARTH = (0.30, 0.27, 0.24)
STONE = (0.40, 0.385, 0.365)
STONE_D = (0.31, 0.30, 0.29)
TIMBER = (0.27, 0.19, 0.12)
GILT = (0.95, 0.70, 0.22)

T1, T2 = 2.4, 4.8            # Ropewynd tier, gate-court tier
QUAY_Z = -12.0               # the seawall
RISE_X0, RISE_X1 = 4.0, 10.0
WATER_Y = -1.1
F = "SM_Bld_House_"

t = Town(c, rng, quay_z=QUAY_Z, timber=TIMBER, lamp_skin=PLAIN)   # the builders, on this cell's dice
Frame, stack, row, pick = t.frame, t.stack, t.row, t.pick
tile, pave, pave_ramp, pier, heap, post = t.tile, t.pave, t.pave_ramp, t.pier, t.heap, t.post


# ================================================================ ground
c.box(-140, -5, QUAY_Z, 140, -0.02, 17, EARTH)                     # the quay tier
c.box(-140, -5, 17, RISE_X0, T1 - 0.02, 41, EARTH)                 # Ropewynd tier, west of the Rise
c.box(RISE_X1, -5, 17, 140, T1 - 0.02, 41, EARTH)                  # ... and east
c.box(-140, -5, 41, 140, T2 - 0.02, 54, EARTH)                     # the gate court tier
c.box(-140, -5, 54, 140, 9.0, 150, STONE_D)                        # the Inner City's hill behind the wall
c.box(RISE_X0, -5, 22.8, RISE_X1, T1 - 0.02, 29.2, EARTH)          # under the Ropewynd crossing
c.ramp(7.0, 11.0, 7.0, 23.0, 0.0, T1, RISE_X1 - RISE_X0, 3.5, STONE_D)
c.ramp(7.0, 29.0, 7.0, 41.0, T1, T2, RISE_X1 - RISE_X0, 3.5, STONE_D)
# retaining faces that show
c.box(-140, 0, 16.6, RISE_X0, T1, 17.2, STONE)
c.box(RISE_X1, 0, 16.6, 140, T1, 17.2, STONE)
c.box(-140, T1, 40.6, RISE_X0, T2, 41.2, STONE)
c.box(RISE_X1, T1, 40.6, 140, T2, 41.2, STONE)

def rail(x, z0, z1, y0, y1):
    """An iron rail up the side of a climbing street."""
    ang = math.degrees(math.atan2(y1 - y0, z1 - z0))
    n = max(1, round(math.hypot(z1 - z0, y1 - y0) / 1.6))
    for i in range(n):
        t = i / n
        c.put("SM_Prop_Fence_0%d" % rng.randint(1, 2), x, y0 + (y1 - y0) * t, z0 + (z1 - z0) * t, yaw=-90, roll=ang)


def rockface(x0, x1, z, y, toward):
    """Rough stone along a retaining face (it runs east-west and looks north or south)."""
    x = x0
    while x < x1:
        c.put("SM_Bld_Rockwall_Straight_01", x + 2.0, y + rng.uniform(-0.5, -0.2), z, yaw=90 if toward == "n" else 270,
              scale=(0.6, rng.uniform(1.0, 1.12), 1.0))
        x += 3.9


for x in (RISE_X0 + 0.1, RISE_X1 - 0.1):
    rail(x, 11.6, 23.0, 0.12, T1)
    rail(x, 29.2, 41.0, T1, T2)
rockface(10.4, 30.0, 16.5, 0.0, "n")
rockface(-23.0, 3.6, 16.5, 0.0, "n")
rockface(10.4, 24.0, 40.5, T1, "n")
rockface(-12.0, 3.6, 40.5, T1, "n")

c.water = {"y": WATER_Y, "center": [0, QUAY_Z - 2998], "size": [9000, 6000]}
# the two bars, the head of the Rise, and out past the pier heads
c.bounds(-64.2, -40.0, 64.2, 50.6)

# the seawall: the kit's canal edge, its wall facing the water
x = -120.0
while x < 120:
    c.put("SM_Env_Canal_01", x, 0, QUAY_Z)
    x += 3.0

# paving
pave(-78, QUAY_Z + 0.2, 78, 0, 0, COBBLE)                          # the Tarwalk
pave(-15, 0, RISE_X0, 12, 0, COBBLE)                               # the Gull's plaza
pave(RISE_X1, 0, 28, 3, 0, COBBLE)                                 # the Weighhouse step
pave(RISE_X0, 0, RISE_X1, 11, 0, COBBLE)                           # foot of the Rise
pave_ramp(RISE_X0, RISE_X1, 11.0, 23.0, 0.0, T1)
pave(-48, 23, 48, 29, T1, COBBLE)                                  # Ropewynd
pave_ramp(RISE_X0, RISE_X1, 29.0, 41.0, T1, T2)
pave(-5, 41, 19, 50, T2, COBBLE)                                   # the gate court
pave(-20, 14.2, 2, 17.2, 0.01, FLAGS)                               # the lane behind the Gull
pave(10, 9.8, 28, 15.8, 0.01, FLAGS)                                # the impound yard

# ================================================================ the Tarwalk frontage
WORK = [("jetty", "z", "small"), ("jetty", "z", "tall"), ("rock", "z", "tall"), ("jetty", "x", None),
        ("room", "z", "small"), ("jetty", "z", None), ("rock", "z", "small")]
row(-62, -15.5, 0.6, "n", 0, WORK, [TERRA, TERRA, TERRA_L, SLATE])
row(-118, -66.5, 0.6, "n", 0, WORK, [TERRA, TERRA_L, SLATE])
row(66.5, 118, 0.6, "n", 0, WORK, [TERRA, TERRA, SLATE])
# The last stretch stops short: the east end of the front is the Mission's lot. The houses are still
# rolled for, so nothing after this line moves, and then the ones past the lot line come down again.
_lots = []
row(25.5, 62, 0.6, "n", 0, WORK + [("beams", "x", None)], [TERRA, TERRA, SLATE], lots=_lots)
for hx, p0, s0, p1, s1 in reversed(_lots):
    if hx > 44.0:
        del c.placements[p0:p1]
        del c.smokes[s0:s1]

# ---------------------------------------------------------------- K17 the Mission of the Flame
# Father Maell's house: a whitewashed hall gable-on to the quay, and the lantern-turret the whole
# waterline finds it by.
MISSION = c.swatch("kn_pale", "PolyKnights_01", ATLAS % "01")
MX, MZ, MS = 52.8, 6.6, 1.3
MFRONT = MZ - 4.38 * MS                                              # the gable's face
c.put("SM_Bld_Church_Room_03", MX, 0, MZ, scale=MS, mat=MISSION)
c.put("SM_Bld_Church_Door_01", MX, 0, MFRONT + 1.0, yaw=180, mat=MISSION)
TS = 1.25
TX, TZ = MX + 3.21 * MS + 1.49 * TS + 0.05, MFRONT + 1.52 * TS + 0.1
for i in range(3):
    c.put("SM_Bld_Church_TowerBase_01", TX, 3.26 * TS * i, TZ, scale=TS, mat=MISSION)
LY = 3.26 * TS * 3                                                   # the lantern's floor
c.put("SM_Bld_Church_Tower_02", TX, LY, TZ, scale=TS, mat=MISSION)
c.box(TX - 0.5, LY + 0.2, TZ - 0.5, TX + 0.5, LY + 1.0, TZ + 0.5, (0.13, 0.125, 0.12))            # the fire basket
c.box(TX - 0.36, LY + 1.0, TZ - 0.36, TX + 0.36, LY + 1.6, TZ + 0.36, (1.0, 0.60, 0.20), yaw=20, glow=5.0)
c.box(TX - 0.2, LY + 1.45, TZ - 0.2, TX + 0.2, LY + 2.2, TZ + 0.2, (1.0, 0.82, 0.45), yaw=50, glow=7.0)
c.lamp(TX, LY + 1.9, TZ, color=(1.0, 0.70, 0.36), energy=5.0, reach=26.0, shadow=False)
c.place("mission.door", MX, 0, MFRONT - 0.9, "door", site="K17")
c.door("mission", MX, 0, MFRONT - 0.1, 180, to="mission", at="door", label="The Mission of the Flame",
       leads=["mission-backroom", "mission-flagstones"], wide=2.1, tall=2.7)

# ---------------------------------------------------------------- K03 the Gilded Gull
gull = Frame(-6.6, 0, 14.4, face("n"), 1.16, SLATE_L)
gull.put(F + "Foundation_06", 0, 0, -2.3)
gull.put(F + "Foundation_03", 0, 0, 2.3)
gull.put(F + "RoomTop_02", 0, 2.62, -1.75)
gull.put(F + "RoomTop_05", 0.02, 2.65, 1.75, 0, 1.02)
gull.put(F + "TopRoomSmall_04", 0.2, 4.95, 0.0, 90)                 # the cross gable over the door
gull.put(F + "Door_03", 1.66, 0, 0, 90)
gull.put(F + "Window_03", 1.44, 5.06, -3.3, 90)
gull.put(F + "Window_03", 1.44, 5.06, 3.3, 90)
gull.put(F + "Chimney_03", -0.6, 5.4, -3.9)
gull.put(F + "Chimney_01", -0.9, 5.3, 3.6, 90)
wing = Frame(0.9, 0, 12.6, face("n", "z"), 1.12, SLATE_L)           # the east wing, gable to the plaza
stack(wing, "rock", "z", "tall", door=False, chimney=False)
c.put(F + "Tower_01", -12.4, 0, 12.2, yaw=20, scale=1.15, mat=SLATE_L)   # the stair turret on the west corner
c.put("SM_Bld_Leanto_01", -13.2, 0, 15.6, yaw=90)
# the sign: a tarred board on an iron arm, and the gull on it in gilt
c.box(-2.75, 3.72, 9.14, -1.05, 3.80, 9.22, (0.10, 0.09, 0.08))    # arm
c.box(-2.55, 2.70, 9.13, -1.25, 3.62, 9.23, TIMBER)               # board
c.box(-1.98, 3.02, 9.08, -1.82, 3.24, 9.28, GILT, metal=True)     # body
c.box(-2.47, 3.21, 9.09, -1.90, 3.31, 9.27, GILT, roll=-26, metal=True)   # wings
c.box(-1.90, 3.21, 9.09, -1.33, 3.31, 9.27, GILT, roll=26, metal=True)
c.place("gilded_gull.door", -6.6, 0, 9.6, "door", site="K03")
c.door("gull", -6.6, 0, 10.5, 180, to="gilded_gull", at="door", label="The Gilded Gull", wide=1.9, tall=2.8)
c.place("gilded_gull.plaza", -5.5, 0, 5.0, "plaza", site="K03")

# the plaza's furniture
c.put("SM_Bld_Village_Well_01", -8.2, 0, 4.4)
c.put("SM_Env_Tree_Twisted_02", 1.6, 0, 3.0, yaw=200, scale=1.2, mat=PLAIN)
for fx, fz, ft in ((-9.7, 2.9, 0), (-9.7, 5.9, 1), (-6.7, 2.9, 2), (-6.7, 5.9, 3)):
    tile(rng.choice(FLAGS), fx, fz, 0.05, ft)
c.put("SM_Prop_Camp_Table_01", -11.4, 0.04, 8.2, yaw=96)
c.put("SM_Prop_Chair_01", -12.4, 0, 6.9, yaw=20)
c.put("SM_Prop_Chair_01", -10.2, 0, 9.4, yaw=200)

# ---------------------------------------------------------------- K01 the Weighhouse and the crane
wh = Frame(18.2, 0, 6.3, 90, 1.28, SLATE)
wh.put("SM_Bld_Church_Room_02")
c.put("SM_Bld_Church_Extension_01", 25.2, 0, 7.4, yaw=90, scale=1.15, mat=SLATE)
c.put("SM_Bld_Castle_Door_01", 18.2, 0, 2.0, yaw=180, scale=0.95, mat=SLATE)
for i in range(3):                                                  # the customs tower on the Rise corner
    c.put("SM_Bld_Castle_Tower_%02d" % (1 + i % 2), 12.4, 3.02 * i, 2.4, mat=SLATE)
c.put("SM_Bld_Castle_Tower_Top_01", 12.4, 9.06, 2.4, mat=SLATE)
c.put("SM_Bld_Castle_Roof_Spire_01", 12.4, 9.5, 2.4, scale=0.9, mat=SLATE)
c.put("SM_Prop_Dwarf_Crane_01", 20.0, 1.55, -8.4, yaw=90, scale=0.62)   # the Long Quay's timber gantry
c.place("weighhouse.door", 18.2, 0, 1.2, "door", site="K01")
c.door("weighhouse", 18.2, 0, 2.0, 180, to="weighhouse", at="door", label="The Weighhouse",
       leads=["weighhouse-ledger"], wide=2.1, tall=2.9)
# K02 the impound yard behind it
x = 11.2
while x < 27:
    c.put("SM_Prop_Fence_0%d" % rng.randint(1, 2), x, 0, 15.6)
    x += 1.6

# the keeper's hut at the yard's east end: daub, a tarred roof, one door looking down the yard at
# what's been seized. The room is cells/impound_hut.py, off the short list.
HX0, HX1, HZ0, HZ1, HDZ = 25.0, 28.0, 10.4, 14.0, 12.2
_DAUB, _TARRED, _POST = (0.58, 0.50, 0.38), (0.13, 0.12, 0.11), (0.26, 0.19, 0.13)
c.box(HX0, 0, HZ0, HX1, 2.2, HZ0 + 0.14, _DAUB)
c.box(HX0, 0, HZ1 - 0.14, HX1, 2.2, HZ1, _DAUB)
c.box(HX1 - 0.14, 0, HZ0, HX1, 2.2, HZ1, _DAUB)
c.box(HX0, 0, HZ0, HX0 + 0.14, 2.2, HDZ - 0.55, _DAUB)
c.box(HX0, 0, HDZ + 0.55, HX0 + 0.14, 2.2, HZ1, _DAUB)
c.box(HX0, 1.9, HDZ - 0.55, HX0 + 0.14, 2.2, HDZ + 0.55, _DAUB)
c.box(HX0 + 0.05, 0, HDZ - 0.55, HX0 + 0.11, 1.9, HDZ + 0.55, _POST)            # the leaf
for z in (HDZ - 0.61, HDZ + 0.55):
    c.box(HX0 - 0.04, 0, z, HX0 + 0.16, 1.96, z + 0.06, _POST)
c.box(HX0 - 0.04, 1.9, HDZ - 0.61, HX0 + 0.16, 1.98, HDZ + 0.61, _POST)
c.box(HX0 - 0.35, 2.3, HZ0 - 0.25, HX1 + 0.2, 2.42, HZ1 + 0.25, _TARRED, roll=-7)   # one pitch, shedding east
c.place("impound.door", HX0 - 1.7, 0, HDZ, "door", site="K02")
c.door("impound", HX0 - 0.7, 0, HDZ, -90, to="impound_hut", at="door", label="The impound keeper's hut", wide=1.2, tall=2.4)   # the way through, not the leaf: a low one sits under the eye

# ================================================================ Ropewynd
UP = [("jetty", "x", None), ("jetty", "x", "small"), ("room", "x", None), ("rock", "x", "small"),
      ("jetty", "z", "small"), ("room", "z", "small")]
row(-112, 3.4, 22.6, "s", T1, UP, [TERRA, TERRA_L, TERRA])
# One lot on this side is the chandler's. The house is still rolled for, so nothing after it moves,
# and then it comes down again.
_up = []
row(10.8, 112, 22.6, "s", T1, UP, [TERRA, TERRA_L, SLATE], lots=_up)
for hx, p0, s0, p1, s1 in reversed(_up):
    if 18.0 < hx < 23.0:
        del c.placements[p0:p1]
        del c.smokes[s0:s1]
row(-112, 3.4, 29.4, "n", T1, UP + [("jetty", "z", "tall")], [TERRA, TERRA_L, TERRA])
row(10.8, 112, 29.4, "n", T1, UP + [("jetty", "z", "tall")], [TERRA, TERRA, SLATE])
c.place("ropewynd.crossing", 7, T1, 26, "crossing")

# ---------------------------------------------------------------- K08 Brann's Chandlery
# Ship's stores, the second door east of the Rise on the upper side. Built by hand, piece by piece,
# so it draws nothing from the dice the rest of the street is rolled with.
BRX, BRS = 20.56, 0.9
BRZ = 22.6 - 5.43 * BRS / 2 - 0.15                                    # its middle; the jetty stops at the row's line
BRW = BRZ + 1.66 * BRS                                                # the ground-floor wall the door is in
br = Frame(BRX, T1, BRZ, face("s"), BRS, TERRA_L)
br.put(F + "Foundation_04")
br.put(F + "RoomTop_03", 0, 2.62, 0)
br.put(F + "TopRoomSmall_02", 0, 4.88, 1.24)
br.put(F + "Door_03", 1.66, 0, 0, 90)
br.put(F + "Window_03", 1.42, 5.06, -1.37, 90)
bx, by, bz = br.at(-0.56, 5.35, -2.07)
c.put(F + "Chimney_03", bx, by, bz, yaw=face("s"), scale=BRS, mat=TERRA_L)
c.smoke(bx, by + 4.5 * BRS, bz, 0.9 * BRS)
# the sign, end-on to the wynd so you read it walking either way: a lamp, in yellow, on a tarred board
SGX, SGY, SGZ = BRX + 1.75, T1 + 2.72, BRZ + 5.43 * BRS / 2
c.box(SGX - 0.02, SGY + 0.86, SGZ - 0.1, SGX + 0.02, SGY + 0.92, SGZ + 1.05, (0.10, 0.09, 0.08))          # arm
c.box(SGX - 0.035, SGY, SGZ + 0.18, SGX + 0.035, SGY + 0.8, SGZ + 0.92, TIMBER)                          # board
for sy in (SGY + 0.8, SGY + 0.86):
    c.box(SGX - 0.01, sy, SGZ + 0.3, SGX + 0.01, sy + 0.06, SGZ + 0.32, (0.10, 0.09, 0.08))
    c.box(SGX - 0.01, sy, SGZ + 0.78, SGX + 0.01, sy + 0.06, SGZ + 0.8, (0.10, 0.09, 0.08))
c.box(SGX - 0.045, SGY + 0.2, SGZ + 0.43, SGX + 0.045, SGY + 0.5, SGZ + 0.67, GILT, metal=True)           # the lamp on it
c.box(SGX - 0.045, SGY + 0.5, SGZ + 0.47, SGX + 0.045, SGY + 0.56, SGZ + 0.63, (0.10, 0.09, 0.08))
c.box(SGX - 0.045, SGY + 0.56, SGZ + 0.52, SGX + 0.045, SGY + 0.66, SGZ + 0.58, (0.10, 0.09, 0.08))
c.box(SGX - 0.045, SGY + 0.14, SGZ + 0.45, SGX + 0.045, SGY + 0.2, SGZ + 0.65, (0.10, 0.09, 0.08))
# what a chandler stands outside: a cask with a coil on it, cable, a lamp on a hook that's lit by day
c.put("SM_Prop_Barrel_01", BRX - 1.55, T1, BRW + 0.5, yaw=15)
c.put("SM_Gen_Prop_Rope_03", BRX - 1.55, T1 + 0.91, BRW + 0.5, yaw=40, scale=0.5)
for j in range(3):
    c.put("SM_Gen_Prop_Rope_02", BRX - 2.45, T1 + j * 0.07, BRW + 0.75, yaw=j * 41, scale=0.55)
c.put("SM_Gen_Prop_Crate_03", BRX + 2.2, T1, BRW + 0.5, yaw=-8)
c.put("SM_Gen_Prop_Sack_02", BRX + 2.25, T1 + 0.86, BRW + 0.5, yaw=60)
c.box(BRX + 0.95, T1 + 2.1, BRW, BRX + 0.98, T1 + 2.13, BRW + 0.34, (0.10, 0.09, 0.08))
c.put("SM_Prop_Camp_Lantern_01", BRX + 0.965, T1 + 2.1 - 1.19 * 0.42, BRW + 0.3, scale=0.42, ghost=True)
c.lamp(BRX + 0.965, T1 + 1.8, BRW + 0.45, energy=1.3, reach=4.5, shadow=False)
# the door is under a porch with a step up to it: you use it from the foot of the step
c.place("branns.door", BRX, T1, BRW + 2.5, "door", site="K08")
c.door("branns", BRX, T1, BRW + 1.5, 0, to="branns", at="door", label="Brann's Chandlery",
       leads=["branns-grayledger"], wide=1.6, tall=2.5)

# ---------------------------------------------------------------- K26 the Sailmaker's Loft
# The next door east of the chandler's on the upper side. The house is one of the row's own, as it
# was rolled: only the door is new, and what's behind it comes off the short list (tools/interiors.py).
LOFT_X, LOFT_Z = 26.42, 21.31
c.place("loft.door", LOFT_X, T1, LOFT_Z + 1.7, "door", site="K26")
c.door("loft", LOFT_X, T1, LOFT_Z + 0.7, 0, to="sailmakers_loft", at="door", label="The Sailmaker's Loft", wide=1.4, tall=2.4)
# and the others off the short list so far, the same way: a house the rows rolled, and a door hung on it.
# (the house's door as the row put it, the tier it's on, and which side of its street the house is)
for key, site, to, label, hx, hz, hy, side in (
        ("hardtack", "K27", "hardtack_oven", "The Hardtack Oven", 14.25, 30.82, T1, "n"),       # over the way from Brann's
        ("coopers", "K23", "coopers_shed", "The Cooper's Shed", 40.24, 21.72, T1, "s"),          # two doors up from the Loft
        ("lantern", "K05", "lantern_room", "The Lantern Room", -25.82, 1.53, 0, "n"),            # west of the Gull's plaza
        ("saltrow", "K11", "salt_row", "Salt Row", -37.1, 1.9, 0, "n"),
        ("bilge", "K04", "bilge", "The Bilge", 28.3, 1.84, 0, "n"),                             # east of the Weighhouse
        ("counting", "K36", "counting_house", "The Counting-House", 14.38, 21.16, T1, "s"),    # the crossing's east corner
        ("sedges", "CLERKS_ROOMING_HOUSE", "sedges_house", "Widow Sedge's", -16.19, 22.01, T1, "s"),   # four doors west of it
        ("quayward", "C1", "quayward_hall", "House Quayward", 0.76, 30.74, T1, "n"),            # the crossing's west corner, uphill side
        ("ropewalk", "K07", "ropewalk", "The Ropewalk", -47.91, 1.82, 0, "n"),                  # two doors past Salt Row
        ("saltgate", "C3", "saltgate_terrace", "Saltgate Terrace", -8.63, 40.59, T2, "s"),      # the first house west of the gate court
        ("pitchhut", "K09", "pitch_hut", "Ulwer's hut", -59.21, 1.67, 0, "n"),                  # over the way from his yard, hard by the west gate
        ("withys", "K22", "withys_house", "Grandmother Withy's", -31.53, 1.81, 0, "n")):        # the middle door under the Arcade
    out = 1.0 if side == "s" else -1.0
    c.place(key + ".door", hx, hy, hz + out * 1.7, "door", site=site)
    c.door(key, hx, hy, hz + out * 0.7, 0 if side == "s" else 180, to=to, at="door", label=label, wide=1.4, tall=2.4)

# Saltgate Terrace's doorstep: flags from the court's edge to the door, laid by hand (the dice aren't touched)
for k in range(10):
    fx, fz = -11.3 + (k % 5) * 1.26, 41.85 + (k // 5) * 1.05
    c.box(fx, T2 - 0.02, fz, fx + 1.2, T2 + 0.025 + (k * 3 % 4) * 0.004, fz + 1.0,
          (0.30 + (k * 5 % 3) * 0.012, 0.285 + (k * 5 % 3) * 0.012, 0.265 + (k * 5 % 3) * 0.01))

# ================================================================ the gate court and the Inner Wall
WALL_Z = 52.2
x = -116.1
while x < 118:
    if abs(x - 7.0) < 2.0:
        c.put("SM_Bld_Castle_Wall_Gate_01", x, T2, WALL_Z, mat=SLATE)
        c.put("SM_Bld_Castle_Iron_Gate_01", x, T2 + 2.6, WALL_Z - 0.2, mat=SLATE)   # the portcullis, half up
    else:
        c.put("SM_Bld_Castle_Wall_01", x, T2, WALL_Z, mat=SLATE)
    c.put("SM_Bld_Castle_Tower_Wall_Top_01", x, T2 + 5.09, WALL_Z, scale=(1.08, 1, 1), mat=SLATE)
    x += 5.4
for tx, h in ((2.6, 4), (11.4, 4), (-35.2, 3), (38.9, 3), (-78.4, 3), (82.1, 3)):   # gate towers, and the wall's own
    for i in range(h):
        c.put("SM_Bld_Castle_Tower_%02d" % (1 + (i + h) % 4), tx, T2 + 3.02 * i, WALL_Z - 0.5, scale=1.12, mat=SLATE)
    c.put("SM_Bld_Castle_Tower_Top_01", tx, T2 + 3.02 * h * 1.0 + 0.3, WALL_Z - 0.5, scale=1.12, mat=SLATE)
# K21 the watch-post, the notice board
c.put("SM_Bld_Church_TowerBase_01", -1.6, T2, 47.6, scale=1.1, mat=SLATE)
c.put(F + "RoomTop_04", -1.6, T2 + 3.3, 47.6, yaw=90, scale=0.66, mat=SLATE)
c.put("SM_Prop_RoadSign_01", 2.6, T2 + 0.14, 44.2, yaw=200)
c.put("SM_Prop_Brazier_01", 4.6, T2, 50.4)
c.put("SM_Prop_Brazier_01", 9.4, T2, 50.4)
c.place("saltgate.gate", 7, T2, 50, "gate", leads="Saltgate Road -- to the Inner City")
c.place("watch_post.door", -1.6, T2, 45.6, "door", site="K21")
row(-112, -6, 41.8, "s", T2, [("room", "x", None), ("jetty", "x", None)], [TERRA, TERRA_L], 0.9, 1.0)
row(20, 112, 41.8, "s", T2, [("room", "x", None), ("jetty", "x", None)], [TERRA, TERRA_L], 0.9, 1.0)

# the Inner City over the wall: roofs and towers on the hill, far enough to go soft
for i in range(26):
    x = rng.uniform(-110, 110)
    z = rng.uniform(62, 128)
    s = rng.uniform(1.3, 2.1)
    fr = Frame(x, 9.0, z, rng.choice([0, 90, 180, 270]) + rng.uniform(-8, 8), s, rng.choice([SLATE, SLATE, TERRA_L]))
    kind = rng.choice(["jetty", "jetty", "rock", "hall", "tower", "tower"])
    if kind == "hall":
        fr.put("SM_Bld_Church_Room_0%d" % rng.randint(1, 3))
    elif kind == "tower":
        h = rng.randint(3, 6)
        for k in range(h):
            fr.put("SM_Bld_Castle_Tower_%02d" % rng.randint(1, 4), 0, 3.02 * k, 0)
        fr.put("SM_Bld_Castle_Tower_Top_01", 0, 3.02 * h, 0)
        if rng.random() < 0.6:
            fr.put("SM_Bld_Castle_Roof_Spire_01", 0, 3.02 * h + 0.4, 0, 0, 0.92)
    else:
        stack(fr, kind, "x", rng.choice(["tall", "small", None]), door=False)

# ================================================================ where the cell ends
for side in (-1, 1):
    bx = 64.2 * side
    t.gate_wall(bx, 0, -12.6, 0.4, -4.5, SLATE)                     # the Tarwalk's two water gates
    t.tower(bx, -2.4, -12.9, 4, 1.1, SLATE)
    c.lamp(bx, 3.6, -4.5, energy=2.2, reach=7.0, shadow=False)
    c.place("tarwalk.%s" % ("west" if side < 0 else "east"), bx, 0, -4.5, "gate",
            leads="Herring Lane and the fish market" if side < 0 else "the Gullet")
    # Ropewynd ends on a house set across it -- at its west end. The east end's is still rolled, so no
    # other house in the ward moves, and then taken down again: the Netters' gate stands there
    held = {k: len(v) for k, v in vars(c).items() if isinstance(v, list)}
    stack(Frame(51.6 * side, T1, 26.0, face("w" if side > 0 else "e", "z"), 1.12, TERRA), "jetty", "z", "tall")
    if side > 0:
        for k, n in held.items():
            del getattr(c, k)[n:]
# the Netters' Compound shuts the east end of Ropewynd: its wall, the arch, and the court you see through it
NET_X = 49.6
tn = Town(c, random.Random(1702), quay_z=QUAY_Z, timber=TIMBER, lamp_skin=PLAIN)   # its own dice
NET_GREY = c.swatch("kn_grey", "PolyKnights_01", ATLAS % "04_Dark")
tn.gate_wall(NET_X, T1, 17.9, 29.4, 26.0, NET_GREY)
c.box(46.0, T1 - 0.02, 22.6, NET_X + 14.0, T1 + 0.03, 29.4, EARTH)                   # the wynd's last yards, and under the arch
tn.pave(NET_X + 1.0, 18.0, NET_X + 13.0, 34.0, T1, COBBLE)                          # the court
for nz, nside, nrec in ((19.6, "s", ("jetty", "x", "small")), (32.4, "n", ("room", "x", None))):
    tn.stack(tn.frame(NET_X + 7.5, T1, nz, face(nside), 1.0, TERRA), nrec[0], nrec[1], nrec[2], chimney=False)
c.box(NET_X + 13.0, T1, 16.0, NET_X + 18.4, T1 + 2.9, 24.3, (0.20, 0.17, 0.14))      # its east wing, either side of the way through
c.box(NET_X + 13.0, T1, 27.7, NET_X + 18.4, T1 + 2.9, 36.0, (0.20, 0.17, 0.14))
c.box(NET_X + 12.9, T1 + 2.9, 16.0, NET_X + 18.5, T1 + 3.0, 36.0, (0.36, 0.27, 0.17))  # and the deck over it
c.box(NET_X + 18.2, T1, 24.3, NET_X + 18.4, T1 + 2.9, 27.7, (0.035, 0.035, 0.04))    # the dark under the wing
c.door("netters", NET_X, T1, 26.0, -90, to="netters", at="gate", label="The Netters' Compound", leads=["netters-gate"],
       wide=3.2, tall=3.8, walk=True)
c.place("netters.gate", NET_X - 3.0, T1, 26.0, "spawn", yaw=90)
# through the east gate the Tarwalk runs on: the King's Bond, the Strand, the Gullet
c.door("east.end", 64.2, 0, -4.5, -90, to="east_end", at="gate", label="The Strand and the Gullet",
       leads=["kings-bond", "harls-yard", "wrackhouse-salvage", "kennel-row", "tarry-jek", "the-outfall", "drowned-hold"],
       wide=3.2, tall=3.8, walk=True)
c.place("east.gate", 61.0, 0, -4.5, "spawn", yaw=90)

# ================================================================ the quay, the piers, the water
x = -60.0
while x <= 60:
    c.put(BOLLARD, x, -1.45, QUAY_Z + 0.55, yaw=rng.uniform(0, 90), roll=rng.uniform(-3, 3))
    x += 6.0


head_a = pier(-27.0, 21.0)
head_b = pier(33.0, 14.0)
c.place("pier.west.head", -27.0, 0.1, head_a + 1.5, "pier_head")
c.place("arrival", -25.5, 0.1, head_a + 0.9, "spawn", yaw=206)          # you come ashore off a boat, facing the Gull
c.place("saltgate.foot", 7.0, 0, 8.0, "crossing")
c.place("pier.east.head", 33.0, 0.1, head_b + 1.5, "pier_head")
c.put("SM_Prop_Rowboat_01", -31.4, WATER_Y - 0.28, -19.0, yaw=8)
c.put("SM_Prop_Rowboat_01", -22.9, WATER_Y - 0.28, -27.5, yaw=172)
c.put("SM_Prop_Rowboat_01", -9.0, WATER_Y - 0.28, -14.2, yaw=84)
c.put("SM_Prop_Rowboat_01", 37.3, WATER_Y - 0.28, -18.0, yaw=-6)
c.put("SM_Prop_Rowboat_01", 3.0, 0.16, -9.4, yaw=70, roll=172)     # one hauled out and turned over
# coasters lying off: lateen rigs, hulls down in the water
c.put("SM_Veh_SandBoat_01", -8.0, WATER_Y - 0.75, -34.0, yaw=115, scale=1.25)
c.put("SM_Veh_SandBoat_02", 14.0, WATER_Y - 0.85, -50.0, yaw=62, scale=1.45)
c.put("SM_Veh_SandBoat_01", -58.0, WATER_Y - 0.75, -64.0, yaw=140, scale=1.3)
c.put("SM_Veh_SandBoat_02", 66.0, WATER_Y - 0.8, -40.0, yaw=20, scale=1.2)

# ---------------------------------------------------------------- K16 the Drowned-Name Wall
# A length of the old seawall left standing proud of the quay, and a tide stair down to the foot of it.
# The serfs cut names in its seaward face for those the harbour kept, and burn stubs on the ledge.
wr = random.Random(16)                       # its own dice, so the rest of the street doesn't move
WX0, WX1 = 43.6, 47.6                        # the wall, along the quay edge
WY, WTOP = -0.75, 1.35                       # the landing at its foot, and its top
WF = QUAY_Z - 0.12                           # its seaward face
TALLOW, GROOVE, FRESH = (0.84, 0.78, 0.63), (0.17, 0.165, 0.16), (0.66, 0.64, 0.60)


def _stone(k=1.0):
    j = 1.0 + wr.uniform(-0.09, 0.09)
    return tuple(v * k * j for v in STONE)


y = WY - 0.35
while y < WTOP - 0.01:                       # the wall itself, coursed
    x = WX0 - wr.uniform(0.0, 0.4)
    while x < WX1:
        x1 = min(WX1, x + wr.uniform(0.55, 1.05))
        c.box(max(WX0, x), y, WF + wr.uniform(0.0, 0.018), x1, y + 0.35, QUAY_Z + 0.5, _stone(0.92))
        x = x1
    y += 0.35
x = WX0 - 0.06
while x < WX1:                               # its cap
    x1 = min(WX1 + 0.06, x + wr.uniform(0.7, 1.1))
    c.box(x, WTOP, WF - 0.06, x1, WTOP + 0.09, QUAY_Z + 0.56, _stone(1.0))
    x = x1
for i in range(4):                           # the landing, a foot above the ebb
    c.box(WX0 - 0.5 + 1.2 * i, -2.4, QUAY_Z - 2.15, WX0 - 0.5 + 1.2 * (i + 1) + (0.1 if i == 3 else 0.0), WY,
          QUAY_Z - 0.05, _stone(0.8))
SX0 = WX0 - 0.5 + 4.9                        # the stair, climbing east to the quay
for i in range(5):
    c.box(SX0 + 0.68 * i, -2.4, QUAY_Z - 1.45, SX0 + 0.68 * (i + 1) + (1.1 if i == 4 else 0.0), WY + 0.14 * (i + 1),
          QUAY_Z - 0.05, _stone(0.84))
# the niche: a dark mouth in the face, a sill, and what is left of a great many candles
NX = 45.6
c.box(NX - 0.4, 0.18, WF - 0.012, NX + 0.4, 0.86, WF + 0.02, (0.05, 0.048, 0.045))
for sx in (-0.5, 0.4):
    c.box(NX + sx, 0.14, WF - 0.09, NX + sx + 0.1, 0.9, WF + 0.02, _stone(1.05))
c.box(NX - 0.56, 0.86, WF - 0.11, NX + 0.56, 1.0, WF + 0.02, _stone(1.05))
c.box(NX - 0.62, 0.08, WF - 0.26, NX + 0.62, 0.16, WF + 0.02, _stone(1.0))          # the sill
c.box(NX - 0.5, 0.16, WF - 0.22, NX + 0.44, 0.172, WF - 0.02, TALLOW)                 # the wax of years
for dx, dl in ((-0.44, 0.34), (-0.2, 0.16), (0.07, 0.42), (0.31, 0.22), (0.52, 0.12)):
    c.box(NX + dx, 0.08 - dl, WF - 0.268, NX + dx + 0.035, 0.09, WF - 0.255, TALLOW)  # and where it has run
for dx, dz, tall, lit in ((-0.36, -0.12, 0.05, False), (-0.17, -0.07, 0.11, True), (0.02, -0.15, 0.03, False),
                          (0.2, -0.09, 0.08, True), (0.36, -0.16, 0.04, False)):
    c.box(NX + dx - 0.03, 0.172, WF + dz - 0.03, NX + dx + 0.03, 0.172 + tall, WF + dz + 0.03, TALLOW)
    if lit:
        c.box(NX + dx - 0.012, 0.172 + tall, WF + dz - 0.012, NX + dx + 0.012, 0.23 + tall, WF + dz + 0.012,
              (1.0, 0.72, 0.30), glow=4.0)
c.lamp(NX, 0.62, WF - 0.42, color=(1.0, 0.62, 0.30), energy=1.5, reach=4.6, shadow=False)
for sx, tall in ((WX0 + 0.5, 0.06), (WX0 + 0.72, 0.03), (WX1 - 0.9, 0.05), (WX1 - 0.4, 0.08)):
    c.box(sx - 0.03, WY, WF - 0.16, sx + 0.03, WY + tall, WF - 0.10, TALLOW)          # stubs along its foot
# the names: cut with nails and knife points, row on row
y = WY + 0.42
while y < WTOP - 0.12:
    x = WX0 + 0.14 + wr.uniform(0.0, 0.2)
    while x < WX1 - 0.3:
        w = wr.uniform(0.08, 0.27)
        if not (NX - 0.72 < x + w and x < NX + 0.72 and -0.05 < y < 1.08):
            c.box(x, y, WF - 0.004, x + w, y + 0.013, WF + 0.02, GROOVE, roll=wr.uniform(-6, 6))
            if wr.random() < 0.45:
                c.box(x + w + 0.03, y, WF - 0.004, x + w + 0.03 + w * 0.5, y + 0.012, WF + 0.02, GROOVE,
                      roll=wr.uniform(-5, 5))
        x += w * 1.6 + wr.uniform(0.06, 0.24)
    y += wr.uniform(0.095, 0.14)
for fy, w in ((0.50, 0.30), (0.36, 0.24)):                                           # two cut this week
    c.box(NX - 1.34, fy, WF - 0.007, NX - 1.34 + w, fy + 0.02, WF + 0.02, FRESH, roll=wr.uniform(-3, 3))
c.box(NX - 1.4, WY, WF - 0.2, NX - 0.9, WY + 0.006, WF - 0.02, FRESH)                 # their grit, not yet washed off
c.place("namewall.head", SX0 + 3.6, 0, QUAY_Z + 0.9, "crossing", site="K16")
c.place("namewall.stair", SX0 + 3.6, WY + 0.7, QUAY_Z - 0.75, "crossing", site="K16")
c.place("namewall.foot", NX, WY, QUAY_Z - 1.3, "shrine", site="K16")
c.clue("names", NX - 0.45, -0.1, WF - 0.1, "The Drowned-Name Wall", lead="drowned-name-wall", size=(3.2, 1.3, 0.3), yaw=180)

# ================================================================ dressing
heap(-20.5, -9.6, 7, 2.2)
heap(-33.0, -9.2, 5, 1.8)
heap(-3.6, -9.8, 6, 2.0)
heap(14.2, -8.8, 8, 2.4)
heap(27.5, -3.4, 6, 2.0)
heap(40.0, -9.4, 5, 1.8)
heap(-45.0, -3.0, 6, 2.0)
heap(-27.0, head_a + 3.0, 4, 1.4, 0.12)
heap(19.0, 12.6, 9, 3.2)                                            # impounded
heap(-13.4, 15.2, 4, 1.2, 0.0, CASKS)                               # the Gull's casks under the lean-to
c.put("SM_Prop_Barrel_Stack_01", -41.0, 0, -0.6, yaw=2)
c.put("SM_Prop_Crate_Stack_01", 31.6, 0, -9.6, yaw=30)
c.put("SM_Prop_Cart_01", 11.6, 0, -5.4, yaw=64)
c.put("SM_Prop_CartHay_01", -16.8, 0, -3.2, yaw=-18)
c.put("SM_Gen_Prop_Rope_02", -27.6, 0.14, head_a + 6.0, ghost=True)
c.put("SM_Gen_Prop_Rope_03", -6.2, 0.05, -10.6, ghost=True)
c.put("SM_Gen_Prop_Rope_03", 33.4, 0.14, head_b + 4.0, ghost=True)
c.put("SM_Gen_Prop_Chain_Anchor_01", 24.6, 0.02, -10.2, yaw=40)
c.put("SM_Prop_RoadSign_01", 3.2, 0.14, 1.0, yaw=150)               # at the foot of the Rise

# ---------------------------------------------------------------- K20 Merle's Boats
# A tarred shed stood out over the water on piles, between the gantry and the east pier. Boats for
# hire, by day. The slip's under the seaward end and the water gate's on the end of that.
# cells/boathouse.py is the inside of it, and the two have to agree. Its street door stays barred
# till the Outfall's done with.
mb = random.Random(20)
MBX0, MBZ1 = 22.2, QUAY_Z + 0.2                                     # its west wall, and its street end
MBX1, MBZ0 = MBX0 + 7.6, MBZ1 - 11.0
MBC, MBE, MBR = (MBX0 + MBX1) / 2, 2.75, 4.6                        # the ridge line, the eaves, the ridge
MBD = MBX0 + 5.55                                                   # the street door
MBSX0, MBSX1, MBSZ = MBX0 + 2.35, MBX0 + 5.25, MBZ0 + 6.4           # the slip
MB_TAR, MB_LAP, MB_FRAME = (0.15, 0.125, 0.11), (0.21, 0.175, 0.15), (0.27, 0.20, 0.14)
MB_ROOF, MB_DECK, MB_ASH, MB_IRON = (0.17, 0.15, 0.135), (0.30, 0.23, 0.16), (0.62, 0.52, 0.36), (0.13, 0.125, 0.12)


def mb_tone(col, spread=0.07):
    k = 1.0 + mb.uniform(-spread, spread)
    return tuple(v * k for v in col)


def mb_leaf(hinge_x, swing):
    """One leaf of the water gate, hung on the post at hinge_x and swung `swing` degrees out over the water."""
    wide = (MBSX1 - MBSX0) / 2
    side = 1 if hinge_x < (MBSX0 + MBSX1) / 2 else -1
    a = math.radians(swing)
    dx, dz = side * math.cos(a), -math.sin(a)
    mx, mz = hinge_x + dx * wide / 2, MBZ0 + dz * wide / 2
    yaw = math.degrees(math.atan2(-dz, dx))
    c.box(mx - wide / 2, WATER_Y + 0.25, mz - 0.035, mx + wide / 2, 2.42, mz + 0.035, mb_tone(MB_LAP), yaw=yaw)
    for by in (WATER_Y + 0.5, 0.75, 2.1):
        c.box(mx - wide / 2, by, mz - 0.07, mx + wide / 2, by + 0.14, mz + 0.07, mb_tone(MB_FRAME), yaw=yaw)


for pz in (MBZ0 + 0.2, MBZ0 + 2.4, MBZ0 + 4.6, MBZ0 + 6.6, MBZ0 + 8.8):           # the piles it stands on
    for px in (MBX0 + 0.15, MBSX0 - 0.1, MBSX1 + 0.1, MBX1 - 0.15):
        c.put(BOLLARD, px, -2.3 + mb.uniform(-0.08, 0.02), pz, yaw=mb.uniform(0, 90), roll=mb.uniform(-2, 2))
c.box(MBX0, -0.3, MBZ0, MBSX0, 0.0, MBSZ, MB_DECK)                                # the deck, either side of the slip
c.box(MBSX1, -0.3, MBZ0, MBX1, 0.0, MBSZ, MB_DECK)
c.box(MBX0, -0.3, MBSZ, MBX1, 0.0, QUAY_Z, MB_DECK)
c.boarding("z", MBX0, MBZ0, MBZ1, -0.3, MBE, 1, MB_TAR, MB_LAP, mb)               # west
c.boarding("z", MBX1, MBZ0, MBZ1, -0.3, MBE, -1, MB_TAR, MB_LAP, mb)              # east
c.boarding("x", MBZ1, MBX0, MBD - 0.62, 0.0, MBE, -1, MB_TAR, MB_LAP, mb)         # the street end, round its door
c.boarding("x", MBZ1, MBD + 0.62, MBX1, 0.0, MBE, -1, MB_TAR, MB_LAP, mb)
c.boarding("x", MBZ1, MBD - 0.62, MBD + 0.62, 2.2, MBE, -1, MB_TAR, MB_LAP, mb)
c.boarding("x", MBZ0, MBX0, MBSX0, -0.3, MBE, 1, MB_TAR, MB_LAP, mb)              # the seaward end, round the gate
c.boarding("x", MBZ0, MBSX1, MBX1, -0.3, MBE, 1, MB_TAR, MB_LAP, mb)
c.boarding("x", MBZ0, MBSX0, MBSX1, 2.45, MBE, 1, MB_TAR, MB_LAP, mb)
for i in range(20):                                                               # the gables, a board at a time
    a, b = MBX0 + 7.6 * i / 20, MBX0 + 7.6 * (i + 1) / 20
    top = MBE + (MBR - MBE) * (1 - max(abs(a - MBC), abs(b - MBC)) / 3.8) + 0.12
    for z0 in (MBZ0, MBZ1 - 0.14):
        c.box(a, MBE, z0, b, top, z0 + 0.14, mb_tone(MB_TAR, 0.1))
for x, z in ((MBX0, MBZ0), (MBX1, MBZ0), (MBX0, MBZ1), (MBX1, MBZ1)):             # corner posts
    c.box(x - 0.09, -0.3, z - 0.09, x + 0.09, MBE, z + 0.09, mb_tone(MB_FRAME))
run, rise = 3.8 + 0.35, (MBR - MBE) * (3.8 + 0.35) / 3.8
hyp, pitch_ = math.hypot(run, rise), math.degrees(math.atan2(rise, run))
for s in (-1, 1):                                                                 # the roof: tarred boards, lapped
    mx, my = MBC + s * run / 2, MBR - rise / 2
    c.box(mx - hyp / 2, my + 0.08, MBZ0 - 0.4, mx + hyp / 2, my + 0.2, MBZ1 + 0.4, MB_ROOF, roll=-s * pitch_)
    z = MBZ0 - 0.4
    while z < MBZ1 + 0.4:
        c.box(mx - hyp / 2, my + 0.2, z - 0.02, mx + hyp / 2, my + 0.215, z + 0.02, mb_tone(MB_LAP, 0.12), roll=-s * pitch_)
        z += 0.42
    for zf in (MBZ0 - 0.4, MBZ1 + 0.34):                                          # a barge board on each end of it
        c.box(mx - hyp / 2, my - 0.02, zf, mx + hyp / 2, my + 0.2, zf + 0.06, mb_tone(MB_FRAME), roll=-s * pitch_)
c.box(MBC - 0.13, MBR + 0.1, MBZ0 - 0.42, MBC + 0.13, MBR + 0.26, MBZ1 + 0.42, MB_FRAME)   # the ridge board
# the street door, with a step up over the kerb to it
c.box(MBD - 0.56, 0.0, MBZ1 - 0.09, MBD + 0.56, 2.14, MBZ1 - 0.02, mb_tone(MB_DECK))
for i in range(1, 4):
    bx = MBD - 0.56 + 1.12 * i / 4
    c.box(bx - 0.008, 0.0, MBZ1 - 0.022, bx + 0.008, 2.14, MBZ1 - 0.014, (0.03, 0.028, 0.026))
for by in (0.4, 1.6):
    c.box(MBD - 0.56, by, MBZ1 - 0.025, MBD + 0.56, by + 0.09, MBZ1 + 0.0, MB_IRON, metal=True)
c.box(MBD + 0.36, 1.0, MBZ1 - 0.02, MBD + 0.44, 1.14, MBZ1 + 0.035, MB_IRON, metal=True)
for sx in (MBD - 0.7, MBD + 0.62):
    c.box(sx, 0.0, MBZ1 - 0.1, sx + 0.08, 2.24, MBZ1 + 0.04, mb_tone(MB_FRAME))
c.box(MBD - 0.7, 2.14, MBZ1 - 0.1, MBD + 0.7, 2.26, MBZ1 + 0.04, mb_tone(MB_FRAME))
c.box(MBD - 0.8, 0.0, MBZ1, MBD + 0.8, 0.09, MBZ1 + 0.4, mb_tone(MB_DECK, 0.05))
for n_, ang in enumerate((32, 148)):                                              # his sign: two oars, crossed on the gable
    ca, sa, zf = math.cos(math.radians(ang)), math.sin(math.radians(ang)), MBZ1 + 0.015 + 0.045 * n_
    c.box(MBC - 1.15, 3.3 - 0.024, zf, MBC + 1.15, 3.3 + 0.024, zf + 0.04, mb_tone(MB_ASH), roll=ang)
    c.box(MBC + ca * 0.84 - 0.32, 3.3 + sa * 0.84 - 0.08, zf + 0.008, MBC + ca * 0.84 + 0.32, 3.3 + sa * 0.84 + 0.08, zf + 0.032,
          mb_tone(MB_ASH), roll=ang)
c.box(MBD - 1.12, 2.62, MBZ1, MBD - 1.08, 2.66, MBZ1 + 0.42, MB_IRON, metal=True)   # a lamp by the door, dark by day
c.put("SM_Prop_Camp_Lantern_01", MBD - 1.1, 2.62, MBZ1 + 0.36, ghost=True)
# the water gate: the west leaf shut, the east one stood open on the channel, and his boat in the slip
for gx in (MBSX0, MBSX1):
    c.box(gx - 0.1, WATER_Y - 1.2, MBZ0 - 0.1, gx + 0.1, 2.57, MBZ0 + 0.1, mb_tone(MB_FRAME))
c.box(MBSX0 - 0.1, 2.45, MBZ0 - 0.1, MBSX1 + 0.1, 2.61, MBZ0 + 0.1, mb_tone(MB_FRAME))
mb_leaf(MBSX0, 0)
mb_leaf(MBSX1, 74)
c.put("SM_Prop_Rowboat_01", MBX0 + 3.92, WATER_Y - 0.28, MBZ0 + 3.1, yaw=3)
c.put("SM_Prop_Rowboat_01", MBX0 - 1.45, WATER_Y - 0.28, MBZ0 + 4.4, yaw=177)    # and one for hire, made fast alongside
c.box(MBX0 - 0.42, WATER_Y + 0.5, MBZ0 + 6.2, MBX0 - 0.4, 0.5, MBZ0 + 6.22, (0.55, 0.46, 0.30), roll=38)
c.place("merles.door", MBD, 0, MBZ1 + 1.2, "door", yaw=180, site="K20")
c.door("merles", MBD, 0, MBZ1, 0, to="boathouse", at="door", label="Merle's Boats", wide=1.3, tall=2.3,
       when="ended", shut="Merle's Boats. Barred on the inside.")

# K24 the Eel-Pots: night stalls along the Tarwalk, each with its lantern
for sx, syaw in ((-18.6, 84), (-22.6, 95), (22.0, 268)):
    sz = -1.6 if sx < 0 else 0.6
    c.put("SM_Bld_Leanto_01", sx, 0, sz, yaw=syaw)
    c.put("SM_Prop_Camp_Table_Small_01", sx, 0.03, sz - 0.2, yaw=syaw)
    c.put("SM_Prop_Camp_Lantern_01", sx + 0.9, 2.55, sz - 1.0, ghost=True)
    c.lamp(sx + 0.9, 1.9, sz - 1.0, energy=2.2, reach=6.5, shadow=False)

# lamp posts: the quay edge, the plaza, the Rise
for lx in (-52, -38, -24, -10, 22, 36, 50):
    post(lx, 0, QUAY_Z + 1.2, 0)
post(-14.2, 0, 0.8, 90, True)
post(2.6, 0, 9.0, -90, True, 3.0)
post(10.6, 0.9, 16.0, -90)
post(3.4, T1, 30.0, 90)
post(10.6, T2, 42.0, -90)
post(-24.0, T1, 23.4, 0)
post(30.0, T1, 28.6, 180)
c.lamp(-6.6, 2.5, 8.6, energy=2.4, reach=7.0)                       # the Gull's own door light
# the Mission's door: a brazier that is never let go out, and a bench for whoever is waiting on the pot
c.put("SM_Prop_Brazier_01", MX - 2.1, 0, MFRONT - 0.7)
c.box(MX - 2.24, 1.72, MFRONT - 0.84, MX - 1.96, 1.92, MFRONT - 0.56, (1.0, 0.58, 0.22), yaw=30, glow=5.0)
c.lamp(MX - 2.1, 2.1, MFRONT - 0.7, color=(1.0, 0.62, 0.30), energy=2.6, reach=8.0)
c.put("SM_Prop_Dwarf_Chair_Bench_01", MX + 2.6, 0, MFRONT - 0.55)
c.lamp(7.0, T2 + 3.4, 50.6, energy=2.8, reach=9.0, shadow=False)    # under the gate

# ================================================================ eyes
# ---------------------------------------------------------------- who is out on the Tarwalk
# Names are for the simulation's book. Nothing in the cell draws them.
HERO = "Chr_FantasyHero_Preset_%d"
WATCH = "SM_Chr_Soldier_0%d_Black"
GOODWIFE, GOODMAN = "SM_Gen_Chr_Peasent_Female_01", "SM_Gen_Chr_Peasent_Male_01"

# the Gull: two at the table, one drawing water, one with nowhere to be. The landlord is inside,
# behind his counter (cells/gilded_gull.py)
c.person(HERO % 4, -13.3, 0, 8.5, face=(-11.4, 8.2), job="maritime", call="Ship's mate")
c.person(GOODMAN, -9.5, 0, 7.6, face=(-11.4, 8.2), clip="idle_look", job="serf", call="Dockhand")
c.person(GOODWIFE, -6.9, 0, 3.5, face=(-8.2, 4.4), job="serf", call="Goodwife")
c.person(HERO % 45, -3.2, 0, 6.3, face=(-20.0, -14.0), clip="stand", job="maritime", call="Sailor")

# the Mission: a man who has come early for the pot
c.person(GOODMAN, MX + 2.6, 0, MFRONT - 0.95, face=(MX + 2.6, -20.0), clip="sit", seated=True, job="wastrel", call="Almsman")

# the Weighhouse: the harbormaster is inside at his desk (cells/weighhouse.py); hands by the cart and under the gantry
c.person(HERO % 7, 13.4, 0, -6.8, face=(11.6, -5.4), job="serf", call="Stevedore")
c.person(HERO % 46, 9.9, 0, -7.4, face=(13.4, -6.8), clip="idle_look", job="serf", call="Stevedore")
# he's carrying between the east pier and the Weighhouse
c.person(GOODMAN, 23.2, 0, -10.2, face=(20.0, -8.4), job="serf", call="Dockhand",
         beat=[((15.6, 1.0), 5), ((31.0, -9.0), 8)], linger=4)

# the Eel-Pots: somebody behind every table, and one customer
for sx in (-18.6, -22.6, 22.0):
    sz = -1.6 if sx < 0 else 0.6
    c.person(GOODWIFE if sx != -22.6 else HERO % 42, sx, 0, sz + 0.75, yaw=0, job="trade", call="Eel-seller")
c.person(HERO % 8, -18.9, 0, -3.5, face=(-18.6, -1.6), job="maritime", call="Sailor")

# the west pier: the first face anybody sees coming ashore
c.person(HERO % 5, -27.9, 0.1, head_a + 5.6, face=(-25.5, head_a + 0.9), clip="stand", job="maritime", call="Boatman")

# the hay cart, and two with the day's news on the Ropewynd landing
c.person(GOODMAN, -14.9, 0, -4.9, face=(-16.8, -3.2), job="serf", call="Carter's man",
         beat=[("gilded_gull.plaza", 7)], linger=9)
c.person(HERO % 42, 8.7, T1, 26.9, face=(9.4, 25.6), job="serf", call="Goodwife")
c.person(HERO % 4, 9.4, T1, 25.6, face=(8.7, 26.9), clip="idle_look", job="maritime", call="Ship's mate")

# the Watch: the sergeant at his post, a pair on Saltgate, one on each end of the Tarwalk
c.person(WATCH % 1, -1.0, T2, 44.6, face=(7.0, 40.0), clip="stand", name="Sergeant Vess", who="vess", job="watch", call="Sergeant of the Watch")
c.person(WATCH % 2, 4.7, T2, 49.0, yaw=0, clip="stand", job="watch", call="Watchman")
# and one off the post, down the Rise to the Tarwalk and up again
c.person(WATCH % 2, 9.3, T2, 49.0, yaw=0, job="watch", call="Watchman",
         beat=[((5.4, T1, 24.8), 5), ((8.6, 0, 6.4), 8), ((5.4, T1, 24.8), 3)], linger=15, pace=0.9)
# the west bar to the foot of the Rise and back: the Tarwalk's beat
c.person(WATCH % 1, -61.2, 0, -6.6, face=(0.0, -4.5), clip="stand", job="watch", call="Watchman",
         beat=[((-30.0, -3.0), 4), ((3.0, -1.5), 10), ((-30.0, -5.5), 3)], linger=12, pace=0.9)
c.person(WATCH % 1, 61.2, 0, -2.4, face=(0.0, -4.5), job="watch", call="Watchman")

# who stands at the stands (game/passage.gd's STANDS): a waterman on the quay outside Merle's door, and
# Carter Weyland at the Weighhouse with his eye on the hay cart, which is his
c.person(HERO % 7, MBD - 1.5, 0, MBZ1 + 1.6, face=(MBD - 1.0, MBZ1 + 6.0), clip="stand", job="maritime", call="Waterman",
         hours=(5, 21))
c.person(GOODMAN, 16.6, 0, 0.5, face=(19.0, -3.0), name="Carter Weyland", who="weyland", job="serf", call="Carter",
         beat=[((-13.6, -3.4), 12)], linger=45, pace=0.85, hours=(6, 19))
# Sergeant Brakk at the foot of the Rise, where his guardhouse would be, and up to Vess's post and down once in a while
c.person(WATCH % 2, 7.6, 0, 6.0, face=(3.0, -1.5), clip="stand", name="Sergeant Brakk", who="brakk", job="watch",
         call="Sergeant of the guardhouse", beat=[((5.4, T1, 24.8), 4), ((1.0, T2, 43.6), 20)], linger=90, pace=0.9,
         hours=(6, 22))
# Haddie Longline, first onto the west pier in the morning and last off it, at the end over the deep water
c.person(HERO % 45, -28.6, 0.1, head_a + 2.6, face=(-34.0, head_a - 2.0), clip="idle_look", name="Haddie Longline",
         who="haddie", job="maritime", call="Line-fisher", hours=(4, 20))

c.camera("arrival", [-24.5, 2.3, head_a + 0.5], [-2.0, 5.0, 16.0], 62)
# what the title looks at: the same water you come in over, turned so the town stands to the
# right of the glass and the words have the left of it
c.camera("title", [-24.2, 2.7, head_a + 0.6], [6.0, 6.4, 9.0], 56)
c.camera("plaza", [-15.5, 1.7, -7.5], [-4.5, 3.6, 12.0], 66)
c.camera("the gull", [-9.6, 1.7, -2.4], [-4.6, 4.3, 12.0], 64)
c.camera("weighhouse", [27.0, 1.7, -9.0], [14.0, 4.6, 5.0], 64)
c.camera("the mission", [41.5, 1.7, -9.6], [MX + 2.2, 7.4, 3.0], 70)
c.camera("the mission door", [MX - 2.6, 1.7, -6.2], [MX + 0.4, 2.2, 1.0], 62)
c.camera("the drowned-name wall", [42.2, 0.35, -16.6], [46.4, 0.1, -12.1], 58)
c.camera("the lantern from the pier", [-22.0, 1.9, -24.0], [TX, 12.0, TZ], 50)
c.camera("tarwalk east", [-40.0, 1.75, -6.6], [8.0, 3.4, -3.0], 62)
c.camera("the rise", [7.3, 1.75, -3.0], [7.0, 7.6, 46.0], 62)
c.camera("down to the water", [8.6, T2 + 2.3, 47.5], [2.0, 0.5, -30.0], 60)
c.camera("ropewynd", [-30.0, T1 + 1.7, 26.2], [6.0, T1 + 2.6, 26.0], 62)
c.camera("the netters gate", [36.0, T1 + 1.7, 26.6], [NET_X, T1 + 2.2, 26.0], 60)
c.camera("branns", [14.2, T1 + 1.7, 27.4], [BRX + 0.4, T1 + 2.0, BRW], 60)
c.camera("at the gull door", [-1.5, 1.6, 2.2], [-9.0, 1.2, 8.4], 52)
c.camera("the watch", [9.6, T2 + 1.6, 41.6], [3.0, T2 + 1.1, 48.6], 56)
c.camera("merles boats", [29.4, 1.7, -5.6], [MBC + 0.3, 2.3, MBZ1], 64)
c.camera("the boathouse from the pier", [34.7, 1.75, -25.2], [MBC + 0.8, 0.9, MBZ0 + 2.0], 58)
c.camera("overview", [-58.0, 30.0, -52.0], [2.0, 2.0, 18.0], 55)
# ================================================================ K09 Ulwer's Pitchfield
# The tar and pitch yard, on the quay's edge past the Ropewalk: two cauldrons, barrels, a reek you
# can see, and not one lamp inside the fence. Lean-staffed on purpose. He sleeps over the way.
from interiors import plain  # noqa: E402
PX0, PX1, PZ0, PZ1 = -60.0, -53.8, -11.1, -7.3
PITCH = (0.07, 0.065, 0.06)
c.box(PX0 + 0.1, 0.0, PZ0, PX1 - 0.1, 0.02, PZ1 - 0.1, (0.11, 0.10, 0.095))            # the ground, black with it
for k, (sx, sz, sw, sd) in enumerate(((-58.6, -9.6, 1.9, 1.3), (-55.5, -9.0, 1.5, 1.7), (-57.0, -10.3, 1.2, 0.7))):
    c.box(sx - sw / 2, 0.02, sz - sd / 2, sx + sw / 2, 0.03, sz + sd / 2, PITCH, yaw=k * 25)
for fx in (PX0, PX0 + 1.59, PX1 - 1.59):                                             # the street side, and the gap he stands in
    c.put("SM_Prop_Fence_01", fx, 0, PZ1, scale=(1, 0.75, 1))
for fx in (PX0, PX1):
    for fz in (PZ1, PZ1 - 1.59):
        c.put("SM_Prop_Fence_01", fx, 0, fz, yaw=90, scale=(1, 0.75, 1))
for n, (kx, kz) in enumerate(((-58.3, -9.3), (-55.6, -9.7))):                        # the cauldrons
    for a in range(8):
        ax, az = kx + 0.62 * math.cos(a * math.pi / 4), kz + 0.62 * math.sin(a * math.pi / 4)
        c.box(ax - 0.13, 0.0, az - 0.13, ax + 0.13, 0.2 + (a % 3) * 0.03, az + 0.13, (0.25, 0.24, 0.23), yaw=a * 45)
    c.box(kx - 0.3, 0.02, kz - 0.3, kx + 0.3, 0.1, kz + 0.3, (1.0, 0.42, 0.12), glow=2.5)
    for dx, dz in ((-0.38, -0.38), (0.38, -0.38), (-0.38, 0.38), (0.38, 0.38)):
        c.box(kx + dx - 0.03, 0.0, kz + dz - 0.03, kx + dx + 0.03, 0.42, kz + dz + 0.03, (0.1, 0.1, 0.11), metal=True)
    c.put("SM_Prop_Camp_Pot_07", kx, 0.03, kz, yaw=n * 40, scale=1.5)
    c.box(kx - 0.26, 1.46, kz - 0.26, kx + 0.26, 1.5, kz + 0.26, PITCH, yaw=n * 40)
    c.box(kx + 0.2, 0.9, kz - 0.03, kx + 0.25, 2.3, kz + 0.03, (0.30, 0.22, 0.14), roll=11)   # the paddle, left in
    c.lamp(kx, 0.5, kz + 0.7, color=(1.0, 0.55, 0.25), energy=1.6, reach=5.0, shadow=False)
    c.smoke(kx, 1.7, kz, size=1.3)
for k in range(6):                                                                    # filled, bunged, waiting on a ship
    c.put("SM_Prop_Barrel_01", PX0 + 1.75 + k * 0.82, 0, PZ0 + 0.45, yaw=k * 37)
c.put("SM_Prop_Barrel_Stack_01", PX0 + 0.75, 0, -9.3, yaw=90)
c.box(-55.0, 0.0, -8.25, -54.15, 0.38, -7.6, (0.62, 0.55, 0.40), yaw=8)               # sand, by the gate, and what to throw it with
c.box(-54.8, 0.38, -8.1, -54.35, 0.5, -7.75, (0.66, 0.59, 0.43), yaw=20)
for k in range(3):
    c.box(-54.45, 0.0, -9.0 - k * 0.42, -54.15, 0.3, -8.7 - k * 0.42, (0.33, 0.25, 0.16))
    c.box(-54.42, 0.3, -8.97 - k * 0.42, -54.18, 0.32, -8.73 - k * 0.42, (0.62, 0.55, 0.40))
c.put("SM_Gen_Prop_Barrel_Wood_01", -54.35, 0, -10.4)                                 # and water
c.box(-54.58, 0.9, -10.63, -54.12, 0.93, -10.17, (0.10, 0.14, 0.17))
c.person(HERO % 90, -56.1, 0, -8.6, face=(-56.1, 0.0), clip="stand", name="Pitch-Master Ulwer", who="ulwer", job="maritime",
         call="Pitch-master", hours=(6, 20), **plain("m", "04_A", 12, 8))
c.person(GOODMAN, -57.2, 0, -8.8, face=(-58.3, -9.3), clip="idle_look", job="serf", call="Pitch-boiler", hours=(6, 19))

# ================================================================ K22 the Netmenders' Arcade
# A board colonnade leant on three house fronts where the west pier comes ashore, and it leaks.
# Withy on the bench by her own door, four menders on her twine, and everything that lands in view.
AX0, AX1, AZW, AZE = -34.6, -28.4, 1.0, -1.5
APOST, ANET, ATWINE = (0.30, 0.22, 0.14), (0.17, 0.16, 0.13), (0.44, 0.39, 0.27)
ACZ = (AZW + AZE) / 2
for px in (AX0, -32.45, -30.6, AX1):
    c.box(px - 0.08, 0.0, AZE - 0.08, px + 0.08, 2.5, AZE + 0.08, APOST)
    c.box(px - 0.14, 0.0, AZE - 0.14, px + 0.14, 0.18, AZE + 0.14, (0.33, 0.32, 0.30))
    c.box(px - 0.05, 2.715, ACZ - 1.3, px + 0.05, 2.815, ACZ + 1.3, APOST, pitch=-9.3)     # a rafter, wall to eave
c.box(AX0 - 0.15, 2.5, AZE - 0.07, AX1 + 0.15, 2.62, AZE + 0.07, APOST)
c.box(AX0 - 0.15, 2.9, AZW - 0.12, AX1 + 0.15, 3.0, AZW, APOST)
n, bx = 0, AX0 - 0.2
while bx < AX1 + 0.1:                                                                 # the boards, and the two that went
    w = 0.42 + (n * 7 % 3) * 0.06
    if n not in (3, 9):
        g = 0.30 + (n * 5 % 4) * 0.02
        c.box(bx, 2.815, ACZ - 1.55, bx + w, 2.85, ACZ + 1.45, (g, g * 0.78, g * 0.55), pitch=-9.3, roll=5 if n == 6 else 0)
    bx += w + 0.03
    n += 1
for b0, b1 in ((AX0 + 0.2, -32.5), (-30.5, AX1 - 0.2)):                               # a bench either side of her door
    c.box(b0, 0.40, 0.45, b1, 0.46, 0.92, (0.38, 0.29, 0.19))
    for lx in (b0 + 0.1, b1 - 0.16):
        c.box(lx, 0.0, 0.5, lx + 0.06, 0.40, 0.88, APOST)
for ncx, nw in ((-33.52, 1.7), (-29.5, 1.8)):                                         # a net hung in each end bay, to be gone over
    for k in range(12):
        x = ncx - nw / 2 + k * nw / 11
        c.box(x - 0.007, 0.75, AZE - 0.007, x + 0.007, 2.5, AZE + 0.007, ATWINE)
    for k in range(11):
        c.box(ncx - nw / 2, 0.8 + k * 0.16 - 0.007, AZE - 0.007, ncx + nw / 2, 0.8 + k * 0.16 + 0.007, AZE + 0.007, ATWINE)
    c.box(ncx - nw / 2, 0.70, AZE - 0.03, ncx + nw / 2, 0.76, AZE + 0.03, (0.40, 0.38, 0.33))
c.box(-34.0, 0.0, -1.15, -33.1, 0.2, -0.5, ANET, yaw=12)                              # ... and what's waiting its turn
c.box(-33.8, 0.2, -1.0, -33.3, 0.32, -0.65, (0.20, 0.19, 0.15), yaw=40)
c.box(-29.2, 0.0, -1.1, -28.6, 0.16, -0.4, ANET, yaw=-18)
for k, (fx, fz) in enumerate(((-33.4, 0.62), (-29.7, 0.7), (-28.9, 0.58))):          # twine, on the benches
    c.box(fx - 0.07, 0.46, fz - 0.07, fx + 0.07, 0.6, fz + 0.07, (0.62, 0.54, 0.36), yaw=k * 30)
c.person(HERO % 24, -30.15, 0, 0.66, face=(-30.15, -10.0), clip="sit", seated=True, name="Grandmother Withy", who="withy",
         job="maritime", call="Old netmender", hours=(6, 20), **plain("f", "01_B"))
c.person(GOODWIFE, -29.15, 0, 0.66, face=(-29.15, -10.0), clip="sit", seated=True, job="maritime", call="Netmender", hours=(6, 20))
c.person(HERO % 39, -33.0, 0, 0.66, face=(-33.0, -10.0), clip="sit", seated=True, job="maritime", call="Netmender", hours=(6, 20),
         **plain("f", "03_A"))
c.person(GOODMAN, -34.0, 0, 0.66, face=(-34.0, -10.0), clip="sit", seated=True, job="maritime", call="Netmender", hours=(7, 19))
c.person(HERO % 13, -29.5, 0, -0.85, face=(-29.5, -1.5), clip="idle_look", job="maritime", call="Netmender", hours=(6, 20),
         **plain("m", "02_B", 5))
c.camera("pitchfield", [-52.3, 2.3, -5.4], [-57.4, 0.7, -9.6], 60)
c.camera("the arcade", [-26.6, 1.7, -3.4], [-32.0, 1.3, 0.2], 60)
c.area("Pitchfield", PX0, PZ0, PX1, PZ1)
c.area("The Netmenders' Arcade", AX0, AZE, AX1, AZW)

# the parts of the street the map names (M)
c.area("The Tarwalk", -64.2, QUAY_Z, 64.2, 0)
c.area("The Gull's plaza", -15, 0, RISE_X0, 12)
c.area("Saltgate Rise", RISE_X0, 0, RISE_X1, 41)
c.area("Ropewynd", -48, 23, 48, 29)
c.area("The gate court", -5, 41, 19, 50)
c.title = ("The Docks of Granadad", "The Tarwalk", "")
# lit for the evening you step ashore in; "sky": "open" lets the hour move it from there
c.defaults = {"mood": "gold", "sun": "-112,19", "sky": "open"}

if __name__ == "__main__":
    c.write()
