"""Gensai counts. Every clip of his is on the beat, and none of them is about a person: the rod marks the time, the short gun is a correction,
and the cannon is loaded in the same three calls as every other gun on the platform.
"""
import math

from mathutils import Vector

from anim_bake import GROUND, Shown
from anim_keys import Clip, sphere as S
from anim_moves import MOVES, free, move, upper
from anim_pose import moved, shifted
from anim_rig import direction, perpendicular, rolled
from anim_style_gensai import BACK, BORE, CANNON, GENSAI_READY, PISTOL, RAMROD, SASH

FREE_LEFT = dict(lh=GENSAI_READY["lh"], ld=GENSAI_READY["ld"], el=GENSAI_READY["el"], lo=GENSAI_READY["lo"])


def worn(what, first, last):
    spec, bone, u, under, place = what
    return Shown(spec, None, bone, first, last, worn=(u, under, place))


# --- The baton ---------------------------------------------------------------------------------------------------------------------------------

UP = dict(GENSAI_READY, pel=(0.01, 0.0, -0.035), pelr=(-16, -2, 0), ch=(-22, -7, -3), hd=(0, 2, 1), fl=(0.16, 0.10, 4, 0, 0), fr=(-0.16, -0.11, -44, 0, 0),
          rh=S(0.04, -0.17, 0.46), wd=(10, 86), er=10)
CUT = dict(GENSAI_READY, pel=(0.10, 0.0, -0.110), pelr=(-22, 5, 0), ch=(-32, 10, -2), hd=(0, 0, 0), fl=(0.30, 0.10, 2, 0, 0), fr=(-0.16, -0.11, -44, 14, 0),
           rh=S(0.50, -0.18, -0.02), wd=(-3, -4), er=4)


@free
def gensai_fan():
    """The rod goes up and stays up, as straight as a mast: everybody on the platform is looking at it. In the last eighteen ticks it leans
    back, he rises on his toes with it, and it comes down on the tick on which they fire."""
    c = Clip("gensai_fan", "gensai", frames=78)
    r = GENSAI_READY
    c.key(t=0, pose=r)
    c.key(t=7, **upper(dict(shifted(r, pel=(-0.02, 0, -0.025), ch=(-6, 4, 0)), rh=S(0.20, -0.33, -0.30), wd=(-20, -4), er=12)))
    c.key(t=16, **upper(dict(UP, wd=(6, 92))))
    c.key(t=22, **upper(UP))
    c.key(t=40, **upper(shifted(UP, pel=(0, 0, 0.004), ch=(0, -1.0, 0))))
    c.key(t=58, **upper(UP))
    c.key(t=68, **upper(dict(shifted(UP, pel=(-0.03, 0, 0.020), ch=(-4, -6, -1)), rh=S(-0.02, -0.18, 0.46), wd=(6, 116))))
    c.key(t=73, **upper(dict(shifted(UP, pel=(0.03, 0, -0.010), ch=(-2, 6, 0)), rh=S(0.18, -0.18, 0.42), wd=(3, 92))))
    c.key(t=78, **upper(CUT))
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("l", 4, 13, UP["fl"][:3], lift=0.03)
    c.key(t=16, fr=r["fr"])
    c.key(t=22, fr=UP["fr"])
    c.key(t=60, fl=UP["fl"], fr=UP["fr"])
    c.key(t=68, fl=UP["fl"][:3] + (10, 0.0), fr=UP["fr"][:3] + (18, 0.0))
    c.key(t=71, fl=(0.20, 0.10, 4, -10, 0.03))
    c.key(t=76, fl=(0.30, 0.10, 2, -8, 0.0))
    c.key(t=78, fl=CUT["fl"], fr=CUT["fr"])
    return c


@free
def gensai_volley():
    """They fire. He does not blink; the rod stays where it is until the smoke has gone past him, and then it is a rod again."""
    c = Clip("gensai_volley", "gensai", frames=42)
    r = GENSAI_READY
    c.key(t=0, pose=CUT)
    c.key(t=3, **upper(dict(shifted(CUT, pel=(-0.012, 0, 0), ch=(0, -2.5, 0)), wd=(-3, 2))))
    c.key(t=8, **upper(CUT))
    c.key(t=22, **upper(shifted(CUT, pel=(0, 0, 0.004), ch=(0, -1, 0))))
    c.key(t=42, pose=r)
    c.key(t=22, fl=CUT["fl"], fr=CUT["fr"])
    c.key(t=30, fr=r["fr"][:3] + (4, 0))
    c.step("l", 25, 38, r["fl"][:3], lift=0.03)
    return c


@free
def gensai_count():
    """One call, seventy ticks. The rod falls on the first of them and stops dead at the height of the belt, and the chin goes with it; then it
    climbs back, evenly, like the arm of a scale that is being loaded. Whoever watches it knows how long is left."""
    c = Clip("gensai_count", "gensai", frames=70, loop=True)
    r = dict(GENSAI_READY, rh=S(0.33, -0.23, -0.24), er=4)
    beat = lambda t, hand, el, chin=0.0, body=0.0: c.key(t=t, **dict(shifted(r, pel=(0, 0, body), ch=(0, -120 * body, 0)), rh=S(*hand), wd=(2, el), hd=(0, 1 + chin, 0)))
    beat(0, (0.40, -0.23, -0.17), -3, 8, -0.012)
    beat(3, (0.395, -0.23, -0.18), 5, 7, -0.012)
    beat(7, (0.395, -0.23, -0.18), 1, 4, -0.008)
    beat(18, (0.39, -0.23, -0.18), 4, 0, 0.0)
    beat(36, (0.36, -0.24, -0.14), 36, -1, 0.004)
    beat(54, (0.31, -0.25, -0.07), 68, -2, 0.007)
    beat(62, (0.28, -0.25, -0.03), 82, -3, 0.009)
    beat(66, (0.29, -0.25, -0.02), 80, -1, 0.004)
    return c


@free
def gensai_empty():
    """The row that keeps silent. He gives the sign all the same, for the count says so, and nothing comes. The rod sinks until it points at the
    ground beside his foot, the chin goes up, and he looks at the place on the platform where there ought to be smoke. One second, with
    nothing before him: whoever is near takes it."""
    c = Clip("gensai_empty", "gensai", frames=60)
    r = GENSAI_READY
    looks = dict(r, pel=(0.015, 0.0, -0.030), pelr=(-4, -1, 0), ch=(-6, -4, 0), hd=(0, -9, 0), fl=(0.13, 0.095, 6, 0, 0), fr=(-0.12, -0.11, -42, 0, 0),
                 rh=S(0.13, -0.29, -0.49), wd=(14, -56), er=6)
    c.key(t=0, pose=r)
    c.key(t=5, **upper(dict(shifted(r, pel=(0, 0, 0.006), ch=(-3, -3, 0), hd=(0, -3, 0)), rh=S(0.20, -0.25, -0.18), wd=(8, 26))))
    c.key(t=11, **upper(dict(shifted(r, pel=(0.03, 0, -0.022), ch=(4, 6, 0), hd=(0, -4, 0)), rh=S(0.40, -0.23, -0.20), wd=(4, -10))))     # now
    c.key(t=20, **upper(shifted(looks, pel=(0, 0, -0.004), ch=(1, 2, 0), hd=(2, 4, 0))))
    c.key(t=27, **upper(looks))
    c.key(t=38, **upper(shifted(looks, ch=(0, -0.6, 0), hd=(5, -1, 4))))
    c.key(t=46, **upper(shifted(looks, ch=(0, 0.4, 0), hd=(6, 0, 5))))
    c.key(t=60, **upper(shifted(looks, pel=(-0.005, 0, -0.012), ch=(-4, 1, 0), hd=(1, 6, 1))))
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.key(t=60, fl=r["fl"], fr=r["fr"])
    return c


