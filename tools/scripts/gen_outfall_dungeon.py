#!/usr/bin/env python3
"""Generate content/maps/src/outfall_dungeon.tmx -- the nine-room Outfall Dungeon.

Deterministic (byte-identical on every run; no timestamps, no randomness).
Design: docs/design/DUNGEON-DRAFT.md (owner-approved 2026-12-10, section 9).
Two dry, lit levels (z:+1 Level 1 outfall & smuggler cellars, rooms 1-5;
z:+0 Level 2 drowned crypt edge, rooms 6-9; z:+2 solid rock over the lot).
Baked through the Java TiledWorldImporter (`gradlew :tools:run --args="import-map ..."`).
"""

import os

W, H, ZCOUNT = 96, 64, 3

# --- gids (materials.tsx tile id + 1, firstgid=1) ---
GRANITE_WALL = 1
GRANITE_FLOOR = 2
GRANITE_STAIR_UP = 3
GRANITE_STAIR_DOWN = 4
OAK_WALL = 8
OAK_FLOOR = 9
TRUDGEON_WALL = 14
STEEL_WALL = 18
BRICK_WALL = 20
BRICK_FLOOR = 21
GLOWSTONE_WALL = 27
REMAN_WALL = 32
REMAN_FLOOR = 33
CLOTH_WALL = 35

T = [[[0] * W for _ in range(H)] for _ in range(ZCOUNT)]
F = [[[0] * W for _ in range(H)] for _ in range(ZCOUNT)]
MK = [[] for _ in range(ZCOUNT)]


def fill_solid(z, gid):
    for y in range(H):
        row = T[z][y]
        for x in range(W):
            row[x] = gid


def carve(z, x0, y0, x1, y1, floor_gid):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            T[z][y][x] = 0
            F[z][y][x] = floor_gid


def prop(z, x, y, wall_gid):
    T[z][y][x] = wall_gid


def mk(z, cls, name, tx, ty, **props):
    MK[z].append((cls, name, tx * 16 + 8, ty * 16 + 8, props))


# Solid masonry substrate on z:+0 (ashlar crypt) and z:+1 (brick cellars),
# and SOLID ROCK on z:+2 over the full footprint. It used to be a walkable
# granite floor up there, which made every level-1 wall a ledge you could haul
# yourself onto (out into open sky, with no way back down) and made the stair
# down climb UP onto that roof instead, since the climb is tried first. Rock
# above level 1 means no headroom to climb into anywhere, so the only way
# between the two levels is the stair, and the stair goes down.
fill_solid(0, REMAN_WALL)
fill_solid(1, BRICK_WALL)
fill_solid(2, GRANITE_WALL)

# ======================================================================
# LEVEL 1 (z:+1) -- The Outfall and Smuggler Cellars (Rooms 1-5)
# ======================================================================

# 1. The Grate Arm -- brick shelf where the body lay; sawn steel grate north.
carve(1, 10, 8, 20, 18, BRICK_FLOOR)
for x in range(14, 17):
    prop(1, x, 7, STEEL_WALL)  # sawn grate bars in rust-paste
# R3-STAGE: the culvert behind the bars, up toward the quay -- where Gabri
# stands to hand the lantern through (shut off by the steel; nobody walks it).
carve(1, 13, 3, 17, 6, BRICK_FLOOR)
mk(1, "script_anchor", "dungeon_seam_outfall", 15, 10)
mk(1, "script_anchor", "dungeon_room_01_anchor", 15, 13)
mk(1, "script_anchor", "clue_d1", 15, 14)
mk(1, "script_anchor", "vermin_nest_01", 12, 16)
mk(1, "light_source", "lamp_room_01", 11, 13, luminance=22)

# Doorway Room 1 -> Room 2
carve(1, 14, 19, 16, 19, BRICK_FLOOR)

# 2. The Junction -- north to grate, south to barred city drain, east to the Cut.
carve(1, 10, 20, 24, 32, BRICK_FLOOR)
for x in range(15, 19):
    prop(1, x, 33, STEEL_WALL)  # barred old city drain toward the Inner City
mk(1, "script_anchor", "dungeon_room_02_anchor", 17, 26)
mk(1, "script_anchor", "clue_d2", 17, 27)
mk(1, "script_anchor", "vermin_nest_02", 12, 30)
mk(1, "light_source", "lamp_room_02", 21, 31, luminance=20)

