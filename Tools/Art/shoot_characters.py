"""Editor script: puts the imported characters into an empty level, poses them and takes pictures in several lights.

HATA_SHOTS=<folder> [HATA_SCENES=<regex>] [HATA_CONSOLE="<command>;<command>"] "<UE>/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" <Hatanashi.uproject> \
    -ExecCmds="py <repo>/Tools/Art/shoot_characters.py" -unattended -nosplash -NoSound

Run Tools/Editor/import_assets.py first. It needs a real renderer, so not -nullrhi. Nothing is saved to the project. "day" and
"night" are stand-ins for testing meshes and skin weights. The close_ pictures use the sky, sun, fog, exposure and tone of a real
room (SourceArt/rooms, through Tools/Editor/build_rooms.py), but nothing of its scenery; the camera is where conversations put it. So do the near_ pictures, which show whole people.
Gonzo wears his mask (SM_GonzoMask_C, as UHataFighterVisual::Setup hangs it on his head) everywhere but in the bare_ pictures. For the far_ pictures the lens is that of the fights.
"""
import json
import math
import os
import re
import shutil
import subprocess
import sys
import time
import traceback

import unreal

OUT = os.path.abspath(os.environ["HATA_SHOTS"])
ONLY = re.compile(os.environ.get("HATA_SCENES", "."))
V, R = unreal.Vector, unreal.Rotator
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
SUBOBJECTS = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
COMPONENT = unreal.BoneSpaces.COMPONENT_SPACE

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# Light of a close-up: the room it comes from, and a fire near the face (place in cm, lumens) for the rooms that have one.
CLOSE = {"dawn": ("room_ch1_burnt_paddy", None), "overcast": ("room_ch1_temple_ruin", None), "dusk": ("room_ch1_drill_ground", None), "hub": ("hub", ((120, 60, 72), 2600)), "fire": ("room_ch1_gonzo_camp", ((190, 170, 95), 5200))}
# The same for the near_ pictures: one person from where talks (1.5 and 3 m) and fights (8 m) see him, from in front and from behind.
NEAR = {"torch": ("room_ch3_ledger_court", ((190, 170, 95), 5200)), "moon": ("room_ch3_ledger_court", None), "noon": ("room_ch3_castle_road", None)}
# Chapter 5: a room without a window by one oil lamp (one metre up, to one side), and the same crowd by night in the open.
DARK = {"lamp": ("room_ch3_ledger_house", ((95, 105, 88), 420)), "night5": ("room_ch3_ledger_court", ((330, 260, 60), 9000))}

