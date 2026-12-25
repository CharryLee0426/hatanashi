"""Kosode for everybody: cut from a flat pattern, put on with the arms out, then draped while the arms come down.

The folds therefore come from the cut and from gravity. Pattern coordinates stay with the mesh, so the weave runs along the
cloth as it would on the loom, and seams, stitches and patches sit where a tailor would put them.
Pattern: x across the body and along the sleeves, d down from the shoulder fold, front and back layer.
"""
import dataclasses
import math

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

from hata_mesh import TILES, blades, catmull, fbm, layout, noise, rng, slab, smoothstep, unit


@dataclasses.dataclass
class Cut:
    """Measures in metres for a body of the player's size; others are dressed in his proportions and scaled afterwards."""
    step: float = 0.0108                # edge length of the simulated cloth
    half: float = 0.316                 # half width of the body panel
    cuff: float = 0.570                 # end of the sleeve
    sleeve: float = 0.275               # depth of the sleeve at the body
    wrist: float = 0.170                # and at the cuff
    length: float = 0.845               # shoulder to hem
    neck: float = 0.072
    v_depth: float = 0.245              # front opening
    belt: float = 0.945
    mat: str = "LinenIndigo"
    band: str = "CordIndigo"
    shirt: str = "HempPale"             # what shows inside the collar; empty for bare skin
    thread: str = "HempPale"
    fine: bool = True                   # subdivide once more and sew every seam
    worn: float = 1.0                   # creases, fading, dirt
    patches: tuple = ()                 # (corners in pattern coordinates, material, tone)
    gather: float = 0.075               # length over which a sleeve narrows into an arm guard
    under: float = 0.0                  # what is lower than this disappears in trousers that are pulled on over it: no seams are sewn there
    smooth: tuple = ()                  # (low, high): between these heights the cloth to spare lies smooth at both sides, from the armpit to the sash
    fray: int = 0                       # loose threads along the hem and the cuffs
    edge: str = ""                      # another material for the last centimetres of the sleeves
    edge_width: float = 0.030
    bag: tuple = ()                     # (0.05, 0.08): from here inside the side seam to here outside it the cloth passes from the trunk to the arm (chapter 3).
                                        # Empty: every point goes with the nearest skin, and that of the corner below the sleeve is the hip
    mouth: float = 0.0                  # depth of the opening for the hand; below it the end of the sleeve is sewn shut and hangs as a bag. 0: it is open all the way down
    folds: float = 0.0                  # metres: how deep the folds are in which wide cloth hangs, on the sleeves from the arm down and on the chest from the shoulder to the sash
    turned: float = 0.0                 # width of the hem that is turned up at the mouth of the sleeves; it stands off and throws a shadow
    down: tuple = ()                    # which way a sleeve hangs from the left forearm while he stands as he mostly does, in the space of the A-pose; empty: as in the A-pose
    parted: bool = False                # `fine` and yet told apart into trunk and sleeve: for whoever raises his arms with a sash over the robe


RAISE, FRAMES = 44.0, 72            # the arms start this many degrees higher and are down after 60 % of the frames


def coords(me):
    V = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", V)
    return V.reshape(-1, 3)


def tree_of(me):
    return BVHTree.FromPolygons([v.co for v in me.vertices], [tuple(p.vertices) for p in me.polygons])


def nearest(tree, P):
    hits = [tree.find_nearest(Vector(p)) for p in P]
    return np.array([h[0] for h in hits]), np.array([h[1] for h in hits])


def push_out(tree, P, gap):
    Q, N = nearest(tree, P)
    return P + N * np.maximum(0, gap - ((P - Q) * N).sum(1))[:, None]


def opening(cut, d):
    """Half width of the front opening at depth d."""
    return np.where(d < cut.v_depth, cut.neck * np.clip(1 - d / cut.v_depth, 0, 1) ** 0.75, 0.0)


class Pattern:
    def __init__(self, cut):
        self.cut = cut
        STEP, HALF, CUFF, SLEEVE, WRIST, LENGTH, NECK = cut.step, cut.half, cut.cuff, cut.sleeve, cut.wrist, cut.length, cut.neck
        ns, nb = round((CUFF - HALF) / STEP), round(2 * HALF / STEP)
        self.x = np.concatenate([np.linspace(-CUFF, -HALF, ns + 1)[:-1], np.linspace(-HALF, HALF, nb + 1), np.linspace(HALF, CUFF, ns + 1)[1:]])
        self.upper = round(SLEEVE / STEP)
        lower = round((LENGTH - SLEEVE) / STEP)
        self.rows = self.upper + lower + 1
        n, left, right = len(self.x), ns, ns + nb
        depth = np.where(np.abs(self.x) > HALF, np.interp(np.abs(self.x), [HALF, CUFF], [SLEEVE, WRIST]), SLEEVE)
        r = np.arange(self.rows)
        self.d = np.where(r[None] <= self.upper, depth[:, None] * np.minimum(r, self.upper) / self.upper, SLEEVE + (r[None] - self.upper) * STEP)
        ids, keys = {}, []
        self.shut = shut = self.upper + 1 if not cut.mouth else math.ceil(self.upper * cut.mouth / WRIST)      # from this row on both layers are one at the end of a sleeve

        def vertex(layer, i, k):
            if k == 0 or (k == self.upper and not left < i < right) or (k > self.upper and i in (left, right)) or (k >= shut and i in (0, n - 1)):
                layer = 0
            if (layer, i, k) not in ids:
                ids[layer, i, k] = len(keys)
                keys.append((layer, i, k))
            return ids[layer, i, k]

        self.faces, self.face_uv = [], []
        for layer in (0, 1):
            for i in range(n - 1):
                inside = left <= i < right
                for k in range(self.rows - 1 if inside else self.upper):
                    cx, cd = (self.x[i] + self.x[i + 1]) / 2, (self.d[i, k] + self.d[i + 1, k + 1]) / 2
                    if inside and abs(cx) < (opening(cut, cd) if layer == 0 else (NECK if cd < 0.018 else 0)):
                        continue
                    corners = [(i, k), (i, k + 1), (i + 1, k + 1), (i + 1, k)]
                    corners = corners if layer == 0 else corners[::-1]
                    self.faces.append(tuple(vertex(layer, a, b) for a, b in corners))
                    self.face_uv += [(self.x[a], -self.d[a, b] if layer == 0 else self.d[a, b]) for a, b in corners]
        K = np.array(keys)
        self.layer, self.col, self.row = K.T
        self.px, self.pd = self.x[self.col], self.d[self.col, self.row]

    def mesh(self, P):
        me = bpy.data.meshes.new("kosode")
        me.from_pydata(P.tolist(), [], self.faces)
        for name, values in (("px", self.px), ("pd", self.pd * np.where(self.layer == 0, 1, -1))):
            me.attributes.new(name, "FLOAT", "POINT").data.foreach_set("value", values.astype(np.float32))
        me.uv_layers.new(name="UVMap").data.foreach_set("uv", np.array(self.face_uv, np.float32).ravel())
        me.update()
        return me

    def border(self):
        count = {}
        for f in self.faces:
            for a, b in zip(f, f[1:] + f[:1]):
                key = (min(a, b), max(a, b))
                count[key] = count.get(key, 0) + 1
        out = np.zeros(len(self.px), bool)
        for (a, b), c in count.items():
            if c == 1:
                out[[a, b]] = True
        return out


