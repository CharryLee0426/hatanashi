#!/usr/bin/env python3
"""Fetch the MPFB Blender extension and the MakeHuman CC0 body parts used by SourceArt/scripts/build_character.py.

No account is needed. MPFB's code is GPL-3.0-or-later: it is used as a tool, stays in the git-ignored cache and is
never shipped or committed. Its base mesh, targets, rigs and the system asset pack are CC0, and the MakeHuman
project makes no claim on exported characters:
  https://github.com/makehumancommunity/mpfb2/blob/master/LICENSE.md
  https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html
"""
import os
import shutil
import subprocess
import sys
import urllib.parse
import urllib.request
import zipfile
from pathlib import Path

from asset_csv import ROOT, sha256_file
from fetch_cc0 import find_blender

CACHE = ROOT / "SourceArt" / "_cache" / "character"
PROFILE = ROOT / "SourceArt" / "_cache" / "blender_user"      # keeps the user's own Blender settings untouched
HOSTS = {"extensions.blender.org", "files.makehumancommunity.org"}
MPFB = ("https://extensions.blender.org/download/sha256:c075b3e9b94b8e5556a5f03f4653602d02ea306de08126e8f55ed6dee28a2dad/add-on-mpfb-v2.0.18.zip",
        "c075b3e9b94b8e5556a5f03f4653602d02ea306de08126e8f55ed6dee28a2dad", "mpfb.zip")
PARTS = ("https://files.makehumancommunity.org/asset_packs/makehuman_system_assets/makehuman_system_assets_cc0.zip",
         "b542127a8e25547c7c29c19f2d1d2adb9a664c80396ecd694095dbc8028a0107", "makehuman_system_assets_cc0.zip")
WANTED = ("skins/young_asian_male/", "skins/middleage_asian_male/", "skins/old_asian_male/", "skins/young_asian_female/", "skins/middleage_asian_female/", "eyes/high-poly/", "eyes/materials/", "eyebrows/eyebrow001/", "eyebrows/eyebrow006/",
          "eyelashes/eyelashes01/")


def fetch(url, digest, name):
    target = CACHE / name
    if target.exists() and sha256_file(target) == digest:
        return target
    if urllib.parse.urlsplit(url).hostname not in HOSTS:
        raise ValueError(url)
    CACHE.mkdir(parents=True, exist_ok=True)
    request = urllib.request.Request(url, headers={"User-Agent": "art-asset-fetch/1.0"})
    with urllib.request.urlopen(request, timeout=120) as response, open(target, "wb") as out:
        shutil.copyfileobj(response, out, 1 << 20)
    actual = sha256_file(target)
    if actual != digest:
        target.unlink()
        raise ValueError(f"{name}: SHA-256 {actual} does not match the pinned {digest}; file removed")
    return target


def main():
    addon = fetch(*MPFB)
    pack = fetch(*PARTS)
    base = (CACHE / "parts").resolve()
    with zipfile.ZipFile(pack) as bundle:
        for info in bundle.infolist():
            if info.is_dir() or not info.filename.startswith(WANTED):
                continue
            target = (base / info.filename).resolve()
            if base not in target.parents:
                raise ValueError(f"unsafe path in archive: {info.filename}")
            if not target.exists():
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(bundle.read(info))
    blender = find_blender()
    if not blender:
        print("Blender not found; set BLENDER", file=sys.stderr)
        return 1
    PROFILE.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, BLENDER_USER_RESOURCES=str(PROFILE))
    subprocess.run([blender, "--command", "extension", "install-file", "-r", "user_default", "--enable", str(addon)],
                   env=env, check=True, stdout=subprocess.DEVNULL)
    print("OK: MPFB installed in", PROFILE.relative_to(ROOT), "and", sum(1 for _ in base.rglob("*.*")), "CC0 part files unpacked")
    return 0


if __name__ == "__main__":
    sys.exit(main())
