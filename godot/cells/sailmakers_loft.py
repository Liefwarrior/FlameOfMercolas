#!/usr/bin/env python3
"""The Sailmaker's Loft -- K26, the next door to Brann's on Ropewynd: canvas, needles, four stitchers.

Off the short list (tools/interiors.py): a workshed, worked in canvas. Luff's at the middle of the
floor by day with her stitchers down the benches, and on the edge of her bunk at the back by night,
when the stitchers have gone home.

    python cells/sailmakers_loft.py        writes licensed/scenes/sailmakers_loft.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import Interior, LINEN, plain  # noqa: E402

HERO = "Chr_FantasyHero_Preset_%d"
i = Interior("sailmakers_loft", "workshed", "The Sailmaker's Loft", back=("tarwalk_gull", "loft.door"), seed=26,
             door="Ropewynd", sub="Canvas, floor to wall", work=LINEN)
c = i.c
# what makes it a sail loft: a sail laid out down the floor past the trestles, and bolts stood by the door
c.box(i.L + 1.9, 0.0, 6.9, i.R - 2.9, 0.025, 9.1, i.r.tone(LINEN, 0.02))
c.box(i.L + 2.3, 0.025, 7.3, i.L + 3.4, 0.04, 8.2, i.r.tone((0.62, 0.58, 0.50), 0.02))          # the patch going on it
for n in range(5):
    c.box(i.R - 3.2 - n * 0.28, 0.0, 0.2, i.R - 3.0 - n * 0.28, 1.7 + (n % 3) * 0.15, 0.4, i.r.tone(LINEN, 0.05))

i.keeper(HERO % 90, name="Sailmaker Luff", who="luff", job="trade", call="Sailmaker", **plain("m", "02_B", 12, 8))
i.hand("SM_Gen_Chr_Street_Female_01", "Stitcher")
i.hand("SM_Gen_Chr_Peasent_Female_01", "Stitcher")
i.hand("SM_Gen_Chr_Street_Female_02", "Stitcher")
i.hand("SM_Gen_Chr_Peasent_Male_01", "Stitcher")
i.fill("strongbox", "The loft's strongbox", ["letter"], coin=14, lock="plain")
i.fill("toolchest", "A stitcher's chest", ["rope", "clean_linen", "clean_linen"])
i.done()
