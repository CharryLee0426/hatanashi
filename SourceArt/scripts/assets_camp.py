"""Chapter 1: bow, long spear and mask, the raiders' camp works, graves and shrine, kiln, bamboo and reeds.

No crest, flag device or writing appears anywhere: that the army shows no sign is a point of the story.
"""
import math

import numpy as np

from assets_environment import _tips, box, carve, mud_panel, straw_fringe, _uv_sphere
from assets_props import lathe, plain_uv
from hata_mesh import (KEN, bamboo, blades, catmull, fbm, frame, grain_uv, lashing, log, noise, quad_uv, rng, rock, rope, slab, smoothstep,
                       timber, tube, unit)


# Weapons -----------------------------------------------------------------------------------------------------------
def gonzo_spear(a):
    """Great spear, 4.1 m: iron-bound shaft and a 0.62 m blade broad enough to bite into a pillar."""
    r = 0.0185
    log(a, (-1.86, 0, 0), (1.30, 0, 0), r, r, "WoodDark", "shaft", bow=0.0010, rough=0.0007, seg=0.12, sides=(16, 9, 6), dirt=0.2)
    x = np.array([1.02, 1.2, 1.4, 1.58])
    tube(a, np.stack([x, 0 * x, 0 * x], -1), r * 1.05, "LacquerRed", "neck", a.pick(18, 9, 6), dirt=0.35)
    lashing(a, (0.02, 0, 0), (1, 0, 0), r * 1.10, 30, 0.0026, "wrapA")
    lashing(a, (0.78, 0, 0), (1, 0, 0), r * 1.10, 26, 0.0026, "wrapB")
    for k, x0 in enumerate((1.01, 1.16, 1.31, 1.46)):
        lathe(a, [(x0, r * 1.02), (x0 + .001, r * 1.20), (x0 + .020, r * 1.20), (x0 + .021, r * 1.02)], "IronForged", sides=(18, 10, 6), caps=(False, False), dirt=0.25)
    for side in (-1, 1):       # iron straps keep the shaft from splitting
        timber(a, (1.08, side * r * 1.04, 0), (1.56, side * r * 1.04, 0), 0.0035, 0.015, "IronForged", ("strap", side), bevel=0.001, wear=0.0004, bow=0)
    lathe(a, [(1.555, r * 1.05), (1.557, r * 1.35), (1.605, r * 1.28), (1.620, r * 0.95), (1.632, 0.0125)], "IronForged", sides=(20, 10, 6), dirt=0.25)
    lathe(a, [(-1.985, .005), (-1.975, .011), (-1.92, r * 1.18), (-1.80, r * 1.16), (-1.798, r)], "IronRust", sides=(18, 10, 6))
    s = np.linspace(0, 1, a.pick(34, 14, 6))
    X = 1.63 + 0.62 * s
    w = np.where(s < 0.05, 0.55 + 0.45 * smoothstep(0, 0.05, s), (1 - np.clip((s - 0.05) / 0.95, 0, 1) ** 4.5) ** 0.85) * (0.0185 - 0.003 * s) + 0.0003
    nick = 1 - (0.05 * np.maximum(0, noise(np.stack([s * 26, 0 * s, 0 * s], -1), 1.0, 5)) if a.detail == 0 else 0)
    h = 0.0072 * (1 - 0.45 * s) * (w / w.max()) ** 0.4
    R = np.stack([np.stack([X, y * h, z * w * (nick if abs(z) == 1 else 1)], -1) for y, z in ((0, -1), (0.40, -0.66), (1, -0.12), (0.55, 0), (1, 0.12), (0.40, 0.66), (0, 1), (-0.40, 0.66), (-1, 0.12), (-0.55, 0), (-1, -0.12), (-0.40, -0.66))], 1)
    tone = np.tile([1, 0.5, 0.3, 0.05, 0.3, 0.5, 1, 0.5, 0.3, 0.05, 0.3, 0.5], len(s))
    a.loft(R, plain_uv(R, "SteelBlade"), "SteelBlade", tone=tone, dirt=0.12)
    n = a.pick(150, 60, 24)     # horse-hair tassel below the blade
    g = rng("tassel")
    t = g.uniform(0, 2 * math.pi, n)
    base = np.stack([1.545 + g.uniform(-.006, .006, n), r * 1.1 * np.cos(t), r * 1.1 * np.sin(t)], -1)
    blades(a, base, np.stack([-0.9 + g.normal(0, .2, n), 0.55 * np.cos(t) + g.normal(0, .1, n), 0.55 * np.sin(t) + g.normal(0, .1, n)], -1), g.uniform(0.10, 0.19, n), 0.0035 * a.pick(1, 1.6, 3), "HairBlack", "hair", 0.35, a.pick(3, 2, 1))
    a.ucx_beam((-1.98, 0, 0), (1.63, 0, 0), 0.022)
    a.ucx_hull([(x_, y_, z_) for x_, w_ in ((1.62, .018), (2.10, .017), (2.25, .001)) for y_ in (-.007, .007) for z_ in (-w_, w_)])


