"""Draws the characters that are written by hand and puts them into Content/Data/story/strokes.json.

  python3 SourceUi/scripts/build_strokes.py                draws them; the writings in the file (texts, what is said) stay as they are
  python3 SourceUi/scripts/build_strokes.py --look x.png   paints them as well, to look at them

Drawn by eye from how a brush is moved: order and joints are those of the regular script, the hand is that of a farmer who writes his name
for the first time. No font, scan or model book was traced. ARCHITECTURE.md 12.4 has the format, STORY.md 11 what must stay crooked:
the last line of 吉 does not close the mouth, and 朔 leans, because a dying hand leads it.

A point is x, y, width, all in shares of the square. The brush is a belly with its tip towards the upper left, like the one that the
game draws with (HataUiInk.cpp): that is why the beginning of a stroke has its corner without any point for it.
"""
import json
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image

FILE = Path(__file__).resolve().parents[2] / "Content/Data/story/strokes.json"


# ---- How a brush goes -------------------------------------------------------------------------------------------------------------------

def bow(a, b, t, bend):
    """The point at t on the way from a to b, bent aside; bend is a share of the length, positive to the left hand of the way."""
    dx, dy = b[0] - a[0], b[1] - a[1]
    lift = 4.0 * t * (1.0 - t) * bend
    return a[0] + dx * t + dy * lift, a[1] + dy * t - dx * lift


def across(a, b, w, bend=0.03, end=1.14, waist=0.70):
    """横: set down, pull thin and a little upwards, press at the end and close."""
    long = math.hypot(b[0] - a[0], b[1] - a[1])
    near = min(0.15, 0.055 / long)                         # how far the press at both ends reaches, in the measure of the square
    shape = [(0.0, 0.90), (near, 0.96), (near * 2.4, 0.82), (0.44, waist), (0.62, waist * 1.02), (1.0 - near * 2.5, 0.80), (1.0 - near * 1.2, 0.98), (1.0 - near * 0.35, end)]
    points = [(*bow(a, b, t, bend), w * k) for t, k in shape]
    return points + [(b[0], b[1] + w * 0.14, w * end * 0.80)]


def down(a, b, w, bend=0.0, needle=False, end=1.00):
    """竖: the head leans, the waist is lean, and it ends in a drop or in a needle."""
    if needle:
        shape = [(0.0, 0.92), (0.06, 1.06), (0.16, 0.96), (0.34, 0.84), (0.52, 0.86), (0.68, 0.88), (0.80, 0.72), (0.90, 0.46), (0.96, 0.24), (1.0, 0.08)]
    else:
        shape = [(0.0, 0.92), (0.10, 1.06), (0.24, 0.94), (0.44, 0.82), (0.66, 0.82), (0.84, 0.92), (0.95, end), (1.0, end * 0.94)]
    return [(*bow(a, b, t, bend), w * k) for t, k in shape]


def sweep(a, b, w, bend=0.12, late=0.0):
    """撇: heavy at the shoulder, then it runs out. late: it stays upright for so long before it leaves."""
    shape = [(0.0, 0.94), (0.07, 1.08), (0.18, 1.02), (0.34, 0.96), (0.50, 0.90), (0.64, 0.76), (0.77, 0.56), (0.88, 0.35), (0.95, 0.20), (1.0, 0.09)]
    return [(*bow(a, b, t ** (1.0 + late), bend), w * k) for t, k in shape]


def drop(a, b, w, bend=0.10):
    """点: the tip first, then the belly."""
    shape = [(0.0, 0.16), (0.22, 0.48), (0.46, 0.86), (0.70, 1.16), (0.90, 1.26), (1.0, 1.10)]
    return [(*bow(a, b, t, bend), w * k) for t, k in shape]


