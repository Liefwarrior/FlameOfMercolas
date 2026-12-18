#!/usr/bin/env python3
"""The Bilge -- K04, on the Tarwalk by the Weighhouse: a sailors' dive. Knives on the hook, mostly.

Off the short list (tools/interiors.py): a taphouse. Redda's behind the bar till the last of them is
out, and asleep behind the board till the morning's half gone.

    python cells/bilge.py        writes licensed/scenes/bilge.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, OAK_D, Interior, plain  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"

i = Interior("bilge", "taphouse", "The Bilge", back=("tarwalk_gull", "bilge.door"), seed=4,
             door="The Tarwalk", sub="Knives on the hook")
c = i.c
c.box(1.75, 1.15, 0.0, 2.95, 1.45, 0.04, OAK_D)                      # the hook board by the door, and what's hung on it tonight
for n, x in enumerate((1.9, 2.2, 2.45, 2.8)):
    c.box(x, 1.2 - 0.26 - (n % 2) * 0.05, 0.04, x + 0.035, 1.2, 0.05, (0.62, 0.62, 0.60), metal=0.8)
    c.box(x - 0.012, 1.2, 0.04, x + 0.047, 1.31, 0.065, (0.22, 0.15, 0.09))

i.keeper(HERO % 24, name="Redda", who="redda", job="trade", call="Keeper", abed=(4, 10), **plain("f", "02_A"))
i.hand(GOODMAN, "Potman", hours=(11, 3))
i.hand(HERO % 90, "Sailor", job="maritime", hours=(15, 3), **plain("m", "04_C"))
i.hand(HERO % 39, "Sailor", job="maritime", hours=(16, 2), **plain("f", "04_B"))
i.hand(GOODMAN, "Sailor", job="maritime", hours=(17, 3))
i.fill("cashbox", "The Bilge's cashbox", coin=17, lock="plain")
i.fill("cellar", "A bottle chest", ["ale", "moonshine", "moonshine"])
i.done()
