"""One clip for every move id in Content/Data. The key times are shares of wind-up, active ticks and recovery, so that the blade
is on the target while the core can hit, whatever the numbers are.

Reading a blow from its outline: every wind-up holds one clear pose that no other move of the same fighter has.

The moves of chapter 1 are here. Those of a later stance go into a file anim_moves_<stance>.py of their own, which is found by its name:
it takes move() and the rest from this one with `from anim_moves import ...`.
"""
import importlib
import json
import math
from pathlib import Path

from mathutils import Vector

from anim_gait import Gait, foot_cycle
from anim_keys import Clip, sphere as S
from anim_pose import angles_of, moved, over, shifted, tied
from anim_style_bow import BOW_READY
from anim_style_charger import CHARGER_READY
from anim_style_gonzo import GONZO_READY
from anim_style_katana import KATANA_BRACE, KATANA_READY
from anim_style_peasant import PEASANT_READY
from anim_style_spear import SPEAR_BRACE, SPEAR_READY
from anim_style_wall import WALL_GUARD
from anim_styles import STYLES, brace_hit

DATA = Path(__file__).resolve().parents[2] / "Content" / "Data"
AHEAD = Path(__file__).resolve().parents[2] / "Tests" / "Data"


def load_moves():
    """id -> move, from every fighter file under Content/Data, and from Tests/Data/chapter<n> those files that Content/Data does not
    have yet: a whole file gives way to the real one, as it does in the game."""
    moves = {}

    def visit(node):
        if isinstance(node, dict):
            if str(node.get("id", "")).startswith("move_") and "startup" in node:
                moves[node["id"]] = node
            for value in node.values():
                visit(value)
        elif isinstance(node, list):
            for value in node:
                visit(value)
    for folder in sorted(AHEAD.glob("chapter*")):
        for path in sorted(folder.rglob("*.json")):
            if not (DATA / path.relative_to(folder)).exists():
                visit(json.loads(path.read_text(encoding="utf-8")))
    for path in sorted(DATA.rglob("*.json")):
        visit(json.loads(path.read_text(encoding="utf-8")))
    return moves


def clip_name(move_id):
    return move_id.removeprefix("move_")


MOVES, WRITTEN = load_moves(), {}


def move(name, style, of=None, **more):
    """The clip `name` of a stance. `of` is the move it shows when the design gives the clip a name of its own (DESIGN.md 7.3), and `more`
    goes to Clip."""
    def add(author):
        WRITTEN["move_" + name] = (style, author, "move_" + (of or name), more)
        return author
    return add


def start(name, style, lead=1.0, of=None, **more):
    m = MOVES[of or "move_" + name]
    return Clip(name, style, startup=m["startup"], active=m["active"], recovery=m["recovery"], lunge=m.get("lunge", 0.0), lead=lead, move=of, **more), m.get("lunge", 0.0)


FREE = []


def free(author):
    """A clip that shows no move but a state of a brain, or somebody who does not fight: the author makes the whole Clip."""
    FREE.append(author)
    return author


def upper(pose):
    return {k: v for k, v in pose.items() if k not in ("fl", "fr")}


# --- Peasant: the sickle reaps, the bamboo pole stabs ----------------------------------------------------------------------

@move("player_sickle_1", "peasant")
def sickle_1(c, L):
    r = PEASANT_READY
    c.key(w=0, pose=r)
    c.key(w=0.62, pel=(-0.03, -0.03, -0.12), pelr=(-40, 4, 0), ch=(-62, 6, 4), hd=(4, 4, 0), rh=S(-0.10, -0.50, 0.06), wd=(-128, 38), edge=(0.6, 0.7, 0), lh=S(0.30, 0.26, -0.30), ld=(-24, 14), er=22)
    c.key(a=0.0, pel=(0.10, 0.0, -0.13), pelr=(-8, 9, 0), ch=(-14, 16, 2), hd=(0, 5, 0), rh=S(0.40, -0.34, -0.02), wd=(-46, 10), edge=(0.4, 0.9, -0.1), er=18)
    c.key(a=0.6, pel=(0.16 + 0.3 * L, 0.0, -0.13), pelr=(14, 10, 0), ch=(20, 18, -2), rh=S(0.54, 0.06, -0.12), wd=(26, 0), edge=(-0.2, 1, -0.1), lh=S(0.02, 0.40, -0.34), ld=(8, 10))
    c.key(a=1.0, pel=(0.14 + 0.8 * L, 0.0, -0.13), pelr=(24, 10, 0), ch=(38, 18, -4), rh=S(0.40, 0.36, -0.18), wd=(82, -4), edge=(-0.9, 0.4, -0.1))
    c.key(r=0.22, pel=(0.08 + L, 0.01, -0.13), pelr=(30, 9, 0), ch=(50, 16, -5), hd=(2, 4, 0), rh=S(0.20, 0.46, -0.16), wd=(128, 4), edge=(-0.8, -0.5, 0), lh=S(-0.06, 0.36, -0.40), ld=(18, 6), er=0)
    c.key(r=0.55, pel=(0.03 + L, 0.0, -0.115), pelr=(8, 8, 0), ch=(20, 17, -2), rh=S(0.30, 0.10, -0.26), wd=(84, 30), edge=(0.2, 0.6, -0.5))
    c.key(r=1.0, pose=moved(dict(r, edge=(0.62, 0.3, -0.7)), f=L))
    c.key(w=0, edge=(0.62, 0.3, -0.7))
    c.step("l", dict(w=0.35), dict(a=0.5), (0.24 + L, 0.13, 8), lift=0.05)
    c.step("r", dict(r=0.25), dict(r=0.85), (-0.19 + L, -0.135, -40), lift=0.04)
    c.key(r=1.0, fl=moved(r, f=L)["fl"])


@move("player_sickle_2", "peasant")
def sickle_2(c, L):
    r = PEASANT_READY
    c.key(w=0, pel=(0.04, 0.01, -0.13), pelr=(26, 9, 0), ch=(46, 16, -5), hd=(2, 4, 0), rh=S(0.24, 0.44, -0.16), wd=(120, 6), edge=(-0.6, -0.7, 0), lh=S(-0.04, 0.36, -0.40), ld=(16, 6), fl=r["fl"], fr=r["fr"], lg=0, at=0.4, el=0, er=10, lo=0, ro=0)
    c.key(w=0.55, pel=(-0.01, 0.03, -0.14), pelr=(34, 6, 0), ch=(60, 12, -6), hd=(4, 4, 0), rh=S(0.14, 0.47, 0.06), wd=(142, 30), edge=(0.4, -0.9, 0), er=34)
    c.key(a=0.0, pel=(0.10, 0.0, -0.12), pelr=(8, 9, 0), ch=(22, 15, -2), rh=S(0.44, 0.26, -0.03), wd=(66, 10), edge=(0.6, -0.8, 0), er=30)
    c.key(a=0.6, pel=(0.17 + 0.3 * L, 0.0, -0.12), pelr=(-14, 10, 0), ch=(-16, 16, 2), rh=S(0.55, -0.12, -0.05), wd=(-14, 2), edge=(0, -1, 0), lh=S(0.12, 0.38, -0.36), ld=(-2, 10))
    c.key(a=1.0, pel=(0.15 + 0.8 * L, 0.0, -0.12), pelr=(-24, 9, 0), ch=(-36, 14, 4), rh=S(0.38, -0.44, -0.05), wd=(-72, 2), edge=(-0.8, -0.6, 0))
    c.key(r=0.22, pel=(0.08 + L, -0.01, -0.125), pelr=(-32, 8, 0), ch=(-52, 12, 5), hd=(2, 4, 0), rh=S(0.10, -0.52, -0.02), wd=(-118, 12), edge=(-0.6, -0.4, 0.5), lh=S(0.26, 0.30, -0.36), ld=(-16, 10))
    c.key(r=0.55, pel=(0.03 + L, 0, -0.11), pelr=(-22, 8, 0), ch=(-26, 16, 2), rh=S(0.24, -0.38, -0.20), wd=(-40, 40), edge=(0.6, -0.3, -0.4), er=12)
    c.key(r=1.0, pose=moved(dict(r, edge=(0.62, 0.3, -0.7)), f=L))
    c.step("l", dict(w=0.40), dict(a=0.6), (0.21 + L, 0.13, 4), lift=0.05)
    c.step("r", dict(r=0.20), dict(r=0.80), (-0.19 + L, -0.135, -40), lift=0.04)
    c.key(r=1.0, fl=moved(r, f=L)["fl"])


@move("player_sickle_3", "peasant")
def sickle_3(c, L):
    r = PEASANT_READY
    c.key(w=0, pel=(0.02, -0.01, -0.12), pelr=(-28, 8, 0), ch=(-46, 12, 5), hd=(2, 4, 0), rh=S(0.12, -0.50, -0.04), wd=(-112, 14), edge=(-0.4, -0.5, 0.6), lh=S(0.24, 0.30, -0.36), ld=(-16, 10), fl=r["fl"], fr=r["fr"], lg=0, at=0.4, el=0, er=10, lo=0, ro=0)
    c.key(w=0.52, pel=(0.04, 0.0, -0.05), pelr=(-34, -4, 0), ch=(-48, -14, 5), hd=(2, 8, 0), rh=S(-0.04, -0.26, 0.46), wd=(-152, 44), edge=(0.5, 0.1, 0.8), lh=S(0.40, 0.22, -0.10), ld=(-14, 24), er=20)
    c.key(w=0.78, pel=(0.12, 0.0, -0.04), pelr=(-24, 2, 0), ch=(-36, -8, 4), rh=S(0.04, -0.22, 0.50), wd=(-168, 58), edge=(0.8, 0.1, 0.5))
    c.key(a=0.0, pel=(0.26, 0.0, -0.10), pelr=(2, 14, 0), ch=(-4, 20, 0), hd=(0, 6, 0), rh=S(0.40, -0.12, 0.30), wd=(-10, 62), edge=(0.9, 0.1, -0.3), er=10)
    c.key(a=0.55, pel=(0.33 + 0.3 * L, 0.0, -0.21), pelr=(16, 20, 0), ch=(18, 34, -4), hd=(0, 12, 0), rh=S(0.54, 0.02, -0.10), wd=(14, 0), edge=(0.1, 0.2, -1), lh=S(-0.02, 0.42, -0.26), ld=(24, 16))
    c.key(a=1.0, pel=(0.26 + 0.75 * L, 0.0, -0.25), pelr=(24, 24, 0), ch=(32, 42, -6), rh=S(0.42, 0.20, -0.36), wd=(44, -46), edge=(-0.5, 0.2, -0.7))
    c.key(r=0.20, pel=(0.12 + L, 0.0, -0.26), pelr=(28, 24, 0), ch=(42, 44, -7), hd=(0, 14, 0), rh=S(0.24, 0.32, -0.42), wd=(86, -52), edge=(-0.8, 0.1, -0.4), lh=S(-0.16, 0.36, -0.30), ld=(30, 18), er=0)
    c.key(r=0.45, pel=(0.06 + L, 0.0, -0.20), pelr=(16, 16, 0), ch=(24, 30, -4), rh=S(0.28, 0.14, -0.38), wd=(70, -10), edge=(-0.1, 0.5, -0.8))
    c.key(r=1.0, pose=moved(dict(r, edge=(0.62, 0.3, -0.7)), f=L))
    c.step("r", dict(w=0.35), dict(a=0.45), (0.42 + L * 0.9, -0.12, -8), lift=0.13, out=40)
    c.step("l", dict(r=0.18), dict(r=0.55), (0.19 + L, 0.125, 6), lift=0.05)
    c.step("r", dict(r=0.55), dict(r=0.95), (-0.19 + L, -0.135, -40), lift=0.05)