def _bow(a, upper, lower, nock):
    """Tall asymmetric bow in the XZ plane, arrows fly to +X, the string is at -X."""
    top = catmull(np.array([(x, 0, z) for x, z in upper], float), a.pick(9, 4, 2))
    low = catmull(np.array([(x, 0, z) for x, z in lower], float), a.pick(9, 4, 2))
    P = np.concatenate([low[::-1], top[1:]])
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
    f = np.abs(run - run[len(low) - 1]) / np.where(np.arange(len(run)) < len(low), run[len(low) - 1], run[-1] - run[len(low) - 1])
    T = unit(np.gradient(P, axis=0))
    N = np.stack([T[:, 2], 0 * T[:, 0], -T[:, 0]], -1)                 # outside of the bow
    wide, thick = 0.0150 * (1 - 0.42 * f ** 2), 0.0115 * (1 - 0.45 * f ** 1.5)
    shape = np.array([(0.8, -1), (1, -0.6), (1, 0.6), (0.8, 1), (-0.8, 1), (-1, 0.6), (-1, -0.6), (-0.8, -1)])
    R = P[:, None] + shape[None, :, 0, None] * wide[:, None, None] * np.array([0, 1.0, 0]) + shape[None, :, 1, None] * thick[:, None, None] * N[:, None]
    R = R if np.cross(R[0, 1] - R[0, 0], R[0, 2] - R[0, 0]) @ T[0] > 0 else R[:, ::-1]
    a.loft(R, plain_uv(R, "LacquerBlack"), "LacquerBlack", tone=0.45, dirt=np.repeat(np.clip(0.2 + 0.5 * fbm(P, 9.0, 3, 4), 0, 0.75), 8))
    if a.detail < 2:
        for k, at in enumerate((0.10, 0.20, 0.31, 0.36, 0.50, 0.60, 0.72, 0.84, 0.92)):      # rattan bindings
            i = int(np.searchsorted(run, at * run[-1]))
            t = np.linspace(0, 2 * math.pi * a.pick(5, 3), a.pick(5 * 9, 3 * 6))
            c = P[i] + (t / t.max() - 0.5)[:, None] * 0.020 * T[i]
            tube(a, c + np.cos(t)[:, None] * wide[i] * 1.10 * np.array([0, 1.0, 0]) + np.sin(t)[:, None] * thick[i] * 1.18 * N[i], 0.0022, "BambooPale", ("bind", k), a.pick(5, 3), uv_rope=True)
    lashing(a, (0.0, 0, 0.01), (0, 0, 1), 0.0165, a.pick(20, 12), 0.0024, "grip")
    ends = [P[0], *([np.array([nock[0], 0, nock[1]])] if nock else []), P[-1]]
    line = np.concatenate([np.linspace(p, q, 5)[:-1] for p, q in zip(ends, ends[1:])] + [ends[-1:]])
    tube(a, line, 0.0016, "Linen", "string", a.pick(5, 4, 3), caps=(False, False), tone=0.6)
    a.ucx_hull([(p[0], y, p[2]) for p in P[::max(1, len(P) // 7)] for y in (-.015, .015)] + [(-0.10, y, 0) for y in (-.01, .01)])


def bow(a):
    _bow(a, [(0, 0), (0.022, .36), (0.008, .74), (-0.055, 1.10), (-0.125, 1.33), (-0.150, 1.44), (-0.140, 1.475)],
         [(0, 0), (-0.002, -.18), (-0.038, -.43), (-0.105, -.62), (-0.150, -.71), (-0.146, -.735)], None)


def bow_drawn(a):
    """The same bow at full draw. Swap it in for the aiming pose; the nock is 0.80 m behind the grip."""
    _bow(a, [(0, 0), (0.006, .34), (-0.080, .70), (-0.225, 1.00), (-0.360, 1.20), (-0.425, 1.30), (-0.424, 1.335)],
         [(0, 0), (-0.028, -.18), (-0.125, -.40), (-0.265, -.555), (-0.352, -.625), (-0.356, -.650)], (-0.80, 0.015))


def arrow(a):
    """0.90 m. The pivot is the nock, so that it sits on the string; the point is at +0.90 m."""
    x = np.linspace(0, 0.845, a.pick(9, 5, 2))
    tube(a, np.stack([x, 0 * x, 0 * x], -1), 0.0042, "BambooPale", "shaft", a.pick(9, 6, 4), tone=0.3, dirt=0.15)
    lathe(a, [(0.835, .0046), (0.838, .0056), (0.852, .0052), (0.858, .0036)], "IronForged", sides=(10, 6, 4))
    s = np.linspace(0, 1, a.pick(9, 5, 3))
    w = 0.0085 * np.sin(math.pi * np.clip(0.12 + 0.88 * s, 0, 1)) ** 0.8 + 0.0004
    R = np.stack([np.stack([0.855 + 0.048 * s, y * 0.0028 * (1 - 0.7 * s), z * w], -1) for y, z in ((0, -1), (1, 0), (0, 1), (-1, 0))], 1)
    a.loft(R, plain_uv(R, "SteelBlade"), "SteelBlade", tone=0.4, dirt=0.2)
    for k in range(3):
        ang = 2 * math.pi * k / 3 + 0.5
        d = np.array([0, math.cos(ang), math.sin(ang)])
        u, v = np.linspace(0, 1, a.pick(9, 4, 2)), np.linspace(0, 1, 2)
        G = np.stack([0.022 + 0.145 * u, 0 * u, 0 * u], -1)[:, None] + v[None, :, None] * d * (0.0045 + 0.0135 * np.sin(math.pi * np.clip(0.25 + 0.72 * u, 0, 1)) ** 0.7)[:, None, None]
        slab(a, G, 0.0009, np.stack(np.broadcast_arrays(u[:, None] * 0.15, v[None] * 0.02), -1) / 0.35, "Feather", tone=np.tile(np.repeat(np.where(np.abs(u - 0.5) < 0.12, 0.1, 0.8), 2), 2))
    a.ucx_beam((0, 0, 0), (0.90, 0, 0), 0.008)


def quiver(a):
    """Open box quiver with nine arrows, worn at the back of the right hip. The pivot is the belt knot; arrows point down, feathers up."""
    timber(a, (0, 0.02, -0.26), (0, 0.02, -0.08), 0.17, 0.085, "LacquerBlack", "box", bevel=0.008, wear=0.001, bow=0, dirt=0.4)
    timber(a, (0, 0.055, -0.10), (0.01, 0.075, 0.30), 0.09, 0.012, "LacquerBlack", "back", up=(0, 1, 0), bevel=0.004, wear=0.001, bow=0, dirt=0.4)
    g = rng("quiver")
    for k in range(9):
        fan = (k - 4) / 4
        p0 = np.array([0.055 * fan, 0.02 + 0.018 * (k % 2) - 0.01, -0.24])
        d = unit(np.array([0.21 * fan + g.uniform(-.02, .02), 0.10 + g.uniform(-.03, .03), 1.0]))
        L = 0.84 + g.uniform(-.02, .02)
        x = np.linspace(0, L, a.pick(4, 3, 2))
        tube(a, p0 + x[:, None] * d, 0.0042, "BambooPale", ("shaft", k), a.pick(7, 5, 3), dirt=0.1, tone=0.3)
        e1, e2 = frame(d)
        for j in range(3 if a.detail < 2 else 2):
            ang = 2 * math.pi * j / 3 + k
            q = math.cos(ang) * e1 + math.sin(ang) * e2
            u = np.linspace(0, 1, a.pick(6, 3, 2))
            G = (p0 + d * (L - 0.17))[None, None] + (u * 0.145)[:, None, None] * d + np.array([0.0, 1.0])[None, :, None] * q * (0.005 + 0.014 * np.sin(math.pi * np.clip(0.2 + 0.7 * u, 0, 1)) ** 0.7)[:, None, None]
            slab(a, G, 0.0011, np.stack(np.broadcast_arrays(u[:, None] * 0.15, np.array([[0, 0.02]])), -1) / 0.35, "Feather", tone=np.tile(np.repeat(np.where(np.abs(u - 0.5) < 0.15, 0.1, 0.85), 2), 2))
    t = np.linspace(0, 2 * math.pi, a.pick(25, 13, 7))
    for z, rx, ry in ((0.06, 0.082, 0.050), (0.20, 0.112, 0.062)):
        tube(a, np.stack([rx * np.cos(t), 0.040 + 0.1 * z + ry * np.sin(t), z + 0 * t], -1), 0.0042, "CordIndigo", ("hoop", z), a.pick(6, 4, 3), caps=(False, False))
    rope(a, [(-0.05, 0.02, -0.02), (-0.09, -0.02, 0.0), (0.0, -0.045, 0.01), (0.09, -0.02, 0.0), (0.05, 0.02, -0.02)], 0.0055, "belt", "CordIndigo")
    a.ucx_hull([(sx * w, y, z) for z, w in ((-0.27, .09), (0.60, .24)) for sx in (-1, 1) for y in (-.03, .13)])


# The mask ---------------------------------------------------------------------------------------------------------
def mask_shape(u, v):
    """Demon half-mask as (x, forward, z) in metres around the mouth. u runs from cheek to cheek (-1..1), v from the chin (0) to the nose bridge (1)."""
    ang = u * 1.42
    width = 0.082 - 0.020 * (1 - v) ** 1.5
    x = width * np.sin(ang) / math.sin(1.42)
    y = 0.083 * (np.cos(ang) - math.cos(1.42)) / (1 - math.cos(1.42)) ** 0.9
    y = y + 0.012 * np.exp(-((v - 0.12) / 0.16) ** 2) * np.exp(-(u / 0.40) ** 2)                                   # jutting chin
    nose = np.exp(-(u / 0.155) ** 2) * smoothstep(0.42, 0.62, v)
    y = y + 0.030 * nose * (1 - 0.35 * smoothstep(0.62, 1.0, v)) + 0.007 * np.exp(-((np.abs(u) - 0.17) / 0.07) ** 2) * np.exp(-((v - 0.58) / 0.07) ** 2)
    y = y + 0.014 * np.exp(-((np.abs(u) - 0.48) / 0.17) ** 2) * np.exp(-((v - 0.72 - 0.10 * np.abs(u)) / 0.12) ** 2)     # cheek bosses
    crease = np.exp(-((v - 0.62 + 0.55 * (np.abs(u) - 0.20)) / 0.045) ** 2) * smoothstep(0.14, 0.24, np.abs(u)) * smoothstep(0.72, 0.5, np.abs(u))
    y = y - 0.007 * crease                                                                                   # snarl lines beside the nose
    lip = np.abs(((u / 0.50) ** 2 + ((v - 0.36 - 0.10 * np.abs(u)) / 0.135) ** 2) - 1)
    y = y + 0.0075 * np.exp(-(lip / 0.30) ** 2)
    z = -0.062 + 0.118 * v + 0.036 * np.abs(u) ** 2.2 * (1 - v) + 0.012 * np.abs(u) ** 2 * v
    return x, y, z


def oni_mask(a, side=0, broken=False):
    """Iron half-mask in worn red lacquer, open mouth with fangs. `side` keeps one half, with a jagged edge."""
    n, m = a.pick((68, 40), (34, 20), (16, 10))
    u, v = np.meshgrid(np.linspace(-1, 1, n), np.linspace(0, 1, m), indexing="ij")
    if side:
        crack = 0.05 * np.sin(v * 17) + 0.035 * np.sin(v * 41 + 1) + 0.02
        u = (u + 1) / 2 * (1 - side * crack) * side + crack if side > 0 else -((1 - (u + 1) / 2) * (1 + crack)) + crack
    mouth = ((u / 0.44) ** 2 + ((v - 0.36 - 0.10 * np.abs(u)) / 0.105) ** 2) < 1
    # Pull the rim of the hole onto the ellipse, so that the mouth has a clean edge at any resolution.
    c = v - 0.36 - 0.10 * np.abs(u)
    rad = np.sqrt((u / 0.44) ** 2 + (c / 0.105) ** 2)
    near = (rad > 0.80) & (rad < 1.22)
    f = np.where(near, 1 / np.maximum(rad, 1e-6), 1.0)
    f = np.where(near, 1 + (f - 1) * np.clip(1 - np.abs(rad - 1) / 0.22, 0, 1) ** 0.3, 1.0)
    u2, v2 = u * f, 0.36 + 0.10 * np.abs(u * f) + c * f
    x, y, z = mask_shape(u2, v2)
    G = np.stack([x, -y, z], -1)
    N = unit(np.cross(np.gradient(G, axis=0), np.gradient(G, axis=1)))
    N = N * np.sign((N * [0, -1, 0]).sum(-1, keepdims=True).mean())
    inner = G - N * 0.0035
    idx = np.arange(n * m).reshape(n, m)
    keep = ~(mouth[:-1, :-1] & mouth[1:, :-1] & mouth[1:, 1:] & mouth[:-1, 1:])
    quad = np.stack([idx[:-1, :-1], idx[1:, :-1], idx[1:, 1:], idx[:-1, 1:]], -1)[keep]
    if (np.cross(G.reshape(-1, 3)[quad[:, 1]] - G.reshape(-1, 3)[quad[:, 0]], G.reshape(-1, 3)[quad[:, 2]] - G.reshape(-1, 3)[quad[:, 0]]) * N.reshape(-1, 3)[quad[:, 0]]).sum() < 0:
        quad = quad[:, ::-1]
    uv = (np.stack([u2 * 0.12, v2 * 0.12], -1) / 0.7).reshape(-1, 2)
    wear = np.clip(1.4 * fbm(G, 40.0, 4, 3) - 0.35 + 0.6 * np.exp(-((rad - 1.12) / 0.10) ** 2) + 0.5 * smoothstep(0.93, 1.0, np.abs(u2)) + 0.4 * np.exp(-(u2 / 0.05) ** 2) * smoothstep(0.6, 0.7, v2), 0, 1).reshape(-1)
    a.add(G, quad, uv[quad.reshape(-1)], "LacquerRed", dirt=wear, tone=np.clip(0.55 + 30 * (y - np.median(y)), 0.2, 0.8).reshape(-1))
    a.add(inner, quad[:, ::-1], uv[quad[:, ::-1].reshape(-1)], "LacquerBlack", dirt=0.3, tone=0.4)
    edge = {}
    for q in quad.tolist():
        for i, j in zip(q, q[1:] + q[:1]):
            edge[i, j] = edge.get((i, j), 0) + 1
    rim = np.array([(i, j) for i, j in edge if (j, i) not in edge])
    P, Q = G.reshape(-1, 3), inner.reshape(-1, 3)
    E = np.stack([P[rim[:, 1]], P[rim[:, 0]], Q[rim[:, 0]], Q[rim[:, 1]]], 1).reshape(-1, 3)
    a.add(E, np.arange(len(E)).reshape(-1, 4), np.tile([[0, 0], [.03, 0], [.03, .01], [0, .01]], (len(rim), 1)), "LacquerBlack" if not side else "IronForged", dirt=0.6, tone=0.4)
    for s in (-1, 1):                # fangs and a row of blunt teeth, gilded once
        if side and s != side:
            continue
        for k, (uu, vv, l, up) in enumerate(((0.315, 0.455, 0.0235, -1), (0.245, 0.285, 0.018, 1), (0.05, 0.450, 0.008, -1), (0.125, 0.452, 0.008, -1), (0.195, 0.456, 0.008, -1), (0.05, 0.270, 0.007, 1), (0.135, 0.272, 0.007, 1))):
            px, py, pz = (float(np.asarray(q)) for q in mask_shape(np.array(s * uu), np.array(vv)))
            p = np.array([px, -py + 0.003, pz])
            tube(a, [p, p + [0, -0.002, up * l * 0.6], p + [0, -0.0005, up * l]], [0.0046 if l > 0.01 else 0.0050, 0.0036 if l > 0.01 else 0.0044, 0.0007 if l > 0.01 else 0.0030], "Bone", ("tooth", s, k), a.pick(8, 5, 4), tone=0.5, dirt=0.3)
        for k in range(a.pick(34, 16, 6)):           # moustache of horse hair
            g = rng("moustache", s, k)
            px, py, pz = (float(np.asarray(q)) for q in mask_shape(np.array(s * g.uniform(0.09, 0.42)), np.array(0.525)))
            d = np.array([s * g.uniform(0.5, 1.1), -g.uniform(0.3, 0.7), -g.uniform(0.1, 0.7)])
            blades(a, [[px, -py - 0.001, pz]], [d], g.uniform(0.022, 0.046), 0.0016 * a.pick(1, 1.8, 4), "HairWhite", ("m", s, k), 0.4, a.pick(3, 2, 1))
    if not broken:
        a.ucx_hull([(x_, y_, z_) for z_, w in ((-0.07, .055), (0.06, .085)) for x_, y_ in ((-w, 0.0), (w, 0.0), (-w * .6, -.075), (w * .6, -.075))])


def mask_broken(a):
    """The mask after the fight: two halves on the ground, inner side of one half up."""
    from hata_mesh import Asset
    for side, turn, shift in ((1, (1.45, 0.22, 0.5), (0.085, 0.02, 0.030)), (-1, (-1.35, -0.15, -0.9), (-0.080, -0.03, 0.052))):
        half = Asset(a.name, a.detail)
        oni_mask(half, side, True)
        cx, sx, cy, sy, cz, sz = (f(t) for t in turn for f in (math.cos, math.sin))
        M = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]) @ np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]) @ np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
        base = a.count
        low = min(float((V @ M.T)[:, 2].min()) for V in half.V)
        for V, mask in zip(half.V, half.mask):
            a.V.append(V @ M.T + [shift[0], shift[1], -low])
            a.mask.append(mask)
        for name in half.mats:
            if name not in a.mats:
                a.mats.append(name)
        a.faces += [tuple(i + base for i in f) for f in half.faces]
        a.uv += half.uv
        a.mat += [a.mats.index(half.mats[k]) for k in half.mat]
        a.count += half.count
    a.ucx_box((0, 0, 0.04), (0.34, 0.18, 0.08))


