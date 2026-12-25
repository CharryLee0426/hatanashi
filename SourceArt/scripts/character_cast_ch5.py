"""Who appears in chapter 5 and in the ending, in the same form as character_cast.py.

Nine men answer to a name, and a fight has to show which of them is coming. All of them wear the white cord of those who follow the
player (character_cast_ch4.white_cord), and each has one thing that the story gives him and that also works as a black shape seen from
behind: a coil of rope for a dog that is not there, the hat of a man who poles boats, a hoe, two gourds against drowning, a guard on the
wrong shoulder, a bowl on the back of a boy in a breast plate that is too large for him.
Against them stand the attendants of the castle: stiff shoulders and wide trousers, deep blue, no crest and nothing white. The monk of the
keep is a bare skull over a bell of cloth.
"""
import dataclasses
import functools
import math

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import character_cast as earlier
import character_cast_ch2 as before
import character_cast_ch3 as town_cast
import character_cast_ch4 as red
import character_gear as gear
import character_kosode
import character_town as town
import character_wear as wear
from assets_props import lathe
from character_cast import MIDDLE_MAN, OLD_MAN, YOUNG_MAN, Person, both, oddly
from character_head import Looks
from hata_mesh import TILES, catmull, fbm, grain_uv, layout, noise, rng, rope, smoothstep, tube, unit
from character_wear import plate

Cut = functools.partial(character_kosode.Cut, bag=(0.05, 0.08))
# Triangles per level for people whom nobody ever sees from closer than a fight: a third less than others.
BUDGETS = {}


# The sign and the one thing of each -----------------------------------------------------------------------------------------------------
class Covered:
    """The head with what has been put on it since piece `first`: the cord goes round the cloth and not through it."""

    def __init__(self, face, gear, first):
        before_ = sum(len(V) for V in gear.V[:first])
        self.face, self.tree = face, BVHTree.FromPolygons(np.concatenate(gear.V[first:]).tolist(), [tuple(i - before_ for i in f) for f in gear.faces if f[0] >= before_])

    def cast(self, centre, D):
        P = self.face.cast(centre, D)
        far = np.linalg.norm(P - centre, axis=-1)
        for i, way in enumerate(D):
            hit = self.tree.ray_cast(Vector(centre + way * 0.30), Vector(-way), 0.30)[0]
            if hit is not None:
                far[i] = max(far[i], np.linalg.norm(np.array(hit) - centre) - 0.007)
        return centre + D * far[:, None]


def cord(d, over=False):
    """The white cord round the brow, as those wear it who came over in chapter 4: here it belongs to the body. `over`: he has a cloth on his head."""
    face = Covered(d.head, d.gear, 0) if over else d.head
    with d.gear.rigid(head=1.0):
        red.white_cord(d.gear, face)


def sling(a, tree, width=0.016, mat="Rope", key="sling", lift=0.006):
    """A rope from the right shoulder down to the left hip and up behind: what hangs on the back hangs on it."""
    wear.band(a, tree, [(0.150, 0.110, 1.085), (0.060, 0.120, 1.240), (-0.050, 0.090, 1.360), (-0.105, 0.010, 1.405), (-0.095, -0.080, 1.345), (-0.035, -0.140, 1.230), (0.060, -0.150, 1.110), (0.140, -0.100, 1.030), (0.185, -0.010, 1.020), (0.170, 0.070, 1.055), (0.150, 0.110, 1.085)],
              width, mat, lift, 0.006, 3, 6, key=key, tone=0.45, smooth=4, ripple=0.0)


def sling_on_plate(a, first, key):
    """The same over a breast plate, which was added from piece `first` on: drawn tight over the plate and as stiff as it is. A rope that goes with the shirt below
    sinks into the plate in the first step and comes out of it as a stub."""
    path = [(-0.030, 0.145, 1.250), (-0.082, 0.122, 1.330), (-0.104, 0.050, 1.402), (-0.103, -0.030, 1.408), (-0.092, -0.125, 1.352), (-0.045, -0.180, 1.250), (0.040, -0.190, 1.150), (0.130, -0.150, 1.083),
            (0.196, -0.040, 1.062), (0.170, 0.070, 1.082), (0.080, 0.130, 1.160), (-0.030, 0.145, 1.250)]
    tree = gear.worn_since(a, first)
    with a.rigid(**gear.CHEST):
        Q = gear.drawn_tight(tree, path, 0.006)
        wear.laid_cord(a, Q[::a.pick(1, 2, 4)] if len(Q) % 4 == 1 else Q, 0.0070, key, "Rope", a.pick(8, 6, 4), tone=0.55, dirt=0.25)


def leash(a, tree):
    """The rope of a dog that waits at home, rolled up and slung over the back; the collar still hangs on its end."""
    centre = town.on_back(tree, -0.010, 1.175) + [0, 0.026, 0]
    lean = math.radians(-12)
    r = rng("leash")
    with a.rigid(spine_02=0.8, spine_01=0.2):
        turns = a.pick(6, 4, 2)
        q = np.linspace(0, 2 * math.pi * turns, a.pick(30, 22, 11) * turns + 1)
        wide = 0.128 + 0.010 * np.sin(q * 0.31) + 0.004 * noise(np.stack([q, 0 * q, 0 * q], -1), 0.7, 5)
        x, z = np.cos(q) * wide * 0.92, np.sin(q) * wide * 1.12
        y = 0.016 * np.sin(q / turns * 2.3 + 0.6) + 0.012 * np.cos(q * 0.5)
        P = np.stack([x * math.cos(lean) - z * math.sin(lean), y, x * math.sin(lean) + z * math.cos(lean)], -1) + centre
        rope(a, P, 0.0072, "leash", "Rope", smooth=False, tone=0.58, dirt=0.25)
        top = centre + [0.128 * 1.12 * math.sin(-lean) * -1, 0, 0.128 * 1.12 * math.cos(lean)]
        for k in range(a.pick(5, 4, 2)):                # tied together where the sling holds it
            t = np.linspace(0, 2 * math.pi, 13)
            tube(a, top + np.stack([0.006 * (k - 2) + 0 * t, 0.030 * np.cos(t), 0.024 * np.sin(t)], -1), 0.0052, "Rope", ("leash tie", k), 5, caps=(False, False), tone=0.4, dirt=0.4)
    # The collar: plaited cloth with a wooden toggle, on a short end below the coil.
    with a.rigid(spine_01=0.55, pelvis=0.45):
        low = centre + [0.060, 0.010, -0.140]
        at = low + [0.018, 0.012, -0.150]
        rope(a, catmull(np.array([low, low + [0.006, 0.010, -0.045], at + [0, 0.004, 0.062]]), 5), 0.0058, "leash end", "Rope", smooth=False, tone=0.5, dirt=0.3)
        t = np.linspace(0, 2 * math.pi, a.pick(31, 21, 11))
        ring = np.stack([0.056 * np.cos(t), 0.012 * np.sin(t * 2 + 0.4), 0.062 * np.sin(t)], -1) + at
        ring[-1] = ring[0]
        for s in (0, 1, 2):
            w = 11 * t + 2 * math.pi * s / 3
            strand = ring + np.stack([np.cos(t) * np.cos(w), np.sin(w), np.sin(t) * np.cos(w)], -1) * 0.0058
            strand[-1] = strand[0]
            tube(a, strand, 0.0066, "ClothFadedRed", ("collar", s), a.pick(7, 5, 4), caps=(False, False), tone=0.42 + 0.08 * s, dirt=0.35)
        tube(a, [at + [-0.022, 0.004, -0.066 + 0.002 * r.random()], at + [0.024, 0.004, -0.070]], [0.0072, 0.0085], "WoodPale", "toggle", 7, tone=0.4, dirt=0.3)


def hat_on_back(a, tree, mat="Sedge"):
    """The wide hat against sun and spray that everybody wears who stands in the stern of a boat. In a fight it hangs on its cord, a disc between the shoulders."""
    at = town.on_back(tree, 0.0, 1.215) + [0.0, 0.026, 0.0]
    lean = math.radians(80)                             # the crown looks backwards and a little up
    turn = np.array([[1, 0, 0], [0, math.cos(lean), math.sin(lean)], [0, -math.sin(lean), math.cos(lean)]])
    with a.rigid(spine_03=0.6, spine_02=0.4):
        wear.borrow(a, lambda part: wear.sedge_hat(part, mat, radius=0.236, height=0.088, tilt=0.0), at - turn @ (wear.SKULL + np.array([0, 0.004, 0.046])), turn, detail=1)
    gear.neck_loop(a, tree, (0.012, -0.165, 1.262), 0.050, 0.0034, "ClothUmber", "hat cord", 0.004)


def hoe(a, tree):
    """A farmer's hoe, slung aslant: the blade stands above the right shoulder, the handle comes out below the left hip. It is not a weapon, he says."""
    low, high = np.array([0.215, 0.0, 0.900]), np.array([-0.215, 0.0, 1.545])
    way = unit(high - low)
    back = max(town.on_back(tree, x, z)[1] for x, z in ((0.10, 1.075), (0.0, 1.22), (-0.06, 1.31), (-0.10, 1.36))) + 0.018
    low, high = low + [0, back - 0.012, 0], high + [0, back + 0.022, 0]
    side = unit(np.cross(way, [0, 1.0, 0]))
    with a.rigid(spine_02=0.65, spine_03=0.35):
        q = np.linspace(0, 1, 9)[:, None]
        tube(a, low * (1 - q) + high * q + np.array([0, 0.006, 0]) * np.sin(q * math.pi) + side * 0.004 * np.sin(q * 7), 0.0145, "WoodHandle", "hoe", a.pick(11, 8, 5), 0.0006, squash=0.9, tone=0.45, dirt=0.35)
        # The blade: a wooden paddle shod with iron, at a sharp angle to the handle, so that it points down his back like a roof.
        nu, nv = a.pick(9, 7, 4), a.pick(11, 8, 4)
        u, v = np.meshgrid(np.linspace(-1, 1, nu), np.linspace(0, 1, nv), indexing="ij")
        root = high - way * 0.035
        fall = unit(-way * 0.60 + np.array([0, 1.0, 0]) * 0.52 + side * 0.10)
        long, wide = 0.300, 0.074 + 0.012 * v
        G = root + side * (u * wide)[..., None] + fall * (v * long)[..., None] + np.cross(side, fall) * (0.008 * (1 - u ** 2))[..., None]
        out = np.broadcast_to(np.cross(side, fall), G.shape)
        out = out if out[0, 0, 1] > 0 else -out
        cut = int(nv * 0.52)
        for part, mat, thick in ((slice(0, cut + 1), "WoodHandle", 0.016), (slice(cut, None), "IronForged", 0.010)):
            P = G[:, part]
            plate(a, P if (np.cross(P[1, 0] - P[0, 0], P[0, 1] - P[0, 0]) @ out[0, 0]) > 0 else P[::-1], thick, grain_uv(mat, (v * long)[:, part], (u * wide)[:, part], "hoe"), mat, out[:, part], tone=0.42, dirt=np.clip(0.35 + 0.35 * v[:, part], 0, 0.8))
        tube(a, [high - way * 0.055, high + way * 0.018], [0.022, 0.018], "WoodHandle", "hoe head", 8, squash=0.8, tone=0.35, dirt=0.4)
        for f in (0.33, 0.66):                         # the rope goes round it twice where it lies on him
            at = low * (1 - f) + high * f
            t = np.linspace(0, 2 * math.pi, 13)
            e2 = np.cross(way, side)
            for k in (-1, 0, 1):
                tube(a, at + way * 0.007 * k + (np.cos(t)[:, None] * side + np.sin(t)[:, None] * e2) * 0.0185, 0.0040, "Rope", ("hoe tie", f, k), 5, caps=(False, False), tone=0.5, dirt=0.35)
    sling(a, tree, 0.018, key="hoe sling")


