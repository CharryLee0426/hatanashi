"""Sakichi writes. He has learned it late: he holds the brush in his whole fist, upright, like the handle of a sickle, and his nose is nearly on the
paper. The sword lies beside him on the right, where everybody can see that he will not draw it.
"""
from anim_bake import GROUND, Shown
from anim_hub import KNEEL
from anim_keys import Clip, sphere as S
from anim_moves import free, upper
from anim_pose import shifted
from anim_rig import Weapon
from anim_style_katana import KATANA, KATANA_IDLE as IDLE

BRUSH = Weapon("SM_Brush_A", 0.0050, 0.110, -0.130, round=True)
LAYS, TAKES, ROUND, ROUND_END, PUTS, HAS = 48, 62, 78, 228, 240, 256
DOWN = (0.6, 0.0, -0.8)
SITS = dict(KNEEL, edge=DOWN, lg=0.0, at=-0.135, ow=0.0, rat=0.0, ob=(0.4, -0.1, 0.4), oe=(1.0, 0.0, 0.0))
# The paper lies on something as high as a low table, or as somebody's knees.
WRITES = dict(SITS, pel=(-0.08, 0.0, -0.622), pelr=(0, 10, 0), ch=(-3, 27, 2), hd=(-2, 40, 3), rh=S(0.37, -0.05, -0.29), wd=(20, 78), edge=(0.95, 0.25, 0.0), er=16, ro=0.0,
              lh=S(0.34, 0.20, -0.37), ld=(-66, 2), lo=1.3, el=8)


def held(pose):
    """The tip of the brush is where the pommel of a sword would be."""
    az, el = pose["wd"]
    return dict(pose, od=(az + 180, -el))


# One round: the strokes of a sign he knows, and one dip into the ink. Where his fist is, from the middle of the paper: ahead, left, up.
STROKES = ((0.00, 0.045, 0.050, 0.030), (0.04, 0.040, 0.055, 0.0), (0.17, 0.036, -0.050, 0.0), (0.20, 0.050, -0.045, 0.022), (0.24, 0.075, 0.002, 0.024), (0.27, 0.070, 0.002, 0.0), (0.39, -0.005, 0.000, 0.0),
           (0.42, 0.000, 0.010, 0.022), (0.46, -0.008, 0.045, 0.0), (0.56, -0.012, -0.038, 0.0), (0.59, 0.010, -0.040, 0.030), (0.66, 0.060, -0.190, 0.035), (0.70, 0.060, -0.195, 0.004), (0.75, 0.050, -0.190, 0.006),
           (0.79, 0.050, -0.170, 0.040), (0.90, 0.045, 0.030, 0.045), (1.00, 0.045, 0.050, 0.030))