@move("player_bamboo_thrust", "peasant")
def bamboo_thrust(c, L):
    r = PEASANT_READY
    c.key(w=0, pose=r)
    c.key(w=0.60, pel=(-0.12, 0.02, -0.15), pelr=(18, 6, 0), ch=(44, 6, -4), hd=(0, 6, 0), lh=S(-0.12, 0.36, -0.12), ld=(-7, -2), rh=S(0.38, -0.16, -0.16), wd=(40, 46), el=30)
    c.key(w=0.74, pel=(-0.12, 0.02, -0.155), ch=(46, 6, -4), lh=S(-0.14, 0.36, -0.11), ld=(-7, -2))
    c.key(a=0.0, pel=(0.18, 0.0, -0.17), pelr=(-22, 12, 0), ch=(-26, 18, 0), lh=S(0.46, 0.16, -0.08), ld=(-4, -2), rh=S(0.02, -0.42, -0.26), wd=(-40, 20), el=8)
    c.key(a=0.5, pel=(0.42, 0.0, -0.185), pelr=(-36, 14, 0), ch=(-52, 24, 2), hd=(0, 8, 0), lh=S(0.585, 0.02, -0.07), ld=(-1, -2), rh=S(-0.20, -0.42, -0.24), wd=(-96, 10))
    c.key(a=1.0, pel=(0.24 + 0.55 * L, 0.0, -0.19), ch=(-54, 22, 2), lh=S(0.585, 0.02, -0.07), ld=(-1, -2))
    c.key(r=0.14, pel=(0.12 + L, 0.0, -0.185), pelr=(-36, 14, 0), ch=(-52, 21, 2), lh=S(0.57, 0.04, -0.08), ld=(-1, 0))
    c.key(r=0.42, pel=(0.05 + L, 0.0, -0.15), pelr=(-18, 9, 0), ch=(-10, 14, 0), lh=S(0.14, 0.32, -0.30), ld=(-6, 5), rh=S(0.16, -0.34, -0.26), wd=(-10, 30))
    c.key(r=1.0, pose=moved(r, f=L))
    c.step("l", dict(w=0.52), dict(a=0.35), (0.52 + 0.45 * L, 0.10, 2), lift=0.07)
    c.trail("r", (-0.19 + 0.75 * L, -0.135, -40), w=0.95)
    c.step("r", dict(r=0.20), dict(r=0.62), (-0.19 + L, -0.135, -40), lift=0.04)
    c.step("l", dict(r=0.45), dict(r=0.95), (0.19 + L, 0.125, 6), lift=0.03)


@move("player_sickle_heavy", "peasant")
def sickle_heavy(c, L):
    """Reaping: coiled right round and low, then the whole body unwinds."""
    r = PEASANT_READY
    c.key(w=0, pose=dict(r, edge=(0.62, 0.3, -0.7)))
    c.key(w=0.30, pel=(-0.06, -0.03, -0.17), pelr=(-46, 10, 2), ch=(-74, 18, 4), hd=(6, 6, 0), rh=S(-0.12, -0.46, -0.10), wd=(-140, 4), edge=(0.2, -0.6, -0.6), lh=S(0.44, 0.12, -0.20), ld=(-34, 12), er=10)
    c.key(w=0.62, pel=(-0.11, -0.05, -0.27), pelr=(-66, 14, 4), ch=(-112, 26, 4), hd=(14, 8, 0), rh=S(-0.40, -0.32, -0.12), wd=(-186, 6), edge=(-0.2, -0.9, -0.3), lh=S(0.44, -0.04, -0.22), ld=(-52, 6), er=14)
    c.key(w=0.80, pel=(-0.10, -0.05, -0.28), pelr=(-66, 14, 4), ch=(-116, 26, 4), hd=(14, 8, 0), rh=S(-0.42, -0.30, -0.10), wd=(-190, 8), edge=(-0.2, -0.9, -0.3), lh=S(0.44, -0.05, -0.22), ld=(-54, 6))
    c.key(a=0.0, pel=(0.14, 0.0, -0.24), pelr=(-14, 16, 0), ch=(-40, 26, 2), hd=(4, 8, 0), rh=S(0.24, -0.50, -0.12), wd=(-76, 0), edge=(0.7, 0.7, 0), lh=S(0.26, 0.36, -0.22), ld=(-8, 10), er=16)
    c.key(a=0.5, pel=(0.24 + 0.35 * L, 0.0, -0.22), pelr=(24, 16, 0), ch=(14, 26, -2), rh=S(0.56, -0.02, -0.14), wd=(8, -2), edge=(0, 1, 0), lh=S(-0.10, 0.42, -0.20), ld=(34, 12))
    c.key(a=1.0, pel=(0.20 + 0.8 * L, 0.0, -0.21), pelr=(48, 14, 0), ch=(62, 22, -6), rh=S(0.28, 0.47, -0.12), wd=(92, 4), edge=(-1, 0.1, 0), lh=S(-0.30, 0.30, -0.24), ld=(70, 12))
    c.key(r=0.20, pel=(0.10 + L, 0.02, -0.21), pelr=(62, 12, 0), ch=(92, 18, -8), hd=(10, 6, 0), rh=S(-0.02, 0.50, -0.02), wd=(150, 16), edge=(-0.4, -0.9, 0), lh=S(-0.36, 0.20, -0.30), ld=(92, 10), er=0)
    c.key(r=0.36, pel=(0.08 + L, 0.02, -0.21), pelr=(60, 12, 0), ch=(90, 20, -8), hd=(10, 6, 0), rh=S(0.0, 0.49, -0.04), wd=(152, 14), edge=(-0.4, -0.9, 0))
    c.key(r=0.66, pel=(0.03 + L, 0.0, -0.15), pelr=(20, 9, 0), ch=(34, 18, -2), hd=(2, 5, 0), rh=S(0.28, 0.18, -0.28), wd=(96, 28), edge=(0.0, 0.7, -0.5), lh=S(-0.04, 0.38, -0.36), ld=(30, 10))
    c.key(r=1.0, pose=moved(dict(r, edge=(0.62, 0.3, -0.7)), f=L))
    c.step("r", dict(w=0.10), dict(w=0.42), (-0.30, -0.16, -78), lift=0.04)
    c.step("l", dict(w=0.72), dict(a=0.30), (0.34 + 0.5 * L, 0.16, 26), lift=0.05)
    c.step("r", dict(w=0.90), dict(r=0.02), (-0.02 + L, -0.26, -22), lift=0.05, out=36)
    c.step("l", dict(r=0.40), dict(r=0.66), (0.19 + L, 0.125, 6), lift=0.04)
    c.step("r", dict(r=0.62), dict(r=0.94), (-0.19 + L, -0.135, -40), lift=0.04)


# --- Spears: the rear hand drives, the front hand only guides ---------------------------------------------------------------

def thrust(c, L, r, draw, extend, dip=0.0, height=0.0, hold=0.74, step=0.30, late=0.42, twist=34, recoil=0.16, lead_foot="l"):
    """Weight back and the shaft drawn, a short stillness, then hips, chest and rear hand in that order."""
    ch, pr, p = r["ch"], r["pelr"], r["pel"]
    v = direction_of(r)
    back = Vector((v.x - draw, v.y - 0.04, v.z + 0.05 + height * 0.5))
    fore = Vector((extend, -0.05, -0.10 + height))
    aim = lambda vec, up=0.0: (max(2.0, 7.0 * (0.5 - vec.x)), up)
    c.key(w=0, pose=r)
    drawn = dict(pel=(p[0] - 0.10, 0.0, p[2] - 0.035 - dip), pelr=(pr[0] - 12, pr[1] - 2, 0), ch=(ch[0] - 16, ch[1] - 5, 0), rh=S(*back), wd=(r["wd"][0] + 1.5, r["wd"][1] * 0.4 - height * 10), at=r["at"] + 0.14, er=26)
    c.key(w=0.56, **drawn)
    drawn.update(pel=(p[0] - 0.115, 0.0, p[2] - 0.045 - dip), rh=S(back.x - 0.015, back.y, back.z))
    c.key(w=hold, **drawn)
    c.key(a=0.0, pel=(p[0] + 0.16, 0.0, p[2] - 0.05 - dip), pelr=(pr[0] + 14, pr[1] + 5, 0), ch=(ch[0] + twist * 0.55, ch[1] + 5, 0), rh=S(fore.x * 0.62, -0.16, -0.18 + height), wd=(4.0, height * 12), at=0.34, er=14)
    c.key(a=0.5, pel=(p[0] + 0.28 + 0.3 * L, 0.0, p[2] - 0.055 - dip), pelr=(pr[0] + 26, pr[1] + 7, 0), ch=(ch[0] + twist, ch[1] + 9, 0), rh=S(*fore), wd=(1.5, height * 14), at=0.13, er=6)
    c.key(a=1.0, pel=(p[0] + 0.24 + 0.75 * L, 0.0, p[2] - 0.055 - dip), pelr=(pr[0] + 26, pr[1] + 7, 0), ch=(ch[0] + twist, ch[1] + 9, 0), rh=S(*fore), wd=(1.5, height * 14), at=0.13)
    c.key(r=recoil, pel=(p[0] + 0.12 + L, 0.0, p[2] - 0.05 - dip), pelr=(pr[0] + 24, pr[1] + 6, 0), ch=(ch[0] + twist * 0.95, ch[1] + 8, 0), rh=S(fore.x - 0.03, fore.y, fore.z - 0.01), wd=(1.5, height * 14 + 1.5), at=0.15)
    c.key(r=min(recoil + 0.34, 0.72), pel=(p[0] + 0.02 + L, 0.0, p[2] - 0.03), pelr=(pr[0] + 4, pr[1], 0), ch=(ch[0] - 4, ch[1], 0), rh=S(v.x - 0.03, v.y - 0.02, v.z + 0.03), wd=(r["wd"][0], r["wd"][1] + 1), at=r["at"] + 0.04, er=10)
    c.key(r=1.0, pose=moved(r, f=L))
    c.step("l", dict(w=hold - 0.05), dict(a=0.35), (r["fl"][0] + step + late * L, r["fl"][1], r["fl"][2]), lift=0.055)
    if L > 0.45:
        c.trail("r", (r["fr"][0] + 0.78 * L, r["fr"][1], r["fr"][2]), w=0.93 - 0.12 * L)
    c.step("r", dict(r=recoil + 0.02), dict(r=min(recoil + 0.40, 0.75)), (r["fr"][0] + L, r["fr"][1], r["fr"][2]), lift=0.035)
    c.step("l", dict(r=min(recoil + 0.36, 0.7)), dict(r=0.96), (r["fl"][0] + L, r["fl"][1], r["fl"][2]), lift=0.03)