def gourds(a, tree):
    """Two big gourds, corked, on a rope round his waist: whoever cannot swim floats on them. They stand out on both sides of his back."""
    belly = np.array([(0.000, 0.004), (0.004, 0.030), (0.018, 0.060), (0.045, 0.084), (0.078, 0.091), (0.108, 0.080), (0.132, 0.055), (0.146, 0.038), (0.156, 0.037), (0.172, 0.049), (0.194, 0.056), (0.214, 0.047), (0.228, 0.027), (0.238, 0.014), (0.252, 0.0105)])
    with a.rigid(pelvis=0.75, spine_01=0.25):
        for s, x, z, lean, size in ((1, 0.128, 0.830, 16, 1.0), (-1, -0.120, 0.865, -22, 0.90)):
            c, w = math.cos(math.radians(lean)), math.sin(math.radians(lean))
            up = np.array([w * 0.9, -0.14, c])
            up = unit(up)
            e1 = unit(np.cross(up, [0, 1.0, 0]))
            e2 = np.cross(up, e1)
            foot = town.on_back(tree, x * 0.72, 0.905) * [0, 1, 0] + [x, 0.074 * size, z]

            def turnip(part, size=size):
                lathe(part, belly * size, "Gourd", axis="z", sides=(24, 16, 9), shape=lambda t: np.stack([1 + 0.03 * np.cos(t + s), 1 + 0.03 * np.sin(2 * t)]), tone=0.45, dirt=0.30)
                tube(part, [(0, 0, 0.246 * size), (0, 0, 0.268 * size)], [0.0085, 0.0100], "WoodPale", "cork", 8, tone=0.4, dirt=0.3)
            wear.borrow(a, turnip, foot, np.stack([e1, e2, up], 1), detail=1)
            waist = foot + up * 0.151 * size
            t = np.linspace(0, 2 * math.pi, a.pick(19, 13, 8))
            for k in (-1, 0, 1):
                tube(a, waist + up * 0.0062 * k + (np.cos(t)[:, None] * e1 + np.sin(t)[:, None] * e2) * (0.0405 * size), 0.0044, "Rope", ("gourd tie", s, k), 5, caps=(False, False), tone=0.5, dirt=0.35)
            belt = town.on_back(tree, x * 0.55, 0.965)
            rope(a, catmull(np.array([waist - e2 * 0.034, waist * 0.5 + belt * 0.5 + [0, 0.008, 0.012], belt + [0, 0.004, 0]]), 5), 0.0056, ("gourd rope", s), "Rope", smooth=False, tone=0.5, dirt=0.35)


def one_shoulder(d, first_mat="LacquerBrown"):
    """The guard of a left shoulder and nothing on the right one: his left side goes first, so that is where it belongs."""
    a, tied = d.outfit, d.tree()
    first = len(a.V)
    wear.shoulder_plates(a, d.J, first_mat, "ClothUmber", width=0.225, height=0.215, rows=5, curve=1.00, out=-0.002, chipped=1.0, tied=tied, splay=0.012, swing=0.48, trunk=0.42, cord=0.0024)
    before_ = sum(len(V) for V in a.V[:first])
    P = np.concatenate(a.V)
    starts = np.concatenate([[0], np.cumsum([len(V) for V in a.V])])
    hidden = np.zeros(len(P), bool)
    for k in range(first, len(a.V)):                    # whole pieces: a cord that is cut in the middle is a worm
        if a.V[k][:, 0].mean() < 0:
            hidden[starts[k]:starts[k + 1]] = True
    assert not hidden[:before_].any()
    wear.drop_faces(a, hidden)


BOWL = 0.182           # half its width


def big_bowl(a, tree):
    """A bowl that holds what three men eat, tied to the back of a boy who has never been full: it stands on him like the shell of a turtle."""
    at = town.on_back(tree, 0.0, 1.155) + [0.0, 0.004, 0.0]
    n, m = a.pick(41, 27, 13), a.pick(11, 8, 5)
    t, f = np.linspace(0, 2 * math.pi, n)[:, None], np.linspace(0, 1, m)[None]
    turn = np.array([[1.0, 0, 0], [0, 0, 1.0], [0, -1.0, 0]])          # its opening lies on his back, the foot looks behind him
    r = BOWL * np.cos(f * math.pi / 2 * 0.86) ** 0.62
    h = 0.082 * np.sin(f * math.pi / 2)
    G = np.stack(np.broadcast_arrays(r * np.cos(t), r * np.sin(t), h), -1) @ turn.T
    G = G * [1, 1, 1] + at
    G[-1] = G[0]
    mid = at + [0, 0.02, 0]
    worn = np.clip(0.30 + 0.25 * noise(G, 14.0, 7) + 0.35 * (np.broadcast_to(f, G.shape[:2]) < 0.10), 0, 0.9)
    with a.rigid(spine_01=0.55, spine_02=0.45):
        plate(a, G, 0.0085, grain_uv("WoodHandle", t * BOWL, f * 0.16 - 0.08, "bowl"), "WoodHandle", G - mid, tone=np.clip(0.45 + 0.2 * noise(G, 30.0, 8), 0, 1), dirt=worn)
        q = np.linspace(0, 2 * math.pi, a.pick(25, 17, 9))
        for y, rad, thick in ((0.080, 0.056, 0.0085), (0.090, 0.056, 0.0065)):                 # the ring it stands on
            tube(a, at + np.stack([rad * np.cos(q), 0 * q + y, rad * np.sin(q)], -1), thick, "WoodHandle", ("foot", y), 6, caps=(False, False), tone=0.35, dirt=0.4)
        for s in (-1, 1):                               # tied crosswise over the back, or it would knock at every step
            w = np.linspace(-1, 1, a.pick(15, 11, 7))
            x, z = w * BOWL * 0.74, s * w * BOWL * 0.74
            y = 0.012 + 0.082 * np.sqrt(np.clip(1 - (np.hypot(x, z) / BOWL) ** 2.6, 0, 1))
            rope(a, at + np.stack([x, y, z], -1), 0.0050, ("bowl cord", s), "Rope", smooth=False, tone=0.55, dirt=0.3)


# The nine --------------------------------------------------------------------------------------------------------------------------------
def matsukichi(d):
    """He talks, so he is out of breath. A short jacket in the yellow of his village, a breast plate from the field and the leash of his dog."""
    a = d.outfit
    d.firm = True
    d.trousers(mat="ClothUmber", loose=0.014, low=0.41, tone=0.45)
    wear.shin_wraps(a, d.surface, d.J, "HempDyed", 26, 16)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(1.0, 0.985)
    robe = len(a.V)
    d.kosode(Cut(step=0.0145, length=0.72, cuff=0.530, sleeve=0.27, wrist=0.19, mat="ClothMustard", band="ClothUmber", shirt="", fine=False, worn=1.4, fray=100,
                 patches=(([(.43, .06), (.50, .055), (.495, -.03), (.435, -.025)], "ClothBrown", 0.5),)), shell, bound=True)
    wear.under_belt(a, robe, shell)
    plate_ = len(a.V)
    wear.cuirass(a, shell, "LacquerBrown", rows=5, cols=48, chipped=1.15, trim=True, bulge=0.0010, rivets=14)
    wear.skirt_plates(a, shell, "LacquerBrown", "ClothUmber", panels=6, rows=3, length=0.185, flare=0.046, chipped=1.1, follow=0.90)
    wear.belt(a, d.cloth, 0.985, "HempDyed", 0.040, turns=1, bulk=0.022, kept=True)
    sling_on_plate(a, plate_, "leash sling")
    leash(a, d.tree())
    cord(d)


def choshichi(d):
    """A man of the river: sleeves tied back from long arms, legs bare below the knee as in a boat, the hat on his back."""
    a = d.outfit
    d.trousers(mat="ClothSoot", loose=0.020, low=0.480, tone=0.45)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.322, length=0.66, cuff=0.420, sleeve=0.265, wrist=0.210, neck=0.092, v_depth=0.270, mat="ClothSlate", band="HempBlack", shirt="", fine=False, worn=1.5, fray=130, gather=0.09,
                 patches=(([(.08, -.10), (.18, -.105), (.175, -.21), (.085, -.205)], "HempDyed", 0.5),)))
    wear.belt(a, d.cloth, 0.950, "ClothUmber", 0.052, turns=2, bow=False, squats=True, snug=True)
    town.tasuki(a, "HempDyed", 0.024, low=1.085)
    hat_on_back(a, d.tree())
    cord(d)


def genkichi(d):
    """The oldest, dressed as in the ferry of chapter 4: cloth over head and cheeks, earth on his knees and in the bag. Now the hoe is on his back."""
    a = d.outfit
    red.ferry_old(d)
    hoe(a, d.tree())
    cord(d, over=True)


def sahei(d):
    """He is afraid of water. The jacket is stuffed for warmth, and what he has tied to his back is for the river."""
    a = d.outfit
    d.trousers(mat="ClothSlate", loose=0.022, low=0.43, tone=0.45)
    wear.shin_wraps(a, d.surface, d.J, "ClothUmber", 24, 15)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.330, length=0.74, cuff=0.550, sleeve=0.30, wrist=0.205, neck=0.086, v_depth=0.220, mat="ClothLeaf", band="ClothUmber", shirt="ClothUmber", fine=False, worn=1.2, fray=90,
                 patches=(([(-.21, .30), (-.10, .295), (-.105, .41), (-.205, .415)], "ClothMoss", 0.5), ([(.10, -.08), (.20, -.085), (.195, -.19), (.105, -.185)], "ClothBrown", 0.5))))
    wear.belt(a, d.cloth, 0.950, "Rope", 0.034, turns=2, squats=True, snug=True)
    gourds(a, d.tree())
    cord(d)


def tomekichi(d):
    """Everything he does comes from the left, and he is sorry for it: one guard, on the shoulder on which nobody else wears one alone."""
    a = d.outfit
    d.firm = True
    d.trousers(mat="HempBlack", loose=0.014, low=0.41, tone=0.45)
    wear.shin_wraps(a, d.surface, d.J, "ClothSoot", 26, 16)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(0.995, 0.98)
    robe = len(a.V)
    d.kosode(Cut(step=0.0145, length=0.72, cuff=0.545, mat="ClothPlum", band="HempBlack", shirt="", fine=False, worn=1.4, fray=100,
                 patches=(([(-.49, .06), (-.42, .055), (-.425, -.03), (-.485, -.025)], "ClothSoot", 0.5),)), shell, bound=True)
    wear.under_belt(a, robe, shell)
    wear.cuirass(a, shell, "LacquerBrown", rows=5, cols=48, chipped=1.0, trim=True, bulge=0.0010, rivets=14)
    wear.skirt_plates(a, shell, "LacquerBrown", "ClothUmber", panels=6, rows=3, length=0.185, flare=0.046, chipped=1.0, follow=0.90)
    one_shoulder(d)
    wear.arm_guards(a, d.surface, d.J, "HempBlack", "LacquerBrown", sides="l", hand=False, splints=4, upper=0.060, chipped=1.0)
    wear.belt(a, d.cloth, 0.985, "HempBlack", 0.040, turns=1, bulk=0.022, kept=True)
    cord(d)


