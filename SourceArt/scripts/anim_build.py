"""Bakes every clip, measures it, and writes what the engine needs.

  python3 SourceArt/scripts/anim_build.py [--blender <path>] [--jobs 4] [--check]

Results, all generated and all committed so that nobody needs Blender to import them:
  SourceArt/anim/<style>.clips      zlib of int16 rotations (52 bones a frame) and float32 hip positions
  SourceArt/anim/clips.json         names, lengths, markers, foot contacts and measurements
  Source/Hatanashi/Private/HataAnimClips.inl   the same markers and how weapons sit in the hands, for the game
--check bakes and measures without writing. The exit code is 1 when a move in Content/Data has no clip or a clip breaks a limit.
A move that borrows a clip in Content/Data/bodies is only named. Moves that exist only in Tests/Data/chapter<n> so far, because
their chapter is still being written, count in the same way.

Rotations and positions are local to the parent bone and already in Unreal's axes (Y mirrored, centimetres). import_anim.py
compares the rest pose written here with the skeleton in the engine before it trusts them.
"""
import argparse
import json
import math
import os
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT, TABLE = ROOT / "SourceArt" / "anim", ROOT / "Source" / "Hatanashi" / "Private" / "HataAnimClips.inl"

# Limits. Deaths are falls: a foot that is dragged along is not a planted foot that slips. "stray" is how far a weapon leaves its
# way between two frames (anim_bake.stray): a fist that rolls over within one frame throws a spear a metre off.
# "off" is how far a hand misses the handle of a thing that leads it, "drift" how far a mesh on its bone is from where it should be.
# "jolt" is how much further a knee or an elbow moves in one frame than in those around it (anim_bake.jolt): a limb that flips over.
LIMITS = {"slide": 0.025, "stretch": 0.03, "reach": 0.09, "wrist": 112.0, "gap": 0.012, "drop": 0.32, "stray": 0.22, "off": 0.03, "drift": 0.03, "jolt": 0.15}
DEATH_SLIDE = 0.07
KNEE = 0.0                                          # metres: the joint of a knee stays above the ground, also when he kneels or falls
# Chapter 1 was finished before these two were measured, and its clips are not to change. What each of them does is written down here, so
# that it cannot get worse; a clip that is not in this table has no such leave.
KEPT = {"jolt": {"archer_shot": 0.25, "bow_death_back": 0.26, "bow_death_front": 0.23, "bow_draw": 0.35, "charger_rush": 0.20, "charger_shove": 0.37, "gonzo_call": 0.25,
                 "gonzo_charge": 0.24, "gonzo_quick_charge": 0.24, "hub_slouch_talk": 0.22, "katana_death_back": 0.18, "katana_death_front": 0.19, "peasant_death_back": 0.26,
                 "player_katana_thrust": 0.21, "spear_death_back": 0.25, "spear_death_front": 0.19},
        "knee": {"bow_death_front": -0.112, "katana_death_front": -0.112, "peasant_death_front": -0.112, "spear_death_front": -0.112,
                 **{"down_rise_" + name: -0.075 for name in ("katana", "spear", "bow", "gun", "pot", "shadow", "fork")}},
        "wrist": {"down_rise_bundle": 130.0}}           # they begin as he lay
# Degrees between the way of a blade and its edge, for a clip that promises to cut with it (Clip.keen).
EDGE_OFF = 35.0
# Metres by which the tip may fall short of the core's range during the active ticks. A cut must also sweep through straight ahead.
THRUST_ARC, THRUST_SHORT, CUT_SHORT = 50.0, 0.70, 0.80
# A clip that names the point which hits (Clip.strikes) is held to more: that point comes as close as this to the range, from either
# side, no further than this from the line straight ahead unless it sweeps across it, and a barrel points ahead when it goes off.
STRIKE_SHORT, STRIKE_ASIDE, AIM_OFF = 0.15, 0.35, 3.0
# Who plants a banner: the frame in which the arena draws it where the rules have it, and how far ahead of him that is. It stands upright there, or it would jump: metres and degrees.
PLANTED, PLANT_OFF, PLANT_LEAN = {"genkei_plant": (40, 0.60), "higaki_plant": (40, 0.60)}, 0.05, 5.0
# No blade in them, or an answer at arm's length to a blow that is already there.
NO_BLADE = {"move_bomber_throw", "move_player_katana_parry", "move_player_spear_brace", "move_gonzo_feint", "move_gonzo_stuck", "move_gonzo_call", "move_archer_shot", "move_charger_rush", "move_charger_shove",
            "move_higaki_charge", "move_higaki_shoulder", "move_higaki_plant",
            "move_genkei_brace", "move_genkei_charge", "move_genkei_stuck", "move_genkei_plant", "move_genkei_volley", "move_genkei_rush", "move_genkei_guard", "move_genkei_five_seize",
            "move_attendant_rush", "move_attendant_guard", "move_monk_muster"}


