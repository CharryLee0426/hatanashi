"""Genkei with one hand on the sword, parts two to four. He fights as he writes: the left hand keeps the sleeve, here the mouth of the empty sheath, the arm goes out as far as it is
long, and every cut is one stroke that ends where it was meant to end. The four of his string are the four strokes that every character is made of:
  genkei_cut_1     the upright: the arm straight up over his shoulder, the blade over that; down before him
  genkei_cut_2     the rising one: from behind the left hip, up through the middle
  genkei_cut_3     the level one: arm and blade one line out to his right, as wide as the wall behind him; across
  genkei_cut_4     the last one, that presses down: on his toes, the blade down his back; it ends on the floor, and he with it, and there he can be had
  genkei_answer    three times the same: the blade is pushed aside over his left shoulder, and what comes back strikes you out like a line on a page

What he orders is said by the whole man, and each time by something else, for it has to be read across the hall before the matches glow:
  genkei_volley    he stands as tall as he is, the left arm out level like the arm of a scale, the sword plumb beside him: a wide shape, open
  genkei_rush      one long step, the sword over his forehead straight at you: a narrow shape, all of it pointing
  genkei_guard     down between his knees, the sword gone behind his hip, the left forearm across before his face: a closed shape, no iron to be seen
"""
import math

from mathutils import Vector

from anim_bake import GROUND, Shown
from anim_keys import Clip, Curve, sphere as S
from anim_moves import free, move, upper
from anim_moves_talk import PUSHED, SWORD, led, sheath, thread
from anim_pose import WORN, belted, on_sheath, shifted, shoulders
from anim_rig import Weapon, direction
from anim_style_genkeisword import SWORD_READY as READY
from anim_style_genkeispear import GENKEI_SPEAR as SPEAR, SPEAR_READY, genkei_spear
from anim_style_katana import KATANA

TIP = ("main", KATANA.tip, 0.0)


# --- The string --------------------------------------------------------------------------------------------------------------------------------------

# Where each stroke ends is where the next one begins.
LOW_LEFT = dict(READY, pel=(0.56, 0.02, -0.170), pelr=(34, 4, 0), ch=(52, 8, -2), hd=(0, 4, 0), fr=(0.92, -0.09, 0, 0, 0), fl=(0.14, 0.11, 40, 0, 0), rh=S(0.34, 0.12, -0.36), wd=(76, -28), edge=(-0.3, 0.75, -0.6), er=4)
HIGH_RIGHT = dict(READY, pel=(0.62, -0.01, -0.105), pelr=(4, 0, 0), ch=(-6, -4, 2), hd=(0, 4, 0), fr=(1.00, -0.10, 0, 0, 0), fl=(0.22, 0.11, 40, 0, 0), rh=S(0.20, -0.52, 0.22), wd=(-60, 34), edge=(-0.6, -0.5, 0.6), er=8)
LEVEL_LEFT = dict(READY, pel=(0.64, 0.02, -0.160), pelr=(34, 3, 0), ch=(54, 5, -2), hd=(0, 4, 0), fr=(1.04, -0.09, 0, 0, 0), fl=(0.26, 0.11, 40, 0, 0), rh=S(0.24, 0.26, -0.06), wd=(112, 4), edge=(-0.9, 0.3, 0.0), er=16)


@move("genkei_cut_1", "genkeisword", strikes=TIP)
def cut_1(c, L):
    """The upright. The arm goes up until it is straight, and stays there as long as it takes to breathe in."""
    c.keen = True
    r = READY
    c.key(w=0, pose=r)
    high = dict(pel=(0.02, 0, -0.030), pelr=(2, -2, 0), ch=(-10, -6, 0), hd=(0, 5, 0), rh=S(0.03, -0.21, 0.52), wd=(-20, 96), edge=(0.98, 0.0, 0.15), er=8)
    c.key(w=0.24, pel=(0.0, 0, -0.045), pelr=(12, 0, 0), ch=(8, -2, 0), rh=S(0.36, -0.24, 0.24), wd=(0, 66), edge=(0.9, 0, -0.4), er=12)
    c.key(w=0.50, **high)
    c.key(w=0.78, **dict(high, pel=(0.04, 0, -0.022), ch=(-13, -8, 0), wd=(-26, 104)))
    c.key(a=0.0, pel=(0.46, 0, -0.105), pelr=(14, 4, 0), ch=(14, 7, 0), hd=(0, 5, 0), rh=S(0.46, -0.16, 0.24), wd=(-4, 56), edge=(0.85, 0.10, -0.55), er=6)
    c.key(a=0.5, pel=(0.70, 0, -0.160), pelr=(22, 7, 0), ch=(30, 13, -1), rh=S(0.61, -0.03, -0.04), wd=(4, 4), edge=(0.05, 0.25, -0.97), er=2)
    c.key(a=1.0, pel=(0.68, 0.01, -0.180), pelr=(28, 7, 0), ch=(42, 13, -2), rh=S(0.50, 0.08, -0.29), wd=(30, -28), edge=(-0.45, 0.35, -0.82))
    c.key(r=1.0, pose=LOW_LEFT)
    c.step("r", dict(w=0.70), dict(a=0.20), LOW_LEFT["fr"][:3], lift=0.05, out=16)
    c.key(w=0.90, fl=r["fl"])
    c.step("l", dict(w=0.92), dict(r=0.40), LOW_LEFT["fl"][:3], lift=0.034, out=26, land=14)


