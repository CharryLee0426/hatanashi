"""The people of the keep. A monk who reads a list, and those who get up when he comes to their name; and the two men of Genkei's who do what they are told, and stop when somebody
calls them by what they are called.

What has to be read:
  monk_muster        no weapon in his hands: a white sheet before his face, and two pieces of wood that strike, slowly. Whoever sees that has a second and a half
  down_rise          a dead man lifts his head first
  attendant_rush     he stamps, twice, upright, the blade level at his hip. The third time he is already running
  attendant_guard    the bamboo comes up out of the floor before him, and he is gone behind it
  attendant_listens  the blade sinks. His head goes round to where his name has come from
  ally_shield_spear  one of ours, behind the same bamboo
  ally_holds_spear   one of ours with his shaft across somebody's chest
"""
from mathutils import Vector

import anim_styles
from anim_bake import GROUND, Shown
from anim_keys import Clip, sphere as S
from anim_moves import free, move, run_down, upper
from anim_moves_bundle import BEHIND, BUNDLE_READY
from anim_moves_drum import drum_death_back, drum_death_front
from anim_moves_bundle import bundle_death_back, bundle_death_front
from anim_pose import moved, shifted, shoulders
from anim_rig import Weapon, direction
from anim_style_bundle import BUNDLE, BUNDLE_GUARD, SHORT, stood
from anim_style_charger import CHARGER_READY
from anim_style_katana import KATANA
from anim_style_naginata import NAGINATA, NAG_READY
from anim_style_spear import SPEAR_READY


# --- He reads the list -----------------------------------------------------------------------------------------------------------------------------------

ROLL = Weapon("SM_NameRoll_A", 0.0120, 0.150, -0.150, tilt=4, level=True)
CLAPPER = Weapon("SM_Clapper_A", 0.0140, 0.120, -0.120, tilt=0, round=True)
OPENS, STRIKES, SHUTS = 20, (30, 45, 60, 74, 87), 104          # frames: the sheet is there, the wood strikes, the sheet is gone
# He stands it up beside his right foot: it runs down through his hand until the cap is on the floor. As one pose, for the thing stands where his hand was.
PROPS = dict(NAG_READY, pel=(-0.01, 0.0, -0.045), pelr=(6, 2, 0), ch=(-6, 5, 0), hd=(-14, 10, 0), lg=0.0, lh=S(0.18, 0.28, -0.36), ld=(20, -10), rh=S(0.29, -0.27, -0.16), wd=(0, 89), edge=(1.0, 0.0, 0.0), er=12, el=16)
HAND = shoulders(PROPS) + direction(*PROPS["rh"][:2]) * PROPS["rh"][2]
SLIPS = HAND.z - (1.000 - 0.42)          # metres; the hand has it 0.42 behind the pivot, and the cap is a metre behind that
STOOD = ((0.0, 0.0, 1.0), (1.0, 0.0, 0.0), (HAND.x, HAND.y, 1.000))
SHORTER = Weapon("SM_Naginata_A", 0.0165, 1.350, -1.000, slide=-0.42 + SLIPS, tilt=14)


@move("monk_muster", "naginata", even=True, lead=0.0, off=ROLL,
      shows=[Shown(NAGINATA, "main", "hand_r", 0, 9, read=0, run=-SLIPS), Shown(Weapon("SM_Naginata_A", 0.0165, 1.350, -1.000), None, GROUND, 10, 118, worn=STOOD),
             Shown(SHORTER, "main", "hand_r", 119, 130, read=119, run=SLIPS), Shown(NAGINATA, "main", "hand_r", 131, None, read=131),
             Shown(CLAPPER, "main", "hand_r", OPENS, SHUTS, read=OPENS), Shown(ROLL, "off", "hand_l", OPENS, SHUTS, read=OPENS, grows=(0.25, 6, 0.0))])
