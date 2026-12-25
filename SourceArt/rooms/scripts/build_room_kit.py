"""Build the meshes that only the rooms use, with the tools of the art kit.

  Blender -b --factory-startup --python-exit-code 1 --python SourceArt/rooms/scripts/build_room_kit.py -- [name ...]

Writes SourceArt/rooms/fbx/ and for every kit SourceArt/rooms/kits/<kit>.json. Only one level of detail is written: every mesh here uses Nanite.

A kit is a file room_kit_<kit>.py beside this one with KIT = {mesh: (function, pivot)}; it is found by its name, so a new kit changes no
shared file. Materials of its own go into kits/<kit>.materials.json, written like "materials" in shared.json. If they borrow the texture
layout of an art material, the kit says so at its top: hata_mesh.LAYOUT.update({"RoomLimeKiln": "Stone"}).
"""
import importlib
import json
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "SourceArt" / "scripts"), str(Path(__file__).resolve().parent)]
import hata_mesh

# Room materials that borrow the texture layout of an art material.
hata_mesh.LAYOUT.update({"RoomBambooGreen": "Bamboo", "RoomLogFresh": "BarkZelkova", "RoomAsh": "MudWall", "RoomMudFresh": "MudWall", "RoomVine": "Rope", "RoomPersimmon": "Stone"})

KITS = {path.stem[len("room_kit_"):]: importlib.import_module(path.stem) for path in sorted(Path(__file__).resolve().parent.glob("room_kit_*.py"))}
FBX = ROOT / "SourceArt" / "rooms" / "fbx"
MANIFESTS = ROOT / "SourceArt" / "rooms" / "kits"


def uprights(hulls):
    """[x, y, radius] of every hull that is a post: what stops an arrow in a mesh that is open in the middle."""
    found = []
    for points in hulls:
        low, high = points.min(0), points.max(0)
        if low[2] < 0.35 and high[2] > 1.0 and max(high[:2] - low[:2]) < 0.8:
            found.append([round(float(v), 3) for v in (*((low + high) / 2)[:2], max(high[:2] - low[:2]) / 2)])
    return found


def main():
    wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    owner = {}
    for kit, module in KITS.items():
        for name in module.KIT:
            if name in owner:
                raise SystemExit("%s is in the kits %s and %s" % (name, owner[name], kit))
            owner[name] = kit
    FBX.mkdir(parents=True, exist_ok=True)
    MANIFESTS.mkdir(exist_ok=True)
    for kit, module in KITS.items():
        build(MANIFESTS / (kit + ".json"), module.KIT, wanted)


def build(file, kit, wanted):
    manifest = json.loads(file.read_text()) if file.exists() else {}
    for name, (function, pivot) in kit.items():
        if wanted and not any(w in name for w in wanted):
            continue
        start = time.time()
        made = []
        facts = hata_mesh.export_asset(name, lambda a: (function(a), made.append(a)), FBX, levels=1)
        manifest[name] = dict(pivot=pivot, posts=uprights(made[0].ucx), **facts)
        print("%s: tris %s size %s hulls %d %.1fs" % (name, facts["triangles"], facts["size_m"], facts["collision_hulls"], time.time() - start), flush=True)
    file.write_text(json.dumps({name: manifest[name] for name in sorted(manifest) if name in kit}, indent=1) + "\n")


main()
