"""Small drawing kit behind build_art.py: tileable noise, signed distances and brush strokes, in plain numpy."""
import zlib

import numpy as np
from PIL import Image


def rng(name):
    return np.random.default_rng(zlib.crc32(name.encode()))


def smooth(low, high, value):
    t = np.clip((value - low) / (high - low), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def mix(a, b, t):
    return a + (b - a) * t


def noise(shape, name, beta=2.0, stretch=(1.0, 1.0), low=1.0):
    """Fractal noise that tiles, scaled to about 0..1 with a mean of 0.5. `stretch` lengthens the grain along (y, x)."""
    h, w = shape
    fy = np.fft.fftfreq(h)[:, None] * h * stretch[0]
    fx = np.fft.rfftfreq(w)[None, :] * w * stretch[1] * h / w
    f = np.sqrt(fy * fy + fx * fx)
    f[0, 0] = 1.0
    spectrum = np.fft.rfft2(rng(name).standard_normal(shape)) / np.maximum(f, low) ** (beta / 2.0 + 0.5)
    spectrum[0, 0] = 0.0
    field = np.fft.irfft2(spectrum, s=shape)
    return np.clip(0.5 + field / (field.std() * 6.0), 0.0, 1.0)


def line_noise(count, name, beta=2.0, low=1.0):
    """One-dimensional tiling noise with a mean of 0 and a deviation of 1."""
    f = np.fft.rfftfreq(count) * count
    f[0] = 1.0
    spectrum = np.fft.rfft(rng(name).standard_normal(count)) / np.maximum(f, low) ** (beta / 2.0)
    spectrum[0] = 0.0
    field = np.fft.irfft(spectrum, n=count)
    return field / field.std()


def blur(field, sigma, wrap=False):
    pad = 0 if wrap else int(sigma * 3) + 1
    padded = np.pad(field, pad, mode="edge") if pad else field
    h, w = padded.shape
    kernel = np.exp(-2.0 * (np.pi * sigma) ** 2 * (np.fft.fftfreq(h)[:, None] ** 2 + np.fft.rfftfreq(w)[None, :] ** 2))
    out = np.fft.irfft2(np.fft.rfft2(padded) * kernel, s=padded.shape)
    return out[pad:h - pad, pad:w - pad] if pad else out


# --- Signed distances: negative inside. Coordinates run from -1 to 1, y down. ----------------------------------------------

class Icon:
    def __init__(self, size=256, rough=0.012, name="icon"):
        self.size = size
        step = 2.0 / size
        axis = np.arange(size) * step - 1.0 + step / 2.0
        self.x, self.y = np.meshgrid(axis, axis)
        if rough:
            self.x = self.x + (noise((size, size), name + "x", 1.6, low=6) - 0.5) * rough * 4.0
            self.y = self.y + (noise((size, size), name + "y", 1.6, low=6) - 0.5) * rough * 4.0
        self.step = step

    def circle(self, cx, cy, r):
        return np.hypot(self.x - cx, self.y - cy) - r

    def ellipse(self, cx, cy, rx, ry):
        return (np.hypot((self.x - cx) / rx, (self.y - cy) / ry) - 1.0) * min(rx, ry)

    def box(self, cx, cy, hx, hy, r=0.0):
        dx, dy = np.abs(self.x - cx) - hx + r, np.abs(self.y - cy) - hy + r
        return np.hypot(np.maximum(dx, 0), np.maximum(dy, 0)) + np.minimum(np.maximum(dx, dy), 0) - r

    def line(self, ax, ay, bx, by, ra, rb=None):
        rb = ra if rb is None else rb
        dx, dy = bx - ax, by - ay
        t = np.clip(((self.x - ax) * dx + (self.y - ay) * dy) / (dx * dx + dy * dy), 0.0, 1.0)
        return np.hypot(self.x - ax - dx * t, self.y - ay - dy * t) - mix(ra, rb, t)

    def path(self, points, ra, rb=None):
        """A stroke through the points whose half width goes from ra to rb."""
        rb = ra if rb is None else rb
        n = len(points) - 1
        out = np.full_like(self.x, 9.0)
        for i in range(n):
            out = np.minimum(out, self.line(*points[i], *points[i + 1], mix(ra, rb, i / n), mix(ra, rb, (i + 1) / n)))
        return out

    def arc(self, cx, cy, r, start, end, ra, rb=None, squash=1.0, steps=40):
        angles = np.radians(np.linspace(start, end, steps + 1))
        return self.path([(cx + r * np.cos(a), cy + r * np.sin(a) * squash) for a in angles], ra, rb)

    def swell(self, points, width):
        """A stroke that is thin at both ends."""
        n = len(points) - 1
        half = [width * np.sin(np.pi * (0.06 + 0.88 * i / n)) for i in range(n + 1)]
        out = np.full_like(self.x, 9.0)
        for i in range(n):
            out = np.minimum(out, self.line(*points[i], *points[i + 1], half[i], half[i + 1]))
        return out

    def poly(self, points):
        inside = np.zeros_like(self.x, dtype=bool)
        distance = np.full_like(self.x, 9.0)
        for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1]):
            distance = np.minimum(distance, self.line(ax, ay, bx, by, 0.0))
            crosses = (ay > self.y) != (by > self.y)
            with np.errstate(divide="ignore", invalid="ignore"):
                inside ^= crosses & (self.x < (bx - ax) * (self.y - ay) / (by - ay) + ax)
        return np.where(inside, -distance, distance)

    def mask(self, distance):
        return np.clip(0.5 - distance / (self.step * 1.5), 0.0, 1.0)


