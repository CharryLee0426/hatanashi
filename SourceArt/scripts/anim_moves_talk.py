"""Nobody talks to people with a drawn sword in his hand. Sakichi wipes the blade in the crook of his sleeve and puts it into the sheath, listens with
one hand on it, speaks with the other, and kneels down beside somebody who cannot stand, the sword on the ground at his right, where it takes longest
to draw. When it begins again he draws, faster than he put it away.

The sheath hangs on his hips by the row "wear" of anim_build.py and the sword lies in it with the same transform, so a sword on its way in or out
follows the hips frame by frame: thread() writes where it is, in the space of the actor.
"""
import math

from mathutils import Quaternion, Vector

from anim_bake import GROUND, Shown
from anim_hub import KNEEL
from anim_keys import Clip, Curve, sphere
from anim_moves import free, upper
from anim_moves_write import BRUSH, STROKES, WRITES, held
from anim_pose import ALONG, BACKBONE, HIPS, MOUTH, SHOULDERS, UP, WORN, angles_of, belted, on_sheath, shifted, shoulders
from anim_rig import Weapon, direction, rotation
from anim_style_katana import KATANA, KATANA_IDLE as IDLE, KATANA_READY as READY

LEFT, BACK = Vector((0, 1, 0)), Vector((-1, 0, 0))
# The sword as something that leads the hand. The left one lies on the handle as it does in the stance, 28 degrees round from the edge.
SWORD = Weapon("SM_Katana_A", KATANA.radius, KATANA.tip, KATANA.butt, tilt=KATANA.tilt, left=-28.0)
# The whole sword in its sheath, taken from above just behind the guard: the knuckles a quarter round from the edge.
TAKEN, SHEATH = Weapon("SM_Katana_A", 0.0210, KATANA.tip, KATANA.butt, turn=90.0), Weapon("SM_KatanaSaya_A", 0.0210, KATANA.tip, KATANA.butt)
REACH = 0.585                                       # metres from the shoulder to the middle of the fist, the arm nearly straight
BANNER = Weapon("SM_BannerRolled_A", 0.0160, 0.850, -0.450, fore=0.034, round=True)
GRASP = 0.075                                       # metres from the guard along the sheath
HOLD = (Vector((0.141, -0.293, 0.800)), Vector((0.771, -0.164, -0.616)), Vector((-0.459, 0.528, -0.715)))        # the sword in the lowered hand, as the stance holds it


def led(pose, out, roll=0.0, back=0.0, off=0.0):
    """The same for a blade whose point is in the mouth of the sheath, or on its way out: no arm is as long as the sword, so the hand leads the handle
    towards the right shoulder as far as it must, `off` degrees at most, and the deeper the blade is, the less it may lean in the sheath."""
    mouth, along, _ = belted(pose, 0.0, 0.0, back)
    right = shoulders(pose) + rotation(*pose["ch"]) @ Vector((0.03, -0.17, 0.02)) - mouth
    hand, wish = out + 0.10, -along
    short = (hand * hand + right.length_squared - REACH * REACH) / (2 * hand * right.length)
    apart = math.degrees(wish.angle(right))
    lean = min(max(apart - math.degrees(math.acos(max(-1.0, min(1.0, short)))), 0.0), off)
    inside = max(KATANA.tip - out, 0.0)
    lean = min(lean, math.degrees(math.asin(min(0.030 / max(inside, 0.03), 1.0))))
    way = -(Quaternion(wish.cross(right).normalized(), math.radians(lean)) @ wish)
    edge = Quaternion(way, math.radians(roll)) @ (rotation(*pose["pelr"]) @ UP)
    return mouth - way * out, way, edge


def thread(c, way, first, last):
    """Where the sword is from frame to frame. `way`: [(frame, what says it)], either (pivot, direction, edge), or (metres out of the sheath, roll), which
    moves with the hips. Between two of the second kind it slides; everything else goes on a smooth line. `c.leads` = {frame: place} has the last word."""
    leads = getattr(c, "leads", {})

    def spot(t, what):
        return belted(c.at(t), *what) if len(what) == 2 else what
    curves = [Curve([(t, spot(t, what)[k][i]) for t, what in way]) for k in range(3) for i in range(3)]
    slides = [(a, b) for a, b in zip(way, way[1:]) if len(a[1]) == 2 and len(b[1]) == 2]
    outs = [Curve([(t, what[i]) for t, what in way if len(what) == 2]) for i in range(2)] if slides else None
    before, rows = (0.0, 0.0), []
    for t in range(first, last + 1):
        if t in leads:
            place, along, edge = leads[t]
        elif any(a[0] <= t <= b[0] for a, b in slides):
            place, along, edge = belted(c.at(t), outs[0](t), outs[1](t))
        else:
            place, along, edge = (Vector([curves[k * 3 + i](t) for i in range(3)]) for k in range(3))
        before = angles_of(along.normalized(), before if rows else angles_of(along.normalized()))
        rows.append((t, tuple(place), before, tuple(edge.normalized())))
    for t, place, way_, edge in rows:
        c.key(t=t, ob=place, od=way_, oe=edge)


