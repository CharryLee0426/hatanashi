"""The last part. No spear, no banner, nobody left to send: four questions, and he asks each of them by standing in another way before he asks it. Between them the blade is up before
his throat, and whoever strikes at him then strikes at iron. Only a question that has been answered opens him, and then he is open to the floor.

What the four look like from the far end of the hall, all of them held from tick 12 on:
  genkei_five_cut    a tall narrow man, side-on, the blade plumb beside his right ear: turn it aside
  genkei_five_fall   as high as he can be, both arms and the blade over his head and back: it is heavy, be elsewhere
  genkei_five_sweep  as low as he can be, and very wide: the blade lies out behind him an inch over the floor; there is no way round it, only through his iron
  genkei_five_seize  no iron at all: the sword is gone behind his back, and before him there is an open hand

What is behind the blow says whether it has been answered. Has it not, the level blade is before him again before the question is quite over (shuts). Has it been, the same blow ends in
another way (the clips "_open", opens): the iron is thrown out to his right, the arm with it, and there is nothing between you and his breast bone until he asks again.

He is tired, and it does not show in the blade. It shows before and after it: he breathes with his shoulders, his heel comes down late, and each time it takes him longer to lift the
point."""
import math

from mathutils import Vector

from anim_bake import GROUND, Shown
from anim_hub import KNEEL
from anim_keys import Clip, sphere as S
from anim_moves import free, move, upper
from anim_pose import feet_back, shifted, shoulders
from anim_rig import direction
from anim_style_genkeilast import LAST_GUARD as GUARD, LAST_IDLE as IDLE, LAST_READY as READY
from anim_style_katana import KATANA

TIP = ("main", KATANA.tip, 0.0)
ASKED = 12                                    # the frame from which the four of them can be told apart


def asks(c, pose, feet):
    """The question stands there on frame ASKED, and does not move any more until it is asked. Before it the blade lay across before him, with the left palm on its back."""
    c.key(t=0, pose=GUARD)
    c.key(t=1.5, lg=1.0, at=GUARD["at"], lo=GUARD["lo"])
    c.key(t=3.5, lg=0.0, lh=S(0.36, 0.02, -0.12), ld=(-30, 40), lo=0.9)
    if pose["lg"]:
        c.key(t=ASKED - 4, lg=0.0, at=READY["at"], lo=0.5, lh=shoulder_side(pose))
        c.key(t=ASKED - 1, lg=1.0, at=READY["at"], lo=0.0)
    c.key(t=ASKED, **upper(pose))
    c.key(t=ASKED + 7, **upper(shifted(pose, pel=(0, 0, 0.006), ch=(0, -1.2, 0))))
    for foot, start, end in feet:
        c.step(foot, start, end, pose["f" + foot][:3], lift=0.03)


def shoulder_side(pose):
    """Where the left hand is on its way to the handle: a little below the right one and before it."""
    v = direction(*pose["rh"][:2]) * pose["rh"][2]
    return S(max(v.x, 0.10) + 0.06, v.y + 0.12, v.z - 0.06)


def shuts(c, at, home):
    """Nobody has answered: the blade goes up between him and you at once, on the way home."""
    c.key(r=at, lg=0.0, lh=S(0.34, 0.12, -0.10), ld=(-30, 40), lo=1.0, **{k: v for k, v in upper(shifted(GUARD, pel=home, ch=(6, 5, 0))).items() if k not in ("lg", "lh", "ld", "lo", "at")})
    c.key(r=at + 0.13, lg=1.0, at=GUARD["at"], lo=GUARD["lo"])
    c.key(r=1.0, pose=GUARD)


# He has had to let go with the left hand, and the right arm has gone where the sword went.
THROWN = dict(READY, pel=(-0.06, 0.0, -0.120), pelr=(-8, -3, 2), ch=(-34, -9, 7), hd=(12, -6, 7), rh=S(0.10, -0.52, -0.22), wd=(-86, -30), edge=(0.2, -0.3, -0.9), er=10, lg=0.0, lh=S(0.10, 0.46, -0.20), ld=(60, 6), el=14, lo=1.6)


