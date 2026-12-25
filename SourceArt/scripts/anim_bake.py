"""Solves clips frame by frame and measures them: planted feet, reach, wrists, and whether the blade is where the core hits."""
import copy
import math
from pathlib import Path
from statistics import median

import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

import anim_gait
import anim_hub
import anim_moves
import anim_styles
from anim_keys import OWN
from anim_pose import sheathed
from anim_rig import SWINGS, TO_BLENDER, Rig, rolled, smooth

ROOT = Path(__file__).resolve().parents[2]
STYLES = dict(anim_styles.STYLES, hub=anim_hub.HUB)
# The engine turns every joint evenly between two frames. When a fist rolls over between them, elbow and forearm turn far and only
# cancel out in the frames themselves: half way the weapon is somewhere else. Metres by which its tip may stray before the clip
# is solved as a whole, and the step in which the roll of the fist is searched, in degrees.
STRAY, ROLL_STEP = 0.16, 10
# Metres that an elbow or a knee may move in one frame more than in the frames around it, against the line from shoulder to hand or from
# hip to foot, before an arm of the later stances is solved as a whole too. The first ones were judged without this.
JOLT = 0.09
PLANT_HEIGHT, PLANT_SPEED = 0.012, 0.25        # metres and metres per second below which a foot counts as standing


def load_rig(meshes=False):
    """Imports the character. Without `meshes` only the skeleton stays in the scene."""
    before = set(bpy.data.objects)
    bpy.ops.wm.fbx_import(filepath=str(ROOT / "SourceArt" / "fbx" / "SK_Sakichi_A.fbx"), import_colors="LINEAR")
    new = [o for o in bpy.data.objects if o not in before]
    armature = next(o for o in new if o.type == "ARMATURE")
    if not meshes:
        for o in new:
            if o is not armature:
                bpy.data.objects.remove(o)
    bpy.context.view_layer.update()
    return armature


def all_clips():
    for clip in written():
        if clip.mirror != "only":
            yield clip
        if clip.mirror or (clip.mirror is None and STYLES[clip.style].mirror):
            yield reverse(clip)


def written():
    for style in anim_styles.STYLES.values():
        yield from anim_styles.common(style)
        yield from anim_gait.gaits(style)
    yield from anim_moves.all_moves()
    yield from anim_hub.clips()


# --- The other way round -----------------------------------------------------------------------------------------------------

FLIPPED, HANDS, AWAY = "_m", {"main": "off", "off": "main"}, {"l": "r", "r": "l", "fl": "fr", "fr": "fl", "bl": "br", "br": "bl", "left": "right", "right": "left"}


def other_side(name):
    """hand_l is hand_r in a mirror; what lies in the middle stays."""
    return name[:-1] + AWAY[name[-1]] if name[-2:] in ("_l", "_r") else name


def reverse(clip):
    """The clip for somebody who stands the other way round. A step or a dodge to the left becomes one to the right, and is called so; a
    stride begins half a round later, because in every gait frame 0 is the contact of the left foot."""
    out = copy.copy(clip)
    out.source, way = clip, clip.name.rsplit("_", 1)
    # ("twin_fill" ends in no direction: only what goes somewhere is named after where it goes.)
    out.name = clip.name if clip.mirror == "only" else (way[0] + "_" + AWAY.get(way[1], way[1]) if clip.speed or "_dodge_" in clip.name else clip.name) + FLIPPED
    if clip.speed:
        out.source = copy.copy(clip)
        out.source.at = lambda t: clip.at((t + clip.frames / 2) % clip.frames)
    out.move = clip.move or ("move_" + clip.name if clip.startup or clip.active else None)            # its own name no longer says it
    out.travel = lambda t: (clip.travel(t)[0], -clip.travel(t)[1])
    if clip.strikes:
        kind, *where = clip.strikes
        out.strikes = (HANDS.get(kind, kind),) + tuple(AWAY.get(v, v) if isinstance(v, str) else v for v in where)
    out.main, out.off, out.shows = clip.off, clip.main, [flip_row(row) for row in clip.shows]
    return out


