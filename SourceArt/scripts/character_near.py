"""Faces that a talk shows from one metre: what `near=True` in Looks adds to character_head.py and character_face.py.

The man stays the same man: neither the shape of the face nor the folds in their places change, only what one sees of them from close by. Nobody else's
textures or meshes change either, because everything here works on names of its own: T_<tag>NearHead_*, T_NearEye_D, MI_<tag>NearHead, MI_NearEye.

    eyes    a ball that is bright by itself and dark only where the lids shade it, a wet edge on the lower lid, the red corner at the nose
    brows   every hair by itself, thick at the root of the nose and thin at the end; no strands of the hair sheet laid over them
    skin    pores one by one, larger on nose and chin; the coarse spots of colour taken back, the zones of a real face in their place
    beard   the moustache in hairs"""
import math
import numpy as np
from mathutils import Vector
from hata_mesh import fbm, noise, rng, smoothstep, unit

WET, RED = (0.030, 0.970), (0.030, 0.030)       # corners of the eye sheet that no eyeball shows: water on the edge of the lid, flesh at the nose


def eye_sheet(path, save, iris_r, size=1024):
    """As character_head.eye_sheet(), but the white is white: what lids and lashes take of the light is in the mask of the mesh, and once is enough."""
    r = rng("near eye")
    u, v = np.meshgrid((np.arange(size) + 0.5) / size * 2 - 1, (np.arange(size) + 0.5) / size * 2 - 1)
    rad, ang = np.hypot(u, v), np.arctan2(v, u)
    ring = lambda k, along: np.stack([np.cos(ang) * k, np.sin(ang) * k, rad * along], -1)
    edge_r = iris_r + 0.005 * noise(ring(5, 0), 1.0, 1)
    t = np.clip((rad - 0.145) / (edge_r - 0.145), 0, 1)
    wave = 0.35 * noise(ring(3, 7), 1.0, 9)                 # fibres run from the pupil outwards and wind a little
    turn = lambda k, along: np.stack([np.cos(ang + 0.03 * wave) * k, np.sin(ang + 0.03 * wave) * k, rad * along], -1)
    fibre = 0.55 * (0.5 + 0.5 * noise(turn(26, 4), 1.0, 2)) + 0.45 * (0.5 + 0.5 * noise(turn(60, 8), 1.0, 3))
    fibre = np.clip(0.5 + 1.5 * (fibre - 0.5), 0, 1)
    collar = np.exp(-((t - 0.30 - 0.05 * noise(ring(6, 0), 1.0, 4)) / 0.07) ** 2)             # the frill where the fibres start
    dark, light = np.array([0.050, 0.021, 0.0095]), np.array([0.285, 0.128, 0.046])
    iris = dark + (light - dark) * np.clip(0.16 + 0.80 * fibre ** 1.5 - 0.25 * t + 0.30 * collar, 0, 1)[..., None]
    iris *= (1 - 0.86 * smoothstep(0.76, 0.99, t))[..., None]
    pupil = smoothstep(0.138, 0.150, rad + 0.002 * noise(ring(6, 0), 2.0, 5))[..., None]
    iris = iris * pupil + 0.004 * (1 - pupil)
    white = np.array([0.700, 0.640, 0.575]) * (1 + 0.05 * fbm(np.stack([u, v, 0 * u], -1), 3.0, 3, 6))[..., None]
    white *= 1 - smoothstep(0.52, 0.98, np.abs(u))[..., None] * np.array([0.10, 0.30, 0.34])                 # blood towards the corners
    white *= 1 - smoothstep(0.34, 0.75, np.abs(v))[..., None] * np.array([0.12, 0.26, 0.29])
    white *= 1 - (0.20 * np.exp(-((rad - iris_r - 0.03) / 0.045) ** 2))[..., None] * np.array([1.0, 0.85, 0.65])      # the iris shines through round its rim, bluish
    for k in range(46):
        side = 1 if k % 2 else -1
        x, y, heading = side * r.uniform(0.80, 0.98), r.uniform(-0.40, 0.40), r.normal(0, 0.35)
        deep, wide = r.uniform(0.10, 0.34), r.uniform(1.1, 2.2)
        for step in range(int(r.uniform(60, 190))):
            heading = 0.96 * (heading + r.normal(0, 0.16))
            x, y = x - side * 0.0026 * math.cos(heading), y + 0.0026 * math.sin(heading)
            i, j = (y + 1) / 2 * size, (x + 1) / 2 * size
            if not (4 < i < size - 5 and 4 < j < size - 5) or math.hypot(x, y) < iris_r + 0.05:
                break
            a, b = np.meshgrid(np.arange(int(i) - 2, int(i) + 4), np.arange(int(j) - 2, int(j) + 4), indexing="ij")
            share = deep * 0.45 * np.exp(-((a - i) ** 2 + (b - j) ** 2) / wide) * (1 - step / 200)
            white[a, b] *= 1 - share[..., None] * np.array([0.12, 0.60, 0.60])
    edge = smoothstep(edge_r - 0.030, edge_r + 0.026, rad)[..., None]
    out = iris * (1 - edge) + white * edge
    for (x, y), colour in ((WET, (0.500, 0.330, 0.270)), (RED, (0.430, 0.165, 0.125))):
        near = np.maximum(np.abs((u + 1) / 2 - x), np.abs((v + 1) / 2 - y))[..., None] < 0.030
        out = np.where(near, np.array(colour) * (1 + 0.10 * noise(np.stack([u, v, 0 * u], -1), 60, 8))[..., None], out)
    save(np.concatenate([out, np.ones((size, size, 1))], -1), path, (size, size))


