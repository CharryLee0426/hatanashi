"""The three fixed review framings from Docs/ART.md, rendered from the exported FBX files.

Blender -b --factory-startup --python SourceArt/scripts/render_review.py -- [closeup] [day] [night] [--draft]
The pictures are Blender previews. They say nothing about how Unreal will look or run.
"""
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy
import numpy as np

import hata_materials
import hata_scene as hs
import layouts
import review_poses
from hata_character import Character
from hata_mesh import fbm, noise, smoothstep

OUT = hs.ROOT / "SourceArt" / "review"
TARGET = hs.ROOT / "SourceArt" / "_cache" / "drafts" if "--draft" in sys.argv else OUT        # drafts never replace the recorded pictures
DRAFT = "--draft" in sys.argv
CEDARS = ("SM_TreeCedar_A", "SM_TreeCedar_B", "SM_TreeCedar_C")


def ground(height, blend, size, step, name="Ground", puddles=None, wet=0.0, centre=(0, 0), soil="MudWet"):
    """Preview terrain, fine over `size` metres and coarser out to 700 m. `blend(x, y)` gives the withered grass share,
    the rest is soil. Not an exported asset."""
    s = np.linspace(-size / 2, size / 2, int(size / step) + 1)
    outer = size / 2 + step * np.cumsum(1.022 ** np.arange(1, 900))
    outer = outer[outer < 700]
    s = np.concatenate([-outer[::-1], s, outer])
    n = len(s)
    X, Y = np.meshgrid(s + centre[0], s + centre[1], indexing="ij")
    H = height(X, Y)
    V = np.stack([X, Y, H], -1).reshape(-1, 3)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(n - 1), indexing="ij")
    F = np.stack([i * n + j, (i + 1) * n + j, (i + 1) * n + j + 1, i * n + j + 1], -1).reshape(-1, 4)
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(V))
    me.vertices.foreach_set("co", V.astype(np.float32).ravel())
    me.loops.add(F.size)
    me.loops.foreach_set("vertex_index", F.astype(np.int32).ravel())
    me.polygons.add(len(F))
    me.polygons.foreach_set("loop_start", np.arange(0, F.size, 4, dtype=np.int32))
    me.update(calc_edges=True)
    me.shade_smooth()
    uv = me.uv_layers.new(name="UVMap")
    uv.data.foreach_set("uv", V[F.reshape(-1), :2].astype(np.float32).ravel())
    share = me.attributes.new("Grass", "FLOAT", "POINT")
    share.data.foreach_set("value", np.clip(blend(X, Y), 0, 1).astype(np.float32).ravel())
    water = me.attributes.new("Water", "FLOAT", "POINT")
    water.data.foreach_set("value", (np.clip(puddles(X, Y), 0, 1) if puddles else np.zeros_like(X)).astype(np.float32).ravel())
    me.materials.append(_ground_material(wet, soil))
    obj = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def _ground_material(wet, soil):
    mat = bpy.data.materials.new("PreviewGround")
    mat.use_nodes = True
    t = mat.node_tree
    t.nodes.clear()
    out, bsdf = t.nodes.new("ShaderNodeOutputMaterial"), t.nodes.new("ShaderNodeBsdfPrincipled")
    t.links.new(bsdf.outputs[0], out.inputs[0])
    uv = t.nodes.new("ShaderNodeTexCoord")
    m, mix = hata_materials._math, hata_materials._mix

    def layer(tex, tile):
        scale = t.nodes.new("ShaderNodeMapping")
        scale.inputs["Scale"].default_value = (1 / tile,) * 3
        t.links.new(uv.outputs["UV"], scale.inputs[0])
        nodes = [hata_materials._image(t, f"T_{tex}_{k}.jpg", k == "D") for k in ("D", "N", "ORM")]
        for node in nodes:
            t.links.new(scale.outputs[0], node.inputs[0])
        return [node.outputs[0] for node in nodes]

    mud, grass = layer(soil, 1.4), layer("GrassWithered", 2.0)
    attr = {}
    for k in ("Grass", "Water"):
        node = t.nodes.new("ShaderNodeAttribute")
        node.attribute_name = k
        attr[k] = node.outputs["Fac"]
    patch = t.nodes.new("ShaderNodeTexNoise")
    t.links.new(uv.outputs["UV"], patch.inputs["Vector"])
    patch.inputs["Scale"].default_value, patch.inputs["Detail"].default_value = 1.7, 9.0
    share = m(t, "MULTIPLY_ADD", m(t, "ADD", attr["Grass"], m(t, "MULTIPLY_ADD", patch.outputs[0], 1.4, -0.7)), 3.0, -1.0, clamp=True)
    big = t.nodes.new("ShaderNodeTexNoise")
    t.links.new(uv.outputs["UV"], big.inputs["Vector"])
    big.inputs["Scale"].default_value = 0.35
    tone = t.nodes.new("ShaderNodeCombineColor")
    level = m(t, "MULTIPLY_ADD", big.outputs[0], 0.9, 0.55)
    for socket in tone.inputs[:3]:
        t.links.new(level, socket)
    colour = mix(t, share, mix(t, 1.0, mud[0], (0.70, 0.525, 0.375), "MULTIPLY"), mix(t, 1.0, grass[0], (0.185, 0.18, 0.115), "MULTIPLY"))
    colour = mix(t, 1.0, colour, tone.outputs[0], "MULTIPLY")
    # Water seeps: the edge of a puddle is ragged, and the mud around it stays dark and damp.
    ragged = m(t, "ADD", attr["Water"], m(t, "MULTIPLY_ADD", patch.outputs[0], 0.7, -0.35))
    pool = m(t, "MULTIPLY_ADD", ragged, 3.2, -1.5, clamp=True)
    damp = m(t, "ADD", m(t, "MULTIPLY_ADD", ragged, 1.3, 0.0, clamp=True), wet, clamp=True)
    colour = mix(t, damp, colour, mix(t, 1.0, colour, (0.42, 0.42, 0.42), "MULTIPLY"))
    split = t.nodes.new("ShaderNodeSeparateColor")
    t.links.new(mix(t, share, mud[2], grass[2]), split.inputs[0])
    rough = m(t, "MULTIPLY", split.outputs[1], m(t, "SUBTRACT", 1.0, m(t, "MULTIPLY", damp, 0.5)))
    rough = m(t, "MULTIPLY_ADD", rough, m(t, "SUBTRACT", 1.0, pool), 0.025)
    t.links.new(colour, bsdf.inputs["Base Color"])
    t.links.new(rough, bsdf.inputs["Roughness"])
    flip, join = t.nodes.new("ShaderNodeSeparateColor"), t.nodes.new("ShaderNodeCombineColor")
    t.links.new(mix(t, share, mud[1], grass[1]), flip.inputs[0])
    t.links.new(flip.outputs[0], join.inputs[0])
    t.links.new(m(t, "SUBTRACT", 1.0, flip.outputs[1]), join.inputs[1])
    t.links.new(flip.outputs[2], join.inputs[2])
    bump = t.nodes.new("ShaderNodeNormalMap")
    t.links.new(join.outputs[0], bump.inputs[1])
    t.links.new(m(t, "MULTIPLY", m(t, "SUBTRACT", 1.0, pool), 1.5), bump.inputs[0])
    t.links.new(bump.outputs[0], bsdf.inputs["Normal"])
    return mat


