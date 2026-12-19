#!/usr/bin/env python3
"""The Counting-House -- K36, on Ropewynd at the east corner of the Saltgate crossing.

Off the short list (tools/interiors.py): a shop, with the counter barred to the joists. Gilt keeps
the book at the wicket by day and sleeps on the cot behind it, the vault chest at his back and a
Watch spear at each shoulder the clock round.

    python cells/counting_house.py        writes licensed/scenes/counting_house.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, LINEN, OAK_D, OAK_L, Interior, plain  # noqa: E402

WATCH = "SM_Chr_Soldier_0%d_Black"
IRON = (0.16, 0.16, 0.17)
i = Interior("counting_house", "shop", "The Counting-House", back=("tarwalk_gull", "counting.door"), seed=36,
             door="Ropewynd", sub="The King's coin, and a line for everybody")
c = i.c
CZ = 3.6                                                             # the counter's own line (interiors._shop)
for x0, x1 in ((i.L, -0.3), (0.4, 1.8)):                             # barred from the counter to the joists, a wicket where he sits
    n = int(round((x1 - x0) / 0.13))
    for k in range(n + 1):
        x = x0 + (x1 - x0) * k / n
        c.box(x - 0.014, 0.98, CZ + 0.2, x + 0.014, i.H - 0.1, CZ + 0.228, IRON, metal=0.8)
    for y in (1.5, 2.05, i.H - 0.14):
        c.box(x0, y, CZ + 0.19, x1, y + 0.05, CZ + 0.238, IRON, metal=0.8)
c.box(-0.3, 1.62, CZ + 0.19, 0.4, i.H - 0.1, CZ + 0.238, IRON, metal=0.8)   # over the wicket it's plate
c.box(1.8, 0.0, CZ + 0.16, 1.86, i.H - 0.1, CZ + 0.26, OAK_D)              # the post the gap's gate hangs on
for y in (0.3, 0.9, 1.5, 2.1):                                             # ... and the gate: barred like the rest, and shut
    c.box(1.86, y, CZ + 0.19, i.R, y + 0.05, CZ + 0.238, IRON, metal=0.8)
for k in range(7):
    x = 1.9 + k * (i.R - 1.95) / 6
    c.box(x - 0.014, 0.05, CZ + 0.2, x + 0.014, 2.3, CZ + 0.228, IRON, metal=0.8)
c.box(-1.25, 0.98, CZ + 0.06, -0.5, 1.03, CZ + 0.5, OAK_D)                  # the book, open by the wicket
c.box(-1.23, 1.03, CZ + 0.08, -0.89, 1.045, CZ + 0.48, LINEN, roll=-3)
c.box(-0.86, 1.03, CZ + 0.08, -0.52, 1.045, CZ + 0.48, LINEN, roll=3)
c.box(0.9, 0.98, CZ + 0.12, 0.94, 1.3, CZ + 0.16, IRON, metal=0.8)          # the scales
c.box(0.72, 1.28, CZ + 0.125, 1.12, 1.3, CZ + 0.155, IRON, metal=0.8)
for sx in (0.74, 1.1):
    c.box(sx - 0.07, 1.12, CZ + 0.07, sx + 0.07, 1.135, CZ + 0.21, OAK_L, metal=0.6)
VX, VZ = i.L + 1.5, i.D - 0.35                                             # the vault chest (the shop's own), and the iron on it
for dx in (-0.2, 0.0, 0.2):
    c.box(VX + dx - 0.02, 0.0, VZ - 0.235, VX + dx + 0.02, 0.45, VZ + 0.235, IRON, metal=0.8)
c.box(VX - 0.37, 0.2, VZ - 0.24, VX + 0.37, 0.24, VZ + 0.24, IRON, metal=0.8)
c.box(VX - 0.05, 0.24, VZ - 0.26, VX + 0.05, 0.36, VZ - 0.235, IRON, metal=0.8)   # the lock, the size of a fist

PX, PZ, _ = i.spots["post"]
i.keeper(HERO % 13, name="Master Ondrey Gilt", who="gilt", job="trade", call="Teller", abed=(22, 6),
         **plain("m", "01_B", 3))
for dx in (-1.25, 1.15):                                                    # a spear at each shoulder, the clock round
    c.person(WATCH % 2, PX + dx, 0, PZ + 0.45, face=(PX + dx * 0.4, 0.0), clip="stand", job="watch", call="Watchman")
i.fill("till", "The day's box", coin=26, lock="stout")
i.fill("chest", "The vault chest", ["strongbox", "letter"], coin=140, lock="stout")
i.done()
