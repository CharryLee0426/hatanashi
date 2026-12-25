"""The man who hides (DESIGN.md 3.2). He is heard before he is seen, but what is heard has a shape: the rear foot scrapes back until he lies
over the ground like a runner at the start, and the sickle rises behind him like a sting. Then he is there."""
import math

from anim_keys import Clip, sphere as S
from anim_moves import free, move
from anim_pose import moved, over, shifted
from anim_style_shadow import SHADOW_READY

HOOK = ("main", 0.298, 0.21)                   # the point of the sickle

# A bundle on the ground: chest on the knees, the face down in the kerchief, the blade under him.
HIDES = dict(SHADOW_READY, pel=(-0.13, 0.0, -0.615), pelr=(-8, 34, 0), ch=(-10, 72, 0), hd=(0, 46, 0), fl=(0.10, 0.13, 16, 22, 0), fr=(-0.08, -0.13, -24, 38, 0),
             rh=S(0.24, -0.17, -0.27), wd=(62, 12), edge=(-0.9, 0.4, -0.15), lh=S(0.34, 0.10, -0.43), ld=(-60, 0), lo=1.0, er=14, el=10)


def rides(c, L, **marks):
    """Five metres in five ticks: a frame is a metre here, and a hip that leads the feet by a frame and a half would tear the body apart. So hips and
    feet are given as they are under the capsule, `marks` = {control: ((share of the way, value), ...)}, and go with it tick by tick."""
    for name, points in marks.items():
        for tick in range(c.active + 1):
            a = tick / c.active
            k = max(i for i, (at, _) in enumerate(points) if at <= a + 1e-6)
            (a0, v0), (a1, v1) = points[k], points[min(k + 1, len(points) - 1)]
            s = (a - a0) / (a1 - a0) if a1 > a0 else 0.0
            value = [x + (y - x) * s for x, y in zip(v0, v1)]
            c.key(a=a, **{name: (value[0] + L * a,) + tuple(value[1:])})


@free
def shadow_crouch():
    """He breathes through his mouth and makes no movement that would be seen from the other side of the lane. Twice he lifts his eyes over his arm,
    not his head."""
    c = Clip("shadow_crouch", "shadow", frames=170, fps=30, loop=True, even=True)
    for u, breath, look, turn in ((0.0, 0, 0, 0), (0.12, 1, 0, 0), (0.24, 0, -9, -4), (0.36, 1, -12, -9), (0.48, 0, -10, -6), (0.60, 1, -2, 0), (0.72, 0, -8, 7), (0.84, 1, -9, 9), (0.93, 0.3, -2, 2)):
        c.key(u=u, pose=shifted(HIDES, pel=(0, 0, 0.004 * breath), ch=(0.4 * turn, -1.6 * breath, 0), hd=(turn, look, 0)))
    return c


