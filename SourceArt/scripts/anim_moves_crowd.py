"""People who do not fight: a soldier who stands, one who looks round, a prisoner whose hand stops, a villager who runs, a row that kneels, and two
who have come to burn a village with torches that do not burn.
"""
import math

from anim_bake import GROUND, Shown
from anim_gait import locomotion
from anim_hub import HUB, KNEEL, SQUAT, STAND, quiet
from anim_keys import Clip, sphere as S
from anim_moves import free
from anim_pose import BODY, shifted
from anim_rig import Weapon
from anim_style_gun import TUBE
from anim_style_spear import SPEAR

SHAFT = Shown(SPEAR, "thing", GROUND)
CHARGE = Weapon(TUBE.asset, TUBE.radius, 0.065, -0.045, slide=-0.028, round=True)          # by its lower end: in the middle of a fist nobody sees it
# The butt stands on the ground beside the right foot and stays there; he leans on the shaft a little, because nobody is looking.
SENTRY = dict(STAND, pel=(0.0, -0.022, -0.028), pelr=(-3, 1, 2.0), ch=(-5, 3, -2), hd=(4, 3, 1), fl=(0.05, 0.115, 16, 0, 0), fr=(-0.02, -0.115, -14, 0, 0),
              ob=(0.245, -0.275, 0.950), od=(168, 85.5), oe=(0.75, 0.55, 0), ow=1.0, rg=1.0, rat=0.0, rh=S(0.20, -0.25, -0.34), wd=(150, 86), lh=S(0.05, 0.27, -0.46), ld=(-6, 10), lo=0.25, ro=0.0, er=8)


def stand(c, t, sway=0.0, look=0.0, breath=0.0, **more):
    c.key(t=t, pose=dict(shifted(SENTRY, pel=(0.0, 0.016 * sway, 0.003 * breath), pelr=(0, 0, 1.6 * sway), ch=(2.0 * sway + 0.10 * look, -1.4 * breath, -1.2 * sway), hd=(look, 0, 0)), **more))


def sentry(name, frames, **more):
    return Clip(name, "hub", frames=frames, fps=30, thing=SPEAR, shows=[SHAFT], **more)


@free
def soldier_stand():
    """The weight goes from one leg to the other and back; twice he looks along the line."""
    c = sentry("soldier_stand", 200, loop=True)
    for t, sway, look, breath in ((0, 0, 0, 0), (26, 0.2, 0, 1), (50, 0.7, 10, 0), (74, 1.0, 14, 1), (98, 0.9, 12, 0), (122, 0.1, -6, 1), (146, -0.5, -16, 0), (172, -0.4, -10, 1), (200, 0, 0, 0)):
        stand(c, t, sway, look, breath)
    return c


@free
def soldier_turn():
    """Somebody has said something behind him. First the eyes, then the head, then the shoulders, and a half step so that he can see; he looks for
    as long as it takes to count, and turns back slower than he turned."""
    c = sentry("soldier_turn", 96, even=True)                              # (his fist turns round the shaft, which stays where it is)
    stand(c, 0)
    stand(c, 5, 0.1, 14)
    stand(c, 13, 0.3, 46, 0.3)
    c.key(t=22, pose=dict(shifted(SENTRY, pel=(-0.03, 0.02, -0.004), pelr=(38, 0, 1.0), ch=(52, -2, 1)), hd=(80, 2, 2), lh=S(-0.02, 0.27, -0.45), ld=(20, 10), oe=(0.88, 0.2, 0)))
    c.key(t=34, pose=dict(shifted(SENTRY, pel=(-0.03, 0.025, -0.002), pelr=(42, 0, 1.5), ch=(60, -3, 1)), hd=(88, 2, 3), lh=S(-0.02, 0.27, -0.45), ld=(20, 10), oe=(0.88, 0.2, 0)))
    c.key(t=58, pose=dict(shifted(SENTRY, pel=(-0.03, 0.025, -0.004), pelr=(41, 0, 1.5), ch=(58, -1, 1)), hd=(86, 6, 1), lh=S(-0.02, 0.27, -0.45), ld=(20, 10), oe=(0.88, 0.2, 0)))
    stand(c, 78, 0.2, 18, 0.5)
    stand(c, 96)
    for t in (0, 14):
        c.key(t=t, fl=SENTRY["fl"], fr=SENTRY["fr"])
    c.step("l", 14, 24, (-0.09, 0.14, 62), lift=0.035)
    c.step("l", 62, 74, SENTRY["fl"][:3], lift=0.03)
    c.key(t=96, fl=SENTRY["fl"], fr=SENTRY["fr"])
    return c


