"""The twins, chapter 3: two bodies, one breath. All of it is written for Saku, who has her strong hand on the right; Nozomi does the same the other
way round (anim_bake.mirrored), so that the raised blades of the two always stand on the inner side, next to each other.

What has to be read, at four metres and at twelve: whose blow is next. She who is next takes half a step forward and one blade goes straight up;
the other one lets both points hang. Every wind-up below therefore has its blade up after a quarter of a second, whatever comes then:
  twin_cut_a    one blade up like a mast, the other levelled at your face; falls from her right shoulder to her left hip
  twin_cut_b    the other hand: the blade lies flat behind the left shoulder and mows across
  twin_cross    both up, crossed over her head
  twin_fill     both back like the wings of a swallow, the body low; then she is there
  twin_water    down into the knees, both blades behind her on the left, an inch above the sand
  saku_grasp    she puts one sword away into the sand and shows you an open hand
"""
import math

from anim_bake import GROUND, Shown
from anim_keys import Clip, sphere as S
from anim_moves import free, move, upper
from anim_pose import moved, shifted, turned
from anim_rig import Weapon
from anim_style_dual import DOWN, DUAL_GUARD, DUAL_READY
from anim_style_katana import KATANA, KATANA_READY

G, TIP = DUAL_GUARD, 0.780
LEVEL = (0.0, 0.0, -1.0)                               # the edge of a blade that points at somebody
# Half a step forward, one blade up, the other at your face: the sign that both of them and the swordsman at the crossing give.
SIGN = dict(G, pel=(0.10, 0.0, -0.110), pelr=(-14, 5, 0), ch=(-20, 6, 1), hd=(0, 5, 0), fl=(-0.17, 0.15, 28, 6, 0), fr=(0.36, -0.115, -4, 0, 0),
            rh=S(0.10, -0.27, 0.30), wd=(14, 104), edge=(0.9, 0.0, 0.2), er=20, lh=S(0.44, 0.17, -0.13), ld=(-10, 6), le=LEVEL, el=8)


def half_step(c, until, to=SIGN["fr"][:3]):
    """The foot under the blade comes forward, at once: that is what one sees first."""
    c.key(t=0, fl=G["fl"], fr=G["fr"])
    c.step("r", 1, until, to, lift=0.035, out=10.0, land=-4.0)


def back_to_guard(c, r=0.62, **more):
    c.key(r=r, **upper(dict(shifted(G, pel=(0.06, 0.0, 0.02), ch=(2, 2, 0)), **more)))
    c.key(r=1.0, pose=G)


@free
def twin_ready():
    """The sign by itself, when it comes long before the blow. The blade goes up faster than it ever comes down, and then nothing moves but the
    breath, for she is listening for the other one."""
    c = Clip("twin_ready", "dual", frames=94, loop_from=22)
    c.key(t=0, pose=G)
    c.key(t=5, **upper(dict(shifted(G, pel=(0.05, 0, -0.01), ch=(-8, -2, 0)), rh=S(0.34, -0.33, -0.08), wd=(10, 24), edge=(0.5, 0.0, -0.8), lh=S(0.36, 0.23, -0.24), ld=(-14, -14), le=LEVEL)))
    c.key(t=11, **upper(dict(SIGN, wd=(12, 92))))
    c.key(t=15, **upper(shifted(SIGN, pel=(0.012, 0, -0.012), ch=(-1, 1, 0))))
    for i in range(7):
        a = 2 * math.pi * i / 6
        c.key(t=22 + 12 * i, **upper(shifted(SIGN, pel=(0.004 * math.sin(a), 0, 0.005 * math.sin(a)), ch=(0.6 * math.sin(a), -0.8 * math.sin(a - 0.7), 0), wd=(0, 1.5 * math.sin(a - 0.9)))))
    half_step(c, 10)
    for t in (13, 94):
        c.key(t=t, fl=SIGN["fl"], fr=SIGN["fr"])
    return c


@free
def duel_ready():
    """The same sign from somebody who has one sword: half a step forward, and the blade goes straight up beside his ear."""
    c, R = Clip("duel_ready", "katana", frames=94, loop_from=22), KATANA_READY
    sign = dict(R, pel=(0.10, 0.0, -0.115), pelr=(-10, 5, 0), ch=(-18, 5, 1), hd=(0, 5, 0), fr=(0.38, -0.105, -4, 0, 0), rh=S(0.20, -0.20, 0.06), wd=(12, 90), edge=(0.95, 0.0, 0.1), er=24)
    c.key(t=0, pose=R)
    c.key(t=5, **upper(dict(shifted(R, pel=(0.05, 0, -0.01), ch=(-9, -2, 0)), rh=S(0.31, -0.13, -0.10), wd=(6, 66), edge=(0.8, 0.0, -0.4), er=14)))
    c.key(t=11, **upper(sign))
    c.key(t=15, **upper(shifted(sign, pel=(0.012, 0, -0.012), ch=(-1, 1, 0))))
    for i in range(7):
        a = 2 * math.pi * i / 6
        c.key(t=22 + 12 * i, **upper(shifted(sign, pel=(0.004 * math.sin(a), 0, 0.005 * math.sin(a)), ch=(0.6 * math.sin(a), -0.8 * math.sin(a - 0.7), 0), wd=(0, 1.5 * math.sin(a - 0.9)))))
    c.key(t=0, fl=R["fl"], fr=R["fr"])
    c.step("r", 1, 10, sign["fr"][:3], lift=0.035, out=10.0, land=-4.0)
    c.key(t=94, fl=sign["fl"], fr=sign["fr"])
    return c


