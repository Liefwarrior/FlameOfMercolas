#!/usr/bin/env python3
"""Stand the kit's people in rows with their names over them, to pick a cast by eye.

    python people_sheet.py <sheet name> <name regex>... [--skin <atlas>] [--clip <clip>] [--per-row N]
"""
import re
import sys

from cellkit import Cell


def natural(name):
    return [int(t) if t.isdigit() else t for t in re.split(r"(\d+)", name)]


def main():
    args = sys.argv[1:]
    name, per_row, skin, clip = args[0], 10, None, "idle"
    pats = []
    i = 1
    while i < len(args):
        if args[i] == "--per-row":
            per_row = int(args[i + 1]); i += 2
        elif args[i] == "--skin":
            skin = args[i + 1]; i += 2
        elif args[i] == "--clip":
            clip = args[i + 1]; i += 2
        else:
            pats.append(re.compile(args[i])); i += 1
    c = Cell(name)
    names = sorted((n for n in c.cast() if any(p.search(n) for p in pats)), key=natural)
    c.box(-400, -0.5, -400, 400, 0, 400, (0.33, 0.34, 0.33))
    rows = [names[k:k + per_row] for k in range(0, len(names), per_row)]
    gap = 1.35
    for r, row in enumerate(rows):
        z = -r * 40.0
        for k, n in enumerate(row):
            c.person(n, k * gap, 0, z, yaw=180, clip=clip, skin=skin, at=k * 0.23)
            short = re.sub(r"^(SM_)?(Gen_)?Chr_(FantasyHero_Preset_)?(BR_)?", "", n)
            c.label(short, k * gap, 2.1 + 0.28 * (k % 3), z)
        wide = max(len(row) - 1, 3) * gap
        dist = wide * 0.5 / 0.62 + 1.5
        c.camera("row%02d" % r, [wide * 0.5 + dist * 0.25, 1.5, z + dist], [wide * 0.5, 0.95, z], 40.0)
    c.defaults = {"mood": "noon"}
    c.write()
    print("\n".join("row%02d: %s" % (i, ", ".join(r)) for i, r in enumerate(rows)))


if __name__ == "__main__":
    main()
