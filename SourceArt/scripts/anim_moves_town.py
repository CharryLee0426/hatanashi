"""People of chapter 3 who do not fight: Aling over her ledger, and the men of the nameless mound, who get up again and again until somebody
brings them to their own stake.
"""
import math

from anim_bake import GROUND, Shown
from anim_hub import KNEEL
from anim_keys import Clip, sphere as S
from anim_moves import free, upper
from anim_pose import shifted
from anim_rig import Weapon, direction
from anim_style_bow import BOW_READY
from anim_style_katana import KATANA, KATANA_READY
from anim_style_spear import SPEAR, SPEAR_READY

# --- Aling ---------------------------------------------------------------------------------------------------------------------------------------

# A writing brush stands upright in the hand and comes out below the little finger, while the solver points everything out of the thumb's side.
# So the hand closes round a stick that points up, and the brush has its own place in it: (+X, -Z, pivot) on the standing character.
STICK = Weapon("SM_Brush_A", 0.0050, 0.130, -0.110, round=True)
IN_HAND = ((-0.525, -0.608, -0.596), (0.795, -0.613, -0.074), (0.247, -0.474, 0.944))
HELD_BRUSH = Shown(STICK, None, "hand_r", worn=IN_HAND)

WRITES = dict(KNEEL, pel=(-0.10, 0.0, -0.625), pelr=(0, 9, 0), ch=(-4, 24, -2), hd=(-2, 33, 0), rh=S(0.40, -0.08, -0.205), wd=(0, 88), edge=(1.0, 0.45, 0), lh=S(0.34, 0.19, -0.33), ld=(-70, 0), kf=(1.0, -0.2, 0.10),
              ro=0.25, lo=2.0, er=22, el=16)


def hand(pose, f=0.0, l=0.0, u=0.0):
    v = direction(pose["rh"][0], pose["rh"][1]) * pose["rh"][2]
    return S(v.x + f, v.y + l, v.z + u)


# One character of three strokes and the last one, which always goes up at its end: that is how her brother knows her hand.
# (share of its time, along the column, across it, over the paper), metres.
STROKES = ((0.00, 0.000, 0.010, 0.006), (0.06, 0.000, 0.010, 0.0), (0.20, 0.001, -0.012, 0.0), (0.26, 0.004, -0.006, 0.007), (0.34, 0.006, 0.001, 0.0), (0.50, -0.013, 0.001, 0.0), (0.56, -0.010, 0.006, 0.007),
           (0.62, -0.006, 0.009, 0.0), (0.74, -0.014, 0.012, 0.0), (0.80, -0.008, 0.002, 0.006), (0.84, -0.006, -0.001, 0.0), (0.90, -0.014, -0.010, 0.0), (0.95, -0.004, -0.019, 0.013), (1.00, -0.012, -0.004, 0.012))
COLUMN, TAKES = 5, 30                                            # characters, frames for each


@free
def alin_write():
    """Five characters down the column, the inkstone on her right, and the next column. The back stays where it is; only the hand and the eyes work."""
    c = Clip("alin_write", "hub", frames=216, fps=30, loop=True, main=STICK, shows=[HELD_BRUSH], even=True)
    still = lambda p: {k: v for k, v in p.items() if k not in ("rh", "hd")}
    c.key(t=0, **still(WRITES))
    down = 0.0
    for k in range(COLUMN):
        for share, f, l, u in STROKES[:-1] if k < COLUMN - 1 else STROKES[:-1]:
            c.key(t=(k + share) * TAKES, rh=hand(WRITES, 0.070 - 0.034 * k + f, l, u))
        c.key(t=k * TAKES, hd=(-2, 32 + 0.8 * k, 0))
        c.key(t=(k + 0.5) * TAKES, hd=(-3 if k % 2 else -1, 32.4 + 0.8 * k, 1 if k % 2 else -1))
    end = COLUMN * TAKES
    # To the ink: the brush is stroked along the stone twice, so that it does not drip.
    c.key(t=end + 2, **still(WRITES))
    c.key(t=end + 14, rh=hand(WRITES, 0.03, -0.25, 0.045), hd=(-20, 32, 2), **dict(still(shifted(WRITES, ch=(-7, 1, 2)))))
    for t, f, u in ((20, 0.03, 0.022), (25, 0.055, 0.016), (30, 0.01, 0.018), (35, 0.05, 0.018), (40, 0.00, 0.030)):
        c.key(t=end + t, rh=hand(WRITES, f, -0.255, u))
    c.key(t=end + 40, hd=(-20, 33, 2), **dict(still(shifted(WRITES, ch=(-7, 1, 2)))))
    c.key(t=end + 52, rh=hand(WRITES, 0.06, -0.10, 0.050), hd=(-6, 29, 0))
    c.key(t=end + 60, rh=hand(WRITES, 0.075, 0.006, 0.026), hd=(-2, 31, 0), **still(WRITES))
    return c