@move("shadow_leap", "shadow", of="ambusher_leap", strikes=HOOK, even=True, lead=0.0)
def leap(c, L):
    """He comes out of the crouch and stays down there: only the foot goes back and the sickle up, and the head moves when he does. The core may find
    the man on any of the five ticks, and holds the picture of that one: so the arm falls while he pushes off, and from then on the point is
    ahead of him at the height of a throat, all the way. Down to the ground it goes only where nobody has been."""
    c.keen = True
    r, h = SHADOW_READY, HIDES
    c.key(w=0, pose=h)
    c.key(t=9, pel=(-0.24, 0.0, -0.560), pelr=(-12, 38, 0), ch=(-16, 70, 2), hd=(0, 26, 0), rh=S(0.02, -0.42, -0.24), wd=(12, 38), edge=(0.1, 0.7, 0.4), lh=S(0.32, 0.12, -0.45), ld=(-60, 0), er=20, el=14)
    sting = dict(pel=(-0.27, 0.0, -0.470), pelr=(-14, 40, 0), ch=(-22, 67, 4), hd=(0, 6, 0), rh=S(-0.30, -0.36, 0.06), wd=(-24, 118), edge=(0.7, 0.1, 0.7), lh=S(0.30, 0.17, -0.44), ld=(-60, 0), lo=1.4, er=24, el=16)
    c.key(w=0.62, **sting)
    c.key(w=0.84, **dict(sting, pel=(-0.23, 0.0, -0.440), pelr=(-14, 45, 0), ch=(-22, 70, 4), rh=S(-0.31, -0.35, 0.10), wd=(-20, 126)))
    c.key(w=0.94, pelr=(-12, 28, 0), ch=(-18, 40, 3), hd=(0, 8, 0), rh=over(0.12, 0.44), wd=(-5, 104), edge=(1, 0, 0.25), lh=S(0.38, 0.19, -0.16), ld=(-40, 24), er=16, el=10, lo=0.8)
    c.key(a=0.0, pelr=(-7, 16, 0), ch=(-10, 24, 1), hd=(0, 12, 0), rh=S(0.47, -0.12, 0.19), wd=(-1, 56), edge=(0.8, 0, -0.6), lh=S(0.40, 0.24, -0.02), ld=(-26, 34), er=10)
    c.key(a=0.2, pelr=(-4, 11, 0), ch=(-5, 22, 0), rh=S(0.545, -0.10, 0.03), wd=(1, 30), edge=(0.5, 0, -0.9), lh=S(0.34, 0.29, -0.05), ld=(-16, 30), er=8)
    c.key(a=0.4, pelr=(-2, 10, 0), ch=(-2, 22, 0), hd=(0, 14, 0), rh=S(0.555, -0.08, -0.05), wd=(2, 17), edge=(0.3, 0, -1), lh=S(0.26, 0.33, -0.08), ld=(-6, 26), er=6)
    c.key(a=1.0, pelr=(3, 17, 0), ch=(6, 32, -2), hd=(0, 14, 0), rh=S(0.55, -0.07, -0.02), wd=(2, 12), edge=(0.2, 0, -1), lh=S(0.10, 0.36, -0.12), ld=(20, 20), er=6)
    c.key(r=0.10, pel=(0.10 + L, 0, -0.460), pelr=(6, 30, 0), ch=(14, 56, -3), hd=(0, 20, 0), rh=S(0.44, -0.04, -0.36), wd=(4, -24), edge=(-0.3, 0, -1), lh=S(0.16, 0.36, -0.36), ld=(10, 10))
    c.key(r=0.40, pel=(0.08 + L, 0, -0.455), pelr=(6, 30, 0), ch=(14, 58, -3), hd=(0, 24, 0), rh=S(0.42, -0.04, -0.38), wd=(4, -24), edge=(-0.3, 0, -1), lh=S(0.18, 0.34, -0.38), ld=(10, 10))
    c.key(r=0.62, pel=(0.02 + L, 0, -0.360), pelr=(-8, 22, 0), ch=(-10, 44, 0), hd=(0, 8, 0), rh=S(0.22, -0.26, -0.36), wd=(10, -14), edge=(0.3, 0.3, -0.8))
    c.key(r=1.0, pose=moved(r, f=L))
    # The scrape: the ball of the foot never leaves the ground, and it takes two thirds of the time. That is what is heard.
    rf, lf = r["fr"], r["fl"]
    near = h["fl"]
    c.key(t=0, fr=h["fr"], fl=near)
    c.key(t=2, fr=(-0.09, -0.13, -25, 40, 0))
    c.key(t=23, fr=(-0.72, -0.16, -34, 46, 0))
    c.key(w=0.90, fr=(-0.72, -0.16, -30, 54, 0), fl=(near[0], near[1], 8, 12, 0))
    c.key(t=10, fl=(near[0], near[1], 8, 8, 0))
    rides(c, L, pel=((0.0, (0.02, 0, -0.060)), (0.5, (0.10, 0, 0.100)), (1.0, (0.06, 0, -0.150))),
          fr=((0.0, (-0.62, -0.15, -24, 66, 0.030)), (0.5, (-0.42, -0.15, -18, 64, 0.260)), (1.0, (-0.44, -0.16, -28, 56, 0.150))),
          fl=((0.0, (0.26, 0.13, 6, 6, 0.140)), (0.5, (0.46, 0.13, 6, 4, 0.260)), (1.0, (0.44, 0.13, 6, -8, 0.030))))
    c.key(r=0.03, fl=(0.45 + L, 0.13, 6, 0, 0))
    c.key(r=0.09, fr=(-0.40 + L, -0.17, -40, 50, 0))
    c.key(r=0.46, fr=(-0.40 + L, -0.17, -40, 50, 0), fl=(0.45 + L, 0.13, 6, 0, 0))
    c.step("l", dict(r=0.50), dict(r=0.72), (lf[0] + L, lf[1], lf[2]), lift=0.03)
    c.key(r=0.72, fr=(-0.40 + L, -0.17, -40, 50, 0))
    c.key(r=0.84, fr=(-0.31 + L, -0.16, -46, 30, 0.03))
    c.key(r=0.96, fr=(rf[0] + L, rf[1], rf[2], rf[3], 0))
    c.key(r=1.0, fr=(rf[0] + L,) + tuple(rf[1:]), fl=(lf[0] + L,) + tuple(lf[1:]))


