"""What the men with the torches bring to Sugino: a torch of pine splints and straw that has lain in the river for an hour, and the drops
that fall from it. Section 5.6 of Docs/DESIGN.md; anim_moves_crowd.py holds it.
"""
import math

import numpy as np

from assets_props import lathe
from hata_mesh import bamboo, blades, fbm, lashing, log, rng, rope, tube, unit

HEAD, END = 0.300, 0.640                      # where the straw begins and ends, along +X


def torch(a):
    """Split pine round the end of a bamboo, wrapped in straw and tied four times; never lit. The straw is dark with water, clings together, and
    its ends hang down in points. +X is the end that ought to burn."""
    g = rng("torch")
    bamboo(a, (-0.220, 0, 0), (0.330, 0, 0), 0.0135, 0.0125, "handle", node=0.19, bow=0.002, mat="Bamboo", sides=(14, 9, 6), dirt=0.35)
    # The splints stand out of the straw at the end, sooty from none of their own fires.
    n = a.pick(13, 8, 4)
    for k in range(n):
        t, off = 2 * math.pi * k / n * 2.6, 0.006 + 0.020 * math.sqrt(k / n)
        y, z = off * math.cos(t), off * math.sin(t)
        log(a, (HEAD + 0.02, y * 0.7, z * 0.7), (END + g.uniform(0.004, 0.040), y * 1.15, z * 1.15), 0.0058, 0.0045, "WoodOakDark" if k % 3 else "WoodDark", ("splint", k), bow=0.003, rough=0.0009, seg=0.09, sides=(6, 5, 4), dirt=0.7, tone=0.15)
    # The straw: a body that swells between its bindings, and stalks that lie on it.
    x = np.linspace(HEAD - 0.045, END, a.pick(40, 20, 9))
    ties = (HEAD + 0.005, HEAD + 0.105, HEAD + 0.205, HEAD + 0.300)
    nip = sum(np.exp(-((x - t) / 0.013) ** 2) for t in ties)
    body = 0.0150 + 0.0265 * np.clip((x - HEAD + 0.045) / 0.075, 0, 1) - 0.0062 * nip - 0.010 * np.clip((x - END + 0.05) / 0.05, 0, 1)
    sides = (26, 13, 7)
    lathe(a, np.stack([x, body], -1), "StrawWet", sides=sides, caps=(True, True), tone=0.05, dirt=np.repeat(np.clip(0.62 + 0.5 * fbm(np.stack([x, 0 * x, 0 * x], -1), 14.0, 2, 3), 0.3, 1.0), a.pick(*sides)))
    count = a.pick(230, 80, 0)
    if count:
        t, at = g.uniform(0, 2 * math.pi, count), g.uniform(HEAD - 0.05, END - 0.09, count)
        r = np.interp(at, x, body) - 0.0010
        base = np.stack([at, r * np.cos(t), r * np.sin(t)], -1)
        way = np.stack([np.ones(count), 0.10 * np.cos(t) + g.uniform(-0.12, 0.12, count) * -np.sin(t), 0.10 * np.sin(t) + g.uniform(-0.12, 0.12, count) * np.cos(t)], -1)
        blades(a, base, way, g.uniform(0.07, 0.15, count), 0.0034, "StrawWet", "stalks", 0.05, a.pick(2, 1), tone=0.06, dirt=0.75)
    for k, at in enumerate(ties):
        lashing(a, (at, 0, 0), (1, 0, 0), float(np.interp(at, x, body)) + 0.0006, a.pick(3, 2, 1), 0.0040, ("tie", k), tilt=0.10)
    if a.detail < 2:
        rope(a, np.array([(ties[0], 0.036, 0.0), (ties[0] - 0.03, 0.046, -0.006), (ties[0] - 0.09, 0.044, -0.004), (ties[0] - 0.13, 0.040, 0.004)]), 0.0032, "tail", dirt=0.7)
    # Wet points at the end, where the water runs together.
    m = a.pick(26, 12, 0)
    if m:
        t = g.uniform(0, 2 * math.pi, m)
        base = np.stack([np.full(m, END - 0.012), 0.020 * np.cos(t), 0.020 * np.sin(t)], -1)
        blades(a, base, np.stack([np.ones(m), 0.35 * np.cos(t), 0.35 * np.sin(t)], -1), g.uniform(0.035, 0.080, m), 0.0060, "StrawWet", "points", 0.1, a.pick(2, 1), tone=0.02, dirt=0.95)
    a.ucx_beam((-0.22, 0, 0), (0.30, 0, 0), 0.016)
    a.ucx_beam((0.27, 0, 0), (END + 0.03, 0, 0), 0.042)


def drop(a):
    """Water on its way down, drawn out by its own speed: that is all one sees of a drop from two steps away. +X is down."""
    s = np.array([-0.0150, -0.0100, -0.0030, 0.0025, 0.0055, 0.0070])
    lathe(a, np.stack([s, np.array([0.0002, 0.0009, 0.0021, 0.0027, 0.0019, 0.0003])], -1), "SteelBlade", sides=(9, 6, 4), caps=(True, True), tone=0.8, dirt=0.0)
    a.ucx_beam((-0.012, 0, 0), (0.006, 0, 0), 0.003)


KIT = {
    "SM_Torch_A": (torch, 9000, "main hand grip, the end that burns to +X"),
    "SM_WaterDrop_A": (drop, 200, "middle, falls to +X"),
}
