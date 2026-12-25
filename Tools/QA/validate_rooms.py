#!/usr/bin/env python3
"""Checks the rooms of all chapters and the hub.

  python3 Tools/QA/validate_rooms.py [room ...]
      checks SourceArt/rooms/*.json without the engine: fields, names, marker counts and places, and a rough walk over the ground
      with the boxes around all solid meshes. Where the run data promises a lane or covers, they are measured. Exit status 0 or 1.
  python3 Tools/QA/validate_rooms.py --self-test
      breaks a good room in many ways and makes sure that each fault is reported
  python3 Tools/QA/validate_rooms.py --engine <UnrealEditor or packaged game> [room ...]
      starts the built maps in the running game without drawing (UHataRoomProbe) and judges what it recorded with the real collision:
      markers, floor, solid posts, a capsule walk to every marker, traps and ways out. The editor's own world has no collision to ask.
      It also counts what stands in the map: other pieces, or more groups of them than the room file gives today, mean that the map must be built again.
  python3 Tools/QA/validate_rooms.py --cover <UnrealEditor> [room ...]
      asks the built maps what can stand between the camera and the hero without fading: from places 1.5 m apart, in 16 directions and
      with two inclinations, 18 rays from the camera at the end of its arm to his body. A thing that hides half of him from one of 500 such
      views of the fighting area or more is a fault, and so is a man who belongs to the picture and does it from any place at all. Leaf cards count whole, so trees and bushes look
      worse than they are and are only listed.
      It also looks at the first picture of the room, from the start: what stands or hangs nearer than the hero may take an eighth of it (of
      leaf cards, half counts), and nothing may stop the arm of the camera.
  python3 Tools/QA/validate_rooms.py --cost [--source <folder with another SourceArt>] [room ...]
      counts what each room gives the renderer to do: lights that cast shadows and their reach, placed meshes, triangles, and the
      share of them in meshes with leaf cut-outs. It counts the plan; it does not time a frame.
  --extra <folder>, together with any of these, checks against another folder of data as well, as validate_data.py does: the stand-ins of a chapter whose
      run data are still being made (Tests/Data/chapter4). A file of the same name in Content/Data goes first.
"""
import collections
import copy
import json
import math
import re
import subprocess
import sys
import types
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "SourceArt" / "rooms" / "scripts"))
import room_plan

FIGHTS = {"combat", "elite", "story", "hidden", "boss"}
NO_DOORS = {"boss"}
FINISHED = ("room_ch1_", "hub")               # these maps look as they were approved. They are not built again only because the same pieces would fit into fewer groups today
FIRST_PICTURE = 0.125                  # how much of the first picture may be taken by what hangs nearer to the camera than the hero: a frame, not a lid
CIRCLE, LEVEL, CHOICE = 4.5, 0.35, 0.97   # a banner that is planted holds a circle of 4.5 m (DESIGN.md 2.5). It wants ground that rises or falls no more than this many metres and of which one can walk on this share
LANE, COVERS = 14.0, 3                # what "lane" and "cover" in the run data promise: metres of straight way, and covers that nothing breaks
BEHIND = 1.0                           # metres from the middle of a shelf to the place behind it, as in HidingPlaces
STEP, REACH, SLOPE = 0.45, 0.42, math.tan(math.radians(44.0))       # metres and slope of the character movement
# Meshes one can walk into or under. Their box says nothing, so only the check in the engine covers them.
OPEN_MESHES = ("Temple", "Awning", "LeanTo", "FortGate", "PitFrame", "Tower", "Shimenawa", "Bridge", "MinkaRoof", "MinkaBeam", "MinkaDoor_A", "MinkaEngawa", "MinkaRuin", "FerryLanding", "WellStone", "Bamboo_", "Tree", "Persimmon", "Hoist", "KeepOpening", "KeepStair", "KeepRamp", "RedMound", "RedFence_C", "RedTetherRail")
LANTERN_PAPER = {"MI_TownLantern", "MI_KeepLamp", "MI_RoomLampPaper", "MI_CastleLantern"}          # what a lantern is covered with, in the kits
HERO = "左吉"
# Voices without a place in the room. Everybody else who speaks in a room needs an npc marker there.
UNSEEN = {"枪组头": "shouts behind a wall", "无旗兵": "a fallen enemy, wherever he fell", "孩子": "asks in the hub, where the run is told again", "垒石头的孩子": "the same child",
          "玄斋": "the boss himself", "竹束手": "an enemy of the room", "枪足轻": "the same", "冲阵武者": "the same", "弓手": "the same", "铁炮足轻": "the same", "焙烙手": "the same",
          "朔": "the boss himself", "望": "the same", "城下剑客": "an enemy of the room", "乱波": "the same", "捕手": "the same", "更夫": "calls the hour behind a wall", "旧兵": "one of the six in the mound",
          "严景": "speaks before the first picture", "薙刀僧": "an enemy of the room", "鼓手": "the same", "赤甲兵": "the same", "兵六": "one of the men who sit in the boss room",
          "门里的人": "an eye behind a door that is ajar", "孙七": "the same man as 豁牙, once his name is written",
          "源吉": "one of the eight in the row", "长七": "the same", "三郎太": "the same", "松吉": "the same", "佐平": "the same", "留吉": "the same", "小吾": "the same"}
# Who speaks as a fighter in one room only: 豁牙 and 瘦子, who hold the ferry, 勘太 among the men of the boss, and the boss himself (story.bossSpeakers finds his body). In chapter 5 the row of nine
# stands on the points "roster", and 勘太 and 柊木 come up from behind when it is over (story.walkUp); where they are from the beginning they need their marker.
UNSEEN_IN = {"room_ch4_ferry": {"豁牙", "瘦子"}, "room_ch4_flag_field": {"勘太", "绯垣"}, "room_ch5_two_armies": {"豁牙", "弥平"}, "room_ch5_bridge_assault": {"勘太"}, "room_ch5_ledger_ruin": {"勘太"},
             "room_ch5_inner_bailey": {"勘太"}, "room_ch5_torn_pages": {"柊木"}}
NEEDED = {"id": str, "map": str, "kind": str, "name": str, "design": dict, "light": dict, "ground": dict, "walk": list, "markers": dict, "shots": dict}
KNOWN = set(NEEDED) | {"hills", "height", "paint", "holes", "water", "block", "fight", "things", "houses", "rows", "plants", "fires", "lamps", "panes", "smoke", "embers", "mist", "roof", "sets", "clear", "fine", "march", "people", "decks", "indoors"}
ITEM_FIELDS = {
    "things": {"m", "at", "z", "yaw", "face", "pitch", "roll", "s", "post", "cover", "r", "tag", "solid", "shadow", "mats", "from", "until", "needs", "blocks", "burns", "swings", "on", "lay", "rail", "note"},
    "rows": {"m", "pts", "step", "s", "z", "vary", "gaps", "flip", "solid", "post", "mats", "dz", "tilt", "turn", "loose", "lay", "rail", "note"},
    "houses": {"layout", "at", "yaw", "face", "dz", "mats", "post", "without", "open", "note"},
    "sets": {"set", "at", "yaw", "z", "mats", "note"},
    "plants": {"m", "area", "at", "r", "path", "width", "ring", "every", "across", "line", "s", "on", "clump", "not", "open", "seed", "soft", "ragged", "jitter", "lean", "dz", "solid", "shadow", "cull", "mats", "outside", "clear", "shut", "near", "far", "shade", "sparse", "beyond", "pad", "steep", "strict", "note"},
}


# The points that a room must have (ARCHITECTURE.md 13.1 and 14.1), as many as this, with the orders 0, 1, 2 and so on.
POINTS = {"room_ch4_fallen_camp": {"drum": 2}, "room_ch4_dyke": {"drum": 2}, "room_ch4_bamboo_line": {"drum": 1}, "room_ch4_empty_village": {"hide": 3}, "room_ch4_red_camp": {"banner": 1, "drum": 1},
          "room_ch4_red_guard": {"drum": 2}, "room_ch4_ferry": {"boat": 1, "post": 2, "queue": 6}, "room_ch4_flag_field": {"banner": 1, "man": 4, "plant": 3, "run": 2},
          "room_ch5_two_armies": {"roster": 9}, "room_ch5_shut_town": {"hide": 3}, "room_ch5_castle_gate": {"drum": 1}, "room_ch5_drum_tower": {"drum": 1}, "room_ch5_ledger_ruin": {"hide": 3},
          "room_ch5_stair_hall": {"stair": 4}, "room_ch5_torn_pages": {"hide": 3}, "room_ch5_tenshu": {"window": 3, "plant": 3, "attendant": 2, "desk": 1}, "room_ch5_home": {"bowl": 1}}
FIRM = {"room_ch5_inner_bailey": 4}     # rooms that want more than three covers that nothing breaks
BRIDGE, STAIRS, RAIL = 4.0, 2.6, 0.9  # metres: the least breadth of the bridge and of a flight of stairs in chapter 5, and how high a rail is
BLADE = 3.8                            # two men on two floors must stand farther apart than this, from middle to middle, for the rules know no floors. Measured with the bots: a spear man still hits at 3.2 m, the player with his longest thrust at 3.7 m
POST_HIGH = 3.6                        # KeepPost_A, from its floor to the beam
JOINTED = ("KeepWall_", "KeepWindow_", "KeepShoji_", "KeepFusuma_", "KeepOpening_")
BOARDS, GAP = 0.2, 0.1                 # indoors: metres between the places that are asked for boards under them and a ceiling above, and square metres of a hole that somebody sees
HELP = 45.0                            # square metres one can walk on within 6 m of the start: the men who answer an order come running from there
OPEN_FLAMES = ("LampStand", "Brazier", "FireBasket", "Torch", "Hearth", "Stove", "Kiln", "FirePot", "TeaStove")       # what burns without paper round it

ROOM_ID = re.compile(r"room_(ch\d)_[a-z0-9_]+")
SOURCES = [ROOT / "Content/Data"]              # and the folder of --extra


def data(folder, member):
    """The lists called `member` in every file of Content/Data/<folder> and of --extra, one after the other."""
    found = {}
    for source in SOURCES:
        for path in sorted((source / folder).glob("*.json")):
            found.setdefault(path.name, path)
    return [entry for path in found.values() for entry in json.loads(path.read_text(encoding="utf-8")).get(member, [])]


def fallen_lines():
    """Talks about the face of the enemy who fell last, about a comrade who goes down in the fight, and about the two men who step forward at the ferry:
    they need no marker, for nobody knows where a man will fall, and men are no thing to look at."""
    comrades = {line["id"] for line in data("narrative", "lines") if line.get("scene") in ("encounter_ordered", "encounter_fallen")}
    return comrades | {line for path in (ROOT / "Content/Data/narrative").glob("*.json") for line in json.loads(path.read_text(encoding="utf-8")).get("story", {}).get("fallenLines", [])}


def run_rooms():
    """Room id -> what the run data says about it."""
    return {room["id"]: room for chapter in data("run", "chapters") for room in chapter["rooms"]}


def talks(rooms):
    """Every talk that can come up in a room: first line, who speaks, and the rooms that the run reaches at a depth the talk allows."""
    lines = data("narrative", "lines")
    depth = {name: (room.get("depthMin", 1), room.get("depthMax", 99)) for name, room in rooms.items()}
    by_id, later, found = {line["id"]: line for line in lines}, {line.get("next") for line in lines}, []
    for line in lines:
        if line["id"] in later or not line.get("roomIds"):
            continue
        who, at = set(), line
        while at:
            who.add(at["speaker"])
            at = by_id.get(at.get("next"))
        if line.get("scene") == "encounter_door" or (line.get("scene") == "room_enter" and who == {HERO}):
            continue                             # through a shut door, or to himself while he walks: nobody and nothing has to be shown
        rooms = [r for r in line["roomIds"] if r not in depth or max(depth[r][0], line.get("minDepth", 1)) <= min(depth[r][1], line.get("maxDepth", 99))]
        found.append((line["id"], who, rooms, sorted(set(line["roomIds"]) - set(rooms)), bool({f for f in line.get("needsFlags", []) if f.startswith("clue_")})))
    return found


class Context:
    def __init__(self):
        self.library = room_plan.Library()
        self.shared = room_plan.read_shared()
        self.materials = set(json.loads((ROOT / "SourceArt/materials.json").read_text(encoding="utf-8"))["materials"]) | set(self.shared["materials"])
        self.rooms = run_rooms()
        self.kinds = dict({name: room["kind"] for name, room in self.rooms.items()}, hub="hub")            # the hub is no room of the run,
        ending = ROOT / "Source/HataCore/Private/Ending.cpp"                                               # and neither is the house at home, in which one step of the ending is played: hata::EndingRooms()
        self.kinds.update({name: "home" for name in re.findall(r'"(room_\w+)"', ending.read_text(encoding="utf-8")) if name not in self.rooms})
        self.clues = {name: [] if room["kind"] == "hidden" else room.get("clueFlags", []) for name, room in self.rooms.items()}
        self.speakers, self.talks = {line["speaker"] for line in data("narrative", "lines")}, talks(self.rooms)
        things = ROOT / "Content/Data/combat/things.json"           # comes with the engine side of chapter 2; until then the names that it will have
        self.tags = {row["tag"] for row in json.loads(things.read_text(encoding="utf-8"))["things"]} if things.exists() else {"bamboo", "stone", "keg", "rack"}
        self.cast = {name[3:] for name in json.loads((ROOT / "SourceArt/asset_manifest.json").read_text(encoding="utf-8")) if name.startswith("SK_")}
        self.clips = set(room_plan.room_clips()) | set(json.loads((ROOT / "SourceArt/anim/clips.json").read_text(encoding="utf-8"))["clips"])
        self.flags = {flag for line in data("narrative", "lines") for flag in line.get("setsFlags", [])}
        core = "".join(path.read_text(encoding="utf-8") for path in sorted((ROOT / "Source/HataCore/Private").glob("*.cpp")))
        self.flags |= set(re.findall(r'SetFlag\("(flag_\w+)"\)', core)) | {"flag_%s_cleared" % chapter["id"] for chapter in data("run", "chapters")}        # what the core itself writes into the profile
        self.bodies = {name for body in data("bodies", "bodies") for name in [body["id"]] + body.get("names", [])}


