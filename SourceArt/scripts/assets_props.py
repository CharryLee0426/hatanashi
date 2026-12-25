"""Weapons, armour and camp props for chapter 1.

Weapons lie along +X with the pivot at the main hand's grip and the cutting edge towards -Z.
"""
import math

import numpy as np

from assets_environment import box
from hata_mesh import (TILES, Asset, bamboo, blades, fbm, frame, grain_uv, lashing, layout, log, noise, quad_uv, rng, rock, rope, slab,
                       smoothstep, timber, tube, unit)


def plain_uv(R, mat, closed=True):
    """Distance-based UVs for a loft."""
    tile = TILES.get(layout(mat), 1.0)
    P = np.concatenate([R, R[:, :1]], 1) if closed else R
    around = np.concatenate([np.zeros((len(P), 1)), np.cumsum(np.linalg.norm(np.diff(P, axis=1), axis=-1), 1)], 1)
    along = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P.mean(1), axis=0), axis=1))])
    return quad_uv(np.stack(np.broadcast_arrays(around, along[:, None]), -1) / tile)


def lathe(asset, profile, mat, axis="x", centre=(0, 0, 0), sides=(36, 18, 9), shape=None, caps=(True, True), **mask):
    """Turn (position along axis, radius) pairs. `shape(theta)` scales the radius for lobed or oval parts."""
    n = asset.pick(*sides)
    t = np.linspace(0, 2 * math.pi, n, endpoint=False)
    profile = np.asarray(profile, float)
    k = shape(t) if shape else np.ones((2, n))
    u, v = profile[:, 1:] * (np.cos(t) * k[0])[None], profile[:, 1:] * (np.sin(t) * k[1])[None]
    w = np.broadcast_to(profile[:, :1], u.shape)
    R = np.stack([w, u, v] if axis == "x" else [u, v, w], -1) + np.asarray(centre, float)
    asset.loft(R, plain_uv(R, mat), mat, caps=caps, **mask)


# Weapons -------------------------------------------------------------------------------------------------------
def sickle(a):
    log(a, (-0.13, 0, 0.004), (0.285, 0, 0), 0.0135, 0.0125, "WoodHandle", "grip", bow=0.012, rough=0.0009, seg=0.03, sides=(14, 9, 6), squash=1.22, dirt=0.25)
    lathe(a, [(0.225, .0145), (0.226, .0162), (0.262, .0160), (0.263, .0143)], "IronRust", sides=(18, 10, 6), shape=lambda t: np.stack([1 + 0 * t, 1.18 + 0 * t]), caps=(False, False))
    t = np.linspace(0, 1, a.pick(30, 14, 7))
    # Spine curve: leaves the ferrule, bends down and hooks back towards the hand.
    cx, cz = 0.262 + 0.052 * np.sin(math.pi * t * 0.82) - 0.075 * t ** 2.3, -0.004 - 0.232 * t ** 0.92
    tangent = unit(np.gradient(np.stack([cx, cz], -1), axis=0))
    inward = np.stack([tangent[:, 1], -tangent[:, 0]], -1)          # towards the hand
    w = 0.030 * (1 - t ** 5) ** 0.75 * (0.72 + 0.28 * smoothstep(0, 0.14, t)) + 0.0006
    th = 0.0034 * (1 - 0.55 * t)
    spine = np.stack([cx, cz], -1)
    nick = 1 - 0.02 * np.abs(noise(np.stack([t * 40, 0 * t, 0 * t], -1))) if a.detail == 0 else 1.0

    def row(f, y):
        p = spine + inward * (w * f)[:, None]
        return np.stack([p[:, 0], y * th / 2, p[:, 1]], -1)

    bevel = 0.72
    body = np.stack([row(bevel, 0.95), row(0.45, 1.05), row(0.04, 1.0), row(0.0, 0.4), row(0.0, -0.4), row(0.04, -1.0), row(0.45, -1.05), row(bevel, -0.95)], 1)
    stain = np.clip(0.35 + 0.5 * fbm(body, 30.0, 3, 5), 0, 0.8).reshape(-1)
    a.loft(body, plain_uv(body, "IronForged", False), "IronForged", caps=(False, False), closed=False, dirt=stain, tone=0.3)
    edge = np.stack([row(bevel, -0.95), row(1.0 * nick, 0.0), row(bevel, 0.95)], 1)
    a.loft(edge, plain_uv(edge, "SteelBlade", False), "SteelBlade", caps=(False, False), closed=False, tone=0.6, dirt=0.12)
    timber(a, (0.225, 0, -0.012), (0.268, 0, -0.012), 0.004, 0.018, "IronForged", "tang", bevel=0.001, wear=0)
    lashing(a, (0.205, 0, 0), (1, 0, 0), 0.0155, 5, 0.0016, "bind")
    a.ucx_beam((-0.13, 0, 0), (0.285, 0, 0), 0.017)
    a.ucx_hull([(x, y, z) for y in (-0.003, 0.003) for x, z in ((0.25, 0), (0.33, -0.05), (0.30, -0.15), (0.20, -0.24), (0.25, -0.12))])


