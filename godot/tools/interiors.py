"""The ward's indoors, off a short list.

Most of the Docks' doors want a room behind them and none of them wants one drawn from nothing.
So there's a short list of what a Trojian building is on the inside, and a notable's cell picks
one, says who keeps it, what's in its boxes and which street door it goes back out of:

    shop        a counter across the room, stock on the walls, the keeper's cot behind it
    taphouse    a bar down one wall, casks behind, tables and forms, a hearth, a cot in the corner
    bunkhouse   hammocks down both walls, the keeper's desk by the door, a stove at the far end
    workshed    benches down the walls, a trestle in the middle, stock in a corner, a desk nook
                (work= is the colour of what it works in: deal by default, canvas, hemp)
    house       a hall with a hearth and a table, a press, a bed in the corner
    hut         one room, a fire on the floor, a pallet

    from interiors import Interior
    i = Interior("slop_chest", "shop", "The Slop-Chest", back=("tarwalk_gull", "slopchest.door"), seed=28)
    i.keeper("Chr_FantasyHero_Preset_12", name="Slops Neddry", who="neddry", job="trade", call="Slopseller")
    i.fill("till", "The till", ["bread"], coin=9, lock="plain")
    i.done()

Every room is laid the same way round: you come in through the north wall, x runs east, z runs
south into the room. `spots` are where the template stands people (post, bed, and hands by number)
and `boxes` are the things in it that open (till, chest, and so on, by kind) -- fill() puts a
stash on one. The keeper's at the post by day and sat on the bed by night, unless the cell says
they lodge somewhere else.

The sim walks a cell in 0.9 m squares from x 0 and z 0 (see cells/gull_rooms.py), so the side
walls stand across the middle of a row of squares and every gap a body goes through is a whole
square wide.
"""
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cellkit import Cell  # noqa: E402
from roomkit import Room  # noqa: E402

MID = 0.45                      # the door's in the middle of a square
SEAT = 0.46
SIT = 0.28                      # a sitter's knees are this far out past the edge they're sat on

OAK = (0.29, 0.195, 0.115)
OAK_D = (0.17, 0.115, 0.07)
OAK_L = (0.43, 0.295, 0.165)
BOARD = (0.335, 0.245, 0.155)
DEAL = (0.47, 0.36, 0.23)       # new-sawn softwood: a shed's walls, a bench top
TAR = (0.12, 0.10, 0.09)
PLASTER = (0.71, 0.67, 0.57)
DAUB = (0.52, 0.44, 0.33)
DIRT = (0.27, 0.22, 0.17)
LINEN = (0.80, 0.77, 0.69)
SACKING = (0.55, 0.47, 0.33)
WOOL = (0.36, 0.17, 0.12)
WOOL_B = (0.20, 0.24, 0.30)
STRAW = (0.66, 0.56, 0.30)
SOOT = (0.07, 0.065, 0.06)
EMBER = (1.0, 0.42, 0.12)

#        half-wide, deep, tall, walls,  floor
KINDS = {
    "shop": (2.7, 6.75, 2.8, "plaster", "boards"),
    "taphouse": (3.6, 9.45, 3.0, "plaster", "boards"),
    "bunkhouse": (2.7, 10.35, 2.8, "boards", "boards"),
    "workshed": (4.5, 11.25, 3.6, "boards", "dirt"),
    "house": (3.6, 7.65, 2.9, "plaster", "boards"),
    "hut": (1.8, 4.05, 2.2, "daub", "dirt"),
}


HERO = "Chr_FantasyHero_Preset_%d"
CLOTH = "PolygonFantasyHero_Texture_%s"       # the pack's colourways: 01, and 01..04 with _A _B _C


def plain(sex="m", cloth="04_A", hair=0, beard=0):
    """Dress one of the pack's heroes as somebody who keeps a shop: the iron off, a shirt and slops
    on, in one of the pack's colourways. Nearly every preset comes armoured, so this is how a ward's
    worth of ordinary people get cast -- the preset is only the face. `hair` and `beard` are the
    pack's own numbers, for a head that came under a helm (or wants different): pass them and the
    preset's own come off. Use it as c.person(HERO % 13, ..., **plain("m", "02_B"))."""
    s = "Male" if sex == "m" else "Female"
    bare = ["Attach", "Torso", "Leg", "Hips_", "ArmLower", "ArmUpper", "Hand", "HeadCoverings"]
    wear = ["Chr_Torso_%s_21" % s, "Chr_Hips_%s_11" % s, "Chr_LegLeft_%s_11" % s, "Chr_LegRight_%s_11" % s,
            "Chr_ArmUpperLeft_%s_04" % s, "Chr_ArmUpperRight_%s_04" % s, "Chr_ArmLowerLeft_%s_04" % s,
            "Chr_ArmLowerRight_%s_04" % s, "Chr_HandLeft_%s_01" % s, "Chr_HandRight_%s_01" % s]
    if hair:
        bare.append("Chr_Hair_")
        wear.append("Chr_Hair_%02d" % hair)
    if beard:
        bare.append("FacialHair")
        wear.append("Chr_FacialHair_Male_%02d" % beard)
    return {"skin": CLOTH % cloth, "bare": tuple(bare), "wear": tuple(wear)}