def corner(a, turn, b, w, bend=0.03, lean=0.0, tail=1.00):
    """横折: across, a shoulder, and down in one pull."""
    first = across(a, turn, w * 0.92, bend)[:6]
    long = math.hypot(b[0] - turn[0], b[1] - turn[1])
    shoulder = [(turn[0] - w * 0.40, turn[1] - w * 0.10, w * 0.92), (turn[0] + w * 0.02, turn[1] + w * 0.10, w * 1.16)]
    fall = [(0.16 if long > 0.3 else 0.24, 1.04), (0.38, 0.94), (0.58, 0.92), (0.80, 1.00), (1.0, tail)]
    return first + shoulder + [(*bow(turn, b, t, lean), w * k) for t, k in fall]


def hook(at, to, w):
    """钩: settle without pressing, and leave in one movement that thins out from the full breadth. A press here would be a ball with a needle in it."""
    turn = (at[0] - w * 0.10, at[1] + w * 0.16)
    away = lambda t, k: (turn[0] + (to[0] - turn[0]) * t, turn[1] + (to[1] - turn[1]) * t, w * k)
    return [(*turn, w * 1.00), away(0.22, 0.90), away(0.46, 0.66), away(0.72, 0.36), away(1.0, 0.07)]


# ---- The characters --------------------------------------------------------------------------------------------------------------------

def kudzu():
    w = 0.058
    return [
        across((0.115, 0.212), (0.892, 0.168), w * 1.02, 0.020),
        down((0.338, 0.082), (0.386, 0.272), w * 0.98, 0.02),
        down((0.668, 0.056), (0.600, 0.250), w * 1.02, -0.03),
        down((0.302, 0.322), (0.334, 0.556), w * 0.90, 0.02),
        corner((0.318, 0.338), (0.690, 0.306), (0.655, 0.540), w * 0.94, 0.015, -0.03),
        across((0.352, 0.432), (0.632, 0.412), w * 0.62, 0.02, 1.15, 0.80),
        across((0.352, 0.524), (0.632, 0.504), w * 0.66, 0.02, 1.15, 0.80),
        sweep((0.322, 0.556), (0.098, 0.812), w * 1.00, 0.08),
        corner((0.268, 0.672), (0.818, 0.618), (0.742, 0.905), w * 1.02, 0.015, -0.05, 1.02) + hook((0.742, 0.905), (0.624, 0.862), w * 1.04),
        sweep((0.508, 0.672), (0.352, 0.838), w * 0.84, 0.10),
        drop((0.482, 0.722), (0.604, 0.806), w * 0.92, 0.10),
        down((0.262, 0.744), (0.296, 0.892), w * 0.80, 0.03)[:6] + [(0.306, 0.914, w * 0.98), (0.372, 0.916, w * 0.74), (0.450, 0.907, w * 0.64), (0.530, 0.897, w * 0.72), (0.592, 0.888, w * 0.98), (0.612, 0.892, w * 0.86)],
    ]


def leaf():
    w = 0.074
    return [
        down((0.082, 0.342), (0.140, 0.672), w * 0.94, 0.03),
        corner((0.104, 0.366), (0.352, 0.316), (0.312, 0.636), w * 0.98, 0.02, -0.04),
        across((0.150, 0.612), (0.318, 0.590), w * 0.72, 0.02, 1.10, 0.82),
        across((0.436, 0.474), (0.934, 0.420), w * 1.02, 0.022),
        down((0.676, 0.072), (0.684, 0.944), w * 1.10, 0.004, True),
    ]


def left():
    w = 0.078
    return [
        across((0.112, 0.318), (0.880, 0.258), w * 1.00, 0.022),
        sweep((0.462, 0.062), (0.076, 0.852), w * 1.10, 0.115, 0.05),
        across((0.398, 0.570), (0.806, 0.540), w * 0.86, 0.02, 1.14),
        down((0.596, 0.568), (0.588, 0.850), w * 0.92, 0.0)[:7],
        across((0.246, 0.886), (0.936, 0.842), w * 1.06, 0.022, 1.20),
    ]


