"""What the people of chapter 3 wear and carry: sashes with long ends, a kerchief tied under the chin, a skirt of straw, radishes, an iron
plate on the forehead, bags, aprons and papers of the castle town.

The same rules as in character_wear.py: the player's measures, and stiff parts inside `asset.rigid(...)`. Nobody here wears a crest.
"""
import json
import math
from pathlib import Path

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

import character_wear as wear
from character_head import BAND
from character_wear import plate
from hata_mesh import TILES, blades, catmull, fbm, frame, layout, noise, rng, rope, smoothstep, tube, unit

ROOT = Path(__file__).resolve().parents[2]


# At the waist ----------------------------------------------------------------------------------------------------------------
def knot(asset, at, mat, size=1.0, way=(0, 1.0, 0), lean=0.0, tone=0.45, dirt=0.25):
    """An overhand knot of broad cloth: two strands wound round each other, `way` is the side it is seen from."""
    n = unit(np.asarray(way, float))
    across = unit(np.cross([0, 0, 1.0], n))
    up = np.cross(n, across)
    c, s_ = math.cos(lean), math.sin(lean)
    across, up = across * c + up * s_, up * c - across * s_
    q = np.linspace(0, 1, 13)
    first = len(asset.V)
    for s in (-1, 1):
        P = np.stack([s * (-0.030 + 0.060 * q), 0.004 + s * 0.008 * np.cos(math.pi * q) + 0.011 * np.sin(math.pi * q), -0.006 * np.cos(math.pi * q) * s + 0.008 * np.sin(2 * math.pi * q)], -1) * size
        tube(asset, np.asarray(at, float) + P[:, :1] * across + P[:, 1:2] * n + P[:, 2:] * up, 0.0135 * size * np.interp(q, [0, 0.3, 0.7, 1], [0.75, 1.05, 1.05, 0.75]), mat, ("sashknot", s, round(float(at[0]), 3)), 9, squash=0.72, tone=tone + 0.08 * s, dirt=dirt)
    asset.off_the_arm(first)


def on_back(tree, along, z, way=(0, 1.0, 0)):
    """The point of the clothes at height z that one touches from outside, from behind or from the side that `way` names."""
    way = np.asarray(way, float)
    side = np.array([way[1], -way[0], 0.0]) if abs(way[1]) > 0.5 else np.array([0, 1.0, 0])
    hit = tree.ray_cast(Vector(way * 0.7 + side * along + [0, 0, z]), Vector(-way))[0]
    return np.array(hit) + way * 0.004


def trunk_of(asset):
    """The clothes without the sleeves and without what is stiff."""
    where = np.concatenate([[0], np.cumsum([len(v) for v in asset.V])])
    keep = np.concatenate(asset.piece) == 0
    for k, (beside, _) in asset.pattern.items():
        keep[where[k]:where[k + 1]] &= beside < 0.004
    return BVHTree.FromPolygons(np.concatenate(asset.V).tolist(), [f for f in asset.faces if keep[list(f)].all()])


def closed_sides(asset, mat, low=0.95, top=1.255):
    """The sides of the robe from below the sash up to the armpit once more, as cloth that goes with the trunk and never with the arm. Between the
    front and the back a robe with wide sleeves has nothing there but the mouth of the sleeve. When both hands go forward, the lower corner of
    the sleeve is drawn straight through the ribs, and beside the front one looks into a hole. It is as clean and as faded as the robe beside it,
    because there the two go through each other."""
    tree, c = trunk_of(asset), np.array([0.0, -0.005])
    near = [(p, m) for k in asset.pattern for p, m in zip(asset.V[k], asset.mask[k])]
    robe = KDTree(len(near))
    for i, (p, _) in enumerate(near):
        robe.insert(p, i)
    robe.balance()
    phi, z = np.radians(np.linspace(-78, 78, 19)), np.linspace(low, top, 15)
    for s in (-1, 1):
        r = np.full((len(phi), len(z)), np.nan)
        for i, j in np.ndindex(r.shape):
            way = Vector((s * math.cos(phi[i]), math.sin(phi[i]), 0))
            far = 0.05
            while True:
                hit = tree.ray_cast(Vector((*c, z[j])) + way * far, way, 0.235 - far)[3]
                if hit is None:
                    break
                far += hit + 1e-4
                r[i, j] = far
        for j in range(len(z)):
            good = np.isfinite(r[:, j])
            r[:, j] = np.interp(phi, phi[good], r[good, j])
        for j in range(1, len(z)):                          # narrower towards the armpit, never wider than below
            r[:, j] = np.minimum(r[:, j], r[:, j - 1] + 0.004)
        r = np.minimum(r, 0.182 / np.maximum(np.cos(phi), 0.2)[:, None])
        for _ in range(3):
            r[1:-1] = (r[:-2] + 2 * r[1:-1] + r[2:]) / 4
            r[:, 1:-1] = (r[:, :-2] + 2 * r[:, 1:-1] + r[:, 2:]) / 4
        # Well below the robe where there is one, and its edges deeper still: it is to be seen only where the robe has gone.
        r = r - 0.0070 - 0.014 * smoothstep(math.radians(48), math.radians(76), np.abs(phi))[:, None] - 0.022 * smoothstep(top - 0.055, top, z)[None]
        out = np.stack([s * np.cos(phi), np.sin(phi), 0 * phi], -1)
        G = np.stack(np.broadcast_arrays(c[0] + out[:, :1] * r, c[1] + out[:, 1:2] * r, z[None]), -1)
        look = np.array([np.mean([near[i][1] for _, i, _ in robe.find_n(p, 8)], axis=0) for p in G.reshape(-1, 3)]).reshape(*G.shape)
        first = len(asset.V)
        wear.sheet(asset, G, np.stack(np.broadcast_arrays(phi[:, None] * 0.19, z[None]), -1) / TILES[layout(mat)], mat, np.broadcast_to(out[:, None], G.shape), tone=look[..., 2], dirt=look[..., 0])
        asset.hang[first], asset.laid[first] = np.ones(len(asset.V[first])), -1.0


def tasuki(asset, mat, width, low=1.105, tone=0.4):
    """The cord that ties the sleeves back at work: one loop round each shoulder, crossed behind. Under the arm there is no trunk of the robe but
    only the mouth of the sleeve, so the loops pass below the sleeve, at the height `low`, and nowhere does an end show. They lie on the
    trunk alone and go with it, whatever the arms do."""
    tree = trunk_of(asset)
    for s in (-1, 1):
        first = len(asset.V)
        path = [(0, 0.125, 1.245), (s * 0.072, 0.115, 1.318), (s * 0.118, 0.045, 1.392), (s * 0.126, -0.045, 1.368), (s * 0.146, -0.100, 1.262), (s * 0.176, -0.070, low + 0.045), (s * 0.186, 0.005, low), (s * 0.146, 0.085, low + 0.040), (0, 0.125, 1.245)]
        wear.stole(asset, tree, path, width, mat, 0.0045 + 0.0015 * s, 0.0036, 4, 5, key=("tasuki", s), tone=tone, over=0.060, ripple=0.0008)
        asset.off_the_arm(first)