def monk_muster(c, L):
    """He stands his weapon on its cap like a man who has time. A sheet out of the case at his hip, two pieces of wood out of his sleeve; he reads, and after each name the wood strikes
    once. The last one is the name of the man who gets up."""
    r = NAG_READY
    reads = dict(r, pel=(-0.01, 0.0, -0.045), pelr=(6, 2, 0), ch=(6, 5, 0), hd=(6, 14, 0), fl=(-0.08, 0.13, 26, 0, 0), fr=(0.08, -0.13, -10, 0, 0), lg=0.0,
                 lh=S(0.42, 0.13, 0.02), ld=(-90, 4), le=(0.0, 0.0, -1.0), el=16, rh=S(0.30, -0.25, -0.16), wd=(58, 26), edge=(0.0, 0.0, 0.0), er=12)
    c.key(t=0, pose=r)
    c.key(t=4, lg=0.0)
    c.key(t=9, **dict(upper(PROPS), le=(0, 0, 0)))
    c.key(t=10, **dict(upper(PROPS), ro=0.3))
    c.key(t=OPENS - 4, rh=S(0.17, -0.20, -0.40), wd=(60, 0), edge=(0, 0, 0), ro=0.4, lh=S(0.10, 0.27, -0.46), ld=(-60, 10), le=(0.0, 0.0, -1.0), hd=(8, 26, 0))
    c.key(t=OPENS, ro=0.0, rh=S(0.24, -0.22, -0.34), wd=(60, 10), lh=S(0.24, 0.20, -0.30), ld=(-80, 6))
    c.key(t=OPENS + 7, **upper(reads))
    for i, t in enumerate(STRIKES):
        big = 1.0 + 0.6 * (i == len(STRIKES) - 1)
        c.key(t=t - 6, rh=S(0.31, -0.29, -0.10 + 0.06 * big), wd=(50, 40), hd=(9 - 3 * i, 13 + 2 * i, 0), ch=(7, 5 - 1.5 * big, 0))
        c.key(t=t - 1, rh=S(0.32, -0.22, -0.20 - 0.03 * big), wd=(64, 12), hd=(9 - 3 * i, 16 + 2 * i, 0), ch=(5, 5 + 2.0 * big, 0))
        c.key(t=t + 3, rh=S(0.31, -0.24, -0.17), wd=(60, 22))
    c.key(a=0.0, hd=(-4, 2, 0), ch=(4, 3, 0))                                   # and he looks over the edge, at him who gets up
    c.key(t=SHUTS - 6, hd=(-2, 4, 0), lh=S(0.36, 0.18, -0.14), ld=(-80, 6))
    c.key(t=SHUTS, lh=S(0.14, 0.27, -0.42), ld=(-60, 0), le=(0.0, 0.0, -1.0), rh=S(0.20, -0.24, -0.36), wd=(50, 0), ro=0.0, hd=(0, 14, 0))
    c.key(t=SHUTS + 6, ro=0.6, rh=S(0.26, -0.28, -0.24), wd=(10, 70), hd=(-6, 8, 0), lh=S(0.16, 0.28, -0.40), ld=(0, 0), le=(0, 0, 0))
    c.key(t=117, **dict(upper(PROPS), ro=0.2))
    c.key(t=119, **dict(upper(PROPS), ro=0.0))
    c.key(t=124, lg=0.0)
    c.key(t=129, lg=1.0)
    c.key(t=131, pose=r)
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("l", 3, 12, reads["fl"][:3], lift=0.03)
    c.step("r", 11, 19, reads["fr"][:3], lift=0.025)
    c.key(t=112, fl=reads["fl"], fr=reads["fr"])
    c.step("r", 113, 121, r["fr"][:3], lift=0.025)
    c.step("l", 121, 130, r["fl"][:3], lift=0.03)


# --- Somebody has read his name ------------------------------------------------------------------------------------------------------------------------------

RISES = 40


