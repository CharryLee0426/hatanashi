"""Drives Build/Scripts/package.py with a stand-in engine. This proves the script's logic, not that Unreal accepts its arguments."""
import contextlib
import io
import plistlib
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "Build/Scripts"))
import doctor  # noqa: E402
import package  # noqa: E402

GAME = r"""
#include <stdio.h>
#include <string.h>
#include <unistd.h>
int main(int argc, char** argv) {
    int smoke = 0;
    for (int i = 1; i < argc; ++i) smoke |= !strcmp(argv[i], "-HataSmoke");
    if (!smoke) return 9;
    if (PICTURE) printf("HATA_SMOKE PICTURE 4 2\n");
    for (int y = 0; PICTURE && y < 2; ++y) {
        printf("HATA_SMOKE ROW %d ", y);
        for (int x = 0; x < 4; ++x) printf("%02x2020", PICTURE == 1 ? x * 80 : 0);
        puts("");
    }
    puts(MESSAGE); fflush(stdout);
    if (HANG) sleep(60);
    return CODE;
}
"""
LOG = "[2026.12.21-10.00.00:000][  0]LogHata: Display: "


class JudgeSmoke(unittest.TestCase):
    def test_verdicts(self):
        judge = package.judge_smoke
        self.assertIsNone(judge([LOG + "HATA_SMOKE PASS\r\n"], 0, False))
        self.assertIn("without reporting", judge(["LogInit: ready\n"], 0, False))
        self.assertIn("without reporting", judge(["HATA_SMOKE PASSING THOUGHTS\n"], 0, False))
        self.assertIn("damaged save", judge(["HATA_SMOKE PASS\n", LOG + "HATA_SMOKE FAIL a damaged save was accepted\n"], 0, False))
        self.assertIn("code 3", judge(["HATA_SMOKE PASS\n"], 3, False))
        self.assertIn("in time", judge(["HATA_SMOKE PASS\n"], 0, True))


class JudgeSteps(unittest.TestCase):
    def test_core_tests(self):
        judge = package.judge_core_tests
        self.assertEqual(("PASS", "12 tests"), judge(0, "100% tests passed, 0 tests failed out of 12\n"))
        self.assertEqual(("PASS", "12 tests"), judge(0, "100% tests passed out of 12\n"))
        self.assertEqual("NOT CHECKED", judge(0, "No tests were found!!!\n")[0])
        self.assertEqual("PARTIAL", judge(0, "100% tests passed, 0 tests failed out of 12\nThe following tests did not run:\n")[0])
        self.assertEqual("FAIL", judge(8, "92% tests passed, 1 tests failed out of 12\n")[0])

    def test_validators(self):
        judge = package.judge_validator
        self.assertEqual("PASS", judge(0, "defined: 1\ndata: PASS, 0 errors, 0 warnings\n")[0])
        self.assertEqual(("PARTIAL", "data: PARTIAL, missing: run"), judge(3, "data: PARTIAL, missing: run\n"))
        self.assertEqual("NOT CHECKED", judge(3, "data: NOTHING CHECKED, missing: run\n")[0])
        self.assertEqual("NOT CHECKED", judge(0, "")[0])             # silence is not a pass
        self.assertEqual("FAIL", judge(1, "data: FAIL, 1 errors\n")[0])


class Picture(unittest.TestCase):
    LINES = ["%sHATA_SMOKE PICTURE 2 2" % LOG, "%sHATA_SMOKE ROW 0 000000ffffff" % LOG, "LogInit: something else", "%sHATA_SMOKE ROW 1 102030405060" % LOG]

    def test_reads_only_complete_pictures(self):
        whole = (2, 2, bytes.fromhex("000000ffffff102030405060"))
        self.assertEqual(whole, package.read_picture(["\r\n".join(self.LINES) + "\r\n"]))
        self.assertEqual(whole, package.read_picture(["nothing here", "\n".join(self.LINES)]))
        self.assertIsNone(package.read_picture(["\n".join(self.LINES[:3])]))
        self.assertIsNone(package.read_picture(["\n".join(self.LINES).replace("405060", "40506")]))
        self.assertIsNone(package.read_picture([""]))

    def test_the_last_picture_counts(self):
        self.assertEqual((1, 1, b"\1\2\3"), package.read_picture(["\n".join(self.LINES + ["HATA_SMOKE PICTURE 1 1", "HATA_SMOKE ROW 0 010203"])]))

    def test_single_colour_is_refused(self):
        self.assertIsNone(package.judge_picture((2, 1, b"\0\0\0\0\x40\0")))
        self.assertIn("single colour", package.judge_picture((2, 1, b"\0\0\0\5\5\5")))
        self.assertIn("no complete picture", package.judge_picture(None))


