"""Who appears in chapter 2, in the same form as character_cast.py.

The three new enemies have to stand apart from the four old ones and from each other at 12 m, so each owns an outline again: the
bearer a hump of straw and quilting behind a wall of bamboo, the gunner a pointed hat with a cloth behind the neck, the potter a cowl,
an apron to the shins and a bag at the hip. Gensai is one straight line: hair tied upright, a smooth black breastplate, nothing at the
shoulders or behind the neck, because the barrel on his back and his right hand need that room.
Nobody wears a crest; all equipment follows the late 16th century, and what is not certain is listed in Docs/ART.md.
"""
import dataclasses

import numpy as np

import character_gear as gear
import character_wear as wear
from character_cast import MIDDLE_MAN, MIDDLE_WOMAN, OLD_MAN, YOUNG_MAN, Person, both, oddly
from character_head import Looks
from character_kosode import Cut
from hata_mesh import tube


# Enemies ---------------------------------------------------------------------------------------------------------------
def shield_bearer(d):
    """A lime burner's hand with a wall of bamboo in front of him: work clothes, no iron, white to the elbows."""
    a = d.outfit
    d.trousers(mat="HempDyed", loose=0.022, low=0.41, tone=0.55)
    wear.shin_wraps(a, d.surface, d.J, "Hemp", 26, 15)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0145, half=0.322, length=0.70, cuff=0.440, sleeve=0.27, wrist=0.22, v_depth=0.25, mat="HempPale", band="Hemp", shirt="", fine=False, worn=1.5, fray=120, gather=0.10,
                 patches=(([(.07, .32), (.19, .315), (.185, .43), (.075, .425)], "Hemp", 0.5), ([(-.20, -.12), (-.10, -.125), (-.105, -.23), (-.195, -.225)], "ClothBrown", 0.6))))
    wear.belt(a, d.cloth, 0.945, "Hemp", 0.050, turns=2, squats=True)
    gear.shoulder_yoke(a, d.tree(), "Hemp")
    gear.straw_back(a, d.tree())
    gear.load_straps(a, d.tree())
    with d.gear.rigid(head=1.0):
        wear.head_cloth(d.gear, d.head, "LinenIndigo", front=20.0, tied=True)


def musketeer(d):
    """One of a row. Every charge has its tube, every tube its place, and his hand knows them without him."""
    a = d.outfit
    d.trousers(mat="ClothSlate", loose=0.016, low=0.41, tone=0.45)
    wear.shin_wraps(a, d.surface, d.J, "HempBlack", 22, 15)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(0.995, 0.985)
    d.kosode(Cut(step=0.0145, half=0.268, length=0.70, cuff=0.530, sleeve=0.215, wrist=0.16, mat="ClothAsh", band="ClothSlate", shirt="", fine=False, worn=0.7), shell, guards=dict(l=-0.105, r=-0.105), bound=True)
    wear.cuirass(a, shell, "LacquerBrown", rows=4, cols=36, chipped=0.45, trim=True)
    wear.skirt_plates(a, shell, "LacquerBrown", "ClothSlate", panels=6, rows=3, length=0.170, flare=0.045, chipped=0.5)
    wear.arm_guards(a, d.surface, d.J, "ClothSlate", "LacquerBrown", hand=False, splints=3, upper=0.112)
    wear.belt(a, d.cloth, 0.985, "HempBlack", 0.042, turns=0, bow=False, bulk=0.026)
    gear.powder_tubes(a, d.tree())
    gear.ember_case(a)
    gear.match_coil(a)
    gear.ball_pouch(a)
    with d.gear.rigid(head=1.0):
        gear.pointed_hat(d.gear)
        gear.neck_cloth(d.gear)
        wear.chin_cord(d.gear, d.head, "ClothAsh")


def bomber(d):
    """He boils saltpetre and fills the pots himself. Leather where it burns first, bare arms, because sleeves catch fire."""
    a = d.outfit
    d.trousers(mat="ClothUmber", loose=0.020, low=0.42, tone=0.4)
    wear.shin_wraps(a, d.surface, d.J, "LeatherWork", 14, 13)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.325, length=0.66, cuff=0.385, sleeve=0.27, wrist=0.235, v_depth=0.22, mat="ClothRust", band="ClothUmber", shirt="", fine=False, worn=1.4, fray=130, gather=0.10,
                 patches=(([(-.21, .30), (-.10, .295), (-.105, .41), (-.205, .415)], "LeatherWork", 0.5),)))
    wear.belt(a, d.cloth, 0.955, "LeatherWork", 0.050, turns=0, bow=False, squats=True)
    gear.bib_apron(a, d.tree())
    gear.bag_of_pots(a, d.tree())
    wear.hood(a, d.surface, d.J, "LeatherSmoked", 1.330, hem="LeatherWork")


def gensai(d):
    """The master of the guns: everything on him is there for a reason, and he can name the number."""
    a = d.outfit
    d.trousers(mat="ClothUmber", loose=0.034, low=0.41, tone=0.35, voxel=0.0195)
    wear.shin_wraps(a, d.surface, d.J, "ClothBlack", 34, 19)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(0.985, 0.985)
    d.kosode(Cut(step=0.0142, half=0.268, length=0.66, cuff=0.530, sleeve=0.215, wrist=0.17, mat="ClothAsh", band="ClothBlack", shirt="HempPale", fine=False, worn=0.3), shell, guards=dict(l=-0.105, r=-0.105), bound=True)
    first = len(a.V)
    gear.smooth_cuirass(a, shell)
    plate = gear.worn_since(a, first)
    # Not dense, and not of the cloth of his collar: far away Nanite drops such cords and gives their area to what is left of the
    # material. His collar then stood around his head like a fan, from about ten metres on.
    wear.skirt_plates(a, shell, "LacquerBlack", "ClothAsh", panels=6, rows=4, length=0.200, flare=0.055, chipped=0.4)
    wear.arm_guards(a, d.surface, d.J, "ClothBlack", "LacquerBlack", hand=False, splints=5, upper=0.112, chipped=0.4)
    wear.belt(a, d.cloth, 0.985, "ClothBlack", 0.052, turns=0, bow=False, bulk=0.028)
    gear.crossed_cords(a, plate)
    gear.cannon_sling(a, gear.worn_since(a, first))
    gear.pistol_loops(a)
    gear.counting_beads(a, d.tree())
    gear.plumb_line(a)