@move("twin_cut_a", "dual", of="twin_cut", strikes=("main", TIP), sign=11, home=dict(r=0.34))
def cut_a(c, L):
    """From the right shoulder down to the left hip, with the whole body behind it. The other blade gives way to it and guards the left side."""
    c.key(t=0, pose=G)
    c.key(t=5, **upper(dict(shifted(G, pel=(0.05, 0, -0.01), ch=(-8, -2, 0)), rh=S(0.34, -0.33, -0.08), wd=(10, 24), edge=(0.5, 0.0, -0.8), lh=S(0.36, 0.23, -0.24), ld=(-14, -14), le=LEVEL)))
    c.key(t=11, **upper(dict(SIGN, wd=(12, 92))))
    c.key(w=0.50, **upper(dict(shifted(SIGN, pel=(0.0, 0, -0.010), ch=(-5, -3, 2)), rh=S(0.05, -0.27, 0.33), wd=(20, 112))))
    c.key(w=0.80, **upper(dict(shifted(SIGN, pel=(0.03, 0, -0.035), pelr=(-8, 0, 0), ch=(-13, -5, 4)), rh=S(0.0, -0.27, 0.35), wd=(26, 128), er=26)))
    c.key(a=0.0, pel=(0.38, 0.0, -0.165), pelr=(-2, 11, 0), ch=(-6, 17, 0), hd=(0, 6, 0), rh=S(0.44, -0.15, 0.17), wd=(-6, 50), edge=(0.6, 0.4, -0.5), er=12, lh=S(0.24, 0.30, -0.22), ld=(6, 4), le=LEVEL, el=10)
    c.key(a=0.5, pel=(0.50, 0.0, -0.205), pelr=(12, 15, 0), ch=(16, 25, -2), rh=S(0.54, 0.0, -0.03), wd=(6, 0), edge=(0.0, 0.6, -0.8), er=8, lh=S(0.06, 0.37, -0.28), ld=(16, 10))
    c.key(a=1.0, pel=(0.52, 0.0, -0.225), pelr=(20, 16, 0), ch=(32, 27, -4), rh=S(0.42, 0.20, -0.26), wd=(42, -30), edge=(-0.5, 0.5, -0.7), er=2, lh=S(-0.06, 0.40, -0.30), ld=(28, 14))
    c.key(r=0.10, pel=(0.50, 0.0, -0.230), pelr=(23, 16, 0), ch=(38, 27, -5), rh=S(0.27, 0.31, -0.36), wd=(66, -36), edge=(-0.7, 0.2, -0.7), lh=S(-0.10, 0.40, -0.30), ld=(32, 14))
    c.key(r=0.30, pel=(0.46, 0.0, -0.215), pelr=(18, 14, 0), ch=(30, 24, -4), rh=S(0.27, 0.28, -0.36), wd=(62, -36), edge=(-0.7, 0.2, -0.7), lh=S(-0.04, 0.38, -0.32), ld=(20, 4))
    back_to_guard(c)
    half_step(c, 10)
    c.step("r", dict(w=0.72), dict(a=0.30), (0.74, -0.10, -2), lift=0.07)
    c.trail("l", (0.10, 0.14, 34), w=0.92)
    c.step("r", dict(r=0.34), dict(r=0.62), G["fr"][:3], lift=0.045, out=-6.0, land=12.0)
    c.step("l", dict(r=0.62), dict(r=0.88), G["fl"][:3], lift=0.035, out=-4.0, land=12.0)


@move("twin_cut_b", "dual", of="twin_cut_2", strikes=("off", TIP), sign=7, home=dict(r=0.32))
def cut_b(c, L):
    """The other hand, before you have got used to the first: from behind the left shoulder flat across, with the left foot. There is nobody left on
    the side to which it goes."""
    c.key(t=0, pose=G)
    c.key(t=3, **upper(dict(shifted(G, pel=(0.05, 0, 0.0), ch=(-6, -2, 0)), rh=S(0.36, -0.30, -0.06), wd=(6, 30), edge=(0.5, 0.0, -0.8), lh=S(0.34, 0.30, -0.12), ld=(10, 10), le=(0.3, -0.5, -0.8))))
    c.key(t=7, **upper(dict(SIGN, ch=(-8, 5, 0), wd=(12, 88), lh=S(0.30, 0.34, 0.02), ld=(48, 16), le=(0.7, -0.6, -0.2))))
    c.key(w=0.66, pel=(0.14, 0.02, -0.150), pelr=(18, 5, 0), ch=(38, 6, -2), hd=(0, 5, 0), lh=S(0.02, 0.46, 0.04), ld=(142, 10), le=(0.5, 0.8, -0.2), el=30, rh=S(0.36, -0.12, -0.10), wd=(16, 40), edge=(0.7, 0.2, -0.7), er=14)
    c.key(a=0.0, pel=(0.41, 0.0, -0.175), pelr=(4, 9, 0), ch=(14, 14, 0), hd=(0, 5, 0), lh=S(0.44, 0.33, 0.0), ld=(48, 4), le=(0.7, -0.7, 0.0), el=16, rh=S(0.24, -0.26, -0.22), wd=(0, 24), er=10)
    c.key(a=0.5, pel=(0.52, 0.0, -0.195), pelr=(-10, 12, 0), ch=(-14, 19, 0), lh=S(0.55, 0.06, -0.01), ld=(-2, 0), le=(0.0, -1.0, 0.0), el=10, rh=S(0.06, -0.38, -0.30), wd=(-14, 10))
    c.key(a=1.0, pel=(0.54, 0.0, -0.205), pelr=(-20, 12, 0), ch=(-34, 20, 2), lh=S(0.44, -0.22, 0.0), ld=(-46, 0), le=(-0.7, -0.7, 0.0), el=6, rh=S(-0.10, -0.42, -0.30), wd=(-30, 4))
    c.key(r=0.10, pel=(0.52, 0.0, -0.205), pelr=(-25, 12, 0), ch=(-44, 20, 3), lh=S(0.26, -0.34, 0.03), ld=(-84, 6), le=(-1.0, 0.0, 0.0), rh=S(-0.16, -0.40, -0.30), wd=(-38, 2))
    c.key(r=0.28, pel=(0.44, 0.0, -0.190), pelr=(-18, 11, 0), ch=(-34, 18, 2), lh=S(0.28, -0.30, -0.02), ld=(-78, 2), le=(-1.0, 0.0, -0.2), rh=S(-0.06, -0.38, -0.32), wd=(-22, -6))
    back_to_guard(c)
    half_step(c, 7)
    c.step("l", dict(w=0.62), dict(a=0.30), (0.80, 0.10, 2), lift=0.07)
    c.trail("r", (0.12, -0.14, -36), w=0.94)
    c.step("l", dict(r=0.32), dict(r=0.62), G["fl"][:3], lift=0.045, out=-6.0, land=12.0)
    c.step("r", dict(r=0.62), dict(r=0.88), G["fr"][:3], lift=0.035, out=-4.0, land=12.0)