@free
def gensai_pot():
    """A fire pot over the stone, out of his own sleeve. The core has it in the air on the first tick, so the left hand is already on its way up;
    he does not bend for it and he does not look after it."""
    c = Clip("gensai_pot", "gensai", frames=40)
    r = GENSAI_READY
    c.key(t=0, pose=dict(shifted(r, pel=(0.01, 0, -0.030), pelr=(6, 3, 0), ch=(10, 8, 0), hd=(-2, 0, 0)), lh=S(0.24, 0.24, -0.34), ld=(-60, 30), el=6, lo=0.5))
    c.key(t=4, **upper(dict(shifted(r, pel=(0.045, 0, -0.012), pelr=(-10, 1, 0), ch=(-18, -4, 1), hd=(2, -3, 0)), lh=S(0.47, 0.13, 0.05), ld=(-86, 14), el=4, lo=1.5)))
    c.key(t=9, **upper(dict(shifted(r, pel=(0.050, 0, 0.004), pelr=(-14, -1, 0), ch=(-26, -9, 2), hd=(4, -6, 0)), lh=S(0.40, 0.10, 0.27), ld=(-96, 30), el=6, lo=1.6)))
    c.key(t=16, **upper(dict(shifted(r, pel=(0.040, 0, 0.0), pelr=(-12, 0, 0), ch=(-22, -6, 1), hd=(3, -4, 0)), lh=S(0.40, 0.13, 0.16), ld=(-90, 20), el=6, lo=1.0)))
    c.key(t=28, **upper(dict(shifted(r, pel=(0.010, 0, 0.0), ch=(-4, 0, 0)), lh=S(0.10, 0.27, -0.28), ld=(-70, 0), el=20, lo=0.6)))
    c.key(t=40, pose=r)
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.key(t=30, fl=r["fl"], fr=r["fr"])
    return c


# --- The rod on somebody ------------------------------------------------------------------------------------------------------------------------

ROUND = dict(GENSAI_READY, pel=(0.30, 0.02, -0.170), pelr=(26, 7, 0), ch=(44, 8, -4), hd=(0, 3, 0), rh=S(0.20, 0.34, -0.06), wd=(128, 6), er=6, lh=S(-0.08, 0.32, -0.36), ld=(10, 12), el=0, lo=0.2,
             fl=(-0.10, 0.12, 30, 28, 0), fr=(0.46, -0.10, -4, 0, 0))


@move("gensai_ramrod_1", "gensai", of="gensai_ramrod_1", strikes=("main", 0.965))
def ramrod_1(c, L):
    """The left hand leaves his back and points at the place, the rod goes out behind him at the level of the belt; then one long step and a flat
    stroke through everything that stands there. It is a schoolmaster's stroke: from the shoulder, without hurry, and it does not stop. The rod
    is on the line when the core first strikes: the capsule leaps a whole metre from then on, and he and his feet go with it."""
    r = GENSAI_READY
    c.key(w=0, pose=r)
    c.key(w=0.30, pel=(-0.05, -0.02, -0.11), pelr=(-34, 2, 0), ch=(-52, 0, 3), hd=(2, 3, 0), rh=S(0.0, -0.44, -0.18), wd=(-96, 6), er=6, lh=S(0.30, 0.18, -0.10), ld=(-60, 40), el=8, lo=0.8)
    c.key(w=0.62, pel=(-0.09, -0.03, -0.13), pelr=(-50, 0, 0), ch=(-84, -5, 6), hd=(4, 4, 2), rh=S(-0.26, -0.36, -0.04), wd=(-164, 14), er=14, lh=S(0.42, 0.08, 0.0), ld=(-80, 60), lo=1.0)
    c.key(w=0.78, pel=(-0.06, -0.03, -0.14), pelr=(-50, 0, 0), ch=(-86, -5, 6), rh=S(-0.27, -0.35, -0.03), wd=(-166, 14))
    c.key(w=0.90, pel=(0.04, -0.01, -0.15), pelr=(-26, 4, 0), ch=(-54, 4, 3), hd=(2, 4, 0), rh=S(0.06, -0.48, -0.04), wd=(-104, 6), er=10, lh=S(0.26, 0.26, -0.12), ld=(-40, 30), el=4, lo=0.6)
    c.key(a=0.0, pel=(0.12, 0.0, -0.155), pelr=(-4, 7, 0), ch=(-14, 9, 0), hd=(0, 4, 0), rh=S(0.40, -0.30, -0.05), wd=(-20, 2), er=8, lh=S(0.06, 0.36, -0.26), ld=(-4, 16), el=0, lo=0.4)
    c.key(a=0.5, pel=(0.12 + 0.48 * L, 0.01, -0.160), pelr=(12, 9, 0), ch=(16, 10, -2), rh=S(0.44, -0.02, -0.06), wd=(26, 1), er=6, lh=S(-0.04, 0.36, -0.33), ld=(8, 12))
    c.key(a=1.0, pel=(0.20 + 0.94 * L, 0.02, -0.17), pelr=(22, 8, 0), ch=(36, 9, -3), rh=S(0.38, 0.27, -0.06), wd=(78, 3))
    end = moved(ROUND, f=L)
    c.key(r=0.6, **upper(end))
    c.key(r=1.0, pose=end)
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("l", dict(w=0.10), dict(w=0.36), (0.16, 0.10, 2), lift=0.03)
    c.key(w=0.62, fr=r["fr"])
    c.key(w=0.72, fr=(-0.10, -0.12, -40, 34, 0.02))
    c.key(w=0.88, fr=(0.24, -0.11, -20, 4, 0.08))
    c.key(a=0.0, fr=(0.40 + 0.06 * L, -0.10, -8, -8, 0.06), fl=(0.16, 0.10, 2, 30, 0.0))
    c.key(a=0.25, fl=(0.10 + 0.08 * L, 0.10, 6, 44, 0.03))
    c.key(a=0.5, fr=(0.42 + 0.60 * L, -0.10, -6, -10, 0.05), fl=(-0.02 + 0.30 * L, 0.11, 12, 48, 0.07))
    c.key(a=0.9, fr=(0.46 + 0.98 * L, -0.10, -4, -8, 0.0))
    c.key(a=1.0, fr=end["fr"], fl=(-0.12 + 0.80 * L, 0.12, 24, 44, 0.06))
    c.key(r=0.35, fl=(-0.10 + 0.98 * L, 0.12, 30, 32, 0.0))
    c.key(r=0.6, fl=end["fl"])


