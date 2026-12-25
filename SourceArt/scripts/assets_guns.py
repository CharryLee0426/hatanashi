"""Chapter 2: matchlocks, the hand cannon and its rod, the bamboo bundle that is carried against them, fire pots and powder tubes.

Measures, pivots and sockets: section 7.3 of Docs/DESIGN.md. The clips of the animator hold exactly these grips, so a change here
needs the row of the same mesh in anim_style_*.py. socket() marks muzzle, butt and pan for the engine.

The lock sits on the right (-Y). The serpentine stands cocked and carries a match whose end glows.
"""
import math

import numpy as np

from assets_props import lathe, plain_uv
from hata_mesh import (bamboo, blades, catmull, cube_sphere, box_uv, fbm, frame, grain_uv, lashing, log, noise, quad_uv, rng, rope, smoothstep, tube, unit)

BRASS, IRON, STOCK, OLD_STOCK = "Brass", "IronForged", "WoodOak", "WoodOakDark"


# Helpers -------------------------------------------------------------------------------------------------------------------
def shaped(a, rows, mat, key, sides=(20, 12, 7), steps=(5, 2, 1), **mask):
    """A carved piece along +X. rows: (x, middle z, half width, half height, squareness 2 = round, 5 = nearly a box)."""
    rows = np.asarray(rows, float)
    rows = catmull(rows, a.pick(*steps))
    t = np.linspace(0, 2 * math.pi, a.pick(*sides), endpoint=False)
    c, s = np.cos(t)[None], np.sin(t)[None]
    k = 2 / np.maximum(rows[:, 4:5], 1.0)
    y = np.sign(c) * np.abs(c) ** k * rows[:, 2:3]
    z = np.sign(s) * np.abs(s) ** k * rows[:, 3:4] + rows[:, 1:2]
    R = np.stack([np.broadcast_to(rows[:, :1], y.shape), y, z], -1)
    run = rows[:, 0] - rows[0, 0]
    girth = 2 * math.pi * float(np.mean(rows[:, 2:4]))
    i, half = np.arange(len(t) + 1), len(t) // 2
    around = np.where(i <= half, 1 - i / half, (i - half) / (len(t) - half)) * girth / 2
    a.loft(R, quad_uv(grain_uv(mat, run[:, None], around[None], (a.name, key))), mat, **mask)


def octagon(a, profile, mat, z, **mask):
    """Eight flats with narrow edges between them: (x, radius) pairs around a line at height z."""
    flat = np.arange(8) * math.pi / 4
    edge = a.pick(0.055, 0.0, 0.0)
    t = np.sort(np.concatenate([flat + math.pi / 8 - edge, flat + math.pi / 8 + edge])) if edge else flat + math.pi / 8
    P = np.asarray(profile, float)
    R = np.stack([np.broadcast_to(P[:, :1], (len(P), len(t))), P[:, 1:] * np.cos(t)[None], P[:, 1:] * np.sin(t)[None] + z], -1)
    a.loft(R, plain_uv(R, mat), mat, **mask)


def cutout(a, outline, y0, y1, mat, bevel=0.0008, back=False, **mask):
    """A flat piece in the plane of X and Z, from depth y0 to y1. `outline` runs counter-clockwise seen from the right."""
    P = np.asarray(outline, float)
    if y1 > y0:
        P = P[::-1]
    c = P.mean(0)
    inner = P + (c - P) * np.minimum(0.5, bevel / np.maximum(np.linalg.norm(P - c, axis=1), 1e-6))[:, None]
    way = math.copysign(bevel, y1 - y0)
    row = lambda Q, y: np.stack([Q[:, 0], np.full(len(Q), y), Q[:, 1]], -1)
    R = np.stack([row(P, y0), row(P, y1 - way), row(inner, y1)] if a.detail == 0 else [row(P, y0), row(P, y1)])
    a.loft(R, plain_uv(R, mat), mat, caps=(back, True), **mask)


def disc(a, x, z, r, y0, y1, mat, n=(12, 8, 5), **mask):
    t = np.linspace(0, 2 * math.pi, a.pick(*n), endpoint=False)
    cutout(a, np.stack([x + r * np.cos(t), z + r * np.sin(t)], -1), y0, y1, mat, r * 0.18, **mask)


def strap(a, path, wide, thick, mat, key=0, **mask):
    """A flat strip of metal along a path in one plane of X and Z; `wide` lies in that plane."""
    P = catmull(np.asarray(path, float), a.pick(6, 3, 1))
    T = unit(np.gradient(P, axis=0))
    side = np.stack([-T[:, 2], 0 * T[:, 0], T[:, 0]], -1)
    s = np.linspace(0, 1, len(P))
    w = np.interp(s, np.linspace(0, 1, len(np.atleast_1d(wide))), np.atleast_1d(wide))[:, None] / 2
    y = np.array([0.0, 1.0, 0.0]) * thick / 2
    R = np.stack([P + side * w * u + y * v for u, v in ((-0.75, -1), (-1, -0.4), (-1, 0.4), (-0.75, 1), (0.75, 1), (1, 0.4), (1, -0.4), (0.75, -1))], 1)
    if np.cross(R[0, 2] - R[0, 0], R[0, 4] - R[0, 0]) @ T[0] < 0:
        R = R[:, ::-1]
    a.loft(R, plain_uv(R, mat), mat, **mask)


def match_end(a, at, way, r, key, long=0.016):
    """Burning end of a match: the last two centimetres glow under a skin of ash."""
    at, way = np.asarray(at, float), unit(way)
    s = np.array([0.0, 0.30, 0.65, 0.88, 1.0]) if a.detail < 2 else np.array([0.0, 1.0])
    k = np.array([1.02, 1.10, 1.02, 0.72, 0.25]) if a.detail < 2 else np.array([1.0, 0.5])
    tube(a, at + way * (s * long)[:, None], r * k, "MatchGlow", key, a.pick(9, 6, 4), tone=0.6)
    if a.detail == 0:           # flakes of ash that have not dropped yet
        g = rng(a.name, key, "ash")
        for j in range(5):
            t, q = g.uniform(0, 6.28), g.uniform(0.0, 0.6) * long
            e1, e2 = frame(way)
            out = math.cos(t) * e1 + math.sin(t) * e2
            tube(a, np.stack([at + way * q + out * r * 0.80, at + way * (q + 0.0032) + out * r * 1.15]), np.array([0.0014, 0.0007]) * r / 0.003, "Ash", (key, j), 5, tone=g.uniform(0.3, 0.9))


