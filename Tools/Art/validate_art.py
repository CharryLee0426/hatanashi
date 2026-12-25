#!/usr/bin/env python3
"""Reopen every exported FBX and check it against asset_manifest.json, materials.json and the naming rules.

  python3 Tools/Art/validate_art.py [--root DIR] [--report] [name filters]

The script starts Blender itself. It checks scale, names, UVs, normals, triangle budgets, LOD order and silhouettes, UCX
collision and its place, doorways, material slots, texture sizes, skin weights, plates that would bend, provenance rows and the total size. Scale and
hierarchy are read from the raw FBX, because Blender hides both. With name filters only the matching FBX files are opened, but
every layout that uses one of them is still measured. A filter that matches nothing is an error. Exit code 0 only if nothing failed.
"""
import json
import re
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fbx_raw
from asset_csv import ROOT, read_rows, sha256_file

SIZE_LIMIT_MB = 1400                # agreed for the five chapters, see section 5 of Docs/ART.md
# Only the hero is seen from close by, so everybody new gets 1K at most. The heads of chapter 1 are older than this rule.
BODY_TEXTURE = re.compile(r"T_(?!Sakichi)\w*(Head|Skin|Hair|Cloth|Armour)_(D|N|ORM)")
OLD_HEADS = re.compile(r"T_(Alin|Charcoal|Child|Gonzo|Hiiragi|Kahei|Nun|Otsune|Peddler|Porter|Sakube|Yoichi)Head_(D|N|ORM)")
# Enemies carry the id that the game data gives them: SK_ashigaru_swarmer.
NAME = re.compile(r"^(SM_(Mound_)?[A-Z][A-Za-z0-9]*_[A-Z]|SK_[A-Za-z][A-Za-z0-9]*(_[A-Za-z0-9]+)*)$")
STIFF = re.compile(r"^MI_(Mask)?(Lacquer|Iron|Steel|Bone)")        # what these materials cover must not bend with the skeleton
# The player: capsule radius 0.40 m and height 1.80 m in HataCharacter.cpp, step height 0.45 m (Unreal's default).
CAPSULE_WIDTH, CLEAR_WIDTH, CLEAR_HEIGHT, STEP = 0.80, 1.00, 1.85, 0.45
# How far a lower level may move the bounding box (share of the object's diagonal) and how much of the outline it must keep.
# One centimetre is always allowed: on small plants it is one blade's width.
LOD_SHIFT, LOD_OUTLINE, LOD_SLACK = (0.02, 0.04), (0.86, 0.72), 0.01
HULL_OUTSIDE = 0.15       # metres that collision may stick out of LOD0 on any side: more is a wall that nobody sees
TEXTURE = re.compile(r"^T_[A-Z][A-Za-z0-9]*_(D|N|ORM)$")
MAKEHUMAN = ("extensions.blender.org/", "makehuman_system_assets_cc0.zip", "mpfb2/blob/master/LICENSE.md")
BONES = {"pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "head", "clavicle_l", "upperarm_l", "lowerarm_l", "hand_l", "thigh_l", "calf_l", "foot_l",
         "ball_l", "clavicle_r", "upperarm_r", "lowerarm_r", "hand_r", "thigh_r", "calf_r", "foot_r", "ball_r"}


STANDS_IN_A_WALL = ("SM_MinkaDoor_A", "SM_MinkaDoor_B")      # measured in layouts.json, with the posts beside them


def image_size(path):
    """Pixel size from the header of a PNG or JPEG."""
    data = path.read_bytes()
    if data[:8] == b"\x89PNG\r\n\x1a\n":
        return struct.unpack(">II", data[16:24])
    at = 2
    while data[:2] == b"\xff\xd8" and at < len(data) - 9:
        marker, length = data[at + 1], struct.unpack(">H", data[at + 2:at + 4])[0]
        if 0xC0 <= marker <= 0xCF and marker not in (0xC4, 0xC8, 0xCC):
            return struct.unpack(">HH", data[at + 5:at + 9])[::-1]
        at += 2 + length
    raise ValueError(f"{path.name} is neither PNG nor JPEG")