@move("twin_cross", "dual", of="twin_cross", strikes=("main", TIP), sign=11, home=dict(r=0.38))
def cross(c, L):
    """Both blades crossed over her head, held there for as long as one draws breath, and down together with a leap: heavy, and slow enough to be
    seen by somebody who is just turning round to the other sister, who does the same."""
    high = dict(rh=S(0.10, -0.21, 0.36), wd=(78, 60), edge=(0.95, 0.0, 0.1), er=26, lh=S(0.15, 0.20, 0.34), ld=(-78, 60), le=(0.95, 0.0, 0.1), el=26)
    c.key(t=0, pose=G)
    c.key(t=6, **upper(dict(shifted(G, pel=(0.05, 0, 0.01), ch=(4, -4, 0)), rh=S(0.36, -0.26, -0.02), wd=(20, 34), edge=(0.6, 0.0, -0.7), lh=S(0.36, 0.26, -0.02), ld=(-20, 34), le=(0.6, 0.0, -0.7))))
    c.key(t=12, **upper(dict(G, pel=(0.10, 0, -0.085), pelr=(-6, 2, 0), ch=(-4, -3, 0), hd=(0, 5, 0), **high)))
    c.key(w=0.55, **upper(dict(G, pel=(0.09, 0, -0.080), pelr=(-6, 1, 0), ch=(-4, -7, 0), hd=(0, 6, 0), **dict(high, wd=(86, 62), ld=(-86, 62)))))
    c.key(w=0.80, **upper(dict(G, pel=(0.07, 0, -0.130), pelr=(-6, 2, 0), ch=(-4, -12, 0), hd=(0, 9, 0), **dict(high, rh=S(0.04, -0.21, 0.37), wd=(112, 66), lh=S(0.07, 0.20, 0.36), ld=(-112, 66)))))
    c.key(a=0.0, pel=(0.52, 0.0, -0.150), pelr=(0, 14, 0), ch=(0, 20, 0), hd=(0, 6, 0), rh=S(0.44, -0.16, 0.20), wd=(18, 58), edge=(0.8, 0.0, -0.4), er=12, lh=S(0.45, 0.16, 0.18), ld=(-18, 58), le=(0.8, 0.0, -0.4), el=12)
    c.key(a=0.5, pel=(0.70, 0.0, -0.205), pelr=(0, 20, 0), ch=(0, 33, 0), rh=S(0.54, -0.12, -0.05), wd=(12, 6), edge=(0.1, 0.0, -1.0), er=8, lh=S(0.55, 0.12, -0.07), ld=(-12, 6), le=(0.1, 0.0, -1.0), el=8)
    c.key(a=1.0, pel=(0.73, 0.0, -0.245), pelr=(0, 22, 0), ch=(0, 38, 0), hd=(0, 10, 0), rh=S(0.46, -0.14, -0.27), wd=(16, -27), edge=(-0.4, 0.0, -0.9), er=4, lh=S(0.47, 0.14, -0.29), ld=(-16, -27), le=(-0.4, 0.0, -0.9), el=4)
    c.key(r=0.10, pel=(0.71, 0.0, -0.260), ch=(0, 41, 0), hd=(0, 14, 0), rh=S(0.42, -0.16, -0.32), wd=(20, -33), lh=S(0.43, 0.16, -0.34), ld=(-20, -33))
    c.key(r=0.34, pel=(0.66, 0.0, -0.245), pelr=(0, 19, 0), ch=(0, 37, 0), hd=(0, 10, 0), rh=S(0.40, -0.18, -0.33), wd=(20, -32), lh=S(0.41, 0.18, -0.35), ld=(-20, -32))
    back_to_guard(c, r=0.70)
    half_step(c, 11)
    c.step("r", dict(w=0.74), dict(a=0.30), (0.98, -0.11, -4), lift=0.10, out=30)
    c.trail("l", (0.34, 0.14, 32), w=0.90)
    c.step("r", dict(r=0.38), dict(r=0.62), (0.44, -0.13, -10), lift=0.05, out=-6.0, land=12.0)
    c.step("l", dict(r=0.58), dict(r=0.80), G["fl"][:3], lift=0.04, out=-4.0, land=12.0)
    c.step("r", dict(r=0.80), dict(r=0.97), G["fr"][:3], lift=0.03, out=-4.0, land=10.0)


@move("twin_fill", "dual", of="twin_fill", strikes=("main", TIP), lead=0.0, home=dict(r=0.36))
def fill(c, L):
    """Five metres in five ticks. She folds up over her front knee, both blades swept back; what comes then is a flat dash with one point ahead, and the
    other blade still behind her. She runs past the place on her own feet, for nobody stops dead after that."""
    wings = dict(pel=(-0.04, 0.0, -0.300), pelr=(-4, 22, 0), ch=(-6, 40, 0), hd=(0, 2, 0), rh=S(-0.16, -0.43, -0.16), wd=(-154, 4), edge=(0.0, 0.0, -1.0), er=10,
                 lh=S(-0.16, 0.43, -0.16), ld=(154, 4), le=(0.0, 0.0, -1.0), el=10)
    c.key(t=0, pose=G)
    c.key(t=5, **upper(dict(shifted(G, pel=(0.04, 0, -0.06), ch=(-1, 10, 0)), rh=S(0.10, -0.44, -0.30), wd=(-60, -18), edge=(0.0, 0.0, -1.0), lh=S(0.10, 0.44, -0.30), ld=(60, -18), le=(0.0, 0.0, -1.0))))
    c.key(t=11, **wings)
    c.key(w=0.76, **dict(wings, pel=(-0.10, 0.0, -0.370), ch=(-10, 47, 0), hd=(0, 0, 0), rh=S(-0.20, -0.42, -0.10), wd=(-158, 10), lh=S(-0.20, 0.42, -0.10), ld=(158, 10)))
    c.key(w=0.92, **dict(wings, pel=(0.04, 0.0, -0.280), pelr=(-8, 26, 0), ch=(-14, 44, 0), rh=S(-0.05, -0.36, -0.24), wd=(-60, -6)))
    c.key(a=0.0, pel=(0.03, 0.0, -0.230), pelr=(-4, 24, 0), ch=(-4, 38, 0), hd=(0, 2, 0), rh=S(0.19, -0.26, -0.20), wd=(8, 2), edge=LEVEL, er=14, lh=S(-0.14, 0.44, -0.12), ld=(156, 6), el=10)
    c.key(a=0.6, pelr=(8, 22, 0), ch=(12, 34, 0), rh=S(0.30, -0.15, -0.17), wd=(3, 1), edge=LEVEL)
    c.key(a=1.0, pel=(-0.02 + L, 0.0, -0.225), pelr=(10, 18, 0), ch=(14, 28, 0), rh=S(0.32, -0.15, -0.17), wd=(3, 1), edge=LEVEL, lh=S(-0.12, 0.46, -0.16), ld=(150, 2))
    c.key(r=0.10, pel=(0.05 + L, 0.0, -0.245), pelr=(8, 6, 0), ch=(12, 14, 0), hd=(0, 5, 0), rh=S(0.44, -0.10, -0.18), wd=(4, -2), edge=LEVEL)
    c.key(r=0.30, pel=(0.05 + L, 0.0, -0.225), pelr=(4, 7, 0), ch=(8, 13, 0), rh=S(0.40, -0.12, -0.22), wd=(6, -6), edge=(-0.2, 0.0, -1.0), lh=S(0.04, 0.42, -0.30), ld=(70, -14))
    c.key(r=0.62, **upper(moved(dict(shifted(G, pel=(0.03, 0.0, 0.01), ch=(2, 2, 0)), lh=S(0.22, 0.34, -0.34), ld=(-6, -30)), f=L)))
    c.key(r=1.0, pose=moved(G, f=L))
    c.key(t=0, fl=G["fl"], fr=G["fr"])
    c.step("l", 2, 11, (-0.40, 0.14, 34), lift=0.03)
    c.step("r", 12, 20, (0.24, -0.12, -4), lift=0.025)
    c.key(w=0.84, fl=(-0.40, 0.14, 34, 28, 0.0), fr=(0.24, -0.12, -4, 0, 0))
    c.key(a=0.0, fl=(-0.40, 0.14, 30, 56, 0.04), fr=(0.40, -0.11, -4, -8, 0.05))
    for a, hips, back, up in ((0.2, 0.02, -0.40, 0.05), (0.4, 0.01, -0.40, 0.08), (0.6, 0.0, -0.39, 0.09), (0.8, -0.01, -0.36, 0.08)):             # (all of her goes along: at a metre a tick nobody walks)
        c.key(a=a, pel=(hips + a * L, 0.0, -0.225), fl=(back + a * L, 0.13, 26, 60, up), fr=(0.40 + a * L, -0.11, -4, -8, 0.045))
    c.key(a=1.0, fl=(-0.32 + L, 0.13, 24, 46, 0.05), fr=(0.40 + L, -0.11, -4, -10, 0.0))
    c.key(r=0.05, fl=(-0.30 + L, 0.13, 28, 30, 0.0), fr=(0.40 + L, -0.11, -4, 0, 0.0))
    c.key(r=0.34, fl=(-0.30 + L, 0.13, 28, 12, 0.0), fr=(0.40 + L, -0.11, -4, 0, 0.0))
    home = moved(G, f=L)
    c.step("r", dict(r=0.36), dict(r=0.62), home["fr"][:3], lift=0.04, out=-6.0, land=12.0)
    c.step("l", dict(r=0.62), dict(r=0.86), home["fl"][:3], lift=0.035, out=10.0, land=8.0)


