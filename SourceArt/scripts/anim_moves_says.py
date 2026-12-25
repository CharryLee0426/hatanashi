"""Those who say something where nobody has time for it. Between two parts of a fight a boss speaks with the weapon in his hand; a man who has lost sits on the ground, or lies there, and
answers; and one who was hurt stands with the others and holds his side. None of it hits anybody."""
import math

from anim_hub import SLOUCH, STAND
from anim_keys import Clip, sphere as S
from anim_moves import free
from anim_moves_rest import LIES, rests
from anim_moves_higaki import WHISK, at_belt
from anim_moves_talk import BESIDE, LIES as SWORD_LIES, SHEATH, STANDS, TAKEN, WORN, thread
from anim_bake import GROUND, Shown
from anim_pose import BODY, on_sheath, shifted
from anim_rig import Weapon
from anim_style_dual import DUAL_IDLE
from anim_style_genkeilast import STYLE as LAST
from anim_style_genkeispear import SPEAR_IDLE
from anim_style_genkeisword import SWORD_IDLE
from anim_style_gensai import GENSAI_IDLE
from anim_style_higaki import HIGAKI_IDLE
from anim_style_katana import KATANA


def says(name, style, pose, frames, steps, **more):
    """`steps`: (share of the loop, changes for shifted(), and whatever stands instead of what is in the pose)."""
    c = Clip(name, style, frames=frames, fps=30, loop=True, **more)
    for u, offsets, instead in steps:
        c.key(u=u, pose=dict(shifted(pose, **offsets), **instead))
    return c


# --- With the weapon in the hand ------------------------------------------------------------------------------------------------------------------------------

@free
def twin_says():
    """Out of breath, both points down. What she means, she shows with the chin, and once the right blade comes up as far as his knees: you."""
    up = dict(rh=S(0.32, -0.25, -0.30), wd=(10, -16), er=14)
    return says("twin_says", "dual", DUAL_IDLE, 144, [
        (0.00, {}, {}), (0.10, dict(ch=(2, -4, 0), hd=(2, -6, 2)), {}), (0.20, dict(ch=(3, 0, 0), hd=(0, 2, 0)), {}), (0.32, dict(ch=(7, 1, 0), hd=(2, 0, -1)), up),
        (0.44, dict(ch=(7, 2, 0), hd=(0, 5, 0)), dict(up, wd=(8, -20))), (0.58, dict(ch=(1, -3, 0), hd=(-2, -3, 1)), {}), (0.72, dict(ch=(-2, 1, 0), hd=(-3, 3, 0)), {}), (0.86, dict(ch=(-1, -3, 0), hd=(0, -1, 0)), {})])


@free
def higaki_says():
    """The butt on the ground, the weight on the shaft. The free hand says it: open, palm up, and then the fist against his own breast."""
    open_, breast = dict(lh=S(0.42, 0.24, -0.16), ld=(-20, 24), el=12, lo=0.9), dict(lh=S(0.25, 0.04, -0.13), ld=(-80, 30), el=30, lo=0.0)
    return says("higaki_says", "higaki", HIGAKI_IDLE, 168, [
        (0.00, {}, {}), (0.10, dict(ch=(3, -5, 0), hd=(2, -4, 1)), dict(lh=S(0.32, 0.26, -0.28), ld=(-34, 16), el=18, lo=0.7)), (0.20, dict(ch=(6, -3, 0), hd=(0, -3, 2)), open_), (0.32, dict(ch=(6, 1, 0), hd=(-1, 4, 0)), dict(open_, lh=S(0.40, 0.20, -0.20))),
        (0.46, dict(ch=(0, -2, 0), hd=(2, 2, -1)), breast), (0.56, dict(ch=(0, 1, 0), hd=(2, 6, 0)), dict(breast, lh=S(0.25, 0.04, -0.15))), (0.72, dict(ch=(1, -3, 0), hd=(0, 0, 0)), {}), (0.88, dict(ch=(0, 1, 0), hd=(-2, 2, 0)), {})])


@free
def gensai_says():
    """The rod points along the row of guns while he counts what did not go off, and comes back to him upright."""
    return says("gensai_says", "gensai", GENSAI_IDLE, 150, [
        (0.00, {}, {}), (0.12, dict(ch=(0, -2, 0), hd=(3, -3, 0)), dict(rh=S(0.28, -0.26, -0.24), wd=(14, 40))), (0.24, dict(ch=(-10, -1, 0), hd=(-8, -2, 0)), dict(rh=S(0.44, -0.30, -0.06), wd=(-10, 14), er=10)),
        (0.36, dict(ch=(-14, 0, 0), hd=(-12, 0, 0)), dict(rh=S(0.42, -0.34, -0.06), wd=(-20, 12), er=10)), (0.52, dict(ch=(-2, 0, 0), hd=(2, 3, 0)), dict(rh=S(0.26, -0.25, -0.26), wd=(16, 60))), (0.68, dict(ch=(0, -2, 0), hd=(0, 2, 0)), {}),
        (0.84, dict(ch=(0, 1, 0), hd=(-2, 1, 0)), {})])


