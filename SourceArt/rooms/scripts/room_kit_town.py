"""Kit of the castle town: houses along a street, board roofs held down by stones, white and earthen walls, storehouses, gates, the town bridge,
the dyers' yard and what stands about in a town. A province about 1570: wood, clay, boards and stones; tiles only on what belongs to the castle.

  Blender -b --factory-startup --python-exit-code 1 --python SourceArt/rooms/scripts/room_kit_town.py -- [--check] [--shared] [name ...]

Makes everything that belongs to the kit from nothing: its own textures SourceArt/rooms/textures/T_Town*, SourceArt/rooms/fbx/SM_RoomTown*.fbx, the
manifest SourceArt/rooms/kits/town.json and the materials SourceArt/rooms/kits/town.materials.json. Names build only a part, --check builds nothing.
Every run checks the measures that the rooms rely on, that nobody looks at the back of a face and that nobody runs into something that he does not see.

Measures. The grid is 2 m, an opening 3 m, a wall 2.4 m; what one hides behind is 1.65 m high (Bales_B, Cart_A). Houses, roofs and storehouses stand in cells of
4 or 6 m along X and never leave them, so that neighbours touch without cutting into each other; their pivot is the middle of the front wall on the ground, the
street lies at -Y. A house and its roof are two meshes with one pivot. Walls and fences begin at their left end and run along +X; those of 4 m have three forms
that join in any order, use all of them in a long wall. Hung cloth has its pivot at the pole and hangs to -Z: with a negative height in "wind" of shared.json the
lower end moves and the pole does not.

What shared.json has to know stands in WIND, FADES and SLENDER below; --shared prints it. Everything that is higher than a man and stands beside ground where one
fights has to be in "fades", houses and walls as well: the camera hangs 3.5 m behind the hero and would look at their other side. room_plan.py lets a solid thing fade
only when its pivot is less than 1.5 m from the edge of "walk", so rows of houses stand close to it. Hung cloth and lanterns lower than 0.9 m do not fade at all
(room_plan.py again): they stay off such ground.

Light. Only House_A, Tower_A and Keep_A have windows of paper. "mats" of a thing in a room change a material by its full name:
  {"MI_TownPaper": "MI_TownPaperLit"}   a lamp behind the windows of House_A and Tower_A
  {"MI_TownPaperLit": "MI_TownPaper"}   the two windows of Keep_A that are always lit, by day
  {"MI_TownLantern": "MI_TownPaper"}    a lantern that does not burn

Paint. Nanite simplifies a mesh without looking at its vertex colours: a pattern with sharp edges that lives only there tears into shreds a few metres away. So the
colours carry only what is soft, tone (blue: damp, soot, bleaching) and dirt at the foot of wood (red). Bands of cloth are faces with a material of their own, whose
edge Nanite keeps, and what weather did to a wall is the texture T_TownCoat, see coat_sheet() and weathered().
"""
import json
import math
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
for place in (str(ROOT / "SourceArt" / "scripts"), str(Path(__file__).resolve().parent)):
    if place not in sys.path:
        sys.path.insert(0, place)

import numpy as np

import hata_mesh
from hata_mesh import blades, box_uv, fbm, lashing, noise, quad_uv, rng, rock, rope, slab, smoothstep, tube, unit
from room_kit_lime import block, crisp, end_grain, log, moved, ribbon, rubble, seen_from_behind, strip_of, timber, tub, turned
from room_kit_village import lathe

ROOMS = ROOT / "SourceArt" / "rooms"
FBX, TEXTURES = ROOMS / "fbx", ROOMS / "textures"
MANIFEST, LOOKS = ROOMS / "kits" / "town.json", ROOMS / "kits" / "town.materials.json"

hata_mesh.TILES.update({"TownPaper": 1.0, "TownClay": 1.15})
hata_mesh.LAYOUT.update({"RoomPersimmon": "Stone", "TownPlaster": "PlasterAged", "TownBamboo": "Bamboo", "TownClayOld": "MudWall", "TownWood": "WoodGrey", "TownWoodDark": "WoodDark", "TownWoodNew": "WoodGrey", "TownShake": "WoodGrey",
                         "TownTile": "PlasterAged", "TownPaperLit": "TownPaper", "TownIndigo": "LinenIndigo", "TownIndigoMid": "LinenIndigo", "TownIndigoPale": "LinenIndigo", "TownCloth": "Linen",
                         "TownPersimmon": "Linen", "TownVat": "Lacquer", "TownFoam": "Lacquer", "TownLantern": "TownPaper", "TownCobble": "Stone", "TownPot": "PlasterAged"})

# Same fields as "materials" in shared.json; written to kits/town.materials.json. What stands in "from" has to come first.
MATERIALS = {
    "MI_TownCoat": {"textures": {"D": "T_TownCoat_D", "N": "T_TownCoat_N", "ORM": "T_TownCoat_ORM"}, "tint": [1.0, 1.0, 1.0], "normal_strength": 1.0, "tone_variation": 0.8, "vary": 0.0},
    "MI_TownEarth": {"from": "MI_TownCoat", "tint": [0.415, 0.325, 0.230], "roughness_scale": 1.1},
    "MI_TownPlaster": {"from": "MI_PlasterAged", "tint": [1.20, 1.20, 1.21], "normal_strength": 0.6, "tone_variation": 0.85, "vary": 0.0},
    "MI_TownClay": {"from": "MI_LimeWhite", "tint": [0.57, 0.565, 0.60], "tone_variation": 0.75, "vary": 0.0},
    "MI_TownClayOld": {"from": "MI_MudWall", "tint": [1.05, 1.22, 1.55], "normal_strength": 0.8, "tone_variation": 0.7},
    "MI_TownBamboo": {"from": "MI_Bamboo", "tint": [0.52, 0.50, 0.46], "roughness_scale": 1.15, "tone_variation": 0.6},
    "MI_TownWood": {"from": "MI_WoodGrey", "tint": [0.70, 0.585, 0.47], "tone_variation": 0.6},
    "MI_TownWoodDark": {"from": "MI_WoodDark", "tint": [0.36, 0.355, 0.36], "tone_variation": 0.65},
    "MI_TownWoodNew": {"from": "MI_WoodGrey", "tint": [1.16, 0.95, 0.72], "tone_variation": 0.5},
    "MI_TownShake": {"from": "MI_WoodGrey", "tint": [1.04, 0.96, 0.86], "roughness_scale": 1.1, "tone_variation": 0.85},
    "MI_TownTile": {"from": "MI_PlasterAged", "tint": [0.165, 0.170, 0.180], "roughness_scale": 0.80, "normal_strength": 0.4, "tone_variation": 0.85},
    "MI_TownCobble": {"from": "MI_Stone", "tint": [0.36, 0.375, 0.375], "tone_variation": 0.8},
    "MI_TownPot": {"from": "MI_ClayPot", "normal_strength": 0.4, "roughness_scale": 1.1},
    "MI_TownPaper": {"textures": {"D": "T_TownPaper_D", "ORM": "T_TownPaper_ORM"}, "tint": [0.92, 0.86, 0.74], "tone_variation": 0.5, "two_sided": True},
    "MI_TownPaperLit": {"from": "MI_TownPaper", "emission": [1.0, 0.46, 0.15, 13.0]},
    "MI_TownLantern": {"from": "MI_TownPaper", "tint": [0.70, 0.52, 0.32], "emission": [1.0, 0.37, 0.09, 3.6]},
    "MI_TownIndigo": {"from": "MI_LinenIndigo", "tint": [0.080, 0.092, 0.130], "tone_variation": 0.6, "translucent": 0.35},
    "MI_TownIndigoMid": {"from": "MI_LinenIndigo", "tint": [0.195, 0.205, 0.205], "tone_variation": 0.7, "translucent": 0.4},
    "MI_TownIndigoPale": {"from": "MI_LinenIndigo", "tint": [0.68, 0.56, 0.385], "tone_variation": 0.9, "translucent": 0.45},
    "MI_TownCloth": {"from": "MI_Linen", "tint": [1.22, 1.13, 0.95], "tone_variation": 0.6, "translucent": 0.45},
    "MI_TownPersimmon": {"from": "MI_Linen", "tint": [0.60, 0.26, 0.115], "tone_variation": 0.6, "translucent": 0.35},
    "MI_TownVat": {"from": "MI_LacquerBlack", "tint": [0.060, 0.070, 0.135], "roughness_scale": 0.35, "normal_strength": 0.3, "tone_variation": 0.5},
    "MI_TownFoam": {"from": "MI_LacquerBlack", "tint": [0.115, 0.115, 0.205], "roughness_scale": 0.8, "normal_strength": 0.3, "tone_variation": 0.7},
}
WIND, FADES, SLENDER = {}, [], []          # filled beside the pieces that ask for it


# Tools -------------------------------------------------------------------------------------------------------------------
def packed_normals(write):
    """hata_fbx.write with the normals of this kit rounded to 1/64 (less than one degree), as room_kit_lime.py does it for its own: they were half of every file. The list of edges
    stays out too, a tenth of the rest: nothing refers to it, because edges are hard or soft by the normals, and every reader finds the edges from the faces."""
    import bpy

    def packed(path, objects):
        from io_scene_fbx import export_fbx_bin
        ours, plain = Path(path).name.startswith("SM_RoomTown"), export_fbx_bin.elem_data_single_int32_array
        for obj in objects:
            if obj.type == "MESH" and obj.modifiers and obj.name.startswith("SM_RoomTown"):
                mesh = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
                normals = np.empty(len(mesh.loops) * 3, np.float32)
                mesh.corner_normals.foreach_get("vector", normals)
                obj.modifiers.clear()
                obj.data.attributes.new("custom_normal", "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", np.round(normals * 64) / 64)
        if ours:
            export_fbx_bin.elem_data_single_int32_array = lambda elem, name, data: None if name == b"Edges" else plain(elem, name, data)
        try:
            write(path, objects)
        finally:
            export_fbx_bin.elem_data_single_int32_array = plain
    return packed


hata_mesh.hata_fbx.write = packed_normals(hata_mesh.hata_fbx.write)          # here, so that build_room_kit.py writes the same files


def strips(mat, key, count, stretch=1.0):
    """For many boards at once: the middle and half width (UV) of the plank of the texture that each one shows, the size of the picture, the axis across, a shift along."""
    info, g = hata_mesh.STRIPS[hata_mesh.layout(mat)], rng("strips", key)
    e = np.array(info["edges"])
    k = g.integers(0, len(e) - 1, count)
    return (e[k] + e[k + 1]) / 2, (e[k + 1] - e[k]) / 2 * 0.90, info["tile"], info["axis"], g.random(count) * 4


def laths(a, P0, P1, W, H, up, mat, key, bevel=0.003, tone=None, ends=(True, True), dirt=0.0, moss=0.0):
    """Many straight sticks or boards in one piece, each with broken edges: lattices, battens, racks. P0, P1: (n, 3); W across, H along `up`."""
    P0, P1 = np.asarray(P0, float).reshape(-1, 3), np.asarray(P1, float).reshape(-1, 3)
    n, g = len(P0), rng(a.name, key, "laths")
    W, H = np.broadcast_to(W, n).astype(float), np.broadcast_to(H, n).astype(float)
    axis = unit(P1 - P0)
    up = np.broadcast_to(np.asarray(up, float), (n, 3))
    side = unit(np.cross(up, axis))
    up = np.cross(axis, side)
    b = np.minimum(bevel, np.minimum(W, H) * 0.3)
    x = np.stack([W / 2, W / 2, W / 2 - b, -W / 2 + b, -W / 2, -W / 2, -W / 2 + b, W / 2 - b], 1)
    y = np.stack([-H / 2 + b, H / 2 - b, H / 2, H / 2, H / 2 - b, -H / 2 + b, -H / 2, -H / 2], 1)
    ring = x[..., None] * side[:, None] + y[..., None] * up[:, None]
    V = np.stack([P0[:, None] + ring, P1[:, None] + ring], 1)                      # sticks, ends, points
    i, j = np.meshgrid(np.arange(n), np.arange(8), indexing="ij")
    k = (j + 1) % 8
    F = np.stack([i * 16 + j, i * 16 + k, i * 16 + 8 + k, i * 16 + 8 + j], -1).reshape(-1, 4)
    length = np.linalg.norm(P1 - P0, axis=1)
    flat = np.array([True, False] * 4)
    across = np.where(np.array([0, 0, 1, 1, 0, 0, 1, 1], bool)[None], x, y)         # faces 0 and 4 lie across y, 2 and 6 across x, the broken edges follow the face before
    after = np.where(np.array([0, 0, 1, 1, 0, 0, 1, 1], bool)[None], np.roll(x, -1, 1), np.roll(y, -1, 1))
    faces = [f.tolist() for f in F]
    if hata_mesh.layout(mat) in hata_mesh.STRIPS:
        mid, half, tile, grain, shift = strips(mat, (a.name, key), n * 4)
        mid, half, shift = (np.repeat(v.reshape(n, 4), 2, 1) for v in (mid, half, shift))
        wide = np.repeat(np.stack([H, W, H, W], 1), 2, 1) / 2 / tile
        fit = np.minimum(1.0, half / np.maximum(wide, 1e-6))
        u0, u1 = mid + across / tile * fit, mid + after / tile * fit
        v0, v1 = shift, shift + length[:, None] / tile
        uv = np.stack([np.stack([u0, v0], -1), np.stack([u1, v0], -1), np.stack([u1, v1], -1), np.stack([u0, v1], -1)], 2)
        uv = (uv if grain == 1 else uv[..., ::-1]).reshape(-1, 2)
    else:
        tile, shift = hata_mesh.TILES.get(hata_mesh.layout(mat), 1.0), g.random((n, 1, 2))
        uv = np.stack([np.stack([across, 0 * across], -1), np.stack([after, 0 * after], -1), np.stack([after, 0 * after + length[:, None]], -1), np.stack([across, 0 * across + length[:, None]], -1)], 2) / tile
        uv = (uv + shift[:, :, None]).reshape(-1, 2)
    caps = []
    for want, first, order in ((ends[0], 0, -1), (ends[1], 8, 1)):
        if want:
            for s in range(n):
                faces.append([s * 16 + first + q for q in range(8)][::order])
                m = float(np.atleast_1d(mid.reshape(n, -1)[s])[0]) if hata_mesh.layout(mat) in hata_mesh.STRIPS else 0.5
                c = np.stack([x[s] * 0.35, y[s] * 0.35], -1)[::order]
                caps.append(c + ([m, 0.3] if hata_mesh.layout(mat) not in hata_mesh.STRIPS or hata_mesh.STRIPS[hata_mesh.layout(mat)]["axis"] == 1 else [0.3, m]))
    tones = g.uniform(0.2, 0.8, n) if tone is None else np.broadcast_to(np.asarray(tone, float), n)
    a.add(V, faces, np.concatenate([uv] + caps), mat, tone=np.repeat(tones, 16), dirt=dirt, moss=moss)


def planks(a, place, u0, u1, z0, z1, mat, key, wide=(0.14, 0.26), thick=0.016, gap=0.003, upright=True, tone=(0.25, 0.75), d=0.0, uneven=0.004):
    """Boards side by side on a wall: place(u, z, d) puts metres along the wall, height and depth in front of it into the room."""
    g = rng(a.name, key, "planks")
    lo, hi = (u0, u1) if upright else (z0, z1)
    edges = [lo]
    while edges[-1] < hi - wide[0] * 0.6:
        edges.append(edges[-1] + g.uniform(*wide))
    edges = lo + (np.array(edges) - lo) * (hi - lo) / (edges[-1] - lo)
    mid, n = (edges[:-1] + edges[1:]) / 2, len(edges) - 1
    deep = d + g.uniform(-uneven, uneven, n)
    end = g.uniform(-uneven, uneven, (2, n)) * 1.5
    if upright:
        P0, P1 = place(mid, z0 + end[0], deep), place(mid, z1 + end[1], deep)
    else:
        P0, P1 = place(u0 + 0 * mid, mid, deep), place(u1 + 0 * mid, mid, deep)
    out = unit(place(np.array([u0]), np.array([z0]), np.array([1.0])) - place(np.array([u0]), np.array([z0]), np.array([0.0])))[0]
    laths(a, P0, P1, np.diff(edges) - gap, thick, out, mat, key, 0.0025, g.uniform(*tone, n))


def coat(a, place, u0, u1, z0, z1, mat, key, tone=0.5, streaks=0.5, damp=0.3, step=0.16, rough=0.006, foot=0.0, soot=0.0):
    """One plain face of a plastered wall: uneven, streaked by rain from under the eaves, damp at its foot. place(u, z, d) puts metres along the wall, height and depth into
    the room; foot: height of the ground. All of it is soft, because Nanite keeps no pattern of the vertex colours; where plaster fell off or mud sticks it is weathered()."""
    g = rng(a.name, key, "coat")
    seat = g.uniform(0, 80, 3)
    n, m = max(2, int(round((u1 - u0) / step))), max(2, int(round((z1 - z0) / (step * 1.5))))
    U, Z = np.meshgrid(np.linspace(u0, u1, n + 1), np.linspace(z0, z1, m + 1), indexing="ij")
    Q = np.stack([U, Z, 0 * U], -1) + seat
    big, mid = fbm(Q, 0.9, 3, 3), fbm(Q, 3.2, 2, 5)
    x = np.stack([U, 0 * U, 0 * U], -1) + seat
    run = np.clip(noise(x, 3.1, 41) * 1.2, 0, 1)
    reach = (z1 - z0) * (0.25 + 0.75 * np.clip(0.5 + noise(x, 1.7, 43), 0, 1))
    shown = tone + 0.10 * big + 0.05 * mid - streaks * run * smoothstep(1.0, 0.0, (z1 - Z) / reach) * 0.55
    shown = shown - damp * smoothstep(0.75, 0.0, Z - foot + 0.25 * big) * 0.6 - soot * smoothstep(z0 + 0.4 * (z1 - z0), z1, Z + 0.3 * mid)
    D = rough * (1.1 * big + 0.7 * mid) * smoothstep(0.0, 0.07, np.minimum(U - u0, u1 - U))          # faces meet at their edges
    ribbon(a, place(U, Z, D), mat, np.clip(shown, 0.03, 1), uv=np.stack([U, Z], -1) / hata_mesh.TILES[hata_mesh.layout(mat)] + g.random(2))


