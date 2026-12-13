"""What a Granadad street is built from: houses stacked the way the kit's own town stacks them, terraces
of them, paving, timber piers, cargo heaps, lamp posts.

A cell makes one Town around its Cell and its dice and builds with it:

    c = Cell("somewhere")
    t = Town(c, random.Random(7), quay_z=-12.0)
    t.row(-30, 30, 0.6, "n", 0, WORK, [TERRA, SLATE])

Everything here draws from the dice it was handed, in a fixed order, so a cell builds the same every time.
"""
import math

F = "SM_Bld_House_"
SPAN = {"jetty": (6.86, 5.43), "rock": (6.86, 5.43), "beams": (5.83, 4.62), "room": (6.38, 5.04)}
COBBLE = ["SM_Env_Path_Cobble_01", "SM_Env_Path_Cobble_02"]
FLAGS = ["SM_Env_Path_Stone_01", "SM_Env_Path_Stone_02", "SM_Env_Path_Stone_03"]
BOLLARD = "SM_Prop_Camp_Wood_Pole_02"
CASKS = ["SM_Gen_Prop_Barrel_Wood_01", "SM_Gen_Prop_Barrel_Wood_02", "SM_Gen_Prop_Barrel_Wood_03",
         "SM_Prop_Barrel_01", "SM_Prop_Barrel_02", "SM_Prop_Barrel_Small_01"]
CRATES = ["SM_Gen_Prop_Crate_02", "SM_Gen_Prop_Crate_03", "SM_Prop_Crate_01", "PolygonKnights/SM_Prop_Crate_01"]
SACKS = ["SM_Gen_Prop_Sack_01", "SM_Gen_Prop_Sack_02", "SM_Gen_Prop_Sack_Stack_01", "SM_Gen_Prop_Sack_Stack_02",
         "SM_Gen_Prop_Sack_04"]
TIMBER = (0.27, 0.19, 0.12)


def face(side, front="x"):
    """The yaw that turns a stack's front to a compass side."""
    base = {"n": 90, "e": 0, "s": 270, "w": 180}[side]
    return base if front == "x" else base + 90


class Frame:
    """A local frame: pieces are placed in its coordinates so a whole house can be turned or scaled."""

    def __init__(self, town, x, y, z, yaw=0.0, s=1.0, skin=None):
        self.town = town
        self.x, self.y, self.z, self.yaw, self.s, self.skin = x, y, z, yaw, s, skin

    def at(self, lx, ly, lz):
        r = math.radians(self.yaw)
        cs, sn = math.cos(r), math.sin(r)
        return (self.x + (lx * cs + lz * sn) * self.s, self.y + ly * self.s,
                self.z + (-lx * sn + lz * cs) * self.s)

    def put(self, prefab, lx=0.0, ly=0.0, lz=0.0, lyaw=0.0, ls=1.0, **kw):
        c, rng = self.town.c, self.town.rng
        x, y, z = self.at(lx, ly, lz)
        if "Chimney_0" in prefab and self.y < 8.0 and rng.random() < 0.34:
            c.smoke(x, y + 4.5 * self.s * ls, z, 0.9 * self.s)
        c.put(prefab, x, y, z, yaw=self.yaw + lyaw, scale=self.s * ls, mat=kw.pop("mat", self.skin), **kw)

    def sub(self, lx, ly, lz, lyaw=0.0, ls=1.0, skin=None):
        x, y, z = self.at(lx, ly, lz)
        return Frame(self.town, x, y, z, self.yaw + lyaw, self.s * ls, skin or self.skin)


