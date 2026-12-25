"""The music of chapter 3. Instruments and rules are those of music.py: no drum, no clapper, no whistle, nothing that hisses.
This chapter adds three more: no small bell, no cord that creaks, and nothing above the bare low string while the twin who is
left shows the sign of her next blade.

The three pieces of the twins lie on their score, tick for tick (DESIGN.md 4.2, BossTwins.cpp). Saku is the lute, Nozomi the
zither: whoever strikes on a blade is the one it belongs to. In the last piece there is only the lute, and where the zither
would have answered there is nothing. The engine begins each piece with the first blade of its phase and brings it back when the
two drift apart, as it does with the piece for the guns.

What the score does not promise the music does not mark: the blow that fills the empty beat (tick 55 of a string) and the open
hand that comes instead of a blade have only their own signs.
"""
import numpy as np

from music import A2, A3, A4_, BB2, BB3, BB4, D2, D3, D4, D5, EB2, EB3, EB4, G2, G3, G4, Page, flute, low_string, lute, zither
from recipes import recipe
from synth import SR, curve, samples

TICK = 1 / 60
BEAT = dict(even=45, short=30, long=60, rest=90)             # ticks; check_audio.py compares them with the data of the boss


def string_of(*gaps):
    """The ticks of the blades of one string."""
    out = [0]
    for gap in gaps:
        out.append(out[-1] + BEAT[gap])
    return out


EVEN = string_of("even", "even")                             # 0 45 90, then a rest
LONG = string_of("even", "short", "long")                    # 0 45 75 135, then a rest
EVEN_TICKS, LONG_TICKS = EVEN[-1] + BEAT["rest"], LONG[-1] + BEAT["rest"]
ROUND_TICKS = 3 * LONG_TICKS + BEAT["rest"]                  # two strings, one blow of both of them, one string
EMPTY = [0, 2 * BEAT["even"]]                                # 0 -- 90: she leaves out the middle one
EMPTY_TICKS = EMPTY[-1] + BEAT["rest"]

# (piece, ticks of its cycle, ticks of the blades in it)
SCORES = {
    "MusTwinsEven": (2 * EVEN_TICKS, [turn * EVEN_TICKS + tick for turn in range(2) for tick in EVEN]),
    "MusTwinsLong": (ROUND_TICKS, [start + tick for start in (0, LONG_TICKS, 2 * LONG_TICKS + BEAT["rest"]) for tick in LONG] + [2 * LONG_TICKS]),
    "MusTwinsEmpty": (EMPTY_TICKS, EMPTY)}
SHOWN = (26, 50)                                             # in the last piece: ticks behind each blade in which the sign of the next one is heard


def drone(rng, page, start, notes, gain, rise=1.2, fall=1.6):
    part = low_string(rng, notes, 0.7)
    page.put(start, part * curve(len(part), (0, 0), (rise, 1), (len(part) / SR - fall, 1), (len(part) / SR, 0)), gain, 0.5, 0.3)


@recipe("MusRoadDay")            # through the town by day: he walks at the side of the road. A zither like small talk, the lute his own steps under it
def mus_road_day(rng):
    beat, bars = 60 / 72, 18                                 # 18 bars of four beats: 60 seconds
    page = Page(rng, beat * 4 * bars, 1.5)
    at = lambda bar, b: (4 * bar + b) * beat + rng.uniform(0, 0.012)
    talk = {"a": ((0, D4, 0.8), (0.5, G4, 0.45), (1, A4_, 0.6), (2.5, BB4, 0.5), (3, A4_, 0.45)),
            "b": ((0, G4, 0.75), (1, EB4, 0.5), (1.5, D4, 0.45), (3, A3, 0.5)),
            "c": ((0.5, BB3, 0.6), (1, D4, 0.7), (2, EB4, 0.5), (2.5, D4, 0.4)),
            "d": ((0, A4_, 0.8), (0.08, D5, 0.7), (2, BB4, 0.5), (2.75, A4_, 0.4), (3.5, G4, 0.4)),
            "-": ()}
    for bar, name in enumerate("abca-dbcabd-cadb--"):
        for b, note, force in talk[name]:
            page.put(at(bar, b), zither(rng, note, 2.4, force, 1 if (name, b) == ("c", 2) else 0), 0.50, 0.62, 0.35)
    for bar, notes in enumerate((D3, None, G2, None, D3, A2, None, BB2, D3, None, A2, None, G2, D3, None, A2, D2, None)):
        if notes is not None:
            page.put(at(bar, 0), lute(rng, notes, 2.4, 0.8), 0.52, 0.38, 0.3)
            page.put(at(bar, 2), lute(rng, notes + 7, 1.8, 0.35), 0.45, 0.38, 0.3)
    for bar, b, notes in ((4, 0, ((A4_, 1.4, "^"), (G4, 0.6, ""), (EB4, 0.7, ""), (D4, 1.9, "~v"))), (11, 0, ((D5, 1.6, "^~"), (BB4, 0.6, ""), (A4_, 2.0, "~v"))),
                          (16, 0, ((G4, 1.0, "^"), (A4_, 0.7, ""), (D4, 2.6, "~v")))):
        page.put(at(bar, b), flute(rng, notes, 0.7), 0.24, 0.3, 0.7)
    drone(rng, page, at(6, 0), ((D2, 6.6), (G2, 6.6)), 0.12)
    drone(rng, page, at(13, 0), ((A2, 6.6), (D2, 6.0)), 0.12)
    return page.mixed()