def flip_row(row):
    out = copy.copy(row)
    out.slot, out.bone = HANDS.get(row.slot, row.slot), other_side(row.bone)
    if row.worn:
        out.worn = tuple((f, -l, u) for f, l, u in row.worn)
    return out


def mirrored(rig, clip):
    """Bakes `clip.source` and turns every frame round. The two sides of the skeleton are alike at rest, so a bone's turn from its rest is that of
    its counterpart, seen in a mirror that stands between them; a sword is alike on both sides too, and so are its places in the two hands."""
    was, out, style = bake(rig, clip.source), Baked(clip, STYLES[clip.style]), STYLES[clip.style]
    if was.thing or style.main is not style.off:
        raise ValueError("%s: only what holds the same in both hands can be turned round" % clip.name)
    across = lambda v: Vector((v.x, -v.y, v.z))
    out.turns = [{other_side(b): Quaternion((q.w, -q.x, q.y, -q.z)) for b, q in frame.items()} for frame in was.turns]
    out.places = [{other_side(b): across(p) for b, p in frame.items()} for frame in was.places]
    out.weapons = [{HANDS.get(k, k): v if k == "gap" else tuple(across(p) for p in v) for k, v in frame.items()} for frame in was.weapons]
    out.poses, out.capsule = was.poses, [(f, -l) for f, l in was.capsule]
    out.rows = [flip_row(row) for row in was.rows] if was.rows is not None else None
    out.contacts, out.slide, out.notes, out.rolls = {AWAY[s]: spans for s, spans in was.contacts.items()}, was.slide, dict(was.notes), {AWAY[s]: v for s, v in was.rolls.items()}
    return out


class Shown:
    """One thing that is seen on a bone from one frame to another. `slot` is what the solver calls it ("main", "off" or "thing"), and
    its place on the bone is read from the frame `read`, or half way. `hop` is how high it flies between two hands and `run` how far
    it slides through the fist along its own X, in metres; both are done by the last frame. A thing that hangs on the body has no slot
    but a place on the standing character: `worn` = (where +X points, where -Z faces, pivot), and if he has two of the same, `second` tells
    which of them it is, the one that is the left hand's or the other. `grows` = (share, frames, foot): a pole that comes out of a rolled one, which is
    so short in its first frame and whole after so many; with frames below zero it shrinks to that share in its last ones. The foot, in metres along its own
    Z, stays where it is. A fourth entry "x" says that the thing lies along its X, as the bundle of bamboo does."""

    def __init__(self, spec, slot, bone, first=0, last=None, read=None, hop=0.0, run=0.0, worn=None, second=False, grows=None):
        self.grows = grows
        self.spec, self.slot, self.bone, self.first, self.last, self.read, self.hop, self.run, self.worn, self.second = spec, slot, bone, first, last, read, hop, run, worn, second

    def end(self, clip):
        return clip.frames if self.last is None else self.last


def usual(style, main, off, thing):
    """What is seen of a stance: a weapon in each hand, or what leads them, and what hangs on the body."""
    rows = [Shown(spec, slot, bone) for spec, slot, bone in ((main, "main", "hand_r"), (off, "off", "hand_l"), (thing, "thing", f"hand_{style.lead}")) if spec]
    return rows + [Shown(spec, None, bone, worn=(u, under, place)) for spec, bone, u, under, place in style.worn]


class Baked:
    """turns[frame][bone] and places[frame][bone] are relative to the capsule, in the solver's space. `rows` is what is seen in this
    clip, or None while that is just what its stance shows."""

    def __init__(self, clip, style):
        self.clip, self.style = clip, style
        self.main, self.off, self.thing = (style_has if has is OWN else has for has, style_has in ((clip.main, style.main), (clip.off, style.off), (clip.thing, style.thing)))
        self.rows = None
        if clip.shows or not all(has is OWN for has in (clip.main, clip.off, clip.thing)):
            told = {row.spec.asset for row in clip.shows}
            self.rows = [row for row in usual(style, self.main, self.off, self.thing) if row.spec.asset not in told] + clip.shows
        self.turns, self.places, self.weapons, self.poses, self.capsule = [], [], [], [], []
        self.notes = {}


