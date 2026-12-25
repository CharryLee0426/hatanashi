import csv
import hashlib
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import record_generated  # noqa: E402


class RecordGenerated(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        (self.root / "LICENSES").mkdir()
        (self.root / "Content/Hata").mkdir(parents=True)
        self.table = self.root / "LICENSES/assets.csv"

    def write(self, *rows):
        with self.table.open("w", encoding="utf-8", newline="") as stream:
            writer = csv.DictWriter(stream, record_generated.FIELDS)
            writer.writeheader()
            writer.writerows(dict(zip(record_generated.FIELDS, row)) for row in rows)

    def read(self):
        with self.table.open(encoding="utf-8", newline="") as stream:
            return {row["path"]: row for row in csv.DictReader(stream)}

    def test_inherits_the_licence_and_keeps_dates_of_unchanged_files(self):
        self.write(("SourceArt/textures/T_Mud_D.jpg", "https://ambientcg.com/a", "ambientCG", "CC0-1.0", "x", "2026-01-01"), ("Content/Hata/Gone.uasset", "", "", "Original", "y", "2026-01-01"))
        (self.root / "Content/Hata/T_Mud_D.uasset").write_bytes(b"mud")
        (self.root / "Content/Hata/L_Boot.umap").write_bytes(b"map")
        self.assertEqual((2, 1), record_generated.update(self.root, "2026-02-02"))
        rows = self.read()
        self.assertEqual({"SourceArt/textures/T_Mud_D.jpg", "Content/Hata/T_Mud_D.uasset", "Content/Hata/L_Boot.umap"}, set(rows))
        self.assertEqual(("CC0-1.0", "ambientCG", hashlib.sha256(b"mud").hexdigest()), tuple(rows["Content/Hata/T_Mud_D.uasset"][k] for k in ("licence", "author", "sha256")))
        self.assertEqual("https://ambientcg.com/a", rows["Content/Hata/T_Mud_D.uasset"]["source_url"])
        self.assertEqual("Original", rows["Content/Hata/L_Boot.umap"]["licence"])
        (self.root / "Content/Hata/L_Boot.umap").write_bytes(b"new map")
        record_generated.update(self.root, "2026-03-03")
        self.assertEqual(("2026-02-02", "2026-03-03"), (self.read()["Content/Hata/T_Mud_D.uasset"]["date"], self.read()["Content/Hata/L_Boot.umap"]["date"]))

    def test_refuses_an_ambiguous_source(self):
        self.write(("SourceArt/a/X.jpg", "", "one", "CC0-1.0", "x", ""), ("SourceArt/b/X.png", "", "two", "Original", "y", ""))
        with self.assertRaises(SystemExit):
            record_generated.update(self.root, "2026-02-02")


if __name__ == "__main__":
    unittest.main()
