#!/usr/bin/env python3
"""Builds, packages and smoke-tests Hatanashi for the platform this script runs on.

Use package_mac.sh or package_win.ps1. Order: doctor, core tests, content checks, editor build, boot map, BuildCookRun,
then the packaged game itself with -HataSmoke. Every run writes a report to Dist/Reports, including runs that fail.

With --autoplay the packaged game also plays itself, once per script, through the same keys and sticks as a person:
  slice   chapter 1 from a new game to the promotion, with one deliberate death and the hidden well
  boss    Gonzo only; skips the rooms before him and says so
  death   one death, the hub, the next run
  save    stops in a fight and after a reward, starts again each time and compares
  ch2     chapter 2 from the ferry to the fall of its boss, with a save in which chapter 1 is done; as many runs as it takes
A script runs without a screen and faster than real time. Add ":real" (boss:real) to play it in real time in a window: that
gives pictures and frame times.

  exit 0  PASS: everything was checked, the packaged game reported "HATA_SMOKE PASS" and sent a picture of what it drew,
          and the package was built from a commit without any other files
  exit 3  INCOMPLETE: nothing failed, but one of these does not hold; the report says which
  exit 1  FAIL
"""
import argparse
import base64
import binascii
import datetime
import hashlib
import os
import platform
import plistlib
import re
import shutil
import signal
import struct
import subprocess
import sys
import time
import zlib
from pathlib import Path

import doctor

ROOT = Path(__file__).resolve().parents[2]
BOOT_MAP = "Content/Hata/Maps/L_Boot.umap"
HOSTS = {"darwin": ("Mac", "arm64"), "win32": ("Win64", "x64")}
PASS, FAIL, PARTIAL, NOT_CHECKED = "PASS", "FAIL", "PARTIAL", "NOT CHECKED"
# Script: launches it needs, seconds to wait for each of them without a screen, and in real time.
AUTOPLAY = {"slice": (1, 900, 3600), "boss": (1, 300, 900), "death": (1, 300, 600), "save": (3, 300, 600), "ch2": (1, 1800, 5400), "ch3": (1, 1800, 5400), "ch4": (1, 1800, 5400), "save_ch2": (4, 300, 600), "save_ch3": (4, 300, 600), "save_ch4": (4, 300, 600),
            "ferry_ch2": (1, 900, 1800), "ferry_ch3": (1, 900, 1800), "ferry_ch4": (1, 900, 1800), "damage": (1, 300, 600),
            "ch5": (1, 1800, 5400), "save_ch5": (4, 300, 600), "ferry_ch5": (1, 900, 1800), "ending": (1, 600, 1200), "game": (1, 5400, 14400)}


class StepFailed(Exception):
    pass


# --- Judging results --------------------------------------------------------------------------------------------------

def judge_exit(code, text):
    return (FAIL if code else PASS), "exit code %d" % code


def judge_core_tests(code, text):
    """ctest exits with 0 even when it found no test to run."""
    if code:
        return FAIL, "exit code %d" % code
    totals = re.findall(r"tests passed.*? out of (\d+)", text)
    if not totals or totals[-1] == "0":
        return NOT_CHECKED, "no test ran"
    if "The following tests did not run" in text:
        return PARTIAL, "some of the %s tests were skipped" % totals[-1]
    return PASS, "%s tests" % totals[-1]


def judge_validator(code, text):
    """The validators in Tools/QA end with one summary line, and exit with 3 when nothing or only a part was checked."""
    summary = (text.strip().splitlines() or [""])[-1]
    if code == 3:
        return (NOT_CHECKED if "NOTHING CHECKED" in summary else PARTIAL), summary
    if code:
        return FAIL, "exit code %d, %s" % (code, summary or "no output")
    return (PASS if re.match(r"\w+: PASS\b", summary) else NOT_CHECKED), summary or "the validator reported nothing"


def judge_smoke(texts, exit_code, timed_out):
    """texts: every captured output of the game. Returns the reason for failure, or None when the game passed."""
    text = "\n".join(texts)
    failures = re.findall(r"HATA_SMOKE FAIL[^\r\n]*", text)
    if failures:
        return failures[0]
    if timed_out:
        return "the game did not exit in time"
    if not re.search(r"HATA_SMOKE PASS\s*$", text, re.MULTILINE):
        return "the game exited (code %s) without reporting a result" % exit_code
    if exit_code != 0:
        return "the game reported PASS but exited with code %s" % exit_code
    return None


