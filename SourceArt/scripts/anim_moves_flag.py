"""Sakichi's own banner. Rolled up it hangs across his back, the foot at his right hip, the top over his left shoulder. The left hand fetches it from there while
the right one keeps the sword; on the way over his head the cloth falls open, and he rams the pole into the ground half a metre before him, where the rules
have it. Pulled out it goes the same way back. So there is never a banner that nobody has brought, and none that is gone before he has it.

The rolled one and the standing one are two meshes. They change places while the pole flies fastest, foot on foot and hand in hand, and the open one comes out
of the other in a few frames: it is more than twice as long."""
from mathutils import Vector

from anim_bake import Shown
from anim_keys import Clip, sphere as S
from anim_moves import free, move
from anim_moves_talk import SHOULDERS, shoulders
from anim_pose import angles_of, shifted
from anim_rig import Weapon, rotation
from anim_style_katana import KATANA, KATANA_READY as READY

AWAY = 0.50                                          # metres before him: PlaceFor in Banner.cpp
EARTH = 0.25                                         # so deep the pole goes in
TAKEN, HELD = 0.30, 0.55                             # where his hand is on the rolled one: on his back, and on its way to the ground
ROLLED = -0.450                                      # its foot
OPENS, FOLDS = (1.30 / 2.95, 5, -EARTH), (1.30 / 2.95, -4, -EARTH)


def rolled_up(slide):
    return Weapon("SM_BannerRolled_A", 0.0160, 0.850, ROLLED, slide=slide, tilt=6, round=True)


def unrolled(slide, cloth):
    """`cloth`: degrees from his knuckles; measured, so that the cloth of the planted one looks to his right."""
    return Weapon("SM_SakichiBanner_A", 0.0160, 2.700, 0.020, slide=slide - ROLLED - EARTH, tilt=6, round=True, up=cloth)


# On the standing man: where the top points, a side that does not matter, and the pivot. It lies across his back and its top is no higher than his eyes: the
# camera looks past his right shoulder, and a pole that stands up from the left one is a pale bar before the man he fights.
FOOT, UP = Vector((-0.195, -0.185, 0.80)), Vector((0.02, 0.72, 0.69)).normalized()
WORN = (tuple(UP), (-1.0, 0.0, 0.0), tuple(FOOT - UP * ROLLED))


def reach_back(pose, slide):
    """The left hand on the banner that hangs on his back, however he stands."""
    turn = rotation(*pose["ch"])
    point = turn @ (FOOT + UP * (slide - ROLLED) - SHOULDERS)
    return dict(lh=S(*point), ld=angles_of(turn @ UP))


def at_pole(pose, height, ahead=AWAY):
    """The left hand on the pole that stands in the ground."""
    return dict(lh=S(*(Vector((ahead, 0.0, height)) - shoulders(pose))), ld=(0.0, 89.9))


HEIGHT = HELD - ROLLED - EARTH                       # of his hand above the ground, on the pole
# The sword goes out of the way, low at his right side, the point behind him.
ASIDE = dict(rh=S(0.06, -0.40, -0.36), wd=(-108, -22), edge=(0.2, -0.3, -0.9), er=12)
FETCH = dict(READY, pel=(-0.03, 0.02, -0.110), pelr=(14, 3, 0), ch=(26, 4, -4), hd=(0, 4, 0), lg=0.0, el=-30, **ASIDE)
RAM = dict(READY, pel=(0.12, 0.0, -0.270), pelr=(-12, 14, 0), ch=(-26, 30, 4), hd=(0, 4, 0), lg=0.0, el=14, fl=(0.30, 0.19, 10, 0, 0), fr=(-0.12, -0.16, -34, 22, 0), rh=S(0.0, -0.42, -0.33), wd=(-114, -18), edge=(0.2, -0.3, -0.9), er=14)
LIFT = dict(pel=(0.04, 0.0, -0.150), pelr=(4, 2, 0), ch=(4, -4, -2), hd=(0, 0, 0))


@move("flag_plant", "katana", of="player_flag_plant", even=True, off=unrolled(HELD, 3.0),
      shows=[Shown(rolled_up(0.0), None, "spine_03", 0, 6, worn=WORN), Shown(rolled_up(TAKEN), "off", "hand_l", 7, 8, read=7), Shown(rolled_up(TAKEN), "off", "hand_l", 9, 12, read=9, run=TAKEN - HELD),
             Shown(unrolled(HELD, 3.0), "off", "hand_l", 13, 19, read=16, grows=OPENS)])
