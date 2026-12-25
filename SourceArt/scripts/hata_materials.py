"""Material definitions shared by the Blender previews and the Unreal importer (through SourceArt/materials.json).

base = D * tint * lerp(1 - tone, 1 + tone, Mask.B); then dirt by Mask.R and moss by Mask.G.
Normal maps are DirectX style, so the Blender node setup flips the green channel.
"""
import json
from pathlib import Path

import bpy

ROOT = Path(__file__).resolve().parents[2]
TEXTURES = ROOT / "SourceArt" / "textures"
DIRT = (0.062, 0.047, 0.034)
MOSS = (0.050, 0.060, 0.022)

# tex, tint (linear), rough multiplier, normal strength, tone variation, optional overrides
DEFS = {
    "WoodGrey": dict(tex="WoodGrey", tint=(0.92, 0.84, 0.74), tone=0.32),
    "WoodDark": dict(tex="WoodDark", tint=(0.80, 0.74, 0.68), tone=0.30),
    "WoodPale": dict(tex="WoodGrey", tint=(1.75, 1.40, 1.02), tone=0.22),
    "WoodHandle": dict(tex="WoodDark", tint=(1.45, 1.12, 0.80), rough=0.80, tone=0.2),
    "WoodCharred": dict(tex="WoodDark", tint=(0.115, 0.108, 0.105), rough=1.15, normal=1.6, tone=0.5),
    "ThatchWeathered": dict(tex="ThatchWeathered", tint=(1.12, 0.98, 0.78), tone=0.3, normal=1.3, two_sided=True),
    "ThatchCut": dict(tex="ThatchCut", tint=(1.05, 0.92, 0.72), tone=0.4, two_sided=True),
    "ThatchSooty": dict(tex="ThatchCut", tint=(0.22, 0.18, 0.14), tone=0.3, two_sided=True),
    "StrawGold": dict(tex="ThatchCut", tint=(2.05, 1.72, 0.98), tone=0.35, translucent=0.35, two_sided=True, vary=0.22),
    "StrawWet": dict(tex="ThatchCut", tint=(0.66, 0.49, 0.27), rough=0.45, tone=0.35, two_sided=True),
    "MudWall": dict(tex="MudWall", tint=(0.66, 0.70, 0.74), tone=0.12),
    "PlasterAged": dict(tex="PlasterAged", tint=(0.86, 0.80, 0.70), tone=0.1),
    "Stone": dict(tex="Stone", tint=(0.52, 0.50, 0.47), tone=0.25),
    "StoneMossy": dict(tex="Stone", tint=(0.40, 0.40, 0.36), tone=0.2),
    "BarkZelkova": dict(tex="BarkZelkova", tint=(0.28, 0.31, 0.32), normal=1.5, tone=0.1),
    "BarkCedar": dict(tex="BarkZelkova", tint=(0.23, 0.175, 0.14), normal=1.5, tone=0.25),
    "IronForged": dict(tex="IronForged", tint=(0.30, 0.29, 0.28), rough=1.35, tone=0.1),
    "IronRust": dict(tex="IronRust", tint=(0.55, 0.48, 0.44), tone=0.2),
    "SteelBlade": dict(tex="SteelBlade", tint=(0.72, 0.73, 0.75), rough=0.70, tone=0.35),
    "Copper": dict(tex="SteelBlade", tint=(0.62, 0.36, 0.19), rough=0.9, tone=0.0),
    "LacquerBlack": dict(tex="Lacquer", tint=(0.055, 0.045, 0.040), rough=1.5, metallic=0.0, tone=0.15, worn=(0.20, 0.13, 0.08)),
    "Rope": dict(tex="Rope", tint=(0.62, 0.53, 0.40), tone=0.25),
    "Bamboo": dict(tex="Bamboo", tint=(0.92, 0.90, 0.74), tone=0.35, normal=0.5),
    "BambooPale": dict(tex="Bamboo", tint=(2.1, 2.0, 1.45), tone=0.2, normal=0.5),
    "Hemp": dict(tex="Hemp", tint=(0.42, 0.40, 0.36), tone=0.12, translucent=0.15),
    "HempDyed": dict(tex="Hemp", tint=(0.135, 0.150, 0.170), tone=0.25),
    "HempPale": dict(tex="Hemp", tint=(1.05, 1.02, 0.95), tone=0.12, translucent=0.15, two_sided=True),
    "Linen": dict(tex="Linen", tint=(1.5, 1.38, 1.12), tone=0.1, translucent=0.2, two_sided=True),
    "ClothRed": dict(tex="Linen", tint=(1.05, 0.13, 0.075), tone=0.1),
    "CordIndigo": dict(tex="LinenIndigo", tint=(0.085, 0.076, 0.074), tone=0.35, normal=1.7),
    "LinenIndigo": dict(tex="LinenIndigo", tint=(0.122, 0.116, 0.118), tone=0.42, normal=1.7, two_sided=True),
    "Leather": dict(tex="Hemp", tint=(0.13, 0.075, 0.045), rough=0.75, tone=0.1),
    "RayskinWhite": dict(tex="Linen", tint=(1.6, 1.5, 1.25), rough=0.6, tone=0.0),
    "LeafAutumn": dict(tex="GrassWithered", tint=(0.62, 0.33, 0.12), tone=0.5, translucent=0.4, two_sided=True, vary=0.22),
    "LeafCedar": dict(maps={"D": "T_CedarSpray_D.png", "N": "T_CedarSpray_N.jpg", "ORM": "T_CedarSpray_ORM.jpg"}, tint=(1.15, 1.12, 0.92), tone=0.55, translucent=0.25, alpha=True, two_sided=True, vary=0.22),
    "GrassWithered": dict(tex="GrassWithered", tint=(0.75, 0.74, 0.45), tone=0.5, translucent=0.5, two_sided=True, vary=0.22),
    "PlumeSusuki": dict(tex="GrassWithered", tint=(1.55, 1.42, 1.15), tone=0.3, translucent=0.5, two_sided=True),
    "MudWet": dict(tex="MudWet", tint=(1.0, 0.92, 0.82), rough=0.85, tone=0.1),
    "PaddySoil": dict(tex="PaddySoil", tint=(0.95, 0.88, 0.78), tone=0.1),
    "GroundBurnt": dict(tex="GroundBurnt", tint=(0.75, 0.72, 0.70), tone=0.1),
    "SakichiSkin": dict(tex="SakichiSkin", tint=(1.0, 1.0, 1.0), tone=0.0, subsurface=0.0026, kind="skin", detail="SkinPore", detail_tiling=80.0),
    "SakichiHead": dict(tex="SakichiHead", tint=(1.0, 1.0, 1.0), tone=0.0, subsurface=0.0026, kind="skin", detail="SkinPore", detail_tiling=26.0),
    "SakichiEye": dict(maps={"D": "T_SakichiEye_D.png"}, tint=(0.86, 0.86, 0.86), kind="eye"),
    "SakichiLash": dict(maps={"D": "T_SakichiLash_D.png"}, tint=(0.05, 0.04, 0.04), rough=0.6, alpha=True, two_sided=True, kind="lash"),
    "SakichiHair": dict(maps={"D": "T_SakichiHair_D.png"}, tint=(0.024, 0.018, 0.014), rough=1.0, tone=0.40, anisotropic=0.45, alpha=True, two_sided=True, kind="hair"),
    "SakichiBrow": dict(maps={}, tint=(0.030, 0.021, 0.016), rough=1.0, tone=0.5, two_sided=True, kind="hair"),
    "LacquerRed": dict(tex="Lacquer", tint=(0.300, 0.034, 0.022), rough=1.45, metallic=0.0, tone=0.3, worn=(0.085, 0.060, 0.048)),
    "LacquerBrown": dict(tex="Lacquer", tint=(0.115, 0.060, 0.034), rough=1.55, metallic=0.0, tone=0.25, worn=(0.23, 0.16, 0.10)),
    "BambooGreen": dict(tex="Bamboo", tint=(0.36, 0.50, 0.145), tone=0.45, normal=0.5, vary=0.18),
    "LeafBamboo": dict(tex="GrassWithered", tint=(0.30, 0.40, 0.105), tone=0.45, translucent=0.35, two_sided=True, vary=0.20),
    "PlumeReed": dict(tex="GrassWithered", tint=(0.62, 0.46, 0.34), tone=0.4, translucent=0.4, two_sided=True),
    "Paper": dict(tex="Linen", tint=(2.3, 2.08, 1.62), tone=0.15, normal=0.35, translucent=0.2, two_sided=True),
    "Feather": dict(tex="Linen", tint=(1.25, 1.08, 0.86), tone=0.85, normal=0.4, two_sided=True),
    "Bone": dict(tex="PlasterAged", tint=(1.15, 0.90, 0.55), rough=0.55, tone=0.2),
    "FruitPersimmon": dict(tex="PlasterAged", tint=(1.05, 0.27, 0.045), rough=0.55, tone=0.2, normal=0.4),
    "ClayBaked": dict(tex="MudWall", tint=(0.46, 0.46, 0.46), tone=0.35),
    "StoneFresh": dict(tex="Stone", tint=(0.98, 0.94, 0.86), tone=0.4),
    "HairBlack": dict(maps={}, tint=(0.022, 0.018, 0.016), rough=0.6, tone=0.5, two_sided=True),
    "HairWhite": dict(maps={}, tint=(0.42, 0.39, 0.34), rough=0.65, tone=0.4, two_sided=True),
    "ClothOchre": dict(tex="Linen", tint=(0.72, 0.44, 0.17), tone=0.35, two_sided=True),
    "ClothRust": dict(tex="Linen", tint=(0.42, 0.155, 0.085), tone=0.35, two_sided=True),
    "ClothGrey": dict(tex="Linen", tint=(0.33, 0.33, 0.33), tone=0.35, two_sided=True),
    "ClothBlack": dict(tex="Linen", tint=(0.085, 0.085, 0.095), tone=0.35, two_sided=True),
    "ClothPale": dict(tex="Linen", tint=(1.45, 1.36, 1.18), tone=0.25),
    "ClothMoss": dict(tex="Hemp", tint=(0.175, 0.185, 0.110), tone=0.35),
    "ClothBrown": dict(tex="Hemp", tint=(0.255, 0.165, 0.105), tone=0.35),
    "ClothFadedRed": dict(tex="Linen", tint=(0.86, 0.255, 0.185), tone=0.35, two_sided=True),
    "ClothPlum": dict(tex="Linen", tint=(0.36, 0.17, 0.24), tone=0.35, two_sided=True),
    "HempBlack": dict(tex="Hemp", tint=(0.070, 0.070, 0.076), tone=0.3),
    "LaceMadder": dict(tex="Linen", tint=(0.52, 0.085, 0.050), tone=0.35, two_sided=True),
    "FurBrown": dict(maps={}, tint=(0.060, 0.036, 0.022), rough=0.75, tone=0.75, two_sided=True),
    "HairGrey": dict(maps={"D": "T_SakichiHair_D.png"}, tint=(0.36, 0.335, 0.31), scatter=0.35, rough=1.0, tone=0.55, anisotropic=0.45, alpha=True, two_sided=True, kind="hair"),
    "BrowGrey": dict(maps={}, tint=(0.13, 0.115, 0.10), rough=0.6, tone=0.7, two_sided=True),
    "ClothAsh": dict(tex="Linen", tint=(0.40, 0.385, 0.35), tone=0.35, two_sided=True),
    "ClothUmber": dict(tex="Linen", tint=(0.155, 0.125, 0.100), tone=0.40, two_sided=True),
    "ClothSlate": dict(tex="Hemp", tint=(0.105, 0.128, 0.140), tone=0.40, two_sided=True),
    "ClothLeaf": dict(tex="Hemp", tint=(0.130, 0.165, 0.115), tone=0.35, two_sided=True),
    "ClothMustard": dict(tex="Linen", tint=(0.46, 0.33, 0.135), tone=0.35, two_sided=True),
    "ClothSoot": dict(tex="Hemp", tint=(0.105, 0.095, 0.085), tone=0.40, two_sided=True),
    "Sedge": dict(tex="ThatchCut", tint=(1.10, 0.90, 0.58), tone=0.35, two_sided=True),
    "HairPepper": dict(maps={"D": "T_SakichiHair_D.png"}, tint=(0.026, 0.030, 0.036), scatter=0.0, rough=1.3, tone=0.85, anisotropic=0.45, alpha=True, two_sided=True, kind="hair"),
    "HairIron": dict(maps={"D": "T_SakichiHair_D.png"}, tint=(0.19, 0.193, 0.198), scatter=0.10, rough=1.1, tone=0.75, anisotropic=0.45, alpha=True, two_sided=True, kind="hair"),
    "HairStreak": dict(maps={"D": "T_SakichiHair_D.png"}, tint=(0.29, 0.31, 0.345), scatter=0.0, rough=1.1, tone=0.45, anisotropic=0.45, alpha=True, two_sided=True, kind="hair"),       # grey locks among black ones
    "HairOld": dict(maps={"D": "T_SakichiHair_D.png"}, tint=(0.68, 0.655, 0.61), scatter=0.55, rough=1.0, tone=0.40, anisotropic=0.45, alpha=True, two_sided=True, kind="hair"),
    "BrowOld": dict(maps={}, tint=(0.36, 0.335, 0.30), rough=0.6, tone=0.6, two_sided=True),
    "Brass": dict(tex="SteelBlade", tint=(0.50, 0.325, 0.135), rough=1.5, tone=0.25),
    "LeatherSmoked": dict(tex="PlasterAged", tint=(0.335, 0.205, 0.105), rough=1.5, normal=0.40, tone=0.35),        # deerskin over a smoky fire: pale, grey and dull. Browner or blacker it looked like long hair in a fight
    "LeatherWork": dict(tex="Lacquer", tint=(0.105, 0.045, 0.021), rough=5.0, metallic=0.0, tone=0.45),
    "LacquerHat": dict(tex="Lacquer", tint=(0.052, 0.045, 0.041), rough=4.6, metallic=0.0, tone=0.30, worn=(0.20, 0.13, 0.08)),          # years of rain: dull, or a hat mirrors the sky like steel
    "WoodOak": dict(tex="WoodDark", tint=(0.98, 0.66, 0.40), rough=0.75, tone=0.25),
    "WoodOakDark": dict(tex="WoodDark", tint=(0.56, 0.35, 0.22), rough=0.70, tone=0.25),
    "ClayPot": dict(tex="PlasterAged", tint=(0.36, 0.20, 0.125), rough=1.0, tone=0.45),
    "PaperGlued": dict(tex="PlasterAged", tint=(0.86, 0.73, 0.50), rough=1.0, tone=0.2),
    "MatchCord": dict(tex="Rope", tint=(0.86, 0.80, 0.68), tone=0.2),
    "MatchGlow": dict(tex="IronRust", tint=(0.5, 0.22, 0.12), tone=0.4, emission=(1.0, 0.11, 0.010, 60.0)),
    "Ash": dict(tex="PlasterAged", tint=(0.75, 0.74, 0.72), tone=0.4),
    "Powder": dict(tex="MudWall", tint=(0.045, 0.043, 0.042), tone=0.5),
    "Embers": dict(tex="IronRust", tint=(0.4, 0.25, 0.2), tone=0.5, emission=(1.0, 0.25, 0.04, 14.0)),
    # chapter 4: red armour that ten summers have bleached, no two plates alike, and what is left when the lacquer has gone altogether
    "LacquerRedOld": dict(tex="Lacquer", tint=(0.80, 0.150, 0.100), rough=3.9, metallic=0.0, tone=0.45, worn=(0.125, 0.078, 0.055)),
    "LacquerRedPale": dict(tex="Lacquer", tint=(0.98, 0.345, 0.240), rough=4.6, metallic=0.0, tone=0.40, worn=(0.170, 0.120, 0.090)),
    "LacquerBare": dict(tex="Lacquer", tint=(0.62, 0.52, 0.43), rough=5.0, metallic=0.0, tone=0.42, worn=(0.165, 0.145, 0.120)),
    "IronBare": dict(tex="IronForged", tint=(1.30, 1.10, 0.92), rough=0.92, metallic=0.72, tone=0.62, worn=(0.120, 0.052, 0.024)),        # iron that has lost its lacquer: dull, rubbed bright along the edges, rust where rain stays
    "HempWhite": dict(tex="Hemp", tint=(0.63, 1.00, 1.96), tone=0.38, two_sided=True),           # white that is colder than any skin, or by a fire it is a bare chest
    "DrumHide": dict(tex="PlasterAged", tint=(0.66, 0.53, 0.36), rough=0.85, normal=0.35, tone=0.40),
    "ClothBanner": dict(tex="Linen", tint=(1.92, 2.16, 2.86), tone=0.25, translucent=0.22, two_sided=True, kind="flag"),     # the flag of the player: new, undyed, with nothing on it
    "ClothBannerDown": dict(tex="Linen", tint=(1.92, 2.16, 2.86), tone=0.25, translucent=0.22, two_sided=True),              # the same on the ground, out of the wind
    "PaperStrips": dict(tex="Linen", tint=(2.30, 2.32, 2.45), tone=0.30, normal=0.30, translucent=0.2, two_sided=True),
    "ThreadRed": dict(tex="Linen", tint=(0.62, 0.055, 0.040), tone=0.30, two_sided=True),              # what the names are sewn with: the only new red in the field
    # chapter 3
    "ClothMist": dict(tex="Linen", tint=(0.300, 0.335, 0.385), tone=0.30, two_sided=True),          # thin blue-grey of the twins: a black sash and a white one both show on it
    "SleevePale": dict(tex="Linen", tint=(1.05, 1.02, 0.96), tone=0.15, two_sided=True),              # the edge of a sleeve that lights up before a blow, see EDGES
    "SleeveDark": dict(tex="Linen", tint=(0.070, 0.070, 0.080), tone=0.20, two_sided=True),
    "HempBleached": dict(tex="Hemp", tint=(1.27, 2.03, 3.92), normal=1.8, tone=0.42, two_sided=True),   # white for the dead: on average (0.56, 0.58, 0.59), twice as light as any skin and never redder than blue
    "ThreadHemp": dict(tex="Hemp", tint=(0.92, 1.22, 1.72), tone=0.40, two_sided=True),                 # twisted at home and handled: a shade off white
    # chapter 5
    "ClothBannerBlack": dict(tex="Linen", tint=(0.052, 0.050, 0.054), tone=0.30, translucent=0.04, two_sided=True, kind="flag"),       # the flag of Genkei: names, struck out, and then everything
    "ClothBannerBlackDown": dict(tex="Linen", tint=(0.052, 0.050, 0.054), tone=0.30, two_sided=True),
    "InkBanner": dict(tex="PlasterAged", tint=(0.012, 0.012, 0.014), rough=0.42, tone=0.10, normal=0.4, two_sided=True, kind="flag"),   # ink upon ink: only its gloss is seen, and it moves with the cloth
    "InkBannerDown": dict(tex="PlasterAged", tint=(0.012, 0.012, 0.014), rough=0.42, tone=0.10, normal=0.4, two_sided=True),
    "RiceBoiled": dict(tex="PlasterAged", tint=(1.05, 1.00, 0.84), rough=0.85, tone=0.15),
    "ClothNight": dict(tex="Linen", tint=(0.052, 0.078, 0.165), tone=0.35, two_sided=True),            # the stiff shoulders of the attendants: deep blue without a crest, further from grey than the washed indigo of the player
    "ClothLead": dict(tex="Linen", tint=(0.200, 0.226, 0.262), tone=0.35, two_sided=True),             # the wide trousers of the lord in his keep: the hemp of "ClothSlate" stays brown on a grey day
    "Gourd": dict(tex="PlasterAged", tint=(0.66, 0.36, 0.135), rough=0.62, normal=0.25, tone=0.35),     # dried, oiled by hands
}

