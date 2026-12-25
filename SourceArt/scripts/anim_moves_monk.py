"""The monk with the naginata. Three blows that nobody can take for each other from twelve metres away: the sweep is drawn back flat behind him, he deep
and side-on; the blow from above stands over his head like a mast; for the butt he turns the shaft round and steps in, with the blade behind him.

In the sweeps the shaft runs out through his front hand until both are at its end. That is where the length comes from, and why nobody is met who stands
inside: there is only wood there.
"""
from anim_bake import Shown
from anim_keys import Clip, sphere as S
from anim_moves import free, move, upper
from anim_pose import over, shifted
from anim_rig import direction
from anim_style_naginata import LONG, NAGINATA, NAG_GUARD, NAG_READY, RUNS

POINT = 2.19                                # from the hand to the point while both hands are at the butt


def leads(az, up=0.0):
    """Where the edge faces in a flat cut that goes to the left at this azimuth; to the right it is the other way."""
    v = direction(az + 90.0, 0.0)
    return (v.x, v.y, up)


def back(az, down=0.0):
    """The same for a cut to the right. No wrist goes round as far as the blade does there, so towards its end the edge sinks: `down` degrees."""
    v = direction(az - 90.0, -down)
    return (v.x, v.y, v.z)


# Between the two sweeps: wound up the other way, the blade behind his left side, his right arm across him.
ACROSS = dict(NAG_READY, pel=(-0.02, 0.02, -0.235), pelr=(52, 9, 0), ch=(82, 13, -3), hd=(8, 6, 0), rh=S(0.10, 0.36, -0.24), wd=(146, 2), edge=back(146), at=-0.13, er=20, el=0,
              fr=(0.36, -0.13, 4, 0, 0), fl=(-0.30, 0.17, 58, 0, 0))


def leaps(c, foot, when, *places):
    """The step of a sweep that carries him: the heel is up before the foot goes, or its toes would be torn over the ground, and in the air it goes with his body.
    The last of the places is where it comes down, ball first or heel first, and two frames later it stands flat."""
    here = [k for k in sorted(c.keys["f" + foot]) if k[0] <= when][-1][1]
    c.key(t=when - 5, **{"f" + foot: here})
    c.key(t=when - 1, **{"f" + foot: here[:3] + (30, 0.0)})
    c.flies(foot, (when,) + here[:3] + (40, 0.025), *places)
    down = c.keys["f" + foot][-1]
    c.key(t=down[0] + 2, **{"f" + foot: down[1][:3] + (0, 0)})


def runs_out(first, last):
    """The shaft in the first sweep: held in the middle, on its way, held at the end."""
    return [Shown(NAGINATA, "main", "hand_r", 0, first - 1, read=0), Shown(NAGINATA, "main", "hand_r", first, last, read=0, run=RUNS), Shown(LONG, "main", "hand_r", last + 1, None)]


@move("monk_sweep_1", "naginata", main=LONG, shows=runs_out(45, 52), strikes=("main", POINT), meets=53, seeks=True)
def sweep_1(c, L):
    """He steps back, sinks and lays the blade flat behind him; then the whole of him unwinds and it goes round at the height of a belt. He is off the ground with
    it: the right foot flies past the left one, and the ground that he gains is gained in the air."""
    r = NAG_READY
    c.keen = True
    c.key(w=0, pose=r)
    c.key(w=0.26, pel=(-0.07, -0.01, -0.15), pelr=(-6, 5, 0), ch=(-16, 8, 0), hd=(0, 4, 0), rh=S(0.34, -0.28, -0.20), wd=(-62, 20), edge=(0.55, 0.30, -0.75), at=-0.44, er=16)
    c.key(w=0.52, pel=(-0.13, -0.03, -0.25), pelr=(-46, 8, 0), ch=(-76, 13, 2), hd=(-4, 5, 0), rh=S(-0.06, -0.42, -0.24), wd=(-126, 0), edge=leads(-126), at=-0.44, er=24)
    c.key(w=0.80, pel=(-0.14, -0.03, -0.27), pelr=(-50, 9, 0), ch=(-84, 14, 2), hd=(-8, 5, 0), rh=S(-0.10, -0.41, -0.24), wd=(-133, -1), edge=leads(-133), at=-0.44, er=24)
    c.key(a=0.0, pel=(0.40, -0.01, -0.21), pelr=(-10, 11, 0), ch=(-34, 18, 1), hd=(0, 5, 0), rh=S(0.24, -0.44, -0.20), wd=(-76, -3), edge=leads(-76), at=-0.20, er=14)
    c.key(a=0.5, pel=(0.53, 0.0, -0.20), pelr=(20, 13, 0), ch=(18, 22, 0), hd=(0, 5, 0), rh=S(0.54, 0.0, -0.17), wd=(12, -3), edge=leads(12), at=-0.12, er=8)
    c.key(a=1.0, pel=(0.22, 0.0, -0.20), pelr=(40, 11, 0), ch=(58, 16, -2), hd=(4, 5, 0), rh=S(0.30, 0.34, -0.18), wd=(102, -2), edge=leads(102), at=-0.12, er=16)
    c.key(r=0.55, **upper(dict(shifted(ACROSS, ch=(3, 0, 0)), edge=leads(140, -0.3))))
    c.key(r=1.0, **upper(dict(ACROSS, edge=(0.0, 0.0, -1.0))))
    c.step("r", dict(w=0.06), dict(w=0.40), (-0.54, -0.20, -74), lift=0.05)
    c.step("l", dict(w=0.18), dict(w=0.38), (-0.16, 0.13, 8), lift=0.02, out=10)
    leaps(c, "r", 41, (45, -0.12, -0.16, -36, 40, 0.085), (49, 0.36, -0.13, -4, 12, 0.075), (53, 0.62, -0.13, 4, -4, 0.055), (56, 0.48, -0.13, 4, -7, 0.030), (58, 0.36, -0.13, 4, -6, 0.0))
    leaps(c, "l", 44, (49, -0.12, 0.14, 24, 52, 0.055), (53, -0.12, 0.16, 42, 56, 0.075), (56, -0.26, 0.17, 54, 46, 0.055), (60, -0.30, 0.17, 58, 14, 0.0))
    c.key(r=1.0, fr=(0.36 + L, -0.13, 4, 0, 0), fl=(-0.30 + L, 0.17, 58, 0, 0))