def union(*fields):
    out = fields[0]
    for field in fields[1:]:
        out = np.minimum(out, field)
    return out


def cut(field, *holes):
    for hole in holes:
        field = np.maximum(field, -hole)
    return field


# --- Brush -----------------------------------------------------------------------------------------------------------------

def stroke_field(shape, points, half_widths, name, dry=0.5, grain=1.0):
    """Coverage of one brush stroke in pixels. The bristles run along the path and thin out towards its end."""
    h, w = shape
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    points = np.asarray(points, dtype=np.float32)
    lengths = np.hypot(*np.diff(points, axis=0).T)
    total = lengths.sum()
    best = np.full(shape, 1e9, dtype=np.float32)
    along = np.zeros(shape, dtype=np.float32)
    across = np.zeros(shape, dtype=np.float32)
    run = 0.0
    for (ax, ay), (bx, by), length in zip(points[:-1], points[1:], lengths):
        dx, dy = (bx - ax) / length, (by - ay) / length
        t = np.clip((xx - ax) * dx + (yy - ay) * dy, 0.0, length)
        distance = np.hypot(xx - ax - dx * t, yy - ay - dy * t)
        side = (xx - ax) * -dy + (yy - ay) * dx
        closer = distance < best
        best = np.where(closer, distance, best)
        along = np.where(closer, (run + t) / total, along)
        across = np.where(closer, np.sign(side) * distance, across)
        run += length
    width = np.interp(along, np.linspace(0.0, 1.0, len(half_widths)), half_widths).astype(np.float32)
    v = across / np.maximum(width, 1e-3)
    # Bristle pattern: fine across the stroke, long along it.
    table = noise((256, 1024), name + "bristle", 1.1, (1.0, 14.0), low=3)
    row = np.clip(((v * 0.5 + 0.5) * 255.0 * grain) % 256, 0, 255).astype(int)
    column = np.clip(along * 1023, 0, 1023).astype(int)
    bristle = table[row, column]
    wobble = (line_noise(1024, name + "edge", 2.2, 3)[column]) * 0.035
    dryness = dry * smooth(0.15, 1.0, along) ** 1.4 + 0.10
    body = smooth(1.0 + wobble, 0.93 + wobble, np.abs(v))
    ink = smooth(dryness - 0.10, dryness + 0.12, bristle + 0.30 * (1.0 - np.abs(v)) * (1.0 - dry * along))
    return body * ink


# --- Files -----------------------------------------------------------------------------------------------------------------

def save(path, colour, alpha=None):
    """colour: (h, w, 3) or a grey field, 0..1. A fixed dither hides banding in the slow gradients."""
    if colour.ndim == 2:
        colour = np.repeat(colour[..., None], 3, axis=2)
    dither = rng("dither").random(colour.shape[:2])[..., None] - 0.5
    data = np.clip(colour * 255.0 + dither + 0.5, 0, 255).astype(np.uint8)
    if alpha is not None:
        a = np.clip(alpha * 255.0 + np.where((alpha > 0.002) & (alpha < 0.998), dither[..., 0], 0.0) + 0.5, 0, 255).astype(np.uint8)
        data = np.dstack([data, a])
    Image.fromarray(data).save(path, optimize=True)


def save_mask(path, alpha):
    save(path, np.ones(alpha.shape), alpha)
