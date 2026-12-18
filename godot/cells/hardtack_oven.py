#!/usr/bin/env python3
"""The Hardtack Oven -- K27, on Ropewynd over the way from Brann's: one oven, one counter, flour on everything.

Off the short list (tools/interiors.py): a shop. Crumb bakes for ships, by the hundredweight, and is
up at three to do it: in his cot by seven at night.

    python cells/hardtack_oven.py        writes licensed/scenes/hardtack_oven.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, DEAL, LINEN, SACKING, Interior, plain  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"

i = Interior("hardtack_oven", "shop", "The Hardtack Oven", back=("tarwalk_gull", "hardtack.door"), seed=27,
             door="Ropewynd", sub="Ship's biscuit, by the hundredweight")
c = i.c
i._hearth(5.75, side=1, wide=1.2)                                    # the oven, in the east wall behind the counter
for n, x in enumerate((i.L + 1.25, i.L + 2.0)):                      # trays out on the counter, a bake's worth
    c.box(x, 0.98, 3.68, x + 0.6, 1.0, 4.04, DEAL)
    for k in range(6):
        c.box(x + 0.05 + (k % 3) * 0.18, 1.0, 3.72 + (k // 3) * 0.16, x + 0.19 + (k % 3) * 0.18, 1.03, 3.84 + (k // 3) * 0.16,
              i.r.tone((0.62, 0.50, 0.30), 0.04))
for n in range(3):                                                   # flour, sacked, against the east wall by the door
    c.box(i.R - 0.55, 0.64, 0.6 + n * 0.7, i.R - 0.05, 0.9, 1.2 + n * 0.7, i.r.tone(SACKING if n else LINEN, 0.04))

i.keeper(HERO % 12, name="Baker Hobb Crumb", who="crumb", job="trade", call="Baker", abed=(19, 3), **plain("m", "04_A", 5, 11))
i.hand(GOODMAN, "Baker's hand")
i.hand(GOODWIFE, "Baker's hand")
i.fill("till", "The baker's till", coin=9, lock="plain")
i.fill("chest", "A bread chest", ["bread", "bread", "bread"])
i.done()
