#!/usr/bin/env python3
"""Tests for fetch_cc0.py and asset_csv.py in a scratch folder. No network: the inputs are tiny generated pictures.

  python3 Tools/Art/test_fetch_cc0.py
"""
import contextlib
import io
import json
import struct
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import asset_csv
import fetch_cc0


def write_png(path, width, height, value):
    chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    rows = b"".join(b"\0" + bytes((value + x + y) % 256 for x in range(width) for _ in range(3)) for y in range(height))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


class FetchTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.root = Path(self.folder.name).resolve()
        self.store = fetch_cc0.Store(self.root)
        self.manifest = self.root / "manifest.json"
        self.store.cache.mkdir(parents=True)
        for name, size, value in (("X_Roughness.png", (16, 16), 40), ("X_AmbientOcclusion.png", (16, 16), 120), ("X_wide.png", (16, 20), 80)):
            write_png(self.store.cache / name, *size, value)
        inputs = [dict(file=n, commit=False, url="https://ambientcg.com/none", sha256=asset_csv.sha256_file(self.store.cache / n)) for n in ("X_Roughness.png", "X_AmbientOcclusion.png", "X_wide.png")]
        self.manifest.write_text(json.dumps(dict(assets=[dict(name="X", kind="texture", provider="ambientcg", author="Someone", url="https://ambientcg.com/none", parts=inputs, derived=[
            dict(file="T_X_ORM.jpg", op="pack", roughness="X_Roughness.png", occlusion="X_AmbientOcclusion.png"),
            dict(file="T_X_D.jpg", op="resize", source="X_wide.png", size=[16, 16])])])))
        self.assertEqual(self.run_tool("--pin")[0], 0)
        self.orm = self.store.textures / "T_X_ORM.jpg"
        self.good = self.orm.read_bytes()
        self.rows = self.store.csv.read_text()

    def run_tool(self, *arguments):
        text = io.StringIO()
        with contextlib.redirect_stdout(text), contextlib.redirect_stderr(text):
            code = fetch_cc0.main(list(arguments), self.store, self.manifest)
        return code, text.getvalue()

    def test_altered_orm_is_reported_and_made_again(self):
        self.orm.write_bytes(self.good + b"tampered")
        code, text = self.run_tool("--check")
        self.assertEqual(code, 1)
        self.assertIn("changed T_X_ORM.jpg", text)
        self.assertEqual(self.store.csv.read_text(), self.rows)
        self.assertEqual(self.run_tool()[0], 0)
        self.assertEqual(self.orm.read_bytes(), self.good)
        self.assertEqual(self.store.csv.read_text(), self.rows, "the recorded hash must not move")
        self.assertEqual(self.run_tool("--check")[0], 0)

    def test_plain_pin_does_not_accept_an_altered_file(self):
        self.orm.write_bytes(self.good + b"tampered")
        self.assertEqual(self.run_tool("--pin")[0], 0)
        self.assertEqual(self.orm.read_bytes(), self.good)

    def test_result_that_differs_from_the_pin_is_refused(self):
        data = json.loads(self.manifest.read_text())
        data["assets"][0]["derived"][0]["sha256"] = "0" * 64
        self.manifest.write_text(json.dumps(data))
        code, text = self.run_tool()
        self.assertEqual(code, 1)
        self.assertIn("--repin T_X_ORM.jpg", text)
        self.assertEqual(self.store.csv.read_text(), self.rows)

    def test_repin_is_the_only_way_to_change_a_recorded_hash(self):
        self.orm.write_bytes(self.good + b"new version")
        self.assertEqual(self.run_tool("--repin", "T_X_ORM.jpg")[0], 0)
        self.assertNotEqual(self.store.csv.read_text(), self.rows)
        self.assertEqual(self.run_tool("--check")[0], 0)

    def test_csv_refuses_a_changed_hash(self):
        path = next(iter(asset_csv.read_rows(self.store.csv)))
        row = dict(asset_csv.read_rows(self.store.csv)[path], sha256="1" * 64)
        with self.assertRaises(asset_csv.HashChanged):
            asset_csv.upsert([row], csv_path=self.store.csv)
        self.assertEqual(self.store.csv.read_text(), self.rows)
        asset_csv.upsert([row], replace=True, csv_path=self.store.csv)
        self.assertEqual(asset_csv.read_rows(self.store.csv)[path]["sha256"], "1" * 64)


if __name__ == "__main__":
    unittest.main()
