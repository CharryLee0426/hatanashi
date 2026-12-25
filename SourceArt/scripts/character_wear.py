"""What the people of chapter 1 wear: work clothes, armour, helmets, fur, hoods.

Every function works in the player's measures (see Fit in build_character.py) and adds to an Asset. Stiff parts are added
inside `asset.rigid(...)`: all their vertices share one set of bone weights, so that no plate can bend in motion.
"""
import math

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

import character_kosode
from character_kosode import press
from hata_mesh import (Asset, TILES, blades, box_uv, catmull, cube_sphere, fbm, frame, layout, noise, quad_uv, rng, rope, slab, smoothstep, sweep_frames, tube, unit)

LIFT = 0.012            # sandal sole under the bare foot
WAIST = np.array([0.0, -0.022, 1.02])           # where a cuirass sits
FRONT = -math.pi / 2                            # angle of the chest around the body


def coords(me):
    V = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", V)
    return V.reshape(-1, 3)


class Surface:
    """Closest-point queries against a mesh."""

    def __init__(self, me):
        self.points, self.faces = coords(me), [tuple(p.vertices) for p in me.polygons]
        self.tree = BVHTree.FromPolygons(self.points.tolist(), self.faces)

    def nearest(self, P):
        hits = [self.tree.find_nearest(Vector(p)) for p in P]
        return np.array([h[0] for h in hits]), np.array([h[1] for h in hits])

    def push_out(self, V, gap):
        Q, N = self.nearest(V)
        depth = ((V - Q) * N).sum(1)
        return V + N * np.maximum(0, gap - depth)[:, None]

    def cast(self, origin, directions, inside=False):
        """First hit along each direction, from outside (over the ears) or from inside (ignoring the arms)."""
        out = []
        for d in directions:
            hit = self.tree.ray_cast(Vector(origin), Vector(d)) if inside else self.tree.ray_cast(Vector(origin + d * 0.6), Vector(-d))
            out.append(np.array(hit[0]) if hit[0] else origin + d * 0.1)
        return np.array(out)


class Dresser:
    """A body in the player's proportions that is being dressed. Clothes go to `outfit`, what sits on the head to `gear`, and what the
    game can take off the face to `mask`."""

    def __init__(self, name, body, joints, head_surface, detail=0):
        self.body, self.J, self.V = body, joints, coords(body.data)
        self.surface, self.head = Surface(body.data), head_surface
        self.outfit, self.gear, self.mask = Asset(name, detail), Asset(name + "Gear", detail), Asset(name + "Mask", 0)
        self.loose = {}                 # name of a mesh -> Asset on the head that the game hangs there or takes off (build_character.loose_piece)
        self.legs, self.cloth, self.shell, self.bound, self.guards = None, None, None, False, ()
        self.firm = False               # the first level of detail keeps every stiff part as it was built and thins only the cloth

    def trousers(self, **how):
        self.legs = trousers(self.outfit, self.surface, self.J, self.V, **how)

    def bare_legs(self):
        """Nothing under the robe: the cloth still needs something to hang around."""
        spare = Asset("legs", 0)
        self.legs = trousers(spare, self.surface, self.J, self.V, loose=0.004, low=0.30, crease=0.0)

    def kosode(self, cut, armour=None, collar=True, guards=None, bound=False):
        """The jacket or robe. With `armour` (a Shell) it is pressed under a cuirass; `bound`: and moves with it. `guards` names the
        arms whose sleeve is gathered into an arm guard and how far from the elbow that begins, in metres towards the hand."""
        first = len(self.outfit.V)
        self.outfit.skin = None if cut.fine else self.surface
        me, place = character_kosode.make(self.outfit, self.body, self.legs, self.J, Surface(join(self.body.data, self.legs)).tree, cut)
        press(self.outfit, first)
        if collar:
            character_kosode.collar(self.outfit, me, self.surface.tree, 1.385 + LIFT, cut)
        self.cloth = me
        if armour:
            self.shell, self.bound, self.guards = armour, bound, tuple(guards or ())
            tuck(self.outfit, first, armour, cut, bound=bound)
        for side, start in (guards or {}).items():
            gather_sleeve(self.outfit, first, self.surface, self.J, side, start, cut, clear=bound)
        return place

    def out_of_sight(self, P):
        """Skin that nobody sees in any pose, if the cloth under a cuirass moves with the plate: the trunk below its upper edge, and the arms
        between shoulder and wrist where the sleeve ends in an arm guard. What the clothes hide only while he stands is not known here."""
        if not self.bound:
            return np.zeros(len(P), bool)
        d, z, t = self.shell.radial(P)
        gone = (z > 0.02) & (np.abs(P[:, 0]) < 0.24) & ((z < 0.225) & (d < 0.01) | (z < 0.300) & ((np.abs(P[:, 0]) > 0.105) | (P[:, 1] > 0.0)))
        for side in self.guards:
            for a, b, start, end in (("shoulder", "elbow", 0.0, 1.0), ("elbow", "hand", 0.0, 0.62)):
                a, b = self.J[f"{side}-{a}"], self.J[f"{side}-{b}"]
                u = (P - a) @ (b - a) / ((b - a) @ (b - a))
                gone |= (u > start) & (u <= end) & (np.linalg.norm(P - a - u[:, None] * (b - a), axis=1) < 0.085)
        return gone

    def tree(self):
        """Everything worn so far, for cloth that goes on top."""
        points = np.concatenate([self.V, *self.outfit.V])
        faces = [tuple(p.vertices) for p in self.body.data.polygons] + [tuple(i + len(self.V) for i in f) for f in self.outfit.faces]
        return BVHTree.FromPolygons(points.tolist(), faces)


# Cloth ---------------------------------------------------------------------------------------------------------------
def closed_loft(bm, rings):
    loops = [[bm.verts.new(p) for p in ring] for ring in rings]
    m = len(loops[0])
    for a, b in zip(loops, loops[1:]):
        for k in range(m):
            bm.faces.new((a[k], a[(k + 1) % m], b[(k + 1) % m], b[k]))
    bm.faces.new(loops[0][::-1])
    bm.faces.new(loops[-1])


def limb_rings(points, radii, sides=20):
    points = np.asarray(points, float)
    tangent = unit(np.gradient(points, axis=0))
    t = np.linspace(0, 2 * math.pi, sides, endpoint=False)
    rings = []
    a = frame(tangent[0])[0]
    for p, d, r in zip(points, tangent, radii):
        a = unit(a - np.dot(a, d) * d)
        b = np.cross(d, a)
        rings.append(p + r * (np.cos(t)[:, None] * a + np.sin(t)[:, None] * b))
    return rings


def fuse(bm, voxel, smooth):
    """Union of closed shapes as one even quad mesh: the untailored garment."""
    me = bpy.data.meshes.new("fuse")
    bm.to_mesh(me)
    bm.free()
    obj = bpy.data.objects.new("fuse", me)
    bpy.context.scene.collection.objects.link(obj)
    remesh = obj.modifiers.new("r", "REMESH")
    remesh.mode, remesh.voxel_size = "VOXEL", voxel
    soft = obj.modifiers.new("s", "SMOOTH")
    soft.iterations, soft.factor = smooth, 0.5
    out = bpy.data.meshes.new_from_object(obj.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(obj)
    return out


def trim(me, drop):
    """Delete vertices for which drop(V) is true."""
    mask = drop(coords(me))
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[bm.verts[i] for i in np.nonzero(mask)[0]], context="VERTS")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bm.to_mesh(me)
    bm.free()


def even_edges(me, rounds=12):
    """Relax open borders, which come out of trim() as stair steps."""
    bm = bmesh.new()
    bm.from_mesh(me)
    ring = {v: [e.other_vert(v) for e in v.link_edges if e.is_boundary] for v in bm.verts if v.is_boundary}
    for _ in range(rounds):
        moved = {v: v.co * 0.4 + sum((o.co for o in near), Vector()) * (0.6 / len(near)) for v, near in ring.items() if near}
        for v, co in moved.items():
            v.co = co
    border = np.zeros(len(bm.verts), bool)
    border[[v.index for v in ring]] = True
    bm.to_mesh(me)
    bm.free()
    return border


def join(*meshes):
    """Plain union of the faces: what the outer garment rests on."""
    verts, faces = [], []
    for me in meshes:
        base = len(verts)
        verts += [tuple(v.co) for v in me.vertices]
        faces += [tuple(base + i for i in p.vertices) for p in me.polygons]
    out = bpy.data.meshes.new("under")
    out.from_pydata(verts, [], faces)
    return out


def torso_ring(V, z, ease, t):
    band = V[(np.abs(V[:, 2] - z) < 0.014) & (np.abs(V[:, 0]) < 0.17)]
    lo, hi = band.min(0), band.max(0)
    cx, cy, rx, ry = 0.0, (lo[1] + hi[1]) / 2, (hi[0] - lo[0]) / 2 + ease, (hi[1] - lo[1]) / 2 + ease
    k = (np.abs(np.cos(t)) ** 2.3 + np.abs(np.sin(t)) ** 2.3) ** (-1 / 2.3)
    return np.stack([cx + rx * k * np.cos(t), cy + ry * k * np.sin(t), np.full_like(t, z)], -1)


def tailor_uv(me, mat, seams):
    """Cut along side seams, flatten each panel, and scale the result to the weave's real size."""
    for obj in bpy.context.selected_objects:
        obj.select_set(False)
    obj = bpy.data.objects.new("uv", me)
    bpy.context.scene.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    side = seams(coords(me))
    bm = bmesh.new()
    bm.from_mesh(me)
    face_side = [side[[v.index for v in f.verts]].mean() > 0.5 for f in bm.faces]
    for e in bm.edges:
        e.seam = bool(len(e.link_faces) == 2 and face_side[e.link_faces[0].index] != face_side[e.link_faces[1].index])
    bm.to_mesh(me)
    bm.free()
    if not me.uv_layers:
        me.uv_layers.new(name="UVMap")
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.unwrap(method="ANGLE_BASED", margin=0.0)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")
    uv = np.empty(len(me.loops) * 2)
    me.uv_layers.active.data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2)
    area2 = area3 = 0.0
    for p in me.polygons:
        q = uv[p.loop_start:p.loop_start + p.loop_total]
        area2 += abs(np.sum(q[:, 0] * np.roll(q[:, 1], -1) - q[:, 1] * np.roll(q[:, 0], -1))) / 2
        area3 += p.area
    uv *= math.sqrt(area3 / max(area2, 1e-9)) / TILES[layout(mat)]
    bpy.data.objects.remove(obj)
    return uv


def add_cloth(asset, me, mat, seams, thickness, dirt, tone=0.5):
    """Add a simulated mesh as a visible outer face plus a folded edge."""
    uv = tailor_uv(me, mat, seams)
    V = coords(me)
    N = np.empty(len(V) * 3)
    me.vertices.foreach_get("normal", N)
    N = N.reshape(-1, 3)
    faces = [tuple(p.vertices) for p in me.polygons]
    d = dirt(V)
    asset.add(V, faces, uv, mat, dirt=d, tone=tone)
    bm = bmesh.new()
    bm.from_mesh(me)
    rim = [(e.link_loops[0].vert.index, e.link_loops[0].link_loop_next.vert.index) for e in bm.edges if len(e.link_faces) == 1]
    bm.free()
    if rim:
        rim = np.array(rim)
        inner = V - N * thickness
        inward = np.zeros_like(V)
        P = np.stack([V[rim[:, 1]], V[rim[:, 0]], inner[rim[:, 0]], inner[rim[:, 1]]], 1)
        idx = np.arange(len(rim) * 4).reshape(-1, 4)
        asset.add(P.reshape(-1, 3), idx, box_uv(P.reshape(-1, 3), idx, mat), mat, dirt=np.repeat(d[rim[:, 0]], 4), tone=0.4)


def trousers(asset, surface, J, V, mat="Hemp", loose=0.0, low=0.385, voxel=0.0, crease=1.0, tone=0.5, top=0.835):
    """Work trousers. `loose` widens the legs in metres, `low` is where they end. `top`: a jacket hides the rest, but not in a deep squat."""
    t = np.linspace(0, 2 * math.pi, 40, endpoint=False)
    voxel = voxel or asset.pick(0.0115, 0.0165)
    bm = bmesh.new()
    closed_loft(bm, [torso_ring(V, z, ease, t) for z, ease in ((0.82, 0.010), (0.86, 0.008), (0.90, 0.004), (0.95, 0.0), (1.0, 0.0))])
    for side in "lr":
        hip, knee, ankle = J[f"{side}-upper-leg"], J[f"{side}-knee"], J[f"{side}-ankle"]
        pts = np.array([hip + [0, 0, -.01], hip + (knee - hip) * 0.25, hip + (knee - hip) * 0.6, knee, knee + (ankle - knee) * 0.3, knee + (ankle - knee) * 0.62])
        closed_loft(bm, limb_rings(pts, np.array([0.080, 0.083, 0.072, 0.063, 0.062, 0.054]) + loose * np.array([0.3, 0.7, 1.0, 1.0, 0.75, 0.3]), 24))
    me = fuse(bm, voxel, 8)
    trim(me, lambda P: (P[:, 2] > top) | (P[:, 2] < low))
    even_edges(me)
    P = surface.push_out(coords(me), 0.009)
    N = np.empty(len(P) * 3)
    me.vertices.foreach_get("normal", N)
    across = noise(P * [5, 5, 24], 1.0, 4) * 0.6 + noise(P * [9, 9, 48], 1.0, 5) * 0.3 + 0.5 * noise(P * [14, 14, 14], 1.0, 6)
    down = noise(P * [26, 26, 3.5], 1.0, 7)                 # wide trousers hang in long folds instead of bunching
    P = P + N.reshape(-1, 3) * (0.0075 * crease * across + 0.35 * loose * down)[:, None]
    P = surface.push_out(P, 0.004)
    me.vertices.foreach_set("co", P.ravel())
    me.update()
    me.shade_smooth()
    worn = me.copy()
    add_cloth(asset, me, mat, lambda P: (P[:, 1] < -0.004).astype(float), 0.004,
              lambda P: np.clip(0.75 * smoothstep(0.66, 0.38, P[:, 2]) + 0.35 * fbm(P, 5.0, 4, 8) + 0.1, 0, 0.9), tone)
    return worn


def shin_wraps(asset, surface, J, mat="Hemp", rows=50, m=30, start=0.04, sides="lr"):
    """Cloth strips wound around the shins, tied twice."""
    for side, s in (("l", 1), ("r", -1)):
        if side not in sides:
            continue
        knee, ankle = J[f"{side}-knee"], J[f"{side}-ankle"]
        u = np.linspace(start, 0.94, rows)
        th = np.linspace(0, 2 * math.pi, m + 1)
        G = []
        for f in u:
            c = knee + (ankle - knee) * f
            ring = c + 0.10 * np.stack([np.cos(th), np.sin(th), 0 * th], -1)
            hit = [surface.tree.ray_cast(Vector(p), Vector(c - p).normalized(), 0.12)[0] for p in ring]
            G.append([np.array(h) if h else c + (p - c) * 0.5 for h, p in zip(hit, ring)])
        G = np.array(G)
        for _ in range(2):
            G[1:-1] = (G[:-2] + 2 * G[1:-1] + G[2:]) / 4
        centre = (knee + (ankle - knee) * u[:, None])[:, None]
        out = unit(G - centre)
        turn = (u[:, None] * 6.2 + s * th[None] / (2 * math.pi)) % 1.0            # overlapping spiral wrap
        G = G + out * (0.0115 + 0.0075 * (1 - smoothstep(0.02, 0.22, u))[:, None] + 0.0040 * turn + 0.0015 * noise(G, 25.0, 3))[..., None]
        G[:, -1] = G[:, 0]
        uv = np.stack(np.broadcast_arrays(th[None] * 0.055, u[:, None] * 0.40 + 0.03 * s * th[None]), -1) / TILES[layout(mat)]
        grime = np.clip(0.55 + 0.4 * smoothstep(0.55, 0.95, u)[:, None] + 0.35 * fbm(G, 8.0, 3, 5), 0, 0.95).reshape(-1)
        slab(asset, G[:, ::-1], 0.003, uv[:, ::-1], mat, tone=0.75, dirt=np.concatenate([grime, grime]))
        for f in (start + 0.08, 0.90):
            c = knee + (ankle - knee) * f
            k = int(np.argmin(np.abs(u - f)))
            loop = G[k] + out[k] * 0.004
            for d in range(2):
                tube(asset, loop + [0, 0, 0.007 * d], 0.0032, "Rope", ("tie", side, f, d), asset.pick(6, 4, 3), caps=(False, False), uv_rope=True, dirt=0.4)


