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


# ---------------------------------------------------------------- frames
class Frame:
    """A local frame: pieces are placed in its coordinates so a whole house can be turned or scaled."""

    def __init__(self, x, y, z, yaw=0.0, s=1.0, skin=None):
        self.x, self.y, self.z, self.yaw, self.s, self.skin = x, y, z, yaw, s, skin

    def at(self, lx, ly, lz):
        r = math.radians(self.yaw)
        cs, sn = math.cos(r), math.sin(r)
        return (self.x + (lx * cs + lz * sn) * self.s, self.y + ly * self.s,
                self.z + (-lx * sn + lz * cs) * self.s)

    def put(self, prefab, lx=0.0, ly=0.0, lz=0.0, lyaw=0.0, ls=1.0, **kw):
        x, y, z = self.at(lx, ly, lz)
        if "Chimney_0" in prefab and self.y < 8.0 and rng.random() < 0.34:
            c.smoke(x, y + 4.5 * self.s * ls, z, 0.9 * self.s)
        c.put(prefab, x, y, z, yaw=self.yaw + lyaw, scale=self.s * ls, mat=kw.pop("mat", self.skin), **kw)

    def sub(self, lx, ly, lz, lyaw=0.0, ls=1.0, skin=None):
        x, y, z = self.at(lx, ly, lz)
        return Frame(x, y, z, self.yaw + lyaw, self.s * ls, skin or self.skin)


def face(side, front="x"):
    """The yaw that turns a stack's front to a compass side."""
    base = {"n": 90, "e": 0, "s": 270, "w": 180}[side]
    return base if front == "x" else base + 90


def pick(stem, n):
    return "%s%s_%02d" % (F, stem, rng.randint(1, n))


def stack(fr, kind, front="x", top=None, door=True, dormers=True, chimney=True):
    """One house, built the way the kit's own town stacks them. Front is local +x (the eave side) or +z
    (the gable end)."""
    if kind == "jetty":       # stone-footed ground floor, a jettied upper storey over it
        fr.put(pick("Foundation", 7))
        fr.put(pick("RoomTop", 7), 0, 2.62, 0)
        side = rng.choice([-1, 1])
        if top == "small":
            fr.put(pick("TopRoomSmall", 7), 0, 4.88, 1.24 * side)
        elif top == "tall":
            fr.put(pick("RoomTall", 6), 0, 5.50, 1.29 * side, 180)
        if door:
            if front == "x":
                fr.put(F + "Door_03", 1.66, 0, 0, 90)
            else:
                fr.put(F + "Door_02", 0, 0, 2.56, 0)
        if dormers:
            for dz in (1.32, -1.37):
                if top and dz * side > 0:
                    continue
                fr.put(F + rng.choice(["Window_03", "Window_03", "Window_02"]), 1.42, 5.06, dz, 90)
            if not top and rng.random() < 0.6:
                fr.put(F + "Window_02", -1.41, 4.63, 1.62, 270)
        if chimney:
            fr.put(F + "Chimney_03", -0.56, 5.35, -2.07 * side if top else 2.07)
    elif kind == "rock":      # rough stone footing, taller
        fr.put(F + "FoundationRock_01")
        fr.put(pick("RoomTop", 7), 0, 2.69, 0)
        side = rng.choice([-1, 1])
        if top == "tall":
            fr.put(pick("RoomTall", 6), 0, 5.57, 1.29 * side, 180)
        elif top == "small":
            fr.put(pick("TopRoomSmall", 7), 0, 4.95, 1.24 * side)
        if door:
            if front == "x":
                fr.put(F + "Door_03", 1.68, 0, 0, 90)
            else:
                fr.put(F + "Door_02", 0, 0, 2.58, 0)
        if dormers:
            for dz in (1.32, -1.37):
                if top and dz * side > 0:
                    continue
                fr.put(F + "Window_03", 1.42, 5.13, dz, 90)
        if chimney:
            fr.put(F + "Chimney_03", -0.56, 5.42, -2.07 * side if top else 2.07)
    elif kind == "beams":     # an open timber undercroft with a loft over it: net lofts, boat sheds
        fr.put(F + "Foundation_Beams_01", 0, -0.16, 0, 0, 0.91)
        fr.put(pick("RoomTop", 7), 0, 2.29, 0, 0, 0.85)
    elif kind == "room":      # a one-storey house, roof and all
        fr.put(pick("Room", 7))
        if top == "small":
            fr.put(pick("TopRoomSmall", 7), 0, 3.20, 0.68 * rng.choice([-1, 1]), 0, 0.9)
        if door:
            if front == "z":
                fr.put(F + "Door_03", 0, 0, 3.07, 0)
            else:
                fr.put(F + "Door_03", 1.91, 0, 0, 90)
        if chimney:
            fr.put(F + "Chimney_03", -1.3, 2.4, -1.6)