@move("twin_water", "dual", of="twin_water", strikes=("main", TIP), advance=(1.0, 36, 43, 60, 70), home=dict(r=0.24))
def water(c, L):
    """She goes down until the front knee is a table and turns her back half on you, both blades over the sand on her left. Then the two of them come
    round one behind the other, like a wave and the wave after it, a hand's breadth over the ground, and rise on the other side before they
    reach her sister."""
    c.key(t=0, pose=G)
    c.key(t=6, **upper(dict(shifted(G, pel=(0.02, 0.01, -0.10), pelr=(10, 4, 0), ch=(20, 6, 0)), rh=S(0.32, 0.02, -0.34), wd=(74, -16), edge=(0.0, 0.4, -0.9), lh=S(0.10, 0.44, -0.28), ld=(70, -16), le=(0.0, 0.3, -0.9))))
    low = dict(pel=(0.02, 0.03, -0.330), pelr=(30, 14, 0), ch=(58, 26, -4), hd=(0, 6, 0), rh=S(0.12, 0.33, -0.30), wd=(138, -9), edge=(-0.4, -0.5, -0.7), er=6,
               lh=S(-0.26, 0.40, -0.18), ld=(172, -14), le=(0.0, -0.4, -0.9), el=14)
    c.key(t=14, **low)
    c.key(w=0.80, **dict(low, pel=(0.0, 0.04, -0.360), pelr=(34, 14, 0), ch=(66, 28, -4), rh=S(0.06, 0.34, -0.29), wd=(150, -9), lh=S(-0.30, 0.36, -0.17), ld=(184, -14)))
    c.key(a=0.0, pel=(0.42, 0.0, -0.365), pelr=(14, 16, 0), ch=(32, 26, -2), hd=(0, 4, 0), rh=S(0.37, 0.30, -0.28), wd=(66, -8), edge=(0.6, -0.7, -0.2), er=4, lh=S(-0.02, 0.48, -0.24), ld=(118, -12), le=(0.4, 0.2, -0.9), el=8)
    c.key(a=0.36, pel=(0.60, 0.0, -0.365), pelr=(0, 17, 0), ch=(8, 27, 0), rh=S(0.54, 0.06, -0.24), wd=(16, -7), edge=(0.2, -1.0, 0.0), lh=S(0.24, 0.44, -0.26), ld=(74, -10), le=(0.6, -0.6, -0.4))
    c.key(a=0.70, pel=(0.66, 0.0, -0.360), pelr=(-10, 16, 0), ch=(-10, 25, 1), rh=S(0.53, -0.18, -0.20), wd=(-22, -4), edge=(-0.3, -0.9, 0.1), lh=S(0.44, 0.28, -0.27), ld=(34, -8), le=(0.4, -0.9, -0.1))
    c.key(a=1.0, pel=(0.68, 0.0, -0.350), pelr=(-16, 15, 0), ch=(-22, 22, 2), rh=S(0.43, -0.34, -0.12), wd=(-50, 6), edge=(-0.7, -0.6, 0.2), lh=S(0.52, 0.08, -0.26), ld=(4, -7), le=(0.0, -1.0, 0.0))
    c.key(r=0.08, pel=(0.68, 0.0, -0.330), pelr=(-20, 13, 0), ch=(-32, 18, 3), rh=S(0.26, -0.44, 0.02), wd=(-70, 34), edge=(-0.9, -0.2, 0.3), lh=S(0.50, -0.10, -0.22), ld=(-24, -2), le=(-0.3, -0.9, 0.1))
    c.key(r=0.22, pel=(0.64, 0.0, -0.310), pelr=(-20, 12, 0), ch=(-34, 16, 3), rh=S(0.16, -0.44, 0.08), wd=(-78, 48), edge=(-0.9, 0.1, 0.4), lh=S(0.44, -0.16, -0.17), ld=(-38, 4), le=(-0.6, -0.8, 0.1))
    c.key(r=0.42, pel=(0.34, 0.0, -0.200), pelr=(-10, 8, 0), ch=(-16, 13, 0), rh=S(0.24, -0.38, -0.12), wd=(-30, 14), edge=(0.0, 0.0, -1.0), lh=S(0.38, 0.12, -0.26), ld=(-24, -14), le=(-0.4, 0.0, -0.9))
    back_to_guard(c, r=0.68)
    c.key(t=0, fl=G["fl"], fr=G["fr"])
    c.step("r", 2, 13, (0.34, -0.17, -14), lift=0.03, out=10.0, land=-4.0)
    c.key(t=14, fl=(-0.17, 0.15, 34, 14, 0))
    c.key(w=0.78, fr=(0.34, -0.17, -14, 0, 0), fl=(-0.17, 0.15, 34, 22, 0))
    c.key(t=37, fr=(0.44, -0.16, -10, 6, 0.045), fl=(-0.13, 0.15, 34, 44, 0.03))
    c.key(t=41, fr=(0.76, -0.14, -6, -4, 0.050), fl=(0.02, 0.15, 36, 48, 0.04))
    c.key(a=0.0, fr=(0.92, -0.13, -4, -8, 0.0), fl=(0.10, 0.16, 38, 46, 0.0))
    c.key(a=0.4, fr=(0.92, -0.13, -4, 0, 0.0))
    c.key(r=0.16, fr=(0.92, -0.13, -4, 0, 0.0), fl=(0.10, 0.16, 38, 40, 0.0))
    # Home in one push off the front foot: both leave the ground together, because the game may have carried her further than this.
    c.key(r=0.24, fr=(0.86, -0.13, -4, -10, 0.035), fl=(0.04, 0.16, 36, 20, 0.035))
    c.key(r=0.36, fr=(0.46, -0.13, -8, 10, 0.05), fl=(-0.10, 0.15, 32, 6, 0.03))
    c.key(r=0.46, fr=(0.20, -0.135, -10, 14, 0.0), fl=(-0.17, 0.15, 28, 10, 0.0))
    c.key(r=0.56, fr=G["fr"], fl=G["fl"])