@free
def captive_hold():
    """He hands up a charge of powder, and between his hand and the other's something stops him. The arm stays out; it is the tube that begins to
    shake. He does not look at the gun, he looks at his own hand."""
    c = Clip("captive_hold", "hub", frames=150, fps=30, loop=True, main=CHARGE, shows=[Shown(CHARGE, "main", "hand_r")])
    pose = dict(STAND, pel=(0.02, -0.01, -0.085), pelr=(-8, 5, 0), ch=(-14, 17, 2), hd=(-2, 9, -3), fl=(0.05, 0.10, 10, 0, 0), fr=(-0.10, -0.11, -26, 0, 0),
                rh=S(0.52, -0.06, -0.05), wd=(-72, 8), edge=None, lh=S(0.26, 0.02, -0.27), ld=(-80, 20), lo=0.4, ro=0.25, er=6)
    for i in range(51):
        u = i / 50
        a = 2 * math.pi * u
        shake = max(0.0, math.sin(a - 0.6)) ** 2                    # it comes, and he masters it
        jitter = 0.0055 * shake * (1 if i % 2 else -1)
        c.key(u=u, pose=dict(shifted(pose, pel=(0, 0, 0.002 * math.sin(a)), ch=(0, -1.2 * math.sin(a) - 0.8 * math.sin(2 * a), 0), hd=(0, 2.5 * math.sin(a - 0.4), 0)),
                             rh=S(0.52, -0.06 + jitter * 0.6, -0.05 + jitter - 0.012 * shake), wd=(-72 + 260 * jitter, 8 + 420 * jitter)))
    return c


@free
def villager_flee():
    """Bent over what he has picked up, the free arm rowing."""
    pose = dict(BODY, pel=(0.0, 0.0, -0.09), ch=(0, 13, 0), hd=(0, -6, 0), rh=S(0.14, -0.30, -0.20), wd=(40, 46), lh=S(0.24, 0.04, -0.20), ld=(-78, 26), ro=0.3, lo=0.3)
    c = locomotion(HUB, "run", "f", pose, arms=1.7)
    c.name = "villager_flee"
    c.keys["lh"] = [(t, S(0.24, 0.04 + 0.008 * math.sin(2 * math.pi * t / c.frames), -0.20 - 0.012 * math.cos(4 * math.pi * t / c.frames))) for t, _ in c.keys["lh"]]
    return c


@free
def crowd_kneel():
    """Down with the hands flat before the knees and the forehead almost on them. The back rises and sinks; once somebody's fingers draw together."""
    c = Clip("crowd_kneel", "hub", frames=170, fps=30, loop=True, palms=True)
    pose = dict(KNEEL, pel=(-0.14, 0.0, -0.630), pelr=(0, 74, 0), ch=(0, 104, 0), hd=(0, 16, 0), fl=(-0.46, 0.09, -4, 158, 0.075), fr=(-0.46, -0.09, 4, 158, 0.075), 
                rh=S(0.32, -0.25, -0.196), wd=(82, 4), lh=S(0.30, 0.26, -0.196), ld=(-82, 4), kd=(1.0, 0.0, 0.10), kf=(1.0, 0.0, 0.10), ro=2.0, lo=2.0, er=50, el=50)
    for i in range(9):
        a = 2 * math.pi * i / 8
        c.key(u=i / 8, pose=dict(pose, ch=(0.6 * math.sin(a), 104 - 1.4 * math.sin(2 * a), 0), hd=(1.5 * math.sin(a), 16 + 1.5 * math.sin(2 * a - 0.5), 0)))
    c.key(u=0.40, ro=2.0)
    c.key(u=0.47, ro=1.55)
    c.key(u=0.60, ro=1.60)
    c.key(u=0.70, ro=2.0)
    return c


# --- The saltpeter shed ------------------------------------------------------------------------------------------------------------------------

DIGS = dict(SQUAT, pelr=(4, 20, 0), hd=(4, 30, 0), rh=S(0.36, -0.13, -0.36), wd=(72, -8), kd=(0.70, 0.0, -0.70), lh=S(0.34, 0.12, -0.17), ld=(-62, -4), ro=0.5, lo=0.5)


def squatting(name, frames, changes):
    c = Clip(name, "hub", frames=frames, fps=30, loop=True)
    c.key(t=0, fl=DIGS["fl"], fr=DIGS["fr"])
    for u, more in changes:
        p = shifted(DIGS, **{k: v for k, v in more.items() if k in ("ch", "hd", "pel", "pelr")})
        p.update({k: v for k, v in more.items() if k not in ("ch", "hd", "pel", "pelr")})
        c.key(u=u, pose={k: v for k, v in p.items() if k not in ("fl", "fr")})
    return c


