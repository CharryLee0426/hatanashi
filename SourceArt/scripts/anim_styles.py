"""The clips that every fighter needs, written once here and dressed in each stance: standing, reeling, falling, dodging.

A stance is a file anim_style_<name>.py beside this one with its weapons, its poses and one STYLE. It is found by its name, so a new
stance changes no shared file; anim_moves_<name>.py holds its attacks in the same way. The game learns about it in
Content/Data/bodies, and it is baked by anim_build.py.
"""
import importlib
import math
from pathlib import Path

from mathutils import Vector

from anim_keys import Clip, sphere as S
from anim_pose import angles_of, moved, shifted
from anim_rig import direction, smooth
from anim_style_bow import BOW

STYLES = {}
for _path in sorted(Path(__file__).resolve().parent.glob("anim_style_*.py")):
    _style = importlib.import_module(_path.stem).STYLE
    if _path.stem != "anim_style_" + _style.name:
        raise ValueError("%s holds the stance %s" % (_path.name, _style.name))
    STYLES[_style.name] = _style


# --- Loops ---------------------------------------------------------------------------------------------------------------

def breathing(name, style, pose, frames, depth, sway, look=0.0):
    """Weight drifts from foot to foot, the chest follows the breath a moment later and the hands follow the chest."""
    clip = Clip(name, style.name, frames=frames, fps=30, loop=True)
    for i in range(8):
        a = 2 * math.pi * i / 8
        breath, slow = math.sin(2 * a), math.sin(a)
        late = math.sin(2 * a - 0.7)
        p = shifted(pose, ch=(1.2 * slow * sway, -depth * 1.6 * late, 0.6 * slow * sway))
        p["pel"] = (pose["pel"][0] + 0.006 * sway * math.cos(a), pose["pel"][1] + 0.011 * sway * slow, pose["pel"][2] + 0.007 * depth * breath)
        p["pelr"] = (pose["pelr"][0] + 0.8 * sway * slow, pose["pelr"][1], pose["pelr"][2] - 0.8 * sway * slow)
        p["hd"] = (pose["hd"][0] + look * math.sin(a + 0.5), pose["hd"][1] - 0.5 * depth * late, pose["hd"][2])
        lift = 0.010 * depth * math.sin(2 * a - 1.1)
        for hand in ("rh", "lh"):
            v = direction(p[hand][0], p[hand][1]) * p[hand][2] + Vector((0, 0, lift))
            p[hand] = angles_of(v, p[hand][:2]) + (v.length,)
        clip.key(u=i / 8, pose=p)
    return clip


def loops(style):
    yield breathing(f"{style.name}_ready", style, style.ready, 80, 1.0, 1.0)
    yield breathing(f"{style.name}_idle", style, style.idle, 120, 0.8, 1.3, look=7.0)
    yield breathing(f"{style.name}_guard", style, style.guard, 72, 0.6, 0.5)
    if style.brace:
        yield breathing(f"{style.name}_brace", style, style.brace, 60, 0.5, 0.25)


# --- Reactions: frame 0 is already the blow, because the game freezes on it ------------------------------------------------

def block_hit(style):
    """The guard is driven back, the knees take it, and the stance is pushed forward again."""
    g = style.guard
    clip = Clip(f"{style.name}_block", style.name, frames=18)
    back = shifted(moved(g, f=-0.085, u=-0.045, feet=False), ch=(-5, -9, 0), hd=(0, 7, 0))
    for hand in ("rh", "lh"):
        v = direction(back[hand][0], back[hand][1]) * back[hand][2] + Vector((-0.085, 0, -0.02))
        back[hand] = angles_of(v, back[hand][:2]) + (v.length,)
    if g.get("ob"):                                          # what stands before him is driven back with him, and leans further
        back = shifted(back, ob=(-0.055, 0, 0.0), od=(0, -3, 0)[:2])
    clip.key(t=0, pose=back)
    clip.key(t=3, pose=shifted(back, pel=(-0.035, 0, -0.02), ch=(0, -3, 0), **({"ob": (-0.02, 0, 0)} if g.get("ob") else {})))
    clip.key(t=10, pose=shifted(g, pel=(0.015, 0, -0.01), ch=(2, 3, 0)))
    clip.key(t=18, pose=g)
    return clip