def kogo(d):
    """Fourteen. Everything on him belongs to a man: the breast plate reaches over his hips and stands off his neck. Only the bowl is his own."""
    a = d.outfit
    d.firm = True
    d.trousers(mat="HempDyed", loose=0.020, low=0.45, tone=0.45)
    wear.shin_wraps(a, d.surface, d.J, "Hemp", 20, 15, sides="l")
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(1.105, 1.115, 0.04)
    robe = len(a.V)
    d.kosode(Cut(step=0.0142, half=0.338, length=0.80, cuff=0.500, sleeve=0.32, wrist=0.26, neck=0.092, v_depth=0.265, mat="LinenIndigo", band="HempBlack", shirt="Hemp", fine=False, worn=1.4, fray=110,
                 patches=(([(-.22, -.10), (-.11, -.10), (-.115, -.22), (-.215, -.22)], "HempDyed", 0.5),)), shell, bound=True)
    wear.under_belt(a, robe, shell)
    plate_ = len(a.V)
    wear.cuirass(a, shell, "LacquerBlack", rows=5, cols=48, chipped=1.1, trim=True, bulge=0.0010, rivets=14)
    wear.skirt_plates(a, shell, "LacquerBlack", "Rope", panels=6, rows=4, length=0.245, flare=0.060, chipped=1.1, follow=0.90)
    wear.belt(a, d.cloth, 0.985, "Rope", 0.030, turns=2, bulk=0.040, kept=True)
    big_bowl(a, d.tree())
    sling_on_plate(a, plate_, "bowl sling")
    cord(d)


# The castle --------------------------------------------------------------------------------------------------------------------------------
def attendant(d, robe="ClothSoot", skirt="ClothUmber", sash="ClothBlack", hem=0.185, extra=None):
    """A man who has sat behind the lord for years: stiff shoulders of deep blue, no crest on them, and since tonight guards on arms and shins.
    Wings and wide trousers make the shape. Nothing on him is white."""
    a = d.outfit
    d.bare_legs()
    red.under_shin_guards(d, "HempBlack", 14, 13, lining=True)
    wear.shin_guards(a, d.surface, d.J, "LacquerBlack", "ClothBlack", chipped=0.35)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.320, length=0.550, cuff=0.540, sleeve=0.270, wrist=0.190, v_depth=0.205, mat=robe, band=robe, shirt="ClothUmber", fine=False, worn=0.35))
    town.closed_sides(a, robe, low=0.980)
    wear.hakama(a, d.surface, d.J, d.V, skirt, hem=hem, tone=0.45, pleats=5, fork=0.40)
    town.tucked(a)
    wear.arm_guards(a, d.surface, d.J, "HempBlack", "LacquerBlack", hand=True, splints=5, upper=0.085, chipped=0.35)
    first = len(a.V)
    wear.stiff_vest(a, d.tree(), "ClothNight", wing=0.262, tone=0.45, neck=1.43, sewn=True, cut=0.170)
    wear.under_vest(a, first)
    wear.give_way(a, first, d.surface)
    wear.belt(a, d.cloth, 0.975, sash, 0.062, turns=0, bow=False, tone=0.40, bulk=0.032, widest=0.190)
    wear.short_sword(a, tails=False)
    if extra:
        extra(d)


def second_scarf(d):
    """Matashiro has put another cloth round his neck, because it draws up there."""
    red.wound(d.outfit, [d.surface.tree], np.array([0.0, 0.004, 1.424]), 0.020, 0.046, "ClothRust", "scarf", turns=3, lift=0.007, span=0.30, tone=0.45)
    tree = d.tree()
    town.sash_end(d.outfit, tree, -0.040, 1.395, 0.255, 0.050, "ClothRust", "scarf end", behind=True, drift=-0.03, tone=0.45, hips=0.0)
    town.knot(d.outfit, town.on_back(tree, -0.040, 1.405), "ClothRust", 0.62, tone=0.45)


def brow_plate(d):
    with d.gear.rigid(head=1.0):
        town.forehead_plate(d.gear, d.head)


def keep_monk(d):
    """The monk of the keep. He has read out the same names every evening for forty years; the voice has carried further than the sword arm. Bare
    skull, a long robe of brown, a stole over it, the book in a case at his left hip and room at the right one for the sticks he claps with."""
    a = d.outfit
    d.trousers(mat="ClothSoot", loose=0.026, low=0.41, tone=0.40)
    wear.shin_wraps(a, d.surface, d.J, "HempBlack", 24, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0145, half=0.334, length=1.060, cuff=0.600, sleeve=0.370, wrist=0.200, bag=(0.03, 0.08), v_depth=0.205, mat="ClothUmber", band="ClothBlack", shirt="ClothOchre", fine=False, worn=0.8, fray=60, gather=0.07))
    town.closed_sides(a, "ClothUmber")
    wear.belt(a, d.cloth, 0.955, "ClothBlack", 0.050, turns=1, bow=False, tone=0.35, bulk=0.010, squats=True)
    wear.stole(a, d.tree(), [(0.095, 0.050, 1.390), (0.100, -0.020, 1.402), (0.095, -0.085, 1.360), (0.050, -0.130, 1.240), (-0.010, -0.140, 1.120), (-0.075, -0.125, 1.000), (-0.145, -0.070, 0.920), (-0.170, 0.010, 0.920), (-0.130, 0.085, 1.000), (-0.040, 0.110, 1.120),
                             (0.030, 0.105, 1.240), (0.075, 0.090, 1.340), (0.095, 0.050, 1.390)], 0.120, "ClothOchre", tone=0.35)
    book_case(a, d.tree())
    earlier.beads(a, d.J)


def book_case(a, tree):
    """A flat case of glued paper on a cord at the left hip. SM_NameRoll_A comes out of it when he reads; empty, it stands open."""
    at = town.on_back(tree, -0.030, 0.905, (1.0, 0, 0)) + [0.024, 0.0, -0.035]
    with a.rigid(pelvis=0.80, thigh_l=0.20):
        for y0, y1, x0, x1, z0, z1, tone in ((-0.040, 0.040, -0.017, -0.012, -0.10, 0.10, 0.4), (-0.040, 0.040, 0.012, 0.017, -0.10, 0.085, 0.5), (-0.040, -0.035, -0.013, 0.013, -0.10, 0.095, 0.35), (0.035, 0.040, -0.013, 0.013, -0.10, 0.095, 0.35), (-0.038, 0.038, -0.013, 0.013, -0.10, -0.095, 0.3)):
            box(a, at, (x0, y0, z0), (x1, y1, z1), "LeatherWork", tone, 0.3)
        for s in (-1, 1):
            tube(a, catmull(np.array([at + [0.0, s * 0.034, 0.080], at + [-0.004, s * 0.026, 0.110], at + [-0.018, s * 0.018, 0.150]]), 4), 0.0030, "ClothBlack", ("case cord", s), 5, tone=0.4)


def box(a, at, low, high, mat, tone, dirt):
    x, y, z = zip(low, high)
    V = np.array([(x[i], y[j], z[k]) for i in (0, 1) for j in (0, 1) for k in (0, 1)]) + at
    F = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    uv = np.concatenate([(V[list(f)][:, [k for k in range(3) if k != axis]]) / TILES[layout(mat)] for f, axis in zip(F, (0, 0, 1, 1, 2, 2))])
    a.add(V, F, uv, mat, tone=tone, dirt=dirt)


# The player and his last enemy ------------------------------------------------------------------------------------------------------------
def taisho(d):
    """Sakichi, commander. The coat of a general over what he already wears: undyed hemp like his flag, faced with the blue of his own jacket, and nothing on
    its back. The jacket with Alin's patches, the leg wraps and the sandals are the same as ever; for the coat he has left the shoulder plates away.
    He has tied it like a sack, with a rope, and the sickle is in the rope."""
    a = d.outfit
    d.trousers(mat="ClothGrey", loose=0.014, low=0.41, tone=0.35)
    wear.shin_wraps(a, d.surface, d.J)
    wear.sandals(a, d.surface, d.V, d.J)
    tree = d.tree()
    town.patched(a, tree, [(-0.150, 0.622), (-0.072, 0.615), (-0.078, 0.530), (-0.144, 0.536)], "LinenIndigo", "knee", bones=dict(thigh_r=1.0), tone=0.55)
    town.mended(a, tree, [(0.080, 0.632), (0.104, 0.594), (0.098, 0.548), (0.120, 0.516)], "leg", "ClothGrey", bones=dict(thigh_l=1.0))
    shell = wear.Shell(1.0, 0.985)
    robe = len(a.V)
    d.kosode(Cut(fray=420, length=0.62, patches=(
        ([(.440, .078), (.538, .070), (.532, -.018), (.446, -.012)], "HempDyed", 0.60),
        ([(-.178, .072), (-.092, .058), (-.086, .152), (-.170, .160)], "HempDyed", 0.72),
        ([(.095, -.17), (.185, -.165), (.18, -.255), (.10, -.25)], "HempDyed", 0.40),
        ([(-.545, .060), (-.470, .066), (-.474, -.022), (-.541, -.030)], "Hemp", 0.35))), shell, bound=True)
    wear.under_belt(a, robe, shell)
    first = len(a.V)
    wear.cuirass(a, shell, "LacquerBlack", rows=6, cols=48, chipped=0.45, lace="HempWhite", straps="LeatherWork", trim=True, bulge=0.0060, pairs=18)
    wear.skirt_plates(a, shell, "LacquerBlack", "HempWhite", panels=7, rows=4, length=0.235, flare=0.055, dense=False, chipped=0.45)
    no_cords(a, first)
    starts = np.cumsum([0, *(len(V) for V in a.V)])
    P = np.concatenate(a.V)
    wear.drop_faces(a, (np.arange(len(P)) >= starts[first]) & (np.abs(P[:, 0]) > 0.148) & (P[:, 2] > 1.232))         # the corners at the armholes: only the shoulder plates hid them
    coat = len(a.V)
    jinbaori(a, d.tree(), "HempWhite", "LinenIndigo", low=(0.700, 0.655), tied=TIED)
    for k in range(coat, len(a.V)):
        a.given[k] = tied_weights(a.V[k])
    under_the_coat(a, first, coat)
    tied_rope(a, gear.worn_since(a, first))
    town.sickle_behind(a, d.tree())


TIED = 0.992            # height of the rope that Sakichi has round his coat: between the breast plate, which ends above it, and the tassets, which begin below


