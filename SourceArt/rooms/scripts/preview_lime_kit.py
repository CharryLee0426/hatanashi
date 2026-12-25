"""Pictures of the lime kit in Blender: four views of each piece, and a yard put together from the pieces.

  Blender -b --factory-startup --python-exit-code 1 --python SourceArt/rooms/scripts/preview_lime_kit.py -- FOLDER views [name ...] [--large]
  Blender -b --factory-startup --python-exit-code 1 --python SourceArt/rooms/scripts/preview_lime_kit.py -- FOLDER yard [overcast] [dusk] [platform] [--draft]

Nothing here goes into the game. The materials follow the formula of the engine (import_assets.py) and faces have no back, as there; light and shadow are Cycles'.
YARD is also a proposal for how the pieces work together: (piece, x, y, yaw in degrees[, height[, scale]]) in the axes of the kit.
"""
import json
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parents[1] / "scripts")]
import bpy
import numpy as np

import hata_materials
import hata_scene as hs
import room_kit_lime as kit
from hata_mesh import fbm, noise, rng, smoothstep

SMALL_FBX, SHARED = hs.FBX, json.loads((kit.ROOMS / "shared.json").read_text(encoding="utf-8"))

YARD = [
    ("LimeKiln_A", -6.2, 6.6, 14), ("LimeKiln_B", 5.6, 9.4, -24), ("LimeMouth_A", 0.0, 11.4, 0),
    ("LimeStack_A", -2.3, 2.5, 8), ("LimeStack_C", 3.0, 4.9, -14), ("LimeStack_B", -0.4, 6.9, 40),
    ("LimeBundle_A", 0.35, 0.3, -6), ("LimeBundle_A", 3.7, -1.2, -16), ("LimeBundle_B", 6.7, -1.7, 12), ("LimeBundle_A", -7.6, -1.6, 24),
    ("LimeRamp_A", 5.2, 4.1, 0), ("LimePlatform_A", 9.2, 4.1, 0), ("LimePlatform_B", 11.2, 4.1, 0), ("LimePlatform_A", 13.2, 4.1, 0),
    ("LimeMatchRack_A", 9.9, 2.35, 4), ("LimeMatchRack_B", 7.1, 2.0, -10), ("LimeMatchRack_A", 12.6, 2.4, -3),
    ("LimeKeg_A", 10.4, 4.65, 20, 1.2), ("LimeKeg_A", 11.05, 4.75, 130, 1.2), ("LimeKeg_B", 8.35, 2.75, 60), ("LimeKeg_A", 14.4, 2.6, 80),
    ("LimeGunRack_A", 11.4, 5.0, 0, 1.2),
    ("LimeShed_A", -11.0, 1.6, 90), ("LimeSaltBed_A", -11.55, 0.55, 90), ("LimeSaltBed_A", -10.2, 0.75, 92), ("LimeSaltBed_A", -11.5, 2.85, 88), ("LimeTub_A", -8.7, 2.9, 75), ("LimeTub_A", -8.5, 0.9, 110),
    ("LimeHeap_A", -3.3, 6.3, 30), ("LimeHeap_B", -9.4, 6.0, 74), ("LimeFirewood_A", -3.5, 9.6, 82), ("LimeFirewood_A", 3.3, 11.6, 6),
    ("LimeCart_A", 1.9, 8.4, 205), ("LimeBasket_A", -3.9, 4.35, 0), ("LimeBasket_A", -4.45, 4.55, 70), ("LimeBasket_B", -2.5, 4.75, -35), ("LimeBasket_A", 2.7, 6.65, 30),
    ("LimePail_A", -5.2, 3.75, 40), ("LimePail_A", -8.1, 1.95, 200), ("LimeRope_A", -0.95, 1.6, 20), ("LimeRope_A", 4.6, 6.3, 150),
    ("LimeTarget_A", 15.6, 8.6, -30), ("LimeTarget_B", 13.7, 9.8, -22), ("LimeTarget_A", 11.6, 10.6, -14),
    ("LimeCrumbs_A", -4.6, 3.4, 0), ("LimeCrumbs_A", 0.6, 5.7, 130), ("LimeCrumbs_A", 1.7, 2.6, 250), ("LimeCrumbs_A", -1.4, -1.9, 60), ("LimeCrumbs_A", 4.9, 1.0, 200), ("LimeCrumbs_A", -7.3, 3.2, 300),
]
# A ground of trodden lime, as "lime" in "surfaces" of shared.json.
LIME_GROUND = {"texture": "LimeGravel", "tile": 2.2, "tint": [0.98, 1.16, 1.50], "rough": 1.0, "normal": 1.0}
WAYS = [[(-6.6, 3.6), (-3.8, 3.2), (-0.6, 4.6), (1.4, 6.6), (3.2, 9.6)], [(-3.8, 3.2), (-2.6, -0.8), (-1.0, -5.0), (0.4, -12.0)], [(0.0, 10.0), (0.9, 7.6), (1.0, 5.4), (0.2, 3.0), (1.6, -1.5), (1.2, -12.0)]]