# Skin of everybody else, baked by build_character.py like the player's.
for _who in ("Swarmer", "SpearWall", "Archer", "Charger", "Gonzo", "Nun", "Yoichi", "Kahei", "Child", "Alin",
             "Hiiragi", "Otsune", "Peddler", "Porter", "Sakube", "Charcoal",
             # chapter 2
             "ShieldBearer", "Musketeer", "Bomber", "Gensai", "Toothless", "LeanSoldier", "Messenger", "SaltpeterMaker", "SuginoHeadman",
             "SuginoVillager", "Kneeler", "KneelerB", "Sentry", "SentryB", "Captive", "CaptiveB",
             # chapter 3; the twins have one skin
             "Duelist", "Ambusher", "Grappler", "Twin", "AlinInk", "Genkei", "GateClerk", "TownChild", "LanternSeller",
             # chapter 4
             "Monk", "Drummer", "Higaki", "RedWall", "RedSwarmer", "RedLadle",
             "Saburota", "Embroiderer", "EmbroidererB", "EmbroidererOld", "FerryFolkB", "FerryFolkC",
             # chapter 5
             "Matsukichi", "Sahei", "Tomekichi", "Jinsuke", "Matashiro"):
    for _part in ("Skin", "Head"):
        DEFS[_who + _part] = dict(DEFS["Sakichi" + _part], tex=_who + _part)