SPAN = {"jetty": (6.86, 5.43), "rock": (6.86, 5.43), "beams": (5.83, 4.62), "room": (6.38, 5.04)}


def row(x0, x1, zfront, side, y, recipes, skins, lo=0.97, hi=1.07):
    """A terrace of houses between x0 and x1, fronts on the line z = zfront, facing north or south."""
    x = x0
    sign = 1 if side == "n" else -1
    while True:
        kind, front, top = rng.choice(recipes)
        along, across = SPAN[kind] if front == "x" else SPAN[kind][::-1]
        s = rng.uniform(lo, hi)
        if x + along * s > x1 + 1.2:
            break
        fr = Frame(x + along * s / 2, y, zfront + sign * (across * s / 2 + rng.uniform(0.0, 0.5)),
                   face(side, front) + rng.uniform(-2.0, 2.0), s, rng.choice(skins))
        stack(fr, kind, front, top)
        x += along * s + rng.uniform(-0.25, 0.2)
    return x


# ---------------------------------------------------------------- paving
def tile(prefab, x, z, y=0.0, turn=0, **kw):
    """A 3 m paving tile over [x, x+3] x [z, z+3], turned in quarter turns about its own middle."""
    r = math.radians(90 * turn)
    ox = 1.5 * math.cos(r) - 1.5 * math.sin(r)
    oz = -1.5 * math.sin(r) - 1.5 * math.cos(r)
    c.put(prefab, x + 1.5 - ox, y, z + 1.5 - oz, yaw=90 * turn, **kw)


COBBLE = ["SM_Env_Path_Cobble_01", "SM_Env_Path_Cobble_02"]
FLAGS = ["SM_Env_Path_Stone_01", "SM_Env_Path_Stone_02", "SM_Env_Path_Stone_03"]


def pave(x0, z0, x1, z1, y, kinds, mat=None):
    x = x0
    while x < x1 - 0.1:
        z = z0
        while z < z1 - 0.1:
            tile(rng.choice(kinds), x, z, y, rng.randint(0, 3), mat=mat)
            z += 3.0
        x += 3.0


def pave_ramp(x0, x1, z0, z1, y0, y1):
    """Cobbles laid up a climbing street (it climbs towards +z)."""
    run, rise = z1 - z0, y1 - y0
    slope = math.hypot(run, rise)
    ang = math.degrees(math.atan2(rise, run))
    n = max(1, round(slope / 3.0))
    stretch = slope / (3.0 * n)
    for i in range(n):
        t = (i + 1) / n
        x = x0
        while x < x1 - 0.1:
            c.put(rng.choice(COBBLE), x, y0 + rise * t + 0.02, z0 + run * t, pitch=-ang, scale=(1, 1, stretch))
            x += 3.0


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
_stack, _lots = stack, []


def stack(fr, *a, **kw):  # noqa: F811
    marks = (len(c.placements), len(c.smokes))
    _stack(fr, *a, **kw)
    _lots.append((fr.x,) + marks + (len(c.placements), len(c.smokes)))


row(25.5, 62, 0.6, "n", 0, WORK + [("beams", "x", None)], [TERRA, TERRA, SLATE])
stack = _stack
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

# ================================================================ Ropewynd
UP = [("jetty", "x", None), ("jetty", "x", "small"), ("room", "x", None), ("rock", "x", "small"),
      ("jetty", "z", "small"), ("room", "z", "small")]
row(-112, 3.4, 22.6, "s", T1, UP, [TERRA, TERRA_L, TERRA])
row(10.8, 112, 22.6, "s", T1, UP, [TERRA, TERRA_L, SLATE])
row(-112, 3.4, 29.4, "n", T1, UP + [("jetty", "z", "tall")], [TERRA, TERRA_L, TERRA])
row(10.8, 112, 29.4, "n", T1, UP + [("jetty", "z", "tall")], [TERRA, TERRA, SLATE])
c.place("ropewynd.crossing", 7, T1, 26, "crossing")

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
def bar(x, y, z0, z1, gate_z):
    """A wall across a street with an arch through it: the way on to the next cell."""
    z = z0 + 2.7
    while z < z1 + 2.6:
        gate = abs(z - gate_z) < 2.7
        c.put("SM_Bld_Castle_Wall_Gate_01" if gate else "SM_Bld_Castle_Wall_01", x, y, z, yaw=90, mat=SLATE)
        c.put("SM_Bld_Castle_Tower_Wall_Top_01", x, y + 5.09, z, yaw=90, scale=(1.08, 1, 1), mat=SLATE)
        z += 5.4


