"""The matchlock: he waits with it at the cheek, fires, and loads again in three calls that the hands know by heart.

The gun is never let go of: in every frame one hand at least is closed around it, and the rows of a clip (anim_bake.Shown) say which one.
He wears a hat half a metre wide. Whatever is higher than his collar, barrel, rod or hand, has to pass beside its brim.
"""
from anim_bake import Shown
from anim_keys import Clip, sphere as S
from anim_moves import free, move, upper
from anim_pose import shifted
from anim_rig import Weapon, direction
from anim_style_gun import GUN_READY, TEPPO, TUBE

# At the cheek: side on to the enemy, the left arm stretched under the fore-end, the right elbow out as wide as an archer's.
AIM = dict(GUN_READY, pel=(-0.02, 0.0, -0.115), pelr=(-40, 3, 0), ch=(-56, 5, 0), hd=(-6, 7, 11), fl=(0.27, 0.10, 2, 0, 0), fr=(-0.24, -0.12, -62, 0, 0),
           rh=S(0.24, -0.10, 0.09), wd=(0, -1), edge=(0, 0, -1), at=0.43, ck=1.0, er=34, el=-6)


def raised(c, t, feet=True):
    """From the hip to the cheek: the weight goes to the rear foot and the chest turns before the barrel comes up, and the head goes down
    to the stock at the end, not the stock to the head."""
    r = GUN_READY
    c.key(t=0, pose=dict(r, ck=0.0))
    c.key(t=t * 0.30, **upper(dict(shifted(r, pel=(-0.035, 0, -0.035), ch=(-14, -3, 0)), hd=(0, 2, 0), rh=S(0.05, -0.25, -0.33), wd=(17, 26), ck=0.0)))
    c.key(t=t * 0.72, **upper(dict(AIM, pel=(-0.055, 0, -0.10), ch=(-54, 0, 0), hd=(-3, 2, 4), wd=(2, 7), rh=S(0.28, -0.17, 0.10), ck=0.75, er=26)))
    c.key(t=t, **upper(AIM))
    if feet:
        c.step("l", t * 0.22, t * 0.66, AIM["fl"][:3], lift=0.045)
        c.step("r", t * 0.50, t * 0.92, AIM["fr"][:3], lift=0.03)


@free
def gun_aim():
    """Up to the cheek in half a second, and then he waits, five seconds if need be. Four kilos at the end of the arms: the breath goes
    through the barrel, and he takes the weight again once in every round."""
    c = Clip("gun_aim", "gun", frames=100, fps=30, loop_from=16)
    raised(c, 14)
    for t, breath, sink in ((16, 0.0, 0.0), (28, 1.0, 0.25), (40, 0.1, 0.5), (54, 1.0, 0.9), (64, 0.0, 1.0), (72, 0.3, 0.0), (86, 1.0, 0.1), (100, 0.0, 0.0)):
        c.key(t=t, **upper(dict(shifted(AIM, pel=(0.0, 0.0, 0.006 * breath - 0.004 * sink), ch=(0.4 * breath, -1.2 * breath + 0.8 * sink, 0)), wd=(0.15 * breath, -1.0 + 0.7 * breath - 0.9 * sink), edge=(0, 0, -1))))
    return c