def opens(c, throw, home, back=(0.80, 0.42, 0.10)):
    """Somebody has answered. `throw`: where the blow has flung the blade first; `home`: how far his hips are still ahead then, and `back`: what is left of that at a third, at
    two thirds and near the end, for they cannot be home before his feet are."""
    there = lambda share, low=0.0: (share * home[0], 0, share * home[2] + low)
    c.key(r=0.06, lg=0.0, lo=0.4)
    c.key(r=0.16, **dict(upper(shifted(THROWN, pel=home, ch=(-6, -5, 2), hd=(0, -5, 3))), **throw))
    c.key(r=0.36, **upper(shifted(THROWN, pel=there(back[0]))))
    c.key(r=0.62, **upper(shifted(THROWN, pel=there(back[1], -0.012), ch=(2, 8, -2), hd=(-2, 8, -2))))
    c.key(r=0.84, **dict(upper(shifted(THROWN, pel=there(back[2], 0.004), ch=(14, 7, -3), hd=(-6, 5, -3))), rh=S(0.26, -0.42, -0.24), wd=(-30, -14), lh=S(0.26, 0.32, -0.20), ld=(0, 20)))
    c.key(r=1.0, pose=dict(shifted(READY, ch=(0, -4, 0)), lg=0.0, lh=S(0.34, 0.12, -0.22), ld=(-20, 30), lo=0.8))


# --- Turn it aside ----------------------------------------------------------------------------------------------------------------------------------------

BESIDE = dict(READY, pel=(-0.03, 0.0, -0.060), pelr=(-34, 0, 0), ch=(-52, 0, 0), hd=(0, 3, 0), fl=(0.18, 0.10, 6, 0, 0), fr=(-0.20, -0.13, -56, 0, 0), rh=S(0.10, -0.31, 0.02), wd=(10, 86), edge=(1.0, 0.0, 0.0), er=30, el=16)


def cuts(c):
    c.keen = True
    asks(c, BESIDE, (("l", 0, 8), ("r", 3, 11)))
    c.key(w=0.70, **upper(shifted(BESIDE, pel=(-0.03, 0, -0.012), ch=(-4, 0, 0))))
    c.key(w=0.84, **upper(shifted(BESIDE, pel=(-0.02, 0, -0.018), ch=(-5, -1, 0))))
    c.key(a=0.0, pel=(0.44, 0, -0.135), pelr=(-4, 6, 0), ch=(-8, 10, 0), hd=(0, 5, 0), rh=S(0.44, -0.12, 0.20), wd=(-6, 62), edge=(0.9, 0.2, -0.4), er=14, el=8)
    c.key(a=0.5, pel=(0.80, 0, -0.200), pelr=(8, 10, 0), ch=(12, 18, 0), hd=(0, 7, 0), rh=S(0.56, -0.03, -0.08), wd=(2, 4), edge=(0.05, 0.25, -0.97), er=4, el=4)
    c.key(a=1.0, pel=(0.80, 0, -0.225), pelr=(14, 12, 0), ch=(24, 22, 0), rh=S(0.44, 0.08, -0.34), wd=(26, -26), edge=(-0.4, 0.3, -0.87), er=2, el=2)
    c.key(w=0.72, fl=BESIDE["fl"], fr=BESIDE["fr"])
    c.step("r", dict(w=0.74), dict(a=0.25), (1.02, -0.11, -2), lift=0.055, out=26)
    c.step("l", dict(w=0.92), dict(a=0.90), (0.36, 0.13, 40), lift=0.020, out=30, land=22)
    c.key(r=0.16, fr=(1.02, -0.11, -2, 0, 0), fl=(0.36, 0.13, 40, 16, 0))
    c.step("l", dict(r=0.18), dict(r=0.50), READY["fl"][:3], lift=0.03, out=-6, land=10)
    c.step("r", dict(r=0.46), dict(r=0.92), READY["fr"][:3], lift=0.03, out=-8, land=8)


@move("genkei_five_cut", "genkeilast", of="genkei_five_cut", strikes=TIP, home=dict(r=0.30))
def five_cut(c, L):
    """The blade stands beside his ear like a post. Then the right foot comes through, and it falls from there to his left knee."""
    cuts(c)
    c.key(r=0.20, pel=(0.72, 0, -0.215), ch=(22, 23, 0), hd=(0, 12, 0), rh=S(0.42, 0.08, -0.36), wd=(28, -24))
    c.key(r=0.44, pel=(0.58, 0, -0.170))
    shuts(c, 0.60, (0.36, 0, -0.06))