@free
def genkei_says_spear():
    """He does not move for it. The hand that hangs beside him opens, and shuts again."""
    return says("genkei_says_spear", "genkeispear", SPEAR_IDLE, 180, [
        (0.00, {}, {}), (0.14, dict(ch=(1, -2, 0), hd=(2, -2, 0)), {}), (0.28, dict(ch=(2, -1, 0), hd=(3, 2, 1)), dict(lh=S(0.24, 0.27, -0.36), ld=(-6, 26), lo=0.8)), (0.42, dict(ch=(2, 0, 0), hd=(1, 5, 0)), dict(lh=S(0.26, 0.25, -0.34), ld=(-12, 28), lo=0.8)),
        (0.58, dict(ch=(0, -1, 0), hd=(0, 1, 0)), {}), (0.80, dict(ch=(-1, 0, 0), hd=(-3, 1, 0)), {})])


@free
def genkei_says_sword():
    """The blade hangs. He looks at one after the other, as one who reads out a list, and at each the point lifts by a hand's breadth."""
    return says("genkei_says_sword", "genkeisword", SWORD_IDLE, 180, [
        (0.00, {}, {}), (0.12, dict(ch=(4, -1, 0), hd=(8, 0, 0)), dict(rh=S(0.15, -0.31, -0.43), wd=(-4, -30))), (0.26, dict(ch=(5, 0, 0), hd=(10, 4, 0)), {}), (0.40, dict(ch=(-2, -1, 0), hd=(-6, 0, 0)), dict(rh=S(0.15, -0.32, -0.43), wd=(-12, -30))),
        (0.54, dict(ch=(-4, 0, 0), hd=(-10, 4, 0)), {}), (0.72, dict(ch=(0, -2, 0), hd=(0, -1, 0)), {}), (0.88, dict(ch=(0, 0, 0), hd=(1, 2, 0)), {})])


@free
def genkei_says_last():
    """An old man in his house coat, out of breath: the shoulders go up and down with it, and the free hand finds nothing to hold on to."""
    return says("genkei_says_last", "genkeilast", LAST.idle, 160, [
        (0.00, {}, {}), (0.12, dict(ch=(0, -4, 0), hd=(1, -2, 0)), {}), (0.26, dict(ch=(1, 2, 0), hd=(3, 4, 1)), {}), (0.40, dict(ch=(0, -4, 0), hd=(1, 0, 0)), {}), (0.56, dict(ch=(-1, 2, 0), hd=(-2, 5, -1)), {}), (0.70, dict(ch=(0, -4, 0), hd=(0, -1, 0)), {}),
        (0.86, dict(ch=(0, 1, 0), hd=(0, 2, 0)), {})])


# --- On the ground ---------------------------------------------------------------------------------------------------------------------------------------------

# He has sat down where he fell: one hand behind him on the ground, the other one on the knee that is up, and he has to look up at everybody.
BEATEN = dict(SLOUCH, pelr=(6, -20, 0), ch=(4, 4, 2), hd=(-2, -10, 3), lh=S(0.38, 0.14, -0.20), ld=(-60, -10), lo=0.7, el=26, rh=S(-0.04, -0.33, -0.44), wd=(-20, 0), ro=0.9, er=6)
PANTS = [(0.0, {}, {}), (0.16, dict(ch=(0, -3.4, 0), hd=(2, 1, 0)), {}), (0.33, dict(ch=(0, 1.0, 0), hd=(5, 3, 1)), {}), (0.50, dict(ch=(0, -3.4, 0), hd=(3, 0, 0)), {}), (0.67, dict(ch=(0, 1.2, 0), hd=(-3, 7, -1)), {}), (0.84, dict(ch=(0, -3.0, 0), hd=(-2, 1, 0)), {})]


@free
def beaten_sit():
    """He gets his breath back and does not take his eyes off the other one for long."""
    return says("beaten_sit", "hub", BEATEN, 150, PANTS)


@free
def beaten_sit_talk():
    """The hand on the knee does the talking."""
    return says("beaten_sit_talk", "hub", BEATEN, 150, [
        (0.00, {}, {}), (0.14, dict(ch=(2, -4, 0), hd=(0, -6, 2)), dict(lh=S(0.38, 0.22, -0.08), ld=(-28, 34), el=14, lo=0.9)), (0.28, dict(ch=(3, -1, 0), hd=(-2, 0, 0)), dict(lh=S(0.40, 0.18, -0.10), ld=(-36, 26), el=14, lo=0.9)),
        (0.42, dict(ch=(1, 2, 0), hd=(2, 6, -1)), {}), (0.58, dict(ch=(0, -3, 0), hd=(4, 0, 1)), {}), (0.72, dict(ch=(2, 0, 0), hd=(0, -2, 0)), dict(lh=S(0.37, 0.18, -0.13), ld=(-46, 14), lo=0.9)), (0.87, dict(ch=(0, 1, 0), hd=(-1, 4, 0)), {})])


