"""Genkei with the spear, the first part. He is past fifty, and he has never in his life made a movement that he did not mean. So nothing here is thrown: the back
stays straight, the point stays on the line, and only the legs say how much is behind it. That is what sets him apart from Gonzo, who heaves, and from Higaki, who
leans on his weight.

What has to be read, at four metres and at twelve:
  genkei_brace     the shaft stands upright, its silver butt strikes the floor; then he kneels behind it, and the point looks at you: no way in from the front
  genkei_thrust_1  along the line of his cheek, at the throat
  genkei_thrust_2  the same line, drawn to the hip, at the belly
  genkei_thrust_3  side-on, the foot in the air, the shaft over the shoulder: the long one, with one hand. After it he is as long as he can be, and open
  genkei_charge    the shaft runs back through his hands until only the point is before him; he goes low for the first time, and that is the sign
  genkei_open      the spear knocked up and away, nothing before the chest
"""
import math

from mathutils import Vector

from anim_keys import Clip, sphere as S
from anim_bake import Shown
from anim_moves import free, move, run_down, upper
from anim_pose import angles_of, moved, shifted, shoulders
from anim_rig import direction, smooth
from anim_style_genkeispear import GENKEI_SPEAR as SPEAR, REAR, SPEAR_BRACE as KNEELS, SPEAR_IDLE as IDLE, SPEAR_READY as READY, genkei_spear

TIP = ("main", SPEAR.tip, 0.0)


def grip_of(pose):
    return shoulders(pose) + direction(*pose["rh"][:2]) * pose["rh"][2]


def held_at(pose, spot, far=0.585):
    """The same pose with the right hand at this place of the room, as near as the arm lets it."""
    v = Vector(spot) - shoulders(pose)
    v.length = min(v.length, far)
    return dict(pose, rh=angles_of(v, pose["rh"][:2]) + (v.length,))


# --- He braces ------------------------------------------------------------------------------------------------------------------------------------

# The butt on the floor a foot before the right one, the shaft plumb. The right hand slides nowhere: it is where the rear cord is, 0.70 above the silver.
STRIKES = dict(READY, pel=(0.0, 0.0, -0.075), pelr=(-14, 1, 0), ch=(-12, 6, -3), hd=(0, 2, 0), rh=S(0.24, -0.28, -0.535), wd=(0, 88), at=0.58, er=2, el=8)


@move("genkei_brace", "genkeispear", lead=0.0)
def brace(c, L):
    """The butt strikes the floor on the ninth tick, and everybody has heard it. Then the knee goes down behind the shaft, and the point comes to look at you."""
    r = READY
    c.key(t=0, pose=r)
    c.key(t=5, **upper(dict(STRIKES, pel=(0.0, 0, -0.045), pelr=(-20, 1, 0), ch=(-24, 4, -1), rh=S(0.17, -0.27, -0.32), wd=(5, 62))))
    c.key(t=9, **upper(STRIKES))
    c.key(t=12, **upper(shifted(STRIKES, pel=(0, 0, 0.004))))
    c.key(t=18, pel=(-0.05, 0, -0.28), pelr=(-24, 3, 0), ch=(-34, 4, 0), hd=(0, 3, 0), rh=S(0.17, -0.40, -0.42), wd=(12, 58), at=0.48, er=8, el=6)
    c.key(t=26, **upper(shifted(KNEELS, pel=(0, 0, -0.008), wd=(0, -1.5))))
    c.key(w=1.0, **upper(KNEELS))
    n = 6
    for i in range(1, n + 1):                                         # he breathes, and the point does not
        lift = 1.0 if i % 2 else 0.0
        c.key(a=i / n, **upper(shifted(KNEELS, pel=(0, 0, 0.004 * lift), ch=(0.4 * lift, -1.2 * lift, 0))))
    c.key(r=0.45, pel=(-0.05, 0, -0.24), pelr=(-30, 3, 0), ch=(-46, 4, 0), hd=(0, 3, 0), rh=S(0.06, -0.30, -0.26), wd=(8, 24), at=0.60, er=18, el=0)
    c.key(r=1.0, pose=r)
    c.key(t=9, fl=r["fl"], fr=r["fr"])
    c.step("l", 10, 18, KNEELS["fl"][:3], lift=0.035)
    c.key(t=11, fr=r["fr"][:3] + (14, 0.0))
    c.key(t=18, fr=(-0.27, -0.13, -40, 34, 0.02))
    c.key(t=24, fr=KNEELS["fr"])
    c.key(a=1.0, fr=KNEELS["fr"], fl=KNEELS["fl"])
    c.key(r=0.30, fr=(-0.29, -0.14, -40, 34, 0.0), fl=KNEELS["fl"])
    c.step("r", dict(r=0.32), dict(r=0.62), r["fr"][:3], lift=0.025)
    c.step("l", dict(r=0.64), dict(r=0.94), r["fl"][:3], lift=0.03)


