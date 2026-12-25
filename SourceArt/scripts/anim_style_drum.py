"""The drummer of the camp: the drum hangs before his belly on two straps, a stick in each hand. He carries a load, so he leans back against it and his feet
stand apart, and there is nothing about him of a man who fights."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Weapon

STICK = Weapon("SM_DrumStick_A", 0.0120, 0.260, -0.100, tilt=10, round=True)
DRUM = Weapon("SM_JinDaiko_A", 0.23, 0.15, -0.15, round=True)
# On the body: (weapon, bone, where +X points, where -Z faces, pivot on the standing man).
BELLY = (DRUM, "spine_03", (1.0, 0.0, 0.0), (0.0, 0.0, -1.0), (0.53, 0.0, 1.00))

DRUM_READY = dict(BODY, pel=(-0.03, 0.0, -0.060), pelr=(0, -2, 0), ch=(0, -3, 0), hd=(0, 4, 0), fl=(0.06, 0.15, 14, 0, 0), fr=(-0.05, -0.16, -18, 0, 0),
                  rh=S(0.24, -0.25, -0.15), wd=(28, 4), lh=S(0.24, 0.25, -0.15), ld=(-28, 4), er=8, el=8)
# On the run he holds on to the boards of the frame, or it would beat against his thighs.
DRUM_RUN = dict(DRUM_READY, rh=S(0.30, -0.33, -0.19), wd=(58, 14), lh=S(0.30, 0.33, -0.19), ld=(-58, 14))
STYLE = Style("drum", STICK, STICK, DRUM_READY, DRUM_READY, DRUM_READY, worn=(BELLY,), walk=DRUM_READY, run=DRUM_RUN, arms=0.25, lean=0.35, stalks=False, unwinds=True, own=("broken", "death_back", "death_front"))
