"""Quiet poses for the people at the ferry: sitting, squatting, standing, and talking with small hand movements."""
import math

from mathutils import Vector

from anim_keys import Clip, sphere as S
from anim_rig import direction
from anim_pose import BODY, Style, shifted

HUB = Style("hub", None, None, BODY, BODY, BODY)

STAND = dict(BODY, pel=(0.0, -0.012, -0.030), pelr=(-4, 1, 1.5), ch=(-5, 4, -1), hd=(3, 4, 0), fl=(0.03, 0.10, 12, 0, 0), fr=(-0.03, -0.10, -16, 0, 0),
             rh=S(0.24, -0.045, -0.34), wd=(75, 10), lh=S(0.25, 0.045, -0.33), ld=(-75, 10), ro=0.5, lo=0.5)
# Seiza: on the shins, hands on the thighs.
KNEEL = dict(BODY, pel=(-0.10, 0.0, -0.625), pelr=(0, 4, 0), ch=(0, 5, 0), hd=(0, 6, 0), fl=(-0.32, 0.075, -4, 158, 0.075), fr=(-0.32, -0.075, 4, 158, 0.075),
             rh=S(0.25, -0.13, -0.40), wd=(60, 0), lh=S(0.25, 0.13, -0.40), ld=(-60, 0), ro=0.8, lo=0.8)
# The people are thicker in the lap than the bones know, and the hands of KNEEL hang down from the wrist: everybody had the fingers inside his thighs.
# Here they lie flat, the knuckles ahead. (Other clips begin in KNEEL and were judged with it, so it stays as it is.)
RESTS = dict(KNEEL, rh=S(0.33, -0.13, -0.340), kd=(0.90, 0.12, -0.42), lh=S(0.33, 0.13, -0.340), kf=(0.90, -0.12, -0.42))
# On the ground with one knee up, an arm slung over it.
SLOUCH = dict(BODY, pel=(-0.12, 0.0, -0.775), pelr=(8, -16, 0), ch=(4, 14, 3), hd=(-4, 4, 3), fl=(0.30, 0.13, 8, 0, 0), fr=(0.22, -0.20, -52, -8, 0.02),
              lh=S(0.40, 0.13, -0.20), ld=(-60, -10), rh=S(0.12, -0.28, -0.38), wd=(20, 0), ro=0.5, lo=0.7, el=30)
# Right down on the heels, arms around the knees: how a child looks at stones.
SQUAT = dict(BODY, pel=(-0.13, 0.0, -0.640), pelr=(0, 22, 0), ch=(0, 40, 0), hd=(0, 34, 0), fl=(0.05, 0.13, 20, 24, 0), fr=(0.05, -0.13, -20, 24, 0),
             rh=S(0.38, -0.10, -0.26), wd=(60, -10), lh=S(0.36, 0.13, -0.22), ld=(-60, -10), ro=0.5, lo=0.6)
# Gonzo after the fight: back on his heels, bent over, his weight on the right fist, which still holds the spear flat on the ground.
SPENT = dict(KNEEL, pel=(-0.12, -0.02, -0.640), pelr=(-10, 18, -4), ch=(-14, 42, -8), hd=(-4, 22, -3), rh=S(0.16, -0.19, -0.515), wd=(24, 0), er=10,
             lh=S(0.20, 0.13, -0.36), ld=(-60, -5), ro=0.0, lo=0.6)


def loop(name, pose, frames, changes):
    """`changes`: list of (share of the loop, offsets for shifted())."""
    clip = Clip("hub_" + name, "hub", frames=frames, fps=30, loop=True)
    for u, offsets in changes:
        p = shifted(pose, **{k: v for k, v in offsets.items() if k not in ("rh", "lh", "wd", "ld", "ro", "lo", "el", "er")})
        p.update({k: v for k, v in offsets.items() if k in ("rh", "lh", "wd", "ld", "ro", "lo", "el", "er")})
        clip.key(u=u, pose=p)
    return clip


def quiet(name, pose, frames, depth=1.0, look=8.0):
    changes = []
    for i in range(8):
        a = 2 * math.pi * i / 8
        changes.append((i / 8, dict(pel=(0, 0.006 * math.sin(a), 0.003 * depth * math.sin(2 * a)), ch=(1.0 * math.sin(a), -1.5 * depth * math.sin(2 * a - 0.6), 0.5 * math.sin(a)),
                                    hd=(look * math.sin(a + 0.4), 2.0 * math.sin(a * 1.0 + 2.0), 1.2 * math.sin(a)))))
    return loop(name, pose, frames, changes)