def stagger(style, from_front=True):
    r = style.ready
    clip = Clip(f"{style.name}_stagger_{'front' if from_front else 'back'}", style.name, frames=24)
    s = -1.0 if from_front else 1.0
    hit = shifted(r, pel=(0.05 * s, 0.02, -0.03), pelr=(6, 4 * s, 3), ch=(16, 24 * s - 6, 8), hd=(14, 30 * s, 14))
    hit = _fling(hit, 0.10, 0.10)
    clip.key(t=0, pose=hit)
    far = shifted(r, pel=(0.17 * s, 0.03, -0.075), pelr=(10, 7 * s, 5), ch=(24, 28 * s - 4, 10), hd=(16, 14 * s, 10))
    clip.key(t=4, **{k: v for k, v in _fling(far, 0.13, 0.16).items() if k not in ("fl", "fr")})
    clip.key(t=11, **{k: v for k, v in shifted(r, pel=(0.13 * s, 0.0, -0.10), ch=(4, 12, 2), hd=(4, 8, 2)).items() if k not in ("fl", "fr")})
    # One foot catches the body, then returns under it.
    name = "fr" if (r["fr"][0] < r["fl"][0]) == from_front else "fl"
    base, other = r[name], "fl" if name == "fr" else "fr"
    clip.key(t=0, **{name: base, other: r[other]})
    clip.key(t=2, **{name: (base[0] + 0.09 * s, base[1] * 1.1, base[2], 16 if from_front else 8, 0.035)})
    clip.key(t=6, **{name: (base[0] + 0.21 * s, base[1] * 1.2, base[2], 0, 0)})
    clip.key(t=14, **{name: (base[0] + 0.21 * s, base[1] * 1.2, base[2], 0, 0)})
    clip.key(t=18, **{name: (base[0] + 0.10 * s, base[1] * 1.1, base[2], 10, 0.035)})
    clip.key(t=23, **{name: base})
    clip.key(t=24, pose=r)
    return clip


def _fling(pose, out, up):
    """Arms thrown outwards; a two-handed grip stays closed and only the weapon is thrown."""
    result = dict(pose)
    for hand, side in (("rh", -1), ("lh", 1)):
        v = direction(pose[hand][0], pose[hand][1]) * pose[hand][2] + Vector((0.02, side * out, up))
        v.length = min(v.length, 0.62)
        result[hand] = angles_of(v, pose[hand][:2]) + (v.length,)
    result["wd"] = (pose["wd"][0] - 16, pose["wd"][1] + 20)
    return result


