"""The swordsman of the castle town (DESIGN.md 3.1): three cuts on one beat, one that waits, and the answer to whoever keeps hitting his guard.

Every wind-up puts the blade somewhere else, so that it can be read from in front and from 12 metres: up beside the right ear, out to the left,
over the head with the knee up, straight up like a flagpole (the held one), over the left shoulder (the answer).

The end of a cut is the beginning of the next, to the millimetre: the string is one movement in three clips. In these the core gives him no lunge,
so he rocks: back on the rear leg while the blade goes up, out over the front knee while it falls. That is the beat the player learns. Only the answer
carries him.
"""
from anim_keys import sphere as S
from anim_moves import finish_sword, move, upper
from anim_moves_shadow import rides
from anim_pose import over, shifted
from anim_style_katana import KATANA_GUARD, KATANA_READY

TIP = ("main", 0.780, 0.0)                    # the point has to be where the core strikes
DROP = 40                                     # the tick at which the held blow lets its shoulder fall: `tracking` of move_duelist_held

# After the first cut: the blade has gone past the left hip.
LEFT_LOW = dict(KATANA_READY, pel=(0.28, 0.02, -0.180), pelr=(24, 10, 0), ch=(44, 18, -5), hd=(2, 5, 0), fr=(0.64, -0.10, 0, 0, 0), fl=(-0.04, 0.12, 34, 0, 0),
                rh=S(0.20, 0.27, -0.31), wd=(98, -20), edge=(-0.6, -0.5, -0.6), er=12)
# After the second: it has come up on the right and stands behind the shoulder.
RIGHT_HIGH = dict(KATANA_READY, pel=(0.34, -0.01, -0.115), pelr=(-14, 2, 0), ch=(-32, -2, 5), hd=(2, 5, 0), fr=(0.76, -0.10, 0, 0, 0), fl=(0.10, 0.12, 34, 0, 0),
                  rh=S(0.14, -0.26, 0.26), wd=(52, 122), edge=(0.6, 0.1, 0.7), er=20, el=14)


# The sign that the next blow is his, the same one that the twins give (DESIGN.md 4.2): half a step forward, and the blade goes straight up beside
# his ear. The clip `duel_ready` holds it while he waits; its pose has to stay equal to this one, for the cut goes on from there.
SIGN = dict(KATANA_READY, pel=(0.10, 0.0, -0.115), pelr=(-10, 5, 0), ch=(-18, 5, 1), hd=(0, 5, 0), fr=(0.38, -0.105, -4, 0, 0), rh=S(0.20, -0.20, 0.06),
            wd=(12, 90), edge=(0.95, 0.0, 0.1), er=24)
UP = 11                                       # the tick at which it is up


@move("duel_cut_1", "katana", of="duelist_cut_1", strikes=TIP, even=True, sign=UP)
def cut_1(c, L):
    """Half a step, the blade up: now it is he. It leans back beside his right cheek, and falls from the shoulder to the left hip."""
    c.keen = True
    r = KATANA_READY
    c.key(w=0, pose=r)
    c.key(t=5, **upper(dict(shifted(r, pel=(0.05, 0, -0.01), ch=(-9, -2, 0)), rh=S(0.31, -0.13, -0.10), wd=(6, 66), edge=(0.8, 0.0, -0.4), er=14)))
    c.key(t=UP, **upper(SIGN))
    c.key(w=0.52, pel=(0.05, -0.01, -0.110), pelr=(-19, 3, 0), ch=(-36, 0, 3), hd=(1, 4, 0), rh=S(0.13, -0.26, 0.09), wd=(-96, 77), edge=(0.9, 0.2, 0.3), er=26, el=14)
    c.key(w=0.78, pel=(0.01, -0.02, -0.115), pelr=(-27, 2, 0), ch=(-52, -3, 5), hd=(2, 3, 0), rh=S(0.09, -0.28, 0.08), wd=(-118, 66), edge=(0.9, 0.2, 0.4), er=26, el=16)
    c.key(a=0.0, pel=(0.30, 0, -0.150), pelr=(-4, 8, 0), ch=(-12, 14, 1), hd=(0, 5, 0), rh=S(0.44, -0.14, 0.10), wd=(-30, 38), edge=(0.6, 0.6, -0.4), er=10, el=8)
    c.key(a=0.5, pel=(0.52, 0, -0.205), pelr=(10, 12, 0), ch=(12, 24, -2), rh=S(0.53, 0.0, -0.08), wd=(8, 2), edge=(0, 0.75, -0.65), er=6, el=4)
    c.key(a=1.0, pel=(0.50, 0.01, -0.210), pelr=(18, 12, 0), ch=(28, 25, -4), rh=S(0.41, 0.15, -0.26), wd=(50, -22), edge=(-0.6, 0.5, -0.6))
    c.key(r=1.0, pose=LEFT_LOW)
    c.step("r", 1, UP - 1, SIGN["fr"][:3], lift=0.035, out=10.0, land=-4.0)
    c.step("r", dict(w=0.68), dict(a=0.2), LEFT_LOW["fr"][:3], lift=0.05, out=20)
    c.trail("l", LEFT_LOW["fl"][:3], w=0.86, r=0.7)