for side in (-1, 1):
    bx = 64.2 * side
    bar(bx, 0, -12.6, 0.4, -4.5)                                    # the Tarwalk's two water gates
    for i in range(4):
        c.put("SM_Bld_Castle_Tower_%02d" % (1 + i % 4), bx, -2.4 + 3.02 * i, -12.9, scale=1.1, mat=SLATE)
    c.put("SM_Bld_Castle_Tower_Top_01", bx, -2.4 + 3.02 * 4 + 0.3, -12.9, scale=1.1, mat=SLATE)
    c.lamp(bx, 3.6, -4.5, energy=2.2, reach=7.0, shadow=False)
    c.place("tarwalk.%s" % ("west" if side < 0 else "east"), bx, 0, -4.5, "gate",
            leads="Herring Lane and the fish market" if side < 0 else "the Gullet")
    # Ropewynd ends on a house set across it
    stack(Frame(51.6 * side, T1, 26.0, face("w" if side > 0 else "e", "z"), 1.12, TERRA), "jetty", "z", "tall")

# ================================================================ the quay, the piers, the water
BOLLARD = "SM_Prop_Camp_Wood_Pole_02"
x = -60.0
while x <= 60:
    c.put(BOLLARD, x, -1.45, QUAY_Z + 0.55, yaw=rng.uniform(0, 90), roll=rng.uniform(-3, 3))
    x += 6.0


def pier(px, length, y=-0.14):
    """A timber finger pier out from the seawall at x = px."""
    n = max(1, round(length / 6.9))
    for i in range(n):
        zc = QUAY_Z - 3.4 - 6.9 * i
        c.put("SM_Prop_Camp_Wood_Floor_0%d" % rng.choice([1, 1, 2]), px, y, zc, yaw=90 + rng.uniform(-1.5, 1.5),
              mat=None)
        for side in (-2.75, 2.75):
            for dz in (-2.6, 1.0):
                c.put(BOLLARD, px + side, -1.5 + rng.uniform(-0.3, 0.2), zc + dz, yaw=rng.uniform(0, 90),
                      roll=rng.uniform(-4, 4), pitch=rng.uniform(-3, 3))
    c.box(px - 2.4, -0.5, QUAY_Z - 6.9 * n - 0.2, px + 2.4, y + 0.02, QUAY_Z + 0.3, TIMBER)   # the deck under the planks
    return QUAY_Z - 6.9 * n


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
CASKS = ["SM_Gen_Prop_Barrel_Wood_01", "SM_Gen_Prop_Barrel_Wood_02", "SM_Gen_Prop_Barrel_Wood_03",
         "SM_Prop_Barrel_01", "SM_Prop_Barrel_02", "SM_Prop_Barrel_Small_01"]
CRATES = ["SM_Gen_Prop_Crate_02", "SM_Gen_Prop_Crate_03", "SM_Prop_Crate_01", "PolygonKnights/SM_Prop_Crate_01"]
SACKS = ["SM_Gen_Prop_Sack_01", "SM_Gen_Prop_Sack_02", "SM_Gen_Prop_Sack_Stack_01", "SM_Gen_Prop_Sack_Stack_02",
         "SM_Gen_Prop_Sack_04"]


def heap(x, z, n, spread, y=0.0, kinds=None):
    """A stand of cargo: nothing standing inside anything else."""
    kinds = kinds or (CASKS + CASKS + CRATES + SACKS)
    done = []
    tries = 0
    while len(done) < n and tries < n * 30:
        tries += 1
        a, r = rng.uniform(0, math.tau), spread * math.sqrt(rng.random())
        px, pz = x + r * math.cos(a), z + r * math.sin(a)
        if any(math.hypot(px - qx, pz - qz) < 1.05 for qx, qz in done):
            continue
        done.append((px, pz))
        k = rng.choice(kinds)
        c.put(k, px, y, pz, yaw=rng.uniform(0, 360))
        if "Crate" in k and rng.random() < 0.35:
            c.put(rng.choice(CASKS[-1:] + SACKS[:2]), px + rng.uniform(-0.1, 0.1), y + 0.86, pz, yaw=rng.uniform(0, 360))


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

# K24 the Eel-Pots: night stalls along the Tarwalk, each with its lantern
for sx, syaw in ((-18.6, 84), (-22.6, 95), (22.0, 268)):
    sz = -1.6 if sx < 0 else 0.6
    c.put("SM_Bld_Leanto_01", sx, 0, sz, yaw=syaw)
    c.put("SM_Prop_Camp_Table_Small_01", sx, 0.03, sz - 0.2, yaw=syaw)
    c.put("SM_Prop_Camp_Lantern_01", sx + 0.9, 2.55, sz - 1.0, ghost=True)
    c.lamp(sx + 0.9, 1.9, sz - 1.0, energy=2.2, reach=6.5, shadow=False)

