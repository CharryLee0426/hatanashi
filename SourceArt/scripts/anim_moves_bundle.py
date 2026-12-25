"""The bundle of bamboo. It is the weight that moves, and the man who hangs on it: before every push he has to get it off the ground, after
every push it runs away with him, and when his guard breaks it drags him down with it. His left hand never leaves the handle.
"""
from anim_bake import GROUND, Shown
from anim_keys import Clip, sphere as S
from anim_moves import free, move, run_down, upper
from anim_pose import moved, shifted
from anim_style_bundle import BUNDLE, BUNDLE_GUARD, BUNDLE_READY, stood


@move("bundle_press", "bundle", of="shield_press", strikes=("thing", 0.0, 0.52))
def bundle_press(c, L):
    """He sinks behind it, takes it on the shoulder and tears it off the ground, all of it, leaning back into his face; hangs there; and runs.
    Then its foot bites, it swings off to his left, and for as long as he wrestles with it he has no wall."""
    r = BUNDLE_READY
    c.key(w=0, pose=r)
    c.key(w=0.26, pel=(-0.10, -0.03, -0.31), pelr=(-22, 20, 0), ch=(-24, 34, 2), hd=(2, 14, 0), rh=S(0.16, -0.28, -0.34), wd=(10, -6), el=26, **stood(0.42, 0.05, 13.0))
    c.key(w=0.56, pel=(-0.19, -0.03, -0.17), pelr=(-24, -4, 0), ch=(-30, -4, 3), hd=(2, 2, 0), rh=S(-0.12, -0.32, -0.16), wd=(8, 22), el=30, **stood(0.36, 0.05, 25.0, up=0.17))
    c.key(w=0.82, pel=(-0.22, -0.03, -0.22), pelr=(-24, -2, 0), ch=(-32, -2, 3), hd=(2, 2, 0), rh=S(-0.14, -0.32, -0.15), wd=(8, 24), **stood(0.34, 0.05, 28.0, up=0.15))
    rear = (-0.40, -0.19, -52, 24, 0)
    c.step("r", dict(w=0.30), dict(w=0.54), (rear[0], rear[1], rear[2]), lift=0.05)
    c.key(w=0.80, fr=rear)
    runs = dict(r, pel=(0.10, -0.01, -0.17), pelr=(-8, 24, 0), ch=(-10, 44, 0), hd=(2, 14, 0), rh=S(0.05, -0.33, -0.22), wd=(6, 2), el=34)
    runs = {k: v for k, v in runs.items() if k not in ("ob", "od", "oe")}
    run_down(c, L, runs, r["fl"], rear, stop_at=0.24, bounds=1)
    last = c.time(a=0.84)                                    # the last push of the right foot is the one it brakes from: it stays there, behind him
    push = [k for k in c.keys["fr"] if k[0] <= last]
    c.keys["fr"] = push
    spot = push[-1][1][:3]
    c.key(a=0.86, fr=spot + (34, 0.0))
    c.key(a=0.98, fr=spot + (50, 0.0))
    c.key(a=0.0, **stood(0.52, 0.02, 6.0, up=0.10))
    for k in range(1, 9):                                    # it goes before him at the capsule's own pace, a hand's breadth off the ground
        s = k / 8
        c.key(a=s, **stood(0.69 + L * s, 0.01, 1.0 - 5.0 * s, up=0.07 + 0.02 * (k % 2)))
    o = lambda f, *rest, **more: stood(L + f, *rest, **more)
    c.key(r=0.12, pel=(L + 0.10, 0.04, -0.24), pelr=(8, 26, 0), ch=(16, 44, -8), hd=(4, 18, -4), rh=S(-0.02, -0.40, -0.10), wd=(-40, 10), el=20, **o(0.76, -0.06, -7.0, 12.0, 14.0))
    c.key(r=0.34, pel=(L + 0.02, 0.12, -0.26), pelr=(16, 18, -4), ch=(34, 30, -14), hd=(2, 10, -8), rh=S(-0.12, -0.42, -0.02), wd=(-62, 16), el=10, **o(0.66, -0.02, -4.0, 34.0, 33.0))
    c.key(r=0.52, pel=(L - 0.04, 0.06, -0.24), pelr=(4, 14, 0), ch=(14, 22, -8), hd=(2, 8, -4), rh=S(-0.02, -0.38, -0.16), wd=(-30, 12), **o(0.58, -0.03, 2.0, 22.0, 21.0))
    c.key(r=1.0, pose=moved(r, f=L))
    c.key(r=0.05, fl=(L + 0.34, 0.16, 10, -8, 0.0))
    c.key(r=0.12, fl=(L + 0.38, 0.17, 14, 0, 0.0))
    c.step("r", dict(a=1.0), dict(r=0.16), (L - 0.40, -0.20, -42), lift=0.03, land=10.0)
    c.step("l", dict(r=0.50), dict(r=0.72), (r["fl"][0] + L, r["fl"][1], r["fl"][2]), lift=0.05)
    c.step("r", dict(r=0.72), dict(r=0.95), (r["fr"][0] + L, r["fr"][1], r["fr"][2]), lift=0.04)