def broken(style):
    """Posture gone: he drops to one knee behind a hanging weapon, heaves for breath, and gets up only at the very end."""
    r = style.ready
    clip = Clip(f"{style.name}_broken", style.name, frames=120)
    lead, rear = ("fl", "fr") if r["fl"][0] > r["fr"][0] else ("fr", "fl")
    k = 1 if lead == "fl" else -1
    knee = dict(r, pel=(-0.06, 0.0, -0.455), pelr=(-10 * k, 20, 0), ch=(-14 * k, 44, 6 * k), hd=(-6 * k, 48, 8 * k),
                rh=S(0.16, -0.27, -0.44), wd=(-14, -9) if style.name != "peasant" else (10, -30), lg=0.0, lh=S(0.30, 0.20, -0.42), ld=(-60, 5), er=0, el=0, lo=0.5)
    if style.off and style.off is not BOW:
        knee["ld"] = (20, 4)
    knee["edge"] = (0.3, 0, -1) if r.get("edge") else None
    if style.main and (style.main.level or style.name == "fork"):
        knee["rh"] = S(0.20, -0.34, -0.42)                                    # a gun or a fork has a butt behind the hand, and it must pass beside the thigh
    knee.update(style.knee)
    knee[lead] = (0.27, 0.13 * k, 4 * k, 0, 0)
    knee[rear] = (-0.27, -0.12 * k, -14 * k, 58, 0)
    clip.key(t=0, pose=_fling(shifted(r, pel=(-0.07, 0, -0.03), ch=(10, -26, 6), hd=(6, -30, 8)), 0.16, 0.20))
    clip.key(t=6, **{n: v for n, v in _fling(shifted(r, pel=(-0.13, 0, -0.10), ch=(4, -14, 6), hd=(4, -12, 8)), 0.18, 0.10).items() if n not in ("fl", "fr", "lg")})
    clip.key(t=4, **{"lg": r["lg"], lead: r[lead], rear: r[rear]})
    clip.key(t=10, lg=0.0)
    clip.key(t=14, **{rear: (-0.30, -0.13 * k, -20 * k, 40, 0)})
    clip.key(t=16, **{lead: knee[lead]})
    clip.key(t=17, pose=shifted(knee, pel=(0, 0, -0.02), ch=(0, 10, 0), hd=(0, 8, 0)))
    clip.key(t=24, pose=knee)
    for i, t in enumerate((38, 52, 66, 80)):
        clip.key(t=t, pose=shifted(knee, pel=(0, 0, 0.012 if i % 2 == 0 else 0), ch=(1.5 if i % 2 else -1, -5 if i % 2 == 0 else 1, 0), hd=(0, -4 if i % 2 == 0 else 2, 0)))
    clip.key(t=94, pose=shifted(knee, pel=(0.04, 0, 0.03), ch=(0, 4, 0), hd=(0, -34, 0)))
    clip.key(t=106, pel=(0.02, 0, -0.22), pelr=(r["pelr"][0] * 0.6, 14, 0), ch=(r["ch"][0] * 0.5, 30, 0), hd=(0, 8, 0), lg=0.4 if style.two_handed else 0.0, **{lead: r[lead], rear: (r[rear][0], r[rear][1], r[rear][2], 25, 0)})
    clip.key(t=120, pose=r)
    for control, keys in style.falls.get("broken", {}).items():
        clip.keys.pop(control, None)
        for t, value in keys:
            clip.key(t=t, **{control: value})
    for control, keys in style.falls.get("rises", {}).items():
        for t, value in keys:
            clip.key(t=t, **{control: value})
    return clip


