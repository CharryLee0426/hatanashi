"""Chapter 1 environment kit: farmhouse modules, fence, well, statue, gate, ferry landing, plants and rocks.

Module conventions: walls start at the pivot and run along +X for one bay; the outside faces -Y. Heights are in
metres from the ground. The roof modules put their pivot on top of the wall plate.
"""
import math

import bpy
import bmesh
import numpy as np

from hata_mesh import (KEN, Asset, bamboo, blades, box_uv, cards, fbm, frame, from_object, grain_uv, lashing, layout, log, noise, quad_uv, rng,
                       rock, rope, slab, smoothstep, strip_centre, timber, tube, unit, TILES)

WALL_H = 2.31
PLATE_TOP = 2.49
HALF_DEPTH = 1.5 * KEN      # wall line to ridge
EAVE = 0.75
SLOPE = 1.07


# Shared pieces -------------------------------------------------------------------------------------------------
def box(asset, centre, size, mat, key, rot=None, tone=None):
    """Twelve-triangle board for things that come in hundreds, such as shingles. Grain runs along local X."""
    r = rng(asset.name, key)
    s = np.asarray(size, float) / 2
    P = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]) * s
    if rot is not None:
        P = P @ np.asarray(rot, float).T
    F = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    local = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]) * s
    uv = []
    for i, f in enumerate(F):
        L = local[list(f)]
        if i < 2:
            uv.append(grain_uv(mat, L[:, 2], L[:, 1], (asset.name, key, i)))
        else:
            uv.append(grain_uv(mat, L[:, 0], L[:, 2] if i < 4 else L[:, 1], (asset.name, key, i)))
    asset.add(P + np.asarray(centre, float), F, np.concatenate(uv), mat, tone=r.uniform(0.1, 0.9) if tone is None else tone)


def mud_panel(asset, x0, x1, z0, z1, key, crumble=(), thick=0.075, res=0.045):
    """Earthen wall coat over bamboo lath. In each crumble (x, z, radius) the outer coat has fallen off the lath."""
    step = asset.pick(res, res * 2.2, res * 6)
    nx, nz = max(2, int((x1 - x0) / step) + 1), max(2, int((z1 - z0) / step) + 1)
    X, H = np.meshgrid(np.linspace(x0, x1, nx), np.linspace(z0, z1, nz), indexing="ij")
    flat = np.stack([X, np.zeros_like(X), H], -1)
    lost = np.zeros_like(X)
    for cx, cz, rad in crumble:
        d = np.hypot(X - cx, (H - cz) * 1.15) / rad + 0.42 * fbm(flat, 5.0, 3, 21)
        lost = np.maximum(lost, 1 - smoothstep(0.78, 0.92, d))
    k = rng(asset.name, key).uniform(0, 60)
    swell = 0.010 * fbm(flat + k, 1.1, 2, 3) + 0.0035 * fbm(flat + k, 9.0, 2, 4)
    front = flat + 0
    front[..., 1] = -thick / 2 + swell + 0.034 * lost
    back = flat + 0
    back[..., 1] = thick / 2 + 0.008 * fbm(flat + k + 9, 1.1, 2, 6)
    tile = TILES["MudWall"]
    uv = np.stack([X, H], -1) / tile + rng(asset.name, key, "uv").random(2)
    for P, flip in ((front, False), (back, True)):
        i, j = np.meshgrid(np.arange(nx - 1), np.arange(nz - 1), indexing="ij")
        q = np.stack([i * nz + j, (i + 1) * nz + j, (i + 1) * nz + j + 1, i * nz + j + 1], -1).reshape(-1, 4)
        q = q[:, ::-1] if flip else q
        asset.add(P, q, uv.reshape(-1, 2)[q.reshape(-1)], "MudWall", tone=0.5,
                  dirt=0.0 if flip else (0.35 * lost).reshape(-1))
    ring = [(i, 0) for i in range(nx)] + [(nx - 1, j) for j in range(1, nz)] + [(i, nz - 1) for i in range(nx - 2, -1, -1)] + [(0, j) for j in range(nz - 2, 0, -1)]
    ring = np.array(ring + ring[:1])
    A, B = front[ring[:, 0], ring[:, 1]], back[ring[:, 0], ring[:, 1]]
    P = np.stack([A[:-1], B[:-1], B[1:], A[1:]], 1).reshape(-1, 3)
    q = np.arange(len(P)).reshape(-1, 4)
    asset.add(P, q, box_uv(P, q, "MudWall"), "MudWall", tone=0.5)
    if asset.detail == 2:
        return
    for c, (cx, cz, rad) in enumerate(crumble):
        r = rng(asset.name, key, "lath", c)
        for x in np.arange(max(x0 + 0.02, cx - rad * 1.2), min(x1 - 0.02, cx + rad * 1.2), 0.055):
            a, b = max(z0, cz - rad * 1.2), min(z1, cz + rad * 1.2)
            box(asset, (x + r.uniform(-.008, .008), -0.016, (a + b) / 2), (b - a, 0.007, 0.017), "BambooPale", (key, "v", c, round(x, 3)),
                rot=[[0, 0, 1], [0, 1, 0], [-1, 0, 0]], tone=r.uniform(0.0, 0.5))
        for z in np.arange(max(z0 + 0.02, cz - rad * 1.2), min(z1 - 0.02, cz + rad * 1.2), 0.062):
            a, b = max(x0, cx - rad * 1.2), min(x1, cx + rad * 1.2)
            box(asset, ((a + b) / 2, -0.024, z + r.uniform(-.01, .01)), (b - a, 0.007, 0.016), "BambooPale", (key, "h", c, round(z, 3)), tone=r.uniform(0.0, 0.5))


def boards(asset, x0, x1, z0, z1, y, key, mat="WoodGrey", thick=0.018, width=0.17):
    """Vertical boards of uneven width between x0 and x1."""
    r = rng(asset.name, key)
    x, k = x0, 0
    while x < x1 - 0.03:
        w = min(width * r.uniform(0.75, 1.25), x1 - x)
        if x1 - x - w < 0.06:
            w = x1 - x
        timber(asset, (x + w / 2, y + r.uniform(-.003, .003), z0 + r.uniform(0, .012)), (x + w / 2, y + r.uniform(-.004, .004), z1),
               w - 0.005, thick, mat, (key, k), up=(0, -1, 0), bevel=0.003, wear=0.0015, bow=0.001, seg=0.5)
        x += w
        k += 1


