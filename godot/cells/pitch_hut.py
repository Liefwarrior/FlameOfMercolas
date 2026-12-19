#!/usr/bin/env python3
"""Ulwer's hut -- over the way from the Pitchfield, hard by the west gate. Where the pitch-master sleeps.

Off the short list (tools/interiors.py): a hut. The one fire he'll have near him is the size of a
hand, and there's more sand in here than food.

    python cells/pitch_hut.py        writes licensed/scenes/pitch_hut.json
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from interiors import HERO, Interior, plain  # noqa: E402

i = Interior("pitch_hut", "hut", "Ulwer's hut", back=("tarwalk_gull", "pitchhut.door"), seed=9,
             door="The Tarwalk", sub="Three pails of sand and one small fire")
c = i.c
for k in range(3):                                                   # sand, in reach of the fire
    x = i.L + 1.45 + k * 0.36
    c.box(x, 0.0, 1.55, x + 0.3, 0.3, 1.85, (0.33, 0.25, 0.16))
    c.box(x + 0.03, 0.3, 1.58, x + 0.27, 0.32, 1.82, (0.62, 0.55, 0.40))
c.box(i.R - 0.5, 0.0, 0.25, i.R - 0.1, 0.8, 0.65, (0.30, 0.22, 0.15))  # a water butt by the door
c.box(i.R - 0.47, 0.8, 0.28, i.R - 0.13, 0.82, 0.62, (0.10, 0.14, 0.17))
c.box(-0.3, 1.5, i.D - 0.1, -0.26, 1.56, i.D - 0.02, (0.2, 0.2, 0.21))  # his coat, on a nail, well off the hearth
c.box(-0.5, 0.75, i.D - 0.1, -0.08, 1.5, i.D - 0.04, (0.08, 0.075, 0.07))

i.keeper(HERO % 90, name="Pitch-Master Ulwer", who="ulwer", job="maritime", call="Pitch-master", abed=(22, 5), hours=(20, 6),
         **plain("m", "04_A", 12, 8))
i.fill("crock", "Ulwer's crock", ["bottle", "knife"], coin=9)
i.done()