def sash_end(asset, tree, x, top, length, width, mat, key, behind=True, drift=0.0, lift=0.012, tone=0.5, dirt=0.25, name=None, flare=1.25, hips=None):
    """One end of a sash that hangs down over the trousers, in front or `behind`. It moves with the cloth it lies on. `name`: strokes of a
    character that somebody has written on it. `hips`: share of its lower half that hangs from the hips and not on the leg; it does not bend with the
    knee. Returns the grid, rows from the top."""
    rows, cols = max(6, int(length / 0.026)), 7
    v, u = np.linspace(0, 1, rows)[:, None], np.linspace(-0.5, 0.5, cols)[None]
    sign = 1.0 if behind else -1.0
    wave = noise(np.stack(np.broadcast_arrays(3.1 * v, 0 * u + rng(asset.name, key).uniform(0, 9), 0 * v), -1), 1.0, 4)
    X = x + drift * v ** 1.3 + u * width * (0.72 + (flare - 0.72) * smoothstep(0, 0.35, v)) + 0.012 * wave * v
    Z = top - length * v + 0.006 * np.cos(u * 2 * math.pi) * v
    X, Z = np.broadcast_arrays(X, Z)
    Y = np.full(X.shape, np.nan)
    for i in np.ndindex(X.shape):
        hit = tree.ray_cast(Vector((X[i], 0.7 * sign, Z[i])), Vector((0, -sign, 0)))[0]
        if hit is not None:
            Y[i] = hit[1] * sign
    Y = np.where(np.isfinite(Y), Y, np.nanmax(Y))
    Y = np.maximum(Y, np.nanmax(Y, axis=1, keepdims=True) - 0.022)
    fall = np.maximum.accumulate(Y, axis=0)                 # plumb below what bulges above, but it settles against the folds again
    Y = np.maximum(Y, fall * 0.55 + Y * 0.45)
    for _ in range(5):
        Y[1:-1] = np.maximum(Y[1:-1], (Y[:-2] + Y[2:]) / 2) * 0.6 + 0.4 * (Y[:-2] + 2 * Y[1:-1] + Y[2:]) / 4
    fold = 0.006 * np.sin(u * 7.5 + 2.4 * v + 1.0) * smoothstep(0.02, 0.25, v) + 0.0045 * np.cos(9.0 * v + 5 * u)
    G = np.stack([X, sign * (Y + lift + fold), Z], -1)
    first = len(asset.V)
    uv = np.stack(np.broadcast_arrays(u * width, v * length), -1) / TILES[layout(mat)]
    plate(asset, G, 0.0032, uv, mat, np.broadcast_to([0.0, sign, 0.0], G.shape), tone=np.clip(tone + 0.25 * np.abs(2 * u) ** 6 + 0.25 * fbm(G, 14.0, 3, 3), 0, 1), dirt=np.clip(dirt + 0.35 * fbm(G, 7.0, 3, 6) + 0.30 * v ** 3, 0, 0.8))
    asset.laid[first] = 0.060
    asset.off_the_arm(first)
    if name:
        written(asset, G, sign, name, (0.80, 0.0), width * 0.86, mat)
    if hips is not None:
        for k in range(first, len(asset.V)):
            share = hips + (1 - hips) * smoothstep(0.45 if hips > 0.3 else 0.14, 0.0, (top - asset.V[k][:, 2]) / length)
            asset.given[k] = {None: 1 - share, "pelvis": share}
    return G


def strokes_of(character):
    data = json.loads((ROOT / "Content" / "Data" / "story" / "strokes.json").read_text(encoding="utf-8"))
    return [np.array(s, float) for c in data["characters"] if c["char"] == character for s in c["strokes"]]