@recipe("MusRoadNight")          # the same road without its people: single strokes with long waits, the string underneath, a flute that asks and is not answered
def mus_road_night(rng):
    seconds = 64.0
    page = Page(rng, seconds, 2.2)
    for start, notes in ((0.5, ((D2, 9), (EB2, 5))), (17.0, ((G2, 7), (D2, 8))), (35.0, ((A2, 6), (BB2, 4), (A2, 6))), (53.0, ((D2, 10),))):
        drone(rng, page, start, notes, 0.20, 2.4, 3.0)
    for when, note, force in ((0.8, D3, 0.9), (4.6, A3, 0.45), (5.4, BB3, 0.55), (11.0, G2, 0.9), (13.6, D3, 0.4), (19.4, EB3, 0.8), (20.2, D3, 0.5), (26.6, A2, 0.95), (29.5, G3, 0.45),
                              (34.8, D3, 0.9), (37.9, A3, 0.5), (38.4, G3, 0.45), (44.0, BB2, 0.9), (50.4, A2, 0.7), (54.2, D3, 0.9), (54.3, A3, 0.5), (59.9, EB3, 0.45)):
        page.put(when + rng.uniform(0, 0.02), lute(rng, note, 3.2, force), 0.55, 0.42, 0.6)
    for when, note, force, bend in ((8.2, D4, 0.6, 1), (16.4, A3, 0.5, 0), (23.4, G4, 0.55, 0), (24.0, EB4, 0.5, 1), (32.0, D4, 0.5, 0), (41.2, BB3, 0.6, 1), (47.6, D4, 0.5, 0), (57.0, G4, 0.45, 1)):
        page.put(when, zither(rng, note, 3.6, force, bend), 0.42, 0.68, 0.7)
    for when, notes in ((14.0, ((A4_, 1.5, "^"), (BB4, 0.8, ""), (A4_, 2.2, "~v"))), (39.8, ((G4, 1.1, "^"), (EB4, 0.8, ""), (D4, 2.6, "~v")))):
        page.put(when, flute(rng, notes, 0.7), 0.20, 0.3, 1.0)
    return page.mixed()


def blades(page, rng, start, ticks, first, notes, force=1.0, gain=0.9):
    """One stroke on every blade. `first`: 0 = the lute (Saku) has the first of them, then they take turns. A hand stops the string
    before the next one, so that every blade begins in the clear."""
    for i, (tick, note) in enumerate(zip(ticks, notes)):
        when, rings = (start + tick) * TICK, 0.95 if tick == ticks[-1] else (ticks[i + 1] - tick) * TICK - 0.02
        stopped = curve(samples(rings), (0, 1), (rings - 0.12, 0.8), (rings, 0))
        if (first + i) % 2 == 0:
            page.put(when, lute(rng, note, rings, force) * stopped, 1.15 * gain, 0.36, 0.2)
        else:
            page.put(when, zither(rng, note + 12, rings, 1.05 * force) * stopped, 1.25 * gain, 0.66, 0.2)