@move("bundle_jab", "bundle", of="shield_jab", strikes=("main", 0.93))
def bundle_jab(c, L):
    """The spear goes up beside the bamboo, elbow high, the point looking down over the edge; then it comes out past the wall. The wall stays."""
    r = BUNDLE_READY
    c.key(w=0, pose=r)
    cocked = dict(pel=(-0.15, -0.20, -0.12), pelr=(-40, 2, 0), ch=(-64, 2, 6), hd=(3, 6, 6), rh=S(-0.18, -0.30, 0.26), wd=(8, -9), er=46, el=8, **stood(0.44, 0.09, 7.0, 4.0))
    c.key(w=0.52, **cocked)
    c.key(w=0.74, **dict(cocked, pel=(-0.17, -0.21, -0.13), rh=S(-0.21, -0.30, 0.27), wd=(8, -10)))
    c.key(a=0.0, pel=(-0.02, -0.18, -0.17), pelr=(-8, 12, 0), ch=(-12, 22, 4), hd=(2, 8, 4), rh=S(0.31, -0.24, 0.05), wd=(11, -10), er=22, el=20, **stood(0.45, 0.09, 6.0, 4.0))
    c.key(a=0.5, pel=(0.01, -0.17, -0.18), pelr=(4, 12, 0), ch=(12, 20, 2), rh=S(0.48, -0.20, -0.03), wd=(15, -8), er=10, **stood(0.47, 0.09, 5.0, 4.0))
    c.key(a=1.0, pel=(0.02, -0.17, -0.18), pelr=(4, 12, 0), ch=(14, 20, 2), rh=S(0.48, -0.20, -0.04), wd=(15, -8))
    c.key(r=0.14, pel=(0.0, -0.17, -0.18), ch=(12, 19, 2), rh=S(0.46, -0.21, -0.05), wd=(14, -7), **stood(0.47, 0.09, 5.0, 3.0))
    c.key(r=0.52, pel=(-0.06, -0.13, -0.15), pelr=(-16, 9, 0), ch=(-22, 15, 4), rh=S(0.06, -0.33, -0.22), wd=(6, 6), er=8, **stood(0.44, 0.07, 9.0))
    c.key(r=1.0, pose=r)
    c.step("r", dict(w=0.76), dict(a=0.4), (-0.26, -0.21, -34), lift=0.03)
    c.step("r", dict(r=0.30), dict(r=0.72), r["fr"][:3], lift=0.03)


# --- Set down, and taken up again ---------------------------------------------------------------------------------------------------------------

STANDS = stood(0.47, 0.05, 2.0)
BEHIND = dict(BUNDLE_READY, pel=(0.0, 0.0, -0.400), pelr=(-22, 12, 0), ch=(-26, 24, 0), hd=(4, 10, 0), fl=(0.24, 0.20, 10, 0, 0), fr=BUNDLE_READY["fr"][:2] + (-42, 50, 0),        # he turns on the ball of the right foot, it stays
              rh=S(0.16, -0.36, -0.14), wd=(-20, 86), er=10, el=24, **STANDS)


