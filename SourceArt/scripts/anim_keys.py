"""Clips as sparse keys on named controls (see anim_rig.py), joined by monotone cubics: a hold stays still, nothing overshoots
unless a key says so, and velocity never jumps.

Attack keys are placed by phase, so a clip follows the numbers in Content/Data when it is built again:
  w 0..1 wind-up, a 0..1 active, r 0..1 recovery, t in frames, u 0..1 of the whole clip.
"""
import math
from bisect import bisect_right

FPS = 60
# The chain of a blow: hips start, the chest follows, the hand comes next and the weapon drags behind. Frames of lead.
LEAD = {"pel": 1.6, "pelr": 2.0, "ch": 1.0, "rh": 0.0, "lh": 0.0, "wd": -0.5, "ld": -0.3, "edge": -0.3, "hd": 0.5, "od": -0.4, "oe": -0.4, "eo": -0.3, "le": -0.3}
SIZES = {"pel": 3, "pelr": 3, "ch": 3, "hd": 3, "fl": 5, "fr": 5, "rh": 3, "wd": 2, "edge": 3, "lh": 3, "ld": 2,
         "lg": 1, "at": 1, "er": 1, "el": 1, "lo": 1, "ro": 1, "ob": 3, "od": 2, "oe": 3, "rg": 1, "rat": 1, "ow": 1, "kd": 3, "ck": 1, "eo": 3, "le": 3, "rup": 1, "kf": 3, "pl": 3, "pr": 3, "bl": 1}
OWN = object()                       # what a clip holds unless it says otherwise: the weapons of its stance


def sphere(f, l, u):
    """Offset from the middle of the shoulders, as (azimuth, elevation, radius)."""
    r = math.sqrt(f * f + l * l + u * u)
    return (math.degrees(math.atan2(l, f)), math.degrees(math.asin(u / r)), r)


class Curve:
    """Monotone piecewise cubic (Fritsch-Carlson), optionally periodic."""

    def __init__(self, keys, period=None):
        keys = sorted(keys)
        if period is not None:
            first, last = keys[0], keys[-1]
            if last[0] - first[0] < period - 1e-6:
                keys = keys + [(first[0] + period, first[1])]
            inner = keys[:-1]
            keys = [(t - period, v) for t, v in inner[-2:]] + keys + [(t + period, v) for t, v in inner[1:3]]
        self.t = [k[0] for k in keys]
        self.v = [k[1] for k in keys]
        n = len(keys)
        if n == 1:
            self.m = [0.0]
            return
        h = [max(self.t[i + 1] - self.t[i], 1e-6) for i in range(n - 1)]
        d = [(self.v[i + 1] - self.v[i]) / h[i] for i in range(n - 1)]
        m = [0.0] * n
        for i in range(1, n - 1):
            if d[i - 1] * d[i] > 0:
                w1, w2 = 2 * h[i] + h[i - 1], h[i] + 2 * h[i - 1]
                m[i] = (w1 + w2) / (w1 / d[i - 1] + w2 / d[i])
        self.m = m

    def __call__(self, x):
        t = self.t
        if x <= t[0]:
            return self.v[0]
        if x >= t[-1]:
            return self.v[-1]
        i = bisect_right(t, x) - 1
        h = t[i + 1] - t[i]
        s = (x - t[i]) / h
        a, b, ma, mb = self.v[i], self.v[i + 1], self.m[i] * h, self.m[i + 1] * h
        return a + s * (ma + s * ((3 * (b - a) - 2 * ma - mb) + s * (2 * (a - b) + ma + mb)))