def written(asset, G, sign, character, at, size, below, mat="ClothBlack"):
    """Brush strokes on a hanging strip: `at` is the place of the middle (share of the length, share of the width)."""
    rows, cols = G.shape[:2]
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(G[:, cols // 2], axis=0), axis=1))])
    broad = np.linalg.norm(G[-2, -1] - G[-2, 0])

    def on(p):
        """Page (0..1, y down) to the cloth."""
        j = np.clip((((p[:, 0] - 0.5) * size) / broad + 0.5 + at[1]) * (cols - 1), 0, cols - 1.001)
        i = np.clip(np.interp(run[-1] * at[0] + (p[:, 1] - 0.5) * size, run, np.arange(rows)), 0, rows - 1.001)
        a, b, f, g = i.astype(int), j.astype(int), (i % 1)[:, None], (j % 1)[:, None]
        return (G[a, b] * (1 - f) + G[a + 1, b] * f) * (1 - g) + (G[a, b + 1] * (1 - f) + G[a + 1, b + 1] * f) * g

    for k, stroke in enumerate(strokes_of(character)):
        P, w = stroke[:, :2], stroke[:, 2:]
        if sign > 0:
            P = np.stack([1 - P[:, 0], P[:, 1]], -1)            # seen from behind, left and right are exchanged
        t = unit(np.gradient(P, axis=0))
        side = np.stack([-t[:, 1], t[:, 0]], -1)
        S = np.stack([on(P + side * w * 0.62), on(P - side * w * 0.62)], 1) + np.array([0, sign * 0.0027, 0])
        first = len(asset.V)
        wear.sheet(asset, S, np.stack(np.broadcast_arrays(np.linspace(0, .3, len(P))[:, None], np.array([[0, .04]])), -1), mat, np.broadcast_to([0, sign, 0.0], S.shape), tone=0.15)
        asset.laid[first] = 0.060
        asset.off_the_arm(first)


def frayed(asset, me, mat, count=160, key="hemfray"):
    """Loose threads along the lower edge of trousers."""
    r = rng(asset.name, key)
    e = {}
    for p in me.polygons:
        for a, b in p.edge_keys:
            e[a, b] = e.get((a, b), 0) + 1
    V = wear.coords(me)
    rim = np.array([k for k, c in e.items() if c == 1 and max(V[k[0], 2], V[k[1], 2]) < 0.45])
    pick = rim[r.integers(len(rim), size=count)]
    root = V[pick[:, 0]] + (V[pick[:, 1]] - V[pick[:, 0]]) * r.random((count, 1))
    blades(asset, root, np.array([0, 0, -1.0]) + r.normal(0, 0.25, (count, 3)), r.gamma(2.2, 0.0055, count) + 0.003, 0.0014, mat, key, 0.05, 1, tone=0.7)


def straw_skirt(asset, tree, waist=0.955, length=0.40, count=2300, key="koshimino"):
    """Rice straw knotted to a rope and tied round the hips: what fishermen and people who kneel in wet fields wear. It stands off
    a little, and that is his outline; more than this and it is a fan when he crouches or lies on his back."""
    r = rng(asset.name, key)
    th = np.linspace(0, 2 * math.pi, 61)
    c = np.array([0.0, -0.005, waist])
    ring = []
    for t in th:                    # from inside to outside, because from outside a ray meets the hands first
        d = Vector((math.cos(t), math.sin(t), 0))
        far, start = 0.12, 0.05
        while True:
            hit = tree.ray_cast(Vector(c) + d * start, d, 0.225 - start)[3]
            if hit is None:
                break
            far = start = start + hit + 0.0005
        ring.append(far)
    ring = np.array(ring)
    for _ in range(4):
        ring[1:-1] = np.maximum(ring[1:-1], (ring[:-2] + ring[2:]) / 2)
    # Three layers of bundles; every bundle is thrown over the rope and spreads downwards.
    for layer, (share, drop, out, wide, tone) in enumerate(((0.40, 1.00, 0.010, 0.0080, 0.25), (0.35, 0.86, 0.020, 0.0066, 0.50), (0.25, 0.62, 0.028, 0.0050, 0.65))):
        n = int(count * share)
        t = r.uniform(0, 2 * math.pi, n)
        bundle = np.round(t / (2 * math.pi) * 34) / 34 * 2 * math.pi
        t = bundle + (t - bundle) * 0.75
        base = np.interp(t % (2 * math.pi), th, ring) + out
        d = np.stack([np.cos(t), np.sin(t), 0 * t], -1)
        k = 6
        s = np.linspace(0, 1, k)[None]
        L = length * drop * r.uniform(0.72, 1.06, n)
        flare = (0.030 + 0.016 * layer + 0.014 * r.normal(0, 1, n))[:, None] * s ** 0.8
        spread = t[:, None] + (r.normal(0, 0.055, n))[:, None] * s
        D = np.stack([np.cos(spread), np.sin(spread), 0 * spread], -1)
        P = c + D * (base[:, None] + flare)[..., None] + np.array([0, 0, 1.0]) * (0.012 * (1 - layer) - L[:, None] * s * (1 - 0.06 * s))[..., None]
        side = unit(np.cross(D, [0, 0, 1.0]) + 0.35 * r.normal(size=(n, 1, 3)))
        w = (wide * r.uniform(0.7, 1.3, n))[:, None, None] * np.interp(s, [0, 0.7, 1], [0.8, 1.0, 0.25])[..., None] / 2
        V = np.stack([P - side * w, P + side * w], 2).reshape(-1, 3)
        i, j = np.meshgrid(np.arange(n), np.arange(k - 1), indexing="ij")
        o = i * k * 2 + j * 2
        F = np.stack([o, o + 1, o + 3, o + 2], -1).reshape(-1, 4)
        u0 = r.random(n)
        uv = np.stack([np.broadcast_to(np.stack([u0, u0 + 0.02], -1)[:, None], (n, k, 2)), np.broadcast_to((s * L[:, None] / TILES["ThatchCut"])[..., None], (n, k, 2))], -1).reshape(-1, 2)
        first = len(asset.V)
        wet = np.clip(0.10 + 0.55 * s ** 2 + r.uniform(-0.1, 0.2, (n, 1)), 0, 0.85)
        asset.add(V, F, uv[F.reshape(-1)], "StrawGold", tone=np.repeat(np.clip(tone + r.uniform(-0.25, 0.25, n), 0, 1), k * 2), dirt=np.repeat(wet.reshape(-1), 2))
        asset.hang[first] = np.ones(len(V))         # the hands hang beside it, and it must not follow them
    for h, rr in ((0.010, 0.0085), (-0.012, 0.0070), (-0.034, 0.0048)):
        R = np.stack([np.cos(th) * (ring + 0.032), np.sin(th) * (ring + 0.032), 0 * th + h], -1) + c
        R[-1] = R[0]
        first = len(asset.V)
        rope(asset, R, rr, ("skirtrope", h), smooth=False, caps=(False, False), tone=0.45, dirt=0.4)
        asset.hang.update({k: np.ones(len(asset.V[k])) for k in range(first, len(asset.V))})
    return ring


def radishes(asset, at=(-0.055, 0.165, 0.985), count=2):
    """Two long white radishes with their leaves, pushed through the rope behind him: what he says he lives on."""
    with asset.rigid(pelvis=0.75, spine_01=0.25):
        g = rng(asset.name, "radish")
        for k in range(count):
            a = np.asarray(at, float) + [0.052 * k, 0.012 * (k % 2), -0.012 * k]
            down = unit(np.array([0.34 - 0.30 * k, 0.16, -1.0]))
            s = np.linspace(0, 1, 13)
            L = 0.27 - 0.03 * k
            r = 0.031 * np.interp(s, [0, 0.03, 0.10, 0.45, 0.80, 0.94, 1.0], [0.35, 0.72, 0.92, 1.0, 0.74, 0.34, 0.06])
            bend = np.array([0.02, -0.03, 0])
            P = a + down * (L * (s - 0.18))[:, None] + bend * (s ** 2)[:, None]
            green = np.clip(1.0 - s * 7, 0, 1)
            tube(asset, P, r, "Bone", ("radish", k), 12, 0.0012, tone=np.repeat(0.30 - 0.12 * green, 12), dirt=np.repeat(np.clip(0.54 + 0.36 * s ** 2 + 0.14 * np.sin(17 * s), 0, 0.85), 12))
            tube(asset, [P[-1], P[-1] + down * 0.045 + [0.01, 0, 0]], [0.0022, 0.0006], "Bone", ("root", k), 5, tone=0.25, dirt=0.75)
            for j in range(9):
                q = g.uniform(0, 2 * math.pi)
                e1, e2 = frame(down)
                way = unit(-down * g.uniform(0.7, 1.1) + (math.cos(q) * e1 + math.sin(q) * e2) * 0.55)
                t = np.linspace(0, 1, 7)[:, None]
                C = P[0] + way * t * g.uniform(0.13, 0.20) + np.array([0, 0.03, -0.11]) * t ** 2.2
                side = unit(np.cross(way, [0, 1.0, 0.2]))
                w = (0.004 + 0.020 * np.sin(np.clip(t * 1.05 - 0.15, 0, 1) * math.pi) ** 0.8) * (1 + 0.25 * np.sin(t * 40 + j))
                G = np.stack([C - side * w, C + [0, 0, 0.004], C + side * w], 1)
                plate(asset, G, 0.0014, np.stack(np.broadcast_arrays(np.array([[0, .06, .12]]), t * 0.5), -1), "ClothLeaf", np.broadcast_to([0, 0.6, 0.6], G.shape), tone=g.uniform(0.55, 1.0))


# On the head -------------------------------------------------------------------------------------------------------------------
def cheek_cloth(asset, face, mat="HempPale", brow=21.0, ends=(0.085, 0.060)):
    """Hokkamuri: a hand towel over the crown and both cheeks, knotted under the chin. Farmers wear it against the sun, and he because it
    leaves little of a face."""
    c = np.array([0.0, -0.015, 1.547])
    rows, cols = 45, 27                  # along the edge round the face from the chin over the brow to the chin; from there to the nape
    s = np.linspace(0, 1, rows)
    edge_az = np.interp(s, [0, 0.10, 0.24, 0.36, 0.50], [9, 34, 61, 56, 0])
    edge_el = np.interp(s, [0, 0.10, 0.24, 0.36, 0.50], [-66, -47, -16, 11, brow])
    back_az = np.interp(s, [0, 0.10, 0.24, 0.36, 0.50], [40, 74, 112, 150, 180])
    back_el = np.interp(s, [0, 0.10, 0.24, 0.36, 0.50], [-68, -58, -52, -55, -58])
    half = s <= 0.5
    for v in (edge_az, edge_el, back_az, back_el):
        v[~half] = np.interp(1 - s[~half], s[half], v[half])
        for _ in range(3):
            v[1:-1] = (v[:-2] + 2 * v[1:-1] + v[2:]) / 4
    side = np.where(s < 0.5, 1.0, -1.0)
    side[rows // 2] = 1.0

    def way(az, el, sg):
        a, e = np.radians(az), np.radians(el)
        return np.stack([sg * np.sin(a) * np.cos(e), -np.cos(a) * np.cos(e), np.sin(e)], -1)

    # From the brow to the nape it goes over the crown and not the short way through the chin, therefore a third row between the two.
    mid_az = np.interp(s, [0, 0.10, 0.24, 0.36, 0.50], [24, 53, 87, 108, 176])
    mid_el = np.interp(s, [0, 0.10, 0.24, 0.36, 0.50], [-68, -51, -14, 40, 84])
    for v in (mid_az, mid_el):
        v[~half] = np.interp(1 - s[~half], s[half], v[half])
    A, B, M = way(edge_az, edge_el, side), way(back_az, back_el, side), way(mid_az, mid_el, side)
    A[rows // 2, 0] = B[rows // 2, 0] = M[rows // 2, 0] = 0
    f = np.linspace(0, 1, cols)
    D = np.empty((rows, cols, 3))
    for i in range(rows):
        for part, P, Q, g in ((f <= 0.5, A[i], M[i], f * 2), (f > 0.5, M[i], B[i], f * 2 - 1)):
            w = max(math.acos(np.clip(P @ Q, -1, 1)), 1e-3)
            D[i, part] = (np.sin((1 - g[part])[:, None] * w) * P + np.sin(g[part][:, None] * w) * Q) / math.sin(w)
    for _ in range(4):
        D[1:-1] = unit(D[:-2] + 2 * D[1:-1] + D[2:])
        D[:, 1:-1] = unit(D[:, :-2] + 2 * D[:, 1:-1] + D[:, 2:])
    skin = np.linalg.norm(face.cast(c, D.reshape(-1, 3)) - c, axis=1).reshape(rows, cols)
    egg = 1 / np.linalg.norm(D * [1 / 0.0885, 1 / 0.1085, 1 / 0.1060], axis=-1)
    skin = np.where(D[..., 2] > -0.55, np.minimum(skin, 0.142), np.minimum(skin, 0.128))
    r_ = np.maximum(skin, egg * np.where(D[..., 2] > 0, 1.0, 0.9))
    for _ in range(3):                                          # cloth spans over the ears
        r_[1:-1] = np.maximum(r_[1:-1], (r_[:-2] + r_[2:]) / 2)
        r_[:, 1:-1] = np.maximum(r_[:, 1:-1], (r_[:, :-2] + r_[:, 2:]) / 2)
    ring = np.stack([D[..., 0] * 3.2, D[..., 1] * 3.2, D[..., 2] * 3.2], -1)
    chin = np.array([0.0, -0.066, 1.418]) - c
    to_chin = np.arccos(np.clip(D @ unit(chin), -1, 1))
    rays = noise(np.stack([np.arctan2(D[..., 0], -D[..., 1]) * 4.4, 0.7 * to_chin, 0 * to_chin], -1), 1.0, 12)
    crease = np.clip(1.9 * np.abs(rays) ** 0.6 - 0.75, -0.6, 1)      # folds that run from the knot over both cheeks: flat between, sharp on the ridge
    r_ = r_ + 0.0075 + 0.0085 * noise(ring, 1.0, 6) * smoothstep(0, 0.25, f)[None] + 0.0135 * crease * smoothstep(3.5, 1.2, to_chin) + (0.016 + 0.014 * noise(np.stack([s * 11, 0 * s, 0 * s], -1), 1.0, 9)[:, None]) * smoothstep(0.70, 1.0, f)[None]
    G = c + D * r_[..., None]
    G[1:-1, 1:-1] = (G[:-2, 1:-1] + G[2:, 1:-1] + G[1:-1, :-2] + G[1:-1, 2:] + 4 * G[1:-1, 1:-1]) / 8
    # Below the jaw both sides run together into the knot.
    at = (G[0, 0] + G[-1, 0]) / 2 + [0, -0.010, -0.013]
    gather, rim = [], G[:, 0].copy()
    for end in (G[0], G[-1]):
        w = np.linspace(0, 1, 6)[1:, None, None]
        into = at + unit(end - at) * 0.007 + np.array([0, 0, 0.010]) * (0.5 - f)[:, None]
        P = end[None] * (1 - w) + into[None] * w
        P = P + np.array([0, -0.30, -1.0]) * (0.0045 * np.sin(f * 21)[None, :, None] * np.sin(math.pi * np.minimum(w + 0.25, 1)))
        gather.append(np.where(w < 0.95, face.push_out(P.reshape(-1, 3), 0.0055).reshape(P.shape), P))
    G = np.concatenate([gather[0][::-1], G, gather[1]])
    more = np.arange(1, 6) * (s[1] - s[0])
    s, D = np.concatenate([-more[::-1], s, 1 + more]), np.concatenate([unit(gather[0][::-1] - c), D, unit(gather[1] - c)])
    crease = np.concatenate([np.repeat(crease[:1], 5, 0), crease, np.repeat(crease[-1:], 5, 0)])
    uv = np.stack(np.broadcast_arrays(s[:, None] * 0.55, f[None] * 0.34), -1) / TILES[layout(mat)]
    plate(asset, G, 0.0030, uv, mat, D, tone=np.clip(0.22 + 0.28 * crease + 0.25 * fbm(G, 12.0, 3, 4), 0, 1), dirt=np.clip(0.30 + 0.45 * fbm(G, 9.0, 3, 5) + 0.2 * smoothstep(0.75, 1.0, f)[None], 0, 0.8))
    tube(asset, catmull(rim + D[5:-5, 0] * 0.0015, 2), 0.0042, mat, "browhem", 7, squash=0.7, tone=0.30, dirt=0.45)
    tube(asset, catmull(G[:, -1], 2), 0.0028, mat, "napehem", 6, tone=0.35, dirt=0.45)
    knot(asset, at + [0, -0.004, 0], mat, 0.62, way=(0, -1.0, -0.25), tone=0.28, dirt=0.45)
    for sg, length in zip((-1, 1), ends):                       # both ends come out of the knot, folded lengthwise, and fall over the throat
        e = np.linspace(0, 1, 9)[:, None]
        q = np.linspace(-1, 1, 7)[None]
        w = q * (0.0055 + 0.0150 * smoothstep(0, 0.7, e))
        out = sg * (0.008 + 0.030 * np.sin(math.pi / 2 * np.minimum(1, 1.5 * e)) + 0.006 * e)
        T = np.stack(np.broadcast_arrays(out + w, -0.012 - 0.010 * np.sin(math.pi * np.minimum(1, 1.4 * e)) - (0.0085 * (1 - np.abs(q)) + 0.0030 * np.sin(5 * q + 3 * e)) * smoothstep(0, 0.3, e), 0.004 * np.sin(math.pi * e) - length * e ** 1.5 - 0.010 * np.abs(q) * e), -1) + at
        plate(asset, T, 0.0026, np.stack(np.broadcast_arrays(w, length * e), -1) / TILES[layout(mat)], mat, np.broadcast_to([0, -1.0, 0], T.shape), tone=0.20 + 0.22 * (1 - np.abs(q)) + 0 * e, dirt=0.45)
    return G


def forehead_plate(asset, face, mat="IronForged", height=0.036, half=0.62):
    """Hachigane: a bent strip of iron, sewn on a headband by its four corners."""
    c = np.array([0.0, -0.015, 1.547])
    t = np.linspace(-half, half, 15)
    middle = math.degrees(math.atan(BAND))
    e = np.radians(np.linspace(middle - 7.0, middle + 7.5, 6))
    D = np.array([[(math.sin(a) * math.cos(b), -math.cos(a) * math.cos(b), math.sin(b)) for b in e] for a in t])
    r_ = np.linalg.norm(face.cast(c, D.reshape(-1, 3)) - c, axis=1).reshape(D.shape[:2]).max(axis=1, keepdims=True)
    for _ in range(3):
        r_[1:-1] = np.maximum(r_[1:-1], (r_[:-2] + r_[2:]) / 2)
    bulge = 0.0024 * np.cos(np.linspace(-1, 1, len(e)) * math.pi / 2)[None]
    G = c + D * (r_ + 0.0115 + bulge)[..., None]
    v = np.linspace(-0.5, 0.5, len(e))
    plate(asset, G, 0.0028, np.stack(np.broadcast_arrays(t[:, None] * 0.11, v[None] * height), -1) / TILES[layout(mat)], mat, D, tone=0.45, dirt=np.clip(0.25 + 0.6 * fbm(G, 30.0, 4, 3), 0, 0.8))
    for i in (0, 7, -1):
        for j in (0, -1):
            n = D[i, j]
            tube(asset, [G[i, j] * 1.0 - n * 0.001, G[i, j] + n * 0.0030], [0.0036, 0.0020], mat, ("stud", i, j), 7, dirt=0.2)


# Mended things, and the coat of the lord --------------------------------------------------------------------------------------------
THREAD = "ThreadHemp"


def sewn(asset, touch, ends, outward, key, r):
    """One stitch between two points (x, z): it comes out of the cloth, lies on it and goes in again. A thread that somebody has twisted himself is
    nowhere equally thick, and where it goes in it pulls the cloth down with it: the mark there is wider than the thread. `touch(x, z, lift)`
    is the place on the cloth, `outward` the side it is seen from."""
    a, b = (np.asarray(e, float) for e in ends)
    way = unit(b - a)
    bow = np.array([-way[1], way[0]]) * r.normal(0, 0.0006)
    q = np.array([0.0, 0.16, 0.5, 0.84, 1.0]) if asset.detail < 1 else np.array([0.0, 0.5, 1.0])
    flat = a + (b - a) * q[:, None] + bow * np.sin(math.pi * q)[:, None]
    P = np.array([touch(x, z, h) for (x, z), h in zip(flat, 0.00075 * np.sin(math.pi * q) ** 0.6 - 0.0011 * (np.abs(2 * q - 1) > 0.99))])
    tube(asset, P, r.uniform(0.00070, 0.00098) * np.interp(q, [0, 0.3, 0.7, 1], [0.7, 1.0, 1.05, 0.7]), THREAD, ("thread", key), asset.pick(5, 3, 3), squash=0.75, tone=float(r.uniform(0.25, 0.75)), dirt=float(r.uniform(0.05, 0.45)))
    if asset.detail < 1:
        for end, sign in ((a, -1), (b, 1)):
            c = end - sign * way * 0.0002
            ring = [touch(*(c + 0.0014 * (math.cos(t) * way * 1.3 + math.sin(t) * np.array([-way[1], way[0]]))), 0.00022) for t in np.linspace(0, 2 * math.pi, 7)[:-1]]
            G = np.array([[ring[0], ring[1], ring[2]], [ring[5], ring[4], ring[3]]])
            wear.sheet(asset, G, np.zeros((2, 3, 2)), "ClothSoot", np.broadcast_to(outward, G.shape), tone=0.1)


def patched(asset, tree, corners, mat, key, behind=True, bones=None, tone=0.5):
    """A piece of other cloth on a stiff garment, sewn on by a man who sews sacks: running stitches a finger from the edge, no two alike, a second row
    where the first did not hold, and the corners caught down across. `corners` are four points (x, z) seen from the front, `bones` the weights
    of the garment below."""
    sign = 1.0 if behind else -1.0
    r = rng(asset.name, "patched", key)
    C = np.array(corners, float)
    n = asset.pick(22, 11, 6)
    u, v = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, n), indexing="ij")
    square = lambda u, v: C[0] * ((1 - u) * (1 - v))[..., None] + C[1] * (u * (1 - v))[..., None] + C[2] * (u * v)[..., None] + C[3] * ((1 - u) * v)[..., None]
    XZ = square(u, v) + 0.0035 * np.stack([noise(np.stack([u * 4, v * 4, 0 * u + k], -1), 1.0, 31 + k) for k in (0, 1)], -1)

    def below(x, z, lift):
        hit = tree.ray_cast(Vector((x, 0.7 * sign, z)), Vector((0, -sign, 0)))[0]
        return np.array([x, hit[1] + sign * lift, z])

    rim = np.minimum(np.minimum(u, 1 - u), np.minimum(v, 1 - v))
    around = np.where(np.minimum(u, 1 - u) < np.minimum(v, 1 - v), v, u + 2)
    G = np.array([below(x, z, 0.0034) for x, z in XZ.reshape(-1, 2)]).reshape(n, n, 3)
    # Its edge is turned in, thicker than the rest; along the row of stitches it is drawn down, and between two of them it stands off a little.
    turned = np.exp(-((rim - 0.03) / 0.045) ** 2)
    seam = np.exp(-((rim - 0.085) / 0.035) ** 2)
    G[..., 1] += sign * (0.0011 * turned - 0.0009 * seam + 0.0010 * noise(np.stack([u * 6, v * 6, 0 * u], -1), 1.0, 8) * np.minimum(1, rim * 8) + 0.0008 * noise(np.stack([around * 17, 0 * u, 0 * u], -1), 1.0, 9) * turned)
    pucker = np.clip(0.5 - 0.45 * seam + 0.30 * turned, 0, 1)
    with asset.rigid(**(bones or dict(spine_03=0.75, spine_02=0.25))):
        first = len(asset.V)
        plate(asset, G, 0.0022, np.stack([XZ[..., 0], XZ[..., 1]], -1) / TILES[layout(mat)], mat, np.broadcast_to([0.0, sign, 0.0], G.shape), tone=np.clip(tone - 0.5 + pucker + 0.25 * fbm(G, 14.0, 3, 5), 0, 1), dirt=np.clip(0.15 + 0.4 * fbm(G, 9.0, 3, 2) + 0.15 * turned, 0, 0.6))
        start = sum(len(v) for v in asset.V[:first])
        cloth = BVHTree.FromPolygons(asset.V[first].tolist(), [tuple(i - start for i in f) for f in asset.faces if f[0] >= start])

        def touch(x, z, lift):
            hit = cloth.ray_cast(Vector((x, 0.7 * sign, z)), Vector((0, -sign, 0)))[0]
            return below(x, z, lift) if hit is None else np.array([x, hit[1] + sign * lift, z])

        middle = C.mean(0)
        rows = [(k, 0.0062, 0.0) for k in range(4)] + [(0, 0.0128, 0.10), (1, 0.0135, 0.45)]
        for row, (k, inside, start) in enumerate(rows):
            a, b = C[k], C[(k + 1) % 4]
            along, length = unit(b - a), np.linalg.norm(b - a)
            into = np.array([-along[1], along[0]])
            into = into * np.sign(np.dot(into, middle - a))
            at, count = 0.004 + start * length, 0
            while at < length - 0.008:
                step = float(np.clip(r.gamma(9.0, 0.00078), 0.0042, 0.0125))
                p = a + along * at + into * (inside + r.normal(0, 0.0011))
                q = a + along * min(at + step, length - 0.003) + into * (inside + r.normal(0, 0.0011))
                sewn(asset, touch, (p, q), (0, sign, 0.0), (key, row, count), r)
                at += step + float(np.clip(r.gamma(5.0, 0.00095), 0.0022, 0.0095))
                count += 1
        for k in range(4):                                  # over the corner into the coat, two or three times
            out = unit(C[k] - middle)
            for j in range(3 if k % 2 else 2):
                turn = r.uniform(-0.7, 0.7)
                way = np.array([out[0] * math.cos(turn) - out[1] * math.sin(turn), out[0] * math.sin(turn) + out[1] * math.cos(turn)])
                c = C[k] - out * r.uniform(0.001, 0.006) + np.array([-out[1], out[0]]) * (j - 1) * 0.0052
                sewn(asset, touch, (c - way * r.uniform(0.0035, 0.0065), c + way * r.uniform(0.0030, 0.0055)), (0, sign, 0.0), (key, "corner", k, j), r)


def mended(asset, tree, path, key, mat, behind=True, bones=None):
    """A tear that was drawn together: the two edges stand up against each other as a welt of `mat`, and one thread goes over it, slanting, now close
    and now wide, once not deep enough and so a second time. Its end hangs where he bit it off."""
    sign = 1.0 if behind else -1.0
    r = rng(asset.name, "mended", key)
    P = catmull(np.c_[np.array(path, float), np.zeros(len(path))], asset.pick(9, 6, 3))[:, :2]
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])

    def on(x, z, lift):
        hit = tree.ray_cast(Vector((x, 0.7 * sign, z)), Vector((0, -sign, 0)))[0]
        return np.array([x, hit[1] + sign * lift, z])

    at = lambda s: np.array([np.interp(s, run, P[:, k]) for k in (0, 1)])
    T = unit(np.gradient(P, axis=0))
    side = np.stack([-T[:, 1], T[:, 0]], -1)
    wide = np.array([-0.0068, -0.0030, -0.0009, 0.0, 0.0009, 0.0030, 0.0068])
    high = np.array([0.0002, 0.0014, 0.0022, 0.0009, 0.0020, 0.0013, 0.0002])
    ends = np.minimum(1, np.minimum(run, run[-1] - run) / 0.012)[:, None]
    sway = 1 + 0.35 * noise(np.stack([run * 130, 0 * run, 0 * run], -1), 1.0, 3)[:, None]
    with asset.rigid(**(bones or dict(spine_03=0.75, spine_02=0.25))):
        W = P[:, None] + side[:, None] * (wide[None] * sway * (0.6 + 0.4 * ends))[..., None]
        G = np.array([[on(*W[i, j], 0.0009 + high[j] * ends[i, 0] * sway[i, 0]) for j in range(len(wide))] for i in range(len(P))])
        first = len(asset.V)
        wear.sheet(asset, G, np.stack([W[..., 0], W[..., 1]], -1) / TILES[layout(mat)], mat, np.broadcast_to([0.0, sign, 0.0], G.shape), tone=np.broadcast_to([0.45, 0.62, 0.55, 0.0, 0.55, 0.62, 0.45], G.shape[:2]), dirt=np.broadcast_to([0.1, 0.1, 0.2, 0.75, 0.2, 0.1, 0.1], G.shape[:2]))
        s, j = 0.004, 0
        while s < run[-1] - 0.002:
            c, d = at(s), unit(at(min(s + 0.004, run[-1])) - at(max(s - 0.004, 0)))
            across = unit(np.array([-d[1], d[0]]) + d * (0.45 + r.normal(0, 0.28)))
            left, right = (float(np.clip(r.gamma(12.0, 0.00047), 0.0036, 0.0090)) for _ in "lr")

            def touch(x, z, lift):                          # over the welt, which is highest in the middle
                far = min(abs(np.dot(np.array([x, z]) - c, np.array([-d[1], d[0]]))) / 0.0062, 1.0)
                return on(x, z, 0.0009 + 0.0017 * (1 - far) ** 0.7 + lift)

            sewn(asset, touch, (c - across * left, c + across * right), (0, sign, 0.0), (key, j), r)
            if r.random() < 0.18:                           # that one did not hold
                sewn(asset, touch, (c - across * right * 0.8 + d * 0.0016, c + across * left * 1.15 - d * 0.0012), (0, sign, 0.0), (key, j, "again"), r)
            s += float(np.clip(r.gamma(7.0, 0.00125), 0.0048, 0.0165))
            j += 1
        x, z = P[-1]
        tube(asset, np.array([on(x, z, 0.0016), on(x + 0.005, z - 0.007, 0.0026), on(x + 0.004, z - 0.017, 0.0022), on(x + 0.009, z - 0.027, 0.0030)]), [0.0007, 0.0007, 0.0006, 0.0004], THREAD, ("end", key), 4, tone=0.5, dirt=0.2)