def taken_up(c, start, length):
    """From behind the standing bundle back under its weight: down into the knees, then the back lifts it."""
    at = lambda s: start + s * length
    c.key(t=at(0.0), **upper(BEHIND))
    c.key(t=at(0.30), **upper(dict(BEHIND, pel=(-0.04, -0.03, -0.36), ch=(-24, 32, 0), hd=(4, 14, 0), el=18, **stood(0.47, 0.05, 3.0))))
    c.key(t=at(0.62), **upper(dict(BUNDLE_READY, pel=(-0.14, -0.05, -0.15), ch=(-28, 4, 3), hd=(3, 0, 0), **stood(0.43, 0.06, 15.0, up=0.05))))
    c.key(t=at(1.0), pose=BUNDLE_READY)
    c.key(t=at(0.05), fl=BEHIND["fl"], fr=BEHIND["fr"])
    c.key(t=at(0.20), fr=BEHIND["fr"])
    c.key(t=at(0.62), fr=BUNDLE_READY["fr"])
    c.step("l", at(0.55), at(0.92), BUNDLE_READY["fl"][:3], lift=0.04)


@move("bundle_plant", "bundle", of="shield_plant", shows=[Shown(BUNDLE, "thing", "hand_l", 0, 19, read=6), Shown(BUNDLE, "thing", GROUND, 20, 283, read=40), Shown(BUNDLE, "thing", "hand_l", 284, None, read=300)])
def bundle_plant(c, L):
    """The harmless one, and it says so: where the push tears the bundle off the ground and gets taller, here it stays on its foot, is rocked
    upright, and he goes down behind it until nothing of him is left but the spear, stood on its end beside the wall like a post. Then it is
    a wall for whoever wants one. Twice in the four seconds he looks past its edge."""
    r = BUNDLE_READY
    c.key(w=0, pose=r)
    c.key(w=0.14, pel=(-0.09, -0.05, -0.17), pelr=(-22, 9, 0), ch=(-30, 14, 2), hd=(3, 6, 0), rh=S(0.12, -0.36, -0.18), wd=(-4, 50), er=8, **stood(0.45, 0.06, 8.0))
    c.key(w=0.38, pel=(-0.01, -0.01, -0.37), pelr=(-22, 14, 0), ch=(-26, 28, 1), hd=(4, 14, 0), rh=BEHIND["rh"], wd=BEHIND["wd"], er=10, **STANDS)
    c.key(w=0.48, pel=(0.0, 0.0, -0.425), pelr=(-22, 15, 0), ch=(-26, 31, 1), hd=(4, 18, 0), **stood(0.47, 0.05, 1.0))        # his weight comes down on it
    c.key(w=0.66, **{k: v for k, v in upper(BEHIND).items() if k != "wd"})
    c.key(a=0.0, **upper(BEHIND))
    c.step("l", dict(w=0.10), dict(w=0.32), BEHIND["fl"][:3], lift=0.04)
    c.key(w=0.12, fr=r["fr"])
    c.key(w=0.42, fr=BEHIND["fr"])
    c.key(a=0.0, fr=BEHIND["fr"], fl=BEHIND["fl"])
    for t, breath, look in ((30, 1, 0), (62, 0, 0), (84, 1, 1), (110, 0, 1), (128, 0.6, 0), (158, 0, 0), (184, 1, 0), (196, 0.6, 1), (214, 0.4, 1), (230, 0, 0)):
        c.key(t=40 + t, **upper(shifted(BEHIND, pel=(0.0, -0.075 * look, 0.012 * breath + 0.05 * look), ch=(-6 * look, -4 * breath - 3 * look, 5 * look), hd=(3 * look, -5 * look, 3 * look))))
    taken_up(c, 280, 30)
    c.key(t=280, fl=BEHIND["fl"], fr=BEHIND["fr"])


@free
def bundle_lift():
    """The same taking up, by itself, for a man who does not wait until the four seconds are over."""
    c = Clip("bundle_lift", "bundle", frames=30, shows=[Shown(BUNDLE, "thing", GROUND, 0, 3, read=0), Shown(BUNDLE, "thing", "hand_l", 4, None, read=20)])
    c.key(t=0, fl=BEHIND["fl"], fr=BEHIND["fr"])
    taken_up(c, 0, 30)
    return c


# --- What happens to him and it together -------------------------------------------------------------------------------------------------------

