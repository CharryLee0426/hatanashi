#!/usr/bin/env python3
"""Checks that no file in Git names a folder of somebody's own computer, such as the source path that the editor writes into assets.

  python3 Tools/QA/validate_private.py [--root DIR]

It reads the working tree. Files that are only a Git LFS pointer there cannot be judged and are counted.
Tools/Editor/forget_paths.py takes such paths out of assets. Exit status: 0 passed, 1 found something, 3 checked only a part.
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
# /Users/Shared is the same on every Mac, and Epic installs the engine there. The second form is UTF-16, which the engine uses for some texts.
PLACES = [re.compile(rb"/(?:Users|home)/(?!Shared/)[\w.\-]+/"), re.compile(rb"[A-Za-z]:[\\/]{1,2}Users[\\/]{1,2}(?!Public)[\w.\-]+[\\/]"),
          re.compile(rb"/\0U\0s\0e\0r\0s\0/\0(?!S\0h\0a\0r\0e\0d\0)(?:[\w.\-]\0)+/\0")]

# The path in this picture's metadata came with the CC0 download, and the asset holds a copy of the picture.
KNOWN = {"SourceArt/textures/T_Hemp_D.jpg", "Content/Hata/Textures/T_Hemp_D.uasset"}


def find(content):
    """The first private path in the content, or None."""
    for pattern in PLACES:
        found = pattern.search(content)
        if found:
            return found.group(0).replace(b"\0", b"").decode("ascii", "replace")
    return None


def validate(root):
    """Returns ([(file, path found)], files checked, files that are only pointers)."""
    names = subprocess.run(["git", "-C", str(root), "ls-files", "-z"], stdout=subprocess.PIPE, check=True).stdout.decode("utf-8").split("\0")
    found, checked, pointers = [], 0, 0
    for name in filter(None, names):
        file = Path(root) / name
        if not file.is_file() or file.is_symlink():
            continue
        content = file.read_bytes()
        if content.startswith(b"version https://git-lfs."):
            pointers += 1
            continue
        checked += 1
        place = find(content)
        if place and name not in KNOWN:
            found.append((name, place))
    return found, checked, pointers


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=ROOT)
    found, checked, pointers = validate(parser.parse_args().root)
    for name, place in found:
        print("ERROR  %s: names %s" % (name, place))
    print("private paths: %s, %d files checked, %d with a path, %d only pointers" % ("FAIL" if found else "PASS" if not pointers else "PART", checked, len(found), pointers))
    return 1 if found else 3 if pointers else 0


if __name__ == "__main__":
    sys.exit(main())