def check_provenance(art, errors):
    """Every binary needs a row with an accepted licence and its present hash, and every row its file."""
    rows = read_rows(art.parent / "LICENSES" / "assets.csv")
    for path in sorted(p for folder in ("fbx", "textures", "hdri", "review") if (art / folder).exists() for p in (art / folder).iterdir() if p.is_file() and not p.name.startswith(".")):
        name = path.relative_to(art.parent).as_posix()
        row = rows.get(name)
        if row is None:
            errors.append(f"{path.name}: no row in LICENSES/assets.csv")
            continue
        if row["sha256"] != sha256_file(path):
            errors.append(f"{path.name}: SHA-256 differs from LICENSES/assets.csv")
        if row["licence"] not in ("Original", "CC0-1.0"):
            errors.append(f"{path.name}: licence {row['licence'] or '(empty)'} in assets.csv, expected Original or CC0-1.0")
        if not row["author"] or not row["source_url"]:
            errors.append(f"{path.name}: author or source is empty in assets.csv")
        if path.name.startswith("SK_") and (row["licence"] != "CC0-1.0" or any(part not in row["source_url"] for part in MAKEHUMAN)):
            errors.append(f"{path.name}: the row must be CC0-1.0 and name the MPFB data, the MakeHuman asset pack and the licence text")
    for name in rows:
        if name.startswith("SourceArt/") and not (art.parent / name).exists():
            errors.append(f"assets.csv lists {name}, which does not exist")


def check_files(art, errors):
    """Everything that needs no Blender: texture sets and sizes, provenance, raw FBX scale, total size."""
    materials = json.loads((art / "materials.json").read_text())["materials"]
    textures = {p.stem: p for p in (art / "textures").iterdir() if p.is_file() and not p.name.startswith(".")}
    for name, spec in materials.items():
        for slot, texture in spec["textures"].items():
            if texture not in textures:
                errors.append(f"{name}: texture {texture} is missing")
            if not texture.endswith("_" + slot):
                errors.append(f"{name}: {texture} sits in slot {slot}")
    for stem, path in textures.items():
        if not TEXTURE.match(stem):
            errors.append(f"texture name {stem} breaks T_<Name>_D|N|ORM")
        width, height = image_size(path)
        if width & (width - 1) or height & (height - 1):
            errors.append(f"{path.name}: {width} x {height} is not a power of two, so Unreal makes no mipmaps for it")
        if max(width, height) > 2048:
            errors.append(f"{path.name}: {width} x {height} is larger than 2048")
        elif max(width, height) > 1024 and BODY_TEXTURE.fullmatch(stem) and not OLD_HEADS.fullmatch(stem):
            errors.append(f"{path.name}: {width} x {height}, but a new body gets 1024 at most")
    check_provenance(art, errors)
    for path in sorted((art / "fbx").glob("*.fbx")):
        errors += [f"{path.stem}: {text}" for text in fbx_raw.problems(path, skeletal=path.name.startswith("SK_"))]
        errors += [f"{path.stem}: {text}" for text in fbx_raw.lod_problems(path, path.stem)]
    size = sum(p.stat().st_size for p in art.rglob("*") if p.is_file() and "_cache" not in p.parts and "__pycache__" not in p.parts) / 1e6
    if size > SIZE_LIMIT_MB:
        errors.append(f"SourceArt holds {size:.0f} MB, the limit is {SIZE_LIMIT_MB} MB")
    return size, len(textures), len(materials)


def launch(argv):
    from fetch_cc0 import find_blender
    blender = find_blender()
    if not blender:
        print("Blender not found; set BLENDER", file=sys.stderr)
        return 1
    return subprocess.run([blender, "-b", "--factory-startup", "--python-exit-code", "1", "--python", __file__, "--", *argv]).returncode