@move("monk_sweep_2", "naginata", main=LONG, shows=[Shown(LONG, "main", "hand_r", 0, 60, read=0), Shown(LONG, "main", "hand_r", 61, 74, read=61, run=-RUNS), Shown(NAGINATA, "main", "hand_r", 75, None)], strikes=("main", POINT), meets=39, seeks=True)
def sweep_2(c, L):
    """It comes back the same way, a hand higher, with the other foot: whoever has got up from the first one gets this."""
    r = NAG_READY
    c.keen = True
    c.key(w=0, pose=dict(ACROSS, edge=(0.0, 0.0, -1.0)))
    c.key(w=0.45, **upper(shifted(ACROSS, pel=(-0.09, 0.02, -0.05), pelr=(6, 0, 0), ch=(10, 3, 0), edge=(0, 0, 0))), )
    c.key(w=0.45, edge=back(158))
    c.key(w=0.74, **upper(shifted(ACROSS, pel=(-0.10, 0.02, -0.055), pelr=(8, 0, 0), ch=(13, 3, 0), rh=(0, 6, 0.02))))
    c.key(w=0.74, edge=back(162))
    c.key(a=0.0, pel=(0.40, 0.01, -0.21), pelr=(14, 11, 0), ch=(38, 17, -1), hd=(0, 5, 0), rh=S(0.24, 0.36, -0.12), wd=(76, 1), edge=back(76), at=-0.12, er=22, el=0)
    c.key(a=0.5, pel=(0.58, 0.0, -0.20), pelr=(-22, 13, 0), ch=(-20, 24, 0), hd=(0, 5, 0), rh=S(0.51, -0.08, -0.10), wd=(-14, 1), edge=back(-14, 4), at=-0.12, er=14, el=10)
    c.key(a=1.0, pel=(0.22, 0.0, -0.20), pelr=(-44, 11, 0), ch=(-58, 14, 2), hd=(-2, 5, 0), rh=S(0.34, -0.37, -0.09), wd=(-67, 3), edge=back(-68, 37), at=-0.12, er=12, el=16)
    c.key(r=0.10, pel=(0.12, 0.0, -0.215), pelr=(-52, 8, 0), ch=(-72, 11, 3), hd=(-4, 5, 0), rh=S(0.14, -0.45, -0.12), wd=(-108, 7), edge=(0.0, -0.20, -1.0), at=-0.12, er=14, el=16)
    c.key(r=0.30, pel=(0.06, 0.0, -0.225), pelr=(-52, 8, 0), ch=(-70, 13, 3), hd=(-4, 7, 0), rh=S(0.12, -0.43, -0.16), wd=(-116, 3), edge=(0.10, -0.15, -1.0), at=-0.13)
    c.key(r=0.62, pel=(0.0, 0.0, -0.17), pelr=(-14, 6, 0), ch=(-20, 12, 0), hd=(0, 5, 0), rh=S(0.34, -0.26, -0.20), wd=(-62, 26), edge=(0.55, 0.1, -0.83), at=-0.44, er=10, el=6)
    c.key(r=1.0, **upper(r))
    leaps(c, "l", 26, (30, -0.02, 0.15, 30, 40, 0.085), (34, 0.30, 0.13, 2, 12, 0.075), (39, 0.66, 0.13, -4, -4, 0.055), (42, 0.50, 0.13, -4, -7, 0.030), (44, 0.34, 0.13, -4, -6, 0.0))
    leaps(c, "r", 31, (34, 0.20, -0.14, -12, 52, 0.055), (39, -0.08, -0.16, -34, 58, 0.075), (42, -0.28, -0.17, -46, 48, 0.055), (46, -0.34, -0.17, -50, 14, 0.0))
    c.step("l", dict(r=0.34), dict(r=0.62), (-0.25 + L, 0.14, 52), lift=0.05)
    c.step("r", dict(r=0.64), dict(r=0.94), (0.25 + L, -0.12, -4), lift=0.05)
    c.key(r=1.0, fr=(r["fr"][0] + L,) + r["fr"][1:], fl=(r["fl"][0] + L,) + r["fl"][1:])


