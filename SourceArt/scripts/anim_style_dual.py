"""A sword in each hand: the two who share one name. Whoever is not going to strike lets both points hang to the ground, and that is how
she stands nearly all the time, so the stance is low and quiet, square to the enemy, knees soft and elbows off the ribs. What raises a
blade is her turn. Everything here is written for the right-handed one; anim_build.py turns it round for her sister."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_style_katana import KATANA

DOWN = (-0.62, 0.0, -0.78)                             # where the edges face while the points hang

DUAL_READY = dict(BODY, pel=(0.0, 0.0, -0.100), pelr=(-4, 4, 0), ch=(-5, 8, 0), hd=(0, 5, 0), fl=(-0.13, 0.135, 26, 0, 0), fr=(0.13, -0.125, -12, 0, 0),
                  rh=S(0.24, -0.29, -0.375), wd=(18, -39), edge=DOWN, er=12, lh=S(0.22, 0.31, -0.375), ld=(-20, -40), le=DOWN, el=12)
# Before an enemy: lower, both hands further out, the points nearly cross before the shins.
DUAL_GUARD = dict(DUAL_READY, pel=(-0.01, 0.0, -0.140), pelr=(-5, 6, 0), ch=(-7, 11, 0), hd=(0, 5, 0), fl=(-0.17, 0.15, 28, 0, 0), fr=(0.16, -0.135, -10, 0, 0),
                  rh=S(0.29, -0.27, -0.345), wd=(21, -37), er=16, lh=S(0.27, 0.29, -0.345), ld=(-23, -38), el=16)
DUAL_IDLE = dict(DUAL_READY, pel=(0.0, -0.008, -0.045), pelr=(-2, 2, 1), ch=(-3, 4, -1), fl=(-0.03, 0.105, 20, 0, 0), fr=(0.03, -0.110, -10, 0, 0),
                 rh=S(0.12, -0.28, -0.44), wd=(6, -44), er=4, lh=S(0.10, 0.29, -0.44), ld=(-8, -45), el=4)
WALK = dict(DUAL_READY, ch=(-3, 7, 0), rh=S(0.16, -0.31, -0.41), wd=(6, -30), er=10, lh=S(0.14, 0.32, -0.41), ld=(-8, -31), el=10)
# Both blades trail behind her, flat, like the wake of a boat.
RUN = dict(DUAL_READY, ch=(-3, 14, 0), rh=S(-0.04, -0.38, -0.36), wd=(-158, -8), edge=(0.0, 0.0, -1.0), er=14, lh=S(-0.06, 0.39, -0.36), ld=(158, -9), le=(0.0, 0.0, -1.0), el=14)

STYLE = Style("dual", KATANA, KATANA, DUAL_READY, DUAL_IDLE, DUAL_GUARD, walk=WALK, run=RUN, arms=0.35, lean=1.0, stalks=True, unwinds=True, own=("block",), mirror=True,
              leap=dict(wd=(5, -33)), knee=dict(rh=S(0.17, -0.36, -0.385), wd=(-22, -10), lh=S(0.25, 0.32, -0.39), ld=(27, 0)))      # past the knee, and not through it
