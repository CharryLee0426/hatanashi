"""How the people stand who only belong to the picture of a room: loops for AHataRoomPerson, made like the clips of the fighters.

  Blender -b --factory-startup --python-exit-code 1 --python SourceArt/rooms/scripts/room_clips.py

Writes SourceArt/rooms/anim/clips.json and rooms.clips, in the format of SourceArt/scripts/anim_build.py; build_rooms.py makes sequences of them. A room file names a loop
without the "room_" (see "people" in room_plan.py). What a gunner does comes from the clips of the fighters."""
import json
import math
import struct
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "SourceArt" / "scripts"))
import anim_bake  # noqa: E402
import anim_build  # noqa: E402
import anim_moves  # noqa: E402
from anim_hub import KNEEL, SLOUCH, SQUAT, STAND  # noqa: E402
from anim_keys import Clip, sphere as S  # noqa: E402
from anim_pose import shifted  # noqa: E402

BACK = dict(rh=S(-0.17, -0.035, -0.43), wd=(-150, -28), lh=S(-0.18, 0.045, -0.41), ld=(150, -28), er=-14, el=-14, ro=0.4, lo=0.4)       # the wrists tied behind the back
BOUND = dict(STAND, pel=(-0.01, -0.02, -0.035), pelr=(3, 4, 2.5), ch=(4, 13, -3), hd=(-6, 27, 4), **BACK)
TIRED = dict(BOUND, pel=(0.0, 0.025, -0.05), pelr=(-6, 5, -3), ch=(-9, 17, 4), hd=(12, 20, -5), fl=(0.06, 0.12, 20, 0, 0), fr=(-0.04, -0.09, -10, 0, 0))
DOWN = dict(KNEEL, pelr=(0, 8, 0), ch=(3, 21, 0), hd=(-4, 32, 5), **BACK)
# The men of chapter 4, before the fight and round the pot.
ASLEEP = dict(STAND, pel=(0.01, 0.025, -0.055), pelr=(-6, 2, 3), ch=(-8, 11, -4), hd=(10, 41, 12), fl=(0.05, 0.13, 20, 0, 0), fr=(-0.05, -0.12, -22, 0, 0))                                      # on his feet
BANK = dict(SLOUCH, pel=(-0.10, 0.0, -0.770), pelr=(6, -30, 0), ch=(4, -6, 3), hd=(-10, 30, 4), rh=S(0.31, -0.13, -0.19), wd=(35, 12), lh=S(0.36, 0.15, -0.26), ld=(-55, -10), ro=0.35)          # his back against the earth, a handful of it before him
BOWL = dict(KNEEL, pelr=(0, 9, 0), ch=(2, 24, 1), hd=(-3, 38, 2), rh=S(0.29, -0.065, -0.24), wd=(62, 6), lh=S(0.29, 0.065, -0.24), ld=(-62, 6), ro=0.35, lo=0.35)                                      # both hands round something warm
EATS = dict(KNEEL, pelr=(0, 7, 0), ch=(4, 13, 1), hd=(-6, 20, 2), rh=S(0.29, -0.06, -0.21), wd=(-75, 8), kd=(0.94, 0.34, 0.0), lh=S(0.29, 0.13, -0.05), ld=(-105, -38), ro=1.0, lo=0.2)                # the bowl on the palm of his right hand, the chopsticks in his left
# On his back, his head at -X, his arms at his sides under the mat. A face that looks up lies at the pitch -90; to turn it to his right it looks there and leans on that cheek.
FLAT = dict(SLOUCH, pel=(-0.782, 0.0, -0.785), pelr=(0, -88, 0), ch=(-3, -89, 0), hd=(-90, -28, 90), fl=(0.105, 0.09, 16, -52, 0), fr=(0.090, -0.10, -20, -55, 0),
            rh=S(0.52, -0.235, -0.010), wd=(84, 0), lh=S(0.52, 0.235, -0.010), ld=(-84, 0), ro=1.0, lo=1.0, el=0, er=0)
# At the gate of the keep, chapter 5. Both hands flat on the boards, 0.56 m before him, one foot behind him; the other man has his shoulder over his hand and looks at his feet.
PUSH = dict(STAND, pel=(-0.09, 0.0, -0.105), pelr=(0, 17, 0), ch=(0, 29, 0), hd=(3, 6, 0), fl=(0.10, 0.10, 6, 0, 0), fr=(-0.36, -0.11, -16, 24, 0),
            rh=S(0.44, -0.17, 0.03), wd=(82, 6), kd=(0.42, 0.0, 0.90), lh=S(0.43, 0.18, 0.05), ld=(-84, -4), kf=(0.42, 0.0, 0.90), ro=1.4, lo=1.4, er=10, el=10)