@move("genkei_five_cut_open", "genkeilast", of="genkei_five_cut", strikes=TIP, home=dict(r=0.30))
def five_cut_open(c, L):
    """It has been turned aside, over his right shoulder."""
    cuts(c)
    opens(c, dict(rh=S(0.24, -0.46, 0.16), wd=(-46, 40), edge=(-0.3, -0.5, 0.8)), (0.72, 0, -0.10), (0.84, 0.46, 0.08))


# --- Be elsewhere -----------------------------------------------------------------------------------------------------------------------------------------

OVER = dict(READY, pel=(-0.05, 0.0, -0.012), pelr=(4, -6, 0), ch=(2, -16, 0), hd=(0, 12, 0), fr=(0.14, -0.11, -4, 0, 0), fl=(-0.20, 0.12, 38, 12, 0), rh=S(0.06, -0.03, 0.53), wd=(6, 132), edge=(0.66, 0.0, 0.74), er=8, el=8)


FALL = dict(of="genkei_five_fall", strikes=TIP, advance=(0.45, 33, 42, 48, 56), home=dict(r=0.30))


def falls(c):
    c.keen = True
    asks(c, OVER, (("l", 1, 8), ("r", 5, 11)))
    c.key(w=0.72, **upper(shifted(OVER, pel=(-0.03, 0, 0.004), ch=(0, -4, 0), wd=(0, 8))))
    c.key(w=0.84, **upper(shifted(OVER, pel=(-0.01, 0, 0.0), ch=(0, -5, 0), wd=(0, 10))))
    c.key(a=0.0, pel=(0.44, 0, -0.150), pelr=(8, 6, 0), ch=(8, 10, 0), hd=(0, 5, 0), rh=S(0.42, -0.03, 0.30), wd=(2, 76), edge=(0.97, 0, -0.2), er=6, el=6)
    c.key(a=0.5, pel=(0.82, 0, -0.290), pelr=(10, 16, 0), ch=(12, 30, 0), hd=(0, 8, 0), rh=S(0.54, -0.02, -0.06), wd=(2, 6), edge=(0.05, 0, -1), er=2, el=2)
    c.key(a=1.0, pel=(0.84, 0, -0.370), pelr=(12, 20, 0), ch=(14, 44, 0), hd=(0, 12, 0), rh=S(0.44, 0.0, -0.40), wd=(4, -22), edge=(-0.4, 0, -0.9))
    c.key(w=0.72, fr=OVER["fr"], fl=OVER["fl"])
    c.step("r", 30, 42, (1.16, -0.11, 0), lift=0.09, out=24, land=-8)
    c.step("l", 32, 43, (0.32, 0.13, 40), lift=0.030, out=34, land=32)
    c.key(t=43.5, fl=(0.32, 0.13, 40, 32, 0))
    c.key(t=47.5, fr=(1.16, -0.11, 0, 0, 0), fl=(0.32, 0.13, 40, 30, 0))
    c.key(t=49, fr=(1.10, -0.11, 0, -6, 0.022), fl=(0.27, 0.13, 40, 24, 0.022))
    c.key(r=0.44, fr=(0.86, -0.11, -2, -6, 0.030), fl=(0.10, 0.13, 38, 16, 0.030))
    c.key(r=0.64, fr=(0.42, -0.11, -4, 8, 0.030), fl=(-0.14, 0.13, 38, 8, 0.012))
    c.key(r=0.76, fr=(0.24, -0.11, -4, 8, 0.0), fl=(-0.20, 0.13, 40, 6, 0.0))


@move("genkei_five_fall", "genkeilast", **FALL)
def fall(c, L):
    """Everything he has left goes up over his head, and he stands under it with his ribs open. It comes down with one long step behind it, to the floor."""
    falls(c)
    c.key(r=0.20, pel=(0.80, 0, -0.350), ch=(14, 46, 0), hd=(0, 16, 0), rh=S(0.40, 0.0, -0.43), wd=(4, -21))
    shuts(c, 0.55, (0.30, 0, -0.09))


@move("genkei_five_fall_open", "genkeilast", **FALL)
def fall_open(c, L):
    """There was nobody there: the floor has the sword, and it takes both his arms and his back with it before he has it out again."""
    falls(c)
    opens(c, dict(rh=S(0.26, -0.40, -0.34), wd=(-24, -24), edge=(0.1, 0.0, -1.0), ch=(-4, 30, 4), hd=(2, 8, 5)), (0.80, 0, -0.22), (0.80, 0.34, 0.06))