# Doorway Room 2 -> Room 3
carve(1, 25, 25, 25, 27, BRICK_FLOOR)

# 3. The Cut -- barrel maze with two smugglers running war-short Mercian goods.
carve(1, 26, 20, 48, 32, BRICK_FLOOR)
for bx in (31, 37, 43):
    prop(1, bx, 23, OAK_WALL)
    prop(1, bx, 29, OAK_WALL)
mk(1, "script_anchor", "dungeon_room_03_anchor", 37, 26)
mk(1, "script_anchor", "smuggler_01", 34, 26)
mk(1, "script_anchor", "smuggler_02", 40, 26)
mk(1, "script_anchor", "clue_d3", 34, 24)
mk(1, "light_source", "lamp_room_03a", 34, 21, luminance=22)
mk(1, "light_source", "lamp_room_03b", 40, 31, luminance=20)

# Doorway Room 3 -> Room 4 (north)
carve(1, 36, 19, 38, 19, BRICK_FLOOR)

# 4. Under the Hold -- beneath the Drowned Hold's choked breach (sealed above).
carve(1, 30, 8, 44, 18, BRICK_FLOOR)
prop(1, 33, 11, OAK_WALL)  # crate-bed 1 (remaining)
prop(1, 41, 11, OAK_WALL)  # crate-bed 2 frame
mk(1, "script_anchor", "dungeon_room_04_anchor", 37, 13)
mk(1, "script_anchor", "clue_d4", 37, 12)
mk(1, "light_source", "lamp_room_04", 31, 14, luminance=20)

# Doorway Room 3 -> Room 5 (east)
carve(1, 49, 25, 49, 27, BRICK_FLOOR)

# 5. The Holdout -- barricade, bedrolls for six, stair down to Level 2.
carve(1, 50, 20, 76, 34, BRICK_FLOOR)
for by in (22, 23, 24, 30, 31, 32):
    prop(1, 56, by, OAK_WALL)  # timber barricade with wide gap y=25..29
for bx in (60, 62, 64, 66):
    prop(1, bx, 33, CLOTH_WALL)  # bedrolls
mk(1, "script_anchor", "dungeon_room_05_anchor", 62, 27)
mk(1, "script_anchor", "holdout_anchor", 62, 26)
mk(1, "script_anchor", "clue_d5", 65, 25)
mk(1, "light_source", "lamp_room_05a", 59, 21, luminance=22)
mk(1, "light_source", "lamp_room_05b", 73, 24, luminance=22)

# Paired stair down at (72, 28): z:+1 STAIR_DOWN over z:+0 STAIR_UP
T[1][28][72] = GRANITE_STAIR_DOWN
F[1][28][72] = 0

# ======================================================================
# LEVEL 2 (z:+0) -- The Drowned Crypt Edge (Rooms 6-9)
# ======================================================================

# 6. The Old Stone -- ashlar older than the port, one cracked glowstone.
carve(0, 62, 20, 76, 34, REMAN_FLOOR)
T[0][28][72] = GRANITE_STAIR_UP
F[0][28][72] = 0
prop(0, 69, 25, GLOWSTONE_WALL)  # cracked glowstone pillar, in sight of the door
mk(0, "script_anchor", "dungeon_room_06_anchor", 67, 27)
mk(0, "script_anchor", "agent_people_01", 66, 26)
mk(0, "script_anchor", "agent_people_02", 64, 30)
mk(0, "light_source", "lamp_room_06", 64, 22, luminance=24)

# Doorway Room 6 -> Room 7 (west)
carve(0, 61, 26, 61, 28, REMAN_FLOOR)

# 7. The Hanging Hall -- colonnade of the ward's unreported missing.
carve(0, 40, 18, 60, 36, REMAN_FLOOR)
for cx in (45, 53):
    prop(0, cx, 22, REMAN_WALL)
    prop(0, cx, 32, REMAN_WALL)
mk(0, "script_anchor", "dungeon_room_07_anchor", 50, 27)
mk(0, "script_anchor", "hung_01", 50, 24)
mk(0, "script_anchor", "hung_02", 48, 30)
mk(0, "script_anchor", "clue_d6", 49, 27)
mk(0, "light_source", "lamp_room_07a", 41, 24, luminance=22)
mk(0, "light_source", "lamp_room_07b", 58, 30, luminance=20)

