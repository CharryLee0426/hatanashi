"""Who appears in chapter 3, in the same form as character_cast.py.

In the castle town nobody hides behind armour, so the outline comes from the clothes: the duelist is a bare head with a bush of hair over a
wide skirt, the ambusher a kerchief over a bell of straw, the officer of the jail a broad back with balloon trousers and a fork longer than
himself. The twins are one body in one set of clothes. What tells them apart also works as a black shape: Saku wears her hair up like a
horse's tail and her black sash knotted behind, Nozomi wears hers down to the belt and lets the ends of the white sash hang at her side.
The edges of the sleeves of the twins and of the duelists are a material of their own that the game can light up: his blow is next.
"""
import dataclasses
import functools
import math

import numpy as np

import assets_camp
import character_cast as earlier
import character_cast_ch2 as before
import character_gear as gear
import character_kosode
import character_town as town
import character_wear as wear
from character_cast import MIDDLE_MAN, OLD_MAN, YOUNG_MAN, YOUNG_WOMAN, Person, both, oddly
from character_head import Looks

Cut = functools.partial(character_kosode.Cut, bag=(0.05, 0.08))


# Enemies ---------------------------------------------------------------------------------------------------------------------------
def duelist(d):
    """No lord since the spring: a good black robe washed grey, wide trousers grey from the road, and nothing sold yet but the armour."""
    a = d.outfit
    d.bare_legs()
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.326, length=0.560, cuff=0.545, sleeve=0.31, wrist=0.250, v_depth=0.255, mat="ClothSoot", band="ClothBlack", shirt="HempPale", fine=False, worn=1.5, fray=90, edge="SleeveDark", smooth=(0.965, 1.235),
                 patches=(([(-.20, -.10), (-.09, -.105), (-.095, -.22), (-.195, -.215)], "ClothSlate", 0.55),)))
    town.closed_sides(a, "ClothSoot", low=0.980)
    skirt = wear.hakama(a, d.surface, d.J, d.V, "ClothAsh", hem=0.125, tone=0.35, fork=0.40)
    town.tucked(a)
    town.frayed(a, skirt, "ClothAsh")
    wear.belt(a, d.cloth, 0.975, "ClothUmber", 0.052, turns=0, bow=False, tone=0.40, bulk=0.030, widest=0.186)
    town.sash_end(a, d.tree(), 0.030, 0.985, 0.30, 0.040, "ClothAsh", "cord a", behind=False, drift=0.02, tone=0.35)
    town.sash_end(a, d.tree(), -0.012, 0.985, 0.24, 0.040, "ClothAsh", "cord b", behind=False, drift=-0.03, tone=0.45)
    town.knot(a, (0.008, -0.186, 0.982), "ClothAsh", 0.62, way=(0, -1.0, 0), tone=0.4)
    wear.short_sword(a, tails=False)
    town.scabbards(a, "duelist")


def ambusher(d):
    """This morning he sold you a radish. Kerchief, straw skirt, bare knees, and earth on everything below them."""
    a = d.outfit
    d.trousers(mat="HempDyed", loose=0.006, low=0.47, tone=0.35)
    wear.shin_wraps(a, d.surface, d.J, "ClothBrown", 26, 17, start=0.10)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0140, half=0.318, length=0.62, cuff=0.455, sleeve=0.26, wrist=0.195, v_depth=0.25, mat="LinenIndigo", band="HempBlack", shirt="", fine=False, worn=1.7, fray=130, gather=0.10,
                 patches=(([(.08, -.09), (.19, -.095), (.185, -.21), (.085, -.205)], "HempDyed", 0.6), ([(-.18, .26), (-.09, .255), (-.095, .36), (-.175, .365)], "ClothBrown", 0.5))))
    tree = d.tree()
    town.straw_skirt(a, tree)
    town.radishes(a)
    town.cheek_cloth(d.gear, d.head, "ClothBrown")


def grappler(d):
    """The jail sends him when somebody is wanted alive. A coat the colour of its walls, sleeves tied back, iron on the forearms."""
    a = d.outfit
    d.trousers(mat="ClothBlack", loose=0.064, low=0.365, tone=0.55, voxel=0.0195, top=0.90)
    wear.shin_wraps(a, d.surface, d.J, "HempBlack", 26, 17, start=0.09)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0145, half=0.330, length=0.74, cuff=0.470, sleeve=0.27, wrist=0.215, v_depth=0.215, mat="ClothRust", band="ClothBlack", shirt="HempPale", fine=False, worn=0.7, gather=0.085), guards=dict(l=-0.055, r=-0.055))
    town.closed_sides(a, "ClothRust")
    wear.arm_guards(a, d.surface, d.J, "HempBlack", "LacquerBlack", hand=True, splints=4, upper=0.085, chipped=0.8)
    wear.belt(a, d.cloth, 0.955, "ClothBlack", 0.088, turns=0, bow=False, tone=0.5, bulk=0.006, squats=True, folds=0.0022)
    town.tasuki(a, "HempPale", 0.030)
    town.knot(a, town.on_back(d.tree(), 0.0, 1.245), "HempPale", 0.72, tone=0.5)
    with d.gear.rigid(head=1.0):
        town.forehead_plate(d.gear, d.head)


