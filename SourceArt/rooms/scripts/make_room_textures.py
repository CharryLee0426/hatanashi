#!/usr/bin/env python3
"""Textures that only the rooms use. Needs numpy and Pillow.

  python3 SourceArt/rooms/scripts/make_room_textures.py            draw the original textures, download missing CC0 ones and check their SHA-256
  python3 SourceArt/rooms/scripts/make_room_textures.py --check    only check the downloaded files

The CC0 sources are pinned in SourceArt/rooms/cc0.json. Everything else here is drawn by this script: leaf cut-outs, tileable noise, water waves, cedar bark.
"""
import hashlib
import json
import math
import sys
import urllib.request
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOMS = Path(__file__).resolve().parents[1]
OUT = ROOMS / "textures"
PINS = ROOMS / "cc0.json"
HOST = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/"
SUFFIX = {"D": "diff", "N": "nor_dx", "ORM": "arm"}


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def cc0(check_only):
    pins, bad = json.loads(PINS.read_text()), []
    for name, entry in pins["textures"].items():
        for slot, kind in SUFFIX.items():
            path = OUT / ("T_%s_%s.jpg" % (name, slot))
            if not path.exists() and not check_only:
                url = "%s%s/%s_%s_2k.jpg" % (HOST, entry["asset"], entry["asset"], kind)
                request = urllib.request.Request(url, headers={"User-Agent": "art-asset-fetch/1.0"})
                with urllib.request.urlopen(request, timeout=60) as answer:
                    if not answer.url.startswith("https://dl.polyhaven.org/"):
                        raise SystemExit("refusing " + answer.url)
                    path.write_bytes(answer.read(64 << 20))
            found = sha256(path) if path.exists() else "missing"
            pinned = entry.setdefault("sha256", {}).get(slot)
            if pinned is None and "--pin" in sys.argv:
                entry["sha256"][slot] = found
            elif found != pinned:
                bad.append("%s: %s instead of %s" % (path.name, found, pinned))
    if "--pin" in sys.argv:
        PINS.write_text(json.dumps(pins, indent=1) + "\n")
    if bad:
        raise SystemExit("\n".join(bad))


# Leaves -------------------------------------------------------------------------------------------------------------
SCALE = 4


class Sheet:
    """Four cells of 512 pixels. Drawn four times larger, then reduced."""

    def __init__(self):
        side = 1024 * 2
        self.side = side
        self.colour = Image.new("RGB", (side, side), (0, 0, 0))
        self.normal = Image.new("RGB", (side, side), (128, 128, 255))
        self.alpha = Image.new("L", (side, side), 0)
        self.pens = [ImageDraw.Draw(image) for image in (self.colour, self.normal, self.alpha)]

    def shape(self, cell, points, colour, tilt=(0.0, 0.0)):
        """points in cell units: x -0.5..0.5, y 0..1 upwards from the stem."""
        half = self.side / 2
        ox, oy = (cell % 2 + 0.5) * half, self.side - (cell // 2) * half
        P = [(ox + max(-0.495, min(0.495, x)) * half, oy - max(0.0, min(0.985, y)) * half) for x, y in points]
        rgb = tuple(int(255 * max(0, min(1, c)) ** (1 / 2.2)) for c in colour)
        n = np.array([tilt[0], tilt[1], 1.0])
        n /= np.linalg.norm(n)
        for pen, fill in zip(self.pens, (rgb, tuple(int(127.5 + 127.5 * v) for v in n), 255)):
            pen.polygon(P, fill=fill)

    def save(self, name):
        alpha = self.alpha.resize((1024, 1024), Image.LANCZOS)
        solid = np.asarray(self.alpha.resize((1024, 1024), Image.BOX), float)[..., None] / 255
        for suffix, image in (("D", self.colour), ("N", self.normal)):
            small = np.asarray(image.resize((1024, 1024), Image.BOX), float)
            spread, weight = small * 0, solid * 0        # carry colour outwards so that mipmaps do not turn dark at the edges
            for radius in (0, 2, 6, 18, 60):
                blur = lambda a: np.asarray(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(radius)), float)
                w = blur((solid[..., 0] > 0.6) * 255.0)[..., None] / 255
                c = blur(np.where(solid > 0.6, small, 0))
                fill = np.where(w > 0.02, c / np.maximum(w, 0.02), 0)
                spread = np.where(weight > 0, spread, fill)
                weight = np.maximum(weight, w > 0.02)
            mean = small[solid[..., 0] > 0.9].mean(0)
            rgb = np.where(weight > 0, spread, mean).clip(0, 255).astype(np.uint8)
            out = Image.fromarray(rgb)
            if suffix == "D":
                out.putalpha(alpha)
                out.save(OUT / (name + "_D.png"), optimize=True)
            else:
                out.save(OUT / (name + "_N.jpg"), quality=92)