@free
def bundle_stagger_front():
    r = BUNDLE_READY
    c = Clip("bundle_stagger_front", "bundle", frames=24)
    c.key(t=0, pose=shifted(dict(r, rh=S(0.10, -0.46, 0.02), wd=(-30, 40), **stood(0.36, 0.08, 15.0, 3.0, 4.0)), pel=(-0.05, -0.02, -0.03), pelr=(6, -6, 3), ch=(14, -28, 6), hd=(10, -24, 8)))
    c.key(t=4, **upper(shifted(dict(r, rh=S(-0.02, -0.48, 0.08), wd=(-46, 44), **stood(0.28, 0.09, 19.0, 6.0, 7.0)), pel=(-0.15, -0.03, -0.06), pelr=(10, -8, 4), ch=(20, -32, 8), hd=(12, -14, 8))))
    c.key(t=12, **upper(shifted(dict(r, rh=S(0.04, -0.36, -0.24), wd=(0, 14), **stood(0.33, 0.07, 15.0)), pel=(-0.10, -0.02, -0.09), ch=(2, 8, 0), hd=(2, 6, 0))))
    c.key(t=24, pose=r)
    fr = r["fr"]
    c.key(t=2, fr=(fr[0] - 0.08, fr[1], fr[2], 16, 0.035))
    c.key(t=6, fr=(fr[0] - 0.18, fr[1], fr[2], 0, 0))
    c.key(t=14, fr=(fr[0] - 0.18, fr[1], fr[2], 0, 0))
    c.key(t=18, fr=(fr[0] - 0.09, fr[1], fr[2], 10, 0.035))
    c.key(t=23, fr=fr)
    return c


@free
def bundle_stagger_back():
    """Struck from behind he is thrown against his own wall, and it nods."""
    r = BUNDLE_READY
    c = Clip("bundle_stagger_back", "bundle", frames=24)
    c.key(t=0, pose=shifted(dict(r, rh=S(-0.10, -0.42, -0.10), wd=(-50, 20), **stood(0.48, 0.07, 3.0)), pel=(0.05, 0.02, -0.03), pelr=(-4, 8, 0), ch=(-8, 16, -4), hd=(-6, -22, 0), el=20))
    c.key(t=4, **upper(shifted(dict(r, rh=S(-0.16, -0.40, -0.06), wd=(-60, 26), **stood(0.55, 0.07, -5.0)), pel=(0.16, 0.04, -0.08), pelr=(-6, 12, 0), ch=(-10, 26, -6), hd=(-6, -10, 0), el=30)))
    c.key(t=12, **upper(shifted(dict(r, rh=S(0.02, -0.35, -0.26), wd=(0, 8), **stood(0.52, 0.07, 4.0)), pel=(0.12, 0.02, -0.09), ch=(0, 12, 0), hd=(0, 4, 0), el=22)))
    c.key(t=24, pose=r)
    fl = r["fl"]
    c.key(t=2, fl=(fl[0] + 0.06, fl[1], fl[2], 8, 0.035))
    c.key(t=6, fl=(fl[0] + 0.17, fl[1], fl[2], 0, 0))
    c.key(t=14, fl=(fl[0] + 0.17, fl[1], fl[2], 0, 0))
    c.key(t=18, fl=(fl[0] + 0.09, fl[1], fl[2], 10, 0.03))
    c.key(t=23, fl=fl)
    return c


LIES = stood(0.50, -0.56, 0.0, 0.0, 87.0)          # on its side across his way, the handle towards him
SUNK = dict(BUNDLE_READY, pel=(0.03, 0.11, -0.470), pelr=(18, 22, -6), ch=(26, 50, -16), hd=(10, 44, -8), fl=(0.30, 0.26, 24, 0, 0), fr=(-0.24, -0.12, -14, 58, 0),
            rh=S(0.16, -0.30, -0.42), wd=(-24, -6), er=0, el=0, **LIES)


def falls_over(c, times):
    """The wall goes over to his left, slowly and then fast, its foot kicking out to the right, and jumps once when it lands."""
    a, b, d, e = times
    c.key(t=a, **stood(0.45, 0.02, 6.0, 4.0, 10.0))
    c.key(t=b, **stood(0.48, -0.14, 4.0, 3.0, 34.0))
    c.key(t=d, **LIES)
    c.key(t=(d + e) / 2, **stood(0.50, -0.56, 0.0, 0.0, 84.0, up=0.02))
    c.key(t=e, **LIES)


