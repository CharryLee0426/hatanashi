"""The 53-bone Sakichi skeleton as plain maths: controls in, bone rotations out.

Everything here is in the actor's own space: +X forward, +Y to the character's left, +Z up, metres. Angles are degrees.
Yaw turns left, pitch leans forward, roll lowers the right side. anim_build.py converts to Blender's axes at the very end.

A pose is a dict of controls:
  pel  (f, l, u)          hips, as an offset from standing upright; pelr (yaw, pitch, roll)
  ch   (yaw, pitch, roll) chest, absolute; the spine is spread between hips and chest
  hd   (yaw, pitch, roll) where the face points, absolute, so it stays on the enemy while the body turns
  fl, fr (f, l, yaw, pitch, up)   feet: ankle position when flat; pitch > 0 lifts the heel over the ball, < 0 lifts the toes
  rh   (az, el, r)        right grip on a sphere around the middle of the shoulders: az 0 is ahead, +90 is left
  wd   (az, el)           where the main weapon's tip points
  edge (f, l, u)          where its edge faces; without it the wrist stays straight
  lh   (az, el, r)        left hand on the same sphere; ld (az, el) its own weapon or knuckle direction
  lg   0..1               1 puts the left hand on the main weapon's shaft, `at` metres ahead of the right hand
  er, el                  swing the right or left elbow outwards
  lo, ro  0..2            opens the left or right hand: 1 is loose, 2 is flat
  bl   0..1               1 lays the left hand on the mouth of the sheath in his belt, wherever hips and shoulders are (anim_pose.sheathed)
Hands on spheres and directions as angles are what makes every swing travel on an arc.

A thing that leads its hands instead of following one of them (a gun that stands on its butt, a bundle that drags over the ground):
  ob   (f, l, u)          where its pivot is, on the ground the clip starts from; not relative to the shoulders
  od   (az, el)           where its +X points, muzzle or top; oe (f, l, u) where its -Z faces, the underside or the side to the enemy
  rg, rat                 rg 1 puts the right hand on it, `rat` metres along its X; lg and at do the same for the left hand
  rup                     metres above that line, away from its underside: a bore lies higher than the hand that carries the gun
  ow   0..1               0 and it does follow the right hand after all, as rh, wd and edge say: for taking it up and handing it over
  kd, kf (f, l, u)        where the knuckles of the free right and left hand point; shorter than 1 leaves the wrist its say
  eo   (f, l, u)          where the underside of a short gun in the left hand faces
  le   (f, l, u)          where the edge of a blade in the left hand faces, as edge does for the right one
A gun in the right hand, held the ordinary way:
  ck   0..1               1 brings the stock against the right cheek, wherever the head is
A leg that does not stand:
  pl, pr (f, l, u)        where the left and right knee point; shorter than 1 leaves toes and hips their say. Whoever sits needs it: his
                          foot lies as high as his hip, and then "ahead" says nothing about up or down
"""
import math

from mathutils import Matrix, Quaternion, Vector

FINGERS = ("index", "middle", "ring", "pinky")
UP = Vector((0, 0, 1))
TO_BLENDER = Matrix(((0, 1, 0), (-1, 0, 0), (0, 0, 1)))
TWIST_SHARE = 0.6                    # how much of a wrist's roll the forearm takes
KNUCKLES, PALM = 0.082, 0.030        # from the wrist to the middle of a closed hand


def direction(az, el):
    a, e = math.radians(az), math.radians(el)
    return Vector((math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)))


def rotation(yaw, pitch=0.0, roll=0.0):
    return (Quaternion((0, 0, 1), math.radians(yaw)) @ Quaternion((0, 1, 0), math.radians(pitch)) @ Quaternion((1, 0, 0), math.radians(roll)))


def frame(x, y):
    x = x.normalized()
    y = (y - x * y.dot(x)).normalized()
    return Matrix((x, y, x.cross(y))).transposed()


def perpendicular(v, axis):
    return v - axis * v.dot(axis)


def rolled(v, axis, degrees):
    return Quaternion(axis, math.radians(degrees)) @ v if degrees else v


def smooth(low, high, value):
    t = min(max((value - low) / (high - low), 0.0), 1.0)
    return t * t * (3 - 2 * t)