def lock(a, at, s, tail, key="lock", loop=True):
    """Lock of a snapping matchlock. `at` is the middle of the pan on the side of the stock, s its size against that of the long gun.
    tail: where the free end of the match goes, in absolute points; it starts at the serpentine."""
    o = np.asarray(at, float)
    p = lambda x, y, z: o + np.array([x, -y, z]) * s
    flat = lambda pts: np.array([(o[0] + x * s, o[2] + z * s) for x, z in pts])
    y = lambda d: o[1] - d * s
    t = np.linspace(0, 1, 7)
    # The plate that everything is fixed to, with a rounded tail.
    plate = [(-0.094, -0.030), (-0.060, -0.034), (0.018, -0.032), (0.034, -0.024), (0.036, -0.012), (0.026, -0.003), (-0.046, -0.004), (-0.068, -0.0125), (-0.090, -0.0190)]
    plate += [(-0.097 - 0.004 * math.sin(v * math.pi), -0.0205 - 0.0085 * v) for v in t[1:-1:2]]
    cutout(a, flat(plate), y(-0.014), y(0.0035), BRASS, 0.001 * s, back=True, dirt=0.35, tone=0.45)
    for x, z in ((-0.089, -0.0245), (0.022, -0.022)):
        disc(a, o[0] + x * s, o[2] + z * s, 0.0040 * s, y(0.0030), y(0.0062), BRASS, tone=0.7, dirt=0.2)
    # The outer spring lies along the lower edge and presses on the foot of the serpentine.
    strap(a, [p(0.024, 0.0075, -0.026), p(-0.010, 0.0085, -0.0300), p(-0.042, 0.0090, -0.0275), p(-0.062, 0.0085, -0.0200)], np.array([0.0065, 0.0052, 0.0036]) * s, 0.0042 * s, BRASS, tone=0.62, dirt=0.25)
    # Serpentine, cocked: from its axle behind the pan up and forward.
    disc(a, o[0] - 0.069 * s, o[2] - 0.017 * s, 0.0085 * s, y(0.0030), y(0.0120), BRASS, (18, 10, 6), tone=0.7, dirt=0.18)
    strap(a, [p(-0.069, 0.0105, -0.017), p(-0.0735, 0.0105, 0.004), p(-0.0665, 0.0108, 0.024), p(-0.0480, 0.0110, 0.0355), p(-0.0270, 0.0110, 0.0380)], np.array([0.0105, 0.0080, 0.0070, 0.0068, 0.0085]) * s, 0.0052 * s, BRASS, tone=0.66, dirt=0.18)
    for side in (-1, 1):            # its jaws
        strap(a, [p(-0.030, 0.0110 + side * 0.0036, 0.0380), p(-0.018, 0.0110 + side * 0.0042, 0.0385), p(-0.006, 0.0110 + side * 0.0042, 0.0375)], np.array([0.0080, 0.0092, 0.0070]) * s, 0.0022 * s, BRASS, tone=0.7, dirt=0.25)
    # Pan, its lid turned aside, and the fence that keeps the flash from the eyes.
    well = [(-0.0165, -0.0075), (0.0165, -0.0075), (0.0185, 0.0015), (0.0165, 0.0050), (0.0110, 0.0055), (0.0070, 0.0022), (-0.0070, 0.0022), (-0.0110, 0.0055), (-0.0165, 0.0050), (-0.0185, 0.0015)]
    cutout(a, flat(well), y(-0.004), y(0.0165), IRON, 0.0012 * s, dirt=0.5, tone=0.35)
    cutout(a, flat([(-0.0075, 0.0018), (0.0075, 0.0018), (0.0075, 0.0034), (-0.0075, 0.0034)]), y(-0.002), y(0.0140), "Powder", 0.0004, tone=0.4)
    strap(a, [p(0.0150, 0.0110, 0.0050), p(0.0215, 0.0150, 0.0062), p(0.0330, 0.0205, 0.0068)], np.array([0.0042, 0.0042, 0.0030]) * s, 0.0145 * s, BRASS, tone=0.55, dirt=0.4)
    cutout(a, flat([(-0.0215, 0.0020), (-0.0185, 0.0020), (-0.0175, 0.0200), (-0.0205, 0.0215)]), y(-0.002), y(0.0155), BRASS, 0.0006, tone=0.5, dirt=0.35)
    # The match: a cotton cord that is held by the jaws, its burning end over the pan.
    r = 0.0030 * s ** 0.6
    front = p(0.0055, 0.0110, 0.0345)
    cord = [front, p(-0.012, 0.0110, 0.0385), p(-0.030, 0.0125, 0.0440), *[np.asarray(q, float) for q in tail]]
    rope(a, cord, r, key + "match", "MatchCord", tone=0.55)
    match_end(a, front, (0.80, 0.0, -0.60), r, key + "tip", 0.023 * s ** 0.5)


def bore(a, x, z, r, deep):
    """The hole of the barrel, black with old powder. One looks into it from the front, so its wall faces the axis."""
    n = a.pick(18, 10, 6)
    t = np.linspace(0, 2 * math.pi, n, endpoint=False)
    row = lambda q, k: np.stack([np.full(n, q), k * np.cos(t), z + k * np.sin(t)], -1)
    R = np.stack([row(x + 0.0004, r), row(x - deep, r * 0.98)])
    first = len(a.faces)
    a.loft(R, plain_uv(R, "Powder"), "Powder", caps=(False, False), tone=0.2)
    a.add(row(x - deep, r), [tuple(range(n))], np.zeros((n, 2)), "Powder", tone=0.0)
    seen_from_the_front(a, first, x, z)


