"""Walking, running and stalking in eight directions, on a treadmill: during a contact the foot moves back at exactly the clip's
speed, so it stands still on the ground when the game moves the capsule. Frame 0 is the left foot's contact in every clip,
which lets the game blend directions and speeds by phase.
"""
import math

from mathutils import Vector

from anim_keys import Clip, sphere as S
from anim_rig import direction, rotation
from anim_pose import angles_of, tied

WAYS = {"f": 0, "fl": 45, "l": 90, "bl": 135, "b": 180, "br": -135, "r": -90, "fr": -45}
FPS = 30


class Gait:
    def __init__(self, speed, frames, duty, centre, lift, kick, bob, bob_phase, sway, hip_yaw, hip_drop, lean, width, low, heel_off, heel_strike, twist):
        self.__dict__.update({k: v for k, v in locals().items() if k != "self"})


# speed m/s, frames per cycle at 30 fps, share of the cycle on the ground, middle of the contact relative to the hips, and so on.
WALK = Gait(1.7, 26, 0.62, 0.02, 0.085, 26, 0.016, 0.25, 0.016, 7, 3.5, 5, 0.085, -0.075, 36, -16, 7)
RUN = Gait(4.6, 19, 0.34, -0.06, 0.24, 74, 0.032, 0.09, 0.008, 11, 5, 15, 0.062, -0.115, 48, -7, 13)
STALK = Gait(1.6, 18, 0.56, 0.0, 0.055, 14, 0.008, 0.25, 0.010, 3, 1.5, 4, 0.13, -0.150, 18, -5, 2)
SIDE_SCALE = {"walk": 0.86, "run": 0.80, "stalk": 1.0}      # sidesteps and steps back are shorter and quicker


def hermite(a, b, ma, mb, s):
    return a + s * (ma + s * ((3 * (b - a) - 2 * ma - mb) + s * (2 * (a - b) + ma + mb)))


def foot_cycle(g, frames, speed, phase):
    """(along the way, lift, pitch) of one foot at a phase of its own cycle; phase 0 is its contact."""
    ground = speed * frames / FPS * g.duty
    first, last = g.centre + ground / 2, g.centre - ground / 2
    if phase < g.duty:
        s = phase / g.duty
        off = g.heel_off * max(0.0, (s - 0.60) / 0.40) ** 1.6
        strike = g.heel_strike * max(0.0, 1 - s / 0.16)
        return first - ground * s, 0.0, off + strike
    s = (phase - g.duty) / (1 - g.duty)
    slope = -min(speed * frames / FPS * (1 - g.duty), 1.95)     # faster than that and the leg would fly out behind
    along = hermite(last, first, slope * 0.55, slope * 0.75, s)
    lift = g.lift * math.sin(math.pi * s ** 0.82) ** 1.15
    if s < 0.34:
        x = s / 0.34
        pitch = g.heel_off + (g.kick - g.heel_off) * math.sin(x * math.pi / 2)
    else:
        x = (s - 0.34) / 0.66
        x = x * x * (3 - 2 * x)
        pitch = g.kick + (g.heel_strike - g.kick) * x
    return along, lift, pitch


