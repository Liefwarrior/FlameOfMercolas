#!/usr/bin/env python3
"""Herdis's lean-to -- in the goat pen at the east end of the Gullet's back lane.

Off the short list (tools/interiors.py): a hut. She calls it a house. Milk, a cheese in its cloth,
and a kid's bed of straw that's empty this week.

    python cells/herdis_hut.py        writes licensed/scenes/herdis_hut.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, Interior, plain  # noqa: E402

i = Interior("herdis_hut", "hut", "Herdis's lean-to", back=("east_end", "herdis.door"), seed=71,
             door="The goat pen", sub="Four goats and a roof that leans")
c = i.c
c.box(-0.7, 0.8, i.D - 0.45, 0.6, 0.84, i.D - 0.08, (0.42, 0.30, 0.19))      # a shelf, and the milk set on it
for k in range(3):
    x = -0.6 + k * 0.4
    c.box(x, 0.84, i.D - 0.4, x + 0.24, 1.06, i.D - 0.16, (0.45, 0.30, 0.20))
    c.box(x + 0.03, 1.06, i.D - 0.37, x + 0.21, 1.07, i.D - 0.19, (0.86, 0.85, 0.80))
c.box(0.2, 1.5, 2.6, 0.22, i.H, 2.62, (0.5, 0.45, 0.35))                       # a cheese, hung in its cloth to drip
c.box(0.08, 1.24, 2.48, 0.34, 1.5, 2.74, (0.82, 0.79, 0.70))
c.box(i.R - 0.75, 0.0, 0.3, i.R - 0.1, 0.1, 0.95, (0.62, 0.53, 0.30))          # a kid's bed by the door

i.keeper(HERO % 92, name="Herdis the Goatwife", who="herdis", job="husbandry", call="Goatwife", abed=(22, 5), hours=(20, 6),
         **plain("f", "03_B"))
i.fill("crock", "Herdis's crock", ["bottle", "flower"], coin=3)
i.done()
