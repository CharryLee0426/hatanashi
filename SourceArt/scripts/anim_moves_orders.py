"""Three orders with the whisk that Higaki has given him. The left hand takes it out of the belt behind his back, says what he wants, and on tick 20 the paper falls
and the men go. The right one never leaves the sword, and the legs belong to the walk: the game plays only what is above the hips (UHataFighterVisual::Order).

What tells them apart is where the whisk stands before it falls, and that has to be seen from behind and from the other end of the hall:
  volley   straight up over his head, as high as he can reach; it falls level ahead, a long arm and a long line at whoever is meant
  charge   out to his left behind the open shoulder, the sword already pointing ahead; it is thrown forward and down, and he goes after it as far as the hips let him
  guard    lying across over his head like a beam, the arm bent; it is pulled down before the chest, and he makes himself small behind it
What comes after the move is one clip for all three, order_away: back into the belt, and the hand back to the sword. Any blow cuts it short."""
from mathutils import Vector

from anim_bake import Shown
from anim_keys import Clip, sphere as S
from anim_moves import free, move
from anim_moves_higaki import WHISK
from anim_moves_talk import HIPS, shoulders
from anim_pose import angles_of, shifted
from anim_rig import rotation
from anim_style_katana import KATANA_READY as READY

# Where it hangs on the standing man, as Shown.worn: through the belt behind the left of his loins, the paper up: a hand that reaches
# there has its thumb up. The sickle is under it, and the rolled banner crosses his back on the other side.
BELT = ((-0.14, 0.24, 0.96), (-1.0, 0.0, 0.0), (-0.205, 0.075, 1.000))
TAKES = 5                                       # the frame in which it is in his hand
FALLS = 20                                      # of the move
GONE, HOME = 11, 20                             # of order_away: it is in the belt, and the hand on the sword


def at_belt(pose):
    """The left hand on the whisk while it is still behind him."""
    turn = rotation(*pose["pelr"])
    u, _, place = (Vector(v) for v in BELT)
    az, el, far = S(*(HIPS + Vector(pose["pel"]) + turn @ (place - HIPS) - shoulders(pose)))
    return dict(lh=(az % 360.0, el, far), ld=angles_of(turn @ u, (120.0, 70.0)))                # round his left side and not through him


FEET = dict(fl=READY["fl"], fr=READY["fr"], pel=READY["pel"], pelr=READY["pelr"])       # what is below the loins is not seen of these clips
FETCH = dict(READY, **dict(FEET, ch=(30, 6, -5), hd=(2, 4, 0), lg=0.0, el=-60, rh=S(0.34, -0.16, -0.24), wd=(6, 36)))
OUT = dict(shows=[Shown(WHISK, None, "pelvis", 0, TAKES, worn=BELT), Shown(WHISK, "off", "hand_l", TAKES + 1, None, read=16)], off=WHISK, even=True, mirror=False)


def takes(c):
    c.key(t=0, pose=READY)
    c.key(t=1, lg=0.0)
    c.key(t=3, lh=S(0.06, 0.36, -0.26), ld=(100, 40), el=-14, lo=0.7)
    for t in (TAKES, TAKES + 1):
        c.key(t=t, pose=dict(FETCH, **at_belt(FETCH), lo=0.0))
    c.key(t=8.5, lh=S(-0.10, 0.45, -0.20), ld=(112, 48), el=20)


def says(c, up, down, over=None, holds=(13.5, 15.5)):
    """`up` is the sign and stands still for as long as it can, `over` a place on the way down, `down` what stays when it has fallen."""
    for t in holds:
        c.key(t=t, pose=dict(READY, **dict(FEET, lg=0.0, **up)))
    if over:
        c.key(t=17.9, **over)
    c.key(t=FALLS, pose=dict(READY, **dict(FEET, lg=0.0, **down)))
    c.key(t=c.frames, pose=dict(READY, **dict(FEET, lg=0.0, **down)))


