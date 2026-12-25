"""Higaki with Gonzo's great spear. He does not hide what he is going to do, he only does it well: every blow is drawn once, as far as it needs, and stands
still for a moment before it comes. The charge begins with the spear upright over his head, and that is seen from the other end of the field. In the sweep
one sees his back, in the fall the point stands four metres high, and for the shoulder he makes himself narrow behind it.

Three runs in one go are what he can do. After the third one the spear holds him up and not he the spear.

The shaft runs through his fists: short for the cuts, long for the sweep.
"""
import math

from mathutils import Vector

from anim_bake import Shown
from anim_keys import Clip, sphere as S
from anim_moves import free, move, run_down, upper
from anim_moves_talk import HIPS, SHOULDERS, shoulders
from anim_pose import angles_of, moved, shifted
from anim_rig import Weapon, direction, rotation
from anim_style_higaki import BACK, HIGAKI_IDLE as IDLE, HIGAKI_READY as READY, HIGAKI_SPEAR as SPEAR, spear

NEAR, FAR = -0.06, -1.14                    # where the right hand has the shaft in the cuts and in the sweep
SHORT, LONG = spear(NEAR), spear(FAR)
BALL = 0.125                                # so far before the place of a foot its ball is
CYCLES = 4                                  # of his two legs in one run: five steps a second, two metres and a half each


def leads(az, down=0.0):
    """Where the edge faces in a cut to the left at this azimuth, `down` degrees under level; `back` is the same for one to the right."""
    v = direction(az + 90.0, -down)
    return (v.x, v.y, v.z)


def back(az, down=0.0):
    v = direction(az - 90.0, -down)
    return (v.x, v.y, v.z)


def beside(yaw, ahead, right, up):
    """The right hand as his chest has it, which has turned by `yaw`: the long end of the shaft behind it must go past his ribs and not through them, so the
    chest turns with the spear and the hand stays at its side."""
    a, r = direction(yaw, 0.0), direction(yaw - 90.0, 0.0)
    return S(a.x * ahead + r.x * right, a.y * ahead + r.y * right, up)


def about_ball(foot, yaw):
    """The same foot, turned on its ball, which stays where it is."""
    was, now = direction(foot[2], 0.0), direction(yaw, 0.0)
    return (foot[0] + BALL * (was.x - now.x), foot[1] + BALL * (was.y - now.y), yaw)


def breath(c, first, last, pose, breaths, deep=1.0, rest=()):
    """He gets his breath back: the ribs lift the shoulders, the head comes up with them. The hands stay where they are."""
    n = max(int(round(breaths * 4)), 1)
    for i in range(n + 1):
        lift = deep * (0.0 if i % 4 == 0 else 1.0 if i % 4 == 2 else 0.5)
        p = shifted(pose, pel=(0, 0, 0.008 * lift), ch=(0.6 * lift, -6.0 * lift, 0), hd=(0, -3.0 * lift, 0))
        for hand in ("rh", "lh"):
            f, l, u = tuple(direction(*pose[hand][:2]) * pose[hand][2])
            p[hand] = S(f + 0.010 * lift, l, u - 0.016 * lift)
        p["wd"] = pose["wd"]
        c.key(t=first + (last - first) * i / n, **{k: v for k, v in upper(p).items() if k not in rest})


# --- The charge -------------------------------------------------------------------------------------------------------------

# Behind the shaft, which lies across him from the right hip to over the left shoulder: whoever stands in the way meets that and him.
BEHIND = dict(READY, pel=(0, 0, -0.150), pelr=(-14, 20, 0), ch=(-26, 34, 0), hd=(0, 18, 0), rh=S(0.17, -0.27, -0.30), wd=(66, 50), at=0.50, er=18, el=14)
UPRIGHT = dict(READY, pel=(-0.06, 0, -0.045), pelr=(-24, -4, 0), ch=(-30, -10, 0), hd=(0, 5, 0), rh=S(0.26, -0.22, 0.16), wd=(20, 88), at=0.46, er=24, el=10)


def brakes(c, L, tired=False):
    """Both feet in, and the body goes on over them. The first two times he stands again after that."""
    c.key(r=0.07, pel=(L - 0.12, 0, -0.30), pelr=(-22, 0, 0), ch=(-28, 8, 0), hd=(0, 12, 0), rh=S(0.20, -0.27, -0.24), wd=(66, 54), at=0.50)
    c.key(r=0.20, pel=(L + 0.06, 0, -0.31), pelr=(-18, 16, 0), ch=(-18, 34, 0), hd=(0, 24, 0), rh=S(0.24, -0.27, -0.28), wd=(62, 40), at=0.50, er=14, el=10)
    if not tired:
        c.key(r=0.44, pel=(L + 0.02, 0, -0.24), pelr=(-22, 10, 0), ch=(-24, 20, 0), hd=(0, 10, 0), rh=S(0.20, -0.27, -0.29), wd=(52, 28), at=0.50, er=12, el=8)
        c.key(r=0.62, pel=(L, 0, -0.20), pelr=(-26, 7, 0), ch=(-30, 16, 0), hd=(0, 8, 0), rh=S(0.14, -0.26, -0.32), wd=(34, 10), at=0.51)
        c.key(r=1.0, pose=moved(READY, f=L))
    c.key(r=0.05, fl=(L + 0.36, 0.16, 6, -10, 0.030))
    c.key(r=0.08, fl=(L + 0.40, 0.17, 8, -8, 0.0))
    c.key(r=0.11, fl=(L + 0.40, 0.17, 8, 0, 0.0), fr=(L - 0.40, -0.18, -50, 24, 0.0))
    c.key(r=0.155, fr=(L - 0.36, -0.18, -54, 14, 0.030))
    c.key(r=0.20, fr=(L - 0.32, -0.18, -58, 0, 0.0))
    if not tired:
        c.step("l", dict(r=0.50), dict(r=0.72), (READY["fl"][0] + L, READY["fl"][1], READY["fl"][2]), lift=0.05)
        c.step("r", dict(r=0.72), dict(r=0.94), (READY["fr"][0] + L, READY["fr"][1], READY["fr"][2]), lift=0.05)