@move("gun_fire", "gun", of="musketeer_shot", strikes=("main", 1.08))
def gun_fire(c, L):
    """The line is fixed: he sinks into the gun and stops breathing. Then the kick: muzzle up, shoulder and hips thrown back over the rear
    foot, and the weight of the barrel brings it all down again."""
    r = GUN_READY
    still = shifted(AIM, pel=(0.035, 0, -0.050), ch=(-1, 5, 0), hd=(0, 2, 3))
    still.update(wd=(0, 0), edge=(0, 0, -1))
    c.key(w=0, pose=AIM)
    c.key(w=0.42, **upper(still))
    c.key(a=0.0, **upper(still))
    kick = shifted(AIM, pel=(-0.085, 0, -0.015), pelr=(-5, -5, 0), ch=(-10, -13, 3), hd=(-2, -9, -2))
    c.key(a=1.0, **upper(dict(shifted(kick, pel=(0.03, 0, 0)), wd=(-3, 11), edge=(0.1, 0, -1), ck=0.8)))
    c.key(r=0.10, **upper(dict(kick, wd=(-5, 19), edge=(0.2, 0, -1), ck=0.55, rh=S(0.24, -0.20, 0.12))))
    c.key(r=0.30, **upper(dict(shifted(AIM, pel=(-0.05, 0, -0.03), ch=(-3, -4, 0)), wd=(1, 7), hd=(-2, 0, 2), edge=(0.2, 0, -1), ck=0.35, rh=S(0.32, -0.28, 0.04))))
    c.key(r=0.62, **upper(dict(shifted(r, pel=(-0.02, 0, -0.02), ch=(-8, 0, 0)), hd=(0, 3, 0), wd=(17, 24), ck=0.0)))
    c.key(r=1.0, pose=dict(r, ck=0.0))
    c.step("r", dict(r=0.02), dict(r=0.22), (-0.33, -0.13, -62), lift=0.03)
    c.step("r", dict(r=0.45), dict(r=0.78), r["fr"][:3], lift=0.03)
    c.step("l", dict(r=0.62), dict(r=0.95), r["fl"][:3], lift=0.03)


@move("gun_butt", "gun", of="musketeer_butt", strikes=("main", -0.262))
def gun_butt(c, L):
    """Somebody is too close. The muzzle goes up past the left ear, the butt far back at the hip, and the rear foot drives it round into him.
    The barrel stays outside his left shoulder all the way: his own head and the hat are in the middle of the circle."""
    r = GUN_READY
    c.key(w=0, pose=r)
    coil = dict(pel=(-0.09, -0.02, -0.17), pelr=(-52, 6, 2), ch=(-80, 10, 5), hd=(4, 5, 0), rh=S(-0.02, -0.32, -0.21), wd=(-8, 70), edge=(0.6, -0.8, 0), at=0.42, er=6, el=14)
    c.key(w=0.52, **coil)
    c.key(w=0.72, **dict(coil, pel=(-0.10, -0.02, -0.185), ch=(-84, 10, 5), rh=S(-0.05, -0.32, -0.20), wd=(-14, 75)))
    c.key(a=0.0, pel=(0.28, 0.0, -0.16), pelr=(-10, 12, 0), ch=(-22, 24, 2), hd=(0, 7, 0), rh=S(0.40, -0.32, -0.12), wd=(106, 30), edge=(0.7, 0.2, 0.6), at=0.38, er=22)
    c.key(a=0.55, pel=(0.38, 0.0, -0.165), pelr=(20, 16, 0), ch=(22, 34, -2), rh=S(0.550, -0.02, -0.030), wd=(148, 20), edge=(0.3, 0.1, 0.9), at=0.36)
    c.key(a=1.0, pel=(0.39, 0.0, -0.165), pelr=(28, 15, 0), ch=(38, 31, -4), rh=S(0.525, 0.07, 0.0), wd=(159, 15), edge=(0.2, -0.1, 0.95), at=0.36)
    c.key(r=0.14, pel=(0.33, 0.01, -0.165), pelr=(32, 13, 0), ch=(46, 24, -5), rh=S(0.49, 0.10, 0.0), wd=(158, 17), edge=(0.2, -0.3, 0.9), at=0.37)
    c.key(r=0.50, pel=(0.06, 0.0, -0.135), pelr=(4, 8, 0), ch=(2, 14, 0), hd=(0, 5, 0), rh=S(0.31, -0.18, -0.24), wd=(102, 32), edge=(0.9, 0.1, 0.3), at=0.40, er=8, el=6)
    c.key(r=1.0, pose=r)
    c.step("r", dict(w=0.10), dict(w=0.42), (-0.30, -0.15, -66), lift=0.035)
    c.step("r", dict(w=0.74), dict(a=0.35), (0.42, -0.10, -10), lift=0.09, out=40)
    c.step("r", dict(r=0.26), dict(r=0.66), r["fr"][:3], lift=0.045)