PLANTED, TAKEN = 15, 81                                # she lets go of the sword, and has it again
GRIPS, GRIPS_END = 50, 62                              # what the game repeats for as long as somebody is in her hand
STUCK = Weapon("SM_Katana_A", KATANA.radius, 0.660, -0.193, tilt=KATANA.tilt)            # the last hand's breadth of it may go under the ground
# The thumb is down there. A pitch beyond ninety degrees is the same as the opposite yaw, and it keeps the way from the open hand to the hilt one
# plain turn of the forearm: written as (120, -80) the hand goes round by the front, and the arm turns over in two frames.
HILT = dict(lh=S(0.270, 0.270, -0.470), ld=(-60, -100), le=(1.0, 0.0, 0.0))


@move("saku_grasp", "dual", of="saku_grasp", strikes=("hand", "l"), sign=6, off=STUCK, mirror=False, loop_from=GRIPS, loop_to=GRIPS_END, home=63,
      shows=[Shown(KATANA, "main", "hand_r"), Shown(STUCK, "off", "hand_l", 0, PLANTED, read=0), Shown(STUCK, "off", GROUND, PLANTED + 1, TAKEN - 1, read=PLANTED), Shown(STUCK, "off", "hand_l", TAKEN, None, read=0)])
def grasp(c, L):
    """She has no other half left and reaches for the nearest one. The left sword goes into the sand beside her, and then there is an open hand, held
    out with the fingers spread: no blade to be turned aside. It closes on you or on nothing, and she stands there with it for a while."""
    open_ = dict(lh=S(0.34, 0.24, 0.02), ld=(-64, 40), le=(0.75, 0.0, 0.65), lo=1.7, el=14)
    c.key(t=0, pose=G)
    c.key(t=6, **upper(dict(shifted(G, pel=(0.08, 0.02, -0.02), ch=(8, 0, 0)), rh=S(0.10, -0.38, -0.20), wd=(-10, 10), edge=LEVEL, lh=S(0.34, 0.33, -0.12), ld=(-60, -102), le=(1.0, 0.0, 0.0))))
    c.key(t=13, **upper(dict(shifted(G, pel=(0.08, 0.05, -0.130), ch=(12, 9, 0)), rh=S(0.0, -0.42, -0.22), wd=(-26, 6), edge=LEVEL, **dict(HILT, lo=0.0))))
    c.key(t=PLANTED + 1, lh=HILT["lh"], ld=HILT["ld"], le=HILT["le"], lo=0.2)
    c.key(t=PLANTED + 4, ld=(-60, -92), le=(1.0, 0.0, 0.0), lo=1.1)
    c.key(t=PLANTED + 7, ld=(-61, -30), lo=1.5)
    c.key(w=0.62, pel=(0.04, 0.0, -0.170), pelr=(12, 4, 0), ch=(26, 8, 0), hd=(0, 4, 0), rh=S(-0.06, -0.40, -0.30), wd=(-40, 0), edge=LEVEL, er=6, **open_)
    c.key(w=0.84, pel=(0.02, 0.0, -0.190), pelr=(16, 4, 0), ch=(34, 8, 0), hd=(0, 4, 0), rh=S(-0.06, -0.40, -0.30), wd=(-42, 0), edge=LEVEL, er=6, **dict(open_, lh=S(0.26, 0.28, 0.05)))
    c.key(a=0.0, pel=(0.52, 0.0, -0.190), pelr=(-6, 14, 0), ch=(-14, 26, 0), hd=(0, 4, 0), rh=S(-0.12, -0.42, -0.26), wd=(-60, 6), edge=LEVEL, lh=S(0.52, 0.13, -0.02), ld=(-80, 16), le=(1.0, 0.0, 0.2), lo=1.6, el=6)
    c.key(a=0.5, pel=(0.66, 0.0, -0.215), pelr=(-16, 17, 0), ch=(-30, 32, 0), lh=S(0.58, 0.06, -0.04), ld=(-86, 6), le=(1.0, 0.0, 0.0), lo=1.0)
    c.key(a=1.0, pel=(0.68, 0.0, -0.220), pelr=(-18, 17, 0), ch=(-34, 32, 0), rh=S(-0.14, -0.42, -0.24), wd=(-66, 8), lh=S(0.58, 0.04, -0.05), ld=(-88, 4), le=(1.0, 0.0, -0.1), lo=0.1)
    # Whoever is in the hand is not let go: she leans back and tugs, short and hard, until he tears himself loose.
    for t, back in ((GRIPS, 0.0), (GRIPS + 3, 0.0), (GRIPS + 7, 0.03), (GRIPS + 11, 0.0), (GRIPS_END + 3, 0.0)):       # (the hips are a little ahead of the clock)
        c.key(t=t, pel=(0.61 - back, 0.0, -0.215), pelr=(-14, 14, 0), ch=(-26 - 60 * back, 27 - 40 * back, 0), hd=(0, 4, 0), rh=S(-0.12, -0.42, -0.25), wd=(-62, 6), edge=LEVEL, lh=S(0.51 - back, 0.04, -0.06), ld=(-85, 8), le=(1.0, 0.0, -0.1), lo=0.0, el=6)
    c.key(t=71, pel=(0.34, 0.02, -0.180), pelr=(0, 10, 0), ch=(-2, 18, 0), hd=(2, 10, 0), lh=S(0.36, 0.14, -0.16), ld=(-74, -40), le=(1.0, 0.0, 0.0), lo=0.6, rh=S(0.0, -0.40, -0.30), wd=(-34, -8))
    c.key(t=TAKEN - 5, pel=(0.08, 0.05, -0.150), pelr=(2, 8, 0), ch=(8, 17, 0), hd=(6, 14, 0), lh=(HILT["lh"][0], HILT["lh"][1] , HILT["lh"][2] - 0.03), ld=HILT["ld"], le=HILT["le"], lo=0.9)
    c.key(t=TAKEN - 1, **upper(dict(shifted(G, pel=(0.08, 0.05, -0.130), ch=(12, 9, 0)), rh=S(0.06, -0.38, -0.32), wd=(-14, -14), edge=LEVEL, **dict(HILT, lo=0.0))))
    c.key(t=TAKEN + 2, lh=HILT["lh"], ld=HILT["ld"], le=HILT["le"], lo=0.0)
    c.key(t=88, **upper(dict(shifted(G, pel=(0.04, 0.02, -0.01), ch=(5, 2, 0)), lh=S(0.32, 0.31, -0.24), ld=(-40, -66), le=(0.4, 0.0, -0.8), lo=0.0)))
    c.key(r=1.0, pose=G)
    c.key(t=0, fl=G["fl"], fr=G["fr"])
    c.step("r", 1, 9, (0.32, -0.13, -8), lift=0.03, out=10.0, land=-4.0)
    c.step("l", dict(w=0.70), dict(a=0.40), (0.94, 0.10, 2), lift=0.07)
    c.trail("r", (0.32, -0.14, -36), w=0.94)
    c.step("l", dict(t=63), dict(t=78), G["fl"][:3], lift=0.06, out=-6.0, land=12.0)
    c.step("r", dict(t=84), dict(t=93), G["fr"][:3], lift=0.03, out=-4.0, land=10.0)