def direction_of(pose):
    from anim_rig import direction
    return direction(pose["rh"][0], pose["rh"][1]) * pose["rh"][2]


@move("player_spear_1", "spear")
def spear_1(c, L):
    thrust(c, L, SPEAR_READY, 0.16, 0.42, step=0.20)


@move("player_spear_2", "spear")
def spear_2(c, L):
    thrust(c, L, SPEAR_READY, 0.12, 0.43, height=0.17, step=0.14, twist=42)


@move("player_spear_3", "spear")
def spear_3(c, L):
    """The shaft swung flat from right to left with a full turn of the hips."""
    r = SPEAR_READY
    c.key(w=0, pose=r)
    c.key(w=0.58, pel=(-0.07, -0.03, -0.17), pelr=(-56, 6, 0), ch=(-92, 12, 4), hd=(8, 5, 0), rh=S(-0.12, -0.20, -0.22), wd=(-104, 14), at=0.52, er=30)
    c.key(w=0.72, pel=(-0.07, -0.03, -0.175), pelr=(-56, 6, 0), ch=(-94, 12, 4), hd=(8, 5, 0), rh=S(-0.12, -0.20, -0.22), wd=(-108, 14))
    c.key(a=0.0, pel=(0.08, 0.0, -0.17), pelr=(-24, 10, 0), ch=(-50, 14, 2), hd=(2, 5, 0), rh=S(0.10, -0.26, -0.20), wd=(-46, 2), at=0.50, er=16)
    c.key(a=0.5, pel=(0.14 + 0.4 * L, 0.0, -0.165), pelr=(6, 11, 0), ch=(-10, 15, 0), rh=S(0.26, -0.14, -0.22), wd=(6, -2), at=0.46)
    c.key(a=1.0, pel=(0.12 + 0.8 * L, 0.0, -0.16), pelr=(26, 10, 0), ch=(26, 13, -3), rh=S(0.26, 0.04, -0.22), wd=(62, 0), at=0.42)
    c.key(r=0.18, pel=(0.06 + L, 0.02, -0.155), pelr=(34, 8, 0), ch=(46, 10, -5), hd=(4, 4, 0), rh=S(0.22, 0.12, -0.20), wd=(96, 7), at=0.40)
    c.key(r=0.55, pel=(0.0 + L, 0.0, -0.13), pelr=(-6, 7, 0), ch=(-6, 11, 0), rh=S(0.06, -0.12, -0.28), wd=(52, 14), at=0.50)
    c.key(r=1.0, pose=moved(r, f=L))
    c.step("l", dict(w=0.60), dict(a=0.2), (0.30 + 0.5 * L, 0.17, 20), lift=0.05)
    c.step("r", dict(a=0.6), dict(r=0.22), (-0.14 + L, -0.20, -30), lift=0.05)
    c.step("l", dict(r=0.36), dict(r=0.62), (0.25 + L, 0.10, 4), lift=0.04)
    c.step("r", dict(r=0.62), dict(r=0.95), (-0.24 + L, -0.11, -56), lift=0.04)


@move("player_spear_thrust", "spear")
def spear_thrust(c, L):
    thrust(c, L, SPEAR_READY, 0.22, 0.44, dip=0.06, step=0.30, late=0.55, twist=46, recoil=0.22)


@move("player_spear_heavy", "spear")
def spear_heavy(c, L):
    slam(c, L, SPEAR_READY, 0.58)


def slam(c, L, r, at, deep=0.0, low=-16.0):
    """The spear goes up until it stands over his head, hangs there, and comes down like an axe: the front hand is the pivot and
    the rear hand pulls the butt back."""
    p, ch, pr = r["pel"], r["ch"], r["pelr"]
    c.key(w=0, pose=r)
    c.key(w=0.24, pel=(p[0] - 0.06, 0, p[2] - 0.06), pelr=(pr[0], 8, 0), ch=(ch[0], 14, 0), rh=S(0.06, -0.22, -0.26), wd=(7, 40), at=at, er=16)
    c.key(w=0.58, pel=(p[0] - 0.04, 0, p[2] + 0.055), pelr=(pr[0] + 8, -8, 0), ch=(ch[0] + 14, -18, 2), hd=(0, 8, 0), rh=S(0.17, -0.12, 0.10), wd=(4, 107), at=0.40, er=34, el=20)
    c.key(w=0.82, pel=(p[0] - 0.02, 0, p[2] + 0.075), pelr=(pr[0] + 10, -10, 0), ch=(ch[0] + 16, -23, 2), hd=(0, 9, 0), rh=S(0.15, -0.12, 0.13), wd=(4, 116), at=0.40)
    c.key(a=0.0, pel=(p[0] + 0.16, 0, p[2] - 0.03 - deep * 0.4), pelr=(pr[0] + 20, 12, 0), ch=(ch[0] + 24, 10, 0), hd=(0, 8, 0), rh=S(0.24, -0.13, 0.02), wd=(3, 66), at=0.42, er=16, el=8)
    c.key(a=0.5, pel=(p[0] + 0.25 + 0.4 * L, 0, p[2] - 0.13 - deep * 0.8), pelr=(pr[0] + 26, 22, 0), ch=(ch[0] + 30, 30, 0), hd=(0, 14, 0), rh=S(0.16, -0.14, -0.28), wd=(2, 6), at=0.42, er=4, el=0)
    c.key(a=1.0, pel=(p[0] + 0.21 + 0.8 * L, 0, p[2] - 0.19 - deep), pelr=(pr[0] + 26, 25, 0), ch=(ch[0] + 30, 37, 0), hd=(0, 16, 0), rh=S(0.12, -0.15, -0.34), wd=(2, low), at=0.44)
    c.key(r=0.06, pel=(p[0] + 0.18 + L, 0, p[2] - 0.20 - deep), ch=(ch[0] + 30, 40, 0), hd=(0, 16, 0), rh=S(0.12, -0.15, -0.34), wd=(2, low + 4), at=0.44)
    c.key(r=0.34, pel=(p[0] + 0.14 + L, 0, p[2] - 0.185 - deep), pelr=(pr[0] + 25, 22, 0), ch=(ch[0] + 28, 36, 0), hd=(0, 14, 0), rh=S(0.12, -0.16, -0.35), wd=(2, low + 1), at=0.46)
    c.key(r=0.66, pel=(p[0] + 0.03 + L, 0, p[2] - 0.06), pelr=(pr[0] + 6, 12, 0), ch=(ch[0] + 6, 20, 0), hd=(0, 8, 0), rh=S(0.02, -0.22, -0.36), wd=(5, -4), at=at)
    c.key(r=1.0, pose=moved(r, f=L))
    c.step("l", dict(w=0.62), dict(a=0.35), (r["fl"][0] + 0.18 + 0.6 * L, r["fl"][1] + 0.02, 6), lift=0.10, out=30)
    c.step("r", dict(r=0.36), dict(r=0.66), (r["fr"][0] + L, r["fr"][1], r["fr"][2]), lift=0.04)
    c.step("l", dict(r=0.64), dict(r=0.95), (r["fl"][0] + L, r["fl"][1], r["fl"][2]), lift=0.035)


# --- Sword ------------------------------------------------------------------------------------------------------------------

def finish_sword(c, L, r, settle=0.62, **pose):
    c.key(r=settle, pel=(0.02 + L, 0, -0.11), pelr=(4, 5, 0), ch=(2, 11, 0), hd=(0, 4, 0), rh=S(0.31, -0.03, -0.30), wd=pose.get("wd", (4, 26)), edge=(0.5, 0, -0.85), at=-0.135, er=4, el=0, lg=1)
    c.key(r=1.0, pose=moved(r, f=L))


@move("player_katana_1", "katana")
def katana_1(c, L):
    """From the right shoulder down to the left hip."""
    r = KATANA_READY
    c.key(w=0, pose=r)
    c.key(w=0.60, pel=(-0.02, -0.01, -0.085), pelr=(-18, 2, 0), ch=(-34, -2, 4), rh=S(0.10, -0.24, 0.20), wd=(-138, 56), edge=(0.7, 0.3, 0.6), er=24, el=20)
    c.key(a=0.0, pel=(0.12, 0, -0.10), pelr=(0, 8, 0), ch=(-8, 12, 1), rh=S(0.40, -0.16, 0.10), wd=(-40, 44), edge=(0.6, 0.6, -0.4), er=10, el=8)
    c.key(a=0.55, pel=(0.17 + 0.35 * L, 0, -0.13), pelr=(14, 10, 0), ch=(18, 18, -2), rh=S(0.48, 0.02, -0.14), wd=(18, 4), edge=(0, 0.75, -0.65))
    c.key(a=1.0, pel=(0.14 + 0.8 * L, 0, -0.14), pelr=(22, 10, 0), ch=(32, 20, -4), rh=S(0.34, 0.20, -0.32), wd=(64, -28), edge=(-0.6, 0.5, -0.6))
    c.key(r=0.22, pel=(0.07 + L, 0.01, -0.135), pelr=(26, 9, 0), ch=(42, 18, -5), rh=S(0.20, 0.30, -0.34), wd=(98, -34), edge=(-0.8, 0.0, -0.6))
    finish_sword(c, L, r, wd=(24, 14))
    c.step("r", dict(w=0.42), dict(a=0.4), (0.32 + 0.6 * L, -0.10, 0), lift=0.05)
    c.step("l", dict(r=0.18), dict(r=0.70), (-0.20 + L, 0.12, 34), lift=0.035)
    c.key(r=0.98, fr=moved(r, f=L)["fr"])