def gathers(c, when, sinks):
    r = READY
    c.key(w=0, pose=r)
    behind = dict(BEHIND, pel=(-0.20, 0, -0.300), pelr=(-40, 14, 0), ch=(-46, 26, 0), hd=(0, 16, 0), rh=S(0.10, -0.27, -0.29), wd=(62, 52))
    c.key(w=when, **upper(behind))
    c.key(w=sinks, **upper(shifted(behind, pel=(-0.03, 0, -0.03), ch=(-4, 4, 0))))
    return r["fl"], (r["fr"][0] - 0.16, r["fr"][1], r["fr"][2], 20, 0)


@move("higaki_charge", "higaki", lead=0.45)                   # he goes twenty centimetres in a frame: hips that lead as in a blow run a third of a metre ahead of his feet
def charge(c, L):
    """Up with it, for everybody to see; a stamp; then down behind the shaft, and off."""
    front, rear = gathers(c, 0.72, 0.88)
    c.key(w=0.16, pel=(-0.05, 0, -0.10), pelr=(-32, 2, 0), ch=(-40, 4, 0), hd=(0, 4, 0), rh=S(0.12, -0.28, -0.16), wd=(20, 40), at=0.48, er=20)
    c.key(w=0.34, **upper(UPRIGHT))
    c.key(w=0.50, **upper(shifted(UPRIGHT, pel=(-0.01, 0, 0.01), ch=(0, -3, 0), rh=(0, 3, 0.02))))
    c.key(w=0.61, rh=S(0.30, -0.28, -0.04), wd=(48, 70))
    c.step("r", dict(w=0.10), dict(w=0.30), rear[:3], lift=0.06)
    c.key(w=0.36, fl=front[:3] + (0, 0))
    c.key(w=0.44, fl=(front[0] + 0.02, front[1], front[2], -10, 0.11))
    c.key(w=0.52, fl=(front[0] + 0.02, front[1], front[2], -6, 0.11))
    c.key(w=0.60, fl=front[:3] + (0, 0.0))
    c.key(w=0.80, fr=rear[:3] + (6, 0), fl=front[:3] + (0, 0))
    c.key(w=1.0, fr=rear, fl=front[:3] + (0, 0))
    run_down(c, L, BEHIND, front, rear, stop_at=0.30, bounds=CYCLES)
    brakes(c, L)


# On the butt of his spear, both hands high on the shaft, the head between his arms.
HANGS = dict(READY, pel=(-0.10, 0.0, -0.245), pelr=(-10, 24, 0), ch=(-12, 48, 0), hd=(0, 44, 0), fl=(0.24, 0.19, 14, 0, 0), fr=(-0.26, -0.18, -44, 0, 0), rh=S(0.46, -0.08, -0.12), wd=(10, 78), lg=1.0, at=0.16, er=16, el=16)


@move("higaki_charge_tired", "higaki", of="higaki_charge", lead=0.45)
def charge_tired(c, L):
    """The third one. He has to breathe before he lifts it, it does not go over his head any more, and he sees more of the ground than of his enemy. He comes to
    a stand because the spear does."""
    front, rear = gathers(c, 0.76, 0.90)
    c.key(w=0.12, pel=(-0.06, 0, -0.17), pelr=(-28, 12, 0), ch=(-30, 32, 0), hd=(0, 26, 0), rh=S(0.10, -0.26, -0.36), wd=(20, 4), at=0.50, er=10)
    c.key(w=0.26, pel=(-0.07, 0, -0.14), pelr=(-28, 5, 0), ch=(-32, 14, 0), hd=(0, 6, 0), rh=S(0.12, -0.27, -0.26), wd=(20, 34), at=0.48, er=16)
    c.key(w=0.46, **dict(upper(UPRIGHT), pel=(-0.08, 0, -0.10), pelr=(-26, 3, 0), ch=(-32, 5, 3), hd=(0, 8, -3), rh=S(0.24, -0.26, -0.12), wd=(26, 80)))
    c.key(w=0.56, **dict(upper(UPRIGHT), pel=(-0.09, 0, -0.12), pelr=(-26, 5, 0), ch=(-32, 10, 3), hd=(0, 10, -3), rh=S(0.24, -0.26, -0.15), wd=(28, 76)))
    c.step("r", dict(w=0.30), dict(w=0.52), rear[:3], lift=0.03)
    c.key(w=0.84, fr=rear[:3] + (6, 0))
    c.key(w=1.0, fr=rear, fl=front[:3] + (0, 0))
    low = shifted(BEHIND, pel=(0, 0, -0.035), pelr=(0, 3, 0), ch=(4, 9, 3), hd=(0, 10, 0), rh=(0, -3, 0), wd=(6, -12))
    run_down(c, L, low, front, rear, stop_at=0.30, bounds=CYCLES)
    brakes(c, L, tired=True)
    # He stumbles on into the butt of the spear, and stays there.
    c.key(r=0.34, pel=(L + 0.14, 0, -0.27), pelr=(-14, 20, 0), ch=(-12, 40, 4), hd=(0, 34, 4), rh=S(0.34, -0.20, -0.22), wd=(44, 58), at=0.40)
    c.key(r=0.62, **upper(moved(shifted(HANGS, pel=(0, 0, 0.02), ch=(0, -6, 0)), f=L)))
    c.key(r=1.0, pose=moved(HANGS, f=L))
    c.step("l", dict(r=0.26), dict(r=0.48), (L + HANGS["fl"][0], HANGS["fl"][1], HANGS["fl"][2]), lift=0.04)
    c.step("r", dict(r=0.52), dict(r=0.78), (L + HANGS["fr"][0], HANGS["fr"][1], HANGS["fr"][2]), lift=0.02)


@free
def higaki_tired():
    """What the third run costs: he does not even look round. Two breaths on the spear, and then he takes it up again as if nothing had been."""
    c = Clip("higaki_tired", "higaki", frames=60)
    breath(c, 0, 36, HANGS, 1.5, deep=1.5)
    c.key(t=0, fl=HANGS["fl"], fr=HANGS["fr"])
    c.key(t=48, pel=(-0.04, 0.0, -0.150), pelr=(-24, 8, 0), ch=(-28, 14, 0), hd=(0, 6, 0), rh=S(0.24, -0.24, -0.26), wd=(14, 34), at=0.40, er=12, el=8)
    c.key(t=60, pose=READY)
    c.step("l", 38, 46, READY["fl"][:3], lift=0.03)
    c.step("r", 47, 56, READY["fr"][:3], lift=0.03)
    return c


STOPS, STOOPS, RISES = 30, 100, 128


