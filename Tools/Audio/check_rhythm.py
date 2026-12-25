#!/usr/bin/env python3
"""Checks the rhythm that the game really plays in the fight with Gensai: three rows of guns, one after another, recorded in
real time by the tour (-HataFxTour=rhythm), or nine that follow each other as in his second phase (-HataFxTour=threefold).

  python3 Tools/Audio/check_rhythm.py <log of the tour> [Saved/HataFxTour/rhythm.wav | Saved/HataFxTour/threefold.wav]

The name of the recording says which of the two it is. It looks for the warning of every row, every call and the music in the recording, to the sample, and compares their distances
with the round of the guns. The rules themselves are exact (Hata.Fx.Calls); here a frame and a buffer of the sound card come
on top. The volleys are noise under music and are not measured.

  exit 0  PASS
  exit 1  FAIL
  exit 3  INCONCLUSIVE: there were errors, but the computer was too busy to play the scene in real time
"""
import datetime
import json
import sys
from pathlib import Path

import numpy as np

from build_audio import ROOT
from check_mix import LINE, disturbed, file_named, mono, scene_of
from synth import SR

TICK = 1 / 60
SLACK = TICK + 1024 / SR            # a sound begins with the frame of its tick and with the next buffer of the sound card
ROOM = 0.10                         # seconds after the request in which a sound has to begin
FIT = 5.0                           # how far the best place stands above all others, in standard deviations; a file that is not there reaches 4 to 5
CALL_FIT = 8.0                      # the same for a call, where the best of many pitches counts: one of another row reaches 5.8, one that is there 11 and more
PITCHES = np.arange(0.965, 1.0351, 0.0025)      # the mixer plays every call a little higher or lower
ROWS = ("Low", "Mid", "High")
VOLLEYS = {"rhythm": 3, "threefold": 9}         # scene of the tour: rows that fire in it


def heard(log):
    """(seconds since the recording began, name of the file or cue, milliseconds left out) of everything the game asked for."""
    began, out = None, []
    for line in log.splitlines():
        found = LINE.search(line)
        if found:
            when = datetime.datetime(*map(int, found.groups()[:6]), int(found[7]) * 1000)
            if found[8]:
                began, out = when, []
            elif began:
                out.append(((when - began).total_seconds(), found[10], int(found[11])))
    return out


