#!/usr/bin/env python3
"""Checks that every binary file in Git has a row in LICENSES/assets.csv with an allowed licence and the right SHA-256.

  python3 Tools/QA/validate_licenses.py [--root DIR]

Also checks that no binary file is stored directly in Git: under Source*/ none at all, elsewhere none whose suffix
.gitattributes sends to Git LFS. It reads the Git index, not the working tree, so it judges exactly what the repository ships.
Exit status: 0 passed, 1 errors, 3 there was no binary file to check.
"""
import argparse
import csv
import hashlib
import re
import subprocess
import sys
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[2]
CSV_PATH = "LICENSES/assets.csv"
FIELDS = ["path", "source_url", "author", "licence", "sha256", "date"]
# "Original" is work made for this project. Unreal sample content is absent on purpose: its licence does not allow
# publishing the source assets, so it must not enter the repository.
ALLOWED = {"Original", "CC0-1.0", "CC-BY-4.0", "OFL-1.1", "MIT", "Apache-2.0"}
BINARY_SUFFIXES = {
    ".uasset", ".umap", ".fbx", ".glb", ".blend", ".abc", ".usd", ".usdc", ".png", ".jpg", ".jpeg", ".exr", ".hdr", ".tga", ".tif", ".tiff", ".psd",
    ".wav", ".ogg", ".mp3", ".flac", ".ttf", ".otf", ".mp4", ".mov", ".zip",
}
POINTER = re.compile(rb"version https://git-lfs\.github\.com/spec/v1\n(?:.*\n)*?oid sha256:([0-9a-f]{64})\nsize \d+\n")


def git(root, *arguments, **options):
    return subprocess.run(["git", "-C", str(root)] + list(arguments), stdout=subprocess.PIPE, check=True, **options).stdout


def tracked_files(root):
    """Yields (path, blob content) for every regular file in the index."""
    entries = []
    for item in git(root, "ls-files", "-s", "-z").split(b"\0"):
        if item:
            info, path = item.split(b"\t", 1)
            mode, blob = info.split()[:2]
            if mode.startswith(b"100"):
                entries.append((path.decode("utf-8"), blob))
    reader = subprocess.Popen(["git", "-C", str(root), "cat-file", "--batch"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    try:
        for path, blob in entries:
            reader.stdin.write(blob + b"\n")
            reader.stdin.flush()
            size = int(reader.stdout.readline().split()[2])
            content = reader.stdout.read(size)
            reader.stdout.read(1)
            yield path, content
    finally:
        reader.stdin.close()
        reader.stdout.close()
        reader.wait()


def is_text(content):
    try:
        return "\0" not in content.decode("utf-8")
    except UnicodeDecodeError:
        return False


def read_rows(text, errors):
    reader = csv.DictReader(text.splitlines())
    missing = [f for f in FIELDS if f not in (reader.fieldnames or [])]
    if missing:
        errors.append("%s: missing columns: %s" % (CSV_PATH, ", ".join(missing)))
        return {}
    rows = {}
    for row in reader:
        path = row["path"]
        if path in rows:
            errors.append("%s: line %d: %s is listed twice" % (CSV_PATH, reader.line_num, path))
        rows[path] = row
    return rows


def check_row(path, row):
    licence = row["licence"]
    if licence not in ALLOWED:
        yield "%s: licence '%s' is not allowed (allowed: %s)" % (path, licence, ", ".join(sorted(ALLOWED)))
    elif licence != "Original":
        if not row["author"].strip():
            yield "%s: a %s asset needs its author" % (path, licence)
        if not re.match(r"https?://\S+$", row["source_url"].strip()):
            yield "%s: a %s asset needs its source_url" % (path, licence)


def validate(root):
    """Returns (errors, number of binary files)."""
    errors, hashes, listing = [], {}, None
    lfs_suffixes = set()
    for path, content in tracked_files(root):
        if path == CSV_PATH:
            listing = content.decode("utf-8-sig")
        if path == ".gitattributes":
            lfs_suffixes = set(re.findall(r"^\*(\.\w+)\s.*filter=lfs", content.decode("utf-8"), re.MULTILINE))
        pointer = POINTER.fullmatch(content)
        suffix = PurePosixPath(path).suffix.lower()
        if pointer or suffix in BINARY_SUFFIXES or not is_text(content):
            hashes[path] = (pointer.group(1).decode() if pointer else hashlib.sha256(content).hexdigest(), bool(pointer), suffix)
    for path, (_, in_lfs, suffix) in sorted(hashes.items()):
        if not in_lfs and suffix in lfs_suffixes:
            errors.append("%s: stored directly in Git instead of Git LFS" % path)
        elif not in_lfs and path.split("/")[0].startswith("Source"):
            errors.append("%s: stored directly in Git instead of Git LFS; .gitattributes has no rule for %s" % (path, suffix or "files without a suffix"))
    if listing is None:
        errors += ["%s: no row, because %s is not in Git" % (path, CSV_PATH) for path in sorted(hashes)]
        return errors, len(hashes)

    rows = read_rows(listing, errors)
    for path, (digest, _, _) in sorted(hashes.items()):
        row = rows.get(path)
        if row is None:
            errors.append("%s: no row in %s" % (path, CSV_PATH))
            continue
        errors += check_row(path, row)
        if row["sha256"].strip().lower() != digest:
            errors.append("%s: SHA-256 is %s, but the row says %s" % (path, digest, row["sha256"] or "nothing"))
    errors += ["%s: listed in %s but not a binary file in Git" % (path, CSV_PATH) for path in sorted(set(rows) - set(hashes))]
    return errors, len(hashes)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=ROOT)
    errors, count = validate(parser.parse_args().root)
    for text in errors:
        print("ERROR  " + text)
    print("licences: %s, %d binary files, %d errors" % ("FAIL" if errors else "PASS" if count else "NOTHING CHECKED", count, len(errors)))
    return 1 if errors else 0 if count else 3


if __name__ == "__main__":
    sys.exit(main())
