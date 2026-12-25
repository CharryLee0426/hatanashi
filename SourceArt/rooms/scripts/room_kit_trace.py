"""What people left behind in the rooms of chapter 5: the ledger that goes on from the desk up a post and out of the window, two ink prints below it, doors that are shut but for a hand's
breadth, a shelf without its registers, and the gate of the keep with the bird on its post, its two leaves and what lies behind them.

See build_room_kit.py; the tools are those of room_kit_lime.py, the brush is that of room_kit_red.py. The two characters that this kit adds to it, the name of the village, are drawn here
stroke by stroke like all others, from no typeface. The names are put together from the same signs as those on the banner; nobody of the story is among them."""
import math

import numpy as np

import hata_mesh
import room_kit_red
from hata_mesh import catmull, noise, rng, tube, unit
from room_kit_castle import PICTURES, painted
from room_kit_keep import LEVELS, SHELF_D, SHELF_H, SHELF_L, _shelf_frame
from room_kit_lime import block, crisp, ribbon, strip_of, timber
from room_kit_red import names, strokes_of, written
from room_kit_works import SOLE, TOES, _sole

FULL = 2 * math.pi
hata_mesh.LAYOUT.update({"TraceWood": "WoodDark", "TraceWorn": "WoodPale"})          # kits/trace.materials.json
room_kit_red.STROKES.update({
    "葛": "h 8 13 92 10;s 34 3 35 23;s 66 3 64 23;s 29 29 31 56;z 29 29 72 27 70 54;h 32 42 69 41;h 32 55 69 54;p 34 57 25 70 8 82;z 27 68 88 64 83 93 70 90;p 52 70 46 80 38 87;d 53 77 64 86;g 30 80 32 95 50 95 68 93",
    "葉": "h 8 13 92 10;s 34 3 35 23;s 66 3 64 23;h 6 36 94 33;s 26 25 28 56;s 50 25 50 49;s 73 23 71 49;h 28 49 72 48;h 28 57 82 55;h 6 71 94 68;s 50 58 50 98;p 48 71 32 85 8 95;n 52 71 68 85 94 94",
})
INK = "RoomWorksInk"
HOUSES = [n for n in names(120, "trace") if len(n) == 2]    # twenty-three households, one line each: ten on the desk, thirteen on the post
HOUSES = HOUSES[:22] + [next(n for n in HOUSES[22:] if n[-1] == "吉")]          # the last one ends with a stroke from left to right, from which the brush goes on
ON_DESK = 10
SIGN = 0.086                                               # side of a character of a name
THICK = 0.15                                               # half a side of the post


def desk(a):
    """The low desk of the clerk, 1.30 m along X, 0.31 m high, bare. The writing starts at its right end with the name of the village, large, and runs on to the left; at the right two rings where
    bowls stood upside down. One reads it from -Y."""
    crisp(a, 45)
    L, W, H = 1.30, 0.62, 0.31
    for k, y in enumerate((-0.207, 0.0, 0.207)):
        timber(a, (-L / 2, y, H - 0.015), (L / 2, y, H - 0.015), 0.2055, 0.030, "TraceWorn", ("top", k), bevel=0.003, wear=0.001, bow=0.0, tone=0.42 + 0.05 * k)
    for s in (-1, 1):
        timber(a, (s * (L / 2 - 0.09), -W / 2 + 0.03, 0.13), (s * (L / 2 - 0.09), W / 2 - 0.03, 0.13), 0.026, 0.27, "KeepWood", ("side", s), bevel=0.004, wear=0.002, tone=0.5)
        timber(a, (s * (L / 2 - 0.09), -W / 2 + 0.01, 0.018), (s * (L / 2 - 0.09), W / 2 - 0.01, 0.018), 0.055, 0.036, "KeepWood", ("foot", s), bevel=0.005, wear=0.002, tone=0.4)
    timber(a, (-L / 2 + 0.10, 0.0, 0.20), (L / 2 - 0.10, 0.0, 0.20), 0.022, 0.08, "KeepWood", "rail", bevel=0.004, wear=0.002, tone=0.45)
    top = lambda u, v, lift: np.stack(np.broadcast_arrays(u, v, H + 0.0012 + np.asarray(lift, float)), -1)
    written(a, "葛葉", top, (0.300, 0.150), 0.185, INK, "village", kind="flat", bold=1.05, tone=0.3)
    for k in range(ON_DESK):
        column, row = divmod(k, 2)
        written(a, HOUSES[k], top, (0.125 - 0.150 * column, 0.196 - 0.232 * row), SIGN * 1.12, INK, ("house", k), kind="flat", bold=1.05, tone=0.3)
    for k, (x, y) in enumerate(((0.520, 0.135), (0.535, -0.060))):          # the rim of a bowl drew a ring, darker where it stood longer
        t = np.linspace(0, FULL, 49)
        wide = 0.0055 + 0.0022 * noise(np.stack([np.cos(t), np.sin(t), 0 * t + k], -1), 1.7, 5)
        P = np.stack([np.stack([x + (0.063 + s * wide) * np.cos(t), y + (0.063 + s * wide) * np.sin(t), 0 * t + H + 0.0011], -1) for s in (1, -1)], 1)
        ribbon(a, P, INK, tone=0.35)
        ribbon(a, np.stack([np.stack([x + f * 0.056 * np.cos(t), y + f * 0.056 * np.sin(t), 0 * t + H + 0.0008], -1) for f in (1.0, 0.02)], 1), "TraceWorn", tone=0.85)       # under it the wood stayed clean
    a.ucx_box((0, 0, H / 2), (L, W, H))