# Inside Blender ------------------------------------------------------------------------------------------------------
def inside(argv):
    import bpy
    import bmesh
    import numpy as np
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    art = Path(argv[argv.index("--root") + 1]).resolve() if "--root" in argv else ROOT / "SourceArt"
    filters = [a for i, a in enumerate(argv) if not a.startswith("--") and (i == 0 or argv[i - 1] != "--root")]
    manifest = json.loads((art / "asset_manifest.json").read_text())
    materials = json.loads((art / "materials.json").read_text())["materials"]
    errors = []
    size, textures, slots = check_files(art, errors)
    on_disk = {p.stem for p in (art / "fbx").glob("*.fbx")}
    errors += [f"{n}: in the manifest, but there is no FBX" for n in manifest.keys() - on_disk]
    errors += [f"{n}: FBX without a manifest entry" for n in on_disk - manifest.keys()]
    errors += [f"the filter {f} matches no asset, so nothing was checked for it" for f in filters if not any(f in n for n in on_disk | manifest.keys())]

    def points(o):
        V = np.empty(len(o.data.vertices) * 3)
        o.data.vertices.foreach_get("co", V)
        M = np.array(o.matrix_world)
        return V.reshape(-1, 3) @ M[:3, :3].T + M[:3, 3]

    def tris(o):
        return sum(p.loop_total - 2 for p in o.data.polygons)

    def check_mesh(o, bad):
        me = o.data
        P = points(o)
        if not np.isfinite(P).all():
            bad(f"{o.name} has non-finite vertices")
        if "UVMap" not in me.uv_layers:
            return bad(f"{o.name} has no UVMap")
        uv = np.empty(len(me.loops) * 2)
        me.uv_layers["UVMap"].data.foreach_get("uv", uv)
        uv = uv.reshape(-1, 2)
        idx = np.empty(len(me.loops), np.int64)
        me.loops.foreach_get("vertex_index", idx)
        n = np.empty(len(me.polygons), np.int64)
        me.polygons.foreach_get("loop_total", n)
        if not np.isfinite(uv).all():
            bad(f"{o.name} has non-finite UVs")
        if (n != 3).any():
            return bad(f"{o.name} is not triangulated")
        T, C, I = uv.reshape(-1, 3, 2), P[idx].reshape(-1, 3, 3), np.arange(len(n))
        a, b = T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]
        flat = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) < 1e-12
        G = np.cross(C[:, 1] - C[:, 0], C[:, 2] - C[:, 0])
        area = np.linalg.norm(G, axis=1)
        mat = np.empty(len(n), np.int64)
        me.polygons.foreach_get("material_index", mat)
        needs = np.array([bool(materials.get(m.name.split(".")[0], {}).get("textures")) if m else True for m in me.materials])[mat]
        share = area[flat & needs].sum() / max(area.sum(), 1e-12)
        if share > 0.005:
            bad(f"{o.name}: {share:.1%} of the area has degenerate UVs")
        if (area < 1e-14).mean() > 0.01:
            bad(f"{o.name}: {(area < 1e-14).mean():.1%} zero-area triangles")
        N = np.empty(len(me.loops) * 3)
        me.corner_normals.foreach_get("vector", N)
        N = N.reshape(-1, 3, 3) @ np.array(o.matrix_world.to_3x3()).T
        wrong = (np.einsum("ikj,ij->ik", N, G / np.maximum(area, 1e-14)[:, None]).mean(1) < -0.2) & (area > 1e-9)
        if wrong.mean() > 0.01:
            bad(f"{o.name}: {wrong.mean():.1%} of the normals point against the winding")
        return P, idx.reshape(-1, 3), mat, G / np.maximum(area, 1e-14)[:, None]

    def back_faces(o, P, F, mat, G, grounded):
        """Shares of outside views that hit a back face, for one-sided and two-sided materials.

        One-sided back faces are invisible in the engine. Loose straw and leaves are two-sided and face any way.
        """
        tree = BVHTree.FromPolygons(P.tolist(), F.tolist())
        one_sided = np.array([not materials.get(m.name.split(".")[0], {}).get("two_sided") for m in o.data.materials])
        centre, radius = (P.min(0) + P.max(0)) / 2, np.linalg.norm(np.ptp(P, axis=0))
        r = np.random.default_rng(1)
        hits, back, names = [0, 0], [0, 0], {}
        # Aim inside faces: rays that graze a shared vertex can slip through to the far side.
        share = np.linalg.norm(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]), axis=1)
        picks = r.choice(len(F), size=700, p=share / share.sum())
        aims = np.einsum("ik,ikj->ij", r.dirichlet((2, 2, 2), 700), P[F[picks]])
        ways = r.normal(size=(700, 3))
        ways[:, 2] = np.abs(ways[:, 2])          # nobody looks up from below the ground
        ways /= np.linalg.norm(ways, axis=1)[:, None]
        for aim, way in zip(aims, ways):
            hit = tree.ray_cast(Vector(aim + way * radius), Vector(-way))
            if hit[0] is None or (grounded and hit[0].z < 0):
                continue
            kind = 0 if one_sided[mat[hit[2]]] else 1
            hits[kind] += 1
            if G[hit[2]] @ way < -0.05:
                back[kind] += 1
                key = o.data.materials[mat[hit[2]]].name.split(".")[0]
                names[key] = names.get(key, 0) + 1
        return back[0] / max(sum(hits), 1), back[1] / max(sum(hits), 1), names

    def check_hull(o, bad):
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
        open_edges = sum(not e.is_manifold for e in bm.edges)
        if open_edges:
            bad(f"{o.name}: {open_edges} non-manifold collision edges")
        if bm.calc_volume(signed=True) <= 1e-7:
            bad(f"{o.name}: collision hull has no volume or is inside out")
        V = np.array([v.co for v in bm.verts])
        scale = np.linalg.norm(np.ptp(V, axis=0))
        for f in bm.faces:
            if ((V - np.array(f.verts[0].co)) @ np.array(f.normal)).max() > 0.004 * scale + 1e-4:
                bad(f"{o.name}: collision hull is not convex")
                break
        bm.free()

    def outline(o, lo, cell, shape):
        """Cells that the object covers seen along X, along Y and from above."""
        P = points(o)
        F = np.empty(len(o.data.loops), np.int64)
        o.data.loops.foreach_get("vertex_index", F)
        F = F.reshape(-1, 3)
        area = np.linalg.norm(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]), axis=1)
        r = np.random.default_rng(3)
        pick = r.choice(len(F), 300000, p=area / area.sum())
        Q = np.einsum("ik,ikj->ij", r.dirichlet((1, 1, 1), len(pick)), P[F[pick]])
        idx = np.clip(((Q - lo) / cell).astype(int), 0, shape - 1)
        views = []
        for drop in range(3):
            u, v = [k for k in range(3) if k != drop]
            grid = np.zeros((shape[u], shape[v]), bool)
            grid[idx[:, u], idx[:, v]] = True
            views.append(grid)
        return views

    def grow(grid):
        """The cells and their direct neighbours: a shift of one cell is no visible pop."""
        out = grid.copy()
        out[1:] |= grid[:-1]
        out[:-1] |= grid[1:]
        out[:, 1:] |= out[:, :-1].copy()
        out[:, :-1] |= out[:, 1:].copy()
        return out

    def check_silhouette(levels, bad):
        boxes = [np.stack([points(o).min(0), points(o).max(0)]) for o in levels]
        size = np.linalg.norm(boxes[0][1] - boxes[0][0])
        lo, hi = np.min([b[0] for b in boxes], 0), np.max([b[1] for b in boxes], 0)
        cell = size / 70
        shape = np.maximum(np.ceil((hi - lo) / cell).astype(int), 1)
        full = outline(levels[0], lo, cell, shape)
        report = []
        for k in (1, 2):
            shift = np.abs(boxes[k] - boxes[0]).max() / size
            views = outline(levels[k], lo, cell, shape)
            # Share of cells on which both levels agree, forgiving one cell of slack.
            keep = min(((a & grow(b)).sum() + (b & grow(a)).sum()) / max(a.sum() + b.sum(), 1) for a, b in zip(full, views))
            report.append((shift, keep))
            if shift > max(LOD_SHIFT[k - 1], LOD_SLACK / size):
                bad(f"LOD{k} moves the outline by {shift:.1%} of the object's size, the limit is {LOD_SHIFT[k - 1]:.0%}")
            if keep < LOD_OUTLINE[k - 1]:
                bad(f"LOD{k} keeps only {keep:.0%} of the outline, the limit is {LOD_OUTLINE[k - 1]:.0%}")
        return report

    def opening(hulls, reach=1.0):
        """Widest gap for someone who walks along Y through the opening at X: (from, to), with its walls included.

        hulls: vertex and face arrays in the module's frame. Only the part between step height and head height counts.
        """
        spans = []
        for V, faces in hulls:
            bm = bmesh.new()
            verts = [bm.verts.new(v) for v in V]
            for f in faces:
                bm.faces.new([verts[i] for i in f])
            for point, normal in (((0, 0, STEP), (0, 0, -1)), ((0, 0, CLEAR_HEIGHT), (0, 0, 1)), ((0, -reach, 0), (0, -1, 0)), ((0, reach, 0), (0, 1, 0))):
                bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=point, plane_no=normal, clear_outer=True)
            x = [v.co.x for v in bm.verts]
            bm.free()
            if x:
                spans.append((min(x), max(x)))
        gaps, edge = [], None
        for a, b in sorted(spans):
            if edge is not None and a > edge:
                gaps.append((edge, a))
            edge = b if edge is None else max(edge, b)
        return max(gaps, key=lambda g: g[1] - g[0], default=(0.0, 0.0))

    def check_passage(label, kind, hulls, bad):
        a, b = opening(hulls)
        if kind == "open" and b - a < CLEAR_WIDTH:
            bad(f"{label} leaves {b - a:.2f} m of clear collision width up to {CLEAR_HEIGHT:.2f} m height, at least {CLEAR_WIDTH:.2f} m is needed for the {CAPSULE_WIDTH:.2f} m player capsule")
        if kind == "shut" and b - a > CAPSULE_WIDTH / 2:
            bad(f"{label} is shut, but there is a gap of {b - a:.2f} m in its collision")
        return b - a

    collision, lods, doors = {}, {}, {}

    houses = json.loads((art / "layouts.json").read_text())["layouts"] if (art / "layouts.json").exists() else {}
    chosen = {n for n in on_disk & manifest.keys() if not filters or any(f in n for f in filters)}
    houses = {house: items for house, items in houses.items() if not filters or any(item[0] in chosen for item in items)}
    neighbours = {item[0] for items in houses.values() for item in items} & on_disk & manifest.keys() - chosen

    done = 0
    for name in sorted(neighbours):        # not selected, but part of a layout that is: only their collision is needed
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.wm.fbx_import(filepath=str(art / "fbx" / f"{name}.fbx"), import_colors="LINEAR")
        collision[name] = [(points(o), [tuple(p.vertices) for p in o.data.polygons]) for o in bpy.data.objects if o.type == "MESH" and o.name.startswith("UCX_")]
    for name in sorted(chosen):
        done += 1
        entry = manifest[name]
        bad = lambda text, name=name: errors.append(f"{name}: {text}")
        if not NAME.match(name):
            bad("breaks the naming rule SM_<Name>_<Variant> or SK_<name>")
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.wm.fbx_import(filepath=str(art / "fbx" / f"{name}.fbx"), import_colors="LINEAR")
        meshes = {o.name: o for o in bpy.data.objects if o.type == "MESH"}
        hulls = {n: o for n, o in meshes.items() if n.startswith("UCX_")}
        visible = {n: o for n, o in meshes.items() if n not in hulls}
        for o in visible.values():
            for m in o.data.materials:
                slot = m.name.split(".")[0] if m else "(empty)"
                if slot not in materials:
                    bad(f"{o.name} uses material {slot}, which is not in materials.json")
            if "Mask" not in o.data.color_attributes:
                bad(f"{o.name} has no Mask vertex colour")
        order = [f"{name}_LOD{k}" for k in range(3)]
        if set(visible) != set(order):
            bad(f"expected meshes {order}, found {sorted(visible)}")
            continue
        facts = {n: check_mesh(visible[n], bad) for n in order}
        counts = [tris(visible[n]) for n in order]
        if counts != entry["triangles"]:
            bad(f"triangles {counts} differ from the manifest {entry['triangles']}")
        if not counts[0] > counts[1] > counts[2]:
            bad(f"LOD triangles do not fall: {counts}")
        total, box = counts[0], points(visible[order[0]])
        if name.startswith("SM_"):
            for n in hulls:
                if not re.fullmatch(rf"UCX_{name}_\d\d", n):
                    bad(f"collision mesh {n} does not pair with {name}")
                check_hull(hulls[n], bad)
            if len(hulls) != entry["collision_hulls"]:
                bad(f"{len(hulls)} collision hulls, manifest says {entry['collision_hulls']}")
            if hulls:
                H, M = np.concatenate([points(h) for h in hulls.values()]), points(visible[order[0]])
                out = np.maximum(M.min(0) - H.min(0), H.max(0) - M.max(0))
                if out.max() > HULL_OUTSIDE:
                    bad(f"the collision sticks out of the mesh by {out.max():.2f} m along {'XYZ'[int(out.argmax())]}, the limit is {HULL_OUTSIDE:.2f} m")
            lods[name] = check_silhouette([visible[n] for n in order], bad)
            collision[name] = [(points(h), [tuple(p.vertices) for p in h.data.polygons]) for h in hulls.values()]
            if "passage" in entry and name not in STANDS_IN_A_WALL:
                doors[name] = check_passage("the passage", entry["passage"], collision[name], bad)
            if facts[order[0]]:
                hard, loose, names = back_faces(visible[order[0]], *facts[order[0]], "ground" in entry["pivot"])
                plant = any(word in name for word in ("Grass", "Rice", "Tree", "Litter", "BambooStalk", "Reeds"))
                if hard > 0.02 or (loose > 0.25 and not plant):
                    bad(f"{hard + loose:.0%} of the outside views hit back faces ({names})")
        else:
            rigs = [o for o in bpy.data.objects if o.type == "ARMATURE"]
            if len(rigs) != 1:
                bad(f"{len(rigs)} skeletons")
                continue
            missing = BONES - {b.name for b in rigs[0].data.bones}
            if missing:
                bad(f"missing bones {sorted(missing)}")
            lods[name] = check_silhouette([visible[n] for n in order], bad)
            bones = {b.name for b in rigs[0].data.bones}
            for o in visible.values():
                groups = {g.index for g in o.vertex_groups if g.name in bones}
                W = [[g.weight for g in v.groups if g.group in groups and g.weight > 0] for v in o.data.vertices]
                if max(map(len, W)) > 8:
                    bad(f"{o.name}: a vertex has {max(map(len, W))} bone influences")
                off = sum(abs(sum(w) - 1) > 0.02 for w in W)
                if off:
                    bad(f"{o.name}: {off} vertices whose weights do not add up to 1")
                stiff = {i for i, m in enumerate(o.data.materials) if STIFF.match(m.name)}
                weights = [{g.group: g.weight for g in v.groups if g.group in groups} for v in o.data.vertices]
                bent = {o.data.materials[p.material_index].name.split(".")[0] for p in o.data.polygons if p.material_index in stiff
                        for w in [weights[p.vertices[0]]] for v in p.vertices[1:] if any(abs(w.get(g, 0) - weights[v].get(g, 0)) > 0.03 for g in w.keys() | weights[v].keys())}
                if bent:
                    bad(f"{o.name}: plates of {sorted(bent)} would bend: their corners follow different bones")
        if total > entry["triangle_budget"]:
            bad(f"{total} triangles exceed the budget {entry['triangle_budget']}")
        for label, now, want in (("size", np.ptp(box, axis=0), entry["size_m"]), ("minimum", box.min(0), entry["min_m"])):
            if np.abs(now - want).max() > 0.005:
                bad(f"{label} {now.round(3).tolist()} m differs from the manifest {want} m")
    # Doors stand between posts and next to other bays, so they are measured in the assembled houses.
    for house, items in houses.items():
        unknown = {item[0] for item in items} - collision.keys()
        if unknown:
            errors.append(f"layout {house} uses {sorted(unknown)}, which are not in the kit")
            continue
        placed = []
        for name, x, y, z, yaw in items:
            c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
            placed += [(V @ np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]]) + [x, y, z], F) for V, F in collision[name]]
        for name, x, y, z, yaw in items:
            if "passage" in manifest[name]:
                c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
                local = [((V - [x, y, z]) @ np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]]), F) for V, F in placed]
                near = [(V, F) for V, F in local if V[:, 0].max() > -0.5 and V[:, 0].min() < 1.82 + 0.5]
                doors[f"{house}/{name}"] = check_passage(f"{name} in layout {house}", manifest[name]["passage"], near, errors.append)
    if "--report" in argv:
        for name, rows in lods.items():
            print(name, " ".join(f"LOD{k + 1}: bounds {a:.1%} outline {b:.0%}" for k, (a, b) in enumerate(rows)))
        for name, width in doors.items():
            print(f"{name}: clear width {width:.2f} m")
    for e in errors:
        print("FAIL", e)
    scope = f"{done} of {len(on_disk)} FBX files opened (filtered)" if filters else f"{done} FBX files"
    print(f"{'FAILED: ' + str(len(errors)) + ' problems' if errors else 'OK'}: {scope}, {len(houses)} layouts, {slots} materials, {textures} textures, {size:.1f} MB in SourceArt")
    sys.exit(1 if errors else 0)


if __name__ == "__main__":
    try:
        import bpy  # noqa: F401
    except ImportError:
        sys.exit(launch(sys.argv[1:]))
    inside(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
