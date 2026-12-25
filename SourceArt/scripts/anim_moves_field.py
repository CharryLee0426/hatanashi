"""The people of chapter 4 who are not in the fight yet, or on the player's side of it: Higaki's men, who sit until the banner is somebody's, get up for him who has it and
turn round; the women who embroider it; those who go on board; and the thrust of the two old spearmen who stay with Sakichi.

The men have one set of clips for each weapon. `soldier_sit`, `soldier_rise` and `soldier_answer` are for a sword; the same with `_wall` behind it for a long spear."""
import math

from mathutils import Vector

from anim_bake import GROUND, Shown
from anim_gait import locomotion
from anim_hub import HUB, KNEEL, STAND
from anim_keys import Clip, sphere as S
from anim_moves import free, move
from anim_moves_higaki import beside
from anim_pose import BODY, moved, shifted
from anim_rig import direction
from anim_style_katana import KATANA, KATANA_READY
from anim_style_spear import SPEAR, SPEAR_READY

# --- Down on the ground -------------------------------------------------------------------------------------------------------------------------------
# Cross-legged, the back round: they have sat there since the morning. The sword lies over the knees, the spear stands beside the right one and carries an arm.
LEGS = dict(pel=(-0.12, 0.0, -0.775), pelr=(0, -14, 0), fl=(0.13, -0.045, -58, 38, 0.050), fr=(0.27, 0.065, 58, 38, 0.050), pl=(0.52, 0.80, 0.02), pr=(0.52, -0.80, 0.02))
SITS = dict(BODY, ch=(0, 20, 0), hd=(0, 8, 0), rh=S(0.29, -0.23, -0.275), wd=(95, 3), edge=(0.9, 0.1, 0.2), er=16, lh=S(0.30, 0.20, -0.275), ld=(-64, -8), el=14, lo=1.3, **LEGS)
SITS_WALL = dict(BODY, ch=(-4, 17, 2), hd=(2, 8, 2), ob=(0.17, -0.345, 0.950), od=(-15, 93.0), oe=(0.75, 0.55, 0), edge=(0.75, 0.55, 0), ow=1.0, rg=1.0, rat=-0.30, rh=S(0.29, -0.28, 0.04), wd=(-15, 93), er=6,
                 lh=S(0.28, 0.21, -0.340), ld=(-64, -8), el=14, lo=1.0, **LEGS)
SHAFT = Shown(SPEAR, "thing", GROUND)


def sitting(name, pose, **more):
    """One breath and a half, and once he looks along the row to see whether somebody else has moved."""
    c = Clip(name, "hub", frames=200, fps=30, loop=True, **more)
    for t, breath, look, nod in ((0, 0, 0, 0), (25, 1, 0, -1), (50, 0, 3, 1), (75, 1, 20, -3), (100, 0, 24, -2), (125, 1, 6, 0), (150, 0, -4, 2), (175, 1, -3, 1), (200, 0, 0, 0)):
        c.key(t=t, pose=still(shifted(pose, pel=(0, 0, 0.002 * breath), ch=(0.12 * look, -1.8 * breath, 0.02 * look), hd=(look, nod, 0)), pose))
    return c


def still(pose, like):
    """The hands and what is in them stay where they are while the back moves."""
    return dict(pose, **{name: like[name] for name in ("rh", "wd", "lh", "ld", "edge") if name in like})


@free
def soldier_sit():
    return sitting("soldier_sit", SITS, main=KATANA)


@free
def soldier_sit_wall():
    return sitting("soldier_sit_wall", SITS_WALL, thing=SPEAR, shows=[SHAFT])


# --- Up -----------------------------------------------------------------------------------------------------------------------------------------------
# On his feet, the weapon down: he stands already where he will fight, and has not turned yet.
def on_feet(ready, **more):
    return dict(ready, pel=(ready["pel"][0], ready["pel"][1], -0.055), pelr=(ready["pelr"][0] * 0.6, 3, 0), ch=(ready["ch"][0] * 0.6, 8, 0), hd=(0, 5, 0), pl=(0, 0, 0), pr=(0, 0, 0), **more)


