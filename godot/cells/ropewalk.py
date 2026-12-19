#!/usr/bin/env python3
"""The Ropewalk -- K07, on the Tarwalk's west run: the longest shed on the Docks.

Off the short list (tools/interiors.py): a workshed, worked in hemp and stretched (`deep=`). The
front's the kit's own benches and trestles; from there to the back wall it's the walk, three strands
laid along the bearers from the jack to the sledge, and the gang's hammocks down both walls. Hemp's
on the floor by day and on a bunk at the back by night. No naked flame in it anywhere.

    python cells/ropewalk.py        writes licensed/scenes/ropewalk.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, MID, OAK, OAK_D, SACKING, Interior, plain  # noqa: E402

GOODMAN = "SM_Gen_Chr_Peasent_Male_01"
HEMP = (0.62, 0.53, 0.33)
LONG = 26.0
i = Interior("ropewalk", "workshed", "The Ropewalk", back=("tarwalk_gull", "ropewalk.door"), seed=7,
             door="The Tarwalk", sub="Cable laid for the King's ships and anybody's", work=HEMP, deep=LONG)
c, r = i.c, i.r
Z0, Z1 = 10.2, LONG - 3.2                                            # the walk: jack at the front, sledge at the back
for z in (Z0 + k * (Z1 - Z0) / 6 for k in range(7)):                 # the bearers
    c.box(MID - 0.04, 0.0, z - 0.04, MID + 0.04, 1.02, z + 0.04, OAK_D)
    c.box(MID - 0.55, 1.02, z - 0.035, MID + 0.55, 1.08, z + 0.035, OAK)
    for dx in (-0.4, 0.0, 0.4):
        c.box(MID + dx - 0.05, 1.08, z - 0.02, MID + dx - 0.035, 1.16, z + 0.02, OAK_D)
        c.box(MID + dx + 0.035, 1.08, z - 0.02, MID + dx + 0.05, 1.16, z + 0.02, OAK_D)
for dx in (-0.4, 0.0, 0.4):                                          # three strands, lying in them
    c.box(MID + dx - 0.03, 1.085, Z0 - 0.5, MID + dx + 0.03, 1.145, Z1 + 0.4, r.tone(HEMP, 0.03))
c.box(MID - 0.7, 0.0, Z0 - 0.75, MID - 0.6, 1.5, Z0 - 0.6, OAK_D)     # the jack: a frame, a wheel, three hooks
c.box(MID + 0.6, 0.0, Z0 - 0.75, MID + 0.7, 1.5, Z0 - 0.6, OAK_D)
c.box(MID - 0.7, 1.0, Z0 - 0.74, MID + 0.7, 1.22, Z0 - 0.61, OAK)
for turn in (0, 45, 90, 135):
    c.box(MID - 0.5, 1.07, Z0 - 0.84, MID + 0.5, 1.13, Z0 - 0.78, OAK_D, roll=turn)
c.box(MID - 0.6, 0.0, Z1 + 0.4, MID + 0.6, 0.12, Z1 + 1.3, OAK_D)     # the sledge, with stone on it
c.box(MID - 0.08, 0.12, Z1 + 0.4, MID + 0.08, 1.2, Z1 + 0.52, OAK)
for n, dx in enumerate((-0.4, -0.05, 0.3)):
    c.box(MID + dx - 0.14, 0.12, Z1 + 0.7, MID + dx + 0.14, 0.3 + n * 0.04, Z1 + 1.2, r.tone(r.STONE_D, 0.05))
for z in (11.2, 13.0, 14.8, 16.6, 18.4, 20.2):                       # the gang's hammocks, down both walls
    i._hammock(z, -1)
    i._hammock(z, 1)
for n, (x, z) in enumerate(((i.R - 1.0, 9.2), (i.R - 1.7, 9.5), (i.L + 0.9, 21.9), (i.L + 1.6, 22.2))):   # hemp in the bale
    c.box(x - 0.35, 0.0, z - 0.3, x + 0.35, 0.55, z + 0.3, r.tone(HEMP, 0.05), yaw=n * 17)
    c.box(x - 0.36, 0.2, z - 0.31, x + 0.36, 0.24, z + 0.31, SACKING, yaw=n * 17)
for n, (x, z) in enumerate(((i.R - 2.6, 0.7), (i.R - 3.2, 1.1), (i.L + 2.4, 9.3))):                       # and what's laid, coiled
    c.put("SM_Gen_Prop_Rope_0%d" % (1 + n), x, 0.0, z, yaw=n * 70)
for z in (12.0, 16.5, 21.0):                                          # horn lanterns, shut, and hung where no hand can knock one
    r.lantern(MID, 3.3, z, energy=1.8, reach=8.0)
for z in (12.5, 18.0):
    r.window(z, i.L, "z", sill=1.7, wide=1.0, tall=1.0, into=1, energy=1.6, reach=7.0)
    r.window(z + 2.2, i.R, "z", sill=1.7, wide=1.0, tall=1.0, into=-1, energy=1.6, reach=7.0)
for n in range(3):                                                    # the water casks: one by the door, one at each end of the walk
    c.put("SM_Prop_Barrel_01", (i.L + 0.5, i.R - 0.5, i.L + 0.5)[n], 0.0, (1.3, Z0 - 0.4, Z1 + 1.6)[n])

i.keeper(HERO % 2, name="Foreman Cathal Hemp", who="hemp", job="trade", call="Foreman", abed=(22, 5),
         **plain("m", "04_B", 20, 11))
i.hand(GOODMAN, "Hackler")
i.hand(HERO % 12, "Spinner", **plain("m", "03_A", 9))
i.hand(GOODMAN, "Hackler")
i.hand(HERO % 90, "Spinner", **plain("m", "01_C"))
for x, z, who in ((MID - 1.1, 13.4, HERO % 13), (MID + 1.1, 17.2, GOODMAN), (MID - 1.0, Z1 + 0.9, HERO % 39)):   # and on the walk itself
    more = plain("m", "02_C", 3) if who == HERO % 13 else (plain("f", "03_C") if who == HERO % 39 else {})
    c.person(who, x, 0, z, face=(MID, z), clip="stand", job="serf", call="Rope-walker", hours=(6, 20), **more)
i.fill("strongbox", "The foreman's strongbox", ["letter"], coin=19, lock="stout")
i.fill("toolchest", "A gang chest", ["rope", "knife", "rope"])
i.done()
