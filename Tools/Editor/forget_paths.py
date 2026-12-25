"""Takes the full path of the source file out of imported assets, because it names the folders of whoever imported them.

  UnrealEditor-Cmd <full path>/Hatanashi.uproject -ExecutePythonScript=<full path>/Tools/Editor/forget_paths.py -unattended -nullrhi -nosplash
      Only the line "HATA_FORGET PASS" in the log means success. Then run Tools/QA/record_generated.py, because the files have changed.

The path is kept from the project's folder on (SourceArt/textures/T_A.png), so that one can still see where an asset came from.
Tools/QA/validate_private.py finds what is left.
"""
import re
import sys
import traceback
from pathlib import Path

import unreal

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Tools/QA"))
from validate_private import KNOWN, PLACES
INSIDE = re.compile(r"/((?:SourceArt|SourceAudio|SourceUi|Content|Intermediate)/.*)$")


def short(path):
    found = INSIDE.search(path)
    return found.group(1) if found else path.replace("\\", "/").rsplit("/", 1)[-1]


def foreign(name):
    """The private paths in a file of the project, without those that came with a downloaded picture: an asset holds a copy of its picture, and that is not ours to change."""
    named = lambda file: {place for pattern in PLACES for place in pattern.findall((ROOT / file).read_bytes())}
    return named(name) - (set().union(*(named(other) for other in KNOWN if not other.endswith(".uasset") and Path(other).stem == Path(name).stem)) if name in KNOWN else set())


def main():
    assets = unreal.EditorAssetLibrary
    changed, left = 0, []
    for file in sorted((ROOT / "Content").rglob("*.uasset")):
        name = file.relative_to(ROOT).as_posix()
        if not foreign(name):
            continue
        place = "/Game/" + file.relative_to(ROOT / "Content").with_suffix("").as_posix()
        asset = unreal.load_asset(place)
        if isinstance(asset, unreal.FontFace):
            asset.set_editor_property("source_filename", short(asset.get_editor_property("source_filename")))
        else:
            # Interchange keeps the path in several places, one of them a packed copy of its import graph. A plain record of the
            # source takes its place. The editor shows that property read-only, so it is set by name.
            names = [short(name) for name in asset.get_editor_property("asset_import_data").extract_filenames()]
            data = unreal.new_object(unreal.AssetImportData, asset)
            unreal.SystemLibrary.get_default_object().call_method("SetObjectPropertyByName", (asset, "AssetImportData", data))
            for index, name in enumerate(names):
                data.scripted_add_filename(name, index, "")
            if asset.get_editor_property("asset_import_data") != data:
                raise RuntimeError("the import record of %s could not be replaced" % place)
        if isinstance(asset, unreal.SkeletalMesh):
            unreal.SystemLibrary.execute_console_command(None, "Hata.ForgetSources")         # what its levels remember, see Hatanashi.cpp
        if not assets.save_loaded_asset(asset, False):
            raise RuntimeError("could not save " + place)
        changed += 1
        if foreign(name):
            left.append(place)
    for place in left:
        unreal.log_error("HATA_FORGET still names a folder: " + place)
    unreal.log("HATA_FORGET %s %d assets changed, %d not clean" % ("FAIL" if left else "PASS", changed, len(left)))


try:
    main()
except Exception:
    unreal.log_error("HATA_FORGET FAIL " + traceback.format_exc())
