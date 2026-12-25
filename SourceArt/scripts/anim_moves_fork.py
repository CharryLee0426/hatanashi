"""The catcher (DESIGN.md 3.3). He does not want to hurt anybody; he wants him to stand still.

What has to be read from 12 metres is one moment: up to tick 24 the fork follows, high and never quite at rest, and he walks round behind it on
short steps; then he drops by a hand's breadth and a half, draws it to the hip and does not move a finger. Now step aside.
"""
from anim_bake import GROUND, Shown
from anim_keys import Clip, sphere as S
from anim_moves import free, move
from anim_pose import shifted, tied
from anim_rig import Weapon
from anim_style_fork import FORK, FORK_READY, GRIP, LEVEL, LOOP, MOUTH

FIXED = 24                                    # `tracking` of move_grappler_hook

# He has him: the whole weight behind the shaft, the rear leg long, the head down between the shoulders. He stands as the thrust has left him, for he
# does not step again before he lets go. The mouth is 2.36 m ahead of him; for whoever is nearer or further the game slides the shaft (HataFighterFork.cpp).
HOLDS = dict(FORK_READY, pel=(0.23, 0.0, -0.225), pelr=(-17, 15, 0), ch=(-18, 24, 0), hd=(0, 4, 0), fl=(0.56, 0.14, 4, 0, 0), fr=(-0.40, -0.17, -56, 22, 0),
             rh=S(0.07, -0.21, -0.21), wd=(7.6, 6), edge=LEVEL, at=0.54, er=10)


@move("fork_hook", "fork", of="grappler_hook", strikes=("main", MOUTH, 0.0), even=True)
def hook(c, L):
    r = FORK_READY
    high = dict(pel=(0.02, 0.0, -0.045), pelr=(-22, 0, 0), ch=(-28, -1, 0), hd=(0, 5, 0), rh=S(0.10, -0.29, -0.06), wd=(6, 4), edge=LEVEL, at=0.60, er=2, el=8)
    seek = lambda t, way, up=0.0: c.key(t=t, **dict(high, pel=(0.02, 0.015 * way, -0.045 + up), rh=tied(dict(r, **high), (-28 + 6 * way, -1, 0))["rh"], ch=(-28 + 6 * way, -1, 0), wd=(6 + 7 * way, 4 - 40 * up)))
    c.key(w=0, pose=r)
    seek(8, 0.0, 0.01)
    seek(13, 1.0)
    seek(18, -1.0, 0.008)
    seek(FIXED - 1, 0.1)
    low = dict(pel=(-0.15, -0.01, -0.300), pelr=(-42, 9, 0), ch=(-58, 16, 3), hd=(0, 8, 0), rh=S(-0.19, -0.22, -0.29), wd=(6, 7), edge=LEVEL, at=0.80, er=24, el=4)
    c.key(t=FIXED + 6, **low)
    c.key(t=36, **dict(low, pel=(-0.16, -0.01, -0.306), rh=S(-0.20, -0.22, -0.29)))
    c.key(a=0.0, pel=(0.16, 0.0, -0.215), pelr=(-22, 13, 0), ch=(-26, 20, 0), hd=(0, 5, 0), rh=S(0.03, -0.22, -0.20), wd=(7, 6), at=0.58, er=12, el=4)
    c.key(a=0.45, pel=(0.26, 0.0, -0.220), pelr=(-14, 16, 0), ch=(-14, 25, 0), rh=S(0.10, -0.20, -0.19), wd=(7, 6), at=0.50, er=8)
    c.key(a=1.0, pel=(0.25, 0.0, -0.225), pelr=(-14, 16, 0), ch=(-14, 25, 0), rh=S(0.10, -0.20, -0.20), wd=(7, 5), at=0.50)
    # Nobody in it: it goes past, the iron pulls it down, and it takes him a while to heave it up again.
    c.key(r=0.12, pel=(0.24, 0.0, -0.225), pelr=(-13, 17, 0), ch=(-10, 27, 0), hd=(0, 7, 0), rh=S(0.12, -0.19, -0.22), wd=(7, 2), at=0.50)
    c.key(r=0.34, pel=(0.20, 0.01, -0.215), pelr=(-12, 18, 0), ch=(-8, 33, 0), hd=(0, 10, 0), rh=S(0.12, -0.18, -0.30), wd=(5, -13), at=0.50, er=4)
    c.key(r=0.50, pel=(0.15, 0.01, -0.205), pelr=(-14, 17, 0), ch=(-14, 31, 0), hd=(0, 9, 0), rh=S(0.06, -0.19, -0.33), wd=(6, -13), at=0.52)
    c.key(r=0.80, pel=(0.0, 0.0, -0.145), pelr=(-28, 8, 0), ch=(-36, 16, 0), hd=(0, 5, 0), rh=S(-0.03, -0.22, -0.34), wd=(6, 3), at=0.49)
    c.key(r=1.0, pose=r)
    # Short steps while the fork looks for him: he turns with it.
    c.step("l", 1, 9, (0.28, 0.15, 6), lift=0.025)
    c.step("r", 9, 17, (-0.21, -0.17, -50), lift=0.025)
    c.step("l", 16, 23, (0.25, 0.15, 6), lift=0.020)
    c.step("r", FIXED, FIXED + 6, (-0.40, -0.17, -56), lift=0.030)
    c.step("l", dict(t=36), dict(a=0.25), (0.56, 0.14, 4), lift=0.055)
    c.key(r=0.30, fr=(-0.40, -0.17, -56, 22, 0))
    c.step("r", dict(r=0.38), dict(r=0.62), r["fr"][:3], lift=0.035)
    c.step("l", dict(r=0.60), dict(r=0.94), r["fl"][:3], lift=0.035)