@move("monk_drop", "naginata", main=LONG, shows=[Shown(NAGINATA, "main", "hand_r", 0, 41, read=0), Shown(NAGINATA, "main", "hand_r", 42, 49, read=0, run=RUNS), Shown(LONG, "main", "hand_r", 50, 72), Shown(LONG, "main", "hand_r", 73, 88, read=73, run=-RUNS), Shown(NAGINATA, "main", "hand_r", 89, None)], strikes=("main", POINT))
def drop(c, L):
    """He draws himself up to his full height, the shaft stands over him like a mast; then it falls, and he goes down with it."""
    r = NAG_READY
    c.keen = True
    c.key(w=0, pose=r)
    c.key(w=0.26, pel=(-0.05, 0.0, -0.13), pelr=(16, 6, 0), ch=(14, 10, 0), hd=(0, 4, 0), rh=S(0.46, -0.05, -0.04), wd=(-14, 60), edge=(0.90, -0.10, -0.40), at=-0.46, er=14, el=10)
    c.key(w=0.54, pel=(-0.10, 0.0, -0.035), pelr=(4, -4, 0), ch=(0, -11, 0), hd=(0, 7, 0), rh=over(0.10, 0.47), wd=(0, 100), edge=(0.97, 0.0, 0.2), at=-0.46, er=26, el=26)
    c.key(w=0.80, pel=(-0.10, 0.0, -0.02), pelr=(4, -5, 0), ch=(0, -14, 0), hd=(0, 9, 0), rh=over(0.06, 0.49), wd=(0, 108), edge=(0.95, 0.0, 0.3), at=-0.46, er=26, el=26)
    c.key(a=0.0, pel=(0.10, 0.0, -0.13), pelr=(2, 12, 0), ch=(4, 14, 0), hd=(0, 6, 0), rh=S(0.46, -0.03, 0.20), wd=(0, 58), edge=(0.85, 0.0, -0.53), at=-0.24, er=10, el=10)
    c.key(a=0.5, pel=(0.18, 0.0, -0.26), pelr=(2, 20, 0), ch=(6, 30, 0), hd=(0, 14, 0), rh=S(0.52, -0.02, -0.16), wd=(0, 2), edge=(0.0, 0.0, -1.0), at=-0.13, er=4, el=4)
    c.key(a=1.0, pel=(0.17, 0.0, -0.31), pelr=(2, 22, 0), ch=(6, 36, 0), hd=(0, 18, 0), rh=S(0.49, -0.02, -0.29), wd=(0, -15), edge=(-0.24, 0.0, -0.97), at=-0.13, er=2, el=2)
    c.key(r=0.08, pel=(0.16, 0.0, -0.32), ch=(6, 38, 0), hd=(0, 18, 0), rh=S(0.48, -0.02, -0.30), wd=(0, -14), at=-0.13)
    c.key(r=0.34, pel=(0.15, 0.0, -0.31), pelr=(4, 21, 0), ch=(8, 36, 0), hd=(0, 16, 0), rh=S(0.47, -0.03, -0.31), wd=(0, -14), edge=(-0.23, 0.0, -0.97), at=-0.14, er=2, el=2)
    c.key(r=0.66, pel=(0.04, 0.0, -0.18), pelr=(18, 11, 0), ch=(20, 20, 0), hd=(0, 8, 0), rh=S(0.50, -0.02, -0.20), wd=(-28, 13), edge=(0.15, 0.0, -0.98), at=-0.42, er=0, el=0)
    c.key(r=1.0, pose=r)
    c.step("r", dict(w=0.62), dict(a=0.25), (0.44, -0.12, 0), lift=0.12, out=36)
    c.key(a=0.3, fl=(-0.25, 0.14, 46, 10, 0))
    c.key(a=0.8, fl=(-0.25, 0.14, 40, 30, 0))
    c.key(r=0.40, fl=(-0.25, 0.14, 40, 28, 0))
    c.key(r=0.62, fl=(-0.25, 0.14, 52, 0, 0))
    c.step("r", dict(r=0.52), dict(r=0.86), (0.25, -0.12, -4), lift=0.05)