@move("duel_cut_2", "katana", of="duelist_cut_2", strikes=TIP, even=True)
def cut_2(c, L):
    """It turns over on the left, points at whoever stands beside him, and rises through the middle."""
    c.keen = True
    c.key(w=0, pose=LEFT_LOW)
    c.key(w=0.50, pel=(0.13, 0.04, -0.205), pelr=(34, 10, 0), ch=(64, 14, -6), hd=(6, 5, 0), rh=S(0.07, 0.35, -0.20), wd=(124, 2), edge=(0.5, -0.8, -0.3), er=28)
    c.key(w=0.72, pel=(0.12, 0.04, -0.210), pelr=(36, 10, 0), ch=(68, 14, -6), rh=S(0.05, 0.35, -0.19), wd=(128, 4), edge=(0.5, -0.8, -0.3))
    c.key(a=0.0, pel=(0.42, 0.01, -0.180), pelr=(14, 10, 0), ch=(26, 18, -2), hd=(2, 5, 0), rh=S(0.44, 0.16, -0.14), wd=(46, -4), edge=(0.7, -0.65, 0.3), er=20)
    c.key(a=0.5, pel=(0.65, 0, -0.175), pelr=(-4, 11, 0), ch=(-6, 21, 1), rh=S(0.54, -0.02, -0.04), wd=(-6, 8), edge=(0, -0.85, 0.5), er=14)
    c.key(a=1.0, pel=(0.60, 0, -0.150), pelr=(-16, 6, 0), ch=(-28, 9, 4), rh=S(0.38, -0.26, 0.10), wd=(-56, 36), edge=(-0.6, -0.5, 0.6))
    c.key(r=1.0, pose=dict(RIGHT_HIGH, wd=(-128, 58)))
    c.step("r", dict(w=0.52), dict(a=0.2), RIGHT_HIGH["fr"][:3], lift=0.045)
    c.step("l", dict(r=0.0), dict(r=0.80), RIGHT_HIGH["fl"][:3], lift=0.02)


@move("duel_cut_3", "katana", of="duelist_cut_3", strikes=TIP, even=True)
def cut_3(c, L):
    """Over the head with the knee up, and straight down with the whole weight. He stays down there: this is when he can be had."""
    c.keen = True
    r = KATANA_READY
    c.key(w=0, pose=RIGHT_HIGH)
    c.key(w=0.44, pel=(0.14, 0.01, -0.050), pelr=(0, -6, 0), ch=(-8, -14, 1), hd=(0, 8, 0), rh=over(0.05, 0.41), wd=(4, 126), edge=(0.75, 0, 0.65), er=20, el=20)
    c.key(w=0.70, pel=(0.14, 0.02, -0.040), pelr=(2, -7, 0), ch=(-6, -18, 0), hd=(0, 9, 0), rh=over(0.03, 0.42), wd=(2, 134), edge=(0.7, 0, 0.7))
    c.key(a=0.0, pel=(0.34, 0, -0.110), pelr=(2, 8, 0), ch=(0, 10, 0), rh=S(0.44, -0.04, 0.20), wd=(1, 76), edge=(1, 0, 0.1), er=8, el=8)
    c.key(a=0.5, pel=(0.50, 0, -0.200), pelr=(3, 15, 0), ch=(4, 26, 0), hd=(0, 9, 0), rh=S(0.53, -0.03, -0.09), wd=(1, 8), edge=(0.1, 0, -1))
    c.key(a=1.0, pel=(0.50, 0, -0.265), pelr=(3, 18, 0), ch=(6, 36, 0), hd=(0, 12, 0), rh=S(0.44, -0.02, -0.31), wd=(1, -26), edge=(-0.4, 0, -0.9))
    c.key(r=0.08, pel=(0.49, 0, -0.275), pelr=(3, 18, 0), ch=(6, 39, 0), hd=(0, 14, 0), rh=S(0.40, -0.02, -0.35), wd=(1, -32), edge=(-0.5, 0, -0.85))
    c.key(r=0.40, pel=(0.44, 0, -0.265), pelr=(3, 17, 0), ch=(6, 36, 0), hd=(0, 12, 0), rh=S(0.40, -0.02, -0.35), wd=(1, -27), edge=(-0.5, 0, -0.85))
    finish_sword(c, L, r, settle=0.72, wd=(2, 10))
    c.step("r", dict(w=0.26), dict(a=0.3), (0.78, -0.10, 0), lift=0.17, out=34)
    c.trail("l", (0.08, 0.13, 32), w=0.90)
    c.step("r", dict(r=0.38), dict(r=0.56), (0.44, -0.10, -2), lift=0.04)
    c.step("l", dict(r=0.55), dict(r=0.74), (-0.20, 0.12, 34), lift=0.045)
    c.step("r", dict(r=0.74), dict(r=0.96), (0.20, -0.10, -4), lift=0.03)