def death(style, backwards=True):
    """He is dead before he lands: the knees go first, the weapon arm falls last."""
    r = style.ready
    clip = Clip(f"{style.name}_death_{'back' if backwards else 'front'}", style.name, frames=84)
    if backwards:
        clip.key(t=0, pose=_fling(shifted(r, pel=(-0.07, 0, -0.02), ch=(12, -28, 8), hd=(10, -36, 12)), 0.14, 0.18))
        clip.key(t=7, pel=(-0.17, 0.02, -0.11), pelr=(-6, -10, 4), ch=(8, -20, 10), hd=(10, 4, 16), rh=S(0.20, -0.36, -0.05), wd=(-30, 30), lh=S(0.24, 0.34, 0.02), ld=(20, 10), lg=r["lg"] * (0.5 if style.main and style.main.level else 1.0), edge=r.get("edge"))
        clip.key(t=9, lg=0.0)
        clip.key(t=16, pel=(-0.34, 0.03, -0.34), pelr=(4, -24, 4), ch=(10, -16, 10), hd=(12, 22, 16), rh=S(0.32, -0.32, -0.08), wd=(-24, 26), lh=S(0.36, 0.28, -0.02), ld=(20, 10))
        clip.key(t=25, pel=(-0.58, 0.04, -0.72), pelr=(8, -52, 3), ch=(14, -44, 6), hd=(16, -10, 12), rh=S(0.36, -0.34, 0.12), wd=(-30, 30), lh=S(0.40, 0.30, 0.16), ld=(20, 20))
        clip.key(t=32, pel=(-0.64, 0.04, -0.765), pelr=(10, -84, 2), ch=(16, -86, 3), hd=(24, -74, 10), rh=S(0.10, -0.50, 0.10), wd=(-42, 8), lh=S(0.16, 0.50, 0.16), ld=(30, 0))
        clip.key(t=36, ch=(16, -80, 3), hd=(26, -66, 10), pel=(-0.645, 0.04, -0.75))
        clip.key(t=43, pel=(-0.65, 0.04, -0.768), pelr=(10, -87, 2), ch=(16, -88, 3), hd=(38, -84, 12), rh=S(-0.12, -0.52, -0.115), wd=(-62, -1), lh=S(-0.06, 0.52, -0.115), ld=(60, 0), lo=0.6)
        clip.key(t=60, hd=(44, -86, 14), ro=0.35, lo=0.75)
        clip.key(t=84, pel=(-0.65, 0.04, -0.770), hd=(45, -86, 14))
        for foot, k in (("fl", 1), ("fr", -1)):
            b = r[foot]
            clip.key(t=0, **{foot: b})
            clip.key(t=12, **{foot: (b[0], b[1], b[2], 0 if b[0] > 0 else 14, 0)})
            clip.key(t=22, **{foot: (b[0] * 0.4 + 0.02, b[1] * 1.15, 14 * k, -10, 0.0)})
            clip.key(t=33, **{foot: (0.10 + 0.05 * k, 0.15 * k, 24 * k, -34, 0.0)})
            clip.key(t=46, **{foot: (0.13 + 0.03 * k, 0.17 * k, 34 * k, -52, 0.0)})
            if style.falls.get("lifts") and b[0] < 0:        # the rear one comes from behind him to before him: in two short steps, and does not rub over the ground
                here, there = (b[0] * 0.4 + 0.02, b[1] * 1.15, 14 * k), (0.10 + 0.05 * k, 0.15 * k, 24 * k)
                clip.key(t=12, **{foot: b[:3] + (20, 0.0)})
                clip.key(t=17, **{foot: tuple((x + y) / 2 for x, y in zip(b[:3], here)) + (14, 0.045)})
                clip.key(t=27.5, **{foot: tuple((x + y) / 2 for x, y in zip(here, there)) + (-20, 0.050)})
    else:
        clip.key(t=0, pose=_fling(shifted(r, pel=(0.07, 0, -0.02), ch=(-10, 26, -6), hd=(-6, -14, -10)), 0.12, 0.12))
        clip.key(t=8, pel=(0.13, 0, -0.17), pelr=(-8, 10, 0), ch=(-8, 14, -4), hd=(-4, 30, -8), rh=S(0.26, -0.30, -0.26), wd=(-16, 4), lh=S(0.28, 0.28, -0.26), ld=(-20, 8), lg=r["lg"], edge=r.get("edge"))
        clip.key(t=10, lg=0.0)
        clip.key(t=18, pel=(0.12, 0, -0.47), pelr=(-6, 6, 0), ch=(-4, 26, 3), hd=(0, 48, 4), rh=S(0.20, -0.30, -0.40), wd=(-14, -2), lh=S(0.22, 0.28, -0.40), ld=(-10, 0))
        clip.key(t=27, pel=(0.17, 0, -0.50), pelr=(-4, 18, 0), ch=(-2, 34, 6), hd=(4, 56, 6), rh=S(0.24, -0.30, -0.38), lh=S(0.30, 0.28, -0.34))
        if style.unwinds:                               # over his knees and not through the ground with them; the first stances keep their fall
            clip.key(t=18, pel=(0.12, 0, -0.435))
            clip.key(t=27, pel=(0.17, 0, -0.455))
            clip.key(t=34, pel=(0.38, 0.01, -0.500))
        clip.key(t=39, pel=(0.50 if style.unwinds else 0.42, 0.01, -0.700), pelr=(-3, 64, 0), ch=(4, 70, 5), hd=(16, 62, 10), rh=S(0.42, -0.34, -0.10), wd=(-20, 0), lh=S(0.44, 0.34, -0.10), ld=(10, 0))
        clip.key(t=45, pel=(0.52, 0.01, -0.775), pelr=(-2, 86, 0), ch=(6, 88, 3), hd=(42, 84, 10), rh=S(0.40, -0.36, -0.045), wd=(-26, -1), lh=S(0.34, 0.42, -0.045), ld=(20, 0), lo=0.5)
        clip.key(t=49, pel=(0.52, 0.01, -0.765), ch=(6, 85, 3))
        clip.key(t=56, pel=(0.53, 0.01, -0.778), pelr=(-2, 88, 0), ch=(6, 90, 3), hd=(52, 86, 10), lo=0.8, ro=0.3)
        clip.key(t=84, pel=(0.53, 0.01, -0.778), hd=(54, 86, 10))
        for foot, k in (("fl", 1), ("fr", -1)):
            b = r[foot]
            clip.key(t=0, **{foot: b})
            clip.key(t=9, **{foot: (b[0] * 0.6 - 0.03, b[1], b[2] * 0.6, 24, 0)})
            clip.key(t=18, **{foot: (-0.24 + 0.02 * k, 0.12 * k, 6 * k, 56, 0)})
            clip.key(t=30, **{foot: (-0.27 + 0.02 * k, 0.12 * k, 6 * k, 60, 0)})
            if style.falls.get("lifts") and b[0] > 0:        # the front one is drawn back under him in a step
                clip.key(t=13.5, **{foot: (0.3 * b[0] - 0.135 + 0.01 * k, (b[1] + 0.12 * k) / 2, 0.3 * b[2] + 3 * k, 44, 0.055)})
            # The falling body draws the toes along behind it, so the legs lie long and not folded under him like a frog's.
            long = 0.06 if style.unwinds else 0.0
            if style.unwinds:
                clip.key(t=33, **{"pl" if k > 0 else "pr": (0, 0, 0)})
                clip.key(t=41, **{"pl" if k > 0 else "pr": (0.1, 0.8 * k, 0.1)})
            clip.key(t=37, **{foot: (-0.33 + 0.01 * k - 0.5 * long, 0.12 * k, 5 * k, 84, 0.0)})
            clip.key(t=47, **{foot: (-0.44 - 0.03 * k - long, 0.12 * k, 8 * k, 146 - 6 * k, 0.045)})
    for control, keys in style.falls.get("back" if backwards else "front", {}).items():
        clip.keys.pop(control, None)
        for t, value in keys:
            clip.key(t=t, **{control: value})
    return clip