def read_picture(texts):
    """Returns (width, height, RGB bytes) of the last picture that the game wrote to its output, or None."""
    for text in texts:
        size, rows = None, {}
        for match in re.finditer(r"HATA_SMOKE (?:PICTURE (\d+) (\d+)|ROW (\d+) ((?:[0-9a-f]{2})+))\s*$", text, re.MULTILINE):
            if match.group(1):
                size, rows = (int(match.group(1)), int(match.group(2))), {}
            else:
                rows[int(match.group(3))] = bytes.fromhex(match.group(4))
        if size and rows and sorted(rows) == list(range(size[1])) and all(len(row) == 3 * size[0] for row in rows.values()):
            return size + (b"".join(rows[y] for y in range(size[1])),)
    return None


def judge_picture(picture):
    """The game applies a stricter rule itself; this makes sure that its PASS came with a picture of something."""
    if picture is None:
        return "the game sent no complete picture of what it drew"
    pixels = picture[2]
    if all(max(pixels[c::3]) - min(pixels[c::3]) <= 12 for c in range(3)):
        return "the picture that the game sent is a single colour"
    return None


def judge_autoplay(texts, exit_code, timed_out):
    """Like judge_smoke, for one launch of one script."""
    text = "\n".join(texts)
    failures = re.findall(r"HATA_AUTOPLAY (FAIL [^\r\n]*)", text)
    if failures:
        return failures[0].strip()
    if timed_out:
        return "the game did not exit in time"
    if not re.search(r"HATA_AUTOPLAY PASS \S", text):
        return "the game exited (code %s) without reporting a result" % exit_code
    if exit_code != 0:
        return "the game reported PASS but exited with code %s" % exit_code
    return None


def judge_flow_check(texts, exit_code, timed_out):
    """The same for the flow check, which walks through every screen, talk and room with a task, step by step. Returns (reason, what it says)."""
    said = re.findall(r"HATA_FLOW_CHECK ((?:PASS|FAIL) [^\r\n]*)", "\n".join(texts))
    if said and said[-1].startswith("FAIL"):
        return said[-1].strip(), said[-1].strip()
    if timed_out:
        return "the game did not exit in time", ""
    if not said:
        return "the game exited (code %s) without reporting a result" % exit_code, ""
    if exit_code != 0:
        return "the game reported PASS but exited with code %s" % exit_code, ""
    return None, said[-1].strip()


def autoplay_lines(texts, kinds):
    """The lines of the given kinds, in order and without the prefix of the log. The log can repeat what is on stdout."""
    lines = []
    for line in re.findall(r"HATA_AUTOPLAY ((?:%s) [^\r\n]*)" % "|".join(kinds), "\n".join(texts)):
        if line.strip() not in lines:
            lines.append(line.strip())
    return lines


def read_autoplay_pictures(texts):
    """Returns {name: JPEG bytes}. A picture that did not arrive completely is left out."""
    parts = {}
    for name, number, count, data in re.findall(r"HATA_AUTOPLAY PICTURE (\w+) (\d+)/(\d+) ([A-Za-z0-9+/=]+)\s*$", "\n".join(texts), re.MULTILINE):
        parts.setdefault((name, int(count)), {})[int(number)] = data
    pictures = {}
    for (name, count), found in parts.items():
        if sorted(found) == list(range(1, count + 1)):
            try:
                picture = base64.b64decode("".join(found[n] for n in range(1, count + 1)), validate=True)
            except binascii.Error:
                continue
            if picture.startswith(b"\xff\xd8"):
                pictures[name] = picture
    return pictures


