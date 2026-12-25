"""What every stance is written with: a body at rest, and ways to turn, move and shift a whole pose."""
import math

from mathutils import Quaternion, Vector

from anim_keys import sphere as S
from anim_rig import direction, rotation


UP = Vector((0, 0, 1))
# The sheath in the belt, as anim_build.py writes it: where it points, where the edge faces, where its mouth is on the standing man.
WORN = ((-0.86, 0.13, -0.42), (0.0, 0.0, 1.0), (0.14, 0.125, 0.97))
ALONG, MOUTH = Vector(WORN[0]).normalized(), Vector(WORN[2])
# Of the skeleton at rest: the hips, the three joints of the back, and the middle between the shoulders (Rig.p).
HIPS, BACKBONE, SHOULDERS = Vector((-0.0027, 0, 0.874)), [Vector(v) for v in ((-0.0329, 0, 0.9554), (-0.0251, 0, 1.0179), (-0.0338, 0, 1.0722))], Vector((0.0111, 0, 1.2988))


def angles_of(v, near=(0.0, 0.0)):
    """Azimuth and elevation of v, written the way that is closest to `near`. Elevations beyond 90 lean over backwards, so that
    a weapon can go straight over the head without spinning round."""
    az = math.degrees(math.atan2(v.y, v.x))
    el = math.degrees(math.asin(max(-1.0, min(1.0, v.z / max(v.length, 1e-6)))))
    ways = [(a + 360.0 * round((near[0] - a) / 360.0), e) for a, e in ((az, el), (az + 180.0, 180.0 - el), (az + 180.0, -180.0 - el))]
    return min(ways, key=lambda w: abs(w[0] - near[0]) + abs(w[1] - near[1]))


def over(f, u):
    """A hand above the head, on the way from front to back."""
    return (0.0, math.degrees(math.atan2(u, f)), math.hypot(f, u))


def tied(pose, ch, keep=0.0, **changes):
    """The same pose with the chest turned to `ch`: hands and weapons ride along, except for the share `keep`."""
    delta = rotation(*ch) @ rotation(*pose["ch"]).inverted()
    if keep:
        delta = delta.slerp(rotation(0), keep)
    result = dict(pose, ch=ch)
    for name in ("rh", "lh"):
        v = delta @ (direction(pose[name][0], pose[name][1]) * pose[name][2])
        result[name] = angles_of(v, pose[name][:2]) + (pose[name][2],)
    for name in ("wd", "ld"):
        result[name] = angles_of(delta @ direction(*pose[name]), pose[name])
    for name in ("edge", "le"):
        if pose.get(name):
            result[name] = tuple(delta @ Vector(pose[name]))
    result.update(changes)
    return result


def turned(pose, degrees, f=0.0, l=0.0):
    """The same pose, turned to the left as a whole and set down somewhere else."""
    turn, result = rotation(degrees), dict(pose)
    here = lambda x, y: tuple((turn @ Vector((x, y, 0.0))).xy)
    for name in ("pel", "fl", "fr"):
        v, spot = pose[name], here(*pose[name][:2])
        result[name] = (spot[0] + f, spot[1] + l) + ((v[2],) if name == "pel" else (v[2] + degrees,) + tuple(v[3:]))
    for name in ("pelr", "ch", "hd", "rh", "wd", "lh", "ld"):
        result[name] = (pose[name][0] + degrees,) + tuple(pose[name][1:])
    for name in ("edge", "le", "kd", "kf", "pl", "pr"):
        if pose.get(name):
            result[name] = tuple(turn @ Vector(pose[name]))
    return result


def moved(pose, f=0.0, l=0.0, u=0.0, feet=True, **changes):
    """The same pose standing somewhere else."""
    p = pose["pel"]
    result = dict(pose, pel=(p[0] + f, p[1] + l, p[2] + u))
    if pose.get("ob"):
        result["ob"] = (pose["ob"][0] + f, pose["ob"][1] + l, pose["ob"][2])
    if feet:
        for name in ("fl", "fr"):
            v = pose[name]
            result[name] = (v[0] + f, v[1] + l) + tuple(v[2:])
    result.update(changes)
    return result


def feet_back(pose, by):
    """The feet of somebody who kneels, further behind him. Those of KNEEL stand under him, and his knees hang a hand's breadth over the floor; 10 cm back they are down."""
    return {k: (pose[k][0] - by,) + tuple(pose[k][1:]) for k in ("fl", "fr")}


def shoulders(pose):
    """The middle between the shoulders, from where the hands are measured, as anim_rig.solve has it."""
    hips, chest, at = rotation(*pose["pelr"]), rotation(*pose["ch"]), HIPS + Vector(pose["pel"])
    chain = [HIPS] + BACKBONE + [SHOULDERS]
    for share, a, b in zip((0.0, 0.30, 0.65, 1.0), chain, chain[1:]):
        at = at + hips.slerp(chest, share) @ (b - a)
    return at