# lamp posts: the quay edge, the plaza, the Rise
def post(x, y, z, yaw, shadow=False, energy=2.6):
    c.put("SM_Prop_Lampost_01", x, y, z, yaw=yaw, mat=PLAIN)
    r = math.radians(yaw)
    lx, ly, lz = x + 1.04 * math.sin(r), y + 2.30, z + 1.04 * math.cos(r)
    c.box(lx - 0.07, ly - 0.12, lz - 0.07, lx + 0.07, ly + 0.12, lz + 0.07, (1.0, 0.72, 0.36), glow=5.0)
    c.lamp(lx, ly, lz, energy=energy, reach=9.5, shadow=shadow)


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

# the Gull: the landlord in his doorway, two at the table, one drawing water, one with nowhere to be
c.person(HERO % 6, -6.3, 0, 8.6, face=(-5.5, 0.0), clip="stand", name="Master Venn", who="venn", job="trade", call="Landlord")
c.person(HERO % 4, -13.3, 0, 8.5, face=(-11.4, 8.2), job="maritime", call="Ship's mate")
c.person(GOODMAN, -9.5, 0, 7.6, face=(-11.4, 8.2), clip="idle_look", job="serf", call="Dockhand")
c.person(GOODWIFE, -6.9, 0, 3.5, face=(-8.2, 4.4), job="serf", call="Goodwife")
c.person(HERO % 45, -3.2, 0, 6.3, face=(-20.0, -14.0), clip="stand", job="maritime", call="Sailor")

# the Mission: a man who has come early for the pot
c.person(GOODMAN, MX + 2.6, 0, MFRONT - 0.95, face=(MX + 2.6, -20.0), clip="sit", seated=True, job="wastrel", call="Almsman")

# the Weighhouse: the harbormaster is inside at his desk (cells/weighhouse.py); hands by the cart and under the gantry
c.person(HERO % 7, 13.4, 0, -6.8, face=(11.6, -5.4), job="serf", call="Stevedore")
c.person(HERO % 46, 9.9, 0, -7.4, face=(13.4, -6.8), clip="idle_look", job="serf", call="Stevedore")
c.person(GOODMAN, 23.2, 0, -10.2, face=(20.0, -8.4), job="serf", call="Dockhand")

# the Eel-Pots: somebody behind every table, and one customer
for sx in (-18.6, -22.6, 22.0):
    sz = -1.6 if sx < 0 else 0.6
    c.person(GOODWIFE if sx != -22.6 else HERO % 42, sx, 0, sz + 0.75, yaw=0, job="trade", call="Eel-seller")
c.person(HERO % 8, -18.9, 0, -3.5, face=(-18.6, -1.6), job="maritime", call="Sailor")

# the west pier: the first face anybody sees coming ashore
c.person(HERO % 5, -27.9, 0.1, head_a + 5.6, face=(-25.5, head_a + 0.9), clip="stand", job="maritime", call="Boatman")

# the hay cart, and two with the day's news on the Ropewynd landing
c.person(GOODMAN, -14.9, 0, -4.9, face=(-16.8, -3.2), job="serf", call="Carter's man")
c.person(HERO % 42, 8.7, T1, 26.9, face=(9.4, 25.6), job="serf", call="Goodwife")
c.person(HERO % 4, 9.4, T1, 25.6, face=(8.7, 26.9), clip="idle_look", job="maritime", call="Ship's mate")

# the Watch: the sergeant at his post, a pair on Saltgate, one on each end of the Tarwalk
c.person(WATCH % 1, -1.0, T2, 44.6, face=(7.0, 40.0), clip="stand", name="Sergeant Vess", who="vess", job="watch", call="Sergeant of the Watch")
c.person(WATCH % 2, 4.7, T2, 49.0, yaw=0, clip="stand", job="watch", call="Watchman")
c.person(WATCH % 2, 9.3, T2, 49.0, yaw=0, job="watch", call="Watchman")
c.person(WATCH % 1, -61.2, 0, -6.6, face=(0.0, -4.5), clip="stand", job="watch", call="Watchman")
c.person(WATCH % 1, 61.2, 0, -2.4, face=(0.0, -4.5), job="watch", call="Watchman")

c.camera("arrival", [-24.5, 2.3, head_a + 0.5], [-2.0, 5.0, 16.0], 62)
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
c.camera("at the gull door", [-1.5, 1.6, 2.2], [-9.0, 1.2, 8.4], 52)
c.camera("the watch", [9.6, T2 + 1.6, 41.6], [3.0, T2 + 1.1, 48.6], 56)
c.camera("overview", [-58.0, 30.0, -52.0], [2.0, 2.0, 18.0], 55)
c.title = ("The Docks of Granadad", "The Tarwalk", "")
c.defaults = {"mood": "gold", "sun": "-112,19"}

if __name__ == "__main__":
    c.write()