def ways_up(name, last, ready, backwards, more=None):
    """Forty ticks from the last frame of a fall to the stance. The head comes first, for he has heard something; then the arms, then one foot, and what he had in his hand he still has."""
    side = "back" if backwards else "front"
    c = Clip(f"down_rise_{name}" if not backwards else f"down_rise_back_{name}", name, frames=RISES, even=True)
    first, then = ("l", "r") if ready["fl"][0] > ready["fr"][0] else ("r", "l")
    c.key(t=0, pose=last)
    holds = lambda f, u: dict(rh=S(f, -0.31, u), lh=S(f + 0.02, 0.29, u))
    if backwards:
        c.key(t=5, hd=(10, -52, 4), ch=(10, -78, 2))
        c.key(t=11, pel=(-0.62, 0.03, -0.755), pelr=(4, -48, 1), ch=(6, -30, 2), hd=(2, 4, 2), rh=S(-0.22, -0.37, -0.36), lh=S(-0.20, 0.36, -0.37))      # stemmed against the floor
        c.key(t=18, pel=(-0.50, 0.01, -0.690), pelr=(0, -4, 0), ch=(0, 24, 0), hd=(0, 10, 0), rh=S(0.02, -0.34, -0.44), lh=S(0.04, 0.33, -0.44))
        c.key(t=25, pel=(-0.30, 0.0, -0.470), pelr=(0, 20, 0), ch=(0, 48, 0), hd=(0, 10, 0), **holds(0.30, -0.32))
        feet = ((first, 7, 15, (-0.10, None, None), 0.06), (then, 11, 19, (-0.20, None, None), 0.06))
    else:
        c.key(t=5, hd=(20, 44, 4), ch=(6, 80, 3))
        c.key(t=11, pel=(0.42, 0.01, -0.700), pelr=(-2, 66, 0), ch=(4, 54, 2), hd=(4, 14, 2), **holds(0.18, -0.34))
        c.key(t=18, pel=(0.10, 0.0, -0.520), pelr=(0, 36, 0), ch=(0, 60, 0), hd=(0, 8, 0), **holds(0.24, -0.40))
        c.key(t=25, pel=(-0.10, 0.0, -0.420), pelr=(0, 20, 0), ch=(0, 42, 0), hd=(0, 8, 0), **holds(0.30, -0.34))
        feet = ()
    half = shifted(ready, pel=(0.0, 0.0, -0.12), pelr=(0, 5, 0), ch=(0, 12, 0))
    c.key(t=33, pel=half["pel"], pelr=half["pelr"], ch=half["ch"], hd=half["hd"], ro=0.0, lo=0.0)
    c.key(t=30, lg=0.0)
    c.key(t=37, lg=ready["lg"])
    c.key(t=RISES, pose=ready)
    for control in ("ro", "lo"):
        c.key(t=16, **{control: 0.0})
    left = lambda foot: 1 if foot == "l" else -1
    if backwards:
        for foot, a, b, (f, _, _), lift in feet:
            c.step(foot, a, b, (f, 0.15 * left(foot), 12 * left(foot)), lift=lift, out=-20, land=-8)
        c.step(first, 25, 32, ready["f" + first][:3], lift=0.05)
        c.step(then, 32, 39, ready["f" + then][:3], lift=0.03)
    else:
        b = last["f" + first]
        c.key(t=9, **{"f" + first: b, "f" + then: last["f" + then], "pl": (0.1, 0.8, 0.1), "pr": (0.1, -0.8, 0.1)})
        for foot in (first, then):
            c.key(t=17, **{"f" + foot: (-0.33 + 0.02 * left(foot), 0.12 * left(foot), 6 * left(foot), 74, 0.0)})
        c.key(t=16, pl=(0, 0, 0), pr=(0, 0, 0))
        c.key(t=20, **{"f" + first: (-0.24, 0.13 * left(first), 6 * left(first), 46, 0.07)})
        c.key(t=24, **{"f" + first: (0.10, 0.14 * left(first), 4 * left(first), -4, 0.08)})
        c.key(t=27, **{"f" + first: ready["f" + first]})
        c.key(t=28, **{"f" + then: (-0.33 + 0.02 * left(then), 0.12 * left(then), 6 * left(then), 58, 0.0)})
        c.step(then, 29, 38, ready["f" + then][:3], lift=0.035, out=30)
    for t, pose in (more or {}).items():
        c.key(t=t, **pose)
    return c


def lay(name, backwards):
    """The last frame of his fall, as a pose, and how he stands."""
    style = anim_styles.STYLES[name]
    own = {"bundle": (bundle_death_front, bundle_death_back), "drum": (drum_death_front, drum_death_back)}
    clip = own[name][backwards]() if name in own else anim_styles.death(style, backwards)
    pose = {k: (v if not isinstance(v, (list, Vector)) else tuple(v)) for k, v in clip.at(float(clip.frames)).items()}
    return pose, style.ready


def rise(name, backwards):
    pose, ready = lay(name, backwards)
    return ways_up(name, pose, ready, backwards)