@free
def fork_hold():
    """Bent over the shaft he leans against somebody who does not want to stay. The same beat as `held` in the other's hands: he is thrown aside,
    comes back, is thrown to the other side, and gives nothing away."""
    c = Clip("fork_hold", "fork", frames=56, fps=30, loop=True, even=True)

    def lean(t, back, aside, lift, turn):
        p = shifted(HOLDS, pel=(-back, aside * 0.5, -0.4 * back), pelr=(turn * 0.4, 0, 0), ch=(turn, -20 * back, 0))
        p["rh"] = S(0.07 + 0.35 * back, -0.21 + aside * 0.4, -0.21 + lift)
        p.update(wd=(HOLDS["wd"][0] + turn * 0.7, 6 + 40 * lift), edge=LEVEL)
        c.key(t=t, **{k: v for k, v in p.items() if k not in ("fl", "fr")})
    lean(0, 0.0, 0.0, 0.0, 0)
    lean(7, 0.085, -0.04, 0.01, -3)
    lean(12, 0.025, -0.02, -0.01, -2)
    lean(20, 0.090, 0.05, 0.02, 4)
    lean(26, 0.015, 0.03, -0.01, 2)
    lean(38, -0.020, 0.0, 0.0, 0)
    lean(47, -0.008, 0.0, 0.0, 0)
    lean(56, 0.0, 0.0, 0.0, 0)
    c.key(t=0, fl=HOLDS["fl"], fr=HOLDS["fr"])
    for t, heel in ((8, 31), (14, 22), (21, 34), (28, 22), (56, 22)):
        c.key(t=t, fr=HOLDS["fr"][:3] + (heel, 0.0))
    return c


# --- The rope ----------------------------------------------------------------------------------------------------------------------------------

# He plants the fork beside his left shoulder, and that fist stays on it. The right hand takes the loop out of the coil at his hip, swings it back and
# up in one round, and lets it go over the shoulder.
READY_AT = dict(ob=(0.020, -0.274, 0.804), od=(4.9, 8.2), oe=(0.142, 0.020, -0.990))              # where the fork is in FORK_READY
PLANTED = dict(ob=(0.250, 0.275, 0.247), od=(5.0, 93.0), oe=(0.75, 0.66, 0.0))
LED = Weapon("SM_Sasumata_A", FORK.radius, FORK.tip, FORK.butt, **dict(GRIP, left=-46.0))          # the left fist as it lies on it in FORK_READY
STANDS, TAKES, LETS_GO, LIFTS = 13, 17, 36, 64


@move("fork_rope", "fork", of="grappler_rope", main=LOOP, thing=LED, even=True,
      shows=[Shown(LED, "thing", "hand_l", 0, STANDS, read=6), Shown(LED, "thing", GROUND, STANDS + 1, LIFTS), Shown(LED, "thing", "hand_l", LIFTS + 1, None, read=74),
             Shown(LOOP, "main", "hand_r", TAKES, LETS_GO - 1, read=28)])
