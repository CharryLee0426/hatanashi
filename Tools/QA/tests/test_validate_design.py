import json
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

QA = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(QA))
import validate_design  # noqa: E402

REPOSITORY = QA.parents[1]


class DesignTests(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root = Path(self.folder.name)
        for part in ("Content/Data", "Source/HataCore/Private"):
            shutil.copytree(REPOSITORY / part, self.root / part)
        (self.root / "Docs").mkdir()
        shutil.copy(REPOSITORY / "Docs/DESIGN.md", self.root / "Docs/DESIGN.md")

    def tearDown(self):
        self.folder.cleanup()

    def errors(self):
        return validate_design.Design(self.root).run().errors

    def data(self, file, change):
        path = self.root / "Content/Data" / file
        document = json.loads(path.read_text(encoding="utf-8"))
        change(document)
        path.write_text(json.dumps(document, ensure_ascii=False), encoding="utf-8")

    def text(self, old, new):
        path = self.root / "Docs/DESIGN.md"
        text = path.read_text(encoding="utf-8")
        self.assertIn(old, text)
        path.write_text(text.replace(old, new, 1), encoding="utf-8")

    def finds(self, *words):
        found = self.errors()
        self.assertTrue(any(all(word in error for word in words) for error in found), "%s not in %s" % (words, found))

    def test_the_document_says_what_the_data_say(self):
        design = validate_design.Design(REPOSITORY).run()
        self.assertEqual([], design.errors)
        self.assertGreater(design.checked, 300)

    def test_a_changed_number_is_noticed(self):
        self.data("enemies/chapter2.json", lambda d: d["enemies"][1].update(maxHealth=46))
        self.data("bosses/chapter2.json", lambda d: d["bosses"][0]["tuning"].update(misfire_damage=100))
        self.data("run/chapter2.json", lambda d: d["chapters"][0].update(hardHeal=20))
        self.finds("3.1 enemy_musketeer", "health", "45/70/100", "46/70/100")
        self.finds("4.1", "95/180/10/30", "100/180/10/30")
        self.finds("1.4", "25", "20")

    def chapter_4(self):
        """The placeholders as if they were the real files; a real one that is there already stays."""
        for path in (REPOSITORY / "Tests/Data/chapter4").glob("*/*.json"):
            target = self.root / "Content/Data" / path.parent.name / path.name
            if not target.exists():
                shutil.copy(path, target)

    def test_the_placeholders_of_chapter_4_have_the_numbers_of_the_document(self):
        self.chapter_4()
        design = validate_design.Design(self.root).run()
        self.assertEqual([], design.errors)
        self.assertGreater(design.checked, 850)

    def test_rooms_wait_for_the_enemies_who_stand_in_them(self):
        """They come from different branches, in any order."""
        self.chapter_4()
        (self.root / "Content/Data/enemies/chapter4.json").unlink()
        self.data("run/chapter4.json", lambda d: d["chapters"][0].update(hardHeal=20))
        design = validate_design.Design(self.root).run()
        self.assertEqual([], design.errors)
        self.assertEqual(["5.3", "5.4"], [wait.split(":")[0] for wait in design.waits])       # the monk and the drummer stand in the rooms of chapter 5 too
        self.assertIn("5.3: the rooms of ch4 are not compared yet, the data have no enemy_drummer, enemy_monk", design.waits[0])

    def test_chapter_4_is_compared_as_soon_as_it_is_there(self):
        self.chapter_4()
        monk = lambda d: next(e for e in d["enemies"] if e["id"] == "enemy_monk")["moves"]
        self.data("enemies/chapter4.json", lambda d: [m.update(innerRadius=1.0) for m in monk(d) if m["id"] == "move_monk_sweep_2"])
        self.data("bosses/chapter4.json", lambda d: [m.update(lunge=20) for m in d["bosses"][0]["moves"] if m["id"] == "move_higaki_charge"])

        def rooms(d):
            for room in d["chapters"][0]["rooms"]:
                goal = room.get("encounter", {})
                goal.update({"hold_banner": {"pace": 0.9}, "seize": {"ticks": 80}, "rearguard": {"every": 200, "budget": 5}}.get(goal.get("kind"), {}))
        self.data("run/chapter4.json", rooms)
        self.finds("3.2 move_monk_sweep_2", "inside which nobody is hit", "1.5", "1")
        self.finds("4.3 move_higaki_charge", "how fast he runs", "12", "10")
        self.finds("5.7", "0.85", "0.9")
        self.finds("5.7", "90", "80")
        self.finds("5.7", "240", "200")
        self.finds("5.7", "不超过", "4", "5")

    def chapter_5(self):
        for path in (REPOSITORY / "Tests/Data/chapter5").glob("*/*.json"):
            target = self.root / "Content/Data" / path.parent.name / path.name
            if not target.exists():
                shutil.copy(path, target)

    def each_is_noticed(self, file, section, changes):
        """One at a time, or the first error would hide the others."""
        path = self.root / "Content/Data" / file
        before = path.read_text(encoding="utf-8")
        for what, change in changes:
            with self.subTest(what):
                self.data(file, change)
                self.assertTrue(any(error.startswith(section) for error in self.errors()), what)
                path.write_text(before, encoding="utf-8")

    def test_the_placeholders_of_chapter_5_have_the_numbers_of_the_document(self):
        self.chapter_5()
        design = validate_design.Design(self.root).run()
        self.assertEqual([], design.errors)
        self.assertGreater(design.checked, 1200)

    def test_every_number_of_the_orders_is_compared(self):
        orders = lambda d: next(up["orders"] for k in d["kits"] for up in k.get("higher", []) if "orders" in up)
        changes = [(key, lambda d, key=key: orders(d).update({key: orders(d)[key] + 1})) for key in ("walk", "from")]
        for part, keys in {"man": ("health", "posture", "speed", "radius"), "volley": ("men", "after", "halfAngle", "range", "damage", "posture"), "charge": ("men", "ticks", "pull", "every", "posture"),
                           "shield": ("men", "ticks", "hits", "halfAngle")}.items():
            changes += [(part + "." + key, lambda d, part=part, key=key: orders(d)[part].update({key: orders(d)[part][key] + 1})) for key in keys]
        self.each_is_noticed("combat/player_moves.json", ("2.6", "2.8", "3.7"), changes)
        self.each_is_noticed("combat/player_moves.json", "2.6", [("startup", lambda d: [m.update(startup=21) for m in d["moves"] if m["id"] == "move_player_order_charge"])])

    def test_the_monk_the_attendants_and_the_men_are_compared(self):
        monk = lambda d: d["later"][0]
        self.each_is_noticed("enemies/chapter5.json", "3.2", [(key, lambda d, key=key, value=value: monk(d)["moves"][0]["muster"].update({key: value})) for key, value in {"lies": 301, "share": 0.5, "breaks": 21}.items()]
                             + [("startup", lambda d: monk(d)["moves"][0].update(startup=72)), ("rests", lambda d: monk(d)["tuning"].update(muster_rests=200)),
                                ("another move", lambda d: monk(d)["moves"].append(dict(monk(d)["moves"][0], id="move_monk_sings")))])
        self.each_is_noticed("enemies/chapter5.json", "3.7", [("health", lambda d: d["enemies"][0].update(maxHealth=91)), ("lies", lambda d: d["enemies"][0].update(downTicks=600)), ("cut", lambda d: d["enemies"][0]["moves"][0].update(damage=11))])
        self.each_is_noticed("enemies/allies.json", "3.7", [("name", lambda d: d["enemies"][-1].update(displayName="城外的人")), ("nobody has written of him", lambda d: d["enemies"].append(dict(d["enemies"][-1], id="ally_goro")))])

    def test_every_number_of_the_last_boss_is_compared(self):
        self.chapter_5()
        boss = json.loads((self.root / "Content/Data/bosses/chapter5.json").read_text(encoding="utf-8"))["bosses"][0]
        changes = [(key, lambda d, key=key: d["bosses"][0]["tuning"].update({key: d["bosses"][0]["tuning"][key] + 1})) for key in boss["tuning"] if key != "hides"]           # that one stands there as "once, and the next time"
        changes += [("counter." + key, lambda d, key=key: d["bosses"][0]["counter"].update({key: 7})) for key in ("from", "health", "posture", "halfAngle")]
        changes += [(move["id"], lambda d, i=i: d["bosses"][0]["moves"][i].update(recovery=7)) for i, move in enumerate(boss["moves"])]
        changes += [("posture", lambda d: d["bosses"][0].update(maxPosture=250)), ("two men", lambda d: d["bosses"][0]["summon"].update(count=3)), ("a shorter string", lambda d: d["bosses"][0]["moves"][8].pop("next"))]
        self.each_is_noticed("bosses/chapter5.json", "4", changes)

    def test_the_orders_of_a_run_are_compared(self):
        self.chapter_5()
        run = lambda d: d["chapters"][0]
        self.each_is_noticed("run/chapter5.json", "2.6", [(key, lambda d, key=key: run(d)["orders"].update({key: run(d)["orders"][key] + 1})) for key in ("start", "most", "elite", "rest", "restMen", "boss")]
                             + [("at once", lambda d: run(d).update(atOnce=5)), ("the list", lambda d: run(d)["orders"]["men"].reverse()), ("one less", lambda d: run(d)["orders"]["men"].pop())])

    def test_every_number_of_the_banner_is_compared(self):
        """Changed one at a time, or the first error would hide the others."""
        for key, value in {"reach": 2, "holdTicks": 41, "radius": 5, "staminaRegen": 1.4, "guardShare": 0.8, "postureShare": 1.5, "feltWithin": 9, "needs": 3, "hits": 4, "poleRadius": 0.5, "wearHeavy": 2, "wearBlast": 1,
                           "fallStamina": 30, "fallCooldown": 901, "pullCooldown": 181, "decoyTicks": 121, "decoyRadius": 5, "decoyCooldown": 481}.items():
            with self.subTest(key):
                path = self.root / "Content/Data/combat/player_moves.json"
                before = path.read_text(encoding="utf-8")
                self.data("combat/player_moves.json", lambda d: next(k for k in d["kits"] if "banner" in k)["banner"].update({key: value}))
                self.assertTrue(any(error.startswith("2.5") for error in self.errors()), key)
                path.write_text(before, encoding="utf-8")
        self.data("combat/player_moves.json", lambda d: [m.update(recovery=6) for m in d["moves"] if m["id"] == "move_player_flag_pull"])
        self.finds("2.5", "拔要")

    def test_the_men_who_fight_for_him_stand_in_their_own_table(self):
        self.data("enemies/allies.json", lambda d: d["enemies"][1].update(moveSpeed=3.4))
        self.data("enemies/allies.json", lambda d: d["enemies"][1]["moves"][0].update(range=2.4))          # his thrust, not that of the other one
        self.data("enemies/allies.json", lambda d: d["enemies"][2]["tuning"].update(ahead=1.5))
        self.data("enemies/allies.json", lambda d: d["enemies"].append(dict(d["enemies"][0], id="ally_goro")))
        self.finds("3.7 ally_yahei", "the speed", "3.2", "3.4")
        self.finds("3.7 ally_yahei move_ally_thrust", "the reach", "2.6", "2.4")
        self.finds("3.7", "1.3/0.7/2", "1.5/0.7/2")
        self.finds("3.7", "ally_goro", "no row")
        self.assertFalse([error for error in self.errors() if error.startswith(("3.1", "3.2"))])

    def test_the_same_as_above_is_the_reach_of_the_row_above(self):
        self.chapter_4()
        self.data("enemies/chapter4.json", lambda d: [m.update(range=3.0) for e in d["enemies"] for m in e["moves"] if m["id"] == "move_monk_sweep_2"])
        self.finds("3.2 move_monk_sweep_2", "the reach", "3.4", "3")

    def test_a_changed_move_is_noticed_in_every_part_of_it(self):
        def change(d):
            press, jab, _ = d["enemies"][0]["moves"]
            press.update(lunge=4, recovery=30)
            jab.update(arcDegrees=60, telegraph="heavy")
        self.data("enemies/chapter2.json", change)
        self.finds("3.2 move_shield_press", "the lunge", "4.5", "4 ")
        self.finds("3.2 move_shield_press", "44/30/24/26", "44/30/24/30")
        self.finds("3.2 move_shield_jab", "the angle")
        self.finds("3.2 move_shield_jab", "the warning", "normal", "heavy")

    def test_rooms_groups_and_the_deck(self):
        def change(d):
            rooms = {r["id"]: r for r in d["chapters"][0]["rooms"]}
            rooms["room_ch2_lime_slope"]["groups"][0].reverse()
            rooms["room_ch2_kiln_row"]["ground"] = ["lane"]
            rooms["room_ch2_range"]["encounter"]["round"]["count"] = 60
            d["chapters"][0]["deck"].pop()
        self.data("run/chapter2.json", change)
        self.finds("room_ch2_lime_slope", "the groups")
        self.finds("room_ch2_kiln_row", "the ground")
        self.finds("5.1", "the size of the deck", "20", "19")
        self.finds("5.7", "the round at the range", "78/20/22/60", "78/20/22/70")

    def test_a_room_that_is_met_twice_in_a_run_says_so(self):
        def sutler(change):
            def on(document):
                change(next(r for r in document["chapters"][0]["rooms"] if r["id"] == "room_ch4_sutler"))
            return on
        self.data("run/chapter4.json", sutler(lambda r: r.update(againMin=7)))
        self.finds("room_ch4_sutler", "the second time", "8/10", "7/10")
        self.data("run/chapter4.json", sutler(lambda r: (r.pop("againMin"), r.pop("againMax"))))
        self.finds("room_ch4_sutler", "twice in a run")

    def test_a_room_that_is_met_once_does_not_say_twice(self):
        self.data("run/chapter4.json", lambda d: next(r for r in d["chapters"][0]["rooms"] if r["id"] == "room_ch4_field_kitchen").update(againMin=9, againMax=10))
        self.finds("room_ch4_field_kitchen", "twice in a run")

    def test_nothing_in_the_data_may_be_missing_from_the_document(self):
        self.data("run/chapter2.json", lambda d: d["chapters"][0]["rooms"].append(dict(d["chapters"][0]["rooms"][1], id="room_ch2_new")))
        self.data("run/boons_chapter2.json", lambda d: d["boons"].append(dict(d["boons"][0], id="boon_new")))
        self.data("bosses/chapter2.json", lambda d: d["bosses"][0]["moves"].append(dict(d["bosses"][0]["moves"][3], id="move_gensai_kick")))
        for name in ("room_ch2_new", "boon_new", "move_gensai_kick"):
            self.finds(name, "is in the data but in no row")

    def test_a_number_of_the_rules_and_the_words_of_a_boon(self):
        path = self.root / "Source/HataCore/Private/RunFights.cpp"
        path.write_text(path.read_text(encoding="utf-8").replace("kRiskPercent = 35", "kRiskPercent = 40"), encoding="utf-8")
        self.finds("1.4", "3/35", "3/40")

        def change(d):
            for boon in d["boons"]:
                if boon["id"] == "boon_grudge_mark":
                    boon["laterDescription"] = boon["laterDescription"].replace("15%", "20%")
        self.data("run/boons_peasant.json", change)
        self.finds("boon_grudge_mark", "says 15", "laterDescription")

    def test_a_sentence_that_is_gone_is_named(self):
        self.text("只推人", "推人")                                     # not one of them
        self.assertEqual([], self.errors())
        self.text("正好四轮齐射", "正好打完齐射")
        self.finds("5.7", "0 times instead of once")

    def test_a_later_chapter_is_compared_as_soon_as_it_has_data(self):
        self.data("enemies/chapter3.json", lambda d: next(e for e in d["enemies"] if e["id"] == "enemy_duelist").update(maxPosture=125))
        self.assertEqual(["3.1 enemy_duelist: health/posture/stamina is 110/120/100 in DESIGN.md, 110/125/100 in the data"], self.errors())

    def placeholders(self):
        """Chapter 3 out of Tests/Data, but only what is not in Content/Data yet."""
        for path in sorted((REPOSITORY / "Tests/Data/chapter3").glob("*/*.json")):
            target = self.root / "Content/Data" / path.parent.name / path.name
            if not target.exists():
                target.parent.mkdir(exist_ok=True)
                shutil.copy(path, target)

    def test_chapter_3_says_what_its_data_say(self):
        before = validate_design.Design(self.root).run().checked
        self.placeholders()
        design = validate_design.Design(self.root).run()
        self.assertEqual([], design.errors)
        self.assertGreater(design.checked, 500)
        self.assertGreaterEqual(design.checked, before)

    def test_what_can_drift_in_chapter_3(self):
        self.placeholders()

        def rooms(d):
            chapter = d["chapters"][0]
            chapter["hardHeal"] = 10
            by_name = {r["id"]: r for r in chapter["rooms"]}
            by_name["room_ch3_ledger_court"].update(heals=100, healsText="先坐下")
            by_name["room_ch3_nameless_mound"]["sign"] = "四十步"
            by_name["room_ch3_tea_hut"].update(depthMin=6, depthMax=7)
            by_name["room_ch3_inner_gate"]["groups"][0].reverse()
            chapter["deck"].pop()
        self.data("run/chapter3.json", rooms)
        self.data("bosses/chapter3.json", lambda d: d["bosses"][0]["tuning"].update(beat_short=40, same_man=0.7))
        self.finds("5.2", "the health after a hard fight", "25", "10")
        self.finds("room_ch3_ledger_court", "gets back at the door", "200", "100")
        self.finds("room_ch3_ledger_court", "the words on the door")
        self.finds("room_ch3_nameless_mound", "the sign over the door")
        self.finds("room_ch3_tea_hut", "the depth", "5/6", "6/7")
        self.finds("room_ch3_inner_gate", "the groups")
        self.finds("5.2", "the size of the deck", "18", "17")
        self.finds("4.2", "45/75/135", "45/85/145")
        self.finds("4.2", "35/17.5", "35/24.5")

    def test_what_belongs_to_one_of_two_bodies_and_to_the_beat(self):
        """The grasp stands at the member who has it, and was never compared."""
        self.placeholders()

        def boss(d):
            twins = d["bosses"][0]
            saku, nozomi = twins["members"]
            saku["moves"][0].update(damage=30, startup=20)
            nozomi["leavesIn"] = 2
            twins["phases"][0]["mechanic"], twins["phases"][1]["mechanic"] = "twin_long_short", "twin_even"
            next(m for m in twins["moves"] if m["id"] == "move_twin_cut_2")["startup"] = 30
        self.data("bosses/chapter3.json", boss)
        self.data("enemies/chapter3.json", lambda d: d["enemies"][0]["tuning"].update(pair_beat=50))
        self.finds("4.2 move_saku_grasp", "startup/tracking/active/recovery", "40/26/5/50", "20/26/5/50")
        self.finds("4.2 move_saku_grasp", "damage/posture", "12/20", "30/20")
        self.finds("4.2 move_twin_cut_2", "26/14/4/50", "30/14/4/50")
        self.finds("4.2 phase 1", "the mechanic", "twin_even", "twin_long_short")
        self.finds("leavesIn", "3", "2")
        self.finds("3.3", "5/45", "5/50")

    def test_a_jump_backwards_the_bell_and_the_promise_of_the_mound(self):
        self.placeholders()

        def vanish(d):
            for enemy in d["enemies"]:
                for move in enemy["moves"]:
                    if move["id"] == "move_ambusher_vanish":
                        move["lunge"] = 5

        def rooms(d):
            by_name = {r["id"]: r for r in d["chapters"][0]["rooms"]}
            by_name["room_ch3_ledger_outer"]["encounter"]["ticks"] = 600
            by_name["room_ch3_nameless_mound"]["offersOneOf"] = ["boon_red_apron"]
        self.data("enemies/chapter3.json", vanish)
        self.data("run/chapter3.json", rooms)
        self.finds("move_ambusher_vanish", "the lunge", "-5", "5")
        self.finds("5.7", "720/3", "600/3")
        self.finds("6", "promises boon_red_apron")

    def test_the_ranks_and_the_parry_window(self):
        def change(d):
            kits = {k["rank"]: k for k in d["kits"]}
            kits["hatamoto"]["maxHealth"] = 125
            kits["hatamoto"]["higher"][0]["maxHealth"] = 145                        # the taisho, who has no kit of his own yet
            kits["samurai"]["later"]["parryWindow"] = 12
        self.data("combat/player_moves.json", change)
        self.finds("2.1 旗本", "130", "125")
        self.finds("2.1 大将", "140", "145")
        self.finds("2.4", "11", "12")


if __name__ == "__main__":
    unittest.main()