# The twins ---------------------------------------------------------------------------------------------------------------------------
def twin(d, mat, edge, high):
    """The clothes of both. `mat` is the sash; `high`: how the sash is tied."""
    a = d.outfit
    d.bare_legs()
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0140, half=0.318, length=0.545, cuff=0.590, sleeve=0.33, wrist=0.275, v_depth=0.200, mat="ClothMist", band="ClothMist", shirt="HempPale", fine=False, worn=0.35, edge=edge, edge_width=0.036))
    town.closed_sides(a, "ClothMist", low=0.980)
    wear.hakama(a, d.surface, d.J, d.V, "ClothSlate", hem=0.100, tone=0.55, pleats=6, fork=0.42)
    town.tucked(a)
    ring, out = wear.belt(a, d.cloth, 0.985, mat, 0.094, turns=0, bow=False, tone=0.45, bulk=0.028, folds=0.0026)
    tree = d.tree()
    if high:                                # knotted behind, two ends down the middle of her back
        town.sash_end(a, tree, 0.028, 0.985, 0.56, 0.060, mat, "end a", drift=0.075)
        town.sash_end(a, tree, -0.030, 0.985, 0.47, 0.060, mat, "end b", drift=-0.070)
        town.knot(a, town.on_back(d.tree(), 0.0, 0.990), mat, 1.15)
    else:                                   # knotted on the left hip; one end falls in front of the thigh and one behind it
        town.sash_end(a, tree, 0.122, 0.985, 0.50, 0.088, mat, "end front", behind=False, drift=0.030, lift=0.019, name="朔", hips=0.0)
        town.sash_end(a, tree, 0.126, 0.985, 0.54, 0.088, mat, "end back", drift=0.045, lift=0.019, hips=0.55)
        town.knot(a, ring[1] + out[1] * 0.017, mat, 1.25, way=(1.0, 0, 0))        # from outside one would meet the sleeve first
    town.scabbards(a, "twin", right=not high)       # all of Nozomi's movements are her sister's in the mirror (ARCHITECTURE.md 12.1)


def saku(d):
    """The one whom no book knows. Black sash, hair tied up."""
    twin(d, "ClothBlack", "SleeveDark", True)


def nozomi(d):
    """The one who is written down. White sash with her sister's name on it, hair tied low."""
    twin(d, "ClothPale", "SleevePale", False)


# Sakichi, who has been given a family name and a sword -------------------------------------------------------------------------------------
def samurai(d):
    """The clothes of a retainer of a small house: good cloth, stiff shoulders. Below the knee he is still the farmer: his own wraps, his own
    sandals. He has mended all of it himself, the way he sews sacks, and the sickle is in the sash at his back."""
    a = d.outfit
    d.bare_legs()
    wear.shin_wraps(a, d.surface, d.J)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(parted=True, length=0.560, half=0.322, cuff=0.555, sleeve=0.300, wrist=0.215, v_depth=0.225, mat="LinenIndigo", band="ClothSlate", worn=0.55, fray=120, under=0.975, patches=(
        ([(.415, -.020), (.500, -.012), (.492, -.110), (.422, -.102)], "HempDyed", 0.60),
        ([(-.505, -.070), (-.428, -.062), (-.434, -.150), (-.498, -.156)], "HempDyed", 0.45))))
    a.skin = d.surface                      # so that the robe gives way below what comes over it, although it is sewn finer than those of others
    wear.hakama(a, d.surface, d.J, d.V, "ClothGrey", hem=0.150, tone=0.50, fork=0.42)
    town.tucked(a)
    first = len(a.V)
    wear.stiff_vest(a, d.tree(), "ClothUmber", wing=0.180, tone=0.50, sewn=True)
    wear.under_vest(a, first)
    wear.give_way(a, first, d.surface)
    tree = d.tree()
    town.patched(a, tree, [(0.040, 1.300), (0.122, 1.288), (0.114, 1.196), (0.050, 1.206)], "LinenIndigo", "blade")
    town.mended(a, tree, [(-0.128, 1.316), (-0.098, 1.262), (-0.104, 1.200), (-0.074, 1.150)], "back", "ClothUmber")
    wear.belt(a, d.cloth, 0.975, "ClothSoot", 0.070, turns=1, bow=False, tone=0.45, bulk=0.030, folds=0.0022, widest=0.186)
    town.sickle_behind(a, d.tree())


# The town ------------------------------------------------------------------------------------------------------------------------------------
def alin_ledger(d):
    """Three days in the ledger house: her own clothes, the sleeves tied back so that they stay out of the ink, and bare feet on the mats.
    She has mended the shoulder by lamplight, neatly, as she does everything."""
    a = d.outfit
    d.bare_legs()
    d.kosode(Cut(step=0.0145, half=0.310, length=1.09, cuff=0.555, sleeve=0.31, wrist=0.24, v_depth=0.21, mat="LinenIndigo", band="ClothFadedRed", shirt="HempPale", fine=False, worn=0.85, thread="HempPale",
                 patches=(([(.17, .55), (.27, .55), (.265, .66), (.175, .66)], "ClothOchre", 0.6), ([(-.205, -.150), (-.120, -.150), (-.120, -.235), (-.205, -.235)], "ClothFadedRed", 0.5))))
    town.closed_sides(a, "LinenIndigo")
    wear.belt(a, d.cloth, 0.965, "ClothFadedRed", 0.080, turns=0)
    wear.apron(a, d.tree(), 0.950, 0.49, 0.142, "HempPale", key="alin", close=0.45, even=14, lies=True)
    town.paste(a, d.tree(), [(0.060, 0.800, 0.062, 62), (0.073, 0.792, 0.054, 68), (0.047, 0.784, 0.046, 58), (0.085, 0.780, 0.030, 74), (-0.052, 0.742, 0.040, 20)], "ClothBlack", "ink", lies=True)
    town.tasuki(a, "HempPale", 0.022, low=1.075)


