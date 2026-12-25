"""Make textures from downloaded maps. Run by Tools/Art/fetch_cc0.py with a JSON job list:

  {"op": "pack", "out": path, "roughness": path, "occlusion": path or null, "metalness": path or null}
      ambientCG ships separate maps; Unreal wants occlusion, roughness and metalness in one.
  {"op": "resize", "out": path, "source": path, "size": [width, height]}
      Unreal builds no mipmaps for textures whose sides are not powers of two.
"""
import json
import sys
from pathlib import Path

import bpy
import numpy as np

QUALITY = 92


def load(path):
    image = bpy.data.images.load(str(path))
    image.colorspace_settings.name = "Non-Color"      # keep the stored values as they are
    pixels = np.empty(len(image.pixels), np.float32)
    image.pixels.foreach_get(pixels)
    size = tuple(image.size)
    return size, pixels.reshape(size[1], size[0], -1)


def save(path, pixels):
    height, width = pixels.shape[:2]
    out = np.ones((height, width, 4), np.float32)
    out[..., :3] = pixels[..., :3]
    image = bpy.data.images.new("out", width, height)
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(out.ravel())
    image.filepath_raw, image.file_format = str(path), "JPEG"
    image.save(quality=QUALITY)


def pack(job):
    size, rough = load(job["roughness"])
    channel = lambda key, value: load(job[key])[1][..., 0] if job.get(key) else np.full(size[::-1], value, np.float32)
    save(job["out"], np.stack([channel("occlusion", 1.0), rough[..., 0], channel("metalness", 0.0)], -1))


def resample(pixels, count):
    """Linear resampling along the first axis for tiling textures: samples wrap around the border."""
    n = len(pixels)
    at = (np.arange(count) + 0.5) * n / count - 0.5
    low = np.floor(at).astype(int)
    part = (at - low).astype(np.float32).reshape(-1, 1, 1)
    return pixels[low % n] * (1 - part) + pixels[(low + 1) % n] * part


def resize(job):
    _, pixels = load(job["source"])
    width, height = job["size"]
    save(job["out"], resample(resample(pixels, height).swapaxes(0, 1), width).swapaxes(0, 1))


for item in json.loads(Path(sys.argv[sys.argv.index("--") + 1]).read_text()):
    dict(pack=pack, resize=resize)[item["op"]](item)
