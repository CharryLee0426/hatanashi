"""Turns SourceArt/anim into animation sequences under /Game/Hata/Anim, on the skeleton of SK_Sakichi_A.

  python3 Tools/Editor/import_anim.py
      checks the baked clips and that every move id in Content/Data has one, or borrows one in Content/Data/bodies;
      needs no engine and changes nothing
  UnrealEditor-Cmd <full path>/Hatanashi.uproject -run=pythonscript -script=<full path>/Tools/Editor/import_anim.py -unattended -nullrhi
      does the import; it can be repeated, replaces what is there and removes clips that no longer exist.
      Only the line "HATA_ANIM_IMPORT PASS" means success. Import the character first (import_assets.py).

The clips are made by SourceArt/scripts/anim_build.py. Its rotations are already in the skeleton's local axes; the import
first compares the rest pose it was made for with that of the character in the engine and stops when they differ. (Not with that of
SK_Sakichi_A_Skeleton: it keeps the pose of the first import for ever, and nothing in the game reads it.)
"""
import array
import json
import struct
import sys
import zlib
from pathlib import Path

try:
    import unreal
except ImportError:
    unreal = None
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "QA"))
import validate_data  # noqa: E402

MESH = "/Game/Hata/Characters/SK_Sakichi_A"
SKELETON, FOLDER = MESH + "_Skeleton", "/Game/Hata/Anim"
REST_CM, REST_TURN = 0.05, 1e-3         # tolerated difference between the baked rest pose and the engine's
CHECK_CM, CHECK_TURN = 0.02, 1e-3       # the same for a frame read back after the import


def move_ids(folder):
    """Every move of every fighter in the game's data, with its timing."""
    found = {}

    def visit(node):
        if isinstance(node, dict):
            if str(node.get("id", "")).startswith("move_") and "startup" in node:
                found[node["id"]] = node
            for value in node.values():
                visit(value)
        elif isinstance(node, list):
            for value in node:
                visit(value)
    for path in sorted(Path(folder).rglob("*.json")):
        visit(json.loads(path.read_text(encoding="utf-8")))
    return found


def borrowed(folder):
    """The moves for which a row in Content/Data/bodies names a clip that stands in, as in anim_build.py."""
    rows = [body for path in sorted(Path(folder).glob("*.json")) for body in json.loads(path.read_text(encoding="utf-8")).get("bodies", [])]
    return {move: clip for body in rows for move, clip in body.get("clips", {}).items()}