def open_part(face, centre, R, side, columns=29):
    """How far one can look at the ball between the lids: for each angle sideways (towards the nose first) the lowest and highest point that is free."""
    a = np.radians(np.linspace(-62, 62, columns)) * side               # 0 looks straight ahead, along -Y
    e = np.radians(np.linspace(-48, 40, 89))
    low, high = np.full(columns, np.nan), np.full(columns, np.nan)
    for k, q in enumerate(a):
        way = np.stack([np.sin(q) * np.cos(e), -np.cos(q) * np.cos(e), np.sin(e)], -1)
        free = np.array([face.tree.ray_cast(Vector(centre + w * R * 1.004), Vector(w), 0.020)[0] is None for w in way])
        mid = len(e) * 48 // 88
        if free[mid - 6:mid + 6].any():
            ids = np.nonzero(free)[0]
            runs = np.split(ids, np.nonzero(np.diff(ids) > 1)[0] + 1)
            best = max(runs, key=len)
            low[k], high[k] = e[best[0]], e[best[-1]]
    ok = np.isfinite(low)
    return a[ok], low[ok], high[ok]


def wet_edges(face, balls, fine=True):
    """Water that stands along the lower lid, and the flesh in the inner corner. Returns points, faces, uv per corner and mask per point for make_eyes()."""
    V, F, uv, mask = [], [], [], []

    def add(P, f, at, seen):
        base = sum(len(v) for v in V)
        V.append(P)
        F.extend((np.asarray(f) + base).tolist())
        uv.extend([at] * np.asarray(f).size)
        mask.extend([seen] * len(P))
    for side, (centre, R) in zip((1, -1), balls):
        a, low, high = open_part(face, centre, R, side)
        if len(a) < 6:
            continue
        for _ in range(2):
            low[1:-1] = (low[:-2] + 2 * low[1:-1] + low[2:]) / 4
        t = np.linspace(0, 1, 25 if fine else 15)
        q, e = np.interp(t, np.linspace(0, 1, len(a)), a), np.interp(t, np.linspace(0, 1, len(a)), low)
        way = np.stack([np.sin(q) * np.cos(e), -np.cos(q) * np.cos(e), np.sin(e)], -1)
        line = centre + way * R * 1.010
        along = unit(np.gradient(line, axis=0))
        up = unit(np.cross(along, way)) * side
        up = up * np.sign(up[:, 2:3])
        r0 = 0.00036 * (1 - 0.55 * np.abs(2 * t - 1) ** 3)
        th = np.linspace(0, 2 * math.pi, 6, endpoint=False)
        ringed = line[:, None] + r0[:, None, None] * (np.cos(th)[None, :, None] * way[:, None] * 0.9 + np.sin(th)[None, :, None] * up[:, None] * 1.1)
        i, j = np.meshgrid(np.arange(len(t) - 1), np.arange(6), indexing="ij")
        f = np.stack([i * 6 + j, i * 6 + (j + 1) % 6, (i + 1) * 6 + (j + 1) % 6, (i + 1) * 6 + j], -1).reshape(-1, 4)
        add(ringed.reshape(-1, 3), f if side > 0 else f[:, ::-1], WET, 0.62)
        # The corner towards the nose: a grain of flesh in front of the ball.
        k = 0
        q, e = a[k] - side * math.radians(3), (low[k] + high[k]) / 2 - 0.02
        way = np.array([math.sin(q) * math.cos(e), -math.cos(q) * math.cos(e), math.sin(e)])
        at = centre + way * R * 0.985
        out, level = way, unit(np.cross(way, [0, 0, 1.0]))
        top = np.cross(level, out)
        p, s = np.meshgrid(np.linspace(0, math.pi, 7), np.linspace(0, 2 * math.pi, 9)[:-1], indexing="ij")
        ball = np.stack([np.sin(p) * np.cos(s) * 0.0017, np.sin(p) * np.sin(s) * 0.0011, np.cos(p) * 0.0013], -1).reshape(-1, 3)
        P = at + ball[:, :1] * level + ball[:, 1:2] * out + ball[:, 2:] * top
        i, j = np.meshgrid(np.arange(6), np.arange(8), indexing="ij")
        f = np.stack([i * 8 + j, (i + 1) * 8 + j, (i + 1) * 8 + (j + 1) % 8, i * 8 + (j + 1) % 8], -1).reshape(-1, 4)
        c = P[f].mean(1) - at
        n = np.cross(P[f[:, 2]] - P[f[:, 0]], P[f[:, 3]] - P[f[:, 1]])
        f = np.where(((n * c).sum(1) < 0)[:, None], f[:, ::-1], f)
        add(P, f, RED, 0.50)
    return (np.concatenate(V), F, uv, np.array(mask)) if V else (np.zeros((0, 3)), [], [], np.zeros(0))


