#!/usr/bin/env python3
"""The Netters' Compound -- forty families on ground a widow holds, at the east end of Ropewynd.

You come in under the gate arch off the wynd. The plaque is on the wall inside it, under the gate
lamp, and that lamp's the only one the place has. The court is the wings' front doors, a well, the
wash and the net racks. The east wing shuts the far side: a low block with a flat top, a way
through under the middle of it, and a stair in the court up to the deck the roof people rent. Their
tents are up there, over the Marrow kitchen.

The Marrow door isn't off the court. Go through under the wing and you're in the lane behind it,
where the lamps don't reach: the door's on your left, and the gap in the old wall ahead is the
Gullet's back lane.

Nobody's stood in the Marrow doorway and no light shows under it: the case (game/eviction.gd)
says when they're home.

North is -z. The court's floor is y 0, and its origin is its north-west corner inside the wall.

    python cells/netters.py        writes licensed/scenes/netters.json
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from cellkit import Cell  # noqa: E402
from townkit import CASKS, COBBLE, CRATES, SACKS, Town  # noqa: E402

c = Cell("netters")
rng = random.Random(1702)
dr = random.Random(41)        # the dressing's own dice, so moving a crate doesn't move a house

# ---------------------------------------------------------------- skins
ATLAS = "PolygonKnights/Textures/PolygonKnights_%s.png"
TERRA = c.swatch("kn_terra", "PolyKnights_01", ATLAS % "03_Dark")
TERRA_L = c.swatch("kn_terra_light", "PolyKnights_01", ATLAS % "03")
PLAIN = c.swatch("kn_plain", "PolyKnights_01", ATLAS % "01_Dark")
GREY = c.swatch("kn_grey", "PolyKnights_01", ATLAS % "04_Dark")
c.house_skin["PolyKnights_01"] = TERRA
EARTH = (0.30, 0.27, 0.24)
MUD = (0.20, 0.185, 0.165)
STONE = (0.40, 0.385, 0.365)
STONE_D = (0.31, 0.30, 0.29)
TIMBER = (0.27, 0.19, 0.12)
TIMBER_D = (0.17, 0.125, 0.085)
PALE_WOOD = (0.47, 0.37, 0.25)
IRON = (0.11, 0.11, 0.115)
DARK = (0.035, 0.035, 0.04)
HIDE = (0.33, 0.24, 0.16)
F = "SM_Bld_House_"

W, D = 24.0, 16.0             # the court, wall to wing and wing to wing
MID = 8.0                     # the line the gate, the way through and the gap in the old wall are on
WX0, WX1 = 24.0, 29.4         # the east wing
WAY0, WAY1 = 6.3, 9.7         # the way through under it
DECK = 2.9                    # its flat top, where the roof people are
LX1 = 33.7                    # the lane's far side: the old wall
UP = [("jetty", "x", None), ("jetty", "x", "small"), ("room", "x", None), ("rock", "x", "small")]

t = Town(c, rng, timber=TIMBER, lamp_skin=PLAIN)
stack, row, pave, heap = t.stack, t.row, t.pave, t.heap


def tone(col, lo=0.88, hi=1.1, dice=dr):
    k = dice.uniform(lo, hi)
    return tuple(min(1.0, v * k) for v in col)


# ================================================================ ground
c.box(-40, -5, -40, 80, -0.02, 56, EARTH)
pave(0, 0, W, D, 0, COBBLE)
c.box(-7.0, -0.02, MID - 2.4, 0.0, 0.03, MID + 2.4, tone(EARTH))                      # under the arch, trodden
c.box(WX0, -0.02, WAY0, LX1 + 3.0, 0.035, WAY1, MUD)                                 # the way through, and on out
c.box(WX1, -0.02, -1.0, LX1, 0.03, D + 1.0, MUD)                                     # the lane
c.bounds(-3.6, -0.6, LX1 + 2.2, D + 0.6)

# ================================================================ the gate, and the wall it's in
# The same wall and the same arch you came to at the end of Ropewynd, seen from inside.
GATE_X = -1.2
t.gate_wall(GATE_X, 0, MID - 13.5, D + 0.5, MID, GREY)
c.door("gate", GATE_X - 1.3, 0, MID, 90, to="tarwalk_gull", at="netters.gate", label="Ropewynd", wide=3.2, tall=3.8,
       walk=True)
c.place("gate", 2.6, 0, MID, "spawn", yaw=-90)
c.box(GATE_X - 6.0, 0, MID - 2.6, GATE_X - 5.6, 5.0, MID + 2.6, DARK)                 # what's past the arch from in here
# the gate lamp, on an iron arm over the arch on the court side
LAMP_X, LAMP_Y = GATE_X + 1.75, 3.5
c.box(GATE_X + 1.1, LAMP_Y + 0.5, MID - 0.03, LAMP_X + 0.05, LAMP_Y + 0.56, MID + 0.03, IRON)
c.put("SM_Prop_Camp_Lantern_01", LAMP_X, LAMP_Y + 0.5, MID, scale=0.6, ghost=True)
c.box(LAMP_X - 0.07, LAMP_Y - 0.08, MID - 0.07, LAMP_X + 0.07, LAMP_Y + 0.16, MID + 0.07, (1.0, 0.72, 0.36), glow=5.0)
c.lamp(LAMP_X + 0.2, LAMP_Y, MID, energy=2.8, reach=10.0, shadow=False)
# the plaque: a tarred board pinned to the wall beside the arch, at reading height
PQ_Z = MID - 3.1
PQ_X = GATE_X + 1.2
c.box(PQ_X, 1.25, PQ_Z - 0.42, PQ_X + 0.05, 1.85, PQ_Z + 0.42, TIMBER_D)
c.box(PQ_X + 0.05, 1.31, PQ_Z - 0.36, PQ_X + 0.06, 1.79, PQ_Z + 0.36, tone(PALE_WOOD, 0.9, 1.0))
for k in range(3):                                                                    # three lines of somebody's careful lettering
    c.box(PQ_X + 0.06, 1.66 - 0.13 * k, PQ_Z - 0.29 + 0.03 * k, PQ_X + 0.065, 1.69 - 0.13 * k, PQ_Z + 0.29 - 0.05 * k, DARK)
for pz in (PQ_Z - 0.38, PQ_Z + 0.38):
    c.box(PQ_X + 0.05, 1.77, pz - 0.015, PQ_X + 0.075, 1.8, pz + 0.015, IRON)
c.clue("plaque", PQ_X + 0.2, 1.2, PQ_Z, "The gate plaque", lead="netters-gate", size=(0.5, 0.75, 1.0), yaw=90)
# against the wall either side of the arch: a lean-to, the compound's barrow, what won't fit indoors
c.put("SM_Bld_Leanto_01", 0.95, 0, 13.4, yaw=90)
c.put("SM_Prop_Cart_01", 1.9, 0, 2.6, yaw=8)
heap(1.6, 11.0, 3, 0.8, 0, CASKS)

# ================================================================ the wings
row(-2.5, WX1 + 0.5, -0.2, "s", 0, UP, [TERRA, TERRA, TERRA_L])                       # north
row(-2.5, WX1 + 0.5, D + 0.2, "n", 0, UP, [TERRA, TERRA_L, TERRA])                    # south


def block(z0, z1):
    """A length of the east wing: rubble walls a storey high under a flat top."""
    c.box(WX0, 0, z0, WX1, DECK - 0.12, z1, tone(STONE_D, 0.95, 1.05))
    c.box(WX0 - 0.04, 0, z0 - 0.04, WX1 + 0.04, 0.5, z1 + 0.04, tone(STONE_D, 0.75, 0.85))       # the footing
    for cx in (WX0, WX1):
        for cz in (z0, z1):
            c.box(cx - 0.11, 0, cz - 0.11, cx + 0.11, DECK, cz + 0.11, TIMBER_D)


def planks(z0, z1):
    """The deck: boards laid across the wing, none quite alike."""
    n = max(2, round((z1 - z0) / 0.34))
    for i in range(n):
        pz = z0 + (z1 - z0) * i / n
        c.box(WX0 - 0.12, DECK - 0.12, pz + 0.01, WX1 + 0.12, DECK, pz + (z1 - z0) / n - 0.01, tone(PALE_WOOD, 0.7, 1.0))


def shutter(x, z, out):
    """A ground-floor window with its shutters to: `out` is +1 on the lane face, -1 on the court's."""
    c.box(x, 1.15, z - 0.42, x + out * 0.05, 1.95, z + 0.42, TIMBER_D)
    c.box(x + out * 0.05, 1.2, z - 0.37, x + out * 0.07, 1.9, z - 0.02, tone(TIMBER, 0.85, 1.1))
    c.box(x + out * 0.05, 1.2, z + 0.02, x + out * 0.07, 1.9, z + 0.37, tone(TIMBER, 0.85, 1.1))