# --- Three thrusts --------------------------------------------------------------------------------------------------------------------------------

# Between two of them: a step nearer, the shaft drawn half, still on the line.
FIRST = dict(READY, pel=(0.16, 0.0, -0.095), pelr=(-36, 2, 0), ch=(-46, 2, 0), hd=(0, 2, 0), fl=(0.46, 0.10, 4, 0, 0), fr=(-0.10, -0.12, -58, 0, 0), rh=S(-0.02, -0.25, -0.04), wd=(6, -2), at=0.56, er=24, el=-4)
SECOND = dict(FIRST, pel=(0.22, 0.0, -0.110), fl=(0.54, 0.10, 4, 0, 0), fr=(-0.02, -0.12, -58, 0, 0), rh=S(0.0, -0.25, -0.14), wd=(6, 1))


@move("genkei_thrust_1", "genkeispear", strikes=TIP)
def thrust_1(c, L):
    """The rear hand goes up over his ear, the point sinks to your belt, and he sinks a little behind it: that can be read from in front, where a shaft that is only drawn back
    is a dot that stays a dot. There it stays, and then it goes along the line of his cheek."""
    r = READY
    c.key(w=0, pose=r)
    drawn = dict(READY, pel=(-0.12, 0.0, -0.135), pelr=(-48, 0, 0), ch=(-68, -3, 0), hd=(0, 4, 0), rh=S(-0.27, -0.27, 0.27), wd=(6, -13), at=0.74, er=62, el=-4)
    c.key(w=0.18, pel=(-0.06, 0, -0.090), rh=S(-0.21, -0.29, 0.15), wd=(6, -6), at=0.70, er=48)
    c.key(w=0.35, **upper(drawn))
    c.key(w=0.76, **upper(shifted(drawn, pel=(-0.015, 0, -0.006), rh=(0, 0, 0.010))))
    c.key(a=0.0, pel=(0.30, 0, -0.105), pelr=(-32, 4, 0), ch=(-44, 5, 0), hd=(0, 2, 0), rh=S(0.24, -0.23, -0.02), wd=(6.5, -2.5), at=0.36, er=20, el=0)
    c.key(a=0.5, pel=(0.52, 0, -0.125), pelr=(-26, 6, 0), ch=(-34, 8, 0), rh=S(0.415, -0.225, -0.03), wd=(6.5, -2.5), at=0.17, er=8, el=4)          # the chest stays side-on, or he would have the butt in his ribs
    c.key(a=1.0, pel=(0.52, 0, -0.130), pelr=(-25, 6, 0), ch=(-32, 8, 0), rh=S(0.415, -0.225, -0.03), wd=(6.5, -2.5), at=0.17)
    c.key(r=1.0, pose=FIRST)
    c.step("l", dict(w=0.70), dict(a=0.30), (0.68, 0.10, 2), lift=0.045)
    c.key(w=0.90, fr=r["fr"])
    c.key(a=0.5, fr=r["fr"][:3] + (30, 0.0))
    c.step("r", dict(a=1.0), dict(r=0.80), FIRST["fr"][:3], lift=0.015, out=26)
    c.key(r=0.15, fl=(0.68, 0.10, 2, 0, 0))
    c.step("l", dict(r=0.40), dict(r=0.95), FIRST["fl"][:3], lift=0.02, out=4, land=-4)