@move("genkei_cut_2", "genkeisword", strikes=TIP)
def cut_2(c, L):
    """The rising one. The hand turns over at the left hip, where the sheath is, as if he were drawing a second time."""
    c.keen = True
    c.key(w=0, pose=LOW_LEFT)
    low = dict(pel=(0.42, 0.03, -0.205), pelr=(44, 4, 0), ch=(72, 9, -3), hd=(2, 5, 0), rh=S(0.10, 0.25, -0.30), wd=(152, -16), edge=(0.15, -0.55, -0.80), er=18)
    c.key(w=0.52, **low)
    c.key(w=0.74, **dict(low, pel=(0.41, 0.03, -0.212), ch=(76, 9, -3), wd=(157, -15)))
    c.key(a=0.0, pel=(0.62, 0.01, -0.170), pelr=(26, 5, 0), ch=(38, 8, -1), hd=(0, 5, 0), rh=S(0.46, 0.15, -0.20), wd=(48, -16), edge=(0.66, -0.66, 0.36), er=10)
    c.key(a=0.5, pel=(0.76, 0, -0.140), pelr=(14, 4, 0), ch=(16, 5, 0), rh=S(0.61, -0.15, 0.02), wd=(2, 0), edge=(0.0, -0.72, 0.69), er=6)
    c.key(a=1.0, pel=(0.72, 0, -0.115), pelr=(8, 1, 0), ch=(2, -1, 1), rh=S(0.40, -0.44, 0.19), wd=(-33, 22), edge=(-0.6, -0.55, 0.6))
    c.key(r=1.0, pose=HIGH_RIGHT)
    c.step("r", dict(w=0.62), dict(a=0.20), HIGH_RIGHT["fr"][:3], lift=0.035, out=12)
    c.step("l", dict(a=0.2), dict(r=0.90), HIGH_RIGHT["fl"][:3], lift=0.034, out=30, land=16)


@move("genkei_cut_3", "genkeisword", strikes=TIP)
def cut_3(c, L):
    """The level one. Arm and blade are one line out to the right, a metre and a half of it; then it goes across at the height of a throat."""
    c.keen = True
    c.key(w=0, pose=HIGH_RIGHT)
    wide = dict(pel=(0.52, -0.02, -0.120), pelr=(-14, 0, 0), ch=(-34, 0, 2), hd=(0, 4, 0), rh=S(-0.02, -0.66, 0.02), wd=(-106, 2), edge=(0.95, -0.25, 0.0), er=4)
    c.key(w=0.48, **wide)
    c.key(w=0.72, **dict(wide, pel=(0.51, -0.02, -0.126), ch=(-38, 0, 2), rh=S(-0.07, -0.65, 0.02), wd=(-111, 2)))
    c.key(a=0.0, pel=(0.64, 0, -0.135), pelr=(8, 3, 0), ch=(4, 4, 0), hd=(0, 4, 0), rh=S(0.50, -0.38, 0.0), wd=(-42, 0), edge=(0.7, 0.7, 0.0), er=6)
    c.key(a=0.5, pel=(0.74, 0, -0.150), pelr=(20, 4, 0), ch=(28, 6, 0), rh=S(0.63, -0.06, -0.02), wd=(2, 0), edge=(0.0, 1.0, 0.0), er=4)
    c.key(a=1.0, pel=(0.73, 0.01, -0.158), pelr=(28, 4, 0), ch=(44, 6, -1), rh=S(0.50, 0.20, -0.04), wd=(56, 2), edge=(-0.8, 0.55, 0.0), er=8)
    c.key(r=1.0, pose=LEVEL_LEFT)
    c.step("r", dict(w=0.60), dict(a=0.20), LEVEL_LEFT["fr"][:3], lift=0.035, out=12)
    c.step("l", dict(a=0.2), dict(r=0.90), LEVEL_LEFT["fl"][:3], lift=0.034, out=30, land=16)


