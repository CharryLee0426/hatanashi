"""Those who have stopped. A soldier with his arm in a sling, one who has a fever, the lord against his post, an old man with his legs before him, a girl who reads, and Sakichi, who
has written the last stroke and is asleep before it was dry. Nobody here does anything, so each of them has to be told apart by how he has let go."""
import math

from anim_gait import locomotion
from anim_hub import HUB, KNEEL, RESTS, SLOUCH
from anim_keys import Clip, sphere as S
from anim_moves import free
from anim_moves_town import hand
from anim_bake import Shown
from anim_pose import BODY, feet_back, shifted, shoulders
from anim_rig import Weapon, direction


def goes_round(name, pose, frames, steps, still=False):
    """`steps`: (share of the loop, changes for shifted(), and whatever stands instead of what is in the pose). `still`: the hands stay where they lie, whatever his back does."""
    c = Clip(name, "hub", frames=frames, fps=30, loop=True)
    for u, offsets, instead in steps:
        now = dict(shifted(pose, **offsets), **instead)
        c.key(u=u, pose=rests(pose, now, **instead) if still else now)
    return c


def rests(pose, now, **moved):
    """The hands lie where they do when he sits as in `pose`, for a table does not go up and down with him; `moved`: one that is somewhere else, seen from the shoulders of `pose`."""
    places = {side: shoulders(pose) + direction(*hand[:2]) * hand[2] - shoulders(now) for side, hand in (("lh", moved.get("lh", pose["lh"])), ("rh", moved.get("rh", pose["rh"])))}
    return dict(now, **{side: S(*place) for side, place in places.items()})


# --- The arm in a sling -----------------------------------------------------------------------------------------------------------------------------------

# The forearm lies before his breast and no closer: the strips of cloth in which it hangs run straight from it to his neck (arm_in_sling in character_cast_ch5.py), and with the arm
# on his belly they would go through him. The other hand is on the ground beside him. He sits against rice sacks, one leg out.
SLING = dict(SLOUCH, pel=(-0.12, 0.0, -0.775), pelr=(6, -20, 0), ch=(4, 14, -4), hd=(-2, 12, -4), fl=(0.42, 0.14, 14, -14, 0.0), fr=(0.20, -0.17, -30, 0, 0.0),
             lh=S(0.33, 0.0, -0.15), ld=(-88, 18), kf=(0.35, -0.90, 0.05), el=14, lo=0.55, rh=S(-0.02, -0.33, -0.44), wd=(-20, 0), ro=0.9, er=6)


@free
def hub_sling():
    """He keeps it still. When he breathes in too deep, he feels it."""
    return goes_round("hub_sling", SLING, 170, [(0.0, {}, {}), (0.20, dict(ch=(0, -2.0, 0), hd=(3, -1, 0)), {}), (0.38, dict(ch=(0, 0.5, 0), hd=(6, 3, 1)), {}), (0.55, dict(ch=(0, -2.6, 0), hd=(2, 0, -1)), {}),
                                            (0.61, dict(ch=(1, 2.5, 1), hd=(0, 9, -3)), {}), (0.80, dict(ch=(0, 0.5, 0), hd=(-1, 5, -1)), {})])


@free
def hub_sling_talk():
    """The arm that he still has does the talking for both."""
    return goes_round("hub_sling_talk", SLING, 150, [(0.0, {}, {}), (0.14, dict(ch=(-3, -4, 0), hd=(-2, -8, 3)), dict(rh=S(0.26, -0.26, -0.18), wd=(20, 40), ro=0.9)), (0.26, dict(ch=(-4, -2, 0), hd=(-4, -2, 0)), dict(rh=S(0.30, -0.24, -0.14), wd=(8, 48), ro=1.1)),
                                                 (0.40, dict(ch=(-2, 1, 0), hd=(0, 6, -2)), dict(rh=S(0.26, -0.20, -0.22), wd=(36, 28), ro=0.8)), (0.56, dict(ch=(0, 1, 0), hd=(3, 2, 1)), dict(rh=S(0.05, -0.32, -0.42), wd=(0, 6), ro=0.8)), (0.80, dict(ch=(0, -1.5, 0), hd=(4, -3, 2)), {})])


