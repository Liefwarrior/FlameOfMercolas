#!/usr/bin/env python3
"""The impound keeper's hut -- K02, in the yard behind the Weighhouse: a stool, a fire, a log nobody reads.

Off the short list (tools/interiors.py): a hut. Cull sits the day out in it and sleeps the night in it.

    python cells/impound_hut.py        writes licensed/scenes/impound_hut.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import Interior  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"

WATCH = "SM_Chr_Soldier_0%d_Black"
i = Interior("impound_hut", "hut", "The impound keeper's hut", back=("tarwalk_gull", "impound.door"), seed=2,
             door="The impound yard", sub="Seized, logged, never reclaimed")
c = i.c
c.box(-0.6, 0.72, i.D - 0.6, 0.5, 0.76, i.D - 0.1, (0.42, 0.30, 0.19))      # a shelf on the back wall for the log
c.box(-0.3, 0.76, i.D - 0.5, 0.2, 0.82, i.D - 0.18, (0.30, 0.20, 0.14))     # and the log
for x in (-0.58, 0.42):
    c.box(x, 0.0, i.D - 0.58, x + 0.06, 0.72, i.D - 0.52, (0.30, 0.22, 0.15))

i.keeper(WATCH % 2, name="Watchman Cull", who="cull", job="watch", call="Watchman", abed=(22, 6))
i.fill("crock", "The watchman's crock", ["bread", "bottle"], coin=3)
i.done()