UP = on_feet(KATANA_READY, lg=0.0)
UP.update(rh=S(0.17, -0.27, -0.42), wd=(-4, -24), edge=(0.6, 0, -0.8), lh=S(0.10, 0.27, -0.45), ld=(-10, 10), er=6, el=4, lo=0.4)
# The spear is a staff now, with its butt on the ground, and the hand is where it will hold it.
UP_WALL = on_feet(SPEAR_READY, lg=0.0)
UP_WALL.update(ob=(0.17, -0.345, 0.950), od=(-15, 93.0), oe=(0.75, 0.55, 0), edge=(0.75, 0.55, 0), ow=1.0, rg=1.0, rat=0.0, rh=S(0.20, -0.25, -0.33), wd=(-15, 93), lh=S(0.08, 0.27, -0.45), ld=(-10, 10), er=8, el=4, lo=0.4)


def rises(c, sits, up, front, push):
    """He leans over his feet first; the one that will be behind goes under him, the other one ahead, and then the legs do it. `front`: the foot that is ahead when he stands.
    `push`: the left hand on its way: on the ground, or on the shaft."""
    behind = "r" if front == "l" else "l"
    side = 1.0 if front == "l" else -1.0
    c.key(t=0, pose=sits)
    c.key(t=5, pel=(-0.10, 0.0, -0.770), pelr=(0, 2, 0), ch=(sits["ch"][0], 34, 0), hd=(0, 6, 0))
    c.key(t=12, pel=(0.02, 0.0, -0.562), pelr=(0, 30, 0), ch=(sits["ch"][0], 50, 0), hd=(0, 14, 0), **push)
    c.key(t=20, pel=(0.05, 0.0, -0.400), pelr=(up["pelr"][0] * 0.6, 28, 0), ch=(up["ch"][0] * 0.6, 44, 0), hd=(0, 12, 0))
    c.key(t=29, pel=(0.03, 0.0, -0.150), pelr=(up["pelr"][0], 12, 0), ch=(up["ch"][0], 20, 0), hd=(0, 6, 0))
    c.key(t=36, pose=up)
    # The knees come together over the feet as soon as these are under him.
    c.key(t=5, pl=(0.62, 0.72, 0.10), pr=(0.62, -0.72, 0.10))
    c.key(t=10, pl=(0.72, 0.46, 0.15), pr=(0.72, -0.46, 0.15))
    c.key(t=18, pl=(0.45, 0.12, 0.05), pr=(0.45, -0.12, 0.05))
    c.key(t=26, pl=(0, 0, 0), pr=(0, 0, 0))
    c.step(behind, 2, 9, up["f" + behind][:3], lift=0.11, out=48, land=48)
    c.key(t=14, **{"f" + behind: up["f" + behind][:3] + (44, 0)})
    c.key(t=24, **{"f" + behind: up["f" + behind][:3] + (22, 0)})
    c.key(t=33, **{"f" + behind: up["f" + behind][:3] + (0, 0)})
    c.step(front, 6, 14, up["f" + front][:3], lift=0.09, out=20)
    c.key(t=36, **{"f" + front: up["f" + front]})
    return c


@free
def soldier_rise():
    """The sword over the knees goes to the side, the left hand on the ground, and up."""
    c = Clip("soldier_rise", "katana", frames=36, main=KATANA, even=True)
    rises(c, SITS, UP, "r", dict(lh=S(0.24, 0.30, -0.42), ld=(-30, -30)))
    c.key(t=8, rh=S(0.22, -0.30, -0.33), wd=(48, 6), edge=(0.6, -0.2, -0.6), er=20)
    c.key(t=16, rh=S(0.28, -0.30, -0.34), wd=(6, 2), edge=(0.6, 0, -0.8), er=14)
    c.key(t=22, lh=S(0.24, 0.27, -0.42), ld=(-20, -10))
    return c


@free
def soldier_rise_wall():
    """He pulls himself up on the spear, hand over hand."""
    c = Clip("soldier_rise_wall", "wall", frames=36, even=True, thing=SPEAR, shows=[SHAFT])
    rises(c, SITS_WALL, UP_WALL, "l", dict(lh=S(0.34, 0.16, -0.22), ld=(-40, 10)))
    c.key(t=14, rat=-0.30)
    c.key(t=30, rat=0.0)
    return c


