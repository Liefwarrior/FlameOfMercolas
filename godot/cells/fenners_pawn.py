#!/usr/bin/env python3
"""Fenner's Pawn -- K15, behind the east quay's working yards: a grille on the counter and a clerk behind it.

Off the short list (tools/interiors.py): a shop. Fenner's at the wicket by day and in the cot behind
his counter by night, with the till where he can reach it.

    python cells/fenners_pawn.py        writes licensed/scenes/fenners_pawn.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, OAK_D, Interior, plain  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"

IRON = (0.16, 0.16, 0.17)
i = Interior("fenners_pawn", "shop", "Fenner's Pawn", back=("east_end", "fenners.door"), seed=15,
             door="The yards", sub="Pledges taken. Wages advanced")
c = i.c
CZ = 3.6                                                             # the counter's own line (interiors._shop)
for x0, x1 in ((i.L, -0.3), (0.4, 1.8)):                             # the grille on it, with a wicket where he stands
    n = int(round((x1 - x0) / 0.15))
    for k in range(n + 1):
        x = x0 + (x1 - x0) * k / n
        c.box(x - 0.012, 0.98, CZ + 0.2, x + 0.012, 2.05, CZ + 0.224, IRON, metal=0.8)
    c.box(x0, 2.05, CZ + 0.19, x1, 2.1, CZ + 0.234, IRON, metal=0.8)
c.box(-0.3, 1.62, CZ + 0.19, 0.4, 1.66, CZ + 0.234, IRON, metal=0.8)   # the wicket's head
c.box(i.L, 2.1, CZ + 0.15, 1.8, 2.16, CZ + 0.3, OAK_D)

i.keeper(HERO % 90, name="Fenner", who="fenner", job="trade", call="Pawnbroker", **plain("m", "04_B"))
i.hand(HERO % 13, "Clerk", **plain("m", "02_B"))
i.fill("till", "The pawnbroker's till", ["letter"], coin=31, lock="stout")
i.fill("chest", "The pledge chest", ["bottle", "clean_linen", "rope"], lock="plain")
i.done()