def check_names(room, context):
    """Fields, types and names. Everything after this needs a room that passed here."""
    bad = ["field '%s' is missing or not %s" % (key, kind.__name__) for key, kind in NEEDED.items() if not isinstance(room.get(key), kind)]
    bad += ["unknown field '%s'" % key for key in room if key not in KNOWN]
    if bad:
        return bad
    if room["id"] not in context.kinds:
        return ["'%s' is no room of the data in Content/Data/run" % room["id"]]
    if room["kind"] != context.kinds[room["id"]]:
        bad.append("kind is '%s', the run data says '%s'" % (room["kind"], context.kinds[room["id"]]))
    called = context.rooms.get(room["id"], {}).get("name", room["name"])
    if room["name"] != called:
        bad.append("the name is '%s', the game shows '%s' from the run data" % (room["name"], called))
    chapter = ROOM_ID.fullmatch(room["id"])               # room_ch2_kiln_row is /Game/Hata/Maps/Ch2/L_ch2_kiln_row, as in UHataFlow
    wanted = "/Game/Hata/Maps/%s/L_%s" % (chapter.group(1).capitalize(), room["id"][len("room_"):]) if chapter else "/Game/Hata/Maps/L_Hub"
    if room["map"] != wanted:
        bad.append("map must be " + wanted)
    bad += ["design needs a sentence for '%s'" % key for key in ("silhouette", "landmark", "fight", "story") if len(str(room["design"].get(key, ""))) < 20]
    if room["light"].get("preset") not in context.shared["light"]:
        bad.append("unknown light preset '%s'" % room["light"].get("preset"))
    else:
        bad += check_dawn(room["id"], room["light"], context.shared["light"][room["light"]["preset"]])
    layers = room["ground"].get("layers", [])
    if len(layers) != 4 or any(name not in context.shared["surfaces"] for name in layers):
        bad.append("ground needs four layers out of " + ", ".join(sorted(context.shared["surfaces"])))
    for kind, fields in ITEM_FIELDS.items():
        for number, item in enumerate(room.get(kind, [])):
            place = "%s[%d]" % (kind, number)
            bad += ["%s: unknown field '%s'" % (place, key) for key in item if key not in fields]
            if kind == "things" and ("from" in item or "until" in item) and ("post" in item or "cover" in item):
                bad.append("%s: what is only there in some chapters cannot be a post or a cover" % place)
            if kind == "things" and (item.get("needs") or item.get("blocks")):
                bad += ["%s: no line of the story sets '%s'" % (place, flag) for flag in item.get("needs", []) + item.get("blocks", []) if flag not in context.flags]
                bad += ["%s: it comes and goes with the story, so it cannot be a %s as well" % (place, word) for word in ("post", "cover", "burns") if word in item]
            if kind == "sets":
                if item.get("set") not in context.shared["sets"]:
                    bad.append("%s: no set is called '%s'" % (place, item.get("set")))
                bad += ["%s: no material is called '%s'" % (place, name) for change in item.get("mats", {}).items() for name in change if name not in context.materials]
                continue
            if kind == "houses":
                if item.get("layout") not in context.library.layouts:
                    bad.append("%s: no layout is called '%s'" % (place, item.get("layout")))
                continue
            for name in item["m"] if isinstance(item.get("m"), list) else [item.get("m")]:
                try:
                    context.library.full(str(name))
                except KeyError as error:
                    bad.append("%s: %s" % (place, error.args[0]))
            for change in item.get("mats", {}).values():
                if change not in context.materials:
                    bad.append("%s: no material is called '%s'" % (place, change))
    for number, item in enumerate(room.get("panes", [])):
        bad += ["panes[%d]: unknown field '%s'" % (number, key) for key in item if key not in ("at", "yaw", "pitch", "size", "share", "reach", "shadow", "shine", "note")]
        if len(item.get("at", [])) != 3 or "yaw" not in item or len(item.get("size", [])) != 2 or min(item["size"]) <= 0:
            bad.append("panes[%d]: at must be [x, y, z above ground], yaw looks into the room, size is [width, height]" % number)
    for number, item in enumerate(room.get("march", [])):
        place, way = "march[%d]" % number, item.get("way", [])
        bad += ["%s: unknown field '%s'" % (place, key) for key in item if key not in ("who", "way", "gap", "shadow", "leaves", "needs", "blocks", "note")]
        bad += ["%s: no line of the story sets '%s'" % (place, flag) for flag in item.get("needs", []) + item.get("blocks", []) if flag not in context.flags]
        bad += ["%s: there are no poses of '%s'" % (place, who) for who in item.get("who") or ["nobody"] if not any(m.startswith("SM_RoomMarch%s_" % who) for m in context.library.meshes)]
        if len(way) < 2:
            bad.append("%s: way needs at least two points" % place)
        elif any(room_plan.inside(room["walk"], ax + (bx - ax) * k / 20, ay + (by - ay) * k / 20) for (ax, ay), (bx, by) in zip(way, way[1:]) for k in range(21)):
            bad.append("%s: the soldiers walk through the room, and nothing stops them" % place)
    bad += check_people(room, context)
    for paint in room.get("paint", []):
        if paint.get("layer") not in (0, 1, 2, 3, "wet"):
            bad.append("paint: layer must be 0 to 3 or 'wet'")
    if len(room["walk"]) < 4:
        bad.append("walk needs at least four corners")
    return bad


def check_dawn(name, light, preset):
    """The steps from night to morning: numbered without a gap, nothing in them that AHataRoomDawn cannot change, and each brighter than the one before."""
    bad, steps, before = [], room_plan.dawn_steps(light), 0.0
    bad += ["light: '%s' is no step of a dawn; they are called dawn_1 to dawn_9" % key for key in light if key.startswith("dawn") and key not in steps]
    if steps != ["dawn_%d" % (k + 1) for k in range(len(steps))]:
        bad.append("light: the steps of the dawn have a gap: %s" % ", ".join(steps))
    if len(steps) == 1 or (name == "room_ch5_tenshu" and len(steps) < 5):
        bad.append("light: %d steps of a dawn, not %d or more" % (len(steps), 5 if name == "room_ch5_tenshu" else 2))
    for step in steps:
        for key, value in light[step].items():
            fields = room_plan.DAWN.get(key, "none")
            if fields == "none":
                bad.append("light: %s cannot change '%s'; there are %s" % (step, key, ", ".join(sorted(room_plan.DAWN))))
            elif fields is None:
                bad += [] if isinstance(value, (int, float)) else ["light: %s: %s must be a number" % (step, key)]
            elif not isinstance(value, dict) or set(value) - fields:
                bad.append("light: %s: %s knows only %s" % (step, key, ", ".join(sorted(fields))))
            elif key in ("sky", "sun") and not (light.get(key) or preset.get(key)):
                bad.append("light: %s changes the %s, and this room has none" % (step, key))
        if not bad:
            at = room_plan.at_dawn(light, step)
            sky = dict(preset.get("sky") or {}, **(at.get("sky") or {}))
            bright = sky.get("nits", 0.0) * at.get("sky_scale", preset.get("sky_scale", 1.0))
            if sky and bright <= before:
                bad.append("light: the sky of %s gives no more light than the one before it" % step)
            before = bright
    return bad


MOMENTS = ("quiet", "open")             # what a room hears of the story besides the lines that are said in it (UHataRoomCues)


def said_in(context, name):
    """The ids of all lines of the talks that can come up in this room."""
    by_id, found = {line["id"]: line for line in data("narrative", "lines")}, set()
    for first, _, rooms, _, _ in context.talks:
        at = by_id[first] if name in rooms else None
        while at:
            found.add(at["id"])
            at = by_id.get(at.get("next"))
    return found


def check_moments(room, context):
    """People who come or change their place in the middle of the story, and the leaves of gates that they push open."""
    bad, people = [], room.get("people", [])
    moving = [(item["m"], item["swings"]) for item in room.get("things", []) if "swings" in item]
    waits = [("people[%d]: then" % number, item["then"]) for number, item in enumerate(people) if "then" in item] + [("%s: swings" % mesh, swings) for mesh, swings in moving]
    said = said_in(context, room["id"]) if waits else set()
    bad += ["%s waits for '%s', and that is neither %s nor a line that is said here" % (place, item.get("when"), " nor ".join(MOMENTS)) for place, item in waits if item.get("when") not in MOMENTS and item.get("when") not in said]
    bad += ["%s: swings needs when, by and perhaps seconds" % mesh for mesh, item in moving if set(item) - {"seconds"} != {"when", "by"} or not 2.0 <= item.get("seconds", 8.0) <= 20.0]
    bad += ["%s swings, so it cannot be a %s as well" % (item["m"], word) for item in room.get("things", []) if "swings" in item for word in ("post", "cover", "burns", "from", "until", "needs", "blocks") if word in item]
    for number, item in enumerate(people):
        place, then = "people[%d]" % number, item.get("then")
        if item.get("hidden") and then is None:
            bad.append("%s: he is hidden and never comes: then is missing" % place)
        if item.get("returns", 0) not in (0, 1, 2) or (item.get("returns") and (room["kind"] != "rest" or item.get("post"))):
            bad.append("%s: returns is 1 or 2, in a place of rest, and he may not be there, so he has no post" % place)
        if then is None:
            continue
        bad += ["%s: then knows no '%s'" % (place, key) for key in then if key not in ("when", "at", "z", "face", "does", "post", "pushes", "note")]
        bad += ["%s: there is no loop '%s'" % (place, then[key]) for key in ("does", "pushes") if key in then and then[key] not in context.clips]
        if item.get("alarm") or item.get("does") == "gunner":
            bad.append("%s: whoever goes somewhere else hears neither the alarm nor a lane" % place)
        if len(then.get("at", [])) not in (2, 3):
            bad.append("%s: then: at needs [x, y] or [x, y, z above ground]" % place)
        elif not then.get("post") and room_plan.inside(room["walk"], *then["at"][:2]):
            bad.append("%s: one walks through him where he goes; give him a post there" % place)
        if "pushes" in then and not moving:
            bad.append("%s: he pushes, and nothing swings" % place)
    return bad


def check_people(room, context):
    """Those who only belong to the picture: known bodies and clips, a gunner at his lane, no two of one body side by side, and nobody whom one could walk through."""
    bad, people = [], room.get("people", [])
    lanes = [p["at"] for p in room["markers"].get("points", []) if p.get("id") == "lane" and p.get("order", 0) % 2 == 0]
    for number, item in enumerate(people):
        place, at = "people[%d]" % number, item.get("at", [])
        bad += ["%s: unknown field '%s'" % (place, key) for key in item if key not in ("who", "does", "at", "z", "face", "s", "post", "alarm", "needs", "blocks", "then", "hidden", "returns", "holds", "left", "note")]
        if room_plan.body(item.get("who"))[0] not in context.cast:
            bad.append("%s: the cast has no body '%s'" % (place, item.get("who")))
        if item.get("does") != "gunner" and item.get("does") not in context.clips:
            bad.append("%s: there is no clip '%s'" % (place, item.get("does")))
        if "alarm" in item and (item["alarm"] not in context.clips or item["alarm"] in room_plan.room_clips() or item.get("does") == "gunner"):
            bad.append("%s: alarm '%s' is no clip of the fighters, or he is a gunner" % (place, item["alarm"]))
        bad += ["%s: no line of the story sets '%s'" % (place, flag) for flag in item.get("needs", []) + item.get("blocks", []) if flag not in context.flags]
        if item.get("post") and (item.get("needs") or item.get("blocks")):
            bad.append("%s: he comes and goes with the story, so he can be no obstacle: no post" % place)
        for held in filter(None, (item.get("holds"), item.get("left"))):
            try:
                context.library.full(held)
            except KeyError as error:
                bad.append("%s: %s" % (place, error.args[0]))
        if len(at) not in (2, 3):
            bad.append("%s: at needs [x, y] or [x, y, z above ground]" % place)
            continue
        if item.get("does") == "gunner" and not any(math.dist(at[:2], lane) < 2.5 for lane in lanes):
            bad.append("%s: a gunner stands within 2.5 m of the first end of a lane, or he never hears that it is fired" % place)
        if not item.get("post") and not item.get("hidden") and room_plan.inside(room["walk"], *at[:2]) and item.get("z", 0.0) + sum(at[2:]) < 1.0:
            bad.append("%s: one walks through him; give him a post" % place)
        if item.get("hidden"):
            continue
        never = lambda one, two: set(one.get("needs", [])) & set(two.get("blocks", []))                       # these two are never there at the same time
        others = sorted((math.dist(at[:2], other["at"][:2]), k) for k, other in enumerate(people) if k != number and len(other.get("at", [])) >= 2 and not never(item, other) and not never(other, item))
        if others and room_plan.body(people[others[0][1]].get("who")) == room_plan.body(item.get("who")):
            bad.append("%s: the man next to him is his twin" % place)
    later = [(number, room_plan.body(item.get("who")), item["then"]["at"][:2] if len(item.get("then", {}).get("at", [])) >= 2 else item.get("at", [])[:2]) for number, item in enumerate(people)]
    for number, who, at in later if any("then" in item for item in people) else []:
        near = sorted((math.dist(at, there), other) for k, other, there in later if k != number and len(there) == 2 and len(at) == 2)
        if near and near[0][1] == who:
            bad.append("people[%d]: at the end the man next to him is his twin" % number)
    return bad + check_moments(room, context)


def boxes(plan, late=False):
    """Turned boxes around the solid parts, as (x, y, yaw, centre, half size, bottom, top). late: with the people where they are at the end."""
    out = []
    for part in plan.parts:
        if not part["solid"] or any(word in part["mesh"] for word in OPEN_MESHES) or max(abs(part["rot"][0]), abs(part["rot"][2])) > 30:
            continue
        (cx, cy), (hx, hy) = plan.library.footprint(part["mesh"])
        entry, s = plan.library[part["mesh"]], part["s"]
        bottom = part["at"][2] + entry["low"][2] * s[2]
        if part["rail"] and abs(part["rot"][0]) > 2:              # the rail of a flight of stairs rises with it: short boxes one behind the other, each at its own height
            slant, step = math.radians(part["rot"][0]), hx * s[0] / 4
            for along in (cx * s[0] + step * (2 * k - 3) for k in range(4)):
                lift = bottom + along * math.sin(slant)
                out.append((part["at"][0], part["at"][1], part["rot"][1], along * math.cos(slant), cy * s[1], step, hy * s[1], lift, lift + entry["size"][2] * s[2], part["mesh"]))
            continue
        out.append((part["at"][0], part["at"][1], part["rot"][1], cx * s[0], cy * s[1], hx * s[0], hy * s[1], bottom, bottom + entry["size"][2] * s[2], part["mesh"]))
    out += [(x, y, 0.0, 0.0, 0.0, r, r, -1e3, 1e3, "pillar") for x, y, r in plan.room.get("roof", {}).get("pillars", [])]
    out += [(p["at"][0], p["at"][1], 0.0, 0.0, 0.0, p["post"], p["post"], p["at"][2], p["at"][2] + 1.7, "person") for p in (dict(q, **q["then"]) if late and q["then"] else q for q in plan.people) if p["post"] and (late or not (p["then"] or {}).get("hidden"))]
    for item in plan.room.get("houses", []):            # a closed house is one block; its inside is no pocket
        if not item.get("without"):
            layout = plan.library.layouts[item["layout"]]
            out.append((*item["at"], room_plan.yaw_of(item), 0.0, 0.0, max(p[1] for p in layout) / 2, max(p[2] for p in layout) / 2, plan.ground.height(*item["at"]), 1e3, "house"))
    return out


def inside_box(box, x, y, pad):
    u, v = room_plan.turned(x - box[0], y - box[1], -box[2])
    du, dv = max(0.0, abs(u - box[3]) - box[5]), max(0.0, abs(v - box[4]) - box[6])
    return math.hypot(du, dv) < pad