def write_png(path, picture):
    width, height, pixels = picture
    rows = b"".join(b"\0" + pixels[y * width * 3:(y + 1) * width * 3] for y in range(height))

    def chunk(name, content):
        return struct.pack(">I", len(content)) + name + content + struct.pack(">I", zlib.crc32(name + content))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def architectures(binary):
    """Reads the CPU types straight from a Mach-O or PE header, so that the answer does not depend on local tools."""
    macho = {0x0100000C: "arm64", 0x01000007: "x86_64"}
    with open(str(binary), "rb") as handle:
        head = handle.read(4096)
    if head[:4] == b"\xcf\xfa\xed\xfe":
        return [macho.get(struct.unpack_from("<I", head, 4)[0], "unknown")]
    if head[:4] == b"\xca\xfe\xba\xbe":
        count = struct.unpack_from(">I", head, 4)[0]
        return [macho.get(struct.unpack_from(">I", head, 8 + 20 * i)[0], "unknown") for i in range(min(count, 16))]
    if head[:2] == b"MZ":
        with open(str(binary), "rb") as handle:
            handle.seek(struct.unpack_from("<I", head, 0x3C)[0])
            signature, machine = struct.unpack("<4sH", handle.read(6))
        if signature == b"PE\0\0":
            return [{0x8664: "x64", 0xAA64: "arm64"}.get(machine, "unknown")]
    return ["unknown"]


def find_game(archive, target):
    """Returns (file to launch, file whose CPU type matters)."""
    if target == "Mac":
        apps = [p for p in archive.rglob("*.app") if not any(q.suffix == ".app" for q in p.relative_to(archive).parents)]
        if len(apps) != 1:
            raise StepFailed("expected one .app below %s, found %d" % (archive, len(apps)))
        with open(str(apps[0] / "Contents/Info.plist"), "rb") as handle:
            binary = apps[0] / "Contents/MacOS" / plistlib.load(handle)["CFBundleExecutable"]
        return binary, binary
    launchers = list(archive.glob("Windows/Hatanashi*.exe"))
    binaries = list(archive.glob("Windows/Hatanashi/Binaries/Win64/Hatanashi*.exe"))
    if len(launchers) != 1 or len(binaries) != 1:
        raise StepFailed("expected one launcher and one game .exe below %s, found %d and %d" % (archive, len(launchers), len(binaries)))
    return launchers[0], binaries[0]


# --- Describing the run -----------------------------------------------------------------------------------------------

