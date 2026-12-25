"""Rows for LICENSES/assets.csv: every binary file under SourceArt/rooms/ with its origin.

  python3 SourceArt/rooms/scripts/licence_rows.py [table]     prints the rows, or brings those of this folder in the table up to date
"""
import csv
import datetime
import hashlib
import io
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
ROOMS = ROOT / "SourceArt" / "rooms"
DOWNLOAD = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/{0}/{0}_{1}_2k.jpg"
MAPS = {"D": "diff", "N": "nor_dx", "ORM": "arm"}
OWN_TEXTURES = ("Town", "Keep", "Castle", "Red")          # kits whose script paints its textures itself
FIELDS = ["path", "source_url", "author", "licence", "sha256", "date"]


def rows():
    scans = {}
    for pins in [ROOMS / "cc0.json"] + sorted((ROOMS / "kits").glob("*/cc0.json")):
        scans.update(json.loads(pins.read_text(encoding="utf-8"))["textures"])
    for path in sorted(p for p in ROOMS.rglob("*") if p.suffix in (".fbx", ".jpg", ".png", ".clips")):
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        surface, _, part = path.stem[2:].partition("_")
        scan = scans.get(surface)
        if scan and scan["sha256"][part] != digest:
            raise SystemExit("%s is not the file named in its cc0.json" % path)
        maker = {".fbx": "build_room_kit.py", ".clips": "room_clips.py"}.get(path.suffix, "make_room_textures.py")
        if path.suffix not in (".fbx", ".clips") and surface.startswith(OWN_TEXTURES):
            maker = "room_kit_%s.py" % next(kit for kit in OWN_TEXTURES if surface.startswith(kit)).lower()
        origin = ("SourceArt/rooms/scripts/" + maker, "Hatanashi project", "Original")
        if scan:
            origin = (DOWNLOAD.format(scan["asset"], MAPS[part]) + ("#resized" if "made" in scan else ""), scan["author"], "CC0-1.0")
        yield dict(zip(FIELDS, (path.relative_to(ROOT).as_posix(), *origin, digest, datetime.date.today().isoformat())))


def main():
    table = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    kept = []
    if table:
        with table.open(encoding="utf-8", newline="") as stream:
            kept = list(csv.DictReader(stream))
    dates = {(row["path"], row["sha256"]): row["date"] for row in kept}
    fresh = [dict(row, date=dates.get((row["path"], row["sha256"]), row["date"])) for row in rows()]
    # Where they stand now, or in front of the generated Content/ rows, which record_generated.py keeps at the end.
    place = next((i for i, row in enumerate(kept) if row["path"].startswith(("SourceArt/rooms/", "Content/"))), len(kept))
    kept = [row for row in kept if not row["path"].startswith("SourceArt/rooms/")]
    out = io.StringIO()
    writer = csv.DictWriter(out, FIELDS, lineterminator="\n")
    writer.writeheader()
    writer.writerows(kept[:place] + fresh + kept[place:])
    if table:
        table.write_text(out.getvalue(), encoding="utf-8")
    else:
        sys.stdout.write(out.getvalue())


main()