def sleeveless_coat(asset, tree, below, mat, lining, wing=0.196, low=(0.560, 0.500)):
    """A long coat without sleeves, open in front, that an old man wears over his robe on an autumn night. It lies on the shoulders and hangs
    plumb from there; the edges in front are faced with the lining. `below`: only what is worn from the sash down, because the rays that look for
    it must not meet a hand. `low`: height of its hem in front and behind."""
    nu, nv = asset.pick(23, 15, 9), asset.pick(45, 29, 17)
    first, robe, nape = len(asset.V), trunk_of(asset), []
    for front, s in ((True, 1), (True, -1), (False, 1)):
        sign, hem = (-1.0, low[0]) if front else (1.0, low[1])
        u, v = np.meshgrid(np.linspace(0, 1, nu) if front else np.linspace(-1, 1, 2 * nu - 1), np.linspace(0, 1, nv), indexing="ij")
        if front:
            x = s * ((0.094 - 0.006 * smoothstep(0.0, 0.3, v)) * (1 - u) + (wing + 0.030 * v ** 0.8) * u)
        else:
            x = u * (wing + 0.052 * v ** 0.9 - 0.040 * np.exp(-((v - 0.36) / 0.16) ** 2))            # narrower at the elbows, or they come through it
        top = 1.420 - 0.048 * (np.abs(x[:, :1]) / wing) ** 1.8 + (0.0 if front else 0.010 * np.clip(1 - np.abs(x[:, :1]) / 0.09, 0, 1))
        z = top * (1 - v) + hem * v
        far = np.full(x.shape, np.nan)
        for i in np.ndindex(x.shape):
            if abs(x[i]) < 0.168 or z[i] < 0.95:            # beside the trunk the ray would meet the sleeves
                hit = (tree if z[i] >= 0.95 else below).ray_cast(Vector((x[i], 0.7 * sign, z[i])), Vector((0, -sign, 0)))[0]
                if hit is not None:
                    far[i] = hit[1] * sign
        for j in range(nv):
            good = np.isfinite(far[:, j])
            if good.any():
                far[:, j] = np.interp(x[:, j] * (s if front else 1), (x[good, j] * (s if front else 1)), far[good, j])
            else:
                far[:, j] = far[:, j - 1]
        ax = np.abs(x)
        beside = smoothstep(1.27, 1.18, z) * smoothstep(0.78, 0.90, z)               # where a forearm and its sleeve go past, the front lies back against the ribs
        far = np.where(z > 0.95, far * (1 - 0.42 * smoothstep(0.150, wing + 0.05, ax)), far)
        fall = np.maximum.accumulate(np.where(z < 1.33, far, -1.0), axis=1)          # plumb below the shoulder blades and the sash
        far = np.where(z < 1.33, np.maximum(far, 0.72 * fall + 0.28 * far), far)
        for _ in range(8):
            far[1:-1] = np.maximum(far[1:-1], (far[:-2] + far[2:]) / 2) * 0.7 + 0.3 * (far[:-2] + 2 * far[1:-1] + far[2:]) / 4
            far[:, 1:-1] = np.maximum(far[:, 1:-1], (far[:, :-2] + far[:, 2:]) / 2) * 0.7 + 0.3 * (far[:, :-2] + 2 * far[:, 1:-1] + far[:, 2:]) / 4
        ridge = np.full(x.shape, -0.024 * sign - (0.0 if sign > 0 else 0.016))      # on the shoulder the front goes on below the back
        if not front:
            ridge = np.maximum(ridge, np.sqrt(np.maximum(0.092 ** 2 - x ** 2, 0)) - 0.012)
        down = smoothstep(0.0, 0.15, v)
        fold = 0.0085 * noise(np.stack([x * 17, 0 * x + 3 * sign, 1.6 * v], -1), 1.0, 14) * smoothstep(0.25, 0.9, v)
        reach = far + 0.013 + fold
        if front:
            reach = reach - beside * smoothstep(0.128, 0.200, ax) * np.maximum(reach - 0.020, 0) * 0.85
            under = np.full(x.shape, -1.0)                  # but nowhere into the robe or the sash
            for i in np.ndindex(x.shape):
                hit = robe.ray_cast(Vector((x[i], 0.7 * sign, z[i])), Vector((0, -sign, 0)))[0]
                if hit is not None and v[i] > 0.1:
                    under[i] = hit[1] * sign + 0.0085
            for _ in range(2):
                under[1:-1] = np.maximum(under[1:-1], np.maximum(under[:-2], under[2:]) - 0.004)
                under[:, 1:-1] = np.maximum(under[:, 1:-1], np.maximum(under[:, :-2], under[:, 2:]) - 0.004)
            reach = np.maximum(reach, under)
        y = sign * (ridge * (1 - down) + reach * down)
        for i in np.ndindex(x.shape):                       # its shoulders lie on those of the robe
            if v[i] < 0.14:
                hit = tree.ray_cast(Vector((x[i], y[i], 1.62)), Vector((0, 0, -1)))[0]
                if hit is not None and hit[2] < 1.44:
                    share = float(smoothstep(0.14, 0.03, v[i]))
                    lift = 0.008 if front else 0.014
                    z[i] = max(z[i], hit[2] + lift) * (1 - share) + (hit[2] + lift) * share
        for _ in range(4):                                  # the collar of the robe is a step; the coat goes over it in a curve
            high = z.copy()
            high[1:-1] = np.maximum(z[1:-1], (z[:-2] + z[2:]) / 2)
            z = np.where(v < 0.14, high, z)
        G = np.stack([x, y, z], -1)
        uv = np.stack([x, v * (1.42 - hem)], -1) / TILES[layout(mat)]
        plate(asset, G, 0.0060, uv, mat, np.broadcast_to([0.0, sign, 0.18], G.shape), tone=np.clip(0.42 + 0.22 * fbm(G, 8.0, 3, 4) + 0.25 * smoothstep(0.985, 1.0, v), 0, 1), dirt=0.05)
        if front:                                           # the lining, turned over the edge
            g = np.linspace(0, 1, 5)[:, None]
            j = np.arange(nv)
            inner = G[0]
            way = unit(G[1] - G[0])
            flat = unit(np.cross(way, np.gradient(G[0], axis=0)))
            flat *= np.sign((flat * [0.0, sign, 0.18]).sum(-1, keepdims=True))
            level = smoothstep(0.02, 0.15, v[0])[:, None]
            out = unit(flat * level + np.array([0.0, 0.0, 1.0]) * (1 - level))               # upwards on the shoulder
            along = np.concatenate([np.zeros((1, nv)), np.cumsum(np.linalg.norm(np.diff(G, axis=0), axis=-1), axis=0)])
            E = np.empty((5, nv, 3))
            for k, c in np.ndindex(nv, 3):                  # it lies on the coat, however that bends
                E[:, k, c] = np.interp(0.036 * g[:, 0] - 0.004, along[:, k], G[:, k, c]) + np.minimum(0.036 * g[:, 0] - 0.004, 0) * way[k, c]
            E += out[None] * (0.0048 + 0.0022 * np.sin(math.pi * g))[..., None]
            plate(asset, E, 0.0030, np.stack(np.broadcast_arrays(0.036 * g, (v[0] * (1.42 - hem))[None]), -1) / TILES[layout(lining)], lining, np.broadcast_to([0.0, sign, 0.1], E.shape), tone=0.40, dirt=0.08)
    # The collar runs on round the neck, outside that of the robe and a finger lower. Without it the back ends in a bare notch.
    coat = BVHTree.FromPolygons(np.concatenate(asset.V[first:]).tolist(), [tuple(i - sum(len(v) for v in asset.V[:first]) for i in f) for f in asset.faces if f[0] >= sum(len(v) for v in asset.V[:first])])
    for turn in np.radians(np.linspace(-99, 99, 23)):
        way = np.array([math.sin(turn), math.cos(turn), 0.0])
        high = next(p for p in (robe.ray_cast(Vector(way * 0.17 + [0, 0, h]), Vector(-way))[0] for h in np.arange(1.470, 1.300, -0.003)) if p is not None and np.hypot(p[0], p[1]) < 0.118 and np.dot(p, way) > 0.03)
        upper = np.array(high) + way * 0.0055 - np.array([0, 0, 0.007])
        q, n = coat.find_nearest(Vector(upper + way * 0.022 - np.array([0, 0, 0.046])))[:2]
        n = np.array(n) * np.sign(np.dot(n, way + [0, 0, 1.0]))
        nape.append([upper, np.array(q) + n * 0.0045])
    nape = np.array(nape)
    for _ in range(3):
        nape[1:-1] = (nape[:-2] + 2 * nape[1:-1] + nape[2:]) / 4
    g = np.linspace(0, 1, 6)[None, :, None]
    ways = unit((nape[:, 1] - nape[:, 0]) * [1, 1, 0] + 1e-6)
    B = nape[:, :1] * (1 - g) + nape[:, 1:] * g + (ways[:, None] + [0, 0, 0.6]) * 0.0065 * np.sin(math.pi * g)
    for i, j in np.ndindex(B.shape[0], B.shape[1] - 1):                          # nowhere below the coat, whose own edge is a rough cut
        way = Vector(unit(ways[i] + [0, 0, 1.0]))
        hit = coat.ray_cast(Vector(B[i, j + 1]) + way * 0.05, -way, 0.056)[3]
        if hit is not None:
            B[i, j + 1] += np.array(way) * (0.050 - hit + 0.0055)
    B[1:-1, 1:] = (B[:-2, 1:] + 2 * B[1:-1, 1:] + B[2:, 1:]) / 4
    close = smoothstep(3.0, 0, np.minimum(np.arange(len(B)), np.arange(len(B))[::-1]))[:, None]      # in front its ends slip below the facings
    B = B * (1 - 0.45 * close[..., None]) + B[:, :1] * 0.45 * close[..., None] - (ways + [0, 0, 1.0])[:, None] * 0.006 * close[..., None]
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(nape[:, 0], axis=0), axis=1))])
    plate(asset, B, 0.0032, np.stack(np.broadcast_arrays(0.040 * g[..., 0], run[:, None]), -1) / TILES[layout(lining)], lining, np.broadcast_to(ways[:, None] + [0, 0, 0.6], B.shape), tone=0.40, dirt=0.08)
    for k in range(first, len(asset.V)):
        asset.laid[k] = 0.110
    asset.off_the_arm(first)