@move("genkei_thrust_2", "genkeispear", strikes=TIP)
def thrust_2(c, L):
    """The same line a forearm lower: the hand falls to the hip while everybody still looks at the point."""
    c.key(w=0, pose=FIRST)
    drawn = dict(FIRST, pel=(0.05, 0.0, -0.170), pelr=(-50, 2, 0), ch=(-66, 3, 2), hd=(0, 3, 0), rh=S(-0.26, -0.28, -0.32), wd=(7, 5), at=0.78, er=8, el=6)
    c.key(w=0.52, **upper(drawn))
    c.key(w=0.74, **upper(shifted(drawn, pel=(-0.012, 0, -0.005))))
    c.key(a=0.0, pel=(0.36, 0, -0.185), pelr=(-32, 6, 0), ch=(-44, 8, 0), hd=(0, 3, 0), rh=S(0.20, -0.25, -0.24), wd=(6.5, 3), at=0.38, er=6, el=4)
    c.key(a=0.5, pel=(0.59, 0, -0.200), pelr=(-26, 8, 0), ch=(-34, 12, 0), rh=S(0.40, -0.24, -0.20), wd=(6.5, 2.5), at=0.17, er=4)
    c.key(a=1.0, pel=(0.59, 0, -0.205), pelr=(-25, 8, 0), ch=(-32, 12, 0), rh=S(0.40, -0.24, -0.20), wd=(6.5, 2.5), at=0.17)
    c.key(r=1.0, pose=SECOND)
    c.step("l", dict(w=0.62), dict(a=0.30), (0.82, 0.10, 2), lift=0.045)
    c.key(w=0.90, fr=FIRST["fr"])
    c.key(a=0.5, fr=FIRST["fr"][:3] + (28, 0.0))
    c.step("r", dict(a=1.0), dict(r=0.80), SECOND["fr"][:3], lift=0.015, out=26)
    c.key(r=0.15, fl=(0.82, 0.10, 2, 0, 0))
    c.step("l", dict(r=0.40), dict(r=0.95), SECOND["fl"][:3], lift=0.02, out=4, land=-4)


# As long as he can be: one hand on the rear cord, the other thrown back, the point where it was meant to be.
REACHED = dict(READY, pel=(0.45, 0.0, -0.235), pelr=(8, 6, 0), ch=(14, 10, 0), hd=(0, 3, 0), fl=(0.86, 0.10, 2, 0, 0), fr=(-0.12, -0.12, -52, 34, 0), rh=S(0.57, -0.19, 0.0), wd=(5, -2), lg=0.0, at=0.30, lh=S(-0.32, 0.36, 0.02), ld=(150, 10), er=0, el=0, lo=0.3)