@free
def higaki_halted():
    """All of him has run into something that did not give way. The spear jumps in his hands, he goes back two steps, and one knee finds the ground. It goes
    round while he is down; what comes after ROUND is how he gets up."""
    c = Clip("higaki_halted", "higaki", frames=RISES, loop_from=STOPS, loop_to=STOOPS)
    down = dict(HANGS, pel=(-0.12, 0.0, -0.455), pelr=(-12, 16, 0), ch=(-16, 34, 0), hd=(0, 34, 0), fl=(0.24, 0.17, 10, 0, 0), fr=(-0.34, -0.17, -14, 58, 0), rh=S(0.42, -0.10, -0.08), wd=(16, 80), at=0.16)
    c.key(t=0, pel=(0.10, 0.0, -0.15), pelr=(-22, 8, 0), ch=(-34, 10, 0), hd=(0, 22, 0), rh=S(0.20, -0.28, -0.26), wd=(66, 58), lg=1.0, at=0.50, er=18, el=14, fl=READY["fl"], fr=READY["fr"])
    c.key(t=4, pel=(-0.04, 0.0, -0.10), pelr=(-12, -8, 4), ch=(-10, -18, 8), hd=(4, -12, 8), rh=S(0.20, -0.32, -0.10), wd=(40, 76), at=0.44)
    c.key(t=12, pel=(-0.16, 0.0, -0.19), pelr=(-10, 2, 2), ch=(-10, 12, 5), hd=(2, 20, 5), rh=S(0.34, -0.22, -0.12), wd=(26, 80), at=0.28)
    c.key(t=22, **upper(shifted(down, pel=(0, 0, -0.012), ch=(0, 8, 0), hd=(0, 6, 0))))
    breath(c, STOPS, STOOPS, down, 2, deep=1.2)
    c.key(t=STOOPS + 8, rh=S(0.40, -0.26, -0.12), wd=(26, 66), at=0.26)
    c.key(t=STOOPS + 14, pel=(-0.03, 0.0, -0.230), pelr=(-22, 14, 0), ch=(-26, 26, 0), hd=(0, 8, 0), rh=S(0.24, -0.32, -0.24), wd=(24, 36), at=0.36, er=12, el=8)
    c.key(t=RISES, pose=READY)
    c.step("l", 2, 8, (0.10, 0.16, 10), lift=0.04, out=-8)
    c.step("r", 5, 12, (-0.38, -0.17, -30), lift=0.04, out=10)
    c.key(t=14, fr=(-0.38, -0.17, -30, 16, 0))
    c.key(t=17, fr=(-0.36, -0.17, -22, 40, 0.030))
    c.key(t=21, fr=down["fr"])
    c.step("l", 13, 19, down["fl"][:3], lift=0.03, out=10)
    c.key(t=STOOPS, fr=down["fr"], fl=down["fl"])
    c.key(t=STOOPS + 5, fr=(-0.34, -0.17, -20, 44, 0))
    c.step("r", STOOPS + 6, STOOPS + 16, READY["fr"][:3], lift=0.03)
    c.step("l", STOOPS + 17, STOOPS + 25, READY["fl"][:3], lift=0.03)
    return c


# --- Two cuts ---------------------------------------------------------------------------------------------------------------

THROUGH = dict(READY, pel=(0.15, 0.0, -0.200), pelr=(8, 9, 0), ch=(30, 16, -3), hd=(2, 5, 0), rh=beside(30, 0.29, 0.10, -0.27), wd=(82, -10), edge=leads(82, 20), at=0.42, er=16, el=0,
               fl=(0.46, 0.16, 6, 0, 0), fr=(-0.27, -0.17, -56, 12, 0))


@move("higaki_cut_1", "higaki", main=SHORT, shows=[Shown(SPEAR, "main", "hand_r", 0, 9, read=0), Shown(SPEAR, "main", "hand_r", 10, 19, read=0, run=BACK - NEAR), Shown(SHORT, "main", "hand_r", 20, None)], strikes=("main", SHORT.tip))
def cut_1(c, L):
    """From over the right shoulder down to the left hip. A step, no more, and the point stops where he wants it."""
    c.keen = True
    c.key(w=0, pose=READY)
    c.key(w=0.30, pel=(-0.05, -0.01, -0.13), pelr=(-44, 3, 0), ch=(-58, 4, 0), hd=(0, 4, 0), rh=S(0.02, -0.30, -0.20), wd=(-14, 34), edge=(0.55, 0.45, -0.70), at=0.46, er=20)
    c.key(w=0.62, pel=(-0.09, -0.01, -0.12), pelr=(-54, 0, 0), ch=(-80, -3, 3), hd=(-4, 5, 0), rh=S(0.00, -0.30, -0.02), wd=(-52, 54), edge=(0.55, 0.65, -0.52), at=0.42, er=36, el=14)
    c.key(w=0.84, pel=(-0.10, -0.01, -0.125), pelr=(-56, -1, 0), ch=(-84, -4, 3), hd=(-6, 5, 0), rh=S(-0.02, -0.30, 0.00), wd=(-58, 57), edge=(0.52, 0.70, -0.50), at=0.42, er=38, el=14)
    c.key(a=0.0, pel=(0.08, 0.0, -0.165), pelr=(-28, 7, 0), ch=(-48, 11, 0), hd=(0, 5, 0), rh=beside(-48, 0.12, 0.30, -0.12), wd=(-32, 16), edge=leads(-32, 42), at=0.42, er=20, el=6)
    c.key(a=0.5, pel=(0.14, 0.0, -0.190), pelr=(-14, 9, 0), ch=(-22, 15, 0), hd=(0, 5, 0), rh=beside(-22, 0.20, 0.27, -0.23), wd=(4, -5), edge=leads(4, 38), at=0.42, er=10, el=0)
    c.key(a=1.0, pel=(0.16, 0.0, -0.200), pelr=(-2, 9, 0), ch=(4, 16, -1), hd=(0, 5, 0), rh=beside(4, 0.24, 0.18, -0.28), wd=(44, -14), edge=leads(44, 30), at=0.42, er=12, el=0)
    c.key(r=1.0, **upper(THROUGH))
    c.step("l", dict(w=0.70), dict(a=0.10), THROUGH["fl"][:3], lift=0.07, out=34)
    c.key(w=1.0, fr=READY["fr"])
    c.key(r=1.0, fr=THROUGH["fr"], fl=THROUGH["fl"])


