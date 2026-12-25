"""The man who hides: a sickle in the right hand, the left one free and never far from the ground. He is always half a body lower than anybody
else, also when he walks and when he runs."""
import math

from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_style_peasant import SICKLE

# The blade waits behind the right thigh, where it does not shine.
SHADOW_READY = dict(BODY, pel=(0.0, 0.0, -0.240), pelr=(-24, 13, 0), ch=(-32, 32, 2), hd=(0, 4, 0), fl=(0.27, 0.13, 6, 0, 0), fr=(-0.25, -0.15, -52, 16, 0),
                    rh=S(0.00, -0.36, -0.30), wd=(12, -22), edge=(0.6, 0.5, -0.5), lh=S(0.36, 0.09, -0.27), ld=(-52, 22), er=10, el=12, lo=0.7)
SHADOW_IDLE = dict(SHADOW_READY, pel=(-0.02, -0.01, -0.170), pelr=(-12, 9, 0), ch=(-14, 24, 1), hd=(0, 10, 0), fl=(0.12, 0.13, 12, 0, 0), fr=(-0.14, -0.13, -36, 0, 0),
                   rh=S(0.06, -0.31, -0.40), wd=(14, -30), lh=S(0.20, 0.20, -0.36), ld=(-40, 16))
SHADOW_GUARD = dict(SHADOW_READY, pel=(-0.05, 0.0, -0.270), pelr=(-20, 9, 0), ch=(-18, 22, 0), hd=(0, 8, 0),
                    rh=S(0.32, -0.12, -0.04), wd=(64, 52), edge=(0.7, 0.0, 0.6), lh=S(0.31, 0.12, -0.12), ld=(-64, 40), er=20, el=14, lo=0.3)
WALK = dict(SHADOW_READY, ch=(-18, 30, 0), lh=S(0.32, 0.12, -0.30))
RUN = dict(SHADOW_READY, ch=(-14, 34, 0), rh=S(-0.16, -0.33, -0.33), wd=(-28, -48), lh=S(0.26, 0.18, -0.27), ld=(-36, 30), lo=0.4)


def low_down(pose, a, kind):
    """The hips stay down on the way, and hardly rise and fall: he does not walk, he pours."""
    if kind == "walk":
        return dict(pel=(0.02, 0.013 * math.sin(a + 0.25), -0.180 - 0.011 * math.cos(2 * a - 0.55)))
    if kind == "run":
        return dict(pel=(0.05, 0.007 * math.sin(a + 0.25), -0.190 - 0.022 * math.cos(2 * a - 1.13)))
    return {}


STYLE = Style("shadow", SICKLE, None, SHADOW_READY, SHADOW_IDLE, SHADOW_GUARD, walk=WALK, run=RUN, arms=0.45, lean=1.0, stalks=False, unwinds=True, drag=low_down)