def rope(c, L):
    r = FORK_READY
    c.key(t=0, pose=dict(r, **READY_AT, ow=1.0, rg=1.0, rat=0.0, rup=0.0))
    c.key(t=2, rg=1.0)
    c.key(t=3, **READY_AT, **{k: r[k] for k in ("pel", "pelr", "ch", "rh", "wd", "at")})
    c.key(t=5, rg=0.0)
    c.key(t=8, ob=(0.050, 0.070, 0.520), od=(5.0, 52.0), oe=(0.45, 0.45, -0.77))
    c.key(t=STANDS, **PLANTED, at=0.49)
    c.key(t=STANDS + 6, at=0.66)                             # the fist only slides on the shaft while that stands on the ground
    c.key(t=LIFTS - 9, at=0.66)
    # The right hand: off the shaft, across to the left hip, the coil over the other wrist, the loop out of it.
    c.key(t=9, pel=(-0.02, 0.0, -0.095), pelr=(-16, 3, 0), ch=(-4, 9, 0), hd=(0, 4, 0), rh=S(0.24, 0.10, -0.44), wd=(80, -10), er=6, ro=0.4)
    c.key(t=12, rh=S(0.17, 0.17, -0.47), wd=(100, -10), ro=0.1)
    c.key(t=TAKES, pel=(-0.03, 0.0, -0.085), pelr=(-18, 2, 0), ch=(-12, 5, 0), rh=S(0.31, 0.10, -0.34), wd=(40, -80))
    # One round, back and up. The loop hangs behind the hand all the way, as whatever is on a string does.
    c.key(t=22, pel=(-0.06, -0.02, -0.095), pelr=(-26, 1, 0), ch=(-40, 0, 5), hd=(0, 2, 0), rh=S(0.02, -0.38, -0.42), wd=(0, -60), er=0)
    c.key(t=27, pel=(-0.09, -0.02, -0.090), pelr=(-32, -2, 0), ch=(-60, -6, 8), rh=S(-0.36, -0.34, 0.02), wd=(-10, -96), er=8)
    c.key(t=31, pel=(-0.04, -0.01, -0.075), pelr=(-24, -3, 0), ch=(-44, -8, 3), rh=S(-0.16, -0.31, 0.42), wd=(-6, -170), er=14)
    c.key(a=0.0, pel=(0.14, 0.0, -0.105), pelr=(-2, 8, 0), ch=(2, 13, -2), hd=(0, 3, 0), rh=S(0.44, -0.12, 0.26), wd=(0, -282), er=6, ro=0.6)
    c.key(r=0.06, pel=(0.19, 0.0, -0.125), pelr=(4, 11, 0), ch=(14, 20, -3), rh=S(0.54, 0.00, -0.02), wd=(4, -330), ro=1.0)
    # He waits with the hand out, feels it, and hauls it in.
    c.key(r=0.24, pel=(0.17, 0.0, -0.130), ch=(12, 18, -2), hd=(0, 4, 0), rh=S(0.50, 0.05, -0.12), wd=(20, -340), ro=0.7)
    c.key(r=0.32, rh=S(0.48, 0.08, -0.20), wd=(40, -350), ro=0.1)
    c.key(r=0.50, pel=(-0.03, 0.0, -0.140), pelr=(-14, 4, 0), ch=(-26, 4, 3), rh=S(0.16, -0.12, -0.24), wd=(50, -350), er=16)
    c.key(t=LIFTS, pel=(-0.03, 0.0, -0.105), pelr=(-14, 4, 0), ch=(-6, 9, 0), rh=S(0.28, 0.12, -0.36), wd=(80, -340), er=6, ro=0.0)
    c.key(t=LIFTS + 4, rh=S(0.17, 0.17, -0.46), wd=(100, -350), ro=0.3)
    # And the fork comes down again into both hands.
    c.key(t=LIFTS, **PLANTED, at=0.49)
    c.key(t=LIFTS + 1, **PLANTED)
    c.key(t=73, ob=(0.050, 0.060, 0.520), od=(5.0, 50.0), oe=(0.45, 0.45, -0.77), rg=0.0)
    c.key(t=73, rh=S(0.10, -0.12, -0.44), wd=(30, -340), pelr=(-24, 5, 0), ch=(-26, 11, 0))
    c.key(t=78, **READY_AT, rg=0.0, **{k: r[k] for k in ("pel", "pelr", "ch", "at")})
    c.key(t=81, rg=1.0)
    c.key(r=1.0, pose=dict(r, **READY_AT, ow=1.0, rg=1.0, rat=0.0, rup=0.0))
    c.key(t=79, rh=r["rh"])
    c.step("l", dict(w=0.72), dict(a=0.2), (0.46, 0.14, 2), lift=0.06)
    c.step("r", dict(w=0.40), dict(w=0.64), (-0.34, -0.17, -58), lift=0.03)
    c.trail("r", (-0.16, -0.15, -44), w=0.96, r=0.10)
    c.step("r", dict(r=0.34), dict(r=0.52), (-0.32, -0.16, -54), lift=0.03)
    c.step("l", dict(r=0.52), dict(r=0.74), r["fl"][:3], lift=0.03)
    c.step("r", dict(r=0.74), dict(r=0.94), r["fr"][:3], lift=0.03)