def locomotion(style, kind, way, pose, arms=1.0, lean_scale=1.0):
    g = {"walk": WALK, "run": RUN, "stalk": STALK}[kind]
    angle = WAYS[way]
    side, back = abs(math.sin(math.radians(angle))), max(0.0, -math.cos(math.radians(angle)))
    scale = 1.0 - (1.0 - SIDE_SCALE[kind]) * max(side, back)
    frames = max(int(round(g.frames * (0.80 if kind == "run" and max(side, back) > 0.5 else 0.90 if max(side, back) > 0.5 else 1.0))), 12)
    speed = g.speed * scale
    clip = Clip(f"{style.name}_{kind}_{way}", style.name, frames=frames, fps=FPS, loop=True, speed=speed)
    go = Vector((math.cos(math.radians(angle)), math.sin(math.radians(angle)), 0))

    # The hips turn towards the way he goes as far as they can while the chest stays on the enemy; going back they stay square.
    turn = {"f": 0, "fl": 30, "l": 46, "bl": -26, "b": 0, "br": 26, "r": -46, "fr": -30}[way]
    if kind == "stalk":
        turn *= 0.25
    own = pose["pelr"][0] * (1.0 if kind == "stalk" else 0.25 if kind == "run" else 0.45)
    hips0 = own + turn
    chest0 = pose["ch"][0] * (1.0 if kind == "stalk" else 0.62 if kind == "run" else 0.80) + turn * 0.35
    lean = g.lean * lean_scale
    lean_f, lean_l = lean * go.x * (0.55 if go.x < 0 else 1.0), lean * go.y * 0.7

    samples = frames * 2
    for i in range(samples):
        u = i / samples
        t = u * frames
        a = 2 * math.pi * u
        # Left contact at 0, right contact at 0.5: the left side of the hips is ahead at 0.
        yaw = -g.hip_yaw * math.cos(a) * (go.x if abs(go.x) > 0.3 else 0.3)
        drop = g.hip_drop * math.sin(a + 0.35)
        bob = -g.bob * math.cos(2 * (a - 2 * math.pi * g.bob_phase * 1.0)) if kind == "run" else -g.bob * math.cos(2 * a - 0.55)
        sway = g.sway * math.sin(a + 0.25) * (1 if abs(go.x) > 0.3 else 0.4)
        chest = (chest0 + g.twist * math.cos(a - 0.30), pose["ch"][1] * (0.7 if kind != "stalk" else 1.0) + lean_f + 1.5 * math.sin(2 * a), lean_l * -1.0 - 0.4 * drop)
        p = tied(pose, chest, keep=0.35 if kind == "run" else 0.2)
        p["pel"] = (pose["pel"][0] * (1.0 if kind == "stalk" else 0.3) + 0.04 * go.x * (kind == "run"), sway, min(g.low, pose["pel"][2] + 0.015 if kind == "stalk" else g.low) + bob)
        p["pelr"] = (hips0 + yaw, 3 + lean_f * 0.55, -lean_l * 0.4 + drop)
        p["hd"] = (pose["hd"][0], pose["hd"][1] + (2 if kind == "run" else 0), 0)
        # Hands swing against the legs, less when a weapon is held in both.
        swing = arms * (0.115 if kind == "run" else 0.055 if kind == "walk" else 0.012) * max(go.x, 0.25)
        for hand, sign in (("rh", 1.0), ("lh", -1.0)):
            v = direction(p[hand][0], p[hand][1]) * p[hand][2]
            c = math.cos(a - 0.25) * sign
            v += Vector((swing * c, 0, swing * 0.35 * c * c - 0.010 * math.cos(2 * a - 1.0)))
            v.length = min(v.length, 0.56)
            p[hand] = angles_of(v, p[hand][:2]) + (v.length,)
        for foot, offset, k in (("fl", 0.0, 1), ("fr", 0.5, -1)):
            along, lift, pitch = foot_cycle(g, frames, speed, (u - offset) % 1.0)
            # Feet hang from the hips; sideways they pass in front of or behind each other instead of through each other.
            seat = rotation(hips0) @ Vector((0, k * g.width, 0))
            if kind == "stalk":
                seat = Vector((pose[foot][0] * 0.85, pose[foot][1] * (1.0 if side < 0.5 else 1.25), 0))
            pass_by = 0.0 if kind == "stalk" else 0.085 * side * k * (1 if go.y > 0 else -1) * -1.0
            backwards = back > 0.5
            if backwards:
                pitch = max(-4, 0.75 * g.heel_off * (1 if (u - offset) % 1.0 >= g.duty else 0) + (20 * max(0.0, 1 - ((u - offset) % 1.0) / 0.12)) - 10 * lift / max(g.lift, 1e-6))
                lift *= 0.62
            elif side > 0.9:
                pitch *= 0.55
                lift *= 0.7
            toe = k * (5 if kind != "stalk" else 0) + (hips0 if kind != "stalk" else pose[foot][2])
            place = seat + go * along
            clip.key(t=t, **{foot: (place.x + pass_by, place.y, toe, pitch, lift)})
        if style.drag:
            p.update(style.drag(pose, a, kind))
        clip.key(t=t, **{k: v for k, v in p.items() if k not in ("fl", "fr")})
    return clip


def carries(style):
    """What the arms do on the move: a relaxed weapon at a walk, tucked in at a run."""
    r = style.ready
    if style.walk:
        return style.walk, style.run or style.walk, style.arms
    if style.name == "peasant":
        walk = dict(r, rh=S(0.16, -0.30, -0.36), wd=(16, 24), lh=S(0.08, 0.32, -0.43), ld=(-3, 12))
        run = dict(r, rh=S(0.14, -0.30, -0.27), wd=(18, 30), lh=S(0.02, 0.33, -0.40), ld=(1, 8))
        return walk, run, 1.0
    if style.name in ("spear", "wall", "gonzo"):
        walk = dict(r, wd=(r["wd"][0], r["wd"][1] + 5))
        run = dict(r, rh=S(-0.02, -0.24, -0.36), wd=(16, 17), at=0.50)
        return walk, run, 0.35
    if style.name == "katana":
        walk = dict(r, rh=S(0.30, -0.06, -0.30), wd=(4, 44))
        run = dict(r, rh=S(0.10, -0.26, -0.33), wd=(-20, 62), at=-0.13, edge=(0.8, 0, -0.3))
        return walk, run, 0.4
    if style.name == "charger":
        return r, dict(r, ch=(-40, 20, 0)), 0.4
    walk = dict(r, lh=S(0.16, 0.30, -0.38), ld=(16, 58))
    run = dict(r, lh=S(0.12, 0.33, -0.34), ld=(12, 34), rh=S(0.12, -0.27, -0.26))
    return walk, run, 1.0


def gaits(style):
    walk, run, arms = carries(style)
    for way in WAYS:
        yield locomotion(style, "walk", way, walk, arms, style.lean)
        yield locomotion(style, "run", way, run, arms, style.lean)
        if style.stalks:
            yield locomotion(style, "stalk", way, style.guard, arms)