def bake(rig, clip):
    if clip.source:
        return mirrored(rig, clip)
    style = STYLES[clip.style]
    rig.reset()
    rig.even = style.unwinds or clip.even
    result = Baked(clip, style)
    poses = [clip.at(float(t)) for t in range(clip.frames + 1)]
    # Lift heels and lower the hips wherever a leg would have to stretch, and spread each correction over the frames around it.
    needs = np.array([rig.hip_room(p) for p in poses])
    if needs.max() > 0:
        n, reach = len(needs), max(3, round(5 * clip.fps / 60))
        pick = (lambda i: i % clip.frames) if clip.loop else (lambda i: min(max(i, 0), n - 1))
        wide = np.array([np.max([needs[pick(i + k)] * (1 - abs(k) / (reach + 1.0)) for k in range(-reach, reach + 1)], axis=0) for i in range(n)])
        for p, (left, right, down) in zip(poses, wide):
            p["pel"] = (p["pel"][0], p["pel"][1], p["pel"][2] - float(down))
            for name, more in (("fl", left), ("fr", right)):
                f, l, yaw, pitch, up = p[name]
                if up < 0.02 and pitch >= 0:
                    p[name] = (f, l, yaw, pitch + float(more), up)
    poses = [sheathed(p) for p in poses]
    result.notes["drop"], result.notes["heel"] = float(needs[:, 2].max()), float(needs[:, :2].max())
    solve_all(rig, result, poses)
    result.notes["stray"] = max(stray(rig, result, side) for side in "rl")
    for side in "rl":
        jolted = jolt(result, f"lowerarm_{side}")[0] if rig.even else 0.0
        if stray(rig, result, side) > STRAY or jolted > JOLT:
            before = result.notes["stray"], result.notes["wrist"]
            path, tries = steady(rig, result, poses, side), []

            def worth():
                more = 2.0 * jolt(result, f"lowerarm_{side}")[0] / JOLT + max(result.notes["off"] - 0.02, 0.0) / 0.003 + max(result.notes["wrist"] - 100.0, 0.0) / 5.0 if rig.even else 0.0
                return stray(rig, result, side) / STRAY + max(result.notes["wrist"] - 85.0, 0.0) / 15.0 + max(result.notes["reach"] - 0.07, 0.0) / 0.01 + more
            plain = worth()
            for soft in (2.0, 1.2, 0.7, 0.0):           # a slow clip wants a smooth roll, a stab of three frames none
                turn_fists(poses, side, path, soft, clip.loop_from)
                solve_all(rig, result, poses)
                tries.append((worth() + 0.3 * (2.0 - soft), soft))
            if rig.even and plain + 0.6 < min(tries)[0]:            # the search made it no better
                for p in poses:
                    p.pop("k" + side, None), p.pop("s" + side, None)
            else:
                turn_fists(poses, side, path, min(tries)[1], clip.loop_from)
            solve_all(rig, result, poses)
            result.notes["stray"] = max(stray(rig, result, s) for s in "rl")
            print("STEADY %-28s %s: strays %.0f cm, was %.0f; wrist %.0f, was %.0f%s" % (clip.name, side, result.notes["stray"] * 100, before[0] * 100, result.notes["wrist"], before[1],
                                                                                       "; elbow jolts %.0f cm, was %.0f" % (jolt(result, f"lowerarm_{side}")[0] * 100, jolted * 100) if rig.even else ""))
    lowest = [min(p.z for which in ("main", "off", "thing") if which in w for p in weapon_line(result, t, which)) for t, w in enumerate(result.weapons) if len(w) > 1]
    result.notes["floor"] = min(lowest) if lowest else 0.0
    if result.thing or result.rows is not None:
        result.notes["drift"] = drift(rig, result)
    result.notes["knee"] = min(p[f"calf_{s}"].z for p in result.places for s in "lr")
    result.notes["jolt"] = max(jolt(result, joint + s)[0] for joint in ("calf_", "lowerarm_") for s in "lr")
    measure_feet(rig, result)
    return result