@move("gensai_ramrod_2", "gensai", of="gensai_ramrod_2", strikes=("main", 0.965))
def ramrod_2(c, L):
    """Back the way it came, but from above: the rod climbs over the left shoulder and falls across, from collar to knee."""
    r = GENSAI_READY
    c.key(w=0, pose=ROUND)
    c.key(w=0.34, pel=(0.28, 0.03, -0.12), pelr=(34, 3, 0), ch=(58, 0, -9), hd=(2, 4, 0), rh=S(0.18, 0.22, 0.20), wd=(140, 46), er=36, lh=S(-0.10, 0.32, -0.34), ld=(14, 14), el=0, lo=0.2)
    c.key(w=0.66, pel=(0.26, 0.03, -0.11), pelr=(38, 1, 0), ch=(64, -5, -11), hd=(4, 4, 0), rh=S(0.14, 0.18, 0.31), wd=(150, 62), er=40)
    c.key(a=0.0, pel=(0.38, 0.0, -0.16), pelr=(16, 7, 0), ch=(24, 9, -4), hd=(0, 4, 0), rh=S(0.44, 0.17, 0.20), wd=(48, 20), er=20, lh=S(-0.06, 0.34, -0.32), ld=(10, 12))
    c.key(a=0.5, pel=(0.42, -0.01, -0.19), pelr=(-2, 11, 0), ch=(-6, 18, 0), rh=S(0.51, -0.10, -0.02), wd=(0, -6), er=8, lh=S(-0.16, 0.30, -0.32), ld=(20, 20))
    c.key(a=1.0, pel=(0.43, -0.01, -0.21), pelr=(-16, 13, 0), ch=(-30, 22, 3), rh=S(0.40, -0.38, -0.22), wd=(-64, -20), er=0)
    c.key(r=0.14, pel=(0.42, -0.01, -0.22), pelr=(-26, 12, 0), ch=(-48, 20, 5), hd=(2, 0, 0), rh=S(0.12, -0.46, -0.28), wd=(-112, -20))
    c.key(r=0.32, pel=(0.38, 0.0, -0.19), pelr=(-24, 9, 0), ch=(-42, 14, 3), rh=S(0.12, -0.42, -0.32), wd=(-88, -22), lh=S(-0.10, 0.28, -0.40), ld=(-30, 20))
    c.key(r=0.70, pel=(0.12, 0.0, -0.09), pelr=(-16, 3, 0), ch=(-22, 3, 0), hd=(0, 1, 0), rh=S(0.16, -0.30, -0.36), wd=(-20, -22), **FREE_LEFT)
    c.key(r=1.0, pose=r)
    c.key(t=0, fl=ROUND["fl"], fr=ROUND["fr"])
    c.key(w=0.70, fl=ROUND["fl"], fr=ROUND["fr"])
    c.key(w=0.86, fr=(0.52, -0.10, -4, -8, 0.05))
    c.key(a=0.0, fr=(0.62, -0.10, -4, -8, 0.0))
    c.key(a=0.5, fr=(0.62, -0.10, -4, 0, 0.0), fl=(-0.10, 0.12, 30, 40, 0))
    c.key(r=0.34, fr=(0.62, -0.10, -4, 0, 0.0), fl=(-0.10, 0.12, 30, 40, 0))
    c.step("r", dict(r=0.36), dict(r=0.62), r["fr"][:3], lift=0.06, out=-6.0, land=14.0)
    c.step("l", dict(r=0.66), dict(r=0.90), r["fl"][:3], lift=0.04)


@move("gensai_push", "gensai", of="gensai_push", strikes=("main", 0.24))
def push(c, L):
    """Not a blow: he takes the rod across in both hands, draws it to his collar with the elbows out like a gate, and walks through you."""
    r = GENSAI_READY
    c.key(w=0, pose=r)
    c.key(w=0.24, pel=(-0.03, 0.0, -0.12), pelr=(-12, 3, 0), ch=(-14, 5, 0), hd=(0, 2, 0), rh=S(0.34, -0.25, -0.22), wd=(66, 4), er=10, lh=S(0.32, 0.26, -0.22), ld=(80, 0), kf=(0.8, 0, 0.2), lg=0.0, el=10, lo=0.8)
    c.key(w=0.40, lg=1.0, at=0.50, lo=0.0, rh=S(0.30, -0.25, -0.10), wd=(88, 2))
    c.key(w=0.66, pel=(-0.17, 0.0, -0.19), pelr=(-10, -4, 0), ch=(-10, -9, 0), hd=(0, 14, 0), rh=S(0.19, -0.25, 0.02), wd=(90, 2), er=44, el=44)
    c.key(w=0.84, pel=(-0.18, 0.0, -0.21), pelr=(-10, -5, 0), ch=(-10, -11, 0), hd=(0, 15, 0), rh=S(0.18, -0.25, 0.02), wd=(90, 2), at=0.50)
    c.key(a=0.0, pel=(0.52, 0.0, -0.18), pelr=(4, 14, 0), ch=(-2, 26, 0), hd=(0, 0, 0), rh=S(0.44, -0.25, 0.04), wd=(90, 0), er=26, el=26)
    c.key(a=0.6, pel=(0.59, 0.0, -0.185), pelr=(6, 17, 0), ch=(0, 31, 0), rh=S(0.47, -0.25, 0.06), wd=(90, 0), er=12, el=12)
    c.key(a=1.0, pel=(0.60, 0.0, -0.185), rh=S(0.47, -0.25, 0.06), wd=(90, 0), ch=(0, 32, 0))
    c.key(r=0.18, pel=(0.55, 0.0, -0.17), pelr=(4, 14, 0), ch=(0, 26, 0), rh=S(0.45, -0.25, 0.04), wd=(90, 0), lg=1.0)
    c.key(r=0.46, pel=(0.32, 0.0, -0.10), pelr=(-4, 5, 0), ch=(-6, 6, 0), hd=(0, 1, 0), rh=S(0.30, -0.26, -0.16), wd=(74, 0), at=0.44, lg=1.0, er=10, el=10)
    c.key(r=0.58, lg=0.0, lh=S(0.24, 0.26, -0.20), ld=(80, 0), kf=(0.8, 0, 0.2), lo=0.8)
    c.key(r=0.78, lh=S(0.06, 0.28, -0.40), ld=(-20, 10), kf=(0, 0, 0))
    c.key(r=1.0, pose=r)
    c.key(w=0.0, kf=(0, 0, 0))
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("r", dict(w=0.30), dict(w=0.60), (-0.32, -0.13, -50), lift=0.03)
    c.step("l", dict(w=0.62), dict(w=0.82), (0.27, 0.12, 16), lift=0.03)
    c.key(w=0.70, fr=(-0.32, -0.13, -50, 0, 0))
    c.key(w=0.78, fr=(-0.22, -0.13, -44, 44, 0.05))
    c.key(w=0.90, fr=(0.28, -0.12, -20, 20, 0.11))
    c.key(a=0.0, fr=(0.72, -0.11, -8, -10, 0.0), fl=(0.27, 0.12, 16, 8, 0))
    c.key(a=0.6, fr=(0.72, -0.11, -8, 0, 0.0), fl=(0.27, 0.12, 16, 28, 0))
    c.key(r=0.20, fr=(0.72, -0.11, -8, 0, 0.0), fl=(0.27, 0.12, 16, 26, 0))
    c.step("r", dict(r=0.24), dict(r=0.52), r["fr"][:3], lift=0.06, out=-6.0, land=14.0)
    c.step("l", dict(r=0.56), dict(r=0.82), r["fl"][:3], lift=0.03, out=-6.0, land=12.0)


GRIP = dict(lh=S(0.141, 0.098, -0.303), ld=(-94.5, -20.2), eo=(0.327, 0.304, -0.895))       # of the pistol where it sits in the sash


SASHED = sum(MOVES["move_gensai_pistol"][k] for k in ("startup", "active", "recovery")) - 12                # it is back in the sash


