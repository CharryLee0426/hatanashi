"""Genkei with the sword in his right hand and the left one on the mouth of the empty sheath, as somebody who writes keeps his sleeve out of the ink. Every other
swordsman of the game has two hands on the handle and bends his knees; he stands. What tells his guard from his being open is one line: the blade level before
his throat, or hanging."""
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_style_katana import KATANA

SWORD_READY = dict(BODY, pel=(0.0, 0.0, -0.055), pelr=(20, 1, 0), ch=(26, 0, 0), hd=(0, 2, 0), fr=(0.17, -0.09, -2, 0, 0), fl=(-0.18, 0.10, 46, 0, 0),
                   rh=S(0.46, -0.13, -0.24), wd=(3, 22), edge=(0.35, 0.0, -0.94), at=-0.135, er=6, bl=1.0)
SWORD_IDLE = dict(BODY, pel=(0.0, 0.0, -0.022), pelr=(2, 0, 0), ch=(2, -2, 0), hd=(0, 3, 0), fr=(0.02, -0.10, -14, 0, 0), fl=(-0.02, 0.10, 16, 0, 0),
                  rh=S(0.07, -0.31, -0.47), wd=(-14, -46), edge=(0.5, -0.2, -0.85), at=-0.135, bl=1.0)
# Level before his throat. Whoever strikes at him from the front strikes at this.
SWORD_GUARD = dict(SWORD_READY, pel=(-0.02, 0.0, -0.070), pelr=(8, 1, 0), ch=(4, 0, 0), hd=(0, 2, 0), fr=(0.18, -0.11, -8, 0, 0), fl=(-0.18, 0.11, 40, 0, 0),
                   rh=S(0.37, -0.30, 0.00), wd=(78, 7), edge=(0.93, -0.20, 0.30), er=22)
WALK = dict(SWORD_READY, rh=S(0.36, -0.20, -0.34), wd=(2, 6), ch=(16, 0, 0))
RUN = dict(SWORD_READY, pelr=(6, 3, 0), ch=(4, 6, 0), rh=S(0.02, -0.36, -0.36), wd=(-30, -24), edge=(0.2, -0.3, -0.9), er=10)

KNEE = dict(rh=S(0.32, -0.27, -0.16), wd=(8, -60), edge=(0.5, 0.0, -0.8), lh=S(0.30, 0.21, -0.40), ld=(-60, 5), bl=0.0)
FALLS = {"back": {"bl": [(0, 1.0), (7, 0.0)]}, "front": {"bl": [(0, 1.0), (7, 0.0)]}, "broken": {"bl": [(0, 1.0), (10, 0.0), (94, 0.0), (112, 1.0)]}, "lifts": True}

STYLE = Style("genkeisword", KATANA, None, SWORD_READY, SWORD_IDLE, SWORD_GUARD, walk=WALK, run=RUN, arms=0.25, lean=0.4, stalks=True, unwinds=True, knee=KNEE, falls=FALLS)
