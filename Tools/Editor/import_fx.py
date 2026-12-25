"""Makes everything UHataFeedback needs in /Game/Hata/Fx: noise textures, the quad and the arrow, the effect materials, and
the list DA_HataFx through which the game (and the cooker) finds them and the sounds. Nothing is downloaded or hand-made.

  python3 Tools/Editor/import_fx.py [folder]
      without the engine: checks that every sound of audio_events.json has a file and, given a folder, writes the textures there
  UnrealEditor-Cmd <full path>/Hatanashi.uproject -run=pythonscript -script=<full path>/Tools/Editor/import_fx.py -unattended -nullrhi
      builds the assets. It can be repeated. Run it after import_assets.py. Only "HATA_FX PASS" and exit code 0 mean success.

Every particle is a quad of SM_FxQuad drawn by an instanced mesh component. The game writes 20 numbers when a particle is born
and never touches it again: the vertex shader works out where it is from its age. HataFxSheets.cpp writes the numbers in the
order that D() reads here.
"""
import hashlib
import json
import math
import random
import re
import struct
import sys
import zlib
from pathlib import Path

try:
    import unreal
except ImportError:
    unreal = None

ROOT = Path(__file__).resolve().parents[2]
SWEEP = (ROOT / "Source/Hatanashi/Private/HataFxSweep.inl").read_text("utf-8")          # where a sweep meets somebody: one text for the game, the tests and the ground
LANE = (ROOT / "Source/Hatanashi/Private/HataFxLane.inl").read_text("utf-8")            # and where a volley does
FX = "/Game/Hata/Fx/"
AUDIO = "/Game/Hata/Audio/"


# --- Textures: plain Python -------------------------------------------------------------------------------------------

def value_noise(seed, size, cells, octaves, falloff=0.55):
    """Tileable noise in 0..1, stretched to the full range. Rows of a list of floats."""
    rng, out, weight = random.Random(seed), [0.0] * (size * size), 1.0
    ease = lambda t: t * t * t * (t * (t * 6 - 15) + 10)
    for _ in range(octaves):
        lattice = [[rng.random() for _ in range(cells)] for _ in range(cells)]
        steps = [(int(x * cells / size) % cells, (int(x * cells / size) + 1) % cells, ease(x * cells / size % 1.0)) for x in range(size)]
        for y in range(size):
            top, bottom, down = steps[y]
            line = [a + (b - a) * down for a, b in zip(lattice[top], lattice[bottom])]
            row = y * size
            for x, (left, right, along) in enumerate(steps):
                out[row + x] += weight * (line[left] + (line[right] - line[left]) * along)
        cells, weight = cells * 2, weight * falloff
    low, high = min(out), max(out)
    return [(v - low) / (high - low) for v in out]


def noise_texture():
    """R and G: soft clouds from two seeds. B: thin ridges. A: fine grain."""
    size = 256
    soft, other = value_noise(1, size, 4, 5), value_noise(2, size, 4, 5)
    ridge = [1 - abs(2 * v - 1) for v in value_noise(3, size, 6, 4)]
    return size, [soft, other, ridge, value_noise(4, size, 32, 3, 0.7)]