def genkei(d):
    """The lord of the land. He has worn white under his coat since the night at the river, as one does for the dead, and no crest on it.
    White and nothing else: bleached linen, bluer than any skin, or in the light of the fires his sleeves are bare arms. The grey robe below it shows at
    the neck, the sleeves hang down from his wrists as bags, and their mouths are only as wide as his hands need."""
    a = d.outfit
    d.bare_legs()
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0138, half=0.326, length=0.570, cuff=0.628, sleeve=0.290, wrist=0.250, mouth=0.185, v_depth=0.185, mat="HempBleached", band="HempBleached", shirt="ClothMist", fine=False, worn=0.25, bag=(0.03, 0.08),
                 folds=0.0100, turned=0.036, down=(0.12, 0.73, -0.67)))
    town.closed_sides(a, "HempBleached", low=0.980)
    first = len(a.V)
    wear.hakama(a, d.surface, d.J, d.V, "ClothAsh", hem=0.085, tone=0.42, pleats=6, fork=0.42)
    town.tucked(a)
    wear.belt(a, d.cloth, 0.980, "ClothBlack", 0.058, turns=0, bow=False, tone=0.40, bulk=0.028, widest=0.186)
    coat = len(a.V)
    town.sleeveless_coat(a, d.tree(), gear.worn_since(a, first), "ClothBlack", "ClothAsh")
    wear.give_way(a, coat, d.surface, least=0.0075)
    earlier.beads(a, d.J)


def gate_clerk(d):
    """Keeps the list at the gate. Everything on him is a size too large, and the brush behind his ear is the only thing he is sure of."""
    a = d.outfit
    d.bare_legs()
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.334, length=0.550, cuff=0.605, sleeve=0.340, wrist=0.200, v_depth=0.200, mat="ClothMoss", band="ClothUmber", shirt="HempPale", fine=False, worn=0.75,
                 patches=(([(.46, -.02), (.55, -.015), (.545, -.105), (.465, -.10)], "ClothLeaf", 0.5),)))
    town.closed_sides(a, "ClothMoss", low=0.980)
    wear.hakama(a, d.surface, d.J, d.V, "ClothUmber", hem=0.115, tone=0.45, pleats=5, fork=0.42)
    town.tucked(a)
    first = len(a.V)
    wear.stiff_vest(a, d.tree(), "ClothGrey", wing=0.235, tone=0.42, neck=1.415, sewn=True, cut=0.158)
    wear.under_vest(a, first)
    wear.give_way(a, first, d.surface)
    wear.belt(a, d.cloth, 0.975, "ClothUmber", 0.046, turns=0, bow=False, tone=0.35, bulk=0.034, widest=0.190)
    wear.writing_case(a, "Brass")
    with d.gear.rigid(head=1.0):
        town.ear_brush(d.gear)


def town_child(d):
    """Six. A coat that will fit him in two years, one sandal; the other one lies in the road."""
    a = d.outfit
    d.bare_legs()
    wear.sandal(a, d.surface, d.V, d.J, "l", 1)
    d.kosode(Cut(step=0.0150, half=0.304, length=0.90, cuff=0.510, sleeve=0.32, wrist=0.25, v_depth=0.235, mat="ClothMustard", band="ClothBrown", shirt="", fine=False, worn=1.35, fray=60,
                 patches=(([(-.21, -.34), (-.10, -.335), (-.105, -.45), (-.205, -.455)], "LinenIndigo", 0.6), ([(.11, .48), (.21, .475), (.205, .57), (.115, .575)], "ClothBrown", 0.5))))
    town.closed_sides(a, "ClothMustard")
    wear.belt(a, d.cloth, 0.965, "LinenIndigo", 0.060, turns=0, squats=True)


def lantern_seller(d):
    """Makes paper lanterns and paints them. The arms of a man who has ploughed, and paste on everything."""
    a = d.outfit
    d.trousers(mat="ClothSlate", loose=0.018, low=0.40, tone=0.45)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0140, half=0.324, length=0.76, cuff=0.435, sleeve=0.27, wrist=0.215, v_depth=0.250, mat="ClothUmber", band="LinenIndigo", shirt="", fine=False, worn=1.15, fray=50, gather=0.08,
                 patches=(([(-.22, -.08), (-.11, -.085), (-.115, -.20), (-.215, -.195)], "LinenIndigo", 0.55), ([(.09, .40), (.20, .395), (.195, .50), (.095, .505)], "ClothOchre", 0.45))))
    town.closed_sides(a, "ClothUmber")
    wear.belt(a, d.cloth, 0.945, "LinenIndigo", 0.055, turns=0, squats=True, snug=True)
    wear.apron(a, d.tree(), 0.940, 0.25, 0.155, "HempDyed", key="lantern", close=0.45, even=14, lap=0.62)
    town.paste(a, d.tree(), [(0.070, 0.812, 0.085, 74), (0.083, 0.800, 0.066, 79), (0.057, 0.796, 0.060, 70), (0.095, 0.786, 0.040, 84), (-0.066, 0.770, 0.075, 35), (-0.058, 0.752, 0.050, 40), (-0.040, 0.720, 0.030, 110)], "HempPale", lap=(0.940, 0.25, 0.155, 0.62))
    wear.towel(a, d.tree(), "HempPale")