def straw_fringe(asset, points, normals, key, count, length=(0.05, 0.14), mat="ThatchCut", width=0.005, droop=0.25):
    r = rng(asset.name, key, "fringe")
    n = asset.pick(count, count // 3, 0)
    if n:
        pick = r.integers(len(points), size=n)
        base = points[pick] + r.uniform(-0.02, 0.02, (n, 3))
        direction = normals[pick] + r.normal(0, 0.38, (n, 3))
        blades(asset, base, direction, r.uniform(*length, n), width * r.uniform(0.6, 1.3, n) * asset.pick(1, 2), mat, key, droop)


# Farmhouse -----------------------------------------------------------------------------------------------------
def minka_post(a):
    rock(a, (0, 0, 0.02), (0.36, 0.33, 0.20), "Stone", "base", (9, 5, 3))
    timber(a, (0, 0, 0.09), (0, 0, WALL_H), 0.145, 0.14, "WoodDark", "post", bevel=0.014, wear=0.007, bow=0.004, tone=0.45)
    a.ground_dirt(0.35, 0.9)
    a.ucx_box((0, 0, WALL_H / 2), (0.16, 0.16, WALL_H))


def minka_beam(a):
    timber(a, (0, 0, WALL_H + 0.09), (KEN, 0, WALL_H + 0.09), 0.15, 0.18, "WoodDark", "beam", bevel=0.016, wear=0.006, bow=0.0)
    a.ucx_box((KEN / 2, 0, WALL_H + 0.09), (KEN, 0.15, 0.18))


def _bay_frame(a, nuki=True):
    timber(a, (0.05, 0, 0.12), (KEN - 0.05, 0, 0.12), 0.11, 0.12, "WoodDark", "sill", bevel=0.01, wear=0.006, bow=0.002)
    if nuki:
        timber(a, (0.05, -0.036, 1.28), (KEN - 0.05, -0.036, 1.28), 0.03, 0.10, "WoodDark", "nuki", bevel=0.005, wear=0.003, bow=0.002)


def minka_wall_mud(a):
    _bay_frame(a)
    mud_panel(a, 0.05, KEN - 0.05, 0.16, WALL_H + 0.01, "mud", [(1.42, 0.52, 0.34), (0.42, 1.86, 0.17)])
    a.ground_dirt(0.62, 0.9)
    a.ucx_box((KEN / 2, 0, WALL_H / 2), (KEN, 0.12, WALL_H))


def minka_wall_board(a):
    _bay_frame(a)
    mud_panel(a, 0.05, KEN - 0.05, 0.16, WALL_H + 0.01, "mud", [(1.1, 2.05, 0.20)])
    boards(a, 0.07, KEN - 0.07, 0.06, 1.22, -0.062, "board")
    for z in (0.34, 0.98):
        timber(a, (0.07, -0.085, z), (KEN - 0.07, -0.085, z), 0.024, 0.045, "WoodGrey", ("batten", z), bevel=0.004, wear=0.002, bow=0.002)
    a.ground_dirt(0.5, 0.95)
    a.ucx_box((KEN / 2, -0.02, WALL_H / 2), (KEN, 0.15, WALL_H))


def minka_wall_window(a):
    _bay_frame(a, nuki=False)
    x0, x1, z0, z1 = 0.48, 1.34, 1.05, 1.72
    for k, (p, q, s, t) in enumerate(((0.05, KEN - 0.05, 0.16, z0), (0.05, KEN - 0.05, z1, WALL_H + 0.01), (0.05, x0, z0, z1), (x1, KEN - 0.05, z0, z1))):
        mud_panel(a, p, q, s, t, ("mud", k), [(0.35, 0.42, 0.24)] if k == 0 else [])
    for k, (p, q) in enumerate((((x0 - .05, z0), (x1 + .05, z0)), ((x0 - .05, z1), (x1 + .05, z1)), ((x0, z0), (x0, z1)), ((x1, z0), (x1, z1)))):
        timber(a, (p[0], -0.01, p[1]), (q[0], -0.01, q[1]), 0.13, 0.06, "WoodDark", ("frame", k), up=(1, 0, 0) if k > 1 else (0, 0, 1), bevel=0.006, wear=0.003)
    for k, x in enumerate(np.linspace(x0 + 0.10, x1 - 0.10, 7)):
        timber(a, (x, -0.02, z0 + 0.02), (x, -0.02, z1 - 0.02), 0.032, 0.036, "WoodDark", ("bar", k), bevel=0.004, wear=0.002, seg=0.4)
    a.ground_dirt(0.6, 0.9)
    a.ucx_box((KEN / 2, 0, z0 / 2), (KEN, 0.13, z0))
    a.ucx_box((KEN / 2, 0, (z1 + WALL_H) / 2), (KEN, 0.13, WALL_H - z1))
    a.ucx_box((x0 / 2, 0, (z0 + z1) / 2), (x0, 0.13, z1 - z0))
    a.ucx_box(((x1 + KEN) / 2, 0, (z0 + z1) / 2), (KEN - x1, 0.13, z1 - z0))
    a.ucx_box(((x0 + x1) / 2, 0, (z0 + z1) / 2), (x1 - x0, 0.05, z1 - z0))


DOOR_TOP = 1.95
DOOR_LEAF = 0.86


def _door_frame(a):
    """Sill, lintel, the earth panel above it and the inner rail that the leaves slide on."""
    timber(a, (0.05, 0, 0.05), (KEN - 0.05, 0, 0.05), 0.15, 0.10, "WoodDark", "sill", bevel=0.01, wear=0.008)
    timber(a, (0.05, 0, DOOR_TOP), (KEN - 0.05, 0, DOOR_TOP), 0.16, 0.11, "WoodDark", "lintel", bevel=0.01, wear=0.004)
    mud_panel(a, 0.05, KEN - 0.05, DOOR_TOP + 0.05, WALL_H + 0.01, "mud", [(0.35, 2.17, 0.10)])


def _door_leaf(a, leaf, x, y):
    boards(a, x, x + DOOR_LEAF, 0.10, DOOR_TOP - 0.055, y, ("leaf", leaf), "WoodGrey", 0.022, 0.18)
    for z in (0.32, 0.95, 1.62):
        timber(a, (x + 0.01, y - 0.018, z), (x + DOOR_LEAF - 0.01, y - 0.018, z), 0.02, 0.05, "WoodDark", ("bat", leaf, z), bevel=0.003, wear=0.002, seg=0.5)


def minka_door(a):
    """Doorway standing open. Both leaves run on the inside and are pushed to the left, partly behind the neighbouring bay."""
    _door_frame(a)
    for k, y in enumerate((0.115, 0.160)):
        for z in (0.075, DOOR_TOP - 0.03):       # rails on the inside of posts and wall
            timber(a, (-0.30, y, z), (KEN - 0.08, y, z), 0.040, 0.05, "WoodDark", ("rail", k, z), bevel=0.005, wear=0.003, seg=0.5)
        _door_leaf(a, k, (-0.27, -0.24)[k], y)
    a.ground_dirt(0.45, 0.95)
    a.ucx_box((0.18, 0.14, DOOR_TOP / 2), (0.92, 0.10, DOOR_TOP))
    a.ucx_box((KEN / 2, 0, (DOOR_TOP + WALL_H) / 2), (KEN, 0.16, WALL_H - DOOR_TOP))


def minka_door_shut(a):
    """The same doorway shut and barred, for houses that the player cannot enter."""
    _door_frame(a)
    for k, (x, y) in enumerate(((0.07, -0.045), (0.89, 0.0))):
        _door_leaf(a, k, x, y)
    timber(a, (0.40, -0.085, 1.10), (1.44, -0.078, 1.13), 0.045, 0.085, "WoodGrey", "bar", bevel=0.008, wear=0.004, bow=0.004)
    for k, x in enumerate((0.62, 1.22)):
        timber(a, (x, -0.075, 1.02), (x, -0.075, 1.21), 0.05, 0.05, "WoodDark", ("staple", k), bevel=0.006, wear=0.002)
    a.ground_dirt(0.45, 0.95)
    a.ucx_box((KEN / 2, 0, WALL_H / 2), (KEN, 0.16, WALL_H))


def minka_engawa(a):
    """Veranda bay, 0.9 m deep, from the wall line towards -Y."""
    y = -0.09
    for k in range(5):
        timber(a, (0.0, y - 0.08, 0.44), (KEN, y - 0.08, 0.44), 0.158, 0.032, "WoodGrey", ("deck", k), bevel=0.005, wear=0.002, bow=0.0015)
        y -= 0.163
    for k, x in enumerate((0.28, KEN - 0.28)):
        timber(a, (x, -0.02, 0.385), (x, -0.90, 0.385), 0.08, 0.08, "WoodDark", ("joist", k), bevel=0.008, wear=0.004)
        rock(a, (x, -0.80, 0.03), (0.27, 0.24, 0.17), "Stone", ("pad", k), (7, 4, 2))
        log(a, (x, -0.80, 0.08), (x, -0.80, 0.36), 0.052, 0.048, "WoodDark", ("leg", k))
    a.ground_dirt(0.4, 0.8)
    a.ucx_box((KEN / 2, -0.50, 0.42), (KEN, 0.82, 0.09))
    for x in (0.28, KEN - 0.28):
        a.ucx_box((x, -0.80, 0.19), (0.12, 0.12, 0.38))


def _thatch_profile(a):
    """Cross-section from the ridge over the eave and back under it: outward distance, height, outward slope."""
    H, lip = SLOPE * HALF_DEPTH + 0.62, HALF_DEPTH + EAVE
    n = a.pick(38, 16, 6)
    d = np.linspace(0.02, lip - 0.05, n)
    h = H - SLOPE * d + 0.07 * np.sin(math.pi * d / lip)
    slope_n = np.array([SLOPE, 1.0]) / math.hypot(SLOPE, 1.0)
    outer = np.c_[d, h, np.tile(slope_n, (n, 1))]
    e = outer[-1, :2]
    lip_pts = [(e[0] + 0.040, e[1] - 0.070, 1.0, 0.2), (e[0] + 0.030, e[1] - 0.125, 0.95, -0.35)]
    cut_end = np.array([lip - 0.30, e[1] - 0.44])
    start = np.array(lip_pts[-1][:2])
    cut = [(*(start + (cut_end - start) * t), 0.75, -0.65) for t in a.pick((0.25, 0.5, 0.75, 1.0), (0.5, 1.0), (1.0,))]
    under = [(x, cut_end[1] + SLOPE * (cut_end[0] - x), -slope_n[0], -slope_n[1]) for x in np.linspace(cut_end[0] - 0.08, 0.02, a.pick(8, 4, 2))]
    return np.array(outer.tolist() + lip_pts + cut + under), n, n + 1 + len(cut)


def _thatch_push(P, r01, x):
    """Displacement along the outward normal. Periodic in x over one bay and equal on both slopes, so that modules meet without a step, also when turned round."""
    ang = 2 * math.pi * x / KEN
    rad = KEN / (2 * math.pi)
    Q = np.stack(np.broadcast_arrays(rad * np.cos(ang), rad * np.sin(ang) + 40 + 0 * P[..., 1], P[..., 2]), -1)
    course = r01 * 7.0
    return 0.040 * fbm(Q, 0.9, 2, 31) + 0.020 * fbm(Q, 3.5, 3, 32) + 0.016 * (course - np.floor(course) - 0.5)


def _thatch_faces(a, P, N, profile, outer, cut, columns_uv, out_uv, sooty=True, hip=None):
    """P: (columns, profile points, 3). Splits the shell into weathered top, cut edge and sooty underside.
    `hip` is (u along the hip, mask of the column strips that use it)."""
    n, m = P.shape[:2]
    unwrap = lambda u: quad_uv(np.stack([u, np.broadcast_to(out_uv[None], (n, m))], -1))
    quads = unwrap(columns_uv)
    if hip is not None:
        quads = np.where(hip[1][:, None, None, None], unwrap(hip[0]), quads)
    for lo, hi, mat in ((0, outer, "ThatchWeathered"), (outer, cut, "ThatchCut"), (cut, m - 1, "ThatchSooty" if sooty else "ThatchCut")):
        a.loft(P[:, lo:hi + 1], quads[:, lo:hi] * (TILES["ThatchWeathered"] / TILES[layout(mat)]), mat, caps=(False, False), closed=False, tone=0.5)


def _ridge(a, x0, x1, H, key):
    """Bark and straw saddle with bamboo rails and crossed weights over the ridge."""
    n = a.pick(20, 8, 3)
    x = np.linspace(x0, x1, n)
    t = np.linspace(math.radians(-12), math.radians(192), a.pick(18, 9, 5))
    R = np.stack(np.broadcast_arrays(x[:, None], 0.44 * np.cos(t)[None], H - 0.23 + 0.32 * np.sin(t)[None]), -1)
    R = R + (R - np.array([0, 0, H - 0.2])) * np.array([0, 1, 1]) * (0.10 * fbm(R * np.array([0, 1, 1]) + np.stack(np.broadcast_arrays(np.cos(2 * math.pi * x / KEN)[:, None], np.sin(2 * math.pi * x / KEN)[:, None], 0 * t[None]), -1), 3.0, 3, 8))[..., None]
    uv = np.stack(np.broadcast_arrays(x[:, None] / KEN, np.cumsum(np.r_[0, np.full(len(t) - 1, 0.075)])[None]), -1)
    a.loft(R, quad_uv(uv * 2), "ThatchCut", caps=(False, False), closed=False, tone=0.25)
    for k, (y, z) in enumerate(((0.43, H - 0.30), (0.36, H - 0.07), (-0.43, H - 0.30), (-0.36, H - 0.07), (0.0, H + 0.125))):
        bamboo(a, (x0, y, z), (x1, y, z), 0.026, 0.025, (key, "rail", k), bow=0.0, caps=(False, False))


def minka_roof_mid(a):
    profile, outer, cut = _thatch_profile(a)
    d, h, nd, nh = profile.T
    r01 = np.clip(d / d.max(), 0, 1)
    x = np.linspace(0, KEN, a.pick(31, 13, 3))
    slope_len = np.concatenate([[0], np.cumsum(np.hypot(np.diff(d), np.diff(h)))]) / TILES["ThatchWeathered"]
    for side in (-1, 1):
        flat = np.stack(np.broadcast_arrays(x[:, None], side * d[None], h[None]), -1)
        push = _thatch_push(flat, r01[None], x[:, None]) * np.where(np.arange(len(d)) > cut, 0.2, 1.0)
        N = np.stack([np.zeros_like(d), side * nd, nh], -1)
        P = flat + push[..., None] * N[None]
        order = slice(None) if side < 0 else slice(None, None, -1)
        Q, uvx = P[order], np.broadcast_to((x[order] / KEN)[:, None], P.shape[:2])
        _thatch_faces(a, Q, N, profile, outer, cut, uvx, slope_len)
        edge = P[:, outer + 1:cut].reshape(-1, 3)
        straw_fringe(a, edge, np.tile([0, side * 0.9, -0.45], (len(edge), 1)), ("eave", side), 520)
        top = P[:, 3:outer - 2].reshape(-1, 3)
        straw_fringe(a, top, np.tile([0, side * 0.75, -0.55], (len(top), 1)), ("loose", side), 420, (0.05, 0.16), "ThatchWeathered", 0.006)
        if a.detail < 2:
            for k in range(4):      # rafters and battens carry the thatch and are visible under the eave
                rx = KEN * (k + 0.5) / 4
                log(a, (rx, side * 3.10, h[cut] + 0.10), (rx, side * 0.12, h[cut] + 0.10 + SLOPE * 2.98), 0.042, 0.034, "WoodDark", ("rafter", side, k), rough=0.003)
            for k, y in enumerate((3.02, 2.45, 1.8, 1.1)):
                bamboo(a, (0, side * y, h[cut] + 0.17 + SLOPE * (3.10 - y)), (KEN, side * y, h[cut] + 0.17 + SLOPE * (3.10 - y)), 0.017, 0.017, ("batten", side, k), bow=0.0)
    H = SLOPE * HALF_DEPTH + 0.62
    _ridge(a, 0, KEN, H, "ridge")
    for k in range(2):
        cx = KEN * (0.25 + 0.5 * k)
        for s in (-1, 1):
            log(a, (cx + 0.05 * s, 0.62 * s, H - 0.44), (cx + 0.05 * s, -0.17 * s, H + 0.42), 0.040, 0.034, "WoodGrey", ("weight", k, s), rough=0.005)
        lashing(a, (cx, 0, H + 0.21), (1, 0, 0), 0.075, 3, 0.009, ("tie", k), 0.25)
    a.weather_moss(0.55, 0.9)
    _roof_hulls(a, 0, KEN)


def _roof_hulls(a, x0, x1):
    H, lip = SLOPE * HALF_DEPTH + 0.62, HALF_DEPTH + EAVE
    for s in (-1, 1):
        a.ucx_hull([(x, s * y, z) for x in (x0, x1) for y, z in ((0, H + 0.05), (lip, H - SLOPE * lip), (lip - 0.3, H - SLOPE * lip - 0.42), (0, H - 0.6))])


def minka_roof_end(a):
    """Hipped end. The ridge ends at the pivot and the hip falls towards +X."""
    profile, outer, cut = _thatch_profile(a)
    d, h, nd, nh = profile.T
    r01 = np.clip(d / d.max(), 0, 1)
    slope_len = np.concatenate([[0], np.cumsum(np.hypot(np.diff(d), np.diff(h)))]) / TILES["ThatchWeathered"]
    ns, nc = a.pick(26, 11, 3), a.pick(12, 6, 3)
    # Plan contour of radius 1: straight side, rounded hip, straight end, rounded hip, straight side.
    c = 0.30
    line = lambda p, q, n: np.linspace(p, q, n, endpoint=False)
    arc = lambda cx, cy, a0, n: np.stack([cx + c * np.cos(np.radians(np.linspace(a0, a0 + 90, n, endpoint=False))), cy + c * np.sin(np.radians(np.linspace(a0, a0 + 90, n, endpoint=False)))], -1)
    contour = np.concatenate([line((0, -1), (1 - c, -1), ns), arc(1 - c, -1 + c, -90, nc), line((1, -1 + c), (1, 1 - c), 2 * ns), arc(1 - c, 1 - c, 0, nc), line((1 - c, 1), (0, 1), ns), [(0, 1)]])
    tangent = unit(np.gradient(contour, axis=0))
    out = np.stack([tangent[:, 1], -tangent[:, 0]], -1)
    out[0], out[-1] = (0, -1), (0, 1)
    flat = np.concatenate([contour[:, None] * d[None, :, None], np.broadcast_to(h[None, :, None], (len(contour), len(d), 1))], -1)
    N = np.concatenate([out[:, None] * nd[None, :, None], np.broadcast_to(nh[None, :, None], (len(contour), len(d), 1))], -1)
    seam = 1 - smoothstep(0.0, 0.45, flat[..., 0])
    wrapped = _thatch_push(np.stack([0 * flat[..., 0], np.sign(contour[:, 1])[:, None] * d[None], flat[..., 2]], -1), r01[None], 0 * flat[..., 0])
    free = 0.040 * fbm(flat, 0.9, 2, 31) + 0.020 * fbm(flat, 3.5, 3, 32) + 0.016 * (r01 * 7 - np.floor(r01 * 7) - 0.5)
    push = (wrapped * seam + free * (1 - seam)) * np.where(np.arange(len(d)) > cut, 0.2, 1.0)
    P = flat + push[..., None] * N
    # Side slopes take their texture along X, the hip along Y, both without shear. The change sits on the corner line.
    middle = (contour[1:] + contour[:-1]) / 2
    on_hip = np.abs(middle[:, 1]) < middle[:, 0]
    _thatch_faces(a, P, N, profile, outer, cut, flat[..., 0] / KEN, slope_len, hip=(flat[..., 1] / KEN, on_hip))
    for part, push_out, fall, key, count, length, mat in ((P[:, outer + 1:cut], 1.0, -0.45, "eave", 1900, (0.05, 0.14), "ThatchCut"),
                                                          (P[:, 5:max(outer - 2, 6)], 0.75, -0.55, "loose", 1100, (0.05, 0.16), "ThatchWeathered")):
        aim = np.concatenate([out * push_out, np.full((len(out), 1), fall)], -1)
        aim = np.broadcast_to(aim[:, None], part.shape).reshape(-1, 3)
        straw_fringe(a, part.reshape(-1, 3), aim, key, count, length, mat)
    if a.detail < 2:
        base = h[cut] + 0.10
        for k in range(17):         # rafters fan from the ridge end
            y = -3.1 + 6.2 * k / 16
            log(a, (3.10, y, base), (0.10, y * 0.05, base + SLOPE * 2.98), 0.042, 0.034, "WoodDark", ("rafter", k), rough=0.003)
        for s_ in (-1, 1):
            for k in range(6):
                x = 0.25 + 0.5 * k
                log(a, (x, s_ * 3.10, base), (0.06 + 0.03 * k, s_ * 0.12, base + SLOPE * 2.98), 0.042, 0.034, "WoodDark", ("side", s_, k), rough=0.003)
    H = SLOPE * HALF_DEPTH + 0.62
    _ridge(a, 0, 0.42, H, "ridge")
    for s_ in (-1, 1):
        log(a, (0.30 + 0.05 * s_, 0.62 * s_, H - 0.44), (0.30 + 0.05 * s_, -0.17 * s_, H + 0.42), 0.040, 0.034, "WoodGrey", ("weight", s_), rough=0.005)
    lashing(a, (0.30, 0, H + 0.21), (1, 0, 0), 0.075, 3, 0.009, "tie", 0.25)
    # Straw bundle that closes the ridge end.
    r = rng(a.name, "tuft")
    n = a.pick(420, 140, 40)
    ang = r.uniform(-0.3, math.pi + 0.3, n)
    base = np.stack([np.full(n, 0.36), 0.36 * np.cos(ang) * r.uniform(0.2, 1, n), H - 0.23 + 0.27 * np.sin(ang) * r.uniform(0.2, 1, n)], -1)
    blades(a, base, np.stack([np.ones(n), 0.5 * np.cos(ang), 0.25 * np.sin(ang) - 0.35], -1) + r.normal(0, 0.12, (n, 3)), r.uniform(0.18, 0.42, n), 0.013 * a.pick(1, 1.8, 3), "ThatchCut", "tuft", 0.5, 2)
    a.weather_moss(0.55, 0.9)
    lip, low = HALF_DEPTH + EAVE, H - SLOPE * (HALF_DEPTH + EAVE)
    a.ucx_hull([(0, 0, H + 0.05), (0, -lip, low), (0, lip, low), (lip, -lip, low), (lip, lip, low), (0, -lip + .3, low - .42), (0, lip - .3, low - .42), (lip - .3, -lip + .3, low - .42), (lip - .3, lip - .3, low - .42)])


def minka_ruin(a):
    """What is left after the raid: two bays of charred frame over an ash bed. Pivot at the centre."""
    n, m = a.pick((56, 44), (26, 20), (10, 8))
    X, Y = np.meshgrid(np.linspace(-3.1, 3.1, n), np.linspace(-2.3, 2.3, m), indexing="ij")
    edge = 1 - smoothstep(0.55, 1.0, np.maximum(np.abs(X) / 3.1, np.abs(Y) / 2.3) + 0.12 * fbm(np.stack([X, Y, 0 * X], -1), 1.3, 2, 2))
    H = edge * (0.10 + 0.13 * fbm(np.stack([X, Y, 0 * X], -1), 1.1, 3, 3) + 0.03 * fbm(np.stack([X, Y, 0 * X], -1), 6.0, 2, 4)) - 0.03 * (1 - edge)
    P = np.stack([X, Y, H], -1)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij")
    q = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1], -1).reshape(-1, 4)
    a.add(P, q, (np.stack([X, Y], -1) / TILES["GroundBurnt"]).reshape(-1, 2)[q.reshape(-1)], "GroundBurnt")
    r = rng("ruin")          # never drawn from inside loops whose length depends on the level
    posts = {(-2.73, -1.82): 1.9, (-0.91, -1.82): 2.31, (0.91, -1.82): 2.31, (2.73, -1.82): 1.2, (-2.73, 1.82): 2.31, (-0.91, 1.82): 0.8, (0.91, 1.82): 1.5, (2.73, 1.82): 2.31}
    for k, ((x, y), top) in enumerate(posts.items()):
        lean = r.uniform(-0.05, 0.05, 2) * top
        timber(a, (x, y, 0), (x + lean[0], y + lean[1], top), 0.14, 0.135, "WoodCharred", ("post", k), bevel=0.02, wear=0.014, bow=0.006, taper=0.45 if top < 2.2 else 0.86, seg=0.12)
        rock(a, (x, y, 0.02), (0.34, 0.32, 0.18), "Stone", ("base", k), (6, 4, 2))
        a.ucx_beam((x, y, 0), (x + lean[0], y + lean[1], top), 0.10)
    beams = [((-0.95, -1.82, 2.34), (1.0, -1.82, 2.36), .13), ((-2.9, 1.7, 2.30), (-0.2, 0.2, 0.22), .13), ((0.4, 1.4, 0.24), (2.9, 1.85, 2.30), .12),
             ((-1.9, -1.2, 0.18), (0.9, 0.9, 0.42), .15), ((1.2, -1.0, 0.16), (2.6, 0.9, 0.30), .11), ((-2.4, -0.4, 0.15), (-0.6, -1.0, 0.40), .10)]
    for k, (p, q_, w) in enumerate(beams):
        timber(a, p, q_, w, w * 1.05, "WoodCharred", ("beam", k), bevel=0.02, wear=0.014, bow=0.01, taper=0.8, seg=0.14)
        a.ucx_beam(p, q_, w * 0.62)
    for k in range(a.pick(46, 24, 8)):
        g = rng("ruin", "bit", k)
        p = np.array([g.uniform(-2.4, 2.4), g.uniform(-1.7, 1.7), g.uniform(0.10, 0.22)])
        t, l = g.uniform(0, math.pi), g.uniform(0.25, 1.1)
        log(a, p, p + l * np.array([math.cos(t), math.sin(t), g.uniform(-0.05, 0.22)]), g.uniform(0.014, 0.036), None, "WoodCharred", ("bit", k), sides=(7, 5, 4), rough=0.006)
    # One stretch of scorched wall still stands on the street side.
    for x0, x1, top in ((-2.66, -0.98, 0.95), (-0.84, 0.10, 1.45)):
        step = a.pick(0.022, 0.07, 0.3)
        nx, nz = int((x1 - x0) / step) + 2, int(top / 0.05 / a.pick(1, 2, 6)) + 2
        xs, u = np.linspace(x0, x1, nx), np.linspace(0, 1, nz)
        line = lambda x: top * (0.66 + 0.30 * fbm(np.stack([x, 0 * x, 0 * x], -1), 1.6, 3, 12) + 0.10 * fbm(np.stack([x, 0 * x, 0 * x], -1), 11.0, 3, 14))
        ragged = line(xs)
        G = np.stack([np.broadcast_to(xs[:, None], (nx, nz)), np.full((nx, nz), -1.82), u[None] * ragged[:, None] + 0.02], -1)
        crumbled = smoothstep(0.55, 1.0, u)[None] * np.ones((nx, 1))
        G[..., 1] += 0.012 * fbm(G, 1.5, 3, 13) + crumbled * 0.030 * fbm(G, 9.0, 3, 15)
        slab(a, G, 0.07, np.stack([G[..., 0], G[..., 2]], -1) / TILES["MudWall"], "MudWall", tone=np.tile((0.45 - 0.42 * crumbled).reshape(-1), 2), dirt=np.tile((0.45 + 0.5 * u[None] * np.ones((nx, 1))).reshape(-1), 2))
        for j, x in list(enumerate(np.arange(x0 + 0.05, x1, 0.10)))[::a.pick(1, 2, 6)]:       # burnt lath sticks out where the clay fell off
            g = rng("ruin", "lath", x0, j)
            lean = g.uniform(-0.03, 0.03)
            z = float(line(np.array(x))) + g.uniform(0.02, 0.38)
            log(a, (x, -1.79, 0.2), (x + lean, -1.79, z), 0.009, 0.004, "WoodCharred", ("lath", round(x, 2)), sides=(6, 4, 3), rough=0.002)
        for z in np.arange(0.35, top * 0.95, 0.24):
            g = rng("ruin", "rail", x0, round(z, 2))
            log(a, (x0 + 0.02, -1.785, z), (x1 - g.uniform(0.0, 0.3), -1.785, z + g.uniform(-0.02, 0.02)), 0.008, 0.007, "WoodCharred", ("rail", x0, round(z, 2)), sides=(6, 4, 3), rough=0.002)
        a.ucx_box(((x0 + x1) / 2, -1.82, top * 0.4), (x1 - x0, 0.09, top * 0.8))
    if a.detail < 2:
        n, g = 1500, rng("ruin", "straw")
        pts = np.stack([np.clip(g.normal(1.3, 0.8, n), -2.7, 2.7), np.clip(g.normal(-0.4, 0.7, n), -1.9, 1.9), np.full(n, 0.12)], -1)
        aim, size, s = g.normal(0, 1, (n, 3)) * [1, 1, 0.25] + [0, 0, 0.12], g.uniform(0.1, 0.4, n), a.pick(1, 3)
        blades(a, pts[::s], aim[::s], size[::s], 0.007 * a.pick(1, 1.7), "ThatchSooty", "straw", 0.15)