@move("gensai_pistol", "gensai", of="gensai_pistol", strikes=("off", 0.36), off=PISTOL, shows=[worn(SASH, 0, 9), Shown(PISTOL, "off", "hand_l", 10, SASHED - 1, read=30), worn(SASH, SASHED, None)])
def pistol(c, L):
    """He turns his left side to you, thin as a post, and the arm comes up with the short gun until it is one straight line from the eye to the
    muzzle. Then nothing moves for as long as it takes to say a number."""
    r = GENSAI_READY
    c.key(w=0, pose=dict(r, eo=(0.30, 0.0, -0.95)))
    c.key(t=9, **upper(dict(shifted(r, pel=(-0.01, 0, -0.015), ch=(4, 5, 0)), hd=(0, 3, 0), **GRIP, el=10, lo=0.0)))
    c.key(t=11, **GRIP, lo=0.0)
    c.key(t=18, **upper(dict(shifted(r, ch=(-22, -3, 0)), hd=(0, 0, 0), lh=S(0.24, 0.14, -0.12), ld=(-46, 34), eo=(0.5, -0.4, -0.7), el=16, lo=0.0, rh=S(0.02, -0.34, -0.38), wd=(-60, -28))))
    aim = dict(r, pel=(0.0, -0.01, -0.050), pelr=(-58, 0, 0), ch=(-76, -3, 0), hd=(-3, 1, 6), rh=S(-0.18, -0.30, -0.40), wd=(-150, -34), er=0, lh=S(0.49, 0.10, 0.03), ld=(0, 0), eo=(0.0, 0.0, -1), el=0, lo=0.0,
               fl=(0.20, 0.06, -8, 0, 0), fr=(-0.17, -0.07, -74, 0, 0))
    c.key(t=28, **upper(dict(aim, ld=(1, 6), lh=S(0.47, 0.10, 0.08))))
    c.key(t=33, **upper(aim))
    c.key(t=44, **upper(shifted(aim, pel=(0.004, 0, 0.002), ch=(0, 0.6, 0))))
    c.key(a=0.0, **upper(aim))
    c.key(a=1.0, **upper(dict(shifted(aim, pel=(-0.012, 0, 0), ch=(-2, -2, 0)), lh=S(0.45, 0.10, 0.07), ld=(-2, 16))))
    c.key(r=0.06, **upper(dict(shifted(aim, pel=(-0.03, 0, 0), ch=(-4, -5, 0)), lh=S(0.42, 0.10, 0.14), ld=(-4, 34), eo=(0.3, 0, -1))))
    c.key(r=0.22, **upper(dict(aim, lh=S(0.45, 0.10, 0.04), ld=(0, 8), eo=(0.0, 0.0, -1))))
    c.key(r=0.32, **upper(dict(aim, lh=S(0.44, 0.11, 0.02), ld=(2, 10))))
    c.key(r=0.46, **upper(dict(shifted(r, ch=(-20, -2, 0)), lh=S(0.24, 0.14, -0.12), ld=(-46, 34), eo=(0.5, -0.4, -0.7), el=16, lo=0.0, rh=S(0.02, -0.33, -0.38), wd=(-50, -26))))
    c.key(t=SASHED - 2, **upper(dict(shifted(r, pel=(-0.01, 0, -0.015), ch=(4, 5, 0)), hd=(0, 5, 0), **GRIP, el=10, lo=0.0)))
    c.key(t=SASHED + 1, **GRIP, lo=0.0, el=10)
    c.key(r=1.0, pose=dict(r, eo=(0.30, 0.0, -0.95)))
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("r", 12, 22, aim["fr"][:3], lift=0.03)
    c.step("l", 20, 30, aim["fl"][:3], lift=0.03)
    c.key(r=0.30, fl=aim["fl"], fr=aim["fr"])
    c.step("l", dict(r=0.36), dict(r=0.58), r["fl"][:3], lift=0.03)
    c.step("r", dict(r=0.60), dict(r=0.80), r["fr"][:3], lift=0.03)


# --- The cannon --------------------------------------------------------------------------------------------------------------------------------

# While both hands are on the cannon the rod stands in the sash at his right hip and leans outwards past his shoulder: he turns his right side away
# to shoot, and a rod that went straight up his back would then seem to grow out of his head.
HUNG_ROD = (RAMROD, "pelvis", (-0.30, -0.42, 0.86), (1.0, 0.0, 0.35), (0.005, -0.205, 1.020))
STOOD = dict(ob=(0.370, 0.035, 0.262), od=(8, 97), oe=(1, 0.0, 0.1))                  # on its butt before him
MOUTH = 0.72
LOW, HIGH, AIM = 0.06, 0.53, 0.33                                                 # where along it the left hand has it: from the back, standing, at the hip
HIP = dict(GENSAI_READY, pel=(-0.06, 0.0, -0.240), pelr=(-30, 6, 0), ch=(-42, 14, 0), hd=(-2, 2, 3), fl=(0.34, 0.12, 0, 0, 0), fr=(-0.38, -0.14, -60, 0, 0),
           ob=(0.030, -0.240, 0.800), od=(0, 0), oe=(0, 0, -1), ow=1.0, lg=1.0, at=AIM, lo=0.0, rg=1.0, rat=0.0, rup=0.0, er=14, el=-4)
WORN0 = dict(ob=(-0.197, -0.023, 0.963), od=(71.4, 65.0), oe=(0.942, -0.335, 0.008))        # where BACK is while he stands,
WORN = dict(ob=(-0.195, 0.028, 0.967), od=(23.4, 64.8), oe=(0.790, -0.566, -0.236))                 # and when he has bent to take it


def slid(c, start, end, low, high):
    """The cannon slides through the left fist, evenly, as a row of Shown with `run` does."""
    for t in range(start, end + 1):
        c.key(t=t, at=low + (high - low) * (t - start) / (end - start), lg=1.0)


def round_the_hip(c, when, ahead, last=23):
    """The cannon comes from his back round the left hip and stands before him; `when` gives the frame for one of these steps and `ahead`
    how far he has moved; `last` is the step in which he still has it in the air. The fist rolls about the barrel on the way, or the wrist would break: `roll` is the side of the barrel that lies
    in the palm, counted round it from straight ahead."""
    for t, ob, od, roll in ((8, WORN["ob"], WORN["od"], 329), (10, (-0.06, 0.13, 0.905), (0, 60), 320), (11, (-0.02, 0.18, 0.89), (-6.6, 58.6), 338),
                            (12, None, None, 12), (13, None, None, 52), (14, (0.18, 0.20, 0.69), (7.5, 64.7), 78), (16, None, None, 98),
                            (18, (0.32, 0.20, 0.54), (10.5, 71.0), 82), (20, None, None, 60), (21, None, None, 40), (23, STOOD["ob"], STOOD["od"], 0)):
        if t > last:
            break
        if ob:
            c.key(t=when(t), ob=(ob[0] + ahead(t), ob[1], ob[2]), od=od)
        lie = od or (7, 72)
        across = perpendicular(Vector((1, 0, 0)), direction(*lie))
        c.key(t=when(t), oe=tuple(rolled(across, direction(*lie), roll)))


# How far he bends while the cannon goes round his left side.
BOWED = dict(pel=(-0.01, 0.0, -0.085), pelr=(-20, 5, 0), ch=(-34, 13, 4), hd=(6, 2, 0))
REACH = dict(rh=S(-0.161, -0.136, -0.267), wd=(38.0, 117.8), er=10)                        # the right hand at the rod in the sash