def start_shape(pat, V, joints_t):
    """Loosely around the body (vertices V) with the arms out."""
    HALF = pat.cut.half
    side = np.where(pat.px < 0, -1.0, 1.0)
    ax, layer = np.abs(pat.px), np.where((pat.row >= pat.shut) & np.isin(pat.col, (0, len(pat.x) - 1)), 0.0, np.where(pat.layer == 0, -1.0, 1.0))
    grid = np.linspace(0.07, HALF, 24)
    top = np.array([V[(np.abs(np.abs(V[:, 0]) - g) < 0.012) & (V[:, 2] < 1.45)][:, 2].max() for g in grid])
    P = np.zeros((len(ax), 3))
    t = np.clip(pat.row / pat.upper, 0, 1)
    for s, key in ((1.0, "l"), (-1.0, "r")):
        sh, el, ha = joints_t[key]
        arc = np.array([0, np.linalg.norm(el - sh), np.linalg.norm(el - sh) + np.linalg.norm(ha - el)]) + abs(sh[0])
        c = np.stack([np.interp(ax, arc, [p[k] for p in (sh, el, ha)]) for k in range(3)], -1)
        along = unit(np.where((ax < arc[1])[:, None], el - sh, ha - el))
        forward = unit(np.cross(along, [0, 0, 1])) * s
        forward = forward * np.where(forward[:, 1:2] > 0, -1, 1)
        R = (pat.d[pat.col, pat.upper] / math.pi)[:, None]
        phi = (math.pi * t)[:, None]
        sleeve = c + R * (np.cos(phi) * [0, 0, 1] - np.sin(phi) * forward * layer[:, None])
        shape = np.sin(np.minimum(1, 1.7 * t) * math.pi / 2)
        theta = math.pi / 2 * np.clip(ax / HALF, 0, 1)
        z = np.interp(ax, grid, top) + 0.014
        chest = np.stack([side * (ax * (1 - t) + 0.245 * np.sin(theta) * t), 0.002 + layer * 0.150 * np.cos(theta) ** 0.6 * shape, z - pat.pd], -1)
        w = smoothstep(0.17, HALF, ax)[:, None]
        w = np.where((pat.row > pat.upper)[:, None], 0.0, w)
        mine = np.where(ax > HALF + 1e-6, 1.0, w[:, 0])[:, None]
        P = np.where((side == s)[:, None], sleeve * mine + chest * (1 - mine), P)
    return P


