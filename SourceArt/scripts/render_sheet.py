"""Contact sheet of every kit asset. Args: output folder, optional name filters. Frames are joined by make_sheet()."""
import json
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy
import numpy as np

import hata_scene as hs


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    out, wanted = Path(args[0]), args[1:]
    out.mkdir(parents=True, exist_ok=True)
    manifest = json.loads((hs.ROOT / "SourceArt" / "asset_manifest.json").read_text())
    for name in manifest:
        if not name.startswith("SM_") or (wanted and not any(w in name for w in wanted)):
            continue
        hs.reset(48, (640, 480))
        hs.world("HDRI_OvercastDay.hdr", 0.6, 1.1)
        obj = hs.place(name)
        V = np.empty(len(obj.data.vertices) * 3)
        obj.data.vertices.foreach_get("co", V)
        V = V.reshape(-1, 3)
        lo, hi = V.min(0), V.max(0)
        c, size = (lo + hi) / 2, np.linalg.norm(hi - lo)
        plane = bpy.data.meshes.new("floor")
        z = lo[2] - 0.002 if lo[2] > -0.3 else -0.001
        plane.from_pydata([(-60, -60, z), (60, -60, z), (60, 60, z), (-60, 60, z)], [], [(0, 1, 2, 3)])
        if "Well" not in name and "Landing" not in name:
            bpy.context.scene.collection.objects.link(bpy.data.objects.new("floor", plane))
        hs.light("SUN", (0, 0, 10), (4, 5, 4), 2.2, (1.0, 0.93, 0.83), angle=0.06)
        # Long thin props are seen from the side, everything else three-quarter from the front.
        d = np.array([0.55, -1.0, 0.42]) if (hi - lo)[0] < 4 * max((hi - lo)[1:]) else np.array([0.1, -1.0, 0.35])
        d = d / np.linalg.norm(d)
        hs.camera(c + d * size * (1.42 if (hi - lo)[2] < 0.6 * size else 1.75), c, 50)
        hs.render(out / f"{name}.jpg", name)


main()
