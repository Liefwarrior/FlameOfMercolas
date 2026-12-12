#!/usr/bin/env python3
"""Stand kit pieces in rows with their names over them, so a batch can be looked at before it is used.

    python kit_sheet.py <sheet name> <name regex>... [--mat <material> <atlas path>] [--per-row N]
"""
import re
import sys

from cellkit import Cell


def main():
    args = sys.argv[1:]
    name, per_row, mat = args[0], 7, None
    pats = []
    i = 1
    while i < len(args):
        if args[i] == "--per-row":
            per_row = int(args[i + 1]); i += 2
        elif args[i] == "--mat":
            mat = (args[i + 1], args[i + 2]); i += 3
        else:
            pats.append(re.compile(args[i])); i += 1
    c = Cell(name)
    names = [n for n in c.prefabs if "/" not in n and any(p.search(n) for p in pats)
             and not re.search(r"_Snow|_Lite|Collision", n)]
    skin = None
    if mat:
        skin = c.swatch("sheet_skin", mat[0], mat[1])
    c.box(-400, -0.5, -400, 400, 0, 400, (0.33, 0.34, 0.33))
    rows = [names[k:k + per_row] for k in range(0, len(names), per_row)]
    z = 0.0
    for r, row in enumerate(rows):
        sizes = [c.size(n) for n in row]
        depth = max(max(s[2] for s in sizes), 2.0)
        tall = max(s[1] for s in sizes)
        x = 0.0
        for n, s in zip(row, sizes):
            w = max(s[0], 1.6)
            part = c.prefabs[n]["parts"][0]
            cat = c.catalog.get(part["fbx"], {"min": [0, 0, 0], "max": [0, 0, 0]})
            cx = (cat["min"][0] + cat["max"][0]) / 2
            cz = (cat["min"][2] + cat["max"][2]) / 2
            use = skin if (skin and part["mats"] and part["mats"][0] == mat[0]) else None
            c.put(n, x + w / 2 - cx, -min(cat["min"][1], 0), z - cz, mat=use)
            c.label(re.sub(r"^SM_(Gen_)?", "", n), x + w / 2, s[1] - min(cat["min"][1], 0) + 0.5, z)
            x += w + 1.0
        dist = max(x * 0.58, tall * 1.3, 5.0)
        c.camera("row%02d" % r, [x * 0.5 + dist * 0.45, max(tall * 0.9, 2.6), z + depth * 0.5 + dist * 0.9],
                 [x * 0.5, tall * 0.35, z], 55.0)
        z -= depth + 60.0
    c.defaults = {"mood": "noon"}
    c.write()
    print("\n".join("row%02d: %s" % (i, ", ".join(r)) for i, r in enumerate(rows)))


if __name__ == "__main__":
    main()
