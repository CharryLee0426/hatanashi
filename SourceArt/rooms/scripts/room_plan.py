"""Turns one room description (SourceArt/rooms/<id>.json) into plain data that Unreal can place. Pure Python, no engine, no numpy.

Units and axes: metres, X forward, Y to the RIGHT, Z up, yaw in degrees clockwise from above. That is Unreal's frame divided by 100.
The meshes were modelled with their front towards Blender's -Y, which is +Y here. "face" gives the direction a front looks at;
"yaw" turns the mesh itself. face = yaw + 90.

A room file holds:
  id, map, kind, name     kind is the kind from Content/Data/run, or "hub"
  design                  silhouette, landmark, fight, story: one sentence each, for people
  light                   {"preset": name in shared/light.json, ...anything that differs}
                          "sky" may have a "low" between 0 and 0.5: how high (sine of the angle) the photograph is cut off at its horizon. What lies below is the sky above, mirrored. 0.175 takes the line of
                          trees out of OvercastDay, for rooms in which the land is open on both sides and "turn" can hide it nowhere
                          "fog" may have a second layer, "low": {"density", "falloff", "z": metres}: a sea of mist that lies in a valley below the room while the air of the room stays clear
                          "dawn_1" to "dawn_5" (up to 9, without a gap): the light of a room in which morning comes while one fights, a step for each part of the fight. Each says what is different from "light" itself, with
                          the fields of DAWN, and "lamps": 0..1, how much of the lamps and fires is left. Whoever raises "ev" makes the lamps darker as well: validate_rooms.py works out that the middle of the room never does. The map is built in the light of dawn_1. AHataRoomDawn::Show(World, step, seconds) glides to a step (2.5 s unless told);
                          asking for the step that is already there costs nothing. If a step turns the sun by more than a degree it goes out on the way and comes back in its new place: shadows never sweep through the room.
                          hata.RoomDawn <step> [seconds] shows it, and --shots takes a picture "dawn_<step>" of each
  ground                  {"layers": [base, a, b, cliff], "noise": metres, "seed": n, "flat": [x, y, r]}
                          "forest": colour of the forest far away, "loose": 0..1, how irregular its crowns are: 1 in chapter 2, not there in chapter 1, which was finished before
  height, paint           shapes, applied in order. A shape has "path" + "width", "area" (polygon) or "at" + "r", and "soft" metres of transition.
                          height: "to" (blend to this height; two heights for a path that climbs) or "by" (add). paint: "layer" 1..3 or "wet", and "amount" 0..1
  hills                   {"start": m, "rise": m, "open": [[yaw, half width], ...]} the country around the room
  holes                   [[x, y, r], ...] cut out of the ground
  water                   [{"path": [...], "width": m, "z": m, "look": material}]. Two heights, [first, last], for water that runs down along its path
  decks                   [{"area": [[x, y], ...], "z": m}]: boards above the ground that one walks on, a bridge or an upper floor. Markers in there stand on them and not on the ground below. Two heights, "z": [low, high], and
                          "along": [[x, y], [x, y]] from the lower end to the upper one are a flight of stairs. Where decks overlap the first one counts: list the stairs before the floors
  indoors                 true: things, rows, people, lamps, fires, smoke and mist take their height from the decks as markers do, and not from the ground below, so nothing has to say "z": 0. What stands on the edge between two
                          floors says its own "z", because the edge belongs to neither
  walk                    polygon of unseen walls around everything a player may reach; "block" lists further unseen walls
  fight                   [x, y, radius] of the fighting ground
  things                  {"m": mesh, "at": [x, y] or [x, y, z above ground], "z": height that does not follow the ground, "yaw" or "face", "pitch", "roll", "s": scale, "post": radius (a mesh with several uprights marks each of them), "cover": blows that break it (0 = none can; for things that somebody hides behind, instead of "post"), "solid": false, "shadow": false (a fire basket would draw a wheel of shadows round its own fire, and a lantern whose paper casts one shuts its own light in; small ones hanging up never cast any), "mats": {...}}
                          Shots do not hit the mesh of a cover but the circle of its marker, half as wide as the longer side of the mesh. "r" says otherwise, in metres. "tag" is the thing's row in
                          Content/Data/combat/things.json, which knows what is left of it: "bamboo" when it can break and "stone" when it cannot, unless told
                          "burns": {"point": ["stack", 0], "size": 1, "lumens": 1100, "smoke": 0.85}: straw that catches fire when the encounter says that this point is lit (AHataRoomBlaze)
                          "swings": {"when": moment, "by": degrees, "seconds": 8}: the leaf of a gate, which turns on its pivot (AHataRoomLeaf) once the moment has come, he looks at it, and at least half of the
                          "people" who push it are there; they go with it. Moments: see "then" of the people. Such a thing is no post and no cover, and it is shut again on the next visit
                          "lay": true: lies on the slope as a mat does, and does not stand upright on it; "rows" know the word too
                          "rail": true: a rail, 0.9 m high, that stops a man and lets every shot pass, also one from the floor below; "rows" know the word too. Such a thing is never a post. The component carries the tag of the covers, whose
                          meshes a shot ignores, so no rail may stand within 0.6 m of a cover
                          "needs" and "blocks": lists of flags of the story, as for people: only there when all of the first are set and none of the second
                          "on": [x, y]: takes the height of the ground from there and not from under itself, so that it keeps to the house it hangs on
  cells                   {"cell": "B", "at": [x, y], "yaw" or "face", "roof": false for a bare one, "solid", "mats": {...}, "hang": [[mesh, along, out, up, turn, mats], ...]}: a house of a town street with the roof that
                          belongs to it. "hang" is what hangs on it or lies in it, seen by somebody in the street: metres to his right of the middle of the front, metres towards him, metres
                          above the ground, and if need be degrees and other materials. load() makes things of all of it
  houses                  {"layout": name in layouts.json, "at": [x, y], "face": yaw of the long side with the door, "without": parts to leave out,
                          "open": corners or wall middles without a post, as [-1..1, -1..1]}
  sets                    {"set": name in shared.json, "at", "yaw", "z"}: a far place that several rooms see, such as the fort. It is a piece of a room file with its own
                          "height", "paint", "things", "rows", "plants", "fires", "smoke", "mist" and "lamps", in a frame of its own: X away from the room, heights from "z" on. Nothing in it is solid.
                          Its paint names surfaces, not numbers; of a list the room takes the first that it has. "clear" lists shapes where the ground keeps its own colours instead of those of a forest far away, "fine" is the
                          size of the ground's cells there, and "mats" changes the materials of all its things and rows. A room may say "mats" as well: the keep has two lit windows, and none by day
  rows                    {"m": mesh or list, "pts": [...], "step": module length, "post": true}: modules laid end to end. "z": a height that does not follow the ground. "turn": every module turned that many degrees on its pivot and not
                          stretched, for things that stand or lie side by side; "loose": [metres, degrees] of disorder among them
  plants                  {"m": mesh or list, a shape or "ring": [r0, r1], "every": m, "s": [min, max], "on": layer, "clump": 0..1, "line": yaw, "seed": n}
                          Rings also take "open": [[yaw, half width], ...] (no plants there up to "shut" metres, 100 unless told, or at any distance with "clear") and "near": the meshes within 36 m,
                          "far": [[metres, part of a mesh name, what replaces it], ...] for cheaper copies in the distance, "shade": metres beyond which nothing casts a shadow,
                          and "sparse": [metres, share that is left out from there on]. "beyond": [metres outside the walk area, share that is left out there].
                          Trees that nobody can see from the walk area are left out (hide_forest)
  fires, lamps, smoke, embers, mist
                          A lamp that nobody sees, for what walls and mats give back, takes "wide": [metres along x, metres along y]: a sheet that shines down only. A naked one under a ceiling burns a white
                          patch into the beam above it
  panes                   {"at": middle of a wall of paper, "yaw": into the room, "size": [width, height], "share": 0.3, "reach": 20, "shadow": true}: the light of the sky that comes through it, share times the
                          brightness of the sky. It grows with the steps of a dawn; the lamps do the opposite. "pitch": -90 lays it under the ceiling and lets it shine down: the day that has come in and goes round
                          in the room, for from the windows alone it never reaches the middle. "shine": how much of it one sees again in a polished floor, 0.4 unless told
  people                  {"who": body of the cast, or the id of a body in Content/Data/bodies, which knows its mesh and its scale, "does": "gunner", a loop of room_clips.py or a clip of the fighters, "at": [x, y] or [x, y, z above ground], "z": as for things, "face": where he looks,
                          "s": scale, "post": radius, "alarm": a clip of the fighters, "needs" and "blocks": lists of flags, "holds": a mesh between his hands, or on the right palm if there is also "left": a mesh in his left hand}: somebody who only belongs to the picture (AHataRoomPerson). He breathes, but no rule knows of him. When he stands
                          between the camera and a fighter he turns into a sieve like the things that fade. With "post" nobody
                          walks through him; without it he must stand where nobody gets. A gunner stands behind the first end of the lane that he fires down.
                          While there is fighting he does what "alarm" says. Whoever "needs" a flag of the story comes only when it is set, and with one of those in "blocks" he is there no longer; it is
                          asked once, on entering, so he stands where nobody gets and has no "post". hata.RoomFlags <flags> shows them for pictures
                          "then": {"when": moment, "at", "z", "face", "does", "post"}: from that moment on he is there instead, and does that. He goes while neither place is in the picture, and not to where a
                          fighter stands. With "hidden": true nobody sees him before. A moment is "quiet" (the last enemy has fallen), "open" (what is said by itself has been said), or the id of a line that is
                          said in this room: from this line on, and at the latest when the room opens. hata.RoomCue <moment> lets it come for pictures.
                          "pushes": loop, in "then": his hands are on the nearest thing that "swings"; when it opens he goes with it and does this loop.
                          "returns": 1 or 2, in a place of rest: he is the first or second of the men who are given back to the list there, with that man's body, and not there when nobody is
  markers                 start, enemies, doors, clues, npcs, reward, listen, look, points. Posts come from things and rows with "post", covers from things with "cover".
                          "points": [{"id": one of POINT_IDS, "order": n, "at": [x, y] or [x, y, z above the floor], "yaw": where it faces, "r": metres}, ...]: places with a purpose. A lane has two, 2n and 2n+1
                          "look": [{"id": first line of a talk in which only the hero speaks, "at": [x, y, z above ground]}, ...]: the thing the talk is about, at the thing itself.
                          The picture turns to it. Without an id it serves every such talk of the room.
  shots                   {"game": [x, y, yaw], "fight": [x, y, yaw], "wide": {"eye": [...], "look": [...], "fov": n}}. "enter", the first thing one sees, comes from the start marker

What room_ch4_red_ridge, the yardstick of chapter 4, taught about red cloth:
  Nobody may stand in front of it. The camera of the fight sees a man at 12 m from -12 degrees (feet) to -4 (head) and the picture ends at +11.7. So the ground of the flags rises
  1.6 m within 4 to 5 m of the walk area, their first rank stands 5 m outside of it, and only bare poles are planted on every other side.
  A rank of flags is one line of "rows": "step" 1.05, "turn" 24, "loose" [0.24, 15], "vary" 0.05, "post": false, "solid": false. RedRidge_A/B are 27 m of hillside in one mesh, for 25 m and more away.
  The photograph behind the dawn sky has a line of trees over 160 degrees. "turn" of the sky puts it behind the hillside: a thing at yaw w for turn 0 stands at w - 360 * turn, the trees are at 35 to 195.
  "ragged" on a hill beyond 60 m makes white splinters, because the cells of the ground are metres wide there.
"""
import json
import math
import random
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
ROOMS = ROOT / "SourceArt" / "rooms"
INNER, CELL = 30.0, 0.25               # half size and grid of the finely meshed square; the walk area must stay inside
OUTER, GROWTH = 950.0, 1.13
LAYER_BASE = 0
# What a step of the dawn may change of the light of its room, and the fields inside. Everything else stays as the map was built.
DAWN = {"sky": {"nits", "cap", "horizon", "zenith", "glow"}, "sun": {"lux", "temperature", "pitch", "yaw"}, "sky_scale": None, "fog": {"density", "luminance", "glow"}, "ev": None, "warmth": None, "lamps": None}
# The camera of the fight, in metres and degrees: AHataCharacter and Config/DefaultGame.ini, [/Script/Hatanashi.HataCharacter]. How far behind him, to his right and above the middle of his body.
ARM, SHOULDER, ABOVE, LOOK_DOWN, LENS = 4.6, 0.55, 0.72, -12.0, 76.0
# Only their trunk stands on the ground. Grass grows and leaves lie under the crown, although the box of the mesh is as wide as that.
TREES = ("SM_Tree", "SM_RoomRoadTree", "SM_RoomStakeTree")