def threads(pat):
    """Distance constraints: (a, b, rest length, softness). Softness 0 is a thread that does not give."""
    at = {}
    for v, key in enumerate(zip(pat.layer.tolist(), pat.col.tolist(), pat.row.tolist())):
        at[key] = v
    left, right = int(np.argmin(np.abs(pat.x + pat.cut.half))), int(np.argmin(np.abs(pat.x - pat.cut.half)))

    def vertex(layer, i, k):
        if k < 0:                       # over the shoulder fold into the other layer
            layer, k = 1 - layer, -k
        return at.get((layer, i, k), at.get((0, i, k)) if k == 0 or i in (left, right) or k == pat.upper and not left < i < right or pat.cut.mouth and i in (0, len(pat.x) - 1) else None)

    present = {frozenset(pair) for f in pat.faces for pair in ((f[0], f[2]), (f[1], f[3]), (f[0], f[1]), (f[1], f[2]), (f[2], f[3]), (f[3], f[0]))}
    out = {}
    for v, (layer, i, k) in enumerate(zip(pat.layer.tolist(), pat.col.tolist(), pat.row.tolist())):
        for lay in ((0, 1) if at.get((1 - layer, i, k)) is None else (layer,)):
            for di, dk, soft in ((1, 0, 0.0), (0, 1, 0.0), (1, 1, 3.0), (1, -1, 3.0), (2, 0, 45.0), (0, 2, 45.0)):
                w = vertex(lay, i + di, k + dk)
                if w is None or w == v or (abs(di) + abs(dk) < 3 and max(abs(di), abs(dk)) < 2 and k + dk >= 0 and frozenset((v, w)) not in present):
                    continue
                if max(di, dk) == 2:    # no spring across the opening
                    m = vertex(lay, i + di // 2, k + dk // 2)
                    if m is None or frozenset((v, m)) not in present or frozenset((m, w)) not in present:
                        continue
                if k + dk < 0:
                    continue
                out[min(v, w), max(v, w)] = (math.hypot(pat.px[v] - pat.px[w], pat.pd[v] - pat.pd[w]), soft)
        if k == 1 and layer == 0:       # the fold on the shoulder is soft, not a crease
            w = at.get((1, i, 1))
            if w is not None and (0, i, 0) in at:
                out[min(v, w), max(v, w)] = (2 * pat.pd[v], 12.0)
    E = np.array(list(out))
    rest, soft = np.array(list(out.values())).T
    return E, rest, soft


def colour_groups(E, count):
    """Split the threads into sets that share no vertex, so that each set can be solved at once."""
    used = [0] * count
    colour = np.empty(len(E), int)
    for n, (a, b) in enumerate(E.tolist()):
        free = ~(used[a] | used[b])
        bit = free & -free
        used[a] |= bit
        used[b] |= bit
        colour[n] = bit.bit_length() - 1
    return [np.nonzero(colour == c)[0] for c in range(colour.max() + 1)]


def solve(pat, P, pinned, body_at, frames, seconds=2.4, steps=16, gap=0.0065):
    """Position-based cloth: small steps, one pass per step (Macklin et al. 2019). `body_at(share)` gives the collider."""
    E, rest, soft = threads(pat)
    rest = rest * (1 + 0.012 * noise(np.stack([pat.px[E[:, 0]], pat.pd[E[:, 0]], pat.layer[E[:, 0]] * 1.0], -1), 7.0, 4))
    free = np.where(pinned, 0.0, 1.0)
    groups = []
    for g in colour_groups(E, len(P)):
        a, b = E[g].T
        groups.append((a, b, rest[g], free[a, None], free[b, None], np.maximum(free[a] + free[b] + soft[g] * 2.0, 1e-9)[:, None]))
    dt = seconds / (frames * steps)
    velocity = np.zeros_like(P)
    pattern = np.stack([pat.px, pat.pd * np.where(pat.layer == 0, 1, -1)], -1)
    fall = np.tile([0.0, 0.0, -1.0], (len(P), 1))
    if pat.cut.down:
        side = np.where(pat.px < 0, -1.0, 1.0)[:, None] * [1.0, 0, 0] + [0, 1.0, 1.0]
        fall = unit(fall + (unit(np.array(pat.cut.down)) * side - fall) * smoothstep(pat.cut.half - 0.06, pat.cut.half + 0.08, np.abs(pat.px))[:, None])
    for f in range(frames):
        tree = body_at(f / (frames - 1))
        calm = 0.995 if f < frames * 0.75 else 0.97
        pairs = touching(P, pattern) if f % 2 == 0 else pairs
        for k in range(steps):
            before = P.copy()
            velocity = velocity * calm + fall * (9.81 * dt)
            P = P + velocity * dt * free[:, None]
            for a, b, r, wa, wb, total in groups:
                d = P[a] - P[b]
                length = np.sqrt((d * d).sum(1))[:, None]
                d *= (length - r[:, None]) / (np.maximum(length, 1e-9) * total)
                P[a] -= wa * d
                P[b] += wb * d
            if len(pairs):              # layers of cloth keep 5 mm apart
                a, b = pairs.T
                d = P[a] - P[b]
                length = np.maximum(np.sqrt((d * d).sum(1)), 1e-6)[:, None]
                d *= np.maximum(0, 0.006 - length) / length * 0.25
                np.add.at(P, a, d * free[a, None])
                np.add.at(P, b, -d * free[b, None])
            if k % 2 == 1:
                Q, N = nearest(tree, P)
                depth = ((P - Q) * N).sum(1)
                hit = np.maximum(0, gap - depth) * free
                P = P + N * hit[:, None]
                slide = P - before
                slide -= N * (slide * N).sum(1)[:, None]
                P = P - slide * (0.35 * (hit > 0))[:, None]
            velocity = (P - before) / dt
            speed = np.linalg.norm(velocity, axis=1)[:, None]
            velocity *= np.minimum(1, 2.5 / np.maximum(speed, 1e-9))
    return P


def touching(P, pattern, reach=0.011, apart=0.035):
    """Vertex pairs that are close in space but far apart on the cloth."""
    cell = np.floor(P / reach).astype(np.int64)
    order = {}
    for v, c in enumerate(map(tuple, cell)):
        order.setdefault(c, []).append(v)
    pairs = []
    for (x, y, z), mine in order.items():
        for dx, dy, dz in ((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1), (1, 1, 0), (1, 0, 1), (0, 1, 1), (1, -1, 0), (1, 0, -1), (0, 1, -1), (1, 1, 1), (1, 1, -1), (1, -1, 1), (1, -1, -1)):
            other = order.get((x + dx, y + dy, z + dz))
            if other:
                pairs += [(a, b) for a in mine for b in other if a < b or (dx, dy, dz) != (0, 0, 0)]
    if not pairs:
        return np.empty((0, 2), int)
    E = np.array(pairs)
    return E[np.linalg.norm(pattern[E[:, 0]] - pattern[E[:, 1]], axis=1) > apart]


def drape(body, trousers, joints, cut):
    """Put the garment on with the arms out and let it fall while they come down. Returns (draped mesh, pattern)."""
    pat = Pattern(cut)
    STEP, HALF, V_DEPTH, NECK, belt = cut.step, cut.half, cut.v_depth, cut.neck, cut.belt
    base = coords(body.data)
    arms = {}
    names = {g.index: g.name for g in body.vertex_groups}
    for side, s in (("l", 1), ("r", -1)):
        chain = {i for i, n in names.items() if n.endswith("_" + side) and n.startswith(("upperarm", "lowerarm", "hand", "index", "middle", "ring", "pinky", "thumb"))}
        arms[side] = (s, np.array([sum(g.weight for g in v.groups if g.group in chain) for v in body.data.vertices]))
    leg_V = coords(trousers)
    faces = [tuple(p.vertices) for p in body.data.polygons]
    faces += [tuple(len(base) + i for i in p.vertices) for p in trousers.polygons]

    def posed(share):
        """Body with the arms raised; share runs from 0 (out) to 1 (as modelled)."""
        t = min(1.0, share / 0.6)
        angle = math.radians(RAISE) * (1 - t * t * (3 - 2 * t))
        V, spin = base.copy(), {}
        for side, (s, w) in arms.items():
            R = np.array(Matrix.Rotation(-s * angle, 3, "Y"))
            sh = joints[f"{side}-shoulder"]
            V += w[:, None] * ((base - sh) @ R.T + sh - base)
            spin[side] = R
        return V, spin

    def body_at(share):
        return BVHTree.FromPolygons(np.concatenate([posed(share)[0], leg_V]).tolist(), faces)

    body_t, spin = posed(0.0)
    joints_t = {side: [joints[f"{side}-shoulder"], *(joints[f"{side}-shoulder"] + spin[side] @ (joints[f"{side}-{k}"] - joints[f"{side}-shoulder"]) for k in ("elbow", "hand"))] for side in "lr"}
    tree = body_at(0.0)
    P = start_shape(pat, body_t, joints_t)
    edge = pat.border() & (pat.pd < V_DEPTH + 0.02) & (np.abs(pat.px) < NECK + 0.02)
    # The neck edge lies on the body all the way round: beside the neck, down the breast bone and across the nape.
    d, sx = pat.pd[edge], np.sign(pat.px[edge])
    front = pat.layer[edge] == 0
    reach = np.clip(d / V_DEPTH, 0, 1)
    aim = np.stack([np.where(front, sx * (NECK + 0.004) * np.clip(1 - reach, 0, 1) ** 0.75, pat.px[edge]), np.where(front, -0.010 - 0.15 * reach ** 0.8, 0.075), np.where(front, 1.412 - 0.215 * reach, 1.415)], -1)
    Q, N = nearest(tree, aim)
    P[edge] = Q + N * 0.009
    # The belt gathers the loose width.
    centre = np.abs(pat.px) < 0.2
    row_z = np.array([P[(pat.row == k) & centre][:, 2].mean() for k in range(pat.rows)])
    middle = int(np.argmin(np.abs(row_z - belt - 0.018)) + round(0.032 / STEP))        # some extra length blouses over the belt
    near = np.abs(pat.row - middle)
    level = (np.exp(-(near * STEP / 0.054) ** 2) * (np.abs(pat.px) <= HALF + 1e-6) * (pat.row > pat.upper))[:, None]
    ring = np.stack([P[:, 0], P[:, 1], np.where(near * STEP < 0.13, belt - (pat.row - middle) * STEP * 0.8, P[:, 2])], -1)
    Q, N = nearest(tree, ring)
    P = P * (1 - level) + (Q + N * 0.011) * level
    waist = (near <= 1) & (np.abs(pat.px) <= HALF + 1e-6)
    P = np.where((edge | waist)[:, None], P, push_out(tree, P, 0.008))
    P = solve(pat, P, edge | waist, body_at, FRAMES)
    return pat.mesh(P), pat


def subdivide(me):
    obj = bpy.data.objects.new("fine", me)
    bpy.context.scene.collection.objects.link(obj)
    sub = obj.modifiers.new("s", "SUBSURF")
    sub.levels, sub.uv_smooth, sub.boundary_smooth = 1, "NONE", "PRESERVE_CORNERS"
    out = bpy.data.meshes.new_from_object(obj.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(obj)
    return out


def attribute(me, name):
    values = np.empty(len(me.vertices), np.float32)
    me.attributes[name].data.foreach_get("value", values)
    return values.astype(float)


def normals(me):
    N = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("normal", N)
    return N.reshape(-1, 3)


def hanging(cut, x, d):
    """-1 in a fold, 1 on its ridge, and how much of it there is: folds hang from the arm, wide at the bottom, and on the chest from the shoulder into the sash."""
    ax, ad, s = np.abs(x), np.abs(d), np.where(x < 0, -1.0, 1.0)
    across = np.where(ax > cut.half, ax - 0.30 * (ad - 0.10), ax * 0.92 + 0.10 * ad)
    line = noise(np.stack([across * 15.0 + 0.6 * noise(np.stack([across * 5, ad * 4, s], -1), 1.0, 51), ad * 2.6, 3 * s + np.sign(d)], -1), 1.0, 52)
    sleeve = smoothstep(cut.half - 0.05, cut.half + 0.05, ax) * smoothstep(0.05, 0.16, ad)
    trunk = 0.6 * smoothstep(cut.half - 0.01, cut.half - 0.07, ax) * smoothstep(0.06, 0.18, ad) * smoothstep(0.035, 0.09, ax)
    return np.clip(2.6 * line, -1, 1), sleeve + trunk


def finish(me, tree, cut):
    """Seams that pull the cloth together, and the small crumples of old linen."""
    HALF = cut.half
    V, N, x, d = coords(me), normals(me), attribute(me, "px"), attribute(me, "pd")
    flat = np.stack([x, d, 0 * x], -1)
    worn = cut.worn * smoothstep(-0.25, 0.35, fbm(flat, 4.0, 3, 12))
    crease = lambda f, seed: np.maximum(0, 1 - np.abs(noise(flat + 0.01 * noise(flat, 30, seed)[:, None], f, seed)) * 3.2) ** 2     # sharp lines where linen was folded and slept in
    bump = 0.0008 * noise(flat, 46, 2) + 0.0006 * noise(flat * [1.0, 0.45, 1], 95, 3) + worn * (0.0034 * crease(13.0, 31) + 0.0019 * crease(27.0, 32))
    # Pull folds run from the neck towards the armpit on both sides, where the collar and the arm hold the cloth.
    s = np.where(x < 0, -1.0, 1.0)
    slant = np.stack([(np.abs(x) * 0.62 - np.abs(d) * 0.78) * 30, (np.abs(x) * 0.78 + np.abs(d) * 0.62) * 5.0, s * 2 + np.sign(d)], -1)
    yoke = smoothstep(0.03, 0.10, np.abs(d)) * smoothstep(0.42, 0.25, np.abs(d)) * smoothstep(0.05, 0.12, np.abs(x)) * smoothstep(0.42, 0.30, np.abs(x))
    bump = bump + yoke * 0.0120 * np.maximum(0, noise(slant + 0.4 * noise(flat, 9.0, 40)[:, None], 1.0, 41) + 0.10)
    for line, along in ((np.abs(np.abs(x) - HALF), d), (np.where(d < 0, np.abs(x), 1.0), d)):        # sleeve and side seams, centre back
        near = np.exp(-(line / 0.0045) ** 2)
        wide = np.exp(-(line / 0.020) ** 2)
        gather = noise(np.stack([along * 95, line * 12, np.sign(x) * 3], -1), 1.0, 7)
        bump = bump - 0.0024 * near + 0.0017 * wide * gather
    if cut.folds:
        line, share = hanging(cut, x, d)
        bump = bump + cut.folds * share * (line + 0.35)
    V = push_out(tree, V + N * bump[:, None], 0.0035)
    me.vertices.foreach_set("co", V.ravel())
    me.update()
    me.shade_smooth()
    return me


class OnCloth:
    """Finds the point of the draped cloth that belongs to a pattern coordinate (d > 0 front, d < 0 back)."""

    def __init__(self, me):
        x, d = attribute(me, "px"), attribute(me, "pd")
        self.V, self.N = coords(me), normals(me)
        F = [tuple(p.vertices) for p in me.polygons]
        sign = [1 if np.mean(d[list(f)]) > 0 else -1 for f in F]
        flat = np.stack([x, d, 0 * x], -1)
        # Vertices on shared edges carry the front value; mirror them for the faces of the back layer.
        P, self.index, T = [], [], []
        for f, s in zip(F, sign):
            base = len(P)
            P += [(flat[v, 0], s * abs(flat[v, 1]), 0.0) for v in f]
            self.index += list(f)
            T += [(base, base + 1, base + 2), (base, base + 2, base + 3)] if len(f) == 4 else [(base, base + 1, base + 2)]
        self.P, self.T, self.index = np.array(P), T, np.array(self.index)
        self.tree = BVHTree.FromPolygons(P, T)

    def at(self, xd):
        """Positions and normals; points outside the cloth give NaN."""
        out = np.full((len(xd), 3), np.nan)
        nor = np.full((len(xd), 3), np.nan)
        for i, (x, d) in enumerate(xd):
            _, _, k, _ = self.tree.find_nearest(Vector((x, d, 0.0)), 0.0015)
            if k is None:
                continue
            a, b, c = self.P[list(self.T[k])]
            m = np.array([[b[0] - a[0], c[0] - a[0]], [b[1] - a[1], c[1] - a[1]]])
            if abs(np.linalg.det(m)) < 1e-12:
                continue
            u, v = np.linalg.solve(m, np.array([x, d]) - a[:2])
            ids = self.index[list(self.T[k])]
            w = np.array([1 - u - v, u, v])
            out[i], nor[i] = w @ self.V[ids], w @ self.N[ids]
        return out, unit(nor)


def stitches(asset, place, lines, mat="HempPale", length=0.0052, pitch=0.0090, width=0.0011, tone=0.45, key="s", lift=0.0, above=0.0):
    """Running stitches along pattern polylines: small raised threads. None that would lie lower than `above`."""
    r = rng("stitch", key)
    A, B = [], []
    for line in lines:
        line = np.asarray(line, float)
        run = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(line, axis=0).T))])
        n = max(1, int(run[-1] / pitch))
        s = np.arange(n) * pitch + r.uniform(0, pitch) + r.normal(0, 0.0005, n)
        off = r.normal(0, 0.0005, (n, 2))
        for out, extra in ((A, 0.0), (B, length)):
            t = np.clip(s + extra * r.uniform(0.8, 1.15, n), 0, run[-1])
            out.append(np.stack([np.interp(t, run, line[:, k]) for k in (0, 1)], -1) + off)
    A, B = np.concatenate(A), np.concatenate(B)
    (a, na), (b, nb) = place.at(A), place.at(B)
    good = np.isfinite(a).all(1) & np.isfinite(b).all(1) & (np.linalg.norm(a - b, axis=1) < 2.2 * length)
    good[good] = np.minimum(a[good, 2], b[good, 2]) >= above
    a, b, n = a[good], b[good], unit(na[good] + nb[good])
    side = unit(np.cross(b - a, n)) * width / 2
    mid = (a + b) / 2 + n * (0.0011 + lift)
    a, b = a + n * (0.0002 + lift), b + n * (0.0002 + lift)
    V = np.stack([a - side * .6, a + side * .6, mid - side, mid + side, b - side * .6, b + side * .6], 1).reshape(-1, 3)
    o = np.arange(len(a))[:, None] * 6
    F = np.concatenate([o + [0, 2, 3, 1], o + [2, 4, 5, 3]])
    uv = np.tile([[0, 0], [0, .01], [.004, .01], [.004, 0]], (len(F), 1))
    asset.add(V, F, uv, mat, tone=tone + np.repeat(r.uniform(-.2, .2, len(a)), 6), dirt=0.25)