@free
def earth():
    """The one who boils saltpeter takes some of the black earth at his feet, rubs it before his eyes and lets it fall. He does not look up."""
    up = dict(rh=S(0.35, -0.05, -0.10), wd=(70, 24), kd=(0.88, 0.20, 0.30))
    return squatting("earth", 190, [
        (0.00, {}), (0.10, dict(ch=(-4, 7, 0), hd=(-5, 5, 0), rh=S(0.36, -0.17, -0.44), wd=(66, -12), kd=(0.50, 0.0, -0.86), ro=0.8)), (0.17, dict(ch=(-4, 8, 0), hd=(-5, 5, 0), rh=S(0.36, -0.16, -0.455), wd=(66, -12), kd=(0.50, 0.0, -0.86), ro=0.3)),
        (0.32, dict(ch=(2, -4, 0), hd=(-6, -2, 4), ro=0.35, **up)), (0.38, dict(ch=(2, -4, 0), hd=(-6, -2, 5), ro=0.15, **up)), (0.44, dict(ch=(2, -4, 0), hd=(-6, -2, 5), ro=0.40, **up)),
        (0.50, dict(ch=(2, -4, 0), hd=(-6, -1, 5), ro=0.15, **up)), (0.56, dict(ch=(2, -4, 0), hd=(-6, -1, 4), ro=0.40, **up)),
        (0.68, dict(ch=(1, -1, 0), hd=(-4, 3, 1), rh=S(0.38, -0.10, -0.22), wd=(74, 0), kd=(0.95, 0.0, -0.20), ro=1.0)), (0.80, dict(ch=(-1, 1, 0), hd=(0, 2, 0), ro=0.8)), (0.90, {})])


@free
def earth_talk():
    """He lifts his face for as long as it takes to say it, and once he holds up the back of the hand it is about."""
    shown = dict(rh=S(0.43, -0.12, -0.08), wd=(80, 8), kd=(0.95, 0.0, 0.25), ro=1.5)
    return squatting("earth_talk", 200, [
        (0.00, dict(ch=(0, -12, 0), hd=(0, -34, 0))), (0.09, dict(ch=(2, -13, 0), hd=(3, -39, 2))), (0.27, dict(ch=(4, -14, 0), hd=(-2, -36, -2), **shown)), (0.38, dict(ch=(4, -14, 0), hd=(-3, -30, -1), **shown)),
        (0.48, dict(ch=(3, -13, 0), hd=(2, -38, 2), rh=S(0.42, -0.12, -0.11), wd=(78, 6), kd=(0.96, 0.0, 0.10), ro=1.2)), (0.62, dict(ch=(0, -11, 0), hd=(0, -35, 0))),
        (0.76, dict(ch=(-2, -10, 0), hd=(4, -28, -3), lh=S(0.40, 0.15, -0.12), ld=(-50, 10), lo=0.9)), (0.90, dict(ch=(0, -12, 0), hd=(0, -36, 1)))])


# --- Sugino: torches that have lain in the river ---------------------------------------------------------------------------------------------

TORCH = Weapon("SM_Torch_A", 0.0140, 0.640, -0.220, tilt=12, round=True)
DROP = Weapon("SM_WaterDrop_A", 0.0030, 0.007, -0.015)
BESIDE = dict(STAND, lh=S(0.05, 0.27, -0.46), ld=(-6, 10), lo=0.4, ro=0.0)
# The one with the gap in his teeth has it before him and looks at the end that ought to burn: up at his chest, below the mouth, for while he talks
# the box with his words covers him to the belt. The lean one lets it hang.
HELD_OUT = dict(BESIDE, pel=(0.0, -0.015, -0.032), pelr=(-6, 2, 1.0), ch=(-10, 7, -1), hd=(14, 13, 2), rh=S(0.28, -0.20, -0.29), wd=(48, 32), er=8)
HANGING = dict(BESIDE, pel=(0.0, 0.020, -0.034), pelr=(3, 0, -2.0), ch=(4, 6, 2), hd=(-3, 5, -2), fl=(0.05, 0.11, 18, 0, 0), fr=(-0.06, -0.12, -20, 0, 0), rh=S(0.11, -0.275, -0.47), wd=(14, -58), er=6)


