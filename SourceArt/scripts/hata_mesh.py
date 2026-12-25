"""Geometry kit for the Hatanashi art scripts. Metres, Z up, +X is an asset's forward or length axis.

Every asset function is called once per detail level (0 is the render mesh, 1 and 2 are LODs). Random values
come from rng(key), never from a shared stream, so that all levels describe the same object.

Vertex colour "Mask": R = ground dirt, G = moss, B = tone variation per piece (0.5 is neutral).
"""
import contextlib
import hashlib
import math

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

import hata_fbx

KEN = 1.82          # one structural bay
Z = np.array([0.0, 0.0, 1.0])

# Plank and culm centres in the wood textures, so that one timber never shows the gap between two planks.
STRIPS = {
    "WoodGrey": dict(axis=1, tile=1.6, edges=[0.001, 0.1226, 0.2417, 0.3496, 0.4585, 0.5601, 0.6631, 0.7754, 0.8828, 0.9995]),
    "WoodDark": dict(axis=0, tile=2.0, edges=[0.0366, 0.1143, 0.1919, 0.2695, 0.3457, 0.4229, 0.499, 0.5757, 0.6528, 0.73, 0.8071, 0.8838, 0.96]),
    "Bamboo": dict(axis=1, tile=0.9, edges=[0.0762, 0.1187, 0.1611, 0.2026, 0.2427, 0.2871, 0.3252, 0.3667, 0.4082, 0.4507, 0.4932, 0.5371, 0.5767, 0.6157, 0.6616, 0.7007, 0.7437, 0.7876, 0.8271, 0.8667, 0.9111]),
}
TILES = {"ThatchWeathered": 1.82, "ThatchCut": 0.91, "Stone": 1.4, "MudWall": 1.3, "PlasterAged": 1.8, "BarkZelkova": 1.4,
         "IronForged": 0.6, "IronRust": 0.9, "SteelBlade": 0.5, "Lacquer": 0.7, "Hemp": 0.27, "Linen": 0.35,
         "LinenIndigo": 0.27, "Rope": 0.12, "MudWet": 1.3, "GrassWithered": 2.0, "GroundBurnt": 1.4, "PaddySoil": 1.3}
# Materials that reuse another material's texture layout.
LAYOUT = {"WoodCharred": "WoodDark", "WoodHandle": "WoodDark", "WoodPale": "WoodGrey", "BambooPale": "Bamboo",
          "ThatchSooty": "ThatchCut", "StrawGold": "ThatchCut", "StrawWet": "ThatchCut", "LeafAutumn": "GrassWithered", "PlumeSusuki": "GrassWithered", "ClothRed": "Linen",
          "LacquerBlack": "Lacquer", "LacquerHat": "Lacquer", "Leather": "Hemp", "LeatherSmoked": "PlasterAged", "LeatherWork": "Lacquer", "HempPale": "Hemp", "HempDyed": "Hemp", "CordIndigo": "LinenIndigo", "StoneMossy": "Stone",
          "Embers": "IronRust", "Brass": "SteelBlade", "WoodOak": "WoodDark", "WoodOakDark": "WoodDark", "ClayPot": "PlasterAged", "PaperGlued": "PlasterAged", "MatchCord": "Rope", "MatchGlow": "IronRust", "Ash": "PlasterAged", "Powder": "MudWall", "RayskinWhite": "Linen", "Copper": "SteelBlade", "BarkCedar": "BarkZelkova", "LacquerRed": "Lacquer", "LacquerBrown": "Lacquer",
          "BambooGreen": "Bamboo", "LeafBamboo": "GrassWithered", "PlumeReed": "GrassWithered", "Paper": "Linen", "Feather": "Linen", "ClayBaked": "MudWall",
          "LacquerRedOld": "Lacquer", "LacquerRedPale": "Lacquer", "LacquerBare": "Lacquer", "IronBare": "IronForged", "HempWhite": "Hemp", "ThreadRed": "Linen",
          "DrumHide": "PlasterAged", "ClothBanner": "Linen", "ClothBannerDown": "Linen", "PaperStrips": "Linen",
          "StoneFresh": "Stone", "Bone": "PlasterAged", "FruitPersimmon": "PlasterAged", "ClothOchre": "Linen", "ClothRust": "Linen", "ClothGrey": "Linen",
          "ClothBlack": "Linen", "ClothPale": "Linen", "ClothMoss": "Hemp", "ClothBrown": "Hemp", "ClothFadedRed": "Linen", "ClothPlum": "Linen", "LaceMadder": "Linen", "HempBlack": "Hemp",
          "ClothAsh": "Linen", "ClothUmber": "Linen", "ClothSlate": "Hemp", "ClothLeaf": "Hemp", "ClothMustard": "Linen", "ClothSoot": "Hemp", "Sedge": "ThatchCut",
          "ClothMist": "Linen", "SleevePale": "Linen", "SleeveDark": "Linen", "HempBleached": "Hemp", "ThreadHemp": "Hemp",
          "ClothNight": "Linen", "ClothLead": "Linen", "Gourd": "PlasterAged", "ClothBannerBlack": "Linen", "ClothBannerBlackDown": "Linen", "InkBanner": "PlasterAged", "InkBannerDown": "PlasterAged", "RiceBoiled": "PlasterAged"}


