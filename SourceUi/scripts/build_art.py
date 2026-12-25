"""Paints every interface texture from numbers alone and writes it to SourceUi/textures.

  python3 SourceUi/scripts/build_art.py [name ...]      all textures, or only those whose name contains one of the words

Original work: no photograph, scan, brush pack or real crest is used. The only outside input is the brush font, for the logo
and the seals. The result is the same on every run. T_Ui* files become textures of the same name through Tools/Editor/import_ui.py.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from ink import Icon, blur, cut, line_noise, mix, noise, rng, save, save_mask, smooth, stroke_field, union

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "textures"
BRUSH = str(ROOT / "fonts/FF_HataBrush.ttf")
SERIF = str(ROOT / "fonts/FF_HataSerifBold.otf")
INK = np.array([0.085, 0.075, 0.070])
PAPER = np.array([0.885, 0.842, 0.745])


# --- Surfaces --------------------------------------------------------------------------------------------------------------

def paper_field(shape, name):
    """Washi: cloudy pulp, long fibres and a few dark specks. Returns a brightness factor around 1."""
    h, w = shape
    cloud = noise(shape, name + "cloud", 2.2, low=2) - 0.5
    grain = noise(shape, name + "grain", 0.2) - 0.5
    generator = rng(name + "fibre")
    sheet = Image.new("L", (w, h), 0)
    pen = ImageDraw.Draw(sheet)
    for _ in range(int(h * w / 5200)):
        x, y = generator.random() * w, generator.random() * h
        angle, bend, length = generator.random() * 6.283, generator.normal() * 0.05, generator.integers(6, 26)
        points = [(x, y)]
        for _ in range(length):
            angle += bend
            points.append((points[-1][0] + np.cos(angle) * 5, points[-1][1] + np.sin(angle) * 5))
        for ox in (-w, 0, w):
            for oy in (-h, 0, h):
                pen.line([(px + ox, py + oy) for px, py in points], fill=int(generator.integers(40, 130)))
    fibres = blur(np.asarray(sheet, dtype=np.float32) / 255.0, 0.8, wrap=True)
    specks = smooth(0.90, 0.97, noise(shape, name + "speck", 0.9, low=20)) * 0.10
    return 1.0 + cloud * 0.12 + grain * 0.045 + fibres * 0.09 - specks


def paper():
    field = paper_field((1024, 1024), "paper")
    save(OUT / "T_UiPaper.png", PAPER * field[..., None])


def lacquer():
    """Old roiro lacquer: near black with a red undercoat that shows where hands have rubbed."""
    shape = (1024, 1024)
    cloud = noise(shape, "lacquer", 2.4, low=2)
    rub = smooth(0.62, 0.95, noise(shape, "rub", 1.9, (1.0, 2.0), low=3))
    scratch = smooth(0.80, 0.98, noise(shape, "scratch", 0.7, (24.0, 1.0), low=10)) * 0.5
    base = np.array([0.060, 0.042, 0.038]) * (0.75 + cloud[..., None] * 0.5)
    red = np.array([0.215, 0.048, 0.032])
    save(OUT / "T_UiLacquer.png", mix(base, red, (rub * 0.42)[..., None]) + scratch[..., None] * 0.016)


def deckle(shape, name, margin, depth):
    """Alpha of a sheet with hand-torn edges."""
    h, w = shape
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    sides = []
    for index, (count, distance, along) in enumerate(((w, yy, xx), (w, h - 1 - yy, xx), (h, xx, yy), (h, w - 1 - xx, yy))):
        profile = line_noise(count, f"{name}{index}", 1.5, 3) * depth
        sides.append(distance - margin - profile[along.astype(int)])
    edge = np.minimum.reduce(sides)
    return edge, np.clip(edge + 0.5, 0.0, 1.0)


def sheet(file, shape, name, margin=16, depth=1.7, age=0.17):
    """A single sheet of paper with a soft shadow, darker towards the edge."""
    edge, alpha = deckle(shape, name, margin, depth)
    field = paper_field(shape, name)
    burn = np.exp(-np.maximum(edge, 0.0) / 46.0) * (0.55 + noise(shape, name + "burn", 1.8, low=3)) * age
    rim = np.exp(-np.maximum(edge, 0.0) / 1.6) * 0.10
    colour = PAPER * (field * (1.0 - burn - rim))[..., None]
    colour = mix(colour, colour * np.array([1.0, 0.93, 0.80]), np.clip(burn * 2.6, 0, 1)[..., None])
    shadow = blur(np.roll(alpha, 5, axis=0), 6.0) * 0.55
    total = alpha + shadow * (1.0 - alpha)
    save(OUT / file, colour * (alpha / np.maximum(total, 1e-4))[..., None], total)


def tag():
    """A wooden tag with cut corners and a hole for the cord, as hung up for every road one may take. Planed cypress: pale enough for burnt letters
    to be read on it, also on a tag that hangs in the shade because another one is chosen (HataUiChoice.cpp, at least 4.5 to 1)."""
    h, w = 1024, 512
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    margin, corner = 18.0, 78.0
    left, right, top, bottom = xx - margin, w - 1 - margin - xx, yy - margin, h - 1 - margin - yy
    slope = np.minimum((left + top - corner), (right + top - corner)) * 0.7071
    wobble = line_noise(h, "tag", 1.6, 3)[yy.astype(int)] * 0.8
    edge = np.minimum.reduce([left + wobble, right - wobble, top, bottom, slope])
    hole = np.hypot(xx - w / 2, yy - 92.0) - 17.0
    inside = np.minimum(edge, hole)
    alpha = np.clip(inside + 0.5, 0, 1)
    # Growth rings of a flat-sawn board: contour lines of a stretched, slowly bending height field.
    bend = (noise((h, w), "bend", 2.6, (6.0, 1.0), low=1) - 0.5) * 2.2
    arch = ((xx - w * 0.46) / w) ** 2 * 5.0 + (yy / h - 0.4) * 0.5 + bend
    rings = 0.5 + 0.5 * np.sin(arch * 62.0)
    pores = noise((h, w), "pores", 0.5, (26.0, 1.0), low=6)
    tone = 0.80 + 0.13 * rings ** 2.0 + 0.24 * (pores - 0.5) + 0.20 * (noise((h, w), "stain", 2.3, low=2) - 0.5)
    tone *= 1.0 - 0.42 * np.exp(-np.maximum(inside, 0) / 15.0)
    light = np.exp(-np.maximum(edge, 0) / 3.0) * (0.22 * (top < bottom) - 0.08)
    colour = np.array([0.80, 0.605, 0.415]) * (tone + light)[..., None]
    shadow = blur(np.roll(alpha, 7, axis=0), 8.0) * 0.6
    total = alpha + shadow * (1.0 - alpha)
    save(OUT / "T_UiTag.png", colour * (alpha / np.maximum(total, 1e-4))[..., None], total)


# --- Ink -------------------------------------------------------------------------------------------------------------------

def strokes():
    h, w = 160, 1024
    wave = line_noise(9, "strokewave", 2.0) * 3.0
    points = [(46 + i * (w - 92) / 8, h / 2 + wave[i]) for i in range(9)]
    save_mask(OUT / "T_UiStroke.png", stroke_field((h, w), points, [44, 54, 57, 56, 54, 52, 50, 46, 34], "stroke", 0.62))
    h = 48
    points = [(20 + i * (w - 40) / 8, h / 2 + wave[8 - i] * 0.7) for i in range(9)]
    save_mask(OUT / "T_UiLine.png", stroke_field((h, w), points, [3, 6, 5.5, 4.6, 4.2, 4.0, 3.8, 3.0, 1.2], "line", 0.35))


def bar():
    """Fill of every bar: solid, with bristle marks along it, so that it reads as one pull of a wide brush."""
    h, w = 64, 1024
    marks = noise((h, w), "bar", 1.0, (1.0, 18.0), low=2)
    edge = np.minimum(np.mgrid[0:h, 0:w][0], h - 1 - np.mgrid[0:h, 0:w][0]).astype(np.float32)
    save(OUT / "T_UiBar.png", np.clip(0.80 + (marks - 0.5) * 0.55 + smooth(20, 4, edge) * -0.10, 0, 1))


def wash():
    """A pool of diluted ink: grainy inside, with the darker rim that forms while it dries."""
    h, w = 512, 1024
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    x, y = (xx - w / 2) / (w / 2), (yy - h / 2) / (h / 2)
    wobble = (noise((h, w), "washedge", 2.0, (1.0, 1.0), low=2) - 0.5) * 0.62
    distance = 1.0 - (np.abs(x) ** 3.4 + np.abs(y) ** 2.4) ** (1 / 2.8) + wobble * 0.42
    body = smooth(0.06, 0.34, distance)
    rim = np.exp(-((distance - 0.15) / 0.045) ** 2) * 0.16
    grain = 0.90 + (noise((h, w), "washgrain", 1.3, low=4) - 0.5) * 0.30
    save_mask(OUT / "T_UiWash.png", np.clip(body * grain + rim * body, 0, 1))


def band():
    """The strip under the dialogue: opaque below, with a brushed upper edge."""
    h, w = 512, 2048
    yy = np.mgrid[0:h, 0:w][0].astype(np.float32) / h
    top = noise((h, w), "bandtop", 1.7, (1.0, 7.0), low=1) - 0.5
    hair = noise((h, w), "bandhair", 0.9, (1.0, 26.0), low=4) - 0.5
    save_mask(OUT / "T_UiBand.png", smooth(0.10, 0.52, yy + top * 0.20 + hair * 0.26 * smooth(0.6, 0.1, yy)))


def ring():
    """One turn of the brush, open where it began."""
    size = 768
    angles = np.radians(np.linspace(-118, 226, 72))
    points = [(size / 2 + np.cos(a) * size * 0.385, size / 2 + np.sin(a) * size * 0.385) for a in angles]
    save_mask(OUT / "T_UiRing.png", stroke_field((size, size), points, [16, 30, 34, 33, 30, 27, 24, 20, 12], "ring", 0.80))


def vignette():
    h, w = 512, 512
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    x, y = (xx + 0.5) / w * 2 - 1, (yy + 0.5) / h * 2 - 1
    r = (np.abs(x) ** 2.6 + np.abs(y) ** 2.6) ** (1 / 2.6)
    save_mask(OUT / "T_UiVignette.png", np.clip(smooth(0.52, 1.18, r + (noise((h, w), "vignette", 2.0, low=2) - 0.5) * 0.16), 0, 1))


# --- The page he writes on (HataUiWriting.cpp) ------------------------------------------------------------------------------

def desk():
    """A low desk of dark boards, seen from above, with the ink stone on its right. The lamp is not in it: the game lays the dark over it."""
    h, w = 1024, 2048
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    grain = noise((h, w), "deskgrain", 0.8, (1.0, 34.0), low=6) - 0.5
    pores = smooth(0.62, 0.86, noise((h, w), "deskpores", 0.35, (1.0, 60.0), low=20))
    stain = noise((h, w), "deskstain", 2.4, low=2) - 0.5
    bend = (noise((h, w), "deskbend", 2.6, (1.0, 7.0), low=1) - 0.5) * 1.5
    rings = 0.5 + 0.5 * np.sin((yy / h * 3.4 + bend) * 34.0)
    tone = 0.92 + 0.20 * rings ** 2 + 0.55 * grain + 0.42 * stain - 0.26 * pores
    # Two joints between three boards, worn round.
    for joint in (h * 0.302, h * 0.742):
        line = joint + line_noise(w, f"desk{joint:.0f}", 2.4, 2)[None, :] * 0.9
        tone *= 1.0 - 0.80 * np.exp(-((yy - line) / 1.9) ** 2) - 0.28 * np.exp(-np.abs(yy - line) / 9.0)
        tone += 0.10 * np.exp(-((yy - line - 4.0) / 2.2) ** 2)
    colour = np.array([0.205, 0.122, 0.074]) * np.clip(tone, 0.05, 2)[..., None]
    # The ink stone: slate with rounded corners, a flat to rub on and a well at its upper end, where the ink stands and shines.
    cx, cy, hx, hy = 1662.0, 452.0, 118.0, 186.0
    box = lambda ax, ay, bx, by, r: np.hypot(np.maximum(np.abs(xx - ax) - bx + r, 0), np.maximum(np.abs(yy - ay) - by + r, 0)) + np.minimum(np.maximum(np.abs(xx - ax) - bx + r, np.abs(yy - ay) - by + r), 0) - r
    wobble = (noise((h, w), "stoneedge", 1.8, low=6) - 0.5) * 5.0
    stone, bed = box(cx, cy, hx, hy, 26.0) + wobble, box(cx, cy + 6, hx - 22, hy - 26, 34.0) + wobble * 0.6
    shadow = blur(np.clip(0.5 - box(cx + 20, cy + 22, hx, hy, 26.0) / 4.0, 0, 1), 15.0) * 0.80
    colour *= (1.0 - shadow)[..., None]
    slate = 0.105 + 0.05 * (noise((h, w), "slate", 1.2, low=5) - 0.5) + 0.05 * smooth(0.0, -10.0, stone) * smooth(-24.0, -10.0, stone) * smooth(0.5, -0.5, (xx - cx + yy - cy) / 260.0)
    slate = slate * np.where(bed < 0, 0.72 + 0.20 * smooth(-30.0, 0.0, bed), 1.0) + 0.05 * np.exp(-((bed - 1.5) / 2.0) ** 2) * smooth(-0.4, 0.6, (xx - cx + yy - cy) / 260.0)
    well = np.hypot((xx - cx) / (hx - 34), (yy - (cy - hy * 0.52)) / (hy * 0.36)) - 1.0 + (noise((h, w), "well", 2.0, low=3) - 0.5) * 0.10
    wet = smooth(0.02, -0.03, well)
    shine = np.exp(-(((xx - cx + 34) / 30.0) ** 2 + ((yy - cy + hy * 0.62) / 7.0) ** 2)) * 0.55 + np.exp(-((well + 0.06) / 0.035) ** 2) * 0.10 * smooth(0.3, -0.3, (xx - cx + yy - cy + hy * 0.5) / 160.0)
    rubbed = smooth(0.45, 0.75, noise((h, w), "rubbed", 1.6, low=4)) * smooth(0.0, 0.5, well) * (bed < -4) * 0.5
    slate = mix(slate * (1.0 - rubbed), 0.020, wet) + shine * wet
    colour = mix(colour, slate[..., None] * np.array([1.0, 0.97, 0.94]), np.clip(0.5 - stone, 0, 1)[..., None])
    save(OUT / "T_UiDesk.png", np.clip(colour, 0, 1))


def crease():
    """A fold in paper that was pressed flat again: a dark flank, a light one, and fibres broken along the ridge. Lies along x."""
    h, w = 64, 1024
    yy = np.mgrid[0:h, 0:w][0].astype(np.float32) - h / 2 + 0.5
    line = line_noise(w, "crease", 2.2, 2)[None, :] * 0.7
    force = 0.72 + 0.28 * np.clip(line_noise(w, "creaseforce", 1.9, 2)[None, :], -1.6, 1.6) / 1.6
    d = yy - line
    dark = np.exp(-((d + 3.2) / 4.4) ** 2) * 0.62 + np.exp(-np.abs(d + 5.0) / 11.0) * 0.20
    light = np.exp(-((d - 2.4) / 2.6) ** 2) * 0.80
    broken = np.exp(-(d / 1.1) ** 2) * smooth(0.55, 0.85, noise((h, w), "creasebroken", 0.8, (1.0, 6.0), low=8)) * 0.5
    fade = smooth(-h / 2, -h / 2 + 12, yy) * smooth(h / 2, h / 2 - 12, yy)
    dark, light = (dark + broken) * force * fade, light * force * fade
    alpha = np.clip(dark + light, 0, 1)
    tone = light / np.maximum(dark + light, 1e-3)
    save(OUT / "T_UiCrease.png", np.array([0.23, 0.15, 0.09]) * (1.0 - tone)[..., None] + np.array([1.0, 0.97, 0.88]) * tone[..., None], alpha)


def fold():
    """A fold in cloth that has lain rolled up: a soft valley beside a soft ridge, strongest somewhere in the middle, gone at both ends. Along x."""
    h, w = 96, 1024
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    along = xx / (w - 1)
    line = line_noise(w, "fold", 2.6, 1)[None, :] * 5.0 + 9.0 * np.sin(along * 2.6 - 0.4)
    force = smooth(0.0, 0.34, along) * smooth(1.0, 0.52, along) * (0.80 + 0.20 * np.clip(line_noise(w, "foldforce", 2.0, 2)[None, :], -1, 1))
    d = yy - h / 2 + 0.5 - line + 3.0
    wide = 0.75 + 0.45 * force
    dark = np.exp(-((d + 4.5) / (6.5 * wide)) ** 2) * 0.60 + np.exp(-np.abs(d + 5.0) / 13.0) * 0.18
    light = np.exp(-((d - 4.0) / (5.0 * wide)) ** 2) * 0.55
    fade = smooth(0, 14, yy) * smooth(h - 1, h - 15, yy)
    dark, light = dark * force * fade, light * force * fade
    tone = light / np.maximum(dark + light, 1e-3)
    save(OUT / "T_UiFold.png", np.array([0.10, 0.11, 0.15]) * (1.0 - tone)[..., None] + np.array([0.97, 0.98, 1.0]) * tone[..., None], np.clip(dark + light, 0, 1))


def cloth():
    """Plain weave of hand-spun thread with soft folds, as grey as possible: white for a sash, dark for whoever kneels under it. It tiles."""
    n, threads = 1024, 128
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    drift = (noise((n, n), "clothdrift", 2.2, low=2) - 0.5) * 5.0
    u, v = (xx + drift) / n * threads, (yy + drift.T) / n * threads
    over = (np.floor(u) + np.floor(v)) % 2
    warp, weft = np.abs(np.sin(np.pi * u)) ** 0.6, np.abs(np.sin(np.pi * v)) ** 0.6
    thick_u = 1.0 + 0.16 * line_noise(threads, "warp", 0.8, 2)[np.floor(u).astype(int) % threads]
    thick_v = 1.0 + 0.16 * line_noise(threads, "weft", 0.8, 2)[np.floor(v).astype(int) % threads]
    weave = np.where(over > 0, warp * thick_u * (0.80 + 0.20 * weft), weft * thick_v * (0.72 + 0.20 * warp))
    folds = noise((n, n), "clothfold", 3.7, (1.0, 1.0), low=1) - 0.5
    slope = np.roll(folds, -6, axis=0) - np.roll(folds, 6, axis=0) + (np.roll(folds, -6, axis=1) - np.roll(folds, 6, axis=1)) * 0.5
    tone = 0.78 + 0.17 * (weave - 0.75) + 0.34 * folds + slope * 3.4 + 0.05 * (noise((n, n), "clothgrain", 0.6, low=12) - 0.5)
    save(OUT / "T_UiCloth.png", np.clip(tone, 0, 1))


def glow():
    """A soft light without an edge."""
    n = 128
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    r = np.hypot(xx - n / 2 + 0.5, yy - n / 2 + 0.5) / (n / 2)
    save_mask(OUT / "T_UiGlow.png", np.clip(np.exp(-(r / 0.42) ** 2) - np.exp(-(1.0 / 0.42) ** 2), 0, 1) * smooth(1.0, 0.8, r))


def lamp():
    """The dark around a small oil lamp: none beside it, nearly all of it far away. Laid over desk and paper together."""
    n = 512
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    r = np.hypot(xx - n / 2 + 0.5, yy - n / 2 + 0.5) / (n / 2)
    save_mask(OUT / "T_UiLamp.png", 0.965 * (1.0 - 1.0 / (1.0 + (np.maximum(r - 0.10, 0) / 0.33) ** 2.5)))


def writing_brush():
    """The tip of the brush from above, in the upper left corner, and as much of its shaft as is near enough to the paper to be sharp."""
    n = 512
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    along, aside = ((xx - 64) + (yy - 64)) * 0.70711, ((yy - 64) - (xx - 64)) * 0.70711       # from the tip on
    hair_long, collar = 176.0, 206.0
    half = np.where(along < hair_long, 25.0 * np.sin(np.clip(along / hair_long, 0, 1) * 1.72) ** 0.92 + 1.2, np.where(along < collar, 20.0, 15.5 + (along - collar) * 0.020))
    soft = 0.7 + np.maximum(along - collar, 0) * 0.036                                          # the shaft leaves the depth of the picture
    body = np.clip(0.5 - (np.abs(aside) - half) / (2.0 * soft), 0, 1) * smooth(-2.0, 2.0, along)
    v = aside / np.maximum(half, 1.0)
    strand = noise((n, n), "strand", 0.9, low=4)[np.clip((v * 90 + 256), 0, n - 1).astype(int), np.clip(along * 0.30, 0, n - 1).astype(int)] - 0.5
    round_ = np.sqrt(np.clip(1.0 - v * v, 0, 1))
    lit = np.clip(0.40 - 0.55 * v * -1.0, 0, 1)                                                 # the lamp stands to the upper left, on the far side of the axis
    hair = np.array([0.075, 0.062, 0.055]) * (0.7 + 0.9 * round_ * lit + 1.1 * strand)[..., None] + (np.exp(-((v + 0.42) / 0.16) ** 2) * 0.20 * smooth(20, 70, along) * smooth(hair_long, 120, along))[..., None] * np.array([1.0, 0.86, 0.66])
    bone = np.array([0.50, 0.42, 0.31]) * (0.30 + 0.85 * round_ * (0.45 + lit))[..., None]
    bamboo = np.array([0.47, 0.325, 0.165]) * (0.26 + 0.90 * round_ * (0.42 + lit) + 0.12 * strand)[..., None]
    colour = np.where((along < hair_long)[..., None], hair, np.where((along < collar)[..., None], bone, bamboo))
    ring = np.exp(-((along - hair_long) / 2.2) ** 2) * 0.55 + np.exp(-((along - collar) / 2.0) ** 2) * 0.45
    colour = colour * (1.0 - ring)[..., None]
    save(OUT / "T_UiBrush.png", np.clip(colour, 0, 1), body * smooth(472, 232, along))


def hand_shadow():
    """What the lamp throws of a hand with a brush in it. The tip is in the upper left corner; the farther from the paper, the softer."""
    n = 512
    sheet = Image.new("L", (n * 2, n * 2), 0)
    pen = ImageDraw.Draw(sheet)
    P = lambda *points: [(x * 2, y * 2) for x, y in points]
    pen.line(P((60, 60), (250, 178)), fill=255, width=30)
    near = np.asarray(sheet.resize((n, n), Image.LANCZOS), dtype=np.float32) / 255.0
    pen.rectangle([0, 0, n * 2, n * 2], fill=0)
    pen.line(P((230, 166), (400, 272)), fill=255, width=34)
    # Fingers around the shaft, the back of the hand, the wrist and the sleeve.
    for a, b, wide in (((206, 176), (300, 214), 30), ((214, 202), (306, 238), 32), ((232, 230), (316, 262), 32), ((256, 256), (330, 284), 28), ((262, 158), (330, 206), 34)):
        pen.line(P(a, b), fill=255, width=wide * 2)
        for x, y in (a, b):
            pen.ellipse([(x - wide / 2) * 2, (y - wide / 2) * 2, (x + wide / 2) * 2, (y + wide / 2) * 2], fill=255)
    pen.polygon(P((290, 190), (352, 196), (404, 250), (420, 320), (380, 338), (320, 300), (286, 250)), fill=255)
    pen.polygon(P((360, 240), (420, 262), (512, 372), (512, 512), (420, 512), (372, 330)), fill=255)
    far = np.asarray(sheet.resize((n, n), Image.LANCZOS), dtype=np.float32) / 255.0
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    away = smooth(90, 420, np.hypot(xx - 60, yy - 60))
    shape = np.maximum(mix(blur(near, 2.6), blur(near, 9.0), away), mix(blur(far, 8.0), blur(far, 22.0), away) * 0.92)
    edge = smooth(0, 40, n - 1 - np.maximum(xx, yy))
    save_mask(OUT / "T_UiHand.png", np.clip(shape, 0, 1) * mix(1.0, 0.72, away) * edge)


# --- Icons -----------------------------------------------------------------------------------------------------------------

def icons():
    made = {}

    def add(name, draw, size=256, rough=0.010):
        icon = Icon(size, rough, name)
        made[name] = icon.mask(draw(icon))

    # Warnings. Each kind has its own outline, so that it can be told apart without colour and at 30 pixels.
    add("WarnNormal", lambda i: i.poly([(0, -0.92), (0.30, 0), (0, 0.92), (-0.30, 0)]))
    add("WarnHeavy", lambda i: union(i.poly([(-0.92, -0.62), (0.92, -0.62), (0, 0.92)]), i.box(0, -0.80, 0.92, 0.09)))
    add("WarnUnparryable", lambda i: union(i.line(-0.70, -0.70, 0.70, 0.70, 0.24, 0.15), i.line(0.70, -0.70, -0.70, 0.70, 0.24, 0.15)))
    add("WarnUndodgeable", lambda i: union(i.arc(0, -0.48, 0.86, 8, 172, 0.05, 0.05, 0.9), i.swell(
        [(np.cos(np.radians(a)) * 0.82, -0.44 + np.sin(np.radians(a)) * 0.86) for a in np.linspace(4, 176, 40)], 0.27)))
    add("WarnCharge", lambda i: union(*[i.path([(-0.78, y), (0, y + 0.52), (0.78, y)], 0.15) for y in (-0.74, -0.20, 0.34)]))
    add("WarnProjectile", lambda i: union(i.line(0, -0.92, 0, 0.45, 0.065), i.poly([(0, 0.98), (-0.30, 0.34), (0, 0.48), (0.30, 0.34)]),
                                          *[i.path([(-0.30, y - 0.22), (0, y), (0.30, y - 0.22)], 0.055) for y in (-0.70, -0.50, -0.30)]))
    # A gun looks at you: the barrel from the front, with the ball in it.
    add("WarnGun", lambda i: union(cut(i.circle(0, 0, 0.92), i.circle(0, 0, 0.66)), i.circle(0, 0, 0.36)))
    # The houses of a village, asleep and woken, and the torches that are on their way there.
    roof = lambda i: i.poly([(-0.98, 0.02), (-0.30, -0.80), (0.30, -0.80), (0.98, 0.02), (0.66, 0.02), (0.60, -0.02), (-0.60, -0.02), (-0.66, 0.02)])
    add("House", lambda i: union(roof(i), cut(i.box(0, 0.44, 0.62, 0.42), i.box(0, 0.42, 0.52, 0.32)), i.box(0, 0.44, 0.030, 0.40)))
    add("HouseOpen", lambda i: union(roof(i), cut(i.box(0, 0.44, 0.62, 0.42), i.poly([(-0.20, 0.92), (-0.20, 0.10), (0.20, 0.10), (0.20, 0.92)]))))
    add("Torch", lambda i: union(i.line(0.04, 0.10, -0.10, 0.96, 0.085, 0.060), i.box(0.03, 0.10, 0.20, 0.06, 0.03),
                                 i.poly([(0.06, -0.98), (0.30, -0.60), (0.42, -0.30), (0.30, -0.04), (0.02, 0.04), (-0.26, -0.04), (-0.36, -0.30), (-0.22, -0.44), (-0.12, -0.30), (-0.06, -0.62)])))
    # Schools of boons: a sickle, a cut bamboo spear, a flame, a stone Jizo with its bib.
    add("SchoolSickle", lambda i: union(i.line(0.50, 0.92, 0.34, -0.50, 0.095, 0.075), i.box(0.34, -0.50, 0.15, 0.085, 0.03),
                                        cut(i.poly([(0.44, -0.74), (0.06, -0.92), (-0.38, -0.80), (-0.72, -0.44), (-0.90, 0.10), (-0.62, -0.22), (-0.26, -0.44), (0.10, -0.50), (0.44, -0.42)]))))
    add("SchoolSpear", lambda i: union(cut(i.poly([(-0.92, 0.74), (-0.74, 0.92), (0.62, -0.44), (0.94, -0.94), (0.44, -0.62)]),
                                           *[i.line(c - 0.16, -c - 0.16, c + 0.16, -c + 0.16, 0.026) for c in (-0.46, -0.02, 0.38)]),
                                       i.swell([(-0.02, -0.16), (-0.28, -0.44), (-0.66, -0.62)], 0.13), i.swell([(0.12, 0.02), (0.40, 0.34), (0.50, 0.72)], 0.13)))
    add("SchoolFire", lambda i: cut(union(i.poly([(0.02, -0.98), (0.30, -0.52), (0.62, -0.18), (0.66, 0.28), (0.44, 0.72), (0.02, 0.92), (-0.42, 0.74), (-0.66, 0.30),
                                                  (-0.58, -0.10), (-0.36, -0.36), (-0.26, -0.06), (-0.10, -0.40)])),
                                    i.poly([(0.06, 0.02), (0.26, 0.34), (0.22, 0.62), (0.0, 0.74), (-0.22, 0.60), (-0.24, 0.36), (-0.08, 0.40)])), rough=0.02)
    add("SchoolJizo", lambda i: cut(union(i.circle(0, -0.52, 0.33), i.box(0, 0.42, 0.44, 0.50, 0.30), i.box(0, 0.90, 0.66, 0.07)),
                                    i.arc(0, -0.36, 0.44, 30, 150, 0.028), i.arc(0, -0.16, 0.58, 40, 140, 0.028)))
    # Rooms behind a door.
    add("RoomCombat", lambda i: union(i.line(-0.78, 0.80, 0.66, -0.66, 0.055), i.poly([(0.90, -0.92), (0.52, -0.74), (0.74, -0.52)]),
                                      i.line(0.78, 0.80, -0.66, -0.66, 0.055), i.poly([(-0.90, -0.92), (-0.52, -0.74), (-0.74, -0.52)])))
    # Elite: a foot soldier's helmet with a tall front plate.
    add("RoomElite", lambda i: cut(union(cut(i.circle(0, 0.10, 0.62), i.box(0, 0.72, 1, 0.42)), i.poly([(-0.92, 0.56), (-0.60, 0.10), (0.60, 0.10), (0.92, 0.56), (0.55, 0.42), (-0.55, 0.42)]),
                                         i.poly([(-0.10, -0.40), (-0.42, -0.96), (0, -0.70), (0.42, -0.96), (0.10, -0.40)])), i.box(0, 0.24, 0.62, 0.028)))
    add("RoomRest", lambda i: union(cut(i.ellipse(0, 0.30, 0.66, 0.46), i.box(0, -0.12, 1, 0.16)), i.box(0, 0.04, 0.74, 0.055), i.box(0, 0.80, 0.34, 0.06),
                                    i.swell([(-0.24, -0.18), (-0.32, -0.38), (-0.18, -0.58), (-0.26, -0.80)], 0.06), i.swell([(0.20, -0.18), (0.10, -0.42), (0.26, -0.64), (0.16, -0.92)], 0.06)))
    add("RoomShop", lambda i: union(i.path([(-0.55, -0.50), (0, -0.92), (0.55, -0.50)], 0.05), cut(i.poly([(-0.66, -0.50), (0.66, -0.50), (0.80, 0.84), (-0.80, 0.84)]),
                                    i.box(0, -0.04, 0.60, 0.028), i.box(0, 0.40, 0.64, 0.028), i.box(0, 0.62, 0.028, 0.20))))
    # Story: a village register with its title slip and stitched back.
    add("RoomStory", lambda i: cut(i.box(0, 0, 0.66, 0.90, 0.04), cut(i.box(-0.24, -0.26, 0.20, 0.50), i.box(-0.24, -0.26, 0.13, 0.43)), i.box(0.40, 0, 0.020, 0.90),
            *[i.box(0.55, y, 0.13, 0.022) for y in (-0.62, -0.21, 0.21, 0.62)]))
    add("RoomHidden", lambda i: union(i.swell([(-0.90, -0.34), (0, -0.40), (0.90, -0.34)], 0.12), i.swell([(-0.96, 0.32), (0, 0.27), (0.96, 0.32)], 0.13),
                                      i.swell([(-0.32, -0.92), (-0.34, 0.0), (-0.48, 0.92)], 0.12), i.swell([(0.34, -0.92), (0.36, 0.0), (0.38, 0.94)], 0.13)))
    # Boss: a horned mask, drawn from plain shapes and not from any known mask.
    add("RoomBoss", lambda i: cut(union(i.poly([(-0.58, -0.44), (0.58, -0.44), (0.66, 0.10), (0.40, 0.72), (0, 0.94), (-0.40, 0.72), (-0.66, 0.10)]),
                                        i.poly([(-0.56, -0.36), (-0.70, -0.98), (-0.20, -0.44)]), i.poly([(0.56, -0.36), (0.70, -0.98), (0.20, -0.44)])),
                                  i.poly([(-0.48, -0.20), (-0.10, 0.00), (-0.16, 0.14), (-0.42, 0.06)]), i.poly([(0.48, -0.20), (0.10, 0.00), (0.16, 0.14), (0.42, 0.06)]),
                                  i.poly([(-0.34, 0.42), (0.34, 0.42), (0.24, 0.60), (-0.24, 0.60)])))
    # What the men of the mound look for, one thing each. The sickle and the coin are the pictures that are here already.
    add("ThingBowl", lambda i: union(cut(i.ellipse(0, -0.16, 0.92, 0.86), i.box(0, -0.62, 1.2, 0.46), i.poly([(0.16, -0.30), (0.98, -0.30), (0.80, 0.02), (0.62, -0.04), (0.50, 0.24), (0.34, 0.06)]),
                                         i.line(0.42, 0.18, 0.12, 0.62, 0.035, 0.010)), i.box(0, 0.78, 0.36, 0.09, 0.02)))
    add("ThingSandal", lambda i: union(cut(i.poly([(-0.02, -0.97), (0.26, -0.90), (0.44, -0.66), (0.47, -0.34), (0.38, 0.06), (0.37, 0.44), (0.35, 0.74), (0.20, 0.94), (-0.02, 0.98), (-0.24, 0.94), (-0.38, 0.74),
                                                   (-0.40, 0.44), (-0.41, 0.06), (-0.50, -0.34), (-0.46, -0.66), (-0.28, -0.90)]), i.line(0, -0.66, -0.52, 0.10, 0.150), i.line(0, -0.66, 0.52, 0.10, 0.150),
                                               *[i.box(0, y, 0.24, 0.024) for y in (0.36, 0.53, 0.70)]), i.line(0, -0.66, -0.54, 0.10, 0.082), i.line(0, -0.66, 0.54, 0.10, 0.082)))
    add("ThingComb", lambda i: union(cut(i.ellipse(0, 0.10, 0.96, 0.76), i.box(0, 0.62, 1.2, 0.56), i.swell([(-0.52, -0.16), (0, -0.40), (0.52, -0.16)], 0.045)),
                                     *[i.box(x, 0.38, 0.052, 0.34) for x in np.linspace(-0.76, 0.76, 9)], i.box(-0.86, 0.32, 0.075, 0.28), i.box(0.86, 0.32, 0.075, 0.28)))
    add("ThingFlute", lambda i: cut(i.line(-0.86, 0.66, 0.86, -0.66, 0.175, 0.150), *[i.circle(x, -0.767 * x, 0.062) for x in (-0.50, -0.26, -0.02, 0.22)], i.ellipse(0.56, -0.43, 0.105, 0.075),
                                    i.line(-0.80, 0.42, -0.62, 0.68, 0.020), i.line(0.30, -0.44, 0.48, -0.18, 0.020), i.line(0.66, -0.70, 0.82, -0.46, 0.020)))
    # The bell in the outer gallery, and the man who runs there.
    add("Bell", lambda i: cut(union(cut(i.circle(0, -0.80, 0.17), i.circle(0, -0.80, 0.075)), i.poly([(-0.30, -0.66), (0.30, -0.66), (0.48, -0.52), (0.55, -0.20), (0.58, 0.62), (-0.58, 0.62), (-0.55, -0.20), (-0.48, -0.52)]),
                                    i.box(0, 0.74, 0.68, 0.13, 0.04)), i.box(0, -0.26, 0.60, 0.030), i.box(0, 0.30, 0.62, 0.030), i.box(-0.20, 0.02, 0.026, 0.27), i.box(0.20, 0.02, 0.026, 0.27)))
    add("Runner", lambda i: union(i.circle(-0.30, -0.72, 0.185), i.line(-0.20, -0.46, 0.10, 0.16, 0.185, 0.145), i.path([(-0.16, -0.40), (-0.52, -0.10), (-0.86, -0.30)], 0.075),
                                  i.path([(-0.12, -0.42), (0.32, -0.34), (0.52, 0.02)], 0.075), i.path([(0.06, 0.14), (-0.36, 0.38), (-0.26, 0.90), (-0.44, 0.92)], 0.095), i.path([(0.10, 0.14), (0.32, 0.56), (0.88, 0.58)], 0.095)))
    # 月刃: the waning moon, and the edge that it is.
    add("SchoolMoon", lambda i: cut(i.circle(-0.04, 0, 0.92), i.circle(0.34, -0.16, 0.78)))
    # Blows of chapter 3 on the page of the signs, and the noose that is thrown.
    add("WarnRope", lambda i: union(i.arc(0, -0.32, 0.56, 128, 412, 0.095, 0.095), i.swell([(-0.36, 0.10), (0.06, 0.46), (0.62, 0.94)], 0.21), i.swell([(0.36, 0.10), (-0.06, 0.46), (-0.62, 0.94)], 0.21)))
    add("SignHeld", lambda i: union(i.poly([(0.20, -0.98), (0.16, -0.70), (0.13, -0.30), (0.13, 0.34), (-0.05, 0.34), (-0.05, -0.30), (0.00, -0.66)]), i.ellipse(0.04, 0.40, 0.26, 0.070), i.line(0.04, 0.44, 0.00, 0.95, 0.088),
                                    *[i.arc(0.04, -0.30, r, a, a + 50, 0.045, 0.045) for r in (0.52, 0.80) for a in (-25, 155)]))
    add("SignScrape", lambda i: union(i.poly([(0.92, -0.10), (0.84, 0.14), (0.42, 0.22), (0.12, 0.16), (-0.14, 0.24), (-0.30, 0.08), (-0.18, -0.12), (0.12, -0.10), (0.40, -0.26), (0.72, -0.28)]),
                                      i.poly([(-0.20, -0.02), (-0.30, -0.70), (0.06, -0.78), (0.12, -0.10)]), *[i.swell([(-0.96, y), (-0.5, y - 0.02), (x, y)], 0.085) for y, x in ((0.36, 0.60), (0.58, 0.24), (0.80, -0.10))]))
    add("SignFork", lambda i: union(i.box(0, 0.50, 0.075, 0.46), i.arc(0, -0.40, 0.50, 0, 180, 0.090, 0.090), i.poly([(-0.60, -0.38), (-0.40, -0.38), (-0.30, -0.96), (-0.66, -0.74)]),
                                    i.poly([(0.60, -0.38), (0.40, -0.38), (0.30, -0.96), (0.66, -0.74)]), *[i.line(s * 0.05, y, s * 0.24, y - 0.10, 0.034, 0.012) for s in (-1, 1) for y in (0.30, 0.48, 0.66)]))
    # His banner, in the four ways in which it can be with him or without him. Each has its own outline: it stands, it lies rolled up on his back, it leans
    # and nobody holds it any more, it is broken. The first one is the school 旗印 as well.
    add("SchoolBanner", lambda i: union(i.line(-0.52, -0.96, -0.52, 0.86, 0.062), i.box(-0.10, -0.80, 0.50, 0.042), i.poly([(-0.40, -0.70), (0.44, -0.70), (0.52, -0.40), (0.42, -0.08), (0.54, 0.24), (0.44, 0.54), (-0.40, 0.46)]),
                                        i.poly([(-0.96, 0.96), (-0.80, 0.80), (-0.24, 0.80), (-0.08, 0.96)])))
    add("BannerRolled", lambda i: union(i.line(-0.90, 0.90, 0.90, -0.90, 0.050), cut(i.line(-0.42, 0.42, 0.66, -0.66, 0.205, 0.165), *[i.line(c - 0.20, -c - 0.20, c + 0.20, -c + 0.20, 0.034) for c in (-0.24, 0.12, 0.48)]),
                                        i.swell([(-0.10, 0.36), (0.10, 0.50), (0.06, 0.80)], 0.075), i.swell([(-0.10, 0.36), (0.22, 0.42), (0.42, 0.62)], 0.065)))
    add("BannerLeft", lambda i: union(i.line(-0.88, 0.88, 0.62, -0.72, 0.062), cut(i.poly([(0.66, -0.78), (0.86, -0.52), (0.78, -0.10), (0.92, 0.26), (0.80, 0.70), (0.58, 0.52), (0.38, 0.72), (0.34, 0.28), (0.18, 0.02), (0.20, -0.26)]),
                                                                                  i.swell([(0.60, -0.36), (0.52, 0.04), (0.58, 0.44)], 0.036)), i.box(-0.10, 0.93, 0.86, 0.042)))
    add("BannerDown", lambda i: union(i.poly([(-0.60, 0.88), (-0.60, -0.02), (-0.52, -0.30), (-0.44, -0.06), (-0.36, -0.22), (-0.34, 0.10), (-0.34, 0.88)]), i.line(-0.22, -0.52, 0.86, 0.34, 0.072, 0.055),
                                      i.poly([(0.10, -0.14), (0.84, 0.44), (0.98, 0.88), (0.52, 0.76), (0.18, 0.88), (-0.10, 0.80), (0.06, 0.40)]), i.box(0, 0.92, 0.96, 0.045)))
    # The banner that a field fights over: broad, and written all over with names. Who fights for whom shows on their heads: a red soldier's hat, or
    # the white cord that is tied on once the hat is off.
    add("FieldFlag", lambda i: union(i.line(-0.78, -0.96, -0.78, 0.86, 0.062), cut(i.poly([(-0.68, -0.84), (0.90, -0.84), (0.98, -0.40), (0.86, 0.04), (0.96, 0.44), (-0.68, 0.40)]),
                                     *[i.line(x, y, x, y + long, 0.040) for x, y, long in ((-0.40, -0.62, 0.36), (-0.40, -0.10, 0.28), (-0.10, -0.62, 0.22), (-0.10, -0.24, 0.42), (0.20, -0.62, 0.42), (0.20, -0.04, 0.22), (0.50, -0.62, 0.26), (0.50, -0.20, 0.38), (0.76, -0.62, 0.40))]),
                                     i.poly([(-1.0, 0.96), (-0.90, 0.80), (0.40, 0.80), (0.56, 0.96)])))
    add("Hat", lambda i: union(cut(i.poly([(0, -0.62), (0.98, 0.16), (0.90, 0.30), (0.46, 0.20), (0, 0.16), (-0.46, 0.20), (-0.90, 0.30), (-0.98, 0.16)]), i.circle(0, -0.06, 0.13)),
                               i.path([(-0.44, 0.24), (-0.34, 0.62), (0, 0.84), (0.34, 0.62), (0.44, 0.24)], 0.045)))
    add("Cord", lambda i: union(cut(i.ellipse(-0.10, -0.20, 0.84, 0.56), i.ellipse(-0.10, -0.20, 0.62, 0.35)), i.circle(0.62, 0.14, 0.17), i.swell([(0.66, 0.16), (0.94, 0.34), (0.90, 0.76)], 0.125), i.swell([(0.60, 0.20), (0.56, 0.56), (0.30, 0.86)], 0.125)))
    # The ferry of chapter 4, and those who go on board.
    add("Boat", lambda i: union(i.poly([(-0.98, 0.10), (-0.66, 0.30), (0.62, 0.30), (0.98, 0.02), (0.72, 0.68), (0.50, 0.78), (-0.58, 0.78), (-0.76, 0.66)]), i.line(0.40, 0.30, 0.62, -0.96, 0.042), i.circle(0.30, -0.44, 0.145),
                                i.poly([(0.16, -0.26), (0.44, -0.26), (0.54, 0.30), (0.08, 0.30)]), i.line(0.34, -0.14, 0.52, -0.30, 0.050), *[i.swell([(x - 0.24, 0.94), (x, 0.90), (x + 0.24, 0.94)], 0.050) for x in (-0.50, 0.10, 0.70)]))
    add("Man", lambda i: union(i.circle(0, -0.50, 0.34), i.poly([(-0.72, 0.90), (-0.66, 0.30), (-0.40, 0.00), (0.40, 0.00), (0.66, 0.30), (0.72, 0.90)])))
    # The drum on a man's back, and the long blade that sweeps round a monk.
    add("Drum", lambda i: union(cut(i.poly([(-0.66, -0.16), (0.66, -0.16), (0.84, 0.16), (0.86, 0.42), (0.66, 0.84), (-0.66, 0.84), (-0.86, 0.42), (-0.84, 0.16)]), i.box(0, 0.00, 1.0, 0.030), i.box(0, 0.68, 1.0, 0.030),
                                    *[i.circle(x, y, 0.048) for x in (-0.52, -0.26, 0, 0.26, 0.52) for y in (-0.085, 0.765)], cut(i.circle(0, 0.34, 0.215), i.circle(0, 0.34, 0.135))),
                                i.line(-0.70, -0.96, -0.16, -0.34, 0.052, 0.082), i.line(0.84, -0.86, 0.22, -0.34, 0.052, 0.082)))
    add("SignSweep", lambda i: union(i.line(-0.96, 0.92, -0.06, 0.24, 0.060), i.line(-0.12, 0.14, 0.02, 0.34, 0.050), i.poly([(-0.06, 0.26), (0.34, 0.02), (0.68, -0.34), (0.86, -0.86), (0.94, -0.40), (0.82, 0.00), (0.52, 0.30), (0.06, 0.42)]),
                                     i.arc(-0.30, 0.42, 1.04, -112, -58, 0.026, 0.080), i.arc(-0.30, 0.42, 0.74, -116, -62, 0.022, 0.060)))
    # Chapter 5. The fan of a leader (the school 军配), and his three orders. Each has its own outline: three shots that leave each other, two hooks that
    # pull one man apart from the others, a bundle of bamboo with two cords round it.
    add("SchoolOrders", lambda i: union(cut(union(i.ellipse(-0.30, -0.42, 0.50, 0.50), i.ellipse(0.30, -0.42, 0.50, 0.50), i.ellipse(0, -0.06, 0.66, 0.40)), i.circle(0, -0.32, 0.25), i.box(0, 0.24, 0.030, 0.16)),
                                        i.box(0, 0.62, 0.070, 0.34, 0.03), i.swell([(0.04, 0.84), (0.34, 0.76), (0.46, 0.98)], 0.075)))
    add("OrderVolley", lambda i: union(*[union(i.line(np.sin(a) * 0.16, 0.86 - np.cos(a) * 0.16, np.sin(a) * 1.02, 0.86 - np.cos(a) * 1.02, 0.075, 0.045), i.circle(np.sin(a) * 1.36, 0.86 - np.cos(a) * 1.36, 0.19)) for a in np.radians((-34, 0, 34))],
                                       i.box(0, 0.90, 0.46, 0.075, 0.03)))
    add("OrderCharge", lambda i: union(i.circle(0, -0.34, 0.225), i.poly([(-0.30, 0.62), (-0.27, 0.12), (-0.12, -0.04), (0.12, -0.04), (0.27, 0.12), (0.30, 0.62)]),
                                       *[union(i.poly([(s * 0.98, 0.14), (s * 0.62, -0.26), (s * 0.62, 0.54)]), i.line(s * 0.36, 0.14, s * 0.66, 0.14, 0.095)) for s in (-1, 1)]))
    add("OrderShield", lambda i: cut(union(*[i.box(x, y, 0.185, 0.80, 0.09) for x, y in ((-0.63, 0.05), (-0.21, -0.06), (0.21, 0.02), (0.63, -0.03))]), *[i.box(x, 0, 0.022, 0.98) for x in (-0.42, 0, 0.42)],
                                     *[i.box(0, y + o, 0.90, 0.030) for y in (-0.40, 0.40) for o in (-0.085, 0.085)]))
    # Signs.
    add("Coin", lambda i: cut(i.circle(0, 0, 0.90), i.box(0, 0, 0.23, 0.23), cut(i.circle(0, 0, 0.76), i.circle(0, 0, 0.69))))
    add("Lock", lambda i: union(*[i.poly([(sx * 0.30, sy * 0.30), (sx * 0.96, sy * 0.52), (sx * 0.52, sy * 0.96)]) for sx in (-1, 1) for sy in (-1, 1)]))
    add("Edge", lambda i: i.poly([(0, -0.95), (0.62, 0.55), (0, 0.22), (-0.62, 0.55)]))
    add("Mark", lambda i: union(i.swell([(-0.62, -0.62), (0, 0.04), (0.62, 0.72)], 0.17), i.swell([(0.62, -0.72), (0.02, 0.02), (-0.66, 0.66)], 0.15)))
    add("Drop", lambda i: union(i.circle(0, 0.28, 0.56), i.poly([(0, -0.95), (0.50, 0.08), (-0.50, 0.08)])))
    add("Seal", lambda i: i.box(0, 0, 0.88, 0.88, 0.10), rough=0.022)
    # Mouse: the outline and the part that is pressed.
    body = lambda i: i.box(0, 0, 0.60, 0.90, 0.58)
    shell = lambda i: cut(body(i), i.box(0, 0, 0.51, 0.81, 0.50))
    split = lambda i: union(np.maximum(i.box(0, -0.14, 0.60, 0.040), body(i)), np.maximum(i.box(0, -0.55, 0.040, 0.42), body(i)))
    half = lambda i, side: np.maximum(np.maximum(i.box(0, 0, 0.46, 0.76, 0.45), i.box(0, -0.62, 0.7, 0.40)), 0.07 - i.x * side)
    add("MouseLeft", lambda i: union(shell(i), split(i), half(i, -1)), rough=0)
    add("MouseRight", lambda i: union(shell(i), split(i), half(i, 1)), rough=0)
    add("MouseMiddle", lambda i: union(shell(i), np.maximum(i.box(0, -0.10, 0.60, 0.040), body(i)), i.box(0, -0.48, 0.13, 0.24, 0.12)), rough=0)
    add("MouseMove", lambda i: union(shell(i), *[i.poly([(sx * 0.98, 0), (sx * 0.76, -0.20), (sx * 0.76, 0.20)]) for sx in (-1, 1)], i.box(0, -0.42, 0.045, 0.18, 0.04)), rough=0)
    cross = lambda i: union(i.box(0, 0, 0.30, 0.90, 0.10), i.box(0, 0, 0.90, 0.30, 0.10))
    # The way that is meant is filled: three orders lie on three arms of one cross, and with the same cross for each nobody finds his own.
    outline = lambda i: cut(cross(i), union(i.box(0, 0, 0.21, 0.81, 0.06), i.box(0, 0, 0.81, 0.21, 0.06)))
    for way, x, y in (("Up", 0, -1), ("Down", 0, 1), ("Left", -1, 0), ("Right", 1, 0)):
        add(f"Pad{way}", lambda i, x=x, y=y: union(outline(i), i.box(x * 0.56, y * 0.56, 0.30 if y else 0.34, 0.34 if y else 0.30, 0.06)), rough=0)
    add("PadStick", lambda i: union(cut(i.circle(0, 0, 0.92), i.circle(0, 0, 0.80)), i.circle(0, 0, 0.52)), rough=0)
    # PlayStation face buttons are plain shapes.
    add("PadShapeCross", lambda i: union(i.line(-0.5, -0.5, 0.5, 0.5, 0.09), i.line(0.5, -0.5, -0.5, 0.5, 0.09)), rough=0)
    add("PadShapeCircle", lambda i: cut(i.circle(0, 0, 0.62), i.circle(0, 0, 0.45)), rough=0)
    add("PadShapeSquare", lambda i: cut(i.box(0, 0, 0.56, 0.56), i.box(0, 0, 0.39, 0.39)), rough=0)
    add("PadShapeTriangle", lambda i: np.abs(i.poly([(0, -0.58), (0.60, 0.44), (-0.60, 0.44)])) - 0.085, rough=0)
    for name, alpha in made.items():
        save_mask(OUT / f"T_Ui{name}.png", alpha)


# --- Lettering -------------------------------------------------------------------------------------------------------------

def glyphs(text, font, size, shape, gap=0):
    """Characters set one below the other, centred."""
    h, w = shape
    canvas = Image.new("L", (w, h), 0)
    pen = ImageDraw.Draw(canvas)
    face = ImageFont.truetype(font, size)
    boxes = [face.getbbox(c) for c in text]
    total = sum(b[3] - b[1] for b in boxes) + gap * (len(text) - 1)
    y = (h - total) / 2
    for character, b in zip(text, boxes):
        pen.text(((w - (b[2] - b[0])) / 2 - b[0], y - b[1]), character, font=face, fill=255)
        y += b[3] - b[1] + gap
    return np.asarray(canvas, dtype=np.float32) / 255.0


def logo():
    """The title, written with a brush that runs dry towards the end of each character."""
    h, w = 1280, 640
    letters = glyphs("无旗", BRUSH, 560, (h, w), 60)
    yy, xx = np.mgrid[0:h, 0:w]
    bleed = 5.0
    sx = np.clip(xx + (noise((h, w), "logox", 1.5, low=10) - 0.5) * bleed * 4, 0, w - 1).astype(int)
    sy = np.clip(yy + (noise((h, w), "logoy", 1.5, low=10) - 0.5) * bleed * 4, 0, h - 1).astype(int)
    soft = blur(letters[sy, sx], 1.6)
    body = smooth(0.40, 0.60, soft)
    # Bristle marks follow the main slant of the strokes; they only bite where the brush was moving fast.
    slant = noise((h, w), "logobristle", 0.9, (1.0, 22.0), low=9)
    shear = np.clip(yy + (xx * -0.20), 0, h - 1).astype(int)
    slant = slant[shear, xx]
    speed = smooth(0.42, 0.80, noise((h, w), "logospeed", 2.2, low=3) + (yy % (h // 2)) / h * 0.34)
    dry = smooth(0.36, 0.50, slant + (1.0 - speed) * 0.55)
    save_mask(OUT / "T_UiLogo.png", np.clip(body * mix(1.0, dry, 0.92), 0, 1))


def thumb():
    """A thumb pressed on paper with red paste, where others have a seal."""
    n = 256
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    x, y = (xx - n / 2 + 0.5) / (n / 2), (yy - n / 2 + 0.5) / (n / 2)
    bend = (noise((n, n), "thumbbend", 2.4, low=2) - 0.5) * 0.16
    # A loop: arches above, rings around the core, and below they open to the left.
    core = np.hypot(x * 1.22 + 0.10 * y, (y + 0.10) * np.where(y > -0.10, 0.62, 0.95)) + bend + 0.10 * np.clip(y, 0, 1) * -x
    ridge = 0.5 + 0.5 * np.sin(core * 62.0)
    edge = np.hypot(x / 0.66, np.where(y < 0, y / 0.90, y / 0.86))
    pressed = smooth(1.0, 0.86, edge + 0.10 * (noise((n, n), "thumbedge", 1.2, low=8) - 0.5))
    paste = 0.60 + 0.9 * (noise((n, n), "thumbpaste", 1.6, low=3) - 0.42) + 0.30 * smooth(0.6, 1.0, edge)
    grain = noise((n, n), "thumbgrain", 0.7, low=16)
    save_mask(OUT / "T_UiThumb.png", np.clip(pressed * smooth(0.30, 0.62, ridge * 0.80 + paste * 0.42 + (grain - 0.5) * 0.35) * np.clip(0.62 + 0.5 * paste, 0, 1), 0, 1))


def seals():
    """Red seals, cut in relief. 汐鸣 is the invented province of the story, 渡 the ferry."""
    for name, text, size in (("SealTitle", "左吉", 200), ("SealProvince", "汐鸣", 200), ("SealFerry", "渡", 330)):
        n = 512
        icon = Icon(n, 0.02, name)
        face = icon.mask(cut(icon.box(0, 0, 0.92, 0.92, 0.09), cut(icon.box(0, 0, 0.83, 0.83, 0.05), icon.box(0, 0, 0.785, 0.785, 0.04))))
        carved = smooth(0.35, 0.65, blur(glyphs(text, SERIF, size, (n, n), 14), 1.8))
        worn = smooth(0.22, 0.42, noise((n, n), name + "worn", 1.5, low=5)) * (0.86 + 0.28 * (noise((n, n), name + "press", 1.0, low=8) - 0.5))
        save_mask(OUT / f"T_Ui{name}.png", np.clip(face * (1.0 - carved) * mix(0.25, 1.0, worn), 0, 1))


# --- Scenes ----------------------------------------------------------------------------------------------------------------

def firs(count, name, spacing, low, high):
    """Height above the ridge of a row of conifers, for every pixel column."""
    generator = rng(name)
    out = np.zeros(count)
    x = -40.0
    columns = np.arange(count)
    while x < count + 40:
        x += spacing * (0.35 + generator.random() * 1.3)
        height = mix(low, high, generator.random() ** 1.6)
        half = height * mix(0.20, 0.30, generator.random())
        d = np.abs(columns - x) / half
        jag = 1.0 + 0.10 * np.sin(d * 17.0 + generator.random() * 6)
        out = np.maximum(out, height * np.clip(1.0 - d * jag, 0, 1) ** 0.85)
    return out


def tuft(pen, generator, x, y, height, scale, plume):
    """One clump of pampas grass, bent by wind from the left."""
    for _ in range(generator.integers(9, 16)):
        lean = generator.normal(0.34, 0.30)
        tall = height * generator.uniform(0.45, 1.0)
        points = []
        for t in np.linspace(0, 1, 12):
            points.append((x + (lean * tall * t ** 2.1 + generator.normal(0, 0.2)) * scale, y - tall * t * scale))
        for i in range(11):
            pen.line([points[i], points[i + 1]], fill=230, width=max(1, int((1 - i / 12) * 5 * scale)))
        if plume and tall > height * 0.72:
            px, py = points[-1]
            for t in np.linspace(0, 1, 16):
                for _ in range(3):
                    sweep = generator.uniform(6, 20) * (1.15 - t)
                    ax, ay = px + t * 44 * scale, py - (30 * t - 26 * t * t) * scale + generator.normal(0, 3)
                    pen.line([(ax, ay), (ax + sweep * scale, ay + sweep * 0.42 * scale)], fill=int(generator.integers(90, 170)), width=2)


def farmer(pen, x, y, s):
    """The hero from behind: short robe, bound legs, headband ends in the wind, a bamboo spear and a sickle."""
    def at(*points):
        return [(x + px * s, y + py * s) for px, py in points]
    pen.line(at((-34, 2), (-23, -168)), fill=255, width=max(2, int(3.4 * s)))
    pen.polygon(at((-24.5, -166), (-21.5, -166), (-21, -184)), fill=255)
    pen.polygon(at((-12, 0), (-15, -20), (-13, -40), (-2, -40), (-4, -20), (-5, 0)), fill=255)
    pen.polygon(at((6, 0), (4, -20), (3, -40), (14, -40), (15, -18), (13, 0)), fill=255)
    pen.polygon(at((-18, -36), (-13, -66), (-19, -94), (-11, -106), (9, -107), (18, -96), (13, -66), (20, -38), (4, -34)), fill=255)
    pen.polygon(at((-17, -98), (-31, -78), (-34, -62), (-27, -58), (-20, -68), (-12, -80)), fill=255)
    pen.polygon(at((16, -98), (27, -76), (30, -54), (22, -52), (17, -66), (11, -80)), fill=255)
    pen.ellipse([*at((-8.5, -127))[0], *at((8, -106))[0]], fill=255)
    pen.polygon(at((-1, -132), (5, -133), (6, -125), (-2, -125)), fill=255)
    for dy, reach in ((0, 1.0), (4, 0.8)):
        pen.line(at((6, -119 + dy), (16 * reach, -122 + dy * 1.6), (26 * reach, -117 + dy * 2), (38 * reach, -121 + dy * 2)), fill=255, width=max(2, int(1.7 * s)))
    pen.line(at((26, -55), (34, -36)), fill=255, width=max(2, int(2.6 * s)))
    pen.arc([*at((20, -46))[0], *at((52, -14))[0]], 215, 335, fill=255, width=max(2, int(2.8 * s)))


def stockade(shape, centre, ground):
    """The fort on the summit: a fence of stakes, two open watch towers and one long roof. Low and wooden, not a stone castle."""
    h, w = shape
    sheet = Image.new("L", (w * 2, h * 2), 0)
    pen = ImageDraw.Draw(sheet)
    generator = rng("stockade")
    level = lambda px: float(ground[int(px)])
    for px in np.arange(centre - 172, centre + 172, 5.2):
        tall = 17 + generator.random() * 4
        base = level(px) + 8
        pen.polygon([((px - 2) * 2, base * 2), ((px - 2) * 2, (base - tall) * 2), (px * 2, (base - tall - 5) * 2), ((px + 2) * 2, (base - tall) * 2), ((px + 2) * 2, base * 2)], fill=255)
    pen.line([((px) * 2, (level(px) - 4) * 2) for px in np.arange(centre - 172, centre + 172, 8)], fill=255, width=5)

    def roof(px, y, half, tall):
        pen.polygon([((px + a * half) * 2, (y + b * tall) * 2) for a, b in ((-1.0, 0.06), (-0.62, -0.32), (-0.34, -1.0), (0.34, -1.0), (0.62, -0.32), (1.0, 0.06), (0.8, 0.10), (-0.8, 0.10))], fill=255)

    for px, tall, half in ((centre - 104, 62, 15), (centre + 118, 78, 17)):
        base = level(px) + 6
        for side in (-1, 1):
            pen.line([((px + side * half * 0.9) * 2, base * 2), ((px + side * half * 0.62) * 2, (base - tall) * 2)], fill=255, width=6)
        pen.line([((px - half * 0.8) * 2, (base - 14) * 2), ((px + half * 0.7) * 2, (base - tall * 0.66) * 2)], fill=255, width=4)
        pen.line([((px + half * 0.8) * 2, (base - 14) * 2), ((px - half * 0.7) * 2, (base - tall * 0.66) * 2)], fill=255, width=4)
        pen.rectangle([(px - half) * 2, (base - tall * 0.80) * 2, (px + half) * 2, (base - tall * 0.62) * 2], fill=255)
        roof(px, base - tall, half * 1.75, 15)
    base = level(centre) - 6
    pen.rectangle([(centre - 52) * 2, (base - 14) * 2, (centre + 50) * 2, (base + 12) * 2], fill=255)
    roof(centre - 1, base - 14, 74, 27)
    return np.asarray(sheet.resize((w, h), Image.LANCZOS), dtype=np.float32) / 255.0


def title_scene():
    """Morning after the raid: a bare banner pole above the river, the fort on its mountain, smoke over the village."""
    h, w = 1440, 3440
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    grain = noise((h, w), "titlegrain", 1.1, low=8)
    pool = noise((h, w), "titlepool", 2.2, low=2)
    ink = np.zeros((h, w), dtype=np.float32)

    def ridge(base, dark, fade, name, above=0.0):
        """`base` is the ridge line and `above` what stands on it. The wash is measured from the base, so trees throw no curtains."""
        nonlocal ink
        inside = np.clip(yy - (base - above)[None, :] + 0.5, 0, 1)
        body = np.exp(-np.maximum(yy - base[None, :], 0) / fade)
        streak = noise((h, w), name + "streak", 1.5, (3.0, 1.0), low=5)
        amount = dark * inside * body * (0.72 + 0.36 * streak + 0.30 * (pool - 0.5)) * (0.93 + 0.18 * (grain - 0.5))
        ink = np.maximum(ink * (1.0 - inside * 0.80 * body), amount)

    x = np.arange(w)
    hump = lambda centre, width, height: height * np.exp(-((x - centre) / width) ** 2)
    ridge(700 - hump(2050, 520, 330) - hump(900, 760, 120) + line_noise(w, "far", 2.3, 2) * 30, 0.17, 170, "far")
    mid = 640 - hump(1720, 330, 270) - hump(2620, 700, 170) + line_noise(w, "mid", 2.2, 2) * 24
    ridge(mid, 0.42, 150, "mid", firs(w, "firs0", 9, 4, 15) * (np.abs(x - 1745) > 175))
    ink = np.maximum(ink, stockade((h, w), 1745, mid) * 0.47)
    ridge(820 - hump(2900, 700, 190) - hump(300, 560, 150) + line_noise(w, "near", 2.0, 2) * 20, 0.44, 130, "near", firs(w, "firs1", 15, 14, 44))
    ridge(930 - hump(3300, 640, 190) - hump(0, 420, 130) + line_noise(w, "wood", 1.9, 2) * 14, 0.66, 120, "wood", firs(w, "firs2", 25, 34, 96))

    # Mist lies in the valley and wipes the feet of the mountains out.
    mist = smooth(820, 1010, yy) * (0.75 + 0.6 * (noise((h, w), "mist", 2.2, (1.0, 5.0), low=2) - 0.5))
    ink *= 1.0 - np.clip(mist, 0, 0.97)
    river = noise((h, w), "river", 1.0, (1.0, 30.0), low=3)
    ink = np.maximum(ink, smooth(1000, 1090, yy) * smooth(0.60, 0.78, river) * 0.20)

    # Smoke from the village leans with the same wind as the grass.
    rise = np.clip((1010 - yy) / 1010, 0, 1)
    smoke = np.zeros_like(ink)
    for index, (source, strength) in enumerate(((1130, 0.75), (1215, 1.0), (1330, 0.6))):
        centre = source + 640 * rise ** 1.6 + (noise((h, w), f"smokebend{index}", 2.4, low=2) - 0.5) * 460 * rise
        spread = 9 + 250 * rise ** 1.15
        smoke = np.maximum(smoke, strength * np.exp(-((xx - centre) / spread) ** 2) * (1.0 - 0.78 * rise ** 0.7))
    smoke *= smooth(1012, 985, yy) * smooth(0.22, 0.80, noise((h, w), "smoke", 1.7, low=4) + 0.14)
    ink = np.maximum(ink, np.clip(smoke, 0, 1) * 0.60)

    # What is left of the village: a few thatched roofs and bare posts in the mist.
    ruins = Image.new("L", (w * 2, h * 2), 0)
    pen = ImageDraw.Draw(ruins)
    for rx, ry, s in ((1040, 1004, 1.0), (1135, 1012, 1.25), (1262, 1008, 1.1), (1372, 1014, 0.9)):
        ridge_line = [(rx + px * s) * 2 for px in (-46, -17, 15, 44)]
        pen.polygon([(ridge_line[0], ry * 2), (ridge_line[1], (ry - 27 * s) * 2), (ridge_line[2], (ry - 25 * s) * 2), (ridge_line[3], ry * 2)], fill=255)
        pen.rectangle([(rx - 33 * s) * 2, ry * 2 - 2, (rx + 32 * s) * 2, (ry + 15 * s) * 2], fill=235)
    for px, tall in ((1312, 40), (1326, 28), (1196, 34), (1424, 22), (992, 30)):
        pen.line([(px * 2, 1026 * 2), ((px + 3) * 2, (1026 - tall) * 2)], fill=235, width=6)
    ink = np.maximum(ink, np.asarray(ruins.resize((w, h), Image.LANCZOS), dtype=np.float32) / 255.0 * 0.52 * smooth(1034, 1000, yy) * (0.7 + 0.5 * grain))

    # Foreground: the bank with the pole, drawn at double size and reduced for clean edges.
    big = Image.new("L", (w * 2, h * 2), 0)
    pen = ImageDraw.Draw(big)
    generator = rng("grass")
    bank = 1290 - hump(2760, 760, 175) - hump(3440, 500, 90) + hump(1500, 560, 90) + line_noise(w, "bank", 2.2, 2) * 7
    ground = lambda px: float(bank[int(np.clip(px, 0, w - 1))])
    pole = 2500
    foot, top = ground(pole) + 20, 190
    # A bamboo pole that bends with the wind: thinner towards the top, with its nodes.
    bend = lambda t: (pole + 52 * t ** 2.4, foot + (top - foot) * t)
    spine = [bend(t) for t in np.linspace(0, 1, 60)]
    for index in range(59):
        pen.line([(spine[index][0] * 2, spine[index][1] * 2), (spine[index + 1][0] * 2, spine[index + 1][1] * 2)], fill=255, width=int(24 - index * 0.27))
    for t in np.linspace(0.05, 0.95, 13):
        cx, cy = bend(t)
        reach = 8.5 - t * 4.0
        pen.line([((cx - reach) * 2, cy * 2), ((cx + reach) * 2, cy * 2)], fill=255, width=7)
    tip = spine[-1][0]
    pen.line([((tip - 26) * 2, (top + 26) * 2), ((tip + 150) * 2, (top + 52) * 2)], fill=255, width=12)
    pen.line([((tip - 9) * 2, (top + 18) * 2), ((tip + 9) * 2, (top + 40) * 2)], fill=255, width=16)
    # The cloth was torn off: only shreds hang from the arm and from the loops along the pole.
    def shred(x0, y0, length, wide, lift, seed):
        generator = rng(f"shred{seed}")
        for _ in range(int(wide * 1.6)):
            offset, reach = generator.uniform(0, wide), length * generator.uniform(0.35, 1.0)
            points = []
            for t in np.linspace(0, 1, 18):
                wave = np.sin(t * 5.0 + seed) * 9 * t
                points.append(((x0 + offset * (1 - t * 0.45) + reach * lift * t ** 1.3) * 2, (y0 + offset * 0.15 + reach * (1 - lift * 0.55) * t + wave) * 2))
            pen.line(points, fill=int(generator.integers(120, 235)), width=int(generator.integers(2, 7)))
    shred(tip + 8, top + 34, 330, 26, 0.62, 1)
    shred(tip + 66, top + 42, 120, 16, 0.80, 2)
    shred(tip + 112, top + 48, 235, 30, 0.74, 3)
    for index, t in enumerate((0.80, 0.63, 0.46, 0.30)):
        cx, cy = bend(t)
        shred(cx + 3, cy, (70, 120, 52, 84)[index], 5, 0.86, 5 + index)
    stand = pole + 205
    farmer(pen, stand * 2, (ground(stand) + 14) * 2, 2.45)
    for _ in range(330):
        px = generator.random() * (w + 200) - 100
        depth = generator.random()
        clear = abs(px - stand) < 70 + generator.random() * 150
        tuft(pen, generator, px * 2, (ground(px) + 24 + depth * 90) * 2, (62 if clear else 150) * (0.5 + 0.7 * depth), 2.0, not clear and generator.random() < 0.42)
    front = np.asarray(big.resize((w, h), Image.LANCZOS), dtype=np.float32) / 255.0
    earth = np.clip(yy - bank[None, :] - 8, 0, 1) * (0.78 + 0.34 * (noise((h, w), "earth", 1.4, (1.0, 5.0), low=6) - 0.5))
    front = np.maximum(front * (0.90 + 0.25 * (grain - 0.5)), earth)
    front *= mix(0.62, 1.0, smooth(1250, 1900, xx))      # paler on the left, under the menu
    ink = np.maximum(ink, front * 0.94)

    # A few birds over the fort.
    birds = Image.new("L", (w, h), 0)
    pen = ImageDraw.Draw(birds)
    for bx, by, s in ((1900, 300, 13), (1962, 268, 10), (2010, 322, 11), (2110, 250, 8), (1840, 246, 8)):
        pen.line([(bx - s * 1.5, by - s * 0.5), (bx - s * 0.4, by - s * 0.12), (bx, by + s * 0.2), (bx + s * 0.5, by - s * 0.3), (bx + s * 1.6, by - s * 0.75)], fill=210, width=3, joint="curve")
    ink = np.maximum(ink, blur(np.asarray(birds, dtype=np.float32) / 255.0, 0.7) * 0.7)

    tile = paper_field((720, 860), "titlepaper")
    colour = PAPER * np.tile(tile, (2, 4))[..., None] * (1.0 - 0.16 * smooth(0.55, 1.25, np.hypot((xx - w / 2) / (w / 2), (yy - h / 2) / (h / 2))))[..., None]
    # The one colour in the picture: embers behind the smoke.
    ember = np.exp(-((xx - 1215) / 250) ** 2 - ((yy - 990) / 46) ** 2) * smooth(0.30, 0.85, noise((h, w), "ember", 1.6, (1.0, 2.0), low=5))
    colour = mix(colour, np.array([0.72, 0.20, 0.10]), np.clip(ember * 0.80, 0, 0.8)[..., None])
    save(OUT / "T_UiTitle.png", mix(colour, INK, np.clip(ink, 0, 1)[..., None]))


def ferry_scene():
    """The crossing: black water, a lantern on an empty boat, and a far bank that is not quite there."""
    h, w = 1080, 2580
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    horizon = 560.0
    sky = 0.055 + 0.075 * np.exp(-np.abs(yy - horizon) / 150.0)
    sky = sky * (0.80 + 0.55 * noise((h, w), "ferrysky", 2.3, (1.0, 4.0), low=2))
    shore = horizon - 26 + line_noise(w, "shore", 2.1, 2) * 9 - firs(w, "shorefirs", 34, 5, 38)
    bank = np.clip(yy - shore[None, :], 0, 1) * np.clip(horizon - yy, 0, 1)
    light = sky * (1.0 - bank * 0.70)
    ripple = noise((h, w), "ferrywater", 0.9, (1.0, 26.0), low=3)
    near = np.clip((yy - horizon) / (h - horizon), 0, 1)
    water = 0.030 + 0.10 * smooth(0.62, 0.86, ripple) * (1.0 - near * 0.6) + 0.05 * np.exp(-near * 9.0)
    light = np.where(yy > horizon, water, light)
    mist = np.exp(-((yy - horizon - 14) / 44.0) ** 2) * (0.35 + 0.9 * (noise((h, w), "ferrymist", 2.2, (1.0, 7.0), low=2) - 0.3))
    light = light + np.clip(mist, 0, 1) * 0.12

    bx, by = 1720.0, 668.0
    boat = Image.new("L", (w * 2, h * 2), 0)
    pen = ImageDraw.Draw(boat)
    P = lambda *points: [((bx + px) * 2, (by + py) * 2) for px, py in points]
    pen.polygon(P((-168, -20), (-150, 6), (-120, 20), (110, 22), (158, 4), (196, -32), (150, -14), (100, -4), (-110, -2)), fill=255)
    pen.line(P((-96, -4), (-96, -92)), fill=255, width=7)
    pen.line(P((-98, -90), (-66, -96)), fill=255, width=6)
    pen.line(P((160, -14), (60, -150)), fill=255, width=7)
    shape = np.asarray(boat.resize((w, h), Image.LANCZOS), dtype=np.float32) / 255.0
    light = light * (1.0 - shape * 0.92)
    lx, ly = bx - 66, by - 76
    lantern = np.clip(1.0 - np.maximum(np.abs(xx - lx) / 9.5, np.abs(yy - ly) / 14.0), 0, 1) ** 0.45
    glow = np.exp(-np.hypot(xx - lx, (yy - ly) * 1.15) / 62.0) * 0.52 + np.exp(-np.hypot(xx - lx, yy - ly) / 300.0) * 0.12
    column = np.exp(-((xx - lx) / (12 + near * 120)) ** 2) * (yy > by + 16) * smooth(0.44, 0.80, ripple) * np.exp(-near * 2.6) * 0.75
    cool, warm = np.array([0.80, 0.90, 1.0]), np.array([1.0, 0.60, 0.26])
    colour = light[..., None] * cool + (glow * (1.0 - shape * 0.55) + column + lantern * 0.9)[..., None] * warm
    colour *= (0.96 + 0.10 * (noise((h, w), "ferrygrain", 0.3) - 0.5))[..., None]
    save(OUT / "T_UiFerry.png", np.clip(colour, 0, 1))


JOBS = {
    "Paper": paper, "Lacquer": lacquer, "Tag": tag, "Stroke": strokes, "Bar": bar, "Wash": wash, "Band": band, "Ring": ring, "Vignette": vignette,
    "Desk": desk, "Crease": crease, "Lamp": lamp, "Brush": writing_brush, "Hand": hand_shadow, "Cloth": cloth, "Fold": fold, "Glow": glow, "Thumb": thumb,
    "Icons": icons, "Logo": logo, "Seals": seals, "Title": title_scene, "Ferry": ferry_scene,
    "Card": lambda: sheet("T_UiCard.png", (1024, 640), "card"),
    "Letter": lambda: sheet("T_UiLetter.png", (768, 1280), "letter", 18, 2.0, 0.24),
}

if __name__ == "__main__":
    OUT.mkdir(exist_ok=True)
    words = [w.lower() for w in sys.argv[1:]]
    for name, job in JOBS.items():
        if not words or any(w in name.lower() for w in words):
            job()
            print("painted", name)