block(0.0, WAY0)
block(WAY1, D)
planks(0.0, D)
c.box(WX0, DECK - 0.42, WAY0 - 0.1, WX0 + 0.22, DECK - 0.12, WAY1 + 0.1, TIMBER_D)   # the beams the deck crosses the way on
c.box(WX1 - 0.22, DECK - 0.42, WAY0 - 0.1, WX1, DECK - 0.12, WAY1 + 0.1, TIMBER_D)
c.box((WX0 + WX1) / 2 - 0.11, DECK - 0.42, WAY0 - 0.1, (WX0 + WX1) / 2 + 0.11, DECK - 0.12, WAY1 + 0.1, TIMBER_D)
for z in (2.0, 4.6, 11.4):
    shutter(WX0, z, -1)
for z in (1.1, 12.0, 14.4):
    shutter(WX1, z, 1)
c.put(F + "Door_02", (WX0 + WX1) / 2, 0, WAY1, yaw=180, mat=TERRA)                    # the south half's own door, in under the way through
c.roof("the lodgers' deck", WX0, 0.0, WX1, D, DECK)

# ---------------------------------------------------------------- the stair, in the court
ST_X = WX0 - 0.75
c.ramp(ST_X, 9.9, ST_X, 14.9, 0.0, DECK, 1.3, 0.16, tone(PALE_WOOD, 0.75, 0.9))
c.box(ST_X - 0.65, 0, 14.9, WX0, DECK, D, tone(TIMBER, 0.8, 0.9))                     # the stair head, boxed in under
c.box(ST_X - 0.67, DECK - 0.12, 14.88, WX0 + 0.02, DECK, D + 0.02, tone(PALE_WOOD, 0.75, 0.9))
for k in range(9):                                                                    # the treads
    f = (k + 0.5) / 9
    c.box(ST_X - 0.62, DECK * f - 0.02, 9.9 + 5.0 * f - 0.05, ST_X + 0.62, DECK * f + 0.03, 9.9 + 5.0 * f + 0.05,
          tone(TIMBER_D, 0.9, 1.2), pitch=-math.degrees(math.atan2(DECK, 5.0)))