@free
def write_kneel():
    """Down on one knee and then on both, the sword to the right, the brush out of the sash. It goes round for as long as his page is open; then he puts
    the brush back and gets up with the sword in his hand."""
    c = Clip("write_kneel", "katana", frames=306, fps=30, loop_from=ROUND, loop_to=ROUND_END, thing=BRUSH,
             shows=[Shown(KATANA, "main", "hand_r", 0, LAYS, read=0), Shown(KATANA, "main", GROUND, LAYS + 1, HAS - 1, read=LAYS), Shown(KATANA, "main", "hand_r", HAS, None, read=0),
                    Shown(BRUSH, "thing", "hand_r", TAKES, PUTS, read=ROUND)])
    knee = dict(IDLE, pel=(-0.10, 0.0, -0.455), pelr=(-4, 12, 0), ch=(-5, 20, 0), hd=(0, 22, 0), rh=S(0.20, -0.32, -0.40), wd=(-10, -6), edge=(0.0, 0.0, -1.0), lh=S(0.24, 0.20, -0.36), ld=(-30, 0))
    lays = dict(SITS, pel=(-0.07, 0.0, -0.605), pelr=(-4, 34, 0), ch=(-14, 66, 0), hd=(-12, 54, 0), rh=S(0.22, -0.33, -0.43), wd=(-4, -2), edge=(0.0, 1.0, -0.1), er=0)
    sash = dict(SITS, pel=(-0.09, 0.0, -0.625), ch=(8, 12, 0), hd=(6, 26, 0), rh=S(0.17, 0.06, -0.35), wd=(70, 40), edge=(0.6, 0.6, 0.0), er=20)
    c.key(t=0, **upper(dict(IDLE, ow=0.0, rat=0.0, ob=SITS["ob"], oe=SITS["oe"])))
    c.key(t=10, **upper(shifted(IDLE, pel=(-0.04, 0.0, -0.07), ch=(0, 7, 0), hd=(0, 14, 0))))
    c.key(t=22, **upper(shifted(knee, pel=(0.0, 0.0, 0.03))))
    c.key(t=26, **upper(knee))
    c.key(t=38, **upper(dict(SITS, pel=(-0.09, 0.0, -0.560), rh=S(0.24, -0.34, -0.30), wd=(-8, -10), edge=(0.0, 0.3, -0.9))))
    c.key(t=LAYS - 2, ro=0.0, **{k: v for k, v in lays.items() if k not in ("fl", "fr", "ro")})
    c.key(t=LAYS + 1, ro=0.5, **{k: v for k, v in lays.items() if k not in ("fl", "fr", "ro")})
    c.key(t=TAKES - 3, **dict(upper(held(sash)), ro=0.8))
    c.key(t=TAKES + 1, **dict(upper(held(sash)), ro=0.0))
    c.key(t=TAKES + 8, **upper(held(dict(WRITES, rh=S(0.34, -0.06, -0.20), hd=(0, 34, 0)))))

    def writes(t, ahead, left, up):
        f, l, u = 0.37 + ahead - 0.03, -0.05 + left, -0.29 + up
        c.key(t=t, **upper(held(dict(shifted(WRITES, ch=(12 * left, 4 * ahead, -8 * left), hd=(38 * left, -30 * ahead, -10 * left), pel=(0.0, 0.03 * left, 0.0)), rh=S(f, l, u), wd=(20 + 60 * left, 78 - 90 * (up if up > 0.01 else 0.0))))))
    for u, ahead, left, up in STROKES:
        writes(ROUND + (ROUND_END - ROUND) * u, ahead, left, up)
    c.key(t=PUTS - 2, **dict(upper(held(sash)), ro=0.0))
    c.key(t=PUTS + 2, **dict(upper(held(sash)), ro=0.7))
    c.key(t=HAS - 2, ro=0.6, **{k: v for k, v in lays.items() if k not in ("fl", "fr", "ro")})
    c.key(t=HAS + 1, ro=0.0, **{k: v for k, v in lays.items() if k not in ("fl", "fr", "ro")})
    c.key(t=266, **upper(dict(SITS, pel=(-0.08, 0.0, -0.530), rh=S(0.24, -0.34, -0.30), wd=(-8, -10), edge=(0.0, 0.3, -0.9), ro=0.0)))
    c.key(t=276, **upper(knee))
    c.key(t=288, **upper(shifted(IDLE, pel=(-0.05, 0.0, -0.10), ch=(0, 9, 0), hd=(0, 4, 0))))
    c.key(t=306, **upper(IDLE))
    # The right knee goes down first, and he gets up over the left one.
    left, right = IDLE["fl"], IDLE["fr"]
    c.key(t=0, fl=left, fr=right)
    c.step("r", 2, 13, (-0.40, -0.12, -8), lift=0.05)
    c.key(t=15, fr=(-0.40, -0.12, -8, 24, 0.0), fl=left)
    c.key(t=24, fr=(-0.40, -0.12, -8, 58, 0.0), fl=left)
    c.key(t=27, fl=left[:3] + (36, 0.0))
    c.key(t=32, fl=(-0.26, 0.12, 6, 58, 0.03))
    c.key(t=36, fl=(-0.38, 0.12, 4, 70, 0.02), fr=(-0.38, -0.12, -6, 70, 0.02))
    for t in (42, 258):
        c.key(t=t, fl=KNEEL["fl"], fr=KNEEL["fr"])
    c.key(t=264, fl=(-0.38, 0.12, 4, 70, 0.02), fr=(-0.38, -0.12, -6, 70, 0.02))
    c.key(t=269, fl=(-0.16, 0.12, 6, 40, 0.05), fr=(-0.40, -0.12, -8, 58, 0.0))
    c.key(t=275, fl=left, fr=(-0.40, -0.12, -8, 58, 0.0))
    c.key(t=284, fl=left, fr=(-0.40, -0.12, -8, 30, 0.0))
    c.step("r", 285, 298, right[:3], lift=0.05)
    c.key(t=306, fl=left, fr=right)
    return c