STANDS = on_sheath(dict(IDLE, pel=(0.0, -0.012, -0.036), pelr=(-3, 1, 1.5), ch=(-2, 4, -1), hd=(1, 4, 0), rh=sphere(0.07, -0.265, -0.485), wd=(4, 18), edge=(0, 0, 0), ro=0.45))
HANDS = dict(ow=1.0, rat=0.0, lg=0.0)


@free
def talk_listen():
    """He stands and listens: his weight goes over from one leg to the other, his thumb lies on the guard."""
    c = Clip("talk_listen", "katana", frames=170, fps=30, loop=True, main=None, shows=[Shown(KATANA, None, "pelvis", worn=WORN)])
    for i in range(10):
        a = 2 * math.pi * i / 10
        c.key(u=i / 10, pose=on_sheath(shifted(STANDS, pel=(0.002 * math.cos(a), 0.010 * math.sin(a), 0.002 * math.sin(2 * a)), pelr=(0, 0, 0.9 * math.sin(a)), ch=(1.2 * math.sin(a), 1.2 * math.sin(2 * a - 0.6), -0.7 * math.sin(a)),
                                               hd=(3.0 * math.sin(a + 0.5), 2.5 * math.sin(a + 2.0), 1.8 * math.sin(a + 1.0)))))
    return c


@free
def talk_speak():
    """He speaks with the right hand, and not much: it comes up a little, open, and sinks again. The other one stays where it is."""
    c = Clip("talk_speak", "katana", frames=180, fps=30, loop=True, main=None, shows=[Shown(KATANA, None, "pelvis", worn=WORN)])
    for u, more, hand, thumb, opens in ((0.00, {}, (0.07, -0.265, -0.485), (4, 18), 0.45), (0.10, dict(ch=(2, -2, 0), hd=(0, -4, 2)), (0.25, -0.24, -0.33), (26, 34), 0.75), (0.20, dict(ch=(3, 0, 0), hd=(-2, 1, -1)), (0.29, -0.25, -0.28), (22, 42), 0.90),
                                        (0.30, dict(ch=(2, 3, 0), hd=(0, 6, 0)), (0.27, -0.20, -0.33), (34, 30), 0.80), (0.42, dict(ch=(0, 1, 0), hd=(3, 1, -2)), (0.13, -0.255, -0.455), (12, 20), 0.55), (0.55, dict(ch=(-1, 0, 0), hd=(5, -2, 1)), (0.08, -0.265, -0.480), (5, 18), 0.45),
                                        (0.68, dict(ch=(1, 2, 0), hd=(0, 5, 0)), (0.20, -0.245, -0.385), (20, 30), 0.70), (0.76, dict(ch=(1, 3, 0), hd=(-1, 8, 1)), (0.22, -0.240, -0.370), (24, 26), 0.75), (0.90, dict(ch=(0, 1, 0), hd=(0, 2, 0)), (0.08, -0.265, -0.480), (5, 18), 0.45)):
        c.key(u=u, pose=on_sheath(dict(shifted(STANDS, **more), rh=sphere(*hand), wd=thumb, ro=opens)))
    return c