def tucked(asset, low=0.968):
    """Trousers go on over the robe: what hangs inside them is cut off two fingers below their upper edge. Nobody sees it, but when he runs or bows it comes
    out below the sash in rags."""
    gone, base = np.zeros(sum(len(v) for v in asset.V), bool), 0
    for k, V in enumerate(asset.V):
        if k in asset.pattern:
            gone[base:base + len(V)] = (asset.pattern[k][0] < 0.004) & (V[:, 2] < low)
        base += len(V)
    wear.drop_faces(asset, gone)


def ear_brush(asset, right=True):
    """A thin brush stuck behind the ear by somebody who has just been interrupted."""
    s = -1 if right else 1
    a, b = np.array([s * 0.0850, -0.072, 1.5520]), np.array([s * 0.0980, 0.066, 1.5380])
    tube(asset, [a, a * 0.5 + b * 0.5 + [s * 0.004, 0, 0], b], 0.0036, "BambooPale", "earbrush", 8, tone=0.4, dirt=0.15)
    tube(asset, [a, a + (a - b) * 0.09], [0.0040, 0.0044], "ClothBlack", "ferrule", 8, tone=0.3)
    tube(asset, [a + (a - b) * 0.09, a + (a - b) * 0.20], [0.0042, 0.0006], "HempBlack", "tip", 8, tone=0.1)