def no_cords(a, first):
    """The white cords between breast plate and tassets are taken away: they go half with the one and half with the other, and when he kneels they
    stand out through the rope like needles."""
    drop = {k for k, bones in enumerate(a.pieces) if bones == {"pelvis": 0.5, "spine_01": 0.5}}
    starts = np.cumsum([0, *(len(V) for V in a.V)])
    hidden = np.zeros(starts[-1], bool)
    for k in range(first, len(a.V)):
        hidden[starts[k]:starts[k + 1]] = np.isin(a.piece[k], list(drop))
    wear.drop_faces(a, hidden)


def tied_weights(V):
    """How a coat moves that is tied with a rope: on the breast plate as the breast plate, in the rope as the rope, over the shoulders as the jacket below it.
    Below the rope each half in front goes for three quarters with its thigh, so that it folds into the lap when he kneels and no knee comes through when he runs;
    behind it goes with the tassets, and below them it follows the legs only a little, or he would kneel on it."""
    x, y, z = V.T
    up, own = smoothstep(TIED + 0.012, TIED + 0.050, z), smoothstep(1.235, 1.330, z)
    front = smoothstep(0.03, -0.03, y)
    leg = front * np.interp(z, [0.70, 0.78, 0.86, 0.90, 0.94, 0.975], [0.78, 0.76, 0.62, 0.42, 0.15, 0.0]) + (1 - front) * (0.13 * smoothstep(0.96, 0.90, z) + 0.17 * smoothstep(0.76, 0.66, z))
    left = np.where(front > 0.5, smoothstep(-0.02, 0.02, x), smoothstep(-0.10, 0.10, x))
    spine = 0.30 * smoothstep(TIED - 0.050, TIED, z)
    rest = (1 - up) * (1 - leg)
    return {None: up * own, "spine_02": 0.75 * up * (1 - own), "spine_03": 0.25 * up * (1 - own), "spine_01": rest * spine, "pelvis": rest * (1 - spine),
            "thigh_l": (1 - up) * leg * left, "thigh_r": (1 - up) * leg * (1 - left)}


def tied_rope(a, tree):
    """Two turns of straw rope round the coat, drawn tight: thinner than the sash that he wore before, because in the talks his left hand lies on the
    sheath just there. The knot sits in front on his right, and its two ends hang down on the coat."""
    n, r = a.pick(120, 60, 30), 0.0080
    t = np.linspace(0, 2 * math.pi, n + 1)
    way = np.stack([np.cos(t), np.sin(t), 0 * t], -1)
    middle = np.array([0.0, -0.022, 0.0])
    with a.rigid(pelvis=0.70, spine_01=0.30):
        for turn, z in enumerate((TIED - 0.0080, TIED + 0.0080)):
            lean = 0.004 * np.sin(t + 0.7 + 2.2 * turn)
            R = np.zeros(n + 1)
            for i in range(n):
                for up in (-0.016, -0.008, 0.0, 0.008, 0.016):          # the ends of the plates below and above it
                    hit = tree.ray_cast(Vector(middle + way[i] * 0.45 + [0, 0, z + lean[i] + up]), Vector(-way[i]), 0.45)[0]
                    if hit is not None:
                        R[i] = max(R[i], math.hypot(hit[0], hit[1] + 0.022))
            R[-1] = R[0]
            for _ in range(8):                                  # taut over what is hollow, but only a little: the hand needs the place
                B = np.maximum(R[:-1], np.minimum((np.roll(R[:-1], 1) + np.roll(R[:-1], -1)) / 2, R[:-1] + 0.003))
                R = np.append(B, B[0])
            P = middle + way * (R + 0.72 * r)[:, None] + np.stack([0 * t, 0 * t, z + lean], -1)
            wear.laid_cord(a, P, r, ("coat rope", turn), "Rope", a.pick(9, 6, 4), tone=0.55, dirt=0.30)
        at = town.on_back(tree, -0.034, TIED, (0, -1.0, 0)) + [0, -0.013, 0]
        q = np.linspace(0, 2 * math.pi, a.pick(17, 11, 7))[:, None]
        for k, (lean, wide) in enumerate(((0.62, 0.021), (-0.50, 0.017))):              # a loop over both turns, and one round that
            axis = np.array([math.sin(lean), 0.0, math.cos(lean)])
            tube(a, at + axis * np.cos(q) * wide + np.array([0, -1.0, 0]) * (np.sin(q) * 0.011 + 0.002 * k), r * 0.95, "Rope", ("coat knot", k), 7, caps=(False, False), uv_rope=True, tone=0.5, dirt=0.3)
    for k, (dx, long) in enumerate(((-0.022, 0.150), (0.010, 0.105))):
        f = np.linspace(0, 1, a.pick(12, 8, 5))
        P = np.stack([at[0] + dx * np.sqrt(f), 0 * f, at[2] - 0.008 - long * f], -1)
        for i in range(len(f)):
            P[i, 1] = town.on_back(tree, -P[i, 0], P[i, 2], (0, -1.0, 0))[1] - 0.75 * r if i else at[1]
        P[1:, 1] = np.minimum.accumulate(P[1:, 1])
        first = len(a.V)
        wear.laid_cord(a, P, r * 0.92, ("coat end", k), "Rope", a.pick(9, 6, 4), tone=0.55, dirt=0.3)
        for i in range(first, len(a.V)):
            a.given[i] = tied_weights(a.V[i])


