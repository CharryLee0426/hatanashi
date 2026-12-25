"""A matchlock in both hands: 1.35 m, four to five kilos, and no stock to put to the shoulder. The butt goes to the cheek."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon

# The pivot is the small of the stock, where the right hand holds it; the butt ends 0.27 m behind it and the muzzle 1.08 m before it.
TEPPO = Weapon("SM_Teppo_A", 0.0185, 1.080, -0.270, tilt=24, level=True, turn=52.0, left=-72.0, fore=0.0230, out_left=0.004)
MUZZLE = 1.08                        # and 0.04 above the line through the pivot
TUBE = Weapon("SM_Hayago_A", 0.0110, 0.050, -0.045, round=True)

# On the way: the butt low at the right hip, the muzzle up and ahead of the left shoulder. It is carried, not aimed.
GUN_READY = dict(BODY, pel=(-0.015, 0.0, -0.100), pelr=(-26, 4, 0), ch=(-30, 9, 0), hd=(0, 3, 0), fl=(0.21, 0.11, 4, 0, 0), fr=(-0.20, -0.12, -50, 0, 0),
                 rh=S(0.07, -0.24, -0.36), wd=(20, 33), edge=(0.5, 0, -1), lg=1.0, at=0.40)
# At rest it lies on the right shoulder, outside the armour's strap and the rim of the hat (0.20 m round the head), the muzzle back and a
# little outwards, the lock turned up out of the wet, the right hand under the butt. Measured on his own body: anim_body.py SK_musketeer.
GUN_IDLE = dict(BODY, pel=(0.0, -0.012, -0.040), pelr=(-5, 2, 1), ch=(-6, 3, -1), fl=(0.05, 0.12, 12, 0, 0), fr=(-0.05, -0.115, -24, 0, 0),
                rh=S(0.215, -0.265, -0.205), wd=(-172, 48), edge=(1, 0.1, 0.6), lg=0.0, at=0.40, lh=S(0.05, 0.27, -0.47), ld=(0, 10))
GUN_GUARD = dict(GUN_READY, pel=(-0.045, 0.0, -0.150), pelr=(-14, 3, 0), ch=(-12, 3, 0), hd=(0, 5, 0), fl=(0.22, 0.13, 6, 0, 0), fr=(-0.24, -0.13, -46, 0, 0),
                 rh=S(0.30, -0.27, -0.10), wd=(76, 24), edge=(1, 0, -0.2), at=0.42, er=12, el=8)
GUN_WALK = dict(GUN_READY, ch=(-20, 6, 0), rh=S(0.17, -0.21, -0.34), wd=(58, 50))
# In a leap his thigh comes up to where the butt is carried: he takes the gun before his chest.
GUN_LEAP = dict(rh=S(0.17, -0.25, -0.24), wd=(38, 36), at=0.40)
GUN_RUN = dict(GUN_READY, ch=(-24, 10, 0), rh=S(0.10, -0.25, -0.33), wd=(44, 34))

STYLE = Style("gun", TEPPO, None, GUN_READY, GUN_IDLE, GUN_GUARD, walk=GUN_WALK, run=GUN_RUN, arms=0.30, stalks=False, unwinds=True, leap=GUN_LEAP)