class Floor:
    """A quarter-metre grid of where the character can stand, from the ground and the boxes."""
    CELL = 0.3

    def __init__(self, plan, late=False):
        self.plan, self.room = plan, plan.room
        solid = boxes(plan, late)
        self.solid = solid
        near = {}
        for box in solid:
            r = math.hypot(box[5] + abs(box[3]), box[6] + abs(box[4])) + REACH
            for i in range(int((box[0] - r) // 2), int((box[0] + r) // 2) + 1):
                for j in range(int((box[1] - r) // 2), int((box[1] + r) // 2) + 1):
                    near.setdefault((i, j), []).append(box)
        walls = [self.room["walk"]] + self.room.get("block", [])
        self.height = {}
        xs, ys = [p[0] for p in self.room["walk"]], [p[1] for p in self.room["walk"]]
        for i in range(int(min(xs) / self.CELL) - 1, int(max(xs) / self.CELL) + 2):
            for j in range(int(min(ys) / self.CELL) - 1, int(max(ys) / self.CELL) + 2):
                x, y = i * self.CELL, j * self.CELL
                if not room_plan.inside(self.room["walk"], x, y) or any(room_plan.to_line(w, x, y, k == 0)[0] < REACH + 0.15 for k, w in enumerate(walls)):
                    continue
                if any(math.hypot(x - a, y - b) < r for a, b, r in plan.ground.holes):
                    continue
                z = plan.floor(x, y)
                # A box counts when it is higher than a step and starts below the head.
                if any(b[8] > z + STEP and b[7] < z + 1.7 and inside_box(b, x, y, REACH) for b in near.get((int(x // 2), int(y // 2)), ())):
                    continue
                self.height[(i, j)] = z

    def nearest(self, x, y, reach):
        best, cell = reach, None
        n = int(reach / self.CELL) + 1
        for i in range(round(x / self.CELL) - n, round(x / self.CELL) + n + 1):
            for j in range(round(y / self.CELL) - n, round(y / self.CELL) + n + 1):
                d = math.hypot(i * self.CELL - x, j * self.CELL - y)
                if (i, j) in self.height and d <= best:
                    best, cell = d, (i, j)
        return cell

    def flood(self, start):
        seen, todo = {start}, [start]
        while todo:
            i, j = todo.pop()
            for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                k = (i + di, j + dj)
                if k in self.height and k not in seen and abs(self.height[k] - self.height[(i, j)]) <= self.CELL * SLOPE:
                    seen.add(k)
                    todo.append(k)
        return seen


def lane(places, fight, wide=1.2):
    """The longest straight way over the fighting ground that is free on this breadth, from the cells (i, j) where one can stand: (metres, middle, yaw)."""
    (x, y, r), cell, best = fight, Floor.CELL, (0.0, (0.0, 0.0), 0)
    offsets, far = [wide * k / 4 for k in range(-2, 3)], int((r + 4.0) / cell)
    free = lambda px, py: all((round((px - o * s) / cell), round((py + o * c) / cell)) in places for o in offsets)
    for yaw in range(0, 180, 5):
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        for side in range(-int(r * 0.7 / cell), int(r * 0.7 / cell) + 1):
            run = 0
            for t in range(-far, far + 2):
                if t <= far and free(x - side * cell * s + t * cell * c, y + side * cell * c + t * cell * s):
                    run += 1
                    continue
                if run * cell > best[0]:
                    middle = (t - (run + 1) / 2) * cell
                    best = (run * cell, (x - side * cell * s + middle * c, y + side * cell * c + middle * s), yaw)
                run = 0
    return best


def check_lamps(room, plan, context):
    """A lamp that casts shadows inside a lantern whose paper casts one too: the lantern glows and everything around it stays black."""
    bad, lanterns = [], [p for p in plan.parts if p["shadow"] and LANTERN_PAPER & set(context.library[p["mesh"]]["materials"])]
    for number, lamp in enumerate(room.get("lamps", [])):
        if "wide" in lamp and (not isinstance(lamp["wide"], list) or len(lamp["wide"]) != 2 or min(lamp["wide"]) <= 0 or lamp.get("shadow", True)):
            bad.append("lamps[%d]: wide is [metres along x, metres along y] of a light that nobody sees, with \"shadow\": false" % number)
        x, y, z = lamp["at"][0], lamp["at"][1], plan.base(*lamp["at"][:2]) + (lamp["at"][2] if len(lamp["at"]) > 2 else 0.0)
        for p in lanterns if lamp.get("shadow", True) else []:
            (cx, cy), (hx, hy) = plan.library.footprint(p["mesh"])
            entry, s, (u, v) = plan.library[p["mesh"]], p["s"], room_plan.turned(x - p["at"][0], y - p["at"][1], -p["rot"][1])
            up = (z - p["at"][2]) / s[2] - entry["low"][2]
            if abs(u / s[0] - cx) < hx and abs(v / s[1] - cy) < hy and 0 < up < entry["size"][2]:
                bad.append("lamps[%d] burns inside %s, whose paper casts its shadow and keeps the light in: \"shadow\": false for one of the two" % (number, p["mesh"]))
    return bad


def check_marks(name, fight, markers, covers):
    """The points that the rules of chapter 4 look for, and how far they lie from each other. `covers` are the things with a "cover"."""
    bad, places = [], {}
    for p in markers.get("points", []):
        places.setdefault(p.get("id"), {})[p.get("order", 0)] = p["at"][:2]
    for what, count in POINTS.get(name, {}).items():
        if sorted(places.get(what, {})) != list(range(count)):
            bad.append("needs the points %s 0 to %d, not %s" % (what, count - 1, sorted(places.get(what, {})) or "none"))
    if bad:
        return bad
    apart = lambda a, b: math.dist(a[:2], b[:2])

    def all_within(what, middle, low, high):
        return ["%s %d is %.1f m from the %s, not %g to %g" % (what, k, apart(at, places[middle][0]), middle, low, high) for k, at in sorted(places[what].items()) if not low <= apart(at, places[middle][0]) <= high]
    if name == "room_ch4_ferry":
        bad += all_within("post", "boat", 4.0, 6.0)
    if name == "room_ch4_flag_field":
        bad += all_within("man", "banner", 2.5, 4.0)
        plant = places["plant"]
        bad += ["plant %d and %d are %.1f m apart, not 8" % (a, b, apart(plant[a], plant[b])) for a, b in ((0, 1), (0, 2), (1, 2)) if apart(plant[a], plant[b]) < 8.0]
        bad += ["plant %d is %.1f m from the edge of the ground, not 3" % (k, fight[2] - apart(at, fight)) for k, at in plant.items() if fight[2] - apart(at, fight) < 3.0]
        horses, carts = ([c for c in covers if c.get("tag") == tag] for tag in ("horse", "cart"))
        if len(horses) != 1 or horses[0]["cover"] != 0 or not 5.5 <= apart(horses[0]["at"], places["banner"][0]) <= 6.5:
            bad.append("needs one dead horse as a cover that nothing breaks, 6 m from the banner")
        if len(carts) != 2 or any(c["cover"] != 3 for c in carts):
            bad.append("needs two overturned carts as covers that three blows break")
    if name == "room_ch4_bamboo_line" and sum(c["cover"] == 3 for c in covers) < 4:
        bad.append("needs at least four bamboo shields as covers that three blows break")
    return bad


def check_fifth(room, plan):
    """What ARCHITECTURE.md 14.1 asks of single rooms of chapter 5, as far as marks and names can show it."""
    name, m, covers, bad, places = room["id"], room["markers"], plan.covers, [], {}
    for p in m.get("points", []):
        places.setdefault(p["id"], {})[p.get("order", 0)] = p
    at = lambda what, order=0: places[what][order]["at"][:2]
    pairs = lambda what: [(a, b, math.dist(at(what, a), at(what, b))) for a in sorted(places[what]) for b in sorted(places[what]) if a < b]
    edge = lambda p: room_plan.to_line(room["walk"], p[0], p[1], True)[0]
    x, y, r = room.get("fight", [0, 0, 0])
    if name in FIRM and sum(c[3] == 0 for c in covers) < FIRM[name]:
        bad.append("needs %d covers that nothing breaks, not %d" % (FIRM[name], sum(c[3] == 0 for c in covers)))
    if name == "room_ch5_two_armies":                 # nine men on the side from which he comes, none in another's arms
        sx, sy, _ = m["start"]
        far = math.dist((sx, sy), (x, y))
        ahead = lambda p: ((p[0] - sx) * (x - sx) + (p[1] - sy) * (y - sy)) / max(far, 0.1)
        bad += ["roster %d stands beyond the middle of the field, not on his own side" % k for k in sorted(places["roster"]) if ahead(at("roster", k)) > far]
        bad += ["roster %d and %d stand %.1f m apart, not 0.7" % one for one in pairs("roster") if one[2] < 0.7]
    if name == "room_ch5_bridge_assault":
        decks = [deck["area"] for deck in room.get("decks", [])]
        if not decks:
            bad.append("needs its bridge as a deck")
        for area in decks:
            wide = min(max(abs((q[0] - a[0]) * (b[1] - a[1]) - (q[1] - a[1]) * (b[0] - a[0])) / math.dist(a, b) for q in area) for a, b in zip(area, area[1:] + area[:1]))
            if wide < BRIDGE:
                bad.append("the bridge is %.1f m wide, not %.0f: two bamboo shields side by side fill it" % (wide, BRIDGE))
            bad += ["a cover stands on the bridge at (%.1f, %.1f); all of them belong to its two ends" % c[:2] for c in covers if room_plan.inside(area, c[0], c[1])]
    if name == "room_ch5_stone_steps":
        bad += ["%s: a slope and no steps" % p["mesh"] for p in plan.parts if p["solid"] and re.search("Stair|Steps", p["mesh"]) and room_plan.inside(room["walk"], *p["at"][:2])]
    if name == "room_ch5_torn_pages":
        bad += ["no open flame on this floor: %s" % kind for kind in ("fires", "embers") if room.get(kind)]
        bad += ["no open flame on this floor: %s" % mesh for mesh in sorted({p["mesh"] for p in plan.parts if any(word in p["mesh"] for word in OPEN_FLAMES)})]
    if name == "room_ch5_home":
        if "阿铃" not in {n["id"] for n in m.get("npcs", [])}:
            bad.append("needs an npc marker for 阿铃")
        bad += ["nobody fights and nothing is given here: no %s" % kind for kind in ("reward", "enemies") if m.get(kind)]
    if name == "room_ch5_stair_hall":
        height = {k: plan.floor(*at("stair", k)) for k in range(4)}
        low, high = (height[0] + height[2]) / 2, (height[1] + height[3]) / 2
        if not 0.3 < high - low <= 1.2 or abs(height[0] - height[2]) > 0.1 or abs(height[1] - height[3]) > 0.1:
            bad.append("two floors no more than 1.2 m apart, with the stairs 0 and 2 on the lower one and 1 and 3 on the upper one, not at %s m" % ", ".join("%.2f" % height[k] for k in range(4)))
        for foot, head in ((0, 1), (2, 3)):
            flight = next((deck for deck in room.get("decks", []) if isinstance(deck["z"], list) and max(math.dist(deck["along"][0], at("stair", foot)), math.dist(deck["along"][1], at("stair", head))) < 1.5), None)
            if not flight:
                bad.append("no stairs, a deck with two heights, lead from stair %d to stair %d" % (foot, head))
                continue
            (ax, ay), (bx, by) = flight["along"]
            run = math.dist((ax, ay), (bx, by))
            across = [((q[0] - ax) * (by - ay) - (q[1] - ay) * (bx - ax)) / run for q in flight["area"]]
            steep = math.degrees(math.atan2(flight["z"][1] - flight["z"][0], run))
            if max(across) - min(across) < STAIRS or steep > 30.0:
                bad.append("the stairs from %d to %d are %.1f m wide and %.0f degrees steep, not %.1f m and 30 degrees at most" % (foot, head, max(across) - min(across), steep, STAIRS))
        middle = (low + high) / 2
        bad += ["enemy %d begins on the %s floor; even orders belong on the lower one, odd ones on the upper" % (k, "upper" if plan.floor(*e[:2]) > middle else "lower") for k, e in enumerate(m.get("enemies", [])) if (plan.floor(*e[:2]) > middle) != bool(k % 2)]
        if not any(c[3] == 0 and plan.floor(c[0], c[1]) > middle for c in covers):
            bad.append("needs a cover on the upper floor that nothing breaks")
    if name == "room_ch5_tenshu":
        pillars = [c for c in covers if c[5] == "pillar"]
        if len(pillars) != 4 or any(c[3] != 0 or abs(c[2] - 0.5) > 0.01 for c in pillars):
            bad.append("needs four covers with the tag 'pillar', 0.5 m in radius, that nothing breaks")
        for c in pillars:
            far, turn = math.dist(c[:2], (x, y)), math.degrees(math.atan2(c[1] - y, c[0] - x)) % 90
            if not 5.5 <= far <= 6.5 or abs(turn - 45) > 10:
                bad.append("the pillar at (%.1f, %.1f) belongs on a diagonal, 5.5 to 6.5 m from the middle, not at %.1f m and %.0f degrees" % (*c[:2], far, turn))
            if edge(c) - c[2] < 3.0:
                bad.append("only %.1f m between the pillar at (%.1f, %.1f) and the wall, not 3" % (edge(c) - c[2], *c[:2]))
        bad += ["two pillars stand %.1f m apart, not 7" % math.dist(a[:2], b[:2]) for k, a in enumerate(pillars) for b in pillars[:k] if math.dist(a[:2], b[:2]) < 7.0]
        bad += ["window %d and %d are %.1f m apart, not 4" % one for one in pairs("window") if one[2] < 4.0]
        ends = max(pairs("window"), key=lambda one: one[2])
        if any(room_plan.to_line([at("window", ends[0]), at("window", ends[1])], *at("window", k))[0] > 1.5 for k in range(3)):
            bad.append("the three windows are in one wall")
        for k, p in sorted(places["window"].items()):
            way = math.radians(p.get("yaw", 0.0))
            if math.cos(way) * (x - p["at"][0]) + math.sin(way) * (y - p["at"][1]) < 0.7 * math.dist(p["at"][:2], (x, y)):
                bad.append("window %d: its yaw is the way in which they shoot, into the room" % k)
        bad += ["plant %d and %d are %.1f m apart, not 7" % one for one in pairs("plant") if one[2] < 7.0]
        bad += ["plant %d is %.1f m from the wall, not 4" % (k, edge(at("plant", k))) for k in sorted(places["plant"]) if edge(at("plant", k)) < 4.0]
        bad += ["plant %d is %.1f m from a pillar, not 2" % (k, min(math.dist(at("plant", k), c[:2]) for c in pillars)) for k in sorted(places["plant"]) if pillars and min(math.dist(at("plant", k), c[:2]) for c in pillars) < 2.0]
        bad += ["attendant %d comes in %.1f m from the wall: his place is the side door" % (k, edge(at("attendant", k))) for k in sorted(places["attendant"]) if edge(at("attendant", k)) > 2.5]
        if math.dist(at("attendant", 0), at("attendant", 1)) < r:
            bad.append("the attendants come in at both sides, not %.1f m from each other" % math.dist(at("attendant", 0), at("attendant", 1)))
        if not any(n["id"] == "阿铃" and math.dist(n["at"][:2], at("desk")) < 2.5 for n in m.get("npcs", [])):
            bad.append("needs an npc marker for 阿铃 across the desk")
    return bad


def check_rails(room, plan):
    """Rails stop a man and no shot. They carry the tag of the covers, so none may be taken for a cover."""
    bad, seen = [], set()
    for part in [p for p in plan.parts if p["rail"]]:
        top = (plan.library[part["mesh"]]["size"][2] + plan.library[part["mesh"]]["low"][2]) * part["s"][2]
        if not part["solid"] or part["cover"] or not RAIL - 0.15 <= top <= RAIL + 0.15:
            seen.add("%s: a rail is solid, %.1f m high and no cover" % (part["mesh"], RAIL))
        bad += ["the rail at (%.1f, %.1f) stands in the place of a cover" % part["at"][:2] for c in plan.covers if math.dist(c[:2], part["at"][:2]) < 0.6]
    bad += ["%s is either a rail or a post" % item["m"] for item in room.get("things", []) if item.get("rail") and item.get("post")]
    return sorted(seen) + bad


def check_joints(plan):
    """The walls of the keep leave 20 cm at each end for a post. Without it there is a hole in the corner, and light from outside falls through."""
    posts = [(*p["at"], p["at"][2] + POST_HIGH * p["s"][2]) for p in plan.parts if any(word in p["mesh"] for word in ("KeepPost_", "KeepGreatPost_"))]
    bad = []
    for part in [p for p in plan.parts if any(word in p["mesh"] for word in JOINTED)]:
        entry, turn = plan.library[part["mesh"]], math.radians(part["rot"][1])
        for along in (0.0, (entry["size"][0] + 2 * entry["low"][0]) * part["s"][0]):
            x, y, z = part["at"][0] + along * math.cos(turn), part["at"][1] + along * math.sin(turn), part["at"][2]
            if not any(math.hypot(x - a, y - b) < 0.16 and low - 0.6 <= z <= high for a, b, low, high in posts):
                bad.append("%s needs a post at its end (%.1f, %.1f), there is a hole" % (part["mesh"], x, y))
    return sorted(set(bad))


def holes(places, step):
    """Places [(x, y), ...] of a grid, put together to holes: [(square metres, x from, x to, y from, y to), ...], the largest first."""
    left, found = {(round(x / step), round(y / step)) for x, y in places}, []
    while left:
        todo = [left.pop()]
        hole = list(todo)
        while todo:
            i, j = todo.pop()
            for k in [(i + a, j + b) for a in (-1, 0, 1) for b in (-1, 0, 1)]:
                if k in left:
                    left.remove(k)
                    todo.append(k)
                    hole.append(k)
        found.append((len(hole) * step * step, *(end(k[axis] for k in hole) * step for axis in (0, 1) for end in (min, max))))
    return sorted(found, reverse=True)


def check_boards(room, plan):
    """Indoors one walks on decks, and a deck is only a number: without a piece of a floor on it one sees the ground of the country and walks over it in the air. The same for the ceiling: where one is
    missing the sky looks in. Judged on the whole walk area, also where a rail or a wall keeps him away, because he sees that as well. Where more than a tenth of the
    ceiling is gone it has fallen in, and that is meant so: room_ch5_ledger_ruin."""
    if not room.get("indoors"):
        return []
    lying, above = [], []
    for part in plan.parts:
        if "story" in part or "chapters" in part:
            continue
        (cx, cy), (hx, hy) = plan.library.footprint(part["mesh"])
        entry, s, turn = plan.library[part["mesh"]], part["s"], math.radians(part["rot"][1])
        low = part["at"][2] + entry["low"][2] * s[2]
        top, steps = low + entry["size"][2] * s[2], any(word in part["mesh"] for word in ("Stair", "Ramp", "Steps"))
        box = (part["at"][0], part["at"][1], math.cos(turn), math.sin(turn), cx * s[0], cy * s[1], hx * s[0] + 0.02, hy * s[1] + 0.02, low, top, steps)
        if "Ceiling" in part["mesh"]:
            above.append(box)
        elif part["solid"] and not part["rail"] and max(abs(part["rot"][0]), abs(part["rot"][2])) < 30:
            lying.append(box)

    def over(box, x, y):
        dx, dy = x - box[0], y - box[1]
        return abs(dx * box[2] + dy * box[3] - box[4]) <= box[6] and abs(dy * box[2] - dx * box[3] - box[5]) <= box[7]

    bare, open_, places = [], [], 0
    xs, ys = [p[0] for p in room["walk"]], [p[1] for p in room["walk"]]
    for i in range(math.ceil(min(xs) / BOARDS), int(max(xs) / BOARDS) + 1):
        for j in range(math.ceil(min(ys) / BOARDS), int(max(ys) / BOARDS) + 1):
            x, y = i * BOARDS, j * BOARDS
            if not room_plan.inside(room["walk"], x, y):
                continue
            z, places = plan.floor(x, y), places + 1
            if abs(plan.ground.height(x, y) - z) > 0.05 and not any((b[8] - 0.35 <= z <= b[9] + 0.35 if b[10] else abs(b[9] - z) <= 0.12) and over(b, x, y) for b in lying):
                bare.append((x, y))
            if above and not any(b[8] > z + 2.0 and over(b, x, y) for b in above):
                open_.append((x, y))
    return ["%s at x %.1f to %.1f, y %.1f to %.1f, %.1f square metres" % (what, x0, x1, y0, y1, size) for what, where in (("no floor lies", bare), ("no ceiling hangs", open_ if len(open_) <= places / 10 else [])) for size, x0, x1, y0, y1 in holes(where, BOARDS) if size >= GAP]


def check_morning(room, light):
    """What the lamps and the panes give to the middle of the fight at each step of the dawn, as the eye sees it that has got used to the step: it must never grow darker while the morning comes. Straight light only, nothing in between."""
    steps, (x, y), high = room_plan.dawn_steps(light), room.get("fight", [0, 0])[:2], 1.0
    if not steps:
        return []

    def sheet(at, size, yaw, pitch):
        """How much light a face of one candela for each square metre gives to a level place in the middle, cut into pieces of a metre at most, for it may hang nearer than it is wide."""
        wide, tall = (max(1, math.ceil(v)) for v in size)
        way, down = math.radians(yaw), math.radians(pitch)
        front = (math.cos(way) * math.cos(down), math.sin(way) * math.cos(down), math.sin(down))
        side, up, given = (-math.sin(way), math.cos(way), 0.0), (-math.cos(way) * math.sin(down), -math.sin(way) * math.sin(down), math.cos(down)), 0.0
        for a in range(wide):
            for b in range(tall):
                u, w = ((a + 0.5) / wide - 0.5) * size[0], ((b + 0.5) / tall - 0.5) * size[1]
                d = [at[k] + side[k] * u + up[k] * w - (x, y, high)[k] for k in range(3)]
                far = math.sqrt(sum(v * v for v in d))
                given += max(0.0, -sum(d[k] * front[k] for k in range(3)) / far) * max(0.0, d[2] / far) / far ** 2
        return given * size[0] * size[1] / wide / tall

    lamps, day = 0.0, 0.0
    for lamp in room.get("lamps", []):
        d = [lamp["at"][0] - x, lamp["at"][1] - y, lamp["at"][2] - high]
        far = math.sqrt(sum(v * v for v in d))
        if d[2] > 0 and far < lamp.get("reach", 10.0):
            lamps += lamp["lumens"] * (sheet(lamp["at"], lamp["wide"][::-1], 0.0, -90.0) / math.pi / lamp["wide"][0] / lamp["wide"][1] if "wide" in lamp else d[2] / far ** 3 / (4 * math.pi))
    for pane in room.get("panes", []):
        if math.dist(pane["at"], (x, y, high)) < pane.get("reach", 20.0):
            day += pane.get("share", 0.3) * sheet(pane["at"], pane["size"], pane["yaw"], pane.get("pitch", 0.0))
    seen = []
    for step in steps:
        at = room_plan.at_dawn(light, step)
        seen.append((lamps * at.get("lamps", 1.0) + day * (at.get("sky") or {}).get("nits", 0.0)) / 2 ** at.get("ev", 0.0))
    return ["light: in the middle of the room %s is darker to the eye than %s (%.2f after %.2f): the lamps go down, or the eye gets used to more, before the day comes in" % (b, a, q, p) for a, b, p, q in zip(steps, steps[1:], seen, seen[1:]) if q < p]


def check_floors(room, floor, seen, start):
    """What only the walk over the floor can show in chapter 5: a whole circle in the middle, a gentle slope, no edge to fall from, no blade through a rail, and room for the men who come running."""
    name, bad, cell = room["id"], [], floor.CELL
    near = sum(math.hypot(i * cell - start[0], j * cell - start[1]) < 6.0 for i, j in seen) * cell * cell
    if near < HELP:
        bad.append("only %.0f square metres within 6 m of the start can be walked on, not %.0f: the men who come when he calls need them" % (near, HELP))
    if name in ("room_ch5_two_armies", "room_ch5_tenshu"):
        n, (a, b) = int(CIRCLE / cell), (round(room["fight"][0] / cell), round(room["fight"][1] / cell))
        ring = [(a + i, b + j) for i in range(-n, n + 1) for j in range(-n, n + 1) if math.hypot(i, j) * cell <= CIRCLE]
        there = [floor.height[k] for k in ring if k in seen]
        if len(there) < CHOICE * len(ring) or max(there) - min(there) > 2 * LEVEL:
            bad.append("the middle must be free and level over %.0f m; one can stand on %.0f %% of it" % (2 * CIRCLE, 100 * len(there) / len(ring)))
    if name == "room_ch5_stone_steps":
        steep = max(((abs(floor.height[k] - floor.height[other]) / (3 * cell), k) for k in seen for other in ((k[0] + 3, k[1]), (k[0], k[1] + 3)) if other in seen), default=(0.0, (0, 0)))
        if steep[0] > math.tan(math.radians(12.5)):
            bad.append("the slope is %.0f degrees at (%.1f, %.1f), not 12" % (math.degrees(math.atan(steep[0])), steep[1][0] * cell, steep[1][1] * cell))
    if len(room.get("decks", [])) > 1:
        falls = [k for k in floor.height for other in ((k[0] + 1, k[1]), (k[0], k[1] + 1)) if other in floor.height and abs(floor.height[k] - floor.height[other]) > STEP]
        if falls:
            bad.append("one falls from one floor to the other at %d places, for example at (%.1f, %.1f): a rail is missing" % (len(falls), falls[len(falls) // 2][0] * cell, falls[len(falls) // 2][1] * cell))
    if name == "room_ch5_stair_hall":
        n, flights = int(BLADE / cell) + 1, [deck["area"] for deck in room["decks"] if isinstance(deck["z"], list)]
        upon = lambda x, y: any(room_plan.inside(area, x, y) for area in flights)
        # A blow along a flight of stairs is a fight on the stairs. Every other one goes over the edge, and no rail and no well stops it.
        level = {k for k in seen if not upon(k[0] * cell, k[1] * cell)}
        ring = [(i, j) for i in range(-n, n + 1) for j in range(-n, n + 1) if math.hypot(i, j) * cell < BLADE]
        over = lambda a, b: not any(upon((a[0] + (b[0] - a[0]) * k / 8) * cell, (a[1] + (b[1] - a[1]) * k / 8) * cell) for k in range(1, 8))
        across = [(math.hypot(i, j) * cell, k) for k in level for i, j in ring if (k[0] + i, k[1] + j) in level and floor.height[(k[0] + i, k[1] + j)] - floor.height[k] > STEP and over(k, (k[0] + i, k[1] + j))]
        if across:
            near, k = min(across)
            bad.append("two men on two floors can strike each other over the edge, from %.1f m, at (%.1f, %.1f) and %d other places: keep them %.1f m apart with a wider well or something that stands at the rail" % (near, k[0] * cell, k[1] * cell, len({p for _, p in across}) - 1, BLADE))
    return bad


def banner_places(floor, seen):
    """Where a banner can be planted so that its whole circle lies on level ground: the cells of its pole."""
    cell, n = floor.CELL, int(CIRCLE / floor.CELL)
    ring = [(i, j) for i in range(-n, n + 1) for j in range(-n, n + 1) if math.hypot(i, j) * cell <= CIRCLE]
    found = []
    for a, b in sorted(c for c in seen if c[0] % 2 == 0 and c[1] % 2 == 0):
        z = floor.height[(a, b)]
        there = [floor.height[(a + i, b + j)] for i, j in ring if (a + i, b + j) in seen]
        if len(there) >= CHOICE * len(ring) and max(abs(h - z) for h in there) <= LEVEL:
            found.append((a * cell, b * cell))
    return found


def check_places(room, context):
    bad, m, kind = [], room["markers"], room["kind"]
    plan = room_plan.Plan(room, context.library)
    # The builder skips a change of a material that a mesh does not have. That is right for a set, which hands its "mats" to all it holds; but if nothing in the room has it, the name is wrong.
    meshes = {p["mesh"] for p in plan.parts} | {context.library.full(m) for item in room.get("plants", []) for m in (item["m"] if isinstance(item["m"], list) else [item["m"]])}
    there = {material for mesh in meshes for material in context.library[mesh]["materials"]}
    asked = {old for p in plan.parts for old in p["mats"] or {}} | {old for item in room.get("plants", []) for old in item.get("mats", {})}
    bad += ["mats: no mesh of the room has the material '%s'" % old for old in sorted(asked - there)]
    bad += check_lamps(room, plan, context)
    walk = room["walk"]
    if max(max(abs(p[0]), abs(p[1])) for p in walk) > room_plan.INNER - 6:
        bad.append("the walk area comes closer than 6 m to the edge of the finely meshed ground")
    fight, doors = room["kind"] in FIGHTS, m.get("doors", [])
    fight = fight and not (kind == "story" and context.rooms.get(room["id"], {}).get("threatBudget") == 0)        # the ledger house: a story beat in which nobody fights
    if len(m.get("start", [])) != 3:
        return bad + ["markers need one start [x, y, yaw]"]
    if fight and len(m.get("enemies", [])) < 6:
        bad.append("a room with a fight needs at least 6 enemy markers, not %d" % len(m.get("enemies", [])))
    late = fight and room["id"] > "room_ch4"               # from chapter 4 on: banners, and eight places, so that another order can be chosen without building the map again
    if late and 6 <= len(m.get("enemies", [])) < 8:
        bad.append("from chapter 4 on a room with a fight needs 8 enemy markers, not %d" % len(m["enemies"]))
    if not fight and m.get("enemies"):
        bad.append("a %s has no fight, so it needs no enemy markers" % kind)
    want = 0 if kind in NO_DOORS else 1 if kind in ("hub", "home") else 3
    if len(doors) != want:
        bad.append("needs %d doors, not %d" % (want, len(doors)))
    x0, y0, look = m["start"]
    side = [room_plan.turned(d[0] - x0, d[1] - y0, -look) for d in doors]
    bearing = [math.atan2(v, u) for u, v in side]
    if bearing != sorted(bearing):
        bad.append("doors must run from left to right as seen from the start")
    for a in range(len(doors)):
        for b in range(a):
            if math.hypot(doors[a][0] - doors[b][0], doors[a][1] - doors[b][1]) < 3.0:
                bad.append("doors %d and %d are less than 3 m apart" % (b, a))
    if sorted(c["id"] for c in m.get("clues", [])) != sorted(context.clues.get(room["id"], [])):
        bad.append("clues must be exactly %s" % (context.clues.get(room["id"], []) or "none"))
    bad += ["nobody called %s speaks in the narrative data" % n["id"] for n in m.get("npcs", []) if n["id"] not in context.speakers]
    bad += ["%s has no body in Content/Data/bodies" % n["id"] for n in m.get("npcs", []) if not any(name in n["id"] for name in context.bodies)]
    here = [talk for talk in context.talks if room["id"] in talk[2]]
    present = {n["id"] for n in m.get("npcs", [])}
    bad += ["%s speaks in %s and needs an npc marker" % (name, first) for first, who, _, _, _ in here for name in sorted(who - {HERO} - set(UNSEEN) - UNSEEN_IN.get(room["id"], set()) - present)]
    # A marker may also bear the id of a line in the middle of a talk, or that of the first one when somebody else stands in the room: the picture turns to it when that line is said.
    later = said_in(context, room["id"]) - {first for first, _, _, _, _ in here} | {first for first, who, _, _, _ in here if who & present or HERO not in who}
    shown = [l.get("id", "") for l in m.get("look", []) if l.get("id") not in later]
    alone = {first: clue for first, who, _, _, clue in here if who == {HERO}}
    unseen = {first for first, who, _, _, _ in here if HERO in who and not who - {HERO} - set(UNSEEN) - UNSEEN_IN.get(room["id"], set())}        # whoever answers him stands outside the picture
    bad += ["look: no talk of the hero alone starts with '%s' in this room" % name for name in shown if name and name not in alone and name not in unseen]
    # A talk about a clue happens at the clue.
    bad += ["%s needs a look marker at the thing it is about" % first for first, clue in alone.items() if first not in shown and "" not in shown and first not in fallen_lines() and not clue]
    bad += ["look %d: at must be [x, y, z above ground]" % k for k, l in enumerate(m.get("look", [])) if len(l["at"]) != 3]
    if fight and kind != "boss" and "reward" not in m:
        bad.append("a fight needs a place for the reward")
    if "listen" not in m:
        bad.append("needs a listen marker")
    if fight:
        x, y, r = room.get("fight", [0, 0, 0])
        if not 7.0 <= r <= 12.0:
            bad.append("the fighting ground must be 14 to 24 m across, not %.1f" % (2 * r))
        if abs(plan.floor(x, y)) > 1.0:
            bad.append("the floor of the fighting ground must be close to 0")
    if len(plan.posts) < (6 if fight else 0):
        bad.append("a fight needs at least 6 posts for cover, not %d" % len(plan.posts))
    slender = context.rooms.get(room["id"], {}).get("posts", 0)
    if sum(1 for p in plan.posts if p[3] <= 0.45 and math.hypot(p[0], p[1]) < 12) < slender:
        bad.append("this fight needs at least %d slender posts within 12 m" % slender)
    bad += ["points %d: '%s' is no purpose; there are %s" % (k, p.get("id"), ", ".join(room_plan.POINT_IDS)) for k, p in enumerate(m.get("points", [])) if p.get("id") not in room_plan.POINT_IDS]
    marks = check_marks(room["id"], room.get("fight", [0, 0, 0]), m, [t for t in room.get("things", []) if "cover" in t])
    bad += marks or check_fifth(room, plan)
    bad += check_rails(room, plan) + check_joints(plan) + check_boards(room, plan) + check_morning(room, room["light"])
    orders = [(p.get("id"), p.get("order", 0)) for p in m.get("points", [])]
    bad += ["two points are called %s %d" % one for one in sorted(set(orders), key=str) if orders.count(one) > 1]
    lanes = {order for name, order in orders if name == "lane"}
    bad += ["lane %d has only one end" % (order // 2) for order in sorted(lanes) if order ^ 1 not in lanes]
    # The rules ask the same question in the fight (HidingPlaces in AiShared.h): nobody hides behind a shelf that is not there.
    for p in [p for p in m.get("points", []) if p.get("id") == "hide_shelf"]:
        if not any(c[5] == "shelf" and math.hypot(c[0] - p["at"][0], c[1] - p["at"][1]) <= BEHIND for c in plan.covers):
            bad.append("point hide_shelf %d: no cover with the tag 'shelf' has its middle within %.0f m of it" % (p.get("order", 0), BEHIND))
    bad += ["%s: how many blows break it must be a whole number from 0 to 9" % item["m"] for item in room.get("things", []) if "cover" in item and item["cover"] not in range(10)]
    names = {(p.get("id"), p.get("order", 0)): p["at"] for p in m.get("points", [])}
    for item in [t for t in room.get("things", []) if "burns" in t]:
        point = names.get(tuple(item["burns"].get("point", ())))
        if point is None or item["burns"]["point"][0] != "stack":
            bad.append("%s burns when a 'stack' is lit, and there is no such point" % item["m"])
        elif math.dist(point[:2], item["at"][:2]) > 1.2:
            bad.append("%s burns %.1f m away from its stack" % (item["m"], math.dist(point[:2], item["at"][:2])))
        bad += ["%s: burns knows no '%s'" % (item["m"], key) for key in item["burns"] if key not in ("point", "size", "lumens", "smoke")]
        if "MI_StrawGold" not in context.library[item["m"]]["materials"][:1]:
            bad.append("%s has no straw that could burn" % item["m"])
    bad += ["%s is either a post or a cover" % item["m"] for item in room.get("things", []) if "cover" in item and item.get("post")]
    for item in [t for t in room.get("things", []) if "cover" in t]:
        entry, s = context.library[item["m"]], item.get("s", 1.0)
        middle = math.hypot(*(c * k for c, k in zip(context.library.footprint(item["m"])[0], s if isinstance(s, list) else [s, s])))
        if not item.get("solid", True) or not entry["hulls"]:
            bad.append("%s has nothing solid and cannot be a cover" % item["m"])
        if not 0.3 <= item.get("r", 1.0) <= 3.0:
            bad.append("%s: a cover is 0.3 to 3 m in radius, not %s" % (item["m"], item["r"]))
        if middle > 0.5:
            bad.append("%s: its middle lies %.1f m from its pivot, so the game would not find the mesh at the marker" % (item["m"], middle))
        if item["cover"] and item.get("tag", "bamboo") not in context.tags:
            bad.append("%s: Content/Data/combat/things.json knows no '%s'" % (item["m"], item.get("tag", "bamboo")))
    bad += ["%s: r and tag belong to a cover" % t["m"] for t in room.get("things", []) if ("r" in t or "tag" in t) and "cover" not in t]
    # Everything one has to stand on or walk to.
    spots = [("start", m["start"][:2], 0.0)] + [("enemy %d" % k, e[:2], 0.0) for k, e in enumerate(m.get("enemies", []))] + [("door %d" % k, d[:2], 0.0) for k, d in enumerate(doors)]
    spots += [("reward", m["reward"][:2], 0.0)] if "reward" in m else []
    spots += [("npc %s" % n["id"], n["at"][:2], n.get("r", 1.6)) for n in m.get("npcs", [])] + [("clue %s" % c["id"], c["at"][:2], c.get("r", 1.3)) for c in m.get("clues", [])]
    spots += [("point %s %d" % (p["id"], p.get("order", 0)), p["at"][:2], p.get("r", 1.6)) for p in m.get("points", []) if room_plan.POINT_IDS.get(p.get("id"))]
    for name, (x, y), reach in spots:
        if not room_plan.inside(walk, x, y):
            bad.append("%s lies outside the walk area" % name)
    if bad:
        return bad
    floor = Floor(plan)
    start = floor.nearest(x0, y0, 0.4)
    if start is None:
        return ["the start is blocked"]
    seen, high_start = floor.flood(start), floor.height[start]
    for name, (x, y), reach in spots:
        if not any(math.hypot(i * floor.CELL - x, j * floor.CELL - y) <= max(reach, 0.4) for i, j in seen):
            bad.append("%s at (%.1f, %.1f) cannot be reached from the start" % (name, x, y))
    if any("then" in item for item in room.get("people", [])):          # and when the people have gone to where they are at the end, he must still get to his reward and out
        after = Floor(plan, True)
        walked = after.flood(after.nearest(x0, y0, 0.4) or next(iter(after.height)))
        for name, (x, y), reach in spots:
            if name.startswith(("reward", "door")) and not any(math.hypot(i * floor.CELL - x, j * floor.CELL - y) <= 0.4 for i, j in walked):
                bad.append("%s at (%.1f, %.1f) cannot be reached when the people have gone to their second places" % (name, x, y))
    for k, e in enumerate(m.get("enemies", [])):
        if math.hypot(e[0] - x0, e[1] - y0) < 5.0:
            bad.append("enemy %d appears less than 5 m from the start" % k)
    if fight:
        x, y, r = room["fight"]
        cells = [(i, j) for i in range(int((x - r) / floor.CELL), int((x + r) / floor.CELL) + 1) for j in range(int((y - r) / floor.CELL), int((y + r) / floor.CELL) + 1) if math.hypot(i * floor.CELL - x, j * floor.CELL - y) < r]
        free = sum(c in seen for c in cells) / max(1, len(cells))
        if free < 0.42:
            bad.append("only %d%% of the fighting ground can be walked on" % (100 * free))
        # What the run data promises the enemies of this room (DESIGN.md 5.1).
        promised = context.rooms.get(room["id"], {}).get("ground", [])
        if "lane" in promised:
            long, (mx, my), yaw = lane(seen, (x, y, r))
            if long < LANE:
                bad.append("the run data says lane, but the longest straight way is %.1f m, not %.0f, at (%.1f, %.1f) along %d degrees" % (long, LANE, mx, my, yaw))
        circles = banner_places(floor, seen) if late else []
        if late and not any(math.dist(a, b) >= CIRCLE for a in circles for b in circles):
            bad.append("a banner wants two places at least %.1f m apart whose whole circle lies on level ground, and there %s" % (CIRCLE, "is only one, near (%.1f, %.1f)" % circles[len(circles) // 2] if circles else "is none"))
        firm = [c for c in plan.covers if c[3] == 0 and math.hypot(c[0] - x, c[1] - y) < r + 1.0]
        if "cover" in promised and len(firm) < COVERS:
            bad.append("the run data says cover, but only %d covers that nothing breaks stand on the fighting ground, not %d" % (len(firm), COVERS))
        if room["id"] > "room_ch5":
            bad += check_floors(room, floor, seen, (x0, y0))
        if "hide" in promised and not any(p.get("id") in ("hide", "hide_shelf") for p in m.get("points", [])):
            bad.append("the run data says hide, but there is no point 'hide' or 'hide_shelf' where anybody could")
    pockets = sum(1 for k, z in floor.height.items() if k not in seen and z > high_start - 1.5)          # the bottom of a well is nobody's floor
    if pockets * floor.CELL ** 2 > 12.0:
        bad.append("%.0f square metres inside the walk area cannot be reached" % (pockets * floor.CELL ** 2))
    for name, shot in room["shots"].items():
        if name != "wide" and not room_plan.inside(walk, *shot[:2]):
            bad.append("the '%s' picture stands outside the walk area" % name)
    if "game" not in room["shots"] or "wide" not in room["shots"]:
        bad.append("shots need 'game' and 'wide'")
    return bad


def check_room(room, context):
    try:
        return check_names(room, context) or check_places(room, context)
    except (KeyError, TypeError, ValueError, IndexError) as error:
        return ["cannot be read: %s %s" % (type(error).__name__, error)]


def run_plain(names):
    context, failed, seen = Context(), 0, set()
    for path in room_plan.chosen_files(names):
        try:
            room = room_plan.load(path)
        except ValueError as error:
            print("FAIL %s: %s" % (path.name, error))
            failed += 1
            continue
        seen.add(room.get("id"))
        problems = check_room(room, context) + ([] if path.stem == room.get("id") else ["the file must be called %s.json" % room.get("id")])
        failed += bool(problems)
        print("%s %s" % ("FAIL" if problems else "ok  ", path.name) + "".join("\n       " + p for p in problems))
    missing = [] if names else sorted(set(context.kinds) - seen)
    # A chapter nobody has begun to build is not a fault: the finished game leaves it out (HataData.cpp). One that has a single room must have all.
    chapter = lambda name: name.split("_")[1] if name.startswith("room_") else name
    begun = {chapter(name) for name in seen}
    waiting = [name for name in missing if chapter(name) not in begun]
    missing = [name for name in missing if name not in waiting]
    for name in sorted({chapter(name) for name in waiting}):
        print("WAIT %s: none of its %d rooms has a file yet; the finished game leaves the chapter out" % (name, sum(chapter(w) == name for w in waiting)))
    if missing:
        print("FAIL missing: " + ", ".join(missing))
    print("%d rooms checked, %d with problems" % (len(seen), failed + len(missing)))
    return 1 if failed or missing else 0


def fifth_cases():
    """What chapter 5 adds, on plans of its own because not all of its rooms need be there: (what was changed, what the check says, a word that it must say or nothing)."""
    out = []

    def sketch(name, covers=(), parts=(), **fields):
        """As much of a plan as check_fifth and check_rails ask for."""
        room = dict({"id": name, "walk": [[-11, -11], [11, -11], [11, 11], [-11, 11]], "fight": [0, 0, 11]}, **fields)
        ground = types.SimpleNamespace(height=lambda x, y: 0.0)
        plan = types.SimpleNamespace(room=room, ground=ground, covers=list(covers), parts=list(parts))
        plan.floor = lambda x, y: room_plan.Plan.floor(plan, x, y)
        return room, plan

    def points(**places):
        return [dict({"id": what, "order": k, "at": at[:2]}, **({"yaw": at[2]} if len(at) > 2 else {})) for what, all_of_them in places.items() for k, at in enumerate(all_of_them)]

    def ask(what, word, name, covers=(), parts=(), points_=(), start=(-9, 0, 0), more=None, **fields):
        room, plan = sketch(name, covers, parts, markers=dict({"start": list(start), "points": list(points_)}, **(more or {})), **fields)
        out.append(("%s, %s" % (name, what), check_fifth(room, plan), word))

    pillar = lambda x, y, r=0.5, blows=0: (x, y, r, blows, 0.0, "pillar")
    four = [pillar(x, y) for x in (-4.24, 4.24) for y in (-4.24, 4.24)]
    keep = dict(window=[[-4.6, 9.9, -65], [0, 10.9, -90], [4.6, 9.9, -115]], plant=[[0, 4.2], [-3.64, -2.1], [3.64, -2.1]], attendant=[[10, -2.5], [-10, -2.5]], desk=[[2.5, 0]])
    alin = {"npcs": [{"id": "阿铃", "at": [3.5, 0]}]}
    tenshu = lambda what, word, covers=four, more=alin, **other: ask(what, word, "room_ch5_tenshu", covers, points_=points(**dict(keep, **other)), more=more)
    tenshu("as measured", "")
    tenshu("three pillars", "four covers with the tag", covers=four[:3])
    tenshu("a pillar that breaks", "four covers with the tag", covers=four[:3] + [pillar(4.24, 4.24, 0.5, 3)])
    tenshu("a pillar too near", "belongs on a diagonal", covers=four[:3] + [pillar(3.6, 3.6)])
    tenshu("a pillar off the diagonal", "belongs on a diagonal", covers=four[:3] + [pillar(5.9, 1.0)])
    tenshu("two pillars together", "two pillars stand", covers=four[:2] + [pillar(4.24, 4.24), pillar(4.24, 1.0)])
    tenshu("a pillar at the wall", "between the pillar", covers=four[:3] + [pillar(8.0, 8.0)])
    tenshu("two windows side by side", "window 0 and 1", window=[[-3.0, 10.0, -65], [0, 10.9, -90], [4.6, 9.9, -115]])
    tenshu("a window in another wall", "in one wall", window=[[-10.5, 0.0, 0], [0, 10.9, -90], [4.6, 9.9, -115]])
    tenshu("a window that shoots outward", "its yaw is", window=[[-4.6, 9.9, -65], [0, 10.9, 90], [4.6, 9.9, -115]])
    tenshu("two places for the banner", "plant 0 and 1", plant=[[0, 1.0], [-3.64, -2.1], [3.64, -2.1]])
    tenshu("a banner at the wall", "from the wall, not 4", plant=[[0, 8.0], [-3.64, -2.1], [3.64, -2.1]])
    tenshu("a banner at a pillar", "from a pillar, not 2", plant=[[0, 4.2], [-3.64, -3.2], [3.64, -2.1]])
    tenshu("an attendant in the middle", "his place is the side door", attendant=[[6, -2.5], [-10, -2.5]])
    tenshu("both attendants on one side", "come in at both sides", attendant=[[10, -2.5], [10, 2.5]])
    tenshu("nobody at the desk", "across the desk", more={"npcs": []})

    row = [[-6, 1.0 * k - 4] for k in range(9)]
    ask("as wished", "", "room_ch5_two_armies", points_=points(roster=row))
    ask("one among the enemies", "beyond the middle", "room_ch5_two_armies", points_=points(roster=row[:8] + [[4, 0]]))
    ask("two in one place", "roster 7 and 8", "room_ch5_two_armies", points_=points(roster=row[:8] + [[-6, 3.3]]))

    bridge = [{"area": [[-9, -2.2], [9, -2.2], [9, 2.2], [-9, 2.2]], "z": 0.0}]
    ask("as wished", "", "room_ch5_bridge_assault", [pillar(-10.4, 2)], decks=bridge)
    ask("no bridge", "as a deck", "room_ch5_bridge_assault")
    ask("a narrow one", "the bridge is 3.0 m", "room_ch5_bridge_assault", decks=[{"area": [[-9, -1.5], [9, -1.5], [9, 1.5], [-9, 1.5]], "z": 0.0}])
    ask("a cover on it", "a cover stands on the bridge", "room_ch5_bridge_assault", [pillar(0, 1)], decks=bridge)

    part = lambda mesh, at=(0, 0, 0), **more: dict({"mesh": mesh, "at": at, "rot": (0, 0, 0), "s": [1.0, 1.0, 1.0], "solid": True, "cover": False, "rail": False}, **more)
    ask("a slope", "", "room_ch5_stone_steps", parts=[part("SM_Stone_A")])
    ask("a flight of steps", "a slope and no steps", "room_ch5_stone_steps", parts=[part("SM_RoomKeepStair_A")])
    ask("a lamp of paper", "", "room_ch5_torn_pages", parts=[part("SM_Andon_A")])
    ask("a lamp stand", "no open flame", "room_ch5_torn_pages", parts=[part("SM_RoomKeepLampStand_A")])
    ask("a fire", "no open flame", "room_ch5_torn_pages", fires=[{"at": [0, 0], "lumens": 0}])
    ask("three covers", "needs 4 covers", "room_ch5_inner_bailey", [pillar(k, 0) for k in range(3)])
    ask("four covers", "", "room_ch5_inner_bailey", [pillar(k, 0) for k in range(4)])
    ask("she is there", "", "room_ch5_home", more={"npcs": [{"id": "阿铃", "at": [0, 0]}]})
    ask("she is not", "needs an npc marker for 阿铃", "room_ch5_home", more={"npcs": []})
    ask("a reward", "no reward", "room_ch5_home", more={"npcs": [{"id": "阿铃", "at": [0, 0]}], "reward": [0, 0]})

    flight = lambda y, wide=2.8, run=2.6, high=1.2: {"area": [[-run / 2, y - wide / 2], [run / 2, y - wide / 2], [run / 2, y + wide / 2], [-run / 2, y + wide / 2]], "z": [0.0, high], "along": [[-run / 2, y], [run / 2, y]]}
    floors = lambda high=1.2: [{"area": [[0, -11], [11, -11], [11, 11], [0, 11]], "z": high}, {"area": [[-11, -11], [0, -11], [0, 11], [-11, 11]], "z": 0.0}]
    ends = dict(stair=[[-2, -6], [2, -6], [-2, 6], [2, 6]])
    men = {"enemies": [[-5, 0, 0], [5, 0, 0], [-5, 3, 0], [5, 3, 0]]}
    hall = lambda what, word, decks, more=men, covers=(pillar(6, 2),), stair=ends: ask(what, word, "room_ch5_stair_hall", covers, points_=points(**stair), more=more, decks=decks)
    hall("as wished", "", [flight(-6), flight(6)] + floors())
    hall("floors too far apart", "no more than 1.2 m apart", [flight(-6, high=1.5, run=3.0), flight(6, high=1.5, run=3.0)] + floors(1.5))
    hall("a flight without a deck", "no stairs", [flight(-6)] + floors())
    hall("narrow stairs", "2.0 m wide", [flight(-6), flight(6, wide=2.0)] + floors())
    hall("steep stairs", "39 degrees", [flight(-6), flight(6, run=1.5)] + floors())
    hall("an odd man below", "enemy 1 begins on the lower", [flight(-6), flight(6)] + floors(), {"enemies": [[-5, 0, 0], [-5, 3, 0]]})
    hall("no cover above", "a cover on the upper floor", [flight(-6), flight(6)] + floors(), covers=(pillar(-6, 2),))
    hall("the stairs the wrong way round", "no more than 1.2 m apart", [flight(-6), flight(6)] + floors(), stair=dict(stair=[[2, -6], [-2, -6], [-2, 6], [2, 6]]))

    def rail(what, word, covers=(), low=0.0, things=(), **other):
        room, plan = sketch("room_ch5_stair_hall", covers, [part("SM_RoomKeepRail_A", (0, 3, 1.2), **dict({"rail": True}, **other))], things=list(things))
        plan.library = {"SM_RoomKeepRail_A": {"size": [2.0, 0.12, 0.9], "low": [-1.0, -0.06, low]}}
        out.append(("a rail, " + what, check_rails(room, plan), word))
        return plan
    slanted = types.SimpleNamespace(parts=[part("SM_RoomKeepRail_A", (0, 0, 0), rail=True, rot=(30, 0, 0))], room={}, people=[])
    slanted.library = type("Pieces", (dict,), {"footprint": lambda self, name: ((1.0, 0.0), (1.0, 0.05))})({"SM_RoomKeepRail_A": {"size": [2.0, 0.1, 0.9], "low": [0.0, -0.05, 0.0]}})
    tops = [round(box[8], 2) for box in boxes(slanted)]
    out.append(("a rail beside stairs rises with them, not %s" % tops, [] if len(tops) == 4 and tops == sorted(tops) and tops[-1] - tops[0] > 0.7 else ["it does not"], ""))
    pieces = {"SM_RoomKeepWall_A": {"size": [1.8, 0.132, 2.481], "low": [0.1, -0.066, -0.061]}}
    corner = [part("SM_RoomKeepWall_A", (0, 0, 0)), part("SM_RoomKeepWall_A", (2, 0, 0), rot=(0, 90, 0))]
    for what, at, word in (("a post at every end", [(0, 0, 0), (2, 0, 0), (2, 2, 0)], ""), ("no post in the corner", [(0, 0, 0), (2, 2, 0)], "end (2.0, 0.0)"), ("the post of the floor below", [(0, 0, 0), (2, 2, 0), (2, 0, -4.12)], "end (2.0, 0.0)")):
        out.append(("two walls, " + what, check_joints(types.SimpleNamespace(parts=corner + [part("SM_RoomKeepPost_A", a) for a in at], library=pieces)), word))
    whole = rail("as wished", "")
    rail("that stops nobody", "a rail is solid", solid=False)
    rail("that is a cover", "a rail is solid", cover=True)
    rail("half as high", "0.9 m high", s=[1.0, 1.0, 0.5])
    rail("that is a post", "either a rail or a post", things=[{"m": "RoomKeepRail_A", "at": [0, 3], "rail": True, "post": True}])
    rail("in front of a cover", "in the place of a cover", [pillar(0.3, 3.2)])
    for what, seen, word in (("in the map", [[5, 302, 1, 0]], ""), ("not in the map", [[900, 302, 1, 0]], "is not in the map"), ("that a man walks through", [[5, 302, 0, 0]], "stops no man"), ("that stops an arrow", [[5, 302, 1, 1]], "stops shots")):
        out.append(("a rail " + what, judge_rails(whole, seen), word))

    preset = {"sky": {"nits": 1.0}, "sun": {"lux": 0.1}, "fog": {}, "ev": 0.0}
    dawn = {"preset": "x", **{"dawn_%d" % k: {"sky": {"nits": 1.0 * k}} for k in range(1, 6)}}
    for what, light, base, word in (("five steps", dawn, preset, ""), ("a gap", {k: v for k, v in dawn.items() if k != "dawn_3"}, preset, "have a gap"), ("four steps", {k: v for k, v in dawn.items() if k != "dawn_5"}, preset, "not 5 or more"),
                                    ("an unknown field", dict(dawn, dawn_2={"sky": {"nits": 2.0}, "grain": 1}), preset, "cannot change 'grain'"), ("an unknown field of the sky", dict(dawn, dawn_2={"sky": {"stars": 2.0}}), preset, "sky knows only"),
                                    ("a word for a number", dict(dawn, dawn_2={"sky": {"nits": 2.0}, "ev": "bright"}), preset, "ev must be a number"), ("a sun in a cellar", dict(dawn, dawn_2={"sun": {"lux": 3.0}}), dict(preset, sun=None), "this room has none"),
                                    ("a step darker than the one before", dict(dawn, dawn_4={"sky": {"nits": 2.5}}), preset, "no more light"), ("a step with a name of its own", dict(dawn, dawn_last={}), preset, "is no step of a dawn")):
        out.append(("the dawn with " + what, check_dawn("room_ch5_tenshu", light, base), word))
    out.append(("one step in another room", check_dawn("room_ch5_home", {"dawn_1": {}}, preset), "1 steps"))
    out.append(("no dawn at all", check_dawn("room_ch5_guard_floor", {"preset": "x"}, preset), ""))

    # The walk over the floor: cells of 0.3 m, what is high and what is not there.
    def walk(what, word, name, height, gone=lambda x, y: False, start=(-6.0, 0.0), **fields):
        cell = Floor.CELL
        field = types.SimpleNamespace(CELL=cell, height={(i, j): height(i * cell, j * cell) for i in range(-34, 35) for j in range(-34, 35) if not gone(i * cell, j * cell)})
        out.append(("%s, %s" % (name, what), check_floors(dict({"id": name, "fight": [0, 0, 11], "decks": []}, **fields), field, set(field.height), start), word))
    flat, table = lambda x, y: 0.0, lambda x, y: math.hypot(x, y) < 1.0
    walk("level", "", "room_ch5_tenshu", flat)
    walk("something in the middle", "free and level", "room_ch5_tenshu", flat, table)
    walk("a step in the middle", "free and level", "room_ch5_tenshu", lambda x, y: 0.8 if x > 2 else 0.0)
    walk("something in the middle of a room that may", "", "room_ch5_guard_floor", flat, table)
    walk("a start in a corner", "within 6 m of the start", "room_ch5_guard_floor", flat, start=(-10.0, -10.0))
    walk("a gentle slope", "", "room_ch5_stone_steps", lambda x, y: 0.18 * x)
    walk("a steep one", "not 12", "room_ch5_stone_steps", lambda x, y: 0.3 * x)
    two = floors() + [flight(-6), flight(6)]
    step, stairs = lambda x, y: 1.2 if x > 0 else 0.0, lambda x, y: abs(abs(y) - 6) < 1.4
    slope = lambda x, y: min(max((x + 1.3) / 2.6, 0.0), 1.0) * 1.2 if stairs(x, y) else step(x, y)
    walk("no rail at the edge", "a rail is missing", "room_ch5_stair_hall", slope, decks=two)
    for what, wide in (("a thin rail", 0.4), ("a well of two metres", 2.4)):
        walk(what, "strike each other over the edge", "room_ch5_stair_hall", slope, lambda x, y, wide=wide: -wide < x < 0.4 and not stairs(x, y), decks=two)
    walk("a well nobody strikes across", "", "room_ch5_stair_hall", slope, lambda x, y: abs(y) > 7.4 or -3.5 < x < 2.0 and not stairs(x, y), decks=two)

    # Boards under every place and a ceiling above it: a hall of 24 x 4 m, laid with pieces of 4 x 2.
    pieces = type("Pieces", (dict,), {"footprint": lambda self, name: ((0.0, 0.0), (2.0, 1.0))})({"SM_RoomKeepFloor_A": {"size": [4.0, 2.0, 0.04], "low": [-2.0, -1.0, -0.04]}, "SM_RoomKeepCeiling_A": {"size": [4.0, 2.0, 0.16], "low": [-2.0, -1.0, 0.0]}})
    laid = lambda mesh, z, **more: [part(mesh, (x, y, z), **more) for x in (-2, 2, 6, 10, 14, 18) for y in (-1, 1)]
    boards, roof = laid("SM_RoomKeepFloor_A", 0.0), laid("SM_RoomKeepCeiling_A", 3.6)
    for what, word, parts, indoors in (("whole", "", boards + roof, True), ("without a ceiling at all, for that may be meant", "", boards, True), ("a board missing", "no floor lies at x -3.8 to -0.2, y -1.8 to -0.2", boards[1:] + roof, True),
                                       ("a piece of the ceiling missing", "no ceiling hangs at x -3.8 to -0.2, y -1.8 to -0.2", boards + roof[1:], True), ("a ruin", "", boards + roof[5:], True), ("boards that lie too deep", "no floor lies", laid("SM_RoomKeepFloor_A", -0.3) + roof, True),
                                       ("boards one falls through", "no floor lies", laid("SM_RoomKeepFloor_A", 0.0, solid=False) + roof, True), ("a floor that comes with the story", "no floor lies", boards[1:] + [dict(boards[0], story=1)] + roof, True), ("outside", "", [], False)):
        room, plan = sketch("room_ch5_guard_floor", parts=parts, walk=[[-3.9, -1.9], [19.9, -1.9], [19.9, 1.9], [-3.9, 1.9]], decks=[{"area": [[-9, -9], [29, -9], [29, 9], [-9, 9]], "z": 0.0}], indoors=indoors)
        plan.library, plan.ground = pieces, types.SimpleNamespace(height=lambda x, y: -0.4)
        out.append(("a hall, " + what, check_boards(room, plan), word))

    # The middle of the room while the morning comes: one lamp that goes down, one pane that grows.
    lit = {"fight": [0, 0, 11], "lamps": [{"at": [0, 0, 4], "lumens": 1000, "reach": 14}], "panes": [{"at": [0, 0, 4.4], "yaw": 0, "pitch": -90, "size": [8, 8], "share": 0.3}]}
    morning = lambda **last: {"preset": "x", "sky": {"nits": 1.0}, "ev": 1.0, "dawn_1": {}, "dawn_2": {"sky": {"nits": 9.0}, "ev": 1.2}, "dawn_3": {"sky": {"nits": 40.0}, **last}}
    for what, word, room, light in (("as wished", "", lit, morning(ev=1.6, lamps=0.4)), ("the eye gets used to more than comes in", "dawn_3 is darker to the eye", lit, morning(ev=4.5)), ("no pane, and the lamps go down", "dawn_3 is darker", dict(lit, panes=[]), morning(ev=1.2, lamps=0.3)),
                                    ("a pane that looks at the ceiling", "darker to the eye", dict(lit, panes=[dict(lit["panes"][0], pitch=90)]), morning(ev=1.6, lamps=0.4)), ("a sheet of light for the lamp", "", dict(lit, lamps=[dict(lit["lamps"][0], wide=[6, 6])]), morning(ev=1.6, lamps=0.4)), ("no dawn", "", lit, {"preset": "x"})):
        out.append(("the morning in the middle, " + what, check_morning(room, light), word))
    return out


def self_test():
    """Each entry breaks one thing and names a word of the message that must follow."""
    context = Context()
    good = room_plan.load(room_plan.ROOMS / "room_ch1_burnt_paddy.json")
    if check_room(good, context):
        print("the sample room is not good itself: %s" % check_room(good, context))
        return 1

    def put(*path_value):
        *path, last, value = path_value

        def change(room):
            node = room
            for key in path:
                node = node[key]
            node[last] = value
        return change

    cases = [
        ("unknown field", put("extra", 1)), ("map must be", put("map", "/Game/X")), ("kind is", put("kind", "rest")), ("the game shows", put("name", "稻田")), ("no room of", put("id", "room_ch1_none")),
        ("light preset", put("light", "preset", "noon")), ("four layers", put("ground", "layers", ["soil"])), ("no mesh is called", put("things", 0, "m", "Castle")),
        ("no material", put("things", 0, "mats", {"MI_Stone": "MI_Gold"})), ("has the material 'Stone'", put("things", 0, "mats", {"Stone": "MI_Stone"})), ("no material", lambda r: r.setdefault("sets", []).append({"set": "keep", "at": [130, 0], "mats": {"MI_Stone": "MI_Gold"}})), ("the cast has no body", put("people", [{"who": "nobody", "does": "bound", "at": [30, 0]}])), ("no clip", put("people", [{"who": "captive", "does": "dance", "at": [30, 0]}])),
        ("never hears", put("people", [{"who": "musketeer", "does": "gunner", "at": [30, 0]}])), ("walks through him", put("people", [{"who": "captive", "does": "bound", "at": [5, 0]}])),
        ("his twin", put("people", [{"who": "captive", "does": "bound", "at": [30, 0]}, {"who": "captive", "does": "bound", "at": [31, 0]}])), ("no clip of the fighters", put("people", [{"who": "captive", "does": "bound", "at": [30, 0], "alarm": "bound_kneel"}])), ("no line of the story sets", put("people", [{"who": "captive", "does": "bound", "at": [30, 0], "needs": ["flag_none"]}])),
        ("comes and goes with the story", put("people", [{"who": "captive", "does": "bound", "at": [30, 0], "post": 0.4, "needs": ["flag_ch3_boat"]}])),
        ("comes and goes with the story", put("things", 0, {"m": "LogPile", "at": [9, 7], "post": 0.4, "blocks": ["flag_ch3_boat"]})), ("no line of the story sets", put("things", 0, {"m": "LogPile", "at": [9, 7], "needs": ["flag_none"]})),
        ("no mesh is called", put("people", [{"who": "captive", "does": "bound", "at": [30, 0], "left": "Spoon"}])),
        ("nor a line that is said here", put("people", [{"who": "captive", "does": "bound", "at": [30, 0], "then": {"when": "line_none", "at": [32, 0]}}])), ("then is missing", put("people", [{"who": "captive", "does": "bound", "at": [30, 0], "hidden": True}])),
        ("walks through him where he goes", put("people", [{"who": "captive", "does": "bound", "at": [30, 0], "then": {"when": "open", "at": [5, 0]}}])), ("nothing swings", put("people", [{"who": "captive", "does": "bound", "at": [30, 0], "then": {"when": "open", "at": [32, 0], "pushes": "bound"}}])),
        ("at the end the man next to him", put("people", [{"who": "captive", "does": "bound", "at": [30, 0]}, {"who": "captive_b", "does": "bound", "at": [31, 0]}, {"who": "captive", "does": "bound", "at": [40, 0], "then": {"when": "open", "at": [29, 0]}}])),
        ("second places", lambda r: r.update(people=[{"who": ("captive", "captive_b")[k % 2], "does": "bound", "at": [30, 2 * k], "then": {"when": "open", "at": [r["markers"]["reward"][0] + math.cos(math.pi * k / 4), r["markers"]["reward"][1] + math.sin(math.pi * k / 4)], "post": 0.4}} for k in range(8)])),
        ("in a place of rest", put("people", [{"who": "captive", "does": "bound", "at": [30, 0], "returns": 1}])), ("swings needs when", lambda r: r["things"].append({"m": "LogPile", "at": [30, 0], "swings": {"when": "open"}})),
        ("no poses of", put("march", [{"who": ["Horse"], "way": [[90, 40], [99, 40]]}])),
        ("march[0]: no line of the story sets", put("march", [{"who": ["Spear"], "way": [[90, 40], [99, 40]], "leaves": True, "needs": ["flag_none"]}])),
        ("size is [width, height]", put("panes", [{"at": [0, 9, 2], "yaw": -90, "size": [4]}])), ("panes[0]: unknown field", put("panes", [{"at": [0, 9, 2], "yaw": -90, "size": [4, 1], "lux": 3}])),
        ("only there in some chapters", put("things", 0, "from", 2)), ("walk through the room", put("march", [{"who": ["Spear"], "way": [[-90, 0], [90, 0]]}])), ("unknown field", put("things", 0, "yaww", 3)), ("design needs", put("design", "fight", "")),
        ("at least 6 enemy", lambda r: r["markers"]["enemies"].__delitem__(slice(2, None))), ("needs 3 doors", lambda r: r["markers"]["doors"].pop()),
        ("left to right", lambda r: r["markers"]["doors"].reverse()), ("3 m apart", put("markers", "doors", 1, [13.6, -8.0, 180])), ("clues must be", put("markers", "clues", [{"id": "clue_x", "at": [0, 0]}])),
        ("speaks", put("markers", "npcs", [{"id": "nobody", "at": [0, 0]}])), ("outside the walk", put("markers", "enemies", 0, [40, 0, 0])), ("place for the reward", lambda r: r["markers"].pop("reward")),
        ("less than 5 m", put("markers", "enemies", 0, [-11.0, 0.5, 0])), ("cannot be reached", lambda r: r["things"].append({"m": "LogPile", "at": r["markers"]["enemies"][1][:2], "s": 1.6})),
        ("cannot be reached", lambda r: r["block"].append([[4.5, -14], [4.5, 14]]) if "block" in r else r.__setitem__("block", [[[4.5, -14], [4.5, 14]]])),
        ("cannot be reached", lambda r: r["height"].append({"path": [[4.5, -14], [4.5, 14]], "width": 1.0, "soft": 0.4, "by": 2.0})),
        ("start is blocked", lambda r: r["things"].append({"m": "LogPile", "at": [-14.2, 0]})), ("14 to 24", put("fight", [0, 0, 4])), ("close to 0", lambda r: r["height"].append({"at": [1.5, 0], "r": 14, "soft": 6, "by": 3})),
        ("needs a look marker", lambda r: r["markers"].pop("look")), ("no talk of the hero", put("markers", "look", 0, "id", "line_ch1_room_none")), ("[x, y, z above", lambda r: r["markers"]["look"][0]["at"].pop()),
        ("needs an npc marker", lambda r: r["markers"].pop("npcs"), "room_ch1_palisade"),
        ("slender posts", lambda r: [t.pop("post", None) for t in r["things"] + r.get("rows", [])] + [r.__setitem__("roof", {}), r.__setitem__("houses", [])], "room_ch1_gonzo_camp"),
        ("no purpose", put("markers", "points", [{"id": "tower", "at": [0, 0]}])), ("only one end", put("markers", "points", [{"id": "lane", "order": 2, "at": [0, 0]}])),
        ("two points", put("markers", "points", [{"id": "bell", "at": [0, 0]}, {"id": "bell", "at": [2, 0]}])), ("point stand 0", put("markers", "points", [{"id": "stand", "at": [40, 0]}])),
        ("there is no such point", lambda r: r["things"].append({"m": "RoomRoadSheaves", "at": [-2.5, -5.2], "burns": {"point": ["stack", 9]}}), "room_ch2_sugino"),
        ("away from its stack", lambda r: r["things"].append({"m": "RoomRoadSheaves", "at": [0.5, 6.2], "burns": {"point": ["stack", 0]}}), "room_ch2_sugino"),
        ("no straw that could burn", lambda r: r["things"].append({"m": "LogPile", "at": [-2.7, -5.3], "burns": {"point": ["stack", 0]}}), "room_ch2_sugino"),
        ("blows break it", put("things", 0, "cover", -1)), ("either a post or a cover", lambda r: r["things"][0].update(post=0.3, cover=2)),
        ("nothing solid", lambda r: r["things"].append({"m": "LimeBundle_B", "at": [0, 0], "cover": 3})), ("0.3 to 3 m", lambda r: r["things"].append({"m": "LimeBundle_A", "at": [0, 0], "cover": 3, "r": 4})),
        ("from its pivot", lambda r: r["things"].append({"m": "LimePlatform_A", "at": [0, 0], "cover": 0})), ("knows no 'glass'", lambda r: r["things"].append({"m": "LimeBundle_A", "at": [0, 0], "cover": 3, "tag": "glass"})),
        ("belong to a cover", lambda r: r["things"].append({"m": "LimeStack_B", "at": [0, 0], "r": 1})),
        ("straight way is", lambda r: r["things"].extend({"m": "LogPile", "at": [x, y]} for x in (-8, -3, 2, 7) for y in (-7, -3.5, 0, 3.5, 7)), "room_ch2_lime_slope"),
        ("covers that nothing breaks", lambda r: [t.update(cover=3) for t in r["things"] if "cover" in t], "room_ch2_lime_slope"),
        ("hide_shelf 0: no cover", put("markers", "points", [{"id": "hide_shelf", "at": [0, 0]}])), ("hide_shelf 1: no cover", lambda r: r["things"].append({"m": "LimeBundle_A", "at": [0, 0], "cover": 3, "tag": "shelf"}) or r["markers"].update(points=[{"id": "hide_shelf", "at": [0.5, 0]}, {"id": "hide_shelf", "order": 1, "at": [1.5, 0]}])),
        ("keeps the light in", lambda r: r["things"].append({"m": "TownLantern_B", "at": [20, 0], "yaw": 30}) or r.setdefault("lamps", []).append({"at": [20.29, 0.17, 1.82], "lumens": 400})),
        ("listen marker", lambda r: r["markers"].pop("listen")), ("closer than 6 m", put("walk", 0, [-29, 0])), ("shots need", lambda r: r["shots"].pop("wide")), ("cannot be read", put("markers", "start", ["a", 0, 0])),
    ]
    failed = 0
    for number, (word, change, *other) in enumerate(cases):
        room = room_plan.load(room_plan.ROOMS / (other[0] + ".json")) if other else copy.deepcopy(good)
        change(room)
        found = check_room(room, context)
        if not any(word in problem for problem in found):
            failed += 1
            print("FAIL case %d: expected '%s', got %s" % (number, word, found))
    # What the run data promises can change as well, and then a room that was good is not any more.
    promises = [([], False), ([{"id": "hide", "at": [2, 0]}], True)]
    for points, kept in promises:
        room, asked = room_plan.load(room_plan.ROOMS / "room_ch2_lime_slope.json"), copy.copy(context)
        room["markers"]["points"] = room["markers"].get("points", []) + points
        asked.rooms = dict(context.rooms, **{room["id"]: dict(context.rooms[room["id"]], ground=["hide"])})
        if any("where anybody could" in problem for problem in check_room(room, asked)) == kept:
            failed += 1
            print("FAIL ground hide with %d places: %s" % (len(points), check_room(room, asked)))
    flag = {"banner": [[0, 0]], "man": [[3, 0], [0, 3], [-3, 0], [0, -3]], "plant": [[-5, 0], [5, 0], [0, 7]], "run": [[-9, 0], [9, 0]]}
    wrecks = [{"tag": "horse", "cover": 0, "at": [6, 0]}, {"tag": "cart", "cover": 3, "at": [0, 10]}, {"tag": "cart", "cover": 3, "at": [0, -10]}]
    ferry = {"boat": [[0, 0]], "post": [[5, 1], [5, -1]], "queue": [[-1, k] for k in range(6)]}
    marks = [("room_ch4_flag_field", flag, wrecks, ""), ("room_ch4_flag_field", dict(flag, man=flag["man"][:3]), wrecks, "points man 0 to 3"), ("room_ch4_flag_field", dict(flag, man=flag["man"][:3] + [[0, -5]]), wrecks, "man 3 is"),
             ("room_ch4_flag_field", dict(flag, plant=[[-3, 0], [3, 0], [0, 7]]), wrecks, "plant 0 and 1"), ("room_ch4_flag_field", dict(flag, plant=[[-5, 0], [5, 0], [0, 9]]), wrecks, "from the edge"),
             ("room_ch4_flag_field", flag, wrecks[1:], "dead horse"), ("room_ch4_flag_field", flag, wrecks[:2], "two overturned carts"),
             ("room_ch4_ferry", ferry, [], ""), ("room_ch4_ferry", dict(ferry, post=[[5, 1], [8, 0]]), [], "post 1 is"), ("room_ch4_ferry", dict(ferry, boat=[]), [], "points boat"),
             ("room_ch4_bamboo_line", {"drum": [[0, 0]]}, wrecks[1:], "four bamboo"), ("room_ch4_red_ridge", {}, [], "")]
    for name, points, covers, word in marks:
        listed = [{"id": what, "order": k, "at": at} for what, places in points.items() for k, at in enumerate(places)]
        found = check_marks(name, [0, 0, 11], {"points": listed}, covers)
        if not (any(word in line for line in found) if word else not found):
            failed += 1
            print("FAIL marks of %s: expected '%s', got %s" % (name, word, found))
    for what, height, places in (("a level field", lambda x, y: 0.0, 2), ("a gentle slope", lambda x, y: 0.05 * x, 2), ("a hillside", lambda x, y: 0.2 * x, 0), ("a field with a ditch in the middle", lambda x, y: -0.6 if abs(x) < 1 else 0.0, 0)):
        field = types.SimpleNamespace(CELL=Floor.CELL, height={(i, j): height(i * Floor.CELL, j * Floor.CELL) for i in range(-24, 25) for j in range(-18, 19)})
        circles = banner_places(field, set(field.height))
        if any(math.dist(a, b) >= CIRCLE for a in circles for b in circles) != bool(places):
            failed += 1
            print("FAIL banner on %s: %d places" % (what, len(circles)))
        marks.append(what)
    fifth = fifth_cases()
    for name, found, word in fifth:
        if not (any(word in line for line in found) if word else not found):
            failed += 1
            print("FAIL %s: expected '%s', got %s" % (name, word, found))
    entrances = [("a roof over a third of it", "", [["SM_Roof", 0.33]], True), ("a trunk at the edge", "", [["SM_Trunk", 0.11]], False), ("leaves, half of them holes", "", [["SM_Bush", 0.2]], False),
                 ("too many leaves", "", [["SM_Bush", 0.3]], True), ("a stopped arm", "SM_Roof", [], True), ("a low cave", "SM_ch1_cave_roof", [], False)]
    for what, pushed, before, bad in entrances:
        lines = first_picture(dict(pushed=pushed, entrance=before), {"SM_Bush"})
        if any(line.startswith("FAIL") for line in lines) != bad:
            print("on entering, %s: %s" % (what, lines))
            failed += 1
    man, shed, bush, far = ([1.2, -9.0, 0, -12, 14, "SK_captive"], [1.2, -9.0, 0, -12, 14, "SM_Shed"], [1.2, -9.0, 0, -12, 14, "SM_Bush"], [4000, 0, 0, -12, 14, "SM_Shed"])
    behind = [("a man who does not fade", [man], True), ("his arm", [man[:4] + [6, man[5]]] * 40, False), ("a shed", [shed] * 8, True), ("a glimpse of a shed", [shed] * 3, False), ("a shed far from the fight", [far] * 40, False), ("leaf cards", [bush] * 40, False)]
    for what, stops, bad in behind:
        lines = hidden_hero(stops, [0, 0, 12], 2000, {"SM_Bush"})
        if any(line.startswith("FAIL") for line in lines) != bad:
            print("in a fight, behind %s: %s" % (what, lines))
            failed += 1
    plan = {"SM_Grass": (1, 300), "SM_Wall": (2, 9)}
    maps = [("as planned", "room_ch2_range", plan, False), ("without the grass under a tree", "room_ch2_range", dict(plan, SM_Grass=(1, 260)), True), ("without the wall", "room_ch1_quarry", {"SM_Grass": (1, 300)}, True),
            ("with something that is gone", "hub", dict(plan, SM_Old=(1, 1)), True), ("in more groups", "room_ch2_range", dict(plan, SM_Grass=(4, 300)), True), ("in more groups, chapter 1", "room_ch1_quarry", dict(plan, SM_Grass=(4, 300)), False)]
    for what, name, placed, bad in maps:
        if bool(judge_placed({"id": name}, plan, placed)[0]) != bad:
            print("a map %s: %s" % (what, judge_placed({"id": name}, plan, placed)))
            failed += 1
    crowd = types.SimpleNamespace(people=[{"who": "yoichi"}, {"who": "captive"}, {"who": "captive"}])
    faces = [("all there", ["SK_captive", "SK_yoichi", "SK_captive"], False), ("one who was somebody else", ["SK_captive", "SK_porter", "SK_captive"], True), ("one too few", ["SK_captive", "SK_yoichi"], True), ("one too many", ["SK_captive"] * 3 + ["SK_yoichi"], True)]
    for what, bodies, bad in faces:
        if bool(judge_people(crowd, bodies)) != bad:
            print("the people of a map, %s: %s" % (what, judge_people(crowd, bodies)))
            failed += 1
    cases += marks + promises + fifth + entrances + behind + maps + faces
    print("self-test: %d of %d faults were reported" % (len(cases) - failed, len(cases)))
    return 1 if failed else 0


# --- In the engine ------------------------------------------------------------------------------------------------------------

def planned(path):
    """Mesh -> in how many groups and how many pieces a map holds it that is built from this room file today."""
    plan, count = room_plan.Plan(room_plan.load(path)), {}
    plan.plants()
    plan.seen_through()
    for (_, mesh, *_), parts in room_plan.grouped([p for p in plan.parts if "burns" not in p and "swings" not in p]).items():
        groups, pieces = count.get(mesh, (0, 0))
        count[mesh] = (groups + 1, pieces + len(parts))
    return count


def judge_placed(room, wanted, placed):
    """What is wrong with the pieces that stand in a map, and a word on its groups."""
    differ = ["%s %d instead of %d" % (mesh, placed.get(mesh, (0, 0))[1], wanted.get(mesh, (0, 0))[1]) for mesh in sorted(wanted.keys() | placed.keys()) if placed.get(mesh, (0, 0))[1] != wanted.get(mesh, (0, 0))[1]]
    if differ:
        return ["the map does not hold what the room file gives today, build it again: " + ", ".join(differ[:6]) + (" and %d more" % (len(differ) - 6) if len(differ) > 6 else "")], ""
    have, want = sum(groups for groups, _ in placed.values()), sum(groups for groups, _ in wanted.values())
    if have != want and not room["id"].startswith(FINISHED):
        return ["the map holds its pieces in %d groups, today they are %d: build it again" % (have, want)], ""
    return [], "%d groups" % have + (" (%d if it were built today)" % want if have != want else "")


def judge_people(plan, bodies):
    """What is wrong with those who only belong to the picture. The map keeps the bodies that the data named when it was built, and the data may name others since."""
    wanted, there = collections.Counter("SK_" + p["who"] for p in plan.people), collections.Counter(bodies)
    old, new = sorted((there - wanted).elements()), sorted((wanted - there).elements())
    return ["the people are not those of today, build the map again: %s instead of %s" % (", ".join(old) or "nobody", ", ".join(new) or "nobody")] if old or new else []


def judge_rails(plan, rails):
    """Each entry of rails is x, y in centimetres, whether a man is stopped there and whether a shot is."""
    bad = []
    for part in [p for p in plan.parts if p["rail"]]:
        x, y, man, shot = min(((a / 100, b / 100, c, d) for a, b, c, d in rails), key=lambda one: math.dist(one[:2], part["at"][:2]), default=(1e3, 1e3, 0, 1))
        word = "is not in the map" if math.dist((x, y), part["at"][:2]) > 2.0 else "stops no man" if not man else "stops shots" if shot else ""
        bad += ["the rail at (%.1f, %.1f) %s" % (*part["at"][:2], word)] if word else []
    return bad


def judge_map(room, plan, record):
    """record is what UHataRoomProbe wrote, in centimetres."""
    bad, found, wanted = [], {}, {}
    for kind, name, order, radius, x, y, z, depth, solid in record["markers"]:
        found.setdefault(kind, []).append((name, order, radius / 100, x / 100, y / 100, z / 100, depth / 100, solid))
    for kind, name, order, radius, x, y, z, yaw in plan.markers():
        wanted.setdefault(kind, []).append((name, order))
    short = lambda table: {kind: sorted(m[:2] for m in markers) for kind, markers in table.items()}
    if short(found) != short(wanted):
        return ["the markers differ from the room file; build the map again"], ""
    cells = [(c[0] / 100, c[1] / 100, c[2] / 100, c[3]) for c in record["cells"]]
    if len(cells) < 200:
        return ["the capsule only gets to %d places from the start" % len(cells)], ""
    # The first walk follows the engine's character movement, the second is the one that fighters use (FHataGround).
    arena = [(c[0] / 100, c[1] / 100, c[2] / 100, c[3]) for c in record["arena"]]
    grids = {}
    for who, places in (("the capsule", cells), ("a fighter", arena)):
        for x, y, z, _ in places:
            grids.setdefault(who, {}).setdefault((int(x // 1), int(y // 1)), []).append((x, y, z))

    def gap(grid, x, y, z):
        near = [c for i in range(-2, 3) for j in range(-2, 3) for c in grid.get((int(x // 1) + i, int(y // 1) + j), ())]
        return min((math.hypot(c[0] - x, c[1] - y) for c in near if abs(c[2] - z) < 1.2), default=99.0)

    for kind, markers in found.items():
        for name, order, radius, x, y, z, depth, solid in markers:
            label = "%s %s at (%.1f, %.1f)" % (kind, name or order, x, y)
            if kind in ("Post", "Cover"):
                bad += [] if solid else [label + (": no mesh with the tag HataCover stands there" if kind == "Cover" else ": nothing solid stands there")]
            elif kind not in ("Listen", "Look") and room_plan.POINT_IDS.get(name, True):          # one listens from afar, looks at things on a wall or beyond the fence, and a lane can end in a wall
                if not 0.25 < depth < 0.95:
                    bad.append(label + (": no floor below" if depth < 0 else ": the floor is %.2f m below the marker" % (depth - 0.6)))
                bad += [label + ": %s cannot get there" % who for who, grid in grids.items() if gap(grid, x, y, z) > (radius if kind in ("Npc", "Clue", "Point") else 0.35)]
    bad += judge_rails(plan, record.get("rails", []))
    if record["ran_out"]:
        bad.append("the room is open: the capsule can walk on and on")
    if record["no_floor"]:
        bad.append("no floor at (%.1f, %.1f)" % (record["no_floor_at"][0] / 100, record["no_floor_at"][1] / 100))
    stuck = [c for c in cells if not c[3]]
    if stuck:
        bad.append("%d places have no way back, the first is (%.1f, %.1f, %.1f)" % (len(stuck), *stuck[0][:3]))
    caught = [c for c in arena if not c[3]]
    if caught:
        bad.append("a fighter gets caught at %d of %d places, for example at %s" % (len(caught), len(arena), ", ".join("(%.2f, %.2f, %.2f)" % c[:3] for c in caught[::max(1, len(caught) // 4)][:4])))
    outside = [c for c in cells if not room_plan.inside(room["walk"], c[0], c[1])]
    if outside:
        bad.append("%d places lie outside the walk area, the first is (%.1f, %.1f, %.1f)" % (len(outside), *outside[0][:3]))
    return bad, "%d markers, %d posts, %.0f square metres to walk on" % (len(record["markers"]), len(found.get("Post", [])), len(cells) * 0.0625)


def record_rooms(program, rooms, kind):
    """Lets UHataRoomProbe write <map>_<kind>.json for each room. Returns the function that gives a room's file, the engine's exit code and its log."""
    folder = ROOT / "Saved" / "HataRooms" / kind
    folder.mkdir(parents=True, exist_ok=True)
    record = lambda room: folder / (room["map"].rsplit("/", 1)[1] + "_%s.json" % kind)
    for room in rooms:
        record(room).unlink(missing_ok=True)
    (folder / "list.json").write_text(json.dumps([{"map": r["map"], "name": kind, "check": True} for r in rooms]))
    project = [str(ROOT / "Hatanashi.uproject")] if "UnrealEditor" in Path(program).name else []
    with open(folder / "engine.log", "wb") as log:
        code = subprocess.run([program] + project + ["/Game/Hata/Maps/L_Boot", "-game", "-nullrhi", "-nosound", "-unattended", "-nosplash", "-stdout", "-FullStdOutLogOutput", "-HataRoomShots=%s" % (folder / "list.json")],
                              stdout=log, stderr=subprocess.STDOUT, timeout=1500).returncode
    return record, code, folder / "engine.log"


def first_picture(found, leafy):
    """What the record of a room says about the moment of entering."""
    before = sorted(found["entrance"], key=lambda e: -e[1])
    shut = sum(share * (0.5 if name in leafy else 1.0) for name, share in before)
    stopped = found["pushed"] and not found["pushed"].startswith("SM_ch")                # the rock of a cave is no fault
    lines = ["FAIL: on entering, the camera's arm is stopped by %s" % found["pushed"]] if stopped else []
    if before:
        lines.append("%s: on entering, %.0f %% of the picture is taken by %s" % ("FAIL" if shut > FIRST_PICTURE else "ok", shut * 100, ", ".join("%s (%.1f %%)" % (name, share * 100) for name, share in before)))
    return lines


def hidden_hero(stops, fight, views, leafy):
    """What the record of a room says about the views in which something hides half of the hero or more. `views` is the number of those in the fighting area."""
    (cx, cy, r), names, lines = fight, {}, []
    for x, y, yaw, pitch, rays, name in stops:
        if rays >= 9 and (name.startswith("SK_") or math.hypot(x / 100 - cx, y / 100 - cy) <= r):
            names.setdefault(name, []).append((rays, x / 100, y / 100, yaw, pitch))
    for name, v in sorted(names.items(), key=lambda e: -len(e[1])):
        man = name.startswith("SK_")               # he fills the picture wherever that happens, but he is so slim that few of these views have him in the way
        if man or len(v) >= views / 500:
            lines.append("%s: %s hides him from %d of %d views and does not fade; worst from (%.1f, %.1f) looking %.0f: %d of 18 rays" % ("ok" if name in leafy else "FAIL", name, len(v), views, *max(v)[1:4], max(v)[0]))
    return lines


def run_cover(program, names):
    rooms = [room_plan.load(p) for p in room_plan.chosen_files(names)]
    cut = cut_out()
    leafy = {name for name, mesh in room_plan.Library().meshes.items() if any(m in cut for m in mesh["materials"])}
    record, code, log = record_rooms(program, rooms, "cover")
    for room in rooms:
        if not record(room).exists():
            print("FAIL %s: the engine wrote no record; see %s" % (room["map"], log))
            code = code or 1
            continue
        found = json.loads(record(room).read_text(encoding="utf-8"))
        fight = room.get("fight")                 # where nobody fights only the first picture counts
        views = max(1, round(found["samples"] * math.pi * fight[2] ** 2 / max(1.0, area(room["walk"])))) if fight else 0
        lines = (hidden_hero(found["stops"], fight, views, leafy) if fight else []) + first_picture(found, leafy)
        code = code or int(any(line.startswith("FAIL") for line in lines))
        print("%s, about %d views of the fighting area" % (room["map"], views) + "".join("\n  " + line for line in lines))
    return code


def area(poly):
    return abs(sum(p[0] * q[1] - q[0] * p[1] for p, q in zip(poly, poly[1:] + poly[:1]))) / 2


def run_engine(program, names):
    import concurrent.futures
    files = room_plan.chosen_files(names)
    rooms = [room_plan.load(p) for p in files]
    record, code, log = record_rooms(program, rooms, "check")
    library, failed = room_plan.Library(), 0
    with concurrent.futures.ProcessPoolExecutor(max_workers=4) as pool:
        plans = list(pool.map(planned, files))
    for room, wanted in zip(rooms, plans):
        problems, facts = ["the engine wrote no record; see %s" % log], ""
        if record(room).exists():
            found = json.loads(record(room).read_text(encoding="utf-8"))
            plan = room_plan.Plan(room, library)
            problems, facts = judge_map(room, plan, found)
            more, groups = judge_placed(room, wanted, found["placed"])
            problems, facts = problems + more + judge_people(plan, found["people"]), ", ".join(filter(None, (facts, groups)))
        failed += bool(problems)
        print("%s %s %s" % ("FAIL" if problems else "ok  ", room["map"], facts) + "".join("\n       " + p for p in problems))
    print("%d maps walked, %d with problems, engine exit code %d" % (len(rooms), failed, code))
    return 1 if failed or not rooms or code else 0


# --- What a room costs ----------------------------------------------------------------------------------------------------------

def cut_out():
    """The materials with holes: leaves and blades on cards."""
    materials = json.loads((room_plan.ROOT / "SourceArt/materials.json").read_text(encoding="utf-8"))["materials"]
    return {name for name, m in list(materials.items()) + list(room_plan.read_shared()["materials"].items()) if m.get("alpha")}


def room_cost(path):
    """One line of numbers. Triangles are those of the finest level; Nanite draws fewer, so they only compare rooms with rooms."""
    room = room_plan.load(path)
    plan = room_plan.Plan(room)
    plan.plants()
    cut = cut_out()
    art = json.loads((room_plan.ROOT / "SourceArt/asset_manifest.json").read_text(encoding="utf-8"))
    bodies = {name: entry["triangles"][0] for name, entry in art.items() if name.startswith("SK_")}
    triangles = {name: entry["triangles"][0] for name, entry in dict(art, **room_plan.read_kits()).items() if name.startswith("SM_")}
    lights = [(f.get("reach", 14.0), f.get("shadow", True)) for f in room.get("fires", []) if f.get("lumens", 0) > 0] + [(l.get("reach", 10.0), l.get("shadow", True)) for l in room.get("lamps", [])] + [(p.get("reach", 20.0), p.get("shadow", True)) for p in room.get("panes", [])]
    reach = [metres for metres, shadow in lights if shadow]
    parts = [(p, triangles[p["mesh"]], any(m in cut for m in plan.library[p["mesh"]]["materials"])) for p in plan.parts]
    plan.seen_through()
    groups = set(room_plan.grouped(plan.parts))
    for number, item in enumerate(room.get("march", [])):
        for who, starts in zip(item["who"], plan.march(item)[1]):
            groups.add((number, who))
            parts += [(dict(shadow=item.get("shadow", True)), triangles["SM_RoomMarch%s_00" % who], False)] * len(starts)
    for p in plan.people:                      # his gun comes on top, and both count as one group: each draws once for every material that it has
        groups.add(("person", p["who"], plan.people.index(p)))
        parts.append((dict(shadow=True), bodies["SK_" + p["who"]] + (triangles["SM_Teppo_A"] if p["does"] == "gunner" else 0), False))
    return dict(room=room["id"], lights=len(reach), dark=len(lights) - len(reach), reach=sum(reach), area=sum(r * r for r in reach), parts=len(parts), groups=len(groups), million=sum(t for _, t, _ in parts) / 1e6,
                leafy=sum(1 for _, _, c in parts if c), leaf_million=sum(t for _, t, c in parts if c) / 1e6, shade_million=sum(t for p, t, _ in parts if p["shadow"]) / 1e6)


def use_source(folder):
    room_plan.ROOT = Path(folder).resolve()
    room_plan.ROOMS = room_plan.ROOT / "SourceArt" / "rooms"


def run_cost(names):
    import concurrent.futures
    print("%-26s %6s %8s %10s %7s %7s %9s %7s %9s %9s" % ("room", "lights", "reach m", "reach^2", "meshes", "groups", "mill.tri", "leafy", "leaf mill", "cast mill"))
    with concurrent.futures.ProcessPoolExecutor(max_workers=4, initializer=use_source, initargs=(room_plan.ROOT,)) as pool:
        rows = list(pool.map(room_cost, room_plan.chosen_files(names)))
    for r in rows:
        print("%(room)-26s %(lights)3d+%(dark)d  %(reach)8.0f %(area)10.0f %(parts)7d %(groups)7d %(million)9.2f %(leafy)7d %(leaf_million)9.2f %(shade_million)9.2f" % r)
    return 0


if __name__ == "__main__":
    arguments = sys.argv[1:]
    if "--source" in arguments:
        at = arguments.index("--source")
        use_source(arguments[at + 1])
        del arguments[at:at + 2]
    if "--extra" in arguments:
        at = arguments.index("--extra")
        SOURCES.append(Path(arguments[at + 1]).resolve())
        del arguments[at:at + 2]
    if "--cost" in arguments:
        sys.exit(run_cost([a for a in arguments if a != "--cost"]))
    if "--self-test" in arguments:
        sys.exit(self_test())
    if "--cover" in arguments:
        at = arguments.index("--cover")
        sys.exit(run_cover(arguments[at + 1], arguments[:at] + arguments[at + 2:]))
    if "--engine" in arguments:
        at = arguments.index("--engine")
        sys.exit(run_engine(arguments[at + 1], arguments[:at] + arguments[at + 2:]))
    sys.exit(run_plain(arguments))