for name in ("katana", "spear", "bow", "gun", "pot", "shadow", "fork"):
    for backwards in (False, True):
        free(lambda name=name, backwards=backwards: rise(name, backwards))


def knees_up(name, last, ready, wall=None, low=None):
    """He has died on his knees, over what he carries, and gets up from there."""
    c = Clip(name, wall and "bundle" or "drum", frames=RISES, even=True)
    c.key(t=0, pose=last)
    c.key(t=6, hd=(4, 40, 2))
    c.key(t=14, **{k: v for k, v in shifted(dict(last, ch=ready["ch"], pelr=ready["pelr"], hd=ready["hd"]), pel=(0, 0, 0.03), ch=(0, 14, 0), pelr=(0, 5, 0)).items() if k in ("pel", "pelr", "ch", "hd")})
    if low:
        c.key(t=14, **low)
    c.key(t=16, rh=last["rh"], lh=last["lh"], wd=last["wd"], ld=last["ld"], ro=0.0, lo=0.0)
    c.key(t=27, **{k: v for k, v in shifted(ready, pel=(-0.02, 0, -0.22), ch=(0, 8, 0)).items() if k in ("pel", "pelr", "ch", "hd")})
    c.key(t=RISES, pose=ready)
    f = last["fl"]
    c.key(t=15, fl=f, fr=last["fr"])
    c.key(t=19, fl=(f[0] + 0.06, f[1], f[2], 40, 0.07))
    c.key(t=23, fl=(ready["fl"][0] * 0.6, ready["fl"][1], ready["fl"][2], -4, 0.07))
    c.key(t=26, fl=ready["fl"])
    c.key(t=28, fr=last["fr"])
    c.step("r", 29, 38, ready["fr"][:3], lift=0.035, out=60)
    return c


@free
def down_rise_drum():
    last, ready = lay("drum", False)
    return knees_up("down_rise_drum", last, ready)


@free
def down_rise_back_drum():
    last, ready = lay("drum", True)
    return knees_up("down_rise_back_drum", last, ready)


@free
def down_rise_bundle():
    """The wall lies across his way. He takes it by the handle and stems it up, and himself with it."""
    last, ready = lay("bundle", False)
    c = knees_up("down_rise_bundle", last, ready, True, dict(pel=(0.23, 0.10, -0.460), pelr=(4, 28, 0), ch=(12, 58, 6), hd=(0, 0, 0)))
    c.shows = [Shown(BUNDLE, "thing", GROUND, 0, 11, read=0), Shown(BUNDLE, "thing", "hand_l", 12, None, read=36)]
    for t in (11, 13):
        c.key(t=t, lg=1.0, **stood(0.50, -0.56, 0.0, 0.0, 87.0))
    c.key(t=20, **stood(0.49, -0.24, 3.0, 2.0, 48.0))
    c.key(t=29, **stood(0.46, 0.0, 7.0, 1.0, 12.0))
    return c


@free
def down_rise_back_bundle():
    """It lies on top of him. He pushes it up before him, foot first, and comes up behind it."""
    last, ready = lay("bundle", True)
    c = ways_up("bundle", last, ready, True)
    c.name, c.shows = "down_rise_back_bundle", []
    c.key(t=6, **stood(0.32, 0.05, 72.0, up=0.10))
    c.key(t=11, **stood(0.33, 0.05, 50.0, up=0.03))
    c.key(t=16, **stood(0.36, 0.06, 27.0))
    c.key(t=20, **stood(0.38, 0.06, 17.0))
    c.key(t=28, **stood(0.41, 0.06, 11.0))
    for t in (0, 12, 25, 30, 37):
        c.key(t=t, lg=last["lg"] if t == 0 else 1.0)
    return c


# --- Genkei's men -----------------------------------------------------------------------------------------------------------------------------------------------

LEVELLED = dict(CHARGER_READY, pel=(0.0, 0.0, -0.090), pelr=(-22, 4, 0), ch=(-30, 5, 0), hd=(0, 3, 0), rh=S(0.12, -0.24, -0.30), wd=(6, 2), edge=(0.0, 0.0, -1.0), lg=1.0, at=-0.135, er=16, el=4)