def solve_all(rig, baked, poses):
    """The roll of a forearm is only known up to whole turns. The first frame takes the near one; if a clip then spends most of its time a
    turn away from rest, it begins again on the other side."""
    rolls = solve_from(rig, baked, poses, {"l": None, "r": None})
    if not baked.style.unwinds:
        return
    begin = {side: rolls[side][0] - 2 * math.pi * round(sum(rolls[side]) / len(rolls[side]) / (2 * math.pi)) for side in "lr"}
    if any(abs(begin[side] - rolls[side][0]) > 1.0 for side in "lr"):
        solve_from(rig, baked, poses, begin)


def solve_from(rig, baked, poses, begin):
    clip, grips, rolls = baked.clip, [], {"l": [], "r": []}
    rig.reset()
    rig.twist.update(begin)
    baked.turns, baked.places, baked.weapons, baked.poses, baked.capsule = [], [], [], [], []
    if clip.loop:                                       # settle the forearm twist before the frames that count
        for p in poses[-6:-1]:
            rig.solve(p, baked.main, baked.off, baked.thing)
    for t, p in enumerate(poses):
        out, pos, weapons = rig.solve(p, baked.main, baked.off, baked.thing)
        for side in "lr":
            rolls[side].append(rig.twist[side])
        travel = clip.travel(float(t))
        shift = Vector((-travel[0], -travel[1], 0.0))
        baked.capsule.append(travel)
        baked.turns.append(out)
        baked.places.append({k: v + shift for k, v in pos.items()})
        baked.weapons.append({k: ((v[0] + shift, v[1], v[2]) if k != "gap" else v) for k, v in weapons.items()})
        baked.poses.append(p)
        grips.append(weapons["gap"])
    baked.notes.update(rig.notes, gap=max(grips))
    baked.rolls = rolls
    return rolls


def arm_line(rig, side):
    chain = [f"hand_{side}"]
    while rig.parent[chain[0]]:
        chain.insert(0, rig.parent[chain[0]])
    return chain


def stray(rig, baked, side):
    """How far the weapon in this hand, or the hand or the elbow itself, is from its way half way between two frames, at worst, in metres."""
    chain, worst = arm_line(rig, side), 0.0
    slot, spec = ("main", baked.main) if side == "r" else ("off", baked.off)
    held = [row for row in baked.rows or () if row.slot == slot and row.bone == chain[-1]]
    for t in range(len(baked.turns) - 1):
        (a, pa), (b, pb) = ((baked.turns[k], baked.places[k]) for k in (t, t + 1))
        turn = a[chain[0]].slerp(b[chain[0]], 0.5)
        place = (pa[chain[0]] + pb[chain[0]]) / 2
        for over, bone in zip(chain, chain[1:]):
            place = place + turn @ (rig.p[bone] - rig.p[over])
            turn = turn @ (a[over].inverted() @ a[bone]).slerp(b[over].inverted() @ b[bone], 0.5)
            if bone in chain[-2:]:                                              # an elbow is less in the eye than a hand
                worst = max(worst, (place - (pa[bone] + pb[bone]) / 2).length * (1.0 if bone == chain[-1] else 0.8))
        if spec and slot in baked.weapons[t] and slot in baked.weapons[t + 1] and (not baked.rows or any(row.first <= t < row.end(baked.clip) for row in held)):
            (ga, ua, _), (gb, ub, _) = baked.weapons[t][slot], baked.weapons[t + 1][slot]
            hand = a[chain[-1]].inverted()
            grip = place + turn @ (hand @ (ga - pa[chain[-1]]))
            half = ua.slerp(ub, 0.5) if ua.dot(ub) > -0.99 else ua
            for along in (spec.tip, spec.butt):
                worst = max(worst, (grip + turn @ (hand @ ua) * along - (ga + gb) / 2 - half * along).length)
    return worst


ENDS = {"calf": ("thigh", "foot"), "lowerarm": ("upperarm", "hand")}