class Town:
    def __init__(self, c, rng, quay_z=-12.0, timber=TIMBER, lamp_skin=None):
        self.c, self.rng = c, rng
        self.quay_z = quay_z        # the seawall: piers run out north (-z) from it
        self.timber = timber
        self.lamp_skin = lamp_skin  # the skin lamp posts wear (the pack's own colours read best)

    def frame(self, x, y, z, yaw=0.0, s=1.0, skin=None):
        return Frame(self, x, y, z, yaw, s, skin)

    def pick(self, stem, n):
        return "%s%s_%02d" % (F, stem, self.rng.randint(1, n))

    # ------------------------------------------------------------ houses
    def stack(self, fr, kind, front="x", top=None, door=True, dormers=True, chimney=True):
        """One house, built the way the kit's own town stacks them. Front is local +x (the eave side) or
        +z (the gable end)."""
        rng, pick = self.rng, self.pick
        if kind == "jetty":       # stone-footed ground floor, a jettied upper storey over it
            fr.put(pick("Foundation", 7))
            fr.put(pick("RoomTop", 7), 0, 2.62, 0)
            side = rng.choice([-1, 1])
            if top == "small":
                fr.put(pick("TopRoomSmall", 7), 0, 4.88, 1.24 * side)
            elif top == "tall":
                fr.put(pick("RoomTall", 6), 0, 5.50, 1.29 * side, 180)
            if door:
                if front == "x":
                    fr.put(F + "Door_03", 1.66, 0, 0, 90)
                else:
                    fr.put(F + "Door_02", 0, 0, 2.56, 0)
            if dormers:
                for dz in (1.32, -1.37):
                    if top and dz * side > 0:
                        continue
                    fr.put(F + rng.choice(["Window_03", "Window_03", "Window_02"]), 1.42, 5.06, dz, 90)
                if not top and rng.random() < 0.6:
                    fr.put(F + "Window_02", -1.41, 4.63, 1.62, 270)
            if chimney:
                fr.put(F + "Chimney_03", -0.56, 5.35, -2.07 * side if top else 2.07)
        elif kind == "rock":      # rough stone footing, taller
            fr.put(F + "FoundationRock_01")
            fr.put(pick("RoomTop", 7), 0, 2.69, 0)
            side = rng.choice([-1, 1])
            if top == "tall":
                fr.put(pick("RoomTall", 6), 0, 5.57, 1.29 * side, 180)
            elif top == "small":
                fr.put(pick("TopRoomSmall", 7), 0, 4.95, 1.24 * side)
            if door:
                if front == "x":
                    fr.put(F + "Door_03", 1.68, 0, 0, 90)
                else:
                    fr.put(F + "Door_02", 0, 0, 2.58, 0)
            if dormers:
                for dz in (1.32, -1.37):
                    if top and dz * side > 0:
                        continue
                    fr.put(F + "Window_03", 1.42, 5.13, dz, 90)
            if chimney:
                fr.put(F + "Chimney_03", -0.56, 5.42, -2.07 * side if top else 2.07)
        elif kind == "beams":     # an open timber undercroft with a loft over it: net lofts, boat sheds
            fr.put(F + "Foundation_Beams_01", 0, -0.16, 0, 0, 0.91)
            fr.put(pick("RoomTop", 7), 0, 2.29, 0, 0, 0.85)
        elif kind == "room":      # a one-storey house, roof and all
            fr.put(pick("Room", 7))
            if top == "small":
                fr.put(pick("TopRoomSmall", 7), 0, 3.20, 0.68 * rng.choice([-1, 1]), 0, 0.9)
            if door:
                if front == "z":
                    fr.put(F + "Door_03", 0, 0, 3.07, 0)
                else:
                    fr.put(F + "Door_03", 1.91, 0, 0, 90)
            if chimney:
                fr.put(F + "Chimney_03", -1.3, 2.4, -1.6)

    def row(self, x0, x1, zfront, side, y, recipes, skins, lo=0.97, hi=1.07, lots=None):
        """A terrace of houses between x0 and x1, fronts on the line z = zfront, facing north or south.
        Hand it a list as `lots` and it notes each house there as (x, first placement, first smoke, last
        placement, last smoke), which is how a cell clears a lot for something of its own."""
        c, rng = self.c, self.rng
        x = x0
        sign = 1 if side == "n" else -1
        while True:
            kind, front, top = rng.choice(recipes)
            along, across = SPAN[kind] if front == "x" else SPAN[kind][::-1]
            s = rng.uniform(lo, hi)
            if x + along * s > x1 + 1.2:
                break
            fr = Frame(self, x + along * s / 2, y, zfront + sign * (across * s / 2 + rng.uniform(0.0, 0.5)),
                       face(side, front) + rng.uniform(-2.0, 2.0), s, rng.choice(skins))
            marks = (len(c.placements), len(c.smokes))
            self.stack(fr, kind, front, top)
            if lots is not None:
                lots.append((fr.x,) + marks + (len(c.placements), len(c.smokes)))
            x += along * s + rng.uniform(-0.25, 0.2)
        return x

    # ------------------------------------------------------------ paving
    def tile(self, prefab, x, z, y=0.0, turn=0, **kw):
        """A 3 m paving tile over [x, x+3] x [z, z+3], turned in quarter turns about its own middle."""
        r = math.radians(90 * turn)
        ox = 1.5 * math.cos(r) - 1.5 * math.sin(r)
        oz = -1.5 * math.sin(r) - 1.5 * math.cos(r)
        self.c.put(prefab, x + 1.5 - ox, y, z + 1.5 - oz, yaw=90 * turn, **kw)

    def pave(self, x0, z0, x1, z1, y, kinds, mat=None):
        rng = self.rng
        x = x0
        while x < x1 - 0.1:
            z = z0
            while z < z1 - 0.1:
                self.tile(rng.choice(kinds), x, z, y, rng.randint(0, 3), mat=mat)
                z += 3.0
            x += 3.0

    def pave_ramp(self, x0, x1, z0, z1, y0, y1):
        """Cobbles laid up a climbing street (it climbs towards +z)."""
        run, rise = z1 - z0, y1 - y0
        slope = math.hypot(run, rise)
        ang = math.degrees(math.atan2(rise, run))
        n = max(1, round(slope / 3.0))
        stretch = slope / (3.0 * n)
        for i in range(n):
            t = (i + 1) / n
            x = x0
            while x < x1 - 0.1:
                self.c.put(self.rng.choice(COBBLE), x, y0 + rise * t + 0.02, z0 + run * t, pitch=-ang,
                           scale=(1, 1, stretch))
                x += 3.0

    # ------------------------------------------------------------ the water's edge
    def pier(self, px, length, y=-0.14):
        """A timber finger pier out from the seawall at x = px. Returns the z of its head."""
        c, rng, quay = self.c, self.rng, self.quay_z
        n = max(1, round(length / 6.9))
        for i in range(n):
            zc = quay - 3.4 - 6.9 * i
            c.put("SM_Prop_Camp_Wood_Floor_0%d" % rng.choice([1, 1, 2]), px, y, zc, yaw=90 + rng.uniform(-1.5, 1.5),
                  mat=None)
            for side in (-2.75, 2.75):
                for dz in (-2.6, 1.0):
                    c.put(BOLLARD, px + side, -1.5 + rng.uniform(-0.3, 0.2), zc + dz, yaw=rng.uniform(0, 90),
                          roll=rng.uniform(-4, 4), pitch=rng.uniform(-3, 3))
        c.box(px - 2.4, -0.5, quay - 6.9 * n - 0.2, px + 2.4, y + 0.02, quay + 0.3, self.timber)   # the deck under the planks
        return quay - 6.9 * n

    def gate_wall(self, x, y, z0, z1, gate_z, skin=None):
        """A wall across a street with an arch through it: the way on to the next cell. It runs
        north-south at x, from z0 to z1, and the arch stands at gate_z."""
        c = self.c
        z = z0 + 2.7
        while z < z1 + 2.6:
            gate = abs(z - gate_z) < 2.7
            c.put("SM_Bld_Castle_Wall_Gate_01" if gate else "SM_Bld_Castle_Wall_01", x, y, z, yaw=90, mat=skin)
            c.put("SM_Bld_Castle_Tower_Wall_Top_01", x, y + 5.09, z, yaw=90, scale=(1.08, 1, 1), mat=skin)
            z += 5.4

    def tower(self, x, y, z, floors, s=1.1, skin=None, first=0):
        """A square wall tower, so many floors and its cap."""
        for i in range(floors):
            self.c.put("SM_Bld_Castle_Tower_%02d" % (1 + (i + first) % 4), x, y + 3.02 * i * s / 1.1, z, scale=s, mat=skin)
        self.c.put("SM_Bld_Castle_Tower_Top_01", x, y + 3.02 * floors * s / 1.1 + 0.3, z, scale=s, mat=skin)

    # ------------------------------------------------------------ the roofs
    def shack(self, x0, z0, x1, z1, y, top, boards=None, roof=None, rng=None):
        """A box of a shack in tarred boards, solid from y to its flat top: a shed against a wall, a loft
        stood on a yard. Its top is planked, so it's somewhere to stand. Hand it a `roof` name and the top's
        marked as one of the roofs (Cell.roof)."""
        c, rng = self.c, rng or self.rng
        col = boards or self.timber
        c.box(x0, y, z0, x1, top - 0.06, z1, tuple(v * 0.8 for v in col))
        n = max(2, round((x1 - x0) / 0.32))
        for i in range(n):                                          # the planks on top, none quite alike
            px0 = x0 + (x1 - x0) * i / n
            k = rng.uniform(0.85, 1.15)
            c.box(px0 + 0.01, top - 0.06, z0 - 0.04, px0 + (x1 - x0) / n - 0.01, top, z1 + 0.04,
                  tuple(min(1.0, v * k * 1.3) for v in col))
        for cx in (x0, x1):                                         # the corner posts
            for cz in (z0, z1):
                c.box(cx - 0.09, y, cz - 0.09, cx + 0.09, top + 0.04, cz + 0.09, tuple(v * 0.6 for v in col))
        for k in range(1, max(2, round((top - y) / 0.9))):          # a batten round it every so often
            yy = y + (top - y) * k / max(2, round((top - y) / 0.9))
            c.box(x0 - 0.03, yy - 0.05, z0 - 0.03, x1 + 0.03, yy + 0.05, z1 + 0.03, tuple(v * 0.7 for v in col))
        if roof:
            c.roof(roof, x0, z0, x1, z1, top)

    # ------------------------------------------------------------ dressing
    def heap(self, x, z, n, spread, y=0.0, kinds=None):
        """A stand of cargo: nothing standing inside anything else."""
        c, rng = self.c, self.rng
        kinds = kinds or (CASKS + CASKS + CRATES + SACKS)
        done = []
        tries = 0
        while len(done) < n and tries < n * 30:
            tries += 1
            a, r = rng.uniform(0, math.tau), spread * math.sqrt(rng.random())
            px, pz = x + r * math.cos(a), z + r * math.sin(a)
            if any(math.hypot(px - qx, pz - qz) < 1.05 for qx, qz in done):
                continue
            done.append((px, pz))
            k = rng.choice(kinds)
            c.put(k, px, y, pz, yaw=rng.uniform(0, 360))
            if "Crate" in k and rng.random() < 0.35:
                c.put(rng.choice(CASKS[-1:] + SACKS[:2]), px + rng.uniform(-0.1, 0.1), y + 0.86, pz,
                      yaw=rng.uniform(0, 360))

    def post(self, x, y, z, yaw, shadow=False, energy=2.6):
        """A lamp post, its lantern lit."""
        c = self.c
        c.put("SM_Prop_Lampost_01", x, y, z, yaw=yaw, mat=self.lamp_skin)
        r = math.radians(yaw)
        lx, ly, lz = x + 1.04 * math.sin(r), y + 2.30, z + 1.04 * math.cos(r)
        c.box(lx - 0.07, ly - 0.12, lz - 0.07, lx + 0.07, ly + 0.12, lz + 0.07, (1.0, 0.72, 0.36), glow=5.0)
        c.lamp(lx, ly, lz, energy=energy, reach=9.5, shadow=shadow)