def kneeler_town(d):
    """Porter of a shop, with the name of nobody on his back."""
    a = d.outfit
    d.trousers(mat="HempDyed", loose=0.010, low=0.41, tone=0.35)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.326, length=0.80, cuff=0.560, sleeve=0.31, wrist=0.24, v_depth=0.22, mat="ClothSlate", band="ClothBlack", shirt="HempPale", fine=False, worn=0.8,
                 patches=(([(-.10, -.10), (.10, -.10), (.10, -.28), (-.10, -.28)], "ClothAsh", 0.4),)))
    town.closed_sides(a, "ClothSlate")
    wear.belt(a, d.cloth, 0.945, "ClothOchre", 0.055, turns=0, bow=False, tone=0.4, bulk=0.002, squats=True, snug=True)


def kneeler_town_b(d):
    """A woman of the town in her second-best robe, the sash knotted behind."""
    a = d.outfit
    d.trousers(mat="ClothBrown", loose=0.012, low=0.44, tone=0.4)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.322, length=0.90, cuff=0.575, sleeve=0.34, wrist=0.27, v_depth=0.205, mat="ClothPlum", band="ClothBlack", shirt="HempPale", fine=False, worn=0.6))
    town.closed_sides(a, "ClothPlum")
    wear.belt(a, d.cloth, 0.970, "ClothMustard", 0.085, turns=0, bow=False, tone=0.45, bulk=0.004, squats=True, snug=True, folds=0.0018)
    first = len(a.V)
    at = town.on_back(d.tree(), 0.0, 0.975)
    town.knot(a, at, "ClothMustard", 0.95, tone=0.45)
    a.held_by = dict(pelvis=1.0)
    a.hold.update({k: np.ones(len(a.V[k])) for k in range(first, len(a.V))})


def kneeler_town_c(d):
    """Old, thin, and dressed for the winter in October."""
    a = d.outfit
    d.trousers(mat="ClothGrey", loose=0.014, low=0.41, tone=0.4)
    wear.shin_wraps(a, d.surface, d.J, "Hemp", 22, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.334, length=0.88, cuff=0.585, sleeve=0.33, wrist=0.255, v_depth=0.23, mat="ClothAsh", band="ClothSlate", shirt="Hemp", fine=False, worn=1.2, fray=60,
                 patches=(([(.10, -.12), (.21, -.12), (.205, -.24), (.105, -.24)], "ClothBrown", 0.5), ([(-.22, -.30), (-.12, -.30), (-.125, -.41), (-.215, -.41)], "ClothSlate", 0.5))))
    town.closed_sides(a, "ClothAsh")
    wear.belt(a, d.cloth, 0.945, "ClothSlate", 0.050, turns=1, bulk=0.002, squats=True, snug=True)


# The mound ----------------------------------------------------------------------------------------------------------------------------------
# They came back first, ten years ago, and nobody has given them anything since. The same three outlines as everywhere else, worn down.
def swarmer_old(d):
    a = d.outfit
    d.trousers(mat="Hemp", low=0.43, tone=0.55)
    wear.shin_wraps(a, d.surface, d.J, "ClothBrown", 26, 17, sides="l")
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(0.985, 0.97)
    d.kosode(Cut(step=0.0145, length=0.72, cuff=0.500, mat="ClothAsh", band="Hemp", shirt="", fine=False, worn=2.0, fray=260,
                 patches=(([(.42, .06), (.49, .055), (.485, -.03), (.425, -.025)], "ClothBrown", 0.5), ([(-.30, -.03), (-.21, -.04), (-.205, .06), (-.295, .07)], "HempDyed", 0.5))), shell, bound=True)
    wear.cuirass(a, shell, "LacquerHat", rows=5, cols=36, chipped=1.75)
    wear.skirt_plates(a, shell, "LacquerHat", "Rope", panels=5, rows=2, length=0.130, flare=0.050, chipped=1.75)
    wear.belt(a, d.cloth, 0.985, "Hemp", 0.038, turns=2, bulk=0.022)
    earlier.wide_hat(d.gear, bites=((-0.9, 0.42, 0.36), (2.3, 0.26, 0.20), (0.7, 0.16, 0.12)), worn=1.6, mat="LacquerHat")
    wear.chin_cord(d.gear, d.head, "Hemp")


def wall_old(d):
    a = d.outfit
    d.trousers(mat="Hemp", loose=0.012, low=0.42, tone=0.6)
    wear.sandals(a, d.surface, d.V, d.J)
    wear.shin_wraps(a, d.surface, d.J, "ClothBrown", 14, 13)
    shell = wear.Shell(1.035, 1.03)
    d.kosode(Cut(step=0.0145, length=0.70, cuff=0.505, sleeve=0.24, wrist=0.16, mat="ClothGrey", band="Hemp", shirt="", fine=False, worn=2.0, fray=240), shell, bound=True)
    wear.cuirass(a, shell, "LacquerHat", rows=6, cols=36, chipped=1.7)
    wear.skirt_plates(a, shell, "LacquerHat", "Rope", panels=6, rows=4, length=0.270, flare=0.080, dense=False, chipped=1.7)
    wear.shoulder_plates(a, d.J, "LacquerHat", "Rope", width=0.24, height=0.21, rows=5, curve=0.75, chipped=1.7, tied=d.tree())
    wear.belt(a, d.cloth, 0.985, "Hemp", 0.040, turns=2, bulk=0.026)
    peach = lambda f: (np.sin(f * math.pi / 2) ** 1.25, 1 - f ** 1.55)
    with d.gear.rigid(head=1.0):
        wear.bowl(d.gear, "LacquerHat", H=0.205, plates=2, ridge=0.006, profile=peach, chipped=1.7)
        wear.visor(d.gear, "LacquerHat", reach=0.030, chipped=1.7)
        wear.neck_guard(d.gear, "LacquerHat", "Rope", rows=2, drop=0.070, flare=0.050, inner="Hemp", chipped=1.7)
        wear.chin_cord(d.gear, d.head, "Hemp")