@free
def alin_write_talk():
    """She has turned round to him, towards the lamp, and the brush stays over the paper because she means to go on. When it is about numbers she
    counts, against her own thumb."""
    c = Clip("alin_write_talk", "hub", frames=190, fps=30, loop=True, main=STICK, shows=[HELD_BRUSH], even=True)
    turned = dict(WRITES, pelr=(8, 5, 0), ch=(34, 9, 2), hd=(84, 2, 4), rh=S(0.40, -0.02, -0.20), wd=(10, 82), edge=(1.0, 0.3, 0), lh=S(0.23, 0.26, -0.40), ld=(-40, 0), kf=(0.8, 0.0, -0.1), lo=1.2, el=10)
    counts = dict(lh=S(0.30, 0.28, -0.14), ld=(-70, 50), kf=(0.3, 0.0, 0.9), el=14)
    for u, ch, hd, more in ((0.00, (0, 0, 0), (0, 0, 0), {}), (0.10, (2, -2, 0), (3, -5, 2), {}), (0.22, (1, 1, 0), (-4, 5, -2), {}), (0.34, (3, -2, 0), (0, -3, 2), dict(counts, lo=0.9)), (0.40, (3, -1, 0), (-2, 3, 1), dict(counts, lo=0.55, lh=S(0.30, 0.28, -0.155))),
                            (0.46, (3, -2, 0), (0, -2, 1), dict(counts, lo=0.8)), (0.52, (3, 0, 0), (-3, 4, 0), dict(counts, lo=0.35, lh=S(0.30, 0.28, -0.155))), (0.60, (2, -1, 0), (2, -4, 3), dict(counts, lo=0.7)),
                            (0.74, (-2, 2, 0), (-10, 6, -3), {}), (0.88, (-1, 0, 0), (2, -2, 1), {})):
        c.key(u=u, pose=dict(shifted(turned, ch=ch, hd=hd), rh=turned["rh"], wd=turned["wd"], edge=turned["edge"], **more))
    return c


# --- The mound -----------------------------------------------------------------------------------------------------------------------------------

# Sitting at last, as one sits who has walked for a long time: on his heels, bent, the hands on the thighs where they happened to fall.
RESTS = dict(KNEEL, pel=(-0.12, 0.0, -0.632), pelr=(0, 6, 0), ch=(2, 27, 2), hd=(3, 52, 3), rh=S(0.24, -0.15, -0.395), wd=(56, 0), lh=S(0.25, 0.13, -0.40), ld=(-64, 0), ro=0.9, lo=0.9)


# Where the weapon lies beside him, as old_settle lays it down: (pivot, where it points, where its -Z faces).
SWORD_LIES = dict(ob=(0.325, -0.33, 0.050), od=(8, 0), oe=(0, 1, -0.2))
SPEAR_LIES = dict(ob=(0.34, -0.34, 0.035), od=(8, 0), oe=(0, 0, -1))
# Whoever had a bow keeps it: it lies on his left, and his hand on it.
BOW_HAND = dict(lh=S(0.16, 0.34, -0.50), ld=(6, 8), el=4, lo=0.0)


