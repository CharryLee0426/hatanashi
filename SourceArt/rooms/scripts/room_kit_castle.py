"""What the rooms of the castle town tell with one thing each: nineteen lanterns with a picture on each and a word on none, the cloth of kudzu that was dyed black, a tub of water
with the moon in it, rice that ran out of a bale, a stove with a kettle and two bowls turned upside down, the bolt of the middle gate, and what lies at the river in chapter 3.

See build_room_kit.py; the tools are those of room_kit_town.py, room_kit_lime.py and room_kit_village.py. This script paints the paper of the nineteen lanterns and the moon in the
water itself:

  Blender -b --factory-startup --python-exit-code 1 --python SourceArt/rooms/scripts/room_kit_castle.py          writes textures/T_CastleLantern_D.jpg, T_CastleMoon_D.jpg and their _ORM.jpg

The roughness of that paper carries the light behind it, as with the windows of the kit Town: the engine lets a surface glow with roughness squared, so ink stays dark at night."""
import math
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [p for p in (str(ROOT / "SourceArt" / "scripts"), str(Path(__file__).resolve().parent)) if p not in sys.path]
import hata_mesh
from hata_mesh import bamboo, catmull, fbm, grain_uv, lashing, noise, quad_uv, rng, rope, slab, smoothstep, tube, unit
from room_kit_lime import block, crisp, heap, log, lump, moved, ribbon, timber, tub, turned
from room_kit_town import cloth, pail, soil
from room_kit_village import lathe

FULL = 2 * math.pi
TEXTURES = ROOT / "SourceArt" / "rooms" / "textures"
hata_mesh.LAYOUT.update({"CastleLantern": "Linen", "CastleKudzu": "LinenIndigo", "CastleMoon": "Linen", "CastleRice": "MudWall", "CastleBowl": "PlasterAged", "CastleThread": "Rope", "CastleRopeWhite": "Rope",
                         "CastleDye": "Lacquer", "CastlePage": "Linen"})          # kits/castle.materials.json


# Pictures ----------------------------------------------------------------------------------------------------------------
# Every lantern is painted with one brush by a man who cannot write. A picture is a list of strokes: points right and up in decimetres from the middle of the paper, and the breadth of
# the brush in millimetres at the first, the middle and the last of them. "o" closes a stroke and fills it, "." is a dot.
def _arc(cx, cy, rx, ry, a0, a1, n=9):
    t = np.radians(np.linspace(a0, a1, n))
    return [(cx + rx * math.cos(v), cy + ry * math.sin(v)) for v in t]


PICTURES = [
    ("fish", [([(-.95, .05), (-.45, .42), (.15, .40), (.62, .02)], 5, 13, 7), ([(-.95, .05), (-.45, -.34), (.15, -.32), (.62, .02)], 5, 12, 7), ([(.58, .03), (.85, .36), (1.05, .46)], 8, 15, 5), ([(.58, .0), (.85, -.32), (1.05, -.44)], 8, 15, 5),
              ([(-.45, .34), (-.36, .04), (-.44, -.27)], 4, 7, 4), ([(-.12, .28), (-.02, .04), (-.12, -.22)], 3, 5, 3), ([(.16, .26), (.25, .03), (.16, -.20)], 3, 5, 3), ([(-.18, .42), (.02, .66), (.28, .42)], 5, 9, 3), (".", -.68, .12, 13)]),
    ("rabbit", [("o", [(-.62, -.55), (-.74, -.18), (-.45, .20), (.0, .28), (.42, .05), (.62, -.35), (.45, -.62), (-.1, -.66)], 8), ("o", [(.30, .02), (.36, .40), (.62, .46), (.84, .26), (.80, .0), (.55, -.10)], 6),
                ([(.44, .38), (.26, .72), (.16, 1.02)], 9, 17, 5), ([(.58, .42), (.52, .80), (.50, 1.12)], 9, 17, 5), ([(.30, -.60), (.52, -.72), (.76, -.70)], 10, 14, 6), ([(-.72, -.40), (-.88, -.34)], 14, 16, 10)]),
    ("hoe", [([(-.80, -1.02), (-.30, -.14), (.22, .74)], 11, 11, 10), ("o", [(.02, .82), (.34, .92), (.62, .62), (1.02, .02), (.82, -.10), (.60, -.02), (.30, .42), (.12, .62)], 7), ([(-.98, -1.06), (-.5, -1.02), (.5, -1.08)], 4, 5, 3)]),
    ("buffalo", [("o", [(-.92, .05), (-.80, .36), (-.30, .44), (.25, .42), (.48, .20), (.42, -.18), (-.1, -.30), (-.75, -.24)], 8), ("o", [(.42, .34), (.62, .30), (.86, -.02), (.90, -.26), (.72, -.30), (.50, .02)], 7),
                 ([(.52, .34), (.20, .62), (.34, .92)], 10, 13, 4), ([(.68, .28), (1.04, .48), (1.04, .82)], 10, 13, 4), ([(-.74, -.20), (-.76, -.76)], 14, 13, 11), ([(-.42, -.24), (-.40, -.78)], 14, 13, 11), ([(.10, -.24), (.08, -.78)], 14, 13, 11),
                 ([(.34, -.18), (.40, -.76)], 14, 13, 11), ([(-.90, .16), (-1.04, -.12), (-1.0, -.44)], 6, 5, 11)]),
    ("persimmon", [("o", _arc(-.30, -.28, .44, .40, 0, 340), 6), ("o", _arc(.52, -.02, .36, .33, 0, 340), 6), ([(-.30, .12), (-.12, .50), (.42, .74), (.96, .78)], 6, 9, 5), ([(.52, .30), (.48, .72)], 5, 6, 6), ("o", [(-.12, .50), (-.52, .56), (-.82, .84), (-.44, .86)], 5)]),
    ("heron", [("o", [(-.60, .10), (-.30, .32), (.12, .20), (.60, -.18), (.18, -.22), (-.30, -.12)], 7), ([(-.46, .20), (-.62, .52), (-.38, .74), (-.52, 1.0)], 12, 9, 10), ([(-.52, 1.02), (-.98, .92)], 9, 6, 3), ([(-.40, 1.04), (-.14, 1.02)], 5, 4, 2), ([(-.06, -.18), (-.10, -.62), (-.04, -1.04)], 5, 5, 5),
               ([(.10, -.18), (.30, -.50), (.08, -.76)], 5, 5, 4), ([(-.04, -1.04), (-.28, -1.08)], 5, 5, 3)]),
    ("crab", [("o", _arc(0, -.12, .50, .32, 0, 345), 7), ([(-.42, .06), (-.74, .26), (-.70, .56)], 8, 10, 8), ("o", [(-.70, .50), (-.96, .74), (-.72, .98), (-.72, .76), (-.48, .84), (-.52, .56)], 5), ([(.42, .06), (.74, .26), (.70, .56)], 8, 10, 8), ("o", [(.70, .50), (.96, .74), (.72, .98), (.72, .76), (.48, .84), (.52, .56)], 5)]
             + [([(s * .44, -.14 - .14 * k), (s * .80, -.10 - .24 * k), (s * (.98 - .08 * k), -.42 - .22 * k)], 6, 7, 3) for s in (-1, 1) for k in range(3)] + [([(-.14, .16), (-.18, .34)], 5, 5, 9), ([(.14, .16), (.18, .34)], 5, 5, 9)]),
    ("gourd", [("o", _arc(-.02, -.42, .52, .48, 0, 350, 14), 6), ("o", _arc(.02, .30, .30, .30, 0, 350, 12), 6), ([(.02, .56), (.06, .80), (.30, .96)], 9, 8, 5), ([(.30, .94), (.62, .82), (.60, .56), (.84, .46)], 4, 4, 3)]),
    ("radish", [([(-.26, .30), (-.34, -.10), (-.22, -.60), (.10, -1.02)], 7, 9, 4), ([(.28, .30), (.36, -.10), (.28, -.60), (.10, -1.02)], 7, 9, 4), ([(-.28, .30), (.0, .36), (.28, .30)], 6, 8, 6), ([(-.04, .36), (-.40, .70), (-.78, .78)], 12, 20, 5), ([(.0, .36), (.0, .78), (-.10, 1.06)], 12, 20, 5), ([(.06, .36), (.40, .68), (.76, .74)], 12, 20, 5),
                ([(-.28, -.06), (-.12, -.10)], 4, 4, 2), ([(.30, -.30), (.16, -.34)], 4, 4, 2)]),
    ("boat", [("o", [(-1.0, -.34), (-.60, -.72), (.52, -.74), (1.04, -.26), (.50, -.44), (-.52, -.44)], 6), ([(-.02, -.44), (.0, .96)], 9, 9, 7), ([(-.60, .84), (.02, .90), (.62, .82)], 7, 8, 6), ([(-.58, .84), (-.68, .24), (-.52, -.18)], 5, 5, 5), ([(.60, .82), (.66, .24), (.50, -.18)], 5, 5, 5), ([(-.52, -.18), (.0, -.10), (.50, -.18)], 6, 7, 6), ([(-1.0, -.94), (-.4, -.86), (.2, -.96), (.9, -.88)], 4, 5, 3)]),
    ("snail", [([(-.98, -.60), (-.40, -.66), (.40, -.66), (.76, -.44), (.88, -.02)], 7, 20, 14), ([(.10, -.14), (-.04, -.02), (-.24, -.12), (-.20, -.36), (.08, -.44), (.34, -.20), (.24, .20), (-.16, .32), (-.56, .10), (-.62, -.34), (-.40, -.60)], 7, 9, 10), ([(.88, .0), (1.0, .32)], 5, 4, 9), ([(.80, .02), (.74, .36)], 5, 4, 9)]),
    ("hill and moon", [([(-1.05, -.62), (-.62, -.16), (-.22, .42), (.10, -.02), (.46, -.36), (1.05, -.66)], 8, 22, 8), ([(-.42, -.30), (-.16, .02), (.02, -.32)], 5, 9, 4), ("o", _arc(.58, .62, .25, .25, 0, 350, 12), 5), ([(-.96, -.86), (0, -.80), (.96, -.88)], 4, 7, 4)]),
    ("tortoise", [("o", [(-.64, -.30), (-.50, .14), (-.02, .34), (.46, .16), (.62, -.28), (.0, -.42)], 7), ("o", [(.60, -.16), (.80, .10), (1.04, .04), (.96, -.20), (.72, -.28)], 5), ([(-.46, -.36), (-.62, -.62), (-.80, -.62)], 14, 13, 9), ([(.36, -.38), (.46, -.64), (.66, -.64)], 14, 13, 9), ([(-.62, -.28), (-.92, -.36)], 8, 6, 3)]),
    ("bamboo", [([(-.40, -1.05), (-.36, -.42)], 14, 12, 14), ([(-.36, -.34), (-.30, .28)], 14, 12, 14), ([(-.29, .36), (-.22, .98)], 13, 11, 12), ([(-.30, .32), (.12, .52), (.40, .50)], 4, 5, 3), ([(.12, .52), (.52, .76), (.96, .74)], 5, 17, 2), ([(.26, .52), (.66, .42), (.98, .14)], 5, 17, 2), ([(.16, .50), (.34, .16), (.34, -.22)], 5, 16, 2),
                ([(-.34, -.38), (-.68, -.12), (-1.0, -.12)], 5, 15, 2), ([(-.34, -.38), (-.70, -.44), (-.94, -.72)], 5, 15, 2)]),
    ("hat", [("o", [(-.98, -.22), (-.34, .34), (.0, .60), (.34, .34), (.98, -.22), (.0, -.36)], 7), ([(-.46, -.30), (-.34, -.70), (.0, -.96)], 4, 4, 5), ([(.46, -.30), (.34, -.70), (.0, -.96)], 4, 4, 5), ([(.0, -.92), (.10, -1.10)], 6, 7, 4)]),
    ("sickle", [([(-.30, -1.02), (-.16, -.30), (-.04, .34)], 14, 12, 11), ([(-.04, .34), (.40, .66), (.84, .46), (1.02, .04)], 12, 24, 3), ([(-.30, -.86), (-.18, -.90)], 5, 5, 4)]),
    ("ear of rice", [([(-.50, -1.02), (-.34, -.10), (.04, .62), (.52, .72), (.86, .30)], 7, 6, 4)] + [([(x, y), (x + .10, y - .16)], 9, 16, 4) for x, y in ((.12, .68), (.28, .76), (.44, .76), (.58, .70), (.70, .58), (.80, .42), (.88, .24), (.20, .52), (.38, .58), (.52, .50), (.64, .36))]
     + [([(-.38, -.34), (-.76, .20), (-.98, .10)], 5, 14, 2), ([(-.42, -.50), (.06, -.18), (.40, -.42)], 5, 14, 2)]),
    ("duck", [("o", [(-.88, .02), (-.52, -.34), (.12, -.44), (.60, -.22), (.66, .08), (.20, .10), (-.30, .02)], 7), ([(.52, .0), (.44, .30), (.52, .50)], 18, 15, 18), ("o", _arc(.60, .56, .20, .18, 0, 340, 9), 5), ([(.74, .54), (1.02, .46)], 10, 9, 5), ([(-1.0, -.62), (-.4, -.56), (.3, -.64), (1.0, -.56)], 4, 5, 3), ([(-.7, -.84), (0, -.78), (.7, -.86)], 3, 5, 3)]),
    ("spindle", [([(-.86, -.86), (-.10, -.92), (.86, -.86)], 9, 10, 9), ("ring", _arc(-.22, .06, .60, .60, 0, 360, 25), 8), ([(-.22, .06), (-.44, -.86)], 7, 7, 8), ([(-.22, .06), (.04, -.86)], 7, 7, 8), ([(-.78, .06), (.34, .06)], 4, 4, 4), ([(-.22, .62), (-.22, -.50)], 4, 4, 4), ([(-.60, .46), (.18, -.34)], 4, 4, 4), ([(.70, -.84), (.72, -.16)], 8, 8, 5), ([(.62, -.36), (.82, -.36)], 18, 20, 18), ([(.20, .48), (.70, -.24)], 3, 3, 3)]),
]
COLUMNS, ROWS, TALL = 5, 4, 0.36          # squares of the sheet; height of the paper in metres
WIDE = math.pi * 0.155                      # half way round the lantern: a square of the sheet


