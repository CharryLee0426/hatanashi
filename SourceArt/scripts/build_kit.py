"""Build every FBX of the art kit. Blender -b --factory-startup --python SourceArt/scripts/build_kit.py -- [name ...]"""
import json
import sys
import time
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hata_materials
import layouts
from hata_mesh import export_asset

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Tools" / "Art"))
from asset_csv import record_built

FBX = ROOT / "SourceArt" / "fbx"
MANIFEST = ROOT / "SourceArt" / "asset_manifest.json"


def kit():
    import assets_camp
    import assets_environment
    import assets_guns
    import assets_keep
    import assets_props
    import assets_red
    import assets_torch
    import assets_town
    return {**{name: ("Environment", *row) for name, row in assets_environment.KIT.items()},
            **{name: ("Props", *row) for table in (assets_props.KIT, assets_camp.KIT, assets_guns.KIT, assets_torch.KIT, assets_town.KIT, assets_red.KIT, assets_keep.KIT) for name, row in table.items()}}


def main():
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    manifest = json.loads(MANIFEST.read_text()) if MANIFEST.exists() else {}
    FBX.mkdir(parents=True, exist_ok=True)
    table = kit()
    built = []
    for name, (category, function, budget, pivot, *more) in table.items():
        if wanted and not any(w in name for w in wanted):
            continue
        start = time.time()
        facts = export_asset(name, function, FBX)
        manifest[name] = dict(category=category, content_path=f"/Game/Hata/{category}/{name}", triangle_budget=budget, pivot=pivot, **facts, **(more[0] if more else {}))
        built.append(FBX / f"{name}.fbx")
        print(f"{name}: tris {facts['triangles']} budget {budget} size {facts['size_m']} hulls {facts['collision_hulls']} {time.time() - start:.1f}s")
    # What build_character.py writes stays: the people, and what the game hangs on their heads.
    manifest = {k: manifest[k] for k in sorted(manifest) if k in table or manifest[k]["category"] == "Characters" or manifest[k]["pivot"].startswith("head bone")}
    MANIFEST.write_text(json.dumps(manifest, indent=1) + "\n")
    hata_materials.write_json(ROOT / "SourceArt" / "materials.json")
    layouts.write_json(ROOT / "SourceArt" / "layouts.json")
    record_built(built, "SourceArt/scripts/build_kit.py")


main()