# Village -------------------------------------------------------------------------------------------------------
def fence_bamboo(a):
    log(a, (0, 0, -0.35), (0.01, 0, 1.22), 0.058, 0.050, "WoodGrey", "post", rough=0.007)
    rails = (0.28, 0.66, 1.02)
    for k, z in enumerate(rails):
        bamboo(a, (-0.06, -0.045, z), (KEN + 0.05, -0.045 + 0.01 * k, z + 0.012), 0.020, 0.017, ("rail", k), bow=0.004)
        lashing(a, (0, -0.01, z), (0, 0, 1), 0.078, 4, 0.006, ("tie", k), 0.12)
    r = rng("fence")
    n = 15
    for k in range(n):
        x = 0.12 + (KEN - 0.18) * (k + r.uniform(-0.18, 0.18)) / (n - 1) * 0.97
        if k in (9,):
            continue
        top = r.uniform(1.10, 1.32) if k != 6 else 0.74
        lean = r.uniform(-0.035, 0.035)
        y = 0.012 if k % 2 else -0.088
        bamboo(a, (x, y, 0.0), (x + lean, y + r.uniform(-.012, .012), top), 0.0155 * r.uniform(0.8, 1.15), None, ("pale", k), node=0.22, bow=0.007)
        for z in rails[k % 2::2]:
            lashing(a, (x + lean * z, -0.045, z), (1, 0.3, 1), 0.036, 2, 0.0035, ("cross", k, z))
    a.ground_dirt(0.35, 0.9)
    a.ucx_box((KEN / 2, -0.03, 0.6), (KEN, 0.14, 1.2))