# --- Three calls. The gun stands on its butt before him and leans to his chest, a little to the left of the chin. -------------------------------

MOUTH = 1.08                            # from the pivot to the muzzle; down to the butt it is 0.27
LEAN = (188.0, 83.0)
STOOD = (0.430, 0.035, 0.268)            # the pivot of the standing gun
ONTO = (0.62, 0.78, 0.0)                 # knuckles of a hand over the muzzle
LOADING = dict(GUN_READY, pel=(-0.035, 0.0, -0.070), pelr=(-10, 3, 0), ch=(-8, 13, 0), hd=(6, 19, -5), ob=STOOD, od=LEAN, oe=(1, 0.0, 0.2), ow=1.0, lg=1.0, at=0.74, rg=0.0, rat=MOUTH + 0.02,
               rh=S(0.29, -0.09, -0.06), wd=(170, 60), edge=(0.4, 0.3, 0.6), kd=ONTO, er=16, el=4, ck=0.0)
STAND = dict(fr=(-0.13, -0.13, -40, 0, 0), fl=GUN_READY["fl"])
FOOT = tuple(p - 0.265 * d for p, d in zip(STOOD, direction(*LEAN)))                       # where the end of the butt is on the ground
BELT = dict(rh=S(0.15, -0.23, -0.40), wd=(48, 12), kd=(0, 0, 0))
HELD = dict(GUN_READY, ob=STOOD, od=LEAN, oe=(1, 0.0, 0.2), ow=0.0, rg=1.0, rat=0.0, kd=(0, 0, 0), ck=0.0)


def leant(az, el):
    """The gun on the same spot of the ground, leaning another way."""
    return dict(ob=tuple(p + 0.265 * d for p, d in zip(FOOT, direction(az, el))), od=(az, el))


def slid(c, start, end, low, high):
    """The barrel slides through the left fist, evenly, as a row of Shown with `run` does."""
    for t in range(start, end + 1):
        c.key(t=t, at=low + (high - low) * (t - start) / (end - start), lg=1.0)


def third(name, main=None, shows=(), **more):
    return Clip(name, "gun", startup=70, active=0, recovery=0, main=main, thing=TEPPO, shows=list(shows), move="move_musketeer_reload", share=3, **more)


@free
def gun_reload_1():
    """Powder. The butt goes down before his foot, the hand to the belt for a charge, the stopper out with the teeth, and all of it into the
    muzzle, with a shake and a tap."""
    c = third("gun_reload_1", TUBE, [Shown(TEPPO, "thing", "hand_r", 0, 9), Shown(TEPPO, "thing", "hand_l", 10, 18, read=10, run=0.42 - 0.74), Shown(TEPPO, "thing", "hand_l", 19, None, read=50), Shown(TUBE, "main", "hand_r", 23, None, read=50)])
    up = dict(LOADING, ob=(0.31, -0.22, 0.84), od=(20, 78), oe=(0.9, -0.3, 0.2), rg=1.0, rat=0.0, ow=1.0, at=0.42, rh=S(0.17, -0.20, -0.36), wd=(20, 78), edge=(0.9, -0.3, 0.2), kd=(0, 0, 0))
    c.key(t=0, pose=dict(HELD, ob=up["ob"], od=up["od"], oe=up["oe"]))
    c.key(t=2, at=0.40, ow=0.0)
    c.key(t=9, **upper(dict(up, ch=(-14, 6, 0), hd=(0, 10, 0), pel=(-0.02, 0, -0.050))))
    c.key(t=10, rg=1.0, ob=(0.315, -0.215, 0.83))
    c.key(t=13, rg=0.0)
    c.key(t=16, od=(60, 86))
    slid(c, 10, 19, 0.42, 0.74)
    c.key(t=18, ob=tuple(p + u for p, u in zip(leant(60, 86)["ob"], (0, 0, 0.010))), oe=LOADING["oe"], pel=(-0.02, 0, -0.088), ch=(-10, 18, 0), hd=(3, 18, 0))
    c.key(t=20, **BELT, ro=0.6, er=0)
    c.key(t=22, ob=STOOD, od=LEAN)
    c.key(t=23, **BELT, ro=0.0, ch=(-14, 15, 2), hd=(-12, 22, -4), pel=(-0.035, 0, -0.070))
    c.key(t=32, rh=S(0.20, -0.075, 0.075), wd=(140, 72), kd=(0.6, 0.8, 0.1), ch=(-6, 9, 0), hd=(2, 9, 0), er=26)                       # to the teeth
    c.key(t=36, rh=S(0.24, -0.120, 0.070), wd=(132, 66), ch=(-6, 9, 0), hd=(14, 5, 0))
    c.key(t=44, rh=S(0.27, -0.065, 0.075), wd=(58, -42), kd=(0.5, 0.7, 0.4), ch=(-6, 14, 0), hd=(8, 14, -6), pel=(-0.035, 0, -0.070), er=44)
    for t, up_, tilt in ((48, 0.0, -56), (51, 0.020, -46), (54, 0.0, -58), (57, 0.020, -46), (60, 0.0, -58)):
        c.key(t=t, rh=S(0.27, -0.065, 0.075 + up_), wd=(58, tilt))
    c.key(t=61, kd=(0.5, 0.7, 0.4), er=44)
    c.key(t=70, pose=dict(LOADING, **STAND))
    c.step("r", 4, 16, STAND["fr"][:3], lift=0.03)
    c.key(t=70, **STAND)
    return c


