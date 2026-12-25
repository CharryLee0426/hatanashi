#!/usr/bin/env python3
"""Checks that this machine can build and package Hatanashi. It only reads; it never changes the machine.

  python3 Build/Scripts/doctor.py [--engine DIR]

Engine lookup order: --engine, $UE_ROOT, the Epic Games Launcher's install list, the default folder.
A second Xcode is honoured through DEVELOPER_DIR. Exit status: 1 when any check fails, otherwise 0.
"""
import argparse
import json
import os
import platform
import re
import shutil
import subprocess
import sys
from collections import namedtuple
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OK, WARN, FAIL = "OK", "WARN", "FAIL"
Check = namedtuple("Check", "status name detail fix", defaults=("",))

# Epic's published requirements for 5.8, read on 2026-12-21:
#   https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine
#   https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine
XCODE_MIN, XCODE_RECOMMENDED, XCODE_INCOMPATIBLE = (26, 0, 0), (26, 1, 1), (26, 4)
MACOS_MIN, MACOS_NEWEST_LISTED = (14, 5, 0), 15
VS_MIN = {17: (17, 14, 0), 18: (18, 0, 0)}
MSVC_MIN, MSVC_RECOMMENDED, MSVC_UNSUPPORTED = (14, 44, 35211), (14, 50, 35723), (14, 51)
WINSDK_MIN, WINSDK_RECOMMENDED = (10, 0, 22621), (10, 0, 26100)
# On macOS 27 with Xcode 27 every Mac game target failed to finalise its .app until this hotfix (Epic ticket UE-396802):
#   https://forums.unrealengine.com/t/2840411   https://forums.unrealengine.com/t/5-8-4-hotfix-released/2842775
FIRST_ENGINE_FOR_XCODE_27 = (5, 8, 4)
# Epic recommends 26.1.1; for macOS 27 an Epic engineer reported 26.6 working: https://forums.unrealengine.com/t/2746676
SECOND_XCODE = "install Xcode 26.1.1, or 26.6 on macOS 27, next to this one (Apple sign-in needed) and set DEVELOPER_DIR to its Contents/Developer"

# Our own thresholds, not Epic's: engine, derived data and packages together outgrow 60 GB quickly.
DISK_FAIL_GB, DISK_WARN_GB = 60, 150


def version(text):
    """'26.1' -> (26, 1, 0). Always at least three parts, so tuples compare as expected."""
    parts = [int(p) for p in re.findall(r"\d+", text or "")]
    return tuple(parts + [0] * (3 - len(parts)))


def dotted(v):
    return ".".join(str(p) for p in v)


def relaxed_json(text):
    """Epic's config JSON may contain // comments and trailing commas."""
    text = re.sub(r'("(?:\\.|[^"\\])*")|//[^\n]*', lambda m: m.group(1) or "", text.lstrip("\ufeff"))
    text = re.sub(r'("(?:\\.|[^"\\])*")|,(\s*[}\]])', lambda m: m.group(1) or m.group(2), text)
    return json.loads(text)


def run(*command, timeout=30):
    try:
        done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)
    except (OSError, subprocess.TimeoutExpired) as error:
        return 127, str(error)
    return done.returncode, done.stdout.decode("utf-8", "replace").strip()


# --- Engine -----------------------------------------------------------------------------------------------------------

def required_engine(root=ROOT):
    return json.loads((root / "Hatanashi.uproject").read_text(encoding="utf-8"))["EngineAssociation"]


def launcher_manifest():
    if sys.platform == "win32":
        return Path(os.environ.get("ProgramData", r"C:\ProgramData")) / "Epic/UnrealEngineLauncher/LauncherInstalled.dat"
    return Path.home() / "Library/Application Support/Epic/UnrealEngineLauncher/LauncherInstalled.dat"


