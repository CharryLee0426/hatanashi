"""The monk's naginata, 2.35 m with half a metre of blade. The right hand is before the left one and the right foot before the left one, as with a
sword: none of the soldiers with their spears stands like that. When he swings it the shaft runs out through the right hand until both are at the butt."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon

# From the front hand it is 1.77 to the point and 0.58 to the end of the butt cap; the rear one lies 0.44 behind it.
NAGINATA = Weapon("SM_Naginata_A", 0.0165, 1.350, -1.000, slide=-0.42, tilt=14)
# Both hands at the butt: 2.19 to the point.
LONG = Weapon("SM_Naginata_A", 0.0165, 1.350, -1.000, slide=-0.84, tilt=14)
RUNS = 0.42                                 # metres that it runs from the one to the other

NAG_READY = dict(BODY, pel=(-0.02, 0.0, -0.125), pelr=(28, 5, 0), ch=(30, 11, 0), hd=(0, 4, 0), fl=(-0.25, 0.14, 52, 0, 0), fr=(0.25, -0.12, -4, 0, 0),
                 rh=S(0.50, 0.0, -0.18), wd=(-18, 23), edge=(0.45, 0.0, -0.89), lg=1.0, at=-0.44)
# At rest it lies on his shoulder like the pole of somebody who has come a long way.
NAG_IDLE = dict(BODY, pel=(0.0, -0.01, -0.045), pelr=(-6, 2, 1), ch=(-8, 4, -1), fl=(-0.05, 0.13, 24, 0, 0), fr=(0.05, -0.13, -14, 0, 0),
                rh=S(0.27, -0.21, -0.27), wd=(6, 124), edge=(-0.88, 0.0, -0.47), lg=0.0, lh=S(0.05, 0.28, -0.46), ld=(0, 10), at=-0.44)
# The shaft stands across before him, the blade above his right shoulder.
NAG_GUARD = dict(NAG_READY, pel=(-0.04, 0.0, -0.160), pelr=(22, 4, 0), ch=(20, 6, 0), fl=(-0.26, 0.15, 48, 0, 0), fr=(0.26, -0.14, -4, 0, 0),
                 rh=S(0.36, -0.17, -0.06), wd=(-72, 46), edge=(0.92, 0.30, -0.10), at=-0.46, er=10, el=10)
WALK = dict(NAG_READY, rh=S(0.48, -0.02, -0.12), wd=(-22, 32))
RUN = dict(NAG_READY, rh=S(0.47, -0.06, -0.08), wd=(-30, 36))

# On one knee he leans on it like the old man that he is: the cap stands on the ground before him.
KNEE = dict(rh=S(0.35, -0.29, -0.24), wd=(8, 79), edge=(0.98, 0.0, -0.2), lh=S(0.31, 0.21, -0.40))
# The shaft never goes through him on his way down: it stays before him or beside him, and lands away from him.
FALLS = {"back": {"rh": [(0, S(0.46, -0.20, 0.00)), (6, S(0.42, -0.36, 0.04)), (14, S(0.36, -0.44, 0.04)), (23, S(0.26, -0.50, 0.12)), (32, S(0.08, -0.54, 0.08)), (43, S(-0.05, -0.55, -0.115))],
                  "wd": [(0, (-30, 44)), (6, (-74, 50)), (14, (-112, 44)), (23, (-140, 28)), (32, (-156, 9)), (43, (-164, -1))]},
         "front": {"rh": [(0, S(0.48, -0.16, -0.06)), (7, S(0.46, -0.28, -0.12)), (18, S(0.40, -0.38, -0.22)), (27, S(0.42, -0.40, -0.18)), (39, S(0.50, -0.36, -0.07)), (45, S(0.50, -0.36, -0.045))],
                   "wd": [(0, (-34, 34)), (7, (-62, 28)), (18, (-80, 14)), (27, (-88, 7)), (39, (-95, 1)), (45, (-97, -1))]},
         # Down on his knee and up again the end of the shaft goes past the outside of his right thigh.
         "rises": {"rh": [(11, S(0.42, -0.38, -0.10)), (100, S(0.39, -0.36, -0.18)), (106, S(0.44, -0.32, -0.10))],
                   "wd": [(11, (22, 62)), (100, (24, 66)), (106, (14, 50))]},
         "lifts": True}

STYLE = Style("naginata", NAGINATA, None, NAG_READY, NAG_IDLE, NAG_GUARD, walk=WALK, run=RUN, arms=0.30, lean=1.0, stalks=True, unwinds=True, knee=KNEE, falls=FALLS)