@move("player_katana_2", "katana")
def katana_2(c, L):
    """The blade turns over at the left hip and rises to the right."""
    r = KATANA_READY
    c.key(w=0, pose=dict(r, pel=(0.03, 0.01, -0.13), pelr=(24, 9, 0), ch=(38, 18, -4), rh=S(0.22, 0.28, -0.34), wd=(94, -32), edge=(-0.8, 0.0, -0.6)))
    c.key(w=0.52, pel=(-0.01, 0.03, -0.155), pelr=(32, 9, 0), ch=(54, 18, -4), hd=(4, 4, 0), rh=S(0.10, 0.32, -0.30), wd=(138, -22), edge=(0.2, -0.8, -0.6), er=26)
    c.key(a=0.0, pel=(0.11, 0.01, -0.13), pelr=(12, 8, 0), ch=(22, 13, -2), rh=S(0.40, 0.18, -0.24), wd=(58, -16), edge=(0.7, -0.6, 0.3), er=20)
    c.key(a=0.55, pel=(0.17 + 0.35 * L, 0, -0.10), pelr=(-6, 5, 0), ch=(-8, 7, 1), rh=S(0.49, -0.06, -0.06), wd=(-10, 12), edge=(0, -0.8, 0.6), er=14)
    c.key(a=1.0, pel=(0.14 + 0.8 * L, 0, -0.08), pelr=(-16, 2, 0), ch=(-28, 0, 4), rh=S(0.34, -0.28, 0.12), wd=(-58, 42), edge=(-0.6, -0.5, 0.6))
    c.key(r=0.24, pel=(0.07 + L, -0.01, -0.085), pelr=(-20, 2, 0), ch=(-38, -2, 5), rh=S(0.18, -0.34, 0.18), wd=(-94, 54), edge=(-0.7, 0.2, 0.6))
    finish_sword(c, L, r, wd=(-10, 46))
    c.step("r", dict(w=0.42), dict(a=0.4), (0.30 + 0.6 * L, -0.10, -2), lift=0.045)
    c.step("l", dict(r=0.20), dict(r=0.70), (-0.20 + L, 0.12, 34), lift=0.035)
    c.key(r=0.98, fr=moved(r, f=L)["fr"])


@move("player_katana_3", "katana")
def katana_3(c, L):
    """Straight down from above the head, with a full step."""
    r = KATANA_READY
    cut_from_above(c, L, r, high=over(0.06, 0.41), back=(0, 128), stride=0.34)


def cut_from_above(c, L, r, high, back, stride, lean=30, hold=0.76, settle=0.62):
    c.key(w=0, pose=r)
    c.key(w=0.54, pel=(-0.02, 0, -0.045), pelr=(4, -4, 0), ch=(-4, -14, 0), hd=(0, 6, 0), rh=high, wd=back, edge=(0.75, 0, 0.65), at=-0.135, er=20, el=20)
    c.key(w=hold, pel=(0.02, 0, -0.04), pelr=(4, -5, 0), ch=(-4, -17, 0), hd=(0, 7, 0), rh=high, wd=(back[0], back[1] + 7), edge=(0.7, 0, 0.7))
    c.key(a=0.0, pel=(0.18, 0, -0.10), pelr=(2, 8, 0), ch=(0, 8, 0), rh=S(0.42, -0.04, 0.20), wd=(0, 84), edge=(1, 0, 0.1), er=8, el=8)
    c.key(a=0.5, pel=(0.26 + 0.35 * L, 0, -0.17), pelr=(2, 14, 0), ch=(4, lean * 0.75, 0), hd=(0, 8, 0), rh=S(0.50, -0.03, -0.12), wd=(2, 14), edge=(0.1, 0, -1))
    c.key(a=1.0, pel=(0.22 + 0.8 * L, 0, -0.20), pelr=(2, 16, 0), ch=(6, lean, 0), hd=(0, 10, 0), rh=S(0.42, -0.02, -0.32), wd=(2, -24), edge=(-0.4, 0, -0.9))
    c.key(r=0.20, pel=(0.12 + L, 0, -0.205), pelr=(2, 16, 0), ch=(6, lean + 3, 0), rh=S(0.38, -0.02, -0.36), wd=(2, -32), edge=(-0.5, 0, -0.85))
    finish_sword(c, L, r, settle=settle, wd=(2, 8))
    c.step("r", dict(w=0.55), dict(a=0.35), (0.22 + stride + 0.45 * L, -0.10, 0), lift=0.09, out=30)
    c.trail("l", (-0.24 + 0.85 * L, 0.12, 30), w=0.92)
    c.step("l", dict(r=0.20), dict(r=0.56), (-0.20 + L, 0.12, 34), lift=0.045)
    c.step("r", dict(r=0.55), dict(r=0.95), (0.20 + L, -0.10, -4), lift=0.03)


@move("player_katana_thrust", "katana")
def katana_thrust(c, L):
    r = KATANA_READY
    c.key(w=0, pose=r)
    c.key(w=0.56, pel=(-0.10, 0, -0.155), pelr=(-22, 5, 0), ch=(-46, 6, 3), rh=S(0.02, -0.26, -0.20), wd=(9, 3), edge=(0, -0.6, -0.8), er=30, el=10)
    c.key(w=0.74, pel=(-0.11, 0, -0.16), ch=(-48, 6, 3), rh=S(0.0, -0.26, -0.20), wd=(9, 3), edge=(0, -0.6, -0.8))
    c.key(a=0.0, pel=(0.20, 0, -0.17), pelr=(0, 11, 0), ch=(-8, 15, 0), rh=S(0.38, -0.12, -0.14), wd=(4, 2), edge=(0, -0.5, -0.85), er=10, el=0)
    c.key(a=0.5, pel=(0.50 + 0.2 * L, 0, -0.20), pelr=(12, 15, 0), ch=(10, 26, 0), rh=S(0.545, -0.02, -0.12), wd=(0, 2), edge=(0, -0.4, -0.9))
    c.key(a=1.0, pel=(0.40 + 0.65 * L, 0, -0.20), pelr=(12, 15, 0), ch=(12, 26, 0), rh=S(0.545, -0.02, -0.12), wd=(0, 2), edge=(0, -0.4, -0.9))
    c.key(r=0.16, pel=(0.12 + L, 0, -0.18), pelr=(12, 13, 0), ch=(12, 19, 0), rh=S(0.52, -0.02, -0.13), wd=(0, 4), edge=(0, -0.4, -0.9))
    finish_sword(c, L, r, wd=(2, 20))
    c.step("r", dict(w=0.60), dict(a=0.35), (0.60 + 0.6 * L, -0.09, 0), lift=0.06)
    c.trail("l", (0.02 + 0.85 * L, 0.12, 34), w=0.80)
    c.step("l", dict(r=0.22), dict(r=0.60), (-0.20 + L, 0.12, 34), lift=0.04)
    c.step("r", dict(r=0.55), dict(r=0.95), (0.20 + L, -0.10, -4), lift=0.03)


@move("player_katana_heavy", "katana")
def katana_heavy(c, L):
    """The sword is hidden behind the hip, the shoulder leads, and the cut opens the whole body from left to right."""
    r = KATANA_READY
    c.key(w=0, pose=r)
    c.key(w=0.32, pel=(-0.05, 0.0, -0.16), pelr=(18, 8, 0), ch=(34, 16, 0), hd=(2, 6, 0), rh=S(0.20, 0.22, -0.32), wd=(110, -8), edge=(0.4, -0.4, -0.8), er=10)
    c.key(w=0.62, pel=(-0.10, 0.03, -0.26), pelr=(44, 14, 0), ch=(78, 26, -4), hd=(8, 8, 0), rh=S(-0.02, 0.28, -0.36), wd=(176, -12), edge=(0.0, -0.7, -0.7), er=18)
    c.key(w=0.80, pel=(-0.10, 0.03, -0.27), pelr=(46, 14, 0), ch=(82, 26, -4), hd=(8, 8, 0), rh=S(-0.05, 0.28, -0.35), wd=(182, -12), edge=(0.0, -0.7, -0.7))
    c.key(a=0.0, pel=(0.16, 0.0, -0.22), pelr=(14, 12, 0), ch=(34, 18, -2), hd=(2, 6, 0), rh=S(0.36, 0.28, -0.22), wd=(76, -6), edge=(0.8, -0.6, 0), er=22)
    c.key(a=0.5, pel=(0.26 + 0.35 * L, 0, -0.17), pelr=(-12, 9, 0), ch=(-10, 12, 1), rh=S(0.52, -0.08, -0.10), wd=(-6, 6), edge=(0, -1, 0.2), er=16)
    c.key(a=1.0, pel=(0.20 + 0.8 * L, 0, -0.14), pelr=(-32, 5, 0), ch=(-48, 4, 5), rh=S(0.26, -0.42, 0.06), wd=(-78, 24), edge=(-0.8, -0.5, 0.3), lg=0.35, lh=S(0.24, 0.30, -0.10), ld=(-20, 20))
    c.key(r=0.20, pel=(0.10 + L, -0.01, -0.14), pelr=(-40, 4, 0), ch=(-68, 2, 6), hd=(-4, 4, 0), rh=S(0.02, -0.50, 0.10), wd=(-122, 30), edge=(-0.6, 0.4, 0.5), lg=0.0, lh=S(0.30, 0.34, -0.14), ld=(-10, 20), lo=0.4)
    c.key(r=0.38, pel=(0.08 + L, -0.01, -0.14), ch=(-68, 4, 6), rh=S(0.02, -0.50, 0.08), wd=(-124, 28), edge=(-0.6, 0.4, 0.5), lg=0.0, lh=S(0.30, 0.34, -0.14), ld=(-10, 20), lo=0.4)
    c.key(r=0.60, lg=0.4, lo=0.0)
    c.key(r=0.74, pel=(0.02 + L, 0, -0.11), pelr=(0, 5, 0), ch=(-8, 10, 0), hd=(0, 4, 0), rh=S(0.30, -0.10, -0.26), wd=(-12, 40), edge=(0.6, 0, -0.8), lg=1.0, er=4)
    c.key(r=1.0, pose=moved(r, f=L))
    c.step("l", dict(w=0.10), dict(w=0.40), (-0.30, 0.17, 52), lift=0.04)
    c.step("r", dict(w=0.68), dict(a=0.30), (0.42 + 0.5 * L, -0.12, -10), lift=0.07)
    c.trail("l", (-0.26 + 0.85 * L, 0.18, 46), w=0.90)
    c.step("l", dict(r=0.36), dict(r=0.68), (-0.20 + L, 0.12, 34), lift=0.045)
    c.step("r", dict(r=0.66), dict(r=0.96), (0.20 + L, -0.10, -4), lift=0.03)


