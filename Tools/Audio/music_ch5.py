"""The music of chapter 5. Instruments and rules are those of music.py: no drum, no clapper, no whistle, no small bell, nothing that hisses, and only
the five notes of the other chapters (D, E-flat, G, A, B-flat). None of it is a tune that a real house or temple has used.

  MusCastle         through the outer works, under a banner that others follow: the lute goes ahead, the zither comes after it, the flute stays behind
  MusGenkeiBrace    he stands and lets the other come: long waits, and one stroke when nobody expects it
  MusGenkeiRead     a figure of two strokes, twice the same; the third is another one each time, for he has read the first two
  MusGenkeiBanner   the low line that belonged to Higaki's pole, slower, and under it a second one that is a half step away
  MusGenkeiOrder    the three shapes of an order on three strings: level, climbing, falling twice
The keep has only the wind on the stairs and the road piece on its lower floors. The fifth part has no music, and from there to the last line of the
story there is none.
"""
import numpy as np

from music import A2, A3, A4_, BB2, BB3, BB4, D2, D3, D4, D5, EB2, EB3, EB4, G2, G3, G4, Page, flute, lute, zither
from music_ch3 import drone
from recipes import recipe


@recipe("MusCastle")
def mus_castle(rng):
    beat, bars = 60 / 63, 14                                 # 14 bars of three: 40 seconds
    page = Page(rng, beat * 3 * bars, 1.8)
    at = lambda bar, b: (3 * bar + b) * beat + rng.uniform(0, 0.014)
    steps = {"a": ((0, D3, 0.95), (1, A3, 0.55), (2, G3, 0.5)), "b": ((0, EB3, 0.9), (1.5, D3, 0.5), (2, A2, 0.6)),
             "c": ((0, G2, 0.9), (1, G3, 0.5), (1.5, A3, 0.5), (2, BB3, 0.6)), "d": ((0, D3, 0.95), (0.08, A3, 0.6), (0.16, D4, 0.6)), "-": ()}
    for bar, name in enumerate("abac-dcabdca-d"):
        for b, note, force in steps[name]:
            page.put(at(bar, b), lute(rng, note, 2.6, force), 0.60, 0.36, 0.35)
    for bar, b, note, force in ((1, 2.5, A3, 0.45), (3, 2.5, BB3, 0.5), (3, 0.5, G4, 0.4), (4, 1, D4, 0.5), (4, 2, A3, 0.4), (6, 1, EB4, 0.5), (7, 1.5, D4, 0.4), (9, 2, G4, 0.5), (10, 1, BB4, 0.45), (12, 0, A4_, 0.5), (12, 1, G4, 0.4), (12, 2, D4, 0.4)):
        page.put(at(bar, b), zither(rng, note, 2.8, force), 0.44, 0.70, 0.5)
    for bar, b, notes in ((4, 0.0, ((A4_, 1.0, "^"), (BB4, 0.6, ""), (A4_, 2.0, "~v"))), (11, 1.0, ((G4, 0.8, "^"), (EB4, 0.6, ""), (D4, 2.2, "~v")))):
        page.put(at(bar, b), flute(rng, notes, 0.75), 0.24, 0.62, 1.0)
    drone(rng, page, at(0, 0), ((D2, 8.0), (EB2, 5.5)), 0.18, 1.8, 2.2)
    drone(rng, page, at(7, 0), ((G2, 6.0), (A2, 5.0), (D2, 6.5)), 0.18, 1.8, 2.2)
    return page.mixed()


@recipe("MusGenkeiBrace")
def mus_genkei_brace(rng):
    page = Page(rng, 30.0, 2.0)
    for start, notes in ((0.1, ((D2, 9.0),)), (9.8, ((EB2, 6.0), (D2, 5.0))), (21.4, ((A2, 4.0), (D2, 4.4)))):
        drone(rng, page, start, notes, 0.32, 1.8, 2.0)
    for when, notes, force in ((0.6, (D3,), 0.9), (4.9, (A2, D3), 0.95), (5.6, (G3,), 0.5), (11.7, (EB3,), 0.8), (12.1, (D3,), 0.6), (17.9, (A2, EB3), 1.0), (22.3, (G2,), 0.85), (23.0, (A3,), 0.5), (23.5, (BB3,), 0.5), (27.2, (A2, D3), 0.9)):
        for i, note in enumerate(notes):
            page.put(when + 0.05 * i, lute(rng, note, 2.6, force), 0.60, 0.38, 0.35)
    for when, note, bend in ((7.6, A3, 1), (14.8, BB3, 0), (15.5, A3, 0), (20.2, D4, 1), (25.6, EB4, 0)):
        page.put(when, zither(rng, note, 3.2, 0.5, bend), 0.36, 0.68, 0.6)
    return page.mixed()