# The hand at the back of the head, where the fence was.
SORE = dict(lh=S(0.02, 0.165, 0.215), ld=(-150, 40), el=50, lo=0.9)


@free
def beaten_head():
    """He feels for the place, looks into the palm of his hand, and feels for it again."""
    return says("beaten_head", "hub", dict(BEATEN, **SORE), 180, [
        (0.00, {}, {}), (0.10, dict(ch=(0, -2, 0), hd=(4, 5, 3)), dict(lh=S(0.01, 0.160, 0.235))), (0.20, dict(ch=(0, 1, 0), hd=(5, 8, 4)), dict(lh=S(0.03, 0.170, 0.205))), (0.30, dict(ch=(0, -2, 0), hd=(4, 5, 3)), dict(lh=S(0.01, 0.160, 0.235))),
        (0.44, dict(ch=(2, 2, 0), hd=(4, 22, 0)), dict(lh=S(0.27, 0.10, -0.06), ld=(-60, 70), el=20, lo=1.0)), (0.60, dict(ch=(2, 1, 0), hd=(4, 20, 0)), dict(lh=S(0.28, 0.10, -0.07), ld=(-60, 70), el=20, lo=1.0)), (0.80, dict(ch=(0, -2, 0), hd=(2, 4, 2)), {})])


@free
def beaten_head_talk():
    """The hand stays there while he talks; it is the head that says it."""
    return says("beaten_head_talk", "hub", dict(BEATEN, **SORE), 150, [
        (0.00, {}, {}), (0.12, dict(ch=(2, -4, 0), hd=(0, -4, 2)), {}), (0.26, dict(ch=(3, 1, 0), hd=(-3, 4, -1)), {}), (0.40, dict(ch=(0, -3, 0), hd=(3, 6, 3)), dict(lh=S(0.01, 0.160, 0.235))), (0.54, dict(ch=(0, 1, 0), hd=(3, 2, 2)), {}),
        (0.70, dict(ch=(2, -3, 0), hd=(-2, -4, 0)), {}), (0.86, dict(ch=(0, 1, 0), hd=(0, 3, 1)), {})])


# On his back where he fell, one knee up, the face to the sky, a hand on his belly.
FLAT = dict(LIES, hd=(16, -70, 6), fl=(0.46, 0.14, 12, 0, 0.0), fr=(0.80, -0.14, -22, -42, 0.0), lh=S(0.30, 0.02, 0.13), ld=(-70, 0), kf=(0.2, -0.2, 0.9), lo=0.8, el=20, rh=S(0.22, -0.40, -0.06), wd=(-20, 0), ro=1.0)
HEAVES = [(i / 12, dict(pel=(0, 0, 0.003 * (i % 2)), ch=(0, 3.4 * (i % 2), 0), hd=((0, 0, 4, 14, 16, 8, 0, -4, -6, -4, 0, 0)[i], 1.4 * (i % 2), 0)), {}) for i in range(12)]


@free
def beaten_lie():
    """The chest goes up and down. Whether he gets up again today is a question that he has not come to yet."""
    return says("beaten_lie", "hub", FLAT, 210, HEAVES)


@free
def beaten_lie_talk():
    """He lifts the head from the ground for the first words, and lets it go again. The hand comes off his belly and falls back."""
    lifted = dict(lh=S(0.24, 0.10, 0.28), ld=(-20, 50), kf=(-0.2, -0.5, 0.8), el=10, lo=0.9)
    return says("beaten_lie_talk", "hub", FLAT, 180, [
        (0.00, {}, {}), (0.10, dict(ch=(0, 5, 0), hd=(10, 14, 0)), {}), (0.22, dict(ch=(0, 5, 0), hd=(14, 12, 2)), lifted), (0.36, dict(ch=(0, 3, 0), hd=(12, 3, 2)), dict(lifted, lh=S(0.25, 0.08, 0.25))), (0.50, dict(ch=(0, 0, 0), hd=(4, 0, 0)), {}),
        (0.64, dict(ch=(0, 3, 0), hd=(0, 3, 0)), {}), (0.78, dict(ch=(0, 0, 0), hd=(8, 0, 2)), {}), (0.90, dict(ch=(0, 3, 0), hd=(4, 2, 0)), {})])


# --- Hurt, and on his feet again ------------------------------------------------------------------------------------------------------------------------------

HURT = dict(STAND, pel=(0.0, -0.020, -0.050), pelr=(-4, 4, 4), ch=(-5, 13, 6), hd=(2, 6, 0), lh=S(0.225, -0.075, -0.265), ld=(-88, 0), el=22, lo=0.8, rh=S(0.05, -0.25, -0.49), wd=(10, 8), ro=0.6)