RAISED = dict(CHARGER_READY, pel=(-0.05, 0.0, -0.045), pelr=(-40, 1, 0), ch=(-56, -2, 0), hd=(0, 4, 0), rh=S(0.13, -0.27, 0.10), wd=(-164, 62), edge=(0.9, 0.0, 0.45), lg=1.0, at=-0.135, er=26, el=14)


@move("attendant_cut", "charger", strikes=("main", KATANA.tip, 0.0), home=dict(r=0.30))
def attendant_cut(c, L):
    """One cut, as he has learnt it in this hall: up out of the low stance, over his shoulder, and from there to your hip with the right foot. Nothing in it is his own."""
    r = CHARGER_READY
    c.keen = True
    c.key(t=0, pose=r)
    c.key(w=0.22, pel=(-0.05, 0, -0.090), ch=(-60, 6, 0), rh=S(-0.02, -0.40, -0.20), wd=(-156, 18), edge=(0.7, -0.2, 0.6), lg=0.0, lh=S(0.12, 0.10, -0.24), ld=(-20, 40), lo=0.5, er=20)
    c.key(w=0.46, **dict(upper(RAISED), lo=0.0))
    c.key(w=0.66, **upper(shifted(RAISED, pel=(-0.02, 0, 0.006), ch=(-4, -2, 0))))
    c.key(w=0.80, **upper(shifted(RAISED, pel=(-0.01, 0, 0.0), ch=(-5, -2, 0))))
    c.key(a=0.0, pel=(0.38, 0, -0.130), pelr=(-10, 6, 0), ch=(-14, 9, 0), hd=(0, 5, 0), rh=S(0.42, -0.13, 0.20), wd=(-12, 60), edge=(0.9, 0.2, -0.4), er=12, el=8)
    c.key(a=0.5, pel=(0.64, 0, -0.190), pelr=(6, 10, 0), ch=(10, 18, 0), hd=(0, 7, 0), rh=S(0.54, -0.04, -0.08), wd=(-2, 4), edge=(0.1, 0.3, -0.95), er=4, el=4)
    c.key(a=1.0, pel=(0.66, 0, -0.215), pelr=(12, 12, 0), ch=(24, 22, 0), rh=S(0.42, 0.10, -0.34), wd=(24, -26), edge=(-0.4, 0.4, -0.84), er=2, el=2)
    c.key(r=0.24, pel=(0.60, 0, -0.205), ch=(24, 23, 0), hd=(0, 10, 0), rh=S(0.40, 0.10, -0.36), wd=(26, -24))
    c.key(r=0.62, pel=(0.18, 0, -0.140), pelr=(-22, 9, 0), ch=(-28, 16, 0), rh=S(0.26, -0.18, -0.38), wd=(-34, -26), edge=(0.2, -0.2, -0.95), er=6)
    c.key(r=1.0, pose=r)
    c.key(w=0.70, fl=r["fl"], fr=r["fr"])
    c.step("r", dict(w=0.72), dict(a=0.25), (0.86, -0.12, -2), lift=0.055, out=24)
    c.step("l", dict(w=0.92), dict(a=0.90), (0.18, 0.13, 40), lift=0.020, out=26, land=20)
    c.key(r=0.28, fr=(0.86, -0.12, -2, 0, 0), fl=(0.18, 0.13, 40, 14, 0))
    c.step("r", dict(r=0.30), dict(r=0.60), r["fr"][:3], lift=0.045, out=-8, land=12)
    c.step("l", dict(r=0.62), dict(r=0.90), r["fl"][:3], lift=0.03, out=10)