# --- No way round it --------------------------------------------------------------------------------------------------------------------------------------

BEHIND = dict(READY, pel=(-0.10, 0.0, -0.440), pelr=(-46, 16, 0), ch=(-76, 30, 4), hd=(0, 14, 0), fl=(0.36, 0.17, 14, 0, 0), fr=(-0.40, -0.16, -66, 6, 0),
              lg=0.0, rh=S(-0.40, -0.34, -0.34), wd=(-164, -6), edge=(-0.2, -0.95, -0.1), er=6, lh=S(0.42, 0.22, -0.16), ld=(-30, 20), el=10, lo=0.8)


SWEEP = dict(of="genkei_five_sweep", strikes=TIP, advance=(0.70, 32, 42, 51, 58), home=dict(r=0.34))


def sweeps(c):
    c.keen = True
    asks(c, BEHIND, (("r", 1, 9), ("l", 5, 12)))
    c.key(w=0.72, **upper(shifted(BEHIND, pel=(-0.03, 0, -0.012), ch=(-5, 0, 0), wd=(-4, 0))))
    c.key(w=0.84, **upper(shifted(BEHIND, pel=(0.02, 0, -0.012), ch=(-4, 0, 0), wd=(-4, 0))))
    c.key(a=0.0, pel=(0.44, 0, -0.420), pelr=(-22, 16, 0), ch=(-30, 32, 2), hd=(0, 10, 0), rh=S(0.22, -0.55, -0.26), wd=(-64, -5), edge=(0.88, 0.45, 0.0), er=4, lh=S(0.10, 0.44, -0.20), ld=(80, 10))
    c.key(a=0.5, pel=(0.72, 0, -0.400), pelr=(8, 16, 0), ch=(20, 30, 0), hd=(0, 10, 0), rh=S(0.60, -0.10, -0.28), wd=(0, -4), edge=(0.0, 1.0, 0.0), er=2, lh=S(-0.12, 0.46, -0.16), ld=(110, 10))
    c.key(a=1.0, pel=(0.76, 0.02, -0.380), pelr=(28, 14, 0), ch=(54, 24, -3), hd=(0, 10, 0), rh=S(0.42, 0.30, -0.18), wd=(70, 0), edge=(-0.9, 0.4, 0.0), er=6)
    c.key(w=0.72, fr=BEHIND["fr"], fl=BEHIND["fl"])
    c.step("l", 30, 42, (1.06, 0.14, 8), lift=0.05, out=16, land=-6)
    c.step("r", 31, 42, (0.12, -0.15, -44), lift=0.035, out=30, land=36)
    c.key(t=42.5, fr=(0.12, -0.15, -44, 34, 0))
    c.key(r=0.32, fl=(1.06, 0.14, 8, 0, 0), fr=(0.12, -0.15, -44, 26, 0))
    # both home together, because the game may have carried him further than this; then the feet change places
    c.step("r", 50.5, 58, READY["fr"][:3], lift=0.045, out=30, land=-4)
    c.step("l", 50.5, 58.5, READY["fl"][:3], lift=0.055, out=-6, land=14)


@move("genkei_five_sweep", "genkeilast", **SWEEP)
def sweep(c, L):
    """Down behind his front knee, the blade far out behind him. It comes round at the height of a shin and rises a little: the whole hall is in it."""
    sweeps(c)
    c.key(r=0.20, pel=(0.72, 0.02, -0.360), pelr=(32, 13, 0), ch=(64, 22, -3), rh=S(0.26, 0.40, -0.12), wd=(108, 6), edge=(-0.95, -0.3, 0.0), er=16, lh=S(-0.14, 0.40, -0.26), ld=(120, 0))
    c.key(r=0.42, pel=(0.46, 0, -0.270), pelr=(20, 9, 0), ch=(36, 16, 0), rh=S(0.36, 0.16, -0.06), wd=(92, 14), edge=(0.2, -0.3, 0.9), er=16, lh=S(0.10, 0.40, -0.20), ld=(60, 10), lo=0.8, lg=0.0)
    shuts(c, 0.66, (0.24, 0, -0.06))