# Camp works -----------------------------------------------------------------------------------------------------
def fort_pillar(a, broken=False):
    """Freshly raised pine pillar, 0.36 m thick. A small sparrow is cut into the back (+Y), as the old carpenter always does."""
    H = 3.3
    r = rng("pillar")
    top = 1.62 if broken else H
    log(a, (0, 0, -0.4), (0.01, 0, top), 0.182, 0.172, "WoodPale", "pillar", bow=0.002, rough=0.007, seg=0.10, sides=(28, 14, 8))
    for z in (0.62, 1.55) if broken else (0.62, 1.62, 2.74):
        t = np.linspace(0, 2 * math.pi, a.pick(33, 17, 9))
        slab(a, np.stack(np.broadcast_arrays(np.cos(t)[:, None] * 0.186, np.sin(t)[:, None] * 0.186, z + np.array([[-0.024, 0.024]])), -1), 0.005,
             np.stack(np.broadcast_arrays(t[:, None] * 0.18, np.array([[0, 0.05]])), -1) / 0.6, "IronForged", tone=0.4, dirt=0.3)
    if a.detail < 2:            # spear scars at chest height
        for k in range(9):
            ang, z = r.uniform(0, 2 * math.pi), r.uniform(0.95, 1.5)
            d = np.array([math.cos(ang), math.sin(ang), 0])
            e = np.array([-d[1], d[0], 0])
            c = d * 0.1795 + [0, 0, z]
            l = r.uniform(0.03, 0.07)
            V = np.array([c - [0, 0, l], c + e * 0.006, c + [0, 0, l], c - e * 0.006]) + d * 0.0015
            a.add(V, [(0, 1, 2, 3)], [[0, 0], [.02, .05], [0, .1], [-.02, .05]], "WoodDark", tone=0.0, dirt=0.4)
        sparrow = np.array([(-.034, .000), (-.020, .012), (-.004, .016), (.008, .024), (.020, .022), (.027, .014), (.020, .008), (.014, -.004), (.000, -.012), (-.016, -.010)]) * 1.15
        V = np.array([[-x, math.sqrt(0.180 ** 2 - x * x) + 0.0018, 1.34 + z] for x, z in sparrow])
        a.add(V, [tuple(range(len(V)))[::-1] if np.cross(V[1] - V[0], V[4] - V[0])[1] < 0 else tuple(range(len(V)))], sparrow, "WoodDark", tone=0.1)
    if broken:                  # the upper part has been torn off in long splinters
        g = rng("splinter")
        for k in range(a.pick(44, 22, 9)):
            ang, rad = g.uniform(0, 2 * math.pi), 0.165 * math.sqrt(g.random())
            p = np.array([rad * math.cos(ang), rad * math.sin(ang), top - 0.05])
            timber(a, p, p + [g.normal(0, .02), g.normal(0, .02), g.uniform(0.08, 0.42) * (1.2 - rad / 0.2)], g.uniform(.012, .04), g.uniform(.008, .025), "WoodPale", ("splinter", k), bevel=0.002, wear=0.003, taper=0.15, seg=0.1)
        rope(a, [(0.16, 0.05, 1.5), (0.24, 0.0, 1.2), (0.21, -0.1, 0.7), (0.30, -0.16, 0.25), (0.42, -0.10, 0.02)], 0.012, "rope")
    for k in range(5):
        ang = 2 * math.pi * k / 5 + 0.4
        rock(a, (0.27 * math.cos(ang), 0.27 * math.sin(ang), 0.03), r.uniform(0.16, 0.28, 3) * [1, 1, .8], "Stone", ("wedge", k), (6, 4, 2), rot=ang)
    a.ground_dirt(0.4, 0.9)
    a.ucx_beam((0, 0, -0.4), (0, 0, top), 0.185, 12)


def palisade(a):
    """One bay of sharpened logs, 2.5 m high, tied to two rails. Outside faces -Y."""
    r = rng("palisade")
    n = 11
    for k in range(n):
        x = (k + 0.5) * KEN / n
        h, rad = 2.45 + r.uniform(-.14, .12), 0.078 * r.uniform(0.88, 1.08)
        tip = np.array([x + r.uniform(-.02, .02), r.uniform(-.015, .015), h])
        log(a, (x, 0, -0.35), tip, rad, rad * 0.94, "WoodPale" if k % 4 == 1 else "WoodGrey", ("pale", k), rough=0.007, bow=0.004, seg=0.3, sides=(11, 7, 5), caps=(False, False))
        t = np.linspace(0, 2 * math.pi, a.pick(11, 7, 5), endpoint=False)
        cone = np.stack([np.stack([tip[0] + q * rad * 0.95 * np.cos(t), tip[1] + q * rad * 0.95 * np.sin(t), np.full_like(t, tip[2] + z)], -1) for q, z in ((1.0, -0.02), (0.62, 0.10), (0.06, 0.24))])
        a.loft(cone, quad_uv(np.stack(np.broadcast_arrays(0.17 + 0.05 * np.linspace(-1, 1, len(t) + 1)[None], np.array([[0], [.08], [.16]])), -1)), "WoodPale", caps=(False, True), tone=0.7)
    for j, z in enumerate((0.72, 1.86)):
        log(a, (0, 0.125, z), (KEN, 0.125, z + 0.01), 0.055, 0.050, "WoodGrey", ("rail", j), rough=0.005, sides=(10, 7, 5))
        for k in range(1, n, 2):
            lashing(a, ((k + 0.5) * KEN / n, 0.05, z), (0.25, 0.1, 1), 0.120, 3, 0.0065, ("tie", j, k), 0.25)
    a.ground_dirt(0.6, 0.95)
    a.ucx_box((KEN / 2, 0.02, 1.15), (KEN, 0.24, 2.75))


def watchtower(a):
    """Log tower, platform at 3.6 m, 2.6 m square, thatched. The ladder is on the +Y side."""
    r = rng("tower")
    S, P0 = 1.25, 3.6
    legs = []
    for sx in (-1, 1):
        for sy in (-1, 1):
            foot, top = np.array([sx * (S + 0.22), sy * (S + 0.22), -0.3]), np.array([sx * S * 0.96, sy * S * 0.96, 5.55])
            log(a, foot, top, 0.115, 0.085, "WoodGrey", ("leg", sx, sy), rough=0.008, seg=0.3, bow=0.003, sides=(14, 8, 5))
            a.ucx_beam(foot, top, 0.115)
            legs.append((foot, top))
            rock(a, (foot[0], foot[1], 0.03), (0.44, 0.40, 0.26), "Stone", ("base", sx, sy), (8, 4, 2))
    at = lambda leg, z: leg[0] + (leg[1] - leg[0]) * (z - leg[0][2]) / (leg[1][2] - leg[0][2])
    order = [(0, 1), (1, 3), (3, 2), (2, 0)]
    for k, (i, j) in enumerate(order):
        for z in (1.35, 2.6):
            log(a, at(legs[i], z), at(legs[j], z), 0.055, 0.050, "WoodGrey", ("girt", k, z), rough=0.004, sides=(9, 6, 4))
            for leg in (i, j):
                lashing(a, at(legs[leg], z), (0, 0, 1), 0.125, 3, 0.009, ("tie", k, z, leg), 0.35)
        if k != 1:
            log(a, at(legs[i], 0.35), at(legs[j], 2.5), 0.045, 0.040, "WoodGrey", ("brace", k), rough=0.004, sides=(9, 6, 4))
        log(a, at(legs[i], P0 - 0.10), at(legs[j], P0 - 0.10), 0.075, 0.070, "WoodGrey", ("ring", k), rough=0.004, sides=(10, 6, 4))
        for z in (P0 + 0.45, P0 + 0.92):
            log(a, at(legs[i], z), at(legs[j], z), 0.040, 0.038, "WoodGrey", ("rail", k, z), rough=0.003, sides=(8, 5, 4))
        log(a, at(legs[i], 5.42), at(legs[j], 5.42), 0.060, 0.055, "WoodGrey", ("plate", k), rough=0.004, sides=(9, 6, 4))
        if k != 1:                  # plank breastwork; the ladder side stays open
            p, q = at(legs[i], P0), at(legs[j], P0)
            d = (q - p) / 13
            out = unit(np.cross(q - p, [0, 0, 1]))
            out = out * np.sign(out @ (p + q))
            for b in range(1, 13):
                c = p + d * b + out * 0.05
                timber(a, c + [0, 0, 0.02], c + [0, 0, 0.98 + r.uniform(-.06, .10)], np.linalg.norm(d) * 0.94, 0.022, "WoodGrey", ("shield", k, b), up=out, bevel=0.003, wear=0.002, seg=0.5)
    x, k = -S - 0.12, 0
    while x < S + 0.08:
        w = r.uniform(0.16, 0.24)
        if not (abs(x + w / 2) < 0.34):
            timber(a, (x + w / 2, -S - 0.14, P0), (x + w / 2, S + 0.14, P0), w - 0.01, 0.040, "WoodGrey", ("deck", k), bevel=0.005, wear=0.003, seg=0.5)
        else:
            timber(a, (x + w / 2, -S - 0.14, P0), (x + w / 2, 0.52, P0), w - 0.01, 0.040, "WoodGrey", ("deck", k), bevel=0.005, wear=0.003, seg=0.5)
        x += w
        k += 1
    for s in (-1, 1):               # ladder through the hatch
        log(a, (s * 0.24, 2.05, 0.0), (s * 0.22, 0.72, P0 + 0.95), 0.036, 0.032, "WoodGrey", ("stile", s), rough=0.003, sides=(8, 5, 4))
    for k in range(12):
        f = (k + 0.8) / 14.5
        c = np.array([0, 2.05 + (0.72 - 2.05) * f, f * (P0 + 0.95)])
        log(a, c + [-0.27, 0, 0], c + [0.27, 0, 0], 0.021, 0.021, "WoodPale", ("rung", k), rough=0.002, sides=(7, 5, 3))
    apex = np.array([0, 0, 6.55])
    n, m = a.pick((49, 14), (25, 7), (13, 4))
    t, f = np.linspace(0, 2 * math.pi, n), np.linspace(0.02, 1, m)
    square = lambda t: (np.abs(np.cos(t)) ** 5 + np.abs(np.sin(t)) ** 5) ** (-1 / 5)
    for layer, (lift, mat) in enumerate(((0.0, "ThatchSooty"), (0.13, "ThatchWeathered"))):
        rad = 1.92 * f[None] * square(t)[:, None]
        G = np.stack([rad * np.cos(t)[:, None], rad * np.sin(t)[:, None], apex[2] + lift - 1.28 * f[None] ** 0.92 - 0.10 * (square(t)[:, None] - 1) * f[None]], -1)
        if layer:
            G[..., 2] += 0.035 * fbm(G, 2.4, 3, 6) + 0.012 * np.sin(38 * f)[None] * f[None]
        G[-1] = G[0]
        uv = np.stack(np.broadcast_arrays(t[:, None] * 1.6, f[None] * 2.1), -1) / 1.82
        slab(a, G[:, ::-1] if layer else G, 0.03, uv[:, ::-1] if layer else uv, mat, tone=0.4)
    edge = np.stack([1.92 * square(t) * np.cos(t), 1.92 * square(t) * np.sin(t), apex[2] - 1.20 - 0.10 * (square(t) - 1)], -1)
    pts = np.concatenate([edge + [0, 0, d] for d in (-0.04, 0.03, 0.09)])
    straw_fringe(a, pts, unit(pts * [1, 1, 0]) - [0, 0, 0.8], "eave", 1500, (0.10, 0.22), "ThatchCut", 0.008)
    for sx in (-1, 1):
        for sy in (-1, 1):
            log(a, (sx * 1.55, sy * 1.55, 5.20), apex - [0, 0, 0.08], 0.045, 0.035, "WoodGrey", ("hip", sx, sy), rough=0.003, sides=(8, 5, 4))
    lashing(a, apex + [0, 0, 0.10], (0, 0, 1), 0.10, 5, 0.014, "crown")
    a.ground_dirt(0.6, 0.9)
    a.ucx_box((0, -0.36, P0), (2.8, 2.05, 0.08))
    for s in (-1, 1):
        a.ucx_box((s * 0.88, 0.95, P0), (1.05, 0.75, 0.08))
        a.ucx_box((s * 1.27, 0, P0 + 0.5), (0.10, 2.6, 1.0))
    a.ucx_box((0, -1.27, P0 + 0.5), (2.6, 0.10, 1.0))
    a.ucx_hull([(1.95 * x, 1.95 * y, 5.2) for x in (-1, 1) for y in (-1, 1)] + [(0, 0, 6.7)])


