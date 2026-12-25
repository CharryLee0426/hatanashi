"""The music of chapter 4. Instruments and rules are those of music.py and music_ch3.py: no drum, no clapper, no whistle, no small bell, no cord,
nothing that hisses. In this chapter somebody on the field really beats a drum, and what he beats is a rule: nothing here may sound like it, so no stroke
of a low string comes twice at the distance of his beat (120 ticks), and the lute never strikes two of them on one tick below D3.

None of this is a tune that a real house or temple has used: every line is made here, from the five notes that the other chapters have (D, E-flat, G, A, B-flat).

Three pieces for Higaki, one for each of his phases, and each of them is simpler than the one before:
  MusHigakiRuns     he runs from one end of the field to the other: a figure that crosses from ear to ear, six times, and never twice in the same way
  MusHigakiCarries  the banner is his: a low line that climbs by one step each time, as his circle does, and under it two lutes that do not agree
  MusHigakiAlone    nobody helps him: one bare string, and a single stroke now and then. It is played softer still, see phaseMusic in audio_events.json
They keep no beat with him, for he has none: the engine changes the piece when the phase changes, and that is all.
"""
import numpy as np

from music import A2, A3, A4_, BB2, BB3, BB4, D2, D3, D4, D5, EB2, EB3, EB4, EB5, G2, G3, G4, Page, flute, low_string, lute, zither
from music_ch3 import drone
from recipes import recipe


@recipe("MusBannerDay")          # on the march under a white banner: three slow steps to the bar, a lute that looks at the ground, and a flute that looks up
def mus_banner_day(rng):
    beat, bars = 60 / 57, 20                                 # 63 seconds
    page = Page(rng, beat * 3 * bars, 2.0)
    at = lambda bar, b: (3 * bar + b) * beat + rng.uniform(0, 0.014)
    steps = {"a": ((0, D3, 0.9), (1, G3, 0.5), (2, A3, 0.6)),
             "b": ((0, G2, 0.85), (1.5, BB3, 0.55), (2, A3, 0.45)),
             "c": ((0, EB3, 0.85), (1, D3, 0.45), (2.5, A2, 0.6)),
             "d": ((0, D3, 0.95), (0.07, A3, 0.6), (0.14, D4, 0.55)),
             "e": ((0, A2, 0.9), (2, G3, 0.45)),
             "-": ()}
    for bar, name in enumerate("abcd-aebd-cabecabd--"):
        for b, note, force in steps[name]:
            page.put(at(bar, b), lute(rng, note, 2.8, force), 0.58, 0.40, 0.4)
    for bar, b, notes in ((3, 1.0, ((G4, 1.2, "^"), (A4_, 2.0, "~"), (D5, 1.6, "v"))),
                          (8, 1.0, ((A4_, 1.0, "^"), (G4, 0.6, ""), (EB4, 0.8, ""), (D4, 2.6, "~v"))),
                          (13, 0.5, ((D5, 2.0, "^~"), (BB4, 0.8, ""), (A4_, 0.8, ""), (G4, 2.2, "~v"))),
                          (18, 0.0, ((G4, 0.9, "^"), (A4_, 3.4, "~v")))):
        page.put(at(bar, b), flute(rng, notes, 0.8), 0.28, 0.62, 0.9)
    for bar, b, note, force in ((4, 0, G4, 0.5), (4, 1, D4, 0.4), (6, 1, BB4, 0.45), (9, 0, A4_, 0.5), (9, 1, G4, 0.4), (12, 2, EB4, 0.45), (16, 2, D4, 0.45), (19, 1, D5, 0.4)):
        page.put(at(bar, b), zither(rng, note, 3.0, force), 0.42, 0.70, 0.6)
    drone(rng, page, at(5, 0), ((D2, 9.0), (G2, 6.0)), 0.15, 2.0, 2.6)
    drone(rng, page, at(14, 0), ((A2, 5.0), (EB2, 4.0), (D2, 8.0)), 0.15, 2.0, 2.6)
    return page.mixed()


@recipe("MusBannerNight")        # evening and mist: he goes on, and everything that he hears is a single thing
def mus_banner_night(rng):
    seconds = 70.0
    page = Page(rng, seconds, 2.6)
    for start, notes in ((0.3, ((D2, 10), (G2, 6))), (20.5, ((EB2, 6), (D2, 9))), (39.5, ((BB2, 5), (A2, 9))), (57.0, ((D2, 11),))):
        drone(rng, page, start, notes, 0.19, 3.0, 3.6)
    for when, note, force, bend in ((2.0, A3, 0.8, 0), (2.7, BB3, 0.5, 0), (8.6, G3, 0.7, 1), (15.8, D4, 0.7, 0), (17.3, A3, 0.45, 0), (23.4, EB4, 0.7, 1), (30.9, D4, 0.6, 0),
                                    (31.6, BB3, 0.5, 0), (37.8, A3, 0.75, 0), (44.6, G4, 0.55, 1), (51.0, D4, 0.7, 0), (52.2, EB4, 0.5, 0), (59.6, A3, 0.75, 0), (66.0, G3, 0.5, 1)):
        page.put(when + rng.uniform(0, 0.03), zither(rng, note, 4.4, force, bend), 0.50, 0.32 + 0.36 * rng.uniform(), 0.8)
    for when, note, force in ((5.4, D3, 0.7), (12.2, G2, 0.8), (27.4, D3, 0.65), (34.7, BB2, 0.8), (48.0, A2, 0.8), (62.9, D3, 0.6)):
        page.put(when, lute(rng, note, 3.4, force), 0.45, 0.45, 0.7)
    for when, notes in ((18.6, ((D4, 1.6, "^"), (G4, 2.4, "~"), (EB4, 0.7, ""), (D4, 2.4, "v"))), (41.4, ((A3, 1.8, "^"), (BB3, 0.9, ""), (A3, 2.8, "~v")))):
        page.put(when, flute(rng, notes, 0.7), 0.22, 0.64, 1.2)
    return page.mixed()