def _uv_sphere(bm, centre, radii, rot=None, seg=24):
    from mathutils import Euler, Matrix, Vector
    M = Matrix.Translation(Vector(centre)) @ (Euler(rot).to_matrix().to_4x4() if rot else Matrix()) @ Matrix.Diagonal((*radii, 1.0))
    bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=seg // 2, radius=1.0, matrix=M)


def _capsule(bm, p, q, r0, r1, n=9):
    p, q = np.asarray(p, float), np.asarray(q, float)
    for t in np.linspace(0, 1, n):
        _uv_sphere(bm, p + t * (q - p), [r0 + t * (r1 - r0)] * 3, seg=16)


def carve(a, bm, mat, voxel, targets, rough=0.004, smooth=6, **mask):
    """Fuse overlapping shapes into one stone surface, weather it and reduce it to the level's triangle target."""
    me = bpy.data.meshes.new("carve")
    bm.to_mesh(me)
    bm.free()
    obj = bpy.data.objects.new("carve", me)
    bpy.context.scene.collection.objects.link(obj)
    remesh = obj.modifiers.new("r", "REMESH")
    remesh.mode, remesh.voxel_size = "VOXEL", voxel
    soft = obj.modifiers.new("s", "SMOOTH")
    soft.iterations, soft.factor = smooth, 0.5
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    solid = bpy.data.meshes.new_from_object(evaluated)
    bpy.data.objects.remove(obj)
    V, N = np.empty(len(solid.vertices) * 3), np.empty(len(solid.vertices) * 3)
    solid.vertices.foreach_get("co", V)
    solid.vertices.foreach_get("normal", N)
    V, N = V.reshape(-1, 3), N.reshape(-1, 3)
    V = V + N * (rough * (0.7 * fbm(V, 14.0, 3, 5) + 0.9 * fbm(V, 45.0, 2, 6) - 1.6 * smoothstep(0.35, 0.6, fbm(V, 9.0, 2, 8))))[:, None]
    solid.vertices.foreach_set("co", V.ravel())
    obj = bpy.data.objects.new("carved", solid)
    bpy.context.scene.collection.objects.link(obj)
    total = sum(len(p.vertices) - 2 for p in solid.polygons)
    dec = obj.modifiers.new("d", "DECIMATE")
    dec.ratio = min(1.0, a.pick(*targets) / total)
    from_object(a, obj, mat, **mask)


def jizo_statue(a):
    """Roadside stone Jizo, 0.8 m with its base. The red bib is the clue to the dry well. It faces -Y."""
    bm = bmesh.new()
    rings = [(.165, .118, .094), (.20, .122, .096), (.28, .118, .092), (.38, .122, .092), (.47, .130, .096), (.545, .136, .092), (.585, .118, .080), (.615, .075, .062), (.64, .047, .046), (.67, .045, .045)]
    prev = None
    for z, rx, ry in rings:
        ring = [bm.verts.new((rx * math.cos(t), ry * math.sin(t), z)) for t in np.linspace(0, 2 * math.pi, 28, endpoint=False)]
        if prev:
            for k in range(28):
                bm.faces.new((prev[k], prev[(k + 1) % 28], ring[(k + 1) % 28], ring[k]))
        else:
            bm.faces.new(ring[::-1])
        prev = ring
    bm.faces.new(prev)
    _uv_sphere(bm, (0, 0, .165), (.150, .130, .040))                       # lotus seat
    for k in range(12):
        t = 2 * math.pi * k / 12
        _uv_sphere(bm, (.128 * math.cos(t), .108 * math.sin(t), .165), (.036, .036, .030), seg=12)
    _uv_sphere(bm, (0, -.004, .728), (.074, .077, .092))                   # head
    _uv_sphere(bm, (0, -.034, .690), (.050, .044, .040))                   # cheeks and chin
    for s in (-1, 1):
        _uv_sphere(bm, (s * .074, .004, .712), (.011, .019, .040), seg=14)  # long ears
        _uv_sphere(bm, (s * .029, -.072, .738), (.019, .009, .0065), seg=12)  # lowered eyelids
        _uv_sphere(bm, (s * .028, -.069, .757), (.022, .008, .0045), (0, s * .25, 0), seg=12)
        _capsule(bm, (s * .118, -.005, .545), (s * .100, -.045, .445), .040, .036)
        _capsule(bm, (s * .100, -.045, .445), (s * .022, -.100, .458), .034, .024)
        _uv_sphere(bm, (s * .092, -.052, .365), (.026, .040, .100), (0.12, 0, 0))   # hanging sleeves
        for k in range(3):
            _capsule(bm, (s * (.02 + .035 * k), -.094 + .006 * k, .40 - .02 * k), (s * (.028 + .032 * k), -.090 + .008 * k, .20), .007, .010, 14)
    _capsule(bm, (0, -.080, .742), (0, -.090, .716), .006, .011, 5)
    _uv_sphere(bm, (0, -.076, .692), (.018, .009, .005), seg=12)
    _uv_sphere(bm, (0, -.108, .470), (.030, .026, .034))                   # joined hands
    carve(a, bm, "Stone", 0.0052, (10500, 3600, 900), 0.0030, 5, tone=0.5)
    rock(a, (0, 0.005, .065), (.42, .37, .19), "Stone", "plinth", (10, 5, 3), cuts=14)
    # The bib: a faded red cloth tied around the neck.
    n, m = a.pick((40, 18), (18, 8), (8, 4))
    t, v = np.linspace(-1.35, 1.35, n), np.linspace(0, 1, m)
    T, W = np.meshgrid(t, v, indexing="ij")
    hem = 1 - 0.20 * (T / 1.35) ** 4
    z = .638 - .175 * W * hem
    spread = np.interp(z, [.44, .50, .55, .60, .64], [1, 1, .97, .78, .50])
    folds = 1 + 0.045 * np.sin(T * 9 + 0.6) * W + 0.02 * np.sin(T * 17) * W
    rx, ry = .146 * spread * folds, (.118 + .012 * W) * spread * folds
    G = np.stack([rx * np.sin(T), -ry * np.cos(T) - 0.004, z + 0.004 * noise(np.stack([T * 3, W, 0 * W], -1), 4.0) * W], -1)
    slab(a, G[::-1], 0.0035, np.stack([T[::-1] * 0.14, W * .175], -1) / TILES["Linen"], "ClothRed", tone=0.45, dirt=np.tile((0.38 * W ** 2).reshape(-1), 2))
    t = np.linspace(0, 2 * math.pi, 25)
    rope(a, np.stack([.060 * np.sin(t), -.057 * np.cos(t), .634 + 0.004 * np.cos(t)], -1), 0.0055, "tie", "ClothRed", smooth=False)
    a.weather_moss(0.75, 6.0, 4)
    a.ground_dirt(0.16, 0.8)
    a.ucx_box((0, 0, 0.08), (0.40, 0.36, 0.17))
    a.ucx_box((0, -0.01, 0.48), (0.28, 0.24, 0.66))