HUNG_ON = dict(STOOD, ob=(-0.070, 0.0, 0.262))                                         # and after the shot, two steps further back
FAR = dict(fl=(-0.16, 0.13, 4, 0, 0), fr=(-0.80, -0.15, -58, 0, 0))


def slung(first):
    """What is seen of the cannon and the rod while he does what slings() writes, from the frame `first`."""
    return [Shown(CANNON, "thing", "hand_l", first + 4, first + 11, read=first + 4, run=HIGH - LOW), Shown(CANNON, "thing", "hand_l", first + 12, first + 19, read=first + 16),
            worn(BACK, first + 20, None), Shown(RAMROD, "main", "hand_r", first + 31, None, read=first + 43)]


def slings(c, first):
    """He hangs on the standing cannon (HUNG_ON, with both hands and his feet at FAR). In 47 frames it is on his back and the rod in his hand."""
    r, t = GENSAI_READY, lambda k: first + k
    c.key(t=t(0), **HUNG_ON, at=HIGH, rg=1.0)
    slid(c, t(4), t(11), HIGH, LOW)
    round_the_hip(c, lambda k: t(27 - k), lambda k: -0.28 - 0.16 * (k - 8) / 15)
    c.key(t=t(7), rg=1.0, rat=MOUTH - 0.05, pel=(-0.40, 0, -0.15), ch=(-12, 26, 4), hd=(4, 20, 0))
    c.key(t=t(4), rg=1.0)
    c.key(t=t(9), rg=0.0, rh=S(0.24, -0.26, -0.10), wd=(10, 60), er=10)
    c.key(t=t(12), pel=(-0.35, 0, -0.12), pelr=(-16, 7, 0), ch=(-25, 17, 4), hd=(4, 12, 0), el=4)
    c.key(t=t(19), **dict(BOWED, pel=(-0.29, 0.0, -0.085)), lg=1.0, at=LOW, el=16)
    c.key(t=t(21), **dict(WORN, ob=(WORN["ob"][0] - 0.28, *WORN["ob"][1:])), lg=1.0, at=LOW)
    drawn = dict(rh=S(-0.082, -0.187, -0.283), wd=(40.5, 119.4), er=10)
    c.key(t=t(30), **drawn, lg=0.0, **FREE_LEFT, pel=(-0.16, 0, -0.07), ch=(-20, 4, 0), hd=(0, 3, 0))
    c.key(t=t(31), **drawn)
    c.key(t=t(47), pose=dict(r, **WORN0, rg=0.0, ow=1.0))
    c.key(t=t(1), fl=FAR["fl"], fr=FAR["fr"])
    c.step("r", t(3), t(13), (-0.40, -0.12, -44), lift=0.05)
    c.step("l", t(16), t(28), r["fl"][:3], lift=0.05)
    c.step("r", t(29), t(41), r["fr"][:3], lift=0.05)


# The cannon again: the core's three lengths, and the frame from which its match burns white (white_from in the boss's tuning).
GUN = MOVES["move_gensai_cannon"]
WHITE, SHOT = 58, GUN["startup"]
SPENT = SHOT + GUN["active"]                                                              # and from here on he may not strike


@move("gensai_cannon", "gensai", of="gensai_cannon", thing=CANNON, strikes=("thing", 0.72, -BORE), cut=(24, WHITE - 5, WHITE + 10),
      shows=[worn(BACK, 0, 7), Shown(CANNON, "thing", "hand_l", 8, 15, read=12), Shown(CANNON, "thing", "hand_l", 16, 23, read=16, run=LOW - HIGH), Shown(CANNON, "thing", "hand_l", 24, WHITE - 10, read=35),
             Shown(CANNON, "thing", "hand_l", WHITE - 9, WHITE + 1, read=WHITE - 9, run=HIGH - AIM), Shown(CANNON, "thing", "hand_l", WHITE + 2, SPENT + 8, read=WHITE + 24),
             Shown(CANNON, "thing", "hand_l", SPENT + 9, SPENT + 16, read=SPENT + 9, run=AIM - LOW), Shown(CANNON, "thing", "hand_l", SPENT + 17, SPENT + 30, read=SPENT + 24), worn(BACK, SPENT + 31, None),
             Shown(RAMROD, "main", "hand_r", 0, WHITE - 5, read=30), worn(HUNG_ROD, WHITE - 4, SPENT + 39), Shown(RAMROD, "main", "hand_r", SPENT + 40, None, read=SPENT + 48)])
