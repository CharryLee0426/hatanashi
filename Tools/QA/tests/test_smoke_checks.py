"""Compiles the engine-free half of the game's -HataSmoke mode against HataCore and runs it on the real data."""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
CORE = ROOT / "Source/HataCore"
GAME = ROOT / "Source/Hatanashi/Private"
FLAGS = ["-std=c++20", "-Wall", "-Wextra", "-Werror", "-Wshadow", "-fno-exceptions", "-fno-rtti", "-I", str(CORE / "Public"), "-I", str(GAME)]
COMPILER = shutil.which("c++") if os.name == "posix" else None    # MSVC compiles the core itself in Tests/Core

sys.path.insert(0, str(ROOT / "Build/Scripts"))
import package  # noqa: E402


@unittest.skipUnless(COMPILER, "needs a Unix c++ compiler")
class SmokeChecks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder = tempfile.TemporaryDirectory()
        cls.addClassCleanup(folder.cleanup)
        cls.folder = Path(folder.name)
        cls.program = cls.folder / "smoke"
        sources = [p for p in sorted((CORE / "Private").glob("*.cpp")) if p.name != "HataCoreModule.cpp"]
        sources += [GAME / "SmokeChecks.cpp", GAME / "SmokePicture.cpp", Path(__file__).with_name("smoke_main.cpp")]
        jobs = [(source, cls.folder / (source.name + ".o")) for source in sources]
        for at in range(0, len(jobs), 4):                         # four at a time: other work shares the machine
            running = [subprocess.Popen([COMPILER] + FLAGS + ["-O1", "-c", str(s), "-o", str(o)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT) for s, o in jobs[at:at + 4]]
            for process in running:
                output = process.communicate()[0]
                if process.returncode:
                    raise AssertionError(output.decode("utf-8", "replace"))
        subprocess.run([COMPILER] + [str(o) for _, o in jobs] + ["-o", str(cls.program)], check=True)

    def smoke(self, *arguments):
        done = subprocess.run([str(self.program)] + [str(a) for a in arguments], stdout=subprocess.PIPE, timeout=30)
        return done.returncode, done.stdout.decode("utf-8")

    def data(self, name):
        """A copy of the data of the game. The rooms of a chapter can be merged before its enemies and its boss; until those are there the placeholders stand in
        for them, as in Tests/Core. The game itself has no placeholders: its smoke test fails until every branch of the chapter is merged."""
        data = self.folder / name
        shutil.copytree(str(ROOT / "Content/Data"), str(data))
        for kind in ("enemies", "bosses"):
            for path in sorted((ROOT / "Tests/Data").glob("chapter*/%s/*.json" % kind)):
                if not (data / kind / path.name).exists():
                    shutil.copy(str(path), str(data / kind / path.name))
        return data

    def test_passes_on_real_data_and_rejects_broken_data(self):
        save = self.folder / "save.json"
        code, output = self.smoke(self.data("Whole"), save)
        self.assertEqual(0, code, output)
        self.assertIn("PASS", output)

        broken = self.data("Data")
        (broken / "run/boons_peasant.json").write_text('{"boons": [', encoding="utf-8")
        code, output = self.smoke(broken, save)
        self.assertEqual(1, code)
        self.assertIn("run/boons_peasant.json", output)

        (self.folder / "Empty").mkdir()
        self.assertIn("no JSON files", self.smoke(self.folder / "Empty", save)[1])

    def test_rejects_data_the_game_cannot_play(self):
        cases = {
            "boon": ("run/boons_peasant.json", '"behaviour": "stand_ground"', '"behaviour": "stand_grund"'),
            "boss": ("bosses/chapter1.json", '"spear_stuck"', '"spear_stuk"'),
            "kit": ("combat/player_moves.json", '"rank": "ashigaru"', '"rank": "ashigar"'),
        }
        for name, (path, good, bad) in cases.items():
            with self.subTest(name):
                data = self.data("Data_" + name)
                text = (data / path).read_text(encoding="utf-8")
                self.assertIn(good, text)
                (data / path).write_text(text.replace(good, bad), encoding="utf-8")
                code, output = self.smoke(data, self.folder / "save.json")
                self.assertEqual(1, code, output)

    def picture(self, width, height, colour_at):
        """colour_at(x, y) returns (red, green, blue). Returns (exit code, output, picture as package.py reads it)."""
        raw = self.folder / "raw.bgra"
        raw.write_bytes(b"".join(bytes((*colour_at(x, y)[::-1], 255)) for y in range(height) for x in range(width)))
        code, output = self.smoke("picture", raw, width, height)
        return code, output, package.read_picture([output])

    def test_a_drawn_scene_passes_and_arrives_intact(self):
        sky, floor = (90, 140, 200), (60, 50, 40)
        code, output, picture = self.picture(1280, 72, lambda x, y: sky if y < 40 else floor)
        self.assertEqual(0, code, output[-200:])
        self.assertEqual((320, 18), picture[:2])
        self.assertEqual(bytes(sky) * 320 * 10 + bytes(floor) * 320 * 8, picture[2])

    def test_an_empty_screen_fails(self):
        noise = lambda x, y: ((x * 7 + y * 13) % 9,) * 3
        text = lambda x, y: (255, 0, 0) if y < 4 and x < 40 else (0, 0, 0)   # a line of debug text on black
        for name, colour_at in (("black", lambda x, y: (0, 0, 0)), ("grey", lambda x, y: (128, 128, 128)), ("noise", noise), ("text", text)):
            with self.subTest(name):
                code, output, _ = self.picture(320, 60, colour_at)
                self.assertEqual(1, code)
                self.assertIn("single colour", output)

    def test_odd_sizes(self):
        for width, height in ((1, 1), (321, 1), (333, 7), (5, 400)):
            picture = self.picture(width, height, lambda x, y: (x % 256, y % 256, 200))[2]
            self.assertIsNotNone(picture, (width, height))
        self.assertIn("the picture is empty", self.smoke("picture", self.folder / "raw.bgra", 0, 0)[1])


if __name__ == "__main__":
    unittest.main()