def jolt(baked, joint):
    """(metres, frame) of the worst jerk of a knee or an elbow: how much further it moves in one frame than in those around it. Counted from
    the middle between the two ends of the limb, or every quick step and every stroke would be one."""
    over, under = (f"{end}_{joint[-1]}" for end in ENDS[joint[:-2]])
    away = [p[joint] - (p[over] + p[under]) / 2 for p in baked.places]
    moves = [(b - a).length for a, b in zip(away, away[1:])]
    return max((move - median(moves[max(t - 3, 0):t + 4]), t + 1) for t, move in enumerate(moves))


def falls(clip):
    """Whoever ends on the ground has no stance to come back to, and his fists may turn as they like there."""
    return "_death_" in clip.name or clip.lies


def edge_off(baked):
    """Degrees between the way that the blade cuts and the way its edge faces, at worst in the ticks of the blow: 0 is a clean cut, 90 the flat and
    180 the back. Seen from the man himself, for what carries him along is no cut; where the blade hardly moves there is nothing to measure."""
    first, worst = int(baked.clip.startup), 0.0
    for t in range(first, first + int(baked.clip.active)):
        (grip, u, edge), (grip2, u2, edge2) = baked.weapons[t]["main"], baked.weapons[t + 1]["main"]
        along = (u + u2).normalized()
        way = grip2 + u2 * baked.main.tip * 0.7 - grip - u * baked.main.tip * 0.7
        way -= along * way.dot(along)
        if way.length > 0.06:
            worst = max(worst, math.degrees(way.angle((edge + edge2).normalized())))
    return worst


def tied_down(baked, p, side):
    """A fist that may not roll in this pose: what it carries has an upper side, or the left one lies on a thing that has (the right one is
    told by the solver itself then). Whoever falls dead lets it turn as it likes."""
    spec = baked.main if side == "r" else baked.off
    if spec and spec.level:
        return not falls(baked.clip)
    return side == "l" and p.get("lg", 0.0) > 0.0 and (baked.thing is not None and bool(p.get("ob")) or bool(baked.main) and baked.main.level)


def steady(rig, baked, poses, side):
    """Chooses for every frame where the knuckles of one fist point around the shaft and how far the elbow swings, so that the
    joints of the arm move as little as possible through the whole clip without a broken wrist. Returns the marks from which
    the roll counts, the rolls and the swings, in degrees, which frames may not move, and in which only the elbow may."""
    clip, last = baked.clip, len(poses) - 1
    strikes = range(int(clip.startup) - 2, int(clip.startup + clip.active) + 2) if clip.keen and side == "r" else ()
    tied = [t in strikes or (rig.even and tied_down(baked, p, side)) for t, p in enumerate(poses)]
    spec = baked.main if side == "r" else baked.off
    sharp = bool(spec) and spec.asset in ("SM_Katana_A", "SM_Sickle_A")
    chain = [f"clavicle_{side}", f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}"]
    states = [(roll, swing[0]) for roll in range(0, 360, ROLL_STEP) for swing in SWINGS]
    rig.reset()
    marks, plain, costs, joints, mark, along = [], [], [], [], None, None
    for t, p in enumerate(poses):
        out, _, _ = rig.solve(p, baked.main, baked.off, baked.thing)
        u, knuckle, swung = rig.fist[side][3], rig.knuckle[side], rig.swung[side]
        # A mark on the shaft that is carried along without rolling: angles from it mean the same in every frame.
        mark = rig._knuckles(u, knuckle if mark is None else along.rotation_difference(u) @ mark)
        along = u.copy()
        here = math.degrees(math.atan2(mark.cross(knuckle).dot(u), mark.dot(knuckle)))
        marks.append((mark, along))
        plain.append((here, swung))
        cuts = bool(clip.startup) and clip.startup - 4 <= t <= clip.startup + clip.active
        fixed = t == 0 or (t == last and not falls(clip))             # clips join in the same pose
        row, quats = [], []
        for roll, swing in states:
            turns, wrist, twist, high, miss = rig.turn_fist(side, Quaternion(u, math.radians(roll)) @ mark, swing)
            away = abs((roll - here + 180) % 360 - 180)
            cost = (max(wrist - 45.0, 0.0) / 18.0) ** 2 + (max(abs(twist) - 80.0, 0.0) / 22.0) ** 2 + (swing / 45.0) ** 2 + (high / 0.05) ** 2
            cost += (max(wrist - 95.0, 0.0) / 4.0) ** 2 + (max(miss - 0.02, 0.0) / 0.006) ** 2          # near the limits of anim_build.py
            cost += (away / (22.0 if sharp and cuts else 60.0 if sharp else 150.0)) ** 2
            if fixed:
                cost += (away / 4.0) ** 2 + ((swing - swung) / 5.0) ** 2
            elif tied[t]:
                cost += (away / 4.0) ** 2
            row.append(cost)
            local = [out[chain[0]]] + [turns[b] for b in chain[1:]]
            quats.append([list(local[i].inverted() @ local[i + 1]) for i in range(3)])
        costs.append(row)
        joints.append(quats)
    costs, joints = np.array(costs), np.array(joints)                           # [frame, state] and [frame, state, joint, wxyz]
    best, came = costs[0].copy(), []
    for t in range(1, last + 1):                                                # one long way costs far more than many short ones
        total = np.repeat(best[:, None], len(states), axis=1)
        for joint in range(3):
            total += (np.degrees(2 * np.arccos(np.abs(joints[t - 1, :, joint] @ joints[t, :, joint].T).clip(0.0, 1.0))) / 9.0) ** 4
        came.append(total.argmin(axis=0))
        best = total.min(axis=0) + costs[t]
    path = [int(best.argmin())]
    for back in reversed(came):
        path.append(int(back[path[-1]]))
    path = [states[k] for k in reversed(path)]
    rolls, swings = np.degrees(np.unwrap(np.radians([float(r) for r, _ in path]))), np.array([float(s) for _, s in path])
    for t in (0, last):
        if t == 0 or not falls(clip):
            rolls[t], swings[t] = plain[t][0] + 360 * round((rolls[t] - plain[t][0]) / 360), plain[t][1]
    for t in range(1, last):
        if tied[t]:
            rolls[t] = plain[t][0] + 360 * round((rolls[t] - plain[t][0]) / 360)
    return marks, rolls, swings, (True, not falls(clip)), tied