def seen_from_the_front(a, first, x, z):
    """The engine draws one side of a face. A wall that shows its back lets the eye pass through the barrel, so the build stops."""
    V = np.concatenate(a.V)
    for f in a.faces[first:]:
        P = V[list(f)]
        n, c = np.cross(P[1] - P[0], P[2] - P[0]), P.mean(0)
        eye = np.array([x + 0.25, 0.0, z])
        assert n @ (eye - c) > 0, f"{a.name}: a face of the bore at {c.round(4)} shows its back to somebody who looks into the barrel"


def lip(a, x, z, r0, r1, mat, **mask):
    """The flat ring at the mouth of a barrel, from the bore r0 to the edge r1."""
    n = a.pick(24, 12, 8)
    t = np.linspace(0, 2 * math.pi, n, endpoint=False)
    ring = lambda k: np.stack([np.full(n, x), k * np.cos(t), z + k * np.sin(t)], -1)
    R = np.stack([ring(r1), ring(r0)])
    a.loft(R, quad_uv(np.concatenate([R, R[:, :1]], 1)[..., 1:] / 0.6), mat, caps=(False, False), **mask)


def sooty(P, x, long=0.10):
    """Powder smoke has settled at the muzzle and around the pan."""
    return np.clip(0.16 + 0.24 * smoothstep(x - long, x, P) + 0.12 * noise(np.stack([P * 40, 0 * P, 0 * P], -1)), 0, 0.95)


# Guns ------------------------------------------------------------------------------------------------------------------------
def teppo(a):
    """Long matchlock of a foot soldier: 1.35 m, 10 mm bore, oak stock without a shoulder piece, plain brass lock."""
    z = 0.040
    # Barrel: eight flats, thick at the breech, and a swelling at the mouth.
    x = np.array([0.046, 0.048, 0.10, 0.30, 0.55, 0.80, 1.020, 1.034, 1.042, 1.058, 1.070, 1.080])
    r = np.array([0.0150, 0.0160, 0.0162, 0.0150, 0.0141, 0.0134, 0.0128, 0.0130, 0.0155, 0.0180, 0.0178, 0.0160])
    octagon(a, np.stack([x, r], -1), IRON, z, caps=(True, False), dirt=np.repeat(sooty(x, 1.08), 16 if a.detail == 0 else 8), tone=0.42)
    lip(a, 1.080, z, 0.0052, 0.0165, IRON, dirt=0.35, tone=0.15)
    bore(a, 1.080, z, 0.0054, 0.05)
    # Stock: small of the grip, the swell at the lock, the slender fore-end that runs almost to the mouth.
    # Behind the grip the butt is flat and short and cut off slantwise; it is laid against the cheek.
    shaped(a, [(-0.270, -0.0190, 0.0150, 0.0290, 4.0), (-0.268, -0.0190, 0.0168, 0.0315, 4.0), (-0.245, -0.0185, 0.0174, 0.0325, 4.0), (-0.190, -0.0165, 0.0172, 0.0310, 3.8), (-0.125, -0.0130, 0.0165, 0.0275, 3.4), (-0.085, -0.0080, 0.0162, 0.0225, 2.8),
               (-0.052, -0.0035, 0.0165, 0.0195, 2.3), (-0.025, -0.0010, 0.0172, 0.0188, 2.2), (0.012, 0.0010, 0.0178, 0.0190, 2.2), (0.040, 0.0060, 0.0200, 0.0245, 2.6), (0.062, 0.0125, 0.0212, 0.0300, 3.2),
               (0.140, 0.0125, 0.0212, 0.0290, 3.2), (0.190, 0.0120, 0.0212, 0.0255, 2.7), (0.300, 0.0125, 0.0210, 0.0245, 2.5), (0.500, 0.0140, 0.0198, 0.0225, 2.5), (0.760, 0.0160, 0.0182, 0.0205, 2.5),
               (0.960, 0.0180, 0.0168, 0.0185, 2.5), (0.990, 0.0190, 0.0160, 0.0165, 2.4)], STOCK, "stock", dirt=0.22, tone=0.45)
    disc(a, -0.215, -0.012, 0.0065, 0.0160, 0.0185, BRASS, tone=0.6, dirt=0.3)             # eye for a cord
    disc(a, -0.215, -0.012, 0.0065, -0.0160, -0.0185, BRASS, tone=0.6, dirt=0.3)
    for k, px in enumerate((0.330, 0.590, 0.845)):              # pins through stock and barrel
        for side in (-1, 1):
            w = 0.0205 - 0.0042 * (px - 0.33) / 0.5
            disc(a, px, 0.017 + 0.002 * k, 0.0055, side * (w - 0.002), side * (w + 0.0016), BRASS, tone=0.55, dirt=0.35)
            disc(a, px, 0.017 + 0.002 * k, 0.0022, side * w, side * (w + 0.0026), IRON, tone=0.3, dirt=0.3)
    # Sights, and the vent that leads from the pan into the barrel.
    cutout(a, [(1.028, 0.052), (1.052, 0.052), (1.050, 0.0640), (1.040, 0.0650)], 0.0018, -0.0018, IRON, 0.0004, tone=0.4)
    for side in (-1, 1):
        cutout(a, [(0.206, 0.052), (0.236, 0.052), (0.234, 0.0635), (0.210, 0.0655)], side * 0.0016, side * 0.0062, IRON, 0.0006, tone=0.4)
    # Trigger: a brass bead on a pin, no guard.
    strap(a, [(0.049, 0, -0.012), (0.047, 0, -0.030), (0.0435, 0, -0.043)], (0.0050, 0.0040, 0.0040), 0.0038, BRASS, tone=0.6, dirt=0.2)
    n = a.pick(12, 8, 5)
    lathe(a, [(-0.0525, 0.0012), (-0.0505, 0.0046), (-0.0465, 0.0060), (-0.0425, 0.0046), (-0.0405, 0.0020)], BRASS, "z", (0.0430, 0, 0), (n, 8, 5), tone=0.65, dirt=0.15)
    # Match: from the jaws in a loose bow down the side, through a hole in the stock, and out on the left.
    lock(a, (0.1000, -0.0212, 0.0400), 1.0, [(0.0560, -0.0400, 0.0880), (0.0480, -0.0500, 0.0700), (0.0660, -0.0570, 0.0280), (0.1050, -0.0520, 0.0000), (0.1450, -0.0370, 0.0020), (0.1640, -0.0180, 0.0060), (0.1660, 0.0180, 0.0050), (0.1690, 0.0330, -0.0100), (0.1650, 0.0360, -0.0480), (0.1720, 0.0330, -0.0820)])
    # Loading stick in its groove below the barrel.
    log(a, (0.52, 0, -0.0100), (1.066, 0, 0.0110), 0.0040, 0.0044, "WoodPale", "stick", bow=0.0006, rough=0.0, seg=0.14, sides=(9, 6, 4), dirt=0.3)
    lathe(a, [(1.050, 0.0045), (1.052, 0.0060), (1.066, 0.0062), (1.069, 0.0040)], BRASS, centre=(0, 0, 0.0108), sides=(12, 8, 5), dirt=0.3)
    a.socket("Muzzle", (1.080, 0, z))
    a.socket("Butt", (-0.270, 0, -0.019), (-1, 0, 0))
    a.socket("Pan", (0.100, -0.0300, 0.0440), (0, -0.5, 0.87))
    a.ucx_beam((0.05, 0, 0.026), (1.08, 0, 0.030), 0.026)
    a.ucx_hull([(px, y, pz) for y in (-0.018, 0.018) for px, pz in ((0.06, -0.018), (0.06, 0.040), (-0.27, 0.013), (-0.27, -0.050))])


