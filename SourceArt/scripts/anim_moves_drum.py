"""The drummer. What he does is seen before it is heard: both sticks go up over his head and stay there, and between two beats he stands still. For the three
strokes one stick goes up after the other. Whatever takes him off his feet, the drum on his belly pulls him forward: he goes down behind it and over it.

The skin of the drum: its middle is 0.45 m before him and 1.13 m above the ground while he stands upright, and it looks up and back at him."""
from anim_keys import Clip, sphere as S
from anim_moves import free, move
from anim_pose import shifted
from anim_style_drum import DRUM_READY, STICK

R = DRUM_READY
# Both sticks up, a V over his head; the sticks on the skin; and the small height to which they jump from it.
HIGH_R, HIGH_L = dict(rh=S(0.08, -0.29, 0.36), wd=(-120, 62), er=10), dict(lh=S(0.08, 0.29, 0.36), ld=(120, 62), el=10)
SKIN_R, SKIN_L = dict(rh=S(0.27, -0.15, -0.09), wd=(26, -24), er=16), dict(lh=S(0.27, 0.15, -0.09), ld=(-26, -24), el=16)
OFF_R, OFF_L = dict(rh=S(0.25, -0.17, 0.02), wd=(24, 14), er=16), dict(lh=S(0.25, 0.17, 0.02), ld=(-24, 14), el=16)


@move("drum_beat", "drum", of="drummer_beat")
def beat(c, L):
    """One beat for everybody who can hear him. The arms are up by the fourteenth tick and wait there."""
    c.key(w=0, pose=R)
    c.key(w=0.12, pel=(-0.02, 0, -0.085), ch=(0, 3, 0), hd=(0, 8, 0), rh=S(0.26, -0.24, -0.08), wd=(20, 20), lh=S(0.26, 0.24, -0.08), ld=(-20, 20))
    c.key(w=0.30, pel=(-0.05, 0, -0.045), pelr=(0, -5, 0), ch=(0, -11, 0), hd=(0, -4, 0), **HIGH_R, **HIGH_L)
    c.key(w=0.78, pel=(-0.06, 0, -0.040), pelr=(0, -6, 0), ch=(0, -14, 0), hd=(0, -6, 0), rh=S(0.06, -0.29, 0.38), wd=(-125, 58), lh=S(0.06, 0.29, 0.38), ld=(125, 58))
    c.key(a=0.0, pel=(-0.01, 0, -0.090), pelr=(0, 1, 0), ch=(0, 5, 0), hd=(0, 9, 0), **SKIN_R, **SKIN_L)
    c.key(a=1.0, pel=(-0.01, 0, -0.092), pelr=(0, 1, 0), ch=(0, 5, 0), hd=(0, 9, 0), **SKIN_R, **SKIN_L)
    c.key(r=0.08, pel=(-0.015, 0, -0.085), ch=(0, 3, 0), hd=(0, 7, 0), **OFF_R, **OFF_L)
    c.key(r=0.30, pel=(-0.025, 0, -0.065), pelr=(0, -1, 0), ch=(0, -1, 0), hd=(0, 4, 0), rh=S(0.25, -0.23, -0.12), wd=(27, 8), lh=S(0.25, 0.23, -0.12), ld=(-27, 8))
    c.key(r=0.60, pose=R)
    c.key(r=1.0, pose=R)