def jinbaori(a, tree, mat, lining, wide=0.208, low=(0.640, 0.560), opening=0.088, gap=0.010, down=-32, far=0.32, hang=None, tied=None):
    """The coat of a general: no sleeves, open in front and at both sides. Each half is one strip that runs from the hem behind over the shoulder to the hem in
    front, and lies on the hull of what is below it, so that no plate and no collar comes through and nothing is torn at its edge. The cloth is measured along
    its way, not by its height: on the shoulder the weave would be drawn long otherwise. `low`: height of the hem in front and behind. `down`: from which angle on
    the hull is measured behind; where a thick belt is worn below the coat it has to be part of it, and `far` further away than it.
    `hang`: over wide trousers the cloth falls from the furthest point that it has touched, this much away from them, behind and in front.
    `tied`: the height of a rope round it. There it is drawn together and lies on what is below it, and between front and back both hips stay free: at the
    left one is the sheath, and a hand on it."""
    nu, nv = a.pick(15, 9, 5), a.pick(77, 43, 23)
    first = len(a.V)
    columns = np.linspace(0.004, wide, 15)
    middle = np.array([0.010, 1.300])                                       # y and z from which the hull is seen
    turn = np.radians(np.linspace(down, 212, 62))                            # from behind below, over the top, to the front below
    R = np.zeros((len(columns), len(turn)))
    for i, x in enumerate(columns):
        for j, q in enumerate(turn):
            way = np.array([0.0, math.cos(q), math.sin(q)])
            for side in (1, -1):
                hit = tree.ray_cast(Vector(np.array([side * x, *middle]) + way * far), Vector(-way), far - 0.02)[0]
                if hit is not None and hit[2] < 1.452 - 0.6 * max(0.0, 0.075 - x):          # not the neck, nor the collar that stands at it
                    R[i, j] = max(R[i, j], (hit[1] - middle[0]) * way[1] + (hit[2] - middle[1]) * way[2])
    R = np.maximum(R, 0.045)
    for _ in range(3):                                                      # hull across the shoulders, too: no dent between neck and shoulder strap
        R[1:-1] = np.maximum(R[1:-1], (R[:-2] + R[2:]) / 2)
    for i in range(len(columns)):
        P = np.stack([R[i] * np.cos(turn), R[i] * np.sin(turn)], -1)
        support = np.array([(P @ np.array([math.cos(q), math.sin(q)])).max() for q in turn])       # and in its own plane
        R[i] = np.array([min(support[k] / max(math.cos(q - turn[k]), 1e-3) for k in range(len(turn)) if abs(q - turn[k]) < 1.2) for q in turn])
    for _ in range(4):
        R[1:-1] = (R[:-2] + 2 * R[1:-1] + R[2:]) / 4
        R[:, 1:-1] = (R[:, :-2] + 2 * R[:, 1:-1] + R[:, 2:]) / 4

    def fall(x, y, top, bottom, way):
        """y and z of cloth that hangs down from `top`, behind (way 1) or in front (-1)."""
        points = []
        for z in np.linspace(top, bottom, 14)[1:]:
            for q in np.linspace(-wide, wide, 23):
                hit = tree.ray_cast(Vector((q, way * 0.60, z)), Vector((0, -way, 0)), 0.60)[0]
                if hit is not None:                    # it also spans from one buttock to the other
                    y = way * max(way * y, way * hit[1] + hang - 0.6 * max(0.0, abs(abs(q) - x) - 0.03 - 0.10 * (abs(q) > x)))
            points.append([y, z])
        return points

    if tied:
        across, heights = np.linspace(-0.20, 0.20, 41), np.arange(0.700, 1.240, 0.006)
        relief = {}
        for way in (1, -1):                                                 # how far out one touches something, behind and in front
            hits = [[tree.ray_cast(Vector((x, way * 0.60, z)), Vector((0, -way, 0)), 0.60)[0] for z in heights] for x in across]
            F = np.array([[-1.0 if h is None else way * h[1] for h in row] for row in hits])
            F = np.maximum(F, F[::-1])
            for k in range(1, len(heights)):                                # below the tassets it falls straight down
                j = len(heights) - 1 - k
                F[:, j] = np.maximum(F[:, j], F[:, j + 1] - (0.0 if heights[j] < 0.80 else 9.0))
            for _ in range(2):
                F[1:-1] = np.maximum(F[1:-1], np.maximum(F[:-2], F[2:]))
            F[:, 1:-1] = np.maximum(F[:, 1:-1], np.maximum(F[:, :-2], F[:, 2:]))
            for _ in range(3):
                F[1:-1] = (F[:-2] + 2 * F[1:-1] + F[2:]) / 4
                F[:, 1:-1] = (F[:, :-2] + 2 * F[:, 1:-1] + F[:, 2:]) / 4
            relief[way] = F

    def half(side, facing):
        """Its middle, or the `facing`: the cloth is turned over at the front edge, and that is a piece of its own, not a band on top of the other. Two skins
        that lie on each other cross as soon as he moves."""
        lines = []
        for u in np.linspace(0, 1, nu):
            x_ = u * wide
            i = np.interp(max(x_, 0.03), columns, np.arange(len(columns)))
            r = R[int(i)] * (1 - i % 1) + R[min(int(i) + 1, len(columns) - 1)] * (i % 1) + gap
            Y, Z = middle[0] + r * np.cos(turn), middle[1] + r * np.sin(turn)
            back, front = [Y[0], low[1]], [Y[-1], low[0]]
            back[0] += 0.030 + 0.012 * u
            front[0] -= 0.012
            tail, skirt = [back], [front]
            if hang is not None:
                tail, skirt = fall(x_, Y[0], Z[0], low[1], 1)[::-1], fall(x_, Y[-1], Z[-1], low[0], -1)
            line = np.concatenate([tail, np.stack([Y, Z], -1), skirt])
            run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))])
            top = run[len(tail) + int(np.argmax(Z))]
            where = np.concatenate([np.linspace(0, top, nv // 2 + 1), np.linspace(top, run[-1], nv - nv // 2)[1:]])
            lines.append(np.stack([np.interp(where, run, line[:, 0]), np.interp(where, run, line[:, 1]), where - top], -1))
        L = np.array(lines)
        u = np.linspace(0, 1, a.pick(5, 4, 3) if facing else nu)[:, None]
        along = np.repeat(L[:1, :, 2], len(u), axis=0) if facing else L[..., 2]                                                  # below 0 behind, above 0 in front
        inner = np.interp(along, [-0.060, -0.045, -0.015, 0.03, 0.10, 0.9], [0.0, 0.040, 0.082, 0.088, opening, opening + 0.010])
        outer = wide + 0.030 * smoothstep(0.30, 0.75, np.abs(along)) + 0.012 * smoothstep(0.55, 0.85, -along)
        band = 0.046
        if tied:
            z = L[..., 1].mean(0)[None]
            gathered = np.where(along > 0, smoothstep(1.26, tied + 0.02, z), 0.0)
            inner = inner - (inner - 0.036) * gathered + 0.012 * gathered * smoothstep(tied, low[0], z)
            narrow = np.where(along > 0, np.interp(z, [low[0], 0.90, tied, 1.34], [0.146, 0.122, 0.104, 0.204]), np.interp(z, [low[1], 0.88, tied, 1.34], [0.158, 0.149, 0.143, 0.206]))
            for _ in range(8):
                narrow[:, 1:-1] = (narrow[:, :-2] + 2 * narrow[:, 1:-1] + narrow[:, 2:]) / 4
            outer = np.where(np.abs(along) > 0.05, narrow, outer)
            band = 0.046 - 0.018 * gathered
        x = np.maximum(inner - 0.014 * smoothstep(0.03, -0.03, along) * (1 - u), 0.001) + band * u if facing else inner + (outer - inner) * u + 0.041 * smoothstep(-0.058, -0.040, along) * (1 - u)
        # y and z were taken at the place u * wide of the shoulder; where the edge has moved, they move along with it
        G = np.empty(x.shape + (3,))
        for j in range(nv):
            G[:, j, 0] = side * x[:, j]
            for c in (0, 1):
                G[:, j, 1 + c] = np.interp(x[:, j], np.linspace(0, wide, nu), L[:, j, c])
        if tied:
            for way in (1, -1):
                Q = np.stack([np.interp(G[..., 0], across, np.arange(len(across))), np.interp(G[..., 2], heights, np.arange(len(heights)))], -1)
                i, j = np.minimum(Q[..., 0].astype(int), len(across) - 2), np.minimum(Q[..., 1].astype(int), len(heights) - 2)
                p, q = Q[..., 0] - i, Q[..., 1] - j
                F = relief[way]
                on = (F[i, j] * (1 - p) + F[i + 1, j] * p) * (1 - q) + (F[i, j + 1] * (1 - p) + F[i + 1, j + 1] * p) * q
                pleat = 0.0036 * np.exp(-((G[..., 2] - tied) / 0.075) ** 2) * (1 + np.sin(2 * math.pi * 26 * x + 1.2 * noise(np.stack([x * 9, 0 * x + way, 0 * x], -1), 1.0, 3)))
                mine = (along * way < 0) * smoothstep(1.215, 1.110, G[..., 2])
                G[..., 1] = G[..., 1] * (1 - mine) + way * (on + 0.0075 + pleat) * mine
        fold = smoothstep(0.30, 0.65, np.abs(along)) * 0.0075 * noise(np.stack([x * 19, 0 * x + 5 * np.sign(along), along * 1.3], -1), 1.0, 14)
        G[..., 1] += np.where(along < 0, 1, -1) * (fold + 0.003)
        N = np.cross(np.gradient(G, axis=0), np.gradient(G, axis=1))
        N = unit(N) * np.sign((N * (G - [0, middle[0], middle[1]])).sum(-1).mean())
        return G + N * 0.0022 if facing else G, N, x, along
    # The facing runs from the hem of one side round the neck to the hem of the other.
    for side in (1, -1):
        for facing, stuff in ((False, mat), (True, lining)):
            G, N, x, along = half(side, facing)
            keep = np.nonzero(along[0] > (-0.052 if facing else -9.0))[0]
            G, N, x, along = G[:, keep], N[:, keep], x[:, keep], along[:, keep]
            uv = np.stack([side * x, along], -1) / TILES[layout(stuff)]
            if side < 0:
                G, N, uv = G[::-1], N[::-1], uv[::-1]
            hem = smoothstep(0.985, 1.0, np.abs(G[..., 0]) / np.abs(G[..., 0]).max(0))
            plate(a, G, 0.0060, uv, stuff, N, tone=np.clip(0.44 + 0.20 * fbm(G, 8.0, 3, 4) + 0.2 * hem, 0, 1) if not facing else 0.42, dirt=0.06)
    # Behind the neck both ends meet below a short standing collar.
    q = np.linspace(-1, 1, a.pick(15, 9, 5))
    G, N, _, along = half(1, True)
    k = int(np.argmin(np.abs(along[0] + 0.030)))
    base = G[0, k]
    arc = np.stack([base[0] * 1.12 * np.sin(q * 1.35) / math.sin(1.35), base[1] - 0.012 + (0.024 + 0.010) * np.cos(q * 1.35), base[2] - 0.010 + 0.004 * q ** 2], -1)
    h = np.linspace(0, 1, 4)
    C = arc[:, None] + (h[None] * (1 - np.abs(q[:, None]) ** 3))[..., None] * np.array([0, 0.002, 0.021]) + (h[None] * np.abs(q[:, None]) ** 3)[..., None] * np.array([0, -0.004, 0.003])         # it runs out into the facing
    out = np.stack([np.sin(q * 1.35), np.cos(q * 1.35), 0 * q + 0.2], -1)
    plate(a, C, 0.0040, np.stack(np.broadcast_arrays((q * 0.09)[:, None], (h * 0.03)[None]), -1) / TILES[layout(lining)], lining, np.broadcast_to(out[:, None], C.shape), tone=0.42, dirt=0.08)
    for k in range(first, len(a.V)):
        a.laid[k] = 0.110
    a.off_the_arm(first)


def under_the_coat(a, first, coat, reach=0.20, edge=0.020):
    """Plates that nobody sees below a coat are taken away. The coat goes with the cloth and a plate with its bone, so in every stride one came through the
    other. A face stays if anything within `edge` of its middle is open, or one would look into nothing. On the shoulders the coat is above and not beside."""
    ends = np.cumsum([0, *(len(V) for V in a.V)])
    P, tree, keep = np.concatenate(a.V), gear.worn_since(a, coat), []
    for f in a.faces:
        gone = False
        if ends[first] <= f[0] < ends[coat]:
            mid = P[list(f)].mean(0)
            out = np.array([0.55 * mid[0], mid[1], 0.0])
            for way in ([out / max(np.linalg.norm(out), 1e-6)] + ([np.array([0, 0, 1.0])] if mid[2] > 1.30 else [])):
                side = np.array([-way[1], way[0], 0.0]) if way[2] == 0 else np.array([1.0, 0, 0])
                other = np.cross(way, side)
                gone |= all(tree.ray_cast(Vector(mid - way * 0.06 + off * edge), Vector(way), 0.06 + reach)[0] is not None for off in (0 * way, side, -side, other, -other))
            gone |= mid[2] > 1.325 and (mid[1] > -0.01 or abs(mid[0]) > 0.082) or mid[2] > 1.215 and mid[1] > 0.030          # neither back plate nor straps reach up to the collar of the coat
        keep.append(not gone)
    loops = np.repeat(keep, [len(f) for f in a.faces])
    a.uv = [np.concatenate(a.uv)[loops]]
    a.mat, a.faces = [m for m, k in zip(a.mat, keep) if k], [f for f, k in zip(a.faces, keep) if k]


def under_the_sleeve(a, first, last, tree, J, room=0.030, reach=0.14):
    """The part of an arm guard that a wide sleeve covers is taken away: the sleeve hangs, the guard goes with the arm, and at a bent elbow one came through the
    other. A face stays if anything within `room` further down the arm is open; nothing stays above the elbow, for there the sleeve is never open."""
    ends = np.cumsum([0, *(len(V) for V in a.V)])
    P, keep = np.concatenate(a.V), []
    for f in a.faces:
        gone = False
        if ends[first] <= f[0] < ends[last]:
            mid = P[list(f)].mean(0)
            side = "l" if mid[0] > 0 else "r"
            elbow, wrist = J[f"{side}-elbow"], J[f"{side}-hand"]
            along = unit(wrist - elbow)
            out = unit(mid - elbow - along * ((mid - elbow) @ along))
            gone = (mid - elbow) @ along < 0.010 or all(tree.ray_cast(Vector(mid + along * d - out * 0.004), Vector(out), reach)[0] is not None for d in (0.0, room / 2, room))
        keep.append(not gone)
    loops = np.repeat(keep, [len(f) for f in a.faces])
    a.uv = [np.concatenate(a.uv)[loops]]
    a.mat, a.faces = [m for m, k in zip(a.mat, keep) if k], [f for f, k in zip(a.faces, keep) if k]


def genkei_keep(d):
    """The lord of the land, as he waits and as he fights: the black coat of chapter 3, and under it a robe of ash. Of the white that he wears for the dead
    only the collar shows. Guards on arms and shins are all the iron he takes; the hem of his trousers is drawn up."""
    a = d.outfit
    d.bare_legs()
    red.under_shin_guards(d, "HempBlack", 14, 13, lining=True)
    wear.shin_guards(a, d.surface, d.J, "LacquerBlack", "ClothBlack", chipped=0.25)
    wear.sandals(a, d.surface, d.V, d.J)
    robe = len(a.V)
    d.kosode(Cut(step=0.0138, half=0.322, length=0.560, cuff=0.555, sleeve=0.265, wrist=0.200, v_depth=0.185, mat="ClothAsh", band="ClothAsh", shirt="HempBleached", fine=False, worn=0.25, bag=(0.03, 0.08)))
    town.closed_sides(a, "ClothAsh", low=0.980)
    sleeves, guards = gear.worn_since(a, robe), len(a.V)
    wear.arm_guards(a, d.surface, d.J, "HempBlack", "LacquerBlack", hand=True, splints=6, upper=0.105, chipped=0.25)
    under_the_sleeve(a, guards, len(a.V), sleeves, d.J)
    trousers = len(a.V)
    wear.hakama(a, d.surface, d.J, d.V, "ClothLead", hem=0.175, tone=0.42, pleats=5, fork=0.40)
    flat_lap(a, trousers, d.J)
    town.tucked(a)
    belt = len(a.V)
    wear.belt(a, d.cloth, 0.980, "ClothBlack", 0.058, turns=0, bow=False, tone=0.40, bulk=0.028, widest=0.186)
    coat = len(a.V)
    jinbaori(a, d.tree(), "ClothBlack", "ClothMist", wide=0.200, low=(0.600, 0.540), opening=0.080, gap=0.014, down=-52, far=0.50, hang=0.020)
    wear.give_way(a, coat, d.surface, least=0.0075)
    for k in range(coat, len(a.V)):
        a.given[k] = open_weights(a.V[k])
    under_the_coat(a, belt, coat)
    earlier.beads(a, d.J)


def open_weights(V):
    """How the front of an open coat moves below the sash: from the hip on it lies on its thigh, so that it is spread over the lap when he kneels.
    Found by trying all shares in thirteen poses; taken from the trousers alone, the lower corners stood out from the hips like boards."""
    x, y, z = V.T
    mine = smoothstep(0.030, -0.030, y) * smoothstep(1.020, 0.985, z)
    leg = np.interp(z, [0.60, 0.77, 0.82, 0.87, 0.92, 0.975], [0.94, 0.90, 0.84, 0.65, 0.32, 0.0])
    return {None: 1 - mine, "pelvis": mine * (1 - leg), "thigh_l": mine * leg * (x > 0), "thigh_r": mine * leg * (x <= 0)}


def flat_lap(a, first, J, keep=0.45):
    """The wide trousers, added since piece `first`, are deeper in front of the thighs than a hand that lies on them expects: it sank in up to the wrist. There the
    pleats become flatter."""
    hip, knee = (J["l-upper-leg"] + J["r-upper-leg"]) / 2, (J["l-knee"] + J["r-knee"]) / 2
    for V in a.V[first:]:
        z = V[:, 2]
        f = np.clip((hip[2] - z) / (hip[2] - knee[2]), 0, 1)
        front = hip[1] + (knee[1] - hip[1]) * f - np.interp(f, [0, 1], [0.092, 0.066]) - 0.012
        deep = np.maximum(front - V[:, 1], 0)
        V[:, 1] += (1 - keep) * deep * smoothstep(0.93, 0.80, z) * smoothstep(0.35, 0.58, z)


def genkei_last(d):
    """Nothing but a sword. The coat is on the floor, the guards lie on it, the cord of his hair has gone. He has slipped out of the right half of his robe,
    as one does to strike without hindrance. What he has under it is dark: white is the sign of the other side, and of the dead he wears only the collar."""
    a = d.outfit
    d.bare_legs()
    red.under_shin_guards(d, "HempBlack", 14, 13, lining=True)           # of the same colour as the trousers: where a knee presses against them it is no bare knee
    wear.sandals(a, d.surface, d.V, d.J)
    robe = len(a.V)
    d.kosode(Cut(step=0.0138, half=0.326, length=0.560, cuff=0.600, sleeve=0.280, wrist=0.240, mouth=0.185, v_depth=0.200, mat="ClothAsh", band="ClothAsh", shirt="HempBleached", fine=False, worn=0.35, bag=(0.03, 0.08), folds=0.0100, turned=0.036, down=(0.12, 0.73, -0.67)))
    town.closed_sides(a, "ClothAsh", low=0.980)
    slipped_off(a, robe, d, "ClothAsh", "ClothBlack")
    trousers = len(a.V)
    wear.hakama(a, d.surface, d.J, d.V, "ClothLead", hem=0.120, tone=0.42, pleats=5, fork=0.40)
    flat_lap(a, trousers, d.J)
    town.tucked(a)
    wear.belt(a, d.cloth, 0.980, "ClothBlack", 0.058, turns=0, bow=False, tone=0.40, bulk=0.028, widest=0.186)
    tree = d.tree()
    town.sash_end(a, tree, -0.105, 0.985, 0.43, 0.105, "ClothAsh", "empty sleeve", behind=True, drift=-0.05, lift=0.016, tone=0.42, hips=0.4)
    town.sash_end(a, tree, -0.060, 0.985, 0.34, 0.085, "ClothAsh", "empty half", behind=True, drift=0.02, lift=0.010, tone=0.36, hips=0.4)
    earlier.beads(a, d.J)


FALL = np.array([(0.070, 1.430), (0.050, 1.330), (0.005, 1.220), (-0.060, 1.110), (-0.120, 1.030), (-0.175, 0.985)])          # x and height of the edge of a robe slipped off the right shoulder


def slipped_off(a, first, d, outer, inner):
    """Everything of `outer` on the right of FALL becomes `inner`, and the edge of the slipped robe lies along it as a thick fold."""
    starts = np.concatenate([[0], np.cumsum([len(V) for V in a.V])])
    P = np.concatenate(a.V)
    if inner not in a.mats:
        a.mats.append(inner)
    was, now = a.mats.index(outer), a.mats.index(inner)
    for f, face in enumerate(a.faces):
        if a.mat[f] == was and face[0] >= starts[first]:
            x, _, z = P[list(face)].mean(0)
            if x < np.interp(-z, -FALL[:, 1], FALL[:, 0]) and z > 0.975:
                a.mat[f] = now
    tree = d.tree()
    path = [(0.070, 0.050, 1.425), (0.084, 0.000, 1.430), (0.075, -0.060, 1.400), (0.045, -0.110, 1.320), (0.000, -0.135, 1.215), (-0.062, -0.135, 1.105), (-0.125, -0.105, 1.020), (-0.165, -0.040, 0.985),
            (-0.165, 0.040, 0.985), (-0.115, 0.095, 1.040), (-0.050, 0.110, 1.130), (0.005, 0.110, 1.235), (0.045, 0.090, 1.340), (0.070, 0.050, 1.425)]
    wear.stole(a, tree, path, 0.062, outer, lift=0.010, thickness=0.006, key="slipped", tone=0.40, ripple=0.005)


# The wounded, and a child that lives ---------------------------------------------------------------------------------------------------------
def moved_in_child(d):
    """The son of the family that has moved into the empty house. Everything on him was mended by somebody who sees him every day: the patches lie straight,
    the hem has been let down, and he has both his sandals."""
    a = d.outfit
    d.trousers(mat="ClothBrown", loose=0.024, low=0.50, tone=0.55)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0150, half=0.298, length=0.66, cuff=0.500, sleeve=0.30, wrist=0.23, v_depth=0.200, mat="LinenIndigo", band="ClothOchre", shirt="", fine=False, worn=0.35, fray=6, thread="Hemp",
                 patches=(([(-.20, -.10), (-.09, -.10), (-.09, -.22), (-.20, -.22)], "ClothSlate", 0.6), ([(.40, .06), (.47, .06), (.47, -.03), (.40, -.03)], "ClothOchre", 0.6))))
    town.closed_sides(a, "LinenIndigo")
    wear.belt(a, d.cloth, 0.955, "ClothOchre", 0.052, turns=0, squats=True)


def white_soldier(d, jacket="HempWhite", skirt="ClothGrey"):
    """A soldier of the player's side without his armour: undyed hemp, colder than any skin, or by the lamp of the store he sits there naked."""
    a = d.outfit
    d.trousers(mat=skirt, loose=0.018, low=0.41, tone=0.45)
    wear.shin_wraps(a, d.surface, d.J, "ClothSoot", 24, 15)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.324, length=0.72, cuff=0.520, sleeve=0.28, wrist=0.210, v_depth=0.235, mat=jacket, band="ClothSlate", shirt="", fine=False, worn=1.0, fray=60,
                 patches=(([(.09, -.12), (.19, -.125), (.185, -.23), (.095, -.225)], "ClothGrey", 0.5),)))
    town.closed_sides(a, jacket)
    wear.belt(a, d.cloth, 0.950, "ClothSlate", 0.046, turns=1, squats=True, snug=True)