@move("genkei_cut_4", "genkeisword", strikes=TIP, home=dict(r=0.50))
def cut_4(c, L):
    """The last one, that presses down. Up on his toes with the blade down his back, and then all of him goes into it, and he stays down over it. When he gets up again he shakes
    the blade once to the right, as one shakes a brush, and stands where he stood before."""
    c.keen = True
    r = READY
    c.key(w=0, pose=LEVEL_LEFT)
    c.key(w=0.26, pel=(0.58, 0.01, -0.105), pelr=(20, 0, 0), ch=(26, -4, 0), hd=(0, 5, 0), rh=S(0.26, 0.04, 0.30), wd=(100, 70), edge=(0.2, 0.7, 0.6), er=22)
    top = dict(pel=(0.56, 0, -0.030), pelr=(6, -4, 0), ch=(0, -12, 0), hd=(0, 8, 0), rh=S(-0.02, -0.16, 0.54), wd=(4, 148), edge=(0.5, 0.0, 0.85), er=10)
    c.key(w=0.52, **top)
    c.key(w=0.78, **dict(top, pel=(0.58, 0, -0.024), ch=(0, -14, 0), wd=(4, 153)))
    c.key(a=0.0, pel=(0.66, 0, -0.140), pelr=(10, 8, 0), ch=(12, 14, 0), hd=(0, 6, 0), rh=S(0.46, -0.10, 0.26), wd=(0, 70), edge=(0.95, 0, -0.3), er=6)
    c.key(a=0.5, pel=(0.68, 0, -0.230), pelr=(14, 14, 0), ch=(20, 27, 0), hd=(0, 10, 0), rh=S(0.60, -0.03, -0.06), wd=(2, 5), edge=(0.05, 0, -1), er=2)
    c.key(a=1.0, pel=(0.66, 0, -0.310), pelr=(16, 17, 0), ch=(22, 38, 0), hd=(0, 14, 0), rh=S(0.50, 0.0, -0.36), wd=(4, -28), edge=(-0.45, 0, -0.89))
    down = dict(pel=(0.64, 0, -0.335), pelr=(17, 17, 0), ch=(24, 42, 0), hd=(0, 20, 0), rh=S(0.42, 0.0, -0.42), wd=(5, -26), edge=(-0.42, 0, -0.9), er=0)
    c.key(r=0.06, **down)
    c.key(r=0.20, **dict(down, hd=(0, 12, 0)))
    c.key(r=0.36, **dict(down, pel=(0.63, 0, -0.322), ch=(24, 39, 0), hd=(0, 8, 0)))
    c.key(r=0.54, pel=(0.30, 0, -0.140), pelr=(14, 5, 0), ch=(14, 10, 0), hd=(0, 4, 0), rh=S(0.30, -0.22, -0.38), wd=(-4, -24), edge=(0.0, -0.4, -0.9), er=4)
    c.key(r=0.66, pel=(0.12, 0, -0.075), pelr=(12, 1, 0), ch=(4, 2, 0), hd=(-6, 4, 0), rh=S(0.20, -0.44, -0.30), wd=(-48, -26), edge=(-0.4, -0.7, -0.6), er=6)
    c.key(r=0.72, rh=S(0.21, -0.46, -0.30), wd=(-52, -30))
    c.key(r=0.86, **upper(shifted(r, pel=(0.02, 0, -0.004), ch=(-4, 1, 0), wd=(0, -8))))
    c.key(r=1.0, pose=r)
    f = LEVEL_LEFT["fr"]
    c.key(w=0.26, fr=f, fl=LEVEL_LEFT["fl"])
    c.key(w=0.52, fr=f[:3] + (22, 0.0), fl=LEVEL_LEFT["fl"][:3] + (26, 0.0))
    c.step("r", dict(w=0.70), dict(a=0.30), (1.12, -0.09, 0), lift=0.06, out=26)
    c.step("l", dict(w=0.98), dict(r=0.03), (0.28, 0.12, 40), lift=0.030, out=34, land=26)
    c.key(r=0.05, fl=(0.28, 0.12, 40, 28, 0))
    c.key(r=0.38, fl=(0.28, 0.12, 40, 28, 0), fr=(1.12, -0.09, 0, 0, 0))
    c.step("r", dict(r=0.40), dict(r=0.55), (0.52, -0.09, 0), lift=0.03, out=-8, land=10)
    c.step("l", dict(r=0.55), dict(r=0.70), r["fl"][:3], lift=0.03, out=-8, land=10)
    c.step("r", dict(r=0.70), dict(r=0.86), r["fr"][:3], lift=0.025, out=-6, land=8)


# --- He has read you ---------------------------------------------------------------------------------------------------------------------------------

READS = dict(READY, pel=(0.05, 0.0, -0.062), pelr=(34, 1, 0), ch=(50, 0, 0), hd=(0, 1, 0), fr=(0.22, -0.08, 0, 0, 0), rh=S(0.62, -0.06, 0.02), wd=(-1, 0), edge=(0.0, 0.45, -0.9), er=4)


@free
def genkei_reads():
    """Twice the same: the arm goes out until it is straight, and the point stands level at your eyes. The third time he will know. It stays there as long as he waits, and moves no more
    than his breath moves it."""
    c = Clip("genkei_reads", "genkeisword", frames=94, loop_from=22)
    r = READY
    c.key(t=0, pose=r)
    c.key(t=6, rh=S(0.54, -0.10, -0.12), wd=(2, 14), pel=(0.03, 0, -0.06), pelr=(28, 1, 0), ch=(38, 0, 0))
    c.key(t=11, **upper(READS))
    for i in range(7):
        a = 2 * math.pi * i / 6
        c.key(t=22 + 12 * i, **upper(shifted(READS, pel=(0, 0, 0.004 * math.sin(a)), ch=(0.3 * math.sin(a), -0.8 * math.sin(a - 0.7), 0))))
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("r", 1, 10, READS["fr"][:3], lift=0.02, out=6, land=-4)
    c.key(t=94, fr=READS["fr"], fl=READS["fl"])
    return c


STRUCK_OUT = dict(READY, pel=(0.70, -0.01, -0.130), pelr=(-6, 2, 0), ch=(-26, 2, 1), hd=(0, 4, 0), fr=(1.04, -0.10, -2, 0, 0), fl=(0.20, 0.11, 42, 0, 0), rh=S(0.24, -0.61, -0.02), wd=(-62, -2), edge=(-0.88, -0.47, 0.0), er=2)