# --- Fever ------------------------------------------------------------------------------------------------------------------------------------------------

# On his back, the head away from where he faces, as the blanket was made for (SEATS["lies"] in assets_keep.py): hips at the origin, knees a little drawn up.
LIES = dict(KNEEL, pel=(0.0, 0.0, -0.752), pelr=(0, -86, 0), ch=(0, -88, 0), hd=(-14, -78, -4), fl=(0.78, 0.12, 14, -34, 0.0), fr=(0.80, -0.14, -22, -42, 0.0), lh=S(-0.36, 0.13, 0.05), ld=(-150, 0), kf=(-0.5, -0.2, -0.8), lo=0.6, el=0,
            rh=S(-0.44, -0.30, -0.06), wd=(170, 0), ro=0.8, er=0)


@free
def hub_lie():
    """Quick and shallow: he burns. Every now and then the head goes over to the other side, because the pillow is cooler there."""
    c = Clip("hub_lie", "hub", frames=300, fps=30, loop=True)
    for i in range(24):
        u, breath = i / 24, 1.0 if i % 2 else 0.0
        turn = math.exp(-((u - 0.55) / 0.10) ** 2)
        c.key(u=u, pose=shifted(LIES, pel=(0, 0, 0.003 * breath), ch=(1.0 * turn, 2.6 * breath, 0.6 * turn), hd=(30 * turn, 1.0 * breath, 6 * turn)))
    return c


# --- Against the post -----------------------------------------------------------------------------------------------------------------------------------------

# On his heels, sunk against it, the hands on his knees: as in hub_kneel, so that the coat which has fallen over that pose falls over this one. With one knee up his wide trousers stood
# between the legs like a sail.
POST = dict(RESTS, pelr=(0, 3, 2), ch=(-2, 6, 3), hd=(3, 1, 3), lh=S(0.335, 0.135, -0.340), rh=S(0.325, -0.135, -0.340))
SLID = dict(lh=S(0.11, 0.262, -0.480), ld=(-14, -66), kf=(0, 0, 0), lo=1.0, el=4)
GOES, GONE = 16, 40


def breath(c, pose, first, last, rounds, deep):
    for i in range(2 * rounds + 1):
        up = 0.5 - 0.5 * math.cos(math.pi * i)
        c.key(t=first + (last - first) * i / (2 * rounds), pose=shifted(pose, pel=(0, 0, 0.002 * up), ch=(0, -deep * up, 0), hd=(0, 0.6 * deep * up, 0)))


@free
def genkei_sit():
    """On his heels, the back against the post, both hands on his knees. He has sat like this at every bedside, and he listens."""
    c = Clip("genkei_sit", "hub", frames=192, fps=30, loop=True)
    breath(c, POST, 0, 192, 2, 2.0)
    return c


@free
def genkei_sit_talk():
    """He talks as he always has, and moves nothing for it but the head, and once two fingers of the hand that lies on his knee."""
    return goes_round("genkei_sit_talk", POST, 180, [(0.0, {}, {}), (0.12, dict(ch=(0, -2, 0), hd=(3, 7, 0)), {}), (0.26, dict(ch=(1, 0, 0), hd=(6, 12, 1)), dict(lo=1.1, lh=S(0.345, 0.14, -0.315), ld=(-54, 8))), (0.36, dict(ch=(0, 1, 0), hd=(4, 15, 0)), dict(lo=0.7)),
                                               (0.55, dict(ch=(0, -1.5, 0), hd=(-2, 6, -1)), {}), (0.74, dict(ch=(0, 0.5, 0), hd=(-6, 3, -1)), {}), (0.88, dict(ch=(0, -1, 0), hd=(-3, 0, 0)), {})])