def turn_fists(poses, side, path, soft, again=None):
    """Writes the controls "kr" and "sr" (or "kl" and "sl"), smoothed over about `soft` frames. `again` is the frame the last one goes on from."""
    marks, rolls, swings, still, tied = path
    last, reach = len(poses) - 1, np.arange(-6, 7)
    weights = np.exp(-0.5 * (reach / max(soft, 0.05)) ** 2)
    for t, p in enumerate(poses):
        kept = min(t if still[0] else 3, last - t if still[1] else 3, 3) / 3.0
        near = np.clip(t + reach, 0, last)
        roll, swing = (float(v[t] * (1 - kept) + (v[near] * weights).sum() / weights.sum() * kept) for v in (rolls, swings))
        mark, u = marks[t]
        if any(tied):                                       # the roll comes to that of the frames in which it is given
            free = min([abs(t - k) for k in range(max(t - 3, 0), min(t + 4, last + 1)) if tied[k]], default=3) / 3.0
            roll = rolls[t] * (1 - free) + roll * free
        p["k" + side], p["s" + side] = tuple(Quaternion(u, math.radians(roll)) @ mark), swing
    if again is not None:                                                           # a clip that rests there may end as it goes on
        steps = min(last - again, 12)
        for t in range(last - steps, last + 1):
            share, p, q = (t - last + steps) / steps, poses[t], poses[again]
            p["k" + side], p["s" + side] = tuple(Vector(p["k" + side]).lerp(Vector(q["k" + side]), share)), p["s" + side] + (q["s" + side] - p["s" + side]) * share


def ground(rig, baked, t, side):
    """Lowest contact point of a foot on the ground and its height: the ball while the heel lifts, the heel while the toes lift."""
    turn, place = baked.turns[t][f"foot_{side}"], baked.places[t][f"foot_{side}"]
    ankle, ball = rig.p[f"foot_{side}"], rig.p[f"ball_{side}"]
    points = [place + turn @ (Vector((ball.x, ball.y, 0)) - ankle), place + turn @ (Vector((ankle.x - 0.045, ankle.y, 0)) - ankle)]
    return min(points, key=lambda p: p.z)


