"""Fire pots. The hand opens on the first tick in which the core lets the pot go; from then on it is a thing in the world, and the hand is
empty until it comes out of the bag at the right hip with the next one.
"""
from anim_bake import Shown
from anim_keys import Clip, sphere as S
from anim_moves import free, move, upper
from anim_pose import shifted
from anim_style_pot import POT, POT_IDLE, POT_READY, UP


def held(first=0, last=None, **more):
    return Shown(POT, "main", "hand_r", first, last, **more)


def next_one(c, at, r):
    """Down into the bag, thumb first, and up again with the palm under it. `at(s)` are the moments, r the pose he ends in."""
    c.key(t=at(0.0), rh=S(0.10, -0.32, -0.36), wd=(-330, -10), edge=(-0.2, -0.8, 0.5), er=20)
    c.key(t=at(0.35), rh=S(-0.10, -0.17, -0.50), wd=(-360, -30), edge=(0.1, -1, -0.1), er=34)
    c.key(t=at(0.50), rh=S(-0.10, -0.17, -0.51), wd=(-362, -30), edge=(0.1, -1, -0.2), er=34)
    c.key(t=at(0.75), rh=S(0.04, -0.30, -0.36), wd=(-395, -10), edge=(0, -0.5, -1), er=16)
    c.key(t=at(1.0), rh=r["rh"], wd=(r["wd"][0] - 360, r["wd"][1]), edge=UP, er=r["er"])


@move("pot_throw", "pot", of="bomber_throw", shows=[held(0, 40, read=0), held(66, None, read=90)])
def pot_throw(c, L):
    """The left arm goes out and points at the spot, the pot goes back over the shoulder on the flat of the hand, and he leans away from it until
    the front foot is light. Then the whole man comes over that foot, and the arm last."""
    r = POT_READY
    c.key(w=0, pose=r)
    c.key(w=0.20, pel=(-0.07, 0.0, -0.17), pelr=(-32, 8, 0), ch=(-44, 14, 6), hd=(2, 6, 0), rh=S(0.02, -0.38, -0.34), wd=(-115, -4), edge=UP, lh=S(0.40, 0.14, -0.06), ld=(-50, 30), er=4, lo=0.7)
    c.key(w=0.55, pel=(-0.17, -0.02, -0.15), pelr=(-50, 0, 6), ch=(-70, -8, 17), hd=(4, 4, 6), rh=S(-0.24, -0.41, 0.10), wd=(-200, 12), edge=(0.1, 0.2, -1), lh=S(0.40, 0.18, 0.24), ld=(-90, 60), er=14, lo=0.9)
    c.key(w=0.84, pel=(-0.20, -0.02, -0.17), pelr=(-52, -3, 7), ch=(-74, -14, 20), hd=(4, 4, 7), rh=S(-0.27, -0.40, 0.13), wd=(-207, 14), edge=(0.15, 0.2, -1), lh=S(0.38, 0.19, 0.29), ld=(-90, 64), er=16)
    c.key(w=0.94, pel=(-0.06, 0.0, -0.18), pelr=(-34, 4, 2), ch=(-52, -2, 6), hd=(2, 6, 4), rh=S(-0.20, -0.26, 0.30), wd=(-245, 10), edge=(-0.1, 0.0, -1), lh=S(0.30, 0.20, 0.06), ld=(-60, 40), er=16)
    c.key(a=0.0, pel=(0.10, 0.01, -0.15), pelr=(2, 14, -2), ch=(8, 20, -8), hd=(0, 4, -2), rh=S(0.26, -0.14, 0.44), wd=(-268, 4), edge=(-0.55, 0.0, -0.84), lh=S(0.08, 0.32, -0.24), ld=(-10, 20), er=6, lo=0.3)
    c.key(a=1.0, pel=(0.14, 0.01, -0.17), pelr=(10, 18, -3), ch=(24, 30, -10), rh=S(0.44, -0.06, 0.24), wd=(-268, 0), edge=(-0.9, 0.0, -0.2), ro=1.0)
    c.key(r=0.12, pel=(0.17, 0.02, -0.21), pelr=(20, 22, -4), ch=(44, 42, -10), hd=(0, 0, 2), rh=S(0.42, 0.14, -0.30), wd=(-262, 0), edge=(-0.5, -0.1, 0.9), lh=S(-0.12, 0.30, -0.36), ld=(20, 30), ro=0.8)
    c.key(r=0.30, pel=(0.10, 0.02, -0.18), pelr=(8, 14, -2), ch=(18, 28, -5), hd=(0, 2, 0), lh=S(0.02, 0.32, -0.38), ld=(0, 20), ro=0.4)
    c.key(r=0.62, pel=(0.0, 0.0, -0.12), pelr=(-14, 7, 0), ch=(-18, 14, 4), hd=(2, 3, 0), ro=0.0)
    c.key(r=1.0, **{k: v for k, v in r.items() if k not in ("rh", "wd", "edge", "er")})
    next_one(c, lambda s: 42 + 50 * (0.28 + 0.72 * s), r)
    c.step("r", dict(w=0.12), dict(w=0.42), (-0.30, -0.15, -62), lift=0.04)
    c.key(w=0.55, fl=(0.17, 0.12, 6, 0, 0))
    c.key(w=0.66, fl=(0.17, 0.12, 4, -14, 0.03))
    c.key(w=0.84, fl=(0.22, 0.12, 2, -22, 0.09))
    c.key(w=0.97, fl=(0.36, 0.12, 0, -10, 0.0))
    c.key(a=0.6, fl=(0.36, 0.12, 0, 0, 0.0), fr=(-0.30, -0.15, -52, 34, 0.0))
    c.key(r=0.12, fr=(-0.26, -0.15, -34, 58, 0.0))
    c.key(r=0.24, fr=(-0.26, -0.15, -34, 50, 0.0))
    c.step("r", dict(r=0.24), dict(r=0.52), r["fr"][:3], lift=0.04)
    c.step("l", dict(r=0.55), dict(r=0.88), r["fl"][:3], lift=0.04)


