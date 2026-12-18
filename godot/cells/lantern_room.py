#!/usr/bin/env python3
"""The Lantern Room -- K05, on the Tarwalk: the neutral-ground house. Nobody fights in here.

Off the short list (tools/interiors.py): a taphouse, with more lamps than it needs. Sethra's behind the
bar till the small hours and in her cot behind the board till nine.

    python cells/lantern_room.py        writes licensed/scenes/lantern_room.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, Interior, plain  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"

i = Interior("lantern_room", "taphouse", "The Lantern Room", back=("tarwalk_gull", "lantern.door"), seed=5,
             door="The Tarwalk", sub="Nobody fights in here")
for z in (1.9, 7.3):                                                 # the lamps it's named for, down the middle of the room
    i.r.lantern(0.85, 2.75, z, energy=1.0, reach=4.5)

i.keeper(HERO % 92, name="Mother Sethra", who="sethra", job="trade", call="Landlady", abed=(3, 9), **plain("f", "03_A"))
i.hand(GOODWIFE, "Pot-girl", hours=(10, 2))
i.hand(HERO % 13, "Bosun", job="maritime", hours=(16, 1), **plain("m", "01_A"))
i.hand(GOODMAN, "Netter", hours=(17, 0))
i.hand(HERO % 89, "Carter", hours=(18, 1), **plain("f", "02_C"))
i.fill("cashbox", "The Lantern Room's cashbox", ["letter"], coin=26, lock="stout")
i.fill("cellar", "A bottle chest", ["ale", "ale", "bottle"])
i.done()