@move("higaki_cut_2", "higaki", main=SHORT, shows=[Shown(SHORT, "main", "hand_r", 0, 52, read=0), Shown(SHORT, "main", "hand_r", 53, 66, read=53, run=NEAR - BACK), Shown(SPEAR, "main", "hand_r", 67, None)], strikes=("main", SHORT.tip))
def cut_2(c, L):
    """And back the same way, level at the height of the chest, with the whole weight behind it: the right foot goes through."""
    c.keen = True
    c.key(w=0, pose=dict(THROUGH, edge=back(82, 60)))
    c.key(w=0.44, pel=(0.10, 0.02, -0.205), pelr=(18, 7, 0), ch=(54, 10, -4), hd=(6, 6, 0), rh=beside(54, 0.33, 0.04, -0.16), wd=(112, 10), edge=back(112, 40), at=0.40, er=26, el=0)
    c.key(w=0.76, pel=(0.08, 0.02, -0.215), pelr=(22, 7, 0), ch=(60, 11, -4), hd=(8, 6, 0), rh=beside(60, 0.33, 0.04, -0.14), wd=(122, 14), edge=back(122, 40), at=0.40, er=28, el=0)
    c.key(a=0.0, pel=(0.22, 0.0, -0.215), pelr=(-4, 9, 0), ch=(12, 14, -1), hd=(0, 5, 0), rh=beside(12, 0.24, 0.22, -0.14), wd=(42, 4), edge=back(42), at=0.40, er=22, el=0)
    c.key(a=0.5, pel=(0.27, 0.0, -0.215), pelr=(-20, 9, 0), ch=(-28, 13, 0), hd=(0, 5, 0), rh=beside(-28, 0.17, 0.27, -0.14), wd=(2, 0), edge=back(2, 4), at=0.40, er=18, el=4)
    c.key(a=1.0, pel=(0.27, 0.0, -0.215), pelr=(-34, 9, 0), ch=(-62, 12, 1), hd=(0, 5, 0), rh=beside(-62, 0.14, 0.28, -0.15), wd=(-42, 0), edge=back(-42, 14), at=0.40, er=16, el=10)
    c.key(r=0.10, pel=(0.26, 0.0, -0.220), pelr=(-42, 8, 0), ch=(-84, 11, 2), hd=(-4, 5, 0), rh=beside(-84, 0.13, 0.28, -0.17), wd=(-68, 2), edge=back(-68, 40), at=0.40, er=16, el=12)
    c.key(r=0.34, pel=(0.24, 0.0, -0.230), pelr=(-43, 9, 0), ch=(-85, 15, 2), hd=(-4, 7, 0), rh=beside(-85, 0.13, 0.28, -0.20), wd=(-70, 0), edge=back(-70, 50), at=0.40)
    c.key(r=0.66, pel=(0.06, 0.0, -0.150), pelr=(-36, 6, 0), ch=(-48, 11, 0), hd=(0, 4, 0), rh=beside(-48, 0.14, 0.26, -0.28), wd=(-20, 8), edge=(0.2, 0.1, -0.95), at=0.46, er=12, el=4)
    c.key(r=1.0, pose=READY)
    # A short stamp of the front foot, and the other one is drawn up behind it.
    c.key(w=0.60, fl=THROUGH["fl"][:3] + (0, 0))
    c.step("l", dict(w=0.66), dict(a=0.10), (0.60, 0.17, 0), lift=0.07, out=20)
    c.step("r", dict(w=0.74), dict(a=0.60), (-0.12, -0.19, -66), lift=0.03, out=24, land=16.0)
    c.key(r=0.44, fr=(-0.12, -0.19, -66, 0, 0), fl=(0.60, 0.17, 0, 0, 0))
    c.step("r", dict(r=0.46), dict(r=0.70), READY["fr"][:3], lift=0.04, out=-8)
    c.step("l", dict(r=0.71), dict(r=0.95), READY["fl"][:3], lift=0.03, out=-8)


# --- The sweep and the fall -------------------------------------------------------------------------------------------------

@move("higaki_sweep", "higaki", main=LONG, shows=[Shown(SPEAR, "main", "hand_r", 0, 6, read=0), Shown(SPEAR, "main", "hand_r", 7, 17, read=0, run=BACK - FAR), Shown(LONG, "main", "hand_r", 18, 80), Shown(LONG, "main", "hand_r", 81, 94, read=81, run=FAR - BACK), Shown(SPEAR, "main", "hand_r", 95, None)], strikes=("main", LONG.tip))
def sweep(c, L):
    """The shaft runs out through his hands until he has it by its end, low behind him, and he turns so far after it that one sees his back. Then it comes round
    at the height of the knees, all three metres of it."""
    c.keen = True
    c.key(w=0, pose=READY)
    c.key(w=0.26, pel=(-0.05, -0.02, -0.20), pelr=(-54, 10, 0), ch=(-74, 18, 0), hd=(6, 8, 0), rh=beside(-74, 0.14, 0.28, -0.29), wd=(-66, -3), edge=leads(-70, 20), at=0.44, er=16)
    c.key(w=0.56, pel=(-0.07, -0.04, -0.31), pelr=(-78, 14, 0), ch=(-120, 26, 2), hd=(-44, 12, 0), rh=beside(-120, 0.38, 0.16, -0.25), wd=(-146, -5), edge=leads(-148), at=0.36, er=20)
    c.key(w=0.84, pel=(-0.07, -0.04, -0.33), pelr=(-81, 14, 0), ch=(-127, 27, 2), hd=(-48, 12, 0), rh=beside(-127, 0.38, 0.16, -0.25), wd=(-155, -5), edge=leads(-157), at=0.36)
    c.key(a=0.0, pel=(0.05, 0, -0.32), pelr=(-42, 16, 0), ch=(-78, 27, 0), hd=(-8, 12, 0), rh=beside(-78, 0.30, 0.24, -0.33), wd=(-92, -7), edge=leads(-92, 8), at=0.36, er=10)
    c.key(a=0.5, pel=(0.12, 0, -0.31), pelr=(4, 16, 0), ch=(-4, 26, 0), hd=(0, 12, 0), rh=beside(-4, 0.27, 0.16, -0.29), wd=(16, -8), edge=leads(16, 8), at=0.35)
    c.key(a=1.0, pel=(0.08, 0, -0.30), pelr=(44, 14, 0), ch=(50, 22, 0), hd=(6, 11, 0), rh=S(0.24, 0.17, -0.27), wd=(96, -6), edge=leads(96, 8), at=0.34)
    c.key(r=0.14, pel=(0.02, 0.02, -0.28), pelr=(60, 11, 0), ch=(82, 18, -2), hd=(10, 9, 0), rh=S(0.10, 0.25, -0.24), wd=(138, -2), edge=leads(138, 30), at=0.32)
    c.key(r=0.38, pel=(0.01, 0.02, -0.29), pelr=(58, 12, 0), ch=(78, 24, -2), hd=(10, 16, 0), rh=S(0.10, 0.24, -0.25), wd=(136, -4), edge=leads(136, 40), at=0.32)
    c.key(r=0.70, pel=(-0.02, 0, -0.19), pelr=(-4, 9, 0), ch=(4, 17, 0), hd=(0, 8, 0), rh=S(0.12, -0.10, -0.32), wd=(54, 0), edge=(0, 0, -1), at=0.46, er=10)
    c.key(r=1.0, pose=READY)
    c.step("r", dict(w=0.10), dict(w=0.40), (-0.34, -0.24, -92), lift=0.05)
    c.step("l", dict(w=0.86), dict(a=0.25), (0.32, 0.24, 30), lift=0.05)
    c.key(a=0.3, fr=(-0.34, -0.24, -92, 0, 0))
    c.key(a=0.9, fr=about_ball((-0.34, -0.24, -92), -50) + (28, 0))
    c.key(r=0.14, fr=about_ball((-0.34, -0.24, -92), -30) + (34, 0))
    c.key(r=0.40, fr=about_ball((-0.34, -0.24, -92), -30) + (30, 0))
    c.step("l", dict(r=0.42), dict(r=0.66), READY["fl"][:3], lift=0.05)
    c.step("r", dict(r=0.66), dict(r=0.94), READY["fr"][:3], lift=0.05)