def tanzutsu(a):
    """Short matchlock for one hand: 0.46 m."""
    z = 0.032
    x = np.array([0.016, 0.018, 0.08, 0.20, 0.318, 0.328, 0.336, 0.350, 0.360])
    r = np.array([0.0145, 0.0154, 0.0156, 0.0146, 0.0138, 0.0142, 0.0168, 0.0184, 0.0172])
    octagon(a, np.stack([x, r], -1), IRON, z, caps=(True, False), dirt=np.repeat(sooty(x, 0.36, 0.06), 16 if a.detail == 0 else 8), tone=0.40)
    lip(a, 0.360, z, 0.0062, 0.0172, IRON, dirt=0.35, tone=0.15)
    bore(a, 0.360, z, 0.0064, 0.04)
    shaped(a, [(-0.100, -0.0290, 0.0165, 0.0190, 2.4), (-0.098, -0.0295, 0.0195, 0.0220, 2.4), (-0.082, -0.0250, 0.0198, 0.0220, 2.3), (-0.050, -0.0130, 0.0182, 0.0205, 2.2), (-0.015, -0.0030, 0.0182, 0.0200, 2.2), (0.010, 0.0030, 0.0192, 0.0225, 2.5), (0.032, 0.0085, 0.0200, 0.0255, 3.0),
               (0.095, 0.0085, 0.0200, 0.0245, 3.0), (0.140, 0.0095, 0.0190, 0.0215, 2.5), (0.250, 0.0110, 0.0172, 0.0190, 2.5), (0.300, 0.0120, 0.0162, 0.0175, 2.4), (0.312, 0.0125, 0.0150, 0.0155, 2.4)], OLD_STOCK, "stock", dirt=0.15, tone=0.35)
    shaped(a, [(-0.1012, -0.0292, 0.0120, 0.0140, 2.4), (-0.1008, -0.0292, 0.0178, 0.0200, 2.4), (-0.0980, -0.0292, 0.0206, 0.0231, 2.4), (-0.0920, -0.0275, 0.0209, 0.0233, 2.4), (-0.0915, -0.0275, 0.0195, 0.0220, 2.4)], BRASS, "cap", steps=(1, 1, 1), tone=0.5, dirt=0.3)
    for px in (0.165, 0.265):
        for side in (-1, 1):
            disc(a, px, 0.0135, 0.0048, side * 0.0165, side * 0.0195, BRASS, tone=0.6, dirt=0.3)
    cutout(a, [(0.326, 0.044), (0.346, 0.044), (0.344, 0.0560), (0.336, 0.0570)], 0.0016, -0.0016, IRON, 0.0004, tone=0.4)
    strap(a, [(0.030, 0, -0.012), (0.028, 0, -0.026), (0.025, 0, -0.035)], (0.0045, 0.0036, 0.0036), 0.0034, BRASS, tone=0.6, dirt=0.2)
    lathe(a, [(-0.0425, 0.0012), (-0.0405, 0.0042), (-0.0370, 0.0052), (-0.0335, 0.0036)], BRASS, "z", (0.0245, 0, 0), (12, 8, 5), tone=0.65, dirt=0.15)
    lock(a, (0.0760, -0.0200, 0.0330), 0.80, [(0.0420, -0.0340, 0.0730), (0.0370, -0.0430, 0.0560), (0.0540, -0.0470, 0.0240), (0.0850, -0.0420, 0.0020), (0.1120, -0.0290, 0.0030), (0.1240, -0.0140, 0.0060), (0.1250, 0.0150, 0.0050), (0.1260, 0.0270, -0.0100), (0.1220, 0.0280, -0.0360)])
    a.socket("Muzzle", (0.360, 0, z))
    a.socket("Pan", (0.076, -0.0270, 0.0370), (0, -0.5, 0.87))
    a.ucx_beam((0.02, 0, 0.022), (0.36, 0, 0.024), 0.024)
    a.ucx_beam((-0.10, 0, -0.028), (0.02, 0, 0.004), 0.021)


