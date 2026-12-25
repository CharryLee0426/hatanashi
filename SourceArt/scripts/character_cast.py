"""Who appears in chapter 1: build, face, hair and clothes of every person. build_character.py turns each entry into an FBX.

Enemies have to be told apart at 15 m at night, so each kind owns an outline before it owns a colour: the swarmer a wide
flat hat, the spear wall a tall pointed helmet over square shoulder plates, the archer a soft cap and a bare trunk, the
charger a flared neck guard over a fur mantle, the boss a pair of horns on a body half a head taller than anybody else.
"""
import dataclasses
import math

import numpy as np

import assets_camp
import character_wear as wear
from character_head import Looks
from character_kosode import Cut
from hata_mesh import cube_sphere, noise, rng, tube, unit

ASIAN = dict(asian=0.92, caucasian=0.08, african=0.0)
MIDDLE_MAN, OLD_MAN, YOUNG_MAN = ("middleage_asian_male/middleage_lightskinned_male_diffuse2.png", "old_asian_male/old_lightskinned_male_diffuse2.png", "young_asian_male/young_lightskinned_male_diffuse3.png")
MIDDLE_WOMAN, YOUNG_WOMAN = "middleage_asian_female/middleage_lightskinned_female_diffuse2.png", "young_asian_female/young_lightskinned_female_diffuse3.png"


@dataclasses.dataclass
class Person:
    name: str                   # of the asset
    macro: dict                 # MakeHuman's age, sex and build
    targets: dict               # and its shape keys
    skin: str                   # photograph the skin is baked from
    looks: Looks
    dress: object
    fine: bool = False          # for close-ups: smooth body, sewn seams, large textures
    note: str = ""
    margin: int = 5             # rings of skin that stay below the edges of the clothes; more where a jacket hangs open
    cuff: int = None            # the same inside the sleeves, at the sides and on the back, if it has to be less there
    collar: float = None        # half the width of the chest that keeps all of `margin`, because one looks into the collar there
    deep: bool = False          # skin that lies a hand's breadth or more inside trousers or a sleeve goes, or draws back at the elbow: in a deep bow and in a cut it would come through
    borrowed: bool = False      # another person with the same tag bakes the skin: one face, or the same man in other clothes


def both(**keys):
    """Shape keys that exist for each side: cheek__bones_incr=0.5 sets cheek/l-... and cheek/r-..."""
    out = {}
    for key, value in keys.items():
        folder, name = key.split("__")
        for side in "lr":
            out[f"{folder}/{side}-{name.replace('_', '-')}"] = value
    return out


def oddly(seed, strength=0.30):
    """No face is even."""
    r = rng("asymmetry", seed)
    return {f"asym/asym-{part}-{k}-{'lr'[int(r.integers(2))]}": float(strength * r.uniform(0.6, 1.3)) for part, k in (("brown", 1), ("cheek", 1), ("jaw", 1), ("nose", 1), ("mouth", 1), ("eye", 2))}


# Clothes ---------------------------------------------------------------------------------------------------------------
def farmer(d):
    d.trousers()
    wear.shin_wraps(d.outfit, d.surface, d.J)
    wear.sandals(d.outfit, d.surface, d.V, d.J)
    d.kosode(Cut(fray=420, patches=(
        ([(.440, .078), (.538, .070), (.532, -.018), (.446, -.012)], "HempDyed", 0.60),
        ([(-.178, .072), (-.092, .058), (-.086, .152), (-.170, .160)], "HempDyed", 0.72),
        ([(.095, -.17), (.185, -.165), (.18, -.255), (.10, -.25)], "HempDyed", 0.40),
        ([(-.545, .060), (-.470, .066), (-.474, -.022), (-.541, -.030)], "Hemp", 0.35),
        ([(-.262, .560), (-.150, .552), (-.156, .660), (-.258, .668)], "HempDyed", 0.50))))
    wear.belt(d.outfit, d.cloth, bulk=0.0)


