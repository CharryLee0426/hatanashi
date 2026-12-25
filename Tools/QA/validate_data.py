#!/usr/bin/env python3
"""Checks that every id used in Content/Data is defined somewhere.

  python3 Tools/QA/validate_data.py [--root DIR] [--strict] [--extra DIR]

--extra checks another folder of data together with Content/Data, as the game reads it with -HataExtraData: the stand-ins of a chapter that is still being made, for example.

The loaders in HataCore check each file by itself; this checks what crosses files and folders, following sections 3, 4 and 8
of Docs/ARCHITECTURE.md. A part that is not there yet is listed together with the ids that wait for it.
Exit status: 0 everything was checked, 1 errors (with --strict also when a part is missing), 3 no errors but parts are missing.
"""
import argparse
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FOLDERS = ("combat", "enemies", "bosses", "run", "narrative")
AUDIO = "audio"                                  # made by Tools/Audio/build_audio.py --map; it only refers to ids
BODIES = "bodies"                                # who looks like whom, for the engine layer only (section 11)
STORY = "story"                                  # the characters that he writes himself (section 12.4)
SOUNDS = "SourceAudio/audio_events.json"          # the names a line may let us hear are its "cues"
CLIPS = "Source/Hatanashi/Private/HataAnimClips.inl"
ENDING = "Source/HataCore/Private/Ending.cpp"    # a step of the ending may be played in a room that no run leads to
MAPS = "Content/Hata/Maps"                       # room_ch1_burnt_paddy is Ch1/L_ch1_burnt_paddy.umap there, as UHataFlow::MapOf has it
BAKED = "SourceArt/anim/clips.json"              # the same clips with the timing they were made for
RESTING = ("kneel", "stand", "slouch", "squat")  # the poses of people who do not fight
ID = re.compile(r"(enemy|boss|ally|move|boon|room|line|flag|clue|risk)_[a-z0-9_]+|(ch)[1-5]")
PREFIX = re.compile(r"(enemy|boss|ally|move|boon|room|line|flag|clue|risk)_|(ch)\d")
# Where an object with such an "id" is a definition; anywhere else it is a reference.
HOME = {"enemy": "enemies", "ally": "enemies", "boss": "bosses", "boon": "run", "room": "run", "ch": "run", "line": "narrative", "risk": "run"}
# A line's condition may also name the current room, or a "fact_" that the narrative code computes and checks by itself.
CONDITION = {"flag", "clue", "room"}
# What each folder must define before the data counts as checked.
EXPECTED = {"combat": (), "enemies": ("enemy",), "bosses": ("boss",), "run": ("ch", "room", "boon"), "narrative": ("line",)}
RANKS = ("peasant", "ashigaru", "samurai", "hatamoto", "taisho")
RANK_FIELDS = {"rank", "minRank", "maxRank", "startRank", "promotesTo"}
# The rank from which a kit may use each decision (section 4), and must keep it.
UNLOCKS = {"canBrace": "ashigaru", "parryWindow": "samurai", "canPlant": "hatamoto", "canOrder": "taisho"}
CLUES_TO_OPEN = 2                                # any two clues open a hidden room (section 8)
# 帐 is right for tents and curtains; for account books section 8 wants 账.
WRONG_ACCOUNT = re.compile("(?<![营军蚊帷纱床大罗幕])帐(?![篷幕子中下外内里顶])")
# Members whose strings must be ids of these kinds. This catches a value that lost its prefix.
FIELD_KINDS = {
    "enemies": {"enemy"}, "enemy": {"enemy"}, "groups": {"enemy"}, "deck": {"enemy"}, "runner": {"enemy"}, "men": {"ally"}, "more": {"ally"}, "man": {"ally"}, "moreFlag": {"flag"}, "bossId": {"boss"}, "killedBy": {"enemy", "boss"}, "chapter": {"ch"}, "goalFlag": {"flag"}, "nextGoalFlag": {"flag"}, "wellFlag": {"flag"}, "unmaskLine": {"line"}, "revealLine": {"line"}, "turnLine": {"line"}, "darkLine": {"line"}, "fallenLines": {"line"}, "fleeLines": {"line"}, "pageLines": {"line"}, "clueFlags": {"clue"}, "hubClues": {"clue"},
    "requires": {"boon"}, "offersOneOf": {"boon"}, "requiresFlag": {"flag", "clue"}, "setsFlags": {"flag", "clue"}, "needsFlags": CONDITION, "blocksFlags": CONDITION,
}
# "roomId", "bossId", "clueIds" and other members named after a kind follow the same rule without being listed.
NAMED_KIND = re.compile(r"(?:\w*[a-z])??(enemy|boss|boon|room|line|flag|clue|chapter)Ids?", re.IGNORECASE)
# Members that hold names from the code; "move_speed" or "boss_intro" is not an id there.
CODE_NAMES = {"stat", "behaviour", "mechanic", "scene", "archetype", "kind", "telegraph", "school"}