@move("attendant_rush", "charger", lead=0.4)
def attendant_rush(c, L):
    """The order has been given, and he answers it: two stamps, upright, the blade levelled at the hip. No shoulder like the horsemen's, no weight; it is the point that comes."""
    r = CHARGER_READY
    c.key(w=0, pose=r)
    c.key(t=5, **upper(dict(LEVELLED, pel=(-0.03, 0, -0.060))))
    c.key(t=9, **upper(shifted(LEVELLED, pel=(0, 0, -0.030), ch=(0, 4, 0))))
    c.key(t=14, **upper(shifted(LEVELLED, pel=(-0.02, 0, 0.030))))
    c.key(t=19, **upper(shifted(LEVELLED, pel=(0, 0, -0.035), ch=(0, 5, 0))))
    c.key(t=30, **upper(shifted(LEVELLED, pel=(-0.14, 0, -0.130), pelr=(-14, 8, 0), ch=(-20, 16, 0), rh=(0, 0, -0.02))))
    c.key(t=37, **upper(shifted(LEVELLED, pel=(-0.13, 0, -0.145), pelr=(-14, 9, 0), ch=(-22, 18, 0), rh=(0, 0, -0.02))))
    low = dict(LEVELLED, pel=(0.0, 0.0, -0.150), pelr=(-26, 18, 0), ch=(-36, 32, 0), hd=(0, 16, 0), rh=S(0.16, -0.20, -0.32), wd=(5, 5))
    front, rear = r["fl"], (-0.34, -0.14, -60, 26, 0)
    # the stamps are the right foot's
    c.key(t=0, fr=r["fr"], fl=front)
    c.key(t=4, fr=(-0.24, -0.15, -54, 0, 0.15))
    c.key(t=8, fr=(-0.22, -0.15, -54, 0, 0.0))
    c.key(t=11, fr=(-0.22, -0.15, -54, 0, 0.0))
    c.key(t=15, fr=(-0.24, -0.15, -54, 0, 0.18))
    c.key(t=19, fr=(-0.24, -0.15, -54, 0, 0.0))
    c.key(t=24, fr=(-0.24, -0.15, -54, 0, 0.0))
    c.key(t=28, fr=(-0.29, -0.145, -58, 20, 0.03))
    c.key(t=32, fr=rear)
    c.key(w=1.0, fr=rear, fl=front)
    run_down(c, L, low, front, rear, stop_at=0.30, bounds=1)
    c.key(r=0.05, pel=(L - 0.13, 0, -0.245), pelr=(-24, 9, 0), ch=(-32, 20, 0), hd=(0, 12, 0), rh=S(0.14, -0.20, -0.30), wd=(5, 6))
    c.key(r=0.14, pel=(L + 0.02, 0, -0.31), pelr=(-20, 12, 0), ch=(-22, 30, 2), hd=(0, 16, 0), rh=S(0.34, -0.12, -0.32), wd=(3, -4))
    c.key(r=0.30, pel=(L + 0.05, 0, -0.28), ch=(-20, 34, 2), hd=(0, 22, 0), rh=S(0.32, -0.12, -0.36), wd=(3, -10))
    c.key(r=0.46, pel=(L + 0.04, 0, -0.27), ch=(-20, 30, 2), hd=(0, 18, 0), rh=S(0.31, -0.12, -0.36), wd=(3, -9))
    c.key(r=0.70, pel=(L + 0.01, 0, -0.16), pelr=(-30, 8, 0), ch=(-38, 14, 0), hd=(0, 8, 0), rh=S(0.12, -0.24, -0.36), wd=(6, 24), edge=(0.5, 0, -0.8))
    c.key(r=0.84, rh=S(0.04, -0.27, -0.34), wd=(10, 92), edge=(-0.4, -0.3, -0.8), pel=(L, 0, -0.14), ch=(-46, 14, 0))
    c.key(r=1.0, pose=moved(r, f=L))
    c.key(r=0.025, fl=(L + 0.34, 0.13, 4, -10, 0.0), fr=(L - 0.50, -0.10, -30, 40, 0.06))
    c.key(r=0.07, fl=(L + 0.36, 0.13, 4, 0, 0.0), fr=(L - 0.34, -0.15, -50, 12, 0.0))
    c.key(r=0.11, fr=(L - 0.28, -0.15, -54, 0, 0.0), fl=(L + 0.36, 0.13, 4, 0, 0))
    c.step("l", dict(r=0.62), dict(r=0.76), (r["fl"][0] + L, r["fl"][1], r["fl"][2]), lift=0.05)
    c.step("r", dict(r=0.78), dict(r=0.92), (r["fr"][0] + L, r["fr"][1], r["fr"][2]), lift=0.05)