def bamboo_spear(a):
    L0, L1 = -0.95, 1.30
    r0, r1 = 0.0205, 0.0170
    bamboo(a, (L0, 0, 0), (1.02, 0, 0), r0, r1, "shaft", node=0.29, bow=0.004, sides=(16, 9, 6), caps=(True, False), dirt=0.12)
    n = a.pick(16, 8, 6)
    t = np.linspace(0, 2 * math.pi, n, endpoint=False)
    x = np.array([0, 0.03, 0.06, 0.12, 0.2, 0.28]) if a.detail == 0 else np.array([0, 0.08, 0.28])
    # A slanting cut: the lower side runs on to the point, the upper side stops early.
    slant = (1 - np.sin(t)) / 2
    reach = 0.045 + 0.235 * slant ** 0.85
    R = np.stack([1.02 + np.minimum(x[:, None], reach[None]) , r1 * np.cos(t)[None] * np.ones((len(x), 1)), r1 * np.sin(t)[None] * np.ones((len(x), 1))], -1)
    char = np.repeat(np.clip((x - 0.02) / 0.22, 0, 1), n) * 0.85
    a.loft(R, quad_uv(np.stack(np.broadcast_arrays(0.055 + 0.0 * x[:, None] + 0.035 * np.abs(np.linspace(-1, 1, n + 1))[None] + 0.03, x[:, None] / 0.9), -1)), "Bamboo", caps=(False, False), dirt=char, tone=0.25)
    inner = R[:, ::-1] * [1, 0.78, 0.78]
    a.loft(inner, quad_uv(np.stack(np.broadcast_arrays(0.1 + 0.02 * np.abs(np.linspace(-1, 1, n + 1))[None], x[:, None] / 0.9), -1)), "BambooPale", caps=(True, False), dirt=np.clip(char * 0.8 + 0.1, 0, 1), tone=0.1)
    # The cut face joins the outer and inner walls.
    ring = np.stack([R[-1], inner[-1][::-1]], 0)
    a.loft(ring, quad_uv(np.stack(np.broadcast_arrays(0.1 + 0.02 * np.abs(np.linspace(-1, 1, n + 1))[None], np.array([[0.0], [0.02]])), -1)), "BambooPale", caps=(False, False), dirt=0.45, tone=0.2)
    for x0, turns, key in ((-0.02, 15, "g1"), (0.62, 9, "g2")):
        lashing(a, (x0, 0, 0), (1, 0, 0), 0.0222, turns, 0.0028, key)
    a.ucx_beam((L0, 0, 0), (L1, 0, 0), 0.022)


def ashigaru_spear(a):
    r = 0.0150
    log(a, (-1.55, 0, 0), (0.72, 0, 0), r, r, "WoodHandle", "shaft", bow=0.0012, rough=0.0005, seg=0.12, sides=(16, 9, 6), dirt=0.1)
    x = np.array([0.72, 0.9, 1.1, 1.32])
    tube(a, np.stack([x, 0 * x, 0 * x], -1), r * 1.04, "LacquerBlack", "neck", a.pick(16, 9, 6))
    lashing(a, (0.86, 0, 0), (1, 0, 0), r * 1.10, 22, 0.0022, "wrap")
    for k, x0 in enumerate((0.715, 0.99, 1.16)):
        lathe(a, [(x0, r * 1.02), (x0 + .001, r * 1.13), (x0 + .013, r * 1.13), (x0 + .014, r * 1.02)], "IronForged", sides=(18, 10, 6), caps=(False, False), dirt=0.2)
    lathe(a, [(1.295, r * 1.02), (1.297, r * 1.22), (1.335, r * 1.16), (1.345, r * 0.75), (1.352, 0.0078)], "IronForged", sides=(20, 10, 6), dirt=0.2)
    lathe(a, [(-1.655, .004), (-1.648, .0085), (-1.60, r * 1.12), (-1.535, r * 1.12), (-1.534, r)], "IronRust", sides=(18, 10, 6))
    s = np.linspace(0, 1, a.pick(26, 12, 5))
    X = 1.35 + 0.205 * s
    w = np.where(s < 0.10, 0.62 + 0.38 * smoothstep(0, 0.1, s), (1 - np.clip((s - 0.10) / 0.90, 0, 1) ** 3.2) ** 0.8) * 0.0118 + 0.0002
    h = 0.0046 * (1 - 0.55 * s) * (w / w.max()) ** 0.35
    R = np.stack([np.stack([X, y * h, z * w], -1) for y, z in ((0, -1), (0.42, -0.62), (1, 0), (0.42, 0.62), (0, 1), (-0.42, 0.62), (-1, 0), (-0.42, -0.62))], 1)
    tone = np.tile([1, 0.45, 0.35, 0.45, 1, 0.45, 0.35, 0.45], len(s))
    a.loft(R, plain_uv(R, "SteelBlade"), "SteelBlade", tone=tone, dirt=0.06)
    a.ucx_beam((-1.65, 0, 0), (1.35, 0, 0), 0.018)
    a.ucx_hull([(x_, y_, z_) for x_, w_ in ((1.34, .012), (1.50, .012), (1.555, .001)) for y_ in (-.005, .005) for z_ in (-w_, w_)])