ENEMIES = ("SK_ashigaru_swarmer", "SK_spear_wall", "SK_archer", "SK_charger", "SK_gonzo")
PEOPLE = ("SK_nun", "SK_yoichi", "SK_kahei", "SK_child", "SK_alin", "SK_Sakichi_A")
VILLAGERS = ("SK_hiiragi", "SK_otsune", "SK_peddler", "SK_porter", "SK_sakube", "SK_charcoal")
TOWN_FIGHTERS = ("SK_duelist", "SK_ambusher", "SK_grappler", "SK_saku", "SK_nozomi")                          # chapter 3
TOWN = ("SK_Sakichi_B", "SK_alin_ledger", "SK_genkei", "SK_gate_clerk", "SK_town_child", "SK_lantern_seller", "SK_kneeler_town", "SK_kneeler_town_b", "SK_kneeler_town_c")
MOUND = ("SK_swarmer_old", "SK_wall_old", "SK_archer_old", "SK_toothless_range", "SK_captive", "SK_captive_b", "SK_porter")       # and who was mended in chapter 2
QUARRY = ("SK_shield_bearer", "SK_musketeer", "SK_bomber", "SK_gensai", "SK_messenger", "SK_sugino_headman", "SK_sugino_villager", "SK_kneeler", "SK_lean_soldier")      # chapter 2, near_ only
ALL_ENEMIES = ("SK_ashigaru_swarmer", "SK_spear_wall", "SK_archer", "SK_charger", "SK_shield_bearer", "SK_musketeer", "SK_bomber", "SK_duelist", "SK_ambusher", "SK_grappler", "SK_saku", "SK_nozomi")
# Chapter 4. What hangs on somebody stands behind a plus sign.
HAT, CORD, DRUM = "+SM_RedHat_A", "+SM_WhiteCord_A", "+SM_JinDaiko_A"
RED_FIGHTERS = ("SK_monk", "SK_drummer" + DRUM, "SK_higaki", "SK_red_wall" + HAT, "SK_red_swarmer" + HAT, "SK_red_wall" + CORD, "SK_red_swarmer" + CORD, "SK_red_ladle" + HAT)
TENT = ("SK_embroiderer", "SK_embroiderer_b", "SK_embroiderer_old", "SK_embroiderer_c", "SK_red_sitter", "SK_red_sitter_b")
FERRY = ("SK_ally_toothless", "SK_ally_yahei", "SK_ally_saburota", "SK_ferry_folk", "SK_ferry_folk_b", "SK_ferry_folk_c")
RANKS = ("SK_Sakichi_A", "SK_Sakichi_B", "SK_Sakichi_C")
# Chapter 5.
NINE = ("SK_ally_toothless" + CORD, "SK_ally_yahei" + CORD, "SK_ally_saburota" + CORD, "SK_ally_matsukichi", "SK_ally_choshichi", "SK_ally_genkichi", "SK_ally_sahei", "SK_ally_tomekichi", "SK_ally_kogo")
CASTLE = ("SK_attendant", "SK_attendant_b", "SK_attendant_c", "SK_attendant_d", "SK_keep_monk")
FOUR_SIDES = ("SK_ally_sahei", "SK_attendant", "SK_ally_choshichi", "SK_keep_monk", "SK_ally_genkichi", "SK_attendant_b", "SK_ally_matsukichi")          # who is who, from behind and without colour
DUEL = ("SK_Sakichi_D", "SK_genkei_keep", "SK_genkei_last")
# The ending: (body, clip whose first moment it holds, thing over it or None).
ENDING = (("SK_moved_in_child", "A_hub_stand", None), ("SK_wounded_a", "A_hub_slouch", None), ("SK_wounded_b", "A_hub_slouch", None), ("SK_Sakichi_D", "A_hub_stand", "SM_RedCloak_A"),
          ("SK_alin_ledger", "A_hub_kneel", "SM_ThickCoatShoulders_A"), ("SK_genkei_last", "A_hub_slouch", "SM_ThickCoatCover_A"), ("SK_sugino_villager", "A_hub_slouch", "SM_Rabbit_A"), ("SK_sakube", "A_hub_slouch", None))
MASKS = {"SK_gonzo": "SM_GonzoMask_C"}
SLEEVE_LIGHT = 12               # custom primitive data that lights the edge of a sleeve, see people_assets.py
CHILD = {"upperarm": "lowerarm", "lowerarm": "hand", "thigh": "calf", "calf": "foot"}

# Directions in the space of the character: X to its left, Y ahead, Z up. "aim" turns a limb until it points that way, "keep"
# restores the rotation of the A-pose, a number turns by so many degrees around the axis.
ARMS_DOWN = [("upperarm_l", "aim", (0.30, -0.05, -1)), ("lowerarm_l", "aim", (0.14, 0.22, -1)), ("upperarm_r", "aim", (-0.30, -0.05, -1)), ("lowerarm_r", "aim", (-0.14, 0.22, -1))]
POSES = {
    "idle": ARMS_DOWN,
    "guard": [("pelvis", "move", (0, 0, -9)), ("thigh_l", "aim", (0.18, 0.5, -1)), ("calf_l", "aim", (0.02, -0.22, -1)), ("foot_l", "keep", None),
              ("thigh_r", "aim", (-0.22, -0.18, -1)), ("calf_r", "aim", (-0.1, -0.5, -1)), ("foot_r", "keep", None), ("spine_02", -8, (1, 0, 0)),
              ("upperarm_l", "aim", (0.35, 0.45, -0.8)), ("lowerarm_l", "aim", (-0.25, 1, 0.15)), ("upperarm_r", "aim", (-0.5, -0.05, -0.85)), ("lowerarm_r", "aim", (0.1, 0.95, 0.1))],
    "stride": [("pelvis", "move", (0, 0, -5)), ("thigh_l", "aim", (0.05, 0.55, -1)), ("calf_l", "aim", (0.02, 0.02, -1)), ("thigh_r", "aim", (-0.05, -0.3, -1)), ("calf_r", "aim", (-0.03, -0.75, -1)),
               ("upperarm_l", "aim", (0.28, -0.45, -1)), ("lowerarm_l", "aim", (0.12, -0.1, -1)), ("upperarm_r", "aim", (-0.28, 0.4, -1)), ("lowerarm_r", "aim", (-0.05, 0.8, -0.7))],
    "raise": [("thigh_l", "aim", (0.12, 0.35, -1)), ("calf_l", "aim", (0.02, -0.2, -1)), ("foot_l", "keep", None),
              ("upperarm_l", "aim", (0.35, 0.35, 0.85)), ("lowerarm_l", "aim", (-0.25, -0.05, 1)), ("upperarm_r", "aim", (-0.35, 0.35, 0.85)), ("lowerarm_r", "aim", (0.25, -0.05, 1))],
}


