"""Example assemblies of the modules, in Blender metres: [asset, x, y, z, yaw in degrees].

Unreal uses a left-handed frame: X = x * 100, Y = -y * 100, Z = z * 100, yaw = -yaw.
"""
import json

from hata_mesh import KEN

ROOF_Z = 2.49


def minka(front, right, back, left, engawa=()):
    """A farmhouse of len(front) by 3 bays. Each argument lists wall kinds counter-clockwise from the front left:
    m earth, b boards, w window, d open door, s shut door."""
    kinds = dict(m="SM_MinkaWallMud_A", b="SM_MinkaWallBoard_A", w="SM_MinkaWallWindow_A", d="SM_MinkaDoor_A", s="SM_MinkaDoor_B")
    W, D = len(front) * KEN, len(right) * KEN
    items = []
    for walls, origin, step, yaw in ((front, (0, 0), (1, 0), 0), (right, (W, 0), (0, 1), 90), (back, (W, D), (-1, 0), 180), (left, (0, D), (0, -1), 270)):
        for i, kind in enumerate(walls):
            x, y = origin[0] + step[0] * KEN * i, origin[1] + step[1] * KEN * i
            items.append(["SM_MinkaPost_A", x, y, 0, yaw])
            items.append(["SM_MinkaBeam_A", x, y, 0, yaw])
            if kind in kinds:
                items.append([kinds[kind], x, y, 0, yaw])
    for i in engawa:
        items.append(["SM_MinkaEngawa_A", i * KEN, 0, 0, 0])
    items.append(["SM_MinkaRoofEnd_A", 1.5 * KEN, D / 2, ROOF_Z, 180])
    items.append(["SM_MinkaRoofEnd_A", W - 1.5 * KEN, D / 2, ROOF_Z, 0])
    for i in range(len(front) - 3):
        items.append(["SM_MinkaRoofMid_A", (1.5 + i) * KEN, D / 2, ROOF_Z, 0])
    return items


LAYOUTS = {
    "Minka_A": minka("bdwm", "mbm", "mwbm", "mmb", engawa=(2, 3)),
    "Minka_B": minka("mdb", "wmm", "mmm", "mbm"),
    "Minka_B_Shut": minka("msb", "wmm", "mmm", "mbm"),
}


def write_json(path):
    rounded = {name: [[a, round(x, 4), round(y, 4), round(z, 4), yaw] for a, x, y, z, yaw in items] for name, items in LAYOUTS.items()}
    text = json.dumps(dict(note=__doc__.strip(), layouts=rounded), indent=1)
    path.write_text(text + "\n", encoding="utf-8")