def spent():
    """He gets his breath back: the chest heaves, the head comes up with it and sinks again. Two breaths, the second one deeper."""
    clip, fist = Clip("gonzo_last_words", "gonzo", frames=150, fps=30, loop=True), Vector(direction(*SPENT["rh"][:2])) * SPENT["rh"][2]
    for u, lift, look in ((0.0, 0.0, 0.0), (0.16, 5.0, -5.0), (0.24, 5.5, -6.0), (0.46, 0.0, 1.0), (0.64, 7.0, -10.0), (0.72, 7.5, -11.0), (0.92, 0.5, 0.0)):
        # The fist stays where it is while the shoulders rise: a few millimetres for every degree of the back.
        rh = S(fist.x + lift * 0.0045, fist.y, fist.z - lift * 0.0050)
        clip.key(u=u, pose=dict(SPENT, ch=(SPENT["ch"][0], SPENT["ch"][1] - lift, SPENT["ch"][2]), hd=(SPENT["hd"][0], SPENT["hd"][1] + look, SPENT["hd"][2]), rh=rh,
                                pel=(SPENT["pel"][0], SPENT["pel"][1], SPENT["pel"][2] + lift * 0.0006)))
    return clip


def clips():
    yield spent()
    yield quiet("stand", STAND, 150)
    yield quiet("kneel", RESTS, 160, look=5.0)
    yield quiet("slouch", SLOUCH, 150, look=10.0)
    yield loop("stand_talk", STAND, 150, [
        (0.00, {}),
        (0.12, dict(ch=(3, -2, 0), hd=(0, -4, 2), rh=S(0.34, -0.16, -0.18), wd=(40, 30), ro=0.8)),
        (0.24, dict(ch=(4, 0, 0), hd=(-2, 2, -1), rh=S(0.36, -0.20, -0.16), wd=(30, 38), ro=0.9)),
        (0.36, dict(ch=(2, 3, 0), hd=(0, 8, 0), rh=S(0.32, -0.12, -0.24), wd=(50, 22), ro=0.7)),
        (0.50, dict(ch=(-2, 1, 0), hd=(4, 0, -2))),
        (0.62, dict(ch=(-4, -2, 0), hd=(2, -3, 3), lh=S(0.33, 0.15, -0.20), ld=(-45, 28), lo=0.8)),
        (0.76, dict(ch=(-3, 2, 0), hd=(0, 7, 1), lh=S(0.31, 0.12, -0.24), ld=(-55, 20), lo=0.7)),
        (0.88, dict(ch=(-1, 1, 0), hd=(0, 2, 0)))])
    yield loop("kneel_talk", RESTS, 160, [
        (0.00, {}),
        (0.14, dict(ch=(2, -3, 0), hd=(0, -5, 2))),
        (0.30, dict(ch=(4, 4, 0), hd=(-3, 5, 0), rh=S(0.34, -0.14, -0.26), wd=(45, 25), ro=0.9)),
        (0.44, dict(ch=(3, 7, 0), hd=(0, 10, -2), rh=S(0.35, -0.10, -0.28), wd=(55, 18), ro=0.8)),
        (0.58, dict(ch=(0, 2, 0), hd=(2, 0, 0))),
        (0.80, dict(ch=(-2, -1, 0), hd=(3, 3, 3)))])
    yield loop("slouch_talk", SLOUCH, 140, [
        (0.00, {}),
        (0.12, dict(ch=(-3, -5, 0), hd=(0, -8, 4), rh=S(0.30, -0.22, -0.12), wd=(30, 40), ro=0.8)),
        (0.22, dict(ch=(-4, -2, 0), hd=(-6, 0, 0), rh=S(0.28, -0.28, -0.08), wd=(10, 50), ro=1.0)),
        (0.34, dict(ch=(-2, 4, 0), hd=(0, 8, -3), rh=S(0.32, -0.18, -0.18), wd=(40, 30), ro=0.7)),
        (0.52, dict(ch=(2, 2, 0), hd=(6, 4, 2))),
        (0.70, dict(ch=(3, -3, 0), hd=(2, -5, -3), lh=S(0.40, 0.18, -0.10), ld=(-50, 15), lo=0.9)),
        (0.86, dict(ch=(1, 1, 0), hd=(-2, 3, 0)))])
    # Takes a stone from the ground, looks at it, sets it on the pile with great care.
    yield loop("squat", SQUAT, 180, [
        (0.00, {}),
        (0.14, dict(ch=(-8, 8, 0), hd=(-14, 8, 0), rh=S(0.34, -0.22, -0.40), wd=(50, -30), ro=0.6)),
        (0.22, dict(ch=(-8, 9, 0), hd=(-14, 9, 0), rh=S(0.34, -0.22, -0.42), wd=(50, -30), ro=0.1)),
        (0.36, dict(ch=(0, -4, 0), hd=(0, -6, 4), rh=S(0.36, -0.03, -0.14), wd=(70, 10), ro=0.1)),
        (0.48, dict(ch=(0, -4, 0), hd=(0, -6, -4), rh=S(0.36, -0.02, -0.13), wd=(80, 20), ro=0.1)),
        (0.64, dict(ch=(4, 6, 0), hd=(4, 2, 0), rh=S(0.45, 0.04, -0.28), wd=(80, 0), ro=0.1)),
        (0.74, dict(ch=(4, 6, 0), hd=(4, 2, 0), rh=S(0.45, 0.04, -0.285), wd=(80, 0), ro=0.6)),
        (0.86, dict(ch=(1, 0, 0), hd=(0, 0, 0)))])
    yield quiet("squat_still", SQUAT, 140, look=12.0)
