"""A tall bow in the left hand; the right one works the string."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon

BOW = Weapon("SM_Bow_A", 0.0150, 1.477, -0.737)
ARROW = Weapon("SM_Arrow_A", 0.0060, 0.903, 0.0)

BOW_READY = dict(BODY, pel=(0.0, 0.0, -0.080), pelr=(-22, 4, 0), ch=(-26, 6, 0), hd=(0, 2, 0), fl=(0.16, 0.12, 6, 0, 0), fr=(-0.16, -0.12, -48, 0, 0),
                 lh=S(0.28, 0.22, -0.33), ld=(28, 66), rh=S(0.10, -0.22, -0.40), wd=(10, -30))
BOW_IDLE = dict(BODY, pel=(0.0, -0.01, -0.045), pelr=(-6, 2, 1), ch=(-8, 4, -1), fl=(0.05, 0.12, 12, 0, 0), fr=(-0.05, -0.115, -22, 0, 0),
                lh=S(0.10, 0.28, -0.44), ld=(8, 74), rh=S(0.05, -0.26, -0.47), wd=(10, -35))
BOW_GUARD = dict(BOW_READY, pel=(-0.04, 0, -0.13), ch=(-20, 0, 0), lh=S(0.34, 0.10, -0.08), ld=(60, 50), rh=S(0.24, -0.16, -0.08))

STYLE = Style("bow", None, BOW, BOW_READY, BOW_IDLE, BOW_GUARD)
