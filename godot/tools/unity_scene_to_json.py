#!/usr/bin/env python3
"""Flatten a Unity scene built from Synty prefabs into a placement list Godot can load.

Reads the scene YAML and every prefab it instances (by guid, through the .meta files), walks the
transform hierarchy, and writes one JSON: world transforms (already converted to Godot's
right-handed space), the FBX + mesh name + material names for each drawn mesh, the lights and the
cameras. Nothing from the packs is copied: the JSON holds paths and numbers only, and it stays
under godot/licensed/ with the art it points at.

    python unity_scene_to_json.py <Assets/Synty dir> <scene.unity> <out.json> [--stage <godot/licensed/synty>]

--stage copies just the FBX files and textures the scene uses into the project's ignored art folder,
same relative paths, so one command gets a scene from the Unity project to something Godot can open.
"""
import json
import math
import os
import re
import shutil
import sys

DOC_RE = re.compile(r"^--- !u!(\d+) &(-?\d+)( stripped)?\s*$", re.M)
REF_RE = re.compile(r"\{fileID:\s*(-?\d+)(?:,\s*guid:\s*([0-9a-f]+))?[^}]*\}")


def vec(body, key, default):
    m = re.search(r"^\s*%s:\s*\{([^}]*)\}" % re.escape(key), body, re.M)
    if not m:
        return dict(default)
    out = dict(default)
    for part in m.group(1).split(","):
        k, _, v = part.partition(":")
        try:
            out[k.strip()] = float(v)
        except ValueError:
            pass
    return out


def ref(body, key):
    m = re.search(r"^\s*%s:\s*(\{[^}]*\})" % re.escape(key), body, re.M)
    if not m:
        return (0, None)
    r = REF_RE.match(m.group(1))
    return (int(r.group(1)), r.group(2)) if r else (0, None)


def num(body, key, default):
    m = re.search(r"^\s*- %s:\s*(-?[0-9.eE+-]+)\s*$" % re.escape(key), body, re.M)
    return float(m.group(1)) if m else default


def scalar(body, key, default=None):
    m = re.search(r"^\s*%s:\s*(.*)$" % re.escape(key), body, re.M)
    return m.group(1).strip() if m else default


# ---------------------------------------------------------------- 4x4 maths (row-major, column vectors)
def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def trs(p, q, s):
    x, y, z, w = q["x"], q["y"], q["z"], q["w"]
    n = math.sqrt(x * x + y * y + z * z + w * w) or 1.0
    x, y, z, w = x / n, y / n, z / n, w / n
    r = [
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)],
    ]
    sc = [s["x"], s["y"], s["z"]]
    m = [[r[i][j] * sc[j] for j in range(3)] + [0.0] for i in range(3)]
    m[0][3], m[1][3], m[2][3] = p["x"], p["y"], p["z"]
    m.append([0.0, 0.0, 0.0, 1.0])
    return m


IDENT = [[1.0 if i == j else 0.0 for j in range(4)] for i in range(4)]


def to_godot(m):
    """Unity is left-handed, Godot right-handed; FBX meshes land mirrored in X. world_g = S M S."""
    g = [row[:] for row in m]
    for i in range(4):
        g[0][i] = -g[0][i]
    for i in range(4):
        g[i][0] = -g[i][0]
    # Godot Transform3D: basis columns x, y, z then origin
    return [g[0][0], g[1][0], g[2][0], g[0][1], g[1][1], g[2][1], g[0][2], g[1][2], g[2][2], g[0][3], g[1][3], g[2][3]]


# ---------------------------------------------------------------- unity files
class Doc:
    __slots__ = ("cls", "fid", "stripped", "body")

    def __init__(self, cls, fid, stripped, body):
        self.cls, self.fid, self.stripped, self.body = cls, fid, stripped, body


def parse_docs(path):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        text = f.read()
    docs = {}
    ms = list(DOC_RE.finditer(text))
    for i, m in enumerate(ms):
        end = ms[i + 1].start() if i + 1 < len(ms) else len(text)
        docs[int(m.group(2))] = Doc(int(m.group(1)), int(m.group(2)), bool(m.group(3)), text[m.end():end])
    return docs