def row(names, poses, step, yaw=0):
    return [(name, pose, ((k - (len(names) - 1) / 2) * step, 0, 0), yaw) for k, (name, pose) in enumerate(zip(names, poses))]


def scenes():
    """(name, light, people, pictures); a picture is (suffix, eye, target, field of view, width, height)."""
    fight = ("idle", "guard", "idle", "stride", "guard")
    yield "enemies_day", "day", row(ENEMIES, fight, 125), [("", (60, 900, 150), (0, 0, 95), 40, 1920, 900), ("_back", (-160, -880, 190), (0, 0, 95), 40, 1920, 900)]
    yield "enemies_raise", "day", row(ENEMIES, ("raise",) * 5, 125, 25), [("", (60, 900, 150), (0, 0, 110), 40, 1920, 900), ("_back", (-160, -880, 190), (0, 0, 110), 40, 1920, 900)]
    yield "people_day", "day", row(PEOPLE, ("idle",) * 6, 110), [("", (60, 900, 150), (0, 0, 85), 40, 1920, 900)]
    yield "people_poses", "day", row(PEOPLE, ("stride", "raise", "guard", "stride", "stride", "guard"), 120, 30), [("", (60, 900, 150), (0, 0, 85), 42, 1920, 900)]
    yield "enemies_night", "night", row(ENEMIES, fight, 150), [("_15m", (0, 1500, 165), (0, 0, 95), 32, 1920, 900), ("_near", (60, 800, 150), (0, 0, 95), 46, 1920, 900)]
    yield "people_night", "night", row(PEOPLE, ("idle",) * 6, 120), [("", (60, 800, 150), (0, 0, 85), 46, 1920, 900)]
    yield "villagers_day", "day", row(VILLAGERS, ("idle",) * 6, 110), [("", (60, 900, 150), (0, 0, 85), 40, 1920, 900), ("_back", (-160, -880, 190), (0, 0, 85), 40, 1920, 900)]
    yield "villagers_poses", "day", row(VILLAGERS, ("stride", "raise", "guard", "stride", "guard", "raise"), 120, 30), [("", (60, 900, 150), (0, 0, 85), 42, 1920, 900)]
    crowd = ENEMIES + PEOPLE
    for light, metres in (("day", 3), ("day", 6), ("day", 12), ("fire", 4)):
        people = [(name, "guard" if k % 2 else "idle", ((k - 5) * min(40 + 11 * metres, 125), -45 * (k % 2), 0), 0) for k, name in enumerate(crowd)]
        yield "far_%s_%dm" % (light, metres), light, people, [("", (0, 100 * metres, 160), (0, 0, 95), 76, 1920, 1080)]
    walk = ("idle", "guard", "stride", "guard", "idle", "stride", "idle", "guard", "stride")
    for crowd, people in (("town_fighters", TOWN_FIGHTERS), ("town", TOWN), ("mound", MOUND)):
        for light in ("day", "night"):
            # Whole figures from 4 m, front and back; then the same from 12 m, where a fight decides who is who.
            yield "%s_%s" % (crowd, light), light, row(people, walk, 105), [("_4m", (30, 420, 150), (0, 0, 88), 100 if len(people) > 5 else 72, 1920, 900), ("_4m_back", (-30, -420, 160), (0, 0, 88), 100 if len(people) > 5 else 72, 1920, 900),
                                                                           ("_12m", (0, 1200, 165), (0, 0, 95), 42, 1920, 700), ("_12m_back", (0, -1200, 165), (0, 0, 95), 42, 1920, 700)]
        yield crowd + "_raise", "day", row(people, ("raise",) * len(people), 105, 25), [("", (30, 520, 150), (0, 0, 105), 84, 1920, 900), ("_back", (-30, -520, 170), (0, 0, 105), 84, 1920, 900)]
    yield "outlines", "day", row(ALL_ENEMIES, ("guard",) * 12, 112), [("_12m", (0, 1200, 165), (0, 0, 95), 64, 1920, 560), ("_12m_back", (0, -1200, 165), (0, 0, 95), 64, 1920, 560)]
    everybody = ALL_ENEMIES + RED_FIGHTERS[:7]
    yield "outlines_red", "day", row(everybody, ("guard",) * len(everybody), 98), [("_12m", (0, 1200, 165), (0, 0, 95), 78, 1920, 460), ("_12m_back", (0, -1200, 165), (0, 0, 95), 78, 1920, 460)]
    for crowd, people in (("red", RED_FIGHTERS), ("tent", TENT), ("ferry", FERRY), ("ranks", RANKS)):
        for light in ("overcast", "dusk", "fire"):
            wide = {8: 104, 6: 86, 3: 52}[len(people)]
            yield "ch4_%s_%s" % (crowd, light), light, row(people, walk, 112), [("_4m", (30, 420, 150), (0, 0, 88), wide, 1920, 900), ("_4m_back", (-30, -420, 160), (0, 0, 88), wide, 1920, 900),
                                                                               ("_12m", (0, 1200, 165), (0, 0, 95), 44, 1920, 700), ("_12m_back", (0, -1200, 165), (0, 0, 95), 44, 1920, 700)]
        yield "ch4_%s_raise" % crowd, "overcast", row(people, ("raise",) * len(people), 112, 25), [("", (30, 520, 150), (0, 0, 105), wide, 1920, 900), ("_back", (-30, -520, 170), (0, 0, 105), wide, 1920, 900)]
    ready = {"SK_attendant": "A_charger_guard", "SK_keep_monk": "A_spear_guard"}
    for crowd, people in (("nine", NINE), ("castle", CASTLE), ("sides", FOUR_SIDES)):
        stands = [next((clip for start, clip in ready.items() if name.startswith(start)), "A_spear_guard") for name in people]
        wide = {9: 112, 7: 96, 5: 78}[len(people)]
        for light in ("overcast", "dusk", "night5", "lamp"):
            yield "ch5_%s_%s" % (crowd, light), light, row(people, stands, 122), [("_4m", (30, 420, 150), (0, 0, 88), wide, 1920, 900), ("_4m_back", (-30, -420, 160), (0, 0, 88), wide, 1920, 900),
                                                                                 ("_12m", (0, 1200, 165), (0, 0, 95), 50, 1920, 640), ("_12m_back", (0, -1200, 165), (0, 0, 95), 50, 1920, 640)]
        yield "ch5_%s_stand" % crowd, "overcast", row(people, ("A_hub_stand",) * len(people), 105), [("", (30, 420, 150), (0, 0, 88), wide, 1920, 900), ("_back", (-30, -420, 160), (0, 0, 88), wide, 1920, 900)]
    for light in ("overcast", "dusk", "night5", "lamp"):
        yield "ch5_duel_" + light, light, row(DUEL, ("A_katana_guard", "A_spear_guard", "A_katana_guard"), 150), [("_4m", (30, 420, 150), (0, 0, 88), 62, 1920, 900), ("_4m_back", (-30, -420, 160), (0, 0, 88), 62, 1920, 900),
                                                                                                                ("_12m", (0, 1200, 165), (0, 0, 95), 34, 1920, 640), ("_12m_back", (0, -1200, 165), (0, 0, 95), 34, 1920, 640)]
        seats = [((k - 3.5) * 118, 0, 0) for k in range(8)]
        yield "ch5_ending_" + light, light, [(name, clip, at, 0) for (name, clip, _), at in zip(ENDING, seats)] + [(thing, 0, (at[0] - 3, 20, 26) if thing == "SM_Rabbit_A" else at, 200 if thing == "SM_Rabbit_A" else 0) for (_, _, thing), at in zip(ENDING, seats) if thing], [
            ("_4m", (30, 420, 150), (0, 0, 60), 106, 1920, 800), ("_4m_back", (-30, -420, 160), (0, 0, 60), 106, 1920, 800)]
        kept = [("SM_GenkeiSpear_A", 90, (-190, 0, 142), 0), ("SM_GenkeiBanner_A", 0, (-120, -40, 0), 10), ("SM_GenkeiBannerDown_A", 0, (0, 150, 0), 8), ("SM_NameRoll_A", 0, (150, 90, 100), 0), ("SM_Clapper_A", 90, (185, 90, 110), 0),
                ("SM_BoatPole_A", 90, (215, 0, 0), 0), ("SM_Crutch_A", 0, (110, 20, 0), 0)]
        yield "ch5_things_" + light, light, kept, [("", (0, 520, 150), (10, 0, 125), 64, 1920, 1080)]
        table = [("SM_LedgerOpen_A", 0, (0, 0, 0), 0), ("SM_InkStone_A", 0, (34, 4, 0), 0), ("SM_NamePage_A", 0, (-34, 14, 0), 12), ("SM_NamePage_B", 0, (-34, -16, 0), -8), ("SM_OilPaper_A", 0, (-62, 0, 0), 5), ("SM_BowlPair_A", 0, (58, 6, 0), 0),
                 ("SM_RiceBalls_A", 0, (58, -20, 0), 0), ("SM_Dice_A", 0, (32, 26, 0), 0), ("SM_Plug_A", 0, (22, 28, 0), 0), ("SM_ThickCoatFolded_A", 0, (0, -46, 0), 0), ("SM_Rabbit_A", 0, (-52, 34, 0), 30)]
        yield "ch5_table_" + light, light, table, [("", (0, 120, 105), (0, -4, 0), 62, 1920, 1080)]
    # Things: name, pitch in place of a pose, place, yaw. Weapons stand on their butts.
    things = [("SM_Naginata_A", 90, (-190, 0, 100), 0), ("SM_HigakiSpear_A", 90, (-130, 0, 150), 0), ("SM_Saihai_A", 40, (-75, 0, 95), 0), ("SM_DrumStick_A", 70, (-45, 0, 90), 0), ("SM_JinDaiko_A", 0, (30, 0, 95), 55)]
    flags = [("SM_SakichiBanner_A", 0, (-120, 0, 0), 10), ("SM_SakichiBannerDown_A", 0, (0, 40, 0), 15)]
    for light in ("overcast", "dusk", "fire"):
        yield "things_" + light, light, things, [("", (0, 420, 150), (-40, 0, 130), 62, 1920, 1080)]
        yield "flags_" + light, light, flags, [("", (0, 520, 150), (30, 0, 120), 62, 1920, 1080), ("_back", (0, -520, 150), (30, 0, 120), 62, 1920, 1080)]
    for amount in (0, 1):
        yield "sleeves_%d" % amount, "night", row(("SK_saku", "SK_nozomi", "SK_duelist"), ("guard",) * 3, 130, 15), [("_4m", (30, 420, 150), (0, 0, 100), 60, 1600, 900), ("_12m", (0, 1200, 165), (0, 0, 95), 24, 1600, 700)]
    for light in ("overcast", "fire"):
        yield "bare_" + light, light, [("SK_gonzo", "idle", (0, 0, 0), 24, True)], [("", None, "head", 14, 900, 900)]
    for name in ENEMIES + PEOPLE + VILLAGERS + TOWN_FIGHTERS + TOWN + MOUND + QUARRY + RED_FIGHTERS + TENT + FERRY + RANKS[2:] + NINE[3:] + CASTLE + DUEL + ("SK_moved_in_child", "SK_wounded_a", "SK_wounded_b"):
        yield "face_" + name, "day", [(name, "idle", (0, 0, 0), 20)], [("", None, "head", 20, 900, 900)]
        for light in (*CLOSE, *DARK):
            yield "close_%s_%s" % (light, name), light, [(name, "idle", (0, 0, 0), 24)], [("", None, "head", 14, 900, 900)]
        for light in NEAR:
            # 27 degrees is what a talk sees from top to bottom.
            yield "near_%s_%s" % (light, name), light, [(name, "A_katana_idle" if name == "SK_Sakichi_B" else "A_hub_stand", (0, 0, 0), 12)], [("_%s%s" % (mark, side), (0.10 * far * way, far * way, high + 15), (0, 0, high), 27, 900, 900)
                                                                                         for mark, far, high in (("150", 150, 128), ("300", 300, 100), ("800", 800, 92)) for side, way in (("", 1), ("_back", -1))]


