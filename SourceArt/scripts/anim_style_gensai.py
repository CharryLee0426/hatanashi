"""The gun master. He stands as straight as a measuring rod, the left hand in the small of his back, and the iron ramrod is all he needs for
teaching. A short gun in the sash, the hand cannon on his back; he looks past people, at the line."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon

RAMROD = Weapon("SM_Ramrod_A", 0.0130, 0.965, -0.205, tilt=14, round=True)
# The pivots are where the right hand holds them. The left one takes the pistol by the same place.
PISTOL = Weapon("SM_Tanzutsu_A", 0.0190, 0.360, -0.100, tilt=26, level=True, turn=40.0, left=-40.0)
CANNON = Weapon("SM_Ozutsu_A", 0.0260, 0.720, -0.260, tilt=24, level=True, turn=52.0, left=-70.0, fore=0.036, out_left=0.012)
BORE = 0.055                          # of the cannon, above the line through its pivot

# On the body: (weapon, bone, where +X points, where -Z faces, pivot on the standing man).
SASH = (PISTOL, "pelvis", (0.16, -0.92, -0.34), (0.30, 0.0, -0.95), (0.160, 0.130, 1.000))
BACK = (CANNON, "spine_03", (0.02, 0.42, 0.90), (1.0, 0.0, 0.05), (-0.185, -0.075, 1.020))

GENSAI_READY = dict(BODY, pel=(0.0, -0.005, -0.055), pelr=(-14, 1, 0), ch=(-18, -1, 0), hd=(0, 1, 0), fl=(0.13, 0.095, 6, 0, 0), fr=(-0.12, -0.11, -42, 0, 0),
                    rh=S(0.17, -0.27, -0.36), wd=(12, -20), lh=S(-0.17, 0.10, -0.46), ld=(-95, 6), el=26, lo=0.4)
GENSAI_IDLE = dict(BODY, pel=(0.0, 0.0, -0.030), pelr=(-2, 0, 0), ch=(-3, -1, 0), hd=(0, 3, 0), fl=(0.02, 0.105, 14, 0, 0), fr=(-0.02, -0.105, -16, 0, 0),
                   rh=S(0.10, -0.29, -0.42), wd=(20, 68), lh=S(-0.17, 0.10, -0.47), ld=(-95, 6), el=26, lo=0.4)
GENSAI_GUARD = dict(GENSAI_READY, pel=(-0.05, 0.0, -0.120), pelr=(-20, 2, 0), ch=(-22, 2, 0), hd=(0, 3, 0), fl=(0.19, 0.12, 4, 0, 0), fr=(-0.23, -0.12, -48, 0, 0),
                    rh=S(0.30, -0.26, 0.06), wd=(74, 22), lh=S(0.30, 0.20, 0.10), ld=(-90, 10), lg=1.0, at=0.52, er=16, el=8, lo=0.0)
WALK = dict(GENSAI_READY, ch=(-8, 0, 0), rh=S(0.12, -0.27, -0.42), wd=(6, -28))
RUN = dict(GENSAI_READY, ch=(-8, 6, 0), rh=S(0.12, -0.28, -0.30), wd=(10, 30), lh=S(0.12, 0.30, -0.32), ld=(-10, 30), el=0, lo=0.1)

STYLE = Style("gensai", RAMROD, None, GENSAI_READY, GENSAI_IDLE, GENSAI_GUARD, walk=WALK, run=RUN, arms=0.35, lean=0.5, stalks=False, unwinds=True, worn=(SASH, BACK))