class Assets:
    def __init__(self, root):
        self.root = root
        self.by_guid = {}
        for d, _, files in os.walk(root):
            for fn in files:
                if fn.endswith(".meta"):
                    p = os.path.join(d, fn)
                    try:
                        with open(p, "r", encoding="utf-8", errors="replace") as f:
                            head = f.read(400)
                    except OSError:
                        continue
                    m = re.search(r"^guid:\s*([0-9a-f]+)", head, re.M)
                    if m:
                        self.by_guid[m.group(1)] = p[:-5]
        self.prefabs = {}
        self.mesh_names = {}
        self.materials = {}

    def rel(self, path):
        return os.path.relpath(path, self.root).replace("\\", "/")

    def prefab(self, guid):
        if guid not in self.prefabs:
            p = self.by_guid.get(guid)
            self.prefabs[guid] = parse_docs(p) if p and p.endswith(".prefab") else None
        return self.prefabs[guid]

    def mesh_name(self, guid, fid):
        key = (guid, fid)
        if key in self.mesh_names:
            return self.mesh_names[key]
        name = None
        p = self.by_guid.get(guid)
        if p and os.path.exists(p + ".meta"):
            with open(p + ".meta", "r", encoding="utf-8", errors="replace") as f:
                meta = f.read()
            m = re.search(r"^\s*%d:\s*(.+)$" % fid, meta, re.M)  # fileIDToRecycleName
            if m:
                name = m.group(1).strip()
            else:  # internalIDToNameTable
                m = re.search(r"-\s*first:\s*\n\s*\d+:\s*%d\s*\n\s*second:\s*(.+)$" % fid, meta, re.M)
                if m:
                    name = m.group(1).strip()
        self.mesh_names[key] = name
        return name

    def material(self, guid):
        if guid in self.materials:
            return self.materials[guid]
        p = self.by_guid.get(guid)
        out = None
        if p and p.endswith(".mat"):
            with open(p, "r", encoding="utf-8", errors="replace") as f:
                body = f.read()
            tex = None
            # first texture slot that is actually set, preferring the usual albedo names
            slots = re.findall(r"-\s*(\w+):\s*\n\s*m_Texture:\s*\{fileID:\s*\d+,\s*guid:\s*([0-9a-f]+)", body)
            pref = ["_MainTex", "_BaseMap", "_Albedo_Map", "_Base_Texture", "_Texture", "_MainTexture"]
            slots.sort(key=lambda s: pref.index(s[0]) if s[0] in pref else 99)
            emis = None
            for name, g in slots:
                tp = self.by_guid.get(g)
                if not tp:
                    continue
                if "mission" in name:
                    emis = emis or self.rel(tp)
                elif tex is None and "ormal" not in name:
                    tex = self.rel(tp)
            col = vec(body, "- _Color", {"r": 1, "g": 1, "b": 1, "a": 1})
            tint = vec(body, "- _TintColor", {"r": 1, "g": 1, "b": 1, "a": 1})
            ecol = vec(body, "- _EmissionColor", vec(body, "- _Emission_Color", {"r": 0, "g": 0, "b": 0, "a": 0}))
            out = {
                "name": os.path.splitext(os.path.basename(p))[0],
                "tex": tex,
                "emission_tex": emis,
                "color": [col["r"], col["g"], col["b"], col["a"]],
                "emission": [ecol["r"], ecol["g"], ecol["b"]],
                "transparent": "_ALPHABLEND_ON" in body or "_SURFACE_TYPE_TRANSPARENT" in body or col["a"] < 0.99,
                "metallic": num(body, "_Metallic", 0.0),
                "smoothness": num(body, "_Smoothness", num(body, "_Glossiness", 0.2)),
                # the built-in particle shaders (additive beams, glows) have no lit surface at all
                "additive": bool(re.search(r"m_Shader:\s*\{fileID:\s*20[0-9],\s*guid:\s*0000000000000000f000000000000000", body)),
                "tint": [tint["r"], tint["g"], tint["b"], tint["a"]],
            }
        self.materials[guid] = out
        return out


LOD_SKIP = re.compile(r"_LOD[1-9]\d*$", re.I)