# People ------------------------------------------------------------------------------------------------------------------
def toothless(d, wraps="lr"):
    """A foot soldier who has lost his hat, a tooth and three fights against the same man, and bears no grudge."""
    a = d.outfit
    d.trousers(mat="HempDyed", low=0.41, tone=0.45)
    wear.shin_wraps(a, d.surface, d.J, "Hemp", 30, 17, sides=wraps)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(1.0, 0.985)
    d.kosode(Cut(step=0.0145, length=0.74, cuff=0.545, mat="LinenIndigo", band="HempBlack", shirt="HempPale", fine=False, worn=1.45, fray=70,
                 patches=(([(.10, .33), (.20, .325), (.195, .43), (.105, .425)], "ClothOchre", 0.5), ([(-.29, -.02), (-.20, -.03), (-.195, .07), (-.285, .08)], "Hemp", 0.5))), shell, bound=True)
    wear.cuirass(a, shell, "LacquerBlack", rows=5, cols=36, chipped=0.95, trim=True)
    wear.skirt_plates(a, shell, "LacquerBlack", "Rope", panels=6, rows=3, length=0.185, flare=0.050, chipped=0.9)
    wear.belt(a, d.cloth, 0.985, "ClothOchre", 0.040, turns=1, bulk=0.022)
    gear.wooden_plug(a, d.tree())


def lean_soldier(d):
    """Nothing fits him: too long for the sleeves, too thin for the belt, and one legging is still in his hand."""
    a = d.outfit
    d.trousers(mat="ClothGrey", loose=0.012, low=0.43, tone=0.4)
    wear.shin_wraps(a, d.surface, d.J, "HempDyed", 26, 15, sides="r")
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.318, length=0.60, cuff=0.475, sleeve=0.26, wrist=0.20, neck=0.095, v_depth=0.32, mat="HempDyed", band="ClothGrey", shirt="", fine=False, worn=1.5, fray=130, gather=0.14,
                 patches=(([(-.19, .34), (-.09, .335), (-.095, .45), (-.185, .455)], "LinenIndigo", 0.5), ([(.08, -.10), (.18, -.105), (.175, -.21), (.085, -.205)], "ClothBrown", 0.5))))
    wear.belt(a, d.cloth, 0.950, "Hemp", 0.040, turns=2)
    tree = d.tree()
    wear.towel(a, tree, "ClothFadedRed")


def messenger(d):
    """Runs from the fort to the yards and back: skirts tucked up, legs bound tight, the letter on his back."""
    a = d.outfit
    d.trousers(mat="HempPale", loose=0.010, low=0.42, tone=0.35, top=0.790)
    wear.shin_wraps(a, d.surface, d.J, "HempBlack", 44, 23)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.320, length=0.640, cuff=0.520, sleeve=0.27, wrist=0.20, v_depth=0.22, mat="ClothMustard", band="ClothBlack", shirt="HempPale", fine=False, worn=0.7))
    wear.belt(a, d.cloth, 0.955, "ClothBlack", 0.070, turns=0, bow=False, tone=0.35)
    gear.letter_tube(a, d.tree())


def saltpeter_maker(d):
    """Digs the earth out from under other people's floors, washes and boils it: brown to the knees, white at the wrists."""
    a = d.outfit
    d.trousers(mat="ClothBrown", loose=0.024, low=0.41, tone=0.35, top=0.950)
    wear.shin_wraps(a, d.surface, d.J, "Hemp", 20, 15)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0140, half=0.326, length=0.64, cuff=0.405, sleeve=0.28, wrist=0.22, v_depth=0.28, mat="ClothMoss", band="ClothBrown", shirt="", fine=False, worn=1.7, fray=150, gather=0.10,
                 patches=(([(.08, .30), (.20, .295), (.195, .42), (.085, .415)], "Hemp", 0.5), ([(-.18, -.14), (-.07, -.14), (-.075, -.25), (-.175, -.25)], "HempDyed", 0.5))))
    wear.belt(a, d.cloth, 0.940, "Hemp", 0.045, turns=2, squats=True)
    wear.apron(a, d.tree(), 0.950, 0.36, 0.150, "Hemp", key="salt", squats=True)
    with d.gear.rigid(head=1.0):
        wear.head_cloth(d.gear, d.head, "ClothSlate", front=15.0, tied=True)


def sugino_headman(d):
    """He has put on his good jacket at midnight, because somebody has to stand in front."""
    a = d.outfit
    d.trousers(mat="ClothSlate", loose=0.020, low=0.42, tone=0.4)
    wear.shin_wraps(a, d.surface, d.J, "HempPale", 34, 19)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.334, length=0.96, cuff=0.580, sleeve=0.31, wrist=0.215, v_depth=0.21, mat="ClothPlum", band="ClothBlack", shirt="HempPale", fine=False, worn=0.5))
    wear.belt(a, d.cloth, 0.950, "ClothBlack", 0.080, turns=0, bow=False, tone=0.35, bulk=0.010)
    wear.towel(a, d.tree(), "HempPale")
    with a.rigid(pelvis=0.9, thigh_l=0.1):              # wooden tallies of the village, one for each house
        for k in range(5):
            x = 0.150 + 0.007 * k
            tube(a, [(x, -0.118 + 0.010 * k, 0.905), (x + 0.004, -0.120 + 0.011 * k, 0.795 + 0.010 * (k % 2))], 0.0115, "WoodPale", ("tally", k), 6, squash=0.28, tone=0.3 + 0.1 * k, dirt=0.3)
        tube(a, [(0.146, -0.108, 0.955), (0.158, -0.104, 0.915), (0.180, -0.080, 0.905)], 0.0030, "Rope", "tallies", 5)


