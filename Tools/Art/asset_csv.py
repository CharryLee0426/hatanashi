"""Shared access to LICENSES/assets.csv: one row for every binary file in the repository."""
import csv
import datetime
import hashlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CSV_PATH = ROOT / "LICENSES" / "assets.csv"
FIELDS = ["path", "source_url", "author", "licence", "sha256", "date"]
ORIGINAL_AUTHOR = "Hatanashi project"


class HashChanged(ValueError):
    """A file differs from the hash that was recorded for it."""


def sha256_file(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def read_rows(csv_path=None):
    csv_path = csv_path or CSV_PATH
    if not csv_path.exists():
        return {}
    with open(csv_path, newline="", encoding="utf-8") as handle:
        return {row["path"]: row for row in csv.DictReader(handle)}


def write_rows(table, csv_path=None):
    csv_path = csv_path or CSV_PATH
    csv_path.parent.mkdir(parents=True, exist_ok=True)
    with open(csv_path, "w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, FIELDS, lineterminator="\n")
        writer.writeheader()
        for path in sorted(table):
            writer.writerow({key: table[path].get(key, "") for key in FIELDS})


def upsert(rows, replace=False, csv_path=None):
    """Merge rows by path. The first recorded date is kept while the content is unchanged.

    A recorded hash is the evidence that a file was not altered. It changes only with replace=True, which is for the
    script that has just produced the file on purpose. Otherwise nothing is written and HashChanged is raised.
    """
    merged = read_rows(csv_path)
    changed = [r["path"] for r in rows if r["path"] in merged and merged[r["path"]]["sha256"] != r["sha256"]]
    if changed and not replace:
        raise HashChanged("the content differs from the hash in LICENSES/assets.csv: " + ", ".join(sorted(changed)))
    for row in rows:
        old = merged.get(row["path"])
        if old and old["sha256"] == row["sha256"]:
            row = dict(row, date=old["date"])
        merged[row["path"]] = row
    write_rows(merged, csv_path)


def record_built(files, source, author=ORIGINAL_AUTHOR, licence="Original"):
    """Rows for files that one of our own scripts has just written. `source` is that script, or the URLs of the
    third-party data in the file, joined with ';'."""
    today = datetime.date.today().isoformat()
    upsert([dict(path=Path(f).resolve().relative_to(ROOT).as_posix(), source_url=source, author=author, licence=licence, sha256=sha256_file(f), date=today)
            for f in files], replace=True)
