#!/usr/bin/env python3
"""Author a cell in a few lines of Python and write the scene list the loader reads.

A cell file says which kit pieces go where (names and transforms, nothing else), so the cell itself can
live in git while the art stays in godot/licensed/. Coordinates are Godot's: y up, metres, yaw in degrees
turning left around y. North is -z by the house convention, so the harbour sits at low z.
"""
import contextlib
import json
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
GODOT = os.path.dirname(HERE)
KIT = os.path.join(GODOT, "licensed", "kit", "index.json")
CATALOG = os.path.join(GODOT, "licensed", "catalog.json")
PEOPLE = os.path.join(GODOT, "licensed", "kit", "people.json")
ART = os.path.join(GODOT, "licensed", "synty")
CRACK_GLOW = 0.4      # the most a thin strip of light gives off (box(): under a door, between boards)


def _rot_y(deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [[c, 0, s], [0, 1, 0], [-s, 0, c]]


def _rot_x(deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [[1, 0, 0], [0, c, -s], [0, s, c]]


def _rot_z(deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [[c, -s, 0], [s, c, 0], [0, 0, 1]]


def _mm(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def _mv(a, v):
    return [sum(a[i][k] * v[k] for k in range(3)) for i in range(3)]


def _basis(yaw=0.0, pitch=0.0, roll=0.0, scale=1.0):
    s = scale if isinstance(scale, (list, tuple)) else (scale, scale, scale)
    m = _mm(_rot_y(yaw), _mm(_rot_x(pitch), _rot_z(roll)))
    return [[m[i][j] * s[j] for j in range(3)] for i in range(3)]


def _pack(m, o):
    # the loader wants basis columns x, y, z and then the origin
    return [round(v, 5) for v in (m[0][0], m[1][0], m[2][0], m[0][1], m[1][1], m[2][1],
                                   m[0][2], m[1][2], m[2][2], o[0], o[1], o[2])]


def _scaled(x, s):
    """A packed transform made that much bigger along each of its parent's axes."""
    if not s:
        return x
    return [round(v * s[i % 3], 5) for i, v in enumerate(x)]


def _unpack(a):
    return [[a[0], a[3], a[6]], [a[1], a[4], a[7]], [a[2], a[5], a[8]]], [a[9], a[10], a[11]]


class Cell:
    def __init__(self, name):
        self.name = name
        with open(KIT, encoding="utf-8") as f:
            kit = json.load(f)
        self.prefabs, self.kit_mats = kit["prefabs"], kit["materials"]
        self.catalog = json.load(open(CATALOG, encoding="utf-8")) if os.path.exists(CATALOG) else {}
        self.placements, self.prims, self.lights, self.cameras, self.labels = [], [], [], [], []
        self.places, self.materials, self.defaults, self.water = [], {}, {}, None
        self.edge = None
        self.smokes = []
        self.doors = []
        self.clues = []
        self.stashes = []
        self.rooms = []
        self.areas = []
        self.roofs = []       # the tops a body up on is on the roofs (game/climb.gd): a roof run's
        self.title = None     # (where, name, a line under it): said in the corner when you walk in
        self.kind = ""        # what sort of room, off tools/interiors.py's list: who says what in passing
        self.people, self._cast, self._atlases = [], None, None
        self.count = 0
        self.house_skin = {}  # kit material -> the swatch this cell wears by default

    # ------------------------------------------------------------ materials
    def swatch(self, name, like, tex):
        """A second skin for a pack: the same material as `like` reading another atlas."""
        m = dict(self.kit_mats[like])
        m["name"], m["tex"] = name, tex
        self.materials[name] = m
        return name

    # ------------------------------------------------------------ pieces
    def size(self, prefab):
        """Width, height, depth of a one-mesh piece, from the measured kit."""
        part = self.prefabs[prefab]["parts"][0]
        c = self.catalog.get(part["fbx"])
        return [c["max"][i] - c["min"][i] for i in range(3)] if c else [0, 0, 0]

    def put(self, prefab, x, y, z, yaw=0.0, scale=1.0, mat=None, pitch=0.0, roll=0.0, ghost=False, hung=None,
            front=None):
        """Stand a kit piece at a point. `mat` is a swatch for the piece's own pack (other packs keep their
        skin; with none given the cell's house skin applies). `ghost` leaves it out of the collision.
        `hung` is the point it hangs from, for a thing on a chain: it turns about that point in the
        draught, and everything hung from the same point turns with it. Give it a `front` as well (the
        way it faces, x and z) and it's somebody: a light held near turns them to it. What hangs
        is never in the collision, so stand an unseen box where it is."""
        if prefab not in self.prefabs:
            raise KeyError("no kit piece called %s" % prefab)
        b = _basis(yaw, pitch, roll, scale)
        for part in self.prefabs[prefab]["parts"]:
            pb, po = _unpack(part["x"])
            o = _mv(b, po)
            mats = [self._skin(m, mat) for m in part["mats"]]
            rec = {"fbx": part["fbx"], "mesh": part["mesh"], "go": prefab, "mats": mats,
                   "x": _pack(_mm(b, pb), [o[0] + x, o[1] + y, o[2] + z])}
            if ghost or hung is not None:
                rec["ghost"] = True
            if hung is not None:
                rec["hung"] = list(hung)
                if front is not None:
                    rec["front"] = list(front)
            self.placements.append(rec)
        self.count += 1
        return self

    def _skin(self, kit_mat, want):
        if not kit_mat or kit_mat not in self.kit_mats:
            return kit_mat
        pack = (self.kit_mats[kit_mat].get("tex") or "").split("/")[0]
        pick = want or self.house_skin.get(kit_mat)
        if pick and (self.materials[pick].get("tex") or "").split("/")[0] == pack:
            return pick
        if kit_mat in self.house_skin:
            return self.house_skin[kit_mat]
        self.materials.setdefault(kit_mat, self.kit_mats[kit_mat])
        return kit_mat

    def box(self, x0, y0, z0, x1, y1, z1, color, yaw=0.0, pitch=0.0, roll=0.0, metal=False, glow=0.0, unseen=False,
            hung=None, day=False):
        """A plain block between two corners: the ground under the paving, a terrace, a wall's core.
        `unseen` leaves it out of the picture and keeps it in the collision: the kerb round a hole.
        `hung` is the point it hangs from (see put): it's out of the collision and turns with
        whatever else hangs there."""
        cx, cy, cz = (x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2
        rec = {"size": [abs(x1 - x0), abs(y1 - y0), abs(z1 - z0)], "color": list(color),
               "x": _pack(_basis(yaw, pitch, roll), [cx, cy, cz])}
        if metal:
            rec["metal"] = True
        if glow and abs(y1 - y0) <= 0.05 and min(abs(x1 - x0), abs(z1 - z0)) <= 0.12:
            # a crack of light (under a door, between the leaves): a hot strip that thin reads as a
            # bar on the glass, not as light, and it eats whatever's said over it. It glows, a little.
            glow = min(glow, CRACK_GLOW)
            color = [ch * 0.75 for ch in color]
        if glow:
            rec["glow"] = glow
        if day and glow:
            rec["day"] = True     # it's the sun's light, not its own: the loader turns it with the hour
        if unseen:
            rec["unseen"] = True
        if hung is not None:
            rec["hung"] = list(hung)
        self.prims.append(rec)

    def ramp(self, x0, z0, x1, z1, y0, y1, width, thick, color):
        """A sloped slab from (x0, z0, y0) up to (x1, z1, y1): a street that climbs."""
        dx, dz, dy = x1 - x0, z1 - z0, y1 - y0
        run = math.hypot(dx, dz)
        yaw = math.degrees(math.atan2(dx, dz))
        pitch = -math.degrees(math.atan2(dy, run))
        b = _basis(yaw, pitch)
        mid = [(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2]
        drop = _mv(b, [0, -thick / 2, 0])
        self.prims.append({"size": [width, thick, math.hypot(run, dy)], "color": list(color),
                           "x": _pack(b, [mid[0] + drop[0], mid[1] + drop[1], mid[2] + drop[2]])})

    @contextlib.contextmanager
    def only(self, when):
        """Everything put, boxed, lit or left to read inside the `with` is there only while that's so
        about the run: "ended" once the case's last card has been read, "!ended" till then."""
        lists = (self.placements, self.prims, self.lights, self.clues)
        marks = [len(l) for l in lists]
        yield
        for l, n in zip(lists, marks):
            for rec in l[n:]:
                rec["when"] = when

    # ------------------------------------------------------------ light and eyes
    def lamp(self, x, y, z, color=(1.0, 0.72, 0.42), energy=3.0, reach=9.0, shadow=True, fall=None, day=False):
        """A light that goes every way from a point. `fall` is how fast it dies with distance: the
        loader's 1.4 is a flame, and something near 0.5 carries across a big room."""
        rec = {"type": 2, "color": list(color), "intensity": energy, "energy": energy,
               "range": reach, "shadow": shadow, "x": _pack(_basis(), [x, y, z])}
        if fall is not None:
            rec["fall"] = fall
        if day:
            rec["day"] = True     # daylight through glass: gone with the sun (see box)
        self.lights.append(rec)

    def spot(self, eye, to, color=(1.0, 0.72, 0.42), energy=6.0, reach=14.0, angle=20.0, fall=0.5, shadow=True,
             dust=1.5):
        """A shaft of light from `eye` towards `to`: the day through a hole in a roof. `angle` is half
        the cone, `dust` how much of it shows in the air on its way down."""
        f = [to[i] - eye[i] for i in range(3)]
        n = math.sqrt(sum(v * v for v in f))
        zc = [-v / n for v in f]
        up = [0.0, 1.0, 0.0] if abs(zc[1]) < 0.98 else [0.0, 0.0, -1.0]    # straight down has no up to lean on
        xc = [up[1] * zc[2] - up[2] * zc[1], up[2] * zc[0] - up[0] * zc[2], up[0] * zc[1] - up[1] * zc[0]]
        n = math.sqrt(sum(v * v for v in xc))
        xc = [v / n for v in xc]
        yc = [zc[1] * xc[2] - zc[2] * xc[1], zc[2] * xc[0] - zc[0] * xc[2], zc[0] * xc[1] - zc[1] * xc[0]]
        m = [[xc[0], yc[0], zc[0]], [xc[1], yc[1], zc[1]], [xc[2], yc[2], zc[2]]]
        self.lights.append({"type": 0, "godot": True, "color": list(color), "intensity": energy, "energy": energy,
                            "range": reach, "angle": angle, "fall": fall, "dust": dust, "shadow": shadow,
                            "x": _pack(m, list(eye))})

    def camera(self, name, eye, look, fov=60.0):
        f = [look[i] - eye[i] for i in range(3)]
        n = math.sqrt(sum(v * v for v in f))
        zc = [-v / n for v in f]
        xc = [zc[2], 0.0, -zc[0]]  # up cross z
        n = math.hypot(xc[0], xc[2])
        xc = [xc[0] / n, 0.0, xc[2] / n]
        yc = [zc[1] * xc[2] - zc[2] * xc[1], zc[2] * xc[0] - zc[0] * xc[2], zc[0] * xc[1] - zc[1] * xc[0]]
        m = [[xc[0], yc[0], zc[0]], [xc[1], yc[1], zc[1]], [xc[2], yc[2], zc[2]]]
        self.cameras.append({"name": name, "fov": fov, "godot": True, "x": _pack(m, eye)})

    def smoke(self, x, y, z, size=1.0):
        """A chimney that is drawing."""
        self.smokes.append({"pos": [round(x, 3), round(y, 3), round(z, 3)], "size": size})

    def label(self, text, x, y, z):
        self.labels.append({"text": text, "pos": [x, y, z]})

    def bounds(self, x0, z0, x1, z1):
        """Where the cell ends, for the simulation: nobody of its is ever stood or walked outside
        this. A street wants one -- past its gates there's only backdrop. A room doesn't."""
        self.edge = [min(x0, x1), min(z0, z1), max(x0, x1), max(z0, z1)]

    def room(self, name, x0, z0, x1, z1):
        """A part of the cell with a name of its own: walk into it and the corner says so, once."""
        self.rooms.append({"name": name, "box": [min(x0, x1), min(z0, z1), max(x0, x1), max(z0, z1)]})

    def area(self, name, x0, z0, x1, z1):
        """A part of a street with a name on the map (M) -- the Rise, the wynd, the plaza. Unlike a
        room, walking into it says nothing; it's only for the map to name."""
        self.areas.append({"name": name, "box": [min(x0, x1), min(z0, z1), max(x0, x1), max(z0, z1)]})

    def roof(self, name, x0, z0, x1, z1, y0, y1=None):
        """A top that's a roof: stand on it, anywhere between y0 and y1, and you're up on the roofs. The
        first time you're up on one higher than you've been in the cell, that's a roof run (game/climb.gd).
        Only what's marked counts -- a crate stack isn't the roofs."""
        self.roofs.append({"name": name, "box": [min(x0, x1), min(z0, z1), max(x0, x1), max(z0, z1)],
                           "y": [y0, y0 if y1 is None else y1]})

    def place(self, name, x, y, z, kind="spot", **more):
        """A named place the simulation will be told about when it comes in under the cell."""
        self.places.append(dict({"name": name, "kind": kind, "pos": [x, y, z]}, **more))

    def door(self, name, x, y, z, yaw, to, at, label, leads=(), wide=1.5, tall=2.4, walk=False, shut="",
             after="", over="", says="", needs="", gives="", beat=(), ends=False, when=""):
        """A door that goes somewhere. (x, y, z) is the foot of the leaf and `yaw` the way you face when
        you stand in front of it. `to` is the cell on the other side, `at` the place in that cell you
        arrive at, `label` what the prompt calls it. `leads` are casebook leads that are read behind it:
        while one of them is open the door carries the mark. `walk` makes it a gate: no key, you go
        through it by walking through it. `shut` is what the prompt says while the cell behind it
        isn't built yet (a door with nothing behind it stays a wall).
        `after` is a casebook lead: the door is a wall until that lead has been followed, and `over`
        is the thing you read (a clue's name) that it then takes the place of -- the grate you
        leaned on is the grate you go through. `says` is the line under the name of where you
        arrive, for a way in that wants its own first words.
        `needs` is somebody under the ward who has to be settled first (thin, merle: steel.gd keeps
        who is), and till then the prompt says `shut`. `gives` is a thing put in your hand the first
        time you go through (ember), and `beat` the lines that go up on the glass when it is.
        `ends` is the way out that ends the case: a breath stood on the other side, then the cards.
        `when` is something that has to have happened in the run (ended, or !ended for not yet):
        till it holds the door's there and the prompt says `shut`."""
        rec = {"name": name, "pos": [x, y, z], "yaw": yaw, "to": to, "at": at, "label": label,
               "leads": list(leads), "wide": wide, "tall": tall}
        if walk:
            rec["walk"] = True
        if ends:
            rec["ends"] = True
        if shut:
            rec["shut"] = shut
        for key, value in (("after", after), ("over", over), ("says", says), ("needs", needs), ("gives", gives),
                           ("beat", list(beat)), ("when", when)):
            if value:
                rec[key] = value
        self.doors.append(rec)

    def boarding(self, axis, at, a0, a1, y0, y1, back, col, lap, rng, step=0.31, thick=0.14):
        """A run of upright boards, lapped. `axis` is the way the run goes ("x" or "z"), `at` where
        its face stands, and `back` the side the boards' backs are on (+1 or -1): the laps show on
        the other. `lap` is the colour of the lip between two boards, and `rng` shades each one."""
        lo, hi = (at, at + thick * back) if back > 0 else (at + thick * back, at)
        f0, f1 = min(at, at - 0.012 * back), max(at, at - 0.012 * back)
        if axis == "z":
            self.box(lo, y0, a0, hi, y1, a1, col)
        else:
            self.box(a0, y0, lo, a1, y1, hi, col)
        n = max(1, round((a1 - a0) / step))
        for i in range(n + 1):
            u = a0 + (a1 - a0) * i / n
            k = 1.0 + rng.uniform(-0.12, 0.12)
            shade = tuple(v * k for v in lap)
            if axis == "z":
                self.box(f0, y0, u - 0.022, f1, y1, u + 0.022, shade)
            else:
                self.box(u - 0.022, y0, f0, u + 0.022, y1, f1, shade)

    def clue(self, name, x, y, z, label, lead=None, see="", size=(1.0, 0.6, 1.0), yaw=0.0, back=None, needs="",
             act=""):
        """Something you read by standing at it and looking. (x, y, z) is the middle of its foot and
        `size` (wide, tall, deep) the box the look lands on. `label` is what the prompt calls it.
        `lead` is the casebook lead that lies here: looking reads it, and what you see is the lead's
        own `book.see` words from the raws. A thing with no lead behind it says `see` and that's all.
        `back` is how far off the no-hands drive stands to read it, for when its own rule (further
        back from a tall thing) is wrong: a box you look down into wants you right over it.
        `needs` is somebody under the ward who has to be settled before it's there to read (thin: the
        skin he leaves, which lies wherever he was stood when he left it).
        `act` is a thing you do here as well as look (marrow: the door the writ's served at, game/eviction.gd)."""
        rec = {"name": name, "pos": [x, y, z], "label": label, "size": list(size), "yaw": yaw}
        if needs:
            rec["needs"] = needs
        if act:
            rec["act"] = act
        if back is not None:
            rec["back"] = back
        if lead:
            rec["lead"] = lead
        if see:
            rec["see"] = see
        self.clues.append(rec)

    # ------------------------------------------------------------ people
    def stash(self, name, label, x, y, z, size=(0.6, 0.45, 0.45), items=(), coin=0, lock="", yaw=0.0, room=""):
        """Something in the cell you can open and go through: a look-box over a prop that's already
        stood there, the same as a row of items/searches.json (and a row there for this cell wins).
        (x, y, z) is the middle of its foot, `items` are item ids, `lock` is plain, warded, stout or
        master, or nothing for a lid that just lifts. `room` is whose it is: a box with a room or a
        lock on it is somebody's, and what's in it is theirs."""
        rec = {"name": name, "label": label, "pos": [round(x, 3), round(y, 3), round(z, 3)], "size": list(size),
               "yaw": yaw, "items": list(items), "coin": coin}
        if lock:
            rec["lock"] = lock
        if room:
            rec["room"] = room
        self.stashes.append(rec)

    def cast(self):
        """Everybody the kit can stand up: name -> the rig they live in and what they wear."""
        if self._cast is None:
            with open(PEOPLE, encoding="utf-8") as f:
                self._cast = json.load(f)
        return self._cast["people"]

    def person(self, kind, x, y, z, yaw=0.0, clip="idle", skin=None, face=None, name=None, at=None, scale=1.0,
               who=None, job=None, call=None, seated=False, beat=None, linger=None, pace=None, foe=None,
               only=False, teaches=False, bare=(), wear=(), hours=None, night=None):
        """Stand somebody at a point. `yaw` 0 looks north like the player does; `face=(x, z)` turns them
        to look at a spot instead. `skin` is another colour atlas from their own pack, by file name.
        `name` is for whoever the simulation will know them as -- it is never drawn.
        `who` is their id in the notables raws, `job` the trade they answer questions as (maritime,
        serf, watch, clergy, wastrel, trade, husbandry), `call` what you'd call them on sight before
        you have a name. Somebody with a `job` can be spoken to; `only` keeps them to the lines
        written for them by name or by call (no trade talk, no common talk). `teaches` is for the priest of
        the Flame: he has craftings to hand over, and "Learn a crafting" goes on his list. `seated` keeps them at the height
        you gave instead of standing them on whatever is under them, which for a sitter is the bench.
        `beat` gives them somewhere to be: a list of stops they walk to in turn and then home again,
        round and round. A stop is a place name, or (x, z) on their own level, or (x, y, z); wrap it
        as (stop, seconds) to say how long they stand there (6 if you don't). `linger` is how long
        they stand at home, `pace` their walk against everybody else's (1.0).
        `foe` makes them somebody who goes for you on sight (game/steel.gd): a dict of `weapon` (an
        id out of content/raws/items/items.json; none is fists), `looks` (the kit piece that's in
        their hand), `hp` if they aren't the sim's ordinary 24, and `kind` for somebody under the ward,
        who fights on the Outfall's clock (knife, rat, merle, thin: the sim's own kinds, and it has
        the numbers), `sleeve` if what he's carrying stays out of sight until he turns on you.
        Without a kind they fight like the street does: `pro` for somebody who keeps
        a guard up like it's their trade, `wakes` for how far off they see you (9 m).
        `trap` is for one of the hung who isn't dead: a dict of `hook` (the hang point of the body
        he is till then), `door` (x, z) and `clear` (metres). Till you're that far in from the door
        he's out of sight and the body on the hook stands for him; then the body goes, he drops, and
        he's at you. `apart` is the steps between one of them and the next (50).
        `bare` takes things off them: any part of theirs with one of these in its name is left in
        the box ("ShoulderAttach" for a soldier's pauldrons on somebody who isn't one).
        `wear` puts parts on them out of the same box, by their node names in the rig (another torso,
        a cap), in the stuff the rest of them is made of. Take off what it stands in for with `bare`.
        `hours` is (from, to) on the clock: they're only about between those hours, and gone the rest
        of the day (to=6 with from=21 runs over midnight).
        `night` is where they are instead between two hours, in this same cell: ((x, z), (face x,
        face z), (from, to)), sat down there. The keeper's behind the counter by day and on the
        edge of the bed at the back by night."""
        body = self.cast()[kind]
        if face:
            yaw = math.degrees(math.atan2(-(face[0] - x), -(face[1] - z)))
        rec = {"kind": kind, "rig": body["rig"], "pos": [round(x, 3), round(y, 3), round(z, 3)],
               "yaw": round(yaw, 2), "clip": clip,
               "show": {node: self._wear(mat, skin) for node, mat in body["show"].items()
                        if not any(b in node for b in bare)}}
        if wear:
            cloth = next(iter(body["show"].values()))
            for node in wear:
                rec["show"][node] = self._wear(cloth, skin)
        if name:
            rec["name"] = name
        if at is not None:
            rec["at"] = at
        if scale != 1.0:
            rec["scale"] = scale
        if seated:
            rec["seated"] = True
        if beat:
            stops = []
            for b in beat:
                wait = None
                if not isinstance(b, str) and not isinstance(b[0], (int, float)):
                    b, wait = b
                if isinstance(b, str):
                    stop = {"to": b}
                else:
                    stop = {"to": [b[0], y, b[1]] if len(b) == 2 else [b[0], b[1], b[2]]}
                if wait is not None:
                    stop["wait"] = wait
                stops.append(stop)
            rec["beat"] = stops
        if linger is not None:
            rec["linger"] = linger
        if pace is not None:
            rec["pace"] = pace
        if hours is not None:
            rec["hours"] = [int(hours[0]), int(hours[1])]
        if night is not None:
            (nx, nz), (fx, fz), (n0, n1) = night
            rec["night"] = {"pos": [round(nx, 3), round(y, 3), round(nz, 3)],
                            "yaw": round(math.degrees(math.atan2(-(fx - nx), -(fz - nz))), 2),
                            "hours": [int(n0), int(n1)]}
        for key, value in (("who", who), ("job", job), ("call", call), ("only", only), ("teaches", teaches)):
            if value:
                rec[key] = value
        if foe:
            fight = dict(foe)
            looks = fight.pop("looks", None)
            cut = fight.pop("looks_scale", None)     # (x, y, z): a torch stick cut down to a cudgel
            if looks:
                fight["arm"] = [{"fbx": part["fbx"], "mesh": part["mesh"], "x": _scaled(part["x"], cut),
                                 "mats": [self._skin(m, None) for m in part["mats"]]}
                                for part in self.prefabs[looks]["parts"]]
            rec["foe"] = fight
        self.people.append(rec)
        return self

    def critter(self, body, x, y, z, yaw=0.0, call=None, scale=1.0, face=None, foe=None):
        """Something that isn't a person and isn't in the kit, built by the game out of plain shapes
        (game/rat.gd). `body` is which: "rat". It stands, faces and fights the way a person does --
        `foe=dict(kind="rat")` -- and nobody talks to it."""
        if face:
            yaw = math.degrees(math.atan2(-(face[0] - x), -(face[1] - z)))
        rec = {"kind": body, "body": body, "pos": [round(x, 3), round(y, 3), round(z, 3)], "yaw": round(yaw, 2)}
        if scale != 1.0:
            rec["scale"] = scale
        if call:
            rec["call"] = call
        if foe:
            rec["foe"] = dict(foe)
        self.people.append(rec)
        return self

    def _wear(self, mat, skin):
        mats = self._cast["materials"]
        base = mats.get(mat)
        if base is None:
            return mat
        # the hero pack's own material is a recolouring shader; until that is rebuilt its people wear
        # one of the pack's ready-coloured atlases
        if skin is None and "colors" in base:
            skin = "PolygonFantasyHero_Texture_01_A"
        if skin is None:
            self.materials.setdefault(mat, base)
            return mat
        if self._atlases is None:
            self._atlases = {}
            for d, _, files in os.walk(ART):
                for fn in files:
                    if fn.lower().endswith(".png"):
                        self._atlases.setdefault(fn[:-4], os.path.relpath(os.path.join(d, fn), ART).replace("\\", "/"))
        if skin not in self._atlases:
            raise KeyError("no atlas called %s under licensed/synty" % skin)
        key = "worn_" + skin
        if key not in self.materials:
            m = {k: v for k, v in base.items() if k not in ("colors", "masks")}
            m["name"], m["tex"], m["color"] = key, self._atlases[skin], [1, 1, 1, 1]
            self.materials[key] = m
        return key

    # ------------------------------------------------------------ out
    def write(self, out=None):
        out = out or os.path.join(GODOT, "licensed", "scenes", self.name + ".json")
        os.makedirs(os.path.dirname(out), exist_ok=True)
        doc = {"scene": self.name, "defaults": self.defaults, "placements": self.placements,
               "prims": self.prims, "materials": self.materials, "lights": self.lights,
               "cameras": self.cameras, "labels": self.labels, "places": self.places,
               "smokes": self.smokes, "people": self.people, "doors": self.doors, "clues": self.clues}
        if self.title:
            doc["where"], doc["title"], doc["sub"] = self.title
        if self.kind:
            doc["kind"] = self.kind
        if self.water:
            doc["water"] = self.water
        if self.edge:
            doc["bounds"] = self.edge
        if self.stashes:
            doc["stashes"] = self.stashes
        if self.rooms:
            doc["rooms"] = self.rooms
        if self.areas:
            doc["areas"] = self.areas
        if self.roofs:
            doc["roofs"] = self.roofs
        with open(out, "w", encoding="utf-8") as f:
            json.dump(doc, f)
        print("%s: %d pieces (%d meshes), %d blocks, %d lights, %d cameras, %d people -> %s" % (
            self.name, self.count, len(self.placements), len(self.prims), len(self.lights),
            len(self.cameras), len(self.people), out))
        return out