class Clip:
    def __init__(self, name, style, frames=None, startup=0, active=0, recovery=0, loop=False, fps=FPS, lunge=0.0, travel=None, speed=0.0, lead=1.0,
                 main=OWN, off=OWN, thing=OWN, shows=(), loop_from=None, move=None, strikes=None, share=None, even=False, cut=None, palms=False,
                 loop_to=None, sign=None, advance=None, mirror=None, home=None, waits=None, lies=False, meets=None, seeks=False):
        """`travel(t)` is how far the capsule has moved, as (forward, left), after t frames. Controls are given in the space the
        body started in, so that a planted foot has one constant position; the capsule's own motion is taken out when baking.

        `main`, `off`, `thing` are what this clip holds instead of the weapons of its stance (None: an empty hand), and `shows` says
        when and on which bone each of them is seen, as anim_bake.Shown. `loop_from` is the frame from which a clip that is held
        longer than it lasts goes round again; it must look the same there as in its last frame. `move` is the id whose timing it has
        when that is not its own name, or `share` if it is only one of so many equal parts of that move's startup. `strikes` is the
        point that hits: (the hand it is in: "main", "off" or "thing", metres along X, metres along -Z) or ("foot", "l" or "r", metres ahead).
        `cut` = (after, from, to): when the core makes its wind-up shorter while it lasts, he hurries to `after`, unless he is past it, and what
        lies between that and `from` he leaves out; from there it plays to `to` in its own time, and takes what is missing from the rest.
        `palms`: both hands lie flat on the ground, and the game lays them there on a body with longer or shorter arms too.
        `even`: its elbows pass from one side of the arm to the other instead of jumping, as in every clip of the stances that `unwinds`.
        `loop_to`: the frame at which a clip with `loop_from` goes back; what comes after it is played once, when the state is over.
        `sign`: the frame in which the blade is up; a wind-up that follows <stance>'s sign that this blow comes next begins there and not at 0.
        `advance` = (metres, start, there, back, home): how much further he may be carried ahead when his enemy stands further away, and the
        frames between which he goes there, stays and comes back. The clip itself does not move so far: the game adds it, as much as it takes.
        `mirror`: False makes no second clip of it for the one who stands the other way round, "only" makes that one alone, under this name.
        `home`: the frame of the recovery in which the first foot leaves the lunge. When the rules end the recovery early, the game still plays the
        rest of it, faster, and from here on nearly twice as fast as it was made.
        `waits` = (from, to): somebody's last words go round between these frames until his first line has been heard; the pose must be the same in both.
        `lies`: it ends on the ground like a death, so the last frame has no stance to come back to.
        `meets`: the frame in which a blow that carries him is on somebody straight ahead. The game shows it on the first active tick, with the capsule still
        where it was, and the rest of the active frames while the capsule goes: so that is how it travels here. The hips ("pel") of such a clip are given
        in the space of the capsule and not of the ground, and `flies` does the same for a foot that is in the air. Without it a clip travels evenly from
        its first active frame, as those of the first three chapters do.
        `seeks`: a sweep passes whoever is hurt by it in the tick in which he is hurt, wherever in its reach he stands: the game shifts it by as much
        (UHataFighterVisual::Seek). Then both feet have to be off the ground from a tenth of the wind-up before that frame to the end of the active ones."""
        self.name, self.style, self.loop, self.fps, self.speed, self.lead = name, style, loop, fps, speed, lead
        self.startup, self.active, self.recovery = startup, active, recovery
        self.frames = frames if frames is not None else startup + active + recovery
        self.lunge = lunge
        self.main, self.off, self.thing, self.shows, self.loop_from, self.move, self.strikes = main, off, thing, list(shows), loop_from, move, strikes
        self.share, self.even, self.cut, self.palms = share, even, cut, palms
        self.loop_to, self.sign, self.advance, self.mirror = loop_to, sign, advance, mirror
        self.home, self.waits, self.lies = home, waits, lies
        self.meets, self.seeks = meets, seeks
        self.source = None                               # the clip that this one shows the other way round (anim_bake.mirrored)
        if travel is None:
            first = startup if meets is None else meets
            travel = lambda t: (lunge * min(max((t - first) / max(startup + active - first, 1e-6 if meets is not None else 1), 0.0), 1.0), 0.0)
        self.travel = travel
        self.keys = {}
        self.curves = None
        self.contacts = None

    # Set by the author of a cut whose edge leads: while it strikes, the fist lies on the handle as `edge` says, and no search for an easier wrist
    # (anim_bake.steady) may roll it away from there. anim_build.py measures how well it leads, and refuses a clip that strikes with the flat.
    keen = False

    def time(self, w=None, a=None, r=None, t=None, u=None):
        if w is not None:
            return w * self.startup
        if a is not None:
            return self.startup + a * self.active
        if r is not None:
            return self.startup + self.active + r * self.recovery
        if t is not None:
            return t
        return u * self.frames

    def key(self, w=None, a=None, r=None, t=None, u=None, pose=None, **controls):
        """Sets some controls at one moment. `pose` gives defaults for all of them."""
        when = self.time(w, a, r, t, u)
        merged = dict(pose or {})
        merged.update(controls)
        for name, value in merged.items():
            if value is None:
                continue
            value = value if isinstance(value, (tuple, list)) else (value,)
            assert len(value) == SIZES[name], f"{self.name}: {name} needs {SIZES[name]} numbers, not {value}"
            keys = self.keys.setdefault(name, [])
            keys[:] = [k for k in keys if abs(k[0] - when) > 1e-6]
            keys.append((when, tuple(float(v) for v in value)))
        self.curves = None
        return self

    def step(self, foot, start, end, to, lift=0.05, out=24.0, land=-6.0):
        """Moves a foot between two moments (dicts for time(), or frames): the heel peels off, the foot swings, the heel lands."""
        start = self.time(**start) if isinstance(start, dict) else start
        end = self.time(**end) if isinstance(end, dict) else end
        name = "f" + foot
        before = [k for k in sorted(self.keys[name]) if k[0] <= start + 1e-6][-1][1]
        f0, l0, y0 = before[:3]
        f1, l1, y1 = to
        span = end - start
        self.key(t=start, **{name: before})
        mid = lambda s: (f0 + (f1 - f0) * s, l0 + (l1 - l0) * s, y0 + (y1 - y0) * s)
        self.key(t=start + span * 0.35, **{name: mid(0.28) + (out, lift * 0.9)})
        self.key(t=start + span * 0.75, **{name: mid(0.86) + (land * 0.6, lift * 0.55)})
        self.key(t=end, **{name: (f1, l1, y1, land if span > 5 else 0.0, 0.0)})
        if span > 5:
            self.key(t=end + max(2.0, span * 0.18), **{name: (f1, l1, y1, 0.0, 0.0)})
        return self

    def trail(self, foot, to, w=0.90, r=0.06, lift=0.025):
        """The rear foot leaves with the lunge and is dragged in behind it, low over the ground."""
        return self.step(foot, dict(w=w), dict(r=r), to, lift=lift, out=34.0, land=14.0)

    def flies(self, foot, *places):
        """A foot in the air of a clip that `meets`: (frame, ahead, to the left, turn, pitch, height) as seen from the capsule, from the moment it leaves the ground
        to the one in which it is down again. It goes with the body, so it is written down for every frame."""
        ways = [Curve([(p[0], p[1 + i]) for p in places]) for i in range(5)]
        first, last = places[0][0], places[-1][0]
        for t in sorted({first, last} | set(range(math.ceil(first), math.floor(last) + 1))):
            f, l, *more = (w(t) for w in ways)
            ahead, aside = self.travel(t)
            self.key(t=t, **{"f" + foot: (f + ahead, l + aside, *more)})
        return self

    def compile(self):
        period = self.frames if self.loop else None
        self.curves = {name: [Curve([(t, v[i]) for t, v in keys], period) for i in range(SIZES[name])] for name, keys in self.keys.items()}

    def _zone(self, t):
        """1 around the strike and 0 at both ends of the clip, so that leads never move the first or the last pose."""
        if not self.startup and not self.active:
            return 0.0
        s, e = self.startup, self.startup + self.active
        rise = min(max((t - s * 0.35) / max(s * 0.35, 1.0), 0.0), 1.0)
        fall = min(max((e + self.recovery * 0.45 - t) / max(self.recovery * 0.40, 1.0), 0.0), 1.0)
        return rise * fall

    def at(self, t):
        if self.curves is None:
            self.compile()
        zone = self._zone(t) * self.lead
        pose = {}
        for name, curves in self.curves.items():
            # The hips of a clip that `meets` are furthest ahead when the blade is, and do not swing back into the blow.
            x = t + (0.0 if name == "pel" and self.meets is not None else LEAD.get(name, 0.0) * zone)
            value = tuple(c(x) for c in curves)
            if name == "pel" and self.meets is not None:
                value = (value[0] + self.travel(t)[0], value[1] + self.travel(t)[1], value[2])
            pose[name] = value if SIZES[name] > 1 else value[0]
        return pose


def reversed_copy(pose, **changes):
    result = dict(pose)
    result.update(changes)
    return result