def well_stone(a):
    """Dry well with a broken cover. The shaft continues 2.4 m below the ground; the level must cut a hole for it."""
    r = rng("well")
    for c in range(3):
        n = 11
        for k in range(n):
            t = 2 * math.pi * (k + 0.5 * (c % 2) + r.uniform(-.08, .08)) / n
            rad = 0.60 - 0.012 * c + r.uniform(-.015, .015)
            rock(a, (rad * math.cos(t), rad * math.sin(t), 0.10 + 0.215 * c), (0.27, 0.37 * r.uniform(0.92, 1.1), 0.25 * r.uniform(0.95, 1.1)), "Stone", (c, k), (6, 4, 2), cuts=12, rough=0.045, rot=t)
    m = a.pick(28, 16, 9)
    t = np.linspace(0, -2 * math.pi, m, endpoint=False)
    z = np.linspace(0.5, -2.4, a.pick(24, 10, 3))
    R = np.stack(np.broadcast_arrays(np.cos(t)[None], np.sin(t)[None], z[:, None]), -1)
    R = R * np.stack(np.broadcast_arrays((0.47 + 0.035 * fbm(R, 3.0, 3, 6)), (0.47 + 0.035 * fbm(R, 3.0, 3, 6)), np.ones((len(z), m))), -1)
    uv = np.stack(np.broadcast_arrays(np.linspace(0, 2, m + 1)[None], z[:, None] / 1.4), -1)
    a.loft(R[::-1], quad_uv(uv[::-1]), "StoneMossy", caps=(True, False), tone=0.3)
    for s in (-1, 1):
        timber(a, (s * 0.86, 0, -0.3), (s * 0.84, 0, 2.02), 0.13, 0.12, "WoodGrey", ("post", s), bevel=0.014, wear=0.009, bow=0.006)
        timber(a, (s * 0.80, 0, 1.45), (s * 0.52, 0, 1.86), 0.055, 0.06, "WoodGrey", ("brace", s), bevel=0.008, wear=0.004)
    log(a, (-1.08, 0, 1.95), (1.10, 0, 1.97), 0.070, 0.064, "WoodGrey", "bar", rough=0.006)
    for s in (-1, 1):
        lashing(a, (s * 0.85, 0, 1.95), (1, 0, 0), 0.105, 5, 0.009, ("tie", s), 0.2, cross=(0, 0, 1))
    lashing(a, (0.10, 0, 1.96), (1, 0, 0), 0.078, 7, 0.011, "coil")
    rope(a, [(0.17, -0.078, 1.95), (0.175, -0.082, 1.6), (0.16, -0.075, 1.1), (0.18, -0.07, 0.62)], 0.011, "hang")
    n = a.pick(26, 12, 0)
    if n:       # frayed end: the bucket is long gone
        rr = rng("fray")
        blades(a, np.tile([0.18, -0.07, 0.63], (n, 1)), rr.normal(0, 0.35, (n, 3)) - [0, 0, 1], rr.uniform(0.05, 0.13, n), 0.003, "Rope", "fray", 0.1, 2)
    for k, (y, l, yaw) in enumerate(((-0.40, 1.02, 0.03), (-0.20, 1.26, -0.02), (0.02, 0.66, 0.05))):
        x0 = -0.62
        timber(a, (x0, y, 0.70), (x0 + l, y + yaw, 0.695 if k < 2 else 0.64), 0.19, 0.030, "WoodGrey", ("lid", k), bevel=0.005, wear=0.004, twist=0.05)
    a.ground_dirt(0.34, 0.8)
    a.weather_moss(0.7, 2.6, 5)
    for k in range(8):
        t = 2 * math.pi * k / 8
        ring = [(rad * math.cos(t + d), rad * math.sin(t + d), zz) for rad in (0.47, 0.75) for d in (-0.40, 0.40) for zz in (0, 0.66)]
        a.ucx_hull(ring)
    for s in (-1, 1):
        a.ucx_box((s * 0.85, 0, 1.0), (0.14, 0.14, 2.0))
    a.ucx_beam((-1.08, 0, 1.96), (1.10, 0, 1.96), 0.08)


def bucket(a):
    n, H = 14, 0.27
    for k in range(n):
        t = 2 * math.pi * k / n
        w = 2 * math.pi * 0.135 / n
        d = np.array([math.cos(t), math.sin(t), 0])
        timber(a, d * 0.118 + [0, 0, 0.004], d * 0.142 + [0, 0, H + 0.004 * math.sin(k * 2.3)], w * 1.02, 0.013, "WoodPale", ("stave", k), up=d, bevel=0.002, wear=0.0008, bow=0, seg=0.3)
    t = np.linspace(0, 2 * math.pi, a.pick(29, 15, 9))
    for k, (z, r) in enumerate(((0.06, 0.130), (0.205, 0.143))):
        for s in range(a.pick(3, 2, 1)):
            tube(a, np.stack([(r + .002 * math.sin(s)) * np.cos(t), (r + .002 * math.sin(s)) * np.sin(t), z + 0.007 * s + 0.003 * np.sin(5 * t + s * 2.1)], -1), 0.0045, "Bamboo", ("hoop", k, s), a.pick(6, 4, 3), caps=(False, False))
    disc = np.stack([0.122 * np.cos(t[:-1]), 0.122 * np.sin(t[:-1]), np.full(len(t) - 1, 0.03)], -1)
    a.add(disc, [tuple(range(len(disc)))], disc[:, :2] / 1.6 + strip_centre("WoodGrey", 2), "WoodPale")
    for s in (-1, 1):
        timber(a, (s * 0.138, 0, 0.2), (s * 0.146, 0, 0.37), 0.045, 0.014, "WoodPale", ("ear", s), up=(1, 0, 0), bevel=0.002, wear=0.001)
    timber(a, (-0.155, 0, 0.35), (0.155, 0, 0.35), 0.022, 0.022, "WoodPale", "handle", bevel=0.006, wear=0.001)
    a.ground_dirt(0.05, 0.6)
    a.ucx_beam((0, 0, 0), (0, 0, 0.28), 0.145)


def rice_bale(a):
    """Straw bale, 0.40 x 0.72 m, lying along X."""
    n, m = a.pick((46, 40), (18, 20), (8, 12))
    s, t = np.linspace(-1, 1, n), np.linspace(0, 2 * math.pi, m, endpoint=False)
    x = 0.36 * s                                             # the ends stay round enough for the hoops in every level
    prof = 0.20 * (1 - 0.5 * np.abs(s) ** 9)
    for b in (-0.62, -0.22, 0.22, 0.62):
        prof = prof - 0.016 * np.exp(-((s - b) / 0.045) ** 2)
    R = np.stack(np.broadcast_arrays(x[:, None], prof[:, None] * np.cos(t)[None], prof[:, None] * np.sin(t)[None]), -1)
    R[..., 2] = np.maximum(R[..., 2], -0.182) + 0.182
    out = unit(R * [0, 1, 1] - [0, 0, 0.182])
    R = R + out * (0.006 * fbm(R * [1, 3, 3], 6.0, 3, 3) + 0.002 * np.sin(60 * t[None] + 9 * noise(R, 3.0)))[..., None]
    uv = np.stack(np.broadcast_arrays(np.linspace(0, 1.38, m + 1)[None], x[:, None] / 0.91), -1)
    a.loft(R, quad_uv(uv), "StrawGold", tone=0.25)
    for k, b in enumerate((-0.62, -0.22, 0.22, 0.62)):
        tt = np.linspace(0, 2 * math.pi, a.pick(33, 17, 9))
        P = np.stack([np.full_like(tt, 0.36 * b), 0.193 * np.cos(tt), np.maximum(0.193 * np.sin(tt), -0.182) + 0.182], -1)
        for d in range(a.pick(2, 1, 1)):
            rope(a, P + [0.012 * d, 0, 0], 0.0075, ("rope", k, d), smooth=False, caps=(False, False))
    r = rng("bale")
    c, wide = a.pick(700, 260, 60), a.pick(1, 1.5, 3.5)
    if c:
        ang, side = r.uniform(0, 2 * math.pi, c), r.choice([-1, 1], c)
        rad = 0.17 * np.sqrt(r.random(c))
        base = np.stack([side * 0.352, rad * np.cos(ang), np.maximum(rad * np.sin(ang), -0.17) + 0.182], -1)
        blades(a, base, np.stack([side * 1.0, r.normal(0, .5, c), r.normal(0, .5, c)], -1), r.uniform(0.03, 0.09, c), 0.005 * wide, "StrawGold", "ends", 0.2)
        base = np.stack([r.uniform(-.34, .34, c), 0.198 * np.cos(ang), np.maximum(0.198 * np.sin(ang), -0.17) + 0.182], -1)
        blades(a, base, np.stack([r.normal(0, 1, c), np.cos(ang) * .35, np.sin(ang) * .35], -1), r.uniform(0.03, 0.10, c), 0.004 * wide, "StrawGold", "skin", 0.1)
    a.ground_dirt(0.05, 0.5)
    a.ucx_beam((-0.36, 0, 0.185), (0.36, 0, 0.185), 0.195, 10)