DODGE_TICKS, DODGE_METRES = 24, 3.4


def dodge(style, way):
    """A low driving step, not a hop on the spot: the far foot pushes, the body stays under the weapon line, the landing foot
    brakes and the other one closes. `way` is forward, back, left or right."""
    r, total = style.ready, float(DODGE_TICKS)
    f, l = {"forward": (1, 0), "back": (-1, 0), "left": (0, 1), "right": (0, -1)}[way]
    gone = lambda t: DODGE_METRES * (1 - (1 - min(max(t / total, 0.0), 1.0)) ** 2)
    clip = Clip(f"{style.name}_dodge_{way}", style.name, frames=DODGE_TICKS, travel=lambda t: (f * gone(t), l * gone(t)))
    at = lambda t, ahead=0.0, up=0.0: (r["pel"][0] + f * (gone(t) + ahead), r["pel"][1] + l * (gone(t) + ahead), up)
    lean = {"forward": (0, 30, 0), "back": (0, -13, 0), "left": (6, 10, -22), "right": (-6, 10, 22)}[way]
    hips = {"forward": (0, 22, 0), "back": (0, -8, 0), "left": (10, 6, -15), "right": (-10, 6, 15)}[way]
    low = {"forward": -0.25, "back": -0.20, "left": -0.24, "right": -0.24}[way]

    def body(t, ahead, up, share, **more):
        p = shifted(r, ch=tuple(share * v for v in lean), pelr=tuple(share * v for v in hips))
        p["pel"] = at(t, ahead, up)
        p["hd"] = (r["hd"][0], r["hd"][1] + share * 4, r["hd"][2] + 0.3 * share * lean[2])
        if r.get("ob"):
            p["ob"] = (r["ob"][0] + f * gone(t), r["ob"][1] + l * gone(t), r["ob"][2] + 0.03)
        p.update(style.leap)
        p.update(more)
        clip.key(t=t, **{k: v for k, v in p.items() if k not in ("fl", "fr")})

    # The core throws the capsule off at 17 m/s and brakes it to a stop, so this is a long flat leap. In the fifth of a second that
    # both feet are off the ground a body rises five centimetres and no more: they skim. He throws himself into it, and from the
    # middle on he already leans against it; the hips are lowest after the landing foot has taken the weight.
    clip.key(t=0, pose=r)
    for t, ahead, up, share in ((2, -0.07, low * 0.60, 0.75), (4, -0.10, low * 0.74, 1.0), (7, -0.05, low * 0.66, 0.90), (10, 0.0, low * 0.66, 0.50),
                                (13, 0.0, low * 0.80, 0.0), (15, -0.03, low * 0.95, -0.32), (17, -0.02, low, -0.36), (20, 0.01, low * 0.62, -0.12)):
        # The stance is long already in this direction: a reach as wide as to the side would put him on the ground.
        body(t, ahead + (0.13 * smooth(7, 13, t) * (1 - smooth(17, 24, t)) if way == "forward" else 0.0), up, share)
    clip.key(t=24, pose=moved(r, f * DODGE_METRES, l * DODGE_METRES))

    # Feet, in the space the dodge started in. `push` leaves the ground last, `catch` lands first.
    front, rear = ("fl", "fr") if r["fl"][0] > r["fr"][0] else ("fr", "fl")
    push, catch = {"forward": (rear, front), "back": (front, rear), "left": ("fr", "fl"), "right": ("fl", "fr")}[way]
    end = lambda foot: (r[foot][0] + f * DODGE_METRES, r[foot][1] + l * DODGE_METRES, r[foot][2])
    air = lambda foot, t, ahead: (r[foot][0] * 0.8 + f * (gone(t) + ahead), r[foot][1] + l * (gone(t) + ahead), r[foot][2])
    heel = {"forward": 1.0, "back": 0.25, "left": 0.55, "right": 0.55}[way]
    reach, land = (0.35, 16.5) if way == "forward" else (1.0, 15)
    clip.key(t=0, **{catch: r[catch], push: r[push]})
    for t, ahead, pitch, up in ((2, 0.0, 10, 0.03), (6, 0.20, 6, 0.055), (11, 0.32, -6, 0.045)):
        clip.key(t=t, **{catch: air(catch, t, ahead * reach) + (pitch * heel, up)})
    clip.key(t=land, **{catch: end(catch) + (-10 if way != "back" else 16, 0.0)})
    clip.key(t=land + 2, **{catch: end(catch) + (0, 0.0)})
    clip.key(t=24, **{catch: end(catch) + (r[catch][3], 0.0)})
    for t, ahead, pitch, up in ((2, -0.26, 40, 0.0), (5, -0.42, 62, 0.055), (10, -0.34, 54, 0.085), (15, -0.14, 26, 0.05)):
        clip.key(t=t, **{push: air(push, t, ahead * (0.6 if way == "forward" else 1.0)) + (pitch * heel, up)})
    clip.key(t=18.5, **{push: end(push) + (10, 0.0)})
    clip.key(t=24, **{push: end(push) + (r[push][3], 0.0)})
    return clip


