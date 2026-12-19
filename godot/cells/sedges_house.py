#!/usr/bin/env python3
"""Widow Sedge's -- the clerks' rooming house on Ropewynd, four doors west of the Counting-House.

Off the short list (tools/interiors.py): a house. She works Harl's yard by day, so the hall is her
lodgers' till dusk and hers after. One place at the table is laid and nobody sits at it.

    python cells/sedges_house.py        writes licensed/scenes/sedges_house.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, LINEN, OAK, OAK_D, Interior, plain  # noqa: E402

i = Interior("sedges_house", "house", "Widow Sedge's", back=("tarwalk_gull", "sedges.door"), seed=41,
             door="Ropewynd", sub="Rooms let to clerks. None free")
c = i.c
SX = i.L + 0.3                                                       # the stair up to the let rooms, against the west wall by the door
for k in range(7):
    c.box(SX, 0.0, 0.35 + k * 0.28, SX + 0.85, 0.2 * (k + 1), 0.35 + (k + 1) * 0.28, OAK if k % 2 else OAK_D)
c.box(SX + 0.85, 0.0, 0.35, SX + 0.9, 2.3, 0.41, OAK_D)
c.box(SX + 0.85, 0.9, 0.35, SX + 0.9, 2.3, 2.31, OAK_D, pitch=0)
for n in range(5):                                                   # a peg a lodger by the door, and four coats on them
    px = 1.4 + n * 0.32
    c.box(px, 1.62, 0.02, px + 0.03, 1.66, 0.12, OAK_D)
    if n != 3:
        c.box(px - 0.1, 0.95, 0.03, px + 0.13, 1.62, 0.1, i.r.tone((0.2, 0.2, 0.23), 0.04))
TX, TZ = 0.45 + 0.5, 3.4                                             # the hall table (interiors._house): the fifth place, laid
c.box(TX - 0.35, 0.76, TZ + 0.55, TX - 0.13, 0.775, TZ + 0.77, LINEN)
c.box(TX - 0.3, 0.775, TZ + 0.6, TX - 0.18, 0.83, TZ + 0.72, (0.45, 0.30, 0.20))

i.keeper(HERO % 89, name="Widow Maren Sedge", who="sedge", job="serf", call="Widow", abed=(22, 5), hours=(18, 6),
         **plain("f", "04_B"))
i.hand(HERO % 13, "Copy-clerk", job="trade", hours=(18, 7), **plain("m", "03_B", 5))
i.hand(HERO % 12, "Counter-man", job="trade", hours=(19, 7), **plain("m", "02_A", 12))
i.hand(HERO % 39, "Copy-clerk", job="trade", hours=(18, 23), **plain("f", "01_B"))
i.fill("press", "The widow's press", ["clean_linen", "lantern"])
i.fill("coffer", "A lodger's coffer, swept round", ["letter", "coat"], lock="plain")
i.done()