@move("higaki_fall", "higaki")
def fall(c, L):
    """The point goes up until it stands over everything on the field, he on his toes under it. Then it drops, and he with it. It takes him two pulls and a
    breath to get it out of the ground."""
    c.keen = True
    c.key(w=0, pose=READY)
    c.key(w=0.24, pel=(-0.07, 0, -0.17), pelr=(-32, 7, 0), ch=(-40, 13, 0), hd=(0, 4, 0), rh=S(0.12, -0.31, -0.24), wd=(9, 44), edge=(0.70, 0.0, -0.70), at=0.46, er=16)
    c.key(w=0.56, pel=(-0.06, 0, -0.045), pelr=(-24, -7, 0), ch=(-26, -14, 2), hd=(0, 8, 0), rh=S(0.18, -0.12, 0.14), wd=(4, 98), edge=(0.99, 0.0, 0.1), at=0.38, er=34, el=20)
    c.key(w=0.84, pel=(-0.05, 0, -0.025), pelr=(-22, -9, 0), ch=(-24, -19, 2), hd=(0, 10, 0), rh=S(0.15, -0.12, 0.17), wd=(4, 108), edge=(0.95, 0.0, 0.3), at=0.38, er=34, el=20)
    c.key(a=0.0, pel=(0.12, 0, -0.14), pelr=(-14, 11, 0), ch=(-16, 10, 0), hd=(0, 8, 0), rh=S(0.24, -0.13, 0.04), wd=(3, 62), edge=(0.88, 0.0, -0.47), at=0.40, er=16, el=8)
    c.key(a=0.5, pel=(0.20, 0, -0.25), pelr=(-8, 20, 0), ch=(-10, 29, 0), hd=(0, 14, 0), rh=S(0.18, -0.22, -0.26), wd=(4, 5), edge=(0, 0, -1), at=0.42, er=4, el=0)
    c.key(a=1.0, pel=(0.17, 0, -0.32), pelr=(-8, 23, 0), ch=(-10, 36, 0), hd=(0, 16, 0), rh=S(0.12, -0.22, -0.31), wd=(4, -14), edge=(-0.24, 0, -0.97), at=0.42)
    c.key(r=0.05, pel=(0.16, 0, -0.33), ch=(-10, 39, 0), hd=(0, 17, 0), rh=S(0.12, -0.22, -0.31), wd=(4, -13))
    c.key(r=0.22, pel=(0.14, 0, -0.32), pelr=(-9, 22, 0), ch=(-12, 37, 0), hd=(0, 20, 0), rh=S(0.12, -0.22, -0.32), wd=(4, -13.5))
    c.key(r=0.34, pel=(0.06, 0, -0.32), pelr=(-12, 16, 0), ch=(-18, 28, 0), hd=(0, 12, 0), rh=S(0.17, -0.22, -0.29), wd=(4, -13.5), at=0.44)
    c.key(r=0.44, pel=(0.12, 0, -0.32), pelr=(-9, 21, 0), ch=(-12, 38, 0), hd=(0, 24, 0), rh=S(0.13, -0.22, -0.33), wd=(4, -13.5), at=0.44)
    c.key(r=0.58, pel=(0.0, 0, -0.26), pelr=(-18, 10, 0), ch=(-26, 18, 0), hd=(0, 8, 0), rh=S(0.12, -0.19, -0.30), wd=(4, -6), at=0.46)
    c.key(r=0.76, pel=(-0.03, 0, -0.16), pelr=(-28, 6, 0), ch=(-34, 12, 0), hd=(0, 6, 0), rh=S(0.06, -0.23, -0.32), wd=(8, 2), edge=(0, 0, -1), at=0.50, er=8)
    c.key(r=1.0, pose=READY)
    c.step("l", dict(w=0.62), dict(a=0.35), (0.45, 0.16, 6), lift=0.10, out=30)
    c.key(w=0.30, fr=READY["fr"])
    c.key(w=0.60, fr=READY["fr"][:3] + (18, 0))
    c.key(a=0.0, fr=READY["fr"][:3] + (14, 0))
    c.key(r=0.10, fr=READY["fr"][:3] + (24, 0))
    c.key(r=0.52, fr=READY["fr"][:3] + (0, 0))
    c.step("l", dict(r=0.60), dict(r=0.92), READY["fl"][:3], lift=0.035)


# --- Without the blade ------------------------------------------------------------------------------------------------------