# Faces that a talk shows from one metre, see character_near.py. The pores are in the texture; the tiled ones only break up what is finer.
for _who in ("Sakichi", "Genkei"):
    DEFS[_who + "NearHead"] = dict(DEFS["SakichiHead"], tex=_who + "NearHead", rough=0.88, normal=1.3)
DEFS["NearBrowGrey"] = dict(DEFS["SakichiBrow"], tint=(0.250, 0.235, 0.215), scatter=0.32)          # "BrowGrey" is no hair to the engine and takes the colour of the sky; without `scatter` grey hairs are black wires as soon as a lamp stands in front of him
DEFS["NearEye"] = dict(DEFS["SakichiEye"], maps={"D": "T_NearEye_D.png"}, tint=(1.0, 1.0, 1.0))

# What a body wears gets parents of its own in the engine (people_assets.py): the curtains, ropes and blades of the levels stay as
# they are. Both kinds have the same maps and tints.
CLOTH_TILE = {"Hemp": 0.27, "Linen": 0.35, "LinenIndigo": 0.27}         # metres, as TILES in hata_mesh.py
CLOTH = tuple(n for n, d in DEFS.items() if d.get("tex") in CLOTH_TILE and n not in ("Leather", "LeatherSmoked", "LeatherWork", "RayskinWhite", "Paper", "Feather"))
GEAR = ("Bamboo", "BambooPale", "Bone", "Brass", "ClayPot", "Copper", "Feather", "FurBrown", "IronForged", "LacquerBlack", "LacquerBrown", "LacquerHat", "LacquerRed", "Leather", "LeatherSmoked", "LeatherWork", "MatchCord", "Paper", "PaperGlued", "RayskinWhite", "Rope", "Sedge",
        "SteelBlade", "StrawGold", "WoodDark", "WoodHandle", "WoodPale",
        "LacquerRedOld", "LacquerRedPale", "LacquerBare", "IronBare",
        "Gourd")