@move("genkei_answer", "genkeisword", strikes=TIP, home=dict(r=0.42))
def answer(c, L):
    """The blow that he knew is taken along and out over his left shoulder, and comes back as one level stroke from left to right, the arm as long as it gets. He leaves it there
    for a moment: a name with a line through it."""
    c.keen = True
    r = READY
    c.key(w=0, pose=dict(READS, rh=S(0.46, -0.12, 0.06), wd=(38, 38), edge=(0.75, -0.5, -0.3), er=12))
    c.key(w=0.30, pel=(0.02, 0.01, -0.070), pelr=(34, 0, 0), ch=(56, -1, -2), hd=(2, 3, 0), rh=S(0.34, 0.16, 0.14), wd=(104, 40), edge=(0.55, -0.55, 0.55), er=26)
    c.key(w=0.62, pel=(0.04, 0.02, -0.085), pelr=(40, 1, 0), ch=(74, 1, -3), hd=(4, 3, 0), rh=S(0.12, 0.31, 0.08), wd=(166, 14), edge=(0.2, -0.95, 0.2), er=34)
    c.key(w=0.80, pel=(0.18, 0.02, -0.095), ch=(74, 2, -3), rh=S(0.13, 0.31, 0.07), wd=(168, 12))
    c.key(a=0.0, pel=(0.50, 0.0, -0.120), pelr=(22, 3, 0), ch=(38, 5, 0), hd=(0, 4, 0), rh=S(0.52, 0.18, 0.02), wd=(54, 3), edge=(0.80, -0.60, 0.0), er=14)
    c.key(a=0.5, pel=(0.74, 0, -0.130), pelr=(10, 3, 0), ch=(12, 5, 0), rh=S(0.61, -0.18, 0.0), wd=(2, 0), edge=(0.0, -1.0, 0.0), er=6)
    c.key(a=1.0, pel=(0.73, 0, -0.132), pelr=(2, 3, 0), ch=(-10, 4, 1), rh=S(0.42, -0.50, 0.0), wd=(-38, 0), edge=(-0.6, -0.8, 0.0), er=4)
    c.key(r=0.16, **upper(STRUCK_OUT))
    c.key(r=0.40, **upper(shifted(STRUCK_OUT, pel=(-0.01, 0, 0.003))))
    c.key(r=0.66, pel=(0.20, 0, -0.085), pelr=(10, 1, 0), ch=(4, 1, 0), rh=S(0.36, -0.36, -0.18), wd=(-34, 6), edge=(0.0, -0.3, -0.95), er=6)
    c.key(r=1.0, pose=r)
    c.key(w=0, fr=READS["fr"], fl=READS["fl"])
    c.step("r", dict(w=0.52), dict(a=0.10), STRUCK_OUT["fr"][:3], lift=0.045, out=16)
    c.step("l", dict(w=0.80), dict(a=0.60), STRUCK_OUT["fl"][:3], lift=0.034, out=30, land=16)
    c.key(r=0.40, fr=STRUCK_OUT["fr"], fl=STRUCK_OUT["fl"])
    c.step("r", dict(r=0.42), dict(r=0.62), (0.34, -0.09, -2), lift=0.03, out=-8, land=10)
    c.step("l", dict(r=0.60), dict(r=0.80), r["fl"][:3], lift=0.03, out=-8, land=10)
    c.step("r", dict(r=0.80), dict(r=0.97), r["fr"][:3], lift=0.025, out=-4, land=6)


# --- Three orders ------------------------------------------------------------------------------------------------------------------------------------

SAID = 16                                    # the frame from which the order can be read across the hall
OUTSTRETCHED = dict(READY, pel=(0.0, 0.0, -0.015), pelr=(4, 0, 0), ch=(6, -5, 0), hd=(0, 4, 0), fr=(0.10, -0.11, -10, 0, 0), fl=(-0.10, 0.11, 26, 0, 0),
                    rh=S(0.12, -0.31, -0.46), wd=(-20, -62), edge=(0.85, -0.2, -0.45), er=4, bl=0.0, lh=S(0.02, 0.745, 0.02), ld=(92, 2), el=0, lo=2.0)
POINTS = dict(READY, pel=(0.26, 0.0, -0.250), pelr=(34, 7, 0), ch=(46, 11, 0), hd=(0, 4, 0), fr=(0.66, -0.08, 0, 0, 0), fl=(-0.34, 0.11, 46, 0, 0), rh=S(0.56, -0.05, 0.21), wd=(0, -5), edge=(0.0, 0.2, -1.0), er=8)
CLOSED = dict(READY, pel=(-0.05, 0.0, -0.330), pelr=(-22, 5, 0), ch=(-30, 7, 0), hd=(0, 4, 0), fr=(-0.14, -0.27, -48, 0, 0), fl=(0.20, 0.23, 22, 0, 0),
              rh=S(-0.12, -0.38, -0.40), wd=(-152, -8), edge=(0.0, 0.0, -1.0), er=14, bl=0.0, lh=S(0.36, -0.10, 0.03), ld=(-84, 4), el=52, lo=0.6)