for sz, sy in ((9.9, 0.0), (12.4, DECK / 2), (14.9, DECK)):                           # a rail on the open side
    c.box(ST_X - 0.7, 0, sz - 0.05, ST_X - 0.6, sy + 0.95, sz + 0.05, TIMBER_D)
c.box(ST_X - 0.69, DECK / 2 + 0.86, 9.5, ST_X - 0.61, DECK / 2 + 0.94, 15.3, TIMBER_D,
      pitch=-math.degrees(math.atan2(DECK, 5.0)))
c.place("deck.stair", ST_X, 0, 9.0, "crossing")

# ---------------------------------------------------------------- the roof people, over the Marrow kitchen
def tent(x, z, yaw, wide, long, high):
    """A hide stretched over a ridge pole and pegged down either side: what a roof household lives in."""
    r = math.radians(yaw)
    cs, sn = math.cos(r), math.sin(r)
    slant = math.hypot(wide / 2, high)
    lean = math.degrees(math.atan2(high, wide / 2))
    for side in (-1, 1):
        lx = side * wide / 4
        c.box(x + lx * cs - slant / 2, DECK + high / 2 - 0.02, z - lx * sn - long / 2,
              x + lx * cs + slant / 2, DECK + high / 2 + 0.02, z - lx * sn + long / 2,
              tone(HIDE, 0.8, 1.15), yaw=yaw, roll=-side * lean)
    for end in (-1, 1):                                                               # the poles, and the ridge
        c.box(x + end * long / 2 * sn - 0.035, DECK, z + end * long / 2 * cs - 0.035,
              x + end * long / 2 * sn + 0.035, DECK + high + 0.12, z + end * long / 2 * cs + 0.035, TIMBER_D)
    c.box(x - 0.03, DECK + high - 0.02, z - long / 2 - 0.1, x + 0.03, DECK + high + 0.04, z + long / 2 + 0.1, TIMBER_D, yaw=yaw)
    c.box(x - wide * 0.3, DECK, z - long * 0.42, x + wide * 0.3, DECK + 0.07, z + long * 0.42, tone((0.30, 0.27, 0.22)), yaw=yaw)   # bedding