@free
def talk_banner():
    """The lord has given him a flag that is still rolled up. He holds it before him in both hands, the right one below the cloth, the top over his left
    arm, where it hides neither his face nor, from behind him, the one to whom he talks. Once he looks down along it: there is nothing on it."""
    c = Clip("talk_banner", "katana", frames=200, fps=30, loop=True, main=None, thing=BANNER, shows=[Shown(KATANA, None, "pelvis", worn=WORN), Shown(BANNER, "thing", "hand_r")])
    for i in range(12):
        a = 2 * math.pi * i / 12
        looks = math.exp(-((i / 12 - 0.45) / 0.13) ** 2)
        pose = shifted(STANDS, pel=(0.002 * math.cos(a), 0.007 * math.sin(a), 0.002 * math.sin(2 * a)), pelr=(0, 0, 0.7 * math.sin(a)), ch=(1.0 * math.sin(a), 1.0 * math.sin(2 * a - 0.6) + 2 * looks, -0.6 * math.sin(a)),
                       hd=(2.0 * math.sin(a + 0.5) + 8 * looks, 2.0 * math.sin(a + 2.0) + 16 * looks, 1.4 * math.sin(a + 1.0)))
        c.key(u=i / 12, pose=dict(pose, el=8.0, er=6.0, lo=0.0), rg=1.0, ro=0.0, ob=(0.285 + 0.003 * math.sin(a + 0.8), -0.150 + 0.004 * math.sin(a), 0.960 + 0.004 * math.sin(2 * a)),
              od=angles_of(Vector((0.02 + 0.008 * math.sin(a + 0.4), 0.80, 0.60 + 0.010 * math.sin(a))).normalized()), oe=(1.0, 0.0, 0.0), ow=1.0, rat=0.0, lg=1.0, at=0.42)
    return c


POINT, HOME, DRAWN = 19, 32, 12                     # frames: of talk_sheathe, the point is at the mouth, the sword is in the sheath; of talk_draw, the point is out of it
PUSHED = 0.08                                       # so far the left hand pushes the sheath back to meet the point


def sheath(*steps):
    """Rows of the sheath in his belt: [(from frame, metres pushed back)], in between it slides. The last one stays."""
    out = []
    for (first, was), (then, now) in zip(steps, steps[1:]):
        out.append(Shown(SHEATH, None, "pelvis", first, then - 1, worn=(WORN[0], WORN[1], tuple(MOUTH + ALONG * was)), run=now - was))
    first, was = steps[-1]
    return out + [Shown(SHEATH, None, "pelvis", first, None, worn=(WORN[0], WORN[1], tuple(MOUTH + ALONG * was)))]


@free
def talk_sheathe():
    """A flick to the right, so that what is on the blade flies off, away from everybody. Then the point goes round before him, an arm's length from his
    chest, to the mouth of the sheath, which the left hand holds out to it, and the blade slides in."""
    c = Clip("talk_sheathe", "katana", frames=40, main=None, thing=SWORD,
             shows=[Shown(SWORD, "thing", "hand_r", 0, HOME - 1, read=6), Shown(SWORD, None, "pelvis", HOME, None, worn=WORN)] + sheath((0, 0.0), (8, 0.0), (POINT, PUSHED), (POINT + 5, PUSHED), (HOME, 0.0)))
    flick = dict(IDLE, pel=(0.0, -0.015, -0.055), pelr=(-10, 4, 0), ch=(-18, 8, 2), hd=(-14, 12, 0))
    swings = dict(IDLE, pel=(0.02, -0.005, -0.060), pelr=(-24, 5, 0), ch=(-2, 13, 0), hd=(14, 20, 0))
    meets = dict(IDLE, pel=(0.03, 0.0, -0.070), pelr=(-40, 6, 0), ch=(12, 18, 0), hd=(22, 28, 0))
    slides = dict(IDLE, pel=(0.02, 0.0, -0.060), pelr=(-20, 4, 0), ch=(6, 9, 0), hd=(14, 20, 0))
    for t, pose in ((0, IDLE), (6, flick), (12, swings), (POINT, meets), (POINT + 3, meets), (HOME, slides), (40, dict(STANDS, pelr=(-5, 1, 1), hd=(2, 8, 0)))):
        c.key(t=t, **{k: v for k, v in pose.items() if k in ("pel", "pelr", "ch", "hd", "fl", "fr", "er")}, **HANDS)
    c.key(t=0, lh=IDLE["lh"], ld=IDLE["ld"], lo=0.0, el=0.0, rh=IDLE["rh"], wd=IDLE["wd"], ro=0.0)
    pushed = Curve([(8, 0.0), (POINT, PUSHED), (POINT + 5, PUSHED), (HOME, 0.0)])
    for t in range(8, 41):
        held = on_sheath(c.at(t), pushed(t))
        c.key(t=t, lh=held["lh"], ld=held["ld"], lo=0.30, el=6.0)
    out, roll = Curve([(POINT, KATANA.tip + 0.012), (POINT + 3, 0.65), (HOME - 3, 0.13), (HOME, 0.0)]), Curve([(POINT, 115.0), (POINT + 6, 80.0), (HOME, 16.0)])
    c.leads = {t: led(c.at(t), out(t), roll(t), pushed(t), 60.0) for t in range(POINT, HOME)}
    c.leads.update({t: belted(c.at(t), 0.0, 16.0) for t in range(HOME, 41)})
    thread(c, [(0, HOLD), (3, (Vector((0.18, -0.33, 0.90)), Vector((0.82, -0.22, -0.40)), Vector((-0.30, 0.45, -0.80)))), (6, (Vector((0.20, -0.40, 0.84)), Vector((0.62, -0.60, -0.50)), Vector((-0.30, 0.45, -0.85)))),
               (8, (Vector((0.21, -0.40, 0.85)), Vector((0.63, -0.58, -0.50)), Vector((-0.30, 0.45, -0.85)))), (13, (Vector((0.44, -0.36, 1.06)), Vector((0.80, 0.55, -0.10)), Vector((0.20, 0.30, 0.80)))),
               (16, (Vector((0.52, -0.36, 1.18)), Vector((0.10, 0.98, -0.14)), Vector((0.55, 0.05, 0.80)))), (POINT, c.leads[POINT]), (40, c.leads[40])], 0, 40)
    for t, on in ((0, 1.0), (HOME + 1, 1.0), (HOME + 5, 0.0), (40, 0.0)):
        c.key(t=t, rg=on)
    c.key(t=HOME, ro=0.0, rh=sphere(0.20, -0.02, -0.33), wd=(150, -10))
    c.key(t=HOME + 3, ro=0.6)
    c.key(t=40, ro=0.5, rh=sphere(0.17, -0.20, -0.42), wd=(60, 10))
    return c