@free
def bundle_broken():
    """His guard is gone: the wall tips, and its weight takes him down to his knee. He hangs over the handle and breathes; at the very end he
    stems it up again."""
    r = BUNDLE_READY
    c = Clip("bundle_broken", "bundle", frames=120, shows=[Shown(BUNDLE, "thing", "hand_l", 0, 24, read=0), Shown(BUNDLE, "thing", GROUND, 25, 87, read=50), Shown(BUNDLE, "thing", "hand_l", 88, None, read=110)])
    c.key(t=0, pose=shifted(dict(r, rh=S(0.06, -0.48, 0.06), wd=(-36, 44), **stood(0.38, 0.06, 13.0, 4.0, 5.0)), pel=(-0.06, 0, -0.03), ch=(16, -28, -4), hd=(8, -28, 4)))
    c.key(t=7, **upper(shifted(dict(r, rh=S(0.0, -0.46, 0.0), wd=(-44, 36)), pel=(-0.10, 0.06, -0.10), ch=(26, -6, -16), hd=(8, -6, -6))))
    falls_over(c, (7, 14, 21, 25))
    c.key(t=22, **upper({k: v for k, v in shifted(SUNK, pel=(0, 0, -0.02), ch=(0, 8, 0), hd=(0, 6, 0)).items() if k not in ("ob", "od", "oe")}))
    c.key(t=29, **upper(SUNK))
    c.key(t=0, fl=r["fl"], fr=r["fr"])
    c.step("l", 5, 15, SUNK["fl"][:3], lift=0.05)
    c.key(t=9, fr=r["fr"])
    c.key(t=19, fr=SUNK["fr"])
    for i, t in enumerate((40, 53, 66, 79)):
        k = 1 if i % 2 == 0 else 0
        c.key(t=t, **upper(shifted(SUNK, pel=(0, 0, 0.008 * k), ch=(1.0 * k, -3 * k, 0), hd=(0, -6 * k, 0))))
    c.key(t=88, **upper(shifted(SUNK, pel=(-0.02, 0, 0.0), ch=(-4, -2, 4), hd=(-6, -34, 4))))
    c.key(t=98, **upper(dict(shifted(BEHIND, pel=(-0.02, 0.04, 0.02), ch=(8, 10, -8), hd=(4, 6, -4)), rh=S(0.10, -0.30, -0.34), wd=(6, 16), er=0, **stood(0.50, -0.20, 2.0, 2.0, 46.0))))
    c.key(t=108, **upper(dict(shifted(BUNDLE_GUARD, pel=(-0.02, 0.02, -0.04), ch=(4, 4, -3)), **stood(0.45, 0.02, 7.0, 0.0, 6.0))))
    c.key(t=120, pose=r)
    c.key(t=90, fl=SUNK["fl"], fr=SUNK["fr"])
    c.step("r", 97, 108, r["fr"][:3], lift=0.05)
    c.step("l", 106, 117, r["fl"][:3], lift=0.04)
    return c


@free
def bundle_death_back():
    """He goes over backwards with his hand on the handle, and the wall comes down on top of him."""
    r = BUNDLE_READY
    c = Clip("bundle_death_back", "bundle", frames=84)
    c.key(t=0, pose=shifted(dict(r, rh=S(0.10, -0.48, 0.05), wd=(-32, 40), **stood(0.36, 0.06, 14.0)), pel=(-0.06, 0, -0.02), ch=(12, -28, 6), hd=(10, -34, 10)))
    c.key(t=8, pel=(-0.18, 0.0, -0.13), pelr=(-6, -12, 3), ch=(2, -22, 6), hd=(8, 2, 10), rh=S(0.10, -0.46, 0.04), wd=(-44, 34), **stood(0.36, 0.06, 24.0))
    c.key(t=17, pel=(-0.38, 0.0, -0.38), pelr=(0, -28, 3), ch=(4, -24, 6), hd=(8, 16, 10), rh=S(0.20, -0.42, -0.02), wd=(-40, 24), **stood(0.36, 0.06, 43.0))
    c.key(t=26, pel=(-0.60, 0.0, -0.72), pelr=(4, -56, 2), ch=(8, -48, 4), hd=(12, -14, 10), rh=S(0.24, -0.42, 0.10), wd=(-46, 24), **stood(0.34, 0.06, 66.0, up=0.05))
    c.key(t=33, pel=(-0.66, 0.0, -0.765), pelr=(6, -84, 2), ch=(10, -86, 3), hd=(20, -74, 8), rh=S(0.06, -0.52, 0.06), wd=(-54, 6), **stood(0.32, 0.05, 78.0, up=0.10))
    c.key(t=37, ch=(10, -79, 3), hd=(22, -64, 8), **stood(0.32, 0.05, 76.0, up=0.12))
    c.key(t=44, pel=(-0.67, 0.0, -0.768), pelr=(6, -87, 2), ch=(10, -88, 3), hd=(34, -84, 12), rh=S(-0.10, -0.52, -0.115), wd=(-64, -1), **stood(0.32, 0.05, 80.0, up=0.10))
    c.key(t=60, hd=(42, -86, 14), ro=0.35)
    c.key(t=84, pel=(-0.67, 0.0, -0.770), hd=(43, -86, 14), **stood(0.32, 0.05, 80.0, up=0.10))
    for foot, k in (("fl", 1), ("fr", -1)):
        b = r[foot]
        c.key(t=0, **{foot: b})
        c.key(t=12, **{foot: (b[0], b[1], b[2], 0 if b[0] > 0 else 14, 0)})
        c.key(t=22, **{foot: (b[0] * 0.4 + 0.02, b[1] * 1.1, 14 * k, -10, 0.0)})
        c.key(t=33, **{foot: (0.09 + 0.05 * k, 0.15 * k, 24 * k, -34, 0.0)})
        c.key(t=46, **{foot: (0.12 + 0.03 * k, 0.17 * k, 34 * k, -52, 0.0)})
    return c


