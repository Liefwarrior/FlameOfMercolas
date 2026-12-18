#!/usr/bin/env python3
"""The Cooper's Shed -- K23, off Ropewynd: barrels and pulley-blocks, sawdust to the ankle.

Off the short list (tools/interiors.py): a workshed, worked in deal. Stave's on the floor by day with
his journeymen at the benches, and on his bunk at the back by night.

    python cells/coopers_shed.py        writes licensed/scenes/coopers_shed.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, DEAL, OAK, OAK_D, Interior, plain  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"

i = Interior("coopers_shed", "workshed", "The Cooper's Shed", back=("tarwalk_gull", "coopers.door"), seed=23,
             door="Ropewynd", sub="Barrels and blocks", work=DEAL)
c = i.c
for n, (x, z) in enumerate(((i.L + 1.5, 0.75), (i.L + 2.35, 0.8), (i.L + 1.9, 1.6))):     # what's made and waiting on a cart
    c.put("SM_Prop_Barrel_01", x, 0.0, z, yaw=n * 53)
for n in range(7):                                                   # staves, split and stacked to season
    c.box(i.L + 2.2, 0.0 + n * 0.05, 9.3, i.L + 3.5, 0.045 + n * 0.05, 9.42 + (n % 2) * 0.05, i.r.tone(DEAL, 0.06))
for x, z, w, d, turn in ((-1.2, 2.7, 1.5, 0.8, 14), (0.5, 3.0, 1.3, 0.6, -22), (-0.4, 7.3, 1.7, 0.7, 9), (1.3, 7.7, 0.9, 0.6, 31),
                         (-2.9, 5.2, 0.8, 1.4, 6), (2.6, 5.9, 0.7, 1.2, -11)):               # sawdust, where it drifts
    c.box(x, 0.0, z, x + w, 0.012, z + d, i.r.tone((0.40, 0.32, 0.21), 0.04), yaw=turn)

i.keeper(HERO % 2, name="Cooper Aldous Stave", who="stave", job="trade", call="Cooper", **plain("m", "01_B", 12))
i.hand(GOODMAN, "Journeyman")
i.hand(HERO % 13, "Journeyman", **plain("m", "03_A"))
i.hand(GOODMAN, "Journeyman")
i.hand(HERO % 90, "Journeyman", **plain("m", "02_B"))
i.fill("strongbox", "The cooper's strongbox", coin=11, lock="plain")
i.fill("toolchest", "A journeyman's chest", ["rope", "bottle"])
i.done()