def _worn(name, **more):
    return dict({k: v for k, v in DEFS[name].items() if k not in ("translucent", "anisotropic")}, **more)


# The photograph of the hemp is brown, (0.44, 0.28, 0.15) on average. Only paled, it had the very colour of skin (three times as much red as
# blue), and in the light of a fire a sleeve or a pair of trousers looked like bare limbs. What is worn has been washed: hardly any brown is left.
WASHED = {"HempPale": dict(tint=(1.02, 1.43, 2.20), tone=0.22), "ClothPale": dict(tint=(1.45, 1.44, 1.55))}
for _part in CLOTH:
    DEFS["Wear" + _part] = _worn(_part, kind="cloth", detail="ClothCrease", detail_tiling=round(CLOTH_TILE[DEFS[_part]["tex"]] / 0.45, 3), **WASHED.get(_part, {}))
for _part in GEAR:
    DEFS["Wear" + _part] = _worn(_part, kind="gear")
EDGES = ("SleevePale", "SleeveDark")
for _part in EDGES:
    DEFS["Wear" + _part]["kind"] = "edge"           # cloth that the game can make shine (people_assets.py, LEAD)


def worn(name):
    """The material of a piece when somebody wears it."""
    return "Wear" + name if name in CLOTH + GEAR else name


# The boss's mask has slots of its own, so that the game can hide it without touching the armour.
for _part in ("LacquerRed", "LacquerBlack", "IronForged", "Bone", "HairWhite"):
    DEFS["Mask" + _part] = _worn(_part, kind="gear")


