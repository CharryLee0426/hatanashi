"""Gonzo: wide, heavy, the spear hangs low and waits."""
from anim_keys import sphere as S
from anim_pose import Style
from anim_rig import Weapon
from anim_style_spear import SPEAR_GUARD, SPEAR_IDLE, SPEAR_READY

GONZO_SPEAR = Weapon("SM_GonzoSpear_A", 0.0185, 2.250, -1.985, slide=-0.72, tilt=14)

GONZO_READY = dict(SPEAR_READY, pel=(-0.03, 0.0, -0.150), pelr=(-38, 9, 0), ch=(-46, 18, 0), hd=(0, 9, 0), fl=(0.31, 0.16, 8, 0, 0), fr=(-0.30, -0.17, -62, 0, 0),
                   rh=S(-0.04, -0.23, -0.34), wd=(6, -9), at=0.62, er=14)
GONZO_IDLE = dict(SPEAR_IDLE, fl=(0.05, 0.17, 18, 0, 0), fr=(-0.05, -0.17, -26, 0, 0), pel=(0, 0, -0.06), ch=(-8, 2, 0))
GONZO_GUARD = dict(SPEAR_GUARD, pel=(-0.04, 0.0, -0.170), fl=(0.30, 0.16, 4, 0, 0), fr=(-0.29, -0.17, -56, 0, 0))

STYLE = Style("gonzo", GONZO_SPEAR, None, GONZO_READY, GONZO_IDLE, GONZO_GUARD, base="spear")