GUARD_X = 0.075        # tsuba position ahead of the grip pivot
BLADE_L = 0.705
SORI = 0.0165


def _sori(x):
    """Height of the blade's centre line; the scabbard follows the same curve."""
    s = np.clip((np.asarray(x, float) - GUARD_X) / BLADE_L, -0.4, 1.06)
    return SORI * 1.55 * np.sign(s) * np.abs(s) ** 1.9 * np.where(s < 0, -0.35, 1.0)


def katana(a):
    x0 = GUARD_X
    n = a.pick(46, 20, 9)
    s = np.concatenate([np.linspace(0, 0.955, n), np.linspace(0.962, 1.0, a.pick(12, 5, 3))])
    X = x0 + BLADE_L * s
    h = 0.0305 - 0.0085 * s
    th = 0.0070 - 0.0022 * s
    tip = np.clip((s - 0.955) / 0.045, 0, 1)
    top = h / 2
    low = -h / 2 + h * (1 - np.sqrt(np.clip(1 - tip ** 1.7, 0, 1))) * 0.985          # the point's edge sweeps up to the back
    zc = _sori(X)
    size = top - low

    def row(y, f):
        return np.stack([X, y * th / 2 * np.minimum(1, size / h * 1.4 + 0.02), zc + low + size * f], -1)

    R = np.stack([row(0, 0), row(0.36, 0.13), row(0.62, 0.30), row(1.0, 0.68), row(0.72, 0.965), row(0, 1.0), row(-0.72, 0.965), row(-1.0, 0.68), row(-0.62, 0.30), row(-0.36, 0.13)], 1)
    wave = 0.5 + 0.35 * np.sin(X * 95) * np.sin(X * 41 + 1)
    tone = np.stack([1 + 0 * s, 0.75 + 0.25 * wave, 0.25 + 0.2 * wave, 0.35 + 0 * s, 0.1 + 0 * s, 0.1 + 0 * s, 0.1 + 0 * s, 0.35 + 0 * s, 0.25 + 0.2 * wave, 0.75 + 0.25 * wave], 1).reshape(-1)
    a.loft(R, plain_uv(R, "SteelBlade"), "SteelBlade", tone=tone)
    # Collar, guard with spacers, grip.
    m = a.pick(18, 10, 6)
    t = np.linspace(0, 2 * math.pi, m, endpoint=False)
    hx = np.array([x0 + 0.001, x0 + 0.002, x0 + 0.027, x0 + 0.028])
    grow = np.array([0.9, 1.0, 0.94, 0.86])[:, None]
    R = np.stack(np.broadcast_arrays(hx[:, None], 0.0050 * np.cos(t)[None] * grow, 0.0170 * np.sin(t)[None] * grow + 0.0004), -1)
    a.loft(R, plain_uv(R, "Copper"), "Copper", tone=0.5)
    lobes = lambda t: np.tile(1 + 0.035 * np.cos(4 * t), (2, 1))
    lathe(a, [(x0 - .0052, .0350), (x0 - .0050, .0372), (x0 - .0040, .0384), (x0 - .0014, .0384), (x0 - .0004, .0372), (x0 - .0002, .0350)], "IronForged", sides=(56, 26, 12), shape=lobes, tone=0.3, dirt=0.12)
    oval = lambda t: np.stack([0.66 + 0 * t, 1 + 0 * t])
    for d0, d1, r in ((x0 - .0070, x0 - .0052, .0205), (x0 - .0002, x0 + .0012, .0195)):
        lathe(a, [(d0, r * .95), (d0 + .0003, r), (d1 - .0003, r), (d1, r * .95)], "Copper", sides=(28, 14, 7), shape=oval)
    g0, g1 = x0 - 0.262, x0 - 0.007
    gx = np.linspace(g0, g1, a.pick(24, 8, 3))
    waist = 1 - 0.075 * np.sin(math.pi * (gx - g0) / (g1 - g0))
    ring = np.linspace(0, 2 * math.pi, a.pick(24, 12, 7), endpoint=False)
    curve = lambda x: -0.10 * (np.asarray(x) - x0) ** 2
    R = np.stack(np.broadcast_arrays(gx[:, None], .0112 * np.cos(ring)[None] * waist[:, None], .0178 * np.sin(ring)[None] * waist[:, None] + curve(gx)[:, None]), -1)
    a.loft(R, plain_uv(R, "RayskinWhite"), "RayskinWhite", tone=0.5)
    if a.detail < 2:
        turns, k = 6.5, a.pick(30, 12)
        th_ = np.linspace(0, turns * 2 * math.pi, int(turns * k) + 1)
        px = g0 + 0.016 + (g1 - g0 - 0.030) * th_ / th_.max()
        for hand in (-1, 1):
            c, s_ = np.cos(hand * th_), np.sin(hand * th_)
            lift = 1.055 + 0.055 * np.sin(hand * th_ * 2 + th_ * 0.0) * hand
            w = np.linspace(-0.5, 0.5, a.pick(5, 3)) * 0.0098
            wst = np.interp(px, gx, waist)
            pinch = 1 - 0.40 * np.abs(c) ** 6           # the braid twists narrow where it crosses on the flats
            G = np.stack([px[:, None] + w[None] * pinch[:, None],
                          np.broadcast_to((.0112 * c * wst * (lift + 0.06))[:, None], (len(px), len(w))),
                          np.broadcast_to((.0178 * s_ * wst * lift + curve(px))[:, None], (len(px), len(w)))], -1)
            bulge = 1 + 0.05 * (1 - (np.linspace(-1, 1, len(w))) ** 2)
            G[..., 1] *= bulge
            uv = np.stack(np.broadcast_arrays(w[None] / 0.27 * 1.5, th_[:, None] * 0.014 / 0.27), -1)
            slab(a, G if hand > 0 else G[:, ::-1], 0.0016, uv if hand > 0 else uv[:, ::-1], "CordIndigo", tone=0.4)
    else:
        R2 = R * [1, 1.1, 1.06]
        a.loft(R2, plain_uv(R2, "CordIndigo"), "CordIndigo", tone=0.4)
    for xa, xb, r in ((g0 - .006, g0 + .012, .0196), (g1 - .011, g1 + .0005, .0192)):
        z = float(curve((xa + xb) / 2))
        lathe(a, [(xa, r * .60), (xa + .002, r * .92), (xa + .005, r), (xb - .001, r), (xb, r * .93)], "IronForged", centre=(0, 0, z), sides=(28, 14, 7), shape=oval, dirt=0.15)
    a.ucx_beam((g0, 0, 0), (x0, 0, 0), 0.02)
    a.ucx_hull([(x0 + BLADE_L * f, y, float(_sori(x0 + BLADE_L * f)) + z) for f in (0, 0.5, 1) for y in (-.004, .004) for z in (-.016, .016)])