def plan(root):
    """Returns (clips.json, {style: raw bytes}, problems)."""
    root, problems, packs = Path(root), [], {}
    try:
        data = json.loads((root / "SourceArt" / "anim" / "clips.json").read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        return None, {}, ["SourceArt/anim/clips.json: %s" % error]
    size = len(data["bones"]) * 8 + 12
    for name, clip in sorted(data["clips"].items()):
        style = clip["style"]
        if style not in packs:
            try:
                packs[style] = zlib.decompress((root / "SourceArt" / "anim" / (style + ".clips")).read_bytes())
            except (OSError, zlib.error) as error:
                problems.append("SourceArt/anim/%s.clips: %s" % (style, error))
                packs[style] = b""
        if clip["offset"] + (clip["frames"] + 1) * size > len(packs[style]):
            problems.append("%s: its frames are missing from %s.clips; run anim_build.py again" % (name, style))
    moves = move_ids(root / "Content" / "Data")
    if not moves:
        problems.append("Content/Data: no moves found")
    made = {clip["move"]: (name, clip) for name, clip in data["clips"].items() if "move" in clip}
    stand_ins = borrowed(root / "Content" / "Data" / "bodies")
    for move, timing in sorted(moves.items()):
        if move not in made and stand_ins.get(move) in data["clips"]:
            continue
        if move not in made:
            problems.append("%s: no clip; add it to SourceArt/scripts/anim_moves.py and run anim_build.py" % move)
            continue
        name, clip = made[move]
        problems += ["%s: %s; run anim_build.py again" % (name, told) for told in validate_data.clip_against_move(clip, timing)]
    return data, packs, problems


def frames_of(data, packs, clip):
    """({bone: [(x, y, z, w)]}, [(x, y, z)] of the pelvis), in frame order."""
    bones, raw, at = data["bones"], packs[clip["style"]], clip["offset"]
    turns, hips = {bone: [] for bone in bones}, []
    for _ in range(clip["frames"] + 1):
        values = array.array("h", raw[at:at + len(bones) * 8])
        if sys.byteorder == "big":
            values.byteswap()
        at += len(bones) * 8
        for k, bone in enumerate(bones):
            q = values[k * 4:k * 4 + 4]
            length = sum(v * v for v in q) ** 0.5
            turns[bone].append(tuple(v / length for v in q))
        hips.append(struct.unpack("<3f", raw[at:at + 12]))
        at += 12
    return turns, hips


# --- Unreal half -------------------------------------------------------------------------------------------------------------

def apart(transform, place, turn):
    """(centimetres, quaternion distance) between an engine transform and plain numbers."""
    p, q = transform.translation, transform.rotation
    dot = abs(q.x * turn[0] + q.y * turn[1] + q.z * turn[2] + q.w * turn[3])
    return max(abs(p.x - place[0]), abs(p.y - place[1]), abs(p.z - place[2])), 1.0 - min(dot, 1.0)


def run(root):
    data, packs, problems = plan(root)
    if problems:
        return problems
    skeleton, mesh = unreal.load_asset(SKELETON), unreal.load_asset(MESH)
    if not skeleton or not mesh:
        return ["%s is missing; run import_assets.py first" % (MESH if skeleton else SKELETON)]
    poses, local = unreal.AnimPoseExtensions, unreal.AnimPoseSpaces.LOCAL
    character = unreal.SkeletalMeshComponent()
    character.set_skinned_asset_and_update(mesh)
    for bone, values in data["rest"].items():
        index = character.get_bone_index(bone)
        if index < 0:
            problems.append("the character has no bone %s" % bone)
            continue
        cm, turn = apart(character.get_ref_pose_transform(index), values[:3], values[3:])
        if cm > REST_CM or turn > REST_TURN:
            problems.append("rest pose of %s differs by %.3f cm and %.5f" % (bone, cm, turn))
    if problems:
        return problems + ["the clips were baked for another skeleton; run anim_build.py again"]

    tools, assets = unreal.AssetToolsHelpers.get_asset_tools(), unreal.EditorAssetLibrary
    wanted = {"A_" + name for name in data["clips"]}
    for path in assets.list_assets(FOLDER, recursive=False) if assets.does_directory_exist(FOLDER) else []:
        name = path.rsplit("/", 1)[-1].split(".")[0]
        if name not in wanted:
            assets.delete_asset(path.split(".")[0])
            print("removed", name)
    # New sequences take their sampling rate from the project settings, 30 a second. Clips are timed in the core's 60 ticks a
    # second. Only the running editor changes; nothing is written to Config/.
    unreal.get_default_object(unreal.AnimationSettings).set_editor_property("default_frame_rate", unreal.FrameRate(60, 1))
    one, options = unreal.Vector(1, 1, 1), unreal.AnimPoseEvaluationOptions()
    options.evaluation_type = unreal.AnimDataEvalType.SOURCE
    with unreal.ScopedSlowTask(len(wanted), "Animations"):
        for name, clip in sorted(data["clips"].items()):
            asset, path = "A_" + name, FOLDER + "/A_" + name
            sequence = unreal.load_asset(path) if assets.does_asset_exist(path) else None
            if not sequence:
                factory = unreal.AnimSequenceFactory()
                factory.set_editor_property("target_skeleton", skeleton)
                sequence = tools.create_asset(asset, FOLDER, unreal.AnimSequence, factory)
            if not sequence:
                problems.append(asset + ": could not be created")
                continue
            turns, hips = frames_of(data, packs, clip)
            count = clip["frames"] + 1
            control = sequence.get_editor_property("controller")
            control.open_bracket("Hatanashi import", False)
            control.remove_all_bone_tracks(False)
            control.set_number_of_frames(unreal.FrameNumber(60), False)       # a length that fits both rates, else it warns
            control.set_frame_rate(unreal.FrameRate(clip["fps"], 1), False)
            control.set_number_of_frames(unreal.FrameNumber(clip["frames"]), False)
            for bone in data["bones"]:
                place = [unreal.Vector(*p) for p in hips] if bone == "pelvis" else [unreal.Vector(*data["rest"][bone][:3])] * count
                control.add_bone_curve(bone, False)
                if not control.set_bone_track_keys(bone, place, [unreal.Quat(*q) for q in turns[bone]], [one] * count, False):
                    problems.append("%s: the keys of %s were refused" % (asset, bone))
            control.close_bracket(False)
            sequence.set_editor_property("enable_root_motion", False)
            sequence.modify(True)
            for frame in (0, clip["frames"] // 2, clip["frames"]):
                pose = poses.get_anim_pose_at_frame(sequence, frame, options)
                for bone in ("pelvis", "hand_r", "foot_l"):
                    where = hips[frame] if bone == "pelvis" else data["rest"][bone][:3]
                    cm, turn = apart(poses.get_bone_pose(pose, bone, local), where, turns[bone][frame])
                    if cm > CHECK_CM or turn > CHECK_TURN:
                        problems.append("%s: %s at frame %d reads back %.3f cm and %.5f off" % (asset, bone, frame, cm, turn))
            if not assets.save_loaded_asset(sequence, False):
                problems.append(asset + ": could not be saved")
    print("%d sequences in %s" % (len(wanted), FOLDER))
    return problems


def main():
    root = Path(__file__).resolve().parents[2]
    if unreal:
        problems = run(root)
        for line in problems[:60]:
            unreal.log_error("HATA_ANIM_IMPORT " + line)
        unreal.log("HATA_ANIM_IMPORT " + ("FAIL, %d problems" % len(problems) if problems else "PASS"))
        return
    data, _, problems = plan(root)
    for line in problems:
        print("PROBLEM", line)
    if data:
        print("%d clips, %d of them for moves in Content/Data" % (len(data["clips"]), sum("move" in c for c in data["clips"].values())))
    print("HATA_ANIM_PLAN %s" % ("FAIL" if problems else "PASS"))
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