def from_front(surface, points):
    """Where the line of sight through each point meets the face; beside the face the nearest place."""
    hits = [surface.tree.ray_cast(Vector(p), Vector((0, 1, 0)), 0.09)[0] for p in points]
    return np.array([np.array(h) if h is not None else np.array(surface.tree.find_nearest(Vector(p))[0]) for h, p in zip(hits, points)])


def brows(asset, surface, joints, looks, hairs):
    """The brow as it grows: at the nose the hairs stand up, further out the upper ones turn down and the lower ones up until they lie along one ridge."""
    if looks.brow <= 0 or asset.detail > 0:
        return
    r = rng(looks.tag, "near brows")
    black = looks.brow_mat == "SakichiBrow"                 # grey hairs lie flatter, and there is no black one among them: each would be a wire on paler ones
    for side, sgn in (("l", 1), ("r", -1)):
        eye = joints[f"{side}-eye"]
        n = int(640 * min(1.35, looks.brow))
        u = np.clip(r.beta(1.05, 1.25, n) + r.normal(0, 0.012, n), -0.03, 1.02)
        x = eye[0] + sgn * (-0.0175 + 0.0435 * u)
        half = 0.0036 * looks.brow ** 0.7 * np.interp(u, [-0.03, 0.10, 0.35, 0.65, 1.02], [0.55, 0.95, 1.0, 0.72, 0.22])
        across = np.clip(r.normal(-0.05, 0.62, n), -2.0, 1.9)
        thin = r.random(n) < np.interp(u, [-0.03, 0.06, 0.2, 0.75, 1.0], [0.35, 0.75, 1.0, 1.0, 0.55]) * np.exp(-0.18 * across ** 2) * ((0.72 if black else 0.90) + (0.28 if black else 0.10) * noise(np.stack([x, across * 0.002, 0 * x], -1), 420, 5))
        lift, inner, arch = looks.brow_form
        z = eye[2] + 0.0172 + lift + inner * np.clip(1 - u, 0, 1) ** 1.5 + (0.0050 + arch + 0.0008 * sgn) * np.sin(math.pi * np.clip(u * 0.85 + 0.05, 0, 1)) - 0.0030 * u + half * across
        root = from_front(surface, np.stack([x, np.full(n, eye[1] - 0.05), z], -1))
        _, nb = surface.nearest(root)
        rise = np.interp(u, [-0.03, .10, .28, .55, 1.02], [3.2, 1.6, .55, .05, -.40]) - np.interp(u, [0, .12, .35, 1], [0.05, 0.35, 0.60, 0.45]) * across * (1.0 if black else 0.65)
        aim = np.stack([sgn * np.interp(u, [-0.03, .10, .30, 1], [0.12, 0.55, 1, 1]), 0 * u, rise], -1) + r.normal(0, .15, (n, 3))
        aim = unit(aim - (aim * nb).sum(1)[:, None] * nb + nb * r.uniform(0.05, 0.42, n)[:, None])
        long = r.uniform(.0055, .0098, n) * np.interp(u, [-0.03, .15, .8, 1], [.70, 1, .95, .65])
        droop = unit(np.stack([np.full(n, sgn * 0.6), 0 * u, np.full(n, -0.5)], -1))
        hairs(asset, root[thin] - nb[thin] * 0.0002, aim[thin], long[thin], -nb[thin] * 0.12, nb[thin], np.full(int(thin.sum()), 0.00019), 0 * u[thin], looks.brow_mat, k=5, solid=False)       # most of them are paint
        thin &= r.random(n) < (0.42 if black else 0.36)
        r.random(n)
        hairs(asset, (root - nb * 0.0002)[thin], aim[thin], long[thin], (-nb * (0.22 * long)[:, None] + droop * (0.12 * long)[:, None])[thin], nb[thin], r.uniform(0.00010, 0.00020, n)[thin], r.uniform(0.1, 1.0, n)[thin], looks.brow_mat, k=5, lit=not black)