@move("drum_signal", "drum", of="drummer_signal")
def signal(c, L):
    """Three strokes, on the ticks 20, 40 and 60: right, left, and both. Each arm goes higher than the one before; a man who counts them knows what comes."""
    c.key(t=0, pose=R)
    c.key(t=10, pel=(-0.03, 0.02, -0.055), pelr=(-4, -3, 0), ch=(-14, -5, 2), hd=(6, 2, 0), rh=S(0.02, -0.32, 0.26), wd=(-130, 60), er=12, lh=S(0.25, 0.23, -0.11), ld=(-26, 10))
    c.key(t=14, rh=S(0.02, -0.32, 0.28), wd=(-134, 56))
    c.key(t=20, pel=(-0.01, 0, -0.080), pelr=(2, 0, 0), ch=(4, 4, 0), hd=(0, 8, 0), **SKIN_R)
    c.key(t=23, **OFF_R)
    c.key(t=30, pel=(-0.03, -0.02, -0.050), pelr=(5, -4, 0), ch=(17, -7, -2), hd=(-7, 1, 0), rh=S(0.24, -0.23, -0.10), wd=(26, 10), lh=S(0.02, 0.32, 0.32), ld=(130, 60), el=12)
    c.key(t=34, lh=S(0.02, 0.32, 0.34), ld=(134, 56))
    c.key(t=40, pel=(-0.01, 0, -0.085), pelr=(-2, 0, 0), ch=(-4, 4, 0), hd=(0, 8, 0), **SKIN_L)
    c.key(t=43, **OFF_L)
    c.key(t=50, pel=(-0.06, 0, -0.040), pelr=(0, -6, 0), ch=(0, -15, 0), hd=(0, -6, 0), rh=S(0.04, -0.29, 0.40), wd=(-126, 56), er=10, lh=S(0.04, 0.29, 0.40), ld=(126, 56), el=10)
    c.key(t=54, rh=S(0.03, -0.29, 0.40), wd=(-130, 52), lh=S(0.03, 0.29, 0.40), ld=(130, 52), ch=(0, -16, 0))
    c.key(a=0.0, pel=(0.0, 0, -0.110), pelr=(0, 3, 0), ch=(0, 8, 0), hd=(0, 10, 0), **SKIN_R, **SKIN_L)
    c.key(a=1.0, pel=(0.0, 0, -0.112), pelr=(0, 3, 0), ch=(0, 8, 0), hd=(0, 10, 0), **SKIN_R, **SKIN_L)
    c.key(r=0.10, pel=(-0.005, 0, -0.105), ch=(0, 6, 0), hd=(0, 2, 0), **OFF_R, **OFF_L)
    c.key(r=0.40, pel=(-0.02, 0, -0.075), pelr=(0, 0, 0), ch=(0, 1, 0), hd=(0, 0, 0), rh=S(0.25, -0.23, -0.12), wd=(27, 8), lh=S(0.25, 0.23, -0.12), ld=(-27, 8))
    c.key(r=0.75, pose=R)
    c.key(r=1.0, pose=R)


@move("drum_stick", "drum", of="drummer_stick", strikes=("main", 0.26))
def stick(c, L):
    """He has nothing else: over the edge of his drum he hits at whoever stands in front of it, and the drum comes along."""
    c.key(w=0, pose=R)
    c.key(w=0.45, pel=(-0.07, -0.01, -0.09), pelr=(-14, -3, 0), ch=(-30, -5, 4), hd=(4, 3, 0), rh=S(-0.10, -0.36, 0.20), wd=(-150, 48), er=12, lh=S(0.24, 0.28, -0.13), ld=(-28, 14))
    c.key(w=0.74, pel=(-0.09, -0.01, -0.10), pelr=(-17, -3, 0), ch=(-36, -6, 4), hd=(4, 3, 0), rh=S(-0.13, -0.36, 0.22), wd=(-155, 42), er=12)
    c.key(a=0.0, pel=(0.20, 0.0, -0.13), pelr=(0, 6, 0), ch=(0, 8, 0), hd=(0, 5, 0), rh=S(0.44, -0.22, 0.10), wd=(4, 32), er=4)
    c.key(a=0.5, pel=(0.34, 0.0, -0.16), pelr=(10, 9, 0), ch=(20, 14, -2), hd=(0, 4, 0), rh=S(0.58, -0.05, -0.05), wd=(6, -10), er=2, lh=S(0.12, 0.38, -0.12), ld=(-10, 24))
    c.key(a=1.0, pel=(0.34, 0.0, -0.16), pelr=(12, 9, 0), ch=(26, 14, -2), hd=(0, 4, 0), rh=S(0.56, 0.03, -0.09), wd=(14, -16), er=2)
    c.key(r=0.22, pel=(0.26, 0.0, -0.14), pelr=(10, 6, 0), ch=(20, 9, -1), hd=(0, 4, 0), rh=S(0.44, -0.04, -0.04), wd=(20, 6))
    c.key(r=0.60, pel=(0.03, 0.0, -0.08), pelr=(2, 0, 0), ch=(4, 0, 0), hd=(0, 4, 0), rh=S(0.28, -0.23, -0.10), wd=(26, 10), er=8, lh=S(0.24, 0.26, -0.14), ld=(-28, 8))
    c.key(r=1.0, pose=R)
    c.step("r", dict(w=0.62), dict(a=0.2), (0.40, -0.16, -8), lift=0.06, out=30)
    c.key(r=0.2, fr=(0.40, -0.16, -8, 0, 0))
    c.step("r", dict(r=0.26), dict(r=0.66), (-0.05, -0.16, -18), lift=0.05)