def puff_texture():
    """Four different puffs of dust, two by two. R: how dense, G: how bright, B: how soon each part dissolves."""
    size, half = 512, 256
    red, green, blue = [0.0] * (size * size), [0.0] * (size * size), [0.0] * (size * size)
    for cell in range(4):
        big, fine = value_noise(10 + cell, half, 3, 5, 0.6), value_noise(20 + cell, half, 7, 5, 0.65)
        for y in range(half):
            v = (y + 0.5) / half * 2 - 1
            for x in range(half):
                u = (x + 0.5) / half * 2 - 1
                i = y * half + x
                r = math.sqrt(u * u + v * v)
                body = max(0.0, 1.0 - r * (0.92 + 0.75 * (big[i] - 0.35)) - 0.12)
                density = min(1.0, body * 1.75) * (0.45 + 0.75 * fine[i])
                at = (y + half * (cell // 2)) * size + x + half * (cell % 2)
                red[at] = min(1.0, max(0.0, density * min(1.0, (1 - r) * 5 if r < 1 else 0.0)))
                green[at] = min(1.0, 0.45 + 0.4 * big[i] - 0.25 * v)
                blue[at] = fine[i]
    return size, [red, green, blue, [1.0] * (size * size)]


def smoke_texture():
    """Four billows of powder smoke, two by two. R: how dense, G: light from above with the shadow the billow throws on itself,
    B: how soon each part dissolves. Billows, because burnt powder boils out of a muzzle; dust (T_FxPuff) only drifts."""
    size, half = 512, 256
    red, green, blue = [0.0] * (size * size), [0.0] * (size * size), [0.0] * (size * size)
    for cell in range(4):
        big, mid, fine = (value_noise(seed + cell, half, cells, 3, 0.5) for seed, cells in ((40, 3), (50, 6), (60, 14)))
        dense = [0.0] * (half * half)
        for y in range(half):
            v = (y + 0.5) / half * 2 - 1
            for x in range(half):
                u, i = (x + 0.5) / half * 2 - 1, y * half + x
                # Folded noise has round heads and sharp creases, like cauliflower.
                heads = 1 - 0.55 * abs(2 * big[i] - 1) - 0.30 * abs(2 * mid[i] - 1) - 0.15 * abs(2 * fine[i] - 1)
                r = math.sqrt(u * u + v * v)
                edge = 1 - r / (0.50 + 0.46 * heads)
                soft = min(1.0, max(0.0, edge * 1.7))
                dense[i] = soft * soft * (3 - 2 * soft) * (0.55 + 0.45 * heads)
        for y in range(half):
            for x in range(half):
                i = y * half + x
                above = sum(dense[(y - step) * half + x] for step in (5, 11, 19, 30, 44) if y >= step) / 5
                rise = dense[i] - (dense[(y - 3) * half + x] if y >= 3 else 0.0)            # its upper side faces the light
                at = (y + half * (cell // 2)) * size + x + half * (cell % 2)
                red[at] = dense[i]
                green[at] = min(1.0, max(0.0, 0.92 - 0.62 * above + 1.5 * rise))
                blue[at] = 0.6 * mid[i] + 0.4 * fine[i]
    return size, [red, green, blue, [1.0] * (size * size)]


TEXTURES = {"T_FxNoise": noise_texture, "T_FxPuff": puff_texture, "T_FxSmoke": smoke_texture}


def write_png(path, size, channels):
    """8-bit RGBA, no colour profile."""
    raw = bytearray()
    r, g, b, a = ([int(v * 255 + 0.5) for v in channel] for channel in channels)
    for y in range(size):
        raw.append(0)
        for i in range(y * size, (y + 1) * size):
            raw += bytes((r[i], g[i], b[i], a[i]))
    chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b""))


def sound_names():
    events = json.loads((ROOT / "SourceAudio/audio_events.json").read_text(encoding="utf-8"))
    return {"S_%s_%02d" % (cue, i): entry.get("loop", False) for cue, entry in events["cues"].items() for i in range(1, entry["count"] + 1)}


def sound_file(name):
    """Loops and the short sounds of chapter 5 are FLAC, the others WAV: Tools/Audio/build_audio.py writes each of them in one way only."""
    packed = ROOT / "SourceAudio" / (name + ".flac")
    return packed if packed.is_file() else packed.with_suffix(".wav")


# --- Shader code ------------------------------------------------------------------------------------------------------
# D(n) is the n-th number of the particle. T is the game time and UV the corner of the quad.

LOCAL = "float3 Local = float3(UV.x - 0.5, UV.y - 0.5, 0);\n"
AGE = "float Age = T - D(3), Life = max(D(7), 0.001), A = saturate(Age / Life);\n"
FLY = LOCAL + AGE + """if (Age < 0 || Age >= Life) return -Local;                          // every corner on one point: nothing is drawn
float K = max(D(11), 0.05), E = exp(-K * Age);
float3 V0 = float3(D(4), D(5), D(6)), Fall = float3(0, 0, -D(10) / K);     // linear air drag, solved for any age
float3 P = float3(D(0), D(1), D(2)) + Fall * Age + (V0 - Fall) * (1 - E) / K;
float3 V = Fall + (V0 - Fall) * E;
bool Lies = P.z <= D(19);
if (Lies) { P.z = D(19); V = 0; }
float3 ToEye = normalize(Eye - P);
"""

SPARK_MOVE = FLY + """float Sway = D(18);
P += Sway * min(Age, 1) * float3(sin(6.28 * D(16) + Age * 2.3), cos(17.1 * D(16) + Age * 1.9), 0.4 * sin(Age * 3.1 + 9 * D(16)));
float Size = lerp(D(8), D(9), A), Speed = length(V), Length = Speed * D(17);
float3 Along = ResolvedView.ViewRight, Across = ResolvedView.ViewUp;
if (Length > Size) { Along = V / Speed; Across = normalize(cross(Along, ToEye) + 0.0001); } else { Length = Size; }
return P + Along * (UV.x - 0.5) * Length + Across * (UV.y - 0.5) * Size - Local;"""
SPARK_COLOUR = AGE + """float2 Q = UV * 2 - 1;
float Body = saturate(1 - Q.x * Q.x) * exp(-Q.y * Q.y * 5) * saturate((1 - abs(Q.y)) * 4);
float Cool = saturate(1.2 - A), Flicker = 0.75 + 0.25 * sin(T * 37 + D(16) * 60);
float3 Heat = float3(D(12), D(13), D(14)) * lerp(float3(1.0, 0.35, 0.12), float3(1, 1, 1), Cool * Cool);
return Heat * Body * D(15) * (1 - A * A) * lerp(1, Flicker, saturate(D(18)));"""

# 17: how much longer than high it is, along the ground and the way on which it set out: 0 a round cloud, 1 twice as long and half as high.
PUFF_MOVE = FLY + """float Size = lerp(D(8), D(9), 1 - exp(-3 * A)), Turn = 6.2832 * D(16) + D(18) * Age, S, C;
sincos(Turn, S, C);
float2 Q = (UV - 0.5) * Size;
float Flat = 1 + D(17);
P.z = max(P.z, D(19) + Size * 0.18 / Flat);
float3 Off = ResolvedView.ViewRight * (Q.x * C - Q.y * S) + ResolvedView.ViewUp * (Q.x * S + Q.y * C), Along = float3(V0.xy / max(length(V0.xy), 0.001), 0);
Off += Along * dot(Off, Along) * D(17); Off.z /= Flat;
return P + Off - Local;"""
PUFF_UV = "float Cell = floor(frac(D(16) * 7.31) * 4);\nreturn (UV * 0.98 + 0.01 + float2(fmod(Cell, 2), floor(Cell / 2))) * 0.5;"
PUFF_COLOUR = "return float3(D(12), D(13), D(14)) * lerp(0.55, 1.4, Texel.g);"
PUFF_OPACITY = AGE + """float Gone = lerp(0.04, 0.95, pow(A, 1.2)), Round = saturate((1 - length(UV * 2 - 1)) * 3);
float Left = saturate((Texel.r - Gone * (0.35 + 0.65 * Texel.b)) * 2.4) * Round;
return Left * D(15) * saturate(A * 14) * saturate((1 - A) * 3);"""

# Powder smoke. It bursts out, is stopped by the air at once, swells, and is carried off by the wind while it dissolves.
# 8, 9: size at birth and at the end. 10 negative: it rises. 17: 0 white powder smoke, 1 the black smoke of a blast, which stays longer.
SMOKE_MOVE = FLY + """float Size = lerp(D(8), D(9), 1 - exp(-3.2 * A)), Turn = (frac(D(16) * 5.77) - 0.5) * 0.9 + D(18) * Age, S, C;      // hardly turned, for its light comes from above
sincos(Turn, S, C);
float2 Q = (UV - 0.5) * Size * float2(frac(D(16) * 13.7) < 0.5 ? -1 : 1, 1);
P += float3(26, 11, 0) * Age * saturate(Age * 1.5) * (0.7 + 0.6 * D(16));                    // the wind takes hold of it slowly
P.z = max(P.z, D(19) + Size * 0.22);
return P + ResolvedView.ViewRight * (Q.x * C - Q.y * S) + ResolvedView.ViewUp * (Q.x * S + Q.y * C) - Local;"""
SMOKE_UV = AGE + """float Cell = floor(frac(D(16) * 7.31) * 4);
float2 Boil = (float2(Big.r, Big.g) - 0.5) * lerp(0.06, 0.26, A);                                      // the billows turn over while they grow
float2 Q = clamp(UV + Boil * saturate((1 - length(UV * 2 - 1)) * 3), 0.01, 0.99);
return (Q + float2(fmod(Cell, 2), floor(Cell / 2))) * 0.5;"""
SMOKE_COLOUR = """return float3(D(12), D(13), D(14)) * lerp(0.34, 1.12, saturate(Smoke.g));"""
SMOKE_OPACITY = AGE + """float Gone = lerp(0.0, 1.0, pow(A, lerp(0.75, 1.25, D(17)))), Round = saturate((1 - length(UV * 2 - 1)) * 4);
float Left = smoothstep(Gone * (0.35 + 0.75 * Smoke.b), Gone * (0.35 + 0.75 * Smoke.b) + lerp(0.62, 0.85, D(17)), Smoke.r) * Round;
return Left * D(15) * saturate(Age * 40) * pow(1 - A, 0.8) * saturate((length(Where) - 320) / 320);    // the eye is four metres behind him: never a curtain between the two"""

# Shape: 0 cloth, 1 straw, 2 splinter, 3 clod of earth, 4 drop, 5 a written page, which sails to and fro as it comes down, 6 a pinch of grains that leave the
# ground together and come apart in the air, 7 a strip torn off a banner: long, bent and frayed, and slow to come down
DEBRIS_MOVE = FLY + """float Shape = D(17), Size = lerp(D(8), D(9), A) * saturate((1 - A) * (abs(Shape - 5) < 0.5 ? 40 : 6)), S, C;
float2 Q = (UV - 0.5) * Size * float2(1, Shape > 6.5 ? 0.5 : Shape < 0.5 ? 0.8 : Shape < 1.5 ? 0.055 : Shape < 2.5 ? 0.16 : abs(Shape - 5) < 0.5 ? 0.7 : 1);
if (abs(Shape - 5) < 0.5 || Shape > 6.5) P.xy += 26 * exp(-Age * 0.7) * saturate(Age * 1.5) * float2(sin(Age * 2.9 + D(16) * 40), cos(Age * 2.3 + D(16) * 23));
float3 Right, Up;
if (Lies) {
    sincos(6.2832 * D(16), S, C);
    Right = float3(C, S, 0); Up = float3(-S, C, 0); P.z += 0.4 + 0.6 * D(16);
} else if (Shape > 5.5 && Shape < 6.5) {
    Right = ResolvedView.ViewRight; Up = ResolvedView.ViewUp;
} else if (Shape > 3.5 && Shape < 4.5) {
    Right = normalize(V + 0.001); Up = normalize(cross(Right, ToEye) + 0.0001); Q.x *= 1 + min(length(V) * 0.004, 1.6);
} else {                                                             // tumbles around an axis of its own
    float3 Axis = normalize(float3(sin(D(16) * 91), cos(D(16) * 57), sin(D(16) * 23 + 1)));
    sincos(6.2832 * D(16) + D(18) * Age, S, C);
    float3 Start = normalize(cross(Axis, float3(0.31, 0.17, 0.93))), Side = cross(Axis, Start);
    Right = Start * C + Side * S; Up = normalize(lerp(Axis, cross(Right, Axis), 0.5));
}
return P + Right * Q.x + Up * Q.y - Local;"""
DEBRIS_MASK = """float2 Q = UV * 2 - 1;
float Shape = D(17), Edge = Grain.r - 0.5;
if (Shape < 0.5) return 1.1 - max(abs(Q.x), abs(Q.y)) - Edge * 0.9;                                   // a torn scrap
if (Shape < 2.5) return 1.0 - abs(Q.y) * (1 + 0.8 * abs(Q.x)) - saturate(abs(Q.x) * 6 - 5 + Edge);    // tapers to its ends
if (Shape > 6.5) {
    float Odd = D(16) * 40, Middle = 0.42 * sin(Q.x * 2.1 + Odd) + 0.16 * sin(Q.x * 5.3 + Odd * 3), Half = lerp(0.20, 0.34, frac(Odd * 0.37)) * (1 - 0.45 * Q.x * Q.x) * (0.75 + 0.9 * Grain.r);
    return 0.1 + (Half - abs(Q.y - Middle)) * 3 - saturate(abs(Q.x) * 5 - 4 + (Grain.b - 0.5) * 3 + step(0.5, frac(Q.y * 9 + Odd)) * 0.9);      // threads hang out of its ends
}
if (Shape > 5.5) {
    float Best = -1;
    for (int i = 0; i < 12; ++i) {
        float2 H = frac(sin((i + 1) * float2(12.99, 78.23) + D(16) * float2(41.3, 97.1)) * 437.58);
        Best = max(Best, 1.1 - length(Q - (H * 1.7 - 0.85)) / (0.03 + 0.05 * frac(H.x * 17.3)));
    }
    return Best;
}
if (Shape > 4.5) return 1.06 - max(abs(Q.x), abs(Q.y)) - Edge * 0.05;
return 1.0 - length(Q) - Edge * (Shape < 3.5 ? 0.8 : 0.15);"""
DEBRIS_COLOUR = """float3 Colour = float3(D(12), D(13), D(14)) * lerp(0.65, 1.3, Grain.a) * (0.85 + 0.3 * frac(D(16) * 13.7));
if (D(17) > 6.5) return Colour * (0.65 + 0.55 * sin(UV.x * 7 + D(16) * 40));                          // it is bent, and the light runs over the folds
if (abs(D(17) - 5) > 0.5) return Colour;
float2 Line = float2(UV.x * 11, UV.y);                                                               // columns of writing from top to bottom, of unequal length
float Odd = frac(sin(floor(Line.x) * 12.9 + D(16) * 57) * 4375.5), Written = step(abs(frac(Line.x) - 0.5), 0.24) * step(0.12, UV.y) * step(UV.y, 0.45 + 0.43 * Odd) * step(0.8, Line.x) * step(Line.x, 10.2);
return float3(D(12), D(13), D(14)) * lerp(0.92, 1.06, Grain.a) * lerp(1, 0.10, Written * step(0.38, frac(sin(floor(UV.y * 26) * 78.2 + floor(Line.x) * 37.7) * 437.5)));"""
DEBRIS_ROUGHNESS = "return D(17) > 3.5 && D(17) < 4.5 ? 0.28 : 0.88;"
FLAT_NORMAL = """float3 N = normalize(cross(ddy(Where), ddx(Where)) + 1e-6);
return dot(N, Parameters.CameraVector) < 0 ? -N : N;"""

# 0-2 and 3-5: the edge drawn first, foot and tip. 6-8 and 9-11: the edge drawn last. 12, 13: when. 14: how long it stays.
TRAIL_MOVE = LOCAL + """float3 Old = lerp(float3(D(0), D(1), D(2)), float3(D(3), D(4), D(5)), UV.y);
float3 New = lerp(float3(D(6), D(7), D(8)), float3(D(9), D(10), D(11)), UV.y);
if (T - D(13) >= D(14)) return -Local;
return lerp(Old, New, UV.x) - Local;"""
TRAIL_COLOUR = """float Age = T - lerp(D(12), D(13), UV.x), Left = saturate(1 - Age / max(D(14), 0.001));
float Edge = D(19) > 0.5 ? pow(saturate(1 - abs(UV.y * 2 - 1)), 1.5)                                  // a thin streak, bright in the middle
                         : 0.42 * pow(saturate((UV.y - 0.75 * (1 - Left)) / (0.25 + 0.75 * Left)), 3) * lerp(0.35, 1, Grain.b)               // a blade: a veil that narrows to its end
                           + exp(-pow((UV.y - 0.95) / lerp(0.012, 0.04, Left), 2)) * saturate((1 - UV.y) * 20);                             // and a bright line behind its point
float Strength = pow(Left, 1.6) * Edge * D(15);
return float4(float3(D(16), D(17), D(18)) * Strength, saturate(Strength * 0.5));"""

# Shape: 0 star, 1 ring of pushed air, 2 breaking posture, 3 ring along the ground, 4 ball of fire,
# 5 the end of a match that glows: written anew in every frame, so it has no age
FLASH_MOVE = LOCAL + AGE + """if (Age < 0 || Age >= Life) return -Local;
float Size = lerp(D(8), D(9), 1 - pow(1 - A, 3)), S, C;
sincos(D(18), S, C);
float2 Q = (UV - 0.5) * Size;
float3 P = float3(D(0), D(1), D(2)), ToEye = normalize(Eye - P);
if (D(17) > 2.5 && D(17) < 3.5) return P + float3(Q, 7) - Local;
return P + ToEye * D(19) + ResolvedView.ViewRight * (Q.x * C - Q.y * S) + ResolvedView.ViewUp * (Q.x * S + Q.y * C) - Local;"""
FLASH_COLOUR = AGE + """float2 Q = UV * 2 - 1;
float R = length(Q), Turn = atan2(Q.y, Q.x), Light = 0, Shape = D(17);
if (Shape > 4.5) {
    float Core = exp(-R * R * 70), Halo = exp(-R * 6) * 0.20 * saturate((1 - R) * 4);
    return lerp(float3(D(12), D(13), D(14)), float3(1, 0.85, 0.6), Core * 0.5) * (Core * 1.7 + Halo) * D(15);
}
if (Shape > 3.5) {                                                                                   // white at its heart, then orange, then torn red rags
    float Rags = 0.62 * Grain.r + 0.38 * Grain.g, Body = saturate((1.02 - R - (Rags - 0.25) * lerp(0.75, 2.1, A)) * 1.9);
    float Heat = Body * lerp(1.25, 0.55, A);
    float3 Fire = lerp(float3(0.50, 0.035, 0.004), float3(1.0, 0.30, 0.04), saturate(Heat * 2.1));
    Fire = lerp(Fire, float3(1.0, 0.80, 0.46), saturate(Heat * 2.0 - 0.95));
    return Fire * smoothstep(0.03, 0.35, Body) * (0.5 + 2.4 * Heat) * D(15) * saturate((1 - A) * 2.2) * saturate((1 - R) * 8) * Soft;
}
if (Shape < 0.5) {
    float2 B = abs(Q);
    Light = exp(-R * 9) * 1.6 + saturate(1 - B.x) * exp(-B.y * 55) + saturate(1 - B.y * 1.5) * exp(-B.x * 55);
    Light += 0.35 * exp(-R * 3.5) * pow(saturate(cos(Turn * 5 + D(16) * 9)), 6);
} else if (Shape < 1.5 || Shape > 2.5) {
    float Width = lerp(0.1, 0.02, A) * (Shape < 2 ? 0.3 : 1), Behind = 0.88 - R;
    Light = (Behind < 0 ? exp(-pow(Behind / 0.015, 2)) : exp(-Behind / Width)) * lerp(0.35, 1, Grain.r);
} else {
    // Cracks that do not meet in the middle, like splinters thrown out of a pane. A third of them are left out.
    float Cell = Turn / 6.2832 * 17 + 17, Front = lerp(0.25, 1.1, sqrt(A));
    float3 Odd = frac(sin((floor(fmod(Cell, 17)) + D(16) * 50 + float3(0, 17, 31)) * float3(12.99, 78.23, 37.72)) * 43758.5);
    float From = lerp(0.14, 0.42, Odd.x) + 0.3 * A, To = From + lerp(0.18, 0.5, Odd.z), Along = saturate((R - From) / (To - From));
    float Kink = abs(frac(R * 3.1 + Odd.y) * 2 - 1) - 0.5, Aside = (frac(Cell) - lerp(0.35, 0.65, Odd.y)) * 0.37 * R + 0.035 * Kink;
    float Wide = 0.03 * sin(3.1416 * pow(Along, 0.6)) * (1 - 0.7 * A);
    Light = saturate((Wide - abs(Aside)) / 0.007) * step(0.33, frac(Odd.x * 7.3 + Odd.z)) * step(0.001, Along) * step(Along, 0.999) * saturate((Front - R) * 9) * 1.5;
    Light += exp(-R * 7) * pow(1 - A, 3) * 2.0 + 0.16 * exp(-pow((R - Front * 0.7) / 0.08, 2)) * Grain.r;
}
return float3(D(12), D(13), D(14)) * Light * D(15) * pow(1 - A, 1.6) * saturate((1 - max(abs(Q.x), abs(Q.y))) * 10);"""

# 0-2 foot, 8 width, 9 height, 15 strength, 16 seed, 17: 1 = it stands on open ground, where nothing hides its foot
FLAME_MOVE = LOCAL + """if (D(15) <= 0) return -Local;
float3 P = float3(D(0), D(1), D(2)), ToEye = normalize(Eye - P), Side = normalize(cross(float3(0, 0, 1), ToEye) + 0.0001);
float High = 1 - UV.y;
P += Side * (UV.x - 0.5) * D(8) + float3(0, 0, High * D(9)) + ToEye * (D(16) - 0.5) * 6;
P.xy += High * High * 9 * float2(sin(T * 1.7 + D(16) * 40), cos(T * 1.3 + D(16) * 23));
return P - Local;"""
FLAME_UV = "return float2(UV.x * 0.55 + D(16) * 3.7, UV.y * 0.5 + T * (0.62 + 0.2 * D(16)) + D(16));"
FLAME_UV_FINE = "return float2(UV.x * 1.3 - D(16) * 5.1, UV.y * 0.9 + T * 1.25 + D(16) * 2);"
FLAME_COLOUR = """float High = 1 - UV.y, X = (UV.x - 0.5) * 2;
X += (Big.r - 0.5) * 1.5 * High + (Fine.g - 0.5) * 0.5 * High;
float Half = 0.62 * pow(saturate(1 - High), 0.75) * lerp(saturate(High * 7 + 0.45), saturate(High * 3.2 + 0.12), D(17));
float Body = 1 - abs(X) / max(Half, 0.02);
Body -= High * High * Fine.r * 1.5 + High * (Big.g - 0.35) * 0.9;
float Heat = saturate(Body * 1.35) * saturate((1 - abs(UV.x * 2 - 1)) * 5) * saturate((1 - High) * 4) * saturate(High * lerp(12, 4.5, D(17)) - D(17) * 0.5 * Fine.r);
float3 Colour = lerp(float3(0.55, 0.045, 0.004), float3(1.0, 0.27, 0.03), saturate(Heat * 2.2));
Colour = lerp(Colour, float3(1.0, 0.66, 0.24), saturate(Heat * 1.9 - 0.75));
float Shown = smoothstep(0.02, 0.4, Heat);
return float4(Colour * Shown * (0.8 + 2.6 * Heat) * D(15), Shown * 0.22);"""

# 3 kind (1-8), 4 size, 5 progress 0..1, 6 turn, 8 half the width of the line of kind 8, 9 how far that line sags in its middle, 12-14 colour, 15 strength, 17 seconds since it appeared
MARK_MOVE = LOCAL + """if (D(15) <= 0) return -Local;
float Size = D(4) * (1 + 0.7 * exp(-D(17) * 22)), S, C;                                                  // it comes in larger than it stays
sincos(D(6), S, C);
float2 Q = float2(UV.x - 0.5, 0.5 - UV.y) * Size;
return float3(D(0), D(1), D(2)) + ResolvedView.ViewRight * (Q.x * C - Q.y * S) + ResolvedView.ViewUp * (Q.x * S + Q.y * C) - Local;"""
MARK_COLOUR = """float2 Q = float2(UV.x * 2 - 1, 1 - UV.y * 2) * 1.12;
float Kind = D(3), Near = D(5), R = length(Q), F = 9, Rough = (Grain.r - 0.5) * 0.13, Rim0 = 0.13;     // F: distance to the shape, below 0 inside. Rim0: how wide its dark seam is
if (Kind < 1.5) {                                                                                    // normal: a small glint
    float2 B = abs(Q);
    F = pow(pow(B.x, 0.55) + pow(B.y, 0.55), 1.8) - 0.8;
} else if (Kind < 2.5) {                                                                             // heavy: a ring falls onto a disc
    F = min(R - 0.4, abs(R - lerp(1.0, 0.46, Near)) - 0.075);
} else if (Kind < 3.5) {                                                                             // cannot be parried: crossed strokes
    float2 B = float2(Q.x + Q.y, Q.x - Q.y) * 0.7071;
    F = min(max(abs(B.x) - 0.17 - 0.05 * B.y, abs(B.y) - 0.98), max(abs(B.y) - 0.17 + 0.05 * B.x, abs(B.x) - 0.98));
} else if (Kind < 4.5) {                                                                             // cannot be dodged: three level bars
    float Bar = Q.y * 1.85 + 1.5, Row = clamp(floor(Bar), 0, 2);
    F = max(abs(Bar - Row - 0.5) - 0.3, abs(Q.x) - lerp(1.0, 0.72, abs(Row - 1)));
    F = max(F, -(max(abs(Bar - Row - 0.5) - 0.13, abs(Q.x) - lerp(0.92, 0.64, abs(Row - 1)))) - (Near * 3.2 > Row ? 9 : 0));
} else if (Kind < 5.5) {                                                                             // charge: arrow heads run downwards
    float Line = Q.y - abs(Q.x) * 0.85 + 0.72, Row = frac(Line * 1.15 + T * 2.4);
    F = max(abs(Row - 0.5) - 0.27, max(abs(Q.x) - 0.78, abs(Line - 0.42) - 0.78));
} else if (Kind < 6.5) {                                                                             // arrow: a narrow eye with four ticks
    float2 B = abs(Q);
    F = min(abs(B.x * 1.25 + B.y * 0.8 - 0.62) - 0.13, max(min(B.x, B.y) - 0.09, abs(max(B.x, B.y) - 0.88) - 0.15));
    F = min(F, R - 0.15);
} else if (Kind > 7.5) {
    // The edge of the sword that falls next catches the light: a hair that dies away to both ends, and a soft gleam that runs along it once and is at the
    // point when the blade falls. It is never thicker than the edge itself, only brighter, so it has no outline like the marks: what is not hair is light alone.
    float Along = min(abs(Q.x), 1), Taper = pow(1 - Along * Along, 0.55), Off = abs(Q.y - D(9) * (1 - Along * Along)) / D(8);
    float Gleam = exp(-pow((Q.x - lerp(-1.05, 0.92, Near)) / 0.2, 2)), Falls = smoothstep(0.84, 1.0, Near);
    float Wide = D(8) * (0.5 + 0.5 * Taper), Drawn = max(Wide, 0.85 * length(float2(ddx(Q.y), ddy(Q.y))));     // finer than the pixels that are drawn it would break into beads
    float Hair = exp(-pow(Off * D(8) / Drawn, 2)) * Taper * sqrt(Wide / Drawn), Halo = exp(-pow(Off / min(3.6, 0.09 / D(8)), 2)) * Taper;     // never wider than the gleam is long, or it is a star
    float Lit = Hair * (0.32 + 1.0 * Gleam + 0.45 * Falls) + Halo * (0.03 + 0.17 * Gleam + 0.07 * Falls);
    return float4(float3(D(12), D(13), D(14)) * Lit * D(15), max(Hair * 0.7, 0.4 * exp(-pow(Off / 2.4, 2)) * Taper) * saturate(D(15)));
} else {                                                                                             // calls for help: a horn's sound
    float Wave = abs(frac(R * 2.6 - T * 1.8) - 0.5) - 0.2;
    F = max(max(Wave, abs(Q.x) - Q.y * 1.15 - 0.62), R - 1.0);
    F = min(F, length(Q + float2(0, 0.62)) - 0.2);
}
F += Rough;
float Soft = max(fwidth(R) * 1.5, 0.012);
float Ink = saturate(0.5 - F / Soft), Rim = saturate(0.5 - (F - Rim0) / (Soft * 2)) * saturate((1.12 - max(abs(Q.x), abs(Q.y))) * 12);
float Blink = 1 + 1.2 * smoothstep(0.86, 1.0, Near);
return float4(float3(D(12), D(13), D(14)) * Ink * Blink * D(15), max(Ink, Rim * 0.85) * saturate(D(15)));"""

# On the ground. UV.x runs forward, UV.y to the right. Kind: 0 lane of a charge, 1 reach of a sweep, 2 grudge, 3 stain,
# 4 line of fire: Aspect metres long, Width metres to each side. Locked makes every stroke of it thicker and changes nothing else.
#   Behind a cover (Cover0 to 3: metres along, metres aside, half its width, 1) it is empty, because there nobody is hit.
# 5 circle in which something goes off: Width is its radius, and the inner ring has closed (Progress 1) when it does
# 6 burning earth: Width is its radius
# 7 the lane of one gunner under a roof, as light that falls through his slit: Aspect metres long, Width metres to each side with Ring.w, a body's radius, in it.
#   Passed: the last ticks before it goes off, 0 to 1. What stands in it throws a shadow, and whoever stands in that is met by nothing. The three numbers are other ones
#   here: how much light, how much of the floor it covers, how much of the light is white.
# It gives three numbers. How much of the colour there is. How much of a dark seam: on white lime a bright line has nothing dark beside it, so
# every line of 0, 4 and 5 is lined with some centimetres of black; on dark earth nobody sees the seam. And how much of the colour is pale:
# the ring that closes has a thin hot line along its inner side, for red on brown earth is next to nothing for somebody who does not see red. On
# lime that line is lost, and there the red and the seam carry the ring, so it lies beside them and takes nothing away from them.
# Ring belongs to 1: the ring in which nobody is met, how far he comes forward, the ticks in which he strikes and a body's radius; HataFxSweep.inl has the rest.
# Bed is the ground under all of them: its height at the origin, its slope along X and Y, and how far up from it colour is still laid. So nothing is painted on
# whoever stands there, and nobody has to be told not to take it.
GROUND_COLOUR = """float2 Q = float2(UV.x, UV.y * 2 - 1);
float Shown = 0, Seam = 0, Pale = 0, Level = 1, Ragged = (Fine.a - 0.5) * 0.045;                       // Ragged: metres by which a grain lies outside or is missing
float3 Up = cross(ddx(Where), ddy(Where));                                                           // all of it lies on the ground and does not climb what stands on it
float High = Where.z + Eye.z - Bed.x - dot(Where.xy + Eye.xy, Bed.yz);                               // rough stones have small level faces too
Level = smoothstep(0.30, 0.55, abs(Up.z) / max(length(Up), 0.00001)) * (1 - smoothstep(Bed.w, Bed.w + 10, High));
if (Kind < 0.5) {
    Q += (Fine.gr - 0.5) * float2(0.035 / Aspect, 0.035 / Width) + Ragged / float2(Aspect, Width);
    float Side = saturate(1 - abs(abs(Q.y) - 0.9) * 14), Metres = Q.x * Aspect;
    float Arrow = smoothstep(0.24, 0.14, abs(frac(Metres * 0.55 + abs(Q.y) * 0.42 - T * lerp(0.9, 2.6, Locked)) - 0.5));
    Shown = Side * 0.9 + Arrow * step(abs(Q.y), 0.78) * lerp(0.35, 0.85, Locked) + 0.16 * Locked * step(abs(Q.y), 0.9);
    Shown *= saturate(Q.x * 9) * step(abs(Q.y), 0.99);
    Shown = max(Shown, saturate(1 - abs(Metres - Aspect + 0.09) * 14) * step(abs(Q.y), 0.99) * lerp(0.7, 1, Locked));          // a bar across its end: as far as he reaches
    float Beside = min(abs(abs(Q.y) - 0.9) * Width, abs(Metres - Aspect + 0.09));
    float ArrowSeam = smoothstep(0.285, 0.235, abs(frac(Metres * 0.55 + abs(Q.y) * 0.42 - T * lerp(0.9, 2.6, Locked)) - 0.5)) * step(abs(Q.y), 0.80) * lerp(0.45, 0.9, Locked);
    Seam = max(saturate(1.6 - Beside / 0.055), ArrowSeam) * saturate(Q.x * 9) * step(abs(Q.y), 0.99);
    float Drawn = saturate((1 - Q.x) * 40) * saturate((Q.x - Passed) * 12 + (Passed > 0 ? 0 : 1)) * saturate((Progress * 1.6 - Q.x) * 6 + 0.35);
    Shown *= Drawn; Seam *= Drawn;
} else if (Kind < 1.5) {
    float2 B = float2(Q.x * 2 - 1, Q.y);
    float R = length(B), Turn = abs(atan2(B.y, B.x));
    float Inside = saturate((Aspect - Turn) * R * 14) * step(R, 0.985);
    float Rim = saturate(1 - abs(R - 0.955) * 28), Sides = saturate(1 - abs(Turn - Aspect) * R * 26);
    float Bands = smoothstep(0.32, 0.2, abs(frac(R * 5) - 0.5));
    Shown = Inside * (Rim + 0.28 * Bands + 0.4 * step(R, Progress * 0.96)) + Sides * step(R, 0.97) * 0.8;
    if (Ring.x + Ring.y > 0) {                                                                       // a long blade: a ring round him that it does not reach, and he comes forward with it
        float Reach = Width, Inner = Ring.x, Run = Ring.y, Ticks = Ring.z, Body = Ring.w, HalfCos = cos(Aspect), HalfSin = sin(Aspect);
        float AtX = Run * 0.5 + (Q.x * 2 - 1) * (Reach + Run * 0.5), AtY = Q.y * Reach;
        SWEEP
        Rim = saturate(1 - abs(Edge + 0.15) * 7.5);
        Bands = smoothstep(0.32, 0.2, abs(frac(Fill * 3) - 0.5));
        Shown = saturate(-Edge * 30) * (Rim + 0.28 * Bands + 0.4 * step(Fill, Progress));            // it fills from that ring outward
    }
} else if (Kind < 2.5) {
    float2 B = float2(Q.x * 2 - 1, Q.y);
    float R = length(B), Turn = atan2(B.y, B.x) / 6.2832 + T * 0.03;
    Shown = saturate(1 - abs(R - 0.8) * 11) * smoothstep(0.1, 0.2, abs(frac(Turn * 3) - 0.5)) + saturate(1 - abs(R - 0.93) * 40) * 0.6;
    Shown += smoothstep(0.075, 0.03, abs(frac(Turn * 3) - 0.5)) * smoothstep(0.45, 0.55, R) * step(R, 0.97);
} else if (Kind < 3.5) {
    float R = length(float2(Q.x * 2 - 1, Q.y));
    Shown = smoothstep(0.0, 0.25, 0.85 - R - (Grain.r - 0.4) * 1.1);
} else if (Kind < 4.5) {
    float Along = Q.x * Aspect, Aside = Q.y * Width + (Fine.g - 0.5) * 0.035, Half = lerp(0.030, 0.115, Locked) * (0.95 + 0.35 * Fine.b), Soft = max(fwidth(Aside), 0.006) + 0.006, Dark = max(0.05, Soft * 1.3), Verge = 0, VergeSeam = 0;
    float4 Stops[4] = {Cover0, Cover1, Cover2, Cover3};
    float AlongX = Along, AsideY = Aside, Long = Aspect, Wide = Width;
    LANE
    float Safe = step(Shade, 0);
    for (int i = 0; i < 4; ++i) {
        float Off = abs(Aside - Stops[i].y) - Stops[i].z, Behind = step(Stops[i].x, Along) * step(0.5, Stops[i].w), Line = abs(Off) - Half * 0.6 + Ragged;
        Verge = max(Verge, Behind * saturate(0.5 - Line / Soft));
        VergeSeam = max(VergeSeam, Behind * saturate(0.5 - (Line - Dark) / Soft));
    }
    if (Width < 0.6) {                                                                               // the aim of one gun: a single stroke
        float Line = abs(Aside) - Half + Ragged;
        Shown = saturate(0.5 - Line / Soft);
        Seam = saturate(0.5 - (Line - Dark) / Soft);
    } else {
        float Border = abs(abs(Aside) - (Width - 0.18)) - Half + Ragged, Inside = step(abs(Aside), Width - 0.18);
        // Which way it flies. These lines run across the view, so the distance flattens them most of all: never thinner than the picture can show.
        float Down = Along - abs(Aside) * 0.55, SoftDown = max(fwidth(Down) / 1.14, 0.006) + 0.006, Row = abs(frac(Down / 2.6) - 0.5) * 2.6 / 1.14 - max(Half * 0.8, SoftDown * 0.5) + Ragged;
        Shown = max(saturate(0.5 - Border / Soft), 0.72 * saturate(0.5 - Row / SoftDown) * Inside) * (1 - Safe);
        Seam = max(saturate(0.5 - (Border - Dark) / Soft), 0.8 * saturate(0.5 - (Row - max(0.05, SoftDown)) / SoftDown) * Inside) * (1 - Safe);
        Shown = max(Shown, 0.8 * Verge * step(abs(Aside), Width - 0.1));
        Seam = max(Seam, VergeSeam * step(abs(Aside), Width - 0.05));
    }
    float Drawn = saturate((Progress * (Aspect + 3) - Along) / 1.5) * saturate(Along * 1.5) * saturate((Aspect - Along) * 0.5);
    Shown *= Drawn; Seam *= Drawn;
} else if (Kind < 5.5) {
    float2 B = float2(Q.x * 2 - 1, Q.y) * Width;
    B += (Fine.gb - 0.5) * 0.035;
    float R = length(B), Soft = max(fwidth(R), 0.006) + 0.006, Dark = max(0.05, Soft * 1.3), Closing = lerp(Width - 0.14, 0.30, saturate(Progress));
    float2 D2 = abs(float2(B.x + B.y, B.x - B.y)) * 0.7071;
    float Ring = abs(R - (Width - 0.12)) - 0.065 + Ragged, Inner = abs(R - Closing) - 0.045 + Ragged, Hot = abs(R - Closing + 0.088) - 0.040 + Ragged, Cross = max(min(D2.x, D2.y) - 0.05, R - 0.55) + Ragged;      // the cross of a blow that nobody can parry
    Shown = max(max(saturate(0.5 - Ring / Soft), 0.9 * saturate(0.5 - min(Inner, Hot) / Soft)), 0.75 * saturate(0.5 - Cross / Soft));
    Seam = saturate(0.5 - (min(min(Ring, Inner), min(Hot, Cross)) - Dark) / Soft);
    Shown = max(Shown, 0.13 * step(R, Width - 0.1));
    Pale = saturate(0.5 - Hot / Soft); Pale /= max(Pale + saturate(0.5 - Inner / Soft), 0.001);
} else if (Kind > 6.5) {
    float4 Stops[4] = {Cover0, Cover1, Cover2, Cover3};
    float AlongX = Q.x * Aspect, AsideY = Q.y * Width, Long = Aspect, Wide = Width - Ring.w;
    LANE
    float Pixel = max(fwidth(AsideY), 0.004), Dusty = (Fine.b - 0.5) * 0.06, Dark = smoothstep(-0.03, 0.05 + Pixel, Shade + Dusty * 0.5);      // Dark: 0 in a shadow
    float Out = abs(AsideY) - Wide, Within = smoothstep(Pixel * 0.7 + 0.012, -Pixel * 0.7 - 0.012, Out + Dusty * (1 - Locked) * 0.6), Beside = saturate(1 - Out / max(Ring.w, 0.01));
    float Rim = exp(-pow(max(-Out, 0) / lerp(0.10, 0.055, Locked), 2)) * Within;
    // The way it flies: motes of dust that drift down the light, long and thin, each in a row of its own.
    float Row = floor(AsideY / 0.085), Odd = frac(sin(Row * 12.9898 + 4.1) * 43758.5453), Run = frac(AlongX / lerp(1.5, 2.9, Odd) - T * lerp(0.75, 1.35, frac(Odd * 7.3)) + Odd * 5.0);
    float Mote = smoothstep(0.76, 0.98, Run) * smoothstep(1.0, 0.985, Run) * step(0.35, frac(Odd * 3.7)) * saturate(1.2 - abs(frac(AsideY / 0.085) - 0.5) * 3.2) * saturate(0.03 / Pixel);
    float Ball = exp(-pow(AsideY / max(0.022, Pixel * 0.8), 2)) * saturate(0.03 / Pixel + 0.35);     // the line on which his ball will come
    float Fill = lerp(lerp(0.055, 0.09, Locked), 0.62, Passed) * (0.86 + 0.28 * Fine.g);      // the floor is seen through it until it is too late
    float Lit = Within * (Fill + Rim * lerp(lerp(0.16, 0.34, Locked), 0.75, Passed) + Mote * lerp(0.14, 0.34, Locked) + Ball * lerp(0.12, 0.38, Locked));
    Lit += (1 - Within) * Beside * Beside * 0.45 * Fill;                                             // and beside it, as wide as a man is: there it still brushes him
    float Drawn = saturate((Progress * (Aspect + 2) - AlongX) / 1.2) * saturate(AlongX * 2) * saturate((Aspect - AlongX) * 1.2);
    float Line = smoothstep(0.055 + Pixel, 0.0, abs(Out - 0.035)) * lerp(0.25, 0.55, Locked);        // on a floor that is bright already the edge is a dark one
    return float3(Lit, max(Within * (0.10 + 0.22 * Fill), Line), saturate(0.42 + Passed * 0.35 + Rim * 0.15 * Locked)) * float3(Dark * Drawn, Dark * Drawn * Level, 1);
} else {
    float2 B = float2(Q.x * 2 - 1, Q.y);
    float R = length(B), Glow = (0.12 + smoothstep(0.44, 0.62, Grain.r + 0.05 * sin(T * 2.1 + Grain.b * 9))) * saturate((1.02 - R - 0.35 * Grain.g) * 4);
    Shown = Glow * (0.75 + 0.25 * sin(T * 7 + Grain.b * 30));
    return float3(Shown * Level, 0, 0);
}
return float3(float2(Shown * lerp(0.72, 1.12, Grain.r), Seam) * Level, Pale);""".replace("SWEEP", SWEEP).replace("LANE", LANE)

# How much of the pigment lies there: it fills what is level and is missing where the ground is rough. Far away the picture cannot show that any more.
RELIEF = """float3 Flat = cross(ddx(Where), ddy(Where));
Flat = Flat / max(length(Flat), 0.00001);
Flat *= Flat.z < 0 ? -1 : 1;
float3 Bump = Bent.rgb - Flat;
float Far = saturate(length(fwidth(Where)) / 14 - 0.15);
float Lies = saturate(1.35 - length(Bump) * 1.9 - saturate(0.45 - Fine.r) * 1.5 - saturate(0.55 - Fine.a) * 1.7);
float Side = saturate(0.85 + dot(Bump, float3(-0.9, -0.6, 0.4)));
return float2(lerp(lerp(lerp(0.15, 0.45, Night), 1, Lies), 0.92, Far), Side);"""

# What stays on the ground where a banner stands, lit like the ground: the ground swept away from the pole (Kind 0), the feet of whoever has walked round it, one
# print after the other (1), and the furrow that Higaki draws with the butt of his spear (2). Width: metres from the pole to the edge. Progress: 0, how low the
# grass lies; 1, how much of the way round has been walked. Grass0 to Grass3: how much grass grows there, four places in each of four rows; straw lies only where it does.
# No ground is known here, and it may be pale or dark. So every line is two: a hollow that is darker than any of them, and beside it what was thrown out, dry and paler.
TRODDEN_LOOK = """float2 B = (UV * 2 - 1) * (Width + 0.45);
float R = length(B), Turn = atan2(B.y, B.x) / 6.28318 + 0.5, Pixel = max(length(fwidth(Where)) * 0.0065, 0.0008), Ragged = (Fine.r - 0.5) * 0.16 + (Fine.a - 0.5) * 0.05;
float3 Px = ddx(Where), Py = ddy(Where), Up = cross(Px, Py), Colour = 0, Pale = float3(0.34, 0.275, 0.185), Hollow = float3(0.026, 0.020, 0.014);
float Above = Where.z + Eye.z - Bed.x - dot(Where.xy + Eye.xy, Bed.yz);                                // the ground as in GROUND_COLOUR: nothing on whoever stands there
float Level = smoothstep(0.25, 0.5, abs(Up.z) / max(length(Up), 0.00001)) * (1 - smoothstep(Bed.w, Bed.w + 10, Above)), Veil = 0, High = 0;       // not on the flanks of stones, nor on the pole. High: centimetres
if (Kind < 0.5) {
    float2 G = clamp(UV * 4 - 0.5, 0, 2.999), F = frac(G);
    int2 C = int2(G);
    float4 Upper = C.y < 1 ? Grass0 : C.y < 2 ? Grass1 : Grass2, Lower = C.y < 1 ? Grass1 : C.y < 2 ? Grass2 : Grass3;
    float Grown = saturate(lerp(lerp(Upper[C.x], Upper[C.x + 1], F.x), lerp(Lower[C.x], Lower[C.x + 1], F.x), F.y));
    float Round = 6.28318 * Turn, Off = R - Width + Ragged * 0.9 + 0.045 * sin(Round * 5 + Seed * 9) + 0.03 * sin(Round * 13 + Seed * 23), Inside = saturate(R / Width);
    float Swept = smoothstep(-0.62, -0.22, Off) * smoothstep(0.02, -0.05, Off), Thrown = smoothstep(-0.05, 0.03, Off) * smoothstep(0.36, 0.08, Off + (Fine.b - 0.5) * 0.34 + 0.05 * sin(Round * 29 + Seed * 3));
    float Lies = smoothstep(0.05, 0.35, Inside) * smoothstep(0.03, -0.05, Off);
    Veil = (0.10 + 0.16 * Progress) * Lies * (0.6 + 0.8 * Fine.g);
    Colour = lerp(float3(0.075, 0.060, 0.042), float3(0.25, 0.215, 0.125), Grown) * Veil;             // swept earth is darker, and grass that lies throws back more of the sky
    float Dark = Swept * (0.62 + 0.34 * Fine.g);
    Colour = lerp(Colour, Hollow, Dark); Veil += Dark * (1 - Veil); High = -2.6 * Swept;
    for (int i = 0; i < 5; ++i) {
        float Long = 0.30 + 0.30 * frac(i * 0.618), Row = R / Long + i * 0.29, Ring = floor(Row), In = Row - Ring, Middle = max((Ring + 0.5 - i * 0.29) * Long, 0.05);
        float Many = max(floor(6.28318 * Middle / 0.050), 3), Place = frac(Turn + 0.035 * sin(R * 1.1 + i * 2.1)) * Many, Cell = floor(Place);
        float3 H = frac(sin(dot(float3(Cell, Ring * 7.0, i * 13.0 + Seed), float3(12.9898, 78.233, 37.719))) * float3(4375.85453, 2257.81459, 1964.23490));
        float Aside = (Place - Cell - 0.5) * 6.28318 * R / Many + (H.x - 0.5) * 0.026 + (In - 0.5) * (H.y - 0.5) * 0.085, Half = lerp(0.0028, 0.0066, H.z) * saturate(min(In, 1 - In) * 9);
        float Rim = smoothstep(Width - 0.75, Width - 0.25, Middle), Many2 = lerp(0.05, 0.34, smoothstep(0.2, 0.95, Inside)) + 0.22 * Progress * smoothstep(0.1, 0.6, Inside) + 0.30 * Rim;
        float There = step(frac(H.x * 7.7 + H.y * 3.1), Many2 * lerp(0.42, 1.0, Grown)) * step(Middle + (H.z - 0.3) * 0.22, Width + 0.16) * step(0.18, R);
        float Lit = There * saturate((Half - abs(Aside)) / Pixel + 0.5) * saturate(4 * Half / Pixel), Under = There * saturate((Half * 1.3 - abs(Aside - 0.009)) / Pixel + 0.5) * saturate(4 * Half / Pixel) * 0.6;
        float Straw = step(H.y * 0.93 + 0.05, Grown);                                                 // where nothing grows it is what the grit has scratched
        Lit *= lerp(0.45, 1, Straw);
        Colour *= 1 - Under; Veil += Under * (1 - Veil);
        float3 Stalk = lerp(float3(0.20, 0.165, 0.075), float3(0.42, 0.35, 0.20), H.y) * lerp(0.75, 1.1, In);
        Colour = lerp(Colour, lerp(H.z < 0.5 ? Hollow : Pale * 0.8, Stalk, Straw), Lit); Veil += Lit * (1 - Veil); High += 0.35 * Lit * Straw;
    }
    float Heaped = Thrown * lerp(0.30, 0.92, smoothstep(0.36, 0.60, Fine.a * 0.6 + Fine.g * 0.4));
    Colour = lerp(Colour, Pale * lerp(0.55, 1.2, Fine.b), Heaped); Veil += Heaped * (1 - Veil); High += 3.2 * Heaped;
} else if (Kind < 1.5) {
    float Wide = 0.30, From = Width * 0.42, Lane = floor((R - From) / Wide), Lanes = floor(Width * 0.53 / Wide), To = From + Lanes * Wide, Middle = From + (Lane + 0.5) * Wide;
    float Front = Progress + (Fine.r - 0.5) * 0.02, Walked = saturate((Front - Turn) * 60 + 0.5) * step(0.001, Progress);
    float Band = smoothstep(-0.06, 0.08, R - From + Ragged) * smoothstep(-0.06, 0.08, To - R + Ragged);
    Veil = Walked * Band * (0.30 + 0.34 * smoothstep(0.30, 0.62, Fine.g * 0.7 + Fine.b * 0.45)); Colour = float3(0.150, 0.118, 0.078) * Veil; High = -0.8 * Walked * Band;
    float Many = max(floor(6.28318 * Middle / 0.38), 3), Shift = frac(Lane * 0.37 + 0.11), At = Turn * Many - Shift, Cell = floor(At), Of = fmod(Cell + Many, Many);
    float3 H = frac(sin(dot(float3(Of, Lane * 7.0, Seed + 3.0), float3(12.9898, 78.233, 37.719))) * float3(4375.85453, 2257.81459, 1964.23490));
    float2 P = float2((At - Cell - 0.5) * 6.28318 * R / Many - (H.x - 0.5) * 0.08, R - Middle - (fmod(Of, 2) * 2 - 1) * 0.050 - (H.y - 0.5) * 0.06);
    float S, K; sincos((H.z - 0.5) * 1.1, S, K); P = float2(P.x * K - P.y * S, P.x * S + P.y * K);
    float Slim = lerp(0.043, 0.056, smoothstep(-0.10, 0.08, P.x)) * (1 - 0.22 * exp(-pow((P.x + 0.015) / 0.04, 2)));
    float Beyond = (length(P / float2(0.135, Slim)) - 1) * 0.055 + (Fine.a - 0.5) * 0.022, Stood = step((Cell + 0.5 + Shift) / Many, Progress) * step(0, Lane) * step(Lane, Lanes - 0.5) * step(H.y, 0.94);
    float Foot = Stood * saturate(0.5 - Beyond / max(Pixel, 0.010)), Lip = Stood * smoothstep(-0.004, 0.010, Beyond) * smoothstep(0.062, 0.020, Beyond) * lerp(0.95, 0.55, smoothstep(-0.12, 0.12, P.x)) * smoothstep(0.22, 0.52, Fine.b);
    Colour = lerp(Colour, Pale, Lip * 0.85); Veil += Lip * 0.85 * (1 - Veil); High += 1.6 * Lip;
    Colour = lerp(Colour, Hollow, Foot * 0.86); Veil += Foot * 0.86 * (1 - Veil); High -= 2.4 * Foot;
    // How far it goes, and where the way round begins, somebody has drawn into the earth with a stick
    float Edge = abs(R - Width + 0.02 + Ragged * 0.55 + 0.02 * sin(Turn * 44 + 1.3)), Begun = lerp(9, abs(B.y + Ragged * 0.3), step(B.x, 0) * step(From - 0.10, R) * step(R, Width));
    float Line = min(Edge, Begun), Scratch = 0.86 * saturate(0.5 - (Line - 0.026) / max(Pixel, 0.010)) * smoothstep(0.12, 0.30, Fine.g), Heap = 0.80 * smoothstep(0.022, 0.038, Line) * smoothstep(0.110, 0.045, Line + (Fine.b - 0.5) * 0.11) * smoothstep(0.32, 0.54, Fine.a * 0.6 + Fine.g * 0.4);
    Colour = lerp(Colour, Pale, Heap); Veil += Heap * (1 - Veil); High += 1.6 * Heap;
    Colour = lerp(Colour, Hollow, Scratch); Veil += Scratch * (1 - Veil); High -= 1.8 * Scratch;
} else {
    float Off = R - Width + Ragged * 0.8, Deep = saturate(0.5 - (abs(Off) - 0.085) / max(Pixel, 0.016)), Beside = abs(Off - 0.155), Within = abs(Off + 0.138);
    float Crumbs = max(smoothstep(0.105, 0.01, Beside) * smoothstep(0.36, 0.56, Fine.a), 0.7 * smoothstep(0.06, 0.02, Within) * smoothstep(0.42, 0.62, Fine.a));
    float Second = 0.55 * saturate(0.5 - (abs(Off + 0.31 + 0.05 * sin(Turn * 43)) - 0.016) / max(Pixel, 0.012)) * step(0.45, Fine.b);                     // it jumps as he drags it
    Veil = 0.10 * smoothstep(0.9, 0.0, abs(Off)); Colour = float3(0.05, 0.038, 0.027) * Veil;
    Colour = lerp(Colour, float3(0.022, 0.017, 0.013), max(Deep * 0.93, Second)); Veil += max(Deep * 0.93, Second) * (1 - Veil);
    Colour = lerp(Colour, float3(0.25, 0.20, 0.13), Crumbs * 0.8); Veil += Crumbs * 0.8 * (1 - Veil);
    High = 2.6 * Crumbs - 3.5 * smoothstep(0.10, 0.02, abs(Off));
}
// A decal that looks straight down has the axes of the world, so its normal is the one of the ground, bent by what is higher and lower on it.
Up /= max(length(Up), 0.00001); Up *= Up.z < 0 ? -1 : 1;
float3 Rx = cross(Py, Up), Ry = cross(Up, Px);
float Det = dot(Px, Rx);
float3 Slope = sign(Det) * (ddx(High) * Rx + ddy(High) * Ry) * saturate(1.3 - Pixel * 16);
Bump = normalize(max(abs(Det), 0.0001) * Up - Slope);
return float4(Colour / max(Veil, 0.001), saturate(Veil) * saturate(Strength) * Level);"""

GHOST_COLOUR = """float Facing = saturate(dot(normalize(Parameters.WorldNormal), Parameters.CameraVector)), Rim = pow(1 - Facing, 2.2);
float Band = 0.6 + 0.4 * sin(Where.z * 0.35 - T * 7);
float Kept = smoothstep(Gone - 0.12, Gone + 0.05, Grain.r + 0.05);
return float4(Colour.rgb * (Rim * 2.0 + 0.10 * Band) * Strength * Kept, saturate((0.10 + Rim * 0.35) * Strength * Kept));"""


# --- Unreal half ------------------------------------------------------------------------------------------------------

def arrow_parts():
    """The arrow points along +X with its tip at the origin. Returns (material, triangles of (position, uv))."""
    def tube(x0, r0, x1, r1, sides):
        faces = []
        for i in range(sides):
            a, b = 2 * math.pi * i / sides, 2 * math.pi * (i + 1) / sides
            ring = lambda x, r, t: ((x, r * math.cos(t), r * math.sin(t)), (x / 20.0, t / 6.2832))
            p, q, s, t = ring(x0, r0, a), ring(x1, r1, a), ring(x1, r1, b), ring(x0, r0, b)
            faces += [(p, q, s), (p, s, t)]
        return faces
    head = tube(-7.0, 0.55, -5.2, 1.15, 4) + tube(-5.2, 1.15, 0.0, 0.02, 4)
    feathers = []
    for i in range(3):
        a = 2 * math.pi * i / 3
        corner = lambda x, r, uv, a=a: ((x, math.cos(a) * r, math.sin(a) * r), uv)
        p, q, s, t = corner(-82.0, 0.4, (0, 0)), corner(-68.0, 0.4, (1, 0)), corner(-70.0, 1.9, (1, 1)), corner(-83.0, 2.3, (0, 1))
        feathers += [(p, q, s), (p, s, t), (p, s, q), (p, t, s)]
    return [("MI_BambooPale", tube(-85.0, 0.42, -7.0, 0.42, 6)), ("MI_IronForged", head), ("MI_HempPale", feathers)]


def rope_parts():
    """A metre of rope along +X, which the game stretches from point to point. Its strands are seen in the outline: four lobes that turn."""
    faces, sides, rings, radius = [], 8, 10, 1.5
    def at(i, k):
        turn = 2 * math.pi * k / sides + 5.0 * 2 * math.pi * i / rings / 4
        r = radius * (1 + 0.16 * math.cos(4 * 2 * math.pi * k / sides))
        return ((100.0 * i / rings, r * math.cos(turn), r * math.sin(turn)), (i * 1.0, k / sides))
    for i in range(rings):
        for k in range(sides):
            p, q, s, t = at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1)
            faces += [(p, q, s), (p, s, t)]
    return [("MI_Rope", faces)]


def noose_parts():
    """The loop at its end: two turns of the same rope, 30 cm across, and the knot at the origin. It lies ahead of the knot, in the plane of X and Y."""
    faces, sides, steps, big, small = [], 6, 40, 15.0, 1.3
    def at(i, k):
        round_, turn = 2 * math.pi * 2 * i / steps, 2 * math.pi * k / sides
        out = (big + 0.9 * math.sin(round_ / 2)) + small * math.cos(turn)
        return ((big - out * math.cos(round_), out * math.sin(round_), small * math.sin(turn) + 1.1 * math.cos(round_ / 2)), (i * 0.5, k / sides))
    for i in range(steps):
        for k in range(sides):
            p, q, s, t = at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1)
            faces += [(p, q, s), (p, s, t)]
    def lump(i, k):
        down, turn = math.pi * i / 6, 2 * math.pi * k / 8
        return ((-1.2 - 2.9 * math.cos(down), 2.1 * math.sin(down) * math.cos(turn), 2.1 * math.sin(down) * math.sin(turn)), (i * 0.4, k / 8))
    for i in range(6):
        for k in range(8):
            p, q, s, t = lump(i, k), lump(i + 1, k), lump(i + 1, k + 1), lump(i, k + 1)
            faces += [face for face in ((p, q, s), (p, s, t)) if len({tuple(round(c, 4) for c in corner[0]) for corner in face}) == 3]
    return [("MI_Rope", faces)]