@move("genkei_thrust_3", "genkeispear", strikes=TIP, home=dict(r=0.52))
def thrust_3(c, L):
    """The long one. He turns side-on, the front knee comes up, the shaft lies over his shoulder; then one step, and the front hand lets it go. He stays there
    for as long as one draws breath, as if to see whether it was written well."""
    c.key(w=0, pose=SECOND)
    coil = dict(SECOND, pel=(0.02, 0.0, -0.065), pelr=(-62, -2, 0), ch=(-88, -4, 0), hd=(0, 2, 0), rh=S(-0.42, -0.14, 0.09), wd=(3, -4), at=0.86, er=42, el=-10)
    c.key(w=0.48, **upper(coil))
    c.key(w=0.74, **upper(shifted(coil, pel=(-0.015, 0, 0.010), rh=(0, 0, 0.0))))
    c.key(a=0.0, pel=(0.31, 0, -0.170), pelr=(-22, 4, 0), ch=(-34, 7, 0), hd=(0, 3, 0), rh=S(0.28, -0.23, 0.0), wd=(5, -3), lg=1.0, at=0.40, er=18, el=0)
    c.key(a=0.25, lg=0.3)
    c.key(a=0.5, pel=(0.44, 0, -0.225), pelr=(4, 6, 0), ch=(6, 9, 0), rh=S(0.565, -0.20, 0.0), wd=(5, -2), lg=0.0, at=0.30, er=6, lh=S(0.20, 0.40, -0.02), ld=(70, 10), lo=0.6)
    c.key(a=1.0, **upper(dict(REACHED, lh=S(-0.10, 0.48, 0.0), ld=(120, 10))))
    c.key(r=0.08, **upper(REACHED))
    c.key(r=0.32, **upper(shifted(REACHED, pel=(-0.01, 0, 0.004), ch=(-1, -2, 0))))
    c.key(r=0.46, lh=S(0.20, 0.42, -0.04), ld=(60, 10), lg=0.0, at=0.42)
    c.key(r=0.52, pel=(0.30, 0, -0.170), pelr=(-20, 5, 0), ch=(-28, 7, 0), hd=(0, 2, 0), rh=S(0.30, -0.22, -0.06), wd=(5, 0), lg=0.0, er=14)
    c.key(r=0.62, lg=1.0, at=0.44)
    c.key(r=0.78, pel=(0.08, 0, -0.110), pelr=(-32, 2, 0), ch=(-44, 2, 0), rh=S(0.0, -0.23, -0.05), wd=(6, 0), at=0.58, er=26, el=-4, lg=1.0)
    c.key(r=1.0, pose=READY)
    f = SECOND["fl"]
    c.key(w=0.30, fl=f)
    c.key(w=0.52, fl=(f[0] - 0.04, f[1], f[2], 16, 0.16))
    c.key(w=0.78, fl=(f[0] - 0.02, f[1], f[2], 10, 0.19))
    c.key(w=0.94, fl=(0.70, 0.10, 2, -8, 0.10))
    c.key(a=0.20, fl=(0.86, 0.10, 2, -6, 0.0))
    c.key(a=0.6, fl=REACHED["fl"])
    c.key(w=0.88, fr=SECOND["fr"])
    c.key(a=0.6, fr=SECOND["fr"][:3] + (34, 0.0))
    c.step("r", dict(a=0.7), dict(r=0.10), REACHED["fr"][:3], lift=0.022, out=34, land=34)
    c.key(r=0.11, fr=REACHED["fr"])
    c.key(r=0.44, fr=REACHED["fr"], fl=REACHED["fl"])
    c.step("l", dict(r=0.50), dict(r=0.74), READY["fl"][:3], lift=0.03, out=-8, land=10)
    c.key(r=0.62, fr=REACHED["fr"][:3] + (10, 0.0))
    c.step("r", dict(r=0.74), dict(r=0.94), READY["fr"][:3], lift=0.040, out=16)


# --- The point is in the wood ------------------------------------------------------------------------------------------------------------------------

# However near the post was: the game keeps the point where it went in, for as long as PULLS, and lets the shaft run through his hands for what is too much of it (HataFighterCaught.cpp). So these
# clips only have to say where his hands are, and that they are there from the first frame on: three of them, one for each way in which he may have come there.
PULLS = 140
AFTER_TWO = dict(READY, pel=(0.555, 0.0, -0.168), pelr=(-25, 7, 0), ch=(-32, 10, 0), hd=(0, 3, 0), fl=(0.75, 0.10, 2, 0, 0), fr=(-0.06, -0.12, -58, 28, 0), rh=S(0.408, -0.232, -0.115), wd=(6.5, 0), at=0.17, er=6, el=3)


def wrenches(c, begins, near, spot, low=False):
    """Gonzo heaves at such a thing with his whole back. He looks at it. He sets his feet, turns the shaft a little to the left and a little to the right, as one draws a nail, and in the
    end it comes with one pull. It takes him just as long."""
    p0, turn, chest = near["pel"], near["pelr"], near["ch"]

    def at(t, spin=0.0, back=0.0, lean=0.0, **more):
        p = dict(near, pel=(p0[0] - back, p0[1], p0[2] - 0.25 * back), pelr=(turn[0] - spin * 0.4, turn[1], 0), ch=(chest[0] - spin, chest[1] - lean, 0), er=near["er"] - spin, el=near["el"] + spin)
        p.update(more)
        c.key(t=t, **upper(held_at(p, spot)))
    c.key(t=0, pose=begins)
    at(37, hd=(0, near["hd"][1] + 3, 0))
    at(50, hd=(0, near["hd"][1] + 1, 0))
    for k, (start, more) in enumerate(((56, 8), (80, 11), (104, 13))):
        at(start + 6, spin=more, back=0.03 + 0.02 * k, lean=2)
        at(start + 14, spin=-more, back=0.03 + 0.03 * k, lean=4)
        at(start + 20, back=0.01 + 0.01 * k)
    at(130, back=-0.02, lean=-5)
    at(PULLS, spin=4.0, back=0.09, lean=5)
    c.key(t=c.frames, pose=READY)
    if not low:
        c.key(t=147, pel=(0.22, 0, -0.130), pelr=(-38, 1, 0), ch=(-56, -3, 0), hd=(0, 3, 0), rh=S(-0.18, -0.24, 0.0), wd=(6, 1), lg=1.0, at=0.70, er=34, el=-6)
        c.key(t=PULLS - 1, fr=near["fr"], fl=near["fl"])
        c.step("r", PULLS, 148, READY["fr"][:3], lift=0.03)
        c.step("l", 149, 161, READY["fl"][:3], lift=0.035, out=-6, land=10)