def order(c, pose, falls, by, feet, last=0.80):
    """The pose of the order is there on frame `by` and stays until he lets it go; `falls` is where it goes on the tick on which his men do."""
    c.key(t=0, pose=READY)
    c.key(t=by, **upper(pose))
    n = 4
    for i in range(n + 1):
        lift = 0.5 - 0.5 * math.cos(2 * math.pi * i / 2)
        c.key(t=by + 4 + (c.startup - 10 - by) * i / n, **upper(shifted(pose, pel=(0, 0, 0.005 * lift), ch=(0, -1.0 * lift, 0))))
    c.key(a=0.0, **falls)
    c.key(r=last, bl=1.0)
    c.key(r=1.0, pose=READY)
    c.key(t=0, fl=READY["fl"], fr=READY["fr"])
    for foot, first, then in feet:
        c.step(foot, first, then, pose["f" + foot][:3], lift=0.03)
    c.key(a=1.0, fr=pose["fr"], fl=pose["fl"])


@move("genkei_volley", "genkeisword", lead=0.0)
def volley(c, L):
    """He rises, and the left arm goes out as level as a beam. The hand is flat. When it falls the shots fall with it."""
    order(c, OUTSTRETCHED, dict(ch=(0, 3, 0), lh=S(0.30, 0.40, -0.34), ld=(40, -40), el=0, lo=1.2, pel=(0.0, 0, -0.045)), SAID, (("l", 4, 12), ("r", 7, 15)))
    c.key(t=2, bl=1.0, lo=0.3)
    c.key(t=7, bl=0.0, lh=S(0.24, 0.46, -0.24), ld=(60, -10), el=-6, lo=1.2)
    c.key(a=1.0, lh=S(0.30, 0.38, -0.36), ld=(40, -44), lo=0.9, bl=0.0)
    c.key(r=0.35, lh=S(0.22, 0.34, -0.38), ld=(30, -30), lo=0.6, bl=0.0)
    c.key(r=0.42, fr=OUTSTRETCHED["fr"], fl=OUTSTRETCHED["fl"])
    c.step("r", dict(r=0.45), dict(r=0.70), READY["fr"][:3], lift=0.025)
    c.step("l", dict(r=0.70), dict(r=0.94), READY["fl"][:3], lift=0.025)


@move("genkei_rush", "genkeisword", lead=0.0)
def rush(c, L):
    """One step, and all of him is a line that ends in you. His men stamp twice. When the arm comes down on you they run."""
    order(c, POINTS, dict(pel=(0.34, 0, -0.275), pelr=(38, 9, 0), ch=(52, 17, 0), hd=(0, 6, 0), rh=S(0.60, -0.02, -0.04), wd=(0, -3)), SAID, (("r", 2, 12), ("l", 6, 15)), last=1.0)
    c.key(t=7, rh=S(0.36, -0.18, 0.20), wd=(4, 44), edge=(0.6, 0, -0.8), pel=(0.08, 0, -0.12))
    c.key(r=0.20, pel=(0.33, 0, -0.270), ch=(50, 15, 0), rh=S(0.58, -0.03, -0.10), wd=(0, 0))
    c.key(r=0.42, fr=POINTS["fr"], fl=POINTS["fl"])
    c.step("r", dict(r=0.44), dict(r=0.66), READY["fr"][:3], lift=0.03, out=-8, land=10)
    c.step("l", dict(r=0.66), dict(r=0.92), READY["fl"][:3], lift=0.03, out=20)


@move("genkei_guard", "genkeisword", lead=0.0)
def guard(c, L):
    """Everything closes: the knees, the sword behind the hip, the forearm before the face. When he sinks the last hand's breadth, two shields stand on the floor."""
    order(c, CLOSED, dict(pel=(-0.05, 0, -0.385), pelr=(-22, 8, 0), ch=(-30, 14, 0), hd=(0, 8, 0), lh=S(0.36, -0.10, -0.06), ld=(-84, 4), el=52, lo=0.0, bl=0.0), SAID, (("l", 2, 10), ("r", 6, 15)))
    c.key(t=2, bl=1.0, lo=0.3)
    c.key(t=7, bl=0.0, lh=S(0.32, 0.26, -0.20), ld=(-40, 10), el=24, lo=0.6, rh=S(0.24, -0.40, -0.36), wd=(-60, -14), edge=(0.2, -0.2, -0.95))
    c.key(r=0.25, lh=S(0.34, -0.06, -0.10), ld=(-80, 4), el=44, lo=0.2, bl=0.0)
    c.key(r=0.50, rh=S(0.26, -0.38, -0.36), wd=(-56, -10), lh=S(0.28, 0.24, -0.32), ld=(-30, 0), el=10, bl=0.0, pel=(-0.02, 0, -0.20), ch=(-4, 4, 0))
    c.key(r=0.34, fr=CLOSED["fr"], fl=CLOSED["fl"])
    c.step("r", dict(r=0.36), dict(r=0.62), READY["fr"][:3], lift=0.03)
    c.step("l", dict(r=0.62), dict(r=0.90), READY["fl"][:3], lift=0.03)


# --- Names -------------------------------------------------------------------------------------------------------------------------------------------

