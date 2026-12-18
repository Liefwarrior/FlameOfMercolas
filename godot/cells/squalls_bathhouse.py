#!/usr/bin/env python3
"""Squall's Bathhouse -- K18, behind the east quay's working yards: copper boilers, a plunge, and the
only warm floor in the ward.

Off the short list (tools/interiors.py): a bunkhouse with half its hammocks out and the bath where
they hung. The stokers sleep in the ones that are left, by the fire that can't be let go out.

    python cells/squalls_bathhouse.py        writes licensed/scenes/squalls_bathhouse.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, OAK_D, LINEN, Interior, plain  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"

COPPER, COPPER_D = (0.72, 0.40, 0.20), (0.50, 0.27, 0.14)
STONE, WATER = (0.42, 0.41, 0.39), (0.20, 0.33, 0.34)
i = Interior("squalls_bathhouse", "bunkhouse", "Squall's Bathhouse", back=("east_end", "bathhouse.door"), seed=18,
             door="The yards", sub="Everybody's equal in the steam", slung=(6.75, 8.55))
c, r, L = i.c, i.r, i.L
X0, X1, Z0, Z1 = L + 0.08, L + 2.3, 3.1, 5.7                         # the plunge, where two rows of hammocks would hang
c.box(X0, 0.0, Z0, X1, 0.55, Z1, r.tone(STONE, 0.03))
c.box(X0 + 0.16, 0.5, Z0 + 0.16, X1 - 0.16, 0.56, Z1 - 0.16, WATER, metal=0.6)
c.box(X1, 0.0, Z0 + 0.7, X1 + 0.35, 0.27, Z1 - 0.7, r.tone(STONE, 0.03))   # a step up to it
for n, z in enumerate((1.0, 1.95)):                                  # the coppers, on their brick, by the door
    c.box(L + 0.1, 0.0, z - 0.4, L + 0.9, 0.3, z + 0.4, r.tone((0.36, 0.20, 0.16), 0.04))
    c.box(L + 0.16, 0.3, z - 0.34, L + 0.84, 1.45, z + 0.34, COPPER, metal=0.9)
    for y in (0.5, 0.9, 1.3):
        c.box(L + 0.15, y, z - 0.35, L + 0.85, y + 0.04, z + 0.35, COPPER_D, metal=0.9)
    c.box(L + 0.42, 1.45, z - 0.08, L + 0.58, i.H, z + 0.08, COPPER_D, metal=0.9)
    c.box(L + 0.3, 0.06, z - 0.12 + n * 0.0, L + 0.92, 0.22, z + 0.12, (1.0, 0.45, 0.15), glow=2.5)
c.lamp(L + 1.3, 0.4, 1.5, color=(1.0, 0.5, 0.22), energy=1.4, reach=4.5)
c.box(i.R - 0.1, 1.5, 4.2, i.R - 0.06, 1.54, 5.9, OAK_D)             # pegs, and what's hung on them while its owner soaks
for n, z in enumerate((4.35, 4.8, 5.3, 5.7)):
    c.box(i.R - 0.16, 0.85 + (n % 2) * 0.1, z, i.R - 0.08, 1.5, z + 0.22, r.tone(LINEN, 0.06))

i.keeper(HERO % 2, name="Squall", who="squall", job="trade", call="Bath-keeper", abed=(0, 6), **plain("m", "03_B", 9))
i.hand(GOODWIFE, "Attendant", hours=(7, 23))
i.hand(HERO % 13, "Stoker", hours=(0, 24), **plain("m", "04_C"))
i.fill("lockbox", "The bath-keeper's lockbox", coin=14, lock="plain")
i.fill("seachest", "A stoker's chest", ["clean_linen", "dock_salve", "bottle"])
i.done()