def spawn(kind, at=(0, 0, 0), pitch=0, yaw=0):
    return ACTORS.spawn_actor_from_class(kind, V(*at), R(pitch=pitch, yaw=yaw, roll=0))


def movable(component, **values):
    component.set_mobility(unreal.ComponentMobility.MOVABLE)
    for name, value in values.items():
        component.set_editor_property(name, value)


def room_light(kind):
    """Sky, sun, fog and look of a real room, from the script that builds it."""
    sys.path.insert(0, os.path.join(REPO, "Tools", "Editor"))
    import build_rooms
    room, fire = {**CLOSE, **NEAR, **DARK}[kind]
    with open(os.path.join(REPO, "SourceArt", "rooms", "shared.json"), encoding="utf-8") as file:
        shared = json.load(file)
    with open(os.path.join(REPO, "SourceArt", "rooms", room + ".json"), encoding="utf-8") as file:
        spec = json.load(file)["light"]
    light = shared["light"][spec["preset"]]
    for key, value in spec.items():
        light[key] = {**light[key], **value} if isinstance(value, dict) and isinstance(light.get(key), dict) else value
    short = room.replace("room_", "")
    light["dome"] = unreal.load_asset("/Game/Hata/Maps/Kit/Rooms/%s/MI_Sky_%s" % (short, short))
    builder = build_rooms.Builder.__new__(build_rooms.Builder)
    builder.actors, builder.shared = ACTORS, shared
    builder.light_up(light, None)
    if fire:
        at, lumens = fire
        movable(spawn(unreal.PointLight, at).point_light_component, intensity_units=unreal.LightUnits.LUMENS, intensity=lumens, use_temperature=True, temperature=1950.0, attenuation_radius=1500.0, source_radius=9.0)