def katana_saya(a, tails=True):
    """Scabbard. Same pivot as the katana, so that equal transforms show a sheathed sword. `tails`: the ends of its cord, which hang down
    from a sword with the edge below; on somebody's hip, edge upwards, they would stand up."""
    n = a.pick(40, 16, 6)
    X = np.linspace(GUARD_X + 0.002, GUARD_X + BLADE_L + 0.022, n)
    t = np.linspace(0, 2 * math.pi, a.pick(26, 12, 7), endpoint=False)
    taper = np.interp(X, [X[0], X[-1]], [1, 0.84])
    wear = lambda R: np.clip(1.4 * fbm(R, 28.0, 4, 3) - 0.35, 0, 1).reshape(-1)
    R = np.stack(np.broadcast_arrays(X[:, None], .0118 * np.cos(t)[None] * taper[:, None], .0205 * np.sin(t)[None] * taper[:, None] + _sori(X)[:, None]), -1)
    a.loft(R, plain_uv(R, "LacquerBlack"), "LacquerBlack", tone=0.4, dirt=wear(R))
    oval = lambda t: np.stack([0.60 + 0 * t, 1 + 0 * t])
    for xa, xb, r in ((X[0] - .001, X[0] + .010, .0218), (X[-1] - .030, X[-1] + .003, .0186)):
        z = float(_sori((xa + xb) / 2))
        lathe(a, [(xa, r * .94), (xa + .001, r), (xb - .002, r), (xb, r * .80)], "IronForged", centre=(0, 0, z), sides=(26, 12, 7), shape=oval, dirt=0.15)
    kx = GUARD_X + 0.085
    timber(a, (kx - .013, 0.0145, _sori(kx)), (kx + .013, 0.0145, _sori(kx)), 0.012, 0.016, "LacquerBlack", "knob", bevel=0.004, wear=0, tone=0.4)
    z = float(_sori(kx))
    for k in range(3):
        tt = np.linspace(0, 2 * math.pi, a.pick(22, 11, 6))
        tube(a, np.stack([kx + 0.020 + 0.007 * k + 0.002 * np.sin(tt), .0148 * np.cos(tt), .0232 * np.sin(tt) + z], -1), 0.0032, "CordIndigo", ("cord", k), a.pick(7, 5, 3), caps=(False, False))
    for k, e in enumerate((0.0, 0.035) if tails else ()):
        rope(a, [(kx + .02, .016, z - .01), (kx + .05 + e, .024, z - .05), (kx + .03 + e, .020, z - .12), (kx + .06 + e, .018, z - .19 - e)], 0.0032, ("tail", k), "CordIndigo")
    a.ucx_hull([(x, y, float(_sori(x)) + s * .022) for x in (X[0], X[n // 2], X[-1]) for y in (-.014, .014) for s in (-1, 1)])


# Armour --------------------------------------------------------------------------------------------------------------
def jingasa(a):
    """Foot soldier's conical iron hat, 0.39 m across. Pivot at the rim plane centre."""
    n, m = a.pick((64, 22), (32, 9), (14, 4))
    t = np.linspace(0, 2 * math.pi, n + 1)
    f = np.linspace(0.03, 1, m)
    rad = 0.195 * f
    z = 0.150 * (1 - f) ** 0.86 + 0.004 * np.sin(math.pi * f)
    plate = 0.0022 * (np.abs((t * 8 / (2 * math.pi)) % 1 - 0.5) * 2) ** 8       # eight overlapping plates
    R, T = np.meshgrid(rad, t, indexing="xy")
    H = np.broadcast_to(z[None], R.shape) + 0.0
    dent = 0.0022 * fbm(np.stack([R * np.cos(T), R * np.sin(T), H], -1), 9.0, 2, 4)
    H = H + plate[:, None] * smoothstep(0.1, 0.4, f)[None] + dent
    G = np.stack([R * np.cos(T), R * np.sin(T), H], -1)
    G[-1] = G[0]
    wear = np.clip(1.5 * fbm(G, 26.0, 4, 6) - 0.55 + 0.75 * smoothstep(0.90, 1.0, f)[None] + 0.5 * smoothstep(0.12, 0.02, f)[None], 0, 1)
    uv = np.stack([T * 0.19, R / 1.0], -1) / 0.7
    slab(a, G[:, ::-1], 0.0030, uv[:, ::-1], "LacquerBlack", tone=0.45, dirt=np.concatenate([wear[:, ::-1].reshape(-1), wear[:, ::-1].reshape(-1) * 0.4]))
    k = np.linspace(0, 2 * math.pi, a.pick(65, 33, 13))
    tube(a, np.stack([.195 * np.cos(k), .195 * np.sin(k), 0 * k], -1), 0.0030, "LacquerBlack", "rim", a.pick(8, 5, 3), caps=(False, False), dirt=0.55)
    lathe(a, [(0.147, .011), (0.150, .0135), (0.153, .0125), (0.156, .005)], "IronForged", axis="z", sides=(18, 10, 6), dirt=0.2)
    if a.detail < 2:
        for j in range(8):
            for q in (0.35, 0.62, 0.88):
                ang = 2 * math.pi * (j + 0.44) / 8
                p = np.array([.195 * q * math.cos(ang), .195 * q * math.sin(ang), .150 * (1 - q) ** .86 + .004])
                tube(a, [p - [0, 0, .002], p + [0, 0, .0028]], [.0034, .0018], "IronForged", ("rivet", j, q), a.pick(7, 5), dirt=0.2)
    # Head pad and chin cord.
    tube(a, np.stack([.094 * np.cos(k), .104 * np.sin(k), .040 + 0 * k], -1), 0.012, "Hemp", "pad", a.pick(8, 5, 3), caps=(False, False), dirt=0.4)
    for s in (-1, 1):
        rope(a, [(s * .094, 0, .040), (s * .088, -.02, -.02), (s * .070, -.045, -.085), (s * .022, -.062, -.128), (s * .006, -.064, -.150), (s * .018, -.070, -.205)], 0.0036, ("chin", s), "Linen", dirt=0.3)
    a.ucx_hull([(r * math.cos(q), r * math.sin(q), z_) for r, z_ in ((.198, -.003), (.012, .156)) for q in np.linspace(0, 2 * math.pi, 14, endpoint=False)])


def do_okegawa(a):
    """Riveted foot soldier's cuirass with hanging skirt plates, sized to go over a jacket. Pivot at the waist centre, chest faces -Y."""
    top = lambda t: 0.300 + 0.062 * np.cos(2 * t) ** 2 * (np.abs(np.sin(t)) > 0.5) - 0.085 * np.exp(-(np.cos(t) ** 2 - 1) ** 2 / 0.06)

    def shell(z, t, out=0.0):
        f = np.clip(z / 0.36, -0.3, 1.05)
        rx = 0.178 + 0.026 * np.sin(math.pi * np.clip(f, 0, 1) * 0.62) + out
        ry = 0.126 + 0.030 * np.sin(math.pi * np.clip(f, 0, 1) * 0.72) * (1 + 0.12 * np.maximum(0, -np.sin(t))) + out
        c, s = np.cos(t), np.sin(t)
        p = 2.45
        k = (np.abs(c) ** p + np.abs(s) ** p) ** (-1 / p)
        return rx * k * c, ry * k * s

    n = a.pick(72, 32, 14)
    t = np.linspace(0, 2 * math.pi, n + 1)
    rows, step = 6, 0.0605
    for k in range(rows):
        v = np.linspace(0, 1, a.pick(6, 3, 2))
        Tm = np.broadcast_to(t[:, None], (n + 1, len(v)))
        z0, z1 = k * step - 0.004, (k + 1) * step + 0.006
        z = np.minimum(z0 + (z1 - z0) * v[None], np.maximum(top(t)[:, None] * (1 + 0.0 * v[None]), z0 + 0.004 + 0.002 * v[None]))
        lap = 0.0036 * (1 - v[None]) + 0.0008                     # each plate laps over the one above it
        x, y = shell(z, Tm, lap)
        G = np.stack([x, y, z + 0.0 * x], -1)
        G[-1] = G[0]
        wear = np.clip(1.5 * fbm(G, 20.0, 4, 30 + k) - 0.60 + 0.55 * (v[None] < 0.1), 0, 1)
        uv = np.stack([Tm * 0.15, G[..., 2]], -1) / 0.7
        slab(a, G, 0.0030, uv, "LacquerBlack", tone=0.35 + 0.06 * (k % 2), dirt=np.concatenate([wear.reshape(-1), wear.reshape(-1) * 0.3]))
        if a.detail == 0 and k:
            for q in np.linspace(0, 2 * math.pi, 22, endpoint=False):
                if top(np.array(q)) > z0 + 0.018:
                    x, y = shell(np.array(z0 + 0.014), np.array(q), 0.0052)
                    d = unit([float(x), float(y), 0])
                    p = np.array([float(x), float(y), z0 + 0.014])
                    tube(a, [p - d * .002, p + d * .0022], [.0029, .0014], "IronForged", ("rivet", k, round(q, 3)), 6, dirt=0.25)
    # Rolled rim along the neck and arm openings, and a cord down the opening at the right side.
    x, y = shell(top(t), t, 0.003)
    rim = np.stack([x, y, top(t)], -1)
    rim[-1] = rim[0]
    tube(a, rim, 0.0048, "Leather", "rim", a.pick(8, 5, 3), caps=(False, False), dirt=0.2)
    for s in (-1, 1):       # shoulder straps
        P = np.array([(s * .108, .150, .312), (s * .114, .120, .350), (s * .118, .062, .379), (s * .118, .010, .388), (s * .115, -.045, .369), (s * .109, -.098, .343), (s * .104, -.128, .334)])
        from hata_mesh import catmull
        C = catmull(P, a.pick(6, 3, 1))
        w = np.linspace(-0.5, 0.5, a.pick(4, 3, 2)) * 0.052
        G = np.stack([C[:, None, 0] + w[None], np.broadcast_to(C[:, None, 1], (len(C), len(w))), C[:, None, 2] - 6.0 * (w[None] ** 2)], -1)
        uv = np.stack(np.broadcast_arrays(w[None], np.linspace(0, .32, len(C))[:, None]), -1) / 0.27
        slab(a, G[::-1], 0.0065, uv[::-1], "Leather", tone=0.4)
        rope(a, [(s * .104, -.129, .336), (s * .101, -.151, .327), (s * .099, -.161, .306)], 0.0036, ("tie", s), "CordIndigo")
        timber(a, (s * .084, -.162, .306), (s * .116, -.162, .306), 0.010, 0.010, "WoodHandle", ("toggle", s), bevel=0.004, wear=0)
    # Skirt: seven panels of four laced plates.
    panels = 7
    for q in range(panels):
        mid = -math.pi / 2 + 2 * math.pi * q / panels + 0.0
        half = math.pi / panels * 0.93
        tt = np.linspace(mid - half, mid + half, a.pick(9, 5, 3))
        for k in range(4):
            z1 = -0.052 - 0.050 * k
            v = np.linspace(0, 1, a.pick(4, 2, 2))
            flare = 0.012 + 0.016 * k
            x1, y1 = shell(np.zeros_like(tt), tt, flare)
            x2, y2 = shell(np.zeros_like(tt), tt, flare + 0.017)
            G = np.stack([x1[:, None] * (1 - v) + x2[:, None] * v, y1[:, None] * (1 - v) + y2[:, None] * v, np.broadcast_to(z1 - 0.060 * v, (len(tt), len(v)))], -1)
            wear = np.clip(1.5 * fbm(G, 20.0, 4, 60 + k) - 0.55 + 0.6 * (v[None] > 0.9), 0, 1)
            uv = np.stack(np.broadcast_arrays(tt[:, None] * 0.16, v[None] * 0.06 + 0.07 * k), -1) / 0.7
            slab(a, G[:, ::-1], 0.0032, uv[:, ::-1], "LacquerBlack", tone=0.4, dirt=np.concatenate([wear[:, ::-1].reshape(-1)] * 2))
            if a.detail < 2:
                for j in np.linspace(-0.78, 0.78, a.pick(5, 3)):        # paired lacing cords
                    for e in (-0.012, 0.012):
                        ang = mid + half * j + e * 1.6
                        if k == 0:
                            z_hi, o_hi = 0.012, 0.008
                        else:
                            z_hi, o_hi = z1 + 0.020, flare + 0.004
                        xa, ya = shell(np.array(0.0), np.array(ang), o_hi)
                        xb, yb = shell(np.array(0.0), np.array(ang), flare + 0.009)
                        tube(a, np.array([(float(xa), float(ya), z_hi), ((float(xa) + float(xb)) / 2 * 1.02, (float(ya) + float(yb)) / 2 * 1.02, (z_hi + z1 - .016) / 2), (float(xb), float(yb), z1 - 0.016)]), 0.0024, "CordIndigo", ("lace", q, k, j, e), a.pick(5, 3), tone=0.6)
    # Waist sash holds the cuirass.
    sash = []
    z = np.linspace(-0.030, 0.020, a.pick(7, 3, 2))
    x, y = shell(np.broadcast_to(z[None], (n + 1, len(z))), np.broadcast_to(t[:, None], (n + 1, len(z))), 0.0085)
    G = np.stack([x, y, np.broadcast_to(z[None], x.shape) + 0.003 * np.sin(5 * t)[:, None]], -1)
    G *= 1 + 0.018 * noise(G * [1, 1, 6], 14.0, 2)[..., None]
    G[-1] = G[0]
    slab(a, G, 0.004, np.stack([np.broadcast_to(t[:, None], x.shape) * 0.14, np.broadcast_to(z[None], x.shape)], -1) / 0.35, "Linen", tone=0.2, dirt=0.35)
    rope(a, [(-.02, -.152, -.005), (-.035, -.170, -.05), (-.030, -.186, -.12), (-.045, -.190, -.17)], 0.007, "knotA", "Linen", dirt=0.35, tone=0.2)
    rope(a, [(.00, -.152, -.005), (.018, -.172, -.045), (.022, -.186, -.10), (.034, -.190, -.145)], 0.007, "knotB", "Linen", dirt=0.35, tone=0.2)
    a.ucx_hull([(x_ * r, y_ * r, z_) for z_, r in ((-0.02, 1.0), (0.36, 1.05)) for x_, y_ in ((.19 * math.cos(q), .15 * math.sin(q)) for q in np.linspace(0, 2 * math.pi, 12, endpoint=False))])
    a.ucx_hull([(x_, y_, z_) for z_, rx, ry in ((-0.02, .17, .13), (-0.27, .25, .21)) for x_, y_ in ((rx * math.cos(q), ry * math.sin(q)) for q in np.linspace(0, 2 * math.pi, 12, endpoint=False))])


# Camp ------------------------------------------------------------------------------------------------------------------
def banner_pole(a):
    """Army standard without any crest: undyed, torn cloth. The raiders never show whose men they are."""
    H = 3.9
    bamboo(a, (0, 0, -0.35), (0, 0, H), 0.024, 0.017, "pole", node=0.30, bow=0.004, dirt=0.0)
    bamboo(a, (-0.05, 0, H - 0.16), (0.60, 0, H - 0.13), 0.011, 0.010, "arm", node=0.2, bow=0.004)
    lashing(a, (0, 0, H - 0.158), (0, 0, 1), 0.026, 5, 0.005, "tie", 0.35)
    n, m = a.pick((26, 90), (12, 36), (5, 10))
    u, v = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, m), indexing="ij")
    W, L = 0.50, 2.55
    tear = 1 - 0.035 * np.abs(fbm(np.stack([u * 9, 0 * u, 0 * u], -1), 1.0, 4, 3)) - 0.16 * np.exp(-((u - 0.63) / 0.035) ** 2) - 0.07 * u ** 3
    free = v ** 0.7 * u                         # the cloth is held along the pole and the arm
    wave = 0.075 * np.sin(7.5 * v * L / 1.6 - 3.2 * u + 0.4) + 0.035 * np.sin(13 * v + 5 * u)
    x = 0.045 + W * u * (1 - 0.05 * free) - 0.03 * free * np.sin(5 * v)
    y = wave * free * 1.7 + 0.012 * np.sin(24 * u + 2 * v) * (0.3 + v)
    scallop = 0.014 * np.sin(math.pi * ((v * 8) % 1)) * (1 - u) ** 6
    G = np.stack([x + scallop, y, H - 0.185 + 0.02 * u - L * v * tear], -1)
    stain = np.clip(0.75 * smoothstep(0.55, 1.05, v) + 0.35 * fbm(G, 3.0, 4, 9), 0, 0.85)
    slab(a, G, 0.0022, np.stack([u * W, v * L], -1) / 0.35, "Linen", tone=0.35, dirt=np.concatenate([stain.reshape(-1)] * 2))
    if a.detail < 2:
        for k in range(9):          # loops around the pole and the arm
            z = H - 0.23 - (L - 0.12) * k / 8 * 0.985
            q = np.linspace(0, 2 * math.pi, a.pick(15, 8))
            tube(a, np.stack([0.018 + 0.040 * np.cos(q), 0.028 * np.sin(q), z + 0 * q], -1), 0.0055, "Linen", ("loop", k), a.pick(6, 4), caps=(False, False), dirt=0.15)
        for k in range(4):
            x_ = 0.10 + 0.14 * k
            q = np.linspace(0, 2 * math.pi, a.pick(15, 8))
            tube(a, np.stack([x_ + 0 * q, 0.017 * np.sin(q), H - 0.160 + 0.040 * np.cos(q) + 0.05 * x_], -1), 0.0055, "Linen", ("top", k), a.pick(6, 4), caps=(False, False))
        r = rng("threads")
        c = a.pick(260, 70)
        pick = r.integers(n, size=c)
        blades(a, G[pick, -1] + r.normal(0, .003, (c, 3)), r.normal(0, .25, (c, 3)) - [0, 0, 1], r.uniform(.01, .06, c), 0.0018, "Linen", "threads", 0.0, 1, dirt=0.6)
    a.ground_dirt(0.4, 0.9)
    a.ucx_beam((0, 0, -0.35), (0, 0, H), 0.03)


def fire_basket(a):
    """Iron cresset on three legs, 1.25 m high, with charred split logs. The flame itself is an engine effect."""
    for k in range(3):
        t = 2 * math.pi * k / 3 + 0.3
        d = np.array([math.cos(t), math.sin(t), 0])
        P = np.array([d * 0.40 + [0, 0, -0.03], d * 0.26 + [0, 0, 0.42], d * 0.05 + [0, 0, 0.80], -d * 0.08 + [0, 0, 1.02]])
        from hata_mesh import catmull
        tube(a, catmull(P, a.pick(5, 3, 1)), 0.0115, "IronForged", ("leg", k), a.pick(9, 6, 4), 0.001, dirt=0.35)
        a.ucx_beam(P[0], P[2], 0.02)
    q = np.linspace(0, 2 * math.pi, a.pick(33, 17, 9))
    tube(a, np.stack([.062 * np.cos(q), .062 * np.sin(q), 0.785 + 0 * q], -1), 0.009, "IronForged", "collar", a.pick(8, 5, 4), caps=(False, False), dirt=0.3)
    for z, r in ((0.965, .150), (1.10, .205), (1.235, .240)):
        tube(a, np.stack([r * np.cos(q), r * np.sin(q), z + .004 * np.sin(3 * q)], -1), 0.0085, "IronForged", ("hoop", z), a.pick(8, 5, 4), caps=(False, False), dirt=0.3)
    for k in range(12):
        t = 2 * math.pi * k / 12
        s = np.linspace(0, 1, a.pick(9, 5, 3))
        r = 0.05 + 0.195 * s ** 0.72
        P = np.stack([r * np.cos(t), r * np.sin(t), 0.90 + 0.36 * s ** 1.35], -1)
        tube(a, P, 0.0068, "IronForged", ("bar", k), a.pick(7, 5, 3), 0.0006, dirt=0.35)
    g = rng("wood")
    for k in range(9):
        t, tilt = g.uniform(0, 2 * math.pi), g.uniform(0.25, 1.1)
        d = np.array([math.cos(t) * math.sin(tilt), math.sin(t) * math.sin(tilt), math.cos(tilt)])
        c = np.array([g.uniform(-.06, .06), g.uniform(-.06, .06), g.uniform(1.06, 1.18)])
        l = g.uniform(0.12, 0.19)
        timber(a, c - d * l, c + d * l, g.uniform(0.035, 0.06), g.uniform(0.03, 0.05), "WoodCharred", ("log", k), bevel=0.008, wear=0.006, seg=0.05)
    for k in range(a.pick(14, 8, 4)):
        c = np.array([g.uniform(-.10, .10), g.uniform(-.10, .10), g.uniform(1.0, 1.06)])
        rock(a, c, g.uniform(0.04, 0.08, 3), "Embers", ("ember", k), (3, 2, 2))
    a.ucx_hull([(r_ * math.cos(t), r_ * math.sin(t), z) for z, r_ in ((0.88, .08), (1.26, .25)) for t in np.linspace(0, 2 * math.pi, 10, endpoint=False)])


KIT = {
    "SM_Sickle_A": (sickle, 6000, "grip, handle along +X, blade hooks to -Z"),
    "SM_BambooSpear_A": (bamboo_spear, 10000, "main hand grip, point to +X"),
    "SM_AshigaruSpear_A": (ashigaru_spear, 10000, "main hand grip, point to +X"),
    "SM_Katana_A": (katana, 12000, "main hand grip, point to +X, edge to -Z"),
    "SM_KatanaSaya_A": (katana_saya, 6000, "same as SM_Katana_A, so equal transforms show it sheathed"),
    "SM_Jingasa_A": (jingasa, 10000, "rim plane centre, front to -Y"),
    "SM_DoOkegawa_A": (do_okegawa, 40000, "waist centre, chest to -Y"),
    "SM_BannerPole_A": (banner_pole, 20000, "pole at ground level, cloth to +X"),
    "SM_FireBasket_A": (fire_basket, 14000, "ground centre"),
}