PUSH_LOW = dict(PUSH, pel=(-0.10, -0.02, -0.130), pelr=(14, 24, 0), ch=(20, 38, -3), hd=(6, 44, 0), fl=(-0.34, 0.12, 22, 24, 0), fr=(0.12, -0.10, -4, 0, 0),
                rh=S(0.41, -0.16, 0.10), lh=S(0.44, 0.14, -0.04))
# Behind a door of the town that stands open by a head's breadth, 0.34 m before him: a hand on its edge and one shoulder behind it. On his feet, or on his knees where the floor lies high.
PEEKS = dict(STAND, pel=(0.0, 0.03, -0.045), pelr=(-14, 3, 2), ch=(-24, 10, -7), hd=(-4, 6, -7), rh=S(0.10, -0.24, -0.46), wd=(20, 10), lh=S(0.275, 0.135, -0.13), ld=(-70, 38), kf=(0.72, -0.10, 0.62), ro=0.5, lo=0.7, el=14)
PEEKS_LOW = dict(KNEEL, pel=(-0.06, 0.03, -0.560), pelr=(-10, 6, 2), ch=(-20, 13, -6), hd=(-3, 4, -6), rh=S(0.24, -0.14, -0.40), lh=S(0.29, 0.135, -0.09), ld=(-70, 38), kf=(0.72, -0.10, 0.62), lo=0.7, el=14)
# In the store of the wounded: on his heels, both hands at the cord of the left sandal.
TIES = dict(SQUAT, pel=(-0.15, -0.02, -0.630), pelr=(4, 26, 0), ch=(8, 54, 0), hd=(8, 50, 2), fl=(0.27, 0.12, 12, 0, 0), fr=(-0.04, -0.13, -20, 26, 0),
            rh=S(0.20, 0.045, -0.465), wd=(70, 20), kd=(0.45, 0.30, -0.84), lh=S(0.20, 0.155, -0.465), ld=(-80, 20), kf=(0.45, -0.30, -0.84), ro=0.35, lo=0.35, er=14, el=14)


def loop(name, pose, frames, moves):
    """moves: (share of the loop, breath 0..1, sway of the hips in cm to his left, chest (turn, lean), head (turn, nod))"""
    clip = Clip("room_" + name, "hub", frames=frames, fps=30, loop=True)
    for u, breath, sway, (turn, lean), (look, nod) in moves:
        clip.key(u=u, pose=shifted(pose, pel=(0.0, 0.01 * sway, 0.002 * breath), pelr=(0.0, 0.0, 0.8 * sway), ch=(turn, lean - 1.6 * breath, -0.7 * sway), hd=(look, nod - 0.8 * breath, 0.0)))
    return clip


def hands(name, pose, frames, moves):
    """moves: (share of the loop, breath 0..1, chest (turn, lean), head (turn, nod), what the hands do instead)"""
    clip = Clip("room_" + name, "hub", frames=frames, fps=30, loop=True)
    for u, breath, (turn, lean), (look, nod), other in moves:
        clip.key(u=u, pose=dict(shifted(pose, pel=(0.0, 0.0, 0.002 * breath), ch=(turn, lean - 1.6 * breath, 0.0), hd=(look, nod - 0.8 * breath, 0.0)), **other))
    return clip


def steps(name, pose, frames, first):
    """He pushes something along: the hands stay where they are before him, and the feet go under him one after the other. first: the share of the loop at which the left one is set down."""
    clip, stays, back = Clip("room_" + name, "hub", frames=frames, fps=30, loop=True), 0.6, 0.312
    for k in range(12):
        u, feet = k / 12.0, {}
        for side, l, turn, phase in (("fl", 0.10, 8, first), ("fr", -0.11, -12, first + 0.5)):
            t = (u - phase) % 1.0
            if t < stays:                                                    # on the ground; the heel comes up at the end
                f, lift, heel = 0.08 - back * t / stays, 0.0, 26.0 * max(0.0, t / stays - 0.55) / 0.45
            else:
                w = (t - stays) / (1.0 - stays)
                f, lift, heel = 0.08 - back * (1.0 - w * w * (3.0 - 2.0 * w)), 0.045 * 4.0 * w * (1.0 - w), 26.0 * (1.0 - w) ** 2
            feet[side] = (f, l, turn, heel, lift)
        wave = 4.0 * math.pi * (u - first)                                 # he sinks a little into every step
        clip.key(u=u, pose=dict(shifted(pose, pel=(0.0, 0.0, 0.008 * math.cos(wave)), ch=(0, 2, 0)), **feet))
    return clip


