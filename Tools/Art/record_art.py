#!/usr/bin/env python3
"""Write the rows of LICENSES/assets.csv for everything that our art scripts build.

Usage: python3 Tools/Art/record_art.py
Feature branches do not commit LICENSES/. After merging one, run this to record the files it brought. Rows of files that
did not change keep their date, rows of models and textures that no longer exist are dropped. Downloaded textures are recorded by fetch_cc0.py and are not touched here.
"""
import json

from asset_csv import ROOT, read_rows, record_built, write_rows

FBX, TEXTURES, REVIEW = ROOT / "SourceArt" / "fbx", ROOT / "SourceArt" / "textures", ROOT / "SourceArt" / "review"
# The body mesh, its targets and the skeleton layout come with MPFB, the skin and the lashes with the asset pack. Both are CC0.
BODY_URL = "https://extensions.blender.org/download/sha256:c075b3e9b94b8e5556a5f03f4653602d02ea306de08126e8f55ed6dee28a2dad/add-on-mpfb-v2.0.18.zip"
PACK_URL = "https://files.makehumancommunity.org/asset_packs/makehuman_system_assets/makehuman_system_assets_cc0.zip"
LICENCE_URL = "https://github.com/makehumancommunity/mpfb2/blob/master/LICENSE.md"        # says that the data in the add-on is CC0
MAKEHUMAN = "MakeHuman project (Data Collection AB, Joel Palmius, Jonas Hauquier); modified for Hatanashi"


def record_character(name):
    """The mesh and the skin contain MakeHuman CC0 data; hair and iris are drawn by our own script."""
    facts = json.loads((ROOT / "SourceArt" / "asset_manifest.json").read_text())[name]
    materials = json.loads((ROOT / "SourceArt" / "materials.json").read_text())["materials"]
    sheets = {texture for m in facts["materials"] for texture in materials[m]["textures"].values() if texture.endswith(("Hair_D", "Eye_D"))}
    sheets |= {f"T_{materials[m]['detail']}_{slot}" for m in facts["materials"] if "detail" in materials[m] for slot in ("N", "ORM")}
    skins = {texture for m in facts["materials"] if m.endswith(("Skin", "Head", "Lash")) for texture in materials[m]["textures"].values()}
    files = {f.stem: f for f in TEXTURES.iterdir()}
    record_built([FBX / f"{name}.fbx"], ";".join((BODY_URL, PACK_URL, LICENCE_URL)), MAKEHUMAN, "CC0-1.0")
    record_built([files[t] for t in sorted(skins) if t in files], ";".join((PACK_URL, LICENCE_URL)), MAKEHUMAN, "CC0-1.0")
    record_built([files[t] for t in sorted(sheets) if t in files], "SourceArt/scripts/character_head.py")


def main():
    manifest = json.loads((ROOT / "SourceArt" / "asset_manifest.json").read_text())
    kit = [FBX / f"{name}.fbx" for name in manifest if name.startswith("SM_")]
    fitted = [f for f in kit if manifest[f.stem]["category"] == "Characters"]           # a mask that is made for one face comes with it
    record_built([f for f in kit if f.exists() and f not in fitted], "SourceArt/scripts/build_kit.py")
    record_built([f for f in fitted if f.exists()], "SourceArt/scripts/build_character.py")
    people = [name for name in manifest if name.startswith("SK_")]
    for name in people:
        record_character(name)
    record_built(sorted(REVIEW.glob("engine_*.jpg")), "Tools/Art/shoot_characters.py")
    record_built(sorted(REVIEW.glob("review_*.jpg")), "SourceArt/scripts/render_review.py")
    record_built(sorted((ROOT / "SourceArt" / "anim").glob("*.clips")), "SourceArt/scripts/anim_build.py")
    record_built(sorted((ROOT / "SourceUi" / "textures").glob("*.png")), "SourceUi/scripts/build_art.py")
    # Files that our scripts no longer make.
    rows = read_rows()
    gone = [path for path in rows if path.startswith(("SourceArt/fbx/", "SourceArt/textures/")) and not (ROOT / path).exists()]
    write_rows({path: row for path, row in rows.items() if path not in gone})
    print(f"recorded {len(kit)} kit pieces and {len(people)} characters, dropped {len(gone)} rows of files that are gone")


if __name__ == "__main__":
    main()
