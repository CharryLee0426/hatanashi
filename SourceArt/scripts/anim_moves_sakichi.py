"""What Sakichi does besides fighting with what is in his hands: he kicks a fire pot back, he is held, and he tears himself loose.
"""
from anim_keys import Clip, sphere as S
from anim_moves import free, upper
from anim_pose import shifted
from anim_style_katana import KATANA_READY
from anim_style_spear import SPEAR_READY

POT_AT = 0.72                        # metres from the middle of his capsule to where the foot meets the pot


def kick(name, style, r, side, arms):
    """With the inside of the rear foot, low, as one clears a stone off a path: the hip opens, the foot goes through under the knee and
    sweeps on upwards; the shoulders turn the other way and the weapon with them. Timed like the light attack it stands for."""
    k = -1 if side == "r" else 1
    foot, other = "f" + side, "fl" if side == "r" else "fr"
    b, o = r[foot], r[other]
    c = Clip(name, style, startup=9, active=3, recovery=16, move="move_player_spear_1", strikes=("foot", side, POT_AT))
    lean = lambda f, l, u, hips, chest, **more: upper(dict(shifted(r, pel=(f, l, u), pelr=hips, ch=chest), **more))
    c.key(w=0, pose=r)
    c.key(w=0.45, **lean(0.05, -k * 0.045, -0.02, (0, -2, k * 3), (-k * 6, 2, -k * 5), hd=(0, 16, 0)))
    c.key(a=0.0, **lean(0.10, -k * 0.055, 0.02, (-k * 34, -12, k * 5), (k * 12, -2, -k * 9), hd=(0, 18, 0), **arms[0]))
    c.key(a=1.0, **lean(0.12, -k * 0.055, 0.03, (-k * 48, -18, k * 6), (k * 18, -5, -k * 11), hd=(0, 6, 0), **arms[1]))
    c.key(r=0.22, **lean(0.11, -k * 0.045, 0.02, (-k * 40, -14, k * 4), (k * 14, -3, -k * 8), hd=(0, 2, 0)))
    c.key(r=0.62, **lean(0.03, -k * 0.01, -0.02, (-k * 8, 0, 0), (k * 2, 2, 0), hd=(0, 2, 0)))
    c.key(r=1.0, pose=r)
    c.key(t=0, **{foot: b, other: o})
    c.key(t=1.5, **{foot: (b[0] + 0.02, b[1], b[2], 30, 0.0)})
    c.key(t=5, **{foot: (b[0] + 0.12, k * 0.12, k * 62, 48, 0.13)})
    c.key(a=0.0, **{foot: (POT_AT - 0.08, k * 0.05, k * 78, 8, 0.045), other: o[:3] + (0, 0)})
    c.key(a=0.5, **{foot: (POT_AT + 0.02, k * 0.02, k * 72, 0, 0.13)})
    c.key(a=1.0, **{foot: (POT_AT + 0.05, 0.0, k * 66, -8, 0.24), other: o[:3] + (12, 0)})
    c.key(r=0.20, **{foot: (POT_AT + 0.0, k * 0.02, k * 58, -6, 0.25), other: o[:3] + (14, 0)})
    c.key(r=0.48, **{foot: (0.30, k * 0.08, k * 54, 14, 0.12), other: o[:3] + (4, 0)})
    c.key(r=0.72, **{foot: (b[0] * 0.55, b[1], b[2], 22, 0.035), other: o[:3] + (0, 0)})
    c.key(r=0.90, **{foot: b[:3] + (12, 0.0)})
    c.key(r=1.0, **{foot: b, other: o})
    return c


@free
def pot_kick():
    return kick("pot_kick", "spear", SPEAR_READY, "r", (dict(rh=S(-0.02, -0.24, -0.34), wd=(20, 12)), dict(rh=S(-0.02, -0.26, -0.33), wd=(28, 17))))


@free
def pot_kick_katana():
    return kick("pot_kick_katana", "katana", KATANA_READY, "l", (dict(rh=S(0.27, -0.14, -0.30), wd=(-16, 34)), dict(rh=S(0.24, -0.18, -0.30), wd=(-26, 36))))


# --- In the fork -------------------------------------------------------------------------------------------------------------------------------

