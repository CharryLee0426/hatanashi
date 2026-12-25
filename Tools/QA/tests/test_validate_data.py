import json
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

QA = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(QA))
import validate_data  # noqa: E402

ENEMY = {"id": "enemy_spear", "moves": [{"id": "move_thrust", "next": "move_sweep"}, {"id": "move_sweep"}]}
BOSS = {"id": "boss_gonzo", "moves": [{"id": "move_thrust"}], "phases": [{"moves": ["move_thrust"], "mechanic": "spear_stuck"}]}
CHAPTER = {"id": "ch1", "bossId": "boss_gonzo", "startRank": "peasant", "promotesTo": "ashigaru", "rooms": [
    {"id": "room_field", "enemies": ["enemy_spear"], "clueFlags": ["clue_rope"]},
    {"id": "room_shrine", "kind": "story", "clueFlags": ["clue_statue"]},
    {"id": "room_well", "kind": "hidden", "clueFlags": ["clue_rope", "clue_statue", "clue_nun"], "requiresFlag": "flag_well_open"}]}
BOONS = [{"id": "boon_step", "behaviour": "room_ward", "mods": [{"stat": "move_speed", "add": 1}]}, {"id": "boon_step_2", "requires": ["boon_step"], "minRank": "samurai"}]
LINES = [{"id": "line_a", "next": "line_b", "scene": "boss_intro", "chapter": "ch1", "setsFlags": ["flag_met", "clue_nun"]},
         {"id": "line_b", "killedBy": "boss_gonzo", "roomId": "room_field", "text": "他进了营帐，翻开账册。",
          "needsFlags": ["flag_met", "clue_rope", "room_well", "flag_ch1_cleared", "flag_well_found", "flag_well_open", "fact_run_depth_2"]}]
KITS = [{"rank": "peasant", "light": "move_sickle", "canBrace": False, "parryWindow": 0},
        {"rank": "ashigaru", "light": "move_sickle", "canBrace": True, "parryWindow": 0},
        {"rank": "samurai", "light": "move_sickle", "canBrace": True, "parryWindow": 8}]
PLAYER = {"id": "player", "kits": KITS, "moves": [{"id": "move_sickle", "next": "move_sickle"}]}
RULES = """
profile.SetFlag(Join("flag_", chapter->id, "_cleared")); profile.SetFlag(Join("flag_", id, "_found")); void RunDirector::SyncClues() {}
"""


def with_hidden(**changes):
    return {"chapters": [dict(CHAPTER, rooms=CHAPTER["rooms"][:2] + [dict(CHAPTER["rooms"][2], **changes)])]}


