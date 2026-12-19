#!/usr/bin/env python3
"""House Quayward -- the C1 mansion, on Ropewynd at the west corner of the Saltgate crossing.

Off the short list (tools/interiors.py): a house, dressed up to its three generations. The gate
gives onto her hall; the courtyard market behind it isn't built. Ceffa keeps the hall by day with
her heir at her elbow and her kin at the board.

    python cells/quayward_hall.py        writes licensed/scenes/quayward_hall.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, MID, OAK, OAK_D, OAK_L, WOOL, WOOL_B, Interior, plain  # noqa: E402

GOLD = (0.62, 0.47, 0.16)
i = Interior("quayward_hall", "house", "House Quayward", back=("tarwalk_gull", "quayward.door"), seed=51,
             door="Ropewynd", sub="Three generations on the mid-slope")
c, r = i.c, i.r
for n, (z0, z1, col) in enumerate(((0.7, 2.0, WOOL), (5.9, 7.3, WOOL_B))):         # hangings on the east wall, either side of the window
    c.box(i.R - 0.04, 0.7, z0, i.R - 0.015, 2.5, z1, r.tone(col, 0.03))
    c.box(i.R - 0.06, 2.5, z0 - 0.06, i.R - 0.01, 2.55, z1 + 0.06, OAK_D)
    for k in range(3):
        c.box(i.R - 0.045, 1.0 + k * 0.5, z0 + 0.1, i.R - 0.012, 1.06 + k * 0.5, z1 - 0.1, GOLD)
c.box(i.L + 0.9, 0.7, i.D - 0.04, MID - 1.0, 2.5, i.D - 0.015, r.tone(WOOL, 0.03))   # and one behind the board's head
c.box(MID - 0.75, 0.0, 6.0, MID - 0.15, 0.5, 6.6, OAK)                             # her chair, where the hall can see it
c.box(MID - 0.78, 0.5, 6.52, MID - 0.12, 1.55, 6.6, OAK)
c.box(MID - 0.7, 1.55, 6.5, MID - 0.2, 1.62, 6.62, GOLD)
for ax in (MID - 0.78, MID - 0.18):
    c.box(ax, 0.5, 6.0, ax + 0.06, 0.78, 6.55, OAK_D)
for sx in (MID + 1.9, MID + 2.6):                                                  # two standing irons with candles, by the board
    c.box(sx - 0.02, 0.0, 1.95, sx + 0.02, 1.3, 1.99, r.IRON, metal=True)
    c.box(sx - 0.12, 0.0, 1.85, sx + 0.12, 0.03, 2.09, r.IRON, metal=True)
    r.candle(sx, 1.3, 1.97)
c.box(i.L + 0.6, 0.0, 0.25, i.L + 2.3, 0.62, 0.8, OAK_L)                           # the plate chest, by the door for the showing
c.box(i.L + 0.58, 0.62, 0.23, i.L + 2.32, 0.67, 0.82, OAK_D)
for k in range(4):
    c.box(i.L + 0.8 + k * 0.38, 0.67, 0.4, i.L + 0.98 + k * 0.38, 0.69 + (k % 2) * 0.12, 0.6, GOLD, metal=0.7)

i.keeper(HERO % 92, name="Ceffa Quayward", who="quayward", job="trade", call="Head of the house", abed=(22, 6),
         **plain("f", "01_A"))
PX, PZ, _ = i.spots["post"]
c.person(HERO % 39, PX - 0.75, 0, PZ + 0.35, face=(MID, 0.0), clip="stand", job="trade", call="Quayward heir", hours=(7, 22),
         **plain("f", "01_C"))
i.hand(HERO % 90, "Quayward kin", job="trade", hours=(7, 23), **plain("m", "01_A", 12))
i.hand(HERO % 24, "Quayward kin", job="trade", hours=(7, 23), **plain("f", "01_B"))
i.hand(HERO % 12, "Quayward kin", job="trade", hours=(11, 23), **plain("m", "01", 5, 8))
i.fill("press", "The house's press", ["clean_linen", "bottle", "bottle"], lock="plain")
i.fill("coffer", "Ceffa's coffer", ["letter", "purse"], coin=44, lock="stout")
i.done()