@move("player_katana_parry", "katana")
def katana_parry(c, L):
    """The flat meets the blow and throws it off to the side; the point ends at the enemy's throat."""
    g, r = STYLES["katana"].guard, KATANA_READY
    c.key(w=0, pose=g)
    c.key(w=0.6, pose=shifted(g, pel=(0.02, 0, -0.01), ch=(-8, 2, 0), wd=(6, 4)))
    c.key(a=0.0, pel=(0.08, 0, -0.12), pelr=(8, 5, 0), ch=(4, 8, 0), rh=S(0.44, -0.10, 0.06), wd=(38, 46), edge=(0.8, -0.5, 0.1), lg=1, at=-0.135, er=18, hd=(0, 4, 0))
    c.key(a=1.0, pel=(0.11, 0, -0.11), pelr=(16, 5, 0), ch=(26, 8, -3), rh=S(0.44, 0.10, 0.08), wd=(76, 60), edge=(0.2, 0.9, 0.1))
    c.key(r=0.22, pel=(0.10, 0, -0.11), pelr=(18, 5, 0), ch=(30, 7, -3), rh=S(0.40, 0.13, 0.08), wd=(86, 62), edge=(0.0, 0.9, 0.1))
    c.key(r=0.58, pel=(0.05, 0, -0.12), pelr=(6, 6, 0), ch=(4, 12, 0), rh=S(0.40, -0.04, -0.16), wd=(4, 18), edge=(0.3, 0, -0.95), er=4)
    c.key(r=1.0, pose=r)
    c.step("r", dict(w=0.5), dict(a=1.0), (0.29, -0.10, 0), lift=0.03)
    c.step("r", dict(r=0.5), dict(r=0.95), (0.20, -0.10, -4), lift=0.03)


@move("player_spear_brace", "spear")
def spear_brace(c, L):
    raise NotImplementedError                             # built by brace_hit(), see all_moves()


# --- Enemies ----------------------------------------------------------------------------------------------------------------

@move("ashigaru_slash", "katana")
def ashigaru_slash(c, L):
    """Sword straight up behind the head for a third of a second: nobody can mistake it. Then he falls into the cut and has to
    drag the blade back out of the dirt."""
    r = KATANA_READY
    c.key(w=0, pose=r)
    c.key(w=0.42, pel=(-0.07, 0, -0.03), pelr=(-8, -7, 0), ch=(-14, -19, 0), hd=(0, 8, 0), rh=over(0.03, 0.44), wd=(6, 114), edge=(0.8, 0, 0.5), er=30, el=30)
    c.key(w=0.70, pel=(-0.07, 0, -0.02), pelr=(-8, -9, 0), ch=(-14, -24, 0), hd=(0, 9, 0), rh=over(-0.02, 0.45), wd=(6, 130), edge=(0.7, 0, 0.7))
    c.key(a=0.0, pel=(0.24, 0, -0.08), pelr=(4, 10, 0), ch=(0, 10, 0), rh=S(0.40, -0.05, 0.22), wd=(5, 86), edge=(1, 0, 0.1), er=8, el=8)
    c.key(a=0.5, pel=(0.44, 0, -0.18), pelr=(12, 18, 0), ch=(14, 32, -2), hd=(0, 12, 0), rh=S(0.49, 0.0, -0.14), wd=(10, 10), edge=(0.1, 0.3, -1))
    c.key(a=1.0, pel=(0.62, 0, -0.24), pelr=(16, 24, 0), ch=(22, 44, -4), hd=(0, 18, 0), rh=S(0.38, 0.06, -0.38), wd=(20, -34), edge=(-0.4, 0.2, -0.9))
    c.key(r=0.10, pel=(0.06 + L, 0, -0.27), pelr=(18, 26, 0), ch=(28, 50, -5), hd=(0, 26, 0), rh=S(0.30, 0.10, -0.42), wd=(30, -38), edge=(-0.5, 0.2, -0.8))
    c.key(r=0.38, pel=(0.05 + L, 0, -0.26), pelr=(18, 25, 0), ch=(26, 48, -5), hd=(0, 22, 0), rh=S(0.28, 0.08, -0.43), wd=(30, -36), edge=(-0.5, 0.2, -0.8))
    c.key(r=0.68, pel=(0.0 + L, 0, -0.16), pelr=(6, 12, 0), ch=(4, 26, 0), hd=(0, 10, 0), rh=S(0.24, -0.10, -0.40), wd=(6, -20), edge=(0.1, 0, -1), lg=1, at=-0.135)
    c.key(r=1.0, pose=moved(r, f=L))
    c.step("r", dict(w=0.66), dict(a=0.45), (0.74, -0.10, 0), lift=0.12, out=36)
    c.step("l", dict(w=0.92), dict(r=0.06), (-0.16 + L, 0.16, 30), lift=0.08, out=38)
    c.step("l", dict(r=0.46), dict(r=0.66), (-0.20 + L, 0.12, 34), lift=0.04)
    c.step("r", dict(r=0.70), dict(r=0.94), (0.20 + L, -0.10, -4), lift=0.035)


@move("spear_wall_thrust", "wall")
def spear_wall_thrust(c, L):
    """From behind his levelled spear: the shaft slides a full arm back, he sinks, and then the point comes straight on."""
    g = WALL_GUARD
    v = direction_of(g)
    c.key(w=0, pose=g)
    c.key(w=0.40, pel=(-0.14, 0, -0.27), pelr=(-52, 10, 0), ch=(-76, 16, 0), hd=(0, 10, 0), rh=S(-0.34, -0.20, -0.06), wd=(5, -3), at=0.80, er=44)
    c.key(w=0.74, pel=(-0.16, 0, -0.285), pelr=(-54, 10, 0), ch=(-82, 16, 0), hd=(0, 10, 0), rh=S(-0.38, -0.18, -0.05), wd=(5, -3), at=0.84, er=46)
    c.key(a=0.0, pel=(0.08, 0, -0.25), pelr=(-24, 15, 0), ch=(-32, 20, 0), rh=S(0.24, -0.16, -0.12), wd=(4, 0), at=0.34, er=20)
    c.key(a=0.45, pel=(0.24, 0, -0.25), pelr=(-10, 17, 0), ch=(-6, 25, 0), rh=S(0.47, -0.05, -0.11), wd=(1.5, 1), at=0.13, er=6)
    c.key(a=1.0, pel=(0.26 + 0.4 * L, 0, -0.25), pelr=(-10, 17, 0), ch=(-4, 26, 0), rh=S(0.47, -0.05, -0.11), wd=(1.5, 1), at=0.13)
    c.key(r=0.05, pel=(0.18 + L, 0, -0.25), pelr=(-12, 16, 0), ch=(-8, 25, 0), rh=S(0.45, -0.06, -0.12), wd=(1.5, 2), at=0.15)       # out of the body at once
    c.key(r=0.40, pel=(0.0 + L, 0, -0.235), pelr=(-34, 12, 0), ch=(-44, 19, 0), rh=S(v.x, v.y, v.z), wd=(4.5, 4), at=0.62, er=24)
    c.key(r=1.0, pose=moved(g, f=L))
    c.step("l", dict(w=0.72), dict(a=0.35), (0.62, 0.11, 0), lift=0.06)
    c.step("r", dict(r=0.08), dict(r=0.40), (g["fr"][0] + L, g["fr"][1], g["fr"][2]), lift=0.04)
    c.step("l", dict(r=0.42), dict(r=0.82), (g["fl"][0] + L, g["fl"][1], g["fl"][2]), lift=0.035)


BOUNDS = 1


def run_down(c, L, runpose, front, rear, stop_at, bounds):
    """A charge at the capsule's speed: every contact is one spot on the ground, the body flies over it. `front` and `rear` are
    where the wind-up left the feet, `bounds` the full cycles; the left foot comes down for the brake just after the run."""
    S0, A = c.startup, c.active
    speed = L / A
    centre, contact = 0.10, 0.56
    leave = S0 + (front[0] - centre + contact / 2) / speed
    cycle, duty = 28.0, 0.25
    for _ in range(12):
        duty = min(contact / (speed * cycle), 0.40)
        cycle = (S0 + A - leave) / (bounds + 0.95 - duty)
    g = Gait(0, 0, duty, centre, 0.27, 84, 0, 0, 0, 0, 0, 0, 0, 0, 50, -8, 0)
    gone = lambda t: L * min(max((t - S0) / A, 0.0), 1.0)
    for i in range(int(A) + 1):
        t = S0 + i
        phase = duty + (t - leave) / cycle
        for name, offset, k, start in (("fl", 0.0, 1, front), ("fr", 0.5, -1, rear)):
            if name == "fl" and t <= leave:
                c.key(t=t, **{name: start[:3] + (50 * (t - S0) / (leave - S0), 0.0)})
                continue
            along, lift, pitch = foot_cycle(g, cycle, speed * 30.0, (phase + offset) % 1.0)
            place = (gone(t) + along, 0.065 * k, 5 * k)
            if name == "fr":
                w = min((t - S0) / 5.0, 1.0)
                w = w * w * (3 - 2 * w)
                place = tuple(a + (b - a) * w for a, b in zip((start[0] + gone(t), start[1], start[2]), place))
                pitch, lift = start[3] + (pitch - start[3]) * w, max(lift * w, min(0.10, 0.06 * (t - S0)) * (1 - w))
            c.key(t=t, **{name: place + (pitch, lift)})
    steps = cycle / 2
    for i in range(int(A / steps * 4) + 1):
        t = S0 + i * steps / 4
        phase = duty + (t - leave) / cycle
        a = 2 * math.pi * phase
        bounce = -0.035 * math.cos(2 * (a - math.pi * duty))
        slack = -min(max((t - (S0 + A - 8)) / 8.0, 0.0), 1.0) ** 2 * stop_at
        begin = min((t - S0) / 6.0, 1.0)
        pose = shifted(runpose, ch=(8 * math.cos(a - 0.3), 1.5 * math.sin(2 * a), 0))
        pose["pel"] = (gone(t) + slack - 0.14 * (1 - begin), 0.0, runpose["pel"][2] + bounce * begin - 0.10 * (1 - begin))
        pose["pelr"] = (runpose["pelr"][0] - 9 * math.cos(a), runpose["pelr"][1], 4 * math.sin(a + 0.35))
        c.key(t=t, **upper(pose))