@free
def hurt_stand():
    """A hand pressed to his side. He breathes with the other half, and now and then his weight goes over to the leg that does not mind."""
    return says("hurt_stand", "hub", HURT, 170, [
        (0.00, {}, {}), (0.16, dict(ch=(0, -1.6, 0), hd=(3, 0, 0)), {}), (0.33, dict(ch=(0, 1.0, 0.5), hd=(6, 3, 1)), {}), (0.50, dict(pel=(0, 0.010, 0), ch=(0, -1.8, -1), hd=(4, 0, 0)), {}), (0.60, dict(pel=(0, 0.012, -0.004), ch=(0, 3.5, 1), hd=(0, 9, -2)), {}),
        (0.78, dict(pel=(0, 0.004, 0), ch=(0, 0, 0), hd=(-3, 3, 0)), {}), (0.90, dict(ch=(0, -1.2, 0), hd=(-2, 0, 0)), {})])


# From one knee up to that: he takes his time, and the first try does not do.
DOWN = dict(BODY, pel=(-0.08, 0.0, -0.460), pelr=(-6, 16, 3), ch=(-6, 30, 5), hd=(0, 14, 0), fl=(0.24, 0.13, 10, 0, 0), fr=(-0.34, -0.14, -12, 58, 0), lh=S(0.225, -0.075, -0.265), ld=(-88, 0), el=22, lo=0.8, rh=S(0.24, -0.20, -0.42), wd=(20, -10), ro=0.9, er=10)
HURT_UP, HURT_ROUND = 104, 244


@free
def hurt_kneel():
    """Struck down, and not dead: on one knee, a fist on the ground, the other hand where it hurts. The back goes up and down with the breath, and once he tries to get up and stays where he is."""
    fist = dict(rh=S(0.25, -0.20, -0.53), wd=(24, -20), ro=0.0)
    low = dict(DOWN, pelr=(-6, 24, 3), ch=(-6, 38, 5), hd=(0, 10, 0), **fist)
    return says("hurt_kneel", "hub", low, 200, [
        (0.00, {}, {}), (0.12, dict(ch=(0, -4, 0), hd=(2, 2, 0)), {}), (0.24, dict(ch=(0, 1, 0), hd=(3, 6, 0)), {}), (0.36, dict(ch=(0, -4, 0), hd=(2, 0, 0)), {}), (0.46, dict(ch=(0, 2, 0), hd=(0, 8, 0)), {}),
        (0.56, dict(pel=(0.01, 0, 0.030), ch=(2, -6, 0), hd=(0, -14, 2)), dict(rh=S(0.25, -0.20, -0.56))), (0.64, dict(pel=(0.01, 0, 0.034), ch=(2, -5, 0), hd=(0, -10, 2)), dict(rh=S(0.25, -0.20, -0.56))), (0.76, dict(ch=(0, 4, 0), hd=(-2, 12, 0)), {}), (0.88, dict(ch=(0, -3, 0), hd=(-2, 4, 0)), {})])


@free
def hurt_rises():
    """Up from the knee with the hand on it, and then he stands there as in hurt_stand."""
    c = Clip("hurt_rises", "hub", frames=HURT_ROUND, fps=30, loop_from=HURT_UP, loop_to=HURT_ROUND)
    knee = dict(rh=S(0.30, 0.02, -0.34), wd=(40, -6), ro=0.7, er=22)
    c.key(t=0, pose=DOWN)
    c.key(t=16, pose=dict(shifted(DOWN, ch=(0, 6, 0), hd=(0, 4, 0)), **knee))
    c.key(t=34, pose=dict(shifted(DOWN, pel=(0.05, 0, 0.07), pelr=(0, 10, 0), ch=(0, 8, 0)), **knee))
    c.key(t=46, pose=dict(shifted(DOWN, pel=(0.04, 0, 0.05), pelr=(0, 8, 0), ch=(0, 8, 0), hd=(0, 8, 0)), **knee))
    c.key(t=66, pose=dict(shifted(HURT, pel=(0.02, 0.02, -0.14), pelr=(0, 18, 0), ch=(0, 12, 0), hd=(0, 2, 0)), **dict(knee, rh=S(0.26, -0.04, -0.42))))
    c.key(t=84, pose=shifted(HURT, pel=(0.0, 0.01, -0.02), ch=(0, 5, 0), hd=(0, 4, 0)))
    for i in range(6):
        c.key(t=HURT_UP + (HURT_ROUND - HURT_UP) * i / 6, pose=shifted(HURT, ch=(0, -1.8 * (i % 2), 0), hd=((0, 4, 6, 2, -3, -2)[i], 1.5 * (i % 2), 0)))
    c.key(t=HURT_ROUND, pose=HURT)
    c.key(t=0, fl=DOWN["fl"], fr=DOWN["fr"])
    c.key(t=46, fl=DOWN["fl"], fr=DOWN["fr"])
    c.step("r", 47, 66, HURT["fr"][:3], lift=0.05)
    c.step("l", 69, 82, HURT["fl"][:3], lift=0.03)
    c.key(t=HURT_ROUND, fl=HURT["fl"], fr=HURT["fr"])
    return c