def lights(kind):
    if kind in {**CLOSE, **NEAR, **DARK}:
        return room_light(kind)
    day = kind == "day"
    sun = spawn(unreal.DirectionalLight, (0, 0, 500), -38 if day else -42, -60 if day else -125)
    movable(sun.light_component, intensity=7.0 if day else 0.22, light_color=unreal.Color(r=255, g=244, b=228) if day else unreal.Color(r=150, g=182, b=255), atmosphere_sun_light=True, light_source_angle=1.0)
    spawn(unreal.SkyAtmosphere)
    movable(spawn(unreal.SkyLight, (0, 0, 300)).light_component, real_time_capture=True, intensity=1.0)
    spawn(unreal.ExponentialHeightFog).component.set_editor_property("fog_density", 0.02 if day else 0.03)
    if not day:
        for at in ((-330, 260, 150), (440, 210, 150)):         # two fire baskets
            movable(spawn(unreal.PointLight, at).point_light_component, intensity_units=unreal.LightUnits.CANDELAS, intensity=9.0, light_color=unreal.Color(r=255, g=150, b=70), attenuation_radius=1600.0, source_radius=16.0)
    volume = spawn(unreal.PostProcessVolume)
    volume.set_editor_property("unbound", True)
    settings = volume.settings
    for name, value in dict(auto_exposure_method=unreal.AutoExposureMethod.AEM_MANUAL, auto_exposure_bias=0.1 if day else 2.4, auto_exposure_apply_physical_camera_exposure=False,
                            motion_blur_amount=0.0, vignette_intensity=0.2, bloom_intensity=0.35).items():
        settings.set_editor_property("override_" + name, True)
        settings.set_editor_property(name, value)
    volume.set_editor_property("settings", settings)