# On both knees behind it, the front of the frame on the ground.
DOWN = dict(R, pel=(-0.10, 0.0, -0.500), pelr=(0, 8, 0), ch=(0, 18, 0), hd=(0, 38, 0), rh=S(0.26, -0.29, -0.13), wd=(40, -8), lh=S(0.26, 0.29, -0.13), ld=(-40, -8), er=14, el=14,
            fl=(-0.30, 0.13, 6, 58, 0), fr=(-0.34, -0.13, -6, 58, 0))


@free
def drum_broken():
    """His knees give, and there he is with the thing before him. He holds on to its rim and fetches breath; only at the end he gets up under it."""
    c = Clip("drum_broken", "drum", frames=120)
    c.key(t=0, pose=shifted(R, pel=(-0.05, 0, -0.04), ch=(8, -14, 4), hd=(6, -22, 8)))
    c.key(t=0, rh=S(0.20, -0.42, 0.06), wd=(-20, 50), lh=S(0.20, 0.42, 0.10), ld=(20, 50))
    c.key(t=7, pel=(-0.10, 0, -0.16), pelr=(0, 0, 0), ch=(5, -6, 3), hd=(4, -4, 6), rh=S(0.26, -0.40, 0.00), wd=(0, 30), lh=S(0.26, 0.40, 0.02), ld=(0, 30))
    c.key(t=20, pose=shifted(DOWN, pel=(0, 0, -0.02), ch=(0, 5, 0), hd=(0, 10, 0)))
    c.key(t=27, pose=DOWN)
    for i, t in enumerate((40, 54, 68, 82)):
        c.key(t=t, pose=shifted(DOWN, pel=(0, 0, 0.010 if i % 2 == 0 else 0), ch=(1 if i % 2 else -1, -4 if i % 2 == 0 else 1, 0), hd=(0, -5 if i % 2 == 0 else 3, 0)))
    c.key(t=95, pose=shifted(DOWN, pel=(0.05, 0, 0.03), ch=(0, 3, 0), hd=(0, -26, 0)))
    c.key(t=108, pel=(-0.02, 0, -0.24), pelr=(0, 8, 0), ch=(0, 9, 0), hd=(0, 8, 0), rh=S(0.24, -0.27, -0.14), wd=(30, 6), lh=S(0.24, 0.27, -0.14), ld=(-30, 6))
    c.key(t=120, pose=R)
    # One foot behind him, then the other; and the same way up again.
    c.key(t=4, fl=R["fl"], fr=R["fr"])
    c.step("r", 5, 13, (-0.26, -0.14, -10), lift=0.03, out=30, land=36)
    c.key(t=20, fr=DOWN["fr"])
    c.step("l", 11, 20, DOWN["fl"][:3], lift=0.05, out=40, land=DOWN["fl"][3])
    c.key(t=23, fl=DOWN["fl"])
    c.key(t=88, fl=DOWN["fl"], fr=DOWN["fr"])
    c.key(t=93, fl=DOWN["fl"])
    c.step("l", 93, 103, R["fl"][:3], lift=0.05, out=60)
    c.step("r", 106, 115, R["fr"][:3], lift=0.03, out=50)
    return c