# --- And round --------------------------------------------------------------------------------------------------------------------------------------------
HAT_AT, HAT_OFF = 8, 10                              # frames: his hand is at the brim; the hat has left his head (HatOff in HataFighterDress.cpp)


def round_him(at, turn):
    return (at[0] + turn, at[1], at[2])


def answers(c, up, ready):
    """The left hand goes to the brim and strikes the hat off, the chin comes up: here. Backwards it is how he puts it on again."""
    chest = up["ch"]
    turn = 0.8 * chest[0]                            # he stands sideways behind a spear, and the arm with him
    c.key(t=0, pose=up)
    c.key(t=5, lh=round_him(S(0.20, 0.24, 0.10), turn), ld=(40 + turn, 50), el=30, lo=0.7, hd=(4, 8, 0))
    c.key(t=HAT_AT, lh=round_him(S(0.155, 0.225, 0.315), turn), ld=(60 + turn, 40), el=44, lo=0.4, hd=(6, 9, 0), ch=(chest[0] + 4, 7, 2))
    c.key(t=HAT_OFF + 3, lh=round_him(S(0.12, 0.52, 0.22), turn), ld=(80 + turn, 20), el=30, lo=1.2, hd=(2, -8, 0), ch=(chest[0] + 10, 0, 0))
    c.key(t=HAT_OFF + 7, lh=round_him(S(0.20, 0.42, -0.10), turn), ld=(40 + turn, 10), el=16, lo=0.8, hd=(0, -7, 0), ch=(chest[0], 2, 0))
    c.key(t=24, pose=ready)
    # The game turns him to his new foe meanwhile, so his feet do not stay where they are.
    c.step("l", 2, 8, up["fl"][:3], lift=0.05)
    c.step("r", 9, 15, up["fr"][:3], lift=0.05)
    c.step("l", 16, 22, up["fl"][:3], lift=0.04)
    return c


@free
def soldier_answer():
    c = answers(Clip("soldier_answer", "katana", frames=24, main=KATANA, even=True), UP, dict(KATANA_READY, pl=(0, 0, 0), pr=(0, 0, 0)))
    c.key(t=16, rh=S(0.22, -0.20, -0.38), wd=(0, 10), lg=0.0)
    return c


@free
def soldier_answer_wall():
    ready = dict(SPEAR_READY, ow=0.0, rg=0.0, rat=0.0, ob=UP_WALL["ob"], od=UP_WALL["od"], oe=UP_WALL["oe"], edge=(0.2, 0.1, -0.95), pl=(0, 0, 0), pr=(0, 0, 0))
    c = answers(Clip("soldier_answer_wall", "wall", frames=24, even=True, thing=SPEAR, shows=[Shown(SPEAR, "thing", GROUND, 0, 11), Shown(SPEAR, "main", "hand_r", 12, None, read=22)]), UP_WALL, ready)
    c.key(t=12, ow=1.0, rg=1.0, lg=0.0)
    c.key(t=15, ow=0.0, rg=0.0, rh=S(0.17, -0.27, -0.31), wd=(-10, 86), edge=(0.75, 0.55, 0))
    c.key(t=17, lg=0.0)
    return c


# --- The women at the red banner --------------------------------------------------------------------------------------------------------------------------
# It lies on mats before their knees. The left hand holds the cloth down, the right one goes through it and draws the thread out as long as it still is.
# Their shins lie on the ground, as those of crowd_kneel do; with the feet of KNEEL the knees stay twenty centimetres up.
BENT = dict(KNEEL, pel=(-0.14, 0.0, -0.630), pelr=(0, 28, 0), ch=(0, 54, 0), hd=(0, 40, 0), fl=(-0.46, 0.09, -4, 158, 0.075), fr=(-0.46, -0.09, 4, 158, 0.075), rh=S(0.30, -0.055, -0.435), wd=(80, -10), kd=(0.60, 0.30, -0.70), lh=S(0.33, 0.145, -0.425), ld=(-70, 0), kf=(0.90, 0.0, -0.25), ro=0.25, lo=1.5, er=18, el=20)