@move("genkei_stuck", "genkeispear", lead=0.0)
def stuck(c, L):
    """After the long one: he has the shaft in one hand, and takes hold of it with the other."""
    spot = grip_of(REACHED)
    near = dict(REACHED, pel=(0.66, 0.10, -0.120), pelr=(-22, 3, 0), ch=(-34, 5, 0), hd=(0, 6, 0), fr=(0.20, -0.15, -52, 0, 0), wd=REACHED["wd"], lg=1.0, at=0.13, er=58, el=4)
    wrenches(c, REACHED, near, spot)
    c.key(t=10, **upper(held_at(dict(REACHED, pel=(0.43, 0, -0.228), ch=(10, 8, 0)), spot)))
    c.key(t=22, **upper(held_at(dict(REACHED, pel=(0.50, 0, -0.170), pelr=(-6, 4, 0), ch=(-10, 6, 0), hd=(0, 5, 0), lh=S(0.12, 0.38, -0.16), ld=(50, 10), lo=0.6, er=10), spot)))
    c.key(t=30, lg=0.0, lh=S(0.44, 0.10, -0.06), ld=(-10, 10), lo=0.4)
    c.key(t=18, fr=REACHED["fr"], fl=REACHED["fl"])
    c.step("r", 20, 32, near["fr"][:3], lift=0.025, out=30)


@move("genkei_stuck_two", "genkeispear", of="genkei_stuck", lead=0.0)
def stuck_two(c, L):
    """After one of the two short ones: both hands are on it already."""
    spot = grip_of(AFTER_TWO)
    near = dict(AFTER_TWO, pel=(0.56, 0.03, -0.130), pelr=(-22, 3, 0), ch=(-34, 6, 0), hd=(0, 6, 0), fr=(0.16, -0.15, -52, 0, 0), wd=AFTER_TWO["wd"], at=0.15, er=58, el=4)
    wrenches(c, AFTER_TWO, near, spot)
    c.key(t=9, **upper(held_at(dict(AFTER_TWO, pel=(0.535, 0, -0.175), ch=(-36, 12, 0)), spot)))
    c.key(t=20, **upper(held_at(dict(AFTER_TWO, pel=(0.545, 0, -0.150), pelr=(-24, 4, 0), ch=(-34, 7, 0), hd=(0, 7, 0)), spot)))
    c.key(t=16, fr=AFTER_TWO["fr"], fl=AFTER_TWO["fl"])
    c.step("r", 18, 30, near["fr"][:3], lift=0.025, out=30)


# --- The charge ------------------------------------------------------------------------------------------------------------------------------------

SHORT = 0.25                                 # where the right hand has the shaft when only the point is before him: a metre and a half to it, two behind him
CLOSE = genkei_spear(SHORT)
LOW = dict(READY, pel=(0.0, 0.0, -0.215), pelr=(-24, 20, 0), ch=(-34, 32, 0), hd=(0, 14, 0), rh=S(-0.13, -0.26, -0.33), wd=(6, 1), at=0.46, er=16, el=6)


@move("genkei_charge", "genkeispear", main=CLOSE, lead=0.4,
      shows=[Shown(SPEAR, "main", "hand_r", 0, 5, read=0), Shown(SPEAR, "main", "hand_r", 6, 20, read=0, run=REAR - SHORT), Shown(CLOSE, "main", "hand_r", 21, 126), Shown(CLOSE, "main", "hand_r", 127, 144, read=127, run=SHORT - REAR), Shown(SPEAR, "main", "hand_r", 145, None, read=None)])