@recipe("MusTwinsEven")          # the first quarter: 0 45 90 and a rest, and the other one begins the next string. Eight strings, 24 seconds
def mus_twins_even(rng):
    turns = 8
    page = Page(rng, turns * EVEN_TICKS * TICK, 1.2)
    figures = ((D3, G3, A3), (A3, G3, D3), (D3, G3, BB3), (BB3, A3, EB3), (D3, A3, G3), (G3, EB3, D3), (EB3, G3, BB3), (A3, EB3, D3))
    under = (D2, D2, G2, EB2, D2, G2, EB2, D2)
    for turn in range(turns):
        start = turn * EVEN_TICKS
        blades(page, rng, start, EVEN, turn % 2, figures[turn])
        for i, tick in enumerate(EVEN):                                      # half a beat behind the first two, the other string answers so softly that it only keeps the step
            if i < 2:
                page.put((start + tick + 22.5) * TICK, lute(rng, under[turn] + 12, 0.35, 0.3), 0.4, 0.5, 0.15)
        drone(rng, page, start * TICK, ((under[turn], EVEN_TICKS * TICK),), 0.30, 0.3, 1.2)
        for i in range(3):                                                   # in the rest: three light notes that walk to the next string
            page.put((start + EVEN[-1] + 22.5 * (i + 1)) * TICK, zither(rng, (D4, EB4, G4)[i] if turn % 2 == 0 else (G4, EB4, D4)[i], 0.6, 0.35), 0.5, 0.55, 0.3)
    return page.mixed()


@recipe("MusTwinsLong")          # the full moon: long, short, very long. Two rounds of 765 ticks, for with thirteen blades in a round the first one changes hands
def mus_twins_long(rng):
    page = Page(rng, 2 * ROUND_TICKS * TICK, 1.3)
    figures = (((D3, A3, BB3, A3), (G3, EB3, D3, A3), (D3, G3, A3, EB3)), ((A3, G3, EB3, D3), (BB3, A3, G3, D3), (EB3, G3, BB3, D3)))
    for turn in range(2):
        start, hand = turn * ROUND_TICKS, turn % 2
        for part, at in enumerate((0, LONG_TICKS, 2 * LONG_TICKS + BEAT["rest"])):
            blades(page, rng, start + at, LONG, hand, figures[turn][part])
            hand ^= (len(LONG) + (part == 1)) % 2                             # behind the second string stands the blow of both
            low = (D2, G2, EB2)[part]
            drone(rng, page, (start + at) * TICK, ((low, LONG_TICKS * TICK),), 0.30, 0.3, 1.3)
            # Between the third blade and the fourth the time is twice as long as before. Two soft steps say how long.
            for i in (1, 2):
                page.put((start + at + LONG[2] + BEAT["long"] * i / 3) * TICK, lute(rng, low + 12, 0.35, 0.28), 0.4, 0.5, 0.15)
        alone = (start + 2 * LONG_TICKS) * TICK
        for i, note in enumerate((D2, A2, D3) if turn == 0 else (D3, A2, D2)):
            if turn == 0:                                                     # both of them at once: both instruments, three strings each
                page.put(alone + 0.012 * i, lute(rng, note, 1.2, 1.0), 0.75, 0.36, 0.3)
                page.put(alone + 0.012 * i, zither(rng, note + 24, 1.3, 0.9), 0.6, 0.66, 0.3)
            else:                                                             # the sweep along the water: one of them, over the strings from the top down
                page.put(alone + 0.030 * i, zither(rng, note + 12, 1.3, 1.0), 0.8, 0.66, 0.3)
    return page.mixed()


@recipe("MusTwinsEmpty")         # the new moon: one lute. 0 and 90, and in between only the bare low string. Six strings, 18 seconds
def mus_twins_empty(rng):
    turns = 6
    page = Page(rng, turns * EMPTY_TICKS * TICK, 0.55)                        # a small room: the echo of a stroke has to be gone when the sign comes
    figures = ((D3, A2), (G2, D3), (D3, BB2), (EB3, D3), (D3, A2), (G2, D2))
    for turn in range(turns):
        for tick, note in zip(EMPTY, figures[turn]):
            stroke = lute(rng, note, 0.42, 1.0)
            page.put((turn * EMPTY_TICKS + tick) * TICK, stroke * curve(len(stroke), (0, 1), (0.22, 0.6), (0.40, 0), (0.42, 0)), 1.0, 0.42, 0.12)
    bare = low_string(rng, ((D2, 6), (EB2, 3), (D2, 9)), 0.8)
    bare *= 0.7 + 0.3 * np.cos(2 * np.pi * np.arange(len(bare)) / samples(EMPTY[1] * TICK))      # it breathes with the beat: fullest on the blade
    edge = samples(0.08)
    bare[:edge] *= np.linspace(0, 1, edge)
    bare[-edge:] *= np.linspace(1, 0, edge)
    page.put(0, bare, 0.34, 0.5, 0.15)
    return page.mixed()