tent(WX0 + 3.5, 1.9, 96, 2.3, 2.6, 1.45)
tent(WX0 + 2.4, 4.7, 8, 2.1, 2.4, 1.35)
tent(WX0 + 3.4, 12.4, 172, 2.2, 2.8, 1.4)
c.put("SM_Prop_Camp_Pot_02", WX0 + 0.9, DECK, 2.9, yaw=30, scale=0.8)
c.put(SACKS[1], WX0 + 0.8, DECK, 5.6, yaw=70)
c.put(CASKS[1], WX1 - 0.6, DECK, 6.0, yaw=12)
c.box(WX0 + 0.5, DECK, 0.35, WX0 + 0.58, DECK + 1.7, 0.43, TIMBER_D)                  # a line, and what's drying on it
c.box(WX1 - 0.6, DECK, 0.35, WX1 - 0.52, DECK + 1.7, 0.43, TIMBER_D)
c.box(WX0 + 0.5, DECK + 1.62, 0.38, WX1 - 0.52, DECK + 1.64, 0.4, DARK)
for k, col in enumerate(((0.52, 0.47, 0.40), (0.36, 0.33, 0.36), (0.55, 0.50, 0.42), (0.40, 0.30, 0.24))):
    lx = WX0 + 1.0 + 0.95 * k
    c.box(lx, DECK + 1.62 - dr.uniform(0.55, 0.85), 0.385, lx + dr.uniform(0.5, 0.75), DECK + 1.62, 0.395, col)
c.clue("tents", WX0 + 2.6, DECK, 3.4, "The roof lodgers' tents", lead="roof-lodgers", size=(3.2, 1.5, 3.6))
c.place("deck.tents", WX0 + 1.4, DECK, 3.6, "spot")

# ================================================================ the court
WELL_X, WELL_Z = 11.0, 6.6
c.put("SM_Bld_Village_Well_01", WELL_X, 0.12, WELL_Z, scale=0.72, mat=GREY)
c.put("SM_Prop_Dwarf_Chair_Bench_01", WELL_X + 2.6, 0, WELL_Z - 1.2, yaw=70)
c.place("court", WELL_X + 1.6, 0, WELL_Z + 2.4, "plaza")
# the wash: a line from wing to wing, the forty families' worth
LINE_X, LINE_Y = 17.2, 3.1
c.box(LINE_X - 0.01, LINE_Y, 0.4, LINE_X + 0.01, LINE_Y + 0.02, D - 0.4, DARK)
z = 1.6
while z < D - 2.0:
    w = dr.uniform(0.4, 0.7)
    if not (MID - 1.9 < z < MID + 1.3):                                               # nobody hangs it where the carts go
        c.box(LINE_X - 0.008, LINE_Y - dr.uniform(0.45, 0.8), z, LINE_X + 0.008, LINE_Y, z + w,
              dr.choice(((0.55, 0.51, 0.44), (0.47, 0.43, 0.38), (0.38, 0.35, 0.37), (0.50, 0.40, 0.31), (0.44, 0.46, 0.42))))
    z += w + dr.uniform(0.15, 0.5)