def cannon(c, L):
    """Three calls again, only faster. Off the back and onto its butt; powder and two strokes with the rod that stands up over his head; and when
    the match turns white, ten kilos of iron come up to the hip and he sits down behind them. From there on nothing moves but the muzzle, which
    begins to shake. The shot throws him a step back with the muzzle at the sky. He lets it fall round his left side onto his back again, the
    way it came, and draws the rod: he has been open for as long as that takes, and not longer.

    Who strikes him before the match is white makes him fire half a second later, wherever he is with the loading: the gun comes off his back
    in a hurry if it is not standing before him yet, `cut` leaves out the powder and the rod, he snatches the gun up, and what is missing is
    taken from the time in which he aims."""
    r, w, e = GENSAI_READY, WHITE, SPENT
    c.key(t=0, pose=dict(r, **WORN0, ow=1.0, rg=0.0, rat=MOUTH + 0.26, rup=BORE, at=LOW))
    c.key(t=7, **upper(dict(r, **BOWED, rh=S(0.20, -0.30, -0.28), wd=(6, 24), lg=1.0, at=LOW, lo=0.0)), **WORN)
    c.key(t=6, lg=1.0, at=LOW, lo=0.0, el=16)
    round_the_hip(c, lambda k: k, lambda k: 0.0)
    c.key(t=15, el=4)
    slid(c, 16, 23, LOW, HIGH)
    load = dict(pel=(-0.03, 0.0, -0.115), pelr=(-12, 7, 0), ch=(-14, 22, 0), hd=(4, 22, 0))
    c.key(t=22, **load, rh=S(0.28, -0.20, 0.02), wd=(20, 84), er=14, rg=0.0)
    c.key(t=27, rg=1.0, rat=MOUTH + 0.24, rup=BORE, pel=(-0.03, 0, -0.085), ch=(-12, 14, 0), hd=(3, 10, 0), er=20)
    c.key(t=32, rat=MOUTH + 0.02, pel=(-0.03, 0, -0.150), ch=(-12, 27, 0), hd=(4, 28, 0))
    c.key(t=33, rat=MOUTH + 0.02)
    c.key(t=35, rat=MOUTH + 0.17, pel=(-0.03, 0, -0.105), ch=(-12, 17, 0), hd=(3, 16, 0))
    c.key(t=38, rat=MOUTH + 0.01, pel=(-0.03, 0, -0.160), ch=(-12, 29, 0), hd=(4, 30, 0))
    c.key(t=39, rat=MOUTH + 0.01, rg=1.0)
    c.key(t=44, rat=MOUTH + 0.22, rg=1.0, ch=(-18, 14, 0), hd=(2, 14, 0), pel=(-0.03, 0, -0.12))
    c.key(t=w - 9, rg=0.0, rh=S(0.06, -0.34, -0.12), wd=(-5, 96))
    c.key(t=w - 5, **REACH, ch=(-26, 14, 2), hd=(0, 10, 0))
    slid(c, w - 9, w + 1, HIGH, AIM)
    c.key(t=w - 10, **STOOD)
    c.key(t=w - 4, rat=0.0, rup=0.0, rg=0.0, **REACH, ob=(0.33, 0.0, 0.33), od=(6, 90), oe=(1, 0, 0))
    c.key(t=w + 1, rg=1.0, ob=(0.10, -0.17, 0.73), od=(2, 58), oe=(0.6, 0, -0.8), pel=(-0.06, 0, -0.14), ch=(-34, 12, 1), hd=(0, 4, 0), er=14)
    c.key(t=w + 10, **upper(shifted(HIP, pel=(0, 0, 0.02))))
    c.key(t=w + 10, rat=0.0, rup=0.0, od=(0, 3))
    k = 0
    for t in range(w + 13, SHOT, 3):                                          # it shakes, and the shaking grows
        k += 1
        s = (t - w) / (SHOT - w)
        swing = (0.25 + 1.2 * s * s) * (1 if k % 2 else -1)
        c.key(t=t, **upper(dict(shifted(HIP, pel=(0.012 * s, 0, -0.010 * s), ch=(0.4 * swing, 2 * s + 0.4 * swing, 0)), od=(0.5 * swing, 0.8 * swing), ob=(0.030 + 0.015 * s, -0.240, 0.800 - 0.012 * s + 0.002 * swing))))
    c.key(a=0.0, **upper(shifted(HIP, pel=(0.012, 0, -0.010), ch=(0, 2, 0))))
    c.key(a=0.0, od=(0, 0), ob=(0.045, -0.240, 0.788))
    # The shot.
    c.key(t=SHOT + 2, ob=(-0.10, -0.24, 0.85), od=(0, 9), pel=(-0.12, 0, -0.23), ch=(-40, 0, 2), hd=(-2, -4, 3))
    c.key(t=e + 4, ob=(-0.17, -0.24, 0.96), od=(-4, 36), pel=(-0.23, 0, -0.18), pelr=(-32, -8, 0), ch=(-42, -16, 4), hd=(0, 10, 4), er=26, rg=1.0)
    # Down before him it comes, upright, and round the left side.
    c.key(t=e + 9, ob=(-0.08, -0.14, 0.90), od=(4, 58), oe=(0.6, 0.0, -0.8), pel=(-0.27, 0, -0.17), pelr=(-24, 0, 0), ch=(-34, 2, 4), hd=(4, 8, 2), er=16, rg=1.0, rat=0.0)
    c.key(t=e + 11, rg=0.0, rh=S(0.20, -0.26, -0.22), wd=(30, 30), er=10)
    slid(c, e + 9, e + 17, AIM, LOW)
    round_the_hip(c, lambda k: e + 17 + (18 - k) * 1.3, lambda k: -0.22 + 0.012 * (18 - k), 18)
    c.key(t=e + 17, ob=(0.12, 0.17, 0.62), pel=(-0.23, 0, -0.16), pelr=(-16, 7, 0), ch=(-20, 24, 4), hd=(6, 10, 0), el=4)
    for t in (28, 31):
        c.key(t=e + t, **dict(BOWED, pel=(-0.11, 0.0, -0.085)), lg=1.0, at=LOW, el=16)
    c.key(t=e + 31, **dict(WORN, ob=(WORN["ob"][0] - 0.10, *WORN["ob"][1:])))
    c.key(t=e + 35, **dict(REACH, wd=(40, 118.5)), **FREE_LEFT, lg=0.0, pel=(-0.09, 0, -0.08), ch=(-24, 6, 2), hd=(0, 3, 0))
    drawn = dict(rh=S(-0.082, -0.187, -0.283), wd=(41.8, 119.2), er=10)
    c.key(t=e + 38, **drawn)
    c.key(t=e + 40, **drawn)
    c.key(r=1.0, pose=dict(r, **WORN0, rg=0.0, ow=1.0))
    # Feet.
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("r", 10, 19, (-0.22, -0.13, -46), lift=0.03)
    c.key(t=w - 4, fl=r["fl"], fr=(-0.22, -0.13, -46, 0, 0))
    c.step("l", w - 3, w + 5, HIP["fl"][:3], lift=0.05)
    c.step("r", w + 2, w + 10, HIP["fr"][:3], lift=0.03)
    c.key(t=SHOT + 1, fl=HIP["fl"], fr=HIP["fr"])
    c.key(t=SHOT + 3, fr=(-0.42, -0.14, -60, -16, 0.03), fl=HIP["fl"][:3] + (-12, 0.0))
    c.key(t=e + 5, fr=(-0.64, -0.15, -58, 14, 0.0), fl=HIP["fl"][:3] + (-22, 0.0))
    c.key(t=e + 8, fr=(-0.64, -0.15, -58, 0, 0.0))
    c.step("l", e + 7, e + 17, (0.02, 0.12, 4), lift=0.05, out=-14.0, land=12.0)
    c.step("r", e + 21, e + 33, r["fr"][:3], lift=0.05)
    c.step("l", e + 34, e + 45, r["fl"][:3], lift=0.03)


FALLEN = dict(ob=(-0.480, -0.340, 0.055), od=(-40, 0), oe=(0, 0, -1))                  # the cannon beside him, the muzzle away from him
SITS = dict(GENSAI_READY, pel=(-0.660, 0.0, -0.765), pelr=(-12, -20, 0), ch=(-8, 12, 2), hd=(2, 36, 4), fl=(-0.02, 0.17, 12, 0, 0), fr=(0.02, -0.17, -16, 0, 0),
            lh=S(-0.26, 0.30, -0.40), ld=(-150, 0), lo=0.9, kf=(-0.2, 0.6, -0.1), el=8, lg=0.0)