NARROW = dict(READY, pel=(-0.20, 0, -0.31), pelr=(-66, 6, 4), ch=(-94, 18, 4), hd=(0, 14, 0), rh=S(-0.08, -0.37, -0.20), wd=(130, 78), at=0.34, er=24, el=34)


@move("higaki_shoulder", "higaki", lead=0.0)
def shoulder(c, L):
    """The spear upright at his right side, the left shoulder in front, and nothing else to be seen of him: then all of that comes at once."""
    r = READY
    c.key(w=0, pose=r)
    c.key(w=0.28, pel=(-0.07, 0, -0.17), pelr=(-50, 3, 0), ch=(-64, 4, -5), hd=(0, 5, 0), rh=S(-0.02, -0.38, -0.23), wd=(20, 62), at=0.42, er=20, el=20)
    c.key(w=0.60, **upper(NARROW))
    c.key(w=0.82, **upper(shifted(NARROW, pel=(-0.03, 0, -0.02), pelr=(-2, 0, 0), ch=(-3, 0, -2))))
    c.key(a=0.0, pel=(0.14, 0, -0.25), pelr=(-58, 6, -14), ch=(-88, 12, -28), hd=(0, 14, 0), rh=S(-0.10, -0.37, -0.18), wd=(140, 74), at=0.34, er=24, el=36)
    c.key(a=0.5, pel=(0.26 + 0.52 * L, 0, -0.22), pelr=(-54, 8, -22), ch=(-86, 10, -46), hd=(0, 16, 0), rh=S(-0.12, -0.36, -0.16), wd=(146, 70), at=0.34, er=24, el=38)
    c.key(a=1.0, pel=(0.24 + L, 0, -0.22), pelr=(-54, 8, -22), ch=(-86, 10, -48), hd=(0, 16, 0), rh=S(-0.12, -0.36, -0.16), wd=(146, 70), at=0.34)
    c.key(r=0.14, pel=(0.18 + L, 0, -0.24), pelr=(-50, 6, -12), ch=(-78, 8, -34), hd=(0, 12, 0), rh=S(-0.08, -0.37, -0.18), wd=(130, 76), at=0.34, er=22, el=30)
    c.key(r=0.34, pel=(0.06 + L, 0, -0.22), pelr=(-46, 7, 0), ch=(-64, 14, -6), hd=(0, 10, 0), rh=S(-0.02, -0.38, -0.24), wd=(40, 76), at=0.38, er=18, el=20)
    c.key(r=0.66, pel=(0.0 + L, 0, -0.16), pelr=(-40, 5, 0), ch=(-50, 10, 0), hd=(0, 5, 0), rh=S(0.02, -0.27, -0.28), wd=(0, 36), at=0.46, er=12, el=8)
    c.key(r=1.0, pose=moved(r, f=L))
    c.step("r", dict(w=0.12), dict(w=0.44), (r["fr"][0] - 0.06, r["fr"][1], -74), lift=0.03)
    # One leap: off the rear foot, and the front one comes down under him when he is there.
    c.key(w=0.76, fl=r["fl"], fr=(r["fr"][0] - 0.06, r["fr"][1], -74, 0, 0))
    c.key(w=0.90, fl=(r["fl"][0] + 0.06, r["fl"][1], -10, 20, 0.05), fr=(r["fr"][0] - 0.06, r["fr"][1], -74, 14, 0))
    c.key(a=0.0, fl=(0.60, 0.13, -18, 4, 0.10), fr=(-0.29, r["fr"][1], -72, 46, 0.055))     # in the air by now: he goes forty centimetres in the next frame
    c.key(a=0.5, fl=(0.70 + 0.5 * L, 0.13, -20, -4, 0.07), fr=(-0.14 + 0.5 * L, r["fr"][1], -70, 44, 0.075))
    c.key(a=1.0, fl=(0.53 + L, 0.13, -20, -4, 0.0), fr=(-0.22 + L, r["fr"][1], -68, 32, 0.04))
    c.key(r=0.06, fl=(0.53 + L, 0.13, -20, 0, 0), fr=(-0.25 + L, r["fr"][1], -66, 14, 0.0))
    c.key(r=0.14, fl=(0.53 + L, 0.13, -20, 0, 0), fr=(-0.25 + L, r["fr"][1], -64, 0, 0.0))
    c.step("r", dict(r=0.36), dict(r=0.52), (r["fr"][0] + L, r["fr"][1], r["fr"][2]), lift=0.02)
    c.step("l", dict(r=0.54), dict(r=0.90), (r["fl"][0] + L, r["fl"][1], r["fl"][2]), lift=0.04)


# --- The banner -------------------------------------------------------------------------------------------------------------

# It is 4.76 m with what goes into the ground. While he fights with it, it stands in the belt at his back like any standard, and passes over his left shoulder.
AHEAD, SUNK = 0.60, 0.56                     # where the rules have it (kPoleAhead in BossHigaki.cpp), and its foot under its pivot
HELD = 0.70                                 # his hand above the pivot: just over the shoulder there, and at his belt when it goes into the ground
FOOT, UP = Vector((-0.232, -0.09, 0.48)), Vector((-0.02, 0.23, 0.97)).normalized()
CARRIED = (tuple(UP), (0.0489, -0.9988, 0.0), tuple(FOOT + UP * SUNK))


def banner(slide, cloth=177.0):
    """`cloth`: degrees from his knuckles, so that it does not jump when he takes the pole. What goes into the ground is left out of its length: the solver
    keeps everything above that."""
    return Weapon("SM_RoomRedBanner_A", 0.035, 4.20, 0.02, slide=slide, tilt=6, round=True, up=cloth)



TRAILS = dict(rh=S(0.00, -0.42, -0.36), wd=(-26, -17), er=12)


def on_his_back(pose):
    turn = rotation(*pose["ch"])
    return dict(lh=S(*(turn @ (FOOT + UP * (HELD + SUNK) - SHOULDERS))), ld=angles_of(turn @ UP))


def on_pole(pose, height):
    return dict(lh=S(*(Vector((AHEAD, 0.0, height)) - shoulders(pose))), ld=(0.0, 89.9))


RAM = dict(READY, pel=(0.16, 0.0, -0.300), pelr=(-12, 16, 0), ch=(-24, 32, 4), hd=(0, 4, 0), lg=0.0, el=14, fl=(0.34, 0.22, 12, 0, 0), fr=(-0.22, -0.18, -40, 20, 0), **TRAILS)