def patch(asset, place, corners, mat, tone, key, lift=0.0024, fine=True, thread="HempPale"):
    """A mend: a piece of other cloth with a turned edge, held by running stitches."""
    corners = np.array(corners, float)
    n = 26 if fine else 11
    first = len(asset.V)
    if not fine:
        lift = 0.0042           # the cloth below is coarse, and thinned out later
    u, v = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, n), indexing="ij")
    XD = (corners[0] * ((1 - u) * (1 - v))[..., None] + corners[1] * (u * (1 - v))[..., None] + corners[2] * (u * v)[..., None] + corners[3] * ((1 - u) * v)[..., None])
    XD = XD + 0.0022 * np.stack([noise(np.stack([u * 5, v * 5, 0 * u + k], -1), 1.0, 11 + k) for k in (0, 1)], -1)
    P, N = place.at(XD.reshape(-1, 2))
    ok = np.isfinite(P).all(1).all()
    if not ok:
        raise ValueError(f"patch {key} leaves the cloth")
    rim = np.minimum(np.minimum(u, 1 - u), np.minimum(v, 1 - v)).ravel()
    pucker = 0.0007 * noise(XD.reshape(-1, 2)[:, [0, 1, 0]] * [90, 90, 0], 1.0, 5)
    P = P + N * (lift * np.minimum(1, rim * 60 + 0.0) + pucker * (rim > 0) + 0.0002)[:, None]
    i, j = np.meshgrid(np.arange(n - 1), np.arange(n - 1), indexing="ij")
    F = np.stack([i * n + j, (i + 1) * n + j, (i + 1) * n + j + 1, i * n + j + 1], -1).reshape(-1, 4)
    a = P[F[:, 1]] - P[F[:, 0]]
    if (np.cross(a, P[F[:, 2]] - P[F[:, 0]]) * N[F[:, 0]]).sum() < 0:
        F = F[:, ::-1]
    uv = XD.reshape(-1, 2)[F.reshape(-1)] / TILES[layout(mat)]
    asset.add(P, F, uv, mat, tone=tone, dirt=np.clip(0.25 + 0.5 * fbm(P, 9.0, 3, 6), 0, 0.7))
    inset = corners + (corners.mean(0) - corners) * 0.07
    for k in range(4):
        stitches(asset, place, [np.linspace(inset[k], inset[(k + 1) % 4], 12)], mat=thread, key=(key, k), lift=lift)
    asset.sewn.update({k: lift for k in range(first, len(asset.V))})
    if not fine:
        return
    lines = [[inset[0] + (inset[1] - inset[0]) * f, inset[3] + (inset[2] - inset[3]) * f] for f in np.linspace(0.14, 0.86, 6)]
    stitches(asset, place, [np.linspace(a, b, 14) for a, b in lines], mat=thread, key=(key, "fill"), lift=lift)