def _ink(strokes, X, Y, seed):
    """How much ink lies on every point (X, Y in decimetres), 0 to 1: a wet brush, its edge a little ragged and its end running dry."""
    out = np.zeros_like(X)
    P0 = np.stack([X, Y, 0 * X + seed * 3.7], -1)
    rag = 0.010 * noise(P0, 9.0, 3) + 0.006 * noise(P0, 24.0, 5)
    dry = noise(P0 * [1, 3, 1], 16.0, 7)

    def pull(points, breadth, closed=False):
        points = np.asarray(points, float)
        way = catmull(np.vstack([points, points[:1]]) if closed else points, 7) if len(points) > 2 else points[0] + (points[-1] - points[0]) * np.linspace(0, 1, 8)[:, None]
        s = np.linspace(0, 1, len(way))
        r = np.interp(s, (0, 0.5, 1), breadth) / 200.0          # millimetres of breadth to decimetres of radius
        best = np.full(X.shape, 9.0)
        along = np.zeros_like(X)
        for k in range(len(way) - 1):
            a, d = way[k], way[k + 1] - way[k]
            t = np.clip(((X - a[0]) * d[0] + (Y - a[1]) * d[1]) / max(float(d @ d), 1e-9), 0, 1)
            gap = np.hypot(X - a[0] - t * d[0], Y - a[1] - t * d[1]) - (r[k] + (r[k + 1] - r[k]) * t)
            along = np.where(gap < best, (k + t) / (len(way) - 1), along)
            best = np.minimum(best, gap)
        return best, along, way

    for stroke in strokes:
        if stroke[0] == ".":
            gap, along = np.hypot(X - stroke[1], Y - stroke[2]) - stroke[3] / 200.0, 0 * X
        elif stroke[0] in ("o", "ring"):
            gap, along, way = pull(stroke[1], (stroke[2],) * 3, stroke[0] == "o")
            if stroke[0] == "o":                                 # filled, thinner in the middle, where the brush was nearly dry
                inside = np.zeros(X.shape, bool)
                for p, q in zip(way, np.roll(way, -1, 0)):
                    cross = ((p[1] > Y) != (q[1] > Y)) & (X < (q[0] - p[0]) * (Y - p[1]) / (q[1] - p[1] + 1e-12) + p[0])
                    inside ^= cross
                wash = np.where(inside, 0.74 + 0.16 * noise(P0, 2.2, 9) - 0.20 * (dry > 0.42), 0.0)
                out = np.maximum(out, wash)
        else:
            gap, along, _ = pull(stroke[0], stroke[1:4])
        tone = smoothstep(0.014, -0.014, gap + rag)
        tone = tone * (1 - 0.75 * smoothstep(0.62, 1.0, along) * (dry > 0.18))
        out = np.maximum(out, tone * 0.95)
    return np.clip(out, 0, 1)