def materials():
    """Puts the materials of the rooms and of this kit into the table of the preview."""
    given = {**SHARED["materials"], **kit.MATERIALS}
    names = dict(roughness_scale="rough", normal_strength="normal", tone_variation="tone")
    for name, d in given.items():
        base, chain = {}, [dict(d)]
        while "from" in chain[-1]:
            parent = chain[-1]["from"]
            chain.append(dict(given[parent]) if parent in given and given[parent].get("from") != parent else {"base": parent[3:]})
        for link in reversed(chain):
            if "base" in link:
                base = dict(hata_materials.DEFS[link["base"]])
                continue
            for key, value in link.items():
                if key == "textures":
                    base["maps"] = {slot: str(kit.TEXTURES / (file + ".jpg")) for slot, file in value.items()}
                elif key != "from":
                    base[names.get(key, key)] = tuple(value) if isinstance(value, list) else value
        if "emission" in base:
            base["emission"] = (*base["emission"][:3], 26.0)
        hata_materials.DEFS[name[3:]] = base
    plain, both = hata_materials.setup, kit.two_sided()

    def setup(material, name, wet=0.0, **change):
        """The preview adds noise to worn paint; the engine does not."""
        plain(material, name, wet, **change)
        if name.startswith("Lime"):
            for node in material.node_tree.nodes:
                if node.type == "MATH" and node.operation == "MULTIPLY_ADD" and abs(node.inputs[1].default_value - 1.6) < 1e-4 and abs(node.inputs[2].default_value + 0.8) < 1e-4:
                    node.inputs[1].default_value = node.inputs[2].default_value = 0.0
        if "MI_" + name not in both:                  # the engine leaves out faces that turn their back; Cycles would show them and hide a mistake
            tree = material.node_tree
            out = next(n for n in tree.nodes if n.type == "OUTPUT_MATERIAL")
            choose, glass, where = (tree.nodes.new("ShaderNode" + kind) for kind in ("MixShader", "BsdfTransparent", "NewGeometry"))
            tree.links.new(where.outputs["Backfacing"], choose.inputs[0])
            tree.links.new(out.inputs[0].links[0].from_socket, choose.inputs[1])
            tree.links.new(glass.outputs[0], choose.inputs[2])
            tree.links.new(choose.outputs[0], out.inputs[0])
        return material
    hata_materials.setup = setup


def put(name, position, yaw=0.0, scale=1.0):
    full = name if name.startswith("S") else "SM_Room" + name
    hs.FBX = kit.FBX if (kit.FBX / (full + ".fbx")).exists() else SMALL_FBX
    obj = hs.place(full, position, math.radians(yaw), scale)
    hs.FBX = SMALL_FBX
    return obj


def man(position, yaw):
    """The player's body, 1.63 m, standing."""
    from hata_character import Character
    who = Character(position, math.radians(yaw))
    for side, s in (("l", 1), ("r", -1)):
        who.limb(f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}", (s * 0.25, -0.05, 0.80), (s * 0.6, 0.6, -0.2))
    return who


def box(obj):
    V = np.empty(len(obj.data.vertices) * 3)
    obj.data.vertices.foreach_get("co", V)
    V = V.reshape(-1, 3)
    V = V[V[:, 2] > -0.05]
    return V.min(0), V.max(0)