@free
def talk_draw():
    """Out of the talk into the stance: the hand is on the handle at once, the left one draws the sheath back, the blade comes out over his left side, all of
    it before it turns, and stands before him."""
    c = Clip("talk_draw", "katana", frames=20, main=None, thing=SWORD,
             shows=[Shown(SWORD, None, "pelvis", 0, 4, worn=WORN), Shown(SWORD, "thing", "hand_r", 5, None, read=20)] + sheath((0, 0.0), (4, 0.0), (9, PUSHED), (13, PUSHED), (19, 0.0)))
    grips = dict(IDLE, pel=(0.01, 0.0, -0.075), pelr=(-20, 5, 0), ch=(6, 11, 0), hd=(0, 5, 0))
    draws = dict(IDLE, pel=(0.03, 0.0, -0.095), pelr=(-38, 6, 0), ch=(8, 16, 0), hd=(0, 5, 0))
    for t, pose in ((0, STANDS), (5, grips), (DRAWN - 1, draws), (DRAWN, draws), (20, READY)):
        c.key(t=t, **{k: v for k, v in pose.items() if k in ("pel", "pelr", "ch", "hd")}, ow=1.0)
    c.key(t=0, fl=STANDS["fl"], fr=STANDS["fr"], er=0.0)
    c.step("r", 3, 12, READY["fr"][:3], lift=0.04)
    c.step("l", 11, 19, READY["fl"][:3], lift=0.03)
    c.key(t=20, fl=READY["fl"], fr=READY["fr"], er=0.0)
    pushed = Curve([(4, 0.0), (9, PUSHED), (13, PUSHED), (19, 0.0)])
    for t in range(0, DRAWN + 1):
        held = on_sheath(c.at(t), pushed(t))
        c.key(t=t, lh=held["lh"], ld=held["ld"], lo=0.30, el=6.0)
    c.key(t=19, lh=sphere(0.30, 0.10, -0.32), ld=(20, 20), lo=0.0, el=0.0)
    ready = shoulders(READY) + direction(*READY["rh"][:2]) * READY["rh"][2]
    out, roll = Curve([(5, 0.0), (6, 0.05), (DRAWN - 1, 0.68), (DRAWN, KATANA.tip + 0.012)]), Curve([(5, 16.0), (DRAWN, 90.0)])
    c.leads = {t: belted(c.at(t), 0.0, 16.0) for t in range(0, 5)}
    c.leads.update({t: led(c.at(t), out(t), roll(t), pushed(t), 60.0) for t in range(5, DRAWN + 1)})
    thread(c, [(0, c.leads[0]), (DRAWN - 1, c.leads[DRAWN - 1]), (DRAWN, c.leads[DRAWN]), (16, (Vector((0.52, -0.24, 1.20)), Vector((0.45, 0.78, 0.30)), Vector((0.90, -0.20, -0.30)))), (20, (ready, direction(*READY["wd"]), Vector(READY["edge"])))], 0, 20)
    c.key(t=0, rh=STANDS["rh"], wd=STANDS["wd"], ro=0.45, rg=0.0, rat=0.0, lg=0.0, at=READY["at"])
    c.key(t=3, rh=sphere(0.17, -0.06, -0.34), wd=(140, -10), ro=0.6)
    c.key(t=5, rg=1.0, ro=0.0)
    c.key(t=15, lg=0.0)
    c.key(t=20, lg=1.0, rg=1.0, rh=READY["rh"], wd=READY["wd"], ro=0.0)
    return c