# Small maths -----------------------------------------------------------------------------------------------------------
def smooth(a, b, x):
    t = (x - a) / (b - a)
    t = 0.0 if t < 0 else 1.0 if t > 1 else t
    return t * t * (3 - 2 * t)


_LATTICE = (lambda g: [g.random() * 2 - 1 for _ in range(65536)])(random.Random(7))


def noise(x, y, seed=0):
    """Smooth value noise in -1..1."""
    xi, yi = math.floor(x), math.floor(y)
    fx, fy = x - xi, y - yi
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    row, col = ((yi + seed * 37) & 255) << 8, xi + seed * 101
    row2, a, b = ((yi + 1 + seed * 37) & 255) << 8, col & 255, (col + 1) & 255
    top = _LATTICE[row + a] * (1 - fx) + _LATTICE[row + b] * fx
    low = _LATTICE[row2 + a] * (1 - fx) + _LATTICE[row2 + b] * fx
    return top * (1 - fy) + low * fy


def fbm(x, y, seed=0, octaves=3):
    return sum(noise(x * 2 ** k, y * 2 ** k, seed + k) * 0.5 ** k for k in range(octaves))


def inside(poly, x, y):
    hit, j = False, len(poly) - 1
    for i in range(len(poly)):
        (xi, yi), (xj, yj) = poly[i][:2], poly[j][:2]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
            hit = not hit
        j = i
    return hit


def to_line(pts, x, y, closed=False):
    """Distance to a polyline, and how far along it the nearest point is."""
    best, along, run = 1e18, 0.0, 0.0
    ends = list(zip(pts, pts[1:])) + ([(pts[-1], pts[0])] if closed else [])
    for p, q in ends:
        dx, dy = q[0] - p[0], q[1] - p[1]
        l2 = dx * dx + dy * dy
        t = ((x - p[0]) * dx + (y - p[1]) * dy) / l2 if l2 else 0.0
        t = 0.0 if t < 0 else 1.0 if t > 1 else t
        ex, ey = x - p[0] - t * dx, y - p[1] - t * dy
        d = ex * ex + ey * ey
        l = math.sqrt(l2)
        if d < best:
            best, along = d, run + t * l
        run += l
    return math.sqrt(best), along


def rounded(pts, sub=4):
    """The same path with soft bends."""
    if len(pts) < 3:
        return [list(p) for p in pts]
    P = [[2 * a - b for a, b in zip(pts[0], pts[1])]] + [list(p) for p in pts] + [[2 * a - b for a, b in zip(pts[-1], pts[-2])]]
    out = []
    for i in range(1, len(P) - 2):
        for k in range(sub):
            t = k / sub
            out.append([0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t ** 2 + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3)
                        for p0, p1, p2, p3 in zip(P[i - 1], P[i], P[i + 1], P[i + 2])])
    return out + [list(pts[-1])]


class Shape:
    """Where an operation applies: 1 inside, falling to 0 over "soft" metres outside."""

    def __init__(self, item):
        self.soft = max(item.get("soft", 1.0), 1e-3)
        self.jitter, self.seed = item.get("ragged", 0.0), item.get("seed", 3)
        if "path" in item:
            self.kind, self.pts, self.reach = "path", rounded(item["path"]), item["width"] / 2
            self.length = sum(math.hypot(q[0] - p[0], q[1] - p[1]) for p, q in zip(self.pts, self.pts[1:]))
        elif "area" in item:
            self.kind, self.pts, self.reach = "area", item["area"], 0.0
        else:
            self.kind, self.pts, self.reach = "disc", [item["at"]], item["r"]
        pad = self.reach + self.soft + self.jitter
        xs, ys = [p[0] for p in self.pts], [p[1] for p in self.pts]
        self.box = (min(xs) - pad, min(ys) - pad, max(xs) + pad, max(ys) + pad)

    def distance(self, x, y):
        """Metres outside the shape; negative or 0 inside."""
        if self.kind == "disc":
            return math.hypot(x - self.pts[0][0], y - self.pts[0][1]) - self.reach
        if self.kind == "path":
            return to_line(self.pts, x, y)[0] - self.reach
        d = to_line(self.pts, x, y, True)[0]
        return -d if inside(self.pts, x, y) else d

    def __call__(self, x, y):
        b = self.box
        if x < b[0] or y < b[1] or x > b[2] or y > b[3]:
            return 0.0
        d = self.distance(x, y)
        if self.jitter:
            d += self.jitter * fbm(x * 0.7, y * 0.7, self.seed, 3)
        return 1 - smooth(0.0, self.soft, d)