def charge(c, L):
    """He who has not bent his back for ten years bends it: the shaft runs back through both hands, the rear foot goes far behind him, and all that is left before him is a
    hand's breadth of iron. He looks up once along it. Then he is there."""
    r = READY
    c.key(w=0, pose=r)
    coil = dict(LOW, pel=(-0.24, 0, -0.330), pelr=(-44, 12, 0), ch=(-58, 24, 0), hd=(0, 10, 0), rh=S(-0.20, -0.20, -0.30), wd=(5, 0), at=0.50)
    c.key(w=0.16, pel=(-0.06, 0, -0.130), pelr=(-40, 4, 0), ch=(-54, 6, 0), hd=(0, 3, 0), rh=S(-0.12, -0.24, -0.14), wd=(6, -1), at=0.60, er=24)
    c.key(w=0.46, **upper(coil))
    c.key(w=0.84, **upper(shifted(coil, pel=(-0.03, 0, -0.022), ch=(-3, 3, 0))))
    front, rear = r["fl"], (-0.62, -0.13, -64, 26, 0)
    c.step("r", dict(w=0.10), dict(w=0.42), rear[:3], lift=0.03, out=10, land=26)
    c.key(w=0.44, fr=rear)
    c.key(w=1.0, fr=rear, fl=front[:3] + (0, 0))
    run_down(c, L, LOW, front, rear, stop_at=0.30, bounds=2)
    # He stops in two steps, still behind his point, and it takes him the rest of the time to stand as he stood before.
    c.key(r=0.07, pel=(L - 0.12, 0, -0.30), pelr=(-26, 12, 0), ch=(-34, 22, 0), hd=(0, 12, 0), rh=S(0.0, -0.22, -0.32), wd=(5, 3), at=0.44)
    c.key(r=0.20, pel=(L + 0.05, 0, -0.32), pelr=(-24, 14, 0), ch=(-30, 28, 0), hd=(0, 14, 0), rh=S(0.06, -0.22, -0.32), wd=(5, 0), at=0.42)
    c.key(r=0.38, pel=(L + 0.03, 0, -0.29), pelr=(-26, 12, 0), ch=(-34, 26, 0), hd=(0, 12, 0), rh=S(0.02, -0.22, -0.33), wd=(5, 0), at=0.44)
    c.key(r=0.66, pel=(L + 0.01, 0, -0.17), pelr=(-32, 5, 0), ch=(-44, 9, 0), hd=(0, 5, 0), rh=S(-0.06, -0.24, -0.20), wd=(6, 0), at=0.54, er=22, el=0)
    c.key(r=1.0, pose=moved(r, f=L))
    c.key(r=0.05, fl=(L + 0.40, 0.13, 6, -10, 0.030), fr=(L - 0.52, -0.13, -36, 34, 0.04))
    c.key(r=0.08, fl=(L + 0.44, 0.13, 6, -8, 0.0))
    c.key(r=0.11, fl=(L + 0.44, 0.13, 6, 0, 0.0), fr=(L - 0.36, -0.14, -50, 24, 0.0))
    c.key(r=0.155, fr=(L - 0.32, -0.14, -54, 14, 0.030))
    c.key(r=0.20, fr=(L - 0.28, -0.14, -58, 0, 0.0))
    c.step("l", dict(r=0.46), dict(r=0.68), (r["fl"][0] + L, r["fl"][1], r["fl"][2]), lift=0.035, out=-6, land=10)
    c.step("r", dict(r=0.70), dict(r=0.92), (r["fr"][0] + L, r["fr"][1], r["fr"][2]), lift=0.03)


@move("genkei_stuck_low", "genkeispear", of="genkei_stuck", main=CLOSE, lead=0.0,
      shows=[Shown(CLOSE, "main", "hand_r", 0, PULLS + 2, read=0), Shown(CLOSE, "main", "hand_r", PULLS + 3, PULLS + 18, read=PULLS + 3, run=SHORT - REAR), Shown(SPEAR, "main", "hand_r", PULLS + 19, None, read=None)])