def sandals(asset, surface, V, J):
    for side, s in (("l", 1), ("r", -1)):
        sandal(asset, surface, V, J, side, s)


def sandal(asset, surface, V, J, side, s):
    foot = V[(V[:, 2] < 0.030 + LIFT) & (V[:, 0] * s > 0)]
    lo, hi = foot.min(0), foot.max(0)
    n = asset.pick(34, 16, 8)
    y = np.linspace(lo[1] + 0.004, hi[1] + 0.012, n)
    L, R = [], []
    for v in y:
        band = foot[np.abs(foot[:, 1] - v) < 0.016]
        band = band if len(band) else foot[np.abs(foot[:, 1] - v).argsort()[:4]]
        L.append(band[:, 0].min() - 0.004)
        R.append(band[:, 0].max() + 0.004)
    L, R = np.array(L), np.array(R)
    for _ in range(3):
        L[1:-1], R[1:-1] = (L[:-2] + 2 * L[1:-1] + L[2:]) / 4, (R[:-2] + 2 * R[1:-1] + R[2:]) / 4
    ends = np.sqrt(np.clip(1 - np.abs(np.linspace(-1, 1, n)) ** 6, 0.05, 1))
    c, h = (L + R) / 2, (R - L) / 2 * ends
    w = np.linspace(-1, 1, asset.pick(14, 7, 4))
    X = c[:, None] + h[:, None] * w[None]
    weave = 0.0016 * np.sin(np.arange(n) * math.pi)[:, None] + 0.0012 * noise(np.stack([X * 60, np.broadcast_to(y[:, None], X.shape) * 60, 0 * X], -1))
    G = np.stack([X, np.broadcast_to(y[:, None], X.shape), LIFT * 0.45 + weave], -1)
    uv = np.stack([np.broadcast_to(y[:, None], X.shape), X], -1) / 0.45
    slab(asset, G[:, ::-1], 0.010, uv[:, ::-1], "StrawGold", tone=0.1, dirt=0.55)
    ankle = J[f"{side}-ankle"]
    big, mid = lo[1] + 0.045, (lo[1] + hi[1]) / 2
    cx = lambda v, f: float(np.interp(v, y, c) + f * np.interp(v, y, h))
    top = lambda p: surface.push_out(np.array(p, float), 0.0045)
    inner = -s
    paths = [
        [(cx(big, .42 * inner), big, .012), (cx(big, .40 * inner), big + .015, .034), (cx(big + .05, .15 * inner), big + .05, .062), (cx(mid, .75), mid + .01, .05), (cx(mid, 1.02), mid + .03, .014)],
        [(cx(big, .42 * inner), big, .012), (cx(big, .30 * inner), big + .015, .034), (cx(big + .05, .05), big + .05, .062), (cx(mid, -.75), mid + .01, .05), (cx(mid, -1.02), mid + .03, .014)],
        [(cx(mid + .03, 1.02), mid + .03, .014), (ankle[0] + .038, ankle[1] - .02, .060), (ankle[0], ankle[1] - .055, .092), (ankle[0] - .038, ankle[1] - .02, .078), (ankle[0], ankle[1] + .040, .075), (ankle[0] + .038, ankle[1], .080)],
        [(cx(mid + .03, -1.02), mid + .03, .014), (ankle[0] - .038, ankle[1] - .02, .060), (ankle[0], ankle[1] - .058, .084), (ankle[0] + .038, ankle[1] - .02, .072), (ankle[0], ankle[1] + .042, .066), (ankle[0] - .038, ankle[1], .072)],
    ]
    for k, p in enumerate(paths):
        rope(asset, top(catmull(np.array(p, float), asset.pick(5, 3, 1))), 0.0038, ("strap", side, k), smooth=False, dirt=0.35)


def belt(asset, drape, BELT=0.945, mat="Hemp", height=0.062, turns=3, bow=True, tone=0.2, bulk=0.007, squats=False, snug=False, folds=0.0, widest=0.0, kept=False):
    """A sash with turns of straw rope over it, tight around the gathered cloth. Returns the ring it lies on.

    The loose ends swing with the thigh. Of somebody who only `squats` it would push them through his ribs, so they stay at the hips.
    `snug`: every point goes with the cloth below it, so that the sash does not stand off the back of somebody who bows to the ground.
    `folds`: depth of the creases that run round a broad sash of soft cloth.
    `widest`: half its width over the hips. For whoever has wide sleeves beside it: they count neither for its size nor for its weights, so the
    sash stays where it is when the arms go up.
    `kept`: for a body with `firm`: the sash is not thinned either."""
    th = np.linspace(0, 2 * math.pi, asset.pick(91, 49, 25))
    z = np.linspace(-0.5, 0.5, asset.pick(13 if folds else 7, 5, 3))
    c = np.array([0.0, 0.0, BELT])
    V = coords(drape)
    V = V[(np.abs(V[:, 2] - BELT) < 0.013) & (np.abs(V[:, 0]) < 0.26)]
    angle, far = np.arctan2(V[:, 1], V[:, 0]), np.hypot(V[:, 0], V[:, 1])
    beside = np.abs((angle - th[:, None] + math.pi) % (2 * math.pi) - math.pi)
    window = np.maximum(0.10, np.sort(beside, axis=1)[:, 2])                    # wider where the edge of the front leaves a gap
    r = np.array([np.percentile(far[b < w + 1e-9], 62) for b, w in zip(beside, window)]) + bulk
    if widest:
        r = np.minimum(r, widest / np.maximum(np.abs(np.cos(th)), 0.2))
    for _ in range(6):
        r = (np.roll(r[:-1], 1) + 2 * r[:-1] + np.roll(r[:-1], -1)) / 4
        r = np.append(r, r[0])
    out = np.stack([np.cos(th), np.sin(th), 0 * th], -1)
    base = c + out * (r - 0.0135)[:, None]
    G = base[:, None] + out[:, None] * (0.018 + 0.002 * np.sin(3 * math.pi * z))[None, :, None] + np.stack([0 * z, 0 * z, z * height], -1)[None]
    G = G + out[:, None] * (0.0035 * noise(np.stack(np.broadcast_arrays(th[:, None] * 2.2, z[None] * 7, 0 * z[None]), -1), 2.0, 3))[..., None]
    if folds:                       # layers that slipped over each other: a slow rise, a sharp fall, and an edge that is not cut with a ruler
        ring = np.stack([np.cos(th), np.sin(th)], -1)
        slip = z[None] * 3.6 + 0.55 * noise(np.c_[ring * 1.5, 0 * th], 1.0, 21)[:, None]
        G = G + out[:, None] * (folds * (slip - np.floor(slip) - 0.5) * 2)[..., None]
        G[..., 2] += 0.0065 * noise(np.c_[ring * 1.9, 0 * th], 1.0, 22)[:, None] * (0.5 + np.abs(z))[None] + 0.004 * np.sin(2 * th)[:, None]
    G[-1] = G[0]
    uv = np.stack(np.broadcast_arrays(th[:, None] * 0.14, z[None] * height), -1) / TILES[layout(mat)]
    first = len(asset.V)
    slab(asset, G, 0.004, uv, mat, tone=tone, dirt=0.35)
    press(asset, first)
    if kept:
        asset.kept.add(first)
    if snug:
        asset.laid[first] = 0.050
    for k in range(turns):
        P = base + out * (0.0275 + 0.001 * np.sin(5 * th + k))[:, None] + np.array([0, 0, -0.011 + 0.012 * k]) + 0.003 * np.sin(2 * th + k)[:, None] * [0, 0, 1]
        P[-1] = P[0]
        rope(asset, P, 0.0058, ("belt", k), smooth=False, caps=(False, False))
    asset.off_the_arm(first)
    if widest:
        for k in range(first, len(asset.V)):
            asset.hang[k], asset.laid[k] = np.ones(len(asset.V[k])), -1.0
    if not bow:
        return base, out
    f = base[int(len(th) * 0.71)] + out[int(len(th) * 0.71)] * 0.036
    V, F = cube_sphere(6)
    asset.add(V * [0.017, 0.012, 0.014] + f, F, box_uv(V * 0.02, F, "Rope") , "Rope", tone=0.4)
    for k, (dx, l) in enumerate(((-0.020, 0.17), (0.014, 0.125))):
        P = catmull(np.array([f, f + [dx * .8, -.012, -.035], f + [dx * 1.6, -.006, -l * .6], f + [dx * 1.3, -.002, -l]]), 6)
        rope(asset, P, 0.0056, ("end", k), smooth=False)
    if squats:
        asset.held_by = dict(pelvis=1.0)
        asset.hold.update({k: np.ones(len(asset.V[k])) for k in (len(asset.V) - 2, len(asset.V) - 1)})
    return base, out


# Cloth laid over other cloth -----------------------------------------------------------------------------------------
def sheet(asset, G, uv, mat, outward, **mask):
    """One-sided grid that faces `outward` (n, m, 3)."""
    flip = (np.cross(np.gradient(G, axis=0), np.gradient(G, axis=1)) * outward).sum() < 0
    if flip:
        G, uv = G[:, ::-1], uv[:, ::-1]
        mask = {k: v[:, ::-1] if np.ndim(v) == 2 else v for k, v in mask.items()}
    n, m = G.shape[:2]
    i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij")
    F = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1], -1).reshape(-1, 4)
    asset.add(G, F, uv.reshape(-1, 2)[F.reshape(-1)], mat, **{k: np.asarray(v).reshape(-1) if np.ndim(v) else v for k, v in mask.items()})


def plate(asset, G, thickness, uv, mat, outward, tone=0.5, dirt=0.0):
    """Two-sided slab that faces `outward`."""
    if (np.cross(np.gradient(G, axis=0), np.gradient(G, axis=1)) * outward).sum() < 0:
        G, uv = G[:, ::-1], uv[:, ::-1]
        tone, dirt = (v[:, ::-1] if np.ndim(v) == 2 else v for v in (tone, dirt))
    tone, dirt = (np.tile(np.asarray(v).reshape(-1), 2) if np.ndim(v) == 2 else v for v in (tone, dirt))
    slab(asset, G, thickness, uv, mat, tone=tone, dirt=dirt)


def stole(asset, tree, path, width, mat, lift=0.006, thickness=0.004, m=9, sub=5, key=0, tone=0.4, over=0.045, ripple=0.002):
    """A broad strip around the trunk, from a shoulder to the other hip and back; `path` is closed.

    Every point lies on its own ray from the middle of the trunk, on the outermost cloth up to `over` metres outside the path. So the
    strip cannot twist or slip under a collar, whatever the build of the wearer, and it spans hollows as cloth does."""
    P = catmull(np.array(path, float), sub)
    middle = lambda Q: np.stack([0 * Q[..., 0], 0 * Q[..., 1] + WAIST[1], np.minimum(Q[..., 2], 1.27)], -1)
    along = np.roll(P[:-1], -1, 0) - np.roll(P[:-1], 1, 0)
    side = unit(np.cross(unit(P[:-1] - middle(P[:-1])), unit(along)))
    f = np.linspace(-0.5, 0.5, m)
    X = P[:-1, None] + side[:, None] * (f[None] * width)[..., None]
    M = middle(X)
    D, far = unit(X - M), np.linalg.norm(X - M, axis=-1)
    r = np.zeros(far.shape)
    for i in np.ndindex(r.shape):
        while True:
            hit = tree.ray_cast(Vector(M[i] + D[i] * (r[i] + 1e-4)), Vector(D[i]), far[i] + over - r[i])
            if hit[0] is None:
                break
            r[i] += hit[3] + 1e-4
    r = np.where(r > 0, r, far)
    ground = r
    for _ in range(12):
        r = np.maximum(r, (np.roll(r, 1, 0) + np.roll(r, -1, 0)) / 2)
        r[:, 1:-1] = np.maximum(r[:, 1:-1], (r[:, :-2] + r[:, 2:]) / 2)
    r = np.minimum(r, ground + 0.012)               # but it does not stand off a bent back
    for _ in range(6):
        r = (np.roll(r, 1, 0) + 2 * r + np.roll(r, -1, 0)) / 4
        r[:, 1:-1] = (r[:, :-2] + 2 * r[:, 1:-1] + r[:, 2:]) / 4
    r = np.maximum(r, ground) + lift + thickness / 2
    G = M + D * r[..., None]
    G = G + D * np.maximum(ripple * noise(G, 22.0, 3), -lift / 3)[..., None]
    G, D = np.concatenate([G, G[:1]]), np.concatenate([D, D[:1]])
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(G[:, m // 2], axis=0), axis=1))])
    uv = np.stack(np.broadcast_arrays(f[None] * width, run[:, None]), -1) / TILES[layout(mat)]
    first = len(asset.V)
    plate(asset, G, thickness, uv, mat, D, tone=np.broadcast_to(tone + 0.2 * np.abs(2 * f)[None] ** 4, G.shape[:2]), dirt=np.clip(0.2 + 0.4 * fbm(G, 9.0, 3, 6), 0, 0.7))
    asset.laid[first] = 0.045
    press(asset, first)


def band(asset, tree, path, width, mat, lift=0.006, thickness=0.003, m=5, sub=6, key=0, tone=0.4, smooth=5, ripple=0.002):
    """A strip of cloth along `path`, lying on the surface below it: tied-up sleeves, shoulder straps."""
    P = catmull(np.array(path, float), sub)
    hits = [tree.find_nearest(Vector(p)) for p in P]
    Q, N = np.array([h[0] for h in hits]), np.array([h[1] for h in hits])
    for _ in range(smooth):
        Q[1:-1] = (Q[:-2] + 2 * Q[1:-1] + Q[2:]) / 4
        N[1:-1] = unit(N[:-2] + 2 * N[1:-1] + N[2:])
    side = unit(np.cross(N, unit(np.gradient(Q, axis=0))))
    f = np.linspace(-0.5, 0.5, m)
    G = Q[:, None] + side[:, None] * (f[None] * width)[..., None] + N[:, None] * lift
    flat = G.reshape(-1, 3)
    hits = [tree.find_nearest(Vector(p)) for p in flat]
    q, n = np.array([h[0] for h in hits]), np.array([h[1] for h in hits])
    flat = flat + n * np.maximum(0, lift - ((flat - q) * n).sum(1))[:, None]
    G = flat.reshape(G.shape)
    for _ in range(2):
        G[1:-1] = (G[:-2] + 2 * G[1:-1] + G[2:]) / 4
    G = G + N[:, None] * (ripple * noise(G, 22.0, 3))[..., None]
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))])
    uv = np.stack(np.broadcast_arrays(f[None] * width, run[:, None]), -1) / TILES[layout(mat)]
    first = len(asset.V)
    plate(asset, G, thickness, uv, mat, N[:, None] + 0 * G, tone=np.broadcast_to(tone + 0.2 * np.abs(2 * f)[None] ** 4, G.shape[:2]), dirt=np.clip(0.2 + 0.4 * fbm(G, 9.0, 3, 6), 0, 0.7))
    press(asset, first)