def moat_bridge(a):
    """Plank bridge over a dry moat, 5.0 m long, 2.2 m wide, running along +X. The pivot is the near bank at deck height."""
    r = rng("bridge")
    L, half = 5.0, 1.1
    for s in (-1, -0.33, 0.33, 1):
        log(a, (-0.35, s * 0.86, -0.16), (L + 0.35, s * 0.86, -0.17), 0.115, 0.105, "WoodGrey", ("beam", s), rough=0.007, bow=0.002, sides=(12, 7, 5))
    for x in (1.45, L - 1.45):
        for s in (-1, 1):
            log(a, (x, s * 1.02, -2.3), (x, s * 0.88, -0.24), 0.10, 0.095, "WoodGrey", ("pile", x, s), rough=0.008, sides=(11, 7, 5))
        log(a, (x, -1.25, -0.33), (x, 1.25, -0.33), 0.085, 0.080, "WoodGrey", ("cap", x), rough=0.006, sides=(10, 6, 5))
        log(a, (x, -1.0, -1.9), (x, 0.95, -0.5), 0.045, 0.040, "WoodGrey", ("brace", x), rough=0.004, sides=(8, 5, 4))
        a.ucx_beam((x, -1.0, -2.3), (x, -0.88, -0.24), 0.10)
        a.ucx_beam((x, 1.0, -2.3), (x, 0.88, -0.24), 0.10)
    x, k = -0.22, 0
    while x < L + 0.1:
        w = r.uniform(0.17, 0.27)
        o = r.uniform(-.05, .05, 2)
        timber(a, (x + w / 2 + r.uniform(-.015, .015), -half + o[0], -0.022), (x + w / 2, half + o[1], -0.022 + r.uniform(-.004, .004)), w - 0.012, 0.042, "WoodPale" if k % 5 == 2 else "WoodGrey", ("deck", k), bevel=0.006, wear=0.004, bow=0.002)
        x += w
        k += 1
    for s in (-1, 1):               # low kerb instead of a railing, so that a fight can use the edge
        log(a, (-0.2, s * 1.02, 0.055), (L + 0.2, s * 1.03, 0.055), 0.060, 0.054, "WoodGrey", ("kerb", s), rough=0.005, sides=(10, 6, 5))
        for q in np.linspace(0.3, L - 0.3, 5):
            lashing(a, (q, s * 1.02, 0.02), (1, 0, 0), 0.085, 3, 0.008, ("tie", s, round(float(q), 2)), 0.1)
    for V, mask in zip(a.V, a.mask):
        walk = np.exp(-(V[:, 1] / 0.55) ** 2) * (V[:, 2] > -0.05)
        mask[:, 0] = np.maximum(mask[:, 0], np.maximum(0.55 * walk, 0.9 * smoothstep(-1.2, -2.2, V[:, 2])))
    a.ucx_box((L / 2, 0, -0.10), (L + 0.4, 2.2, 0.20))
    for s in (-1, 1):
        a.ucx_box((L / 2, s * 1.03, 0.03), (L + 0.4, 0.13, 0.17))


def camp_curtain(a):
    """Field curtain without any crest: five sewn lengths of undyed cloth on three stakes, 3.64 m long and 1.8 m high. Faces -Y."""
    L, H = 2 * KEN, 1.80
    r = rng("curtain")
    for k, x in enumerate((0.0, L / 2, L)):
        timber(a, (x, 0.03, -0.30), (x + r.uniform(-.01, .01), 0.03, H + 0.12), 0.050, 0.045, "WoodPale", ("stake", k), bevel=0.008, wear=0.003, bow=0.002)
    n, m = a.pick((150, 64), (60, 26), (22, 9))
    u, v = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, m), indexing="ij")
    hang = np.abs(np.sin(2 * math.pi * u))                          # between two stakes the top rope sags
    sag = 0.085 * hang ** 0.8
    x = 0.02 + u * (L - 0.04)
    flat = np.stack([x, 0 * x, v * 2.0], -1)
    fold = 0.045 * np.sin(2 * math.pi * u * 13 + 1.7 * noise(flat, 1.3, 3) * 2.0) * (0.35 + 0.65 * v)
    belly = 0.15 * hang * np.sin(math.pi * np.clip(v * 0.92, 0, 1)) + 0.05 * fbm(flat, 0.8, 2, 8) * v
    y = -0.005 - belly + fold * (0.4 + 0.6 * hang)
    tear = 0.05 * np.maximum(0, fbm(np.stack([u * 14, 0 * u, 0 * u], -1), 1.0, 3, 4)) * v ** 6
    z = H - sag * (1 - 0.35 * v) - (H - 0.10) * v + tear + 0.012 * np.sin(2 * math.pi * u * 26) * (1 - v) ** 8
    G = np.stack([x, y, z], -1)
    seam = np.zeros_like(u)
    for q in (0.2, 0.4, 0.6, 0.8):
        seam = np.maximum(seam, np.exp(-((v - q) / 0.006) ** 2))
    G[..., 1] -= 0.004 * seam
    stain = np.clip(0.85 * smoothstep(0.72, 1.02, v) + 0.45 * np.maximum(0, fbm(flat, 1.6, 4, 9)) + 0.25 * seam, 0, 0.9).reshape(-1)
    band = np.floor(v * 5 - 1e-6)
    tone = np.clip(0.42 + 0.16 * np.sin(band * 2.4 + 1) + 0.2 * noise(flat, 2.0, 5) - 0.3 * seam, 0, 1).reshape(-1)
    slab(a, G[:, ::-1], 0.0024, np.stack([x, v * H], -1)[:, ::-1] / 0.35, "Linen", tone=np.tile(tone.reshape(n, m)[:, ::-1].reshape(-1), 2), dirt=np.tile(stain.reshape(n, m)[:, ::-1].reshape(-1), 2))
    top = np.stack([np.linspace(-0.05, L + 0.05, a.pick(61, 31, 9)), 0 * np.linspace(0, 1, a.pick(61, 31, 9)) + 0.0, 0 * np.linspace(0, 1, a.pick(61, 31, 9))], -1)
    top[:, 2] = H + 0.035 - 0.085 * np.abs(np.sin(2 * math.pi * np.clip(top[:, 0] / L, 0, 1))) ** 0.8
    tube(a, top, 0.0085, "Rope", "line", a.pick(7, 5, 3), uv_rope=True)
    if a.detail < 2:
        for k in range(27):                        # loops that carry the cloth
            q = (k + 0.5) / 27
            i = int(q * (n - 1))
            t = np.linspace(0, 2 * math.pi, a.pick(13, 7))
            c = np.array([x[i, 0], 0.0, H - sag[i, 0] + 0.016])
            tube(a, c + np.stack([0 * t, 0.012 * np.cos(t), 0.034 * np.sin(t)], -1), 0.0052, "Linen", ("loop", k), a.pick(6, 4), caps=(False, False), dirt=0.2, tone=0.3)
    for s, x0 in ((-1, 0.0), (1, L)):
        rope(a, [(x0, 0.03, H + 0.03), (x0 + s * 0.02, 0.55, 0.95), (x0 + s * 0.04, 0.98, 0.02)], 0.008, ("guy", s), smooth=False)
        timber(a, (x0 + s * 0.04, 0.98, -0.2), (x0 + s * 0.045, 1.02, 0.14), 0.035, 0.030, "WoodPale", ("peg", s), bevel=0.006, wear=0.002)
    a.ground_dirt(0.2, 0.7)
    a.ucx_box((L / 2, -0.06, H / 2), (L, 0.22, H))


# Things of the road ------------------------------------------------------------------------------------------------
def _wheel(a, x, y, z, R, key, spokes=10):
    t = np.linspace(0, 2 * math.pi, a.pick(41, 25, 13))
    w = np.array([-0.045, 0.045])
    ring = lambda rad: np.stack([x + rad * np.cos(t)[:, None] + 0 * w, y + w[None] + 0 * t[:, None], z + rad * np.sin(t)[:, None] + 0 * w], -1)
    slab(a, ring(R - 0.045)[:, ::-1], 0.09, np.stack(np.broadcast_arrays(np.full((1, 2), 0.17) + w[None] / 1.6, t[:, None] * R / 1.6), -1), "WoodGrey", tone=0.35)
    slab(a, ring(R + 0.003)[:, ::-1], 0.008, np.stack(np.broadcast_arrays(w[None], t[:, None] * R), -1) / 0.9, "IronRust", tone=0.4, dirt=0.4)
    tube(a, [(x, y - 0.12, z), (x, y - 0.07, z), (x, y + 0.07, z), (x, y + 0.12, z)], [0.062, 0.090, 0.090, 0.062], "WoodGrey", (key, "hub"), a.pick(14, 9, 6), 0.003)
    for k in range(spokes):
        d = np.array([math.cos(2 * math.pi * k / spokes), 0, math.sin(2 * math.pi * k / spokes)])
        c = np.array([x, y, z])
        timber(a, c + d * 0.07, c + d * (R - 0.08), 0.042, 0.050, "WoodGrey", (key, k), up=(0, 1, 0), bevel=0.008, wear=0.003, seg=0.4)


def prison_cart(a):
    """Two-wheeled cage cart, shafts to +X, its gate (-X) hangs open and the rope is cut. The pivot is on the ground below the axle."""
    R, deck = 0.56, 0.74
    for s in (-1, 1):
        _wheel(a, 0, s * 0.80, R, R, ("wheel", s))
        a.ucx_beam((0, s * 0.75, R), (0, s * 0.86, R), R, 12)
    log(a, (0, -0.93, R), (0, 0.93, R), 0.048, 0.048, "WoodGrey", "axle", rough=0.003, sides=(10, 7, 5))
    for s in (-1, 1):
        timber(a, (-1.12, s * 0.52, deck - 0.07), (2.55, s * 0.42, deck + 0.02), 0.085, 0.10, "WoodGrey", ("shaft", s), bevel=0.012, wear=0.006)
        timber(a, (-0.12, s * 0.52, R + 0.02), (0.12, s * 0.52, R + 0.02), 0.09, 0.14, "WoodGrey", ("block", s), bevel=0.01, wear=0.004)
    log(a, (2.42, -0.60, deck + 0.05), (2.42, 0.60, deck + 0.05), 0.040, 0.038, "WoodGrey", "yoke", rough=0.004, sides=(10, 6, 5))
    timber(a, (2.25, 0, deck - 0.02), (2.28, 0, 0.0), 0.06, 0.055, "WoodGrey", "prop", bevel=0.01, wear=0.004)
    r = rng("cart")
    for k in range(9):
        x = -1.08 + 0.265 * k
        timber(a, (x + 0.12, -0.66, deck + 0.005), (x + 0.12, 0.66, deck + 0.005 + r.uniform(-.003, .004)), 0.25, 0.032, "WoodGrey", ("deck", k), bevel=0.004, wear=0.003)
    x0, x1, top = -1.10, 1.16, deck + 1.30
    for sx, x in ((-1, x0), (1, x1)):
        for s in (-1, 1):
            timber(a, (x, s * 0.60, deck), (x, s * 0.60, top + 0.05), 0.085, 0.085, "WoodGrey", ("post", sx, s), bevel=0.012, wear=0.006, bow=0.002)
        timber(a, (x, -0.66, top), (x, 0.66, top), 0.075, 0.080, "WoodGrey", ("lintel", sx), bevel=0.01, wear=0.005)
    for s in (-1, 1):
        for z in (deck + 0.42, top):
            timber(a, (x0, s * 0.60, z), (x1, s * 0.60, z), 0.060, 0.075, "WoodGrey", ("rail", s, z), bevel=0.01, wear=0.004)
        for k in range(1, 9):
            x = x0 + (x1 - x0) * k / 9
            log(a, (x, s * 0.60, deck + 0.02), (x + r.uniform(-.008, .008), s * 0.60, top), 0.026, 0.025, "WoodGrey", ("bar", s, k), rough=0.003, sides=(8, 5, 4))
    for k in range(1, 5):
        y = -0.60 + 1.2 * k / 5
        log(a, (x1, y, deck + 0.02), (x1, y, top), 0.026, 0.025, "WoodGrey", ("front", k), rough=0.003, sides=(8, 5, 4))
    for k in range(7):
        x = x0 + 0.12 + (x1 - x0 - 0.24) * k / 6
        log(a, (x, -0.63, top + 0.065), (x, 0.63, top + 0.065), 0.026, 0.024, "WoodGrey", ("roof", k), rough=0.003, sides=(8, 5, 4))
    hinge, d = np.array([x0 - 0.05, 0.58, 0]), unit(np.array([-0.94, 0.34, 0]))
    for z in (deck + 0.10, deck + 0.62, deck + 1.16):
        timber(a, hinge + [0, 0, z], hinge + d * 1.12 + [0, 0, z - 0.03], 0.050, 0.060, "WoodGrey", ("gate", z), bevel=0.008, wear=0.004)
    for k in range(5):
        p = hinge + d * (0.04 + 1.04 * k / 4)
        log(a, p + [0, 0, deck + 0.05 - 0.007 * k], p + [0, 0, deck + 1.22 - 0.007 * k], 0.025, 0.024, "WoodGrey", ("gatebar", k), rough=0.003, sides=(8, 5, 4))
    for s, z in ((-1, deck + 0.62), (1, deck + 0.25), (1, deck + 1.1)):
        lashing(a, (x0 - 0.02, s * 0.60, z), (0, 0, 1), 0.066, 5, 0.009, ("tie", s, z), 0.15)
    rope(a, [(x0 - 0.05, -0.64, deck + 0.60), (x0 - 0.09, -0.66, deck + 0.40), (x0 - 0.06, -0.63, deck + 0.18), (x0 - 0.10, -0.68, deck + 0.02)], 0.009, "cut")
    blades(a, np.tile([x0 - 0.10, -0.68, deck + 0.02], (a.pick(16, 8, 3), 1)), rng("fray").normal(0, 0.4, (a.pick(16, 8, 3), 3)) - [0, 0, 1], 0.05, 0.003, "Rope", "fray", 0.1)
    n = a.pick(420, 160, 40)          # straw on the floor of the cage
    g = rng("straw")
    base = np.stack([g.uniform(x0 + .1, x1 - .1, n), g.uniform(-.52, .52, n), deck + 0.03 + g.uniform(0, .02, n)], -1)
    blades(a, base, np.stack([g.normal(0, 1, n), g.normal(0, 1, n), g.uniform(0, .25, n)], -1), g.uniform(0.10, 0.28, n), 0.006 * a.pick(1, 1.7, 3), "StrawGold", "bed", 0.05)
    a.ground_dirt(0.75, 0.9)
    a.ucx_box(((x0 + x1) / 2, 0, deck), (x1 - x0 + 0.1, 1.32, 0.10))
    for s in (-1, 1):
        a.ucx_box(((x0 + x1) / 2, s * 0.60, deck + 0.68), (x1 - x0, 0.10, 1.32))
        a.ucx_box((1.85, s * 0.45, deck), (1.35, 0.12, 0.12))
    a.ucx_box((x1, 0, deck + 0.68), (0.10, 1.2, 1.32))
    a.ucx_box((x0 + (x1 - x0) / 2, 0, top + 0.05), (x1 - x0, 1.3, 0.10))
    c = hinge + d * 0.56 + [0, 0, deck + 0.62]
    a.ucx_box(c, (1.12, 0.08, 1.20), np.stack([d, [-d[1], d[0], 0], [0, 0, 1]], 1))