@free
def genkei_sit_end():
    """The hand slides off the knee and stays where it falls, and the head goes over a little to the same side. He breathes. After that it goes round."""
    c = Clip("genkei_sit_end", "hub", frames=GONE + 210, fps=30, loop_from=GONE + 18, loop_to=GONE + 210)
    asleep = dict(shifted(POST, ch=(2, 3, 2), hd=(4, 27, 5)), **SLID)
    c.key(t=0, pose=POST)
    c.key(t=8, pose=shifted(POST, ch=(0, -2.4, 0), hd=(0, 1.0, 0)))
    c.key(t=GOES, pose=dict(shifted(POST, ch=(0, 0, 0), hd=(2, 8, 1)), lh=S(0.325, 0.165, -0.340), ld=(-56, -6), lo=0.9))
    c.key(t=GOES + 8, lh=S(0.300, 0.225, -0.350), ld=(-46, -24), kf=(0, 0, 0), lo=0.9, el=14)
    c.key(t=GOES + 14, lh=S(0.200, 0.270, -0.430), ld=(-28, -48), lo=1.0, el=8)
    c.key(t=GOES + 18, lh=S(0.115, 0.266, -0.487), ld=(-14, -68), lo=1.0, el=4)
    c.key(t=GOES + 21, lh=S(0.110, 0.264, -0.476), ld=(-14, -64))
    c.key(t=GONE, pose=asleep)
    breath(c, asleep, GONE + 18, GONE + 210, 2, 2.4)
    return c


# --- Legs that do not bend any more ----------------------------------------------------------------------------------------------------------------------------

LEGS = dict(SLOUCH, pel=(-0.14, 0.0, -0.775), pelr=(2, -14, 0), ch=(2, 14, 1), hd=(-2, 6, 1), fl=(0.66, 0.11, 12, -62, 0.0), fr=(0.68, -0.12, -16, -60, 0.0), rh=S(0.23, -0.16, -0.39), wd=(30, -4), ro=0.8, lh=S(0.24, 0.15, -0.39), ld=(-34, -4), lo=0.8, el=4, er=4)


@free
def sakube_sit():
    """Both of them lie before him like something that he has put down. He looks at whoever goes by."""
    return goes_round("sakube_sit", LEGS, 190, [(0.0, {}, {}), (0.14, dict(ch=(0, -1.6, 0), hd=(6, 0, 0)), {}), (0.30, dict(ch=(0, 0.4, 0), hd=(13, 1, 1)), {}), (0.46, dict(ch=(0, -1.6, 0), hd=(12, 0, 1)), {}), (0.62, dict(ch=(0, 0.6, 0), hd=(-8, 3, 0)), {}), (0.80, dict(ch=(0, -1.4, 0), hd=(-10, 1, -1)), {}), (0.92, dict(ch=(0, 0, 0), hd=(-3, 1, 0)), {})])


@free
def sakube_sit_talk():
    """He rubs the knee that tells him the weather."""
    rub = lambda f: dict(rh=S(0.30 + f, -0.14, -0.355), wd=(26, -6), ro=0.6)
    return goes_round("sakube_sit_talk", LEGS, 170, [(0.0, {}, {}), (0.12, dict(ch=(0, 5, 0), hd=(2, -4, 1)), rub(0.0)), (0.22, dict(ch=(0, 7, 0), hd=(4, -8, 2)), rub(0.05)), (0.32, dict(ch=(0, 5, 0), hd=(4, -4, 1)), rub(-0.01)), (0.42, dict(ch=(0, 7, 0), hd=(2, 2, 0)), rub(0.05)),
                                               (0.56, dict(ch=(0, 1, 0), hd=(6, -6, 2)), dict(rh=S(0.30, -0.24, -0.20), wd=(20, 36), ro=1.0)), (0.68, dict(ch=(0, 0, 0), hd=(4, 0, 0)), dict(rh=S(0.31, -0.22, -0.22), wd=(30, 28), ro=1.0)), (0.84, dict(ch=(0, 0, 0), hd=(0, 2, 0)), {})])


# --- She reads -------------------------------------------------------------------------------------------------------------------------------------------------

READS = dict(KNEEL, **feet_back(KNEEL, 0.10), pel=(-0.10, 0.0, -0.625), pelr=(0, 8, 0), ch=(2, 20, 0), hd=(-2, 33, 0), lh=S(0.37, 0.17, -0.338), ld=(-62, 0), kf=(0.95, -0.25, -0.10), lo=1.8, el=14,
             rh=S(0.38, -0.10, -0.325), wd=(58, 0), kd=(0.95, 0.25, -0.15), ro=1.5, er=16)