def paint(folder):
    from room_kit_town import write
    side = 1024
    colour, packed = np.ones((side, side, 3)), np.ones((side, side, 3))
    lines = [round(side * r / ROWS) for r in range(ROWS + 1)]
    marks = [round(side * c / COLUMNS) for c in range(COLUMNS + 1)]
    for n in range(COLUMNS * ROWS):
        c, r = n % COLUMNS, n // COLUMNS
        z0, z1, x0, x1 = lines[r], lines[r + 1], marks[c], marks[c + 1]
        v, u = np.meshgrid((np.arange(z1 - z0) + 0.5) / (z1 - z0), (np.arange(x1 - x0) + 0.5) / (x1 - x0), indexing="ij")
        X, Y = (u - 0.5) * WIDE * 10, (v - 0.5) * TALL * 10
        P = np.stack([X, Y, 0 * X + 11 * n], -1)
        fibre = 0.5 * noise(P * [6, 1.5, 1], 4.0, 3) + 0.5 * noise(P * [1.8, 7, 1], 4.0, 4)
        cloud = fbm(P, 0.8, 4, 6)
        ink = _ink(PICTURES[n][1], X / 1.26, (Y - 0.05) / 1.16, n) if n < len(PICTURES) else 0 * X          # the twentieth is still bare: the one he pastes
        hoop = np.exp(-(np.abs((v * 11) % 1 - 0.5) / 0.085) ** 2)                                                       # the split bamboo shows through
        strip = np.maximum(smoothstep(0.012, 0.007, np.abs(u - 0.27 - 0.01 * noise(P, 0.5, 8))), smoothstep(0.012, 0.007, np.abs(u - 0.80 - 0.01 * noise(P, 0.5, 9))))
        value = 0.82 + 0.035 * fibre + 0.05 * cloud - 0.05 * hoop + 0.03 * strip
        paper = np.stack([value, value * 0.945, value * (0.83 - 0.05 * cloud)], -1)
        black = np.stack([0.085 + 0.02 * fibre, 0.078 + 0.02 * fibre, 0.074 + 0.02 * fibre], -1)
        colour[z0:z1, x0:x1] = paper + (black - paper) * ink[..., None]
        lamp = 0.30 + 0.70 * np.exp(-(((u - 0.5) / 0.55) ** 2 + ((v - 0.36) / 0.50) ** 2) ** 0.9)
        glow = lamp * (1 - 0.30 * hoop) * (1 - 0.22 * strip) * (1 + 0.07 * fibre + 0.09 * cloud) * (1 - 0.97 * ink ** 0.55)
        packed[z0:z1, x0:x1] = np.stack([1 - 0.06 * hoop, np.sqrt(np.clip(glow, 0.0, 1.0)), 0 * u], -1)
    write(folder / "T_CastleLantern_D.jpg", colour, 90)
    write(folder / "T_CastleLantern_ORM.jpg", packed, 90)


MIRROR = 0.080                              # half the width of the piece of water that shows the moon; the moon in it is 0.112 m wide


def paint_moon(folder):
    """The moon as still water shows it: whole, its edge soft, bent a little by a ripple that has nearly run out. The rest of the picture is the water around it, which does not glow."""
    from room_kit_town import write
    side = 256
    v, u = np.meshgrid((np.arange(side) + 0.5) / side * 2 - 1, (np.arange(side) + 0.5) / side * 2 - 1, indexing="ij")
    P = np.stack([u, v, 0 * u], -1)
    ripple = np.sin(v * 17 + 1.4 * noise(P, 1.6, 3) + 0.8 * u)
    x = u + 0.011 * ripple + 0.008 * noise(P * [1, 5, 1], 1.6, 5)
    y = v * 1.03 + 0.012 * np.sin(u * 7 + 1)
    r = np.hypot(x, y) / 0.70
    disc = smoothstep(1.12, 0.80, r)
    seas = sum(np.exp(-(((x / 0.70 - a) / b) ** 2 + ((y / 0.70 - c) / d) ** 2)) for a, c, b, d in ((-0.40, 0.42, 0.34, 0.22), (0.02, 0.36, 0.30, 0.18), (-0.56, 0.02, 0.22, 0.36), (0.44, 0.16, 0.16, 0.24), (-0.34, -0.30, 0.26, 0.20)))
    torn = 1 - 0.40 * smoothstep(0.55, 0.98, ripple) * smoothstep(-0.2, 0.5, noise(P * [1.2, 3, 1], 1.7, 9) + 0.25)
    glow = disc * (1 - 0.48 * np.clip(seas, 0, 1)) * torn
    glow = glow + 0.035 * np.exp(-(r / 1.25) ** 4) * (0.6 + 0.4 * ripple)                                       # its shine on the skin of the water
    glow = np.clip(glow * smoothstep(1.0, 0.82, np.maximum(np.abs(u), np.abs(v))), 0, 1)
    write(folder / "T_CastleMoon_D.jpg", np.ones((side, side, 3)) * 0.35, 90)
    write(folder / "T_CastleMoon_ORM.jpg", np.stack([1 + 0 * u, np.sqrt(glow), 0 * u], -1), 92)