def texture_map(name):
    """Texture file per slot. Most materials use a full D, N, ORM set; character parts may have fewer maps."""
    d = DEFS[name]
    return dict(d["maps"]) if "maps" in d else {suffix: f"T_{d['tex']}_{suffix}.jpg" for suffix in ("D", "N", "ORM")}


def write_json(path):
    table = {}
    for name, d in DEFS.items():
        table["MI_" + name] = dict(textures={slot: file[:-4] for slot, file in texture_map(name).items()},
                                   tint=d["tint"], roughness_scale=d.get("rough", 1.0), normal_strength=d.get("normal", 1.0),
                                   tone_variation=d.get("tone", 0.0),
                                   **{k: d[k] for k in ("metallic", "translucent", "emission", "worn", "subsurface", "alpha", "anisotropic", "two_sided", "clear", "vary", "kind", "detail", "detail_tiling", "scatter") if k in d})
    data = dict(parent="M_HataSurface", dirt_colour=DIRT, moss_colour=MOSS, normal_format="DirectX",
                mask="vertex colour: R dirt, G moss, B tone (0.5 neutral); on characters also UV 1 (R, G) and UV 2 (B)", materials=table)
    path.write_text(json.dumps(data, indent=1) + "\n", encoding="utf-8")


def _image(tree, file, colour):
    node = tree.nodes.new("ShaderNodeTexImage")
    node.image = bpy.data.images.load(str(TEXTURES / file), check_existing=True)
    node.image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
    return node


