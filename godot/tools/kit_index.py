#!/usr/bin/env python3
"""Index every static prefab in the Synty packs so cells can ask for pieces by name.

    python kit_index.py <Assets/Synty dir> <out.json> [--stage <godot/licensed/synty> <name regex>...]

Writes { "prefabs": { "<PrefabName>": { "parts": [...], "lights": [...] } }, "materials": {...} }.
A part is the same record the scene flattener writes (fbx, mesh, mats, x) in the prefab's own space,
so a prefab made of several meshes, or of other prefabs, comes through whole. --stage also copies the
models and textures of every prefab whose name matches one of the patterns.
"""
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import unity_scene_to_json as u  # noqa: E402


def main():
    root, out = sys.argv[1], sys.argv[2]
    assets = u.Assets(root)
    prefabs, mats = {}, {}
    for guid, path in sorted(assets.by_guid.items(), key=lambda kv: kv[1]):
        if not path.endswith(".prefab"):
            continue
        name = os.path.splitext(os.path.basename(path))[0]
        docs = assets.prefab(guid)
        if not docs:
            continue
        fl = u.Flattener(assets)
        try:
            fl.walk(docs, u.IDENT, {})
        except RecursionError:
            continue
        if not fl.out:
            continue
        mats.update(fl.mats)
        rec = {"parts": fl.out, "pack": assets.rel(path).split("/")[0]}
        if fl.lights:
            rec["lights"] = fl.lights
        if name in prefabs:  # same name in two packs: keep both, the later one under pack/name
            prefabs[rec["pack"] + "/" + name] = rec
        else:
            prefabs[name] = rec
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8") as f:
        json.dump({"prefabs": prefabs, "materials": mats}, f)
    print("indexed %d prefabs, %d materials" % (len(prefabs), len(mats)))
    if "--stage" in sys.argv:
        i = sys.argv.index("--stage")
        dest, pats = sys.argv[i + 1], [re.compile(p, re.I) for p in sys.argv[i + 2:]]
        rels = set()
        for name, rec in prefabs.items():
            if any(p.search(name) for p in pats):
                for part in rec["parts"]:
                    rels.add(part["fbx"])
                    for m in part["mats"]:
                        for k in ("tex", "emission_tex"):
                            if m and mats.get(m, {}).get(k):
                                rels.add(mats[m][k])
        print("staged %d new files of %d into %s" % (u.stage(root, dest, rels), len(rels), dest))


if __name__ == "__main__":
    main()