@free
def bundle_death_front():
    """From behind: his knees go, the wall goes over, and he comes to rest across it."""
    r = BUNDLE_READY
    c = Clip("bundle_death_front", "bundle", frames=84, shows=[Shown(BUNDLE, "thing", "hand_l", 0, 27, read=0), Shown(BUNDLE, "thing", GROUND, 28, None, read=60)])
    c.key(t=0, pose=shifted(dict(r, rh=S(-0.06, -0.44, -0.06), wd=(-46, 20), **stood(0.47, 0.06, 4.0)), pel=(0.0, 0.0, -0.02), ch=(-8, 18, -4), hd=(-6, -16, -8), el=16))
    c.key(t=9, pel=(0.02, 0.02, -0.22), pelr=(2, 12, -2), ch=(6, 18, -10), hd=(0, 26, -6), rh=S(0.06, -0.38, -0.26), wd=(-30, 6))
    falls_over(c, (3, 13, 23, 28))
    c.key(t=19, pel=(0.14, 0.08, -0.46), pelr=(8, 16, -4), ch=(16, 40, -14), hd=(8, 50, -6), rh=S(0.16, -0.34, -0.36), wd=(-26, -4))
    c.key(t=29, pel=(0.20, 0.08, -0.47), pelr=(10, 34, -4), ch=(18, 66, -8), hd=(12, 66, -4), rh=S(0.36, -0.32, -0.12), wd=(-24, -4), lg=1.0)
    c.key(t=32, lg=1.0, lo=0.0)
    c.key(t=41, pel=(0.27, 0.06, -0.45), pelr=(8, 58, -2), ch=(14, 94, -2), hd=(34, 104, 4), rh=S(0.10, -0.30, -0.42), wd=(-16, -20), lg=0.0, lh=S(0.10, 0.32, -0.40), ld=(20, -20), lo=0.6)
    c.key(t=46, pel=(0.27, 0.06, -0.455), ch=(14, 90, -2), hd=(38, 98, 4))
    c.key(t=54, pel=(0.28, 0.06, -0.460), pelr=(8, 60, -2), ch=(14, 96, -2), hd=(46, 108, 4), rh=S(0.06, -0.30, -0.44), wd=(-14, -24), lh=S(0.06, 0.32, -0.42), lo=0.8, ro=0.3)
    c.key(t=84, pel=(0.28, 0.06, -0.460), hd=(48, 109, 4))
    for foot, k in (("fl", 1), ("fr", -1)):
        b = r[foot]
        c.key(t=0, **{foot: b})
        c.key(t=9, **{foot: (b[0] * 0.6 - 0.03, b[1], b[2] * 0.6, 24, 0)})
        c.key(t=18, **{foot: (-0.20 + 0.02 * k, 0.13 * k, 6 * k, 56, 0)})
        c.key(t=84, **{foot: (-0.20 + 0.02 * k, 0.13 * k, 6 * k, 60, 0)})
    return c