def apron(asset, tree, top=0.955, length=0.44, half=0.175, mat="ClothBrown", rows=20, cols=15, key="apron", squats=False, close=0.0, even=0, lap=0.0, lies=False):
    """Work apron hanging from the belt. Of somebody who `squats` it falls between his knees; on the thighs it would go through his belly.
    `close`: how far its lower part falls back to the legs; what hangs plumb stands up like a roof when the wearer lies on his back.
    `even`: rounds that take the steps out of its fall, for a long apron over a robe that swells and shrinks below it.
    `lies`: every point goes with the robe below it, so that it bends with the thighs; for somebody who walks and kneels in a long robe.
    `lap`: share of its hem that goes with the thighs, each side with its own and the middle with both; the rest stays with the hips."""
    x, v = np.meshgrid(np.linspace(-half, half, cols), np.linspace(0, 1, rows), indexing="ij")
    y = np.empty_like(x)
    for i in range(cols):
        for j in range(rows):
            hit = tree.ray_cast(Vector((x[i, j], -0.6, top - length * v[i, j])), Vector((0, 1, 0)))[0]
            y[i, j] = hit[1] if hit else np.nan
    if close:                                       # the legs alone: between them a ray meets nothing
        legs = np.broadcast_to(np.nanmin(y, axis=0, keepdims=True), y.shape)
    y = np.where(np.isfinite(y), y, np.nanmin(y, axis=1, keepdims=True))
    y = np.minimum.accumulate(y, axis=1)           # it hangs clear of what bulges above
    if close:
        y = np.minimum(y + (np.maximum(legs, y) - y) * close * smoothstep(0.05, 0.75, v), legs)
    for _ in range(even):
        y[:, 1:-1] = np.minimum((y[:, :-2] + 2 * y[:, 1:-1] + y[:, 2:]) / 4, legs[:, 1:-1])
        y[:, -1] = np.minimum(2 * y[:, -2] - y[:, -3], legs[:, -1])
        y[1:-1] = (y[:-2] + 2 * y[1:-1] + y[2:]) / 4
    for _ in range(4):
        y[1:-1] = np.minimum(y[1:-1], (y[:-2] + 2 * y[1:-1] + y[2:]) / 4)
    G = np.stack([x, y - 0.010 - 0.006 * v * (1 + noise(np.stack([x * 22, 0 * x, v], -1), 1.0, 5)), top - length * v], -1)
    uv = np.stack([x, v * length], -1) / TILES[layout(mat)]
    first = len(asset.V)
    plate(asset, G, 0.0080 if close else 0.0035, uv, mat, np.broadcast_to([0.0, -1.0, 0.0], G.shape), tone=np.clip(0.45 + 0.3 * fbm(G, 9.0, 3, 5), 0, 1), dirt=np.clip(0.25 + 0.5 * fbm(G, 6.0, 4, 8) + 0.3 * v, 0, 0.85))
    press(asset, first)
    if squats:
        asset.held_by = dict(pelvis=1.0)
        asset.hold[first] = np.ones(len(asset.V[first]))
    if lies:
        asset.laid[first] = 0.120
    if lap:
        asset.given[first] = lap_weights(asset.V[first], top, length, half, lap)


def lap_weights(V, top, length, half, lap):
    share = lap * smoothstep(0.02, 0.75, (top - V[:, 2]) / length)
    left = smoothstep(-0.75 * half, 0.75 * half, V[:, 0])
    return {None: 0 * share, "pelvis": 1 - share, "thigh_l": share * left, "thigh_r": share * (1 - left)}


