"""The catcher's fork, 2.40 m with a blunt iron U at the end. He carries it like a gate he means to shut: both arms wide apart on the shaft,
the mouth open towards whoever he is after and always level, one tine to either side of the man. A coil of rope at the left hip."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon

# The rear hand holds it 0.72 behind the pivot, where the wood is dark. From there it is 2.17 to the tips of the U and 1.93 to the bottom of it.
# `edge` is where the knuckles of the right hand point; the U lies flat while they point down and across the body, as LEVEL says.
GRIP = dict(tilt=14, turn=52.0, left=-72.0, slide=-0.72)
FORK = Weapon("SM_Sasumata_A", 0.0175, 1.450, -0.950, **GRIP)
MOUTH = 2.17
LEVEL = (0.0, 0.788, -0.616)
UPRIGHT = (0.616, 0.788, 0.0)                # the same with the fork standing: the U shows its whole width to whoever is before him
COIL = Weapon("SM_Nawa_A", 0.0120, 0.110, -0.110, round=True)
LOOP = Weapon("SM_NawaLoop_A", 0.0080, 0.300, -0.010, round=True)
# On the body: (weapon, bone, where +X points, where -Z faces, pivot on the standing man).
HIP = (COIL, "pelvis", (0.96, 0.24, 0.0), (0.0, 0.10, -1.0), (0.035, 0.205, 0.905))

FORK_READY = dict(BODY, pel=(-0.02, 0.0, -0.130), pelr=(-30, 6, 0), ch=(-38, 12, 0), hd=(0, 5, 0), fl=(0.25, 0.13, 6, 0, 0), fr=(-0.25, -0.15, -54, 0, 0),
                  rh=S(-0.03, -0.22, -0.34), wd=(5, 9), edge=LEVEL, lg=1.0, at=0.49)
# At rest it stands beside him with the U against the sky: nobody else in the castle has that outline.
FORK_IDLE = dict(BODY, pel=(0.0, -0.01, -0.045), pelr=(-6, 2, 1), ch=(-8, 4, -1), fl=(0.05, 0.135, 14, 0, 0), fr=(-0.05, -0.13, -26, 0, 0),
                 rh=S(0.18, -0.26, -0.32), wd=(24, 84), edge=UPRIGHT, lg=0.0, lh=S(0.05, 0.28, -0.46), ld=(0, 10), at=0.66)
FORK_GUARD = dict(FORK_READY, pel=(-0.04, 0.0, -0.170), pelr=(-28, 6, 0), ch=(-32, 9, 0), fl=(0.26, 0.14, 4, 0, 0), fr=(-0.27, -0.15, -52, 0, 0),
                  rh=S(0.24, -0.25, -0.20), wd=(66, 36), edge=(0.75, -0.2, -0.6), at=0.60, er=14, el=10)
WALK = dict(FORK_READY, wd=(5, 13))
RUN = dict(FORK_READY, rh=S(-0.01, -0.25, -0.35), wd=(14, 19), at=0.58)

STYLE = Style("fork", FORK, None, FORK_READY, FORK_IDLE, FORK_GUARD, walk=WALK, run=RUN, arms=0.30, lean=1.1, stalks=False, unwinds=True, worn=(HIP,))
