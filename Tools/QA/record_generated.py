#!/usr/bin/env python3
"""Writes one row per generated .uasset and .umap under Content/ into LICENSES/assets.csv.

  python3 Tools/QA/record_generated.py [--root DIR]

An imported asset inherits origin, author and licence from the source file of the same name, so a texture made from a CC0 scan stays
CC0. Whatever the project's own editor scripts create without a source file is "Original". Rows of files that no longer exist
are dropped; rows outside Content/ are never touched. Run it after an import or a map script, before committing.
"""
import argparse
import csv
import datetime
import hashlib
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FIELDS = ["path", "source_url", "author", "licence", "sha256", "date"]


def update(root, today):
    table = root / "LICENSES/assets.csv"
    with table.open(encoding="utf-8", newline="") as stream:
        rows = list(csv.DictReader(stream))
    kept = [row for row in rows if not row["path"].startswith("Content/")]
    before = {row["path"]: row for row in rows if row["path"].startswith("Content/")}
    sources = {}
    for row in kept:
        name = Path(row["path"]).stem
        if name in sources and (sources[name]["licence"], sources[name]["author"]) != (row["licence"], row["author"]):
            raise SystemExit("two sources named %s have different licences or authors: %s and %s" % (name, sources[name]["path"], row["path"]))
        sources[name] = row
    generated = []
    for path in sorted(p for p in (root / "Content").rglob("*") if p.suffix in (".uasset", ".umap")):
        name = path.relative_to(root).as_posix()
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        source = sources.get(path.stem)
        row = {
            "path": name,
            "source_url": (source["source_url"] or source["path"]) if source else "Tools/Editor",
            "author": source["author"] if source else "Hatanashi project",
            "licence": source["licence"] if source else "Original",
            "sha256": digest,
            "date": today,
        }
        old = before.get(name)
        if old and all(old[field] == row[field] for field in FIELDS if field != "date"):
            row = old
        generated.append(row)
    with table.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, FIELDS, lineterminator="\n")
        writer.writeheader()
        writer.writerows(kept + generated)
    return len(generated), len(set(before) - {row["path"] for row in generated})


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=ROOT)
    count, dropped = update(parser.parse_args().root.resolve(), datetime.date.today().isoformat())
    print("recorded %d generated assets, dropped %d old rows" % (count, dropped))
    return 0


if __name__ == "__main__":
    sys.exit(main())