def limb_grid(surface, a, b, u, m, span=(0.0, 2 * math.pi), front=(0, -1, 0), reach=0.10):
    """Points on the skin around the limb a-b: rows along u, columns over `span` around it, angle 0 is `front`. Returns grid and outward."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    along = unit(b - a)
    e1 = unit(np.asarray(front, float) - along * np.dot(front, along))
    e2 = np.cross(along, e1)
    th = np.linspace(*span, m)
    way = np.cos(th)[:, None] * e1 + np.sin(th)[:, None] * e2
    G = []
    for f in u:
        c = a + (b - a) * f
        row = []
        for d in way:
            hit = surface.tree.ray_cast(Vector(c + d * reach), Vector(-d), reach)[0]
            row.append(np.array(hit) if hit else c + d * reach * 0.5)
        G.append(row)
    G = np.array(G)
    for _ in range(2):
        G[1:-1] = (G[:-2] + 2 * G[1:-1] + G[2:]) / 4
    return G, np.broadcast_to(way[None], G.shape)


def tied_sleeves(asset, tree, mat="Linen", width=0.026):
    """The cord that holds the sleeves back at work crosses between the shoulder blades."""
    for s in (-1, 1):
        band(asset, tree, [(0, 0.125, 1.245), (s * 0.075, 0.110, 1.320), (s * 0.125, 0.030, 1.385), (s * 0.140, -0.045, 1.345), (s * 0.160, -0.075, 1.240), (s * 0.185, -0.020, 1.170), (s * 0.140, 0.075, 1.180), (0, 0.125, 1.245)],
             width, mat, 0.007, 0.004, 3, 5, key=s, smooth=3, ripple=0.001)


def towel(asset, tree, mat="HempPale"):
    """A strip of cotton slung around the neck, both ends in front, folded once along its length."""
    for k, (inset, lift, tone) in enumerate(((0.0, 0.010, 0.35), (0.020, 0.018, 0.55))):
        path = [(0.092, -0.150, 1.130 + 0.02 * k), (0.090, -0.142, 1.235), (0.096, -0.095, 1.340), (0.094 - inset / 2, -0.030, 1.400), (0.066, 0.052, 1.428), (0.0, 0.088, 1.434 - inset / 2),
                (-0.066, 0.052, 1.428), (-0.094 + inset / 2, -0.030, 1.400), (-0.100, -0.095, 1.340), (-0.098, -0.142, 1.250), (-0.102, -0.148, 1.165 + 0.025 * k)]
        band(asset, tree, path, 0.074 - inset, mat, lift, 0.0045, 7, 5, key=("towel", k), tone=tone, smooth=5, ripple=0.007)


def hakama(asset, surface, J, V, mat, top=0.985, hem=0.078, tone=0.5, pleats=5, fork=0.0):
    """Wide trousers in deep pleats that hang from the waist to the ankle and close to a skirt when the wearer stands.
    `fork`: height at which the legs part. The gusset of a real one reaches nearly to the knee; without it there is a step below the belly."""
    t = np.linspace(0, 2 * math.pi, 40, endpoint=False)
    bm = bmesh.new()
    closed_loft(bm, [torso_ring(V, z, ease, t) for z, ease in ((0.80, 0.046), (0.86, 0.036), (0.91, 0.028), (0.96, 0.022), (1.01, 0.020))])
    for side in "lr":
        hip, knee, ankle = J[f"{side}-upper-leg"], J[f"{side}-knee"], J[f"{side}-ankle"]
        floor = ankle * [1, 1, 0] + [0, 0, hem - 0.02]
        pts = np.array([hip + [0, 0, -0.01], hip + (knee - hip) * 0.30, hip + (knee - hip) * 0.65, knee, knee + (floor - knee) * 0.5, floor])
        closed_loft(bm, limb_rings(pts, np.array([0.108, 0.124, 0.134, 0.142, 0.152, 0.160]), 28))
    if fork:
        z = np.linspace(0.90, fork, 7)
        belly = torso_ring(V, 0.80, 0.046, t)                          # straight down from the belly and the seat
        middle, deep = (belly[:, 1].min() + belly[:, 1].max()) / 2, np.ptp(belly[:, 1]) / 2 * np.interp(z, [fork, 0.60, 0.80, 0.90], [0.78, 0.96, 1.0, 0.90])
        wide = np.interp(z, [fork, 0.60, 0.80, 0.90], [0.060, 0.105, 0.150, 0.150])
        closed_loft(bm, [np.stack([w * np.cos(t), middle + g * np.sign(np.sin(t)) * np.abs(np.sin(t)) ** 0.7, 0 * t + h], -1) for h, w, g in zip(z, wide, deep)][::-1])
    me = fuse(bm, asset.pick(0.0095, 0.0145), 9)
    trim(me, lambda P: (P[:, 2] > top) | (P[:, 2] < hem))
    even_edges(me)
    P = surface.push_out(coords(me), 0.020)
    N = np.empty(len(P) * 3)
    me.vertices.foreach_get("normal", N)
    N = N.reshape(-1, 3)
    f = np.clip((top - P[:, 2]) / (top - hem), 0, 1)
    wide = 0.150 + 0.155 * f ** 0.8                                     # half the width of the cloth at this height
    facing = smoothstep(0.35, 0.75, np.abs(N[:, 1]))
    phase = (P[:, 0] / wide) * pleats / 2 + 0.25
    saw = phase - np.floor(phase)                                       # a fold lies over the next one: slow rise, sharp fall
    saw = np.where(saw < 0.82, saw / 0.82, (1 - saw) / 0.18)
    sway = noise(P * [9, 9, 2.2], 1.0, 11)
    P = P + N * ((0.006 + 0.026 * f ** 0.6) * (saw - 0.45) * facing + 0.010 * f * sway + 0.0025 * noise(P * [30, 30, 7], 1.0, 12))[:, None]
    P = surface.push_out(P, 0.008)
    me.vertices.foreach_set("co", P.ravel())
    me.update()
    me.shade_smooth()
    first = len(asset.V)
    add_cloth(asset, me, mat, lambda P: (P[:, 1] < -0.004).astype(float), 0.004, lambda P: np.clip(0.55 * smoothstep(0.30, 0.07, P[:, 2]) + 0.22 * fbm(P, 5.0, 4, 8) + 0.03, 0, 0.8), tone)
    press(asset, first)
    return me


def stiff_vest(asset, tree, mat, waist=0.985, wing=0.268, tone=0.45, neck=1.47, sewn=False, cut=0.0):
    """Kataginu: a sleeveless over-garment of starched hemp. Its shoulders stand out like wings and the pleats run together at the waist.
    `neck`: what is higher than this is no shoulder any more; lower for somebody whose neck is broad at the bottom. `sewn`: the front goes on
    below the back, so that nobody looks between them from above, and narrow wings lie on the shoulder up to their tips. `cut`: half the width to
    which the armhole is cut out in front, at once below the shoulder; the arm of somebody who holds his hands together goes through wide wings."""
    nu, nv = asset.pick(17, 13, 7), asset.pick(23, 15, 8)
    u, v = np.meshgrid(np.linspace(0, 1, nu), np.linspace(0, 1, nv), indexing="ij")
    with asset.rigid(spine_03=0.75, spine_02=0.25):
        for s in (-1, 1):
            for front in (True, False):
                sign = -1.0 if front else 1.0
                near, far = (0.074, 0.012) if front else (0.0, 0.0)
                tip = wing if not (cut and front) else cut + (wing - cut) * smoothstep(0.075, 0.0, v)
                x = (near + (tip - near) * u) * (1 - v ** 0.80) + (far + (0.110 - far) * u) * v ** 0.80
                z = (1.418 - 0.050 * u ** 1.7) * (1 - v) + (waist - 0.012) * v
                if not front:
                    z = z + 0.012 * (1 - u) ** 2 * (1 - v)
                y = np.full(x.shape, np.nan)
                for i in range(nu):
                    for j in range(nv):
                        if x[i, j] < 0.172:         # beside the trunk the cloth is free
                            hit = tree.ray_cast(Vector((s * x[i, j], 0.6 * sign, z[i, j])), Vector((0, -sign, 0)))[0]
                            if hit is not None:
                                y[i, j] = hit[1]
                for j in range(nv):
                    good = np.isfinite(y[:, j])
                    if good.any():
                        y[:, j] = np.interp(np.arange(nu), np.nonzero(good)[0], y[good, j])
                for j in range(nv):
                    if not np.isfinite(y[0, j]):
                        y[:, j] = y[:, j + 1] if j + 1 < nv and np.isfinite(y[0, j + 1]) else -0.02
                body = y.copy()
                out = y * sign                      # distance to the front or the back
                for _ in range(10):                 # starched cloth spans hollows
                    out[1:-1] = np.maximum(out[1:-1], (out[:-2] + out[2:]) / 2)
                    out[:, 1:-1] = np.maximum(out[:, 1:-1], (out[:, :-2] + out[:, 2:]) / 2)
                ridge = -0.024 * sign
                if not front:                       # the back is cut out around the neck
                    ridge = np.maximum(ridge, np.sqrt(np.maximum(0.094 ** 2 - x ** 2, 0)) - 0.012)
                fall = smoothstep(0.0, 0.16, v)
                out = np.where(x > 0.150, out * (1 - 0.35 * smoothstep(0.150, wing, x)), out)
                y = sign * (ridge * (1 - fall) + (out + 0.010) * fall)
                y = np.where(v < 0.02, sign * ridge, y)
                # Across the shoulder the straight line would run through the muscle beside the neck: it lies on the robe there.
                for i in range(nu):
                    for j in range(nv):
                        if x[i, j] < (0.195 if sewn and wing < 0.195 else 0.172) and v[i, j] < 0.30:
                            top = tree.ray_cast(Vector((s * x[i, j], y[i, j], 1.60)), Vector((0, 0, -1)))[0]
                            if top is not None and top[2] < neck:
                                z[i, j] = max(z[i, j], top[2] + 0.013 * (1 - v[i, j] / 0.30))
                for _ in range(3):
                    rise = z.copy()
                    rise[1:-1] = np.maximum(rise[1:-1], (z[:-2] + z[2:]) / 2)
                    z = rise
                if sewn and front:
                    y[:, 0], z[:, 0] = y[:, 0] + 0.016, z[:, 0] - 0.005
                pleat = u * 4.0
                fold = pleat - np.floor(pleat)
                depth = 0.0045 * np.where(fold < 0.8, fold / 0.8, (1 - fold) / 0.2) * smoothstep(0.04, 0.3, v)
                G = np.stack([s * x, y + sign * depth, z], -1)
                uv = np.stack([x, (1 - v) * 0.44], -1) / TILES[layout(mat)]
                plate(asset, G, 0.0042, uv, mat, np.broadcast_to([0.0, sign, 0.25], G.shape), tone=np.clip(tone + 0.30 * (fold > 0.82) - 0.18 * (fold < 0.10) + 0.15 * fbm(G, 9.0, 3, 4), 0, 1), dirt=np.clip(0.10 * fbm(G, 7.0, 3, 5), 0, 0.2))
                if front:                            # a folded band along the inner edge
                    g = np.linspace(-0.5, 0.5, 4)[:, None] * 0.034
                    edge = G[0][None] + np.array([s * 1.0, 0, 0]) * (g[..., None] + 0.012) + np.array([0, -0.0065, 0])
                    plate(asset, edge, 0.004, np.stack(np.broadcast_arrays(g, np.linspace(0, 0.44, nv)[None]), -1) / TILES[layout(mat)], mat, np.broadcast_to([0.0, -1.0, 0.2], edge.shape), tone=0.30)


def writing_case(asset, mat="Copper"):
    """Yatate: a small ink pot with a long hollow handle for the brush, pushed through the belt at the right hip."""
    with asset.rigid(pelvis=0.6, spine_01=0.4):
        tube(asset, [(-0.098, -0.172, 1.012), (-0.128, -0.160, 0.990), (-0.158, -0.138, 0.966)], [0.0080, 0.0072, 0.0078], mat, "handle", 10, tone=0.4)
        V, F = cube_sphere(5)
        asset.add(np.asarray(V) * [0.019, 0.017, 0.016] + [-0.086, -0.178, 1.024], F, box_uv(np.asarray(V) * 0.02, F, mat), mat, tone=0.5)
        tube(asset, [(-0.158, -0.138, 0.966), (-0.176, -0.122, 0.950)], [0.0042, 0.0036], "BambooPale", "brush", 7, tone=0.4)


def short_sword(asset, tails=True, at=(0.105, -0.215, 1.035), lies=(62, -16)):
    """A sheathed short sword through the belt at the left hip, edge upwards. `tails`: the ends of its cord hang free, which on this side of the
    sheath is up; they need something to lie on. `at` is where its guard is and `lies` how far it is turned to the back and tilted: with his hands
    folded before him a man has to wear it further back, or the handle goes through his wrist."""
    import assets_props

    def sheath(part):
        assets_props.katana_saya(part, tails=False)

    with asset.rigid(pelvis=0.75, spine_01=0.25):
        turn = turned(("x", 180), ("z", lies[0]), ("x", lies[1]))
        for part in (assets_props.katana, assets_props.katana_saya if tails else sheath):
            borrow(asset, part, np.array(at), turn, scale=(0.60, 0.88, 0.88), detail=1)


# Armour ----------------------------------------------------------------------------------------------------------------
class Shell:
    """Outline of a cuirass around the waist point: a rounded box that widens towards the chest."""

    def __init__(self, wide=1.0, deep=1.0, chest=0.0):
        self.wide, self.deep, self.chest = wide, deep, chest

    def at(self, z, t, out=0.0):
        z, t = np.broadcast_arrays(np.asarray(z, float), np.asarray(t, float))
        f = np.clip(z / 0.36, 0, 1)
        rx = (0.178 + 0.026 * np.sin(math.pi * f * 0.62)) * self.wide + out
        ry = (0.126 + 0.030 * np.sin(math.pi * f * 0.72) * (1 + (0.12 + self.chest) * np.maximum(0, -np.sin(t)))) * self.deep + out
        c, s = np.cos(t), np.sin(t)
        k = (np.abs(c) ** 2.45 + np.abs(s) ** 2.45) ** (-1 / 2.45)
        return np.stack([rx * k * c, ry * k * s, z], -1) + WAIST

    @staticmethod
    def top(t):
        return 0.300 + 0.062 * np.cos(2 * t) ** 2 * (np.abs(np.sin(t)) > 0.5) - 0.085 * np.exp(-(np.cos(t) ** 2 - 1) ** 2 / 0.06)

    def radial(self, P):
        """Distance of the points P outside (+) or inside (-) the shell, and their height above the waist."""
        t, z = np.arctan2(P[:, 1] - WAIST[1], P[:, 0]), P[:, 2] - WAIST[2]
        rim = np.linalg.norm((self.at(z, t) - WAIST)[:, :2], axis=1)
        return np.hypot(P[:, 0], P[:, 1] - WAIST[1]) - rim, z, t


def chips(G, seed, edge=0.0, amount=1.0):
    """Where lacquer has come off: in patches and along edges. From 1.6 on it has stood in the rain for years: there it is dull and worn thin all over,
    and no fresh wood shows, which on plates of few points would be bright flat polygons."""
    return np.clip(amount * (1.5 * fbm(G, 20.0, 4, seed) - 0.62 + 0.6 * edge), 0, 1 if amount < 1.6 else 0.655)


def laced(asset, surf, rows, mat, lace, key, across=7, cords=4, dense=False, overlap=0.24, lift=0.0045, thickness=0.0032, chipped=1.0, tone=0.4, edge=0.0):
    """Rows of lacquered plates hanging from each other. surf(u, v, out) gives points, u across and v down, both 0..1.

    `dense` covers the plates with close-set lacing, which gives armour its colour; otherwise pairs of cords show. `edge`: how much brighter
    the last millimetres of every plate are, where cloth and hands have rubbed them for years, and the rust that starts above the lacing.
    """
    u = np.linspace(0, 1, across)[:, None]
    seed = int(rng(asset.name, key).integers(1000))
    size = np.linalg.norm(surf(np.array([[1.0]]), np.array([[0.5]]), 0.0) - surf(np.array([[0.0]]), np.array([[0.5]]), 0.0))
    fall = np.linalg.norm(surf(np.array([[0.5]]), np.array([[1.0]]), 0.0) - surf(np.array([[0.5]]), np.array([[0.0]]), 0.0))

    def out_of(u, v, d):
        return unit(surf(u, v, d + 0.01) - surf(u, v, d - 0.01))

    for k in range(rows):
        v0, v1 = max(0.0, (k - overlap) / rows), (k + 1) / rows
        s = np.array([[0.0, 0.88, 1.0]]) if edge else np.linspace(0, 1, 3)[None]
        v = v0 + (v1 - v0) * s
        rise = lift * (1 - s) + 0.0006
        G = surf(u, v, rise)
        uv = np.stack(np.broadcast_arrays(u * size, v * fall + 0.13 * k), -1) / TILES[layout(mat)]
        if edge:
            light = tone + 0.05 * (k % 2) + edge * (s > 0.95) + 0.10 * noise(G, 16.0, seed + k)
            rust = np.clip(0.34 + 0.55 * fbm(G, 16.0, 3, seed + k) + 0.22 * (s < 0.6) - 0.5 * (s > 0.95), 0, 0.95)
            plate(asset, G, thickness, uv, mat, out_of(u, v, rise), tone=np.clip(light, 0, 1), dirt=rust)
        else:
            plate(asset, G, thickness, uv, mat, out_of(u, v, rise), tone=np.full(G.shape[:2], tone + 0.05 * (k % 2)), dirt=chips(G, seed + k, (s > 0.9) + 0.6 * (np.abs(u - 0.5) > 0.49), chipped))
        if dense:
            n = max(9, int(size / 0.0085) | 1)
            uu = np.linspace(0.015, 0.985, n)[:, None]
            vv = np.linspace((k + 0.02) / rows, (k + 0.74) / rows, 3)[None]
            rib = 0.0011 * (np.arange(n) % 2)[:, None]
            o = np.interp(vv, [v0, v1], [lift, 0.0]) + 0.0032 + rib
            L = surf(uu, vv, o)
            uvl = np.stack(np.broadcast_arrays(uu * size, vv * fall), -1) / TILES[layout(lace)]
            sheet(asset, L, uvl, lace, out_of(uu, vv, o), tone=np.clip(0.35 + 0.35 * (np.arange(n) % 2)[:, None] + 0.35 * fbm(L, 14.0, 3, seed), 0, 1), dirt=np.clip(0.12 + 0.55 * fbm(L, 9.0, 3, seed + 1), 0, 0.8))
        elif k:
            for c in np.linspace(0.5 / cords, 1 - 0.5 / cords, cords):
                for e in (-1, 1):
                    mid = c + e * 0.0065 / size
                    uu = mid + np.array([[-0.0021], [0.0021]]) / size
                    vv = np.array([[(k - 0.46) / rows, (k - 0.02) / rows, (k + 0.30) / rows]])
                    L = surf(uu, vv, np.array([[0.0042, lift + 0.0052, 0.0052]]))
                    sheet(asset, L, np.stack(np.broadcast_arrays(uu * size, vv * fall), -1) / TILES[layout(lace)], lace, out_of(uu, vv, 0.005), tone=0.6, dirt=0.2)


def below_rim(top, low):
    """Runs of columns in which a band that starts at height `low` shows below the edge `top` of the plate, each with one column more on both
    sides, where the band runs out in the edge. Bands that go on above the edge leave thin bright slivers in the armholes."""
    n = len(top) - 1                                        # the last column is the first one again
    seen = top[:-1] > low + 0.004
    if seen.all():
        return [np.arange(n + 1)]
    starts = [i for i in range(n) if seen[i] and not seen[i - 1]]
    runs = []
    for i in starts:
        k = i
        while seen[k % n]:
            k += 1
        runs.append(np.arange(i - 1, k + 1) % n)
    return runs


def iron_band(asset, shell, e, hi, z0, step, mat, k, bulge, rivets, bare, chipped, closed):
    """One band of a riveted breast plate, from its lower edge at the height `z0` up to where the next one covers it; it ends at `hi`, the edge
    of the armhole. The edge is turned in, so that one sees how thick the iron is, and it is the brightest line of the band. Below the next
    band, where rain stays, it rusts. `bare`: the rust is in the mask of what is worn off, on lacquer that mask is the iron itself."""
    z = z0 + np.array([[0.0006, 0.0, 0.0014, 0.0036, 0.0070, 0.52 * step, 0.86 * step, step + 0.0010, step + 0.0100]])
    out = np.array([[0.0004, 0.0046, 0.0052, 0.0047, 0.0036, 0.0036 + bulge, 0.0026 + 0.4 * bulge, 0.0012, 0.0004]])
    j = np.arange(z.shape[1])
    z = np.minimum(z, hi - 0.0004 * (len(j) - 1 - j))
    G = shell.at(z, e, out)
    if closed:
        G[-1] = G[0]
    around = np.stack(np.broadcast_arrays(np.cos(e), np.sin(e), 0 * e), -1) + 0 * G
    way, seed = 0.045 * noise(G, 7.0, 60 + k), 70 + 3 * k
    rubbed = np.clip(0.75 + 0.9 * fbm(G, 9.0, 3, seed), 0, 1)
    edge, joint = np.isin(j, (1, 2, 3))[None] * rubbed, np.isin(j, (7, 8))[None] + 0.55 * (j == 6)[None]
    tone = 0.36 + 0.06 * (k % 2) + way + (0.50 if bare else 0.10) * edge - 0.22 * joint - 0.30 * (j == 0)[None]
    if bare:
        dirt = 0.30 + 0.50 * fbm(G, 12.0, 4, seed + 1) + 0.42 * joint - 0.60 * edge
    else:
        dirt = np.minimum(chips(G, seed + 1, 0.0, chipped), 0.45) + 0.62 * edge * smoothstep(0.45, 0.75, rubbed) + 0.30 * joint * rubbed
    if closed:
        tone[-1], dirt[-1] = tone[0], dirt[0]
    sheet(asset, G, np.stack(np.broadcast_arrays(e * 0.15 + 0.31 * k, z), -1) / TILES[layout(mat)], mat, around, tone=np.clip(tone, 0, 1), dirt=np.clip(dirt, 0, 0.95))
    h = z0 + 0.0125
    for at in 2 * math.pi * (np.arange(rivets) + 0.5) / rivets:
        for turn in (0, 2 * math.pi):
            if e[0, 0] <= at + turn <= e[-1, 0] and np.interp(at + turn, e[:, 0], hi[:, 0]) > h + 0.012:
                rivet(asset, shell.at(np.array(h), np.array(at), 0.0036), np.array([math.cos(at), math.sin(at), 0.0]), 0.0044, mat, 0.80 if bare else 0.50, 0.10 if bare else 0.55)
                break


def rivet(asset, at, out, r, mat, tone, dirt):
    """The round head of a rivet that stands on a plate at `at`."""
    a, b = frame(out)
    t = np.linspace(0, 2 * math.pi, 6, endpoint=False)[:, None]
    ring = np.cos(t) * a + np.sin(t) * b
    R = np.stack([at + ring * r - out * 0.0008, at + ring * r * 0.60 + out * 0.0021])
    uv = np.zeros((1, 6, 4, 2)) + np.array([[0, 0], [0.01, 0], [0.01, 0.01], [0, 0.01]])
    asset.loft(R, uv, mat, caps=(False, True), tone=tone, dirt=dirt)


def laid_cord(asset, P, r, key, mat, sides=6, tone=0.5, dirt=0.2):
    """A cord of two strands along the points `P`, `r` its radius: one tube with a waist that turns, so that it costs no more than a plain one."""
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
    s = np.linspace(0, run[-1], max(4, int(run[-1] / (r * 2.0))))
    P = np.stack([np.interp(s, run, P[:, k]) for k in range(3)], -1)
    _, A, B = sweep_frames(P)
    t = np.linspace(0, 2 * math.pi, sides, endpoint=False)
    waist = 0.74 + 0.26 * np.cos(2 * t)
    w = s[:, None] / (r * 9.0) * 2 * math.pi + t[None]
    R = P[:, None] + (r * waist)[None, :, None] * (np.cos(w)[..., None] * A[:, None] + np.sin(w)[..., None] * B[:, None])
    grid = np.stack(np.broadcast_arrays(np.linspace(0, 0.03, sides + 1)[None], s[:, None]), -1) / TILES[layout(mat)]
    asset.loft(R, quad_uv(grid), mat, tone=np.tile(tone - 0.30 + 0.45 * waist, len(s)), dirt=dirt)


def taut(tree, a, b, r, n=17):
    """A cord pulled tight from `a` to `b` over whatever of `tree` lies below it: it touches only what stands highest."""
    f = np.linspace(0, 1, n)
    P = a + (b - a) * f[:, None]
    for i in range(1, n - 1):
        hit = tree.ray_cast(Vector((P[i, 0], P[i, 1], 1.70)), Vector((0, 0, -1)), 0.60)[0]
        if hit is not None:
            P[i, 2] = max(P[i, 2], hit[2] + r)
    keep = [0]                                              # the upper hull
    for i in range(1, n):
        while len(keep) > 1 and (P[i, 2] - P[keep[-2], 2]) * (f[keep[-1]] - f[keep[-2]]) >= (P[keep[-1], 2] - P[keep[-2], 2]) * (f[i] - f[keep[-2]]):
            keep.pop()
        keep.append(i)
    P[:, 2] = np.interp(f, f[keep], P[keep, 2])
    return P


def carrying_cord(asset, tree, root, hole, edge, end, r, key, mat, tone=0.55):
    """The cord that carries a shoulder plate: out of a hole in its head, over the edge of the head, tight across to the strap of the breast plate,
    and there it is tied; the two ends lie on the strap. `root`, `hole` and `edge` are points in and on the head plate, `end` is above the strap."""
    top = np.array(tree.ray_cast(Vector((end[0], end[1], 1.70)), Vector((0, 0, -1)))[0]) + [0, 0, r]
    lie = taut(tree, edge, top, r)
    laid_cord(asset, np.concatenate([[root, hole], lie]), r, (key, "cord"), mat, tone=tone)
    along = unit((lie[-1] - lie[-3]) * [1, 1, 0])
    side = np.cross([0, 0, 1.0], along)
    q = np.linspace(0, 2 * math.pi, 11)[:, None]
    for k, lean in enumerate((0.5, -0.5)):                  # the knot: two turns that cross
        axis = unit(along + lean * side)
        across = np.cross([0, 0, 1.0], axis)
        tube(asset, top + across * np.cos(q) * r * 2.1 + np.array([0, 0, 1.0]) * (np.sin(q) * r * 1.7 + r * 0.6) + along * r * (k * 1.2 - 0.6), r * 0.92, mat, (key, "knot", k), 6, caps=(False, False), tone=tone + 0.10 * k - 0.05, dirt=0.2)
    for s in (-1, 1):                                       # its ends
        way = unit(along * 0.55 + side * s)
        T = top + way * np.linspace(0.002, 0.026 + 0.004 * s, 7)[:, None]
        for i in range(1, len(T)):
            hit = tree.ray_cast(Vector((T[i, 0], T[i, 1], 1.70)), Vector((0, 0, -1)), 0.60)[0]
            T[i, 2] = hit[2] + r * 0.8 if hit is not None else T[i - 1, 2] - 0.002
        T[0, 2] += r
        laid_cord(asset, T, r * 0.95, (key, "end", s), mat, tone=tone)


def cuirass(asset, shell, mat="LacquerBlack", rows=6, lace="", cols=48, chipped=1.0, straps="Leather", trim=False, bulge=0.0, pairs=0, rivets=0, bare=False):
    """Breast and back plate as horizontal riveted bands, or as laced rows if `lace` names a cloth. `trim`: the bands end at the armholes,
    the shoulder straps are of dull leather, and the lacquer is rubbed through in the middle of no plate: on faces this large such a spot looks like a hole.
    `bulge`: how far each band is hammered out in its middle, in metres; a flat one is a black board on an overcast day. `pairs`: with `trim`, that
    many pairs of cords of `lace` round the body over each joint. `rivets`: with `trim`, that many round each band, and the band is what it is, a
    strip of iron: flat, with a lower edge that stands on the band below it and is rubbed bright; see iron_band(). `bare`: iron without lacquer."""
    if trim and straps == "Leather":
        straps = "LeatherWork"
    t = np.linspace(0, 2 * math.pi, cols + 1)[:, None]
    top = shell.top(t)
    step = 0.363 / rows
    with asset.rigid(spine_02=0.75, spine_03=0.25):
        for k in range(rows):
            v = np.linspace(0, 1, 7 if bulge else 3)[None]
            z0, z1 = k * step - 0.004, (k + 1) * step + 0.006
            swell = bulge * np.sin(math.pi * v)
            z = np.minimum(z0 + (z1 - z0) * v, np.maximum(top, z0 + 0.004 + 0.002 * v))
            if trim:
                for run in below_rim(top[:, 0], z0):
                    e, hi = t[run] + 2 * math.pi * np.cumsum(np.r_[0, np.diff(run) < 0])[:, None], top[run]
                    if rivets:
                        iron_band(asset, shell, e, hi, z0, step, mat, k, bulge, rivets, bare, chipped, len(run) == cols + 1)
                        continue
                    z = np.minimum(z0 + (z1 - z0) * v, hi - 0.0015 * (1 - v))
                    G = shell.at(z, e, 0.0036 * (1 - v) + 0.0008 + swell)
                    if len(run) == cols + 1:
                        G[-1] = G[0]
                    outward = np.stack(np.broadcast_arrays(np.cos(e), np.sin(e), 0 * e), -1) + 0 * G
                    plate(asset, G, 0.0032, np.stack(np.broadcast_arrays(e * 0.15, z), -1) / TILES[layout(mat)], mat, outward, tone=np.full(G.shape[:2], 0.36 + 0.06 * (k % 2)), dirt=np.minimum(chips(G, 30 + k, 1.0 * (v < 0.1), chipped), 0.42))
                if pairs and k:
                    q = np.array([[-0.38, -0.16, 0.02, 0.18, 0.38]])
                    for at in 2 * math.pi * (np.arange(pairs) + 0.5) / pairs:
                        if np.interp(at, t[:, 0], top[:, 0]) > z0 + 0.45 * step:
                            for e in at + np.array([-0.052, 0.052]):
                                ee, zz = e + np.array([[-0.016], [0.016]]), z0 + 0.004 + step * q
                                L = shell.at(zz, ee, 0.0062 + bulge * np.sin(math.pi * np.mod(q, 1.0)) + 0 * ee)
                                sheet(asset, L, np.stack(np.broadcast_arrays(ee * 0.15, zz), -1) / TILES[layout(lace)], lace, np.stack(np.broadcast_arrays(np.cos(ee), np.sin(ee), 0 * ee), -1) + 0 * L, tone=0.6, dirt=0.2)
                continue
            G = shell.at(z, t, 0.0036 * (1 - v) + 0.0008 + swell)
            G[-1] = G[0]
            outward = np.stack(np.broadcast_arrays(np.cos(t), np.sin(t), 0 * t), -1) + 0 * G
            uv = np.stack(np.broadcast_arrays(t * 0.15, z), -1) / TILES[layout(mat)]
            plate(asset, G, 0.0032, uv, mat, outward, tone=np.full(G.shape[:2], 0.36 + 0.06 * (k % 2)), dirt=chips(G, 30 + k, 1.0 * (v < 0.1), chipped))
            if lace:
                n = 121
                tt = np.linspace(0, 2 * math.pi, n)[:, None]
                hi = shell.top(tt)
                vv = np.linspace(0.34, 0.96, 3)[None]
                zz = np.minimum(z0 + (z1 - z0) * vv, np.maximum(hi - 0.004, z0 + 0.004))
                L = shell.at(zz, tt, 0.0046 + 0.0012 * (np.arange(n) % 2)[:, None])
                L[-1] = L[0]
                sheet(asset, L, np.stack(np.broadcast_arrays(tt * 0.17, zz), -1) / TILES[layout(lace)], lace, np.stack(np.broadcast_arrays(np.cos(tt), np.sin(tt), 0 * tt), -1) + 0 * L,
                      tone=np.clip(0.35 + 0.35 * (np.arange(n) % 2)[:, None] + 0.35 * fbm(L, 14.0, 3, k), 0, 1), dirt=np.clip(0.1 + 0.55 * fbm(L, 8.0, 3, k + 9), 0, 0.8))
        rim = shell.at(top[:, 0], t[:, 0], 0.003)
        rim[-1] = rim[0]
        tube(asset, rim, 0.0052, straps, "rim", 6, caps=(False, False), dirt=0.2)
        for s in (-1, 1):
            P = np.array([(s * .108, .128, 1.332), (s * .114, .098, 1.374), (s * .118, .040, 1.402), (s * .118, -.012, 1.406), (s * .115, -.067, 1.389), (s * .109, -.120, 1.363), (s * .104, -.150, 1.354)])
            C = catmull(P, 2)
            w = np.linspace(-0.5, 0.5, 4) * 0.056
            G = np.stack([C[:, None, 0] + w[None], np.broadcast_to(C[:, None, 1], (len(C), len(w))), C[:, None, 2] - 6.0 * (w[None] ** 2)], -1)
            plate(asset, G, 0.007, np.stack(np.broadcast_arrays(w[None], np.linspace(0, .32, len(C))[:, None]), -1) / TILES[layout(straps)], straps, np.broadcast_to([0, 0, 1.0], G.shape), tone=0.4)
            rope(asset, [(s * .104, -.151, 1.356), (s * .101, -.173, 1.347), (s * .099, -.183, 1.326)], 0.004, ("tie", s), "CordIndigo")


def skirt_plates(asset, shell, mat, lace, panels=7, rows=4, length=0.235, dense=False, flare=0.055, chipped=1.0, edge=0.0, follow=0.62):
    """Hanging tassets. Each panel is stiff; the ones over the thighs follow the legs half way, or by the share `follow`: a thigh that rises
    further than its panel comes through it."""
    for q in range(panels):
        mid = FRONT + 2 * math.pi * q / panels
        half = math.pi / panels * 0.92
        lean = abs(math.cos(mid)) ** (1.0 if follow == 0.62 else 0.5) * (follow if math.sin(mid) < 0.3 else 0.30)
        side = "l" if math.cos(mid) > 0 else "r"

        def surf(u, v, out, mid=mid, half=half):
            u, v, out = np.broadcast_arrays(u, v, np.asarray(out, float))
            P = shell.at(0 * v, mid + half * (2 * u - 1), 0.012 + flare * v + out)
            P[..., 2] = WAIST[2] - 0.048 - length * v
            return P
        weights = {"pelvis": 1 - lean, f"thigh_{side}": lean} if lean > 0.05 else {"pelvis": 1.0}
        with asset.rigid(**weights):
            laced(asset, surf, rows, mat, lace, ("skirt", q), across=6, cords=4, dense=dense, chipped=chipped, edge=edge)
        with asset.rigid(pelvis=0.5, spine_01=0.5):          # the cords that carry it
            for c in (-0.7, -0.25, 0.25, 0.7):
                a, b = shell.at(np.array(0.012), np.array(mid + half * c), 0.010), surf(np.array([[0.5 + c / 2]]), np.array([[0.10]]), 0.006)[0, 0]
                tube(asset, [a, (a + b) / 2 * [1.02, 1.02, 1], b], 0.0030, lace, ("carry", q, c), 4, tone=0.6)


def shoulder_plates(asset, J, mat, lace, width=0.21, height=0.21, rows=5, curve=1.25, dense=False, out=0.0, chipped=1.0, start=-0.050, crown=True, tied=None, splay=0.030, swing=0.72, trunk=0.0, edge=0.0, cord=0.0):
    """Large rectangular plates over the upper arms. `tied`: what is worn so far; the cords that carry them end in it, whatever its size.
    `splay`: how far the lower edge stands off, in metres. `swing`: the share of the upper arm; with little of it they stand like wings when the arms hang.
    `trunk`: the share of the chest; the arm turns about itself as it swings, and without this the plate turns with it and hangs by a corner.
    `cord`: radius of the cords that carry them; they are twisted, lie tight on what is `tied` and are knotted on the strap, see carrying_cord()."""
    head = 0.0092 if cord and dense else 0.005              # the lacing of the first row ends below the head plate and does not look through it
    for side, s in (("l", 1), ("r", -1)):
        sh, el = J[f"{side}-shoulder"], J[f"{side}-elbow"]
        a = unit(el - sh)
        up = unit(np.array([0, 0, 1.0]) - a * a[2])
        fore = np.array([0, -1.0, 0])

        def surf(u, v, o, a=a, up=up, sh=sh):
            u, v, o = np.broadcast_arrays(u, v, np.asarray(o, float))
            phi = (u - 0.5) * curve
            r = 0.083 + out + splay * v + o
            across = width / 2 * np.sin(phi) / math.sin(curve / 2)
            depth = (np.cos(phi) - math.cos(curve / 2)) / (1 - math.cos(curve / 2)) * 0.034
            return sh + a * (start + height * v)[..., None] + up * (r - 0.034 + depth)[..., None] + fore * (across + 0.004)[..., None]
        share_of = {f"upperarm_{side}": swing, f"clavicle_{side}": 1 - swing - trunk, **({"spine_03": trunk} if trunk else {})}
        with asset.rigid(**share_of):
            laced(asset, surf, rows, mat, lace, ("sode", side), across=8, cords=4, dense=dense, chipped=chipped, edge=edge)
            if crown:                       # stiff iron head plate that carries it
                u, v = np.linspace(0, 1, 8)[:, None], np.linspace(-0.10, 0.03, 3)[None]
                G = surf(u, v, head)
                plate(asset, G, 0.0055, np.stack(np.broadcast_arrays(u * width, v * height), -1) / 0.7, mat, np.broadcast_to(up, G.shape), tone=0.3, dirt=chips(G, 77, 0.4, chipped))
            for q in (0.3, 0.7):
                p = surf(np.array([[q]]), np.array([[-0.06]]), 0.004)[0, 0]
                n = np.array([s * 0.108, p[1] * 0.6, 1.398])
                if tied is None:
                    rope(asset, [p, (p + n) / 2 + [0, 0, 0.012], n], 0.0042, ("hang", side, q), lace)
        for q in (0.3, 0.7) if cord else ():
            root, hole, brink = (surf(np.array([[q]]), np.array([[v]]), head + o)[0, 0] for v, o in ((-0.050, -0.001), (-0.058, 0.0027 + cord), (-0.103, 0.0027 + cord)))
            end = np.array([s * 0.110, hole[1] * 0.6, 0])
            first = len(asset.V)
            carrying_cord(asset, tied, root, hole, brink, end, cord, ("hang", side, q), lace)
            for k in range(first, len(asset.V)):
                share = np.clip((asset.V[k] - brink)[:, :2] @ (end - brink)[:2] / ((end - brink)[:2] @ (end - brink)[:2]), 0, 1)
                asset.given[k] = {None: 0 * share, f"upperarm_{side}": swing * (1 - share), f"clavicle_{side}": (1 - swing - trunk) * (1 - share), "spine_03": trunk + (1 - trunk) * share}
        for q in (0.3, 0.7) if tied is not None and not cord else ():
            p = surf(np.array([[q]]), np.array([[-0.06]]), 0.004)[0, 0]
            top, over = (np.array(v) for v in tied.ray_cast(Vector((s * 0.108, p[1] * 0.6, 1.60)), Vector((0, 0, -1)))[:2])
            first = len(asset.V)
            rope(asset, [p, (p + top) / 2 + [0, 0, 0.010], top + over * 0.003, top - over * 0.012], 0.0042, ("hang", side, q), lace)
            for k in range(first, len(asset.V)):                # one end goes with the arm, the other with the cuirass
                share = np.clip((asset.V[k] - p) @ (top - p) / ((top - p) @ (top - p)), 0, 1)
                asset.given[k] = {None: 0 * share, f"upperarm_{side}": swing * (1 - share), f"clavicle_{side}": (1 - swing - trunk) * (1 - share), "spine_03": trunk + (1 - trunk) * share}


def arm_guards(asset, surface, J, cloth="HempDyed", mat="LacquerBlack", sides="lr", upper=0.12, splints=5, hand=True, chipped=1.0, blunt=False):
    """Quilted sleeves with iron splints on the forearm and a plate on the back of the hand. `blunt`: the splints begin further below the elbow
    and have round ends; a square one stands out as a spike when the arm is bent."""
    first = len(asset.V)
    for side in sides:
        s = 1 if side == "l" else -1
        el, wr, kn = J[f"{side}-elbow"], J[f"{side}-hand"], J[f"{side}-finger-3-1"]
        sh = J[f"{side}-shoulder"]
        back = unit(np.array([s * 0.75, 0.1, 0.65]))               # the outside of the forearm in the A-pose
        G0, out0 = limb_grid(surface, sh, el, np.linspace(1 - upper / np.linalg.norm(el - sh), 0.97, 5), 17, front=back)
        G1, out1 = limb_grid(surface, el, wr, np.array([0.05, 0.12, 0.20, 0.45, 0.80, 0.90, 1.0]) if blunt else np.linspace(0.06, 1.0, 11), 17, front=back)      # nobody sees the cloth under the splints
        G, out = np.concatenate([G0, G1]), np.concatenate([out0, out1])
        G = G + out * (0.0068 + 0.0022 * noise(G * [18, 18, 18], 1.0, 3) + 0.0014 * np.sin(np.arange(len(G)) * 2.1)[:, None])[..., None]
        G[:, -1] = G[:, 0]
        run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(G.mean(1), axis=0), axis=1))])
        uv = np.stack(np.broadcast_arrays(np.linspace(0, 0.26, 17)[None], run[:, None]), -1) / TILES[layout(cloth)]
        k = len(asset.V)
        dirt = np.clip(0.2 + 0.5 * fbm(G, 9.0, 3, 5), 0, 0.8)
        if blunt:
            sheet(asset, G + 0.0015 * out, uv, cloth, out, tone=0.4, dirt=dirt)
        else:
            plate(asset, G, 0.003, uv, cloth, out, tone=0.4, dirt=dirt)
        asset.kept.update(range(k, len(asset.V)))                  # thinned, an elbow is crumpled paper
        with asset.rigid(**{f"lowerarm_{side}": 1.0}):
            for k in range(splints):
                mid = (k - (splints - 1) / 2) * 0.50
                P, o = limb_grid(surface, el, wr, np.array([0.225, 0.240, 0.42, 0.64, 0.88, 0.895]) if blunt else np.linspace(0.16, 0.90, 5), 3, (mid - 0.17, mid + 0.17), back)
                if blunt:
                    P[[0, -1]] = P[[0, -1], 1:2] + 0.45 * (P[[0, -1]] - P[[0, -1], 1:2])
                P = P + o * (0.0125 + 0.0015 * np.array([0, 1, 0])[None, :])[..., None]
                plate(asset, P, 0.0032, np.stack(np.broadcast_arrays(np.array([0, .01, .02])[None], np.linspace(0, .2, len(P))[:, None]), -1) / 0.7, mat, o, tone=0.4, dirt=chips(P, 5 + k, 0.35, chipped))
            for f in (0.24, 0.56, 0.86):            # straps
                n = 12 if blunt else 17
                P, o = limb_grid(surface, el, wr, np.array([f - 0.012, f + 0.012]), n, front=back)
                P = P + o * 0.0165
                plate(asset, P, 0.002, np.stack(np.broadcast_arrays(np.linspace(0, .2, n)[None], np.array([[0], [.01]])), -1) / 0.27, "Leather", o, tone=0.4, dirt=0.3)
        if hand:
            along = unit(kn - wr)
            over = unit(np.array([s * 0.72, 0.0, 0.70]) - along * np.dot([s * 0.72, 0.0, 0.70], along))
            wide = np.cross(along, over)
            a, b = np.meshgrid(np.linspace(-0.012, 0.088, 6), np.linspace(-0.036, 0.036, 5), indexing="ij")
            P = wr + along * a[..., None] + wide * b[..., None] + over * 0.06
            hits = [surface.tree.ray_cast(Vector(p), Vector(-over), 0.12)[0] for p in P.reshape(-1, 3)]
            d = np.array([np.dot(np.array(h) - wr, over) if h else 0.0 for h in hits]).reshape(a.shape)
            d = np.maximum(d, np.median(d)) + 0.006 - 9.0 * b ** 2
            P = wr + along * a[..., None] + wide * b[..., None] + over * d[..., None]
            with asset.rigid(**{f"hand_{side}": 1.0}):
                plate(asset, P, 0.0032, np.stack([b, a], -1) / 0.7, mat, np.broadcast_to(over, P.shape), tone=0.4, dirt=chips(P, 3, 0.35, chipped))
    press(asset, first)


def shin_guards(asset, surface, J, mat="LacquerBlack", lace="CordIndigo", knee=0.0, chipped=1.0, gap=0.017):
    """Three hinged iron plates in front of each shin; `knee` adds a raised knee plate of that height."""
    for side in "lr":
        a, b = J[f"{side}-knee"], J[f"{side}-ankle"]
        with asset.rigid(**{f"calf_{side}": 1.0}):
            for k, (lo, hi) in enumerate(((-1.45, -0.55), (-0.50, 0.50), (0.55, 1.45))):
                top = 0.075 if k == 1 else 0.13
                P, o = limb_grid(surface, a, b, np.linspace(top - (knee / 0.4 if k == 1 else 0), 0.86, 7), 5, (lo, hi))
                ridge = 0.004 * (k == 1) * (1 - np.abs(np.linspace(-1, 1, 5)))[None]
                P = P + o * (gap + ridge)[..., None]
                plate(asset, P, 0.0036, np.stack(np.broadcast_arrays(np.linspace(0, .07, 5)[None], np.linspace(0, .33, 7)[:, None]), -1) / 0.7, mat, o, tone=0.38, dirt=chips(P, 11 + k, 0.3 * (np.abs(np.linspace(-1, 1, 7))[:, None] > 0.95), chipped))
            for f in (0.26, 0.72):
                P, o = limb_grid(surface, a, b, np.array([f - 0.012, f + 0.012]), 21)
                P = P + o * (gap + 0.005)
                plate(asset, P, 0.002, np.stack(np.broadcast_arrays(np.linspace(0, .3, 21)[None], np.array([[0], [.01]])), -1) / 0.27, lace, o, tone=0.5, dirt=0.4)


def thigh_guards(asset, J, mat, lace, rows=4, dense=False, chipped=1.0, out=0.0, over=None, clear=0.013, edge=0.0):
    """Split armoured apron over the thighs. `over`: what is worn so far; the plates keep `clear` metres off it, and they go with the thigh and
    with nothing else, so that it does not come through them when he crouches."""
    for side, s in (("l", 1), ("r", -1)):
        hip, knee = J[f"{side}-upper-leg"], J[f"{side}-knee"]
        a = unit(knee - hip)
        fore = unit(np.array([0, -1.0, 0]) - a * -a[1])
        wide = np.cross(a, fore) * s

        room = None
        if over is not None:
            uu, vv = np.linspace(0, 1, 15), np.linspace(-0.06, 1.0, 12)
            room = np.zeros((len(uu), len(vv)))
            for i, j in np.ndindex(room.shape):
                phi, at = (uu[i] - 0.38) * 2.3, hip + a * (0.10 + 0.255 * vv[j])
                way = Vector(fore * math.cos(phi) - wide * math.sin(phi))
                far = 0.0
                while (hit := over.ray_cast(Vector(at) + way * (far + 1e-4), way, 0.150 - far)[3]) is not None:
                    far += hit + 1e-4
                room[i, j] = far + clear
            for _ in range(2):                              # a plate is stiff: it lies on what stands out and spans the rest
                room[1:-1] = np.maximum(room[1:-1], (room[:-2] + room[2:]) / 2)
                room[:, 1:-1] = np.maximum(room[:, 1:-1], (room[:, :-2] + room[:, 2:]) / 2)
            for _ in range(3):
                room[1:-1] = (room[:-2] + 2 * room[1:-1] + room[2:]) / 4
                room[:, 1:-1] = (room[:, :-2] + 2 * room[:, 1:-1] + room[:, 2:]) / 4

        def surf(u, v, o, a=a, fore=fore, wide=wide, hip=hip, room=room):
            u, v, o = np.broadcast_arrays(u, v, np.asarray(o, float))
            phi = (u - 0.38) * 2.3
            r = 0.108 + out + 0.012 * v + o
            if room is not None:
                x, y = np.clip(u, 0, 1) * (len(uu) - 1), np.interp(v, vv, np.arange(len(vv)))
                i, j = np.minimum(x.astype(int), len(uu) - 2), np.minimum(y.astype(int), len(vv) - 2)
                x, y = x - i, y - j
                r = np.maximum(r, o + (room[i, j] * (1 - x) + room[i + 1, j] * x) * (1 - y) + (room[i, j + 1] * (1 - x) + room[i + 1, j + 1] * x) * y)
            return hip + a * (0.10 + 0.255 * v)[..., None] + fore * (r * np.cos(phi))[..., None] + wide * (r * np.sin(phi) * -1.0)[..., None]
        with asset.rigid(**({f"thigh_{side}": 0.85, "pelvis": 0.15} if over is None else {f"thigh_{side}": 1.0})):
            laced(asset, surf, rows, mat, lace, ("thigh", side), across=8, cords=4, dense=dense, chipped=chipped, edge=edge)


# Heads: these are built around the player's skull (eyes 1.538 m above the ground) and scaled to other heads ---------------
SKULL = np.array([0.0, -0.030, 1.572])          # middle of a helmet's rim


def bowl(asset, mat, rx=0.106, ry=0.124, H=0.128, plates=16, ridge=0.0022, profile=None, cols=48, rows=9, chipped=1.0, rim=0.0045, tone=0.35):
    """Helmet bowl. `profile(f)` gives (radius share, height share) for f from the crown (0) to the rim (1)."""
    profile = profile or (lambda f: (np.sin(f * math.pi / 2) ** 0.92, np.cos(f * math.pi / 2) ** 0.85))
    t, f = np.linspace(0, 2 * math.pi, cols + 1)[:, None], np.linspace(0.02, 1, rows)[None]
    r, z = profile(f)
    bump = ridge * (np.abs(((t * plates / (2 * math.pi)) % 1) - 0.5) * 2) ** 6 * smoothstep(0.05, 0.3, f)
    G = np.stack(np.broadcast_arrays((rx * r + bump) * np.cos(t), (ry * r + bump) * np.sin(t), H * z), -1) + SKULL
    G[-1] = G[0]
    outward = G - (SKULL - [0, 0, 0.03])
    uv = np.stack(np.broadcast_arrays(t * 0.115, f * 0.2), -1) / TILES[layout(mat)]
    plate(asset, G, 0.0032, uv, mat, outward, tone=np.full(G.shape[:2], tone), dirt=chips(G, 21, 1.0 * (f > 0.95) + 0.5 * (f < 0.1), chipped))
    if rim:
        k = np.linspace(0, 2 * math.pi, 41)
        tube(asset, np.stack([rx * np.cos(k), ry * np.sin(k), 0 * k], -1) + SKULL, rim, mat, "rim", 6, caps=(False, False), dirt=0.45)
    # Padded lining that closes the view into the bowl.
    k, q = np.linspace(0, 2 * math.pi, 25)[:, None], np.array([[1.0, 0.86, 0.4]])
    L = np.stack(np.broadcast_arrays(rx * 0.97 * q * np.cos(k), ry * 0.97 * q * np.sin(k), 0.004 + 0.012 * (1 - q)), -1) + SKULL
    sheet(asset, L, np.stack(np.broadcast_arrays(k * 0.1, q * 0.1), -1) / 0.27, "Hemp", np.broadcast_to([0, 0, -1.0], L.shape), tone=0.2, dirt=0.5)


def visor(asset, mat, rx=0.106, ry=0.124, reach=0.044, span=1.25, drop=0.016, chipped=1.0):
    t, v = np.linspace(FRONT - span, FRONT + span, 17)[:, None], np.linspace(0, 1, 4)[None]
    grow = reach * np.cos((t - FRONT) / span * math.pi / 2) ** 0.6 * v
    G = np.stack(np.broadcast_arrays((rx + 0.5 * grow) * np.cos(t), (ry + grow) * np.sin(t), 0.006 - drop * v ** 1.4 + 0.004 * v), -1) + SKULL
    plate(asset, G, 0.0036, np.stack(np.broadcast_arrays(t * 0.12, v * reach), -1) / 0.7, mat, np.broadcast_to([0, 0, 1.0], G.shape), tone=0.35, dirt=chips(G, 8, 1.0 * (v > 0.9), chipped))


def neck_guard(asset, mat, lace, rows=4, drop=0.135, flare=0.085, span=2.15, rx=0.106, ry=0.124, dense=False, chipped=1.0, wings=0.0, inner=""):
    """Laced plates from temple to temple around the back; `wings` turns their front corners outwards."""
    def surf(u, v, o):
        u, v, o = np.broadcast_arrays(u, v, np.asarray(o, float))
        t = -FRONT + (2 * u - 1) * span
        grow = 0.004 + flare * v ** 0.85 + o
        lifted = 0.030 * v * np.abs(2 * u - 1) ** 4
        return np.stack([(rx + grow) * np.cos(t), (ry + grow) * np.sin(t), 0.002 - drop * v + lifted], -1) + SKULL
    laced(asset, surf, rows, mat, lace, "neck", across=19, cords=11, dense=dense, chipped=chipped)
    if inner:           # dark lining, so that nobody looks through the guard from below
        u, v = np.linspace(0, 1, 19)[:, None], np.linspace(0, 1, 3)[None]
        L = surf(u, v, -0.004)
        sheet(asset, L, np.stack(np.broadcast_arrays(u * 0.6, v * drop), -1) / 0.27, inner, SKULL - [0, 0, 0.06] - L, tone=0.2, dirt=0.4)
    if wings:
        for s in (-1, 1):
            root = surf(np.array([[0.0 if s > 0 else 1.0]]), np.array([[0.02, 0.20, 0.42]]), 0.003)[0]
            v = np.linspace(0, 1, 5)
            curl = np.stack([np.stack([p + [s * wings * math.sin(1.9 * q), wings * (0.9 * q ** 1.6 - 0.25 * q), 0.012 * q] for q in v]) for p in root])
            uv = np.stack(np.broadcast_arrays(v[None] * wings, np.array([[0], [.03], [.06]])), -1) / 0.7
            plate(asset, curl, 0.0036, uv, mat, np.broadcast_to([0, -1.0, 0], curl.shape), tone=0.4, dirt=chips(curl, 14, 0.4, chipped))


def horns(asset, mat="Bone", size=1.0):
    """A pair of ox horns, lashed to the helmet's brow."""
    for s in (-1, 1):
        P = SKULL + catmull(np.array([(0.050, -0.098, 0.045), (0.105, -0.122, 0.052), (0.165 * size, -0.132, 0.092 * size), (0.196 * size, -0.118, 0.165 * size), (0.182 * size, -0.092, 0.240 * size)]) * [s, 1, 1], 5)
        q = np.linspace(0, 1, len(P))
        r = 0.0225 * (1 - 0.90 * q ** 1.25) * (1 + 0.035 * np.sin(q * 60) * (q < 0.7))
        tube(asset, P, r, mat, ("horn", s), 11, tone=0.5, dirt=np.repeat(np.clip(0.85 - 1.6 * q, 0, 0.9), 11), squash=0.86)
        for k in range(3):
            i = 1 + k
            c = frame(P[i + 1] - P[i])
            w = np.linspace(0, 2 * math.pi, 11)
            tube(asset, P[i] + (r[i] + 0.002) * (np.cos(w)[:, None] * c[0] + np.sin(w)[:, None] * c[1]), 0.0034, "Rope", ("bind", s, k), 4, caps=(False, False), uv_rope=True)