@move("charger_rush", "charger")
def charger_rush(c, L):
    """Shoulder down, sword trailing: he coils over the rear leg, then runs straight through whatever is there."""
    r = CHARGER_READY
    c.key(w=0, pose=r)
    c.key(w=0.24, pel=(-0.10, 0, -0.20), pelr=(-52, 14, 0), ch=(-70, 24, 0), hd=(0, 10, 0), rh=S(-0.12, -0.26, -0.36), wd=(-166, 0), edge=(0, -0.3, -1), at=-0.135, lg=1)
    c.key(w=0.50, pel=(-0.18, 0, -0.33), pelr=(-58, 22, 0), ch=(-80, 42, 0), hd=(0, 20, 0), rh=S(-0.18, -0.30, -0.26), wd=(-174, 14), lg=0.3, lh=S(0.30, 0.02, -0.20), ld=(-100, 20))
    c.key(w=0.60, pel=(-0.19, 0, -0.34), lg=0.0)
    c.key(w=0.84, pel=(-0.20, 0, -0.35), pelr=(-58, 23, 0), ch=(-82, 46, 0), hd=(0, 22, 0), rh=S(-0.20, -0.30, -0.24), wd=(-176, 16), edge=(0, -0.3, -1), lh=S(0.30, 0.0, -0.18), ld=(-100, 20), lo=0)
    runpose = dict(r, pel=(0, 0, -0.145), pelr=(-24, 24, 0), ch=(-52, 44, 0), hd=(0, 22, 0), rh=S(-0.24, -0.34, -0.20), wd=(-178, 8), edge=(0, -0.3, -1), lg=0.0, lh=S(0.32, 0.02, -0.16), ld=(-100, 24), lo=0.0, at=-0.135, er=0, el=0)
    run_down(c, L, runpose, r["fl"], (r["fr"][0] - 0.08, r["fr"][1], r["fr"][2], 26, 0), stop_at=0.30, bounds=BOUNDS)
    # He overruns, digs both feet in, nearly falls over the front one, and takes a long time to turn round again.
    c.key(r=0.05, pel=(L - 0.18, 0, -0.27), pelr=(-30, 6, 0), ch=(-40, 14, 0), hd=(0, 14, 0), rh=S(0.06, -0.42, -0.16), wd=(-120, 6), lg=0, lh=S(0.40, 0.24, -0.06), ld=(-60, 30), lo=0.6)
    c.key(r=0.12, pel=(L - 0.02, 0, -0.33), pelr=(-24, 12, 0), ch=(-20, 34, 4), hd=(0, 30, 4), rh=S(0.28, -0.38, -0.18), wd=(-60, -6), lh=S(0.42, 0.26, -0.18), ld=(-60, 10))
    c.key(r=0.22, pel=(L + 0.06, 0, -0.30), pelr=(-18, 20, 0), ch=(-10, 50, 5), hd=(0, 44, 6), rh=S(0.24, -0.30, -0.36), wd=(-20, -34), edge=(0.2, 0, -1), lh=S(0.34, 0.20, -0.36), ld=(-70, 0), lo=0.4)
    c.key(r=0.36, pel=(L + 0.03, 0, -0.27), ch=(-12, 44, 3), hd=(0, 34, 4), rh=S(0.22, -0.30, -0.38), wd=(-20, -32), edge=(0.2, 0, -1))
    c.key(r=0.50, pel=(L + 0.03, 0, -0.27), ch=(-10, 49, 3), hd=(0, 42, 4), rh=S(0.22, -0.30, -0.39), wd=(-20, -33))
    c.key(r=0.66, pel=(L, 0, -0.20), pelr=(-28, 14, 0), ch=(-26, 28, 0), hd=(0, 8, 0), rh=S(0.14, -0.30, -0.40), wd=(-60, -26), edge=(0, -0.2, -1), lh=S(0.20, 0.20, -0.40), ld=(-60, 0), lo=0)
    c.key(r=0.78, lg=0.0)
    c.key(r=0.90, lg=1.0)
    c.key(r=1.0, pose=moved(r, f=L))
    c.key(w=0.84, fl=r["fl"], fr=(r["fr"][0] - 0.08, r["fr"][1], r["fr"][2], 26, 0))
    c.step("r", dict(w=0.08), dict(w=0.34), (r["fr"][0] - 0.08, r["fr"][1], r["fr"][2]), lift=0.05)
    c.key(w=0.70, fr=(r["fr"][0] - 0.08, r["fr"][1], r["fr"][2], 14, 0))
    c.key(r=0.025, fl=(L + 0.34, 0.13, 4, -10, 0.0), fr=(L - 0.50, -0.10, -30, 40, 0.06))
    c.key(r=0.07, fl=(L + 0.36, 0.13, 4, 0, 0.0), fr=(L - 0.34, -0.15, -50, 12, 0.0))
    c.key(r=0.11, fr=(L - 0.28, -0.15, -54, 0, 0.0), fl=(L + 0.36, 0.13, 4, 0, 0))
    c.step("l", dict(r=0.62), dict(r=0.76), (r["fl"][0] + L, r["fl"][1], r["fl"][2]), lift=0.05)
    c.step("r", dict(r=0.78), dict(r=0.92), (r["fr"][0] + L, r["fr"][1], r["fr"][2]), lift=0.05)


@move("charger_shove", "charger")
def charger_shove(c, L):
    """Forearm drawn across the chest, elbow high: the shape of a door about to be barged. No blade in it, so no parry."""
    r = CHARGER_READY
    c.key(w=0, pose=r)
    c.key(w=0.20, lg=0.5)
    c.key(w=0.30, lg=0.0)
    c.key(w=0.46, pel=(-0.13, 0, -0.17), pelr=(-62, 2, 0), ch=(-92, -4, 0), hd=(0, 4, 0), rh=S(-0.18, -0.32, -0.36), wd=(-168, -20), edge=(0, -0.3, -1), lh=S(0.20, -0.02, 0.10), ld=(-86, 62), el=74, lo=0)
    c.key(w=0.78, pel=(-0.15, 0, -0.18), pelr=(-64, 1, 0), ch=(-98, -7, 0), hd=(0, 4, 0), rh=S(-0.20, -0.32, -0.36), wd=(-170, -20), lh=S(0.16, -0.06, 0.12), ld=(-88, 64), el=78)
    c.key(a=0.0, pel=(0.16, 0, -0.20), pelr=(-34, 14, 0), ch=(-60, 16, 0), hd=(0, 8, 0), lh=S(0.34, 0.14, 0.04), ld=(-80, 58), el=62, rh=S(-0.18, -0.36, -0.30), wd=(-164, -8))
    c.key(a=0.5, pel=(0.34, 0, -0.20), pelr=(-22, 20, 0), ch=(-46, 24, 0), hd=(0, 10, 0), lh=S(0.42, 0.18, 0.00), ld=(-76, 54), el=56, rh=S(-0.22, -0.38, -0.24), wd=(-160, 0))
    c.key(a=1.0, pel=(0.38 + 0.3 * L, 0, -0.19), pelr=(-20, 20, 0), ch=(-42, 24, 0), lh=S(0.44, 0.19, 0.0), ld=(-74, 54), el=54)
    c.key(r=0.16, pel=(0.18 + L, 0, -0.18), pelr=(-22, 16, 0), ch=(-42, 20, 0), lh=S(0.42, 0.20, -0.02), ld=(-74, 50), el=50, hd=(0, 8, 0))
    c.key(r=0.55, pel=(0.02 + L, 0, -0.15), pelr=(-38, 10, 0), ch=(-54, 18, 0), rh=S(-0.05, -0.28, -0.40), wd=(-160, -16), edge=(0, -0.3, -1), lh=S(0.14, 0.02, -0.38), ld=(-120, 10), el=10, lg=0.2)
    c.key(r=0.74, lg=1.0)
    c.key(r=1.0, pose=moved(r, f=L))
    c.step("l", dict(w=0.70), dict(a=0.30), (0.62, 0.13, 6), lift=0.09)
    c.step("r", dict(r=0.18), dict(r=0.52), (r["fr"][0] + L, r["fr"][1], r["fr"][2]), lift=0.045)
    c.step("l", dict(r=0.54), dict(r=0.90), (r["fl"][0] + L, r["fl"][1], r["fl"][2]), lift=0.04)


BOW_FULL = dict(BOW_READY, pel=(-0.03, 0, -0.095), pelr=(-58, 1, 0), ch=(-78, 0, 0), hd=(0, 1, 0), fl=(0.24, 0.10, -6, 0, 0), fr=(-0.24, -0.11, -78, 0, 0),
                lh=S(0.605, 0.085, 0.045), ld=(12, 84), rh=S(-0.17, -0.115, 0.085), wd=(3.6, -2), er=68, el=4)


def bow_draw():
    """Lift, open, settle: the 24 ticks in which the archer still follows his target."""
    r = BOW_READY
    c = Clip("bow_draw", "bow", frames=24)
    c.key(t=0, pose=r)
    c.key(t=8, pel=(-0.01, 0, -0.08), pelr=(-44, 2, 0), ch=(-58, -6, 0), hd=(0, 0, 0), lh=S(0.42, 0.14, 0.26), ld=(4, 84), rh=S(0.24, -0.02, 0.24), wd=(8, 6), er=34, el=6)
    c.key(t=13, rh=S(0.05, -0.09, 0.17), wd=(5, 2), er=54)
    c.key(t=18, pose=dict(BOW_FULL, rh=S(-0.12, -0.115, 0.095), fl=None, fr=None, ch=(-74, -1, 0)))
    c.key(t=24, pose=BOW_FULL)
    c.step("l", 1, 8, BOW_FULL["fl"][:3], lift=0.04)
    c.step("r", 7, 14, BOW_FULL["fr"][:3], lift=0.04)
    c.key(t=24, fl=BOW_FULL["fl"], fr=BOW_FULL["fr"])
    return c