@recipe("MusGenkeiRead")
def mus_genkei_read(rng):
    pair, thirds = (D3, A3), ((G3, BB3), (EB3, D3), (BB3, D4), (A2, EB4))
    page = Page(rng, 6.6 * len(thirds), 1.4)
    for turn, third in enumerate(thirds):
        start = 6.6 * turn
        for again in range(2):                               # the same blow twice
            page.put(start + 0.1 + 1.6 * again, lute(rng, pair[0], 1.3, 0.8), 0.60, 0.30, 0.25)
            page.put(start + 0.46 + 1.6 * again, lute(rng, pair[1], 1.1, 0.6), 0.60, 0.30, 0.25)
        page.put(start + 3.3, zither(rng, third[0], 2.0, 0.7), 0.58, 0.72, 0.4)            # and he is there before the third
        page.put(start + 3.52, zither(rng, third[1], 2.4, 0.8), 0.58, 0.72, 0.4)
        page.put(start + 5.2, lute(rng, (A2, G2, A2, D3)[turn], 1.6, 0.7), 0.52, 0.5, 0.3)
        drone(rng, page, start, (((D2, EB2, G2, A2)[turn], 6.6),), 0.26, 1.0, 1.0)
    return page.mixed()


@recipe("MusGenkeiBanner")
def mus_genkei_banner(rng):
    part, lows = 7.5, ((D2, EB2), (EB2, D2), (G2, A2), (A2, BB2))
    page = Page(rng, part * len(lows), 1.7)
    for turn, (low, other) in enumerate(lows):
        start = part * turn
        drone(rng, page, start, ((low, part),), 0.34, 0.9, 1.0)
        drone(rng, page, start + 2.4, ((other, 4.2),), 0.20, 1.4, 1.6)                     # half a step away: two banners on one field
        for i in range(4):
            page.put(start + 0.05 + 1.83 * i, lute(rng, (D3, EB3, G3, A3)[turn] - (12 if i == 0 else 0), 1.3, 0.95 if i == 0 else 0.5), 0.62, 0.34, 0.25)
        page.put(start + 4.6, zither(rng, (A3, BB3, D4, EB4)[turn], 2.4, 0.6, 1), 0.44, 0.66, 0.45)
        page.put(start + 5.1, zither(rng, (G3, A3, BB3, D4)[turn], 2.4, 0.45), 0.44, 0.66, 0.45)
    return page.mixed()


@recipe("MusGenkeiOrder")
def mus_genkei_order(rng):
    shapes = (((0.0, D4), (0.55, D4), (1.1, D4)), ((0.0, D3), (0.4, G3), (0.8, D4)), ((0.0, BB3), (0.7, A3), (1.5, D3)))        # level, climbing, falling
    page = Page(rng, 28.8, 1.3)
    for turn, which in enumerate((0, 1, 2, 1, 0, 2)):
        start = 4.8 * turn
        for i, (when, note) in enumerate(shapes[which]):
            page.put(start + 0.05 + when, lute(rng, note, 1.2, 0.75 + 0.1 * i), 0.60, 0.28, 0.25)
            page.put(start + 2.35 + when, zither(rng, note + (12 if which == 1 else 0), 1.6, 0.55), 0.42, 0.74, 0.4)     # somebody carries it out
        drone(rng, page, start, (((D2, G2, EB2, A2, BB2, D2)[turn], 4.8),), 0.32, 0.7, 0.8)
        if turn in (2, 5):
            page.put(start + 3.1, flute(rng, ((A4_, 0.5, "^"), (G4, 0.4, ""), (D4, 0.9, "v")), 0.7), 0.20, 0.5, 0.5)
    return page.mixed()