def chin_cord(asset, face, mat="Linen", rx=0.098, room=0.0):
    """The cord of a helmet or hat, from its rim past the ear under the jaw. It is drawn tight over `face`, however broad that is;
    under the chin it has a little room, because the skin there moves when he speaks. `room`: metres more, for a hat that several heads wear."""
    middle = SKULL + [0, -0.040, -0.070]
    for s in (-1, 1):
        P = SKULL + catmull(np.array([(s * rx, -0.010, 0.0), (s * 0.084, -0.028, -0.060), (s * 0.058, -0.060, -0.122), (s * 0.018, -0.088, -0.150), (0, -0.094, -0.153)]), asset.pick(6, 4, 1))
        D, far = unit(P - middle), np.linalg.norm(P - middle, axis=1)
        skin = np.zeros(len(P))
        for i in range(len(P)):                     # the outermost skin, for there is a mouth inside
            while True:
                hit = face.tree.ray_cast(Vector(middle + D[i] * (skin[i] + 1e-4)), Vector(D[i]), far[i] + 0.030 - skin[i])
                if hit[0] is None:
                    break
                skin[i] += hit[3] + 1e-4
        q = np.linspace(0, 1, len(P))
        low = np.where(skin > 0, skin, far) + 0.0040 + room + 0.0030 * smoothstep(0.6, 0.95, q)
        r = low.copy()
        r[0] = max(far[0], low[0])                  # tied to the rim
        for _ in range(40):
            Q = middle + D * r[:, None]
            r[1:-1] = np.maximum(low[1:-1], (((Q[:-2] + Q[2:]) / 2 - middle) * D[1:-1]).sum(1))
        P = middle + D * r[:, None]
        P[-1, 0] = 0
        rope(asset, P, 0.0042, ("chin", s), mat, smooth=False, dirt=0.35, tone=0.4)
        rope(asset, P[-1] + np.array([(0, 0, 0), (s * 0.010, -0.010, -0.019), (s * 0.016, -0.008, -0.047)]), 0.0038, ("chinend", s), mat, dirt=0.35, tone=0.4)