def net_rack(x, z, yaw):
    """Two poles and a rail, and a net over it to dry: what the compound's named for."""
    r = math.radians(yaw)
    dx, dz = math.sin(r) * 1.5, math.cos(r) * 1.5
    for s in (-1, 1):
        c.box(x + s * dx - 0.05, 0, z + s * dz - 0.05, x + s * dx + 0.05, 1.9, z + s * dz + 0.05, TIMBER_D)
    c.box(x - 0.03, 1.84, z - 1.55, x + 0.03, 1.9, z + 1.55, TIMBER_D, yaw=yaw)
    hemp = tone((0.36, 0.33, 0.27), 0.85, 1.1)
    for k in range(13):                                                               # the net: hung strands, and the rows that tie them
        f = -1.38 + 0.23 * k
        c.box(x + math.sin(r) * f - 0.012, 0.62, z + math.cos(r) * f - 0.012, x + math.sin(r) * f + 0.012, 1.86,
              z + math.cos(r) * f + 0.012, hemp)
    for k in range(5):
        c.box(x - 0.012, 0.66 + 0.26 * k, z - 1.4, x + 0.012, 0.68 + 0.26 * k, z + 1.4, hemp, yaw=yaw)
    for k in range(4):                                                                # its floats, along the foot
        f = -1.2 + 0.8 * k
        c.box(x + math.sin(r) * f - 0.05, 0.54, z + math.cos(r) * f - 0.05,
              x + math.sin(r) * f + 0.05, 0.64, z + math.cos(r) * f + 0.05,
              tone(PALE_WOOD, 0.8, 1.1))


net_rack(6.4, 12.4, 80)
net_rack(13.2, 13.0, 96)
net_rack(19.6, 3.2, 86)
c.put("SM_Gen_Prop_Rope_03", 8.6, 0.02, 13.6, yaw=40, scale=0.6, ghost=True)
c.put("SM_Gen_Prop_Rope_02", 15.2, 0.0, 11.8, yaw=110, scale=0.6, ghost=True)
heap(21.4, 6.0, 3, 0.9, 0, CRATES + SACKS)
heap(5.2, 3.4, 2, 0.7, 0, CASKS + SACKS)

# ================================================================ the lane behind the east wing
# No lamp in it and none that looks into it: the wing's between it and the gate.
MARROW_Z = 3.4
c.put(F + "Door_02", WX1, 0, MARROW_Z, yaw=90, mat=TERRA)
c.box(WX1, 0, MARROW_Z - 0.75, WX1 + 0.55, 0.09, MARROW_Z + 0.75, tone(STONE, 0.8, 0.9))          # the step, worn
c.clue("marrow", WX1 + 0.45, 0.0, MARROW_Z, "The Marrow door", lead="family-door", size=(0.5, 2.2, 1.5), yaw=90,
       act="marrow")
c.place("marrow.door", WX1 + 1.5, 0, MARROW_Z, "door")
c.put(CASKS[0], WX1 + 0.5, 0, 5.3, yaw=20)                                           # the rain butt
c.box(WX1 + 0.1, 0, 0.6, WX1 + 0.5, 0.4, 1.5, tone(TIMBER, 0.7, 0.9))                 # a box of kindling, mostly gone
# the old wall down the lane's far side, and the gap in it
for wz in (-0.3, 4.1, 11.9, 16.3):
    c.put("SM_Bld_Ruin_Wall_01", LX1 + 0.3, -0.1, wz, yaw=90, scale=(0.88, 0.78, 1), mat=GREY)
c.put("SM_Bld_Ruin_Wall_Broken_01", LX1 + 0.3, -0.1, 14.0, yaw=90, scale=(0.5, 0.78, 1), mat=GREY)
for ez in (-0.8, D + 0.8):                                                            # and its two ends, walled up
    c.box(WX1 - 0.2, 0, ez - 0.3, LX1 + 0.6, 3.4, ez + 0.3, tone(STONE_D, 0.9, 1.0))
    c.box(WX1 - 0.25, 3.4, ez - 0.36, LX1 + 0.65, 3.55, ez + 0.36, tone(STONE_D, 0.75, 0.85))
c.door("lane", LX1 + 1.4, 0, MID, -90, to="east_end", at="netters.lane", label="The Gullet", wide=3.0, tall=3.4,
       walk=True)