@move("archer_shot", "bow")
def archer_shot(c, L):
    """Everything is still; only the last ticks sink into the string. After the shot the right hand flies open."""
    r, full = BOW_READY, BOW_FULL
    c.key(w=0, pose=full)
    for i, w in enumerate((0.2, 0.35, 0.5, 0.65, 0.8)):
        s = 1 if i % 2 else -1
        c.key(w=w, pose=shifted(full, rh=(0.35 * s, -0.25 * s, 0.002), ld=(0.5 * s, 0.3 * s), pel=(0, 0, -0.002 * i)))
    c.key(w=1.0, pose=shifted(full, rh=(0, 0, 0.016), pel=(-0.004, 0, -0.012), ch=(-2, 0, 0)))
    gone = dict(full, pel=(-0.01, 0, -0.10), ch=(-86, -2, 0), rh=S(-0.36, -0.30, 0.10), wd=(150, 10), ro=0.85, lh=S(0.60, 0.11, 0.02), ld=(30, 62), er=40)
    c.key(a=1.0, pose=gone)
    c.key(r=0.12, pose=dict(gone, rh=S(-0.40, -0.30, 0.06), ld=(40, 52)))
    c.key(r=0.30, pose=dict(gone, rh=S(-0.38, -0.31, 0.02), ld=(40, 52), lh=S(0.59, 0.12, -0.03)))
    c.key(r=0.62, pelr=(-40, 3, 0), ch=(-50, 4, 0), lh=S(0.40, 0.18, -0.18), ld=(34, 58), rh=S(-0.10, -0.32, 0.12), wd=(120, -40), ro=0.2, er=50)
    c.key(r=1.0, pose=r)
    c.key(r=0.4, fl=full["fl"], fr=full["fr"])
    c.step("r", dict(r=0.42), dict(r=0.68), r["fr"][:3], lift=0.04)
    c.step("l", dict(r=0.68), dict(r=0.94), r["fl"][:3], lift=0.04)


# --- Gonzo: everything he does is announced by the whole length of the spear --------------------------------------------------

@move("gonzo_thrust", "gonzo")
def gonzo_thrust(c, L):
    thrust(c, L, GONZO_READY, 0.30, 0.44, dip=0.05, step=0.28, twist=44, hold=0.76, recoil=0.05)        # out of the body at once


@move("gonzo_thrust_again", "gonzo")
def gonzo_thrust_again(c, L):
    """The second one comes high, from beside the ear."""
    r = GONZO_READY
    c.key(w=0, pose=r)
    c.key(w=0.50, pel=(-0.10, 0, -0.13), pelr=(-50, 2, 0), ch=(-70, -2, 0), hd=(0, 8, 0), rh=S(-0.20, -0.30, 0.20), wd=(7, -11), at=0.72, er=70, el=16)
    c.key(w=0.74, pel=(-0.11, 0, -0.13), pelr=(-52, 2, 0), ch=(-74, -3, 0), rh=S(-0.23, -0.30, 0.21), wd=(7, -11), at=0.74, er=72)
    c.key(a=0.0, pel=(0.18, 0, -0.19), pelr=(-22, 14, 0), ch=(-28, 18, 0), rh=S(0.26, -0.18, 0.12), wd=(4, -10), at=0.36, er=40)
    c.key(a=0.5, pel=(0.30 + 0.3 * L, 0, -0.21), pelr=(-8, 18, 0), ch=(-2, 28, 0), hd=(0, 12, 0), rh=S(0.47, -0.05, 0.02), wd=(1.5, -10), at=0.13, er=16)
    c.key(a=1.0, pel=(0.26 + 0.75 * L, 0, -0.21), ch=(0, 28, 0), rh=S(0.47, -0.05, 0.02), wd=(1.5, -10), at=0.13)
    c.key(r=0.05, pel=(0.15 + L, 0, -0.21), pelr=(-10, 17, 0), ch=(-4, 27, 0), rh=S(0.45, -0.06, -0.02), wd=(1.5, -10), at=0.16)     # out of the body at once
    c.key(r=0.42, pel=(0.0 + L, 0, -0.17), pelr=(-34, 10, 0), ch=(-42, 20, 0), hd=(0, 9, 0), rh=S(-0.02, -0.24, -0.30), wd=(6, -10), at=0.62, er=20, el=0)
    c.key(r=1.0, pose=moved(r, f=L))
    c.step("l", dict(w=0.70), dict(a=0.35), (0.31 + 0.30 + 0.42 * L, 0.16, 8), lift=0.09)
    c.trail("r", (r["fr"][0] + 0.78 * L, r["fr"][1], r["fr"][2]), w=0.84)
    c.step("r", dict(r=0.08), dict(r=0.42), (r["fr"][0] + L, r["fr"][1], r["fr"][2]), lift=0.045)
    c.step("l", dict(r=0.44), dict(r=0.86), (r["fl"][0] + L, r["fl"][1], r["fl"][2]), lift=0.04)


@move("gonzo_smash", "gonzo")
def gonzo_smash(c, L):
    slam(c, L, GONZO_READY, 0.62, deep=0.06, low=-15.0)


@move("gonzo_sweep", "gonzo")
def gonzo_sweep(c, L):
    """He winds up low until his back shows, then the shaft goes round at knee height through almost two thirds of a circle."""
    r = GONZO_READY
    c.key(w=0, pose=r)
    c.key(w=0.26, pel=(-0.05, -0.02, -0.24), pelr=(-58, 14, 0), ch=(-82, 26, 0), hd=(8, 10, 0), rh=S(-0.06, -0.26, -0.30), wd=(-74, -4), at=0.56, er=16)
    c.key(w=0.56, pel=(-0.06, -0.04, -0.36), pelr=(-82, 18, 0), ch=(-128, 34, 2), hd=(-52, 14, 0), rh=S(-0.26, -0.18, -0.26), wd=(-150, -6), at=0.50, er=20)
    c.key(w=0.82, pel=(-0.06, -0.04, -0.38), pelr=(-84, 18, 0), ch=(-134, 35, 2), hd=(-56, 14, 0), rh=S(-0.27, -0.16, -0.26), wd=(-158, -6), at=0.50)
    c.key(a=0.0, pel=(0.03, 0, -0.36), pelr=(-44, 20, 0), ch=(-80, 34, 0), hd=(-8, 14, 0), rh=S(0.02, -0.32, -0.30), wd=(-92, -9), at=0.48, er=10)
    c.key(a=0.5, pel=(0.08, 0, -0.34), pelr=(6, 20, 0), ch=(-12, 32, 0), hd=(0, 14, 0), rh=S(0.30, -0.12, -0.32), wd=(4, -9), at=0.46)
    c.key(a=1.0, pel=(0.05, 0, -0.33), pelr=(48, 18, 0), ch=(52, 28, 0), hd=(6, 12, 0), rh=S(0.24, 0.18, -0.30), wd=(98, -6), at=0.42)
    c.key(r=0.14, pel=(0.0, 0.02, -0.31), pelr=(64, 14, 0), ch=(86, 22, -2), hd=(12, 10, 0), rh=S(0.10, 0.26, -0.26), wd=(142, 0), at=0.40)
    c.key(r=0.34, pel=(0.0, 0.02, -0.30), pelr=(62, 14, 0), ch=(82, 24, -2), hd=(12, 10, 0), rh=S(0.10, 0.25, -0.27), wd=(140, -2), at=0.40)
    c.key(r=0.68, pel=(-0.02, 0, -0.21), pelr=(-4, 12, 0), ch=(4, 22, 0), hd=(0, 9, 0), rh=S(0.08, -0.10, -0.32), wd=(56, 0), at=0.54, er=10)
    c.key(r=1.0, pose=r)
    c.step("r", dict(w=0.10), dict(w=0.40), (-0.34, -0.24, -92), lift=0.05)
    c.step("l", dict(w=0.86), dict(a=0.25), (0.30, 0.24, 30), lift=0.05)
    c.key(a=0.3, fr=(-0.34, -0.24, -92, 0, 0))
    c.key(a=0.9, fr=(-0.34, -0.24, -50, 28, 0))
    c.key(r=0.14, fr=(-0.34, -0.24, -30, 34, 0))
    c.key(r=0.36, fr=(-0.34, -0.24, -30, 30, 0))
    c.step("l", dict(r=0.38), dict(r=0.62), r["fl"][:3], lift=0.05)
    c.step("r", dict(r=0.62), dict(r=0.92), r["fr"][:3], lift=0.05)


GONZO_LEVEL = dict(GONZO_READY, pel=(-0.20, 0, -0.33), pelr=(-56, 20, 0), ch=(-78, 38, 0), hd=(0, 20, 0), rh=S(-0.20, -0.22, -0.18), wd=(6, 1), at=0.70, er=40)


def gonzo_windup(c, r, ready_by, until):
    """Low, head down, spear level at the player's chest. Shared by the charge, the quick charge and the feint: that is the lie."""
    c.key(w=0, pose=r)
    c.key(w=ready_by * 0.45, pel=(-0.06, 0, -0.16), pelr=(-44, 4, 0), ch=(-58, 8, 0), hd=(0, 6, 0), rh=S(-0.06, -0.26, -0.08), wd=(6, 26), at=0.60, er=30)
    c.key(w=ready_by, **{k: v for k, v in GONZO_LEVEL.items() if k not in ("fl", "fr")})
    c.key(w=until, **{k: v for k, v in shifted(GONZO_LEVEL, pel=(-0.03, 0, -0.03), ch=(-4, 4, 0)).items() if k not in ("fl", "fr")})
    c.step("r", dict(w=ready_by * 0.35), dict(w=ready_by * 0.95), (r["fr"][0] - 0.16, r["fr"][1], r["fr"][2]), lift=0.06)
    c.key(w=until, fr=(r["fr"][0] - 0.16, r["fr"][1], r["fr"][2], 20, 0), fl=r["fl"])


