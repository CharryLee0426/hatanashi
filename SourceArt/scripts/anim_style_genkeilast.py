"""Genkei with nothing but the sword: no coat, no spear, no banner, nobody to give an order to. For the first time he has both hands on the handle, for the first time the
knees give, and one sees him breathe. The blade still goes up before every question; it is the arm under it that has become heavy."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_style_katana import KATANA

LAST_READY = dict(BODY, pel=(-0.01, 0.0, -0.105), pelr=(12, 5, 0), ch=(8, 13, 0), hd=(0, 0, 0), fr=(0.22, -0.11, -4, 0, 0), fl=(-0.20, 0.13, 40, 0, 0),
                  rh=S(0.34, -0.04, -0.30), wd=(2, 26), edge=(0.45, 0.0, -0.9), lg=1.0, at=-0.135)
# The point has found the floor, the left hand holds the side.
LAST_IDLE = dict(BODY, pel=(0.0, -0.01, -0.060), pelr=(-2, 4, 1), ch=(-4, 14, 2), hd=(2, 8, 0), fr=(0.04, -0.12, -16, 0, 0), fl=(-0.03, 0.12, 20, 0, 0),
                 rh=S(0.12, -0.28, -0.45), wd=(-8, -50), edge=(0.6, 0.0, -0.8), lg=0.0, at=-0.135, lh=S(0.14, 0.16, -0.36), ld=(-70, 20), el=20, lo=0.4)
# The same level line as before, but now it takes both hands to keep it there: the left palm lies on the back of the blade.
SUPPORT = 0.44
LAST_GUARD = dict(LAST_READY, pel=(-0.02, 0.0, -0.110), pelr=(4, 3, 0), ch=(0, 5, 0), hd=(0, 1, 0), fr=(0.21, -0.12, -6, 0, 0), fl=(-0.21, 0.13, 40, 0, 0),
                  rh=S(0.37, -0.25, -0.01), wd=(84, 4), edge=(0.94, -0.10, 0.32), at=SUPPORT, lo=1.2, er=20, el=20)
WALK = dict(LAST_READY, rh=S(0.32, -0.06, -0.28), wd=(4, 36))
RUN = dict(LAST_READY, rh=S(0.12, -0.26, -0.33), wd=(-20, 56), at=-0.13, edge=(0.8, 0, -0.3))

KNEE = dict(rh=S(0.36, -0.16, -0.16), wd=(4, -62), edge=(0.5, 0.0, -0.8), lh=S(0.30, 0.21, -0.40), ld=(-60, 5))
FALLS = {"back": {"lg": [(0, 1.0), (5, 0.75), (14, 0.0)]}, "lifts": True}

STYLE = Style("genkeilast", KATANA, None, LAST_READY, LAST_IDLE, LAST_GUARD, walk=WALK, run=RUN, arms=0.4, lean=1.1, stalks=True, unwinds=True, knee=KNEE, falls=FALLS)
