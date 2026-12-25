#!/usr/bin/env python3
"""Download the pinned CC0 textures and HDRIs listed in cc0_manifest.json.

Only Poly Haven and ambientCG are allowed. Both publish everything under CC0 1.0:
  https://polyhaven.com/license   https://docs.ambientcg.com/license/

  fetch_cc0.py              download what is missing, verify every SHA-256, update LICENSES/assets.csv
  fetch_cc0.py --check      verify the files already on disk, no network, nothing is written
  fetch_cc0.py --pin        maintainer only: record hashes for manifest entries that have none yet
  fetch_cc0.py --repin F    maintainer only: accept the present content of file F and replace its recorded hash

Some files are made here from downloads: ORM maps packed from ambientCG's separate maps, and maps resampled to a power
of two. Their results are pinned too ("derived" in the manifest). One that does not match is made again from the pinned
sources, and a recorded hash is never replaced without --repin.
"""
import argparse
import datetime
import json
import os
import shutil
import subprocess
import sys
import tempfile
import urllib.parse
import urllib.request
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from asset_csv import HashChanged, ROOT, sha256_file, upsert

MANIFEST = Path(__file__).with_name("cc0_manifest.json")
LICENCE = "CC0-1.0"
MAX_BYTES = 400 * 1024 * 1024
USER_AGENT = "art-asset-fetch/1.0"
# ambientcg.com redirects downloads to its own storage host.
ALLOWED_HOSTS = {"dl.polyhaven.org", "ambientcg.com", "acg-download.struffelproductions.com"}


class Store:
    """Where the files live. The test points it at a scratch folder."""

    def __init__(self, root=ROOT):
        self.root = root
        self.cache = root / "SourceArt" / "_cache"
        self.textures = root / "SourceArt" / "textures"
        self.hdri = root / "SourceArt" / "hdri"
        self.csv = root / "LICENSES" / "assets.csv"

    def path(self, entry, part):
        """Final place of a manifest part. Inputs that are not committed stay in the git-ignored cache."""
        if not part.get("commit", True):
            return self.cache / part["file"]
        return (self.hdri if entry["kind"] == "hdri" else self.textures) / part["file"]