# --- A blow that meets her blades ----------------------------------------------------------------------------------------------------------------

@free
def dual_block():
    """Frame 0 is the blow already: both blades up and crossed before her face, driven back; the points sink again while the arms still give."""
    c = Clip("dual_block", "dual", frames=18)
    cross_ = dict(shifted(G, pel=(-0.07, 0.0, -0.045), ch=(2, -14, 0), hd=(0, 5, 0)), rh=S(0.30, -0.15, 0.02), wd=(52, 48), edge=(0.85, -0.3, 0.0), er=22, lh=S(0.27, 0.15, 0.0), ld=(-52, 48), le=(0.85, 0.3, 0.0), el=22)
    c.key(t=0, pose=cross_)
    c.key(t=3, pose=dict(shifted(cross_, pel=(-0.035, 0.0, -0.02), ch=(0, -3, 0)), rh=S(0.27, -0.16, 0.02), lh=S(0.24, 0.16, 0.0)))
    c.key(t=10, pose=dict(shifted(G, pel=(0.01, 0.0, -0.005), ch=(1, 2, 0)), rh=S(0.34, -0.23, -0.20), wd=(32, 0), edge=(0.2, 0.0, -0.9), lh=S(0.32, 0.24, -0.21), ld=(-34, 0), le=(0.2, 0.0, -0.9)))
    c.key(t=18, pose=G)
    return c


# --- How it ends -----------------------------------------------------------------------------------------------------------------------------------

# On one knee, the blades beside her; and lying more on her left side than on her face, so that the empty sheaths do not stand up like
# posts: with a yaw and a roll of a quarter turn each, what the pitch lacks of ninety degrees is how far she lies on her side.
KNEE = dict(G, pel=(-0.10, 0.0, -0.455), pelr=(-6, 18, 0), ch=(-8, 34, 2), hd=(0, 40, 2), fl=(0.20, 0.14, 6, 0, 0), fr=(-0.38, -0.13, -20, 58, 0),
            rh=S(0.20, -0.33, -0.41), wd=(-14, -8), edge=(0.0, 0.0, -1.0), er=6, lh=S(0.22, 0.32, -0.40), ld=(12, -8), le=(0.0, 0.0, -1.0), el=6)
PRONE = dict(G, pel=(0.450, 0.04, -0.735), pelr=(-90, 30, -90), ch=(-86, 46, -86), hd=(-40, 78, -30), fl=(-0.57, 0.06, -20, 140, 0.045), fr=(-0.42, -0.20, -40, 150, 0.075),
             rh=S(0.36, -0.40, -0.09), wd=(-26, 0), edge=(0.0, -1.0, 0.0), er=0, lh=S(0.40, 0.24, -0.05), ld=(24, 1), le=(0.0, 1.0, 0.0), el=0, lo=0.8, ro=0.6)