def layout(name, origin, yaw, wet=0.0):
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    for asset, x, y, z, turn in layouts.LAYOUTS[name]:
        hs.place(asset, (origin[0] + x * c - y * s, origin[1] + x * s + y * c, origin[2] + z), math.radians(yaw + turn), wet=wet)


def haze(near, far, colour, strength=1.0):
    """Aerial perspective from the mist pass, in scene-linear light before the view transform.

    The scene is rendered over a transparent background and the sky is added from the environment pass, so that thin
    twigs against the sky keep a clean edge. Mist and alpha are both averaged over the pixel, which lets the sky's
    share be taken out: fog = (mist - (1 - alpha)) / alpha.
    """
    scene = bpy.context.scene
    scene.render.film_transparent = True
    layer = scene.view_layers[0]
    layer.use_pass_mist = layer.use_pass_environment = True
    mist = scene.world.mist_settings
    mist.start, mist.depth, mist.falloff = near, far - near, "LINEAR"
    t = bpy.data.node_groups.new("Haze", "CompositorNodeTree")
    t.interface.new_socket("Image", in_out="OUTPUT", socket_type="NodeSocketColor")
    source, out = t.nodes.new("CompositorNodeRLayers"), t.nodes.new("NodeGroupOutput")

    def m(op, *values):
        node = t.nodes.new("ShaderNodeMath")
        node.operation = op
        for socket, v in zip(node.inputs, values):
            if isinstance(v, (int, float)):
                socket.default_value = v
            else:
                t.links.new(v, socket)
        return node.outputs[0]

    def mix(blend, factor, a, b):
        node = t.nodes.new("ShaderNodeMix")
        node.data_type, node.blend_type = "RGBA", blend
        for socket, v in zip((node.inputs[0], node.inputs[6], node.inputs[7]), (factor, a, b)):
            if isinstance(v, (int, float, tuple)):
                socket.default_value = v
            else:
                t.links.new(v, socket)
        return node.outputs[2]

    alpha = source.outputs["Alpha"]
    fog = m("DIVIDE", m("SUBTRACT", source.outputs["Mist"], m("SUBTRACT", 1.0, alpha)), m("MAXIMUM", alpha, 0.001))
    fog = m("MULTIPLY", m("MINIMUM", m("MAXIMUM", fog, 0.0), 1.0), strength)
    veil = mix("MIX", alpha, (0, 0, 0, 1), (*colour, 1))
    near_part = mix("MIX", fog, source.outputs["Image"], veil)
    full = mix("ADD", 1.0, near_part, source.outputs["Environment"])
    opaque = t.nodes.new("CompositorNodeSetAlpha")
    opaque.inputs[1].default_value = 1.0
    t.links.new(full, opaque.inputs[0])
    t.links.new(opaque.outputs[0], out.inputs[0])
    scene.compositing_node_group = t


