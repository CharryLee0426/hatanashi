"""The fan on the ground is drawn by a material, and the tests of the core cannot look into that. They hold HataFxSweep.inl against the rule; here the
material has to be made of the same lines, or somebody has changed them and not run Tools/Editor/import_fx.py."""
import contextlib
import io
import runpy
import sys
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[3]

GROUND = ROOT / "Content/Hata/Fx/M_FxGround.uasset"


class GroundMaterialTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with mock.patch.object(sys, "argv", ["import_fx.py"]), contextlib.redirect_stdout(io.StringIO()):      # outside the editor it only counts what it has
            cls.code = runpy.run_path(str(ROOT / "Tools/Editor/import_fx.py"))["GROUND_COLOUR"]

    def test_the_formula_is_one_text(self):
        formula = (ROOT / "Source/Hatanashi/Private/HataFxSweep.inl").read_text("utf-8")
        self.assertIn(formula, self.code)
        self.assertIn('#include "HataFxSweep.inl"', (ROOT / "Source/Hatanashi/Private/HataFxSweep.h").read_text("utf-8"))

    def test_the_material_was_made_from_it(self):
        made = GROUND.read_bytes()
        if made.startswith(b"version https://git-lfs"):
            self.skipTest("the asset has not been fetched")
        self.assertTrue(self.code.encode("ascii") in made, "M_FxGround holds other code than import_fx.py: run Tools/Editor/import_fx.py again")


if __name__ == "__main__":
    unittest.main()