def gonzo_run(c, L, ready_by):
    r = GONZO_READY
    gonzo_windup(c, r, ready_by, 0.86)
    runpose = dict(GONZO_LEVEL, pel=(0, 0, -0.145), pelr=(-20, 22, 0), ch=(-46, 36, 0), hd=(0, 20, 0), rh=S(-0.06, -0.20, -0.20), wd=(4.5, 0), at=0.62, er=30)
    run_down(c, L, runpose, r["fl"], (r["fr"][0] - 0.16, r["fr"][1], r["fr"][2], 20, 0), stop_at=0.30, bounds=BOUNDS)
    c.key(r=0.07, pel=(L - 0.12, 0, -0.32), pelr=(-32, 4, 0), ch=(-44, 12, 0), hd=(0, 12, 0), rh=S(0.10, -0.24, -0.20), wd=(6, 8), at=0.56)
    c.key(r=0.18, pel=(L + 0.05, 0, -0.33), pelr=(-24, 18, 0), ch=(-26, 38, 0), hd=(0, 26, 0), rh=S(0.24, -0.18, -0.30), wd=(6, -10), at=0.50, er=8)
    c.key(r=0.42, pel=(L + 0.03, 0, -0.29), pelr=(-26, 17, 0), ch=(-28, 36, 0), hd=(0, 20, 0), rh=S(0.20, -0.20, -0.32), wd=(6, -10), at=0.52)
    c.key(r=1.0, pose=moved(r, f=L))
    c.key(r=0.03, fr=(L - 0.50, -0.12, -30, 40, 0.06))
    c.key(r=0.05, fl=(L + 0.34, 0.15, 6, -8, 0.0))
    c.key(r=0.11, fl=(L + 0.40, 0.16, 8, 0, 0.0), fr=(L - 0.36, -0.17, -54, 10, 0.0))
    c.key(r=0.18, fr=(L - 0.32, -0.17, -58, 0, 0.0))
    c.step("l", dict(r=0.50), dict(r=0.72), (r["fl"][0] + L, r["fl"][1], r["fl"][2]), lift=0.05)
    c.step("r", dict(r=0.72), dict(r=0.94), (r["fr"][0] + L, r["fr"][1], r["fr"][2]), lift=0.05)


@move("gonzo_charge", "gonzo")
def gonzo_charge(c, L):
    gonzo_run(c, L, 0.46)


@move("gonzo_quick_charge", "gonzo")
def gonzo_quick_charge(c, L):
    gonzo_run(c, L, 0.40)


@move("gonzo_feint", "gonzo")
def gonzo_feint(c, L):
    """The same crouch, then a stamp and a jerk of the spear that goes nowhere. He stays low, because the real one follows."""
    r = GONZO_READY
    gonzo_windup(c, r, 0.62, 0.80)
    stamp = shifted(GONZO_LEVEL, pel=(0.20, 0, 0.02), ch=(20, -4, 0))
    c.key(a=0.0, **upper(dict(stamp, rh=S(0.10, -0.22, -0.18), wd=(5, 2), at=0.56)))
    c.key(r=0.35, **upper(dict(stamp, pel=(-0.02, 0, -0.29), rh=S(0.06, -0.22, -0.18), wd=(5, 6), at=0.58)))
    c.key(r=1.0, **upper(shifted(GONZO_LEVEL, pel=(0.06, 0, 0.05), ch=(6, -8, 0))))
    c.step("l", dict(w=0.72), dict(w=0.98), (r["fl"][0] + 0.12, r["fl"][1], r["fl"][2]), lift=0.12)
    c.key(r=1.0, fl=(r["fl"][0] + 0.12, r["fl"][1], r["fl"][2], 0, 0), fr=(r["fr"][0] - 0.16, r["fr"][1], r["fr"][2], 10, 0))


@move("gonzo_stuck", "gonzo")
def gonzo_stuck(c, L):
    """The point is in the post. Three heaves with the whole back, each one further, and on the fourth it comes free and he staggers.
    The shaft hardly moves until then: it is the man who swings around it."""
    r = GONZO_READY
    n = c.frames
    hold = dict(GONZO_LEVEL, pel=(0.10, 0, -0.26), pelr=(-30, 20, 0), ch=(-38, 34, 0), hd=(0, 14, 0), rh=S(0.20, -0.18, -0.24), wd=(4, 4), at=0.54, er=10,
                fl=(0.40, 0.17, 8, 0, 0), fr=(-0.32, -0.17, -58, 0, 0))
    grip = Vector((0.10, 0, 0)) + _chest_offset(hold) + direction_of(hold)

    def heave(t, back, lean, down=0.0, yaw=0.0, head=6):
        # The right hand stays where it was in the world while the body goes away from it.
        p = dict(hold, pel=(0.10 - back, 0, -0.26 - down), pelr=(-30 + yaw * 0.6, 20 - lean * 0.6, 0), ch=(-38 + yaw, 34 - lean, 0), hd=(0, head, 0))
        v = grip - Vector((0.10 - back, 0, 0)) - _chest_offset(p)
        v.z -= 0.0
        v.length = min(v.length, 0.58)
        p["rh"] = angles_of(v) + (v.length,)
        c.key(t=t, **upper(p))
    jolt = shifted(hold, pel=(0.12, 0, -0.03), ch=(8, 14, 0), hd=(0, 20, 0))
    c.key(t=0, pose=jolt)
    heave(5, -0.05, -6)
    heave(14, 0.0, 0)
    heave(24, 0.02, 4, head=16)                                             # looks along the shaft: it is stuck
    for start, back, lean in ((34, 0.20, 30), (68, 0.25, 38), (102, 0.29, 46)):
        heave(start, -0.03, -10, 0.03, head=10)
        heave(start + 8, back * 0.85, lean * 0.9, 0.07, -8, head=-2)
        heave(start + 13, back, lean, 0.08, -10, head=-6)
        heave(start + 19, back * 0.92, lean * 0.92, 0.07, 4, head=-4)
        heave(start + 27, 0.0, 0, head=18)
    heave(136, -0.05, -12, 0.05, head=10)
    heave(144, 0.32, 48, 0.10, -8, head=-8)
    free = shifted(r, pel=(-0.20, 0, 0.0), ch=(-14, -34, 6), hd=(6, -12, 6), wd=(0, 38))
    c.key(t=148, **upper(free))
    c.key(t=154, **upper(shifted(r, pel=(-0.16, 0, -0.05), ch=(-8, -6, 3), wd=(0, 22))))
    c.key(t=n, pose=r)
    c.key(t=0, fl=(0.44, 0.17, 8, 0, 0), fr=(-0.26, -0.17, -58, 30, 0))
    c.key(t=7, fl=(0.44, 0.17, 8, 0, 0), fr=(-0.26, -0.17, -58, 30, 0))
    c.step("r", 8, 18, (-0.34, -0.17, -58), lift=0.04)
    c.key(t=138, fr=(-0.34, -0.17, -58, 0, 0))
    c.step("r", 145, 151, (-0.52, -0.18, -60), lift=0.06)
    c.step("l", 149, 156, (r["fl"][0], r["fl"][1], r["fl"][2]), lift=0.05)
    c.step("r", 156, n - 1, (r["fr"][0], r["fr"][1], r["fr"][2]), lift=0.04)


def _chest_offset(pose):
    """Rough middle of the shoulders relative to the upright hips' ground point: good enough to keep a hand in one place."""
    from anim_rig import rotation
    lean = rotation(*pose["ch"])
    hips = rotation(*pose["pelr"])
    return Vector((0, 0, 0.88 + pose["pel"][2])) + hips.slerp(lean, 0.5) @ Vector((0, 0, 0.16)) + lean @ Vector((-0.02, 0, 0.26))


@move("gonzo_call", "gonzo")
def gonzo_call(c, L):
    """The butt of the spear on the ground, the point to the sky, the head thrown back: he calls."""
    r = GONZO_READY
    c.key(w=0, pose=r)
    c.key(w=0.25, pel=(0.0, 0, -0.14), pelr=(-24, 8, 0), ch=(-28, 16, 0), hd=(0, 10, 0), rh=S(0.20, -0.30, -0.22), wd=(10, 50), at=0.40, er=14)
    c.key(w=0.40, lg=0.0)
    c.key(w=0.58, pel=(0.0, 0, -0.055), pelr=(-12, -4, 0), ch=(-18, -12, 0), hd=(4, -20, 0), rh=S(0.16, -0.32, 0.40), wd=(-30, 86), er=20, lh=S(0.24, 0.40, -0.20), ld=(-20, 20), lo=0.8)
    c.key(w=0.80, pel=(0.0, 0, -0.05), pelr=(-12, -5, 0), ch=(-16, -17, 0), hd=(4, -32, 0), rh=S(0.12, -0.32, 0.45), wd=(-30, 86), lh=S(0.16, 0.48, -0.10), ld=(-20, 30), lo=0.9)
    c.key(a=0.0, pel=(0.0, 0, -0.045), ch=(-16, -18, 0), hd=(4, -34, 0), rh=S(0.12, -0.32, 0.47), wd=(-30, 86), lh=S(0.14, 0.50, -0.06), ld=(-20, 34), lo=0.9)
    c.key(a=1.0, pel=(0.02, 0, -0.10), pelr=(-16, 6, 0), ch=(-20, 6, 0), hd=(0, -6, 0), rh=S(0.30, -0.28, 0.20), wd=(6, 70), lh=S(0.44, 0.28, -0.02), ld=(-10, 40), lo=0.7)
    c.key(r=0.35, pel=(0.02, 0, -0.14), pelr=(-24, 8, 0), ch=(-28, 14, 0), hd=(0, 6, 0), rh=S(0.20, -0.28, -0.14), wd=(8, 30), lh=S(0.30, 0.22, -0.24), ld=(-10, 20), lo=0.2, lg=0.2)
    c.key(r=0.62, lg=1.0)
    c.key(r=1.0, pose=r)
    c.step("r", dict(w=0.08), dict(w=0.36), (-0.12, -0.20, -36), lift=0.04)
    c.step("r", dict(r=0.30), dict(r=0.85), r["fr"][:3], lift=0.04)


def all_moves():
    for path in sorted(Path(__file__).resolve().parent.glob("anim_moves_*.py")):
        importlib.import_module(path.stem)
    for move_id, (style, author, timing, more) in WRITTEN.items():
        if timing not in MOVES:
            continue                                      # the data dropped it; anim_build.py reports that
        if move_id == "move_player_spear_brace":
            m = MOVES[move_id]
            yield brace_hit(STYLES["spear"], "player_spear_brace", m["active"], m["recovery"], m["startup"])
            yield brace_hit(STYLES["katana"], "katana_brace_hit", m["active"], m["recovery"], m["startup"])
            continue
        clip, lunge = start(clip_name(move_id), style, of=timing if timing != move_id else None, **more)
        author(clip, lunge)
        yield clip
    for author in FREE:
        yield author()
    yield bow_draw()