@move("genkei_five_sweep_open", "genkeilast", **SWEEP)
def sweep_open(c, L):
    """Iron has met it, and there was nothing behind it any more: it carries him round with it, and he has turned his side to whoever stands there."""
    sweeps(c)
    turned = dict(THROWN, pelr=(26, 6, 0), ch=(60, 12, -4), hd=(-14, 4, -4), rh=S(0.10, 0.34, -0.10), wd=(140, 4), edge=(-0.7, 0.5, 0.4), er=24, lh=S(-0.14, 0.42, -0.26), ld=(120, -10))
    for r, share, more in ((0.14, 1.0, dict(ch=(66, 16, -4))), (0.38, 0.80, dict(ch=(74, 6, -7), rh=S(0.02, 0.36, -0.02), wd=(154, 14))), (0.64, 0.30, dict(ch=(58, 10, -4), rh=S(0.10, 0.34, -0.16), wd=(136, -16)))):
        c.key(r=r, **dict(upper(turned), pel=(0.72 * share - 0.03, 0.02 * share, -0.120 - 0.26 * share), **more))
    c.key(r=0.86, **dict(upper(turned), pel=(0.02, 0, -0.125), pelr=(14, 5, 0), ch=(26, 14, 0), hd=(-4, 4, 0), rh=S(0.26, 0.14, -0.40), wd=(64, -40), edge=(-0.2, 0.3, -0.9), lh=S(0.22, 0.28, -0.32), ld=(-20, 0)))
    c.key(r=1.0, pose=dict(READY, lg=0.0, rh=S(0.20, 0.12, -0.44), wd=(58, -36), edge=(0.0, 0.2, -0.95), lh=S(0.32, 0.16, -0.28), ld=(-20, 20), lo=0.8))


# --- An open hand ------------------------------------------------------------------------------------------------------------------------------------------

OFFERS = dict(READY, pel=(-0.02, 0.0, -0.110), pelr=(-20, 4, 0), ch=(-32, 6, 0), hd=(0, 4, 0), fl=(0.24, 0.12, 6, 0, 0), fr=(-0.20, -0.14, -56, 0, 0),
              lg=0.0, rh=S(-0.22, -0.34, -0.44), wd=(-152, -34), edge=(0.0, -0.4, -0.9), er=10, lh=S(0.53, 0.13, 0.06), ld=(-80, 34), el=8, lo=1.9)


SEIZE = dict(of="genkei_five_seize", strikes=("hand", "l"), sign=6, home=dict(r=0.34))


def seizes(c):
    asks(c, OFFERS, (("r", 1, 9), ("l", 5, 12)))
    c.key(w=0.70, **upper(shifted(OFFERS, pel=(-0.05, 0, -0.012), ch=(-5, 0, 0))))
    c.key(w=0.84, **upper(dict(shifted(OFFERS, pel=(-0.04, 0, -0.018), ch=(-6, 0, 0)), lh=S(0.44, 0.17, 0.05))))
    c.key(a=0.0, pel=(0.54, 0, -0.165), pelr=(-32, 10, 0), ch=(-46, 18, 0), hd=(0, 5, 0), lh=S(0.55, 0.12, 0.0), ld=(-84, 20), lo=1.7, el=6, rh=S(-0.26, -0.36, -0.40), wd=(-150, -26))
    c.key(a=0.5, pel=(0.80, 0, -0.195), pelr=(-34, 13, 0), ch=(-52, 24, 0), lh=S(0.585, 0.08, -0.02), ld=(-88, 8), lo=1.0)
    c.key(a=1.0, pel=(0.82, 0, -0.200), pelr=(-34, 13, 0), ch=(-52, 25, 0), lh=S(0.575, 0.07, -0.03), ld=(-88, 6), lo=0.1)
    c.key(w=0.72, fl=OFFERS["fl"], fr=OFFERS["fr"])
    c.step("l", dict(w=0.76), dict(a=0.35), (1.00, 0.11, 4), lift=0.05, out=16, land=-6)
    c.trail("r", (0.24, -0.14, -46), w=0.92, lift=0.045)
    c.key(r=0.32, fl=(1.00, 0.11, 4, 0, 0))
    c.step("l", dict(r=0.34), dict(r=0.72), READY["fl"][:3], lift=0.05, out=-6, land=12)
    c.step("r", dict(r=0.66), dict(r=0.95), READY["fr"][:3], lift=0.040, out=14)


