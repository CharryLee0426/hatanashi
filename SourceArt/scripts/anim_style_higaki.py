"""Higaki: fifty, heavy, tired, and better than anybody else on this field. He stands upright and wastes nothing. The great spear hangs low until somebody comes
near; then it lies across before him, and the point goes nowhere that it does not have to. What it costs him is seen afterwards, not before."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon


def spear(slide):
    """`slide`: where the right hand has it, from the pivot; the cord is wound where the hands usually lie, at -0.75, 0 and 0.62."""
    return Weapon("SM_HigakiSpear_A", 0.0185, 1.900, -1.500, slide=slide, tilt=14)


BACK = -0.72                                # the rear hand on the rear cord: 2.62 to the point
HIGAKI_SPEAR = spear(BACK)

HIGAKI_READY = dict(BODY, pel=(-0.03, 0.0, -0.115), pelr=(-34, 3, 0), ch=(-40, 6, 0), hd=(0, 3, 0), fl=(0.27, 0.14, 6, 0, 0), fr=(-0.27, -0.16, -58, 0, 0),
                    rh=S(0.02, -0.24, -0.33), wd=(8, -12), lg=1.0, at=0.52, er=6)
# The butt on the ground, the weight on one leg, the other hand in his belt.
HIGAKI_IDLE = dict(BODY, pel=(0.0, -0.02, -0.040), pelr=(-10, 1, 2), ch=(-12, 2, -2), hd=(4, 4, 0), fl=(0.08, 0.15, 22, 0, 0), fr=(-0.05, -0.13, -20, 0, 0),
                   rh=S(0.22, -0.32, -0.40), wd=(30, 86), lg=0.0, lh=S(0.14, 0.22, -0.40), ld=(-60, 10), el=30, er=8)
# Across before him from the right hip to the left shoulder and far beyond it. Whoever strikes at him strikes at this.
HIGAKI_GUARD = dict(HIGAKI_READY, pel=(-0.04, 0.0, -0.150), pelr=(-24, 4, 0), ch=(-22, 6, 0), hd=(0, 5, 0), fl=(0.27, 0.16, 4, 0, 0), fr=(-0.27, -0.17, -52, 0, 0),
                    rh=S(0.25, -0.28, -0.22), wd=(72, 25), at=0.57, er=16, el=12)
WALK = dict(HIGAKI_READY, wd=(9, -5))
RUN = dict(HIGAKI_READY, rh=S(-0.04, -0.27, -0.34), wd=(14, 9), at=0.56)
KNEE = dict(rh=S(0.33, -0.28, -0.24), wd=(10, 80), lh=S(0.30, 0.20, -0.40))
FALLS = {"back": {"lg": [(0, 0.9), (5, 0.0)], "rh": [(0, S(0.10, -0.36, -0.16)), (6, S(0.16, -0.44, 0.00)), (14, S(0.22, -0.48, 0.04)), (23, S(0.22, -0.50, 0.10)), (32, S(0.12, -0.52, 0.06)), (43, S(0.02, -0.55, -0.115))],
                  "wd": [(0, (0, 14)), (6, (-22, 40)), (14, (-30, 52)), (23, (-22, 40)), (32, (-12, 14)), (43, (-8, 0))]},
         "front": {"lg": [(0, 0.9), (6, 0.0)], "rh": [(0, S(0.16, -0.34, -0.20)), (7, S(0.26, -0.40, -0.18)), (18, S(0.34, -0.46, -0.22)), (27, S(0.38, -0.46, -0.18)), (39, S(0.46, -0.44, -0.07)), (45, S(0.46, -0.44, -0.045))],
                   "wd": [(0, (4, 6)), (7, (4, 18)), (18, (8, 12)), (27, (10, 6)), (39, (10, 1)), (45, (10, 0))]},
         "broken": {"lg": [(0, 0.9), (10, 0.0), (94, 0.0), (106, 0.4), (120, 1.0)]},
         # Up from his knee: the butt goes round his right side, and not through the thigh that is there.
         "rises": {"rh": [(99, S(0.32, -0.36, -0.20)), (105, S(0.20, -0.40, -0.22)), (111, S(0.08, -0.36, -0.28))], "wd": [(99, (24, 66)), (105, (34, 38)), (111, (26, 10))]},
         "lifts": True}

STYLE = Style("higaki", HIGAKI_SPEAR, None, HIGAKI_READY, HIGAKI_IDLE, HIGAKI_GUARD, walk=WALK, run=RUN, arms=0.25, lean=0.7, stalks=True, unwinds=True, knee=KNEE, falls=FALLS)
