#!/usr/bin/env python3
"""Saltgate Terrace -- the C3 mansion, the first house west of the gate court at the head of the Rise.

Off the short list (tools/interiors.py): a house, and a cramped one, with the plot's harvest
stood in it to be counted. Tarl's at the tally by day and in the bed at the back by night.

    python cells/saltgate_terrace.py        writes licensed/scenes/saltgate_terrace.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, MID, LINEN, OAK_D, STRAW, Interior, plain  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"
i = Interior("saltgate_terrace", "house", "Saltgate Terrace", back=("tarwalk_gull", "saltgate.door"), seed=53,
             door="The gate court", sub="Four households and a courtyard plot")
c, r = i.c, i.r
n = 0
for bx in (i.R - 0.4, i.R - 0.9):                                    # harvest baskets, two deep down the east wall
    for bz in (2.65, 3.15, 3.65, 4.15, 4.65, 5.15):
        n += 1
        if n in (5, 11):
            continue                                                 # two short, and he knows it
        tall = 0.34 + (n % 3) * 0.03
        c.box(bx - 0.2, 0.0, bz - 0.2, bx + 0.2, tall, bz + 0.2, r.tone(STRAW, 0.05), yaw=n * 13)
        c.box(bx - 0.17, tall, bz - 0.17, bx + 0.17, tall + 0.07, bz + 0.17,
              r.tone(((0.36, 0.42, 0.2), (0.55, 0.36, 0.2), (0.6, 0.55, 0.42))[n % 3], 0.05), yaw=n * 13)
for k in range(3):                                                   # sacks by the door, tied and tagged
    c.put("SM_Gen_Prop_Sack_02", i.L + 0.5 + k * 0.55, 0.0, 0.55 + (k % 2) * 0.2, yaw=k * 40)
c.box(i.R - 0.035, 1.1, 5.9, i.R - 0.015, 1.9, 6.7, (0.13, 0.13, 0.14))   # the tally slate
for k in range(6):
    c.box(i.R - 0.04, 1.75 - k * 0.11, 6.0, i.R - 0.034, 1.765 - k * 0.11, 6.0 + 0.1 + (k * 7 % 5) * 0.1, LINEN)
c.box(i.R - 0.06, 1.06, 5.86, i.R - 0.01, 1.1, 6.74, OAK_D)

i.keeper(HERO % 12, name="Goodman Tarl Saltgate", who="saltgate", job="trade", call="Goodman", abed=(21, 5),
         **plain("m", "03_B", 9, 8))
i.hand(GOODWIFE, "Tenant", hours=(6, 20))
i.hand(GOODMAN, "Tenant", hours=(6, 20))
i.hand(HERO % 24, "Tenant", hours=(12, 21), **plain("f", "03_C"))
i.fill("press", "The terrace's press", ["clean_linen", "bottle"])
i.fill("coffer", "The goodman's coffer", ["letter"], coin=9, lock="plain")
i.done()