def views(folder, wanted, large):
    folder.mkdir(parents=True, exist_ok=True)
    for name in kit.KIT:
        if wanted and not any(w in name for w in wanted):
            continue
        hs.reset(40, (900, 675) if large else (480, 360))
        hs.world("HDRI_OvercastDay.hdr", 0.6, 1.0)
        obj = put(name, (0, 0, 0))
        lo, hi = box(obj)
        c, size = (lo + hi) / 2, float(np.linalg.norm(hi - lo))
        plane = bpy.data.meshes.new("floor")
        plane.from_pydata([(-60, -60, 0), (60, -60, 0), (60, 60, 0), (-60, 60, 0)], [], [(0, 1, 2, 3)])
        dull = bpy.data.materials.new("floor")
        dull.use_nodes = True
        next(n for n in dull.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Base Color"].default_value = (0.085, 0.075, 0.062, 1)
        plane.materials.append(dull)
        bpy.context.scene.collection.objects.link(bpy.data.objects.new("floor", plane))
        hs.light("SUN", (0, 0, 10), (4, 5, 4), 1.8, (1.0, 0.95, 0.88), angle=0.12)
        if size > 1.4:
            man((hi[0] + 0.55, 0.3, 0), 200)
        near = 1.42 if size < 3 else 1.30
        for k, d in enumerate(((-0.62, -1.0, 0.45), (0.95, 0.85, 0.65), (0.0, -1.0, 0.10), (0.42, -0.75, 0.30))):
            d = np.array(d) / np.linalg.norm(d)
            far = size * near * (0.62 if k == 3 else 1.0)
            hs.camera(c + d * max(far, 0.7) + [0, 0, 0.0], c - [0, 0, 0.05 * size], 40)
            bpy.context.scene.view_settings.exposure = -0.1
            hs.render(folder / ("%s_%d.jpg" % (name, k + 1)), name + "  " + ("front", "back", "straight", "near")[k])
        print("views", name, flush=True)


def _distance(P, way):
    best = np.full(P.shape[:-1], 1e9)
    for a, b in zip(way[:-1], way[1:]):
        a, b = np.array(a), np.array(b)
        t = np.clip(((P - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
        best = np.minimum(best, np.linalg.norm(P - a - t[..., None] * (b - a), axis=-1))
    return best


def height(X, Y):
    P = np.stack([X, Y, 0 * X], -1)
    side = np.abs(X)
    bank = smoothstep(11.35 - 0.55 * smoothstep(1.7, 2.6, side), 11.85 + 1.9 * smoothstep(1.7, 3.2, side) + 0.4 * noise(P, 0.5, 4) * (side > 2.6), Y)
    level = smoothstep(16, 9, np.hypot(X - 1, Y - 3))
    return 2.30 * bank + 0.05 * fbm(P, 0.35, 3, 3) * (1 - 0.8 * level) + 0.012 * fbm(P, 2.0, 2, 5) + bank * 0.18 * fbm(P, 0.5, 3, 8)


def lime(X, Y):
    """Share of white dust on the ground."""
    P = np.stack([X, Y], -1)
    Q = np.stack([X, Y, 0 * X], -1)
    share = np.full(X.shape, 0.10)
    for x, y, r in ((-6.2, 4.2, 3.2), (-3.3, 6.2, 2.6), (-9.4, 6.0, 2.4), (0.0, 10.2, 2.8), (5.2, 7.4, 2.2), (-3.9, 4.4, 2.0), (1.9, 8.4, 2.0), (-10.9, 1.6, 2.4)):
        share = np.maximum(share, 0.95 * smoothstep(1.25, 0.25, np.hypot(X - x, Y - y) / r))
    for way in WAYS:
        d = _distance(P, way)
        share = np.maximum(share, 0.40 * smoothstep(0.24, 0.04, np.abs(d - 0.78)) + 0.30 * smoothstep(2.2, 0.3, d))
    return np.clip(share * (0.86 + 0.75 * fbm(Q, 0.9, 4, 6)), 0, 1) * smoothstep(12.4, 11.0, Y)


def ground(size, step):
    s = np.linspace(-size / 2, size / 2, int(size / step) + 1)
    more = size / 2 + step * np.cumsum(1.03 ** np.arange(1, 600))
    more = more[more < 400]
    s = np.concatenate([-more[::-1], s, more])
    X, Y = np.meshgrid(s + 1.0, s + 4.0, indexing="ij")
    n = len(s)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(n - 1), indexing="ij")
    F = np.stack([i * n + j, (i + 1) * n + j, (i + 1) * n + j + 1, i * n + j + 1], -1).reshape(-1, 4)
    mesh = bpy.data.meshes.new("Yard")
    mesh.vertices.add(n * n)
    mesh.vertices.foreach_set("co", np.stack([X, Y, height(X, Y)], -1).astype(np.float32).ravel())
    mesh.loops.add(F.size)
    mesh.loops.foreach_set("vertex_index", F.astype(np.int32).ravel())
    mesh.polygons.add(len(F))
    mesh.polygons.foreach_set("loop_start", np.arange(0, F.size, 4, dtype=np.int32))
    mesh.update(calc_edges=True)
    mesh.shade_smooth()
    Q = np.stack([X, Y, 0 * X], -1)
    wild = np.clip(np.maximum(smoothstep(11.6, 12.8, Y), smoothstep(12.0, 17.0, np.hypot(X - 1, Y - 2) + 2.2 * fbm(Q, 0.4, 3, 9))), 0, 1)
    for label, value in (("Lime", lime(X, Y)), ("Wild", wild)):
        mesh.attributes.new(label, "FLOAT", "POINT").data.foreach_set("value", value.astype(np.float32).ravel())
    mat = bpy.data.materials.new("YardGround")
    mat.use_nodes = True
    t = mat.node_tree
    t.nodes.clear()
    m, mix = hata_materials._math, hata_materials._mix
    out, bsdf, where = t.nodes.new("ShaderNodeOutputMaterial"), t.nodes.new("ShaderNodeBsdfPrincipled"), t.nodes.new("ShaderNodeTexCoord")
    t.links.new(bsdf.outputs[0], out.inputs[0])

    def layer(surface):
        texture = surface["texture"]
        folder = kit.TEXTURES if (kit.TEXTURES / ("T_%s_D.jpg" % texture)).exists() else hata_materials.TEXTURES
        scale = t.nodes.new("ShaderNodeMapping")
        scale.inputs["Scale"].default_value = (1 / surface["tile"],) * 3
        t.links.new(where.outputs["Object"], scale.inputs[0])
        nodes = [hata_materials._image(t, str(folder / ("T_%s_%s.jpg" % (texture, k))), k == "D") for k in ("D", "N", "ORM")]
        for node in nodes:
            t.links.new(scale.outputs[0], node.inputs[0])
        return [mix(t, 1.0, nodes[0].outputs[0], tuple(surface["tint"]), "MULTIPLY"), nodes[1].outputs[0], nodes[2].outputs[0]]

    soil, white, wild = layer(dict(SHARED["surfaces"]["earth"], tint=[0.80, 0.72, 0.62])), layer(LIME_GROUND), layer(SHARED["surfaces"]["grass"])
    share = []
    for label in ("Lime", "Wild"):
        node = t.nodes.new("ShaderNodeAttribute")
        node.attribute_name = label
        share.append(node.outputs["Fac"])
    patch = t.nodes.new("ShaderNodeTexNoise")
    t.links.new(where.outputs["Object"], patch.inputs["Vector"])
    patch.inputs["Scale"].default_value, patch.inputs["Detail"].default_value = 2.3, 9.0
    ragged = [m(t, "MULTIPLY_ADD", m(t, "ADD", s, m(t, "MULTIPLY_ADD", patch.outputs[0], 1.9, -0.95)), 1.7, -0.45, clamp=True) for s in share]
    parts = [mix(t, ragged[1], mix(t, ragged[0], a, b), c) for a, b, c in zip(soil, white, wild)]
    t.links.new(parts[0], bsdf.inputs["Base Color"])
    split = t.nodes.new("ShaderNodeSeparateColor")
    t.links.new(parts[2], split.inputs[0])
    t.links.new(split.outputs[1], bsdf.inputs["Roughness"])
    flip, join, bump = t.nodes.new("ShaderNodeSeparateColor"), t.nodes.new("ShaderNodeCombineColor"), t.nodes.new("ShaderNodeNormalMap")
    t.links.new(parts[1], flip.inputs[0])
    t.links.new(flip.outputs[0], join.inputs[0])
    t.links.new(m(t, "SUBTRACT", 1.0, flip.outputs[1]), join.inputs[1])
    t.links.new(flip.outputs[2], join.inputs[2])
    t.links.new(join.outputs[0], bump.inputs[1])
    t.links.new(bump.outputs[0], bsdf.inputs["Normal"])
    mesh.materials.append(mat)
    bpy.context.scene.collection.objects.link(bpy.data.objects.new("Yard", mesh))


def yard(folder, kind, draft):
    folder.mkdir(parents=True, exist_ok=True)
    hs.reset(48 if draft else 160, (1280, 720) if draft else (1920, 1080))
    H = lambda x, y: float(height(np.array(float(x)), np.array(float(y))))
    ground(34, 0.12 if draft else 0.06)
    for name, x, y, yaw, *more in YARD:
        up, scale = (*more, 0.0, 1.0)[:2] if len(more) != 1 else (more[0], 1.0)
        level = 0.0 if up or "Platform" in name or "Ramp" in name else H(x, y)
        put(name, (x, y, up + level), yaw, scale)
    g = rng("yard", 3)
    for k in range(150):
        x, y = g.uniform(-60, 60), g.uniform(32, 70)
        put("SM_TreeCedar_" + "ABC"[int(g.integers(3))], (x, y, 1.0 + 0.10 * (y - 26)), g.uniform(0, 360), g.uniform(0.75, 1.15))
    for k in range(330):
        x, y = g.uniform(-24, 28), g.uniform(12.6, 24)
        put("SM_GrassSusuki_A" if k % 6 == 0 else "SM_GrassTuft_A", (x, y, H(x, y) - 0.03), g.uniform(0, 360), g.uniform(0.7, 1.4))
    if kind == "overcast":
        hs.world("HDRI_OvercastDay.hdr", 0.4, 1.15)
        hs.light("SUN", (0, 0, 10), (3.0, 4.6, 0.6), 1.1, (1.0, 0.97, 0.93), angle=0.22)
        man((-0.55, -3.3, H(-0.55, -3.3)), 176)
        hs.camera((-1.9, -7.6, 2.3), (0.25, 4.5, 1.05), 23)
        exposure = -0.1
    elif kind == "dusk":
        hs.world("HDRI_OvercastDay.hdr", 2.2, 0.30, (1.10, 0.86, 0.86))
        hs.light("SUN", (0, 0, 10), (-7.0, 6.5, 7.6), 2.4, (1.0, 0.52, 0.26), angle=0.03)
        man((-3.55, -0.9, H(-3.55, -0.9)), 215)
        hs.camera((-0.9, -4.6, 2.2), (-7.3, 5.0, 1.05), 24)
        exposure = 0.45
    else:
        hs.world("HDRI_OvercastDay.hdr", 2.2, 0.28, (1.10, 0.86, 0.86))
        hs.light("SUN", (0, 0, 10), (9.0, 3.4, 7.8), 2.3, (1.0, 0.52, 0.26), angle=0.03)
        man((7.35, -1.7, H(7.35, -1.7)), 160)
        hs.camera((5.6, -5.4, 2.2), (9.9, 4.4, 1.15), 25)
        exposure = 0.35
    for (x, y, yaw), z, reach in (((-6.2, 6.6, 14), 0.5, 1.35), ((0.0, 11.4, 0), 0.5, -0.05)):          # the fires in the two kilns
        a = math.radians(yaw)
        hs.light("POINT", (x + math.sin(a) * reach, y - math.cos(a) * reach, z), None, 26 if kind == "overcast" else 40, (1.0, 0.36, 0.09), 0.18)
    if kind != "overcast":
        for x, y in ((9.55, 2.2), (12.25, 2.3)):
            hs.light("POINT", (x, y, 0.32), None, 5, (1.0, 0.38, 0.10), 0.10)
    bpy.context.scene.view_settings.exposure = exposure
    hs.render(folder / ("yard_%s%s.jpg" % (kind, "_draft" if draft else "")), "Blender preview of the lime kit - not a game screenshot")


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:]
    folder, what, rest = Path(arguments[0]), arguments[1], [v for v in arguments[2:] if not v.startswith("--")]
    materials()
    if what == "views":
        views(folder, rest, "--large" in arguments)
    else:
        for kind in rest or ("overcast", "dusk", "platform"):
            yard(folder, kind, "--draft" in arguments)


if __name__ == "__main__":
    main()