UP_AT, DROPS_AT = 18, 324                    # frames: the bamboo stands; he lets go of it
RISEN, SUNK = (0.08, 10, -1.05, "x"), (0.08, -9, -1.05, "x")       # it lies along its X; the foot is on the floor from the first frame to the last
HOLDS = dict(CHARGER_READY, pel=(-0.12, 0.0, -0.430), pelr=(-20, 14, 0), ch=(-26, 26, 1), hd=(2, 10, 0), fl=(0.12, 0.13, 4, 0, 0), fr=(-0.42, -0.17, -40, 56, 0),
             lg=1.0, lh=S(0.36, 0.14, -0.10), ld=(180, 80), at=0.0, el=16, rh=S(0.10, -0.34, -0.30), wd=(4, 52), edge=(0.6, 0.0, -0.8), er=10, rg=0.0, ow=1.0, rat=0.0, **stood(0.44, 0.05, 2.0))


@move("attendant_guard", "charger", even=True, thing=BUNDLE, lead=0.0,
      shows=[Shown(KATANA, "main", "hand_r"), Shown(BUNDLE, "thing", GROUND, 8, DROPS_AT + 3, read=UP_AT + 8, grows=RISEN), Shown(BUNDLE, "thing", GROUND, DROPS_AT + 4, DROPS_AT + 13, read=UP_AT + 8, grows=SUNK)])
def attendant_guard(c, L):
    """Down on one knee, the left hand to the floor, and what it brings up is a wall. After that there is nothing of him to be seen but the blade over its shoulder. At the end he pushes it
    back to where it came from."""
    r = CHARGER_READY
    c.key(t=0, pose=dict(r, lg=0.0, lh=S(0.10, -0.12, -0.44), ld=(-30, 20), rg=0.0, ow=1.0, rat=0.0, **stood(0.44, 0.05, 2.0)))
    c.key(t=6, pel=(-0.08, 0.02, -0.300), pelr=(-24, 16, 0), ch=(-22, 40, 4), hd=(4, 14, 0), lh=S(0.34, 0.20, -0.44), ld=(150, 40), lg=0.6, rh=S(0.04, -0.32, -0.34), wd=(-20, 40), edge=(0.5, 0, -0.8), er=8)
    c.key(t=UP_AT - 3, lg=1.0)
    c.key(t=UP_AT, **upper(HOLDS))
    c.key(t=UP_AT + 4, **upper(shifted(HOLDS, pel=(0, 0, -0.02), ch=(0, 4, 0))))
    for i, t in enumerate(range(40, 320, 35)):
        c.key(t=t, **upper(shifted(HOLDS, pel=(0, 0, 0.010 * (i % 2)), ch=(0, -3 * (i % 2), 0), hd=(0, -2 * (i % 2), 0))))
    c.key(t=DROPS_AT, **upper(HOLDS))
    c.key(t=DROPS_AT + 4, lg=0.0, lh=S(0.44, 0.14, -0.06), ld=(60, 60), lo=0.8, el=10)
    c.key(t=DROPS_AT + 14, pel=(-0.04, 0.0, -0.250), pelr=(-32, 12, 0), ch=(-40, 20, 0), hd=(0, 8, 0), lh=S(0.24, 0.06, -0.34), ld=(-40, 20), lo=0.2, rh=S(0.02, -0.28, -0.36), wd=(10, 92), edge=(-0.4, -0.3, -0.8))
    c.key(t=DROPS_AT + 22, lg=0.0, lh=S(0.10, -0.12, -0.44), ld=(-30, 20))
    c.key(t=360, pose=dict(r, lg=0.0, lh=S(0.10, -0.12, -0.44), ld=(-30, 20)))
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("r", 1, 9, (-0.42, -0.17, -40), lift=0.03, out=30, land=50)
    c.key(t=11, fr=HOLDS["fr"])
    c.step("l", 9, 16, HOLDS["fl"][:3], lift=0.025)
    c.key(t=DROPS_AT + 6, fl=HOLDS["fl"], fr=HOLDS["fr"])
    c.step("l", DROPS_AT + 8, DROPS_AT + 17, r["fl"][:3], lift=0.03)
    c.step("r", DROPS_AT + 20, DROPS_AT + 32, r["fr"][:3], lift=0.03, out=50)