@free
def embroider():
    """Three stitches; each time the thread is a little shorter. Behind the third one she strokes the cloth flat with the side of her hand."""
    c = Clip("embroider", "hub", frames=240, fps=30, loop=True)
    c.key(t=0, pose=BENT)
    at = 0
    for out, wide, lift in ((56, 1.0, 4.0), (52, 0.86, 3.0), (50, 0.72, 2.5)):
        c.key(t=at + 8, rh=S(0.30, -0.055, -0.455), wd=(80, -16), ch=(0, 51, 0), hd=(0, 42, 0))                                        # down through the cloth
        c.key(t=at + 14, rh=S(0.30, -0.060, -0.430), wd=(76, -4), kd=(0.60, 0.20, -0.60))
        c.key(t=at + 26, rh=S(0.26 + 0.02 * (1 - wide), -0.055 - 0.22 * wide, -0.41 + 0.24 * wide), wd=(40, 26), kd=(0.60, -0.10, 0.10), er=30, ch=(-lift, 50 - 1.4 * lift, 0), hd=(-lift, 38, 0))
        c.key(t=at + 32, rh=S(0.25 + 0.02 * (1 - wide), -0.055 - 0.26 * wide, -0.40 + 0.25 * wide), wd=(34, 30), kd=(0.60, -0.15, 0.15), er=32)
        c.key(t=at + out - 8, rh=S(0.29, -0.09, -0.38), wd=(70, 6), kd=(0.60, 0.20, -0.45), er=20, ch=(0, 49, 0), hd=(0, 40, 0))
        at += out
    c.key(t=170, rh=S(0.29, -0.13, -0.365), wd=(84, 0), kd=(0.80, 0.10, -0.45), ro=0.8, ch=(0, 49, 0), hd=(-2, 40, 0))
    c.key(t=186, rh=S(0.36, 0.02, -0.370), wd=(84, 0), kd=(0.80, 0.10, -0.45), ro=1.0, ch=(4, 52, 0), hd=(4, 42, 0))
    c.key(t=204, rh=S(0.31, -0.12, -0.350), wd=(84, 0), kd=(0.80, 0.10, -0.45), ro=0.9, ch=(-2, 47, 0), hd=(-3, 34, 0))
    c.key(t=222, rh=S(0.29, -0.09, -0.375), wd=(80, -4), ro=0.4, ch=(0, 44, 0), hd=(-6, 30, 0))
    c.key(t=240, pose=BENT)
    for t in (60, 150):
        c.key(t=t, lh=S(0.33, 0.145, -0.425), lo=1.5)
    c.key(t=108, lh=S(0.335, 0.135, -0.425), lo=1.4)
    return c


@free
def embroider_talk():
    """She lets the needle rest in the cloth and looks up from her work without straightening, and goes on looking up while her hand has gone back to it."""
    c = Clip("embroider_talk", "hub", frames=180, fps=30, loop=True)
    up = dict(BENT, pelr=(0, 25, 0), ch=(0, 45, 0), hd=(0, 4, 0), rh=S(0.315, -0.10, -0.462), wd=(72, -8), kd=(0.65, 0.20, -0.62), lh=S(0.335, 0.15, -0.450), kf=(0.90, 0.0, -0.25))
    c.key(t=0, pose=up)
    c.key(t=22, ch=(2, 42, 0), hd=(0, -1, 2))
    c.key(t=50, ch=(-4, 43, 0), hd=(-2, 3, 0), rh=S(0.35, -0.20, -0.31), wd=(48, 24), kd=(0.70, 0.0, 0.10), ro=0.7)
    c.key(t=68, ch=(-4, 45, 0), hd=(-3, 9, -2), rh=S(0.37, -0.16, -0.34), wd=(56, 16), kd=(0.75, 0.0, -0.05), ro=0.8)
    c.key(t=96, ch=(0, 46, 0), hd=(0, 5, 0), rh=S(0.315, -0.10, -0.458), wd=(72, -8), kd=(0.65, 0.20, -0.62), ro=0.3, lh=up["lh"])
    c.key(t=126, ch=(3, 51, 0), hd=(4, 26, 0), rh=S(0.315, -0.10, -0.436), lh=S(0.335, 0.15, -0.424))                             # down to the cloth for a moment, whether it still lies as it should
    c.key(t=150, ch=(2, 48, 0), hd=(2, 12, 1), rh=S(0.315, -0.10, -0.450), lh=S(0.335, 0.15, -0.438))
    c.key(t=180, pose=up)
    return c