@recipe("MusHigakiRuns")         # six runs. The figure starts at one ear, hurries, and breaks off at the other; then one stroke, as if somebody turned round
def mus_higaki_runs(rng):
    run = 6.4                                                # 38.4 seconds
    # No run is like another, or the ear knows the piece after nineteen seconds: notes, when he sets out, how long the first step takes, how he hurries, and the ground under him
    runs = (((D3, D3, EB3, D3, G3, A3, G3, A3, BB3, A3, D4), 0.50, 0.46, 0.87, (D2, EB2)),
            ((G3, G3, A3, G3, BB3, A3, BB3, D4, BB3, D4, EB4), 0.50, 0.46, 0.87, (G2, A2)),
            ((A3, A3, BB3, A3, G3, A3, G3, EB3, G3, EB3, D3), 0.50, 0.46, 0.87, (A2, EB2)),
            ((D4, BB3, EB4, D4, G4, EB4, D4, A3), 1.25, 0.58, 0.80, (BB2, A2)),
            ((D3, G3, D3, A3, D3, BB3, G3, A3, D4, A3, EB4, D4, G4, EB4), 0.20, 0.36, 0.91, (D2, G2)),
            ((EB4, D4, BB3, None, A3, BB3, G3, A3, EB3, G3, D3), 0.75, 0.40, 0.92, (EB2, D2)))      # in the last one he stumbles
    page = Page(rng, run * len(runs), 1.1)
    for turn, (notes, when, gap, hurries, ground) in enumerate(runs):
        start, there = turn * run, turn % 2
        for i, note in enumerate(notes):
            far_along = i / (len(notes) - 1)
            pan = 0.12 + 0.76 * (far_along if there == 0 else 1 - far_along)
            if note is not None:
                page.put(start + when, lute(rng, note, 0.5, 0.42 + 0.5 * far_along), 0.62, pan, 0.18)
            when, gap = when + gap, max(0.17, gap * hurries)
        page.put(start + when + 0.55, lute(rng, notes[-1] - 12, 1.6, 0.85), 0.62, 0.88 if there == 0 else 0.12, 0.3)      # he has turned
        drone(rng, page, start + 0.1, ((ground[0], 3.4), (ground[1], 2.4)), 0.26, 1.6, 0.9)
        if turn in (2, 5):                                   # behind the third run he has to get his breath back, and somebody else has a word
            page.put(start + when + 0.9, flute(rng, ((A4_, 0.8, "^"), (G4, 0.5, ""), (A4_ if turn == 2 else D4, 1.1, "~v")), 0.7), 0.22, 0.5, 0.5)
    return page.mixed()


@recipe("MusHigakiCarries")      # four plantings: each time the low string stands one step higher, and one more voice has got up
def mus_higaki_carries(rng):
    part, parts = 12.0, 4                                    # 48 seconds
    page = Page(rng, part * parts, 1.5)
    steps = ((D2, D3), (EB2, EB3), (G2, G3), (A2, A3))
    answers = ((A3, BB3, A3), (BB3, A3, G3), (D4, BB3, D4), (EB4, D4, BB3))
    for turn, (low, high) in enumerate(steps):
        start = turn * part
        drone(rng, page, start, ((low, 8.0), (low if turn < 3 else BB2, 4.4)), 0.28 + 0.03 * turn, 1.0, 1.0)
        # The first lute strikes every third of a second and a half, the second a little slower: they meet once in each part, where the pole goes in.
        for i in range(8):
            page.put(start + 0.02 + 1.47 * i, lute(rng, high - 12 if i % 4 == 0 and i else high, 1.1, 0.95 if i == 0 else 0.55), 0.66, 0.30, 0.22)
        for i in range(6):
            page.put(start + 0.03 + 1.93 * i, lute(rng, answers[turn][i % 3], 0.9, 0.8 if i == 0 else 0.45), 0.56, 0.72, 0.22)
        for voice in range(turn):                            # one man more
            page.put(start + 5.2 + 0.9 * voice, zither(rng, (G4, A4_, BB4)[voice], 2.4, 0.5, 1 if voice == 1 else 0), 0.46, 0.40 + 0.15 * voice, 0.5)
        if turn % 2 == 1:
            page.put(start + 7.0, flute(rng, ((D5, 1.1, "^"), (EB5, 0.5, ""), (D5, 0.6, ""), (BB4 if turn == 1 else A4_, 1.7, "~v")), 0.85), 0.26, 0.6, 0.6)
    return page.mixed()


@recipe("MusHigakiAlone")        # the men sit. One string, and seven strokes in forty-four seconds
def mus_higaki_alone(rng):
    seconds = 44.0
    page = Page(rng, seconds, 2.2)
    for start, notes in ((0.2, ((D2, 16.0),)), (13.6, ((EB2, 7.0), (D2, 10.0))), (28.2, ((A2, 6.0), (D2, 11.2)))):
        drone(rng, page, start, notes, 0.34, 3.4, 3.8)
    for when, note, force in ((3.6, D3, 0.6), (13.1, A2, 0.55), (26.2, D3, 0.5), (39.4, G2, 0.55)):
        page.put(when, lute(rng, note, 3.6, force), 0.27, 0.40, 0.7)
    for when, note, bend in ((9.0, A3, 0), (21.6, BB3, 1), (34.3, D4, 0)):
        page.put(when, zither(rng, note, 4.0, 0.5, bend), 0.22, 0.64, 0.9)
    return page.mixed()