def ground():
    plane, soil = unreal.load_asset("/Engine/BasicShapes/Plane"), unreal.load_asset("/Game/Hata/Materials/MI_PaddySoil")
    for i in range(-5, 6):
        for j in range(-9, 4):
            tile = spawn(unreal.StaticMeshActor, (i * 300, j * 300, 0))
            tile.static_mesh_component.set_static_mesh(plane)
            tile.static_mesh_component.set_material(0, soil)
            tile.set_actor_scale3d(V(3, 3, 1))


def unit(v):
    length = math.sqrt(sum(x * x for x in v))
    return [x / length for x in v]


def pose_of(mesh, clip):
    """The first moment of a clip of the game: every bone turned as there, on the measures of this body."""
    asset = unreal.load_asset("/Game/Hata/Anim/" + clip)
    if not asset:
        raise RuntimeError("no such clip: " + clip)
    library = unreal.AnimPoseExtensions
    seen = library.get_anim_pose_at_time(asset, 0.0, unreal.AnimPoseEvaluationOptions())
    for bone in library.get_bone_names(seen):
        if mesh.get_bone_index(bone) < 0:
            continue
        t, there = mesh.get_bone_transform_by_name(bone, COMPONENT), library.get_bone_pose(seen, bone, unreal.AnimPoseSpaces.WORLD)
        t.rotation = there.rotation
        if str(bone) == "pelvis":
            t.translation = V(there.translation.x, there.translation.y, there.translation.z * t.translation.z / library.get_ref_bone_pose(seen, bone, unreal.AnimPoseSpaces.WORLD).translation.z)
        mesh.set_bone_transform_by_name(bone, t, COMPONENT)
    show_again(mesh)


