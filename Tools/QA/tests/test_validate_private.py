import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import validate_private as private

# Written in pieces, so that this file does not fail the check itself.
MAC, WINDOWS = "/Use" + "rs/somebody/game/a.png", "C:\\Use" + "rs\\somebody\\a.png"


class Find(unittest.TestCase):
    def test_paths_of_a_person(self):
        for text in (MAC, WINDOWS, WINDOWS.replace("\\", "/"), "/ho" + "me/somebody/a"):
            self.assertIsNotNone(private.find(b"\x00\x01" + text.encode() + b"\xff"), text)
        self.assertIsNotNone(private.find(b"\x07" + MAC.encode("utf-16-le")))

    def test_places_that_name_nobody(self):
        for text in ("/Users/Shared/Epic Games/UE_5.8/Engine", "../../../SourceArt/textures/T_A.png", "https://example.org/Users"):
            self.assertIsNone(private.find(text.encode()), text)
        self.assertIsNone(private.find("/Users/Shared/Epic Games/".encode("utf-16-le")))


class Repository(unittest.TestCase):
    def test_counts_files_and_pointers(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / "a.uasset").write_bytes(b"\x00" + MAC.encode() + b"\x00")
            (root / "b.txt").write_text("nothing")
            (root / "c.png").write_text("version https://git-lfs.github.com/spec/v1\noid sha256:0\nsize 1\n")
            subprocess.run(["git", "init", "-q", folder], check=True)
            subprocess.run(["git", "-C", folder, "add", "-A"], check=True, env={"PATH": "/usr/bin:/bin", "GIT_CONFIG_GLOBAL": "/dev/null", "HOME": folder})
            found, checked, pointers = private.validate(root)
            self.assertEqual(([name for name, _ in found], checked, pointers), (["a.uasset"], 2, 1))


if __name__ == "__main__":
    unittest.main()