@free
def alin_read():
    """The left hand keeps the page flat, a finger of the right one goes down the column, and the head goes with it. At the foot of the page she stops, before she turns it."""
    c = Clip("alin_read", "hub", frames=270, fps=30, loop=True)
    columns = ((0.00, 0.045, -0.050), (0.24, -0.040, -0.050), (0.29, 0.045, -0.020), (0.53, -0.040, -0.020), (0.58, 0.045, 0.012), (0.80, -0.045, 0.012))
    key = lambda u, pose: c.key(u=u, pose=rests(READS, pose, rh=pose["rh"]))
    for u, f, l in columns:                                                 # three columns, from the right to the left
        key(u, dict(shifted(READS, ch=(1.0 * (l * 20), -6 * f, 0), hd=(40 * l, -34 * f, 0)), rh=hand(READS, f, l, 0.0)))
    key(0.86, dict(shifted(READS, ch=(0, 0, 0), hd=(0, -3, 0)), rh=hand(READS, 0.0, 0.07, 0.030), wd=(66, 14), ro=1.0))          # the page goes over
    key(0.91, dict(shifted(READS, ch=(1, -1, 0), hd=(3, -5, 1)), rh=hand(READS, 0.0, 0.02, 0.075), wd=(50, 30), ro=0.8))
    key(0.955, dict(shifted(READS, ch=(0, 0, 0), hd=(-3, 0, 0)), rh=hand(READS, 0.02, -0.075, 0.018), wd=(50, 6), ro=1.2))
    return c


@free
def alin_read_talk():
    """The finger stays on the line where she was; she looks up over it."""
    return goes_round("alin_read_talk", READS, 170, [(0.0, dict(hd=(0, -24, 0), ch=(0, -5, 0)), {}), (0.16, dict(hd=(3, -28, 2), ch=(1, -7, 0)), {}), (0.32, dict(hd=(-1, -20, 0), ch=(0, -5, 0)), {}), (0.46, dict(hd=(0, -4, 0), ch=(0, -1, 0)), {}), (0.60, dict(hd=(1, -3, 0), ch=(0, -1, 0)), {}),
                                                (0.74, dict(hd=(-3, -26, -2), ch=(-1, -6, 0)), {}), (0.88, dict(hd=(-1, -23, 0), ch=(0, -5, 0)), {})], still=True)


# --- Asleep over the desk -------------------------------------------------------------------------------------------------------------------------------------------

# The desk is before him, its top at DESK. Both forearms lie on it, the head on the left one, turned to where she sits.
DESK = 0.30
ASLEEP = dict(KNEEL, **feet_back(KNEEL, 0.14), pel=(-0.13, 0.0, -0.628), pelr=(0, 34, 0), ch=(0, 70, -3), hd=(44, 78, -40), lh=S(0.40, -0.04, -0.120), ld=(-74, 0), kf=(0.55, -0.80, -0.02), lo=1.8, el=42, rh=S(0.44, -0.22, -0.120), wd=(36, 0), kd=(0.90, 0.35, -0.02), ro=1.8, er=9)


@free
def sakichi_sleep():
    """He sleeps as somebody sleeps who has done it: at once, and with the whole weight of his head. The back sinks by a finger's breadth and comes up again, and that is all there is to be
    seen of him; head, shoulders and hands lie on the desk. It never comes up higher than in the first frame, over which the red cloth has fallen (assets_keep.py)."""
    c = Clip("sakichi_sleep", "hub", frames=168, fps=30, loop=True)
    for i in range(16):
        out = 0.5 - 0.5 * math.cos(2 * math.pi * i / 8)
        c.key(u=i / 16, pose=rests(ASLEEP, shifted(ASLEEP, pel=(-0.0046 * out, 0, -0.0084 * out), pelr=(0, 3.75 * out, 0), ch=(0, -1.75 * out, 0), hd=(0, -0.22 * out, 0), er=-8.0 * out, el=-0.45 * out)))
    return c


# --- The way down to the river -----------------------------------------------------------------------------------------------------------------------------------

@free
def alin_walk():
    """She carries nothing any more. The arms hang and go with the steps, and she looks where the path goes."""
    pose = dict(BODY, pel=(0.0, 0.0, -0.030), ch=(0, 2, 0), hd=(0, 5, 0), rh=S(0.03, -0.195, -0.525), wd=(0, 10), kd=(0.12, 0.05, -0.97), lh=S(0.03, 0.195, -0.525), ld=(0, 10), kf=(0.12, -0.05, -0.97), ro=0.7, lo=0.7)
    c = locomotion(HUB, "walk", "f", pose, arms=1.7)
    c.name = "alin_walk"
    return c