def layout(mat):
    return LAYOUT.get(mat, LAYOUT.get(mat.removeprefix("Mask"), mat.removeprefix("Mask")))


def rng(*key):
    return np.random.default_rng(int.from_bytes(hashlib.md5(repr(key).encode()).digest()[:8], "little"))


def smoothstep(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def _lattice(ix, iy, iz, seed):
    h = (ix * 0x8DA6B343 + iy * 0xD8163841 + iz * 0xCB1AB31F + seed * 0x9E3779B1) & 0xFFFFFFFF
    h = ((h ^ (h >> 15)) * 0x2C1B3C6D) & 0xFFFFFFFF
    h = ((h ^ (h >> 12)) * 0x297A2D39) & 0xFFFFFFFF
    return h ^ (h >> 15)


def noise(P, freq=1.0, seed=0):
    """Gradient noise in about -1..1 for an (..., 3) array."""
    P = np.asarray(P, float) * freq
    base = np.floor(P).astype(np.int64)
    f = P - base
    w = f * f * f * (f * (f * 6 - 15) + 10)
    total = np.zeros(P.shape[:-1])
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                h = _lattice(base[..., 0] + dx, base[..., 1] + dy, base[..., 2] + dz, seed)
                gx, gy, gz = ((h & 1023) / 511.5 - 1, ((h >> 10) & 1023) / 511.5 - 1, ((h >> 20) & 1023) / 511.5 - 1)
                dot = gx * (f[..., 0] - dx) + gy * (f[..., 1] - dy) + gz * (f[..., 2] - dz)
                total += dot * (w[..., 0] if dx else 1 - w[..., 0]) * (w[..., 1] if dy else 1 - w[..., 1]) * (w[..., 2] if dz else 1 - w[..., 2])
    return np.clip(total * 1.4, -1, 1)


def fbm(P, freq=1.0, octaves=3, seed=0):
    total, amp = 0.0, 1.0
    for k in range(octaves):
        total = total + amp * noise(P, freq * 2 ** k, seed + k * 17)
        amp *= 0.5
    return total


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def frame(axis, up=Z):
    """Two unit vectors that complete a right-handed frame (axis, a, b), with b as close to `up` as possible."""
    axis = unit(axis)
    if abs(np.dot(axis, up)) > 0.98:
        up = np.array([1.0, 0.0, 0.0]) if abs(axis[0]) < 0.9 else np.array([0.0, 1.0, 0.0])
    a = unit(np.cross(up, axis))
    return a, np.cross(axis, a)


class Asset:
    """Collects pieces for one object at one detail level."""

    def __init__(self, name, detail):
        self.name, self.detail = name, detail
        self.V, self.faces, self.uv, self.mat, self.mask, self.count = [], [], [], [], [], 0
        self.mats, self.ucx = [], []
        self.pieces, self.piece = [None], []         # rigid parts of a dressed figure: bone weights per part, part per vertex
        self._part = 0
        self.skin, self.garments = None, []          # the body below the clothes, and the first piece of every garment
        self.pattern = {}                            # piece of a jacket -> distance of its points from the side seam and from the shoulder line
        self.hang = {}                               # piece -> share (0..1) of its points that hangs from the trunk, not from the arm
        self.bag = {}                                # piece -> places on the arm that its points hang from, and the share (0..1) of each point that does; -1: see off_the_arm()
        self.hold, self.held_by = {}, {}             # piece -> share (0..1) of its points that goes with these bones, because something stiff lies on it
        self.laid = {}                               # piece -> from how far away it takes the weights of the garment below it, where that is more than usual; -1: from none
        self.given = {}                              # piece -> bone -> weight of each of its points, for cloth that no rule above moves well; a bone None: the share that keeps what it has
        self.sewn = {}                               # piece -> how far it stands off the garment that it is sewn on
        self.soft = {}                               # piece -> normals of its points, where the shape of the whole counts and not that of a card
        self.sockets = {}                            # name -> place and direction: sockets of the mesh in Unreal, X along the direction
        self.strokes = []                            # single hairs that are painted on the skin: points, widths
        self.kept = set()                            # soft pieces that a body with `firm` does not thin on the first level either
        self.numbered = False                        # every point keeps its number as "Origin". build() drops points of empty faces, and `given` counts without them: one point too far, and a corner of a sleeve hangs on a cord

    @contextlib.contextmanager
    def rigid(self, **weights):
        """Everything added inside moves as one stiff part with these bone weights, e.g. rigid(spine_02=1)."""
        total = sum(weights.values())
        self.pieces.append({bone: w / total for bone, w in weights.items()})
        before, self._part = self._part, len(self.pieces) - 1
        yield
        self._part = before

    def off_the_arm(self, first):
        """What was added since piece `first`, a sash or its ends, touches the bag of a sleeve and yet goes only with the cloth of the trunk."""
        if self.bag:
            for k in range(first, len(self.V)):
                self.hang[k] = np.ones(len(self.V[k]))
                self.bag[k] = np.zeros((len(self.V[k]), 3)), -np.ones(len(self.V[k]))

    def pick(self, *values):
        return values[min(self.detail, len(values) - 1)]

    def thin(self, points, *steps):
        """Indices of every steps[detail]-th point plus the outermost ones, so that a lower level keeps the outline."""
        step = self.pick(*steps)
        if step == 1:
            return np.arange(len(points))
        P = np.asarray(points, float)
        ways = unit(np.array([(x, y, z) for x in (-1, 0, 1) for y in (-1, 0, 1) for z in (-1, 0, 1) if (x, y, z) != (0, 0, 0)]))
        return np.unique(np.r_[np.arange(0, len(P), step), (P @ ways.T).argmax(0)])

    def add(self, V, faces, uv, mat, tone=0.5, dirt=0.0, moss=0.0):
        """faces: list of index sequences; uv: (total loops, 2) in face order."""
        V = np.asarray(V, float).reshape(-1, 3)
        if mat not in self.mats:
            self.mats.append(mat)
        self.V.append(V)
        self.piece.append(np.full(len(V), self._part, np.int32))
        mask = np.empty((len(V), 3))
        mask[:, 0], mask[:, 1], mask[:, 2] = dirt, moss, tone
        self.mask.append(mask)
        self.faces += [tuple(int(i) + self.count for i in f) for f in faces]
        self.uv.append(np.asarray(uv, float).reshape(-1, 2))
        self.mat += [self.mats.index(mat)] * len(faces)
        self.count += len(V)

    def loft(self, R, uvq, mat, caps=(True, True), closed=True, **mask):
        """R: (rings, points, 3), counter-clockwise around the ring axis. uvq: (rings-1, quads, 4, 2)."""
        n, m = R.shape[:2]
        q = m if closed else m - 1
        i, j = np.meshgrid(np.arange(n - 1), np.arange(q), indexing="ij")
        k = (j + 1) % m
        quads = np.stack([i * m + j, i * m + k, (i + 1) * m + k, (i + 1) * m + j], -1).reshape(-1, 4)
        faces, uv = [tuple(f) for f in quads], [np.asarray(uvq, float).reshape(-1, 2)]
        for want, ring, order in ((caps[0], 0, -1), (caps[1], n - 1, 1)):
            if want:
                idx = np.arange(m)[::order]
                P = R[ring][idx]
                a, b = frame(R[-1].mean(0) - R[0].mean(0))
                c = P - P.mean(0)
                info = STRIPS.get(layout(mat))
                size = info["tile"] * 3 if info else TILES.get(layout(mat), 1.0)
                mid = strip_centre(mat, 0) if info else 0.5
                local = np.stack([c @ a, c @ b], -1) / size
                uv.append(local + (np.array([mid, 0.3]) if not info or info["axis"] == 1 else np.array([0.3, mid])))
                faces.append(tuple(ring * m + idx))
        self.add(R, faces, np.concatenate(uv), mat, **mask)

    def ground_dirt(self, height=0.45, strength=1.0, top=0.0):
        for V, mask in zip(self.V, self.mask):
            edge = height * (0.75 + 0.5 * noise(V, 3.0, 5))
            mask[:, 0] = np.maximum(mask[:, 0], strength * smoothstep(edge, top - 0.02, V[:, 2]))

    def weather_moss(self, amount=0.5, freq=1.4, seed=9):
        """Patchy moss; build() later limits it to faces that look up."""
        for V, mask in zip(self.V, self.mask):
            mask[:, 1] = np.maximum(mask[:, 1], amount * smoothstep(0.0, 0.55, fbm(V, freq, 3, seed)))

    def socket(self, name, at, way=(1.0, 0.0, 0.0)):
        self.sockets[name] = np.asarray(at, float), unit(way)

    # Collision ---------------------------------------------------------------------------------------------
    def ucx_box(self, centre, size, matrix=None):
        c, s = np.asarray(centre, float), np.asarray(size, float) / 2
        P = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]) * s
        if matrix is not None:
            P = P @ np.asarray(matrix, float).T
        self.ucx.append(P + c)

    def ucx_hull(self, points):
        self.ucx.append(np.asarray(points, float).reshape(-1, 3))

    def ucx_beam(self, p0, p1, r, sides=8):
        p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
        a, b = frame(p1 - p0)
        t = np.linspace(0, 2 * math.pi, sides, endpoint=False)
        ring = r * (np.cos(t)[:, None] * a + np.sin(t)[:, None] * b)
        self.ucx.append(np.concatenate([p0 + ring, p1 + ring]))

    # Output ------------------------------------------------------------------------------------------------
    def build(self, smooth_angle=50.0):
        me = bpy.data.meshes.new(self.name)
        V = np.concatenate(self.V)
        me.from_pydata(V.tolist(), [], self.faces)
        uv = me.uv_layers.new(name="UVMap")
        uv.data.foreach_set("uv", np.concatenate(self.uv).astype(np.float32).ravel())
        me.polygons.foreach_set("material_index", np.array(self.mat, np.int32))
        for name in self.mats:
            full = "MI_" + name
            me.materials.append(bpy.data.materials.get(full) or bpy.data.materials.new(full))
        mask = np.concatenate(self.mask)
        normals = np.empty(len(V) * 3)
        me.vertices.foreach_get("normal", normals)
        mask[:, 1] *= smoothstep(-0.1, 0.55, normals.reshape(-1, 3)[:, 2])
        colour = me.color_attributes.new("Mask", "BYTE_COLOR", "CORNER")
        loops = np.empty(len(me.loops), np.int32)
        me.loops.foreach_get("vertex_index", loops)
        rgba = np.ones((len(loops), 4), np.float32)
        rgba[:, :3] = np.clip(mask[loops], 0, 1)
        colour.data.foreach_set("color", rgba.ravel())
        if len(self.pieces) > 1:
            me.attributes.new("Piece", "INT", "POINT").data.foreach_set("value", np.concatenate(self.piece))
        if self.hang:
            hang = [self.hang.get(k, np.zeros(len(part))) for k, part in enumerate(self.V)]
            me.attributes.new("Hang", "FLOAT", "POINT").data.foreach_set("value", np.concatenate(hang).astype(np.float32))
        if self.bag:
            bag = [self.bag.get(k, (np.zeros((len(part), 3)), np.zeros(len(part)))) for k, part in enumerate(self.V)]
            me.attributes.new("BagAt", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", np.concatenate([at for at, _ in bag]).astype(np.float32).ravel())
            me.attributes.new("Bag", "FLOAT", "POINT").data.foreach_set("value", np.concatenate([share for _, share in bag]).astype(np.float32))
        if self.hold:
            hold = [self.hold.get(k, np.zeros(len(part))) for k, part in enumerate(self.V)]
            me.attributes.new("Hold", "FLOAT", "POINT").data.foreach_set("value", np.concatenate(hold).astype(np.float32))
        if self.laid:
            laid = [np.full(len(part), self.laid.get(k, 0.0)) for k, part in enumerate(self.V)]
            me.attributes.new("Laid", "FLOAT", "POINT").data.foreach_set("value", np.concatenate(laid).astype(np.float32))
        if self.soft:
            soft = [self.soft.get(k, np.zeros((len(part), 3))) for k, part in enumerate(self.V)]
            me.attributes.new("Soft", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", np.concatenate(soft).astype(np.float32).ravel())
        if self.numbered:
            me.attributes.new("Origin", "INT", "POINT").data.foreach_set("value", np.arange(len(V), dtype=np.int32))
        me.validate()
        bm = bmesh.new()        # points where a ring closes to a tip leave empty faces behind
        bm.from_mesh(me)
        bmesh.ops.dissolve_degenerate(bm, edges=bm.edges[:], dist=1e-6)
        bm.to_mesh(me)
        bm.free()
        me.shade_smooth()
        me.set_sharp_from_angle(angle=math.radians(smooth_angle))
        me.update()
        return me


def strip_centre(mat, index):
    e = STRIPS[layout(mat)]["edges"]
    index %= len(e) - 1
    return (e[index] + e[index + 1]) / 2


def grain_uv(mat, along, across, key):
    """Map metres along the grain and across a face to UVs. `across` is centred on 0 for one face of a piece."""
    r = rng("uv", key)
    along, across = np.broadcast_arrays(np.asarray(along, float), np.asarray(across, float))
    info = STRIPS.get(layout(mat))
    if info is None:
        tile = TILES.get(layout(mat), 1.0)
        return np.stack([across / tile + r.random(), along / tile + r.random()], -1)
    e = info["edges"]
    k = int(r.integers(len(e) - 1))
    half = (e[k + 1] - e[k]) / 2 * 0.88
    # Fold instead of tiling, so that wide pieces stay inside the plank.
    t = across / info["tile"]
    t = np.abs((t + half) % (4 * half) - 2 * half) - half
    u, v = (e[k] + e[k + 1]) / 2 + t, along / info["tile"] + r.random() * 4
    return np.stack([u, v] if info["axis"] == 1 else [v, u], -1)


def quad_uv(grid):
    """Per-loop UVs for loft() from a (rings, points, 2) grid."""
    return np.stack([grid[:-1, :-1], grid[:-1, 1:], grid[1:, 1:], grid[1:, :-1]], 2)


def box_uv(V, quads, mat):
    """Project each face along its dominant axis at real-world scale."""
    tile = TILES.get(layout(mat), 1.0)
    P = np.asarray(V)[np.asarray(quads)]
    n = np.cross(P[:, 1] - P[:, 0], P[:, -1] - P[:, 0])
    axis = np.abs(n).argmax(1)
    pick = np.array([[1, 2], [0, 2], [0, 1]])[axis]
    uv = np.take_along_axis(P, np.repeat(pick[:, None, :], P.shape[1], 1), 2) / tile
    flip = np.sign(np.take_along_axis(n, axis[:, None], 1))[:, :, None]
    uv[..., :1] *= np.where(flip == 0, 1, flip)
    return uv.reshape(-1, 2)


# Pieces ----------------------------------------------------------------------------------------------------
def timber(asset, p0, p1, w, h, mat="WoodGrey", key=0, up=Z, bevel=0.012, wear=0.004, bow=0.006, taper=1.0, twist=0.0,
           seg=0.22, tone=None, **mask):
    """A hewn beam or board from p0 to p1. w is the horizontal size of the section, h the size along `up`."""
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    length = np.linalg.norm(p1 - p0)
    axis = (p1 - p0) / length
    a, b = frame(axis, np.asarray(up, float))
    r = rng(asset.name, key)
    bevel = min(bevel, w * 0.3, h * 0.3)
    per_corner = asset.pick(3, 2, 1)
    pts, side = [], []
    for c, (sx, sy) in enumerate(((1, -1), (1, 1), (-1, 1), (-1, -1))):
        for k in range(per_corner):
            ang = math.radians(-90 + 90 * c + (90 * k / (per_corner - 1) if per_corner > 1 else 45))
            inset = bevel if per_corner > 1 else 0.0
            pts.append((sx * (w / 2 - inset) + inset * math.cos(ang), sy * (h / 2 - inset) + inset * math.sin(ang)))
            # Face j runs from point j to j+1: corner arcs belong to the previous side.
            side.append(c if k < per_corner // 2 else c + 1)
    pts = np.array(pts)
    side = np.array(side) % 4
    inner = max(1, int(round(length / asset.pick(seg, seg * 3, 1e9))))
    s = np.linspace(0, length, inner + 1)
    if asset.detail == 0 and length > 4 * bevel:
        s = np.concatenate([[0], [bevel], s[1:-1], [length - bevel], [length]])
    scale = np.interp(s, [0, length], [1.0, taper])[:, None, None] * np.ones((1, len(pts), 1))
    if asset.detail == 0:
        shrink = 1 - bevel / max(min(w, h), 1e-6)
        scale[[0, -1]] *= shrink
    ang = twist * (s / length - 0.5)
    ca, sa = np.cos(ang)[:, None], np.sin(ang)[:, None]
    x = pts[None, :, 0] * ca - pts[None, :, 1] * sa
    y = pts[None, :, 0] * sa + pts[None, :, 1] * ca
    bend = bow * length * np.sin(math.pi * s / length)
    d1, d2 = r.uniform(-1, 1, 2)
    R = p0 + s[:, None, None] * axis + (x[..., None] * a + y[..., None] * b) * scale
    R = R + (bend[:, None] * d1)[..., None] * a + (bend[:, None] * d2)[..., None] * b
    if asset.detail < 2 and wear > 0:
        n = noise(R + r.uniform(0, 50, 3), 7.0, 3) + 0.6 * noise(R + r.uniform(0, 50, 3), 2.0, 4)
        out = unit(pts)[None, :, 0, None] * a + unit(pts)[None, :, 1, None] * b
        R = R + out * (n * wear)[..., None]
    m = len(pts)
    uvq = np.empty((len(s) - 1, m, 4, 2))
    for f in range(4):
        across = (pts[:, 1] if f % 2 == 0 else -pts[:, 0]) * (1 if f < 2 else -1)
        for j in np.nonzero(side == (f + 1) % 4)[0]:
            jn = (j + 1) % m
            g = grain_uv(mat, s[:, None], np.array([[across[j], across[jn]]]), (asset.name, key, f))
            uvq[:, j] = np.stack([g[:-1, 0], g[:-1, 1], g[1:, 1], g[1:, 0]], 1)
    asset.loft(R, uvq, mat, tone=r.uniform(0.15, 0.85) if tone is None else tone, **mask)


def sweep_frames(path):
    path = np.asarray(path, float)
    tangent = unit(np.gradient(path, axis=0))
    a = frame(tangent[0])[0]
    A = []
    for t in tangent:
        a = unit(a - np.dot(a, t) * t)
        A.append(a)
    A = np.array(A)
    return tangent, A, np.cross(tangent, A)


def tube(asset, path, radius, mat, key=0, sides=12, rough=0.0, caps=(True, True), squash=1.0, tone=None, uv_rope=False, **mask):
    """Round log, branch, rope or shaft along a polyline."""
    path = np.asarray(path, float)
    r = rng(asset.name, key)
    radius = np.broadcast_to(np.asarray(radius, float), (len(path),))
    _, A, B = sweep_frames(path)
    t = np.linspace(0, 2 * math.pi, sides, endpoint=False)
    R = path[:, None] + radius[:, None, None] * (np.cos(t)[None, :, None] * A[:, None] + squash * np.sin(t)[None, :, None] * B[:, None])
    if rough > 0 and asset.detail < 2:
        out = unit(R - path[:, None])
        R = R + out * (rough * fbm(R + r.uniform(0, 50, 3), 3.0, 3, 7))[..., None]
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
    if uv_rope:
        grid = np.stack(np.broadcast_arrays(s[:, None] / (radius.mean() * 14), np.linspace(0, 0.5, sides + 1)[None]), -1)
    else:
        circ = 2 * math.pi * radius.mean()
        k, half = np.arange(sides + 1), sides // 2          # out and back, so that the seam closes for odd counts too
        around = np.where(k <= half, 1 - k / half, (k - half) / (sides - half)) * circ / 2
        grid = grain_uv(mat, s[:, None], around[None], (asset.name, key))
    asset.loft(R, quad_uv(grid), mat, caps=caps, tone=r.uniform(0.15, 0.85) if tone is None else tone, **mask)


def log(asset, p0, p1, r0, r1=None, mat="WoodGrey", key=0, bow=0.015, rough=0.004, seg=0.25, sides=(14, 8, 5), **kw):
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    r1 = r0 if r1 is None else r1
    length = np.linalg.norm(p1 - p0)
    n = max(2, int(length / asset.pick(seg, seg * 2.5, 1e9)) + 1)
    s = np.linspace(0, 1, n)
    a, b = frame(p1 - p0)
    g = rng(asset.name, key, "bow")
    bend = bow * length * (np.sin(math.pi * s)[:, None] * (g.uniform(-1, 1) * a + g.uniform(-1, 1) * b)
                           + 0.4 * np.sin(2 * math.pi * s)[:, None] * (g.uniform(-1, 1) * a + g.uniform(-1, 1) * b))
    tube(asset, p0 + s[:, None] * (p1 - p0) + bend, r0 + s * (r1 - r0), mat, key, asset.pick(*sides), rough, **kw)


def bamboo(asset, p0, p1, r0, r1=None, key=0, node=0.27, bow=0.01, mat="Bamboo", sides=(12, 7, 5), caps=(True, True), **kw):
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    r1 = r0 * 0.85 if r1 is None else r1
    length = np.linalg.norm(p1 - p0)
    g = rng(asset.name, key, "culm")
    s, k = [(0.0, 1.0)], g.uniform(0.3, 1.0) * node
    while k < length - 0.03:
        if asset.detail == 0:
            s += [(k - 0.012, 0.985), (k - 0.004, 1.10), (k, 0.97), (k + 0.005, 1.07), (k + 0.016, 0.985)]
        elif asset.detail == 1:
            s += [(k - 0.008, 1.0), (k, 1.09), (k + 0.012, 1.0)]
        k += node * g.uniform(0.85, 1.15)
    s = np.array(s + [(length, 1.0)])
    t = s[:, 0] / length
    a, b = frame(p1 - p0)
    bend = bow * length * np.sin(math.pi * t)[:, None] * (g.uniform(-1, 1) * a + g.uniform(-1, 1) * b)
    tube(asset, p0 + t[:, None] * (p1 - p0) + bend, (r0 + t * (r1 - r0)) * s[:, 1], mat, key, asset.pick(*sides), 0.0, caps, **kw)


def rope(asset, path, r=0.008, key=0, mat="Rope", smooth=True, **kw):
    path = np.asarray(path, float)
    if smooth and len(path) > 2:
        path = catmull(path, asset.pick(6, 3, 1))
    tube(asset, path, r, mat, key, asset.pick(8, 5, 3), uv_rope=True, **kw)


def lashing(asset, centre, axis, r, turns=4, rope_r=0.006, key=0, tilt=0.0, cross=None):
    """Rope wound around a joint. `cross` adds a second winding on another axis."""
    if asset.detail == 2:
        return
    for k, ax in enumerate([axis] + ([cross] if cross is not None else [])):
        a, b = frame(ax)
        n = turns * asset.pick(12, 7) + 1
        t = np.linspace(0, turns * 2 * math.pi, n)
        adv = np.linspace(-0.5, 0.5, n) * turns * rope_r * 2.0
        wob = 1 + 0.03 * np.sin(t * 1.7 + k)
        P = np.asarray(centre, float) + (r * wob * np.cos(t))[:, None] * a + (r * wob * np.sin(t))[:, None] * b + (adv + tilt * r * np.sin(t))[:, None] * unit(ax)
        tube(asset, P, rope_r, "Rope", (key, k), asset.pick(6, 4), uv_rope=True)


def catmull(P, sub):
    if sub <= 1:
        return P
    Q = np.vstack([2 * P[0] - P[1], P, 2 * P[-1] - P[-2]])
    t = np.linspace(0, 1, sub, endpoint=False)[:, None]
    out = [0.5 * (2 * Q[i] + (Q[i + 1] - Q[i - 1]) * t + (2 * Q[i - 1] - 5 * Q[i] + 4 * Q[i + 1] - Q[i + 2]) * t ** 2
                  + (3 * Q[i] - Q[i - 1] - 3 * Q[i + 1] + Q[i + 2]) * t ** 3) for i in range(1, len(Q) - 2)]
    return np.vstack(out + [P[-1:]])


def cube_sphere(n):
    """Unit sphere from a subdivided cube with shared vertices and outward quads."""
    t = np.tan(np.linspace(-math.pi / 4, math.pi / 4, n + 1))
    V, F = [], []
    for axis in range(3):
        for sign in (-1, 1):
            u, v = np.meshgrid(t, t, indexing="ij")
            P = np.empty((n + 1, n + 1, 3))
            P[..., axis] = sign
            P[..., (axis + 1) % 3], P[..., (axis + 2) % 3] = u, v
            base = sum(len(x) for x in V)
            V.append(P.reshape(-1, 3))
            i, j = np.meshgrid(np.arange(n), np.arange(n), indexing="ij")
            q = np.stack([i * (n + 1) + j, (i + 1) * (n + 1) + j, (i + 1) * (n + 1) + j + 1, i * (n + 1) + j + 1], -1).reshape(-1, 4)
            F.append((q if sign > 0 else q[:, ::-1]) + base)
    V, F = unit(np.concatenate(V)), np.concatenate(F)
    _, first, inverse = np.unique(np.round(V, 5), axis=0, return_index=True, return_inverse=True)
    return V[first], inverse.reshape(-1)[F]


def rock(asset, centre, size, mat="Stone", key=0, res=(12, 6, 3), cuts=9, rough=0.05, rot=0.0, **mask):
    """A boulder: a sphere flattened by random planes, then roughened."""
    V, F = cube_sphere(asset.pick(*res))
    r = rng(asset.name, key, "rock")
    for n in unit(r.normal(size=(cuts, 3))):
        d = V @ n
        h = r.uniform(0.62, 0.9)
        V = V - np.where(d > h, (d - h) * 0.9, 0.0)[:, None] * n
    P = V + r.uniform(0, 90, 3)
    V = V * (1 + rough * fbm(P, 1.6, asset.pick(4, 2, 1), 2))[:, None]
    V = V * np.asarray(size, float) / 2
    c, s = math.cos(rot), math.sin(rot)
    V = np.stack([V[:, 0] * c - V[:, 1] * s, V[:, 0] * s + V[:, 1] * c, V[:, 2]], -1)
    uv = box_uv(V, F, mat) + r.random(2)
    mask.setdefault("tone", r.uniform(0.25, 0.75))
    asset.add(V + np.asarray(centre, float), F, uv, mat, **mask)


def slab(asset, P, thickness, uv, mat, **mask):
    """Give an (n, m, 3) grid a thickness along its own normals: cloth, plates, plaster coats."""
    du, dv = np.gradient(P, axis=0), np.gradient(P, axis=1)
    N = unit(np.cross(du, dv))
    n, m = P.shape[:2]
    top, bottom = P + N * thickness / 2, P - N * thickness / 2
    i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij")
    quad = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1], -1).reshape(-1, 4)
    size = n * m
    loop = np.concatenate([np.arange(m), np.arange(2 * m - 1, size, m), np.arange(size - 2, size - m - 1, -1), np.arange(size - 2 * m, 0, -m)])
    nxt = np.roll(loop, -1)
    rim = np.stack([loop, nxt, nxt + size, loop + size], -1)
    sides = np.concatenate([quad, quad[:, ::-1] + size])
    flat = np.concatenate([uv.reshape(-1, 2)] * 2)
    V = np.concatenate([top.reshape(-1, 3), bottom.reshape(-1, 3)])
    asset.add(V, np.concatenate([sides, rim]), np.concatenate([flat[sides.reshape(-1)], box_uv(V, rim, mat)]), mat, **mask)


def blades(asset, base, direction, length, width, mat, key=0, droop=0.3, seg=1, tone=None, **mask):
    """Many thin tapering strips: loose straw, rice leaves, grass. base, direction: (n, 3)."""
    base, direction = np.asarray(base, float), unit(direction)
    n = len(base)
    r = rng(asset.name, key, "blades")
    side = unit(np.cross(direction, r.normal(size=(n, 3))))
    length, width = np.broadcast_to(length, n), np.broadcast_to(width, n)
    t = np.linspace(0, 1, seg + 1)
    P = base[:, None] + direction[:, None] * (length[:, None] * t)[..., None]
    P[..., 2] -= droop * length[:, None] * t ** 2
    w = (width[:, None] * (1 - 0.85 * t ** 2))[..., None] * side[:, None] / 2
    V = np.stack([P - w, P + w], 2).reshape(-1, 3)
    i, k = np.meshgrid(np.arange(n), np.arange(seg), indexing="ij")
    o = i * (seg + 1) * 2 + k * 2
    F = np.stack([o, o + 1, o + 3, o + 2], -1).reshape(-1, 4)
    u0, v0 = r.random((2, n))
    du = np.maximum(width * 4, 0.01)
    v = v0[:, None] + length[:, None] * t / 0.91
    uv = np.stack([np.stack([np.broadcast_to(u0[:, None], v.shape), v], -1), np.stack([np.broadcast_to((u0 + du)[:, None], v.shape), v], -1)], 2).reshape(-1, 2)
    tones = np.repeat(r.uniform(0.1, 0.9, n) if tone is None else np.broadcast_to(tone, n), (seg + 1) * 2)
    asset.add(V, F, uv[F.reshape(-1)], mat, tone=tones, **mask)


def cards(asset, base, direction, normal, length, width, cell, mat, droop=0.0, seg=1, sheet=2, **mask):
    """Bent rectangles that show one cell each of a sheet x sheet cut-out texture, stem at the bottom. Arrays are (n, 3) or (n,)."""
    base, direction = np.asarray(base, float), unit(direction)
    n = len(base)
    side = unit(np.cross(direction, normal))
    length, width, droop = (np.broadcast_to(v, n) for v in (length, width, droop))
    t = np.linspace(0, 1, seg + 1)
    P = base[:, None] + direction[:, None] * (length[:, None] * t)[..., None]
    P[..., 2] -= (droop * length)[:, None] * t ** 2
    w = (side * (width / 2)[:, None])[:, None]
    V = np.stack([P - w, P + w], 2).reshape(-1, 3)
    i, k = np.meshgrid(np.arange(n), np.arange(seg), indexing="ij")
    o = i * (seg + 1) * 2 + k * 2
    F = np.stack([o, o + 1, o + 3, o + 2], -1).reshape(-1, 4)
    cell = np.asarray(cell)
    u0, v0 = (cell % sheet) / sheet, (cell // sheet) / sheet
    v = v0[:, None] + (0.004 + 0.992 * t) / sheet
    uv = np.stack([np.stack([np.broadcast_to(u0[:, None], v.shape), v], -1), np.stack([np.broadcast_to(u0[:, None] + 1 / sheet, v.shape), v], -1)], 2).reshape(-1, 2)
    each = {k: np.repeat(np.broadcast_to(m, n), (seg + 1) * 2) for k, m in mask.items()}
    asset.add(V, F, uv[F.reshape(-1)], mat, **each)


def from_object(asset, obj, mat, **mask):
    """Bake an evaluated Blender object into the asset with box-projected UVs, then remove the object."""
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    me = evaluated.to_mesh()
    V = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", V)
    V = (np.c_[V.reshape(-1, 3), np.ones(len(me.vertices))] @ np.array(obj.matrix_world).T)[:, :3]
    me.calc_loop_triangles()
    faces = np.empty(len(me.loop_triangles) * 3, np.int32)
    me.loop_triangles.foreach_get("vertices", faces)
    faces = faces.reshape(-1, 3)
    uv = box_uv(V, faces, mat)
    evaluated.to_mesh_clear()
    bpy.data.objects.remove(obj)
    asset.add(V, faces, uv, mat, **mask)


# Assembly and export -----------------------------------------------------------------------------------------
def hull_mesh(name, points):
    bm = bmesh.new()
    for p in points:
        bm.verts.new(p)
    result = bmesh.ops.convex_hull(bm, input=bm.verts)
    junk = {g for g in result["geom_interior"] + result["geom_unused"] if isinstance(g, bmesh.types.BMVert)}
    bmesh.ops.delete(bm, geom=list(junk), context="VERTS")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    return me


def triangles(me):
    return sum(len(p.vertices) - 2 for p in me.polygons)


def clear_scene():
    for block in (bpy.data.objects, bpy.data.meshes):
        for item in list(block):
            block.remove(item)


def export_asset(name, function, folder, levels=3):
    """Build all levels plus UCX_ hulls and write one FBX. Returns facts for the manifest."""
    clear_scene()
    scene = bpy.context.scene
    group = bpy.data.objects.new(name, None)        # Unreal pairs the hulls UCX_<name>_NN with the name of the group
    group["fbx_type"] = "LodGroup"       # the FBX exporter turns this into a real LOD group node
    scene.collection.objects.link(group)
    tris, hulls, me0, sockets = [], [], None, {}
    for detail in range(levels):
        asset = Asset(name, detail)
        function(asset)
        me = asset.build()
        me.name = f"{name}_LOD{detail}"
        obj = bpy.data.objects.new(me.name, me)
        scene.collection.objects.link(obj)
        weighted = obj.modifiers.new("WeightedNormal", "WEIGHTED_NORMAL")
        weighted.keep_sharp = True
        obj.parent = group
        tris.append(triangles(me))
        if detail == 0:
            hulls, me0, materials, sockets = asset.ucx, me, ["MI_" + m for m in asset.mats], asset.sockets
            for label, (at, way) in sockets.items():          # Interchange 5.8 loses them below an LOD group, so people_assets.py makes them from the manifest; in the file they tell the importer of a change
                mark = bpy.data.objects.new("SOCKET_" + label, None)
                mark.parent, mark.location = obj, at
                mark.rotation_mode, mark.rotation_quaternion = "QUATERNION", Vector(way).to_track_quat("X", "Z")
                scene.collection.objects.link(mark)
    for i, points in enumerate(hulls):
        label = f"UCX_{name}_{i + 1:02d}"
        scene.collection.objects.link(bpy.data.objects.new(label, hull_mesh(label, points)))
    V = np.empty(len(me0.vertices) * 3)
    me0.vertices.foreach_get("co", V)
    V = V.reshape(-1, 3)          # in metres; writing the file turns the meshes into centimetres
    hata_fbx.write(folder / f"{name}.fbx", list(scene.objects))
    marks = {label: dict(at_m=[round(float(x), 4) for x in at], way=[round(float(x), 4) for x in way]) for label, (at, way) in sockets.items()}
    return dict(triangles=tris, size_m=[round(float(x), 3) for x in np.ptp(V, axis=0)],
                min_m=[round(float(x), 3) for x in V.min(0)], materials=materials, collision_hulls=len(hulls), **({"sockets": marks} if marks else {}))
