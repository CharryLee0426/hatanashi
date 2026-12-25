#!/usr/bin/env python3
"""Shows that a change leaves a finished chapter exactly as it was: the same seeds must give the same fights, doors, runs and saves, bit by bit.

  python3 Tools/QA/compare_replays.py <commit or folder> [--chapter 1] [--seeds 200] [--first 1]

Builds Tests/Core/replay_hashes.cpp (--chapter 2 to 4: replay_hashes_ch2.cpp and so on) twice, with the sources, the test support files, the data and the
rooms of the older state and with those of this folder, runs both over the same seeds and compares every hash. The program itself is always
the present one. Chapter 1 is compared with e1e888a, chapter 2 with 203d1f9, chapter 3 with c53bec25,
chapter 4 with 0e526c3a, or with whatever is later and known to be
good: before those the chapters were not finished. Chapter 4 was changed on purpose before 0e526c3a: Higaki, the gain inside the circle, the groups of three rooms. No replay looks at every number: a pause that nobody lives to see, or how long a blow freezes the picture, can
change and all the hashes stay equal. So for chapter 4 every value in the files of the enemies, the bosses and the weapons is compared as well: what the older
state has must still be there and be the same, what has been added is listed and is no difference. Nothing in the repository is touched. Exit status: 0 all equal, 1 a difference, 2 something could not be
built or run.
"""
import argparse
import concurrent.futures
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PARTS = ["Source/HataCore", "Tests/Core", "Content/Data"]
# Chapter 2 is fought in the rooms as they are built (Chapter2.h): their plans, the sizes of the kits and those of everything older.
ROOMS = ["SourceArt/asset_manifest.json", ":(glob)SourceArt/rooms/*.json", ":(glob)SourceArt/rooms/kits/*.json"]
# Chapters 3 and 4 have stand-ins of their own (Chapter3.h, Chapter4.h), for whatever Content/Data does not have yet.
PROGRAMS = {1: ("replay_hashes.cpp", PARTS), 2: ("replay_hashes_ch2.cpp", PARTS + ROOMS), 3: ("replay_hashes_ch3.cpp", PARTS + ROOMS + ["Tests/Data"]), 4: ("replay_hashes_ch4.cpp", PARTS + ROOMS + ["Tests/Data"])}
# Below Content/Data, for each chapter: the folders whose values are compared one by one.
VALUES = {4: ["bosses", "combat", "enemies"]}


def build(tree, out, name=PROGRAMS[1][0]):
    sources = sorted(p for p in (tree / "Source/HataCore/Private").glob("*.cpp") if p.name != "HataCoreModule.cpp")
    out.mkdir()
    flags = ["-std=c++20", "-O2", "-fno-exceptions", "-fno-rtti", "-I%s" % (tree / "Source/HataCore/Public"), "-I%s" % (tree / "Tests/Core"), '-DHATA_DATA_DIR="%s"' % (tree / "Content/Data"), '-DHATA_TEST_DATA_DIR="%s"' % (tree / "Tests/Data")]
    # Copied, so that its includes come from the tree that is being built and not from the folder in which it lies.
    program = out / name
    program.write_bytes((ROOT / "Tests/Core" / name).read_bytes())
    compiler = os.environ.get("CXX", "c++")

    def compile_one(source):
        target = out / (source.stem + ".o")
        subprocess.run([compiler, *flags, "-c", str(source), "-o", str(target)], check=True)
        return str(target)
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        objects = list(pool.map(compile_one, sources + [program]))
    subprocess.run([compiler, *objects, "-o", str(out / "replay_hashes")], check=True)
    return out / "replay_hashes"


def hashes(program, first, count, jobs=4):
    share = (count + jobs - 1) // jobs

    def part(job):
        start = first + job * share
        number = min(share, first + count - start)
        return subprocess.run([str(program), str(start), str(number)], check=True, capture_output=True, text=True).stdout if number > 0 else ""
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        lines = "".join(pool.map(part, range(jobs))).splitlines()
    return {line.split()[0]: dict(item.split("=") for item in line.split()[1:]) for line in lines}


def compare(before, after):
    """One text for every kind of hash that differs somewhere."""
    if before.keys() != after.keys():
        return ["the two programs ran different seeds"]
    found = []
    for kind in next(iter(before.values()), {}):
        seeds = [seed for seed in before if before[seed][kind] != after[seed].get(kind)]
        if seeds:
            found.append("%s: %d of %d seeds differ, the first is %s" % (kind, len(seeds), len(before), seeds[0]))
    return found