@move("genkei_five_seize", "genkeilast", **SEIZE)
def seize(c, L):
    """He puts the sword behind him and holds out his hand. For all who have ever stood in this hall it was the hand that takes the brush, and it is the only thing of
    his that has no edge; but it takes hold of your collar."""
    seizes(c)
    c.key(r=0.22, pel=(0.78, 0, -0.190), ch=(-50, 24, 0), lh=S(0.46, 0.09, -0.06), ld=(-86, 10), lo=0.0)
    c.key(r=0.46, pel=(0.42, 0, -0.140), pelr=(-10, 8, 0), ch=(-20, 14, 0), lh=S(0.36, 0.16, -0.14), ld=(-40, 26), lo=0.5, rh=S(0.14, -0.40, -0.24), wd=(-10, 6), edge=(0.5, 0, -0.85), lg=0.0)
    shuts(c, 0.72, (0.14, 0, -0.03))


@move("genkei_five_seize_open", "genkeilast", **SEIZE)
def seize_open(c, L):
    """The hand has closed on nothing, and the whole man goes after it."""
    seizes(c)
    opens(c, dict(rh=S(-0.10, -0.46, -0.32), wd=(-120, -20), edge=(0.0, -0.4, -0.9), ch=(-30, 22, 6), lh=S(0.42, 0.30, -0.24), ld=(-20, -20), lo=0.3), (0.78, 0, -0.12), (0.78, 0.34, 0.06))


# --- Answered ---------------------------------------------------------------------------------------------------------------------------------------------

SPENT = dict(READY, pel=(-0.06, -0.01, -0.260), pelr=(-4, 14, 2), ch=(-12, 38, 5), hd=(-2, 30, 6), fr=(0.20, -0.15, -14, 0, 0), fl=(-0.34, 0.15, 40, 22, 0), rh=S(0.20, -0.42, -0.42), wd=(-34, -27), edge=(0.4, -0.3, -0.85), er=4,
             lg=0.0, lh=S(0.26, 0.17, -0.44), ld=(-60, -20), el=14, lo=0.7)
DROPS, LIFTS = 26, 98


@free
def genkei_spent():
    """The question has been answered. It throws the blade out of the line and him off his feet, nearly: he catches himself with the hand on his knee, the point drags on the boards, and the
    chest goes like a bellows. This is what one waits for in the last part. It goes round between DROPS and LIFTS."""
    c = Clip("genkei_spent", "genkeilast", frames=118, loop_from=DROPS, loop_to=LIFTS)
    c.key(t=0, pose=dict(shifted(READY, pel=(-0.05, 0, -0.01), ch=(-26, -16, 6), hd=(6, -14, 8)), rh=S(0.26, -0.44, 0.10), wd=(-50, 46), edge=(-0.4, -0.5, 0.7), lg=0.0, lh=S(0.36, 0.28, -0.02), ld=(20, 30), lo=0.8))
    c.key(t=6, pel=(-0.14, 0, -0.12), pelr=(4, -2, 3), ch=(-24, -8, 8), hd=(4, 6, 8), rh=S(0.12, -0.55, -0.08), wd=(-76, 8), edge=(0.0, -0.5, -0.85), lh=S(0.32, 0.38, -0.14), ld=(20, 10), lo=0.8)
    c.key(t=16, **upper(shifted(SPENT, pel=(0, 0, -0.03), ch=(0, 6, 0), hd=(0, 6, 0))))
    for i in range(7):
        lift = 1.0 if i % 2 else 0.0
        c.key(t=DROPS + (LIFTS - DROPS) * i / 6, **upper(shifted(SPENT, pel=(0, 0, 0.018 * lift), ch=(0, -7.0 * lift, 0), hd=(0, -4.0 * lift, 0))))
    c.key(t=108, pel=(-0.03, 0, -0.160), pelr=(6, 8, 0), ch=(2, 18, 1), hd=(0, 6, 0), rh=S(0.32, -0.20, -0.36), wd=(-6, 0), edge=(0.4, 0, -0.9), lg=0.0, lh=S(0.32, 0.06, -0.38), ld=(-40, 20), lo=0.3)
    c.key(t=112, lg=1.0, lo=0.0)
    c.key(t=118, pose=READY)
    c.key(t=0, fl=READY["fl"], fr=READY["fr"])
    c.step("l", 1, 8, SPENT["fl"][:3], lift=0.03, out=8, land=22)
    c.step("r", 8, 15, SPENT["fr"][:3], lift=0.03, out=8)
    c.key(t=10, fl=SPENT["fl"])
    c.key(t=LIFTS, fl=SPENT["fl"], fr=SPENT["fr"])
    c.step("l", LIFTS + 1, LIFTS + 9, READY["fl"][:3], lift=0.025)
    c.step("r", LIFTS + 10, LIFTS + 17, READY["fr"][:3], lift=0.02)
    return c