@move("duel_held", "katana", of="duelist_held", strikes=TIP, even=True)
def held(c, L):
    """He takes a step back and lifts the sword until it stands straight up over his head, as tall as he can make himself, and then he
    does nothing at all. At tick 40 the right shoulder falls, the blade leans over with it, and now it comes."""
    c.keen = True
    r = KATANA_READY
    high = dict(pel=(-0.07, 0, -0.020), pelr=(-20, -3, 0), ch=(-22, -9, 0), hd=(0, 7, 0), rh=S(0.15, -0.03, 0.40), wd=(0, 95), edge=(1, 0, 0.1), er=22, el=22)
    down = dict(pel=(-0.13, -0.05, -0.175), pelr=(-30, 6, 5), ch=(-50, 6, 17), hd=(0, 5, 4), rh=S(-0.02, -0.29, 0.12), wd=(-134, 48), edge=(0.7, 0.2, 0.6), er=30, el=10)
    c.key(w=0, pose=r)
    c.key(t=9, pel=(-0.05, 0, -0.080), pelr=(-10, 2, 0), ch=(-12, 0, 0), rh=S(0.28, -0.03, 0.08), wd=(0, 72), edge=(0.9, 0, -0.3), er=14, el=14)
    c.key(t=19, **high)
    c.key(t=DROP - 1, **dict(high, pel=(-0.07, 0, -0.014), wd=(0, 97)))
    c.key(t=DROP + 6, **down)
    c.key(t=DROP + 11, **dict(down, pel=(-0.135, -0.05, -0.185), ch=(-54, 6, 18), wd=(-137, 45)))
    c.key(a=0.0, pel=(0.40, 0, -0.150), pelr=(0, 12, 0), ch=(-6, 18, 1), hd=(0, 6, 0), rh=S(0.44, -0.10, 0.14), wd=(-20, 50), edge=(0.8, 0.4, -0.3), er=8, el=8)
    c.key(a=0.45, pel=(0.66, 0, -0.225), pelr=(10, 16, 0), ch=(12, 30, -2), hd=(0, 9, 0), rh=S(0.545, 0.0, -0.08), wd=(4, 3), edge=(0.1, 0.4, -0.9))
    c.key(a=1.0, pel=(0.67, 0, -0.275), pelr=(14, 19, 0), ch=(22, 38, -4), hd=(0, 14, 0), rh=S(0.43, 0.08, -0.32), wd=(24, -26), edge=(-0.4, 0.3, -0.9))
    c.key(r=0.10, pel=(0.64, 0, -0.280), pelr=(15, 19, 0), ch=(26, 40, -5), hd=(0, 15, 0), rh=S(0.37, 0.12, -0.36), wd=(34, -30), edge=(-0.5, 0.2, -0.85))
    c.key(r=0.32, pel=(0.56, 0, -0.260), pelr=(14, 17, 0), ch=(24, 36, -4), rh=S(0.36, 0.11, -0.36), wd=(32, -25), edge=(-0.5, 0.2, -0.85))
    finish_sword(c, L, r, settle=0.70, wd=(6, 10))
    c.step("l", 1, 9, (0.12, 0.13, 10), lift=0.035)
    c.step("r", 6, 18, (-0.30, -0.13, -48), lift=0.05)
    c.step("r", dict(t=DROP + 11), dict(a=0.25), (0.92, -0.10, 0), lift=0.10, out=36)
    c.trail("l", (0.24, 0.14, 32), w=0.96, r=0.10)
    c.step("r", dict(r=0.30), dict(r=0.52), (0.50, -0.10, -2), lift=0.045)
    c.step("l", dict(r=0.50), dict(r=0.72), (-0.20, 0.12, 34), lift=0.045)
    c.step("r", dict(r=0.72), dict(r=0.96), (0.20, -0.10, -4), lift=0.03)