class Interior:
    def __init__(self, key, kind, title, back, seed=1, door="The street door", where="The Docks of Granadad",
                 sub="", work=None, beds=True, slung=(3.15, 4.95, 6.75, 8.55), deep=None):
        if kind not in KINDS:
            raise ValueError("no interior called %s: %s" % (kind, ", ".join(sorted(KINDS))))
        self.key, self.kind, self.title = key, kind, title
        self.c = c = Cell(key)
        hw, self.D, self.H, self.walls, self.floor = KINDS[kind]
        if deep:                                                    # the same room, longer: what the kind lays out stays
            self.D = max(self.D, deep)                              # where it is at the front, the back wall's things go
                                                                    # back with the wall, and the floor between is the cell's
        self.L, self.R = MID - hw, MID + hw
        self.r = Room(c, self.H, seed=seed)
        self.rng = random.Random(seed)
        self.spots, self.boxes, self.hands = {}, {}, []
        self.work = work or DEAL                                    # what a shed works in: deal, canvas, hemp
        self.beds = beds                                            # False: nobody sleeps here (a store's keeper lodges out)
        self.slung = slung                                          # a bunkhouse's hammock rows; fewer leaves floor for something else
        self._shell()
        wide = 2.2 if kind == "workshed" else 1.1
        self.r.leaf(MID, 0.0, wide=wide, tall=2.2 if kind != "hut" else 1.9)
        c.door("door", MID, 0.0, 0.0, 0, to=back[0], at=back[1], label=door, wide=wide, tall=2.2)   # the way through; the leaf's its own height
        c.place("door", MID, 0.0, 0.9, "spawn", yaw=180)
        getattr(self, "_" + kind)()
        c.area(title, self.L, 0.0, self.R, self.D)
        c.title = (where, title, sub)
        c.kind = kind
        c.defaults = {"mood": "room"}

    # ------------------------------------------------------------ the shell
    def _shell(self):
        c, r, rng = self.c, self.r, self.rng
        L, R, D, H = self.L, self.R, self.D, self.H
        c.box(L - 0.3, -0.5, -0.3, R + 0.3, -0.03, D + 0.3, OAK_D if self.floor == "boards" else DIRT)
        if self.floor == "boards":
            x = L
            while x < R - 0.01:
                z = -rng.uniform(0.0, 2.0)
                while z < D:
                    z1 = z + rng.uniform(2.2, 3.8)
                    c.box(x + 0.007, -0.2, max(z, 0.0) + 0.006, min(x + 0.28, R) - 0.007, 0.0, min(z1, D) - 0.006,
                          r.tone(BOARD, 0.03))
                    z = z1
                x += 0.28
        else:                                                   # trodden earth, a few shades of it
            x = L
            while x < R - 0.01:
                z = 0.0
                while z < D - 0.01:
                    c.box(x, -0.2, z, min(x + 1.35, R), 0.0, min(z + 1.35, D), r.tone(DIRT, 0.025))
                    z += 1.35
                x += 1.35

        def wall(x0, z0, x1, z1):
            if self.walls == "plaster":                         # oak to the elbow, plaster over it
                c.box(x0, 0.0, z0, x1, 0.95, z1, OAK)
                c.box(x0, 0.95, z0, x1, H, z1, PLASTER)
            else:
                c.box(x0, 0.0, z0, x1, H, z1, DEAL if self.walls == "boards" else DAUB)

        wall(L - 0.3, -0.3, R + 0.3, 0.0)
        wall(L - 0.3, 0.0, L, D)
        wall(R, 0.0, R + 0.3, D)
        wall(L - 0.3, D, R + 0.3, D + 0.3)
        if self.walls == "boards":                              # the laps between the boards, and a rail
            for z in _steps(0.3, D, 0.3):
                c.box(L, 0.0, z - 0.008, L + 0.012, H, z + 0.008, OAK_D)
                c.box(R - 0.012, 0.0, z - 0.008, R, H, z + 0.008, OAK_D)
            for x in _steps(L + 0.3, R, 0.3):
                c.box(x - 0.008, 0.0, D - 0.012, x + 0.008, H, D, OAK_D)
                if abs(x - MID) > 1.3:
                    c.box(x - 0.008, 0.0, 0.0, x + 0.008, H, 0.012, OAK_D)
            for y in (1.1, H - 0.5):
                c.box(L, y, 0.0, L + 0.05, y + 0.1, D, OAK)
                c.box(R - 0.05, y, 0.0, R, y + 0.1, D, OAK)
        elif self.walls == "daub":                              # the stakes the daub's thrown on
            for z in _steps(0.5, D, 0.9):
                c.box(L, 0.0, z - 0.04, L + 0.04, H, z + 0.04, OAK_D)
                c.box(R - 0.04, 0.0, z - 0.04, R, H, z + 0.04, OAK_D)
        c.box(L - 0.3, H, -0.3, R + 0.3, H + 0.25, D + 0.3, OAK_D)
        for z in _steps(0.4, D, 0.9):
            c.box(L, H - 0.16, z - 0.06, R, H, z + 0.06, OAK_D)

    # ------------------------------------------------------------ furniture
    def _bed(self, x0, z0, long="z", blanket=WOOL):
        """A cot 0.9 by 1.9 with its corner at (x0, z0). Returns the box you'd sit on the side of."""
        c = self.c
        x1, z1 = (x0 + 0.9, z0 + 1.9) if long == "z" else (x0 + 1.9, z0 + 0.9)
        c.box(x0, 0.0, z0, x1, 0.32, z1, OAK_D)
        c.box(x0 + 0.04, 0.32, z0 + 0.04, x1 - 0.04, SEAT, z1 - 0.04, LINEN)
        if long == "z":
            c.box(x0 + 0.04, SEAT, z0 + 0.5, x1 - 0.04, SEAT + 0.05, z1 - 0.04, blanket)
            c.box(x0 + 0.12, SEAT, z0 + 0.08, x1 - 0.12, SEAT + 0.11, z0 + 0.4, LINEN)
        else:
            c.box(x0 + 0.5, SEAT, z0 + 0.04, x1 - 0.04, SEAT + 0.05, z1 - 0.04, blanket)
            c.box(x0 + 0.08, SEAT, z0 + 0.12, x0 + 0.4, SEAT + 0.11, z1 - 0.12, LINEN)
        return x0, z0, x1, z1

    def _chest(self, name, x, z, long="x", wide=0.7):
        """An iron-strapped box on the floor with its middle at (x, z): something fill() can stock."""
        c, r = self.c, self.r
        hx, hz = (wide / 2, 0.22) if long == "x" else (0.22, wide / 2)
        c.box(x - hx, 0.0, z - hz, x + hx, 0.38, z + hz, OAK)
        c.box(x - hx - 0.01, 0.38, z - hz - 0.01, x + hx + 0.01, 0.43, z + hz + 0.01, OAK_D)
        for s in (-0.6, 0.6):
            if long == "x":
                c.box(x + s * hx - 0.025, 0.0, z - hz - 0.012, x + s * hx + 0.025, 0.44, z + hz + 0.012, r.IRON, metal=True)
            else:
                c.box(x - hx - 0.012, 0.0, z + s * hz - 0.025, x + hx + 0.012, 0.44, z + s * hz + 0.025, r.IRON, metal=True)
        self.boxes[name] = (x, 0.0, z, (2 * hx + 0.06, 0.46, 2 * hz + 0.06))

    def _cashbox(self, name, x, y, z):
        """A small iron-bound box stood on something at height y."""
        c, r = self.c, self.r
        c.box(x - 0.17, y, z - 0.11, x + 0.17, y + 0.16, z + 0.11, OAK_D)
        c.box(x - 0.18, y + 0.16, z - 0.12, x + 0.18, y + 0.19, z + 0.12, r.IRON, metal=True)
        c.box(x - 0.03, y + 0.06, z - 0.125, x + 0.03, y + 0.13, z + 0.125, r.IRON, metal=True)
        self.boxes[name] = (x, y, z, (0.42, 0.24, 0.3))

    def _table(self, x, z, long=1.9, along="z", forms=True):
        c = self.c
        hx, hz = (0.4, long / 2) if along == "z" else (long / 2, 0.4)
        c.box(x - hx, 0.7, z - hz, x + hx, 0.76, z + hz, OAK_L)
        for sx in (-1, 1):
            for sz in (-1, 1):
                c.box(x + sx * (hx - 0.1) - 0.04, 0.0, z + sz * (hz - 0.1) - 0.04, x + sx * (hx - 0.1) + 0.04, 0.7,
                      z + sz * (hz - 0.1) + 0.04, OAK_D)
        if forms:
            for s in (-1, 1):
                fx, fz = (x + s * 0.78, z) if along == "z" else (x, z + s * 0.78)
                self._form(fx, fz, long - 0.2, along)

    def _form(self, x, z, long, along="z"):
        c = self.c
        hx, hz = (0.16, long / 2) if along == "z" else (long / 2, 0.16)
        c.box(x - hx, SEAT - 0.06, z - hz, x + hx, SEAT, z + hz, OAK_L)
        for s in (-1, 1):
            if along == "z":
                c.box(x - 0.13, 0.0, z + s * (hz - 0.2) - 0.04, x + 0.13, SEAT - 0.06, z + s * (hz - 0.2) + 0.04, OAK_D)
            else:
                c.box(x + s * (hx - 0.2) - 0.04, 0.0, z - 0.13, x + s * (hx - 0.2) + 0.04, SEAT - 0.06, z + 0.13, OAK_D)

    def _shelves(self, x0, x1, z, tiers=4, into=-1, goods=True):
        """Shelves on a wall that runs east-west at z; `into` is which way the room is."""
        c, rng, top = self.c, self.rng, min(self.H - 0.5, 2.2)
        zb, zf = (z, z + 0.3 * into) if into > 0 else (z + 0.3 * into, z)
        for i in range(tiers):
            y = 0.35 + i * (top - 0.35) / max(1, tiers - 1)
            c.box(x0, y, zb, x1, y + 0.04, zf, OAK)
            if goods:
                x = x0 + 0.1
                while x < x1 - 0.3:
                    w = rng.uniform(0.16, 0.34)
                    if rng.random() < 0.72:
                        c.box(x, y + 0.04, zb + 0.05, x + w, y + 0.04 + rng.uniform(0.1, 0.24), zf - 0.05,
                              self.r.tone(rng.choice((SACKING, LINEN, WOOL_B, OAK_L, TAR, WOOL)), 0.04))
                    x += w + rng.uniform(0.04, 0.2)
        for x in (x0, x1 - 0.05):
            c.box(x, 0.0, zb, x + 0.05, top + 0.1, zf, OAK_D)

    def _hearth(self, z, side=-1, wide=1.5):
        """A stone hearth on the west (-1) or east wall, its middle at z, with a fire in it."""
        c, r = self.c, self.r
        x0 = self.L if side < 0 else self.R - 0.55
        c.box(x0, 0.0, z - wide / 2 - 0.25, x0 + 0.55, 1.25, z - wide / 2, r.STONE_D)
        c.box(x0, 0.0, z + wide / 2, x0 + 0.55, 1.25, z + wide / 2 + 0.25, r.STONE_D)
        c.box(x0, 1.25, z - wide / 2 - 0.3, x0 + 0.62, 1.45, z + wide / 2 + 0.3, r.STONE)
        c.box(x0, 1.45, z - wide / 2 - 0.1, x0 + 0.5, self.H, z + wide / 2 + 0.1, r.STONE_D)
        c.box(x0, 0.0, z - wide / 2, x0 + 0.1, 1.25, z + wide / 2, SOOT)
        fx = x0 + 0.3
        c.box(fx - 0.2, 0.0, z - 0.4, fx + 0.2, 0.08, z + 0.4, SOOT)
        for i in range(3):
            c.box(fx - 0.12, 0.08, z - 0.3 + i * 0.22, fx + 0.12, 0.2, z - 0.14 + i * 0.22, EMBER, glow=3.0)
        c.lamp(fx + side * -0.5, 0.6, z, color=(1.0, 0.55, 0.25), energy=2.2, reach=7.0, shadow=True)

    def _bracket(self, x, z, side, lit=True, energy=1.2):
        """A candle on a bracket on the west (-1) or east wall."""
        c = self.c
        x0, x1 = (x, x + 0.2) if side < 0 else (x - 0.2, x)
        c.box(x0, 1.5, z - 0.12, x1, 1.54, z + 0.12, OAK)
        self.r.candle((x0 + x1) / 2, 1.54, z, lit=lit, energy=energy, reach=5.0)

    def _goods(self, x, z, n=3):
        """A corner's worth of casks, crates and sacks about (x, z)."""
        c, rng = self.c, self.rng
        kinds = ("SM_Prop_Barrel_01", "SM_Gen_Prop_Crate_03", "SM_Gen_Prop_Sack_02")
        for i in range(n):
            c.put(kinds[i % 3], x + (i % 2) * 0.85, 0.0, z + (i // 2) * 0.9, yaw=rng.uniform(-20, 20))

    def _spot(self, name, x, z, face):
        self.spots[name] = (x, z, face)

    def _hand(self, x, z, face, seated=False):
        self.hands.append((x, z, face, seated))

    # ------------------------------------------------------------ the six
    def _shop(self):
        c, r, L, R, D = self.c, self.r, self.L, self.R, self.D
        CZ = 3.6                                                     # the counter, with a square's gap at its east end
        c.box(L, 0.0, CZ, 1.8, 0.92, CZ + 0.5, OAK)
        c.box(L, 0.92, CZ - 0.06, 1.8 + 0.04, 0.98, CZ + 0.56, OAK_L)
        for x in _steps(L + 0.45, 1.8, 0.45):
            c.box(x - 0.01, 0.0, CZ - 0.012, x + 0.01, 0.92, CZ, OAK_D)
        self._cashbox("till", L + 0.6, 0.98, CZ + 0.25)
        r.candle(1.2, 0.98, CZ + 0.25)
        self._shelves(MID - 0.9, R, D, into=-1)                      # behind the keeper, to the joists
        self._shelves(L, MID - 1.3, 0.0, tiers=3, into=1)            # and what's out for the handling
        c.box(R - 0.5, 0.0, 0.5, R, 0.6, 2.9, OAK)                   # a bin down the east wall
        c.box(R - 0.52, 0.6, 0.48, R, 0.64, 2.92, OAK_L)
        self._goods(R - 1.7, 0.6, 2)
        r.window(2.0, L, "z", sill=1.2, wide=0.9, tall=1.0, into=1, energy=1.4, reach=5.5)
        bx0, bz0, bx1, bz1 = self._bed(L + 0.05, D - 1.95)           # the cot, behind the counter
        self._chest("chest", L + 1.5, D - 0.35)
        self._bracket(R, CZ + 1.4, 1)
        self._spot("post", MID - 0.4, CZ + 1.1, (MID - 0.4, 0.0))
        self._spot("bed", bx1 + SIT, (bz0 + bz1) / 2, (R, (bz0 + bz1) / 2))
        self._hand(R - 1.0, CZ + 1.2, (R - 1.0, D))
        self._hand(R - 1.0, 1.7, (R, 1.7))                           # and one out front, at the bin
        c.camera("the shop", [MID + 0.6, 1.66, 0.9], [MID - 0.6, 1.0, D], 74)
        c.camera("behind the counter", [R - 0.5, 1.66, D - 0.6], [L + 0.5, 0.6, CZ], 74)

    def _taphouse(self):
        c, r, L, R, D = self.c, self.r, self.L, self.R, self.D
        BX = L + 1.5                                                 # the bar, down the west wall
        c.box(BX, 0.0, 2.7, BX + 0.5, 1.02, 7.2, OAK)
        c.box(BX - 0.06, 1.02, 2.64, BX + 0.56, 1.08, 7.26, OAK_L)
        for z in _steps(3.15, 7.2, 0.45):
            c.box(BX + 0.5, 0.0, z - 0.01, BX + 0.512, 1.02, z + 0.01, OAK_D)
        for i, z in enumerate((3.3, 4.3, 5.3, 6.3)):                 # what's on tap behind it
            c.put("SM_Prop_Barrel_01", L + 0.5, 0.0, z, yaw=i * 37)
        self._cashbox("cashbox", BX + 0.25, 1.08, 3.1)
        r.candle(BX + 0.25, 1.08, 5.0)
        r.candle(BX + 0.25, 1.08, 6.8)
        self._chest("cellar", L + 0.45, 1.6, long="z")
        for z in (2.6, 5.6):                                         # two tables east of the walk
            self._table(R - 1.5, z, long=1.9)
            r.candle(R - 1.5, 0.76, z, energy=0.8)
        self._hearth(D - 2.2, side=1)
        self._form(R - 1.6, D - 2.2, 1.5)
        bx0, bz0, bx1, bz1 = self._bed(L + 0.05, D - 0.95, long="x")  # the keeper's cot, back of the bar
        c.box(L, 0.0, 7.75, BX + 0.5, 1.9, 7.8, OAK_D)               # and a board to sleep behind
        r.window(1.5, R, "z", sill=1.2, wide=1.0, tall=1.1, into=-1, energy=1.4, reach=6.0)
        r.lantern(MID + 0.4, 2.75, 4.5, energy=1.8, reach=7.0)
        self._spot("post", L + 0.95, 4.8, (R, 4.8))
        self._spot("bed", (bx0 + bx1) / 2, bz0 - SIT, ((bx0 + bx1) / 2, 0.0))
        self._hand(BX + 1.2, 3.6, (BX, 3.6))
        self._hand(R - 1.5 - 0.78, 2.6, (R - 1.5, 2.6), True)
        self._hand(R - 1.5 + 0.78, 5.6, (R - 1.5, 5.6), True)
        self._hand(R - 1.5 - 0.78, 5.9, (R - 1.5, 5.9), True)
        c.camera("the room", [MID, 1.66, 0.9], [MID - 0.4, 1.0, D], 78)
        c.camera("the bar", [R - 0.8, 1.66, 4.2], [L, 0.9, 5.2], 74)

    def _bunkhouse(self):
        c, r, L, R, D = self.c, self.r, self.L, self.R, self.D
        c.box(R - 1.3, 0.72, 0.7, R - 0.05, 0.78, 1.4, OAK_L)        # the keeper's desk, by the door
        c.box(R - 1.3, 0.0, 0.7, R - 1.24, 0.72, 1.4, OAK_D)
        c.box(R - 0.11, 0.0, 0.7, R - 0.05, 0.72, 1.4, OAK_D)
        self._cashbox("lockbox", R - 0.4, 0.78, 1.05)
        r.candle(R - 1.0, 0.78, 1.05)
        for z in self.slung:                                         # hammocks, a row down each wall
            for side in (-1, 1):
                self._hammock(z, side)
        SX, SZ = MID, D - 0.5                                        # the stove at the far end
        c.box(SX - 0.3, 0.0, SZ - 0.3, SX + 0.3, 0.8, SZ + 0.25, SOOT, metal=True)
        c.box(SX - 0.12, 0.25, SZ - 0.31, SX + 0.12, 0.5, SZ - 0.29, EMBER, glow=3.0)
        c.box(SX - 0.07, 0.8, SZ - 0.07, SX + 0.07, self.H, SZ + 0.07, SOOT, metal=True)
        c.lamp(SX, 0.5, SZ - 0.8, color=(1.0, 0.5, 0.22), energy=1.6, reach=6.0)
        self._chest("seachest", L + 0.45, D - 0.4)
        bx0, bz0, bx1, bz1 = self._bed(R - 0.95, 1.7)                # the keeper sleeps by his door
        r.window(2.3, L, "z", sill=1.3, wide=0.8, tall=0.9, into=1, energy=1.2, reach=5.0)
        self._bracket(L, 5.85, -1, energy=1.0)
        self._bracket(R, 7.65, 1, energy=1.0)
        self._spot("post", R - 1.7, 1.05, (MID, 0.0))
        self._spot("bed", bx0 - SIT, (bz0 + bz1) / 2, (L, (bz0 + bz1) / 2))
        self._hand(MID, 5.0, (MID, 0.0))
        self._hand(MID + 0.2, 7.9, (MID, D))
        c.camera("down the room", [MID, 1.66, 0.9], [MID, 0.9, D], 78)
        c.camera("the desk", [L + 0.6, 1.66, 2.8], [R, 0.8, 1.0], 72)

    def _hammock(self, z, side):
        """Canvas slung between two rings on a side wall, sagging."""
        c, r = self.c, self.r
        x0, x1 = (self.L + 0.05, self.L + 1.95) if side < 0 else (self.R - 1.95, self.R - 0.05)
        col = r.tone(SACKING, 0.05)
        c.box(x0, 0.95, z - 0.32, x0 + 0.5, 0.99, z + 0.32, col, roll=-24)
        c.box(x0 + 0.42, 0.74, z - 0.36, x1 - 0.42, 0.78, z + 0.36, col)
        c.box(x1 - 0.5, 0.95, z - 0.32, x1, 0.99, z + 0.32, col, roll=24)
        for x in (x0, x1 - 0.03):
            c.box(x, 1.05, z - 0.03, x + 0.03, 1.2, z + 0.03, r.IRON, metal=True)
        if self.rng.random() < 0.6:                                  # somebody's blanket left in it
            c.box(x0 + 0.6, 0.78, z - 0.25, x0 + 1.3, 0.84, z + 0.25, r.tone(self.rng.choice((WOOL, WOOL_B)), 0.05))

    def _workshed(self):
        c, r, L, R, D = self.c, self.r, self.L, self.R, self.D
        for side in (-1, 1):                                         # a bench down each wall
            x0 = L if side < 0 else R - 0.75
            c.box(x0, 0.82, 2.25, x0 + 0.75, 0.9, 8.1, DEAL)
            for z in (2.35, 5.1, 7.9):
                c.box(x0 + 0.08, 0.0, z, x0 + 0.67, 0.82, z + 0.1, OAK_D)
            c.box(x0 + 0.05, 0.3, 2.3, x0 + 0.7, 0.34, 8.05, OAK)
            for z in _steps(2.7, 8.0, 1.3):                          # what's on it
                c.box(x0 + 0.2, 0.9, z, x0 + 0.5, 0.9 + self.rng.uniform(0.05, 0.16), z + self.rng.uniform(0.25, 0.6),
                      r.tone(self.rng.choice((OAK_L, self.work, r.IRON)), 0.05))
        for z in (4.2, 6.0):                                         # the trestles, and the piece on them
            c.box(MID - 0.7, 0.0, z - 0.05, MID - 0.62, 0.7, z + 0.05, OAK_D)
            c.box(MID + 0.62, 0.0, z - 0.05, MID + 0.7, 0.7, z + 0.05, OAK_D)
            c.box(MID - 0.8, 0.7, z - 0.06, MID + 0.8, 0.78, z + 0.06, OAK)
        c.box(MID - 0.5, 0.78, 3.6, MID + 0.5, 0.98 if self.work == DEAL else 0.82, 6.6, r.tone(self.work, 0.04))
        self._goods(R - 2.0, 0.6, 5)                                 # stock, by the big door
        for i in range(4):                                           # and sawn stuff stood in the other corner
            c.box(L + 0.15 + i * 0.2, 0.0, 0.25, L + 0.3 + i * 0.2, 2.4 + (i % 2) * 0.4, 0.33, r.tone(DEAL, 0.05), roll=4)
        c.box(R - 1.5, 0.72, D - 0.75, R - 0.05, 0.78, D - 0.05, OAK_L)   # the desk nook
        c.box(R - 1.5, 0.0, D - 0.75, R - 1.44, 0.72, D - 0.05, OAK_D)
        r.candle(R - 0.4, 0.78, D - 0.4)
        self._chest("strongbox", R - 2.1, D - 0.35)
        self._chest("toolchest", L + 1.25, 8.7, long="z")
        if self.beds:
            b0 = self._bed(L + 0.05, D - 1.95)                       # a bunk or two at the back
            self._bed(L + 1.9, D - 1.95, blanket=WOOL_B)
        else:
            self._shelves(L, L + 3.0, D, tiers=4, into=-1)           # or racking, where nobody sleeps
        r.window(3.5, L, "z", sill=1.5, wide=1.2, tall=1.3, into=1, energy=2.0, reach=8.0)
        r.window(6.5, R, "z", sill=1.5, wide=1.2, tall=1.3, into=-1, energy=2.0, reach=8.0)
        r.lantern(MID, 3.3, 8.6, energy=2.0, reach=8.0)
        self._spot("post", MID + 1.4, 5.1, (MID, 5.1))
        if self.beds:
            self._spot("bed", b0[2] + SIT, (b0[1] + b0[3]) / 2, (R, (b0[1] + b0[3]) / 2))
        self._hand(L + 1.2, 3.4, (L, 3.4))
        self._hand(R - 1.2, 4.6, (R, 4.6))
        self._hand(L + 1.2, 6.6, (L, 6.6))
        self._hand(R - 1.2, 7.2, (R, 7.2))
        c.camera("the shed", [MID + 1.6, 1.66, 0.9], [MID - 1.0, 0.9, D], 80)
        c.camera("the desk", [MID - 1.5, 1.66, 7.6], [R, 0.7, D], 72)

    def _house(self):
        c, r, L, R, D = self.c, self.r, self.L, self.R, self.D
        self._hearth(3.4, side=-1)
        self._table(MID + 0.5, 3.4, long=2.0)
        r.candle(MID + 0.5, 0.76, 3.0)
        c.box(L + 0.05, 0.0, 5.4, L + 0.5, SEAT, 7.0, OAK)            # a settle by the fire
        c.box(L, SEAT, 5.4, L + 0.06, 1.5, 7.0, OAK)
        PX = R - 0.55                                                # the press, on the east wall
        c.box(PX, 0.0, 1.0, R, 1.95, 2.3, OAK)
        c.box(PX - 0.02, 1.95, 0.96, R, 2.02, 2.34, OAK_D)
        c.box(PX - 0.012, 0.1, 1.64, PX, 1.85, 1.66, OAK_D)
        c.box(PX - 0.03, 0.95, 1.55, PX, 1.05, 1.6, r.IRON, metal=True)
        self.boxes["press"] = (PX + 0.2, 0.0, 1.65, (0.7, 1.95, 1.3))
        bx0, bz0, bx1, bz1 = self._bed(R - 0.95, D - 1.95)           # the bed, and a curtain's pole over it
        c.box(R - 1.05, 2.0, D - 2.05, R, 2.04, D - 2.01, OAK_D)
        c.box(R - 1.05, 0.9, D - 2.04, R - 0.7, 2.0, D - 2.02, WOOL_B)
        self._chest("coffer", R - 1.55, D - 0.35)
        self._shelves(L + 0.3, MID - 0.9, D, tiers=3, into=-1)
        r.window(5.0, R, "z", sill=1.2, wide=1.0, tall=1.1, into=-1, energy=1.6, reach=6.5)
        self._spot("post", MID - 0.6, 2.4, (MID, 0.0))
        self._spot("bed", bx0 - SIT, (bz0 + bz1) / 2, (L, (bz0 + bz1) / 2))
        self._hand(MID + 0.5 - 0.78, 3.7, (MID + 0.5, 3.7), True)
        self._hand(MID + 0.5 + 0.78, 3.1, (MID + 0.5, 3.1), True)
        self._hand(MID + 0.5 + 0.78, 4.0, (MID + 0.5, 4.0), True)
        self._hand(L + 0.5 + SIT, 6.2, (R, 6.2), True)
        c.camera("the hall", [MID + 0.3, 1.66, 0.9], [MID - 0.8, 0.9, D], 78)
        c.camera("the bed", [L + 1.0, 1.66, 4.6], [R, 0.5, D - 0.6], 72)

    def _hut(self):
        c, r, L, R, D = self.c, self.r, self.L, self.R, self.D
        FX, FZ = L + 0.8, 2.3                                        # the fire, on the floor by one wall, in a ring of stones
        for i, (dx, dz) in enumerate(((-0.3, 0), (0.3, 0), (0, -0.3), (0, 0.3), (-0.22, -0.22), (0.22, 0.22),
                                      (-0.22, 0.22), (0.22, -0.22))):
            c.box(FX + dx - 0.09, 0.0, FZ + dz - 0.09, FX + dx + 0.09, 0.1 + (i % 3) * 0.02, FZ + dz + 0.09,
                  r.tone(r.STONE_D, 0.05))
        c.box(FX - 0.14, 0.0, FZ - 0.14, FX + 0.14, 0.07, FZ + 0.14, EMBER, glow=3.0)
        c.box(FX - 0.15, 0.3, FZ - 0.15, FX + 0.15, 0.52, FZ + 0.15, SOOT, metal=True)         # the pot, on its hook
        c.box(FX - 0.01, 0.52, FZ - 0.01, FX + 0.01, self.H, FZ + 0.01, r.IRON)
        c.lamp(FX + 0.4, 0.6, FZ, color=(1.0, 0.6, 0.32), energy=2.0, reach=5.5)
        r.window(2.3, R, "z", sill=1.25, wide=0.5, tall=0.4, into=-1, energy=0.8, reach=3.5)    # a slot of daylight
        c.box(R - 0.9, 0.0, D - 1.9, R - 0.05, 0.14, D - 0.05, STRAW)                           # a pallet
        c.box(R - 0.87, 0.14, D - 1.3, R - 0.08, 0.19, D - 0.08, r.tone(WOOL_B, 0.05))
        c.box(L + 0.14, 0.0, D - 0.5, L + 0.5, 0.42, D - 0.14, r.tone((0.45, 0.30, 0.20), 0.04))  # a crock
        c.box(L + 0.12, 0.42, D - 0.52, L + 0.52, 0.45, D - 0.12, OAK_D)
        self.boxes["crock"] = (L + 0.32, 0.0, D - 0.32, (0.46, 0.48, 0.46))
        c.box(R - 0.5, 0.0, 1.45, R - 0.15, 0.4, 1.8, OAK_L)                                    # a stool
        c.put("SM_Gen_Prop_Sack_02", L + 0.5, 0.0, 0.6, yaw=30)
        self._spot("post", R - 0.8, 2.75, (L, 2.3))                  # he stands the far side of his fire from the door
        self._spot("bed", R - 0.9 - SIT, D - 1.0, (R, D - 1.0))
        c.camera("the hut", [MID, 1.5, 0.7], [MID, 0.5, D], 84)

    # ------------------------------------------------------------ who, and what's in the boxes
    def keeper(self, model, name, who, job, call, abed=(21, 6), lodges_out=False, hours=None, **more):
        """Whoever keeps it: at the post, and sat on the bed between the `abed` hours. `lodges_out`
        is somebody who walks in of a morning: they're only here for `hours`."""
        px, pz, face = self.spots["post"]
        if not lodges_out and "bed" not in self.spots:
            raise ValueError("%s has no bed: its keeper lodges out" % self.key)
        if lodges_out:
            self.c.person(model, px, 0, pz, face=face, clip="stand", name=name, who=who, job=job, call=call,
                          hours=hours or (6, 20), **more)
        else:
            bx, bz, bface = self.spots["bed"]
            self.c.person(model, px, 0, pz, face=face, clip="stand", name=name, who=who, job=job, call=call,
                          hours=hours, night=((bx, bz), bface, abed), **more)
        return self

    def hand(self, model, call, job="serf", hours=(6, 20), **more):
        """One of the hired hands, at the next place the room has for one."""
        if not self.hands:
            raise ValueError("%s has nowhere left to stand a hand" % self.key)
        x, z, face, seated = self.hands.pop(0)
        self.c.person(model, x, 0, z, face=face, clip="sit" if seated else "stand", seated=seated, job=job, call=call,
                      hours=hours, **more)
        return self

    def fill(self, box, label, items=(), coin=0, lock=""):
        """Stock one of the room's boxes: what the prompt calls it, what's in it, how it's locked."""
        if box not in self.boxes:
            raise ValueError("a %s has no %s: %s" % (self.kind, box, ", ".join(sorted(self.boxes))))
        x, y, z, size = self.boxes[box]
        self.c.stash(box, label, x, y, z, size=size, items=items, coin=coin, lock=lock, room=self.key)
        return self

    def done(self):
        return self.c.write()


def _steps(a, b, step):
    out = []
    while a < b - 0.01:
        out.append(a)
        a += step
    return out


if __name__ == "__main__":
    # one of each, nobody in them, to look at:  --scene=res://licensed/scenes/_interior_shop.json --shots=...
    for kind in sorted(KINDS):
        Interior("_interior_" + kind, kind, "A " + kind, back=("tarwalk_gull", "loft.door"), seed=3).done()