def post(a):
    """A post of the house, 0.30 m thick, 3.6 m high, and the open window at its right as far as x = 1.9: the lines climb the post, thirteen of them, and the last stroke of the last one goes on
    over the edge and across the frame into the open air. Front to -Y; the walls of the keep fit to both sides."""
    crisp(a, 45)
    timber(a, (0, 0, -0.04), (0, 0, 3.64), 2 * THICK, 2 * THICK, "TraceWorn", "post", up=(0, 1, 0), bevel=0.012, wear=0.003, bow=0.0, tone=0.40)
    x0, x1, low, high = THICK - 0.005, 1.90, 0.88, 2.26
    front = -0.062                                                          # the face of the frame
    timber(a, (x0, 0, low - 0.045), (x1, 0, low - 0.045), 0.17, 0.09, "KeepWood", "sill", bevel=0.006, wear=0.003, bow=0.0, tone=0.5)
    timber(a, (x0, 0, high + 0.045), (x1, 0, high + 0.045), 0.124, 0.09, "TraceWorn", "head", bevel=0.005, wear=0.002, bow=0.0, tone=0.42)
    timber(a, (x0 + 0.045, 0, low), (x0 + 0.045, 0, high), 0.09, 0.124, "TraceWorn", "left", up=(0, 1, 0), bevel=0.005, wear=0.002, bow=0.0, tone=0.42)
    timber(a, (x1 - 0.045, 0, low), (x1 - 0.045, 0, high), 0.09, 0.124, "KeepWood", "right", up=(0, 1, 0), bevel=0.005, wear=0.002, bow=0.0, tone=0.5)
    for k in range(4):                                                      # boards below the sill, and one row above the head
        z = 0.10 + 0.2 * k
        timber(a, (x0, 0.0, z), (x1, 0.0, z), 0.04, 0.198, "KeepBoard", ("low", k), bevel=0.003, wear=0.003, bow=0.0, tone=0.35 + 0.08 * (k % 3))
    timber(a, (x0, 0.0, high + 0.125), (x1, 0.0, high + 0.125), 0.04, 0.075, "KeepBoard", "high", bevel=0.003, wear=0.003, bow=0.0, tone=0.4)
    for k, y in enumerate((-0.03, 0.03)):                                   # the grooves in which the paper windows ran
        timber(a, (x0 + 0.09, y, low + 0.001), (x1 - 0.09, y, low + 0.001), 0.022, 0.006, "KeepWood", ("groove", k), bevel=0.001, wear=0.0, bow=0.0, tone=0.1)
    face = lambda u, v, lift: np.stack(np.broadcast_arrays(u, -THICK - 0.0045 - np.asarray(lift, float), v), -1)
    left = HOUSES[ON_DESK:]
    for k, name in enumerate(left):
        row, column = divmod(k, 2)
        at = (0.071 - 0.142 * column if k < len(left) - 1 else 0.052, 0.655 + 0.214 * row + 0.5 * SIGN)
        written(a, name, face, at, SIGN, INK, ("house", k), kind="flat", bold=1.15, tone=0.3)
    # The last stroke: up from the last sign, over the edge of the post, across the frame and out.
    z = 0.655 + 0.214 * ((len(left) - 1) // 2)
    sweep = [((0.066, z - 0.083), 0.008), ((0.086, z - 0.072), 0.014), ((0.112, z - 0.005), 0.021), ((THICK - 0.008, z + 0.130), 0.018)]
    on = lambda points, y: _stroke(a, points, lambda u, v: np.stack(np.broadcast_arrays(u, y, v), -1))
    on(sweep, -THICK - 0.0050)
    on([((THICK - 0.002, z + 0.150), 0.018), ((THICK + 0.030, z + 0.225), 0.015), ((THICK + 0.058, z + 0.285), 0.010), ((THICK + 0.084, z + 0.335), 0.004)], front - 0.0045)
    a.ucx_box((0, 0, 1.8), (2 * THICK, 2 * THICK, 3.68))
    a.ucx_box(((x0 + x1) / 2, 0, low / 2), (x1 - x0, 0.14, low))


def _stroke(a, points, place):
    """One stroke of the brush through ((u, v), width) as a thin ribbon."""
    P = catmull(np.array([p for p, _ in points], float), 8)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
    W = np.interp(run / run[-1], np.linspace(0, 1, len(points)), [w for _, w in points])
    d = unit(np.gradient(P, axis=0))
    side = np.stack([-d[:, 1], d[:, 0]], -1)
    Q = P[:, None] + side[:, None] * (np.array([-0.5, 0.5])[None, :, None] * W[:, None, None])
    ribbon(a, place(Q[..., 0], Q[..., 1]), INK, tone=0.3, flip=False, uv=np.stack(np.broadcast_arrays(np.array([[0.0, 0.03]]), run[:, None]), -1))


def feet(a):
    """Two bare feet that stood in ink, side by side, the toes to +Y: a print in its first wetness, black at the edges and thin under the arch. 0.21 m long, flat on the floor."""
    crisp(a, 60)
    length, step = 0.215, 0.0021
    for s, (x, y, yaw) in ((1, (-0.082, 0.0, 0.10)), (-1, (0.082, -0.012, -0.13))):
        u, v = np.arange(-0.04, 1.06, step / length), np.arange(-0.24, 0.25, step / length)
        U, V = np.meshgrid(u, v, indexing="ij")
        inside = _sole(U, V, SOLE, TOES) + 0.018 * noise(np.stack([U * 9, V * 9, 0 * U + s], -1), 1.0, 3)
        hole = 0.35 * noise(np.stack([U * 22, V * 22, 0 * U + 5 * s], -1), 1.0, 9) + 1.1 * np.exp(-(((U - 0.42) / 0.16) ** 2 + ((V + 0.06) / 0.09) ** 2))      # no ink where the arch did not touch
        along, across = (U - 0.5) * length, V * length * s
        c, k = math.cos(yaw + math.pi / 2), math.sin(yaw + math.pi / 2)
        P = np.stack([x + along * c - across * k, y + along * k + across * c, np.full_like(U, 0.0016)], -1)
        i, j = np.meshgrid(np.arange(len(u) - 1), np.arange(len(v) - 1), indexing="ij")
        q = np.stack([i * len(v) + j, (i + 1) * len(v) + j, (i + 1) * len(v) + j + 1, i * len(v) + j + 1], -1).reshape(-1, 4)
        q = q[(inside.reshape(-1)[q].min(1) > 0) & (hole.reshape(-1)[q].mean(1) < 0.62)]
        q = q[:, ::-1] if s < 0 else q
        use, back = np.unique(q, return_inverse=True)
        q, F = back.reshape(q.shape), P.reshape(-1, 3)[use]
        a.add(F, q, F[q.reshape(-1), :2] / 0.5, INK, tone=0.3)
    g = rng(a.name, "drops")
    for k in range(9):                                                      # and what fell off the brush
        r, t = g.uniform(0.004, 0.012), np.linspace(0, FULL, 13)
        x, y = g.uniform(-0.24, 0.26), g.uniform(0.03, 0.24)
        ribbon(a, np.stack([np.stack([x + r * f * np.cos(t), y + r * f * np.sin(t), 0 * t + 0.0016], -1) for f in (1.0, 0.02)], 1), INK, tone=0.3)


# Doors that are shut ---------------------------------------------------------------------------------------------------------------------------------------
def crack(gap, x):
    def build(a):
        """Two board doors of a house in the town, 1.76 m wide and 1.98 m high, front to -Y, pivot at the middle of the sill: pushed together but for a gap at `x`. Whoever looks out of it is one
        of the "people" of the room, who stands or kneels behind it in the house."""
        crisp(a, 45)
        W, H = 1.76, 1.98
        for s in (-1, 1):
            edge, out = x + s * gap / 2, s * W / 2
            y = 0.018 * s
            count = max(2, round(abs(out - edge) / 0.21))
            wide = (out - edge) / count
            for k in range(count):
                cx = edge + wide * (k + 0.5)
                timber(a, (cx, y, 0.03), (cx, y, H - 0.02), abs(wide) - 0.003, 0.022, "TownWood", ("board", s, k), up=(0, 1, 0), bevel=0.002, wear=0.002, bow=0.0, tone=0.35 + 0.1 * ((k * 5 + s) % 3))
            for z in (0.16, 0.70, 1.25, 1.80):
                timber(a, (edge, y - 0.019, z), (out, y - 0.019, z), 0.024, 0.052, "TownWoodDark", ("bar", s, z), bevel=0.003, wear=0.002, bow=0.0, tone=0.4)
            timber(a, (edge + s * 0.022, y - 0.012, 0.03), (edge + s * 0.022, y - 0.012, H - 0.02), 0.044, 0.034, "TownWoodDark", ("stile", s), up=(0, 1, 0), bevel=0.003, wear=0.002, bow=0.0, tone=0.5)
        timber(a, (-W / 2, 0.0, 0.008), (W / 2, 0.0, 0.008), 0.13, 0.036, "TownWoodDark", "sill", bevel=0.004, wear=0.003, bow=0.0, tone=0.3)
        timber(a, (-W / 2, 0.0, H + 0.02), (W / 2, 0.0, H + 0.02), 0.13, 0.075, "TownWoodDark", "head", bevel=0.004, wear=0.003, bow=0.0, tone=0.3)
        a.ucx_box((0, 0, H / 2), (W, 0.12, H))
    return build


def rabbit_lantern(a):
    """The lantern of a house whose child cannot read yet: the rabbit from the rack of the lantern maker, chapter 3, a little larger than those of the others."""
    crisp(a, 38)
    painted(a, (0, 0, -0.03), [name for name, *_ in PICTURES].index("rabbit"), r=0.185, h=0.44, key="rabbit")
    tube(a, [(0, -0.004, -0.045), (0, -0.018, -0.02), (0, 0.0, 0.0), (0, 0.016, -0.02), (0, 0.002, -0.045)], 0.004, "Rope", "tie", 5)


# The gate of the keep --------------------------------------------------------------------------------------------------------------------------------------
GATE_X, GATE_R = 2.35, 0.36                                 # the round posts: where they stand, their radius
HINGE = (1.885, 0.83)
BIRD_Z, BIRD_AT = 1.46, math.radians(-60)                   # as high as a chest, and from the doorway a good way round to the court: the light of the fire on this side comes flat over it


def carved_swallow(a, centre, radius, angle, z, size):
    """A swallow cut into the wood with the point of a small knife, as wide as a hand: long wings, a tail like open scissors. Shallow, and polished by the thumbs that have gone over it since."""
    def on(points, lift):
        u, v = np.moveaxis(np.asarray(points, float) * size, -1, 0)
        return np.stack([centre[0] + (radius + lift) * np.cos(angle + u / radius), centre[1] + (radius + lift) * np.sin(angle + u / radius), z + v], -1)

    def loft(one, other, mat, lift, tone=0.75):
        """A piece between two edges with as many points."""
        A, B = (catmull(np.array(P, float), 6) for P in (one, other))
        s = np.linspace(0, 1, 4)[None, :, None]
        G = A[:, None] * (1 - s) + B[:, None] * s
        way = np.cross(np.append(G[-1, 0] - G[0, 0], 0), np.append(G[len(G) // 2, -1] - G[len(G) // 2, 0], 0))[2]
        ribbon(a, on(G, lift), mat, tone=tone, flip=way < 0, uv=G * size)

    for grow, mat, lift in ((1.0, "TraceWorn", 0.0125),):
        loft([(-0.36, 0.075), (-0.27, 0.130), (-0.10, 0.085), (0.10, 0.030)], [(-0.36, 0.070), (-0.28, 0.020), (-0.10, -0.045), (0.10, -0.030)], mat, lift)                      # head and body
        loft([(-0.36, 0.085), (-0.41, 0.068), (-0.455, 0.050)], [(-0.355, 0.055), (-0.40, 0.050), (-0.455, 0.047)], mat, lift)                                                      # bill
        loft([(-0.20, 0.10), (-0.10, 0.30), (0.10, 0.47), (0.40, 0.56)], [(0.00, 0.06), (0.05, 0.20), (0.17, 0.36), (0.40, 0.555)], mat, lift + 0.0004)                               # the far wing
        loft([(-0.17, -0.02), (-0.12, -0.22), (0.02, -0.42), (0.26, -0.56)], [(0.02, -0.03), (0.02, -0.15), (0.10, -0.32), (0.26, -0.555)], mat, lift + 0.0004)                       # the near one
        loft([(0.07, 0.035), (0.24, 0.070), (0.42, 0.145), (0.60, 0.235)], [(0.08, 0.000), (0.25, 0.018), (0.43, 0.105), (0.60, 0.228)], mat, lift + 0.0002)                           # the scissors
        loft([(0.08, 0.002), (0.25, -0.020), (0.43, -0.050), (0.62, -0.060)], [(0.07, -0.030), (0.24, -0.068), (0.42, -0.098), (0.62, -0.068)], mat, lift + 0.0002)
    line = lambda points, wide: loft([(x, y + wide / 2) for x, y in points], [(x, y - wide / 2) for x, y in points], "TraceWood", 0.0135, tone=0.05)
    line([(-0.26, 0.085), (-0.245, 0.086), (-0.23, 0.085)], 0.030)                                                                                                                   # the eye
    line([(-0.18, 0.055), (-0.08, 0.040), (0.05, 0.012)], 0.012)
    line([(-0.02, 0.16), (0.09, 0.32), (0.26, 0.48)], 0.012)
    line([(-0.05, -0.13), (0.03, -0.29), (0.16, -0.47)], 0.012)
    line([(0.10, 0.000), (0.18, -0.002), (0.25, 0.000)], 0.012)


def staved(a, x, low, high, r0, r1, key, staves=12, first=0.0):
    """A great round post as they build one when no tree is thick enough: staves round a core, held by iron. Every stave wears a plank of the texture of its own, so nothing is mirrored,
    and where two of them meet there is a joint. The middle of the first one is at the angle `first`."""
    z = np.linspace(low, high, 17)
    f = np.linspace(-1.0, 1.0, 7)
    for k in range(staves):
        turn = first + FULL * k / staves + f * math.pi / staves
        r = (r0 + (r1 - r0) * (z - low) / (high - low))[:, None] - 0.0055 * np.abs(f[None]) ** 9 + 0.0012 * noise(np.stack(np.broadcast_arrays(f[None] * 2.0 + 9 * k, z[:, None] * 1.5, 3.0), -1), 1.0, 3)
        mid, half, tile, axis, shift = strip_of("TraceWood", (a.name, key, k))
        u, v = np.broadcast_arrays(mid + 0.98 * half * f[None], z[:, None] / tile + shift)
        ribbon(a, np.stack([x + r * np.cos(turn)[None], r * np.sin(turn)[None], np.broadcast_to(z[:, None], r.shape)], -1), "TraceWood", tone=0.40 + 0.16 * ((k * 5) % 4) / 3, flip=True, uv=np.stack([u, v] if axis == 1 else [v, u], -1))


def keep_gate(a):
    """The gate of the keep, 4.6 m high and 7 m wide, without its leaves: two round posts, a beam as thick as a man, and behind them the frame in which they turn. On the left post, towards the
    doorway, a swallow. Front to -Y, pivot in the middle of the threshold."""
    crisp(a, 45)
    for s in (-1, 1):
        block(a, (s * GATE_X, 0.0, 0.05), (1.02, 1.02, 0.34), "KeepGranite", ("base", s), 9, bevel=0.03, rough=0.006, tone=0.45)
        staved(a, s * GATE_X, 0.18, 4.20, GATE_R, GATE_R * 0.97, ("post", s), first=BIRD_AT if s < 0 else math.pi - BIRD_AT)
        tube(a, [(s * GATE_X, 0, 0.22), (s * GATE_X, 0, 0.40)], GATE_R + 0.012, "IronForged", ("shoe", s), 40, tone=0.4)
        for z in (0.86, 2.30):
            tube(a, [(s * GATE_X, 0, z), (s * GATE_X, 0, z + 0.055)], GATE_R + 0.007, "IronForged", ("hoop", s, z), 40, tone=0.4)
        tube(a, [(s * GATE_X, 0, 3.70), (s * GATE_X, 0, 3.78)], GATE_R + 0.010, "IronForged", ("ring", s), 40, tone=0.4)
        timber(a, (s * 2.06, 0.72, 0.0), (s * 2.06, 0.72, 3.62), 0.34, 0.34, "TraceWood", ("jamb", s), up=(0, 1, 0), bevel=0.014, wear=0.004, bow=0.0, tone=0.42)
        for k in range(5):                                                   # the boarded wall between the gate and the stones
            timber(a, (s * (2.42 + 0.27 * k), 0.72, 0.06), (s * (2.42 + 0.27 * k), 0.72, 4.05), 0.266, 0.07, "KeepWood", ("wing", s, k), up=(0, 1, 0), bevel=0.004, wear=0.004, bow=0.0, tone=0.35 + 0.08 * (k % 3))
        for z in (0.20, 2.00, 3.90):
            timber(a, (s * 2.20, 0.655, z), (s * 3.68, 0.655, z), 0.07, 0.20, "TraceWood", ("tie", s, z), bevel=0.008, wear=0.004, bow=0.0, tone=0.4)
        for z in (3.02,):                                                    # from the post back to the jamb
            timber(a, (s * GATE_X, 0.20, z), (s * GATE_X, 0.70, z), 0.16, 0.26, "TraceWood", ("stay", s, z), bevel=0.008, wear=0.003, bow=0.0, tone=0.42)
    timber(a, (-3.55, 0, 4.40), (3.55, 0, 4.40), 0.56, 0.52, "TraceWood", "lintel", bevel=0.03, wear=0.008, bow=0.0, tone=0.48)
    for s in (-1, 1):
        block(a, (s * 3.56, 0, 4.40), (0.05, 0.60, 0.56), "IronForged", ("cap", s), 6, bevel=0.01, rough=0.002, tone=0.4)
    timber(a, (-2.30, 0.72, 3.52), (2.30, 0.72, 3.52), 0.36, 0.36, "TraceWood", "head", bevel=0.014, wear=0.004, bow=0.0, tone=0.42)
    timber(a, (-2.20, 0.72, 0.035), (2.20, 0.72, 0.035), 0.42, 0.09, "KeepGranite", "threshold", bevel=0.012, wear=0.004, bow=0.0, tone=0.5)
    carved_swallow(a, (-GATE_X, 0.0), GATE_R * 0.99, BIRD_AT, BIRD_Z, 0.21)
    a.ground_dirt(0.25, 0.4)
    for s in (-1, 1):
        a.ucx_box((s * GATE_X, 0, 2.1), (2 * GATE_R, 2 * GATE_R, 4.2))
        a.ucx_box((s * 2.95, 0.72, 2.0), (1.6, 0.4, 4.1))
    a.ucx_box((0, 0, 4.4), (7.1, 0.6, 0.6))


def keep_leaf(s):
    def build(a):
        """One leaf of that gate: boards four inches thick with iron over every joint, 1.88 m wide. Its pivot is its hinge at the height of the threshold's foot, on the inner side, so that it turns
        inwards free of the jamb. In the gate it stands at x = -1.885 (A) or +1.885 (B), y = 0.83."""
        crisp(a, 45)
        X, Y = -s * HINGE[0], -HINGE[1]                                      # from the middle of the threshold to the hinge
        for k in range(4):
            x = X + s * (0.002 + 0.474 * (k + 0.5))
            timber(a, (x, Y + 0.76, 0.09), (x, Y + 0.76, 3.34), 0.472, 0.12, "KeepWood", ("leaf", k), up=(0, 1, 0), bevel=0.007, wear=0.004, bow=0.0, tone=0.40 + 0.09 * ((k * 3 + s) % 3))
        for z in (0.34, 1.02, 1.70, 2.38, 3.06):
            timber(a, (X + s * 0.004, Y + 0.693, z), (X + s * 1.88, Y + 0.693, z), 0.014, 0.115, "IronForged", ("strap", z), bevel=0.003, wear=0.001, bow=0.0, tone=0.45)
            timber(a, (X + s * 0.10, Y + 0.845, z), (X + s * 1.80, Y + 0.845, z), 0.05, 0.16, "KeepWood", ("ledge", z), bevel=0.006, wear=0.003, bow=0.0, tone=0.4)
            for k in range(4):
                for off in (-0.13, 0.13):
                    dome(a, (X + s * (0.002 + 0.474 * (k + 0.5)) + off, Y + 0.686, z), 0.034, ("stud", z, k, off))
        for x in (0.038, 1.875):
            timber(a, (X + s * x, Y + 0.690, 0.10), (X + s * x, Y + 0.690, 3.33), 0.070, 0.016, "IronForged", ("edge", x), up=(0, 1, 0), bevel=0.003, wear=0.001, bow=0.0, tone=0.42)
        t = np.linspace(0, FULL, 33)
        tube(a, np.stack([X + s * 0.26 + 0.075 * np.cos(t), 0 * t + Y + 0.668, 1.30 + 0.075 * np.sin(t)], -1), 0.0095, "IronForged", "pull", 8, caps=(False, False), tone=0.7)
        dome(a, (X + s * 0.26, Y + 0.686, 1.378), 0.045, "eye")
        a.ucx_box((X + s * 0.95, Y + 0.76, 1.8), (1.88, 0.14, 3.6))
    return build


def keep_hall(a):
    """What one sees through that gate when it stands open: the hall behind it, 4.6 m wide, 8.6 m deep, dark boards and posts, a low ceiling over the first half and none over the stairs, for which
    the room puts a KeepStair_A at y = 4.4. Pivot like that of the gate."""
    crisp(a, 45)
    W, near, middle, far, low, high = 2.30, 0.90, 4.50, 9.50, 3.50, 5.70
    for k, y in enumerate(np.arange(near, far, 0.30)):
        timber(a, (-W, y + 0.15, 0.0), (W, y + 0.15, 0.0), 0.297, 0.05, "KeepWood", ("floor", k), bevel=0.004, wear=0.0, bow=0.0, seg=1.2, tone=0.35 + 0.1 * ((k * 5) % 4) / 3)
    for s in (-1, 1):
        rows = int(high / 0.235)
        for k in range(rows):
            z = 0.03 + 0.235 * (k + 0.5)
            timber(a, (s * (W + 0.03), near - 0.05, z), (s * (W + 0.03), far, z), 0.05, 0.233, "KeepBoard", ("side", s, k), bevel=0.004, wear=0.0, bow=0.0, seg=1.2, tone=0.30 + 0.12 * ((k * 3 + s) % 4) / 3)
        for k, y in enumerate((2.5, 4.5, 6.5, 8.5)):
            timber(a, (s * (W - 0.08), y, 0.0), (s * (W - 0.08), y, high), 0.24, 0.24, "TraceWood", ("post", s, k), up=(0, 1, 0), bevel=0.012, wear=0.0, bow=0.0, seg=1.2, tone=0.45)
        timber(a, (s * (W - 0.03), near, 2.42), (s * (W - 0.03), far, 2.42), 0.10, 0.16, "TraceWood", ("rail", s), bevel=0.008, wear=0.0, bow=0.0, seg=1.2, tone=0.4)
    for k in range(int(high / 0.235)):
        timber(a, (-W, far, 0.03 + 0.235 * (k + 0.5)), (W, far, 0.03 + 0.235 * (k + 0.5)), 0.05, 0.233, "KeepBoard", ("rear", k), bevel=0.004, wear=0.0, bow=0.0, seg=1.2, tone=0.30 + 0.12 * ((k * 3) % 4) / 3)
    for top, y0, y1 in ((low, near - 0.05, middle), (high, middle, far)):
        for k, y in enumerate(np.arange(y0, y1 - 0.05, 0.45)):
            timber(a, (-W, y + 0.225, top + 0.02), (W, y + 0.225, top + 0.02), 0.448, 0.04, "KeepBoard", ("lid", top, k), bevel=0.003, wear=0.0, bow=0.0, seg=1.2, tone=0.25)
        for k, y in enumerate(np.arange(y0 + 0.9, y1, 1.0)):
            timber(a, (-W, y, top - 0.10), (W, y, top - 0.10), 0.20, 0.22, "TraceWood", ("beam", top, k), bevel=0.012, wear=0.002, bow=0.0, seg=0.8, tone=0.42)
    for k in range(9):                                                       # between the low ceiling and the high one
        timber(a, (-W, middle, low + 0.12 + 0.235 * k), (W, middle, low + 0.12 + 0.235 * k), 0.05, 0.233, "KeepBoard", ("step", k), bevel=0.004, wear=0.0, bow=0.0, seg=1.2, tone=0.3)


def shelf(a):
    """The shelf of the keep, but nothing lies on it any more: the registers were carried up the hill. The boards kept the bend, and paler places where the piles had stood."""
    crisp(a, 34)
    _shelf_frame(a)
    g = rng(a.name, "bare")
    for n, z in enumerate(LEVELS):
        for s in (-1, 1):
            for bay in (0, 1):
                for k in range(4):
                    if g.random() < 0.25:
                        continue
                    x, y = -SHELF_L / 2 + 0.160 + bay * (SHELF_L / 2 - 0.027) + 0.2165 * k, s * 0.136 + g.normal(0, 0.008)
                    w, d, turn = 0.092 * g.uniform(0.9, 1.05), 0.118 * g.uniform(0.9, 1.05), g.normal(0, 0.05)
                    U, V = np.meshgrid((-w, w), (-d, d), indexing="ij")
                    ribbon(a, np.stack([x + U * math.cos(turn) - V * math.sin(turn), y + U * math.sin(turn) + V * math.cos(turn), 0 * U + z + 0.0122], -1), "KeepBoard", tone=0.9)
    a.ground_dirt(0.14, 0.4)
    a.ucx_box((0, 0, SHELF_H / 2), (SHELF_L, SHELF_D, SHELF_H))


def dome(a, centre, r, key):
    """The head of a big nail, towards -Y."""
    t, q = np.linspace(0, FULL, 13), np.linspace(0, math.pi / 2 - 0.03, 4)
    T, Q = np.meshgrid(t, q, indexing="ij")
    P = np.stack([centre[0] + r * np.cos(Q) * np.cos(T), centre[1] - 0.6 * r * np.sin(Q), centre[2] + r * np.cos(Q) * np.sin(T)], -1)
    ribbon(a, P, "IronForged", tone=0.6)


KIT = {
    "SM_RoomTraceDesk_A": (desk, "centre on the floor, one reads the writing from -Y; the name of the village at its right end"),
    "SM_RoomTracePost_A": (post, "middle of the post on the floor, writing towards -Y; the window goes on along +X as far as 1.9 m, the next post stands at 2 m"),
    "SM_RoomTraceFeet_A": (feet, "between the feet on the floor, toes to +Y; nothing solid"),
    "SM_RoomTraceShelf_A": (shelf, "centre on the floor, 1.9 m along X; empty, readable from both sides"),
    "SM_RoomTraceDoor_A": (crack(0.27, -0.12), "middle of the sill, front to -Y, 1.76 m wide; open by 0.27 m about x = -0.12, wide enough for a head and a shoulder"),
    "SM_RoomTraceDoor_B": (crack(0.15, 0.14), "as Door_A; open by a hand's breadth about x = 0.14"),
    "SM_RoomTraceLantern_A": (rabbit_lantern, "the hook it hangs from; the rabbit to -Y; 0.55 m high"),
    "SM_RoomTraceKeepGate_A": (keep_gate, "middle of the threshold on the ground, outside to -Y; 7.4 m wide, the walls go on at 3.7 m on both sides; the leaves are KeepLeaf_A and _B"),
    "SM_RoomTraceKeepLeaf_A": (keep_leaf(-1), "its hinge at the foot, outside to -Y, the leaf to +X; in the gate at (-1.885, 0.83)"),
    "SM_RoomTraceKeepLeaf_B": (keep_leaf(1), "its hinge at the foot, outside to -Y, the leaf to -X; in the gate at (1.885, 0.83)"),
    "SM_RoomTraceKeepHall_A": (keep_hall, "as KeepGate_A: the hall behind it, seen from outside only; nothing solid"),
}