def soft_cap(asset, mat="HempBlack", band="Linen"):
    """Black cap of folded cloth, a hand high, bent back and tied on with a white band."""
    n, m = 33, 14
    t, f = np.linspace(0, 2 * math.pi, n)[:, None], np.linspace(0, 1, m)[None]
    bend = 1.9 * f ** 1.6                       # the upper half falls back over the crown
    lean = 0.120 * (1 - np.cos(bend)) * f ** 0.5
    rise = 0.205 * np.sin(np.minimum(bend * 0.62 + 0.55 * f, 1.62)) * f ** 0.35
    rx = 0.098 * (1 - 0.44 * f ** 1.6) * np.sqrt(np.clip(1.0004 - f ** 9, 0, 1))
    ry = 0.118 * (1 - 0.56 * f ** 1.2) * np.sqrt(np.clip(1.0004 - f ** 9, 0, 1))
    G = np.stack(np.broadcast_arrays(rx * np.cos(t), ry * np.sin(t) * np.cos(bend * 0.45) + lean, rise * np.ones_like(t) - ry * np.sin(t) * np.sin(bend * 0.45)), -1) + SKULL
    out = unit(G - (SKULL + np.stack(np.broadcast_arrays(0 * t, lean, 0.8 * rise), -1)))
    ring = np.stack(np.broadcast_arrays(np.cos(t) * 1.3, np.sin(t) * 1.3, 5.5 * f), -1)
    G = G + out * (0.013 * noise(ring, 1.0, 4) * smoothstep(0, 0.2, f) + 0.007 * noise(ring * 2.3, 1.0, 5) * smoothstep(0.1, 0.3, f) + 0.004)[..., None]
    G[-1] = G[0]
    plate(asset, G, 0.003, np.stack(np.broadcast_arrays(t * 0.1, f * 0.28), -1) / TILES[layout(mat)], mat, out, tone=np.clip(0.18 + 0.35 * fbm(G, 12.0, 3, 2), 0, 1), dirt=np.clip(0.02 + 0.2 * fbm(G, 10.0, 3, 7), 0, 0.3))
    q = np.linspace(-0.5, 0.5, 4)[None]
    B = np.stack(np.broadcast_arrays(0.103 * np.cos(t), 0.123 * np.sin(t), 0.018 + 0.030 * q + 0.006 * np.sin(t)), -1) + SKULL
    B[-1] = B[0]
    plate(asset, B, 0.004, np.stack(np.broadcast_arrays(t * 0.1, q * 0.03), -1) / 0.35, band, np.stack(np.broadcast_arrays(np.cos(t), np.sin(t), 0 * t), -1) + 0 * B, tone=0.4, dirt=np.clip(0.25 + 0.4 * fbm(B, 14.0, 3, 5), 0, 0.7))
    for s, l in ((-1, 0.17), (1, 0.13)):
        e = np.linspace(0, 1, 6)[:, None]
        w = np.linspace(-0.5, 0.5, 3)[None] * 0.028
        T = np.stack(np.broadcast_arrays(s * (0.010 + 0.045 * e) + w, 0.126 + 0.030 * np.sin(2.6 * e) + 0.006 * np.sin(5 * e + s), 0.018 - l * e ** 1.2), -1) + SKULL
        plate(asset, T, 0.002, np.stack(np.broadcast_arrays(w, l * e), -1) / 0.35, band, np.broadcast_to([0, 1.0, 0], T.shape), tone=0.45, dirt=0.3)