@free
def nozomi_fall():
    """It is her turn, and she goes. The points go down, she walks up to the blade, two steps, not slower than one walks to a door; looks up once to
    where the moon will be; and then the knees go, first one and then the other, and she falls past him on the outer side, away from her sister.
    Written like everything here for the right-handed one and made for the other alone."""
    c = Clip("nozomi_fall", "dual", frames=126, fps=30, mirror="only", lies=True)
    way, there = 38.0, (0.40, 0.10)
    at = lambda pose, share=1.0: turned(pose, way * share, there[0] * share, there[1] * share)
    hang = dict(G, pel=(0.0, 0.0, -0.045), pelr=(0, 1, 0), ch=(0, 2, 0), hd=(0, 2, 0), rh=S(0.06, -0.29, -0.47), wd=(4, -46), er=4, lh=S(0.05, 0.30, -0.47), ld=(-5, -47), el=4)
    c.key(t=0, pose=G)
    c.key(t=8, **upper(dict(shifted(hang, pel=(0.03, 0, -0.03), ch=(0, 3, 0)))))
    c.key(t=16, **upper(dict(at(hang, 0.35), hd=(0, 2, 0))))
    c.key(t=25, **upper(dict(at(shifted(hang, pel=(0, 0, -0.012)), 0.75), hd=(4, 3, 0))))
    c.key(t=34, **upper(dict(at(hang), hd=(8, 2, 0))))
    c.key(t=42, **upper(dict(at(shifted(hang, ch=(0, -5, 0), pel=(0, 0, 0.008))), hd=(6, -22, 0))))
    c.key(t=54, **upper(dict(at(shifted(hang, ch=(0, -5, 0), pel=(0, 0, 0.006))), hd=(4, -24, 0))))
    c.key(t=63, **upper(dict(at(shifted(hang, ch=(0, 6, 0), pel=(-0.01, 0, -0.03))), hd=(way * 0.6, 22, 0))))
    c.key(t=72, **upper(at(dict(shifted(KNEE, pel=(0, 0, -0.014), ch=(0, 6, 0))))))
    c.key(t=78, **upper(at(KNEE)))
    c.key(t=86, **upper(at(shifted(KNEE, pel=(0.05, 0.01, 0.01), ch=(2, 5, -2), hd=(2, 8, -3)))))
    c.key(t=93, **upper(at(dict(shifted(KNEE, pel=(0.16, 0.03, 0.020)), pelr=(2, 40, -2), ch=(4, 66, -5), hd=(20, 58, 0), rh=S(0.30, -0.34, -0.30), lh=S(0.30, 0.32, -0.28)))))
    c.key(t=97, pel=at(dict(KNEE, pel=(0.32, 0.03, -0.470)))["pel"])
    c.key(t=101, **upper(at(dict(PRONE, pel=(0.42, 0.03, -0.655), pelr=(-1, 58, 0), ch=(4, 80, 0), hd=(12, 66, 0), rh=S(0.42, -0.34, -0.10), wd=(-20, 0), lh=S(0.38, 0.32, -0.10), ld=(14, 0), lo=0.2, ro=0.2))))
    c.key(t=105, **upper(at(dict(PRONE, pel=(0.44, 0.03, -0.770), pelr=(-30, 70, -28), ch=(-20, 80, -18), hd=(6, 74, -8)))))
    c.key(t=114, **upper(at(PRONE)))
    c.key(t=126, **upper(at(PRONE)))
    # Feet: right, left, right; then the right one goes back and under, and the left one after it.
    c.key(t=0, fl=G["fl"], fr=G["fr"])
    stand = dict(fl=(-0.03, 0.115, 14, 0, 0), fr=(0.04, -0.110, -10, 0, 0))
    ends = at(dict(hang, **stand))
    c.step("l", 5, 15, (0.24, 0.17, 24), lift=0.05, out=30.0, land=-10.0)
    c.step("r", 15, 25, ends["fr"][:3], lift=0.05, out=30.0, land=-10.0)
    c.step("l", 24, 33, ends["fl"][:3], lift=0.03, out=16.0, land=-4.0)
    knee, flat = at(KNEE), at(PRONE)
    c.key(t=60, fr=ends["fr"], fl=ends["fl"])
    c.step("r", 60, 69, knee["fr"][:3], lift=0.03)
    c.key(t=71, fr=knee["fr"][:3] + (10, 0.0))
    c.key(t=77, fr=knee["fr"])
    c.key(t=80, fl=ends["fl"])
    away = lambda f, l, yaw, pitch, up: at(dict(KNEE, fl=(f, l, yaw, pitch, up)))["fl"]
    c.key(t=84, fl=ends["fl"][:3] + (34, 0.0), fr=knee["fr"])
    c.key(t=88, fl=away(-0.14, 0.14, 6, 58, 0.03))
    c.key(t=93, fl=away(-0.30, 0.13, 6, 58, 0.0), fr=knee["fr"])
    c.key(t=96, fl=away(-0.30, 0.13, 6, 62, 0.0), fr=knee["fr"][:3] + (62, 0.0))
    c.key(t=102, fl=away(-0.54, 0.13, 6, 108, 0.02), fr=at(dict(KNEE, fr=(-0.56, -0.13, -6, 108, 0.02)))["fr"])
    c.key(t=109, fl=flat["fl"], fr=flat["fr"])
    none, side = (0.0, 0.0, 0.0), at(dict(KNEE, pl=(0.1, 0.8, 0.1), pr=(0.1, -0.8, 0.1)))
    c.key(t=95, pl=none, pr=none)
    c.key(t=102, pl=side["pl"], pr=side["pr"])
    return c


HALTS, HANGS, LETS_GO, ROUND, ROUND_END = 9, (40, 88), 156, 200, 320