def belted(pose, out=0.0, roll=0.0, back=0.0):
    """(pivot, direction, edge) of a sword that is `out` metres out of the sheath, its edge rolled outwards by `roll` degrees from where it rests.
    `back`: how far the sheath has been pushed back through the belt."""
    hips = rotation(*pose["pelr"])
    along = hips @ ALONG
    place = HIPS + Vector(pose["pel"]) + hips @ (MOUTH - HIPS)
    return place - along * (out - back), along, Quaternion(along, math.radians(roll)) @ (hips @ UP)


def on_sheath(pose, back=0.0, **more):
    """The left hand on the mouth of the sheath, the thumb towards the guard."""
    place, along, _ = belted(pose, 0.0, 0.0, back)
    return dict(pose, lh=S(*(place + along * 0.055 + Vector((0.0, 0.012, 0.004)) - shoulders(pose))), ld=angles_of(UP * 0.12 - along), lo=0.30, el=6.0, **more)


def sheathed(pose):
    """What the control "bl" says, as the other controls of the left arm."""
    share = min(max(pose.get("bl", 0.0), 0.0), 1.0)
    if share == 0.0:
        return pose
    held, hand = on_sheath(pose), lambda p: direction(*p["lh"][:2]) * p["lh"][2]
    place, way = hand(pose).lerp(hand(held), share), direction(*pose["ld"]).lerp(direction(*held["ld"]), share)
    mix = lambda name: pose.get(name, 0.0) + (held[name] - pose.get(name, 0.0)) * share
    return dict(pose, lh=angles_of(place) + (place.length,), ld=angles_of(way), lo=mix("lo"), el=mix("el"))


class Style:
    """`thing` is what leads its hands instead of lying in one of them (anim_rig.py), `lead` the hand it is fixed to in the game.
    `walk` and `run` are how the arms carry it on the move, `arms` how much they swing, `lean` how far he leans into it; without `stalks`
    he has no steps of his own behind a guard. `worn` is what hangs on his body: (weapon, bone, where it points, where its -Z faces,
    where its pivot is on the standing character). `drag(pose, phase, kind)` moves what leads the hands along with a stride, and `own` are
    the common clips that the stance writes itself. `unwinds`: no clip of it may spend its time with a forearm a whole turn round (the
    first stances were judged without this rule, and stay as they are). `leap`: what of the stance is held otherwise in the air of a dodge,
    `knee` the same for the time on one knee. `falls` says how he falls dead where that is his own: {"back" or "front": {control: [(frame, value), ...]}}
    takes the place of the common keys of that control. "lifts" in it: the feet step on the way down and do not slide.
    "rises": keys that come on top of the common ones of the time on one knee.
    `mirror`: somebody stands in it the other way round, so every clip of it exists a second time as <name>_m (anim_bake.mirrored)."""

    def __init__(self, name, main, off, ready, idle, guard, brace=None, relax=None, base=None, thing=None, lead="l", walk=None, run=None, arms=1.0, lean=1.0, stalks=None, worn=(), drag=None, own=(), unwinds=False, leap=None, mirror=False, knee=None, falls=None):
        self.name, self.main, self.off, self.ready, self.idle, self.guard, self.brace, self.base = name, main, off, ready, idle, guard, brace, base
        self.two_handed = ready.get("lg", 0.0) > 0.5
        self.thing, self.lead, self.walk, self.run, self.arms, self.lean, self.worn = thing, lead, walk, run, arms, lean, worn
        self.drag, self.own, self.unwinds, self.leap, self.mirror = drag, tuple(own), unwinds, leap or {}, mirror
        self.knee, self.falls = knee or {}, falls or {}
        self.stalks = name not in ("bow", "charger", "gonzo") if stalks is None else stalks


BODY = {"pel": (0, 0, -0.06), "pelr": (0, 3, 0), "ch": (0, 4, 0), "hd": (0, 0, 0), "fl": (0.02, 0.115, 8, 0, 0), "fr": (-0.02, -0.115, -8, 0, 0),
        "rh": S(0.06, -0.27, -0.48), "wd": (0, 20), "lh": S(0.06, 0.27, -0.48), "ld": (0, 20), "lg": 0.0, "at": 0.4, "er": 0.0, "el": 0.0, "lo": 0.0, "ro": 0.0}


def shifted(pose, **offsets):
    """Adds to single controls: shifted(READY, ch=(0, 3, 0)) leans the chest 3 degrees further and lets the hands ride along."""
    result = dict(pose)
    if "ch" in offsets:
        result = tied(pose, tuple(a + b for a, b in zip(pose["ch"], offsets.pop("ch"))))
    for name, delta in offsets.items():
        value = result[name]
        result[name] = tuple(a + b for a, b in zip(value, delta)) if isinstance(value, tuple) else value + delta
    return result
