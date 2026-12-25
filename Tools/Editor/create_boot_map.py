"""Creates L_Boot, the smallest map that proves a packaged build starts: a floor, daylight and a player start.

Run by Build/Scripts/package.py, or by hand:
  UnrealEditor-Cmd Hatanashi.uproject -run=pythonscript -script=Tools/Editor/create_boot_map.py
"""
import unreal

MAP = "/Game/Hata/Maps/L_Boot"


def spawn(actor_class, location, rotation=None):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actor = actors.spawn_actor_from_class(actor_class, unreal.Vector(*location), rotation or unreal.Rotator())
    if actor is None:
        raise RuntimeError("could not spawn " + str(actor_class))
    return actor


def main():
    # Rebuilding in place keeps the script repeatable without deleting a map that other assets may point to.
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    if world is None:
        raise RuntimeError("could not create a blank map")

    floor = spawn(unreal.StaticMeshActor, (0.0, 0.0, -50.0))
    floor.set_actor_label("BootFloor")
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    floor.set_actor_scale3d(unreal.Vector(40.0, 40.0, 1.0))

    sun = spawn(unreal.DirectionalLight, (0.0, 0.0, 500.0), unreal.Rotator(pitch=-35.0, yaw=40.0, roll=0.0))
    sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)

    spawn(unreal.SkyAtmosphere, (0.0, 0.0, 0.0))
    sky = spawn(unreal.SkyLight, (0.0, 0.0, 500.0))
    sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property("real_time_capture", True)
    spawn(unreal.ExponentialHeightFog, (0.0, 0.0, 0.0))
    spawn(unreal.PlayerStart, (0.0, 0.0, 120.0))

    if not unreal.EditorLoadingAndSavingUtils.save_map(world, MAP):
        raise RuntimeError("could not save " + MAP)
    unreal.log("HATA_BOOT_MAP SAVED " + MAP)


main()