def weathered(a, place, u0, u1, z0, z1, mat, key, squares, part=None, tone=0.52, begin=0.0, span=2.0, step=0.28, rough=0.006, rows=None, keep=None):
    """One face of a wall that wears a square of the sheet T_TownCoat every `span` metres, counted from `begin`: mud at its foot, shells that fell off, streaks. squares: their numbers one
    after the other, ~k for one seen in a mirror; all have the same edge, so that walls of any order join without a line, and tone and depth are at rest there too.
    part: from which to which height of the sheet (metres, 0 the ground, 2 the eaves) this face shows; u0 and u1 may be functions of the height; rows: heights that the grid needs."""
    low, high = part or (z0, z1)
    z = np.linspace(z0, z1, max(2, int(round((z1 - z0) / step))) + 1) if rows is None else np.asarray(rows, float)
    ends = [np.broadcast_to(np.asarray(u(z) if callable(u) else u, float), z.shape) for u in (u0, u1)]
    joints = begin + span * np.arange(math.floor((ends[0].min() - begin) / span) - 1, math.ceil((ends[1].max() - begin) / span) + 2)
    knots = [ends[0]] + [np.full(z.shape, j) for j in joints if ends[0].max() + 0.02 < j < ends[1].min() - 0.02] + [ends[1]]
    seat = rng(a.name, key, "weathered").uniform(0, 80, 3)
    V, T, F, uv, count = [], [], [], [], 0
    for left, right in zip(knots[:-1], knots[1:]):
        n = max(1, int(round(float((right - left).max()) / step)))
        U = left + (right - left) * np.linspace(0, 1, n + 1)[:, None]
        Z = np.broadcast_to(z, U.shape)
        Q = np.stack([U, Z, 0 * U], -1) + seat
        rest = smoothstep(0.0, 0.5, np.minimum(U - ends[0], ends[1] - U))
        big = fbm(Q, 0.9, 3, 3)
        V.append(place(U, Z, rough * rest * (1.1 * big + 0.7 * fbm(Q, 3.2, 2, 5))).reshape(-1, 3))
        T.append(((tone(Z) if callable(tone) else tone) + 0.09 * rest * big).reshape(-1))
        number = int(math.floor((float((left + right).mean()) / 2 - begin) / span))
        pick, s = squares[number % len(squares)], (U - begin) / span - number
        pick, s = (~pick, 1 - s) if pick < 0 else (pick, s)
        t = np.clip(low + (Z - z0) * (high - low) / (z1 - z0), 0.006, 1.992) / 2
        S = np.stack([(np.clip(s, 0, 1) + pick % 2) / 2, (t + pick // 2) / 2], -1).reshape(-1, 2)
        i, j = np.meshgrid(np.arange(n), np.arange(len(z) - 1), indexing="ij")
        q = np.stack([i * len(z) + j, (i + 1) * len(z) + j, (i + 1) * len(z) + j + 1, i * len(z) + j + 1], -1).reshape(-1, 4)
        if keep is not None:
            q = q[keep(U.reshape(-1)[q].mean(1), Z.reshape(-1)[q].mean(1))]
        uv.append(S[q].reshape(-1, 2))
        F.append(q + count)
        count += len(V[-1])
    V, F = np.concatenate(V), np.concatenate(F)
    _, first, back = np.unique(np.round(V * 1e5), axis=0, return_index=True, return_inverse=True)          # neighbours share the points of their joint
    F = back.reshape(-1)[F]
    used, F = np.unique(F, return_inverse=True)
    a.add(V[first][used], F.reshape(-1, 4), np.concatenate(uv), mat, tone=np.clip(np.concatenate(T)[first][used], 0.03, 1))


def casket(a, corners, mat, tone=0.3):
    """A closed box from its eight corners: four of one end, then the four of the other in the same order. For sheets of which one sees the edges."""
    P = np.asarray(corners, float).reshape(8, 3)
    F = [[0, 1, 2, 3], [4, 5, 6, 7]] + [[k, (k + 1) % 4, 4 + (k + 1) % 4, 4 + k] for k in range(4)]
    F = [f if np.cross(P[f[1]] - P[f[0]], P[f[2]] - P[f[1]]) @ (P[f].mean(0) - P.mean(0)) > 0 else f[::-1] for f in F]
    a.add(P, F, np.tile([[0.05, 0.1], [0.07, 0.1], [0.07, 0.4], [0.05, 0.4]], (6, 1)), mat, tone=tone)


def bead(a, points, r, mat, key, tone=0.55, foot=None, splash=0.34):
    """A rounded edge where two plastered walls meet, worn by hands and shoulders. foot: height of the ground, for the mud."""
    points = [np.asarray(p, float) for p in points]
    n = max(4, int(np.linalg.norm(points[-1] - points[0]) / 0.07))
    t, s = np.linspace(0, 1, n + 1), np.linspace(0, 1, len(points))
    P = np.stack([np.interp(t, s, [p[k] for p in points]) for k in range(3)], -1)
    g = rng(a.name, key, "bead")
    Q = P * [0, 0, 1] + g.uniform(0, 50)
    tube(a, P, r * (1 + 0.10 * noise(Q, 3.0, 3) - 0.16 * smoothstep(0.35, 0.7, noise(Q, 5.0, 5))), mat, (key, "bead"), 9, caps=(True, True), tone=tone)
    V, mask = a.V[-1], a.mask[-1]
    if foot is not None:
        up = (V[:, 2] - foot) / splash
        mask[:, 0] = 0.55 * smoothstep(1.15, 0.30, up + 0.3 * noise(V * [0, 0, 1] + 7, 6.0, 4))


def wall_at(origin, along, out):
    """place(u, z, d) of a straight wall: u metres along, z metres high, d metres outwards."""
    origin, along, out = (np.asarray(v, float) for v in (origin, along, out))

    def place(u, z, d):
        u, z, d = np.broadcast_arrays(np.asarray(u, float), np.asarray(z, float), np.asarray(d, float))
        return origin + u[..., None] * along + d[..., None] * out + z[..., None] * np.array([0, 0, 1.0])
    return place


def cobble(a, centre, size, key, mat="TownCobble", res=5, rot=0.0, tone=None, **more):
    """A stone from the river, rolled round."""
    g = rng(a.name, key, "cobble")
    rock(a, centre, size, mat, key, (res, 3, 2), cuts=3, rough=0.05, rot=rot, tone=g.uniform(0.3, 0.85) if tone is None else tone, **more)


def footing(a, x, y, key, size=0.30, top=0.07):
    """The flat stone that a post stands on."""
    g = rng(a.name, key, "footing")
    cobble(a, (x + g.uniform(-.02, .02), y + g.uniform(-.02, .02), top - 0.09), (size * g.uniform(1.0, 1.25), size * g.uniform(0.95, 1.15), 0.18), ("foot", key), "Stone", 5, g.uniform(0, 3), 0.4)


def soil(a, height=0.30, strength=0.55, start=0):
    """Mud on the lower end of wood, stone and tubs; weathered() walls have theirs already."""
    painted = {k for k, m in enumerate(a.mats) if m in ("TownCoat", "TownEarth")}
    skip, at = np.zeros(a.count, bool), 0
    for f, m in zip(a.faces, a.mat):
        if m in painted:
            skip[list(f)] = True
    for i, (V, mask) in enumerate(zip(a.V, a.mask)):
        take = ~skip[at:at + len(V)]
        at += len(V)
        if i >= start:
            edge = height * (0.75 + 0.6 * noise(V, 3.0, 5))
            red = strength * smoothstep(edge, 0.0, V[:, 2])
            mask[take, 0] = np.maximum(mask[take, 0], red[take])


def mossy(a, amount=0.35, start=0, freq=1.1, mats=("TownShake", "TownTile", "TownCobble", "Stone"), low=0.05):
    """Moss in patches on what looks up; Asset.build() keeps it to such faces."""
    kinds = {k for k, m in enumerate(a.mats) if m in mats}
    take, at = np.zeros(a.count, bool), 0
    for f, m in zip(a.faces, a.mat):
        if m in kinds:
            take[list(f)] = True
    for i, (V, mask) in enumerate(zip(a.V, a.mask)):
        mine = take[at:at + len(V)]
        at += len(V)
        if i >= start and mine.any():
            mask[mine, 1] = np.maximum(mask[mine, 1], (amount * smoothstep(low, 0.6, fbm(V, freq, 3, 9)))[mine])


def sag(a, start, amount=0.02, freq=0.45):
    """An old roof is not a plane."""
    seat = rng(a.name, "sag").uniform(0, 40, 3)
    for i in range(start, len(a.V)):
        V = a.V[i]
        a.V[i] = V + np.array([0, 0, 1.0]) * (amount * fbm(V * [1, 1, 0] + seat, freq, 2, 3))[:, None]


# Roofs -------------------------------------------------------------------------------------------------------------------
def slope_at(ridge, along, down, pitch):
    """place(u, s, d) of a roof slope: u metres along the ridge, s metres down the slope, d metres off it. pitch: rise per metre. Returns also its outward normal."""
    ridge, along, flat = np.asarray(ridge, float), np.asarray(along, float), np.asarray(down, float)
    c = 1 / math.hypot(1, pitch)
    way, off = flat * c - np.array([0, 0, pitch * c]), flat * pitch * c + np.array([0, 0, c])

    def place(u, s, d):
        u, s, d = np.broadcast_arrays(np.asarray(u, float), np.asarray(s, float), np.asarray(d, float))
        return ridge + u[..., None] * along + s[..., None] * way + d[..., None] * off
    return place, off


def shakes(a, place, off, u0, u1, run, key, mat="TownShake", exposed=0.30, long=0.66, wide=(0.10, 0.22), new=0.05, lost=0.012, base=0.0):
    """Split boards laid loose in courses from the eaves up, as on the roofs of a town then (toribuki). Some are new, a few are gone or have slipped."""
    g = rng(a.name, key, "shakes")
    rows = max(2, int(math.ceil((run - 0.10) / exposed)))
    O, L, W, T, slip, yaw = [], [], [], [], [], []
    for r in range(rows):
        s1 = run - r * exposed
        u = u0
        while u < u1 - 0.03:
            w = min(g.uniform(*wide), u1 - u)
            w = u1 - u if u1 - u - w < 0.06 else w
            if g.random() > lost or r == 0:
                O.append((u + w / 2, s1))
                W.append(w - g.uniform(0.003, 0.012))
                L.append(min(long, s1 + 0.02))
                T.append(g.uniform(0.010, 0.020))
                slip.append(g.uniform(-0.02, 0.03) + (g.uniform(0.04, 0.10) if g.random() < 0.03 else 0))
                yaw.append(g.normal(0, 0.012))
            u += w
    O, L, W, T, slip, yaw = (np.array(v, float) for v in (O, L, W, T, slip, yaw))
    n = len(O)
    t = np.array([0.0, 0.5, 1.0])                                    # from the lower end up; the lower end lies on two courses, the upper one on the laths
    s = (O[:, 1] + slip)[:, None] - t[None] * L[:, None]
    lift = base + 0.044 * (1 - t[None]) + 0.012 + g.uniform(-0.004, 0.006, (n, 1)) + g.uniform(-0.006, 0.010, (n, 1)) * np.sin(math.pi * t)[None]
    twist = g.uniform(-0.008, 0.008, (n, 1)) * (1 - t[None])
    u = O[:, 0][:, None] + yaw[:, None] * (t[None] - 0.5) * L[:, None]
    left, right = np.clip(u - W[:, None] / 2, u0, u1), np.clip(u + W[:, None] / 2, u0, u1)
    top = np.stack([place(left, s, lift + T[:, None] / 2 + twist), place(right, s, lift + T[:, None] / 2 - twist)], 2)          # boards, places along, side
    under = np.stack([place(left, s, lift - T[:, None] / 2 + twist), place(right, s, lift - T[:, None] / 2 - twist)], 2)
    V = np.concatenate([top.reshape(n, 6, 3), under.reshape(n, 6, 3)], 1)            # 0..5 above (left, right by place), 6..11 below
    faces = np.array([[0, 1, 3, 2], [2, 3, 5, 4], [6, 7, 1, 0], [8, 6, 0, 2], [10, 8, 2, 4], [7, 9, 3, 1], [9, 11, 5, 3]])
    c = np.cross(V[0, 1] - V[0, 0], V[0, 3] - V[0, 0])
    faces = faces if c @ off > 0 else faces[:, ::-1]
    F = (faces[None] + np.arange(n)[:, None, None] * 12).reshape(-1, 4)
    middle, half, tile, _, shift = strips(mat, (a.name, key), n)
    fit = np.minimum(half, W / 2 / tile)
    v = shift[:, None] + t[None] * L[:, None] / tile
    sheet = np.stack([np.stack([np.broadcast_to((middle + d * fit)[:, None], v.shape), v], -1) for d in (-1, 1)], 2).reshape(n, 6, 2)
    edge = sheet.copy()
    edge[..., 1] += 0.012
    edge[..., 0] = middle[:, None] + (edge[..., 0] - middle[:, None]) * 0.82
    uv = np.concatenate([sheet, edge], 1).reshape(-1, 2)
    weather = 0.5 + 0.30 * fbm(place(O[:, 0], O[:, 1], 0 * L), 0.55, 3, 8)
    tone = np.clip(weather + g.uniform(-0.24, 0.24, n), 0.05, 0.98)
    fresh = g.random(n) < new
    tones = np.repeat(tone[:, None], 12, 1)
    tones[:, [0, 1, 6, 7]] -= 0.10                                   # the lower ends stay wet longest
    for pick, look in ((~fresh, mat), (fresh, "TownWoodNew")):
        if pick.any():
            which = np.nonzero(pick)[0]
            G = (faces[None] + np.arange(len(which))[:, None, None] * 12).reshape(-1, 4)
            own = uv.reshape(n, 12, 2)[which].reshape(-1, 2)
            a.add(V[which].reshape(-1, 3), G, own[G.reshape(-1)], look, tone=np.clip(tones[which], 0.03, 1).reshape(-1))


def weights(a, place, u0, u1, rows, key, every=0.75, pole=0.032, lift=0.075, size=(0.17, 0.30), bamboo_poles=False):
    """Poles along the slope at these distances from the ridge, and stones from the river that hold them down."""
    g = rng(a.name, key, "weights")
    for r, s in enumerate(rows):
        ends = u0 + g.uniform(-0.0, 0.10), u1 - g.uniform(0.0, 0.10)
        p0, p1 = place(np.array(ends[0]), np.array(s + g.uniform(-.03, .03)), np.array(lift + pole)), place(np.array(ends[1]), np.array(s + g.uniform(-.03, .03)), np.array(lift + pole))
        if bamboo_poles:
            hata_mesh.bamboo(a, p0, p1, pole * 0.85, pole * 0.7, (key, "pole", r), sides=(8, 6, 4), mat="TownBamboo", bow=0.004)
        else:
            log(a, p0, p1, pole * g.uniform(0.85, 1.1), pole * g.uniform(0.7, 0.95), "TownWood", (key, "pole", r), sides=(8, 6, 4), seg=0.45, bow=0.008, tone=g.uniform(0.45, 0.8))
        u = u0 + g.uniform(0.18, 0.42)
        k = 0
        while u < u1 - 0.14:
            w = g.uniform(*size)
            h = w * g.uniform(0.5, 0.72)
            shift = -(pole + w * 0.36)                                # it lies above the pole, which keeps it from rolling
            at = place(np.array(u), np.array(s + shift), np.array(lift + h * 0.34))
            cobble(a, at, (w * g.uniform(1.0, 1.3), w * g.uniform(0.85, 1.05), h), (key, "stone", r, k), res=4, rot=g.uniform(0, 3.1))
            u += every * g.uniform(0.62, 1.4)
            k += 1


def ridge_boards(a, ridge, along, half, pitch, key, lift=0.06):
    """Two boards lean against each other over the ridge; a pole and stones or straw rope hold them."""
    g = rng(a.name, key, "ridge")
    ridge, along = np.asarray(ridge, float), np.asarray(along, float)
    flat = np.cross(along, [0, 0, 1.0])
    c = 1 / math.hypot(1, pitch)
    count = max(1, int(round(2 * half / 2.0)))
    cuts = np.linspace(-half, half, count + 1)
    for s in (-1, 1):
        off = s * flat * pitch * c + np.array([0, 0, c])
        way = s * flat * c - np.array([0, 0, pitch * c])
        for k in range(count):
            p = ridge + off * (lift + 0.030 + 0.006 * (s > 0)) + way * 0.10
            timber(a, p + along * (cuts[k] + 0.004), p + along * (cuts[k + 1] - 0.004), 0.24, 0.022, "TownShake", (key, "cap", s, k), up=off, bevel=0.004, wear=0.004, bow=0.002, seg=0.5, tone=g.uniform(0.3, 0.75))
    top = ridge + [0, 0, lift + 0.075]
    log(a, top - along * (half - 0.05), top + along * (half - 0.08), 0.042, 0.036, "TownWood", (key, "log"), sides=(9, 6, 4), seg=0.5, bow=0.004, tone=0.55)
    for k, u in enumerate(np.linspace(-half + 0.35, half - 0.35, max(2, int(half * 1.6)))):
        u = u + g.uniform(-0.1, 0.1)
        across = [ridge + along * (u + 0.012 * t) + s * flat * w + [0, 0, z] for t, (s, w, z) in enumerate(((-1, 0.21, lift - 0.075 * 1), (-1, 0.14, lift + 0.035), (-1, 0.05, lift + 0.11), (1, 0.0, lift + 0.125), (1, 0.05, lift + 0.11), (1, 0.14, lift + 0.035), (1, 0.21, lift - 0.075)))]
        rope(a, across, 0.009, (key, "tie", k))


def board_roof(a, ridge, along, half, runs, pitch, key, inner=None, poles=(0.24, 0.55, 0.86), every=0.75, rafters=0.33, verge=True, bamboo_poles=False, exposed=0.30, new=0.05):
    """A gabled roof of loose boards. ridge: middle of the ridge at the upper side of the rafters; along: its direction; half: half its length;
    runs: length of both slopes; inner: how far down each slope the wall stands, from there on one sees the rafters from below."""
    g = rng(a.name, key, "roof")
    start = len(a.V)
    ridge, along = np.asarray(ridge, float), np.asarray(along, float)
    flat = np.cross(along, [0, 0, 1.0])
    for s, run, wall in zip((1, -1), runs, inner):
        way = flat * s
        place, off = slope_at(ridge, along, way, pitch)
        u = np.linspace(-half + 0.06, half - 0.06, max(2, int(round(2 * half / rafters))) + 1)
        top, low = max(0.05, wall - 0.35), run - 0.03
        laths(a, place(u, top, -0.034), place(u, low, -0.034), 0.055, 0.066, off, "TownWood", (key, "rafter", s), 0.005, g.uniform(0.15, 0.5, len(u)), ends=(False, True))
        count = max(2, int(round((low - top) / 0.21)))
        cuts = np.linspace(top, low + 0.05, count + 1)
        mids = (cuts[:-1] + cuts[1:]) / 2
        laths(a, place(0 * mids - half + 0.02, mids, 0.008), place(0 * mids + half - 0.02, mids, 0.008), np.diff(cuts) - 0.004, 0.014, off, "TownWoodDark", (key, "sheet", s), 0.001, g.uniform(0.25, 0.6, count))
        P = np.stack([place(np.array([-half + 0.02, half - 0.02]), np.array(q), np.array(0.013)) for q in (0.0, run - 0.02)])
        F = [(0, 1, 3, 2)] if np.cross(P[0, 1] - P[0, 0], P[1, 1] - P[0, 0]) @ off > 0 else [(0, 2, 3, 1)]
        a.add(P.reshape(-1, 3), F, np.array([[0.05, 0.1], [0.06, 0.1], [0.06, 0.2], [0.05, 0.2]]), "TownWoodDark", tone=0.1)
        a.add(P.reshape(-1, 3) - off * 0.002, [F[0][::-1]], np.array([[0.05, 0.1], [0.06, 0.1], [0.06, 0.2], [0.05, 0.2]]), "TownWoodDark", tone=0.1)
        shakes(a, place, off, -half, half, run + 0.05, (key, "boards", s), base=0.014, exposed=exposed, new=new)
        weights(a, place, -half, half, [run * p for p in poles], (key, "weights", s), every=every, bamboo_poles=bamboo_poles)
        if verge:
            for e in (-1, 1):
                p0, p1 = place(np.array(e * (half - 0.016)), np.array(0.0), np.array(-0.045)), place(np.array(e * (half - 0.016)), np.array(run + 0.01), np.array(-0.045))
                timber(a, p0, p1, 0.028, 0.15, "TownWood", (key, "verge", s, e), up=off, bevel=0.005, wear=0.003, bow=0.002, seg=0.5, tone=g.uniform(0.35, 0.6))
    ridge_boards(a, ridge, along, half, pitch, (key, "cap"))
    sag(a, start, 0.022)
    return start


# Houses ------------------------------------------------------------------------------------------------------------------
BAY, POST, PLATE, PITCH, EAVE, DEEP = 1.90, 0.13, 2.45, 0.36, 1.10, 5.0          # metres; a house of n bays stands in a cell of 2n metres


def bays(count):
    return (np.arange(count + 1) - count / 2) * BAY


def upright(a, x, y, top, key, size=POST, mat="TownWood", foot=0.06, tone=None):
    footing(a, x, y, key, size + 0.17, foot + 0.02)
    timber(a, (x, y, foot), (x, y, top), size, size, mat, ("post", key), up=(0, -1, 0), bevel=0.010, wear=0.004, bow=0.002, seg=0.35, tone=tone)


def side_wall(a, place, length, posts, key, gable=None, skirt=0.86, mat="TownEarth", vent=False, tone=0.5):
    """A wall of clay between posts, boards against the rain below, seen from outside. gable(u) is the height of the roof above the wall plate."""
    g = rng(a.name, key, "side")
    begin = g.uniform(0, 2)                                  # an earthen wall with a finer coat, the straw shows where that fell off; behind the boards there is nothing to see
    weathered(a, place, 0, length, skirt - 0.04, PLATE - 0.02, mat, (key, "clay"), g.permutation([0, 1, 2, ~0, ~1, ~2]).tolist(), (0.55, 2.0), tone, begin=begin)
    put = lambda u, z, d: np.array(place(np.array(float(u)), np.array(float(z)), np.array(float(d))))
    out = put(0, 0, 1) - put(0, 0, 0)
    for k, u in enumerate(posts):
        timber(a, put(u, 0.05, -0.030), put(u, PLATE - 0.02, -0.030), 0.12, 0.12, "TownWood", (key, "post", k), up=out, bevel=0.008, wear=0.003, bow=0.002, seg=0.4)
    timber(a, put(-0.02, 0.08, 0.0), put(length + 0.02, 0.08, 0.0), 0.13, 0.13, "TownWoodDark", (key, "sill"), bevel=0.010, wear=0.004, seg=0.5, tone=0.3)
    timber(a, put(0, PLATE - 0.09, -0.025), put(length, PLATE - 0.09, -0.025), 0.13, 0.16, "TownWood", (key, "plate"), bevel=0.010, wear=0.004, seg=0.5)
    timber(a, put(0, 1.62, 0.012), put(length, 1.62, 0.012), 0.024, 0.095, "TownWood", (key, "rail"), bevel=0.005, wear=0.002, seg=0.5)
    if skirt:
        planks(a, place, 0.02, length - 0.02, 0.14, skirt, "TownWood", (key, "skirt"), d=0.030, tone=(0.2, 0.7), uneven=0.005)
        timber(a, put(0, skirt + 0.01, 0.045), put(length, skirt + 0.01, 0.045), 0.045, 0.055, "TownWood", (key, "cover"), bevel=0.006, wear=0.002, seg=0.5, tone=0.5)
        timber(a, put(0, 0.45, 0.048), put(length, 0.45, 0.048), 0.022, 0.045, "TownWood", (key, "batten"), bevel=0.004, wear=0.002, seg=0.5, tone=0.4)
    if gable is not None:
        high = max(float(gable(u)) for u in np.linspace(0, length, 41))
        tilted = lambda u, z, d: place(u, PLATE - 0.02 + (np.asarray(z, float) - PLATE + 0.02) * gable(np.asarray(u, float)) / high, d)
        coat(a, tilted, 0, length, PLATE - 0.02, PLATE - 0.02 + high, "TownClay", (key, "gable"), tone, foot=-3, streaks=0.15, damp=0)
        lines = np.linspace(0, length, 9)                       # its inner side, for when the roof has faded
        P = np.stack([place(lines, PLATE - 0.02 + gable(lines), 0.004), place(lines, PLATE - 0.02 + gable(lines), -0.095)], 1)
        ribbon(a, P, "TownWoodDark", 0.2)
        P = np.stack([place(lines, 0 * lines + PLATE - 0.05, -0.09), place(lines, PLATE - 0.03 + gable(lines), -0.09)], 1)
        ribbon(a, P, "TownWoodDark", 0.12, flip=True)
        mid = length / 2 if gable(length / 2) > high * 0.9 else length * 0.5
        for k, u in enumerate((mid - 1.25, mid, mid + 1.25)):
            timber(a, put(u, PLATE, -0.028), put(u, PLATE + float(gable(u)) - 0.02, -0.028), 0.11, 0.11, "TownWood", (key, "king", k), up=out, bevel=0.008, wear=0.003, seg=0.5)
        if vent:                                             # the smoke of the hearth leaves here
            z = PLATE + 0.36
            timber(a, put(mid + 0.08, z - 0.03, 0.02), put(mid + 0.72, z - 0.03, 0.02), 0.05, 0.05, "TownWood", (key, "vent0"), bevel=0.005)
            timber(a, put(mid + 0.08, z + 0.25, 0.02), put(mid + 0.72, z + 0.25, 0.02), 0.05, 0.05, "TownWood", (key, "vent1"), bevel=0.005)
            P = np.stack([put(mid + 0.09, z, 0.012), put(mid + 0.71, z, 0.012), put(mid + 0.71, z + 0.23, 0.012), put(mid + 0.09, z + 0.23, 0.012)])
            a.add(P, [(0, 1, 2, 3)], P[:, 1:] * 0.1 + 0.05, "TownWoodDark", tone=0.02)
            u = np.linspace(mid + 0.13, mid + 0.67, 8)
            laths(a, place(u, z, 0.022), place(u, z + 0.23, 0.022), 0.03, 0.02, out, "TownWood", (key, "vent"), tone=0.4)


def paper_window(a, place, u0, u1, z0, z1, key, mat="TownPaper", bars=0.078, deep=0.055, thick=0.030, rails=2, split=2, tone=0.5):
    """A lattice before sliding screens. The paper is one sheet of the texture for the whole window, so that at night it is brightest where the lamp stands."""
    put = lambda u, z, d: np.array(place(np.array(float(u)), np.array(float(z)), np.array(float(d))))
    out = put(0, 0, 1) - put(0, 0, 0)
    n = 6
    U, Z = np.meshgrid(np.linspace(u0, u1, n + 1), np.linspace(z0, z1, n + 1), indexing="ij")
    P = place(U, Z, 0 * U - 0.062 + 0.004 * noise(np.stack([U, Z, 0 * U], -1), 2.0, 3))
    uv = np.stack([(U - u0) / (u1 - u0), (Z - z0) / (z1 - z0)], -1)
    ribbon(a, P, mat, tone, uv=uv)
    back = np.stack([put(u0, z0, -0.10), put(u1, z0, -0.10), put(u1, z1, -0.10), put(u0, z1, -0.10)])
    a.add(back, [(0, 1, 2, 3)], back[:, ::2] * 0.1, "TownWoodDark", tone=0.02)
    g = rng(a.name, key, "window")
    edge = np.linspace(u0, u1, split + 1)
    for k in range(split):                                   # the frames of the screens and the thin bars that carry the paper
        d = -0.045 + 0.012 * (k % 2)
        x = np.array([edge[k] + 0.016, edge[k + 1] - 0.016])
        laths(a, place(x, z0, d), place(x, z1, d), 0.032, 0.026, out, "TownWoodDark", (key, "stile", k), tone=0.35, ends=(False, False))
        z = np.array([z0 + 0.018, z1 - 0.018])
        laths(a, place(0 * z + edge[k], z, d), place(0 * z + edge[k + 1], z, d), 0.034, 0.024, out, "TownWoodDark", (key, "head", k), tone=0.35, ends=(False, False))
        z = np.linspace(z0, z1, 6)[1:-1]
        laths(a, place(0 * z + edge[k], z, -0.052), place(0 * z + edge[k + 1], z, -0.052), 0.010, 0.014, out, "TownWoodDark", (key, "bar", k), 0.001, tone=0.35, ends=(False, False))
        x = np.linspace(edge[k], edge[k + 1], 4)[1:-1]
        laths(a, place(x, z0, -0.052), place(x, z1, -0.052), 0.010, 0.012, out, "TownWoodDark", (key, "barv", k), 0.001, tone=0.35, ends=(False, False))
    if bars:
        x = np.linspace(u0, u1, int(round((u1 - u0) / bars)) + 1)[1:-1]
        laths(a, place(x, z0, 0.018 + g.uniform(-.002, .002, len(x))), place(x, z1, 0.018 + g.uniform(-.002, .002, len(x))), thick, deep, out, "TownWood", (key, "lattice"), 0.004, g.uniform(0.25, 0.7, len(x)), ends=(False, False))
        for r in range(rails):
            z = z0 + (z1 - z0) * (r + 1) / (rails + 1)
            laths(a, [put(u0, z, 0.008)], [put(u1, z, 0.008)], 0.030, 0.018, out, "TownWood", (key, "rail", r), tone=0.4, ends=(False, False))


def board_door(a, place, u0, u1, z0, z1, key, d=0.0, battens=7, mat="TownWood", face=1):
    """A heavy door of upright boards with battens across, as it slides before an opening."""
    put = lambda u, z, e: np.array(place(np.array(float(u)), np.array(float(z)), np.array(float(e))))
    out = put(0, 0, 1) - put(0, 0, 0)
    g = rng(a.name, key, "door")
    planks(a, place, u0 + 0.03, u1 - 0.03, z0 + 0.03, z1 - 0.03, mat, (key, "boards"), wide=(0.16, 0.24), thick=0.022, d=d, tone=(0.3, 0.6), uneven=0.002)
    for k, u in enumerate((u0 + 0.03, u1 - 0.03)):
        timber(a, put(u, z0, d + 0.004), put(u, z1, d + 0.004), 0.065, 0.045, mat, (key, "stile", k), up=out, bevel=0.005, wear=0.002, bow=0, seg=0.5, tone=0.4)
    z = np.linspace(z0 + 0.035, z1 - 0.035, battens)
    laths(a, place(0 * z + u0 + 0.05, z, d + 0.020), place(0 * z + u1 - 0.05, z, d + 0.020), np.where((np.arange(battens) % (battens - 1)) == 0, 0.065, 0.038), 0.022, out, mat, (key, "battens"), 0.004, g.uniform(0.3, 0.6, battens), ends=(False, False))
    grip = u1 - 0.11
    timber(a, put(grip, z0 + 0.80, d + 0.040), put(grip, z0 + 1.02, d + 0.040), 0.030, 0.026, "TownWoodDark", (key, "grip"), up=out, bevel=0.006, seg=0.5, tone=0.7)


def shell_room(a, x0, x1, deep, floor, key, dark=0.42, ceiling=2.36, back="boards"):
    """What one sees of a room through an open front: its three walls, floor and ceiling, in the dark of a house without windows."""
    left, right, rear = wall_at((x0, 0.05, 0), (0, 1, 0), (1, 0, 0)), wall_at((x1, deep, 0), (0, -1, 0), (-1, 0, 0)), wall_at((x0, deep, 0), (1, 0, 0), (0, -1, 0))
    for side, place in (("l", left), ("r", right)):
        coat(a, place, 0, deep - 0.05, floor, ceiling, "TownClayOld", (key, "in", side), dark + 0.05, foot=floor, streaks=0, damp=0.1, step=0.25, soot=0.12)
    if back == "boards":
        P = rear(np.array([0.0, x1 - x0, x1 - x0, 0.0]), np.array([floor, floor, ceiling, ceiling]), -0.012)
        a.add(P, [(0, 1, 2, 3)], P[:, ::2] * 0.1, "TownWoodDark", tone=0.02)
        planks(a, rear, 0, x1 - x0, floor, ceiling, "TownWoodDark", (key, "rear"), wide=(0.20, 0.34), tone=(dark - 0.10, dark + 0.10))
        for k, z in enumerate((floor + 0.05, 1.35, ceiling - 0.05)):
            timber(a, rear(np.array(0.0), np.array(z), np.array(0.03)), rear(np.array(x1 - x0), np.array(z), np.array(0.03)), 0.05, 0.09, "TownWoodDark", (key, "rearrail", k), bevel=0.006, seg=0.8, tone=dark)
    over = wall_at((x0, deep, ceiling), (0, -1, 0), (0, 0, -1))
    P = np.array([[x0, 0.0, ceiling], [x0, deep, ceiling], [x1, deep, ceiling], [x1, 0.0, ceiling]])
    a.add(P, [(0, 1, 2, 3)], P[:, 1::-1] / 2.0, "TownWoodDark", tone=0.06)
    if floor > 0.15:
        lines = np.linspace(0.0, deep, max(2, int(round(deep / 0.26))) + 1)
        mids = (lines[:-1] + lines[1:]) / 2
        laths(a, np.stack([0 * mids + x0, mids, 0 * mids + floor - 0.015], -1), np.stack([0 * mids + x1, mids, 0 * mids + floor - 0.015], -1), np.diff(lines) - 0.003, 0.030, (0, 0, 1), "TownWoodDark", (key, "floor"), 0.002, rng(a.name, key, "fl").uniform(0.45, 0.8, len(mids)), ends=(False, False))
    else:
        P = np.array([[x0, 0.02, 0.03], [x1, 0.02, 0.03], [x1, deep, 0.03], [x0, deep, 0.03]])
        a.add(P, [(0, 1, 2, 3)], P[:, :2] / 1.3, "TownClayOld", tone=0.25)


def shitomi(a, x0, x1, z, key, reach=0.86, tilt=0.16, y=-0.02):
    """The upper half of a shutter, a lattice on boards, swung up under the eaves and held there by two iron hooks."""
    g = rng(a.name, key, "shitomi")
    way, up = np.array([0, -math.cos(tilt), math.sin(tilt)]), np.array([0, math.sin(tilt), math.cos(tilt)])
    at = lambda x, s, d: np.stack(np.broadcast_arrays(np.asarray(x, float), y + np.asarray(s, float) * way[1] + d * up[1], z + np.asarray(s, float) * way[2] + d * up[2]), -1)
    s = np.array([0.03, reach - 0.03])
    laths(a, at(0 * s + x0, s, 0), at(0 * s + x1, s, 0), 0.06, 0.045, up, "TownWoodDark", (key, "frame"), 0.005, 0.45)
    x = np.array([x0 + 0.03, x1 - 0.03])
    laths(a, at(x, 0.0, 0), at(x, reach, 0), 0.06, 0.045, up, "TownWoodDark", (key, "side"), 0.005, 0.45)
    edges = np.linspace(x0 + 0.05, x1 - 0.05, 8)
    mids = (edges[:-1] + edges[1:]) / 2
    laths(a, at(mids, 0.04, 0.012), at(mids, reach - 0.04, 0.012), np.diff(edges) - 0.003, 0.010, up, "TownWoodDark", (key, "board"), 0.001, g.uniform(0.3, 0.6, 7))
    x = np.linspace(x0 + 0.05, x1 - 0.05, 15)[1:-1]
    laths(a, at(x, 0.04, -0.010), at(x, reach - 0.04, -0.010), 0.020, 0.022, up, "TownWoodDark", (key, "grid"), 0.002, 0.5, ends=(False, False))
    s = np.linspace(0.04, reach - 0.04, 8)[1:-1]
    laths(a, at(0 * s + x0 + 0.05, s, -0.014), at(0 * s + x1 - 0.05, s, -0.014), 0.020, 0.018, up, "TownWoodDark", (key, "grid2"), 0.002, 0.5, ends=(False, False))
    for k, x in enumerate((x0 + 0.28, x1 - 0.28)):
        end = at(np.array(x), np.array(reach - 0.06), -0.03)
        tube(a, [end + [0, 0.05, 0.0], end + [0, 0.02, -0.02], end + [0, -0.02, -0.005], end + [0, -0.015, 0.05], end + [0, 0.0, 0.16]], 0.006, "IronForged", (key, "hook", k), 5)


def bench(a, x0, x1, y0, y1, z, key, legs=True, mat="TownWood"):
    """The shop front that is let down in the morning: a shelf of boards on two legs."""
    g = rng(a.name, key, "bench")
    lines = np.linspace(y0, y1, 4)
    mids = (lines[:-1] + lines[1:]) / 2
    for k, y in enumerate(mids):
        timber(a, (x0, y, z - 0.016), (x1, y, z - 0.016), lines[1] - lines[0] - 0.004, 0.032, mat, (key, "top", k), bevel=0.005, wear=0.003, bow=0.001, seg=0.3, tone=g.uniform(0.4, 0.7))
    for k, x in enumerate((x0 + 0.16, x1 - 0.16)):
        timber(a, (x, y0 + 0.03, z - 0.056), (x, y1 - 0.02, z - 0.056), 0.05, 0.045, mat, (key, "bearer", k), bevel=0.005, seg=0.4, tone=0.4)
        if legs:
            timber(a, (x, y0 + 0.09, 0.0), (x, y0 + 0.07, z - 0.075), 0.055, 0.055, mat, (key, "leg", k), up=(0, -1, 0), bevel=0.007, wear=0.003, seg=0.3, tone=0.4)
    if legs:
        timber(a, (x0 + 0.16, y0 + 0.085, 0.16), (x1 - 0.16, y0 + 0.085, 0.16), 0.03, 0.045, mat, (key, "stretch"), bevel=0.005, seg=0.4, tone=0.35)


def head_wall(a, front, x0, x1, z0, key, mat="TownClay", tone=0.5):
    """The strip of clay between a lintel and the wall plate."""
    coat(a, front, x0, x1, z0, PLATE - 0.12, mat, (key, "head"), tone, foot=-3, streaks=0.1, damp=0, step=0.2)


def lintel(a, x0, x1, z, key, h=0.10, d=0.0, w=0.12, tone=None, mat="TownWood"):
    timber(a, (x0, -d, z), (x1, -d, z), w, h, mat, (key, "lintel"), bevel=0.008, wear=0.003, bow=0.001, seg=0.4, tone=tone)


def lid(a, half, deep=DEEP):
    """The dark loft floor that one sees when the roof has faded."""
    lines = np.linspace(0.05, deep - 0.05, 12)
    mids = (lines[:-1] + lines[1:]) / 2
    laths(a, np.stack([0 * mids - half, mids, 0 * mids + PLATE - 0.05], -1), np.stack([0 * mids + half, mids, 0 * mids + PLATE - 0.05], -1), np.diff(lines) + 0.004, 0.03, (0, 0, 1), "TownWoodDark", "loft", 0.002, rng(a.name, "loft").uniform(0.08, 0.2, len(mids)), ends=(False, False))


def wings(a, half):
    """A board on each front corner, out to the edge of the cell: it shuts the gap to the next house, which is a hand wide."""
    for s in (-1, 1):
        x0, x1 = s * (half + 0.055), s * (half + 0.098)
        timber(a, ((x0 + x1) / 2, -0.005, 0.10), ((x0 + x1) / 2, -0.005, PLATE - 0.15), abs(x1 - x0), 0.15, "TownWood", ("wing", s), up=(0, -1, 0), bevel=0.006, wear=0.003, bow=0, seg=0.5, tone=0.4)


def body(a, count, sides=("TownEarth", "TownEarth"), key="body", gabled=True, deep=DEEP, vent=1):
    """Side walls, back wall and the posts of the front of a house with its ridge along the street."""
    x = bays(count)
    half = x[-1]
    top = lambda u: PITCH * np.minimum(u, deep - u)
    fine = (lambda u: top(np.asarray(u, float))) if gabled else None
    posts = np.linspace(0.0, deep, 4)[1:]
    side_wall(a, wall_at((half + 0.01, 0, 0), (0, 1, 0), (1, 0, 0)), deep, posts, (key, "right"), fine, mat=sides[1], vent=vent == 1)
    side_wall(a, wall_at((-half - 0.01, deep, 0), (0, -1, 0), (-1, 0, 0)), deep, deep - posts, (key, "left"), fine, mat=sides[0], vent=vent == -1)
    rear = wall_at((half, deep + 0.01, 0), (-1, 0, 0), (0, 1, 0))
    side_wall(a, rear, 2 * half, [0.0] + list(x[1:-1] + half) + [2 * half], (key, "back"), None, skirt=1.25, mat=sides[0])
    d0 = half - x[0] - 0.55 - 1.0
    board_door(a, rear, d0, d0 + 0.95, 0.10, 1.88, (key, "backdoor"), d=0.055)
    timber(a, rear(np.array(d0 - 0.35), np.array(1.93), np.array(0.07)), rear(np.array(d0 + 1.2), np.array(1.93), np.array(0.07)), 0.07, 0.07, "TownWood", (key, "backrail"), bevel=0.006, seg=0.4)
    for k, u in enumerate(x):
        upright(a, u, 0.0, PLATE - 0.13, (key, k), tone=rng(a.name, "front", k).uniform(0.35, 0.65))
    timber(a, (-half - 0.06, 0, PLATE - 0.075), (half + 0.06, 0, PLATE - 0.075), 0.14, 0.15, "TownWood", (key, "plate"), bevel=0.012, wear=0.004, bow=0.001, seg=0.35, tone=0.45)
    wings(a, half)
    lid(a, half)
    a.ucx_box((0, deep / 2, PLATE / 2), (2 * half + 0.14, deep + 0.16, PLATE))


def house_lattice(a):
    """Two bays, shut: a lattice before paper windows, and a heavy sliding door. A house of somebody who sells nothing."""
    crisp(a, 38)
    x = bays(2)
    front = wall_at((0, 0, 0), (1, 0, 0), (0, -1, 0))
    body(a, 2, key="a")
    l, r = x[0] + POST / 2, x[1] - POST / 2
    planks(a, front, l, r, 0.16, 0.72, "TownWood", "apron", d=0.0, tone=(0.3, 0.65))
    lintel(a, l, r, 0.45, "apronrail", 0.05, 0.022, 0.03, 0.4)
    lintel(a, l, r, 0.76, "sill", 0.09, 0.015, 0.15, 0.5)
    paper_window(a, front, l, r, 0.805, 1.93, "window")
    lintel(a, l - 0.01, r + 0.01, 1.98, "over", 0.10, 0.005, 0.13)
    head_wall(a, front, l, r, 2.03, "h1", tone=0.55)
    l, r = x[1] + POST / 2, x[2] - POST / 2
    lintel(a, l, r, 1.98, "over2", 0.10, 0.02, 0.15)
    head_wall(a, front, l, r, 2.03, "h2", tone=0.5)
    mid = r - 0.52                                            # a narrow strip of clay beside the door
    timber(a, (mid, 0, 0.05), (mid, 0, 1.94), 0.09, 0.09, "TownWood", "jamb", up=(0, -1, 0), bevel=0.007, seg=0.4)
    weathered(a, front, mid + 0.04, r, 0.10, 1.94, "TownEarth", "strip", (1,), tone=0.5, begin=mid - 0.6)
    board_door(a, front, l + 0.01, mid - 0.03, 0.09, 1.93, "door", d=0.035)
    P = np.array([[l, 0.03, 0.05], [mid, 0.03, 0.05], [mid, 0.03, 1.95], [l, 0.03, 1.95]])
    a.add(P, [(0, 1, 2, 3)], P[:, ::2] * 0.1, "TownWoodDark", tone=0.03)
    timber(a, (x[0], 0.0, 0.075), (x[2], 0.0, 0.075), 0.15, 0.13, "TownWoodDark", "groundsill", bevel=0.012, wear=0.006, seg=0.35, tone=0.35)
    block(a, ((l + mid) / 2, -0.33, 0.045), (0.95, 0.36, 0.13), "Stone", "step", 6, 0.02, 4, flat=True, tone=0.4)
    soil(a, 0.34, 0.55)


def house_shitomi(a):
    """Three bays, open: an earthen passage to the back on the left, beside it the shop floor behind two shutters that are swung up under the eaves."""
    crisp(a, 38)
    x = bays(3)
    front = wall_at((0, 0, 0), (1, 0, 0), (0, -1, 0))
    body(a, 3, key="b", vent=-1)
    l, r = x[0] + POST / 2, x[1] - POST / 2
    shell_room(a, x[0] + 0.05, x[1] - 0.03, 2.6, 0.0, "passage", 0.36)
    lintel(a, l, r, 1.98, "over0", 0.10, 0.02, 0.15)
    head_wall(a, front, l, r, 2.03, "h0", "TownClayOld")
    shell_room(a, x[1] + 0.03, x[3] - 0.05, 2.1, 0.45, "shop", 0.45)
    for k in (1, 2):
        l, r = x[k] + POST / 2, x[k + 1] - POST / 2
        lintel(a, l, r, 0.40, ("edge", k), 0.12, 0.02, 0.16, 0.6)
        planks(a, front, l, r, 0.12, 0.35, "TownWoodDark", ("riser", k), d=-0.01, tone=(0.3, 0.5))
        lintel(a, l, r, 1.98, ("over", k), 0.10, 0.0, 0.13)
        head_wall(a, front, l, r, 2.03, ("h", k), "TownClayOld")
        shitomi(a, l + 0.02, r - 0.02, 1.90, ("shutter", k))
    shelves(a, x[1] + 0.35, x[3] - 0.35, 2.05, 0.45, "wall")
    timber(a, (x[1], 0.0, 0.075), (x[3], 0.0, 0.075), 0.15, 0.13, "TownWoodDark", "groundsill", bevel=0.012, wear=0.006, seg=0.35, tone=0.35)
    soil(a, 0.34, 0.55)


def shelves(a, x0, x1, y, floor, key):
    """Two boards on the rear wall of a shop with what is not for sale today: bundles, boxes, a few jars."""
    g = rng(a.name, key, "shelves")
    for k, z in enumerate((floor + 0.62, floor + 1.12)):
        timber(a, (x0, y - 0.15, z), (x1, y - 0.15, z), 0.28, 0.026, "TownWoodDark", (key, "shelf", k), bevel=0.004, seg=0.5, tone=0.4)
        for n, u in enumerate((x0 + 0.1, (x0 + x1) / 2, x1 - 0.1)):
            timber(a, (u, y - 0.02, z - 0.10), (u, y - 0.27, z - 0.035), 0.035, 0.05, "TownWoodDark", (key, "bracket", k, n), bevel=0.004, seg=0.5, tone=0.35)
        u = x0 + 0.10
        while u < x1 - 0.42:
            pick = g.random()
            if pick < 0.4:                                       # rolled cloth, wrapped
                for q in range(int(g.integers(2, 5))):
                    tube(a, [(u + 0.06, y - 0.27, z + 0.065 + 0.0), (u + 0.06, y - 0.04, z + 0.065)], 0.050, ("TownCloth", "TownIndigoMid", "TownPersimmon", "ClothGrey")[int(g.integers(4))], (key, "roll", k, u, q), 9, tone=g.uniform(0.15, 0.4))
                    u += 0.108
            elif pick < 0.7:
                w, h = g.uniform(0.26, 0.40), g.uniform(0.12, 0.22)
                timber(a, (u, y - 0.16, z + 0.013 + h / 2), (u + w, y - 0.16, z + 0.013 + h / 2), 0.21, h, "TownWoodDark", (key, "box", k, u), bevel=0.005, wear=0.001, bow=0, seg=1, tone=g.uniform(0.3, 0.6))
                u += w
            else:
                s = g.uniform(0.07, 0.10)
                t = np.linspace(0, 1, 9)
                lathe(a, np.stack([s * (0.55 + 0.45 * np.sin(math.pi * np.minimum(t * 1.05, 1))) * (1 - 0.25 * (t > 0.9)), z + 0.013 + 2.2 * s * t], -1), "TownPot", (u + s, y - 0.15, 0), (12, 8, 6), (False, True), tone=g.uniform(0.2, 0.5))
                u += 2 * s
            u += g.uniform(0.05, 0.22)


def house_gabled(a):
    """Two bays with the gable to the street: a workshop door that stands open, and a shelf let down before the shop."""
    crisp(a, 38)
    x = bays(2)
    half = x[-1]
    front = wall_at((0, 0, 0), (1, 0, 0), (0, -1, 0))
    tall = lambda u: 0.52 * (half + 0.01 - np.abs(np.asarray(u, float) - half)) + 0.02
    posts = np.linspace(0.0, DEEP, 4)[1:]
    side_wall(a, wall_at((half + 0.01, 0, 0), (0, 1, 0), (1, 0, 0)), DEEP, posts, "right", None, skirt=1.25)
    side_wall(a, wall_at((-half - 0.01, DEEP, 0), (0, -1, 0), (-1, 0, 0)), DEEP, DEEP - posts, "left", None)
    rear = wall_at((half, DEEP + 0.01, 0), (-1, 0, 0), (0, 1, 0))
    side_wall(a, rear, 2 * half, [0.0, half, 2 * half], "back", tall, vent=True)
    board_door(a, rear, 0.45, 1.4, 0.10, 1.88, "backdoor", d=0.055)
    for k, u in enumerate(x):
        upright(a, u, 0.0, PLATE - 0.13, k, tone=(0.5, 0.36, 0.6)[k])
    timber(a, (-half - 0.06, 0, PLATE - 0.06), (half + 0.06, 0, PLATE - 0.06), 0.15, 0.20, "TownWood", "tie", bevel=0.012, wear=0.005, bow=0.002, seg=0.35, tone=0.4)
    # The gable: clay between a king post and two rails, a small lattice.
    tilted = lambda u, z, d: front(u, PLATE + 0.03 + (np.asarray(z, float) - PLATE - 0.03) * tall(np.asarray(u, float) + half) / float(tall(half)), d)
    coat(a, tilted, -half, half, PLATE + 0.03, PLATE + 0.03 + float(tall(half)), "TownClay", "gable", 0.52, foot=-3, streaks=0.25, damp=0)
    for k, u in enumerate((-0.98, 0.0, 0.98)):
        timber(a, (u, 0.02, PLATE), (u, 0.02, PLATE + float(tall(u + half))), 0.12, 0.12, "TownWood", ("king", k), up=(0, -1, 0), bevel=0.008, seg=0.4)
    timber(a, (-1.12, -0.030, PLATE + 0.44), (1.12, -0.030, PLATE + 0.44), 0.04, 0.10, "TownWood", "gablerail", bevel=0.006, seg=0.4, tone=0.5)
    P = np.array([[0.10, -0.012, PLATE + 0.10], [0.70, -0.012, PLATE + 0.10], [0.70, -0.012, PLATE + 0.38], [0.10, -0.012, PLATE + 0.38]])
    a.add(P, [(0, 1, 2, 3)], P[:, ::2] * 0.1, "TownWoodDark", tone=0.02)
    u = np.linspace(0.13, 0.67, 9)
    laths(a, front(u, PLATE + 0.08, 0.022), front(u, PLATE + 0.40, 0.022), 0.03, 0.022, (0, -1, 0), "TownWood", "gablebars", tone=0.45)
    # Left bay: the shop.
    l, r = x[0] + POST / 2, x[1] - POST / 2
    shell_room(a, x[0] + 0.05, x[1] - 0.03, 2.0, 0.48, "shop", 0.45)
    lintel(a, l, r, 0.43, "edge", 0.12, 0.02, 0.16, 0.6)
    planks(a, front, l, r, 0.12, 0.38, "TownWoodDark", "riser", d=-0.01, tone=(0.3, 0.5))
    lintel(a, l, r, 1.98, "over", 0.10, 0.0, 0.13)
    head_wall(a, front, l, r, 2.03, "h1")
    shitomi(a, l + 0.02, r - 0.02, 1.90, "shutter")
    bench(a, l + 0.02, r - 0.02, -0.68, -0.09, 0.50, "bench")
    shelves(a, l + 0.12, r - 0.12, 1.95, 0.48, "wall")
    # Right bay: the door slid half open.
    l, r = x[1] + POST / 2, x[2] - POST / 2
    shell_room(a, x[1] + 0.03, x[2] - 0.05, 2.4, 0.0, "work", 0.36)
    lintel(a, l, r, 1.98, "over2", 0.10, 0.02, 0.15)
    head_wall(a, front, l, r, 2.03, "h2")
    board_door(a, front, r - 0.92, r - 0.01, 0.09, 1.93, "door", d=0.035)
    timber(a, (x[0], 0.0, 0.075), (x[2], 0.0, 0.075), 0.15, 0.13, "TownWoodDark", "groundsill", bevel=0.012, wear=0.006, seg=0.35, tone=0.35)
    soil(a, 0.34, 0.55)
    wings(a, half)
    lid(a, half)
    lines = np.linspace(-half, half, 9)
    ribbon(a, np.stack([front(lines, 0 * lines + PLATE - 0.05, -0.09), front(lines, PLATE + 0.03 + tall(lines + half), -0.09)], 1), "TownWoodDark", 0.12, flip=True)
    ribbon(a, np.stack([front(lines, PLATE + 0.03 + tall(lines + half), 0.006), front(lines, PLATE + 0.03 + tall(lines + half), -0.095)], 1), "TownWoodDark", 0.2)
    a.ucx_box((0, DEEP / 2, PLATE / 2), (2 * half + 0.14, DEEP + 0.16, PLATE))
    a.ucx_box(((x[0] + x[1]) / 2, -0.38, 0.25), (BAY - 0.16, 0.62, 0.50))


def shutters(a):
    """One bay of a shop, shut for the night: both halves of the shutter in their grooves and a bar across. Pivot in the middle of the bay, on the line of the front wall."""
    crisp(a, 38)
    front = wall_at((0, 0, 0), (1, 0, 0), (0, -1, 0))
    l, r = -BAY / 2 + POST / 2 - 0.005, BAY / 2 - POST / 2 + 0.005
    g = rng(a.name)
    for part, (z0, z1) in enumerate(((0.44, 1.18), (1.20, 1.93))):
        planks(a, front, l, r, z0, z1, "TownWoodDark", ("board", part), wide=(0.18, 0.30), thick=0.014, d=0.0, tone=(0.35, 0.65))
        z = np.array([z0 + 0.03, z1 - 0.03])
        laths(a, front(0 * z + l, z, 0.018), front(0 * z + r, z, 0.018), 0.06, 0.030, (0, -1, 0), "TownWood", ("rail", part), 0.004, 0.45)
        u = np.array([l + 0.03, r - 0.03])
        laths(a, front(u, z0, 0.020), front(u, z1, 0.020), 0.06, 0.030, (0, -1, 0), "TownWood", ("stile", part), 0.004, 0.45)
        u = np.linspace(l + 0.05, r - 0.05, 17)[1:-1]
        laths(a, front(u, z0 + 0.05, 0.016), front(u, z1 - 0.05, 0.016), 0.018, 0.020, (0, -1, 0), "TownWood", ("grid", part), 0.002, g.uniform(0.35, 0.6, 15), ends=(False, False))
        z = np.linspace(z0 + 0.05, z1 - 0.05, 8)[1:-1]
        laths(a, front(0 * z + l + 0.05, z, 0.020), front(0 * z + r - 0.05, z, 0.020), 0.018, 0.018, (0, -1, 0), "TownWood", ("grid2", part), 0.002, 0.45, ends=(False, False))
    log(a, (l + 0.06, -0.075, 1.19), (r - 0.06, -0.070, 1.20), 0.028, 0.025, "TownWood", "bar", sides=(8, 6, 4), seg=0.4, tone=0.6)
    for k, u in enumerate((l + 0.22, r - 0.22)):
        tube(a, [(u, -0.02, 1.225), (u, -0.075, 1.232), (u, -0.108, 1.20), (u, -0.075, 1.160), (u, -0.02, 1.165)], 0.006, "IronForged", ("staple", k), 5)


def roof_along(count):
    """The roof of a house of this many bays with its ridge along the street."""
    def make(a):
        crisp(a, 34)
        half, c = count - 0.02, math.hypot(1, PITCH)
        middle = DEEP / 2
        z = PLATE + 0.070 * c + PITCH * middle
        runs = ((middle + EAVE) * c, (middle + 0.62) * c)
        board_roof(a, (0, middle, z), (1, 0, 0), half, runs, PITCH, "roof", inner=(middle * c, middle * c), every=0.80 if count == 2 else 0.95, bamboo_poles=count == 3, new=0.07 if count == 2 else 0.04)
        x = bays(count)
        y, low = -0.74, PLATE - PITCH * 0.74 - 0.052
        timber(a, (-half + 0.03, y, low), (half - 0.03, y, low), 0.10, 0.10, "TownWood", "purlin", bevel=0.010, wear=0.004, bow=0.001, seg=0.35, tone=0.5)
        for k, u in enumerate(x):                                # arms through the posts that carry it
            timber(a, (u, 0.10, low - 0.108), (u, y - 0.11, low - 0.108), 0.085, 0.115, "TownWood", ("arm", k), bevel=0.010, wear=0.004, bow=0, taper=0.88, seg=0.3, tone=0.45)
        for s in (-1, 1):                                        # ends of the ridge pole and of the plates under the verge
            for k, (yy, zz) in enumerate(((middle, z - 0.17), (0.0, PLATE - 0.075), (DEEP, PLATE - 0.075))):
                timber(a, (s * (half - 0.11), yy, zz), (s * (half - 0.005), yy, zz), 0.12, 0.14, "TownWood", ("end", s, k), bevel=0.008, seg=0.3, tone=0.35)
        mossy(a, 0.5)
        for s in (1, -1):
            place, off = slope_at((0, middle, z), (1, 0, 0), (0, -s, 0), PITCH)
            run = runs[0] if s > 0 else runs[1]
            a.ucx_hull([place(np.array(u), np.array(q), np.array(d)) for u in (-half, half) for q in (0.0, run) for d in (-0.05, 0.10)])
    return make


def roof_gabled(a):
    """The roof of the house with its gable to the street, and the small roof before its front that one stands under."""
    crisp(a, 34)
    pitch, c = 0.52, math.hypot(1, 0.52)
    half = bays(2)[-1] + 0.01
    z = PLATE + 0.02 + 0.07 * c + pitch * half
    length = (DEEP + 0.42 + 0.45) / 2
    board_roof(a, (0, DEEP / 2 + 0.015, z), (0, 1, 0), length, (1.965 * c - 0.06, 1.965 * c - 0.06), pitch, "roof", inner=(half * c, half * c), poles=(0.30, 0.78), every=0.95, new=0.03)
    for k, (x, zz) in enumerate(((0.0, z - 0.17), (-0.98, z - 0.17 - 0.98 * pitch), (0.98, z - 0.17 - 0.98 * pitch))):          # purlins that reach out under the verge
        timber(a, (x, 0.12, zz), (x, -0.385, zz), 0.12, 0.14, "TownWood", ("purlin", k), bevel=0.010, seg=0.25, tone=0.5)
        timber(a, (x, DEEP - 0.1, zz), (x, DEEP + 0.42, zz), 0.12, 0.14, "TownWood", ("purlinback", k), bevel=0.010, seg=0.25, tone=0.5)
    # The pent roof.
    low, c2, start = 0.30, math.hypot(1, 0.30), len(a.V)
    top = np.array([0, -0.09, PLATE + 0.02])
    place, off = slope_at(top, (1, 0, 0), (0, -1, 0), low)
    run, wide = 1.04 * c2, 1.94
    g = rng(a.name, "pent")
    u = np.linspace(-wide + 0.06, wide - 0.06, 12)
    laths(a, place(u, 0.0, -0.030), place(u, run - 0.03, -0.030), 0.05, 0.058, off, "TownWood", "pentrafter", 0.005, g.uniform(0.2, 0.5, 12), ends=(False, True))
    cuts = np.linspace(0, run + 0.02, 6)
    mids = (cuts[:-1] + cuts[1:]) / 2
    laths(a, place(0 * mids - wide, mids, 0.008), place(0 * mids + wide, mids, 0.008), np.diff(cuts) - 0.004, 0.014, off, "TownWoodDark", "pentsheet", 0.001, g.uniform(0.25, 0.6, 5))
    shakes(a, place, off, -wide, wide, run + 0.05, "pentboards", base=0.014, exposed=0.27, new=0.10)
    weights(a, place, -wide, wide, [run * 0.40, run * 0.84], "pentweights", every=0.85)
    timber(a, top + [-wide, 0.02, 0.075], top + [wide, 0.02, 0.075], 0.035, 0.12, "TownWood", "flash", bevel=0.005, seg=0.4, tone=0.5)
    y = -0.80
    zz = float(top[2] - 0.30 * 0.71 - 0.062 - 0.050)
    timber(a, (-wide + 0.02, y, zz), (wide - 0.02, y, zz), 0.10, 0.10, "TownWood", "pentpurlin", bevel=0.010, seg=0.35, tone=0.5)
    for k, x in enumerate(bays(2)):
        timber(a, (x, 0.10, zz - 0.105), (x, y - 0.11, zz - 0.105), 0.085, 0.11, "TownWood", ("pentarm", k), bevel=0.010, bow=0, taper=0.88, seg=0.3, tone=0.45)
    mossy(a, 0.6)
    for s in (1, -1):
        slope, _ = slope_at((0, DEEP / 2, z), (0, 1, 0), (s, 0, 0), pitch)
        a.ucx_hull([slope(np.array(v), np.array(q), np.array(d)) for v in (-length, length) for q in (0.0, 1.93 * c) for d in (-0.05, 0.10)])
    a.ucx_hull([place(np.array(v), np.array(q), np.array(d)) for v in (-wide, wide) for q in (0.0, run) for d in (-0.05, 0.10)])


# Tiles, walls and storehouses --------------------------------------------------------------------------------------------
def tiles(a, place, off, u0, u1, run, key, pitch=0.270, course=0.290, base=0.012, ends=True, first=0.0, round_ends=12, fine=True):
    """The roof of castles, temples and nobody else then: flat hollow tiles in rows and half round ones over their joints (hongawara). Interlocking tiles came a century later."""
    g = rng(a.name, key, "tiles")
    cols = max(1, int(round((u1 - u0) / pitch)))
    rows = max(1, int(round((run - first) / course)))
    pitch, course = (u1 - u0) / cols, (run - first) / rows
    C, R = (m.reshape(-1) for m in np.meshgrid(np.arange(cols), np.arange(rows), indexing="ij"))
    jig = lambda n, v: g.normal(0, v, n)
    # Hollow tiles.
    n, w = len(C), np.linspace(-0.5, 0.5, 5 if fine else 4)
    e = len(w)
    s0, s1 = first + R * course - 0.03, first + (R + 1) * course
    mid, lift = u0 + (C + 0.5) * pitch, base + jig(n, 0.0025)
    hollow = 0.034 * (2 * w) ** 2
    U = mid[:, None] + w[None] * pitch * 1.02
    up, down = place(U, s0[:, None] + 0 * U, lift[:, None] + hollow[None]), place(U, s1[:, None] + jig(n, 0.004)[:, None] + 0 * U, lift[:, None] + hollow[None] + 0.026)
    lip = place(U, s1[:, None] + 0 * U, lift[:, None] + hollow[None] + np.where(R[:, None] == rows - 1, -0.020, 0.0))
    V = np.stack([up, down, lip], 1).reshape(n, 3 * e, 3)
    quads = np.array([[k * e + j, k * e + j + 1, (k + 1) * e + j + 1, (k + 1) * e + j] for k in range(2) for j in range(e - 1)])
    turn = lambda V, q: q if np.cross(V[q[0][1]] - V[q[0][0]], V[q[0][2]] - V[q[0][1]]) @ off > 0 else q[:, ::-1]
    quads = turn(V[0], quads)
    F = (quads[None] + np.arange(n)[:, None, None] * 3 * e).reshape(-1, 4)
    uv = np.stack(np.broadcast_arrays(w[None, None] * pitch, np.array([0, course, course + 0.03])[None, :, None] + 0 * w[None, None]), -1).reshape(1, 3 * e, 2) / 1.8 + g.random((n, 1, 2))
    old = 0.5 + 0.22 * fbm(place(mid, s1, 0 * mid), 0.7, 3, 4)
    tone = np.clip(old + g.normal(0, 0.10, n), 0.08, 0.95)
    tones = np.repeat(tone, 3 * e).reshape(n, 3, e)
    tones[:, 0] -= 0.12
    a.add(V.reshape(-1, 3), F, uv.reshape(-1, 2)[F.reshape(-1)], "TownTile", tone=np.clip(tones, 0.03, 1).reshape(-1))
    # Half round tiles over the joints and along both edges.
    C, R = (m.reshape(-1) for m in np.meshgrid(np.arange(cols + 1), np.arange(rows), indexing="ij"))
    m = 7 if fine else 5
    n, t = len(C), np.linspace(-0.1, math.pi + 0.1, m)
    mid = u0 + C * pitch + np.where(C == 0, 0.062, np.where(C == cols, -0.062, 0)) + jig(n, 0.003)
    s0, s1, r = first + R * course - 0.02, first + (R + 1) * course + jig(n, 0.004), 0.066
    ring = lambda r, s, d: place(mid[:, None] - r * np.cos(t)[None], s[:, None] + 0 * t[None], d + base + 0.030 + r * np.sin(t)[None])
    V = np.stack([ring(r * 0.93, s0, 0.0), ring(r * 1.05, s1, 0.004)], 1).reshape(n, 2 * m, 3)
    quads = turn(V[0], np.array([[j, j + 1, m + j + 1, m + j] for j in range(m - 1)])[[m // 2 - 1] + [j for j in range(m - 1) if j != m // 2 - 1]])
    faces = [f.tolist() for f in (quads[None] + np.arange(n)[:, None, None] * 2 * m).reshape(-1, 4)]
    uv = (np.stack(np.broadcast_arrays((t * r)[None], np.array([0, course])[:, None]), -1).reshape(1, 2 * m, 2) / 1.8 + g.random((n, 1, 2))).reshape(-1, 2)
    end = [m + j for j in range(m)]
    c = np.cross(V[0][end[1]] - V[0][end[0]], V[0][end[-1]] - V[0][end[0]])
    ahead = place(np.array(0.0), np.array(1.0), np.array(0.0)) - place(np.array(0.0), np.array(0.0), np.array(0.0))
    end = end if c @ ahead > 0 else end[::-1]
    faces += [[k * 2 * m + q for q in end] for k in range(n) if not ends or R[k] < rows - 1]
    old = 0.5 + 0.22 * fbm(place(mid, s1, 0 * mid), 0.7, 3, 4)
    a.add(V.reshape(-1, 3), faces, uv[np.concatenate(faces)], "TownTile", tone=np.repeat(np.clip(old + 0.06 + g.normal(0, 0.10, n), 0.08, 0.95), 2 * m))
    if ends:                                   # round ends at the eaves: a rim and a plain hollow, no badge
        t = np.linspace(0, 2 * math.pi, round_ends, endpoint=False)
        for q in np.nonzero(R == rows - 1)[0]:
            rings = [place(mid[q] - rr * np.cos(t), s1[q] + d + 0 * t, base + 0.030 + rr * np.sin(t)) for rr, d in ((0.070, -0.05), (0.082, 0.012), (0.080, 0.020), (0.060, 0.020), (0.054, 0.010))]
            V = np.concatenate(rings)
            m = round_ends
            F = np.array([[i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j] for i in range(4) for j in range(m)])
            c = np.cross(V[F[0][1]] - V[F[0][0]], V[F[0][2]] - V[F[0][1]])
            F = F if c @ (V[F[0][0]] - rings[0].mean(0)) > 0 else F[:, ::-1]
            face = list(range(4 * m, 5 * m))
            c = np.cross(V[face[1]] - V[face[0]], V[face[2]] - V[face[0]])
            face = face if c @ ahead > 0 else face[::-1]
            faces = [f.tolist() for f in F] + [face]
            uv = V[:, [0, 2]] / 1.8 if abs(ahead[1]) > abs(ahead[0]) else V[:, 1:] / 1.8
            a.add(V, faces, uv[np.concatenate(faces)] + g.random(2), "TownTile", tone=g.uniform(0.35, 0.7))


def tile_ridge(a, p0, p1, key, layers=2, wide=0.20, up=(0, 0, 1.0), ends=(True, True)):
    """Flat tiles laid on each other along a ridge, a row of round ones on top, and a plain shield at each end."""
    g = rng(a.name, key, "ridge")
    p0, p1, up = np.asarray(p0, float), np.asarray(p1, float), np.asarray(up, float)
    length = np.linalg.norm(p1 - p0)
    way = (p1 - p0) / length
    side = unit(np.cross(up, way))
    up = np.cross(way, side)
    n = max(1, int(round(length / 0.30)))
    s = np.linspace(0, length, n + 1)
    for k in range(layers):
        shift = np.r_[0, s[1:-1] + 0.15 * (k % 2) * (n > 2), length]
        base = p0 + up * (0.018 + 0.036 * k)
        A, B = base + way * shift[:-1, None], base + way * (shift[1:, None] - 0.004)
        laths(a, A, B, wide - 0.030 * k + g.normal(0, 0.004, n), 0.030, up, "TownTile", (key, "flat", k), 0.004, g.uniform(0.3, 0.7, n))
    t = np.linspace(-0.25, math.pi + 0.25, 8)
    for k in range(n):
        A, B = p0 + way * (s[k] - 0.015) + up * (0.036 * layers + 0.010), p0 + way * s[k + 1] + up * (0.036 * layers + 0.014)
        R = np.stack([A + 0.068 * np.cos(t)[:, None] * side + 0.068 * np.sin(t)[:, None] * up, B + 0.076 * np.cos(t)[:, None] * side + 0.076 * np.sin(t)[:, None] * up])
        ribbon(a, R, "TownTile", g.uniform(0.3, 0.75), uv=np.stack(np.broadcast_arrays((t * 0.07)[None], np.array([0, 0.3])[:, None]), -1) / 1.8 + g.random(2), flip=True)
        a.add(R[1], [tuple(range(8))], np.stack([np.cos(t), np.sin(t)], -1) * 0.04 + 0.3, "TownTile", tone=0.3)
        a.add(R[0], [tuple(range(8))[::-1]], (np.stack([np.cos(t), np.sin(t)], -1) * 0.04 + 0.3)[::-1], "TownTile", tone=0.3)
    for want, at, d in ((ends[0], p0, -way), (ends[1], p1, way)):
        if want:                               # the shield of the ridge end: plain, shoulders and a boss
            q = np.linspace(0, math.pi, 9)
            tall = 0.036 * layers + 0.17
            line = np.stack([np.r_[wide * 0.72 * np.ones(1), wide * 0.62 * np.cos(q), -wide * 0.72 * np.ones(1)], np.r_[-0.07, tall * 0.45 + tall * 0.55 * np.sin(q) ** 0.8, -0.07]], -1)
            rings = []
            for scale, out in ((1.0, 0.0), (1.0, 0.050), (0.86, 0.062)):
                rings.append(at + (line[:, :1] * scale) * side + (line[:, 1:] * scale + (1 - scale) * 0.05) * up + d * (out - 0.01))
            m = len(line)
            V = np.concatenate(rings)
            F = [[i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j] for i in range(2) for j in range(m)] + [list(range(2 * m, 3 * m)), list(range(m))[::-1]]
            if np.cross(V[2 * m + 3] - V[2 * m], V[2 * m + 7] - V[2 * m]) @ d < 0:
                F = [f[::-1] for f in F]
            a.add(V, F, np.concatenate([(np.concatenate([line] * 3) / 1.8)[f] for f in F]) + g.random(2), "TownTile", tone=0.45)
            boss = at + d * 0.050 + up * tall * 0.52
            e = np.linspace(0, 2 * math.pi, 9)[:-1]
            R = np.stack([boss + r * (np.cos(e)[:, None] * side + np.sin(e)[:, None] * up) + d * h for r, h in ((0.052, 0.0), (0.046, 0.026), (0.020, 0.036))])
            flip = np.cross(R[0, 1] - R[0, 0], R[1, 0] - R[0, 0]) @ (R[0, 0] - boss) < 0
            ribbon(a, R, "TownTile", 0.5, flip=not flip, closed=True)
            a.add(R[2], [tuple(range(8))[::(1 if np.cross(R[2, 1] - R[2, 0], R[2, 3] - R[2, 0]) @ d > 0 else -1)]], R[2][:, [0, 2]] / 1.8, "TownTile", tone=0.5)


def cut(a, start, point, normal, along):
    """Mitre: what lies beyond the plane is pushed back onto it along the wall. Whole pieces beyond it shrink to nothing and are thrown away by Asset.build()."""
    point, normal, along = (np.asarray(v, float) for v in (point, normal, along))
    for i in range(start, len(a.V)):
        far = (a.V[i] - point) @ normal
        a.V[i] = a.V[i] - np.maximum(far, 0)[:, None] / (along @ normal) * along
    # Pieces that lie in the plane altogether have no body any more.
    first, gone = sum(len(V) for V in a.V[:start]), []
    V = np.concatenate(a.V)
    far = np.abs((V - point) @ normal) < 1e-6
    keep = [k for k, f in enumerate(a.faces) if min(f) < first or not all(far[i] for i in f)]
    if len(keep) < len(a.faces):
        loops = np.cumsum([0] + [len(f) for f in a.faces])
        uv = np.concatenate(a.uv)
        a.uv = [np.concatenate([uv[loops[k]:loops[k + 1]] for k in keep])]
        a.faces, a.mat = [a.faces[k] for k in keep], [a.mat[k] for k in keep]


def leg(origin, along):
    """Frame of a wall that runs along `along`: place functions of its outer (-Y for a wall along +X) and inner face and a mover."""
    origin, along = np.asarray(origin, float), unit(np.asarray(along, float))
    out = np.cross(along, [0, 0, 1.0])
    return origin, along, out


ROUND = 2 * math.pi + 0.12                                      # a ring of tube laps over its own beginning, or a slit stays open


def footing_row(a, origin, along, out, length, half, key, high=0.20, first=0.0, both=True, res=4):
    """Field stones under a wall, their faces laid to a line."""
    g = rng(a.name, key, "row")
    for s in (1, -1) if both else (1,):
        u = first
        k = 0
        while u < length - 0.02:
            w = min(g.uniform(0.24, 0.46), length - u)
            w = length - u if length - u - w < 0.14 else w
            deep, h = g.uniform(0.18, 0.26), high * g.uniform(0.85, 1.15)
            c = origin + along * (u + w / 2) + out * s * (half - deep / 2 + 0.045 + g.uniform(-.012, .012)) + [0, 0, h / 2 - 0.05]
            M = np.stack([along, out * s, [0, 0, 1.0]], 1) @ turned(g.uniform(-.03, .03))
            M = M if np.linalg.det(M) > 0 else np.stack([-along, out * s, [0, 0, 1.0]], 1)
            block(a, c, (w - 0.008, deep, h + 0.10), "TownCobble", (key, s, k), res, 0.022, 4, 0.010, matrix=M, tone=g.uniform(0.3, 0.7))
            u += w
            k += 1


def gable_board(a, at, d, wide, low, high, key):
    """The triangle under a small roof, shut with a board on the side that `d` points to."""
    side = np.cross([0, 0, 1.0], d)
    P = np.array([at + side * s * wide + d * 0.0 + [0, 0, low] for s in (-1, 1)] + [at + [0, 0, high]])
    a.add(P, [(0, 1, 2)], np.array([[0.05, 0.1], [0.10, 0.1], [0.075, 0.25]]), "TownWoodDark", tone=0.35)


def limits(o, t, n, length, lean, mitre):
    """Where the face on side s (1: out, -1: in) of a wall begins and ends (metres along it) at a height, when planes cut its ends."""
    def at(s, k):
        if mitre[k] is None:
            return lambda z: 0 * np.asarray(z, float) + k * length
        point, normal = (np.asarray(v, float) for v in mitre[k])
        return lambda z: -((o - point) @ normal + s * lean(z) * (n @ normal)) / (t @ normal)
    return at


def two_faces(a, o, t, n, length, lean, mitre, key, squares, begin, z0, height, mat, tone, dent=lambda u, z: 0 * z, wave=lambda u, z: 0 * z, **more):
    """Both sides of a wall in weathered(). squares: those of the outer and those of the inner side, each from its own left end. Returns how far its hull reaches back at the start."""
    at = limits(o, t, n, length, lean, mitre)
    for s in (1, -1):
        first, last = at(s, 0), at(s, 1)
        turn = (lambda u: u) if s > 0 else (lambda u: length - u)

        def face(u, z, d, s=s, turn=turn):
            u, z, d = np.broadcast_arrays(*(np.asarray(v, float) for v in (u, z, d)))
            return o + turn(u)[..., None] * t + ((d + dent(turn(u), z) + lean(z)) * s)[..., None] * n + (z + wave(turn(u), z))[..., None] * np.array([0, 0, 1.0])
        u0, u1 = (first, last) if s > 0 else (lambda z, last=last: length - last(z), lambda z, first=first: length - first(z))
        weathered(a, face, u0, u1, z0, height, mat, (key, "face", s), squares[0 if s > 0 else 1], tone=tone, begin=begin if s > 0 else (length - begin) % 2.0, **more)
    return 0.0 if mitre[0] is None else min(float(at(s, 0)(z0)) for s in (1, -1)) - 0.025


def hull(a, o, t, start, length, foot, head, high=2.2):
    """What a wall stops with, as broad at foot and head as the wall. start: where it begins at a corner, there it leans like the sides."""
    n, back = np.cross(t, [0, 0, 1.0]), (foot - head) / 2 if start else 0.0
    a.ucx_hull([o + t * u + n * s * w / 2 + [0, 0, z] for w, z, first in ((foot, 0.0, start), (head, high, start + back)) for u in (first, length) for s in (-1, 1)])


def white_wall(a, origin, along, length, key, squares=((0, 1), (2, 0)), begin=0.0, mitre=(None, None), tone=0.54, height=2.0):
    """White plaster on clay, a little roof of boards on top. squares: see two_faces(); mitre: planes that cut its two ends."""
    o, t, n = leg(origin, along)
    base, top, z0 = 0.185, 0.160, 0.10
    first = len(a.V)
    lean = lambda z: base + (top - base) * np.clip((np.asarray(z, float) - z0) / (height - z0), 0, 1)
    start = two_faces(a, o, t, n, length, lean, mitre, key, squares, begin, z0, height, "TownCoat", tone, rough=0.008)
    for k, (at, d) in enumerate(((o, -t), (o + t * length, t))):
        if mitre[k] is None:
            side = np.cross([0, 0, 1.0], d)
            face = lambda u, z, e, at=at, d=d, side=side: at + (np.asarray(u, float) * lean(z) / base)[..., None] * side + np.asarray(e, float)[..., None] * d + np.asarray(z, float)[..., None] * np.array([0, 0, 1.0])
            gable_board(a, at - d * 0.012, d, 0.468, 2.036, 2.268, (key, "board", k))
            weathered(a, face, -base, base, z0, height + 0.05, "TownCoat", (key, "end", k), (0,), (z0, 1.99), tone, begin=-0.75)
    footing_row(a, o, t, n, length, base, (key, "stones"))
    # Roof: arms through the wall, a purlin on each side, boards, two caps.
    pitch, c = 0.50, math.hypot(1, 0.50)
    g = rng(a.name, key, "cap")
    top_z = 2.27
    for s in (1, -1):
        place, off = slope_at(o + [0, 0, top_z], t, n * s, pitch)
        run = 0.47 * c
        count = max(2, int(round(length / 0.62)))
        u = (np.arange(count) + 0.5) * length / count
        laths(a, place(u, 0.02, -0.026), place(u, run - 0.02, -0.026), 0.055, 0.050, off, "TownWoodDark", (key, "arm", s), 0.005, g.uniform(0.3, 0.6, count), ends=(False, True))
        casket(a, [place(np.array(u), np.array(q), np.array(d)) for u in (0.0, length) for q, d in ((0.0, 0.004), (run, 0.004), (run, 0.018), (0.0, 0.018))], "TownWoodDark")
        shakes(a, place, off, 0, length, run + 0.03, (key, "boards", s), base=0.018, exposed=0.24, long=0.50, new=0.05, lost=0.0)
        z = height - 0.035
        timber(a, o + n * s * 0.30 + [0, 0, z + 0.035], o + t * length + n * s * 0.30 + [0, 0, z + 0.035], 0.055, 0.055, "TownWoodDark", (key, "purlin", s), bevel=0.006, seg=0.4, tone=0.4)
    under = np.stack([[o + t * u + n * s * 0.17 + [0, 0, height - 0.002] for u in (0.0, length)] for s in (1, -1)])
    a.add(under.reshape(-1, 3), [(0, 1, 3, 2)], np.array([[0, 0], [1, 0], [1, 1], [0, 1]]) * 0.1, "TownWoodDark", tone=0.1)
    cap = len(a.V)
    ridge_boards(a, o + t * length / 2 + [0, 0, top_z], t, length / 2, pitch, (key, "cap"), lift=0.045)
    mossy(a, 0.6, first)
    for plane in mitre:
        if plane is not None:
            cut(a, first, *plane, t)
    hull(a, o, t, start, length, 0.42, 0.40)


def plaster_straight(front, back):
    """Four metres of white wall. A, E and F differ in what the weather did to them and join in any order."""
    def make(a):
        crisp(a, 38)
        white_wall(a, (0, 0, 0), (1, 0, 0), 4.0, "w", (front, back))
        soil(a, 0.18, 0.5)
    return make


def plaster_old(a):
    """Two metres that nobody has mended: the coat came off and shows the clay."""
    crisp(a, 38)
    white_wall(a, (0, 0, 0), (1, 0, 0), 2.0, "w", ((3,), (~3,)), tone=0.50)
    soil(a, 0.18, 0.5)


def hip(a, corner, way, key, run=0.47, z=2.27, pitch=0.5, boards=True):
    """The line where two roofs meet at a corner; way: direction outwards, along the diagonal."""
    d = unit(np.array([way[0], way[1], 0.0]))
    p0 = np.array([corner[0], corner[1], z]) + [0, 0, 0.07]
    p1 = p0 + d * run * math.sqrt(2) - [0, 0, pitch * run]
    if boards:
        timber(a, p0 - d * 0.03, p1 + d * 0.03, 0.15, 0.030, "TownShake", key, bevel=0.005, wear=0.004, seg=0.2, tone=0.5)
        log(a, p0 + [0, 0, 0.03], p1 + [0, 0, 0.034], 0.022, 0.020, "TownWood", (key, "pole"), sides=(7, 5, 4), tone=0.5)
    else:
        tile_ridge(a, p0 - [0, 0, 0.012], p1 + d * 0.02 - [0, 0, 0.012], key, 1, 0.16, ends=(False, True))


def plaster_corner(a):
    """Two walls of 2 m from the corner, along +X and along +Y. Its outer side looks to -X and -Y."""
    crisp(a, 38)
    q = math.sqrt(0.5)
    white_wall(a, (-0.6, 0, 0), (1, 0, 0), 2.6, "x", ((2, 1), (0, 1)), 0.6, mitre=(((0, 0, 0), (-q, q, 0)), None))
    white_wall(a, (0, -0.6, 0), (0, 1, 0), 2.6, "y", ((~2, 0), (~0, ~2)), 0.6, mitre=(((0, 0, 0), (q, -q, 0)), None))
    bead(a, [(-b, -b, z) for b, z in ((0.171, 0.08), (0.146, 2.0))], 0.020, "TownPlaster", "edge", 0.55, foot=0.12)
    hip(a, (0, 0), (-1, -1), "hip")
    soil(a, 0.18, 0.5)


def plaster_end(a):
    """The end of a wall at an opening: a post with a coat of its own under a small roof. It begins where the wall ends and is 0.4 m long."""
    crisp(a, 38)
    white_wall(a, (0, 0, 0), (1, 0, 0), 0.34, "w", ((1,), (2,)), begin=0.0)
    for s in (-1, 1):
        timber(a, (0.352, s * 0.135, 0.02), (0.352, s * 0.120, 2.02), 0.11, 0.11, "TownWood", ("post", s), up=(1, 0, 0), bevel=0.012, wear=0.006, seg=0.3, tone=0.45)
    timber(a, (0.352, -0.22, 0.62), (0.352, 0.22, 0.62), 0.05, 0.10, "TownWood", "tie0", up=(0, 0, 1), bevel=0.006, seg=0.3, tone=0.5)
    timber(a, (0.352, -0.22, 1.90), (0.352, 0.22, 1.90), 0.05, 0.12, "TownWood", "tie1", up=(0, 0, 1), bevel=0.006, seg=0.3, tone=0.5)
    soil(a, 0.30, 0.55)


def mud_wall(a, origin, along, length, key, squares=((0, 1), (2, 0)), begin=0.0, mitre=(None, None), tone=0.5, first_post=0.5, rough=0.020):
    """An earth wall, rammed layer on layer between posts, broader at its foot, with a roof of tiles: it stands round what belongs to the castle. The layers lie at the same
    heights in every piece, they only wander between its ends."""
    o, t, n = leg(origin, along)
    base, top, height, z0 = 0.43, 0.30, 1.86, 0.16
    first, g, layers = len(a.V), rng(a.name, key), rng("layers of the earth wall")
    lean = lambda z: base + (top - base) * np.clip((np.asarray(z, float) - z0) / (height - z0), 0, 1)
    lines = [z0]
    while lines[-1] < height - 0.18:
        lines.append(lines[-1] + layers.uniform(0.08, 0.17))
    lines = np.array(lines[1:])
    shades, seat = layers.uniform(-0.17, 0.17, len(lines) + 1), g.uniform(0, 50)
    groove = lambda z: -0.006 * smoothstep(0.022, 0.005, np.min(np.abs(np.asarray(z, float)[..., None] - lines), -1))
    rows = np.sort(np.concatenate([[z0, height]] + [lines + d for d in (-0.022, -0.005, 0.005, 0.022)]))
    rest = lambda u, z: smoothstep(0.0, 0.6, np.minimum(u, length - u)) * smoothstep(0.0, 0.10, np.minimum(z - z0, height - z))
    wave = lambda u, z: (0.030 * noise(np.stack([u * 0.9 + seat, z * 0.8, 0 * u], -1), 1.0, 5) + 0.012 * noise(np.stack([u * 3.1 + seat, z * 2.0, 0 * u], -1), 1.0, 8)) * rest(u, z)
    worn = lambda u, z: 0.6 + rest(u, z) * (2.2 * noise(np.stack([u * 1.3 + seat, z * 4.0, 0 * u], -1), 1.0, 6) - 0.2)          # here the rain washed a line out, there it smoothed it
    shown = lambda z: tone + np.interp(z, np.stack([lines - 0.022, lines + 0.022], 1).reshape(-1), np.stack([shades[:-1], shades[1:]], 1).reshape(-1))
    start = two_faces(a, o, t, n, length, lean, mitre, key, squares, begin, z0, height, "TownEarth", shown, lambda u, z: groove(z) * np.clip(worn(u, z), 0, 2.0), wave, rough=rough, rows=rows)
    for s, along_it in ((1, o), (-1, o + t * length)):
        out, way = n * s, t * s
        count = max(1, int(round(length / 2.0)))
        for k in range(count):
            u = (k + first_post) * length / count
            p = along_it + way * u + out * 0.012
            timber(a, p + out * (base - 0.02) + [0, 0, z0 - 0.03], p + out * (top - 0.02) + [0, 0, height - 0.02], 0.13, 0.10, "TownWood", (key, "post", s, k), up=out, bevel=0.012, wear=0.007, seg=0.3, tone=g.uniform(0.35, 0.65))
    for k, (at, d) in enumerate(((o, -t), (o + t * length, t))):
        if mitre[k] is None:
            side = np.cross([0, 0, 1.0], d)
            face = lambda u, z, e, at=at, d=d, side=side: at + (np.asarray(u, float) * (lean(z) + 0.6 * groove(z)) / base)[..., None] * side + np.asarray(e, float)[..., None] * d + np.asarray(z, float)[..., None] * np.array([0, 0, 1.0])
            gable_board(a, at - d * 0.012, d, 0.658, 1.924, 2.20, (key, "board", k))
            weathered(a, face, -base, base, z0, height + 0.08, "TownEarth", (key, "end", k), (0,), (z0, 1.95), shown, begin=-0.9, rows=np.append(rows[:-1], height + 0.08))
    footing_row(a, o, t, n, length, base, (key, "stones"), 0.26)
    for k, (at, d) in enumerate(((o, -t), (o + t * length, t))):
        if mitre[k] is None:                                   # the two rows leave a hollow under the clay: stones across its end
            side = np.cross([0, 0, 1.0], d)
            footing_row(a, at - side * (base - 0.20), side, d, 2 * (base - 0.20), -0.050, (key, "across", k), 0.26, both=False)
    pitch, c = 0.42, math.hypot(1, 0.42)
    top_z = 2.20
    for s in (1, -1):
        place, off = slope_at(o + [0, 0, top_z], t, n * s, pitch)
        run = 0.66 * c
        count = max(2, int(round(length / 0.33)))
        u = (np.arange(count) + 0.5) * length / count
        laths(a, place(u, 0.10, -0.032), place(u, run - 0.03, -0.032), 0.060, 0.062, off, "TownWoodDark", (key, "rafter", s), 0.005, g.uniform(0.3, 0.6, count), ends=(False, True))
        casket(a, [place(np.array(u), np.array(q), np.array(d)) for u in (0.0, length) for q, d in ((0.0, 0.0), (run, 0.0), (run, 0.028), (0.0, 0.028))], "TownWoodDark", 0.35)
        tiles(a, place, off, 0, length, run + 0.05, (key, "tiles", s), base=0.034, pitch=0.25)
        timber(a, o + n * s * 0.36 + [0, 0, height + 0.02], o + t * length + n * s * 0.36 + [0, 0, height + 0.02], 0.10, 0.11, "TownWoodDark", (key, "purlin", s), bevel=0.008, seg=0.4, tone=0.4)
    under = np.stack([[o + t * u + n * s * 0.32 + [0, 0, height + 0.05] for u in (0.0, length)] for s in (1, -1)])
    a.add(under.reshape(-1, 3), [(0, 1, 3, 2)], np.array([[0, 0], [1, 0], [1, 1], [0, 1]]) * 0.1, "TownWoodDark", tone=0.1)
    tile_ridge(a, o + [0, 0, top_z + 0.070], o + t * length + [0, 0, top_z + 0.070], (key, "ridge"), 2, 0.22, ends=(False, False))
    mossy(a, 0.65, first, low=0.12)
    for plane in mitre:
        if plane is not None:
            cut(a, first, *plane, t)
    hull(a, o, t, start, length, 0.90, 0.66)


def mud_straight(front, back):
    """Four metres of earth wall, A, D and E as with the white ones."""
    def make(a):
        crisp(a, 38)
        mud_wall(a, (0, 0, 0), (1, 0, 0), 4.0, "w", (front, back))
        soil(a, 0.24, 0.5)
    return make


def mud_old(a):
    """Two metres where the rain got in: the coat is washed off and the layers are hollow."""
    crisp(a, 38)
    mud_wall(a, (0, 0, 0), (1, 0, 0), 2.0, "w", ((3,), (~3,)), tone=0.44, rough=0.045)
    soil(a, 0.24, 0.5)


def mud_corner(a):
    """Two walls of 2 m from the corner, along +X and along +Y. Its outer side looks to -X and -Y."""
    crisp(a, 38)
    q = math.sqrt(0.5)
    mud_wall(a, (-0.8, 0, 0), (1, 0, 0), 2.8, "x", ((2, 1), (0, 1)), 0.8, mitre=(((0, 0, 0), (-q, q, 0)), None), first_post=0.62)
    mud_wall(a, (0, -0.8, 0), (0, 1, 0), 2.8, "y", ((~2, 0), (~0, ~2)), 0.8, mitre=(((0, 0, 0), (q, -q, 0)), None), first_post=0.62)
    hip(a, (0, 0), (-1, -1), "hip", 0.66, 2.20, 0.42, False)
    soil(a, 0.24, 0.5)


def mud_gate(a):
    """A gate of two posts with a roof of tiles in the earth wall, 3 m wide between the posts; the wall goes on at 2 m on both sides. The leaves are SM_RoomTownGateLeaf_B."""
    crisp(a, 38)
    g = rng(a.name)
    for s in (-1, 1):
        x = s * 1.64
        block(a, (x, 0, 0.04), (0.46, 0.46, 0.24), "Stone", ("base", s), 6, 0.03, 4, flat=True, tone=0.4)
        timber(a, (x, 0, 0.15), (x, 0, 3.02), 0.28, 0.28, "TownWood", ("post", s), up=(0, -1, 0), bevel=0.018, wear=0.007, bow=0.001, seg=0.25, tone=0.45)
        for y in (0.0,):
            timber(a, (x, 0.85, 0.02), (x, 0.80, 2.30), 0.16, 0.16, "TownWood", ("stay", s), up=(0, -1, 0), bevel=0.012, wear=0.005, seg=0.3, tone=0.5)
            for z in (0.75, 1.95):
                timber(a, (x, 0.0, z), (x, 0.98, z), 0.06, 0.13, "TownWood", ("through", s, z), bevel=0.008, seg=0.3, tone=0.5)
        block(a, (x, 0.84, 0.0), (0.32, 0.32, 0.16), "Stone", ("base2", s), 4, 0.03, 3, flat=True, tone=0.4)
        # The end of the earth wall against the post.
        place = wall_at((min(s * 1.77, s * 2.0), -0.10, 0), (1, 0, 0), (0, -1, 0))
        weathered(a, place, 0, 0.23, 0.10, 2.35, "TownEarth", ("sleeve", s), (0,), (0.10, 1.99), begin=-0.9)
        back = wall_at((max(s * 1.77, s * 2.0), 0.10, 0), (-1, 0, 0), (0, 1, 0))
        weathered(a, back, 0, 0.23, 0.10, 2.35, "TownEarth", ("sleeveback", s), (0,), (0.10, 1.99), begin=-0.6)
        ribbon(a, np.array([[[s * 2.0, -0.10 * s, 0.1], [s * 2.0, -0.10 * s, 2.35]], [[s * 2.0, 0.10 * s, 0.1], [s * 2.0, 0.10 * s, 2.35]]]), "TownClay", 0.45)
        timber(a, (s * 1.77, 0, 2.37), (s * 2.0, 0, 2.37), 0.26, 0.06, "TownWoodDark", ("sleevecap", s), seg=0.5, tone=0.4)
    timber(a, (-2.12, 0, 2.86), (2.12, 0, 2.86), 0.24, 0.30, "TownWood", "lintel", bevel=0.020, wear=0.008, bow=0.002, seg=0.25, tone=0.5)
    timber(a, (-1.52, 0.06, 0.06), (1.52, 0.06, 0.06), 0.16, 0.07, "TownWoodDark", "threshold", bevel=0.012, wear=0.008, seg=0.25, tone=0.5)
    pitch, c, half = 0.50, math.hypot(1, 0.50), 2.30
    ridge = np.array([0, 0.04, 3.02 + 0.56 + 0.08])
    for k, x in enumerate((-1.64, 0.0, 1.64)):                    # arms across the lintel carry the roof
        timber(a, (x, -0.86, 3.07), (x, 0.94, 3.07), 0.15, 0.15, "TownWood", ("arm", k), bevel=0.014, wear=0.005, seg=0.3, tone=0.5)
        timber(a, (x, 0.04, 3.12), (x, 0.04, 3.56), 0.13, 0.13, "TownWood", ("strut", k), up=(0, -1, 0), bevel=0.010, seg=0.3, tone=0.5)
    timber(a, (-half + 0.06, 0.04, 3.55), (half - 0.06, 0.04, 3.55), 0.13, 0.15, "TownWood", "ridgepole", bevel=0.010, seg=0.4, tone=0.45)
    for s in (1, -1):
        timber(a, (-half + 0.06, 0.04 - s * 0.80, 3.19), (half - 0.06, 0.04 - s * 0.80, 3.19), 0.11, 0.12, "TownWood", ("purlin", s), bevel=0.010, seg=0.4, tone=0.45)
        place, off = slope_at(ridge, (1, 0, 0), (0, -s, 0), pitch)
        run = 1.16 * c
        u = np.linspace(-half + 0.08, half - 0.08, 15)
        laths(a, place(u, 0.0, -0.036), place(u, run - 0.03, -0.036), 0.062, 0.070, off, "TownWood", ("rafter", s), 0.005, g.uniform(0.3, 0.6, 15), ends=(False, True))
        cuts = np.linspace(0, run + 0.02, 7)
        mids = (cuts[:-1] + cuts[1:]) / 2
        laths(a, place(0 * mids - half, mids, 0.008), place(0 * mids + half, mids, 0.008), np.diff(cuts) - 0.003, 0.016, off, "TownWoodDark", ("sheet", s), 0.001, g.uniform(0.3, 0.6, 6))
        tiles(a, place, off, -half, half, run + 0.06, ("tiles", s), base=0.040, fine=False)
        for e in (-1, 1):
            timber(a, place(np.array(e * (half - 0.02)), np.array(0.0), np.array(-0.05)), place(np.array(e * (half - 0.02)), np.array(run), np.array(-0.05)), 0.035, 0.17, "TownWood", ("verge", s, e), up=off, bevel=0.006, seg=0.4, tone=0.5)
        a.ucx_hull([place(np.array(v), np.array(q), np.array(d)) for v in (-half, half) for q in (0.0, run) for d in (-0.06, 0.12)])
    tile_ridge(a, ridge + [-half, 0, 0.085], ridge + [half, 0, 0.085], "ridge", 4, 0.26)
    soil(a, 0.34, 0.55)
    mossy(a, 0.55, low=0.12)
    for s in (-1, 1):
        a.ucx_box((s * 1.75, 0, 1.45), (0.50, 0.34, 2.9))
        a.ucx_box((s * 1.64, 0.83, 1.15), (0.20, 0.20, 2.3))
    a.ucx_box((0, 0, 2.95), (4.2, 0.3, 0.42))


def heavy_leaf(a):
    """One leaf of a castle gate, 1.5 m wide: thick boards, iron straps with nails, the ring to pull it. Pivot at the hinge on the ground, along +X, outside to -Y."""
    crisp(a, 38)
    g = rng(a.name)
    wide, tall, z0 = 1.485, 2.60, 0.10
    front, back = wall_at((0, 0, 0), (1, 0, 0), (0, -1, 0)), wall_at((wide, 0, 0), (-1, 0, 0), (0, 1, 0))
    planks(a, front, 0.10, wide - 0.005, z0, z0 + tall, "TownWood", "boards", wide=(0.22, 0.34), thick=0.055, d=0.0, tone=(0.3, 0.6), uneven=0.003)
    timber(a, (0.055, 0, z0 - 0.03), (0.055, 0, z0 + tall + 0.05), 0.11, 0.11, "TownWood", "stile", up=(0, -1, 0), bevel=0.010, wear=0.004, bow=0, seg=0.3, tone=0.45)
    for k, z in enumerate((0.32, 1.02, 1.72, 2.42)):
        timber(a, (0.05, 0.055, z), (wide - 0.02, 0.055, z), 0.055, 0.14, "TownWood", ("ledge", k), bevel=0.008, wear=0.003, seg=0.4, tone=0.45)
        laths(a, [(0.0, -0.033, z)], [(wide - 0.01, -0.033, z)], 0.085, 0.008, (0, -1, 0), "IronForged", ("strap", k), 0.002, 0.45)
        x = np.linspace(0.10, wide - 0.08, 9)
        for q in x:
            e = np.linspace(0, 2 * math.pi, 7)[:-1]
            R = np.stack([np.stack([q + r * np.cos(e), 0 * e - d, z + r * np.sin(e)], -1) for r, d in ((0.021, 0.036), (0.018, 0.044), (0.006, 0.050))])
            ribbon(a, R, "IronForged", 0.5, closed=True, flip=True)
            a.add(R[2], [tuple(range(6))], R[2][:, [0, 2]] / 0.6, "IronForged", tone=0.5)
    laths(a, [(wide - 0.035, -0.033, z0)], [(wide - 0.035, -0.033, z0 + tall)], 0.06, 0.007, (0, -1, 0), "IronForged", "edge", 0.002, 0.4)
    q = np.linspace(0, ROUND, 15)
    tube(a, np.stack([wide - 0.20 + 0.055 * np.sin(q), 0 * q - 0.055, 1.24 - 0.055 + 0.055 * np.cos(q)], -1), 0.0075, "IronForged", "ring", 6, caps=(False, False))
    tube(a, [(wide - 0.20, -0.02, 1.245), (wide - 0.20, -0.066, 1.248), (wide - 0.20, -0.02, 1.225)], 0.007, "IronForged", "eye", 5)
    timber(a, (wide - 0.62, 0.105, 1.30), (wide - 0.06, 0.105, 1.30), 0.06, 0.09, "TownWoodDark", "bar", bevel=0.008, seg=0.3, tone=0.6)
    soil(a, 0.34, 0.6)
    a.ucx_box((wide / 2, 0, z0 + tall / 2), (wide, 0.12, tall))


def mirrored(function):
    """The same piece for the other side of a gate."""
    def make(a):
        function(a)
        a.V = [V * [-1, 1, 1] for V in a.V]
        a.ucx = [P * [-1, 1, 1] for P in a.ucx]
        ends = np.cumsum([0] + [len(f) for f in a.faces])        # a mirrored face turns its corners round, and with them their places in the texture
        order = np.concatenate([np.arange(low, high)[::-1] for low, high in zip(ends[:-1], ends[1:])])
        a.uv, a.faces = [np.concatenate(a.uv)[order]], [f[::-1] for f in a.faces]
    return make


def store_walls(a, x0, x1, y0, y1, top, key, skirt=1.10, gables=None, door=None, tone=0.55, squares=(0, ~2, 1, ~0, 2, ~1)):
    """Four thick white walls, boards against splashing rain round their foot. gables(u) above the short sides; door: (x0, x1, top) left open in the front."""
    walls = {"front": ((x0, y0, 0), (1, 0, 0), (0, -1, 0), x1 - x0), "right": ((x1, y0, 0), (0, 1, 0), (1, 0, 0), y1 - y0), "rear": ((x1, y1, 0), (-1, 0, 0), (0, 1, 0), x1 - x0), "left": ((x0, y1, 0), (0, -1, 0), (-1, 0, 0), y1 - y0)}
    for name, (o, t, n, length) in walls.items():
        place = wall_at(o, t, n)
        def inward(u, z, d, place=place, length=length):                  # the walls lean in a little, all four alike, so that they meet at the corners
            u, lean = np.asarray(u, float), 0.035 * np.asarray(z, float) / top
            return place(length / 2 + (u - length / 2) * (1 - 2 * lean / length), z, np.asarray(d, float) - lean)
        parts, low = [(0.0, length)], skirt - 0.05
        sheets = [(0.0, length, low)]
        if name == "front" and door:
            d0, d1 = door[0] - x0, door[1] - x0
            parts = [(0.0, d0), (d1, length)]
            sheets = [(0.0, d0 - 0.03, low), (d0 - 0.04, d1 + 0.04, door[2] + 0.03), (d1 + 0.03, length, low)]          # the frame of the door covers the edges
        wide, turn = length / round(length / 2.9), list(walls).index(name) * 2
        for u0, u1, z0 in sheets:                                         # above the boards: the sheet from where its mud ends, half as big again
            weathered(a, inward, u0, u1, z0, top, "TownCoat", (key, name), (squares[turn:] + squares[:turn]), (0.62 + 1.38 * (z0 - low) / (top - low), 2.0), tone, span=wide, step=0.4)
        for k, (u0, u1) in enumerate(parts):
            planks(a, place, u0 + 0.01, u1 - 0.01, 0.14, skirt, "TownWoodDark", (key, name, "skirt", k), wide=(0.15, 0.27), thick=0.018, d=0.024, tone=(0.2, 0.6), uneven=0.004)
            for q, z in enumerate((0.30, 0.68, skirt + 0.012)):
                p0, p1 = place(np.array(u0), np.array(z), np.array(0.044)), place(np.array(u1), np.array(z), np.array(0.044))
                timber(a, p0, p1, 0.05 if q == 2 else 0.026, 0.055 if q == 2 else 0.045, "TownWoodDark", (key, name, "rail", k, q), bevel=0.005, wear=0.002, seg=0.5, tone=0.4)
        if gables is not None and name in gables:
            rise = gables[name]
            high = float(rise(length / 2))
            tilted = lambda u, z, d, inward=inward: inward(u, top + (np.asarray(z, float) - top) * rise(np.asarray(u, float)) / high, d)
            coat(a, tilted, 0, length, top, top + high, "TownPlaster", (key, name, "gable"), tone + 0.02, foot=-3, streaks=0.25, damp=0, step=0.3)
            p0, p1 = (np.array(inward(u, top - 0.04, 0.0)) for u in (0.0, length))
            timber(a, p0, p1, 0.09, 0.11, "TownPlaster", (key, name, "ledge"), bevel=0.02, wear=0.003, bow=0, seg=0.6, tone=tone - 0.05)
        corner = [np.array(inward(0.018, z, -0.018)) for z in (skirt - 0.05, top - 0.02)]
        bead(a, corner, 0.024, "TownPlaster", (key, name, "edge"), tone)
        o, t, n = np.array(o, float), np.array(t, float), np.array(n, float)
        g = rng(a.name, key, name, "stones")
        u = 0.0
        k = 0
        while u < length - 0.02:
            w = min(g.uniform(0.32, 0.58), length - u)
            w = length - u if length - u - w < 0.18 else w
            block(a, o + t * (u + w / 2) - n * 0.055 + [0, 0, 0.055], (w - 0.008, 0.26, 0.26) if abs(t[0]) > 0.5 else (0.26, w - 0.008, 0.26), "TownCobble", (key, name, "foot", k), 3, 0.02, 3, 0.008, tone=g.uniform(0.3, 0.65))
            u += w
            k += 1


def store_door(a, x0, x1, y, top, key, floor=0.24, d=0.16):
    """The opening of a storehouse: two steps of plaster round it, a sliding door of thick boards with an iron lock, a stone to step on."""
    g = rng(a.name, key, "storedoor")
    front = wall_at((0, y, 0), (1, 0, 0), (0, -1, 0))
    for k, (grow, out) in enumerate(((0.16, 0.030), (0.08, 0.012))):
        w = 0.085
        for s, x in ((-1, x0 - grow + w / 2), (1, x1 + grow - w / 2)):
            timber(a, (x, y - out, floor - 0.06), (x, y - out, top + grow - w), w, 0.10, "TownPlaster", (key, "jamb", k, s), up=(0, -1, 0), bevel=0.012, wear=0.003, bow=0, seg=0.2, tone=0.55)
        timber(a, (x0 - grow, y - out, top + grow - w / 2), (x1 + grow, y - out, top + grow - w / 2), 0.10, w, "TownPlaster", (key, "head", k), bevel=0.012, wear=0.003, bow=0, seg=0.2, tone=0.55)
    for s, x in ((1, x0), (-1, x1)):                      # reveals
        P = np.array([[[x, y - 0.03, floor], [x, y - 0.03, top]], [[x, y + d + 0.05, floor], [x, y + d + 0.05, top]]])
        ribbon(a, P, "TownPlaster", 0.40, flip=s < 0)
    P = np.array([[[x0, y - 0.03, top], [x1, y - 0.03, top]], [[x0, y + d + 0.05, top], [x1, y + d + 0.05, top]]])
    ribbon(a, P, "TownPlaster", 0.32, flip=False)
    timber(a, (x0 - 0.12, y - 0.01, floor - 0.05), (x1 + 0.12, y - 0.01, floor - 0.05), 0.30, 0.11, "TownWoodDark", (key, "sill"), bevel=0.012, wear=0.007, seg=0.25, tone=0.6)
    board_door(a, front, x0 - 0.01, x1 + 0.01, floor, top, (key, "door"), d=-d + 0.02, battens=6, mat="TownWood")
    x = (x0 + x1) / 2 + 0.22                              # the lock: a bar in two staples
    laths(a, [(x - 0.13, y + d - 0.075, 1.12)], [(x + 0.13, y + d - 0.075, 1.12)], 0.05, 0.035, (0, -1, 0), "IronForged", (key, "lock"), 0.005, 0.5)
    for q in (-0.10, 0.10):
        tube(a, [(x + q, y + d - 0.03, 1.155), (x + q, y + d - 0.095, 1.155), (x + q, y + d - 0.095, 1.085), (x + q, y + d - 0.03, 1.085)], 0.007, "IronForged", (key, "staple", q), 5)
    block(a, ((x0 + x1) / 2, y - 0.36, 0.05), (1.25, 0.42, 0.16), "Stone", (key, "step"), 6, 0.025, 5, flat=True, tone=0.45)


def small_window(a, place, u, z, w, h, key, d=0.0):
    """A small high window in a white wall: a raised frame, wooden bars, darkness."""
    put = lambda x, y, e: np.array(place(np.array(float(x)), np.array(float(y)), np.array(float(e))))
    out = put(0, 0, 1) - put(0, 0, 0)
    P = np.stack([put(u - w / 2, z - h / 2, d + 0.006), put(u + w / 2, z - h / 2, d + 0.006), put(u + w / 2, z + h / 2, d + 0.006), put(u - w / 2, z + h / 2, d + 0.006)])
    a.add(P, [(0, 1, 2, 3)], P[:, 1:] * 0.1, "TownWoodDark", tone=0.02)
    for k, e in enumerate((-1, 1)):
        timber(a, put(u + e * (w / 2 + 0.03), z - h / 2 - 0.065, d + 0.022), put(u + e * (w / 2 + 0.03), z + h / 2 + 0.065, d + 0.022), 0.075, 0.075, "TownPlaster", (key, "v", k), up=out, bevel=0.012, wear=0.002, bow=0, seg=0.2, tone=0.55)
        timber(a, put(u - w / 2, z + e * (h / 2 + 0.03), d + 0.022), put(u + w / 2, z + e * (h / 2 + 0.03), d + 0.022), 0.075, 0.075, "TownPlaster", (key, "h", k), up=out, bevel=0.012, wear=0.002, bow=0, seg=0.2, tone=0.55 - 0.1 * e)
    x = np.linspace(u - w / 2, u + w / 2, max(3, int(w / 0.095)) + 1)[1:-1]
    laths(a, place(x, z - h / 2, d + 0.020), place(x, z + h / 2, d + 0.020), 0.040, 0.030, out, "TownWood", (key, "bars"), 0.004, 0.45, ends=(False, False))


def store_tiled(a):
    """The rice store of the castle: 6 m along the lane and 4.6 m deep, walls a foot thick, tiles on its roof. The door is in the long side."""
    crisp(a, 38)
    hx, y1, top, pitch = 2.86, 4.6, 3.05, 0.52
    c, mid = math.hypot(1, pitch), y1 / 2
    rise = lambda u: pitch * np.minimum(u, y1 - u) + 0.10
    store_walls(a, -hx, hx, 0.0, y1, top, "s", gables={"left": rise, "right": rise}, door=(-0.62, 0.62, 2.02))
    store_door(a, -0.62, 0.62, 0.0, 2.02, "s")
    for s, o, t in ((1, (hx, 0, 0), (0, 1, 0)), (-1, (-hx, y1, 0), (0, -1, 0))):
        small_window(a, wall_at(o, t, (s, 0, 0)), mid, 3.25, 0.62, 0.40, ("window", s), d=-0.035)
    for s, y in ((1, 0.0), (-1, y1)):                     # the eaves are wrapped in plaster, step over step
        for k, (z, out, h) in enumerate(((top - 0.14, 0.05, 0.16), (top + 0.01, 0.13, 0.16), (top + 0.045, 0.23, 0.08))):
            timber(a, (-hx - 0.03, y - s * (out - 0.12), z), (hx + 0.03, y - s * (out - 0.12), z), 0.30, h, "TownPlaster", ("band", s, k), bevel=0.02, wear=0.004, bow=0, seg=0.25, tone=0.50 - 0.05 * k)
    ridge = np.array([0, mid, top + 0.10 + pitch * mid + 0.12])
    half, g = 2.98, rng(a.name)
    for s in (1, -1):
        place, off = slope_at(ridge, (1, 0, 0), (0, -s, 0), pitch)
        run = (mid + 0.52) * c
        P = np.stack([place(np.array([-half, half]), np.array(q), np.array(d)) for q, d in ((0.0, -0.05), (run, -0.05), (run, 0.03))]).reshape(-1, 3)
        faces = []
        for f, want in (([0, 1, 3, 2], -off), ([2, 3, 5, 4], np.array([0, -s, 0.0]))):
            faces.append(f if np.cross(P[f[1]] - P[f[0]], P[f[2]] - P[f[1]]) @ want > 0 else f[::-1])
        a.add(P, faces, np.tile([[0.05, 0.1], [0.4, 0.1], [0.4, 0.4], [0.05, 0.4]], (2, 1)), "TownPlaster", tone=0.42)
        # The same sheet once more, its face up: a face that looks away from the moon stops none of its light, and far off, where the tiles are drawn coarser, rows of dots fell through their joints.
        a.add(P[:4] + off * 0.004, [faces[0][::-1]], np.array([[0.05, 0.1], [0.4, 0.1], [0.4, 0.4], [0.05, 0.4]]), "TownPlaster", tone=0.1)
        tiles(a, place, off, -half, half, run + 0.05, ("tiles", s), base=0.036, fine=False)
        for e in (-1, 1):                                 # the verge is plastered too
            timber(a, place(np.array(e * (half - 0.045)), np.array(0.0), np.array(-0.09)), place(np.array(e * (half - 0.045)), np.array(run), np.array(-0.09)), 0.085, 0.22, "TownPlaster", ("verge", s, e), up=off, bevel=0.015, wear=0.003, bow=0, seg=0.3, tone=0.5)
        a.ucx_hull([place(np.array(v), np.array(q), np.array(d)) for v in (-half, half) for q in (0.0, run) for d in (-0.05, 0.12)])
    tile_ridge(a, ridge + [-half, 0, 0.080], ridge + [half, 0, 0.080], "ridge", 5, 0.28)
    door_roof(a, -1.10, 1.10, 0.0, 2.55, 0.80, "canopy")
    soil(a, 0.30, 0.6)
    mossy(a, 0.6, low=0.10)
    a.ucx_box((0, mid, 1.6), (2 * hx + 0.10, y1 + 0.10, 3.2))


def door_roof(a, x0, x1, y, z, reach, key):
    """A small roof of boards over a door, on two arms."""
    pitch, c, g = 0.32, math.hypot(1, 0.32), rng(a.name, key)
    place, off = slope_at((0, y, z), (1, 0, 0), (0, -1, 0), pitch)
    run = reach * c
    for k, x in enumerate((x0 + 0.20, x1 - 0.20)):
        timber(a, (x, y + 0.02, z - 0.36), (x, y - reach + 0.10, z - 0.36), 0.075, 0.095, "TownWood", (key, "arm", k), bevel=0.008, seg=0.3, tone=0.5)
        timber(a, (x, y - 0.02, z - 0.70), (x, y - 0.50, z - 0.40), 0.055, 0.065, "TownWood", (key, "strut", k), bevel=0.006, seg=0.3, tone=0.45)
    timber(a, (x0 + 0.03, y - reach + 0.17, z - 0.27), (x1 - 0.03, y - reach + 0.17, z - 0.27), 0.075, 0.075, "TownWood", (key, "purlin"), bevel=0.007, seg=0.4, tone=0.45)
    u = np.linspace(x0 + 0.05, x1 - 0.05, 7)
    laths(a, place(u, 0.0, -0.026), place(u, run - 0.03, -0.026), 0.045, 0.050, off, "TownWood", (key, "rafter"), 0.004, g.uniform(0.3, 0.6, 7), ends=(False, True))
    cuts = np.linspace(0, run + 0.01, 5)
    mids = (cuts[:-1] + cuts[1:]) / 2
    laths(a, place(0 * mids + x0, mids, 0.006), place(0 * mids + x1, mids, 0.006), np.diff(cuts) - 0.003, 0.012, off, "TownWoodDark", (key, "sheet"), 0.001, g.uniform(0.3, 0.6, 4))
    shakes(a, place, off, x0, x1, run + 0.04, (key, "boards"), base=0.012, exposed=0.26)
    weights(a, place, x0, x1, [run * 0.72], (key, "weights"), every=0.6, size=(0.15, 0.22))
    timber(a, (x0, y - 0.01, z + 0.075), (x1, y - 0.01, z + 0.075), 0.03, 0.10, "TownWood", (key, "flash"), bevel=0.004, seg=0.5, tone=0.5)


def store_boarded(a):
    """The storehouse of a merchant: 4 m wide with its gable to the street, 6 m deep. Its vault is closed with clay and plaster; the roof of boards stands on it like a hat,
    so that it may burn off and leave what lies below."""
    crisp(a, 38)
    hx, y1, top, pitch = 1.84, 5.6, 2.90, 0.50
    c = math.hypot(1, pitch)
    rise = lambda u: 0.42 * (hx - np.abs(np.asarray(u, float) - hx)) + 0.02
    store_walls(a, -hx, hx, 0.0, y1, top, "s", gables={"front": rise, "rear": rise}, door=(-0.95, 0.15, 1.98), tone=0.50, squares=(1, 2, ~1, ~2, 0, ~0))
    store_door(a, -0.95, 0.15, 0.0, 1.98, "s")
    small_window(a, wall_at((0, 0, 0), (1, 0, 0), (0, -1, 0)), 0.0, 3.05, 0.50, 0.32, "window", d=-0.035)
    small_window(a, wall_at((0, y1, 0), (-1, 0, 0), (0, 1, 0)), 0.0, 3.0, 0.50, 0.32, "windowback", d=-0.035)
    high = float(rise(hx))
    for s in (1, -1):                                     # the plastered vault
        P = np.array([[[0, -0.03, top + high + 0.05], [0, y1 + 0.03, top + high + 0.05]], [[s * (hx + 0.10), -0.03, top + 0.01], [s * (hx + 0.10), y1 + 0.03, top + 0.01]]])
        ribbon(a, P, "TownPlaster", 0.40, flip=s < 0)
        for y, d in ((-0.03, -1), (y1 + 0.03, 1)):
            timber(a, (0, y, top + high), (s * (hx + 0.09), y, top - 0.02), 0.09, 0.11, "TownPlaster", ("rim", s, d), bevel=0.012, wear=0.003, bow=0, seg=0.3, tone=0.5)
        timber(a, (s * (hx + 0.03), -0.04, top - 0.05), (s * (hx + 0.03), y1 + 0.04, top - 0.05), 0.16, 0.13, "TownPlaster", ("eave", s), bevel=0.015, wear=0.003, bow=0, seg=0.3, tone=0.5)
    z = top + high + 0.32
    for k, y in enumerate(np.linspace(0.25, y1 - 0.25, 4)):          # trestles that carry the roof clear of the vault
        for s in (1, -1):
            timber(a, (0, y, z - 0.10), (s * (hx + 0.02), y, z - 0.10 - (hx + 0.02) * pitch), 0.09, 0.09, "TownWoodDark", ("beam", k, s), bevel=0.006, seg=0.6, tone=0.35)
            for x in (0.35, hx - 0.15):
                timber(a, (s * x, y, top + 0.42 * (hx - x) - 0.02), (s * x, y, z - 0.10 - pitch * x), 0.08, 0.08, "TownWoodDark", ("stub", k, s, x), up=(0, -1, 0), bevel=0.006, seg=0.5, tone=0.35)
    length = (y1 + 0.50 + 0.45) / 2
    board_roof(a, (0, y1 / 2, z), (0, 1, 0), length, (1.96 * c - 0.05,) * 2, pitch, "roof", inner=(0.30, 0.30), poles=(0.32, 0.80), every=0.95, new=0.02)
    door_roof(a, -1.45, 0.60, 0.0, 2.55, 0.70, "canopy")
    soil(a, 0.30, 0.6)
    mossy(a, 0.55)
    a.ucx_box((0, y1 / 2, 1.6), (2 * hx + 0.10, y1 + 0.10, 3.2))
    for s in (1, -1):
        place, _ = slope_at((0, y1 / 2, z), (0, 1, 0), (s, 0, 0), pitch)
        a.ucx_hull([place(np.array(v), np.array(q), np.array(d)) for v in (-length, length) for q in (0.0, 1.9 * c) for d in (-0.05, 0.10)])


# Gates, the bridge and the castle ------------------------------------------------------------------------------------------
def street_gate(a):
    """The wooden gate that closes a street at night (kido): two posts and two rails through them, 3 m clear, and a fence of bars on both sides to the houses."""
    crisp(a, 38)
    g = rng(a.name)
    for s in (-1, 1):
        x = s * 1.63
        block(a, (x, 0, 0.02), (0.44, 0.44, 0.20), "Stone", ("base", s), 5, 0.03, 4, flat=True, tone=0.4)
        timber(a, (x, 0, 0.10), (x + s * 0.01, 0, 3.32), 0.24, 0.24, "TownWood", ("post", s), up=(0, -1, 0), bevel=0.016, wear=0.007, bow=0.002, seg=0.25, tone=0.5)
        timber(a, (x, 0.92, 0.0), (x, 0.10, 2.30), 0.12, 0.13, "TownWood", ("stay", s), up=(0, -1, 0), bevel=0.012, wear=0.005, seg=0.3, tone=0.4)
        timber(a, (x, 0.95, -0.05), (x, 0.95, 0.32), 0.15, 0.15, "TownWood", ("peg", s), up=(0, -1, 0), bevel=0.012, seg=0.2, tone=0.4)
        end = s * 2.95
        timber(a, (end, 0, -0.05), (end, 0.01, 2.36), 0.17, 0.17, "TownWood", ("side", s), up=(0, -1, 0), bevel=0.014, wear=0.006, seg=0.3, tone=0.55)
        for k, z in enumerate((0.42, 1.25, 2.08)):
            timber(a, (x + s * 0.10, 0, z), (end + s * 0.13, 0, z), 0.05, 0.12, "TownWood", ("rail", s, k), bevel=0.007, seg=0.3, tone=g.uniform(0.35, 0.6))
        u = np.linspace(x + s * 0.22, end - s * 0.16, 7)
        laths(a, np.stack([u, 0 * u - 0.055, 0 * u + 0.06], -1), np.stack([u + g.normal(0, 0.008, 7), 0 * u - 0.055, 2.32 + g.uniform(-.05, .05, 7)], -1), 0.075, 0.058, (0, -1, 0), "TownWood", ("bars", s), 0.007, g.uniform(0.3, 0.7, 7), dirt=0.0)
        a.ucx_box(((x + end) / 2, -0.02, 1.2), (abs(end - x) + 0.25, 0.14, 2.4))
        a.ucx_box((x, 0, 1.65), (0.26, 0.26, 3.3))
        a.ucx_beam((x, 0.93, 0.0), (x, 0.12, 2.28), 0.075, 6)
    for k, (z, h) in enumerate(((3.10, 0.20), (2.76, 0.13))):
        timber(a, (-1.98, 0, z), (1.98, 0, z), 0.10 if k else 0.15, h, "TownWood", ("tie", k), bevel=0.014, wear=0.006, bow=0.002, seg=0.25, tone=0.5)
    timber(a, (-1.52, 0.02, 0.05), (1.52, 0.02, 0.05), 0.17, 0.08, "TownWoodDark", "threshold", bevel=0.016, wear=0.010, seg=0.2, tone=0.5)
    # A narrow roof of two boards keeps the rain off the tenons.
    for s in (-1, 1):
        off = unit(np.array([0, s * 0.45, 1.0]))
        timber(a, (-2.10, s * 0.155, 3.36), (2.10, s * 0.155, 3.36), 0.34, 0.026, "TownWood", ("cap", s), up=off, bevel=0.005, wear=0.005, bow=0.001, seg=0.4, tone=0.5 + 0.1 * s)
    log(a, (-2.05, 0, 3.465), (2.05, 0, 3.465), 0.035, 0.032, "TownWood", "capping", sides=(8, 6, 4), seg=0.5, bow=0.002)
    for x in (-1.62, 0.0, 1.62):
        timber(a, (x, -0.30, 3.265), (x, 0.30, 3.265), 0.07, 0.07, "TownWood", ("capbearer", x), bevel=0.006, seg=0.4, tone=0.4)
    soil(a, 0.34, 0.6)
    mossy(a, 0.5)
    a.ucx_box((0, 0, 3.05), (4.0, 0.2, 0.7))


def bar_leaf(a):
    """One leaf of the street gate, 1.5 m wide: a frame, upright bars that one can look through, boards below. Pivot at the hinge on the ground, along +X, outside to -Y."""
    crisp(a, 38)
    g = rng(a.name)
    wide, z0, z1 = 1.475, 0.13, 2.62
    for k, x in enumerate((0.05, wide - 0.045)):
        timber(a, (x, 0, z0 - 0.02), (x, 0, z1 + 0.03), 0.095, 0.085, "TownWood", ("stile", k), up=(0, -1, 0), bevel=0.010, wear=0.004, bow=0.001, seg=0.3, tone=0.45)
    for k, z in enumerate((0.20, 0.92, 1.72, 2.54)):
        timber(a, (0.05, 0, z), (wide - 0.05, 0, z), 0.060, 0.105, "TownWood", ("rail", k), bevel=0.008, wear=0.003, bow=0.001, seg=0.3, tone=g.uniform(0.35, 0.6))
    x = np.linspace(0.10, wide - 0.10, 12)[1:-1]
    laths(a, np.stack([x, 0 * x - 0.040, 0 * x + 0.92], -1), np.stack([x, 0 * x - 0.040, 0 * x + 2.58], -1), 0.052, 0.036, (0, -1, 0), "TownWood", "bars", 0.005, g.uniform(0.3, 0.7, len(x)))
    planks(a, wall_at((0, 0, 0), (1, 0, 0), (0, -1, 0)), 0.10, wide - 0.09, 0.17, 0.90, "TownWood", "boards", wide=(0.16, 0.26), thick=0.026, d=0.030, tone=(0.3, 0.6))
    log(a, (0.62, 0.075, 1.30), (wide + 0.06, 0.075, 1.30), 0.032, 0.030, "TownWoodDark", "bolt", sides=(8, 6, 4), seg=0.4, tone=0.6)
    for x in (0.80, wide - 0.05):
        timber(a, (x, 0.055, 1.22), (x, 0.055, 1.38), 0.06, 0.09, "TownWoodDark", ("keeper", x), up=(0, 1, 0), bevel=0.008, seg=0.3, tone=0.45)
    soil(a, 0.34, 0.6)
    a.ucx_box((wide / 2, 0, (z0 + z1) / 2), (wide, 0.10, z1 - z0))


SPAN, HALF = 4.0, 3.32          # the town bridge: 4 m of it along X; the rails stand 3.2 m off its middle, 6.1 m stay free between them


def _railing(a, x0, x1, y, key, posts):
    """Posts through the edge beam, a broad hand rail and two thinner ones."""
    g = rng(a.name, key, "rail")
    for k, x in enumerate(posts):
        timber(a, (x, y, -0.42), (x, y, 0.80), 0.135, 0.135, "TownWood", (key, "post", k), up=(0, -1, 0), bevel=0.012, wear=0.006, bow=0.002, seg=0.2, tone=g.uniform(0.4, 0.7))
        a.ucx_box((x, y, 0.42), (0.14, 0.14, 0.84))
    timber(a, (x0, y, 0.835), (x1, y, 0.835), 0.170, 0.095, "TownWood", (key, "hand"), bevel=0.022, wear=0.005, bow=0.0, seg=0.2, tone=0.62)
    for z, h in ((0.52, 0.085), (0.24, 0.085)):
        timber(a, (x0, y, z), (x1, y, z), 0.055, h, "TownWood", (key, "middle", z), bevel=0.008, wear=0.004, bow=0.0, seg=0.25, tone=g.uniform(0.4, 0.6))
    a.ucx_box(((x0 + x1) / 2, y, 0.60), (x1 - x0, 0.16, 0.56))


def _deck(a, x0, x1, key, half=HALF - 0.02):
    """Boards across the bridge. Their tops lie in one plane, so that nobody stumbles; what wears them down is painted."""
    g = rng(a.name, key, "deck")
    edges = [x0]
    while edges[-1] < x1 - 0.16:
        edges.append(edges[-1] + g.uniform(0.20, 0.33))
    edges = x0 + (np.array(edges) - x0) * (x1 - x0) / (edges[-1] - x0)
    for k in range(len(edges) - 1):
        w, x = edges[k + 1] - edges[k], (edges[k] + edges[k + 1]) / 2
        out = g.uniform(-0.03, 0.05, 2)
        new = g.random() < 0.07
        start = len(a.V)
        timber(a, (x, -half - out[0], -0.036), (x, half + out[1], -0.036), w - g.uniform(0.004, 0.013), 0.072, "TownWoodNew" if new else "TownWood", (key, k), bevel=0.007, wear=0.0014, bow=0.0, seg=0.22, tone=g.uniform(0.35, 0.80))
        V, mask = a.V[start], a.mask[start]
        way = smoothstep(2.5, 0.9, np.abs(V[:, 1] + 0.3 * noise(V, 0.5, 4)))                # trodden pale in the middle, dirt and wet along the rails
        mask[:, 2] = np.clip(mask[:, 2] * (0.78 + 0.45 * way), 0.03, 1)
        mask[:, 0] = np.maximum(mask[:, 0], 0.46 * (1 - way) * smoothstep(-0.2, 0.6, fbm(V, 1.3, 2, 6)) + 0.30 * smoothstep(0.35, 0.8, fbm(V, 0.9, 3, 8)))
        a.V[start][:, 2] = np.minimum(V[:, 2], 0.0015)
    a.ucx_box(((x0 + x1) / 2, 0, -0.10), (x1 - x0, 2 * half, 0.20))


def bridge(a):
    """Four metres of the town bridge, 6 m to walk on between the rails: boards over five beams, beams over a cross head on three piles. Pieces follow each other along X.
    No ornaments on the posts: knobs of bronze belonged to temples and to the great bridges of the capital."""
    crisp(a, 36)
    g = rng(a.name)
    _deck(a, -SPAN / 2, SPAN / 2, "deck")
    for k, y in enumerate((-2.95, -1.5, 0.0, 1.5, 2.95)):
        log(a, (-SPAN / 2, y, -0.25), (SPAN / 2, y, -0.25), 0.175, 0.170, "TownWood", ("beam", k), sides=(12, 8, 5), seg=0.5, bow=0.0, rough=0.004, tone=0.4)
    for s in (-1, 1):
        timber(a, (-SPAN / 2, s * (HALF - 0.10), -0.19), (SPAN / 2, s * (HALF - 0.10), -0.19), 0.12, 0.24, "TownWood", ("edge", s), bevel=0.014, wear=0.006, bow=0.0, seg=0.25, tone=0.45)
        _railing(a, -SPAN / 2, SPAN / 2, s * (HALF - 0.12), ("side", s), (-1.0, 1.0))
    timber(a, (0, -3.55, -0.56), (0, 3.55, -0.56), 0.30, 0.30, "TownWood", "head", bevel=0.02, wear=0.008, bow=0.001, seg=0.3, tone=0.4)
    for k, y in enumerate((-2.7, 0.0, 2.7)):
        log(a, (0, y * 1.03, -3.9), (0, y, -0.62), 0.185, 0.160, "TownWood", ("pile", k), sides=(12, 8, 5), seg=0.35, bow=0.006, rough=0.008, tone=0.42)
    for s in (-1, 1):
        timber(a, (s * 0.20, -3.0, -1.05 - 0.5 * (s > 0)), (s * 0.20, 3.0, -1.55 + 0.5 * (s > 0)), 0.07, 0.18, "TownWood", ("brace", s), bevel=0.010, wear=0.005, seg=0.4, tone=0.4)
    for V, mask in zip(a.V, a.mask):                       # what stands in the river is dark and green up to the flood line
        wet = smoothstep(-1.9, -2.6, V[:, 2] + 0.25 * noise(V, 2.0, 3))
        mask[:, 0], mask[:, 1] = np.maximum(mask[:, 0], 0.50 * wet), np.maximum(mask[:, 1], 0.5 * smoothstep(-1.2, -2.0, V[:, 2]) * smoothstep(-0.1, 0.5, noise(V, 3.0, 9)))


def bridge_end(a):
    """Where the bridge meets the bank: the last 2 m of deck to -X, main posts, stones that hold the bank. It ends the bridge at X = 0; turned by 180 degrees it begins it.
    What one walks on goes on for 1.1 m under the bank: no ground of a room meets the edge to the centimetre, and a fighter slips into the smallest gap (FHataGround)."""
    crisp(a, 36)
    _deck(a, -2.0, 0.0, "deck")
    for k, y in enumerate((-2.95, -1.5, 0.0, 1.5, 2.95)):
        log(a, (-2.0, y, -0.25), (0.05, y, -0.25), 0.175, 0.170, "TownWood", ("beam", k), sides=(12, 8, 5), seg=0.5, bow=0.0, tone=0.4)
    timber(a, (0.05, -HALF, -0.13), (0.05, HALF, -0.13), 0.22, 0.255, "TownWood", "sill", bevel=0.02, wear=0.010, bow=0.0, seg=0.25, tone=0.5)
    g = rng(a.name)
    for s in (-1, 1):
        y = s * (HALF - 0.12)
        timber(a, (-2.0, s * (HALF - 0.10), -0.19), (0.0, s * (HALF - 0.10), -0.19), 0.12, 0.24, "TownWood", ("edge", s), bevel=0.014, wear=0.006, bow=0.0, seg=0.25, tone=0.45)
        _railing(a, -2.0, 0.0, y, ("side", s), (-1.0,))
        timber(a, (0.05, y, -0.75), (0.05, y, 1.22), 0.23, 0.23, "TownWood", ("main", s), up=(0, -1, 0), bevel=0.018, wear=0.007, bow=0.001, seg=0.2, tone=0.5)
        for q in (-1, 1):                                  # its cap: two short boards like a roof, the end grain must stay dry
            timber(a, (-0.13, y + q * 0.075, 1.272), (0.23, y + q * 0.075, 1.272), 0.185, 0.026, "TownWoodDark", ("cap", s, q), up=unit(np.array([0, q * 0.5, 1.0])), bevel=0.005, wear=0.003, seg=0.2, tone=0.5)
        a.ucx_box((0.05, y, 0.6), (0.26, 0.26, 1.2))
    a.ucx_box((0.53, 0, -0.105), (1.14, 2 * HALF, 0.20))
    number = 0
    for row, z in enumerate((-0.52, -0.98, -1.46, -1.96, -2.48, -3.02)):        # the abutment
        y = -4.1 + 0.2 * (row % 2)
        while y < 4.0:
            w = g.uniform(0.50, 0.95)
            block(a, (-0.02 - 0.10 * row + g.uniform(-.03, .03), y + w / 2, z), (0.55, w - 0.015, 0.50), "Stone", ("stone", number), 4, 0.05, 6, 0.018, tone=g.uniform(0.3, 0.7))
            y += w
            number += 1
    for V, mask in zip(a.V, a.mask):
        mask[:, 0] = np.maximum(mask[:, 0], 0.45 * smoothstep(-1.9, -2.6, V[:, 2] + 0.25 * noise(V, 2.0, 3)))
        mask[:, 1] = np.maximum(mask[:, 1], 0.6 * smoothstep(-0.5, -1.4, V[:, 2]) * smoothstep(-0.1, 0.5, noise(V, 2.0, 9)))


def steps(a):
    """Five stone steps, 3 m wide, 0.8 m up over 2 m along +Y. One walks on the slope over their edges."""
    crisp(a, 40)
    g, number = rng(a.name), 0
    for k in range(5):
        y, z = 0.40 * k, 0.16 * (k + 1)
        x = -1.5
        while x < 1.48:
            w = g.uniform(0.55, 1.05)
            w = 1.5 - x if 1.5 - x - w < 0.45 else w
            block(a, (x + w / 2, y + 0.225 + g.uniform(-.008, .008), z - 0.15 + g.uniform(-.004, .002)), (w - 0.010, 0.45, 0.30), "Stone", ("step", number), 7, 0.030, 5, 0.010, flat=True, tone=g.uniform(0.35, 0.7))
            x += w
            number += 1
    for s in (-1, 1):                                       # stones along both sides keep the earth
        y = -0.12
        while y < 2.0:
            w = g.uniform(0.42, 0.70)
            w = 2.04 - y if 2.04 - y - w < 0.3 else w
            top = 0.16 + 0.4 * (y + w / 2) + 0.03
            block(a, (s * 1.64, y + w / 2, top / 2 - 0.12), (0.27, w - 0.010, top + 0.24), "Stone", ("side", number), 6, 0.035, 5, 0.014, matrix=turned(0, 0, 0.30), tone=g.uniform(0.3, 0.6))
            y += w
            number += 1
    for V, mask in zip(a.V, a.mask):
        on = V[:, 2] - 0.4 * V[:, 1]
        mask[:, 0] = np.maximum(mask[:, 0], 0.48 * smoothstep(0.12, 0.0, on) * (0.6 + 0.6 * noise(V, 4.0, 3)))
        mask[:, 2] = np.clip(mask[:, 2] + 0.16 * smoothstep(0.9, 0.3, np.abs(V[:, 0])) - 0.08, 0.03, 1)
        mask[:, 1] = np.maximum(mask[:, 1], 0.5 * smoothstep(0.7, 1.3, np.abs(V[:, 0])) * smoothstep(-0.1, 0.5, fbm(V, 1.6, 2, 4)))
    a.ucx_hull([(x, y, z) for x in (-1.5, 1.5) for y, z in ((-0.40, 0.0), (2.0, 0.80), (2.0, 0.0), (1.6, 0.80))])
    for s in (-1, 1):
        a.ucx_hull([(s * 1.64 + e, y, z) for e in (-0.14, 0.14) for y, z in ((-0.12, 0.0), (-0.12, 0.19), (2.04, 0.99), (2.04, 0.0))])


def closed_wall(a, corners, z0, z1, key, look, step=0.5):
    """Walls round a rectangle (x0, x1, y0, y1), seen from outside. look: "sheet" (weathered), "plaster" (for far away) or "boards"."""
    x0, x1, y0, y1 = corners
    for name, o, t, n, length in (("front", (x0, y0, 0), (1, 0, 0), (0, -1, 0), x1 - x0), ("right", (x1, y0, 0), (0, 1, 0), (1, 0, 0), y1 - y0), ("rear", (x1, y1, 0), (-1, 0, 0), (0, 1, 0), x1 - x0), ("left", (x0, y1, 0), (0, -1, 0), (-1, 0, 0), y1 - y0)):
        place = wall_at(o, t, n)
        if look == "plaster":
            coat(a, place, 0, length, z0, z1, "TownPlaster", (key, name), 0.56, foot=-3, streaks=0.45, damp=0, step=step)
        elif look == "sheet":
            weathered(a, place, 0, length, z0, z1, "TownCoat", (key, name), (0, ~2, 2, ~0), (0.62, 2.0), 0.54, span=length / round(length / 2.2), step=0.4)
        else:                                            # boards that lie over each other like scales
            rows = max(2, int(round((z1 - z0) / 0.24)))
            z = np.linspace(z0, z1, rows + 1)[:-1]
            g = rng(a.name, key, name)
            laths(a, place(0 * z, z + 0.125, 0.014), place(0 * z + length, z + 0.125, 0.014), 0.27, 0.020, unit(np.array(n, float) + [0, 0, 0.10]), "TownWoodDark", (key, name, "scale"), 0.003, g.uniform(0.3, 0.6, rows), ends=(False, False))
            u = np.linspace(0.05, length - 0.05, max(2, int(length / 0.9)) + 1)
            laths(a, place(u, z0, 0.040), place(u, z1, 0.040), 0.045, 0.030, n, "TownWoodDark", (key, name, "batten"), 0.005, 0.5)


def gate_tower(a):
    """The inner gate of the castle (yaguramon): a passage of 3.2 m between great posts, 3.2 m high under its beams, and a white guard room across it with a roof of tiles.
    8 m wide. The leaves are SM_RoomTownGateLeaf_B at X = -1.55 and 1.55, hung at Y = 0.30."""
    crisp(a, 38)
    g = rng(a.name)
    for s in (-1, 1):
        for k, (x, y, w, d) in enumerate(((1.86, 0.0, 0.52, 0.40), (3.72, 0.0, 0.36, 0.36), (1.80, 3.4, 0.36, 0.36), (3.72, 3.4, 0.36, 0.36))):
            block(a, (s * x, y, 0.05), (w + 0.26, d + 0.26, 0.30), "Stone", ("base", s, k), 6, 0.035, 5, flat=True, tone=0.4)
            timber(a, (s * x, y, 0.18), (s * x, y, 3.30), w, d, "TownWood", ("post", s, k), up=(0, -1, 0), bevel=0.028, wear=0.009, bow=0.0, seg=0.25, tone=g.uniform(0.35, 0.55))
        # The side bays: planks outside, plaster in the passage, a small door to the stairs.
        front = wall_at((0, -0.02, 0), (1, 0, 0), (0, -1, 0))
        l, r = sorted((s * 2.12, s * 3.54))
        planks(a, front, l, r, 0.30, 3.31, "TownWoodDark", ("bay", s), wide=(0.22, 0.34), thick=0.05, tone=(0.3, 0.6))
        for k, z in enumerate((0.36, 1.32, 2.28, 3.22)):
            timber(a, (l, -0.075, z), (r, -0.075, z), 0.06, 0.13, "TownWood", ("bayrail", s, k), bevel=0.009, wear=0.004, seg=0.6, tone=0.45)
        block(a, ((l + r) / 2, 0.02, 0.10), (r - l + 0.02, 0.34, 0.40), "TownCobble", ("plinth", s), 6, 0.03, 6, flat=True, tone=0.45)
        inner = wall_at((s * 1.74, 0.18 if s < 0 else 3.24, 0), (0, -s, 0), (-s, 0, 0))
        outer = wall_at((s * 3.80, 0.15 if s > 0 else 3.25, 0), (0, s, 0), (s, 0, 0))
        for name, place, x, length, tone in (("inner", inner, 1.735, 3.06, 0.46), ("outer", outer, 3.805, 3.10, 0.52)):
            for k, (z0, z1, part) in enumerate(((0.20, 1.05, (0.10, 0.95)), (1.05, 2.15, (0.90, 2.0)), (2.15, 3.70, (0.62, 2.0)))):          # the rails hide where one part of the sheet follows the other
                weathered(a, place, 0, length, z0, z1, "TownCoat", (name, s, k), ((1, ~2), (2, 0), (~0, 2))[k], part, tone, begin=-0.45, step=0.4)
                if k < 2:
                    timber(a, (s * x, 0.15, z1), (s * x, 3.25, z1), 0.06, 0.13, "TownWood", (name, "rail", s, k), bevel=0.008, seg=0.8, tone=0.45)
        for q, x in enumerate((1.79, 3.70)):                  # stones under both plastered walls
            footing_row(a, np.array([s * x, 0.20, 0.0]), np.array([0, 1.0, 0]), np.array([1.0, 0, 0]), 3.0, 0.06, ("footing", s, q), 0.26, both=False, res=3) if s > 0 else footing_row(a, np.array([s * x, 3.20, 0.0]), np.array([0, -1.0, 0]), np.array([-1.0, 0, 0]), 3.0, 0.06, ("footing", s, q), 0.26, both=False, res=3)
        back = wall_at((0, 3.45, 0), (-1, 0, 0), (0, 1, 0))
        u0, u1 = sorted((-s * 2.0, -s * 3.55))
        planks(a, back, u0, u1, 0.30, 3.31, "TownWoodDark", ("rear", s), wide=(0.22, 0.34), thick=0.04, tone=(0.3, 0.6))
        for k, z in enumerate((0.36, 1.76, 3.22)):
            timber(a, (min(s * 2.0, s * 3.55), 3.50, z), (max(s * 2.0, s * 3.55), 3.50, z), 0.05, 0.12, "TownWood", ("rearrail", s, k), bevel=0.008, seg=0.8, tone=0.45)
        a.ucx_box((s * 2.80, 1.70, 1.65), (2.12, 3.62, 3.3))
        a.ucx_box((s * 1.86, 0, 1.65), (0.52, 0.40, 3.3))
    timber(a, (-2.22, -0.02, 3.50), (2.22, -0.02, 3.50), 0.44, 0.52, "TownWood", "lintel", bevel=0.032, wear=0.012, bow=0.001, seg=0.25, tone=0.5)
    timber(a, (-4.02, 0.0, 3.46), (4.02, 0.0, 3.46), 0.30, 0.34, "TownWood", "frontbeam", bevel=0.02, wear=0.008, seg=0.35, tone=0.45)
    timber(a, (-4.02, 3.4, 3.46), (4.02, 3.4, 3.46), 0.32, 0.36, "TownWood", "backbeam", bevel=0.02, wear=0.008, seg=0.35, tone=0.45)
    x = np.linspace(-3.9, 3.9, 14)                            # joists reach out in front and carry the guard room
    for k, u in enumerate(x):
        timber(a, (u, -0.92, 3.78), (u, 4.22, 3.78), 0.17, 0.22, "TownWood", ("joist", k), bevel=0.014, wear=0.006, bow=0.0, seg=0.8, tone=g.uniform(0.35, 0.6))
    lines = np.linspace(-0.96, 4.26, 21)
    mids = (lines[:-1] + lines[1:]) / 2
    laths(a, np.stack([0 * mids - 4.06, mids, 0 * mids + 3.915], -1), np.stack([0 * mids + 4.06, mids, 0 * mids + 3.915], -1), np.diff(lines) - 0.004, 0.05, (0, 0, 1), "TownWoodDark", "floor", 0.004, g.uniform(0.3, 0.55, 20))
    box = (-3.92, 3.92, -0.80, 4.10)
    closed_wall(a, box, 3.94, 4.80, "lower", "boards")
    closed_wall(a, box, 4.76, 6.32, "upper", "sheet")
    for k, (u, v) in enumerate(((-3.92, -0.80), (3.92, -0.80), (3.92, 4.10), (-3.92, 4.10))):
        timber(a, (u, v, 3.94), (u, v, 6.34), 0.17, 0.17, "TownWood", ("corner", k), up=(0, -1, 0), bevel=0.012, seg=0.5, tone=0.45)
    timber(a, (-4.0, -0.83, 4.815), (4.0, -0.83, 4.815), 0.10, 0.085, "TownWood", "ledge", bevel=0.010, seg=0.8, tone=0.5)
    timber(a, (-4.0, 4.13, 4.815), (4.0, 4.13, 4.815), 0.10, 0.085, "TownWood", "ledgeback", bevel=0.010, seg=0.8, tone=0.5)
    for s in (-1, 1):
        timber(a, (s * 3.95, -0.85, 4.815), (s * 3.95, 4.15, 4.815), 0.10, 0.085, "TownWood", ("ledgeside", s), bevel=0.010, seg=0.8, tone=0.5)
    for k, (o, t, n, us) in enumerate((((-3.92, -0.80, 0), (1, 0, 0), (0, -1, 0), (1.35, 3.92, 6.49)), ((3.92, 4.10, 0), (-1, 0, 0), (0, 1, 0), (2.4, 5.44)), ((3.92, -0.80, 0), (0, 1, 0), (1, 0, 0), (2.45,)), ((-3.92, 4.10, 0), (0, -1, 0), (-1, 0, 0), (2.45,)))):
        place = wall_at(o, t, n)
        for u in us:                                          # barred windows, paper behind the bars
            w, z0, z1 = 0.72, 5.02, 5.78
            P = np.stack([place(np.array([u - w, u + w]), np.array(z), 0.012 + 0 * np.zeros(2)) for z in (z0, z1)], 1)
            ribbon(a, P, "TownPaper", 0.45, uv=np.array([[[0, 0], [0, 1]], [[1, 0], [1, 1]]], float))
            put = lambda u, z, d, place=place: np.array(place(np.array(float(u)), np.array(float(z)), np.array(float(d))))
            for e in (-1, 1):
                timber(a, put(u + e * (w + 0.05), z0 - 0.13, 0.05), put(u + e * (w + 0.05), z1 + 0.13, 0.05), 0.11, 0.13, "TownWood", ("wv", k, u, e), up=n, bevel=0.010, seg=0.8, tone=0.45)
                z = z0 - 0.06 if e < 0 else z1 + 0.06
                timber(a, put(u - w - 0.17, z, 0.055), put(u + w + 0.17, z, 0.055), 0.15, 0.12, "TownWood", ("wh", k, u, e), bevel=0.010, seg=0.8, tone=0.45)
            x = np.linspace(u - w, u + w, 9)[1:-1]
            laths(a, place(x, z0, 0.055), place(x, z1, 0.055), 0.095, 0.085, n, "TownWoodDark", ("bars", k, u), 0.010, g.uniform(0.35, 0.6, 7), ends=(False, False))
    pitch, half = 0.54, 4.72
    mid, reach = 1.65, 3.42
    c = math.hypot(1, pitch)
    ridge = np.array([0, mid, 6.34 + pitch * 2.45 + 0.16])
    for s in (1, -1):
        place, off = slope_at(ridge, (1, 0, 0), (0, -s, 0), pitch)
        run, wall = reach * c, 2.45 * c
        u = np.linspace(-half + 0.10, half - 0.10, 29)
        laths(a, place(u, wall - 0.5, -0.052), place(u, run - 0.05, -0.052), 0.085, 0.100, off, "TownWood", ("rafter", s), 0.007, g.uniform(0.35, 0.6, 29), ends=(False, True))
        cuts = np.linspace(wall - 0.5, run + 0.02, 7)
        mids = (cuts[:-1] + cuts[1:]) / 2
        laths(a, place(0 * mids - half + 0.02, mids, 0.008), place(0 * mids + half - 0.02, mids, 0.008), np.diff(cuts) - 0.003, 0.018, off, "TownWoodDark", ("sheet", s), 0.001, g.uniform(0.3, 0.55, 6))
        for e in (-1, 1):                                     # the open verge, seen from below
            P = np.stack([place(np.array(q) * e, np.array([0.0, wall - 0.3]), -0.004) for q in (3.80, half)])
            ribbon(a, P, "TownWoodDark", 0.35, flip=(s * e) > 0)
            timber(a, place(np.array(e * (half - 0.03)), np.array(0.0), np.array(-0.10)), place(np.array(e * (half - 0.03)), np.array(run), np.array(-0.10)), 0.06, 0.30, "TownWood", ("verge", s, e), up=off, bevel=0.010, seg=0.8, tone=0.5)
        tiles(a, place, off, -half, half, run + 0.07, ("tiles", s), base=0.040, fine=False)
        timber(a, (-half + 0.08, mid - s * 2.48, 6.40), (half - 0.08, mid - s * 2.48, 6.40), 0.17, 0.20, "TownWood", ("plate", s), bevel=0.014, seg=0.5, tone=0.45)
        a.ucx_hull([place(np.array(v), np.array(q), np.array(d)) for v in (-half, half) for q in (0.0, run) for d in (-0.08, 0.14)])
    tile_ridge(a, ridge + [-half, 0, 0.09], ridge + [half, 0, 0.09], "ridge", 6, 0.32)
    timber(a, (-half + 0.08, mid, ridge[2] - 0.22), (half - 0.08, mid, ridge[2] - 0.22), 0.18, 0.22, "TownWood", "ridgepole", bevel=0.014, seg=0.5, tone=0.45)
    rise = lambda u: pitch * np.minimum(u, 4.90 - u) + 0.195
    for s, o, t in ((1, (3.92, -0.80, 0), (0, 1, 0)), (-1, (-3.92, 4.10, 0), (0, -1, 0))):
        place = wall_at(o, t, (s, 0, 0))
        high = float(rise(2.45))
        tilted = lambda u, z, d, place=place: place(u, 6.30 + (np.asarray(z, float) - 6.30) * rise(np.asarray(u, float)) / high, d)
        coat(a, tilted, 0, 4.90, 6.30, 6.30 + high, "TownPlaster", ("gable", s), 0.56, foot=-9, streaks=0.2, damp=0, step=0.3)
        for k, u in enumerate((1.2, 2.45, 3.7)):
            timber(a, place(np.array(u), np.array(6.30), np.array(0.0)), place(np.array(u), np.array(6.28 + float(rise(u))), np.array(0.0)), 0.15, 0.10, "TownWood", ("king", s, k), up=(s, 0, 0), bevel=0.010, seg=0.5, tone=0.45)
        timber(a, place(np.array(0.55), np.array(6.72), np.array(0.02)), place(np.array(4.35), np.array(6.72), np.array(0.02)), 0.10, 0.17, "TownWood", ("collar", s), bevel=0.010, seg=0.5, tone=0.45)
    soil(a, 0.42, 0.6)
    mossy(a, 0.5, low=0.12)
    a.ucx_box((0, 1.65, 5.1), (8.1, 5.1, 2.5))
    a.ucx_box((0, 0.0, 3.55), (4.4, 0.5, 0.6))


def ribbed(a, eave, top, key, rib=0.52, rows=4, belly=0.18, thick=0.16):
    """One slope of a roof far away: hollow curve, a rib for every row of round tiles. eave, top: its two ends (left, right) as seen from outside."""
    e0, e1, t0, t1 = (np.asarray(v, float) for v in (*eave, *top))
    n = max(2, int(round(np.linalg.norm(e1 - e0) / rib)))
    u = np.sort(np.concatenate([(np.arange(n) + f) / n for f in (0.0, 0.62, 0.74, 0.90)]).tolist() + [1.0])
    high = np.r_[np.tile([0.0, 0.0, 0.075, 0.075], n), 0.0]
    v = np.linspace(0, 1, rows)
    L, R = e0 + (t0 - e0) * v[:, None], e1 + (t1 - e1) * v[:, None]
    P = L[None] + (R - L)[None] * u[:, None, None]
    off = unit(np.cross(e1 - e0, t0 - e0))
    P = P - off * (belly * np.sin(math.pi * v) ** 1.0)[None, :, None] + off * high[:, None, None]
    P[..., 2] += 0.16 * ((2 * u[:, None] - 1) ** 4) * (1 - v[None]) ** 2          # corners that lift a little
    g = rng(a.name, key, "ribbed")
    tone = np.clip(0.45 + 0.2 * fbm(P + g.uniform(0, 30, 3), 0.35, 3, 3) + 0.12 * (high[:, None] > 0), 0.05, 1)
    ribbon(a, P, "TownTile", tone, uv=np.stack(np.broadcast_arrays(u[:, None] * np.linalg.norm(e1 - e0), v[None] * np.linalg.norm(t0 - e0)), -1) / 1.8 + g.random(2))
    low = np.stack([P[:, 0], P[:, 0] - [0, 0, thick]], 1)
    ribbon(a, low, "TownTile", 0.35, flip=True)
    return P


def skirt_roof(a, half, inner, z0, z1, key, c=(0.0, 0.0), rib=0.52, lift=0.0):
    """Four slopes round a storey: half sizes at the eaves and at the wall, heights of both; white plaster below them."""
    (a0, b0), (a1, b1), (cx, cy) = half, inner, c
    E = [np.array([cx + x * a0, cy + y * b0, z0]) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    T = [np.array([cx + x * a1, cy + y * b1, z1]) for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    for k in range(4):
        ribbed(a, (E[k], E[(k + 1) % 4]), (T[k], T[(k + 1) % 4]), (key, k), rib)
        P = np.stack([np.stack([E[k] - [0, 0, 0.15], E[(k + 1) % 4] - [0, 0, 0.15]]), np.stack([(E[k] * 0.35 + T[k] * 0.65) * [1, 1, 0] + [0, 0, z0 + 0.10], (E[(k + 1) % 4] * 0.35 + T[(k + 1) % 4] * 0.65) * [1, 1, 0] + [0, 0, z0 + 0.10]])])
        ribbon(a, P, "TownPlaster", 0.40, flip=False)
        far = T[k] + (E[k] - T[k]) * 1.02
        tube(a, [T[k] + [0, 0, 0.10], (T[k] + far) / 2 + [0, 0, 0.02], far + [0, 0, 0.24]], [0.15, 0.15, 0.14], "TownTile", (key, "hip", k), 7, tone=0.5)


def storey(a, half, z0, z1, boards, key, c=(0.0, 0.0), windows=(3, 2), lit=(), size=(0.55, 0.95), step=0.5):
    """One storey far away: black boards below, white plaster above, dark windows; lit: numbers of those with a lamp behind their paper."""
    (hx, hy), (cx, cy) = half, c
    number = 0
    for name, o, t, n, length, count in (("front", (cx - hx, cy - hy, 0), (1, 0, 0), (0, -1, 0), 2 * hx, windows[0]), ("right", (cx + hx, cy - hy, 0), (0, 1, 0), (1, 0, 0), 2 * hy, windows[1]),
                                         ("rear", (cx + hx, cy + hy, 0), (-1, 0, 0), (0, 1, 0), 2 * hx, windows[0]), ("left", (cx - hx, cy + hy, 0), (0, -1, 0), (-1, 0, 0), 2 * hy, windows[1])):
        place = wall_at(o, t, n)
        if boards > z0:
            u = np.linspace(-0.10, length + 0.10, 5)
            P = place(u[:, None], np.array([z0, boards])[None], np.array([0.10, 0.06])[None])
            ribbon(a, P, "TownWoodDark", 0.38, uv=np.stack(np.broadcast_arrays(np.array([0.02, 0.9])[None], u[:, None] / 2.0), -1))
            put = lambda u, z, d: np.array(place(np.array(float(u)), np.array(float(z)), np.array(float(d))))
            z = np.linspace(z0, boards, max(2, int((boards - z0) / 0.42)) + 1)
            laths(a, place(0 * z - 0.12, z, 0.09), place(0 * z + length + 0.12, z, 0.09), 0.10, 0.07, n, "TownWoodDark", (key, name, "lines"), 0.01, 0.30)
        coat(a, place, 0, length, max(boards, z0) - 0.02, z1, "TownPlaster", (key, name), 0.60, foot=-9, streaks=0.35, damp=0, step=step)
        for k in range(count):
            u, z = length * (k + 0.5 + (0.12 if count % 2 == 0 else 0.0) * (-1) ** k) / count, z0 + (z1 - z0) * (0.60 if boards <= z0 else 0.72)
            w, h = size
            P = place(np.array([u - w, u + w])[:, None], np.array([z - h / 2, z + h / 2])[None], np.full((1, 2), 0.045))
            ribbon(a, P, "TownPaperLit" if number in lit else "TownWoodDark", 0.45 if number in lit else 0.05, uv=np.array([[[0, 0], [0, 1]], [[1, 0], [1, 1]]], float) * (1.0 if number in lit else 0.05))
            x = np.linspace(u - w, u + w, 7)
            laths(a, place(x, z - h / 2, 0.10), place(x, z + h / 2, 0.10), 0.085, 0.09, n, "TownWoodDark", (key, name, "bars", k), 0.01, 0.35, ends=(False, False))
            y = np.array([z - h / 2 - 0.05, z + h / 2 + 0.05])
            laths(a, place(0 * y + u - w - 0.10, y, 0.10), place(0 * y + u + w + 0.10, y, 0.10), 0.12, 0.14, n, "TownWoodDark", (key, name, "frame", k), 0.01, 0.35)
            number += 1


def gable_roof(a, half, z0, rise, key, c=(0.0, 0.0), turned_roof=False, inset=0.9, hip=0.34, rib=0.52):
    """A roof with hips below and gables above (irimoya), ridge along X, or along Y when turned."""
    def spin(P):
        P = np.asarray(P, float)
        return (np.stack([-P[..., 1], P[..., 0], P[..., 2]], -1) if turned_roof else P) + [c[0], c[1], 0]
    a0, b0 = (half[1], half[0]) if turned_roof else half
    zm, ym = z0 + rise * hip, b0 * (1 - hip) + 0.25
    xm = a0 - b0 * hip * 0.95
    top = z0 + rise
    for s in (-1, 1):                                       # the long sides in one sweep from eave to ridge
        E = [(-s * -1 * -a0, s * b0, z0), (-s * -1 * a0, s * b0, z0)]
        l, r = (-1, 1) if s < 0 else (1, -1)
        ribbed(a, (spin([l * a0, s * b0, z0]), spin([r * a0, s * b0, z0])), (spin([l * xm, s * ym, zm]), spin([r * xm, s * ym, zm])), (key, "low", s), rib, 4, 0.10)
        ribbed(a, (spin([l * (xm + 0.02), s * ym, zm]), spin([r * (xm + 0.02), s * ym, zm])), (spin([l * (xm + 0.02), 0, top]), spin([r * (xm + 0.02), 0, top])), (key, "high", s), rib, 5, 0.12, 0.10)
        side = [spin([s * a0, -s * -1 * -b0, z0]), spin([s * a0, -s * -1 * b0, z0])]
        l, r = (-1, 1) if s > 0 else (1, -1)
        ribbed(a, (spin([s * a0, l * b0, z0]), spin([s * a0, r * b0, z0])), (spin([s * (xm - inset * 0.55), l * ym, zm]), spin([s * (xm - inset * 0.55), r * ym, zm])), (key, "end", s), rib, 4, 0.10)
        # The gable: plaster set back, boards along its edge.
        x = s * (xm - inset * 0.5)
        P = spin([[x, l * (ym - 0.1), zm - 0.05], [x, r * (ym - 0.1), zm - 0.05], [x, 0, top - 0.12]])
        a.add(P, [(0, 1, 2)], P[:, [0, 2]] / 1.8 if turned_roof else P[:, 1:] / 1.8, "TownPlaster", tone=0.5)
        under = [spin([[s * (xm - 0.9), q * ym, zm - 0.26], [s * xm, q * ym, zm - 0.26], [s * xm, 0, top - 0.30], [s * (xm - 0.9), 0, top - 0.30]]) for q in (-1, 1)]
        for q, P in zip((-1, 1), under):
            f = [0, 1, 2, 3]
            n = np.cross(P[1] - P[0], P[2] - P[1])
            a.add(P, [f if n[2] < 0 else f[::-1]], P[:, :2] / 2.0, "TownWoodDark", tone=0.3)
            timber(a, spin([s * (xm - 0.02), q * (ym + 0.02), zm - 0.10]), spin([s * (xm - 0.02), 0, top - 0.06]), 0.12, 0.34, "TownWoodDark", (key, "barge", s, q), bevel=0.02, seg=1.2, bow=0, tone=0.35)
        timber(a, spin([x + s * 0.05, -ym * 0.62, zm + 0.42 * (top - zm) - 0.3]), spin([x + s * 0.05, ym * 0.62, zm + 0.42 * (top - zm) - 0.3]), 0.14, 0.22, "TownWoodDark", (key, "tie", s), bevel=0.02, seg=1.5, bow=0, tone=0.35)
        for q in (-1, 1):
            tube(a, [spin([s * xm, q * ym, zm + 0.10]), spin([s * (xm + a0) / 2, q * (ym + b0) / 2, (zm + z0) / 2 + 0.05]), spin([s * a0 * 1.01, q * b0 * 1.01, z0 + 0.24])], [0.16, 0.16, 0.15], "TownTile", (key, "hip", s, q), 7, tone=0.5)
            tube(a, [spin([s * (xm - 0.12), q * ym, zm + 0.12]), spin([s * (xm - 0.12), q * ym * 0.5, (zm + top) / 2 + 0.02]), spin([s * (xm - 0.12), 0, top + 0.1])], 0.13, "TownTile", (key, "edge", s, q), 6, tone=0.5)
            P = np.stack([np.stack([spin([-a0, q * b0, z0 - 0.15]), spin([a0, q * b0, z0 - 0.15])]), np.stack([spin([-a0 * 0.7, q * b0 * 0.7, z0 + 0.1]), spin([a0 * 0.7, q * b0 * 0.7, z0 + 0.1])])])
            ribbon(a, P, "TownPlaster", 0.4, flip=(q > 0))
        P = np.stack([np.stack([spin([s * a0, -b0, z0 - 0.15]), spin([s * a0, b0, z0 - 0.15])]), np.stack([spin([s * a0 * 0.7, -b0 * 0.7, z0 + 0.1]), spin([s * a0 * 0.7, b0 * 0.7, z0 + 0.1])])])
        ribbon(a, P, "TownPlaster", 0.4, flip=(s < 0))
    timber(a, spin([-xm - 0.05, 0, top + 0.10]), spin([xm + 0.05, 0, top + 0.10]), 0.34, 0.42, "TownTile", (key, "ridge"), bevel=0.05, seg=1.5, bow=0, tone=0.45)
    for s in (-1, 1):
        lump = spin([s * (xm + 0.02), 0, top + 0.30])
        rock(a, lump, (0.36, 0.52, 0.62) if not turned_roof else (0.52, 0.36, 0.62), "TownTile", (key, "end", s), (4, 3, 2), cuts=4, tone=0.45)


def stone_base(a, corners, z0, z1, key, batter=0.42, c=(0.0, 0.0)):
    """The foot of a tower: courses of rough stone that swing out towards the ground."""
    hx, hy = corners
    rows, g = int(round((z1 - z0) / 0.62)), rng(a.name, key, "base")
    for name, t, n, length in (("front", (1, 0, 0), (0, -1, 0), hx), ("right", (0, 1, 0), (1, 0, 0), hy), ("rear", (-1, 0, 0), (0, 1, 0), hx), ("left", (0, -1, 0), (-1, 0, 0), hy)):
        t, n = np.array(t, float), np.array(n, float)
        off = hy if abs(n[1]) else hx
        cols = int(round(2 * length / 0.72))
        U, K = np.meshgrid(np.linspace(-1, 1, 2 * cols + 1), np.linspace(0, 1, 2 * rows + 1), indexing="ij")
        Z = z0 + (z1 - z0) * K
        out = batter * (z1 - z0) * (1 - K) ** 1.7
        P = np.array([c[0], c[1], 0.0]) + (U * (length + out))[..., None] * t + (off + out)[..., None] * n + Z[..., None] * np.array([0, 0, 1.0])
        i, j = np.arange(2 * cols + 1), np.arange(2 * rows + 1)
        bump = np.where((i[:, None] % 2 == 1) & (j[None] % 2 == 1), 1.0, np.where((i[:, None] % 2 == 1) | (j[None] % 2 == 1), 0.25, 0.0))
        bump[0], bump[-1] = 0, 0
        shade = np.where(bump > 0.5, g.uniform(0.40, 0.95, bump.shape), np.where(bump > 0, g.uniform(0.28, 0.55, bump.shape), 0.10))
        P = P + n * (0.13 * bump * g.uniform(0.4, 1.2, bump.shape))[..., None]
        inner = np.zeros(P.shape)
        inner[1:-1, 1:-1] = (g.uniform(-0.17, 0.17, (2 * cols - 1, 2 * rows - 1))[..., None] * t + g.uniform(-0.10, 0.10, (2 * cols - 1, 2 * rows - 1))[..., None] * np.array([0, 0, 1.0]))
        ribbon(a, P + inner, "TownCobble", shade)
    P = np.array([[c[0] + x * hx, c[1] + y * hy, z1] for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
    a.add(P, [(0, 1, 2, 3)], P[:, :2] / 1.4, "TownCobble", tone=0.35)


def far_keep(a):
    """The castle over the town, to be seen from 80 m and more: a keep of three storeys as they built them about 1575, a big roof with gables and a small lookout on it, black boards
    and white plaster, a lower tower beside it and walls that run out to both sides. Two of its windows are lit. Pivot in the middle of the keep at the foot of its stones, front to -Y."""
    crisp(a, 32)
    stone_base(a, (7.6, 6.4), -1.2, 5.0, "keep")
    storey(a, (7.2, 6.0), 5.0, 9.2, 7.9, "one", windows=(4, 3), lit=(1,), size=(0.60, 0.80))
    skirt_roof(a, (8.7, 7.5), (6.6, 5.4), 8.9, 10.3, "skirt")
    storey(a, (6.1, 4.9), 9.9, 12.6, 11.4, "two", windows=(3, 2), size=(0.60, 0.72))
    gable_roof(a, (7.6, 6.4), 12.3, 4.4, "great")
    storey(a, (3.0, 2.6), 14.4, 18.4, 16.4, "look", windows=(1, 1), lit=(0,), size=(1.25, 1.05), step=0.4)
    for s in (-1, 1):                                       # the gallery round the lookout
        for p0, p1 in (((-3.8, s * 3.4), (3.8, s * 3.4)), ((s * 3.8, -3.4), (s * 3.8, 3.4))):
            for z, h in ((16.15, 0.20), (16.75, 0.08), (17.05, 0.11)):
                timber(a, (*p0, z), (*p1, z), 0.24 if h > 0.15 else 0.09, h, "TownWoodDark", ("gallery", s, p0, z), bevel=0.015, seg=2.0, bow=0, tone=0.4)
            q = np.linspace(0, 1, 7)
            P = np.stack([np.array(p0) + (np.array(p1) - np.array(p0)) * v for v in q])
            laths(a, np.c_[P, 0 * q + 16.2], np.c_[P, 0 * q + 17.1], 0.10, 0.10, (0, 1, 0) if abs(p1[0] - p0[0]) > 1 else (1, 0, 0), "TownWoodDark", ("galleryposts", s, p0), 0.01, 0.4)
    P = np.array([[-3.8, -3.4, 16.16], [3.8, -3.4, 16.16], [3.8, 3.4, 16.16], [-3.8, 3.4, 16.16]])
    a.add(np.concatenate([P, P - [0, 0, 0.12]]), [(0, 1, 2, 3), (7, 6, 5, 4)], np.concatenate([P[:, :2], P[::-1, :2]]) / 2.0, "TownWoodDark", tone=0.35)
    gable_roof(a, (4.3, 3.9), 18.2, 2.9, "crown", turned_roof=True, inset=0.7)
    # The lower tower, joined by a passage.
    stone_base(a, (4.0, 3.6), -1.4, 3.4, "side", c=(12.6, 0.8))
    storey(a, (3.7, 3.3), 3.4, 7.0, 5.6, "sidetower", c=(12.6, 0.8), windows=(2, 2), size=(0.55, 0.75))
    gable_roof(a, (4.9, 4.5), 6.8, 3.2, "sideroof", c=(12.6, 0.8))
    closed_wall(a, (7.4, 9.2, -1.4, 2.2), 1.0, 6.2, "passage", "plaster", step=0.5)
    P = [np.array(v, float) for v in ((7.0, -2.2, 6.1), (9.4, -2.2, 6.1), (9.4, 0.4, 7.3), (7.0, 0.4, 7.3), (9.4, 3.0, 6.1), (7.0, 3.0, 6.1))]
    ribbed(a, (P[0], P[1]), (P[3], P[2]), "p1")
    ribbed(a, (P[4], P[5]), (P[2], P[3]), "p2")
    # Walls along the edge of the hill.
    g = rng(a.name)
    for s, x0, x1 in ((-1, -7.0, -26.0), (1, 15.5, 30.0)):
        n = 6
        x = np.linspace(x0, x1, n + 1)
        y = -2.0 + 1.6 * np.linspace(0, 1, n + 1) ** 2 * 2
        z = 1.5 - 0.35 * np.arange(n + 1)
        for k in range(n):
            A, B = np.array([x[k], y[k], z[k]]), np.array([x[k + 1], y[k + 1], z[k]])
            A, B = (A, B) if s > 0 else (B, A)
            t = unit(B - A)
            out, length = np.cross(t, [0, 0, 1.0]), float(np.linalg.norm(B - A))
            for q, o, w in ((1, A, t), (-1, B, -t)):
                place = lambda u, zz, d, o=o, w=w, q=q: o + np.asarray(u, float)[..., None] * w + (np.asarray(d, float) + 0.25)[..., None] * out * q + np.asarray(zz, float)[..., None] * np.array([0, 0, 1.0])
                coat(a, place, 0, length, -0.2, 2.0, "TownPlaster", ("wall", s, k, q), 0.58, streaks=0.4, step=0.5)
                base = lambda u, zz, d, o=o, w=w, q=q: o + np.asarray(u, float)[..., None] * w + (np.asarray(d, float) + 0.40 - 0.35 * np.asarray(zz, float))[..., None] * out * q + np.asarray(zz, float)[..., None] * np.array([0, 0, 1.0])
                U, H = np.meshgrid(np.linspace(0, length, 9), np.linspace(-4.0, 0.0, 9), indexing="ij")
                ribbon(a, base(U, H, 0.12 * g.uniform(-1, 1, U.shape)), "TownCobble", g.uniform(0.2, 0.9, U.shape))
                e0, e1 = o + out * q * 0.75 + [0, 0, 1.95], o + w * length + out * q * 0.75 + [0, 0, 1.95]
                ribbed(a, (e0, e1), (o + [0, 0, 2.55], o + w * length + [0, 0, 2.55]), ("wallroof", s, k, q), 0.5, 2, 0.0, 0.10)
            for end, d in ((A, -t), (B, t)):
                R = np.array([end + out * 0.25 - [0, 0, 0.3], end - out * 0.25 - [0, 0, 0.3], end - out * 0.25 + [0, 0, 2.0], end + [0, 0, 2.5], end + out * 0.25 + [0, 0, 2.0]])
                f = list(range(5))
                a.add(R, [f if np.cross(R[1] - R[0], R[2] - R[1]) @ d > 0 else f[::-1]], R[:, [1, 2]] / 1.8, "TownPlaster", tone=0.5)
            timber(a, A + [0, 0, 2.58], B + [0, 0, 2.58], 0.22, 0.20, "TownTile", ("wallridge", s, k), bevel=0.03, seg=2.0, bow=0, tone=0.45)


# Cloth -------------------------------------------------------------------------------------------------------------------
def cloth(a, x0, x1, top, drop, mat, key, tone=0.5, across=0.045, down=0.10, fold=0.030, waves=2.6, y=0.0, stains=0.0, bands=(), other=None, loose=0.0, hem=0.0, curl=0.0, flip=False, ripple=0.0, twist=0.0):
    """Hanging cloth, one sheet seen from both sides. It gathers a little at the pole and falls in folds that grow downwards. bands: from which to which depth (metres from its upper
    edge) it has the colour of the material `other`, which is an edge of the mesh that Nanite keeps; loose: how uneven these edges are, as a share of the width; ripple bends them
    with the cloth; twist turns the lower end about the middle of the sheet (radians)."""
    g = rng(a.name, key, "cloth")
    wide = x1 - x0
    bands = [(max(lo, 0.0), min(hi, drop)) for lo, hi in bands if lo < drop - 0.02]
    v = np.linspace(0, drop, max(2, int(round(drop / down))) + 1)
    for e in {e for b in bands for e in b if 0.01 < e < drop - 0.01}:
        v = np.append(v[(np.abs(v - e) > down * 0.33) | np.isin(v, [q for b in bands for q in b])], e)
    U, V = np.meshgrid(np.linspace(0, wide, max(2, int(round(wide / across))) + 1), np.unique(v), indexing="ij")
    seat, phase = g.uniform(0, 60), g.uniform(0, 6.28)
    inside = np.zeros(V.shape[1] - 1, bool)
    middles = (V[0, 1:] + V[0, :-1]) / 2
    V = V.copy()
    for k, (lo, hi) in enumerate(bands):
        inside |= (middles > lo) & (middles < hi)
        for q, e in enumerate((lo, hi)):                           # where the string was tied the dye crept in
            V[:, np.isclose(V[0], e)] += (loose * (hi - lo) * noise(np.stack([U[:, 0], 0 * U[:, 0] + 3 * k + q, 0 * U[:, 0] + seat], -1), 14.0, 17))[:, None]
    grow = smoothstep(0.0, 0.7, V / max(drop, 0.3)) * 0.8 + 0.2
    Q = np.stack([U * waves + seat, V * 0.35, 0 * U + seat], -1)
    Y = y + fold * grow * (np.sin(U * waves * 6.28 * 0.9 + phase + 1.6 * noise(Q, 0.8, 3)) + 1.2 * noise(Q, 1.3, 5)) + curl * smoothstep(0.75, 1.0, V / drop) * noise(Q, 0.7, 9)
    X = x0 + U + 0.10 * fold * grow * noise(Q, 1.7, 6) - (U / wide - 0.5) * 0.02 * grow
    bent = V + ripple * smoothstep(0.0, 0.3, V) * smoothstep(0.0, 0.3, drop - V) * noise(np.stack([U, 0 * U, V * 0.4], -1) + seat, 5.0, 13)
    Z = top - bent - 0.010 * noise(Q, 0.9, 7) * grow
    turn, middle, depth = twist * smoothstep(0.15, 1.0, V / drop), (x0 + x1) / 2, Y - y
    X, Y = middle + (X - middle) * np.cos(turn) - depth * np.sin(turn), y + (X - middle) * np.sin(turn) + depth * np.cos(turn) + twist * 0.10 * smoothstep(0.3, 1.0, V / drop)
    crease = np.gradient(np.gradient(depth, axis=0), axis=0)                  # the hollows of the folds keep the light out
    cloud = fbm(np.stack([X * 2.2, V * 0.7, 0 * U + seat], -1), 1.6, 3, 4)     # the dye took unevenly, and the sun bleaches what hangs in front
    shown = np.full(U.shape, tone) + np.clip(crease / max(np.abs(crease).max(), 1e-6), -1, 1) * -0.10 + 0.20 * cloud - stains * smoothstep(0.6, 0.0, drop - V) * (0.6 + noise(Q, 2.0, 8))
    if hem:
        shown = shown - 0.10 * (V > drop - hem)
    uv = np.stack([U, V], -1) / hata_mesh.TILES[hata_mesh.layout(mat)] + g.random(2)
    ribbon(a, np.stack([X, Y, Z], -1), mat, np.clip(shown, 0.03, 1), flip=not flip, uv=uv)
    if inside.any():                                               # the faces of ribbon() go down the cloth and then across it
        if other not in a.mats:
            a.mats.append(other)
        count = (U.shape[0] - 1) * len(inside)
        a.mat[-count:] = np.where(np.tile(inside, U.shape[0] - 1), a.mats.index(other), a.mats.index(mat)).tolist()


def rod(a, x0, x1, key, r=0.014, z=0.0, y=0.0):
    hata_mesh.bamboo(a, (x0, y, z), (x1, y, z), r, r * 0.88, key, node=0.24, sides=(8, 6, 4), mat="TownBamboo", bow=0.003, tone=0.6)


def noren(wide, drop, panels, mat, key, bands=(), other=None, loops=True, tone=0.5, fold=0.016):
    """Cloth in the doorway of a shop, sewn together at the top and open below. Pivot in the middle of its pole."""
    def make(a):
        g = rng(a.name)
        rod(a, -wide / 2 - 0.05, wide / 2 + 0.05, "rod")
        edges = np.linspace(-wide / 2, wide / 2, panels + 1)
        for k in range(panels):
            x0, x1 = edges[k] + 0.003, edges[k + 1] - 0.003
            cloth(a, x0, x1, -0.034 if loops else -0.004, drop + g.uniform(-0.012, 0.012), mat, ("panel", k), tone + g.uniform(-0.05, 0.05), fold=fold, waves=g.uniform(3.4, 4.6), twist=g.uniform(-0.10, 0.10), y=0.004 * (-1) ** k, stains=0.10,
                  bands=bands, other=other, hem=0.02, curl=0.03)
            if loops:
                for x in np.linspace(x0 + 0.035, x1 - 0.035, 3):              # the tabs that go round the pole
                    q = np.linspace(-0.35, math.pi + 0.35, 9)
                    ring = np.concatenate([[[0.0, -0.044]], np.stack([0.0185 * np.cos(q), 0.0185 * np.sin(q)], -1), [[-0.0005, -0.044]]])
                    P = np.stack([np.stack([0 * ring[:, 0] + x + s * 0.017, ring[:, 0], ring[:, 1]], -1) for s in (-1, 1)])
                    ribbon(a, P, mat, tone - 0.06)
    return make


def dye_poles(a):
    """Two forked poles 3.9 m apart with a bar at 3.35 m, where the dyers hang long cloth. The cloth is SM_RoomTownDyeCloth, its pivot at the middle of the bar."""
    crisp(a, 38)
    g = rng(a.name)
    for s in (-1, 1):
        x = s * 1.95
        log(a, (x, 0.0, -0.10), (x + s * 0.02, 0.01, 3.30), 0.075, 0.056, "TownWood", ("pole", s), sides=(11, 7, 5), seg=0.35, bow=0.006, rough=0.007, tone=0.55)
        for q in (-1, 1):                                  # the fork
            log(a, (x + s * 0.02, 0.01, 3.20), (x + s * 0.03, 0.01 + q * 0.105, 3.52), 0.036, 0.026, "TownWood", ("fork", s, q), sides=(8, 6, 4), seg=0.15, bow=0.03, tone=0.5)
        log(a, (x + s * 0.02, 0.92, -0.05), (x, 0.03, 2.25), 0.042, 0.034, "TownWood", ("stay", s), sides=(8, 6, 4), seg=0.4, bow=0.008, tone=0.45)
        lashing(a, (x + s * 0.012, 0.03, 2.22), (0, 0, 1), 0.078, 4, 0.008, ("lash", s))
        for k in range(5):
            t = k * 1.257 + g.uniform(-.2, .2)
            cobble(a, (x + 0.15 * math.cos(t), 0.15 * math.sin(t), 0.03), (0.17, 0.14, 0.13), ("wedge", s, k), rot=t, res=4)
        a.ucx_beam((x, 0, 0), (x, 0, 3.3), 0.08)
        a.ucx_beam((x + s * 0.02, 0.92, 0.0), (x, 0.08, 2.15), 0.05, 6)
    hata_mesh.bamboo(a, (-2.35, 0.01, 3.35), (2.40, 0.01, 3.35), 0.036, 0.030, "bar", node=0.33, sides=(10, 6, 4), mat="TownBamboo", bow=0.0, tone=0.55)
    soil(a, 0.30, 0.55)


def dye_cloth(kind):
    """Lengths of new cloth, a foot wide, thrown over the bar and falling to both sides: from the ground up to 0.5 m one sees the feet of who stands behind. Pivot on the bar."""
    def make(a):
        g = rng(a.name)
        x, k = -1.72, 0
        plan = {"deep": ("TownIndigo", "TownIndigo", "TownIndigoMid", "TownIndigo", "TownIndigoMid", "TownIndigo", "TownIndigoPale", "TownIndigo"),
                "pale": ("TownCloth", "TownIndigoPale", "TownCloth", "TownCloth", "TownIndigoPale", "TownIndigoMid", "TownCloth", "TownIndigoPale")}.get(kind)
        if plan:
            for k, mat in enumerate(plan):
                w = 0.365
                front, back = g.uniform(2.35, 2.82), g.uniform(1.5, 2.7)
                tone = g.uniform(0.36, 0.62)
                ties = []
                if kind == "deep" and k in (2, 4):             # tied before dyeing: where the string lay it stayed white
                    ties = [(t, t + g.uniform(0.022, 0.050)) for t in np.cumsum(g.uniform(0.16, 0.34, 9)) + 0.2 if t < front - 0.1]
                cloth(a, x, x + w, 0.030, front, mat, ("front", k), tone, across=0.040, down=0.13, fold=g.uniform(0.018, 0.032), waves=g.uniform(3.4, 5.4), y=-0.055, stains=0.10, bands=ties, other="TownCloth", loose=0.55, curl=0.06, ripple=0.03, twist=g.uniform(-0.42, 0.42))
                cloth(a, x + 0.004, x + w - 0.004, 0.030, back, mat, ("back", k), tone - 0.08, across=0.052, down=0.15, fold=g.uniform(0.016, 0.028), waves=g.uniform(3.0, 4.4), y=0.055, stains=0.10, curl=0.06, twist=g.uniform(-0.35, 0.35))
                t = np.linspace(0, math.pi, 7)
                P = np.stack([np.stack([0 * t + q, -0.036 * np.cos(t), 0.030 + 0.012 * np.sin(t)], -1) for q in (x + 0.002, x + w - 0.002)])
                ribbon(a, P, mat, tone)
                x += w + g.uniform(0.035, 0.085)
        else:                                                  # three pieces sewn into broad ones for the lord's household: dyed bands and a half dipped one
            for k, (w, mat, other, front, bands) in enumerate(((1.10, "TownIndigo", "TownCloth", 2.70, ((0.55, 0.68), (0.74, 0.79), (1.75, 1.88))), (1.08, "TownCloth", "TownIndigoMid", 2.52, ((1.62, 9.0),)), (1.10, "TownPersimmon", "TownCloth", 2.66, ((2.05, 2.12), (2.20, 2.40))))):
                ripple = 0.06 if k == 1 else 0.012
                tone = (0.5, 0.55, 0.5)[k]
                cloth(a, x, x + w, 0.030, front, mat, ("front", k), tone, across=0.052, down=0.13, fold=0.050, waves=(2.5, 3.2, 2.2)[k], y=-0.060, stains=0.10, bands=bands, other=other, curl=0.06, ripple=ripple, twist=(0.10, -0.12, 0.14)[k])
                cloth(a, x + 0.004, x + w - 0.004, 0.030, front - g.uniform(0.3, 0.9), mat, ("back", k), tone - 0.08, across=0.070, down=0.15, fold=0.042, waves=(2.2, 2.8, 2.0)[k], y=0.060, stains=0.10, bands=bands, other=other, curl=0.06, ripple=ripple, twist=(0.10, -0.12, 0.14)[k])
                t = np.linspace(0, math.pi, 7)
                ribbon(a, np.stack([np.stack([0 * t + q, -0.036 * np.cos(t), 0.030 + 0.012 * np.sin(t)], -1) for q in np.linspace(x + 0.002, x + w - 0.002, 4)]), mat, tone)
                x += w + 0.05
    return make


# Light -------------------------------------------------------------------------------------------------------------------
def _lantern(a, top, r, h, key, mat="TownLantern"):
    """Paper on a basket of split bamboo, a ring of wood above and below. top: where its handle is tied. Its paper is the sheet of the windows from bottom to top: brightest where
    the flame stands, darker to both ends and where two strips lie on each other. A lantern that folds is a guess for 1570; those of that time may have been stiff baskets."""
    top = np.asarray(top, float)
    z = np.linspace(0, 1, 27)
    hoop = 0.0035 * np.abs(np.cos(z * 13 * math.pi))
    profile = r * (0.80 + 0.20 * np.sin(math.pi * np.clip(z * 1.1 - 0.05, 0, 1)) ** 0.6)
    P = np.stack([profile + hoop, -0.075 - h + h * z], -1)
    t = np.linspace(0, 2 * math.pi, 19)
    R = np.stack(np.broadcast_arrays(P[:, :1] * np.cos(t[:-1]), P[:, :1] * np.sin(t[:-1]), P[:, 1:]), -1) + top
    a.loft(R, quad_uv(np.stack(np.broadcast_arrays(0.47 + 0.09 * np.sin(t)[None], 0.03 + 0.94 * z[:, None]), -1)), mat, caps=(False, False), tone=0.5)
    q = np.linspace(0, ROUND, 19)
    for k, level in enumerate((-0.075, -0.075 - h)):
        for d in (-0.010, 0.008):
            tube(a, top + np.stack([r * 0.80 * np.cos(q), r * 0.80 * np.sin(q), 0 * q + level + d], -1), 0.010, "TownWoodDark", (key, "ring", k, d), 6, caps=(False, False), tone=0.35)
    disc = top + np.stack([r * 0.80 * np.cos(q[:-1]), r * 0.80 * np.sin(q[:-1]), 0 * q[:-1] - 0.075 - h], -1)
    a.add(np.concatenate([disc, disc + [0, 0, 0.004]]), [tuple(range(18))[::-1], tuple(range(18, 36))], np.tile(disc[:, :2] / 2.0, (2, 1)), "TownWoodDark", tone=0.3)
    arc = np.linspace(0, math.pi, 9)
    tube(a, top + np.stack([r * 0.80 * np.cos(arc), 0 * arc, -0.075 + 0.075 * np.sin(arc)], -1), 0.0045, "IronForged", (key, "handle"), 5)


def lantern_hung(a):
    """A paper lantern to hang under the eaves or at a gate. Pivot at the hook, the light is 0.32 m below it."""
    tube(a, [(0, 0, 0.0), (0, 0, -0.06), (0.012, 0, -0.085), (0, 0, -0.10), (-0.012, 0, -0.088)], 0.004, "IronForged", "hook", 5)
    _lantern(a, (0, 0, -0.095), 0.125, 0.30, "l")


def lantern_pole(a):
    """A lantern on a pole for the guards of a gate, in a foot of crossed timbers. The light is at 1.82 m."""
    crisp(a, 40)
    for k, d in enumerate(((1, 0), (0, 1))):
        d = np.array([*d, 0.0])
        timber(a, -0.36 * d + [0, 0, 0.055 + 0.035 * k], 0.36 * d + [0, 0, 0.055 + 0.035 * k], 0.10, 0.09, "TownWood", ("foot", k), bevel=0.010, wear=0.005, seg=0.2, tone=0.45)
    for s in (-1, 1):
        for d in ((1, 0), (0, 1)):
            d = np.array([*d, 0.0]) * s
            timber(a, 0.30 * d + [0, 0, 0.10], 0.03 * d + [0, 0, 0.52], 0.04, 0.045, "TownWood", ("strut", s, d[0]), bevel=0.005, seg=0.3, tone=0.4)
    log(a, (0, 0, 0.05), (0.005, 0, 2.32), 0.032, 0.024, "TownWood", "pole", sides=(9, 6, 4), seg=0.35, bow=0.003, tone=0.5)
    timber(a, (-0.05, 0, 2.20), (0.38, 0, 2.20), 0.035, 0.045, "TownWood", "arm", bevel=0.006, seg=0.2, tone=0.5)
    tube(a, [(0.33, 0, 2.18), (0.33, 0, 2.12), (0.342, 0, 2.10)], 0.0045, "IronForged", "hook", 5)
    _lantern(a, (0.33, 0, 2.125), 0.165, 0.46, "l")
    soil(a, 0.20, 0.5)
    a.ucx_beam((0, 0, 0), (0, 0, 2.2), 0.10)


def fire_basket(a):
    """An iron basket on three poles with pine that burns down: the light of guards. The fire is at 1.35 m."""
    crisp(a, 40)
    g = rng(a.name)
    for k in range(3):
        t = 2 * math.pi * k / 3 + 0.3
        d = np.array([math.cos(t), math.sin(t), 0])
        log(a, 0.46 * d - [0, 0, 0.04], -0.10 * d + [0, 0, 1.34], 0.030, 0.024, "TownWood", ("leg", k), sides=(8, 6, 4), seg=0.3, bow=0.006, tone=0.4)
    lashing(a, (0, 0, 1.08), (0, 0, 1), 0.060, 5, 0.008, "lash")
    q = np.linspace(0, ROUND, 21)
    for k, (r, z) in enumerate(((0.12, 1.12), (0.185, 1.20), (0.235, 1.31), (0.265, 1.44))):
        tube(a, np.stack([r * np.cos(q), r * np.sin(q), 0 * q + z], -1), 0.0085 if k < 3 else 0.011, "IronForged", ("hoop", k), 6, caps=(False, False), tone=0.4)
    for k in range(11):
        t = 2 * math.pi * k / 11
        tube(a, [(r * math.cos(t), r * math.sin(t), z) for r, z in ((0.02, 1.095), (0.12, 1.12), (0.187, 1.20), (0.237, 1.31), (0.267, 1.44), (0.285, 1.50))], 0.0075, "IronForged", ("rib", k), 5, tone=0.4)
    for k in range(13):
        t, up = g.uniform(0, 6.28), g.uniform(0, 1)
        d, l = np.array([math.cos(t), math.sin(t), g.uniform(-.25, .5)]), g.uniform(0.13, 0.20)
        c = np.array([g.uniform(-.06, .06), g.uniform(-.06, .06), 1.20 + 0.20 * up])
        r = g.uniform(0.020, 0.034)
        if k % 3:
            log(a, c - d * l, c + d * l, r, None, "WoodCharred", ("wood", k), sides=(7, 5, 4), seg=0.15, tone=g.uniform(0.2, 0.6))
        else:                                                  # glows through
            line = np.array([c - d * l, c - d * l * 0.3, c + d * l * 0.4, c + d * l])
            room = np.interp(line[:, 2], [1.12, 1.20, 1.31, 1.44], [0.12, 0.185, 0.235, 0.265]) - r - 0.012
            line[:, :2] *= np.min(np.minimum(1, room / np.maximum(np.hypot(line[:, 0], line[:, 1]), 1e-6)))
            tube(a, line, [r * 0.8, r, r, r * 0.7], "Embers", ("wood", k), 7, tone=g.uniform(0.4, 0.8))
    for k in range(9):
        t = g.uniform(0, 6.28)
        rock(a, (g.uniform(0, 0.13) * math.cos(t), g.uniform(0, 0.13) * math.sin(t), 1.185 + g.uniform(0, 0.05)), (0.09, 0.08, 0.07), "Embers", ("coal", k), (3, 2, 2), cuts=5, tone=g.uniform(0.3, 0.8))
    soil(a, 0.25, 0.5)
    a.ucx_beam((0, 0, 0), (0, 0, 1.45), 0.18)


# What stands about in a town --------------------------------------------------------------------------------------------
def bale(a, key, at, yaw, flat=0.182, roll=0.0, blades_too=True):
    """A bale of rice as in room_kit_road.py with a tenth of its triangles, for stacks that nobody examines."""
    g = rng(a.name, "bale", key)
    start = len(a.V)
    n, m, r = 15, 14, g.uniform(0.196, 0.212)
    s, t = np.linspace(-1, 1, n), np.linspace(0, 2 * math.pi, m, endpoint=False)
    prof = r * (1 - 0.40 * np.abs(s) ** 11)
    for b in (-0.62, -0.21, 0.21, 0.62):
        prof = prof - 0.016 * np.exp(-((s - b) / 0.07) ** 2)
    P = np.stack(np.broadcast_arrays(0.37 * s[:, None], prof[:, None] * np.cos(t)[None], prof[:, None] * np.sin(t)[None]), -1)
    P[..., 2] = np.maximum(P[..., 2], -flat) + flat
    seat = g.uniform(0, 50)
    P[..., 1:] *= 1 + 0.05 * fbm(P * [1, 3, 3] + seat, 5.0, 2, 3)[..., None]
    uv = np.stack(np.broadcast_arrays(np.linspace(0, 1.38, m + 1)[None] + g.uniform(0, 1), 0.37 * s[:, None] / 0.91), -1)
    tone = g.uniform(0.14, 0.42)
    a.loft(P, quad_uv(uv), "StrawGold", tone=tone)
    q = np.linspace(0, ROUND, 15)
    for k, b in enumerate((-0.62, -0.21, 0.21, 0.62)):
        rope(a, np.stack([0 * q + 0.37 * b, (r - 0.006) * np.cos(q), np.maximum((r - 0.006) * np.sin(q), -flat) + flat], -1), 0.010, (key, "rope", k), smooth=False, caps=(False, False))
    for side in (-1, 1):
        rope(a, [(side * 0.374, -0.145, flat + 0.03), (side * 0.390, 0.0, flat + 0.005), (side * 0.374, 0.145, flat - 0.03)], 0.008, (key, "lid", side), smooth=False)
    c = 46
    ang, side = g.uniform(0, 2 * math.pi, c), g.choice([-1, 1], c)
    if blades_too:
        blades(a, np.stack([side * 0.352, 0.17 * np.cos(ang), np.maximum(0.17 * np.sin(ang), -0.16) + flat], -1), np.stack([side * 1.0, np.cos(ang) * 0.5 + g.normal(0, .3, c), np.sin(ang) * 0.5 + g.normal(0, .3, c)], -1), g.uniform(0.04, 0.09, c), 0.012, "StrawGold", (key, "ends"), 0.2, tone=tone + 0.1)
    moved(a, start, turned(yaw, 0, roll), at)


def bale_row(a):
    """Seven bales as they were thrown down before the scales: low, one can look over them."""
    crisp(a, 40)
    g = rng(a.name)
    for k, (x, y, z, yaw) in enumerate(((-0.86, 0.02, 0.0, 1.55), (-0.43, -0.03, 0.0, 1.60), (0.0, 0.03, 0.0, 1.53), (0.44, 0.0, 0.0, 1.62), (-0.60, 0.02, 0.345, 1.50), (-0.16, 0.0, 0.350, 1.61), (0.98, 0.22, 0.0, 0.62))):
        bale(a, k, (x, y, z), yaw)
    soil(a, 0.10, 0.5)
    a.ucx_box((-0.22, 0, 0.19), (1.75, 0.76, 0.38))
    a.ucx_box((-0.38, 0, 0.55), (0.90, 0.74, 0.36))
    a.ucx_box((0.98, 0.22, 0.19), (0.76, 0.42, 0.38), turned(0.62))


def bale_pile(a):
    """Bales piled up on a floor of boards against the wet, under mats that are tied down: 1.65 m high, one can hide behind it."""
    crisp(a, 40)
    g = rng(a.name)
    for k, x in enumerate((-0.72, 0.0, 0.72)):
        timber(a, (x, -0.46, 0.07), (x, 0.46, 0.07), 0.12, 0.13, "TownWood", ("bearer", k), bevel=0.012, wear=0.005, seg=0.3, tone=0.4)
    for k, y in enumerate((-0.35, -0.12, 0.12, 0.35)):
        timber(a, (-0.98, y, 0.150), (0.98, y, 0.150), 0.215, 0.03, "TownWoodDark", ("floor", k), bevel=0.005, seg=0.4, tone=g.uniform(0.4, 0.65))
    for k in range(8):                                             # of the upper layers one sees only the mats
        bale(a, k, (-0.66 + 0.44 * (k % 4), g.uniform(-.02, .02), 0.165 + 0.345 * (k // 4)), 1.57 + g.uniform(-.05, .05), blades_too=k < 4)
    n, m = 53, 15
    t = np.linspace(0, 2 * math.pi, n)
    q = np.array([0, 0.12, 0.24, 0.36, 0.44, 0.45, 0.56, 0.68, 0.80, 0.88, 0.94, 0.985, 1.0, 1.0, 1.0])
    share = np.array([1.0] * 9 + [0.975, 0.90, 0.74, 0.50, 0.25, 0.0])
    over = (np.arange(m) > 4) * 1.0                              # the upper mat lies over the lower one
    c, w = np.cos(t), np.sin(t)
    ring = (np.abs(c) ** 7 + np.abs(w / 1.0) ** 7) ** (-1 / 7)
    A, B = 0.955 * ring * c, 0.475 * ring * w                      # a box with round corners
    seam = 0.014 * np.abs(np.cos(math.pi * (A + 0.22) / 0.44)) * (np.abs(B) > 0.40)
    X, Y = A[:, None] * share * (1 - 0.035 * q), B[:, None] * share * (1 - 0.05 * q)
    low = 0.58 + 0.07 * noise(np.stack([A, B, 0 * A], -1), 2.4, 3) + 0.02 * noise(np.stack([A, B, 0 * A], -1), 9.0, 4)
    Q = np.stack([X, Y, 0 * X + q], -1)
    Z = low[:, None] + (1.655 - low[:, None]) * q + (0.022 * fbm(Q, 2.5, 3, 5) - 0.035 * np.abs(X) ** 2) * smoothstep(0.7, 1.0, q)
    Z = Z + 0.05 * noise(np.stack([A, B, 0 * A + 7], -1), 2.2, 5)[:, None] * smoothstep(0.24, 0.44, q) * smoothstep(0.80, 0.45, q)
    bulge = (0.030 * fbm(Q, 2.2, 3, 7) - 1.6 * seam[:, None] + 0.010 + 0.016 * over) * smoothstep(1.0, 0.8, q)
    X, Y = X + bulge * np.sign(A)[:, None] * (np.abs(A) > 0.90)[:, None], Y + bulge * np.sign(B)[:, None]
    P = np.stack([X, Y, Z], -1)
    P[-1] = P[0]
    around, down = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(np.stack([A, B], -1), axis=0), axis=1))]), np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P[0], axis=0), axis=1))])
    uv = np.stack(np.broadcast_arrays(around[:, None], down[None]), -1) / 0.91
    tone = np.clip(0.36 + 0.30 * fbm(Q, 1.3, 3, 9) + 0.16 * over - 0.16 * (np.arange(m) == 4), 0.05, 1)
    ribbon(a, P, "ThatchCut", tone, uv=uv)
    inner = np.stack([P[:, 0], P[:, 0] * [0.965, 0.93, 1] + [0, 0, 0.09]], 1)      # the edge of the mat turns in
    ribbon(a, inner, "ThatchCut", 0.2, flip=True)
    top = lambda x, y: 1.655 - 0.035 * abs(x) ** 2
    for k, x in enumerate((-0.52, 0.03, 0.55)):                    # ropes over it, made fast to the floor
        rope(a, [(x, -0.47, 0.13), (x, -0.500, 0.60), (x + 0.01, -0.485, 1.20), (x, -0.455, 1.52), (x, -0.32, 1.655), (x, 0.0, top(x, 0) + 0.018), (x, 0.32, 1.655), (x, 0.455, 1.52), (x - 0.01, 0.485, 1.20), (x, 0.500, 0.60), (x, 0.47, 0.13)], 0.012, ("tie", k), smooth=True)
    for s in (-1, 1):                                              # two poles keep the wind out of the mats
        hata_mesh.bamboo(a, (-1.06, s * 0.20, 1.672), (1.08, s * 0.21, 1.668), 0.021, 0.017, ("pole", s), sides=(7, 5, 4), mat="TownBamboo", bow=0.004, tone=0.55)
    soil(a, 0.14, 0.5)
    a.ucx_hull([(x * c, y * w, z) for c, w in ((0.92, 0.37), (0.80, 0.48)) for x in (-1, 1) for y in (-1, 1) for z in (0.0, 1.66)])


def loaded_cart(a):
    """A hand cart with bales for the castle under a mat, tied down; one can hide behind it. Two wheels, the shafts rest on a prop to +X. That a town had such carts in 1570
    is a guess: what is known are carts drawn by oxen, and loads on horses and backs."""
    from room_kit_village import _cart_bed
    crisp(a, 40)
    _cart_bed(a)
    a.mats = [{"WoodGrey": "TownWood", "WoodDark": "TownWoodDark"}.get(m, m) for m in a.mats]
    g = rng(a.name)
    top = 0.892
    for k, (x, y, z, yaw) in enumerate(((-1.02, -0.01, 0.0, 1.57), (-0.59, 0.01, 0.0, 1.54), (-0.16, 0.0, 0.0, 1.60), (0.27, 0.01, 0.0, 1.56), (0.70, -0.01, 0.0, 1.58), (-0.80, 0.0, 0.345, 1.55), (-0.37, 0.02, 0.345, 1.60), (0.06, 0.0, 0.345, 1.55), (0.49, 0.0, 0.345, 1.59))):
        bale(a, k, (x, y, top + z), yaw)
    U, W = np.meshgrid(np.linspace(-1.22, 0.92, 24), np.linspace(-0.62, 0.62, 15), indexing="ij")        # the mat over the load
    over = np.maximum(np.abs(W) - 0.40, 0)
    ends = np.maximum(np.maximum(-1.02 - U, U - 0.72), 0)
    Z = top + 0.752 + 0.022 * np.abs(np.cos(math.pi * (U + 0.80) / 0.43)) - 1.9 * over ** 1.2 - 1.3 * ends + 0.008 * fbm(np.stack([U, W, 0 * U], -1), 3.0, 2, 3)
    slab(a, np.stack([U, W * (1 - 0.18 * (over > 0)), Z], -1), 0.014, np.stack([W, U], -1) / 0.91, "ThatchCut", tone=0.4)
    for k, x in enumerate((-0.75, -0.10, 0.52)):
        path = [(x, -0.62, 0.86), (x, -0.56, 1.30), (x, -0.41, top + 0.765), (x + 0.01, 0.0, top + 0.792), (x, 0.41, top + 0.765), (x, 0.56, 1.30), (x, 0.62, 0.86)]
        rope(a, path, 0.011, ("tie", k), smooth=True)
    timber(a, (2.32, 0.0, 0.0), (2.40, 0.0, 0.73), 0.06, 0.06, "TownWood", "prop", up=(0, -1, 0), bevel=0.008, seg=0.3, tone=0.5)
    timber(a, (2.36, -0.22, 0.03), (2.36, 0.22, 0.03), 0.09, 0.06, "TownWood", "propfoot", bevel=0.008, seg=0.3, tone=0.4)
    soil(a, 0.35, 0.6)
    a.ucx_hull([(x, y, z) for low, high, w, z in ((-1.20, 0.90, 0.60, 0.86), (-1.20, 0.90, 0.58, 1.20), (-1.04, 0.74, 0.42, 1.68)) for x in (low, high) for y in (-w, w)])
    for s in (-1, 1):                                              # the shafts; nobody walks between them, the yoke shuts their end
        a.ucx_beam((1.30, s * 0.43, 0.77), (2.56, s * 0.40, 0.75), 0.065, 6)
    a.ucx_box((2.45, 0, 0.75), (0.10, 1.04, 0.14))
    a.ucx_beam((2.36, 0, 0.0), (2.36, 0, 0.75), 0.05, 6)


def pail(a, centre, key, r=0.135, h=0.20, M=None):
    start = len(a.V)
    tub(a, (0, 0, 0), r * 0.88, r, h, key, staves=11, mat="TownWood", hoops=(0.2, 0.75), floor=0.015, thick=0.012, hoop="TownBamboo")
    for s in (-1, 1):
        timber(a, (s * (r - 0.006), 0, h - 0.03), (s * (r + 0.004), 0, h + 0.085), 0.035, 0.012, "TownWood", (key, "ear", s), up=(s, 0, 0), bevel=0.003, seg=0.3, tone=0.5)
    log(a, (-r - 0.02, 0, h + 0.062), (r + 0.02, 0, h + 0.062), 0.0085, None, "TownWood", (key, "grip"), sides=(6, 5, 4), bow=0, seg=0.3, tone=0.6)
    moved(a, start, M, centre)


def fire_tub(a):
    """The water tub of a street, a pail and a ladle on its lid: against fire. Pails piled up like a pyramid and tubs on the ridge of the roof belong to a later time."""
    crisp(a, 38)
    g = rng(a.name)
    for s in (-1, 1):
        timber(a, (s * 0.24, -0.46, 0.05), (s * 0.24, 0.46, 0.05), 0.11, 0.10, "TownWood", ("bearer", s), bevel=0.012, seg=0.3, tone=0.4)
    tub(a, (0, 0, 0.10), 0.40, 0.455, 0.80, "tub", staves=22, mat="TownWoodDark", hoops=(0.12, 0.45, 0.82), floor=0.05, thick=0.030, hoop="TownBamboo")
    t = np.linspace(0, 2 * math.pi, 22, endpoint=False)
    ring = np.stack([0.425 * np.cos(t), 0.425 * np.sin(t), 0 * t + 0.80], -1)
    a.add(ring, [tuple(range(22))], ring[:, :2], "RoomStillWater", tone=0.4)
    for k, y in enumerate((-0.335, -0.205, -0.075, 0.055)):         # the lid covers the front half and a little more
        l = math.sqrt(max(0.47 ** 2 - (abs(y) + (0.06 if k != 3 else -0.02)) ** 2, 0.02))
        timber(a, (-l, y, 0.918), (l, y, 0.918), 0.126, 0.026, "TownWood", ("lid", k), bevel=0.004, wear=0.002, seg=0.4, tone=g.uniform(0.4, 0.7))
    for s in (-1, 1):
        timber(a, (s * 0.20, -0.36, 0.945), (s * 0.20, 0.10, 0.945), 0.045, 0.028, "TownWoodDark", ("batten", s), bevel=0.004, seg=0.4, tone=0.4)
    pail(a, (-0.13, -0.14, 0.960), "pail", 0.150, 0.215, turned(0.5))
    tube(a, [(0.10, 0.16, 0.84), (0.16, 0.30, 0.97), (0.22, 0.47, 1.10)], 0.0095, "TownBamboo", "ladle", 6, tone=0.6)
    soil(a, 0.25, 0.55)
    a.ucx_beam((0, 0, 0), (0, 0, 0.95), 0.47)
    a.ucx_beam((-0.13, -0.14, 0.95), (-0.13, -0.14, 1.20), 0.15)


def well(a):
    """The well of a quarter: stones round it, a square kerb of four crossed beams, two posts with a wheel of wood, a rope and a pail."""
    crisp(a, 38)
    g = rng(a.name)
    for k in range(17):                                       # flat stones that keep the mud away
        t = 2 * math.pi * k / 17 + g.uniform(-.08, .08)
        r = g.uniform(0.95, 1.20)
        block(a, (r * math.cos(t), r * math.sin(t), -0.03), (g.uniform(0.34, 0.50), g.uniform(0.28, 0.42), 0.17), "TownCobble", ("flag", k), 4, 0.03, 4, flat=True, matrix=turned(t + g.uniform(-.3, .3)), tone=g.uniform(0.3, 0.7))
    for level in range(3):                                    # beams crossed like the character for a well
        z = 0.12 + 0.205 * level
        for s in (-1, 1):
            timber(a, (-0.80, s * 0.56, z), (0.80, s * 0.56, z), 0.105, 0.195, "TownWood", ("x", level, s), bevel=0.012, wear=0.007, seg=0.25, tone=g.uniform(0.35, 0.65))
            timber(a, (s * 0.56, -0.80, z + 0.1025), (s * 0.56, 0.80, z + 0.1025), 0.105, 0.195 if level < 2 else 0.19, "TownWood", ("y", level, s), bevel=0.012, wear=0.007, seg=0.25, tone=g.uniform(0.35, 0.65))
    P = np.array([[-0.55, -0.55, 0.055], [0.55, -0.55, 0.055], [0.55, 0.55, 0.055], [-0.55, 0.55, 0.055]])
    a.add(P, [(0, 1, 2, 3)], P[:, :2], "RoomStillWater", tone=0.15)
    for s in (-1, 1):
        inner = [wall_at((s * 0.505, -s * 0.55, 0), (0, s, 0), (-s, 0, 0)), wall_at((s * 0.55, s * 0.505, 0), (-s, 0, 0), (0, -s, 0))]
        for k, place in enumerate(inner):
            U, H = np.meshgrid(np.linspace(0, 1.1, 5), np.linspace(0.05, 0.16, 2), indexing="ij")
            ribbon(a, place(U, H, 0 * U), "TownCobble", 0.2, flip=True)
            ribbon(a, place(U, H, 0 * U - 0.02), "TownCobble", 0.2)
        timber(a, (s * 0.735, 0, 0.0), (s * 0.735, 0, 2.28), 0.125, 0.125, "TownWood", ("post", s), up=(0, -1, 0), bevel=0.012, wear=0.005, bow=0.002, seg=0.3, tone=0.5)
        a.ucx_box((s * 0.735, 0, 1.1), (0.14, 0.14, 2.3))
    timber(a, (-0.93, 0, 2.18), (0.93, 0, 2.18), 0.11, 0.14, "TownWood", "beam", bevel=0.012, wear=0.005, seg=0.3, tone=0.55)
    for s in (-1, 1):
        off = unit(np.array([0, s * 0.40, 1.0]))
        timber(a, (-1.02, s * 0.13, 2.345), (1.02, s * 0.13, 2.345), 0.30, 0.024, "TownWood", ("cap", s), up=off, bevel=0.004, wear=0.004, seg=0.4, tone=0.55)
    q = np.linspace(0, ROUND, 15)
    centre = np.array([0, 0, 1.92])
    for k, r in enumerate((0.115, 0.100, 0.115)):
        tube(a, centre + np.stack([0.026 * (k - 1) + 0 * q, r * np.cos(q), r * np.sin(q)], -1), 0.015, "TownWoodDark", ("wheel", k), 7, caps=(False, False), tone=0.5)
    for k in range(4):
        d = np.array([0, math.cos(k * math.pi / 4), math.sin(k * math.pi / 4)])
        timber(a, centre - 0.10 * d, centre + 0.10 * d, 0.030, 0.022, "TownWoodDark", ("spoke", k), up=(1, 0, 0), bevel=0.003, seg=0.5, tone=0.4)
    tube(a, [(-0.06, 0, 1.92), (0.06, 0, 1.92)], 0.012, "IronForged", "axle", 6)
    for s in (-1, 1):
        tube(a, [(s * 0.055, 0, 1.90), (s * 0.055, 0, 2.04), (0, 0, 2.115)], 0.008, "IronForged", ("fork", s), 5)
    arc = np.linspace(0, math.pi, 9)
    run = np.concatenate([[[0, 0.118, 0.98]], centre + np.stack([0 * arc, 0.118 * np.cos(arc), 0.118 * np.sin(arc)], -1), [[0.02, -0.16, 1.4], [0.10, -0.42, 0.86], [0.16, -0.58, 0.79]]])
    rope(a, run, 0.0105, "rope", smooth=False)
    pail(a, (0, 0.118, 0.70), "pail", 0.145, 0.21)
    pail(a, (0.62, -1.02, 0.045), "pail2", 0.150, 0.22, turned(0.8))
    soil(a, 0.25, 0.55)
    mossy(a, 0.6)
    a.ucx_box((0, 0, 0.33), (1.45, 1.45, 0.66))


def bloom(a, centre, key, reach=0.165):
    """The skin of foam in the middle of a vat that works: bubbles of all sizes side by side, flat towards its edge."""
    g = rng(a.name, key, "bloom")
    n, m = 19, 50
    t, f = np.linspace(0, 2 * math.pi, m, endpoint=False), np.linspace(1, 0, n)[:-1]
    edge = reach * (1 + 0.22 * noise(np.stack([np.cos(t) * 1.4, np.sin(t) * 1.4, 0 * t + g.uniform(0, 40)], -1), 1.0, 3))
    X, Y = f[:, None] * edge * np.cos(t) * 1.15, f[:, None] * edge * np.sin(t) * 0.9
    way, far = g.uniform(0, 2 * math.pi, 170), reach * np.sqrt(g.random(170))
    size = g.uniform(0.009, 0.019, 170) * (1.25 - 0.5 * far / reach)
    near = np.hypot(X[..., None] - far * np.cos(way) * 1.15, Y[..., None] - far * np.sin(way) * 0.9) / size
    dome = (np.sqrt(np.clip(1 - near ** 2, 0, 1)) * size).max(-1)
    Z = (0.003 + 0.42 * dome) * smoothstep(1.0, 0.86, f)[:, None] - 0.003 * (f == 1)[:, None]
    P = np.stack([X, Y, Z], -1) + np.asarray(centre, float)
    ribbon(a, P, "TownFoam", np.clip(0.15 + 32 * dome, 0.05, 0.9), closed=True, flip=True, lid=True)


def vats(a):
    """Four jars sunk into a low bench of clay, as dyers have them: indigo that works and foams, one shut with a lid, a paddle; in the middle the hole for warm ashes."""
    crisp(a, 38)
    g = rng(a.name)
    half, top = 1.20, 0.22
    U, W = np.meshgrid(np.linspace(-half, half, 39), np.linspace(-half, half, 39), indexing="ij")
    spots = [(-0.50, -0.50), (0.50, -0.50), (0.50, 0.50), (-0.50, 0.50)]
    q = np.stack([U, W, 0 * U], -1)
    far = np.min([np.hypot(U - x, W - y) for x, y in spots], 0)
    round_ = (np.abs(U) ** 3.2 + np.abs(W) ** 3.2) ** (1 / 3.2) + 0.05 * fbm(q, 1.1, 2, 3)          # trodden clay that runs out flat into the yard, highest round the jars
    H = top * smoothstep(1.13, 0.80, round_) - 0.035 * smoothstep(1.06, 1.16, round_)
    H = H * (1 - 0.30 * smoothstep(0.36, 0.60, far)) + 0.012 * fbm(q, 2.0, 3, 5) * smoothstep(1.14, 0.95, round_) - 0.12 * smoothstep(0.19, 0.08, np.hypot(U, W))
    wet = smoothstep(0.60, 0.36, far + 0.10 * noise(q, 4.0, 4))
    ribbon(a, np.stack([U, W, H], -1), "TownClayOld", np.clip(0.40 + 0.12 * fbm(q, 1.6, 3, 8) - 0.26 * wet - 0.3 * smoothstep(0.2, 0.05, np.hypot(U, W)), 0.05, 1), keep=lambda C: (np.min([np.hypot(C[:, 0] - x, C[:, 1] - y) for x, y in spots], 0) > 0.30) & (C[:, 2] > -0.033))
    a.mask[-1][:, 0] = 0.40 * smoothstep(0.92, 1.12, round_).reshape(-1)
    for k, (x, y) in enumerate(spots):
        lip = [(0.300, 0.05), (0.335, 0.12), (0.345, 0.24), (0.352, 0.300), (0.372, 0.322), (0.376, 0.345), (0.362, 0.360), (0.335, 0.360), (0.318, 0.345), (0.314, 0.300), (0.312, 0.16)]
        lathe(a, np.array(lip), "TownPot", (x, y, 0), (26, 14, 8), (False, False), rough=0.004, tone=g.uniform(0.10, 0.22))
        if k == 2:                                             # shut
            for q, off in enumerate((-0.27, -0.09, 0.09, 0.27)):
                l = math.sqrt(0.41 ** 2 - (abs(off) + 0.03) ** 2)
                timber(a, (x - l, y + off, 0.374), (x + l, y + off, 0.374), 0.176, 0.026, "TownWood", ("lid", q), bevel=0.005, wear=0.002, seg=0.3, tone=g.uniform(0.4, 0.7))
            for s in (-1, 1):
                timber(a, (x + s * 0.2, y - 0.33, 0.402), (x + s * 0.2, y + 0.33, 0.402), 0.045, 0.03, "TownWoodDark", ("lidbar", s), bevel=0.005, seg=0.3, tone=0.4)
            cobble(a, (x, y, 0.455), (0.20, 0.17, 0.12), "weight")
            continue
        r, t = np.linspace(0.315, 0.0, 9)[:-1], np.linspace(0, 2 * math.pi, 26, endpoint=False)
        X, Y = x + r[:, None] * np.cos(t)[None], y + r[:, None] * np.sin(t)[None]
        level = 0.272 - 0.02 * (k == 3)
        ribbon(a, np.stack([X, Y, 0 * X + level], -1), "TownVat", 0.5, closed=True, flip=True, lid=False)
        a.add(np.stack([X[-1], Y[-1], 0 * t + level], -1), [tuple(range(26))], np.stack([X[-1], Y[-1]], -1), "TownVat", tone=0.5)
        if k != 3:                                            # the bloom, dark blue with a skin like copper
            bloom(a, (x + 0.03, y - 0.04 * k, level), k)
    tube(a, [(-0.62, 0.40, 0.06), (-0.50, 0.72, 0.62), (-0.36, 1.08, 1.24)], 0.013, "TownBamboo", "paddle", 7, tone=0.6)
    log(a, (-0.05, 0.05, 0.14), (0.05, -0.06, 0.15), 0.022, None, "WoodCharred", "coal", sides=(6, 5, 4), seg=0.2)
    a.ucx_box((0, 0, 0.45), (1.80, 1.80, 0.90))          # higher than the jars, or one would walk over the dye


def _roll(a, p, way, length, r, mat, key, tone=0.5):
    """A bolt of cloth: a tight roll whose last turn lies open, with the end of its board."""
    p, way = np.asarray(p, float), unit(np.asarray(way, float))
    side = np.cross([0, 0, 1.0], way)
    t = np.linspace(0, 2 * math.pi, 14, endpoint=False)
    ring = r * (np.cos(t)[:, None] * side + 0.80 * np.sin(t)[:, None] * np.array([0, 0, 1.0]))
    ring[:, 2] += 0.80 * r
    R = np.stack([p + ring, p + way * length + ring])
    uv = quad_uv(np.stack(np.broadcast_arrays(np.linspace(0, 2 * math.pi * r, 15)[None], np.array([0, length])[:, None]), -1) / hata_mesh.TILES[hata_mesh.layout(mat)])
    a.loft(R, uv, mat, caps=(False, False), tone=tone)
    for at, d in ((p, -1), (p + way * length, 1)):             # turns of cloth at the end
        rings = [at + ring * f + [0, 0, 0.8 * r * (1 - f)] + way * d * e for f, e in ((1.0, 0.0), (0.80, 0.003), (0.62, -0.004), (0.45, 0.003), (0.28, -0.003))]
        ribbon(a, np.stack(rings), mat, np.repeat(np.array([tone, tone - 0.22, tone, tone - 0.24, tone - 0.05])[:, None], 14, 1), closed=True, flip=d > 0)
        a.add(rings[-1], [tuple(range(14))[::d]], np.zeros((14, 2)) + 0.3, "TownWood", tone=0.6)


def goods_cloth(a):
    """What the dyer's wife sells: bolts of cloth on a low stand and folded pieces. 1.5 m along X, 0.62 m deep."""
    crisp(a, 38)
    g = rng(a.name)
    for k, y in enumerate((-0.20, 0.0, 0.20)):
        timber(a, (-0.75, y, 0.185), (0.75, y, 0.185), 0.195, 0.028, "TownWoodDark", ("top", k), bevel=0.005, wear=0.002, seg=0.4, tone=g.uniform(0.45, 0.7))
    for s in (-1, 1):
        timber(a, (s * 0.62, -0.27, 0.085), (s * 0.62, 0.27, 0.085), 0.05, 0.17, "TownWoodDark", ("leg", s), bevel=0.006, seg=0.3, tone=0.4)
    looks = ("TownIndigo", "TownCloth", "TownIndigoMid", "TownPersimmon", "TownIndigo", "TownIndigoPale", "TownCloth", "TownIndigoMid")
    x = -0.66
    for k, mat in enumerate(looks[:6]):
        r = g.uniform(0.052, 0.066)
        _roll(a, (x + r, -0.24 + g.uniform(-.02, .02), 0.200), (g.uniform(-.04, .04), 1, 0), 0.37, r, mat, ("roll", k), g.uniform(0.4, 0.6))
        x += 2 * r + 0.006
    x = -0.58
    for k, mat in enumerate(looks[3:7]):
        _roll(a, (x + 0.058, -0.22 + g.uniform(-.02, .02), 0.292), (g.uniform(-.05, .05), 1, 0), 0.36, 0.054, mat, ("roll2", k), g.uniform(0.4, 0.6))
        x += 0.125
    z = 0.200
    for k, mat in enumerate(("TownCloth", "TownIndigo", "TownIndigoPale", "TownPersimmon", "TownIndigoMid")):        # folded, one on the other
        h = g.uniform(0.026, 0.040)
        q, wide, deep = g.uniform(-.06, .06), 0.31 + g.uniform(-.02, .02), 0.36 + g.uniform(-.02, .02)
        timber(a, (0.46 - deep * 0.0 - wide / 2, 0.0, z + h / 2), (0.46 + wide / 2, wide * q, z + h / 2), deep, h, mat, ("fold", k), bevel=h * 0.45, wear=0.004, bow=0.004, seg=0.08, tone=g.uniform(0.4, 0.6))
        z += h
    cloth(a, 0.33, 0.60, z - 0.002, z - 0.215, "TownIndigoMid", "sample", 0.5, 0.05, 0.05, 0.006, 2.0, y=-0.205)
    a.ucx_box((0, 0, 0.16), (1.5, 0.6, 0.32))


def _jar(a, x, y, z, r, h, key, kind=0, tone=0.5, mat="TownPot"):
    shapes = (((0.55, 0), (0.62, 0.02), (0.90, 0.30), (1.0, 0.58), (0.86, 0.80), (0.58, 0.91), (0.55, 0.95), (0.64, 1.0), (0.58, 1.0), (0.48, 0.94), (0.50, 0.86), (0.60, 0.70), (0.0, 0.55)),
              ((0.45, 0), (0.50, 0.03), (0.72, 0.35), (0.92, 0.72), (1.0, 0.98), (0.98, 1.0), (0.92, 0.97), (0.66, 0.35), (0.40, 0.12), (0.0, 0.10)),
              ((0.62, 0), (0.70, 0.02), (0.98, 0.22), (1.0, 0.45), (0.72, 0.70), (0.30, 0.82), (0.24, 0.92), (0.32, 1.0), (0.24, 1.0), (0.18, 0.92), (0.0, 0.88)))
    P = np.array(shapes[kind], float) * [r, h] + [0, z]
    lathe(a, P, mat, (x, y, 0), (18, 10, 6), (False, False), rough=r * 0.02, tone=tone)


def goods_pots(a):
    """A potter's mat: jars, bowls piled up, sake flasks. 1.6 m along X, 1 m deep."""
    crisp(a, 40)
    g = rng(a.name)
    U, W = np.meshgrid(np.linspace(-0.82, 0.82, 21), np.linspace(-0.50, 0.50, 11), indexing="ij")
    Z = 0.013 + 0.010 * np.maximum(fbm(np.stack([U, W, 0 * U], -1), 2.2, 2, 3), -0.3)
    slab(a, np.stack([U, W, Z], -1), 0.012, np.stack([W, U], -1) / 0.91, "ThatchCut", tone=0.5)
    for k, (x, y, r, h, kind) in enumerate(((-0.58, 0.20, 0.185, 0.46, 0), (-0.17, 0.24, 0.150, 0.36, 0), (0.16, 0.22, 0.125, 0.30, 0), (0.55, 0.20, 0.210, 0.30, 1), (-0.32, -0.08, 0.075, 0.21, 2), (-0.14, -0.05, 0.070, 0.20, 2), (0.05, -0.08, 0.078, 0.22, 2))):
        _jar(a, x, y, 0.022, r, h, k, kind, g.uniform(0.25, 0.75))
    for k, (x, y, n, r) in enumerate(((-0.62, -0.26, 6, 0.082), (-0.42, -0.31, 4, 0.080), (0.22, -0.26, 7, 0.074), (0.40, -0.30, 5, 0.076), (0.61, -0.24, 3, 0.095))):
        for q in range(n):
            _jar(a, x + g.uniform(-.005, .005), y + g.uniform(-.005, .005), 0.022 + 0.021 * q, r, 0.058, (k, q), 1, g.uniform(0.15, 0.45) if k % 2 else g.uniform(0.55, 0.9))
    a.ucx_box((0, 0.2, 0.2), (1.5, 0.42, 0.40))


def _basket(a, x, y, r, h, key, tone=0.5):
    """A round basket of split bamboo with a rolled rim."""
    m, n = 26, 7
    t, s = np.linspace(0, 2 * math.pi, m, endpoint=False), np.linspace(0, 1, n)
    weave = 0.004 * np.where((np.arange(n)[:, None] + np.arange(m)[None]) % 2, 1, -1)
    R = (r * (0.80 + 0.20 * s))[:, None] + weave
    P = np.stack([x + R * np.cos(t)[None], y + R * np.sin(t)[None], np.broadcast_to((h * s)[:, None], R.shape)], -1)
    uv = np.stack(np.broadcast_arrays((h * s)[:, None], np.arange(m + 1)[None] / m * 6.28 * r), -1) / 0.9
    a.loft(P, quad_uv(uv), "TownBamboo", caps=(False, False), tone=tone)
    I = P[::-1] * 1.0
    I[..., 0], I[..., 1] = x + (I[..., 0] - x) * 0.95, y + (I[..., 1] - y) * 0.95
    a.loft(I, quad_uv(uv), "TownBamboo", caps=(False, False), tone=tone - 0.2)
    q = np.linspace(0, ROUND, 21)
    tube(a, np.stack([x + r * 0.985 * np.cos(q), y + r * 0.985 * np.sin(q), h + 0.004 * np.sin(9 * q)], -1), 0.013, "TownBamboo", (key, "rim"), 6, caps=(False, False), tone=tone + 0.1)


def goods_food(a):
    """What came in from the fields this morning: radishes, taro, persimmons in baskets, dried fish on a pole, straw sandals. 1.7 m along X."""
    crisp(a, 40)
    g = rng(a.name)
    _basket(a, -0.58, 0.0, 0.25, 0.20, "b1")
    _basket(a, -0.02, 0.05, 0.23, 0.22, "b2", 0.6)
    _basket(a, 0.52, -0.02, 0.26, 0.17, "b3", 0.45)
    for x, y, r, z in ((-0.58, 0.0, 0.22, 0.13), (-0.02, 0.05, 0.20, 0.15), (0.52, -0.02, 0.23, 0.10)):              # leaves below the goods
        t = np.linspace(0, 2 * math.pi, 14, endpoint=False)
        ring = np.stack([x + r * np.cos(t), y + r * np.sin(t), 0 * t + z], -1)
        a.add(ring, [tuple(range(14))], ring[:, :2] / 0.91, "ThatchCut", tone=0.25)
    for k in range(9):                                           # radishes, thinner than those of today
        y, x = -0.17 + 0.042 * k + g.uniform(-.01, .01), -0.58
        z = 0.165 + 0.035 * (k % 3) + 0.01 * g.random()
        tilt = g.uniform(-.12, .12)
        p = np.array([x - 0.16, y + tilt * 0.1, z])
        tube(a, [p, p + [0.06, 0, 0.004], p + [0.18, tilt * 0.1, 0.008], p + [0.27, tilt * 0.2, 0.004], p + [0.36, tilt * 0.3, -0.01]], [0.018, 0.026, 0.025, 0.014, 0.003], "TownCloth", ("radish", k), 8, tone=g.uniform(0.75, 0.95))
        n = 7
        blades(a, np.repeat(p[None], n, 0) - [0.0, 0, 0], np.stack([g.uniform(-1, -.6, n), g.normal(0, .35, n), g.uniform(-.1, .6, n)], -1), g.uniform(0.12, 0.22, n), 0.028, "LeafBamboo", ("greens", k), 0.5, 2, tone=g.uniform(0.3, 0.7, n))
    for k in range(22):
        t, r = k * 2.4, 0.165 * math.sqrt((k % 15 + 0.5) / 15)
        z = 0.185 + (0.050 if k >= 15 else 0.0) - 0.15 * r
        rock(a, (-0.02 + r * math.cos(t) * (0.6 if k >= 15 else 1), 0.05 + r * math.sin(t) * (0.6 if k >= 15 else 1), z), (0.072, 0.066, 0.058), "TownClayOld", ("taro", k), (3, 2, 2), cuts=3, rough=0.10, tone=g.uniform(0.2, 0.5))
    for k in range(24):
        t, r = k * 2.4, 0.195 * math.sqrt((k % 17 + 0.5) / 17)
        z = 0.140 + (0.046 if k >= 17 else 0.0) - 0.12 * r
        rock(a, (0.52 + r * math.cos(t) * (0.6 if k >= 17 else 1), -0.02 + r * math.sin(t) * (0.6 if k >= 17 else 1), z), (0.066, 0.066, 0.050), "RoomPersimmon", ("persimmon", k), (3, 2, 2), cuts=0, rough=0.02, tone=g.uniform(0.05, 0.35))
    for s in (-1, 1):                                            # a rack behind them
        log(a, (s * 0.80, 0.36, 0.0), (s * 0.79, 0.34, 1.22), 0.022, 0.017, "TownWood", ("rack", s), sides=(7, 5, 4), seg=0.3, bow=0.01, tone=0.5)
        log(a, (s * 0.80, 0.62, 0.0), (s * 0.79, 0.35, 0.98), 0.018, 0.015, "TownWood", ("prop", s), sides=(7, 5, 4), seg=0.3, bow=0.01, tone=0.45)
    rod(a, -0.92, 0.92, "rackbar", 0.015, 1.20, 0.34)
    for k in range(8):                                           # split and dried, tied in pairs by their tails
        x = -0.72 + 0.115 * k + g.uniform(-.012, .012)
        l, w = g.uniform(0.25, 0.31), 0.040
        v = np.array([0.0, 0.07, 0.14, 0.30, 0.50, 0.68, 0.76, 0.86, 0.95, 1.0])            # tail fin, tail, body, gills, head
        half = w * np.array([0.72, 0.42, 0.22, 0.60, 1.0, 1.05, 0.80, 0.86, 0.55, 0.20])
        bend = g.uniform(-.02, .02)
        P = np.stack([np.stack([x + s * half, 0.325 + bend * v ** 2 + 0.010 * abs(s) * np.sin(math.pi * v), 1.185 - l * v], -1) for s in (-1, 0, 1)])
        shade = np.array([0.30, 0.35, 0.45, 0.62, 0.72, 0.60, 0.20, 0.42, 0.35, 0.25])
        shade = np.stack([shade, shade * 0.45, shade])
        ribbon(a, P, "TownWood", shade, flip=True)
        ribbon(a, P + np.array([0, 0.016, 0]) * np.array([0, 1, 0])[:, None, None], "TownWood", 0.35)
        a.add(np.array([[x, 0.34 + 0.0175 * math.cos(q), 1.20 + 0.0175 * math.sin(q)] for q in np.linspace(0, 6.28, 7)] + [[x + 0.006, 0.34 + 0.0175 * math.cos(q), 1.20 + 0.0175 * math.sin(q)] for q in np.linspace(0, 6.28, 7)]), [(i, i + 1, i + 8, i + 7)[::-1] for i in range(6)], np.zeros((24, 2)), "Rope", tone=0.5)
    for k, x in enumerate((0.34, 0.50, 0.66)):
        for q in range(2):
            start = len(a.V)
            sandal(a, ("sandal", k, q), 0.23, g.uniform(-.1, .1))
            moved(a, start, turned(0, 0, math.pi / 2 - 0.12), (x + 0.012 * q, 0.312 - 0.022 * q, 1.02 - 0.02 * q))
        rope(a, [(x, 0.322, 1.215), (x, 0.316, 1.13)], 0.004, ("string", k), smooth=False)
    soil(a, 0.10, 0.4)
    a.ucx_box((0, 0.37, 0.61), (1.72, 0.12, 1.22))               # the rack; its props and the baskets do not stop anybody
    for s in (-1, 1):
        a.ucx_beam((s * 0.80, 0.62, 0.0), (s * 0.79, 0.37, 0.95), 0.03, 6)


def sandal(a, key, size, turn):
    """A straw sandal of the kind that is tied on: a plaited sole, two loops on each side, one behind the heel, and the long cords that go through them. Lies along Y, toes to +Y."""
    start, g = len(a.V), rng(a.name, key, "sandal")
    u, v = np.meshgrid(np.linspace(-1, 1, 19), np.linspace(-1, 1, 6), indexing="ij")
    wide = 0.046 * np.sqrt(np.clip(1.04 - np.abs(u) ** 3.2, 0.02, 1)) * (1 + 0.10 * u)
    P = np.stack([v * wide, u * size / 2, 0.005 * np.abs(u) ** 2 + 0.0022 * np.cos(u * 9 * math.pi)], -1)
    slab(a, P[::-1], 0.013, np.stack([P[::-1, :, 0], P[::-1, :, 1]], -1) / 0.12, "Rope", tone=g.uniform(0.45, 0.9))
    q, h = np.linspace(-0.4, math.pi + 0.4, 7), size / 2
    for s in (-1, 1):
        for y in (0.10 * h, -0.42 * h):                            # loops at the sides
            tube(a, np.stack([0 * q + s * (0.043 + 0.004 * np.sin(q)), y + 0.013 * np.cos(q), 0.006 + 0.021 * np.sin(q)], -1), 0.0034, "Rope", (key, "loop", s, y), 5, uv_rope=True)
        tube(a, [(s * 0.007, 0.80 * h, 0.012), (s * 0.026, 0.45 * h, 0.030), (s * 0.044, 0.10 * h, 0.028), (s * 0.046, -0.42 * h, 0.024), (s * 0.018, -0.98 * h, 0.044), (s * 0.030, -1.35 * h, 0.034), (s * 0.022, -1.85 * h, 0.026)], 0.0030, "Rope", (key, "cord", s), 5, uv_rope=True)
    tube(a, np.stack([0.019 * np.cos(q), 0 * q - 0.95 * h, 0.008 + 0.046 * np.sin(q)], -1), 0.0038, "Rope", (key, "heel"), 5, uv_rope=True)
    moved(a, start, turned(turn), (0, 0, 0))


def stall(a):
    """A stall of the evening market: four poles, a mat of reeds against dew, a counter of boards on trestles. 2.4 m along X, front to -Y, open at the back. The counter is at 0.72 m."""
    crisp(a, 38)
    g = rng(a.name)
    for s in (-1, 1):
        for k, (y, h) in enumerate(((-0.62, 2.46), (0.72, 2.12))):
            log(a, (s * 1.12, y, -0.05), (s * 1.10, y, h + 0.10), 0.036, 0.028, "TownWood", ("pole", s, k), sides=(8, 6, 4), seg=0.35, bow=0.006, tone=g.uniform(0.4, 0.6))
            lashing(a, (s * 1.10, y, h), (0, 0, 1), 0.036, 3, 0.006, ("lash", s, k), cross=(1, 0, 0))
        hata_mesh.bamboo(a, (s * 1.06, -0.86, 2.56), (s * 1.06, 0.94, 2.09), 0.022, 0.018, ("side", s), sides=(7, 5, 4), mat="TownBamboo", bow=0.003, tone=0.6)
    for k, (y, z) in enumerate(((-0.62, 2.46), (0.72, 2.12))):
        hata_mesh.bamboo(a, (-1.28, y, z), (1.28, y, z), 0.025, 0.021, ("cross", k), sides=(8, 6, 4), mat="TownBamboo", bow=0.003, tone=0.55)
    U, V = np.meshgrid(np.linspace(-1.30, 1.30, 27), np.linspace(-0.98, 1.02, 17), indexing="ij")
    Z = 2.535 - 0.254 * (V + 0.62) + 0.012 * fbm(np.stack([U, V, 0 * U], -1), 1.6, 3, 4) - 0.028 * np.maximum(1 - (np.abs(U) / 1.06) ** 2, 0) - 0.16 * smoothstep(-0.86, -0.98, V) - 0.08 * smoothstep(1.10, 1.30, np.abs(U))
    slab(a, np.stack([U, V, Z], -1), 0.014, np.stack([U, V], -1) / 0.91, "ThatchCut", tone=np.tile(np.clip(0.5 + 0.2 * fbm(np.stack([U, V, 0 * U], -1), 1.2, 3, 7), 0, 1).reshape(-1), 2))
    for v in (-0.70, -0.25, 0.25, 0.75):
        u = np.linspace(-1.29, 1.29, 12)
        zz = 2.535 - 0.254 * (v + 0.62) - 0.028 * np.maximum(1 - (np.abs(u) / 1.06) ** 2, 0) - 0.08 * smoothstep(1.10, 1.30, np.abs(u)) + 0.012 * fbm(np.stack([u, 0 * u + v, 0 * u], -1), 1.6, 3, 4) + 0.009
        tube(a, np.stack([u, 0 * u + v, zz], -1), 0.005, "Rope", ("twine", v), 4, uv_rope=True, caps=(False, False))
    bench(a, -1.02, 1.02, -0.52, 0.10, 0.72, "counter")
    timber(a, (-0.98, -0.46, 0.60), (0.98, -0.46, 0.60), 0.022, 0.20, "TownWoodDark", "apron", bevel=0.004, seg=0.4, tone=0.5)
    soil(a, 0.25, 0.5)
    a.ucx_box((0, -0.21, 0.36), (2.06, 0.64, 0.72))
    for s in (-1, 1):
        for y in (-0.62, 0.72):
            a.ucx_beam((s * 1.12, y, 0), (s * 1.12, y, 2.2), 0.045)


def board_fence(a):
    """A fence of boards for yards and for the gaps between houses, 4 m along +X and 2.1 m high."""
    crisp(a, 38)
    g = rng(a.name)
    for k, x in enumerate((0.07, 2.0, 3.93)):
        timber(a, (x, 0.055, -0.05), (x, 0.055, 2.06), 0.12, 0.12, "TownWood", ("post", k), up=(0, -1, 0), bevel=0.012, wear=0.005, seg=0.35, tone=g.uniform(0.35, 0.6))
    for z in (0.42, 1.12, 1.82):
        timber(a, (0, 0.03, z), (4.0, 0.03, z), 0.035, 0.10, "TownWood", ("rail", z), bevel=0.006, wear=0.003, seg=0.4, tone=g.uniform(0.35, 0.6))
    x = 0.0
    k = 0
    while x < 3.98:
        w = min(g.uniform(0.17, 0.29), 4.0 - x)
        w = 4.0 - x if 4.0 - x - w < 0.10 else w
        low, high = 0.07 + g.uniform(-.02, .03), 1.98 + g.uniform(-.03, .03)
        if k in (7, 16):                                      # broken off
            high -= g.uniform(0.12, 0.38)
        timber(a, (x + w / 2, -0.002, low), (x + w / 2 + g.normal(0, .004), -0.002, high), 0.018, w - g.uniform(0.004, 0.016), "TownWoodNew" if g.random() < 0.07 else "TownWood", ("board", k), up=(1, 0, 0), bevel=0.004, wear=0.003, bow=0.002, seg=0.45, tone=g.uniform(0.25, 0.75))
        x += w
        k += 1
    for s in (-1, 1):
        off = unit(np.array([0, s * 0.35, 1.0]))
        timber(a, (0, 0.03 + s * 0.085, 2.085), (4.0, 0.03 + s * 0.085, 2.085), 0.20, 0.022, "TownWood", ("cap", s), up=off, bevel=0.004, wear=0.004, seg=0.5, tone=0.55)
    soil(a, 0.40, 0.62)
    mossy(a, 0.5)
    a.ucx_box((2.0, 0.03, 1.05), (4.0, 0.16, 2.1))


def drain(a):
    """The ditch along a street, lined with field stones; boards lie over it before the doors. 4 m along +X, its stones rise 4 cm over the street and its water stands just above it, so that it needs no hole in the ground; nothing collides."""
    crisp(a, 40)
    g = rng(a.name)
    for s in (-1, 1):
        x, k = 0.0, 0
        while x < 3.98:
            w = min(g.uniform(0.22, 0.46), 4.0 - x)
            w = 4.0 - x if 4.0 - x - w < 0.14 else w
            block(a, (x + w / 2, s * 0.215 + g.uniform(-.012, .012), -0.040 + g.uniform(-.006, .006)), (w - 0.012, g.uniform(0.15, 0.20), 0.16), "TownCobble", ("stone", s, k), 4, 0.025, 4, 0.010, flat=True, tone=g.uniform(0.25, 0.7))
            x += w
            k += 1
    P = np.array([[0, -0.15, 0.007], [4.0, -0.15, 0.007], [4.0, 0.15, 0.007], [0, 0.15, 0.007]])
    a.add(P, [(0, 1, 2, 3)], P[:, :2], "RoomStillWater", tone=0.3)
    for k in range(6):
        x = 1.15 + 0.265 * k
        timber(a, (x, -0.33 + g.uniform(-.03, .02), 0.030), (x + g.uniform(-.02, .02), 0.33 + g.uniform(-.02, .03), 0.052), 0.255, 0.030, "TownWood", ("board", k), bevel=0.006, wear=0.003, seg=0.2, tone=g.uniform(0.35, 0.7), dirt=0.34)
    for V, mask in zip(a.V, a.mask):
        mask[:, 0] = np.maximum(mask[:, 0], 0.42 * smoothstep(-0.2, 0.5, fbm(V, 2.3, 2, 3)))


WIND.update({
    "SM_RoomTownNoren_A": [5.0, -95, 0.0, 0.35], "SM_RoomTownNoren_B": [8.0, -160, 0.0, 0.45], "SM_RoomTownNoren_C": [2.5, -42, 0.0, 0.35],
    "SM_RoomTownDyeCloth_A": [16.0, -280, 0.0, 0.35], "SM_RoomTownDyeCloth_B": [18.0, -266, 0.0, 0.45], "SM_RoomTownDyeCloth_C": [14.0, -268, 0.0, 0.40],
    "SM_RoomTownLantern_A": [1.5, -48, 0.0, 0.0],
})


KIT = {
    "SM_RoomTownHouse_A": (house_lattice, "middle of the front wall on the ground, street to -Y; cell of 4 m"),
    "SM_RoomTownHouse_B": (house_shitomi, "middle of the front wall on the ground, street to -Y; cell of 6 m"),
    "SM_RoomTownHouse_C": (house_gabled, "middle of the front wall on the ground, street to -Y; cell of 4 m"),
    "SM_RoomTownRoof_A": (roof_along(2), "as SM_RoomTownHouse_A"),
    "SM_RoomTownRoof_B": (roof_along(3), "as SM_RoomTownHouse_B"),
    "SM_RoomTownRoof_C": (roof_gabled, "as SM_RoomTownHouse_C"),
    "SM_RoomTownShutter_A": (shutters, "middle of a bay on the ground, on the line of the front wall, outside to -Y"),
    "SM_RoomTownWall_A": (plaster_straight((0, 1), (2, ~0)), "left end on the ground, on the axis of the wall, along +X for 4 m; mix A, E and F"),
    "SM_RoomTownWall_B": (plaster_old, "as A, 2 m long"),
    "SM_RoomTownWall_C": (plaster_corner, "the corner on the ground, on the axis of both walls, 2 m along +X and 2 m along +Y"),
    "SM_RoomTownWall_D": (plaster_end, "where the wall ends, 0.4 m along +X; turn it by 180 for the left end of a wall"),
    "SM_RoomTownWall_E": (plaster_straight((2, ~0), (~1, 0)), "as A"),
    "SM_RoomTownWall_F": (plaster_straight((~1, ~2), (0, 2)), "as A"),
    "SM_RoomTownMudWall_A": (mud_straight((1, 0), (~0, 2)), "left end on the ground, on the axis of the wall, along +X for 4 m; mix A, D and E"),
    "SM_RoomTownMudWall_B": (mud_old, "as A, 2 m long"),
    "SM_RoomTownMudWall_C": (mud_corner, "the corner on the ground, on the axis of both walls, 2 m along +X and 2 m along +Y"),
    "SM_RoomTownMudWall_D": (mud_straight((~2, 0), (0, ~1)), "as A"),
    "SM_RoomTownMudWall_E": (mud_straight((0, ~1), (2, 0)), "as A"),
    "SM_RoomTownMudGate_A": (mud_gate, "middle of the threshold on the ground, outside to -Y; the wall goes on at 2 m on both sides"),
    "SM_RoomTownGateLeaf_B": (heavy_leaf, "hinge on the ground, along +X for 1.5 m, outside to -Y"),
    "SM_RoomTownGateLeaf_C": (mirrored(heavy_leaf), "as B for the right side: hinge on the ground, along -X for 1.5 m, outside to -Y"),
    "SM_RoomTownStore_A": (store_tiled, "middle of the front wall on the ground, door to -Y; cell of 6 m"),
    "SM_RoomTownStore_B": (store_boarded, "middle of the front wall on the ground, door to -Y; cell of 4 m"),
    "SM_RoomTownKido_A": (street_gate, "middle of the threshold on the ground, outside to -Y; 6 m wide with its fences"),
    "SM_RoomTownGateLeaf_A": (bar_leaf, "hinge on the ground, along +X for 1.5 m, outside to -Y"),
    "SM_RoomTownBridge_A": (bridge, "middle of the deck surface, along X for 4 m"),
    "SM_RoomTownBridge_B": (bridge_end, "end of the deck on the bank, the bridge lies to -X for 2 m; the ground has to be level up to X = 0. Fighters also stand on 1.1 m of hull beyond it, but the walk of validate_rooms.py --engine sees only what is visible"),
    "SM_RoomTownSteps_A": (steps, "middle of the lowest edge on the ground, up along +Y by 0.8 m over 2 m"),
    "SM_RoomTownTower_A": (gate_tower, "middle of the threshold on the ground, outside to -Y"),
    "SM_RoomTownKeep_A": (far_keep, "middle of the keep at the foot of its stones, front to -Y; for 80 m and more"),
    "SM_RoomTownNoren_A": (noren(1.68, 0.90, 4, "TownIndigo", "a", ((0.60, 0.655), (0.70, 0.73)), "TownCloth"), "middle of the pole, hanging to -Z by 0.95 m; for an opening of one bay"),
    "SM_RoomTownNoren_B": (noren(1.70, 1.56, 5, "TownCloth", "b", ((1.30, 9.0),), "TownIndigoMid", fold=0.022), "middle of the pole, hanging to -Z by 1.6 m; keeps sun and looks out"),
    "SM_RoomTownNoren_C": (noren(3.64, 0.38, 9, "TownPersimmon", "c", fold=0.012), "middle of the pole, hanging to -Z by 0.42 m; runs along the eaves over two bays. Not over ground where one fights: it is too low to fade before the camera"),
    "SM_RoomTownDyePoles_A": (dye_poles, "middle between the poles on the ground, bar along X at 3.35 m"),
    "SM_RoomTownDyeCloth_A": (dye_cloth("deep"), "middle of the bar, hanging to -Z by 2.8 m"),
    "SM_RoomTownDyeCloth_B": (dye_cloth("pale"), "middle of the bar, hanging to -Z by 2.8 m"),
    "SM_RoomTownDyeCloth_C": (dye_cloth("sewn"), "middle of the bar, hanging to -Z by 2.7 m"),
    "SM_RoomTownLantern_A": (lantern_hung, "hook, hanging to -Z; light 0.32 m below, its source no larger than 0.06 m or it shines on the paper from outside. Not over ground where one fights: it is too low to fade before the camera"),
    "SM_RoomTownLantern_B": (lantern_pole, "foot on the ground, the lantern to +X; light at (0.33, 0, 1.82), its source no larger than 0.08 m"),
    "SM_RoomTownFireBasket_A": (fire_basket, "centre on the ground; fire at 1.35 m"),
    "SM_RoomTownVats_A": (vats, "centre on the ground"),
    "SM_RoomTownBales_A": (bale_row, "middle on the ground, the row along X"),
    "SM_RoomTownBales_B": (bale_pile, "middle on the ground, 2 m along X; 1.65 m high, to hide behind"),
    "SM_RoomTownCart_A": (loaded_cart, "under the axle on the ground, shafts to +X"),
    "SM_RoomTownTub_A": (fire_tub, "centre on the ground, pail to -Y"),
    "SM_RoomTownWell_A": (well, "centre on the ground, beam along X"),
    "SM_RoomTownGoods_A": (goods_cloth, "middle on the floor or the bench, front to -Y"),
    "SM_RoomTownGoods_B": (goods_pots, "middle on the ground, front to -Y"),
    "SM_RoomTownGoods_C": (goods_food, "middle on the ground, front to -Y"),
    "SM_RoomTownStall_A": (stall, "middle on the ground, front to -Y"),
    "SM_RoomTownFence_A": (board_fence, "left end on the ground, along +X for 4 m, front to -Y"),
    "SM_RoomTownDrain_A": (drain, "left end at the level of the street, along +X for 4 m"),
}
FAR = ("SM_RoomTownKeep_A",)
MEASURES, CELLS, BARE = {}, {}, []
HOLLOW = {"House_B": "an open shop", "House_C": "an open shop", "Store_A": "the niche of its door", "Store_B": "the niche of its door", "Stall_A": "nobody creeps under the counter",
          "Goods_C": "nobody walks through the rack", "Vats_A": "nobody walks over the dye", "FireBasket_A": "nobody steps between its legs"}          # where a hull may stand before what one sees, and why

# For SourceArt/rooms/shared.json, camera: what must not push the camera forward because it is thin or open below, and what turns into a sieve near it.
SLENDER += ["SM_RoomTown" + n for n in ("Roof_A", "Roof_B", "Roof_C", "Kido_A", "Tower_A", "MudGate_A", "Well_A", "Stall_A", "DyePoles_A", "Lantern_B", "FireBasket_A", "Bridge_A", "Bridge_B", "GateLeaf_A")]
FADES += ["SM_RoomTown" + n for n in ("House_A", "House_B", "House_C", "Store_A", "Store_B", "Wall_A", "Wall_B", "Wall_C", "Wall_D", "Wall_E", "Wall_F", "MudWall_A", "MudWall_B", "MudWall_C", "MudWall_D", "MudWall_E", "Fence_A", "Cart_A", "Bales_B", "Tub_A", "GateLeaf_B", "GateLeaf_C", "Shutter_A", "Noren_A", "Noren_B", "Noren_C", "DyeCloth_A", "DyeCloth_B", "DyeCloth_C", "Lantern_A", "Goods_C")]

# name: least and most in metres, along an axis or for the highest point. What the rooms rely on (DESIGN.md 5.8).
MEASURES.update({
    **{"SM_RoomTown" + n: [("x", 4.0, 4.05), ("top", 2.40, 2.65)] for n in ("Wall_A", "Wall_E", "Wall_F")}, "SM_RoomTownWall_B": [("x", 2.0, 2.05), ("top", 2.40, 2.65)], "SM_RoomTownWall_C": [("top", 2.40, 2.65)], "SM_RoomTownWall_D": [("top", 2.40, 2.65)],
    **{"SM_RoomTown" + n: [("x", 4.0, 4.08), ("top", 2.40, 2.65)] for n in ("MudWall_A", "MudWall_D", "MudWall_E")}, "SM_RoomTownMudWall_B": [("x", 2.0, 2.08), ("top", 2.40, 2.65)], "SM_RoomTownMudWall_C": [("top", 2.40, 2.65)],
    "SM_RoomTownFence_A": [("x", 4.0, 4.02), ("top", 2.05, 2.25)], "SM_RoomTownKido_A": [("top", 3.3, 3.7)], "SM_RoomTownGateLeaf_A": [("x", 1.45, 1.56)], "SM_RoomTownGateLeaf_B": [("x", 1.45, 1.50)], "SM_RoomTownGateLeaf_C": [("x", 1.45, 1.50)],
    "SM_RoomTownCart_A": [("top", 1.65, 1.75)], "SM_RoomTownBales_B": [("top", 1.62, 1.75)], "SM_RoomTownBridge_A": [("x", 3.99, 4.02), ("top", 0.80, 0.95)], "SM_RoomTownBridge_B": [("top", 1.2, 1.4)], "SM_RoomTownSteps_A": [("top", 0.90, 1.05)],
    "SM_RoomTownDyePoles_A": [("top", 3.4, 3.6)], "SM_RoomTownStall_A": [("top", 2.4, 2.7)], "SM_RoomTownBales_A": [("top", 0.70, 0.85)], "SM_RoomTownVats_A": [("top", 0.4, 1.3)], "SM_RoomTownTower_A": [("top", 7.8, 8.6)],
})
CELLS.update({"SM_RoomTownRoof_A": [("x", -2.10, 2.10)], "SM_RoomTownRoof_B": [("x", -3.10, 3.10)], "SM_RoomTownRoof_C": [("x", -2.12, 2.12)], "SM_RoomTownStore_A": [("x", -3.10, 3.10)], "SM_RoomTownStore_B": [("x", -2.12, 2.12)],
              **{"SM_RoomTown" + n: [("x", -0.05, 4.05)] for n in ("Wall_A", "Wall_E", "Wall_F", "MudWall_A", "MudWall_D", "MudWall_E")}, "SM_RoomTownFence_A": [("x", -0.01, 4.01)]})
BARE += ["SM_RoomTownKeep_A", "SM_RoomTownDrain_A", "SM_RoomTownShutter_A"]          # nothing to walk into, or part of a house that already collides


# Files -------------------------------------------------------------------------------------------------------------------
def paper(folder):
    """The paper of the windows: sheets that overlap by a finger, mended corners, damp and lamp smoke. Its roughness carries the
    light of a lamp behind it, because the engine lets a surface glow with roughness squared: brightest low in the middle, dark where two sheets lie on each other."""
    side = 512
    x, y = np.meshgrid((np.arange(side) + 0.5) / side, (np.arange(side) + 0.5) / side)            # row 0 is the lower edge, as Blender stores it
    P = np.stack([x, y, 0 * x], -1)
    fibre = 0.5 * noise(P * [60, 14, 1], 1.0, 3) + 0.5 * noise(P * [17, 70, 1], 1.0, 4)
    cloud = fbm(P, 3.0, 4, 6)
    seam = np.zeros_like(x)
    for k in range(1, 4):                                       # seams run a little crooked
        seam = np.maximum(seam, smoothstep(0.0105, 0.0085, np.abs(y - k / 4 - 0.006 * noise(P * [3, 0, 1] + k, 1.0, 5))))
    for k in range(4):
        row = (y * 4 >= k) & (y * 4 < k + 1)
        for q in (0.31, 0.66):
            seam = np.where(row, np.maximum(seam, smoothstep(0.0085, 0.0065, np.abs(x - q - 0.05 * (k % 2) - 0.004 * noise(P * [0, 6, 1] + k, 1.0, 8)))), seam)
    mend = np.zeros_like(x)
    for cx, cy, w, h, turn in ((0.22, 0.17, 0.040, 0.030, 0.3), (0.57, 0.08, 0.028, 0.036, -0.2), (0.83, 0.39, 0.030, 0.024, 0.5), (0.41, 0.63, 0.022, 0.026, 0.1)):
        u, v = (x - cx) * math.cos(turn) + (y - cy) * math.sin(turn), (y - cy) * math.cos(turn) - (x - cx) * math.sin(turn)
        mend = np.maximum(mend, smoothstep(1.06, 0.98, np.maximum(np.abs(u) / w, np.abs(v) / h)))
    damp = smoothstep(0.24, 0.0, y + 0.10 * cloud) * 0.5 + smoothstep(0.25, 0.75, cloud) * 0.35
    value = 0.80 + 0.035 * fibre + 0.05 * cloud - 0.10 * damp + 0.035 * seam + 0.05 * mend
    colour = np.stack([value, value * (0.955 - 0.05 * damp), value * (0.855 - 0.13 * damp)], -1)
    lamp = 0.24 + 0.76 * np.exp(-(((x - 0.44) / 0.40) ** 2 + ((y - 0.30) / 0.52) ** 2) ** 0.85)
    glow = lamp * (1 - 0.36 * seam) * (1 - 0.42 * mend) * (1 + 0.07 * fibre + 0.10 * cloud) * (1 - 0.18 * damp)
    rough = np.sqrt(np.clip(glow, 0.0, 1.0))
    write(folder / "T_TownPaper_D.jpg", colour, 88)
    write(folder / "T_TownPaper_ORM.jpg", np.stack([1.0 - 0.10 * seam, rough, 0 * x], -1), 90)


def field(size, seed, low, high, power):
    """Noise without a seam from random waves, low to high of them on one side of the picture."""
    f = np.fft.fftfreq(size, 1 / size)
    r = np.hypot(*np.meshgrid(f, f, indexing="ij"))
    waves = np.where((r >= low) & (r <= high), np.maximum(r, 1) ** -power, 0) * np.exp(2j * math.pi * np.random.default_rng(seed).random((size, size)))
    out = np.real(np.fft.ifft2(waves))
    return out / out.std()


def photo(name, side):
    """A photographed surface as (side, side, 3) in the numbers of the file, row 0 below, averaged down."""
    import bpy
    image = bpy.data.images.load(str(ROOT / "SourceArt" / name))
    image.colorspace_settings.name = "Non-Color"
    full = image.size[0]
    values = np.empty(full * full * 4, np.float32)
    image.pixels.foreach_get(values)
    bpy.data.images.remove(image)
    k = full // side
    return values.reshape(side, k, side, k, 4)[..., :3].mean((1, 3)).astype(float)


def shifted(v, dz, dx=0):
    """The picture moved: round and round to the sides, its upper and lower edge repeated."""
    return np.roll(v[np.clip(np.arange(len(v)) - dz, 0, len(v) - 1)], dx, 1)


def blur(v, r):
    return sum(shifted(v, i, j) for i in (-r, 0, r) for j in (-r, 0, r)) / 9


COAT = (0.004, 0.010, 0.019, 0.105)          # share of the plaster that has come off in each square of the sheet


def coat_sheet(folder):
    """White plaster in four squares of 2 m with everything that weather did to it: rain streaks from under the eaves, mud thrown up by rain, shells that came off down to the
    clay with straw. A pattern in the vertex colours was not possible: Nanite does not keep it and makes torn paper of it. All four squares have the same left and right edge, so
    that each fits beside each and no joint of the walls shows; white_wall() picks among them. Made from CC0 photographs that the project has already."""
    n, metre = 1024, 512.0
    linear, coded = lambda c: np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4), lambda c: np.where(c <= 0.0031308, c * 12.92, 1.055 * np.maximum(c, 1e-6) ** (1 / 2.4) - 0.055)
    z, x = (v / metre for v in np.meshgrid(np.arange(n) + 0.5, np.arange(n) + 0.5, indexing="ij"))
    edge = np.minimum(x, 2 - x)
    white, bump, packed = (photo("textures/T_PlasterAged_%s.jpg" % k, n) for k in ("D", "N", "ORM"))
    straw, straw_bump = photo("textures/T_MudWall_D.jpg", n), photo("textures/T_MudWall_N.jpg", n)
    sand, soil = photo("rooms/textures/T_LimeGravel_D.jpg", n), photo("textures/T_MudWet_D.jpg", n)
    green = smoothstep(0.012, 0.055, white[..., 1] - white[..., [0, 2]].mean(-1))[..., None]          # little of the moss of that photograph: it would show where the pattern repeats
    grey = white.mean(-1, keepdims=True)
    white = linear(white + (np.maximum(grey, np.median(grey)) * [1.012, 1.0, 0.955] - white) * 0.80 * green)
    white = np.median(white, (0, 1)) + (white - np.median(white, (0, 1))) * 0.85
    straw, sand = linear(straw), linear(sand)
    soil = linear(soil).mean(-1)
    soil = np.clip(soil / soil.mean(), 0.45, 1.9)[..., None] ** 0.55
    bump, straw_bump = bump * 2 - 1, straw_bump * 2 - 1
    sheets = [np.zeros((2 * n, 2 * n, 3)) for _ in range(3)]
    for k, lost in enumerate(COAT):
        g = np.random.default_rng(700 + k)
        own = smoothstep(0.03, 0.30, edge)

        def F(seed, low, high, power, own=own):          # the same for all squares at the edge, its own inside
            return (field(n, seed, low, high, power) * (1 - own) + field(n, seed + 1000 * (k + 1), low, high, power) * own) / np.sqrt(own ** 2 + (1 - own) ** 2)

        def picked(picture, turn=False):          # the photograph, inside taken from two other places
            base = np.roll(picture, (0, int(0.56 * n)), (0, 1))
            for dz, dx, share in places:
                other = np.roll(picture, (dz, dx), (0, 1))
                base = base + (other - base) * share[..., None]
            return base
        some = own * smoothstep(-0.25, 0.25, field(n, 40 + k, 1, 24, 1.5))
        places = [(*g.integers(0, n, 2), smoothstep(0.35, 0.60, own + 0.10 * field(n, 60 + k, 2, 40, 1.3))), (*g.integers(0, n, 2), some)]
        C, B, O = picked(white) * 1.20, picked(bump) * [0.6, 0.6, 1.0], picked(packed)
        C = C * (1 + 0.035 * F(1, 1, 6, 1.0))[..., None]
        # Rain that ran down from the roof: thin lines that wander and fade.
        line, reach = F(2, 3, 110, 0.75)[0], 0.20 + 1.15 * np.clip(0.36 + 0.28 * F(3, 1, 14, 0.7)[1], 0, 1)
        way = (np.arange(n) + 0.9 * np.cumsum(field(n, 80 + k, 4, 60, 1.0), 0)[::-1] * 0.10 * own).astype(int) % n
        ran = np.clip(line[way] * 0.55 + 0.22 * F(4, 3, 90, 0.8) - 0.42, 0, 1.2) * smoothstep(1.0, 0.0, (2 - z) / reach[way])
        C = C * (1 - ran[..., None] * [0.27, 0.29, 0.36])
        damp = smoothstep(0.85, 0.02, z + 0.10 * F(5, 1, 30, 1.2))
        C = C * (1 - damp[..., None] * [0.24, 0.28, 0.42])
        # Mud from the ground.
        fine, mid = F(6, 40, 420, 0.6), F(7, 3, 60, 1.2)
        up = (z - 0.10) / (0.25 + 0.045 * F(8, 1, 8, 0.8)[0]) + 0.13 * mid          # 0 at the ground, 1 where it ends
        mud = smoothstep(1.30, -0.15, up)
        mud = smoothstep(0.66 - 0.50 * mud, 1.10 - 0.50 * mud, 0.5 + 0.20 * fine + 0.12 * mid) * (0.30 + 0.70 * mud) + 0.25 * mud
        drops = np.zeros((n, n))
        for _ in range(1300):
            h = 0.12 + 0.80 * g.random() ** 2.8
            r = (0.0010 + 0.0046 * g.random() ** 3) * (1.25 - 0.8 * h)
            c, tall = g.uniform(0.12, 1.88), g.uniform(1.0, 2.6)
            i, j, w = int(h * metre), int(c * metre), int(r * metre * 2.4) + 2
            i0, i1, j0, j1 = max(i - w, 0), min(i + w, n), max(j - w, 0), min(j + w, n)
            q = np.hypot((x[i0:i1, j0:j1] - c), (z[i0:i1, j0:j1] - h) / tall) / r
            drops[i0:i1, j0:j1] = np.maximum(drops[i0:i1, j0:j1], smoothstep(1.30, 0.60, q + 0.18 * fine[i0:i1, j0:j1]) * g.uniform(0.25, 0.75))
        mud = np.maximum(mud, drops)[..., None]
        # Shells that came off, never across an edge of the square.
        f = F(9, 1, 14, 1.2) + 0.12 * F(12, 14, 200, 1.1) + 1.5 * smoothstep(0.95, 0.05, z) - (0.8 if k < 3 else 0.2) * smoothstep(0.7, 1.5, z) - 5 * smoothstep(0.34, 0.12, edge)
        level = np.quantile(f, 1 - lost)
        slope = np.hypot(*np.gradient(f)) + 0.006
        off = np.clip(0.5 + (f - level) / (slope * 2.5), 0, 1)
        deep = np.clip(0.5 + (f - level - 0.40 - 0.05 * fine) / (slope * 3.5), 0, 1)
        soft = blur(off, 1)
        crack = smoothstep(0.030, 0.008, np.abs(F(10, 2, 150, 2.0))) * smoothstep(0.8, 1.5, F(11, 1, 10, 1.0) + 1.2 * (blur(blur(off, 24), 12) > 0.02)) * own * (1 - off)
        lip, shade = np.clip(blur(off, 3) * 2, 0, 1) * (1 - off), off * (1 - np.minimum(shifted(off, -7), blur(off, 5)))
        under = np.roll(sand, g.integers(0, n, 2), (0, 1)) * [0.60, 0.575, 0.55]
        clay = np.roll(straw, g.integers(0, n, 2), (0, 1)) * [0.98, 1.12, 1.35]
        C = C * (1 + 0.10 * lip[..., None]) * (1 - 0.45 * crack[..., None])
        C = C + (under + (clay - under) * deep[..., None] - C) * off[..., None]
        C = C * (1 - 0.42 * shade[..., None])
        C = C + (np.array([0.290, 0.224, 0.160]) * np.roll(soil, g.integers(0, n, 2), (0, 1)) - C) * mud * 0.82
        H = -0.0035 * soft - 0.0045 * blur(deep, 1) - 0.0012 * crack + 0.0007 * mud[..., 0]
        B = B * (1 - 0.7 * off[..., None] * [1, 1, 0]) + np.roll(straw_bump, 0) * [0.6, 0.6, 0] * (off * (0.35 + 0.65 * deep))[..., None]
        dz, dx = np.gradient(H, 1 / metre)
        B = np.stack([B[..., 0] / np.maximum(B[..., 2], 0.2) - dx, B[..., 1] / np.maximum(B[..., 2], 0.2) + dz, 1 + 0 * x], -1)          # G points down, as DirectX has it
        B = B / np.linalg.norm(B, axis=-1, keepdims=True)
        rough = O[..., 1] + (0.95 - O[..., 1]) * np.maximum(off, mud[..., 0] * 0.8)
        O = np.stack([np.clip(O[..., 0] * (1 - 0.40 * shade - 0.25 * crack), 0, 1), rough, 0 * x], -1)
        at = (slice(k // 2 * n, k // 2 * n + n), slice(k % 2 * n, k % 2 * n + n))
        for sheet, values in zip(sheets, (coded(np.clip(C, 0, 1)), B * 0.5 + 0.5, O)):
            sheet[at] = values
    half = lambda v: v.reshape(n, 2, n, 2, 3).mean((1, 3))
    write(folder / "T_TownCoat_D.jpg", sheets[0], 84)
    write(folder / "T_TownCoat_N.jpg", sheets[1], 80)
    write(folder / "T_TownCoat_ORM.jpg", half(sheets[2]), 82)


def write(path, values, quality):
    import bpy
    side = len(values)
    out = np.ones((side, side, 4), np.float32)
    out[..., :3] = np.clip(values, 0, 1)
    image = bpy.data.images.new("out", side, side)
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(out.ravel())
    image.filepath_raw, image.file_format = str(path), "JPEG"
    image.save(quality=quality)
    bpy.data.images.remove(image)


def check_measures(manifest):
    bad = ["%s is missing" % name for name in KIT if name not in manifest]
    for name, tests in MEASURES.items():
        entry = manifest.get(name)
        for axis, least, most in tests if entry else ():
            low, size = entry["min_m"], entry["size_m"]
            value = low[2] + size[2] if axis == "top" else size["xyz".index(axis)]
            if not least <= value <= most:
                bad.append("%s: %s is %.3f m, not %.2f to %.2f" % (name, axis, value, least, most))
        for axis, least, most in CELLS.get(name, ()) if entry else ():
            low, size = entry["min_m"]["xyz".index(axis)], entry["size_m"]["xyz".index(axis)]
            if low < least or low + size > most:
                bad.append("%s leaves its cell along %s: %.3f to %.3f m, not %.2f to %.2f" % (name, axis, low, low + size, least, most))
    for name in list(WIND) + BARE:
        if manifest.get(name, {}).get("collision_hulls"):
            bad.append("%s must not collide" % name)
    for name, (sway, height, *_) in WIND.items():
        entry = manifest.get(name)
        if entry and not (entry["min_m"][2] + entry["size_m"][2] < 0.08 and abs(entry["min_m"][2] * 100 - height) < 12):
            bad.append("%s hangs from %.2f to %.2f m, its wind is made for %.2f" % (name, entry["min_m"][2] + entry["size_m"][2], entry["min_m"][2], height / 100))
    size = sum(f.stat().st_size for f in list(FBX.glob("SM_RoomTown*.fbx")) + list(TEXTURES.glob("T_Town*"))) / 1e6
    print("town kit: %d meshes, %d triangles, %.1f MB" % (len(manifest), sum(e["triangles"][0] for e in manifest.values()), size))
    if size > 20.0:
        bad.append("%.1f MB, the kit may take 20" % size)
    return bad


def shared():
    """The lines that shared.json needs for this kit, for "wind" and for "fades" and "slender" of "camera"."""
    print('"wind":\n  ' + ",\n  ".join("%s: %s" % (json.dumps(name), json.dumps(values)) for name, values in WIND.items()))
    print('"fades":\n  ' + json.dumps(FADES) + '\n"slender":\n  ' + json.dumps(SLENDER))


def run_into(name):
    """Rays at the heights of a knee, a hip and a shoulder from all four sides to the mesh that seen_from_behind() has just loaded: how often a hull stops them where nothing that one
    sees is nearer than a hand, and where."""
    import bmesh
    import bpy
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    hulls, seen = [], None
    for thing in bpy.data.objects:
        if thing.type != "MESH":
            continue
        V = [thing.matrix_world @ v.co for v in thing.data.vertices]
        if thing.name.startswith("UCX_"):
            solid = bmesh.new()
            for v in V:
                solid.verts.new(v)
            bmesh.ops.convex_hull(solid, input=solid.verts)
            hulls.append(BVHTree.FromBMesh(solid))
        else:
            thing.data.calc_loop_triangles()
            seen, P = BVHTree.FromPolygons(V, [tuple(t.vertices) for t in thing.data.loop_triangles]), np.array(V)
    found = []
    for z in (0.5, 1.0, 1.5) if hulls else ():
        for axis in (0, 1):
            for way in (1, -1):
                for c in np.arange(P[:, 1 - axis].min() - 0.5, P[:, 1 - axis].max() + 0.5, 0.05):
                    start, ahead = Vector((0, 0, z)), Vector((0, 0, 0))
                    start[1 - axis], start[axis], ahead[axis] = c, (P[:, axis].min() - 2 if way > 0 else P[:, axis].max() + 2), way
                    stop = min((hit[3] for hit in (h.ray_cast(start, ahead) for h in hulls) if hit[0]), default=None)
                    if stop is not None and seen.find_nearest(start + ahead * stop)[3] > 0.12:
                        found.append(tuple(round(v, 1) for v in start + ahead * stop))
    return found


def two_sided():
    """Materials whose back faces the engine draws."""
    art = json.loads((ROOT / "SourceArt" / "materials.json").read_text(encoding="utf-8"))["materials"]
    own = dict(json.loads((ROOMS / "shared.json").read_text(encoding="utf-8"))["materials"])
    for path in sorted((ROOMS / "kits").glob("*.materials.json")):
        own.update(json.loads(path.read_text(encoding="utf-8")))
    own.update(MATERIALS)

    def ask(name, table):
        entry = table.get(name) or art.get(name, {})
        if "two_sided" in entry or "from" not in entry:
            return entry.get("two_sided", False)
        return ask(entry["from"], {} if entry["from"] == name else table)
    return {name for name in {**art, **own} if ask(name, own)}


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    wanted, check = [v for v in arguments if not v.startswith("--")], "--check" in arguments
    if "--shared" in arguments:
        return shared()
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8")) if MANIFEST.exists() else {}
    if not check:
        FBX.mkdir(parents=True, exist_ok=True)
        if not wanted or not (TEXTURES / "T_TownPaper_D.jpg").exists():
            paper(TEXTURES)
        if not wanted or not (TEXTURES / "T_TownCoat_D.jpg").exists():
            coat_sheet(TEXTURES)
        for name, (function, pivot) in KIT.items():
            if wanted and not any(w in name for w in wanted):
                continue
            start, made = time.time(), []
            facts = hata_mesh.export_asset(name, lambda a: (function(a), made.append(a)), FBX, levels=1)
            posts = []
            for points in made[0].ucx:            # as in build_room_kit.py: what stops an arrow in a mesh that is open in the middle
                low, high = points.min(0), points.max(0)
                if low[2] < 0.35 and high[2] > 1.0 and max(high[:2] - low[:2]) < 0.8:
                    posts.append([round(float(v), 3) for v in (*((low + high) / 2)[:2], max(high[:2] - low[:2]) / 2)])
            manifest[name] = dict(pivot=pivot, posts=posts, **facts)
            print("%s: tris %s size %s hulls %d %.1fs %d kB" % (name, facts["triangles"], facts["size_m"], facts["collision_hulls"], time.time() - start, (FBX / (name + ".fbx")).stat().st_size // 1000), flush=True)
        manifest = {name: manifest[name] for name in sorted(manifest) if name in KIT}
        MANIFEST.write_text(json.dumps(manifest, indent=1) + "\n", encoding="utf-8")
        LOOKS.write_text("{\n" + ",\n".join(" %s: %s" % (json.dumps(name), json.dumps(MATERIALS[name])) for name in MATERIALS) + "\n}\n", encoding="utf-8")
    bad, both = [], two_sided()
    for name in sorted(manifest):
        if wanted and not any(w in name for w in wanted):
            continue
        share, places = seen_from_behind(name, both)
        if share > (0.0025 if name in FAR else 0.0012):       # single edges of loose boards and tiles
            bad.append("%s: %.3f %% of what one sees of it are back faces, which the engine leaves out: %s" % (name, share * 100, "; ".join("%s at %s (%d)" % (h[0], h[1:], n) for n, h in places)))
        stops = run_into(name)
        if len(stops) > 3 and name[len("SM_RoomTown"):] not in HOLLOW:
            bad.append("%s: its hulls reach more than 0.12 m past what one sees at %d places, one of them %s" % (name, len(stops), stops[len(stops) // 2]))
    bad += [] if wanted else check_measures(manifest)
    if bad:
        raise SystemExit("\n".join(bad))


if __name__ == "__main__":
    main()