def measure_feet(rig, baked):
    """Contacts as [first, last] frames per foot, and how far each planted foot creeps over the ground."""
    clip, n = baked.clip, baked.clip.frames
    baked.contacts, baked.slide = {"l": [], "r": []}, 0.0
    way = Vector((0, 0, 0))
    if clip.speed:
        a = math.radians(anim_gait.WAYS.get(clip.name.rsplit("_", 1)[1], 0))
        way = Vector((math.cos(a), math.sin(a), 0)) * clip.speed / clip.fps
    for side in "lr":
        spots = []
        for t in range(n + 1):
            p = ground(rig, baked, t, side)
            c = baked.capsule[t]
            spots.append(Vector((p.x + c[0], p.y + c[1], p.z)) + way * t)
        flat = []
        for t in range(n + 1):
            a, b = spots[max(t - 1, 0)], spots[min(t + 1, n)]
            moved = (Vector((b.x - a.x, b.y - a.y, 0)).length) / max(min(t + 1, n) - max(t - 1, 0), 1) * clip.fps
            flat.append(spots[t].z < PLANT_HEIGHT and moved < PLANT_SPEED)
        first = None
        for t in range(n + 2):
            on = t <= n and flat[t]
            if on and first is None:
                first = t
            if not on and first is not None:
                if t - first >= 2:
                    baked.contacts[side].append([first, t - 1])
                    xs = spots[first:t]
                    baked.slide = max(baked.slide, max((Vector((a.x - xs[0].x, a.y - xs[0].y, 0))).length for a in xs))
                first = None


def weapon_line(baked, t, which=None):
    """(grip, tip, butt) of the weapon that does the work."""
    w = baked.weapons[t]
    which = which or ("main" if "main" in w else "off")
    spec = {"main": baked.main, "off": baked.off, "thing": baked.thing}[which]
    grip, u, edge = w[which]
    tip = grip + u * spec.tip * spec.scale
    if spec.asset == "SM_Sickle_A":
        tip = tip + edge * 0.21                        # the hook's point
    return grip, tip, grip + u * spec.butt * spec.scale


# --- What is seen, and on which bone -----------------------------------------------------------------------------------------

GROUND = "root"                       # the bone of a thing that nobody holds: the actor itself, on the ground


def bone_at(baked, t, bone):
    """(turn, place) of a bone in frame t; the ground of a clip that moves the capsule goes back under it."""
    if bone == GROUND:
        return Quaternion(), Vector((-baked.capsule[t][0], -baked.capsule[t][1], 0.0))
    return baked.turns[t][bone], baked.places[t][bone]


def matrix(turn, place):
    return Matrix.Translation(place) @ turn.to_matrix().to_4x4()


def lying(spec, place, u, under):
    """Where the mesh lies, in the solver's space: +X along u, -Z along `under`, the hand `slide` metres along it. A bow is told apart:
    its arrows leave along the knuckles, and its upper limb points up."""
    under = (under - u * under.dot(u)).normalized()
    x, z = (under, u) if spec.asset == "SM_Bow_A" else (rolled(under, u, spec.up), u) if spec.up is not None else (u, -under)
    return Matrix.Translation(place - u * spec.slide * spec.scale) @ Matrix((x, z.cross(x), z)).transposed().to_4x4()


def seat(rig, baked, row, t=None):
    """The place of a row's mesh on its bone, as the solver has it in frame t."""
    if row.worn:
        u, under, place = (Vector(v) for v in row.worn)
        return Matrix.Translation(rig.p.get(row.bone, Vector())).inverted() @ lying(row.spec, place, u.normalized(), under)      # nothing: the ground
    if t is None:
        last = row.end(baked.clip)
        t = row.read if row.read is not None else (row.first + last) // 2 if row.last is not None or row.first else 0
    return matrix(*bone_at(baked, t, row.bone)).inverted() @ lying(row.spec, *baked.weapons[t][row.slot])