# --- Under his own banner ------------------------------------------------------------------------------------------------------------------------------------

# He has sat down against the pole: the back leans on it, both knees are up, the forearms lie on them, and the spear lies across. He holds his head up.
POLE = dict(BODY, pel=(-0.17, 0.0, -0.735), pelr=(4, -10, 0), ch=(-2, 12, -3), hd=(0, -4, 0), fl=(0.33, 0.17, 18, 0, 0), fr=(0.29, -0.19, -22, 0, 0), rh=S(0.37, -0.17, -0.19), wd=(50, -14), lh=S(0.38, 0.17, -0.18), ld=(-50, -14), ro=0.5, lo=0.6, er=28, el=28)


@free
def higaki_pole():
    """A big man who has sat down. The breath goes deep and does not come all the way."""
    return says("higaki_pole", "hub", POLE, 176, [
        (0.00, {}, {}), (0.14, dict(ch=(0, -4, 0), hd=(1, 1, 0)), {}), (0.30, dict(ch=(0, 1, 0), hd=(3, 3, 1)), {}), (0.44, dict(ch=(0, -3, 0), hd=(2, 0, 0)), {}), (0.60, dict(ch=(0, 2, 0), hd=(-3, 7, -1)), {}), (0.70, dict(ch=(0, -4, 0), hd=(-2, 2, 0)), {}), (0.86, dict(ch=(0, 0, 0), hd=(0, 2, 0)), {})])


@free
def higaki_pole_talk():
    """He cannot sit still while he talks, not even now. The left hand throws it away, and falls back on the knee."""
    out = dict(lh=S(0.39, 0.20, -0.12), ld=(-46, 14), el=26, lo=0.9)
    return says("higaki_pole_talk", "hub", dict(POLE, lh=S(0.38, 0.14, -0.20), ld=(-60, -10), el=26), 168, [
        (0.00, {}, {}), (0.14, dict(ch=(2, -5, 0), hd=(0, -7, 2)), out), (0.28, dict(ch=(3, -1, 0), hd=(-3, 2, 0)), dict(out, lh=S(0.41, 0.17, -0.12), ld=(-50, 12))), (0.42, dict(ch=(0, 2, 0), hd=(0, 5, -1)), {}), (0.56, dict(ch=(0, -5, 0), hd=(2, -8, 2)), {}),
        (0.70, dict(ch=(2, 0, 0), hd=(2, 0, 0)), dict(lh=S(0.38, 0.18, -0.13), ld=(-46, 14), lo=0.9)), (0.86, dict(ch=(0, 1, 0), hd=(0, 4, 0)), {})])


POLE_OUT, POLE_ROUND = 48, 188


@free
def higaki_pole_gives():
    """The whisk comes out of his belt, he turns it once so that the handle is ahead, and holds it out over his knees. And there it stays until somebody takes it."""
    c = Clip("higaki_pole_gives", "hub", frames=POLE_ROUND, fps=30, loop_from=POLE_OUT, loop_to=POLE_ROUND, mirror=False, off=WHISK, shows=[Shown(WHISK, None, "pelvis", 0, 13, worn=((0.42, -0.30, 0.86), (0.0, 0.0, -1.0), (0.155, 0.10, 0.985))), Shown(WHISK, "off", "hand_l", 14, None, read=30)])
    c.key(t=0, pose=dict(POLE, lg=0.0))
    looks = shifted(POLE, ch=(-6, 8, 0), hd=(4, 26, 0))
    c.key(t=10, **{k: v for k, v in dict(looks, **at_belt(looks), lo=0.2, el=18).items() if k not in ("fl", "fr")})
    c.key(t=14, **{k: v for k, v in dict(looks, **at_belt(looks), lo=0.0, el=18).items() if k not in ("fl", "fr")})
    c.key(t=28, pose=dict(shifted(POLE, ch=(-3, 6, 0), hd=(3, 16, 0)), lh=S(0.34, 0.10, -0.10), ld=(-60, 50), lo=0.0, el=20))
    for t, sway in ((POLE_OUT, 0.0), (POLE_OUT + 34, 1.0), (POLE_OUT + 70, 0.0), (POLE_OUT + 104, 1.0), (POLE_ROUND, 0.0)):
        c.key(t=t, pose=dict(shifted(POLE, ch=(4, 8 - 3 * sway, 0), hd=(-3, -8 + 2 * sway, 0)), lh=S(0.55, 0.06, -0.10 - 0.008 * sway), ld=(-78, 26), lo=0.0, el=10))
    return c