def archer_old(d):
    a = d.outfit
    d.trousers(mat="ClothBrown", loose=0.026, low=0.44, tone=0.6)
    wear.shin_wraps(a, d.surface, d.J, "Hemp", 24, 15, sides="r")
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0140, length=0.66, cuff=0.520, sleeve=0.29, wrist=0.20, mat="Hemp", band="ClothGrey", shirt="", fine=False, worn=2.0, fray=260,
                 patches=(([(.10, .33), (.19, .325), (.185, .42), (.105, .415)], "ClothBrown", 0.5), ([(-.20, -.12), (-.10, -.12), (-.105, -.23), (-.195, -.23)], "ClothAsh", 0.5))))
    wear.belt(a, d.cloth, 0.950, "Hemp", 0.060, turns=2, bow=False)
    with a.rigid(pelvis=0.8, thigh_r=0.2):
        wear.borrow(a, assets_camp.quiver, np.array([-0.175, 0.120, 0.930]), wear.turned(("z", -32), ("x", -24), ("y", -13)), scale=(0.62, 1.0, 1.0))
    with d.gear.rigid(head=1.0):
        wear.soft_cap(d.gear, "ClothAsh", "Hemp")
        wear.chin_cord(d.gear, d.head, "Hemp")


# Twenty, a face like a drawn blade: long, still, with heavy straight brows. Both have it; only the mole under the eye would differ, and
# nobody has ever looked that closely.
TWIN = dict(gender=0.0, age=0.445, muscle=0.62, weight=0.28, proportions=0.64, height=0.640)
TWIN_FACE = {
    **both(cheek__cheek_bones_incr=0.45, cheek__cheek_volume_decr=0.30, cheek__cheek_inner_decr=0.25, eyes__eye_height2_decr=0.30, eyes__eye_corner2_up=0.45, eyes__eye_scale_incr=0.05, eyes__eye_eyefold_down=0.25, ears__ear_wing_decr=0.4, hands__hand_fingers_length_incr=0.3), **oddly("twin", 0.14),
    "head/head-oval": 0.65, "head/head-scale-vert-incr": 0.20, "head/head-fat-decr": 0.35, "chin/chin-width-decr": 0.40, "chin/chin-prominent-incr": 0.15, "nose/nose-width1-decr": 0.35, "nose/nose-width3-decr": 0.25, "nose/nose-scale-vert-incr": 0.20, "nose/nose-greek-incr": 0.25,
    "mouth/mouth-scale-horiz-decr": 0.15, "mouth/mouth-lowerlip-volume-decr": 0.15, "mouth/mouth-angles-down": 0.10, "neck/neck-scale-vert-incr": 0.25, "neck/neck-scale-horiz-decr": 0.15,
}
TWIN_LOOKS = Looks("Twin", nape=1.494, mess=0.45, count=0.66, brow=1.05, brow_form=(0.0, -0.0028, 0.0004), beard=(0, 0, 0, 0), band="", tan=(0.72, 0.63, 0.57), lines=0.18, folds=dict(frown=0.8), shape=dict(temples=0.2, hollow=0.25), sun=0.20, spots=0.12, pores=0.4, lips=0.8, lids=0.10, dirt=0.20)

def known(name):
    """Somebody from the earlier chapters, to dress anew."""
    return next(p for p in earlier.PEOPLE + before.PEOPLE if p.name == name)