def swarmer(d):
    """The hired man of the lord without a banner: thin, badly equipped, hat pulled down."""
    a = d.outfit
    d.trousers(mat="HempDyed", low=0.41, tone=0.35)
    wear.shin_wraps(a, d.surface, d.J, "Hemp", 30, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(0.985, 0.97)
    d.kosode(Cut(step=0.0145, length=0.74, cuff=0.545, mat="LinenIndigo", band="HempBlack", shirt="", fine=False, worn=1.25, fray=70), shell, bound=True)
    wear.cuirass(a, shell, "LacquerBlack", rows=5, cols=36, chipped=0.62)
    wear.skirt_plates(a, shell, "LacquerBlack", "Rope", panels=6, rows=3, length=0.185, flare=0.050, chipped=0.62)
    wear.belt(a, d.cloth, 0.985, "HempDyed", 0.040, turns=1, bulk=0.022)
    wide_hat(d.gear)
    wear.chin_cord(d.gear, d.head, "Hemp")


def wide_hat(a, bites=(), worn=0.6, mat="LacquerBlack"):
    """Shallow iron hat, 0.5 m across: the outline of the common soldier. `bites`: (angle, half width, depth) of what rust has eaten out of
    its rim, angles in radians, 0 on his left."""
    n, m = 145 if bites else 49, 9
    t, f = np.linspace(0, 2 * math.pi, n)[:, None], np.linspace(0.02, 1, m)[None]
    eaten = lambda at: sum((d * np.clip(1 - np.abs((at - b + math.pi) % (2 * math.pi) - math.pi) / w, 0, 1) ** 0.55 for b, w, d in bites), 0 * at)
    if bites:                       # rust does not cut a curve: its edge is ragged, and it nibbles at the whole rim
        gone, ring = eaten, lambda at: np.stack([np.cos(at), np.sin(at), 0 * at], -1)
        eaten = lambda at: gone(at) * (0.80 + 0.75 * noise(ring(at), 5.0, 21) + 0.45 * noise(ring(at), 13.0, 22)) + 0.030 * np.maximum(0, noise(ring(at), 9.0, 23))
    r = 0.252 * f * (1 - eaten(t) * (f ** 7 if bites else 1))
    z = 0.125 * (1 - f ** 1.25) - 0.028 * f ** 3 + 0.0030 * (np.abs(((t * 8 / (2 * math.pi)) % 1) - 0.5) * 2) ** 8 * (f > 0.15)
    tilt = 0.13
    G = np.stack(np.broadcast_arrays(r * np.cos(t), r * np.sin(t), z), -1)
    G[-1] = G[0]
    turn = np.array([[1, 0, 0], [0, math.cos(tilt), -math.sin(tilt)], [0, math.sin(tilt), math.cos(tilt)]])
    at = wear.SKULL + [0, 0.006, 0.040]
    wear.plate(a, G @ turn.T + at, 0.0032, np.stack(np.broadcast_arrays(t * 0.2, r), -1) / 0.7, mat, G + [0, 0, 0.2], tone=0.42, dirt=wear.chips(G, 6, 1.0 * (f > 0.93) + 0.6 * (f < 0.15), worn))
    k = np.linspace(0, 2 * math.pi, n)
    rim = 0.252 * (1 - eaten(k))
    if bites:                       # and no fresh wood along it, a bright line round his head
        worn = min(worn, 0.62)
    tube(a, np.stack([rim * np.cos(k), rim * np.sin(k), 0 * k - 0.028], -1) @ turn.T + at, 0.0036, mat, "rim", 5, caps=(False, False), dirt=worn)
    tube(a, np.stack([0.092 * np.cos(k[::2]), 0.106 * np.sin(k[::2]), 0 * k[::2]], -1) + wear.SKULL + [0, -0.004, 0.008], 0.010, "Hemp", "pad", 6, caps=(False, False), dirt=0.4)


def spear_wall(d):
    """Stands in line behind a long spear: helmet like a peach, square plates, a skirt of iron to the knees."""
    a = d.outfit
    d.trousers(mat="ClothBrown", loose=0.012, low=0.40)
    wear.sandals(a, d.surface, d.V, d.J)
    wear.shin_wraps(a, d.surface, d.J, "HempDyed", 14, 13)
    wear.shin_guards(a, d.surface, d.J, "LacquerBrown", "ClothOchre")
    shell = wear.Shell(1.035, 1.03)
    d.kosode(Cut(step=0.0145, length=0.70, cuff=0.525, sleeve=0.24, wrist=0.15, mat="ClothOchre", band="ClothBrown", shirt="", fine=False, worn=0.9), shell, guards=dict(l=-0.02, r=-0.02))
    wear.cuirass(a, shell, "LacquerBrown", rows=6, cols=36, chipped=0.55)
    wear.skirt_plates(a, shell, "LacquerBrown", "ClothOchre", panels=7, rows=5, length=0.33, flare=0.085, dense=False)
    wear.shoulder_plates(a, d.J, "LacquerBrown", "ClothOchre", width=0.25, height=0.25, rows=6, curve=0.75)
    wear.arm_guards(a, d.surface, d.J, "HempDyed", "LacquerBrown", hand=False, splints=3, upper=0.06)
    wear.belt(a, d.cloth, 0.985, "ClothOchre", 0.045, turns=0, bulk=0.026)
    peach = lambda f: (np.sin(f * math.pi / 2) ** 1.25, 1 - f ** 1.55)
    with d.gear.rigid(head=1.0):
        wear.bowl(d.gear, "LacquerBrown", H=0.205, plates=2, ridge=0.006, profile=peach, chipped=0.8)
        wear.visor(d.gear, "LacquerBrown", reach=0.030)
        wear.neck_guard(d.gear, "LacquerBrown", "ClothOchre", rows=3, drop=0.105, flare=0.050, inner="HempBlack")
        wear.chin_cord(d.gear, d.head, "ClothOchre")


def archer(d):
    """No armour but one sleeve: light clothes, a soft black cap, arrows at the hip."""
    a = d.outfit
    d.trousers(mat="ClothGrey", loose=0.030, low=0.42, tone=0.55)
    wear.shin_wraps(a, d.surface, d.J, "HempBlack", 26, 15)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0140, length=0.66, cuff=0.560, sleeve=0.29, wrist=0.20, mat="HempPale", band="HempDyed", shirt="", fine=False, worn=0.8, patches=(([(.10, .33), (.19, .325), (.185, .42), (.105, .415)], "ClothGrey", 0.5),)), guards=dict(l=-0.10))
    wear.belt(a, d.cloth, 0.950, "ClothMoss", 0.085, turns=1, bow=False)
    wear.arm_guards(a, d.surface, d.J, "ClothMoss", "LacquerBlack", sides="l", splints=4, upper=0.115)
    # Leather over the left breast keeps the string off the jacket.
    tree = d.tree()
    wear.band(a, tree, [(-0.075, -0.125, 1.175), (0.030, -0.140, 1.225), (0.105, -0.110, 1.285), (0.128, -0.050, 1.345), (0.118, 0.040, 1.345), (0.050, 0.105, 1.260), (-0.060, 0.110, 1.160), (-0.150, 0.040, 1.120), (-0.150, -0.050, 1.130), (-0.075, -0.125, 1.175)], 0.070, "Leather", 0.014, 0.004, 5, 5, tone=0.4, smooth=9)
    with a.rigid(pelvis=0.8, thigh_r=0.2):
        wear.borrow(a, assets_camp.quiver, np.array([-0.175, 0.120, 0.930]), wear.turned(("z", -32), ("x", -24), ("y", -13)), scale=(0.62, 1.0, 1.0))
    with d.gear.rigid(head=1.0):
        wear.soft_cap(d.gear)
        wear.chin_cord(d.gear, d.head, "Linen")


def charger(d):
    """Runs people down: heavy, red, fur over the shoulders, a neck guard like a skirt."""
    a = d.outfit
    d.trousers(mat="HempBlack", loose=0.020, low=0.42)
    wear.shin_wraps(a, d.surface, d.J, "Leather", 12, 13)
    wear.shin_guards(a, d.surface, d.J, "LacquerRed", "Leather", knee=0.10)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(1.10, 1.12, 0.10)
    d.kosode(Cut(step=0.0145, length=0.66, cuff=0.50, sleeve=0.24, wrist=0.15, mat="ClothBlack", band="Leather", shirt="", fine=False), shell, guards=dict(l=-0.02, r=-0.02))
    wear.cuirass(a, shell, "LacquerRed", rows=5, cols=36, chipped=0.55)
    wear.skirt_plates(a, shell, "LacquerRed", "ClothPale", panels=7, rows=4, length=0.25, flare=0.100)
    wear.thigh_guards(a, d.J, "LacquerRed", "ClothPale", rows=4, out=0.014)
    wear.shoulder_plates(a, d.J, "LacquerRed", "ClothPale", width=0.235, height=0.20, rows=5, curve=1.7, out=0.020)
    wear.arm_guards(a, d.surface, d.J, "HempBlack", "LacquerRed", upper=0.075)
    wear.belt(a, d.cloth, 0.985, "ClothBlack", 0.055, turns=2, bulk=0.042)
    wear.pelt(a, d.tree(), shell, "FurBrown", 2600, 1.13)
    with d.gear.rigid(head=1.0):
        wear.bowl(d.gear, "LacquerRed", H=0.112, plates=24, ridge=0.0030)
        wear.visor(d.gear, "LacquerRed", reach=0.055, span=1.35, drop=0.022)
        wear.neck_guard(d.gear, "LacquerRed", "ClothPale", rows=5, drop=0.125, flare=0.150, span=2.05, wings=0.075, inner="HempBlack")
        wear.chin_cord(d.gear, d.head, "ClothBlack")


def gonzo(d):
    """The demon mask of the camp: as tall as the gate allows, armour taken from several dead men, no crest anywhere."""
    a = d.outfit
    d.trousers(mat="ClothBrown", loose=0.026, low=0.42, voxel=0.0195)
    wear.shin_wraps(a, d.surface, d.J, "HempBlack", 12, 13)
    wear.shin_guards(a, d.surface, d.J, "LacquerBlack", "Rope", knee=0.12)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(1.10, 1.14, 0.12)
    d.kosode(Cut(step=0.0155, length=0.70, cuff=0.54, sleeve=0.25, wrist=0.17, mat="ClothRust", band="HempBlack", shirt="", fine=False, worn=1.3), shell, guards=dict(l=-0.03, r=-0.03))
    wear.cuirass(a, shell, "LacquerBlack", rows=6, cols=36, chipped=0.6)
    wear.skirt_plates(a, shell, "LacquerBlack", "LaceMadder", panels=7, rows=5, length=0.29, flare=0.095, dense=True)
    wear.thigh_guards(a, d.J, "LacquerBlack", "LaceMadder", rows=5, dense=False, out=0.012)
    wear.shoulder_plates(a, d.J, "LacquerBlack", "LaceMadder", width=0.25, height=0.27, rows=7, curve=1.15, dense=True, out=0.014)
    wear.arm_guards(a, d.surface, d.J, "HempBlack", "LacquerBlack", splints=5, upper=0.07)
    wear.belt(a, d.cloth, 0.985, "LaceMadder", 0.060, turns=2, bulk=0.044)
    with d.gear.rigid(head=1.0):
        wear.bowl(d.gear, "LacquerBlack", H=0.125, plates=32, ridge=0.0032, chipped=0.7)
        wear.visor(d.gear, "LacquerBlack", reach=0.048, span=1.30)
        wear.neck_guard(d.gear, "LacquerBlack", "LaceMadder", rows=5, drop=0.150, flare=0.105, dense=True, wings=0.050, inner="HempBlack")
        wear.horns(d.gear)
        wear.chin_cord(d.gear, d.head, "LaceMadder")
    # Not part of the body: the game takes the mask off when it breaks (SM_GonzoMask_C, hung on the head).
    wear.borrow(d.mask, assets_camp.oni_mask, np.array(MASK_AT), scale=(0.88, 1.0, 0.93), own="Mask", detail=0)


