"""The bits every room wants, built from plain blocks: flags, windows that let the day in, a lantern
on a chain, a plank door in a stone frame, a candle.

    from roomkit import Room
    r = Room(c, ceiling=4.4)
    r.window(-3.3, 0.0, "x")

Colours are the Room's own attributes, so a cell can repaint one before it starts building.
"""
import random


class Room:
    STONE = (0.40, 0.385, 0.365)
    STONE_D = (0.25, 0.24, 0.23)
    TIMBER = (0.27, 0.19, 0.12)
    TIMBER_D = (0.16, 0.11, 0.075)
    IRON = (0.13, 0.125, 0.12)
    TALLOW = (0.84, 0.78, 0.63)
    DAY = (1.0, 0.80, 0.52)           # the low sun on the quay, through glass
    COOL = (0.78, 0.80, 0.86)         # a wall the sun isn't on
    FLAME = (1.0, 0.72, 0.30)

    def __init__(self, c, ceiling, seed=7):
        self.c, self.H, self.rng = c, ceiling, random.Random(seed)

    def tone(self, col, spread=0.035):
        k = 1.0 + self.rng.uniform(-spread, spread) * 3
        return tuple(max(0.0, v * k) for v in col)

    def flags(self, x0, z0, x1, z1, col=None, y=0.0, course=1.2, length=1.25):
        """A floor of flagstones laid in courses, each stone its own shade."""
        c, col = self.c, col or self.STONE
        z, row = z0, 0
        while z < z1 - 0.01:
            za = min(z + course, z1)
            x = x0 - (length / 2 if row % 2 else 0.0)
            while x < x1:
                xa = min(x + length, x1)
                if xa - max(x, x0) > 0.05:
                    c.box(max(x, x0) + 0.012, y - 0.2, z + 0.012, xa - 0.012, y, za - 0.012, self.tone(col, 0.03))
                x = xa
            z = za
            row += 1

    def window(self, at, face, along, sill=1.55, wide=1.15, tall=1.75, into=1, color=None, energy=2.6, reach=9.5,
               shadow=None):
        """A leaded window set in a wall. `along` is "x" for a wall that runs east-west (then `at` is
        its x and `face` the wall's z) and "z" for one that runs north-south. `into` is which way
        the room is from the glass. energy=0 leaves the glass lit and puts no lamp behind it.
        Glass and lamp are the day's: the loader has them cold and near dark once the sun's down."""
        c, color = self.c, color or self.DAY
        if shadow is None:
            shadow = along == "x"

        def b(u0, y0, w0, u1, y1, w1, col, **kw):   # u runs along the wall, w through it
            if along == "x":
                c.box(u0, y0, w0, u1, y1, w1, col, **kw)
            else:
                c.box(w0, y0, u0, w1, y1, u1, col, **kw)

        b(at - wide / 2, sill, face - 0.02 * into, at + wide / 2, sill + tall, face + 0.035 * into, color, glow=2.6, day=True)
        for i in range(1, 3):                                            # leads
            u = at - wide / 2 + wide * i / 3
            b(u - 0.02, sill, face, u + 0.02, sill + tall, face + 0.06 * into, self.IRON)
        for i in range(1, 4):
            y = sill + tall * i / 4
            b(at - wide / 2, y - 0.02, face, at + wide / 2, y + 0.02, face + 0.06 * into, self.IRON)
        b(at - wide / 2 - 0.14, sill - 0.14, face, at + wide / 2 + 0.14, sill, face + 0.2 * into, self.STONE)
        b(at - wide / 2 - 0.14, sill + tall, face, at + wide / 2 + 0.14, sill + tall + 0.16, face + 0.14 * into, self.TIMBER)
        for s in (-1, 1):
            b(at + s * (wide / 2 + 0.07) - 0.07, sill, face, at + s * (wide / 2 + 0.07) + 0.07, sill + tall,
              face + 0.12 * into, self.TIMBER)
        if energy > 0:
            if along == "x":
                c.lamp(at, sill + tall * 0.55, face + 0.9 * into, color=color, energy=energy, reach=reach, shadow=shadow,
                       day=True)
            else:
                c.lamp(face + 0.9 * into, sill + tall * 0.55, at, color=color, energy=energy, reach=reach, shadow=shadow,
                       day=True)

    def lantern(self, x, y, z, energy=2.4, reach=7.5, shadow=True, top=None):
        """The kit's lantern hung at (x, y, z) by its ring, on a chain from the beam."""
        c = self.c
        c.put("SM_Prop_Camp_Lantern_01", x, y, z, ghost=True)
        c.box(x - 0.012, y, z - 0.012, x + 0.012, (top or self.H) - 0.3, z + 0.012, self.IRON)
        c.lamp(x, y - 0.75, z, color=(1.0, 0.66, 0.34), energy=energy, reach=reach, shadow=shadow)

    def candle(self, x, y, z, tall=0.18, lit=True, energy=0.9, reach=3.2):
        """A tallow candle standing on whatever is at height y."""
        c = self.c
        c.box(x - 0.04, y, z - 0.04, x + 0.04, y + tall, z + 0.04, self.TALLOW)
        if lit:
            c.box(x - 0.015, y + tall, z - 0.015, x + 0.015, y + tall + 0.06, z + 0.015, self.FLAME, glow=4.0)
            c.lamp(x, y + tall + 0.3, z, color=(1.0, 0.62, 0.3), energy=energy, reach=reach, shadow=False)

    def leaf(self, x, z, wide=1.7, tall=2.5, into=1, straps=(0.45, 1.25, 2.05)):
        """A plank door shut in a wall that runs east-west, with its stone frame. `into` is which way
        the room is from it: the boards, straps and ring are on that side."""
        c, h = self.c, wide / 2
        c.box(x - h, 0.0, z, x + h, tall, z + 0.07 * into, self.TIMBER)
        n = max(2, round(wide / 0.43))
        for i in range(1, n):
            bx = x - h + wide * i / n
            c.box(bx - 0.008, 0.0, z + 0.07 * into, bx + 0.008, tall, z + 0.078 * into, self.TIMBER_D)
        for by in straps:
            c.box(x - h, by, z + 0.07 * into, x + h, by + 0.09, z + 0.095 * into, self.IRON)
        c.box(x + h - 0.3, 1.05, z + 0.095 * into, x + h - 0.18, 1.2, z + 0.14 * into, self.IRON)        # the ring
        c.box(x - h - 0.22, 0.0, z, x - h, tall + 0.22, z + 0.2 * into, self.STONE_D)                       # jambs, lintel
        c.box(x + h, 0.0, z, x + h + 0.22, tall + 0.22, z + 0.2 * into, self.STONE_D)
        c.box(x - h - 0.22, tall, z, x + h + 0.22, tall + 0.22, z + 0.2 * into, self.STONE_D)