class HostCheck(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        require_allowed(newurl)
        return super().redirect_request(req, fp, code, msg, headers, newurl)


def require_allowed(url):
    parts = urllib.parse.urlsplit(url)
    if parts.scheme != "https" or parts.hostname not in ALLOWED_HOSTS:
        raise ValueError(f"refusing to download from {url}")


def download(url, target):
    require_allowed(url)
    target.parent.mkdir(parents=True, exist_ok=True)
    partial = target.with_suffix(target.suffix + ".part")
    opener = urllib.request.build_opener(HostCheck)
    request = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with opener.open(request, timeout=60) as response, open(partial, "wb") as out:
        shutil.copyfileobj(response, out, 1 << 20)
    os.replace(partial, target)


def expect(path, pinned, label, pin):
    """Return the file's hash, or raise when it differs from the pinned one."""
    actual = sha256_file(path)
    if pinned == actual or (pinned is None and pin):
        return actual
    path.unlink()
    raise ValueError(f"{label}: SHA-256 {actual} does not match the pinned {pinned}; file removed")


def fetch(entry, pin, store):
    """Bring all downloaded parts of one asset into place. Returns (path, url, hash) of the committed ones."""
    parts = entry["parts"]
    places = [store.path(entry, p) for p in parts]
    if "archive" in entry:
        archive = store.cache / entry["archive"]
        if not all(p.exists() for p in places):
            if not archive.exists():
                download(entry["url"], archive)
            entry["sha256"] = expect(archive, entry.get("sha256"), entry["archive"], pin)
            with zipfile.ZipFile(archive) as bundle:
                for part, target in zip(parts, places):
                    # Read by exact name and write to our own path, so archive paths are never trusted.
                    with bundle.open(part["member"]) as src, open(target, "wb") as out:
                        shutil.copyfileobj(src, out, 1 << 20)
    rows = []
    for part, target in zip(parts, places):
        if not target.exists():
            download(part["url"], target)
        part["sha256"] = expect(target, part.get("sha256"), part["file"], pin)
        if part.get("commit", True):
            rows.append((target, part.get("url", entry.get("url")), part["sha256"]))
    return entry, rows


def find_blender():
    for candidate in (os.environ.get("BLENDER"), shutil.which("blender"),
                      "/Applications/Blender.app/Contents/MacOS/Blender",
                      r"C:\Program Files\Blender Foundation\Blender 5.3\blender.exe"):
        if candidate and Path(candidate).exists():
            return candidate
    return None


def derive(entries, pin, store):
    """Make missing or altered derived files from their pinned sources. Returns the rows of all derived files."""
    jobs, made = [], []
    for entry in entries:
        for item in entry.get("derived", []):
            target = store.textures / item["file"]
            if target.exists() and (item.get("sha256") == sha256_file(target) or (item.get("sha256") is None and pin)):
                continue
            if target.exists():
                print(f"{item['file']} does not match its recorded hash; making it again from the pinned sources")
            job = {k: str(store.cache / v) if k in ("roughness", "occlusion", "metalness", "source") else v for k, v in item.items() if k not in ("file", "sha256")}
            jobs.append(dict(job, out=str(target)))
            made.append((item, target))
    if jobs:
        blender = find_blender()
        if not blender:
            raise ValueError("Blender is needed to make derived textures; set BLENDER to its path")
        with tempfile.TemporaryDirectory() as folder:
            listing = Path(folder) / "jobs.json"
            listing.write_text(json.dumps(jobs))
            subprocess.run([blender, "-b", "--factory-startup", "--python-exit-code", "1", "--python", str(ROOT / "SourceArt" / "scripts" / "derive_textures.py"),
                            "--", str(listing)], check=True, stdout=subprocess.DEVNULL)
    problems = []
    for item, target in made:
        actual = sha256_file(target)
        if item.get("sha256") is None and pin:
            continue
        if actual != item.get("sha256"):
            problems.append(f"{item['file']}: made from the pinned sources, but its SHA-256 is {actual} and the manifest says {item.get('sha256')}. "
                            f"Another Blender version can cause this; look at the picture, then use --repin {item['file']}")
    if problems:
        raise ValueError("\n".join(problems))
    rows = []
    for entry in entries:
        for item in entry.get("derived", []):
            item["sha256"] = sha256_file(store.textures / item["file"])
            source = entry.get("url") or next(p["url"] for p in entry["parts"] if p["file"] == item["source"])
            rows.append((entry, store.textures / item["file"], f"{source}#{'packed-from-AO-Roughness-Metalness' if item['op'] == 'pack' else 'resized'}", item["sha256"]))
    return rows


def check(entries, store):
    problems = []
    for entry in entries:
        wanted = [(store.path(entry, p), p.get("sha256")) for p in entry["parts"] if p.get("commit", True)]
        wanted += [(store.textures / d["file"], d.get("sha256")) for d in entry.get("derived", [])]
        for path, pinned in wanted:
            if not path.exists():
                problems.append(f"missing {path.name}")
            elif pinned is None:
                problems.append(f"no pinned hash for {path.name}")
            elif sha256_file(path) != pinned:
                problems.append(f"changed {path.name}")
    return problems


def repin(entries, names, store):
    """Accept the present content of the named files."""
    found = {}
    for entry in entries:
        for part in [*entry["parts"], *entry.get("derived", [])]:
            if part["file"] in names:
                found[part["file"]] = (part, store.path(entry, part))
    unknown = set(names) - found.keys()
    if unknown:
        raise ValueError(f"not in the manifest: {', '.join(sorted(unknown))}")
    for name, (part, path) in found.items():
        print(f"{name}: {part.get('sha256')} -> {sha256_file(path)}")
        part["sha256"] = sha256_file(path)


def main(argv=None, store=None, manifest_path=MANIFEST):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--pin", action="store_true")
    parser.add_argument("--repin", nargs="+", metavar="FILE", default=[])
    args = parser.parse_args(argv)
    store = store or Store()
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    entries = manifest["assets"]

    if args.check:
        problems = check(entries, store)
        files = sum(len([p for p in e["parts"] if p.get("commit", True)]) + len(e.get("derived", [])) for e in entries)
        print("\n".join(problems) or f"OK: {files} files of {len(entries)} assets match the pinned hashes")
        return 1 if problems else 0

    for folder in (store.cache, store.textures, store.hdri):
        folder.mkdir(parents=True, exist_ok=True)
    today = datetime.date.today().isoformat()
    row = lambda entry, path, url, digest: dict(path=path.relative_to(store.root).as_posix(), source_url=url, author=entry["author"], licence=LICENCE, sha256=digest, date=today)
    rows, failures = [], []
    try:
        if args.repin:
            repin(entries, args.repin, store)
        with ThreadPoolExecutor(6) as pool:
            for future in [pool.submit(fetch, entry, args.pin, store) for entry in entries]:
                try:
                    entry, files = future.result()
                    rows += [row(entry, *file) for file in files]
                except Exception as error:  # report every bad asset in one run
                    failures.append(str(error))
        if failures:
            raise ValueError("\n".join(failures))
        rows += [row(*item) for item in derive(entries, args.pin, store)]
        accepted = {name for name in args.repin}
        upsert([r for r in rows if Path(r["path"]).name in accepted], replace=True, csv_path=store.csv)
        upsert(rows, csv_path=store.csv)
    except (ValueError, HashChanged) as error:
        print(error, file=sys.stderr)
        return 1
    if args.pin or args.repin:
        manifest_path.write_text(json.dumps(manifest, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    total = sum(f.stat().st_size for folder in (store.textures, store.hdri) for f in folder.iterdir())
    print(f"OK: {len(rows)} files, {total / 1e6:.1f} MB")
    if total > MAX_BYTES:
        print("over the 400 MB budget", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