def find(recording, start, sound, room=ROOM):
    """Where the file begins in the recording, looked for from just before `start`, and how clearly.

    Music, volleys and calls lie on top of each other here. So every frequency first gets the weight that the rest of the
    recording leaves it: a call counts where the music is quiet, and the other way round."""
    a = max(0, int((start - 0.02) * SR))
    part = recording[a:a + int(room * SR) + len(sound)]
    if len(part) <= len(sound):
        return None, 0.0
    size = 2 * len(part)
    heard, wanted = np.fft.rfft(part, size), np.fft.rfft(sound, size)
    width = max(3, size // 2000)
    power = np.convolve(np.abs(heard) ** 2, np.ones(width) / width, "same")
    match = np.fft.irfft(heard * np.conj(wanted) / (power + 1e-6 * power.max()), size)[:len(part) - len(sound)]
    best = int(np.argmax(match))
    return a + best, float((match[best] - match.mean()) / match.std())


def origin(recording, asked, sound, skip, seconds=0.5):
    """Second of the recording at which the file would have begun, and how clearly it was found."""
    first = int(skip / 1000 * SR)
    at, fit = find(recording, asked, sound[first:first + int(seconds * SR)])
    return (None if at is None else (at - first) / SR), fit


def call_origin(recording, asked, sound, skip):
    """The same for a call, whose pitch and length the game varies."""
    bent = lambda pitch: np.interp(np.arange(0, len(sound) - 1, pitch), np.arange(len(sound)), sound)
    return max((origin(recording, asked, bent(pitch), skip / pitch) for pitch in PITCHES), key=lambda one: one[1])


def judge(log, recording, events, sounds, scene="rhythm"):
    """Lines to print and errors. sounds: name of a file -> its samples."""
    lines, errors = [], []
    calls, beat = events["calls"], events["beatMusic"]
    asked = [one for one in heard(log) if one[0] < len(recording) / SR]
    numbers = {calls[row][i]: (row, i) for row in ROWS for i in range(3)}

    def place(name, when, skip):
        call = name[2:].rsplit("_", 1)[0] in numbers
        at, fit = (call_origin if call else origin)(recording, when, sounds(name), skip)
        if at is None or fit < (CALL_FIT if call else FIT):
            errors.append("%s at %.2f s cannot be found (fit %.2f)" % (name, when, fit))
            return None
        return at

    first = beat["roundTicks"] - 3 * calls["everyTicks"]                  # from the lines on the ground to the first call
    lit, rows, volleys = [], [], VOLLEYS[scene]
    for when, name, skip in asked:
        cue = name[2:].rsplit("_", 1)[0]
        if cue == events["lane"]["warn"]:
            at = place(name, when, skip)
            lit.append({"when": when, "line": at, "last": at, "row": None})
        elif cue in numbers:
            row, number = numbers[cue]
            at, wanted = place(name, when, skip), first if number == 0 else calls["everyTicks"]
            # In the second phase the next row is lit before this one calls: the first call belongs to the oldest row that has not
            # called, the others to the latest row with this voice.
            if number == 0:
                rows.append(row)
                own = next((one for one in lit if one["row"] is None), None)
            else:
                own = next((one for one in reversed(lit) if one["row"] == row), None)
            if own is None:
                errors.append("%s belongs to no row" % name)
                continue
            own["row"] = row
            if at is not None and own["last"] is not None:
                off = (at - own["last"]) / TICK - wanted
                lines.append("%-15s %6.2f ticks after the %s, %+.2f" % (name, off + wanted, "lines" if number == 0 else "call before", off))
                if abs(off) * TICK > SLACK:
                    errors.append("%s comes %+.1f ticks off its beat" % (name, off))
            own["last"] = at
    if rows != list(ROWS) * (volleys // 3):
        errors.append("the rows called %s, not low, middle, high" % (", ".join(rows) or "nothing"))

    tune = beat.get("tour")
    if len(lit) != volleys:
        errors.append("%d lanes were lit, not %d" % (len(lit), volleys))
    if tune and "Music %s " % tune not in log:
        errors.append("the music never began")
    elif tune:
        piece, long = sounds("S_%s_01" % tune), 1.2 if scene == "rhythm" else 4.0            # under other rows there is no quiet second: look at more of it
        for number, (when, line) in enumerate((one["when"], one["line"]) for one in lit[::volleys // 3]):           # every third row begins a round
            # The second after the row lights its matches holds the first strokes of the round and hardly anything else.
            begin = int(number * beat["roundTicks"] * TICK * SR) + int(0.3 * SR)
            at, fit = find(recording, when + 0.3 - 0.08, piece[begin:begin + int(long * SR)], 0.35)
            if at is None or fit < FIT:
                errors.append("the music cannot be found in round %d (fit %.2f)" % (number + 1, fit))
            elif line is not None:
                off = (at / SR - 0.3 - line) / TICK
                lines.append("round %d: the music is %+.2f ticks from the lane" % (number + 1, off))
                if abs(off) > beat["driftTicks"] + SLACK / TICK:
                    errors.append("the music is %+.1f ticks off the guns in round %d" % (off, number + 1))
    return lines, errors


def main():
    path = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "Saved/HataFxTour/rhythm.wav"
    scene = path.stem if path.stem in VOLLEYS else "rhythm"
    log, recording = scene_of(Path(sys.argv[1]).read_text(encoding="utf-8", errors="replace"), scene), mono(path)
    events = json.loads((ROOT / "Content/Data/audio/events.json").read_text(encoding="utf-8"))
    lines, errors = judge(log, recording, events, lambda name: mono(file_named(name)), scene)
    print("\n".join(lines + ["ERROR " + error for error in errors]))
    reasons = disturbed(log)
    if reasons:
        print("the computer was busy: " + ", ".join(reasons))
    result = "PASS" if not errors else "INCONCLUSIVE" if reasons else "FAIL"
    print("%s: %s, %d errors" % (scene, result, len(errors)))
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 3}[result]


if __name__ == "__main__":
    sys.exit(main())