def moustache(asset, surface, joints, marks, looks, hairs):
    """Hairs of a finger's breadth on the upper lip, parted in the middle: strands of the hair sheet are too coarse for so short a beard."""
    if looks.beard[1] < 0.5 or looks.beard_length < 2 or asset.detail > 0:
        return
    r = rng(looks.tag, "near lip")
    corner, slit = abs(marks("corner")[0]), marks("slit")
    n = 340
    side = np.where(r.random(n) < 0.5, 1, -1)
    u = r.beta(1.2, 1.5, n)
    x = side * (0.0025 + (corner * 1.12 - 0.0025) * u)
    z = slit[2] + np.interp(u, [0, 0.35, 0.8, 1], [0.0098, 0.0088, 0.0058, 0.0008]) + r.normal(0, 0.0012, n) * np.interp(u, [0, 1], [1.0, 1.3])
    root = from_front(surface, np.stack([x, np.full(n, slit[1] - 0.04), z], -1))
    _, nb = surface.nearest(root)
    aim = np.stack([side * np.interp(u, [0, 0.5, 1], [0.55, 0.95, 0.75]), 0 * u, -np.interp(u, [0, 0.5, 1], [0.9, 0.65, 1.1])], -1) + r.normal(0, 0.18, (n, 3))
    aim = unit(aim - (aim * nb).sum(1)[:, None] * nb + nb * r.uniform(0.15, 0.45, n)[:, None])
    long = r.uniform(0.0035, 0.0068, n) * np.interp(u, [0, 0.4, 1], [0.75, 1, 1.15])
    r.random(n)
    hairs(asset, root - nb * 0.0002, aim, long, -nb * (0.30 * long)[:, None] + np.array([0, 0, -0.18]) * long[:, None], nb, r.uniform(0.00010, 0.00020, n), r.uniform(0.1, 1.0, n), looks.brow_mat, k=5, lit=looks.brow_mat != "SakichiBrow")