@move("shadow_low_cut", "shadow", of="ambusher_low_cut", strikes=HOOK, even=True)
def low_cut(c, L):
    """At the shins, all the way round from behind his back, one hand on the ground."""
    c.keen = True
    r = SHADOW_READY
    c.key(w=0, pose=r)
    c.key(w=0.50, pel=(-0.09, -0.04, -0.390), pelr=(-44, 16, 2), ch=(-80, 38, 8), hd=(8, 8, 0), rh=S(-0.22, -0.45, -0.10), wd=(-126, 10), edge=(0.5, 0.8, 0.2), lh=S(0.36, 0.08, -0.40), ld=(-60, 0), er=30, lo=1.2)
    c.key(w=0.78, pel=(-0.11, -0.04, -0.400), pelr=(-47, 16, 2), ch=(-86, 38, 8), rh=S(-0.25, -0.44, -0.08), wd=(-132, 12), edge=(0.5, 0.8, 0.2))
    c.key(a=0.0, pel=(0.20, 0, -0.395), pelr=(-22, 24, 0), ch=(-38, 46, 2), hd=(2, 8, 0), rh=S(0.36, -0.42, -0.30), wd=(-46, -2), edge=(0.7, 0.7, 0), er=20, lh=S(0.24, 0.26, -0.36), ld=(-20, 0))
    c.key(a=0.5, pel=(0.32, 0, -0.410), pelr=(-2, 28, 0), ch=(-4, 50, 0), rh=S(0.56, -0.10, -0.33), wd=(-4, -4), edge=(0, 1, 0), lh=S(0.06, 0.38, -0.34), ld=(10, 0))
    c.key(a=1.0, pel=(0.32, 0, -0.410), pelr=(14, 26, 0), ch=(26, 48, -3), rh=S(0.44, 0.30, -0.32), wd=(56, -2), edge=(-0.85, 0.5, 0), er=8)
    c.key(r=0.16, pel=(0.28, 0.02, -0.400), pelr=(24, 22, 0), ch=(44, 42, -5), hd=(4, 6, 0), rh=S(0.22, 0.42, -0.28), wd=(100, 4), edge=(-0.9, -0.3, 0), lh=S(-0.06, 0.38, -0.36), ld=(16, 0))
    c.key(r=0.38, pel=(0.24, 0.02, -0.390), pelr=(24, 22, 0), ch=(44, 42, -5), rh=S(0.20, 0.42, -0.30), wd=(102, 2), edge=(-0.9, -0.3, 0))
    c.key(r=0.70, pel=(0.05, 0, -0.300), pelr=(-14, 16, 0), ch=(-18, 36, 0), hd=(0, 5, 0), rh=S(0.16, -0.22, -0.34), wd=(40, -14), edge=(0.2, 0.7, -0.5))
    c.key(r=1.0, pose=r)
    c.step("l", dict(w=0.12), dict(w=0.42), (0.20, 0.17, 12), lift=0.025)
    c.step("l", dict(w=0.76), dict(a=0.35), (0.54, 0.15, 6), lift=0.05)
    c.key(w=0.90, fr=r["fr"])
    c.key(r=0.10, fr=(-0.25, -0.15, -52, 30, 0))
    c.step("r", dict(r=0.30), dict(r=0.56), r["fr"][:3], lift=0.03)
    c.step("l", dict(r=0.54), dict(r=0.92), r["fl"][:3], lift=0.03)
    c.key(r=1.0, fr=r["fr"])


