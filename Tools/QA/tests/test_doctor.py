import json
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "Build/Scripts"))
import doctor  # noqa: E402

SDK = {"MinVersion": "26.0.0", "MaxVersion": "27.9.0", "AppleVersionToLLVMVersions": ["17.0.0-19.1.4", "21.0.0-20.1.8"]}


def xcode(text, macos=(27, 0, 1), engine=(5, 8, 4), sdk=SDK):
    return doctor.judge_xcode(doctor.version(text), macos, engine, sdk)


class Judgements(unittest.TestCase):
    def test_versions(self):
        self.assertEqual((26, 1, 0), doctor.version("26.1"))
        self.assertLess(doctor.version("26.4"), doctor.version("26.4.1"))

    def test_relaxed_json(self):
        text = '{ // note\n "url": "https://x//y", "list": ["a,]", 1,],\n}'
        self.assertEqual({"url": "https://x//y", "list": ["a,]", 1]}, doctor.relaxed_json(text))

    def test_xcode(self):
        for text, expected in (("25.4", "FAIL"), ("26.0", "OK"), ("26.1.1", "OK"), ("26.4", "FAIL"), ("26.4.1", "FAIL"), ("26.6", "WARN"), ("27.3", "WARN")):
            self.assertEqual(expected, xcode(text).status, text)

    def test_xcode_outside_the_engines_own_range(self):
        check = xcode("27.3", sdk=dict(SDK, MaxVersion="26.9.0"))
        self.assertEqual("FAIL", check.status)
        self.assertIn("26.9.0", check.detail)

    def test_xcode_27_on_macos_27_needs_the_hotfix(self):
        self.assertEqual("FAIL", xcode("27.3", engine=(5, 8, 3)).status)
        self.assertEqual("WARN", xcode("27.3", engine=(5, 8, 4)).status)
        self.assertEqual("WARN", xcode("26.6", engine=(5, 8, 3)).status)

    def test_xcode_is_never_ok_without_the_engines_file(self):
        self.assertEqual("WARN", xcode("26.1.1", engine=None, sdk=None).status)

    def test_clang(self):
        self.assertIsNone(doctor.judge_clang((21, 0, 0), SDK))
        self.assertEqual("WARN", doctor.judge_clang((22, 0, 0), SDK).status)

    def test_msvc(self):
        for found, expected in (([], "FAIL"), ([(14, 38, 33130)], "FAIL"), ([(14, 44, 35211)], "OK"), ([(14, 51, 36000)], "FAIL"), ([(14, 50, 35723), (14, 51, 36000)], "WARN")):
            self.assertEqual(expected, doctor.judge_msvc(found, None).status, found)
        self.assertEqual("FAIL", doctor.judge_msvc([(14, 44, 35211)], {"MinimumVisualCppVersion": "14.50.35723"}).status)

    def test_windows_sdk(self):
        for found, expected in (([], "FAIL"), ([(10, 0, 19041, 0)], "FAIL"), ([(10, 0, 22621, 0)], "WARN"), ([(10, 0, 22621, 0), (10, 0, 26100, 0)], "OK")):
            self.assertEqual(expected, doctor.judge_windows_sdk(found).status, found)


class FindEngine(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.engine = Path(folder.name) / "UE_5.8"

    def install(self, minor=8, complete=True):
        files = {"Engine/Build/Build.version": json.dumps({"MajorVersion": 5, "MinorVersion": minor, "PatchVersion": 4, "Changelist": 1})}
        if complete:
            files["Engine/Source/Runtime/Core/Public/CoreMinimal.h"] = ""
            for tool in ("build", "uat"):
                files[str(doctor.engine_tool(self.engine, tool).relative_to(self.engine))] = ""
        for name, text in files.items():
            (self.engine / name).parent.mkdir(parents=True, exist_ok=True)
            (self.engine / name).write_text(text)

    def statuses(self):
        return [c.status for c in doctor.find_engine(str(self.engine), ROOT)[2]]

    def test_absent(self):
        self.assertEqual(["FAIL"], self.statuses())

    def test_complete(self):
        self.install()
        self.assertEqual(["OK"], self.statuses())
        with mock.patch.dict(os.environ, {"UE_ROOT": str(self.engine)}):
            self.assertEqual((5, 8, 4), doctor.find_engine(None, ROOT)[1])

    def test_wrong_version(self):
        self.install(minor=9)
        self.assertEqual(["FAIL"], self.statuses())

    def test_missing_components(self):
        self.install(complete=False)
        self.assertEqual(["OK", "FAIL"], self.statuses())


if __name__ == "__main__":
    unittest.main()