def ozutsu(a):
    """Hand cannon of the gun master: 0.98 m, 34 mm bore, eleven kilos of iron on a stock as short as that of any other gun."""
    z = 0.055
    x = np.array([0.018, 0.022, 0.070, 0.074, 0.090, 0.180, 0.184, 0.202, 0.206, 0.400, 0.404, 0.420, 0.424, 0.630, 0.650, 0.664, 0.690, 0.712, 0.720])
    r = np.array([0.0545, 0.0590, 0.0590, 0.0560, 0.0540, 0.0528, 0.0560, 0.0560, 0.0526, 0.0500, 0.0530, 0.0530, 0.0498, 0.0478, 0.0484, 0.0560, 0.0610, 0.0606, 0.0570])
    octagon(a, np.stack([x, r], -1), IRON, z, caps=(True, False), dirt=np.repeat(sooty(x, 0.72, 0.16), 16 if a.detail == 0 else 8), tone=0.36)
    lip(a, 0.720, z, 0.0175, 0.0575, IRON, dirt=0.4, tone=0.1)
    bore(a, 0.720, z, 0.0178, 0.09)
    shaped(a, [(-0.260, -0.0150, 0.0220, 0.0390, 4.0), (-0.259, -0.0150, 0.0240, 0.0420, 4.0), (-0.248, -0.0150, 0.0255, 0.0440, 4.0), (-0.200, -0.0140, 0.0255, 0.0430, 4.0), (-0.140, -0.0120, 0.0245, 0.0390, 3.6), (-0.095, -0.0070, 0.0225, 0.0310, 2.9),
               (-0.065, -0.0020, 0.0220, 0.0262, 2.4), (-0.040, 0.0000, 0.0245, 0.0262, 2.2), (0.000, 0.0030, 0.0262, 0.0275, 2.2), (0.030, 0.0100, 0.0330, 0.0340, 2.6), (0.052, 0.0160, 0.0450, 0.0420, 3.4), (0.150, 0.0170, 0.0465, 0.0420, 3.4),
               (0.200, 0.0145, 0.0400, 0.0370, 2.7), (0.300, 0.0140, 0.0365, 0.0355, 2.4), (0.480, 0.0170, 0.0345, 0.0330, 2.4), (0.560, 0.0190, 0.0320, 0.0300, 2.4), (0.578, 0.0200, 0.0290, 0.0270, 2.4)], OLD_STOCK, "stock", dirt=0.25, tone=0.5)
    # Iron on the end of the stock, two bands around stock and barrel, rings for the sling.
    shaped(a, [(-0.2625, -0.0150, 0.0235, 0.0410, 4.0), (-0.2600, -0.0150, 0.0272, 0.0455, 4.0), (-0.2440, -0.0150, 0.0275, 0.0458, 4.0), (-0.2435, -0.0150, 0.0258, 0.0440, 4.0)], IRON, "shoe", steps=(1, 1, 1), dirt=0.35, tone=0.35)
    for k, (px, wy, top, low) in enumerate(((0.265, 0.0575, 0.112, -0.024), (0.520, 0.0545, 0.108, -0.017))):
        mid, high = (top + low) / 2, (top - low) / 2
        shaped(a, [(px - 0.009, mid, wy, high, 2.9), (px - 0.008, mid, wy + 0.0022, high + 0.0022, 2.9), (px + 0.008, mid, wy + 0.0022, high + 0.0022, 2.9), (px + 0.009, mid, wy, high, 2.9)], IRON, ("band", k), sides=(28, 16, 8), steps=(1, 1, 1), dirt=0.4, tone=0.3)
        t = np.linspace(0, 2 * math.pi, a.pick(19, 10, 6))
        tube(a, np.stack([px + 0.013 * np.cos(t), 0 * t + 0.0, low - 0.0135 + 0.013 * np.sin(t)], -1), 0.0028, IRON, ("ring", k), a.pick(7, 5, 3), caps=(False, False), dirt=0.4, tone=0.3)
    # What ties it to the sling on his back: a loop with a toggle at the front ring, a knot at the rear one. The loop is as long as the way from
    # that ring to his left shoulder, and hangs down below the barrel while he holds the gun.
    end = np.array([0.4400, -0.0040, -0.1060])
    for side in (-1, 1):
        y = side * 0.0045
        rope(a, np.array([(0.520, y * 0.5, -0.0420), (0.512, y, -0.0530), (0.482, y * 1.2, -0.0800), end + [0.006, y, 0.006], end + [0, y * 0.8, 0]]), 0.0024, ("loop", side), "Rope", tone=0.5)
    tube(a, np.array([end + [0, w, 0] for w in (-0.0200, -0.0185, -0.0060, 0.0060, 0.0185, 0.0200)]), [0.0036, 0.0056, 0.0062, 0.0062, 0.0056, 0.0036], "WoodDark", "toggle", a.pick(9, 6, 4), tone=0.5, dirt=0.25)
    for px, low in ((0.265, -0.0510), (0.520, -0.0435)):
        q = np.linspace(0, 2 * math.pi * a.pick(3, 2, 1), a.pick(28, 13, 6))
        tube(a, np.stack([px + 0.0052 * np.cos(q), np.linspace(-0.0062, 0.0062, len(q)), low + 0.0052 * np.sin(q)], -1), 0.0024, "Rope", ("knot", px), a.pick(6, 4, 3), uv_rope=True, tone=0.5, dirt=0.3)
    for side in (-1, 1):
        rope(a, np.array([(0.265, side * 0.004, -0.0530), (0.258, side * 0.009, -0.0640), (0.246, side * 0.010, -0.0720)]), 0.0022, ("end", side), "Rope", tone=0.5)
    cutout(a, [(0.655, 0.108), (0.690, 0.108), (0.687, 0.1300), (0.672, 0.1315)], 0.0030, -0.0030, IRON, 0.0008, tone=0.4)
    for side in (-1, 1):
        cutout(a, [(0.100, 0.104), (0.140, 0.104), (0.137, 0.1230), (0.105, 0.1260)], side * 0.0028, side * 0.0100, IRON, 0.0010, tone=0.4)
    strap(a, [(0.060, 0, -0.022), (0.058, 0, -0.042), (0.053, 0, -0.056)], (0.0066, 0.0052, 0.0052), 0.0050, BRASS, tone=0.6, dirt=0.2)
    lathe(a, [(-0.0690, 0.0015), (-0.0660, 0.0062), (-0.0600, 0.0080), (-0.0545, 0.0056)], BRASS, "z", (0.0525, 0, 0), (14, 8, 5), tone=0.65, dirt=0.15)
    lock(a, (0.1250, -0.0480, 0.0560), 1.30, [(0.0700, -0.0750, 0.1190), (0.0600, -0.0880, 0.0980), (0.0800, -0.0960, 0.0480), (0.1300, -0.0900, 0.0080), (0.1750, -0.0670, 0.0040), (0.1950, -0.0370, 0.0100), (0.1970, 0.0400, 0.0100), (0.2010, 0.0520, -0.0120), (0.1960, 0.0510, -0.0600), (0.2040, 0.0480, -0.0980)])
    a.socket("Muzzle", (0.720, 0, z))
    a.socket("Pan", (0.125, -0.0590, 0.0620), (0, -0.5, 0.87))
    a.ucx_beam((0.02, 0, z), (0.72, 0, z), 0.058)
    a.ucx_hull([(px, y, pz) for y in (-0.026, 0.026) for px, pz in ((0.10, -0.022), (0.10, 0.050), (-0.262, 0.030), (-0.262, -0.058))])


