import io
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest import mock

QA = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(QA))
import read_record  # noqa: E402

RECORDS = QA.parents[1] / "Tests/Data/record"          # written by test_ending of the core, which checks them too


class RecordTests(unittest.TestCase):
    def ask(self, *arguments):
        out, err = io.StringIO(), io.StringIO()
        with mock.patch.object(sys, "argv", ["read_record.py", *map(str, arguments)]), redirect_stdout(out), redirect_stderr(err):
            code = read_record.main()
        return code, out.getvalue(), err.getvalue()

    def changed(self, name, change, sign=True):
        data = change((RECORDS / name).read_text(encoding="utf-8")).encode("utf-8")
        if sign:
            at = data.rfind(b',"checksum"')
            data = data[:at] + b',"checksum":"' + read_record.checksum(data[:at]).encode() + b'"}'
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        path = Path(folder.name) / "save.json"
        path.write_bytes(data)
        return path

    def test_it_says_what_the_game_says(self):
        for name, code in (("whole_game", 0), ("in_the_ending", 1)):
            with self.subTest(name):
                self.assertEqual((code, (RECORDS / (name + ".record")).read_text(encoding="utf-8"), ""), self.ask(RECORDS / (name + ".json"), "--json"))

    def test_what_a_person_reads(self):
        code, out, _ = self.ask(RECORDS / "whole_game.json")
        self.assertEqual(0, code)
        lines = out.splitlines()
        self.assertEqual(["ch1", "ch2", "ch3", "ch4", "ch5", "all"], [line.split()[0] for line in lines])
        self.assertNotIn("NOT COMPLETE", out)
        self.assertNotIn("program", out)
        code, out, _ = self.ask(RECORDS / "in_the_ending.json")
        self.assertEqual(1, code)
        self.assertIn("NOT COMPLETE", out)
        self.assertIn("ch5", [line.split()[0] for line in out.splitlines() if "not cleared yet" in line])

    def test_a_program_and_a_chapter_that_is_missing(self):
        code, out, _ = self.ask(self.changed("whole_game.json", lambda t: t.replace('"flag_game_ended"', '"flag_game_ended","flag_played_by_program"')))
        self.assertEqual(0, code)
        self.assertIn("played by a program", out)
        code, out, _ = self.ask(self.changed("whole_game.json", lambda t: t.replace('"chapter":"ch3","active"', '"chapter":"ch5","active"')), "--json")
        self.assertIn('"id":"ch5"', out)
        first = lambda t: t[:t.index('{"chapter":"ch1","active"')] + t[t.index('{"chapter":"ch2","active"'):]
        self.assertEqual(1, self.ask(self.changed("whole_game.json", first))[0])

    def test_no_save_and_a_damaged_one(self):
        self.assertEqual(2, self.ask(RECORDS / "nothing.json")[0])
        code, out, err = self.ask(self.changed("whole_game.json", lambda t: t.replace('"attempts":3', '"attempts":2', 1), sign=False))
        self.assertEqual((2, ""), (code, out))
        self.assertIn("checksum", err)
        self.assertEqual(2, self.ask(self.changed("whole_game.json", lambda t: t.replace('"game":"hatanashi"', '"game":"other"')))[0])
        self.assertEqual(2, self.ask(self.changed("whole_game.json", lambda t: "[]", sign=False))[0])


if __name__ == "__main__":
    unittest.main()