def _chest(a, open_lid):
    W, D, H = 0.74, 0.44, 0.40
    th = 0.024
    for s in (-1, 1):
        for k in range(2):
            z = 0.04 + (H - 0.04) * (k + 0.5) / 2
            timber(a, (-W / 2, s * (D / 2 - th / 2), z), (W / 2, s * (D / 2 - th / 2), z), th, (H - 0.04) / 2 - 0.003, "WoodDark", ("side", s, k), bevel=0.004, wear=0.002, bow=0, seg=0.3)
        for k in range(2):
            z = 0.04 + (H - 0.04) * (k + 0.5) / 2
            timber(a, (s * (W / 2 - th / 2), -D / 2 + th, z), (s * (W / 2 - th / 2), D / 2 - th, z), th, (H - 0.04) / 2 - 0.003, "WoodDark", ("end", s, k), bevel=0.004, wear=0.002, bow=0, seg=0.3)
        timber(a, (-W / 2 + .03, s * (D / 2 - 0.05), 0.02), (W / 2 - .03, s * (D / 2 - 0.05), 0.02), 0.05, 0.04, "WoodDark", ("foot", s), bevel=0.006, wear=0.003, bow=0)
    for k in range(3):
        y = -D / 2 + th + (D - 2 * th) * (k + 0.5) / 3
        timber(a, (-W / 2 + th, y, 0.055), (W / 2 - th, y, 0.055), (D - 2 * th) / 3 - 0.002, 0.018, "WoodDark", ("floor", k), bevel=0.002, wear=0.001, bow=0, seg=1)

    def plate(c, sx, sy, sz, key):
        timber(a, np.array(c) - [sx / 2, 0, 0], np.array(c) + [sx / 2, 0, 0], sy, sz, "IronForged", key, bevel=0.0008, wear=0.0005, bow=0, seg=0.1, dirt=0.45)

    for sx in (-1, 1):
        for z in (0.075, H - 0.035):
            for sy in (-1, 1):
                plate((sx * (W / 2 - 0.055), sy * (D / 2 + 0.0015), z), 0.12, 0.004, 0.05, ("corner", sx, sy, z))
        t = np.linspace(-1, 1, a.pick(9, 5, 3))
        tube(a, np.stack([np.full_like(t, sx * (W / 2 + 0.018)) + sx * 0.010 * (1 - t ** 2), 0.07 * t, 0.255 - 0.045 * (1 - t ** 2)], -1), 0.0055, "IronForged", ("handle", sx), a.pick(7, 5, 3))
    plate((0, -D / 2 - 0.002, H - 0.06), 0.13, 0.006, 0.12, "lock")
    ang = math.radians(112) if open_lid else 0.0
    ca, sa = math.cos(ang), math.sin(ang)
    hinge = np.array([0, D / 2, H + 0.002])
    M = np.array([[1, 0, 0], [0, ca, sa], [0, -sa, ca]])
    place = lambda p: hinge + M.T @ (np.array(p, float) - [0, D / 2, 0])
    up = M.T @ np.array([0, 0, 1.0])
    for k in range(3):
        y = -D / 2 + D * (k + 0.5) / 3
        timber(a, place((-W / 2 - .01, y, 0.014)), place((W / 2 + .01, y, 0.014)), D / 3 - 0.002, 0.026, "WoodDark", ("lid", k), up=up, bevel=0.004, wear=0.002, bow=0, seg=0.3)
    for sx in (-1, 1):
        timber(a, place((sx * (W / 2 - 0.09), -D / 2, 0.030)), place((sx * (W / 2 - 0.09), D / 2, 0.030)), 0.045, 0.004, "IronForged", ("band", sx), up=up, bevel=0.0008, wear=0.0005, bow=0, seg=0.1)
    if open_lid:                     # forced: splintered rim, a few torn leaves left behind
        g = rng("pages")
        for k in range(13):
            inside = k < 5
            c = np.array([g.uniform(-.25, .25), g.uniform(-.12, .12), 0.070 + 0.004 * k]) if inside else np.array([g.uniform(-.62, .62), -D / 2 - g.uniform(0.08, 0.55), 0.004 + 0.001 * k])
            yaw = g.uniform(0, math.pi)
            e, f = np.array([math.cos(yaw), math.sin(yaw), 0]), np.array([-math.sin(yaw), math.cos(yaw), 0])
            u, v = np.meshgrid(np.linspace(-.5, .5, a.pick(8, 4, 2)), np.linspace(-.5, .5, a.pick(8, 4, 2)), indexing="ij")
            G = c + (u * 0.17)[..., None] * e + (v * 0.25 * (1 - 0.25 * (u > 0.2) * g.random()))[..., None] * f
            G[..., 2] += 0.022 * np.abs(u + v) ** 1.5 * g.uniform(0.2, 1.2) + 0.006 * (1 + noise(G, 14.0, k))
            slab(a, G, 0.0010, np.stack([u * 0.17, v * 0.25], -1) / 0.35 + g.random(2), "Paper", tone=g.uniform(0.3, 0.7), dirt=g.uniform(0.1, 0.45))
        for k in range(5 if a.detail < 2 else 0):
            p = np.array([-0.06 + 0.03 * k, -D / 2 + 0.01, H - 0.01])
            timber(a, p, p + [g.uniform(-.01, .01), -g.uniform(.01, .03), g.uniform(.02, .05)], 0.012, 0.006, "WoodPale", ("split", k), bevel=0.001, wear=0.001, taper=0.2, bow=0)
    a.ground_dirt(0.06, 0.6)
    a.ucx_box((0, 0, H / 2), (W, D, H))


def ledger_chest(a):
    _chest(a, True)


def money_chest(a):
    _chest(a, False)


def ledger_book(a):
    """A thick stitched register without a title. The pivot is the centre of the back cover, spine to -X."""
    W, D, T = 0.185, 0.265, 0.034
    n = a.pick(24, 9, 3)
    for k in range(n):
        g = rng("leaf", k)
        z = 0.002 + (T - 0.004) * (k + 0.5) / n
        c = np.array([g.uniform(-.0015, .0015), g.uniform(-.0015, .0015), z])
        box(a, c, (W - 0.004, D - 0.004, (T - 0.004) / n * 0.92), "Paper", ("leaf", k), tone=g.uniform(0.35, 0.65))
    for z in (0.001, T - 0.001):
        u, v = np.meshgrid(np.linspace(-.5, .5, a.pick(9, 4, 2)), np.linspace(-.5, .5, a.pick(9, 4, 2)), indexing="ij")
        G = np.stack([u * W, v * D, z + 0.004 * np.maximum(0, u + np.abs(v) - 0.55) + 0 * u], -1)
        slab(a, G, 0.0016, np.stack([u * W, v * D], -1) / 0.27, "HempDyed", tone=0.5, dirt=0.25)
    if a.detail < 2:
        for k in range(4):
            y = -0.10 + 0.067 * k
            tube(a, [(-W / 2 + 0.012, y, T + 0.0012), (-W / 2 - 0.001, y, T), (-W / 2 - 0.001, y, 0), (-W / 2 + 0.012, y, -0.001)], 0.0010, "Linen", ("stitch", k), 4)
        tube(a, [(-W / 2 + 0.012, -0.128, T + 0.0012), (-W / 2 + 0.012, 0.128, T + 0.0012)], 0.0010, "Linen", "line", 4)
    a.ucx_box((0, 0, T / 2), (W, D, T))


def peddler_pack(a):
    """Pack frame of a travelling trader: drawers, a tied bundle, rolled mats, a pot and a gourd. Straps are on the +Y side."""
    for s in (-1, 1):
        timber(a, (s * 0.24, 0.13, 0.0), (s * 0.235, 0.13, 1.18), 0.038, 0.034, "WoodDark", ("rail", s), bevel=0.006, wear=0.003)
        timber(a, (s * 0.24, -0.16, 0.0), (s * 0.24, -0.16, 0.60), 0.034, 0.034, "WoodDark", ("leg", s), bevel=0.006, wear=0.003)
    for z in (0.10, 0.61):
        for y in (-0.16, 0.13):
            timber(a, (-0.25, y, z), (0.25, y, z), 0.030, 0.030, "WoodDark", ("cross", z, y), bevel=0.005, wear=0.002)
    for z in (0.86, 1.10):
        bamboo(a, (-0.26, 0.13, z), (0.26, 0.13, z), 0.012, 0.011, ("bar", z), node=0.2)
    for k in range(3):              # chest of drawers
        z = 0.20 + 0.155 * k
        timber(a, (-0.215, -0.015, z), (0.215, -0.015, z), 0.255, 0.148, "WoodHandle", ("drawer", k), bevel=0.005, wear=0.002, bow=0, seg=0.3)
        for s in (-1, 1):
            timber(a, (s * 0.105 - .095, -0.1455, z), (s * 0.105 + .095, -0.1455, z), 0.010, 0.120, "WoodPale", ("front", k, s), bevel=0.003, wear=0.001, bow=0, seg=1, tone=0.2)
            tube(a, [(s * 0.105, -0.150, z), (s * 0.105, -0.166, z)], [0.007, 0.010], "IronForged", ("knob", k, s), a.pick(8, 6, 4))
    # Cloth bundle tied crosswise.
    n, m = a.pick((40, 22), (20, 12), (10, 6))
    t, f = np.linspace(0, 2 * math.pi, n), np.linspace(0.02, 0.98, m)
    rr = np.sin(math.pi * f) ** 0.52
    G = np.stack([0.245 * rr[None] * np.cos(t)[:, None], -0.02 + 0.165 * rr[None] * np.sin(t)[:, None], 0.645 + 0.27 * (0.5 - 0.5 * np.cos(math.pi * f))[None] + 0 * t[:, None]], -1)
    out = unit(G - [0, -0.02, 0.76])
    G = G + out * (0.016 * fbm(G, 7.0, 3, 4) + 0.010 * np.sin(7 * t)[:, None] * smoothstep(0.55, 0.95, f)[None])[..., None]
    G[-1] = G[0]
    slab(a, G, 0.003, np.stack(np.broadcast_arrays(t[:, None] * 0.22, f[None] * 0.45), -1) / 0.35, "ClothOchre", tone=np.tile(np.clip(0.5 + 0.35 * fbm(G, 8.0, 3, 9), 0, 1).reshape(-1), 2), dirt=0.25)
    c = np.array([0, -0.02, 0.925])
    for k, (dx, dy) in enumerate(((0.13, 0.03), (-0.12, 0.05), (0.03, -0.10), (-0.03, 0.10))):
        rope(a, [c, c + [dx * .5, dy * .5, 0.045], c + [dx, dy, 0.030], c + [dx * 1.25, dy * 1.3, -0.03]], 0.016, ("ear", k), "ClothOchre", dirt=0.2)
    # Rolled mats on top, tied to the bars.
    for k, (z, rad) in enumerate(((1.085, 0.060), (1.195, 0.048))):
        s = np.linspace(-0.33, 0.33, a.pick(18, 8, 3))
        tube(a, np.stack([s, 0 * s + 0.04, z + 0 * s], -1), rad, "StrawGold", ("mat", k), a.pick(16, 10, 6), 0.004)
        for x in (-0.19, 0.18):
            lashing(a, (x, 0.04, z), (1, 0, 0), rad + 0.004, 3, 0.004, ("mattie", k, x))
    lathe(a, [(0.0, .02), (0.004, .060), (0.03, .088), (0.075, .092), (0.088, .080), (0.090, .070), (0.060, .070), (0.015, .055)], "IronRust", axis="z", centre=(0.325, -0.03, 0.30), sides=(24, 12, 7), caps=(True, True), dirt=0.3)
    rope(a, [(0.325, -0.03, 0.37), (0.30, 0.02, 0.50), (0.25, 0.12, 0.62)], 0.004, "pot")
    lathe(a, [(0.0, .01), (0.01, .040), (0.05, .058), (0.09, .045), (0.115, .026), (0.145, .032), (0.175, .022), (0.20, .010), (0.225, .008)], "WoodHandle", axis="z", centre=(-0.31, -0.06, 0.36), sides=(18, 10, 6))
    rope(a, [(-0.31, -0.06, 0.58), (-0.28, 0.0, 0.70), (-0.25, 0.12, 0.84)], 0.003, "gourd")
    for s in (-1, 1):
        rope(a, [(s * 0.13, 0.15, 0.86), (s * 0.15, 0.25, 0.74), (s * 0.16, 0.26, 0.45), (s * 0.20, 0.15, 0.16)], 0.013, ("strap", s), "Rope")
    a.ground_dirt(0.08, 0.6)
    a.ucx_box((0, 0, 0.60), (0.66, 0.40, 1.20))