@move("shadow_vanish", "shadow", of="ambusher_vanish", even=True, lead=0.0)
def vanish(c, L):
    """The sleeve goes up before the face, he sinks behind it, and what is left is a place where somebody has been. L is below 0: he goes backwards."""
    r = SHADOW_READY
    c.key(w=0, pose=r)
    c.key(w=0.45, pel=(0.05, 0, -0.330), pelr=(-20, 14, 0), ch=(-34, 30, 2), hd=(0, 14, 0), rh=S(-0.06, -0.36, -0.30), wd=(0, -30), edge=(0.6, 0.5, -0.5), lh=S(0.32, -0.02, 0.06), ld=(-84, 36), el=34, lo=0.2)
    c.key(w=0.82, pel=(0.10, 0, -0.430), pelr=(-16, 22, 0), ch=(-28, 42, 0), hd=(0, 14, 0), rh=S(-0.04, -0.37, -0.28), wd=(0, -30), lh=S(0.31, -0.03, 0.05), ld=(-86, 34), el=34)
    c.key(a=0.0, pelr=(-14, -4, 0), ch=(-20, 4, 0), hd=(0, 4, 0), rh=S(0.16, -0.42, -0.20), wd=(-20, 10), edge=(0.6, 0.5, -0.5), lh=S(0.44, 0.20, -0.06), ld=(-40, 26), el=16, lo=0.6)
    c.key(a=0.5, pelr=(-14, -8, 0), ch=(-20, 10, 0), hd=(0, 6, 0), rh=S(0.22, -0.40, -0.12), wd=(-16, 20), lh=S(0.40, 0.26, -0.10), ld=(-34, 24))
    c.key(a=1.0, pelr=(-18, 10, 0), ch=(-26, 30, 0), hd=(0, 6, 0), rh=S(0.10, -0.40, -0.22), wd=(0, 0), lh=S(0.38, 0.14, -0.22), ld=(-46, 22), lo=0.7)
    c.key(r=1.0, pose=moved(dict(r, pel=(0.02, 0, -0.300), ch=(-32, 40, 2)), f=L))
    lf, rf = r["fl"], r["fr"]
    c.key(t=0, fl=lf, fr=rf)
    c.key(w=0.84, fl=lf, fr=rf)
    rides(c, L, pel=((0.0, (-0.10, 0, -0.080)), (0.5, (-0.06, 0, 0.090)), (1.0, (0.02, 0, -0.170))),
          fl=((0.0, (0.27, 0.13, 6, 34, 0.060)), (0.5, (0.34, 0.13, 6, 10, 0.270)), (1.0, (0.30, 0.13, 6, 14, 0.050))),
          fr=((0.0, (-0.42, -0.14, -40, 30, 0.090)), (0.5, (-0.10, -0.14, -30, 16, 0.250)), (1.0, (rf[0] - 0.02, rf[1], rf[2], 30, 0.0))))
    c.key(r=1.0, fl=(lf[0] + L,) + tuple(lf[1:]), fr=(rf[0] - 0.02 + L, rf[1], rf[2], 26, 0.0))