@free
def genkei_name():
    """He calls those who lie there. The sword goes down, the left hand comes off the sheath and opens, palm up, towards them: not an order. One gives a hand like that to somebody
    who has slept too long."""
    c = Clip("genkei_name", "genkeisword", frames=40)
    r = READY
    calls = dict(r, pel=(0.02, 0.0, -0.050), pelr=(14, 3, 0), ch=(12, 7, 0), hd=(10, 14, 2), rh=S(0.14, -0.33, -0.44), wd=(-22, -46), edge=(0.5, -0.2, -0.85), er=2, bl=0.0, lh=S(0.46, 0.30, -0.24), ld=(14, 6), le=None, el=-24, lo=1.8)
    c.key(t=0, pose=r)
    c.key(t=2, bl=1.0, lo=0.3)
    c.key(t=7, bl=0.0, lh=S(0.26, 0.28, -0.34), ld=(10, -10), el=-10, lo=1.0)
    c.key(t=13, **upper(calls))
    c.key(t=22, **upper(shifted(calls, pel=(0, 0, -0.004), ch=(0, 1.5, 0), hd=(2, 2, 0))))
    c.key(t=29, **upper(shifted(calls, ch=(0, -3, 0), hd=(-6, -10, -2))))
    c.key(t=35, lh=S(0.24, 0.26, -0.36), ld=(-10, 0), bl=0.0, el=0, lo=0.7)
    c.key(t=40, pose=r)
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.key(t=40, fl=r["fl"], fr=r["fr"])
    return c


# --- Nothing before him ------------------------------------------------------------------------------------------------------------------------------

FALLEN, ROSE = 22, 76                          # between them it goes round; what comes after is how he takes the sword up again


@free
def genkei_hangs():
    """The banner is down, or an order has been answered by a better one. The arm with the sword goes away to the side and drops, the left hand leaves the sheath, the head is down.
    It goes round between FALLEN and ROSE for as long as the rules keep him there."""
    c = Clip("genkei_hangs", "genkeisword", frames=94, loop_from=FALLEN, loop_to=ROSE)
    r = READY
    hangs = dict(r, pel=(-0.04, -0.01, -0.150), pelr=(0, 10, 2), ch=(-10, 26, 5), hd=(-4, 30, 6), fr=(0.16, -0.13, -14, 0, 0), fl=(-0.28, 0.14, 40, 0, 0), rh=S(0.14, -0.42, -0.42), wd=(-32, -38), edge=(0.5, -0.4, -0.75), er=4,
                 bl=0.0, lh=S(0.22, 0.32, -0.42), ld=(0, -20), el=10, lo=0.6)
    c.key(t=0, pose=dict(shifted(r, pel=(-0.06, 0, -0.02), ch=(-22, -18, 6), hd=(6, -16, 8)), rh=S(0.24, -0.46, 0.06), wd=(-48, 40), bl=0.5, lh=S(0.30, 0.34, -0.10), ld=(20, 20)))
    c.key(t=5, pel=(-0.12, 0, -0.09), pelr=(8, -4, 3), ch=(-24, -14, 8), hd=(4, 4, 8), rh=S(0.10, -0.54, -0.08), wd=(-74, 12), edge=(0.2, -0.5, -0.8), bl=0.0, lh=S(0.30, 0.40, -0.10), ld=(24, 16), lo=0.8)
    c.key(t=14, **upper(shifted(hangs, pel=(0, 0, -0.02), ch=(0, 7, 0), hd=(0, 6, 0))))
    for i, t in enumerate(range(FALLEN, ROSE + 1, 9)):
        lift = 1.0 if i % 2 else 0.0
        c.key(t=t, **upper(shifted(hangs, pel=(0, 0, 0.010 * lift), ch=(0, -5.0 * lift, 0), hd=(0, -3.0 * lift, 0))))
    c.key(t=84, pel=(-0.01, 0, -0.095), pelr=(12, 4, 0), ch=(10, 8, 1), hd=(0, 4, 0), rh=S(0.34, -0.30, -0.36), wd=(-10, -8), edge=(0.3, 0, -0.95), bl=0.3, lo=0.4)
    c.key(t=89, bl=1.0)
    c.key(t=94, pose=r)
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("l", 1, 7, hangs["fl"][:3], lift=0.03, out=8)
    c.step("r", 7, 14, hangs["fr"][:3], lift=0.03, out=8)
    c.key(t=ROSE, fl=hangs["fl"], fr=hangs["fr"])
    c.step("l", ROSE + 1, ROSE + 8, r["fl"][:3], lift=0.025)
    c.step("r", ROSE + 9, ROSE + 16, r["fr"][:3], lift=0.02)
    return c


# --- He lays the spear down ----------------------------------------------------------------------------------------------------------------------------

LAID, GRASPS, OUT_AT = 17, 25, 33              # frames: the spear is on the floor, his hand is on the handle, the point is out of the sheath
SHAFT = 0.045                                  # metres over the floor on which it comes to lie
BOWS = dict(READY, pel=(-0.12, 0.0, -0.530), pelr=(-8, 26, 0), ch=(-14, 63, 0), hd=(0, 24, 0), fr=(0.24, -0.12, -6, 0, 0), fl=(-0.36, 0.12, 34, 50, 0), rh=S(0.235, -0.29, -0.455), wd=(4, 0), er=0)


