#!/usr/bin/env python3
"""The Rows -- K19, on the Gullet's back lane: hammock-space by the night, and a landlord who remembers faces.

Off the short list (tools/interiors.py): a bunkhouse. Vetch is at the desk by his door by day and in
the cot beside it by night; the hammocks fill at dusk and empty at six.

    python cells/the_rows.py        writes licensed/scenes/the_rows.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, Interior, plain  # noqa: E402

GOODMAN, GOODWIFE = "SM_Gen_Chr_Peasent_Male_01", "SM_Gen_Chr_Peasent_Female_01"

i = Interior("the_rows", "bunkhouse", "The Rows", back=("east_end", "rows.door"), seed=19,
             door="The back lane", sub="Hammock-space, by the night")

i.keeper(HERO % 13, name="Keeper Vetch", who="vetch", job="trade", call="Landlord", abed=(23, 6), **plain("m", "01"))
i.hand(HERO % 89, "Lodger", job="maritime", hours=(19, 6), **plain("f", "04_A"))
i.hand(GOODMAN, "Lodger", job="maritime", hours=(20, 6))
i.fill("lockbox", "The landlord's lockbox", coin=12, lock="plain")
i.fill("seachest", "A lodger's sea-chest", ["bandage", "bottle", "rope"], lock="plain")
i.done()