# --- He asks ------------------------------------------------------------------------------------------------------------------------------------------------

@free
def genkei_asks():
    """Once in this part the blade stops. He lets the point down, stands as straight as he can, and looks at you, for five seconds; he has asked something, and it is not a trick. The left
    hand opens at his side."""
    c = Clip("genkei_asks", "genkeilast", frames=300)
    stands = dict(IDLE, pel=(0.0, 0.0, -0.040), pelr=(2, 1, 0), ch=(2, 4, 0), hd=(0, 1, 0), rh=S(0.08, -0.30, -0.465), wd=(-12, -44), edge=(0.5, -0.2, -0.85), er=4, lg=0.0, lh=S(0.12, 0.30, -0.455), ld=(24, -8), el=4, lo=1.2)
    c.key(t=0, pose=GUARD)
    c.key(t=2, lg=1.0, at=GUARD["at"], lo=GUARD["lo"])
    c.key(t=5, lg=0.0, lh=S(0.36, 0.02, -0.14), ld=(-30, 40), lo=0.9)
    c.key(t=14, lg=0.0, at=READY["at"], lh=S(0.28, 0.18, -0.36), ld=(0, 10), lo=0.6)
    c.key(t=28, **upper(stands))
    for i in range(11):
        a = 2 * math.pi * i / 5
        c.key(t=60 + 20 * i, **upper(shifted(stands, pel=(0, 0, 0.004 - 0.004 * math.cos(a)), ch=(0, -1.8 + 1.8 * math.cos(a), 0), hd=(0, 1.0 - 1.0 * math.cos(a), 0))))
    c.key(t=284, lg=0.0, lh=S(0.32, 0.06, -0.36), ld=(-30, 20), lo=0.4)
    c.key(t=290, lg=1.0, lo=0.0)
    c.key(t=300, pose=READY)
    c.key(t=0, fl=READY["fl"], fr=READY["fr"])
    c.step("r", 4, 16, stands["fr"][:3], lift=0.02)
    c.step("l", 16, 28, stands["fl"][:3], lift=0.02)
    c.key(t=268, fl=stands["fl"], fr=stands["fr"])
    c.step("l", 270, 282, READY["fl"][:3], lift=0.02)
    c.step("r", 284, 296, READY["fr"][:3], lift=0.02)
    return c


# --- He sits down -------------------------------------------------------------------------------------------------------------------------------------------

LAYS, SITS, STAYS = 66, 118, 298                # frames, 30 a second: the sword is on the floor; he sits; from here it goes round


