"""Poses used by the review frames."""
from mathutils import Vector


def stance(c, spear="SM_BambooSpear_A"):
    """Low guard: left foot forward, spear levelled at the opponent's chest."""
    c.shift("pelvis", (0.0, 0.03, -0.115))
    c.turn("pelvis", (0, 0, 1), -32)
    c.foot("l", (0.13, -0.36, 0.079), 8, (0.15, -1, 0))
    c.foot("r", (-0.17, 0.34, 0.079), -48, (-0.55, -1, 0))
    c.turn("spine_01", (1, 0, 0), 7)
    c.turn("spine_02", (0, 0, 1), -10)
    c.turn("spine_03", (1, 0, 0), 6)
    c.turn("neck_01", (0, 0, 1), 20)
    c.turn("head", (0, 0, 1), 20)
    grip, along = Vector((-0.20, 0.02, 0.98)), Vector((0.10, -1.0, 0.16)).normalized()
    c.hold("r", grip, -along, (0.75, 0, 0.65), (-0.8, 0.8, -0.35), 0.019)
    c.hold("l", grip + along * 0.52, -along, (-0.35, 0, 1.0), (0.9, 0.2, -0.9), 0.019)
    c.gear(spear, grip, along)


def advance(c, high):
    """Spear forward with both hands. `high`: held at the shoulder for a downward thrust."""
    c.shift("pelvis", (0.0, 0.0, -0.085 if high else -0.130))
    c.turn("pelvis", (0, 0, 1), -26)
    c.foot("l", (0.12, -0.34, 0.085), 6, (0.12, -1, 0))
    c.foot("r", (-0.15, 0.33, 0.115), -42, (-0.5, -1, 0), pitch=14, toes=12)
    c.turn("spine_01", (1, 0, 0), 9)
    c.turn("spine_02", (0, 0, 1), -8)
    c.turn("spine_03", (1, 0, 0), 5)
    c.turn("neck_01", (0, 0, 1), 16)
    c.turn("head", (0, 0, 1), 16)
    c.turn("head", (1, 0, 0), 4)
    grip, along = (Vector((-0.27, 0.02, 1.36)), Vector((0.14, -1.0, -0.17))) if high else (Vector((-0.24, 0.05, 0.93)), Vector((0.12, -1.0, 0.13)))
    along.normalize()
    c.hold("r", grip, -along, (0.6, 0, -0.75) if high else (0.75, 0, 0.65), (-0.8, 0.8, -0.35), 0.0175)
    c.hold("l", grip + along * 0.50, -along, (-0.35, 0, 1.0), (0.9, 0.2, -0.9), 0.0175)
    c.gear("SM_AshigaruSpear_A", grip, along)


def ashigaru(c, high=False):
    """Advancing foot soldier."""
    advance(c, high)


def walker(c):
    """Coming home from the field, sickle in hand: long stride, weight on the front leg, the rear heel leaves the ground."""
    c.shift("pelvis", (0.012, 0.0, -0.040))
    c.turn("pelvis", (0, 0, 1), 9)
    c.turn("pelvis", (0, 1, 0), -3)
    c.foot("l", (0.085, -0.250, 0.092), 6, (0.1, -1, 0), pitch=-9)
    c.foot("r", (-0.080, 0.315, 0.155), -9, (-0.1, -1, 0), pitch=38, toes=32)
    c.turn("spine_01", (1, 0, 0), 5)
    c.turn("spine_02", (0, 0, 1), -10)
    c.turn("spine_03", (0, 0, 1), -7)
    c.turn("spine_03", (1, 0, 0), 5)
    c.turn("neck_01", (0, 0, 1), 6)
    c.turn("head", (0, 0, 1), 22)
    c.turn("head", (1, 0, 0), -3)
    grip = Vector((-0.285, -0.175, 0.825))
    c.hold("r", grip, (0.15, 0.80, -0.42), (1, 0, 0), (-0.45, 1, 0), 0.0145)
    c.limb("upperarm_l", "lowerarm_l", "hand_l", (0.265, 0.150, 0.835), (0.35, 1, 0))
    c.curl("l", 0.40, 0.3)
    c.gear("SM_Sickle_A", grip, (-0.15, -0.80, 0.42))


def portrait(c):
    """Upright and wary, one hand on the bamboo spear."""
    c.turn("spine_03", (0, 0, 1), 10)
    c.turn("neck_01", (0, 0, 1), -8)
    c.turn("head", (0, 0, 1), -10)
    c.turn("head", (1, 0, 0), 5)
    c.hold("r", (-0.235, -0.26, 1.285), (0.05, 0.03, -1), (0.6, 0.5, 0), (-0.8, 0.35, -1), 0.019)
    c.limb("upperarm_l", "lowerarm_l", "hand_l", (0.29, -0.06, 0.80), (0.5, 0.8, 0))
    c.curl("l", 0.35, 0.2)
    c.gear("SM_BambooSpear_A", (-0.235, -0.26, 1.285), (-0.05, -0.03, 1), (0, -1, 0))
