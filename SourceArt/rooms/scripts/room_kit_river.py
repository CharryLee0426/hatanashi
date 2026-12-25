"""What lies at the river in the later chapters, and what the nine men of chapter 4 eat from and sleep under. In chapter 4 the boat is planked for eight parts of ten: her sides are up, and of the ten boards of her floor eight are laid. Six of them are
floorboards of the temple hall, dark and polished by feet; "on a boat people will tread on them just the same".

See build_room_kit.py; the lines of the boat are those of assets_environment.ferry_boat, as for the strakes of chapter 2 and the half boat of chapter 3."""
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [p for p in (str(ROOT / "SourceArt" / "scripts"), str(Path(__file__).resolve().parent)) if p not in sys.path]
from hata_mesh import blades, fbm, grain_uv, rng, slab, tube
from room_kit_lime import crisp, timber
from room_kit_red import bowl

MISSING, NEW = (3, 8), (0, 6)          # of the ten boards of the floor, from the stern: two are not there yet, two came from the river bank, six from the temple


def boat_most(a, whole=False):
    """whole: as she lies there in chapter 5. Every strake runs to the bow, the rail goes round, the floor is closed. One board of the foredeck is not there, on the side to the river,
    and he who knows where it is sits on it."""
    crisp(a, 40)
    g, n = rng(a.name.replace("_B", "_A")), a.pick(34, 16, 8)
    u = np.linspace(-0.985, 0.90, n)
    bow, stern = np.clip(u, 0, 1), np.clip(-u, 0, 1)
    top = 0.66 * (1 - bow ** 3.2) * (1 - 0.30 * stern ** 3) + 0.045 * bow ** 3
    low = 0.46 * (1 - bow ** 2.6) * (1 - 0.28 * stern ** 3) + 0.030 * bow ** 3
    keel, rail = 0.42 * bow ** 3 + 0.13 * stern ** 3, 0.47 + 0.36 * bow ** 2.4 + 0.10 * stern ** 2.5
    x = 3.3 * u + 0.18 * bow ** 3
    along = lambda values, cx: float(np.interp(cx, 3.3 * u, values))
    for s in (-1, 1):
        for k, (lower, higher, lean) in enumerate(((0.012, 0.118, 0.018), (0.112, 0.214, 0.034), (0.208, 0.305, 0.048))):
            m = n if whole or k < 2 or s > 0 else n * 5 // 6                              # the last board of her right side ends before the bow
            low_edge = np.stack([x, s * (top + 0.020 + 0.012 * k), rail + lower], -1)[:m]
            high_edge = np.stack([x + 0.01, s * (top + 0.020 + 0.012 * k + lean), rail + higher], -1)[:m]
            v = np.linspace(0, 1, a.pick(4, 2, 2))[None, :, None]
            G = low_edge[:, None] * (1 - v) + high_edge[:, None] * v if s > 0 else high_edge[:, None] * (1 - v) + low_edge[:, None] * v
            slab(a, G, 0.024, grain_uv("WoodPale", x[:m, None], (v[..., 0] - 0.5) * 0.11, (a.name, s, k)), "WoodPale", tone=0.42 + 0.13 * k)
        m = n if whole or s > 0 else n // 2                                               # the rail: all of it on her left, half on her right
        tube(a, np.stack([x + 0.01, s * (top + 0.098), rail + 0.318], -1)[:m], 0.024, "WoodPale", ("rail", s), a.pick(8, 5, 4), 0.002, tone=0.8)
        for k in range(8):
            cx = -2.6 + 0.66 * k
            w, z = along(top, cx), along(rail, cx)
            timber(a, (cx + 0.05, s * (w * 0.80), 0.16), (cx + 0.05, s * (w - 0.012), z + 0.10), 0.050, 0.042, "WoodPale", ("knee", s, k), up=(1, 0, 0), bevel=0.005, wear=0.002, tone=0.6)
            timber(a, (cx + 0.05, s * (w - 0.012), z + 0.08), (cx + 0.05, s * (w + 0.036), z + 0.30), 0.046, 0.040, "WoodPale", ("top", s, k), up=(1, 0, 0), bevel=0.005, wear=0.002, tone=0.66)
    # The floor, laid across from side to side: the width of the hull at that height, less a finger's breadth.
    for k in range(10):
        if k in MISSING and not whole:
            continue
        cx = -2.62 + 0.415 * k
        z = 0.275 + 0.9 * max(0.0, along(keel, cx) - 0.02)
        share = min(1.0, max(0.0, (z - along(keel, cx)) / (along(rail, cx) - along(keel, cx))))
        half = along(low, cx) + (along(top, cx) - along(low, cx)) * share - 0.012
        temple = k not in NEW
        skew = g.uniform(-0.010, 0.010)
        timber(a, (cx + skew, -half, z), (cx - skew, half, z), 0.392 if temple else 0.36, 0.030, "WoodDark" if temple else "WoodPale", ("floor", k), bevel=0.004, wear=0.003, tone=(0.20 + 0.10 * (k % 3)) if temple else 0.78)
        if temple:                                                               # the grooves of the sill in which a door of the hall ran for sixty years
            if k in (4, 7):
                for off in (-0.035, 0.030):
                    timber(a, (cx + skew + off, -half + 0.04, z + 0.0125), (cx - skew + off, half - 0.04, z + 0.0125), 0.020, 0.008, "WoodGrey", ("groove", k, off), bevel=0.001, wear=0.0, tone=0.15)
    for k, cx in enumerate((1.75, 2.12, 2.48)):                                  # the foredeck: beams, and all of its boards but one
        w, z = along(top, cx) + 0.02, along(rail, cx) + 0.17
        timber(a, (cx, -w, z), (cx, w, z), 0.055, 0.050, "WoodPale", ("beam", k), bevel=0.005, wear=0.002, tone=0.6)
    z0, z1 = along(rail, 1.62) + 0.215, along(rail, 2.62) + 0.215
    for k, y in enumerate((-0.225, -0.010, 0.205, 0.420) if whole else (-0.44, -0.225, -0.010, 0.205)):
        timber(a, (1.58, y, z0), (2.62 - 0.10 * abs(y), y * 0.66, z1), 0.208, 0.026, "WoodPale", ("deck", k), bevel=0.003, wear=0.001, tone=0.82 - 0.06 * k)
    timber(a, (0.42, -0.62, 0.60), (0.42, 0.62, 0.60), 0.22, 0.060, "WoodPale", "bank", bevel=0.006, wear=0.002, tone=0.7)
    timber(a, (-1.55, -0.60, 0.60), (-1.55, 0.60, 0.60), 0.22, 0.060, "WoodDark", "bank2", bevel=0.006, wear=0.002, tone=0.35)      # a seventh piece of the temple that nobody has missed yet
    if whole:                                                                    # nothing is held by clamps any more; a mast step, and two poles' rests at the stern
        timber(a, (-2.30, -0.50, 0.62), (-2.30, 0.50, 0.62), 0.24, 0.055, "WoodPale", "bank3", bevel=0.006, wear=0.002, tone=0.8)
        return
    for off in (-0.02, 0.112):                                                   # one clamp is left, where the last strake ends
        cx = 1.55
        w, z = along(top, cx), along(rail, cx) + 0.33
        timber(a, (cx, -(w + 0.05 + off), z - 0.20), (cx, -(w + 0.056 + off), z + 0.03), 0.045, 0.026, "WoodGrey", ("cheek", off), up=(1, 0, 0), bevel=0.004, wear=0.002)
    timber(a, (1.55, -(along(top, 1.55) - 0.02), along(rail, 1.55) + 0.33), (1.55, -(along(top, 1.55) + 0.21), along(rail, 1.55) + 0.33), 0.030, 0.030, "WoodGrey", "pin", bevel=0.004, wear=0.002)