def fortune():
    """The lowest line is too short on purpose: the mouth stays open."""
    w = 0.076
    return [
        across((0.106, 0.238), (0.894, 0.180), w * 1.02, 0.022),
        down((0.494, 0.058), (0.496, 0.424), w * 1.02, 0.0),
        across((0.246, 0.456), (0.752, 0.420), w * 0.90, 0.02, 1.16),
        down((0.262, 0.592), (0.316, 0.916), w * 1.00, 0.03),
        corner((0.286, 0.618), (0.736, 0.566), (0.690, 0.896), w * 1.04, 0.018, -0.04),
        across((0.330, 0.852), (0.560, 0.838), w * 0.74, 0.02, 1.16, 0.80),
    ]


def new_moon():
    """Everything leans to the right and slides down, and the moon stands lower than the rest. It shakes a little, where hers shakes."""
    w = 0.080
    strokes = [
        drop((0.196, 0.082), (0.262, 0.186), w * 0.96, 0.12),
        sweep((0.466, 0.066), (0.316, 0.216), w * 0.78, 0.08),
        across((0.086, 0.230), (0.508, 0.276), w * 0.92, 0.012, 1.18, 0.78),
        down((0.112, 0.318), (0.098, 0.462), w * 0.80, 0.02)[:5] + [(0.100, 0.470, w * 0.98), (0.160, 0.482, w * 0.74), (0.236, 0.490, w * 0.68), (0.312, 0.499, w * 0.80), (0.370, 0.508, w * 1.02), (0.388, 0.516, w * 0.90)],
        down((0.424, 0.352), (0.372, 0.556), w * 0.78, -0.03),
        sweep((0.286, 0.262), (0.030, 0.778), w * 0.98, 0.110),
        sweep((0.590, 0.200), (0.352, 0.912), w * 1.02, 0.100),
        corner((0.592, 0.234), (0.876, 0.262), (0.776, 0.930), w * 1.06, 0.010, -0.02, 1.02) + hook((0.776, 0.930), (0.618, 0.868), w * 1.08),
        across((0.566, 0.440), (0.826, 0.466), w * 0.72, 0.015, 1.06, 0.84),
        # Her strength ends here. The one above it goes right across; this one lifts off half way, and a third of the moon stays open.
        [(0.510, 0.640, w * 0.66), (0.538, 0.642, w * 0.70), (0.566, 0.647, w * 0.62), (0.592, 0.653, w * 0.50), (0.616, 0.659, w * 0.36), (0.638, 0.665, w * 0.21), (0.658, 0.670, w * 0.07)],
    ]
    shaken = []
    for s, stroke in enumerate(strokes):
        shaken.append([(0.030 + 0.945 * x + 0.0026 * math.sin(i * 2.3 + s * 1.7), 0.018 + 0.945 * y + 0.0030 * math.sin(i * 1.9 + s * 2.6 + 1.0), width * 0.96) for i, (x, y, width) in enumerate(stroke)])
    return shaken


CHARACTERS = {"葛": kudzu, "叶": leaf, "左": left, "吉": fortune, "朔": new_moon}
COUNTS = {"葛": 12, "叶": 5, "左": 5, "吉": 6, "朔": 10}


def tidy(stroke):
    """Rounded as the file has it, and without points that lie on each other."""
    out = []
    for x, y, w in stroke:
        point = (round(x, 3), round(y, 3), round(min(max(w, 0.005), 0.16), 3))
        if out and math.hypot(point[0] - out[-1][0], point[1] - out[-1][1]) < 0.007:
            out[-1] = (*out[-1][:2], max(out[-1][2], point[2]))
            continue
        out.append(point)
    return out


# ---- Looking at them ---------------------------------------------------------------------------------------------------------------------