# Temple and river ------------------------------------------------------------------------------------------------
def temple_gate(a):
    """Gate of the ruined ferry temple. The passage runs along Y; the pivot is the threshold centre."""
    X = 1.5
    for s in (-1, 1):
        for y, r0, top in ((0, 0.165, 3.0), (1.25, 0.095, 2.55)):
            rock(a, (s * X, y, 0.03), (r0 * 3.6, r0 * 3.4, 0.26), "Stone", ("base", s, y), (9, 5, 3))
            log(a, (s * X, y, 0.12), (s * X, y, top), r0, r0 * 0.95, "WoodGrey", ("post", s, y), bow=0.003, rough=0.006, seg=0.18, sides=(20, 10, 6))
            a.ucx_beam((s * X, y, 0), (s * X, y, top), r0 * 1.05)
        for z, over in ((0.72, 0.0), (2.12, 0.16)):
            timber(a, (s * X, -0.16 - over, z), (s * X, 1.42, z), 0.065, 0.16, "WoodGrey", ("tie", s, z), bevel=0.008, wear=0.005)
    timber(a, (-2.15, 0, 2.70), (2.15, 0, 2.70), 0.21, 0.30, "WoodGrey", "kabuki", bevel=0.018, wear=0.008, bow=0.003)
    timber(a, (-1.75, 1.25, 2.58), (1.75, 1.25, 2.58), 0.12, 0.15, "WoodGrey", "rear", bevel=0.012, wear=0.006)
    timber(a, (-1.36, 0, 0.09), (1.36, 0, 0.09), 0.17, 0.17, "WoodGrey", "threshold", bevel=0.02, wear=0.012)
    a.ucx_box((0, 0, 2.70), (4.3, 0.21, 0.30))
    # Roof: ridge along X, plank shingles held down by poles and river stones.
    ry, rz, half, pitch, wx = 0.42, 3.98, 1.78, math.radians(29), 2.45
    for k, x in enumerate((-X, 0, X)):
        timber(a, (x, ry, 2.62), (x, ry, rz - 0.10), 0.12, 0.13, "WoodGrey", ("king", k), bevel=0.01, wear=0.005)
        timber(a, (x, ry - 1.28, 2.90), (x, ry + 1.28, 2.90), 0.12, 0.15, "WoodGrey", ("cross", k), bevel=0.012, wear=0.006)
    for k, off in enumerate((-1.18, 0.0, 1.18)):
        timber(a, (-wx + 0.05, ry + off, rz - 0.07 - abs(off) * math.tan(pitch)), (wx - 0.05, ry + off, rz - 0.07 - abs(off) * math.tan(pitch)), 0.12, 0.13, "WoodGrey", ("purlin", k), bevel=0.012, wear=0.006, bow=0.004)
    r = rng("gate")
    for s in (-1, 1):
        down = np.array([0, s * math.cos(pitch), -math.sin(pitch)])
        up = np.array([0, s * math.sin(pitch), math.cos(pitch)])
        ridge = np.array([0, ry, rz])
        for k in range(11):
            x = -wx + 0.12 + (2 * wx - 0.24) * k / 10
            timber(a, ridge + [x, 0, 0] + 0.02 * down, ridge + [x, 0, 0] + half * down, 0.055, 0.065, "WoodGrey", ("rafter", s, k), up=up, bevel=0.006, wear=0.003, seg=0.4)
        rows = 9
        for q in range(rows):
            x, k = -wx + r.uniform(0, 0.02), 0
            while x < wx - 0.05:
                w = min(r.uniform(0.11, 0.21), wx - x)
                lift, slip = r.uniform(0, 0.012), r.uniform(-0.02, 0.05)
                tilt, yaw = 0.055 + r.uniform(-0.012, 0.03), r.uniform(-0.03, 0.03)
                if r.random() < 0.035 and q < rows - 1:
                    x += w
                    k += 1
                    continue
                L = 0.40 + r.uniform(-0.03, 0.02)
                along = unit(down * math.cos(tilt) + up * math.sin(tilt) + np.array([yaw, 0, 0]))
                side = unit(np.cross(up, along))
                M = np.stack([along, side, np.cross(along, side)], 1)
                c = ridge + [x + w / 2, 0, 0] + down * (0.02 + (half + 0.10 - 0.36) * q / (rows - 1) + 0.19 + slip) + up * (0.052 + lift)
                box(a, c, (L, w - 0.006, 0.013), "WoodGrey", ("shingle", s, q, k), M, tone=r.uniform(0.0, 0.8))
                x += w
                k += 1
        for k, t in enumerate((0.36, 0.98, 1.58)):
            p = ridge + down * t + up * 0.115
            log(a, p + [-wx - 0.05, 0, 0], p + [wx + 0.05, 0, 0], 0.024, 0.020, "WoodGrey", ("weight", s, k), bow=0.004, rough=0.004)
            for j in range(5):
                x = -wx + 0.4 + 0.98 * j + r.uniform(-.25, .25)
                rock(a, p + [x, 0, 0] - 0.10 * down + up * 0.05, r.uniform(0.13, 0.22, 3) * [1.15, 1, 0.65], "Stone", ("stone", s, k, j), (4, 3, 2), rot=r.uniform(0, 3))
        a.ucx_hull([ridge + [x, 0, 0] + down * d + up * h for x in (-wx, wx) for d in (0, half + 0.1) for h in (-0.06, 0.12)])
    timber(a, (-wx - 0.06, ry - 0.09, rz + 0.105), (wx + 0.06, ry - 0.09, rz + 0.105), 0.21, 0.028, "WoodGrey", "capA", up=(0, -0.45, 1), bevel=0.004, wear=0.004)
    timber(a, (-wx - 0.06, ry + 0.09, rz + 0.11), (wx + 0.06, ry + 0.09, rz + 0.11), 0.21, 0.028, "WoodGrey", "capB", up=(0, 0.45, 1), bevel=0.004, wear=0.004)
    # Door leaves: one stands open, the other sags on its lower hinge.
    for s, ang, sag in ((-1, math.radians(72), 0.0), (1, math.radians(38), 0.055)):
        hinge = np.array([s * (X - 0.17), 0.05, 0.22])
        d = np.array([-s * math.cos(ang), math.sin(ang), -sag])
        n = np.array([math.sin(ang) * s, math.cos(ang), 0])
        for k in range(6):
            p = hinge + d * (0.02 + 0.208 * k + 0.104)
            timber(a, p, p + [0, 0, 2.16 + 0.015 * math.sin(k * 3)], 0.204, 0.035, "WoodGrey", ("leaf", s, k), up=n, bevel=0.005, wear=0.003, seg=0.4)
        for z in (0.30, 1.10, 1.92):
            timber(a, hinge + d * 0.03 + [0, 0, z] - n * 0.034, hinge + d * 1.25 + [0, 0, z] - n * 0.034, 0.035, 0.11, "WoodGrey", ("ledge", s, z), bevel=0.006, wear=0.004)
            timber(a, hinge + d * 0.0 + [0, 0, z] + n * 0.022, hinge + d * 0.62 + [0, 0, z] + n * 0.022, 0.006, 0.050, "IronRust", ("strap", s, z), bevel=0.001, wear=0.0008, bow=0)
            for q in range(4 if a.detail == 0 else 0):
                p = hinge + d * (0.10 + 0.15 * q) + [0, 0, z] + n * 0.022
                tube(a, [p, p + n * 0.012], [0.011, 0.006], "IronRust", ("nail", s, z, q), 6)
        c = hinge + d * 0.63 + [0, 0, 1.08]
        a.ucx_box(c, (1.26, 0.09, 2.2), np.stack([d, n, [0, 0, 1]], 1))
    a.ground_dirt(0.5, 0.9)
    a.weather_moss(0.75, 1.3, 7)


def ferry_landing(a):
    """River jetty running out along +X. The pivot is the shore end on the deck surface; piles reach 2.2 m down."""
    r = rng("ferry")
    L = 6.4
    for k, x in enumerate(np.linspace(0.45, L - 0.2, 5)):
        for s in (-1, 1):
            tall = 0.78 if (k, s) in ((4, -1), (4, 1), (2, 1)) else -0.13
            log(a, (x + r.uniform(-.04, .04), s * 1.02, -2.2), (x, s * 0.99, tall), 0.10, 0.092, "WoodGrey", ("pile", k, s), rough=0.010, seg=0.18, bow=0.006)
            a.ucx_beam((x, s * 1.0, -2.2), (x, s * 1.0, tall), 0.105)
            lashing(a, (x, s * 0.99, -0.22), (0, 0, 1), 0.112, 4, 0.010, ("tie", k, s), 0.2)
        timber(a, (x, -1.22, -0.16), (x, 1.22, -0.16), 0.12, 0.15, "WoodGrey", ("cross", k), bevel=0.014, wear=0.008)
    for s in (-1, 0, 1):
        timber(a, (0.0, s * 0.78, -0.065), (L, s * 0.78, -0.065), 0.11, 0.055, "WoodGrey", ("string", s), bevel=0.01, wear=0.004, bow=0.001)
    x, k = 0.04, 0
    while x < L - 0.1:
        w = r.uniform(0.17, 0.25)
        yaw, over = r.uniform(-.02, .02), r.uniform(-.06, .06, 2)
        if k == 17:
            timber(a, (x + w / 2, -1.12, -0.018), (x + w / 2, 0.05, -0.05), w, 0.036, "WoodGrey", ("deck", k), bevel=0.006, wear=0.006, taper=0.9)
        elif k != 11:
            timber(a, (x + w / 2 - yaw, -1.10 + over[0], -0.018), (x + w / 2 + yaw, 1.10 + over[1], -0.018 + r.uniform(-.004, .006)), w, 0.036, "WoodGrey", ("deck", k), bevel=0.006, wear=0.0035, bow=0.002, twist=r.uniform(-.03, .03))
        x += w + r.uniform(0.008, 0.028)
        k += 1
    lashing(a, (L - 0.2, -0.99, 0.42), (0, 0, 1), 0.108, 6, 0.014, "moor", 0.12)
    c = np.array([L - 0.75, -0.62, 0.0])
    t = np.linspace(0, 5.5 * 2 * math.pi, a.pick(150, 60, 24))
    rad = 0.10 + 0.13 * (t / t.max())
    rope(a, np.stack([c[0] + rad * np.cos(t), c[1] + rad * np.sin(t), 0.016 + 0.016 * np.exp(-((t / t.max() - .5) * 3) ** 2) + 0.004 * np.sin(3 * t)], -1), 0.014, "coil", smooth=False)
    for k in range(3):
        rock(a, (-0.25 - 0.36 * k, r.uniform(-.1, .1), -0.17 - 0.15 * k), (0.52, 1.5 + 0.2 * k, 0.30), "Stone", ("step", k), (9, 5, 3), cuts=14, rough=0.03)
    for V, mask in zip(a.V, a.mask):      # wet, algae-stained waterline on the piles
        mask[:, 0] = np.maximum(mask[:, 0], 0.85 * smoothstep(-0.45, -0.9, V[:, 2]))
    a.weather_moss(0.4, 1.7, 3)
    a.ucx_box((L / 2, 0, -0.09), (L, 2.2, 0.18))
    a.ucx_box((-0.6, 0, -0.32), (1.2, 1.5, 0.5))


def ferry_boat(a):
    """Flat-bottomed river boat, 6.6 m, bow towards +X. The pivot is amidships on the bottom."""
    n = a.pick(30, 14, 6)
    u = np.linspace(-1, 1, n)
    x = 3.3 * u
    bow = np.clip(u, 0, 1)
    stern = np.clip(-u, 0, 1)
    top = 0.66 * (1 - bow ** 3.2) * (1 - 0.30 * stern ** 3) + 0.045 * bow ** 3
    low = 0.46 * (1 - bow ** 2.6) * (1 - 0.28 * stern ** 3) + 0.030 * bow ** 3
    keel = 0.42 * bow ** 3 + 0.13 * stern ** 3
    rail = 0.47 + 0.36 * bow ** 2.4 + 0.10 * stern ** 2.5
    rake = 0.18 * bow ** 3
    def plank(P0, P1, key, thick=0.026, m=a.pick(4, 2, 2), mat="WoodGrey"):
        v = np.linspace(0, 1, m)[None, :, None]
        G = P0[:, None] * (1 - v) + P1[:, None] * v
        w = np.linalg.norm(P1 - P0, axis=1).max()
        slab(a, G, thick, grain_uv(mat, x[:, None], (v[..., 0] - 0.5) * w, (a.name, key)), mat, tone=rng(a.name, key).uniform(0.2, 0.7))
    B = 5
    for k in range(B):
        f0, f1 = 2 * k / B - 1 + 0.004, 2 * (k + 1) / B - 1 - 0.004
        plank(np.stack([x, low * f0, keel], -1), np.stack([x, low * f1, keel], -1), ("bottom", k))
    for s in (-1, 1):
        prev = np.stack([x, s * low, keel], -1)
        for k, f in enumerate((0.52, 1.0)):
            nxt = np.stack([x + rake * f, s * (low + (top - low) * f + 0.03 * math.sin(math.pi * f)), keel + (rail - keel) * f], -1)
            plank(*((prev, nxt) if s > 0 else (nxt, prev)), ("side", s, k))
            prev = nxt + [0, s * 0.012, -0.012]
        edge = nxt + [0, s * 0.004, 0.008]
        tube(a, edge, 0.026, "WoodGrey", ("gunwale", s), a.pick(8, 5, 4), 0.002)
    for z0, z1, k in ((0.13, 0.36, 0), (0.36, 0.585, 1)):
        timber(a, (-3.26, -0.40 - .06 * k, (z0 + z1) / 2), (-3.26, 0.40 + .06 * k, (z0 + z1) / 2), 0.032, z1 - z0, "WoodGrey", ("transom", k), bevel=0.004, wear=0.003)
    timber(a, (3.20, 0, 0.36), (3.52, 0, 0.93), 0.10, 0.09, "WoodGrey", "stem", up=(1, 0, 0), bevel=0.012, wear=0.006)
    for k, (cx, z) in enumerate(((-2.2, 0.44), (-0.4, 0.42), (1.5, 0.46))):
        w = float(np.interp(cx, x, low + (top - low) * 0.85))
        timber(a, (cx, -w, z), (cx, w, z), 0.17 if k else 0.24, 0.035, "WoodGrey", ("thwart", k), bevel=0.005, wear=0.004)
    for k in range(7):
        cx = -2.6 + 0.72 * k
        w = float(np.interp(cx, x, low))
        kz = float(np.interp(cx, x, keel))
        timber(a, (cx, -w + .03, kz + 0.035), (cx, w - .03, kz + 0.035), 0.06, 0.045, "WoodGrey", ("rib", k), bevel=0.006, wear=0.003)
    for k, y in enumerate((-0.24, 0.0, 0.24)):
        timber(a, (-1.9, y, 0.075), (1.1, y, 0.075), 0.21, 0.018, "WoodPale", ("floor", k), bevel=0.003, wear=0.002, tone=0.1)
    bamboo(a, (-2.5, 0.30, 0.50), (2.1, 0.12, 0.53), 0.021, 0.016, "pole", bow=0.003)
    rope(a, [(3.35, 0.0, 0.74), (3.0, 0.10, 0.55), (2.7, -0.05, 0.40), (2.5, 0.12, 0.22), (2.3, 0.0, 0.10)], 0.012, "painter")
    a.ground_dirt(0.24, 0.7)
    a.ucx_box((-0.3, 0, 0.05), (5.6, 0.90, 0.10))
    for s in (-1, 1):
        a.ucx_box((-0.4, s * 0.58, 0.28), (5.2, 0.10, 0.46))
    a.ucx_box((-3.26, 0, 0.36), (0.08, 0.92, 0.46))
    a.ucx_hull([(2.3, -0.5, 0.15), (2.3, 0.5, 0.15), (2.3, -0.55, 0.62), (2.3, 0.55, 0.62), (3.45, 0, 0.45), (3.5, 0, 0.93)])