def clips():
    # He looks at the ground before his feet. Once he lifts his eyes to the platform, and then he does not want to have seen it.
    yield loop("bound", BOUND, 300, [(0.00, 0, 0.0, (0, 0), (0, 0)), (0.08, 1, 0.3, (0, 0), (0, 0)), (0.17, 0, 0.6, (0, 0), (-2, 1)), (0.26, 1, 0.9, (1, -1), (-3, 0)), (0.35, 0, 1.0, (1, -2), (-2, -4)),
                                     (0.42, 1, 0.9, (2, -5), (2, -20)), (0.50, 0.4, 0.8, (2, -5), (3, -21)), (0.56, 1, 0.7, (1, -3), (8, -13)), (0.64, 0, 0.2, (0, 1), (6, 3)), (0.73, 1, -0.2, (0, 1), (3, 3)),
                                     (0.82, 0, -0.4, (0, 0), (1, 1)), (0.91, 1, -0.2, (0, 0), (0, 0))])
    # He has stood for hours: the weight goes from one leg to the other, and the shoulders pull at the rope.
    yield loop("bound_tired", TIRED, 260, [(0.00, 0, 0.0, (0, 0), (0, 0)), (0.10, 1, -0.6, (0, 0), (0, 0)), (0.20, 0, -2.0, (2, 1), (-4, 2)), (0.30, 1, -3.4, (3, 1), (-8, 3)), (0.41, 0, -3.8, (3, 2), (-10, 4)),
                                           (0.52, 1, -3.6, (3, 1), (-9, 3)), (0.60, 0.2, -3.0, (-3, -2), (-6, 0)), (0.65, 0.6, -2.8, (4, -2), (-6, 1)), (0.72, 0, -2.0, (1, 1), (-4, 3)), (0.82, 1, -0.8, (0, 0), (-1, 1)), (0.91, 0, -0.2, (0, 1), (0, 1))])
    # On his knees. The back rises and sinks, and the head goes a little lower every time.
    yield loop("bound_kneel", DOWN, 280, [(0.00, 0, 0.0, (0, 0), (0, 0)), (0.10, 1, 0.1, (0, 0), (0, 1)), (0.21, 0, 0.2, (0, 1), (0, 3)), (0.32, 1, 0.3, (0, 1), (-1, 4)), (0.43, 0, 0.2, (0, 2), (-1, 7)),
                                          (0.54, 1, 0.1, (0, 2), (0, 8)), (0.64, 0, 0.0, (1, 2), (1, 9)), (0.72, 1, 0.0, (1, -1), (4, -4)), (0.82, 0, 0.0, (0, -1), (3, -3)), (0.91, 1, 0.0, (0, 0), (1, 0))])
    # He sleeps standing. He sinks forward a little further with every breath, until his own weight wakes him; and then he has not slept at all.
    yield loop("asleep", ASLEEP, 420, [(0.00, 0, 0.0, (0, 0), (0, 0)), (0.07, 1, 0.3, (0, 1), (0, 1)), (0.15, 0, 0.7, (0, 2), (1, 2)), (0.23, 1, 1.1, (0, 3), (1, 3)), (0.31, 0, 1.6, (1, 5), (2, 5)), (0.39, 1, 2.0, (1, 6), (2, 6)),
                                       (0.47, 0, 2.7, (1, 9), (3, 9)), (0.52, 0.2, 3.3, (2, 12), (3, 12)), (0.545, 0.6, 1.6, (-1, -5), (-3, -22)), (0.60, 1, 1.0, (-1, -5), (-4, -25)), (0.68, 0.2, 0.6, (0, -3), (-3, -16)),
                                       (0.77, 1, 0.3, (0, -2), (-1, -7)), (0.86, 0, 0.1, (0, 0), (0, -2)), (0.93, 1, 0.0, (0, 0), (0, 0))])
    # A farmer. The earth runs through his fingers, he looks at it, and now and then up at the field.
    yield hands("bank", BANK, 300, [(0.00, 0, (0, 0), (0, 0), {}), (0.09, 1, (0, 0), (0, 1), dict(rh=S(0.32, -0.125, -0.185), wd=(42, 16))), (0.18, 0, (0, 0), (0, 2), dict(rh=S(0.31, -0.135, -0.20), wd=(30, 9))), (0.27, 1, (0, 0), (1, 2), dict(rh=S(0.32, -0.125, -0.18), wd=(44, 18))),
                                    (0.36, 0, (1, -1), (3, 0), dict(rh=S(0.31, -0.13, -0.195), wd=(32, 10))), (0.46, 1, (3, -2), (18, -20), dict(rh=S(0.30, -0.14, -0.23), wd=(34, 6))), (0.58, 0.2, (3, -2), (24, -24), dict(rh=S(0.30, -0.14, -0.24), wd=(34, 4))),
                                    (0.70, 1, (1, 0), (6, -6), dict(rh=S(0.31, -0.13, -0.21), wd=(35, 10))), (0.80, 0, (0, 0), (0, 2), dict(rh=S(0.32, -0.12, -0.18), wd=(46, 18))), (0.90, 1, (0, 0), (0, 1), dict(rh=S(0.31, -0.135, -0.195), wd=(31, 10)))])
    # He says nothing. The bowl is warm.
    yield loop("bowl", BOWL, 280, [(0.00, 0, 0.0, (0, 0), (0, 0)), (0.12, 1, 0.1, (0, 0), (0, 0)), (0.25, 0, 0.2, (0, 1), (-1, 1)), (0.37, 1, 0.2, (0, 1), (-1, 1)), (0.50, 0, 0.1, (0, 1), (0, 2)), (0.62, 1, 0.0, (0, 0), (1, 0)), (0.75, 0, 0.0, (0, 0), (1, -1)), (0.88, 1, 0.0, (0, 0), (0, 0))])
    # The left hand goes to the mouth and back to the bowl, three times, and he looks to the right whether he has hit somebody again.
    up, half = dict(lh=S(0.255, 0.115, 0.055), ld=(-140, 10)), dict(lh=S(0.28, 0.125, 0.00), ld=(-125, -10))
    yield hands("eats", EATS, 330, [(0.00, 0, (0, 0), (0, 0), {}), (0.05, 0.3, (0, 0), (0, 0), half), (0.10, 0.6, (0, 2), (0, 6), up), (0.14, 0.8, (0, 2), (0, 6), up), (0.21, 1, (0, 0), (0, -2), {}), (0.32, 0, (0, 0), (0, 0), {}),
                                    (0.37, 0.3, (0, 0), (0, 0), half), (0.42, 0.6, (0, 2), (0, 6), up), (0.46, 0.8, (0, 2), (0, 6), up), (0.54, 1, (0, 0), (-2, -4), {}), (0.62, 0.4, (-3, 0), (-26, -6), {}), (0.70, 0.2, (-3, 0), (-26, -5), {}), (0.80, 0.8, (0, 0), (0, 0), {}), (0.90, 0.2, (0, 0), (0, 1), {})])
    # He leans on it, and once he gives it a little more. Nobody moves a foot: it is shut.
    yield hands("push", PUSH, 240, [(0.00, 0, (0, 0), (0, 0), {}), (0.16, 1, (0, 1), (0, 0), {}), (0.32, 0, (0, 2), (2, 2), {}), (0.46, 1, (0, 4), (3, 8), {}), (0.60, 0.4, (0, 4), (2, 8), {}), (0.76, 1, (0, 1), (-6, 1), {}), (0.90, 0, (0, 0), (-3, 0), {})])
    yield hands("push_low", PUSH_LOW, 270, [(0.00, 0, (0, 0), (0, 0), {}), (0.14, 1, (0, 0), (0, 1), {}), (0.30, 0, (0, 2), (0, 2), {}), (0.45, 1, (1, 3), (0, 3), {}), (0.60, 0, (1, 2), (3, -8), {}), (0.72, 1, (0, 1), (6, -14), {}), (0.88, 0, (0, 0), (1, -2), {})])
    # It gives way: short steps, 0.26 m a second. A foot stands for 0.6 of the time and goes back by 0.312 m under him.
    yield steps("push_step", PUSH, 60, 0.0)
    yield steps("push_low_step", PUSH_LOW, 60, 0.5)
    # Eyes that have seen soldiers before. The head goes a little back into the dark, and comes out again.
    yield loop("peeks", PEEKS, 330, [(0.00, 0, 0.0, (0, 0), (0, 0)), (0.10, 1, 0.1, (0, 0), (2, 0)), (0.22, 0, 0.3, (1, 0), (7, 1)), (0.34, 1, 0.3, (1, 0), (8, 1)), (0.44, 0.2, 0.8, (3, -3), (3, -3)), (0.55, 1, 1.0, (4, -4), (-2, -3)),
                                     (0.68, 0, 0.6, (2, -1), (-8, 0)), (0.80, 1, 0.2, (0, 0), (-7, 1)), (0.91, 0, 0.0, (0, 0), (-1, 0))])
    yield loop("peeks_low", PEEKS_LOW, 300, [(0.00, 0, 0.0, (0, 0), (0, 0)), (0.12, 1, 0.1, (0, 0), (-3, 1)), (0.26, 0, 0.3, (1, 1), (-7, 2)), (0.40, 1, 0.3, (1, 1), (-6, 2)), (0.52, 0.2, 0.5, (2, -2), (2, -4)), (0.64, 1, 0.5, (2, -2), (6, -4)),
                                             (0.78, 0, 0.2, (0, 0), (5, 0)), (0.90, 1, 0.0, (0, 0), (1, 0))])
    # Round the ankle, across, and pulled tight; then he looks whether the others are ready.
    pull, cross = dict(rh=S(0.21, -0.035, -0.435), lh=S(0.21, 0.235, -0.435)), dict(rh=S(0.215, 0.085, -0.470), lh=S(0.195, 0.115, -0.455))
    yield hands("ties", TIES, 300, [(0.00, 0, (0, 0), (0, 0), {}), (0.07, 0.4, (0, 0), (0, 0), cross), (0.15, 0.8, (0, -2), (0, -1), pull), (0.20, 1, (0, -2), (0, -1), pull), (0.29, 0.4, (0, 0), (0, 1), {}), (0.37, 0, (0, 0), (0, 1), cross),
                                    (0.45, 0.6, (0, -3), (0, -2), pull), (0.51, 1, (0, -3), (0, -2), pull), (0.60, 0.4, (0, -2), (-14, -26), {}), (0.74, 0.8, (0, -2), (-18, -28), {}), (0.84, 0.2, (0, 0), (0, -2), {}), (0.92, 0, (0, 0), (0, 0), cross)])
    # On his back under a mat (SM_RoomRiverSleepMat_A), his face turned away from the light. "He snores, so he is alive."
    yield loop("flat", FLAT, 240, [(0.00, 0, 0.0, (0, 0), (0, 0)), (0.22, 1.6, 0.0, (0, 0), (0, 0)), (0.40, 1.2, 0.0, (0, 0), (0, 0)), (0.58, 0, 0.0, (0, 0), (0, 0)), (0.80, 0, 0.0, (0, 0), (0, 0))])