def kneels(name, style, weapon=None, lies=None, **more):
    """Nobody would say that he breathes, but the head sinks a little, and later it is where it was."""
    if weapon:
        more.update(ow=1.0, rg=0.0, rat=0.0, rup=0.0, **lies)                  # it lies there, and no hand is on it
    c = Clip(name, style, frames=210, fps=30, loop=True, **(dict(main=None, thing=weapon, shows=[Shown(weapon, "thing", GROUND)]) if weapon else {}))
    for u, ch, head in ((0.0, 0.0, 0.0), (0.35, 0.8, 3.0), (0.60, 0.6, 3.6), (0.72, -0.4, -1.0), (0.85, -0.2, -0.6)):
        c.key(u=u, pose=dict(shifted(dict(RESTS, **more), ch=(0, ch, 0), hd=(0.5 * head, head, 0)), **more))
    return c


@free
def old_kneel():
    return kneels("old_kneel", "hub", KATANA, SWORD_LIES)


@free
def old_kneel_spear():
    return kneels("old_kneel_spear", "hub", SPEAR, SPEAR_LIES)


@free
def old_kneel_bow():
    return kneels("old_kneel_bow", "bow", **BOW_HAND)


def risen(name, style, ready):
    """Out of the ground: first the back, vertebra by vertebra, then the knee, and the head last of all, when everything else is standing already."""
    c = Clip(name, style, frames=60, even=True)
    lead, rear = ("fl", "fr") if ready["fl"][0] > ready["fr"][0] else ("fr", "fl")
    k = 1 if lead == "fl" else -1
    bow = style == "bow"
    low = dict(ready, pel=(-0.10, 0.0, -0.560), pelr=(-6 * k, 38, 0), ch=(-10 * k, 92, 4 * k), hd=(-6 * k, 100, 6 * k), rh=S(0.34, -0.24, -0.30), wd=(20, 0), edge=(0.2, 0.9, -0.3) if ready.get("edge") else None,
               lh=S(0.30, 0.22, -0.30), ld=(12, 4) if bow else (-60, 0), lg=0.0, lo=0.0 if bow else 1.2, er=6, el=6)
    low[lead], low[rear] = (0.24, 0.13 * k, 6 * k, 0, 0), (-0.27, -0.12 * k, -16 * k, 58, 0)
    c.key(t=0, pose=low)
    c.key(t=9, pose=shifted(low, pel=(0.0, 0, 0.010), ch=(0, -3, 0)))
    c.key(t=24, **upper(dict(low, pel=(0.0, 0.0, -0.400), pelr=(-4 * k, 34, 0), ch=(-6 * k, 66, 5 * k), hd=(-4 * k, 96, 9 * k), rh=S(0.28, -0.27, -0.42), wd=(16, -6), lh=S(0.34, 0.16, -0.34) if not bow else low["lh"], lo=0.9 if not bow else 0.0)))
    c.key(t=38, **upper(dict(low, pel=(0.03, 0.01, -0.190), pelr=(ready["pelr"][0] * 0.6, 20, 0), ch=(ready["ch"][0] * 0.6, 38, 4 * k), hd=(4 * k, 72, 10 * k), rh=S(0.18, -0.27, -0.44), wd=(12, -14), lh=S(0.20, 0.25, -0.44) if not bow else S(0.24, 0.24, -0.40), ld=(-20, -20) if not bow else (18, 40), lo=0.6 if not bow else 0.0)))
    c.key(t=48, **upper(dict(shifted(ready, pel=(0.0, 0, -0.015), ch=(0, 9, 3 * k)), hd=(2 * k, 40, 7 * k), lg=0.0 if not bow else ready["lg"], **({} if bow else dict(lh=S(0.24, 0.12, -0.36), ld=(-40, 0), lo=0.4)))))
    c.key(t=60, pose=ready)
    c.key(t=0, **{lead: low[lead], rear: low[rear]})
    c.key(t=20, **{lead: low[lead], rear: low[rear]})
    c.step(rear[1], 26, 40, ready[rear][:3], lift=0.05)
    c.step(lead[1], 42, 54, ready[lead][:3], lift=0.03)
    c.key(t=60, **{lead: ready[lead], rear: ready[rear]})
    return c