@free
def genkei_yields():
    """The last words. Down on one knee, slowly, as somebody who will not be seen falling; the sword before his knees, across, the edge to himself, which means that it is over;
    then the other knee, the back straight, both hands on his thighs, as he has sat at that desk for forty years. Only the head goes down a little, and the breath is short."""
    seat = dict(KNEEL, ch=(0, 9, 0), hd=(0, 14, 0), rh=S(0.20, -0.14, -0.435), kd=(0.86, 0.12, -0.50), lh=S(0.20, 0.14, -0.435), kf=(0.86, -0.12, -0.50), edge=(0, 0, 0), lg=0.0, er=0.0, el=0.0)
    lie = ((0.0, 1.0, 0.0), (-1.0, 0.0, 0.0), (0.42, -0.16, 0.040))              # across before his knees: the point to his left, the edge to him
    c = Clip("genkei_yields", "genkeilast", frames=STAYS, fps=30, loop_from=SITS + 60, loop_to=STAYS, waits=(SITS - 14, SITS), mirror=False,
             shows=[Shown(KATANA, "main", "hand_r", 0, LAYS, read=0), Shown(KATANA, None, GROUND, LAYS + 1, None, worn=lie)])
    spent = SPENT
    c.key(t=0, pose=spent)
    c.key(t=14, **upper(shifted(spent, pel=(0.02, 0, -0.02), ch=(4, -10, -2), hd=(0, -14, -4))))
    knee = dict(READY, pel=(-0.06, 0.0, -0.450), pelr=(-2, 10, 0), ch=(-6, 20, 0), hd=(0, 14, 0), rh=S(0.30, -0.28, -0.36), wd=(-10, -10), edge=(0.2, 0, -0.95), lg=0.0, lh=S(0.30, 0.18, -0.36), ld=(-50, 0), lo=0.6, el=0)
    c.key(t=36, **upper(knee))
    c.key(t=48, **upper(dict(knee, pel=(-0.05, 0, -0.455), ch=(6, 30, 0), hd=(0, 18, 0), rh=S(0.46, -0.14, -0.34), wd=(60, -6), edge=(-0.7, 0.4, -0.5), er=20)))
    down = dict(knee, pel=(0.0, 0, -0.500), pelr=(-2, 40, 0), ch=(8, 76, 0), hd=(0, 34, 0), edge=(-1.0, 0.0, 0.0), er=30, wd=(90, 0))
    hand = Vector((lie[2][0], lie[2][1], lie[2][2] + 0.015)) - shoulders(down)
    c.key(t=LAYS - 3, **upper(dict(down, rh=S(*(hand + Vector((0, 0, 0.02)))))))
    c.key(t=LAYS, **upper(dict(down, rh=S(*hand))))
    c.key(t=LAYS + 1, **upper(dict(down, rh=S(*hand), ro=0.0)))
    c.key(t=LAYS + 16, kd=(0, 0, 0), kf=(0, 0, 0))
    c.key(t=LAYS + 5, ro=1.0, rh=S(*(hand + Vector((-0.04, 0, 0.09)))), wd=(80, 4), edge=(-0.8, 0.0, -0.4))
    c.key(t=LAYS + 16, pel=(-0.10, 0, -0.520), pelr=(0, 10, 0), ch=(0, 16, 0), hd=(0, 14, 0), rh=S(0.32, -0.16, -0.36), wd=(50, 0), ro=0.8, lh=S(0.32, 0.16, -0.36), ld=(-50, 0), lo=0.8, er=0, edge=(0, 0, 0))
    c.key(t=SITS - 14, **upper(shifted(seat, ch=(0, -4, 0), hd=(0, -6, 0))))        # until his first line has been heard he sits there and looks at you
    c.key(t=SITS, **upper(shifted(seat, ch=(0, -4, 0), hd=(0, -6, 0))))
    c.key(t=SITS + 30, **upper(shifted(seat, ch=(0, -1, 0), hd=(0, -2, 0))))
    for i in range(9):
        a = 2 * math.pi * i / 4
        c.key(t=SITS + 60 + 15 * i, **upper(shifted(seat, pel=(0, 0, 0.002 - 0.002 * math.cos(a)), ch=(0, -1.3 + 1.3 * math.cos(a), 0), hd=(0, 0.8 - 0.8 * math.cos(a), 0))))
    c.key(t=0, fl=spent["fl"], fr=spent["fr"])
    c.key(t=14, fl=spent["fl"][:3] + (24, 0.0), fr=spent["fr"])
    c.key(t=20, fl=(-0.36, 0.14, 26, 34, 0.035))
    c.key(t=26, fl=(-0.40, 0.12, 10, 50, 0.0))
    c.key(t=34, fl=(-0.40, 0.12, 8, 58, 0.0), fr=spent["fr"])
    c.key(t=LAYS + 4, fl=(-0.40, 0.12, 8, 58, 0.0), fr=spent["fr"])
    c.key(t=LAYS + 7, fr=(0.14, -0.14, -10, 34, 0.04))
    c.key(t=LAYS + 12, fr=(-0.16, -0.13, -6, 50, 0.07))
    c.key(t=LAYS + 17, fr=(-0.38, -0.12, -4, 66, 0.0), fl=(-0.40, 0.12, 6, 62, 0.0))
    c.key(t=LAYS + 24, fr=(-0.36, -0.09, -2, 110, 0.05), fl=(-0.36, 0.09, 4, 110, 0.05))
    c.key(t=100, **feet_back(KNEEL, 0.10))
    return c