def wood_tag(a):
    """Small wooden name tag with a cord, as Arin hung them in the well. Its strokes are scratches, not a legible word."""
    timber(a, (0, 0, -0.115), (0, 0, 0.0), 0.052, 0.008, "WoodPale", "tag", up=(0, 1, 0), bevel=0.002, wear=0.001, bow=0, seg=0.03, tone=0.45, dirt=0.15)
    rope(a, [(0, -0.004, -0.012), (0.006, -0.008, 0.02), (0, 0, 0.055), (-0.006, 0.008, 0.02), (0, 0.004, -0.012)], 0.0016, "cord")
    g = rng("ink")
    for k in range(6 if a.detail < 2 else 0):
        z = -0.030 - 0.013 * k
        w = g.uniform(0.008, 0.016)
        p, q = np.array([-w, -0.0046, z]), np.array([w, -0.0046, z + 0.006])
        timber(a, p, q, 0.0006, 0.0028, "LacquerBlack", ("ink", k), bevel=0.0001, wear=0, bow=0, taper=0.4)
    a.ucx_box((0, 0, -0.057), (0.052, 0.010, 0.115))


def field_stone(a, centre, size, key, rot=0.0, square=0.45, **mask):
    """A split, blocky stone: a rounded box cut by a few planes."""
    from hata_mesh import box_uv, cube_sphere
    V, F = cube_sphere(a.pick(4, 3, 1))
    r = rng(a.name, key, "field")
    V = np.sign(V) * np.abs(V) ** square
    for n in unit(r.normal(size=(5, 3))):
        d = V @ n
        h = r.uniform(0.95, 1.25)
        V = V - np.where(d > h, (d - h) * 0.95, 0.0)[:, None] * n
    V = V * (1 + 0.055 * fbm(V + r.uniform(0, 90, 3), 1.7, a.pick(3, 2, 1), 2))[:, None] * np.asarray(size, float) / 2
    c, s = math.cos(rot), math.sin(rot)
    V = V @ np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]])
    a.add(V + np.asarray(centre, float), F, box_uv(V, F, "Stone") + r.random(2), "Stone", tone=r.uniform(.1, .85), **mask)


# Graves, shrine, stonework -------------------------------------------------------------------------------------------
def _grave(kind):
    def natural(a):
        import bmesh
        bm = bmesh.new()
        r = rng("grave-natural")
        for k in range(9):
            f = k / 8
            _uv_sphere(bm, (0.02 * math.sin(k), 0, 0.10 + 0.72 * f), (0.20 * (1 - 0.35 * f ** 2) * r.uniform(.94, 1.06), 0.085 * r.uniform(.9, 1.1), 0.14), seg=16)
        carve(a, bm, "Stone", 0.018, (3600, 1200, 260), rough=0.010, smooth=8, tone=0.4)
        rock(a, (0, 0, 0.01), (0.62, 0.44, 0.20), "Stone", "base", (8, 5, 3))
        a.ucx_box((0, 0, 0.46), (0.42, 0.20, 0.92))

    def rings(a):
        """Five stacked shapes: cube, ball, roof, half ball, jewel."""
        timber(a, (0, 0, 0.0), (0, 0, 0.22), 0.30, 0.30, "Stone", "cube", bevel=0.02, wear=0.012, bow=0, seg=0.06)
        lathe(a, [(0.215, .06), (0.225, .105), (0.27, .142), (0.33, .150), (0.385, .130), (0.42, .09)], "StoneMossy", axis="z", sides=(24, 12, 7), tone=0.4)
        P = [(0.415, 0.165), (0.445, 0.175), (0.475, 0.140), (0.53, 0.085), (0.56, 0.070)]
        lathe(a, P, "Stone", axis="z", sides=(24, 12, 8), shape=lambda t: np.tile((np.abs(np.cos(t)) ** 6 + np.abs(np.sin(t)) ** 6) ** (-1 / 6), (2, 1)), tone=0.45)
        lathe(a, [(0.555, .050), (0.575, .085), (0.615, .092), (0.625, .070)], "Stone", axis="z", sides=(18, 10, 6), tone=0.4)
        lathe(a, [(0.62, .040), (0.645, .062), (0.69, .058), (0.735, .024), (0.755, .004)], "Stone", axis="z", centre=(0.008, 0, 0), sides=(18, 10, 6), tone=0.35)
        a.ucx_box((0, 0, 0.38), (0.32, 0.32, 0.76))

    def chiselled(a):
        """Square pillar whose inscription has been hacked away; the scar is fresh and pale."""
        timber(a, (0, 0, 0.16), (0.02, 0.03, 1.02), 0.27, 0.25, "Stone", "shaft", bevel=0.022, wear=0.008, bow=0, seg=0.06, tone=0.3)
        timber(a, (-0.24, 0, 0.08), (0.24, 0, 0.08), 0.46, 0.18, "Stone", "plinth", bevel=0.02, wear=0.010, bow=0, seg=0.08)
        n, m = a.pick((22, 50), (11, 24), (5, 9))
        u, v = np.meshgrid(np.linspace(-1, 1, n), np.linspace(0, 1, m), indexing="ij")
        P = np.stack([u * 0.100 + 0.02 * (0.1 + 0.8 * v), -0.128 + 0.03 * (0.1 + 0.8 * v), 0.26 + 0.64 * v], -1)
        edge = np.minimum(1 - np.abs(u), np.minimum(v, 1 - v) * 3)
        chip = np.abs(noise(P * [1, 1, 0.55], 48.0, 3)) + 0.6 * np.abs(noise(P, 90.0, 4))
        P[..., 1] += -0.0025 + 0.018 * chip * smoothstep(0.0, 0.2, edge) - 0.003 * smoothstep(0.2, 0, edge)
        F = np.stack([np.arange(n * m).reshape(n, m)[:-1, :-1], np.arange(n * m).reshape(n, m)[1:, :-1], np.arange(n * m).reshape(n, m)[1:, 1:], np.arange(n * m).reshape(n, m)[:-1, 1:]], -1).reshape(-1, 4)
        a.add(P, F, (P[..., [0, 2]].reshape(-1, 2) / 1.4)[F.reshape(-1)], "StoneFresh", tone=np.clip(0.7 - 0.7 * chip, 0, 1).reshape(-1))
        g = rng("chips")
        for k in range(12):
            rock(a, (g.uniform(-.3, .3), -0.26 - g.uniform(0, .25), 0.012), g.uniform(0.02, 0.07, 3), "StoneFresh", ("chip", k), (3, 2, 1), rot=k)
        a.ucx_box((0.01, 0.01, 0.51), (0.30, 0.28, 1.02))
        a.ucx_box((0, 0, 0.08), (0.48, 0.46, 0.18))

    def finish(a):
        dict(natural=natural, rings=rings, chiselled=chiselled)[kind](a)
        a.ground_dirt(0.22, 0.8)
        a.weather_moss(0.8 if kind != "chiselled" else 0.4, 3.0, 5)
    return finish