def soft(px, on, wide):
    """Blurred over `wide` pixels, only from pixels that are `on`."""
    k = np.exp(-(np.arange(-3 * wide, 3 * wide + 1) / wide) ** 2 / 2)
    n = px.shape[0]
    size = 1 << int(math.ceil(math.log2(n + len(k))))
    kf = np.fft.rfft(k / k.sum(), size)

    def along(a, axis):
        out = np.fft.irfft(np.fft.rfft(a, size, axis=axis) * kf.reshape([-1 if i == axis else 1 for i in range(a.ndim)]), size, axis=axis)
        return np.take(out, np.arange(3 * wide, 3 * wide + n), axis=axis)
    weight = along(along(on.astype(float), 0), 1)
    return along(along(px * on[..., None], 0), 1) / np.maximum(weight, 1e-3)[..., None]


def skin(D, N, orm, skin_, face, marks, looks, bare, lips):
    """After weather(): pores, colour and shine of a face from close by. `skin_` holds the visible pixels, its relief is still to be turned into normals."""
    size = int(round(math.sqrt(len(D))))
    p, ids, z = skin_.P, skin_.ids, marks.z
    r = rng(looks.tag, "near skin")
    on = np.zeros(size * size, bool)
    on[ids] = True
    on = on.reshape(size, size)
    # 1. Colour. The bake speckles blood and sun over the face in spots of one to four centimetres, which reads as clay. Half of that goes; its light and dark stay.
    C = np.clip(D[:, :3], 1e-4, 1).reshape(size, size, 3)
    px = max(1, size // 1024)
    fine, broad = soft(C, on, 5 * px), soft(C, on, 26 * px)
    ratio = fine / np.maximum(broad, 1e-4)
    grey = ratio.mean(-1, keepdims=True)
    calm = broad * (1 + 0.55 * (grey - 1) + 0.30 * (ratio - grey))
    whole = soft(broad, on, 80 * px)                        # patches as wide as a palm, darker than the rest: half of that is enough
    level = lambda X: X @ np.array([0.30, 0.55, 0.15])
    calm = calm * np.clip(level(whole) / np.maximum(level(broad), 1e-4), 0.7, 1.6)[..., None] ** 0.80
    C = np.where(on[..., None], C / np.maximum(fine, 1e-4) * calm, C).reshape(-1, 3)[ids]
    keep = (bare * (1 - 0.6 * lips))[:, None]
    C = C * keep + D[ids, :3] * (1 - keep)

    def tint(share, by):
        nonlocal C
        C = C * (1 - np.clip(share, 0, 1)[:, None] * (1 - np.asarray(by)))
    # Zones: yellow on the forehead, red in the middle, grey-blue where a beard is shaved, violet round the eyes.
    ball = skin_.ball
    middle = np.maximum.reduce([ball(marks.tip + [0, 0.012, 0.004], (0.015, 0.03, 0.018)), 0.75 * ball((0.043, -0.115, z - 0.036), (0.020, 0.04, 0.016)), 0.75 * ball((-0.043, -0.115, z - 0.036), (0.020, 0.04, 0.016))])
    tint(0.55 * middle * (0.75 + 0.25 * noise(p, 90, 41)) * bare, (1.0, 0.80, 0.76))
    brow = smoothstep(z + 0.026, z + 0.046, p[:, 2]) * bare
    tint(0.45 * brow, (0.99, 0.95, 0.84))
    shaven = smoothstep(z - 0.052, z - 0.070, p[:, 2]) * smoothstep(-0.045, -0.075, p[:, 1]) * bare * (1 - lips) * smoothstep(marks.chin[2] - 0.030, marks.chin[2] - 0.010, p[:, 2])
    tint(0.50 * shaven, (0.86, 0.92, 0.94))
    for e in (1, -1):
        tint(0.45 * ball(marks("inner", e) + [e * 0.004, 0.0, -0.005], (0.010, 0.02, 0.008)) * bare, (0.84, 0.74, 0.80))
        tint(0.35 * ball((e * 0.032, -0.13, z - 0.016), (0.016, 0.03, 0.006)) * bare, (0.86, 0.76, 0.82))
    # Freckles and grains of soil, small and few.
    grain = noise(p, 900, 43)
    tint(0.30 * smoothstep(0.50, 0.85, grain) * smoothstep(0.0, 0.5, noise(p, 70, 44)) * bare, (0.70, 0.58, 0.50))
    C = C * (1 + 0.075 * noise(p, 1500, 45) * bare + 0.05 * noise(p, 520, 46) * bare)[:, None]
    # 2. Pores, each a small pit; along the cheek they are drawn down.
    front = smoothstep(-0.050, -0.080, p[:, 1]) * bare * (1 - lips)
    wide = np.maximum.reduce([ball(marks.tip + [0, 0.014, 0.004], (0.016, 0.03, 0.020)), 0.80 * ball((0.030, -0.13, z - 0.040), (0.018, 0.04, 0.017)), 0.80 * ball((-0.030, -0.13, z - 0.040), (0.018, 0.04, 0.017)),
                              0.55 * ball(marks.chin, (0.02, 0.03, 0.014)), 0.45 * ball((0, -0.14, z + 0.030), (0.022, 0.04, 0.020))])
    n = 9000
    pick = r.choice(len(p), n, p=(front * (0.30 + wide)) / (front * (0.30 + wide)).sum(), replace=True)
    order = np.lexsort((p[:, 2],))
    from mathutils.kdtree import KDTree
    tree = KDTree(n)
    centre, big = p[pick], (0.00020 + 0.00021 * wide[pick]) * r.uniform(0.7, 1.3, n)
    for k, at in enumerate(centre):
        tree.insert(Vector(at * [1, 1, 0.72]), k)
    tree.balance()
    some = np.nonzero(front > 0.05)[0]
    pit = np.zeros(len(p))
    for i in some:
        _, k, far = tree.find(Vector(p[i] * [1, 1, 0.72]))
        pit[i] = math.exp(-(far / big[k]) ** 2)
    skin_.H -= 0.000165 * looks.pores / 0.7 * pit * (0.45 + 0.75 * wide) * front
    tint(0.62 * pit * (0.35 + 0.65 * wide) * front, (0.66, 0.50, 0.44))
    # 3. Shine: grease on nose, forehead and chin, dry cheeks, and no shine down in a pore.
    grease = np.maximum.reduce([ball(marks.tip + [0, 0.014, 0.008], (0.012, 0.03, 0.022)), 0.75 * ball((0, -0.14, z + 0.034), (0.030, 0.04, 0.018)), 0.55 * ball(marks.chin, (0.014, 0.03, 0.012))])
    orm[ids, 1] = np.clip(orm[ids, 1] + (0.055 * (1 - grease) - 0.075 * grease) * front + 0.22 * pit * front, 0.2, 1)
    orm[ids, 0] = np.clip(orm[ids, 0] * (1 - 0.35 * pit * front), 0, 1)
    D[ids, :3] = np.clip(C, 0, 1)