def arm_in_sling(d):
    """The left arm is broken: two splints of bamboo, wound, and the arm hangs in strips of cloth that are knotted behind the neck. They are made for a bent
    elbow: each runs straight from the arm to the neck, whatever the arm does (it has points only at its ends, and each end goes with one bone)."""
    white_soldier(d)
    a, J = d.outfit, d.J
    elbow, wrist = J["l-elbow"], J["l-hand"]
    along = unit(wrist - elbow)
    e1 = unit(np.cross(along, [0.0, 1.0, 0.0]))
    e2 = np.cross(along, e1)
    long = np.linalg.norm(wrist - elbow)
    n, m = a.pick(26, 14, 7), a.pick(17, 11, 7)
    with a.rigid(lowerarm_l=1.0):
        q, f = np.linspace(0, 2 * math.pi, m), np.linspace(-0.02, 0.96, n)
        ring = np.cos(q)[:, None] * e1 + np.sin(q)[:, None] * e2
        r = 0.056 + 0.010 * np.cos(f * 2.2) + 0.0022 * np.sin(f * 74)
        G = elbow + (f * long)[:, None, None] * along + r[:, None, None] * ring[None]
        uv = np.stack(np.broadcast_arrays((q * 0.05)[None], (f * long)[:, None] + 0.02 * np.sin(q)[None]), -1) / TILES[layout("HempWhite")]
        plate(a, G, 0.0040, uv, "HempWhite", np.broadcast_to(ring, G.shape), tone=0.40, dirt=0.30)
        for s in (-1, 1):
            side = s * e2 * 0.052
            tube(a, [elbow + along * 0.01 + side, elbow + along * (long + 0.055) + side * 0.80], 0.0085, "BambooPale", ("splint", s), a.pick(8, 6, 4), squash=0.45, tone=0.4, dirt=0.2)
    neck = np.array([0.0, 0.0, 1.420])
    for k, (side, low) in enumerate(((1, 0.14), (1, 0.40), (-1, 0.62), (-1, 0.84))):                 # two strips from the elbow and two from the wrist, to both sides of the neck
        at = elbow + along * long * low - e1 * 0.030
        top = neck + [side * (0.080 - 0.012 * (k % 2)), -0.022 + 0.016 * (k % 2), -0.004]
        first = len(a.V)
        tube(a, [at, top], [0.0150, 0.0105], "HempWhite", ("strip", k), a.pick(9, 7, 5), tone=0.38, dirt=0.22)
        two_ends(a, first, at, top)
        with a.rigid(lowerarm_l=1.0):                   # it goes once round the splints
            t = np.linspace(0, 2 * math.pi, a.pick(17, 11, 7))
            c = elbow + along * long * low
            tube(a, c + 0.071 * (np.cos(t)[:, None] * e1 + np.sin(t)[:, None] * e2) + (0.010 * np.sin(t))[:, None] * along, 0.0120, "HempWhite", ("round", k), a.pick(8, 6, 4), squash=0.6, caps=(False, False), tone=0.42, dirt=0.25)
    red.wound(a, [d.surface.tree], np.array([0.0, 0.004, 1.418]), 0.020, 0.030, "HempWhite", "sling neck", turns=1, lift=0.012, span=0.25, tone=0.40)
    town.knot(a, town.on_back(d.tree(), 0.0, 1.400), "HempWhite", 0.60, tone=0.40)


def two_ends(a, first, low, high):
    """Each corner of the pieces since `first` goes with the bone that is nearer: the forearm or the neck."""
    for k in range(first, len(a.V)):
        near = np.linalg.norm(a.V[k] - low, axis=1) < np.linalg.norm(a.V[k] - high, axis=1)
        a.given[k] = {"lowerarm_l": near.astype(float), "spine_03": (~near).astype(float), None: np.zeros(len(near))}


def cloth_over_eyes(d):
    white_soldier(d, skirt="ClothSoot")
    with d.gear.rigid(head=1.0):
        red.wound(d.gear, [d.head.tree], np.array([0.0, -0.010, 1.556]), 0.012, 0.052, "HempWhite", "eyes", turns=3, lift=0.006, span=0.30, tone=0.40)