@free
def genkei_draw():
    """He does not throw it away. He bows and lays it on the floor beside him, as one lays down a thing that belongs to somebody; and out of that bow the sword comes, while he
    straightens up. All that time he looks at you."""
    laid = lambda lift, first, last: Shown(genkei_spear(0.0), None, GROUND, first, last, worn=(tuple(direction(4.0, 0.0)), (0.0, 0.0, -1.0), (FLOOR[0], FLOOR[1], SHAFT + lift)))
    place = shoulders(BOWS) + direction(*BOWS["rh"][:2]) * BOWS["rh"][2]
    ahead = direction(4.0, 0.0) * 0.70                           # from the hand on the rear cord to the pivot of the mesh
    FLOOR = (place.x + ahead.x, place.y + ahead.y)
    c = Clip("genkei_draw", "genkeisword", frames=44, main=SPEAR, thing=SWORD,
             shows=[Shown(SPEAR, "main", "hand_r", 0, LAID, read=0), laid(max(place.z - SHAFT, 0.0) * 0.66, LAID + 1, LAID + 1), laid(max(place.z - SHAFT, 0.0) * 0.33, LAID + 2, LAID + 2), laid(0.0, LAID + 3, None),
                    Shown(SWORD, None, "pelvis", 0, GRASPS - 1, worn=WORN), Shown(SWORD, "thing", "hand_r", GRASPS, None, read=40)] + sheath((0, 0.0), (GRASPS, 0.0), (GRASPS + 5, PUSHED), (OUT_AT, PUSHED), (OUT_AT + 7, 0.0)))
    s, r = SPEAR_READY, READY
    c.key(t=0, pose=dict(s, lg=0.0))
    c.key(t=5, pel=(0.0, 0, -0.10), pelr=(-10, 8, 0), ch=(-14, 14, 0), hd=(0, 6, 0), rh=S(0.10, -0.29, -0.28), wd=(6, 3), er=8)
    c.key(t=LAID - 2, **upper(BOWS))
    c.key(t=LAID, **upper(shifted(BOWS, pel=(0, 0, -0.012))))
    c.key(t=LAID + 1, **upper(shifted(BOWS, pel=(0, 0, -0.012))))
    c.key(t=GRASPS, pel=(-0.05, 0, -0.250), pelr=(8, 14, 0), ch=(24, 26, 0), hd=(0, 8, 0))
    c.key(t=OUT_AT - 1, pel=(0.02, 0, -0.130), pelr=(-4, 5, 0), ch=(-10, 6, 0), hd=(0, 4, 0))
    c.key(t=OUT_AT, pel=(0.02, 0, -0.115), pelr=(-6, 4, 0), ch=(-14, 4, 0), hd=(0, 4, 0))
    c.key(t=44, pel=r["pel"], pelr=r["pelr"], ch=r["ch"], hd=r["hd"])
    c.key(t=0, fl=s["fl"], fr=s["fr"])
    c.step("l", 1, 8, (-0.36, 0.12, 34), lift=0.035, out=-8, land=40)
    c.step("r", 7, 14, BOWS["fr"][:3], lift=0.035)
    c.key(t=LAID + 2, fl=BOWS["fl"], fr=BOWS["fr"])
    c.key(t=OUT_AT, fl=(-0.36, 0.12, 34, 20, 0), fr=BOWS["fr"])
    c.step("l", OUT_AT, 40, r["fl"][:3], lift=0.02, out=14)
    c.step("r", 37, 43, r["fr"][:3], lift=0.012)
    # the left hand: from the front cord to the mouth of the sheath, and it stays there
    pushed = Curve([(GRASPS, 0.0), (GRASPS + 5, PUSHED), (OUT_AT, PUSHED), (OUT_AT + 7, 0.0)])
    for t in range(14, 45):
        held = on_sheath(c.at(t), pushed(t))
        c.key(t=t, lh=held["lh"], ld=held["ld"], lo=0.30, el=6.0)
    for t, at in ((0, s["at"]), (1, s["at"]), (2, s["at"]), (3, s["at"]), (4, s["at"]), (5, s["at"] - 0.02)):       # (with a sword to be led, "lg" would be about that)
        p = c.at(t)
        on = direction(*p["rh"][:2]) * p["rh"][2] + direction(*p["wd"]) * at
        c.key(t=t, lh=S(*on), ld=p["wd"], lo=0.0, el=s["el"])
    c.key(t=9, lh=S(0.38, 0.16, -0.26), ld=(-20, 14), lo=0.7, el=0.0)
    ready = shoulders(r) + direction(*r["rh"][:2]) * r["rh"][2]
    out, roll = Curve([(GRASPS, 0.0), (GRASPS + 1, 0.05), (OUT_AT - 1, 0.68), (OUT_AT, KATANA.tip + 0.012)]), Curve([(GRASPS, 16.0), (OUT_AT, 90.0)])
    c.leads = {t: belted(c.at(t), 0.0, 16.0) for t in range(0, GRASPS)}
    c.leads.update({t: led(c.at(t), out(t), roll(t), pushed(t), 60.0) for t in range(GRASPS, OUT_AT + 1)})
    thread(c, [(0, c.leads[0]), (OUT_AT - 1, c.leads[OUT_AT - 1]), (OUT_AT, c.leads[OUT_AT]), (OUT_AT + 5, (Vector((0.52, -0.26, 1.20)), Vector((0.62, 0.62, 0.36)), Vector((0.75, -0.45, -0.45)))), (44, (ready, direction(*r["wd"]), Vector(r["edge"])))], 0, 44)
    c.key(t=0, rg=0.0, rat=0.0, ow=1.0, at=s["at"])
    c.key(t=LAID + 1, rg=0.0, ro=0.0)
    c.key(t=LAID + 3, rg=0.0, ro=0.6, rh=S(0.24, -0.27, -0.40), wd=(10, 0))
    c.key(t=GRASPS - 2, rh=S(0.20, -0.06, -0.36), wd=(140, -10), ro=0.6, rg=0.0)
    c.key(t=GRASPS, rg=1.0, ro=0.0)
    c.key(t=44, rg=1.0, rh=r["rh"], wd=r["wd"], ro=0.0, lg=0.0, at=r["at"], er=r["er"], bl=0.0)
    return c