# --- In the boat ------------------------------------------------------------------------------------------------------------------------------------------------

# Two in a row on the bottom of a ferry: no elbow further out than the shoulder, no foot in the back of the one in front. The hands hold one another before the shins.
ABOARD = dict(SLOUCH, pel=(-0.18, 0.0, -0.775), pelr=(0, -12, 0), ch=(0, 20, 0), hd=(0, 2, 0), fl=(0.19, 0.070, 4, 0, 0.0), fr=(0.20, -0.070, -4, 0, 0.0), pl=(0.55, -0.10, 0.83), pr=(0.55, 0.10, 0.83),
              rh=S(0.40, -0.030, -0.245), wd=(80, 0), kd=(0.10, 0.98, -0.15), ro=0.9, lh=S(0.415, 0.030, -0.265), ld=(-80, 0), kf=(0.10, -0.98, -0.15), lo=0.9, el=46, er=46)


@free
def boat_sit():
    """The water moves all of them alike, and each of them looks where it goes. Nobody has anything to do."""
    c = Clip("boat_sit", "hub", frames=240, fps=30, loop=True)
    for i in range(12):
        a = 2 * math.pi * i / 12
        roll, breath = math.sin(2 * a), math.sin(3 * a + 0.6)
        c.key(u=i / 12, pose=rests(ABOARD, shifted(ABOARD, pel=(0, 0.004 * roll, 0), ch=(0.6 * math.sin(a), 0.9 * breath, 1.3 * roll), hd=(5.0 * math.sin(a + 0.4), 1.5 * math.sin(a + 2.0), -1.2 * roll))))
    return c


# Choshichi in the stern. The pole goes down behind him on the right, into the water; the lower hand is the right one. (Its end is said to be at his fist, or off_floor() would lay it down.)
BOAT_POLE = Weapon("SM_BoatPole_A", 0.0205, 1.50, -0.42, slide=-0.42, tilt=6, round=True, up=0)
POLING = dict(BODY, pel=(-0.02, 0.0, -0.060), pelr=(-12, 6, 0), ch=(-20, 12, 0), hd=(-4, 2, 0), fl=(0.17, 0.12, 6, 0, 0), fr=(-0.17, -0.13, -34, 0, 0), rh=S(0.17, -0.27, -0.27), wd=(24, 66), ro=0.0, er=16, lg=1.0, at=0.46, lo=0.0, el=20)


@free
def boat_pole():
    """He lets it stand on the ground of the river, leans into it, and the boat goes away under him; then he draws it after him, hand over hand it would be, if one saw it from nearer."""
    c = Clip("boat_pole", "hub", frames=156, fps=30, loop=True, main=BOAT_POLE, shows=[Shown(BOAT_POLE, "main", "hand_r")])
    for u, offsets, more in ((0.00, {}, {}), (0.14, dict(pel=(0.03, 0, -0.010), pelr=(0, 5, 0), ch=(0, 8, 0), hd=(0, -3, 0)), dict(rh=S(0.20, -0.26, -0.29), wd=(24, 61))),
                             (0.36, dict(pel=(0.09, 0, -0.045), pelr=(4, 11, 0), ch=(6, 22, 0), hd=(0, -9, 0)), dict(rh=S(0.23, -0.25, -0.31), wd=(24, 54))),
                             (0.54, dict(pel=(0.10, 0, -0.050), pelr=(4, 12, 0), ch=(7, 25, 0), hd=(0, -10, 0)), dict(rh=S(0.22, -0.25, -0.32), wd=(24, 52))),
                             (0.76, dict(pel=(0.02, 0, -0.005), pelr=(-2, 1, 0), ch=(-2, 2, 0), hd=(2, 1, 0)), dict(rh=S(0.17, -0.27, -0.24), wd=(24, 63))), (0.90, dict(ch=(0, -2, 0), hd=(5, 2, 0)), {})):
        c.key(u=u, pose=dict(shifted(POLING, **offsets), **more))
    return c
