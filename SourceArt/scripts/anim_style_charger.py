"""He carries the sword over the shoulder and leans into the run."""
from anim_keys import sphere as S
from anim_pose import Style
from anim_style_katana import KATANA, KATANA_GUARD, KATANA_IDLE, KATANA_READY

CHARGER_READY = dict(KATANA_READY, pel=(-0.02, 0.0, -0.125), pelr=(-42, 9, 0), ch=(-54, 17, 0), hd=(0, 8, 0), fl=(0.27, 0.13, 4, 0, 0), fr=(-0.26, -0.14, -62, 0, 0),
                     rh=S(-0.02, -0.24, -0.42), wd=(-158, -16), edge=(0, -0.3, -1), at=-0.135)

STYLE = Style("charger", KATANA, None, CHARGER_READY, KATANA_IDLE, KATANA_GUARD, base="katana")