# Lanterns ------------------------------------------------------------------------------------------------------------------
def painted(a, top, n, r=0.155, h=TALL, turn=0.0, key="p"):
    """One lantern, picture n of the sheet in front (-Y) and once more, seen in a mirror, at the back. top: where its handle is tied."""
    top = np.asarray(top, float)
    z = np.linspace(0, 1, 23)
    round_ = 0.0035 * np.abs(np.cos(z * 11 * math.pi))
    shape = r * (0.74 + 0.26 * np.sin(math.pi * np.clip(z * 1.04 - 0.02, 0, 1)) ** 0.55)
    P = np.stack([shape + round_, -0.080 - h + h * z], -1)
    d = np.linspace(-math.pi, math.pi, 25)                       # 0 is the front
    ring = np.stack([np.sin(d + turn), -np.cos(d + turn)], -1)
    R = np.stack(np.broadcast_arrays(P[:, :1] * ring[None, :-1, 0], P[:, :1] * ring[None, :-1, 1], P[:, 1:]), -1) + top
    q = np.degrees(d)
    u = np.where(np.abs(q) <= 90, q / 180, np.sign(q) * (180 - np.abs(q)) / 180) + 0.5
    u = (n % COLUMNS + 0.03 + 0.94 * u) / COLUMNS
    v = (n // COLUMNS + 0.02 + 0.96 * z) / ROWS
    a.loft(R, quad_uv(np.stack(np.broadcast_arrays(u[None], v[:, None]), -1)), "CastleLantern", caps=(False, False), tone=0.5)
    t = np.linspace(0, FULL, 17)
    for k, level in enumerate((-0.080, -0.080 - h)):
        for off in (-0.010, 0.009):
            tube(a, top + np.stack([r * 0.745 * np.cos(t), r * 0.745 * np.sin(t), 0 * t + level + off], -1), 0.0095, "TownWoodDark", (key, n, "ring", k, off), 6, caps=(False, False), tone=0.35)
    disc = top + np.stack([r * 0.74 * np.cos(t[:-1]), r * 0.74 * np.sin(t[:-1]), 0 * t[:-1] - 0.080 - h], -1)
    a.add(np.concatenate([disc, disc + [0, 0, 0.004]]), [tuple(range(16))[::-1], tuple(range(16, 32))], np.tile(disc[:, :2] / 2.0, (2, 1)), "TownWoodDark", tone=0.3)
    arc = np.linspace(0, math.pi, 8)
    tube(a, top + np.stack([r * 0.74 * np.cos(arc), 0 * arc, -0.080 + 0.080 * np.sin(arc)], -1), 0.0045, "TownBamboo", (key, n, "handle"), 5)


def lantern_rack(a):
    """The rack of the man who cannot write: nineteen lanterns, one for each house of his village, on three bars. 3.9 m wide, 2.75 m high, the pictures to -Y."""
    crisp(a, 38)
    g = rng(a.name)
    for s in (-1, 1):
        log(a, (s * 1.88, 0.10, -0.08), (s * 1.86, 0.02, 2.78), 0.040, 0.032, "TownBamboo", ("post", s), sides=(10, 6, 4), seg=0.4, bow=0.004, tone=0.55)
        log(a, (s * 1.88, 0.80, -0.05), (s * 1.86, 0.05, 2.30), 0.030, 0.025, "TownBamboo", ("stay", s), sides=(8, 6, 4), seg=0.4, bow=0.006, tone=0.45)
    n = 0
    for row, (level, count) in enumerate(((2.66, 7), (1.98, 6), (1.30, 6))):
        bamboo(a, (-2.02, 0.0, level), (2.04, 0.0, level), 0.021, 0.018, ("bar", row), node=0.30, sides=(9, 6, 4), mat="TownBamboo", bow=0.0, tone=0.55)
        for s in (-1, 1):
            lashing(a, (s * 1.865, 0.03, level), (0, 0, 1), 0.042, 3, 0.006, ("lash", row, s))
        gap = 0.53 if count == 7 else 0.56
        for k in range(count):
            x = (k - (count - 1) / 2) * gap + (0.10 if row == 1 else -0.08 if row == 2 else 0) + g.uniform(-0.02, 0.02)
            painted(a, (x, -0.012 + g.uniform(-0.01, 0.01), level - 0.018 - g.uniform(0, 0.02)), n, r=g.uniform(0.146, 0.158), turn=g.uniform(-0.30, 0.30), key=("row", row))
            tube(a, [(x, -0.012, level - 0.030), (x, -0.030, level), (x, 0.0, level + 0.026), (x, 0.026, level), (x, -0.004, level - 0.026)], 0.004, "Rope", ("tie", n), 5)
            n += 1
    assert n == 19
    soil(a, 0.2, 0.5)
    for s in (-1, 1):
        a.ucx_beam((s * 1.88, 0.10, 0), (s * 1.86, 0.02, 2.7), 0.06)
    a.ucx_box((0, 0.02, 1.85), (3.9, 0.36, 1.85))


def lantern_work(a):
    """The place where he pastes: a mat, a low bench, a bare lantern on it that has no picture yet, hoops of bamboo, a pot of paste, strips of paper. He sits at +Y and looks to -Y."""
    crisp(a, 40)
    g = rng(a.name)
    x, y = np.meshgrid(np.linspace(-0.95, 0.95, 12), np.linspace(-0.75, 0.85, 10), indexing="ij")
    P = np.stack([x, y, 0.016 + 0.010 * noise(np.stack([x, y, 0 * x], -1), 2.6, 4)], -1)
    slab(a, P, 0.014, np.stack([x, y], -1) / 0.8, "StrawGold", tone=0.45)
    for k in range(2):
        timber(a, (-0.44, -0.44 + 0.20 * k, 0.235), (0.44, -0.44 + 0.20 * k, 0.235), 0.19, 0.026, "TownWood", ("top", k), bevel=0.004, wear=0.002, tone=0.5)
    for s in (-1, 1):
        timber(a, (s * 0.36, -0.34, 0.03), (s * 0.36, -0.34, 0.222), 0.34, 0.030, "TownWoodDark", ("foot", s), up=(1, 0, 0), bevel=0.004, tone=0.4)
    painted(a, (0.02, -0.33, 0.250 + 0.080 + 0.36), 19, key="bare")
    for k in range(5):                                           # hoops that wait
        t = np.linspace(0, FULL, 19)
        r, c, tip = g.uniform(0.11, 0.15), np.array([0.68 + g.uniform(-.05, .05), -0.10 + g.uniform(-.06, .06), 0.040 + 0.010 * k]), g.uniform(-0.06, 0.06)
        tube(a, c + np.stack([r * np.cos(t), r * np.sin(t), tip * np.sin(t) * r * 4 + 0.012], -1), 0.0040, "BambooPale", ("hoop", k), 5, caps=(False, False), tone=0.7)
    lathe(a, [(0.045, 0.250), (0.075, 0.275), (0.080, 0.325), (0.068, 0.330), (0.060, 0.290)], "TownPot", (0.33, -0.22, 0), (14, 9, 6), tone=0.4)
    a.add(np.array([(0.33 + 0.068 * math.cos(q), -0.22 + 0.068 * math.sin(q), 0.318) for q in np.linspace(0, FULL, 14, endpoint=False)]), [tuple(range(14))], np.zeros((14, 2)) + 0.3, "RoomWorksPaper", tone=0.6)
    log(a, (0.33, -0.22, 0.30), (0.42, -0.14, 0.46), 0.005, 0.004, "TownBamboo", "brush", sides=(6, 5, 4), bow=0)
    for k in range(9):                                           # strips of paper, some fell off the bench
        c = np.array([g.uniform(-0.75, 0.75), g.uniform(-0.70, -0.55) if k % 2 else g.uniform(0.0, 0.3), 0.032 + 0.002 * k])
        s = np.linspace(-0.5, 0.5, 6)[:, None]
        w = np.linspace(-0.5, 0.5, 2)[None]
        strip = np.stack(np.broadcast_arrays(s * 0.28, w * 0.085, 0.010 + 0.022 * np.abs(s) ** 2 * g.uniform(0.5, 2.4)), -1) @ turned(g.uniform(0, FULL)).T + c
        slab(a, strip, 0.0012, strip[..., :2] / 0.35, "RoomWorksPaper", tone=0.85)
    a.ucx_box((0, -0.34, 0.13), (0.9, 0.42, 0.26))


# Cloth -------------------------------------------------------------------------------------------------------------------
def kudzu(a):
    """One broad piece of kudzu cloth, new black, still wet. It hangs from the bar of SM_RoomTownDyePoles_A: pivot on the bar. Its left edge is sewn with pale thread, and one
    stitch is missing, on both sides; the side one looks at is -Y. The puddle below it is SM_RoomCastlePuddle_A."""
    g = rng(a.name)
    lines, rear = [], []
    x0, seam = -1.02, 0.98
    for k, wide in enumerate((0.99, 1.01)):
        x = x0 + (0 if k == 0 else 1.00)
        cloth(a, x, x + wide, 0.030, 2.62 - 0.05 * k, "CastleKudzu", ("front", k), 0.46, across=0.045, down=0.11, fold=0.040, waves=1.9, y=-0.055, stains=-0.10, curl=0.03, ripple=0.02, twist=0.0)
        cloth(a, x + 0.004, x + wide - 0.004, 0.030, 1.55 + 0.2 * k, "CastleKudzu", ("back", k), 0.40, across=0.060, down=0.13, fold=0.034, waves=1.7, y=0.055, curl=0.03, twist=0.04)
        t = np.linspace(0, math.pi, 7)
        rear.append(a.V[-1])
        ribbon(a, np.stack([np.stack([0 * t + q, -0.036 * np.cos(t), 0.030 + 0.012 * np.sin(t)], -1) for q in np.linspace(x + 0.002, x + wide - 0.002, 4)]), "CastleKudzu", 0.45)
        lines.append(a.V[-3])
    # stitches down the left edge, found on the cloth itself. The thread goes through: whoever stands behind the cloth sees the same row with the same gap, down to its shorter end on
    # that one and from there on on the back of the long one.
    edge, behind = (sheet[sheet[:, 0] < x0 + 0.075] for sheet in (lines[0], rear[0]))
    short = float(behind[:, 2].min()) + 0.045
    level = np.arange(-0.35, float(edge[:, 2].min()) + 0.05, -0.088)
    skip = len(level) * 5 // 8
    for k, z in enumerate(level):
        if k == skip:
            continue
        for s, sheet in ((-1, edge), (1, behind if z > short else edge)):
            near = sheet[np.argsort(np.abs(sheet[:, 2] - z))[:4]].mean(0)
            c = np.array([near[0] + 0.018, near[1] + s * 0.012, z])
            tube(a, [c + [0, -s * 0.004, 0.026], c + [0, s * 0.004, 0.0], c + [0, -s * 0.004, -0.026]], 0.0062, "CastleRopeWhite", ("stitch", k, s), 5, tone=0.95)
    for k in range(17):                                          # drops at the lower hem and on their way down
        front = lines[k % 2]
        low = front[front[:, 2] < front[:, 2].min() + 0.03]
        p = low[int(g.integers(len(low)))]
        fall = 0.0 if k < 12 else g.uniform(0.10, 0.62)
        r = g.uniform(0.0045, 0.0075)
        lathe(a, [(0.0006, -r * 1.2), (r * 0.85, -r * 0.6), (r, 0), (r * 0.6, r * 1.2), (0.0008, r * (2.8 if not fall else 2.0))], "CastleDye", p + [0, 0, -r * 1.5 - fall], (8, 6, 4), tone=0.4)


def puddle(a):
    """What has run out of the black cloth: a pool of dye, 1.9 m along X, that found a lower place at -Y and filled that too. Pivot on the ground, which should be level there and
    soaked around it (paint "wet")."""
    g = rng(a.name)

    def pool(c, rx, ry, seed, n=132, wild=1.0):
        t = np.linspace(0, FULL, n, endpoint=False)
        way = np.stack([np.cos(t), np.sin(t), 0 * t + seed], -1)
        r = 1 + wild * (0.36 * noise(way, 0.9, 3) + 0.13 * noise(way, 2.3, 5) + 0.035 * noise(way, 6.0, 7))
        out = np.stack([rx * r * np.cos(t), ry * r * np.sin(t)], -1)
        inner = np.minimum(1.0, 0.014 / np.maximum(np.linalg.norm(out, axis=1), 1e-6))[:, None]
        rings = np.stack([np.concatenate([np.asarray(c) + out * (1 - inner * k), np.full((n, 1), h)], 1) for k, h in ((0.0, 0.0), (0.35, 0.0015), (0.8, 0.0024), (2.0, 0.0028))])
        ribbon(a, rings, "CastleDye", 0.4, closed=True, flip=True, lid=True)

    pool((0.02, 0.05), 0.90, 0.42, 1.3)
    pool((0.62, -0.72), 0.26, 0.17, 7.9, 72)
    s = np.linspace(0, 1, 26)[:, None]                             # the run between them, a hand wide where it leaves the pool and two fingers farther down
    way = catmull(np.array([(0.26, -0.22), (0.36, -0.36), (0.33, -0.47), (0.47, -0.56), (0.58, -0.66)]), 6)
    way = np.stack([np.interp(s[:, 0], np.linspace(0, 1, len(way)), way[:, k]) for k in (0, 1)], -1)
    along = np.gradient(way, axis=0)
    side = np.stack([-along[:, 1], along[:, 0]], -1) / np.linalg.norm(along, axis=1)[:, None]
    half = 0.030 + 0.050 * np.exp(-(s / 0.16) ** 2) + 0.045 * np.exp(-((1 - s) / 0.12) ** 2) + 0.010 * noise(np.concatenate([s * 9, 0 * s, 0 * s], 1), 1.0, 11)[:, None]
    across = np.array([-1.0, -0.72, 0.0, 0.72, 1.0])
    P = np.stack([np.concatenate([way + side * half * q, np.full((26, 1), h)], 1) for q, h in zip(across, (0.0, 0.0019, 0.0025, 0.0019, 0.0))], 1)
    ribbon(a, P, "CastleDye", 0.4, flip=(np.cross(P[1, 0] - P[0, 0], P[0, 1] - P[0, 0])[2] < 0))
    for k in range(34):                                          # what splashed when it dripped: many small ones, few large, most of them near the pool
        q, far = g.uniform(0, FULL), 1.12 + abs(g.normal(0, 0.24))
        r = 0.006 + 0.022 * g.random() ** 3
        c = np.array([0.02 + 0.95 * far * math.cos(q), 0.05 + 0.50 * far * math.sin(q), 0.0])
        lathe(a, [(r, -0.001), (r * 0.82, 0.0014), (r * 0.35, 0.0020)], "CastleDye", c, (12, 8, 5), tone=0.4)


# Water -------------------------------------------------------------------------------------------------------------------
def moon_tub(a):
    """The tub against fire, open and full to the brim, its lid leaning at its side: the moon lies in it, bent by one ripple. 0.95 m wide, 0.93 m high."""
    crisp(a, 38)
    g = rng(a.name)
    for s in (-1, 1):
        timber(a, (s * 0.24, -0.46, 0.05), (s * 0.24, 0.46, 0.05), 0.11, 0.10, "TownWood", ("bearer", s), bevel=0.012, seg=0.3, tone=0.4)
    tub(a, (0, 0, 0.10), 0.40, 0.455, 0.82, "tub", staves=22, mat="TownWoodDark", hoops=(0.12, 0.45, 0.82), floor=0.05, thick=0.030, hoop="TownBamboo")
    t = np.linspace(0, FULL, 25)[:-1]
    level = 0.865
    ring = np.stack([0.430 * np.cos(t), 0.430 * np.sin(t), 0 * t + level], -1)
    a.add(ring, [tuple(range(24))], ring[:, :2], "RoomStillWater", tone=0.4)
    corner = np.array([(-1, -1), (1, -1), (1, 1), (-1, 1)], float)                  # the moon on it: a picture, T_CastleMoon, whose edge is the water itself
    a.add(np.concatenate([corner * MIRROR + [0.05, -0.02], np.full((4, 1), level + 0.0015)], 1), [(0, 1, 2, 3)], corner / 2 + 0.5, "CastleMoon", tone=0.5)
    before = len(a.V)                                            # the lid, off
    for k, y in enumerate((-0.36, -0.235, -0.11, 0.015, 0.14, 0.265, 0.37)):
        l = math.sqrt(max(0.47 ** 2 - (abs(y) + 0.05) ** 2, 0.02))
        timber(a, (-l, y, 0), (l, y, 0), 0.122, 0.024, "TownWood", ("lid", k), bevel=0.004, wear=0.002, seg=0.4, tone=g.uniform(0.4, 0.7))
    for s in (-1, 1):
        timber(a, (s * 0.20, -0.38, 0.026), (s * 0.20, 0.38, 0.026), 0.045, 0.028, "TownWoodDark", ("batten", s), bevel=0.004, seg=0.4, tone=0.4)
    moved(a, before, turned(0.0, 0.0, 0.0) @ np.array([[0, 0, -1.0], [1.0, 0, 0], [0, -1.0, 0]]) @ turned(0, 0, 0), (0, 0, 0))
    moved(a, before, turned(0.35, 0.20), (-0.60, 0.10, 0.475))
    pail(a, (0.62, 0.30, 0.0), "pail", 0.150, 0.215, turned(0.9))
    soil(a, 0.25, 0.55)
    a.ucx_beam((0, 0, 0), (0, 0, 0.95), 0.47)


# Rice --------------------------------------------------------------------------------------------------------------------
def rice(a):
    """White rice that ran out of a torn bale at the foot of a wall: a heap, a hand high and 1 m across, whose foot dissolves into loose grains, and what the feet of the porters
    spread. The bale is at +Y."""
    crisp(a, 60)
    g = rng(a.name)
    at, rx, ry = (0.0, 0.10), 0.36, 0.29
    top = heap(a, (*at, 0), rx, ry, 0.27, "CastleRice", "heap", rings=16, spokes=44, sharp=1.25, tone=0.75)
    a.uv[-1] = np.asarray(a.uv[-1]) * 5.0                       # the gravel of the picture becomes as fine as grain
    foot = lambda q: brim(top, at, rx, ry, q)
    # Grains: some lie on the heap, most of them where it ends, so that no line shows, and the rest wherever feet carried them, more of them to the yard than under the store.
    parts = []
    for count, near, spread, along in ((2600, 0.0, 0.0, 1.0), (7600, 0.98, 0.13, 1.0), (1500, 1.30, 0.62, 1.35)):
        q = g.uniform(0, FULL, count)
        r = np.sqrt(g.random(count)) * 0.98 if spread == 0 else near + g.normal(0, spread, count) * np.where(g.random(count) < 0.5, 1.0, 0.45)
        r = np.maximum(np.abs(r), 0.02) * foot(q)
        parts.append(np.stack([at[0] + r * np.cos(q) * along, at[1] + r * np.sin(q) - (0.10 if along > 1 else 0.0)], -1))
    P = np.concatenate(parts)
    n = len(P)
    P = np.concatenate([P, (np.maximum(top(P[:, 0], P[:, 1]), 0.0) + 0.0018)[:, None]], 1)
    way, long_, wide = g.uniform(0, FULL, n), g.uniform(0.0050, 0.0074, n), g.uniform(0.0021, 0.0030, n)
    ax, side = np.stack([np.cos(way), np.sin(way), g.uniform(-.3, .3, n)], -1), np.stack([-np.sin(way), np.cos(way), 0 * way], -1)
    up = np.array([0, 0, 1.0])
    V = np.stack([P - ax * long_[:, None], P + ax * long_[:, None], P + side * wide[:, None], P - side * wide[:, None], P + up * 0.0034], 1).reshape(-1, 3)
    F = np.array([(0, 3, 4), (3, 1, 4), (1, 2, 4), (2, 0, 4)])
    faces = (np.arange(n)[:, None, None] * 5 + F).reshape(-1, 3)
    a.add(V, faces, np.tile([(0.3, 0.3), (0.32, 0.3), (0.32, 0.32)], (len(faces), 1)), "CastleRice", tone=np.repeat(g.uniform(0.6, 1.0, n), 5))


def brim(height, at, rx, ry, q):
    """How far from its middle a heap meets the ground, for every direction q."""
    r = np.linspace(0.2, 1.5, 66)[:, None] * max(rx, ry)
    z = height(at[0] + r * np.cos(q)[None], at[1] + r * np.sin(q)[None])
    return r[np.argmax(z < 0.004, axis=0), 0]


def rice_hall(a):
    """An open store of the lord's rice for the roof SM_RoomTownRoof_B: 6 m of bales between dark posts, end to end and up to the beam. On the right somebody has begun to take them
    away, and behind the first row stands a second one. Pivot: middle of the front on the ground, as SM_RoomTownHouse_B, the bales to -Y."""
    from room_kit_town import bale, planks, upright, wall_at
    crisp(a, 40)
    g = rng(a.name)
    half, deep, eave = 2.96, 4.60, 2.30
    for x in (-half, 0.0, half):
        upright(a, x, 0.0, eave, ("post", x), mat="TownWoodDark")
    timber(a, (-half - 0.10, 0, eave - 0.06), (half + 0.10, 0, eave - 0.06), 0.13, 0.19, "TownWoodDark", "beam", bevel=0.010, wear=0.004, seg=0.4, tone=0.4)
    timber(a, (-half, 0.02, 0.09), (half, 0.02, 0.09), 0.14, 0.16, "TownWood", "sill", bevel=0.012, wear=0.006, seg=0.4, tone=0.4)
    for s in (-1, 1):
        x = s * half
        out, back = wall_at((x + s * 0.03, 0 if s > 0 else deep, 0), (0, s, 0), (s, 0, 0)), wall_at((x - s * 0.03, deep if s > 0 else 0, 0), (0, -s, 0), (-s, 0, 0))
        for place, key in ((out, "out"), (back, "in")):
            planks(a, place, 0.0, deep, 0.05, eave, "TownWoodDark", (key, s), wide=(0.18, 0.30), thick=0.022, tone=(0.25, 0.55))
        ridge, top = 2.26, eave + 0.98
        for off in (0.028, -0.028):
            V = np.array([(x + off, -0.02, eave), (x + off, deep, eave), (x + off, ridge, top)])
            face = (0, 1, 2) if off > 0 else (0, 2, 1)
            a.add(V, [face], grain_uv("TownWoodDark", V[:, 1], (V[:, 2] - eave) * 0.18 - 0.09, (a.name, s, off))[list(face)], "TownWoodDark", tone=0.35)
    planks(a, wall_at((half, deep, 0), (-1, 0, 0), (0, -1, 0)), 0.0, 2 * half, 0.05, eave, "TownWoodDark", "back", wide=(0.18, 0.30), thick=0.022, tone=(0.2, 0.4))
    for y in (0.35, 0.95, 1.40, 2.0):                               # bearers under the bales
        timber(a, (-half + 0.08, y, 0.06), (half - 0.08, y, 0.06), 0.12, 0.12, "TownWood", ("bearer", y), bevel=0.010, seg=0.5, tone=0.35)
    wide, high = 0.437, 0.345
    count = 13
    first = [6, 6, 6, 6, 6, 6, 6, 5, 4, 4, 2, 1, 0]                 # how many lie in each stack of the first row
    for row, y in enumerate((0.47, 1.28)):
        for k in range(count):
            x = -half + 0.36 + wide * k + g.uniform(-.012, .012)
            for level in range(first[k] if row == 0 else 6):
                if row == 1 and level < first[k] - 1:
                    continue                                             # nobody can see those
                bale(a, (row, k, level), (x, y + g.uniform(-.035, .035) + 0.02 * level * (row == 0), 0.125 + high * level), 1.571 + g.uniform(-.06, .06), blades_too=row == 0)
    bale(a, "down", (2.10, -0.52, 0.0), 0.35)
    soil(a, 0.25, 0.55)
    a.ucx_box((0, 1.0, 1.2), (2 * half + 0.1, 1.9, 2.4))
    a.ucx_box((2.10, -0.52, 0.19), (0.76, 0.42, 0.38), turned(0.35))


# Tea ---------------------------------------------------------------------------------------------------------------------
def bowl_down(a, at, r, h, key, mat="CastleBowl"):
    """A bowl turned upside down: nobody drinks from it now."""
    lathe(a, [(r, 0.0), (r * 1.01, 0.006), (r * 0.93, h * 0.45), (r * 0.66, h * 0.80), (r * 0.42, h * 0.90), (r * 0.42, h), (r * 0.36, h), (r * 0.34, h * 0.93), (0.002, h * 0.93)], mat, at, (24, 14, 8), caps=(True, False), tone=rng(a.name, key).uniform(0.35, 0.7))


def tea_stove(a, shelf=True):
    """The stove of a tea house: a hearth of clay with a kettle over the fire, and beside it a shelf of two boards with two bowls turned upside down. 2.3 m along X, the mouth of the
    fire to -Y at (-0.45, -0.45). The fire is a light of the room at (-0.45, -0.42, 0.22), the bowls are at (0.62, -0.10) and (0.90, -0.02), 0.78 m high."""
    from room_kit_lime import _throat, shade
    crisp(a, 40)
    g = rng(a.name)
    before = len(a.V)
    R, H, W, M = 0.46, 0.62, 0.32, 0.30
    t, z = np.linspace(0, FULL, 49), np.linspace(-0.06, H, 11)
    T, Q = np.meshgrid(t, z, indexing="ij")
    out = R * (1.05 - 0.09 * np.clip(Q / H, 0, 1) ** 1.5)
    P = np.stack([out * np.cos(T), out * np.sin(T), Q], -1)
    P[..., :2] *= (1 + 0.035 * fbm(P, 2.4, 3, 4) + 0.010 * noise(P, 9.0, 7))[..., None]
    hole = lambda C: ~((C[:, 1] < 0) & (np.abs(C[:, 0]) < W / 2 + 0.02) & (C[:, 2] < M + 0.02))
    ribbon(a, P, "RoomWorksDaub", tone=np.clip(0.60 + 0.3 * fbm(P, 3.0, 2, 9), 0, 1), keep=hole)
    shade(a, before, lambda V: 1 - 0.85 * smoothstep(0.32, 0.04, np.hypot(V[:, 0] * 0.8, (V[:, 1] + R) * 0.8)) * smoothstep(0.12, 0.38, V[:, 2]) - 0.35 * smoothstep(H - 0.10, H, V[:, 2]))
    rim = np.stack([np.stack([r * np.cos(t), r * np.sin(t), np.full_like(t, h) + 0.006 * noise(np.stack([np.cos(t), np.sin(t), 0 * t], -1), 3.0, 2)], -1) for r, h in ((R * 0.955, H - 0.005), (R * 0.82, H + 0.025), (0.19, H + 0.022), (0.175, H - 0.10))], 1)
    ribbon(a, rim, "RoomWorksDaub", tone=0.25)
    y = -R * 1.0
    for s in (-1, 1):
        block(a, (s * (W / 2 + 0.045), y + 0.05, M / 2 - 0.02), (0.12, 0.22, M + 0.04), "LimeRockBurnt", ("jamb", s), 6, tone=0.35)
    block(a, (0.0, y + 0.04, M + 0.05), (W + 0.24, 0.22, 0.11), "LimeRockBurnt", "lintel", 7, tone=0.25, matrix=turned(0.02, 0.02))
    _throat(a, y + 0.02, y + 0.50, W, M, "fire")
    for k in range(3):                                           # split wood, pushed in little by little
        log(a, (-0.06 + 0.06 * k, y + 0.12, 0.07 + 0.02 * k), (-0.16 + 0.17 * k, y - 0.42 - 0.06 * k, 0.030), 0.026, 0.030, "WoodCharred" if k == 1 else "TownWood", ("wood", k), sides=(7, 5, 4), bow=0.01, tone=0.5)
    # the kettle: iron, a spout to the shelf, a handle
    k0 = np.array([0, 0, H + 0.03])
    lathe(a, [(0.10, 0.0), (0.165, 0.012), (0.192, 0.06), (0.196, 0.10), (0.172, 0.155), (0.105, 0.190), (0.088, 0.192), (0.088, 0.200)], "RoomIronPot", k0, (30, 18, 10), caps=(True, True), tone=0.45)
    lathe(a, [(0.094, 0.200), (0.090, 0.212), (0.040, 0.226), (0.012, 0.228), (0.012, 0.240), (0.021, 0.250), (0.014, 0.262), (0.002, 0.264)], "RoomIronPot", k0, (20, 12, 8), tone=0.4)
    tube(a, k0 + catmull(np.array([(0.165, 0, 0.075), (0.225, 0, 0.110), (0.250, 0, 0.165), (0.285, 0, 0.180)]), 4), np.linspace(0.030, 0.015, 13), "RoomIronPot", "spout", 9, tone=0.45)
    arc = np.linspace(0.18, math.pi - 0.18, 13)
    tube(a, k0 + np.stack([0.150 * np.cos(arc), 0 * arc, 0.150 + 0.190 * np.sin(arc)], -1), 0.0085, "RoomIronPot", "handle", 7, tone=0.5)
    moved(a, before, turned(0.06), (-0.45, 0, 0))
    if not shelf:
        return
    # the shelf
    for s in (0, 1):
        x = 0.30 + 0.78 * s
        for f in (-0.20, 0.20):
            timber(a, (x, f, 0.0), (x, f, 0.745), 0.055, 0.055, "TownWood", ("leg", s, f), bevel=0.006, seg=0.3, tone=0.45)
        timber(a, (x, -0.20, 0.30), (x, 0.20, 0.30), 0.040, 0.030, "TownWood", ("tie", s), bevel=0.004, seg=0.3, tone=0.4)
    for k in range(2):
        timber(a, (0.16, -0.125 + 0.25 * k, 0.762), (1.22, -0.125 + 0.25 * k, 0.762), 0.245, 0.030, "TownWood", ("board", k), bevel=0.005, wear=0.003, tone=0.55 + 0.1 * k)
        timber(a, (0.24, -0.11 + 0.22 * k, 0.330), (1.14, -0.11 + 0.22 * k, 0.330), 0.215, 0.024, "TownWood", ("low", k), bevel=0.005, wear=0.003, tone=0.45)
    a_cloth = np.stack(np.meshgrid(np.linspace(0.46, 1.05, 10), np.linspace(-0.205, 0.10, 6), indexing="ij"), -1)
    P = np.concatenate([a_cloth, 0.7795 + 0.004 * np.abs(noise(np.concatenate([a_cloth, a_cloth[..., :1] * 0], -1), 9.0, 3))[..., None]], -1)
    slab(a, P, 0.003, a_cloth / 0.35, "TownCloth", tone=0.55)
    bowl_down(a, (0.62, -0.09, 0.783), 0.066, 0.072, "one")
    bowl_down(a, (0.86, -0.05, 0.783), 0.062, 0.078, "two")
    lathe(a, [(0.06, 0.345), (0.10, 0.39), (0.105, 0.50), (0.07, 0.56), (0.062, 0.585)], "TownPot", (0.50, 0, 0), (18, 12, 8), tone=0.4)
    lathe(a, [(0.066, 0.585), (0.064, 0.600), (0.002, 0.604)], "TownWoodDark", (0.50, 0, 0), (14, 9, 6), tone=0.5)
    for k in range(3):
        bowl_down(a, (0.84, 0.02, 0.346 + 0.026 * k), 0.064, 0.070, ("pile", k))
    pail(a, (0.72, 0.52, 0.0), "pail", 0.150, 0.230, turned(0.4))
    for k in range(9):                                           # wood for the evening
        log(a, (-1.10 + 0.075 * (k % 5) + 0.035 * (k // 5), -0.30, 0.035 + 0.062 * (k // 5)), (-1.09 + 0.075 * (k % 5) + 0.035 * (k // 5), 0.18 + g.uniform(-.05, .05), 0.035 + 0.062 * (k // 5)), 0.033, 0.030, "TownWood", ("pile", k), sides=(7, 5, 4), bow=0.01, tone=g.uniform(0.3, 0.7))
    a.ucx_beam((-0.45, 0, 0), (-0.45, 0, 0.66), 0.45)
    a.ucx_box((0.69, 0, 0.39), (1.08, 0.50, 0.78))


# Gate --------------------------------------------------------------------------------------------------------------------
def bolt(a):
    """The bolt of the middle gate as somebody put it down on the ground inside: a beam of oak, 3.0 m along X, grey from hands, with a rope at each end to lift it."""
    crisp(a, 40)
    timber(a, (-1.50, 0, 0.083), (1.50, 0, 0.083), 0.155, 0.165, "TownWoodNew", "beam", bevel=0.014, wear=0.007, bow=0.002, seg=0.25, tone=0.42)
    for x in (-0.98, -0.40, 0.42, 1.02):                         # worn bright where the irons held it
        timber(a, (x - 0.055, 0, 0.0838), (x + 0.055, 0, 0.0838), 0.158, 0.168, "TownWoodNew", ("worn", x), bevel=0.014, wear=0.002, bow=0, seg=0.1, tone=0.72)
    for x in (-1.36, 1.36):
        t = np.linspace(0, FULL, 15)
        tube(a, np.stack([x + 0.012 * np.sin(3 * t), 0.094 * np.cos(t), 0.088 + 0.098 * np.sin(t)], -1), 0.010, "Rope", ("wind", x), 6, uv_rope=True, caps=(False, False))
        rope(a, [(x, -0.09, 0.12), (x + 0.03, -0.17, 0.05), (x + 0.10, -0.22, 0.013), (x + 0.02, -0.29, 0.012), (x - 0.07, -0.20, 0.014), (x, -0.095, 0.07)], 0.010, ("hand", x))
    a.ucx_box((0, 0, 0.083), (3.0, 0.16, 0.166))


def stove(a):
    """The hearth of the tea house without its shelf: for a kitchen in a house. Kettle over the fire, 0.95 m across; the fire is at (-0.45, -0.42, 0.22) as in the other."""
    tea_stove(a, False)


def irons(mirror):
    """The two irons on the inner side of one leaf in which the bolt lies when the gate is shut: empty. In the frame of SM_RoomTownGateLeaf_B or _C."""
    def make(a):
        crisp(a, 40)
        for k, x in enumerate((0.42, 1.10)):
            x = -x if mirror else x
            timber(a, (x, 0.062, 0.95), (x, 0.062, 1.47), 0.105, 0.014, "IronForged", ("plate", k), up=(0, 1, 0), bevel=0.003, wear=0.001, seg=0.2, tone=0.45)
            timber(a, (x, 0.06, 1.085), (x, 0.355, 1.085), 0.080, 0.020, "IronForged", ("arm", k), bevel=0.003, wear=0.001, seg=0.2, tone=0.5)
            timber(a, (x, 0.350, 1.076), (x, 0.362, 1.315), 0.080, 0.018, "IronForged", ("hook", k), up=(0, 1, 0), bevel=0.003, wear=0.001, seg=0.2, tone=0.5)
            timber(a, (x, 0.10, 0.99), (x, 0.31, 1.078), 0.040, 0.022, "IronForged", ("stay", k), bevel=0.003, wear=0.001, seg=0.2, tone=0.45)
    return make


# River -------------------------------------------------------------------------------------------------------------------
def boat_half(a):
    """The boat of the ferry in chapter 3, half built, in the frame of SM_FerryBoat_A (assets_environment.ferry_boat, whose lines these are): the new strakes go round both sides, two
    high; three of the frames stand up bare above them, the foredeck has its beams and two of its boards, and a mast step waits for nobody knows what."""
    crisp(a, 40)
    n = a.pick(34, 16, 8)
    u = np.linspace(-0.985, 0.80, n)
    bow, stern = np.clip(u, 0, 1), np.clip(-u, 0, 1)
    top = 0.66 * (1 - bow ** 3.2) * (1 - 0.30 * stern ** 3) + 0.045 * bow ** 3
    rail = 0.47 + 0.36 * bow ** 2.4 + 0.10 * stern ** 2.5
    x = 3.3 * u + 0.18 * bow ** 3
    for s in (-1, 1):
        for k, (low, high, lean) in enumerate(((0.012, 0.118, 0.018), (0.112, 0.214, 0.034), (0.208, 0.292, 0.046))):
            m = n if k < 2 else (n * 2 // 3 if s > 0 else n // 3)          # the third one has just been begun
            low_edge = np.stack([x, s * (top + 0.020 + 0.012 * k), rail + low], -1)[:m]
            high_edge = np.stack([x + 0.01, s * (top + 0.020 + 0.012 * k + lean), rail + high], -1)[:m]
            v = np.linspace(0, 1, a.pick(4, 2, 2))[None, :, None]
            G = low_edge[:, None] * (1 - v) + high_edge[:, None] * v if s > 0 else high_edge[:, None] * (1 - v) + low_edge[:, None] * v
            slab(a, G, 0.024, grain_uv("WoodPale", x[:m, None], (v[..., 0] - 0.5) * 0.11, (a.name, s, k)), "WoodPale", tone=0.62 + 0.09 * k)
        for k in range(8):
            cx = -2.6 + 0.66 * k
            w, z = float(np.interp(cx, 3.3 * u, top)), float(np.interp(cx, 3.3 * u, rail))
            tall = 0.52 if k in (2, 3, 4) else 0.27
            timber(a, (cx + 0.05, s * (w * 0.80), 0.16), (cx + 0.05, s * (w - 0.012), z + 0.10), 0.050, 0.042, "WoodPale", ("knee", s, k), up=(1, 0, 0), bevel=0.005, wear=0.002, tone=0.7)
            timber(a, (cx + 0.05, s * (w - 0.012), z + 0.08), (cx + 0.05, s * (w + 0.030), z + tall), 0.046, 0.040, "WoodPale", ("top", s, k), up=(1, 0, 0), bevel=0.005, wear=0.002, tone=0.74)
    for k, cx in enumerate((1.35, 1.80, 2.25, 2.66)):            # beams of the foredeck, and two boards on them
        w, z = float(np.interp(cx, 3.3 * u, top)) + 0.02, float(np.interp(cx, 3.3 * u, rail)) + 0.17
        timber(a, (cx, -w, z), (cx, w, z), 0.055, 0.050, "WoodPale", ("beam", k), bevel=0.005, wear=0.002, tone=0.7)
    z0, z1 = float(np.interp(1.30, 3.3 * u, rail)) + 0.215, float(np.interp(2.72, 3.3 * u, rail)) + 0.215
    for k, y in enumerate((-0.30, -0.085)):
        timber(a, (1.24, y, z0), (2.74, y * 0.72, z1), 0.205, 0.026, "WoodPale", ("deck", k), bevel=0.003, wear=0.001, tone=0.82 - 0.08 * k)
    timber(a, (0.42, -0.62, 0.60), (0.42, 0.62, 0.60), 0.22, 0.060, "WoodPale", "bank", bevel=0.006, wear=0.002, tone=0.8)
    timber(a, (0.15, 0, 0.12), (0.70, 0, 0.12), 0.20, 0.10, "WoodPale", "step", bevel=0.008, wear=0.003, tone=0.75)
    for s, k in ((1, 1), (1, 3), (-1, 5)):                       # clamps where he works at the moment
        cx = -2.6 + 0.66 * k + 0.24
        w, z = float(np.interp(cx, 3.3 * u, top)), float(np.interp(cx, 3.3 * u, rail)) + 0.32
        for off in (-0.02, 0.112):
            timber(a, (cx, s * (w + 0.03 + off), z - 0.20), (cx, s * (w + 0.036 + off), z + 0.03), 0.045, 0.026, "WoodGrey", ("cheek", s, k, off), up=(1, 0, 0), bevel=0.004, wear=0.002)
        timber(a, (cx, s * (w - 0.03), z), (cx, s * (w + 0.19), z), 0.030, 0.030, "WoodGrey", ("pin", s, k), bevel=0.004, wear=0.002)


def red_thread(a):
    """What the river brought in chapter 3: a red thread, tied round a flat stone and run on over the pebbles to the next. 1.6 m along X, pivot on the ground."""
    crisp(a, 50)
    g = rng(a.name)
    from hata_mesh import rock
    rock(a, (-0.52, 0.02, 0.07), (0.34, 0.26, 0.20), "Stone", "one", (9, 6, 3), 9, 0.03, tone=0.35)
    rock(a, (0.50, -0.06, 0.05), (0.26, 0.22, 0.15), "Stone", "two", (9, 6, 3), 9, 0.03, 0.8, tone=0.45)
    t = np.linspace(0, FULL, 21)
    for k in range(5):
        tube(a, np.stack([-0.52 + (0.0065 * k - 0.013) + 0.018 * np.sin(t), 0.02 + 0.140 * np.cos(t), 0.075 + 0.108 * np.sin(t)], -1), 0.0030, "CastleThread", ("wind", k), 6, caps=(False, False), tone=0.6)
    way = np.array([(-0.52, 0.0, 0.186), (-0.40, -0.07, 0.165), (-0.30, -0.12, 0.05), (-0.12, -0.16, 0.012), (0.05, -0.05, 0.014), (0.02, 0.08, 0.016), (-0.09, 0.05, 0.018), (0.04, -0.10, 0.020), (0.22, -0.14, 0.014), (0.38, -0.10, 0.06), (0.48, -0.05, 0.132), (0.60, 0.0, 0.10), (0.72, 0.10, 0.014), (0.86, 0.08, 0.012)])
    rope(a, way, 0.0030, "run", "CastleThread", tone=0.6)
    for k in range(5):
        q = g.uniform(0, FULL)
        rock(a, (g.uniform(-0.3, 0.3), g.uniform(0.12, 0.26) * (1 if k % 2 else -1), 0.02), (0.10, 0.08, 0.06), "Stone", ("pebble", k), (5, 4, 3), 7, 0.03, q, tone=g.uniform(0.3, 0.6))


def white_rope(a):
    """The white rope with which those who changed sides bound their heads: a dozen of them, washed ashore in one tangle on a driftwood pole. 1.9 m along X, pivot on the ground."""
    crisp(a, 50)
    g = rng(a.name)
    log(a, (-0.95, 0.03, 0.055), (0.92, -0.06, 0.085), 0.050, 0.034, "WoodGrey", "drift", sides=(10, 7, 5), bow=0.03, rough=0.006, tone=0.65)
    for k in range(11):
        x, r = -0.55 + 0.105 * k + g.uniform(-.03, .03), g.uniform(0.085, 0.125)
        t = np.linspace(0, FULL, 17)
        hang = np.stack([x + 0.03 * np.sin(2 * t + k), r * 0.9 * np.cos(t), 0.075 + np.maximum(r * np.sin(t) * 0.75, -0.062 + 0.006 * np.sin(3 * t + k))], -1)
        tube(a, hang, 0.0105, "CastleRopeWhite", ("loop", k), 7, caps=(False, False), uv_rope=True, tone=0.75)
        out, side = g.uniform(0.18, 0.42), (1 if k % 2 else -1)
        end = np.array([(x, side * r * 0.85, 0.055), (x + g.uniform(-.08, .08), side * (r + out * 0.35), 0.016), (x + g.uniform(-.16, .16), side * (r + out * 0.7), 0.014), (x + g.uniform(-.22, .22), side * (r + out), 0.013)])
        rope(a, end, 0.0105, ("end", k), "CastleRopeWhite", tone=0.75)


def rinse(a):
    """Dyed cloth washed out in the stream: four lengths tied to a bamboo pole between two stakes, and the current draws them out and lets them snake. 6 m along X, the pole at
    the pivot on the water, the current towards +X. The black one still bleeds."""
    g = rng(a.name)
    bamboo(a, (0.0, -1.32, 0.085), (0.02, 1.34, 0.075), 0.026, 0.022, "pole", node=0.32, sides=(9, 7, 5), mat="TownBamboo", bow=0.01, tone=0.55)
    for k, y in enumerate((-1.12, 1.10)):
        log(a, (0.035, y, -0.95), (-0.03, y + 0.03 * (1 - 2 * k), 0.34), 0.036, 0.028, "WoodGrey", ("stake", k), sides=(9, 7, 5), bow=0.01, rough=0.005, tone=0.45)
        lashing(a, (0.0, y, 0.08), (0, 1, 0), 0.034, 4, 0.006, ("tie", k), cross=(0, 0, 1))
    for k, (y, long, wide, mat) in enumerate(((-0.80, 5.3, 0.37, "TownIndigoMid"), (-0.28, 6.1, 0.38, "CastleKudzu"), (0.27, 4.7, 0.36, "TownCloth"), (0.79, 5.7, 0.37, "TownIndigo"))):
        u = np.linspace(0, long, int(long / 0.075) + 1)
        v = np.linspace(-0.5, 0.5, 9)
        U, V = np.meshgrid(u, v, indexing="ij")
        phase, far = g.uniform(0, 6.28), U / long
        drift = far ** 0.8 * (0.17 * np.sin(1.55 * U - phase) + 0.07 * np.sin(3.3 * U + 2 * phase) + 0.10 * noise(np.stack([U * 0.5, 0 * U + k, 0 * U], -1), 1.0, 3))
        narrow = 1 - 0.42 * smoothstep(0.15, 0.9, noise(np.stack([U * 0.8, 0 * U + 5 * k, 0 * U], -1), 1.0, 9) + 0.25) * smoothstep(0.2, 1.2, U)          # here and there it folds together
        X = 0.028 + U * 0.985 + 0.05 * V * np.sin(2.1 * U + phase) * far
        Y = y + drift + V * wide * narrow
        pleat = 0.020 * np.sin(V * 21 * (1.4 - narrow) + 1.1 * U + phase) * (0.35 + 1.6 * (1 - narrow))
        wave = 0.022 * np.sin(4.4 * U - phase + 1.5 * V) + 0.013 * np.sin(9.1 * U + 2 * phase - 2.2 * V) + 0.015 * noise(np.stack([U, V, 0 * U + k], -1), 2.4, 4)
        Z = 0.012 + (wave + pleat) * smoothstep(0.0, 0.5, U) + 0.085 * smoothstep(0.42, 0.0, U) - 0.085 * smoothstep(0.72, 1.0, far) ** 1.4          # it rises to the pole, and its end sinks
        light = 0.42 + 0.20 * fbm(np.stack([X, Y, 0 * X], -1), 1.6, 3, 4) + 4.0 * np.clip(wave + pleat, -0.05, 0.05) - 0.16 * smoothstep(0.6, 1.0, far)
        uv = np.stack([V * wide, U], -1) / hata_mesh.TILES[hata_mesh.layout(mat)] + g.random(2)
        ribbon(a, np.stack([X, Y, Z], -1), mat, np.clip(light, 0.05, 1), uv=uv)
        t = np.linspace(0, math.pi * 1.15, 9)                     # its end goes round the pole
        ribbon(a, np.stack([np.stack([0.030 * np.cos(q + 0.1) * np.ones(9), y + v * wide, 0.085 + 0.030 * np.sin(q + 0.1) * np.ones(9)], -1) for q in t]), mat, 0.45, flip=True)


KIT = {
    "SM_RoomCastleLanterns_A": (lantern_rack, "middle of the ground below it, the pictures to -Y; lights of the room at (-1.1, -0.35, 2.2), (1.1, -0.35, 2.2) and (0, -0.35, 1.2)"),
    "SM_RoomCastleLanternWork_A": (lantern_work, "centre on the ground; he sits at (0, 0.25) and looks to -Y"),
    "SM_RoomCastleKudzu_A": (kudzu, "middle of the bar of SM_RoomTownDyePoles_A (3.386 m above its pivot), seen from -Y"),
    "SM_RoomCastlePuddle_A": (puddle, "centre on the ground, along X"),
    "SM_RoomCastleMoonTub_A": (moon_tub, "centre on the ground"),
    "SM_RoomCastleRice_A": (rice, "centre on the ground, the torn bale at +Y"),
    "SM_RoomCastleTeaStove_A": (tea_stove, "centre on the ground, mouth of the fire to -Y at (-0.45, -0.45)"),
    "SM_RoomCastleStove_A": (stove, "centre of the tea stove: the kettle at (-0.45, 0), mouth of the fire to -Y at (-0.45, -0.45)"),
    "SM_RoomCastleBolt_A": (bolt, "middle of the beam on the ground, along X"),
    "SM_RoomCastleIrons_A": (irons(False), "pivot and frame of SM_RoomTownGateLeaf_B"),
    "SM_RoomCastleIrons_B": (irons(True), "pivot and frame of SM_RoomTownGateLeaf_C"),
    "SM_RoomCastleRiceHall_A": (rice_hall, "middle of the front on the ground, the bales to -Y; under SM_RoomTownRoof_B, 6 m wide"),
    "SM_RoomCastleBoatHalf_A": (boat_half, "pivot and frame of SM_FerryBoat_A: put it where the boat is"),
    "SM_RoomCastleThread_A": (red_thread, "centre on the ground"),
    "SM_RoomCastleRope_A": (white_rope, "centre on the ground"),
    "SM_RoomCastleRinse_A": (rinse, "middle of the pole on the water, the current towards +X"),
}


if __name__ == "__main__":
    paint(TEXTURES)
    paint_moon(TEXTURES)