class Weapon:
    """How a weapon sits in a fist. `slide` moves the hand along the shaft away from the mesh's pivot (negative: towards the
    butt), `tilt` leans the shaft across the palm as a real grip does, `tip` and `butt` are the mesh's ends.

    A blade's -Z, its edge, points along the knuckles. A thing with an underside is held `level`: -Z faces the ground unless `edge`
    says otherwise, and `turn` and `left` are the degrees from there to the knuckles of the right and the left hand, around +X.
    `fore` is its radius where the left hand holds it; `out` and `out_left` are how much further than a shaft's middle its middle is
    from the palm. `scale` is that of the mesh. A `round` one may lie in the hand as it likes: no side of it matters.
    `up`: the mesh stands on its pivot and its long side is +Z, as a pole in the ground; its +X is so many degrees round from the knuckles."""

    def __init__(self, asset, radius, tip, butt, slide=0.0, tilt=0.0, level=False, turn=0.0, left=0.0, fore=None, out=0.0, out_left=0.0, scale=1.0, round=False, up=None):
        self.asset, self.radius, self.slide, self.tilt, self.scale = asset, radius, slide, tilt, scale
        self.tip, self.butt, self.up = tip - slide, butt - slide, up
        self.level, self.turn, self.left, self.round = level, turn, left, round
        self.fore, self.out, self.out_left = radius if fore is None else fore, out, out_left


def off_floor(grip, u, weapon, clear=0.015):
    """The same direction, but no steeper than the ground allows: a dropped spear lies on it, a smash ends on it."""
    if not weapon:
        return u
    low, high = -1.0, 1.0
    if weapon.tip > 0.05:
        low = (clear - grip.z) / (weapon.tip * weapon.scale)
    if weapon.butt < -0.05:
        high = (grip.z - clear) / (-weapon.butt * weapon.scale)
    z = max(min(u.z, high), low)
    if abs(z - u.z) < 1e-6 or abs(z) > 0.99:
        return u
    flat = Vector((u.x, u.y, 0.0))
    if flat.length < 1e-4:
        flat = Vector((1.0, 0.0, 0.0))
    return flat.normalized() * math.sqrt(1 - z * z) + Vector((0, 0, z))


SWINGS = [(a, math.cos(math.radians(a)), math.sin(math.radians(a))) for a in range(-60, 61, 12)]     # of an elbow, degrees