@free
def attendant_listens():
    """Jinsuke, somebody has said. The blade comes down from his shoulder and hangs, he stands up out of the crouch, and his head goes round to his left, slowly. For a moment it is
    someone else who stands there. Then he remembers where he is."""
    c = Clip("attendant_listens", "charger", frames=60)
    r = CHARGER_READY
    hears = dict(r, pel=(0.0, 0.0, -0.045), pelr=(-8, 1, 0), ch=(2, -1, 0), hd=(34, -4, -5), rh=S(0.07, -0.27, -0.46), wd=(-6, -48), edge=(0.5, 0.0, -0.8), lg=0.0, lh=S(0.08, 0.29, -0.45), ld=(6, 10), lo=0.7, er=2, el=2)
    c.key(t=0, pose=r)
    c.key(t=4, hd=(6, -4, 0), pel=(-0.01, 0, -0.10))
    c.key(t=8, lg=0.0, lh=S(0.10, 0.06, -0.44), ld=(-10, 10), lo=0.5)
    c.key(t=15, **upper(hears))
    c.key(t=24, **upper(shifted(hears, hd=(8, 0, -1), ch=(4, -2, 0), pel=(0, 0, 0.006))))
    c.key(t=40, **upper(shifted(hears, hd=(6, 3, 0), ch=(4, 0, 0))))
    c.key(t=47, hd=(4, 8, 0), pel=(0.0, 0, -0.080), ch=(-20, 8, 0), pelr=(-22, 4, 0), rh=S(0.08, -0.29, -0.42), wd=(20, 0), edge=(0.4, 0, -0.9), lg=0.0, lh=S(0.12, 0.10, -0.42), ld=(-10, 10), lo=0.3)
    c.key(t=54, rh=S(0.02, -0.28, -0.40), wd=(24, 96), edge=(-0.4, -0.3, -0.8))
    c.key(t=55, lg=0.2)
    c.key(t=60, pose=r)
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("r", 6, 15, (-0.12, -0.13, -34), lift=0.025)
    c.key(t=42, fr=(-0.12, -0.13, -34, 0, 0), fl=r["fl"])
    c.step("r", 44, 54, r["fr"][:3], lift=0.025)
    return c


# --- The friends -------------------------------------------------------------------------------------------------------------------------------------------

@free
def ally_shield_spear():
    """A friend with a spear who has been told to stand before Sakichi: he has left the spear, and what he puts there is the bamboo. The legs go on by themselves when he has to move. It comes
    up when his hand is where it will hold it, and not on the way there."""
    c = Clip("ally_shield_spear", "bundle", frames=84, loop_from=20, shows=[Shown(SHORT, "main", "hand_r"), Shown(BUNDLE, "thing", "hand_l", 8, None, read=20, grows=(0.08, 11, -1.05, "x"))])
    c.key(t=0, pose=shifted(BUNDLE_GUARD, pel=(0, 0, -0.05), ch=(0, 8, 0)))
    c.key(t=12, pose=shifted(BUNDLE_GUARD, ch=(0, 2, 0)))
    for i in range(5):
        c.key(t=20 + 16 * i, pose=shifted(BUNDLE_GUARD, pel=(0, 0, -0.006 * (i % 2)), ch=(0, 2.0 * (i % 2), 0), hd=(0, -1.5 * (i % 2), 0)))
    return c


@free
def ally_holds_spear():
    """He has the shaft across somebody's chest and does not let him go by. Neither of them wins anything by it, and that is all that he has been asked for."""
    c = Clip("ally_holds_spear", "spear", frames=66, loop=True)
    pushes = dict(SPEAR_READY, pel=(0.05, 0.0, -0.170), pelr=(-10, 13, 0), ch=(-6, 14, 0), hd=(0, 2, 0), fl=(0.26, 0.12, 4, 0, 0), fr=(-0.34, -0.14, -34, 22, 0), rh=S(0.40, -0.30, -0.10), wd=(88, 9), lg=1.0, at=0.62, er=12, el=12)
    for u, f, turn, tip in ((0.0, 0.0, 0.0, 0.0), (0.16, 0.045, 5.0, 4.0), (0.30, 0.030, 3.0, 2.0), (0.46, -0.040, -6.0, -5.0), (0.58, -0.030, -4.0, -3.0), (0.72, 0.040, 1.0, 6.0), (0.88, 0.005, 2.0, 1.0)):
        c.key(u=u, pose=dict(shifted(pushes, pel=(0.7 * f, 0, -0.25 * abs(f)), ch=(turn, 30 * f, 0.4 * turn), wd=(0, tip)), rh=S(0.40 + f, -0.30, -0.10), fl=pushes["fl"], fr=pushes["fr"]))
    return c