def _math(tree, op, a, b=None, c=None, clamp=False):
    node = tree.nodes.new("ShaderNodeMath")
    node.operation, node.use_clamp = op, clamp
    for socket, value in zip(node.inputs, (a, b, c)):
        if value is None:
            continue
        if isinstance(value, (int, float)):
            socket.default_value = value
        else:
            tree.links.new(value, socket)
    return node.outputs[0]


def _mix(tree, factor, a, b, blend="MIX"):
    node = tree.nodes.new("ShaderNodeMix")
    node.data_type, node.blend_type = "RGBA", blend
    for socket, value in ((node.inputs[0], factor), (node.inputs[6], a), (node.inputs[7], b)):
        if isinstance(value, (int, float)):
            socket.default_value = value
        elif isinstance(value, tuple):
            socket.default_value = (*value, 1.0)
        else:
            tree.links.new(value, socket)
    return node.outputs[2]


def _setup_part(material, tree, bsdf, d, maps):
    """Eyes, lashes, teeth and hair: at most a colour map, constant roughness."""
    bsdf.inputs["Roughness"].default_value = d.get("rough", 0.5)
    if d.get("clear"):      # wet, clear shell of the eye: only its reflections show
        out = bsdf.outputs[0].links[0].to_node
        gloss, through, blend, facing = (tree.nodes.new("ShaderNode" + k) for k in ("BsdfAnisotropic", "BsdfTransparent", "MixShader", "Fresnel"))
        gloss.inputs["Roughness"].default_value, facing.inputs["IOR"].default_value = d["rough"], 1.376
        # Lashes and brows keep part of the sky out of a real eye; the thin lash cards do not.
        tree.links.new(_math(tree, "MULTIPLY", facing.outputs[0], 0.55), blend.inputs[0])
        tree.links.new(through.outputs[0], blend.inputs[1])
        tree.links.new(gloss.outputs[0], blend.inputs[2])
        tree.links.new(blend.outputs[0], out.inputs[0])
        return material
    colour = d["tint"]
    if "D" in maps:
        image = _image(tree, maps["D"], True)
        image.image.alpha_mode = "CHANNEL_PACKED"
        colour = _mix(tree, 1.0, image.outputs[0], d["tint"], "MULTIPLY")
        if d.get("alpha"):
            tree.links.new(image.outputs[1], bsdf.inputs["Alpha"])
    v = d.get("tone", 0.0)
    if v:
        mask = tree.nodes.new("ShaderNodeVertexColor")
        mask.layer_name = "Mask"
        split, shade = tree.nodes.new("ShaderNodeSeparateColor"), tree.nodes.new("ShaderNodeCombineColor")
        tree.links.new(mask.outputs[0], split.inputs[0])
        for socket in shade.inputs[:3]:
            tree.links.new(_math(tree, "MULTIPLY_ADD", split.outputs[2], 2 * v, 1 - v), socket)
        colour = _mix(tree, 1.0, colour, shade.outputs[0], "MULTIPLY")
    if isinstance(colour, tuple):
        bsdf.inputs["Base Color"].default_value = (*colour, 1)
    else:
        tree.links.new(colour, bsdf.inputs["Base Color"])
    if "anisotropic" in d:
        bsdf.inputs["Anisotropic"].default_value = d["anisotropic"]
    if "alpha" in d:
        bsdf.inputs["Specular IOR Level"].default_value = 0.12
    return material