def engine_candidates(explicit, association):
    """An engine that was named explicitly is the only candidate: silently using another one would mislead."""
    if explicit:
        return [Path(explicit)]
    if os.environ.get("UE_ROOT"):
        return [Path(os.environ["UE_ROOT"])]
    found = []
    try:
        for item in json.loads(launcher_manifest().read_text(encoding="utf-8-sig")).get("InstallationList", []):
            if item.get("AppName") == "UE_" + association:
                found.append(Path(item["InstallLocation"]))
    except (OSError, ValueError, KeyError):
        pass
    base = r"C:\Program Files\Epic Games" if sys.platform == "win32" else "/Users/Shared/Epic Games"
    return found + [Path(base) / ("UE_" + association)]


def read_engine_version(engine):
    data = json.loads((engine / "Engine/Build/Build.version").read_text(encoding="utf-8-sig"))
    return (data["MajorVersion"], data["MinorVersion"], data["PatchVersion"]), data.get("Changelist", 0)


def find_engine(explicit=None, root=ROOT):
    """Returns (path or None, version or None, checks)."""
    association = required_engine(root)
    candidates = engine_candidates(explicit, association)
    engine = next((c for c in candidates if (c / "Engine/Build/Build.version").is_file()), None)
    if engine is None:
        looked = ", ".join(str(c) for c in candidates)
        return None, None, [Check(FAIL, "Unreal Engine", "%s not found (looked in %s)" % (association, looked),
                                  "install %s from the Epic Games Launcher (needs your Epic sign-in), or pass --engine" % association)]
    try:
        found, changelist = read_engine_version(engine)
    except (OSError, ValueError, KeyError) as error:
        return None, None, [Check(FAIL, "Unreal Engine", "cannot read Build.version in %s: %s" % (engine, error))]
    detail = "%s (CL %s) at %s" % (dotted(found), changelist, engine)
    if dotted(found[:2]) != association:
        return engine, found, [Check(FAIL, "Unreal Engine", detail, "the project needs %s" % association)]
    checks = [Check(OK, "Unreal Engine", detail)]
    missing = [name for name in ("build", "uat") if not engine_tool(engine, name).is_file()]
    if missing or not (engine / "Engine/Source/Runtime/Core/Public/CoreMinimal.h").is_file():
        checks.append(Check(FAIL, "Engine components", "C++ sources or build scripts are missing",
                            "in the launcher, open the engine's options and add Engine Source"))
    return engine, found, checks


def engine_tool(engine, name, host=sys.platform):
    base = engine / "Engine"
    if host == "win32":
        return {"build": base / "Build/BatchFiles/Build.bat", "uat": base / "Build/BatchFiles/RunUAT.bat",
                "editor": base / "Binaries/Win64/UnrealEditor-Cmd.exe"}[name]
    if name == "editor":
        console = base / "Binaries/Mac/UnrealEditor-Cmd"
        return console if console.is_file() else base / "Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
    return {"build": base / "Build/BatchFiles/Mac/Build.sh", "uat": base / "Build/BatchFiles/RunUAT.sh"}[name]


def read_sdk(engine, relative):
    if engine is None:
        return None
    try:
        return relaxed_json((engine / relative).read_text(encoding="utf-8-sig"))
    except (OSError, ValueError):
        return None


# --- macOS ------------------------------------------------------------------------------------------------------------