def known(name):
    """Somebody from the earlier chapters or from above, to dress anew."""
    return next(p for p in earlier.PEOPLE + before.PEOPLE + town_cast.PEOPLE + red.PEOPLE + PEOPLE if p.name == name)


def again(name, new, dress, **more):
    """The same man in other clothes: bones, face and skin of somebody who is there already."""
    return dataclasses.replace(known(name), name=new, dress=dress, borrowed=True, **more)


PEOPLE = []
PEOPLE += [
    # Thirty-two: thin, all mouth, with the lines of somebody who laughs at his own stories.
    Person("SK_ally_matsukichi", dict(gender=1.0, age=0.535, muscle=0.62, weight=0.24, proportions=0.52, height=0.480), {
        **both(cheek__cheek_volume_decr=0.45, cheek__cheek_bones_incr=0.65, eyes__eye_scale_incr=0.10, eyes__eye_corner2_down=0.30, eyes__eye_bag_incr=0.45, eyes__eye_trans_in=0.15, ears__ear_wing_incr=0.80, ears__ear_scale_incr=0.45), **oddly("matsukichi", 0.45),
        "head/head-triangular": 0.30, "head/head-oval": 0.25, "chin/chin-width-incr": 0.20, "chin/chin-height-incr": 0.15, "chin/chin-prognathism-incr": 0.20, "nose/nose-scale-vert-decr": 0.15, "nose/nose-width3-incr": 0.40, "nose/nose-point-up": 0.15, "nose/nose-hump-incr": 0.25,
        "mouth/mouth-scale-horiz-incr": 0.85, "mouth/mouth-lowerlip-volume-incr": 0.30, "mouth/mouth-laugh-lines-in": 0.70, "mouth/mouth-angles-up": 0.35, "expression/units/asian/mouth-open": 0.04, "neck/neck-scale-vert-incr": 0.20,
    }, YOUNG_MAN, Looks("Matsukichi", back=(0.0, 0.66, 0.75), tail=(0.060, 0.120), droop=0.9, mess=1.9, count=0.58, brow=0.95, brow_form=(0.0016, 0.0016, 0.0012), beard=(0.75, 0.45, 0.35, 0.7), beard_length=1.2, band="", tan=(0.53, 0.435, 0.375), lines=0.85, folds=dict(crow=1.6, nose=1.1, cheek=0.5, brow=1.0, frown=0.3),
                      shape=dict(hollow=0.6, bones=0.4, lines=0.5, teeth=0.45), sun=0.8, spots=0.4, pores=1.0, dirt=1.4), matsukichi, margin=6, note="Matsukichi, whose dog can count bones"),
    # Thirty: the porter's face of chapter 1, as he stood in the camp of chapter 4.
    again("SK_porter", "SK_ally_choshichi", choshichi, note="Choshichi, who can pole a boat", looks=dataclasses.replace(known("SK_porter").looks, hair="knot", back=(0.0, 0.70, 0.71), tail=(0.05, 0.10), droop=0.9, mess=1.5, count=0.56, below=9.0, cut=1.50, strand=9.0)),
    again("SK_ferry_folk_c", "SK_ally_genkichi", genkichi, note="Genkichi, the oldest, with his hoe"),
    # Thirty-seven, soft and round-eyed; the brows have stayed up since he last crossed a bridge.
    Person("SK_ally_sahei", dict(gender=1.0, age=0.580, muscle=0.56, weight=0.60, proportions=0.44, height=0.490), {
        **both(cheek__cheek_volume_incr=0.35, cheek__cheek_trans_down=0.30, cheek__cheek_bones_incr=0.15, eyes__eye_scale_incr=0.45, eyes__eye_height2_incr=0.30, eyes__eye_bag_incr=0.55, eyes__eye_corner2_down=0.45, eyes__eye_trans_out=0.10, ears__ear_scale_decr=0.15, ears__ear_lobe_incr=0.4), **oddly("sahei", 0.38),
        "head/head-round": 0.45, "head/head-invertedtriangular": 0.20, "head/head-fat-incr": 0.20, "chin/chin-prominent-decr": 0.55, "chin/chin-width-decr": 0.25, "chin/chin-height-decr": 0.25, "neck/neck-double-incr": 0.30, "nose/nose-width3-incr": 0.35, "nose/nose-point-width-incr": 0.35, "nose/nose-scale-vert-incr": 0.10,
        "mouth/mouth-scale-horiz-decr": 0.25, "mouth/mouth-lowerlip-volume-incr": 0.25, "mouth/mouth-angles-down": 0.40, "expression/units/asian/eyebrows-left-inner-up": 0.55, "expression/units/asian/eyebrows-right-inner-up": 0.45,
    }, MIDDLE_MAN, Looks("Sahei", back=(0.0, 0.78, 0.60), tail=(0.050, 0.085), droop=1.3, mess=1.3, count=0.58, brow=0.90, brow_form=(0.0022, 0.0022, 0.0010), beard=(0.55, 0.90, 0.30, 0.3), beard_length=1.4, band="", tan=(0.60, 0.505, 0.44), lines=0.90, folds=dict(brow=1.8, frown=0.9, bags=1.3, crow=0.5),
                      shape=dict(jowls=0.35, bags=0.45, cheeks=0.25), sun=0.50, spots=0.3, pores=0.9, dirt=1.1), sahei, margin=7, note="Sahei, who is afraid of water"),
    # Twenty-seven, long and stooped, with front teeth that he hides behind the lip.
    Person("SK_ally_tomekichi", dict(gender=1.0, age=0.490, muscle=0.58, weight=0.30, proportions=0.56, height=0.560), {
        **both(cheek__cheek_volume_decr=0.30, cheek__cheek_bones_decr=0.15, cheek__cheek_trans_down=0.25, eyes__eye_height2_decr=0.30, eyes__eye_eyefold_down=0.45, eyes__eye_corner2_down=0.55, eyes__eye_trans_out=0.25, eyes__eye_bag_incr=0.30, ears__ear_scale_incr=0.35, ears__ear_wing_incr=0.35), **oddly("tomekichi", 0.42),
        "head/head-rectangular": 0.55, "head/head-oval": 0.35, "head/head-scale-vert-incr": 0.30, "chin/chin-height-incr": 0.35, "chin/chin-width-decr": 0.20, "chin/chin-prominent-decr": 0.20, "nose/nose-scale-vert-incr": 0.35, "nose/nose-width3-incr": 0.20, "nose/nose-point-down": 0.20, "nose/nose-curve-convex": 0.25,
        "mouth/mouth-scale-horiz-incr": 0.10, "mouth/mouth-upperlip-volume-incr": 0.25, "mouth/mouth-angles-down": 0.15, "expression/units/asian/eyebrows-left-inner-up": 0.35, "expression/units/asian/eyebrows-right-inner-up": 0.50, "neck/neck-scale-vert-incr": 0.35, "neck/neck-scale-horiz-decr": 0.15,
    }, YOUNG_MAN, Looks("Tomekichi", back=(0.0, 0.60, 0.80), tail=(0.055, 0.095), droop=1.2, mess=1.2, count=0.60, brow=0.85, brow_form=(0.0012, 0.0026, -0.0006), beard=(0.35, 0.30, 0.10, 0.3), beard_length=0.8, band="", tan=(0.58, 0.485, 0.42), lines=0.45, folds=dict(brow=1.5, nose=0.9),
                      shape=dict(teeth=0.75, hollow=0.35, temples=0.3), sun=0.60, spots=0.25, pores=0.8, lids=0.08, dirt=1.0), tomekichi, margin=6, note="Tomekichi, left-handed, always sorry"),
    again("SK_ferry_folk_b", "SK_ally_kogo", kogo, note="Kogo, fourteen, half a bowl more"),
]
PEOPLE += [
    # Jinsuke, forty-six: a heavy square head on a short neck, a moustache that has been trimmed every morning for twenty years.
    Person("SK_attendant", dict(gender=1.0, age=0.660, muscle=0.80, weight=0.56, proportions=0.50, height=0.560), {
        **both(cheek__cheek_volume_incr=0.25, cheek__cheek_bones_incr=0.35, cheek__cheek_trans_down=0.35, eyes__eye_scale_decr=0.20, eyes__eye_height2_decr=0.30, eyes__eye_bag_incr=0.60, eyes__eye_trans_out=0.15, ears__ear_lobe_incr=0.6), **oddly("jinsuke", 0.25),
        "head/head-square": 0.75, "head/head-scale-horiz-incr": 0.20, "chin/chin-width-incr": 0.55, "chin/chin-jaw-drop-incr": 0.25, "chin/chin-prominent-incr": 0.20, "nose/nose-width2-incr": 0.40, "nose/nose-width3-incr": 0.40, "nose/nose-volume-incr": 0.30, "neck/neck-scale-horiz-incr": 0.70, "neck/neck-scale-vert-decr": 0.30,
        "mouth/mouth-scale-horiz-incr": 0.20, "mouth/mouth-upperlip-volume-decr": 0.35, "mouth/mouth-angles-down": 0.45, "mouth/mouth-laugh-lines-in": 0.45,
    }, MIDDLE_MAN, Looks("Jinsuke", nape=1.495, back=(0.0, 0.62, 0.78), tail=(0.085, 0.100), droop=0.5, pate=True, mess=0.30, count=0.60, brow=1.35, brow_form=(-0.0004, -0.0008, 0.0006), beard=(0.25, 1.30, 0.10, 0.10), beard_length=1.7, band="", tan=(0.66, 0.575, 0.505), lines=1.0, folds=dict(frown=1.4, nose=1.2, bags=1.1),
                      shape=dict(jowls=0.45, brow=0.5, bags=0.4, thin=0.4), sun=0.30, spots=0.25, pores=1.1, grey=0.20, dirt=0.25), attendant, margin=4, note="Jinsuke, attendant of Genkei"),
    # Matashiro, twenty-three: narrow, smooth, and cold; the brows are the only strong thing in the face.
    Person("SK_attendant_b", dict(gender=1.0, age=0.460, muscle=0.62, weight=0.26, proportions=0.62, height=0.555), {
        **both(cheek__cheek_volume_decr=0.20, cheek__cheek_bones_incr=0.25, eyes__eye_eyefold_down=0.25, eyes__eye_corner2_up=0.35, eyes__eye_trans_in=0.10, eyes__eye_height2_decr=0.10, ears__ear_wing_decr=0.35), **oddly("matashiro", 0.18),
        "head/head-oval": 0.60, "head/head-diamond": 0.20, "chin/chin-width-decr": 0.30, "chin/chin-height-incr": 0.10, "nose/nose-scale-vert-incr": 0.20, "nose/nose-width2-decr": 0.25, "nose/nose-width3-decr": 0.10, "nose/nose-greek-incr": 0.30,
        "mouth/mouth-scale-horiz-decr": 0.15, "mouth/mouth-lowerlip-volume-incr": 0.15, "neck/neck-scale-vert-incr": 0.25,
    }, YOUNG_MAN, Looks("Matashiro", nape=1.495, back=(0.0, 0.58, 0.81), tail=(0.090, 0.110), droop=0.45, pate=True, mess=0.35, count=0.60, brow=1.30, brow_form=(0.0, -0.0012, 0.0010), beard=(0.10, 0.15, 0.0, 0.0), beard_length=0.6, band="", tan=(0.70, 0.61, 0.535), lines=0.25,
                      shape=dict(thin=0.35, brow=0.25), sun=0.25, spots=0.1, pores=0.6, dirt=0.2), functools.partial(attendant, robe="ClothAsh", skirt="ClothSoot", sash="ClothUmber", extra=second_scarf), margin=4, note="Matashiro, attendant of Genkei, with a scarf"),
    # Two more for the floor below: skins of the clerk at the gate and of the clerk of merit on the bones of men who fight.
    dataclasses.replace(known("SK_hiiragi"), name="SK_attendant_c", borrowed=True, margin=4, collar=None, note="attendant of Genkei with a brow plate", macro=dict(gender=1.0, age=0.600, muscle=0.74, weight=0.34, proportions=0.54, height=0.590), targets={
        **both(cheek__cheek_bones_incr=0.65, cheek__cheek_volume_decr=0.50, eyes__eye_height2_decr=0.25, eyes__eye_push1_in=0.35, eyes__eye_corner2_up=0.10, eyes__eye_bag_incr=0.25, ears__ear_scale_incr=0.25), **oddly("attendant c", 0.40),
        "head/head-diamond": 0.40, "head/head-rectangular": 0.35, "chin/chin-width-incr": 0.35, "chin/chin-prominent-incr": 0.55, "chin/chin-bones-incr": 0.40, "nose/nose-hump-incr": 0.60, "nose/nose-width2-incr": 0.30, "nose/nose-point-down": 0.35, "mouth/mouth-scale-horiz-incr": 0.20, "mouth/mouth-lowerlip-volume-decr": 0.25, "neck/neck-scale-horiz-incr": 0.45},
        looks=dataclasses.replace(known("SK_hiiragi").looks, brow=1.4, brow_form=(-0.0012, -0.0012, -0.0008), beard=(0.5, 0.7, 0.3, 0.2), mess=0.5, lids=0.0), dress=functools.partial(attendant, robe="ClothUmber", skirt="ClothSlate", sash="ClothBlack", extra=brow_plate)),
    dataclasses.replace(known("SK_gate_clerk"), name="SK_attendant_d", borrowed=True, margin=4, collar=None, note="attendant of Genkei, the oldest", macro=dict(gender=1.0, age=0.560, muscle=0.82, weight=0.70, proportions=0.42, height=0.500), targets={
        **both(cheek__cheek_volume_incr=0.65, cheek__cheek_bones_incr=0.20, eyes__eye_scale_decr=0.35, eyes__eye_corner2_up=0.25, eyes__eye_trans_out=0.25, ears__ear_scale_incr=0.10, ears__ear_wing_decr=0.2), **oddly("attendant d", 0.35),
        "head/head-round": 0.65, "head/head-fat-incr": 0.45, "chin/chin-width-incr": 0.45, "chin/chin-height-decr": 0.15, "nose/nose-width3-incr": 0.65, "nose/nose-scale-vert-decr": 0.35, "nose/nose-volume-incr": 0.35, "mouth/mouth-scale-horiz-incr": 0.15, "mouth/mouth-lowerlip-volume-incr": 0.35, "neck/neck-scale-horiz-incr": 0.90, "neck/neck-double-incr": 0.25},
        looks=dataclasses.replace(known("SK_gate_clerk").looks, brow=1.3, brow_form=(0.0004, 0.0, 0.0006), beard=(0.35, 0.35, 0.25, 0.3), mess=0.5, lids=0.05, hair_mat="SakichiHair", shape={}), dress=functools.partial(attendant, robe="ClothSoot", skirt="ClothAsh", sash="ClothUmber")),
    # Sixty-three, broad and deaf in one ear; the skin of the monk of chapter 4 on a rounder, older head.
    dataclasses.replace(known("SK_monk"), name="SK_keep_monk", borrowed=True, note="monk of the keep who calls the roll", margin=7, dress=keep_monk, macro=dict(gender=1.0, age=0.790, muscle=0.70, weight=0.72, proportions=0.40, height=0.540), targets={
        **both(cheek__cheek_volume_incr=0.55, cheek__cheek_trans_down=0.60, cheek__cheek_bones_incr=0.20, eyes__eye_scale_decr=0.30, eyes__eye_bag_incr=0.85, eyes__eye_eyefold_down=0.50, eyes__eye_corner2_down=0.25, ears__ear_lobe_incr=1.0, ears__ear_scale_incr=0.45), **oddly("keep monk", 0.35),
        "head/head-round": 0.60, "head/head-fat-incr": 0.35, "head/head-age-incr": 0.35, "chin/chin-width-incr": 0.35, "chin/chin-height-decr": 0.20, "neck/neck-double-incr": 0.55, "neck/neck-scale-horiz-incr": 0.60, "nose/nose-volume-incr": 0.55, "nose/nose-width3-incr": 0.50, "nose/nose-point-width-incr": 0.50,
        "mouth/mouth-scale-horiz-incr": 0.35, "mouth/mouth-lowerlip-volume-incr": 0.35, "mouth/mouth-laugh-lines-in": 0.60},
        looks=dataclasses.replace(known("SK_monk").looks, brow=1.7, brow_form=(0.0006, 0.0004, 0.0010), beard=(0.4, 0.35, 0.4, 0.2), beard_length=0.9)),
]
PEOPLE += [
    # The player: the first entry of character_cast.py bakes his skin, as it does for SK_Sakichi_B and SK_Sakichi_C.
    dataclasses.replace(known("SK_Sakichi_A"), name="SK_Sakichi_D", dress=taisho, note="player as a commander", borrowed=True, cuff=2, collar=0.120, looks=dataclasses.replace(known("SK_Sakichi_A").looks, near=2)),
    again("SK_genkei", "SK_genkei_keep", genkei_keep, note="the lord in his keep, with the spear and then the sword", looks=dataclasses.replace(known("SK_genkei").looks, near=2, brow=0.95, brow_mat="NearBrowGrey", folds=dict(crow=1.4, frown=0.6, nose=0.9, bags=1.2, brow=0.6, corner=0.6), count=1.05)),
    again("SK_genkei", "SK_genkei_last", genkei_last, note="the lord with nothing but a sword", collar=0.045,          # or a corner of his chest comes out beside the collar
          looks=dataclasses.replace(known("SK_genkei").looks, near=1, brow=0.95, brow_mat="NearBrowGrey", grey=0.08, hair="under", cut=1.400, fringe=1.480, mess=0.75, count=0.60, lighter=0.16, wisps=0.075)),
]
PEOPLE += [
    # Seven, and alive: long in the face where the two at the stones are round, a gap between the teeth of a boy who has had enough to eat, a cowlick.
    dataclasses.replace(known("SK_town_child"), name="SK_moved_in_child", dress=moved_in_child, note="the boy who has moved into the village after the end", borrowed=True, macro=dict(gender=1.0, age=0.138, muscle=0.48, weight=0.42, proportions=0.50, height=0.54), targets={
        **both(cheek__cheek_volume_incr=0.20, cheek__cheek_bones_incr=0.30, eyes__eye_scale_incr=0.05, eyes__eye_corner2_down=0.30, eyes__eye_trans_out=0.25, ears__ear_wing_incr=0.9, ears__ear_scale_incr=0.45), **oddly("moved in", 0.25),
        "head/head-oval": 0.35, "head/head-round": 0.20, "chin/chin-height-incr": 0.05, "chin/chin-width-decr": 0.25, "nose/nose-scale-vert-incr": 0.15, "nose/nose-point-up": 0.45, "nose/nose-width3-incr": 0.15, "mouth/mouth-scale-horiz-incr": 0.35, "mouth/mouth-upperlip-volume-decr": 0.15, "neck/neck-scale-vert-incr": 0.15},
        looks=dataclasses.replace(known("SK_town_child").looks, back=(0.0, 0.62, 0.78), tail=(0.050, 0.085), droop=0.6, mess=2.6, count=0.52, brow=0.85, brow_form=(0.0014, 0.0006, 0.0010), dirt=0.45, shape=dict(cheeks=0.10))),
    dataclasses.replace(known("SK_sentry"), name="SK_wounded_a", dress=arm_in_sling, note="wounded soldier with a broken arm", borrowed=True, margin=8, macro=dict(gender=1.0, age=0.560, muscle=0.66, weight=0.34, proportions=0.50, height=0.510), targets={
        **both(cheek__cheek_volume_decr=0.45, cheek__cheek_bones_incr=0.40, eyes__eye_bag_incr=0.60, eyes__eye_corner2_down=0.30, eyes__eye_height2_decr=0.10, ears__ear_scale_incr=0.20), **oddly("wounded a", 0.40),
        "head/head-rectangular": 0.45, "chin/chin-width-incr": 0.30, "chin/chin-height-incr": 0.20, "nose/nose-width2-incr": 0.35, "nose/nose-hump-incr": 0.35, "nose/nose-point-down": 0.25, "mouth/mouth-scale-horiz-incr": 0.20, "mouth/mouth-angles-down": 0.15},
        looks=dataclasses.replace(known("SK_sentry").looks, hair="knot", below=Looks.below, cut=Looks.cut, strand=Looks.strand, back=(0.12, 0.90, 0.10), tail=(0.05, 0.11), droop=1.4, mess=2.6, count=0.60, beard=(0.9, 0.9, 0.7, 0.7), beard_length=1.6, dirt=1.2)),
    dataclasses.replace(known("SK_captive_b"), name="SK_wounded_b", dress=cloth_over_eyes, note="wounded soldier with a cloth over his eyes", borrowed=True, margin=8, macro=dict(gender=1.0, age=0.460, muscle=0.62, weight=0.42, proportions=0.52, height=0.495), targets={
        **both(cheek__cheek_volume_incr=0.10, cheek__cheek_bones_incr=0.30, ears__ear_wing_incr=0.45, ears__ear_lobe_decr=0.2), **oddly("wounded b", 0.30),
        "head/head-diamond": 0.40, "chin/chin-width-incr": 0.15, "chin/chin-prominent-incr": 0.30, "nose/nose-scale-vert-incr": 0.20, "nose/nose-width3-incr": 0.35, "mouth/mouth-scale-horiz-incr": 0.10, "mouth/mouth-lowerlip-volume-incr": 0.40, "expression/units/asian/mouth-open": 0.10},
        looks=dataclasses.replace(known("SK_captive_b").looks, ropes=(), beard=(0.5, 0.4, 0.4, 0.4), beard_length=0.9, back=(0.08, 0.80, 0.45), tail=(0.05, 0.09), dirt=1.0)),
]
BUDGETS.update({p.name: (44000, 18000, 7000) for p in PEOPLE if not p.fine and "genkei" not in p.name and "ally" not in p.name})            # the nine and the lord are seen from close by
# Hair and face of the lord take 25,000 and 60,000 triangles that nothing thins. Of 60,000 so few were left for his trousers that a knee was three flat faces.
BUDGETS.update(SK_genkei_keep=(100000, 30000, 8000), SK_genkei_last=(130000, 36000, 10000))
PEOPLE = [p if p.fine else dataclasses.replace(p, cuff=2 if p.cuff is None else p.cuff, collar=p.collar or 0.150, deep=True) for p in PEOPLE]        # they crouch, roll and bow