c.place("lane", LX1 - 1.2, 0, MID, "spawn", yaw=90)
c.box(LX1 + 3.6, 0, MID - 2.4, LX1 + 4.0, 4.0, MID + 2.4, DARK)                       # what's past the gap from in here
for gz in (WAY0 - 0.2, WAY1 + 0.2):                                                   # the gap's own cheeks, so it's a way and not a hole
    c.box(LX1 + 0.6, 0, gz - 0.25, LX1 + 4.0, 3.2, gz + 0.25, tone(STONE_D, 0.8, 0.95))
for rx, rz, k in ((WX1 + 2.6, 12.6, "SM_Env_Rubble_Slab_02"), (WX1 + 3.2, 1.0, "SM_Env_Rubble_Slab_03"),
                  (WX1 + 1.2, 10.8, "SM_Env_Rubble_Tile_02")):
    c.put(k, rx, 0.0, rz, yaw=dr.uniform(0, 360), ghost=True)
# the Gullet's roofs over the old wall
stack(t.frame(LX1 + 7.6, 0, 1.6, 4, 1.0, TERRA), "jetty", "x", "small", door=False, chimney=False)
stack(t.frame(LX1 + 7.2, 0, 14.6, -3, 1.02, TERRA), "rock", "x", "tall", door=False, chimney=False)

# ================================================================ who's about
GOODWIFE, GOODMAN = "SM_Gen_Chr_Peasent_Female_01", "SM_Gen_Chr_Peasent_Male_01"
c.person(GOODWIFE, 12.4, 0, 12.2, face=(13.2, 13.0), job="serf", call="Net-mender")
c.person(GOODMAN, WELL_X + 2.5, 0.42, WELL_Z - 0.95, yaw=250, clip="sit", seated=True, job="serf", call="Old netter")
c.person(GOODWIFE, WX0 + 1.6, DECK, 11.4, face=(WX0 - 4.0, 8.0), job="serf", call="Roof tenant")
# Annis Netter, who holds the ground: on her own step on the north side, where she can see the gate,
# the well and the deck in one look. Mornings she's at the Dawnstalls with the catch herself.
HERO, SKIN = "Chr_FantasyHero_Preset_%d", "PolygonFantasyHero_Texture_%s"
c.person(HERO % 61, 8.2, 0, 1.75, face=(WELL_X, WELL_Z), clip="stand", skin=SKIN % "04_A", name="Widow Annis Netter",
         who="netter", job="trade", call="Widow", hours=(10, 22),
         bare=("ShoulderAttach", "ElbowAttach", "KneeAttach", "HipsAttachment"))

# ================================================================ eyes
c.camera("in at the gate", [1.6, 1.7, MID + 0.6], [WX0, 2.2, MID], 66)
c.camera("the plaque", [2.6, 1.65, PQ_Z + 1.4], [PQ_X, 1.55, PQ_Z], 50)
c.camera("the court", [3.0, 1.7, 14.2], [20.0, 2.0, 4.0], 68)
c.camera("the stair", [16.0, 1.7, 8.6], [WX0 + 1.0, 2.6, 13.4], 62)
c.camera("the deck", [WX0 + 0.9, DECK + 1.7, 9.4], [WX0 + 3.2, DECK + 0.7, 2.4], 66)
c.camera("the marrow door", [LX1 - 0.9, 1.7, MID + 1.6], [WX1, 1.3, MARROW_Z], 60)
c.camera("the lane", [WX1 + 2.0, 1.7, D - 0.9], [WX1 + 2.2, 1.6, 0.0], 66)
c.camera("the widow", [10.2, 1.6, 4.6], [8.2, 1.35, 1.75], 50)
c.camera("overview", [-12.0, 20.0, 34.0], [16.0, 0.0, 7.0], 55)
c.area("The court", 0, 0, W, D)
c.area("The back lane", WX1, -1, LX1, D + 1)
c.title = ("The Docks of Granadad", "The Netters' Compound", "")
c.defaults = {"mood": "gold", "sun": "-112,19", "sky": "open"}

if __name__ == "__main__":
    c.write()
