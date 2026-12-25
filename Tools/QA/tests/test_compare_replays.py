"""What compare_replays.py says about the numbers that no replay notices. The replays themselves are not run here: that takes minutes."""
import copy
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import compare_replays as tool  # noqa: E402

FILE = {"enemies": [{"id": "enemy_drummer", "maxPosture": 60, "parries": False, "tuning": {"rest": 5}, "moves": [{"id": "stick", "arc": 80, "after": [1, 2]}, {"id": "beat", "range": 14}]}, {"id": "enemy_monk", "maxPosture": 110}]}


class TheValues(unittest.TestCase):
    def after(self, change):
        file = copy.deepcopy(FILE)
        change(file)
        return tool.changes(FILE, file, "f")

    def test_the_same_file_has_no_difference(self):
        self.assertEqual(self.after(lambda f: None), ([], []))
        self.assertEqual(self.after(lambda f: f["enemies"][0].update(maxPosture=60.0)), ([], []))

    def test_every_value_counts_however_deep(self):
        self.assertEqual(self.after(lambda f: f["enemies"][0].update(maxPosture=61)), (["f.enemies.enemy_drummer.maxPosture: 60 -> 61"], []))
        self.assertEqual(self.after(lambda f: f["enemies"][0]["tuning"].update(rest=6)), (["f.enemies.enemy_drummer.tuning.rest: 5 -> 6"], []))
        self.assertEqual(self.after(lambda f: f["enemies"][0]["moves"][0].update(arc=81)), (["f.enemies.enemy_drummer.moves.stick.arc: 80 -> 81"], []))
        self.assertEqual(self.after(lambda f: f["enemies"][0]["moves"][0]["after"].__setitem__(1, 3)), (["f.enemies.enemy_drummer.moves.stick.after.1: 2 -> 3"], []))
        self.assertEqual(self.after(lambda f: f["enemies"][0]["moves"][0]["after"].append(3))[0], ["f.enemies.enemy_drummer.moves.stick.after: [1, 2] -> [1, 2, 3]"])
        self.assertEqual(self.after(lambda f: f["enemies"][0].update(parries=0))[0], ["f.enemies.enemy_drummer.parries: false -> 0"])

    def test_what_is_gone_is_a_difference_and_what_is_new_is_none(self):
        self.assertEqual(self.after(lambda f: f["enemies"].pop()), (["f.enemies.enemy_monk is gone"], []))
        self.assertEqual(self.after(lambda f: f["enemies"][0].pop("maxPosture")), (["f.enemies.enemy_drummer.maxPosture is gone"], []))
        self.assertEqual(self.after(lambda f: f["enemies"].insert(0, {"id": "enemy_new"})), ([], ["f.enemies.enemy_new"]))
        self.assertEqual(self.after(lambda f: f["enemies"][1].update(cover=2)), ([], ["f.enemies.enemy_monk.cover"]))
        self.assertEqual(self.after(lambda f: f["enemies"].append({"id": "enemy_monk"}))[0], ["f.enemies has the same id twice"])
        self.assertEqual(self.after(lambda f: f["enemies"].reverse())[0], ["f.enemies: the same ids in another order"])

    def test_a_list_of_tags_grows(self):
        before, after = {"things": [{"tag": "cart", "cover": 3}]}, {"things": [{"tag": "cart", "cover": 3}, {"tag": "pillar"}]}
        self.assertEqual(tool.changes(before, after, "f"), ([], ["f.things.pillar"]))
        self.assertEqual(tool.changes(after, before, "f")[0], ["f.things.pillar is gone"])
        self.assertEqual(tool.changes(before, {"things": [{"tag": "cart", "cover": 2}]}, "f")[0], ["f.things.cart.cover: 3 -> 2"])

    def test_whole_folders(self):
        with tempfile.TemporaryDirectory() as folder:
            old, new = Path(folder) / "old", Path(folder) / "new"
            for tree in (old, new):
                (tree / "Content/Data/enemies").mkdir(parents=True)
                (tree / "Content/Data/enemies/chapter4.json").write_text(json.dumps(FILE), encoding="utf-8")
            self.assertEqual(tool.compare_values(old, new, ["enemies"]), ([], []))
            (new / "Content/Data/enemies/chapter5.json").write_text("{}", encoding="utf-8")
            self.assertEqual(tool.compare_values(old, new, ["enemies"]), ([], ["enemies/chapter5.json"]))
            (new / "Content/Data/enemies/chapter4.json").unlink()
            self.assertEqual(tool.compare_values(old, new, ["enemies"])[0], ["enemies/chapter4.json is gone"])

    def test_the_chapters_that_are_compared_have_those_folders(self):
        for chapter, folders in tool.VALUES.items():
            self.assertIn(chapter, tool.PROGRAMS)
            for folder in folders:
                self.assertTrue(list((tool.ROOT / "Content/Data" / folder).glob("*.json")), folder)


if __name__ == "__main__":
    unittest.main()