@move("duel_riposte", "katana", of="duelist_riposte", strikes=TIP, even=True, lead=0.0)
def riposte(c, L):
    """Out of the guard: the blow that he has just caught has pushed the blade round over his left shoulder, and from there it comes back, with all
    of him behind it. The metre and a half of the core take four ticks, and whoever has stepped away is met on any of them: so the cut falls
    while he pushes off, and the blade stays before him, at the height of a chest, until his foot is down. Only then it runs out to the right."""
    c.keen = True
    g, r = KATANA_GUARD, KATANA_READY
    c.key(w=0, pose=g)
    c.key(w=0.42, pel=(-0.04, 0.02, -0.135), pelr=(20, 3, 0), ch=(40, 1, -5), hd=(4, 3, 0), rh=S(0.17, 0.13, 0.22), wd=(136, 58), edge=(0.7, -0.4, 0.6), er=34, el=14)
    c.key(w=0.62, pel=(-0.03, 0.02, -0.165), pelr=(23, 6, 0), ch=(46, 4, -6), rh=S(0.15, 0.15, 0.23), wd=(141, 55), edge=(0.7, -0.4, 0.6))
    c.key(w=0.80, pel=(0.13, 0.01, -0.170), pelr=(14, 9, 0), ch=(30, 12, -3), hd=(0, 5, 0), rh=S(0.33, 0.13, 0.24), wd=(72, 66), edge=(0.7, -0.6, 0.1), er=24, el=8)
    c.key(w=1.0, pelr=(-2, 13, 0), ch=(-3, 23, 1), hd=(0, 6, 0), rh=S(0.52, 0.00, -0.02), wd=(5, 8), edge=(0.1, -0.7, -0.7), er=10, el=6)
    c.key(a=0.5, pelr=(-5, 13, 0), ch=(-8, 25, 1), rh=S(0.54, -0.02, -0.06), wd=(0, 1), edge=(0, -0.6, -0.8))
    c.key(a=1.0, pelr=(-8, 13, 0), ch=(-12, 27, 2), rh=S(0.52, -0.05, -0.12), wd=(-6, -4), edge=(-0.1, -0.6, -0.8))
    c.key(r=0.08, pel=(0.50 + L, 0, -0.215), pelr=(-13, 13, 0), ch=(-22, 27, 3), rh=S(0.44, -0.16, -0.24), wd=(-30, -18), edge=(-0.4, -0.6, -0.7))
    c.key(r=0.22, pel=(0.45 + L, -0.01, -0.205), pelr=(-20, 12, 0), ch=(-36, 24, 5), rh=S(0.34, -0.27, -0.32), wd=(-60, -28), edge=(-0.7, -0.3, -0.6))
    c.key(r=0.36, pel=(0.40 + L, -0.01, -0.195), pelr=(-19, 11, 0), ch=(-34, 22, 5), rh=S(0.34, -0.27, -0.33), wd=(-58, -25), edge=(-0.7, -0.3, -0.6))
    finish_sword(c, L, r, settle=0.70, wd=(-10, 16))
    # One step of nearly two metres. The left foot pushes, comes off the ground with him, and is there again just after the right one.
    rf, lf = g["fr"], g["fl"]
    c.key(w=0, fr=rf, fl=lf)
    c.key(w=0.50, fr=rf, fl=lf)
    c.key(w=0.66, fr=(0.27, -0.10, -4, 22, 0.040), fl=(lf[0], lf[1], lf[2], 10, 0))
    c.key(w=0.84, fr=(0.46, -0.10, -2, 4, 0.085), fl=(lf[0], lf[1], lf[2], 26, 0))
    rides(c, L, pel=((0.0, (0.42, 0, -0.190)), (0.5, (0.43, 0, -0.180)), (1.0, (0.40, 0, -0.205))),
          fr=((0.0, (0.66, -0.10, 0, -10, 0.080)), (0.5, (0.72, -0.10, 0, -14, 0.070)), (1.0, (0.64, -0.10, 0, -8, 0.0))),
          fl=((0.0, (-0.18, 0.12, 34, 42, 0.0)), (0.25, (-0.24, 0.12, 34, 50, 0.030)), (0.7, (-0.26, 0.12, 34, 44, 0.060)), (1.0, (-0.14, 0.12, 34, 30, 0.020))))
    c.key(r=0.06, fr=(0.64 + L, -0.10, 0, 0, 0), fl=(-0.04 + L, 0.13, 34, 20, 0))
    c.step("l", dict(r=0.36), dict(r=0.64), (-0.20 + L, 0.12, 34), lift=0.03)
    c.key(r=0.58, fr=(0.64 + L, -0.10, 0, 0, 0))
    c.step("r", dict(r=0.60), dict(r=0.96), (0.20 + L, -0.10, -4), lift=0.03)