def pose(mesh, steps):
    rest = {step[0]: mesh.get_bone_transform_by_name(step[0], COMPONENT).rotation for step in steps}
    for bone, how, value in steps:
        t = mesh.get_bone_transform_by_name(bone, COMPONENT)
        if how == "aim":
            tip = mesh.get_bone_transform_by_name(CHILD[bone[:-2]] + bone[-2:], COMPONENT).translation - t.translation
            a, b = unit((tip.x, tip.y, tip.z)), unit(value)
            q = unit((a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0], 1 + sum(x * y for x, y in zip(a, b))))
            t.rotation = unreal.Quat(*q) * t.rotation
        elif how == "keep":
            t.rotation = rest[bone]
        elif how == "move":
            t.translation = t.translation + V(*value)
        else:
            half = math.radians(how) / 2
            t.rotation = unreal.Quat(*(x * math.sin(half) for x in unit(value)), math.cos(half)) * t.rotation
        mesh.set_bone_transform_by_name(bone, t, COMPONENT)
    show_again(mesh)


def show_again(mesh):
    """Components do not tick in a level that is being edited: registering again is what makes a change visible."""
    mesh.set_editor_property("cast_shadow", False)
    mesh.set_editor_property("cast_shadow", True)


def person(name, stance, at, yaw, bare=False):
    if name.startswith("SM_"):
        thing = spawn(unreal.StaticMeshActor, at, stance, yaw)
        movable(thing.static_mesh_component)
        thing.static_mesh_component.set_static_mesh(unreal.load_asset("/Game/Hata/Props/" + name))
        return thing, None
    name, *worn = name.split("+")
    asset = unreal.load_asset("/Game/Hata/Characters/" + name)
    if not asset:
        raise RuntimeError("no such character: " + name)
    actor = spawn(unreal.Actor, at)
    root = SUBOBJECTS.k2_gather_subobject_data_for_instance(actor)[0]
    SUBOBJECTS.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.PoseableMeshComponent))
    mesh = actor.get_component_by_class(unreal.PoseableMeshComponent)
    mesh.set_skinned_asset_and_update(asset)
    actor.set_actor_location_and_rotation(V(*at), R(pitch=0, yaw=yaw, roll=0), False, False)
    rest, chest = (mesh.get_bone_transform_by_name(bone, COMPONENT) for bone in ("head", "spine_03"))
    pose_of(mesh, stance) if stance.startswith("A_") else pose(mesh, POSES[stance])
    for thing in worn:                  # head pieces have their origin in the head bone, the drum hangs where assets_red.py says
        piece = spawn(unreal.StaticMeshActor)
        movable(piece.static_mesh_component)
        piece.static_mesh_component.set_static_mesh(unreal.load_asset("/Game/Hata/Props/" + thing))
        bone, still, own = ("spine_03", chest, unreal.Transform(V(0, 53, 100), R(yaw=90))) if thing == DRUM[1:] else ("head", rest, unreal.Transform(rest.translation))
        piece.set_actor_transform(own * still.inverse() * mesh.get_bone_transform_by_name(bone, COMPONENT) * actor.get_actor_transform(), False, False)
    if name in MASKS and not bare:
        mask = spawn(unreal.StaticMeshActor)
        movable(mask.static_mesh_component)
        mask.static_mesh_component.set_static_mesh(unreal.load_asset("/Game/Hata/Characters/" + MASKS[name]))
        mask.set_actor_transform(rest.inverse() * mesh.get_bone_transform_by_name("head", COMPONENT) * actor.get_actor_transform(), False, False)
    return actor, mesh


def pick_level(mesh, eye, fov, aspect):
    """Without Nanite a body shows the level that fits its size on the screen. Nothing ticks here, so the engine does not choose it."""
    centre, _, radius = unreal.SystemLibrary.get_component_bounds(mesh)
    size = aspect / math.tan(math.radians(fov / 2)) * radius / max(1.0, math.dist(eye, (centre.x, centre.y, centre.z)))
    rules = mesh.get_skinned_asset().get_editor_property("lod_settings")
    sizes = [group.get_editor_property("screen_size").get_editor_property("default") for group in rules.get_editor_property("lod_groups")]
    level = max([k for k, limit in enumerate(sizes) if k and size < limit], default=0)
    # Registering in the editor always starts at the first level, whatever set_forced_lod() says; only this variable is stronger.
    unreal.SystemLibrary.execute_console_command(None, "r.SkeletalMeshForceLOD " + os.environ.get("HATA_LEVEL", str(level)))
    show_again(mesh)
    unreal.SystemLibrary.execute_console_command(None, "r.SkeletalMeshForceLOD -1")
    unreal.log("HATA_LEVEL %s size %.2f level %d shown %d" % (mesh.get_skinned_asset().get_name(), size, level, mesh.get_predicted_lod_level()))