# Down beside somebody: on the right knee first, then the sword comes out of the belt, and he sits on his heels.
BESIDE = dict(KNEEL, pel=(-0.09, 0.0, -0.618), pelr=(0, 7, 0), ch=(4, 14, 0), hd=(6, 24, 2), edge=(0, 0, 0), rh=sphere(0.27, -0.15, -0.40), wd=(48, -6), lh=sphere(0.27, 0.15, -0.40), ld=(-48, -6), ro=0.75, lo=0.75, el=0.0)
ONE_KNEE = dict(IDLE, pel=(-0.10, 0.0, -0.455), pelr=(-4, 10, 0), ch=(2, 16, 0), hd=(2, 18, 0))
LIES = (Vector((0.24, -0.345, 0.030)), BACK, LEFT)                            # beside his right knee, the edge towards himself
TAKES, LAID, SITS, RISES, LIFTS, PUTS, STANDS_AGAIN = 6, 53, 64, 244, 254, 297, 309


def knees(c, down, up):
    """The right foot goes back and its knee to the ground, then the other one; and the same way up again over the left foot."""
    left, right = STANDS["fl"], STANDS["fr"]
    c.key(t=0, fl=left, fr=right)
    c.step("r", down, down + 11, (-0.40, -0.12, -8), lift=0.05)
    for t, f in ((13, 24), (22, 58), (30, 58)):
        c.key(t=down + t, fr=(-0.40, -0.12, -8, f, 0.0), fl=left)
    c.key(t=down + 34, fl=left[:3] + (36, 0.0))
    c.key(t=down + 38, fl=(-0.26, 0.12, 6, 58, 0.03))
    c.key(t=down + 42, fl=(-0.38, 0.12, 4, 70, 0.02), fr=(-0.38, -0.12, -6, 70, 0.02))
    for t in (down + 47, up):
        c.key(t=t, fl=KNEEL["fl"], fr=KNEEL["fr"])
    c.key(t=up + 6, fl=(-0.38, 0.12, 4, 70, 0.02), fr=(-0.38, -0.12, -6, 70, 0.02))
    c.key(t=up + 11, fl=(-0.16, 0.12, 6, 40, 0.05), fr=(-0.40, -0.12, -8, 58, 0.0))
    c.key(t=up + 17, fl=left, fr=(-0.40, -0.12, -8, 58, 0.0))


def across(way, knuckles):
    """(direction, edge) of a sheathed sword that is taken behind the guard with the knuckles there."""
    way = Vector(way).normalized()
    return way, Vector(knuckles).cross(way).normalized()


# The sheathed sword between belt and ground, with frames from TAKES: forward out of the belt, the end of the sheath down before his left leg, round to the
# right in front of his feet while he still stands, and down with him along his right side. It never comes higher than his belt, and never behind it.
CARRIED = [(4, (Vector((0.42, 0.06, 1.02)), *across((-0.72, 0.50, -0.48), (0.40, 1.0, 0.0)))), (8, (Vector((0.52, -0.05, 1.00)), *across((-0.24, 0.62, -0.74), (0.60, 0.80, 0.0)))),
           (12, (Vector((0.46, -0.24, 0.93)), *across((-0.06, 0.12, -1.0), (0.85, 0.50, 0.0)))), (17, (Vector((0.40, -0.38, 0.78)), *across((-0.42, -0.08, -0.80), (0.95, 0.10, -0.30)))),
           (25, (Vector((0.35, -0.40, 0.50)), *across((-0.86, -0.04, -0.50), (0.60, 0.0, -0.80)))), (35, (Vector((0.31, -0.42, 0.30)), *across((-0.945, 0.0, -0.32), (0.25, 0.0, -1.0)))),
           (41, (Vector((0.28, -0.41, 0.15)), *across((-0.99, 0.03, -0.12), (0.10, 0.0, -1.0))))]