def sedge_hat(asset, mat="Sedge", radius=0.232, height=0.118, tilt=0.10):
    """Round travelling hat, sewn from strips of sedge that run from the crown to a bamboo rim."""
    n, m = 73, 13
    t, f = np.linspace(0, 2 * math.pi, n)[:, None], np.linspace(0.015, 1, m)[None]
    r = radius * f
    strip = np.abs(((t * 36 / (2 * math.pi)) % 1) - 0.5) * 2
    z = height * (1 - f ** 1.30) - 0.012 * f ** 6 + 0.0016 * strip * smoothstep(0.1, 0.5, f)
    sag = 0.005 * noise(np.stack(np.broadcast_arrays(np.cos(t) * 1.6, np.sin(t) * 1.6, 0 * f), -1), 1.0, 6) * f ** 2
    G = np.stack(np.broadcast_arrays(r * np.cos(t), r * np.sin(t), z + sag), -1)
    G[-1] = G[0]
    turn = np.array([[1, 0, 0], [0, math.cos(tilt), -math.sin(tilt)], [0, math.sin(tilt), math.cos(tilt)]])
    at = SKULL + [0, 0.004, 0.046]
    uv = np.stack(np.broadcast_arrays(t * 0.40, f * radius * 1.4), -1) / TILES[layout(mat)]
    age = np.clip(0.30 + 0.45 * fbm(G, 9.0, 4, 3) + 0.25 * f, 0, 0.8)
    plate(asset, G @ turn.T + at, 0.0032, uv, mat, G + [0, 0, 0.2], tone=np.clip(0.42 + 0.30 * strip + 0.25 * fbm(G, 14.0, 3, 8), 0, 1), dirt=age)
    k = np.linspace(0, 2 * math.pi, 61)
    tube(asset, np.stack([radius * np.cos(k), radius * np.sin(k), 0 * k - 0.012], -1) @ turn.T + at, 0.0042, "BambooPale", "rim", 6, caps=(False, False), dirt=0.45)
    for q in (0.30, 0.52, 0.74):                 # rows of stitching
        z = height * (1 - q ** 1.30) + 0.0024
        tube(asset, np.stack([radius * q * np.cos(k), radius * q * np.sin(k), z + 0 * k], -1) @ turn.T + at, 0.0011, "Rope", ("sewn", q), 4, caps=(False, False), dirt=0.5)
    tube(asset, np.stack([0.094 * np.cos(k[::3]), 0.108 * np.sin(k[::3]), 0 * k[::3]], -1) + SKULL + [0, -0.004, 0.008], 0.010, "Hemp", "pad", 6, caps=(False, False), dirt=0.4)


def head_cloth(asset, face, mat="HempDyed", front=17.0, back=-14.0, tied=False, fit=1.0):
    """A cotton cloth laid over the crown and knotted at the nape. `front` and `back` are the angles of its edge seen from the middle of the head.
    `tied`: closed at the crown, folded over at the brow, with creases that run to a knot one can see; otherwise it is as smooth as a cap.
    `fit`: smaller than 1 for a narrow head, on which it would stand off like the rim of a helmet."""
    c = np.array([0.0, -0.015, 1.547])
    n, m = (73, 19) if tied else (49, 12)
    t, f = np.linspace(0, 2 * math.pi, n), np.linspace(0, 1, m)
    ahead = (1 - np.sin(t)) / 2                 # 1 over the brow, 0 at the nape
    low = np.radians(back + (front - back) * smoothstep(0.10, 0.80, ahead))
    D = np.array([[(math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)) for a, e in zip(t, math.pi / 2 - f_ * (math.pi / 2 - low))] for f_ in np.maximum(f, 0.0015 if tied else 0.015)])
    egg = np.linalg.norm(D * [1 / 0.0885, 1 / 0.1085, 1 / 0.1060], axis=-1)
    ring = np.stack(np.broadcast_arrays(np.cos(t)[None], np.sin(t)[None], 0 * f[:, None]), -1)
    fold = noise(ring * 4.2 + np.array([0, 0, 1.4]) * f[:, None, None], 1.0, 6)
    pull = np.maximum(0, noise(np.stack(np.broadcast_arrays(np.cos(t)[None] * 1.2, 9.0 * f[:, None] - 5.0 * np.sin(t)[None], np.sign(np.cos(t))[None] * 2.0), -1), 1.0, 9))       # creases that run to the knot
    skull = np.linalg.norm(face.cast(c, D.reshape(-1, 3)) - c, axis=1).reshape(egg.shape)
    skull = np.where(D[..., 2] > -0.02, skull, 1 / egg)                             # below that the rays meet ears and neck
    hair = 0.0030 + 0.0065 * smoothstep(-0.85, -0.2, D[..., 1])
    r = np.maximum(fit / egg, skull) + hair + (0.0045 * fold + 0.0060 * pull) * smoothstep(0.15, 0.6, f)[:, None]
    if tied:
        nape = unit(np.array([0.0, 0.94, -0.34]))
        side = np.cross(nape, [1.0, 0, 0])
        near = np.arccos(np.clip(D @ nape, -1, 1))              # angle from the knot, and the way round it
        turn = np.arctan2(D @ side, D[..., 0])
        rays = noise(np.stack([np.cos(turn) * 4.6, np.sin(turn) * 4.6, 0.55 * near], -1), 1.0, 12)
        cross = noise(np.stack([D[..., 0] * 1.6, 7.5 * D[..., 2] + 3.0 * D[..., 1], 0 * near], -1), 1.0, 13)
        crease = np.sign(rays) * np.abs(rays) ** 0.7
        band = smoothstep(0.70, 0.735, f)[:, None] * smoothstep(0.35, 0.60, ahead)[None]                # the edge turned over twice above the brow
        fold = 0.8 * crease
        r = np.maximum(1 / egg, skull) + hair + 0.0016 + 0.0062 * np.maximum(crease, -0.4) * smoothstep(0.25, 0.9, near) * smoothstep(2.6, 1.7, near) + 0.0030 * cross * (1 - band) + 0.0034 * band
    G = c + D * r[..., None]
    G[:, -1] = G[:, 0]
    G = G.transpose(1, 0, 2)
    out = D.transpose(1, 0, 2)
    uv = np.stack(np.broadcast_arrays(t[:, None] * 0.10, f[None] * 0.17), -1) / TILES[layout(mat)]
    plate(asset, G, 0.0028, uv, mat, out, tone=np.clip(0.45 + 0.5 * (fold + pull).T, 0, 1), dirt=np.clip(0.22 + 0.45 * fbm(G, 14.0, 3, 5) + 0.35 * smoothstep(0.8, 1.0, f)[None], 0, 0.85))
    hem = G[:, -1] + out[:, -1] * 0.0012
    tube(asset, hem, 0.0030, mat, "hem", 6, caps=(False, False), tone=0.6, dirt=0.5)
    k = int(np.argmin(np.abs(t - math.pi / 2)))
    at = G[k, -1] + [0, 0.010, 0]
    V, F = cube_sphere(5)
    if tied:                                                    # an overhand knot: two strands wound round each other
        at = at + [0, 0.006, 0.004]
        for s in (-1, 1):
            q = np.linspace(0, 1, 13)
            P = np.stack([s * (-0.026 + 0.052 * q), 0.004 + s * 0.007 * np.cos(math.pi * q) + 0.009 * np.sin(math.pi * q), -0.010 * np.cos(math.pi * q) * s * 0.5 + 0.007 * np.sin(2 * math.pi * q)], -1) + at
            tube(asset, P, 0.0098 * np.interp(q, [0, 0.3, 0.7, 1], [0.7, 1.05, 1.05, 0.7]), mat, ("knot", s), 9, squash=0.8, tone=0.5 + 0.1 * s, dirt=0.35)
        at = at + [0, 0.004, -0.004]
    else:
        asset.add(np.asarray(V) * [0.017, 0.012, 0.012] + at, F, box_uv(np.asarray(V) * 0.02, F, mat), mat, tone=0.4, dirt=0.4)
    for s, l in ((-1, 0.115), (1, 0.090)):
        e = np.linspace(0, 1, 8)[:, None]
        w = np.linspace(-0.5, 0.5, 5)[None] * (0.018 + 0.034 * e)
        T = np.stack(np.broadcast_arrays(s * (0.006 + 0.034 * e) + w, 0.010 + 0.020 * np.sin(2.4 * e) + 0.0035 * np.sin(w * 240 + 3 * e), -l * e ** 1.15), -1) + at
        plate(asset, T, 0.0022, np.stack(np.broadcast_arrays(w, l * e), -1) / TILES[layout(mat)], mat, np.broadcast_to([0, 1.0, 0], T.shape), tone=0.45, dirt=0.4)


def hood(asset, surface, J, mat="ClothPale", shoulder=1.285, hem="", chin=(0.45, 0.80)):
    """A nun's white hood: close around the face, falling over the shoulders. `surface` is the skin, dressed below the neck.

    With `hem` it is a workman's: cut straight over the brow and sewn over there with that leather. `chin`: from which angle
    beside the middle, in radians, it begins to stand off the jaw, and from which it does so fully; heavy jowls need it nearer."""
    c = np.array([0.0, J["l-eye"][1] + 0.085, J["l-eye"][2]])
    tilt = np.radians([89, 73, 57, 43, 32, 21, 8, -5, -18])
    window = np.array([0, 0, 0, 0, 0.14, 0.72, 0.98, 1.02, 0.94])
    if hem:
        tilt, window = np.radians([89, 73, 57, 43, 33, 28, 10, -5, -18]), np.array([0, 0, 0, 0, 0, 0.62, 0.90, 0.98, 0.94])
    n = 41
    head = surface.points[surface.points[:, 2] > 1.40] - c
    far = np.linalg.norm(head, axis=1)
    head = head / far[:, None]
    rows, away = [], []
    for e, w in zip(tilt, window):
        t = np.linspace(FRONT + w, FRONT + 2 * math.pi - w, n)
        D = np.stack([math.cos(e) * np.cos(t), math.cos(e) * np.sin(t), np.full(n, math.sin(e))], -1)
        r = np.array([far[head @ d > math.cos(math.radians(11))].max(initial=0.080) for d in D])      # cloth spans over the ears
        rows.append(c + D * np.clip(r + 0.012, 0.095, 0.160)[:, None])
        away.append(D)
    base = np.array(rows[-1])
    for k, z in enumerate(np.linspace(base[:, 2].mean() - 0.022, shoulder, 8)):
        f = (k + 1) / 8
        w = 0.94 * (1 - smoothstep(0.0, 0.42, f)) + 0.02
        t = np.linspace(FRONT + w, FRONT + 2 * math.pi - w, n)
        D = np.stack([np.cos(t), np.sin(t), 0 * t], -1)
        grow = smoothstep(0.15, 1.0, f)
        P = np.array([0, -0.004 + 0.0 * f, z]) + D * np.stack([0.092 + 0.098 * grow, 0.098 + 0.050 * grow, 0 * grow + 1])[None]
        q, nq = surface.nearest(P)
        P = P + nq * np.maximum(0, 0.014 + 0.004 * f - ((P - q) * nq).sum(1))[:, None]
        rows.append(P)
        away.append(D)
    G, away = np.array(rows), np.array(away)
    for _ in range(2):
        G[1:-1] = (G[:-2] + 2 * G[1:-1] + G[2:]) / 4
        G[:, 1:-1] = (G[:, :-2] + 2 * G[:, 1:-1] + G[:, 2:]) / 4
    if hem:                                     # sewn shut above the brow, and nowhere inside the jaw
        G[:5, 0] = G[:5, -1] = (G[:5, 0] + G[:5, -1]) / 2
        lack = np.zeros(G.shape[:2])
        for k in range(5, 13):
            q, nq = surface.nearest(G[k])
            lack[k] = np.clip((0.010 - ((G[k] - q) * nq).sum(1)) / np.maximum((away[k] * nq).sum(1), 0.5), 0, 0.03)
        # Beside the jaw it stands off, but it closes under the chin and not in front of it.
        front = np.abs(np.arctan2(G[..., 0] - c[0], c[1] - G[..., 1]))
        lack *= np.maximum(smoothstep(*chin, front), (np.arange(len(G)) < 8)[:, None])
        for _ in range(3):
            lack[1:-1] = (lack[:-2] + 2 * np.maximum(lack[1:-1], (lack[:-2] + lack[2:]) / 2) + lack[2:]) / 4
        G += away * lack[..., None]
    f = np.linspace(0, 1, len(G))[:, None]
    t = np.linspace(0, 2 * math.pi, n)[None]
    fold = noise(np.stack(np.broadcast_arrays(np.cos(t) * 3.4, np.sin(t) * 3.4, 1.6 * f), -1), 1.0, 6)
    first = len(asset.V)
    G = G + away * (0.013 * fold * smoothstep(0.42, 0.85, f) + 0.003 * noise(G, 30.0, 2))[..., None]
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(G.mean(1), axis=0), axis=1))])[:, None]
    plate(asset, G, 0.0030, np.stack(np.broadcast_arrays(t * 0.12, run), -1) / TILES[layout(mat)], mat, away, tone=np.clip(0.5 + 0.6 * fold * smoothstep(0.42, 0.85, f), 0, 1), dirt=np.clip(0.05 + 0.35 * fbm(G, 6.0, 3, 4), 0, 0.5))
    press(asset, first)
    if hem:
        # Around the face in one go: up his left side from the chin, over the brow, down the right.
        edge = np.concatenate([G[4:13, 0][::-1], G[4:13, -1]]) + np.concatenate([away[4:13, 0][::-1], away[4:13, -1]]) * 0.002
        tube(asset, catmull(edge, asset.pick(5, 3, 2)), 0.0052, hem, "hoodhem", asset.pick(8, 6, 4), squash=0.7, tone=0.4, dirt=0.35)
    return G