def picture(path, eye, target, fov, width, height, people=()):
    d = [target[k] - eye[k] for k in range(3)]
    camera = spawn(unreal.CameraActor, eye, math.degrees(math.atan2(d[2], math.hypot(d[0], d[1]))), math.degrees(math.atan2(d[1], d[0])))
    camera.camera_component.set_editor_property("field_of_view", fov)
    camera.camera_component.set_editor_property("constrain_aspect_ratio", False)
    for mesh in filter(None, (mesh for _, mesh in people)):
        pick_level(mesh, eye, fov, width / height)
    unreal.EditorLevelLibrary.set_level_viewport_camera_info(camera.get_actor_location(), camera.get_actor_rotation())
    for _ in range(40):                 # streaming and Lumen need some frames
        yield
    raw = path + ".png"
    if os.path.exists(raw):
        os.remove(raw)
    # Twice the size, because a still has no history from which temporal anti-aliasing could smooth its edges.
    task = unreal.AutomationLibrary.take_high_res_screenshot(2 * width, 2 * height, raw, camera, force_game_view=True)
    start = time.time()
    while not task.is_task_done() and time.time() - start < 120:
        yield
    for _ in range(3):
        yield
    if not os.path.exists(raw):
        raise RuntimeError("no picture was written: " + raw)
    if shutil.which("sips"):            # part of macOS
        subprocess.run(["sips", "--resampleWidth", str(width), "-s", "format", "jpeg", "-s", "formatOptions", "88", raw, "--out", path + ".jpg"], check=True, stdout=subprocess.DEVNULL)
        os.remove(raw)
    unreal.log("HATA_SHOT " + path)


def run():
    os.makedirs(OUT, exist_ok=True)
    for _ in range(20):
        yield
    # The last one lets temporal anti-aliasing settle, which hair needs. Without the two before it, portraits came out with blurred textures: brows, stubble and weave were gone.
    for command in ("r.ScreenPercentage 100", "r.Streaming.PoolSize 6000", "r.Streaming.FullyLoadUsedTextures 1", "r.Streaming.UseAllMips 1", "r.HighResScreenshotDelay 24", *filter(None, os.environ.get("HATA_CONSOLE", "").split(";"))):
        unreal.SystemLibrary.execute_console_command(None, command)
    first = True
    for name, light, people, pictures in scenes():
        if not ONLY.search(name):
            continue
        unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
        lights(light)
        ground()
        placed = [person(*who) for who in people]
        if name.startswith("sleeves_1"):
            for _, mesh in placed:
                mesh.set_custom_primitive_data_float(SLEEVE_LIGHT, 1.0)
        for sky in ACTORS.get_all_level_actors():
            if isinstance(sky, unreal.SkyLight):
                for _ in range(20):
                    yield
                sky.light_component.recapture_sky()
        for _ in range(90 if first else 6):             # the first scene also waits for its textures
            yield
        first = False
        for suffix, eye, target, fov, width, height in pictures:
            if target == "head":        # wherever the head of this person is
                head = placed[0][1].get_bone_transform_by_name("head", COMPONENT).translation
                size = head.z / 149.4
                target = (0, 0, head.z + 5 * size)
                eye = (10 * size, 170 * size, target[2] + 3 * size)
            yield from picture(os.path.join(OUT, "engine_" + name + suffix), eye, target, fov, width, height, placed)
    unreal.log("HATA_SHOTS PASS")


STEPS, BUSY = run(), False


def tick(_):
    global BUSY
    if BUSY:                            # loading an asset ticks Slate again
        return
    BUSY = True
    try:
        next(STEPS)
    except StopIteration:
        unreal.unregister_slate_post_tick_callback(HANDLE)
        unreal.SystemLibrary.quit_editor()
    except Exception:
        unreal.log_error("HATA_SHOTS FAIL " + traceback.format_exc())
        unreal.unregister_slate_post_tick_callback(HANDLE)
        unreal.SystemLibrary.quit_editor()
    finally:
        BUSY = False


HANDLE = unreal.register_slate_post_tick_callback(tick)