# The ramrod of the gun is nine tenths of the gun master's. Pulled out by its end, thrown up through the fist, and held 0.37 m from the end that goes in.
ROD_END, ROD = (Weapon("SM_Ramrod_A", 0.0110, 0.950, -0.200, slide=v / 0.9, tilt=24, scale=0.90, round=True) for v in (0.80, 0.19))


@free
def gun_reload_2():
    """Ball. From the pouch into the muzzle; the rod out from under the barrel, up over his head and down, two strokes from as high as the arm
    goes; and the rod back where it was."""
    up, down = MOUTH + 0.37, MOUTH + 0.06
    c = third("gun_reload_2", ROD, [Shown(TEPPO, "thing", "hand_l", 0, None, read=30), Shown(ROD_END, "main", "hand_r", 19, 25, read=22), Shown(ROD_END, "main", "hand_r", 26, 31, read=26, run=0.61),
                                    Shown(ROD, "main", "hand_r", 32, 55, read=40), Shown(ROD, "main", "hand_r", 56, 61, read=56, run=-0.61), Shown(ROD_END, "main", "hand_r", 62, 65, read=63)])
    aside = leant(247, 80)                                                                  # the muzzle beside his right shoulder, and his head away from it
    body = lambda t, low, yaw, pitch, look, **more: c.key(t=t, pel=(-0.02, 0.02, low), ch=(yaw, pitch, -7), hd=(6, look, -5), **more)
    c.key(t=0, pose=dict(LOADING, **STAND))
    c.key(t=5, **BELT, ch=(-13, 17, 2), hd=(-8, 26, 0), ro=0.4)
    c.key(t=12, rh=S(0.28, -0.06, 0.020), wd=(182, 72), kd=ONTO, ch=(-6, 12, 0), hd=(4, 16, 0), ro=0.3, er=26, rg=0.0, rat=MOUTH + 0.02, ob=STOOD, od=LEAN)
    c.key(t=15, rh=S(0.28, -0.05, 0.010), wd=(186, 75), kd=ONTO, ro=0.7, rg=0.0)
    body(19, -0.080, -8, 12, 14, rg=1.0, rat=MOUTH + 0.02, ro=0.0, er=20)
    body(26, -0.015, -3, 6, 8, rat=MOUTH + 0.44, **aside)
    body(33, -0.015, -4, 5, 9, rat=up + 0.01)
    body(39, -0.140, -8, 15, 13, rat=down)
    c.key(t=41, rat=down)
    body(45, -0.070, -10, 6, 10, rat=MOUTH + 0.32)
    body(49, -0.150, -8, 17, 14, rat=down - 0.02)
    c.key(t=50, rat=down - 0.02)
    body(56, -0.020, -6, 5, 8, rat=up + 0.01, **aside)
    body(63, -0.070, -10, 9, 10, rat=MOUTH + 0.10, rg=1.0, ro=0.0, **aside)
    c.key(t=65, rat=MOUTH + 0.03, rg=1.0, hd=(4, 14, -2))
    c.key(t=70, pose=dict(LOADING, **STAND))
    return c