@free
def talk_kneel():
    """Down beside somebody who lies or sits there. The sword is taken out of the belt, sheath and all, before he goes down, and laid on the ground at his
    right. It goes round for as long as the two talk; then he gets up with it in his hand and puts it back."""
    c = Clip("talk_kneel", "katana", frames=STANDS_AGAIN, fps=30, loop_from=SITS, loop_to=RISES, main=None, thing=TAKEN,
             shows=[row for spec in (TAKEN, SHEATH) for row in (Shown(spec, None, "pelvis", 0, TAKES, worn=WORN), Shown(spec, "thing", "hand_r", TAKES + 1, LAID, read=TAKES + 6), Shown(spec, "thing", GROUND, LAID + 1, LIFTS - 1, read=LAID + 1),
                                                                 Shown(spec, "thing", "hand_r", LIFTS, PUTS - 1, read=LIFTS + 6), Shown(spec, None, "pelvis", PUTS, None, worn=WORN))])
    body = lambda t, pose: c.key(t=t, **{k: v for k, v in pose.items() if k in ("pel", "pelr", "ch", "hd")})
    reaches = dict(BESIDE, pel=(-0.07, -0.01, -0.605), pelr=(-4, 20, 0), ch=(-12, 44, 0), hd=(-14, 46, 0))
    takes = dict(shifted(STANDS, pel=(-0.01, 0.0, -0.04), pelr=(-9, 1, 0), hd=(3, 14, 0)), ch=(10, 14, 0))
    for t, pose in ((0, STANDS), (TAKES, takes), (15, shifted(STANDS, pel=(-0.04, 0.0, -0.09), ch=(-4, 8, 0), hd=(0, 14, 0))), (26, ONE_KNEE), (35, ONE_KNEE), (46, dict(ONE_KNEE, pel=(-0.09, 0.0, -0.540), ch=(-4, 26, 0), hd=(-6, 32, 0))), (LAID, reaches), (SITS, BESIDE)):
        body(t, pose)
    for i in range(1, 12):
        a = 2 * math.pi * i / 12
        body(SITS + (RISES - SITS) * i / 12, shifted(BESIDE, pel=(0.0, 0.004 * math.sin(a), 0.002 * math.sin(3 * a)), ch=(1.5 * math.sin(a), 1.4 * math.sin(3 * a), 0.6 * math.sin(a)), hd=(4.0 * math.sin(a + 0.4) - 1.6, 4.0 * math.sin(2 * a), 2.0 * math.sin(a))))
    for t, pose in ((RISES, BESIDE), (LIFTS, reaches), (LIFTS + 10, dict(ONE_KNEE, pel=(-0.09, 0.0, -0.525), ch=(-2, 24, 0))), (LIFTS + 20, ONE_KNEE), (LIFTS + 23, ONE_KNEE), (288, shifted(STANDS, pel=(-0.04, 0.0, -0.10), ch=(-4, 8, 0), hd=(0, 8, 0))), (PUTS, takes), (STANDS_AGAIN, STANDS)):
        body(t, pose)
    knees(c, 5, LIFTS + 2)
    c.key(t=283, fl=STANDS["fl"], fr=(-0.40, -0.12, -8, 30, 0.0))
    c.step("r", 284, 297, STANDS["fr"][:3], lift=0.05)
    c.key(t=STANDS_AGAIN, fl=STANDS["fl"], fr=STANDS["fr"], er=0.0)
    thread(c, [(0, (0.0, 0.0)), (TAKES, (0.0, 0.0)), (TAKES + 1, (0.022, 0.0))] + [(TAKES + t, place) for t, place in CARRIED] + [(LAID, LIES), (LAID + 1, LIES), (LIFTS - 1, LIES), (LIFTS, LIES)]
           + [(PUTS - t, place) for t, place in reversed(CARRIED)] + [(PUTS - 1, (0.022, 0.0)), (PUTS, (0.0, 0.0)), (STANDS_AGAIN, (0.0, 0.0))], 0, STANDS_AGAIN)
    c.key(t=0, rat=GRASP, ow=1.0, lg=0.0, er=0.0, rh=STANDS["rh"], wd=STANDS["wd"], ro=0.45, rg=0.0)
    c.key(t=TAKES - 3, rh=sphere(0.18, -0.08, -0.36), wd=(120, -6), ro=0.7, rg=0.3)
    c.key(t=TAKES, rg=1.0, ro=0.0)
    c.key(t=LAID + 1, rg=1.0, ro=0.0, rh=sphere(0.20, -0.24, -0.38), wd=(80, -10))
    c.key(t=LAID + 6, rg=0.0, ro=0.8)
    for t in (SITS, RISES):
        c.key(t=t, rg=0.0, ro=BESIDE["ro"], rh=BESIDE["rh"], wd=BESIDE["wd"])
    c.key(t=RISES + 5, rg=0.0, ro=0.8, rh=sphere(0.20, -0.24, -0.38), wd=(80, -10))
    c.key(t=LIFTS - 1, rg=1.0, ro=0.0)
    c.key(t=PUTS + 1, rg=1.0, ro=0.0, rh=sphere(0.16, -0.10, -0.38), wd=(120, -6))
    c.key(t=PUTS + 6, rg=0.0, ro=0.7)
    c.key(t=STANDS_AGAIN, rg=0.0, ro=0.45, rh=STANDS["rh"], wd=STANDS["wd"])
    for t in list(range(0, TAKES + 3)) + list(range(PUTS - 3, STANDS_AGAIN + 1)):
        held = on_sheath(c.at(t))
        c.key(t=t, lh=held["lh"], ld=held["ld"], lo=0.30, el=6.0)
    for t in (TAKES + 11, TAKES + 18, PUTS - 18, PUTS - 11):                 # the hand that has held the sheath is out of its way
        c.key(t=t, lh=sphere(0.10, 0.27, -0.44), ld=(-30, 10), lo=0.55, el=0.0)
    for t in (LAID - 6, SITS, RISES, LIFTS + 6):
        c.key(t=t, lh=BESIDE["lh"], ld=BESIDE["ld"], lo=BESIDE["lo"], el=0.0)
    return c


