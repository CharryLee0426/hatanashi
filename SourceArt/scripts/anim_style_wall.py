"""The spear wall: the stance of the spear, with a guard that nobody passes."""
from anim_keys import sphere as S
from anim_pose import Style
from anim_style_spear import SPEAR, SPEAR_IDLE, SPEAR_READY

WALL_GUARD = dict(SPEAR_READY, pel=(-0.03, 0.0, -0.215), pelr=(-38, 10, 0), ch=(-48, 17, 0), hd=(0, 8, 0), fl=(0.33, 0.11, 2, 0, 0), fr=(-0.31, -0.13, -60, 0, 0),
                  rh=S(-0.04, -0.20, -0.20), wd=(4.5, 2), at=0.66, er=26)

STYLE = Style("wall", SPEAR, None, SPEAR_READY, SPEAR_IDLE, WALL_GUARD, base="spear")