class Architectures(unittest.TestCase):
    def read(self, content):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "game"
            path.write_bytes(content)
            return package.architectures(path)

    def test_headers(self):
        pe = lambda machine: b"MZ".ljust(0x3C, b"\0") + struct.pack("<I", 0x80) + b"\0" * 0x40 + struct.pack("<4sH", b"PE\0\0", machine)
        self.assertEqual(["x64"], self.read(pe(0x8664)))
        self.assertEqual(["arm64"], self.read(pe(0xAA64)))
        self.assertEqual(["arm64"], self.read(struct.pack("<II", 0xFEEDFACF, 0x0100000C)))
        fat = struct.pack(">II", 0xCAFEBABE, 2) + struct.pack(">IIIII", 0x01000007, 0, 0, 0, 0) + struct.pack(">IIIII", 0x0100000C, 0, 0, 0, 0)
        self.assertEqual(["x86_64", "arm64"], self.read(fat))
        self.assertEqual(["unknown"], self.read(b"#!/bin/sh\n"))


class FindWindowsGame(unittest.TestCase):
    def test_launcher_and_binary(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            with self.assertRaises(package.StepFailed):
                package.find_game(root, "Win64")
            for name in ("Windows/Hatanashi.exe", "Windows/Hatanashi/Binaries/Win64/Hatanashi-Win64-Shipping.exe"):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).touch()
            launcher, binary = package.find_game(root, "Win64")
            self.assertEqual(("Hatanashi.exe", "Hatanashi-Win64-Shipping.exe"), (launcher.name, binary.name))


class ProjectConfig(unittest.TestCase):
    def test_the_editor_has_no_reason_to_change_it(self):
        """Without a SecurityToken line the editor writes a random one into this file at every fresh checkout."""
        text = (Path(__file__).resolve().parents[3] / "Config/DefaultEngine.ini").read_text(encoding="utf-8")
        section = text.partition("[/Script/AndroidFileServerEditor.AndroidFileServerRuntimeSettings]")[2].partition("[")[0]
        self.assertIn("\nSecurityToken=\n", section)

    @unittest.skipUnless((Path(__file__).resolve().parents[3] / ".git").exists(), "not a Git checkout")
    def test_what_packaging_writes_is_ignored(self):
        """Otherwise no run could end with PASS: BuildCookRun raises its version counter every time."""
        root = Path(__file__).resolve().parents[3]
        for name in ("Build/Mac/hatanashi.PackageVersionCounter", "Build/Mac/FileOpenOrder/EditorOpenOrder.log", "Build/Mac/Resources/Info.Template.plist"):
            self.assertEqual(0, subprocess.call(["git", "-C", str(root), "check-ignore", "-q", name]), name)