def judge_xcode(xcode, macos, engine, sdk):
    """xcode, macos and engine are version tuples (engine may be None); sdk is Apple_SDK.json or None."""
    shown = dotted(xcode)
    if xcode < XCODE_MIN:
        return Check(FAIL, "Xcode", "%s is older than Epic's minimum %s" % (shown, dotted(XCODE_MIN)), SECOND_XCODE)
    if xcode[:2] == XCODE_INCOMPATIBLE:
        return Check(FAIL, "Xcode", "%s is listed by Epic as incompatible" % shown, SECOND_XCODE)
    if sdk and (xcode < version(sdk.get("MinVersion", "0")) or xcode > version(sdk.get("MaxVersion", "999"))):
        return Check(FAIL, "Xcode", "%s is outside the engine's own range %s to %s (Apple_SDK.json), so it will refuse Mac builds"
                     % (shown, sdk.get("MinVersion"), sdk.get("MaxVersion")), SECOND_XCODE)
    if xcode[0] >= 27 and macos[0] >= 27 and engine and engine < FIRST_ENGINE_FOR_XCODE_27:
        return Check(FAIL, "Xcode", "%s with engine %s cannot finalise the .app on macOS 27 (UE-396802)" % (shown, dotted(engine)),
                     "update the engine to %s or later, or %s" % (dotted(FIRST_ENGINE_FOR_XCODE_27), SECOND_XCODE))
    compared = "accepted by Apple_SDK.json" if sdk else "not compared with Apple_SDK.json, because no engine was found"
    if xcode == XCODE_RECOMMENDED and sdk:
        return Check(OK, "Xcode", "%s, Epic's recommended version, %s" % (shown, compared))
    if xcode[:2] < XCODE_INCOMPATIBLE and sdk:
        return Check(OK, "Xcode", "%s, %s (Epic recommends %s)" % (shown, compared, dotted(XCODE_RECOMMENDED)))
    if xcode[:2] < XCODE_INCOMPATIBLE:
        return Check(WARN, "Xcode", "%s, %s" % (shown, compared))
    fix = "if the build fails, " + SECOND_XCODE
    if xcode[0] >= 27:
        fix = "engine %s or later is needed on macOS 27; %s" % (dotted(FIRST_ENGINE_FOR_XCODE_27), fix)
    return Check(WARN, "Xcode", "%s is newer than anything Epic lists for 5.8, support unknown; %s" % (shown, compared), fix)


def judge_clang(clang, sdk):
    """Apple_SDK.json maps Apple clang versions to LLVM versions; a newer compiler falls back to the last entry."""
    table = [version(entry.split("-")[0]) for entry in (sdk or {}).get("AppleVersionToLLVMVersions", [])]
    if not table or clang[0] <= max(table)[0]:
        return None
    return Check(WARN, "Apple clang", "%s is newer than the last entry in Apple_SDK.json (%s)" % (dotted(clang), dotted(max(table))),
                 "expect new compiler warnings in engine headers")


def mac_checks(engine, engine_version):
    checks = []
    arm = run("sysctl", "-n", "hw.optional.arm64")[1] == "1"
    macos = version(platform.mac_ver()[0])
    status = FAIL if macos < MACOS_MIN or not arm else WARN if macos[0] > MACOS_NEWEST_LISTED else OK
    note = {FAIL: "needs Apple Silicon and macOS %s or later" % dotted(MACOS_MIN),
            WARN: "newer than the macOS %d that Epic recommends for 5.8" % MACOS_NEWEST_LISTED, OK: "supported"}[status]
    checks.append(Check(status, "macOS", "%s on %s, %s" % (dotted(macos), "Apple Silicon" if arm else "Intel", note)))

    code, output = run("xcodebuild", "-version")
    match = re.search(r"Xcode (\S+)\s+Build version (\S+)", output)
    if code or not match:
        checks.append(Check(FAIL, "Xcode", "xcodebuild does not run: %s" % (output.splitlines() or ["no output"])[0],
                            "install Xcode, or point DEVELOPER_DIR at it; the command line tools alone are not enough"))
        return checks
    sdk = read_sdk(engine, "Engine/Config/Apple/Apple_SDK.json")
    if engine and sdk is None:
        checks.append(Check(WARN, "Apple_SDK.json", "missing or unreadable in the engine, so its Xcode range is unknown"))
    checks.append(judge_xcode(version(match.group(1)), macos, engine_version, sdk))
    clang = re.search(r"Apple clang version (\S+)", run("xcrun", "clang", "--version")[1])
    clang_check = judge_clang(version(clang.group(1)), sdk) if clang else None
    if clang_check:
        checks.append(clang_check)
    if run("xcodebuild", "-license", "check")[0]:
        checks.append(Check(FAIL, "Xcode licence", "not accepted", "open Xcode once, or run: sudo xcodebuild -license accept"))
    if run("xcodebuild", "-checkFirstLaunchStatus")[0]:
        checks.append(Check(WARN, "Xcode setup", "first-launch components are not installed yet",
                            "open Xcode once, or run: sudo xcodebuild -runFirstLaunch (administrator rights)"))
    code, output = run("xcrun", "metal", "--version")
    checks.append(Check(FAIL, "Metal toolchain", "the metal compiler does not run", "xcodebuild -downloadComponent MetalToolchain")
                  if code else Check(OK, "Metal toolchain", output.splitlines()[0]))
    return checks