@move("fork_shove", "fork", of="grappler_shove", strikes=("main", 0.27, 0.0), even=True)
def shove(c, L):
    """The shaft across the chest, and then with both arms and a whole step into whoever stands there. The U goes up on the left as he winds up:
    this one is a gate, not a fork."""
    r = FORK_READY
    bar = (0.80, 0.0, -0.60)                                  # knuckles ahead, a little down
    c.key(w=0, pose=r)
    c.key(w=0.52, pel=(-0.10, 0.0, -0.140), pelr=(-14, 0, 0), ch=(-20, -6, 0), hd=(0, 8, 0), rh=S(0.18, -0.27, -0.20), wd=(80, 22), edge=bar, at=0.52, er=30, el=20)
    c.key(w=0.78, pel=(-0.13, 0.0, -0.170), pelr=(-16, 0, 0), ch=(-24, -8, 0), hd=(0, 9, 0), rh=S(0.17, -0.28, -0.19), wd=(82, 22), edge=bar, at=0.52)
    c.key(a=0.0, pel=(0.34, 0.0, -0.165), pelr=(-4, 12, 0), ch=(-8, 16, 0), hd=(0, 5, 0), rh=S(0.42, -0.25, -0.08), wd=(86, 6), edge=bar, at=0.52, er=16, el=12)
    c.key(a=0.5, pel=(0.56, 0.0, -0.205), pelr=(0, 16, 0), ch=(0, 24, 0), rh=S(0.50, -0.25, -0.06), wd=(90, 2), edge=bar, at=0.52, er=10, el=8)
    c.key(a=1.0, pel=(0.56, 0.0, -0.215), pelr=(0, 17, 0), ch=(0, 26, 0), rh=S(0.50, -0.25, -0.08), wd=(90, 2), edge=bar, at=0.52)
    c.key(r=0.25, pel=(0.46, 0.0, -0.200), pelr=(-2, 15, 0), ch=(-4, 23, 0), hd=(0, 6, 0), rh=S(0.42, -0.25, -0.14), wd=(86, 2), edge=bar, at=0.52)
    c.key(r=0.62, pel=(0.06, 0.0, -0.140), pelr=(-22, 8, 0), ch=(-28, 13, 0), rh=S(0.10, -0.24, -0.30), wd=(34, 10), edge=(0.30, 0.55, -0.66), at=0.60)
    c.key(r=1.0, pose=r)
    c.step("r", dict(w=0.10), dict(w=0.45), (-0.28, -0.17, -50), lift=0.03)
    c.step("l", dict(w=0.74), dict(a=0.3), (0.78, 0.14, 4), lift=0.06)
    c.trail("r", (0.08, -0.17, -44), w=0.84, r=0.04)
    c.step("l", dict(r=0.24), dict(r=0.46), (0.46, 0.14, 5), lift=0.035)
    c.step("r", dict(r=0.44), dict(r=0.68), r["fr"][:3], lift=0.035)
    c.step("l", dict(r=0.68), dict(r=0.95), r["fl"][:3], lift=0.03)