# Nature --------------------------------------------------------------------------------------------------------------
def _tips(base, direction, length, droop):
    """Where blades() puts the tips: needed to keep the outermost blades in the lower levels."""
    tip = base + unit(direction) * np.asarray(length)[:, None]
    tip[:, 2] -= droop * np.asarray(length)
    return tip


def rice_clump(a):
    r = rng(a.name)
    N = 46
    ang, rad, lean = r.uniform(0, 2 * math.pi, N), 0.045 * np.sqrt(r.random(N)), r.uniform(0.10, 0.42, N)
    long_, tone = r.uniform(0.55, 0.88, N), r.uniform(0.05, 0.55, N)
    base = np.stack([rad * np.cos(ang), rad * np.sin(ang), 0 * ang - 0.02], -1)
    d = np.stack([lean * np.cos(ang), lean * np.sin(ang), np.ones(N)], -1)
    s = a.thin(_tips(base, d, long_, 0.30), 1, 2, 7)
    blades(a, base[s], d[s], long_[s], 0.012 * a.pick(1, 1.7, 3.0), "StrawGold", "leaf", 0.30, a.pick(5, 3, 2), tone=tone[s])
    M = 15
    ang, lean, l = r.uniform(0, 2 * math.pi, M), r.uniform(0.22, 0.55, M), r.uniform(0.85, 1.02, M)
    d = unit(np.stack([lean * np.cos(ang), lean * np.sin(ang), np.ones(M)], -1))
    base = np.stack([0.03 * np.cos(ang), 0.03 * np.sin(ang), 0 * ang], -1)
    s = a.thin(_tips(base, d, l, 0.48), 1, 2, 4)
    base, d, l, m = base[s], d[s], l[s], len(s)
    blades(a, base, d, l, 0.006 * a.pick(1, 2, 3), "StrawGold", "stem", 0.38, a.pick(7, 4, 2), tone=0.6)
    g = a.pick(26, 10, 3)      # drooping ears of grain on the last third of each stem
    t = np.linspace(0.66, 1.0, g)
    P = base[:, None] + d[:, None] * (l[:, None] * t)[..., None]
    P[..., 2] -= 0.38 * l[:, None] * t ** 2 + 0.10 * np.clip((t - 0.66) / 0.34, 0, 1) ** 2
    r = rng(a.name, "grain")
    q = P.reshape(-1, 3) + r.normal(0, 0.006, (m * g, 3))
    blades(a, q, np.repeat(d * [1, 1, 0.1], g, 0) + r.normal(0, 0.35, (m * g, 3)) - [0, 0, 0.9], 0.021 * a.pick(1, 1.8, 4), 0.0095 * a.pick(1, 2, 4), "StrawGold", "grain", 0.0, 1, tone=0.8)
    a.ground_dirt(0.10, 0.5, -0.02)


def rice_stubble(a):
    r = rng(a.name)
    N = 40
    ang, rad, tall = r.uniform(0, 2 * math.pi, N), 0.05 * np.sqrt(r.random(N)), r.uniform(0.07, 0.15, N)
    base = np.stack([rad * np.cos(ang), rad * np.sin(ang), 0 * ang - 0.02], -1)
    d = np.stack([.25 * np.cos(ang), .25 * np.sin(ang), np.ones(N)], -1)
    s = a.thin(_tips(base, d, tall, 0.0), 1, 2, 8)
    blades(a, base[s], d[s], tall[s], 0.008 * a.pick(1, 1.6, 2.6), "StrawGold", "stub", 0.0, 1)
    a.ground_dirt(0.06, 0.9, -0.02)


def grass_tuft(a):
    r = rng(a.name)
    N = 130
    ang, rad = r.uniform(0, 2 * math.pi, N), 0.13 * np.sqrt(r.random(N))
    lean, tall, tone = r.uniform(0.1, 1.1, N), r.uniform(0.14, 0.52, N), r.uniform(0.05, 0.95, N)
    base = np.stack([rad * np.cos(ang), rad * np.sin(ang), 0 * ang - 0.02], -1)
    d = np.stack([lean * np.cos(ang), lean * np.sin(ang), np.ones(N)], -1)
    s = a.thin(_tips(base, d, tall, 0.55), 1, 2, 8)
    blades(a, base[s], d[s], tall[s], 0.0048 * a.pick(1, 1.8, 4.0), "GrassWithered", "grass", 0.55, a.pick(4, 2, 1), tone=tone[s])


def susuki(a):
    """Silver grass, 1.7 m, the tall autumn grass of field edges. Arching leaves and feathery plumes."""
    N, M = 110, 13
    r = rng(a.name)
    ang, rad, lean = r.uniform(0, 2 * math.pi, N), 0.16 * np.sqrt(r.random(N)), r.uniform(0.08, 0.75, N)
    long_ = r.uniform(0.7, 1.35, N)
    out = np.stack([np.cos(ang), np.sin(ang), 0 * ang], -1)
    base, d = out * rad[:, None] - [0, 0, 0.03], out * lean[:, None] + [0, 0, 1]
    s = a.thin(_tips(base, d, long_, 0.55), 1, 2, 5)
    blades(a, base[s], d[s], long_[s], 0.011 * a.pick(1, 1.7, 2.9), "GrassWithered", "leaf", 0.55, a.pick(6, 4, 2), tone=r.uniform(0.2, 0.95, N)[s])
    ang, lean, tall = r.uniform(0, 2 * math.pi, M), r.uniform(0.05, 0.28, M), r.uniform(1.30, 1.68, M)
    out = np.stack([np.cos(ang), np.sin(ang), 0 * ang], -1)
    d = unit(out * lean[:, None] + [0, 0, 1])
    root = out * 0.07
    blades(a, root, d, tall, 0.0055 * a.pick(1, 1.6, 2.6), "GrassWithered", "stem", 0.10, a.pick(4, 3, 2), tone=0.75)
    n = 34          # hairs of each plume, nodding to one side
    t = np.tile(np.linspace(0.80, 1.0, n), M)
    k = np.repeat(np.arange(M), n)
    P = root[k] + d[k] * (tall[k] * t)[:, None]
    P[:, 2] -= 0.10 * tall[k] * t ** 2
    aim = d[k] * 0.9 + out[k] * 0.55 + r.normal(0, 0.30, (len(k), 3)) - [0, 0, 0.25]
    hair = r.uniform(0.10, 0.21, len(k)) * (1.25 - 0.9 * np.abs(t - 0.88) / 0.12 * 0.5)
    q = a.thin(_tips(P, aim, hair, 0.35), 1, 2, 5)
    blades(a, P[q], aim[q], hair[q], 0.0060 * a.pick(1, 1.7, 3.6), "PlumeSusuki", "plume", 0.35, a.pick(3, 2, 1))


def straw_litter(a):
    """Trodden straw, leaves and chips on bare earth, a loose patch 1.3 m across. Breaks up tiled ground near paths."""
    r = rng(a.name)
    N = 260
    rad, ang = 0.62 * r.random(N) ** 0.7, r.uniform(0, 2 * math.pi, N)
    base = np.stack([rad * np.cos(ang), rad * np.sin(ang), r.uniform(0.002, 0.010, N)], -1)
    yaw = r.uniform(0, 2 * math.pi, N)
    aim = np.stack([np.cos(yaw), np.sin(yaw), r.normal(0.02, 0.05, N)], -1)
    size, grow = r.uniform(0.05, 0.22, N), a.pick(1, 1.5, 2.5)
    s = a.thin(base + aim * size[:, None], 1, 2, 6)
    blades(a, base[s], aim[s], size[s], 0.0042 * grow, "StrawGold", "straw", 0.0, a.pick(2, 1, 1), tone=r.uniform(0.0, 0.6, N)[s], dirt=0.45)
    M = 70
    rad, ang, yaw = 0.60 * r.random(M) ** 0.6, r.uniform(0, 2 * math.pi, M), r.uniform(0, 2 * math.pi, M)
    base = np.stack([rad * np.cos(ang), rad * np.sin(ang), r.uniform(0.003, 0.012, M)], -1)
    s = slice(None, None, a.pick(1, 2, 4))
    blades(a, base[s], np.stack([np.cos(yaw), np.sin(yaw), r.normal(0.1, 0.12, M)], -1)[s], r.uniform(0.035, 0.06, M)[s], 0.024 * grow, "LeafAutumn", "leaf", 0.1, a.pick(2, 1, 1), tone=r.uniform(0.1, 0.7, M)[s], dirt=0.3)


def _rock(size, res=(22, 11, 5), cuts=11, rough=0.09):
    def make(a):
        rock(a, (0, 0, size[2] * 0.34), size, "Stone", "body", res, cuts, rough)
        a.weather_moss(0.8, 1.3, 11)
        a.ground_dirt(0.16, 0.8)
        V = a.V[0]
        pick = unit(rng("hull").normal(size=(26, 3)))
        a.ucx_hull(V[np.unique((V @ pick.T).argmax(0))])
    return make