def brace_hit(style, name, active, recovery, frames_before=8):
    """What the player sees when a charge runs onto his planted weapon: the shaft bows him back, he holds, then drives it home."""
    b, r = style.brace, style.ready
    clip = Clip(name, style.name, startup=frames_before, active=active, recovery=recovery)
    clip.key(w=0, pose=shifted(b, ch=(0, 3, 0)))
    clip.key(w=0.6, pose=shifted(b, pel=(0.03, 0, -0.02), ch=(-3, 5, 0)))
    jolt = shifted(b, pel=(-0.10, 0, -0.045), ch=(-8, -12, 0), hd=(0, 8, 0), wd=(0, 4))
    clip.key(a=0.0, pose=jolt)
    clip.key(a=0.6, pose=shifted(jolt, pel=(-0.05, 0, -0.01), ch=(-2, -4, 0), wd=(0, 3)))
    clip.key(r=0.10, pose=shifted(jolt, pel=(-0.04, 0, -0.01), ch=(-3, -3, 0), wd=(0, 4)))
    drive = shifted(b, pel=(0.16, 0, 0.08), ch=(24, 8, 0), wd=(-1, 10))
    v = direction(b["rh"][0], b["rh"][1]) * b["rh"][2] + Vector((0.26, 0.06, 0.12))
    drive["rh"] = angles_of(v) + (min(v.length, 0.50),)
    drive["at"] = b["at"] * 0.75
    clip.key(r=0.42, pose=drive)
    clip.key(r=0.58, pose=shifted(drive, pel=(-0.02, 0, 0.0), wd=(0, 3)))
    clip.key(r=1.0, pose=r)
    return clip


def common(style):
    for clip in _common(style):
        if clip.name.removeprefix(style.name + "_") not in style.own:
            yield clip


def _common(style):
    yield from loops(style)
    yield block_hit(style)
    if style.base:
        return
    yield stagger(style, True)
    yield stagger(style, False)
    yield broken(style)
    yield death(style, True)
    yield death(style, False)
    for way in ("forward", "back", "left", "right"):
        yield dodge(style, way)