def fill_dents(me, low, high, rounds=14):
    """A robe spans the hollow between the thighs; the solver lets it fall in. Dents come out, folds that stand out stay."""
    V = coords(me)
    e = np.empty(len(me.edges) * 2, np.int32)
    me.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    count = np.maximum(np.bincount(e.ravel(), minlength=len(V)), 1)
    z = V[:, 2]
    share = smoothstep(low, low + 0.06, z) * smoothstep(high, high - 0.02, z) * (np.abs(V[:, 0]) < 0.24)
    centre = np.array([0, -0.02])
    way = unit(V[:, :2] - centre)
    before = V.copy()
    for _ in range(rounds):
        r = ((V[:, :2] - centre) * way).sum(1)
        total = np.zeros(len(V))
        np.add.at(total, e[:, 0], r[e[:, 1]])
        np.add.at(total, e[:, 1], r[e[:, 0]])
        V[:, :2] += way * (np.maximum(total / count - r, 0) * share)[:, None]
    # Cloth from the bottom of a dent is crowded: spread it out, or it lies in tiny pleats.
    crowded = smoothstep(0.0015, 0.006, np.linalg.norm(V - before, axis=1))
    for _ in range(rounds):
        total = np.zeros_like(V)
        np.add.at(total, e[:, 0], V[e[:, 1]])
        np.add.at(total, e[:, 1], V[e[:, 0]])
        V += (total / count[:, None] - V) * (0.6 * np.minimum(1, crowded))[:, None]
        spread = np.zeros(len(V))
        np.maximum.at(spread, e[:, 0], crowded[e[:, 1]])
        np.maximum.at(spread, e[:, 1], crowded[e[:, 0]])
        crowded = np.maximum(crowded, 0.7 * spread)
    me.vertices.foreach_set("co", V.astype(np.float32).ravel())
    me.update()


def iron_sides(me, cut, rounds=24):
    """A robe is wider than the man, and the sash gathers the rest at his sides into folds as deep as a hand. Behind the arm of somebody who holds
    his hands in front of him they stand open like a tear. So between the armpit and the sash they are laid flat."""
    V, ax, ad = coords(me), np.abs(attribute(me, "px")), np.abs(attribute(me, "pd"))
    e = np.empty(len(me.edges) * 2, np.int32)
    me.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    trunk = (ax <= cut.half + 1e-4) & (ad > 0.45 * cut.sleeve)
    e = e[trunk[e].all(1)]
    count = np.maximum(np.bincount(e.ravel(), minlength=len(V)), 1)
    low, high = cut.smooth
    share = trunk * smoothstep(low, low + 0.03, V[:, 2]) * smoothstep(high, high - 0.06, V[:, 2]) * smoothstep(0.30 * cut.half, 0.62 * cut.half, ax)
    centre = np.array([0, -0.01])
    for k in range(2 * rounds):
        if k < rounds:                                      # dents come out ...
            way = unit(V[:, :2] - centre)
            r = np.linalg.norm(V[:, :2] - centre, axis=1)
            total = np.zeros(len(V))
            np.add.at(total, e[:, 0], r[e[:, 1]])
            np.add.at(total, e[:, 1], r[e[:, 0]])
            V[:, :2] += way * (np.maximum(total / count - r, 0) * share)[:, None]
        total = np.zeros_like(V)                            # ... and what is crowded spreads
        np.add.at(total, e[:, 0], V[e[:, 1]])
        np.add.at(total, e[:, 1], V[e[:, 0]])
        V += (total / count[:, None] - V) * (0.55 * share)[:, None]
    me.vertices.foreach_set("co", V.astype(np.float32).ravel())
    me.update()