def boat_whole(a):
    boat_most(a, True)


def last_board(a):
    """The board that is missing in her: planed white, as long as the foredeck, on the ground beside whoever says that one is missing. 1.06 m along X."""
    crisp(a, 40)
    timber(a, (-0.53, 0.0, 0.016), (0.53, 0.0, 0.016), 0.208, 0.026, "WoodPale", "last", bevel=0.003, wear=0.001, tone=0.86)
    for k, (x, y) in enumerate(((-0.46, -0.05), (-0.46, 0.05), (0.46, -0.05), (0.46, 0.05))):          # the holes for the nails are drilled already
        timber(a, (x, y, 0.0285), (x, y, 0.0305), 0.010, 0.010, "WoodDark", ("hole", k), up=(0, 1, 0), bevel=0.001, wear=0.0, tone=0.1)


def floorboards(a):
    """Two more floorboards of the temple hall on the ground, dark on their upper side and white where the beam lay under them. 2 m along X, pivot on the ground."""
    crisp(a, 40)
    for k, (y, turn, z) in enumerate(((-0.12, 0.05, 0.018), (0.16, -0.09, 0.048))):
        timber(a, (-0.96, y - 0.96 * turn, z), (0.96, y + 0.96 * turn, z), 0.385, 0.030, "WoodDark", ("board", k), bevel=0.004, wear=0.004, tone=0.28 + 0.12 * k)
        for e in (-0.62, 0.62):
            timber(a, (e, y + e * turn - 0.19, z + 0.0125), (e + 0.004, y + e * turn + 0.19, z + 0.0125), 0.11, 0.008, "WoodPale", ("pale", k, e), bevel=0.001, wear=0.0, tone=0.55)


def one_bowl(a):
    """The bowl of the empty village's table by itself: for hands, and for a row of nine on a mat."""
    crisp(a, 50)
    bowl(a, 0.0, 0.0, 0.0, "one", 0.62, 0.062)