@move("monk_butt", "naginata", strikes=("main", -0.58))
def butt(c, L):
    """For somebody who stands at his chest: he turns the shaft round, the blade goes away over his shoulder, and the iron cap comes from below with the
    other foot. Short, quick, and nothing of it is high or flat."""
    r = NAG_READY
    c.key(w=0, pose=r)
    c.key(w=0.44, pel=(-0.07, -0.01, -0.17), pelr=(-4, 6, 0), ch=(-14, 9, 1), hd=(0, 5, 0), rh=S(0.26, -0.33, 0.02), wd=(-150, 66), edge=(-0.75, -0.30, -0.55), at=-0.52, er=34, el=6)
    c.key(w=0.74, pel=(-0.09, -0.01, -0.19), pelr=(-12, 7, 0), ch=(-26, 10, 2), hd=(0, 5, 0), rh=S(0.12, -0.38, 0.04), wd=(-156, 52), edge=(-0.75, -0.30, -0.55), at=-0.56, er=38, el=6)
    c.key(a=0.0, pel=(0.22, 0.0, -0.17), pelr=(-26, 8, 0), ch=(-48, 13, 0), hd=(0, 6, 0), rh=S(0.16, -0.32, 0.01), wd=(-162, 26), edge=(-0.45, 0.0, -0.89), at=-0.40, er=34, el=4)
    c.key(a=0.5, pel=(0.43, 0.0, -0.20), pelr=(-34, 9, 0), ch=(-60, 15, 0), hd=(0, 7, 0), rh=S(0.37, -0.21, -0.02), wd=(-163, 11), edge=(-0.20, 0.0, -0.98), at=-0.24, er=30, el=2)
    c.key(a=1.0, pel=(0.45, 0.0, -0.205), pelr=(-35, 9, 0), ch=(-62, 15, 0), hd=(0, 7, 0), rh=S(0.38, -0.20, -0.01), wd=(-163, 9), edge=(-0.20, 0.0, -0.98), at=-0.24, er=30, el=2)
    c.key(r=0.20, pel=(0.41, 0.0, -0.20), pelr=(-32, 9, 0), ch=(-56, 14, 0), hd=(0, 6, 0), rh=S(0.28, -0.26, -0.01), wd=(-160, 15), at=-0.28)
    c.key(r=0.55, pel=(0.08, 0.0, -0.155), pelr=(0, 6, 0), ch=(-6, 11, 0), hd=(0, 4, 0), rh=S(0.32, -0.27, -0.02), wd=(-140, 68), edge=(-0.70, -0.30, -0.6), at=-0.46, er=26, el=4)
    c.key(r=1.0, pose=r)
    c.step("l", dict(w=0.66), dict(a=0.10), (0.60, 0.13, -2), lift=0.08, out=36)
    c.key(a=0.2, fr=(0.25, -0.12, -4, 0, 0))
    c.step("r", dict(a=0.3), dict(r=0.12), (0.10, -0.17, -44), lift=0.03, out=16)
    c.step("l", dict(r=0.24), dict(r=0.56), (-0.25, 0.14, 52), lift=0.05)
    c.step("r", dict(r=0.58), dict(r=0.92), (0.25, -0.12, -4), lift=0.04)


@free
def monk_stands():
    """Between the drummer and whoever wants him: feet far apart, the shaft level across before his chest in both hands. That is a bar across the road, and it
    is seen from the other end of the field that nobody comes past there."""
    n = 120
    clip = Clip("monk_stands", "naginata", frames=n, fps=30, loop=True)
    bar = dict(NAG_READY, pel=(0.0, 0.0, -0.165), pelr=(0, 4, 0), ch=(0, 6, 0), hd=(0, 4, 0), fl=(0.02, 0.29, 28, 0, 0), fr=(-0.02, -0.29, -28, 0, 0),
               rh=S(0.44, -0.24, -0.16), wd=(-84, 5), edge=(0.98, 0.10, 0.17), at=-0.50, er=16, el=16)
    for i in range(8):
        a = i / 8 * 6.283185
        from math import cos, sin
        p = shifted(bar, ch=(1.2 * sin(a), -1.0 * sin(2 * a - 0.7), 0.5 * sin(a)))
        p["pel"] = (0.004 * cos(a), 0.012 * sin(a), bar["pel"][2] + 0.005 * sin(2 * a))
        p["hd"] = (5 * sin(a + 0.6), 4 - 0.6 * sin(2 * a), 0)
        clip.key(u=i / 8, pose=p)
    return clip