@free
def gun_reload_3():
    """Fire. The gun comes up level under the ribs, a pinch of powder into the pan, the lid shut, the match into the cock, and he bends down and
    blows on it until it glows. Then he takes hold again."""
    c = third("gun_reload_3", None, [Shown(TEPPO, "thing", "hand_l", 0, 7, read=0, run=0.74 - 0.44), Shown(TEPPO, "thing", "hand_l", 8, 14, read=10), Shown(TEPPO, "thing", "hand_r", 15, 23, read=19), Shown(TEPPO, "thing", "hand_l", 24, 57, read=40), Shown(TEPPO, "thing", "hand_r", 58, None, read=70)])
    level = dict(LOADING, pel=(-0.03, 0.0, -0.105), pelr=(-22, 5, 0), ch=(-26, 17, 0), hd=(-8, 34, 0), ob=(0.230, -0.198, 0.982), od=(16, 7), oe=(0, 0.25, -1), at=0.40, rat=0.0, kd=(0, 0, 0))
    c.key(t=0, pose=dict(LOADING, **STAND))
    slid(c, 0, 8, 0.74, 0.44)
    c.key(t=4, **leant(110, 87), hd=(2, 18, 0), ch=(-14, 17, 0), pel=(-0.01, 0, -0.095))
    c.key(t=9, **upper({k: v for k, v in dict(LOADING, ob=(0.42, -0.03, 0.66), od=(60, 84), rh=S(0.24, -0.16, -0.36), wd=(60, 60), edge=(1, 0, 0), hd=(0, 14, 0), ch=(-10, 9, 0), rat=0.0, kd=(0, 0, 0)).items() if k != "at"}))
    c.key(t=13, rg=1.0, rat=0.0, ob=(0.32, -0.12, 0.83), od=(40, 62), oe=(0.8, 0.3, -0.5), at=0.44)
    c.key(t=15, at=0.44)
    c.key(t=23, **upper(dict(level, rg=1.0)))
    c.key(t=25, rg=1.0, at=0.40)
    c.key(t=31, rg=0.0, rh=S(0.15, -0.23, -0.36), wd=(40, 8), kd=(0, 0, 0), ro=0.3, er=0)
    c.key(t=37, rh=S(0.31, -0.17, -0.19), wd=(52, -20), er=30, ro=0.3)
    c.key(t=40, rh=S(0.31, -0.16, -0.205), wd=(52, -28), ro=0.5, ch=(-26, 18, 0), hd=(-8, 36, 0))
    c.key(t=43, rh=S(0.31, -0.17, -0.185), wd=(52, -14), ro=0.2, ch=(-26, 20, 0), hd=(-9, 38, 0))
    c.key(t=48, rh=S(0.25, -0.17, -0.24), ch=(-28, 33, 0), hd=(-14, 47, -4), pel=(-0.05, 0, -0.12), ro=0.3)                                     # he blows on the match
    c.key(t=53, ch=(-28, 34, 0), hd=(-14, 48, -4), pel=(-0.05, 0, -0.12), rg=0.0, ro=0.4, ob=level["ob"], od=level["od"], oe=level["oe"], ow=1.0)
    c.key(t=57, rg=1.0, ro=0.0, ch=(-26, 20, 0), hd=(-6, 20, 0))
    c.key(t=61, ow=0.4)
    c.key(t=70, pose=dict(HELD, ob=level["ob"], od=level["od"], oe=level["oe"], ro=0.0))
    c.key(t=50, fr=STAND["fr"])
    c.step("r", 52, 67, GUN_READY["fr"][:3], lift=0.03)
    return c
