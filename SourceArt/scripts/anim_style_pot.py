"""The man with the fire pots: 1.4 kilos of burnt clay and powder in the palm of the right hand, a bag full of them at the hip, and burns
up both arms. He holds it as one holds a full bowl, and away from his face."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon

# The pivot is the middle of the ball, the fuse on its +Z; the ball lies on the open palm.
POT = Weapon("SM_FirePot_A", 0.056, 0.070, -0.070, tilt=0, level=True, turn=90.0, out=0.046)
UP = (0, 0, -1)                      # `edge`, that is -Z: the fuse on top

POT_READY = dict(BODY, pel=(-0.02, 0.0, -0.120), pelr=(-20, 6, 0), ch=(-26, 13, 2), hd=(2, 6, 0), fl=(0.17, 0.12, 6, 0, 0), fr=(-0.20, -0.13, -46, 0, 0),
                 rh=S(0.16, -0.27, -0.24), wd=(-70, 0), edge=UP, lh=S(0.30, 0.22, -0.22), ld=(-24, 20), er=6, el=10, lo=0.5)
POT_IDLE = dict(BODY, pel=(0.0, 0.012, -0.045), pelr=(-2, 3, -2), ch=(0, 8, 2), hd=(3, 10, 0), fl=(0.05, 0.13, 16, 0, 0), fr=(-0.04, -0.12, -22, 0, 0),
                rh=S(0.27, -0.20, -0.24), wd=(-70, 0), edge=UP, lh=S(0.08, 0.27, -0.45), ld=(-12, 14), lo=0.4)
POT_GUARD = dict(POT_READY, pel=(-0.06, 0.0, -0.200), pelr=(-10, 4, 0), ch=(-24, 14, 4), hd=(2, 12, 0), fl=(0.18, 0.15, 10, 0, 0), fr=(-0.26, -0.15, -44, 0, 0),
                 rh=S(-0.02, -0.33, -0.30), wd=(-80, 0), lh=S(0.30, 0.02, 0.06), ld=(-70, 40), el=30, lo=0.3)
POT_WALK = dict(POT_READY, pelr=(-4, 4, 0), ch=(-6, 9, 1), rh=S(0.24, -0.21, -0.23), wd=(-65, 0), lh=S(0.04, 0.30, -0.44), ld=(-8, 14))
POT_RUN = dict(POT_READY, pelr=(-4, 8, 0), ch=(-8, 16, 0), rh=S(0.22, -0.20, -0.18), wd=(-65, 0), lh=S(0.10, 0.32, -0.34), ld=(-14, 30), lo=0.2)

STYLE = Style("pot", POT, None, POT_READY, POT_IDLE, POT_GUARD, walk=POT_WALK, run=POT_RUN, arms=0.55, stalks=False, unwinds=True)
