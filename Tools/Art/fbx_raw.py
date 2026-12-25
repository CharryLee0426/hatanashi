"""Read the node tree of a binary FBX file without Blender, to see exactly what Unreal's importer will see.

Reading a file back through Blender hides the unit scale and the axis turn, because Blender undoes its own conversion.
"""
import struct
import zlib
from pathlib import Path

ARRAYS = {"f": ("f", 4), "d": ("d", 8), "l": ("q", 8), "i": ("i", 4), "b": ("b", 1), "c": ("B", 1)}
SCALARS = {"Y": "<h", "C": "<b", "B": "<b", "I": "<i", "F": "<f", "D": "<d", "L": "<q"}


class Node:
    def __init__(self, name, values, children):
        self.name, self.values, self.children = name, values, children

    def all(self, name):
        return [c for c in self.children if c.name == name]

    def first(self, name):
        return next((c for c in self.children if c.name == name), None)

    def properties(self):
        """Properties70 as {name: [values]}."""
        table = self.first("Properties70")
        return {p.values[0]: p.values[4:] for p in table.children} if table else {}


def _value(data, at, arrays):
    kind = chr(data[at])
    at += 1
    if kind in SCALARS:
        size = struct.calcsize(SCALARS[kind])
        return struct.unpack_from(SCALARS[kind], data, at)[0], at + size
    if kind in "SR":
        size = struct.unpack_from("<I", data, at)[0]
        raw = data[at + 4:at + 4 + size]
        return (raw.decode("utf-8", "replace").split("\0")[0] if kind == "S" else raw), at + 4 + size
    code, width = ARRAYS[kind]
    count, packed, size = struct.unpack_from("<III", data, at)
    raw = data[at + 12:at + 12 + size]
    if not arrays:
        return count, at + 12 + size
    raw = zlib.decompress(raw) if packed else raw
    return struct.unpack(f"<{count}{code}", raw[:count * width]), at + 12 + size


def read(path, arrays=("Matrix", "TransformLink", "Transform")):
    """Top node of the file. Array values are read only below nodes named in `arrays`; elsewhere their length is given."""
    data = Path(path).read_bytes()
    if not data.startswith(b"Kaydara FBX Binary"):
        raise ValueError(f"{path} is not a binary FBX file")
    version = struct.unpack_from("<I", data, 23)[0]
    head, width = ("<QQQB", 25) if version >= 7500 else ("<IIIB", 13)

    def node(at):
        end, count, _, length = struct.unpack_from(head, data, at)
        if end == 0:
            return None, at + width
        name = data[at + width:at + width + length].decode()
        at += width + length
        values, children = [], []
        for _ in range(count):
            value, at = _value(data, at, name in arrays)
            values.append(value)
        while at < end:
            child, at = node(at)
            if child is not None:
                children.append(child)
        return Node(name, values, children), end

    children, at = [], 27
    while True:
        child, at = node(at)
        if child is None:
            return Node("", [version], children)
        children.append(child)


class Model:
    def __init__(self, node):
        self.id, self.name, self.kind = node.values[0], node.values[1], node.values[2]
        p = node.properties()
        self.translation, self.rotation, self.scale = (tuple(p.get(f"Lcl {k}", d)) for k, d in (("Translation", (0, 0, 0)), ("Rotation", (0, 0, 0)), ("Scaling", (1, 1, 1))))
        self.parent = None

    def path(self):
        return (self.parent.path() + "/" if self.parent else "") + self.name


def models(root):
    """Every scene node with its parent resolved."""
    table = {n.values[0]: Model(n) for n in root.first("Objects").all("Model")}
    for link in root.first("Connections").children:
        if link.values[0] == "OO" and link.values[1] in table and link.values[2] in table:
            table[link.values[1]].parent = table[link.values[2]]
    return list(table.values())


def _stretch(m):
    """Largest difference between 1 and the length of an axis of a 4x4 matrix in 16 numbers."""
    return max(abs(sum(v * v for v in m[4 * k:4 * k + 3]) ** 0.5 - 1) for k in range(3))