# --- Windows ----------------------------------------------------------------------------------------------------------

def judge_msvc(found, sdk):
    """found: toolset versions as Unreal counts them, e.g. (14, 44, 35211)."""
    minimum = max(MSVC_MIN, version((sdk or {}).get("MinimumVisualCppVersion", "0")))
    usable = [v for v in found if v >= minimum and v[:2] != MSVC_UNSUPPORTED]
    listed = ", ".join(dotted(v) for v in sorted(found)) or "none"
    fix = "in the Visual Studio Installer add an MSVC x64/x86 toolset from %s up to, but not including, 14.51" % dotted(minimum)
    if not usable:
        return Check(FAIL, "MSVC toolset", "no supported toolset (found %s)" % listed, fix)
    if len(usable) < len([v for v in found if v >= minimum]):
        return Check(WARN, "MSVC toolset", "found %s; 14.51 is not supported and must not be selected" % listed)
    return Check(OK, "MSVC toolset", "found %s (Epic recommends %s)" % (listed, dotted(MSVC_RECOMMENDED)))


def judge_windows_sdk(found):
    best = max(found, default=None)
    if best is None or best < WINSDK_MIN:
        return Check(FAIL, "Windows SDK", "found %s" % (dotted(best) if best else "none"),
                     "install Windows SDK %s or later" % dotted(WINSDK_RECOMMENDED))
    return Check(OK if best >= WINSDK_RECOMMENDED else WARN, "Windows SDK", "%s (Epic recommends %s or later)" % (dotted(best), dotted(WINSDK_RECOMMENDED)))


def toolset_version(folder):
    """Unreal reads the version from cl.exe (19.44.x means toolset 14.44.x); the folder name can lag behind it."""
    compiler = folder / "bin/Hostx64/x64/cl.exe"
    if not compiler.is_file():
        return None
    script = "(Get-Item -LiteralPath '%s').VersionInfo.FileVersionRaw.ToString()" % str(compiler).replace("'", "''")
    code, output = run("powershell", "-NoProfile", "-NonInteractive", "-Command", script)
    found = version(output) if not code and re.match(r"19\.\d+\.\d+", output) else None
    return (14,) + found[1:3] if found else version(folder.name)[:3]


def windows_checks(engine, _engine_version):
    checks = [Check(OK if platform.machine() == "AMD64" else FAIL, "Windows", "%s %s" % (platform.version(), platform.machine()))]
    x86 = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"))
    code, output = run(str(x86 / "Microsoft Visual Studio/Installer/vswhere.exe"), "-all", "-products", "*", "-format", "json", "-utf8",
                       "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64")
    try:
        installs = json.loads(output) if not code else []
    except ValueError:
        installs = []
    good = [i for i in installs if version(i["installationVersion"]) >= VS_MIN.get(version(i["installationVersion"])[0], (999, 0, 0))]
    names = ", ".join("%s %s" % (i.get("displayName", "Visual Studio"), i["installationVersion"]) for i in installs) or "none"
    checks.append(Check(OK, "Visual Studio", names) if good else
                  Check(FAIL, "Visual Studio", "need 2022 17.14 or 2026 with Desktop development with C++ (found %s)" % names,
                        "install Visual Studio with the C++ desktop and game workloads"))
    toolsets = [toolset_version(f) for i in good for f in (Path(i["installationPath"]) / "VC/Tools/MSVC").glob("14.*")]
    checks.append(judge_msvc([v for v in toolsets if v], read_sdk(engine, "Engine/Config/Windows/Windows_SDK.json")))
    headers = (x86 / "Windows Kits/10/Include").glob("10.0.*/um/Windows.h")
    checks.append(judge_windows_sdk([version(h.parent.parent.name) for h in headers]))
    return checks