def ramrod(a):
    """Loading rod for the hand cannon, and the weapon of the man who carries it: iron, 1.17 m, brass at both ends, the grip bound with cord."""
    x = np.array([-0.196, -0.10, 0.0, 0.10, 0.40, 0.70, 0.905])
    lathe(a, np.stack([x, np.interp(x, [-0.2, 0.95], [0.0096, 0.0086])], -1), IRON, sides=(14, 9, 6), caps=(False, False), dirt=np.repeat(np.clip(0.2 + 0.5 * fbm(np.stack([x, 0 * x, 0 * x], -1), 9.0, 2, 3), 0, 0.8), a.pick(14, 9, 6)), tone=0.4)
    # Bead at the hand's end.
    lathe(a, [(-0.2050, 0.0022), (-0.2030, 0.0085), (-0.1970, 0.0136), (-0.1890, 0.0150), (-0.1810, 0.0136), (-0.1755, 0.0100), (-0.1735, 0.0118), (-0.1690, 0.0118), (-0.1670, 0.0094)], BRASS, sides=(22, 12, 7), dirt=0.2, tone=0.55)
    # Head: it pushes the ball home, so it is flat in front, with a waist behind it that has been struck often.
    lathe(a, [(0.8860, 0.0090), (0.8880, 0.0122), (0.8950, 0.0122), (0.8970, 0.0104), (0.9040, 0.0112), (0.9180, 0.0160), (0.9320, 0.0186), (0.9560, 0.0190), (0.9630, 0.0172), (0.9650, 0.0140)], BRASS, sides=(24, 12, 7), dirt=0.3, tone=0.5)
    if a.detail == 0:
        p, turns = [(-0.1010, 0.0092)], 54
        for k in range(turns):
            q = -0.100 + 0.200 * k / turns
            p += [(q + 0.0004, 0.0113), (q + 0.0018, 0.0131), (q + 0.0032, 0.0115)]
        lathe(a, p + [(0.1010, 0.0092)], "CordIndigo", sides=(12, 9, 6), caps=(False, False), dirt=0.4, tone=0.45)
    else:
        lathe(a, [(-0.1010, 0.0090), (-0.1000, 0.0126), (0.1000, 0.0126), (0.1010, 0.0090)], "CordIndigo", sides=(12, 9, 6), caps=(False, False), dirt=0.4, tone=0.45)
    a.ucx_beam((-0.205, 0, 0), (0.965, 0, 0), 0.017)


# Pots, tubes, bundles ----------------------------------------------------------------------------------------------------------
def fire_pot(a, lit=True):
    """Clay ball filled with powder, 14 cm: two bowls glued mouth to mouth, paper over the seam, a net of straw rope, the match in its neck."""
    V, F = cube_sphere(a.pick(14, 7, 3))
    g = 0.0014 * fbm(V, 2.3, 3, 5) + 0.0005 * noise(V, 14.0, 6)
    P = V * (np.array([0.0630, 0.0630, 0.0585]) + g[:, None])
    burnt = np.clip(0.35 + 0.8 * fbm(V, 1.5, 3, 8), 0, 0.9)
    a.add(P, F, box_uv(P, F, "ClayPot"), "ClayPot", tone=np.clip(0.55 + 0.4 * noise(V, 1.8, 3), 0, 1), dirt=burnt)
    # Paper pasted over the seam, its edges torn.
    n = a.pick(48, 24, 12)
    t = np.linspace(0, 2 * math.pi, n, endpoint=False)
    ring = np.stack([np.cos(t), np.sin(t), 0 * t], -1)
    low, high = -0.0130 + 0.0030 * noise(ring, 5.0, 11), 0.0120 + 0.0034 * noise(ring, 5.5, 12)
    row = lambda h: np.stack([np.cos(t) * 0.0644 * np.sqrt(1 - (h / 0.0585) ** 2), np.sin(t) * 0.0644 * np.sqrt(1 - (h / 0.0585) ** 2), h], -1)
    R = np.stack([row(low), row(low * 0.5), row(0 * low), row(high * 0.5), row(high)])
    a.loft(R, plain_uv(R, "PaperGlued"), "PaperGlued", caps=(False, False), tone=0.35, dirt=np.clip(0.35 + 0.4 * noise(R, 40.0, 4), 0, 0.9).reshape(-1))
    # Neck with a plug of clay around the match.
    lathe(a, [(0.0510, 0.0250), (0.0570, 0.0215), (0.0650, 0.0205), (0.0700, 0.0228), (0.0730, 0.0232), (0.0745, 0.0205), (0.0730, 0.0150), (0.0755, 0.0095), (0.0770, 0.0030)], "ClayPot", "z", sides=(22, 12, 7), caps=(False, False), tone=0.35, dirt=0.5)
    # Rope: a ring at the waist of the ball, one under the neck, six cords between them and below.
    for h, r, w in ((0.0555, 0.0268, 0.0034), (-0.0470, 0.0400, 0.0032), (0.0, 0.0672, 0.0034)):
        q = np.linspace(0, 2 * math.pi, a.pick(37, 17, 8))
        tube(a, np.stack([r * np.cos(q), r * np.sin(q), h + 0.0012 * np.sin(5 * q)], -1), w, "Rope", ("ring", h), a.pick(7, 5, 3), caps=(False, False), uv_rope=True, dirt=0.35, tone=0.5)
    for k in range(6):
        q = 2 * math.pi * k / 6 + 0.2
        v = np.linspace(1.12, -0.92, a.pick(13, 7, 4))
        lean = 0.30 * np.sin(np.linspace(0, math.pi, len(v))) * (1 if k % 2 else -1)
        path = np.stack([0.0665 * np.cos(v) * np.cos(q + lean), 0.0665 * np.cos(v) * np.sin(q + lean), 0.0622 * np.sin(v)], -1)
        tube(a, path, 0.0029, "Rope", ("net", k), a.pick(6, 4, 3), uv_rope=True, dirt=0.35, tone=0.45)
    fuse = np.array([(0, 0, 0.070), (0.001, 0, 0.084), (0.006, 0.002, 0.098), (0.014, 0.003, 0.108)])
    rope(a, fuse, 0.0036, "fuse", "MatchCord", tone=0.5)
    if lit:
        match_end(a, fuse[-1], (0.72, 0.1, 0.70), 0.0036, "tip", 0.022)
    a.ucx_hull(np.concatenate([P[a.thin(P, 4, 1, 1)] * 1.05, [(0.022 * x, 0.022 * y, 0.075) for x in (-1, 1) for y in (-1, 1)]]))