def seen(rig, baked, rows, seats, t):
    """[(row, where its mesh is)] in frame t: just what the game shows, which knows the seats and nothing of the solver."""
    return [(row, hung(baked, row, sits, t)) for row, sits in zip(rows, seats) if row.first <= t <= row.end(baked.clip)]


def hung(baked, row, sits, t):
    m = matrix(*bone_at(baked, t, row.bone)) @ sits
    if row.hop or row.run:
        s = min((t - row.first) / max(row.end(baked.clip) - row.first, 1), 1.0)
        m = Matrix.Translation((0, 0, 4 * row.hop * s * (1 - s))) @ m @ Matrix.Translation((row.run * s, 0, 0))
    return m


def still(style):
    """The stance itself as a clip of one frame, to read from it how its weapons sit."""
    from anim_keys import Clip
    clip = Clip(style.name + "_still", style.name, frames=1)
    clip.key(t=0, pose=style.ready)
    return clip


def drift(rig, baked):
    """How far a mesh on its bone is from where the solver wants it, at worst, in metres, and how far it jumps from one bone to the next."""
    rows = baked.rows if baked.rows is not None else usual(baked.style, baked.main, baked.off, baked.thing)
    seats, worst, where = [seat(rig, baked, row) for row in rows], 0.0, (0, 0)
    pair = baked.style.main and baked.style.off and baked.style.main.asset == baked.style.off.asset           # then it is not one thing that changes hands

    def apart(row, a, b):
        return max((a @ Vector((x * row.spec.scale, y, 0)) - b @ Vector((x * row.spec.scale, y, 0))).length for x in (row.spec.butt + row.spec.slide, row.spec.tip + row.spec.slide) for y in ((0,) if row.spec.round else (0, 0.03)))
    for row, sits in zip(rows, seats):
        for t in range(row.first, row.end(baked.clip) + 1):
            left = row.bone == GROUND and row.slot in ("main", "off")               # his hand has let go of it, and only the solver thinks it is there
            if row.slot in baked.weapons[t] and not row.hop and not row.run and not left:
                worst, where = max((worst, where), (apart(row, lying(row.spec, *baked.weapons[t][row.slot]), hung(baked, row, sits, t)), (row.first, t)))
        for other, its in zip(rows, seats):
            t = other.first
            if other is not row and other.spec.asset == row.spec.asset and t == row.end(baked.clip) + 1 and (other.slot == row.slot or not pair):
                worst, where = max((worst, where), (apart(row, hung(baked, row, sits, t), hung(baked, other, its, t)), (row.first, t)))
    if worst > 0.03:
        print("DRIFT %s: %.0f cm in frame %d of the row from %d" % (baked.clip.name, worst * 100, where[1], where[0]))
    return worst


def local_pose(rig, baked, t):
    """[(bone, local rotation relative to the parent, local offset)] in the bones' own rest axes, ready for Blender."""
    turns, places = baked.turns[t], baked.places[t]
    out = {}
    for name in rig.names:
        world = (TO_BLENDER.to_quaternion() @ turns[name] @ rig.rest[name][0].to_quaternion())
        out[name] = (world, TO_BLENDER @ places[name])
    return out


def apply_pose(armature, rig, baked, t):
    """Poses the imported armature through matrix_basis, without asking Blender to update between bones."""
    world = local_pose(rig, baked, t)
    scale = armature.matrix_world.to_scale().x
    for name in rig.names:
        bone = armature.data.bones[name]
        q, p = world[name]
        here = Matrix.Translation(p / scale) @ q.to_matrix().to_4x4()
        if bone.parent:
            pq, pp = world[bone.parent.name]
            parent = Matrix.Translation(pp / scale) @ pq.to_matrix().to_4x4()
            rest = bone.parent.matrix_local.inverted() @ bone.matrix_local
            basis = (parent @ rest).inverted() @ here
        else:
            basis = bone.matrix_local.inverted() @ here
        pose = armature.pose.bones[name]
        pose.rotation_mode = "QUATERNION"
        pose.rotation_quaternion = basis.to_quaternion()
        pose.location = basis.translation if not bone.parent else (0, 0, 0)