MASK_AT = (0.0, -0.090, 1.466)           # its lips are 8 cm in front of this point; in the player's proportions


def nun(d):
    """The ferrywoman of the ruined temple: long black robe, white hood, beads."""
    a = d.outfit
    d.bare_legs()
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0150, half=0.330, length=1.275, cuff=0.600, sleeve=0.400, wrist=0.385, v_depth=0.200, mat="ClothBlack", band="ClothGrey", shirt="HempPale", fine=False, worn=0.55))
    wear.belt(a, d.cloth, 0.955, "ClothGrey", 0.085, turns=0, bow=False, tone=0.4, bulk=0.010)
    tree = d.tree()
    # The kesa: a broad stole from the left shoulder to the right hip and back.
    wear.stole(a, tree, [(0.095, 0.050, 1.390), (0.100, -0.020, 1.402), (0.095, -0.085, 1.360), (0.050, -0.130, 1.240), (-0.010, -0.140, 1.120), (-0.075, -0.125, 1.000), (-0.145, -0.070, 0.920), (-0.170, 0.010, 0.920), (-0.130, 0.085, 1.000), (-0.040, 0.110, 1.150), (0.050, 0.100, 1.300), (0.095, 0.050, 1.390)], 0.115, "ClothBrown", tone=0.45, ripple=0.003)
    wear.hood(a, d.surface, d.J, "ClothPale")
    beads(a, d.J)


def beads(a, J):
    """Wooden prayer beads around the left wrist."""
    e, h = J["l-elbow"], J["l-hand"]
    along = unit(h - e)
    from hata_mesh import frame
    p, q = frame(along)
    V, F = cube_sphere(2)
    F = np.asarray(F)
    with a.rigid(hand_l=0.5, lowerarm_l=0.5):
        for k in range(26):
            t = 2 * math.pi * k / 26
            c = h - along * (0.006 + 0.012 * math.cos(t)) + 0.0335 * (math.cos(t) * p + 0.86 * math.sin(t) * q)
            a.add(c + np.asarray(V) * 0.0048, F, np.tile([[0, 0], [.01, 0], [.01, .01], [0, .01]], (len(F), 1)), "WoodHandle", tone=0.4)


def yoichi(d):
    """A dead foot soldier who gambles: jacket half open over a belly band, one sleeve of armour that nobody took from him."""
    a = d.outfit
    d.trousers(mat="HempDyed", loose=0.022, low=0.52, tone=0.6)
    wear.sandals(a, d.surface, d.V, d.J)
    G, out = wear.limb_grid(d.surface, np.array([0, -0.022, 0.93]), np.array([0, -0.022, 1.075]), np.linspace(0, 1, 9), 49, reach=0.30)
    G = G + out * (0.004 + 0.0018 * np.sin(np.linspace(0, 26, 9))[:, None])[..., None]
    G[:, -1] = G[:, 0]
    wear.plate(a, G, 0.003, np.stack(np.broadcast_arrays(np.linspace(0, .85, 49)[None], np.linspace(0, .23, 9)[:, None]), -1) / 0.35, "Linen", out, tone=0.5, dirt=0.35)
    d.kosode(Cut(step=0.0135, half=0.325, neck=0.105, v_depth=0.38, length=0.80, cuff=0.545, sleeve=0.30, wrist=0.22, belt=0.925, mat="ClothPlum", band="ClothBlack", shirt="", fine=False, worn=1.3, fray=80, gather=0.15,
                 patches=(([(-.205, -.10), (-.10, -.105), (-.105, -.21), (-.20, -.205)], "ClothGrey", 0.5), ([(.20, .50), (.29, .50), (.285, .60), (.205, .60)], "HempDyed", 0.5))), collar=False, guards=dict(r=-0.02))
    wear.belt(a, d.cloth, 0.925, "ClothGrey", 0.050, turns=1)
    wear.arm_guards(a, d.surface, d.J, "HempDyed", "LacquerBlack", sides="r", splints=3, hand=False, chipped=1.5, upper=0.075)


def kahei(d):
    """An old carpenter, broad and short of breath: sleeves tied up, apron, tools in the belt."""
    a = d.outfit
    d.trousers(mat="ClothBrown", loose=0.010, low=0.40)
    wear.shin_wraps(a, d.surface, d.J, "HempDyed", 26, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0135, half=0.322, length=0.72, cuff=0.455, sleeve=0.26, wrist=0.20, mat="ClothGrey", band="LinenIndigo", shirt="HempPale", fine=False, worn=1.0,
                 patches=(([(.12, .40), (.22, .395), (.215, .50), (.125, .495)], "HempDyed", 0.5), ([(-.24, -.13), (-.14, -.13), (-.145, -.22), (-.235, -.22)], "LinenIndigo", 0.6))))
    ring, _ = wear.belt(a, d.cloth, 0.945, "LinenIndigo", 0.060, turns=1)
    tree = d.tree()
    wear.apron(a, tree, 0.955, 0.42)
    wear.tied_sleeves(a, tree)
    with a.rigid(pelvis=1.0):                       # a mallet and a chisel, stuck through the belt at the back
        tube(a, [(0.115, 0.118, 0.80), (0.095, 0.128, 1.04)], 0.0125, "WoodHandle", "mallet", 8)
        tube(a, [(0.060, 0.126, 1.052), (0.135, 0.128, 1.062)], 0.030, "WoodPale", "head", 10, squash=0.8)
        tube(a, [(-0.075, 0.124, 0.99), (-0.070, 0.130, 1.075)], 0.0105, "WoodHandle", "chisel", 8)
        tube(a, [(-0.080, 0.122, 0.84), (-0.075, 0.124, 0.99)], [0.0075, 0.0060], "SteelBlade", "blade", 6, squash=0.4)


def child(d):
    """Five years old, a robe that was cut down from a grown-up's."""
    a = d.outfit
    d.bare_legs()
    d.kosode(Cut(step=0.0150, half=0.300, length=1.02, cuff=0.500, sleeve=0.34, wrist=0.26, mat="ClothFadedRed", band="ClothPlum", shirt="", fine=False, worn=1.2,
                 patches=(([(-.20, .52), (-.08, .515), (-.085, .64), (-.195, .635)], "HempDyed", 0.6), ([(.10, -.20), (.22, -.20), (.215, -.32), (.105, -.32)], "ClothOchre", 0.5))))
    wear.belt(a, d.cloth, 0.985, "ClothOchre", 0.075, turns=0, squats=True)


def alin(d):
    """Sakichi's sister, fourteen: his cloth, better kept."""
    a = d.outfit
    d.bare_legs()
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0145, half=0.310, length=1.09, cuff=0.555, sleeve=0.31, wrist=0.24, v_depth=0.21, mat="LinenIndigo", band="ClothFadedRed", shirt="HempPale", fine=False, worn=0.6, thread="HempPale",
                 patches=(([(.17, .55), (.27, .55), (.265, .66), (.175, .66)], "ClothOchre", 0.6),)))
    wear.belt(a, d.cloth, 0.965, "ClothFadedRed", 0.080, turns=0)
    wear.apron(a, d.tree(), 0.965, 0.50, 0.150, "HempPale", key="alin")