def cold_pot(a):
    """One that waits in the bag."""
    fire_pot(a, lit=False)


def hayago(a, at=(0.0, 0.0, 0.0), axis=(1.0, 0.0, 0.0), cord=True, key="tube", hull=True):
    """One charge of powder in a tube of bamboo, stopped with wood; it hangs at the belt by its cord."""
    d = unit(axis)
    e1, e2 = frame(d)
    p = lambda x, y=0.0, z=0.0: np.asarray(at, float) + d * x + e1 * y + e2 * z
    s = np.array([-0.0450, -0.0440, -0.030, -0.0285, -0.0270, -0.0255, 0.010, 0.030, 0.0385, 0.0395])
    r = np.array([0.0098, 0.0108, 0.0108, 0.0117, 0.0104, 0.0110, 0.0108, 0.0107, 0.0106, 0.0098])
    if a.detail == 2:
        s, r = s[[0, -1]], np.array([0.0110, 0.0106])
    tube(a, np.array([p(v) for v in s]), r, "Bamboo", key, a.pick(14, 8, 5), dirt=0.35)
    s = np.array([0.0385, 0.0400, 0.0420, 0.0440, 0.0480, 0.0500])
    r = np.array([0.0082, 0.0098, 0.0102, 0.0088, 0.0092, 0.0066])
    tube(a, np.array([p(v) for v in (s if a.detail < 2 else s[[0, -1]])]), r if a.detail < 2 else r[[1, -1]], "WoodDark", (key, "stop"), a.pick(12, 7, 5), tone=0.4, dirt=0.2)
    for x in (-0.012, 0.026):
        if a.detail < 2:
            tube(a, np.array([p(x - 0.0022), p(x - 0.0018), p(x + 0.0018), p(x + 0.0022)]), np.array([0.0106, 0.0118, 0.0118, 0.0106]), "LacquerBlack", (key, x), a.pick(12, 8), tone=0.3)
    if cord:
        loop = [p(0.026, 0.0115), p(0.040, 0.0150), p(0.056, 0.0080), p(0.064, 0.0), p(0.056, -0.0080), p(0.040, -0.0150), p(0.026, -0.0115)]
        rope(a, np.array(loop) - e1 * 0, 0.0014, (key, "cord"), "CordIndigo", tone=0.4)
    if hull:
        a.ucx_beam(p(-0.045), p(0.050), 0.012)


def _culm(a, y, z, x0, x1, r, key, mat):
    """One bamboo of the bundle, cut off square: one looks into its end."""
    g = rng(a.name, key)
    r1 = r * g.uniform(0.86, 0.96)
    bamboo(a, (x0, y, z), (x1, y, z), r, r1, key, node=0.31, bow=0.0025, mat=mat, sides=(12, 8, 5), caps=(True, a.detail == 2), dirt=np.clip(g.uniform(0.05, 0.3), 0, 1))
    if a.detail < 2:
        n = a.pick(12, 8)
        t = np.linspace(0, 2 * math.pi, n, endpoint=False)
        row = lambda x, k: np.stack([np.full(n, x), y + k * np.cos(t), z + k * np.sin(t)], -1)
        R = np.stack([row(x1, r1), row(x1 + 0.0008, r1 * 0.80), row(x1 - 0.045, r1 * 0.76)])
        a.loft(R, plain_uv(R, "BambooPale"), "BambooPale", caps=(False, True), tone=np.repeat([0.75, 0.7, 0.05], n), dirt=np.repeat([0.1, 0.15, 0.95], n))