class Builder:
    def __init__(self):
        self.assets = unreal.EditorAssetLibrary
        self.tools = unreal.AssetToolsHelpers.get_asset_tools()
        self.graph = unreal.MaterialEditingLibrary
        self.made = {}

    def load(self, path):
        asset = self.assets.load_asset(path) if self.assets.does_asset_exist(path) else None
        if asset is None:
            raise RuntimeError("%s is missing; run Tools/Editor/import_assets.py first" % path)
        return asset

    def create(self, name, asset_class, factory):
        path = FX + name
        asset = self.assets.load_asset(path) if self.assets.does_asset_exist(path) else self.tools.create_asset(name, FX.rstrip("/"), asset_class, factory)
        if asset is None:
            raise RuntimeError("could not create " + path)
        self.made[name] = asset
        return asset

    def import_file(self, source, folder):
        task = unreal.AssetImportTask()
        for name, value in (("filename", str(source)), ("destination_path", folder.rstrip("/")), ("destination_name", source.stem), ("automated", True),
                            ("replace_existing", True), ("save", False)):
            task.set_editor_property(name, value)
        self.tools.import_asset_tasks([task])
        if not task.get_editor_property("imported_object_paths"):
            raise RuntimeError("Unreal did not import %s" % source)
        return self.load(folder + source.stem)

    def textures(self):
        folder = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_intermediate_dir())) / "HataFx"
        folder.mkdir(parents=True, exist_ok=True)
        for name, make in TEXTURES.items():
            write_png(folder / (name + ".png"), *make())
            texture = self.made[name] = self.import_file(folder / (name + ".png"), FX)
            for key, value in (("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT), ("srgb", False), ("lod_group", unreal.TextureGroup.TEXTUREGROUP_EFFECTS)):
                texture.set_editor_property(key, value)

    def mesh(self, name, parts, reach):
        """Builds a static mesh. `reach` widens its bounds, because the shader moves the corners far away from the mesh."""
        mesh = self.create(name, unreal.StaticMesh, None)
        shape = unreal.StaticMesh.create_static_mesh_description(mesh)
        slots = []
        for material, faces in parts:
            group = shape.create_polygon_group()
            shape.set_polygon_group_material_slot_name(group, material or "Fx")
            slots.append(unreal.StaticMaterial(material_interface=self.load("/Game/Hata/Materials/" + material) if material else None, material_slot_name=material or "Fx"))
            for face in faces:
                corners = []
                for position, uv in face:
                    vertex = shape.create_vertex()
                    shape.set_vertex_position(vertex, unreal.Vector(*position))
                    corner = shape.create_vertex_instance(vertex)
                    shape.set_vertex_instance_uv(corner, unreal.Vector2D(*uv), 0)
                    corners.append(corner)
                shape.create_triangle(group, corners)
        mesh.set_editor_property("static_materials", slots)
        for side in ("positive_bounds_extension", "negative_bounds_extension"):
            mesh.set_editor_property(side, unreal.Vector(reach, reach, reach))
        mesh.build_from_static_mesh_descriptions([shape], False, False)
        if mesh.get_num_triangles(0) != sum(len(faces) for _, faces in parts):
            raise RuntimeError("%s has %d triangles" % (name, mesh.get_num_triangles(0)))

    def meshes(self):
        corner = lambda x, y: ((x - 0.5, y - 0.5, 0.0), (x, y))
        a, b, c, d = corner(0, 0), corner(1, 0), corner(1, 1), corner(0, 1)
        self.mesh("SM_FxQuad", [(None, [(a, b, c), (a, c, d)])], 6000.0)
        self.mesh("SM_FxArrow", arrow_parts(), 0.0)
        self.mesh("SM_FxRope", rope_parts(), 0.0)
        self.mesh("SM_FxNoose", noose_parts(), 0.0)

    # One material: properties, parameters, and nodes of HLSL. A node is (code, width, inputs) and perhaps the name of a second output of three numbers, which
    # "Node>Name" asks for. Inputs name another node, a parameter or one of the sources below.
    def material(self, name, properties, nodes, outputs, usage=("INSTANCED_STATIC_MESHES",), scalars=None, colour=False, soft=0.0, vectors=()):
        if self.assets.does_asset_exist(FX + name) and not self.assets.delete_asset(FX + name):      # emptying a loaded material stops 5.8.4 with an assertion
            raise RuntimeError("could not replace " + name)
        material = self.create(name, unreal.Material, unreal.MaterialFactoryNew())
        for key, value in dict({"two_sided": True}, **properties).items():
            material.set_editor_property(key, value)
        made = {}

        def add(expression, **values):
            node = self.graph.create_material_expression(material, expression, -300 * (1 + len(made) % 5), 150 * len(made))
            for key, value in values.items():
                node.set_editor_property(key, value)
            return node

        def join(source, target, pin):
            if not self.graph.connect_material_expressions(source, "", target, pin):
                raise RuntimeError("%s: could not connect %s" % (name, pin))

        def sample(texture, where):
            node = add(unreal.MaterialExpressionTextureSample, texture=self.made[texture], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            join(find(where), node, "UVs")
            if not self.graph.connect_material_expressions(node, "RGBA", made.setdefault("rgba" + where + texture, add(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=True)), ""):
                raise RuntimeError("%s: no RGBA output" % name)
            return made["rgba" + where + texture]

        def find(key):
            if key in made:
                return made[key]
            if key == "T":
                node = add(unreal.MaterialExpressionTime)
            elif key == "UV":
                node = add(unreal.MaterialExpressionTextureCoordinate)
            elif key == "Eye":                       # AHataFxDirector stands at the world's origin, so these are the component's own coordinates too
                node = add(unreal.MaterialExpressionTruncateLWC)
                join(add(unreal.MaterialExpressionCameraPositionWS), node, "")
            elif key == "Where":
                node = add(unreal.MaterialExpressionWorldPosition, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
            elif key == "Bent":                      # the normal of what a decal lies on, with the relief of its texture
                node = add(unreal.MaterialExpressionSceneTexture, scene_texture_id=unreal.SceneTextureId.PPI_WORLD_NORMAL)
            elif key == "Soft":                      # 0 where it touches the ground, 1 from 60 cm away
                node = add(unreal.MaterialExpressionDepthFade, fade_distance_default=60.0)
            elif key == "Data":                      # its only use is to tell the compiler that the shader reads the numbers of an instance
                node = add(unreal.MaterialExpressionPerInstanceCustomData, data_index=0)
            elif key in vectors:
                node = add(unreal.MaterialExpressionVectorParameter, parameter_name=key, default_value=unreal.LinearColor(0, 0, 0, 0))
                if not self.graph.connect_material_expressions(node, "RGBA", made.setdefault("rgba" + key, add(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=True)), ""):
                    raise RuntimeError("%s: no RGBA output" % name)
                node = made["rgba" + key]
            elif key in ("Grain", "Texel", "Big", "Fine", "Smoke"):
                node = sample(*{"Grain": ("T_FxNoise", "GrainUV"), "Smoke": ("T_FxSmoke", "SmokeUV"), "Texel": ("T_FxPuff", "TexelUV"), "Big": ("T_FxNoise", "BigUV"), "Fine": ("T_FxNoise", "FineUV")}[key])
            elif key in (scalars or {}):
                node = add(unreal.MaterialExpressionScalarParameter, parameter_name=key, default_value=scalars[key])
            elif key == "Colour" and colour:
                node = add(unreal.MaterialExpressionVectorParameter, parameter_name=key, default_value=unreal.LinearColor(1, 1, 1, 1))
            else:
                node = custom(key, *nodes[key])
            made[key] = node
            return node

        def custom(key, code, width, inputs, second=None):
            code, per_instance = re.subn(r"\bD\((\d+)\)", r"GetPerInstanceCustomData(Parameters, \1, 0.0f)", code)
            inputs = list(inputs) + (["Data"] if per_instance else [])
            pins = []
            for pin in inputs:
                entry = unreal.CustomInput()
                entry.set_editor_property("input_name", pin)
                pins.append(entry)
            node = add(unreal.MaterialExpressionCustom, code=code, description=key, inputs=pins, output_type=getattr(unreal.CustomMaterialOutputType, "CMOT_FLOAT%d" % width))
            if second:
                more = unreal.CustomOutput()
                more.set_editor_property("output_name", second)
                more.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
                node.set_editor_property("additional_outputs", [more])
            for pin in inputs:
                join(find(pin), node, pin)
            return node

        def exposed(source):
            """Brightness on the screen instead of in the world, so an effect reads the same at noon and at night."""
            node = add(unreal.MaterialExpressionEyeAdaptationInverse)
            join(source, node, "")
            return node

        for target, source in outputs.items():
            key, _, second = source.partition(">")
            if second:
                if not self.graph.connect_material_property(find(key), second, getattr(unreal.MaterialProperty, target)):
                    raise RuntimeError("%s: could not connect %s" % (name, target))
                continue
            key, _, part = source.partition(".")
            node = find(key)
            if part in ("rgb", "a"):
                mask = add(unreal.MaterialExpressionComponentMask, **{channel: channel in part for channel in "rgba"})
                join(node, mask, "")
                node = mask
            if target == "MP_EMISSIVE_COLOR":
                node = exposed(node)
            if target == "MP_OPACITY" and soft:      # fades where it touches a wall or the ground, which would otherwise cut it with a hard line
                fade = add(unreal.MaterialExpressionDepthFade, fade_distance_default=soft)
                join(node, fade, "")
                node = fade
            if not self.graph.connect_material_property(node, "", getattr(unreal.MaterialProperty, target)):
                raise RuntimeError("%s: could not connect %s" % (name, target))
        for kind in usage:
            self.graph.set_base_material_usage(material, getattr(unreal.MaterialUsage, "MATUSAGE_" + kind))
        errors = self.graph.recompile_material(material)
        if errors:
            raise RuntimeError("%s does not compile: %s" % (name, "; ".join(map(str, errors))))

    def materials(self):
        unlit, blend = {"shading_model": unreal.MaterialShadingModel.MSM_UNLIT}, unreal.BlendMode
        additive, over = dict(unlit, blend_mode=blend.BLEND_ADDITIVE), dict(unlit, blend_mode=blend.BLEND_ALPHA_COMPOSITE)
        fly, grain = ("UV", "T", "Eye"), ("return UV * 0.9 + D(16) * 7.7;", 2, ("UV",))
        self.material("M_FxSpark", additive, {"Move": (SPARK_MOVE, 3, fly), "Look": (SPARK_COLOUR, 3, ("UV", "T"))},
                      {"MP_WORLD_POSITION_OFFSET": "Move", "MP_EMISSIVE_COLOR": "Look"})
        self.material("M_FxPuff", {"blend_mode": blend.BLEND_TRANSLUCENT, "translucency_lighting_mode": unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_PER_VERTEX_NON_DIRECTIONAL},
                      {"Move": (PUFF_MOVE, 3, fly), "TexelUV": (PUFF_UV, 2, ("UV",)), "Look": (PUFF_COLOUR, 3, ("Texel",)), "Veil": (PUFF_OPACITY, 1, ("Texel", "T", "UV")),
                       "Rough": ("return 1;", 1, ())},
                      {"MP_WORLD_POSITION_OFFSET": "Move", "MP_BASE_COLOR": "Look", "MP_ROUGHNESS": "Rough", "MP_OPACITY": "Veil"}, soft=25.0)
        self.material("M_FxSmoke", {"blend_mode": blend.BLEND_TRANSLUCENT, "translucency_lighting_mode": unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_PER_VERTEX_NON_DIRECTIONAL},
                      {"Move": (SMOKE_MOVE, 3, fly), "BigUV": ("return UV * 0.55 + D(16) * 9.1 + float2(0, T * 0.10);", 2, ("UV", "T")), "SmokeUV": (SMOKE_UV, 2, ("UV", "T", "Big")),
                       "Look": (SMOKE_COLOUR, 3, ("Smoke",)), "Veil": (SMOKE_OPACITY, 1, ("Smoke", "T", "UV", "Where")), "Rough": ("return 1;", 1, ())},
                      {"MP_WORLD_POSITION_OFFSET": "Move", "MP_BASE_COLOR": "Look", "MP_ROUGHNESS": "Rough", "MP_OPACITY": "Veil"}, soft=55.0)
        self.material("M_FxDebris", {"blend_mode": blend.BLEND_MASKED, "tangent_space_normal": False, "opacity_mask_clip_value": 0.1},
                      {"Move": (DEBRIS_MOVE, 3, fly), "GrainUV": ("return UV * 0.35 + D(16) * 7.7;", 2, ("UV",)), "Look": (DEBRIS_COLOUR, 3, ("Grain", "UV")),
                       "Cut": (DEBRIS_MASK, 1, ("UV", "Grain")), "Rough": (DEBRIS_ROUGHNESS, 1, ()), "Facing": (FLAT_NORMAL, 3, ("Where",))},
                      {"MP_WORLD_POSITION_OFFSET": "Move", "MP_BASE_COLOR": "Look", "MP_OPACITY_MASK": "Cut", "MP_ROUGHNESS": "Rough", "MP_NORMAL": "Facing"})
        self.material("M_FxTrail", over, {"Move": (TRAIL_MOVE, 3, ("UV", "T")), "GrainUV": ("return float2(UV.y * 2.3 + D(12) * 3, UV.x * 0.15 + D(12) * 5);", 2, ("UV",)),
                                          "Look": (TRAIL_COLOUR, 4, ("UV", "T", "Grain"))},
                      {"MP_WORLD_POSITION_OFFSET": "Move", "MP_EMISSIVE_COLOR": "Look.rgb", "MP_OPACITY": "Look.a"})
        self.material("M_FxFlash", additive, {"Move": (FLASH_MOVE, 3, fly), "GrainUV": ("float2 Q = UV * 2 - 1; return D(17) > 3.5 ? UV * 0.75 + D(16) * 5.3 + float2(0, T * 0.35) : float2(atan2(Q.y, Q.x) / 6.2832 * 3, D(16));", 2, ("UV", "T")),
                                              "Look": (FLASH_COLOUR, 3, ("UV", "T", "Grain", "Soft"))},
                      {"MP_WORLD_POSITION_OFFSET": "Move", "MP_EMISSIVE_COLOR": "Look"})
        self.material("M_FxFlame", over, {"Move": (FLAME_MOVE, 3, fly), "BigUV": (FLAME_UV, 2, ("UV", "T")), "FineUV": (FLAME_UV_FINE, 2, ("UV", "T")),
                                          "Look": (FLAME_COLOUR, 4, ("UV", "Big", "Fine"))},
                      {"MP_WORLD_POSITION_OFFSET": "Move", "MP_EMISSIVE_COLOR": "Look.rgb", "MP_OPACITY": "Look.a"})
        # After the engine has made one picture of several: a hair of light on a sword that moves would else be torn to shreds by it, and a mark would smear.
        self.material("M_FxMark", dict(over, disable_depth_test=True, translucency_pass=unreal.MaterialTranslucencyPass.MTP_AFTER_MOTION_BLUR), {"Move": (MARK_MOVE, 3, ("UV",)), "GrainUV": ("return UV * 0.8 + D(3) * 0.37;", 2, ("UV",)),
                                                                        "Look": (MARK_COLOUR, 4, ("UV", "T", "Grain"))},
                      {"MP_WORLD_POSITION_OFFSET": "Move", "MP_EMISSIVE_COLOR": "Look.rgb", "MP_OPACITY": "Look.a"})
        ground = {"Kind": 0.0, "Progress": 1.0, "Aspect": 5.0, "Locked": 0.0, "Passed": 0.0, "Strength": 1.0, "Seed": 0.0, "Width": 1.0, "Night": 0.0}
        covers = ("Cover0", "Cover1", "Cover2", "Cover3", "Bed", "Ring")
        decal = {"material_domain": unreal.MaterialDomain.MD_DEFERRED_DECAL, "blend_mode": blend.BLEND_TRANSLUCENT, "two_sided": False}
        shown = {"FineUV": ("return (Where.xy + Eye.xy) * 0.0075;", 2, ("Where", "Eye")), "GrainUV": ("return UV * float2(max(1, Aspect * 0.4), 1) * 0.7 + Seed;", 2, ("UV", "Aspect", "Seed")),
                 "Shown": (GROUND_COLOUR, 3, ("UV", "T", "Grain", "Kind", "Progress", "Aspect", "Locked", "Passed", "Width", "Where", "Eye", "Fine") + covers)}
        # A line is powder that lies in the relief of the ground between two burnt edges. By day half of its brightness is the light of the scene, at
        # night it shines by itself. The engine multiplies the light of a decal with its opacity. That has to be high: a line that lets white ground
        # through is only a tint of it.
        self.material("M_FxGround", decal, dict(shown, Relief=(RELIEF, 2, ("Where", "Bent", "Fine", "Night")), Hue=("return lerp(Colour.rgb, Kind > 6.5 ? float3(0.86, 0.95, 1.0) : float3(1.0, 0.74, 0.46), Shown.z);", 3, ("Colour", "Shown", "Kind")),
                                                # Light lies on the floor and does not hide it. What it adds is divided by how much of the floor it covers, for the engine multiplies the two.
                                                Look=("""if (Kind > 6.5) { return Hue * Shown.x * Strength * lerp(0.75, 1.0, Relief.x) * lerp(0.62, 0.42, Night) / max(Shown.y * saturate(Strength), 0.02); }
return Hue * saturate(Shown.x) * Relief.x * Relief.y * Strength * lerp(0.60, 0.95, Night);""", 3, ("Hue", "Shown", "Strength", "Relief", "Night", "Kind")),
                                                Veil=("""if (Kind > 6.5) { return Shown.y * saturate(Strength); }
return max(saturate(Shown.x * Strength) * 0.92 * Relief.x, Shown.y * saturate(Strength) * (0.63 + 0.27 * Relief.x));""", 1, ("Shown", "Strength", "Relief", "Kind")),
                                                Dark=("return lerp(float3(0.02, 0.018, 0.016), saturate(Hue * 0.36 + 0.02), saturate(Shown.x * 1.4));", 3, ("Hue", "Shown"))),
                      {"MP_EMISSIVE_COLOR": "Look", "MP_OPACITY": "Veil", "MP_BASE_COLOR": "Dark"}, usage=(), scalars=ground, colour=True, vectors=covers)
        self.material("M_FxStain", decal, dict(shown, Look=("return Colour.rgb;", 3, ("Colour",)), Rough=("return Dull;", 1, ("Dull",)),
                                               Veil=("return saturate(Shown.x) * Strength;", 1, ("Shown", "Strength"))),
                      {"MP_BASE_COLOR": "Look", "MP_ROUGHNESS": "Rough", "MP_OPACITY": "Veil"}, usage=(), scalars=dict(ground, Kind=3.0, Dull=0.35), colour=True, vectors=covers)
        rows = ("Grass0", "Grass1", "Grass2", "Grass3", "Bed")
        self.material("M_FxTrodden", decal, {"FineUV": shown["FineUV"], "Look": (TRODDEN_LOOK, 4, ("UV", "Where", "Eye", "Fine", "Kind", "Progress", "Strength", "Width", "Seed") + rows, "Bump"), "Rough": ("return 0.93;", 1, ()),
                                               "Dull": ("return 0.12;", 1, ())},                 # against a low sun loose earth would else shine, and a dark hollow as well
                      {"MP_BASE_COLOR": "Look.rgb", "MP_ROUGHNESS": "Rough", "MP_SPECULAR": "Dull", "MP_OPACITY": "Look.a", "MP_NORMAL": "Look>Bump"}, usage=(), scalars={"Kind": 0.0, "Progress": 0.0, "Strength": 1.0, "Width": 4.5, "Seed": 0.0}, vectors=rows)
        ghost = {"GrainUV": ("return Where.xz * 0.012 + Where.y * 0.007;", 2, ("Where",)), "Look": (GHOST_COLOUR, 4, ("Where", "T", "Grain", "Colour", "Strength", "Gone"))}
        self.material("M_FxGhost", dict(over, two_sided=False), ghost, {"MP_EMISSIVE_COLOR": "Look.rgb", "MP_OPACITY": "Look.a"},
                      usage=("SKELETAL_MESH", "STATIC_MESH") if hasattr(unreal.MaterialUsage, "MATUSAGE_STATIC_MESH") else ("SKELETAL_MESH",),
                      scalars={"Strength": 1.0, "Gone": 0.0}, colour=True)

    def library(self):
        """Sounds whose file is new or has changed are imported here, with the settings of import_assets.py."""
        sounds, renewed = {}, 0
        for name, loop in sorted(sound_names().items()):
            source = sound_file(name)
            digest = hashlib.sha256(source.read_bytes()).hexdigest()
            sound = self.load(AUDIO + name) if self.assets.does_asset_exist(AUDIO + name) else None
            if sound is None or self.assets.get_metadata_tag(sound, "HataSource") != digest:
                sound = self.import_file(source, AUDIO)
                sound.set_editor_property("looping", loop)
                self.assets.set_metadata_tag(sound, "HataSource", digest)
                renewed += 1
            sounds[name] = sound
        unreal.log("HATA_FX %d of %d sounds imported" % (renewed, len(sounds)))
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.HataFxLibrary)
        library = self.create("DA_HataFx", unreal.HataFxLibrary, factory)
        library.set_editor_property("sounds", sounds)
        library.set_editor_property("materials", {name: asset for name, asset in self.made.items() if name.startswith("M_")})
        # The pot that flies is the one that the bomber has in his hand.
        library.set_editor_property("meshes", dict({name: asset for name, asset in self.made.items() if name.startswith("SM_")}, SM_FirePot_A=self.load("/Game/Hata/Props/SM_FirePot_A")))

    def run(self):
        for step in (self.textures, self.meshes, self.materials, self.library):
            unreal.log("HATA_FX step " + step.__name__)
            step()
        for folder in (FX, AUDIO):
            if not self.assets.save_directory(folder.rstrip("/"), only_if_is_dirty=True, recursive=True):
                raise RuntimeError("could not save " + folder)


def main():
    missing = [name for name in sound_names() if not sound_file(name).is_file()]
    if missing:
        raise SystemExit("HATA_FX FAIL no file for " + ", ".join(missing))
    if unreal:
        try:
            Builder().run()
        except Exception as error:
            unreal.log_error("HATA_FX FAIL %s" % error)
            raise                                    # the commandlet reports failure only for a script that raises
        unreal.log("HATA_FX PASS")
        return
    if len(sys.argv) > 1:
        folder = Path(sys.argv[1])
        folder.mkdir(parents=True, exist_ok=True)
        for name, make in TEXTURES.items():
            write_png(folder / (name + ".png"), *make())
    print("sounds: %d, textures: %s" % (len(sound_names()), ", ".join(TEXTURES)))


main()