# Doorway Room 7 -> Room 8 (west)
carve(0, 39, 26, 39, 28, REMAN_FLOOR)

# 8. The Parlour -- kept like a front room; the Thin Fellow waits here.
carve(0, 22, 20, 38, 34, OAK_FLOOR)
prop(0, 30, 26, TRUDGEON_WALL)  # table
prop(0, 30, 24, OAK_WALL)       # chair
mk(0, "script_anchor", "dungeon_room_08_anchor", 28, 27)
mk(0, "script_anchor", "agent_docks_anchor", 28, 26)
mk(0, "script_anchor", "agent_escape_gap", 30, 33)
mk(0, "light_source", "lamp_room_08", 31, 23, luminance=26)

# Doorway Room 8 -> Room 9 (west)
carve(0, 21, 26, 21, 28, BRICK_FLOOR)

# 9. The Tide-Run -- dry smugglers' run west & north to Merle's lift floor.
carve(0, 8, 10, 20, 34, BRICK_FLOOR)
prop(0, 11, 20, OAK_WALL)
prop(0, 17, 20, OAK_WALL)
mk(0, "script_anchor", "dungeon_room_09_anchor", 14, 22)
mk(0, "script_anchor", "merle_liftfloor_anchor", 14, 15)
mk(0, "script_anchor", "dungeon_seam_merles_floor", 14, 12)
mk(0, "light_source", "lamp_room_09a", 9, 27, luminance=20)
mk(0, "light_source", "lamp_room_09b", 17, 17, luminance=24)


# ======================================================================
# XML emission (same byte-deterministic format as gen_docks_surface.py)
# ======================================================================
def csv_data(grid):
    rows = [",".join(str(v) for v in row) for row in grid]
    return "\n    " + ",\n    ".join(rows) + "\n   "


def tile_layer(layer_id, name, grid):
    return ('  <layer id="%d" name="%s" width="%d" height="%d">\n'
            '   <data encoding="csv">%s</data>\n'
            '  </layer>\n' % (layer_id, name, W, H, csv_data(grid)))


def object_layer(layer_id, objects, first_object_id):
    if not objects:
        return '  <objectgroup id="%d" name="markers"/>\n' % layer_id, first_object_id
    oid = first_object_id
    parts = ['  <objectgroup id="%d" name="markers">\n' % layer_id]
    for (cls, oname, px, py, props) in objects:
        parts.append('   <object id="%d" name="%s" type="%s" x="%d" y="%d">\n'
                     % (oid, oname, cls, px, py))
        if props:
            parts.append('    <properties>\n')
            for k in sorted(props):
                v = props[k]
                if isinstance(v, int):
                    parts.append('     <property name="%s" type="int" value="%d"/>\n'
                                 % (k, v))
                else:
                    parts.append('     <property name="%s" value="%s"/>\n' % (k, v))
            parts.append('    </properties>\n')
        parts.append('    <point/>\n   </object>\n')
        oid += 1
    parts.append('  </objectgroup>\n')
    return "".join(parts), oid


layer_id = 2
object_id = 1
body = []
for z in range(ZCOUNT):
    body.append(' <group id="%d" name="z:+%d">\n' % (layer_id, z))
    layer_id += 1
    body.append(tile_layer(layer_id, "terrain", T[z]))
    layer_id += 1
    body.append(tile_layer(layer_id, "floor", F[z]))
    layer_id += 1
    obj_xml, object_id = object_layer(layer_id, MK[z], object_id)
    layer_id += 1
    body.append(obj_xml)
    body.append(' </group>\n')

header = ('<?xml version="1.0" encoding="UTF-8"?>\n'
          '<map version="1.10" orientation="orthogonal" renderorder="right-down" '
          'width="%d" height="%d" tilewidth="16" tileheight="16" infinite="0" '
          'nextlayerid="%d" nextobjectid="%d">\n'
          ' <tileset firstgid="1" source="materials.tsx"/>\n'
          % (W, H, layer_id, object_id))

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                         "..", ".."))
OUT = os.path.join(REPO_ROOT, "content", "maps", "src", "outfall_dungeon.tmx")
with open(OUT, "w", newline="\n") as f:
    f.write(header)
    f.write("".join(body))
    f.write('</map>\n')

marker_count = sum(len(m) for m in MK)
print("wrote %s (%dx%dx%d, %d markers)" % (OUT, W, H, ZCOUNT, marker_count))