def tree_zelkova(a):
    """Old village zelkova, about 9 m, with thinning autumn leaves."""
    tips = []

    def grow(p, d, r0, length, level, key):
        g = rng(a.name, key)
        n = 9 if level < 2 else 5            # every level grows the same skeleton; lower ones only skip points of it
        step, P, D = length / (n - 1), [np.array(p, float)], unit(d)
        wander = (0.10, 0.20, 0.30, 0.38)[min(level, 3)]
        for _ in range(n - 1):
            D = unit(D + g.normal(0, wander, 3) + [0, 0, 0.07 if level else 0.12])
            P.append(P[-1] + D * step)
        P = np.array(P)
        r1 = r0 * (0.62 if level == 0 else 0.35)
        radii = r0 + (r1 - r0) * np.linspace(0, 1, n)
        if level == 0:
            radii = radii + r0 * 0.75 * np.exp(-np.linspace(0, length, n) / 0.32)
        keep = np.unique(np.linspace(0, n - 1, (a.pick(9, 6, 5) if level < 2 else a.pick(5, 3, 2))).round().astype(int))
        if len(keep) > 1:
            tube(a, P[keep], radii[keep], "BarkZelkova", key, a.pick((22, 11, 6, 4), (12, 7, 4, 3), (7, 4, 3, 3))[min(level, 3)], (0.05 if level == 0 else 0.012) if level < 2 else 0.0, caps=(False, level < 2), tone=0.5)
        if level == 0:
            a.ucx_beam(P[0], P[len(P) // 2], r0 * 1.1)
            a.ucx_beam(P[len(P) // 2], P[-1], r0 * 0.85)
        if level >= 2:
            tips.append(P[1:])
        if level == 3:
            return
        for k in range((7, 7, 5)[level]):
            t = g.uniform(0.55, 1.0) if level == 0 else g.uniform(0.25, 1.0)
            q = P[0] + 0
            f = t * (n - 1)
            i = min(int(f), n - 2)
            q = P[i] + (P[i + 1] - P[i]) * (f - i)
            axis = unit(P[i + 1] - P[i])
            e1, e2 = frame(axis)
            az = 2 * math.pi * (k / (7, 7, 5)[level]) + g.uniform(-0.4, 0.4)
            open_ = g.uniform(0.55, 0.95)
            nd = axis * math.cos(open_) + (e1 * math.cos(az) + e2 * math.sin(az)) * math.sin(open_)
            grow(q, nd, np.interp(t, [0, 1], [r0, r1]) * g.uniform(0.45, 0.66), length * (g.uniform(0.95, 1.2) if level == 0 else g.uniform(0.55, 0.8)), level + 1, (key, k))

    grow((0, 0, -0.1), (0.05, 0.03, 1), 0.34, 3.6, 0, "t")
    P = np.concatenate(tips)
    g = rng(a.name, "leaves")
    n = 17000
    pick = g.integers(len(P), size=n)
    base = P[pick] + g.normal(0, 0.11, (n, 3))
    d, l, tone = g.normal(0, 1, (n, 3)) - [0, 0, 0.5], g.uniform(0.055, 0.095, n), g.random(n)
    s = a.pick(1, 3, 12)
    blades(a, base[::s], d[::s], l[::s] * a.pick(1, 1.6, 2.8), 0.034 * a.pick(1, 1.7, 3), "LeafAutumn", "leaf", 0.1, 1, tone=tone[::s])
    a.weather_moss(0.5, 1.2, 13)


def _cedar(H, bare, reach, taper, trunk, lean=0.0, gaps=0.0, stubs=14, whorls=30, clump=0.62):
    """Japanese cedar: straight fibrous trunk, short branches that sag and lift at the tip, foliage in separate billows.

    bare: height share without a crown; reach: longest branch in metres; taper: crown shape, 1 is a cone, less is rounder;
    gaps: how much of the crown has broken away. All levels share the same branches and the same billows.
    """
    def make(a):
        g = rng(a.name, "form")
        z = np.concatenate([[-0.15, 0.0, 0.25, 0.8], np.linspace(2, H, 11)])
        z = z[a.pick(slice(None), slice(None, None, 2), slice(None, None, 4))] if a.detail else z
        z = np.unique(np.r_[z, H])
        bend = lambda q: np.stack([lean * (q / H) ** 2 * H + 0.10 * np.sin(q * 0.35), 0.08 * np.cos(q * 0.28) - 0.08, q], -1)
        r_at = lambda q: trunk * (1 - np.clip(q, 0, H) / H * 0.94)
        tube(a, bend(z), r_at(z) + trunk * 0.55 * np.exp(-np.maximum(z, 0) / 0.35), "BarkCedar", "trunk", a.pick(16, 9, 6), 0.03, tone=0.45)
        a.ucx_beam(bend(np.array(0.0)), bend(np.array(H * 0.5)), trunk * 1.05)
        for k in range(a.pick(stubs, stubs // 2, 0)):       # dead stubs below the crown
            q, t = g.uniform(0.12, max(bare, 0.14)) * H, g.uniform(0, 2 * math.pi)
            p, d = bend(np.array(q)), np.array([math.cos(t), math.sin(t), g.uniform(-0.25, 0.1)])
            l = g.uniform(0.12, 0.55)
            tube(a, np.array([p, p + d * l * 0.5, p + d * l + [0, 0, g.uniform(-0.2, 0.08) * l]]), [0.018, 0.012, 0.004], "BarkCedar", ("stub", k), 4, tone=0.15)
        base, aim, face, size, tone, cell = [], [], [], [], [], []
        g = rng(a.name, "crown")
        for k in range(whorls * 3):
            f = (k // 3 + g.uniform(-0.4, 0.4)) / (whorls - 1)
            f = min(max(f, 0.0), 1.0)
            t = k * 2.399 + g.uniform(-0.45, 0.45)
            out = np.array([math.cos(t), math.sin(t), 0.0])
            hole = noise(np.array([math.cos(t) * 1.3, math.sin(t) * 1.3, f * 5.0]), 1.0, 7 + int(H)) < -0.30 + 0.62 * gaps - 0.30
            shape = float(smoothstep(-0.05, 0.16, np.array(f))) * (1 - f ** (1.6 / taper)) ** (0.55 + 0.45 * taper)
            l = (reach * shape + 0.22) * g.uniform(0.72, 1.18)
            draws = g.random((14, 8, 9))                      # drawn for every branch, so that a gap moves nothing else
            if hole and f < 0.9:
                continue
            p0 = bend(np.array((bare + (0.985 - bare) * f) * H))
            u = np.linspace(0, 1, 5)
            sag, lift = g.uniform(0.10, 0.30), g.uniform(0.12, 0.28)
            path = p0 + out * (l * u)[:, None] + np.array([0, 0, 1.0]) * (l * (0.12 * u - (sag + 0.12) * u ** 1.5 + lift * u ** 4))[:, None]
            if a.detail < 2:
                tube(a, path[::a.pick(1, 2)], np.linspace(0.012 + 0.016 * l, 0.007, 5)[::a.pick(1, 2)], "BarkCedar", ("branch", k), a.pick(5, 3), caps=(False, False), tone=0.2)
            count = max(1, int(round(l / (clump * 0.58))))
            for c in range(min(count, 14)):
                s = 1.0 if count == 1 else 0.22 + 0.80 * c / (count - 1)
                q = np.array([np.interp(s, u, path[:, i]) for i in range(3)])
                fan = a.pick(7, 4, 2)
                for m in range(fan):
                    x = draws[c, m]
                    swing = 2 * math.pi * (m / fan + 0.15 * x[0])
                    side = np.array([-out[1], out[0], 0])
                    d = out * (0.55 + 0.6 * s) + side * math.cos(swing) * 0.85 + np.array([0, 0, 1]) * (0.42 + 0.60 * math.sin(swing) + 0.25 * f)
                    base.append(q - unit(d) * clump * 0.16 + (x[1:4] - 0.5) * clump * 0.35 + side * math.cos(swing) * clump * 0.12)
                    aim.append(d)
                    face.append(np.array([0, 0, 1.0]) + out * 0.7 + (x[4:7] - 0.5) * 1.1)
                    size.append(clump * (0.92 + 0.45 * x[7]) * (0.78 + 0.22 * shape))
                    tone.append(0.12 + 0.52 * s + 0.16 * x[8] + 0.12 * math.sin(swing))
                    cell.append(int(x[0] * 4) % 4)
        for m in range(a.pick(9, 6, 4)):                       # the leader shoot closes the top
            t = m * 2.399
            base.append(bend(np.array(H * (0.972 + 0.003 * m))))
            aim.append(np.array([0.30 * math.cos(t), 0.30 * math.sin(t), 1.0]))
            face.append(np.array([math.cos(t), math.sin(t), 0.2]))
            size.append(clump * 1.25)
            tone.append(0.75)
            cell.append(m % 4)
        size = np.array(size) * a.pick(1.0, 1.26, 1.62)
        cards(a, np.array(base), np.array(aim), np.array(face), size, size * a.pick(0.98, 1.05, 1.15), np.array(cell), "LeafCedar", 0.16, a.pick(2, 1, 1), tone=np.clip(tone, 0, 1))
    return make


KIT = {
    # name: (function, triangle budget for LOD0, pivot description, further manifest entries).
    # passage: "open" for modules that the player walks through along Y, "shut" for those that must stop him.
    "SM_MinkaPost_A": (minka_post, 3000, "post centre on the ground"),
    "SM_MinkaBeam_A": (minka_beam, 1000, "post centre on the ground; the beam runs along +X at 2.31-2.49 m"),
    "SM_MinkaWallMud_A": (minka_wall_mud, 14000, "left post centre on the ground, outside faces -Y"),
    "SM_MinkaWallBoard_A": (minka_wall_board, 16000, "left post centre on the ground, outside faces -Y"),
    "SM_MinkaWallWindow_A": (minka_wall_window, 14000, "left post centre on the ground, outside faces -Y"),
    "SM_MinkaDoor_A": (minka_door, 14000, "left post centre on the ground, outside faces -Y; the open leaves reach 0.3 m behind the bay on the left, so not for the first bay of a wall",
                       dict(passage="open")),
    "SM_MinkaDoor_B": (minka_door_shut, 14000, "left post centre on the ground, outside faces -Y", dict(passage="shut")),
    "SM_MinkaEngawa_A": (minka_engawa, 8000, "wall line on the ground, the deck extends to -Y"),
    "SM_MinkaRoofMid_A": (minka_roof_mid, 30000, "ridge line at wall plate height (2.49 m), runs along +X"),
    "SM_MinkaRoofEnd_A": (minka_roof_end, 45000, "ridge end at wall plate height (2.49 m), hip falls to +X"),
    "SM_MinkaRuinBurnt_A": (minka_ruin, 45000, "centre on the ground"),
    "SM_FenceBamboo_A": (fence_bamboo, 24000, "post on the ground, runs along +X"),
    "SM_WellStone_A": (well_stone, 30000, "well centre on the ground"),
    "SM_JizoStatue_A": (jizo_statue, 16000, "centre on the ground, faces -Y"),
    "SM_WoodBucket_A": (bucket, 8000, "centre of the base"),
    "SM_RiceBale_A": (rice_bale, 16000, "centre on the ground, lies along X"),
    "SM_TempleGate_A": (temple_gate, 60000, "threshold centre on the ground, passage along Y", dict(passage="open")),
    "SM_FerryLanding_A": (ferry_landing, 40000, "shore end at deck height, runs along +X"),
    "SM_FerryBoat_A": (ferry_boat, 20000, "amidships on the bottom, bow to +X"),
    "SM_RiceClump_A": (rice_clump, 2000, "root centre"),
    "SM_RiceStubble_A": (rice_stubble, 400, "root centre"),
    "SM_GrassTuft_A": (grass_tuft, 1500, "root centre"),
    "SM_GrassSusuki_A": (susuki, 6000, "root centre"),
    "SM_StrawLitter_A": (straw_litter, 2500, "patch centre on the ground"),
    "SM_RockRiver_A": (_rock((1.5, 1.1, 0.85)), 8000, "centre on the ground"),
    "SM_RockRiver_B": (_rock((0.9, 0.7, 0.42)), 8000, "centre on the ground"),
    "SM_RockRiver_C": (_rock((2.6, 1.7, 1.9), cuts=14, rough=0.12), 8000, "centre on the ground"),
    "SM_TreeZelkova_A": (tree_zelkova, 90000, "trunk centre on the ground"),
    "SM_TreeCedar_A": (_cedar(17.0, 0.32, 2.35, 0.85, 0.22, whorls=44, clump=0.52), 45000, "trunk centre on the ground"),
    "SM_TreeCedar_B": (_cedar(21.0, 0.44, 2.6, 0.55, 0.30, lean=0.030, gaps=0.55, stubs=20, whorls=42, clump=0.58), 45000, "trunk centre on the ground"),
    "SM_TreeCedar_C": (_cedar(10.5, 0.06, 2.1, 1.05, 0.14, lean=-0.02, gaps=0.0, stubs=4, whorls=38, clump=0.48), 45000, "trunk centre on the ground"),
}
