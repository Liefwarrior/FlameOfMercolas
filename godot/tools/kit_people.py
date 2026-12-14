#!/usr/bin/env python3
"""Index the rigged character prefabs in the Synty packs: what each one shows, and in which material.

    python kit_people.py <Assets/Synty dir> <out.json> [--stage <godot/licensed/synty>]
                         [--clips <Assets/Malbers Animations dir> <godot/licensed/anims>]

A character prefab is one rig file with every body in it and most of them switched off. So a record
is short: the rig, the nodes that are on (skinned bodies and the bits hung off bones), and the
material each one wears. --stage copies the rigs and their textures into the ignored art folder.
--clips copies the motion clips tools/clip_bake.gd asks for, and the rig they were made on, the same
way (spaces in the file names become underscores, the clip rig gets a leading underscore).
"""
import json
import os
import re
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import unity_scene_to_json as u  # noqa: E402

MAT_RE = re.compile(r"m_Materials:\s*\n\s*-\s*\{fileID:\s*-?\d+,\s*guid:\s*([0-9a-f]+)")
COLOR_RE = re.compile(r"^\s*- (_Color_\w+):\s*\{r:\s*([-0-9.e]+),\s*g:\s*([-0-9.e]+),\s*b:\s*([-0-9.e]+)", re.M)
SKIN_FOLDERS = ["PolygonFantasyHeroCharacters/Textures/Textures"]
TEX_RE = re.compile(r"-\s*(\w+):\s*\n\s*m_Texture:\s*\{fileID:\s*\d+,\s*guid:\s*([0-9a-f]+)")


def material(assets, guid, mats):
    m = assets.material(guid)
    if not m:
        return None
    if m["name"] not in mats:
        rec = dict(m)
        with open(assets.by_guid[guid], "r", encoding="utf-8", errors="replace") as f:
            body = f.read()
        cols = {k: [float(r), float(g), float(b)] for k, r, g, b in COLOR_RE.findall(body)}
        if cols:  # the hero kit's recolour shader: one texture, masks, and a colour per mask
            rec["colors"] = cols
            rec["masks"] = {n: assets.rel(assets.by_guid[g]) for n, g in TEX_RE.findall(body)
                            if g in assets.by_guid and "ask" in n}
        mats[m["name"]] = rec
    return m["name"]


CLIP_RIG = "Steve_v2"   # the body the clips were animated on; clip_bake.gd reads its rest pose


def stage_clips(malbers, dest):
    """Copy every clip clip_bake.gd names, found by file name anywhere under the Malbers folder."""
    bake = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "clip_bake.gd"), encoding="utf-8").read()
    table = bake[bake.index("const CLIPS"):]
    want = {s for s in re.findall(r'\["([A-Za-z0-9_]+)",\s*(?:true|false)\]', table[:table.index("}")])}
    want.add(CLIP_RIG)
    found = {}
    for folder, _dirs, files in os.walk(malbers):
        for fn in files:
            stem, ext = os.path.splitext(fn)
            key = stem.replace(" ", "_")
            if ext.lower() == ".fbx" and key in want and key not in found:
                found[key] = os.path.join(folder, fn)
    os.makedirs(dest, exist_ok=True)
    new = 0
    for key, src in sorted(found.items()):
        to = os.path.join(dest, ("_" if key == CLIP_RIG else "") + key + ".fbx")
        if not os.path.exists(to):
            shutil.copyfile(src, to)
            new += 1
    missing = sorted(want - set(found))
    print("clips: %d new of %d into %s%s" % (new, len(found), dest, "  MISSING " + ", ".join(missing) if missing else ""))


def main():
    if "--clips" in sys.argv:
        i = sys.argv.index("--clips")
        stage_clips(sys.argv[i + 1], sys.argv[i + 2])
        del sys.argv[i:i + 3]
        if len(sys.argv) < 3:
            return
    root, out = sys.argv[1], sys.argv[2]
    assets = u.Assets(root)
    people, mats = {}, {}
    for guid, path in sorted(assets.by_guid.items(), key=lambda kv: kv[1]):
        if not path.endswith(".prefab"):
            continue
        docs = assets.prefab(guid)
        if not docs or not any(d.cls == 137 for d in docs.values()):
            continue
        go = {f: (u.scalar(d.body, "m_Name", ""), u.scalar(d.body, "m_IsActive", "1") == "1")
              for f, d in docs.items() if d.cls == 1}
        father, tf_of = {}, {}
        for f, d in docs.items():
            if d.cls == 4:
                g = u.ref(d.body, "m_GameObject")[0]
                tf_of[g] = f
                father[f] = (u.ref(d.body, "m_Father")[0], g)

        def shown(g):
            t = tf_of.get(g)
            for _ in range(64):
                if t not in father:
                    return True
                up, owner = father[t]
                if not go.get(owner, ("", True))[1]:
                    return False
                t = up
            return True

        rig, show = None, {}
        for d in docs.values():
            if d.cls not in (137, 23):
                continue
            g = u.ref(d.body, "m_GameObject")[0]
            if g not in go or not shown(g) or u.scalar(d.body, "m_Enabled", "1") != "1":
                continue
            mm = MAT_RE.search(d.body)
            show[go[g][0]] = material(assets, mm.group(1), mats) if mm else None
            if d.cls == 137:
                mg = u.ref(d.body, "m_Mesh")[1]
                if mg in assets.by_guid:
                    rig = assets.rel(assets.by_guid[mg])
        if rig and show:
            name = os.path.splitext(os.path.basename(path))[0]
            people[name] = {"rig": rig, "show": show}
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8") as f:
        json.dump({"people": people, "materials": mats}, f, indent=1)
    rigs = sorted({p["rig"] for p in people.values()})
    print("indexed %d people on %d rigs, %d materials" % (len(people), len(rigs), len(mats)))
    for r in rigs:
        print("  ", r, sum(1 for p in people.values() if p["rig"] == r))
    if "--stage" in sys.argv:
        dest = sys.argv[sys.argv.index("--stage") + 1]
        rels = set(rigs)
        for m in mats.values():
            for k in ("tex", "emission_tex"):
                if m.get(k):
                    rels.add(m[k])
            rels.update(m.get("masks", {}).values())
        for folder in SKIN_FOLDERS:  # whole folders of alternate colourways
            for fn in os.listdir(os.path.join(root, folder)):
                if fn.lower().endswith(".png"):
                    rels.add(folder + "/" + fn)
        print("staged %d new files of %d into %s" % (u.stage(root, dest, rels), len(rels), dest))


if __name__ == "__main__":
    main()