@free
def higaki_pole_gone():
    """The head has sunk to his breast. Nothing goes up and down any more."""
    pose = dict(POLE, pelr=(4, -2, 0), ch=(3, 42, -4), hd=(6, 38, -6), rh=S(0.26, -0.24, -0.32), wd=(30, -30), er=14, lh=S(0.31, 0.17, -0.27), ld=(-46, -30), el=20)
    return says("higaki_pole_gone", "hub", pose, 60, [(0.0, {}, {}), (0.5, {}, {})])


# --- Against a stake at the ferry ---------------------------------------------------------------------------------------------------------------------------

# He sits with his back to the wood, the legs before him, and has something small in his fist, before his chest. There is not much breath left.
PLUG = Weapon("SM_Plug_A", 0.012, 0.030, -0.030, round=True)
STAKE = dict(POLE, pelr=(5, -12, 0), ch=(4, 14, 5), hd=(4, 8, 6), rh=S(0.215, -0.030, -0.175), wd=(64, 30), er=26, ro=0.0, lh=S(0.30, 0.17, -0.33), ld=(-40, -20), el=22, lo=0.7)
IN_HAND = dict(main=PLUG, shows=[Shown(PLUG, "main", "hand_r")])


@free
def stake_last():
    """The breath comes short. He holds it before him, whatever it is, and now and then the head wants to sink."""
    return says("stake_last", "hub", STAKE, 200, [
        (0.00, {}, {}), (0.12, dict(ch=(0, -2.6, 0), hd=(1, 1, 0)), {}), (0.24, dict(ch=(0, 1.0, 0), hd=(2, 5, 1)), {}), (0.38, dict(ch=(0, -2.2, 0), hd=(3, 9, 2)), {}), (0.50, dict(ch=(0, 1.4, 0), hd=(3, 12, 2)), {}), (0.62, dict(ch=(0, -2.6, 0), hd=(0, 2, 0)), {}),
        (0.76, dict(ch=(0, 1.0, 0), hd=(-3, 0, -1)), {}), (0.88, dict(ch=(0, -1.6, 0), hd=(-1, 1, 0)), {})], **IN_HAND)


@free
def stake_last_talk():
    """He lifts what he has in his hand towards the other one, looks at it himself, and lets it sink back to his chest. The words cost him more than that."""
    shows = dict(rh=S(0.31, -0.050, -0.090), wd=(58, 40), er=20)
    return says("stake_last_talk", "hub", STAKE, 200, [
        (0.00, {}, {}), (0.12, dict(ch=(0, -3, 0), hd=(0, -7, 1)), {}), (0.26, dict(ch=(0, 0, 0), hd=(-2, -4, -1)), {}), (0.40, dict(ch=(1, -2, 0), hd=(0, 4, 0)), shows), (0.54, dict(ch=(1, 0, 0), hd=(-1, 7, 0)), dict(shows, rh=S(0.30, -0.045, -0.100))),
        (0.70, dict(ch=(0, -2, 0), hd=(0, -5, 1)), {}), (0.86, dict(ch=(0, 1, 0), hd=(1, 0, 0)), {})], **IN_HAND)


@free
def stake_gone():
    """The hand has slid into his lap, and has not opened."""
    pose = dict(STAKE, ch=(5, 32, 7), hd=(6, 36, 9), rh=S(0.26, -0.10, -0.36), wd=(50, -10), er=16)
    return says("stake_gone", "hub", pose, 60, [(0.0, {}, {}), (0.5, {}, {})], **IN_HAND)


# --- A bowl that is not his ---------------------------------------------------------------------------------------------------------------------------------------

# On the open palm, as the man with the pots holds his pot, and the other hand round its side. It is empty, and he holds it as if it were full.
BOWL = Weapon("SM_RoomRiverBowl_A", 0.030, 0.058, 0.0, tilt=0, level=True, turn=90.0, out=0.012)
BOWL_HELD = dict(STAND, rh=S(0.265, -0.075, -0.235), wd=(-64, 0), edge=(0, 0, -1), ro=0.6, er=16, lh=S(0.285, 0.070, -0.205), ld=(-62, 22), lo=0.75, el=16)
WITH_BOWL = dict(main=BOWL, shows=[Shown(BOWL, "main", "hand_r")])


@free
def bowl_held():
    """He stands there with it before his belly and looks into it now and then."""
    return says("bowl_held", "hub", BOWL_HELD, 180, [
        (0.00, {}, {}), (0.20, dict(ch=(0, -1.4, 0), hd=(2, 1, 0)), {}), (0.40, dict(pel=(0, 0.008, 0), ch=(0, 0.6, 0), hd=(0, 12, 0)), {}), (0.60, dict(pel=(0, 0.010, 0), ch=(0, -1.2, 0), hd=(-1, 13, 0)), {}), (0.80, dict(ch=(0, 0.4, 0), hd=(-3, 0, 1)), {})], **WITH_BOWL)