def kind_of(text):
    match = ID.fullmatch(text)
    return (match.group(1) or match.group(2)) if match else None


def clip_against_move(clip, move):
    """What a baked clip (a row of BAKED) no longer has in common with the move it shows. The game stretches each phase of a clip over the same
    phase of the move, so an old one still plays in time; but his strides were made for the old lunge, and what he does in 150 ticks looks
    hurried in 50."""
    startup, active, recovery = (int(move.get(key, 0)) for key in ("startup", "active", "recovery"))
    share = clip.get("share", 0)                             # one of so many equal parts of the startup
    want = [startup // share, 0, startup // share] if share else [startup, active, startup + active + recovery]
    have = [clip.get("startup", 0), clip.get("active", 0), clip.get("frames", 0)]
    told = [] if want == have else ["made for startup, active, total %s, and %s now has %s" % (have, move.get("id"), want)]
    if abs(clip.get("lunge", 0.0) - float(move.get("lunge", 0.0))) > 0.005 and not share:
        told.append("made for a lunge of %s m, and %s now has %s" % (clip.get("lunge", 0.0), move.get("id"), move.get("lunge", 0.0)))
    return told


def allowed_kinds(member):
    match = NAMED_KIND.fullmatch(member)
    return FIELD_KINDS.get(member) or ({"ch" if match.group(1).lower() == "chapter" else match.group(1).lower()} if match else None)


def as_list(value):
    return value if isinstance(value, list) else [value]


class Report:
    def __init__(self):
        self.errors, self.warnings = [], []
        self.unmerged = []                       # folders without any JSON file
        self.missing = []                        # those folders, and the kinds that a present folder does not define
        self.waiting = defaultdict(set)          # folder -> ids that cannot be checked until it is merged
        self.defined = defaultdict(dict)         # kind -> id -> where


class Validator:
    def __init__(self, root, extra=None):
        self.root, self.report = root, Report()
        self.sources = [root / "Content/Data"] + ([Path(extra)] if extra else [])
        self.references = []                     # (kind, id, where, member name)
        self.objects = defaultdict(dict)         # kind -> id -> the JSON object that defines it
        self.later = defaultdict(list)           # enemy -> what he learns with later chapters
        self.clue_sources = defaultdict(list)    # clue -> where the player finds it
        self.hub_talk = set()                    # clues that a line in the hub gives
        self.set_by_data = {}                    # flag -> where
        self.kits, self.ranks_used = {}, []      # rank -> where; (rank, where)
        self.stories, self.speakers = [], set()  # (the "story" of a chapter, where); everybody who has a line
        self.writes = []                         # (the writing that a line asks for, where)
        self.heard = []                          # (the sound that a line brings, where)

    def files(self, folder):
        """(path below the data folder, path) of every JSON file in it. A file of --extra gives way to the real one of the same name."""
        found = {}
        for source in self.sources:
            for path in sorted((source / folder).rglob("*.json")):
                found.setdefault(path.relative_to(source).as_posix(), path)
        return list(found.items())

    def load(self, where, path):
        def no_duplicates(pairs):
            seen = dict(pairs)
            if len(seen) != len(pairs):
                raise ValueError("duplicate member name")
            return seen

        def no_constants(name):
            raise ValueError("%s is not valid JSON" % name)

        try:
            return json.loads(path.read_bytes().decode("utf-8-sig"), object_pairs_hook=no_duplicates, parse_constant=no_constants)
        except ValueError as error:              # covers bad UTF-8 as well
            self.report.errors.append("%s: %s" % (where, error))
            return None

    def define(self, kind, name, where):
        known = self.report.defined[kind]
        if name in known:
            self.report.errors.append("%s: %s is already defined at %s" % (where, name, known[name]))
        else:
            known[name] = where

    def identify(self, name, folder, where, owner):
        kind = kind_of(name)
        if folder == "enemies" and re.search(r"\.later\[\d+\]\.id$", where):       # what somebody who is there already learns with a later chapter (section 14)
            self.references.append((kind or "enemy", name, where, "id"))
            if isinstance(owner, dict):
                self.later[name].append(owner)
        elif kind is None:
            if PREFIX.match(name):
                self.report.errors.append("%s: id '%s' is not lower snake case" % (where, name))
            elif name != "player":               # the only fighter that is neither an enemy nor a boss
                self.report.warnings.append("%s: id '%s' has none of the agreed prefixes" % (where, name))
        elif HOME.get(kind) == folder:
            self.define(kind, name, where)
            self.objects[kind].setdefault(name, owner)
        elif kind != "move":                     # moves are checked inside their fighter
            self.references.append((kind, name, where, "id"))

    def check_kit(self, kit, where):
        """A kit gives one rank its moves, the right to brace and its parry window."""
        rank = kit.get("rank")
        if rank not in RANKS:
            return                               # reported by member() when present, and by the loader when absent
        if rank in self.kits:
            self.report.errors.append("%s: rank '%s' already has a kit at %s" % (where, rank, self.kits[rank]))
        self.kits.setdefault(rank, where)
        for index, up in enumerate(as_list(kit.get("higher"))):         # who has risen beyond the last kit keeps it, with more health
            if isinstance(up, dict) and up.get("rank") in RANKS:
                self.kits.setdefault(up["rank"], "%s.higher[%d]" % (where, index))
        for name, first in UNLOCKS.items():
            unlocked = RANKS.index(rank) >= RANKS.index(first)
            if name in kit and bool(kit[name]) != unlocked:
                self.report.errors.append("%s.%s: %s for %s, but this is unlocked %s %s" % (
                    where, name, json.dumps(kit[name]), rank, "from" if unlocked else "only from", first))

    # Moves belong to one fighter, so the same move id may appear in two fighters but not twice in one.
    def collect_moves(self, node, where, found):
        if isinstance(node, dict):
            for key, value in node.items():
                if key == "moves" and isinstance(value, list):
                    for index, move in enumerate(value):
                        if isinstance(move, dict) and isinstance(move.get("id"), str):
                            place = "%s.moves[%d]" % (where, index)
                            if move["id"] in found:
                                self.report.errors.append("%s: %s appears twice in this fighter" % (place, move["id"]))
                            found[move["id"]] = place
                else:
                    self.collect_moves(value, where, found)
        elif isinstance(node, list):
            for value in node:
                self.collect_moves(value, where, found)
        return found

    def move_ids(self, node):
        if isinstance(node, dict):
            own = [m["id"] for m in as_list(node.get("moves")) if isinstance(m, dict) and isinstance(m.get("id"), str)]
            return own + [name for value in node.values() for name in self.move_ids(value)]
        return [name for value in node for name in self.move_ids(value)] if isinstance(node, list) else []

    def check_move(self, name, where, moves):
        if name not in (moves or {}):
            self.report.errors.append("%s: move '%s' does not exist in this fighter" % (where, name))

    def walk(self, node, folder, where, moves, member=""):
        if isinstance(node, dict):
            if folder == "combat" and member == "kits":
                self.check_kit(node, where)
            if moves is None and ("fighter" in node or any(isinstance(m, dict) for m in as_list(node.get("moves")))):
                moves = self.collect_moves(node, where, {})
            for key, value in node.items():
                self.member(node, key, value, folder, "%s.%s" % (where, key), moves)
        elif isinstance(node, list):
            for index, value in enumerate(node):
                self.walk(value, folder, "%s[%d]" % (where, index), moves, member)
        elif isinstance(node, str) and WRONG_ACCOUNT.search(node):
            self.report.errors.append("%s: 帐 is for tents; an account book is 账" % where)
        elif isinstance(node, str) and kind_of(node) == "move":
            self.check_move(node, where, moves)
        elif isinstance(node, str) and kind_of(node):
            self.references.append((kind_of(node), node, where, member))

    def member(self, owner, key, value, folder, where, moves):
        if key == "id" and isinstance(value, str):
            self.identify(value, folder, where, owner)
            return
        if kind_of(key):
            self.identify(key, folder, where, value)     # an object keyed by id
        if key == "next" and isinstance(value, str) and value and not str(owner.get("id", "")).startswith("line_"):
            self.check_move(value, where, moves)
            return
        if key == "moves" and all(isinstance(m, str) for m in as_list(value)):
            for name in as_list(value):
                self.check_move(name, where, moves)
            return
        if key in RANK_FIELDS and isinstance(value, str) and value:
            if value not in RANKS:
                self.report.errors.append("%s: '%s' is not a rank (%s)" % (where, value, ", ".join(RANKS)))
            elif folder == "run" and key in ("startRank", "promotesTo"):
                self.ranks_used.append((value, where))
        if key in CODE_NAMES or key in RANK_FIELDS:
            return
        allowed = allowed_kinds(key)
        for name in [one for part in as_list(value) for one in (part if isinstance(part, list) else [part])]:      # "groups" and "deck" are lists of lists
            if allowed is CONDITION and isinstance(name, str) and name.startswith("fact_"):
                continue
            if allowed and isinstance(name, str) and name and kind_of(name) not in allowed:
                self.report.errors.append("%s: '%s' is not an id of kind %s" % (where, name, " or ".join(sorted(allowed))))
        # A hidden room lists the clues that open it; every other room lists the clues that are found in it.
        found_here = key == "clueFlags" and owner.get("kind") != "hidden"
        if key in ("setsFlags", "wellFlag") or found_here:          # wellFlag: the engine sets it when an encounter went as well as possible
            for name in as_list(value):
                if isinstance(name, str) and kind_of(name) == "clue":
                    self.clue_sources[name].append(where)
                    if owner.get("scene") == "hub":
                        self.hub_talk.add(name)
                if isinstance(name, str) and kind_of(name):
                    self.report.defined[kind_of(name)].setdefault(name, where)
                    self.set_by_data.setdefault(name, where)
        else:
            self.walk(value, folder, where, moves, key)

    def flags_from_code(self):
        """Flags that the rules set themselves (section 8), each only when the code that sets it is really there.
        Only HataCore counts: the review tools of the engine layer set flags too, but in a made-up profile."""
        source = "\n".join(p.read_text(encoding="utf-8", errors="replace") for p in sorted((self.root / "Source/HataCore").rglob("*.cpp")))
        flags = {name: "a SetFlag call" for name in re.findall(r'SetFlag\(\s*"(flag_[a-z0-9_]+)"', source)}
        if '"_cleared"' in source:
            flags.update({"flag_%s_cleared" % chapter: "RunDirector::DefeatBoss" for chapter in self.report.defined["ch"]})
        for name, room in self.objects["room"].items():
            if room.get("kind") != "hidden":
                continue
            if '"_found"' in source:
                flags["flag_%s_found" % name[len("room_"):]] = "RunDirector::Enter"
            if "SyncClues" in source and isinstance(room.get("requiresFlag"), str):
                flags[room["requiresFlag"]] = "RunDirector::SyncClues"
        return flags

    def check_hidden_rooms(self):
        """The player must be able to find enough clues outside the room itself."""
        needed = set()
        for name, room in self.objects["room"].items():
            if room.get("kind") != "hidden":
                continue
            where = self.report.defined["room"][name]
            clues = [c for c in as_list(room.get("clueFlags", [])) if isinstance(c, str)]
            needed.update(clues)
            if not room.get("requiresFlag"):
                self.report.errors.append("%s: hidden room %s has no requiresFlag" % (where, name))
            if len(clues) < CLUES_TO_OPEN:
                self.report.errors.append("%s: hidden room %s names %d clues, but %d are needed to open it" % (where, name, len(clues), CLUES_TO_OPEN))
        for name, chapter in self.objects["ch"].items():
            for clue in as_list(chapter.get("hubClues", [])):
                # A clue that nothing gives at all is reported with the other undefined ids.
                if clue in self.clue_sources and clue not in self.hub_talk:
                    self.report.errors.append("%s: %s expects %s from a talk in the hub, but no line with the scene 'hub' sets it" % (
                        self.report.defined["ch"][name], name, clue))
        for clue in sorted(set(self.clue_sources) - needed):
            self.report.warnings.append("%s: %s can be found, but no hidden room asks for it" % (self.clue_sources[clue][0], clue))

    def check_stories(self, documents):
        """What a narrative file says about its chapter: the people in it must have lines, and a clue should have words."""
        for where, document in documents:
            if isinstance(document, dict):
                self.speakers.update(line["speaker"] for line in as_list(document.get("lines", [])) if isinstance(line, dict) and isinstance(line.get("speaker"), str))
                self.writes += [(line["write"], "%s: %s" % (where, line.get("id"))) for line in as_list(document.get("lines", [])) if isinstance(line, dict) and isinstance(line.get("write"), str)]
                self.heard += [(line["sound"], "%s: %s" % (where, line.get("id"))) for line in as_list(document.get("lines", [])) if isinstance(line, dict) and isinstance(line.get("sound"), str)]
                if isinstance(document.get("story"), dict):
                    self.stories.append((document["story"], where + ".story"))
        for story, where in self.stories:
            for name in list(story.get("walkUp", [])) + list(story.get("bossSpeakers", {})):
                if name not in self.speakers:
                    self.report.errors.append("%s: nobody called %s has a line" % (where, name))
            for name in story.get("leaves", {}).values():
                if not any(str(name) in speaker for speaker in self.speakers):
                    self.report.errors.append("%s: nobody whose name contains %s has a line" % (where, name))
            # Whoever is written differently here than over his lines stays at the ferry, and nobody notices.
            for flag, names in story.get("gone", {}).items() if isinstance(story.get("gone", {}), dict) else ():
                for name in as_list(names):
                    if name not in self.speakers:
                        self.report.errors.append("%s.gone.%s: nobody called %s has a line" % (where, flag, name))

    def ending_rooms(self):
        path = self.root / ENDING
        return set(re.findall(r'"(room_\w+)"', path.read_text(encoding="utf-8"))) if path.is_file() else set()

    def check_the_way_to_the_end(self):
        """A chapter goes out when all of its rooms have a map. The room of its ending stands in no chapter, so nobody would miss it before the player stands in front of nothing."""
        built = lambda room: (self.root / MAPS / room.split("_")[1].capitalize() / ("L_%s.umap" % room[len("room_"):])).is_file()
        for name in sorted(self.ending_rooms()):
            chapter = self.objects["ch"].get(name.split("_")[1], {})
            rooms = [room["id"] for room in as_list(chapter.get("rooms", [])) if isinstance(room, dict) and isinstance(room.get("id"), str) and kind_of(room["id"]) == "room"]
            if rooms and all(built(room) for room in rooms) and not built(name):
                self.report.errors.append("%s: every room of %s has a map, and %s has none: the ending is played there" % (MAPS, name.split("_")[1], name))

    def check_words_for_clues(self):
        worded = {clue for story, _ in self.stories for clue in story.get("clues", {})}
        for clue in sorted(set(self.clue_sources) - worded) if self.stories else []:
            self.report.warnings.append("%s: %s has no words in the story of its chapter" % (self.clue_sources[clue][0], clue))

    def check_writings(self):
        """What a line asks him to write must be drawn, and whoever speaks while he writes must be somebody who speaks elsewhere, too."""
        writings, books = {}, [(where, self.load(where, path)) for where, path in self.files(STORY)]                 # strokes_chapter5.json adds to strokes.json
        drawn = {one.get("char") for _, document in books if isinstance(document, dict) for one in as_list(document.get("characters", [])) if isinstance(one, dict)}
        for where, document in books:
            if not re.fullmatch(STORY + r"/strokes(_\w+)?\.json", where):
                self.report.errors.append("%s: only strokes.json belongs in %s/, and strokes_<something>.json" % (where, STORY))
            elif isinstance(document, dict):
                for one in as_list(document.get("writings", [])):
                    name = one.get("id") if isinstance(one, dict) else None
                    if not isinstance(name, str) or not re.fullmatch(r"write_[a-z0-9_]+", name):
                        self.report.errors.append("%s: '%s' must be an id that begins with write_" % (where, name))
                        continue
                    if name in writings:
                        self.report.errors.append("%s: %s is defined twice" % (where, name))
                    writings[name] = where
                    for character in sorted(set(one.get("text", "")) - drawn):
                        self.report.errors.append("%s: %s: nobody has drawn %s" % (where, name, character))
                    for who in ([one["hand"]] if "hand" in one else []) + [said.get("speaker") for said in as_list(one.get("said", []))]:
                        if self.speakers and who not in self.speakers:
                            self.report.errors.append("%s: %s: nobody called %s has a line" % (where, name, who))
                    if any(WRONG_ACCOUNT.search(said.get("text", "")) for said in as_list(one.get("said", []))):
                        self.report.errors.append("%s: %s: 帐 is for tents; an account book is 账" % (where, name))
        for name, where in self.writes:
            if name not in writings:
                self.report.errors.append("%s: %s is not in %s/strokes.json" % (where, name, STORY))
        for name in sorted(set(writings) - {name for name, _ in self.writes}):
            self.report.warnings.append("%s: no line asks him to write %s" % (writings[name], name))

    def check_sounds(self):
        """A line may ask for a sound that is not made yet. It plays without it, and this says so."""
        path = self.root / SOUNDS
        cues = set(json.loads(path.read_text(encoding="utf-8")).get("cues", {})) if path.is_file() else None
        for name, where in self.heard if cues is not None else []:
            if name not in cues:
                self.report.warnings.append("%s: %s has no cue '%s' yet; until then nothing is heard there" % (where, SOUNDS, name))

    def check_other_bodies(self, bodies):
        """A body with insteadOf is worn by somebody who has one already, in the rooms of inRooms and nowhere else (section 11.3)."""
        errors, taken, waiting = self.report.errors, {}, set()
        for where, body in bodies:
            place, stands_for, rooms = "%s: '%s'" % (where, body.get("id")), body.get("insteadOf"), body.get("inRooms")
            if stands_for is None and rooms is None:
                continue
            if not stands_for or not isinstance(rooms, list) or not rooms:
                errors.append("%s: insteadOf and inRooms belong together: whose place he takes, and where" % place)
                continue
            other = next((one for _, one in bodies if one.get("id") == stands_for), None)
            if other is None or other is body or "insteadOf" in other:
                errors.append("%s: insteadOf must be the id of another body, without enemy_, that takes nobody's place itself; there is no such '%s'" % (place, stands_for))
            for room in rooms:
                if room not in self.report.defined["room"] and room not in self.ending_rooms():
                    chapter = re.match(r"room_(ch\d)_", str(room))
                    if chapter and chapter.group(1) not in self.report.defined["ch"]:
                        waiting.add((where, room))
                    else:
                        errors.append("%s: inRooms: %s is not defined" % (place, room))
                if (stands_for, room) in taken:
                    errors.append("%s: '%s' takes the place of '%s' in %s already" % (place, taken[stands_for, room], stands_for, room))
                taken.setdefault((stands_for, room), body.get("id"))
        self.report.warnings += ["%s: %s is not made yet; until then nobody wears the bodies for it" % one for one in sorted(waiting)]

    def check_who_is_first(self, bodies):
        """The first one of a kind in a room can be somebody of whom people speak, and with unless he is it only until that flag is set (section 11.3)."""
        errors, known = self.report.errors, {body.get("id") for _, body in bodies}
        for where, body in bodies:
            place, first, unless = "%s: '%s'" % (where, body.get("id")), body.get("first"), body.get("unless")
            if first is None and unless is None:
                continue
            if not isinstance(first, dict) or not first:
                errors.append("%s: first must name a room and who is the first of them there%s" % (place, "; unless alone says nothing" if first is None else ""))
                continue
            for room, who in first.items():
                if who not in known or who == body.get("id"):
                    errors.append("%s: first: %s: there is no other body '%s'" % (place, room, who))
                if room not in body.get("inRooms", self.report.defined["room"]):
                    errors.append("%s: first: nobody looks like this in %s" % (place, room))
            if unless is not None and "narrative" not in self.report.unmerged and unless not in self.report.defined["flag"]:
                errors.append("%s: unless: %s is never set, so he would be there for ever" % (place, unless))

    def check_bodies(self):
        """Every fighter needs a body, a stance and a clip for each of his moves; borrowed ones will do (section 11)."""
        errors, files = self.report.errors, self.files(BODIES)
        if not files:
            if (self.root / CLIPS).is_file():
                errors.append("%s/ is missing: nobody would have a body" % BODIES)
            return
        clips = set(re.findall(r'^\t\{TEXT\("(\w+)"\), \d', (self.root / CLIPS).read_text(encoding="utf-8"), re.M)) if (self.root / CLIPS).is_file() else set()
        art = self.root / "SourceArt/asset_manifest.json"
        meshes = set(json.loads(art.read_text(encoding="utf-8"))) if art.is_file() else None
        styles, bodies, called = {}, {}, {}
        documents = [(where, self.load(where, path)) for where, path in files]
        for where, document in documents:
            for style in as_list((document or {}).get("styles", [])):
                if style.get("id") in styles:
                    errors.append("%s: style '%s' is defined twice" % (where, style.get("id")))
                styles[style.get("id")] = style
        for name, style in styles.items():
            seen, at = [], name
            while at and at in styles and at not in seen:
                seen.append(at)
                at = styles[at].get("base")
            if at:
                errors.append("style '%s': %s" % (name, "goes round in circles" if at in seen else "there is no style '%s' to take clips from" % at))
            elif clips and not any(clip.startswith(one + "_") for one in seen for clip in clips):
                errors.append("style '%s' has no clips, neither of its own nor of a base" % name)
            if style.get("strike") and clips and style["strike"] not in clips:
                errors.append("style '%s': there is no clip '%s'" % (name, style["strike"]))
        for where, document in documents:
            errors += ["%s: there is no mesh '%s' to stand in for %s" % (where, there, wanted) for wanted, there in (document or {}).get("props", {}).items() if meshes and there not in meshes]
            for body in as_list((document or {}).get("bodies", [])) + as_list((document or {}).get("heroes", [])):
                name, hero = str(body.get("id")), body in as_list(document.get("heroes", []))
                place = "%s: '%s'" % (where, name)
                if not re.fullmatch(r"[a-z0-9_]+", name) or re.match(r"(enemy|boss|npc)_", name):
                    errors.append("%s must be lower snake case without enemy_, boss_ or npc_" % place)
                if not hero:
                    if name in bodies:
                        errors.append("%s is defined twice" % place)
                    bodies[name] = body
                    for alias in body.get("names", []):
                        if alias in called:
                            errors.append("%s: %s is already the name of '%s'" % (place, alias, called[alias]))
                        called[alias] = name
                errors += ["%s: there is no mesh '%s'" % (place, mesh) for mesh in [body.get("mesh"), body.get("mask"), body.get("brokenMask")] + body.get("wear", []) if mesh and meshes and mesh not in meshes]
                if body.get("style") not in styles:
                    errors.append("%s: there is no style '%s'" % (place, body.get("style")))
                if body.get("style") == "hub" and body.get("pose") not in RESTING and body.get("pose") not in clips:
                    errors.append("%s: pose must be one of %s, or a clip" % (place, ", ".join(RESTING)))
                errors += ["%s: %s: there is no clip '%s'" % (place, room, pose) for room, pose in body.get("rooms", {}).items() if clips and not {pose, "hub_%s" % pose} & clips]
                if body.get("mask") and body["mask"] not in body.get("wear", []):
                    errors.append("%s: the mask is no piece of wear, so it cannot come off" % place)
                errors += ["%s: %s: there is no clip '%s'" % (place, move, clip) for move, clip in body.get("clips", {}).items() if clips and clip not in clips]
                errors += ["%s: %s" % (place, wrong) for wrong in self.wrong_with_his_things(body, meshes, clips)]
            for thing in as_list((document or {}).get("things", [])):
                place, flag = "%s: the thing of %s" % (where, thing.get("flag")), thing.get("flag")
                if "narrative" not in self.report.unmerged and flag not in self.report.defined["flag"]:
                    errors.append("%s: that flag is never set, so it can never be seen" % place)
                if thing.get("place") != "hub":
                    errors.append("%s: place must be hub, nowhere else are they put up" % place)
                errors += ["%s: %s must be the whole path of an asset, /Game/... or /Engine/..." % (place, key) for key in ("mesh", "material") if not str(thing.get(key, "" if key == "mesh" else "/Game/")).startswith(("/Game/", "/Engine/"))]
        rows = [(where, body) for where, document in documents for body in as_list((document or {}).get("bodies", [])) if isinstance(body, dict)]
        self.check_other_bodies(rows)
        self.check_who_is_first(rows)
        # Two who are one boss (section 12.2): each has a body of his own and strikes with the moves of the boss and his own; the boss himself has none.
        shared = {one["id"]: boss for boss in self.objects["boss"].values() for one in as_list(boss.get("members", [])) if isinstance(one, dict) and one.get("id")}
        for kind in ("enemy", "boss", "ally"):
            for name, fighter in self.objects[kind].items():
                if fighter.get("members"):
                    continue
                body = bodies.get(name if kind == "ally" else name[len(kind) + 1:])       # an ally has a second body, for when he only speaks
                if body and kind == "boss":                                               # and a boss who has been seen before may have one to fight in, in his own room
                    his = {room.get("id") for chapter in self.objects["ch"].values() if chapter.get("bossId") == name for room in as_list(chapter.get("rooms", [])) if room.get("kind") == "boss"}
                    body = next((one for one in bodies.values() if one.get("insteadOf") == body["id"] and his & set(one.get("inRooms", []))), body)
                if body is None:
                    errors.append("%s: %s has no body in %s/" % (self.report.defined[kind][name], name, BODIES))
                    continue
                stand_ins = body.get("clips", {})
                moves = self.move_ids(fighter) + self.move_ids(self.later.get(name, [])) + [move["id"] for move in as_list(shared.get(name, {}).get("moves", []))]
                errors += ["%s: %s has no clip; name one that exists under clips of '%s' in %s/" % (self.report.defined[kind][name], move, body["id"], BODIES)
                           for move in sorted(set(moves)) if clips and move not in stand_ins and move[len("move_"):] not in clips]
                errors += ["%s/: '%s' names a clip for %s, which he does not have" % (BODIES, body["id"], move) for move in stand_ins if move not in moves]

    def wrong_with_his_things(self, body, meshes, clips):
        """His swords in their sheaths, what he carries, and the clips that stand for a state (section 11.3)."""
        states = body.get("states", {})
        wrong = ["states: there is no clip '%s' for %s" % (clip, state) for state, clip in states.items() if clips and clip not in clips]
        if ("sheaths" in body) != ("calm" in states):
            wrong.append("sheaths and the state calm belong together: how he stands there without a blade in his hand")
        wrong += ["sheaths: a place on the pelvis is x, y, z and a turn of four numbers" for place in body.get("sheaths", []) if len(place) != 7 or abs(sum(n * n for n in place[3:]) - 1) > 0.01]
        kits = {mesh for path in self.root.glob("SourceArt/rooms/kits/*.json") for mesh in json.loads(path.read_text(encoding="utf-8"))}
        for thing in body.get("carries", []):
            if meshes and thing.get("mesh") not in meshes | kits:
                wrong.append("carries: there is no mesh '%s'" % thing.get("mesh"))
            if len(thing.get("at", [])) != 3:
                wrong.append("carries: at is where it is, in metres: ahead, to his right, up")
            if "givenOn" in thing and "narrative" not in self.report.unmerged and thing["givenOn"] not in self.report.defined["line"]:
                wrong.append("carries: givenOn: '%s' is not defined, so he would never give it away" % thing["givenOn"])
        return wrong

    def check_clips(self):
        """Every clip that was made for a move is as long as that move, phase by phase, and as far as it leaps."""
        path, moves = self.root / BAKED, {}
        if not path.is_file():
            return                                           # the art is not everywhere where the data is

        def visit(node, where):
            if isinstance(node, dict) and str(node.get("id", "")).startswith("move_") and "startup" in node:
                moves[node["id"]] = (where, node)
            for value in node.values() if isinstance(node, dict) else node if isinstance(node, list) else []:
                visit(value, where)
        for folder in ("combat", "enemies", "bosses"):       # not the files of --extra: the clips are made for the real ones
            for file in sorted((self.root / "Content/Data" / folder).glob("*.json")):
                visit(self.load("%s/%s" % (folder, file.name), file), "%s/%s" % (folder, file.name))
        for name, clip in sorted(json.loads(path.read_text(encoding="utf-8")).get("clips", {}).items()):
            if clip.get("move") in moves:
                where, move = moves[clip["move"]]
                self.report.errors += ["%s: the clip %s was %s; run SourceArt/scripts/anim_build.py and Tools/Editor/import_anim.py" % (where, name, told) for told in clip_against_move(clip, move)]

    def run(self):
        report = self.report
        for folder in FOLDERS:
            files = self.files(folder)
            if not files:
                report.unmerged.append(folder)
                report.missing.append(folder)
                continue
            documents = [(where, self.load(where, path)) for where, path in files]
            # Kits may live in another file than the moves, but both belong to the player.
            moves = None
            if folder == "combat":
                moves = {name: where for where, document in documents for name in self.move_ids(document)}
            if folder == "narrative":
                self.check_stories(documents)
            for where, document in documents:
                if document is not None:
                    self.walk(document, folder, where, moves if folder == "combat" and not self.move_ids(document) else None)
            report.missing += ["%s (no %s)" % (folder, "chapter" if kind == "ch" else kind) for kind in EXPECTED[folder] if not report.defined[kind]]
        for where, path in self.files("."):
            folder = where.split("/")[0]
            if folder == AUDIO:
                document = self.load(where, path)
                if document is not None:
                    self.walk(document, AUDIO, where, None)
            elif folder not in FOLDERS + (BODIES, STORY):
                report.errors.append("%s: not in one of the agreed folders %s" % (where, ", ".join(FOLDERS + (BODIES, STORY, AUDIO))))

        if "run" not in report.unmerged:
            self.check_hidden_rooms()
            self.check_words_for_clues()
        self.check_writings()
        self.check_sounds()
        self.check_bodies()
        self.check_clips()
        for rank, where in self.ranks_used:
            if rank not in self.kits and "combat" not in report.unmerged:
                report.errors.append("%s: rank '%s' has no kit in combat/" % (where, rank))
        code_flags = self.flags_from_code()
        for name, where in self.set_by_data.items():
            if name in code_flags:
                report.errors.append("%s: %s is set by %s; data may only read it" % (where, name, code_flags[name]))
        # The boons of a chapter are a file of their own, and may come after its rooms.
        early = {name: chapter for chapter, data in self.objects["ch"].items() if not any(boon.get("fromChapterId") == chapter for boon in self.objects["boon"].values())
                 for room in as_list(data.get("rooms", [])) if isinstance(room, dict) for name in as_list(room.get("offersOneOf", []))}
        self.check_the_way_to_the_end()
        ending = self.ending_rooms()
        for kind, name, where, member in self.references:
            if name in report.defined[kind] or (kind == "flag" and name in code_flags) or (kind == "room" and name in ending and where.startswith("narrative/")):
                continue
            if kind == "ally" and ".mechanicState." in where:
                continue                                                    # ally_shield, ally_falls: what a body does, not a man
            home = {"flag": "narrative", "clue": "run"}.get(kind) or HOME.get(kind)
            if home in report.unmerged:
                report.waiting[home].add(name)
            elif kind == "ch" and member == "fromChapterId" and (where.startswith("combat/") or ".later[" in where):
                report.warnings.append("%s: %s is not made yet; until then this changes nothing" % (where, name))
            elif member == "offersOneOf" and name in early:
                report.warnings.append("%s: %s is not made yet, like every boon of %s; until then the room promises nothing" % (where, name, early[name]))
            elif kind == "flag" and member == "blocksFlags":
                report.warnings.append("%s: %s is never set, so it never blocks anything" % (where, name))
            elif kind == "flag":
                report.errors.append("%s: %s is never set by data or code, so this can never happen" % (where, name))
            else:
                report.errors.append("%s: %s is not defined" % (where, name))
        return report


def validate(root, extra=None):
    return Validator(Path(root), extra).run()


def summary(report, strict=False):
    """Returns (exit status, last line of the output). Build/Scripts/package.py reads both."""
    counts = "%d errors, %d warnings" % (len(report.errors), len(report.warnings))
    if report.missing:
        counts += ", missing: " + ", ".join(report.missing)
    if report.errors or (strict and report.missing):
        return 1, "data: FAIL, " + counts
    if report.missing:
        return 3, "data: %s, %s" % ("NOTHING CHECKED" if len(report.unmerged) == len(FOLDERS) else "PARTIAL", counts)
    return 0, "data: PASS, " + counts


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--strict", action="store_true", help="also fail while a part is missing")
    parser.add_argument("--extra", type=Path, help="another folder of data that is checked together with Content/Data")
    options = parser.parse_args()
    report = validate(options.root, options.extra)
    for text in report.errors:
        print("ERROR  " + text)
    for text in report.warnings:
        print("WARN   " + text)
    for folder in report.unmerged:
        print("%s  %s/ is not merged yet; ids that wait for it: %s" % ("ERROR" if options.strict else "SKIP ", folder, ", ".join(sorted(report.waiting[folder])) or "none"))
    print("defined: " + ", ".join("%d %s" % (len(report.defined[k]), k) for k in ("enemy", "boss", "ch", "room", "boon", "line", "flag", "clue")))
    code, line = summary(report, options.strict)
    print(line)
    return code


if __name__ == "__main__":
    sys.exit(main())