PEOPLE = [
    # Thirty-six, once good-looking: hollow, a long straight nose, a week without a razor and half a year without a lord.
    Person("SK_duelist", dict(gender=1.0, age=0.555, muscle=0.66, weight=0.22, proportions=0.62, height=0.520), {
        **both(cheek__cheek_bones_incr=0.60, cheek__cheek_volume_decr=0.70, cheek__cheek_inner_decr=0.55, eyes__eye_height2_decr=0.35, eyes__eye_bag_incr=0.55, eyes__eye_corner2_up=0.15, eyes__eye_push1_in=0.35, ears__ear_wing_decr=0.3, hands__hand_fingers_length_incr=0.25), **oddly("duelist", 0.35),
        "head/head-rectangular": 0.55, "head/head-scale-vert-incr": 0.20, "head/head-fat-decr": 0.60, "chin/chin-width-incr": 0.15, "chin/chin-prominent-incr": 0.45, "chin/chin-bones-incr": 0.45, "nose/nose-scale-vert-incr": 0.40, "nose/nose-width1-decr": 0.25, "nose/nose-hump-incr": 0.35, "nose/nose-width3-incr": 0.15,
        "mouth/mouth-scale-horiz-incr": 0.20, "mouth/mouth-upperlip-volume-decr": 0.40, "mouth/mouth-angles-down": 0.35, "mouth/mouth-laugh-lines-in": 0.45, "neck/neck-scale-vert-incr": 0.20,
    }, MIDDLE_MAN, Looks("Duelist", back=(0.0, 0.52, 0.85), tail=(0.09, 0.165), droop=0.75, mess=2.3, count=0.74, brow=1.25, brow_form=(-0.0006, -0.0012, 0.0004), beard=(1.15, 1.0, 0.75, 0.9), beard_length=1.6, band="", tan=(0.60, 0.515, 0.45), lines=0.75, folds=dict(frown=1.4, nose=1.1, bags=1.2), shape=dict(hollow=0.9, temples=0.7, brow=0.5, thin=0.3), sun=0.55, spots=0.25, pores=1.0, lids=0.10, dirt=0.9),
           duelist, margin=7, note="ronin who wants a post"),
    # Twenty-nine and small: everything in this face points forwards, and he smiles with one corner.
    Person("SK_ambusher", dict(gender=1.0, age=0.505, muscle=0.70, weight=0.18, proportions=0.52, height=0.430), {
        **both(cheek__cheek_bones_incr=0.75, cheek__cheek_volume_decr=0.65, eyes__eye_scale_decr=0.25, eyes__eye_corner2_up=0.55, eyes__eye_trans_in=0.35, eyes__eye_height2_decr=0.30, ears__ear_wing_incr=0.4, hands__hand_scale_incr=0.2, hands__hand_fingers_diameter_incr=0.2), **oddly("ambusher", 0.55),
        "head/head-invertedtriangular": 0.70, "head/head-fat-decr": 0.60, "chin/chin-width-decr": 0.45, "chin/chin-prognathism-incr": 0.25, "nose/nose-scale-depth-incr": 0.45, "nose/nose-point-down": 0.35, "nose/nose-width2-incr": 0.25, "nose/nose-width3-incr": 0.30,
        "mouth/mouth-scale-horiz-incr": 0.35, "mouth/mouth-upperlip-volume-decr": 0.55, "mouth/mouth-angles-up": 0.25,
    }, YOUNG_MAN, Looks("Ambusher", hair="none", brow=0.95, brow_form=(0.0006, -0.0010, 0.0022), beard=(0.55, 0.45, 0.10, 0.5), beard_length=1.0, band="", tan=(0.47, 0.385, 0.325), lines=0.55, folds=dict(crow=1.6, corner=1.3), shape=dict(bones=0.7, hollow=0.8, crooked=0.8, thin=0.5), sun=0.95, spots=0.35, pores=1.1, lids=0.12, dirt=1.9),
           ambusher, margin=7, note="sells radishes by day"),
    # Forty-four, a neck like a post: a wrestler once, and he still puts people down gently, because they are paid for by the head.
    Person("SK_grappler", dict(gender=1.0, age=0.635, muscle=0.92, weight=0.74, proportions=0.44, height=0.570), {
        **both(cheek__cheek_volume_incr=0.55, cheek__cheek_bones_incr=0.35, cheek__cheek_trans_down=0.3, eyes__eye_scale_decr=0.35, eyes__eye_bag_incr=0.6, eyes__eye_eyefold_down=0.45, eyes__eye_trans_out=0.15, ears__ear_scale_decr=0.2, ears__ear_wing_decr=0.5, hands__hand_scale_incr=0.55, hands__hand_fingers_diameter_incr=0.6), **oddly("grappler", 0.4),
        "head/head-square": 0.75, "head/head-fat-incr": 0.45, "head/head-scale-horiz-incr": 0.35, "chin/chin-width-incr": 0.8, "chin/chin-jaw-drop-incr": 0.25, "neck/neck-double-incr": 0.65, "neck/neck-scale-horiz-incr": 1.0, "nose/nose-compression-compress": 0.35, "nose/nose-width3-incr": 0.6, "nose/nose-volume-incr": 0.35, "nose/nose-scale-vert-decr": 0.25,
        "mouth/mouth-scale-horiz-incr": 0.25, "mouth/mouth-lowerlip-volume-incr": 0.35, "mouth/mouth-angles-down": 0.45, "stomach/stomach-tone-decr": 0.4,
    }, MIDDLE_MAN, Looks("Grappler", back=(0.0, 0.42, 0.91), tail=(0.055, 0.075), droop=0.2, pate=True, mess=0.4, count=0.60, brow=1.35, brow_form=(-0.0012, -0.0006, -0.0010), beard=(0.55, 0.35, 0.9, 0.3), beard_length=0.9, band="LinenIndigo", tan=(0.56, 0.47, 0.41), lines=0.95, folds=dict(frown=1.5, cheek=0.6), shape=dict(jowls=0.8, brow=0.8, jaw=0.5, crooked=0.6), sun=0.6, spots=0.3, pores=1.4, lids=0.12, dirt=0.6),
           grappler, margin=7, note="officer of the castle jail"),
    Person("SK_saku", TWIN, TWIN_FACE, YOUNG_WOMAN, dataclasses.replace(TWIN_LOOKS, back=(0.0, 0.50, 0.87), tail=(0.26, 0.40), droop=1.35), saku, margin=6, note="boss of chapter 3, the twin whom no book knows"),
    Person("SK_nozomi", TWIN, TWIN_FACE, YOUNG_WOMAN, dataclasses.replace(TWIN_LOOKS, back=(0.0, 0.96, -0.26), tail=(0.40, 0.52), droop=2.3, tie=52), nozomi, margin=6, note="boss of chapter 3, the twin who is written down", borrowed=True),
    # The same man as in the first two chapters, so the first entry of character_cast.py bakes his skin and only the clothes are new.
    dataclasses.replace(known("SK_Sakichi_A"), name="SK_Sakichi_B", dress=samurai, note="player as a samurai of a small house", borrowed=True, cuff=2, collar=0.120),
    dataclasses.replace(known("SK_alin"), name="SK_alin_ledger", dress=alin_ledger, note="after three days in the ledger house",
                        looks=dataclasses.replace(known("SK_alin").looks, tag="AlinInk", back=(0.0, 0.96, -0.26), tail=(0.24, 0.345), droop=2.3, tie=52, mess=1.25, count=0.66, lines=0.12, folds=dict(bags=2.2), shape=dict(cheeks=0.20, bags=0.35), lids=0.13, dirt=0.55, ink=1.0)),
    # Fifty-eight. A face one would tell everything to: long, quiet, the eyes always a little sad, the mouth always about to agree.
    Person("SK_genkei", dict(gender=1.0, age=0.775, muscle=0.62, weight=0.36, proportions=0.66, height=0.600), {
        **both(cheek__cheek_bones_incr=0.45, cheek__cheek_volume_decr=0.35, cheek__cheek_inner_decr=0.45, eyes__eye_height2_decr=0.15, eyes__eye_corner2_down=0.45, eyes__eye_bag_incr=0.45, eyes__eye_eyefold_down=0.35, eyes__eye_trans_out=0.10, ears__ear_lobe_incr=0.7, ears__ear_scale_incr=0.25, ears__ear_wing_decr=0.35, hands__hand_fingers_length_incr=0.35), **oddly("genkei", 0.18),
        "head/head-oval": 0.60, "head/head-scale-vert-incr": 0.35, "head/head-fat-decr": 0.30, "forehead/forehead-scale-vert-incr": 0.35, "chin/chin-width-incr": 0.10, "chin/chin-prominent-incr": 0.15, "nose/nose-scale-vert-incr": 0.35, "nose/nose-width1-decr": 0.40, "nose/nose-curve-convex": 0.30, "nose/nose-width3-decr": 0.15,
        "mouth/mouth-scale-horiz-incr": 0.10, "mouth/mouth-upperlip-volume-decr": 0.35, "mouth/mouth-angles-up": 0.22, "mouth/mouth-laugh-lines-in": 0.55, "neck/neck-scale-vert-incr": 0.25,
        "expression/units/asian/eyebrows-left-inner-up": 0.25, "expression/units/asian/eyebrows-right-inner-up": 0.20,
    }, MIDDLE_MAN, Looks("Genkei", nape=1.500, back=(0.0, 0.60, 0.80), tail=(0.095, 0.105), droop=0.5, pate=True, mess=0.22, count=0.70, hair_mat="HairGrey", brow_mat="BrowGrey", brow=0.90, brow_form=(0.0012, 0.0014, -0.0006), beard=(0.95, 0.75, 0.05, 0.25), beard_length=2.6, band="", tan=(0.78, 0.705, 0.645), lines=1.15, folds=dict(crow=1.4, frown=0.6, nose=0.9, bags=1.2), shape=dict(temples=0.7, hollow=0.6, bags=0.5, lines=0.6, thin=0.6), sun=0.12, spots=0.35, pores=0.7, lips=0.5, lids=0.15, grey=0.75, dirt=0.12),
           genkei, margin=5, collar=0.050, note="lord of the land; the last boss has the same body"),
    # Fifty, no shoulders and hardly a chin, eyebrows that ask for forgiveness in advance.
    Person("SK_gate_clerk", dict(gender=1.0, age=0.665, muscle=0.36, weight=0.46, proportions=0.34, height=0.440), {
        **both(cheek__cheek_bones_decr=0.25, cheek__cheek_volume_incr=0.20, cheek__cheek_trans_down=0.45, eyes__eye_scale_incr=0.20, eyes__eye_corner2_down=0.35, eyes__eye_bag_incr=0.70, eyes__eye_trans_in=0.15, ears__ear_wing_incr=0.85, ears__ear_scale_incr=0.45), **oddly("gate clerk", 0.4),
        "head/head-triangular": 0.40, "head/head-oval": 0.30, "forehead/forehead-scale-vert-incr": 0.35, "chin/chin-width-decr": 0.55, "chin/chin-prominent-decr": 0.80, "chin/chin-height-decr": 0.35, "neck/neck-double-incr": 0.35, "neck/neck-scale-horiz-decr": 0.35, "nose/nose-scale-depth-incr": 0.35, "nose/nose-point-width-incr": 0.45, "nose/nose-point-down": 0.20, "nose/nose-width2-decr": 0.15,
        "mouth/mouth-scale-horiz-decr": 0.10, "mouth/mouth-lowerlip-volume-decr": 0.30, "mouth/mouth-angles-down": 0.25, "expression/units/asian/eyebrows-left-inner-up": 0.55, "expression/units/asian/eyebrows-right-inner-up": 0.65,
    }, MIDDLE_MAN, Looks("GateClerk", nape=1.490, back=(0.0, 0.66, 0.75), tail=(0.050, 0.070), droop=0.6, pate=True, mess=0.75, count=0.50, hair_mat="HairPepper", brow=0.75, brow_form=(0.0022, 0.0020, 0.0008), beard=(0.55, 0.85, 0.05, 0.25), beard_length=1.1, band="", tan=(0.68, 0.59, 0.52), lines=1.0, folds=dict(brow=1.8, frown=1.2, nose=1.0, bags=1.3), shape=dict(teeth=0.6, bags=0.6, temples=0.4, jowls=0.35, thin=0.5), sun=0.35, spots=0.3, pores=1.1, lips=0.55, lids=0.08, grey=0.35, dirt=0.35),
           gate_clerk, margin=4, note="keeps the list at the gate"),
    # Six, a tuft on a shorn head, and his mother's straight stare.
    Person("SK_town_child", dict(gender=1.0, age=0.140, muscle=0.48, weight=0.42, proportions=0.50, height=0.53), {
        **both(cheek__cheek_volume_incr=0.45, eyes__eye_scale_incr=0.20, eyes__eye_corner2_up=0.20, ears__ear_wing_incr=0.6, ears__ear_scale_incr=0.2), **oddly("town child", 0.18), "head/head-round": 0.25, "head/head-square": 0.20, "nose/nose-point-up": 0.30, "nose/nose-width3-incr": 0.35, "nose/nose-scale-vert-decr": 0.2, "chin/chin-height-decr": 0.15, "chin/chin-width-incr": 0.15, "mouth/mouth-angles-down": 0.20,
    }, YOUNG_WOMAN, Looks("TownChild", back=(0.0, 0.30, 0.955), tail=(0.030, 0.060), droop=1.0, mess=1.5, count=0.46, brow=0.60, beard=(0, 0, 0, 0), band="", tan=(0.70, 0.60, 0.52), lines=0.0, shape=dict(cheeks=0.45), sun=0.55, pores=0.18, dirt=1.4), town_child, note="stands in the road with one sandal"),
    # Forty-five. He ploughed until he was thirty-five; the hands have learnt paper since, the neck has not.
    Person("SK_lantern_seller", dict(gender=1.0, age=0.640, muscle=0.72, weight=0.34, proportions=0.50, height=0.500), {
        **both(cheek__cheek_bones_incr=0.70, cheek__cheek_volume_decr=0.55, cheek__cheek_inner_decr=0.40, eyes__eye_height2_decr=0.25, eyes__eye_corner2_down=0.40, eyes__eye_bag_incr=0.55, eyes__eye_push1_in=0.25, ears__ear_scale_incr=0.30, hands__hand_scale_incr=0.30, hands__hand_fingers_diameter_incr=0.35), **oddly("lantern seller", 0.38),
        "head/head-square": 0.35, "head/head-rectangular": 0.35, "head/head-fat-decr": 0.40, "chin/chin-width-incr": 0.30, "chin/chin-bones-incr": 0.35, "nose/nose-width2-incr": 0.45, "nose/nose-width3-incr": 0.45, "nose/nose-hump-incr": 0.20, "nose/nose-greek-decr": 0.25, "neck/neck-scale-horiz-incr": 0.35,
        "mouth/mouth-scale-horiz-incr": 0.25, "mouth/mouth-lowerlip-volume-decr": 0.20, "mouth/mouth-laugh-lines-in": 0.50, "mouth/mouth-angles-down": 0.20,
    }, MIDDLE_MAN, Looks("LanternSeller", back=(0.10, 0.75, 0.62), tail=(0.040, 0.085), droop=1.0, mess=1.5, count=0.60, hair_mat="HairPepper", brow=1.20, brow_form=(-0.0004, 0.0008, -0.0006), beard=(0.85, 0.80, 0.55, 0.6), beard_length=1.2, band="ClothOchre", tan=(0.55, 0.46, 0.40), lines=1.05, folds=dict(crow=1.5, frown=1.1, bags=1.0), shape=dict(hollow=0.6, temples=0.5, bones=0.4, lines=0.5), sun=0.55, spots=0.55, pores=1.2, lids=0.14, grey=0.30, dirt=0.5),
           lantern_seller, margin=9, note="the one of Sasahara who was away that night"),
    # Three on their knees, foreheads on the ground: nobody sees these faces, so they are the faces of others.
    dataclasses.replace(known("SK_sugino_villager"), name="SK_kneeler_town", dress=kneeler_town, note="kneels by the road", borrowed=True, looks=dataclasses.replace(known("SK_sugino_villager").looks, back=(0.0, 0.60, 0.80), tail=(0.050, 0.085), pate=False, mess=0.8, hair="knot", hair_mat="SakichiHair")),
    dataclasses.replace(known("SK_otsune"), name="SK_kneeler_town_b", dress=kneeler_town_b, note="kneels by the road", borrowed=True, looks=dataclasses.replace(known("SK_otsune").looks, back=(0.0, 0.88, 0.30), tail=(0.050, 0.080), mess=0.8)),
    dataclasses.replace(known("SK_sugino_headman"), name="SK_kneeler_town_c", dress=kneeler_town_c, note="kneels by the road", borrowed=True),
    # The first to come back.
    # Chapter 2, on the range: he has unwound the wrap of one leg to bind Sakichi's wound (STORY.md, the platform of the guns).
    dataclasses.replace(known("SK_toothless"), name="SK_toothless_range", dress=lambda d: before.toothless(d, wraps="l"), note="one leg wrap short, on the range", borrowed=True),
    dataclasses.replace(known("SK_ashigaru_swarmer"), name="SK_swarmer_old", dress=swarmer_old, note="the foot soldier of ten years ago, in the mound", borrowed=True),
    dataclasses.replace(known("SK_spear_wall"), name="SK_wall_old", dress=wall_old, note="the spearman of ten years ago, in the mound", borrowed=True),
    dataclasses.replace(known("SK_archer"), name="SK_archer_old", dress=archer_old, note="the archer of ten years ago, in the mound", borrowed=True),
]
PEOPLE = [p if p.fine else dataclasses.replace(p, cuff=2 if p.cuff is None else p.cuff, collar=p.collar or 0.150, deep=p.name != "SK_toothless_range") for p in PEOPLE]        # they crouch, roll and bow