def falls(name, first, settles):
    """Dead behind his drum. `first` is what the blow does to him; then the knees give, the frame comes down on its front edge, and he sinks over the skin."""
    c = Clip(name, "drum", frames=84)
    for t, pose in first:
        c.key(t=t, **pose)
    side = settles
    c.key(t=22, pel=(-0.06, 0, -0.470), pelr=(0, 8, 0), ch=(4 * side, 12, 3 * side), hd=(6 * side, 26, 4 * side), rh=S(0.24, -0.36, -0.24), wd=(10, 6), lh=S(0.24, 0.36, -0.22), ld=(-10, 6), er=20, el=20)
    c.key(t=33, pel=(0.02, 0, -0.520), pelr=(0, 20, 0), ch=(6 * side, 25, 5 * side), hd=(16 * side, 52, 6 * side), rh=S(0.22, -0.40, -0.30), wd=(-10, -10), lh=S(0.26, 0.40, -0.26), ld=(10, -10))
    c.key(t=41, pel=(0.03, 0.0, -0.535), pelr=(0, 23, 0), ch=(7 * side, 28, 6 * side), hd=(26 * side, 62, 8 * side), rh=S(0.16, -0.38, -0.40), wd=(-14, -24), lh=S(0.20, 0.40, -0.36), ld=(14, -24), ro=0.3, lo=0.4)
    c.key(t=46, ch=(7 * side, 26, 6 * side), hd=(28 * side, 58, 8 * side))
    c.key(t=56, pel=(0.03, 0.0, -0.540), pelr=(0, 23, 0), ch=(8 * side, 28.5, 6 * side), hd=(32 * side, 82, 8 * side), rh=S(0.12, -0.36, -0.43), wd=(-14, -30), lh=S(0.16, 0.38, -0.41), ld=(14, -30), ro=0.7, lo=0.8)
    c.key(t=84, pel=(0.03, 0.0, -0.541), hd=(33 * side, 84, 8 * side))
    c.key(t=3, fl=R["fl"], fr=R["fr"])
    c.step("r", 4, 13, (-0.32, -0.15, -8), lift=0.05, out=40, land=52)
    c.key(t=16, fr=(-0.32, -0.15, -8, 60, 0))
    c.step("l", 11, 20, (-0.29, 0.15, 8), lift=0.05, out=40, land=56)
    c.key(t=23, fl=(-0.29, 0.15, 8, 60, 0))
    c.key(t=84, fl=(-0.29, 0.15, 8, 60, 0), fr=(-0.32, -0.15, -8, 60, 0))
    return c


@free
def drum_death_back():
    return falls("drum_death_back", [(0, dict(shifted(R, pel=(-0.06, 0, -0.02), ch=(10, -20, 6), hd=(8, -30, 10)), rh=S(0.14, -0.46, 0.14), wd=(-40, 60), lh=S(0.14, 0.44, 0.20), ld=(40, 60))),
                                     (8, dict(pel=(-0.13, 0, -0.16), pelr=(0, -4, 0), ch=(8, -14, 6), hd=(6, -6, 10), rh=S(0.24, -0.44, 0.06), wd=(-20, 40), lh=S(0.24, 0.42, 0.10), ld=(20, 40)))], 1)


@free
def drum_death_front():
    return falls("drum_death_front", [(0, dict(shifted(R, pel=(0.05, 0, -0.03), ch=(-8, 14, -5), hd=(-6, -12, -8)), rh=S(0.30, -0.40, 0.04), wd=(-20, 40), lh=S(0.30, 0.38, 0.06), ld=(20, 40))),
                                      (8, dict(pel=(0.04, 0, -0.20), pelr=(0, 6, 0), ch=(-6, 12, -4), hd=(-4, 14, -8), rh=S(0.30, -0.40, -0.06), wd=(-10, 24), lh=S(0.30, 0.38, -0.04), ld=(10, 24)))], -1)


@free
def drum_dead():
    """The beat fell and there was nothing to hear: the sticks lie on the skin, he looks down at it, tries it once more with the right one, and looks up
    for the thing that has done this."""
    c = Clip("drum_dead", "drum", frames=60)
    c.key(t=0, pose=dict(R, pel=(-0.01, 0, -0.092), pelr=(0, 1, 0), ch=(0, 5, 0), hd=(0, 9, 0), **SKIN_R, **SKIN_L))
    c.key(t=9, pel=(-0.01, 0, -0.090), ch=(2, 6, 2), hd=(-3, 30, 6), **SKIN_R, **SKIN_L)
    c.key(t=20, ch=(3, 7, 2), hd=(-4, 38, 10), rh=S(0.25, -0.17, 0.02), wd=(24, 10), **SKIN_L)
    c.key(t=26, ch=(3, 7, 2), hd=(-4, 40, 10), **SKIN_R, **SKIN_L)
    c.key(t=34, pel=(-0.01, 0, -0.085), ch=(2, 6, 2), hd=(-2, 40, 12), rh=S(0.26, -0.16, -0.06), wd=(26, -18), **SKIN_L)
    c.key(t=46, pel=(-0.02, 0, -0.070), pelr=(0, 0, 0), ch=(0, 1, 0), hd=(14, 2, 0), rh=S(0.25, -0.20, -0.11), wd=(27, -4), lh=S(0.25, 0.20, -0.11), ld=(-27, -4))
    c.key(t=60, pose=R)
    return c
