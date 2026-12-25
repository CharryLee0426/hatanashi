"""Import a character into a review scene, pose it and put gear in its hands.

Directions and positions are given in character space: +X is the character's left, -Y is forward, +Z is up, metres.
Only the review renders use this. The game animates the same skeleton in Unreal.
"""
import math

import bpy
from mathutils import Matrix, Quaternion, Vector

import hata_materials
import hata_scene as hs

FINGERS = ("index", "middle", "ring", "pinky")


class Character:
    def __init__(self, position=(0, 0, 0), yaw=0.0, name="SK_Sakichi_A"):
        before = set(bpy.data.objects)
        bpy.ops.wm.fbx_import(filepath=str(hs.FBX / f"{name}.fbx"), import_colors="LINEAR")
        new = [o for o in bpy.data.objects if o not in before]
        self.rig = next(o for o in new if o.type == "ARMATURE")
        self.rig.hide_render = True
        for o in new:
            if o.type != "MESH":
                continue
            o.hide_render = "_LOD0" not in o.name
            for i, material in enumerate(o.data.materials):
                key = material.name.split(".")[0].removeprefix("MI_")
                o.data.materials[i] = bpy.data.materials.get(f"MI_{key}_ready") or hata_materials.setup(bpy.data.materials.new(f"MI_{key}_ready"), key)
        bpy.context.view_layer.update()
        self.base = self.rig.matrix_world.copy()
        self.inverse = self.base.inverted()
        self.stage = Matrix.Translation(position) @ Matrix.Rotation(yaw, 4, "Z")
        self.rig.matrix_world = self.stage @ self.base
        self.rest = {b.name: self.base @ b.matrix_local for b in self.rig.data.bones}
        bpy.context.view_layer.update()
        # The palm normal comes from the relaxed bend of the fingers.
        self.palm_sign = {}
        for side in "lr":
            h, a = self._hand_axes(side)
            tip = self.at(f"middle_03_{side}", tail=True) - self.at(f"middle_01_{side}")
            self.palm_sign[side] = 1.0 if tip.dot(h.cross(a)) > 0 else -1.0

    def at(self, bone, tail=False):
        pb = self.rig.pose.bones[bone]
        return self.base @ (pb.tail if tail else pb.head)

    def _apply(self, bone, rotation, move=Vector((0, 0, 0))):
        pb = self.rig.pose.bones[bone]
        head = Matrix.Translation(self.at(bone))
        pb.matrix = self.inverse @ Matrix.Translation(move) @ head @ rotation.to_4x4() @ head.inverted() @ self.base @ pb.matrix
        bpy.context.view_layer.update()

    def turn(self, bone, axis, degrees):
        self._apply(bone, Quaternion(Vector(axis).normalized(), math.radians(degrees)).to_matrix())

    def shift(self, bone, offset):
        self._apply(bone, Matrix.Identity(3), Vector(offset))

    def _aim(self, bone, child, target, end=None):
        now = ((self.at(child) if end is None else end) - self.at(bone)).normalized()
        self._apply(bone, now.rotation_difference((Vector(target) - self.at(bone)).normalized()).to_matrix())

    def limb(self, upper, lower, end, target, hint):
        """Two-bone reach: put `end` on `target`, the middle joint bends towards `hint`."""
        root, target, hint = self.at(upper), Vector(target), Vector(hint)
        l1, l2 = (self.at(lower) - root).length, (self.at(end) - self.at(lower)).length
        line = target - root
        d = min(line.length, (l1 + l2) * 0.999)
        axis = line.normalized()
        side = (hint - axis * hint.dot(axis)).normalized()
        along = (l1 * l1 - l2 * l2 + d * d) / (2 * d)
        joint = root + axis * along + side * math.sqrt(max(l1 * l1 - along * along, 0.0))
        self._aim(upper, lower, joint)
        self._aim(lower, end, root + axis * d)

    def _hand_axes(self, side):
        h = (self.at(f"middle_01_{side}") - self.at(f"hand_{side}")).normalized()
        a = self.at(f"pinky_01_{side}") - self.at(f"index_01_{side}")
        return h, (a - h * a.dot(h)).normalized()

    def curl(self, side, amount=1.0, thumb=1.0):
        h, a = self._hand_axes(side)
        axis = a * -self.palm_sign[side]
        for finger in FINGERS:
            for k, angle in ((1, 58), (2, 80), (3, 52)):
                self.turn(f"{finger}_0{k}_{side}", axis, angle * amount)
        n = h.cross(a) * self.palm_sign[side]
        for k, angle in ((1, 26), (2, 30), (3, 30)):
            self.turn(f"thumb_0{k}_{side}", (h * 0.55 + n * 0.45), angle * thumb * self.palm_sign[side])

    def grip(self, side, point, shaft, radius, pad=0.0085):
        """Bend each finger joint until its segment touches the shaft, and lay the thumb around the other side."""
        o, a = Vector(point), Vector(shaft).normalized()
        off = lambda p: (p - o) - a * (p - o).dot(a)
        axis = self._hand_axes(side)[1] * -self.palm_sign[side]
        for finger in FINGERS:
            for k, limit, skin in ((1, 88, pad + 0.002), (2, 105, pad), (3, 75, pad - 0.003)):
                bone = f"{finger}_0{k}_{side}"
                start, end = self.at(bone), self.at(f"{finger}_0{k + 1}_{side}") if k < 3 else self.at(bone, tail=True)
                best = 0
                for angle in range(0, limit + 1, 2):
                    q = Quaternion(axis, math.radians(angle))
                    if min(off(start + q @ ((end - start) * f)).length for f in (0.5, 0.75, 1.0)) < radius + skin:
                        break
                    best = angle
                self.turn(bone, axis, best)
        h, _ = self._hand_axes(side)
        u = -(off(self.at(f"middle_01_{side}")) * -1).normalized()          # from the shaft towards the palm
        w = (-(h - a * h.dot(a) - u * h.dot(u))).normalized()                # and towards the thumb
        for k, r in ((1, radius + pad + 0.012), (2, radius + pad + 0.003), (3, radius + pad - 0.001)):
            bone = f"thumb_0{k}_{side}"
            start, end = self.at(bone), self.at(f"thumb_0{k + 1}_{side}") if k < 3 else self.at(bone, tail=True)
            length, here, along = (end - start).length, off(start), (start - o).dot(a)
            angle0 = math.atan2(here.dot(w), here.dot(u))
            rest_shift = (end - start).dot(a) * (0.5 if k == 1 else 0.15)
            goals = []
            for step in range(0, 170, 2):
                angle = angle0 + math.radians(step)
                p = o + a * (along + rest_shift) + (u * math.cos(angle) + w * math.sin(angle)) * r
                goals.append((abs((p - start).length - length), step, p))
            self._aim(bone, None, min(goals)[2], end)

    def hold(self, side, point, shaft, palm, elbow, radius=0.017):
        """Close the hand around a shaft: `point` lies on it, `shaft` runs from index to little finger, `palm` is where the palm faces."""
        a = Vector(shaft).normalized()
        n = Vector(palm)
        n = (n - a * n.dot(a)).normalized()
        h = a.cross(n) * self.palm_sign[side]
        wrist = Vector(point) - h * 0.082 - n * 0.030
        self.limb(f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}", wrist, elbow)
        h0, a0 = self._hand_axes(side)
        now = Matrix((h0, a0, h0.cross(a0))).transposed()
        goal = Matrix((h, a, h.cross(a))).transposed()
        turn = (goal @ now.transposed()).to_quaternion()
        # Let the forearm take most of the roll, as a real one does.
        fore = (self.at(f"hand_{side}") - self.at(f"lowerarm_{side}")).normalized()
        roll = 2 * math.atan2(Vector((turn.x, turn.y, turn.z)).dot(fore), turn.w)
        roll = (roll + math.pi) % (2 * math.pi) - math.pi
        self.turn(f"lowerarm_{side}", fore, math.degrees(roll) * 0.65)
        h0, a0 = self._hand_axes(side)
        now = Matrix((h0, a0, h0.cross(a0))).transposed()
        self._apply(f"hand_{side}", goal @ now.transposed())
        self.grip(side, point, a, radius)

    def foot(self, side, ankle, yaw=0.0, knee=(0, -1, 0), pitch=0.0, toes=0.0):
        """`pitch` lifts the heel (positive) or the toes (negative), `toes` bends the ball of the foot back."""
        self.limb(f"thigh_{side}", f"calf_{side}", f"foot_{side}", ankle, knee)
        rest, now = self.rest[f"foot_{side}"], self.base @ self.rig.pose.bones[f"foot_{side}"].matrix
        goal = Matrix.Rotation(math.radians(yaw), 3, "Z") @ rest.to_3x3().normalized()
        goal = Matrix.Rotation(math.radians(yaw), 3, "Z") @ Matrix.Rotation(math.radians(pitch), 3, "X") @ Matrix.Rotation(math.radians(-yaw), 3, "Z") @ goal
        self._apply(f"foot_{side}", goal @ now.to_3x3().normalized().transposed())
        if toes:
            across = Matrix.Rotation(math.radians(yaw), 3, "Z") @ Vector((1, 0, 0))
            self.turn(f"ball_{side}", across, -toes)

    def gear(self, asset, point, along, up=(0, 0, 1)):
        """Place a weapon with its grip on `point` and its +X axis along `along`."""
        x = Vector(along).normalized()
        z = Vector(up)
        z = (z - x * z.dot(x)).normalized()
        m = Matrix((x, z.cross(x), z)).transposed().to_4x4()
        return hs.place(asset, matrix=self.stage @ Matrix.Translation(point) @ m)