def hiiragi(d):
    """The clerk who writes down who killed whom: starched shoulders, everything straight, the register under his left arm where he can have it open at
    once, the writing case in his belt on the other side, and ink on the three fingers that hold the brush. No crest."""
    a = d.outfit
    d.bare_legs()
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0140, half=0.320, length=0.535, cuff=0.585, sleeve=0.33, wrist=0.26, v_depth=0.19, mat="ClothAsh", band="ClothAsh", shirt="HempPale", fine=False, worn=0.25))
    wear.hakama(a, d.surface, d.J, d.V, "ClothUmber")
    first = len(a.V)
    wear.stiff_vest(a, d.tree(), "ClothSlate", cut=0.165)
    wear.under_vest(a, first)
    wear.belt(a, d.cloth, 0.975, "ClothUmber", 0.046, turns=0, bow=False, tone=0.35, bulk=0.034)
    with a.rigid(spine_01=0.5, spine_02=0.5):      # between his ribs and the arm that he holds across
        wear.borrow(a, assets_camp.ledger_book, np.array([0.112, -0.152, 1.085]), wear.turned(("z", 90), ("x", 80), ("y", 8), ("z", 34)), scale=(0.80, 0.72, 0.70))
    wear.writing_case(a)
    wear.short_sword(a, at=(0.168, -0.128, 0.957), lies=(80, -8))


def otsune(d):
    """A mother of the village, dragged off from her work: sleeves still tied up, hem still dirty from the paddy."""
    a = d.outfit
    d.bare_legs()
    d.kosode(Cut(step=0.0145, half=0.322, length=1.13, cuff=0.475, sleeve=0.30, wrist=0.23, v_depth=0.225, mat="ClothLeaf", band="ClothBrown", shirt="HempPale", fine=False, worn=1.35, fray=60,
                 patches=(([(-.22, .60), (-.10, .595), (-.105, .72), (-.215, .715)], "HempDyed", 0.5), ([(.07, .78), (.18, .78), (.175, .88), (.075, .88)], "ClothOchre", 0.45))))
    wear.belt(a, d.cloth, 0.965, "ClothOchre", 0.085, turns=0, tone=0.35)
    wear.tied_sleeves(a, d.tree(), "ClothRust", 0.022)


def peddler(d):
    """Lives on the road: round hat, long coat with the skirts tucked up, dyed leggings, a purse he keeps a hand on."""
    a = d.outfit
    d.trousers(mat="HempPale", loose=0.012, low=0.41, tone=0.3)
    wear.shin_wraps(a, d.surface, d.J, "ClothSlate", 40, 21)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.330, length=0.90, cuff=0.590, sleeve=0.34, wrist=0.26, v_depth=0.23, mat="ClothMustard", band="ClothBlack", shirt="HempPale", fine=False, worn=0.8,
                 patches=(([(-.19, -.12), (-.09, -.12), (-.095, -.21), (-.185, -.21)], "ClothOchre", 0.5),)))
    wear.belt(a, d.cloth, 0.945, "ClothMoss", 0.075, turns=0, tone=0.35)
    tree = d.tree()
    wear.band(a, tree, [(0.110, 0.040, 1.385), (0.112, -0.030, 1.400), (0.095, -0.100, 1.330), (0.030, -0.150, 1.200), (-0.060, -0.150, 1.080), (-0.140, -0.100, 0.985), (-0.175, 0.0, 0.960), (-0.120, 0.095, 1.030), (0.0, 0.120, 1.200), (0.090, 0.090, 1.330), (0.110, 0.040, 1.385)], 0.036, "Hemp", 0.010, 0.005, 5, 5, key="strap", tone=0.4)
    with a.rigid(pelvis=0.85, thigh_r=0.15):        # purse and tally tags at the right hip
        V, F = cube_sphere(7)
        V = np.asarray(V)
        bag = V * np.stack([0.036 - 0.010 * np.maximum(V[:, 2], 0), 0.026 - 0.008 * np.maximum(V[:, 2], 0), np.full(len(V), 0.045)], -1)
        a.add(bag + [-0.168, -0.112, 0.860], F, wear.box_uv(bag, F, "Leather"), "Leather", tone=0.5, dirt=0.2)
        tube(a, [(-0.160, -0.118, 0.955), (-0.166, -0.114, 0.900)], 0.0040, "Rope", "purse", 5)
    sedge = d.gear
    wear.sedge_hat(sedge)
    wear.chin_cord(sedge, d.head, "HempDyed")


def porter(d):
    """Pressed into carrying logs up to the fort: no sleeves, no shoes worth the name, the rope has rubbed him raw."""
    a = d.outfit
    d.trousers(mat="ClothBrown", loose=0.016, low=0.50, tone=0.4)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0135, half=0.292, length=0.64, cuff=0.332, sleeve=0.235, wrist=0.172, neck=0.085, v_depth=0.33, belt=0.935, mat="Hemp", band="HempDyed", shirt="", fine=False, worn=1.7, fray=170, gather=0.10,
                 patches=(([(.06, -.22), (.17, -.22), (.165, -.33), (.065, -.33)], "ClothBrown", 0.45),)))
    wear.belt(a, d.cloth, 0.935, "Hemp", 0.030, turns=3, squats=True)
    with d.gear.rigid(head=1.0):
        wear.head_cloth(d.gear, d.head, "LinenIndigo")


def sakube(d):
    """An old man left behind at the village gate: singed clothes, one leg bound from ankle to knee."""
    a = d.outfit
    d.trousers(mat="ClothBrown", loose=0.020, low=0.47, tone=0.55)
    wear.shin_wraps(a, d.surface, d.J, "HempPale", 34, 21, start=-0.10, sides="l")
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0138, half=0.318, length=0.80, cuff=0.560, sleeve=0.30, wrist=0.23, v_depth=0.26, mat="ClothAsh", band="HempDyed", shirt="HempPale", fine=False, worn=1.7, fray=130,
                 patches=(([(.09, .36), (.20, .355), (.195, .47), (.095, .465)], "ClothOchre", 0.4), ([(-.21, .16), (-.12, .15), (-.115, .25), (-.205, .26)], "HempDyed", 0.5), ([(-.22, -.30), (-.10, -.30), (-.105, -.41), (-.215, -.41)], "ClothBrown", 0.5))))
    wear.belt(a, d.cloth, 0.945, "HempDyed", 0.050, turns=1)


def charcoal(d):
    """Lives above the clouds of his own kiln: everything on him has the colour of soot except the towel."""
    a = d.outfit
    d.trousers(mat="ClothBlack", loose=0.024, low=0.41, tone=0.6)
    wear.shin_wraps(a, d.surface, d.J, "HempBlack", 24, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0140, half=0.328, length=0.65, cuff=0.490, sleeve=0.29, wrist=0.22, v_depth=0.27, mat="ClothSoot", band="ClothBlack", shirt="", fine=False, worn=1.5, fray=110,
                 patches=(([(.07, -.05), (.19, -.05), (.195, -.16), (.075, -.16)], "Leather", 0.4), ([(-.17, -.20), (-.06, -.20), (-.065, -.31), (-.165, -.31)], "HempDyed", 0.4))))
    wear.belt(a, d.cloth, 0.940, "Leather", 0.045, turns=2, squats=True)
    wear.towel(a, d.tree())