def tree_state(root):
    """Returns (commit or None, uncommitted files as "XY path"), as they are at this moment."""
    def git(*arguments):
        done = subprocess.run(["git", "-C", str(root)] + list(arguments), stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        return None if done.returncode else done.stdout.decode("utf-8", "replace")
    head, status = git("rev-parse", "HEAD"), git("status", "--porcelain=v1", "-z", "--untracked-files=all", "--no-renames")
    if head is None or status is None:
        return None, []
    return head.strip(), [entry for entry in status.split("\0") if entry]


def machine():
    if sys.platform == "darwin":
        def value(name):
            return doctor.run("sysctl", "-n", name)[1]
        return "%s (%s), %d GB, macOS %s" % (value("machdep.cpu.brand_string"), value("hw.model"), int(value("hw.memsize")) >> 30, platform.mac_ver()[0])
    script = ("$c=Get-CimInstance Win32_ComputerSystem; $p=Get-CimInstance Win32_Processor; $g=Get-CimInstance Win32_VideoController; "
              "'{0}, {1} GB, {2}' -f ($p.Name -join '+'), [math]::Round($c.TotalPhysicalMemory/1GB), ($g.Name -join '+')")
    return "%s, Windows %s" % (doctor.run("powershell", "-NoProfile", "-NonInteractive", "-Command", script)[1], platform.version())


def stop(process):
    """Ends only the process tree that this script started."""
    if sys.platform == "win32":
        doctor.run("taskkill", "/T", "/F", "/PID", str(process.pid))
    else:
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
    process.wait()


class Packager:
    def __init__(self, root, target, config, engine, smoke_timeout, rebuild_map=False, jobs=0, autoplay=(), reuse=False, unfinished=None, flow_check=False):
        self.root, self.target, self.config, self.engine = root, target, config, engine
        self.smoke_timeout, self.rebuild_map = smoke_timeout, rebuild_map
        self.autoplay, self.reuse, self.played, self.restarts = list(autoplay), reuse, [], []
        self.unfinished = unfinished
        self.flow_check = flow_check
        self.limit = ["-MaxParallelActions=%d" % jobs] if jobs else []       # an option of UnrealBuildTool; cooking ignores it
        self.host = "win32" if target == "Win64" else "darwin"
        self.started = datetime.datetime.now(datetime.timezone.utc)
        self.name = "%s-%s-%s" % (self.started.strftime("%Y%m%dT%H%M%SZ"), target, config)
        self.reports = root / "Dist/Reports"
        self.logs = self.reports / (self.name + "-logs")
        self.archive = root / "Dist" / ("%s-%s" % (target, config))
        self.tree, self.tree_read = tree_state(root), "at the start; packaging was not reached"
        self.steps, self.facts, self.gaps, self.doctor_text, self.picture = [], [], [], "", None

    def run(self, name, command, judge=judge_exit):
        log = self.logs / ("%02d-%s.log" % (len(self.steps) + 1, name.replace(" ", "-")))
        print("== %s (log: %s)" % (name, log), flush=True)
        begin = time.monotonic()
        with open(str(log), "wb") as out:
            try:
                code = subprocess.call([str(c) for c in command], stdout=out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, cwd=str(self.root))
            except OSError as error:
                out.write(str(error).encode())
                code = 127
        text = log.read_text(encoding="utf-8", errors="replace")
        result, detail = judge(code, text)
        self.record(name, result, detail, time.monotonic() - begin)
        if result == FAIL:
            print("\n".join(text.splitlines()[-25:]))
            raise StepFailed("%s failed with exit code %d, see %s" % (name, code, log))
        return log

    def record(self, name, result, detail, seconds):
        self.steps.append((name, result, detail, seconds))
        if result in (PARTIAL, NOT_CHECKED):
            self.gaps.append("%s: %s, %s" % (name, result, detail))

    # Steps ------------------------------------------------------------------------------------------------------------

    def check_machine(self):
        begin = time.monotonic()
        path, found, checks = doctor.examine(self.engine)
        self.doctor_text = doctor.render(checks)
        print(self.doctor_text)
        failed = [c.name for c in checks if c.status == doctor.FAIL]
        self.record("doctor", FAIL if failed else PASS, "failed: " + ", ".join(failed) if failed else
                    "no failures, %d warnings" % sum(c.status == doctor.WARN for c in checks), time.monotonic() - begin)
        if path:
            self.facts.append(("Engine", "%s at %s" % (doctor.dotted(found), path) if found else str(path)))
        if failed:
            raise StepFailed("doctor found problems: " + ", ".join(failed))
        self.engine = path

    def core_tests(self):
        if self.host == "darwin":
            self.run("core tests", ["sh", self.root / "Tests/run.sh"], judge_core_tests)
            return
        build = self.root / "out/tests"
        self.run("core configure", ["cmake", "-S", self.root / "Tests/Core", "-B", build])
        self.run("core build", ["cmake", "--build", build, "--config", "RelWithDebInfo", "-j", "4"])
        self.run("core tests", ["ctest", "--test-dir", build, "-C", "RelWithDebInfo", "-j", "4", "--output-on-failure"], judge_core_tests)

    def content_checks(self):
        # A development package may be tried before every data branch is merged; a release may not.
        strict = ["--strict"] if self.config == "Shipping" else []
        extra = ["--extra", self.unfinished] if self.unfinished else []
        self.run("data check", [sys.executable, self.root / "Tools/QA/validate_data.py"] + strict + extra, judge_validator)
        if extra:                                    # nobody may take such a package for a finished one
            self.gaps.append("data check: made together with the stand-ins in %s, which are not in the package" % self.unfinished)
        self.run("licence check", [sys.executable, self.root / "Tools/QA/validate_licenses.py"], judge_validator)

    def build_editor(self):
        self.run("editor build", [doctor.engine_tool(self.engine, "build", self.host), "HatanashiEditor", self.target, "Development",
                                  "-project=%s" % (self.root / "Hatanashi.uproject"), "-waitmutex"] + self.limit)

    def boot_map(self):
        asset = self.root / BOOT_MAP
        if asset.is_file() and not self.rebuild_map:
            self.record("boot map", PASS, "already present", 0.0)
            return
        log = self.run("boot map", [doctor.engine_tool(self.engine, "editor", self.host), self.root / "Hatanashi.uproject", "-run=pythonscript",
                                    "-script=%s" % (self.root / "Tools/Editor/create_boot_map.py"), "-unattended", "-nopause", "-nosplash",
                                    "-stdout", "-FullStdOutLogOutput"])
        if not asset.is_file():
            raise StepFailed("the editor exited normally but did not create %s, see %s" % (BOOT_MAP, log))

    def build_cook_run(self):
        if self.archive.exists():
            shutil.rmtree(str(self.archive))   # an older package must never be mistaken for this run's result
        command = [doctor.engine_tool(self.engine, "uat", self.host), "BuildCookRun", "-project=%s" % (self.root / "Hatanashi.uproject"),
                   "-platform=%s" % self.target, "-clientconfig=%s" % self.config, "-build", "-cook", "-stage", "-pak", "-iostore", "-prereqs",
                   "-package", "-archive", "-archivedirectory=%s" % self.archive, "-nop4", "-utf8output", "-unattended", "-WaitForUATMutex"]
        if self.target == "Mac":
            command.append("-specifiedarchitecture=arm64")
        command.append("-ubtargs=" + " ".join(self.limit + ["-WaitMutex"]))      # another project may be compiling
        # Read here and not earlier: the boot map step may just have added a file that goes into the package.
        self.tree, self.tree_read = tree_state(self.root), "when BuildCookRun started"
        if self.tree[0] is None:
            self.gaps.append("Git could not name the commit that was packaged")
        elif self.tree[1]:
            self.gaps.append("%d uncommitted files were present when BuildCookRun started, so the commit alone cannot reproduce this package" % len(self.tree[1]))
        self.run("package", command)
        if tree_state(self.root) != self.tree:
            self.gaps.append("files in the repository changed while BuildCookRun was running")

    def smoke(self):
        launcher, binary = find_game(self.archive, self.target)
        found = architectures(binary)
        self.facts.append(("Game binary", "%s, %s, SHA-256 %s" % (binary.relative_to(self.root).as_posix(), "+".join(found), sha256(binary))))
        wanted = HOSTS[self.host][1]
        if found != [wanted]:
            raise StepFailed("the packaged game is built for %s, expected %s" % ("+".join(found), wanted))

        begin = time.monotonic()
        texts, code, timed_out, out = self.launch(launcher, "smoke", ["-HataSmoke"], self.smoke_timeout)
        picture = read_picture(texts)
        if picture:
            self.picture = self.reports / (self.name + "-picture.png")
            write_png(self.picture, picture)
        reason = judge_smoke(texts, code, timed_out) or judge_picture(picture)
        self.record("smoke test", FAIL if reason else PASS, reason or "the packaged game reported HATA_SMOKE PASS and sent a picture that is not a single colour",
                    time.monotonic() - begin)
        if reason:
            raise StepFailed("smoke test: %s, see %s" % (reason, out))

    def play(self):
        launcher, _ = find_game(self.archive, self.target)
        failed = []
        for wanted in self.autoplay:
            script, _, pace = wanted.partition(":")
            launches, *seconds = AUTOPLAY[script]
            begin, reason, notes, pictures = time.monotonic(), None, [], {}
            for part in range(1, launches + 1):
                arguments = ["-HataAutoplay=" + script, "-HataAutoplayPart=%d" % part] + ([] if pace else ["-HataAutoplayFast", "-nullrhi"])
                texts, code, timed_out, out = self.launch(launcher, "autoplay-%s%s" % (script, "-%d" % part if launches > 1 else ""), arguments, seconds[bool(pace)])
                notes += autoplay_lines(texts, ["CHEAT", "NOTE", "FRAMES", "SUMMARY", "PASS", "FAIL"])
                pictures.update(read_autoplay_pictures(texts))
                reason = judge_autoplay(texts, code, timed_out)
                if reason:
                    failed.append("%s: %s, see %s" % (wanted, reason, out))
                    break
            folder = self.reports / (self.name + "-pictures") / script
            for name, picture in pictures.items():
                folder.mkdir(parents=True, exist_ok=True)
                (folder / (name + ".jpg")).write_bytes(picture)
            if pace and not pictures and not reason:
                self.gaps.append("autoplay %s: the game sent no pictures" % script)
            detail = reason or "%s, %d pictures" % ("in real time" if pace else "without a screen, faster than real time", len(pictures))
            self.record("autoplay " + script, FAIL if reason else PASS, detail, time.monotonic() - begin)
            self.played.append((script, notes, sorted((folder / (name + ".jpg")).relative_to(self.reports).as_posix() for name in pictures)))
        if failed:
            raise StepFailed("autoplay " + "; ".join(failed))

    def check_flow(self):
        """In the package and not only in the editor: a packaged game forgets how a name was spelled, reads cooked maps, and has let tasks of rooms vanish before."""
        launcher, _ = find_game(self.archive, self.target)
        begin = time.monotonic()
        texts, code, timed_out, out = self.launch(launcher, "flow-check", ["-HataFlowCheck", "-HataSaveSlot=check", "-nullrhi", "-nosound"], 5400)
        reason, said = judge_flow_check(texts, code, timed_out)
        self.record("flow check", FAIL if reason else PASS, reason or said, time.monotonic() - begin)
        if reason:
            raise StepFailed("flow check: %s, see %s" % (reason, out))

    def launch(self, launcher, name, arguments, seconds):
        """Starts the packaged game and waits for its end. Returns (texts, exit code, timed out, file with its output)."""
        out, log = self.logs / (name + "-stdout.log"), self.logs / (name + "-game.log")
        command = [str(launcher)] + arguments + ["-unattended", "-nosplash", "-windowed", "-ResX=1280", "-ResY=720", "-stdout", "-FullStdOutLogOutput"]
        if self.target == "Win64":
            # Not on the Mac: packaged Mac games are sandboxed and may not write outside their container.
            command.append("-abslog=%s" % log)
        print("== %s (log: %s)" % (name.replace("-", " "), out), flush=True)
        for attempt in (1, 2):
            timed_out = False
            with open(str(out), "wb") as handle:
                process = subprocess.Popen(command, stdout=handle, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                                           start_new_session=sys.platform != "win32")
                try:
                    process.wait(seconds)
                except subprocess.TimeoutExpired:
                    timed_out = True
                finally:
                    if process.poll() is None:
                        stop(process)
            # Unreal 5.8.4 for the Mac sometimes dies within its first second, before it writes a line: the game thread takes the
            # memory tracker down while the main thread is using it. Shipping builds have no such tracker.
            if attempt == 1 and not timed_out and process.returncode < 0 and self.config != "Shipping" and not out.stat().st_size:
                self.restarts.append("%s: the first start died with signal %d before its first line and was repeated" % (name, -process.returncode))
                print("   " + self.restarts[-1], flush=True)
                continue
            break
        texts = [p.read_text(encoding="utf-8", errors="replace") for p in (out, log) if p.is_file()]
        return texts, process.returncode, timed_out, out

    # Whole run --------------------------------------------------------------------------------------------------------

    def execute(self):
        self.logs.mkdir(parents=True, exist_ok=True)
        plan = [self.check_machine, self.core_tests, self.content_checks, self.build_editor, self.boot_map, self.build_cook_run, self.smoke]
        if self.reuse:
            plan = [self.smoke]
            self.gaps.append("an older package was tested, nothing was built or checked before it")
        if self.autoplay:
            plan.append(self.play)
        if self.flow_check:
            plan.append(self.check_flow)
        error = "stopped before the first step"
        try:
            for step in plan:
                error = "interrupted during " + step.__name__
                step()
            error = None
        except StepFailed as failure:
            error = str(failure)
        except (OSError, ValueError, KeyError) as failure:
            error = "%s: %s" % (type(failure).__name__, failure)
        finally:
            report = self.write_report(error)
        print("\n%s  report: %s" % (self.verdict(error), report))
        return 1 if error else 3 if self.gaps else 0

    def verdict(self, error):
        return "FAIL: " + error if error else "INCOMPLETE: " + "; ".join(self.gaps) if self.gaps else "PASS"

    def write_report(self, error):
        head, uncommitted = self.tree
        facts = [("Commit", "%s, %d uncommitted files (read %s)" % (head or "unknown", len(uncommitted), self.tree_read)),
                 ("Target", "%s %s, %s" % (self.target, HOSTS[self.host][1], self.config)), ("Machine", machine()),
                 ("Started (UTC)", self.started.strftime("%Y-%m-%d %H:%M:%S"))]
        if os.environ.get("DEVELOPER_DIR"):
            facts.append(("DEVELOPER_DIR", os.environ["DEVELOPER_DIR"]))
        if not any(name == "Engine" for name, _ in self.facts):
            facts.append(("Engine", "not found"))
        lines = ["# Hatanashi package report", "", "**Result: %s**" % self.verdict(error), ""]
        lines += ["- %s: %s" % fact for fact in facts + self.facts]
        lines += ["", "| Step | Result | Detail | Seconds |", "|---|---|---|---|"]
        lines += ["| %s | %s | %s | %.1f |" % (name, result, detail.replace("|", "/"), seconds) for name, result, detail, seconds in self.steps]
        if not any(name == "smoke test" for name, _, _, _ in self.steps):
            lines.append("| smoke test | NOT RUN | the packaged game was never judged | |")
        if not self.autoplay:
            lines.append("| autoplay | NOT RUN | not asked for, see --autoplay | |")
        lines += [""] * bool(self.restarts) + ["- Repeated start: " + restart for restart in self.restarts]
        for script, notes, pictures in self.played:
            lines += ["", "What the game said while it played `%s`:" % script, "", "```"] + notes + ["```", ""]
            lines += ["![%s](%s)" % (Path(picture).stem, picture) for picture in pictures]
        if not any(name == "flow check" for name, _, _, _ in self.steps):
            lines.insert(lines.index("| Step | Result | Detail | Seconds |"), "Flow check: NOT RUN. Only a Development package has it, see --flow-check.\n")
        if self.picture:
            lines += ["", "What the packaged game drew, reduced to at most 320 pixels in width:", "", "![picture](%s)" % self.picture.name]
        if uncommitted:
            lines += ["", "Uncommitted files %s:" % self.tree_read, "", "```"] + uncommitted + ["```"]
        lines += ["", "The smoke test covers start-up, one picture, data loading and one save round trip. " + (
            "A script that passed shows that the game can be finished by a program with quick reactions, not that it is fun or fair." if self.autoplay else
            "It says nothing about full levels, bosses or frame rate."), "", "```", self.doctor_text, "```", "", "Logs: %s" % self.logs.relative_to(self.root).as_posix(), ""]
        path = self.reports / (self.name + ".md")
        path.write_text("\n".join(lines), encoding="utf-8")
        return path


def sha256(path):
    digest = hashlib.sha256()
    with open(str(path), "rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--config", choices=["Development", "Shipping"], default="Development")
    parser.add_argument("--engine", help="engine folder; found automatically when left out")
    parser.add_argument("--smoke-timeout", type=int, default=300, help="seconds to wait for the packaged game (default 300)")
    parser.add_argument("--rebuild-boot-map", action="store_true", help="create L_Boot again even when it exists")
    parser.add_argument("--jobs", type=int, default=0, help="compile at most this many files at once (default: the engine decides)")
    parser.add_argument("--autoplay", nargs="+", default=[], metavar="SCRIPT", help="let the packaged game play itself: %s; add :real for real time" % ", ".join(AUTOPLAY))
    parser.add_argument("--flow-check", action="store_true", help="let the packaged game walk through every screen and every room with a task, about a quarter of an hour; Development only")
    parser.add_argument("--unfinished", metavar="DIR", help="stand-ins for a chapter that is still being made, in a folder laid out like Content/Data: the data check reads them too, and the report says so")
    parser.add_argument("--test-only", action="store_true", help="test the package that is already in Dist instead of building one")
    options = parser.parse_args()
    for wanted in options.autoplay:
        if wanted.partition(":")[0] not in AUTOPLAY or wanted.partition(":")[1:] not in (("", ""), (":", "real")):
            parser.error("unknown autoplay script: " + wanted)
    if options.flow_check and options.config == "Shipping":
        parser.error("a Shipping package has no flow check")
    if sys.platform not in HOSTS:
        parser.error("packaging needs macOS or Windows")
    return Packager(ROOT, HOSTS[sys.platform][0], options.config, options.engine, options.smoke_timeout, options.rebuild_boot_map, options.jobs,
                    options.autoplay, options.test_only, options.unfinished, options.flow_check).execute()


if __name__ == "__main__":
    sys.exit(main())
