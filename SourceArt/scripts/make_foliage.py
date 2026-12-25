"""Model Japanese cedar twigs needle by needle and render them to T_CedarSpray_{D,N,ORM}: four sprays in a 2 x 2 sheet.

Blender -b --factory-startup --python SourceArt/scripts/make_foliage.py

Alpha is the cut-out. The tree cards in assets_environment.py use one cell each, with the twig's base at the bottom edge.
"""
import math
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy
import numpy as np

import hata_scene as hs
from hata_mesh import catmull, frame, rng, unit

sys.path.insert(0, str(hs.ROOT / "Tools" / "Art"))
from asset_csv import record_built

SIZE = 1024
CELL = 0.62          # metres covered by one cell


def cord(P, r0, key, V, C):
    """A shoot: needles in a spiral around the path, curved towards the tip. Appends triangles and colours."""
    g = rng("cord", key)
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
    n = max(8, int(s[-1] * 1500))
    at = np.sort(g.uniform(0, s[-1], n))
    f = at / s[-1]
    base = np.stack([np.interp(at, s, P[:, k]) for k in range(3)], -1)
    ahead = np.stack([np.interp(np.minimum(at + 0.004, s[-1] + 0.004), s, P[:, k]) for k in range(3)], -1)
    axis = unit(ahead - base + 1e-6)
    axis[-3:] = axis[-4]        # the last needles have no path ahead of them
    az = np.arange(n) * 2.399 + g.uniform(-0.5, 0.5, n)
    a = unit(np.cross(axis, [0.13, 0.07, 1.0]))
    b = np.cross(axis, a)
    out = np.cos(az)[:, None] * a + np.sin(az)[:, None] * b
    length = r0 * g.uniform(0.8, 1.25, n) * (1 - 0.45 * f ** 3)
    p0 = base
    p1 = base + out * (length * 0.62)[:, None] + axis * (length * 0.45)[:, None]
    p2 = base + out * (length * 0.72)[:, None] + axis * (length * 1.15)[:, None]
    w = unit(np.cross(axis, out)) * 0.0014
    tri = np.stack([p0 - w, p0 + w, p1 + w, p0 - w, p1 + w, p1 - w, p1 - w, p1 + w, p2], 1)
    young = np.clip(f * 1.25 - 0.35, 0, 1)[:, None]
    green = np.array([0.030, 0.052, 0.020]) * (1 - young) + np.array([0.074, 0.100, 0.032]) * young
    bronze = np.array([0.100, 0.066, 0.030])
    old = (g.random(n) < 0.05 + 0.10 * g.random())[:, None]
    colour = np.where(old, bronze, green) * g.uniform(0.65, 1.35, (n, 1))
    V.append(tri.reshape(-1, 3))
    C.append(np.repeat(colour, 9, 0))


def twig(P, r, V, C):
    a, b = frame(P[-1] - P[0])
    t = np.linspace(0, 2 * math.pi, 7)
    R = P[:, None] + (np.linspace(r, r * 0.4, len(P))[:, None] * np.cos(t)[None])[..., None] * a + (np.linspace(r, r * 0.4, len(P))[:, None] * np.sin(t)[None])[..., None] * b
    q = np.stack([R[:-1, :-1], R[:-1, 1:], R[1:, 1:], R[:-1, :-1], R[1:, 1:], R[1:, :-1]], 2).reshape(-1, 3)
    V.append(q)
    C.append(np.tile([0.070, 0.042, 0.024], (len(q), 1)))