@free
def gensai_misfire():
    """The barrel is knocked up and the shot goes into the sky. It throws him down on his seat, the cannon in his arms; he lets go of it, sits
    there with a hand to his ear and hears nothing. Two seconds later he looks for the cannon before he looks for anybody else, climbs up on it
    as on a post, and puts it on his back."""
    c = Clip("gensai_misfire", "gensai", frames=240, thing=CANNON,
             shows=[Shown(CANNON, "thing", "hand_r", 0, 53, read=20), Shown(CANNON, "thing", GROUND, 54, 131, read=90), Shown(CANNON, "thing", "hand_r", 132, 164, read=140),
                    Shown(CANNON, "thing", "hand_l", 165, 196, read=185), worn(HUNG_ROD, 0, 223), *slung(193)])
    h = HIP
    c.key(t=0, pose=dict(shifted(h, pel=(-0.03, 0, 0.02), ch=(0, -6, 0)), od=(-1, 30), ob=(0.02, -0.24, 0.84), rup=0.0, kf=(0, 0, 0)))
    c.key(t=3, **upper(dict(shifted(h, pel=(-0.08, 0, 0.01), ch=(0, -18, 4), hd=(0, -8, 0)), od=(-2, 60), ob=(0.0, -0.24, 0.83), oe=(0.9, 0, 0.3))))
    c.key(t=9, pel=(-0.26, 0.0, -0.30), pelr=(-28, -18, 0), ch=(-36, -26, 5), hd=(4, -22, 8), ob=(-0.17, -0.23, 0.73), od=(-3, 80), oe=(0.95, 0, 0.1), at=AIM, lg=1.0)
    c.key(t=17, pel=(-0.52, 0.0, -0.60), pelr=(-20, -32, 0), ch=(-26, -38, 4), hd=(6, 0, 8), ob=(-0.44, -0.24, 0.47), od=(-2, 92), oe=(1, 0, 0), lg=1.0, at=AIM)
    c.key(t=25, pel=(-0.650, 0.0, -0.765), pelr=(-14, -40, 0), ch=(-16, -56, 4), hd=(4, -34, 8), ob=(-0.62, -0.25, 0.34), od=(0, 104), lg=0.0, lh=S(-0.16, 0.34, -0.30), ld=(-150, 0), lo=0.9, kf=(-0.2, 0.6, -0.1), el=8)
    c.key(t=20, lg=0.0)
    c.key(t=30, pel=(-0.655, 0.0, -0.755), pelr=(-14, -34, 0), ch=(-14, -46, 3), hd=(4, -10, 8), ob=(-0.62, -0.27, 0.30), od=(0, 112))
    c.key(t=40, **{k: v for k, v in upper(shifted(SITS, ch=(-4, -12, 0), hd=(-6, -8, 0))).items() if k not in ("rh", "wd")}, ob=(-0.55, -0.30, 0.20), od=(-36, 58), oe=(0.6, -0.3, -0.7))
    c.key(t=50, **FALLEN, rg=1.0, rat=0.0)
    c.key(t=54, rg=1.0)
    c.key(t=60, rg=0.0, rh=S(0.20, -0.26, -0.30), wd=(30, 30), er=10, ro=0.6)
    ear = dict(rh=S(0.085, -0.140, 0.175), wd=(100, 62), kd=(0.0, 0.75, 0.2), er=30, ro=0.75)
    c.key(t=72, **ear, ch=(-8, 16, 2), hd=(-6, 34, -8))
    for i, t in enumerate((79, 85, 91, 97)):                                   # shakes his head: nothing
        k = 1 if i % 2 else -1
        c.key(t=t, **ear, ch=(-8 + 1.5 * k, 17, 2), hd=(-4 + 9 * k * (1 - i / 5), 36, -6))
    c.key(t=106, **ear, ch=(-8, 13, 0), hd=(0, 22, -2), lh=S(-0.22, 0.30, -0.38), ld=(-150, 0), lo=0.9, kf=(-0.2, 0.6, -0.1))
    c.key(t=118, rh=S(0.14, -0.30, -0.24), wd=(120, 30), er=10, ro=0.4, kd=(0, 0, 0), ch=(-24, 18, 6), hd=(-58, 34, 4), lh=S(0.30, 0.16, -0.24), ld=(-70, 0), lo=0.6, kf=(0.7, 0, 0))    # where is it?
    c.key(t=124, rg=0.0, rat=0.10, ro=0.3)
    c.key(t=131, rg=1.0, rat=0.10, ro=0.0, pel=(-0.640, 0.0, -0.760), pelr=(-22, -4, 4), ch=(-34, 30, 14), hd=(-52, 40, 6), er=10)
    c.key(t=133, rg=1.0, **FALLEN)
    c.key(t=143, ob=(-0.36, -0.22, 0.235), od=(-24, 50), oe=(0.6, -0.2, -0.7), lh=S(0.30, 0.16, -0.24), ld=(-70, 0), lo=0.6, kf=(0.7, 0, 0), pel=(-0.61, 0.0, -0.690), pelr=(-18, 14, 2), ch=(-26, 38, 6), hd=(-20, 30, 0))
    c.key(t=153, ob=(-0.18, -0.07, 0.262), od=(0, 86), oe=(1, 0, 0.0), pel=(-0.55, 0.0, -0.500), pelr=(-14, 18, 0), ch=(-16, 40, 0), hd=(0, 30, 0), lh=S(0.24, 0.16, -0.16), ld=(-30, 60), kf=(0, 0, 0), lo=0.4, el=4)
    c.key(t=150, lg=0.0)
    c.key(t=160, **HUNG_ON, lg=1.0, at=HIGH, lo=0.0, rg=1.0, rat=0.10, pel=(-0.52, 0.0, -0.440), ch=(-10, 40, 0), hd=(4, 30, 0))
    c.key(t=166, rg=1.0, rat=0.10, rup=0.0, lg=1.0, at=HIGH, **HUNG_ON, pel=(-0.50, 0.0, -0.430), ch=(-10, 34, 0), hd=(4, 26, 0))
    c.key(t=172, rg=0.6, rat=0.50, rup=0.03)
    c.key(t=178, rg=1.0, rat=MOUTH - 0.05, rup=BORE, er=34, pel=(-0.46, 0.0, -0.32), pelr=(-10, 20, 0), ch=(-8, 42, 0), hd=(4, 36, 0))
    c.key(t=187, pel=(-0.43, 0.0, -0.165), pelr=(-6, 12, 0), ch=(-6, 34, 0), hd=(4, 30, 0), rg=1.0, rat=MOUTH - 0.05, rup=BORE, er=34)
    c.key(t=193, pel=(-0.43, 0.0, -0.170), ch=(-6, 36, 0), hd=(4, 30, 0))
    slings(c, 193)
    # Feet: the shot takes the ground from under them.
    c.key(t=0, fl=h["fl"], fr=h["fr"])
    c.key(t=3, fl=h["fl"][:3] + (-14, 0.0), fr=h["fr"][:3] + (-10, 0.02))
    c.key(t=10, fl=(0.30, 0.14, 2, -26, 0.05), fr=(-0.46, -0.16, -50, 10, 0.0))
    c.key(t=17, fl=(0.20, 0.17, 6, -34, 0.16), fr=(-0.38, -0.17, -44, 0, 0.0))
    c.key(t=25, fl=(0.08, 0.18, 10, -36, 0.20), fr=(-0.12, -0.18, -26, -20, 0.09))
    c.key(t=34, fl=SITS["fl"][:3] + (-10, 0.0), fr=SITS["fr"][:3] + (-10, 0.0))
    c.key(t=40, fl=SITS["fl"], fr=SITS["fr"])
    c.key(t=134, fl=SITS["fl"], fr=SITS["fr"])
    c.step("l", 135, 145, FAR["fl"][:3], lift=0.03)
    c.key(t=139, fr=SITS["fr"])
    c.key(t=149, fr=(-0.40, -0.17, -40, 40, 0.06))
    c.key(t=159, fr=(-0.80, -0.15, -58, 52, 0.0))
    c.key(t=172, fr=(-0.80, -0.15, -58, 50, 0.0))
    c.key(t=186, fr=(-0.80, -0.15, -58, 0, 0.0))
    # He draws the left heel in with the knee up and puts his weight over it; the right leg goes round beside him and under.
    for t, left, right in ((0, 0.0, None), (118, 0.0, (0, 0, 0)), (130, 1.0, (0.15, -0.6, 0.06)), (138, 1.0, (0.3, -1.0, 0.10)), (152, 1.0, (0.45, -1.0, 0.05)), (160, 0.6, (0.5, -0.9, 0.0)), (176, 0.0, (0, 0, 0))):
        c.key(t=t, pl=(0.15 * left, 0.10 * left, left), pr=right)
    return c


# The last one, at 30 frames a second. On one knee and propped on the rod; where BACK is then; and where he lays it down.
KNEELS = dict(GENSAI_READY, pel=(-0.10, 0.0, -0.455), pelr=(-6, 22, 0), ch=(-8, 46, 2), hd=(0, 40, 2), fl=(0.20, 0.14, 6, 0, 0), fr=(-0.38, -0.13, -20, 58, 0),
              rh=S(0.34, -0.24, -0.26), wd=(-10, -33), er=6, lg=0.0)