# --- Common -----------------------------------------------------------------------------------------------------------

def common_checks(root=ROOT):
    checks = [Check(OK if sys.version_info >= (3, 9) else FAIL, "Python", platform.python_version())]
    free = shutil.disk_usage(str(root)).free / 1e9
    status = FAIL if free < DISK_FAIL_GB else WARN if free < DISK_WARN_GB else OK
    checks.append(Check(status, "Disk space", "%.0f GB free (our thresholds: %d GB to build, %d GB to be comfortable)" % (free, DISK_FAIL_GB, DISK_WARN_GB)))
    code, output = run("git", "lfs", "version")
    if code:
        checks.append(Check(FAIL, "Git LFS", "not installed", "install Git LFS, then run: git lfs install --local && git lfs pull"))
    elif run("git", "-C", str(root), "config", "filter.lfs.process")[0]:
        checks.append(Check(FAIL, "Git LFS", "installed, but its filters are not configured", "git lfs install --local && git lfs pull"))
    else:
        # "-" marks a file that is still a pointer in the working tree; the cooker would fail on it.
        pointers = [line for line in run("git", "-C", str(root), "lfs", "ls-files")[1].splitlines() if re.match(r"[0-9a-f]+ - ", line)]
        checks.append(Check(FAIL, "Git LFS", "%d files are still pointers" % len(pointers), "git lfs pull") if pointers else
                      Check(OK, "Git LFS", output.split(" ")[0]))
    code, output = run("cmake", "--version")
    checks.append(Check(FAIL, "CMake", "not found", "install CMake 3.24 or later") if code else
                  Check(OK if version(output.splitlines()[0]) >= (3, 24, 0) else FAIL, "CMake", output.splitlines()[0]))
    if sys.platform != "win32" and shutil.which("ninja") is None:
        checks.append(Check(FAIL, "Ninja", "not found; Tests/run.sh needs it", "install Ninja"))
    if re.search(r"[^\x21-\x7e]", str(root)):
        checks.append(Check(WARN, "Project path", "%s contains spaces or non-ASCII characters" % root, "move the repository; Unreal's tools handle such paths badly"))
    return checks


def examine(engine=None):
    """Returns (engine path or None, engine version or None, all checks)."""
    path, found, checks = find_engine(engine)
    if sys.platform == "darwin":
        checks += mac_checks(path, found)
    elif sys.platform == "win32":
        checks += windows_checks(path, found)
    else:
        checks.append(Check(FAIL, "Host", "%s cannot package the Mac or Windows build" % platform.system()))
    return path, found, checks + common_checks()


def render(checks):
    lines = []
    for check in checks:
        lines.append("%-4s  %-18s %s" % (check.status, check.name, check.detail))
        if check.fix and check.status != OK:
            lines.append("%-4s  %-18s -> %s" % ("", "", check.fix))
    counts = {s: sum(c.status == s for c in checks) for s in (OK, WARN, FAIL)}
    lines.append("doctor: %d OK, %d WARN, %d FAIL" % (counts[OK], counts[WARN], counts[FAIL]))
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--engine", help="engine folder, e.g. /Users/Shared/Epic Games/UE_5.8")
    checks = examine(parser.parse_args().engine)[2]
    print(render(checks))
    return 1 if any(c.status == FAIL for c in checks) else 0


if __name__ == "__main__":
    sys.exit(main())