@move("order_volley", "katana", of="player_order_volley", **OUT)
def order_volley(c, L):
    takes(c)
    c.key(t=TAKES, el=-68)
    c.key(t=TAKES + 1, el=-68)
    c.key(t=11, lh=S(0.06, 0.42, 0.16), ld=(90, 62), el=0)
    says(c, up=dict(ch=(10, -8, -3), hd=(-4, -4, 0), rh=S(0.30, -0.24, -0.34), wd=(4, 8), lh=S(0.10, 0.20, 0.54), ld=(70, 88), el=4),
         over=dict(lh=S(0.38, 0.18, 0.38), ld=(30, 64)),
         down=dict(ch=(-12, 14, 2), hd=(6, 0, 0), rh=S(0.20, -0.30, -0.36), wd=(4, -4), lh=S(0.55, 0.13, 0.04), ld=(-2, 4), el=6))


@move("order_charge", "katana", of="player_order_charge", **OUT)
def order_charge(c, L):
    takes(c)
    c.key(t=8.5, el=-20)
    c.key(t=10.5, lh=S(-0.17, 0.51, 0.0), ld=(118, 14), el=20)
    says(c, up=dict(ch=(44, -2, -5), hd=(-20, 2, 0), rh=S(0.46, -0.10, -0.05), wd=(2, 4), lh=S(-0.20, 0.50, 0.16), ld=(118, 34), el=-8), holds=(12.5, 14.5),
         over=dict(lh=S(0.34, 0.42, 0.10), ld=(40, 20)),
         down=dict(ch=(-24, 34, 5), hd=(6, -14, 0), rh=S(0.44, -0.26, -0.16), wd=(4, 6), lh=S(0.50, 0.10, -0.20), ld=(-6, -30), el=10))


@move("order_guard", "katana", of="player_order_shield", **OUT)
def order_guard(c, L):
    takes(c)
    c.key(t=11, lh=S(0.08, 0.42, 0.14), ld=(80, 74), el=2)
    says(c, up=dict(ch=(4, -4, 0), hd=(-2, -4, 0), rh=S(0.26, -0.22, -0.22), wd=(20, 56), lh=S(0.16, 0.24, 0.42), ld=(85, 172), el=22),
         over=dict(lh=S(0.26, 0.26, 0.24), ld=(85, 176)),
         down=dict(ch=(2, 24, 0), hd=(0, -8, 0), rh=S(0.24, -0.22, -0.16), wd=(26, 62), lh=S(0.32, 0.20, -0.06), ld=(85, 178), el=34))


@free
def order_away():
    """From wherever the order has left the hand: the game blends into it."""
    c = Clip("order_away", "katana", frames=HOME, off=WHISK, mirror=False, even=True, shows=[Shown(WHISK, "off", "hand_l", 0, GONE - 1, read=5), Shown(WHISK, None, "pelvis", GONE, None, worn=BELT)])
    low = dict(READY, **dict(FEET, ch=(2, 10, 0), lg=0.0, rh=S(0.32, -0.20, -0.28), wd=(4, 24), lh=S(0.34, 0.24, -0.14), ld=(10, 20), el=0))
    c.key(t=0, pose=low)
    c.key(t=4, lh=S(0.10, 0.46, -0.16), ld=(90, 30), el=-10, ch=(12, 7, -2))
    c.key(t=7, lh=S(-0.12, 0.42, -0.24), ld=(114, 50), el=-16, ch=(24, 6, -4))
    c.key(t=GONE - 1, pose=dict(FETCH, **at_belt(FETCH)))
    c.key(t=GONE, pose=dict(FETCH, **at_belt(FETCH)))
    c.key(t=HOME - 5, lh=S(0.16, 0.34, -0.30), ld=(60, 20), el=-6, lo=0.7, lg=0.0)
    c.key(t=HOME, pose=dict(READY, lo=0.0))
    return c