def pelt(asset, tree, shell, mat="FurBrown", count=2600, low=1.10, key="pelt"):
    """Bear skin across the shoulders and the back: a hide under dense tufts."""
    r = rng(asset.name, key)
    n, m = 41, 9
    t = np.linspace(FRONT + 0.62, FRONT + 2 * math.pi - 0.62, n)
    G, N = [], []
    for k in range(m):
        f = k / (m - 1)
        z = 1.402 - (0.10 + (1.402 - low) * 0.9 * (0.55 + 0.45 * np.sin(np.linspace(0, math.pi, n)) ** 0.7)) * f ** 1.1
        rad = np.stack([0.085 + 0.175 * f ** 0.62, 0.080 + 0.085 * f ** 0.75], 0)
        P = np.stack([rad[0] * np.cos(t), rad[1] * np.sin(t) - 0.004, z], -1)
        hit = [tree.find_nearest(Vector(p)) for p in P]
        q, nq = np.array([h[0] for h in hit]), np.array([h[1] for h in hit])
        P = P + nq * np.maximum(0, 0.022 - ((P - q) * nq).sum(1))[:, None]
        far, height, _ = shell.radial(P)                # over the back plate, not through it
        wide = np.hypot(P[:, 0], P[:, 1] - WAIST[1])
        out = np.where(height < 0.40, np.maximum(0, 0.020 - far), 0)
        P[:, :2] = WAIST[:2] + (P[:, :2] - WAIST[:2]) * (1 + out / np.maximum(wide, 1e-6))[:, None]
        G.append(P)
        N.append(unit(nq + np.stack([np.cos(t), np.sin(t), 0.2 + 0 * t], -1)))
    G, N = np.array(G), np.array(N)
    for _ in range(2):
        G[1:-1] = (G[:-2] + 2 * G[1:-1] + G[2:]) / 4
    plate(asset, G, 0.008, np.stack(np.meshgrid(np.linspace(0, .4, m), np.linspace(0, 1.2, n), indexing="ij"), -1) / 0.27, "Leather", N, tone=0.2)
    i, j, a, b = r.integers(0, m - 1, count), r.integers(0, n - 1, count), r.random(count)[:, None], r.random(count)[:, None]
    P = (G[i, j] * (1 - a) + G[i + 1, j] * a) * (1 - b) + (G[i, j + 1] * (1 - a) + G[i + 1, j + 1] * a) * b
    away = N[i, j]
    down = unit(G[i + 1, j] - G[i, j] + 1e-6)
    lock = noise(P, 24.0, 5)[:, None]
    way = away * r.uniform(0.35, 0.75, (count, 1)) + down * 0.95 + r.normal(0, 0.16, (count, 3)) + np.cross(away, down) * lock * 0.7
    blades(asset, P + away * 0.003, way, r.uniform(0.032, 0.066, count) * np.where(i == m - 2, 1.35, 1.0), r.uniform(0.0055, 0.0105, count), mat, key, 0.25, 1, tone=np.clip(0.45 + 0.45 * lock[:, 0] + r.normal(0, .12, count), 0, 1))
    return G


def borrow(asset, function, move, turn=np.eye(3), scale=1.0, detail=1, own=""):
    """Put a piece of the weapon and armour kit on the figure. `turn` rotates, `own` puts a prefix before its material names."""
    part = Asset(asset.name + function.__name__, detail)
    function(part)
    base = asset.count
    for V, mask in zip(part.V, part.mask):
        asset.V.append((V * np.asarray(scale)) @ np.asarray(turn, float).T + move)
        asset.mask.append(mask)
        asset.piece.append(np.full(len(V), asset._part, np.int32))
    names = [own + name for name in part.mats]
    for name in names:
        if name not in asset.mats:
            asset.mats.append(name)
    asset.faces += [tuple(i + base for i in f) for f in part.faces]
    asset.uv += part.uv
    asset.mat += [asset.mats.index(names[k]) for k in part.mat]
    asset.count += part.count


def turned(*steps):
    """Rotation matrix from (axis letter, degrees) steps, applied from left to right."""
    M = np.eye(3)
    for axis, degrees in steps:
        c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
        M = np.array(dict(x=[[1, 0, 0], [0, c, -s], [0, s, c]], y=[[c, 0, s], [0, 1, 0], [-s, 0, c]], z=[[c, -s, 0], [s, c, 0], [0, 0, 1]])[axis]) @ M
    return M


def tuck(asset, first, shell, cut, depth=0.008, bound=False):
    """Press cloth that was added since piece `first` under the cuirass, and drop what nobody can see any more.

    `bound`: what lies under the plate also moves with it, otherwise it comes through the lacquer when the wearer bends or turns. More of it is
    kept beside the armholes, where a pulled-back arm opens the view to the chest."""
    hidden = []
    for k, V in enumerate(asset.V):
        if k < first:
            hidden.append(np.zeros(len(V), bool))
            continue
        d, z, t = shell.radial(V)
        body = np.abs(V[:, 0]) < 0.235
        inside = body & (z > -0.05) & (z < shell.top(t) + 0.02)
        ease = depth + 0.004 * smoothstep(0.0, 0.04, z)
        over = np.where(inside, np.maximum(0, d + ease), 0.0) * smoothstep(0.235, 0.195, np.abs(V[:, 0]))
        beside = asset.pattern[k][0] + ((cut.half - 0.316) if bound else 0.0) if k in asset.pattern else None      # the seam of a narrow jacket lies on the shoulder
        if beside is not None:          # fades out towards the armhole: the sleeve stays outside
            over = over * smoothstep(0.02, -0.05, beside)
        r = np.hypot(V[:, 0], V[:, 1] - WAIST[1])
        V[:, :2] = WAIST[:2] + (V[:, :2] - WAIST[:2]) * ((r - over) / np.maximum(r, 1e-6))[:, None]
        gone = body & (z > 0.03) & (z < shell.top(t) - 0.035) & (d - over < -0.002)
        if beside is not None:          # the trunk ends at the depth of the sleeve, or its side seam hangs from a raised arm
            down = asset.pattern[k][1]
            gone = gone & (beside < (np.where(z > 0.12, -0.18, -0.09) if bound else -0.09)) | (asset.pattern[k][0] < 0.002) & (down > cut.sleeve + 0.002) & (z > 0.03)
        if bound:
            asset.held_by = dict(spine_02=0.75, spine_03=0.25)          # as the cuirass
            under = smoothstep(0.0, 0.05, z) * smoothstep(0.015, -0.030, z - shell.top(t)) * (d - over < 0.004)
            asset.hold[k] = under * (smoothstep(-0.02, -0.075, beside) if beside is not None else smoothstep(0.185, 0.125, np.abs(V[:, 0])))
        hidden.append(gone)
    drop_faces(asset, np.concatenate(hidden))


def under_belt(asset, first, shell, depth=0.007):
    """The robe between the lower edge of the cuirass and the sash, all round. tuck() leaves the seams at both sides alone because of the
    sleeves above them, and there a fold of the robe comes out over the sash."""
    for V in asset.V[first:]:
        d, z, _ = shell.radial(V)
        over = np.maximum(0, d + depth) * smoothstep(-0.075, -0.040, z) * smoothstep(0.10, 0.06, z) * (np.abs(V[:, 0]) < 0.235)
        r = np.hypot(V[:, 0], V[:, 1] - WAIST[1])
        V[:, :2] = WAIST[:2] + (V[:, :2] - WAIST[:2]) * ((r - over) / np.maximum(r, 1e-6))[:, None]


def under_vest(asset, first, edge=0.030):
    """The robe below a stiff vest, which was added from piece `first` on. The vest follows the spine and the robe the shoulder
    blades, so with hanging arms the robe would come through. Where the vest lies over it, the robe goes with the vest."""
    ends = np.cumsum([len(V) for V in asset.V])
    begin = ends[first - 1]
    tree = BVHTree.FromPolygons(np.concatenate(asset.V).tolist(), [f for f in asset.faces if f[0] >= begin])
    ring = [(0, 0)] + [(edge * k * math.cos(t), edge * k * math.sin(t)) for k in (0.5, 1.0) for t in np.arange(8) * math.pi / 4]
    asset.held_by = dict(spine_03=0.75, spine_02=0.25)
    for k, V in enumerate(asset.V[:first]):
        share = np.zeros(len(V))
        for i in np.nonzero((V[:, 2] > 1.02) & (np.abs(V[:, 0]) < 0.19))[0]:
            way = Vector((0, 1 if V[i, 1] > WAIST[1] else -1, 0))
            share[i] = np.mean([tree.ray_cast(Vector((V[i, 0] + x, V[i, 1] - 0.02 * way[1], V[i, 2] + z)), way, 0.075)[0] is not None for x, z in ring])
        share = smoothstep(0.25, 0.80, share)
        V[:, 1] -= 0.005 * share * np.sign(V[:, 1] - WAIST[1])
        asset.hold[k] = share * smoothstep(0.185, 0.125, np.abs(V[:, 0]))


def give_way(asset, first, surface, gap=0.004, ring=0.013, near=0.026, least=0.003):
    """Where a coat or a vest (added from piece `first` on) lies over the robe, the robe stays inside it, also a finger's breadth beyond the
    edge. Otherwise the two surfaces cross there and the edge looks torn. All layers of the robe sink together, but none into the skin: so much
    of the way to it is `least` kept. With his hands folded the chest moves by some millimetres against the robe, and pale cloth shows every one."""
    ends = np.cumsum([0, *(len(V) for V in asset.V)])
    robe, over = np.concatenate(asset.V[:first]), np.concatenate(asset.V[first:])
    tree = BVHTree.FromPolygons(np.concatenate(asset.V).tolist(), [f for f in asset.faces if f[0] >= ends[first]])
    ids = np.nonzero(((robe > over.min(0) - 0.05) & (robe < over.max(0) + 0.05)).all(1) & (robe[:, 2] > 1.05))[0]
    P = robe[ids]
    Q, N = surface.nearest(P)
    deep, places = np.zeros(len(P)), KDTree(len(P))
    for i, (p, n) in enumerate(zip(P, N)):
        places.insert(p, i)
        a = unit(np.cross(n, [0.3, 0.5, 0.8]))
        b = np.cross(n, a)
        for k in range(9):
            off = 0 * n if k == 0 else ring * (math.cos(k * math.pi / 4) * a + math.sin(k * math.pi / 4) * b)
            t = tree.ray_cast(Vector(p + off - 0.030 * n), Vector(n), 0.030 + gap)[3]
            if t is not None:
                deep[i] = max(deep[i], 0.030 + gap - t)
    places.balance()
    down = np.array([max(deep[j] * (1 - (d / near) ** 2) for _, j, d in places.find_range(p, near)) for p in P])
    high = ((P - Q) * N).sum(1)
    left = np.maximum(high - down, np.minimum(high, least + 0.25 * np.maximum(high - least, 0)))
    robe[ids] = P - N * (high - left)[:, None]
    for k in range(first):
        asset.V[k][:] = robe[ends[k]:ends[k + 1]]


def gather_sleeve(asset, first, surface, J, side, start, tailored, clear=False):
    """The sleeve ends in the arm guard: it narrows towards `start` and what would lie inside the guard is cut off.
    `clear`: the whole sleeve gets a gap to the arm, so that no skin has to stay below it and comes through when the arm goes back."""
    s = 1 if side == "l" else -1
    sh, el, wr = (J[f"{side}-{k}"] for k in ("shoulder", "elbow", "hand"))
    upper, lower = unit(el - sh), unit(wr - el)
    P, near = surface.points, np.inf
    for a, b in ((sh, el), (el, wr)):
        t = np.clip((P - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)
        near = np.minimum(near, np.linalg.norm(P - a - t[:, None] * (b - a), axis=1))
    bare = (near < 0.085) & ((P - sh) @ upper > 0.03)           # a deep sleeve is nearer to the hip than to the arm
    arm = BVHTree.FromPolygons(P.tolist(), [f for f in surface.faces if all(bare[i] for i in f)])
    gone = []
    for k, V in enumerate(asset.V):
        cut = np.zeros(len(V), bool)
        if k >= first and k in asset.pattern:
            a = np.where((V - el) @ lower > 0, (V - el) @ lower, np.minimum(0, (V - el) @ upper))
            beyond = np.where(V[:, 0] * s > 0, asset.pattern[k][0], -1.0)
            mine = smoothstep(0.0, 0.04, beyond)       # not the trunk beside the arm
            w = smoothstep(start - tailored.gather, start - 0.006, a) * mine
            pull = np.nonzero(w > 0)[0]
            if len(pull):
                found = [arm.find_nearest(Vector(p))[:2] for p in V[pull]]
                q, n = np.array([f[0] for f in found]), np.array([f[1] for f in found])
                keep = 0.0045 + 0.0022 * noise(V[pull], 34.0, 8)
                V[pull] = V[pull] * (1 - w[pull, None]) + (q + n * keep[:, None]) * w[pull, None]
            cut = (beyond > 0.01) & (a > start + 0.020)
            near = np.nonzero((beyond > -0.10) & ((V - sh) @ upper > 0.03) & ~cut)[0] if clear else []
            if len(near):
                found = [arm.find_nearest(Vector(p))[:2] for p in V[near]]
                q, n = np.array([f[0] for f in found]), np.array([f[1] for f in found])
                V[near] += n * np.clip(0.0055 - ((V[near] - q) * n).sum(1), 0, 0.03)[:, None]
        gone.append(cut)
    drop_faces(asset, np.concatenate(gone))


def drop_faces(asset, hidden):
    """Remove the faces whose corners are all marked."""
    keep = np.array([not all(hidden[i] for i in f) for f in asset.faces])
    loops = np.repeat(keep, [len(f) for f in asset.faces])
    asset.uv = [np.concatenate(asset.uv)[loops]]
    asset.mat = [m for m, k in zip(asset.mat, keep) if k]
    asset.faces = [f for f, k in zip(asset.faces, keep) if k]