def shrine(a):
    """Roadside shrine: a small shingled house on a stone base with a straw rope, a cup and a fallen offering. Faces -Y."""
    for k in range(2):
        s = 0.92 - 0.20 * k
        timber(a, (-s / 2, 0, 0.09 + 0.17 * k), (s / 2, 0, 0.09 + 0.17 * k), s * 0.86, 0.17, "Stone", ("base", k), bevel=0.02, wear=0.011, bow=0, seg=0.09)
    z0 = 0.345
    for sx in (-1, 1):
        for sy in (-1, 1):
            timber(a, (sx * 0.235, sy * 0.20, z0), (sx * 0.235, sy * 0.20, z0 + 0.56), 0.042, 0.042, "WoodGrey", ("post", sx, sy), bevel=0.005, wear=0.003, bow=0)
    timber(a, (-0.33, -0.03, z0 + 0.03), (0.33, -0.03, z0 + 0.03), 0.56, 0.030, "WoodGrey", "floor", bevel=0.005, wear=0.003, bow=0)
    for k in range(4):
        timber(a, (-0.18 + 0.12 * k, 0.19, z0 + 0.05), (-0.18 + 0.12 * k, 0.19, z0 + 0.55), 0.118, 0.014, "WoodGrey", ("back", k), up=(0, 1, 0), bevel=0.002, wear=0.001, bow=0)
        for sx in (-1, 1):
            if k < 3:
                timber(a, (sx * 0.232, -0.125 + 0.125 * k, z0 + 0.05), (sx * 0.232, -0.125 + 0.125 * k, z0 + 0.55), 0.123, 0.014, "WoodGrey", ("side", sx, k), up=(1, 0, 0), bevel=0.002, wear=0.001, bow=0)
    for sx in (-1, 1):              # lattice doors, one ajar
        ang = math.radians(48) if sx > 0 else 0.0
        h = np.array([sx * 0.215, -0.205, z0 + 0.07])
        d = np.array([-sx * math.cos(ang), -math.sin(ang), 0])
        for q in (0.012, 0.10, 0.198):
            timber(a, h + d * q, h + d * q + [0, 0, 0.44], 0.020, 0.016, "WoodGrey", ("stile", sx, q), up=np.cross(d, [0, 0, 1]), bevel=0.002, wear=0.001, bow=0)
        for q in np.linspace(0.01, 0.43, 7):
            timber(a, h + [0, 0, q], h + d * 0.205 + [0, 0, q], 0.012, 0.016, "WoodGrey", ("bar", sx, round(float(q), 3)), bevel=0.002, wear=0.001, bow=0)
    ridge, pitch = np.array([0, 0.0, z0 + 0.86]), math.radians(36)
    r = rng("shrine")
    for s in (-1, 1):
        down, up = np.array([0, s * math.cos(pitch), -math.sin(pitch)]), np.array([0, s * math.sin(pitch), math.cos(pitch)])
        for q in range(5):
            for k in range(8):
                c = ridge + [-0.42 + 0.12 * k, 0, 0] + down * (0.06 + 0.105 * q) + up * (0.012 + 0.006 * (q % 2) + r.uniform(0, .004))
                box(a, c, (0.118, 0.17, 0.010), "WoodGrey", ("shingle", s, q, k), np.stack([[s, 0, 0], down, up], 1) @ np.array([[1, 0, 0], [0, 1, 0], [0, 0.06, 1]]), tone=r.uniform(0, .8))
        timber(a, ridge + [-0.44, 0, -0.01] + down * 0.02, ridge + [-0.44, 0, -0.01] + down * 0.56, 0.022, 0.050, "WoodGrey", ("bargeL", s), up=up, bevel=0.003, wear=0.002, bow=0)
        timber(a, ridge + [0.46, 0, -0.01] + down * 0.02, ridge + [0.46, 0, -0.01] + down * 0.56, 0.022, 0.050, "WoodGrey", ("bargeR", s), up=up, bevel=0.003, wear=0.002, bow=0)
    timber(a, ridge + [-0.50, 0, 0.035], ridge + [0.52, 0, 0.035], 0.075, 0.045, "WoodGrey", "ridge", bevel=0.008, wear=0.004, bow=0)
    t = np.linspace(-1, 1, a.pick(25, 13, 6))
    P = np.stack([0.27 * t, 0 * t - 0.245, z0 + 0.50 - 0.055 * (1 - t ** 2)], -1)
    tube(a, P, 0.014 + 0.012 * (1 - t ** 2), "Rope", "sacred", a.pick(10, 6, 4), uv_rope=True)
    for k, x in enumerate((-0.15, -0.05, 0.05, 0.15)):       # folded paper strips
        z = z0 + 0.50 - 0.055 * (1 - (x / 0.27) ** 2)
        w = np.array([-.016, .016])
        steps = np.array([(0, 0), (0, -.05), (.016, -.05), (.016, -.10), (.032, -.10), (.032, -.15)])
        G = np.stack([x + steps[:, None, 0] - 0.016 + w[None], -0.262 - 0.006 * np.arange(6)[:, None] + 0 * w[None], z + steps[:, None, 1] + 0 * w[None]], -1)
        G[2::2, :, 2] -= 0.0006
        slab(a, G, 0.0010, np.stack(np.broadcast_arrays(w[None], np.linspace(0, .15, 6)[:, None]), -1) / 0.35, "Paper", tone=0.6, dirt=0.15)
    lathe(a, [(0.0, .016), (0.002, .026), (0.030, .036), (0.032, .033), (0.008, .020)], "ClayBaked", axis="z", centre=(-0.12, -0.27, z0 + 0.045), sides=(18, 10, 6), tone=0.6)
    for k, (x, y, rad) in enumerate(((0.13, -0.40, 0.036), (0.20, -0.36, 0.033), (0.02, -0.41, 0.034))):
        rock(a, (x, y, 0.262 + rad * 0.8), (rad * 2, rad * 2, rad * 1.7), "FruitPersimmon", ("fruit", k), (6, 4, 2), cuts=2, rough=0.01, tone=0.5)
    a.ground_dirt(0.30, 0.8)
    a.weather_moss(0.75, 2.6, 5)
    a.ucx_box((0, 0, 0.17), (0.92, 0.80, 0.34))
    a.ucx_box((0, 0, 0.75), (0.60, 0.52, 0.80))
    a.ucx_hull([(x, y, z) for x in (-0.5, 0.52) for y, z in ((-0.48, z0 + 0.50), (0.48, z0 + 0.50), (0, z0 + 0.92))])


def charcoal_kiln(a):
    """Earthen charcoal kiln, 2.9 m across, with a stone mouth on the -Y side and cut wood beside it."""
    n, m = a.pick((90, 34), (44, 16), (20, 8))
    t, f = np.linspace(0, 2 * math.pi, n), np.linspace(0, 1, m)
    ang = f * math.pi / 2
    flat = lambda p: np.sign(p) * np.abs(p) ** 0.82
    G = np.stack([1.42 * flat(np.cos(ang))[None] * np.cos(t)[:, None], 1.50 * flat(np.cos(ang))[None] * np.sin(t)[:, None], 1.32 * np.sin(ang)[None] ** 1.1 + 0 * t[:, None]], -1)
    G[..., 2] -= 0.05 * (1 - np.sin(ang))[None]
    out = unit(G - [0, 0, -0.2])
    G = G + out * (0.050 * fbm(G, 1.6, 4, 3) + 0.012 * fbm(G, 9.0, 2, 5))[..., None]
    mouth = np.exp(-((np.angle(np.exp(1j * (t + math.pi / 2))) / 0.20) ** 2))[:, None] * smoothstep(0.62, 0.42, G[..., 2])
    G = G + mouth[..., None] * np.array([0, 0.30, 0])
    G[-1] = G[0]
    soot = np.clip(0.95 * np.exp(-(((np.angle(np.exp(1j * (t + math.pi / 2)))[:, None]) / 0.42) ** 2)) * smoothstep(1.25, 0.5, G[..., 2]) + 0.7 * np.exp(-((np.hypot(G[..., 0], G[..., 1] - 0.72) / 0.35) ** 2)) + 0.25 * fbm(G, 2.0, 3, 8), 0, 1)
    uv = np.stack([np.broadcast_to(t[:, None] * 1.3, G.shape[:2]), np.broadcast_to(f[None] * 2.0, G.shape[:2])], -1) / 1.3
    q = np.arange(n * m).reshape(n, m)
    F = np.stack([q[:-1, :-1], q[1:, :-1], q[1:, 1:], q[:-1, 1:]], -1).reshape(-1, 4)
    a.add(G, F, uv.reshape(-1, 2)[F.reshape(-1)], "ClayBaked", dirt=soot.reshape(-1), tone=np.clip(0.5 + 0.4 * fbm(G, 3.0, 3, 7), 0, 1).reshape(-1))
    for k in range(7):              # stones around the mouth, and the black opening
        ang_ = math.pi * k / 6
        rock(a, (0.40 * math.cos(ang_), -1.46, 0.10 + 0.52 * math.sin(ang_)), (0.27, 0.36, 0.25), "Stone", ("arch", k), (6, 4, 2), rot=0.2 * k)
    c = np.linspace(0, math.pi, a.pick(13, 9, 6))
    D = np.concatenate([[[0.34, -1.36, -0.02]], np.stack([0.34 * np.cos(c), 0 * c - 1.36, 0.06 + 0.46 * np.sin(c)], -1), [[-0.34, -1.36, -0.02]]])
    a.add(D, [tuple(range(len(D)))[::-1]], D[::-1, [0, 2]], "WoodCharred", tone=0.0)
    for k in range(5):
        g = rng("char", k)
        p = np.array([g.uniform(-.25, .25), -1.42 - g.uniform(0.0, 0.5), 0.05])
        log(a, p, p + [g.uniform(-.25, .25), g.uniform(-.2, .2), g.uniform(0, .05)], 0.035, 0.030, "WoodCharred", ("coal", k), sides=(8, 5, 4))
    lathe(a, [(1.02, .17), (1.10, .15), (1.42, .115), (1.45, .125), (1.45, .085), (1.20, .080)], "ClayBaked", axis="z", centre=(0, 0.72, 0), sides=(16, 9, 6), caps=(False, True), dirt=0.8, tone=0.4)      # clay flue
    g = rng("stack")
    for row in range(5):
        for k in range(9 - row):
            x = 1.72 + 0.0 * row
            y = -0.95 + 0.155 * k + 0.078 * row
            rad = g.uniform(0.058, 0.078)
            log(a, (x + g.uniform(-.03, .03), y, 0.075 + 0.130 * row), (x + 0.92 + g.uniform(-.05, .05), y + g.uniform(-.01, .01), 0.075 + 0.130 * row), rad, rad * 0.95, "BarkZelkova", ("wood", row, k), rough=0.005, sides=(9, 6, 4), seg=0.45, caps=(False, False))
            for end, xx in ((-1, x - 0.032), (1, x + 0.955)):
                tt = np.linspace(0, 2 * math.pi, a.pick(9, 6, 4), endpoint=False)
                V = np.stack([0 * tt + xx, y + rad * .98 * np.cos(tt), 0.075 + 0.130 * row + rad * .98 * np.sin(tt)], -1)
                a.add(V, [tuple(range(len(V)))[::end]], np.stack([0.17 + 0.03 * np.cos(tt), 0.04 * np.sin(tt)], -1)[::end], "WoodPale", tone=g.uniform(.2, .7))
    a.ground_dirt(0.25, 0.8)
    a.ucx_hull([(x * q_, y * q_, z) for z, q_ in ((-0.05, 1.0), (0.75, 0.86), (1.32, 0.35)) for x, y in ((1.45 * math.cos(p), 1.52 * math.sin(p)) for p in np.linspace(0, 2 * math.pi, 12, endpoint=False))])
    a.ucx_hull([(x, y, z) for x in (1.70, 2.66) for y, z in ((-1.04, 0), (0.40, 0), (-0.70, 0.66), (0.02, 0.66))])


def stone_wall(a):
    """Dry-laid field stone wall, two bays long, 1.35 m high, battered. Runs along +X."""
    r = rng("wall")
    L, z, row = 2 * KEN, 0.0, 0
    while z < 1.28:
        h = r.uniform(0.24, 0.36) * (1 - 0.12 * row)
        depth = 0.64 - 0.17 * z
        for side in (-1, 1):
            x = -0.02 - r.uniform(0, 0.10)
            k = 0
            while x < L - 0.04:
                w = min(r.uniform(0.26, 0.56), L + 0.06 - x)
                w = w if L + 0.02 - x - w > 0.12 else L + 0.04 - x
                field_stone(a, (x + w / 2, side * (depth / 2 - 0.13 + r.uniform(-.02, .02)), z + h / 2 + r.uniform(-.012, .012)), (w * 1.0, 0.36, h * 1.03), ("stone", row, side, k), rot=r.uniform(-.07, .07))
                x += w
                k += 1
        z += h * 0.93
        row += 1
    timber(a, (0.05, 0, 0.55), (L - 0.05, 0, 0.55), 0.30, 1.0, "StoneMossy", "core", bevel=0.02, wear=0, bow=0, seg=1, tone=0.0)
    a.ground_dirt(0.35, 0.85)
    a.weather_moss(0.85, 1.8, 3)
    a.ucx_hull([(x, y, zz) for x in (0, L) for y, zz in ((-.36, 0), (.36, 0), (-.24, 1.36), (.24, 1.36))])


def stone_pile(a):
    """The child's cairn on the river bank: flat pebbles, the largest below, one of them slipping."""
    r = rng("cairn")
    z = 0.0
    for k in range(9):
        w = 0.25 * (1 - 0.085 * k) * r.uniform(0.9, 1.08)
        h = r.uniform(0.045, 0.066) * (1 - 0.05 * k)
        rock(a, (r.uniform(-.012, .012) * (1 + k * .3), r.uniform(-.012, .012) * (1 + k * .3), z + h / 2), (w, w * r.uniform(0.72, 0.95), h * 1.12), "Stone", ("pebble", k), (9, 5, 3), cuts=4, rough=0.02, rot=r.uniform(0, 3))
        z += h * 0.96
    for k in range(6):
        t, d = r.uniform(0, 2 * math.pi), r.uniform(0.2, 0.36)
        rock(a, (d * math.cos(t), d * math.sin(t), 0.018), (r.uniform(.05, .11), r.uniform(.05, .09), 0.045), "Stone", ("loose", k), (6, 4, 2), cuts=4, rough=0.02, rot=t)
    a.ground_dirt(0.05, 0.6)
    a.ucx_hull([(rad * math.cos(t), rad * math.sin(t), zz) for rad, zz in ((0.14, 0), (0.06, z)) for t in np.linspace(0, 2 * math.pi, 8, endpoint=False)])