# Ground ------------------------------------------------------------------------------------------------------------------
class Ground:
    def __init__(self, room):
        spec = room["ground"]
        self.seed, self.amount = spec.get("seed", 1), spec.get("noise", 0.05)
        self.walk = room["walk"]
        self.heights = [(Shape(item), item) for item in room.get("height", [])]
        self.paints = [(Shape(item), item) for item in room.get("paint", [])]
        self.hills = room.get("hills", {})
        self.holes = room.get("holes", [])
        self.clears, self.fine = [Shape(item) for item in room.get("clear", [])], room.get("fine", [])
        self.centre = [sum(p[k] for p in self.walk) / len(self.walk) for k in (0, 1)]

    def country(self, x, y):
        """Hills around the room. They start outside the walk area and leave the listed directions open."""
        h = self.hills
        if not h:
            return 0.0
        dx, dy = x - self.centre[0], y - self.centre[1]
        r = math.hypot(dx, dy)
        start = h.get("start", 26.0)
        if r <= start:
            return 0.0
        yaw = math.degrees(math.atan2(dy, dx))
        shut = 1.0
        for middle, half in h.get("open", []):
            off = abs((yaw - middle + 180) % 360 - 180)
            shut *= smooth(half * 0.7, half * 1.5, off)
        rise, seed = h.get("rise", 30.0), self.seed
        ridge = lambda f, k, n: 1.12 - math.sqrt(fbm(x * f, y * f, seed + k, n) ** 2 + 0.0144)          # rounded crests
        near = smooth(start, start + 60, r) * (0.16 + 0.16 * noise(x * 0.028, y * 0.028, seed + 5))
        mid = smooth(start + 15, start + 210, r) * (0.30 + 0.75 * ridge(0.0075, 9, 4))
        # One broad mountain here and there, or the crests all reach the same height and look like a wall of humps.
        bend = 70 * noise(x * 0.004, y * 0.004, seed + 21)
        broad = 0.5 + 0.5 * noise((x + bend) * 0.0021, (y - bend) * 0.0021, seed + 17)
        far = smooth(200, 640, r) * (0.35 + 0.55 * ridge(0.0034, 14, 5) ** 2 + 4.6 * broad ** 2 * (0.75 + 0.35 * ridge(0.0055, 25, 4)))
        ripple = smooth(start, start + 14, r) * (0.45 * fbm(x * 0.13, y * 0.13, seed + 3, 3) + 0.05 * (r - start) ** 0.5 * fbm(x * 0.04, y * 0.04, seed + 6, 3))
        return rise * (near * shut + mid * shut + far * max(shut, min(1.0, 1.9 * h.get("horizon", 0.35)))) + ripple

    def height(self, x, y):
        z = self.amount * fbm(x * 0.33, y * 0.33, self.seed, 3) + self.country(x, y)
        for shape, item in self.heights:
            w = shape(x, y)
            if w > 0:
                if isinstance(item.get("to"), list):
                    along = to_line(shape.pts, x, y)[1] / shape.length
                    z += (item["to"][0] + (item["to"][1] - item["to"][0]) * along - z) * w
                elif "to" in item:
                    z += (item["to"] - z) * w
                else:
                    z += item["by"] * w
        return z

    def clear(self, x, y):
        """1 where the ground far away was cleared of its forest."""
        return max((shape(x, y) for shape in self.clears), default=0.0)

    def slope(self, x, y, e=0.2):
        return math.hypot(self.height(x + e, y) - self.height(x - e, y), self.height(x, y + e) - self.height(x, y - e)) / (2 * e)

    def layers(self, x, y, slope=0.0):
        """Weights of layers 1..3 and wetness."""
        w = [0.0, 0.0, 0.0, 0.0]
        for shape, item in self.paints:
            a = shape(x, y) * item.get("amount", 1.0)
            if a <= 0:
                continue
            k = 3 if item["layer"] == "wet" else item["layer"] - 1
            if k == 3:
                w[3] = max(w[3], a) if a > 0 else w[3]
            elif k < 0:                      # layer 0 brings the base back
                w = [v * (1 - a) for v in w[:3]] + [w[3]]
            else:
                w = [v * (1 - a) + (a if i == k else 0) for i, v in enumerate(w[:3])] + [w[3]]
        cliff = smooth(0.75, 1.25, slope) * (1 - self.clear(x, y))
        if cliff:
            w = [v * (1 - cliff) for v in w[:3]] + [w[3]]
            w[2] += cliff
        return w