@unittest.skipUnless(sys.platform == "darwin", "the stand-in engine builds a Mac app")
class WholeRun(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root, self.engine = Path(folder.name) / "project", Path(folder.name) / "engine"
        self.script(self.root / "Tests/run.sh", "echo 100% tests passed, 0 tests failed out of 3")
        for tool in ("data", "licenses"):
            self.script(self.root / ("Tools/QA/validate_%s.py" % tool), "print('%s: PASS, 0 errors')" % tool, shebang="")
        self.script(self.engine / "Engine/Build/BatchFiles/Mac/Build.sh", "echo built $1")
        self.script(self.engine / "Engine/Binaries/Mac/UnrealEditor-Cmd", 'mkdir -p "{0}"; touch "{1}"'.format((self.root / package.BOOT_MAP).parent, self.root / package.BOOT_MAP))
        (self.root / ".gitignore").write_text("/Dist/\n__pycache__/\n")
        self.git("init", "-q")
        self.commit(package.BOOT_MAP)

    def git(self, *arguments):
        subprocess.run(["git", "-C", str(self.root), "-c", "user.name=Test", "-c", "user.email=test@example.invalid", "-c", "commit.gpgsign=false"] + list(arguments), check=True)

    def commit(self, *new_files):
        for name in new_files:
            (self.root / name).parent.mkdir(parents=True, exist_ok=True)
            (self.root / name).touch()
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "test")

    def script(self, path, body, shebang="#!/bin/sh\n"):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(shebang + body + "\n")
        path.chmod(0o755)

    def fake_uat(self, message="HATA_SMOKE PASS", code=0, hang=0, arch="arm64", exit_code=0, picture=1, extra=""):
        source, binary, plist = (self.engine / name for name in ("game.c", "game", "Info.plist"))
        source.write_text(GAME)
        subprocess.run(["cc", "-arch", arch, "-DMESSAGE=\"%s\"" % message, "-DCODE=%d" % code, "-DHANG=%d" % hang, "-DPICTURE=%d" % picture, str(source), "-o", str(binary)], check=True)
        plist.write_bytes(plistlib.dumps({"CFBundleExecutable": "Hatanashi"}))
        self.script(self.engine / "Engine/Build/BatchFiles/RunUAT.sh", """
for a in "$@"; do case $a in -archivedirectory=*) out=${a#-archivedirectory=};; esac; done
[ %d = 0 ] || exit %d
%s
app="$out/Mac/Hatanashi.app/Contents"; mkdir -p "$app/MacOS"
cp "%s" "$app/MacOS/Hatanashi"; cp "%s" "$app/Info.plist" """ % (exit_code, exit_code, extra, binary, plist))

    def execute(self, checks=(doctor.Check("OK", "stand-in", ""),), timeout=20, jobs=0, unfinished=None):
        packager = package.Packager(self.root, "Mac", "Development", None, timeout, jobs=jobs, unfinished=unfinished)
        console = io.StringIO()
        with mock.patch.object(doctor, "examine", return_value=(self.engine, (5, 8, 4), list(checks))), contextlib.redirect_stdout(console):
            code = packager.execute()
        reports = list((self.root / "Dist/Reports").glob("*.md"))
        self.assertEqual(1, len(reports))
        return code, reports[0].read_text(encoding="utf-8")

    def assert_failed(self, reason, code, report):
        self.assertEqual(1, code)
        self.assertIn("**Result: FAIL", report)
        self.assertNotIn("**Result: PASS", report)
        self.assertIn(reason, report)

    def assert_incomplete(self, reason, code, report):
        self.assertEqual(3, code, report)
        self.assertIn("**Result: INCOMPLETE", report)
        self.assertNotIn("**Result: PASS", report)
        self.assertIn(reason, report.split("**Result: ")[1].split("**")[0])

    def test_job_limit_reaches_both_builds(self):
        self.script(self.engine / "Engine/Build/BatchFiles/Mac/Build.sh", 'echo "$@"')
        self.fake_uat(extra='echo "$@"')
        self.execute(jobs=4)
        logs = {path.name[3:]: path.read_text() for path in (self.root / "Dist/Reports").glob("*-logs/*.log")}
        self.assertIn(" -MaxParallelActions=4", logs["editor-build.log"])
        self.assertIn(" -ubtargs=-MaxParallelActions=4", logs["package.log"])

    def test_pass(self):
        self.fake_uat()
        code, report = self.execute()
        self.assertEqual(0, code, report)
        self.assertIn("**Result: PASS**", report)
        head = doctor.run("git", "-C", str(self.root), "rev-parse", "HEAD")[1]
        for text in ("- Engine: 5.8.4", "- Machine: ", "- Commit: %s, 0 uncommitted files (read when BuildCookRun started)" % head, "| smoke test | PASS |"):
            self.assertIn(text, report)
        picture = next((self.root / "Dist/Reports").glob("*-picture.png"))
        self.assertIn("![picture](%s)" % picture.name, report)
        self.assertTrue(picture.read_bytes().startswith(b"\x89PNG"))

    def test_data_that_nobody_checked_is_not_a_pass(self):
        """The real validators on a project without data or binaries, as in the first review."""
        for tool in ("validate_data.py", "validate_licenses.py"):
            (self.root / "Tools/QA" / tool).write_bytes((ROOT / "Tools/QA" / tool).read_bytes())
        (self.root / "Tools/QA/__pycache__").mkdir(exist_ok=True)
        (self.root / package.BOOT_MAP).unlink()
        self.commit("LICENSES/assets.csv", "Source/Run.cpp")
        (self.root / "LICENSES/assets.csv").write_text("path,source_url,author,licence,sha256,date\n")
        self.commit()
        self.fake_uat()
        code, report = self.execute()
        self.assert_incomplete("data check: NOT CHECKED", code, report)
        self.assertIn("| data check | NOT CHECKED | data: NOTHING CHECKED", report)
        self.assertIn("| licence check | NOT CHECKED |", report)

    def test_a_package_with_an_unfinished_chapter_says_so(self):
        self.script(self.root / "Tools/QA/validate_data.py", "import sys\nprint('data: PASS, 0 errors' if '--extra' in sys.argv else 'data: FAIL, 1 errors')\nraise SystemExit('--extra' not in sys.argv)", shebang="")
        self.commit()
        self.fake_uat()
        code, report = self.execute(unfinished="Tests/Data/chapter4")
        self.assert_incomplete("stand-ins in Tests/Data/chapter4, which are not in the package", code, report)
        self.assertIn("| data check | PASS |", report)

    def test_partly_checked_data_is_not_a_pass(self):
        self.script(self.root / "Tools/QA/validate_data.py", "print('data: PARTIAL, 0 errors, missing: enemies')\nraise SystemExit(3)", shebang="")
        self.commit()
        self.fake_uat()
        code, report = self.execute()
        self.assert_incomplete("missing: enemies", code, report)
        self.assertIn("| data check | PARTIAL |", report)

    def test_generated_boot_map_is_reported_as_uncommitted(self):
        (self.root / package.BOOT_MAP).unlink()
        self.commit()
        self.fake_uat()
        code, report = self.execute()
        self.assert_incomplete("1 uncommitted files", code, report)
        self.assertIn("?? " + package.BOOT_MAP, report)

    def test_change_during_packaging_is_reported(self):
        self.fake_uat(extra='echo changed > "%s"' % (self.root / "Tests/run.sh"))
        self.assert_incomplete("changed while BuildCookRun was running", *self.execute())

    def test_project_outside_git_is_not_a_pass(self):
        shutil.rmtree(str(self.root / ".git"))
        self.fake_uat()
        self.assert_incomplete("could not name the commit", *self.execute())

    def test_pass_without_a_picture_is_refused(self):
        self.fake_uat(picture=0)
        self.assert_failed("no complete picture", *self.execute())

    def test_single_colour_picture_is_refused_and_kept(self):
        self.fake_uat(picture=2)
        self.assert_failed("single colour", *self.execute())
        self.assertEqual(1, len(list((self.root / "Dist/Reports").glob("*-picture.png"))))

    def test_game_reports_a_failure(self):
        self.fake_uat(message="HATA_SMOKE FAIL no JSON files", code=1)
        self.assert_failed("HATA_SMOKE FAIL no JSON files", *self.execute())

    def test_game_says_nothing(self):
        self.fake_uat(message="ready")
        self.assert_failed("without reporting a result", *self.execute())

    def test_game_hangs_and_is_stopped(self):
        self.fake_uat(message="ready", hang=1)
        self.assert_failed("did not exit in time", *self.execute(timeout=1))
        self.assertNotIn(str(self.root), doctor.run("ps", "-axo", "command")[1])

    def test_intel_only_build_is_refused(self):
        self.fake_uat(arch="x86_64")
        self.assert_failed("built for x86_64", *self.execute())

    def test_failed_packaging_never_reuses_an_old_package(self):
        self.fake_uat(exit_code=5)
        old = self.root / "Dist/Mac-Development/Mac/Hatanashi.app"
        old.mkdir(parents=True)
        code, report = self.execute()
        self.assert_failed("package failed with exit code 5", code, report)
        self.assertIn("| smoke test | NOT RUN |", report)
        self.assertFalse(old.exists())

    def test_missing_boot_map(self):
        (self.root / package.BOOT_MAP).unlink()
        self.fake_uat()
        self.script(self.engine / "Engine/Binaries/Mac/UnrealEditor-Cmd", "exit 0")
        self.assert_failed("did not create Content/Hata/Maps/L_Boot.umap", *self.execute())

    def test_doctor_failure_stops_everything(self):
        code, report = self.execute(checks=[doctor.Check("FAIL", "Unreal Engine", "not found")])
        self.assert_failed("doctor found problems: Unreal Engine", code, report)
        self.assertNotIn("core tests", report)


if __name__ == "__main__":
    unittest.main()
