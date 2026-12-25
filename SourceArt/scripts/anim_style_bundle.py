"""A wall of bamboo as tall as a man, carried by its handle before the left shoulder. It weighs more than twenty kilos: its foot never
leaves the ground for long, and he goes where it lets him. In the right hand a bamboo spear, cut short to reach past its edge."""
import math

from mathutils import Vector

from anim_keys import sphere as S
from anim_pose import BODY, Style, angles_of
from anim_rig import Weapon, rotation

# The mesh's X is the upright handle, its pivot the grip 1.05 m above the foot; the bamboo is before it, along -Z.
BUNDLE = Weapon("SM_BambooBundle_A", 0.0175, 0.650, -1.050, tilt=6, left=-28.0)
FOOT, REAR, FRONT = 1.05, 0.06, 0.52     # from the grip down to the foot; from the handle to the near and to the far side of the bamboo
SHORT = Weapon("SM_BambooSpear_A", 0.0140, 1.300, -0.950, slide=-0.20, tilt=8, scale=0.62)


def stood(f, l, tilt=8.0, yaw=0.0, side=0.0, up=0.0):
    """The bundle on the ground: (f, l) is where the near edge of its foot stands, `tilt` how far the top leans towards him, `side` to his
    left, `yaw` where it faces."""
    turn = rotation(yaw, -tilt, -side)
    along, ahead = turn @ Vector((0, 0, 1)), turn @ Vector((1, 0, 0))
    edge = REAR if tilt >= 0 else FRONT                                     # it stands on the near edge, or on the far one
    grip = Vector((f, l, up)) + along * FOOT - ahead * REAR
    low = (Vector((f, l, up)) + ahead * (edge - REAR)).z + (0.23 * abs(math.sin(math.radians(side))))
    return dict(ob=(grip.x, grip.y, grip.z + max(up - low, 0.0) + 0.23 * abs(math.sin(math.radians(side)))), od=angles_of(along, (180.0, 90.0)), oe=tuple(ahead))


BUNDLE_READY = dict(BODY, pel=(-0.10, -0.06, -0.130), pelr=(-22, 8, 0), ch=(-32, 15, 2), hd=(3, 4, 2), fl=(0.12, 0.10, 2, 0, 0), fr=(-0.32, -0.19, -48, 0, 0),
                    rh=S(0.02, -0.32, -0.30), wd=(4, 8), edge=None, lh=S(0.40, 0.14, -0.10), ld=(180, 80), lg=1.0, at=0.0, er=6, el=16, **stood(0.44, 0.07, 9.0))
# He lets the ground carry it and rests on it.
BUNDLE_IDLE = dict(BUNDLE_READY, pel=(-0.02, -0.05, -0.055), pelr=(-10, 3, 2), ch=(-12, 5, 2), hd=(6, 3, -2), fl=(0.02, 0.10, 10, 0, 0), fr=(-0.10, -0.15, -30, 0, 0),
                   rh=S(0.08, -0.27, -0.44), wd=(14, -28), el=20, **stood(0.46, 0.07, 3.0))
BUNDLE_GUARD = dict(BUNDLE_READY, pel=(-0.08, -0.05, -0.190), pelr=(-26, 11, 0), ch=(-36, 20, 2), hd=(4, 5, 2), fl=(0.14, 0.11, 2, 0, 0), fr=(-0.38, -0.19, -50, 14, 0),
                    rh=S(0.00, -0.31, -0.24), wd=(6, 4), el=20, **stood(0.42, 0.05, 6.0))


def drag(pose, a, kind):
    """It does not walk with him: with every step he heaves it on a hand's breadth, and the foot scrapes after."""
    heave = math.sin(2 * a - 0.9)
    share, ahead, tilt = (1.0, 0.46, 9.0) if kind == "walk" else (1.5, 0.565, 4.0)
    return stood(ahead + 0.018 * share * heave, 0.07 + 0.012 * math.sin(a), tilt + share * 1.8 * math.sin(2 * a), 1.6 * share * math.sin(a), 0.0, 0.012 * share * max(heave, 0.0))


STYLE = Style("bundle", SHORT, None, BUNDLE_READY, BUNDLE_IDLE, BUNDLE_GUARD, thing=BUNDLE, walk=BUNDLE_READY, arms=0.12, lean=1.4, stalks=False, unwinds=True, drag=drag,
              own=("stagger_front", "stagger_back", "broken", "death_back", "death_front"))