class Flattener:
    def __init__(self, assets):
        self.a = assets
        self.out = []
        self.mats = {}
        self.lights = []
        self.cameras = []
        self.missing = {}

    # -- a set of docs (scene or prefab) with per-target property overrides
    def walk(self, docs, parent_world, overrides, depth=0):
        if depth > 8:
            return
        tf = {fid: d for fid, d in docs.items() if d.cls in (4, 224) and not d.stripped}
        gos = {fid: d for fid, d in docs.items() if d.cls == 1 and not d.stripped}
        world = {}

        def local(fid):
            d = tf[fid]
            ov = overrides.get(fid, {})
            p = vec(d.body, "m_LocalPosition", {"x": 0, "y": 0, "z": 0})
            q = vec(d.body, "m_LocalRotation", {"x": 0, "y": 0, "z": 0, "w": 1})
            s = vec(d.body, "m_LocalScale", {"x": 1, "y": 1, "z": 1})
            for k, v in ov.items():
                base, _, ax = k.partition(".")
                tgt = {"m_LocalPosition": p, "m_LocalRotation": q, "m_LocalScale": s}.get(base)
                if tgt is not None and ax:
                    try:
                        tgt[ax] = float(v)
                    except ValueError:
                        pass
            return trs(p, q, s)

        def world_of(fid, guard=0):
            if fid in world:
                return world[fid]
            if fid not in tf or guard > 64:
                return parent_world
            father, _ = ref(tf[fid].body, "m_Father")
            if father in tf:
                base = world_of(father, guard + 1)
            elif father in stripped_parent:
                base = stripped_parent[father]
            else:
                base = parent_world
            world[fid] = mat_mul(base, local(fid))
            return world[fid]

        def active(go_fid):
            d = gos.get(go_fid)
            if d is None:
                return True
            v = overrides.get(go_fid, {}).get("m_IsActive", scalar(d.body, "m_IsActive", "1"))
            return str(v).strip() != "0"

        def go_active_chain(tfid, guard=0):
            if tfid not in tf or guard > 64:
                return True
            g, _ = ref(tf[tfid].body, "m_GameObject")
            if not active(g):
                return False
            father, _ = ref(tf[tfid].body, "m_Father")
            return go_active_chain(father, guard + 1)

        go_tf = {}
        for fid, d in tf.items():
            g, _ = ref(d.body, "m_GameObject")
            go_tf[g] = fid

        # nested prefab instances first, so stripped transforms can resolve to their roots
        stripped_parent = {}
        instances = [d for d in docs.values() if d.cls == 1001 and "m_Modification" in d.body
                     and "m_IsPrefabParent: 1" not in d.body and "m_IsPrefabAsset" not in d.body]
        inst_world = {}
        pending = list(instances)
        stripped_of = {}
        for fid, d in docs.items():
            if d.cls in (4, 224) and d.stripped:
                pi, _ = ref(d.body, "m_PrefabInstance")
                if not pi:
                    pi, _ = ref(d.body, "m_PrefabInternal")
                stripped_of[fid] = pi

        def inst_parent_world(d, guard=0):
            par, _ = ref(d.body, "m_TransformParent")
            if par in tf:
                return world_of(par)
            if par in stripped_of and guard < 32:
                owner = docs.get(stripped_of[par])
                if owner is not None:
                    return inst_root_world(owner, guard + 1)
            return parent_world

        def inst_overrides(d):
            ov = {}
            for m in re.finditer(r"-\s*target:\s*\{fileID:\s*(-?\d+)[^}]*\}\s*\n\s*propertyPath:\s*(\S+)\s*\n\s*value:\s*(.*)", d.body):
                ov.setdefault(int(m.group(1)), {})[m.group(2)] = m.group(3).strip()
            return ov

        def inst_root_world(d, guard=0):
            if d.fid in inst_world:
                return inst_world[d.fid]
            _, guid = ref(d.body, "m_SourcePrefab")
            if not guid:
                _, guid = ref(d.body, "m_ParentPrefab")
            pdocs = self.a.prefab(guid) if guid else None
            base = inst_parent_world(d, guard)
            w = base
            if pdocs:
                ov = inst_overrides(d)
                roots = [t for t in pdocs.values() if t.cls in (4, 224) and not t.stripped and ref(t.body, "m_Father")[0] == 0]
                if roots:
                    t = roots[0]
                    p = vec(t.body, "m_LocalPosition", {"x": 0, "y": 0, "z": 0})
                    q = vec(t.body, "m_LocalRotation", {"x": 0, "y": 0, "z": 0, "w": 1})
                    s = vec(t.body, "m_LocalScale", {"x": 1, "y": 1, "z": 1})
                    for k, v in ov.get(t.fid, {}).items():
                        b, _, ax = k.partition(".")
                        tgt = {"m_LocalPosition": p, "m_LocalRotation": q, "m_LocalScale": s}.get(b)
                        if tgt is not None and ax:
                            try:
                                tgt[ax] = float(v)
                            except ValueError:
                                pass
                    w = mat_mul(base, trs(p, q, s))
            inst_world[d.fid] = w
            return w

        for fid, pi in stripped_of.items():
            owner = docs.get(pi)
            if owner is not None and owner.cls == 1001:
                stripped_parent[fid] = inst_root_world(owner)

        # plain meshes in this doc set
        for d in docs.values():
            if d.cls != 33 or d.stripped:
                continue
            g, _ = ref(d.body, "m_GameObject")
            tfid = go_tf.get(g)
            if tfid is None or not go_active_chain(tfid):
                continue
            name = scalar(gos[g].body, "m_Name", "") if g in gos else ""
            if LOD_SKIP.search(name or ""):
                continue
            mfid, mguid = ref(d.body, "m_Mesh")
            if not mguid:
                continue
            rend = next((r for r in docs.values() if r.cls == 23 and ref(r.body, "m_GameObject")[0] == g), None)
            if rend is None or scalar(rend.body, "m_Enabled", "1") == "0":
                continue
            mats = []
            mm = re.search(r"m_Materials:\s*\n((?:\s*-\s*\{[^}]*\}\s*\n)+)", rend.body)
            if mm:
                for r in REF_RE.finditer(mm.group(1)):
                    mat = self.a.material(r.group(2)) if r.group(2) else None
                    if mat:
                        self.mats[mat["name"]] = mat
                        mats.append(mat["name"])
                    else:
                        mats.append(None)
            fbx = self.a.by_guid.get(mguid)
            if not fbx or not fbx.lower().endswith(".fbx"):
                self.missing[mguid] = self.missing.get(mguid, 0) + 1
                continue
            self.out.append({
                "fbx": self.a.rel(fbx),
                "mesh": self.a.mesh_name(mguid, mfid) or name,
                "go": name,
                "mats": mats,
                "x": [round(v, 5) for v in to_godot(world_of(tfid))],
            })

        # lights at every depth (a torch prefab carries its own), cameras at the scene level only
        if True:
            for d in docs.values():
                if d.cls == 108 and not d.stripped:
                    g, _ = ref(d.body, "m_GameObject")
                    tfid = go_tf.get(g)
                    if tfid is None or not go_active_chain(tfid):
                        continue
                    c = vec(d.body, "m_Color", {"r": 1, "g": 1, "b": 1, "a": 1})
                    if scalar(d.body, "m_Enabled", "1") == "0":
                        continue
                    self.lights.append({
                        "type": int(scalar(d.body, "m_Type", "1")),  # 0 spot, 1 directional, 2 point
                        "color": [c["r"], c["g"], c["b"]],
                        "intensity": float(scalar(d.body, "m_Intensity", "1")),
                        "range": float(scalar(d.body, "m_Range", "10")),
                        "x": [round(v, 5) for v in to_godot(world_of(tfid))],
                    })
                if d.cls == 20 and not d.stripped and depth == 0:
                    g, _ = ref(d.body, "m_GameObject")
                    tfid = go_tf.get(g)
                    if tfid is None:
                        continue
                    self.cameras.append({
                        "name": scalar(gos[g].body, "m_Name", "") if g in gos else "",
                        "fov": float(scalar(d.body, "field of view", "60")),
                        "x": [round(v, 5) for v in to_godot(world_of(tfid))],
                    })

        # recurse into prefab instances
        for d in instances:
            _, guid = ref(d.body, "m_SourcePrefab")
            if not guid:
                _, guid = ref(d.body, "m_ParentPrefab")
            pdocs = self.a.prefab(guid) if guid else None
            if not pdocs:
                if guid:
                    self.missing[guid] = self.missing.get(guid, 0) + 1
                continue
            ov = inst_overrides(d)
            # the root's own TRS is applied by the child walk through the overrides; hand it the parent
            self.walk(pdocs, inst_parent_world(d), ov, depth + 1)