@move("higaki_plant", "higaki", even=True, off=banner(HELD),
      shows=[Shown(SPEAR, "main", "hand_r"), Shown(banner(0.0, 0.0), None, "spine_03", 0, 12, worn=CARRIED), Shown(banner(HELD), "off", "hand_l", 13, 40, read=30)])       # his brain sees one tick after the clip that he has planted it
def plant(c, L):
    """One hand, and it is a pole for three men: out of the belt, up over his head, and then all his weight goes into the ground with it."""
    fetch = dict(READY, pel=(-0.03, 0.02, -0.120), pelr=(12, 2, 0), ch=(26, 0, -4), hd=(0, 4, 0), lg=0.0, el=-30, **TRAILS)
    c.key(t=0, pose=READY)
    c.key(t=2, lg=0.0)
    c.key(t=6, lh=S(0.04, 0.40, 0.10), ld=(80, 64), el=-16)
    c.key(t=11, pose=dict(fetch, **on_his_back(fetch)))
    c.key(t=13, pose=dict(fetch, **on_his_back(fetch)))
    out = on_his_back(fetch)
    f, l, u = tuple(direction(*out["lh"][:2]) * out["lh"][2])
    c.key(t=16, lh=S(f - 0.03, l + 0.13, u + 0.14), ld=(out["ld"][0], 80))
    c.key(t=20, pel=(-0.02, 0.01, -0.075), pelr=(10, -3, 0), ch=(16, -8, -4), hd=(0, 2, 0), lh=S(0.06, 0.38, 0.41), ld=(100, 82), el=-14)
    c.key(t=26, pel=(-0.01, 0.0, -0.045), pelr=(2, -5, 0), ch=(2, -12, -2), hd=(0, 4, 0), lh=S(0.30, 0.20, 0.44), ld=(160, 86), el=0)
    c.key(t=32, pel=(0.0, 0.0, -0.040), pelr=(0, -5, 0), ch=(-2, -13, 0), hd=(0, 6, 0), lh=S(0.34, 0.16, 0.45), ld=(170, 86), el=4)
    c.key(t=36, pel=(0.11, 0.0, -0.170), pelr=(-7, 7, 0), ch=(-12, 14, 2), hd=(0, 4, 0))
    c.key(t=36, **on_pole(dict(RAM, pel=(0.11, 0.0, -0.170), pelr=(-7, 7, 0), ch=(-12, 14, 2)), HELD + 0.34))
    c.key(t=40, pose=dict(RAM, **on_pole(RAM, HELD)))
    c.key(t=42, pose=dict(RAM, **on_pole(RAM, HELD)))
    late = dict(RAM, pel=(0.13, 0.0, -0.280), ch=(-22, 34, 4), hd=(0, 14, 0))
    c.key(t=50, pose=dict(late, **on_pole(late, HELD)))
    c.key(t=56, pel=(0.06, 0.0, -0.200), pelr=(-22, 8, 0), ch=(-30, 16, 0), hd=(0, 3, 0), lh=S(0.36, 0.10, -0.16), ld=(10, 60), rh=S(0.02, -0.36, -0.34), wd=(-10, -14), er=8, el=4)
    c.key(t=62, lg=0.0)
    c.key(t=70, lg=1.0)
    c.key(t=72, pose=READY)
    c.key(t=5, fl=READY["fl"], fr=READY["fr"])
    c.key(t=26, fl=READY["fl"], fr=READY["fr"])
    c.step("l", 29, 38, RAM["fl"][:3], lift=0.14, out=30)
    c.step("r", 33, 39, RAM["fr"][:3], lift=0.02, out=14, land=16)
    c.key(t=50, fl=RAM["fl"], fr=RAM["fr"])
    c.step("r", 53, 61, READY["fr"][:3], lift=0.03)
    c.step("l", 62, 70, READY["fl"][:3], lift=0.03)


@free
def higaki_seat_men():
    """Down, all of you: the butt of the spear goes on the ground, the free arm goes out over their heads and presses them down, once to this side and once to
    the other. He keeps his eyes on the one who stands before him."""
    c = Clip("higaki_seat_men", "higaki", frames=84)
    stand = dict(IDLE, pel=(0.0, -0.01, -0.050), ch=(-8, 0, -1), hd=(2, 2, 0), fl=READY["fl"], fr=READY["fr"], rh=S(0.26, -0.36, -0.36), wd=(30, 86))
    c.key(t=0, pose=READY)
    c.key(t=6, lg=0.0)
    c.key(t=3, lg=0.6)
    c.key(t=14, **upper(dict(stand, lh=S(0.30, 0.34, 0.02), ld=(-40, 60), el=10, lo=0.5)))
    c.key(t=22, **upper(dict(stand, ch=(10, -4, -2), hd=(14, 2, 0), lh=S(0.28, 0.44, 0.24), ld=(-30, 10), el=10, lo=1.0)))
    c.key(t=32, **upper(dict(stand, pel=(0.01, 0.0, -0.075), ch=(14, 4, -1), hd=(18, 8, 0), lh=S(0.24, 0.50, -0.16), ld=(-30, -4), el=6, lo=1.0)))
    c.key(t=38, **upper(dict(stand, pel=(0.01, 0.0, -0.075), ch=(13, 4, -1), hd=(12, 6, 0), lh=S(0.24, 0.50, -0.17), ld=(-30, -4), el=6, lo=1.0)))
    c.key(t=47, **upper(dict(stand, ch=(-16, -2, -2), hd=(-16, 2, 0), lh=S(0.50, 0.08, 0.20), ld=(-80, 16), el=20, lo=1.0)))
    c.key(t=56, **upper(dict(stand, pel=(0.01, 0.0, -0.075), ch=(-20, 5, -1), hd=(-18, 8, 0), lh=S(0.54, 0.02, -0.14), ld=(-84, -4), el=10, lo=1.0)))
    c.key(t=63, **upper(dict(stand, pel=(0.01, 0.0, -0.070), ch=(-18, 5, -1), hd=(-6, 5, 0), lh=S(0.53, 0.03, -0.15), ld=(-84, -4), el=10, lo=0.8)))
    c.key(t=74, lg=0.3, lo=0.0)
    c.key(t=66, lg=0.0)
    c.key(t=84, pose=READY)
    return c