def fog_card(y, colour, share):
    """A veil of mist at distance y. Unlike haze() it leaves the sampling of transparent hair alone."""
    me = bpy.data.meshes.new("Fog")
    me.from_pydata([(-90, y, -10), (90, y, -10), (90, y, 60), (-90, y, 60)], [], [(0, 1, 2, 3)])
    mat = bpy.data.materials.new("Fog")
    mat.use_nodes = True
    t = mat.node_tree
    out = next(n for n in t.nodes if n.type == "OUTPUT_MATERIAL")
    glow, clear, blend = (t.nodes.new("ShaderNode" + k) for k in ("Emission", "BsdfTransparent", "MixShader"))
    glow.inputs[0].default_value, blend.inputs[0].default_value = (*colour, 1), share
    t.links.new(clear.outputs[0], blend.inputs[1])
    t.links.new(glow.outputs[0], blend.inputs[2])
    t.links.new(blend.outputs[0], out.inputs[0])
    me.materials.append(mat)
    obj = bpy.data.objects.new("Fog", me)
    obj.visible_shadow = obj.visible_diffuse = obj.visible_glossy = False
    bpy.context.scene.collection.objects.link(obj)


def mountain(y0, depth, height, seed, width, trees, r, x0=0.0, base=-3.0, colour=(0.028, 0.034, 0.020), autumn=0.12, size=(0.8, 1.2)):
    """A wooded mountainside: eroded ridges, with `trees` low-detail trees standing on the slope that faces the camera."""
    nx, ny = 420, 90
    x, y = np.linspace(-width / 2, width / 2, nx) + x0, np.linspace(0, 1, ny)

    def surface(X, S):
        P = np.stack([X, S * depth, 0 * X + seed * 31.0], -1)
        crest = 0.62 + 0.55 * fbm(P * [1, 0, 1], 1 / (width * 0.16), 4, seed)
        spur = 1 - np.abs(noise(P * [1, 0.45, 1] + 30 * noise(P, 1 / 90, seed + 1)[..., None] * [1, 0, 0], 1 / (height * 0.62), seed + 2))
        fine = 1 - np.abs(noise(P * [1, 0.5, 1], 1 / (height * 0.22), seed + 3))
        rise = np.sin(np.clip(S, 0, 1) * math.pi / 2) ** 1.25
        return base + height * np.maximum(crest, 0.12) * rise * (0.70 + 0.30 * spur ** 2) + height * 0.09 * fine * rise

    X, Y = np.meshgrid(x, y, indexing="ij")
    Z = surface(X, Y)
    Z[0], Z[-1] = Z[0] * 0.2, Z[-1] * 0.2
    P = np.stack([X, y0 + depth * Y, Z], -1)
    i, j = np.meshgrid(np.arange(nx - 1), np.arange(ny - 1), indexing="ij")
    F = np.stack([i * ny + j, (i + 1) * ny + j, (i + 1) * ny + j + 1, i * ny + j + 1], -1).reshape(-1, 4)
    me = bpy.data.meshes.new("Mountain")
    me.from_pydata(P.reshape(-1, 3).tolist(), [], F.tolist())
    me.shade_smooth()
    mat = bpy.data.materials.new("Mountain")
    mat.use_nodes = True
    t = mat.node_tree
    bsdf = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED")
    crowns, tint = t.nodes.new("ShaderNodeTexNoise"), t.nodes.new("ShaderNodeValToRGB")
    t.links.new(t.nodes.new("ShaderNodeTexCoord").outputs["Object"], crowns.inputs["Vector"])
    crowns.inputs["Scale"].default_value, crowns.inputs["Detail"].default_value = 0.11, 6.0
    tint.color_ramp.elements[0].position, tint.color_ramp.elements[1].position = 0.40, 0.68
    tint.color_ramp.elements[0].color, tint.color_ramp.elements[1].color = (*[0.5 * c for c in colour], 1), (colour[0] * 2.3, colour[1] * 1.8, colour[2] * 1.5, 1)
    t.links.new(crowns.outputs[0], tint.inputs[0])
    t.links.new(tint.outputs[0], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 1.0
    me.materials.append(mat)
    bpy.context.scene.collection.objects.link(bpy.data.objects.new("Mountain", me))
    if trees:
        n = trees * 2
        tx, ts = r.uniform(-width / 2, width / 2, n) + x0, r.random(n) ** 0.85
        keep = fbm(np.stack([tx, ts * depth, 0 * tx], -1), 1 / 45, 3, seed + 8) > r.uniform(-0.75, 0.05, n)         # clearings and stands
        tx, ts = tx[keep][:trees], ts[keep][:trees]
        at = np.stack([tx, y0 + depth * ts, surface(tx, ts) - 0.8], -1)
        kind = r.random(len(at))
        for k, name in enumerate((*CEDARS, "SM_TreeZelkova_A")):
            low, high = ((0, .34), (.34, .62), (.62, 1 - autumn), (1 - autumn, 1.01))[k]
            mine = at[(kind >= low) & (kind < high)]
            hs.scatter(name, mine, r.uniform(0, 6.28, len(mine)), r.uniform(*size, len(mine)) * (1.25 if k == 3 else 1.0), lod=2)


def day():
    """Framing B: the outskirts of Kuzuha village, eye level, 32 mm, a veiled sun on a late autumn morning."""
    hs.reset(48 if DRAFT else 224, (960, 540) if DRAFT else (1920, 1080), 0.42)
    bpy.context.scene.cycles.transparent_max_bounces = 24
    hs.world("HDRI_OvercastDay.hdr", math.radians(200), 0.85, (0.97, 0.98, 1.0))
    # A low, veiled sun gives the overcast light a direction.
    hs.light("SUN", (0, 0, 50), (40, 10, 27), 4.2, (1.0, 0.88, 0.73), angle=0.06)
    r = np.random.default_rng(5)

    def lane(x, y):
        """Distance to the lane that runs from the camera past the house and bends away behind it."""
        return np.abs(x - (0.4 + 1.1 * np.sin((y + 6) * 0.16) + 0.0045 * np.maximum(y - 16, 0) ** 2))

    def height(X, Y):
        P = np.stack([X, Y, 0 * X], -1)
        d = lane(X, Y)
        near = smoothstep(26, 12, np.hypot(X, Y - 3))
        H = 0.06 * fbm(P, 0.35, 3, 1) + 0.020 * fbm(P, 2.1, 3, 2) + near * (0.012 * fbm(P, 7.0, 3, 21) + 0.005 * noise(P, 24.0, 22))
        H -= 0.05 * smoothstep(1.3, 0.6, d)
        rut = np.exp(-((d - 0.52 + 0.05 * noise(P, 0.7, 9)) / 0.11) ** 2)                                # cart ruts, sometimes washed out
        H -= rut * np.maximum(0.018, 0.045 + 0.045 * fbm(P, 0.8, 2, 4))
        H += 0.020 * np.exp(-((d - 0.72) / 0.07) ** 2) * (0.5 + noise(P, 2.5, 14))                       # mud squeezed up beside them
        paddy = smoothstep(-3.6, -4.6, X) * smoothstep(2.0, 3.2, Y) * smoothstep(29, 27.5, Y)
        dyke = np.exp(-((X + 3.9) / 0.42) ** 2) * smoothstep(1.4, 2.6, Y) * smoothstep(30, 28, Y)
        return H - 0.30 * paddy + 0.20 * dyke

    def grass(X, Y):
        P = np.stack([X, Y, 0 * X], -1)
        return smoothstep(0.55, 2.1, lane(X, Y) + 0.55 * fbm(P, 0.9, 3, 17)) * 0.90 + 0.22 * fbm(P, 0.5, 3, 7) - 0.9 * smoothstep(-4.2, -4.8, X) * smoothstep(2, 3, Y) * smoothstep(29, 28, Y)

    def pools(X, Y):
        return smoothstep(-0.055, -0.125, height(X, Y)) * smoothstep(1.1, 0.7, lane(X, Y))

    ground(height, grass, 13, 0.05 if DRAFT else 0.03, puddles=pools, wet=0.10, centre=(0, 4.5))
    H = lambda x, y: float(height(np.array(float(x)), np.array(float(y))))

    layout("Minka_A", (3.0, 10.4, 0.02), -14, 0.10)
    layout("Minka_B", (-11.5, 34.0, -0.05), 24)
    for k in range(4):          # fence between the lane and the farmyard
        x, y = 3.1 + 1.80 * k * math.cos(math.radians(-14)), 7.55 + 1.80 * k * math.sin(math.radians(-14))
        hs.place("SM_FenceBamboo_A", (x, y, H(x, y)), math.radians(-14 + (3 if k == 2 else 0)), tilt=(0.05 if k == 2 else 0.0, 0), wet=0.10)
    hs.place("SM_WellStone_A", (-1.95, 6.7, H(-1.95, 6.7) + 0.02), math.radians(25), wet=0.15)
    hs.place("SM_JizoStatue_A", (-1.30, 5.05, H(-1.30, 5.05) - 0.03), math.radians(20), wet=0.10)
    hs.place("SM_WoodBucket_A", (-2.55, 5.55, H(-2.55, 5.55) + 0.14), 0.7, tilt=(1.45, 0.1), wet=0.2)
    for k, (x, y, z, yaw) in enumerate(((5.6, 9.35, 0, 0.2), (6.35, 9.15, 0, 0.12), (5.98, 9.25, 0.35, 0.17))):
        hs.place("SM_RiceBale_A", (x, y, H(x, y) + z), yaw - 0.24)
    for name, x, y, yaw, s in (("SM_RockRiver_C", -3.05, 4.3, 1.0, 0.26), ("SM_RockRiver_B", 2.55, 5.6, 2.2, 0.45), ("SM_RockRiver_A", -3.6, 9.5, 0.4, 0.6), ("SM_RockRiver_B", -0.95, 4.75, 4.0, 0.30), ("SM_RockRiver_C", 1.75, 3.5, 0.7, 0.16), ("SM_RockRiver_B", -0.7, 3.1, 2.7, 0.14)):
        hs.place(name, (x, y, H(x, y) - 0.07 * s / 0.5), yaw, s, wet=0.10)
    hs.place("SM_TreeZelkova_A", (12.8, 21.0, -0.1), 0.6, 1.15)
    hs.place("SM_TreeZelkova_A", (-17.5, 39.0, -0.3), 2.6, 1.2)
    hs.place("SM_TreeZelkova_A", (6.0, 47.0, -0.6), 4.4, 1.0, lod=1)

    # The cedar wood behind the village: tall trees inside, young ones with low crowns along its edge.
    for k in range(230):
        x, y = r.uniform(-95, 110), 64 + 55 * r.random() ** 1.2
        if fbm(np.array([[x, y, 0.0]]), 1 / 28, 2, 6)[0] < -0.22:
            continue
        kind = CEDARS[int(r.choice(3, p=(0.45, 0.40, 0.15)))]
        hs.place(kind, (x, y, -4.0 + 0.10 * (y - 62) + r.uniform(-0.8, 0.3)), r.uniform(0, 6.28), r.uniform(0.72, 1.12), tilt=(r.normal(0, 0.012), r.normal(0, 0.012)), lod=0 if y < 74 else 1)
    for k in range(60):
        x, y = r.uniform(-70, 85), r.uniform(55, 64)
        hs.place("SM_TreeCedar_C", (x, y, -2.6), r.uniform(0, 6.28), r.uniform(0.35, 0.85), lod=1)

    # Standing rice in transplanted rows; the harvest was due the next morning. Wind and rain have pressed parts of it down.
    rows = [(x, y) for x in np.arange(-27.0, -4.75, 0.24) for y in np.arange(3.0, 28.0, 0.27)]
    pts = np.array(rows) + r.normal(0, 0.035, (len(rows), 2))
    Q = np.c_[pts, 0 * pts[:, 0]]
    stands = r.random(len(pts)) > 0.05 + 0.25 * smoothstep(0.25, 0.6, fbm(Q, 0.45, 3, 31))
    pts, Q = pts[stands], Q[stands]
    lodged = smoothstep(0.12, 0.45, fbm(Q, 0.28, 3, 32))
    lean = 0.10 + 0.75 * lodged + r.normal(0, 0.07, len(pts))
    course = 0.7 + 1.1 * noise(Q, 0.12, 33)
    far = pts[:, 1] > 13
    for part, lod in ((~far, 0), (far, 1)):
        hs.scatter("SM_RiceClump_A", np.c_[pts, height(pts[:, 0], pts[:, 1])][part], r.uniform(0, 6.28, part.sum()), (r.uniform(0.82, 1.12, len(pts)) * (1 + 0.12 * fbm(Q, 0.5, 2, 34)))[part],
                   tilts=np.c_[lean * np.cos(course), lean * np.sin(course)][part], lod=lod)

    # Grass: thick beside the lane, thinner on it, and thinning out with distance so that it never ends in a line.
    inside = lambda p: (np.abs((p[:, 0] - 3.0) * math.cos(.244) - (p[:, 1] - 10.4) * math.sin(.244) - 3.64) < 4.2) & (p[:, 1] > 10.2) & (p[:, 1] < 17)
    for count, box, scale, lod in ((26000, (-5.2, 14, 0.2, 18), (0.40, 1.15), 0), (15000, (-34, 40, 14, 62), (0.9, 2.1), 1)):
        p = np.stack([r.uniform(*box[:2], count), r.uniform(*box[2:], count)], -1)
        share = grass(p[:, 0], p[:, 1]) * (1 if lod == 0 else smoothstep(66, 24, p[:, 1]) * 1.15)
        p = p[(share > r.uniform(0.10, 1.1, count))]
        p = p[~inside(p)]
        hs.scatter("SM_GrassTuft_A", np.c_[p, height(p[:, 0], p[:, 1])], r.uniform(0, 6.28, len(p)), r.uniform(*scale, len(p)), lod=lod)
    plumes = [(-3.95 + r.normal(0, 0.25), y) for y in np.arange(7.5, 28, 0.55) if r.random() < 0.6] + [(x, 28.6 + r.normal(0, 0.5)) for x in np.arange(-28, -4, 0.5) if r.random() < 0.8]
    plumes += [(2.75 + r.normal(0, 0.3), 6.7 + r.normal(0, 0.3)) for _ in range(3)] + [(x, 7.3 + r.normal(0, 0.25) - 0.25 * (x - 3)) for x in r.uniform(4.6, 9, 9)] + [(r.uniform(-30, 45), r.uniform(36, 60)) for _ in range(240)]
    for x, y in plumes:
        hs.place("SM_GrassSusuki_A", (x, y, H(x, y) - 0.02), r.uniform(0, 6.28), r.uniform(0.62, 1.02) * (1.25 if y > 34 else 1.0), lod=0 if y < 14 else 1)
    for _ in range(48):         # straw and leaves lie where the carts do not press them in
        y = r.uniform(0.4, 15)
        x = 0.4 + 1.1 * math.sin((y + 6) * 0.16) + r.choice((-1, 1)) * abs(r.normal(0.95, 0.45))
        hs.place("SM_StrawLitter_A", (x, y, H(x, y) + 0.002), r.uniform(0, 6.28), r.uniform(0.5, 1.0))

    mountain(130, 150, 62, 3, 620, 700 if DRAFT else 2600, r, 20, -6, autumn=0.10, size=(0.75, 1.15))
    mountain(330, 260, 150, 11, 1300, 600 if DRAFT else 2600, r, 90, -8, autumn=0.06, size=(1.1, 1.6))
    mountain(760, 420, 300, 24, 2800, 0, r, -260, -10, colour=(0.030, 0.038, 0.030))
    haze(18, 1150, (0.40, 0.445, 0.49), 1.0)
    walker = Character((0.42, 6.1, H(0.42, 6.1) + 0.004), math.radians(168))
    review_poses.walker(walker)
    hs.camera((-0.15, -1.6, 1.52), (0.62, 8.0, 1.78), 32, 5.6, 7.6)
    hs.render(TARGET / "review_b_day_exterior.jpg", "Blender preview, not a game screenshot - B: day exterior, 32 mm, eye level")


def closeup():
    """Framing A: Sakichi, chest up, 75 mm at 1.8 m, low light from the left, the village out of focus."""
    hs.reset(48 if DRAFT else 256, (960, 540) if DRAFT else (1920, 1080), 0.55)
    bpy.context.scene.cycles.transparent_max_bounces = 64       # layered hair
    hs.world("HDRI_OvercastDay.hdr", math.radians(165), 0.60, (0.95, 0.98, 1.0))
    hs.light("AREA", (-2.5, -1.1, 2.9), (0, 0, 1.36), 95, (1.0, 0.92, 0.82), 0.9)          # high and to the side: folds and skin show, the catchlight sits at the top of the iris
    hs.light("SUN", (0, 0, 20), (-9, -8, 11), 2.2, (1.0, 0.86, 0.70), angle=0.06)
    r = np.random.default_rng(8)
    H = lambda X, Y: 0.05 * fbm(np.stack([X, Y, 0 * X], -1), 0.35, 3, 1)
    grass = lambda X, Y: smoothstep(0.5, 2.0, np.abs(X - 0.6)) * 0.9
    ground(H, grass, 40, 0.10, wet=0.1, centre=(0, 12))
    who = Character((0, 0, 0), math.radians(-24))
    review_poses.portrait(who)
    layout("Minka_A", (-8.8, 12.5, 0.0), 14)
    for k in range(5):
        hs.place("SM_FenceBamboo_A", (-0.6 + 1.8 * k, 7.4 + 0.25 * k, 0), 0.13)
    hs.place("SM_TreeZelkova_A", (7.5, 22, -0.1), 1.0, 1.1)
    for k in range(150):
        x, y = r.uniform(-45, 60), 36 + 45 * r.random()
        hs.place(CEDARS[k % 3], (x, y, -3 + r.uniform(-1, 1)), r.uniform(0, 6), r.uniform(0.75, 1.05))
    spots = np.stack([r.uniform(-3, 9, 900), r.uniform(5.5, 16, 900)], -1)
    hs.scatter("SM_GrassTuft_A", np.c_[spots, H(spots[:, 0], spots[:, 1])], r.uniform(0, 6.28, 900), r.uniform(0.7, 1.5, 900))
    for k in range(26):
        x, y = r.uniform(-1, 9), r.uniform(6.4, 9.5)
        hs.place("SM_GrassSusuki_A", (x, y, 0), r.uniform(0, 6), r.uniform(0.7, 1.05))
    fog_card(31, (0.50, 0.56, 0.62), 0.20)
    hs.camera((0.17, -1.78, 1.47), (-0.045, 0.0, 1.462), 75, 3.2, 1.66)
    hs.render(TARGET / "review_a_character_closeup.jpg", "Blender preview, not a game screenshot - A: character close-up, 75 mm")


def flame(position, height, radius, seed):
    """Preview fire as an emissive volume. The game needs its own effect for this."""
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=16, radius=1.0, location=(position[0], position[1], position[2] + height * 0.42))
    obj = bpy.context.object
    obj.scale = (radius, radius, height * 0.62)
    mat = bpy.data.materials.new("PreviewFlame")
    mat.use_nodes = True
    t = mat.node_tree
    t.nodes.clear()
    m = hata_materials._math
    out, vol = t.nodes.new("ShaderNodeOutputMaterial"), t.nodes.new("ShaderNodeEmission")
    t.links.new(vol.outputs[0], out.inputs["Volume"])
    co = t.nodes.new("ShaderNodeTexCoord").outputs["Object"]
    split = t.nodes.new("ShaderNodeSeparateXYZ")
    t.links.new(co, split.inputs[0])
    x, y, z = split.outputs
    mapping, noise_node = t.nodes.new("ShaderNodeMapping"), t.nodes.new("ShaderNodeTexNoise")
    mapping.inputs["Location"].default_value = (seed, seed * 2, 0)
    mapping.inputs["Scale"].default_value = (1.9, 1.9, 1.15)
    t.links.new(co, mapping.inputs[0])
    t.links.new(mapping.outputs[0], noise_node.inputs["Vector"])
    noise_node.inputs["Scale"].default_value, noise_node.inputs["Detail"].default_value, noise_node.inputs["Distortion"].default_value = 1.6, 3.0, 0.9
    radial = m(t, "POWER", m(t, "ADD", m(t, "MULTIPLY", x, x), m(t, "MULTIPLY", y, y)), 0.5)
    up = m(t, "MULTIPLY_ADD", z, 0.5, 0.5)
    taper = m(t, "SUBTRACT", 0.80, m(t, "MULTIPLY", up, 0.72))
    body = m(t, "SUBTRACT", m(t, "ADD", taper, m(t, "MULTIPLY_ADD", noise_node.outputs[0], 1.5, -0.80)), radial)
    core = m(t, "MULTIPLY", body, 3.6, clamp=True)
    ramp = t.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].color, ramp.color_ramp.elements[1].color = (0.75, 0.06, 0.005, 1), (1.0, 0.48, 0.13, 1)
    t.links.new(core, ramp.inputs[0])
    t.links.new(ramp.outputs[0], vol.inputs[0])
    t.links.new(m(t, "MULTIPLY", m(t, "MULTIPLY", core, core), 95.0), vol.inputs[1])
    obj.data.materials.append(mat)
    obj.visible_shadow = False
    return obj