def ground_meshes(ground):
    """Four fine tiles in the middle and one ring that grows coarser towards the horizon. All edges meet exactly."""
    n = int(round(2 * INNER / CELL))
    pos, index = [], {}

    def vertex(key, x, y):
        if key not in index:
            index[key] = len(pos)
            pos.append((x, y, ground.height(x, y)))
        return index[key]

    grid = [[vertex((i, j), -INNER + i * CELL, -INNER + j * CELL) for j in range(n + 1)] for i in range(n + 1)]
    tiles = [[], [], [], [], []]
    hole = lambda x, y: any(math.hypot(x - a, y - b) < r for a, b, r in ground.holes)
    for i in range(n):
        for j in range(n):
            if ground.holes and hole(-INNER + (i + 0.5) * CELL, -INNER + (j + 0.5) * CELL):
                continue
            a, b, c, d = grid[i][j], grid[i + 1][j], grid[i + 1][j + 1], grid[i][j + 1]
            tile = tiles[(1 if i >= n // 2 else 0) + (2 if j >= n // 2 else 0)]
            tile += [(a, b, c), (a, c, d)] if (i + j) % 2 else [(a, b, d), (b, c, d)]
    rim = [grid[i][0] for i in range(n)] + [grid[n][j] for j in range(n)] + [grid[i][n] for i in range(n, 0, -1)] + [grid[0][j] for j in range(n, 0, -1)]
    step, size, before = CELL * 1.6, INNER, rim
    while size < OUTER:
        near = min([cell for low, high, cell in ground.fine if low <= size + step and size < high] + [step])
        size, step = size + near, step * GROWTH if near == step else step + near * (GROWTH - 1)
        k = size / INNER
        ring = []
        for q in rim:
            x, y = pos[q][0] * k, pos[q][1] * k
            pos.append((x, y, ground.height(x, y)))
            ring.append(len(pos) - 1)
        m = len(rim)
        for q in range(m):
            a, b, c, d = before[q], before[(q + 1) % m], ring[(q + 1) % m], ring[q]
            tiles[4] += [(a, d, c), (a, c, b)]
        before = ring
    normal = [[0.0, 0.0, 0.0] for _ in pos]
    for tile in tiles:
        for t, (a, b, c) in enumerate(tile):
            A, B, C = pos[a], pos[b], pos[c]
            ux, uy, uz, vx, vy, vz = B[0] - A[0], B[1] - A[1], B[2] - A[2], C[0] - A[0], C[1] - A[1], C[2] - A[2]
            nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
            if nz < 0:
                tile[t], nx, ny, nz = (a, c, b), -nx, -ny, -nz
            for q in (a, b, c):
                N = normal[q]
                N[0] += nx
                N[1] += ny
                N[2] += nz
    meshes = []
    colour = [None] * len(pos)
    for number, tile in enumerate(tiles):
        seen, P, N, UV, UV2, C, F = {}, [], [], [], [], [], []
        for tri in tile:
            corner = []
            for q in tri:
                if q not in seen:
                    seen[q] = len(P)
                    nx, ny, nz = normal[q]
                    l = math.sqrt(nx * nx + ny * ny + nz * nz) or 1.0
                    if colour[q] is None:
                        colour[q] = ground.layers(pos[q][0], pos[q][1], math.hypot(nx, ny) / max(nz, 1e-6))
                    P.append(pos[q])
                    N.append((nx / l, ny / l, nz / l))
                    UV.append((pos[q][0], pos[q][1]))
                    UV2.append((pos[q][2], ground.clear(pos[q][0], pos[q][1])))
                    C.append(colour[q])
                corner.append(seen[q])
            F.append(corner)
        meshes.append(dict(name="far" if number == 4 else str(number), pos=P, normal=N, uv=UV, uv2=UV2, colour=C, faces=F))
    return meshes


def water_mesh(item, name, ground, rocks):
    """A strip along a path. UV: metres across and along, so that the material can let it flow. Colour: R shallow, G close to a rock.

    The cells are 0.4 by 0.5 m up to 6 m from the walk area and grow from there: the surface is flat, and only the painted edges need them."""
    pts, run, half = rounded(item["path"], 8), 0.0, item["width"] / 2
    fine, falls = [pts[0]], item["z"] if isinstance(item["z"], list) else [item["z"]] * 2
    for p, q in zip(pts, pts[1:]):
        cuts = max(1, int(math.hypot(q[0] - p[0], q[1] - p[1]) / 0.5))
        fine += [[p[k] + (q[k] - p[k]) * (c + 1) / cuts for k in range(2)] for c in range(cuts)]
    rows, S, runs = [], [-half + item["width"] * j / max(4, int(item["width"] / 0.4)) for j in range(max(4, int(item["width"] / 0.4)) + 1)], []
    for i, p in enumerate(fine):
        a, b = fine[max(0, i - 1)], fine[min(len(fine) - 1, i + 1)]
        l = math.hypot(b[0] - a[0], b[1] - a[1]) or 1.0
        rows.append((p, (b[0] - a[0]) / l, (b[1] - a[1]) / l))
        run += math.hypot(p[0] - fine[i - 1][0], p[1] - fine[i - 1][1]) if i else 0.0
        runs.append(run)

    def away(x, y):
        return 0.0 if inside(ground.walk, x, y) else to_line(ground.walk, x, y, True)[0]

    def thin(gaps, step, places):
        """Keeps the first and the last place, and between them only as many as the distance asks for."""
        kept = [0]
        for k in range(1, len(places) - 1):
            if places[k + 1] - places[kept[-1]] > step + max(0.0, min(gaps[kept[-1]:k + 2]) - 6.0) * 0.12:
                kept.append(k)
        return kept + [len(places) - 1]

    few = rows[::max(1, len(rows) // 120)]
    cross = thin([min(away(p[0] - dy * s, p[1] + dx * s) for p, dx, dy in few) for s in S], 0.42, S)
    along = thin([min(away(p[0] - dy * s, p[1] + dx * s) for s in S[::max(1, len(S) // 24)]) for p, dx, dy in rows], 0.52, runs)
    P, N, UV, C, F = [], [], [], [], []
    for i in along:
        p, dx, dy = rows[i]
        z, steep = falls[0] + (falls[1] - falls[0]) * runs[i] / runs[-1], (falls[1] - falls[0]) / runs[-1]
        for j in cross:
            s = S[j]
            x, y = p[0] - dy * s, p[1] + dx * s
            P.append((x, y, z))
            N.append(tuple(v / math.hypot(steep, 1.0) for v in (-steep * dx, -steep * dy, 1.0)))
            UV.append((s, runs[i]))
            depth = z - ground.height(x, y)
            stone = max((1 - smooth(0.0, 0.55, math.hypot(x - a, y - b) - r) for a, b, r in rocks), default=0.0) if max(abs(x), abs(y)) < INNER else 0.0
            C.append((1 - smooth(0.02, 0.32, depth), stone, 0.0, 1.0))
    w = len(cross)
    for i in range(len(along) - 1):
        for j in range(w - 1):
            a = i * w + j
            F += [(a, a + 1, a + w + 1), (a, a + w + 1, a + w)]
    return dict(name=name, pos=P, normal=N, uv=UV, colour=C, faces=F)


def roof_mesh(ground, room):
    """The hollow of an underground room, from "roof": {"z": height, "noise": m, "holes": [[x, y, r]], "pillars": [[x, y, r]]}: a ceiling that comes down to the floor along the walk area and at each pillar."""
    spec, walk = room["roof"], room["walk"]
    x0, x1 = min(p[0] for p in walk) - 2.0, max(p[0] for p in walk) + 2.0
    y0, y1 = min(p[1] for p in walk) - 2.0, max(p[1] for p in walk) + 2.0
    step = 0.16
    nx, ny = int((x1 - x0) / step) + 1, int((y1 - y0) / step) + 1

    def at(x, y):
        rough = 0.30 * noise(x * 0.9, y * 0.9, 44) + 0.12 * noise(x * 2.7, y * 2.7, 45)
        far = to_line(walk, x, y, True)[0]
        low = smooth(0.02, 0.80, far - 0.05 + 0.6 * abs(rough)) if not inside(walk, x, y) else 0.0
        for a, b, r in spec.get("pillars", []):
            d = math.hypot(x - a, y - b)
            if d < r + 1.2:
                low = max(low, 1 - smooth(r - 0.42, r + 0.10 + 0.25 * (rough + 0.3), d))
        top = spec["z"] + spec.get("noise", 0.12) * fbm(x * 0.6, y * 0.6, 21, 3) - 0.45 * (1 - smooth(0.0, 1.8, far))
        for a, b, r in spec.get("pillars", []):
            top -= 0.45 * (1 - smooth(r, r + 1.5, math.hypot(x - a, y - b)))
        return top + (ground.height(x, y) - 0.35 - top) * low

    Z = [[at(x0 + i * step, y0 + j * step) for j in range(ny + 1)] for i in range(nx + 1)]
    P, N, UV, C, F = [], [], [], [], []
    for i in range(nx + 1):
        for j in range(ny + 1):
            gx = (Z[min(nx, i + 1)][j] - Z[max(0, i - 1)][j]) / (2 * step)
            gy = (Z[i][min(ny, j + 1)] - Z[i][max(0, j - 1)]) / (2 * step)
            l = math.sqrt(gx * gx + gy * gy + 1)
            P.append((x0 + i * step, y0 + j * step, Z[i][j]))
            N.append((gx / l, gy / l, -1 / l))
            UV.append((x0 + i * step, y0 + j * step))
            C.append((0.0, 0.0, 1.0, 0.0))        # layer 3 is projected from the side where the wall is steep
    for i in range(nx):
        for j in range(ny):
            x, y = x0 + (i + 0.5) * step, y0 + (j + 0.5) * step
            if any(math.hypot(x - a, y - b) < r for a, b, r in spec.get("holes", [])):
                continue
            a = i * (ny + 1) + j
            F += [(a, a + 1, a + ny + 2), (a, a + ny + 2, a + ny + 1)]
    return dict(name="roof", pos=P, normal=N, uv=UV, colour=C, faces=F)


def effect_meshes():
    """Cards that a material turns into fire, smoke and sparks. Colour R and G are random per card, B counts them from 0 to 1."""
    out = []
    for name, count, wide, tall in (("Flame", 5, 1.0, 1.5), ("Smoke", 24, 1.0, 1.0), ("Embers", 60, 1.0, 1.0)):
        g = random.Random(name)
        P, N, UV, UV2, C, F = [], [], [], [], [], []
        for k in range(count):
            a, b = g.random(), g.random()
            if name == "Flame":        # a broad one in the middle, smaller tongues beside it
                x, d, w, h = ((0, 0, 1.0, 1.0), (-0.26, 0.12, 0.66, 0.72), (0.27, 0.10, 0.62, 0.66), (-0.10, -0.14, 0.74, 0.82), (0.13, -0.16, 0.55, 0.60))[k]
            else:
                x, d, w, h = 0.0, 0.01 * k, 1.0, 1.0
            for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)):
                P.append((x * wide + (u - 0.5) * wide * w, d, v * tall * h))
                N.append((0.0, 1.0, 0.0))
                UV.append((u, 1 - v))
                UV2.append((a, (k + 0.5) / count if name == "Smoke" else b))        # smoke follows itself evenly; colours are bent on import
                C.append((a, b, k / max(1, count - 1), 1.0))
            F += [(4 * k, 4 * k + 1, 4 * k + 2), (4 * k, 4 * k + 2, 4 * k + 3)]
        out.append(dict(name=name, pos=P, normal=N, uv=UV, uv2=UV2, colour=C, faces=F))
    return out


def write_glb(path, mesh):
    """Binary glTF with positions, normals, two UV sets, colours and one material. The second UV set holds the height unless the mesh brings its own. glTF is right-handed with Y up: (x, y, z) here is (x, z, y) there."""
    def linear(v):          # Unreal stores vertex colours as sRGB bytes; this makes the byte equal to the wanted value
        v = 0.0 if v < 0 else 1.0 if v > 1 else v
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4

    P, F = mesh["pos"], mesh["faces"]
    out = [[P[i][0], P[i][2], P[i][1]] for i in range(len(P))]
    faces = []
    for a, b, c in F:       # front faces run counter-clockwise in glTF
        A, B, C, N = out[a], out[b], out[c], mesh["normal"][a]
        u, v = [B[k] - A[k] for k in range(3)], [C[k] - A[k] for k in range(3)]
        d = (u[1] * v[2] - u[2] * v[1]) * N[0] + (u[2] * v[0] - u[0] * v[2]) * N[2] + (u[0] * v[1] - u[1] * v[0]) * N[1]
        faces += (a, b, c) if d >= 0 else (a, c, b)
    flat = lambda rows: [v for row in rows for v in row]
    second = mesh.get("uv2") or [(p[2], 0.0) for p in P]
    blocks = [("POSITION", "VEC3", 5126, struct.pack("<%df" % (3 * len(P)), *flat(out))),
              ("NORMAL", "VEC3", 5126, struct.pack("<%df" % (3 * len(P)), *flat((n[0], n[2], n[1]) for n in mesh["normal"]))),
              ("TEXCOORD_0", "VEC2", 5126, struct.pack("<%df" % (2 * len(P)), *flat(mesh["uv"]))),
              ("TEXCOORD_1", "VEC2", 5126, struct.pack("<%df" % (2 * len(P)), *flat(second))),
              ("COLOR_0", "VEC4", 5126, struct.pack("<%df" % (4 * len(P)), *flat((linear(c[0]), linear(c[1]), linear(c[2]), c[3]) for c in mesh["colour"]))),
              (None, "SCALAR", 5125, struct.pack("<%dI" % len(faces), *faces))]
    views, accessors, blob = [], [], b""
    for name, kind, component, data in blocks:
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data), "target": 34963 if name is None else 34962})
        entry = {"bufferView": len(views) - 1, "componentType": component, "count": len(faces) if name is None else len(P), "type": kind}
        if name == "POSITION":
            entry.update(min=[min(p[k] for p in out) for k in range(3)], max=[max(p[k] for p in out) for k in range(3)])
        accessors.append(entry)
        blob += data
    tree = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": path.stem}],
            "meshes": [{"name": path.stem, "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2, "TEXCOORD_1": 3, "COLOR_0": 4}, "indices": 5, "material": 0}]}],
            "materials": [{"name": "Room"}], "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(blob)}]}
    text = json.dumps(tree).encode()
    text += b" " * (-len(text) % 4)
    path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(blob)) + struct.pack("<I4s", len(text), b"JSON") + text + struct.pack("<I4s", len(blob), b"BIN\0") + blob)


# Placement ------------------------------------------------------------------------------------------------------------------
# What a point can be for, as in Encounter.h. True: somebody has to walk up to it.
POINT_IDS = {"lane": False, "rack": True, "stake": True, "keg": True, "bell": True, "door": True, "banner": True, "stand": True, "boat": True, "stack": True,
             "hide": True, "hide_shelf": True, "pace": True, "drum": True, "post": True, "queue": True, "man": True, "plant": True, "run": True,
             "roster": True, "stair": True, "window": False, "attendant": True, "desk": True, "bowl": True}
ART_POSTS = {"SM_TempleGate_A": [[-1.5, 0, 0.17], [1.5, 0, 0.17], [-1.5, 1.25, 0.10], [1.5, 1.25, 0.10]]}        # as in kits/


def read_kits():
    """Every mesh of the room kits, from kits/<kit>.json, which build_room_kit.py writes for each room_kit_<kit>.py."""
    found = {}
    for path in sorted((ROOMS / "kits").glob("*.json")):
        if not path.name.endswith(".materials.json"):
            found.update(json.loads(path.read_text(encoding="utf-8")))
    return {name: found[name] for name in sorted(found)}


def read_shared():
    """shared.json, together with the materials that each kit brings along in kits/<kit>.materials.json (written as "materials" in shared.json)."""
    shared = json.loads((ROOMS / "shared.json").read_text(encoding="utf-8"))
    for path in sorted((ROOMS / "kits").glob("*.materials.json")):
        for name, entry in json.loads(path.read_text(encoding="utf-8")).items():
            if name in shared["materials"]:
                raise ValueError("%s: %s is already defined" % (path.name, name))
            shared["materials"][name] = entry
    return shared


class Library:
    """Sizes and content paths of every mesh a room may use."""

    def __init__(self):
        self.meshes = {}
        for name, entry in json.loads((ROOT / "SourceArt" / "asset_manifest.json").read_text(encoding="utf-8")).items():
            if name.startswith("SM_"):
                self.meshes[name] = dict(path=entry["content_path"], size=entry["size_m"], low=entry["min_m"], hulls=entry["collision_hulls"], kit=False, materials=entry["materials"], posts=ART_POSTS.get(name, []))
        for name, entry in read_kits().items():
            self.meshes[name] = dict(path="/Game/Hata/Maps/Kit/Meshes/" + name, size=entry["size_m"], low=entry["min_m"], hulls=entry["collision_hulls"], kit=True, materials=entry["materials"], posts=entry.get("posts", []))
        self.layouts = json.loads((ROOT / "SourceArt" / "layouts.json").read_text(encoding="utf-8"))["layouts"]

    def __getitem__(self, name):
        return self.meshes[self.full(name)]

    def full(self, name):
        for candidate in (name, "SM_" + name, "SM_%s_A" % name, "SM_Room%s_A" % name, "SM_Room" + name):
            if candidate in self.meshes:
                return candidate
        raise KeyError("no mesh is called %r" % name)

    def footprint(self, name):
        """Centre and half size on the ground, in this file's axes (Y to the right)."""
        e = self[name]
        return ((e["low"][0] + e["size"][0] / 2, -(e["low"][1] + e["size"][1] / 2)), (e["size"][0] / 2, e["size"][1] / 2))


def turned(x, y, yaw):
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return x * c - y * s, x * s + y * c


def room_clips():
    """The loops of room_clips.py: name without "room_" -> its entry in anim/clips.json."""
    return {name[len("room_"):]: entry for name, entry in json.loads((ROOMS / "anim" / "clips.json").read_text(encoding="utf-8"))["clips"].items()}


def pieces(does):
    """The meshes in the hands of somebody in a room, from the rows that also show the weapons of the fighters (SourceArt/anim/clips.json)."""
    clips = ("gun", "gun_aim", "gun_fire", "gun_reload_1", "gun_reload_2", "gun_reload_3", "gun_idle") if does == "gunner" else ("crowd", does)
    rows = json.loads((ROOT / "SourceArt" / "anim" / "clips.json").read_text(encoding="utf-8"))["weapons"]
    return sorted({row["mesh"] for name, row in rows.items() if name.split(":")[0].replace(".worn", "") in clips})


def body(who):
    """The mesh of a body without its "SK_", and how much larger it is than it was made. The people of chapter 3 are named by their id, because their own meshes come later."""
    for path in sorted((ROOT / "Content/Data/bodies").glob("*.json")):
        for entry in json.loads(path.read_text(encoding="utf-8")).get("bodies", []):
            if entry["id"] == who:
                return entry.get("mesh", "SK_" + who)[len("SK_"):], entry.get("scale", 1.0)
    return who, 1.0


def dawn_steps(light):
    """The steps of the dawn in a room's light, in their order: "dawn_1", "dawn_2" and so on."""
    return sorted(key for key in light if re.fullmatch(r"dawn_\d", key))


def at_dawn(light, step):
    """The light of a room at one step of its dawn, still to be laid over its preset."""
    out = {key: value for key, value in light.items() if key not in dawn_steps(light)}
    for key, value in light[step].items():
        out[key] = dict(out.get(key) or {}, **value) if isinstance(value, dict) else value
    return out


def yaw_of(item):
    return item["face"] - 90.0 if "face" in item else item.get("yaw", 0.0)


class Plan:
    def __init__(self, room, library=None):
        self.room, self.library = room, library or Library()
        self.ground = Ground(room)
        self.parts = []            # mesh, x, y, z, pitch, yaw, roll, scale xyz, solid, mats, group, cover
        self.posts, self.covers = [], []
        self.things()
        self.houses()
        self.rows()
        self.people = [self.person(item) for item in room.get("people", [])]
        for x, y, r in room.get("roof", {}).get("pillars", []):
            self.post(x, y, r)

    def put(self, mesh, x, y, dz=0.0, yaw=0.0, pitch=0.0, roll=0.0, s=1.0, solid=True, mats=None, group="things", shadow=True, z=None, cull=0.0, cover=False, rail=False):
        name = self.library.full(mesh)
        z = (self.base(x, y) if z is None else z) + dz
        s = s if isinstance(s, (list, tuple)) else (s, s, s)
        self.parts.append(dict(mesh=name, at=(x, y, z), rot=(pitch, yaw, roll), s=tuple(s), solid=bool(solid and self.library[name]["hulls"]), mats=mats or {}, group=group, shadow=shadow, cull=cull, cover=cover, rail=rail))
        return z

    def lying(self, x, y, yaw, half=0.7):
        """Pitch and roll of a thing that lies on the slope and does not stand upright on it."""
        c, k = math.cos(math.radians(yaw)) * half, math.sin(math.radians(yaw)) * half
        ahead = (self.ground.height(x + c, y + k) - self.ground.height(x - c, y - k)) / (2 * half)
        right = (self.ground.height(x - k, y + c) - self.ground.height(x + k, y - c)) / (2 * half)
        pitch = math.atan(ahead)
        return math.degrees(pitch), -math.degrees(math.atan(right * math.cos(pitch)))

    def post(self, x, y, radius):
        self.posts.append((x, y, self.base(x, y), radius))

    def floor(self, x, y):
        """The height one stands on: the boards of a deck, the steps of a flight of stairs, or the ground."""
        for deck in self.room.get("decks", []):
            if inside(deck["area"], x, y):
                if not isinstance(deck["z"], list):
                    return deck["z"]
                (ax, ay), (bx, by), (low, high) = *deck["along"], deck["z"]
                share = ((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2)
                return low + (high - low) * min(max(share, 0.0), 1.0)
        return self.ground.height(x, y)

    def base(self, x, y):
        """The height on which things stand that do not say their own."""
        return self.floor(x, y) if self.room.get("indoors") else self.ground.height(x, y)

    def person(self, item):
        x, y, above = (item["at"] + [0.0])[:3]
        if item.get("post"):
            self.post(x, y, item["post"])
        reach, (who, size) = read_shared()["camera"]["reach"], body(item["who"])
        return dict(who=who, does=item["does"], at=(x, y, item.get("z", self.base(x, y)) + above), face=item.get("face", 0.0), s=size * item.get("s", 1.0), post=item.get("post", 0.0),
                    alarm=item.get("alarm", ""), needs=item.get("needs", []), blocks=item.get("blocks", []), then=self.then(item), returns=item.get("returns", 0), holds=self.library.full(item["holds"]) if item.get("holds") else "", left=self.library.full(item["left"]) if item.get("left") else "",
                    fades=any(inside(self.room["walk"], *at) or to_line(self.room["walk"], *at, True)[0] < reach for at in [(x, y)] + ([item["then"]["at"][:2]] if "then" in item else [])))

    def then(self, item):
        """Where somebody is from a moment of the story on. None: he stays where he is."""
        if "then" not in item:
            return None
        then = item["then"]
        x, y, above = (then["at"] + [0.0])[:3]
        return dict(when=then["when"], hidden=item.get("hidden", False), at=(x, y, then.get("z", self.base(x, y)) + above), face=then.get("face", 0.0), does=then.get("does", item["does"]), post=then.get("post", 0.0), pushes=then.get("pushes", ""))

    def march(self, item):
        """The way of a file of soldiers as points on the ground every two metres, and for each of its groups how far along the way every man starts.
        Only every group walks in step, and the gaps differ, so nobody sees that they are all the same few men."""
        way, line = [], item["way"]
        for (ax, ay), (bx, by) in zip(line, line[1:]):
            steps = max(1, round(math.hypot(bx - ax, by - ay) / 2.0))
            way += [(ax + (bx - ax) * k / steps, ay + (by - ay) * k / steps) for k in range(steps)]
        way = [[x, y, self.ground.height(x, y)] for x, y in way + [tuple(line[-1])]]
        length = sum(math.dist(a, b) for a, b in zip(way, way[1:]))
        gap, groups = item.get("gap", 2.2), [[] for _ in item["who"]]
        men = int(length / gap)
        for k in range(men):
            groups[k * 7 % 11 % len(groups)].append(round((k + 0.24 * math.sin(k * 2.4)) * length / men % length, 3))
        return way, groups

    def things(self):
        for item in self.room.get("things", []):
            at = item["at"]
            pitch, roll = self.lying(at[0], at[1], yaw_of(item)) if item.get("lay") else (0.0, 0.0)
            self.put(item["m"], at[0], at[1], at[2] if len(at) > 2 else 0.0, yaw_of(item), pitch + item.get("pitch", 0.0), roll + item.get("roll", 0.0), item.get("s", 1.0), item.get("solid", True), item.get("mats"), shadow=item.get("shadow", item["m"] not in ("Lamp", "TownLantern_A")),
                     z=self.base(*item["on"]) if "on" in item else item.get("z"), cover="cover" in item, rail=item.get("rail", False))        # their light stands inside their paper
            if "from" in item or "until" in item:            # only there in some chapters: an actor of its own, which the game shows and hides
                self.parts[-1].update(chapters=[item.get("from", 0), item.get("until", 0)], group="things_%d_%d" % (item.get("from", 0), item.get("until", 0)))
            if item.get("needs") or item.get("blocks"):      # or only while the story stands there
                story = item.get("needs", []), item.get("blocks", [])
                both = "_%d_%d" % (item.get("from", 0), item.get("until", 0)) if "from" in item or "until" in item else ""
                self.parts[-1].update(story=story, group="things_%s_not_%s" % tuple("_".join(flag.removeprefix("flag_") for flag in flags) for flags in story) + both)
            if "burns" in item:                               # an actor of its own as well: AHataRoomBlaze
                name, order = item["burns"]["point"]
                point = next((p["at"] for p in self.room["markers"].get("points", []) if (p["id"], p.get("order", 0)) == (name, order)), at[:2])
                self.parts[-1].update(burns=dict(size=1.0, lumens=1100, smoke=0.85), group="burns_%s_%d" % (name, order))
                self.parts[-1]["burns"].update(item["burns"], point=point[:2])
            if "swings" in item:                              # and so is the leaf of a gate: AHataRoomLeaf
                self.parts[-1].update(swings=dict(dict(seconds=8.0), **item["swings"]), group="swings_%d" % len(self.parts))
            if "cover" in item:
                (cx, cy), (hx, hy) = self.library.footprint(item["m"])
                size = item["s"] if isinstance(item.get("s"), list) else [item.get("s", 1.0)] * 3
                px, py = turned(cx * size[0], cy * size[1], yaw_of(item))
                self.covers.append((at[0] + px, at[1] + py, item.get("r", max(hx * size[0], hy * size[1])), item["cover"], yaw_of(item), item.get("tag", "bamboo" if item["cover"] else "stone")))
            if item.get("post"):
                uprights, size = self.library[item["m"]]["posts"], item.get("s", 1.0)
                size = size if isinstance(size, list) else [size] * 3
                for x, y, radius in uprights if len(uprights) > 1 and not item.get("pitch") and not item.get("roll") else [(0, 0, item["post"])]:
                    px, py = turned(x * size[0], -y * size[1], yaw_of(item))
                    self.post(at[0] + px, at[1] + py, radius * max(size[:2]))

    def houses(self):
        for item in self.room.get("houses", []):
            layout = self.library.layouts[item["layout"]]
            xs, ys = [p[1] for p in layout], [-p[2] for p in layout]
            cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
            yaw = yaw_of(item)
            base = self.ground.height(*item["at"]) + item.get("dz", 0.0)
            for number, (name, x, y, z, turn) in enumerate(layout):
                if number in item.get("without", []):
                    continue
                px, py = turned(x - cx, -y - cy, yaw)
                self.put(name, item["at"][0] + px, item["at"][1] + py, yaw=yaw - turn, z=base + z, mats=item.get("mats"), group="house")
            for sx in (-1, 0, 1):              # corners and middles of the outer walls
                for sy in (-1, 0, 1):
                    if (sx or sy) and [sx, sy] not in item.get("open", []):
                        px, py = turned(sx * (max(xs) - min(xs)) / 2, sy * (max(ys) - min(ys)) / 2, yaw)
                        if item.get("post", True):
                            self.post(item["at"][0] + px, item["at"][1] + py, 0.3)

    def rows(self):
        for item in self.room.get("rows", []):
            names = item["m"] if isinstance(item["m"], list) else [item["m"]]
            g = random.Random(repr((self.room["id"], item["pts"])))
            for p, q in zip(item["pts"], item["pts"][1:]):
                l = math.hypot(q[0] - p[0], q[1] - p[1])
                count = max(1, round(l / item["step"]))
                stretch = l / count / item["step"]
                yaw = math.degrees(math.atan2(q[1] - p[1], q[0] - p[0]))
                for k in range(count):
                    x, y = p[0] + (q[0] - p[0]) * k / count, p[1] + (q[1] - p[1]) * k / count
                    ex, ey = p[0] + (q[0] - p[0]) * (k + 1) / count, p[1] + (q[1] - p[1]) * (k + 1) / count
                    if item.get("gaps") and k in item["gaps"]:
                        continue
                    za, zb = (item["z"], item["z"]) if "z" in item else (self.base(x, y), self.base(ex, ey))
                    tall = item.get("s", 1.0) * (1 + g.uniform(-1, 1) * item.get("vary", 0.0))
                    flip = item.get("flip", False)
                    if flip:                   # shows the other side: start at the far end, turned round
                        x, y, za, zb = ex, ey, zb, za
                    tilt = math.degrees(math.atan2(zb - za, l / count)) if item.get("tilt", True) else 0.0
                    name, turn, wide = names[g.randrange(len(names))], 180 if flip else 0, stretch
                    if "turn" in item:         # side by side: each in the middle of its own piece of the way
                        far, off = item.get("loose", [0.0, 0.0])
                        x, y, za = (x + ex) / 2 + g.uniform(-far, far), (y + ey) / 2 + g.uniform(-far, far), (za + zb) / 2
                        turn, tilt, wide = item["turn"] + g.uniform(-off, off), 0.0, item.get("s", 1.0)
                    roll = 0.0
                    if item.get("lay"):
                        za, (tilt, roll) = self.ground.height(x, y), self.lying(x, y, yaw + turn)
                    self.put(name, x, y, item.get("dz", 0.0), yaw + turn, pitch=tilt, roll=roll, s=(wide, item.get("s", 1.0), tall), solid=item.get("solid", True), mats=item.get("mats"), group="rows", z=za, rail=item.get("rail", False))
                    if item.get("post", True) and item.get("solid", True) and not item.get("rail"):
                        self.post((x + ex) / 2 if not flip else (x + p[0] + (q[0] - p[0]) * k / count) / 2, (y + ey) / 2 if not flip else (y + p[1] + (q[1] - p[1]) * k / count) / 2, 0.35)

    def seen_through(self):
        """Marks what the camera must slide past ("slender") and what it must look through ("fades"). Only things in the walk area or close to it can come between the camera and
        a fighter. What is not solid does not stop the camera, which hangs a few metres behind him."""
        camera = json.loads((ROOMS / "shared.json").read_text(encoding="utf-8"))["camera"]
        for p in self.parts:
            thing, (x, y) = self.library[p["mesh"]], p["at"][:2]
            wide, posts = thing["size"][:2], thing["posts"]
            # Behind a cover one stands with the camera in the open, so it is never in the camera's way.
            p["slender"] = bool(p["solid"] and (p["cover"] or p["mesh"] in camera["slender"] or min(wide) < 0.75 and max(wide) < 1.2 or posts and len(posts) == thing["hulls"] and max(post[2] for post in posts) <= 0.4))
            reach = 1.5 if p["solid"] else camera["reach"] if p["mesh"] in camera["fades"] else 0.0
            near = reach > 0 and (inside(self.room["walk"], x, y) or to_line(self.room["walk"], x, y, True)[0] < reach)
            # Whoever is named fades however low it is: a curtain under the eaves is short, but it hangs at the height of the camera.
            p["fades"] = near and (p["mesh"] in camera["fades"] or p["slender"] and thing["size"][2] * p["s"][2] > 0.9)

    # Growing things are only worked out for the build, because they take the longest.
    def plants(self):
        solid = []
        for part in self.parts:
            (cx, cy), (hx, hy) = self.library.footprint(part["mesh"])
            if "chapters" in part or "story" in part:                    # the grass is the same in every chapter
                continue
            if part["at"][2] > self.ground.height(part["at"][0], part["at"][1]) + 1.6 or part["mesh"].startswith(TREES) or "Bamboo_" in part["mesh"]:
                continue
            solid.append((part["at"][0], part["at"][1], part["rot"][1], cx * part["s"][0], cy * part["s"][1], hx * part["s"][0], hy * part["s"][1]))
        cells = {}
        for item in solid:
            reach = math.hypot(item[5] + abs(item[3]), item[6] + abs(item[4]))
            for i in range(int((item[0] - reach) // 4), int((item[0] + reach) // 4) + 1):
                for j in range(int((item[1] - reach) // 4), int((item[1] + reach) // 4) + 1):
                    cells.setdefault((i, j), []).append(item)

        def covered(x, y, pad):
            for px, py, yaw, cx, cy, hx, hy in cells.get((int(x // 4), int(y // 4)), ()):
                u, v = turned(x - px, y - py, -yaw)
                if abs(u - cx) < hx + pad and abs(v - cy) < hy + pad:
                    return True
            return False

        for number, item in enumerate(self.room.get("plants", [])):
            names = item["m"] if isinstance(item["m"], list) else [item["m"]]
            g = random.Random(repr((self.room["id"], number, item.get("seed", 0))))
            every, lo, hi = item["every"], *item.get("s", [0.85, 1.2])
            line = item.get("line")
            shape = None if "ring" in item else Shape(dict(item, soft=item.get("soft", 0.01)))
            if shape:
                x0, y0, x1, y1 = shape.box
            else:
                cx, cy = self.ground.centre
                r0, r1 = item["ring"]
                x0, y0, x1, y1 = cx - r1, cy - r1, cx + r1, cy + r1
            mx, my = (x0 + x1) / 2, (y0 + y1) / 2
            half = math.hypot(x1 - x0, y1 - y0) / 2 if line is not None else max(x1 - x0, y1 - y0) / 2
            across = item.get("across", every)
            layer, clump, shut = item.get("on"), item.get("clump", 0.0), [Shape(a) for a in item.get("not", [])]
            jitter = item.get("jitter", 0.42 if line is None else 0.12)
            for i in range(int(2 * half / every) + 1):
                for j in range(int(2 * half / across) + 1):
                    u, v = -half + (i + g.uniform(-jitter, jitter)) * every, -half + (j + g.uniform(-jitter, jitter)) * across
                    luck, spin, size, pick, lean = g.random(), g.uniform(0, 360), g.uniform(lo, hi), g.randrange(len(names)), g.uniform(-1, 1)
                    if line is not None:
                        u, v = turned(u, v, line)
                    x, y = mx + u, my + v
                    if shape:
                        if luck > shape(x, y):
                            continue
                    else:
                        r = math.hypot(x - cx, y - cy)
                        if not r0 <= r < r1:
                            continue
                        if r < 36 and "near" in item:
                            pick = pick % len(item["near"])
                        yaw = math.degrees(math.atan2(y - cy, x - cx))
                        if r < (1e9 if item.get("clear") else item.get("shut", 100)) and any(abs((yaw - a + 180) % 360 - 180) < b for a, b in item.get("open", [])):
                            continue
                    if clump and noise(x * 0.35, y * 0.35, 31 + number) * 0.5 + 0.5 < clump * (0.55 + 0.45 * luck):
                        continue
                    if any(luck < s(x, y) for s in shut):
                        continue
                    if layer is not None and max(abs(x), abs(y)) < 60:
                        w = self.ground.layers(x, y)
                        have = max(0.0, 1 - sum(w[:3])) if layer == 0 else w[layer - 1]
                        if luck > have ** item.get("strict", 1.5) or w[3] > 0.6:
                            continue
                    if item.get("outside") and inside(self.room["walk"], x, y):
                        continue
                    if max(abs(x), abs(y)) < INNER and covered(x, y, item.get("pad", 0.10)):
                        continue
                    if self.ground.slope(x, y) > item.get("steep", 1.1):
                        continue
                    if not shape and r >= item.get("sparse", [1e9])[0] and spin * 7.13 % 1 < item["sparse"][1]:
                        continue
                    if "beyond" in item and spin * 7.13 % 1 < item["beyond"][1] and not inside(self.room["walk"], x, y) and to_line(self.room["walk"], x, y, True)[0] > item["beyond"][0]:
                        continue
                    name = (item["near"] if not shape and r < 36 and "near" in item else names)[pick]
                    for beyond, find, put in item.get("far", []):
                        name = name.replace(find, put) if math.hypot(x - self.ground.centre[0], y - self.ground.centre[1]) >= beyond else name
                    self.put(name, x, y, item.get("dz", 0.0) * size, spin, pitch=lean * item.get("lean", 4.0), s=size, solid=item.get("solid", False), group="plants",
                             shadow=item.get("shadow", True) and (bool(shape) or r < item.get("shade", 1e9)), cull=item.get("cull", 0.0), mats=item.get("mats"))
        self.hide_forest()

    def hide_forest(self):
        """Leaves out the trees that nobody can see: behind the rows in front of them or behind a hill, from every place the camera can take.
        That is the walk area and 4.5 m around it, because the camera hangs behind the player and the unseen walls do not stop it."""
        trees = [k for k, p in enumerate(self.parts) if "Cedar" in p["mesh"] and not p["solid"]]
        if not trees or not self.room.get("walk"):
            return
        walk, (cx, cy), eyes = self.room["walk"], self.ground.centre, []
        xs, ys = [int(p[0] / 2.5) for p in walk], [int(p[1] / 2.5) for p in walk]
        for i in range(min(xs) - 3, max(xs) + 4):
            for j in range(min(ys) - 3, max(ys) + 4):
                x, y = i * 2.5, j * 2.5
                if inside(walk, x, y) or to_line(walk, x, y, True)[0] < 4.5:
                    eyes += [(x, y, 1.0), (x, y, 4.2)]
        seen = self.forest_seen(trees, eyes)
        gone = {k for k in trees if k not in seen and math.hypot(self.parts[k]["at"][0] - cx, self.parts[k]["at"][1] - cy) > 45.0}
        self.parts = [p for k, p in enumerate(self.parts) if k not in gone]

    def forest_seen(self, trees, eyes):
        """The trees that can be seen from at least one of the eyes (x, y, metres above the ground).

        From every eye the view is cut into columns of half a degree, and each column is a row of bits, a quarter of a degree each.
        A bit that LAYERS crowns or the ground cover is shut. Crowns cover with less than their size and are seen with all of it, so a doubtful tree counts as seen.
        """
        columns, low, step, layers = 720, -14.0, 0.25, 3
        cx, cy = self.ground.centre
        size, half = 6.0, 34
        grid = [[self.ground.height(cx + i * size, cy + j * size) for j in range(-half - 2, half + 3)] for i in range(-half - 2, half + 3)]

        def ground(x, y):
            u, v = min(max((x - cx) / size + half + 2, 0), 2 * half + 3.99), min(max((y - cy) / size + half + 2, 0), 2 * half + 3.99)
            i, j = int(u), int(v)
            u, v = u - i, v - j
            return (grid[i][j] * (1 - v) + grid[i][j + 1] * v) * (1 - u) + (grid[i + 1][j] * (1 - v) + grid[i + 1][j + 1] * v) * u

        bit = lambda rise: min(max(int((math.degrees(rise) - low) / step), 0), 400)
        seen = set()
        for ex, ey, up in eyes:
            ez = self.ground.height(ex, ey) + up
            hills = []                 # for every column the ground's highest edge so far, every 5 m from 15 m on
            for c in range(columns // 4):
                a, top, edge = math.radians((c + 0.5) * 2), -9.0, []
                dx, dy = math.cos(a), math.sin(a)
                for q in range(3, 44):
                    edge.append(top)
                    top = max(top, math.atan2(ground(ex + dx * q * 5, ey + dy * q * 5) - 0.6 - ez, q * 5))
                hills.append(edge)
            shut = [[0] * layers for _ in range(columns)]
            near = sorted((math.hypot(self.parts[k]["at"][0] - ex, self.parts[k]["at"][1] - ey), k) for k in trees)
            for far, k in near:
                part = self.parts[k]
                (x, y, z), s, thing = part["at"], part["s"][0], self.library[part["mesh"]]
                way, tall, wide = math.degrees(math.atan2(y - ey, x - ex)) % 360, (thing["size"][2] + thing["low"][2]) * s, thing["size"][0] / 2 * s
                bare = tall * (0.10 if "Cedar" in part["mesh"] and part["mesh"].endswith("_C") else 0.48)
                foot, crown, top, tip = (bit(math.atan2(h - ez, far)) for h in (z, z + bare, z + tall * 0.86, z + tall))
                whole, body = (1 << tip + 1) - (1 << foot), max((1 << top) - (1 << crown), 0)
                middle, spread, cover = way * 2, math.degrees(math.atan2(wide, far)) * 2, math.degrees(math.atan2(wide * 0.55, far)) * 2
                for c in range(math.floor(middle - spread), math.floor(middle + spread) + 1):
                    cell = shut[c % columns]
                    if k not in seen:
                        line = hills[c % columns // 4]
                        behind = (1 << bit(line[min(max(int(far / 5) - 4, 0), len(line) - 1)])) - 1
                        if whole & ~(cell[-1] | behind):
                            seen.add(k)
                    if middle - cover <= c + 0.5 <= middle + cover:
                        for n in range(layers - 1, 0, -1):
                            cell[n] |= cell[n - 1] & body
                        cell[0] |= body
        return seen

    def markers(self):
        """kind, id, order, radius (m), x, y, z, yaw"""
        m, out = self.room["markers"], []
        z = self.floor
        add = lambda kind, name, order, radius, x, y, yaw=0.0: out.append((kind, name, order, radius, x, y, z(x, y), yaw))
        add("PlayerStart", "", 0, 0.5, *m["start"])
        for k, e in enumerate(m.get("enemies", [])):
            add("EnemySpawn", "", k, 0.5, *e)
        for k, d in enumerate(m.get("doors", [])):
            add("Door", "", k, 1.4, *d)
        for k, c in enumerate(m.get("clues", [])):
            add("Clue", c["id"], k, c.get("r", 1.3), *c["at"])
        for k, n in enumerate(m.get("npcs", [])):
            add("Npc", n["id"], k, n.get("r", 1.6), *n["at"])
        if "reward" in m:
            add("Reward", "", 0, 1.4, *m["reward"])
        for k, l in enumerate(m.get("look", [])):
            x, y, above = l["at"]
            out.append(("Look", l.get("id", ""), k, 0.5, x, y, z(x, y) + above, 0.0))
        add("Listen", "", 0, m["listen"][2] if len(m["listen"]) > 2 else 12.0, *m["listen"][:2])
        for k, (x, y, _, radius) in enumerate(self.posts):
            add("Post", "", k, radius, x, y)
        for x, y, radius, blows, yaw, tag in self.covers:
            add("Cover", tag, blows, radius, x, y, yaw)
        for p in m.get("points", []):
            x, y, above = (*p["at"], 0.0)[:3]                                          # a third number: so high above the floor, on a table for instance
            out.append(("Point", p["id"], p.get("order", 0), p.get("r", 1.6), x, y, z(x, y) + above, p.get("yaw", 0.0)))
        return out

    def walls(self):
        """Unseen walls: (x, y, z, yaw, length, thickness, height) of each box."""
        out = []
        for pts, closed in [(self.room["walk"], True)] + [(b, False) for b in self.room.get("block", [])]:
            for p, q in list(zip(pts, pts[1:])) + ([(pts[-1], pts[0])] if closed else []):
                l = math.hypot(q[0] - p[0], q[1] - p[1])
                x, y = (p[0] + q[0]) / 2, (p[1] + q[1]) / 2
                out.append((x, y, self.floor(x, y) + 1.5, math.degrees(math.atan2(q[1] - p[1], q[0] - p[0])), l + 0.3, 0.3, 9.0))
        return out

    def shots(self):
        """Camera positions in metres. "enter", "game", "fight" and "close" stand where the camera of the game would."""
        out, s = [], self.room["shots"]
        enemies = self.room["markers"].get("enemies", [])
        for name in ("enter", "game", "fight", "close"):
            if name != "enter" and name not in s:
                continue
            place = s.get(name) or self.room["markers"]["start"]
            x, y, yaw = place[:3]
            pitch = place[3] if len(place) > 3 else LOOK_DOWN
            z = self.floor(x, y) + 0.9
            c, k = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))
            back = turned(-ARM * c - ABOVE * k, SHOULDER, yaw)
            eye = (x + back[0], y + back[1], z - ARM * k + ABOVE * c)
            eye = (eye[0], eye[1], max(eye[2], self.floor(eye[0], eye[1]) + 0.25))
            bodies = [(x, y, z - 0.9, yaw)]
            if name in ("fight", "close") or name == "game" and not self.room["markers"].get("npcs"):
                near = sorted(enemies, key=lambda e: math.hypot(e[0] - x, e[1] - y))[:4]
                bodies += [(e[0], e[1], self.floor(e[0], e[1]), math.degrees(math.atan2(y - e[1], x - e[0]))) for e in near]
            out.append(dict(name=name, eye=eye, aim=(pitch, yaw, LENS), bodies=bodies, measure=name == "game"))
            if name == "game":                 # the same picture in every light of the dawn
                out += [dict(out[-1], name=step, measure=False, run=["hata.RoomDawn %s 0" % step[-1]]) for step in dawn_steps(self.room["light"])]
        w = s["wide"]
        d = [b - a for a, b in zip(w["eye"], w["look"])]
        out.append(dict(name="wide", eye=tuple(w["eye"]), aim=(math.degrees(math.atan2(d[2], math.hypot(d[0], d[1]))), math.degrees(math.atan2(d[1], d[0])), w.get("fov", 75.0)), bodies=[], measure=False))
        return out


def grouped(parts):
    """What the engine holds in one component each: parts of one mesh that look the same and behave the same."""
    groups = {}
    for p in parts:
        groups.setdefault((p["group"], p["mesh"], p["solid"], p["shadow"], p["cull"], p["slender"], p["fades"], p["cover"], p["rail"], json.dumps(p["mats"], sort_keys=True)), []).append(p)
    return groups


def room_files():
    return sorted(ROOMS.glob("room_*.json")) + sorted(ROOMS.glob("hub*.json"))


def materials_in_use():
    """The names of all materials that a kit, a room file or a mesh from outside the kits that some room places asks for. The weapons, pots and tools of the fighters
    are in the library too, and a room gets no materials for them until it places one. The one "from" which another is made is not asked for by that alone."""
    shared = read_shared()
    shared["materials"] = {name: {key: value for key, value in entry.items() if key != "from"} for name, entry in shared["materials"].items()}
    library, texts = Library(), [json.dumps(shared)] + [path.read_text(encoding="utf-8") for path in room_files()]
    words, used = {word for text in texts for word in re.findall(r'"([A-Za-z]\w*)"', text)}, set()
    for word in words:
        try:
            used.add(library.full(word))
        except KeyError:
            pass
    used |= {library.full(part[0]) for name, layout in library.layouts.items() if name in words for part in layout}
    return {m for name, mesh in library.meshes.items() if mesh["kit"] or name in used for m in mesh["materials"]} | {m for text in texts for m in re.findall(r"\bMI_\w+", text)}


def chosen_files(names):
    """The files of the rooms whose name holds one of the words; all of them without words. A word that fits nothing is an error."""
    files = room_files()
    unknown = [n for n in names if not any(n in f.stem for f in files)]
    if unknown:
        raise SystemExit("no room is called %s" % ", ".join(unknown))
    return [f for f in files if not names or any(n in f.stem for n in names)]


def placed(entry, at, yaw, z):
    """One entry of a set in the frame of the room."""
    def move(p):
        x, y = turned(p[0], p[1], yaw)
        return [at[0] + x, at[1] + y] + list(p[2:])

    out = dict(entry)
    for key in ("path", "area", "pts"):
        if key in out:
            out[key] = [move(p) for p in out[key]]
    for key in ("at", "on"):
        if key in out:
            out[key] = move(out[key])
    if "drift" in out:
        out["drift"] = [round(v, 2) for v in turned(*out["drift"][:2], yaw)]
    if "to" in out:
        out["to"] = [v + z for v in out["to"]] if isinstance(out["to"], list) else out["to"] + z
    if "face" in out or "m" in out and "pts" not in out and "every" not in out:
        key = "face" if "face" in out else "yaw"
        out[key] = out.get(key, 0.0) + yaw
    return out


def with_cells(piece):
    """Turns the "cells" of a room or a set into things."""
    for item in piece.pop("cells", []):
        if set(item) - {"cell", "at", "yaw", "face", "roof", "solid", "mats", "hang", "note"}:
            raise ValueError("cells: unknown field in %s" % item)
        yaw, common = yaw_of(item), dict({"solid": False} if not item.get("solid", True) else {}, on=item["at"][:2])
        parts = [["TownHouse_" + item["cell"], 0.0, 0.0, 0.0]] + ([["TownRoof_" + item["cell"], 0.0, 0.0, 0.0]] if item.get("roof", True) else []) + item.get("hang", [])
        for mesh, along, out, up, *more in parts:
            x, y = turned(along, out, yaw)
            mats = dict(item.get("mats", {}), **(more[1] if len(more) > 1 else {}))
            piece.setdefault("things", []).append(dict(common, m=mesh, at=[item["at"][0] + x, item["at"][1] + y, up], yaw=yaw + (more[0] if more else 0.0), **({"mats": mats} if mats else {})))
    return piece


def with_sets(room, sets):
    """Adds what a set holds to the lists of the room."""
    for item in room.get("sets", []):
        put = lambda entry: placed(entry, item["at"], item.get("yaw", 0.0), item.get("z", 0.0))
        kit, change = with_cells(sets.get(item.get("set"), {})), item.get("mats", {})
        library = Library() if change else None
        for kind in ("height", "paint", "clear", "fires", "smoke", "mist", "embers", "lamps", "things", "rows", "plants"):
            made = [put(entry) for entry in kit.get(kind, [])]
            for entry in made:
                if kind in ("things", "rows", "plants"):
                    entry["solid"] = False
                if kind in ("things", "rows") and (change or "mats" in kit):
                    # What none of its meshes has is left out, or a wall of the set and the same wall in the room would be drawn in two groups.
                    has = {m for name in (entry["m"] if isinstance(entry["m"], list) else [entry["m"]]) for m in library[name]["materials"]} if change else set()
                    entry["mats"] = dict(kit.get("mats", {}), **{old: new for old, new in change.items() if old in has}, **entry.get("mats", {}))
                if kind == "paint" and entry["layer"] != "wet":
                    names, own = entry["layer"] if isinstance(entry["layer"], list) else [entry["layer"]], room["ground"]["layers"]
                    entry["layer"] = next((own.index(name) for name in names if name in own), 0)
            if made:
                room[kind] = room.get(kind, []) + made
        if "fine" in kit:
            (x0, y0), (x1, y1) = kit["fine"]["area"]
            far = [max(abs(v) for v in put({"at": [x0 + (x1 - x0) * i / 8, y0 + (y1 - y0) * j / 8]})["at"]) for i in range(9) for j in range(9)]
            room["fine"] = room.get("fine", []) + [[min(far), max(far), kit["fine"]["cell"]]]
    return room


def load(path):
    """Reads a room, adds what its sets hold, and fills in the plant presets of shared.json: {"use": "tufts", ...} takes the preset and changes what else is listed."""
    room = json.loads(Path(path).read_text(encoding="utf-8"))
    shared = json.loads((ROOMS / "shared.json").read_text(encoding="utf-8"))
    with_sets(with_cells(room), shared["sets"])
    room["plants"] = [dict(shared["plants"][p["use"]], **{k: v for k, v in p.items() if k != "use"}) if "use" in p else p for p in room.get("plants", [])]
    return room


def bake(path, folder):
    """Works out everything for one room and writes it to a folder. Returns the room id."""
    room = load(path)
    folder = Path(folder) / room["id"]
    folder.mkdir(parents=True, exist_ok=True)
    plan = Plan(room)
    plan.plants()
    meshes = ground_meshes(plan.ground)
    if "roof" in room:
        meshes = meshes[:4] + [roof_mesh(plan.ground, room)]
    rocks = [(p["at"][0], p["at"][1], 0.45 * min(e["size"][:2]) * p["s"][0]) for p in plan.parts for e in [plan.library[p["mesh"]]] if "Rock" in p["mesh"] or "StoneBlock" in p["mesh"]]
    meshes += [water_mesh(w, "water%d" % k, plan.ground, rocks) for k, w in enumerate(room.get("water", []))]
    for mesh in meshes:
        write_glb(folder / ("SM_%s_%s.glb" % (room["id"].replace("room_", ""), mesh["name"])), mesh)
    for old in folder.glob("*.glb"):
        if old.stem.rsplit("_", 1)[1] not in {m["name"] for m in meshes}:
            old.unlink()
    top = lambda item: [item["at"][0], item["at"][1], plan.base(item["at"][0], item["at"][1]) + (item["at"][2] if len(item["at"]) > 2 else 0.0)]
    effects = {kind: [dict(item, at=top(item)) for item in room.get(kind, [])] for kind in ("fires", "lamps", "panes", "smoke", "embers", "mist")}
    march = [dict(item, way=way, starts=starts) for item in room.get("march", []) for way, starts in [plan.march(item)]]
    plan.seen_through()
    (folder / "plan.json").write_text(json.dumps(dict(id=room["id"], map=room["map"], light=room["light"], ground=room["ground"], roof=room.get("roof"), meshes=[m["name"] for m in meshes],
                                                      water=room.get("water", []), parts=plan.parts, markers=plan.markers(), walls=plan.walls(), effects=effects, march=march, people=plan.people)))
    return room["id"], len(plan.parts)


def bake_all(folder, names):
    """Bakes the rooms in parallel processes, because one takes several seconds."""
    import concurrent.futures
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    for mesh in effect_meshes():
        write_glb(folder / ("SM_RoomFx_%s.glb" % mesh["name"]), mesh)
    files = chosen_files(names)
    with concurrent.futures.ProcessPoolExecutor(max_workers=6) as pool:
        for name, count in pool.map(bake, files, [folder] * len(files)):
            print("%s: %d parts" % (name, count), flush=True)


if __name__ == "__main__":
    import sys
    bake_all(sys.argv[1], sys.argv[2:])