WHISK = Weapon("SM_Saihai_A", 0.011, 0.300, -0.120, tilt=10, round=True)
BELT = ((0.42, -0.30, 0.86), (0.0, 0.0, -1.0), (0.155, 0.10, 0.985))      # through the belt in front, the paper up
SITS, SITS_END = 184, 364


def at_belt(pose):
    """The left hand on the whisk while it is still in the belt."""
    turn = rotation(*pose["pelr"])
    u, _, place = (Vector(v) for v in BELT)
    return dict(lh=S(*(HIPS + Vector(pose["pel"]) + turn @ (place - HIPS) - shoulders(pose))), ld=angles_of(turn @ u))


@free
def higaki_give():
    """It is over, and he sits down like somebody who has wanted to for a long time. The spear stands beside him and holds him. He takes the whisk from his belt,
    looks at it, and gives it away: the open hand lies on his knee, and there it stays while they talk. What comes after ROUND_END is that he has no more
    to say."""
    c = Clip("higaki_give", "higaki", frames=424, fps=30, loop_from=SITS, loop_to=SITS_END, waits=(60, 100), mirror=False, off=WHISK,
             shows=[Shown(SPEAR, "main", "hand_r"), Shown(WHISK, None, "pelvis", 0, 110, worn=BELT), Shown(WHISK, "off", "hand_l", 111, None, read=234)])
    knee = dict(READY, pel=(-0.06, 0.0, -0.455), pelr=(-10, 14, 0), ch=(-14, 30, 0), hd=(0, 30, 0), rh=S(0.36, -0.26, -0.18), wd=(20, 80), lg=0.0, lh=S(0.30, 0.20, -0.42), ld=(-60, 5),
                fl=(0.27, 0.15, 8, 0, 0), fr=(-0.30, -0.16, -14, 58, 0), er=14, el=0, lo=0.5)
    sits = dict(knee, pel=(-0.20, 0.0, -0.700), pelr=(-4, -8, 0), ch=(-4, 12, -5), hd=(0, 8, -2), rh=S(0.30, -0.30, 0.02), wd=(150, 84), er=20, fl=(0.36, 0.20, 24, 0, 0), fr=(0.16, -0.30, -52, 0, 0),
                lh=S(0.40, 0.19, -0.26), ld=(-52, 4), el=10, lo=0.2)
    c.key(t=0, pose=dict(shifted(READY, pel=(-0.07, 0, -0.03), ch=(10, -20, 6), hd=(6, -18, 8)), lg=0.0, lh=S(0.30, 0.26, -0.10), ld=(-20, 30)))
    c.key(t=10, pose=shifted(knee, pel=(-0.02, 0, 0.16), ch=(2, -8, 2)))
    c.key(t=22, pose=shifted(knee, ch=(0, 8, 0), hd=(0, 6, 0)))
    breath(c, 30, 60, knee, 1, deep=1.6)
    breath(c, 60, 100, knee, 1, deep=1.2)
    # The whisk: out of the belt, a look at it, and away with it.
    looks = dict(knee, ch=(-10, 30, 0), hd=(6, 40, 0), el=14)
    c.key(t=107, **upper(dict(looks, **at_belt(looks), lo=0.2)))
    c.key(t=111, **upper(dict(looks, **at_belt(looks), lo=0.0)))
    c.key(t=121, lh=S(0.34, 0.14, -0.30), ld=(-10, 46))
    c.key(t=134, **upper(dict(knee, ch=(-8, 22, 0), hd=(6, 26, 2), lh=S(0.36, 0.10, -0.14), ld=(-40, 40), lo=0.0, el=16)))
    c.key(t=146, **upper(dict(knee, ch=(-8, 23, 0), hd=(6, 27, 2), lh=S(0.36, 0.10, -0.15), ld=(-44, 38), lo=0.0, el=16)))
    c.key(t=162, **upper(dict(sits, pel=(-0.14, 0.0, -0.610), pelr=(-6, 2, 0), ch=(-6, 22, -3), hd=(2, 12, 0), lh=S(0.42, 0.16, -0.18), ld=(-46, 20))))
    n = 12
    for i in range(n + 1):
        a = 2 * math.pi * i / n
        lift = 0.5 - 0.5 * math.cos(3 * a)
        c.key(t=SITS + (SITS_END - SITS) * i / n, **upper(dict(shifted(sits, ch=(0.8 * math.sin(a), -3.0 * lift, 0.5 * math.sin(a)), hd=(3 * math.sin(a), 2 * math.sin(a + 1.0), 1.0 * math.sin(a))),
                                                             rh=S(0.30, -0.30, 0.02 - 0.008 * lift), wd=sits["wd"], lh=S(0.40 + 0.004 * lift, 0.19, -0.26 - 0.008 * lift), ld=sits["ld"])))
    e = SITS_END
    c.key(t=e + 14, **upper(dict(shifted(sits, ch=(2, 4, 0), hd=(2, 8, 0)), rh=sits["rh"], wd=sits["wd"], lh=S(0.42, 0.18, -0.25), ld=(-52, 6), lo=0.5)))
    rests = dict(shifted(sits, pel=(-0.01, 0, -0.004), ch=(3, 14, -4), hd=(6, 34, -6)), rh=S(0.28, -0.30, -0.04), wd=(150, 82), lh=S(0.34, 0.20, -0.33), ld=(-58, -6), lo=0.9)
    c.key(t=e + 40, **upper(rests))
    c.key(t=c.frames, **upper(rests))
    # Down on the right knee first, then he lets himself back on the ground beside it.
    c.key(t=0, fl=READY["fl"], fr=READY["fr"])
    c.step("l", 2, 11, knee["fl"][:3], lift=0.02, out=8)
    c.key(t=9, fr=READY["fr"][:3] + (28, 0.016))
    c.key(t=11, fr=(-0.28, -0.16, -50, 34, 0.030))
    c.key(t=15, fr=(-0.29, -0.16, -30, 44, 0.040))
    c.key(t=20, fr=knee["fr"], fl=knee["fl"])
    c.key(t=148, fr=knee["fr"], fl=knee["fl"])
    c.key(t=156, fr=(-0.16, -0.22, -30, 50, 0.04))
    c.key(t=168, fr=(0.12, -0.30, -48, 10, 0.03), fl=(0.30, 0.18, 18, 0, 0.02))
    c.key(t=176, fr=sits["fr"], fl=sits["fl"])
    c.key(t=c.frames, fr=sits["fr"], fl=sits["fl"])
    return c