def night():
    """Framing C: night fight at the burnt house, 35 mm, camera 2.05 m high. Fire is the key light, the moon draws the rims."""
    hs.reset(64 if DRAFT else 288, (960, 540) if DRAFT else (1920, 1080), 0.62)
    bpy.context.scene.cycles.transparent_max_bounces = 24
    hs.world("HDRI_MoonNight.hdr", math.radians(60), 0.16, (0.62, 0.78, 1.0), background=(0.0042, 0.0062, 0.0105))
    hs.light("SUN", (0, 0, 30), (13, -15, 13), 0.42, (0.60, 0.76, 1.0), angle=0.02)      # moon behind the fighters, left
    r = np.random.default_rng(12)

    def height(X, Y):
        P = np.stack([X, Y, 0 * X], -1)
        near = smoothstep(22, 9, np.hypot(X, Y - 1))
        prints = np.maximum(0, noise(P * [1, 1.0, 1], 3.4, 15) - 0.30) * 0.11                       # trampled by many feet
        return 0.05 * fbm(P, 0.4, 3, 3) + 0.022 * fbm(P, 2.2, 3, 5) + near * (0.012 * fbm(P, 8.0, 3, 6) - prints)

    def grass(X, Y):
        P = np.stack([X, Y, 0 * X], -1)
        return smoothstep(4.0, 10.5, np.hypot(X * 0.9, Y - 1) + 1.6 * fbm(P, 0.45, 3, 18)) * 0.95 + 0.06

    pools = lambda X, Y: 0.8 * smoothstep(-0.050, -0.090, height(X, Y)) * smoothstep(6, 3, np.hypot(X, Y))
    ground(height, grass, 13, 0.05 if DRAFT else 0.03, puddles=pools, wet=0.10, centre=(0.5, 1.0), soil="GroundBurnt")
    H = lambda x, y: float(height(np.array(float(x)), np.array(float(y))))

    hero = Character((0.95, -0.55, H(0.95, -0.55)), math.radians(203))
    review_poses.stance(hero)
    for k, (x, y, yaw, name) in enumerate(((-1.25, 2.45, 34, "SK_ashigaru_swarmer"), (2.70, 3.45, -25, "SK_spear_wall"))):
        foe = Character((x, y, H(x, y)), math.radians(yaw), name)
        review_poses.ashigaru(foe, high=k == 0)

    fires = ((-2.75, 1.25, 1.0), (4.5, 5.4, 0.9))
    for k, (x, y, power) in enumerate(fires):
        hs.place("SM_FireBasket_A", (x, y, H(x, y)), 0.6 + k)
        flame((x, y, H(x, y) + 1.08), 0.95, 0.26, 3.1 + 4 * k)
        hs.light("POINT", (x, y, H(x, y) + 1.72), None, 330 * power, (1.0, 0.47, 0.17), 0.16)
    hs.light("POINT", (-2.3, -4.4, 1.75), None, 210, (1.0, 0.47, 0.17), 0.18)        # a third basket, out of frame on the left, for the hero's back
    # What is left of the house still glows.
    hs.light("AREA", (1.2, 10.6, 0.35), (1.2, 6.0, 1.6), 110, (1.0, 0.32, 0.07), 2.4)
    hs.place("SM_MinkaRuinBurnt_A", (1.2, 9.6, -0.05), 0.20)
    layout("Minka_B", (-13.5, 13.5, 0.0), 30)
    hs.place("SM_BannerPole_A", (-1.15, 5.9, H(-1.15, 5.9)), 0.35)
    hs.place("SM_BannerPole_A", (5.6, 7.2, H(5.6, 7.2)), 0.1, tilt=(0.05, -0.06))
    hs.place("SM_WoodBucket_A", (3.0, 0.9, H(3.0, 0.9) + 0.14), 0.4, tilt=(1.45, 0.2))
    hs.place("SM_RiceBale_A", (-3.9, 3.4, H(-3.9, 3.4)), 0.8)
    hs.place("SM_RiceBale_A", (-4.5, 2.9, H(-4.5, 2.9)), 1.3)
    for x, y, yaw, s in ((3.9, -0.4, 1.0, 0.42), (-1.9, -1.2, 2.4, 0.28), (-4.6, 1.7, 0.3, 0.7), (2.3, 6.3, 0.9, 0.3), (-0.4, 5.3, 2.0, 0.22)):
        hs.place("SM_RockRiver_B", (x, y, H(x, y) - 0.05), yaw, s)
    for k in range(4):
        hs.place("SM_FenceBamboo_A", (5.2 + 1.8 * k * 0.6, 3.4 - 1.8 * k * 0.8, 0), math.radians(-53))
    hs.place("SM_TreeZelkova_A", (-8.5, 17, -0.1), 1.4, 1.1)
    hs.place("SM_TreeZelkova_A", (10.5, 15, -0.1), 3.4, 1.0)
    for k in range(170):
        x, y = r.uniform(-60, 60), 32 + 40 * r.random()
        hs.place(CEDARS[int(r.choice(3, p=(0.4, 0.35, 0.25)))], (x, y, -2 + r.uniform(-1, 1)), r.uniform(0, 6), r.uniform(0.7, 1.1), lod=1)
    tuft = np.stack([r.uniform(-14, 16, 13000), r.uniform(-4, 28, 13000)], -1)
    tuft = tuft[grass(tuft[:, 0], tuft[:, 1]) > r.uniform(0.12, 1.05, 13000)]
    hs.scatter("SM_GrassTuft_A", np.c_[tuft, height(tuft[:, 0], tuft[:, 1])], r.uniform(0, 6.28, len(tuft)), r.uniform(0.35, 1.1, len(tuft)))
    for _ in range(70):
        x, y = r.uniform(-12, 14), r.uniform(8, 26)
        if grass(np.array(x), np.array(y)) > 0.7:
            hs.place("SM_GrassSusuki_A", (x, y, H(x, y)), r.uniform(0, 6), r.uniform(0.7, 1.05), lod=1)
    for _ in range(75):         # straw torn from the roof, leaves and chips on the trampled yard
        x, y = r.normal(0.8, 3.0), r.normal(2.0, 3.0)
        hs.place("SM_StrawLitter_A", (x, y, H(x, y) + 0.002), r.uniform(0, 6), r.uniform(0.5, 1.15))
    haze(6, 85, (0.011, 0.0145, 0.021), 0.90)
    hs.camera((1.75, -5.6, 2.05), (0.70, 1.6, 1.08), 35, 4.0, 6.2)
    hs.render(TARGET / "review_c_night_combat.jpg", "Blender preview, not a game screenshot - C: night combat staging, 35 mm")


FRAMES = {"closeup": closeup, "day": day, "night": night}

if __name__ == "__main__":
    TARGET.mkdir(parents=True, exist_ok=True)
    wanted = [a for a in sys.argv[sys.argv.index("--") + 1:] if not a.startswith("--")] if "--" in sys.argv else []
    for name, function in FRAMES.items():
        if not wanted or name in wanted:
            function()
            if not DRAFT:
                sys.path.insert(0, str(hs.ROOT / "Tools" / "Art"))
                from asset_csv import record_built
                record_built([Path(bpy.context.scene.render.filepath)], "SourceArt/scripts/render_review.py")