@move("pot_drop", "pot", of="bomber_drop", shows=[held(0, 30, read=0)])
def pot_drop(c, L):
    """No time to aim: up over his head in both hands, up on his toes, and down at his own feet. He is already on his way backwards, and the core
    lets him go six ticks later: the clip ends in the middle of the leap, the hand on its way to the bag, and the run goes on from there. The
    next pot comes out while he runs (HataAnimKit.cpp: a hand that a clip leaves empty stays so for a moment)."""
    r = POT_READY
    c.key(w=0, pose=r)
    c.key(w=0.22, pel=(-0.05, 0.0, -0.22), pelr=(-12, 12, 0), ch=(-14, 28, 0), hd=(0, -4, 0), rh=S(0.30, -0.10, -0.26), wd=(-88, 0), edge=UP, lh=S(0.31, 0.06, -0.23), ld=(-75, 62), er=10, el=10, lo=0.8)
    c.key(w=0.62, pel=(-0.07, 0.0, 0.005), pelr=(-6, -10, 0), ch=(-6, -20, 0), hd=(0, 14, 0), rh=S(0.10, -0.09, 0.42), wd=(-268, 0), edge=(-0.1, 0, -1), lh=S(0.10, 0.10, 0.42), ld=(-165, 14), er=42, el=42, lo=0.9)
    c.key(w=0.80, pel=(-0.08, 0.0, 0.010), pelr=(-6, -12, 0), ch=(-6, -24, 0), hd=(0, 16, 0), rh=S(0.06, -0.09, 0.43), wd=(-268, 0), edge=(0.0, 0, -1), lh=S(0.06, 0.10, 0.43), ld=(-168, 14))
    c.key(a=0.0, pel=(-0.12, 0.0, -0.24), pelr=(-4, 26, 0), ch=(-2, 46, 0), hd=(0, -6, 0), rh=S(0.42, -0.10, -0.24), wd=(-268, 0), edge=(-0.95, 0, 0.1), lh=S(0.40, 0.10, -0.22), ld=(-140, 66), er=16, el=16)
    c.key(a=1.0, pel=(-0.17, 0.0, -0.25), ch=(0, 44, 0), rh=S(0.36, -0.12, -0.34), wd=(-268, 0), edge=(-0.6, 0, 0.8), lh=S(0.36, 0.14, -0.30), ld=(-110, 66), ro=0.9)
    c.key(r=1.0, pel=(-0.36, 0.0, -0.15), pelr=(2, 6, 0), ch=(8, 14, -2), hd=(-4, 4, 0), rh=S(0.12, -0.33, -0.34), wd=(-268, -8), edge=(-0.4, -0.6, 0.6), lh=S(0.30, 0.24, -0.06), ld=(-50, 50), er=18, el=18, lo=0.8, ro=0.6)
    c.key(w=0.45, fl=(0.17, 0.12, 6, 0, 0), fr=(-0.20, -0.13, -46, 0, 0))
    c.key(w=0.62, fl=(0.17, 0.12, 6, 26, 0), fr=(-0.20, -0.13, -46, 30, 0))
    c.key(w=0.82, fl=(0.17, 0.12, 6, 28, 0), fr=(-0.20, -0.13, -46, 32, 0))
    c.key(a=0.0, fl=(0.17, 0.12, 6, 0, 0), fr=(-0.20, -0.13, -46, 10, 0))
    c.key(a=0.4, fr=(-0.21, -0.13, -46, 4, 0))
    c.key(r=0.35, fr=(-0.46, -0.13, -46, 8, 0.05), fl=(0.17, 0.12, 6, -8, 0))
    c.key(r=0.85, fr=(-0.58, -0.13, -46, 14, 0.0))
    c.key(r=1.0, fr=(-0.58, -0.13, -46, 8, 0.0), fl=(0.06, 0.12, 6, -12, 0.05))