def bamboo_bundle(a):
    """Green and dry bamboo tied into a roll, 1.70 m long and 0.46 m thick, with a grip at its back: one man pushes it before him against
    ball and arrow. +X is up. It has been shot at."""
    c, g = -0.290, rng("bundle")
    rows = [(0.0, 0.0, 0.056)] + [(0.112, k * math.pi / 3 + 0.1, 0.054) for k in range(6)]
    n = 13
    rows += [(0.192, 2 * math.pi * k / n, 0.0440) for k in range(n)]
    tops = []
    for k, (off, t, r) in enumerate(rows):
        r = r * g.uniform(0.88, 1.05) * (0.92 if off > 0.15 else 0.96)
        off = min(off + g.uniform(-0.004, 0.004), 0.230 - r) if off else 0
        y, z = off * math.sin(t), c - off * math.cos(t)
        x0, x1 = -1.045 + g.uniform(0, 0.018), 0.625 + g.uniform(-0.055, 0.022)
        tops.append((y, z, r))
        _culm(a, y, z, x0, x1, r, ("culm", k), "BambooGreen" if g.random() < 0.45 else "Bamboo")
    # Three bindings of thick straw rope, each with a knot on the side.
    for k, x in enumerate((-0.80, -0.22, 0.36)):
        for turn in range(3):
            t = np.linspace(0, 2 * math.pi, a.pick(49, 25, 13))
            r = 0.2335 + 0.0030 * np.cos(n * t + 0.3)
            tube(a, np.stack([x + 0.021 * (turn - 1) + 0.004 * np.sin(t + k), r * np.sin(t), c - r * np.cos(t)], -1), 0.0100, "Rope", ("tie", k, turn), a.pick(7, 5, 3), caps=(False, False), uv_rope=True, dirt=0.4, tone=0.4 + 0.1 * turn)
        if a.detail < 2:
            q = 0.9 + 1.6 * k
            at = np.array([x, 0.246 * math.sin(q), c - 0.246 * math.cos(q)])
            out = unit(at - [x, 0, c])
            side = np.cross([1, 0, 0], out)
            rope(a, np.array([at - side * 0.030, at + out * 0.014 - side * 0.008 + [0.012, 0, 0], at + out * 0.016 + side * 0.010 - [0.010, 0, 0], at + side * 0.030]), 0.0105, ("knot", k), dirt=0.4)
            for j, long in enumerate((0.13, 0.09)):
                p0 = at + out * 0.008 + side * (0.012 - 0.024 * j)
                rope(a, np.array([p0, p0 + out * 0.012 - np.array([long * 0.45, 0, 0]) + side * 0.010 * (1 - 2 * j), p0 + out * 0.004 - np.array([long, 0, 0]) + side * 0.022 * (1 - 2 * j)]), 0.0085, ("end", k, j), dirt=0.45)
    # The grip: a hard pole held off the bundle by two pegs, bound where the hand lies.
    log(a, (-0.262, 0, 0), (0.262, 0, 0), 0.0166, 0.0160, STOCK, "grip", bow=0.002, rough=0.0006, seg=0.06, sides=(14, 9, 6), dirt=0.35, tone=0.4)
    for x in (-0.205, 0.205):
        log(a, (x, 0, 0.012), (x, 0, -0.105), 0.0150, 0.0165, "WoodDark", ("peg", x), bow=0.0, rough=0.0008, seg=0.06, sides=(10, 7, 5), dirt=0.3)
        lashing(a, (x, 0, 0), (1, 0, 0), 0.0205, 4, 0.0042, ("bind", x), cross=(0.5, 0.5, 0.7))
    # Balls have gone in at the front: a dark hole in a pale split, some with splinters standing out.
    marks = [k for k, (y, z, r) in enumerate(tops) if z < c - 0.06]
    for k in range(a.pick(9, 5, 0)):
        y, z, r = tops[marks[k % len(marks)]]
        x, turn = g.uniform(-0.70, 0.50), g.uniform(-0.35, 0.35)
        out = np.array([0, math.sin(turn), -math.cos(turn)])
        side = np.cross([1.0, 0, 0], out)
        at = np.array([x, y, z]) + out * (r * 0.955)
        long, wide = g.uniform(0.05, 0.13), g.uniform(0.0050, 0.0080)
        t = np.linspace(0, 2 * math.pi, 14, endpoint=False)
        shape = np.stack([long * np.cos(t) * (1 + 0.25 * np.cos(3 * t + k)), wide * np.sin(t) * (0.5 + 0.7 * np.abs(np.sin(2 * t + k)))], -1)
        P = at + shape[:, :1] * np.array([1.0, 0, 0]) + shape[:, 1:] * side + out * 0.0016
        a.add(P, [tuple(range(14))], shape / 0.9, "BambooPale", tone=0.85, dirt=0.1)
        P = at + 0.0085 * np.cos(t)[:, None] * np.array([1.0, 0, 0]) + 0.0072 * np.sin(t)[:, None] * side + out * 0.0024
        a.add(P, [tuple(range(14))], shape, "Powder", tone=0.0)
        m = 7
        base = at + np.stack([g.uniform(-long, long, m) * 0.6, 0 * np.arange(m), 0 * np.arange(m)], -1) + side * g.uniform(-wide, wide, (m, 1))
        blades(a, base, np.stack([g.uniform(-1, 1, m), 0 * np.arange(m), 0 * np.arange(m)], -1) + out * g.uniform(0.25, 0.9, (m, 1)), g.uniform(0.015, 0.045, m), 0.0035, "BambooPale", ("splint", k), 0.0, 1, tone=0.8)
    a.ucx_hull([(x, 0.232 * math.sin(t), c + 0.232 * math.cos(t)) for x in (-1.05, 0.64) for t in np.linspace(0, 2 * math.pi, 10, endpoint=False)])


KIT = {
    "SM_Teppo_A": (teppo, 16000, "small of the stock where the main hand holds it, muzzle to +X, lock to -Y"),
    "SM_Tanzutsu_A": (tanzutsu, 14000, "small of the stock where the hand holds it, muzzle to +X, lock to -Y"),
    "SM_Ozutsu_A": (ozutsu, 18000, "small of the stock where the main hand holds it, muzzle to +X, lock to -Y"),
    "SM_Ramrod_A": (ramrod, 9000, "main hand grip, head to +X"),
    "SM_FirePot_A": (fire_pot, 12000, "middle of the ball, match to +Z"),
    "SM_Hayago_A": (hayago, 2500, "middle of the tube, stopper to +X"),
    "SM_BambooBundle_A": (bamboo_bundle, 40000, "middle of the grip, top to +X, bamboo to -Z"),
}