# --- The black banner ----------------------------------------------------------------------------------------------------------------------------------

AHEAD, AT_POLE = 0.60, 0.92                    # metres: where the rules have it, and how high his hand is on the pole then
COMES = 11                                     # the frame in which it is seen for the first time, still behind his back
POLE = lambda cloth: Weapon("SM_GenkeiBanner_A", 0.0160, 2.700, 0.050, slide=AT_POLE, tilt=6, round=True, up=cloth)       # it goes into the floor: with its real end, off_floor() would lean it over


def on_pole(pose, height=AT_POLE):
    return dict(lh=S(*(Vector((AHEAD, 0.0, height)) - shoulders(pose))), ld=(0.0, 89.9))


@move("genkei_plant", "genkeisword", even=True, off=POLE(3.0), shows=[Shown(KATANA, "main", "hand_r"), Shown(POLE(3.0), "off", "hand_l", COMES, 40, read=30, grows=(0.22, 14, -0.25))])
def plant(c, L):
    """The left hand goes behind him and comes back with a black thing that grows: up past his shoulder, over his head as high as he reaches, and straight down before
    his feet. Gonzo would ram it, and Higaki throw his weight on it. He sets it down as one sets a seal, and then he presses."""
    r = READY
    side = dict(rh=S(0.08, -0.38, -0.42), wd=(-60, -40), edge=(0.2, -0.3, -0.9), er=6)
    c.key(t=0, pose=r)
    c.key(t=2, bl=1.0, lo=0.3)
    c.key(t=6, bl=0.0, lh=S(-0.10, 0.36, -0.36), ld=(140, 20), el=-6, lo=0.4, pel=(-0.01, 0, -0.06), pelr=(10, 1, 0), ch=(20, 2, 0), hd=(0, 3, 0), **side)
    c.key(t=COMES, lh=S(-0.24, 0.30, -0.26), ld=(236, 58), el=-10, lo=0.0, pelr=(6, 1, 0), ch=(14, 4, 0))
    c.key(t=16, lh=S(-0.10, 0.48, -0.10), ld=(200, 72), el=-14, pel=(-0.01, 0, -0.045), ch=(14, -2, -3))
    c.key(t=22, lh=S(0.10, 0.46, 0.24), ld=(110, 80), el=-10, pel=(0.0, 0, -0.025), pelr=(2, -2, 0), ch=(6, -8, -2), hd=(0, 4, 0))
    c.key(t=28, lh=S(0.37, 0.24, 0.40), ld=(166, 80), el=0, pel=(0.01, 0, -0.018), pelr=(0, -3, 0), ch=(0, -11, 0), hd=(0, 5, 0))
    c.key(t=32, lh=S(0.40, 0.17, 0.42), ld=(174, 84), el=4, pel=(0.02, 0, -0.018), ch=(-2, -11, 0))
    sets = dict(r, pel=(0.14, 0.0, -0.125), pelr=(-8, 9, 0), ch=(-18, 17, 1), hd=(0, 2, 0), fl=(0.28, 0.17, 10, 0, 0), fr=(-0.10, -0.15, -30, 14, 0), bl=0.0, **side)       # the stance has this hand on the sheath
    mid = dict(sets, pel=(0.10, 0, -0.080), pelr=(-6, 4, 0), ch=(-14, 6, 1))
    c.key(t=36, **upper(dict(mid, **on_pole(mid, AT_POLE + 0.30))))
    c.key(t=40, **upper(dict(sets, **on_pole(sets))))
    press = dict(sets, pel=(0.14, 0, -0.165), ch=(-16, 22, 1), hd=(0, -7, 0))
    c.key(t=47, **upper(dict(press, **on_pole(press))))
    c.key(t=52, **upper(dict(press, **on_pole(press))))
    c.key(t=57, pel=(0.05, 0, -0.095), pelr=(4, 3, 0), ch=(4, 5, 0), hd=(0, 2, 0), lh=S(0.40, 0.22, -0.12), ld=(20, 60), lo=0.7, el=0, bl=0.0, rh=S(0.24, -0.34, -0.38), wd=(-30, -20), er=6)
    c.key(t=66, bl=1.0, lo=0.3)
    c.key(t=71, pose=r)
    c.key(t=18, fl=r["fl"], fr=r["fr"])
    c.step("r", 20, 29, sets["fr"][:3], lift=0.02, land=14)
    c.step("l", 29, 38, sets["fl"][:3], lift=0.05, out=20)
    c.key(t=52, fl=sets["fl"], fr=sets["fr"])
    c.step("l", 54, 62, r["fl"][:3], lift=0.03)
    c.step("r", 62, 69, r["fr"][:3], lift=0.025)
    for t in (0, 5, 8, 71):
        c.key(t=t, lg=0.0)