@free
def saku_reach():
    """The blow that has no second half. The blade starts down and stops where her sister's would have taken over: nothing holds it, and it will not go
    on. It hangs there, and only the point begins to shake. Then the arm gives way, she comes down on her knees and lays both swords in the sand,
    and what is left of her holds out a hand, for somebody to write with.

    It goes round between ROUND and ROUND_END for as long as they talk. What comes after is the end: the hand opens, sinks, and she folds up
    over it."""
    c = Clip("saku_reach", "dual", frames=384, fps=30, loop_from=ROUND, loop_to=ROUND_END, waits=HANGS, mirror=False,
             shows=[Shown(KATANA, "main", "hand_r", 0, LETS_GO, read=60), Shown(KATANA, "main", GROUND, LETS_GO + 1, None, read=LETS_GO),
                    Shown(KATANA, "off", "hand_l", 0, LETS_GO, read=60), Shown(KATANA, "off", GROUND, LETS_GO + 1, None, read=LETS_GO)])
    stop = dict(G, pel=(0.20, 0.0, -0.130), pelr=(-4, 9, 0), ch=(-8, 13, 0), hd=(0, 4, 0), fl=(-0.17, 0.15, 28, 12, 0), fr=(0.36, -0.115, -4, 0, 0),
                rh=S(0.45, -0.17, 0.14), wd=(-4, 34), edge=(0.6, 0.2, -0.7), er=10, lh=S(0.16, 0.33, -0.34), ld=(-2, -28), le=DOWN, el=8)
    c.key(t=0, **upper(dict(SIGN, wd=(14, 112), lh=S(0.30, 0.26, -0.26), ld=(-4, -10))))
    c.key(t=4, **upper(dict(shifted(stop, pel=(-0.03, 0, 0.01), ch=(-4, -7, 0)), rh=S(0.36, -0.20, 0.27), wd=(-2, 66))))
    c.key(t=HALTS, **upper(stop))
    c.key(t=HALTS + 2, **upper(dict(shifted(stop, pel=(-0.008, 0, 0), ch=(0, -2, 0)), wd=(-4, 38))))
    # It shakes a little and then more; she looks at it, and not at him. It goes on like that until she has said what it is that happens to her: the
    # game sends the clip round between the two frames of HANGS, and the shaking has come to its full measure there.
    here, there = HANGS
    for t in range(14, there + 1, 2):
        i, a = min((t - 14) / (here - 14), 1.0), 2 * math.pi * (t - here) / (there - here) if t > here else 0.0
        shake, look, s = 0.3 + 1.3 * i, min(i * 2.2, 1.0), 1 if t % 4 else -1
        c.key(t=t, **upper(dict(shifted(stop, pel=(0, 0, -0.012 * i + 0.003 * math.sin(a)), ch=(0.6 * math.sin(a), 1.6 * i - 0.5 * math.sin(2 * a), 0), hd=(-3 * look, -8 * look + 1.0 * math.sin(a), 0)),
                                rh=S(0.45 - 0.016 * i, -0.17, 0.14 - 0.024 * i + 0.002 * shake * s - 0.004 * math.sin(a)), wd=(-4 + 0.5 * shake * s, 34 - 2.0 * i - 0.8 * shake * s - 0.7 * math.sin(a)))))
    c.key(t=there + 12, **upper(dict(shifted(stop, pel=(-0.02, 0, -0.03), ch=(2, 8, 0), hd=(-2, 12, 0)), rh=S(0.40, -0.21, -0.16), wd=(0, -12), edge=(0.0, 0.0, -1.0), lh=S(0.16, 0.32, -0.40), ld=(0, -30))))
    c.key(t=there + 22, **upper(dict(shifted(stop, pel=(-0.05, 0, -0.06), ch=(3, 14, 0), hd=(0, 28, 0)), rh=S(0.32, -0.25, -0.34), wd=(2, -30), edge=DOWN, lh=S(0.16, 0.31, -0.42), ld=(-2, -30))))
    c.key(t=there + 42, **upper(dict(shifted(KNEE, pel=(0.05, 0, -0.012), ch=(0, 4, 0), hd=(0, 2, 0)), rh=S(0.26, -0.30, -0.36), wd=(-6, -12), lh=S(0.26, 0.30, -0.36), ld=(6, -12))))
    sits = dict(pel=(-0.06, 0.0, -0.625), pelr=(0, 8, 0), ch=(0, 14, 0), hd=(0, 16, 0), edge=(0.0, 0.0, -1.0), le=(0.0, 0.0, -1.0))
    lays = dict(sits, pel=(-0.05, 0.0, -0.600), pelr=(0, 36, 0), ch=(0, 70, 0), hd=(0, 58, 0), rh=S(0.20, -0.31, -0.42), wd=(-6, -2), edge=(0.0, -1.0, -0.1), er=0, lh=S(0.20, 0.31, -0.42), ld=(6, -2), le=(0.0, 1.0, -0.1), el=0)
    c.key(t=there + 60, **dict(sits, pel=(-0.03, 0, -0.548), pelr=(0, 20, 0), ch=(0, 40, 0), hd=(0, 34, 0), rh=S(0.26, -0.33, -0.32), wd=(-6, -8), lh=S(0.26, 0.33, -0.32), ld=(6, -8)))
    c.key(t=LETS_GO - 2, ro=0.0, lo=0.0, **lays)
    c.key(t=LETS_GO + 1, ro=0.5, lo=0.5, **lays)
    c.key(t=LETS_GO + 7, **upper(dict(shifted(dict(G, **lays), ch=(0, -10, 0), hd=(0, -8, 0), pel=(0, 0, -0.01)), rh=S(0.22, -0.28, -0.35), lh=S(0.22, 0.28, -0.35), ro=1.0, lo=1.0)))
    # The left hand lies on her knee, on the white band; the right one is held out, palm down, as if there were another under it.
    asks = dict(sits, rh=S(0.47, -0.05, -0.21), wd=(84, 6), edge=(1.0, 0.0, 0.05), er=6, ro=1.15, lh=S(0.24, 0.12, -0.41), ld=(-70, 0), le=(0.9, 0.0, -0.3), el=0, lo=0.9)
    c.key(t=ROUND - 18, **dict(asks, pel=(-0.07, 0.0, -0.622), ch=(4, 14, 0), hd=(0, 12, 0), rh=S(0.40, -0.10, -0.25)))
    for i in range(13):
        a = 2 * math.pi * i / 12
        c.key(t=ROUND + (ROUND_END - ROUND) * i / 12, **dict(asks, pel=(-0.07, 0.003 * math.sin(a), -0.625 + 0.003 * math.sin(3 * a)), ch=(5, 14 - 1.6 * math.sin(3 * a - 0.5), 0.8 * math.sin(a)),
                                                          hd=(-1 + 2 * math.sin(a), 13 + 3 * math.sin(a + 1.2), 2.0 * math.sin(a)), rh=S(0.47, -0.05, -0.21 + 0.006 * math.sin(3 * a - 1.0)), wd=(84, 6 + 1.2 * math.sin(6 * a))))
    e = ROUND_END
    c.key(t=e + 10, **dict(asks, pel=(-0.07, 0.0, -0.626), ch=(5, 13, 1), hd=(0, 4, 3), rh=S(0.48, -0.05, -0.19), ro=1.3))
    c.key(t=e + 22, **dict(asks, pel=(-0.07, 0.0, -0.630), pelr=(0, 12, 0), ch=(4, 24, 2), hd=(2, 24, 6), rh=S(0.40, -0.07, -0.31), wd=(78, -6), edge=(1.0, 0.0, -0.3), ro=1.0))
    c.key(t=e + 34, **dict(asks, pel=(-0.09, 0.0, -0.640), pelr=(2, 34, 1), ch=(6, 60, 4), hd=(8, 66, 8), rh=S(0.30, -0.14, -0.32), wd=(70, -4), edge=(1.0, 0.0, 0.0), ro=1.0, lh=S(0.22, 0.20, -0.33), ld=(-60, 0), le=(1.0, 0.0, 0.0), lo=1.0))
    c.key(t=e + 45, **dict(asks, pel=(-0.12, 0.0, -0.636), pelr=(4, 66, 1), ch=(9, 98, 4), hd=(20, 88, 8), rh=S(0.30, -0.24, -0.17), wd=(74, 2), edge=(1.0, 0.0, 0.1), ro=1.2, er=30, lh=S(0.20, 0.27, -0.17), ld=(-74, 2), le=(1.0, 0.0, 0.1), lo=1.2, el=30))
    rests = dict(asks, pel=(-0.12, 0.0, -0.640), pelr=(4, 68, 1), ch=(10, 101, 4), hd=(24, 92, 8), rh=S(0.31, -0.25, -0.18), wd=(74, 2), edge=(1.0, 0.0, 0.1), ro=1.3, er=30, lh=S(0.20, 0.28, -0.18), ld=(-74, 2), le=(1.0, 0.0, 0.1), lo=1.2, el=30)
    c.key(t=e + 52, **rests)
    c.key(t=c.frames, **rests)
    # Feet.
    c.key(t=0, fl=G["fl"], fr=SIGN["fr"][:3] + (0, 0))
    c.key(t=HALTS, fl=stop["fl"], fr=stop["fr"])
    c.key(t=there + 22, fl=stop["fl"], fr=stop["fr"])
    c.step("r", there + 26, there + 36, (-0.36, -0.12, -8), lift=0.04)
    c.key(t=there + 38, fr=(-0.36, -0.12, -8, 20, 0.0), fl=stop["fl"])
    c.key(t=there + 44, fr=(-0.36, -0.12, -8, 58, 0.0), fl=stop["fl"][:3] + (40, 0.0))
    c.key(t=there + 50, fl=(-0.28, 0.12, 8, 58, 0.03))
    c.key(t=there + 55, fl=(-0.36, 0.12, 8, 58, 0.0), fr=(-0.36, -0.12, -8, 58, 0.0))
    for t, pitch, up in ((there + 60, 96, 0.03), (there + 68, 158, 0.075), (c.frames, 158, 0.075)):
        c.key(t=t, fl=(-0.32, 0.085, -4, pitch, up), fr=(-0.32, -0.085, 4, pitch, up))
    return c