# Plants --------------------------------------------------------------------------------------------------------------
def _bamboo_stalk(H, r0, lean, first, sprays, broken=False):
    """Living culm: bare below, side branches with hanging leaves in the upper part, a nodding tip."""
    def build(a):
        g = rng(a.name)
        ang = g.uniform(0, 2 * math.pi)
        way = np.array([math.cos(ang), math.sin(ang), 0])
        z, k = [0.0], 0
        while z[-1] < H:
            z.append(z[-1] + np.interp(z[-1] / H, [0, .12, .5, 1], [0.13, 0.30, 0.38, 0.20]) * g.uniform(.92, 1.08))
        z = np.array(z[:-1] + [H])
        f = z / H
        off = lambda q: (lean * q ** 1.6 + 0.10 * lean * np.sin(q * 5)) * H
        droop = lambda q: -0.35 * lean * H * q ** 5
        curve = lambda q: way * np.asarray(off(q))[..., None] + np.stack([0 * np.asarray(q), 0 * np.asarray(q), np.asarray(q) * H + droop(np.asarray(q))], -1)
        rad = lambda q: r0 * (1 - 0.86 * np.asarray(q) ** 1.35)
        s = [0.0]
        for zz in f[1:-1]:
            s += [zz - 0.010 / H, zz - 0.002 / H, zz + 0.004 / H, zz + 0.016 / H] if a.detail == 0 else [zz] if a.detail == 1 else []
        s = np.array(s + ([] if a.detail < 2 else [0.25, 0.5, 0.75, 0.9]) + [1.0])
        ring = np.ones(len(s))
        if a.detail == 0:
            ring[2:-1:4], ring[3:-1:4] = 1.09, 1.07
        C = curve(s)
        chalk = np.zeros(len(s))
        if a.detail == 0:
            chalk[1:-1:4] = 1.0             # white bloom below each node
        sides = a.pick(11, 6, 4)
        tube(a, C, rad(s) * ring, "BambooGreen", "culm", sides, caps=(True, True), tone=np.repeat(np.clip(0.42 + 0.5 * chalk + 0.10 * np.sin(s * 40), 0, 1), sides))
        nodes = [q for q in f[1:-1] if q > first]
        base, way_, size = [], [], []
        for k, q in enumerate(nodes):
            for b in range(2 if q < 0.92 else 1):
                t = g.uniform(0, 2 * math.pi)
                reach = np.interp(q, [first, first + 0.15, 0.8, 1.0], [0.55, 1.15, 0.85, 0.35]) * g.uniform(.75, 1.2)
                p = curve(np.array(q))
                d = np.array([math.cos(t), math.sin(t), g.uniform(0.35, 0.75)])
                S = np.linspace(0, 1, a.pick(6, 4, 2))
                twig = p + S[:, None] * reach * d - np.array([0, 0, 1]) * (0.62 * reach * S ** 2)[:, None]
                tube(a, twig, 0.0055 * (1 - 0.75 * S) * (1 - 0.4 * q), "BambooGreen", ("twig", k, b), a.pick(5, 3, 3), caps=(False, False), tone=0.6)
                m = int(sprays * reach)
                u = g.uniform(0.22, 1.0, m)
                spot = np.stack([np.interp(u, S, twig[:, c]) for c in range(3)], -1)
                base.append(spot + g.normal(0, 0.05, (m, 3)) * [1, 1, .6])
                way_.append(np.stack([math.cos(t) * .5 + g.normal(0, .8, m), math.sin(t) * .5 + g.normal(0, .8, m), g.uniform(-1.0, 0.05, m)], -1))
                size.append(g.uniform(0.11, 0.24, m))
        base, way_, size = map(np.concatenate, (base, way_, size))
        tone = g.uniform(0.1, 0.9, len(base))
        s = a.thin(_tips(base, way_, size, 0.35), 1, 2, 6)
        blades(a, base[s], way_[s], size[s], 0.024 * a.pick(1, 1.6, 3.0), "LeafBamboo", "leaf", 0.35, 1, tone=tone[s])
        a.ground_dirt(0.25, 0.5)
        a.ucx_beam((0, 0, 0), curve(np.array(0.45)), r0)
    return build


def bamboo_cut(a):
    """Three cut stumps and a fallen culm end, for the edge of a bamboo path."""
    g = rng("cut")
    for k in range(3):
        t = 2 * math.pi * k / 3 + 0.4
        p, h, rad = np.array([0.17 * math.cos(t), 0.17 * math.sin(t), 0]), g.uniform(0.18, 0.62), g.uniform(0.036, 0.048)
        n = a.pick(14, 8, 5)
        u = np.linspace(0, 2 * math.pi, n, endpoint=False)
        z = np.array([0, 0.10, 0.11, 0.12, 1.0]) if a.detail == 0 else np.array([0, 1.0])
        R = np.stack([p + np.stack([rad * b * np.cos(u), rad * b * np.sin(u), zz * h + (zz == 1.0) * 0.55 * rad * (1 + np.cos(u - t)) * 1.6], -1) for zz, b in zip(z, [1.04, 1.0, 1.10, 1.0, 1.0] if a.detail == 0 else [1.04, 1.0])])
        a.loft(R, plain_uv(R, "Bamboo"), "BambooGreen", caps=(False, False), tone=0.4)
        inner = R[-1] * 1.0
        c = inner.mean(0)
        ring = np.stack([inner, c + (inner - c) * 0.80])
        a.loft(ring, plain_uv(ring, "Bamboo"), "BambooPale", caps=(False, False), tone=0.7)
        deep = np.stack([ring[1], ring[1] - [0, 0, 0.10]])
        a.loft(deep, plain_uv(deep, "Bamboo"), "BambooPale", caps=(False, True), tone=0.1, dirt=0.5)
    bamboo(a, (-0.5, -0.32, 0.045), (1.35, -0.16, 0.05), 0.042, 0.036, "fallen", node=0.32, bow=0.004, mat="BambooGreen")
    a.ground_dirt(0.12, 0.7)
    a.ucx_beam((-0.5, -0.32, 0.045), (1.35, -0.16, 0.05), 0.045)


def reeds(a):
    """River reeds, 2.1 m: stiff stems with leaves on two sides and dark brown plumes."""
    r = rng(a.name)
    M = 26
    ang, rad = r.uniform(0, 2 * math.pi, M), 0.30 * np.sqrt(r.random(M))
    base = np.stack([rad * np.cos(ang), rad * np.sin(ang), 0 * ang - 0.05], -1)
    lean, tall = r.uniform(0.02, 0.20, M), r.uniform(1.35, 2.05, M)
    d = unit(np.stack([lean * np.cos(ang), lean * np.sin(ang), np.ones(M)], -1))
    s = a.thin(_tips(base, d, tall, 0.10), 1, 1, 3)
    base, d, tall, rows = base[s], d[s], tall[s], s
    blades(a, base, d, tall, 0.0075 * a.pick(1, 1.8, 3.0), "StrawGold", "stem", 0.10, a.pick(4, 3, 2), tone=0.35)
    leaf, way, size, tone = [], [], [], []
    for b, q, t, k in zip(base, d, tall, rows):
        g = rng("reed", int(k))
        for j in range(8):
            f = 0.22 + 0.70 * j / 8 + g.uniform(-.03, .03)
            p = b + q * t * f - np.array([0, 0, 0.10 * t * f ** 2])
            w = g.uniform(0, 2 * math.pi)
            leaf.append(p)
            way.append([math.cos(w), math.sin(w), 1.25])
            size.append(g.uniform(0.30, 0.55) * (1 - 0.3 * f))
            tone.append(g.uniform(0.1, 0.9))
    leaf, way, size, tone = map(np.array, (leaf, way, size, tone))
    pick = a.thin(_tips(leaf, way, size, 0.75), 1, 2, 4)
    leaf, way, size, tone = (v[pick] for v in (leaf, way, size, tone))
    blades(a, leaf, way, size, 0.017 * a.pick(1, 1.7, 3.0), "GrassWithered", "leaf", 0.75, a.pick(4, 2, 1), tone=tone)
    n = a.pick(46, 16, 5)
    for b, q, t, k in zip(base, d, tall, rows):
        g = rng("plume", int(k))
        f = g.uniform(0.86, 1.0, n)
        p = b + q * (t * f)[:, None] - np.array([0, 0, 1]) * (0.10 * t * f ** 2)[:, None]
        w = g.uniform(0, 2 * math.pi, n)
        blades(a, p, np.stack([0.5 * np.cos(w) + 0.35, 0.5 * np.sin(w), 0.9 + 0 * w], -1), 0.12 * (1.25 - f) / 0.3 * g.uniform(.6, 1.2, n), 0.0042 * a.pick(1, 2, 4.5), "PlumeReed", ("plume", int(k)), 0.7, a.pick(2, 1, 1))
    a.ground_dirt(0.35, 0.8, -0.05)


KIT = {
    "SM_GonzoSpear_A": (gonzo_spear, 14000, "main hand grip, point to +X, 2.25 m ahead of the grip"),
    "SM_Bow_A": (bow, 9000, "grip; arrows fly to +X, upper limb to +Z, string at -X"),
    "SM_Bow_B": (bow_drawn, 9000, "as SM_Bow_A at full draw, the nock is at X = -0.80 m"),
    "SM_Arrow_A": (arrow, 900, "nock, point to +X at 0.90 m"),
    "SM_Quiver_A": (quiver, 5000, "belt knot, the wearer's body is on the -Y side, feathers up"),
    "SM_GonzoMask_A": (oni_mask, 16000, "mouth centre of the wearer, faces -Y"),
    "SM_GonzoMask_B": (mask_broken, 26000, "centre on the ground; the two halves of the broken mask"),
    "SM_FortPillar_A": (fort_pillar, 6000, "centre on the ground; the carpenter's sparrow is on the +Y side"),
    "SM_FortPillar_B": (lambda a: fort_pillar(a, True), 10000, "centre on the ground; broken off at 1.6 m"),
    "SM_Palisade_A": (palisade, 16000, "left end on the ground, outside faces -Y, one bay of 1.82 m"),
    "SM_Watchtower_A": (watchtower, 60000, "centre on the ground, ladder on the +Y side"),
    "SM_MoatBridge_A": (moat_bridge, 22000, "near bank at deck height, runs along +X for 5.0 m"),
    "SM_CampCurtain_A": (camp_curtain, 52000, "left stake on the ground, faces -Y, 3.64 m long"),
    "SM_PrisonCart_A": (prison_cart, 40000, "ground below the axle, shafts to +X, open gate to -X"),
    "SM_LedgerChest_A": (ledger_chest, 14000, "centre on the ground, front to -Y; forced open"),
    "SM_LedgerChest_B": (money_chest, 12000, "centre on the ground, front to -Y; shut"),
    "SM_LedgerBook_A": (ledger_book, 2500, "centre of the back cover, spine to -X"),
    "SM_PeddlerPack_A": (peddler_pack, 26000, "centre on the ground, straps to +Y"),
    "SM_WoodTag_A": (wood_tag, 1500, "hole of the cord, face to -Y"),
    "SM_Gravestone_A": (_grave("natural"), 6000, "centre on the ground, faces -Y"),
    "SM_Gravestone_B": (_grave("rings"), 6000, "centre on the ground"),
    "SM_Gravestone_C": (_grave("chiselled"), 9000, "centre on the ground, the hacked face to -Y"),
    "SM_Shrine_A": (shrine, 30000, "centre on the ground, faces -Y"),
    "SM_CharcoalKiln_A": (charcoal_kiln, 30000, "centre of the dome on the ground, mouth to -Y, wood stack to +X"),
    "SM_StoneWall_A": (stone_wall, 30000, "left end on the ground, runs along +X for 3.64 m"),
    "SM_StonePile_A": (stone_pile, 14000, "centre on the ground"),
    "SM_BambooStalk_A": (_bamboo_stalk(10.5, 0.050, 0.10, 0.42, 120), 26000, "root centre"),
    "SM_BambooStalk_B": (_bamboo_stalk(8.2, 0.041, 0.24, 0.34, 120), 26000, "root centre"),
    "SM_BambooStalk_C": (_bamboo_stalk(12.5, 0.058, 0.06, 0.50, 120), 26000, "root centre"),
    "SM_BambooCut_A": (bamboo_cut, 4000, "centre on the ground"),
    "SM_Reeds_A": (reeds, 14000, "root centre"),
}