@free
def pot_toss_idle():
    """He weighs it in his hand, twice, the second time a little higher, as somebody does who has done nothing else for weeks. The eyes go
    up with it and come back to you."""
    c = Clip("pot_toss_idle", "pot", frames=108, loop=True, shows=[held(0, 13, read=6), held(14, 41, read=6, hop=0.27), held(42, 69, read=6), held(70, 101, read=6, hop=0.36), held(102, None, read=6)])
    r = dict(POT_IDLE, pel=(0.0, 0.02, -0.055), pelr=(-10, 3, -3), ch=(-12, 7, 3), hd=(3, 6, 0), fl=(0.10, 0.13, 14, 0, 0), fr=(-0.08, -0.13, -36, 0, 0), rh=S(0.28, -0.21, -0.18), lh=S(0.10, 0.25, -0.46), ld=(-20, 14))

    def at(t, hand, body, look, spread=0.0):
        c.key(t=t, **dict(shifted(r, pel=(0, 0, body), ch=(0, 60 * body, 0)), rh=S(0.28, -0.21, -0.18 + hand), hd=(3 - 0.5 * max(look, 0), 6 - look, 0), ro=spread))
    at(0, 0.0, 0.0, 0)
    at(8, -0.10, -0.014, 0)
    at(14, 0.045, 0.004, 4, 0.5)
    at(20, 0.05, 0.004, 16, 1.0)
    at(30, 0.04, 0.0, 14, 1.0)
    at(41, 0.0, 0.0, 4, 0.6)
    at(47, -0.075, -0.012, 0, 0.0)
    at(56, -0.03, -0.002, -2)
    at(63, -0.12, -0.018, 0)
    at(70, 0.055, 0.006, 6, 0.5)
    at(76, 0.06, 0.006, 20, 1.0)
    at(88, 0.045, 0.0, 17, 1.0)
    at(101, 0.0, 0.0, 4, 0.6)
    at(108, 0.0, 0.0, 0)
    c.key(t=104, **dict(shifted(r, pel=(0, 0, -0.010), ch=(0, -0.6, 0)), rh=S(0.28, -0.21, -0.225), hd=(3, 5, 0), ro=0.1))
    return c
