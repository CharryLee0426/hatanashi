"""The copies of the materials on Sakichi's rolled banner that let the camera see through it (UHataFighterVisual::LetThrough). They are made as those of the
things in the rooms are, by build_rooms.py, which also keeps them up to date from then on; this script makes them where there were none. No map is touched.

  UnrealEditor-Cmd <full path>/Hatanashi.uproject -run=pythonscript -script=<full path>/Tools/Editor/banner_sieve.py -unattended -nullrhi

It says HATA_SIEVE PASS. After it: Tools/Editor/forget_paths.py."""
import sys
from pathlib import Path

import unreal

sys.path[:0] = [str(Path(__file__).resolve().parent)]
import build_rooms  # noqa: E402

MESH = "/Game/Hata/Props/SM_BannerRolled_A"


def main():
    materials = build_rooms.Materials(build_rooms.room_plan.read_shared())
    materials.surfaces()
    names = [str(one.material_interface.get_name()) for one in unreal.load_asset(MESH).static_materials]
    for name in names:
        copy = materials.named(name, None, True)
        if not unreal.EditorAssetLibrary.save_loaded_asset(copy, only_if_is_dirty=True):
            raise RuntimeError("could not save " + copy.get_name())
    unreal.log("HATA_SIEVE PASS " + ", ".join(names))


try:
    main()
except Exception as error:
    unreal.log_error("HATA_SIEVE FAIL %s" % error)
    raise