def turn_up(asset, V, N, faces, uv, near, tone, dirt, cut):
    """The hem at the mouth of the sleeves: the same cloth once more, a straw's breadth above the sleeve, and closed towards it along both edges."""
    out = [f for f in range(len(faces)) if near[list(faces[f])].min() < cut.turned + 0.4 * cut.step]
    start = np.concatenate([[0], np.cumsum([len(f) for f in faces])])
    used, index = np.unique(np.concatenate([faces[f] for f in out]), return_inverse=True)
    corners = np.split(index, np.cumsum([len(faces[f]) for f in out])[:-1])
    high = V[used] + N[used] * 0.0032
    asset.add(high, [tuple(c) for c in corners], np.concatenate([uv[start[f]:start[f + 1]] for f in out]), cut.mat, tone=np.clip(tone[used] + 0.10, 0, 1), dirt=dirt[used])
    count = {}
    for c in corners:
        for a, b in zip(c, np.roll(c, -1)):
            count.setdefault(frozenset((a, b)), []).append((a, b))
    rim = np.array([one[0] for one in count.values() if len(one) == 1])
    a, b = rim.T
    P = np.stack([high[b], high[a], V[used][a] - N[used][a] * 0.001, V[used][b] - N[used][b] * 0.001], 1)
    asset.add(P.reshape(-1, 3), np.arange(4 * len(P)).reshape(-1, 4), np.tile([[0, 0], [.05, 0], [.05, .015], [0, .015]], (len(P), 1)), cut.mat, tone=np.tile([0.55, 0.55, 0.05, 0.05], len(P)))


def make(asset, body, trousers, joints, under_tree, cut):
    """Adds the kosode to `asset` and returns the draped mesh for the collar and the belt."""
    HALF, CUFF, SLEEVE, WRIST, LENGTH = cut.half, cut.cuff, cut.sleeve, cut.wrist, cut.length
    coarse, _ = drape(body, trousers, joints, cut)
    me = finish(subdivide(coarse) if cut.fine else coarse, under_tree, cut)
    if LENGTH > 1.0:
        fill_dents(me, 0.70, 0.94)
    if cut.smooth:
        iron_sides(me, cut)
    V, N, x, d = coords(me), normals(me), attribute(me, "px"), attribute(me, "pd")
    faces = [tuple(p.vertices) for p in me.polygons]
    uv = np.empty(len(me.loops) * 2, np.float32)
    me.uv_layers["UVMap"].data.foreach_get("uv", uv)
    flat = np.stack([x, d, 0 * x], -1)
    ax, ad = np.abs(x), np.abs(d)
    # Dirt gathers at the hem, the cuffs, the elbows and where sweat dries under the arms.
    elbow = np.exp(-((ax - 0.42) / 0.05) ** 2) * (d < 0)
    # A wide sleeve that goes forward pulls the few points there over half the trunk, and a stain with them.
    sweat = np.exp(-((ax - HALF) / 0.05) ** 2 - ((ad - SLEEVE) / 0.06) ** 2)
    dirt = np.clip(cut.worn * (0.55 * smoothstep(LENGTH - 0.30, LENGTH, ad) + 0.30 * smoothstep(CUFF - 0.10, CUFF, ax) + 0.32 * elbow + (0.34 if cut.fine or not cut.bag else 0.08) * sweat + 0.42 * fbm(flat, 5.0, 4, 3)) + 0.04, 0, 0.85)
    # The dye fades where the cloth rubs: ridges of folds, shoulders, seams.
    e = np.empty(len(me.edges) * 2, np.int32)
    me.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    mean = np.zeros_like(V)
    np.add.at(mean, e[:, 0], V[e[:, 1]])
    np.add.at(mean, e[:, 1], V[e[:, 0]])
    mean /= np.maximum(np.bincount(e.ravel(), minlength=len(V)), 1)[:, None]
    ridge = ((V - mean) * N).sum(1)
    for _ in range(2):
        total = np.zeros(len(V))
        np.add.at(total, e[:, 0], ridge[e[:, 1]])
        np.add.at(total, e[:, 1], ridge[e[:, 0]])
        ridge = 0.5 * ridge + 0.5 * total / np.maximum(np.bincount(e.ravel(), minlength=len(V)), 1)
    seam = np.exp(-((ax - HALF) / 0.006) ** 2)
    edge = np.maximum(np.exp(-((LENGTH - ad) / 0.010) ** 2), np.exp(-((CUFF - ax) / 0.010) ** 2))
    first = len(asset.V)
    tone = np.clip(0.42 + cut.worn * (ridge / (0.0012 * cut.step / 0.0054 * (0.5 if cut.fine else 1.0)) * 0.30 + 0.26 * fbm(flat, 7.0, 4, 9) + 0.24 * np.exp(-(d / 0.05) ** 2) * (ax < 0.33) + 0.25 * edge) - 0.15 * seam, 0, 1)
    if cut.folds:                       # what lies deep in a fold gets less light than any lamp of the game knows, and white cloth shows it most
        line, share = hanging(cut, x, d)
        tone = np.clip(tone + 0.42 * share * np.where(line < 0, line, 0.6 * line), 0, 1)
    if cut.turned:                      # the shadow of the hem on the sleeve behind it
        tone = np.where(ax > HALF, tone * (1 - 0.75 * np.exp(-((CUFF - ax - cut.turned - 0.5 * cut.step) / 0.012) ** 2)), tone)
    uv = uv.reshape(-1, 2) / TILES[layout(cut.mat)]
    if cut.edge:                        # a piece of its own on the same points: even_weights() moves both alike
        size = np.array([len(f) for f in faces])
        out = np.array([ax[list(f)].min() for f in faces]) > CUFF - cut.edge_width - 0.4 * cut.step
        loop = np.repeat(out, size)
        asset.add(V, [f for f, o in zip(faces, out) if not o], uv[~loop], cut.mat, dirt=dirt, tone=tone)
        used, index = np.unique(np.concatenate([f for f, o in zip(faces, out) if o]), return_inverse=True)
        cuts = np.cumsum(size[out])[:-1]
        asset.add(V[used], [tuple(f) for f in np.split(index, cuts)], uv[loop], cut.edge, dirt=0.35 * dirt[used], tone=0.5 + 0.4 * (tone[used] - 0.5))
    else:
        asset.add(V, faces, uv, cut.mat, dirt=dirt, tone=tone)
    if cut.turned:
        turn_up(asset, V, N, faces, uv, CUFF - ax, tone, dirt, cut)
    bm = bmesh.new()
    bm.from_mesh(me)
    rim = np.array([(l.vert.index, l.link_loop_next.vert.index) for e in bm.edges if len(e.link_faces) == 1 for l in e.link_loops])
    bm.free()
    inner = V - N * 0.006
    P = np.stack([V[rim[:, 1]], V[rim[:, 0]], inner[rim[:, 0]], inner[rim[:, 1]]], 1).reshape(-1, 3)
    F = np.arange(len(P)).reshape(-1, 4)
    tip = (ax[rim].min(1) > CUFF - 0.004) if cut.edge else np.zeros(len(rim), bool)
    for some, mat in ((~tip, cut.mat), (tip, cut.edge)):
        if some.any():
            asset.add(P.reshape(-1, 4, 3)[some], F[:some.sum()], np.tile([[0, 0], [.03, 0], [.03, .02], [0, .02]], (some.sum(), 1)), mat, dirt=np.repeat(dirt[rim[some, 0]], 4), tone=0.35)
    if cut.fray:                        # loose threads where the hem and the cuffs have worn through
        r = rng(asset.name, "fray")
        low = rim[(ad[rim[:, 0]] > LENGTH - 0.004) | (ax[rim[:, 0]] > CUFF - 0.004)]
        pick = low[r.choice(len(low), cut.fray)]
        root = V[pick[:, 0]] + (V[pick[:, 1]] - V[pick[:, 0]]) * r.random((cut.fray, 1))
        down = np.where((ax[pick[:, 0]] > CUFF - 0.004)[:, None], unit(np.stack([np.sign(x[pick[:, 0]]) * 0.8, -0.3 + 0 * root[:, 0], -0.9 + 0 * root[:, 0]], -1)), [0, 0, -1.0])
        blades(asset, root - N[pick[:, 0]] * 0.002, down + r.normal(0, 0.22, (cut.fray, 3)), r.gamma(2.0, 0.0030, cut.fray) + 0.002, 0.0006 if cut.fine else 0.0012, cut.mat, "fray", 0.1, 1, tone=0.75)
    place = OnCloth(me)
    if cut.fine:
        # Sleeve seams are felled with a double line, the cuffs and the hem are turned up.
        lines = []
        for s in (-1, 1):
            lines += [[(s * (HALF - 0.007), q) for q in np.linspace(-SLEEVE + .01, SLEEVE - .01, 60)]]
            for sign in (-1, 1):
                lines += [[(s * (CUFF - 0.012), sign * q) for q in np.linspace(0.004, WRIST, 24)]]
        lines += [[(q, sign * (LENGTH - 0.02)) for q in np.linspace(-HALF, HALF, 50)] for sign in (-1, 1)]
        stitches(asset, place, lines, mat=cut.thread, key="seams", above=cut.under)
    for k, (corners, mat, tone) in enumerate(cut.patches):
        patch(asset, place, corners, mat, tone, ("patch", k), fine=cut.fine, thread=cut.thread)
    if not cut.fine or cut.parted:      # tailoring that follows wants to know trunk from sleeve
        tree = KDTree(len(V))
        for i, p in enumerate(V):
            tree.insert(p, i)
        tree.balance()
        if cut.bag:
            ridge = np.nonzero(ad < 0.03)[0]
            line = KDTree(len(ridge))
            for i, j in enumerate(ridge):
                line.insert((x[j], 0, 0), i)
            line.balance()
            above = V[ridge[[line.find((p, 0, 0))[1] for p in x]]]
        for k in range(first, len(asset.V)):
            near = [tree.find(p)[1] for p in asset.V[k]]
            asset.pattern[k] = ax[near] - HALF, ad[near]
            asset.hang[k] = smoothstep(0.55 * SLEEVE, 1.05 * SLEEVE, ad[near]) * smoothstep(HALF + 0.01, HALF - 0.06, ax[near])
            if cut.bag:                 # its corner is nearest to the hip, but it hangs from the arm: from the ridge of the sleeve, as far out as it is itself
                near = np.array(near)
                asset.bag[k] = above[near], smoothstep(HALF - cut.bag[0], HALF + cut.bag[1], ax[near]) * smoothstep(0.35 * SLEEVE, 0.65 * SLEEVE, ad[near]) * smoothstep(SLEEVE + 0.06, SLEEVE, ad[near])
    return me, place