# --- Inside Blender ---------------------------------------------------------------------------------------------------------

def shard(index, count, folder):
    import bpy
    from mathutils import Matrix, Quaternion, Vector

    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import anim_bake
    import anim_moves
    from anim_rig import TO_BLENDER, Rig

    def mirrored(q):
        return Quaternion((q.w, -q.x, q.y, -q.z))

    def place_of(m, rig, bone):
        """A mesh on a bone, from the solver's axes with the bone's turn from its rest to the bone's own axes in the engine."""
        own = (rest[bone][0].inverted() if bone in rest else Quaternion()) @ TO_BLENDER.to_quaternion()
        q, p = mirrored(own @ m.to_quaternion()), own @ m.to_translation()
        if q.w < 0:
            q.negate()
        return {"at": [round(v, 5) for v in (p.x * 100, -p.y * 100, p.z * 100, q.x, q.y, q.z, q.w)]}

    def local(rig, world, name):
        """A bone relative to its parent, in Unreal's axes and centimetres."""
        q, p = world[name]
        parent = rig.parent[name]
        if parent:
            pq, pp = world[parent]
            q, p = pq.inverted() @ q, pq.inverted() @ (p - pp)
        return mirrored(q), Vector((p.x, -p.y, p.z)) * 100

    def second(style, row):
        """Whether this is the second of two that look the same: the sword of the left hand, for one who has two."""
        return row.second if row.slot not in ("main", "off") else row.slot == "off" and bool(style.main and style.off) and style.main.asset == style.off.asset

    armature = anim_bake.load_rig()
    rig = Rig(armature)
    rest = {n: (TO_BLENDER.to_quaternion() @ rig.rest[n][0].to_quaternion(), TO_BLENDER @ rig.rest[n][1]) for n in rig.names}
    known = anim_moves.load_moves()
    moves = {anim_moves.clip_name(k): (k, v) for k, v in known.items()}
    result = {"clips": {}, "missing": [], "bones": rig.names, "rest": {}, "weapons": {}}
    for name in rig.names:
        q, p = local(rig, rest, name)
        result["rest"][name] = [round(v, 6) for v in (p.x, p.y, p.z, q.x, q.y, q.z, q.w)]
    clips = sorted(anim_bake.all_clips(), key=lambda c: c.name)
    moves.update({c.name: (c.move, known[c.move]) for c in clips if c.move in known})
    result["missing"] = sorted(set(known) - {moves[c.name][0] for c in clips if c.name in moves})
    # Long clips first, dealt out in turn, so that the shards take equally long.
    clips.sort(key=lambda c: -c.frames)
    for clip in clips[index::count]:
        baked = anim_bake.bake(rig, clip)
        data, before = bytearray(), {}
        for t in range(clip.frames + 1):
            world = anim_bake.local_pose(rig, baked, t)
            for name in rig.names:
                q, p = local(rig, world, name)
                if name in before and q.dot(before[name]) < 0:
                    q.negate()
                before[name] = q
                data += struct.pack("<4h", *(max(-32767, min(32767, round(v * 32767))) for v in (q.x, q.y, q.z, q.w)))
            _, hips = local(rig, world, "pelvis")
            data += struct.pack("<3f", *hips)
        (Path(folder) / (clip.name + ".raw")).write_bytes(bytes(data))
        # While a thing leads both hands the left one also keeps its place to the right one; while it leads only the left one it does not.
        held = [p.get("lg", 0.0) >= 0.995 and ("thing" not in w or p.get("rg", 0.0) >= 0.995) for p, w in zip(baked.poses, baked.weapons)]
        holds, first = [], None
        for t in range(clip.frames + 2):
            on = t <= clip.frames and held[t]
            if on and first is None:
                first = t
            if not on and first is not None:
                holds.append([first, t - 1])
                first = None
        info = {"style": clip.style, "frames": clip.frames, "fps": clip.fps, "loop": clip.loop, "startup": clip.startup or 0, "active": clip.active or 0,
                "speed": round(clip.speed or 0.0, 4), "left": baked.contacts["l"], "right": baked.contacts["r"], "holds": holds,
                "slide": round(baked.slide, 4), **{k: round(v, 3) for k, v in baked.notes.items()}}
        if clip.keen:
            info["edge"] = round(anim_bake.edge_off(baked), 1)
        if clip.cut:
            info["cut"] = list(clip.cut)
        if clip.palms:
            info["palm"] = round(sum(baked.places[0]["hand_" + s].z for s in "lr") * 50, 2)          # centimetres from the ground to the wrists
        if clip.loop_from is not None:
            info["loop_from"] = clip.loop_from
            here, there = (baked.places[t] for t in (clip.loop_from, clip.frames if clip.loop_to is None else clip.loop_to))
            info["seam"] = round(max((here[b] - there[b]).length for b in ("pelvis", "head", "hand_l", "hand_r", "foot_l", "foot_r")), 4)
        if clip.loop_to is not None:
            info["loop_to"] = clip.loop_to
        if clip.sign is not None:
            info["sign"] = clip.sign
        if clip.strikes and clip.strikes[0] == "hand":
            info["grabs"] = clip.strikes[1]
        if clip.home is not None:
            info["home"] = round(clip.time(**clip.home) if isinstance(clip.home, dict) else clip.home)
        if clip.waits:
            info["waits"] = list(clip.waits)
            here, there = (baked.places[t] for t in clip.waits)
            info["seam"] = round(max([info.get("seam", 0.0)] + [(here[b] - there[b]).length for b in ("pelvis", "head", "hand_l", "hand_r", "foot_l", "foot_r")]), 4)
        if clip.advance:
            info["advance"] = list(clip.advance)
            # While the game carries him along, or he comes back, no foot of his may stand on the ground.
            metres, start, there, back, home = clip.advance
            standing = [t for side in "lr" for a, b in baked.contacts[side] for t in range(a, b) if start <= t < there or back <= t < home]
            info["dragged"] = len(standing)
        if clip.name in moves:
            move_id, move = moves[clip.name]
            info["move"] = move_id
            if clip.strikes:
                info["strike"] = strike(anim_bake, rig, baked, clip, move)
                info["meet"] = info["strike"].pop("meet")
                if clip.seeks:
                    info["passes"] = passes(baked, clip)
                    air = range(math.ceil(clip.startup * 0.9), int(clip.startup + clip.active) + 1)
                    info["dragged"] = sum(a <= t <= b for side in "lr" for a, b in baked.contacts[side] for t in air)
                if clip.meets is not None and abs(info["meet"] - clip.meets) > 0.4:
                    info["unmet"] = [clip.meets, info["meet"]]
                if move.get("lunge", 0) > 2:                   # who charges hits anywhere on his way, and his feet run at the pace of his body
                    info["meet"] = clip.startup
            elif not clip.share and (move.get("damage", 1) or move["id"] in NO_BLADE):
                info["blade"] = blade(anim_bake, baked, clip, move)
                info["meet"] = meet(anim_bake, baked, clip, move)
            want = (move["startup"], move["active"], move["startup"] + move["active"] + move["recovery"])
            info["timing"] = [want[0] // clip.share, 0, want[0] // clip.share] if clip.share else list(want)
            if clip.share:
                info["share"] = clip.share
            if move.get("lunge"):                              # his feet were set for it; validate_data.py compares both with the data of today
                info["lunge"] = move["lunge"]
        if clip.name in PLANTED:
            t, ahead = PLANTED[clip.name]
            row = next(row for row in baked.rows if "Banner" in row.spec.asset and row.first <= t <= row.end(clip))
            m = anim_bake.hung(baked, row, anim_bake.seat(rig, baked, row), t)
            foot, up = m.to_translation(), m.to_3x3().col[2]
            info["pole"] = [round(foot.x - ahead, 3), round(foot.y, 3), round(foot.z, 3), round(math.degrees(up.angle(Vector((0, 0, 1)))), 1)]
        if clip.strikes and clip.strikes[0] in ("main", "off", "thing"):
            # Trails and sparks follow the end that hits, also when it is not the tip.
            spec, along = getattr(baked, clip.strikes[0]), clip.strikes[1]
            if (abs(along - spec.tip * spec.scale) > 0.02 or (clip.strikes[0] == "off" and baked.main)) and baked.rows is None:
                baked.rows = anim_bake.usual(baked.style, baked.main, baked.off, baked.thing)
        if baked.rows is not None:
            # What is seen in this clip instead of what its stance shows, each on its bone and in its frames.
            # The thing that strikes comes first: trails and sparks follow it, and not what the other hand has.
            strikes = lambda row: bool(clip.strikes) and row.slot == clip.strikes[0]
            for i, row in enumerate(sorted(baked.rows, key=lambda row: not strikes(row))):
                along = clip.strikes[1] / row.spec.scale if strikes(row) and clip.strikes[1] else row.spec.tip       # 0: it strikes with its whole face
                along = min(along, row.spec.tip)                                                                     # held nearer to its point it ends there all the same
                result["weapons"]["%s:%02d" % (clip.name, i)] = dict(place_of(anim_bake.seat(rig, baked, row), rig, row.bone), mesh=row.spec.asset, bone=row.bone, off=row.bone == "hand_l",
                                                                     tip=along + row.spec.slide, grip=row.spec.slide, scale=row.spec.scale,
                                                                     under=clip.strikes[2] / row.spec.scale if strikes(row) and len(clip.strikes) > 2 else 0.0,
                                                                     span=[row.first, clip.frames if row.last is None else row.last], hop=row.hop, run=row.run, **({"which": 1} if second(baked.style, row) else {}), **({"grows": row.grows} if row.grows else {}))
        if clip.name == "bow_draw":
            left, right = baked.places[clip.frames]["hand_l"], baked.places[clip.frames]["hand_r"]
            info["draw"] = round((left - right).length, 3)
        result["clips"][clip.name] = info
        # How each weapon sits in its hand is the same in every frame; read it once per style.
        if clip.name.endswith("_ready") or clip.name.endswith("_guard"):
            world = anim_bake.local_pose(rig, baked, 0)
            for slot, spec, bone in (("main", baked.style.main, "hand_r"), ("off", baked.style.off, "hand_l")):
                if not spec or slot not in baked.weapons[0]:
                    continue
                grip, u, edge = (TO_BLENDER @ v for v in baked.weapons[0][slot])
                edge = (edge - u * edge.dot(u)).normalized()
                if spec.asset == "SM_Bow_A":
                    x, z = edge, u                       # arrows leave along the knuckles, the upper limb points up
                else:
                    x, z = u, -edge
                turn = Matrix((x, z.cross(x), z)).transposed().to_quaternion()
                hq, hp = world[bone]
                q, p = hq.inverted() @ turn, hq.inverted() @ (grip - u * spec.slide * spec.scale - hp)
                q = mirrored(q)
                if q.w < 0:
                    q.negate()
                result["weapons"][clip.style + ":" + slot] = {"mesh": spec.asset, "bone": bone, "tip": spec.tip + spec.slide, "grip": spec.slide,
                                                              "at": [round(v, 5) for v in (p.x * 100, -p.y * 100, p.z * 100, q.x, q.y, q.z, q.w)]}
                if spec.scale != 1.0:
                    result["weapons"][clip.style + ":" + slot]["scale"] = spec.scale
                if slot == "off" and baked.style.main and baked.style.main.asset == spec.asset:
                    result["weapons"][clip.style + ":" + slot]["which"] = 1
    # What leads its hands in a stance, and what hangs on the body in it.
    for style in anim_bake.STYLES.values():
        if not style.thing and not style.worn:
            continue
        ready = anim_bake.bake(rig, anim_bake.still(style))
        for row in anim_bake.usual(style, None, None, style.thing):
            result["weapons"][style.name + (":thing" if row.slot else ".worn:" + row.spec.asset)] = dict(place_of(anim_bake.seat(rig, ready, row), rig, row.bone), mesh=row.spec.asset, bone=row.bone, off=row.bone == "hand_l",
                                                              tip=(row.spec.tip + row.spec.slide) * row.spec.scale, grip=row.spec.slide * row.spec.scale, scale=row.spec.scale)
    # Loose armour for the fallback body: where each piece rests on the standing character, relative to its bone.
    for asset, bone, place, tilt in (("SM_DoOkegawa_A", "spine_02", (0, -0.022, 1.02), 0.0), ("SM_Jingasa_A", "head", (0, -0.028, 1.592), 0.20),
                                     ("SM_GonzoMask_A", "head", (0, -0.118, 1.445), 0.0)):
        hq, hp = rest[bone]
        q = mirrored(hq.inverted() @ Quaternion((1, 0, 0), tilt))
        p = hq.inverted() @ (Vector(place) - hp)
        result["weapons"]["wear:" + asset] = {"mesh": asset, "bone": bone, "tip": 0, "grip": 0, "at": [round(v, 5) for v in (p.x * 100, -p.y * 100, p.z * 100, q.x, q.y, q.z, q.w)]}
    # A sheath through the belt on the left hip, edge up, and a quiver behind the right hip.
    for asset, u, up, place in (("SM_KatanaSaya_A", (0.13, 0.86, -0.42), (0, 0, -1), (0.125, -0.14, 0.97)), ("SM_Quiver_A", (1, 0, 0), (0, 0, 1), (-0.13, 0.13, 0.98))):
        hq, hp = rest["pelvis"]
        x = Vector(u).normalized()
        z = Vector(up)
        z = (z - x * z.dot(x)).normalized()
        q = mirrored(hq.inverted() @ Matrix((x, z.cross(x), z)).transposed().to_quaternion())
        p = hq.inverted() @ (Vector(place) - hp)
        result["weapons"]["wear:" + asset] = {"mesh": asset, "bone": "pelvis", "tip": 0, "grip": 0, "at": [round(v, 5) for v in (p.x * 100, -p.y * 100, p.z * 100, q.x, q.y, q.z, q.w)]}
    # Sakichi's banner across his back, the one that Higaki carries over his shoulder, the whisk in his belt, and the same one behind the loins of Sakichi:
    # "wear.<how>" is another way to wear a thing, and a body says so with "wearAt".
    import anim_moves_flag as flag
    import anim_moves_higaki as higaki
    import anim_moves_orders as orders
    import anim_moves_talk as talk
    for how, spec, bone, worn in (("", flag.rolled_up(0.0), "spine_03", flag.WORN), ("", higaki.banner(0.0, 0.0), "spine_03", higaki.CARRIED), ("", higaki.WHISK, "pelvis", higaki.BELT), (".back", higaki.WHISK, "pelvis", orders.BELT),
                                  ("", talk.SWORD, "pelvis", talk.WORN)):                            # a sword that he has not drawn yet
        result["weapons"]["wear" + how + ":" + spec.asset] = dict(place_of(anim_bake.seat(rig, None, anim_bake.Shown(spec, None, bone, worn=worn)), rig, bone), mesh=spec.asset, bone=bone, tip=0, grip=0)
    # The red men's hat and the white cord that takes its place were made in the space of the head bone (character_cast_ch4.py).
    turn = mirrored(rest["head"][0].inverted())
    for asset in ("SM_RedHat_A", "SM_WhiteCord_A"):
        result["weapons"]["wear:" + asset] = {"mesh": asset, "bone": "head", "tip": 0, "grip": 0, "at": [0, 0, 0] + [round(v, 5) for v in (turn.x, turn.y, turn.z, turn.w)]}
    (Path(folder) / f"shard{index}.json").write_text(json.dumps(result))


def strike(anim_bake, rig, baked, clip, move):
    """Where the point that hits is while the core can hit, and which way a barrel points when it goes off. "meet" is the frame in
    which the point is on a man ahead: for a blow that sweeps, when it crosses the line; for one that goes straight, once it is out."""
    from mathutils import Vector

    def point(t):
        kind, *where = clip.strikes
        if kind == "hand":                                   # an open one: the middle of the fingers, where it closes
            return baked.places[t][f"middle_02_{where[0]}"], None
        if kind == "foot":
            return baked.places[t][f"ball_{where[0]}"], None
        grip, u, under = baked.weapons[t][kind]
        return grip + u * where[0] + under * (where[1] if len(where) > 1 else 0.0), u
    first, last = int(clip.startup), int(clip.startup + clip.active)
    points = [point(t) for t in range(first, last + 1)]
    foot = clip.strikes[0] == "foot"                         # it goes for something on the ground, so far away
    out = {"range": clip.strikes[2] if foot else move["range"], "arc": move["arcDegrees"], "meet": first}
    if foot:
        p = points[0][0]
        return dict(out, ahead=round(p.x, 2), aside=round(abs(p.y), 2), height=round(p.z, 2))
    if move["range"] >= 5 or move.get("blast"):
        p, u = points[0]
        out.update(aim=round(math.degrees(u.angle(Vector((1, 0, 0)))), 1) if u and not move.get("blast") else 0.0, height=round(p.z, 2), ahead=round(p.x, 2), aside=round(p.y, 2))
        return out
    angles = [math.degrees(math.atan2(p.y, p.x)) for p, _ in points]
    far = max(range(len(points)), key=lambda k: math.hypot(*points[k][0].xy))
    best = points[far][0]
    if clip.advance:                                         # the game carries him so much further when that is where his enemy is
        out["advance"] = clip.advance[0]
    crosses = min(angles) <= 5 and max(angles) >= -5
    if max(angles) - min(angles) > 25:                       # a sweep: when it comes to the line ahead
        k = next((k for k, a in enumerate(angles) if k and a * angles[0] <= 0), 0)
        out["meet"] = round(first + (k - 1 + angles[k - 1] / ((angles[k - 1] - angles[k]) or 1.0) if k else far), 2)       # it may turn by twenty degrees in a frame
    else:
        out["meet"] = first + next(k for k, (p, _) in enumerate(points) if p.x >= best.x * 0.93)
    out.update(ahead=round(math.hypot(*best.xy), 2), aside=round(min((abs(p.y) for p, _ in points)), 2), height=round(best.z, 2), sweep=[round(angles[0]), round(angles[-1])], crosses=crosses)
    return out


def passes(baked, clip):
    """The frames in which the blade of a sweep goes by a man at the right, half right, ahead, half left and at the left, 2.8 m away: that is where most of
    them are when it carries him on to them. Never before both feet are off the ground, nor after the active frames."""
    away, frames = 2.8, range(math.ceil(clip.startup * 0.9), int(clip.startup + clip.active) + 1)

    def azimuth(t):
        grip, u, _ = baked.weapons[t][clip.strikes[0]]
        g, d = grip.xy, u.xy
        a, b, c = d.dot(d), g.dot(d), g.dot(g) - away * away
        p = g + d * ((-b + math.sqrt(max(b * b - a * c, 0.0))) / a)
        return math.degrees(math.atan2(p.y, p.x))
    turn = [azimuth(t) for t in frames]
    for i in range(1, len(turn)):
        turn[i] += 360.0 * round((turn[i - 1] - turn[i]) / 360.0)
    way = 1.0 if turn[-1] > turn[0] else -1.0

    def when(angle):
        for i in range(1, len(turn)):
            if way * turn[i] >= way * angle:
                share = (angle - turn[i - 1]) / ((turn[i] - turn[i - 1]) or 1.0)
                return round(frames[i - 1] + min(max(share, 0.0), 1.0), 2)
        return float(frames[-1])
    return [when(angle) for angle in (-90, -45, 0, 45, 90)]


def blade(anim_bake, baked, clip, move):
    """Where the weapon is while the core can hit: furthest reach ahead, its height there, and the arc it sweeps."""
    if not (baked.main or baked.off):
        return {}
    best, angles, side = (-9.0, 0.0, 0.0), [], "main"
    if move["id"] == "move_player_bamboo_thrust":
        side = "off"
    if side == "main" and not baked.main:
        return {}
    for t in range(int(clip.startup), int(clip.startup + clip.active) + 1):
        grip, tip, _ = anim_bake.weapon_line(baked, t, side)
        for k in range(11):
            p = grip.lerp(tip, k / 10)
            if p.x > best[0]:
                best = (p.x, p.y, p.z)
        angles.append(math.degrees(math.atan2(tip.y, tip.x)))
    turn = 0.0
    for a, b in zip(angles, angles[1:]):
        turn += (b - a + 180) % 360 - 180
    return {"ahead": round(best[0], 2), "aside": round(best[1], 2), "height": round(best[2], 2), "from": round(angles[0]), "sweep": round(turn),
            "range": move["range"], "arc": move["arcDegrees"]}


def meet(anim_bake, baked, clip, move):
    """The frame in which the weapon is in a man who stands ahead. The core lands a hit on the first active tick and freezes
    it there, so that is the picture the game has to show at that moment."""
    from mathutils import Vector

    side = "off" if move["id"] == "move_player_bamboo_thrust" else "main"
    if move["id"] in NO_BLADE or move.get("lunge", 0) > 2 or not getattr(baked, side):
        return clip.startup
    steps = [clip.startup + clip.active * k / 16 for k in range(17)]
    lines = []
    for t in steps:
        a, f = int(t), t - int(t)
        now, then = anim_bake.weapon_line(baked, a, side), anim_bake.weapon_line(baked, min(a + 1, clip.frames), side)
        lines.append((now[0].lerp(then[0], f), now[1].lerp(then[1], f)))
    pitch = [math.degrees(math.atan2(tip.z - grip.z, math.hypot(tip.x - grip.x, tip.y - grip.y))) for grip, tip in lines]
    chop = max(pitch) - min(pitch) > 25
    if move["arcDegrees"] <= THRUST_ARC and not chop:
        far = max(tip.x for _, tip in lines)
        return round(next(t for t, (_, tip) in zip(steps, lines) if tip.x >= far * 0.93), 2)
    x, top = move["range"] * 0.72, 1.0 if chop else 1.65
    def gap(grip, tip):
        return min((Vector((p.x, p.y, p.z)) - Vector((x, 0.0, min(max(p.z, 0.45), top)))).length for p in (grip.lerp(tip, k / 24) for k in range(25)))
    nearest = min(gap(*line) for line in lines)
    return round(next(t for t, line in zip(steps, lines) if gap(*line) <= nearest + 0.05), 2)


# --- Outside ----------------------------------------------------------------------------------------------------------------

def borrowed():
    """move id -> the clip that stands in for it, from Content/Data/bodies."""
    files = sorted((ROOT / "Content" / "Data" / "bodies").glob("*.json"))
    return {move: clip for path in files for body in json.loads(path.read_text(encoding="utf-8")).get("bodies", []) for move, clip in body.get("clips", {}).items()}


def problems(data):
    stand_ins = borrowed()
    for m in data["missing"]:
        if m in stand_ins:
            print("BORROWS %s has no clip of its own yet and plays %s" % (m, stand_ins[m]))
    found = [f"{m}: no clip" for m in data["missing"] if m not in stand_ins]
    for name, c in sorted(data["clips"].items()):
        for key, limit in LIMITS.items():
            if key == "slide" and "_death_" in name:
                limit = DEATH_SLIDE
            limit = KEPT.get(key, {}).get(name, limit)
            if c.get(key, 0.0) > limit:
                found.append(f"{name}: {key} {c[key]} is over {limit}")
        if c["knee"] < KEPT["knee"].get(name, KNEE):
            found.append(f"{name}: a knee is {c['knee']} m high, which is under the ground")
        if "pole" in c and (math.hypot(*c["pole"][:3]) > PLANT_OFF or c["pole"][3] > PLANT_LEAN):
            found.append(f"{name}: it plants the pole {math.hypot(*c['pole'][:3]):.2f} m from where it will stand, {c['pole'][3]} degrees off upright")
        if c.get("dragged"):
            found.append(f"{name}: a foot stands on the ground for {c['dragged']} frames in which the game may carry him along")
        if c.get("unmet"):
            found.append(f"{name}: it says that it is on him in frame {c['unmet'][0]}, and is so in {c['unmet'][1]}")
        if c.get("seam", 0.0) > 0.005:
            found.append(f"{name}: its last frame is {c['seam']} m away from the frame it goes on from")
        if c.get("edge", 0.0) > EDGE_OFF:
            found.append(f"{name}: its edge is {c['edge']} degrees off the way that the blade goes")
        if "timing" in c and c["timing"] != [c["startup"], c["active"], c["frames"]]:
            found.append(f"{name}: {c['startup']}, {c['active']}, {c['frames']} frames, but {c['move']} lasts {c['timing']}")
        s = c.get("strike")
        if s and "aim" in s:
            if s["aim"] > AIM_OFF or abs(s["aside"]) > STRIKE_ASIDE:
                found.append(f"{name}: goes off {s['aim']} degrees off the line, {s['aside']} m beside it")
        elif s:
            if abs(s["range"] - s["ahead"] - s.get("advance", 0.0)) > STRIKE_SHORT:
                found.append(f"{name}: strikes at {s['ahead'] + s.get('advance', 0.0)} m, and the core at {s['range']} m")
            if s["aside"] > STRIKE_ASIDE:
                found.append(f"{name}: passes {s['aside']} m beside the line")
        b = c.get("blade")
        if b and c["move"] not in NO_BLADE:
            if b["range"] - b["ahead"] > (THRUST_SHORT if b["arc"] <= THRUST_ARC else CUT_SHORT):
                found.append(f"{name}: the blade reaches {b['ahead']} m of {b['range']} m while it can hit")
            if b["arc"] > THRUST_ARC and not (min(b["from"], b["from"] + b["sweep"]) <= 5 and max(b["from"], b["from"] + b["sweep"]) >= -5):
                found.append(f"{name}: the cut does not cross straight ahead ({b['from']} by {b['sweep']})")
            if b["arc"] <= THRUST_ARC and abs(b["aside"]) > 0.35:
                found.append(f"{name}: the point lands {b['aside']} m beside the line")
    return found


def seldom(c):
    """The last columns of FHataAnimClip, as many as this clip needs."""
    columns = [("%d", c.get("loop_from", -1), "loop_from" in c), ("%d, %d, %d", tuple(c.get("cut", (-1, -1, -1))), "cut" in c), ("%.2ff", c.get("palm", 0.0), "palm" in c),
               ("%d", c.get("loop_to", -1), "loop_to" in c), ("%d", c.get("sign", -1), "sign" in c), ("%.2ff, {%d, %d, %d, %d}", tuple(c.get("advance", (0, 0, 0, 0, 0))), "advance" in c),
               ("%s", "true" if c.get("grabs") else "false", "grabs" in c), ("%d", c.get("home", -1), "home" in c), ("%d, %d", tuple(c.get("waits", (-1, -1))), "waits" in c),
               ("{%.2ff, %.2ff, %.2ff, %.2ff, %.2ff}", tuple(c.get("passes", (-1,) * 5)), "passes" in c)]
    last = max((i + 1 for i, column in enumerate(columns) if column[2]), default=0)
    return "".join(", " + form % value for form, value, _ in columns[:last])


def table(data):
    spans = lambda v: "{" + ", ".join("{%d, %d}" % tuple(s) for s in v) + "}"
    lines = ["// Generated by SourceArt/scripts/anim_build.py. Do not edit: change the clip scripts and run it again.", ""]
    lines.append("// name, frames, frames per second, loops, startup, active, frame of the first active tick, metres per second, contacts left and right, spans with the left hand on the shaft, frame from which it goes round, the three frames of FHataAnimClip::CutAfter where it can be cut short, height of the wrists over hands that lie on the ground, frame at which it goes round, frame in which the sign of the blow is up, metres of the way ahead and its four frames, whether it is an open hand that strikes, frame of the recovery from which he goes home when the rules end it, the frames between which his last words wait, the five in which a sweep goes by a man from the right to the left")
    lines.append("static const FHataAnimClip GHataAnimClips[] = {")
    for name, c in sorted(data["clips"].items()):
        lines.append('\t{TEXT("%s"), %d, %d, %s, %d, %d, %.2ff, %.4ff, %s, %s, %s%s},' % (name, c["frames"], c["fps"], "true" if c["loop"] else "false", c["startup"], c["active"], c.get("meet", c["startup"]),
                                                                              c["speed"], spans(c["left"]), spans(c["right"]), spans(c["holds"]), 
                                                                              seldom(c)))
    lines += ["};", "", "// style, \"wear\" or clip, left hand, mesh, bone, tip and grip along the mesh's X in cm, place in the bone, and for a clip: first and last frame, height of its flight, way through the fist, how far under its axis it strikes, in cm, and whether it is the second of two that look the same, and how short a pole is that comes out of a rolled one, for how many frames, its foot, and whether it lies along X and not along Z", "static const FHataAnimHeld GHataAnimHeld[] = {"]
    for key, w in sorted(data["weapons"].items()):
        style, slot = key.split(":")
        x, y, z, qx, qy, qz, qw = w["at"]
        more = ", FVector(%.3f)" % w["scale"] if w.get("scale", 1.0) != 1.0 else ""
        when = ", %d, %d, %.1ff, %.1ff" % (*w["span"], w["hop"] * 100, w["run"] * 100) if "span" in w else ""
        if w.get("which"):
            when = (when or ", -1, -1, 0.0f, 0.0f") + ", %.1ff, 1" % (w.get("under", 0.0) * 100)
        elif w.get("under"):
            when += ", %.1ff" % (w["under"] * 100)
        if w.get("grows"):
            when += "" if w.get("which") else ", 0" if w.get("under") else ", 0.0f, 0"
            when += ", %.3ff, %d, %.1ff" % (w["grows"][0], w["grows"][1], w["grows"][2] * 100) + (", true" if w["grows"][3:] == ["x"] else "")
        lines.append('\t{TEXT("%s"), %s, TEXT("%s"), TEXT("%s"), %.1ff, %.1ff, FTransform(FQuat(%.5f, %.5f, %.5f, %.5f), FVector(%.4f, %.4f, %.4f)%s)%s},'
                     % (style, "true" if slot == "off" or w.get("off") else "false", w["mesh"], w["bone"], w["tip"] * 100, w["grip"] * 100, qx, qy, qz, qw, x, y, z, more, when))
    lines += ["};", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--blender", default=os.environ.get("BLENDER", "/Applications/Blender.app/Contents/MacOS/Blender"))
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--check", action="store_true", help="measure only, write nothing")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="hata_anim_") as folder:
        jobs = [subprocess.Popen([args.blender, "-b", "--factory-startup", "--python-exit-code", "1", "--python", __file__, "--", "--shard", str(i), str(args.jobs), folder],
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True) for i in range(args.jobs)]
        for job in jobs:
            text = job.communicate()[0]
            if job.returncode:
                sys.exit(text[-3000:])
        data = {"clips": {}, "weapons": {}}
        for i in range(args.jobs):
            part = json.loads((Path(folder) / f"shard{i}.json").read_text())
            data["clips"].update(part["clips"])
            data["weapons"].update(part["weapons"])
            data.update({k: part[k] for k in ("bones", "rest", "missing")})
        data["weapons"] = dict(sorted(data["weapons"].items()))
        packs = {}
        for name in sorted(data["clips"]):
            c = data["clips"][name]
            pack = packs.setdefault(c["style"], bytearray())
            c["offset"] = len(pack)
            pack += (Path(folder) / (name + ".raw")).read_bytes()
    found = problems(data)
    for line in found:
        print("PROBLEM", line)
    for name, c in sorted(data["clips"].items()):
        if "blade" in c or "strike" in c:
            print("BLADE %-24s meets at %5.2f of %d..%d  %s" % (name, c["meet"], c["startup"], c["startup"] + c["active"], c.get("blade") or c.get("strike")))
    if not args.check:
        OUT.mkdir(parents=True, exist_ok=True)
        for style, pack in packs.items():
            (OUT / (style + ".clips")).write_bytes(zlib.compress(bytes(pack), 9))
        head = {"note": "Generated by SourceArt/scripts/anim_build.py", "skeleton": "SK_Sakichi_A", "bones": data["bones"], "rest": data["rest"], "weapons": data["weapons"]}
        rows = ",\n".join("  %s: %s" % (json.dumps(k), json.dumps(v)) for k, v in sorted(data["clips"].items()))
        body = json.dumps(head, indent=1)[:-2]
        (OUT / "clips.json").write_text(body + ',\n "clips": {\n' + rows + "\n }\n}\n", encoding="utf-8")
        TABLE.write_text(table(data), encoding="utf-8")
    worst = max(c["slide"] for n, c in data["clips"].items() if "_death_" not in n)
    print("%d clips, %d frames, worst slide of a planted foot %.1f mm" % (len(data["clips"]), sum(c["frames"] + 1 for c in data["clips"].values()), worst * 1000))
    print("HATA_ANIM_BUILD %s" % ("FAIL, %d problems" % len(found) if found else "PASS"))
    return 1 if found else 0


if __name__ == "__main__":
    if "--shard" in sys.argv:
        at = sys.argv.index("--shard")
        shard(int(sys.argv[at + 1]), int(sys.argv[at + 2]), sys.argv[at + 3])
    else:
        sys.exit(main())
