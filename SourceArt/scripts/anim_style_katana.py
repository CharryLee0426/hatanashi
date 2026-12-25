"""A sword in both hands, right foot in front."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon

KATANA = Weapon("SM_Katana_A", 0.0170, 0.780, -0.193, tilt=20)

KATANA_READY = dict(BODY, pel=(0.0, 0.0, -0.090), pelr=(8, 5, 0), ch=(4, 9, 0), hd=(0, 4, 0), fr=(0.20, -0.10, -4, 0, 0), fl=(-0.20, 0.12, 34, 0, 0),
                    rh=S(0.33, -0.03, -0.27), wd=(1, 40), edge=(0.6, 0, -0.8), lg=1.0, at=-0.135)
KATANA_IDLE = dict(BODY, pel=(0.0, -0.01, -0.045), pelr=(-4, 2, 1), ch=(-6, 5, -1), fl=(0.04, 0.12, 12, 0, 0), fr=(-0.05, -0.115, -20, 0, 0),
                   rh=S(0.10, -0.28, -0.45), wd=(-12, -38), edge=(0.6, 0, -0.8), lg=0.0, at=-0.135, lh=S(0.05, 0.27, -0.47), ld=(0, 10))
KATANA_GUARD = dict(KATANA_READY, pel=(-0.03, 0.0, -0.125), pelr=(2, 3, 0), ch=(-4, 4, 0), rh=S(0.33, -0.16, 0.02), wd=(58, 34), edge=(0.75, -0.55, 0.25), at=-0.13, er=18)
KATANA_BRACE = dict(KATANA_READY, pel=(-0.03, 0.0, -0.350), pelr=(-22, 12, 0), ch=(-30, 18, 0), hd=(0, 8, 0), fl=(0.38, 0.13, 0, 0, 0), fr=(-0.38, -0.13, -58, 24, 0),
                    rh=S(0.02, -0.20, -0.30), wd=(8, 14), edge=(0, 0.2, -1), at=-0.135)

STYLE = Style("katana", KATANA, None, KATANA_READY, KATANA_IDLE, KATANA_GUARD, brace=KATANA_BRACE)