# Two iron tines at the upper arms push him back onto his heels. The left hand has got hold of the shaft, the sword arm is out of the way.
FORK = dict(KATANA_READY, pel=(-0.10, 0.0, -0.150), pelr=(-10, -6, 0), ch=(-12, -12, 2), hd=(0, 14, -3), fr=(0.24, -0.15, -14, 0, 0), fl=(-0.34, 0.15, 44, 0, 0),
            rh=S(0.04, -0.42, -0.34), wd=(-40, -26), edge=(0.5, 0, -0.8), lg=0.0, lh=S(0.29, 0.05, -0.10), ld=(-96, 24), lo=0.0, er=-10, el=22)


@free
def held():
    """He wrenches to the left, to the right, finds no footing and hangs there for a breath. A bow going up and down on a string: every pull ends
    in the same place."""
    c = Clip("held", "katana", frames=56, fps=30, loop=True, even=True)
    pull = lambda t, f, l, u, turn, lean, head=0: c.key(t=t, pose=dict(shifted(FORK, pel=(f, l, u), pelr=(turn * 0.4, 0, 0), ch=(turn, lean, -turn * 0.25), hd=(-turn * 0.5, head, 0))))
    pull(0, 0.0, 0.0, 0.0, 0, 0)
    pull(7, 0.05, 0.045, -0.04, 24, 12, 4)
    pull(12, -0.02, 0.03, -0.01, 17, -4, -2)
    pull(20, 0.06, -0.05, -0.06, -25, 15, 4)
    pull(26, -0.03, -0.03, -0.01, -15, -6, -4)
    pull(38, -0.005, 0.0, 0.006, -2, -3, -6)
    pull(47, 0.0, 0.0, -0.008, 1, 1, -1)
    pull(56, 0.0, 0.0, 0.0, 0, 0)
    c.key(t=0, fl=FORK["fl"], fr=FORK["fr"])
    for t, heel in ((9, 16), (14, 2), (22, 20), (28, 2), (56, 0)):
        c.key(t=t, fl=FORK["fl"][:3] + (heel, 0.0))
    return c


@free
def held_break():
    """Not backwards, which is what the fork wants: down, under the shaft, and through. The left forearm throws it over his shoulder."""
    c = Clip("held_break", "katana", frames=30, even=True)
    r = KATANA_READY
    c.key(t=0, pose=FORK)
    c.key(t=7, **upper(dict(shifted(FORK, pel=(0.02, -0.03, -0.17), pelr=(-14, 16, 0), ch=(-34, 34, 4), hd=(8, 0, 0)), rh=S(0.10, -0.34, -0.40), wd=(-30, -8), lh=S(0.34, 0.02, 0.02), ld=(-110, 30), el=10)))
    c.key(t=13, **upper(dict(shifted(FORK, pel=(0.16, 0.05, -0.05), pelr=(26, 8, 0), ch=(46, 16, -8), hd=(-14, 4, 0)), rh=S(0.14, -0.30, -0.36), wd=(-12, 22), lh=S(0.20, 0.36, 0.34), ld=(-150, 40), el=20, lo=0.7)))
    c.key(t=17, **upper(dict(shifted(FORK, pel=(0.18, 0.04, -0.03), pelr=(30, 6, 0), ch=(50, 14, -8), hd=(-16, 2, 0)), rh=S(0.20, -0.24, -0.34), wd=(-4, 30), lh=S(0.06, 0.46, 0.24), ld=(-190, 20), el=10, lo=0.6)))
    c.key(t=24, **upper(dict(shifted(r, pel=(0.06, 0.0, -0.02), ch=(10, 2, 0)), lh=S(0.26, 0.14, -0.20), ld=(-90, 40), lg=0.0)))
    c.key(t=30, pose=r)
    c.key(t=0, fl=FORK["fl"], fr=FORK["fr"])
    c.step("r", 6, 13, (0.34, -0.12, -10), lift=0.05)
    c.step("l", 14, 21, (-0.18, 0.13, 34), lift=0.03)
    c.step("r", 21, 28, r["fr"][:3], lift=0.02)
    c.key(t=30, fl=r["fl"], fr=r["fr"])
    return c
