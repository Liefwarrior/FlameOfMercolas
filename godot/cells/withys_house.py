#!/usr/bin/env python3
"""Grandmother Withy's -- the middle door under the Netmenders' Arcade.

Off the short list (tools/interiors.py): a house. The Arcade comes indoors at dusk: her and two of
her menders, and a net on the wall that's been half done for a year.

    python cells/withys_house.py        writes licensed/scenes/withys_house.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, Interior, plain  # noqa: E402

GOODWIFE = "SM_Gen_Chr_Peasent_Female_01"
NET = (0.17, 0.16, 0.13)
i = Interior("withys_house", "house", "Grandmother Withy's", back=("tarwalk_gull", "withys.door"), seed=22,
             door="The Arcade", sub="Twine on every peg")
c = i.c
NX = i.R - 0.04                                                      # the net on the east wall, pegged out
for k in range(9):
    z = 2.2 + k * 0.3
    c.box(NX - 0.02, 0.7, z - 0.012, NX, 2.2, z + 0.012, NET)
for k in range(6):
    y = 0.75 + k * 0.28
    c.box(NX - 0.02, y - 0.012, 2.2, NX, y + 0.012, 4.6 if k < 4 else 3.4, NET)
for k in range(6):                                                   # ... and the twine
    px = i.L + 1.3 + k * 0.3
    c.box(px, 1.6, 0.02, px + 0.03, 1.64, 0.1, (0.30, 0.22, 0.14))
    c.box(px - 0.06, 1.42, 0.03, px + 0.09, 1.6, 0.12, i.r.tone((0.62, 0.54, 0.36), 0.05))

i.keeper(HERO % 24, name="Grandmother Withy", who="withy", job="maritime", call="Old netmender", abed=(22, 5), hours=(20, 6),
         **plain("f", "01_B"))
i.hand(GOODWIFE, "Netmender", job="maritime", hours=(20, 6))
i.hand(HERO % 39, "Netmender", job="maritime", hours=(20, 23), **plain("f", "03_A"))
i.fill("press", "The twine press", ["rope", "knife"])
i.fill("coffer", "Withy's coffer", ["purse", "letter"], coin=12, lock="plain")
i.done()