def main():
    made = list(clips())
    anim_bake.all_clips, anim_moves.load_moves = lambda: made, dict
    out = ROOT / "SourceArt" / "rooms" / "anim"
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="hata_rooms_") as folder:
        anim_build.shard(0, 1, folder)
        part, pack = json.loads((Path(folder) / "shard0.json").read_text()), bytearray()
        # The skeleton in the engine is the one that the clips of the fighters were baked for. The body in SK_Sakichi_A.fbx may have grown since then by some
        # millimetres; the turns of its bones are the same, and its hips are brought to the height of the skeleton.
        rest = json.loads((ROOT / "SourceArt" / "anim" / "clips.json").read_text(encoding="utf-8"))["rest"]
        grown, part["rest"] = rest["pelvis"][2] / part["rest"]["pelvis"][2], rest
        if abs(grown - 1) > 0.02:
            sys.exit("the skeleton is %.1f %% taller than the body" % (100 * grown - 100))
        for name, clip in sorted(part["clips"].items()):
            clip.update(offset=len(pack), style="rooms")
            raw, size = (Path(folder) / (name + ".raw")).read_bytes(), 8 * len(part["bones"]) + 12
            for at in range(0, len(raw), size):
                hips = struct.unpack("<3f", raw[at + size - 12:at + size])
                pack += raw[at:at + size - 12] + struct.pack("<3f", *(v * grown for v in hips))
    part["missing"] = []
    found = [line for line in anim_build.problems(part) if line]
    (out / "rooms.clips").write_bytes(zlib.compress(bytes(pack), 9))
    rows = ",\n".join("  %s: %s" % (json.dumps(k), json.dumps(v)) for k, v in sorted(part["clips"].items()))
    head = {"note": "Generated by SourceArt/rooms/scripts/room_clips.py", "skeleton": "SK_Sakichi_A", "bones": part["bones"], "rest": part["rest"]}
    (out / "clips.json").write_text(json.dumps(head, indent=1)[:-2] + ',\n "clips": {\n' + rows + "\n }\n}\n", encoding="utf-8")
    for line in found:
        print("PROBLEM", line)
    print("HATA_ROOM_CLIPS %s %d clips, %d bytes" % ("FAIL" if found else "PASS", len(part["clips"]), (out / "rooms.clips").stat().st_size))
    sys.exit(1 if found else 0)


main()