def curve(points, step=0.006):
    """The way of the brush through the points, as the game goes it (Catmull-Rom; the width is straight between two points)."""
    p = np.array(points, float)
    out = []
    for i in range(len(p) - 1):
        a, b, c, d = p[i - 1] if i else 2 * p[0] - p[1], p[i], p[i + 1], p[i + 2] if i + 2 < len(p) else 2 * p[-1] - p[-2]
        n = max(1, int(np.ceil(np.hypot(*(c - b)[:2]) / step)))
        for k in range(n + (i == len(p) - 2)):
            u = k / n
            q = 0.5 * (2 * b + (c - a) * u + (2 * a - 5 * b + 4 * c - d) * u * u + (3 * b - a - 3 * c + d) * u ** 3)
            out.append((q[0], q[1], b[2] + (c[2] - b[2]) * u))
    return out


def paint(strokes, size=512, tip=1.50, blunt=0.13):
    axis = (np.arange(size) + 0.5) / size
    xx, yy = np.meshgrid(axis, axis)
    deep = np.full((size, size), -1.0)
    lean = math.sqrt(1.0 - ((1.0 - blunt) / tip) ** 2)
    for stroke in strokes:
        for x, y, w in curve(stroke):
            r = w / 2
            reach = int(r * 2.6 * size) + 3
            cx, cy = int(x * size), int(y * size)
            part = (slice(max(0, cy - reach), cy + reach), slice(max(0, cx - reach), cx + reach))
            px, py = xx[part] - x, yy[part] - y
            v, u = -(px + py) * math.sqrt(0.5), np.abs(px - py) * math.sqrt(0.5)      # v: towards the tip, u: aside
            b, long = (1.0 - blunt) / tip, tip * r
            k = -b * u + lean * v
            away = np.where(k < 0, np.hypot(u, v) - r, np.where(k > lean * long, np.hypot(u, v - long) - r * blunt, u * lean + v * b - r))
            deep[part] = np.maximum(deep[part], -away * size)
    return np.clip(deep + 0.5, 0, 1)


def look(characters, path):
    sheets = [np.dstack([paper * (1 - ink) + black * ink for paper, black in ((0.90, 0.08), (0.86, 0.07), (0.76, 0.065))]) for ink in (paint(c["strokes"]) for c in characters)]
    Image.fromarray((np.hstack(sheets) * 255).astype(np.uint8)).save(path)


def main():
    book = json.loads(FILE.read_text(encoding="utf-8"))
    drawn = []
    for name, draw in CHARACTERS.items():
        strokes = [tidy(stroke) for stroke in draw()]
        assert len(strokes) == COUNTS[name], name
        assert all(0.02 <= x <= 0.98 and 0.02 <= y <= 0.98 for stroke in strokes for x, y, _ in stroke), name
        drawn.append({"char": name, "strokes": strokes})
    others = [c for c in book["characters"] if c["char"] not in CHARACTERS]
    lines = []
    for one in drawn + others:
        rows = ",\n".join("      [" + ",".join("[%s]" % ", ".join("%g" % v for v in point) for point in stroke) + "]" for stroke in one["strokes"])
        lines.append('    {"char": "%s", "strokes": [\n%s\n    ]}' % (one["char"], rows))
    writings = []
    for one in book["writings"]:
        head = ", ".join(f'"{key}": {json.dumps(value, ensure_ascii=False)}' for key, value in one.items() if key != "said")
        said = ",\n".join("      " + json.dumps(line, ensure_ascii=False) for line in one.get("said", []))
        writings.append("    {%s, \"said\": [%s]}" % (head, "\n" + said + "\n    " if said else ""))
    text = '{\n  "version": 1,\n  "characters": [\n%s\n  ],\n  "writings": [\n%s\n  ]\n}\n' % (",\n".join(lines), ",\n".join(writings))
    assert json.loads(text)["writings"] == book["writings"]
    FILE.write_text(text, encoding="utf-8")
    print("HATA_STROKES", " ".join(f"{c['char']} {len(c['strokes'])}" for c in drawn))
    if "--look" in sys.argv:
        look(drawn, sys.argv[sys.argv.index("--look") + 1])


if __name__ == "__main__":
    main()