class Rig:
    def __init__(self, armature):
        """`armature` is the imported rig object; only its rest pose is read."""
        self.names, self.parent, self.rest, self.tail = [], {}, {}, {}
        for bone in armature.data.bones:
            m = armature.matrix_world @ bone.matrix_local
            self.names.append(bone.name)
            self.parent[bone.name] = bone.parent.name if bone.parent else None
            self.rest[bone.name] = (TO_BLENDER.transposed() @ m.to_3x3().normalized(), TO_BLENDER.transposed() @ m.translation)
            self.tail[bone.name] = TO_BLENDER.transposed() @ (armature.matrix_world @ bone.tail_local)
        p = {n: self.rest[n][1] for n in self.names}
        self.p = p
        self.hip_height = p["pelvis"].z
        self.leg = {s: ((p[f"calf_{s}"] - p[f"thigh_{s}"]).length, (p[f"foot_{s}"] - p[f"calf_{s}"]).length) for s in "lr"}
        self.arm = {s: ((p[f"lowerarm_{s}"] - p[f"upperarm_{s}"]).length, (p[f"hand_{s}"] - p[f"lowerarm_{s}"]).length) for s in "lr"}
        self.children = {n: [c for c in self.names if self.parent[c] == n] for n in self.names}
        self.hand = {}
        for s in "lr":
            h = (p[f"middle_01_{s}"] - p[f"hand_{s}"]).normalized()
            a = perpendicular(p[f"pinky_01_{s}"] - p[f"index_01_{s}"], h).normalized()
            n = h.cross(a)
            sign = 1.0 if (self.tail[f"middle_03_{s}"] - p[f"middle_01_{s}"]).dot(n) > 0 else -1.0
            self.hand[s] = (h, a, n * sign, sign)
        self.grips = {}
        self.fist, self.swung, self.high = {}, {}, 0.0          # per side what _arm was last asked for and what it chose
        self.even = False                                       # an elbow comes round evenly (_outward)
        self.reset()

    def reset(self):
        self.twist = {"l": None, "r": None}
        self.notes = {"reach": 0.0, "wrist": 0.0, "stretch": 0.0, "off": 0.0}

    # --- Fingers: worked out once per grip in the rest pose, then carried along by the hand -------------------------------

    def curl(self, side, amount, thumb):
        h, a, n, sign = self.hand[side]
        axis, turns = a * -sign, {}
        for finger in FINGERS:
            angle = 0.0
            for k, bend in ((1, 58), (2, 80), (3, 52)):
                angle += bend * amount
                turns[f"{finger}_0{k}_{side}"] = Quaternion(axis, math.radians(angle))
        angle = 0.0
        for k, bend in ((1, 26), (2, 30), (3, 30)):
            angle += bend * thumb
            turns[f"thumb_0{k}_{side}"] = Quaternion((h * 0.55 + n * 0.45).normalized(), math.radians(angle * sign))
        return turns

    def closed(self, side, radius, tilt=0.0, pad=0.0085, out=0.0):
        """Bends each joint until the segment meets the shaft, and lays the thumb around the other side."""
        key = (side, round(radius, 4), round(tilt, 1), round(out, 4))
        if key in self.grips:
            return self.grips[key]
        h, a, n, sign = self.hand[side]
        lean = Quaternion(n, math.radians(tilt * (1 if (Quaternion(n, 0.1) @ -a).dot(h) > 0 else -1)))
        shaft = lean @ a
        o = self.p[f"hand_{side}"] + h * KNUCKLES + n * (PALM + out)
        off = lambda q: perpendicular(q - o, shaft)
        axis, turns = a * -sign, {}
        for finger in FINGERS:
            start, total = self.p[f"{finger}_01_{side}"].copy(), 0
            for k, limit, skin in ((1, 88, pad + 0.002), (2, 105, pad), (3, 75, pad - 0.003)):
                bone = f"{finger}_0{k}_{side}"
                end = (self.p[f"{finger}_0{k + 1}_{side}"] if k < 3 else self.tail[bone]) - self.p[bone]
                best = 0
                for angle in range(0, limit + 1, 2):
                    q = Quaternion(axis, math.radians(total + angle))
                    if min(off(start + q @ (end * f)).length for f in (0.5, 0.75, 1.0)) < radius + skin:
                        break
                    best = angle
                total += best
                turns[bone] = Quaternion(axis, math.radians(total))
                start = start + turns[bone] @ end
        u = off(self.p[f"middle_01_{side}"]).normalized()
        w = -(h - shaft * h.dot(shaft) - u * h.dot(u)).normalized()
        start = self.p[f"thumb_01_{side}"].copy()
        for k, r in ((1, radius + pad + 0.012), (2, radius + pad + 0.003), (3, radius + pad - 0.001)):
            bone = f"thumb_0{k}_{side}"
            rest = (self.p[f"thumb_0{k + 1}_{side}"] if k < 3 else self.tail[bone]) - self.p[bone]
            here, along = off(start), (start - o).dot(shaft)
            angle0, shift, goals = math.atan2(here.dot(w), here.dot(u)), rest.dot(shaft) * (0.5 if k == 1 else 0.15), []
            for step in range(0, 170, 2):
                angle = angle0 + math.radians(step)
                q = o + shaft * (along + shift) + (u * math.cos(angle) + w * math.sin(angle)) * r
                goals.append((abs((q - start).length - rest.length), step, q))
            turns[bone] = rest.normalized().rotation_difference((min(goals)[2] - start).normalized())
            start = start + turns[bone] @ rest
        self.grips[key] = turns
        return turns

    # --- Limbs -----------------------------------------------------------------------------------------------------------

    def _two_bone(self, root, target, pole, l1, l2, limit=0.9985):
        line = target - root
        full = (l1 + l2) * limit
        d = min(max(line.length, abs(l1 - l2) + 0.02), full)
        axis = line.normalized()
        side = perpendicular(pole, axis)
        side = side.normalized() if side.length > 1e-4 else axis.orthogonal().normalized()
        along = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
        height = math.sqrt(max(l1 * l1 - along * along, 0.0))
        return root + axis * along + side * height, root + axis * d, side.cross(axis), max(line.length - full, 0.0)

    def _chain(self, out, upper, lower, end, root, joint, goal, normal):
        """Turns both bones with their hinge, so that elbows and knees always bend the way they do in the rest pose."""
        d1, d2 = self.p[lower] - self.p[upper], self.p[end] - self.p[lower]
        hinge = d1.cross(d2).normalized()
        for bone, rest_dir, now in ((upper, d1, joint - root), (lower, d2, goal - joint)):
            out[bone] = (frame(now, normal) @ frame(rest_dir, hinge).transposed()).to_quaternion()

    def foot_points(self, side, f, l, yaw, pitch, up):
        """Ankle position and foot turn. Heel lift pivots on the ball, toe lift on the heel, so the ground contact stays put."""
        turn, tip = rotation(yaw), rotation(yaw, pitch)
        ankle0, ball0 = self.p[f"foot_{side}"], self.p[f"ball_{side}"]
        ball0 = Vector((ball0.x, ball0.y, 0.0))
        pivot0 = ball0 if pitch >= 0 else Vector((ankle0.x - 0.045, ankle0.y, 0.0))
        ground = Vector((f, l, up))
        pivot = ground + turn @ (pivot0 - Vector((ankle0.x, ankle0.y, 0.0)))
        return pivot + tip @ (ankle0 - pivot0), tip, turn

    def _arm(self, out, pos, side, chest, wrist, h, a, n, swing, elbow=None):
        """`elbow` says how far the elbow swings, in degrees; without it the wrist decides."""
        s = 1.0 if side == "l" else -1.0
        root = pos[f"upperarm_{side}"]
        local = chest.inverted() @ (wrist - root)
        # The elbow hangs down and out; with the hand above the shoulder it opens to the side instead.
        high = smooth(-0.05, 0.30, local.z)
        pole = Vector((-0.35, s * 0.42, -1.0)).lerp(Vector((-0.15, s * 1.0, -0.35)), high)
        across = smooth(0.05, 0.40, -s * local.y)
        pole = pole.lerp(Vector((0.25, s * 0.75, -0.75)), across * (1 - high))
        pole = chest @ pole
        axis = (wrist - root).normalized()
        pole = Quaternion(axis, math.radians(swing) * self._outward(axis, pole, chest @ Vector((0, s, 0)))) @ pole
        l1, l2 = self.arm[side]
        # Let the elbow swing to where the wrist bends least. The weighted mean keeps it from jumping between two good places.
        joint, goal, _, _ = self._two_bone(root, wrist, pole, l1, l2)
        middle = root + axis * (joint - root).dot(axis)
        side_, up = joint - middle, axis.cross(joint - middle)
        ahead, there, beside = (goal - middle).dot(h), side_.dot(h), up.dot(h)
        total = swung = 0.0
        for angle, cos, sin in SWINGS:
            bend = max(math.degrees(math.acos(max(-1.0, min(1.0, (ahead - there * cos - beside * sin) / l2)))) - 50.0, 0.0)
            high = max(middle.z + side_.z * cos + up.z * sin - max(root.z, joint.z) - 0.02, 0.0)       # no chicken wings
            weight = math.exp(-((bend / 22.0) ** 2 + (angle / 42.0) ** 2 + (high / 0.05) ** 2) / 0.5)
            total, swung = total + weight, swung + weight * angle
        self.swung[side] = elbow if elbow is not None else swung / total if total > 1e-9 else 0.0
        self.high = max(middle.z + side_.z * math.cos(math.radians(self.swung[side])) + up.z * math.sin(math.radians(self.swung[side])) - max(root.z, joint.z), 0.0)
        pole = Quaternion(axis, math.radians(self.swung[side])) @ pole
        joint, goal, normal, miss = self._two_bone(root, wrist, pole, l1, l2)
        self.notes["reach"] = max(self.notes["reach"], miss)
        self._chain(out, f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}", root, joint, goal, normal)
        pos[f"lowerarm_{side}"], pos[f"hand_{side}"] = joint, goal
        h0, a0, _, sign = self.hand[side]
        out[f"hand_{side}"] = (Matrix((h, a, h.cross(a))).transposed() @ Matrix((h0, a0, h0.cross(a0)))).to_quaternion()
        fore = (goal - joint).normalized()
        self.notes["wrist"] = max(self.notes["wrist"], math.degrees(fore.angle(h)))
        turn = out[f"hand_{side}"] @ out[f"lowerarm_{side}"].inverted()
        roll = 2 * math.atan2(Vector((turn.x, turn.y, turn.z)).dot(fore), turn.w)
        roll = (roll + math.pi) % (2 * math.pi) - math.pi
        before = self.twist[side]
        if before is not None:
            roll += 2 * math.pi * round((before - roll) / (2 * math.pi))
        self.twist[side] = roll
        out[f"lowerarm_{side}"] = Quaternion(fore, roll * TWIST_SHARE) @ out[f"lowerarm_{side}"]

    def _easy(self, side, u, h, tilt, goal, chest, pos, swing, limit=68.0):
        """Rolls a one-handed weapon around its shaft until the wrist can follow, instead of breaking the wrist."""
        for _ in range(2):
            h2, a, n = self._fist(side, u, h, tilt)
            notes, twist = dict(self.notes), dict(self.twist)
            trial_pos = dict(pos)
            self._arm({}, trial_pos, side, chest, goal - h2 * KNUCKLES - n * PALM, h2, a, n, swing)
            self.notes, self.twist = notes, twist
            fore = (trial_pos[f"hand_{side}"] - trial_pos[f"lowerarm_{side}"]).normalized()
            over = math.degrees(fore.angle(h2)) - limit
            best = perpendicular(fore, u)
            if over <= 0 or best.length < 0.05:
                break
            best = best.normalized()
            away = math.degrees(h.angle(best))
            turn = min(over * 1.25, away) * smooth(0.05, 0.35, perpendicular(fore, u).length)
            h = (Quaternion(u, math.radians(turn * (1 if h.cross(best).dot(u) >= 0 else -1))) @ h).normalized()
        return h

    def turn_fist(self, side, h, elbow=None):
        """The arm of the last solved pose with its fist rolled around the shaft so that the knuckles point along h. Returns
        (turns, wrist bend and forearm twist in degrees, metres of the elbow above the shoulder, metres the arm is too short)."""
        chest, pos, goal, u, tilt, swing = self.fist[side]
        notes, twist, swung, turns = dict(self.notes), dict(self.twist), dict(self.swung), {}
        self.twist[side], self.notes = None, dict(notes, reach=0.0)
        h2, a, n = self._fist(side, u, h, tilt)
        trial = dict(pos)
        self._arm(turns, trial, side, chest, goal - h2 * KNUCKLES - n * PALM, h2, a, n, swing, elbow)
        roll, miss = math.degrees(self.twist[side]), self.notes["reach"]
        self.notes, self.twist, self.swung = notes, twist, swung
        return turns, math.degrees((trial[f"hand_{side}"] - trial[f"lowerarm_{side}"]).angle(h2)), roll, self.high, miss

    def _outward(self, axis, pole, out):
        """Which way round an elbow swings outwards. Where that way changes sides the first stances throw the elbow over in one frame."""
        way = axis.cross(pole).dot(out)
        return max(-1.0, min(1.0, way / 0.25)) if self.even else 1.0 if way >= 0 else -1.0

    def _knuckles(self, u, reach, edge=None):
        """Knuckle direction for a fist around a shaft that points along u: along the forearm, or where the edge must face."""
        h = perpendicular(edge if edge is not None and edge.length > 1e-3 else reach, u)
        return h.normalized() if h.length > 1e-3 else u.orthogonal().normalized()

    def _fist(self, side, u, h, tilt):
        """Hand axes that make a tilted grip point along u with its edge along h."""
        t = math.radians(tilt)
        thumb = u * math.cos(t) - h * math.sin(t)
        h2 = h * math.cos(t) + u * math.sin(t)
        a = -thumb
        n = h2.cross(a) * self.hand[side][3]
        return h2, a, n

    # --- The whole body --------------------------------------------------------------------------------------------------

    def cheek(self, chest, look, neck):
        """Where the middle of a stock lies that is pressed against the right cheek, once the head is turned."""
        turn = chest @ self._head(chest, look, 1.0)
        middle = neck + (chest @ self._head(chest, look, 0.45)) @ (self.p["head"] - self.p["neck_01"])
        return middle + turn @ Vector((0.052, -0.086, -0.034))

    @staticmethod
    def _head(chest, look, share):
        apart = chest.rotation_difference(look)
        axis, angle = apart.to_axis_angle()
        angle = (angle + math.pi) % (2 * math.pi) - math.pi
        angle = max(-math.radians(78), min(math.radians(78), angle))
        return Quaternion(axis, angle * share)

    def solve(self, c, main=None, off=None, thing=None):
        """Returns ({bone: quaternion that turns its rest pose}, {bone: position}, weapons). `main` is the weapon in the right
        hand, `off` a separate one in the left, `thing` what leads its hands. weapons maps "main"/"off"/"thing" to (grip point, tip
        direction, edge or underside direction).
        "kr" and "kl", if given, say where the knuckles of a fist point, "sr" and "sl" how far that elbow swings; anim_bake finds
        them for a clip as a whole."""
        out, pos = {}, {}
        hips = rotation(*c["pelr"])
        chest = rotation(*c["ch"])
        look = rotation(*c["hd"])
        pos["pelvis"] = self.p["pelvis"] + Vector(c["pel"])
        out["pelvis"] = hips
        for name, share in (("spine_01", 0.30), ("spine_02", 0.65), ("spine_03", 1.0)):
            out[name] = hips.slerp(chest, share)
        for name in ("spine_01", "spine_02", "spine_03", "neck_01", "thigh_l", "thigh_r"):
            self._follow(name, out, pos)

        side_of = {"l": 1.0, "r": -1.0}
        shoulders = {s: pos["spine_03"] + chest @ (self.p[f"upperarm_{s}"] - self.p["spine_03"]) for s in "lr"}
        centre = (shoulders["l"] + shoulders["r"]) / 2

        def clavicle(s, goal):
            # The shoulder girdle follows the hand a little, which buys reach and keeps raised arms from looking pinned on.
            v = chest.inverted() @ (goal - shoulders[s])
            k = side_of[s]
            raise_, forward = smooth(-0.05, 0.45, v.z) * 24, max(-10.0, min(18.0, v.x * 34))
            forward += smooth(0.0, 0.35, -k * v.y) * 10
            out[f"clavicle_{s}"] = chest @ Quaternion((0, 0, 1), math.radians(-k * forward)) @ Quaternion((1, 0, 0), math.radians(k * raise_))
            self._follow(f"clavicle_{s}", out, pos)
            self._follow(f"upperarm_{s}", out, pos)

        weapons = {}
        spot = tu = under = None
        rg = 0.0
        if thing and c.get("ob"):
            tu, spot, rg, own = direction(*c["od"]), Vector(c["ob"]), c.get("rg", 0.0), c.get("ow", 1.0)
            under = self._knuckles(tu, Vector(c["oe"]))
            if own < 1.0:
                carried = off_floor(centre + direction(c["rh"][0], c["rh"][1]) * c["rh"][2], direction(*c["wd"]), thing)
                turn = frame(tu, under).to_quaternion().slerp(frame(carried, self._knuckles(carried, Vector(c["edge"]))).to_quaternion(), 1.0 - own)
                tu, under = turn @ Vector((1, 0, 0)), turn @ Vector((0, 1, 0))
                hand = centre + direction(c["rh"][0], c["rh"][1]) * c["rh"][2]
                if c.get("ck"):
                    hand = hand.lerp(self.cheek(chest, look, pos["neck_01"]) + tu * 0.115, c["ck"])
                spot = spot.lerp(hand - tu * c.get("rat", 0.0), 1.0 - own)
            weapons["thing"] = (spot, tu, under)
        # Right hand.
        grip = centre + direction(c["rh"][0], c["rh"][1]) * c["rh"][2]
        u = off_floor(grip, direction(*c["wd"]), main)
        if main and c.get("ck"):
            grip = grip.lerp(self.cheek(chest, look, pos["neck_01"]) + u * 0.115, c["ck"])
        if rg > 0.0:
            over = spot + tu * c.get("rat", 0.0) - under * c.get("rup", 0.0)
            grip, u = grip.lerp(over, rg), u.slerp(tu, rg)
        clavicle("r", grip)
        reach = grip - pos["upperarm_r"]
        tilt, wide = main.tilt if main else 0.0, main.out if main else 0.0
        level = bool(main) and main.level
        told = Vector(c["edge"]) if c.get("edge") and not (spot is not None and (not main or main.round)) else None    # else it is about the thing
        if level:
            edge = rolled(self._knuckles(u, told or Vector((0.30, 0.0, -1.0))), u, main.turn)
        else:
            edge = self._knuckles(u, reach, told)
        if c.get("kr"):
            edge = self._knuckles(u, Vector(c["kr"]))
        elif c.get("lg", 0.0) < 1.0:
            edge = self._easy("r", u, edge, tilt, grip, chest, pos, c.get("er", 0.0), 84.0 if level and told else 68.0).slerp(edge, c.get("lg", 0.0) if spot is None else 0.0)
        if c.get("kd") and rg < 1.0:
            wish = Vector(c["kd"])
            edge = edge.slerp(self._knuckles(u, wish), min(wish.length, 1.0)) if wish.length > 1e-3 else edge
        if rg > 0.0:
            edge = edge.slerp(rolled(under, tu, thing.turn), rg) if rg < 1.0 else rolled(under, tu, thing.turn)
            if not main or c.get("rat", 0.0) < thing.tip:                              # else it still holds its rod, over the mouth of the thing
                tilt, wide = tilt + (thing.tilt - tilt) * rg, wide + (thing.out - wide) * rg
        self.fist["r"] = (chest, dict(pos), grip.copy(), u, tilt, c.get("er", 0.0))
        h, a, n = self._fist("r", u, edge, tilt)
        wrist = grip - h * KNUCKLES - n * (PALM + wide)
        self._arm(out, pos, "r", chest, wrist, h, a, n, c.get("er", 0.0), c.get("sr"))
        grip = pos["hand_r"] + h * KNUCKLES + n * (PALM + wide)
        self._fingers(out, pos, "r", thing if rg > 0.5 and (not main or c.get("rat", 0.0) < thing.tip) else main, c.get("ro", 0.0))
        if main:
            weapons["main"] = (grip, u, rolled(edge, u, -main.turn))
        if rg >= 1.0:
            self.notes["off"] = max(self.notes["off"], (grip - over).length)

        # Left hand: on the shaft, on its own weapon, or free.
        held = c.get("lg", 0.0)
        free = centre + direction(c["lh"][0], c["lh"][1]) * c["lh"][2]
        free_u = direction(*c["ld"])
        shaft = grip + u * c.get("at", 0.4)
        if spot is not None:
            shaft, u = spot + tu * c.get("at", 0.4), tu
        elif held > 0.0:                                 # slide along the shaft rather than let go of it
            root = shoulders["l"]
            span = sum(self.arm["l"]) + (0.030 if level else 0.060)
            gap = shaft - root
            if gap.length > span:
                foot = (root - grip).dot(u)
                across = (grip + u * foot - root).length
                room = math.sqrt(max(span * span - across * across, 0.0))
                shaft = grip + u * max(min(c.get("at", 0.4), foot + room), foot - room)
        free_u = off_floor(free, free_u, off)
        goal = free.lerp(shaft, held)
        lu = free_u.slerp(u, held) if held < 1.0 else u
        clavicle("l", goal)
        knuckle = self._knuckles(lu, goal - pos["upperarm_l"])
        lean = off.tilt if off and held <= 0 else 10.0 * held
        firm = thing if spot is not None else main if level else None        # its underside tells the hand how to lie
        if firm and held > 0.0:
            knuckle = rolled(under if spot is not None else rolled(edge, u, -main.turn), u, firm.left)
        if c.get("kl"):
            knuckle = self._knuckles(lu, Vector(c["kl"]))
        elif held < 1.0:
            open_ = self._easy("l", lu, self._knuckles(lu, goal - pos["upperarm_l"], Vector(c["le"]) if off and c.get("le") else None), lean, goal, chest, pos, c.get("el", 0.0))
            if c.get("kf") and Vector(c["kf"]).length > 1e-3:
                open_ = open_.slerp(self._knuckles(lu, Vector(c["kf"])), min(Vector(c["kf"]).length, 1.0))
            knuckle = open_.slerp(knuckle, held)
        if off and off.level and c.get("eo") and held <= 0.0:
            knuckle = rolled(self._knuckles(lu, Vector(c["eo"])), lu, off.left)
        wide = (off.out_left if off else 0.0) * (1.0 - held) + (firm.out_left if firm else 0.0) * held
        self.fist["l"] = (chest, dict(pos), goal.copy(), lu, lean, c.get("el", 0.0))
        self.knuckle = {"r": edge, "l": knuckle}
        h, a, n = self._fist("l", lu, knuckle, lean)
        self._arm(out, pos, "l", chest, goal - h * KNUCKLES - n * (PALM + wide), h, a, n, c.get("el", 0.0), c.get("sl"))
        self._fingers(out, pos, "l", (thing or main) if held > 0.5 and not off else off, c.get("lo", 0.0), firm if held > 0.5 else None)
        left = pos["hand_l"] + h * KNUCKLES + n * (PALM + wide)
        if off:
            weapons["off"] = (left, lu, rolled(knuckle, lu, -off.left))
        weapons["gap"] = perpendicular(left - (grip if spot is None else spot), u).length if held >= 1.0 else 0.0
        if held >= 1.0 and firm:
            self.notes["off"] = max(self.notes["off"], (left - shaft).length)

        # Head: half the way in the neck. Eyes on the target, but never further round than a neck can go.
        out["neck_01"] = chest @ self._head(chest, look, 0.45)
        out["head"] = chest @ self._head(chest, look, 1.0)
        self._follow("head", out, pos)

        for s in "lr":
            ankle, tip, flat = self.foot_points(s, *c[f"f{s}"])
            root = pos[f"thigh_{s}"]
            k = side_of[s]
            yaw = c[f"f{s}"][2]
            pole = rotation(yaw) @ Vector((1.0, k * 0.12, 0.0)) * 0.7 + hips @ Vector((1.0, k * 0.22, 0.0)) * 0.5
            if c.get(f"p{s}"):
                wish = Vector(c[f"p{s}"])
                pole = pole.normalized().lerp(wish.normalized(), min(wish.length, 1.0)) if wish.length > 1e-3 else pole
            joint, goal, normal, miss = self._two_bone(root, ankle, pole, *self.leg[s])
            self.notes["stretch"] = max(self.notes["stretch"], miss)
            self._chain(out, f"thigh_{s}", f"calf_{s}", f"foot_{s}", root, joint, goal, normal)
            pos[f"calf_{s}"], pos[f"foot_{s}"] = joint, goal
            # Toes stay flat under a lifted heel; of a foot that lies on its instep they point back with it.
            pitch, up = c[f"f{s}"][3], c[f"f{s}"][4]
            out[f"foot_{s}"] = tip
            # Toes stay flat while the heel lifts, and hang a little once the foot is in the air.
            out[f"ball_{s}"] = tip.slerp(flat, smooth(0.0, 6.0, pitch) * (1 - 0.7 * smooth(0.0, 0.08, up)) * (1 - smooth(95.0, 130.0, pitch)))
            self._follow(f"ball_{s}", out, pos)
        return out, pos, weapons

    def _follow(self, name, out, pos):
        parent = self.parent[name]
        pos[name] = pos[parent] + out[parent] @ (self.p[name] - self.p[parent])

    def _fingers(self, out, pos, side, weapon, openness, firm=None):
        """`firm` is a thing with an underside that lies in the left hand: thicker there than where the right one holds it."""
        turns = self.closed(side, weapon.radius, weapon.tilt if side == "r" else 0.0, out=weapon.out if side == "r" else weapon.out_left) if weapon else self.curl(side, 0.95, 0.75)
        if firm:
            turns = self.closed(side, firm.fore, 0.0, out=firm.out_left)
        loose, flat = self.curl(side, 0.22, 0.15), self.curl(side, 0.0, 0.45)       # flat: on a table or on the ground, the thumb beside the palm and not under it
        for name in self.names:
            if name.endswith("_" + side) and name.split("_")[0] in FINGERS + ("thumb",):
                turn = turns[name].slerp(loose[name], min(openness, 1.0)) if openness > 0 else turns[name]
                if openness > 1.0:
                    turn = turn.slerp(flat[name], min(openness, 2.0) - 1.0)
                out[name] = out[f"hand_{side}"] @ turn
                self._follow(name, out, pos)

    def hip_room(self, c, limit=0.990):
        """What it takes to keep both knees from overstretching: first the heel of a standing foot comes up, then the hips go
        down. Returns (extra heel lift of the left foot, of the right foot, how far the hips drop)."""
        hips, drop, lift = rotation(*c["pelr"]), 0.0, {"l": 0.0, "r": 0.0}

        def missing(s, extra):
            f, l, yaw, pitch, up = c[f"f{s}"]
            ankle, _, _ = self.foot_points(s, f, l, yaw, pitch + extra, up)
            root = self.p["pelvis"] + Vector(c["pel"]) + hips @ (self.p[f"thigh_{s}"] - self.p["pelvis"])
            aside, room = math.hypot(ankle.x - root.x, ankle.y - root.y), sum(self.leg[s]) * limit
            return root.z - ankle.z - math.sqrt(max(room * room - aside * aside, 0.01)), root.x - ankle.x

        for s in "lr":
            lack, _ = missing(s, 0.0)
            pitch, up = c[f"f{s}"][3], c[f"f{s}"][4]
            if lack > 0.03 and pitch >= 0.0 and up < 0.02:
                while lack > 0.03 and lift[s] + pitch < 52.0:
                    lift[s] += 2.0
                    less, _ = missing(s, lift[s])
                    if less > lack + 1e-4:                   # the foot is in front: tiptoe would not help
                        lift[s] -= 2.0
                        break
                    lack = less
            drop = max(drop, lack)
        return lift["l"], lift["r"], drop
