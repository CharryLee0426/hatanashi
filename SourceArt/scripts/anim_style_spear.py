"""A foot soldier's long spear in both hands."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon

SPEAR = Weapon("SM_AshigaruSpear_A", 0.0175, 1.555, -1.655, slide=-0.72, tilt=14)

SPEAR_READY = dict(BODY, pel=(-0.02, 0.0, -0.110), pelr=(-36, 6, 0), ch=(-46, 11, 0), hd=(0, 4, 0), fl=(0.25, 0.10, 4, 0, 0), fr=(-0.24, -0.11, -56, 0, 0),
                   rh=S(-0.06, -0.20, -0.36), wd=(5.5, 6), lg=1.0, at=0.58)
SPEAR_IDLE = dict(BODY, pel=(0.0, -0.01, -0.045), pelr=(-8, 2, 1), ch=(-10, 4, -1), fl=(0.06, 0.12, 12, 0, 0), fr=(-0.06, -0.115, -26, 0, 0),
                  rh=S(0.17, -0.25, -0.33), wd=(20, 84), lg=0.0, lh=S(0.05, 0.27, -0.47), ld=(0, 10))
SPEAR_GUARD = dict(SPEAR_READY, pel=(-0.04, 0.0, -0.140), pelr=(-30, 5, 0), ch=(-34, 7, 0), fl=(0.25, 0.12, 2, 0, 0), fr=(-0.25, -0.12, -52, 0, 0),
                   rh=S(0.24, -0.24, -0.22), wd=(68, 38), at=0.56, er=14, el=10)
SPEAR_BRACE = dict(SPEAR_READY, pel=(-0.05, 0.0, -0.360), pelr=(-40, 14, 0), ch=(-50, 22, 0), hd=(0, 10, 0), fl=(0.42, 0.12, 0, 0, 0), fr=(-0.38, -0.12, -62, 22, 0),
                   rh=S(-0.12, -0.20, -0.42), wd=(6, 21), at=0.70)

STYLE = Style("spear", SPEAR, None, SPEAR_READY, SPEAR_IDLE, SPEAR_GUARD, brace=SPEAR_BRACE)