@free
def bowl_held_talk():
    """With the bowl he shows what he means: he holds it out a little, and takes it back to him."""
    out = dict(rh=S(0.355, -0.080, -0.205), lh=S(0.350, 0.075, -0.180), ld=(-52, 22))
    return says("bowl_held_talk", "hub", BOWL_HELD, 170, [
        (0.00, {}, {}), (0.14, dict(ch=(0, 2, 0), hd=(1, 5, 1)), {}), (0.30, dict(ch=(0, 4, 0), hd=(0, -3, 0)), out), (0.48, dict(ch=(0, 3, 0), hd=(-2, -1, 1)), dict(out, rh=S(0.345, -0.080, -0.212), lh=S(0.342, 0.075, -0.186))),
        (0.64, dict(ch=(0, -1, 0), hd=(0, 4, 0)), {}), (0.82, dict(ch=(0, 1, 0), hd=(3, -2, 0)), {})], **WITH_BOWL)


# The list of the ferry lies open on her right hand, the other one keeps it from the wind. Its upper side leans towards her.
LIST = Weapon("SM_LedgerOpen_A", 0.014, 0.189, -0.189, slide=0.055, tilt=0, level=True, turn=90.0, out=0.004)
LIST_HELD = dict(STAND, ch=(-3, 5, 0), hd=(2, 15, 0), rh=S(0.285, -0.100, -0.255), wd=(-86, 0), edge=(0.34, 0.0, -0.94), ro=0.7, er=16, lh=S(0.315, 0.165, -0.215), ld=(-58, 20), lo=0.8, el=16)
WITH_LIST = dict(main=LIST, shows=[Shown(LIST, "main", "hand_r")])


@free
def ledger_held():
    """She goes down the column with her eyes, and when she has come to the foot of it, up again at the next one."""
    return says("ledger_held", "hub", LIST_HELD, 200, [
        (0.00, {}, {}), (0.18, dict(ch=(0, -1.2, 0), hd=(1, 3, 0)), {}), (0.36, dict(pel=(0, 0.006, 0), ch=(0, 0.6, 0), hd=(1, 7, 0)), {}), (0.54, dict(pel=(0, 0.008, 0), ch=(0, -1.2, 0), hd=(0, 9, 0)), {}), (0.62, dict(hd=(-3, 0, 0)), {}), (0.82, dict(ch=(0, -0.8, 0), hd=(-3, 5, 0)), {})], **WITH_LIST)


@free
def ledger_held_talk():
    """She reads the name, and then she looks who answers."""
    return says("ledger_held_talk", "hub", LIST_HELD, 180, [
        (0.00, {}, {}), (0.12, dict(ch=(0, -2, 0), hd=(1, -4, 0)), {}), (0.26, dict(ch=(0, -3, 0), hd=(2, -14, 1)), {}), (0.46, dict(ch=(0, -1, 0), hd=(1, -12, 0)), {}), (0.60, dict(ch=(0, 0, 0), hd=(0, -2, 0)), {}), (0.72, dict(ch=(0, 0, 0), hd=(-2, 3, 0)), {}),
        (0.86, dict(ch=(0, -2, 0), hd=(-1, -7, -1)), {})], **WITH_LIST)


# --- Sakichi with his hands full ----------------------------------------------------------------------------------------------------------------------------

def beside(name, frames, **more):
    """He kneels as in talk_kneel, and his sword lies where he has laid it there."""
    c = Clip(name, "katana", frames=frames, fps=30, thing=TAKEN, **more)
    thread(c, [(0, SWORD_LIES), (frames, SWORD_LIES)], 0, frames)
    c.key(t=0, rg=0.0, ow=1.0, lg=0.0, rat=0.0)
    return c


TOOK, TAKES_ROUND = 84, 224