# --- On board ------------------------------------------------------------------------------------------------------------------------------------------------
@free
def board_boat():
    """Six steps to the gunwale with everything they own in the crook of the left arm; the right hand holds it there. The planks move, and they look where they tread."""
    pose = dict(BODY, pel=(0.0, 0.0, -0.075), ch=(0, 10, 0), hd=(0, 22, 0), rh=S(0.27, 0.02, -0.21), wd=(80, 80), kd=(0.20, 0.97, 0.05), lh=S(0.25, -0.03, -0.31), ld=(80, 80), kf=(0.20, -0.97, 0.05), ro=0.6, lo=0.6, er=14, el=12)
    c = locomotion(HUB, "walk", "f", pose, arms=0.0)
    c.name = "board_boat"
    for name in ("rh", "lh"):
        f, l, u = tuple(direction(*pose[name][:2]) * pose[name][2])
        c.keys[name] = [(t, S(f, l + 0.006 * math.sin(2 * math.pi * t / c.frames), u - 0.010 * math.cos(4 * math.pi * t / c.frames))) for t, _ in c.keys[name]]
    return c


# --- The two old spears -------------------------------------------------------------------------------------------------------------------------------------------
@move("ally_thrust", "spear")
def ally_thrust(c, L):
    """They have done this for twenty years and do no more of it than it needs: the butt drawn back past the right hip, a short step, and the shaft goes out along the ribs.
    The hips do it, not the arms."""
    r = SPEAR_READY
    c.key(w=0, pose=r)
    c.key(w=0.50, pel=(-0.11, 0.0, -0.150), pelr=(-46, 5, 0), ch=(-60, 10, 0), hd=(0, 5, 0), rh=beside(-60, 0.06, 0.27, -0.27), wd=(6, 1), at=0.66, er=24)
    c.key(w=0.78, pel=(-0.125, 0.0, -0.160), pelr=(-48, 5, 0), ch=(-63, 10, 0), hd=(0, 6, 0), rh=beside(-63, 0.05, 0.27, -0.27), wd=(6, 0), at=0.66)
    c.key(a=0.0, pel=(0.10, 0.0, -0.170), pelr=(-24, 9, 0), ch=(-34, 14, 0), hd=(0, 5, 0), rh=beside(-34, 0.16, 0.25, -0.25), wd=(4.0, 1), at=0.44, er=24)
    c.key(a=0.5, pel=(0.15, 0.0, -0.180), pelr=(-10, 11, 0), ch=(-14, 17, 0), hd=(0, 5, 0), rh=beside(-14, 0.23, 0.24, -0.23), wd=(3.5, 1), at=0.32, er=24)
    c.key(a=1.0, pel=(0.16, 0.0, -0.185), pelr=(-10, 11, 0), ch=(-13, 17, 0), hd=(0, 5, 0), rh=beside(-13, 0.23, 0.24, -0.23), wd=(3.5, 1), at=0.32)
    c.key(r=0.20, pel=(0.17, 0.0, -0.180), pelr=(-12, 11, 0), ch=(-16, 18, 0), hd=(0, 7, 0), rh=beside(-16, 0.21, 0.24, -0.24), wd=(3.5, 2), at=0.34)
    c.key(r=0.56, pel=(0.02, 0.0, -0.140), pelr=(-32, 7, 0), ch=(-44, 12, 0), hd=(0, 5, 0), rh=beside(-44, 0.12, 0.26, -0.29), wd=(5, 5), at=0.54, er=12)
    c.key(r=1.0, pose=r)
    c.step("l", dict(w=0.72), dict(a=0.35), (r["fl"][0] + 0.24, r["fl"][1] + 0.02, r["fl"][2]), lift=0.05)
    c.step("l", dict(r=0.40), dict(r=0.86), r["fl"][:3], lift=0.03)