def changes(before, after, where):
    """(what is gone or different, what has been added), each a list of texts. In a list whose entries have an id, or a tag, it says what belongs together."""
    named = [key for key in ("id", "tag") if isinstance(before, list) and isinstance(after, list) and before and all(isinstance(one, dict) and key in one for one in before + after)]
    if isinstance(before, dict) and isinstance(after, dict):
        pairs = [("%s.%s" % (where, key), before, after, key) for key in [*before, *(key for key in after if key not in before)]]
    elif named:
        old, new = ({one[named[0]]: one for one in entries} for entries in (before, after))
        if len(old) != len(before) or len(new) != len(after):
            return ["%s has the same id twice" % where], []
        if [key for key in old if key in new] != [key for key in new if key in old]:
            return ["%s: the same ids in another order" % where], []
        pairs = [("%s.%s" % (where, key), old, new, key) for key in [*old, *(key for key in new if key not in old)]]
    elif isinstance(before, list) and isinstance(after, list) and len(before) == len(after):
        pairs = [("%s.%d" % (where, i), before, after, i) for i in range(len(before))]
    else:
        same = before == after and isinstance(before, bool) == isinstance(after, bool)
        return [] if same else ["%s: %s -> %s" % (where, *(json.dumps(one, ensure_ascii=False)[:60] for one in (before, after)))], []
    different, added = [], []
    for name, old, new, key in pairs:
        if isinstance(new, dict) and key not in new:
            different.append(name + " is gone")
        elif isinstance(old, dict) and key not in old:
            added.append(name)
        else:
            for found, more in zip((different, added), changes(old[key], new[key], name)):
                found.extend(more)
    return different, added


def compare_values(old, new, folders):
    """The same for every file of these folders of two copies of the project. A file that is new is an addition."""
    different, added = [], []
    for folder in folders:
        names = {tree: {path.name for path in (tree / "Content/Data" / folder).glob("*.json")} for tree in (old, new)}
        for name in sorted(names[old] | names[new]):
            where = "%s/%s" % (folder, name)
            if name not in names[new]:
                different.append(where + " is gone")
            elif name not in names[old]:
                added.append(where)
            else:
                read = [json.loads((tree / "Content/Data" / folder / name).read_text(encoding="utf-8")) for tree in (old, new)]
                for found, more in zip((different, added), changes(*read, where)):
                    found.extend(more)
    return different, added


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("before", help="a commit, or a folder with another copy of the project")
    parser.add_argument("--chapter", type=int, choices=sorted(PROGRAMS), default=1)
    parser.add_argument("--seeds", type=int, default=200)
    parser.add_argument("--first", type=int, default=1)
    options = parser.parse_args()
    name, parts = PROGRAMS[options.chapter]
    with tempfile.TemporaryDirectory(prefix="hata_replays_") as folder:
        work = Path(folder)
        old = Path(options.before).resolve()
        try:
            if not (old / PARTS[0]).is_dir():
                old = work / "before"
                old.mkdir()
                archive = subprocess.run(["git", "-C", str(ROOT), "archive", options.before, "--", *parts], check=True, capture_output=True).stdout
                subprocess.run(["tar", "-x", "-C", str(old)], input=archive, check=True)
            before = hashes(build(old, work / "build_before", name), options.first, options.seeds)
            after = hashes(build(ROOT, work / "build_after", name), options.first, options.seeds)
            values, added = compare_values(old, ROOT, VALUES.get(options.chapter, []))
        except (subprocess.CalledProcessError, OSError, ValueError) as error:
            print("replays: could not compare: %s" % error)
            print("\n".join(str(getattr(error, "stdout", "") or "").splitlines()[-10:]))
            return 2
    found = compare(before, after) + values
    if added:
        print("added since then, which is no difference: " + ", ".join(added))
    for text in found:
        print("DIFFERENT  " + text)
    kinds = next(iter(after.values()), {})
    print("replays of chapter %d: %s, %d seeds, each with %s%s" % (options.chapter, "FAIL" if found or not after else "PASS", len(after), ", ".join(kinds), "; and the values of " + ", ".join(VALUES[options.chapter]) if options.chapter in VALUES else ""))
    return 1 if found or not after else 0


if __name__ == "__main__":
    sys.exit(main())
