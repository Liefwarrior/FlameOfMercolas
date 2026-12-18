#!/usr/bin/env python3
"""The Slop-Chest -- K28, next door west of the Rows: sailors' clothing and dry goods. A counter and a few racks.

Off the short list (tools/interiors.py): a shop, the plainest in the ward. Neddry's behind the counter
by day and in his cot behind it by night.

    python cells/slop_chest.py        writes licensed/scenes/slop_chest.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, OAK_D, WOOL, WOOL_B, LINEN, TAR, Interior, plain  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"

i = Interior("slop_chest", "shop", "The Slop-Chest", back=("east_end", "slopchest.door"), seed=28,
             door="The back lane", sub="Outfitting, for them that sail")
c = i.c
c.box(i.R - 0.42, 1.75, 0.5, i.R - 0.38, 1.79, 2.9, OAK_D)           # a rail over the bin, and what hangs off it
for n, z in enumerate((0.65, 0.95, 1.3, 1.6, 1.95, 2.3, 2.6)):
    c.box(i.R - 0.52, 0.72 + (n % 3) * 0.08, z, i.R - 0.28, 1.75, z + 0.2, i.r.tone((TAR, WOOL_B, LINEN, WOOL)[n % 4], 0.05))

i.keeper(HERO % 12, name="Slops Neddry", who="neddry", job="trade", call="Slop-seller", **plain("m", "01_A", 20))
i.hand(GOODWIFE, "Folder")
i.hand(GOODMAN, "Folder")
i.fill("till", "The slop-seller's till", coin=7, lock="plain")
i.fill("chest", "A chest of slops", ["clean_linen", "clean_linen", "rope"])
i.done()