def sugino_villager(d):
    """A farmer who was asleep an hour ago."""
    a = d.outfit
    d.trousers(mat="ClothBrown", loose=0.020, low=0.47, tone=0.5)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0140, half=0.324, length=0.80, cuff=0.530, sleeve=0.30, wrist=0.23, v_depth=0.27, mat="ClothLeaf", band="HempDyed", shirt="", fine=False, worn=1.4, fray=100,
                 patches=(([(.10, .30), (.21, .295), (.205, .41), (.105, .405)], "HempDyed", 0.5), ([(-.20, .50), (-.10, .50), (-.105, .61), (-.195, .61)], "Hemp", 0.5))))
    wear.belt(a, d.cloth, 0.945, "Hemp", 0.045, turns=2, squats=True, snug=True)


def kneeler(d):
    """A woman of the village, work trousers under a short robe, a cloth over her hair."""
    a = d.outfit
    d.trousers(mat="ClothSlate", loose=0.026, low=0.42, tone=0.45)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.322, length=0.78, cuff=0.500, sleeve=0.30, wrist=0.23, v_depth=0.22, mat="ClothFadedRed", band="ClothBrown", shirt="HempPale", fine=False, worn=1.4, fray=70,
                 patches=(([(-.22, .38), (-.11, .375), (-.115, .49), (-.215, .485)], "ClothOchre", 0.5), ([(.08, -.14), (.18, -.14), (.175, -.24), (.085, -.24)], "HempDyed", 0.5))))
    wear.belt(a, d.cloth, 0.960, "ClothSlate", 0.060, turns=0, tone=0.4, bulk=0.002, squats=True, snug=True)
    wear.apron(a, d.tree(), 0.965, 0.40, 0.150, "HempDyed", key="kneeler")
    with d.gear.rigid(head=1.0):
        wear.head_cloth(d.gear, d.head, "HempPale", front=22.0, back=-20.0, tied=True)


def kneeler_b(d):
    """An old man of the same village in everything he owns, one thing over the other."""
    a = d.outfit
    d.trousers(mat="Hemp", loose=0.016, low=0.41, tone=0.35)
    wear.shin_wraps(a, d.surface, d.J, "ClothBrown", 22, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.330, length=0.88, cuff=0.570, sleeve=0.33, wrist=0.26, v_depth=0.24, mat="ClothOchre", band="ClothUmber", shirt="Hemp", fine=False, worn=1.6, fray=120,
                 patches=(([(.09, .42), (.21, .415), (.205, .54), (.095, .535)], "ClothBrown", 0.5), ([(-.23, .10), (-.13, .095), (-.125, .20), (-.225, .205)], "HempDyed", 0.5))))
    wear.belt(a, d.cloth, 0.945, "ClothUmber", 0.045, turns=1, bulk=0.002, squats=True, snug=True)