class ValidateData(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.rules = self.root / "Source/HataCore/Private/Run.cpp"
        self.rules.parent.mkdir(parents=True)
        self.rules.write_text(RULES, encoding="utf-8")
        self.write("combat/player.json", PLAYER)
        self.write("enemies/chapter1.json", [ENEMY])
        self.write("bosses/gonzo.json", BOSS)
        self.write("run/chapters.json", {"chapters": [CHAPTER]})
        self.write("run/boons.json", {"boons": BOONS})
        self.write("narrative/chapter1.json", {"version": 1, "lines": LINES})

    def write(self, name, content):
        path = self.root / "Content/Data" / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content if isinstance(content, str) else json.dumps(content, ensure_ascii=False), encoding="utf-8")

    def errors(self):
        return validate_data.validate(self.root).errors

    def assert_error(self, *parts):
        errors = self.errors()
        self.assertEqual(1, len(errors), errors)
        for part in parts:
            self.assertIn(part, errors[0])

    def test_good_data_passes(self):
        report = validate_data.validate(self.root)
        self.assertEqual(([], [], []), (report.errors, report.warnings, report.unmerged))
        self.assertEqual({"enemy_spear"}, set(report.defined["enemy"]))

    def test_unknown_enemy_in_room(self):
        self.write("run/chapters.json", {"chapters": [dict(CHAPTER, rooms=CHAPTER["rooms"] + [{"id": "room_x", "enemies": ["enemy_ghost"]}])]})
        self.assert_error("run/chapters.json", "enemy_ghost is not defined")

    def test_value_without_prefix(self):
        self.write("run/chapters.json", {"chapters": [dict(CHAPTER, bossId="gonzo")]})
        self.assert_error("'gonzo' is not an id of kind boss")

    def test_unknown_boss_boon_and_line(self):
        self.write("run/boons.json", {"boons": [{"id": "boon_a", "requires": ["boon_missing"]}]})
        self.assert_error("boon_missing is not defined")
        self.write("run/boons.json", {"boons": BOONS})
        self.write("narrative/chapter1.json", {"lines": LINES + [{"id": "line_c", "next": "line_missing", "killedBy": "boss_nobody"}]})
        self.assertEqual(2, len(self.errors()))

    def test_moves_are_scoped_to_their_fighter(self):
        self.write("enemies/chapter1.json", [ENEMY, {"id": "enemy_other", "moves": [{"id": "move_jab", "next": "move_sweep"}]}])
        self.assert_error("move 'move_sweep' does not exist in this fighter")

    def test_kit_with_unknown_move(self):
        self.write("combat/player.json", dict(PLAYER, kits=[dict(KITS[0], heavy="move_missing")] + KITS[1:]))
        self.assert_error("kits[0].heavy", "move 'move_missing' does not exist in this fighter")

    def test_kits_in_their_own_file(self):
        self.write("combat/player.json", {"id": "player", "moves": PLAYER["moves"]})
        self.write("combat/kits.json", {"kits": KITS})
        self.assertEqual([], self.errors())
        self.write("combat/kits.json", {"kits": [dict(KITS[0], light="move_missing")] + KITS[1:]})
        self.assert_error("combat/kits.json", "move 'move_missing' does not exist")

    def test_kit_rights_follow_the_ranks(self):
        for changed, reason in ((dict(KITS[0], canBrace=True), "only from ashigaru"), (dict(KITS[1], canBrace=False), "from ashigaru"),
                                (dict(KITS[1], parryWindow=6), "only from samurai"), (dict(KITS[2], parryWindow=0), "from samurai")):
            with self.subTest(changed):
                self.write("combat/player.json", dict(PLAYER, kits=[changed if k["rank"] == changed["rank"] else k for k in KITS]))
                self.assert_error("combat/player.json", reason)

    def test_every_rank_a_chapter_uses_needs_one_kit(self):
        self.write("combat/player.json", dict(PLAYER, kits=KITS[:1]))
        self.assert_error("promotesTo", "rank 'ashigaru' has no kit")
        self.write("combat/player.json", dict(PLAYER, kits=KITS + KITS[:1]))
        self.assert_error("rank 'peasant' already has a kit")
        self.write("combat/player.json", dict(PLAYER, kits=KITS + [{"rank": "shogun"}]))
        self.assert_error("'shogun' is not a rank")

    def test_boss_phase_with_unknown_move(self):
        self.write("bosses/gonzo.json", {"fighter": {"id": "boss_gonzo", "moves": [{"id": "move_thrust"}]}, "phases": [{"moves": ["move_thrust", "move_leap"]}]})
        self.assert_error("move 'move_leap' does not exist")

    def test_duplicate_ids(self):
        self.write("enemies/extra.json", [{"id": "enemy_spear"}])
        self.assert_error("enemy_spear is already defined")
        self.write("enemies/extra.json", [{"id": "enemy_twice", "moves": [{"id": "move_a"}, {"id": "move_a"}]}])
        self.assert_error("move_a appears twice")

    def test_flag_that_nothing_sets(self):
        self.write("narrative/chapter1.json", {"lines": LINES + [{"id": "line_c", "needsFlags": ["flag_never"]}]})
        self.assert_error("flag_never is never set")
        self.write("narrative/chapter1.json", {"lines": LINES + [{"id": "line_c", "blocksFlags": ["flag_never"]}]})
        report = validate_data.validate(self.root)
        self.assertEqual((0, 1), (len(report.errors), len(report.warnings)))
        self.rules.write_text(RULES + 'if (profile.HasFlag("flag_never")) {}', encoding="utf-8")
        self.assertIn("flag_never", str(validate_data.validate(self.root).warnings))     # reading a flag does not create it
        self.rules.write_text(RULES + 'profile.SetFlag("flag_never");', encoding="utf-8")
        self.assertNotIn("flag_never", str(validate_data.validate(self.root).warnings))

    def test_code_flags_count_only_when_the_code_sets_them(self):
        for marker, flag in (('"_cleared"', "flag_ch1_cleared"), ('"_found"', "flag_well_found"), ("SyncClues", "flag_well_open")):
            with self.subTest(marker):
                self.rules.write_text(RULES.replace(marker, "gone"), encoding="utf-8")
                errors = self.errors()
                self.assertTrue(errors)
                self.assertTrue(all(flag + " is never set" in e for e in errors), errors)

    def test_only_hidden_rooms_have_a_found_flag(self):
        self.write("narrative/chapter1.json", {"lines": LINES + [{"id": "line_c", "needsFlags": ["flag_field_found"]}]})
        self.assert_error("flag_field_found is never set")

    def test_data_may_not_set_a_flag_that_the_rules_count_out(self):
        self.write("narrative/chapter1.json", {"lines": LINES + [{"id": "line_c", "setsFlags": ["flag_well_open"]}]})
        self.assert_error("flag_well_open is set by RunDirector::SyncClues")

    def test_clue_from_the_hub_counts_and_the_hidden_room_is_no_source(self):
        self.write("narrative/chapter1.json", {"lines": [dict(LINES[0], setsFlags=["flag_met"]), LINES[1]]})
        self.assert_error("rooms[2].clueFlags", "clue_nun is not defined")

    def test_hub_clues_come_from_a_talk_in_the_hub(self):
        self.write("run/chapters.json", {"chapters": [dict(CHAPTER, hubClues=["clue_nun"])]})
        self.assert_error("chapters[0]", "ch1 expects clue_nun from a talk in the hub")
        self.write("narrative/chapter1.json", {"lines": [dict(LINES[0], scene="hub"), LINES[1]]})
        self.assertEqual([], self.errors())
        self.write("run/chapters.json", {"chapters": [dict(CHAPTER, hubClues=["nun"])]})
        self.assert_error("hubClues", "'nun' is not an id of kind clue")
        self.write("run/chapters.json", {"chapters": [dict(CHAPTER, hubClues=["clue_bell"])]})
        self.assert_error("clue_bell is not defined")

    def test_hidden_room_needs_a_flag_and_two_clues(self):
        self.write("run/chapters.json", with_hidden(clueFlags=["clue_rope"]))
        self.assert_error("names 1 clues, but 2 are needed")
        self.write("run/chapters.json", with_hidden(requiresFlag=""))
        self.assertIn("hidden room room_well has no requiresFlag", str(self.errors()))

    def test_clue_that_opens_nothing_is_a_warning(self):
        self.write("run/chapters.json", with_hidden(clueFlags=["clue_rope", "clue_statue"]))
        report = validate_data.validate(self.root)
        self.assertEqual([], report.errors)
        self.assertEqual(1, len(report.warnings))
        self.assertIn("clue_nun can be found, but no hidden room asks for it", report.warnings[0])

    def test_fields_named_after_a_kind(self):
        for field, value, reason in (("roomId", "room_nowhere", "room_nowhere is not defined"), ("roomId", "field", "'field' is not an id of kind room"),
                                     ("lastRoomIds", ["boss_gonzo"], "not an id of kind room"), ("chapterId", "chapter1", "not an id of kind ch")):
            with self.subTest(field=field, value=value):
                self.write("narrative/chapter1.json", {"lines": [LINES[0], dict(LINES[1], **{field: value})]})
                self.assert_error("lines[1]." + field, reason)
        self.write("narrative/chapter1.json", {"lines": [LINES[0], dict(LINES[1], roomId="", mood="cold", voiceTake=3)]})
        self.assertEqual([], self.errors())

    def test_account_books_are_written_with_the_right_character(self):
        self.write("narrative/chapter1.json", {"lines": [LINES[0], dict(LINES[1], text="先烧帐册，再烧房子。")]})
        self.assert_error("lines[1].text", "账")

    def test_unknown_clue(self):
        self.write("narrative/chapter1.json", {"lines": LINES + [{"id": "line_c", "needsFlags": ["clue_bell"]}]})
        self.assert_error("clue_bell is not defined")

    def test_broken_files(self):
        for text, reason in (("{", "Expecting"), ('{"a": 1, "a": 2}', "duplicate member"), ('{"a": NaN}', "not valid JSON")):
            self.write("combat/extra.json", text)
            self.assert_error("combat/extra.json", reason)
        (self.root / "Content/Data/combat/extra.json").write_bytes(b'{"a": "\xff"}')
        self.assert_error("combat/extra.json", "utf-8")

    def test_bad_id_spelling(self):
        self.write("enemies/chapter1.json", [ENEMY, {"id": "enemy_Big"}])
        self.assert_error("not lower snake case")

    def test_file_outside_the_agreed_folders(self):
        self.write("misc/notes.json", {})
        self.assert_error("misc/notes.json", "not in one of the agreed folders")

    def test_the_audio_map_may_only_name_what_exists(self):
        self.write("audio/events.json", {"boon": {"boonId": "boon_unheard_of"}})
        self.assert_error("audio/events.json", "boon_unheard_of")

    def command(self, *arguments):
        done = subprocess.run([sys.executable, str(QA / "validate_data.py"), "--root", str(self.root)] + list(arguments), stdout=subprocess.PIPE)
        return done.returncode, done.stdout.decode("utf-8")

    def test_only_a_complete_check_ends_with_status_0(self):
        code, output = self.command("--strict")
        self.assertEqual((0, "data: PASS, 0 errors, 0 warnings"), (code, output.splitlines()[-1]))

    def test_unmerged_folder_is_listed(self):
        (self.root / "Content/Data/enemies/chapter1.json").unlink()
        report = validate_data.validate(self.root)
        self.assertEqual(([], ["enemies"], {"enemy_spear"}), (report.errors, report.unmerged, report.waiting["enemies"]))
        code, output = self.command()
        self.assertEqual((3, "data: PARTIAL, 0 errors, 0 warnings, missing: enemies"), (code, output.splitlines()[-1]))
        self.assertIn("enemy_spear", output)
        self.assertEqual(1, self.command("--strict")[0])

    def test_folder_whose_files_define_nothing_is_not_checked_either(self):
        self.write("run/boons.json", {"boons": []})
        code, output = self.command()
        self.assertEqual((3, "data: PARTIAL, 0 errors, 0 warnings, missing: run (no boon)"), (code, output.splitlines()[-1]))

    def test_no_data_at_all(self):
        shutil.rmtree(str(self.root / "Content"))
        code, output = self.command()
        self.assertEqual(3, code)
        self.assertIn("data: NOTHING CHECKED", output.splitlines()[-1])

    # ---- Stories, bodies and a second folder ----

    def test_story_of_a_chapter(self):
        story = {"chapter": "ch1", "goalFlag": "flag_met", "walkUp": ["柊木"], "bossSpeakers": {"权藏": 0}, "leaves": {"flag_met": "孩子"},
                 "clues": {name: {"found": "一句话"} for name in ("clue_rope", "clue_statue", "clue_nun")}}
        lines = [dict(line, speaker=who) for line, who in zip(LINES, ("柊木", "权藏"))] + [{"id": "line_c", "speaker": "垒石头的孩子"}]
        self.write("narrative/chapter1.json", {"story": story, "lines": lines})
        self.assertEqual([], self.errors())
        for change, words in (({"walkUp": ["民夫"]}, "nobody called 民夫"), ({"bossSpeakers": {"玄斋": 0}}, "nobody called 玄斋"), ({"leaves": {"flag_met": "老人"}}, "老人"),
                              ({"unmaskLine": "line_none"}, "line_none is not defined"), ({"revealLine": "line_none"}, "line_none is not defined"), ({"turnLine": "line_none"}, "line_none is not defined"), ({"darkLine": "line_none"}, "line_none is not defined"), ({"fleeLines": ["line_none"]}, "line_none is not defined"), ({"goalFlag": "goal"}, "is not an id of kind flag"),
                              ({"nextGoalFlag": "goal"}, "is not an id of kind flag"), ({"nextGoalFlag": "flag_never"}, "flag_never is never set")):
            with self.subTest(change):
                self.write("narrative/chapter1.json", {"story": dict(story, **change), "lines": lines})
                self.assert_error(words)
        self.write("narrative/chapter1.json", {"story": dict(story, clues={}), "lines": lines})
        self.assertEqual(3, len(validate_data.validate(self.root).warnings))

    def test_bodies(self):
        clips = self.root / validate_data.CLIPS
        clips.parent.mkdir(parents=True)
        clips.write_text("".join('\t{TEXT("%s"), 60, 60, false},\n' % name for name in ("spear_walk", "thrust", "hub_kneel")), encoding="utf-8")
        self.assert_error("bodies/ is missing")
        good = {"styles": [{"id": "spear"}, {"id": "wall", "base": "spear", "strike": "thrust"}, {"id": "hub"}], "bodies": [
            {"id": "spear", "style": "wall", "wear": ["SM_Mask"], "mask": "SM_Mask", "clips": {"move_sweep": "thrust"}}, {"id": "gonzo", "style": "spear"},
            {"id": "nun", "names": ["寂舟"], "style": "hub", "pose": "kneel", "rooms": {"room_ch1_hut": "kneel"}}]}
        self.write("bodies/chapter1.json", good)
        self.assertEqual([], self.errors())

        def body(number, **change):
            return dict(good, bodies=[dict(b, **change) if i == number else b for i, b in enumerate(good["bodies"])])
        for data, words in ((body(0, clips={}), "move_sweep has no clip"), (body(0, clips={"move_sweep": "none"}), "there is no clip 'none'"), (body(1, id="other"), "boss_gonzo has no body"),
                            (body(0, style="drum"), "no style 'drum'"), (body(0, mask="SM_Other"), "cannot come off"), (body(2, pose="lie"), "pose must be"), (body(2, rooms={"room_ch1_hut": "lie"}), "room_ch1_hut: there is no clip 'lie'"), (body(2, id="npc_nun"), "without enemy_"),
                            (body(0, clips={"move_sweep": "thrust", "move_x": "thrust"}), "which he does not have"), (body(1, names=["寂舟"]), "already the name"),
                            (dict(good, styles=good["styles"] + [{"id": "drum"}]), "no clips"), (dict(good, styles=good["styles"] + [{"id": "a", "base": "b"}, {"id": "b", "base": "a"}]), "circles")):
            with self.subTest(words):
                self.write("bodies/chapter1.json", data)
                self.assertTrue(any(words in error for error in self.errors()), self.errors())

    def test_what_somebody_has_with_him(self):
        clips = self.root / validate_data.CLIPS
        clips.parent.mkdir(parents=True)
        clips.write_text("".join('\t{TEXT("%s"), 60, 60, false},\n' % name for name in ("spear_walk", "thrust", "sweep", "hub_stand")), encoding="utf-8")
        for path, content in (("SourceArt/asset_manifest.json", {"SM_Flag": {}}), ("SourceArt/rooms/kits/town.json", {"SM_RoomLamp": {}})):
            (self.root / path).parent.mkdir(parents=True, exist_ok=True)
            (self.root / path).write_text(json.dumps(content), encoding="utf-8")
        man = {"id": "spear", "style": "spear", "states": {"calm": "hub_stand"}, "sheaths": [[1, 2, 3, 0, 0, 0, 1]], "carries": [{"mesh": "SM_Flag", "at": [0, 0, 1], "givenOn": "line_seen"}, {"mesh": "SM_RoomLamp", "at": [0, 0, 1]}]}
        thing = {"flag": "flag_seen", "place": "hub", "mesh": "/Engine/BasicShapes/Sphere"}

        def write(body, stands):
            self.write("narrative/things.json", {"lines": [{"id": "line_seen", "speaker": "左吉", "text": "看。", "scene": "hub", "setsFlags": ["flag_seen"]}]})
            self.write("bodies/chapter1.json", {"things": [stands], "styles": [{"id": "spear"}], "bodies": [body, {"id": "gonzo", "style": "spear"}]})
        write(man, thing)
        self.assertEqual([], self.errors())
        for body, stands, words in ((dict(man, states={}), thing, "belong together"), (dict(man, states={"calm": "hub_lie"}), thing, "no clip 'hub_lie'"), (dict(man, sheaths=[[1, 2, 3]]), thing, "four numbers"),
                                    (dict(man, sheaths=[[1, 2, 3, 0, 0, 0, 2]]), thing, "four numbers"), (dict(man, carries=[{"mesh": "SM_Other", "at": [0, 0, 1]}]), thing, "no mesh 'SM_Other'"),
                                    (dict(man, carries=[{"mesh": "SM_Flag"}]), thing, "in metres"), (dict(man, carries=[{"mesh": "SM_Flag", "at": [0, 0, 1], "givenOn": "line_unseen"}]), thing, "line_unseen"), (man, dict(thing, flag="flag_unseen"), "flag_unseen"), (man, dict(thing, place="room_well"), "place must be hub"),
                                    (man, dict(thing, mesh="SM_Flag"), "whole path")):
            with self.subTest(words):
                write(body, stands)
                self.assertTrue(any(words in error for error in self.errors()), self.errors())

    def test_a_body_for_one_room_only(self):
        bodies = [{"id": "spear", "style": "spear"}, {"id": "gonzo", "style": "spear"}]
        old = {"id": "spear_old", "style": "spear", "insteadOf": "spear", "inRooms": ["room_well"]}
        styles = [{"id": "spear"}]
        self.write("bodies/chapter1.json", {"styles": styles, "bodies": bodies + [old]})
        self.assertEqual([], self.errors())
        for wrong, words in ((dict(old, insteadOf="enemy_spear"), "no such 'enemy_spear'"), (dict(old, insteadOf="spear_old"), "no such 'spear_old'"), (dict(old, inRooms=["room_wel"]), "room_wel is not defined"),
                             (dict(old, inRooms=[]), "belong together"), ({"id": "spear_old", "style": "spear", "inRooms": ["room_well"]}, "belong together"), ({"id": "spear_old", "style": "spear", "insteadOf": "spear"}, "belong together")):
            with self.subTest(words):
                self.write("bodies/chapter1.json", {"styles": styles, "bodies": bodies + [wrong]})
                self.assert_error(words)
        self.write("bodies/chapter1.json", {"styles": styles, "bodies": bodies + [old, dict(old, id="spear_older")]})
        self.assert_error("'spear_older'", "'spear_old' takes the place of 'spear' in room_well already")
        self.write("bodies/chapter1.json", {"styles": styles, "bodies": bodies + [old, {"id": "spear_older", "style": "spear", "insteadOf": "spear_old", "inRooms": ["room_field"]}]})
        self.assert_error("'spear_older'", "takes nobody's place itself")
        self.write("bodies/chapter1.json", {"styles": styles, "bodies": bodies + [dict(old, inRooms=["room_ch3_mound"])]})      # a chapter that is still being made
        report = validate_data.validate(self.root)
        self.assertEqual([], report.errors)
        self.assertIn("room_ch3_mound is not made yet", str(report.warnings))

    def test_the_first_of_them_may_be_somebody(self):
        cook, gonzo = {"id": "cook", "style": "spear"}, {"id": "gonzo", "style": "spear"}
        spear = {"id": "spear", "style": "spear", "first": {"room_well": "cook"}, "unless": "flag_met"}
        old = {"id": "spear_old", "style": "spear", "insteadOf": "spear", "inRooms": ["room_well"], "first": {"room_well": "cook"}}
        for good in ([spear], [{key: value for key, value in spear.items() if key != "unless"}], [{"id": "spear", "style": "spear"}, old]):
            self.write("bodies/chapter1.json", {"styles": [{"id": "spear"}], "bodies": good + [cook, gonzo]})
            self.assertEqual([], self.errors())
        for wrong, words in ((dict(spear, unless="flag_never"), "flag_never is never set"), (dict(spear, unless="met"), "met is never set"), (dict(spear, first={"room_well": "enemy_cook"}), "no other body 'enemy_cook'"),
                             (dict(spear, first={"room_well": "spear"}), "no other body 'spear'"), (dict(spear, first={"room_wel": "cook"}), "nobody looks like this in room_wel"), (dict(spear, first={}), "must name a room"),
                             ({"id": "spear", "style": "spear", "unless": "flag_met"}, "unless alone says nothing"), (dict(old, first={"room_field": "cook"}), "nobody looks like this in room_field")):
            with self.subTest(words):
                self.write("bodies/chapter1.json", {"styles": [{"id": "spear"}], "bodies": [wrong, cook, gonzo] + ([{"id": "spear", "style": "spear"}] if wrong["id"] != "spear" else [])})
                self.assert_error(words)

    def test_a_room_may_promise_a_boon(self):
        def rooms(*names, chapter="ch1"):
            return {"chapters": [dict(CHAPTER, id=chapter, rooms=CHAPTER["rooms"][:2] + [dict(CHAPTER["rooms"][2], offersOneOf=list(names))])]}
        self.write("run/chapters.json", rooms("boon_step"))
        self.assertEqual([], self.errors())
        self.write("run/chapters.json", rooms("flag_met"))
        self.assertIn("offersOneOf: 'flag_met' is not an id of kind boon", str(self.errors()))
        self.write("run/chapters.json", rooms("boon_none"))
        report = validate_data.validate(self.root)                                  # no boon says fromChapterId ch1, so its boons may still come
        self.assertEqual([], report.errors)
        self.assertIn("boon_none is not made yet, like every boon of ch1", str(report.warnings))
        self.write("run/boons.json", {"boons": BOONS + [{"id": "boon_late", "fromChapterId": "ch1"}]})
        self.assert_error("boon_none is not defined")

    def test_a_line_may_bring_a_sound(self):
        self.write("narrative/chapter1.json", {"version": 1, "lines": [dict(LINES[0], sound="BellFar"), LINES[1]]})
        self.assertEqual([], validate_data.validate(self.root).warnings)            # where the sounds are not, nobody can say
        cues = self.root / validate_data.SOUNDS
        cues.parent.mkdir(parents=True)
        cues.write_text(json.dumps({"cues": {"BellNear": {}}}), encoding="utf-8")
        report = validate_data.validate(self.root)
        self.assertEqual([], report.errors)
        self.assertIn("line_a: SourceAudio/audio_events.json has no cue 'BellFar' yet", str(report.warnings))
        cues.write_text(json.dumps({"cues": {"BellFar": {}}}), encoding="utf-8")
        self.assertEqual([], validate_data.validate(self.root).warnings)

    def test_two_who_are_one_boss_have_a_body_each(self):
        twins = {"id": "boss_twins", "moves": [{"id": "move_cut"}], "members": [{"id": "boss_a", "moves": [{"id": "move_grasp"}]}, {"id": "boss_b"}]}
        self.write("bosses/twins.json", twins)
        clips = self.root / validate_data.CLIPS
        clips.parent.mkdir(parents=True)
        clips.write_text("".join('\t{TEXT("%s"), 60, 60, false},\n' % name for name in ("spear_walk", "thrust", "sweep", "cut_a")), encoding="utf-8")
        spear = [{"id": "spear", "style": "spear"}, {"id": "gonzo", "style": "spear"}]
        first, second = {"id": "a", "style": "spear", "clips": {"move_cut": "cut_a", "move_grasp": "thrust"}}, {"id": "b", "style": "spear", "clips": {"move_cut": "cut_a"}}
        self.write("bodies/chapter1.json", {"styles": [{"id": "spear"}], "bodies": spear + [first, second]})
        self.assertEqual([], self.errors())                                        # and none for boss_twins, who is only their name
        for bodies, words in (([first], "boss_b has no body"), ([dict(first, clips={"move_cut": "cut_a"}), second], "move_grasp has no clip"), ([first, dict(second, clips={})], "move_cut has no clip"),
                              ([first, dict(second, clips={"move_cut": "cut_a", "move_grasp": "thrust"})], "which he does not have")):
            with self.subTest(words):
                self.write("bodies/chapter1.json", {"styles": [{"id": "spear"}], "bodies": spear + bodies})
                self.assertTrue(any(words in error for error in self.errors()), self.errors())

    def test_the_men_who_fight_for_him(self):
        ally = {"id": "ally_yahei", "threatCost": 0, "moves": [{"id": "move_thrust"}]}
        self.write("enemies/allies.json", {"enemies": [ally]})
        ferry = {"id": "room_ferry", "kind": "story", "groups": [["enemy_spear"]], "encounter": {"kind": "rearguard", "men": ["ally_yahei"]}}

        def rooms(**change):
            self.write("run/chapters.json", {"chapters": [dict(CHAPTER, rooms=CHAPTER["rooms"] + [dict(ferry, **change)])]})
        rooms()
        self.assertEqual([], self.errors())
        rooms(encounter={"kind": "rearguard", "men": ["ally_nobody"]})
        self.assert_error("ally_nobody is not defined")
        rooms(encounter={"kind": "rearguard", "men": ["enemy_spear"]})                      # nobody of the other side holds the ferry for him
        self.assert_error("'enemy_spear' is not an id of kind ally")
        rooms(groups=[["ally_yahei"]])
        self.assert_error("'ally_yahei' is not an id of kind enemy")                        # nobody has to beat him
        rooms()
        self.write("audio/events.json", {"mechanicState": {"ally_shield": {"silent": "a state, not a man"}}})
        self.assertFalse([error for error in self.errors() if "ally_shield is not defined" in error])
        # The men of a boss are enemies of the game under a name of their own.
        rooms()
        self.write("bosses/gonzo.json", dict(BOSS, men=[{"enemy": "enemy_spear", "name": "仁助"}]))
        self.assertEqual([], self.errors())
        self.write("bosses/gonzo.json", dict(BOSS, men=[{"enemy": "enemy_ghost", "name": "仁助"}]))
        self.assert_error("enemy_ghost is not defined")

    def test_an_ally_has_a_body_of_his_own_beside_the_one_who_speaks(self):
        self.write("enemies/allies.json", {"enemies": [{"id": "ally_yahei", "threatCost": 0, "moves": [{"id": "move_thrust"}]}]})
        clips = self.root / validate_data.CLIPS
        clips.parent.mkdir(parents=True)
        clips.write_text("".join('\t{TEXT("%s"), 60, 60, false},\n' % name for name in ("spear_walk", "thrust", "sweep")), encoding="utf-8")
        spear = [{"id": "spear", "style": "spear", "clips": {"move_sweep": "sweep"}}, {"id": "gonzo", "style": "spear"}]
        fights = {"id": "ally_yahei", "style": "spear", "clips": {"move_thrust": "thrust"}}
        self.write("bodies/chapter1.json", {"styles": [{"id": "spear"}], "bodies": spear + [fights]})
        self.assertEqual([], self.errors())
        self.write("bodies/chapter1.json", {"styles": [{"id": "spear"}], "bodies": spear + [dict(fights, id="yahei")]})       # that is the one who only speaks
        self.assertTrue(any("ally_yahei has no body" in error for error in self.errors()), self.errors())

    def test_what_he_writes_himself(self):
        lines = [dict(LINES[0], speaker="阿铃"), dict(LINES[1], speaker="左吉", write="write_ch3_name")]
        book = {"version": 1, "characters": [{"char": "葛", "strokes": []}, {"char": "叶", "strokes": []}],
                "writings": [{"id": "write_ch3_name", "text": "葛叶", "said": [{"after": 0, "speaker": "阿铃", "text": "慢些。"}]}]}
        self.write("narrative/chapter1.json", {"version": 1, "lines": lines})
        self.assert_error("write_ch3_name is not in story/strokes.json")
        self.write("story/strokes.json", book)
        report = validate_data.validate(self.root)
        self.assertEqual(([], []), (report.errors, report.warnings))
        one = book["writings"][0]
        for change, words in (({"text": "葛叶左"}, "nobody has drawn 左"), ({"hand": "朔"}, "nobody called 朔 has a line"), ({"said": [{"after": 0, "speaker": "老人", "text": "好。"}]}, "nobody called 老人 has a line"),
                              ({"said": [{"after": 0, "speaker": "阿铃", "text": "翻开帐册。"}]}, "an account book is 账")):
            with self.subTest(words):
                self.write("story/strokes.json", dict(book, writings=[dict(one, **change)]))
                self.assert_error(words)
        self.write("story/strokes.json", dict(book, writings=[one, one]))
        self.assert_error("write_ch3_name is defined twice")
        self.write("story/strokes.json", dict(book, writings=[one, dict(one, id="name")]))
        self.assert_error("must be an id that begins with write_")
        self.write("story/strokes.json", dict(book, writings=[one, dict(one, id="write_ch5_names")]))
        self.assertIn("no line asks him to write write_ch5_names", str(validate_data.validate(self.root).warnings))
        self.write("story/strokes.json", book)
        self.write("story/more.json", book)
        self.assert_error("only strokes.json belongs in story/")

    def test_a_later_chapter_adds_to_the_strokes(self):
        self.write("narrative/chapter1.json", {"version": 1, "lines": [dict(LINES[0], speaker="阿铃"), dict(LINES[1], speaker="左吉", write="write_ch5_names")]})
        self.write("story/strokes.json", {"version": 1, "characters": [{"char": "葛", "strokes": []}], "writings": []})
        later = {"version": 1, "characters": [{"char": "叶", "strokes": []}], "writings": [{"id": "write_ch5_names", "text": "葛叶"}]}
        self.write("story/strokes_chapter5.json", later)
        self.assertEqual([], self.errors())
        self.write("story/strokes_chapter5.json", dict(later, characters=[]))
        self.assert_error("write_ch5_names: nobody has drawn 叶")

    def test_the_ending_has_a_room_that_no_run_leads_to(self):
        self.write("narrative/chapter1.json", {"version": 1, "lines": [dict(LINES[0], roomIds=["room_ch5_home"])] + LINES[1:]})
        self.assert_error("room_ch5_home is not defined")
        ending = self.root / validate_data.ENDING
        ending.parent.mkdir(parents=True, exist_ok=True)
        ending.write_text('{EndingStep::Home, "home", "ending_home", "room_ch5_home"}', encoding="utf-8")
        self.assertEqual([], self.errors())

    def test_the_room_of_the_ending_is_missed_when_all_others_are_built(self):
        ending = self.root / validate_data.ENDING
        ending.parent.mkdir(parents=True, exist_ok=True)
        ending.write_text('{EndingStep::Home, "home", "ending_home", "room_ch1_home"}', encoding="utf-8")
        rooms = ["room_ch1_gate", "room_ch1_tower"]
        self.write("run/chapter1.json", {"chapters": [{"id": "ch5", "rooms": [{"id": "room_ch5_gate"}]}]})
        self.write("run/chapters.json", {"chapters": [dict(CHAPTER, rooms=CHAPTER["rooms"] + [{"id": room} for room in rooms])]})
        for room in CHAPTER["rooms"]:                                       # these have names of their own here
            place = self.root / validate_data.MAPS / room["id"].split("_")[1].capitalize()
            place.mkdir(parents=True)
            (place / ("L_%s.umap" % room["id"][len("room_"):])).write_bytes(b"map")
        maps = self.root / validate_data.MAPS / "Ch1"
        maps.mkdir(parents=True)
        self.assertEqual([], self.errors())                                 # nothing is built
        for room in rooms:
            self.assertEqual([], self.errors())                             # still being built
            (maps / ("L_%s.umap" % room[len("room_"):])).write_bytes(b"map")
        self.assert_error("room_ch1_home has none")
        (maps / "L_ch1_home.umap").write_bytes(b"map")
        self.assertEqual([], self.errors())

    def test_whoever_has_gone_is_called_as_over_his_lines(self):
        story = {"chapter": "ch1", "setOut": "a", "setOutAgain": "b"}
        lines = [dict(line, speaker=who) for line, who in zip(LINES, ("新来的孩子", "寂舟"))]
        for gone, words in (({"flag_met": ["寂舟", "新来的孩子"]}, None), ({"flag_met": ["寂舟", "孩子"]}, "gone.flag_met: nobody called 孩子 has a line"), ({"flag_never": ["寂舟"]}, "flag_never is never set"), ({"met": ["寂舟"]}, None)):
            with self.subTest(gone):
                self.write("narrative/chapter1.json", {"story": dict(story, gone=gone), "lines": lines})
                self.assert_error(words) if words else self.assertEqual([], self.errors())

    def test_who_rises_beyond_the_last_kit_keeps_it(self):
        promoted = {"chapters": [dict(CHAPTER, startRank="samurai", promotesTo="hatamoto")]}
        self.write("run/chapters.json", promoted)
        self.assert_error("promotesTo", "rank 'hatamoto' has no kit")
        self.write("combat/player.json", dict(PLAYER, kits=KITS[:2] + [dict(KITS[2], higher=[{"rank": "hatamoto", "maxHealth": 130}])]))
        self.assertEqual([], self.errors())
        last = dict(CHAPTER)
        del last["promotesTo"]                                                      # nobody rises after the last chapter
        self.write("run/chapters.json", {"chapters": [last]})
        self.assertEqual([], self.errors())

    def test_a_later_parry_window_may_wait_for_its_chapter(self):
        self.write("combat/player.json", dict(PLAYER, kits=KITS[:2] + [dict(KITS[2], later={"fromChapterId": "ch3", "parryWindow": 11})]))
        report = validate_data.validate(self.root)
        self.assertEqual([], report.errors)
        self.assertIn("ch3 is not made yet", str(report.warnings))
        self.write("run/boons.json", {"boons": [dict(BOONS[0], fromChapterId="ch3")]})
        self.assertTrue(any("ch3" in error for error in self.errors()))              # but a boon names a chapter that is there

    def test_what_somebody_learns_later_belongs_to_him(self):
        later = {"id": "enemy_spear", "fromChapterId": "ch5", "moves": [{"id": "move_list"}]}
        self.write("enemies/chapter5.json", {"enemies": [], "later": [later]})
        report = validate_data.validate(self.root)
        self.assertEqual([], report.errors)                                          # he is no second enemy_spear
        self.assertIn("ch5 is not made yet", str(report.warnings))
        self.write("enemies/chapter5.json", {"enemies": [], "later": [dict(later, id="enemy_nobody")]})
        self.assert_error("enemy_nobody is not defined")
        self.write("enemies/chapter5.json", {"enemies": [], "later": [dict(later, moves=[{"id": "move_list", "next": "move_gone"}])]})
        self.assert_error("move 'move_gone' does not exist in this fighter")

    def test_a_boss_may_have_a_body_for_his_own_room(self):
        clips = self.root / validate_data.CLIPS
        clips.parent.mkdir(parents=True, exist_ok=True)
        clips.write_text('\t{TEXT("spear_thrust"), 60, 0}\n', encoding="utf-8")
        arena = dict(CHAPTER, rooms=CHAPTER["rooms"] + [{"id": "room_arena", "kind": "boss"}])
        self.write("run/chapters.json", {"chapters": [arena]})
        speaks = {"id": "gonzo", "style": "spear"}
        fights = {"id": "gonzo_arena", "style": "spear", "insteadOf": "gonzo", "inRooms": ["room_arena"], "clips": {"move_thrust": "spear_thrust"}}
        spear = {"id": "spear", "style": "spear", "clips": {"move_thrust": "spear_thrust", "move_sweep": "spear_thrust"}}
        self.write("bodies/chapter1.json", {"styles": [{"id": "spear"}], "bodies": [speaks, spear]})
        self.assert_error("bosses/gonzo.json", "move_thrust has no clip")
        self.write("bodies/chapter1.json", {"styles": [{"id": "spear"}], "bodies": [speaks, fights, spear]})
        self.assertEqual([], self.errors())
        self.write("bodies/chapter1.json", {"styles": [{"id": "spear"}], "bodies": [speaks, dict(fights, inRooms=["room_field"]), spear]})
        self.assert_error("move_thrust has no clip")                                 # that body is somewhere else

    def test_who_is_on_the_list_must_be_an_ally(self):
        for orders, wrong in (({"men": ["ally_one"]}, "ally_one is not defined"), ({"more": ["enemy_spear"], "moreFlag": "flag_met"}, "'enemy_spear' is not an id of kind ally"), ({"moreFlag": "ally_one"}, "is not an id of kind flag")):
            with self.subTest(wrong):
                self.write("run/chapters.json", {"chapters": [dict(CHAPTER, orders=orders)]})
                self.assertIn(wrong, " ".join(self.errors()))

    def test_clips_have_the_length_of_their_moves(self):
        move = {"id": "move_sweep", "startup": 30, "active": 4, "recovery": 16, "lunge": 1.0}
        clip = {"move": "move_sweep", "startup": 30, "active": 4, "frames": 50, "lunge": 1.0}
        self.assertEqual([], validate_data.clip_against_move(clip, move))
        for change, words in (({"recovery": 40}, "now has [30, 4, 74]"), ({"startup": 24}, "now has [24, 4, 44]"), ({"active": 6}, "[30, 6, 52]"), ({"lunge": 0.0}, "a lunge of 1.0 m")):
            with self.subTest(words):
                told = validate_data.clip_against_move(clip, dict(move, **change))
                self.assertEqual(1, len(told))
                self.assertIn(words, told[0])
        part = {"move": "move_sweep", "startup": 10, "active": 0, "frames": 10, "share": 3}
        self.assertEqual([], validate_data.clip_against_move(part, move))
        self.assertEqual(1, len(validate_data.clip_against_move(part, dict(move, startup=33))))

    def test_an_old_clip_is_an_error_where_the_move_is_defined(self):
        self.write("enemies/chapter9.json", [{"id": "enemy_old", "moves": [{"id": "move_old", "startup": 30, "active": 4, "recovery": 16}]}])
        baked = self.root / validate_data.BAKED
        baked.parent.mkdir(parents=True)
        for frames, wrong in ((50, 0), (80, 1)):
            baked.write_text(json.dumps({"clips": {"old_cut": {"move": "move_old", "startup": 30, "active": 4, "frames": frames}, "gone": {"move": "move_gone", "startup": 1, "active": 1, "frames": 9}}}), encoding="utf-8")
            told = [error for error in self.errors() if "old_cut" in error]
            self.assertEqual(wrong, len(told), told)
            self.assertTrue(all("enemies/chapter9.json" in error for error in told))

    def test_a_second_folder_is_read_together_with_the_first(self):
        self.write("../../Extra/enemies/chapter2.json", [{"id": "enemy_gunner", "moves": [{"id": "move_shot"}]}])
        self.write("../../Extra/run/chapter2.json", {"chapters": [{"id": "ch2", "bossId": "boss_gonzo", "rooms": [{"id": "room_ch2_row", "enemies": ["enemy_gunner", "enemy_spear"]}]}]})
        report = validate_data.validate(self.root, self.root / "Extra")
        self.assertEqual([], report.errors)
        self.assertIn("ch2", report.defined["ch"])
        self.write("../../Extra/run/chapter2.json", {"chapters": [{"id": "ch2", "bossId": "boss_missing", "rooms": []}]})
        self.assertIn("boss_missing is not defined", validate_data.validate(self.root, self.root / "Extra").errors[0])
        # The real file counts as soon as there is one, and nobody has to take the placeholder away on the same day.
        self.write("run/chapter2.json", {"chapters": [{"id": "ch2", "bossId": "boss_gonzo", "rooms": []}]})
        self.assertEqual([], validate_data.validate(self.root, self.root / "Extra").errors)


if __name__ == "__main__":
    unittest.main()