def press(asset, first, margin=0.0035, reach=0.017):
    """What was added since piece `first` lies on top: cloth below it gives way, however coarse the two meshes are.

    Every garment further down keeps `margin` more distance. Stiff parts stay where they are.
    """
    if asset.skin is None or first >= len(asset.V):
        return
    starts = np.concatenate([[0], np.cumsum([len(v) for v in asset.V])])
    top = [tuple(i - starts[first] for i in f) for f in asset.faces if f[0] >= starts[first]]
    over = np.concatenate(asset.V[first:])
    tree = BVHTree.FromPolygons(over.tolist(), top)
    low, high = over.min(0) - reach, over.max(0) + reach
    for k in range(first):
        if asset.piece[k][0]:
            continue
        rank = 1 + sum(k < g < first for g in asset.garments)
        V = asset.V[k]
        near = np.nonzero(((V > low) & (V < high)).all(1))[0]
        if not len(near):
            continue
        q, n = asset.skin.nearest(V[near])
        sleeve = asset.pattern[k][0][near] > 0.02 if k in asset.pattern else np.zeros(len(near), bool)
        away = unit((V[near] - [0, -0.02, 0]) * [1, 1, 0])
        n = np.where(V[near, 2:] < 0.90, away, n)          # below the hips cloth hangs around both legs, not on one
        gap = np.where(V[near, 2] < 0.90, 1.0, ((V[near] - q) * n).sum(1))
        for i, d, room, loose in zip(near, n, gap, sleeve):
            p = V[i]
            hit = tree.ray_cast(Vector(p - d * 0.016), Vector(d), 0.045)[0]
            share = 1.0
            if hit is None:                 # beside the upper piece: the next vertex may already lie below it
                hit = tree.find_nearest(Vector(p), reach)[0]
                if hit is None:
                    continue
                side = np.array(hit) - p
                share = 1 - float(smoothstep(0.5, 1.0, np.linalg.norm(side - d * (side @ d)) / reach))
            push = (rank * margin - asset.sewn.get(k, 0.0) - (np.array(hit) - p) @ d) * share         # a patch stays above its jacket
            if push > 0 and not (loose and push > 0.020):           # a sleeve may hang in front of the belt
                V[i] = p - d * min(push, max(room - 0.0015, 0.0))
    asset.garments.append(first)


def lift(asset, first, shape, room=0.0016, reach=0.010):
    """A coarse grid from slab(), piece `first`, rises where cloth below it still comes through between its corners."""
    n, m = shape
    ends = np.cumsum([0, *(len(v) for v in asset.V[:first])])
    soft = np.concatenate([asset.piece[k] == 0 for k in range(first)])
    cloth = [f for f in asset.faces if f[0] < ends[first] and soft[f[0]]]
    tree = BVHTree.FromPolygons(np.concatenate(asset.V[:first]).tolist(), cloth)
    V = asset.V[first]
    top, N = V[:n * m].reshape(n, m, 3), unit(V[:n * m] - V[n * m:2 * n * m]).reshape(n, m, 3)
    rise = np.zeros((n, m))
    steps = (np.arange(6) + 0.5) / 6
    for i in range(n - 1):
        for j in range(m - 1):
            corners = (slice(i, i + 2), slice(j, j + 2))
            for a in steps:
                for b in steps:
                    share = np.outer((1 - a, a), (1 - b, b))[..., None]
                    p, d = (top[corners] * share).sum((0, 1)), unit((N[corners] * share).sum((0, 1)))
                    far = tree.ray_cast(Vector(p + d * reach), Vector(-d), reach + room)[3]
                    if far is not None:
                        rise[corners] = np.maximum(rise[corners], reach + room - far)
    V[:2 * n * m] += np.tile((N * rise[..., None]).reshape(-1, 3), (2, 1))