def leaf(sheet, g, cell, base, angle, length, width, green, bend=0.0, belly=0.40):
    """One leaf as two halves that catch the light differently, with a pale midrib."""
    t = np.linspace(0, 1, 15)
    a = angle + bend * t
    step = length / 14
    x = base[0] + np.concatenate([[0], np.cumsum(np.sin(a[1:]) * step)])
    y = base[1] + np.concatenate([[0], np.cumsum(np.cos(a[1:]) * step)])
    w = width * (np.sin(math.pi * t ** (math.log(0.5) / math.log(belly))) ** 0.85)
    nx, ny = np.cos(a), -np.sin(a)
    tint = np.array(green) * g.uniform(0.72, 1.30) * np.array([g.uniform(0.9, 1.25), 1, g.uniform(0.8, 1.1)])
    lean = g.normal(0, 0.25, 2)
    for side in (-1, 1):
        edge = list(zip(x + side * nx * w / 2, y + side * ny * w / 2))
        sheet.shape(cell, list(zip(x, y)) + edge[::-1], tint * (1.10 if side > 0 else 0.86), (side * nx[7] * 0.45 + lean[0], -side * ny[7] * 0.45 + lean[1]))
    rib = 0.0022
    sheet.shape(cell, list(zip(x - nx * rib, y - ny * rib)) + list(zip(x + nx * rib, y + ny * rib))[::-1], tint * 1.55)


def stem(sheet, cell, P, width, colour):
    P = np.asarray(P, float)
    d = np.gradient(P, axis=0)
    n = np.stack([d[:, 1], -d[:, 0]], -1) / np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-6)
    w = np.linspace(width, width * 0.35, len(P))[:, None] / 2
    sheet.shape(cell, [tuple(p) for p in P - n * w] + [tuple(p) for p in (P + n * w)[::-1]], colour)


def curve(p, angle, length, bend, n=14):
    a = angle + bend * np.linspace(0, 1, n)
    return np.stack([p[0] + np.cumsum(np.sin(a)) * length / n, p[1] + np.cumsum(np.cos(a)) * length / n], -1)


def bamboo_leaves():
    sheet = Sheet()
    for cell in range(4):
        g = np.random.default_rng(40 + cell)
        broad = cell > 1          # the upper row is low bamboo grass with wider leaves and dry edges
        green = (0.110, 0.150, 0.040) if not broad else (0.085, 0.125, 0.045)
        main = curve((0, 0), g.uniform(-.06, .06), 0.62, g.uniform(-.3, .3))
        stem(sheet, cell, main, 0.012, (0.14, 0.15, 0.06))
        for k in range(9 if not broad else 7):
            p = main[min(len(main) - 1, 2 + k * 2 if not broad else 1 + k * 2)]
            side = 1 if k % 2 else -1
            twig = curve(p, side * g.uniform(0.5, 1.0), g.uniform(0.10, 0.20), side * 0.2)
            stem(sheet, cell, twig, 0.006, (0.14, 0.15, 0.06))
            for j in range(4 if not broad else 2):
                a = side * g.uniform(0.35, 1.5) + g.normal(0, 0.25)
                dry = g.random() < 0.12
                leaf(sheet, g, cell, twig[-1] - (twig[-1] - twig[0]) * 0.18 * j, a, g.uniform(0.20, 0.32) * (1.15 if broad else 1), g.uniform(0.026, 0.038) * (2.0 if broad else 1),
                     (0.24, 0.19, 0.08) if dry else green, side * g.uniform(0.1, 0.6), 0.30)
        for j in range(3):
            leaf(sheet, g, cell, main[-1], g.uniform(-.6, .6), g.uniform(0.22, 0.32), 0.034 * (2 if broad else 1), green, g.uniform(-.4, .4), 0.30)
    sheet.save("T_RoomBambooLeaf")