def paste(asset, tree, spots, mat="ClothPale", key="paste", lap=None, lies=False):
    """Dried paste, wiped off on an apron: thin smears at (x, z, length, angle in degrees). `lap`: (top, length, half width, share) of the apron,
    if that moves by wear.lap_weights(); `lies` as there."""
    for k, (x, z, length, angle) in enumerate(spots):
        c, s = math.cos(math.radians(angle)), math.sin(math.radians(angle))
        t = np.linspace(-0.5, 0.5, 9)
        broad = 0.0048 * np.sqrt(np.clip(1 - (2 * t) ** 4, 0, 1)) * (1 + 0.5 * noise(np.stack([t * 6, 0 * t + k, 0 * t], -1), 1.0, 9))
        rows = []
        for side in (-1, 0, 1):
            P = np.stack([x + c * t * length - s * side * broad, z + s * t * length + c * side * broad], -1)
            row = []
            for px, pz in P:
                hit = tree.ray_cast(Vector((px, -0.7, pz)), Vector((0, 1, 0)))[0]
                row.append((px, hit[1] - 0.0016 - 0.0008 * (side == 0), pz))
            rows.append(row)
        S = np.array(rows)
        first = len(asset.V)
        wear.sheet(asset, S, np.stack([S[..., 0], S[..., 2]], -1) / 0.35, mat, np.broadcast_to([0, -1.0, 0], S.shape), tone=0.5, dirt=0.25)
        asset.laid[first] = 0.040
        if lap:
            asset.given[first] = wear.lap_weights(asset.V[first], *lap)
        if lies:
            asset.laid[first] = 0.120