def flag_plant(c, L):
    c.key(t=0, pose=READY)
    c.key(t=1, lg=0.0)
    c.key(t=3, lh=S(0.02, 0.38, 0.14), ld=(80, 64), el=-16)
    c.key(t=6, pose=dict(FETCH, **reach_back(FETCH, TAKEN)))
    c.key(t=7, pose=dict(FETCH, **reach_back(FETCH, TAKEN)))
    c.key(t=10, pel=(-0.01, 0.01, -0.095), pelr=(12, 0, 0), ch=(19, -4, -3), lh=S(0.08, 0.44, 0.28), ld=(-50, 74), el=-20)
    c.key(t=13, el=-4, lh=S(0.38, 0.32, 0.30), ld=(-50, 80), **LIFT)
    c.key(t=17, pel=(0.09, 0.0, -0.200), pelr=(-6, 9, 0), ch=(-14, 20, 2), hd=(0, 3, 0))
    c.key(t=17, **at_pole(RAM, HEIGHT + 0.30))
    c.key(t=20, pose=dict(RAM, **at_pole(RAM, HEIGHT)))
    c.key(t=21, pose=dict(RAM, **at_pole(RAM, HEIGHT)))
    c.key(t=26, pel=(0.05, 0.0, -0.180), pelr=(0, 9, 0), ch=(-8, 18, 1), hd=(0, 4, 0), lh=S(0.36, 0.12, -0.14), ld=(10, 70), lg=0.0, rh=S(0.12, -0.34, -0.30), wd=(-60, 4), er=8, el=4)
    c.key(t=5, fl=READY["fl"], fr=READY["fr"])
    c.step("l", 7, 18, (0.30, 0.19, 10), lift=0.10, out=30)
    c.key(t=26, fl=(0.30, 0.19, 10, 0, 0), fr=(-0.12, -0.16, -34, 10, 0))
    c.step("r", 8, 14, (-0.12, -0.16, -34), lift=0.055, out=18, land=16)


@move("flag_pull", "katana", of="player_flag_pull", even=True, off=unrolled(HELD, -57.0),
      shows=[Shown(unrolled(HELD, -57.0), "off", "hand_l", 12, 16, read=12, grows=FOLDS), Shown(rolled_up(HELD), "off", "hand_l", 17, None, read=17)])
def flag_pull(c, L):
    low = dict(RAM, pel=(0.10, 0.0, -0.250), fl=READY["fl"], fr=(0.22, -0.14, -4, 0, 0), pelr=(-4, 14, 0), ch=(-16, 30, 3))
    c.key(t=0, pose=READY)
    c.key(t=2, lg=0.0, lh=S(0.38, 0.10, -0.18), ld=(20, 70))
    c.key(t=6, pose=dict(low, **at_pole(low, HEIGHT)))
    deep = dict(low, pel=(0.12, 0.0, -0.275), ch=(-18, 32, 3))
    c.key(t=11, pose=dict(deep, **at_pole(deep, HEIGHT)))
    c.key(t=12, pose=dict(low, **at_pole(low, HEIGHT)))
    c.key(t=15, pel=(0.02, 0.0, -0.130), pelr=(5, 4, 0), ch=(10, 2, -1), hd=(0, 2, 0), lh=S(0.30, 0.31, 0.16), ld=(-40, 82), el=2)
    c.key(t=18, pel=(-0.02, 0.01, -0.095), pelr=(10, 3, 0), ch=(22, 1, -3), hd=(0, 4, 0), lh=S(0.02, 0.37, 0.26), ld=(-5, 68), el=-8, **ASIDE)
    c.key(t=0, fl=READY["fl"], fr=READY["fr"])
    c.key(t=18, fl=READY["fl"], fr=READY["fr"])


@free
def flag_drop():
    """The pole has gone down, and with it something of his: he jerks round to where it stood, loses a step, and has the sword up again."""
    c = Clip("flag_drop", "katana", frames=40)
    c.key(t=0, pose=READY)
    c.key(t=5, pose=dict(shifted(READY, pel=(-0.05, 0.02, -0.03), pelr=(6, -4, 2), ch=(12, -14, 5), hd=(6, 14, 8)), lg=0.0, lh=S(0.26, 0.26, 0.0), ld=(30, 50), rh=S(0.31, -0.24, -0.20), wd=(-30, 20)))
    c.key(t=13, pel=(-0.13, 0.03, -0.165), pelr=(4, 8, 2), ch=(8, 22, 5), hd=(4, 26, 6), rh=S(0.26, -0.26, -0.30), wd=(-34, -8), lh=S(0.30, 0.22, -0.22), ld=(20, 20))
    c.key(t=21, pel=(-0.12, 0.02, -0.150), pelr=(5, 8, 1), ch=(6, 18, 3), hd=(2, 6, 2), rh=S(0.28, -0.18, -0.30), wd=(-20, 4), lh=S(0.30, 0.10, -0.26), ld=(10, 30))
    c.key(t=30, lg=1.0)
    c.key(t=24, lg=0.0)
    c.key(t=40, pose=READY)
    c.key(t=3, fl=READY["fl"], fr=READY["fr"])
    c.step("l", 3, 11, (-0.44, 0.15, 40), lift=0.05, out=20)
    c.step("r", 11, 18, (0.06, -0.12, -8), lift=0.02, out=14)
    c.step("l", 22, 29, READY["fl"][:3], lift=0.04, out=26)
    c.step("r", 30, 37, READY["fr"][:3], lift=0.03, out=16)
    return c
