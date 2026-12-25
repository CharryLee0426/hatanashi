"""A peasant with a sickle in his right hand and a sharpened bamboo pole in his left."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon

SICKLE = Weapon("SM_Sickle_A", 0.0145, 0.298, -0.130, tilt=10)
BAMBOO = Weapon("SM_BambooSpear_A", 0.0210, 1.300, -0.950, slide=-0.34)

PEASANT_READY = dict(BODY, pel=(0.0, 0.0, -0.095), pelr=(-16, 8, 0), ch=(-10, 17, 0), hd=(0, 4, 0), fl=(0.19, 0.125, 6, 0, 0), fr=(-0.19, -0.135, -40, 0, 0),
                     rh=S(0.27, -0.27, -0.24), wd=(28, 52), lh=S(0.12, 0.33, -0.40), ld=(-7, 9), er=8)
PEASANT_IDLE = dict(BODY, pel=(0.0, -0.012, -0.045), pelr=(-6, 3, 1), ch=(-4, 6, -1), hd=(2, 3, 0), fl=(0.06, 0.12, 12, 0, 0), fr=(-0.05, -0.115, -22, 0, 0),
                    rh=S(0.05, -0.26, -0.47), wd=(8, -18), lh=S(0.16, 0.30, -0.26), ld=(5, 80))
PEASANT_GUARD = dict(PEASANT_READY, pel=(-0.03, 0.0, -0.135), pelr=(-22, 6, 0), ch=(-14, 12, 0), hd=(0, 6, 0), fl=(0.20, 0.13, 4, 0, 0), fr=(-0.21, -0.14, -44, 0, 0),
                     rh=S(0.33, -0.12, -0.02), wd=(62, 58), lh=S(0.33, 0.18, -0.17), ld=(-62, 28), er=20, el=12)

STYLE = Style("peasant", SICKLE, BAMBOO, PEASANT_READY, PEASANT_IDLE, PEASANT_GUARD, brace=PEASANT_GUARD)
