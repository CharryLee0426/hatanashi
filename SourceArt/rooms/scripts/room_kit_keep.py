"""Kit of the keep and of the ledger house: stone walls, posts and beams, sliding doors, mats, shelves full of registers, torn paper, lamps and a court of white sand.

  Blender -b --factory-startup --python-exit-code 1 --python SourceArt/rooms/scripts/room_kit_keep.py -- [--check] [--paint] [--licences] [name ...]
  Blender -b --factory-startup --python-exit-code 1 --python SourceArt/rooms/scripts/room_kit_keep.py -- --pictures FOLDER [views|reading|shelves|hall|court ...] [name ...] [--draft]

Makes everything that belongs to the kit from nothing: SourceArt/rooms/textures/T_Keep* (painted by this script, --paint makes them anew), SourceArt/rooms/fbx/SM_RoomKeep*.fbx, the manifest
kits/keep.json and the materials kits/keep.materials.json. Names build only a part. --check builds nothing. Every run checks the sizes that the rooms rely on, that the stairs end
at the height of the floor above, and that nobody looks at the back of a face.
--licences brings the rows of this kit in LICENSES/assets.csv up to date. --pictures shows the result: four views of each piece, and four rooms put together from the pieces.

How a room is put together (grid 2 m, all heights above the floor):
  floor pieces have their pivot in their upper face, so mats, planks and sills lie flush at one height;
  walls, headers and beams start at the middle of their left post and run along +X, outer side to -Y;
  posts are 3.6 m high, a wall ends below the lintel at 2.4 m, a header closes 2.4 to 3.6 m (Header_A, C and D in turn over 2 m, Header_B over doors and openings of 4 m), beams lie on the posts (underside 3.6 m),
  also along the outer walls, where they close the gap below the ceiling, and a ceiling lies on the beams (3.96 m).
  Storeys: 4.12 m from floor to floor; the ceiling is the floor above. Stair_A with Stair_B on its landing (at x = 5 m, z = 2.06 m) leads from one to the next, 8 m along. The hole for it has to be 8 m wide and
  12 m long, from 4 m before the foot to the head, or the camera, 4.6 m up on the landing, meets the floor above. Ceiling_A turned by 90 degrees closes the sides of the hole; Beam_B carries its rim, Edge_A
  covers it, Rail_A with a RailPost_A at every joint stands on it (their middles 6 cm outside the line where the floor begins). Stair_B brings 4 m of edge along, with short rails.
  A platform: Stage_A is its front, 2.06 m high, between Post_A set at z = -1.56 m; Stair_B alone, on the floor, leads up to it. A hall in which one fights on both heights has its walls standing on 2.06 m all
  round, Stage_A below them, and its ceiling at 2.06 + 3.96 m. GreatPost_A at scale 1.35 goes through both. Raise the ground of the
  room to 2.04 m below the platform and in a slope below the stairs, then its plan knows both; the heights of lamps count from there.
  GreatPost_A goes through a floor, GreatPost_B stands on earth, GreatPost_C is as thick as a man is broad with his arms out and stands in the middle of a hall ("cover": 0, "tag": "pillar", "r": 0.5). Window_A holds its shutter 1.1 m out without stopping anybody: over ground where people walk, take Window_B.
  Stone walls end with StoneEnd_A (left) or StoneEnd_B (right). An inner corner needs no piece: let both walls run 1.3 m past it into each other, because they lean back 1.2 m at the top.
  A ramp along a wall runs half a metre into it, or a gap stays in which a fighter gets caught.
The camera of the game stands 2.6 m above the floor and 4.3 m behind the hero. Its arm passes posts and beams with free air beside them, but it stops at walls, doors, shelves and stairs. The names in
  camera.fades (shared.json) only change how a thing looks that stands between the camera and the hero; they do not let the arm through. So he begins at least 5 m before the wall behind him, or the first
  picture shows him from up close, and in a part at least 8 m wide. Measured, looking along the room: in 4 m the walls take 38 % of the first picture (48 % with shelves), in 6 m 13 %, in 8 m nothing, also with
  shelves on both sides from beside him on; validate_rooms.py --cover allows 12.5 %. In a corridor of 4 m the camera also comes close whenever he looks across. It passes below the beams.
Light, tried in the engine at ev 2.1 inside and 2.5 in the moonlit court: the paper of a lamp stops the light of a lamp inside it, so the light of Andon_A (0.62 m high, about 420 lm, 2400 K) and Lantern_A (1.33 m)
  has "shadow": false; a window less than 1 m behind Andon_A gets a spot as bright as its paper; the shadows come from LampStand_A (its flame at 1.12 m, about 620 lm), two or three in a room. The light of Brazier_A belongs 0.65 m above the coals, about 40 lm, 1700 K: they glow by themselves.

Writing: titles are strokes of quick writing put together at random and chosen so that text recognition takes no single one for a character (MARKS); the lines on the pages are random strokes.
Nothing says anything and no name is in it. That owners wrote the title on the lower cut edge, which looks out of the shelf, is documented; the shapes are made up.
The paintings are made here too.
Tone (blue of the vertex colour) carries soot, damp and the grease of hands; red is dust and dirt from the ground.
"""
import csv
import datetime
import hashlib
import json
import math
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
for place in (str(ROOT / "SourceArt" / "scripts"), str(Path(__file__).resolve().parent)):
    if place not in sys.path:
        sys.path.insert(0, place)

import numpy as np

import hata_mesh
import room_kit_lime as lime
from hata_mesh import catmull, fbm, frame, grain_uv, noise, quad_uv, rng, rock, rope, smoothstep, tube, unit
from room_kit_lime import block, log, lump, moved, ribbon, turned
from room_kit_village import lathe

ROOMS = ROOT / "SourceArt" / "rooms"
FBX, TEXTURES = ROOMS / "fbx", ROOMS / "textures"
MANIFEST, LOOKS = ROOMS / "kits" / "keep.json", ROOMS / "kits" / "keep.materials.json"
TABLE = ROOT / "LICENSES" / "assets.csv"
FULL = 2 * math.pi

LINTEL, POST, BEAM = 2.4, 3.6, 0.36          # underside of the lintel, top of the posts, height of the beams
STOREY = POST + BEAM + 0.16                  # 4.12 m from floor to floor: the ceiling with its joists is the floor above

hata_mesh.TILES.update({"KeepTatami": 0.64, "KeepSand": 1.15, "KeepRock": 2.3})
hata_mesh.LAYOUT.update({"KeepStone": "Stone", "KeepStoneWarm": "Stone", "KeepStoneDark": "Stone", "KeepGranite": "Stone", "KeepWood": "WoodDark", "KeepWoodOld": "WoodGrey", "KeepFloor": "WoodDark", "KeepBoard": "WoodGrey",
                         "KeepPlaster": "PlasterAged", "KeepBronze": "SteelBlade", "KeepInkstone": "Stone", "KeepHem": "Hemp", "KeepSilk": "Linen", "KeepCoal": "IronRust", "KeepEarth": "PaddySoil", "KeepOak": "WoodDark",
                         "KeepBox": "WoodGrey", "KeepRush": "ThatchCut", "KeepShingle": "WoodGrey", "KeepLacquer": "Lacquer", "KeepAsh": "PlasterAged", "KeepGlaze": "ClayPot", "KeepTrodden": "PaddySoil"})

# Same fields as "materials" in shared.json; written to kits/keep.materials.json. What stands in "from" has to come first.
MATERIALS = {
    "MI_KeepStone": {"from": "MI_Stone", "tint": [0.37, 0.365, 0.345], "normal_strength": 1.2, "tone_variation": 0.62, "vary": 0.05},
    "MI_KeepStoneWarm": {"from": "MI_Stone", "tint": [0.43, 0.385, 0.32], "normal_strength": 1.2, "tone_variation": 0.62, "vary": 0.05},
    "MI_KeepStoneDark": {"from": "MI_Stone", "tint": [0.20, 0.205, 0.20], "normal_strength": 1.2, "tone_variation": 0.6, "vary": 0.05},
    "MI_KeepRock": {"textures": {"D": "T_LimeRock_D", "N": "T_LimeRock_N", "ORM": "T_LimeRock_ORM"}, "tint": [0.29, 0.30, 0.305], "roughness_scale": 1.0, "normal_strength": 1.3, "tone_variation": 0.65, "vary": 0.05},
    "MI_KeepGranite": {"from": "MI_Stone", "tint": [0.52, 0.53, 0.52], "normal_strength": 0.9, "tone_variation": 0.5, "vary": 0.05},
    "MI_KeepWood": {"from": "MI_WoodDark", "tint": [0.45, 0.39, 0.325], "roughness_scale": 0.86, "tone_variation": 0.62, "vary": 0.06},
    "MI_KeepWoodOld": {"from": "MI_WoodGrey", "tint": [0.44, 0.35, 0.26], "roughness_scale": 0.92, "tone_variation": 0.62, "vary": 0.06},
    "MI_KeepFloor": {"from": "MI_WoodDark", "tint": [0.36, 0.305, 0.25], "roughness_scale": 0.52, "normal_strength": 0.40, "tone_variation": 0.50, "vary": 0.05},
    "MI_KeepBoard": {"from": "MI_WoodGrey", "tint": [0.62, 0.50, 0.37], "tone_variation": 0.6, "vary": 0.06},
    "MI_KeepBox": {"from": "MI_WoodGrey", "tint": [1.10, 0.84, 0.56], "roughness_scale": 0.9, "tone_variation": 0.5, "vary": 0.06},
    "MI_KeepOak": {"from": "MI_WoodDark", "tint": [0.92, 0.60, 0.36], "roughness_scale": 0.7, "tone_variation": 0.4},
    "MI_KeepShingle": {"from": "MI_WoodGrey", "tint": [0.36, 0.34, 0.31], "roughness_scale": 1.1, "tone_variation": 0.6, "vary": 0.05},
    "MI_KeepLacquer": {"from": "MI_LacquerBlack", "tint": [0.060, 0.047, 0.040], "roughness_scale": 1.3, "tone_variation": 0.3, "worn": [0.17, 0.10, 0.055]},
    "MI_KeepPlaster": {"from": "MI_PlasterAged", "tint": [0.80, 0.70, 0.575], "normal_strength": 0.18, "tone_variation": 0.85, "vary": 0.03},
    "MI_KeepAsh": {"from": "MI_PlasterAged", "tint": [0.13, 0.125, 0.12], "roughness_scale": 3.0, "normal_strength": 0.35, "tone_variation": 0.6},
    "MI_KeepEarth": {"from": "MI_PaddySoil", "tint": [0.50, 0.44, 0.35], "tone_variation": 0.6, "vary": 0.05},
    "MI_KeepTrodden": {"from": "MI_PaddySoil", "tint": [1.75, 1.42, 1.06], "roughness_scale": 1.0, "normal_strength": 0.30, "tone_variation": 0.45, "vary": 0.03},
    "MI_KeepGlaze": {"from": "MI_ClayPot", "tint": [0.120, 0.052, 0.026], "roughness_scale": 0.42, "normal_strength": 0.35, "tone_variation": 0.8, "vary": 0.0},
    "MI_KeepTatami": {"textures": {"D": "T_KeepTatami_D", "N": "T_KeepTatami_N", "ORM": "T_KeepTatami_ORM"}, "tint": [1.0, 1.0, 1.0], "roughness_scale": 1.0, "normal_strength": 1.0, "tone_variation": 0.55, "vary": 0.10},
    "MI_KeepHem": {"from": "MI_Hemp", "tint": [0.090, 0.088, 0.105], "tone_variation": 0.4, "translucent": 0.0},
    "MI_KeepPaper": {"textures": {"D": "T_KeepPaper_D"}, "tint": [1.0, 1.0, 1.0], "roughness_scale": 0.92, "normal_strength": 0.0, "tone_variation": 0.6, "vary": 0.04},
    "MI_KeepSheet": {"from": "MI_KeepPaper", "tint": [1.05, 1.04, 1.02], "translucent": 0.22, "two_sided": True, "tone_variation": 0.5},
    "MI_KeepScreen": {"textures": {"D": "T_KeepScreen_D"}, "tint": [1.0, 1.0, 1.0], "roughness_scale": 0.85, "normal_strength": 0.0, "tone_variation": 0.6, "vary": 0.03},
    "MI_KeepScreenGold": {"from": "MI_KeepScreen", "tint": [1.16, 0.90, 0.44], "roughness_scale": 0.62, "metallic": 0.12, "tone_variation": 0.75, "vary": 0.02},
    "MI_KeepWashi": {"textures": {"D": "T_KeepGlow_D"}, "tint": [0.88, 0.86, 0.80], "roughness_scale": 0.9, "normal_strength": 0.0, "tone_variation": 0.7, "vary": 0.04},
    "MI_KeepLamp": {"textures": {"D": "T_KeepGlow_D", "ORM": "T_KeepGlow_ORM"}, "tint": [0.50, 0.40, 0.28], "roughness_scale": 3.0, "normal_strength": 0.0, "tone_variation": 0.2, "metallic": 0.0, "two_sided": True, "emission": [1.0, 0.28, 0.035, 27.0], "vary": 0.03},
    "MI_KeepShoji": {"from": "MI_KeepLamp", "tint": [0.95, 0.91, 0.82], "emission": [1.0, 0.36, 0.08, 2.5]},
    "MI_KeepShojiDark": {"from": "MI_KeepLamp", "tint": [0.95, 0.91, 0.82], "translucent": 0.35, "emission": [0.0, 0.0, 0.0, 0.0]},
    "MI_KeepFlame": {"from": "MI_KeepLamp", "emission": [1.0, 0.46, 0.13, 220.0]},
    "MI_KeepCoal": {"from": "MI_Embers", "tint": [0.10, 0.03, 0.02], "emission": [1.0, 0.07, 0.004, 12.0]},
    "MI_KeepBronze": {"from": "MI_Brass", "tint": [0.20, 0.185, 0.115], "roughness_scale": 1.35, "tone_variation": 0.6},
    "MI_KeepInkstone": {"from": "MI_Stone", "tint": [0.085, 0.085, 0.092], "roughness_scale": 0.5, "normal_strength": 0.3, "tone_variation": 0.5},
    "MI_KeepSilk": {"from": "MI_Linen", "tint": [0.19, 0.21, 0.20], "tone_variation": 0.5, "translucent": 0.0, "two_sided": True},
    "MI_KeepRush": {"from": "MI_ThatchCut", "tint": [1.25, 1.02, 0.62], "tone_variation": 0.5, "two_sided": False},
    "MI_KeepSand": {"textures": {"D": "T_LimeGravel_D", "N": "T_LimeGravel_N", "ORM": "T_LimeGravel_ORM"}, "tint": [1.10, 1.30, 1.66], "roughness_scale": 1.0, "normal_strength": 1.0, "tone_variation": 0.45, "vary": 0.03},
}


# Paper, ink and rushes: the textures ------------------------------------------------------------------------------------------
def cloud(shape, reach, *key):
    """Soft tiling noise, about -1 to 1. reach: size of its patches in pixels, or (down, across)."""
    down, across = reach if isinstance(reach, tuple) else (reach, reach)
    wave = (np.fft.fftfreq(shape[0])[:, None] * down) ** 2 + (np.fft.rfftfreq(shape[1])[None] * across) ** 2
    field = np.fft.irfft2(np.fft.rfft2(rng("keep", *key).normal(size=shape)) * np.exp(-9.0 * wave), shape)
    return np.clip(field / field.std() / 2.2, -1.5, 1.5)


class Ink:
    """A sheet of wet ink: how much of it lies on every pixel. x runs to the right, y down."""

    def __init__(self, high, wide):
        self.a = np.zeros((high, wide), np.float32)

    def stroke(self, points, widths, dark=1.0, dry=0.0, key=0, sub=6, soft=0.5):
        P = catmull(np.asarray(points, float), sub) if len(points) > 2 else np.asarray(points, float)
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
        given = np.linspace(0, 1, len(widths))
        w = np.interp(s / max(s[-1], 1e-6), given, widths) / 2
        streaks = rng("keep", "streaks", key).random(64) if dry else None
        high, wide = self.a.shape
        for k in range(len(P) - 1):
            p, q, r = P[k], P[k + 1], max(w[k], w[k + 1]) + soft + 1
            x0, x1 = int(max(0, min(p[0], q[0]) - r)), int(min(wide, max(p[0], q[0]) + r + 1))
            y0, y1 = int(max(0, min(p[1], q[1]) - r)), int(min(high, max(p[1], q[1]) + r + 1))
            if x1 <= x0 or y1 <= y0:
                continue
            Y, X = np.mgrid[y0:y1, x0:x1] + 0.5
            d = q - p
            l2 = max(float(d @ d), 1e-9)
            t = np.clip(((X - p[0]) * d[0] + (Y - p[1]) * d[1]) / l2, 0, 1)
            ex, ey = X - p[0] - t * d[0], Y - p[1] - t * d[1]
            half = w[k] + (w[k + 1] - w[k]) * t
            cover = np.clip((half - np.hypot(ex, ey)) / (2 * soft) + 0.5, 0, 1) * dark
            if dry:
                lane = (ex * -d[1] + ey * d[0]) / math.sqrt(l2) / np.maximum(half, 0.5)
                cover = cover * (1 - dry * smoothstep(0.35, 0.75, streaks[(np.clip(lane * 0.5 + 0.5, 0, 0.999) * 22).astype(int)] * (0.6 + 0.8 * s[k] / s[-1])))
            part = self.a[y0:y1, x0:x1]
            np.maximum(part, cover, out=part)


# Strokes of a brush in a square of side 1, y down. They are put together at random, so that marks come out which look written and spell nothing.
STROKES = {
    "bar": ([(-0.42, 0.05), (0.0, -0.02), (0.42, -0.07)], (0.11, 0.07, 0.12)), "drop": ([(0.0, -0.45), (0.01, 0.0), (-0.01, 0.46)], (0.12, 0.09, 0.05)),
    "left": ([(0.12, -0.35), (0.0, 0.05), (-0.38, 0.40)], (0.12, 0.09, 0.02)), "right": ([(-0.2, -0.2), (0.05, 0.12), (0.42, 0.36)], (0.04, 0.09, 0.14)),
    "dot": ([(-0.05, -0.06), (0.06, 0.07)], (0.10, 0.15)), "bend": ([(-0.36, -0.22), (0.22, -0.28), (0.30, -0.18), (0.16, 0.34), (0.04, 0.30)], (0.10, 0.08, 0.12, 0.09, 0.02)),
    "curl": ([(-0.05, -0.40), (-0.25, 0.15), (-0.05, 0.33), (0.28, 0.02), (0.02, -0.12), (-0.22, 0.10)], (0.10, 0.07, 0.08, 0.10, 0.06, 0.02)),
    "wave": ([(-0.10, -0.42), (0.14, -0.20), (-0.16, 0.02), (0.18, 0.22), (-0.06, 0.45)], (0.10, 0.08, 0.07, 0.08, 0.03)),
}


# Titles are marks in quick writing, put together from a left side, a head, a middle and a foot. Each part is one way of the brush without lifting it: (x, y, width) in a square of side 1,
# y down; wide where it presses, thin where it only passes on.
LEFTS = (
    ((0.62, 0.02, .10), (0.35, 0.30, .09), (0.02, 0.50, .03), (0.40, 0.36, .025), (0.46, 0.55, .10), (0.44, 0.98, .07)),
    ((0.30, 0.08, .06), (0.52, 0.16, .13), (0.30, 0.34, .025), (0.52, 0.46, .11), (0.18, 0.92, .12), (0.75, 0.62, .02)),
    ((0.10, 0.30, .06), (0.80, 0.20, .10), (0.46, 0.04, .03), (0.50, 0.50, .10), (0.44, 0.94, .08), (0.14, 0.82, .02), (0.86, 0.52, .06)),
    ((0.60, 0.02, .08), (0.22, 0.24, .07), (0.62, 0.30, .04), (0.14, 0.56, .08), (0.72, 0.58, .05), (0.40, 0.66, .03), (0.42, 0.98, .10)),
    ((0.40, 0.02, .11), (0.55, 0.12, .10), (0.10, 0.30, .04), (0.70, 0.26, .09), (0.30, 0.52, .03), (0.52, 0.62, .08), (0.36, 0.94, .10), (0.84, 0.74, .02)),
    ((0.22, 0.10, .08), (0.70, 0.08, .06), (0.36, 0.38, .09), (0.72, 0.52, .08), (0.24, 0.62, .05), (0.20, 0.06, .03), (0.18, 0.99, .09)),
)
HEADS = (
    ((0.46, 0.00, .06), (0.56, 0.16, .13), (0.06, 0.44, .03), (0.50, 0.38, .06), (0.96, 0.36, .11), (0.60, 0.70, .03)),
    ((0.24, 0.02, .06), (0.36, 0.20, .11), (0.74, 0.04, .03), (0.62, 0.24, .09), (0.08, 0.56, .04), (0.94, 0.46, .10)),
    ((0.10, 0.18, .10), (0.06, 0.48, .06), (0.14, 0.24, .03), (0.90, 0.16, .09), (0.80, 0.46, .03), (0.40, 0.62, .05), (0.70, 0.86, .08)),
    ((0.08, 0.36, .06), (0.92, 0.26, .09), (0.32, 0.02, .03), (0.34, 0.60, .10), (0.66, 0.04, .03), (0.60, 0.66, .09)),
    ((0.26, 0.04, .09), (0.24, 0.80, .06), (0.30, 0.10, .03), (0.76, 0.06, .10), (0.72, 0.78, .07), (0.34, 0.44, .03), (0.64, 0.42, .08)),
    ((0.40, 0.00, .11), (0.10, 0.46, .04), (0.30, 0.26, .04), (0.92, 0.18, .10), (0.44, 0.56, .03), (0.80, 0.62, .10)),
    ((0.66, 0.00, .10), (0.18, 0.26, .05), (0.24, 0.52, .10), (0.44, 0.24, .02), (0.50, 0.54, .10), (0.80, 0.20, .02), (0.72, 0.60, .09), (0.10, 0.86, .04)),
    ((0.50, 0.00, .09), (0.04, 0.60, .03), (0.50, 0.08, .03), (0.72, 0.34, .08), (0.98, 0.56, .13), (0.36, 0.62, .03), (0.66, 0.66, .08)),
)
FEET = (
    ((0.04, 0.24, .07), (0.90, 0.10, .10), (0.52, 0.20, .03), (0.48, 0.66, .10), (0.06, 0.92, .03), (0.50, 0.50, .025), (0.96, 0.92, .13)),
    ((0.36, 0.02, .09), (0.30, 0.52, .08), (0.02, 0.96, .025), (0.62, 0.10, .025), (0.62, 0.72, .10), (0.80, 0.92, .09), (0.98, 0.60, .02)),
    ((0.08, 0.30, .09), (0.14, 0.72, .10), (0.40, 0.24, .02), (0.40, 0.66, .09), (0.66, 0.24, .02), (0.64, 0.62, .09), (0.90, 0.30, .03), (0.96, 0.74, .12)),
    ((0.24, 0.06, .09), (0.26, 0.80, .07), (0.36, 0.10, .03), (0.80, 0.04, .10), (0.70, 0.74, .08), (0.24, 0.82, .06), (0.90, 0.96, .03)),
    ((0.06, 0.44, .10), (0.10, 0.76, .07), (0.32, 0.14, .02), (0.36, 0.78, .11), (0.80, 0.86, .08), (0.80, 0.44, .02), (0.96, 0.60, .12)),
    ((0.44, 0.00, .08), (0.08, 0.50, .03), (0.74, 0.18, .06), (0.50, 0.62, .08), (0.02, 0.98, .02), (0.40, 0.52, .03), (0.98, 0.94, .14)),
    ((0.16, 0.04, .07), (0.80, 0.00, .10), (0.48, 0.28, .03), (0.56, 0.88, .10), (0.34, 0.80, .02), (0.04, 0.42, .04), (0.98, 0.32, .10)),
    ((0.50, 0.00, .10), (0.44, 0.34, .06), (0.08, 0.36, .04), (0.92, 0.28, .09), (0.30, 0.62, .03), (0.46, 0.92, .08), (0.02, 0.96, .05), (0.98, 0.90, .12)),
)


MIDDLES = (
    ((0.16, 0.10, .06), (0.86, 0.04, .09), (0.24, 0.46, .03), (0.92, 0.40, .09), (0.20, 0.90, .03), (0.98, 0.84, .10)),
    ((0.12, 0.06, .08), (0.16, 0.92, .07), (0.20, 0.08, .02), (0.86, 0.02, .09), (0.80, 0.94, .07), (0.22, 0.48, .02), (0.78, 0.46, .07), (0.52, 0.10, .02), (0.48, 0.98, .07)),
    ((0.10, 0.20, .10), (0.24, 0.70, .08), (0.44, 0.10, .02), (0.40, 0.80, .09), (0.92, 0.06, .03), (0.66, 0.44, .10), (0.96, 0.92, .09)),
    ((0.04, 0.50, .07), (0.96, 0.34, .09), (0.70, 0.02, .02), (0.30, 0.98, .08), (0.26, 0.04, .02), (0.78, 0.94, .11)),
    ((0.08, 0.14, .08), (0.10, 0.80, .06), (0.38, 0.10, .04), (0.36, 0.84, .06), (0.62, 0.12, .02), (0.62, 0.86, .08), (0.94, 0.08, .05), (0.90, 0.86, .07)),
    ((0.50, 0.00, .07), (0.06, 0.40, .04), (0.90, 0.30, .09), (0.30, 0.70, .03), (0.56, 0.52, .06), (0.52, 1.00, .08)),
)
# The seeds of the marks that may be used. 700 were drawn. Text recognition of macOS (Japanese, simplified and traditional Chinese) looked at each three times in a row; what it took for a
# character is out, and so is what a reader could take for one. A new seed has to pass both.
MARKS = (31, 36, 38, 39, 51, 54, 56, 60, 86, 99, 136, 158, 165, 168, 178, 183, 185, 186, 197, 200, 202, 204, 218, 222, 228, 236, 237, 238, 249, 250,
         257, 259, 278, 282, 283, 319, 320, 322, 325, 365, 380, 381, 393, 409, 415, 424, 427, 432, 438, 447, 526, 527, 534, 540, 543, 560, 569, 573, 575, 603,
         606, 608, 629, 651, 661, 668, 670, 673, 686)


def mark(ink, x, y, size, number, wide=1.0, dark=0.92):
    """One mark of MARKS in a square of this size round x, y. It looks written and means nothing. wide: narrower or wider than high."""
    g = rng("keep", "mark", MARKS[number])

    def way(points, x0, x1, y0, y1, n):
        P = np.array(points, float)
        w = P[:, 2] * g.uniform(0.80, 1.25, len(P))
        P = P[:, :2] + g.normal(0, 0.030, (len(P), 2))
        P = np.stack([x0 + (x1 - x0) * P[:, 0], y0 + (y1 - y0) * P[:, 1] - 0.10 * (x1 - x0) * (P[:, 0] - 0.5)], -1)          # everything climbs a little to the right
        bent = np.clip(catmull(np.c_[P, w], 6), [-9, -9, 0.014], [9, 9, 0.17])
        ink.stroke(bent[:, :2] * [size * wide, size] + [x, y], bent[:, 2] * size * 0.92, dark * g.uniform(0.86, 1.0), key=(number, n))
    left = g.random() < 0.70
    a, b = (-0.14, 0.50) if left else (-0.42, 0.44)
    k = [int(g.integers(len(kind))) for kind in (LEFTS, HEADS, MIDDLES, FEET)]
    u, v = g.uniform(-0.24, -0.14), g.uniform(0.04, 0.14)
    if left:
        way(LEFTS[k[0]], -0.50, -0.16, -0.42, 0.44, 0)
    way(HEADS[k[1]], a, b, -0.50, u + 0.04, 1)
    way(MIDDLES[k[2]], a + 0.06, b - 0.06, u, v, 2)
    way(FEET[k[3]], a - 0.02, b, v - 0.03, 0.50, 3)


def titled(ink, x, top, bottom, size, *key, dark=0.92):
    """A column of such marks, each by itself."""
    order = rng("keep", "title", *key).permutation(len(MARKS))
    y, k = top + size * 0.5, 0
    while y < bottom - size * 0.45:
        mark(ink, x, y, size, order[k], dark=dark)
        y, k = y + size * 1.08, k + 1


def written(ink, x, top, bottom, size, *key, dark=0.92):
    """A column of quick writing from top to bottom, pixels. Some marks run into the next one."""
    g = rng("keep", "hand", *key)
    y, last = top + size * 0.5, None
    names = list(STROKES)
    while y < bottom - size * 0.4:
        high = size * (0.55 if g.random() < 0.18 else g.uniform(0.82, 1.18))
        wide = size * g.uniform(0.75, 1.0)
        loose = g.random()
        kinds = [names[int(g.integers(len(names)))] for _ in range(int(g.integers(1, 3)) if loose > 0.55 else int(g.integers(3, 6)))]
        ends = []
        for n, kind in enumerate(kinds):
            points, widths = STROKES[kind]
            spread = (len(kinds) - 1) / 2
            at = np.array([g.uniform(-0.16, 0.16), 0.52 * (n - spread) / max(spread, 1) + g.uniform(-0.08, 0.08)]) if len(kinds) > 1 else np.zeros(2)
            scale = np.array([wide, high]) * (g.uniform(0.62, 0.95) if len(kinds) > 1 else 1.05)
            turn = turned(g.uniform(-0.16, 0.10))[:2, :2]
            P = (np.asarray(points) @ turn.T + at + g.normal(0, 0.03, (len(points), 2))) * scale + [x, y]
            ink.stroke(P, np.asarray(widths) * size * 1.12 * g.uniform(0.85, 1.2), dark * g.uniform(0.82, 1.0), key=(key, n))
            ends += [P[0], P[-1]]
        if last is not None and loose > 0.45:          # the brush did not leave the paper
            ink.stroke([last, (last + ends[0]) / 2 + [size * 0.10, 0], ends[0]], [size * 0.045] * 3, dark * 0.75)
        last = ends[-1]
        y += high * 1.02
    return y


def _washi(shape, key, colour, stain=1.0):
    """Old paper: cloudy, with long fibres and brown spots; browner towards nothing in particular. Values are sRGB."""
    high, wide = shape
    fibre = cloud(shape, (3, 60), key, "f1") * 0.5 + cloud(shape, (50, 3), key, "f2") * 0.35 + cloud(shape, 3, key, "f3") * 0.45
    tone = 1 + 0.016 * fibre + 0.030 * cloud(shape, 260, key, "tone")
    age = np.clip(0.35 + 0.5 * cloud(shape, 340, key, "age") + 0.18 * cloud(shape, 40, key, "age2"), 0, 1)[..., None] * stain
    spots = smoothstep(0.92, 1.25, cloud(shape, 16, key, "spots"))[..., None] * 0.35 * stain
    base = np.asarray(colour, float) * tone[..., None]
    return base * (1 - age * [0.035, 0.075, 0.16]) * (1 - spots * [0.10, 0.20, 0.32])


INK = np.array([0.105, 0.095, 0.090])
SHEETS = 2048
# Parts of T_KeepPaper_D in pixels: x, y (from the top), width, height.
PART = {"page%d" % k: (6 + (k % 6) * 340, 6 + (k // 6) * 512, 328, 500) for k in range(12)}
PART.update({"cover%d" % k: (6 + k * 256, 1030, 244, 340) for k in range(8)})
PART.update({"edge%d" % k: (6 + (k % 3) * 680, 1382 + (k // 3) * 56, 668, 48) for k in range(6)})
PART.update({"title%d" % k: (6 + (k % 6) * 340, 1494 + (k // 6) * 56, 328, 48) for k in range(36)})          # from THIN on for thin registers: their marks are drawn narrow, because the edge is stretched
THIN = 20
PART.update({"long%d" % k: (6 + k * 512, 1838, 500, 200) for k in range(4)})


def patch(name):
    """Rectangle of a part of T_KeepPaper_D in UV: (u0, v0, u1, v1), v up."""
    x, y, w, h = PART[name]
    return x / SHEETS, 1 - (y + h) / SHEETS, (x + w) / SHEETS, 1 - y / SHEETS


def paint_paper():
    """Pages, covers and cut edges of the registers. 1.5 pixels are a millimetre."""
    side = SHEETS
    out = _washi((side, side), "sheet", (0.83, 0.765, 0.64))
    ink, red = Ink(side, side), Ink(side, side)
    for k in range(10):                                                 # 10 and 11 stay empty
        x, y, w, h = PART["page%d" % k]
        g = rng("keep", "page", k)
        columns, size = (8, 21) if k % 3 else (6, 26)
        if k == 9:
            columns, size = 11, 16
        step = (w - 34) / columns
        for c in range(columns):
            cx = x + w - 20 - step * (c + 0.5)
            if k % 3 == 0 and c == 0:                                   # a heading that stands by itself
                titled(ink, cx, y + 26, y + h * g.uniform(0.5, 0.7), size * 1.25, "page", k, c)
                continue
            if g.random() < 0.06:
                continue
            red_mark = g.random() < 0.42
            if red_mark:                                                # one slanting stroke of the clerk who checked the entry; its form is a guess
                red.stroke([(cx + 6, y + 5), (cx + 2, y + 12), (cx - 5, y + 21)], [3.8, 2.8, 1.0], 0.85)
            end = written(ink, cx, y + 28, y + h * g.uniform(0.30, 0.38), size, "page", k, c, "a")
            end = written(ink, cx, max(end, y + h * 0.42), y + h * g.uniform(0.56, 0.68), size * 0.92, "page", k, c, "b")
            if g.random() < 0.8:
                written(ink, cx + (step * 0.10 if g.random() < 0.5 else 0), y + h * 0.74, y + h * g.uniform(0.86, 0.97), size * 0.95, "page", k, c, "c")
        if k in (1, 5):                                                 # struck out from top to bottom
            cx = x + w * 0.42
            red.stroke([(cx, y + 24), (cx + 4, y + h * 0.5), (cx - 3, y + h * 0.93)], [4, 3, 2], 0.75, dry=0.5)
    for k in range(12):                                                 # a fold in the middle, darker rims where hands were
        x, y, w, h = PART["page%d" % k]
        Y, X = np.mgrid[0:h, 0:w]
        rim = np.minimum(np.minimum(X, w - 1 - X), np.minimum(Y, h - 1 - Y))
        out[y:y + h, x:x + w] *= (1 - 0.16 * np.exp(-rim / 16.0) - 0.08 * smoothstep(0.55, 1.0, Y / h) * smoothstep(0.5, 0.0, X / w))[..., None] ** np.array([0.8, 1.0, 1.25])
    covers = [(0.60, 0.46, 0.29), (0.73, 0.65, 0.50), (0.22, 0.24, 0.27), (0.50, 0.36, 0.23), (0.68, 0.59, 0.43), (0.35, 0.33, 0.29), (0.78, 0.70, 0.55), (0.42, 0.29, 0.20)]
    for k, colour in enumerate(covers):
        x, y, w, h = PART["cover%d" % k]
        g = rng("keep", "cover", k)
        Y, X = np.mgrid[0:h, 0:w]
        rim = np.minimum(np.minimum(X, w - 1 - X), np.minimum(Y, h - 1 - Y))
        worn = np.clip(1 + 0.05 * cloud((h, w), 3, "cover", k) + 0.07 * cloud((h, w), 22, "cover", k, 2) + 0.12 * cloud((h, w), 110, "cover", k, 1) - 0.35 * np.exp(-rim / 7.0), 0.4, 1.25)
        out[y:y + h, x:x + w] = np.asarray(colour) * worn[..., None]
        if k in (0, 2, 3, 5, 7):                                        # a slip with the title, pasted on
            sx, sw = x + 24, 46
            slip = out[y + 14:y + 14 + 210, sx:sx + sw]
            slip[:] = np.array([0.80, 0.735, 0.60]) * (1 + 0.04 * cloud(slip.shape[:2], 9, "slip", k))[..., None]
            titled(ink, sx + sw / 2, y + 22, y + 214, 33, "slip", k)
        else:
            titled(ink, x + w * 0.5, y + 30, y + h * 0.70, 46, "slip", k)
            written(ink, x + w * 0.20, y + 40, y + h * 0.5, 22, "slip", k, 1)
        for n in range(4):                                              # the binding along the right side: paper cord through four holes
            sy = y + h * (0.10 + 0.80 * n / 3)
            ink.stroke([(x + w - 1, sy), (x + w - 15, sy)], [2.2, 2.2], 0.34)
        ink.stroke([(x + w - 15, y + h * 0.10), (x + w - 15, y + h * 0.90)], [2.0, 2.0], 0.34)
    def leaves(name, key, k):                                           # the cut edge of a closed register: hundreds of leaves
        x, y, w, h = PART[name]
        lines = np.repeat(rng("keep", key, k).normal(0, 1, (h, 1)), w, 1) + 0.6 * cloud((h, w), (2, 220), key, k) + 0.35 * cloud((h, w), (1.5, 14), key, k, 1)
        tone = 0.88 + 0.075 * lines + 0.10 * cloud((h, w), (60, 150), key, k, 2)
        tone[[0, 1, -2, -1]] *= 0.52                                    # the covers
        tone[[2, -3]] *= 0.72
        out[y:y + h, x:x + w] = np.array([(0.80, 0.72, 0.58), (0.74, 0.64, 0.48), (0.69, 0.60, 0.47)][k % 3]) * np.clip(tone, 0.2, 1.12)[..., None]
    for k in range(6):
        leaves("edge%d" % k, "edge", k)
    order = np.concatenate([rng("keep", "titles", k).permutation(len(MARKS)) for k in range(3)])
    for k in range(36):                                                 # what it is about, written on the edge that looks out of the shelf
        leaves("title%d" % k, "title", k)
        x, y, w, h = PART["title%d" % k]
        g = rng("keep", "title at", k)
        size, dark, at = g.uniform(33, 39), g.uniform(0.62, 0.92), g.uniform(12, 52)
        for n in range(int(g.integers(3, 6))):
            wide = (0.78 if k >= THIN else 1.08) * g.uniform(0.94, 1.06)
            high = size * (0.72 if n == 4 else g.uniform(0.92, 1.04))
            mark(ink, x + at + high * wide / 2, y + h / 2 + g.uniform(-2, 2), high, order[n + 5 * k if n + 5 * k < len(order) else n], wide, dark)
            at += high * wide * 1.06 + 2
    for k in range(4):                                                  # long registers, sewn at one end
        x, y, w, h = PART["long%d" % k]
        colour = np.array([(0.74, 0.65, 0.49), (0.62, 0.50, 0.34), (0.78, 0.71, 0.57), (0.55, 0.42, 0.28)][k])
        worn = np.clip(1 + 0.05 * cloud((h, w), 3, "long", k) + 0.07 * cloud((h, w), 22, "long", k, 2) + 0.12 * cloud((h, w), 110, "long", k, 1), 0.5, 1.2)
        out[y:y + h, x:x + w] = colour * worn[..., None]
        for n in range(3):
            if n == 0:
                titled(ink, x + w * 0.80, y + 14, y + h - 10, 42, "long", k)
            else:
                written(ink, x + w * (0.78 - 0.17 * n), y + 14, y + h - 14, 27, "long", k, n)
    fade = np.clip(0.86 + 0.16 * cloud((side, side), 90, "fade") + 0.10 * cloud((side, side), 3, "fade", 1), 0.4, 1.0)
    out = out * (1 - (red.a * 0.80 * fade)[..., None]) + np.array([0.60, 0.17, 0.10]) * (red.a * 0.80 * fade)[..., None]
    out = out * (1 - (ink.a * fade)[..., None]) + INK * (ink.a * fade)[..., None]
    return {"D": (out, 88)}


SCREEN_HIGH = 1178                                  # of 2048: the painting on four sliding doors, 2 mm to a pixel; below it two hanging pictures
HANGING = [(8, 1190, 400, 850), (424, 1190, 400, 850)]


def _soft(values, count):
    """A smooth curve through evenly spaced values."""
    P = catmull(np.stack([np.linspace(0, 1, len(values)), np.asarray(values, float)], -1), 24)
    return np.interp(np.linspace(0, 1, count), P[:, 0], P[:, 1])


def _pine(ink, foot, height, lean, key, dark):
    """An old pine by the shore, bent by the wind: a bare crooked trunk, a few long arms, needles in flat clouds."""
    g = rng("keep", "pine", key)
    side = 1 if lean > 0 else -1
    shape = np.array([(0, 0), (0.05, 0.17), (0.17, 0.33), (0.20, 0.50), (0.36, 0.63), (0.42, 0.78), (0.58, 0.90), (0.63, 1.0)]) * [height * abs(lean) * 1.9 * side, -height] + g.normal(0, height * 0.008, (8, 2))
    trunk = shape + foot
    ink.stroke([foot + np.array([-0.05 * height, 0.012 * height]), foot + np.array([0, -0.02 * height]), foot + np.array([0.055 * height, 0.014 * height])], np.array([0.006, 0.050, 0.006]) * height, dark * 0.6, dry=0.5, key=(key, "root"), soft=1.2)
    ink.stroke(trunk, np.array([0.070, 0.054, 0.048, 0.042, 0.034, 0.026, 0.017, 0.007]) * height, dark * 0.66, dry=0.75, key=(key, "t"), soft=1.2)
    way = catmull(trunk, 6)
    arms = [(0.50, -side, 0.30), (0.60, side, 0.40), (0.72, -side, 0.34), (0.80, side, 0.24), (0.88, -side, 0.20), (0.97, side, 0.17), (1.0, -side, 0.10)]
    for k, (f, s, l) in enumerate(arms):
        start = way[min(int(f * (len(way) - 1)), len(way) - 1)]
        l *= height * g.uniform(0.85, 1.15)
        P = np.array([start, start + [s * l * 0.30, -l * g.uniform(0.02, 0.16)], start + [s * l * 0.62, l * g.uniform(-0.06, 0.06)], start + [s * l, l * g.uniform(-0.02, 0.16)]])
        ink.stroke(P, np.array([0.022, 0.016, 0.010, 0.004]) * height * (0.6 + l / height), dark * 0.70, dry=0.5, key=(key, k), soft=1.0)
        arm = catmull(P, 8)
        for n in range(int(5 + 26 * l / height)):                       # clouds of needles above the arm, thicker towards its end
            q = 1 - 0.72 * g.random() ** 1.5
            c = arm[int(q * (len(arm) - 1))] + [g.normal(0, 0.022 * height), -abs(g.normal(0, 0.020 * height)) + 0.004 * height]
            r, shade = height * g.uniform(0.026, 0.046), dark * g.uniform(0.40, 1.0)
            for a in np.linspace(math.pi * 0.98, math.pi * 2.02, 13) + g.normal(0, 0.07, 13):
                ink.stroke([c, c + r * g.uniform(0.75, 1.1) * np.array([math.cos(a), 0.66 * math.sin(a)])], [1.8, 0.8], shade, soft=0.7)


def _reeds(ink, x, y, count, height, wind, key, dark):
    g = rng("keep", "reeds", key)
    for k in range(count):
        foot = np.array([x + g.normal(0, 1) * height * 0.42, y + g.uniform(-10, 14)])
        tall = height * g.uniform(0.55, 1.1)
        bend = wind * tall * g.uniform(0.15, 0.42)
        tip = foot + [bend, -tall]
        shade = dark * g.uniform(0.45, 1.0)
        ink.stroke([foot, foot + [bend * 0.22, -tall * 0.55], tip], [2.6, 2.2, 1.2], shade, soft=0.7)
        for q in g.uniform(0.25, 0.85, 3):
            at = foot + [bend * q ** 1.7, -tall * q]
            l = tall * g.uniform(0.20, 0.42)
            s = 1 if g.random() < 0.5 + 0.42 * np.sign(wind) else -1
            ink.stroke([at, at + [s * l * 0.45, -l * 0.24], at + [s * l, l * g.uniform(-0.05, 0.30)]], [1.2, 5.2, 0.6], shade * 0.9, soft=0.7)
        if g.random() < 0.42:                                           # the plume
            for j in range(9):
                at = tip + [wind * j * 1.6, 7 * j * 0.6]
                ink.stroke([at, at + [wind * 15 + g.normal(0, 3), 8 + g.normal(0, 3)]], [2.2, 0.7], shade * 0.55, soft=0.9)


def _geese(ink, x, y, count, size, key, dark):
    g = rng("keep", "geese", key)
    for k in range(count):
        c = np.array([x + k * size * 2.3 + g.normal(0, size * 0.3), y - (k % 3) * size * 0.9 + k * size * 0.25 + g.normal(0, size * 0.2)])
        s = size * g.uniform(0.8, 1.1)
        ink.stroke([c + [-0.62 * s, 0.10 * s], c + [-0.1 * s, 0.03 * s], c + [0.30 * s, -0.04 * s], c + [0.70 * s, -0.10 * s], c + [0.88 * s, -0.08 * s]], [0.10 * s, 0.27 * s, 0.20 * s, 0.085 * s, 0.03 * s], dark, soft=0.8)
        up = -1 if k % 2 else -0.35
        ink.stroke([c + [0.1 * s, 0], c + [-0.25 * s, up * 0.55 * s], c + [-0.75 * s, up * 0.95 * s]], [0.22 * s, 0.17 * s, 0.03 * s], dark * 0.9, soft=0.8)
        ink.stroke([c + [0.1 * s, 0], c + [0.32 * s, -0.55 * s], c + [0.12 * s, -1.05 * s]], [0.18 * s, 0.13 * s, 0.03 * s], dark * 0.75, soft=0.8)


def paint_screen():
    """Hills in the mist, pines, a moon that was left blank, reeds and geese, in ink that has faded for a lifetime. Four sliding doors wide."""
    side, wide, high = 2048, 2048, SCREEN_HIGH
    out = np.concatenate([_washi((high, wide), "screen", (0.765, 0.685, 0.525), 0.8), _washi((side - high, wide), "hanging", (0.80, 0.735, 0.60), 0.9)])
    Y, X = np.mgrid[0:high, 0:wide].astype(float)
    wash = np.zeros((high, wide))
    moon = np.hypot(X - 1395, Y - 268) / 92
    mist = lambda k, reach=(46, 520): cloud((high, wide), reach, "mist", k)
    sky = 0.15 * smoothstep(1.0, 0.0, np.abs(X - 1395) / 620) * smoothstep(560, 120, Y) * (1 + 0.5 * mist(0))
    wash += sky * smoothstep(0.96, 1.02, moon)
    x = np.arange(wide)
    for k, (level, rough, dark, fall) in enumerate(((470, 95, 0.20, 190), (590, 120, 0.30, 170), (735, 60, 0.36, 120))):          # one range of hills behind the other
        g = rng("keep", "hills", k)
        ridge = level - rough * (_soft(g.uniform(-0.2, 1.4, 11) * (1 + 0.8 * np.sin(np.linspace(0.4 + k, 5.0 + k, 11))), wide) + 0.055 * _soft(g.normal(0, 1, 46), wide)) + 1.6 * _soft(g.normal(0, 1, 170), wide)
        below = Y - ridge[None]
        wash = np.maximum(wash * smoothstep(12, -4, below) + wash * 0.25 * smoothstep(-4, 12, below), dark * smoothstep(-1.5, 2.5, below) * np.exp(-np.maximum(below, 0) / fall) * np.clip(1 + 0.75 * mist(k + 1) + 0.10 * cloud((high, wide), (70, 26), "drag", k), 0.1, 1.6))
    for k, (y, x0, x1, dark) in enumerate(((905, 0, 760, 0.30), (965, 1180, 2048, 0.26), (1010, 260, 1120, 0.22), (1090, 1300, 2048, 0.34), (1120, 0, 700, 0.36))):          # spits of land
        line = y + 8 * _soft(rng("keep", "shore", k).normal(0, 1, 22), wide)
        below = Y - line[None]
        ends = smoothstep(x0 - 1, x0 + 260, X) * smoothstep(x1 + 1, x1 - 260, X) if 0 < x0 else smoothstep(x1, x1 - 300, X)
        ends = smoothstep(x0, x0 + 300, X) if x1 == 2048 else ends
        wash = np.maximum(wash, dark * ends * smoothstep(-2, 3, below) * np.exp(-np.maximum(below, 0) / 42.0) * np.clip(1 + 0.6 * mist(k + 8, (10, 300)), 0.1, 1.6))
    ink = Ink(high, wide)
    _pine(ink, (265, 925), 520, 0.22, "a", 0.86)
    _pine(ink, (520, 915), 380, 0.34, "b", 0.62)
    _pine(ink, (90, 910), 300, -0.10, "c", 0.42)
    _pine(ink, (1010, 1012), 170, -0.25, "d", 0.34)
    _reeds(ink, 1530, 1150, 62, 300, 1.0, "a", 0.88)
    _reeds(ink, 1850, 1168, 46, 380, 1.0, "b", 0.74)
    _reeds(ink, 1210, 1160, 26, 190, 1.0, "c", 0.50)
    _reeds(ink, 380, 1172, 22, 170, 1.0, "d", 0.52)
    _geese(ink, 1010, 330, 7, 30, "a", 0.62)
    _geese(ink, 1660, 700, 3, 24, "b", 0.42)
    low = Ink(side - high, wide)
    for n, (px, py, pw, ph) in enumerate(HANGING):
        py -= high
        if n == 0:                                                      # bamboo in the wind
            g = rng("keep", "bamboo")
            for c, (x0, lean, w, dark) in enumerate(((0.30, 0.10, 17, 0.72), (0.52, 0.05, 11, 0.42), (0.18, 0.16, 8, 0.28))):
                y = ph - 60.0
                while y > 90:
                    step = g.uniform(84, 104)
                    at = lambda v: np.array([px + pw * x0 + lean * (ph - v), py + v])
                    low.stroke([at(y), at(y - step + 7)], [w, w * 0.94], dark, dry=0.55, key=(c, y), soft=0.9)
                    low.stroke([at(y - step + 3) - [w * 0.62, 0], at(y - step + 3) + [w * 0.62, 0]], [2.0, 2.6], dark * 1.15, soft=0.8)
                    y -= step
            for twig in range(9):
                start = np.array([px + pw * g.uniform(0.30, 0.50), py + ph * (0.08 + 0.06 * twig)])
                end = start + np.array([g.uniform(50, 130), g.uniform(10, 60)])
                low.stroke([start, (start + end) / 2 - [0, 10], end], [2.6, 2.0, 1.4], 0.5, soft=0.8)
                for k in range(6):
                    c = start + (end - start) * g.uniform(0.3, 1.05)
                    a, l = g.uniform(0.35, 1.45), g.uniform(46, 96)
                    low.stroke([c, c + l * 0.5 * np.array([math.cos(a), math.sin(a)]), c + l * np.array([math.cos(a + 0.12), math.sin(a + 0.12)])], [2.0, 12.0, 0.8], g.uniform(0.30, 0.85), dry=0.3, key=(twig, k), soft=0.8)
        else:                                                           # one goose over reeds
            _reeds(low, px + pw * 0.40, py + ph - 60, 30, 270, 0.8, "h", 0.75)
            _geese(low, px + pw * 0.52, py + ph * 0.30, 1, 74, "h", 0.72)
    # What time took: rubbed patches, streaks of damp along the foot, the joints between the sheets of paper.
    rub = np.clip(0.80 + 0.30 * cloud((high, wide), 70, "rub") - 0.35 * smoothstep(0.5, 1.2, cloud((high, wide), (5, 9), "rub", 1)), 0.15, 1.0)
    total = np.concatenate([1 - (1 - np.clip(wash, 0, 0.9)) * (1 - ink.a * 0.88 * rub), low.a * 0.8 * np.clip(0.9 + 0.2 * cloud(low.a.shape, 40, "rub", 2), 0, 1)])
    damp = smoothstep(high - 190, high, Y + 60 * cloud((high, wide), (400, 46), "damp")) * 0.22
    out[:high] *= (1 - damp[..., None] * [0.7, 1.0, 1.4])
    for y in range(0, high, 196):
        out[max(y - 1, 0):y + 1] *= 0.93
    for px in range(0, wide, 256):
        out[:high, max(px - 1, 0):px + 1] *= 0.94
    out = out * (1 - total[..., None]) + INK * total[..., None]
    return {"D": (out, 88)}


def paint_glow():
    """Paper with a light behind it. D is the paper; the green of ORM is how much light comes through (the engine squares it): left the side of a floor lamp, right the leaf of a sliding window."""
    high = wide = 1024
    out = _washi((high, wide), "glow", (0.90, 0.86, 0.755), 0.55)
    g = rng("keep", "fibres")
    fibres = Ink(high, wide)
    for _ in range(420):
        c, a = g.uniform(0, 1024, 2), g.uniform(0, FULL)
        l = g.uniform(14, 60)
        d = np.array([math.cos(a), math.sin(a)]) * l
        fibres.stroke([c - d / 2, c + g.normal(0, 4, 2), c + d / 2], [0.9, 1.3, 0.7], g.uniform(0.15, 0.6), soft=0.8)
    out *= 1 - 0.10 * fibres.a[..., None] * [0.7, 1.0, 1.3]
    Y, X = np.mgrid[0:high, 0:wide] / 1024.0
    # The lamp: a small flame a little below the middle; its dish keeps the light from the foot of the paper.
    u, v = X / 0.5 * 2 - 1, 1 - Y                          # v up
    flame = np.exp(-((u / 0.62) ** 2 + ((v - 0.50) / 0.27) ** 2) * 0.9)
    lamp = 0.80 + 0.20 * flame
    lamp *= 1 - 0.30 * smoothstep(0.40, 0.18, v + 0.05 * u ** 2)
    lamp *= 1 - 0.16 * smoothstep(0.80, 1.0, v)
    # The window: lit unevenly by a lamp that stands in the room behind it.
    w = (X - 0.5) / 0.5
    leaf = 0.62 + 0.38 * np.exp(-(((w - 0.52) / 0.62) ** 2 + ((v - 0.38) / 0.42) ** 2)) - 0.18 * smoothstep(0.6, 1.0, v)
    for k in range(3):                                      # torn squares with new paper over them
        cx, cy = g.uniform(0.08, 0.92), g.uniform(0.06, 0.94)
        leaf = np.where((np.abs(w - cx) < 0.045) & (np.abs(v - cy) < 0.032), leaf * 0.86, leaf)
    shine = np.where(X < 0.5, lamp, leaf) * (1 + 0.020 * cloud((high, wide), 5, "shine") + 0.03 * cloud((high, wide), 70, "shine", 1)) * (1 - 0.16 * fibres.a)
    return {"D": (out, 88), "ORM": (np.stack([np.ones_like(shine), np.clip(shine, 0.05, 1.0), np.zeros_like(shine)], -1), 90)}


def paint_tatami():
    """Woven rush, 0.64 m square: 80 rows of stitches, each rush goes over one warp and under the next. Rushes run along x. Yellowed by the sun and by feet."""
    n, rows, columns = 1024, 320, 80
    Y, X = np.mgrid[0:n, 0:n] + 0.5
    c = X * columns / n
    column = np.floor(c).astype(int)
    f = c - column
    r = Y * rows / n + 0.5 * (column % 2) + 0.10 * cloud((n, n), (60, 5), "weave")
    line = np.floor(r).astype(int)
    q = r - line
    rush = (line * 2 + column % 2) % (2 * rows)
    g = rng("keep", "rushes")
    thick = g.uniform(0.75, 1.0, 2 * rows)[rush]
    hump = np.sqrt(np.clip(1 - ((q - 0.5) / 0.56) ** 2, 0, 1)) * np.sqrt(np.clip(1 - ((f - 0.5) / 0.62) ** 2, 0, 1)) * thick
    tint = g.normal(0, 1, 2 * rows)[rush] + 0.5 * cloud((n, n), (2, 90), "along") + 0.5 * cloud((n, n), 160, "patch")
    dark = (g.random(2 * rows) < 0.05)[rush]
    colour = np.array([0.730, 0.640, 0.430]) * (1 + 0.052 * tint)[..., None]
    colour = colour * np.where(dark[..., None], [0.86, 0.84, 0.80], 1.0) * (0.60 + 0.40 * smoothstep(0.05, 0.75, hump))[..., None]
    soft = hump
    dx, dy = np.roll(soft, -1, 1) - np.roll(soft, 1, 1), np.roll(soft, -1, 0) - np.roll(soft, 1, 0)
    normal = unit(np.stack([-dx * 0.42, -dy * 0.42, np.ones_like(dx)], -1)) / 2 + 0.5
    orm = np.stack([0.55 + 0.45 * smoothstep(0.0, 0.7, hump), 0.60 + 0.06 * tint + 0.16 * (1 - hump), np.zeros_like(hump)], -1)
    return {"D": (colour, 86), "N": (normal, 84), "ORM": (orm, 84)}


PAINT = {"KeepPaper": paint_paper, "KeepScreen": paint_screen, "KeepGlow": paint_glow, "KeepTatami": paint_tatami}


def textures(check=False, again=False):
    import bpy
    slots = {"KeepPaper": ("D",), "KeepScreen": ("D",), "KeepGlow": ("D", "ORM"), "KeepTatami": ("D", "N", "ORM")}
    for name, paint in PAINT.items():
        files = {slot: TEXTURES / ("T_%s_%s.jpg" % (name, slot)) for slot in slots[name]}
        if all(f.exists() for f in files.values()) and not again:
            continue
        if check:
            raise SystemExit("textures of %s are missing" % name)
        start = time.time()
        for slot, (values, quality) in paint().items():
            high, wide = values.shape[:2]
            out = np.ones((high, wide, 4), np.float32)
            out[..., :3] = np.clip(values, 0, 1)[::-1]
            image = bpy.data.images.new("out", wide, high)
            image.colorspace_settings.name = "Non-Color"           # the values are written as they are
            image.pixels.foreach_set(out.ravel())
            image.filepath_raw, image.file_format = str(files[slot]), "JPEG"
            image.save(quality=quality)
            bpy.data.images.remove(image)
        print("painted %s %.1fs" % (name, time.time() - start), flush=True)


# Tools -------------------------------------------------------------------------------------------------------------------------
Z = np.array([0.0, 0.0, 1.0])


def coarse_normals(write):
    """As in room_kit_lime.py, for the meshes of this kit: normals rounded to 1/64, which halves the files."""
    import bpy

    def packed(path, objects):
        for obj in objects:
            if obj.type == "MESH" and obj.modifiers and obj.name.startswith("SM_RoomKeep"):
                mesh = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
                normals = np.empty(len(mesh.loops) * 3, np.float32)
                mesh.corner_normals.foreach_get("vector", normals)
                obj.modifiers.clear()
                obj.data.attributes.new("custom_normal", "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", np.round(normals * 64) / 64)
        write(path, objects)
    return packed


hata_mesh.hata_fbx.write = coarse_normals(hata_mesh.hata_fbx.write)


def crisp(a, angle):
    lime.crisp(a, angle)


QUIET = (5, 10)                                      # planks of T_WoodDark without a knot


def sound(a, mat, key, long=False):
    """A key whose faces all miss the plank of T_WoodDark that has a dark square in it. The texture comes back every two metres: a long piece gets planks without a knot, or one sees the same knot again and again."""
    if hata_mesh.layout(mat) != "WoodDark":
        return key
    planks = lambda key: [int(rng("uv", (a.name, key, f)).integers(12)) for f in range(4)]
    if long:
        return next(k for k in ((key, "quiet", n) for n in range(99999)) if all(p in QUIET for p in planks(k)))
    while 3 in planks(key):
        key = (key, "again")
    return key


def timber(a, p0, p1, w, h, mat, key, **kw):
    long = float(np.linalg.norm(np.asarray(p1, float) - np.asarray(p0, float))) > 2.2
    lime.timber(a, p0, p1, w, h, mat, sound(a, mat, key, long=long), **kw)


def shade(a, start, factor):
    """Multiplies the tone (0..1) of the pieces since `start` with factor(V): soot, damp, grease."""
    lime.shade(a, start, factor)


def soot(a, start, low, high, least=0.35):
    """Darker towards `high`: what decades of oil lamps leave on a wall."""
    shade(a, start, lambda V: 1 - (1 - least) * smoothstep(low, high, V[:, 2] + 0.22 * fbm(V, 1.1, 3, 41)))


def grease(a, start, height=1.15, reach=0.55, least=0.55, only=None):
    """Darker where hands touch: a band at the height of a hand."""
    shade(a, start, lambda V: 1 - (1 - least) * np.exp(-((V[:, 2] - height) / reach) ** 2) * np.clip(0.75 + 0.6 * noise(V, 3.1, 43), 0, 1) * (1 if only is None else only(V)))


def grid(a, corner, right, up, nx, ny, rect, mat, tone=0.5, bend=None, flip=False, **mask):
    """A flat or bent sheet: corner + right * u + up * v, with the part `rect` (u0, v0, u1, v1) of a texture. Seen from the side to which right x up points; flip: from the other one, not mirrored."""
    u, v = np.meshgrid(np.linspace(0, 1, nx + 1), np.linspace(0, 1, ny + 1), indexing="ij")
    P = np.asarray(corner, float) + u[..., None] * np.asarray(right, float) + v[..., None] * np.asarray(up, float)
    if bend is not None:
        P = P + bend(u, v)
    w = 1 - u if flip else u
    uv = np.stack([rect[0] + (rect[2] - rect[0]) * w, rect[1] + (rect[3] - rect[1]) * v], -1)
    ribbon(a, P, mat, tone=tone(u, v) if callable(tone) else tone, flip=flip, uv=uv)
    return P


def adzed(a, p0, p1, w, h, mat, key, cell=0.062, step=0.095, depth=0.0026, chamfer=0.013, bow=0.0, taper=1.0, tone=None, up=Z, caps=(True, True)):
    """A beam hewn with the adze: each stroke leaves a flat facet that takes the light by itself. w across, h along `up`. For crisp(a, small angle)."""
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    length = float(np.linalg.norm(p1 - p0))
    key = sound(a, mat, key, long=length > 2.2)
    axis = (p1 - p0) / length
    A, B = frame(axis, np.asarray(up, float))
    g = rng(a.name, key, "adze")
    pts, side, along = [], [], []
    for f, (sx, sy, size, dx, dy) in enumerate(((1, -1, h, 0, 1), (1, 1, w, -1, 0), (-1, 1, h, 0, -1), (-1, -1, w, 1, 0))):
        n = max(1, int(round((size - 2 * chamfer) / cell)))
        run = np.linspace(-(size / 2 - chamfer), size / 2 - chamfer, n + 1)
        for k, t in enumerate(run):
            pts.append((sx * w / 2, t) if f == 0 else (-t, sy * h / 2) if f == 1 else (sx * w / 2, -t) if f == 2 else (t, sy * h / 2))
            side.append(f)
            along.append(t)
    pts, side, along = np.array(pts), np.array(side), np.array(along)
    m = len(pts)
    n = max(2, int(round(length / step)))
    s = np.linspace(0, length, n + 1)[:, None] + np.pad(g.uniform(-0.22, 0.22, (n - 1, m)) * step, ((1, 1), (0, 0)))
    size = 1 + (taper - 1) * s / length
    out = unit(pts)
    lift = np.pad(g.uniform(-depth, depth, (n - 1, m)), ((1, 1), (0, 0)))
    x, y = pts[:, 0] * size + out[:, 0] * lift, pts[:, 1] * size + out[:, 1] * lift
    d = g.uniform(-1, 1, 2)
    d = d if bow < 0 else np.array([0.25 * d[0], abs(d[1]) * 0.3 + 0.7])         # a beam that sags would fail: it is laid with its back up
    bend = abs(bow) * length * np.sin(math.pi * s / length)
    R = p0 + s[..., None] * axis + (x + bend * d[0])[..., None] * A + (y + bend * d[1])[..., None] * B
    uvq = np.empty((n, m, 4, 2))
    for j in range(m):
        k = (j + 1) % m
        f = side[j] if side[j] == side[k] else side[k]
        c0, c1 = (along[j], along[k]) if side[j] == side[k] else (along[k] - 1.4 * chamfer, along[k])
        wide = h if f % 2 == 0 else w
        _, half, tile, _, _ = lime.strip_of(mat, (a.name, key, int(f)))
        fit = min(1.0, 0.99 * half * tile / (wide / 2 + chamfer))
        q = grain_uv(mat, np.stack([s[:, j], s[:, k]], -1), np.array([[c0, c1]]) * fit, (a.name, key, int(f)))
        uvq[:, j] = np.stack([q[:-1, 0], q[:-1, 1], q[1:, 1], q[1:, 0]], 1)
    base = g.uniform(0.35, 0.65) if tone is None else tone
    a.loft(R, uvq, mat, caps=caps, tone=np.clip(base + g.uniform(-0.10, 0.10, (n + 1, m)), 0.02, 1).reshape(-1))


def broken_end(a, at, way, across, wide, thick, key, cells=(6, 3), slant=0.05, jag=0.022, slivers=3, reach=(0.05, 0.12), mat="KeepBox"):
    """The end of a broken board or post: the wood split along the grain, so the break leans and its fibres stand up like uneven stairs; a few long slivers did not let go. across: the direction of `wide`."""
    g = rng(a.name, key, "break")
    way = unit(way)
    A = unit(np.asarray(across, float) - way * (np.asarray(across, float) @ way))
    B = np.cross(way, A)
    u, v = (np.r_[0, np.cumsum(g.uniform(0.5, 1.6, n))] for n in cells)
    u, v = (u / u[-1] - 0.5) * wide * 0.985, (v / v[-1] - 0.5) * thick * 0.985
    lean = g.uniform(0.6, 1.0) * slant * g.choice([-1, 1]), g.uniform(-0.5, 0.5) * slant
    longest = {tuple(c) for c in np.stack([g.integers(0, cells[0], slivers), g.integers(0, cells[1], slivers)], -1)}
    for i in range(cells[0]):
        for j in range(cells[1]):
            box = np.array([(u[i], v[j]), (u[i + 1], v[j]), (u[i + 1], v[j + 1]), (u[i], v[j + 1])])
            high = 0.5 * abs(slant) + lean[0] * box[:, 0] / wide + lean[1] * box[:, 1] / thick + g.uniform(0, jag) + g.uniform(-0.4, 0.4, 4) * jag
            rings = [(box, np.full(4, -0.012)), (box, np.maximum(high, 0.002))]
            if (i, j) in longest:                        # it runs out to a point at one of its corners
                tip, l = box[int(g.integers(4))] * 0.9, g.uniform(*reach)
                rings += [(tip + (box - tip) * 0.62, high + 0.45 * l), (tip + (box - tip) * 0.10, high + l * g.uniform(0.97, 1.03, 4))]
            R = np.stack([np.asarray(at, float) + p[:, :1] * A + p[:, 1:] * B + z[:, None] * way for p, z in rings])
            side = np.r_[0, np.cumsum(np.linalg.norm(np.roll(box, -1, 0) - box, axis=1))]
            grain = grain_uv(mat, np.stack([np.r_[z, z[:1]] for _, z in rings]), side[None] * 0.5, (a.name, key, i, j))
            a.loft(R, quad_uv(grain), mat, caps=(False, True), tone=g.uniform(0.42, 0.88))


# Registers and sheets --------------------------------------------------------------------------------------------------------
COVERS, EDGES = 8, range(6)


def title(a, thick):
    """The number of a title for the next register of this height. They are dealt like cards: none comes back before two thirds of the others were seen, so no pile on a shelf shows one twice."""
    thin = thick < 0.030
    cards = range(THIN, 36) if thin else range(THIN)
    seen = a.__dict__.setdefault("titles", ([], []))[thin]
    late = seen[-(2 * len(cards) // 3):]
    seen.append(int(rng(a.name, "title", thin, len(seen)).choice([k for k in cards if k not in late])))
    return seen[-1]


def register(a, M, o, w, l, h, key, curl=None, long=False, cover=None, tone=None):
    """A sewn register that lies on its back: x across, y towards the head of the page, z up. Its foot (-y) bears what it is about. 34 triangles."""
    g = rng(a.name, key, "register")
    M, o = np.asarray(M, float), np.asarray(o, float)
    curl = g.uniform(0.0, 0.010) if curl is None else curl
    tone = g.uniform(0.36, 0.60) if tone is None else tone
    x, y = np.linspace(-w / 2, w / 2, 3), np.linspace(-l / 2, l / 2, 4)
    X, Y = np.meshgrid(x, y, indexing="ij")
    free = 0.5 - X / w                                   # it is sewn at +x; the other side swells and curls
    top = h * (0.93 + 0.07 * free) + curl * free ** 2 * (0.45 + 2.2 * (Y / l) ** 2 * (1 + g.uniform(-0.5, 0.5) * np.sign(Y)))
    P = np.stack([X, Y, top], -1)
    put = lambda Q: Q @ M.T + o
    u0, v0, u1, v1 = patch("long%d" % int(g.integers(4))) if long else patch("cover%d" % (int(g.integers(COVERS)) if cover is None else cover))
    if long:                                             # its writing runs along the short side
        uv = np.stack([u0 + (u1 - u0) * (0.5 - Y / l), v0 + (v1 - v0) * (X / w + 0.5)], -1)
    else:
        uv = np.stack([u0 + (u1 - u0) * (X / w + 0.5), v0 + (v1 - v0) * (Y / l + 0.5)], -1)
    ribbon(a, put(P), "KeepPaper", tone=tone, uv=uv)
    for n, (line, size) in enumerate(((P[:, 0], w), (P[-1], l), (P[::-1, -1], w), (P[0, ::-1], l))):
        named = n == 0 and not long and h > 0.019 and g.random() < 0.58          # nobody writes on a thin one
        u0, v0, u1, v1 = patch("title%d" % title(a, h) if named else "edge%d" % int(g.choice(EDGES)))
        run = np.linspace(0, 1, len(line)) * min(size / (0.2187 if named else 0.445), 1.0)
        U = u0 + (u1 - u0) * (g.uniform(0, 1) * (1 - run[-1]) + run)
        foot = line * [1, 1, 0]
        Q = np.stack([foot, line], 1)
        ribbon(a, put(Q), "KeepPaper", tone=np.clip(tone + 0.02, 0, 1), uv=np.stack([np.stack([U, np.full_like(U, v0)], -1), np.stack([U, np.full_like(U, v1)], -1)], 1))
    u0, v0, u1, v1 = patch("cover6")
    a.add(put(np.array([(-w / 2, -l / 2, 0), (-w / 2, l / 2, 0), (w / 2, l / 2, 0), (w / 2, -l / 2, 0)])), [(0, 1, 2, 3)], np.array([(u1, v0), (u1, v0 + 0.02), (u1 - 0.02, v0 + 0.02), (u1 - 0.02, v0)]), "KeepPaper", tone=0.3)


class Ground:
    """Heights of what lies on the floor so far, so that the next thing comes to lie on it and not in it."""

    def __init__(self, reach, step=0.03):
        self.reach, self.step = reach, step
        n = int(2 * reach / step) + 1
        s = np.linspace(-reach, reach, n)
        self.X, self.Y = np.meshgrid(s, s, indexing="ij")
        self.z = np.zeros((n, n))

    def at(self, x, y):
        n = len(self.z)
        i, j = (np.clip((np.asarray(v, float) + self.reach) / (2 * self.reach) * (n - 1), 0, n - 1.001) for v in (x, y))
        i0, j0 = i.astype(int), j.astype(int)
        f, g = i - i0, j - j0
        z = self.z
        return (z[i0, j0] * (1 - f) + z[i0 + 1, j0] * f) * (1 - g) + (z[i0, j0 + 1] * (1 - f) + z[i0 + 1, j0 + 1] * f) * g

    def smooth(self, times=2):
        z = self.z
        for _ in range(times):
            q = np.pad(z, 1, "edge")
            z = (q[1:-1, 1:-1] * 2 + q[:-2, 1:-1] + q[2:, 1:-1] + q[1:-1, :-2] + q[1:-1, 2:]) / 6
        self.z = z

    def lay(self, x, y, yaw, w, l, h, steep=0.45):
        """Where a stiff thing of this size comes to rest: (matrix, origin of its underside). It is lying there afterwards."""
        c, s = math.cos(yaw), math.sin(yaw)
        U, V = np.meshgrid(np.linspace(-w / 2, w / 2, 7), np.linspace(-l / 2, l / 2, 7), indexing="ij")
        z = self.at(x + U * c - V * s, y + U * s + V * c)
        du = np.clip((z[-3:].max() - z[:3].max()) / (w * 0.75), -steep, steep)
        dv = np.clip((z[:, -3:].max() - z[:, :3].max()) / (l * 0.75), -steep, steep)
        rest = (z - du * U - dv * V).max()
        right, ahead = np.array([c, s, 0.0]), np.array([-s, c, 0.0])
        up = unit(np.cross(right + du * Z, ahead + dv * Z))
        ahead = unit(np.cross(up, unit(right + du * Z)))
        M = np.stack([np.cross(ahead, up), ahead, up], 1)
        X, Y = self.X - x, self.Y - y
        u, v = X * c + Y * s, -X * s + Y * c
        inside = (np.abs(u) < w / 2) & (np.abs(v) < l / 2)
        self.z[inside] = np.maximum(self.z, rest + du * u + dv * v + h * up[2])[inside]
        return M, np.array([x, y, rest])


def leaf(a, x, y, yaw, w, l, ground, key, page=None, curl=0.012, torn=0.0, lift=0.004, tone=None, n=(3, 4)):
    """A loose sheet that follows what it lies on. torn: share of its length that is gone, along a ragged line. 2 * n * m triangles, seen from both sides."""
    g = rng(a.name, key, "leaf")
    page = int(g.integers(12)) if page is None else page
    nx, ny = n
    if torn:
        nx += 2
    u, v = np.meshgrid(np.linspace(0, 1, nx + 1), np.linspace(0, 1, ny + 1), indexing="ij")
    if torn:
        edge = 1 - torn + g.uniform(-0.3, 0.3) * (np.linspace(0, 1, nx + 1) - 0.5) + np.where(np.arange(nx + 1) % 2 == 0, 0.035, -0.035) * g.uniform(0.4, 1.5, nx + 1)
        v = v * np.clip(edge, 0.12, 1.0)[:, None]
    p, q = (u - 0.5) * w, (v - 0.5) * l
    bow = g.uniform(-1, 1, 5)
    c, s = math.cos(yaw), math.sin(yaw)
    r, t = 2 * u - 1, 2 * v - 1
    X, Y = x + p * c - q * s, y + p * s + q * c
    z = ground(X, Y)                                     # paper bends, but it does not stretch: it leans on a pile and does not hang down its side like a cloth
    A = np.stack([np.ones(p.size), p.ravel(), q.ravel()], -1)
    _, du, dv = np.linalg.lstsq(A, z.ravel(), rcond=None)[0]
    du, dv = np.clip(du, -0.7, 0.7), np.clip(dv, -0.7, 0.7)
    p, q = p / math.hypot(1, du), q / math.hypot(1, dv)
    X, Y = x + p * c - q * s, y + p * s + q * c
    rest = ground(X, Y) - du * p - dv * q
    top = rest.max()
    z = du * p + dv * q + np.maximum(top - 0.45 * (top - rest), top - 0.030)
    up = curl * np.maximum(0, 0.55 * np.abs(r) ** 2.4 * (1 + bow[0] * np.sign(r)) + 0.65 * np.abs(t) ** 2.4 * (1 + bow[1] * np.sign(t)) + 0.8 * r * t * bow[2] + 0.35 * bow[3] * np.sin(3.1 * r + 6 * bow[4]))
    z = z + up
    lifted = np.zeros_like(z)                            # corners of books between its own corners would come through it
    for f in (0.2, 0.4, 0.6, 0.8):
        for h in (0.2, 0.4, 0.6, 0.8):
            mix = lambda K: (K[:-1, :-1] * (1 - f) + K[1:, :-1] * f) * (1 - h) + (K[:-1, 1:] * (1 - f) + K[1:, 1:] * f) * h
            below = ground(mix(X), mix(Y))
            over = np.clip(below + np.where(below > 0.05, 0.024, 0.0) - mix(z), 0, 0.09)
            for place in ((slice(None, -1), slice(None, -1)), (slice(1, None), slice(None, -1)), (slice(None, -1), slice(1, None)), (slice(1, None), slice(1, None))):
                lifted[place] = np.maximum(lifted[place], over)
    P = np.stack([X, Y, z + lifted + lift], -1)
    u0, v0, u1, v1 = patch("page%d" % page)
    back = g.random() < 0.18                            # the back of a sheet: the writing only shines through
    if back:
        u0, v0, u1, v1 = patch("page%d" % (10 + int(g.integers(2))))
    ribbon(a, P, "KeepSheet", tone=g.uniform(0.40, 0.66) if tone is None else tone, uv=np.stack([u0 + (u1 - u0) * u, v0 + (v1 - v0) * v], -1))


def crumpled(a, at, r, key):
    """A sheet that was crushed in a fist."""
    V, F = hata_mesh.cube_sphere(3)
    g = rng(a.name, key, "crushed")
    V = V * (0.80 + 0.34 * noise(V + g.uniform(0, 40, 3), 2.3, 3) + 0.10 * g.normal(0, 1, len(V)))[:, None] * r
    u0, v0, u1, v1 = patch("page%d" % int(g.integers(10)))
    uv = np.stack([u0 + (u1 - u0) * (0.5 + 0.45 * V[:, 0] / r), v0 + (v1 - v0) * (0.5 + 0.45 * V[:, 2] / r)], -1)
    a.add(V + np.asarray(at, float) + [0, 0, -V[:, 2].min()], F, np.clip(uv, [u0, v0], [u1, v1])[F.reshape(-1)], "KeepSheet", tone=np.clip(0.5 + 0.12 * g.normal(0, 1, len(V)), 0.2, 0.8))


def scroll_end(a, p0, p1, r, key, tone=0.5):
    """A rolled letter."""
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    u0, v0, u1, v1 = patch("page%d" % (10 + int(rng(a.name, key).integers(2))))
    A, B = frame(p1 - p0)
    t = np.linspace(0, FULL, 9)
    ring = r * (np.cos(t)[:, None] * A + np.sin(t)[:, None] * B)
    P = np.stack([p0 + ring, p1 + ring])
    U, W = np.meshgrid([0.0, 1.0], np.linspace(0, 1, 9), indexing="ij")
    ribbon(a, P, "KeepPaper", tone=tone, flip=True, uv=np.stack([u0 + (u1 - u0) * W, v0 + (v1 - v0) * U], -1))
    for k, (p, out) in enumerate(((p0, -1), (p1, 1))):
        u0, v0, u1, v1 = patch("edge%d" % EDGES[k])
        order = tuple(range(8)) if out > 0 else tuple(range(7, -1, -1))
        a.add((p + ring[:-1]), [order], np.array([(u0 + 0.1 + 0.02 * math.cos(t[i]), (v0 + v1) / 2 + 0.008 * math.sin(t[i])) for i in order]), "KeepPaper", tone=tone * 0.7)


def cord_round(a, M, o, w, l, h, key, r=0.0032, mat="Rope", cross=True):
    """Cord round a pile, both ways, with a knot on top."""
    put = lambda *p: np.asarray(p, float) @ np.asarray(M).T + o
    e = r * 0.8
    rope(a, [put(0.01, -l / 2 - e, 0), put(0.0, -l / 2 - e, h), put(0, 0, h + e * 1.4), put(0, l / 2 + e, h), put(0.01, l / 2 + e, 0)], r, (key, 0), mat=mat, smooth=False)
    if cross:
        rope(a, [put(-w / 2 - e, 0.01, 0), put(-w / 2 - e, 0, h), put(0, 0, h + e * 2.6), put(w / 2 + e, 0, h), put(w / 2 + e, 0.01, 0)], r, (key, 1), mat=mat, smooth=False)
        for s in (-1, 1):
            rope(a, [put(0, 0, h + 0.006), put(s * 0.03, 0.02, h + 0.022), put(s * 0.05, -0.012, h + 0.008), put(s * 0.035, -0.05, h + 0.004)], r * 0.9, (key, 2 + s), mat=mat)


def pile(a, x, y, z, yaw, count, key, size=(0.20, 0.27), jitter=0.05, most=None, long=False, thick=(0.013, 0.042)):
    """Registers one on the other. Returns the height of the top."""
    g = rng(a.name, key, "pile")
    for k in range(count):
        w, l, h = size[0] * g.uniform(0.94, 1.03), size[1] * g.uniform(0.95, 1.03), g.uniform(*thick)
        if most is not None and z + h > most:
            break
        way = yaw + g.normal(0, jitter)
        register(a, turned(way), (x + g.normal(0, 0.006), y + g.normal(0, 0.006), z), w, l, h, (key, k), curl=0.0015 if k < count - 1 else None, long=long)
        z += h + 0.0016
    return z


# Stone -------------------------------------------------------------------------------------------------------------------------
WALL_H, WALL_L = 4.8, 6.0
ROWS = [-0.30, 0.42, 1.04, 1.60, 2.12, 2.62, 3.10, 3.56, 3.99, 4.41, WALL_H]       # the courses of the corner stones; the field stones between keep to no course
SEAM = 1.25                                      # stones this near to the joint of two pieces are the same in all pieces, so that they mesh like one wall
FLAT = 0.80                                      # stones lie: they are wider than high by about this much


def batter(z):
    """How far the face lies back at this height: about 70 degrees at the foot, almost upright at the top. That curve is what later walls have; for the 1570s it is a guess."""
    t = np.clip(np.asarray(z, float) / WALL_H, -0.1, 1)
    return 1.42 * (1 - (1 - t) ** 1.45) / 1.0 * 0.86


def on_face(u, z, d):
    """Metres along the wall, height, and distance out of its face."""
    e = 0.01
    slope = (batter(np.asarray(z, float) + e) - batter(np.asarray(z, float) - e)) / (2 * e)
    n = 1 / np.sqrt(1 + slope ** 2)
    return np.stack(np.broadcast_arrays(np.asarray(u, float), batter(z) - d * n, z + d * n * slope), -1)


def _lay(g, spots, u0, u1, clear=None):
    """Fills u0..u1 with stones (u, z, radius) as a mason does: a few boulders first, then uneven courses round them, small ones into what is left. `spots` are there already."""
    spots = [tuple(p) for p in spots]
    area, wander = (u1 - u0) * (WALL_H + 0.3), g.uniform(0, 90)

    def put(u, z, r, close):
        if u0 <= u <= u1 and z + r * 0.75 < WALL_H + 0.12 and (clear is None or clear(u, z, r)) and all(math.hypot((u - p[0]) * FLAT, z - p[1]) > close * (r + p[2]) for p in spots):
            spots.append((u, z, r))
    for _ in range(int(0.9 * area)):
        z = g.uniform(-0.1, WALL_H)
        if g.random() > z / WALL_H * 0.8:
            put(g.uniform(u0, u1), z, g.uniform(0.38, 0.52) * (1.05 - 0.25 * z / WALL_H), 1.02)
    z = -0.30
    while z < WALL_H:
        high = g.uniform(0.40, 0.66) * (1.12 - 0.42 * max(z, 0) / WALL_H)
        u = u0 + g.uniform(0, 0.4)
        while u < u1:
            r = high / 2 * g.uniform(0.82, 1.16)
            put(u, z + high / 2 + 0.55 * high * float(noise(np.array([u * 0.8, wander, z]), 1.0, 3)) + g.uniform(-0.10, 0.10) * high, r, 0.80)
            u += high * g.uniform(0.95, 1.8)
        z += high
    for low, high, tries, close in ((0.16, 0.26, 20, 0.88), (0.09, 0.14, 10, 1.0)):
        for _ in range(int(tries * area)):
            put(g.uniform(u0, u1), g.uniform(-0.30, WALL_H), g.uniform(low, high), close)
    return spots


def _joint():
    """The stones about a joint, u from there: the same in every piece."""
    return _lay(rng("keep", "joint", 4), [], -SEAM, SEAM)


def _cell(k, S, low, high, extra=()):
    """The polygon round stone k in which it is the nearest one, big stones reaching further: half planes (normal, distance from its middle) and corners. extra: more half planes."""
    p, r = S[k, :2], S[k, 2]
    d = S[:, :2] - p
    near = np.flatnonzero((np.abs(d[:, 0]) < 2.6) & (np.abs(d[:, 1]) < 2.0) & (np.arange(len(S)) != k))
    planes = [((0.0, -1.0), p[1] - low), ((0.0, 1.0), high - p[1]), ((-1.0, 0.0), 1.3), ((1.0, 0.0), 1.3), *extra]
    for i in near:
        n = np.array([d[i, 0] * FLAT ** 2, d[i, 1]])
        size = float(np.linalg.norm(n))
        planes.append((tuple(n / size), (float(n @ d[i]) + r ** 2 - S[i, 2] ** 2) / 2 / size))
    poly = [np.array(v) for v in ((-1.3, -1.3), (1.3, -1.3), (1.3, 1.3), (-1.3, 1.3))]
    used = []
    for n, h in planes:
        n, out = np.array(n), []
        for i, v in enumerate(poly):
            w = poly[(i + 1) % len(poly)]
            a, b = n @ v - h, n @ w - h
            if a <= 0:
                out.append(v)
            if a * b < 0:
                out.append(v + (w - v) * a / (a - b))
        if len(out) != len(poly) or any(o is not v for o, v in zip(out, poly)):
            used.append((n, h))
        poly = out
    return used, np.array(poly).reshape(-1, 2) + p


def _boulder(a, place, planes, centre, key, proud=0.05, mats=("KeepStone", "KeepStoneWarm", "KeepRock", "KeepStoneDark"), tone=1.0, back=False):
    """One field stone of the face: its outline fills the cell but for the corners, its front is broken flat or swells a little."""
    g = rng("keep", "boulder", key)
    sides = 18 if min(h for n, h in planes) > 0.16 else 13
    t = np.linspace(0, FULL, sides, endpoint=False) + g.uniform(0, 0.3)
    way = np.stack([np.cos(t), np.sin(t)], -1)
    gap = 0.004 + 0.010 * g.random()
    hard = g.uniform(9.0, 20.0)
    reach = sum(np.clip(way @ n / max(h - gap, 0.03), 0, None) ** hard for n, h in planes) ** (-1 / hard)
    reach = reach * (1 + 0.028 * g.normal(0, 1, sides))
    size = min(float(reach.mean()), 0.42)
    f = np.array([1.0, 1.0, 0.95, 0.80, 0.50, 0.0])
    fronts = [(unit(np.r_[g.normal(0, 0.16, 2), 1.0]), g.uniform(0.25, 1.0)) for _ in range(3)]
    P = []
    out = proud * g.uniform(0.3, 2.0) + 0.02
    UV = []
    for j, q in enumerate(f):
        xy = way * (reach * q)[:, None]
        if j == 0:
            d = np.full(sides, -0.13)
        else:
            d = out + 0.22 * size * np.sqrt(np.clip(1 - 0.92 * q ** 3.2, 0, 1)) - 0.20 * size
            for n, h in fronts:                          # the faces along which it broke
                d = np.minimum(d, (out * h + 0.045 - xy @ n[:2]) / n[2])
            d = d + (0.012 * noise(np.c_[xy * 5.0, np.full(sides, g.uniform(0, 50))], 1.0, 5) if 0 < j < 5 else 0.0)
            d = np.where(q == 1.0, np.minimum(d - 0.03 - 0.02 * g.random(sides), out * 0.4), d)
        P.append(place(centre[0] + xy[:, 0], centre[1] + xy[:, 1], d))
        UV.append(xy + (way * 0.10 if j == 0 else 0))
    mat = mats[int(g.choice(len(mats), p=[0.44, 0.24, 0.20, 0.12][:len(mats)]))]
    turn = turned(g.uniform(0, FULL))[:2, :2]
    UV = (np.array(UV) @ turn.T) / hata_mesh.TILES[hata_mesh.layout(mat)] / (1.0 if mat == "KeepRock" else 1.5) + g.random(2)
    tones = np.clip(g.uniform(0.25, 0.75) * tone + 0.12 * noise(np.array(P), 3.0, 4), 0.03, 1)
    P = np.array(P)
    n, m = len(f) - 1, sides
    i, j = np.meshgrid(np.arange(n - 1), np.arange(m), indexing="ij")
    q = np.stack([i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j], -1).reshape(-1, 4)
    top = (n - 1) * m
    faces = [tuple(v) for v in q] + [(top + k, top + (k + 1) % m, n * m) for k in range(m)]
    V, U = np.concatenate([P[:-1].reshape(-1, 3), P[-1, :1]]), np.concatenate([UV[:-1].reshape(-1, 2), UV[-1, :1]])
    if back:                                             # seen from the end of the wall
        faces.append(tuple(range(m - 1, -1, -1)))
    a.add(V, faces, np.concatenate([U[list(face)] for face in faces]), mat, tone=np.r_[tones[:-1].reshape(-1), tones[-1, 0]])
    return size


def _core(a, u0, u1, place):
    """What one sees between the stones: dark earth."""
    z = np.linspace(-0.3, WALL_H - 0.03, 9)
    ribbon(a, np.stack([place(np.full_like(z, u), z, -0.085) for u in (u0, u1)]), "KeepEarth", tone=0.06)


def _grass_top(a, corners, key):
    """The top of the wall: trodden earth. corners: 4 points, counter-clockwise from above."""
    c = np.asarray(corners, float)
    u, v = np.meshgrid(np.linspace(0, 1, 13), np.linspace(0, 1, 5), indexing="ij")
    P = (c[0] * (1 - u[..., None]) + c[1] * u[..., None]) * (1 - v[..., None]) + (c[3] * (1 - u[..., None]) + c[2] * u[..., None]) * v[..., None]
    P[..., 2] += 0.02 * fbm(P, 1.2, 3, 5) * (u * (1 - u) * 4)
    ribbon(a, P, "KeepEarth", tone=np.clip(0.55 + 0.2 * fbm(P, 0.9, 3, 6), 0, 1))


def _fill(a, S, cells, u0, u1, place, key, keep=None):
    """Small stones wedged into the holes between the large ones."""
    seen = set()
    for _, corners in cells:
        for u, z in corners:
            spot = (round(float(u) * 25), round(float(z) * 25))
            if spot in seen or not u0 <= u < u1 or not 0.02 < z < WALL_H - 0.1 or (keep is not None and not keep(u, z)):
                continue
            seen.update((spot[0] + i, spot[1] + j) for i in (-1, 0, 1) for j in (-1, 0, 1))
            g = rng("keep", "wedge", round(float(u - u0) * 100) if u - u0 < SEAM else round(float(u - u1) * 100), spot[1])
            for k in range(int(g.integers(1, 3))):
                at = place(np.array(u + g.normal(0, 0.035)), np.array(z + g.normal(0, 0.035)), -0.030)
                lump(a, at, g.uniform(0.11, 0.24), ("KeepStone", "KeepStoneWarm", "KeepRock")[int(g.integers(3))], (key, spot, k), 2, g.uniform(0.15, 0.55))


def stone_wall(a):
    """6 m of dry-laid castle wall, 4.8 m high: field stones as they were found, small ones wedged between them. Pieces mesh at their joints, also with the corner."""
    crisp(a, 32)
    J = _joint()
    S = J + [(u + WALL_L, z, r) for u, z, r in J]
    S = np.array(_lay(rng(a.name, "stones"), S, SEAM * 0.6, WALL_L - SEAM * 0.6))
    cells = [_cell(k, S, -0.30, WALL_H) for k in range(len(S))]
    for k, (planes, corners) in enumerate(cells):
        if 0 <= S[k][0] < WALL_L and len(corners) > 2:
            _boulder(a, on_face, planes, S[k], (a.name, k), 0.045 + 0.03 * (S[k][2] > 0.38), back=min(S[k][0], WALL_L - S[k][0]) < 0.8)
    _fill(a, S, cells, 0.0, WALL_L, on_face, "fill")
    _core(a, -0.02, WALL_L + 0.02, on_face)
    top, back = float(batter(WALL_H)), 2.6
    _grass_top(a, [(-0.02, top - 0.02, WALL_H - 0.03), (WALL_L + 0.02, top - 0.02, WALL_H - 0.03), (WALL_L + 0.02, back, WALL_H - 0.03), (-0.02, back, WALL_H - 0.03)], "top")
    _closed(a, 0.0, WALL_L, back)
    _weather(a)
    for z0, z1 in ((-0.3, 1.6), (1.6, 3.2), (3.2, WALL_H)):
        y0, y1 = float(batter(z0)) - 0.05, float(batter(z1)) - 0.05
        a.ucx_hull([(x, y, z) for x in (0, WALL_L) for y, z in ((y0, z0), (y1, z1), (back, z0), (back, z1))])


def _closed(a, u0, u1, back):
    """Back and ends of a piece of wall. They stand in the hill or against the next piece."""
    H = WALL_H - 0.03
    z = np.linspace(-0.3, H, 9)
    for u, flip in ((u0 - 0.02, True), (u1 + 0.02, False)):
        front = on_face(np.full_like(z, u), z, -0.085)
        P = np.stack([front, np.stack([np.full_like(z, u), np.full_like(z, back), z], -1)])
        ribbon(a, P, "KeepEarth", tone=0.25, flip=flip)
    P = np.stack([np.stack([np.full(2, u), np.full(2, back), np.array([-0.3, H])], -1) for u in (u1 + 0.02, u0 - 0.02)])
    ribbon(a, P, "KeepEarth", tone=0.3)


def _weather(a):
    """Rain washes the top pale, damp and moss sit at the foot and in the joints."""
    a.ground_dirt(0.5, 0.55)
    a.weather_moss(0.55, 0.9)
    for V, mask in zip(a.V, a.mask):
        mask[:, 2] *= 0.80 + 0.30 * smoothstep(0.0, 3.0, V[:, 2] + 0.8 * fbm(V, 0.7, 2, 8))
        mask[:, 1] *= smoothstep(4.0, 0.6, V[:, 2])


ARM = 3.0


def _reach(r):
    """How far the corner stone of a course reaches along +X; along +Y it is the other way round."""
    return 0.98 if r % 2 == 0 else 0.56


def _left(u, z, d):
    """As on_face for the arm along +Y; u runs towards the corner, seen from outside."""
    P = on_face(u, z, d)
    return np.stack([P[..., 1], ARM - P[..., 0], P[..., 2]], -1)


def _corner_arm(a, place, first, key, at_end):
    """u counts from the corner here, so that both arms are made alike; at_end: the joint lies at u = ARM of the wall, not at 0."""
    J = [((ARM - u) if not at_end else (ARM + u), z, r) for u, z, r in _joint()]
    g = rng("keep", "arm", key)
    next_to, extra = [], {}
    for r in range(len(ROWS) - 1):                   # the stone beside each corner stone fits against its end and between its neighbours
        z0, z1 = ROWS[r], ROWS[r + 1]
        zm, short = (z0 + z1) / 2, _reach(r if first else r + 1) < 0.7
        end = float(batter(zm)) + _reach(r if first else r + 1) - 0.02
        radius = (z1 - z0) / 2 * g.uniform(0.92, 1.05)
        extra[len(next_to)] = [((-1.0, 0.0), radius * 0.95)] + ([((0.0, -1.0), (z1 - z0) / 2 + 0.01), ((0.0, 1.0), (z1 - z0) / 2 + 0.01)] if short else [])
        next_to.append((end + radius * 0.95, zm, radius))
    J = [p for p in J if all(math.hypot((p[0] - q[0]) * FLAT, p[1] - q[1]) > 0.7 * (p[2] + q[2]) for q in next_to)]
    side = lambda u, z, r: u - r > float(batter(z)) + 1.05
    S = np.array(_lay(g, next_to + J, 0.9, ARM - SEAM * 0.5, clear=side))
    cells = []
    for k in range(len(S)):
        wall = float(batter(S[k][1])) + 0.96
        planes, corners = _cell(k, S, -0.30, WALL_H, extra.get(k, [((-1.0, 0.0), S[k][0] - wall)]))
        cells.append((planes, corners))
        if S[k][0] < ARM and len(corners) > 2:
            own = [(np.array([n[0] * (1 if at_end else -1), n[1]]), h) for n, h in planes]
            _boulder(a, place, own, (S[k][0] if at_end else ARM - S[k][0], S[k][1], S[k][2]), (a.name, key, k), 0.045 + 0.03 * (S[k][2] > 0.38), back=ARM - S[k][0] < 0.8)
    turned_cells = [(p, c if at_end else np.stack([ARM - c[:, 0], c[:, 1]], -1)) for p, c in cells if len(c)]
    far = lambda u, z: (u if at_end else ARM - u) > float(batter(z)) + 0.55
    _fill(a, S, turned_cells, 0.0, ARM, place, key, far)


def _quoins(a, r, centre, size, lean, key):
    """One squared stone of course r. centre, size: x and y from the edges of the wall; it leans back with the batter along those axes where lean is 1."""
    z0, z1 = ROWS[r], ROWS[r + 1]
    zm = (z0 + z1) / 2
    s, slope = float(batter(zm)), float(batter(zm + 0.05) - batter(zm - 0.05)) / 0.1
    g, before = rng(a.name, "quoin", key), len(a.V)
    block(a, (*centre, 0), (*size, (z1 - z0) - 0.018), ("KeepStone", "KeepRock", "KeepStoneWarm")[key[-1] % 3], ("quoin", key), 7, 0.035, 11, 0.022, tone=g.uniform(0.35, 0.65))
    out = g.uniform(0.02, 0.07)
    for V in a.V[before:]:
        for axis in (0, 1):
            if lean[axis]:
                V[:, axis] += s + slope * V[:, 2] - out
        V[:, 2] += zm


def stone_corner(a):
    """The outer corner of the wall: 3 m along +X and 3 m along +Y. Long stones lie across the corner in turns; in the 1570s that was still a first attempt, so they are rough and not all alike."""
    crisp(a, 32)
    left = _left
    _corner_arm(a, on_face, True, "right", True)
    _corner_arm(a, left, False, "left", False)
    for r in range(len(ROWS) - 1):
        z0, z1 = ROWS[r], ROWS[r + 1]
        g = rng(a.name, "quoin", r)
        zm = (z0 + z1) / 2
        s = float(batter(zm))
        slope = float(batter(zm + 0.05) - batter(zm - 0.05)) / 0.1
        x, y = (0.98, 0.56) if r % 2 == 0 else (0.56, 0.98)
        x, y = x * g.uniform(0.94, 1.04), y * g.uniform(0.94, 1.04)
        before = len(a.V)
        block(a, (x / 2, y / 2, 0), (x, y, (z1 - z0) - 0.018), ("KeepStone", "KeepRock", "KeepStoneWarm")[r % 3], ("quoin", r), 7, 0.035, 11, 0.022, tone=g.uniform(0.35, 0.65))
        out = g.uniform(0.02, 0.07)
        for i in range(before, len(a.V)):                # every course leans with the wall
            V = a.V[i]
            V[:, 0] += s + slope * V[:, 2] - out
            V[:, 1] += s + slope * V[:, 2] - out
            V[:, 2] += zm
    top, back = float(batter(WALL_H)), 2.6
    H = WALL_H - 0.03
    z = np.linspace(-0.3, H, 9)
    b = batter(z) + 0.09
    ribbon(a, np.stack([np.stack([b, b, z], -1), on_face(np.full_like(z, ARM + 0.02), z, -0.085)]), "KeepEarth", tone=0.06)
    ribbon(a, np.stack([left(np.full_like(z, -0.02), z, -0.085), np.stack([b, b, z], -1)]), "KeepEarth", tone=0.06)
    _grass_top(a, [(top - 0.02, top - 0.02, H), (ARM + 0.02, top - 0.02, H), (ARM + 0.02, back, H), (top - 0.02, back, H)], "top")
    _grass_top(a, [(top - 0.02, back - 0.01, H), (back, back - 0.01, H), (back, ARM + 0.02, H), (top - 0.02, ARM + 0.02, H)], "top2")
    full = lambda x, y: np.stack([np.full_like(z, x), np.full_like(z, y), z], -1)
    ribbon(a, np.stack([on_face(np.full_like(z, ARM + 0.02), z, -0.085), full(ARM + 0.02, back)]), "KeepEarth", tone=0.25)
    ribbon(a, np.stack([full(ARM + 0.02, back), full(back, back)]), "KeepEarth", tone=0.25)
    ribbon(a, np.stack([full(back, back), full(back, ARM + 0.02)]), "KeepEarth", tone=0.25)
    ribbon(a, np.stack([full(back, ARM + 0.02), left(np.full_like(z, -0.02), z, -0.085)]), "KeepEarth", tone=0.25)
    _weather(a)
    for z0, z1 in ((-0.3, 1.6), (1.6, 3.2), (3.2, WALL_H)):
        c0, c1 = float(batter(z0)) - 0.05, float(batter(z1)) - 0.05
        a.ucx_hull([p for c, h in ((c0, z0), (c1, z1)) for p in ((c, c, h), (ARM, c, h), (ARM, back, h), (c, back, h))])
        a.ucx_hull([p for c, h in ((c0, z0), (c1, z1)) for p in ((c, back, h), (back, back, h), (back, ARM, h), (c, ARM, h))])


DEPTH = 2.6                                      # of a wall, at its foot


def stone_end(right):
    def build(a):
        """The end of a wall that stands in the open, at a gate or beside a ramp: 3 m of the wall, then a return as deep as the wall, all of long squared stones in courses."""
        crisp(a, 32)
        at = (lambda x, y: (y, x)) if right else (lambda x, y: (x, y))             # the right end is built with its long arm along +Y and turned at last
        _corner_arm(a, _left if right else on_face, not right, "right end" if right else "left end", not right)
        for r in range(len(ROWS) - 1):
            g = rng(a.name, "course", r)
            along, deep = (_reach(r + 1) if right else _reach(r)) * g.uniform(0.94, 1.04), (_reach(r) if right else _reach(r + 1)) * g.uniform(0.94, 1.04)
            _quoins(a, r, at(along / 2, deep / 2), at(along, deep), (1, 1), (r, r))
            s = float(batter((ROWS[r] + ROWS[r + 1]) / 2))
            y0, y1 = s + deep - 0.03, DEPTH
            count = max(1, int(round((y1 - y0) / 0.78)))
            cuts = y0 + np.r_[0, np.cumsum(g.uniform(0.8, 1.25, count))] / 1.0
            cuts = y0 + (cuts - y0) / (cuts[-1] - y0) * (y1 - y0)
            for k in range(count):
                x = g.uniform(0.42, 0.62)
                _quoins(a, r, at(x / 2, (cuts[k] + cuts[k + 1]) / 2), at(x, cuts[k + 1] - cuts[k] - 0.014), at(1, 0), (r, k, r + k + 1))
        top, H = float(batter(WALL_H)), WALL_H - 0.03
        z = np.linspace(-0.3, H, 9)
        b = batter(z) + 0.09
        line = lambda x, y: np.stack([*np.broadcast_arrays(*at(x, y)), z], -1)
        joint = _left(np.full_like(z, -0.02), z, -0.085) if right else on_face(np.full_like(z, ARM + 0.02), z, -0.085)
        rims = [line(b, np.full_like(z, DEPTH)), line(b, b), joint, line(np.full_like(z, ARM + 0.02), np.full_like(z, DEPTH)), line(b, np.full_like(z, DEPTH))]
        for k, tone in enumerate((0.06, 0.06, 0.25, 0.25)):
            ribbon(a, np.stack([rims[k], rims[k + 1]]), "KeepEarth", tone=tone, flip=right)
        corners = [at(*p) for p in ((top - 0.02, top - 0.02), (ARM + 0.02, top - 0.02), (ARM + 0.02, DEPTH), (top - 0.02, DEPTH))]
        _grass_top(a, [(*p, H) for p in (corners[::-1] if right else corners)], "top")
        _weather(a)
        for z0, z1 in ((-0.3, 1.6), (1.6, 3.2), (3.2, WALL_H)):
            c0, c1 = float(batter(z0)) - 0.05, float(batter(z1)) - 0.05
            a.ucx_hull([(*p, h) for c, h in ((c0, z0), (c1, z1)) for p in (at(c, c), at(ARM, c), at(ARM, DEPTH), at(c, DEPTH))])
        if right:
            moved(a, 0, turned(math.pi / 2))
            a.ucx[:] = [points @ turned(math.pi / 2).T for points in a.ucx]
    return build


RAMP = (4.0, 6.0, 1.2)                           # length along +X, width, height
RAMP_STEPS = 8


def stone_ramp(a):
    """A stone way up between castle walls, 6 m wide: eight long, low steps of rough slabs. It rises along +X from 0 to 1.2 m at 4 m, 6 m wide about the axis; feet walk on one smooth slope."""
    crisp(a, 34)
    long, wide, high = RAMP
    run, rise = long / RAMP_STEPS, high / RAMP_STEPS
    for k in range(RAMP_STEPS):
        g = rng(a.name, "step", k)
        cuts = np.concatenate([[0], np.cumsum(g.uniform(0.7, 1.5, 7))])
        cuts = cuts / cuts[-1] * (wide - 0.7) - (wide - 0.7) / 2
        top = rise * (k + 1)
        for i in range(7):
            w = cuts[i + 1] - cuts[i]
            d = run + 0.10
            block(a, (run * k + d / 2 - 0.02 + g.uniform(-0.018, 0.018), (cuts[i] + cuts[i + 1]) / 2, top - 0.16 + g.uniform(-0.008, 0.0)), (d, w - 0.016, 0.32), ("KeepStone", "KeepRock", "KeepStoneWarm")[int(g.integers(3))],
                  ("slab", k, i), 6, 0.030, 9, 0.012, tone=g.uniform(0.35, 0.68), flat=True)
    for s in (-1, 1):                                    # a kerb of boulders on both sides, bedded in the slope
        for k in range(7):
            g = rng(a.name, "kerb", s, k)
            x = 0.30 + long / 7 * k
            block(a, (x, s * (wide / 2 - 0.20), x / long * high + 0.10), (long / 7 * g.uniform(0.92, 1.0), 0.40, g.uniform(0.40, 0.62)), ("KeepStone", "KeepStoneWarm", "KeepRock", "KeepStoneDark")[int(g.integers(4))], ("kerb", s, k), 7, 0.10, 13, 0.045,
                  matrix=turned(g.uniform(-0.12, 0.12), -math.atan2(high, long) + g.uniform(-0.09, 0.09), g.uniform(-0.08, 0.08)), tone=g.uniform(0.3, 0.6))
    n = 9
    x = np.linspace(-0.02, long + 0.05, n)
    under = lambda x: np.maximum(x / long * high - 0.10, -0.12)
    X, Y = np.meshgrid(x, np.linspace(-wide / 2, wide / 2, 7), indexing="ij")
    ribbon(a, np.stack([X, Y, under(X)], -1), "KeepEarth", tone=0.18)
    for s in (-1, 1):
        ribbon(a, np.stack([np.stack([x, np.full(n, s * wide / 2), np.full(n, -0.3)], -1), np.stack([x, np.full(n, s * wide / 2), under(x)], -1)], 1), "KeepStoneDark", tone=0.2, flip=s > 0)
    ribbon(a, np.array([[(long + 0.05, y, z) for z in (-0.3, high - 0.1)] for y in (-wide / 2, wide / 2)]), "KeepStoneDark", tone=0.2)
    a.weather_moss(0.45, 1.1)
    for V, mask in zip(a.V, a.mask):                     # the middle is worn and clean
        mask[:, 1] *= smoothstep(1.2, 2.6, np.abs(V[:, 1]))
        mask[:, 2] *= 0.85 + 0.2 * smoothstep(2.6, 0.6, np.abs(V[:, 1]))
    e, early = 0.012, run * 0.62                         # the slope for the feet runs near the front edges of the steps: they sink in 5 cm at most
    a.ucx_hull([(x, y, z) for y in (-wide / 2, wide / 2) for x, z in ((-early, -0.3), (-early, 0.0), (long - early, high + e), (long + 0.08, high + e), (long + 0.08, -0.3))])
    for s in (-1, 1):
        a.ucx_hull([(x, s * y, x / long * high + z) for x in (0.0, long) for y in (wide / 2 - 0.38, wide / 2) for z in (-0.2, 0.36)])


# The frame of the house ---------------------------------------------------------------------------------------------------------
def post(a):
    """A post on the grid, 0.24 m square, hewn with the adze, 3.6 m high. Dark and smooth where hands and shoulders passed for years."""
    crisp(a, 2)
    adzed(a, (0, 0, -0.04), (0, 0, POST), 0.24, 0.24, "KeepWood", "post", up=(0, 1, 0), tone=0.60)
    soot(a, 0, 2.2, 3.8, 0.42)
    grease(a, 0, 1.20, 0.45, 0.62)
    a.ucx_box((0, 0, POST / 2), (0.24, 0.24, POST))


def great_post(stone):
    return lambda a: _great_post(a, stone)


def _great_post(a, stone):
    """One of the posts that carry the keep: a whole trunk, 0.6 m, hewn round with the adze, up to 4.5 m, so that it goes through the ceiling. It stops shots and holds a thrown spear.
    It goes through a floor of planks (its stone lies in the earth below); where the floor is earth it stands on its stone, 13 cm high, which feet step on."""
    crisp(a, 2)
    g = rng("SM_RoomKeepGreatPost_A", "trunk")
    foot = 0.10 if stone else -0.06
    m, step, H = 30, 0.095, 4.5 - foot
    n = int(H / step)
    s = np.linspace(0.0, H, n + 1)[:, None] + np.pad(g.uniform(-0.25, 0.25, (n - 1, m)) * step, ((1, 1), (0, 0)))
    t = np.linspace(0, FULL, m, endpoint=False)[None] + 0.02 * g.normal(0, 1, (n + 1, m))
    square = (np.abs(np.cos(t)) ** 5.0 + np.abs(np.sin(t)) ** 5.0) ** (-1 / 5.0)
    r = 0.300 * (0.72 + 0.28 * square) * (1.02 - 0.045 * s / H) + g.uniform(-0.0045, 0.0045, (n + 1, m)) + 0.006 * noise(np.stack([np.cos(t), np.sin(t), s * 0.5], -1), 1.3, 3)
    R = np.stack([r * np.cos(t), r * np.sin(t), s + foot], -1)
    k = 0
    while int(rng("uv", (a.name, "bark", k)).integers(12)) != 10:                 # a plank without a knot: the picture runs forth and back round the trunk, and a knot would look at its double
        k += 1
    a.loft(R, quad_uv(lime.round_uv("KeepWood", np.linspace(0, H, n + 1), 0.30, m, (a.name, "bark", k), loosen=1.5)), "KeepWood", tone=np.clip(0.58 + g.uniform(-0.09, 0.09, R.shape[:2]), 0, 1).reshape(-1))
    for k, (turn, z0, z1, wide) in enumerate(((0.7, 0.9, 3.3, 0.011), (2.9, 0.12, 1.7, 0.008), (4.6, 1.8, 4.2, 0.009))):          # it dried and split
        z = np.linspace(z0, z1, 16)
        w = wide * np.sin(np.pi * np.linspace(0.02, 0.98, 16)) ** 0.6
        way = turn + 0.05 * np.interp(z, np.linspace(z0, z1, 6), g.normal(0, 1, 6))
        out = 0.302 * (0.72 + 0.28 * (np.abs(np.cos(way)) ** 5 + np.abs(np.sin(way)) ** 5) ** (-0.2)) * (1.02 - 0.045 * z / H) + 0.0035
        P = np.stack([np.stack([out * np.cos(way + f * w / 0.3), out * np.sin(way + f * w / 0.3), z], -1) for f in (-0.5, 0.5)])
        ribbon(a, P, "KeepWood", tone=0.0)
    soot(a, 0, 2.6, 4.6, 0.40)
    grease(a, 0, 1.20, 0.50, 0.60)
    if stone:
        block(a, (0, 0, -0.02), (0.98, 0.90, 0.30), "KeepStone", "base", 9, 0.10, 12, 0.03, tone=0.42)
        a.ucx_hull([(x * c, y * c, z) for x in (-0.44, 0.44) for y in (-0.40, 0.40) for z, c in ((-0.05, 1.0), (0.06, 1.0), (0.115, 0.86))])
    a.ucx_beam((0, 0, -0.05), (0, 0, 4.5), 0.305, 12)


def pillar(a):
    """The post in the middle of a hall, 1 m thick, 4.5 m high: a trunk of that size was not to be had, so planks were laid round a core and hooped with iron, as in the keep of Matsue. A man stands behind it unseen;
    it stops shots and holds a spear. Where people walked past for a lifetime it shines, at the height of hands and shoulders."""
    crisp(a, 2)
    g = rng("SM_RoomKeepGreatPost_C", "planks")
    R, foot, H, count = 0.488, -0.06, 4.56, 14
    edges = np.cumsum(np.concatenate([[0], g.uniform(0.80, 1.20, count)]))
    edges *= FULL / edges[-1]
    rows = 26
    for k in range(count):
        t0, t1 = edges[k] + 0.0065, edges[k + 1] - 0.0065
        proud = g.uniform(-0.006, 0.006)
        z = np.linspace(foot, foot + H, rows + 1)
        z[1:-1] += g.uniform(-0.05, 0.05, rows - 1)
        t = np.linspace(t0, t1, 5)
        flat = 0.0045 * (1 - (np.linspace(-1, 1, 5)) ** 2)                          # hewn flat with the adze and worn round again
        out = R + proud - flat[:, None] + g.uniform(-0.0028, 0.0028, (5, rows + 1)) + 0.004 * noise(np.stack(np.broadcast_arrays(np.cos(t)[:, None] * 2, np.sin(t)[:, None] * 2, z[None] * 0.7), -1), 1.0, 7)
        P = np.stack([out * np.cos(t)[:, None], out * np.sin(t)[:, None], np.broadcast_to(z[None], out.shape)], -1)
        # the edges of a plank go in, so that the joint is a dark line and no slit
        rim = [np.stack([(R - 0.030) * np.cos(np.full(rows + 1, at)), (R - 0.030) * np.sin(np.full(rows + 1, at)), z], -1) for at in (t0 - 0.0085, t1 + 0.0085)]
        P = np.concatenate([rim[0][None], P, rim[1][None]])
        mid, half, tile, axis, shift = lime.strip_of("KeepWood", sound(a, "KeepWood", ("plank", k), long=True))
        across = np.linspace(-1, 1, 7)[:, None] * min(half, R * (t1 - t0) / tile / 2)
        U, V = np.broadcast_arrays(mid + across, z[None] / tile + shift)
        tone = 0.56 + g.uniform(-0.10, 0.10) + g.uniform(-0.05, 0.05, P.shape[:2])
        tone[[0, -1]] = 0.0
        ribbon(a, P, "KeepWood", tone=np.clip(tone, 0, 1), uv=np.stack([U, V] if axis == 1 else [V, U], -1))
    lathe(a, [(R - 0.003, foot + H - 0.001), (0.001, foot + H - 0.001)], "KeepWood", (0, 0, 0), (24, 12, 8), tone=0.1, caps=(False, False))
    for k, z in enumerate((0.42, 2.62, 3.72)):                                      # the hoops, each closed with a wedge
        ring = [(R + 0.004, z - 0.031), (R + 0.0145, z - 0.028), (R + 0.0145, z + 0.028), (R + 0.004, z + 0.031)]
        lathe(a, ring, "IronForged", (0, 0, 0), (40, 24, 12), tone=0.45, caps=(False, False))
        way = 0.9 + 2.3 * k
        for n in (-1, 1):
            at = np.array([math.cos(way + 0.07 * n), math.sin(way + 0.07 * n), 0]) * (R + 0.012)
            tube(a, [at + [0, 0, z], at * 1.028 + [0, 0, z]], [0.0125, 0.0085], "IronForged", ("rivet", k, n), 7)
        for n in range(6):
            turn = way + 0.6 + n * 0.98
            at = np.array([math.cos(turn), math.sin(turn), 0]) * (R + 0.012)
            tube(a, [at + [0, 0, z], at * 1.014 + [0, 0, z]], [0.0085, 0.0050], "IronForged", ("nail", k, n), 6)
    for k, (turn, z) in enumerate(((1.5, 1.72), (3.4, 1.30), (5.3, 1.95))):          # clamps across a joint
        turn = edges[np.argmin(np.abs(edges - turn))]
        way, side = np.array([math.cos(turn), math.sin(turn), 0]), np.array([-math.sin(turn), math.cos(turn), 0])
        at = lambda s, out: way * (R + out) + side * s + np.array([0, 0, z + 0.012 * s / 0.09])
        tube(a, [at(-0.09, -0.02), at(-0.088, 0.010), at(-0.05, 0.014), at(0.05, 0.014), at(0.088, 0.010), at(0.09, -0.02)], [0.004, 0.0065, 0.0070, 0.0070, 0.0065, 0.004], "IronForged", ("clamp", k), 6)
    soot(a, 0, 2.9, 4.6, 0.45)
    grease(a, 0, 1.15, 0.50, 0.62)
    a.ucx_beam((0, 0, -0.05), (0, 0, 4.5), 0.505, 14)


def beam_bent(a):
    """A pine trunk hewn on two sides, as it grew: 6 m, back up. The underside of its ends lies at 0, its middle 0.16 m higher. Place it on posts at 3.6 m."""
    crisp(a, 2)
    n, L = 3, 6.0
    before = len(a.V)
    adzed(a, (-0.14, 0, 0.17), (L + 0.14, 0, 0.17), 0.27, 0.34, "KeepWoodOld", "beam", cell=0.066, step=0.11, depth=0.0045, chamfer=0.060, bow=0.026, tone=0.50)
    shade(a, before, lambda V: 0.62 + 0.38 * smoothstep(0.32, 0.0, V[:, 2] - 0.16 * np.sin(np.clip(V[:, 0] / L, 0, 1) * math.pi)))
    a.ucx_hull([(x, y, z + 0.16 * math.sin(math.pi * np.clip(x / L, 0, 1))) for x in np.linspace(-0.14, L + 0.14, 7) for y in (-0.135, 0.135) for z in (0.0, 0.34)])


def beam_square(a):
    """A squared tie beam, 4 m, 0.24 x 0.36 m. Its underside lies at 0; place it on posts at 3.6 m."""
    crisp(a, 2)
    adzed(a, (-0.12, 0, BEAM / 2), (4.12, 0, BEAM / 2), 0.24, BEAM, "KeepWood", "beam", step=0.11, tone=0.45)
    shade(a, 0, lambda V: 0.70 + 0.30 * smoothstep(BEAM, 0.0, V[:, 2]))
    a.ucx_box((2.0, 0, BEAM / 2), (4.24, 0.24, BEAM))


def closed_sheet(a, low, high, mat="KeepWoodOld", tone=0.1):
    """A closed board between two rows of four corners, below and above. Boards with gaps between them let moonlight through as soon as the shadows are drawn from coarser meshes
    (r.Shadow.NaniteLODBias), and it falls on the wall behind in rows of white strokes; this one has nothing that could open."""
    V = np.asarray([*low, *high], float)
    F = [(3, 2, 1, 0), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    a.add(V, F, np.concatenate([V[list(f)][:, [0, 1]] for f in F]) / 1.7, mat, tone=tone)


def ceiling(a):
    """The floor of the storey above, seen from below: joists and boards, black with soot. 4 m along +X and 2 m along +Y from its corner; lies on the beams at 3.96 m."""
    crisp(a, 30)
    for k in range(4):
        y = 0.25 + 0.5 * k
        timber(a, (-0.0, y, 0.06), (4.0, y, 0.06), 0.09, 0.12, "KeepWoodOld", ("joist", k), bevel=0.010, wear=0.004, bow=0.0015, seg=0.5, tone=rng(a.name, k).uniform(0.22, 0.42))
    for k, (p, q) in enumerate((((0.05, 0.0), (0.05, 2.0)), ((3.95, 0.0), (3.95, 2.0)), ((0.0, 0.05), (4.0, 0.05)), ((0.0, 1.95), (4.0, 1.95)))):          # boards on edge above the beams: no sky between the joists
        timber(a, (*p, 0.061), (*q, 0.061), 0.018, 0.118, "KeepWoodOld", ("closing", k), bevel=0.002, wear=0.001, bow=0.0, seg=1.0, tone=0.25)
    x, k = 0.0, 0
    while x < 3.999:
        g = rng(a.name, "board", k)
        w = min(g.uniform(0.21, 0.30), 4.0 - x)
        w = 4.0 - x if 4.0 - x - w < 0.12 else w
        timber(a, (x + w / 2, 0.0, 0.133 + g.uniform(0, 0.003)), (x + w / 2, 2.0, 0.133 + g.uniform(0, 0.003)), w - 0.004, 0.026, "KeepWoodOld", ("board", k), bevel=0.003, wear=0.002, bow=0.0, seg=1.0, tone=g.uniform(0.16, 0.42))
        x, k = x + w, k + 1
    around = ((-0.004, -0.004), (4.004, -0.004), (4.004, 2.004), (-0.004, 2.004))
    closed_sheet(a, [(x, y, 0.150) for x, y in around], [(x, y, 0.176) for x, y in around])
    shade(a, 0, lambda V: np.clip(0.75 + 0.35 * fbm(V, 0.8, 3, 12), 0.3, 1.1))
    a.ucx_box((2.0, 1.0, 0.08), (4.0, 2.0, 0.16))


# Walls: 2 m from the middle of one post to the middle of the next ------------------------------------------------------------------
def _sill(a, x0=0.12, x1=1.88, high=0.10, key="sill", mat="KeepWood"):
    timber(a, (x0 - 0.01, 0, high / 2 - 0.03), (x1 + 0.01, 0, high / 2 - 0.03), 0.13, high + 0.06, mat, key, bevel=0.010, wear=0.003, bow=0.0, seg=0.4, tone=0.42)


def _boards(a, x0, x1, z0, z1, key, mat="KeepBoard", thick=0.030, y=0.0, wide=(0.22, 0.34)):
    """Wide boards one on the other, let into the posts."""
    g = rng(a.name, key, "boards")
    count = max(1, int(round((z1 - z0) / g.uniform(*wide))))
    cuts = np.cumsum(g.uniform(0.8, 1.25, count))
    cuts = z0 + np.r_[0, cuts] / cuts[-1] * (z1 - z0)
    for k in range(count):
        h = cuts[k + 1] - cuts[k]
        timber(a, (x0, y + g.uniform(-.003, .003), (cuts[k] + cuts[k + 1]) / 2), (x1, y + g.uniform(-.003, .003), (cuts[k] + cuts[k + 1]) / 2), thick, h - 0.003, mat, (key, k), bevel=0.004, wear=0.0022, bow=0.0, seg=0.5, tone=g.uniform(0.34, 0.72))
        if k:                                            # tongue in groove: no light comes through the joint
            timber(a, (x0 + 0.004, y, cuts[k]), (x1 - 0.004, y, cuts[k]), 0.007, 0.030, "KeepWood", (key, "tongue", k), bevel=0.001, wear=0.0, bow=0.0, seg=9.0, tone=0.05)


def wall_boards(a):
    """A wall of wide boards between two posts, up to the lintel."""
    crisp(a, 30)
    _boards(a, 0.10, 1.90, 0.09, LINTEL + 0.02, "wall")
    soot(a, 0, 1.5, 3.0, 0.55)
    grease(a, 0, 1.10, 0.40, 0.72)
    _sill(a)
    for y in (-1, 1):
        timber(a, (1.0, y * 0.034, 0.10), (1.0, y * 0.034, LINTEL), 0.055, 0.036, "KeepWood", ("batten", y), up=(0, 1, 0), bevel=0.005, wear=0.002, bow=0.0, seg=0.5, tone=0.45)
        for z in (0.35, 0.93, 1.51, 2.10):              # hand-made nails
            tube(a, [(1.0, y * 0.050, z), (1.0, y * 0.058, z)], [0.010, 0.006], "IronForged", ("nail", y, z), 6)
    a.ground_dirt(0.22, 0.45)
    a.ucx_box((1.0, 0, LINTEL / 2), (1.80, 0.10, LINTEL))


# Parts of T_PlasterAged_D without a mark that one would know again (it has two moss-green sickles, a crack and a hole): left and lower rim in UV. TALL: for panels of 1.5 m.
CALM, TALL = ((0.000, 0.55), (0.215, 0.54), (0.460, 0.55), (0.080, 0.32), (0.500, 0.28), (0.225, 0.43), (0.455, 0.44)), ((0.215, 0.44), (0.460, 0.44))


def _plaster(a, x0, x1, z0, z1, key, y=0.028, n=(6, 7), tone=0.60, look=0):
    """Clay plaster between two struts, both sides: uneven from the trowel, rubbed at the foot, dark above. look: which part of the picture the front shows; the back takes the next one."""
    faces, parts = [], CALM if z1 - z0 < 1.0 else TALL
    for s in (-1, 1):
        x = np.linspace(x0, x1, n[0]) if s < 0 else np.linspace(x1, x0, n[0])
        X, W = np.meshgrid(x, np.linspace(z0, z1, n[1]), indexing="ij")
        q = np.stack([X, 0 * X + s, W], -1)
        P = np.stack([X, s * (y + 0.0045 * fbm(q, 2.2, 3, 21)), W], -1)
        k = look + (s > 0)
        u0, v0 = parts[k % len(parts)]
        across = (X - x0) if (k // len(parts)) % 2 == 0 else (x1 - X)             # half of the panels show it the other way round
        uv = np.stack([u0 + across * 0.215, v0 + (W - z0) * 0.19], -1)
        ribbon(a, P, "KeepPlaster", tone=np.clip(tone + rng(a.name, key, s).uniform(-0.05, 0.05) + 0.10 * fbm(q, 1.3, 3, 22), 0.05, 1), uv=uv)
        faces.append(P)
    front, back = faces[0], faces[1][::-1]               # its ends are in the posts, its rims behind wood
    ribbon(a, np.stack([front[-1], back[-1]]), "KeepPlaster", tone=0.2)
    ribbon(a, np.stack([back[0], front[0]]), "KeepPlaster", tone=0.2)
    ribbon(a, np.stack([front[:, -1], back[:, -1]], 1), "KeepPlaster", tone=0.2)
    ribbon(a, np.stack([back[:, 0], front[:, 0]], 1), "KeepPlaster", tone=0.2)


def wall_plaster(a):
    """Boards to the hip, clay plaster above: a pale wall in front of which a man can be seen."""
    crisp(a, 30)
    before = len(a.V)
    for k, (x0, x1) in enumerate(((0.10, 1.0), (1.0, 1.90))):
        _plaster(a, x0, x1, 0.90, LINTEL + 0.02, ("plaster", k), n=(6, 10), look=(0, 3)[k])
    soot(a, before, 1.6, 3.1, 0.40)
    grease(a, before, 1.0, 0.22, 0.62)
    before = len(a.V)
    _boards(a, 0.10, 1.90, 0.09, 0.90, "low")
    timber(a, (0.11, 0, 0.93), (1.89, 0, 0.93), 0.085, 0.07, "KeepWood", "rail", bevel=0.008, wear=0.002, bow=0.0, seg=0.4, tone=0.45)
    timber(a, (1.0, 0, 0.96), (1.0, 0, LINTEL + 0.01), 0.075, 0.075, "KeepWood", "stud", up=(0, 1, 0), bevel=0.008, wear=0.002, bow=0.0, seg=0.4, tone=0.45)
    _sill(a)
    a.ground_dirt(0.22, 0.45)
    a.ucx_box((1.0, 0, LINTEL / 2), (1.80, 0.10, LINTEL))


def header(bays, looks):
    def build(a):
        """What closes the wall above doors and boards: lintel with its two grooves, a strip of plaster black with soot, and the beam that ties the posts. From 2.4 to 3.6 m; its pivot is on the floor, as that of a wall."""
        crisp(a, 30)
        x1 = 2.0 * bays
        before = len(a.V)
        for k in range(2 * bays):
            _plaster(a, k + (0.10 if k == 0 else 0.0), k + (0.90 if k == 2 * bays - 1 else 1.0), 2.53, 3.43, ("small", k), 0.024, (6, 7), 0.46, looks[k])
        soot(a, before, 2.3, 3.5, 0.22)
        for y in (-0.045, 0.0, 0.045):                   # three lips and two grooves for the doors
            timber(a, (0.11, y, LINTEL + 0.022), (x1 - 0.11, y, LINTEL + 0.022), 0.020, 0.044, "KeepWood", ("lip", y), bevel=0.003, wear=0.001, bow=0.0, seg=0.9, tone=0.42)
        timber(a, (0.11, 0, LINTEL + 0.095), (x1 - 0.11, 0, LINTEL + 0.095), 0.125, 0.11, "KeepWood", "lintel", bevel=0.008, wear=0.002, bow=0.0, seg=0.4, tone=0.42)
        for k in range(2 * bays - 1):
            wide = 0.075 if k % 2 == 0 else 0.13         # the strut over the middle of a door of four leaves carries more
            timber(a, (1.0 + k, 0, 2.54), (1.0 + k, 0, 3.43), wide, wide * 0.6 + 0.032, "KeepWood", ("strut", k), up=(0, 1, 0), bevel=0.008, wear=0.002, bow=0.0, seg=0.4, tone=0.32)
        timber(a, (0.11, 0, 3.505), (x1 - 0.11, 0, 3.505), 0.15, 0.19, "KeepWood", "tie", bevel=0.012, wear=0.003, bow=0.0, seg=0.35, tone=0.28)
        a.ucx_box((x1 / 2, 0, (LINTEL + POST) / 2), (x1 - 0.20, 0.14, POST - LINTEL))
    return build


def opening(a):
    """A way through, 4 m from post to post with 3 m clear: jambs, boards beside them, a sill worn hollow by feet. The long header goes above it."""
    crisp(a, 30)
    for s, x in ((-1, 0.43), (1, 3.57)):
        timber(a, (x, 0, -0.02), (x, 0, LINTEL + 0.01), 0.14, 0.15, "KeepWood", ("jamb", s), up=(0, 1, 0), bevel=0.012, wear=0.003, bow=0.0, seg=0.25, tone=0.5)
        x0, x1 = (0.10, 0.38) if s < 0 else (3.62, 3.90)
        _boards(a, x0, x1, 0.06, LINTEL + 0.02, ("side", s))
        timber(a, (x0 + 0.02, 0, 0.03), (x1 - 0.02, 0, 0.03), 0.12, 0.12, "KeepWood", ("foot", s), bevel=0.008, wear=0.002, bow=0.0, tone=0.42)
    grease(a, 0, 1.15, 0.42, 0.50)
    x = np.linspace(0.50, 3.50, 15)
    n = 7
    y = np.array([-0.095, -0.088, -0.05, 0.0, 0.05, 0.088, 0.095])
    X, Y = np.meshgrid(x, y, indexing="ij")
    top = np.where(np.abs(Y) > 0.09, -0.03, 0.012 - 0.007 * np.exp(-((X - 2.0) / 0.9) ** 2) * (np.abs(Y) < 0.08))
    uv = grain_uv("KeepFloor", X, Y * 0.8, (a.name, "sill"))
    ribbon(a, np.stack([X, Y, top], -1), "KeepFloor", tone=np.clip(0.55 + 0.1 * noise(np.stack([X, Y, 0 * X], -1), 2.0, 3), 0, 1), uv=uv)
    soot(a, 0, 1.6, 3.0, 0.55)
    a.ground_dirt(0.18, 0.4)
    for x0, x1 in ((0.10, 0.50), (3.50, 3.90)):
        a.ucx_box(((x0 + x1) / 2, 0, LINTEL / 2), (x1 - x0, 0.15, LINTEL))


def window(shutter):
    return lambda a: _window(a, shutter)


def _window(a, shutter):
    """A window of a keep: seven upright bars as thick as a wrist between wide boards, and outside a wooden shutter that is pushed up with a stick. Moonlight falls through it.
    The shutter reaches 1.1 m out at the height of a head and stops nobody: only where nobody walks. Without it: for galleries."""
    crisp(a, 30)
    z0, z1, x0, x1 = 0.86, 1.98, 0.30, 1.70
    _boards(a, 0.10, 1.90, 0.09, z0 - 0.05, "low")
    _boards(a, 0.10, 1.90, z1 + 0.05, LINTEL + 0.02, "high")
    for s, (p, q) in enumerate(((0.10, x0 - 0.04), (x1 + 0.04, 1.90))):
        _boards(a, p, q, z0 - 0.05, z1 + 0.05, ("side", s))
    soot(a, 0, 1.6, 3.0, 0.55)
    grease(a, 0, 1.0, 0.30, 0.72)
    for z in (z0 - 0.01, z1 + 0.01):
        timber(a, (x0 - 0.07, 0, z), (x1 + 0.07, 0, z), 0.17, 0.09, "KeepWood", ("frame", z), bevel=0.008, wear=0.002, bow=0.0, seg=0.4, tone=0.45)
    for x in (x0 - 0.02, x1 + 0.02):
        timber(a, (x, 0, z0 + 0.03), (x, 0, z1 - 0.03), 0.075, 0.15, "KeepWood", ("frame", x), up=(0, 1, 0), bevel=0.008, wear=0.002, bow=0.0, seg=0.4, tone=0.45)
    for k in range(7):
        x = x0 + 0.02 + (x1 - x0 - 0.04) * (k + 0.5) / 7
        timber(a, (x, 0, z0 + 0.025), (x, 0, z1 - 0.025), 0.072, 0.088, "KeepWood", ("bar", k), up=(0, 1, 0), bevel=0.010, wear=0.003, bow=0.001, seg=0.3, tone=rng(a.name, k).uniform(0.40, 0.62))
    _sill(a)
    if shutter:
        _shutter(a, x0, x1, z0, z1)
    a.ground_dirt(0.22, 0.45)
    a.ucx_box((1.0, 0, LINTEL / 2), (1.80, 0.12, LINTEL))


def _shutter(a, x0, x1, z0, z1):
    hinge, lift = np.array([0.0, -0.105, z1 + 0.07]), math.radians(62)
    down = np.array([0, -math.sin(lift), -math.cos(lift)])
    face = np.array([0, -math.cos(lift), math.sin(lift)])
    for k in range(5):                                   # the shutter
        x = x0 - 0.06 + (x1 - x0 + 0.12) * (k + 0.5) / 5
        p = hinge + [x, 0, 0]
        timber(a, p + down * 0.01, p + down * 1.20, (x1 - x0 + 0.12) / 5 - 0.004, 0.024, "KeepBoard", ("shutter", k), up=face, bevel=0.003, wear=0.002, bow=0.0, seg=0.4, tone=rng(a.name, "s", k).uniform(0.4, 0.7))
    for l in (0.12, 1.06):
        p = hinge + down * l - face * 0.028
        timber(a, p + [x0 - 0.05, 0, 0], p + [x1 + 0.05, 0, 0], 0.05, 0.032, "KeepWood", ("ledge", l), up=face, bevel=0.004, wear=0.002, bow=0.0, seg=0.5, tone=0.45)
    tip = hinge + down * 1.05 - face * 0.05
    log(a, (1.45, -0.075, z0 + 0.02), tip + [1.45, 0, 0], 0.014, 0.012, "KeepWoodOld", "stick", sides=(7, 5, 4), bow=0.004)
    timber(a, hinge + [x0 - 0.12, 0.02, 0.035], hinge + [x1 + 0.12, 0.02, 0.035], 0.10, 0.05, "KeepWood", "hinge", bevel=0.006, wear=0.002, bow=0.0, seg=0.5, tone=0.4)


# Sliding doors ----------------------------------------------------------------------------------------------------------------------
def _pull(a, x, y, z, out, key):
    """The finger hole of a sliding door: a bronze dish with a rim."""
    before = len(a.V)
    lathe(a, [(0.0350, -0.0040), (0.0345, 0.0030), (0.0305, 0.0048), (0.0270, 0.0022), (0.0230, -0.0004), (0.0010, -0.0008)], "KeepBronze", (0, 0, 0), (16, 8, 6), tone=0.5, caps=(True, True))
    turn = np.array([[1, 0, 0], [0, 0, -1.0], [0, 1.0, 0]]) if out < 0 else np.array([[-1.0, 0, 0], [0, 0, 1.0], [0, 1.0, 0]])
    moved(a, before, turn, (x, y, z))


def _leaf(a, x0, x1, y, key, front, back, pull, frame_mat="KeepLacquer"):
    """One sliding door of paper on a wooden lattice, 3 cm thick, in a thin frame. front/back: (material, rectangle of its texture)."""
    H, f, d = LINTEL + 0.012, 0.034, 0.028
    for x, k in ((x0 + f / 2, 0), (x1 - f / 2, 1)):
        timber(a, (x, y, 0.014), (x, y, H), f, d, frame_mat, (key, "stile", k), up=(0, 1, 0), bevel=0.005, wear=0.0008, bow=0.0, seg=0.8, tone=0.5)
    for z, k in ((0.014 + 0.022, 0), (H - 0.028, 1)):
        timber(a, (x0 + f, y, z), (x1 - f, y, z), d - 0.004, 0.044, frame_mat, (key, "rail", k), bevel=0.004, wear=0.0008, bow=0.0, seg=0.8, tone=0.5)
    bottom, top = 0.050, H - 0.046
    for s, (mat, rect) in ((-1, front), (1, back)):
        px = pull if s < 0 else pull
        def tone(u, v, s=s):
            x = x0 + f + (x1 - x0 - 2 * f) * (u if s < 0 else 1 - u)
            z = bottom + (top - bottom) * v
            q = np.stack([x, 0 * x + s, z], -1)
            hand = np.exp(-(((x - px) / 0.13) ** 2 + ((z - 1.00) / 0.20) ** 2))
            return np.clip((0.62 + 0.05 * fbm(q, 1.2, 3, 31)) * (1 - 0.40 * hand * (0.8 + 0.4 * noise(q, 6.0, 5))) * (1 - 0.22 * smoothstep(0.30, 0.02, z)) * (1 - 0.28 * smoothstep(1.7, 2.6, z)), 0.05, 1)
        right = np.array([x1 - x0 - 2 * f, 0, 0]) * (1 if s < 0 else -1)
        corner = (x0 + f if s < 0 else x1 - f, y + s * 0.0105, bottom)
        grid(a, corner, right, (0, 0, top - bottom), 9, 18, rect, mat, tone, bend=lambda u, v, s=s: np.stack([0 * u, s * 0.0016 * noise(np.stack([u * 4, v * 9, 0 * u + s], -1), 1.0, 6), 0 * u], -1))
        _pull(a, px, y + s * 0.0125, 1.00, s, (key, s))


def _track(a, x0, x1, key="track"):
    timber(a, (x0, 0, -0.018), (x1, 0, -0.018), 0.125, 0.060, "KeepFloor", key, bevel=0.005, wear=0.001, bow=0.0, seg=0.5, tone=0.5)


def _plain(x):
    """A piece of plain washi for a door; every leaf gets another one."""
    return (0.02 + 0.37 * (x % 2), 0.02, 0.37 + 0.37 * (x % 2), 0.98)


def fusuma_plain(a):
    """Two sliding doors of plain paper, closed: 2 m from post to post. Grey where hands took hold of them."""
    crisp(a, 34)
    _track(a, 0.11, 1.89)
    _leaf(a, 0.115, 1.020, -0.0225, "left", ("KeepWashi", _plain(0)), ("KeepWashi", _plain(1)), 0.205)
    _leaf(a, 0.980, 1.885, 0.0225, "right", ("KeepWashi", _plain(1)), ("KeepWashi", _plain(0)), 1.795)
    a.ucx_box((1.0, 0, LINTEL / 2), (1.80, 0.09, LINTEL))


def fusuma_painted(a):
    """Four sliding doors with one faded ink painting across them (front, -Y): hills, pines and reeds under the moon. 4 m from post to post; the back is plain."""
    crisp(a, 34)
    _track(a, 0.11, 3.89)
    edges = [0.115, 1.075, 2.0, 2.925, 3.885]
    low = 1 - SCREEN_HIGH / 2048
    for k in range(4):
        x0, x1 = edges[k] - (0.02 if k in (1, 3) else 0), edges[k + 1] + (0.02 if k in (0, 2) else 0)
        x0, x1 = (max(x0, 2.0), x1) if k == 2 else (x0, min(x1, 2.0)) if k == 1 else (x0, x1)
        y = 0.0225 if k in (0, 3) else -0.0225          # the two in the middle run in front
        u = lambda x: (x - 0.115) / 3.77
        pull = {0: x0 + 0.09, 1: x1 - 0.08, 2: x0 + 0.08, 3: x1 - 0.09}[k]
        _leaf(a, x0, x1, y, ("leaf", k), ("KeepScreen", (u(x0) + 0.004, low + 0.002, u(x1) - 0.004, 0.998)), ("KeepWashi", _plain(k)), pull)
    a.ucx_box((2.0, 0, LINTEL / 2), (3.80, 0.09, LINTEL))


PANEL, SCREEN, FOLD = 0.62, 1.72, math.radians(23)          # a folding screen: breadth of a panel, height, how far each one is turned


def folding_screen(a):
    """Six panels with one painting across them, ink on leaves of gold, standing in folds. It keeps the draught off and the eyes of others; a sword goes through it. Its back is paper."""
    crisp(a, 34)
    g = rng("keep", "folding screen")
    dx, dy = PANEL * math.cos(FOLD), PANEL * math.sin(FOLD)
    first, last = 1 - 1128 / 2048, 1 - 143 / 2048                                    # the part of the painting that shows the pines, the hills and the moon
    f, hem, foot = 0.020, 0.040, 0.012
    for k in range(6):
        lean = 1 if k % 2 == 0 else -1
        p = np.array([(k - 3) * dx, -lean * dy / 2, 0.0])
        e, up = np.array([math.cos(FOLD), lean * math.sin(FOLD), 0.0]), np.array([0, 0, 1.0])
        n = np.cross(e, up)                                                          # towards the one who looks at the painting
        at = lambda s, z, out=0.0: p + e * s + up * z + n * out
        gap = 0.0025
        for s in (gap + f / 2, PANEL - gap - f / 2):
            timber(a, at(s, foot), at(s, SCREEN), f, 0.022, "KeepLacquer", (k, "stile", s), up=n, bevel=0.003, wear=0.0006, bow=0.0, seg=0.9, tone=0.5)
        for z in (foot + f / 2, SCREEN - f / 2):
            timber(a, at(gap + f, z), at(PANEL - gap - f, z), 0.020, f, "KeepLacquer", (k, "rail", z), up=up, bevel=0.003, wear=0.0006, bow=0.0, seg=0.9, tone=0.5)
        s0, s1, z0, z1 = gap + f - 0.002, PANEL - gap - f + 0.002, foot + f - 0.002, SCREEN - f + 0.002
        wide, high = s1 - s0, z1 - z0
        grid(a, at(s1, z0, -0.006), -e * wide, up * high, 3, 8, _plain(k), "KeepWashi", tone=lambda u, v: np.clip(0.46 - 0.16 * smoothstep(0.25, 0.0, v), 0, 1))
        for q0, q1, y0, y1 in ((s0, s1, z0, z0 + hem + 0.008), (s0, s1, z1 - hem - 0.008, z1), (s0, s0 + hem + 0.008, z0 + hem, z1 - hem), (s1 - hem - 0.008, s1, z0 + hem, z1 - hem)):          # a hem of silk round the painting, and a little under it
            grid(a, at(q0, y0, 0.0065), e * (q1 - q0), up * (y1 - y0), 1, 1, (0.1 * k, 0.0, 0.1 * k + (q1 - q0) / 0.45, (y1 - y0) / 0.45), "KeepSilk", tone=0.55)
        # Gold is beaten into leaves of a hand's breadth; each has its own shade, and one sees where they meet.
        a0, a1, b0, b1, nx, ny = s0 + hem, s1 - hem, z0 + hem, z1 - hem, 5, 15
        u = lambda s: 0.004 + 0.992 * (k + s / PANEL) / 6
        v = lambda z: first + (last - first) * z / SCREEN
        for i in range(nx):
            for j in range(ny):
                q0, q1 = a0 + (a1 - a0) * i / nx, a0 + (a1 - a0) * (i + 1) / nx
                y0, y1 = b0 + (b1 - b0) * j / ny, b0 + (b1 - b0) * (j + 1) / ny
                own = 0.60 + g.normal(0, 0.055)
                worn = lambda uu, vv: np.clip(own * (1 - 0.30 * smoothstep(0.42, 0.05, y0 + (y1 - y0) * vv)) * (1 - 0.10 * np.exp(-((y0 - 0.95) / 0.25) ** 2) * (i in (0, nx - 1))), 0.05, 1)
                grid(a, at(q0, y0, 0.0080), e * (q1 - q0), up * (y1 - y0), 1, 1, (u(q0), v(y0), u(q1), v(y1)), "KeepScreenGold", tone=worn)
        for s, sign in ((gap, 1), (PANEL - gap, -1)):                                # plates of bronze on its corners
            for z, rise in ((foot, 1), (SCREEN, -1)):
                for wide_, high_ in ((0.055, f), (f, 0.055)):
                    q, y = min(s, s + sign * wide_), min(z, z + rise * high_)
                    grid(a, at(q, y, 0.0122), e * wide_, up * high_, 1, 1, (0.2, 0.2, 0.24, 0.24), "KeepBronze", tone=0.55)
        a.ucx_hull([at(s, z, out) for s in (0.0, PANEL) for z in (0.0, SCREEN) for out in (-0.016, 0.016)])


def _shoji(lit):
    def build(a):
        """Two sliding windows of thin paper on a lattice, a board at their foot. A lamp stands behind them."""
        crisp(a, 34)
        _track(a, 0.11, 1.89)
        paper = "KeepShoji" if lit else "KeepShojiDark"
        for n, (x0, x1, y) in enumerate(((0.115, 1.020, -0.0225), (0.980, 1.885, 0.0225))):
            H, f, d = LINTEL + 0.012, 0.036, 0.030
            for x in (x0 + f / 2, x1 - f / 2):
                timber(a, (x, y, 0.014), (x, y, H), f, d, "KeepBox", (n, "stile", x), up=(0, 1, 0), bevel=0.004, wear=0.0008, bow=0.0, seg=0.8, tone=0.42)
            for z, h in ((0.040, 0.05), (0.50, 0.045), (H - 0.028, 0.045)):
                timber(a, (x0 + f, y, z), (x1 - f, y, z), d - 0.004, h, "KeepBox", (n, "rail", z), bevel=0.004, wear=0.0008, bow=0.0, seg=0.8, tone=0.42)
            timber(a, (x0 + f - 0.005, y, 0.27), (x1 - f + 0.005, y, 0.27), 0.012, 0.42, "KeepWood", (n, "board"), bevel=0.002, wear=0.0005, bow=0.0, seg=0.8, tone=0.55)
            z0, z1 = 0.52, H - 0.05
            for k in range(1, 4):
                x = x0 + f + (x1 - x0 - 2 * f) * k / 4
                timber(a, (x, y - 0.005, z0), (x, y - 0.005, z1), 0.011, 0.018, "KeepBox", (n, "bar", k), up=(0, 1, 0), bevel=0.002, wear=0.0003, bow=0.0, seg=3.0, tone=0.42)
            for k in range(1, 9):
                z = z0 + (z1 - z0) * k / 9
                timber(a, (x0 + f, y - 0.005, z), (x1 - f, y - 0.005, z), 0.018, 0.011, "KeepBox", (n, "cross", k), bevel=0.002, wear=0.0003, bow=0.0, seg=3.0, tone=0.42)
            half = 0.5 + 0.25 * n
            grid(a, (x0 + f, y + 0.006, z0), (x1 - x0 - 2 * f, 0, 0), (0, 0, z1 - z0), 8, 12, (half + 0.004, 0.02, half + 0.246, 0.98), paper, tone=lambda u, v: 0.5 + 0.10 * fbm(np.stack([u * 3, v * 5, 0 * u + n], -1), 1.0, 2, 3))
        a.ucx_box((1.0, 0, LINTEL / 2), (1.80, 0.09, LINTEL))
    build.__doc__ = "Two sliding windows of thin paper on a lattice, with a board at their foot, %s." % ("lit from behind" if lit else "without a light behind them")
    return build


# Floors: the upper face is at 0 --------------------------------------------------------------------------------------------------
def floor(variant):
    def build(a):
        """Wide planks, dark and polished by feet: 4 m along X, 2 m along Y. Their upper face lies at 0."""
        crisp(a, 30)
        g = rng(a.name, "planks")
        cuts = np.cumsum(g.uniform(0.8, 1.25, 7))
        cuts = np.r_[0, cuts] / cuts[-1] * 2.0 - 1.0
        for k in range(7):
            w, y = cuts[k + 1] - cuts[k], (cuts[k] + cuts[k + 1]) / 2
            joints = [-2.0, 2.0] if (k + variant) % 3 else [-2.0, g.uniform(-0.9, 0.9), 2.0]
            for x0, x1 in zip(joints[:-1], joints[1:]):
                x = np.r_[x0, np.linspace(x0 + 0.004, x1 - 0.004, max(3, int((x1 - x0) / 0.33))), x1]          # ends meet flush: the light of a lamp makes a bright line of every slope and gap there
                e = w / 2 - 0.0022
                v = np.array([-e, -e, -e + 0.006, -e * 0.45, e * 0.45, e - 0.006, e, e])
                drop = np.array([-0.035, -0.0045, 0, 0, 0, 0, -0.0045, -0.035])
                X, V = np.meshgrid(x, v, indexing="ij")
                q = np.stack([X, V + y, 0 * X], -1)
                top = drop + (np.abs(V) < e - 0.003) * (0.0008 * noise(q, 3.0, 4) - 0.0009 * np.exp(-((V / e) ** 2)) - 0.0004)
                top[[0, 1, -2, -1], 2:-2] = -0.0006
                _, half, tile, _, _ = lime.strip_of("KeepFloor", (a.name, k, x0))
                fit = min(1.0, 0.99 * half * tile / (w / 2 + 0.035))
                across = np.cumsum(np.r_[0, np.hypot(np.diff(v), np.diff(drop))]) - (e + 0.03)
                uv = grain_uv("KeepFloor", X, across[None] * fit, (a.name, k, x0))
                base = g.uniform(0.34, 0.66)
                tone = np.where(np.abs(V) > e - 0.002, 0.10, base + 0.10 * noise(q, 1.2, 6))
                tone[[0, -1]] = 0.08
                ribbon(a, np.stack([X, V + y, top], -1), "KeepFloor", tone=np.clip(tone, 0.02, 1), uv=uv)
                for x_end, flip in ((x0, True), (x1, False)):
                    ribbon(a, np.array([[(x_end, y + s * e, z) for z in (-0.035, -0.0045)] for s in (-1, 1)]), "KeepFloor", tone=0.08, flip=flip)
        a.add(np.array([(-2, -1, -0.034), (2, -1, -0.034), (2, 1, -0.034), (-2, 1, -0.034)]), [(0, 1, 2, 3)], np.array([(0, 0), (0.1, 0), (0.1, 0.1), (0, 0.1)]), "KeepWood", tone=0.0)
        a.ucx_box((0, 0, -0.05), (4.0, 2.0, 0.10))
    return build


def tatami(variant):
    def build(a):
        """One straw mat with a rush cover and plain dark hems, 2 x 1 m along X, 5.5 cm thick. Its upper face lies at 0; trodden, and yellow from the sun."""
        crisp(a, 34)
        g = rng(a.name)
        hem, e = 0.034, 0.002
        x = np.linspace(-1 + e, 1 - e, 17)
        X, Y = np.meshgrid(x, np.linspace(-0.5 + hem, 0.5 - hem, 8), indexing="ij")
        q = np.stack([X, Y, 0 * X + 7 * variant], -1)
        top = 0.0010 * noise(q, 1.8, 3) - 0.0012
        worn = smoothstep(-0.1, 0.8, fbm(q, 0.9, 3, 14))
        tone = 0.56 - 0.13 * worn + 0.05 * noise(q, 3.0, 9)
        shift = g.random(2)
        uv = np.stack([Y, X], -1) / hata_mesh.TILES["KeepTatami"] + shift           # rushes lie across the mat
        ribbon(a, np.stack([X, Y, top], -1), "KeepTatami", tone=np.clip(tone, 0.05, 1), uv=uv)
        for s in (-1, 1):                                    # hems of dark hemp, a hair higher than the rush, down over the edge
            v = np.array([0.5 - hem - 0.001, 0.5 - hem + 0.0015, 0.5 - 0.004, 0.5 - e, 0.5 - e])
            d = np.array([-0.0015, 0.0004, 0.0002, -0.003, -0.055])
            P = np.stack([np.repeat(x[:, None], 5, 1), np.repeat((s * v)[None], 17, 0), np.repeat(d[None], 17, 0) + 0.0005 * noise(np.stack([np.repeat(x[:, None], 5, 1) * 3, 0 * np.repeat(x[:, None], 5, 1) + s, 0 * np.repeat(x[:, None], 5, 1)], -1), 1.0, 2)], -1)
            ribbon(a, P, "KeepHem", tone=np.clip(0.5 + 0.16 * noise(P, 2.4, 6), 0, 1), flip=s < 0)
            ribbon(a, np.array([[(s * (1 - e), y, z) for z in (-0.055, -0.0012)] for y in np.linspace(-0.5, 0.5, 4)]), "KeepTatami", tone=0.32, flip=s < 0)
        a.add(np.array([(-1, -0.5, -0.054), (1, -0.5, -0.054), (1, 0.5, -0.054), (-1, 0.5, -0.054)]), [(0, 1, 2, 3)], np.array([(0, 0), (1, 0), (1, 1), (0, 1)]) * 0.5, "KeepTatami", tone=0.1)
        a.ucx_box((0, 0, -0.03), (2.0, 1.0, 0.06))
    return build


# Shelves full of registers ----------------------------------------------------------------------------------------------------------
SHELF_L, SHELF_D, SHELF_H = 1.90, 0.56, 1.65
LEVELS = (0.10, 0.49, 0.88, 1.27)


def _slips(a, count, y, key):
    """Paper slips with a name that hang from the piles, so that a clerk finds the year."""
    g = rng(a.name, "slips", key)
    for k in range(count):
        x, z = g.uniform(-0.84, 0.84), LEVELS[int(g.integers(4))] + g.uniform(0.10, 0.20)
        w, l = 0.030, g.uniform(0.10, 0.17)
        u0, v0, u1, v1 = patch("cover%d" % int(g.choice([0, 2, 3, 5, 7])))
        rect = (u0 + (u1 - u0) * 0.115, v0 + (v1 - v0) * 0.36, u0 + (u1 - u0) * 0.27, v0 + (v1 - v0) * 0.94)
        s = np.sign(y)
        grid(a, (x, y + s * 0.004, z - l), (w * -s, 0, 0), (0, 0, l), 1, 3, rect, "KeepSheet", 0.62, bend=lambda u, v: np.stack([0 * u, s * 0.018 * (1 - v) ** 2, 0 * u], -1))


def _shelf_frame(a, key=0):
    for x in (-SHELF_L / 2 + 0.027, 0.0, SHELF_L / 2 - 0.027):
        for y in (-SHELF_D / 2 + 0.027, SHELF_D / 2 - 0.027):
            timber(a, (x, y, 0.0), (x, y, SHELF_H - 0.02), 0.052, 0.052, "KeepWood", ("post", x, y), up=(0, 1, 0), bevel=0.006, wear=0.002, bow=0.001, seg=0.4, tone=0.5)
        for z in LEVELS:
            timber(a, (x, -SHELF_D / 2 + 0.05, z - 0.028), (x, SHELF_D / 2 - 0.05, z - 0.028), 0.036, 0.040, "KeepWood", ("bearer", x, z), bevel=0.004, wear=0.001, bow=0.0, seg=0.6, tone=0.4)
    for z in LEVELS + (SHELF_H - 0.012,):
        for y in (-1, 1):
            timber(a, (-SHELF_L / 2 + 0.004, y * SHELF_D / 4, z), (SHELF_L / 2 - 0.004, y * SHELF_D / 4, z), SHELF_D / 2 - 0.012, 0.022, "KeepBoard", ("board", z, y), bevel=0.004, wear=0.002, bow=0.0, seg=0.45, tone=rng(a.name, z, y).uniform(0.4, 0.7))


def shelf(a):
    """An open shelf as high as a man, 1.9 m along X: four boards bent under registers, readable from both sides. Whole it is cover for one man; shots break it (SM_RoomKeepShelfBroken_A)."""
    crisp(a, 34)
    _shelf_frame(a)
    g = rng(a.name, "fill")
    for n, z in enumerate(LEVELS):
        for s in (-1, 1):
            for bay in (0, 1):
                for k in range(4):
                    if g.random() < 0.05:
                        continue
                    x = -SHELF_L / 2 + 0.055 + bay * (SHELF_L / 2 - 0.027) + 0.105 + 0.2165 * k
                    pile(a, x, s * 0.136, z + 0.0115, 0.0 if s < 0 else math.pi, int(g.integers(6, 13)), (n, s, bay, k), (0.196, 0.262), 0.022, z + g.uniform(0.20, 0.325))
    top = SHELF_H
    pile(a, -0.62, -0.02, top, 0.12, 5, "top0", (0.20, 0.27), 0.08)
    pile(a, -0.33, 0.04, top, 1.45, 3, "top1", (0.20, 0.27), 0.10)
    pile(a, 0.52, 0.0, top, -0.2, 4, "top2", (0.21, 0.28), 0.14)
    _slips(a, 5, -SHELF_D / 2, "front")
    _slips(a, 4, SHELF_D / 2, "back")
    a.ground_dirt(0.14, 0.4)
    a.ucx_box((0, 0, SHELF_H / 2), (SHELF_L, SHELF_D, SHELF_H))


def _box(a, x, y, z, yaw, w, d, h, key, mat="KeepBox", cord=True):
    """A lidded box for letters."""
    M = turned(yaw)
    o = np.array([x, y, z])
    at = lambda *p: np.asarray(p, float) @ M.T + o
    tone = rng(a.name, key).uniform(0.35, 0.65)
    timber(a, at(-w / 2, 0, h * 0.40), at(w / 2, 0, h * 0.40), d, h * 0.80, mat, (key, "body"), bevel=0.004, wear=0.0008, bow=0.0, seg=0.8, tone=tone)
    timber(a, at(-w / 2 - 0.005, 0, h * 0.89), at(w / 2 + 0.005, 0, h * 0.89), d + 0.010, h * 0.22, mat, (key, "lid"), bevel=0.005, wear=0.0008, bow=0.0, seg=0.8, tone=tone + 0.08)
    if cord:
        cord_round(a, M, o, w + 0.010, d + 0.010, h, (key, "cord"), 0.0035, "CordIndigo" if tone > 0.5 else "Rope", True)


def _letters(a, x0, x1, y0, y1, z, high, key):
    """Rolled letters in a heap like firewood; their ends look out."""
    g = rng(a.name, key, "letters")
    r, row = 0.021, 0
    while z + (2 * row + 1) * r * 0.9 + r < z + high:
        x = x0 + r * (1 + row % 2)
        while x < x1 - r:
            q = r * g.uniform(0.80, 1.02)
            if g.random() > 0.07 * row:
                c = z + r + row * r * 1.74
                scroll_end(a, (x, y0 + g.uniform(0, 0.05), c), (x + g.normal(0, 0.004), y1 - g.uniform(0, 0.05), c), q, (key, row, x), g.uniform(0.34, 0.62))
            x += 2.02 * r
        row += 1


def cabinet(a):
    """The other form: a cabinet of planks with a back, for what is no register: long lists, letters in rolls, boxes under cords. Same size, front to -Y."""
    crisp(a, 34)
    L, D, H = SHELF_L, SHELF_D, SHELF_H
    levels = (0.09, 0.60, 1.13)
    for x in (-L / 2 + 0.016, 0.0, L / 2 - 0.016):
        for y in (-1, 1):
            timber(a, (x, y * D / 4, 0.0), (x, y * D / 4, H - 0.02), 0.032, D / 2 - 0.003, "KeepWood", ("side", x, y), up=(0, 1, 0), bevel=0.004, wear=0.002, bow=0.0, seg=0.45, tone=rng(a.name, x, y).uniform(0.4, 0.6))
    for z in levels + (H - 0.014,):
        for y in (-1, 1):
            timber(a, (-L / 2 - (0.03 if z > 1.2 else -0.03), y * D / 4, z), (L / 2 + (0.03 if z > 1.2 else -0.03), y * D / 4, z), D / 2 - 0.003, 0.028, "KeepWood", ("shelf", z, y), bevel=0.004, wear=0.002, bow=0.0, seg=0.45, tone=rng(a.name, z, y).uniform(0.4, 0.62))
    for k in range(7):                                   # the back
        z0, z1 = 0.03 + (H - 0.06) * k / 7, 0.03 + (H - 0.06) * (k + 1) / 7
        timber(a, (-L / 2 + 0.03, D / 2 - 0.018, (z0 + z1) / 2), (L / 2 - 0.03, D / 2 - 0.018, (z0 + z1) / 2), 0.018, z1 - z0 - 0.002, "KeepBoard", ("back", k), bevel=0.003, wear=0.002, bow=0.0, seg=0.5, tone=rng(a.name, "b", k).uniform(0.3, 0.55))
    for y, h in ((-D / 2 + 0.012, 0.05),):
        timber(a, (-L / 2 + 0.03, y, 0.045), (L / 2 - 0.03, y, 0.045), 0.022, 0.075, "KeepWood", "plinth", bevel=0.004, wear=0.002, bow=0.0, tone=0.42)
    t = 0.0142
    _box(a, -0.70, -0.04, levels[0] + t, 0.02, 0.40, 0.32, 0.26, "b0")
    _box(a, -0.70, -0.05, levels[0] + t + 0.265, -0.03, 0.36, 0.28, 0.15, "b1", "KeepLacquer")
    _box(a, -0.25, -0.03, levels[0] + t, -0.02, 0.40, 0.34, 0.34, "b2")
    for k in range(3):
        pile(a, 0.24 + 0.27 * k, -0.02, levels[0] + t, 0.0 if k != 1 else math.pi, 9, ("long", k), (0.17, 0.42), 0.03, levels[1] - 0.05, long=True)
    _letters(a, -L / 2 + 0.04, -0.02, -0.25, 0.20, levels[1] + t, 0.36, "roll")
    _box(a, 0.27, -0.04, levels[1] + t, 0.03, 0.42, 0.30, 0.20, "b3", "KeepLacquer")
    _box(a, 0.26, -0.04, levels[1] + t + 0.205, -0.04, 0.38, 0.28, 0.17, "b4")
    for k in range(2):
        pile(a, 0.62 + 0.21 * k, -0.08, levels[1] + t, 0.0, 11, ("mid", k), (0.195, 0.262), 0.025, levels[2] - 0.12)
    for k in range(4):
        pile(a, -0.80 + 0.215 * k, -0.08, levels[2] + t, 0.0, 12, ("up", k), (0.195, 0.262), 0.025, levels[2] + (0.42, 0.33, 0.44, 0.20)[k])
    _letters(a, 0.03, 0.48, -0.24, 0.20, levels[2] + t, 0.28, "roll2")
    _box(a, 0.70, -0.03, levels[2] + t, 0.0, 0.38, 0.32, 0.30, "b5")
    pile(a, 0.62, -0.03, H, 0.10, 4, "top", (0.17, 0.42), 0.06, long=True)
    _box(a, -0.55, 0.0, H, 0.12, 0.44, 0.30, 0.16, "b6")
    _slips(a, 4, -D / 2, "front")
    a.ground_dirt(0.14, 0.4)
    a.ucx_box((0, 0, H / 2), (L, D, H))


def _plank_down(a, ground, x, y, yaw, l, w, t, mat, key):
    """A broken board that comes to rest on what lies there."""
    M, o = ground.lay(x, y, yaw, l, w, t, 0.32)
    p0, p1 = np.array([-l / 2, 0, t / 2]) @ M.T + o, np.array([l / 2, 0, t / 2]) @ M.T + o
    timber(a, p0, p1, w, t, mat, key, up=M[:, 2], bevel=min(0.004, t * 0.25), wear=0.002, bow=0.0, seg=0.3, tone=rng(a.name, key).uniform(0.4, 0.7))
    for p, s in ((p0, -1), (p1, 1)):
        broken_end(a, p, s * M[:, 0], M[:, 1], w, t, (key, s), (9, 2), rng(a.name, key, s).uniform(0.03, 0.13), 0.030, 2, (0.05, 0.13))


def shelf_broken(variant):
    def build(a):
        """What shots leave of it: posts broken off at the knee, boards across each other, registers and torn leaves. Nothing stands higher than 0.62 m, and nothing stops a man."""
        crisp(a, 34)
        g = rng(a.name, "wreck")
        ground = Ground(1.7)
        for k, (x, y, h, lean) in enumerate(((-0.92, -0.25, 0.44, 0.10), (-0.92, 0.25, 0.30, -0.16), (0.02, 0.25, 0.36, 0.05), (0.92, -0.25, 0.26, 0.22), (0.92, 0.25, 0.47, -0.06))):
            tip = np.array([x + lean * h, y + g.normal(0, 0.03), h])
            timber(a, (x, y, 0.0), tip, 0.052, 0.052, "KeepWood", ("stump", k), up=(0, 1, 0), bevel=0.006, wear=0.002, bow=0.0, seg=0.2, tone=0.5)
            turn = g.uniform(0, 3)
            broken_end(a, tip, tip - [x, y, 0], (0, 1, 0) if k % 2 else (1, 0, 0), 0.050, 0.050, ("stump", k, round(turn, 2)), ((5, 3), (4, 2), (6, 3), (3, 4), (5, 2))[k], (0.075, 0.03, 0.055, 0.09, 0.04)[k], 0.020, (2, 1, 3, 1, 2)[k], (0.03, 0.11))
        for k in range(34):                                   # what fell first lies flat on the floor
            t, r = g.uniform(0, FULL), 1.25 * math.sqrt(g.random())
            leaf(a, r * math.cos(t), 0.62 * r * math.sin(t), g.uniform(0, FULL), 0.24, 0.33, ground.at, ("first", k), curl=g.uniform(0.002, 0.012), lift=0.002 + 0.0005 * k, tone=g.uniform(0.22, 0.45), n=(2, 3))
        ground.z += 0.012
        many = 26 if variant == 0 else 15
        for k in range(many):                                 # the lower layer
            x, y = g.uniform(-1.0, 1.0), g.normal(0, 0.22)
            w, l, h = 0.196, 0.262, g.uniform(0.014, 0.042)
            M, o = ground.lay(x, y, g.uniform(0, FULL), w, l, h)
            register(a, M, o, w, l, h, ("low", k), curl=g.uniform(0, 0.02))
        boards = (((-0.42, -0.06, 0.16, 1.05, 0.26), (0.45, 0.10, -0.22, 1.15, 0.26), (0.02, -0.12, 0.62, 0.85, 0.20)), ((-0.38, 0.08, -0.12, 1.10, 0.27), (0.50, -0.08, 0.30, 0.95, 0.27), (-0.05, 0.02, 1.0, 0.70, 0.22), (0.70, 0.22, -0.7, 0.62, 0.16)))[variant]
        for k, (x, y, yaw, l, w) in enumerate(boards):
            _plank_down(a, ground, x, y, yaw, l, w, 0.022, "KeepBoard" if k % 2 else "KeepWood", ("board", k))
        if variant:
            for k, (x, y, yaw, w, d, h) in enumerate(((-0.62, -0.18, 0.5, 0.38, 0.30, 0.16), (0.34, 0.30, -0.4, 0.36, 0.28, 0.14))):
                M, o = ground.lay(x, y, yaw, w, d, h, 0.3)
                before = len(a.V)
                _box(a, 0, 0, 0, 0, w, d, h, ("box", k), cord=k == 0)
                moved(a, before, M, o)
            for k in range(26):
                t, r = g.uniform(0, FULL), g.uniform(0.2, 1.25)
                x, y, way, l, q = r * math.cos(t), 0.7 * r * math.sin(t), g.uniform(0, FULL), g.uniform(0.26, 0.40), g.uniform(0.015, 0.021)
                d = np.array([math.cos(way), math.sin(way)]) * l / 2
                za, zb = float(ground.at(x - d[0], y - d[1])), float(ground.at(x + d[0], y + d[1]))
                zm = float(ground.at(x, y))
                up = max(0.0, zm - (za + zb) / 2)
                scroll_end(a, (x - d[0], y - d[1], za + q + up), (x + d[0], y + d[1], zb + q + up), q, ("roll", k), g.uniform(0.35, 0.62))
        for k in range(24 if variant == 0 else 12):          # and what slid down after the boards
            t, r = g.uniform(0, FULL), 1.15 * math.sqrt(g.random())
            w, l, h = 0.196, 0.262, g.uniform(0.012, 0.036)
            M, o = ground.lay(r * math.cos(t), 0.72 * r * math.sin(t), g.uniform(0, FULL), w, l, h)
            if o[2] + h > 0.46:
                continue
            register(a, M, o, w, l, h, ("high", k), curl=g.uniform(0.004, 0.035))
        cover = Ground(1.7)
        cover.z = ground.z.copy()
        cover.smooth(1)
        lie = lambda x, y: np.maximum(cover.at(x, y), ground.at(x, y))
        for k in range(46):
            t, r = g.uniform(0, FULL), 1.45 * math.sqrt(g.random())
            leaf(a, r * math.cos(t), 0.80 * r * math.sin(t), g.uniform(0, FULL), 0.24, 0.33, lie, ("leaf", k), curl=g.uniform(0.004, 0.030), torn=g.uniform(0.2, 0.7) if k % 3 == 0 else 0.0, lift=0.003 + 0.0006 * k)
        for k in range(16):
            t, r = g.uniform(0, FULL), 1.4 * math.sqrt(g.random())
            x, y, way, l = r * math.cos(t), 0.8 * r * math.sin(t), g.uniform(0, FULL), g.uniform(0.05, 0.20)
            z = float(ground.at(x, y)) + 0.006
            tube(a, [(x, y, z), (x + 0.5 * l * math.cos(way), y + 0.5 * l * math.sin(way), z + 0.004), (x + l * math.cos(way), y + l * math.sin(way), z)], [0.005, 0.006, 0.001], "KeepBox", ("chip", k), 4, tone=g.uniform(0.5, 0.9))
    return build


def books_low(a):
    """Registers that found no room on a shelf: tied bundles and loose piles on the floor, knee-high, 1.3 m along X."""
    crisp(a, 34)
    for k, (x, y, yaw, n) in enumerate(((-0.48, 0.02, 0.10, 9), (-0.20, -0.06, -0.06, 14), (0.05, 0.10, 0.05, 11), (0.30, -0.04, 0.12, 16), (0.56, 0.08, -0.15, 7), (-0.36, 0.34, 1.50, 8), (0.18, 0.40, 0.08, 12))):
        g = rng(a.name, "bundle", k)
        top = pile(a, x, y, 0.0, yaw, n, ("pile", k), (0.200, 0.268), 0.05 if k % 2 else 0.012)
        if k % 2 == 0:
            cord_round(a, turned(yaw), np.array([x, y, 0.0]), 0.212, 0.280, top, ("cord", k), 0.004)
    ground = Ground(1.2)
    for k, (x, y, yaw) in enumerate(((-0.80, -0.16, 0.5), (0.86, -0.05, -0.9), (0.40, -0.36, 0.25))):
        M, o = ground.lay(x, y, yaw, 0.20, 0.27, 0.025)
        register(a, M, o, 0.20, 0.27, 0.025, ("loose", k), curl=0.02)
    a.ucx_box((0.04, 0.12, 0.20), (1.26, 0.78, 0.40))


def books_high(a):
    """Piles as high as a man's hip that lean on each other; nobody has read them. 1.0 m along X."""
    crisp(a, 34)
    for k, (x, y, yaw, n, lean) in enumerate(((-0.36, 0.0, 0.04, 40, 0.016), (-0.12, 0.03, -0.07, 48, -0.010), (0.12, -0.03, 0.05, 34, 0.012), (0.36, 0.02, -0.04, 43, -0.020), (-0.24, 0.31, 0.05, 30, 0.006), (0.02, 0.33, -0.03, 38, 0.010), (0.27, 0.31, 0.02, 25, 0.004))):
        before = len(a.V)
        g = rng(a.name, "tower", k)
        z = 0.0
        while n > 0:                                      # bundles of ten on each other, each a little off
            m = min(n, 10)
            z1 = pile(a, x + g.normal(0, 0.006), y + g.normal(0, 0.008), z, yaw + g.normal(0, 0.05), m, ("tower", k, n), (0.202, 0.268), 0.018, thick=(0.014, 0.036))
            n, z = n - m, z1
        for i in range(before, len(a.V)):
            a.V[i] = a.V[i] + np.stack([lean * a.V[i][:, 2] ** 2, 0.4 * lean * a.V[i][:, 2] ** 2, 0 * a.V[i][:, 2]], -1)
    ground = Ground(1.2)
    for k, (x, y, yaw) in enumerate(((-0.55, -0.26, 0.8), (0.30, -0.34, -0.3), (0.42, -0.30, 0.5), (0.66, -0.12, 1.2))):
        M, o = ground.lay(x, y, yaw, 0.20, 0.27, 0.028)
        register(a, M, o, 0.20, 0.27, 0.028, ("fallen", k), curl=0.03)
    a.ucx_box((0, 0.14, 0.52), (0.98, 0.66, 1.04))


def pages(variant):
    def build(a):
        crisp(a, 50)
        g = rng(a.name)
        ground = Ground(1.7, 0.04)
        X, Y = ground.X, ground.Y
        q = np.stack([X, Y, 0 * X], -1)
        rough = 1 + 0.35 * fbm(q, 1.3, 3, 4)
        if variant == 0:                                  # blown and swept against a wall
            shape = lambda x, y, r: 0.60 * smoothstep(-1.05, 0.02, y) ** 1.5 * r * smoothstep(1.28, 0.55, np.abs(x) + 0.12 * r)
            count, where = 215, lambda: (g.uniform(-1.12, 1.12), -1.12 * g.random() ** 1.35)
            wall = lambda y: np.minimum(y, -0.004)
        elif variant == 1:
            shape = lambda x, y, r: 0.50 * smoothstep(1.02, 0.02, np.hypot(x, y) / (0.80 + 0.22 * r)) ** 1.15 * r
            count, wall = 190, None

            def where():
                t, r = g.uniform(0, FULL), 1.12 * g.random() ** 0.62
                return r * math.cos(t), r * math.sin(t)
        else:
            shape = lambda x, y, r: 0 * x
            count, wall = 62, None

            def where():
                t, r = g.uniform(0, FULL), 1.35 * math.sqrt(g.random())
                return r * math.cos(t), r * math.sin(t)
        ground.z = np.maximum(shape(X, Y, rough), 0)
        if variant < 2:
            n = 26
            x, y = (np.linspace(-1.2, 1.2, n), np.linspace(-1.1, -0.004, 13)) if variant == 0 else (np.linspace(-1.05, 1.05, n), np.linspace(-1.05, 1.05, n))
            U, V = np.meshgrid(x, y, indexing="ij")
            u0, v0, u1, v1 = patch("page3")
            uv = np.stack([u0 + (u1 - u0) * np.abs((U * 2.2) % 2 - 1), v0 + (v1 - v0) * np.abs((V * 1.6) % 2 - 1)], -1)
            ribbon(a, np.stack([U, V, ground.at(U, V) - 0.016], -1), "KeepPaper", tone=0.16, uv=uv)
            if variant == 0:                              # the side that touches the wall
                e = ground.at(x, 0 * x - 0.004) - 0.016
                ribbon(a, np.stack([np.stack([x[::-1], 0 * x - 0.004, np.minimum(e[::-1], 0) - 0.03], -1), np.stack([x[::-1], 0 * x - 0.004, e[::-1]], -1)], 1), "KeepPaper", tone=0.12,
                       uv=np.full((n, 2, 2), 0.02))
        lie = ground.at
        for k in range(count):
            x, y = where()
            torn = g.uniform(0.15, 0.75) if g.random() < 0.55 else 0.0
            small = g.uniform(0.75, 1.0)
            yaw = g.uniform(0, FULL)
            w, l = 0.235 * small, 0.325 * small
            before = len(a.V)
            leaf(a, x, y, yaw, w, l, lie, ("leaf", k), curl=g.uniform(0.006, 0.040) if variant < 2 else g.uniform(0.004, 0.022), torn=torn, lift=0.002 + (0.00012 if variant < 2 else 0.0004) * k, n=(3, 4) if k % 2 else (3, 3))
            if wall is not None:                          # nothing goes through the wall: there the sheets stand up against it
                V = a.V[before]
                over = np.maximum(V[:, 1] + 0.004, 0)
                V[:, 1] -= over
                V[:, 2] += over * 0.85
        for k in range((20, 22, 7)[variant]):
            x, y = where()
            r = g.uniform(0.028, 0.052)
            crumpled(a, (x, min(y, -r - 0.01) if wall is not None else y, float(lie(np.array(x), np.array(y))) - 0.004), r, k)
        if variant < 2:                                   # a few registers from which they were torn
            for k in range(6):
                x, y = where()
                x, y = x * 0.8, (min(y * 0.8, -0.2) if variant == 0 else y * 0.8)
                M, o = ground.lay(x, y, g.uniform(0, FULL), 0.20, 0.27, 0.02)
                register(a, M, o + [0, 0, 0.006], 0.20, 0.27, g.uniform(0.010, 0.022), ("torn", k), curl=g.uniform(0.02, 0.05))
        for V, mask in zip(a.V, a.mask):                  # what lies deeper is darker
            if variant < 2:
                mask[:, 2] *= 0.72 + 0.28 * smoothstep(-0.02, 0.03, V[:, 2] - ground.at(V[:, 0], V[:, 1]) + 0.012)
    build.__doc__ = ("Torn leaves blown against a wall: 2.3 m along X, up to 0.6 m high, the wall is at y = 0 behind them. No collision, feet go through.",
                     "A round heap of torn leaves, 2 m wide, half a metre high. No collision.", "Leaves scattered on a floor, 2.7 m wide. No collision.")[variant]
    return build


def sheaf(a, x, y, z, yaw, w, l, h, key, tone, back=False, folds=3):
    """A hand's breadth of leaves that were torn out and lie on each other: no cover, no thread, and its cut edge is not quite even. 18 triangles, 6 more with `back`.
    Its material has two sides: between two of them one sees into the open back of a third."""
    g = rng(a.name, key, "sheaf")
    M, o = turned(yaw), np.array([x, y, z])
    s = np.linspace(-0.5, 0.5, folds + 1) * w

    def face(across, depth, side):                       # a long side: its middle comes out or stays behind by a few millimetres
        rag = g.normal(0, 0.0035, folds + 1)
        low, high = depth + side * rag, depth + side * (rag + g.normal(0, 0.0025, folds + 1))
        P = np.stack([np.stack([across, low, 0 * across], -1), np.stack([across, high, 0 * across + h], -1)], 1)
        u0, v0, u1, v1 = patch("edge%d" % int(g.choice(EDGES)))
        run = np.linspace(0, 1, folds + 1) * w / 0.445 + g.uniform(0, max(0.0, 1 - w / 0.445))
        U = u0 + (u1 - u0) * run
        ribbon(a, P @ M.T + o, "KeepSheet", tone=tone, uv=np.stack([np.stack([U, np.full_like(U, v0)], -1), np.stack([U, np.full_like(U, v1)], -1)], 1))
    face(s, -l / 2, -1)
    if back:
        face(s[::-1], l / 2, 1)
    c = np.array([(-w / 2, -l / 2), (w / 2, -l / 2), (w / 2, l / 2), (-w / 2, l / 2)])
    for i, j in ((1, 2), (3, 0)):                        # the short sides
        u0, v0, u1, v1 = patch("edge%d" % int(g.choice(EDGES)))
        u1 = u0 + (u1 - u0) * l / 0.445
        P = np.array([[(*c[i], 0), (*c[i], h)], [(*c[j], 0), (*c[j], h)]])
        ribbon(a, P @ M.T + o, "KeepSheet", tone=tone, uv=np.array([[(u0, v0), (u0, v1)], [(u1, v0), (u1, v1)]]))
    u0, v0, u1, v1 = patch("page%d" % int(g.integers(12)))
    uv = np.array([(u0, v0), (u1, v0), (u1, v1), (u0, v1)])
    a.add(np.concatenate([c, np.full((4, 1), h)], 1) @ M.T + o, [(0, 1, 2, 3)], uv, "KeepSheet", tone=tone + 0.05)
    a.add(np.concatenate([c, np.zeros((4, 1))], 1) @ M.T + o, [(3, 2, 1, 0)], uv[::-1], "KeepSheet", tone=tone * 0.55)


def _tongue(a, x, y, z, yaw, w, out, key):
    """A leaf that slipped half out of a pile and hangs down before it."""
    g = rng(a.name, key, "tongue")
    t = np.linspace(-0.02, out, 4)
    drop = np.array([0.0, 0.10, 0.45, 1.0]) * g.uniform(0.35, 0.95) * out
    s = np.linspace(-0.5, 0.5, 3) * w
    P = np.stack([np.stack([s + k * 0.10 * g.normal(0, w), np.full(3, -t[k]), -drop[k] + 0.012 * k * np.array([g.uniform(-1, 1), 0, g.uniform(-1, 1)])], -1) for k in range(4)], 1)
    u0, v0, u1, v1 = patch("page%d" % int(g.integers(12)))
    U, V = np.meshgrid(np.linspace(u0, u1, 3), np.linspace(v0 + (v1 - v0) * 0.55, v0, 4), indexing="ij")
    ribbon(a, P @ turned(yaw).T + [x, y, z], "KeepSheet", tone=g.uniform(0.42, 0.66), flip=True, uv=np.stack([U, V], -1))


def _tower(a, x, y, z, top, yaw, key, lean=(0.0, 0.0), back=False, thick=(0.022, 0.062), old=0.5):
    """Torn leaves piled up until nobody can reach any further. Whoever did it did it by hand, year after year: a stretch of one brown on a stretch of another, each a little off."""
    g = rng(a.name, key, "tower")
    foot, k = z, 0
    dx, dy, way, tone, left = 0.0, 0.0, yaw, old, 0
    while z < top - 0.012:
        if left <= 0:                                    # somebody came back with the next armful
            left, tone = int(g.integers(4, 13)), float(np.clip(old + g.normal(0, 0.11), 0.24, 0.72))
            dx, dy, way = 0.6 * dx + g.normal(0, 0.011), 0.6 * dy + g.normal(0, 0.011), yaw + g.normal(0, 0.045)
        h = min(g.uniform(*thick), top - z)
        up = (z - foot) ** 2
        cross = g.random() < 0.05                        # one lies across
        sheaf(a, x + dx + lean[0] * up + g.normal(0, 0.0035), y + dy + lean[1] * up + g.normal(0, 0.0045), z, way + g.normal(0, 0.012) + (0.09 if cross else 0.0), 0.246 * g.uniform(0.96, 1.03), 0.318 * g.uniform(0.96, 1.02), h, (key, k), tone + g.normal(0, 0.025), back or z > top - 0.22)
        if g.random() < 0.055:
            side = -1 if not back or g.random() < 0.5 else 1
            _tongue(a, x + dx + lean[0] * up + g.uniform(-0.05, 0.05), y + dy + lean[1] * up - (0.150 if side < 0 else -0.150), z + h, way + (0 if side < 0 else math.pi) + g.normal(0, 0.12), g.uniform(0.13, 0.21), g.uniform(0.05, 0.15), (key, "tongue", k))
        z += h + 0.0008
        left, k = left - 1, k + 1
    return x + dx + lean[0] * (z - foot) ** 2, y + dy + lean[1] * (z - foot) ** 2, z


def page_wall(variant):
    """Seven towers of torn leaves against a wall, up to the beams, with boards laid between them so that they stand."""
    full = ((3.50, 3.44, 3.52, 3.47, 3.51, 3.38, 3.49), (3.46, 3.12, 2.30, 1.72, 2.05, 2.86, 3.40))[variant]
    shelves = (((0, 3, 1.16), (3, 5, 0.92), (5, 7, 1.32), (0, 2, 2.30), (2, 5, 2.06), (5, 7, 2.52)), ((0, 2, 1.02), (2, 5, 1.24), (5, 7, 0.86), (0, 2, 2.16), (5, 7, 2.02)))[variant]

    def build(a):
        crisp(a, 34)
        middle = lambda k: -0.857 + 0.2857 * k
        for k in range(7):
            g = rng(a.name, "column", k)
            z, n = 0.0, 0
            y = -0.205 + g.uniform(-0.02, 0.02)
            for u, v, high in sorted(shelves, key=lambda s: s[2]) + [(0, 7, full[k])]:
                if not u <= k < v:
                    continue
                x, _, _ = _tower(a, middle(k), y, z, min(high, full[k]), g.normal(0, 0.02), (k, n), old=float(np.clip(0.47 + g.normal(0, 0.07), 0.3, 0.62)))
                z, n = high + 0.026, n + 1
                if high >= full[k]:
                    break
        for n, (u, v, high) in enumerate(shelves):       # the boards
            g = rng(a.name, "shelf", n)
            p0, p1 = middle(u) - 0.135 + g.uniform(-0.01, 0.015), middle(v - 1) + 0.135 + g.uniform(-0.015, 0.01)
            timber(a, (p0, -0.205, high + 0.0125), (p1, -0.205, high + 0.0125), 0.345, 0.022, "KeepBoard", ("shelf", n), bevel=0.003, wear=0.002, bow=0.0, seg=0.4, tone=g.uniform(0.35, 0.6))
        for k in range(7):                               # the side to the wall
            x0, x1, y = middle(k) - 0.142, middle(k) + 0.142, -0.010
            for way in (1, -1):                          # and what one sees between two towers
                Q = np.array([(x1, y, 0), (x0, y, 0), (x0, y, full[k] - 0.01), (x1, y, full[k] - 0.01)][::way])
                a.add(Q + [0, 0.002 * way, 0], [(0, 1, 2, 3)], np.full((4, 2), 0.02), "KeepSheet", tone=0.12)
        if variant:                                      # where the pile is low, somebody left the last armful as it fell
            for k in (2, 3, 4):
                g = rng(a.name, "loose", k)
                for m in range(6):
                    leaf(a, middle(k) + g.uniform(-0.05, 0.05), -0.205 + g.uniform(-0.04, 0.02), g.uniform(-0.6, 0.6), 0.235, 0.31, lambda X, Y: np.full(np.shape(X), full[k] + 0.004 * m), ("loose", k, m), curl=g.uniform(0.01, 0.05), lift=0.003, n=(2, 3))
        a.ucx_box((0, -0.205, max(full) / 2), (2.0, 0.36, max(full)))
    build.__doc__ = page_wall.__doc__
    return build


def page_stack(a):
    """Two rows of towers back to back that stand free, breast-high to head-high, 1.9 m along X: what one hides behind on a floor full of paper."""
    crisp(a, 34)
    tops = ((1.52, 1.74, 1.66, 1.80, 1.71, 1.34), (1.40, 1.62, 1.76, 1.70, 1.78, 1.58))
    for r, y in enumerate((-0.165, 0.165)):
        for k in range(6):
            g = rng(a.name, "free", r, k)
            lean = (g.uniform(-0.012, 0.012), (0.012 if r == 0 else -0.012) + g.uniform(-0.006, 0.006))
            _tower(a, -0.795 + 0.318 * k + g.normal(0, 0.006), y, 0.0, tops[r][k], g.normal(0, 0.03), (r, k), lean, back=True, old=float(np.clip(0.47 + g.normal(0, 0.08), 0.3, 0.62)))
    ground = Ground(1.5)
    for k, (x, y, yaw) in enumerate(((-1.06, -0.30, 0.5), (0.52, -0.52, -0.4), (1.10, 0.22, 1.1), (-0.30, 0.56, 0.2))):
        for m in range(4):
            g = rng(a.name, "slid", k, m)
            leaf(a, x + g.uniform(-0.06, 0.06), y + g.uniform(-0.06, 0.06), yaw + g.uniform(-0.6, 0.6), 0.235, 0.31, ground.at, ("slid", k, m), curl=g.uniform(0.006, 0.03), lift=0.003 + 0.004 * m, n=(3, 3))
    a.ucx_box((0, 0, 0.84), (1.90, 0.64, 1.68))


def page_neat(a):
    """Eight towers of torn leaves, knee-high to hip-high, edge to edge as if they had been cut with a knife. Somebody comes back to this one. 1 m along X."""
    crisp(a, 34)
    tops = (0.94, 0.94, 0.94, 0.62)
    for r, y in enumerate((-0.162, 0.162)):
        for k in range(4):
            z, n = 0.0, 0
            g = rng(a.name, r, k)
            while z < tops[k] - 0.001:
                h = min(g.uniform(0.026, 0.050), tops[k] - z)
                sheaf(a, -0.378 + 0.252 * k + g.normal(0, 0.0008), y + g.normal(0, 0.0008), z, 0.0, 0.250, 0.322, h, ("neat", r, k, n), 0.56 + g.normal(0, 0.02), True)
                z, n = z + h + 0.0006, n + 1
    a.ucx_box((0, 0, 0.47), (1.01, 0.65, 0.94))


def page_floor(variant):
    """A floor under torn leaves, 4 x 4 m: they lie over the feet of whoever walks there. The edges of two pieces meet at one height. No collision, the planks below carry him."""
    def build(a):
        crisp(a, 50)
        g = rng(a.name)
        half, n = 2.0, 27
        s = np.linspace(-half, half, n)
        X, Y = np.meshgrid(s, s, indexing="ij")
        q = np.stack([X, Y, 0 * X + 7 * variant], -1)
        rim = smoothstep(0.0, 0.5, half - np.maximum(np.abs(X), np.abs(Y)))
        Z0 = 0.050 + rim * (0.022 * fbm(q, 0.9, 3, 11) + 0.012 * fbm(q, 3.1, 2, 5))
        ground = Ground(2.5, 0.05)
        i, j = np.clip((np.clip(ground.X, -half, half) + half) / (2 * half) * (n - 1), 0, n - 1.001), np.clip((np.clip(ground.Y, -half, half) + half) / (2 * half) * (n - 1), 0, n - 1.001)
        i0, j0 = i.astype(int), j.astype(int)
        f, h = i - i0, j - j0
        ground.z = (Z0[i0, j0] * (1 - f) + Z0[i0 + 1, j0] * f) * (1 - h) + (Z0[i0, j0 + 1] * (1 - f) + Z0[i0 + 1, j0 + 1] * f) * h
        u0, v0, u1, v1 = patch("page%d" % (3 + variant))
        uv = np.stack([u0 + (u1 - u0) * np.abs((X * 2.2) % 2 - 1), v0 + (v1 - v0) * np.abs((Y * 1.6) % 2 - 1)], -1)
        ribbon(a, np.stack([X, Y, Z0 - 0.012], -1), "KeepSheet", tone=0.16, uv=uv)
        cells = 19                                        # a sheet for every place, so that nothing shines through; then others as they fell
        for k in range(cells * cells):
            x, y = (((k % cells) + 0.5) / cells - 0.5) * 4.0 + g.normal(0, 0.05), (((k // cells) + 0.5) / cells - 0.5) * 4.0 + g.normal(0, 0.05)
            small = g.uniform(0.85, 1.05)
            leaf(a, x, y, g.uniform(0, FULL), 0.245 * small, 0.335 * small, ground.at, ("low", k), curl=g.uniform(0.003, 0.016), torn=g.uniform(0.1, 0.4) if g.random() < 0.3 else 0.0, lift=0.001 + 0.00003 * k, n=(2, 2), tone=g.uniform(0.34, 0.56))
        for k in range(90):
            x, y = g.uniform(-1.95, 1.95, 2)
            leaf(a, x, y, g.uniform(0, FULL), 0.24, 0.33, ground.at, ("high", k), curl=g.uniform(0.012, 0.060), torn=g.uniform(0.15, 0.75) if g.random() < 0.5 else 0.0, lift=0.014 + 0.0002 * k, n=(3, 3), tone=g.uniform(0.48, 0.68))
    build.__doc__ = page_floor.__doc__
    return build


def pillow(a):
    """A pillow of rushes with cloth round its ends, worn hollow by one head. 34 cm along X."""
    crisp(a, 50)
    t = np.linspace(0, FULL, 21)
    xs = np.array([-0.172, -0.168, -0.14, -0.10, -0.05, 0.0, 0.05, 0.10, 0.14, 0.168, 0.172])
    rs = np.array([0.030, 0.056, 0.066, 0.067, 0.064, 0.062, 0.064, 0.067, 0.066, 0.056, 0.030])
    hollow = np.exp(-(xs / 0.075) ** 2)
    P = np.stack([np.stack([np.full(21, x), 1.12 * r * np.sin(t), 0.058 + 0.86 * r * np.cos(t) - 0.020 * h * np.maximum(np.cos(t), 0) ** 2], -1) for x, r, h in zip(xs, rs, hollow)])
    P[..., 2] = np.maximum(P[..., 2], 0.0)
    ribbon(a, P[2:9], "KeepRush", tone=0.5)
    ribbon(a, P[:3], "KeepSilk", tone=0.45)
    ribbon(a, P[8:], "KeepSilk", tone=0.45)
    for ring, out in ((P[0], -1), (P[-1], 1)):
        order = tuple(range(19, -1, -1)) if out < 0 else tuple(range(20))
        a.add(ring[:20], [order], ring[list(order)][:, 1:] / 0.5, "KeepSilk", tone=0.35)


def sauce_jar(a):
    """What a house keeps its soy in: brown stoneware, 0.2 m high, turned, dipped head first, so that the glaze ends above the foot in a line that has run. Its mouth takes SM_Plug_A, whose
    middle then lies at MOUTH: the neck is as high as the string of the stopper needs to lie on the shoulder."""
    n, FOOT = a.pick(44, 22, 11), 0.044
    t = np.linspace(0, FULL, n, endpoint=False)
    lathe(a, [(0.050, 0.0), (0.0535, 0.002), (0.0560, 0.012), (0.0625, 0.030), (0.0690, FOOT + 0.014)], "ClayPot", (0, 0, 0), (44, 22, 11), tone=0.35, dirt=0.30, caps=(True, False))
    body = [(0.0660, FOOT), (0.0705, FOOT + 0.003), (0.0755, 0.066), (0.0805, 0.088), (0.0832, 0.110), (0.0828, 0.130), (0.0790, 0.148), (0.0715, 0.1615), (0.0600, 0.1700), (0.0460, 0.1745), (0.0330, 0.1770), (0.0255, 0.1805),
            (0.0232, 0.1870), (0.0245, 0.1920), (0.0262, 0.1945), (0.0255, 0.1968), (0.0220, 0.1976), (0.0175, 0.1962), (0.0150, 0.1920), (0.0146, 0.170), (0.0146, 0.150)]
    P = np.array([np.stack([r * np.cos(t), r * np.sin(t), np.full(n, z)], -1) for r, z in body])
    P[0, :, 2] += 0.007 * np.sin(2 * t + 1) + 0.004 * np.sin(5 * t)          # the line where the glaze ends
    for k in range(2, 11):                                # nobody's hand is quite steady on the wheel
        P[k, :, :2] *= (1 + 0.006 * np.sin(k * 1.9) + 0.004 * np.sin(t + k * 0.4))[:, None]
    ribbon(a, P, "KeepGlaze", tone=np.clip(0.45 + 0.3 * fbm(P, 9.0, 3, 5) + 0.25 * smoothstep(0.13, 0.05, P[..., 2]), 0, 1), closed=True, flip=True)
    a.ucx_box((0, 0, 0.098), (0.15, 0.15, 0.196))


def earth_floor(a):
    """The floor of a farm house: earth, trodden hard and hollow in the middle. 5.54 m each way, so that it reaches through under the walls of Minka_B, and round its rim it rises to the foot of the boards:
    no daylight below them. Nothing solid: the ground of the room below it carries."""
    n, H = a.pick(45, 23, 9), 2.77
    u = np.sign(np.linspace(-1, 1, n)) * (1 - (1 - np.abs(np.linspace(-1, 1, n))) ** 1.5)
    X, Y = np.meshgrid(u * H, u * H, indexing="ij")
    P = np.stack([X, Y, 0 * X], -1)
    rim = H - np.maximum(np.abs(X), np.abs(Y))
    P[..., 2] = 0.010 + 0.006 * fbm(P, 0.9, 3, 5) + 0.056 * smoothstep(0.36, 0.13, rim + 0.03 * fbm(P, 1.6, 2, 7))
    tone = np.clip(0.50 + 0.28 * fbm(P, 0.7, 3, 6) - 0.22 * smoothstep(0.5, 0.1, rim), 0, 1)
    ribbon(a, P, "KeepTrodden", tone=tone)
    edge = np.concatenate([P[:, 0], P[-1, 1:], P[-2::-1, -1], P[0, -2::-1]])
    ribbon(a, np.stack([edge * [1, 1, 0] - [0, 0, 0.20], edge], 1), "KeepTrodden", tone=0.25)


def scorch(a):
    """Where a pot of powder went off on planks: a black star of soot, splinters, and the shards of the pot. 1.8 m wide. No collision."""
    crisp(a, 40)
    g = rng(a.name)
    for k in range(190):                                  # soot that was driven outwards along the planks
        way, l, w = g.uniform(0, FULL), 0.30 + 0.26 * g.random() + 0.36 * g.random() ** 4, g.uniform(0.007, 0.030)
        d, e = np.array([math.cos(way), math.sin(way), 0.0]), np.array([-math.sin(way), math.cos(way), 0.0])
        z = 0.0012 + 0.000012 * k
        P = np.array([[d * -0.08 - e * w, d * -0.08 + e * w], [d * 0.62 * l - e * w * g.uniform(0.8, 1.3), d * 0.62 * l + e * w * g.uniform(0.8, 1.3)], [d * l - e * 0.002, d * l + e * 0.002]]) + [0, 0, z]
        ribbon(a, P, "WoodCharred", tone=g.uniform(0.18, 0.5) * (1.15 - 0.6 * (l < 0.5)))
    for k in range(13):                                   # shards of the pot, curved
        d, way, turn = 0.18 + 0.72 * g.random() ** 0.8, g.uniform(0, FULL), g.uniform(0, FULL)
        w, l, R = g.uniform(0.02, 0.055), g.uniform(0.025, 0.07), 0.07
        u, v = np.meshgrid(np.linspace(-1, 1, 4), np.linspace(-1, 1, 3), indexing="ij")
        edge = 1 - 0.22 * g.random((4, 3))
        x, y = u * w * edge, v * l * edge
        z = np.sqrt(np.maximum(R ** 2 - x ** 2, 0)) - math.sqrt(max(R ** 2 - w ** 2, 0)) + 0.006
        c, q = math.cos(turn), math.sin(turn)
        P = np.stack([d * math.cos(way) + x * c - y * q, d * math.sin(way) + x * q + y * c, z], -1)
        ribbon(a, P, "ClayPot", tone=g.uniform(0.3, 0.6))
        rim = np.concatenate([P[:, 0], P[-1, 1:], P[-2::-1, -1], P[0, -2::-1]])
        ribbon(a, np.stack([rim * [1, 1, 0], rim], 1), "ClayPot", tone=0.25)
    for k in range(16):                                   # splinters of the planks
        d, way, turn, l = 0.12 + 0.6 * g.random(), g.uniform(0, FULL), g.uniform(0, FULL), g.uniform(0.05, 0.16)
        p0 = np.array([d * math.cos(way), d * math.sin(way), 0.006])
        tube(a, [p0, p0 + [0.5 * l * math.cos(turn), 0.5 * l * math.sin(turn), 0.010], p0 + [l * math.cos(turn), l * math.sin(turn), 0.004]], [0.003, 0.006, 0.0008], "WoodCharred" if k % 3 else "KeepBox", ("splinter", k), 4, tone=g.uniform(0.3, 0.6))


# Lamps, fire ---------------------------------------------------------------------------------------------------------------------------
def _flame(a, at, high, key):
    """A small oil flame: a drop of light, leaning a little."""
    g = rng(a.name, key, "flame")
    lean = g.normal(0, 0.05, 2) * high
    before = len(a.V)
    r = high * 0.17
    lathe(a, [(r * 0.45, 0.0), (r * 0.95, high * 0.16), (r, high * 0.28), (r * 0.72, high * 0.52), (r * 0.34, high * 0.78), (r * 0.03, high)], "KeepFlame", (0, 0, 0), (9, 6, 4), tone=0.5)
    a.uv[-1] = np.full_like(a.uv[-1], 0.0) + [0.25, 0.50]              # the brightest place of the painted light
    for i in range(before, len(a.V)):
        V = a.V[i]
        V[:, :2] += lean * (V[:, 2:] / high) ** 2
        a.V[i] = V + np.asarray(at, float)


def andon(lit):
    def build(a):
        crisp(a, 34)
        w, H = 0.150, 0.84
        z0, z1 = 0.235, 0.795
        lathe(a, [(0.185, 0.0), (0.198, 0.006), (0.200, 0.022), (0.193, 0.030), (0.182, 0.026), (0.05, 0.026)], "KeepLacquer", (0, 0, 0), (28, 14, 8), tone=0.5, caps=(True, True))
        for sx in (-1, 1):
            for sy in (-1, 1):
                timber(a, (sx * w, sy * w, 0.024), (sx * w * 0.97, sy * w * 0.97, H), 0.017, 0.017, "KeepLacquer", ("leg", sx, sy), up=(0, 1, 0), bevel=0.003, wear=0.0006, bow=0.0, seg=0.4, tone=0.5)
        for z in (0.110, z0, z1):
            for k in range(4):
                M = turned(k * math.pi / 2)
                p, q = np.array([-w + 0.006, -w * 0.985, z]) @ M.T, np.array([w - 0.006, -w * 0.985, z]) @ M.T
                timber(a, p, q, 0.012, 0.015, "KeepLacquer", ("rail", z, k), bevel=0.002, wear=0.0005, bow=0.0, seg=0.4, tone=0.5)
        timber(a, (-w, 0, z0), (w, 0, z0), 0.030, 0.010, "KeepLacquer", "bridge", bevel=0.002, wear=0.0004, bow=0.0, tone=0.5)
        rope(a, [(-w * 0.97, 0, H - 0.02), (-w * 0.80, 0, H + 0.09), (0, 0, H + 0.135), (w * 0.80, 0, H + 0.09), (w * 0.97, 0, H - 0.02)], 0.0048, "bail", mat="KeepLacquer")
        timber(a, (-w, 0, H - 0.012), (-w, 0, H - 0.001), 0.02, 0.012, "KeepLacquer", "eye0", tone=0.5, bevel=0.002, wear=0)
        timber(a, (w, 0, H - 0.012), (w, 0, H - 0.001), 0.02, 0.012, "KeepLacquer", "eye1", tone=0.5, bevel=0.002, wear=0)
        paper = "KeepLamp" if lit else "KeepShojiDark"
        for k in range(4):                               # paper glued to the inside; between the legs it bellies and wrinkles
            M = turned(k * math.pi / 2)
            before = len(a.V)
            grid(a, (-w + 0.004, -w * 0.955, z0 + 0.002), (2 * w - 0.008, 0, 0), (0, 0, z1 - z0 - 0.004), 7, 10, (0.01 + 0.0, 0.004, 0.49, 0.996), paper, 0.5,
                 bend=lambda u, v, k=k: np.stack([0 * u, 0.006 * np.sin(math.pi * u) * np.sin(math.pi * v) + 0.0016 * noise(np.stack([u * 5, v * 7, 0 * u + k], -1), 1.0, 3), 0 * u], -1))
            shade(a, before, lambda V: 1 - 0.45 * smoothstep(0.70, 0.80, V[:, 2]))
            moved(a, before, M)
        lathe(a, [(0.012, z0 + 0.006), (0.030, z0 + 0.012), (0.046, z0 + 0.028), (0.043, z0 + 0.029), (0.030, z0 + 0.019), (0.001, z0 + 0.017)], "ClayPot", (0, 0, 0), (16, 9, 6), tone=0.30, caps=(True, False))
        a.add(np.array([(0.036 * math.cos(t), 0.036 * math.sin(t), z0 + 0.023) for t in np.linspace(0, FULL, 12, endpoint=False)]), [tuple(range(12))], np.full((12, 2), 0.3) + 0.02 * rng("oil").random((12, 2)), "KeepInkstone", tone=0.6)
        tube(a, [(0.010, 0.0, z0 + 0.022), (0.030, 0.004, z0 + 0.030), (0.046, 0.004, z0 + 0.040)], 0.0022, "Rope", "wick", 5, tone=0.7 if lit else 0.1)
        if lit:
            _flame(a, (0.046, 0.004, z0 + 0.040), 0.050, "f")
        a.ucx_box((0, 0, 0.42), (0.34, 0.34, 0.84))
    build.__doc__ = "A lamp on the floor: paper round an oil dish, black lacquer, a round foot, a bail to carry it; %s" % ("lit." if lit else "out.")
    return build


def lamp_stand(a):
    """An open oil lamp on a tall stand of black lacquer, 1 m: older than the paper lamp, and brighter. A ring holds the dish."""
    crisp(a, 34)
    lathe(a, [(0.150, 0.0), (0.156, 0.010), (0.150, 0.028), (0.060, 0.050), (0.024, 0.062), (0.017, 0.085), (0.0145, 0.12), (0.0135, 0.50), (0.0145, 0.90), (0.019, 0.925), (0.012, 0.945), (0.020, 0.960), (0.062, 0.972), (0.066, 0.980), (0.050, 0.984)],
          "KeepLacquer", (0, 0, 0), (26, 13, 8), tone=0.5)
    lathe(a, [(0.020, 0.984), (0.040, 0.990), (0.060, 1.010), (0.057, 1.0115), (0.040, 0.999), (0.001, 0.995)], "ClayPot", (0, 0, 0), (18, 9, 6), tone=0.28, caps=(True, False))
    a.add(np.array([(0.049 * math.cos(t), 0.049 * math.sin(t), 1.0045) for t in np.linspace(0, FULL, 14, endpoint=False)]), [tuple(range(14))], np.full((14, 2), 0.3) + 0.02 * rng("oil").random((14, 2)), "KeepInkstone", tone=0.7)
    for k, (y, h) in enumerate(((-0.010, 0.058), (0.012, 0.050))):
        tube(a, [(0.0, y, 1.004), (0.035, y, 1.010), (0.062, y * 1.2, 1.019)], 0.0024, "Rope", ("wick", k), 5, tone=0.6)
        _flame(a, (0.062, y * 1.2, 1.018), h, k)
    a.ucx_box((0, 0, 0.5), (0.24, 0.24, 1.0))


def brazier(a):
    """A round fire bowl hollowed from a trunk, with a copper lip, ash raked smooth, live charcoal and iron fire sticks. 0.58 m wide."""
    crisp(a, 34)
    g = rng(a.name)
    lathe(a, [(0.215, 0.0), (0.262, 0.012), (0.285, 0.080), (0.288, 0.200), (0.276, 0.290), (0.262, 0.312), (0.240, 0.312), (0.234, 0.296), (0.232, 0.212)], "KeepOak", (0, 0, 0), (34, 17, 10), rough=0.006, tone=0.52, caps=(True, False))
    lathe(a, [(0.268, 0.304), (0.267, 0.3165), (0.252, 0.3185), (0.236, 0.3165), (0.2335, 0.290)], "Copper", (0, 0, 0), (34, 17, 10), tone=0.35, caps=(False, False))
    lime.heap(a, (0, 0, 0.262), 0.182, 0.182, 0.034, "KeepAsh", "ash", 7, 26, 1.6, 0.55)
    lime.heap(a, (0, 0, 0.278), 0.092, 0.088, 0.030, "KeepCoal", "bed", 6, 20, 1.3, 0.5)          # what glows; the charcoal on it is black, so that one sees fire only in the gaps
    for k in range(30):
        t, r = k * 2.4 + g.uniform(-0.3, 0.3), 0.108 * math.sqrt((k + 0.5) / 30)
        l, thick, way = g.uniform(0.042, 0.078), g.uniform(0.0095, 0.0165), t + g.uniform(-0.9, 0.9)
        c = np.array([r * math.cos(t), r * math.sin(t), 0.302 - 0.026 * (r / 0.108) ** 2 + thick * 0.55 + 0.010 * (k % 3 == 0)])
        d = np.array([math.cos(way), math.sin(way), -0.30 * math.cos(way - t) + g.uniform(-0.12, 0.12)]) * l / 2
        hot = g.uniform(0.25, 0.60) if k % 3 == 1 else 0.0                     # some pieces are alight at one end
        P = np.stack([c - d, c + d * 0.2, c + d])
        if hot:
            tube(a, np.stack([c + d * (1 - 2 * hot), c + d]), [thick * 0.99, thick * 0.80], "KeepCoal", ("ember", k), 6, tone=0.5, caps=(False, True))
            P = np.stack([c - d, c + d * (1 - 2 * hot)])
        tube(a, P, np.linspace(0.86, 1.0, len(P)) * thick, "WoodCharred", ("coal", k), 6, tone=g.uniform(0.35, 0.8))
    for k in (-1, 1):
        tube(a, [(0.10 + 0.012 * k, 0.13, 0.262), (0.150 + 0.010 * k, 0.185, 0.40), (0.195 + 0.006 * k, 0.232, 0.52)], [0.0032, 0.0036, 0.0042], "IronForged", ("stick", k), 6)
    grease(a, 0, 0.27, 0.05, 0.6)
    a.ucx_beam((0, 0, 0), (0, 0, 0.32), 0.29, 12)


# Things of a scribe ---------------------------------------------------------------------------------------------------------------------
def desk(a):
    """A low writing desk, 1.15 m along X, the writer sits at -Y on a round mat of straw: inkstone, water, brushes, a paperweight, a register that lies open."""
    crisp(a, 34)
    W, D, H = 1.15, 0.42, 0.29
    before = len(a.V)
    timber(a, (-W / 2, 0, H - 0.014), (W / 2, 0, H - 0.014), D, 0.028, "KeepOak", "top", bevel=0.005, wear=0.0012, bow=0.0, seg=0.12, tone=0.55)
    shade(a, before, lambda V: 1 - 0.38 * np.exp(-(((V[:, 0] + 0.05) / 0.36) ** 2 + ((V[:, 1] + 0.20) / 0.09) ** 2)))
    for s in (-1, 1):
        timber(a, (s * (W / 2 - 0.006), -D / 2, H + 0.007), (s * (W / 2 - 0.006), D / 2, H + 0.007), 0.020, 0.020, "KeepOak", ("lip", s), bevel=0.006, wear=0.0006, bow=0.0, seg=0.3, tone=0.5)
        x = s * (W / 2 - 0.10)
        for y in (-0.150, 0.150):
            timber(a, (x, y, 0.0), (x, y, H - 0.026), 0.030, 0.060, "KeepOak", ("leg", s, y), up=(0, 1, 0), bevel=0.005, wear=0.001, bow=0.0, seg=0.2, tone=0.48)
        timber(a, (x, -D / 2 + 0.005, 0.016), (x, D / 2 - 0.005, 0.016), 0.044, 0.032, "KeepOak", ("foot", s), bevel=0.006, wear=0.001, bow=0.0, seg=0.3, tone=0.44)
        timber(a, (x, -0.13, 0.155), (x, 0.13, 0.155), 0.014, 0.050, "KeepOak", ("tie", s), bevel=0.003, wear=0.001, bow=0.0, seg=0.3, tone=0.44)
    timber(a, (-W / 2 + 0.10, 0.150, 0.215), (W / 2 - 0.10, 0.150, 0.215), 0.016, 0.050, "KeepOak", "stretcher", bevel=0.003, wear=0.001, bow=0.0, seg=0.5, tone=0.44)
    # The open register: two leaves that swell towards the fold.
    c, tilt = np.array([-0.05, -0.045, H + 0.001]), turned(0.04)
    for s, page in ((-1, 2), (1, 7)):
        u0, v0, u1, v1 = patch("page%d" % page)
        u, v = np.meshgrid(np.linspace(0, 1, 9), np.linspace(0, 1, 5), indexing="ij")
        far = u if s > 0 else 1 - u                      # distance from the fold
        z = 0.018 * (1 - smoothstep(0.0, 1.0, far) * 0.45) * smoothstep(-0.02, 0.10, far) ** 0.5 + 0.003 * np.sin(3 * far + v) + 0.010 * smoothstep(0.75, 1.0, far) * (v > 0.9)
        P = np.stack([s * 0.195 * far, (v - 0.5) * 0.265, z], -1)
        ribbon(a, P @ tilt.T + c, "KeepSheet", tone=0.62, uv=np.stack([u0 + (u1 - u0) * u, v0 + (v1 - v0) * v], -1))
        e0, f0, e1, f1 = patch("edge%d" % EDGES[3 + s])
        for line, flip in ((P[:, 0], False), (P[:, -1], True)):
            ribbon(a, np.stack([line * [1, 1, 0], line], 1) @ tilt.T + c, "KeepPaper", tone=0.5, flip=flip, uv=np.stack([np.stack([e0 + (e1 - e0) * 0.45 * u[:, 0], np.full(9, f0)], -1), np.stack([e0 + (e1 - e0) * 0.45 * u[:, 0], np.full(9, f1)], -1)], 1))
        k = -1 if s > 0 else 0
        side = P[k]
        ribbon(a, np.stack([side * [1, 1, 0], side], 1) @ tilt.T + c, "KeepPaper", tone=0.5, flip=s < 0, uv=np.stack([np.stack([e0 + (e1 - e0) * 0.6 * v[0], np.full(5, f0)], -1), np.stack([e0 + (e1 - e0) * 0.6 * v[0], np.full(5, f1)], -1)], 1))
    timber(a, np.array([-0.21, 0.108, 0.030]) @ tilt.T + c, np.array([0.02, 0.108, 0.030]) @ tilt.T + c, 0.020, 0.013, "KeepBronze", "weight", bevel=0.004, wear=0.0, bow=0.0, tone=0.4)
    # The inkstone in its tray, water, ink, brushes on a rest and one that was put down.
    x, y, z = 0.36, -0.02, H
    timber(a, (x - 0.105, y, z + 0.007), (x + 0.105, y, z + 0.007), 0.245, 0.014, "KeepLacquer", "tray", bevel=0.004, wear=0.0003, bow=0.0, seg=0.4, tone=0.5)
    X, Y = np.meshgrid(np.linspace(-0.045, 0.045, 9), np.linspace(-0.072, 0.072, 13), indexing="ij")
    inside = smoothstep(0.045, 0.034, np.abs(X)) * smoothstep(0.072, 0.062, np.abs(Y))
    Zs = 0.022 - inside * (0.0035 + 0.0095 * smoothstep(0.022, 0.050, Y))
    base = np.array([x - 0.035, y + 0.01, z + 0.014])
    ribbon(a, np.stack([X, Y, Zs], -1) + base, "KeepInkstone", tone=np.clip(0.60 - 0.45 * inside * smoothstep(0.0, 0.04, Y), 0, 1))
    for line, flip in ((np.stack([X[:, 0], Y[:, 0]], -1), False), (np.stack([X[-1], Y[-1]], -1), False), (np.stack([X[::-1, -1], Y[::-1, -1]], -1), False), (np.stack([X[0, ::-1], Y[0, ::-1]], -1), False)):
        ribbon(a, np.stack([np.c_[line, np.zeros(len(line))], np.c_[line, np.full(len(line), 0.022)]], 1) + base, "KeepInkstone", tone=0.55)
    timber(a, base + [0.066, -0.035, 0.007], base + [0.072, 0.035, 0.007], 0.017, 0.011, "KeepInkstone", "stick of ink", bevel=0.002, wear=0.0003, bow=0.0, tone=0.12)
    lathe(a, [(0.018, 0.0), (0.030, 0.010), (0.032, 0.022), (0.020, 0.032), (0.010, 0.035), (0.0095, 0.033), (0.001, 0.031)], "KeepBronze", (x + 0.07, y + 0.085, z + 0.014), (14, 8, 6), tone=0.5, caps=(True, False))
    timber(a, (0.19, 0.150, z + 0.012), (0.29, 0.150, z + 0.012), 0.022, 0.024, "KeepBox", "rest", bevel=0.004, wear=0.001, bow=0.0, tone=0.4)
    for k, (p, q) in enumerate((((0.215, 0.165, z + 0.031), (0.205, -0.045, z + 0.0085)), ((0.245, 0.170, z + 0.031), (0.248, -0.035, z + 0.0085)), ((0.268, 0.160, z + 0.031), (0.285, -0.055, z + 0.0085)))):
        _writing_brush(a, np.array(p), np.array(q), ("brush", k))
    register(a, turned(-0.12), (-0.42, 0.04, z), 0.196, 0.262, 0.032, "done", curl=0.012, cover=1)
    register(a, turned(0.08), (-0.425, 0.045, z + 0.034), 0.196, 0.262, 0.022, "done2", curl=0.010, cover=2)
    # The mat on which he sits.
    n = 9
    t = np.linspace(0, FULL * n, 30 * n + 1)
    r = 0.020 + 0.205 * t / t[-1]
    tube(a, np.stack([0.02 + r * np.cos(t), -0.56 + r * np.sin(t), 0.018 + 0.004 * np.sin(1.3 * t)], -1), 0.0145, "KeepRush", "mat", 6, tone=0.5)
    a.ucx_box((0, 0, H / 2), (W, D, H))


def _writing_brush(a, p, q, key):
    way = unit(q - p)
    l = float(np.linalg.norm(q - p))
    tube(a, np.stack([p, p + way * l * 0.80]), [0.0042, 0.0042], "BambooPale", key, 7, tone=0.4)
    tube(a, np.stack([p + way * l * v for v in (0.79, 0.84, 0.92, 1.0)]), [0.0040, 0.0056, 0.0045, 0.0004], "KeepInkstone", (key, "hair"), 7, tone=0.1)


def hanging_scroll(variant):
    def build(a):
        """A hanging picture, 0.62 m wide and 1.8 m long: ink on paper between dull green silk, wooden rollers, a cord on a nail. The wall is at y = 0; its nail is at 2.12 m."""
        crisp(a, 34)
        w, z0, z1 = 0.31, 0.34, 2.00
        z = np.linspace(z0, z1, 15)
        sway = lambda u, v: np.stack([0 * u, -0.016 - 0.012 * np.sin(math.pi * v) ** 2 - 0.004 * np.sin(5.2 * v + 2 * u), 0 * u], -1)
        low, high = (0.62, 1.50)
        px, py, pw, ph = HANGING[variant]
        rect = (px / 2048, 1 - (py + ph) / 2048, (px + pw) / 2048, 1 - py / 2048)
        silk = lambda u, v: np.clip(0.55 + 0.12 * noise(np.stack([u * 3, v * 6, 0 * u], -1), 1.0, 3), 0, 1)

        def strip(x0, x1, za, zb, mat, rect, tone, off=0.0, n=(4, 8)):
            P = lambda u, v: sway((x0 + (x1 - x0) * u) / w, (za + (zb - za) * v - z0) / (z1 - z0)) + [0, off, 0]
            grid(a, (x0, 0, za), (x1 - x0, 0, 0), (0, 0, zb - za), *n, rect, mat, tone, bend=P)
        tile = lambda x0, x1, za, zb: (x0 / 0.35, za / 0.35, x1 / 0.35, zb / 0.35)
        strip(-w, w, z0, z1, "KeepSilk", tile(-w, w, z0, z1), silk, n=(4, 14))
        side = w - 0.055
        tall = min((high - low), (2 * side) * ph / pw)
        strip(-side, side, 1.52 - tall, 1.52, "KeepScreen", rect, 0.58, -0.0015, (4, 10))
        for za, zb in ((1.52, 1.545), (1.52 - tall - 0.025, 1.52 - tall)):
            strip(-side, side, za, zb, "KeepSilk", tile(-side, side, za, zb), 0.95, -0.002, (4, 1))
        for x in (-0.14, 0.14):                          # the two loose bands
            strip(x - 0.011, x + 0.011, 1.56, z1 - 0.004, "KeepSilk", tile(x - 0.011, x + 0.011, 1.56, z1), 0.95, -0.003, (1, 6))
        lathe_at = [(0.0125, -w - 0.028), (0.0145, -w - 0.022), (0.0145, -w - 0.006), (0.0115, -w), (0.0115, w), (0.0145, w + 0.006), (0.0145, w + 0.022), (0.0125, w + 0.028)]
        before = len(a.V)
        lathe(a, lathe_at, "KeepLacquer", (0, 0, 0), (12, 7, 5), tone=0.5)
        moved(a, before, np.array([[0, 0, 1.0], [1.0, 0, 0], [0, 1.0, 0]]), (0, -0.020, z0 - 0.004))
        timber(a, (-w, -0.016, z1 + 0.004), (w, -0.016, z1 + 0.004), 0.012, 0.014, "KeepOak", "top", bevel=0.003, wear=0.0004, bow=0.0, tone=0.4)
        rope(a, [(-0.10, -0.018, z1 + 0.008), (0.0, -0.020, 2.125), (0.10, -0.018, z1 + 0.008)], 0.0022, "cord", smooth=False)
        tube(a, [(0, 0.0, 2.112), (0, -0.034, 2.122)], [0.0040, 0.0034], "IronForged", "nail", 6)
    return build


def _spear(a, foot, top, key, sheath):
    """A spear with a straight blade; some keep their wooden sheath."""
    foot, top = np.asarray(foot, float), np.asarray(top, float)
    way, l = unit(top - foot), float(np.linalg.norm(top - foot))
    g = rng(a.name, key)
    at = lambda s: foot + way * s
    tube(a, np.stack([at(s) for s in np.linspace(0.03, l - 0.30, 7)]), np.linspace(0.0155, 0.0135, 7), "LacquerBlack" if g.random() < 0.5 else "WoodOakDark", (key, "shaft"), 9, tone=g.uniform(0.35, 0.65))
    tube(a, np.stack([at(0.0), at(0.012), at(0.09)]), [0.006, 0.0165, 0.0165], "IronForged", (key, "butt"), 9)
    tube(a, np.stack([at(l - 0.42), at(l - 0.415), at(l - 0.305), at(l - 0.30)]), [0.0140, 0.0158, 0.0152, 0.0130], "CordIndigo", (key, "wrap"), 9, uv_rope=False, tone=0.5)
    if sheath:
        tube(a, np.stack([at(l - s) for s in (0.305, 0.30, 0.24, 0.10, 0.02, 0.0)]), [0.012, 0.0165, 0.0185, 0.0175, 0.0125, 0.002], "LacquerBlack", (key, "sheath"), 9, tone=0.5)
        return
    A, B = frame(way)
    turn = g.uniform(0, 3)
    A, B = A * math.cos(turn) + B * math.sin(turn), B * math.cos(turn) - A * math.sin(turn)
    tube(a, np.stack([at(l - 0.305), at(l - 0.27)]), [0.0135, 0.0085], "SteelBlade", (key, "neck"), 8, tone=0.4)
    s = np.array([0.272, 0.255, 0.10, 0.045, 0.0])
    wide, thick = np.array([0.009, 0.0145, 0.0135, 0.0100, 0.0004]), np.array([0.0060, 0.0052, 0.0045, 0.0036, 0.0003])
    ring = np.stack([np.stack([at(l - q) + A * w, at(l - q) + B * h, at(l - q) - A * w, at(l - q) - B * h]) for q, w, h in zip(s, wide, thick)])
    uv = np.stack(np.meshgrid(s / 0.5, np.linspace(0, 0.08, 5), indexing="ij"), -1)[..., ::-1]
    a.loft(ring, quad_uv(uv), "SteelBlade", tone=0.6)


def weapon_rack(a, spears=True):
    """A stand for ten spears, 2 m along X and 2.35 m high, against a wall (at y = +0.24): two notched rails, a plank with holes for their feet. Some places are empty."""
    crisp(a, 34)
    for x in (-0.96, 0.96):
        timber(a, (x, 0.12, 0.0), (x, 0.12, 1.72), 0.075, 0.075, "KeepWood", ("post", x), up=(0, 1, 0), bevel=0.008, wear=0.003, bow=0.0, seg=0.3, tone=0.5)
        timber(a, (x, -0.22, 0.040), (x, 0.24, 0.040), 0.085, 0.080, "KeepWood", ("foot", x), bevel=0.010, wear=0.003, bow=0.0, seg=0.3, tone=0.44)
        timber(a, (x, -0.17, 0.08), (x, 0.09, 0.42), 0.045, 0.045, "KeepWood", ("brace", x), up=(1, 0, 0), bevel=0.006, wear=0.002, bow=0.0, tone=0.46)
    timber(a, (-0.96, -0.06, 0.13), (0.96, -0.06, 0.13), 0.20, 0.055, "KeepBoard", "bed", bevel=0.006, wear=0.002, bow=0.0, seg=0.35, tone=0.45)
    timber(a, (-0.96, -0.155, 0.175), (0.96, -0.155, 0.175), 0.022, 0.075, "KeepWood", "edge", bevel=0.004, wear=0.002, bow=0.0, seg=0.4, tone=0.5)
    timber(a, (-1.0, 0.075, 1.50), (1.0, 0.075, 1.50), 0.040, 0.085, "KeepWood", "rail", bevel=0.006, wear=0.002, bow=0.0, seg=0.35, tone=0.5)
    for k in range(11):
        timber(a, (-0.90 + 0.18 * k, 0.060, 1.50), (-0.90 + 0.18 * k, -0.035, 1.507), 0.032, 0.040, "KeepWood", ("finger", k), bevel=0.005, wear=0.002, bow=0.0, tone=0.55)
    for k in range(10):
        if k in (3, 7, 8) or not spears:
            continue
        g = rng(a.name, "spear", k)
        x = -0.81 + 0.18 * k
        foot = np.array([x + g.normal(0, 0.006), -0.075, 0.158])
        top = foot + np.array([g.normal(0, 0.012), 0.137, 2.16]) * g.uniform(0.97, 1.0)
        _spear(a, foot, top, ("spear", k), k % 3 == 0)
    grease(a, 0, 1.4, 0.35, 0.7)
    a.ground_dirt(0.12, 0.4)
    a.ucx_box((0, 0.02, 0.82), (2.0, 0.44, 1.64))
    if spears:
        a.ucx_box((0, 0.06, 1.98), (1.75, 0.14, 0.70))


def weapon_rack_empty(a):
    """The same stand after everything has been carried off: no spear in it."""
    weapon_rack(a, spears=False)


def bell(a):
    """The bell of the ledger house: a small bronze signal bell, 0.42 m high, in a frame of rough posts as high as a man can reach, a striker on two cords and the rope that pulls it. Front to -Y; the rope hangs at +X."""
    crisp(a, 34)
    for x in (-0.62, 0.62):
        timber(a, (x, 0, -0.05), (x * 0.96, 0, 2.12), 0.115, 0.115, "KeepWood", ("post", x), up=(0, 1, 0), bevel=0.014, wear=0.004, bow=0.002, seg=0.2, tone=0.5)
        timber(a, (x, -0.42, 0.06), (x, 0.42, 0.06), 0.12, 0.12, "KeepWood", ("sole", x), bevel=0.014, wear=0.004, bow=0.0, seg=0.2, tone=0.42)
        for s in (-1, 1):
            timber(a, (x, s * 0.36, 0.11), (x * 0.985, s * 0.045, 0.72), 0.062, 0.062, "KeepWood", ("brace", x, s), up=(1, 0, 0), bevel=0.008, wear=0.003, bow=0.0, seg=0.25, tone=0.46)
    timber(a, (-0.86, 0, 2.16), (0.98, 0, 2.16), 0.125, 0.150, "KeepWood", "beam", bevel=0.014, wear=0.004, bow=0.003, seg=0.2, tone=0.46)
    timber(a, (-0.60, 0, 0.42), (0.60, 0, 0.42), 0.055, 0.085, "KeepWood", "tie", bevel=0.008, wear=0.003, bow=0.0, seg=0.3, tone=0.46)
    top, x0 = 1.90, -0.10
    lathe(a, [(0.148, top - 0.420), (0.152, top - 0.416), (0.150, top - 0.385), (0.142, top - 0.372), (0.139, top - 0.330), (0.1405, top - 0.322), (0.139, top - 0.314), (0.133, top - 0.200), (0.1345, top - 0.193), (0.132, top - 0.186), (0.122, top - 0.090), (0.108, top - 0.036), (0.080, top - 0.010), (0.030, top)],
          "KeepBronze", (x0, 0, 0), (32, 16, 9), tone=0.5, caps=(False, True))
    lathe(a, [(0.112, top - 0.05), (0.124, top - 0.20), (0.130, top - 0.33), (0.136, top - 0.412), (0.148, top - 0.420)][::-1], "KeepBronze", (x0, 0, 0), (32, 16, 9), tone=0.12, caps=(False, True))
    g = rng(a.name)
    for ring in (0.075, 0.115, 0.155):                   # knobs in the upper field
        for k in range(20):
            t = FULL * k / 20
            if (k % 5) == 0:
                continue
            r = 0.1195 + (ring - 0.075) * 0.125
            d = np.array([math.cos(t), math.sin(t), 0.06])
            tube(a, np.stack([np.array([x0, 0, top - ring]) + d * (r - 0.004), np.array([x0, 0, top - ring]) + d * (r + 0.010)]), [0.0085, 0.0050], "KeepBronze", ("knob", ring, k), 6, tone=0.6, caps=(False, True))
    tube(a, [(x0 - 0.045, 0, top - 0.004), (x0 - 0.040, 0, top + 0.045), (x0, 0, top + 0.068), (x0 + 0.040, 0, top + 0.045), (x0 + 0.045, 0, top - 0.004)], [0.013, 0.012, 0.011, 0.012, 0.013], "KeepBronze", "loop", 8, tone=0.5)
    for k in (-1, 1):
        rope(a, [(x0 + 0.012 * k, 0, top + 0.060), (x0 + 0.030 * k, 0.050, top + 0.120), (x0 + 0.030 * k, 0.072, 2.16), (x0 + 0.030 * k, 0.040, 2.243), (x0 + 0.030 * k, -0.040, 2.243), (x0 + 0.030 * k, -0.072, 2.16), (x0 + 0.030 * k, -0.050, top + 0.120), (x0 + 0.012 * k, 0, top + 0.060)], 0.008, ("sling", k))
    beat = top - 0.345                                   # the striker: a short log that swings along X
    log(a, (x0 + 0.185, 0, beat), (x0 + 0.62, 0, beat + 0.012), 0.034, 0.034, "KeepWoodOld", "striker", sides=(12, 7, 5), bow=0.0, rough=0.002)
    for x in (x0 + 0.27, x0 + 0.54):
        rope(a, [(x - 0.03, 0.0, 2.085), (x, -0.030, beat + 0.045), (x + 0.004, -0.037, beat), (x, 0.0, beat - 0.036), (x + 0.004, 0.037, beat), (x, 0.030, beat + 0.045), (x - 0.03, 0.0, 2.085)], 0.0055, ("cord", x), smooth=False)
    pull = x0 + 0.60
    rope(a, [(pull - 0.01, 0, beat + 0.045), (pull + 0.04, -0.002, beat - 0.05), (pull + 0.045, 0.006, beat - 0.40), (pull + 0.040, 0.0, beat - 0.74), (pull + 0.050, 0.004, beat - 0.98)], 0.0115, "pull", tone=0.42)
    lump(a, (pull + 0.049, 0.004, beat - 0.80), 0.050, "Rope", "knot", 3, 0.4)
    blades(a, (pull + 0.050, 0.004, beat - 0.97), "tassel")
    grease(a, 0, 1.25, 0.35, 0.65)
    a.ground_dirt(0.25, 0.5)
    for x in (-0.62, 0.62):
        a.ucx_box((x, 0, 1.06), (0.13, 0.13, 2.12))
        a.ucx_box((x, 0, 0.06), (0.13, 0.86, 0.14))
    a.ucx_box((0.06, 0, 2.16), (1.84, 0.14, 0.16))


def blades(a, at, key):
    """The frayed end of a rope."""
    n = 16
    g = rng(a.name, key)
    d = np.stack([g.normal(0, 0.22, n), g.normal(0, 0.22, n), -np.ones(n)], -1)
    for k in range(n):
        tube(a, np.stack([np.asarray(at) + d[k] * [0.03, 0.03, 0], np.asarray(at) + d[k] * 0.045, np.asarray(at) + d[k] * g.uniform(0.07, 0.11)]), [0.0030, 0.0026, 0.0008], "Rope", (key, k), 3, tone=g.uniform(0.4, 0.8))


# Stairs --------------------------------------------------------------------------------------------------------------------------------------
STAIR = (3.0, 3.0, STOREY / 2)                   # run along +X, width, rise of one half: one half leads to a platform of 2.06 m, two halves to the floor above
TREADS = 11
LANDING = 2.0


def _flight(a, below, STAIR=STAIR, TREADS=TREADS, worn=lambda Y: 0.0055 * np.exp(-((np.abs(Y) - 0.62) / 0.42) ** 2), across=14):
    """Eleven steps, 3 m wide, along +X from the floor to 2.06 m at 3 m, closed behind; cheeks at both sides, a newel at their foot. below: how far the closed sides go down.
    worn: how deep the treads are trodden, metres from the middle of the stairs."""
    run, rise = STAIR[0] / TREADS, STAIR[2] / TREADS
    hollow = worn
    W = STAIR[1]
    for k in range(TREADS):
        z = rise * (k + 1)
        for s in (-1, 1):                                # two planks to a step, worn hollow where people walk
            y0, y1 = (-W / 2 + 0.07, -0.0015) if s < 0 else (0.0015, W / 2 - 0.07)
            x = np.array([-0.035, -0.035, -0.030, -0.020, 0.05, 0.12, 0.20, run + (0.03 if k < TREADS - 1 else 0.0)])          # the last one ends where the floor begins
            d = np.array([-0.048, -0.010, -0.0025, 0.0, 0.0, 0.0, 0.0, 0.0])
            Y, X = np.meshgrid(np.linspace(y0, y1, across), x, indexing="ij")
            D = np.repeat(d[None], across, 0)
            worn = hollow(Y) * smoothstep(0.24, -0.03, X) * (D > -0.02)
            q = np.stack([X, Y, 0 * X + k], -1)
            P = np.stack([X + run * k, Y, z + D - worn + 0.0006 * noise(q, 4.0, 3)], -1)
            arc = np.cumsum(np.r_[0, np.hypot(np.diff(x), np.diff(d))]) - 0.17
            _, half, tile, _, _ = lime.strip_of("KeepFloor", (a.name, "tread", k, s))
            uv = grain_uv("KeepFloor", Y, arc[None] * min(1, 0.99 * half * tile / 0.19), (a.name, "tread", k, s))
            tone = rng(a.name, k, s).uniform(0.42, 0.62) + 0.08 * noise(q, 1.5, 5) + (0.12 if across == 14 else 0.26) * (worn > (0.002 if across == 14 else 0.008)) - 0.25 * (D < -0.02)
            ribbon(a, P, "KeepFloor", tone=np.clip(tone, 0.02, 1), uv=uv, flip=True)
        under = np.array([[(run * k - 0.034, y, z - 0.047), (run * k + 0.02, y, z - 0.047)] for y in (-W / 2 + 0.07, W / 2 - 0.07)])
        ribbon(a, under, "KeepWood", tone=0.1)
        timber(a, (run * k + 0.010, -W / 2 + 0.07, z - rise / 2 - 0.012), (run * k + 0.010, W / 2 - 0.07, z - rise / 2 - 0.012), 0.020, rise - 0.024, "KeepBoard", ("riser", k), bevel=0.002, wear=0.0015, bow=0.0, seg=0.6, tone=rng(a.name, "r", k).uniform(0.30, 0.48))
    for s in (-1, 1):
        y = s * (W / 2 - 0.045)
        a_, b_ = np.array([-0.16, y, 0.085]), np.array([STAIR[0] - 0.03, y, STAIR[2] + 0.065])
        timber(a, a_ + [0.0, 0, 0.0], b_, 0.09, 0.30, "KeepWood", ("cheek", s), bevel=0.012, wear=0.003, bow=0.0, seg=0.22, tone=0.48)
        before = len(a.V)                                # the triangle under the cheek
        cuts = np.linspace(0, STAIR[0], 11)
        for k in range(10):
            x0, x1 = cuts[k], cuts[k + 1]
            z1 = lambda x: x * STAIR[2] / STAIR[0] - 0.03
            foot = [(x0 + 0.001, -below), (x1 - 0.001, -below), (x1 - 0.001, max(z1(x1), -below + 0.02)), (x0 + 0.001, max(z1(x0), -below + 0.01))]
            Q = np.array([(x, y + side * 0.012, z) for side in (-1, 1) for x, z in foot])
            faces = [(0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)]
            order = [i for f in faces for i in f]
            uv = grain_uv("KeepBoard", Q[order, 2], (Q[order, 0] - (x0 + x1) / 2) * 0.5 + (Q[order, 1] - y), (a.name, "under", s, k))
            a.add(Q, faces, uv, "KeepBoard", tone=rng(a.name, "u", s, k).uniform(0.32, 0.6))
        _newel(a, -0.13, s * (W / 2 - 0.05), 0.0, 0.92, ("foot", s))


def _stair_hulls(a, below, STAIR=STAIR, TREADS=TREADS):
    """Feet walk on one smooth slope of 34.5 degrees that cuts 4 cm off the front edges of the steps."""
    W, e = STAIR[1], 0.004
    x1, z1 = STAIR[0], STAIR[2]
    run = x1 / TREADS
    early = run + 0.035 - 0.04 * x1 / z1
    a.ucx_hull([(x, y, z) for y in (-W / 2 + 0.05, W / 2 - 0.05) for x, z in ((-early, -0.02 - below), (-early, 0.0), (x1 - early, z1 + e), (x1, z1 + e), (x1, -below - 0.02))])
    for s in (-1, 1):
        a.ucx_hull([(x, s * y, z + h) for y in (W / 2 - 0.09, W / 2) for x, z in ((-0.12, 0.0), (x1, z1)) for h in (0.0, 0.24)])
        a.ucx_box((-0.13, s * (W / 2 - 0.05), 0.47), (0.14, 0.14, 0.95))


def _newel(a, x, y, z, high, key):
    timber(a, (x, y, z - 0.02), (x, y, z + high), 0.12, 0.12, "KeepWood", (key, "newel"), up=(0, 1, 0), bevel=0.014, wear=0.003, bow=0.0, seg=0.2, tone=0.52)
    timber(a, (x, y, z + high), (x, y, z + high + 0.035), 0.145, 0.145, "KeepWood", (key, "cap"), up=(0, 1, 0), bevel=0.010, wear=0.002, bow=0.0, tone=0.48)


def stair_low(a):
    """The lower half of the great stairs, 3 m wide: eleven steps along +X up to 2.06 m, and a landing 2 m deep (from 3 to 5 m). Foot in the middle on the floor."""
    crisp(a, 30)
    _flight(a, 0.0)
    W, x0, x1, z = STAIR[1], STAIR[0], STAIR[0] + LANDING, STAIR[2]
    cuts = np.linspace(x0, x1, 8)
    for k in range(7):
        g = rng(a.name, "deck", k)
        timber(a, ((cuts[k] + cuts[k + 1]) / 2, -W / 2, z - 0.022), ((cuts[k] + cuts[k + 1]) / 2, W / 2, z - 0.022), cuts[k + 1] - cuts[k] - 0.004, 0.044, "KeepFloor", ("deck", k), bevel=0.003, wear=0.0008, bow=0.0, seg=0.4, tone=g.uniform(0.4, 0.62))
    for s in (-1, 1):
        y = s * (W / 2 - 0.05)
        timber(a, (x0 + 0.02, y, z - 0.13), (x1, y, z - 0.13), 0.10, 0.17, "KeepWood", ("edge", s), bevel=0.010, wear=0.003, bow=0.0, seg=0.25, tone=0.46)
        for k in range(7):                               # boards that close the space below
            w = (x1 - x0) / 7
            xm = x0 + w * (k + 0.5)
            timber(a, (xm, y, 0.0), (xm, y, z - 0.20), w - 0.003, 0.024, "KeepBoard", ("side", s, k), up=(0, 1, 0), bevel=0.003, wear=0.002, bow=0.0, seg=0.4, tone=rng(a.name, "s", s, k).uniform(0.34, 0.62))
        _newel(a, x0 + RAIL, y, z, 0.92, ("landing", s))
        before = len(a.V)
        _rails(a, 0.0, LANDING - 0.13, ("rail", s), (0.62, 1.24))
        moved(a, before, None, (x0, y - RAIL, z))
        a.ucx_box(((x0 + x1 - 0.13) / 2, y, z + 0.44), (x1 - x0 - 0.13, 0.09, 0.88))
        a.ucx_box((x0 + RAIL, y, z + 0.47), (0.13, 0.13, 0.94))
    for k in range(10):
        w = (W - 0.2) / 10
        y = -W / 2 + 0.10 + w * (k + 0.5)
        timber(a, (x1 - 0.03, y, 0.0), (x1 - 0.03, y, z - 0.05), 0.024, w - 0.003, "KeepBoard", ("back", k), up=(0, 1, 0), bevel=0.003, wear=0.002, bow=0.0, seg=0.5, tone=rng(a.name, "b", k).uniform(0.34, 0.62))
    grease(a, 0, 0.95, 0.12, 0.7)
    a.ground_dirt(0.16, 0.4)
    _stair_hulls(a, 0.0)
    a.ucx_box(((x0 + x1) / 2, 0, z / 2 + 0.002), (x1 - x0, W, z + 0.004))


def stair_high(a):
    """The upper half: eleven steps along +X from its own foot to 2.06 m. Set it on the landing (z = 2.06 m), its closed sides reach down to the lower floor; or on the floor, as a single flight to a platform.
    At its head it has newels and brings the edge of the floor with a short rail as far as y = -2 and +2, where Edge_A and Rail_A go on."""
    crisp(a, 30)
    _flight(a, STAIR[2])
    W = STAIR[1]
    x1 = STAIR[0]
    for k in range(10):
        w = (W - 0.12) / 10
        y = -W / 2 + 0.06 + w * (k + 0.5)
        timber(a, (x1 - 0.02, y, -STAIR[2]), (x1 - 0.02, y, STAIR[2] - 0.05), 0.024, w - 0.003, "KeepBoard", ("back", k), up=(0, 1, 0), bevel=0.003, wear=0.002, bow=0.0, seg=0.5, tone=rng(a.name, "b", k).uniform(0.34, 0.62))
    timber(a, (0.02, -W / 2 + 0.06, -STAIR[2] / 2), (0.02, W / 2 - 0.06, -STAIR[2] / 2), 0.024, STAIR[2] - 0.01, "KeepWood", "front", bevel=0.003, wear=0.002, bow=0.0, seg=0.5, tone=0.35)
    _stair_hulls(a, STAIR[2])
    for s in (-1, 1):
        x, y0 = x1 + RAIL, s * (W / 2 - 0.05)
        _newel(a, x, y0, STAIR[2], 0.92, ("head", s))
        before = len(a.V)
        _edge(a, W / 2, 2.0, ("edge", s))
        _rails(a, W / 2, 1.945, ("rail", s), ())
        moved(a, before, turned(-math.pi / 2), (x1, 3.5 if s > 0 else 0.0, STAIR[2]))          # its floor lies to +X
        a.ucx_box((x, s * 1.73, STAIR[2] + 0.44), (0.09, 0.50, 0.88))
        a.ucx_box((x, y0, STAIR[2] + 0.47), (0.13, 0.13, 0.94))
        a.ucx_box((x1 - 0.0675, s * 1.75, STAIR[2] - 0.0825), (0.135, 0.50, 0.165))


def stair_worn(a):
    """Seven steps, 3 m wide, along +X up to 1.2 m at 2.7 m: the way to a platform. In ten years one man has trodden two hollows into the middle of every step, one for each foot."""
    crisp(a, 30)
    size, steps = (2.7, 3.0, 1.2), 7
    foot = lambda Y: 0.026 * np.exp(-((np.abs(Y) - 0.165) / 0.105) ** 2) + 0.004 * np.exp(-(Y / 0.8) ** 2)
    _flight(a, 0.0, size, steps, foot, 30)
    W = size[1]
    for k in range(10):
        w = (W - 0.12) / 10
        y = -W / 2 + 0.06 + w * (k + 0.5)
        timber(a, (size[0] - 0.02, y, 0.0), (size[0] - 0.02, y, size[2] - 0.05), 0.024, w - 0.003, "KeepBoard", ("back", k), up=(0, 1, 0), bevel=0.003, wear=0.002, bow=0.0, seg=0.5, tone=rng(a.name, "b", k).uniform(0.34, 0.62))
    _stair_hulls(a, 0.0, size, steps)
    for s in (-1, 1):
        _newel(a, size[0] + RAIL, s * (W / 2 - 0.05), size[2], 0.92, ("head", s))
        a.ucx_box((size[0] + RAIL, s * (W / 2 - 0.05), size[2] + 0.47), (0.13, 0.13, 0.94))
    a.ground_dirt(0.14, 0.4)


# Upper floors and platforms --------------------------------------------------------------------------------------------------------------
RAIL = -0.06                                     # a rail stands on the edge, 6 cm outside the line where the floor begins


def _edge(a, x0, x1, key):
    timber(a, (x0, -0.0675, -0.0825), (x1, -0.0675, -0.0825), 0.135, 0.165, "KeepWood", key, bevel=0.012, wear=0.004, bow=0.0, seg=0.3, tone=0.46)


def _rails(a, x0, x1, key, balusters):
    timber(a, (x0, RAIL, 0.850), (x1, RAIL, 0.850), 0.085, 0.070, "KeepWood", (key, "top"), bevel=0.014, wear=0.003, bow=0.0, seg=0.3, tone=0.62)
    timber(a, (x0, RAIL, 0.480), (x1, RAIL, 0.480), 0.045, 0.060, "KeepWood", (key, "middle"), bevel=0.007, wear=0.002, bow=0.0, seg=0.4, tone=0.50)
    for x in balusters:
        timber(a, (x, RAIL, -0.02), (x, RAIL, 0.82), 0.055, 0.055, "KeepWood", (key, "baluster", x), up=(0, 1, 0), bevel=0.007, wear=0.002, bow=0.0, seg=0.3, tone=0.50)


def edge(a):
    """The edge of an upper floor or of a platform, 2 m along +X: a worn beam 13.5 cm wide before the line where the floor begins (floor to +Y). It covers the cut of floor and ceiling (16.5 cm)."""
    crisp(a, 30)
    _edge(a, 0.0, 2.0, "edge")
    a.ucx_box((1.0, -0.0675, -0.0825), (2.0, 0.135, 0.165))


def rail(a):
    """A railing on Edge_A, 2 m along +X, 0.89 m high: it stops a man, and one shoots and looks over it. RailPost_A stands at every joint, corner and end."""
    crisp(a, 30)
    _rails(a, 0.055, 1.945, "rail", (0.5, 1.0, 1.5))
    grease(a, 0, 0.88, 0.06, 0.72)
    a.ucx_box((1.0, RAIL, 0.44), (1.90, 0.09, 0.88))


def rail_post(a):
    """The post of a railing, 0.12 m square, 0.955 m high. It also covers the corner where two edges meet."""
    crisp(a, 30)
    _newel(a, 0, 0, 0, 0.92, "post")
    a.ucx_box((0, 0, 0.47), (0.13, 0.13, 0.94))


def stage_front(a):
    """The front of a platform of 2.06 m, or the foot of a wall that stands on that height: 2 m along +X between posts, upright boards between a sill and a beam, face to -Y."""
    crisp(a, 30)
    g, H = rng(a.name), STAIR[2]
    cuts = np.r_[0, np.cumsum(g.uniform(0.75, 1.3, 7))]
    cuts = 0.10 + cuts / cuts[-1] * 1.80
    for k in range(7):
        x = (cuts[k] + cuts[k + 1]) / 2
        timber(a, (x, g.uniform(-0.003, 0.003), 0.10), (x, 0.0, H - 0.16), 0.030, cuts[k + 1] - cuts[k] - 0.003, "KeepBoard", ("board", k), up=(1, 0, 0), bevel=0.004, wear=0.0022, bow=0.0, seg=0.5, tone=g.uniform(0.34, 0.66))
        if k:
            timber(a, (cuts[k], 0.0, 0.11), (cuts[k], 0.0, H - 0.17), 0.007, 0.030, "KeepWood", ("tongue", k), up=(1, 0, 0), bevel=0.001, wear=0.0, bow=0.0, seg=9.0, tone=0.05)
    timber(a, (0.11, 0, H - 0.115), (1.89, 0, H - 0.115), 0.095, 0.20, "KeepWood", "head", bevel=0.004, wear=0.0, bow=0.0, seg=0.5, tone=0.30)          # up to the sill or the floor above, or light comes through
    for z, h in ((1.08, 0.085), (H - 0.235, 0.15)):
        timber(a, (0.11, 0, z), (1.89, 0, z), 0.115, h, "KeepWood", ("rail", z), bevel=0.010, wear=0.003, bow=0.0, seg=0.4, tone=0.42)
    _sill(a)
    grease(a, 0, 1.10, 0.40, 0.75)
    a.ground_dirt(0.22, 0.45)
    a.ucx_box((1.0, 0, (H - 0.01) / 2), (1.80, 0.10, H - 0.01))




# The court of the ledger house ------------------------------------------------------------------------------------------------------------------
def _raked(a, x, y, level, lines, tone=0.62):
    """White sand with the furrows of a rake; lines(X, Y) is the way across the furrows in metres."""
    X, Y = np.meshgrid(x, y, indexing="ij")
    q = np.stack([X, Y, 0 * X], -1)
    wave = np.abs(((lines(X, Y) / 0.062 + 0.10 * noise(q, 1.6, 3)) % 1.0) - 0.5) * 2
    Zs = level(X, Y) + 0.011 * wave ** 0.8 * smoothstep(-0.012, 0.010, level(X, Y)) + 0.002 * noise(q, 6.0, 5)
    ribbon(a, np.stack([X, Y, Zs], -1), "KeepSand", tone=np.clip(tone - 0.10 + 0.16 * wave + 0.08 * fbm(q, 1.1, 3, 6), 0, 1))


def _kerb(a, x0, x1, y0, y1, key, count, along=0):
    g = rng(a.name, key, "kerb")
    cuts = np.cumsum(g.uniform(0.75, 1.3, count))
    lo, hi = (x0, x1) if along == 0 else (y0, y1)
    cuts = lo + np.r_[0, cuts] / cuts[-1] * (hi - lo)
    for k in range(count):
        c, s = (cuts[k] + cuts[k + 1]) / 2, cuts[k + 1] - cuts[k] - 0.008
        centre, size = ((c, (y0 + y1) / 2), (s, y1 - y0)) if along == 0 else (((x0 + x1) / 2, c), (x1 - x0, s))
        block(a, (*centre, -0.035 + g.uniform(-0.004, 0.004)), (*size, 0.25), "KeepGranite", (key, k), 6, 0.016, 7, 0.006, tone=g.uniform(0.40, 0.62), flat=True)


def _gutter(a, x0, x1, y0, y1, key, count):
    """Dark river pebbles where the rain from the eaves falls."""
    g = rng(a.name, key, "pebbles")
    a.add(np.array([(x0, y0, 0.005), (x1, y0, 0.005), (x1, y1, 0.005), (x0, y1, 0.005)]), [(0, 1, 2, 3)], np.array([(x0, y0), (x1, y0), (x1, y1), (x0, y1)]), "KeepEarth", tone=0.12)
    for k in range(count):
        x, y = g.uniform(x0 + 0.03, x1 - 0.03), g.uniform(y0 + 0.03, y1 - 0.03)
        s = g.uniform(0.045, 0.105)
        rock(a, (x, y, 0.012 + 0.10 * s), (s, s * g.uniform(0.65, 0.95), s * g.uniform(0.42, 0.62)), ("KeepStoneDark", "KeepStone", "KeepRock")[int(g.integers(3))], (key, k), (2, 2, 2), cuts=2, rough=0.04, rot=g.uniform(0, 3), tone=g.uniform(0.2, 0.75))


def sand_edge(a):
    """The edge of the white court, 2 m along +X from its left end: raked sand (y from -1.1 to 0), a kerb of granite 10 cm high (0 to 0.24), a gutter of pebbles under the eaves (to 0.62)."""
    crisp(a, 34)
    x = np.linspace(0, 2, 15)
    y = np.linspace(-1.10, 0.02, 74)
    level = lambda X, Y: -0.012 + 0.030 * smoothstep(-1.10, -0.80, Y)
    _raked(a, x, y, level, lambda X, Y: Y)
    _kerb(a, 0.0, 2.0, 0.0, 0.24, "kerb", 3)
    _gutter(a, 0.0, 2.0, 0.23, 0.60, "gutter", 118)
    _kerb(a, 0.0, 2.0, 0.58, 0.68, "back", 4)
    a.weather_moss(0.35, 1.6)
    for V, mask in zip(a.V, a.mask):
        mask[:, 1] *= smoothstep(0.02, 0.2, V[:, 1])
    a.ucx_box((1.0, 0.34, -0.03), (2.0, 0.68, 0.24))


def sand_corner(a):
    """The corner of the white court: sand towards -X and -Y, kerb and gutter turn round it. Joins the right end of one edge and the left end of the next (turned by 90 degrees); 1.1 m of sand on both sides."""
    crisp(a, 34)
    s = np.linspace(-1.10, 0.02, 74)
    level = lambda X, Y: -0.012 + 0.030 * smoothstep(-1.10, -0.80, np.maximum(X, Y))
    _raked(a, s, s, level, lambda X, Y: np.maximum(X, Y))
    _kerb(a, -1.10, 0.0, 0.0, 0.24, "north", 2)
    _kerb(a, 0.0, 0.24, -1.10, 0.24, "east", 2, 1)
    _gutter(a, -1.10, 0.60, 0.23, 0.60, "g1", 82)
    _gutter(a, 0.23, 0.60, -1.10, 0.23, "g2", 66)
    _kerb(a, -1.10, 0.58, 0.58, 0.68, "bn", 3)
    _kerb(a, 0.58, 0.68, -1.10, 0.68, "be", 3, 1)
    a.weather_moss(0.35, 1.6)
    for V, mask in zip(a.V, a.mask):
        mask[:, 1] *= smoothstep(0.02, 0.2, V[:, :2].max(1))
    a.ucx_box((-0.21, 0.34, -0.03), (1.78, 0.68, 0.24))
    a.ucx_box((0.34, -0.55, -0.03), (0.68, 1.10, 0.24))


def _prism(a, profile, sides, mat, key, turn=0.0, segs=3, rough=0.0035, curl=0.0, tone=0.5, caps=(True, True)):
    """A cut stone with `sides` flat faces, from (radius of its corners, height). curl lifts the corners of the first rings."""
    P = np.asarray(profile, float)
    t = np.arange(sides) / sides * FULL + turn
    c = np.stack([np.cos(t), np.sin(t)], -1)
    ring = np.concatenate([c[k] * (1 - f) + c[(k + 1) % sides] * f for k in range(sides) for f in [np.linspace(0, 1, segs, endpoint=False)[:, None]]])
    corner = np.concatenate([np.abs(np.linspace(0, 1, segs, endpoint=False) * 2 - 1) for _ in range(sides)])
    R = np.stack([np.c_[ring * r, np.full(len(ring), z) + (curl * (r / P[:, 0].max()) ** 5 * corner ** 3)] for r, z in P])
    q = R + rng(a.name, key).uniform(0, 40, 3)
    R = R + rough * (noise(q, 6.0, 3) + 1.5 * noise(q, 2.0, 4))[..., None] * np.c_[ring, np.zeros(len(ring))][None]
    shade_of = np.clip(tone + 0.14 * noise(R, 2.6, 6), 0.02, 1)
    ribbon(a, R, mat, tone=shade_of, flip=True, closed=True)            # the grain of a block does not follow its form
    for want, i, order in ((caps[0], 0, -1), (caps[1], -1, 1)):
        if want:
            a.add(R[i][::order], [tuple(range(len(ring)))], R[i][::order][:, :2] / 1.4, mat, tone=shade_of[i][::order])
    return R


def stone_lantern(a):
    """A stone lantern as temples have them, 1.95 m: six-sided foot, round shaft with a band, table, a box for the lamp with paper in its windows, a heavy roof with raised corners, a jewel. Lit. Grey granite with moss."""
    crisp(a, 30)
    g = rng(a.name)
    _prism(a, [(0.36, -0.10), (0.36, 0.06), (0.345, 0.085)], 6, "KeepGranite", "plinth", 0.0, 4, tone=0.42)
    lathe(a, [(0.285, 0.07), (0.290, 0.10), (0.262, 0.15), (0.215, 0.185), (0.150, 0.205)], "KeepGranite", (0, 0, 0), (24, 12, 8), rough=0.006, tone=0.50)
    lathe(a, [(0.128, 0.18), (0.126, 0.22), (0.118, 0.46), (0.118, 0.565), (0.134, 0.580), (0.137, 0.610), (0.134, 0.640), (0.118, 0.655), (0.118, 0.76), (0.126, 1.00), (0.130, 1.03)], "KeepGranite", (0, 0, 0), (22, 11, 7), rough=0.007, tone=0.52)
    _prism(a, [(0.150, 1.01), (0.235, 1.065), (0.300, 1.095), (0.310, 1.125), (0.310, 1.165), (0.295, 1.178), (0.21, 1.180)], 6, "KeepGranite", "table", 0.0, 4, tone=0.48)
    r, z0, z1 = 0.200, 1.175, 1.475                      # the lamp box: six pillars between two rings, paper behind them
    corners = [np.array([math.cos(t), math.sin(t), 0]) for t in np.arange(6) * FULL / 6]
    for k in range(6):
        c, d = corners[k] * r, corners[(k + 1) % 6] * r
        out = unit((c + d) / 2)
        closed = k in (1, 4)
        wall = 0.5 * (c + d)
        if closed:                                       # two sides are stone with a round hole that is not deep
            block(a, wall * 0.93 + [0, 0, (z0 + z1) / 2], (0.045, 0.205, z1 - z0), "KeepGranite", ("slab", k), 5, 0.010, 4, 0.005, matrix=turned(math.atan2(out[1], out[0])), tone=0.45)
        else:
            along = unit(d - c)
            before = len(a.V)
            grid(a, c * 0.83 + [0, 0, z0 + 0.02], (d - c) * 0.83, (0, 0, z1 - z0 - 0.04), 4, 5, (0.08, 0.14, 0.42, 0.90), "KeepLamp", 0.5)
            for f in (0.5,):
                p = (c * (1 - f) + d * f) * 0.865
                timber(a, p + [0, 0, z0 + 0.02], p + [0, 0, z1 - 0.02], 0.012, 0.012, "KeepWoodOld", ("bar", k, f), up=out, bevel=0.002, wear=0.0005, bow=0.0, tone=0.3)
            p, q = c * 0.865 + [0, 0, 1.325], d * 0.865 + [0, 0, 1.325]
            timber(a, p, q, 0.012, 0.012, "KeepWoodOld", ("cross", k), bevel=0.002, wear=0.0005, bow=0.0, tone=0.3)
    for k in range(6):
        c = corners[k]
        block(a, c * (r - 0.022) + [0, 0, (z0 + z1) / 2], (0.050, 0.052, z1 - z0), "KeepGranite", ("pillar", k), 4, 0.010, 4, 0.004, matrix=turned(k * FULL / 6), tone=0.5)
    _prism(a, [(0.215, z0 - 0.006), (0.218, z0 + 0.030), (0.150, z0 + 0.034)], 6, "KeepGranite", "ring0", 0.0, 3, tone=0.46)
    _prism(a, [(0.150, z1 - 0.034), (0.218, z1 - 0.030), (0.220, z1 + 0.010)], 6, "KeepGranite", "ring1", 0.0, 3, tone=0.40)
    _prism(a, [(0.20, 1.472), (0.385, 1.488), (0.415, 1.500), (0.420, 1.545), (0.395, 1.572), (0.300, 1.612), (0.200, 1.668), (0.120, 1.722), (0.095, 1.742), (0.090, 1.748)], 6, "KeepGranite", "roof", 0.0, 6, rough=0.006, curl=0.075, tone=0.56)
    lathe(a, [(0.082, 1.735), (0.098, 1.752), (0.098, 1.772), (0.066, 1.788), (0.060, 1.796), (0.090, 1.822), (0.099, 1.858), (0.084, 1.898), (0.045, 1.928), (0.012, 1.952), (0.002, 1.958)], "KeepGranite", (0, 0, 0), (18, 10, 6), rough=0.004, tone=0.56)
    a.weather_moss(0.85, 2.6)
    for V, mask in zip(a.V, a.mask):
        mask[:, 1] *= np.maximum(0.9 * smoothstep(1.48, 1.60, V[:, 2]) * smoothstep(1.95, 1.80, V[:, 2]), 0.75 * smoothstep(0.35, 0.05, V[:, 2]))
        mask[:, 2] *= 0.72 + 0.32 * smoothstep(-0.5, 0.6, fbm(V, 2.4, 3, 11))
    a.ucx_beam((0, 0, 0), (0, 0, 1.05), 0.24, 8)
    a.ucx_beam((0, 0, 1.05), (0, 0, 1.95), 0.33, 8)


def veranda(a):
    """The gallery along the court, 4 m along +X from the middle of its left post, 1.4 m deep (y from -1.4 to 0): a floor of narrow planks at 0.45 m on short posts and stones. The wall of the house stands at y = 0, at the same height."""
    crisp(a, 32)
    H, D = 0.45, 1.40
    count = 12
    w = D / count
    for k in range(count):
        g = rng(a.name, "plank", k)
        joint = g.uniform(1.2, 2.8)
        for n, (x0, x1) in enumerate(((0.0, joint), (joint, 4.0))):
            timber(a, (x0 + 0.001, -D + w * (k + 0.5), H - 0.016), (x1 - 0.001, -D + w * (k + 0.5), H - 0.016), w - 0.006, 0.032, "KeepFloor", ("plank", k, n), bevel=0.004, wear=0.0010, bow=0.0, seg=0.5, tone=g.uniform(0.40, 0.68))
    for y in (-D + 0.07, -0.06):
        timber(a, (0.0, y, H - 0.092), (4.0, y, H - 0.092), 0.10, 0.12, "KeepWood", ("sill", y), bevel=0.010, wear=0.003, bow=0.0, seg=0.3, tone=0.45)
        for x in (0.0, 2.0, 4.0):
            if x == 4.0:
                continue
            timber(a, (x + 0.06, y, 0.05), (x + 0.06, y, H - 0.15), 0.11, 0.11, "KeepWood", ("leg", x, y), up=(0, 1, 0), bevel=0.010, wear=0.003, bow=0.0, seg=0.2, tone=0.45)
            block(a, (x + 0.06, y, 0.0), (0.30, 0.27, 0.13), "KeepStone", ("pad", x, y), 5, 0.035, 6, 0.012, tone=0.45)
    for k in range(5):
        x = 0.2 + 0.9 * k
        timber(a, (x, -D + 0.02, H - 0.065), (x, 0.0, H - 0.065), 0.06, 0.065, "KeepWood", ("joist", k), bevel=0.006, wear=0.002, bow=0.0, seg=0.5, tone=0.35)
    for k in range(16):                                  # boards that close the dark below the house
        timber(a, (0.125 + 0.25 * k, -0.005, 0.0), (0.125 + 0.25 * k, -0.005, H - 0.03), 0.020, 0.248, "KeepBoard", ("back", k), up=(1, 0, 0), bevel=0.003, wear=0.001, bow=0.0, seg=0.6, tone=rng(a.name, "back", k).uniform(0.14, 0.30))
    a.ground_dirt(0.16, 0.5)
    a.ucx_box((2.0, -D / 2, H / 2), (4.0, D, H))


def eaves(a):
    """The roof over the gallery, 4 m along +X: rafters, boards, a thick edge of shingles, seen from below and from the court. Set it on the header (z = 3.6 m above the floor of the house); it reaches from y = +0.3 to -2.0 and falls outwards."""
    crisp(a, 30)
    fall = 0.30
    top = lambda y: 0.16 + fall * (y + 0.0)              # height of the upper side of the rafters
    way = unit(np.array([0, -1.0, -fall]))
    up = unit(np.array([0, -fall, 1.0]))
    for k in range(9):
        x = 0.22 + 0.445 * k
        p, q = np.array([x, 0.30, top(0.30) - 0.045]), np.array([x, -1.92, top(-1.92) - 0.045])
        timber(a, p, q, 0.060, 0.080, "KeepWood", ("rafter", k), up=up, bevel=0.006, wear=0.002, bow=0.0, seg=0.4, tone=rng(a.name, k).uniform(0.36, 0.55))
    for k in range(9):
        y0, y1 = 0.30 - 2.25 * k / 9, 0.30 - 2.25 * (k + 1) / 9
        y = (y0 + y1) / 2
        timber(a, (0.0, y, top(y) + 0.008), (4.0, y, top(y) + 0.008), (y0 - y1) * math.hypot(1, fall) - 0.003, 0.018, "KeepBoard", ("board", k), up=up, bevel=0.003, wear=0.002, bow=0.0, seg=0.7, tone=rng(a.name, "b", k).uniform(0.34, 0.6))
    around = ((-0.004, -1.90), (4.004, -1.90), (4.004, 0.306), (-0.004, 0.306))          # between the boards and the shingles
    closed_sheet(a, [(x, y, top(y) + 0.030) for x, y in around], [(x, y, top(y) + 0.072) for x, y in around], "KeepShingle")
    g = rng(a.name, "shingles")
    for layer in range(5):                               # the edge: five layers of split shingles
        x = 0.0
        while x < 3.995:
            w = min(g.uniform(0.07, 0.15), 4.0 - x)
            y = -1.955 - 0.012 * layer + g.uniform(-0.012, 0.012)
            z = top(-1.95) + 0.026 + 0.017 * layer
            p = np.array([x + w / 2, y, z + g.uniform(-0.002, 0.002)])
            timber(a, p, p - way * 0.42, w - 0.004, 0.015, "KeepShingle", ("edge", layer, round(x, 3)), up=up, bevel=0.002, wear=0.001, bow=0.0, seg=0.5, tone=g.uniform(0.2, 0.75))
            x += w
    rows = 11
    for r in range(rows):                                # the surface: rows of shingles, held down by stones as on a mountain house
        y0 = -1.70 + 0.185 * r
        x = 0.0
        while x < 3.995:
            w = min(g.uniform(0.10, 0.21), 4.0 - x)
            lift = 0.105 - 0.0
            a0 = np.array([x, y0 - 0.06, top(y0 - 0.06) + lift + 0.012 + g.uniform(0, 0.005)])
            a1 = np.array([x, min(y0 + 0.22, 0.31), top(min(y0 + 0.22, 0.31)) + lift])
            P = np.stack([np.stack([a0, a1]), np.stack([a0 + [w - 0.004, 0, 0], a1 + [w - 0.004, 0, 0]])])
            t = g.uniform(0.2, 0.8)
            uv = grain_uv("KeepShingle", P[..., 1], P[..., 0] - x - w / 2, (a.name, r, round(x, 3)))
            ribbon(a, P, "KeepShingle", tone=t, uv=uv)
            face = np.stack([np.stack([a0 - [0, 0, 0.014], a0]), np.stack([a0 + [w - 0.004, 0, -0.014], a0 + [w - 0.004, 0, 0]])])
            ribbon(a, face, "KeepShingle", tone=t * 0.6, uv=uv)
            x += w
    for y in (-1.45, -0.62):
        log(a, (0.0, y, top(y) + 0.155), (4.0, y, top(y) + 0.155), 0.032, 0.030, "KeepShingle", ("pole", y), sides=(8, 6, 4), bow=0.0015)
        for k in range(6):
            h = rng(a.name, "stone", y, k)
            s = h.uniform(0.17, 0.27)
            rock(a, (0.35 + 0.66 * k + h.uniform(-0.1, 0.1), y + 0.10, top(y + 0.10) + 0.135 + s * 0.22), (s, s * 0.8, s * 0.55), "KeepStone", ("stone", y, k), (4, 3, 2), cuts=6)
    for x, flip in ((0.0, True), (4.0, False)):          # the ends, where the next piece joins
        P = np.array([[(x, y, top(y) + z) for z in (0.0, 0.106)] for y in (-1.93, 0.309)])
        ribbon(a, P, "KeepShingle", tone=0.2, flip=flip)
    ribbon(a, np.array([[(x, 0.309, top(0.309) + z) for z in (-0.01, 0.1035)] for x in (4.0, 0.0)]), "KeepShingle", tone=0.2)
    a.weather_moss(0.5, 1.3)
    a.ucx_hull([(x, y, top(y) + z) for x in (0.0, 4.0) for y in (-2.0, 0.30) for z in (-0.08, 0.20)])


KIT = {
    "SM_RoomKeepStoneWall_A": (stone_wall, "left end at the foot of the face, along +X, face to -Y, 4.8 m high"),
    "SM_RoomKeepStoneWall_B": (stone_wall, "as StoneWall_A, other stones"),
    "SM_RoomKeepStoneCorner_A": (stone_corner, "outer corner at its foot, one arm along +X (face to -Y), one along +Y (face to -X), 3 m each"),
    "SM_RoomKeepStoneEnd_A": (stone_end(False), "left end of a wall that stands open: corner at its foot, wall along +X (face to -Y) up to 3 m, return along +Y (face to -X) 2.6 m"),
    "SM_RoomKeepStoneEnd_B": (stone_end(True), "right end: corner at its foot, wall along -X (face to -Y) from -3 m, return along +Y (face to +X) 2.6 m"),
    "SM_RoomKeepRamp_A": (stone_ramp, "middle of the foot on the ground, rises along +X to 1.2 m at 4 m, 6 m wide about the axis"),
    "SM_RoomKeepPost_A": (post, "centre on the floor, 3.6 m high"),
    "SM_RoomKeepGreatPost_A": (great_post(False), "centre on a floor of planks, 4.5 m high"),
    "SM_RoomKeepGreatPost_B": (great_post(True), "as A on its foundation stone, for earth floors and gates"),
    "SM_RoomKeepGreatPost_C": (pillar, "centre on a floor of planks, 1 m thick, 4.5 m high, planks round a core with iron hoops"),
    "SM_RoomKeepBeam_A": (beam_bent, "left end, its underside at 0, 6 m along +X"),
    "SM_RoomKeepBeam_B": (beam_square, "left end, its underside at 0, 4 m along +X"),
    "SM_RoomKeepCeiling_A": (ceiling, "left front corner, its underside at 0, 4 m along +X, 2 m along +Y"),
    "SM_RoomKeepWall_A": (wall_boards, "middle of the left post on the floor, 2 m along +X, outer side to -Y"),
    "SM_RoomKeepWall_B": (wall_plaster, "middle of the left post on the floor, 2 m along +X, outer side to -Y"),
    "SM_RoomKeepHeader_A": (header(1, (0, 2)), "as a wall (pivot on the floor), closes 2.4 to 3.6 m; use A, C and D in turn"),
    "SM_RoomKeepHeader_B": (header(2, (3, 12, 5, 8)), "as A, 4 m, above Opening_A and Fusuma_B"),
    "SM_RoomKeepHeader_C": (header(1, (4, 6)), "as A, other plaster"),
    "SM_RoomKeepHeader_D": (header(1, (8, 10)), "as A, other plaster"),
    "SM_RoomKeepOpening_A": (opening, "middle of the left post on the floor, 4 m along +X, 3 m clear"),
    "SM_RoomKeepWindow_A": (window(True), "middle of the left post on the floor, 2 m along +X, shutter 1.1 m out to -Y without collision: keep 1.2 m of ground before it free of people"),
    "SM_RoomKeepWindow_B": (window(False), "as A without the shutter, for galleries and yards"),
    "SM_RoomKeepFusuma_A": (fusuma_plain, "middle of the left post on the floor, 2 m along +X"),
    "SM_RoomKeepFusuma_B": (fusuma_painted, "middle of the left post on the floor, 4 m along +X, painting to -Y"),
    "SM_RoomKeepScreen_A": (folding_screen, "centre on the floor, 3.4 m along X in folds, 1.72 m high, painting to -Y"),
    "SM_RoomKeepShoji_A": (_shoji(True), "middle of the left post on the floor, 2 m along +X, lattice to -Y, lit"),
    "SM_RoomKeepShoji_B": (_shoji(False), "as A, dark"),
    "SM_RoomKeepFloor_A": (floor(0), "centre, its upper face at 0, 4 m along X, 2 m along Y"),
    "SM_RoomKeepFloor_B": (floor(1), "as A, other planks"),
    "SM_RoomKeepTatami_A": (tatami(0), "centre, its upper face at 0, 2 m along X, 1 m along Y"),
    "SM_RoomKeepTatami_B": (tatami(1), "as A, trodden elsewhere"),
    "SM_RoomKeepShelf_A": (shelf, "centre on the floor, along X, readable from both sides"),
    "SM_RoomKeepShelf_B": (cabinet, "centre on the floor, along X, front to -Y"),
    "SM_RoomKeepShelfBroken_A": (shelf_broken(0), "as Shelf_A, shot to pieces, no collision"),
    "SM_RoomKeepShelfBroken_B": (shelf_broken(1), "as Shelf_B, shot to pieces, no collision"),
    "SM_RoomKeepBooks_A": (books_low, "centre on the floor, along X, knee-high"),
    "SM_RoomKeepBooks_B": (books_high, "centre on the floor, along X, hip-high"),
    "SM_RoomKeepPages_A": (pages(0), "middle of the foot of the wall behind it (y = 0), along X, no collision"),
    "SM_RoomKeepPages_B": (pages(1), "centre on the floor, no collision"),
    "SM_RoomKeepPages_C": (pages(2), "centre on the floor, no collision"),
    "SM_RoomKeepPageWall_A": (page_wall(0), "middle of the foot of the wall behind it (y = 0), 2 m along X, 3.5 m high, front to -Y"),
    "SM_RoomKeepPageWall_B": (page_wall(1), "as A, lower in the middle"),
    "SM_RoomKeepPageStack_A": (page_stack, "centre on the floor, 1.9 m along X, stands free, 1.8 m high"),
    "SM_RoomKeepPageStack_B": (page_neat, "centre on the floor, 1 m along X, stands free, 0.94 m high, exactly aligned"),
    "SM_RoomKeepPageFloor_A": (page_floor(0), "centre on the planks, 4 x 4 m, 5 to 8 cm deep, no collision"),
    "SM_RoomKeepPageFloor_B": (page_floor(1), "as A, other leaves"),
    "SM_RoomKeepPillow_A": (pillow, "centre on the floor, along X, no collision"),
    "SM_RoomKeepSauceJar_A": (sauce_jar, "centre on what it stands on; the middle of its stopper, SM_Plug_A, at z = 0.200"),
    "SM_RoomKeepEarthFloor_A": (earth_floor, "middle of a house of 5.46 m (Minka_B) on the ground; nothing solid"),
    "SM_RoomKeepScorch_A": (scorch, "centre on the planks, no collision"),
    "SM_RoomKeepAndon_A": (andon(True), "centre on the floor, lit"),
    "SM_RoomKeepAndon_B": (andon(False), "as A, out"),
    "SM_RoomKeepLampStand_A": (lamp_stand, "centre on the floor, lit, flame at 1.05 m"),
    "SM_RoomKeepBrazier_A": (brazier, "centre on the floor"),
    "SM_RoomKeepDesk_A": (desk, "centre on the floor, along X, the writer sits at -Y"),
    "SM_RoomKeepScroll_A": (hanging_scroll(0), "on the floor below it, wall at y = 0 behind it"),
    "SM_RoomKeepScroll_B": (hanging_scroll(1), "as A, another picture"),
    "SM_RoomKeepWeaponRack_A": (weapon_rack, "centre on the floor, along X, wall at y = +0.24"),
    "SM_RoomKeepWeaponRack_B": (weapon_rack_empty, "as A, empty"),
    "SM_RoomKeepBell_A": (bell, "centre on the floor, along X, rope at +X"),
    "SM_RoomKeepStair_A": (stair_low, "middle of the foot on the floor, rises along +X to 2.06 m at 3 m, landing to 5 m, 3 m wide"),
    "SM_RoomKeepStair_B": (stair_high, "middle of its foot (on the landing, z = 2.06, or on the floor before a platform), rises along +X by 2.06 m at 3 m, where the upper floor begins; 3 m wide, its edge 4 m"),
    "SM_RoomKeepStair_C": (stair_worn, "middle of its foot on the floor, rises along +X by 1.2 m at 2.7 m, where a platform begins; 3 m wide, without an edge of its own"),
    "SM_RoomKeepEdge_A": (edge, "left end of the line where an upper floor begins, at its height; 2 m along +X, floor to +Y, the edge itself to -Y"),
    "SM_RoomKeepRail_A": (rail, "as Edge_A, on it"),
    "SM_RoomKeepRailPost_A": (rail_post, "centre of the post at the height of the floor, 0.06 m outside the line where the floor begins"),
    "SM_RoomKeepStage_A": (stage_front, "as a wall: middle of the left post on the lower floor, 2 m along +X, face to -Y, 2.06 m high; Post_A at z = -1.56 beside it"),
    "SM_RoomKeepSandEdge_A": (sand_edge, "left end, along +X, sand to -Y, kerb and gutter to +Y"),
    "SM_RoomKeepSandEdge_B": (sand_corner, "inner corner of the kerb, sand to -X and -Y"),
    "SM_RoomKeepLantern_A": (stone_lantern, "centre on the ground, 1.95 m, lit"),
    "SM_RoomKeepVeranda_A": (veranda, "wall of the house at its left post on the ground, 4 m along +X, court to -Y, floor at 0.45 m"),
    "SM_RoomKeepEaves_A": (eaves, "as the wall below it, on top of the header, 4 m along +X, court to -Y"),
}


# Files ----------------------------------------------------------------------------------------------------------------------------------------------
def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def licences():
    """One row for every binary file of the kit; all of them are our own work."""
    today, rows = datetime.date.today().isoformat(), []
    files = [(FBX / (name + ".fbx"), "SourceArt/rooms/scripts/build_room_kit.py") for name in KIT] + [(path, "SourceArt/rooms/scripts/room_kit_keep.py") for path in sorted(TEXTURES.glob("T_Keep*.jpg"))]
    for path, maker in files:
        rows.append(dict(path=path.relative_to(ROOT).as_posix(), source_url=maker, author="Hatanashi project", licence="Original", sha256=sha256(path), date=today))
    with TABLE.open(encoding="utf-8", newline="") as stream:
        reader = csv.DictReader(stream)
        fields, kept = reader.fieldnames, list(reader)
    known = {(row["path"], row["sha256"]): row["date"] for row in kept}
    rows = sorted((dict(row, date=known.get((row["path"], row["sha256"]), row["date"])) for row in rows), key=lambda row: row["path"])
    mine = {row["path"] for row in rows}
    kept = [row for row in kept if row["path"] not in mine and not Path(row["path"]).name.startswith(("SM_RoomKeep", "T_Keep")) or row["path"].startswith("Content/")]
    place = next((i for i, row in enumerate(kept) if row["path"].startswith("Content/")), len(kept))        # generated files stay at the end
    with TABLE.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fields, lineterminator="\n")
        writer.writeheader()
        writer.writerows(kept[:place] + rows + kept[place:])
    print("%d rows" % len(rows))


# What the rooms and the rules rely on: mesh -> (axis, "low" or "top", least, most) in metres.
MEASURES = {
    "SM_RoomKeepStoneWall_A": [("top", 4.70, 4.90)], "SM_RoomKeepStoneWall_B": [("top", 4.70, 4.90)], "SM_RoomKeepStoneCorner_A": [("top", 4.70, 4.90)], "SM_RoomKeepRamp_A": [("y", 5.9, 6.15)],
    "SM_RoomKeepPost_A": [("top", 3.59, 3.61), ("x", 0.23, 0.26)], "SM_RoomKeepGreatPost_A": [("x", 0.58, 0.64), ("top", 4.4, 4.6)], "SM_RoomKeepGreatPost_B": [("x", 0.85, 1.10), ("top", 4.4, 4.6)],
    "SM_RoomKeepGreatPost_C": [("x", 0.98, 1.06), ("top", 4.4, 4.6)], "SM_RoomKeepScreen_A": [("x", 3.35, 3.50), ("y", 0.20, 0.34), ("top", 1.70, 1.74)],
    "SM_RoomKeepWall_A": [("x", 1.76, 1.82), ("top", 2.38, 2.45)], "SM_RoomKeepWall_B": [("x", 1.76, 1.82), ("top", 2.38, 2.45)], "SM_RoomKeepHeader_A": [("low", 2.39, 2.41), ("top", 3.55, 3.61)], "SM_RoomKeepHeader_B": [("low", 2.39, 2.41), ("top", 3.55, 3.61), ("x", 3.76, 3.82)],
    "SM_RoomKeepHeader_C": [("low", 2.39, 2.41), ("top", 3.55, 3.61)], "SM_RoomKeepHeader_D": [("low", 2.39, 2.41), ("top", 3.55, 3.61)], "SM_RoomKeepWindow_B": [("y", 0.10, 0.22), ("top", 2.38, 2.45)],
    "SM_RoomKeepStoneEnd_A": [("top", 4.70, 4.90)], "SM_RoomKeepStoneEnd_B": [("top", 4.70, 4.90)], "SM_RoomKeepStage_A": [("top", 1.90, STAIR[2])], "SM_RoomKeepEdge_A": [("x", 1.99, 2.01), ("top", -0.002, 0.002)],
    "SM_RoomKeepRail_A": [("top", 0.80, 0.92)], "SM_RoomKeepRailPost_A": [("top", 0.94, 0.97)],
    "SM_RoomKeepOpening_A": [("x", 3.76, 3.84)], "SM_RoomKeepFusuma_B": [("x", 3.76, 3.84)], "SM_RoomKeepFusuma_A": [("x", 1.76, 1.82)], "SM_RoomKeepShoji_A": [("x", 1.76, 1.82)],
    "SM_RoomKeepFloor_A": [("x", 3.99, 4.01), ("y", 1.98, 2.01), ("top", -0.002, 0.002)], "SM_RoomKeepFloor_B": [("x", 3.99, 4.01), ("top", -0.002, 0.002)],
    "SM_RoomKeepTatami_A": [("x", 1.99, 2.01), ("y", 0.99, 1.01), ("top", -0.002, 0.002)], "SM_RoomKeepTatami_B": [("x", 1.99, 2.01), ("top", -0.002, 0.002)],
    "SM_RoomKeepShelf_A": [("x", 1.85, 2.05), ("top", 1.64, 1.90)], "SM_RoomKeepShelf_B": [("x", 1.85, 2.05), ("top", 1.64, 1.90)],
    "SM_RoomKeepShelfBroken_A": [("top", 0.30, 0.64)], "SM_RoomKeepShelfBroken_B": [("top", 0.30, 0.64)],
    "SM_RoomKeepStair_A": [("x", 5.0, 5.3), ("y", 2.95, 3.06)], "SM_RoomKeepStair_B": [("y", 3.98, 4.02)], "SM_RoomKeepStair_C": [("y", 2.95, 3.06), ("top", 2.10, 2.20)], "SM_RoomKeepVeranda_A": [("x", 3.95, 4.15), ("top", 0.44, 0.46)],
    "SM_RoomKeepPageWall_A": [("x", 1.95, 2.10), ("top", 3.44, 3.58)], "SM_RoomKeepPageStack_A": [("top", 1.70, 1.90)], "SM_RoomKeepBeam_A": [("low", -0.03, 0.03)], "SM_RoomKeepBeam_B": [("low", -0.01, 0.01)], "SM_RoomKeepLantern_A": [("top", 1.9, 2.0)],
}
PASSABLE = ("SM_RoomKeepShelfBroken_A", "SM_RoomKeepShelfBroken_B", "SM_RoomKeepPages_A", "SM_RoomKeepPages_B", "SM_RoomKeepPages_C", "SM_RoomKeepPillow_A", "SM_RoomKeepPageFloor_A", "SM_RoomKeepPageFloor_B", "SM_RoomKeepScorch_A", "SM_RoomKeepEarthFloor_A", "SM_RoomKeepScroll_A", "SM_RoomKeepScroll_B")
MOST_MB = 20.0


def check_measures(manifest):
    bad = ["%s is missing" % name for name in KIT if name not in manifest]
    for name, tests in MEASURES.items():
        entry = manifest.get(name)
        for axis, least, most in tests if entry else ():
            value = entry["min_m"][2] + entry["size_m"][2] if axis == "top" else entry["min_m"][2] if axis == "low" else entry["size_m"]["xyz".index(axis)]
            if not least <= value <= most:
                bad.append("%s: %s is %.3f m, not %.3f to %.3f" % (name, axis, value, least, most))
    for name, entry in manifest.items():
        if (name in PASSABLE) == bool(entry["collision_hulls"]):
            bad.append("%s: %d hulls" % (name, entry["collision_hulls"]))
    size = sum(f.stat().st_size for f in list(FBX.glob("SM_RoomKeep*.fbx")) + list(TEXTURES.glob("T_Keep*"))) / 1e6
    print("keep kit: %d meshes, %d triangles, %.1f MB" % (len(manifest), sum(e["triangles"][0] for e in manifest.values()), size))
    if size > MOST_MB:
        bad.append("%.1f MB, the kit may take %d" % (size, MOST_MB))
    return bad


def check_levels():
    """Where feet arrive on the stairs in the finished files, against the floor above: the first stairs of this kit ended 1.12 m below it."""
    import bpy
    tops = {}
    for name in ("Stair_A", "Stair_B", "Ceiling_A"):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.wm.fbx_import(filepath=str(FBX / ("SM_RoomKeep%s.fbx" % name)))
        for o in bpy.data.objects:
            if o.type != "MESH" or o.name.startswith("UCX_") != (name == "Ceiling_A"):
                continue
            for p in o.data.polygons:
                turn = o.matrix_world.to_3x3().normalized()
                if (turn @ p.normal).z > 0.98 and (name == "Ceiling_A" or "KeepFloor" in o.data.materials[p.material_index].name):
                    tops[name] = max(tops.get(name, -9.0), max((o.matrix_world @ o.data.vertices[i].co).z for i in p.vertices))
    floor = POST + BEAM + tops["Ceiling_A"]
    print("stairs: landing at %.3f m, head at %.3f m, floor above at %.3f m" % (tops["Stair_A"], tops["Stair_A"] + tops["Stair_B"], floor))
    return [] if abs(tops["Stair_A"] - STAIR[2]) < 0.006 and abs(tops["Stair_A"] + tops["Stair_B"] - floor) < 0.010 else ["the stairs end at %.3f m, the floor above lies at %.3f m" % (tops["Stair_A"] + tops["Stair_B"], floor)]


def two_sided():
    """Materials whose back faces the engine draws."""
    art = json.loads((ROOT / "SourceArt" / "materials.json").read_text(encoding="utf-8"))["materials"]
    own = {**json.loads((ROOMS / "shared.json").read_text(encoding="utf-8"))["materials"], **MATERIALS}

    def ask(name, table):
        entry = table.get(name) or art.get(name, {})
        if "two_sided" in entry or "from" not in entry:
            return entry.get("two_sided", False)
        return ask(entry["from"], {} if entry["from"] == name else table)
    return {name for name in {**art, **own} if ask(name, own)}


# Pictures in Blender. Nothing here goes into the game ------------------------------------------------------------------------------------------------
NIGHT = 0.085                                        # how bright a lamp of the engine is drawn: its eye is used to the dark


def _looks():
    """Every material by name, as the engine has it: "from" is resolved, textures are files."""
    art = json.loads((ROOT / "SourceArt" / "materials.json").read_text(encoding="utf-8"))["materials"]
    own = {**json.loads((ROOMS / "shared.json").read_text(encoding="utf-8"))["materials"], **MATERIALS}

    def ask(name, table):
        entry = table.get(name) or art[name]
        if "from" not in entry:
            return dict(entry)
        base = ask(entry["from"], {} if entry["from"] == name else table)
        return {**base, **{k: v for k, v in entry.items() if k != "from"}}
    looks = {name: ask(name, own) for name in {**art, **own}}
    for look in looks.values():
        look["files"] = {}
        for slot, file in look.get("textures", {}).items():
            for folder in (TEXTURES, ROOT / "SourceArt" / "textures"):
                for end in (".jpg", ".png"):
                    if (folder / (file + end)).exists():
                        look["files"].setdefault(slot, folder / (file + end))
    return looks


def _material(name, look, power=1.0):
    """The formula of M_RoomSurface (Tools/Editor/import_assets.py) in nodes of Cycles. A face has no back unless the material has two sides."""
    import bpy
    import hata_materials
    m, mix = hata_materials._math, hata_materials._mix
    made = bpy.data.materials.new(name + "_seen")
    made.use_nodes = True
    t = made.node_tree
    t.nodes.clear()
    node = lambda kind: t.nodes.new("ShaderNode" + kind)
    link = t.links.new
    out, bsdf, colour = node("OutputMaterial"), node("BsdfPrincipled"), node("VertexColor")
    colour.layer_name = "Mask"
    split = node("SeparateColor")
    link(colour.outputs[0], split.inputs[0])
    maps = {slot: hata_materials._image(t, str(file), slot == "D") for slot, file in look["files"].items()}
    base = mix(t, 1.0, maps["D"].outputs[0], tuple(look["tint"][:3]), "MULTIPLY") if "D" in maps else tuple(look["tint"][:3])
    v = look.get("tone_variation", 0.0)
    grey = node("CombineColor")
    for socket in grey.inputs[:3]:
        link(m(t, "MULTIPLY_ADD", split.outputs[2], 2 * v, 1 - v), socket)
    base = mix(t, 1.0, base, grey.outputs[0], "MULTIPLY")
    rough = None
    if "ORM" in maps:
        pack = node("SeparateColor")
        link(maps["ORM"].outputs[0], pack.inputs[0])
        occlusion, rough, metal = pack.outputs
        dirt = split.outputs[0]
        if "worn" in look:
            base = mix(t, m(t, "MULTIPLY_ADD", dirt, 7.0, -4.2, clamp=True), base, tuple(look["worn"]))
        else:
            splash = m(t, "MULTIPLY", m(t, "MULTIPLY_ADD", dirt, 2.2, -0.62, clamp=True), m(t, "MINIMUM", m(t, "MULTIPLY", dirt, 6.0), 0.9))
            base = mix(t, splash, base, hata_materials.DIRT)
            base = mix(t, m(t, "MULTIPLY", split.outputs[1], 0.85), base, hata_materials.MOSS)
        base = mix(t, 0.7, base, mix(t, occlusion, (0.25, 0.25, 0.25), (1.0, 1.0, 1.0)), "MULTIPLY")
        link(m(t, "MULTIPLY", rough, look.get("roughness_scale", 1.0), clamp=True), bsdf.inputs["Roughness"])
        if "metallic" in look:
            bsdf.inputs["Metallic"].default_value = look["metallic"]
        else:
            link(metal, bsdf.inputs["Metallic"])
    else:
        bsdf.inputs["Roughness"].default_value = min(1.0, look.get("roughness_scale", 1.0))
    link(base, bsdf.inputs["Base Color"])
    if "N" in maps and look.get("normal_strength", 1.0) > 0:
        flip, join, bump = node("SeparateColor"), node("CombineColor"), node("NormalMap")
        link(maps["N"].outputs[0], flip.inputs[0])
        link(flip.outputs[0], join.inputs[0])
        link(m(t, "SUBTRACT", 1.0, flip.outputs[1]), join.inputs[1])
        link(flip.outputs[2], join.inputs[2])
        bump.inputs[0].default_value = look.get("normal_strength", 1.0)
        link(join.outputs[0], bump.inputs[1])
        link(bump.outputs[0], bsdf.inputs["Normal"])
    glow = look.get("emission")
    if glow and glow[3]:
        bsdf.inputs["Emission Color"].default_value = (*glow[:3], 1)
        strength = glow[3] * NIGHT * power
        if strength > 30:
            strength = 30
        if rough is not None:
            link(m(t, "MULTIPLY", m(t, "MULTIPLY", rough, rough), strength), bsdf.inputs["Emission Strength"])
        else:
            bsdf.inputs["Emission Strength"].default_value = strength
    last = bsdf.outputs[0]
    if look.get("translucent"):
        thin, blend = node("BsdfTranslucent"), node("MixShader")
        blend.inputs[0].default_value = look["translucent"]
        link(base, thin.inputs[0])
        link(last, blend.inputs[1])
        link(thin.outputs[0], blend.inputs[2])
        last = blend.outputs[0]
    if not look.get("two_sided"):
        choose, glass, where = node("MixShader"), node("BsdfTransparent"), node("NewGeometry")
        link(where.outputs["Backfacing"], choose.inputs[0])
        link(last, choose.inputs[1])
        link(glass.outputs[0], choose.inputs[2])
        last = choose.outputs[0]
    link(last, out.inputs[0])
    return made


class Stage:
    """A scene in Blender: puts pieces of any kit, people and lamps."""

    def __init__(self, samples, size, day=False):
        import bpy
        import hata_scene
        self.bpy, self.hs, self.looks, self.day = bpy, hata_scene, _looks(), day
        hata_scene.reset(samples, size)
        self.meshes, self.made = {}, {}

    def mesh(self, name):
        if name in self.meshes:
            return self.meshes[name]
        folder = FBX if (FBX / (name + ".fbx")).exists() else ROOT / "SourceArt" / "fbx"
        before = set(self.bpy.data.objects)
        self.bpy.ops.wm.fbx_import(filepath=str(folder / (name + ".fbx")), import_colors="LINEAR")
        new = [o for o in self.bpy.data.objects if o not in before]
        level = next(o for o in new if o.type == "MESH" and o.name.split(".")[0] == name + "_LOD0")
        mesh = level.data
        mesh.transform(level.matrix_world)
        for o in new:
            self.bpy.data.objects.remove(o)
        for i, material in enumerate(mesh.materials):
            key = material.name.split(".")[0]
            if key not in self.made:
                self.made[key] = _material(key, self.looks[key], 0.25 if self.day else 1.0)
            mesh.materials[i] = self.made[key]
        self.meshes[name] = mesh
        return mesh

    def put(self, name, x=0.0, y=0.0, yaw=0.0, z=0.0, scale=1.0):
        full = name if name.startswith("SM_") else "SM_RoomKeep" + name
        obj = self.bpy.data.objects.new(full, self.mesh(full))
        obj.location, obj.rotation_euler, obj.scale = (x, y, z), (0, 0, math.radians(yaw)), (scale,) * 3
        self.bpy.context.scene.collection.objects.link(obj)
        c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        for kind, at, watt, soft in (("Andon_A", (0, 0, 0.52), 34, 0.13), ("LampStand_A", (0.06, 0, 1.06), 26, 0.03), ("Lantern_A", (0, 0, 1.33), 30, 0.12), ("Brazier_A", (0, 0, 0.36), 5, 0.10)):
            if name == kind and not self.day:
                obj.visible_shadow = kind not in ("Andon_A", "Lantern_A")
                self.hs.light("POINT", (x + at[0] * c, y + at[0] * s, z + at[2]), None, watt, (1.0, 0.60, 0.29) if kind != "Brazier_A" else (1.0, 0.30, 0.07), soft)
        return obj

    def man(self, x, y, yaw, z=0.0):
        """The player's body, 1.63 m, standing."""
        from hata_character import Character
        who = Character((x, y, z), math.radians(yaw))
        for side, s in (("l", 1), ("r", -1)):
            who.limb("upperarm_" + side, "lowerarm_" + side, "hand_" + side, (s * 0.25, -0.05, 0.80), (s * 0.6, 0.6, -0.2))
        return who

    def dark(self, colour=(0.10, 0.16, 0.30), strength=0.02):
        world = self.bpy.data.worlds.new("Night")
        self.bpy.context.scene.world = world
        world.use_nodes = True
        node = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
        node.inputs[0].default_value, node.inputs[1].default_value = (*colour, 1), strength

    def ground(self, material, reach, z=-0.01, tile=1.0):
        mesh = self.bpy.data.meshes.new("ground")
        mesh.from_pydata([(-reach, -reach, z), (reach, -reach, z), (reach, reach, z), (-reach, reach, z)], [], [(0, 1, 2, 3)])
        uv = mesh.uv_layers.new(name="UVMap")
        for k, (u, v) in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))):
            uv.data[k].uv = (u * 2 * reach / tile, v * 2 * reach / tile)
        colour = mesh.color_attributes.new("Mask", "BYTE_COLOR", "CORNER")
        colour.data.foreach_set("color", np.tile([0.0, 0.0, 0.5, 1.0], 4).astype(np.float32))
        if material not in self.made:
            self.made[material] = _material(material, self.looks[material])
        mesh.materials.append(self.made[material])
        self.bpy.context.scene.collection.objects.link(self.bpy.data.objects.new("ground", mesh))

    def shot(self, path, eye, target, exposure, lens=23.0):
        self.hs.camera(eye, target, lens)
        self.bpy.context.scene.view_settings.exposure = exposure
        self.hs.render(path, "Blender preview of the keep kit - not a game screenshot")


def _views(folder, wanted):
    """One sheet of four views for each piece."""
    import bpy
    folder.mkdir(parents=True, exist_ok=True)
    wide, high = 800, 600
    for name in KIT:
        if wanted and not any(w in name for w in wanted):
            continue
        stage = Stage(48, (wide, high), day=True)
        stage.hs.world("HDRI_OvercastDay.hdr", 0.6, 1.0)
        obj = stage.put(name)
        V = np.empty(len(obj.data.vertices) * 3)
        obj.data.vertices.foreach_get("co", V)
        V = V.reshape(-1, 3)
        low, top = V.min(0), V.max(0)
        flat = top[2] < 0.02 or "Beam" in name or "Ceiling" in name or "Eaves" in name
        lift = 0.0
        if flat:                                         # floors and what hangs overhead are shown in the air
            lift = 0.05 - low[2] if top[2] < 0.02 else 3.6
            obj.location.z = lift
            low[2], top[2] = low[2] + lift, top[2] + lift
        low[2] = max(low[2], 0.0)
        c, size = (low + top) / 2, float(np.linalg.norm(top - low))
        plane = bpy.data.meshes.new("floor")
        plane.from_pydata([(-60, -60, 0), (60, -60, 0), (60, 60, 0), (-60, 60, 0)], [], [(0, 1, 2, 3)])
        dull = bpy.data.materials.new("floor")
        dull.use_nodes = True
        next(n for n in dull.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Base Color"].default_value = (0.085, 0.075, 0.062, 1)
        plane.materials.append(dull)
        bpy.context.scene.collection.objects.link(bpy.data.objects.new("floor", plane))
        stage.hs.light("SUN", (0, 0, 10), (4, 5, 4), 1.8, (1.0, 0.95, 0.88), angle=0.12)
        if size > 1.1:
            stage.man(top[0] + 0.55, min(0.3, c[1]), 200)
        slim = top[2] - low[2] > 2.5 * max(top[0] - low[0], top[1] - low[1]) and size < 3       # a lamp on a pole fills the height of the picture
        near = 1.75 if top[2] - low[2] > 2.2 else 2.0 if slim else 1.42 if size < 3 else 1.18
        below = "Ceiling" in name or "Eaves" in name or "Beam" in name
        ways = ((-0.62, -1.0, 0.45), (0.95, 0.85, 0.65), (0.05, -1.0, 0.10), (0.42, -0.75, 0.30)) if not below else ((-0.62, -1.0, 0.35), (0.95, 0.85, 0.65), (0.25, -0.8, -0.32), (0.62, -0.45, -0.30))
        out = np.ones((2 * high, 2 * wide, 4), np.float32)
        for k, d in enumerate(ways):
            d = np.array(d) / np.linalg.norm(d)
            far = max(size * near * (0.60 if k == 3 else 1.0), 0.7)
            aim = c + [0, 0, 0.30 * size] if slim and k == 3 else c - [0, 0, 0.05 * size if not below else 0]
            path = folder / ("_%s_%d.jpg" % (name, k + 1))
            stage.shot(path, aim + d * far, aim, -0.1, 40)
            image = bpy.data.images.load(str(path))
            image.colorspace_settings.name = "Non-Color"
            pixels = np.empty(wide * high * 4, np.float32)
            image.pixels.foreach_get(pixels)
            row, column = 1 - k // 2, k % 2
            out[row * high:(row + 1) * high, column * wide:(column + 1) * wide] = pixels.reshape(high, wide, 4)
            bpy.data.images.remove(image)
            path.unlink()
        sheet = bpy.data.images.new("sheet", 2 * wide, 2 * high)
        sheet.colorspace_settings.name = "Non-Color"
        sheet.pixels.foreach_set(out.ravel())
        sheet.filepath_raw, sheet.file_format = str(folder / (name + ".jpg")), "JPEG"
        sheet.save(quality=90)
        print("views", name, flush=True)


def _walls(stage, x0, y0, x1, y1, table, z=0.0):
    """Four walls of a room: table[side] is a list of pieces from the left, seen from inside; each piece 2 or 4 m."""
    for side, pieces in table.items():
        at = 0.0
        for turn, piece in enumerate(pieces):
            long = 4.0 if piece in ("Fusuma_B", "Opening_A") else 2.0
            inside = piece in ("Fusuma_B", "Shoji_A", "Shoji_B")           # these turn their front to the room
            x, y, yaw = {"back": (x0 + at, y1, 0), "right": (x1, y1 - at, -90), "front": (x1 - at, y0, 180), "left": (x0, y0 + at, 90)}[side]
            if not inside:
                a = math.radians(yaw)
                x, y, yaw = x + long * math.cos(a), y + long * math.sin(a), yaw + 180
            if piece:
                stage.put(piece, x, y, yaw, z)
            stage.put("Header_B" if long > 3 else "Header_" + "ACD"[turn % 3], x, y, yaw, z)
            at += long
    done = set()
    for side, pieces in table.items():
        at = 0.0
        for piece in list(pieces) + [None]:
            p = {"back": (x0 + at, y1), "right": (x1, y1 - at), "front": (x1 - at, y0), "left": (x0, y0 + at)}[side]
            if (round(p[0], 2), round(p[1], 2)) not in done:
                done.add((round(p[0], 2), round(p[1], 2)))
                stage.put("Post_A", *p, 0, z)
            at += 4.0 if piece in ("Fusuma_B", "Opening_A") else 2.0
    for x in np.arange(x0, x1 - 0.1, 4.0):               # the beams along the walls
        for y in (y0, y1):
            stage.put("Beam_B", min(x, x1 - 4), y, 0, z + POST)
    for y in np.arange(y0, y1 - 0.1, 4.0):
        for x in (x0, x1):
            stage.put("Beam_B", x, min(y, y1 - 4), 90, z + POST)


def _reading(folder, draft):
    """The room in which the lord has his books read to him, 12 x 12 m: mats in the middle, a gangway of planks round them."""
    stage = Stage(64 if draft else 260, (1280, 720) if draft else (1920, 1080))
    stage.dark((0.16, 0.17, 0.22), 0.10)
    _walls(stage, -6, -4, 6, 8, {"back": ["Wall_B", "Wall_B", "Fusuma_B", "Fusuma_A", "Wall_B"], "right": ["Wall_A", "Window_A", "Wall_A", "Window_A", "Wall_A", "Wall_A"], "left": ["Wall_A", "Shoji_A", "Shoji_B", "Shoji_A", "Wall_B", "Wall_A"], "front": ["Wall_A"] * 6})
    for k, (x, y, yaw) in enumerate([(sx * 5, y, 90 + 180 * (y > 3)) for sx in (-1, 1) for y in (-2, 2, 6)] + [(x, y, 180 * (x > 0)) for x in (-2, 2) for y in (-3, 5, 7)]):
        stage.put("Floor_B" if k % 3 == 1 else "Floor_A", x, y, yaw)
    for i in range(-2, 2):
        for j in range(0, 6):
            stage.put("Tatami_A" if (i + j) % 2 else "Tatami_B", 2 * i + 1.0, -1.5 + j, 180 if (i * 3 + j) % 4 < 2 else 0)
    for x in (-4, 4):
        for y in (-2, 4):
            stage.put("Post_A", x, y)
    for y in (-2, 4):
        stage.put("Beam_A", -6.0, y, 0, POST)
        stage.put("Beam_A", 0.0, y, 0, POST)
    for x in (-6, -2, 2):
        for y in range(-4, 8, 2):
            stage.put("Ceiling_A", x, y, 0, POST + BEAM)
    for name, x, y, yaw in (("Desk_A", 0.75, 1.55, 180), ("Andon_A", 1.75, 1.85, 20), ("Andon_A", -3.3, 3.2, 0), ("LampStand_A", 3.3, 3.5, 140), ("Shelf_A", 5.45, 5.4, 90), ("Shelf_B", 5.45, 3.3, -90), ("Shelf_A", 5.45, 1.2, -90), ("Books_B", -2.9, 0.3, 70),
                            ("Books_A", 2.9, 0.4, 100), ("Brazier_A", -1.1, 1.0, 0), ("Pages_C", -0.7, -0.9, 0), ("Books_A", -4.9, 7.2, 0), ("Scroll_A", -4.95, 7.93, 0), ("Andon_A", -5.2, 5.6, 0), ("Andon_A", 3.0, -1.4, 0), ("Pages_B", 3.7, 7.0, 0), ("LampStand_A", 2.0, 6.9, 200)):
        stage.put(name, x, y, yaw)
    stage.man(-0.35, -0.9, 190)
    stage.man(1.2, 3.6, 10)
    for y in (0.0, 4.0 - 0.3):                           # what stands behind the paper windows and the moon outside the bars
        stage.hs.light("AREA", (-6.6, y, 1.6), (-5.0, y, 1.3), 10, (1.0, 0.64, 0.34), 1.2)
    stage.hs.light("SUN", (20, 0, 10), (13.0, 2.0, 5.0), 0.5, (0.42, 0.60, 1.0), angle=0.01)
    stage.shot(folder / ("reading%s.jpg" % ("_draft" if draft else "")), (-0.90, -3.75, 2.56), (0.40, 3.0, 0.95), 1.35)


def _shelves(folder, draft):
    """The corridor of registers: two rows of shelves, 3.4 m apart, between posts."""
    stage = Stage(64 if draft else 260, (1280, 720) if draft else (1920, 1080))
    stage.dark((0.16, 0.17, 0.22), 0.12)
    _walls(stage, -4, -6, 4, 14, {"left": ["Wall_A", "Wall_B"] * 5, "right": ["Wall_B", "Window_A", "Wall_A", "Wall_B", "Window_A", "Wall_A", "Wall_B", "Window_A", "Wall_A", "Wall_B"], "back": ["Wall_B", "Fusuma_B", "Wall_B"]})
    for x in (-2, 2):
        for y in range(-5, 14, 2):
            stage.put("Floor_A" if (x + y) % 4 else "Floor_B", x, y, 0 if (x * y) % 3 else 180)
    for x in range(-4, 4, 4):
        for y in range(-6, 14, 2):
            stage.put("Ceiling_A", x, y, 0, POST + BEAM)
    for y in range(-4, 14, 4):
        stage.put("Beam_B", -4, y, 0, POST)
        stage.put("Beam_B", 0, y, 0, POST)
        for x in (-2.0, 2.0):
            stage.put("Post_A", x, y)
    for k, (name, x, y, yaw) in enumerate((("Shelf_A", -2.05, -2.0, 90), ("Shelf_B", 2.05, -2.1, -90), ("Shelf_A", -2.05, 2.0, 90), ("Shelf_A", 2.05, 1.9, -92), ("ShelfBroken_A", 1.75, 6.0, 84), ("Shelf_B", -2.05, 6.1, 90), ("Shelf_A", -2.05, 10.0, 90), ("Shelf_B", 2.05, 10.0, -90),
                                      ("Books_B", -1.55, 4.1, 88), ("Books_A", 2.6, 4.2, 80), ("Pages_C", 0.5, 4.6, 30), ("Andon_A", -1.35, 0.45, 10), ("LampStand_A", 1.45, 7.9, 200), ("Andon_A", 1.45, -0.35, 0), ("Pages_A", -3.9, 4.0, 90), ("Books_A", -1.5, 7.9, 95), ("Andon_A", -1.4, 12.2, 0), ("ShelfBroken_B", 0.2, 11.0, 20),
                                      ("LampStand_A", -1.4, 4.9, 30), ("Andon_A", -3.2, -4.9, 0), ("Andon_A", 1.4, -4.6, 0), ("LampStand_A", 1.4, 12.6, 200), ("Andon_A", 3.2, 4.9, 0))):
        stage.put(name, x, y, yaw)
    stage.man(-0.35, -1.0, 185)
    stage.man(0.35, 5.6, 10)
    stage.hs.light("SUN", (20, 0, 10), (13.0, 2.0, 5.0), 0.5, (0.42, 0.60, 1.0), angle=0.01)
    stage.shot(folder / ("shelves%s.jpg" % ("_draft" if draft else "")), (0.25, -5.5, 2.56), (-0.15, 3.0, 0.95), 1.35)


def _hall(folder, draft):
    """The great stairs, 16 x 20 m: a platform of 2.06 m along the back, two single flights up to it, the outer walls on the same height all round, great posts through both levels."""
    stage = Stage(64 if draft else 260, (1280, 720) if draft else (1920, 1080))
    stage.dark((0.16, 0.17, 0.22), 0.12)
    up, front = STAIR[2], 10.0
    _walls(stage, -8, -2, 8, 16, {"left": ["Wall_A", "Window_A", "Wall_B", "Wall_A", "Window_A", "Wall_B", "Wall_A", "Window_A", "Wall_B"], "right": ["Wall_B", "Window_A", "Wall_A", "Wall_B", "Window_A", "Wall_A", "Wall_B", "Window_A", "Wall_A"], "back": ["Wall_B", "Wall_A", "Fusuma_B", "Fusuma_B", "Wall_A", "Wall_B"], "front": ["Wall_A", "Wall_B"] * 4}, up)
    for y in np.arange(-2, front - 0.1, 2.0):            # the foot of the walls round the lower floor
        stage.put("Stage_A", -8, y, 90)
        stage.put("Stage_A", 8, y + 2, -90)
        for x in (-8, 8):
            stage.put("Post_A", x, y, 0, up - POST - 0.02)
    for x in np.arange(-8, 7.9, 2.0):
        stage.put("Stage_A", x + 2, -2, 180)
        stage.put("Post_A", x, -2, 0, up - POST - 0.02)
        stage.put("Stage_A", x, front, 0)                # the front of the platform
        stage.put("Post_A", x, front, 0, up - POST - 0.02)
        if abs(abs(x + 1) - 4) > 2:
            stage.put("Edge_A", x, front, 0, up)
            stage.put("Rail_A", x, front, 0, up)
            for q in (x, x + 2):
                stage.put("RailPost_A", q if abs(q) < 7.9 else q * 0.977, front + RAIL, 0, up)
    stage.put("Post_A", 8, front, 0, up - POST - 0.02)
    for x in (-4, 4):
        stage.put("Stair_B", x, front - STAIR[0], 90)
    for k, x in enumerate((-6, -2, 2, 6)):
        for y in range(-1, int(front), 2):
            stage.put("Floor_A" if (k + y // 2) % 2 else "Floor_B", x, y, 180 * ((k * 3 + y) % 4 == 0))
        for y in range(int(front) + 1, 16, 2):
            stage.put("Floor_B" if (k + y // 2) % 2 else "Floor_A", x, y, 180 * ((k * 3 + y) % 4 == 1), up)
    for y in (2, 6, 10, 14):
        for x in (-8, -4, 0, 4):
            stage.put("Beam_B", x, y, 0, up + POST)
    for x in range(-8, 8, 4):
        for y in range(-2, 16, 2):
            stage.put("Ceiling_A", x, y, 0, up + POST + BEAM)
    for x, y in ((-2, 6), (2, 6), (-2, 14), (2, 14)):            # one trunk through both levels: 0.8 m thick
        stage.put("GreatPost_A", x, y, 25 * x + 9 * y, 0.0, 1.35)
    for name, x, y, yaw, z in (("LampStand_A", 0.9, 8.9, 100, 0.0), ("Andon_A", -6.6, 3.0, 0, 0.0), ("Andon_A", 6.7, 6.0, 20, 0.0), ("LampStand_A", -1.2, 12.6, 0, up), ("Andon_A", 5.6, 12.4, 10, up), ("Andon_A", -5.4, 12.0, 0, up), ("WeaponRack_A", 7.55, 1.0, -90, 0.0), ("WeaponRack_A", -7.55, 7.0, 90, 0.0),
                                 ("Books_A", 6.8, 14.6, 20, up), ("Brazier_A", 2.6, 2.6, 0, 0.0)):
        stage.put(name, x, y, yaw, z)
    stage.man(-0.6, 3.3, 185)                            # he stands 5.3 m from the wall behind him: the camera needs that
    stage.man(1.2, 8.2, 10)
    stage.man(-3.6, 11.4, 0, up)
    stage.hs.light("SUN", (20, 0, 10), (13.0, 2.0, 5.0), 0.5, (0.42, 0.60, 1.0), angle=0.01)
    stage.shot(folder / ("hall%s.jpg" % ("_draft" if draft else "")), (-0.05, -1.05, 2.56), (-0.25, 8.4, 0.55), 2.4)


def _court(folder, draft):
    """The court of the ledger house at night: white sand, four stone lanterns, the gallery with lit paper windows, the bell, the wall of the keep at its side."""
    stage = Stage(64 if draft else 260, (1280, 720) if draft else (1920, 1080))
    stage.dark((0.10, 0.17, 0.34), 0.075)
    stage.ground("MI_KeepSand", 40, -0.002, 1.15)
    n = 5
    for k in range(-n - 1, n):
        stage.put("SandEdge_A", 2 * k - 1.1, 11.0, 0)
    for k in range(-n - 1, n):
        stage.put("SandEdge_A", 10.0, 2 * k - 1.1 + 13, -90)
    stage.put("SandEdge_B", 10.0, 11.0, 0)
    for k in range(-4, 3):
        x = 4 * k - 0.4
        stage.put("Veranda_A", x, 13.05, 0)
        for i in range(2):
            piece = ("Shoji_A", "Shoji_B", "Shoji_A", "Fusuma_A", "Shoji_B", "Shoji_A", "Wall_B")[(3 * k + i) % 7]
            stage.put(piece, x + 2 * i, 13.05, 0, 0.45)
            stage.put("Header_" + "ACD"[(2 * k + i) % 3], x + 2 * i, 13.05, 0, 0.45)
            stage.put("Post_A", x + 2 * i, 13.05, 0, 0.45)
            if piece == "Shoji_A":
                stage.hs.light("AREA", (x + 2 * i + 1, 12.95, 1.9), (x + 2 * i + 1, 10.0, 0.3), 9, (1.0, 0.62, 0.30), 1.6)
        stage.put("Beam_B", x, 13.05, 0, 0.45 + POST)
        stage.put("Eaves_A", x, 13.05, 0, 0.45 + POST)
    for k, name in enumerate(("StoneWall_A", "StoneWall_B", "StoneWall_A", "StoneWall_B")):      # the hill with the keep
        stage.put(name, 11.9, 17.0 - 6 * k, -90)
    for x, y in ((-7.0, 8.0), (7.4, 8.0), (-7.6, -4.0), (7.6, -3.0)):
        stage.put("Lantern_A", x, y, 15 * x)
    stage.put("Bell_A", 3.6, 9.4, 0)
    stage.put("Andon_A", -0.7, 12.35, 12, 0.45)
    stage.man(-0.6, 0.3, 180)
    stage.man(1.1, 6.2, 5)
    stage.hs.light("SUN", (0, 0, 10), (4.0, 3.5, 0.0), 0.75, (0.55, 0.70, 1.0), angle=0.01)
    stage.shot(folder / ("court%s.jpg" % ("_draft" if draft else "")), (-0.9, -4.3, 2.56), (1.5, 6.0, 1.05), 1.4)


def pictures(arguments):
    folder, rest = Path(arguments[0]), [v for v in arguments[1:] if not v.startswith("--")]
    scenes = {"reading": _reading, "shelves": _shelves, "hall": _hall, "court": _court}
    folder.mkdir(parents=True, exist_ok=True)
    asked = [v for v in rest if v in scenes or v == "views"] or ["views", *scenes]
    if "views" in asked:
        _views(folder / "views", [v for v in rest if v not in scenes and v != "views"])
    for name in asked:
        if name in scenes:
            scenes[name](folder, "--draft" in arguments)


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if "--pictures" in arguments:
        return pictures([v for v in arguments if v != "--pictures"])
    wanted, check = [v for v in arguments if not v.startswith("--")], "--check" in arguments
    textures(check, "--paint" in arguments)
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8")) if MANIFEST.exists() else {}
    if not check:
        for name, (function, pivot) in KIT.items():
            if wanted and not any(w in name for w in wanted):
                continue
            start, made = time.time(), []
            facts = hata_mesh.export_asset(name, lambda a: (function(a), made.append(a)), FBX, levels=1)
            posts = []
            for points in made[0].ucx:            # as in build_room_kit.py: what stops an arrow in a mesh that is open in the middle
                low, high = points.min(0), points.max(0)
                if low[2] < 0.35 and high[2] > 1.0 and max(high[:2] - low[:2]) < 0.8:
                    posts.append([round(float(v), 3) for v in (*((low + high) / 2)[:2], max(high[:2] - low[:2]) / 2)])
            manifest[name] = dict(pivot=pivot, posts=posts, **facts)
            print("%s: tris %s size %s hulls %d %.2f MB %.1fs" % (name, facts["triangles"], facts["size_m"], facts["collision_hulls"], (FBX / (name + ".fbx")).stat().st_size / 1e6, time.time() - start), flush=True)
        manifest = {name: manifest[name] for name in sorted(manifest) if name in KIT}
        MANIFEST.write_text(json.dumps(manifest, indent=1) + "\n", encoding="utf-8")
        LOOKS.write_text("{\n" + ",\n".join(" %s: %s" % (json.dumps(name), json.dumps(MATERIALS[name])) for name in MATERIALS) + "\n}\n", encoding="utf-8")
    bad, both = [], two_sided()
    lime.FBX = FBX
    for name in sorted(manifest):
        if wanted and not any(w in name for w in wanted):
            continue
        share, places = lime.seen_from_behind(name, both)
        if share > 0.0004:
            bad.append("%s: %.3f %% of what one sees of it are back faces, which the engine leaves out: %s" % (name, share * 100, "; ".join("%s at %s (%d)" % (h[0], h[1:], n) for n, h in places)))
    bad += [] if wanted else check_measures(manifest) + check_levels()
    if bad:
        raise SystemExit("\n".join(bad))
    if "--licences" in arguments:
        licences()


if __name__ == "__main__":
    main()