# People ----------------------------------------------------------------------------------------------------------------
PEOPLE = [
    # Twenty-one and thin, ears that stand out, a short chin, skin that peels where the sun gets to it: a farmer's boy, no idol.
    Person("SK_Sakichi_A", dict(gender=1.0, age=0.49, muscle=0.66, weight=0.30, proportions=0.60, height=0.48), {
        **both(cheek__cheek_bones_incr=0.70, cheek__cheek_volume_decr=0.85, cheek__cheek_inner_decr=0.35, eyes__eye_bag_incr=0.12, eyes__eye_height2_incr=0.10, eyes__eye_corner2_down=0.20, eyes__eye_scale_decr=0.12, ears__ear_wing_incr=0.75, ears__ear_scale_incr=0.30,
               # Working hands: bony fingers.
               hands__hand_fingers_diameter_decr=0.55, hands__hand_fingers_length_incr=0.20),
        "eyes/l-eye-height3-incr": 0.20, "eyes/r-eye-height3-incr": 0.10,
        "head/head-fat-decr": 0.60, "head/head-oval": 0.25, "chin/chin-bones-incr": 0.20, "chin/chin-width-decr": 0.25, "chin/chin-height-decr": 0.15, "nose/nose-width2-incr": 0.40, "nose/nose-width3-incr": 0.25, "nose/nose-greek-decr": 0.25, "nose/nose-point-width-incr": 0.15,
        "mouth/mouth-upperlip-volume-decr": 0.20, "mouth/mouth-lowerlip-volume-decr": 0.10, "mouth/mouth-scale-horiz-incr": 0.35, "mouth/mouth-laugh-lines-in": 0.10, "mouth/mouth-angles-down": 0.15,
        "expression/units/asian/mouth-compression": 0.20, "expression/units/asian/eyebrows-left-down": 0.20, "expression/units/asian/eyebrows-right-down": 0.30,
        "asym/asym-brown-1-l": 0.35, "asym/asym-cheek-1-r": 0.40, "asym/asym-jaw-1-l": 0.40, "asym/asym-nose-1-r": 0.45, "asym/asym-mouth-1-l": 0.35, "asym/asym-eye-2-r": 0.30,
    }, YOUNG_MAN, Looks(beard=(0.60, 0.70, 0.10, 0.5), tan=(0.55, 0.480, 0.425), lines=0.42, folds=dict(bags=0.8, nose=0.7), shape=dict(hollow=0.75, temples=0.4, crooked=0.35, thin=0.4), lips=0.6, sun=0.75, spots=0.30, pores=1.0), farmer, fine=True, margin=3, note="player"),
    Person("SK_ashigaru_swarmer", dict(gender=1.0, age=0.44, muscle=0.58, weight=0.24, proportions=0.50, height=0.47), {
        **both(cheek__cheek_volume_decr=0.8, cheek__cheek_inner_decr=0.6, cheek__cheek_bones_incr=0.4, eyes__eye_bag_incr=0.5, eyes__eye_scale_decr=0.2), **oddly("swarmer", 0.45),
        "head/head-fat-decr": 0.8, "head/head-diamond": 0.8, "chin/chin-width-decr": 0.7, "chin/chin-prominent-decr": 0.6, "nose/nose-scale-vert-incr": 0.35, "nose/nose-point-down": 0.3, "mouth/mouth-angles-down": 0.4, "neck/neck-scale-horiz-decr": 0.4,
    }, YOUNG_MAN, Looks("Swarmer", hair="under", below=1.585, cut=1.440, strand=0.110, mess=1.7, count=0.30, brow=0.9, beard=(0.55, 0.6, 0.10, 0.4), band="", tan=(0.52, 0.45, 0.40), lines=0.5, shape=dict(teeth=0.9, hollow=0.8), sun=0.8, pores=1.0, dirt=1.6), swarmer),
    Person("SK_spear_wall", dict(gender=1.0, age=0.60, muscle=0.75, weight=0.52, proportions=0.50, height=0.50), {
        **both(cheek__cheek_bones_incr=0.7, eyes__eye_height2_decr=0.3, eyes__eye_bag_incr=0.4), **oddly("spear wall"),
        "head/head-square": 0.9, "chin/chin-width-incr": 0.8, "chin/chin-bones-incr": 0.6, "nose/nose-width2-incr": 0.5, "nose/nose-volume-incr": 0.35, "mouth/mouth-scale-horiz-incr": 0.35, "mouth/mouth-lowerlip-volume-decr": 0.4, "neck/neck-scale-horiz-incr": 0.5,
    }, MIDDLE_MAN, Looks("SpearWall", hair="under", below=1.580, cut=1.470, strand=0.030, count=0.26, brow=1.35, beard=(0.9, 1.0, 0.55, 0.5), beard_length=1.6, band="", tan=(0.47, 0.40, 0.35), lines=0.9, shape=dict(jaw=0.6, brow=0.5), sun=0.8, spots=0.4, pores=1.2, dirt=1.3), spear_wall),
    Person("SK_archer", dict(gender=1.0, age=0.50, muscle=0.62, weight=0.32, proportions=0.70, height=0.50), {
        **both(cheek__cheek_bones_incr=0.5, cheek__cheek_volume_decr=0.5, eyes__eye_corner2_up=0.45, eyes__eye_height2_decr=0.35, hands__hand_fingers_length_incr=0.4), **oddly("archer"),
        "head/head-oval": 0.9, "head/head-scale-vert-incr": 0.5, "chin/chin-height-incr": 0.35, "nose/nose-curve-convex": 0.6, "nose/nose-width1-decr": 0.4, "mouth/mouth-scale-horiz-decr": 0.25, "neck/neck-scale-vert-incr": 0.3,
    }, YOUNG_MAN, Looks("Archer", hair="under", below=1.585, cut=1.480, strand=0.045, count=0.28, mess=0.7, brow=0.8, beard=(0.35, 0.9, 0.0, 0.9), beard_length=1.9, band="", tan=(0.60, 0.53, 0.47), lines=0.55, folds=dict(crow=1.4), sun=0.5, pores=0.8, dirt=0.8), archer),
    Person("SK_charger", dict(gender=1.0, age=0.56, muscle=0.92, weight=0.66, proportions=0.50, height=0.53), {
        **both(cheek__cheek_volume_incr=0.4, cheek__cheek_bones_incr=0.5, eyes__eye_scale_decr=0.35), **oddly("charger", 0.4),
        "head/head-rectangular": 0.8, "head/head-fat-incr": 0.35, "chin/chin-jaw-drop-incr": 0.2, "chin/chin-width-incr": 0.8, "nose/nose-compression-compress": 0.6, "nose/nose-width3-incr": 0.6, "neck/neck-scale-horiz-incr": 0.9, "neck/neck-double-incr": 0.35,
        "eyebrows/eyebrows-angle-down": 0.6, "eyebrows/eyebrows-trans-down": 0.4,
    }, MIDDLE_MAN, Looks("Charger", hair="under", below=1.585, cut=1.395, strand=0.170, mess=2.0, count=0.30, brow=1.7, beard=(1.3, 1.1, 1.2, 1.0), beard_length=3.4, band="", tan=(0.50, 0.40, 0.34), lines=0.9, folds=dict(frown=1.6), shape=dict(brow=1.0, crooked=0.8), sun=0.8, spots=0.3, pores=1.4, dirt=1.2, scar=((-0.050, 0.030), (-0.040, -0.010), (-0.046, -0.050), (-0.030, -0.085))), charger),
    # Forty-eight, a farmer from a village of the plain who was pressed into service: under the mask he could be anybody's father.
    Person("SK_gonzo", dict(gender=1.0, age=0.78, muscle=0.80, weight=0.50, proportions=0.42, height=0.685), {
        **both(cheek__cheek_bones_incr=0.95, cheek__cheek_inner_decr=0.55, cheek__cheek_volume_decr=0.45, cheek__cheek_trans_down=0.35, eyes__eye_bag_incr=0.9, eyes__eye_corner2_down=0.75, eyes__eye_eyefold_down=0.7, eyes__eye_height2_decr=0.35, eyes__eye_scale_decr=0.10,
               ears__ear_scale_incr=0.45, ears__ear_lobe_incr=0.5, hands__hand_scale_incr=0.35), **oddly("gonzo", 0.5),
        "head/head-age-incr": 0.9, "head/head-square": 0.45, "chin/chin-width-incr": 0.45, "chin/chin-bones-incr": 0.4, "nose/nose-width2-incr": 0.55, "nose/nose-width3-incr": 0.65, "nose/nose-hump-incr": 0.6, "nose/nose-volume-incr": 0.45, "nose/nose-point-down": 0.10,
        "mouth/mouth-laugh-lines-in": 1.0, "mouth/mouth-angles-down": 0.65, "mouth/mouth-scale-horiz-incr": 0.35, "mouth/mouth-upperlip-volume-decr": 0.7, "mouth/mouth-lowerlip-volume-decr": 0.45, "mouth/mouth-philtrum-volume-decr": 0.3, "neck/neck-scale-horiz-incr": 0.6,
        "expression/units/asian/eyebrows-left-inner-up": 0.35, "expression/units/asian/eyebrows-right-inner-up": 0.45,       # worry, not anger
    }, OLD_MAN, Looks("Gonzo", hair="under", hair_mat="SakichiHair", below=1.585, cut=1.420, strand=0.120, mess=1.7, count=0.17, brow=1.45, brow_form=(0.0005, 0.0024, -0.0012), beard=(1.0, 0.95, 0.85, 0.7), beard_length=1.3, band="", tan=(0.48, 0.44, 0.41), lines=1.5, dirt=1.0,
                      shape=dict(brow=0.9, jowls=0.9, temples=0.8, hollow=0.7, bags=0.8, lines=1.0, crooked=0.7, thin=0.5), folds=dict(crow=1.2, nose=1.1), sun=1.0, spots=1.0, pores=1.5, lips=0.55, lids=0.16, grey=0.38,
                      scar=((-0.052, 0.018), (-0.046, -0.012), (-0.043, -0.038), (-0.034, -0.060))), gonzo, note="the boss"),
    # Sixty at least, and nothing on her that she does not need.
    Person("SK_nun", dict(gender=0.0, age=0.77, muscle=0.45, weight=0.24, proportions=0.55, height=0.585), {
        **both(cheek__cheek_bones_incr=0.65, cheek__cheek_volume_decr=0.8, cheek__cheek_inner_decr=0.7, eyes__eye_height2_decr=0.35, eyes__eye_bag_incr=0.4, eyes__eye_push1_in=0.35, eyes__eye_eyefold_down=0.5, ears__ear_scale_incr=0.35, ears__ear_lobe_incr=0.5), **oddly("nun", 0.22),
        "head/head-oval": 1.0, "head/head-fat-decr": 0.7, "head/head-scale-vert-incr": 0.35, "nose/nose-width1-decr": 0.5, "nose/nose-width2-decr": 0.3, "nose/nose-curve-convex": 0.45, "nose/nose-scale-vert-incr": 0.30, "chin/chin-width-decr": 0.35,
        "mouth/mouth-upperlip-volume-decr": 0.7, "mouth/mouth-lowerlip-volume-decr": 0.6, "mouth/mouth-laugh-lines-in": 0.5, "mouth/mouth-scale-horiz-incr": 0.10, "stomach/stomach-tone-incr": 0.4, "neck/neck-scale-horiz-decr": 0.4, "neck/neck-scale-vert-incr": 0.3,
    }, MIDDLE_WOMAN, Looks("Nun", hair="none", brow=0.45, brow_mat="BrowGrey", brow_form=(0.0010, 0.0, -0.0010), beard=(0, 0, 0, 0), band="", tan=(0.76, 0.69, 0.63), lines=0.95, folds=dict(brow=0.6, frown=0.5, nose=0.8, corner=0.7, cheek=0.55), shape=dict(temples=0.9, hollow=0.9, bones=0.2, lines=0.4, thin=0.8), sun=0.12, spots=0.45, pores=0.5, lips=0.4, lids=0.14, dirt=0.25), nun),
    # All ears and teeth, and a grin that comes before the word.
    Person("SK_yoichi", dict(gender=1.0, age=0.46, muscle=0.60, weight=0.30, proportions=0.60, height=0.49), {
        **both(cheek__cheek_volume_decr=0.5, cheek__cheek_trans_up=0.5, eyes__eye_corner2_down=0.55, eyes__eye_scale_incr=0.25, ears__ear_wing_incr=1.0, ears__ear_scale_incr=0.8), **oddly("yoichi", 0.45),
        "head/head-triangular": 0.6, "head/head-scale-vert-incr": 0.25, "chin/chin-height-incr": 0.25, "chin/chin-prognathism-incr": 0.2, "nose/nose-point-up": 0.8, "nose/nose-scale-vert-decr": 0.4, "nose/nose-width2-incr": 0.3, "nose/nose-nostrils-width-incr": 0.6, "mouth/mouth-scale-horiz-incr": 0.9, "mouth/mouth-angles-up": 0.9, "mouth/mouth-dimples-in": 0.8,
    }, YOUNG_MAN, Looks("Yoichi", back=(0.10, 0.62, 0.72), tail=(0.05, 0.11), droop=0.7, mess=1.45, count=0.60, brow=0.70, brow_form=(0.0030, 0.0010, 0.0022), beard=(0.9, 0.5, 0.15, 0.9), beard_length=1.3, band="", tan=(0.62, 0.55, 0.50), lines=0.5, folds=dict(brow=1.6, crow=1.6, nose=1.3, frown=0.3), shape=dict(teeth=0.35, temples=0.4, hollow=0.4, thin=0.7), sun=0.5, spots=0.5, pores=0.9, dirt=1.0), yoichi, margin=14),
    # A carpenter past sixty who has always eaten well: round, with a nose like a tuber.
    Person("SK_kahei", dict(gender=1.0, age=0.84, muscle=0.66, weight=0.78, proportions=0.38, height=0.46), {
        **both(cheek__cheek_volume_incr=0.7, cheek__cheek_trans_down=0.5, eyes__eye_bag_incr=1.0, eyes__eye_eyefold_down=0.5, eyes__eye_scale_decr=0.40, ears__ear_scale_incr=0.8, ears__ear_lobe_incr=0.9, hands__hand_scale_incr=0.4, hands__hand_fingers_diameter_incr=0.6), **oddly("kahei"),
        "head/head-round": 1.0, "head/head-fat-incr": 0.6, "head/head-scale-horiz-incr": 0.45, "head/head-age-incr": 0.5, "nose/nose-volume-incr": 1.0, "nose/nose-width3-incr": 0.9, "nose/nose-point-width-incr": 0.9, "chin/chin-width-incr": 0.7, "neck/neck-double-incr": 0.9, "neck/neck-scale-horiz-incr": 0.5, "mouth/mouth-angles-down": 0.6, "stomach/stomach-tone-decr": 0.7,
    }, OLD_MAN, Looks("Kahei", back=(0.0, 0.70, 0.66), tail=(0.03, 0.055), mess=1.1, hair_mat="HairGrey", brow_mat="BrowGrey", count=0.46, brow=1.9, brow_form=(-0.0008, -0.0006, 0.0010), beard=(0.9, 0.9, 0.7, 0.7), beard_length=1.2, band="LinenIndigo", tan=(0.62, 0.59, 0.57), lines=1.25, folds=dict(cheek=0.4, frown=1.3), shape=dict(jowls=1.2, bags=1.0, lines=1.0, brow=0.6, thin=0.6), sun=0.8, spots=0.9, pores=1.5, lips=0.5, lids=0.18, dirt=0.7), kahei, margin=8),
    Person("SK_child", dict(gender=0.0, age=0.115, muscle=0.45, weight=0.52, proportions=0.50, height=0.55), {**both(cheek__cheek_volume_incr=0.7, eyes__eye_scale_incr=0.25), **oddly("child", 0.15), "head/head-round": 0.5, "nose/nose-point-up": 0.4, "nose/nose-scale-vert-decr": 0.3, "chin/chin-height-decr": 0.3},
           YOUNG_WOMAN, Looks("Child", hair="hang", cut=1.462, fringe=1.588, mess=0.8, count=0.55, brow=0.45, beard=(0, 0, 0, 0), band="", tan=(0.80, 0.70, 0.62), lines=0.0, shape=dict(cheeks=0.7), sun=0.25, pores=0.15, dirt=0.9), child, note="the girl who stacks stones"),
    # Fourteen. Her brother's nose and his ears, but nothing in this face is finished yet.
    Person("SK_alin", dict(gender=0.0, age=0.265, muscle=0.50, weight=0.36, proportions=0.60, height=0.72), {
        **both(cheek__cheek_bones_incr=0.25, cheek__cheek_volume_incr=0.35, eyes__eye_scale_incr=0.18, eyes__eye_trans_out=0.25, eyes__eye_corner2_up=0.20, ears__ear_wing_incr=0.45, hands__hand_fingers_diameter_decr=0.3), **oddly("alin", 0.2),
        "head/head-round": 0.35, "nose/nose-width2-incr": 0.25, "nose/nose-greek-decr": 0.35, "nose/nose-point-width-incr": 0.25, "chin/chin-width-decr": 0.35, "chin/chin-height-decr": 0.35, "mouth/mouth-scale-horiz-decr": 0.15, "mouth/mouth-cupidsbow-incr": 0.35,
    }, YOUNG_WOMAN, Looks("Alin", back=(0.0, 0.98, -0.22), tail=(0.20, 0.31), droop=2.1, mess=0.75, count=0.60, brow=0.75, brow_form=(0.0012, 0.0, 0.0), beard=(0, 0, 0, 0), band="", tan=(0.70, 0.61, 0.54), lines=0.05, shape=dict(cheeks=0.35), sun=0.35, pores=0.25, dirt=0.4), alin, note="seen in the prologue and later chapters"),
    # People whom Sakichi meets once. None of them may be taken for the three at the ferry.
    # Hiiragi has never stood in the sun: long and pale, a high forehead, a mouth that gives nothing away.
    Person("SK_hiiragi", dict(gender=1.0, age=0.64, muscle=0.46, weight=0.36, proportions=0.62, height=0.53), {
        **both(cheek__cheek_bones_decr=0.35, cheek__cheek_inner_decr=0.55, cheek__cheek_volume_decr=0.35, eyes__eye_height2_decr=0.55, eyes__eye_eyefold_down=0.6, eyes__eye_corner2_up=0.35, eyes__eye_bag_incr=0.35, eyes__eye_trans_in=0.30, ears__ear_wing_decr=0.7, hands__hand_fingers_length_incr=0.45), **oddly("hiiragi", 0.16),
        "head/head-rectangular": 0.85, "head/head-scale-vert-incr": 0.45, "head/head-scale-horiz-decr": 0.25, "forehead/forehead-scale-vert-incr": 0.6, "chin/chin-width-decr": 0.45, "chin/chin-height-incr": 0.45, "chin/chin-prominent-decr": 0.30,
        "nose/nose-scale-vert-incr": 0.55, "nose/nose-width1-decr": 0.8, "nose/nose-width2-decr": 0.5, "nose/nose-width3-decr": 0.7, "nose/nose-greek-incr": 0.6, "nose/nose-point-down": 0.30,
        "mouth/mouth-scale-horiz-decr": 0.15, "mouth/mouth-upperlip-volume-decr": 0.8, "mouth/mouth-lowerlip-volume-decr": 0.5, "expression/units/asian/mouth-compression": 0.45, "neck/neck-scale-vert-incr": 0.4, "neck/neck-scale-horiz-decr": 0.3,
    }, MIDDLE_MAN, Looks("Hiiragi", back=(0.0, 0.62, 0.78), tail=(0.085, 0.095), pate=True, mess=0.25, count=0.62, brow=0.70, brow_form=(0.0015, -0.0010, -0.0015), beard=(0.10, 0.65, 0.0, 0.0), beard_length=1.0, band="", tan=(0.78, 0.70, 0.64), lines=0.75, folds=dict(brow=0.7, nose=1.3, bags=0.8, crow=0.7), shape=dict(temples=0.3, hollow=0.3, thin=1.0), sun=0.06, spots=0.10, pores=0.5, lips=0.45, lids=0.14, dirt=0.15, ink=1.0, neat=True), hiiragi, margin=4, collar=0.10, note="keeps the roll of merit"),
    # A mother of nearly forty who carries as much as any man: square, with a jaw that has made up its mind.
    Person("SK_otsune", dict(gender=0.0, age=0.60, muscle=0.62, weight=0.50, proportions=0.46, height=0.60), {
        **both(cheek__cheek_bones_incr=0.90, cheek__cheek_volume_decr=0.15, eyes__eye_bag_incr=0.60, eyes__eye_height2_decr=0.20, eyes__eye_corner2_down=0.35, eyes__eye_trans_out=0.25, hands__hand_scale_incr=0.25, hands__hand_fingers_diameter_incr=0.3), **oddly("otsune", 0.28),
        "head/head-square": 0.70, "head/head-scale-horiz-incr": 0.30, "chin/chin-width-incr": 0.35, "nose/nose-width2-incr": 0.7, "nose/nose-width3-incr": 0.65, "nose/nose-scale-vert-decr": 0.35, "nose/nose-greek-decr": 0.40, "mouth/mouth-scale-horiz-incr": 0.40, "mouth/mouth-lowerlip-volume-incr": 0.25, "mouth/mouth-laugh-lines-in": 0.55, "neck/neck-scale-horiz-incr": 0.35,
    }, MIDDLE_WOMAN, Looks("Otsune", back=(0.0, 0.93, -0.30), tail=(0.060, 0.120), droop=1.3, mess=1.75, count=0.62, brow=1.05, brow_form=(0.0, 0.0008, -0.0016), beard=(0, 0, 0, 0), band="", tan=(0.60, 0.50, 0.43), lines=0.70, folds=dict(brow=0.8, cheek=0.3), shape=dict(jaw=0.5, bones=0.6, bags=0.3, thin=0.4), sun=0.8, spots=0.5, pores=0.7, dirt=1.3), otsune, note="taken captive, freed at the cart"),
    # Small eyes, small nose, much cheek, and the smile of somebody who has something to sell.
    Person("SK_peddler", dict(gender=1.0, age=0.60, muscle=0.46, weight=0.86, proportions=0.40, height=0.475), {
        **both(cheek__cheek_volume_incr=1.0, cheek__cheek_bones_decr=0.4, cheek__cheek_trans_up=0.1, eyes__eye_scale_decr=0.45, eyes__eye_corner2_up=0.35, eyes__eye_bag_incr=0.35, eyes__eye_trans_in=0.25, ears__ear_lobe_incr=1.0), **oddly("peddler", 0.35),
        "head/head-round": 1.0, "head/head-fat-incr": 0.75, "chin/chin-height-decr": 0.40, "chin/chin-width-incr": 0.45, "neck/neck-double-incr": 1.0, "neck/neck-scale-horiz-incr": 0.5, "nose/nose-point-up": 0.6, "nose/nose-volume-incr": 0.35, "nose/nose-scale-vert-decr": 0.6, "nose/nose-greek-decr": 0.4, "mouth/mouth-scale-horiz-incr": 0.45, "mouth/mouth-angles-up": 0.75, "stomach/stomach-tone-decr": 0.5,
    }, MIDDLE_MAN, Looks("Peddler", hair="under", below=1.580, cut=1.470, strand=0.030, count=0.26, mess=0.7, brow=1.1, brow_form=(0.0022, 0.0006, 0.0016), beard=(0.35, 1.9, 0.10, 0.2), beard_length=1.9, band="", tan=(0.66, 0.56, 0.49), lines=0.55, folds=dict(nose=1.6, crow=1.7, cheek=0.0, corner=0.5), shape=dict(cheeks=0.45, thin=0.5), sun=0.7, spots=0.2, pores=1.2, dirt=0.6), peddler, note="buys cloth, sells what he can carry"),
    # Starved: a big skull, big eyes, and hardly a chin below them.
    Person("SK_porter", dict(gender=1.0, age=0.43, muscle=0.72, weight=0.08, proportions=0.58, height=0.515), {
        **both(cheek__cheek_volume_decr=1.0, cheek__cheek_inner_decr=0.9, cheek__cheek_bones_incr=0.9, eyes__eye_scale_incr=0.40, eyes__eye_height2_incr=0.25, eyes__eye_bag_incr=0.6, eyes__eye_push1_in=0.5, ears__ear_wing_incr=0.6, ears__ear_scale_incr=0.3, hands__hand_scale_incr=0.2), **oddly("porter", 0.40),
        "head/head-invertedtriangular": 0.9, "head/head-fat-decr": 1.0, "chin/chin-prominent-decr": 0.5, "chin/chin-width-decr": 0.6, "chin/chin-height-decr": 0.25, "nose/nose-hump-incr": 0.9, "nose/nose-width1-decr": 0.35, "nose/nose-point-width-decr": 0.5, "nose/nose-scale-vert-incr": 0.3, "mouth/mouth-lowerlip-volume-incr": 0.35, "mouth/mouth-scale-horiz-decr": 0.25, "neck/neck-scale-horiz-decr": 0.5, "neck/neck-scale-vert-incr": 0.45,
    }, YOUNG_MAN, Looks("Porter", hair="under", below=1.560, cut=1.430, strand=0.070, count=0.26, mess=1.9, brow=0.9, brow_form=(0.0008, 0.0022, 0.0), beard=(0.45, 0.35, 0.15, 0.3), beard_length=1.1, band="", tan=(0.45, 0.37, 0.315), lines=0.6, folds=dict(bags=1.7, cheek=2.0, brow=1.3), shape=dict(hollow=1.2, temples=1.1, bones=0.5), sun=0.9, spots=0.2, pores=0.9, dirt=1.8,
                        ropes=(("shoulder", "elbow", 0.02), ("shoulder", "elbow", 0.42), ("elbow", "hand", 0.90), ("elbow", "hand", 0.97))), porter, margin=9, note="carries timber for the fort"),
    # Past seventy: a hooked nose that nearly meets the chin, because there are no teeth left between them.
    Person("SK_sakube", dict(gender=1.0, age=0.95, muscle=0.40, weight=0.18, proportions=0.45, height=0.445), {
        **both(cheek__cheek_volume_decr=0.9, cheek__cheek_inner_decr=0.9, cheek__cheek_bones_incr=0.7, eyes__eye_bag_incr=0.9, eyes__eye_eyefold_down=0.8, eyes__eye_push1_in=0.6, eyes__eye_corner2_down=0.5, ears__ear_scale_incr=1.0, ears__ear_lobe_incr=0.9, hands__hand_fingers_diameter_decr=0.4), **oddly("sakube", 0.40),
        "head/head-age-incr": 0.9, "head/head-oval": 0.8, "head/head-fat-decr": 0.7, "chin/chin-prognathism-incr": 0.6, "chin/chin-prominent-incr": 0.6, "chin/chin-height-decr": 0.3, "nose/nose-scale-vert-incr": 0.55, "nose/nose-point-down": 0.9, "nose/nose-curve-convex": 0.8, "nose/nose-scale-depth-incr": 0.4, "mouth/mouth-laugh-lines-in": 0.9, "mouth/mouth-upperlip-volume-decr": 1.0, "mouth/mouth-lowerlip-volume-decr": 0.9, "neck/neck-scale-horiz-decr": 0.5,
    }, OLD_MAN, Looks("Sakube", back=(0.0, 0.90, 0.38), tail=(0.035, 0.070), droop=0.9, mess=1.6, hair_mat="HairOld", brow_mat="BrowOld", count=0.44, thin=0.30, brow=1.8, brow_form=(-0.0005, 0.0010, -0.0010), beard=(1.4, 0.8, 0.35, 1.3), beard_length=4.0, band="", tan=(0.57, 0.62, 0.66), lines=1.7, shape=dict(sunk=1.0, hollow=0.9, temples=1.2, bags=0.8, jowls=0.5, lines=0.6, thin=1.0), sun=0.7, spots=1.5, pores=1.2, lips=0.3, lids=0.22, dirt=1.4), sakube, note="wounded, at the village gate"),
    # A low forehead over a nose that a falling log has flattened; thirty years of smoke in every fold.
    Person("SK_charcoal", dict(gender=1.0, age=0.73, muscle=0.82, weight=0.50, proportions=0.40, height=0.49), {
        **both(cheek__cheek_bones_incr=0.75, cheek__cheek_volume_decr=0.1, eyes__eye_scale_decr=0.45, eyes__eye_height2_decr=0.45, eyes__eye_bag_incr=0.7, eyes__eye_push1_in=0.4, ears__ear_scale_decr=0.3, hands__hand_scale_incr=0.5, hands__hand_fingers_diameter_incr=0.5), **oddly("charcoal", 0.45),
        "head/head-square": 0.6, "head/head-rectangular": 0.25, "head/head-scale-horiz-incr": 0.55, "head/head-scale-vert-decr": 0.35, "forehead/forehead-scale-vert-decr": 0.8, "forehead/forehead-trans-backward": 0.5, "chin/chin-width-incr": 0.9, "chin/chin-jaw-drop-incr": 0.35, "nose/nose-volume-incr": 0.5, "nose/nose-width2-incr": 0.9, "nose/nose-width3-incr": 0.8, "nose/nose-compression-compress": 0.8, "nose/nose-greek-decr": 0.5,
        "mouth/mouth-scale-horiz-incr": 0.35, "eyebrows/eyebrows-trans-down": 0.7, "neck/neck-scale-horiz-incr": 0.8,
    }, MIDDLE_MAN, Looks("Charcoal", back=(0.12, 0.88, 0.22), tail=(0.050, 0.100), droop=1.1, mess=1.75, count=0.60, hair_mat="HairPepper", brow_mat="BrowGrey", brow=1.9, brow_form=(-0.0018, -0.0008, -0.0014), beard=(1.5, 1.2, 1.4, 1.2), beard_length=4.2, band="", tan=(0.44, 0.36, 0.31), lines=1.4, folds=dict(frown=1.3, crow=1.2), shape=dict(brow=1.5, jaw=0.9, crooked=1.1, bags=0.5, thin=0.6), sun=0.6, spots=0.6, pores=1.6, lips=0.4, lids=0.10, dirt=2.0, soot=1.7), charcoal, margin=4, note="burns charcoal in the hills"),
]