@free
def talk_write():
    """Between two rounds of talk_kneel: he takes the brush out of the sash and writes as in write_kneel, for as long as his page is open, and puts it back.
    It begins and ends as he kneels there, with the sword in its sheath beside him."""
    round_, end, puts, last = 34, 184, 198, 220
    there = (tuple(LIES[1]), tuple(LIES[2]), tuple(LIES[0]))
    c = Clip("talk_write", "katana", frames=last, fps=30, loop_from=round_, loop_to=end, thing=BRUSH,
             shows=[Shown(KATANA, None, GROUND, worn=there), Shown(SHEATH, None, GROUND, worn=there), Shown(BRUSH, "thing", "hand_r", 15, puts, read=round_)])
    kneels = dict(BESIDE, ow=0.0, rat=0.0, ob=WRITES["ob"], oe=WRITES["oe"], edge=(0.6, 0.6, 0.0))
    sash = dict(kneels, pel=(-0.09, 0.0, -0.622), ch=(8, 12, 0), hd=(6, 26, 0), rh=sphere(0.17, 0.06, -0.35), wd=(70, 40), er=20)
    quiet = lambda pose, **more: dict(upper(held(pose)), **more)
    c.key(t=0, **quiet(kneels))
    c.key(t=12, **quiet(sash, ro=0.8))
    c.key(t=16, **quiet(sash, ro=0.0))
    c.key(t=24, **quiet(dict(WRITES, rh=sphere(0.34, -0.06, -0.20), hd=(0, 34, 0))))
    for u, ahead, left, up in STROKES:
        pose = shifted(WRITES, ch=(12 * left, 4 * ahead, -8 * left), hd=(38 * left, -30 * ahead, -10 * left), pel=(0.0, 0.03 * left, 0.0))
        c.key(t=round_ + (end - round_) * u, **quiet(dict(pose, rh=sphere(0.34 + ahead, -0.05 + left, -0.29 + up), wd=(20 + 60 * left, 78 - 90 * (up if up > 0.01 else 0.0)))))
    c.key(t=puts - 2, **quiet(sash, ro=0.0))
    c.key(t=puts + 2, **quiet(sash, ro=0.7))
    c.key(t=last, **quiet(kneels))
    for t in (0, last):
        c.key(t=t, fl=KNEEL["fl"], fr=KNEEL["fr"])
    return c