def spray(cell, V, C):
    g = rng("spray", cell)
    origin = np.array([(cell % 2 + 0.5) * CELL, (cell // 2) * CELL + 0.006, 0.0])
    lean, tall = g.uniform(-0.05, 0.05), g.uniform(0.86, 0.95) * CELL
    main = catmull(np.array([[0, 0, 0], [lean * 0.3, tall * 0.35, 0.010], [lean, tall * 0.7, 0.020], [lean * 1.5, tall, 0.016]]), 8)
    shoots = []
    for k in range(23):
        f = 0.05 + 0.91 * k / 22
        p = np.array([np.interp(f, np.linspace(0, 1, len(main)), main[:, j]) for j in range(3)])
        side = 1 if k % 2 else -1
        reach = CELL * (0.47 * math.sin(math.pi * min(1, 0.22 + f * 0.92)) ** 0.8 + 0.035) * g.uniform(0.78, 1.0)
        open_ = math.radians(g.uniform(38, 58) * (1 - 0.35 * f))
        d = np.array([side * math.sin(open_), math.cos(open_), g.uniform(-0.25, 0.25)])
        up = np.array([0, 1.0, 0])
        Q = catmull(np.array([p, p + d * reach * 0.4, p + d * reach * 0.75 + up * reach * 0.08, p + d * reach + up * reach * 0.24]), 6)
        shoots.append((Q, 0.0165))
        for j in range(8):          # side shoots, longest near the base
            h = 0.14 + 0.10 * j + g.uniform(-0.04, 0.04)
            o = np.array([np.interp(h, np.linspace(0, 1, len(Q)), Q[:, i]) for i in range(3)])
            t = unit(Q[min(len(Q) - 1, int(h * len(Q)) + 1)] - Q[int(h * len(Q)) - 1])
            turn = math.radians(g.uniform(28, 48)) * (1 if j % 2 else -1)
            e = np.array([t[0] * math.cos(turn) - t[1] * math.sin(turn), t[0] * math.sin(turn) + t[1] * math.cos(turn), g.uniform(-0.35, 0.35)])
            l = reach * g.uniform(0.30, 0.48) * (1 - 0.40 * h)
            shoots.append((catmull(np.array([o, o + e * l * 0.55, o + e * l + up * l * 0.22]), 5), 0.0145))
    parts_v, parts_c = [], []
    twig(main, 0.0034, parts_v, parts_c)
    cord(main[len(main) // 6:], 0.0165, (cell, "main"), parts_v, parts_c)
    for k, (Q, r) in enumerate(shoots):
        twig(Q, 0.0016, parts_v, parts_c)
        cord(Q, r, (cell, k), parts_v, parts_c)
    P = np.concatenate(parts_v)
    limit = CELL * 0.492
    P[:, 0] = np.clip(P[:, 0], -limit, limit)
    P[:, 1] = np.clip(P[:, 1], 0, CELL * 0.985)
    V.append(P + origin)
    C.append(np.concatenate(parts_c))


def main():
    hs.reset(32, (SIZE, SIZE), 0.0, "None")
    scene = bpy.context.scene
    V, C = [], []
    for cell in range(4):
        spray(cell, V, C)
    V, C = np.concatenate(V), np.concatenate(C)
    me = bpy.data.meshes.new("sprays")
    me.from_pydata(V.tolist(), [], np.arange(len(V)).reshape(-1, 3).tolist())
    layer = me.color_attributes.new("Tint", "FLOAT_COLOR", "POINT")
    layer.data.foreach_set("color", np.c_[C, np.ones(len(C))].astype(np.float32).ravel())
    obj = bpy.data.objects.new("sprays", me)
    scene.collection.objects.link(obj)
    camera = bpy.data.cameras.new("c")
    camera.type, camera.ortho_scale = "ORTHO", 2 * CELL
    eye = bpy.data.objects.new("c", camera)
    eye.location = (CELL, CELL, 2)
    scene.collection.objects.link(eye)
    scene.camera = eye
    scene.render.film_transparent = True
    scene.cycles.use_denoising = False
    scene.view_settings.view_transform = "Raw"
    scene.render.image_settings.file_format, scene.render.image_settings.color_depth = "PNG", "16"
    scene.render.image_settings.color_mode = "RGBA"
    mat = bpy.data.materials.new("bake")
    mat.use_nodes = True
    me.materials.append(mat)
    t = mat.node_tree
    t.nodes.clear()
    out, glow = t.nodes.new("ShaderNodeOutputMaterial"), t.nodes.new("ShaderNodeEmission")
    t.links.new(glow.outputs[0], out.inputs[0])
    tint = t.nodes.new("ShaderNodeAttribute")
    tint.attribute_name = "Tint"
    geometry, scale = t.nodes.new("ShaderNodeNewGeometry"), t.nodes.new("ShaderNodeVectorMath")
    scale.operation = "MULTIPLY_ADD"
    t.links.new(geometry.outputs["Normal"], scale.inputs[0])
    scale.inputs[1].default_value, scale.inputs[2].default_value = (0.5, -0.5, 0.5), (0.5, 0.5, 0.5)      # DirectX: Y points down
    shade = t.nodes.new("ShaderNodeAmbientOcclusion")
    shade.samples, shade.inputs["Distance"].default_value = 16, 0.03
    layers = {}
    with tempfile.TemporaryDirectory() as folder:
        for name, socket in (("D", tint.outputs["Color"]), ("N", scale.outputs[0]), ("AO", shade.outputs["AO"])):
            t.links.new(socket, glow.inputs[0])
            scene.render.filepath = str(Path(folder) / f"{name}.png")
            bpy.ops.render.render(write_still=True)
            image = bpy.data.images.load(scene.render.filepath)
            image.colorspace_settings.name = "Non-Color"
            px = np.empty(SIZE * SIZE * 4, np.float32)
            image.pixels.foreach_get(px)
            layers[name] = px.reshape(SIZE, SIZE, 4)
    alpha = layers["D"][..., 3]
    print("opaque share", round(float((alpha > 0.5).mean()), 3))

    def bleed(rgb, solid):
        """Carry the colour outwards, so that mipmaps do not pull in black from the empty part."""
        rgb, solid = rgb.copy(), solid.copy()
        for _ in range(64):
            total, weight = np.zeros_like(rgb), np.zeros(solid.shape)
            for axis, step in ((0, 1), (0, -1), (1, 1), (1, -1)):
                total += np.roll(rgb * solid[..., None], step, axis)
                weight += np.roll(solid, step, axis)
            fill = (solid == 0) & (weight > 0)
            rgb[fill] = total[fill] / weight[fill][:, None]
            solid[fill] = 1
        rgb[solid == 0] = rgb[solid > 0].mean(0)
        return rgb

    solid = (alpha > 0.35).astype(float)
    colour = bleed(np.clip(layers["D"][..., :3] / np.maximum(alpha, 1e-3)[..., None], 0, 1), solid)
    colour = np.where(colour <= 0.0031308, colour * 12.92, 1.055 * np.clip(colour, 1e-6, 1) ** (1 / 2.4) - 0.055)
    normal = bleed(np.clip(layers["N"][..., :3] / np.maximum(alpha, 1e-3)[..., None], 0, 1), solid)
    shade = bleed(np.clip(layers["AO"][..., :3] / np.maximum(alpha, 1e-3)[..., None], 0, 1), solid)[..., 0]
    orm = np.stack([shade, np.full_like(shade, 0.62), 0 * shade], -1)
    files = []
    for suffix, rgb, kind in (("D", colour, "PNG"), ("N", normal, "JPEG"), ("ORM", orm, "JPEG")):
        image = bpy.data.images.new("save", SIZE, SIZE, alpha=kind == "PNG")
        image.colorspace_settings.name = "Non-Color"
        image.alpha_mode = "CHANNEL_PACKED"
        image.pixels.foreach_set(np.dstack([rgb, alpha if kind == "PNG" else np.ones_like(alpha)]).astype(np.float32).ravel())
        path = hs.ROOT / "SourceArt" / "textures" / f"T_CedarSpray_{suffix}.{'png' if kind == 'PNG' else 'jpg'}"
        image.filepath_raw, image.file_format = str(path), kind
        image.save(quality=92)
        files.append(path)
    record_built(files, "SourceArt/scripts/make_foliage.py")


main()