WOUND = dict(lh=S(0.16, 0.00, -0.36), ld=(-80, 20), kf=(0.0, -0.9, 0.0), lo=0.3, el=6)
KNELT = dict(ob=(-0.184, -0.074, 0.681), od=(27.3, 36.9), oe=(0.660, -0.050, -0.750))
LAID = dict(ob=(0.090, 0.370, 0.055), od=(6, 0), oe=(0, 0, -1))
BEAT = 35                                                                      # seventy ticks: he still counts


@free
def gensai_fall():
    """Run through by the spear. He looks down at the place as at a mistake in a column of figures, sinks to his knee on the rod, and first of
    all takes the cannon off his back and lays it on the ground, slowly, so that nothing happens to it. Then he lies down beside it. The
    fingers of the right hand go on closing and opening on the beat."""
    c = Clip("gensai_fall", "gensai", frames=175, fps=30, loop_from=175 - BEAT, thing=CANNON,
             shows=[worn(BACK, 0, 62), Shown(CANNON, "thing", "hand_l", 63, 89, read=78), Shown(CANNON, "thing", GROUND, 90, None, read=100),
                    Shown(RAMROD, "main", "hand_r", 0, None, read=30)])
    r = GENSAI_READY
    c.key(t=0, pose=dict(shifted(r, pel=(-0.05, 0, -0.03), ch=(8, 16, 0), hd=(4, -8, 0)), rh=S(0.22, -0.36, -0.24), wd=(-20, 12), lg=0.0, kf=(0, 0, 0), **KNELT, ow=1.0))
    c.key(t=5, **upper(shifted(dict(r, rh=S(0.30, -0.36, -0.20), wd=(-26, 6), **WOUND), pel=(-0.12, 0, -0.09), ch=(4, 32, 2), hd=(2, 14, 0))))
    c.key(t=13, **upper(shifted(dict(r, rh=S(0.24, -0.32, -0.32), wd=(-14, -20), **WOUND), pel=(-0.16, 0, -0.07), ch=(4, 20, 2), hd=(-2, 46, 2))))    # he looks
    c.key(t=22, **upper(shifted(dict(r, rh=S(0.26, -0.30, -0.30), wd=(-12, -30), **WOUND), pel=(-0.15, 0, -0.10), ch=(4, 22, 2), hd=(-2, 44, 2))))
    c.key(t=33, **upper(dict(shifted(KNEELS, pel=(0, 0, -0.012), ch=(0, 5, 0), hd=(0, 6, 0)), **WOUND)))
    c.key(t=40, **upper(dict(KNEELS, **WOUND)))
    c.key(t=48, **upper(dict(shifted(KNEELS, ch=(0, -3, 0), hd=(14, -14, 0)), **WOUND)))
    c.key(t=62, **upper(dict(shifted(KNEELS, ch=(6, 2, 0), hd=(26, -10, 0)), lg=1.0, at=LOW, lo=0.0)), **KNELT)
    prop = lambda x, y, z: dict(rh=S(x, y, z), wd=(-8, -29))                  # the rod stays where it stands while he bends
    c.key(t=69, ob=(-0.13, 0.10, 0.74), od=(17, 24.5))
    c.key(t=75, ob=(-0.05, 0.24, 0.47), od=(7, 21))
    c.key(t=76, pel=(-0.09, 0.02, -0.480), pelr=(2, 28, -4), ch=(4, 54, -10), hd=(26, 44, -4), **prop(0.26, -0.27, -0.21))
    c.key(t=81, ob=(0.05, 0.35, 0.21), od=(5, 14))
    c.key(t=88, pel=(-0.05, 0.03, -0.520), pelr=(6, 36, -5), ch=(8, 73, -13), hd=(34, 62, -4), **prop(0.20, -0.32, -0.11), **LAID, lg=1.0, at=LOW)
    c.key(t=95, **LAID, lg=1.0, at=LOW, pel=(-0.05, 0.03, -0.515), ch=(8, 72, -13), hd=(36, 62, -4))
    c.key(t=97, lg=1.0, at=LOW, pel=(-0.05, 0.03, -0.515))
    c.key(t=103, pel=(0.06, 0.03, -0.435), pelr=(2, 44, -2), ch=(4, 78, -6), hd=(30, 60, 0), **prop(0.18, -0.30, -0.16), lg=0.0, lh=S(0.10, 0.24, -0.26), ld=(-60, 0), kf=(0.8, 0, -0.2), lo=0.8)
    prone = dict(pel=(0.450, 0.03, -0.778), pelr=(-2, 88, 0), ch=(6, 90, 3), hd=(52, 86, 10), rh=S(0.20, -0.36, -0.060), wd=(-12, 0), lh=S(0.06, 0.34, 0.01), ld=(-60, 0), kf=(0.8, 0.45, 0), lo=0.5, ro=0.1)
    c.key(t=108, pel=(0.32, 0.03, -0.470))                                    # he tips over his knees, they do not go through the ground
    c.key(t=112, pel=(0.42, 0.03, -0.655), pelr=(-1, 58, 0), ch=(4, 80, 0), hd=(34, 66, 4), rh=S(0.24, -0.34, -0.12), wd=(-10, -8), lh=S(0.12, 0.29, -0.10), ld=(-60, 0), kf=(0.8, 0.2, 0), lo=0.7)
    c.key(t=119, **dict(prone, pel=(0.440, 0.03, -0.772), ch=(6, 87, 2), hd=(44, 78, 8)))
    c.key(t=132, **prone)
    # Every seventy ticks: the fingers close one after the other, and he breathes, a little.
    loop = c.frames - BEAT
    c.key(t=loop, **prone)
    c.key(t=loop + 6, ro=0.0, ch=(6, 90, 3))
    c.key(t=loop + 16, ro=0.55, ch=(6, 88.6, 3))
    c.key(t=loop + 27, ro=0.45, ch=(6, 89.6, 3))
    c.key(t=c.frames, **prone)
    # Feet.
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("r", 2, 11, KNEELS["fr"][:3], lift=0.04)
    c.key(t=22, fr=KNEELS["fr"][:3] + (0, 0))
    c.key(t=33, fr=KNEELS["fr"])
    c.step("l", 16, 26, KNEELS["fl"][:3], lift=0.03)
    c.key(t=95, fl=KNEELS["fl"], fr=KNEELS["fr"])
    c.key(t=99, fl=(0.02, 0.15, 6, 40, 0.05))
    c.key(t=104, fl=(-0.30, 0.13, 6, 58, 0.0), fr=KNEELS["fr"])
    for foot, k in (("fl", 1), ("fr", -1)):
        x = -0.30 if k > 0 else -0.38
        c.key(t=107, **{foot: (x, 0.13 * k, 6 * k, 62, 0.0)})
        c.key(t=113, **{foot: (x - (0.24 if k > 0 else 0.18), 0.13 * k, 6 * k, 108, 0.02)})
        c.key(t=106, **{"p" + foot[1]: (0, 0, 0)})
        c.key(t=113, **{"p" + foot[1]: (0.1, 0.8 * k, 0.1)})
        c.key(t=120, **{foot: (-0.61 - 0.01 * k, 0.12 * k, 8 * k, 146 - 6 * k, 0.045)})
    return c