def stuck_low(c, L):
    """After the charge: he has run on to his own hands. He has the shaft short and at his hip, and there he draws the nail, from below, both knees bent."""
    begins = dict(LOW, pel=(0.02, 0, -0.290), pelr=(-26, 13, 0), ch=(-34, 24, 0), hd=(0, 14, 0), rh=S(-0.02, -0.235, -0.325), wd=(5, 1), at=0.34, er=14, el=6, fl=(0.42, 0.13, 6, 0, 0), fr=(-0.34, -0.14, -54, 22, 0))
    spot = grip_of(begins)
    near = dict(begins, pel=(0.06, 0.0, -0.235), pelr=(-28, 6, 0), ch=(-40, 11, 0), hd=(0, 7, 0), at=0.30, er=14, el=6)
    wrenches(c, begins, near, spot, True)
    c.key(t=5, **upper(held_at(dict(begins, pel=(0.10, 0, -0.315), pelr=(-24, 15, 0), ch=(-30, 30, 0), hd=(0, 6, 0)), spot)))      # it stops, and he does not
    c.key(t=16, **upper(held_at(dict(begins, pel=(0.05, 0, -0.285), ch=(-34, 22, 0)), spot)))
    c.key(t=147, pel=(-0.10, 0, -0.200), pelr=(-40, 4, 0), ch=(-56, 5, 0), hd=(0, 4, 0), rh=S(-0.26, -0.25, -0.24), wd=(6, 3), at=0.58, er=26, el=2)
    c.key(t=PULLS - 1, fr=near["fr"], fl=near["fl"])
    c.step("l", PULLS, 149, READY["fl"][:3], lift=0.035, out=-6, land=10)
    c.step("r", 150, 161, READY["fr"][:3], lift=0.03, out=10)


# --- Open ------------------------------------------------------------------------------------------------------------------------------------------

@free
def genkei_open():
    """His charge has run onto something that did not give way. The shaft is thrown up out of the front hand, he goes back two steps and catches himself, and for a second and a half
    there is nothing before him: the spear stands off to the right, the left hand is empty. He looks surprised, which nobody has seen for ten years."""
    c = Clip("genkei_open", "genkeispear", frames=90)
    r = READY
    away = dict(r, pel=(-0.10, 0.0, -0.150), pelr=(-10, -2, 0), ch=(-6, -8, 3), hd=(2, 6, 0), rh=S(0.10, -0.51, -0.22), wd=(-34, 50), lg=0.0, lh=S(0.20, 0.40, -0.26), ld=(20, -20), er=10, el=4, lo=0.7)
    c.key(t=0, pel=(0.06, 0, -0.17), pelr=(-24, 8, 0), ch=(-34, 6, 0), hd=(0, 16, 0), rh=S(0.10, -0.26, -0.22), wd=(6, 14), lg=1.0, at=0.46, er=16, fl=r["fl"], fr=r["fr"])
    c.key(t=3, lg=1.0)
    c.key(t=5, pel=(-0.10, 0, -0.10), pelr=(-8, -8, 4), ch=(0, -22, 8), hd=(4, -10, 6), rh=S(0.14, -0.40, 0.04), wd=(-24, 58), lg=0.4, er=18)
    c.key(t=8, lg=0.0, lh=S(0.30, 0.38, 0.10), ld=(20, 40), lo=0.8)
    c.key(t=16, **upper(shifted(away, pel=(-0.05, 0, -0.03), ch=(4, 8, 0))))
    for t, lift in ((28, 0.0), (38, 1.0), (50, 0.0), (60, 1.0), (68, 0.0)):
        c.key(t=t, **upper(shifted(away, pel=(0, 0, 0.008 * lift), ch=(0.5 * lift, -4.0 * lift, 0), hd=(0, -1.5 * lift, 0))))
    c.key(t=78, pel=(-0.05, 0, -0.100), pelr=(-28, 1, 0), ch=(-34, 0, 0), hd=(0, 3, 0), rh=S(0.04, -0.34, -0.14), wd=(-12, 22), lg=0.0, lh=S(0.44, 0.10, -0.08), ld=(-30, 10), er=22, el=0, lo=0.4)
    c.key(t=83, lg=1.0, at=0.56, lo=0.0)
    c.key(t=90, pose=r)
    c.step("l", 1, 8, (0.02, 0.13, 8), lift=0.04, out=-8)
    c.step("r", 6, 14, (-0.40, -0.15, -52), lift=0.04, out=10)
    c.key(t=66, fr=(-0.40, -0.15, -52, 0, 0), fl=(0.02, 0.13, 8, 0, 0))
    c.step("r", 68, 78, r["fr"][:3], lift=0.03)
    c.step("l", 78, 87, r["fl"][:3], lift=0.03)
    return c