def sentry(d):
    """Stands where he was put. Brown iron and a low, wide hat."""
    a = d.outfit
    d.trousers(mat="ClothUmber", loose=0.014, low=0.41, tone=0.4)
    wear.shin_wraps(a, d.surface, d.J, "Hemp", 26, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(1.0, 0.985)
    d.kosode(Cut(step=0.0145, length=0.72, cuff=0.545, mat="ClothSlate", band="ClothUmber", shirt="", fine=False, worn=1.0), shell, bound=True)
    wear.cuirass(a, shell, "LacquerBrown", rows=5, cols=36, chipped=0.6, trim=True)
    wear.skirt_plates(a, shell, "LacquerBrown", "Rope", panels=6, rows=3, length=0.185, flare=0.050, chipped=0.6)
    wear.belt(a, d.cloth, 0.985, "Hemp", 0.040, turns=1, bulk=0.022)
    with d.gear.rigid(head=1.0):
        gear.pointed_hat(d.gear, "LacquerBrown", radius=0.238, height=0.098, tilt=0.08, low=0.034)
        wear.chin_cord(d.gear, d.head, "Hemp")


def sentry_b(d):
    """The other one: no hat left for him, a rag around the head, one shoulder plate from a better man."""
    a = d.outfit
    d.trousers(mat="ClothGrey", loose=0.016, low=0.42, tone=0.45)
    wear.shin_wraps(a, d.surface, d.J, "HempBlack", 28, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(1.02, 1.0)
    d.kosode(Cut(step=0.0145, length=0.70, cuff=0.530, mat="ClothMoss", band="HempBlack", shirt="", fine=False, worn=1.2, fray=70), shell, bound=True)
    wear.cuirass(a, shell, "LacquerBlack", rows=6, cols=36, chipped=0.8, trim=True)
    wear.skirt_plates(a, shell, "LacquerBlack", "ClothOchre", panels=7, rows=3, length=0.190, flare=0.055, chipped=0.8)
    wear.belt(a, d.cloth, 0.985, "ClothBrown", 0.045, turns=1, bulk=0.024)
    with d.gear.rigid(head=1.0):
        wear.head_cloth(d.gear, d.head, "ClothUmber", front=17.0, tied=True)


def captive(d):
    """Carries powder for the men who caught him, at the end of a rope."""
    a = d.outfit
    d.trousers(mat="ClothBrown", loose=0.012, low=0.55, tone=0.5)
    d.kosode(Cut(step=0.0138, half=0.300, length=0.66, cuff=0.420, sleeve=0.26, wrist=0.225, neck=0.090, v_depth=0.33, belt=0.935, mat="Hemp", band="Hemp", shirt="", fine=False, worn=1.9, fray=190, gather=0.12,
                 patches=(([(.07, -.18), (.17, -.18), (.165, -.29), (.075, -.29)], "HempDyed", 0.5), ([(-.18, .30), (-.08, .30), (-.085, .41), (-.175, .41)], "ClothBrown", 0.5))))
    gear.waist_rope(a, d.cloth, 0.940)
    gear.wrist_rope(a, d.J, "l")


def captive_b(d):
    """The one next to him: the clothes of a townsman, which has not helped him."""
    a = d.outfit
    d.trousers(mat="ClothGrey", loose=0.014, low=0.50, tone=0.4)
    d.kosode(Cut(step=0.0140, half=0.318, length=0.78, cuff=0.500, sleeve=0.29, wrist=0.23, v_depth=0.30, belt=0.940, mat="ClothSlate", band="ClothGrey", shirt="", fine=False, worn=1.8, fray=150, gather=0.10,
                 patches=(([(-.21, .20), (-.10, .195), (-.105, .32), (-.205, .325)], "ClothAsh", 0.4),)))
    gear.waist_rope(a, d.cloth, 0.945, 0.22)
    gear.wrist_rope(a, d.J, "lr")


PEOPLE = [
    # Forty, a round skull on a bull's neck, and eyes that have watered in lime dust for twenty years.
    Person("SK_shield_bearer", dict(gender=1.0, age=0.57, muscle=0.88, weight=0.58, proportions=0.42, height=0.49), {
        **both(cheek__cheek_bones_incr=0.55, cheek__cheek_volume_incr=0.25, eyes__eye_scale_decr=0.35, eyes__eye_bag_incr=0.8, eyes__eye_eyefold_down=0.6, eyes__eye_trans_out=0.35, ears__ear_scale_decr=0.35, ears__ear_wing_decr=0.4, hands__hand_scale_incr=0.45, hands__hand_fingers_diameter_incr=0.6), **oddly("bearer", 0.4),
        "head/head-round": 0.8, "head/head-scale-horiz-incr": 0.45, "forehead/forehead-scale-vert-decr": 0.35, "chin/chin-width-incr": 0.7, "chin/chin-height-decr": 0.35, "nose/nose-width3-incr": 0.8, "nose/nose-scale-vert-decr": 0.5, "nose/nose-point-up": 0.35, "nose/nose-volume-incr": 0.4,
        "mouth/mouth-scale-horiz-incr": 0.55, "mouth/mouth-lowerlip-volume-incr": 0.45, "neck/neck-scale-horiz-incr": 1.0, "neck/neck-scale-vert-decr": 0.4,
    }, MIDDLE_MAN, Looks("ShieldBearer", hair="under", below=1.575, cut=1.470, strand=0.026, count=0.24, mess=1.2, brow=1.1, brow_form=(0.0010, 0.0006, -0.0016), beard=(0.8, 0.5, 0.9, 0.4), beard_length=1.1, band="", tan=(0.53, 0.44, 0.38), lines=0.9, folds=dict(crow=1.6, bags=1.4), shape=dict(jowls=0.5, bags=0.6, cheeks=0.3, crooked=0.4),
                         sun=0.6, spots=0.3, pores=1.3, dirt=0.7, lids=0.12, lime=1.0), shield_bearer, margin=7, note="lime worker pressed into service"),
    # Nineteen; the drill has taken every expression out of a face that has hardly had one yet.
    Person("SK_musketeer", dict(gender=1.0, age=0.445, muscle=0.62, weight=0.40, proportions=0.55, height=0.50), {
        **both(cheek__cheek_bones_incr=0.35, cheek__cheek_volume_incr=0.15, cheek__cheek_inner_decr=0.2, eyes__eye_height2_decr=0.25, eyes__eye_trans_in=0.20, eyes__eye_corner2_up=0.15, ears__ear_wing_incr=0.5), **oddly("musketeer", 0.25),
        "head/head-rectangular": 0.5, "head/head-scale-vert-incr": 0.2, "chin/chin-width-incr": 0.25, "chin/chin-height-incr": 0.2, "nose/nose-width2-incr": 0.35, "nose/nose-point-width-incr": 0.4, "nose/nose-greek-decr": 0.3,
        "mouth/mouth-scale-horiz-decr": 0.20, "mouth/mouth-upperlip-volume-incr": 0.25, "expression/units/asian/mouth-compression": 0.35, "neck/neck-scale-horiz-decr": 0.2,
    }, YOUNG_MAN, Looks("Musketeer", hair="under", below=1.575, cut=1.480, strand=0.024, count=0.24, mess=0.5, brow=0.85, brow_form=(0.0, -0.0008, -0.0012), beard=(0.12, 0.25, 0.0, 0.1), band="", tan=(0.58, 0.51, 0.45), lines=0.35, folds=dict(frown=0.9), shape=dict(jaw=0.4, thin=0.3), sun=0.5, pores=0.8, dirt=0.8, powder=0.9), musketeer),
    # Fifty: no brows left, a blunt nose, one side of the jaw glazed like his own pots.
    Person("SK_bomber", dict(gender=1.0, age=0.69, muscle=0.74, weight=0.56, proportions=0.42, height=0.48), {
        **both(cheek__cheek_bones_incr=0.6, cheek__cheek_volume_decr=0.2, eyes__eye_height2_decr=0.4, eyes__eye_scale_decr=0.2, eyes__eye_bag_incr=0.7, eyes__eye_trans_in=0.35, hands__hand_scale_incr=0.35, hands__hand_fingers_diameter_incr=0.4), **oddly("bomber", 0.55),
        "head/head-square": 0.35, "head/head-triangular": 0.45, "chin/chin-width-incr": 0.55, "chin/chin-prominent-incr": 0.4, "nose/nose-scale-depth-incr": 0.5, "nose/nose-point-width-incr": 0.8, "nose/nose-width1-incr": 0.5, "nose/nose-hump-incr": 0.35,
        "mouth/mouth-angles-down": 0.45, "mouth/mouth-scale-horiz-incr": 0.2, "mouth/mouth-lowerlip-volume-decr": 0.4, "mouth/mouth-laugh-lines-in": 0.5,
    }, MIDDLE_MAN, Looks("Bomber", hair="none", brow=0.18, beard=(0.35, 0.25, 0.10, 0.2), beard_length=0.8, band="", tan=(0.52, 0.42, 0.36), lines=1.2, folds=dict(brow=1.4, crow=1.3), shape=dict(brow=0.8, hollow=0.5, lines=0.7, thin=0.6), sun=0.9, spots=0.5, pores=1.3, dirt=1.0, soot=0.45, burns=1.0, powder=0.5, lids=0.06), bomber, margin=10, note="saltpetre maker"),
    # About fifty and looks at people as if they stood behind glass: narrow skull, flat cheeks, a mouth like a ruled line.
    Person("SK_gensai", dict(gender=1.0, age=0.705, muscle=0.60, weight=0.34, proportions=0.66, height=0.585), {
        **both(cheek__cheek_bones_incr=0.55, cheek__cheek_inner_decr=0.75, cheek__cheek_volume_decr=0.65, eyes__eye_height2_decr=0.65, eyes__eye_push1_in=0.45, eyes__eye_corner2_down=0.15, eyes__eye_bag_incr=0.45, eyes__eye_scale_decr=0.15, ears__ear_scale_incr=0.25, ears__ear_wing_decr=0.5, hands__hand_fingers_length_incr=0.40, hands__hand_fingers_diameter_decr=0.2), **oddly("gensai", 0.24),
        "head/head-invertedtriangular": 0.55, "head/head-rectangular": 0.45, "head/head-scale-horiz-decr": 0.35, "head/head-fat-decr": 0.5, "forehead/forehead-scale-vert-incr": 0.35, "chin/chin-width-decr": 0.25, "chin/chin-prominent-incr": 0.35, "chin/chin-bones-incr": 0.45,
        "nose/nose-scale-vert-incr": 0.40, "nose/nose-width1-decr": 0.35, "nose/nose-width3-incr": 0.15, "nose/nose-hump-incr": 0.55, "nose/nose-scale-depth-incr": 0.25,
        "mouth/mouth-scale-horiz-incr": 0.30, "mouth/mouth-upperlip-volume-decr": 0.9, "mouth/mouth-lowerlip-volume-decr": 0.7, "mouth/mouth-laugh-lines-in": 0.6, "expression/units/asian/mouth-compression": 0.35, "neck/neck-scale-vert-incr": 0.35,
    }, MIDDLE_MAN, Looks("Gensai", hair_mat="HairIron", brow_mat="BrowGrey", back=(0.0, 0.40, 0.92), tail=(0.075, 0.115), droop=0.12, mess=0.30, count=0.62, brow=0.95, brow_form=(-0.0008, -0.0030, -0.0020), beard=(1.35, 0.55, 0.0, 0.9), beard_length=3.0, band="", tan=(0.60, 0.53, 0.48), lines=1.35, folds=dict(frown=1.7, nose=1.4, crow=0.7, cheek=1.2, brow=0.6),
                         shape=dict(temples=0.7, hollow=0.9, brow=0.6, bones=0.4, thin=1.0), sun=0.35, spots=0.35, pores=0.9, lips=0.35, lids=0.17, grey=0.45, dirt=0.35, powder=1.0), gensai, note="boss of chapter 2, gunnery master, about fifty"),
    # Twenty-six and glad to see you: broad and flat, a snub nose, brows that go up in the middle, and the gap.
    Person("SK_toothless", dict(gender=1.0, age=0.475, muscle=0.62, weight=0.40, proportions=0.50, height=0.475), {
        **both(cheek__cheek_volume_incr=0.45, cheek__cheek_bones_incr=0.5, cheek__cheek_trans_up=0.35, eyes__eye_scale_incr=0.10, eyes__eye_corner2_down=0.40, eyes__eye_trans_out=0.35, ears__ear_wing_incr=0.55, ears__ear_scale_incr=0.25), **oddly("toothless", 0.45),
        "head/head-round": 0.55, "head/head-square": 0.35, "head/head-scale-horiz-incr": 0.35, "chin/chin-height-decr": 0.25, "chin/chin-width-incr": 0.35, "nose/nose-scale-vert-decr": 0.65, "nose/nose-point-up": 0.65, "nose/nose-width3-incr": 0.75, "nose/nose-greek-decr": 0.6, "nose/nose-nostrils-width-incr": 0.35,
        "mouth/mouth-scale-horiz-incr": 0.65, "mouth/mouth-angles-up": 0.45, "mouth/mouth-lowerlip-volume-incr": 0.2, "mouth/mouth-upperlip-volume-decr": 0.2,
        "expression/units/asian/eyebrows-left-inner-up": 0.45, "expression/units/asian/eyebrows-right-inner-up": 0.35, "expression/units/asian/mouth-upward-retraction": 0.30, "expression/units/asian/mouth-open": 0.05,
    }, YOUNG_MAN, Looks("Toothless", back=(0.12, 0.80, 0.50), tail=(0.05, 0.10), droop=0.9, mess=1.8, count=0.58, brow=1.25, brow_form=(0.0022, 0.0016, 0.0006), beard=(0.5, 0.35, 0.10, 0.6), beard_length=1.1, band="", tan=(0.50, 0.42, 0.365), lines=0.45, folds=dict(brow=1.4, crow=1.2), shape=dict(cheeks=0.35, crooked=0.9), sun=0.9, spots=0.2, pores=0.9, dirt=1.4, gap=1),
           toothless, note="flagless foot soldier, walks at Sakichi's side"),
    # Thirty, all neck and wrists; an Adam's apple before the chin.
    Person("SK_lean_soldier", dict(gender=1.0, age=0.505, muscle=0.52, weight=0.10, proportions=0.68, height=0.565), {
        **both(cheek__cheek_volume_decr=1.0, cheek__cheek_inner_decr=0.6, cheek__cheek_bones_decr=0.2, cheek__cheek_trans_down=0.3, eyes__eye_trans_in=0.4, eyes__eye_scale_incr=0.1, eyes__eye_corner2_down=0.25, ears__ear_scale_incr=0.65, ears__ear_wing_incr=0.3, hands__hand_fingers_length_incr=0.4), **oddly("lean", 0.45),
        "head/head-oval": 0.6, "head/head-scale-vert-incr": 0.75, "head/head-scale-horiz-decr": 0.4, "head/head-fat-decr": 0.9, "chin/chin-prominent-decr": 0.9, "chin/chin-width-decr": 0.6, "chin/chin-jaw-drop-incr": 0.3, "nose/nose-scale-vert-incr": 0.7, "nose/nose-scale-depth-incr": 0.6, "nose/nose-point-down": 0.5, "nose/nose-width3-decr": 0.4,
        "mouth/mouth-scale-horiz-decr": 0.3, "mouth/mouth-lowerlip-volume-incr": 0.3, "neck/neck-scale-vert-incr": 0.9, "neck/neck-scale-horiz-decr": 0.7,
    }, YOUNG_MAN, Looks("LeanSoldier", back=(-0.05, 0.92, 0.18), tail=(0.03, 0.06), droop=1.2, mess=1.3, count=0.56, brow=0.7, brow_form=(0.0018, 0.0012, 0.0014), beard=(0.7, 0.9, 0.05, 1.1), beard_length=1.6, band="", tan=(0.60, 0.54, 0.485), lines=0.65, folds=dict(brow=1.5, nose=1.2), shape=dict(hollow=1.0, temples=0.6, teeth=0.4), sun=0.4, spots=0.2, pores=0.8, dirt=1.2), lean_soldier, margin=7),
    # Twenty-two, wind in the face since he was twelve.
    Person("SK_messenger", dict(gender=1.0, age=0.455, muscle=0.70, weight=0.22, proportions=0.66, height=0.50), {
        **both(cheek__cheek_bones_incr=0.8, cheek__cheek_volume_decr=0.45, eyes__eye_corner2_up=0.5, eyes__eye_height2_decr=0.2, eyes__eye_trans_out=0.15, ears__ear_wing_decr=0.5, ears__ear_scale_decr=0.3), **oddly("messenger", 0.28),
        "head/head-diamond": 0.75, "head/head-scale-vert-decr": 0.2, "chin/chin-prominent-incr": 0.45, "chin/chin-width-decr": 0.3, "chin/chin-bones-incr": 0.35, "nose/nose-greek-incr": 0.35, "nose/nose-width2-decr": 0.3, "nose/nose-width3-incr": 0.2, "nose/nose-point-up": 0.2,
        "mouth/mouth-scale-horiz-incr": 0.15, "mouth/mouth-cupidsbow-incr": 0.4, "mouth/mouth-angles-down": 0.2,
    }, YOUNG_MAN, Looks("Messenger", back=(0.0, 0.66, 0.74), tail=(0.07, 0.10), droop=0.5, mess=0.6, count=0.60, brow=1.15, brow_form=(0.0, -0.0014, 0.0010), beard=(0.10, 0.20, 0.0, 0.1), band="Linen", tan=(0.47, 0.385, 0.33), lines=0.4, folds=dict(crow=1.7), shape=dict(bones=0.7, hollow=0.5, thin=0.2), sun=1.0, pores=0.7, dirt=0.8), messenger),
    # Sixty: brows like a hedge, nose like a spade, half deaf from the boiling kettles.
    Person("SK_saltpeter_maker", dict(gender=1.0, age=0.80, muscle=0.64, weight=0.42, proportions=0.40, height=0.465), {
        **both(cheek__cheek_bones_incr=0.4, cheek__cheek_inner_decr=0.6, cheek__cheek_trans_down=0.5, eyes__eye_scale_decr=0.3, eyes__eye_eyefold_down=0.9, eyes__eye_bag_incr=0.8, eyes__eye_trans_out=0.2, ears__ear_scale_incr=0.7, ears__ear_wing_incr=0.45, hands__hand_scale_incr=0.35), **oddly("saltpeter", 0.45),
        "head/head-rectangular": 0.7, "head/head-age-incr": 0.6, "chin/chin-height-incr": 0.5, "chin/chin-width-incr": 0.35, "nose/nose-scale-vert-incr": 0.45, "nose/nose-width1-incr": 0.5, "nose/nose-width2-incr": 0.8, "nose/nose-width3-incr": 0.45, "nose/nose-volume-incr": 0.6, "nose/nose-point-down": 0.4,
        "mouth/mouth-laugh-lines-in": 0.8, "mouth/mouth-upperlip-volume-decr": 0.7, "mouth/mouth-angles-down": 0.35, "neck/neck-scale-horiz-incr": 0.3,
    }, OLD_MAN, Looks("SaltpeterMaker", hair="under", hair_mat="HairGrey", brow_mat="BrowOld", below=1.575, cut=1.465, strand=0.030, count=0.24, brow=2.1, brow_form=(-0.0010, 0.0014, -0.0010), beard=(1.1, 0.7, 0.9, 0.9), beard_length=2.4, band="", tan=(0.53, 0.51, 0.47), lines=1.5, folds=dict(brow=1.3), shape=dict(bags=1.0, lines=0.9, jowls=0.7, temples=0.6, thin=0.6), sun=0.6, spots=1.1, pores=1.5, dirt=1.7, lids=0.10, lime=0.28),
           saltpeter_maker, margin=7),
    # Sixty-four, upright, well fed once: heavy lids, a straight broad nose, white hair combed for the occasion.
    Person("SK_sugino_headman", dict(gender=1.0, age=0.865, muscle=0.50, weight=0.46, proportions=0.52, height=0.51), {
        **both(cheek__cheek_volume_incr=0.2, cheek__cheek_bones_incr=0.2, cheek__cheek_trans_down=0.6, eyes__eye_eyefold_down=1.0, eyes__eye_height2_decr=0.2, eyes__eye_bag_incr=0.8, eyes__eye_corner2_down=0.6, ears__ear_lobe_incr=1.0, ears__ear_scale_incr=0.5), **oddly("headman", 0.28),
        "head/head-oval": 0.35, "head/head-square": 0.45, "head/head-age-incr": 0.6, "forehead/forehead-scale-vert-incr": 0.5, "chin/chin-width-incr": 0.25, "chin/chin-height-incr": 0.15, "nose/nose-greek-incr": 0.5, "nose/nose-width2-incr": 0.6, "nose/nose-width3-incr": 0.35, "nose/nose-scale-vert-incr": 0.2,
        "mouth/mouth-scale-horiz-incr": 0.1, "mouth/mouth-upperlip-volume-decr": 0.6, "mouth/mouth-angles-down": 0.4, "neck/neck-double-incr": 0.4, "expression/units/asian/eyebrows-left-inner-up": 0.3, "expression/units/asian/eyebrows-right-inner-up": 0.3,
    }, OLD_MAN, Looks("SuginoHeadman", back=(0.0, 0.74, 0.62), tail=(0.05, 0.07), droop=0.7, mess=0.5, hair_mat="HairOld", brow_mat="BrowOld", count=0.52, thin=0.15, brow=1.3, brow_form=(0.0014, 0.0014, 0.0006), beard=(1.0, 1.0, 0.0, 0.8), beard_length=2.2, band="", tan=(0.62, 0.62, 0.61), lines=1.25, folds=dict(brow=1.5, frown=0.6), shape=dict(jowls=0.8, bags=0.8, lines=0.7), sun=0.45, spots=1.1, pores=1.0, lids=0.16, lips=0.6, dirt=0.4),
           sugino_headman, note="head of Sugino village"),
    # Thirty-five, flat face, wide apart eyes, two days of beard.
    Person("SK_sugino_villager", dict(gender=1.0, age=0.545, muscle=0.70, weight=0.38, proportions=0.48, height=0.485), {
        **both(cheek__cheek_bones_incr=0.65, cheek__cheek_volume_decr=0.3, eyes__eye_trans_out=0.55, eyes__eye_scale_incr=0.15, eyes__eye_height2_incr=0.1, eyes__eye_corner2_up=0.1, ears__ear_scale_incr=0.2), **oddly("villager", 0.4),
        "head/head-square": 0.5, "head/head-diamond": 0.35, "chin/chin-width-incr": 0.5, "chin/chin-height-decr": 0.2, "nose/nose-width2-incr": 0.6, "nose/nose-scale-depth-decr": 0.5, "nose/nose-width3-incr": 0.5, "nose/nose-greek-decr": 0.5, "mouth/mouth-lowerlip-volume-incr": 0.4, "mouth/mouth-scale-horiz-incr": 0.3,
    }, MIDDLE_MAN, Looks("SuginoVillager", back=(0.10, 0.90, 0.15), tail=(0.06, 0.11), droop=1.1, mess=2.0, count=0.58, brow=1.3, brow_form=(0.0014, 0.0004, 0.0), beard=(0.9, 0.8, 0.6, 0.6), beard_length=0.9, band="", tan=(0.47, 0.39, 0.335), lines=0.7, folds=dict(brow=1.3), shape=dict(jaw=0.5, bones=0.4), sun=0.9, spots=0.3, pores=1.1, dirt=1.3), sugino_villager),
    # A widow of fifty-five, small, dry, with a pointed chin.
    Person("SK_kneeler", dict(gender=0.0, age=0.70, muscle=0.50, weight=0.30, proportions=0.42, height=0.555), {
        **both(cheek__cheek_bones_incr=0.8, cheek__cheek_volume_decr=0.6, cheek__cheek_inner_decr=0.4, eyes__eye_bag_incr=0.7, eyes__eye_eyefold_down=0.6, eyes__eye_corner2_down=0.5, eyes__eye_trans_in=0.15, ears__ear_lobe_incr=0.4, hands__hand_fingers_diameter_incr=0.2), **oddly("kneeler", 0.32),
        "head/head-invertedtriangular": 0.7, "head/head-scale-vert-decr": 0.15, "chin/chin-width-decr": 0.7, "chin/chin-prominent-incr": 0.3, "nose/nose-point-down": 0.3, "nose/nose-width3-incr": 0.3, "nose/nose-hump-incr": 0.3,
        "mouth/mouth-scale-horiz-decr": 0.2, "mouth/mouth-upperlip-volume-decr": 0.5, "mouth/mouth-laugh-lines-in": 0.7, "mouth/mouth-angles-down": 0.5, "neck/neck-scale-horiz-decr": 0.2,
    }, MIDDLE_WOMAN, Looks("Kneeler", hair="under", hair_mat="HairPepper", below=1.560, cut=1.440, strand=0.060, count=0.26, mess=1.3, brow=0.7, brow_form=(0.0012, 0.0010, -0.0008), beard=(0, 0, 0, 0), band="", tan=(0.62, 0.53, 0.46), lines=1.0, folds=dict(brow=1.2, nose=1.1), shape=dict(hollow=0.6, bags=0.6, lines=0.5, thin=0.5), sun=0.7, spots=0.7, pores=0.6, dirt=1.1, lids=0.08), kneeler, margin=7),
    # Seventy, a big loose face that has slid down on its bones.
    Person("SK_kneeler_b", dict(gender=1.0, age=0.92, muscle=0.45, weight=0.36, proportions=0.42, height=0.455), {
        **both(cheek__cheek_volume_decr=0.3, cheek__cheek_trans_down=0.8, cheek__cheek_bones_decr=0.2, eyes__eye_bag_incr=1.0, eyes__eye_eyefold_down=0.7, eyes__eye_scale_decr=0.2, ears__ear_scale_incr=0.9, ears__ear_wing_incr=0.6), **oddly("kneeler b", 0.5),
        "head/head-triangular": 0.7, "head/head-age-incr": 0.8, "chin/chin-width-incr": 0.6, "chin/chin-prominent-decr": 0.4, "nose/nose-volume-incr": 0.7, "nose/nose-point-width-incr": 0.6, "nose/nose-scale-vert-decr": 0.1, "nose/nose-width1-incr": 0.3, "mouth/mouth-scale-horiz-incr": 0.5, "mouth/mouth-lowerlip-volume-incr": 0.2, "neck/neck-double-incr": 0.5,
    }, OLD_MAN, Looks("KneelerB", hair="under", hair_mat="HairOld", below=1.606, cut=1.450, strand=0.085, pate=True, bald=(0.245, 0.088, 0.038), brow_mat="BrowGrey", count=0.36, mess=1.6, brow=1.2, brow_form=(0.0006, 0.0016, 0.0), beard=(1.3, 1.1, 1.2, 1.1), beard_length=2.8, band="", tan=(0.54, 0.56, 0.57), lines=1.5, folds=dict(brow=1.2), shape=dict(jowls=1.2, bags=1.1, lines=0.9, sunk=0.5), sun=0.7, spots=1.3, pores=1.3, dirt=1.2, lids=0.10), kneeler_b),
    # Thirty-two, thick lips, a scar through one brow; bored.
    Person("SK_sentry", dict(gender=1.0, age=0.525, muscle=0.72, weight=0.50, proportions=0.50, height=0.505), {
        **both(cheek__cheek_volume_incr=0.3, cheek__cheek_bones_decr=0.1, eyes__eye_height2_decr=0.5, eyes__eye_eyefold_down=0.4, eyes__eye_scale_decr=0.15, ears__ear_scale_decr=0.2), **oddly("sentry", 0.4),
        "head/head-square": 0.6, "head/head-fat-incr": 0.3, "chin/chin-width-incr": 0.6, "chin/chin-prognathism-incr": 0.35, "nose/nose-width2-incr": 0.4, "nose/nose-width3-incr": 0.6, "nose/nose-curve-concave": 0.4, "mouth/mouth-upperlip-volume-incr": 0.6, "mouth/mouth-lowerlip-volume-incr": 0.6, "mouth/mouth-angles-down": 0.35, "neck/neck-scale-horiz-incr": 0.5,
    }, MIDDLE_MAN, Looks("Sentry", hair="under", below=1.580, cut=1.470, strand=0.030, count=0.26, brow=1.2, beard=(0.7, 1.0, 0.3, 0.4), beard_length=1.2, band="", tan=(0.54, 0.45, 0.39), lines=0.6, shape=dict(jaw=0.6, jowls=0.3), sun=0.7, spots=0.2, pores=1.1, dirt=1.1, lids=0.12, scar=((-0.040, 0.034), (-0.036, 0.018), (-0.034, 0.012))), sentry),
    # Twenty, too long in the face for his body, cold.
    Person("SK_sentry_b", dict(gender=1.0, age=0.448, muscle=0.58, weight=0.30, proportions=0.56, height=0.485), {
        **both(cheek__cheek_volume_decr=0.4, cheek__cheek_bones_incr=0.2, eyes__eye_scale_incr=0.2, eyes__eye_corner2_down=0.2, eyes__eye_trans_in=0.1, ears__ear_wing_incr=0.7), **oddly("sentry b", 0.4),
        "head/head-rectangular": 0.6, "head/head-scale-vert-incr": 0.35, "chin/chin-height-incr": 0.6, "chin/chin-width-decr": 0.2, "nose/nose-scale-vert-incr": 0.2, "nose/nose-width3-incr": 0.35, "nose/nose-point-up": 0.3, "nose/nose-hump-incr": 0.4, "mouth/mouth-scale-horiz-decr": 0.1, "mouth/mouth-upperlip-volume-incr": 0.3,
    }, YOUNG_MAN, Looks("SentryB", hair="under", below=1.575, cut=1.460, strand=0.040, count=0.25, mess=1.4, brow=1.0, brow_form=(0.0010, 0.0, 0.0014), beard=(0.25, 0.4, 0.0, 0.2), band="", tan=(0.61, 0.52, 0.46), lines=0.4, shape=dict(temples=0.3, hollow=0.4), sun=0.7, pores=0.9, dirt=1.2), sentry_b),
    # Thirty-eight, a carter with a broken nose; lime on his hands because they made him carry it.
    Person("SK_captive", dict(gender=1.0, age=0.565, muscle=0.66, weight=0.16, proportions=0.50, height=0.495), {
        **both(cheek__cheek_volume_decr=0.8, cheek__cheek_inner_decr=0.7, cheek__cheek_bones_incr=0.6, eyes__eye_bag_incr=0.9, eyes__eye_push1_in=0.5, eyes__eye_height2_decr=0.15, ears__ear_scale_incr=0.3), **oddly("captive", 0.5),
        "head/head-diamond": 0.5, "head/head-fat-decr": 0.7, "chin/chin-width-incr": 0.2, "chin/chin-bones-incr": 0.5, "nose/nose-width1-incr": 0.4, "nose/nose-width2-incr": 0.4, "nose/nose-hump-incr": 0.5, "mouth/mouth-angles-down": 0.5, "mouth/mouth-upperlip-volume-decr": 0.3,
    }, MIDDLE_MAN, Looks("Captive", back=(-0.12, 0.93, -0.10), tail=(0.12, 0.20), droop=1.8, mess=2.4, count=0.56, brow=1.2, beard=(1.2, 0.55, 1.0, 0.9), beard_length=2.4, band="", tan=(0.49, 0.41, 0.36), lines=0.9, folds=dict(bags=1.5, cheek=1.5), shape=dict(hollow=1.0, temples=0.8, crooked=1.3, bags=0.4), sun=0.6, spots=0.3, pores=1.1, dirt=1.8, lime=0.30,
                         ropes=(("elbow", "hand", 0.88), ("elbow", "hand", 0.95))), captive, margin=9),
    # Twenty-eight, a shopkeeper's soft face, three weeks later.
    Person("SK_captive_b", dict(gender=1.0, age=0.495, muscle=0.44, weight=0.34, proportions=0.52, height=0.475), {
        **both(cheek__cheek_volume_incr=0.15, cheek__cheek_inner_decr=0.4, eyes__eye_scale_incr=0.15, eyes__eye_bag_incr=0.7, eyes__eye_corner2_down=0.5, ears__ear_lobe_incr=0.5), **oddly("captive b", 0.35),
        "head/head-oval": 0.7, "head/head-round": 0.2, "chin/chin-width-decr": 0.35, "chin/chin-prominent-decr": 0.35, "nose/nose-width1-decr": 0.3, "nose/nose-scale-vert-incr": 0.15, "nose/nose-point-width-incr": 0.3, "mouth/mouth-scale-horiz-decr": 0.25, "mouth/mouth-lowerlip-volume-incr": 0.35, "expression/units/asian/eyebrows-left-inner-up": 0.5, "expression/units/asian/eyebrows-right-inner-up": 0.55,
    }, YOUNG_MAN, Looks("CaptiveB", back=(0.10, 0.88, 0.05), tail=(0.06, 0.13), droop=1.4, mess=2.0, count=0.56, brow=0.8, brow_form=(0.0016, 0.0016, 0.0004), beard=(0.8, 0.6, 0.5, 0.6), beard_length=1.4, band="", tan=(0.59, 0.505, 0.445), lines=0.5, folds=dict(bags=1.4, brow=1.4), shape=dict(hollow=0.4, bags=0.5), sun=0.6, pores=0.8, dirt=1.7, lime=0.22,
                         ropes=(("elbow", "hand", 0.88), ("elbow", "hand", 0.95))), captive_b, margin=9),
]
PEOPLE = [dataclasses.replace(p, cuff=2) for p in PEOPLE]        # they squat, bow and are dragged about more than the people of chapter 1