def lod_groups(root, nodes):
    # The node itself is a plain Null; what makes it an LOD group is the attribute connected to it.
    marks = {a.values[0] for a in root.first("Objects").all("NodeAttribute") if a.values[2] == "LodGroup"}
    marked = {link.values[2] for link in root.first("Connections").children if link.values[1] in marks}
    return [m for m in nodes if m.id in marked]


def lod_problems(path, name, levels=3):
    """Unreal reads levels only from a LodGroup node, and pairs the hulls UCX_<name>_NN with the name of that node."""
    root = read(path)
    nodes = models(root)
    groups = lod_groups(root, nodes)
    if [g.name for g in groups] != [name]:
        return [f"raw FBX: LOD groups {[g.name for g in groups]}, expected one called {name}"]
    found, want = [m.name for m in nodes if m.parent is groups[0]], [f"{name}_LOD{k}" for k in range(levels)]
    if found != want:
        return [f"raw FBX: the LOD group holds {found}, expected {want} in this order"]
    return []


def problems(path, skeletal=False):
    """What would make Unreal rescale or turn the asset, as a list of sentences."""
    root = read(path)
    found = []
    settings = root.first("GlobalSettings").properties()
    unit = settings.get("UnitScaleFactor", [0])[0]
    if abs(unit - 1) > 1e-6:
        found.append(f"raw FBX: UnitScaleFactor is {unit}, expected 1 (centimetres)")
    axes = [settings.get(k, [None])[0] for k in ("UpAxis", "UpAxisSign", "FrontAxis", "FrontAxisSign", "CoordAxis", "CoordAxisSign")]
    if axes != [2, 1, 1, -1, 0, 1]:
        found.append(f"raw FBX: axes {axes} are not Unreal's import axes (Z up, right-handed)")
    nodes = models(root)
    for m in nodes:
        if max(abs(s - 1) for s in m.scale) > 1e-4:
            found.append(f"raw FBX: node {m.path()} carries scale {[round(s, 4) for s in m.scale]}")
    if not skeletal:
        return found
    bones = [m for m in nodes if m.kind in ("LimbNode", "Root")]
    tops = [m for m in bones if m.parent is None or m.parent.kind not in ("LimbNode", "Root")]
    if len(tops) != 1:
        found.append(f"raw FBX: {len(tops)} skeleton roots {[m.path() for m in tops]}, expected one")
    for top in tops:
        if top.parent is not None:
            found.append(f"raw FBX: {top.parent.kind} node {top.parent.path()} sits above the skeleton and would become an extra bone")
        if top.name != "Root":
            found.append(f"raw FBX: the top bone is called {top.name}, expected Root")
        if max(map(abs, top.rotation)) > 1e-3 or max(map(abs, top.translation)) > 1e-3:
            found.append(f"raw FBX: {top.name} is not at the origin without rotation: moved {top.translation}, turned {top.rotation}")
    groups = lod_groups(root, nodes)
    for m in nodes:
        if m.kind == "Mesh" and m.parent is not None and (m.parent not in groups or m.parent.parent is not None):
            found.append(f"raw FBX: mesh {m.path()} hangs in the hierarchy; Unreal can turn it into a bone")
    pelvis = next((m for m in bones if m.name == "pelvis"), None)
    if pelvis is None or not 40 < sum(v * v for v in pelvis.translation) ** 0.5 < 120:
        found.append(f"raw FBX: the pelvis sits at {pelvis and [round(v, 2) for v in pelvis.translation]}, expected 40 (a small child) to 120 cm from the root")
    objects = root.first("Objects")
    poses = [entry for node in objects.all("Pose") for entry in node.all("PoseNode")]
    clusters = [node for node in objects.all("Deformer") if node.first("TransformLink")]
    for label, matrices in (("bind pose entries", [e.first("Matrix").values[0] for e in poses]), ("skin clusters", [c.first("TransformLink").values[0] for c in clusters])):
        scaled = sum(_stretch(m) > 1e-3 for m in matrices)
        if scaled:
            found.append(f"raw FBX: {scaled} of {len(matrices)} {label} carry a scale")
    return found