def dripping(name, pose, frames, tip, beats, changes, loose):
    """`tip` is where the water leaves the torch; it falls from there to the ground. `beats`: the frames in which a drop comes off."""
    fall = tip[2] / 0.115                                             # as far as it goes in a frame, on the way as a whole
    rows = [Shown(DROP, "thing", GROUND, t, t + max(int(round(fall)), 2), read=t, run=tip[2] - 0.02) for t in beats]
    c = Clip(name, "hub", frames=frames, fps=30, loop=True, main=TORCH, thing=DROP, shows=[Shown(TORCH, "main", "hand_r")] + rows)
    c.key(t=0, ob=tip, od=(0, -90), oe=(1, 0, 0), ow=1.0, rg=0.0, lg=0.0)
    for i in range(8):                                                # breath and weight; the torch moves less than he does
        a = 2 * math.pi * i / 8
        c.key(u=i / 8, pel=(pose["pel"][0], pose["pel"][1] + 0.005 * loose * math.sin(a), pose["pel"][2] + 0.0025 * math.sin(2 * a)))
    for u, more in changes:
        p = shifted(pose, **{k: v for k, v in more.items() if k in ("ch", "hd", "pelr")})
        p.update({k: v for k, v in more.items() if k not in ("ch", "hd", "pelr")})
        p.pop("pel")
        c.key(u=u, pose=p)
    return c


@free
def torch_held():
    """He holds it out and looks at its end, and then at whoever stands there, as if the answer came from them."""
    return dripping("torch_held", HELD_OUT, 156, (0.700, 0.160, 1.290), (6, 31, 49, 84, 112, 139), [
        (0.00, {}), (0.14, dict(ch=(-1, 1, 0), hd=(2, 2, 1))), (0.30, dict(ch=(0, -1, 0), hd=(-6, -2, 0))), (0.42, dict(ch=(2, -2, 0), hd=(-17, -10, -3))),
        (0.60, dict(ch=(2, -1, 0), hd=(-16, -9, -2))), (0.74, dict(ch=(0, 1, 0), hd=(1, 1, 1))), (0.88, dict(ch=(-1, 0, 0), hd=(1, 0, 2)))], 1.0)


@free
def torch_held_talk():
    """And while he speaks he turns it over, as one looks at a tool that has been broken by somebody else."""
    return dripping("torch_held_talk", HELD_OUT, 150, (0.700, 0.160, 1.290), (9, 40, 78, 101, 133), [
        (0.00, dict(hd=(-13, -8, 0))), (0.10, dict(ch=(2, -2, 0), hd=(-16, -12, 3))), (0.22, dict(ch=(-1, 2, 0), hd=(-6, -3, -2))),
        (0.36, dict(ch=(2, 0, 0), hd=(-15, -9, -4), lh=S(0.20, 0.24, -0.33), ld=(-20, 30), lo=0.9)), (0.50, dict(ch=(3, -1, 0), hd=(-18, -11, 2), lh=S(0.22, 0.25, -0.30), ld=(-10, 36), lo=1.0)),
        (0.66, dict(ch=(0, 1, 0), hd=(-9, -4, 3))), (0.82, dict(ch=(-1, 1, 0), hd=(-14, -7, 0)))], 1.0)


@free
def torch_down():
    """It hangs from his hand, and it is not his fault either."""
    return dripping("torch_down", HANGING, 164, (0.480, -0.175, 0.228), (3, 22, 57, 70, 98, 125, 150), [
        (0.00, {}), (0.18, dict(ch=(1, -1, 0), hd=(6, -2, 1))), (0.40, dict(ch=(0, -1, 0), hd=(10, 0, 2))), (0.58, dict(ch=(-1, 1, 0), hd=(-4, 6, 0))), (0.80, dict(ch=(-1, 0, 0), hd=(-7, 4, -1)))], 1.6)


@free
def torch_down_talk():
    return dripping("torch_down_talk", HANGING, 150, (0.480, -0.175, 0.228), (12, 37, 81, 96, 130), [
        (0.00, {}), (0.12, dict(ch=(-2, -4, 0), hd=(0, -6, 4), lh=S(0.24, 0.24, -0.28), ld=(-20, 34), lo=0.9)), (0.24, dict(ch=(-3, -2, 0), hd=(3, 1, -2), lh=S(0.27, 0.25, -0.25), ld=(-10, 42), lo=1.0)),
        (0.38, dict(ch=(0, 2, 0), hd=(0, 7, -3))), (0.56, dict(ch=(2, 0, 0), hd=(4, 0, 3))), (0.78, dict(ch=(1, 1, 0), hd=(-2, 3, 0)))], 1.6)
