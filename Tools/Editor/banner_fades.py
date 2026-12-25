"""Makes the copies of the great red banner's cloth that let the camera see through it: MI_Room_RedBanner_RedNames_Fade and _RedThread_Fade.

  UnrealEditor-Cmd <full path>/Hatanashi.uproject -run=pythonscript -script=<full path>/Tools/Editor/banner_fades.py -unattended -nullrhi
      Only the line "HATA_BANNER_FADES PASS" means success. Then Tools/Editor/forget_paths.py and Tools/QA/record_generated.py.

Tools/Editor/build_rooms.py makes such copies for what a room file puts into the fighting area. This banner is in no room file: the fight puts it up
(HataFxCloth.cpp, DressCloth). Once they exist, a build of the rooms keeps them up to date like all others. No map and no mesh is touched here.
"""
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_rooms  # noqa: E402

CLOTH = {"SM_RoomRedBanner_A": ("MI_RedNames", "MI_RedThread")}       # as ClothOfTheField in HataFxCloth.cpp


def main():
    materials = build_rooms.Materials(build_rooms.room_plan.read_shared())
    materials.surfaces()
    made = [materials.named(name, mesh, True) for mesh, names in CLOTH.items() for name in names]
    for look in made:
        if not unreal.EditorAssetLibrary.save_loaded_asset(look, only_if_is_dirty=False):
            raise RuntimeError("could not save " + look.get_path_name())
    unreal.log("HATA_BANNER_FADES PASS " + ", ".join(look.get_name() for look in made))


try:
    main()
except Exception as error:
    unreal.log_error("HATA_BANNER_FADES FAIL %s" % error)
    raise