def bush_leaves():
    sheet = Sheet()
    for cell in range(4):
        g = np.random.default_rng(80 + cell)
        if cell < 2:          # evergreen twig
            main = curve((0, 0), g.uniform(-.08, .08), 0.78, g.uniform(-.25, .25), 20)
            stem(sheet, cell, main, 0.018, (0.10, 0.075, 0.045))
            for k in range(16):
                p, side = main[min(19, 2 + k)], 1 if k % 2 else -1
                twig = curve(p, side * g.uniform(0.6, 1.1), g.uniform(0.12, 0.30) * (1.1 - k / 24), side * 0.15)
                stem(sheet, cell, twig, 0.008, (0.10, 0.08, 0.045))
                for j in range(5):
                    f = twig[min(len(twig) - 1, 2 + j * 3)]
                    a = side * g.uniform(0.2, 1.7) + g.normal(0, 0.35)
                    old = g.random()
                    green = (0.30, 0.10, 0.035) if old < 0.10 else (0.17, 0.15, 0.045) if old < 0.28 else (0.060, 0.095, 0.030)
                    leaf(sheet, g, cell, f, a, g.uniform(0.09, 0.145), g.uniform(0.040, 0.060), green, g.uniform(-.3, .3), 0.45)
        else:                 # fern frond, half gone to autumn
            main = curve((0, 0), g.uniform(-.05, .05), 0.96, g.uniform(-.25, .25), 40)
            stem(sheet, cell, main, 0.014, (0.11, 0.085, 0.04))
            for k in range(3, 39):
                reach = 0.40 * math.sin(math.pi * min(1, (k - 1) / 40) ** 0.75) + 0.02
                for side in (-1, 1):
                    a = side * (1.25 - 0.45 * k / 40)
                    pinna = curve(main[k], a, reach, -side * 0.35, 12)
                    brown = g.random() < 0.22
                    green = (0.20, 0.12, 0.045) if brown else (0.085, 0.125, 0.035)
                    stem(sheet, cell, pinna, 0.005, (0.12, 0.10, 0.04))
                    for j in range(1, 12):
                        for s in (-1, 1):
                            leaf(sheet, g, cell, pinna[j], a + s * 1.05, 0.032 * (1.15 - j / 14) * (0.4 + reach * 2), 0.013, green, 0, 0.35)
    sheet.save("T_RoomBushLeaf")


# Tileable fields ------------------------------------------------------------------------------------------------------
def field(size, seed, low, high, power):
    """Noise that repeats without a seam: random waves with whole-number frequencies between low and high per tile."""
    g = np.random.default_rng(seed)
    f = np.fft.fftfreq(size, 1 / size)
    r = np.hypot(*np.meshgrid(f, f, indexing="ij"))
    amplitude = np.where((r >= low) & (r <= high), np.maximum(r, 1) ** -power, 0)
    F = amplitude * np.exp(2j * math.pi * g.random((size, size)))
    v = np.real(np.fft.ifft2(F))
    return v / v.std()


def noise():
    size = 512
    squash = lambda v: np.clip(0.5 + v / 5.2, 0, 1)
    cloud = squash(field(size, 1, 1, 60, 1.7))
    fine = squash(field(size, 2, 10, 160, 1.1))
    ridge = 1 - np.clip(np.abs(field(size, 3, 2, 40, 1.4)) / 1.8, 0, 1)
    Image.fromarray((np.stack([cloud, fine, ridge], -1) * 255).astype(np.uint8)).save(OUT / "T_RoomNoise.png", optimize=True)


