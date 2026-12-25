"""Checks how package.py judges the unattended runs of the game. Run: python3 -m unittest discover -s Build/Scripts"""
import base64
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import package  # noqa: E402

LOG = "[2026.12.21][ 12]LogHata: Display: "
JPEG = b"\xff\xd8 a picture"


def picture_lines(name, data, pieces=2):
    text = base64.b64encode(data).decode()
    size = -(-len(text) // pieces)
    return [LOG + "HATA_AUTOPLAY PICTURE %s %d/%d %s" % (name, i + 1, pieces, text[i * size:(i + 1) * size]) for i in range(pieces)]


class Verdicts(unittest.TestCase):
    def test_judge(self):
        judge = package.judge_autoplay
        self.assertIsNone(judge([LOG + "HATA_AUTOPLAY PASS boss: Gonzo fell\n"], 0, False))
        self.assertIn("code 1", judge([LOG + "HATA_AUTOPLAY PASS boss: Gonzo fell\n"], 1, False))
        self.assertEqual("FAIL boss: too slow", judge([LOG + "HATA_AUTOPLAY FAIL boss: too slow\r\n"], 1, False))
        self.assertIn("without reporting", judge(["HATA_AUTOPLAY START boss\n"], 0, False))
        self.assertIn("in time", judge(["HATA_AUTOPLAY START boss\n"], -9, True))
        self.assertIsNotNone(judge(["HATA_AUTOPLAY PASS a: b\nHATA_AUTOPLAY FAIL a: closed"], 0, False))

    def test_flow_check(self):
        judge = package.judge_flow_check
        self.assertEqual((None, "PASS 782 steps, 840.5 s"), judge([LOG + "HATA_FLOW_CHECK ok 1.0 s: title\n" + LOG + "HATA_FLOW_CHECK PASS 782 steps, 840.5 s\n"], 0, False))
        self.assertIn("has not got", judge([LOG + "HATA_FLOW_CHECK FAIL the map has not got a place (after 3 good steps, 9.0 s)\n"], 1, False)[0])
        self.assertIn("in time", judge([LOG + "HATA_FLOW_CHECK ok 1.0 s: title\n"], -9, True)[0])
        self.assertIn("without reporting", judge([LOG + "HATA_FLOW_CHECK ok 1.0 s: title\n"], 0, False)[0])
        self.assertIn("code 3", judge([LOG + "HATA_FLOW_CHECK PASS 782 steps, 840.5 s\n"], 3, False)[0])

    def test_lines_are_kept_once_and_in_order(self):
        text = "\n".join([LOG + "HATA_AUTOPLAY CHEAT skips rooms", LOG + "HATA_AUTOPLAY STEP 1.0 s: room", LOG + "HATA_AUTOPLAY PASS x: y"])
        self.assertEqual(["CHEAT skips rooms", "PASS x: y"], package.autoplay_lines([text, text], ["CHEAT", "PASS"]))

    def test_pictures(self):
        read = package.read_autoplay_pictures
        lines = picture_lines("title", JPEG) + picture_lines("boss", JPEG + b"!", 3)
        self.assertEqual({"title": JPEG, "boss": JPEG + b"!"}, read(["\n".join(lines)]))
        self.assertEqual({"title": JPEG}, read(["\r\n".join(lines[:-1])]), "an incomplete picture is left out")
        self.assertEqual({}, read(["\n".join(picture_lines("text", b"not a picture"))]))
        self.assertEqual({}, read(["HATA_AUTOPLAY PICTURE ../../x 1/1 " + base64.b64encode(JPEG).decode()]), "names cannot leave the folder")


class Launches(unittest.TestCase):
    """A shell script stands in for the packaged game."""

    def play(self, game, *scripts):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            subprocess.run(["git", "init", "-q", str(root)], check=True)
            launcher = root / "game"
            launcher.write_text("#!/bin/sh\n" + game)
            launcher.chmod(0o755)
            packager = package.Packager(root, "Mac", "Development", None, 5, autoplay=scripts)
            packager.logs.mkdir(parents=True)
            find, package.find_game = package.find_game, lambda archive, target: (launcher, launcher)
            try:
                packager.play()
                error = None
            except package.StepFailed as failure:
                error = str(failure)
            finally:
                package.find_game = find
            report = packager.write_report(error).read_text(encoding="utf-8")
            files = sorted(p.name for p in packager.reports.rglob("*.jpg"))
            return packager.steps, error, report, files

    def test_every_script_has_its_own_line(self):
        game = 'case "$*" in *=boss*) echo "HATA_AUTOPLAY FAIL boss: lost"; exit 1;; esac\necho "HATA_AUTOPLAY PASS x: fine"\n'
        steps, error, report, _ = self.play(game, "slice", "boss", "death")
        self.assertEqual([("autoplay slice", "PASS"), ("autoplay boss", "FAIL"), ("autoplay death", "PASS")], [s[:2] for s in steps])
        self.assertIn("boss: FAIL boss: lost", error)
        self.assertIn("| autoplay death | PASS |", report)

    def test_save_needs_three_launches(self):
        steps, error, report, _ = self.play('echo "HATA_AUTOPLAY NOTE $*"\necho "HATA_AUTOPLAY PASS save: fine"\n', "save")
        self.assertIsNone(error)
        self.assertEqual([1, 2, 3], [n for n in (1, 2, 3) if "-HataAutoplayPart=%d " % n in report])
        self.assertIn("-nullrhi", report)

    def test_a_start_that_dies_before_its_first_line_is_repeated_once_and_reported(self):
        steps, error, report, _ = self.play('[ -f "$0.ran" ] || { touch "$0.ran"; kill -SEGV $$; }\necho "HATA_AUTOPLAY PASS boss: fine"\n', "boss")
        self.assertIsNone(error)
        self.assertIn("- Repeated start: autoplay-boss: the first start died with signal 11", report)
        steps, error, report, _ = self.play("kill -SEGV $$\n", "boss")
        self.assertIn("without reporting", error)
        steps, error, report, _ = self.play("echo a line; kill -SEGV $$\n", "boss")
        self.assertIn("without reporting", error)
        self.assertNotIn("Repeated start", report)

    def test_real_time_sends_pictures(self):
        lines = "\n".join("echo '%s'" % line for line in picture_lines("title", JPEG))
        steps, error, report, files = self.play(lines + '\necho "HATA_AUTOPLAY NOTE $*"\necho "HATA_AUTOPLAY PASS boss: fine"\n', "boss:real")
        self.assertIsNone(error)
        self.assertEqual(["title.jpg"], files)
        self.assertNotIn("-nullrhi", report)


if __name__ == "__main__":
    unittest.main()
