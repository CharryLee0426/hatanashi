import tempfile
import unittest
from pathlib import Path
from unittest import mock
import io
import contextlib
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import compare_views  # noqa: E402

HEAD = "arena,step,room,frame,metres,broken,hero,banner,others,outside,lens_turn,lens_way,stick_off,stick_turn,same\n"
COST_HEAD = HEAD.replace("\n", ",squeezed,pitch,men,men_out,blows,blows_out\n")


class CompareViews(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)

    def file(self, name, *rows, head=HEAD):
        path = Path(self.folder.name) / name
        path.write_text(head + "".join(row + "\n" for row in rows), encoding="utf-8")
        return str(path)

    def run_tool(self, *arguments):
        out = io.StringIO()
        with mock.patch.object(sys, "argv", ["compare_views.py", *arguments]), contextlib.redirect_stdout(out):
            compare_views.main()
        return out.getvalue()

    def test_counts_only_what_both_show(self):
        before = self.file("before.csv", "1,10,room_a,30,1.2,1,1.0,0,0,0,5,9,1,0,1", "1,11,room_a,31,1.2,0,0.3,0.3,0,0,5,9,1,0,1", "1,12,room_a,32,3.0,0,1.0,0,0,0,5,9,1,0,1", "2,1,room_b,90,3.0,0,1.0,0,0,0,5,9,1,0,1")
        after = self.file("after.csv", "1,10,room_a,30,1.2,1,0.0,0,0,0,5,9,1,0,1", "1,11,room_a,31,1.2,0,0.0,0.4,0,0,5,9,1,0,1", "1,12,room_a,32,3.0,0,0.0,0,0,1.0,5,9,1,0,0")
        first, second = compare_views.read(before), compare_views.read(after)
        lines, both = compare_views.table(first, second)
        self.assertEqual([key[1:3] for key in both], [(1, 10), (1, 11)])      # the third has left the tape, the fourth is in one file alone
        self.assertEqual([compare_views.share([first[key] for key in both], compare_views.hidden), compare_views.share([second[key] for key in both], compare_views.hidden)], [100.0, 0.0])
        self.assertTrue(lines[1].startswith("a, before") and lines[-1].startswith("all, after"))

    def test_the_same_step_of_two_tapes_is_two_moments(self):
        one = self.file("one.csv", "1,10,room_a,30,1.2,0,1.0,0,0,0,5,9,1,0,1")
        two = self.file("two.csv", "1,10,room_a,30,1.2,0,0.0,0,0,0,5,9,1,0,1")
        self.assertEqual(len(compare_views.read(one + "," + two)), 2)

    def test_names_what_became_worse(self):
        before = self.file("before.csv", "1,10,room_a,30,1.2,0,0.1,0,0,0,5,9,1,0,1", "1,11,room_a,31,1.2,0,0.9,0,0,0,5,9,1,0,1")
        after = self.file("after.csv", "1,10,room_a,30,1.2,0,0.8,0,0,0,5,9,1,0,1", "1,11,room_a,31,1.2,0,0.0,0,0,0,5,9,1,0,1")
        self.assertIn("room_a 1:10, frame 30 and 30: hidden 0.10, now 0.80", self.run_tool(before, after, "--worst", "1"))

    def test_names_the_rooms_that_pay_for_it(self):
        same = "%d,%d,%s,30,1.2,0,0,0,0,0,5,9,1,0,1,"
        # In room_a he is as well seen as before, but the other two are gone and one of them strikes from there; in room_b nothing is lost.
        before = self.file("before.csv", same % (1, 10, "room_a") + "0,-20,2,0,1,0", same % (1, 11, "room_a") + "0,-20,2,0,0,0", same % (2, 1, "room_b") + "0.2,-20,1,0,1,0", head=COST_HEAD)
        after = self.file("after.csv", same % (1, 10, "room_a") + "0,-40,2,2,1,1", same % (1, 11, "room_a") + "0.2,-40,2,1,0,0", same % (2, 1, "room_b") + "0.2,-20,1,0,1,0", head=COST_HEAD)
        said = self.run_tool(before, after)
        self.assertIn("DEARER a: others outside 0.0 %, now 75.0 %", said)
        self.assertIn("DEARER a: blows from outside 0.0 %, now 100.0 %", said)
        self.assertIn("DEARER a: pressed in 0.0 %, now 50.0 %", said)
        self.assertNotIn("DEARER b", said)
        self.assertNotIn("DEARER", self.run_tool(before, before))
        self.assertIn("a, after                        -40.0    0.0 |      4   75.0 |      1  100.0 |   50.0", said)

    def test_says_when_the_files_do_not_tell_the_price(self):
        old = self.file("old.csv", "1,10,room_a,30,1.2,0,1.0,0,0,0,5,9,1,0,1")
        self.assertIn("what it costs is not in these files", self.run_tool(old, old))

    def test_says_when_nothing_is_the_same(self):
        with self.assertRaises(SystemExit):
            self.run_tool(self.file("a.csv", "1,10,room_a,30,1.2,0,1,0,0,0,5,9,1,0,0"), self.file("b.csv", "1,10,room_a,30,1.2,0,1,0,0,0,5,9,1,0,1"))


if __name__ == "__main__":
    unittest.main()
