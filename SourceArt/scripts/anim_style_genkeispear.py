"""Genkei in the first part, with his plain spear. Nobody else in the castle stands as straight as he does. He has the shaft at the height of his cheek and looks along
it as along a line that he reads, the rear hand on the rear cord and the other one on the front cord. He never bends the back; when he has to be low he kneels."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon

REAR = -0.70                                # the cords lie at the pivot and here: 2.50 from this hand to the point, 0.70 to the silver butt


def genkei_spear(slide=REAR):
    return Weapon("SM_GenkeiSpear_A", 0.0175, 1.800, -1.400, slide=slide, tilt=14)


GENKEI_SPEAR = genkei_spear()

SPEAR_READY = dict(BODY, pel=(-0.02, 0.0, -0.070), pelr=(-38, 1, 0), ch=(-52, 1, 0), hd=(0, 2, 0), fl=(0.20, 0.10, 4, 0, 0), fr=(-0.20, -0.12, -62, 0, 0),
                   rh=S(-0.13, -0.24, -0.02), wd=(6.5, -1.5), lg=1.0, at=0.66, er=30, el=-6)
# As a guard of honour stands: the spear upright beside him, the arm hanging, the butt on the floor.
SPEAR_IDLE = dict(BODY, pel=(0.0, 0.0, -0.020), pelr=(0, 0, 0), ch=(-2, -2, 0), hd=(0, 2, 0), fl=(0.03, 0.10, 14, 0, 0), fr=(-0.02, -0.11, -16, 0, 0),
                  rh=S(0.20, -0.29, -0.44), wd=(20, 88), lg=0.0, lh=S(0.02, 0.26, -0.49), ld=(0, 10), er=4, at=0.66)
# The shaft before him like a door post.
SPEAR_GUARD = dict(SPEAR_READY, pel=(-0.03, 0.0, -0.085), pelr=(-24, 1, 0), ch=(-26, 0, 0), hd=(0, 3, 0), fl=(0.19, 0.12, 4, 0, 0), fr=(-0.21, -0.13, -54, 0, 0),
                   rh=S(0.24, -0.24, -0.30), wd=(40, 68), at=0.52, er=14, el=10)
# He kneels, the back as straight as before, and the butt stands on the floor behind his knee.
SPEAR_BRACE = dict(SPEAR_READY, pel=(-0.10, 0.0, -0.450), pelr=(-26, 2, 0), ch=(-50, 2, 0), hd=(0, 3, 0), fl=(0.30, 0.13, 4, 0, 0), fr=(-0.32, -0.14, -24, 58, 0),
                   rh=S(0.08, -0.355, -0.46), wd=(10, 27), at=0.42, er=10, el=4)
WALK = dict(SPEAR_READY, ch=(-46, 1, 0), rh=S(-0.12, -0.25, -0.06), wd=(6.5, 0))
RUN = dict(SPEAR_READY, ch=(-42, 5, 0), rh=S(-0.08, -0.26, -0.26), wd=(9, 5), at=0.62, er=16, el=0)

KNEE = dict(rh=S(0.31, -0.29, -0.16), wd=(20, 82), lh=S(0.31, 0.21, -0.40))
FALLS = {"back": {"lg": [(0, 0.9), (5, 0.0)], "rh": [(0, S(0.10, -0.36, -0.10)), (6, S(0.16, -0.44, 0.02)), (14, S(0.22, -0.48, 0.05)), (23, S(0.22, -0.50, 0.10)), (32, S(0.12, -0.52, 0.06)), (43, S(0.02, -0.55, -0.115))],
                  "wd": [(0, (0, 10)), (6, (-22, 36)), (14, (-30, 48)), (23, (-22, 36)), (32, (-12, 14)), (43, (-8, 0))]},
         "front": {"lg": [(0, 0.9), (6, 0.0)], "rh": [(0, S(0.16, -0.34, -0.16)), (7, S(0.26, -0.40, -0.18)), (18, S(0.34, -0.46, -0.22)), (27, S(0.38, -0.46, -0.18)), (39, S(0.46, -0.44, -0.07)), (45, S(0.46, -0.44, -0.045))],
                   "wd": [(0, (4, 4)), (7, (4, 16)), (18, (8, 12)), (27, (10, 6)), (39, (10, 1)), (45, (10, 0))]},
         "broken": {"lg": [(0, 0.9), (10, 0.0), (94, 0.0), (106, 0.4), (120, 1.0)]},
         "rises": {"rh": [(99, S(0.32, -0.36, -0.18)), (105, S(0.20, -0.38, -0.18)), (111, S(0.04, -0.34, -0.12))], "wd": [(99, (24, 66)), (105, (30, 38)), (111, (20, 10))]},
         "lifts": True}

STYLE = Style("genkeispear", GENKEI_SPEAR, None, SPEAR_READY, SPEAR_IDLE, SPEAR_GUARD, brace=SPEAR_BRACE, walk=WALK, run=RUN, arms=0.25, lean=0.4, stalks=True, unwinds=True, knee=KNEE, falls=FALLS)
