"""Imports SourceUi/ into Content/Hata/Ui: every T_Ui*.png as a texture and every FF_* font as a font face.

  python3 Tools/Editor/import_ui.py
      checks the source files and prints the plan; needs no engine and changes nothing
  UnrealEditor-Cmd <full path>/Hatanashi.uproject -ExecutePythonScript=<full path>/Tools/Editor/import_ui.py -unattended -nullrhi -nosplash
      does the import; it can be repeated and replaces what is there. Only the line "HATA_IMPORT_UI PASS" in the log means success.
      It has to be the editor and not "-run=pythonscript": a font face flushes Slate's font cache when it is imported, and in a
      commandlet, which has no Slate, the engine stops at an assertion.

UHataScreens finds the assets by these names and points to them from its class defaults, so the cooker packs them.
"""
import struct
import sys
from pathlib import Path

try:
    import unreal
except ImportError:
    unreal = None

ROOT = Path(__file__).resolve().parents[2]
FOLDER = "/Game/Hata/Ui"
LARGE = 1 << 20           # from this many pixels on, a texture is block compressed; icons and thin strokes stay exact


def make_plan():
    textures, fonts, problems = [], [], []
    for source in sorted((ROOT / "SourceUi/textures").glob("T_Ui*.png")):
        head = source.read_bytes()[:26]
        if not head.startswith(b"\x89PNG"):
            problems.append(f"{source} is not a PNG; run 'git lfs pull'")
            continue
        width, height = struct.unpack(">II", head[16:24])
        textures.append({"source": source, "path": f"{FOLDER}/{source.stem}", "size": (width, height), "large": width * height >= LARGE})
    for source in sorted((ROOT / "SourceUi/fonts").glob("FF_*")):
        if source.read_bytes()[:4] not in (b"OTTO", b"\0\1\0\0"):
            problems.append(f"{source} is not a font; run 'git lfs pull'")
            continue
        fonts.append({"source": source, "path": f"{FOLDER}/{source.stem}"})
    if not textures or not fonts:
        problems.append("SourceUi has no textures or no fonts")
    return textures, fonts, problems


def run_task(item, factory=None):
    task = unreal.AssetImportTask()
    folder, name = item["path"].rsplit("/", 1)
    for key, value in (("filename", str(item["source"])), ("destination_path", folder), ("destination_name", name), ("automated", True),
                       ("replace_existing", True), ("save", False), ("factory", factory)):
        if value is not None:
            task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    asset = unreal.EditorAssetLibrary.load_asset(item["path"]) if unreal.EditorAssetLibrary.does_asset_exist(item["path"]) else None
    if asset is None:
        raise RuntimeError(f"{item['path']} does not exist after its import")
    return asset


def store(asset, path, wanted):
    for name, value in wanted.items():
        asset.set_editor_property(name, value)
    return [f"{path}: {name} was not stored" for name, value in wanted.items() if asset.get_editor_property(name) != value]


def do_import(textures, fonts):
    problems = []
    for item in textures:
        texture = run_task(item)
        kind = unreal.TextureCompressionSettings
        problems += store(texture, item["path"], {
            "compression_settings": kind.TC_BC7 if item["large"] else kind.TC_EDITOR_ICON,
            "srgb": True, "lod_group": unreal.TextureGroup.TEXTUREGROUP_UI, "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS, "never_stream": True})
        size = (texture.blueprint_get_size_x(), texture.blueprint_get_size_y())
        if size != item["size"]:
            problems.append(f"{item['path']} is {size[0]}x{size[1]} instead of {item['size'][0]}x{item['size'][1]}")
    for item in fonts:
        factory = unreal.FontFileImportFactory()
        factory.set_editor_property("batch_create_font_asset", unreal.BatchCreateFontAsset.NO)      # the screens build the font themselves
        face = run_task(item, factory)
        problems += store(face, item["path"], {"loading_policy": unreal.FontLoadingPolicy.INLINE, "hinting": unreal.FontHinting.AUTO_LIGHT})
    if not unreal.EditorAssetLibrary.save_directory(FOLDER, only_if_is_dirty=False, recursive=True):
        problems.append("could not save " + FOLDER)
    # A texture whose source file is gone would stay in the package for ever.
    wanted = {item["path"] for item in textures + fonts}
    for path in unreal.EditorAssetLibrary.list_assets(FOLDER, recursive=True):
        if path.split(".")[0] not in wanted:
            unreal.log(f"HATA_IMPORT_UI removes {path}, which has no source file")
            unreal.EditorAssetLibrary.delete_asset(path)
    return problems


def main():
    textures, fonts, problems = make_plan()
    for item in textures + fonts:
        print("  " + item["path"] + ("  %dx%d" % item["size"] if "size" in item else ""))
    print(f"{len(textures)} textures, {len(fonts)} fonts")
    if unreal and "-run=" in unreal.SystemLibrary.get_command_line().lower():
        problems.append("run this with -ExecutePythonScript=, see the head of the script")
    if unreal and not problems:
        problems = do_import(textures, fonts)
    if problems:
        text = "HATA_IMPORT_UI FAIL\n" + "\n".join(problems)
        if unreal:
            unreal.log_error(text)
            raise RuntimeError(text)
        print(text)
        return 1
    if unreal:
        unreal.log("HATA_IMPORT_UI PASS")
    return 0


if __name__ == "__main__":
    code = main()
    if not unreal:
        sys.exit(code)
