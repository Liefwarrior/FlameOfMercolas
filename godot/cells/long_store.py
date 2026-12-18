#!/usr/bin/env python3
"""The Long Store -- K29, behind the east quay's working yards: open floor, racking, a desk nook, no bed.

Off the short list (tools/interiors.py): a workshed with racking where the bunks would be. Dray lodges
across the ward and walks in with his hands at six; from eight at night there's nobody here at all.

    python cells/long_store.py        writes licensed/scenes/long_store.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, SACKING, Interior, plain  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"

i = Interior("long_store", "workshed", "The Long Store", back=("east_end", "longstore.door"), seed=29,
             door="The yards", sub="Dry goods, racked and chalked", work=SACKING, beds=False)
c = i.c
for n, (x, z) in enumerate(((i.L + 1.7, 8.9), (i.L + 2.4, 9.1), (i.L + 2.0, 9.7), (-0.6, 9.6), (0.3, 9.9))):   # sacks, come in and not racked yet
    c.box(x, 0.0, z, x + 0.62, 0.3, z + 0.42, i.r.tone(SACKING, 0.05), yaw=n * 23)
c.put("SM_Prop_Barrel_01", i.L + 1.6, 0.0, 1.0, yaw=20)
c.put("SM_Prop_Barrel_01", i.L + 2.4, 0.0, 1.1, yaw=75)

i.keeper(HERO % 2, name="Foreman Dray", who="dray", job="trade", call="Foreman", lodges_out=True, **plain("m", "02_A", 3, 8))
i.hand(GOODMAN, "Storeman")
i.hand(HERO % 12, "Storeman", **plain("m", "03_C"))
i.hand(GOODMAN, "Storeman")
i.hand(HERO % 39, "Tally-woman", **plain("f", "01_A"))
i.fill("strongbox", "The foreman's strongbox", ["letter"], coin=19, lock="plain")
i.fill("toolchest", "A storeman's chest", ["rope", "bottle"])
i.done()