def sickle_behind(asset, tree):
    """His own sickle, pushed through the sash at the back: the handle to the right, where the hand finds it, the blade down and away from him."""
    import assets_props
    at = on_back(tree, 0.0, 0.985)

    def sickle(part):               # its ferrule in a material for what is worn: that of the rooms takes moss from the vertex colours, which a skinned Nanite mesh lacks
        assets_props.sickle(part)
        part.mats = ["IronForged" if m == "IronRust" else m for m in part.mats]

    with asset.rigid(pelvis=0.70, spine_01=0.30):
        wear.borrow(asset, sickle, at + np.array([-0.045, 0.016, 0.006]), wear.turned(("z", 0), ("y", -16)), scale=0.92, detail=0)


# Where the sheaths of chapter 3 sit: point of the grip, way to the tip, in the measures of the player. SM_Katana_A with the same transform is sheathed.
SHEATHS = {
    "duelist": (((0.150, -0.150, 0.955), (0.24, 0.86, -0.42)),),
    "twin": (((0.140, -0.165, 0.985), (0.22, 0.86, -0.42)), ((0.172, -0.150, 0.958), (0.33, 0.86, -0.36))),
}


def scabbards(asset, who, right=False):
    """Empty sheaths through the sash at the left hip, edge upwards; `right`: at the other one."""
    import assets_props

    def sheath(part):
        assets_props.katana_saya(part, tails=False)

    with asset.rigid(pelvis=1.0):
        for place, along in SHEATHS[who]:
            side = np.array([-1.0 if right else 1.0, 1, 1])
            x = unit(side * along)
            z = unit(np.array([0, 0, -1.0]) + x * x[2])
            wear.borrow(asset, sheath, side * place, np.stack([x, np.cross(z, x), z], 1), detail=1)
