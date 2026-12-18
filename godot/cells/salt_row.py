#!/usr/bin/env python3
"""Salt Row -- K11, on the Tarwalk's west run: gutting benches, salting tubs, and the curers' bunks at the back.

Off the short list (tools/interiors.py): a workshed. Salla's at the tubs by day and in the bunk at
the back by night; the knife-hands walk in at six.

    python cells/salt_row.py        writes licensed/scenes/salt_row.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, OAK_D, Interior, plain  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"

BRINE, HERRING, SALT = (0.30, 0.36, 0.36), (0.62, 0.66, 0.68), (0.84, 0.84, 0.80)
i = Interior("salt_row", "workshed", "Salt Row", back=("tarwalk_gull", "saltrow.door"), seed=11,
             door="The Tarwalk", sub="Herring, gutted and laid down in salt", work=HERRING)
c, r = i.c, i.r
for n, (x, z) in enumerate(((i.L + 1.5, 1.0), (i.L + 2.5, 1.2), (i.L + 1.9, 2.0), (-0.4, 9.3), (0.6, 9.6))):   # the tubs
    c.box(x - 0.42, 0.0, z - 0.42, x + 0.42, 0.62, z + 0.42, r.tone(OAK_D, 0.04), yaw=n * 17)
    c.box(x - 0.36, 0.6, z - 0.36, x + 0.36, 0.64, z + 0.36, SALT if n % 2 else BRINE, yaw=n * 17)
c.box(i.R - 0.5, 2.3, 2.0, i.R - 0.46, 2.34, 6.0, OAK_D)             # a rail of split fish, drying
for n in range(14):
    z = 2.15 + n * 0.28
    c.box(i.R - 0.53, 1.95 + (n % 3) * 0.04, z, i.R - 0.43, 2.3, z + 0.14, r.tone(HERRING, 0.07))

i.keeper(HERO % 89, name="Salla", who="salla", job="trade", call="Mistress", abed=(21, 4), **plain("f", "01_C"))
i.hand(GOODWIFE, "Knife-hand")
i.hand(GOODMAN, "Knife-hand")
i.hand(HERO % 24, "Knife-hand", **plain("f", "02_B"))
i.hand(GOODMAN, "Curer")
i.fill("strongbox", "Salla's strongbox", coin=22, lock="plain")
i.fill("toolchest", "A curer's chest", ["rope", "bandage"])
i.done()