def collar(asset, me, body_tree, nape, cut):
    """Neckbands, sewn to the opening: a pale undershirt first, then the right side, then the left side over it."""
    cloth = tree_of(me)
    zn, belt = nape, cut.belt
    soft = 0.0 if cut.fine else 0.0035              # coarser cloth needs more room below the band
    # The right side disappears under the left one just below the crossing.
    bands = (("shirt_r", -1, 0.0010, 0.0155, cut.shirt, 0.034), ("shirt_l", 1, 0.0022, 0.0155, cut.shirt, 0.034))[:2 if cut.shirt else 0] + \
            (("under", -1, 0.0045 + soft, 0.0, cut.band, 0.047), ("over", 1, 0.0088 + 1.5 * soft, 0.0, cut.band, 0.047))
    for key, s, gap, inward, mat, width in bands:
        first = len(asset.V)
        low = [(-s * 0.088, -0.16, belt + 0.012), (-s * 0.040, -0.17, 1.070)] if key == "over" else [(0.0, -0.17, 1.158)] if key == "under" else [(s * 0.012, -0.165, 1.205)]
        P = np.array([*low, *([(s * 0.006, -0.165, 1.172)] if inward == 0 else []), (s * 0.047, -0.13, 1.285),
                      (s * 0.074, -0.058, 1.372), (s * 0.076, 0.020, zn + 0.006), (s * 0.046, 0.068, zn - 0.004), (0.0, 0.086, zn - 0.010), (-s * 0.030, 0.078, zn - 0.006)])
        C = catmull(P, 9 if cut.fine else 4)
        Q, N = [], []
        for p in C:
            # Below the collar bones the band lies on the front of the cloth; a ray cannot jump to another fold as the nearest point can.
            a, an, _, _ = cloth.ray_cast(Vector((p[0], -0.5, p[2])), Vector((0, 1, 0)))
            if a is None or a[1] > 0.0:         # through the neck opening: here the band lies on the skin
                a, an, _, _ = body_tree.ray_cast(Vector((p[0], -0.5, p[2])), Vector((0, 1, 0)))
            if a is None or p[2] > 1.33:
                a, an, _, _ = cloth.find_nearest(Vector(p))
            b, bn, _, _ = body_tree.find_nearest(Vector(p))
            w = float(smoothstep(1.30, 1.36, p[2]))
            on_cloth, on_body = np.array(a) + np.array(an) * (0.0015 + gap), np.array(b) + np.array(bn) * (0.0095 + 0.6 * gap)
            Q.append(on_cloth * (1 - w) + on_body * w)
            N.append(unit(np.array(an) * (1 - w) + np.array(bn) * w))
        Q, N = np.array(Q), np.array(N)
        for _ in range(9):
            Q[1:-1] = (Q[:-2] + 2 * Q[1:-1] + Q[2:]) / 4
            N[1:-1] = unit(N[:-2] + 2 * N[1:-1] + N[2:])
        T = unit(np.gradient(Q, axis=0))
        side = unit(np.cross(N, T))
        # `inner` points to the neck: that is where the undershirt shows.
        centre = np.array([0, -0.02, 0]) - Q
        inner = side * np.sign(np.median((side * centre * [1, 1, 0]).sum(1)[Q[:, 2] > 1.30]))
        m = 11 if cut.fine else 5
        f = np.linspace(-0.5, 0.5, m)
        run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))])
        soft = noise(np.stack(np.broadcast_arrays(run[:, None] * 26, f[None] * 1.4, 0 * f[None] + s), -1), 1.0, 21) * 0.0022 + noise(np.stack(np.broadcast_arrays(run[:, None] * 70, f[None] * 2.5, 0 * f[None] + s), -1), 1.0, 22) * 0.0009
        broad = width * (1 + 0.10 * noise(np.stack([run * 9, 0 * run, 0 * run + s], -1), 1.0, 5))
        crown = 0.0034 * (1 - np.abs(2 * f) ** 3)                      # padded by the seam allowance, thin at both edges
        G = Q[:, None] + inner[:, None] * (f[None] * broad[:, None] + inward)[..., None] + N[:, None] * (crown[None] + soft)[..., None]
        G = push_out(body_tree, G.reshape(-1, 3), 0.0035 + 0.3 * gap).reshape(G.shape)
        for _ in range(4):
            G[1:-1] = (G[:-2] + 2 * G[1:-1] + G[2:]) / 4
        if not cut.fine and inward == 0:            # a coarse jacket has corners that would come through the outer half of the band
            sewn = f < 0.15
            G[:, sewn] = push_out(cloth, G[:, sewn].reshape(-1, 3), 0.0022 + 0.5 * gap).reshape(-1, int(sewn.sum()), 3)
            G[1:-1] = (G[:-2] + 2 * G[1:-1] + G[2:]) / 4
        if cut.bag and not cut.fine and inward == 0:                        # its outer edge is sewn down: from behind and from the side one looked under it, at the skin
            high = smoothstep(1.27, 1.33, G[:, 0, 2])[:, None]
            q, n = nearest(cloth, G[:, 0])
            step = np.clip(np.linalg.norm(q + n * 0.0015 - G[:, 0], axis=1), 0, 0.034)[:, None]             # no further than the hem allows
            down = unit(q + n * 0.0015 - G[:, 0]) * step * high
            for _ in range(2):
                down[1:-1] = (down[:-2] + 2 * down[1:-1] + down[2:]) / 4
            G[:, 0], G[:, 1] = G[:, 0] + down, G[:, 1] + 0.35 * down
        uv = np.stack(np.broadcast_arrays(f[None] * width, run[:, None]), -1) / TILES[layout(mat)]
        if (np.cross(np.gradient(G, axis=0), np.gradient(G, axis=1)) * N[:, None]).sum() < 0:
            G, uv, f = G[:, ::-1], uv[:, ::-1], f[::-1]
        wear = np.clip(0.18 + 0.5 * fbm(G, 9.0, 3, 4), 0, 0.7).reshape(-1)
        tone = np.clip(0.42 + 0.35 * np.abs(2 * f)[None] ** 6 + 0.25 * fbm(G, 14.0, 3, 8), 0, 1).reshape(-1)
        slab(asset, G, 0.0032, uv, mat, tone=np.concatenate([tone, tone * 0.6]) if mat != cut.shirt else 0.3, dirt=np.concatenate([wear, wear]))
        if inward == 0.0 and cut.fine:
            # Stitch line that holds the band, along its outer edge.
            r = rng("collar", key)
            col = int(np.argmin(np.abs(f + 0.5 - 0.10)))
            line, up = G[:, col], N
            q = np.arange(0.01, run[-1] - 0.01, 0.0095) + r.normal(0, 0.0004, len(np.arange(0.01, run[-1] - 0.01, 0.0095)))
            a = np.stack([np.interp(q, run, line[:, k]) for k in range(3)], -1)
            b = np.stack([np.interp(q + 0.0052, run, line[:, k]) for k in range(3)], -1)
            n = unit(np.stack([np.interp(q, run, up[:, k]) for k in range(3)], -1))
            across = unit(np.cross(b - a, n)) * 0.00055
            mid = (a + b) / 2 + n * 0.0013
            a, b = a + n * 0.0005, b + n * 0.0005
            V = np.stack([a - across * .6, a + across * .6, mid - across, mid + across, b - across * .6, b + across * .6], 1).reshape(-1, 3)
            o = np.arange(len(a))[:, None] * 6
            F = np.concatenate([o + [0, 2, 3, 1], o + [2, 4, 5, 3]])
            asset.add(V, F, np.tile([[0, 0], [0, .01], [.004, .01], [.004, 0]], (len(F), 1)), cut.thread, tone=0.45, dirt=0.25)
        press(asset, first)
        if not cut.fine:
            lift(asset, first, G.shape[:2])