def sleeping_mat(a):
    """A straw mat that a man on his back has drawn over himself and tucked under on one side: his head is out of it at +X, his feet at -X. 1.13 m along X, pivot on the ground under his hips.
    Straw does not fall into folds, so it goes over him in one arch, higher over the chest than over the shins. The loop "flat" of room_clips.py lies 2 cm and more inside it."""
    g = rng(a.name)
    n, m = 25, 27
    along, t = np.linspace(-0.66, 0.47, n), np.linspace(0, 1, m)
    stops = [-0.66, -0.42, -0.24, 0.05, 0.30, 0.47]
    half = np.interp(along, stops, [0.255, 0.275, 0.350, 0.380, 0.350, 0.305])
    top = np.interp(along, stops, [0.235, 0.255, 0.325, 0.340, 0.325, 0.285])
    #        tucked under him,          up his side,     over him,                              down,          and out on the ground
    y = np.interp(t, [0.00, 0.08, 0.15, 0.23, 0.32, 0.43, 0.54, 0.65, 0.75, 0.83, 0.91, 1.00], [-0.62, -0.88, -1.02, -1.00, -0.84, -0.46, 0.00, 0.46, 0.82, 1.02, 1.22, 1.50])
    z = np.interp(t, [0.00, 0.08, 0.15, 0.23, 0.32, 0.43, 0.54, 0.65, 0.75, 0.83, 0.91, 1.00], [0.01, 0.02, 0.10, 0.36, 0.68, 0.94, 1.00, 0.93, 0.66, 0.30, 0.06, 0.02])
    for _ in range(2):                                                          # one arch, no edges
        y[1:-1], z[1:-1] = (y[:-2] + 2 * y[1:-1] + y[2:]) / 4, (z[:-2] + 2 * z[1:-1] + z[2:]) / 4
    X = along[:, None] + 0.03 * (t[None] - 0.5)                                 # drawn up askew
    Y, Z = half[:, None] * y[None], 0.012 + top[:, None] * z[None]
    P = np.stack([X + 0 * Y, Y, Z], -1)
    P[..., 2] += (0.010 * fbm(P * [1, 1, 0] + 3, 3.0, 2, 3)) * np.clip(Z / 0.1, 0.2, 1)
    run = np.concatenate([[0], np.cumsum(np.hypot(np.diff(y * 0.33), np.diff(z * 0.30)))])
    slab(a, P[:, ::-1], 0.013, np.stack(np.broadcast_arrays(along[:, None], run[None, ::-1]), -1) / 0.91, "ThatchCut", tone=0.42)
    normal = np.stack([0 * y, -np.gradient(z * 0.30), np.gradient(y * 0.33)], -1)
    normal /= np.linalg.norm(normal, axis=1, keepdims=True)
    for k in range(5):                                                          # the twine that holds the straw
        row = int(round((0.06 + 0.22 * k) * (n - 1)))
        tube(a, P[row] + normal * 0.0095, 0.0042, "Rope", ("twine", k), 4, uv_rope=True, caps=(False, False))
    for row, way in ((0, -1), (n - 1, 1)):                                      # the ends of the straw round his neck and at his feet
        u = g.integers(3, m, 150)
        blades(a, P[row][u] + normal[u] * g.uniform(-0.006, 0.006, 150)[:, None] - [way * 0.01, 0, 0], np.stack([0 * u + way, g.normal(0, 0.22, 150), g.normal(-0.05, 0.14, 150)], -1), g.uniform(0.02, 0.06, 150), 0.006, "StrawGold", ("end", way), 0.2, tone=g.uniform(0.1, 0.5, 150))
    a.ground_dirt(0.03, 0.35)


def chopsticks(a):
    """Two sticks of plain wood in a left hand (AHataRoomPerson::Left): the pivot in the grip, their thin ends together on the side of the thumb, +Z, and a little towards the knuckles, +X."""
    crisp(a, 50)
    for s in (-1, 1):
        tube(a, [(u * 0.42, s * w, u * 0.91) for u, w in ((-0.072, 0.0075), (0.03, 0.0050), (0.150, 0.0016))], [0.0042, 0.0037, 0.0022], "WoodPale", ("stick", s), a.pick(8, 5, 4), tone=0.45 + 0.1 * s)


KIT = {
    "SM_RoomRiverSleepMat_A": (sleeping_mat, "on the ground under the hips of the man who lies in it, his head at +X; nothing solid"),
    "SM_RoomRiverChopsticks_A": (chopsticks, "the grip of the hand, the thin ends at +Z and a little at +X"),
    "SM_RoomRiverBowl_A": (one_bowl, "centre of its foot"),
    "SM_RoomRiverBoat_A": (boat_most, "pivot and frame of SM_FerryBoat_A: put it where the boat is"),
    "SM_RoomRiverBoat_B": (boat_whole, "as A, in chapter 5: whole but for one board"),
    "SM_RoomRiverBoard_A": (last_board, "centre on the ground, 1.06 m along X, nothing solid"),
    "SM_RoomRiverBoards_A": (floorboards, "centre on the ground"),
}