@free
def talk_takes():
    """Kneeling, he reaches for what the other one holds out to him, looks at it, and lets it sink on his knee. There it stays."""
    c = beside("talk_takes", TAKES_ROUND, loop_from=TOOK, loop_to=TAKES_ROUND, main=WHISK, shows=[Shown(TAKEN, "thing", GROUND), Shown(SHEATH, "thing", GROUND), Shown(WHISK, "main", "hand_r", 20, None, read=60)])
    c.key(t=0, pose=BESIDE)
    c.key(t=14, pose=dict(shifted(BESIDE, pel=(0.02, 0, 0.01), pelr=(0, 8, 0), ch=(8, 6, 0), hd=(-4, -14, 0)), rh=S(0.54, -0.10, -0.12), wd=(20, 20), ro=0.8))
    c.key(t=21, pose=dict(shifted(BESIDE, pel=(0.02, 0, 0.01), pelr=(0, 8, 0), ch=(8, 7, 0), hd=(-4, -12, 0)), rh=S(0.55, -0.09, -0.12), wd=(40, 30), ro=0.0))
    c.key(t=42, pose=dict(shifted(BESIDE, ch=(4, -2, 0), hd=(-2, 4, 0)), rh=S(0.36, -0.08, -0.16), wd=(56, 52), ro=0.0))
    c.key(t=60, pose=dict(shifted(BESIDE, ch=(4, 0, 0), hd=(-2, 8, 0)), rh=S(0.35, -0.08, -0.18), wd=(60, 48), ro=0.0))
    for i in range(7):
        a = 2 * math.pi * i / 6
        c.key(t=TOOK + (TAKES_ROUND - TOOK) * i / 6, pose=dict(shifted(BESIDE, ch=(1.2 * math.sin(a), -3 + 1.4 * math.sin(2 * a), 0), hd=(3 * math.sin(a), -14 + 3 * math.sin(a), 0)), rh=S(0.31, -0.12, -0.315), wd=(48, 34), ro=0.0))
    return c


@free
def talk_whisk():
    """On his feet with a general's whisk in his hand, as somebody holds a tool that he has not learned to use."""
    c = Clip("talk_whisk", "katana", frames=190, fps=30, loop=True, main=WHISK, shows=[Shown(KATANA, None, "pelvis", worn=WORN), Shown(WHISK, "main", "hand_r")])
    for i in range(10):
        a = 2 * math.pi * i / 10
        looks = math.exp(-((i / 10 - 0.5) / 0.12) ** 2)
        c.key(u=i / 10, pose=on_sheath(dict(shifted(STANDS, pel=(0.002 * math.cos(a), 0.008 * math.sin(a), 0.002 * math.sin(2 * a)), pelr=(0, 0, 0.7 * math.sin(a)), ch=(1.0 * math.sin(a), 1.1 * math.sin(2 * a - 0.6) + 2 * looks, -0.6 * math.sin(a)),
                                                   hd=(2.0 * math.sin(a + 0.5) - 6 * looks, 2.0 * math.sin(a + 2.0) + 14 * looks, 1.4 * math.sin(a + 1.0))), rh=S(0.25, -0.20, -0.335 + 0.006 * math.sin(a)), wd=(40, 40), ro=0.0, er=12)))
    return c


@free
def talk_presses():
    """Bent over the cloth, both hands flat on its corner. He keeps still, for she goes by his fingers with the needle."""
    pose = dict(BESIDE, pel=(-0.12, 0.0, -0.622), pelr=(0, 27, 0), ch=(0, 50, 0), hd=(0, 6, 0), rh=S(0.33, -0.100, -0.432), wd=(74, -6), kd=(0.80, 0.25, -0.55), lh=S(0.34, 0.120, -0.430), ld=(-72, -4), kf=(0.85, -0.20, -0.45), ro=0.9, lo=0.9, er=18, el=18)
    c = beside("talk_presses", 180, loop=True, main=None, shows=[Shown(TAKEN, "thing", GROUND), Shown(SHEATH, "thing", GROUND)])
    for i in range(9):
        a = 2 * math.pi * i / 9
        c.key(u=i / 9, pose=rests(pose, shifted(pose, ch=(0.5 * math.sin(a), 0.9 * math.sin(2 * a), 0), hd=(4 * math.sin(a + 0.6), 5 * math.sin(a + 2.2), 1.5 * math.sin(a)))))
    return c


# --- Sakichi, who has heard that already ---------------------------------------------------------------------------------------------------------------------

@free
def talk_attend():
    """The other way to listen: the right hand has taken hold of the left wrist, the weight is on one leg, the head a little down and to the side, as somebody stands who is told something long."""
    pose = dict(STANDS, pel=(0.0, -0.022, -0.040), pelr=(4, 1, 2.5), ch=(5, 5, -2), hd=(-3, 7, 3), rh=S(0.262, 0.045, -0.335), wd=(88, 8), er=16, ro=0.2)
    c = Clip("talk_attend", "katana", frames=190, fps=30, loop=True, main=None, shows=[Shown(KATANA, None, "pelvis", worn=WORN)])
    for i in range(10):
        a = 2 * math.pi * i / 10
        now = shifted(pose, pel=(0.002 * math.cos(a), 0.006 * math.sin(a), 0.002 * math.sin(2 * a)), pelr=(0, 0, 0.6 * math.sin(a)), ch=(0.8 * math.sin(a), 1.3 * math.sin(2 * a - 0.6), -0.5 * math.sin(a)),
                      hd=(3.5 * math.sin(a + 0.9), 3.0 * math.sin(a + 2.4), 1.6 * math.sin(a + 1.0)))
        c.key(u=i / 10, pose=on_sheath(rests(pose, now)))
    return c