@free
def old_rise():
    return risen("old_rise", "katana", KATANA_READY)


@free
def old_rise_spear():
    return risen("old_rise_spear", "spear", SPEAR_READY)


@free
def old_rise_bow():
    return risen("old_rise_bow", "bow", BOW_READY)


HANGS = 74                                    # the frame in which the thing is on its nail


def settled(name, style, ready, weapon=None, lies=None):
    """He stops, because there it is. The left hand (with a bow the right one) goes to his belt, comes up, hangs something on the stake before him,
    and the fingers stay on it for a moment. Then he kneels down, lays the weapon beside him, and that was that. `lies` is where the weapon is
    when the right hand opens: it stays there."""
    bow = weapon is None
    more = dict(thing=weapon, main=None, shows=[Shown(weapon, "thing", "hand_r", 0, 128, read=100), Shown(weapon, "thing", GROUND, 129, None)]) if weapon else {}
    c = Clip(name, style, frames=176, fps=30, even=True, **more)
    side, other = ("l", "r") if not bow else ("r", "l")
    k = 1 if side == "l" else -1
    hangs = dict(ow=0.0, rg=1.0, rat=0.0, rup=0.0, **lies) if weapon else {}

    def key(t, his=None, **pose):
        """`his`: (where the hand is that hangs up the thing, where it points, how open it is)."""
        if his:
            pose.update({side + "h": his[0], ("ld" if side == "l" else "wd"): his[1], side + "o": his[2]})
        c.key(t=t, **pose)
    arm = dict(rh=S(0.08, -0.29, -0.46), wd=(10, -34)) if not bow else dict(lh=S(0.10, 0.29, -0.46), ld=(10, 70))
    lead = "l" if ready["fl"][0] > ready["fr"][0] else "r"
    c.key(t=0, pose=dict(ready, **hangs))
    # It takes him a moment to understand where he is.
    key(16, (S(0.10, k * 0.27, -0.46), (0, -20), 0.5), pel=(0.0, 0.0, -0.060), pelr=(0, 4, 0), ch=(0, 10, 0), hd=(0, 14, 0), lg=0.0, er=4, el=4, **arm)
    key(30, (S(0.12, k * 0.24, -0.46), (-20 * k, -10), 0.5), pel=(0.0, 0.0, -0.050), pelr=(0, 3, 0), ch=(0, 7, 0), hd=(0, 8, 3 * k), **arm)
    key(46, (S(0.20, k * 0.08, -0.45), (-70 * k, 0), 0.1), pel=(0.0, 0.0, -0.060), pelr=(0, 5, 0), ch=(-4 * k, 15, 0), hd=(-3 * k, 34, 0))
    key(HANGS - 6, (S(0.50, k * 0.06, -0.02), (-50 * k, 40), 0.0), pel=(0.05, 0.0, -0.055), pelr=(-6 * k, 6, 0), ch=(-12 * k, 13, 0), hd=(0, 6, 0), **arm)
    key(HANGS, (S(0.52, k * 0.05, -0.045), (-50 * k, 40), 0.1), pel=(0.055, 0.0, -0.060), ch=(-13 * k, 14, 0), hd=(0, 8, 0))
    key(HANGS + 14, (S(0.51, k * 0.05, -0.05), (-52 * k, 38), 0.9), pel=(0.05, 0.0, -0.062), pelr=(-6 * k, 6, 0), ch=(-12 * k, 14, 0), hd=(0, 11, 2), **arm)
    key(98, (S(0.24, k * 0.20, -0.36), (-30 * k, 10), 0.8), pel=(-0.01, 0.0, -0.080), pelr=(0, 6, 0), ch=(0, 13, 0), hd=(0, 22, 3), **arm)
    # Down: the one knee, the other, and back onto the heels.
    key(112, (S(0.20, k * 0.24, -0.42), (-20 * k, 0), 0.7), pel=(-0.02, 0.0, -0.360), pelr=(0, 16, 0), ch=(0, 30, 0), hd=(0, 36, 2))
    flat = dict(rh=S(0.14, -0.25, -0.465), wd=(8, 0), er=4) if not bow else {k: v for k, v in BOW_HAND.items() if k != "lo"}
    key(122, (S(0.26, k * 0.17, -0.40), (-40 * k, 0), 0.8), pel=(-0.06, 0.0, -0.560), pelr=(0, 16, 0), ch=(-6 * k, 44, 7 * k), hd=(-4 * k, 40, 0), **dict(flat, **({"rh": S(0.17, -0.28, -0.43)} if weapon else {})))
    for t in (128, 132):
        key(t, None, pel=(-0.08, 0.0, -0.612), pelr=(0, 16, 2 * k), ch=(-7 * k, 52, 11 * k), hd=(-6 * k, 46, 0), **flat)
    if weapon:
        c.key(t=123, ow=0.0, rg=1.0)
        c.key(t=128, ow=1.0)
        c.key(t=131, rg=1.0)
        c.key(t=138, rg=0.0)
        c.key(t=0, edge=ready.get("edge") or (0.0, 0.0, -1.0))
        c.key(t=122, edge=(0.0, 1.0, -0.2) if style == "katana" else (0.0, 0.0, -1.0))
        c.key(t=134, rh=flat["rh"], wd=flat["wd"], ro=0.0)
    rests = dict(RESTS)
    if bow:
        for name_ in ("lh", "ld", "lo"):
            rests.pop(name_)
        rests.update(lo=0.0, **flat)
    c.key(t=150, **upper(shifted(rests, ch=(0, -8, 0), hd=(0, -22, 0))))
    c.key(t=176, **upper(rests))
    down = lambda s, pitch, up: (RESTS["f" + s][0], RESTS["f" + s][1], RESTS["f" + s][2], pitch, up)
    first, last = ("r", "l") if lead == "l" else ("l", "r")
    c.key(t=0, fl=ready["fl"], fr=ready["fr"])
    c.step(first, 6, 18, (-0.05, 0.115 if first == "l" else -0.115, 10 if first == "l" else -10), lift=0.03)
    c.step(last, 18, 30, (0.02, 0.115 if last == "l" else -0.115, 10 if last == "l" else -10), lift=0.03)
    c.step(last, 100, 108, (0.20, 0.12 if last == "l" else -0.12, 6 if last == "l" else -6), lift=0.03)
    c.key(t=102, **{"f" + first: (-0.05, 0.115 if first == "l" else -0.115, 10 if first == "l" else -10, 6, 0)})
    c.key(t=112, **{"f" + first: (-0.20, 0.10 if first == "l" else -0.10, 4 if first == "l" else -4, 58, 0)})
    c.key(t=126, **{"f" + first: down(first, 100, 0.0)})
    c.key(t=138, **{"f" + first: down(first, 158, 0.075)})
    c.key(t=116, **{"f" + last: (0.20, 0.12 if last == "l" else -0.12, 6 if last == "l" else -6, 0, 0)})
    c.key(t=124, **{"f" + last: (-0.10, 0.10 if last == "l" else -0.10, 4 if last == "l" else -4, 50, 0.03)})
    c.key(t=134, **{"f" + last: down(last, 120, 0.02)})
    c.key(t=142, **{"f" + last: down(last, 158, 0.075)})
    c.key(t=176, fl=RESTS["fl"], fr=RESTS["fr"])
    return c


@free
def old_settle():
    return settled("old_settle", "katana", KATANA_READY, KATANA, SWORD_LIES)


@free
def old_settle_spear():
    return settled("old_settle_spear", "spear", SPEAR_READY, SPEAR, SPEAR_LIES)


@free
def old_settle_bow():
    return settled("old_settle_bow", "bow", BOW_READY)