def water():
    size = 512
    h = field(size, 7, 2, 90, 1.75) + 0.35 * np.abs(field(size, 8, 5, 60, 1.6))
    dx, dy = np.roll(h, -1, 0) - np.roll(h, 1, 0), np.roll(h, -1, 1) - np.roll(h, 1, 1)
    n = np.stack([-dy * 2.4, -dx * 2.4, np.ones_like(h)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    Image.fromarray((n * 127.5 + 127.5).astype(np.uint8)).save(OUT / "T_RoomWater_N.png", optimize=True)


def stretched(size, seed, across, along, power=1.0):
    """field() with its own range of frequencies for each direction, for anything that runs along a trunk."""
    g = np.random.default_rng(seed)
    f = np.abs(np.fft.fftfreq(size, 1 / size))
    v, u = np.meshgrid(f, f, indexing="ij")
    r = np.hypot(u / across, v / along)
    amplitude = np.where((r > 0) & (r <= 3), np.minimum(1, r * 2) / np.maximum(r, 0.5) ** power, 0) * np.exp(-r * 0.7)
    out = np.real(np.fft.ifft2(amplitude * np.exp(2j * math.pi * g.random((size, size)))))
    return out / out.std()


def cedar_bark():
    """Bark of the sugi: long fibrous strips side by side, each a little loose at its ends, with dark clefts between them. The tile is 1.4 m, the trunk runs along the rows."""
    size, strips = 2048, 44
    y, x = np.meshgrid(np.arange(size) / size, np.arange(size) / size, indexing="ij")
    across = x * strips + 0.30 * stretched(size, 21, 6, 1) + 0.07 * stretched(size, 22, 30, 4)
    strip, inside = np.floor(across), across - np.floor(across)
    g = np.random.default_rng(23)
    count = strips + 6
    draw = lambda low, high: g.uniform(low, high, count)[(strip % strips).astype(int)]
    # Every strip breaks off once or twice within the tile. Its lower end stands away from the trunk, the next one begins underneath.
    along = y * np.where(draw(0, 1) < 0.5, 1, 2) + draw(0, 1) + 0.05 * stretched(size, 24, 60, 6)
    piece = along - np.floor(along)
    tone = np.random.default_rng(25).random((count, 4))[(strip % strips).astype(int), (np.floor(along) % 3).astype(int)]
    lifted = np.clip((piece - 0.86) / 0.14, 0, 1) ** 2 * 0.45 - np.clip((0.03 - piece) / 0.03, 0, 1) * 0.35
    side = np.minimum(inside, 1 - inside)
    wide = np.clip(0.10 + 0.075 * stretched(size, 29, 40, 5), 0.012, 0.3)              # a cleft opens and closes on its way up
    cleft = np.clip(side / wide, 0, 1)
    split = lambda seed, across, along, width: np.clip(np.abs(stretched(size, seed, across, along, 0.7)) / width, 0, 1)      # short cracks between the fibres
    crack = split(30, 70, 2.5, 0.30) * (0.45 + 0.55 * split(31, 170, 5, 0.35))
    fibre, thread = stretched(size, 26, 150, 5, 0.6), stretched(size, 27, 420, 16, 0.5)
    height = 0.75 * cleft ** 0.6 + 0.25 * (1 - (2 * inside - 1) ** 2) + 0.28 * draw(-1, 1) + lifted * cleft + 0.22 * crack + 0.10 * fibre + 0.05 * thread
    dark = np.clip(0.26 + 0.74 * cleft ** 0.75 + 0.30 * lifted, 0.12, 1.1) * (0.50 + 0.50 * crack)
    value = np.clip((0.50 + 0.20 * tone + 0.075 * fibre + 0.055 * thread) * dark, 0.02, 1)
    grey = np.clip(0.45 + 0.30 * stretched(size, 28, 9, 4) + 0.35 * (tone - 0.5) + 0.25 * lifted, 0, 1)[..., None]
    colour = value[..., None] * ((1 - grey) * np.array([1.12, 0.86, 0.68]) + grey * np.array([0.98, 0.96, 0.92]))
    save = lambda array, name: Image.fromarray((np.clip(array, 0, 1) * 255 + 0.5).astype(np.uint8)).save(OUT / name, quality=90)
    save(colour ** (1 / 2.2), "T_RoomBarkCedar_D.jpg")
    metre = 0.011 * size / 1.4               # the clefts are about a centimetre deep
    dy, dx = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * metre / 2, (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * metre / 2
    n = np.stack([-dx, -dy, np.ones_like(dx)], -1)          # rows run down, as DirectX normals want it
    save(n / np.linalg.norm(n, axis=-1, keepdims=True) / 2 + 0.5, "T_RoomBarkCedar_N.jpg")
    save(np.stack([np.clip(0.35 + 0.65 * cleft ** 0.5, 0, 1), np.clip(0.88 + 0.05 * fibre - 0.05 * tone, 0, 1), np.zeros_like(cleft)], -1), "T_RoomBarkCedar_ORM.jpg")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    check_only = "--check" in sys.argv
    cc0(check_only)
    if not check_only:
        for draw in (bamboo_leaves, bush_leaves, noise, water, cedar_bark):
            draw()
    print("room textures: " + ("checked" if check_only else "written"))


if __name__ == "__main__":
    main()