def stage(root, dest, rels):
    copied = 0
    for rel in sorted(rels):
        src = os.path.join(root, rel)
        dst = os.path.join(dest, rel)
        if not os.path.exists(src):
            continue
        if os.path.exists(dst) and os.path.getsize(dst) == os.path.getsize(src):
            continue
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(src, dst)
        copied += 1
    return copied


def main():
    root, scene, out = sys.argv[1], sys.argv[2], sys.argv[3]
    assets = Assets(root)
    fl = Flattener(assets)
    fl.walk(parse_docs(scene), IDENT, {})
    data = {"scene": os.path.basename(scene), "placements": fl.out, "materials": fl.mats, "lights": fl.lights, "cameras": fl.cameras}
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8") as f:
        json.dump(data, f)
    fbx = {p["fbx"] for p in fl.out}
    print("placements=%d unique_fbx=%d materials=%d lights=%d cameras=%d missing_refs=%d"
          % (len(fl.out), len(fbx), len(fl.mats), len(fl.lights), len(fl.cameras), sum(fl.missing.values())))
    for g, n in sorted(fl.missing.items(), key=lambda kv: -kv[1])[:8]:
        print("  missing", g, n, assets.by_guid.get(g, "?"))
    if "--stage" in sys.argv:
        dest = sys.argv[sys.argv.index("--stage") + 1]
        rels = set(fbx)
        for m in fl.mats.values():
            for k in ("tex", "emission_tex"):
                if m.get(k):
                    rels.add(m[k])
        print("staged %d new files of %d into %s" % (stage(root, dest, rels), len(rels), dest))


if __name__ == "__main__":
    main()