def setup(material, name, wet=0.0, **change):
    """Fill a Blender material from DEFS. `wet` darkens and smooths it, for rain-soaked staging; `change` replaces single values."""
    d = {**DEFS[name], **change}
    material.use_nodes = True
    tree = material.node_tree
    tree.nodes.clear()
    out = tree.nodes.new("ShaderNodeOutputMaterial")
    bsdf = tree.nodes.new("ShaderNodeBsdfPrincipled")
    tree.links.new(bsdf.outputs[0], out.inputs[0])
    maps = texture_map(name)
    if d.get("kind") == "eye":
        d["rough"] = 0.08
    if len(maps) < 3:
        return _setup_part(material, tree, bsdf, d, maps)
    base, normal, orm = (_image(tree, maps[slot], slot == "D") for slot in ("D", "N", "ORM"))
    mask = tree.nodes.new("ShaderNodeVertexColor")
    mask.layer_name = "Mask"
    split = tree.nodes.new("ShaderNodeSeparateColor")
    tree.links.new(mask.outputs[0], split.inputs[0])
    dirt, moss, tone = split.outputs
    pack = tree.nodes.new("ShaderNodeSeparateColor")
    tree.links.new(orm.outputs[0], pack.inputs[0])
    occlusion, rough, metal = pack.outputs

    colour = _mix(tree, 1.0, base.outputs[0], d["tint"], "MULTIPLY")
    v = d.get("tone", 0.0)
    level = _math(tree, "MULTIPLY_ADD", tone, 2 * v, 1 - v)
    shade = tree.nodes.new("ShaderNodeCombineColor")
    for socket in shade.inputs[:3]:
        tree.links.new(level, socket)
    colour = _mix(tree, 1.0, colour, shade.outputs[0], "MULTIPLY")
    if "vary" in d:         # no two plants alike; Unreal has PerInstanceRandom for this
        one = tree.nodes.new("ShaderNodeObjectInfo").outputs["Random"]
        other = _math(tree, "FRACT", _math(tree, "MULTIPLY", one, 37.0))
        jitter = tree.nodes.new("ShaderNodeCombineColor")
        for socket, (a, b) in zip(jitter.inputs[:3], ((1.0, 0.7), (1.0, 0.0), (0.9, -0.5))):
            level = _math(tree, "ADD", _math(tree, "MULTIPLY_ADD", one, 2 * a * d["vary"], 1 - a * d["vary"]), _math(tree, "MULTIPLY_ADD", other, b * d["vary"], -b * d["vary"] / 2))
            tree.links.new(level, socket)
        colour = _mix(tree, 1.0, colour, jitter.outputs[0], "MULTIPLY")
    # Painted masks are soft; a fine noise added before a steep ramp turns them into chips and splashes.
    grain = tree.nodes.new("ShaderNodeTexNoise")
    coord = tree.nodes.new("ShaderNodeTexCoord")
    tree.links.new(coord.outputs["Object"], grain.inputs["Vector"])
    grain.inputs["Scale"].default_value = 70.0 if "worn" in d else 9.0
    grain.inputs["Detail"].default_value = 8.0
    fleck = grain.outputs[0]
    if "worn" in d:      # red channel is edge wear on lacquer
        chip = _math(tree, "MULTIPLY_ADD", _math(tree, "ADD", dirt, _math(tree, "MULTIPLY_ADD", fleck, 1.6, -0.8)), 7.0, -4.2, clamp=True)
        colour = _mix(tree, chip, colour, d["worn"])
    else:
        splash = _math(tree, "MULTIPLY_ADD", _math(tree, "ADD", dirt, _math(tree, "MULTIPLY_ADD", fleck, 1.1, -0.55)), 2.2, -0.62, clamp=True)
        colour = _mix(tree, _math(tree, "MULTIPLY", splash, _math(tree, "MINIMUM", _math(tree, "MULTIPLY", dirt, 6.0), 0.9)), colour, DIRT)
        colour = _mix(tree, _math(tree, "MULTIPLY", moss, 0.85), colour, MOSS)
    colour = _mix(tree, 0.7, colour, _mix(tree, occlusion, (0.25, 0.25, 0.25), (1.0, 1.0, 1.0)), "MULTIPLY")
    roughness = _math(tree, "MULTIPLY", rough, d.get("rough", 1.0), clamp=True)
    if wet > 0:
        colour = _mix(tree, wet, colour, _mix(tree, 1.0, colour, (0.42, 0.42, 0.44), "MULTIPLY"))
        roughness = _math(tree, "MULTIPLY", roughness, 1 - 0.55 * wet)
    tree.links.new(colour, bsdf.inputs["Base Color"])
    tree.links.new(roughness, bsdf.inputs["Roughness"])
    if "metallic" in d:
        bsdf.inputs["Metallic"].default_value = d["metallic"]
    else:
        tree.links.new(metal, bsdf.inputs["Metallic"])
    flip = tree.nodes.new("ShaderNodeSeparateColor")
    join = tree.nodes.new("ShaderNodeCombineColor")
    tree.links.new(normal.outputs[0], flip.inputs[0])
    tree.links.new(flip.outputs[0], join.inputs[0])
    tree.links.new(_math(tree, "SUBTRACT", 1.0, flip.outputs[1]), join.inputs[1])
    tree.links.new(flip.outputs[2], join.inputs[2])
    bump = tree.nodes.new("ShaderNodeNormalMap")
    bump.inputs[0].default_value = d.get("normal", 1.0)
    tree.links.new(join.outputs[0], bump.inputs[1])
    tree.links.new(bump.outputs[0], bsdf.inputs["Normal"])
    if "translucent" in d:
        leaf = tree.nodes.new("ShaderNodeBsdfTranslucent")
        blend = tree.nodes.new("ShaderNodeMixShader")
        blend.inputs[0].default_value = d["translucent"]
        tree.links.new(colour, leaf.inputs[0])
        tree.links.new(bsdf.outputs[0], blend.inputs[1])
        tree.links.new(leaf.outputs[0], blend.inputs[2])
        tree.links.new(blend.outputs[0], out.inputs[0])
    if d.get("alpha"):      # cut-out, as a masked material does it
        solid = out.inputs[0].links[0].from_socket
        cut, clear = tree.nodes.new("ShaderNodeMixShader"), tree.nodes.new("ShaderNodeBsdfTransparent")
        tree.links.new(_math(tree, "GREATER_THAN", base.outputs[1], 0.4), cut.inputs[0])
        tree.links.new(clear.outputs[0], cut.inputs[1])
        tree.links.new(solid, cut.inputs[2])
        tree.links.new(cut.outputs[0], out.inputs[0])
    if "subsurface" in d:
        bsdf.inputs["Subsurface Weight"].default_value = 1.0
        bsdf.inputs["Subsurface Radius"].default_value = (1.0, 0.36, 0.18)
        bsdf.inputs["Subsurface Scale"].default_value = d["subsurface"]
        bsdf.inputs["Specular IOR Level"].default_value = 0.45
    if "emission" in d:
        *rgb, power = d["emission"]
        bsdf.inputs["Emission Color"].default_value = (*rgb, 1.0)
        tree.links.new(_math(tree, "MULTIPLY", _math(tree, "POWER", rough, 2.0), power), bsdf.inputs["Emission Strength"])
    return material
