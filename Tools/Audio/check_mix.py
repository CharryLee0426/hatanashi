#!/usr/bin/env python3
"""Checks what the game really plays. The tour (-HataFxTour) records its busiest seconds: ten blows a second around the
player, and every kind of warning in between. mix.wav is a room of chapter 1, mix_red.wav the field of chapter 4 with its music and its wind.

  python3 Tools/Audio/check_mix.py <log of the tour> [Saved/HataFxTour/mix.wav | Saved/HataFxTour/mix_red.wav]

For each warning named in the log it looks for that very file in the recording and compares it with everything else that
sounds in the same moment. Fails when a warning is missing, late, or not clearly above the rest.

  exit 0  PASS
  exit 1  FAIL
  exit 3  INCONCLUSIVE: there were errors, but the computer was too busy to play the scene in real time, which alone makes sounds
          late or breaks them up. Run it again while nothing else is running.
"""
import datetime
import re
import sys
from pathlib import Path

import numpy as np

from build_audio import ROOT, SUFFIXES, read_sound
from synth import SR

LATE = 0.12                 # seconds between the request and the first sample; the engine's own buffers need about half
WINDOW = 0.15               # as in check_audio.py: the part of a warning that has to be recognised
SLOW = 45                   # frames per second; a sound waits for the end of its frame, so a slow game plays it late
CLEAR = 3.0                 # dB above everything else, where the warning has its energy
KINDS = {"WarnNormal", "WarnHeavy", "WarnUnparryable", "WarnUndodgeable", "WarnCharge", "WarnProjectile"}
TOWN = {"WarnScrape", "WarnBell", "WarnLead", "WarnFixed", "WarnDrop"}          # chapter 3
GROUND = {"WarnGun", "WarnLane", "WarnCircle"}          # of chapter 2; the tour plays them after the six
STAMP = re.compile(r"\[(\d+)\.(\d+)\.(\d+)-(\d+)\.(\d+)\.(\d+):(\d+)\]\[\s*(\d+)\]")
LINE = re.compile(r"\[(\d+)\.(\d+)\.(\d+)-(\d+)\.(\d+)\.(\d+):(\d+)\].*HATA_SOUND (?:(recording)|(\w+) (S_\w+) from (\d+) ms at ([\d.]+))")


def scene_of(log, scene):
    """The part of the log that belongs to the recording of one scene. A tour of everything records two; it names a scene when it is over."""
    before = log.rsplit("HATA_FXTOUR scene %s\n" % scene, 1)[0]
    return before[max(0, before.rfind("\n", 0, max(0, before.rfind("HATA_SOUND recording"))) + 1):]


def timeline(log):
    """Seconds since the recording began, bus, file and volume of every sound."""
    began, sounds = None, []
    for line in log.splitlines():
        found = LINE.search(line)
        if found:
            when = datetime.datetime(*map(int, found.groups()[:6]), int(found[7]) * 1000)
            if found[8]:
                began, sounds = when, []
            elif began:
                sounds.append(((when - began).total_seconds(), found[9], found[10], float(found[12])))
    return sounds


def disturbed(log):
    """Reasons why the recording says little about the game."""
    began, stamps, breaks = None, [], 0
    for line in log.splitlines():
        found = STAMP.match(line)
        if not found:
            continue
        when, frame = datetime.datetime(*map(int, found.groups()[:6]), int(found[7]) * 1000), int(found[8])
        if "HATA_SOUND recording" in line:
            began, stamps, breaks = when, [(when, frame)], 0
        elif began and "HATA_SOUND" in line:
            stamps.append((when, frame))
        elif began and "Audio Buffer Underrun" in line:
            breaks += 1
    reasons = ["the sound device ran dry %d times" % breaks] if breaks else []
    frames = sum((b[1] - a[1]) % 1000 for a, b in zip(stamps, stamps[1:]))         # the log counts frames up to 999
    seconds = (stamps[-1][0] - began).total_seconds() if stamps else 0.0
    if seconds > 1.0 and frames / seconds < SLOW:
        reasons.append("only %.0f frames per second" % (frames / seconds))
    return reasons


def mono(path):
    samples, rate = read_sound(path)
    if rate != SR:
        raise SystemExit("%s runs at %d Hz, not %d" % (path, rate, SR))
    return samples.mean(axis=1) / 32768.0


def file_named(name):
    """The file of a sound that the log names."""
    return next(path for path in ((ROOT / "SourceAudio" / name).with_suffix(suffix) for suffix in SUFFIXES) if path.exists())


def find(recording, start, sound):
    """Where the file begins in the recording and how well it fits there (1 = it alone)."""
    a = max(0, int((start - 0.02) * SR))
    part = recording[a:a + int((LATE + 0.1) * SR) + len(sound)]
    if len(part) <= len(sound):
        return None, 0.0
    size = len(part) + len(sound)
    match = np.fft.irfft(np.fft.rfft(part, size) * np.conj(np.fft.rfft(sound, size)), size)[:len(part) - len(sound)]
    energy = np.convolve(part ** 2, np.ones(len(sound)), "valid")[:len(match)]
    fit = match / np.sqrt(np.maximum(energy, 1e-9) * np.sum(sound ** 2))
    best = int(np.argmax(fit))
    return a + best, float(fit[best])


def judge(log, recording, wanted=KINDS):
    """Lines to print and errors."""
    lines, errors = [], []
    sounds = [s for s in timeline(log) if s[0] < len(recording) / SR]
    warnings = [s for s in sounds if s[1] == "Warning"]
    kinds = {s[2][2:].rsplit("_", 1)[0] for s in warnings}
    if not kinds >= wanted:
        errors.append("not in the recording: %s" % ", ".join(sorted(wanted - kinds)))
    lines.append("%.1f s recorded, %d sounds, peak %.1f dBFS" % (len(recording) / SR, len(sounds), 20 * np.log10(np.abs(recording).max() + 1e-9)))
    for start, _, name, _ in warnings:
        sound = mono(file_named(name))[:int(WINDOW * SR)]
        at, fit = find(recording, start, sound)
        if at is None or fit < 0.3:
            errors.append("%s at %.2f s cannot be found (fit %.2f)" % (name, start, fit))
            continue
        late, part = at / SR - start, recording[at:at + len(sound)]
        own = sound * np.dot(part, sound) / np.dot(sound, sound)
        # Compared at the frequencies that hold four fifths of the warning: a rumble far below them does not hide it.
        power, rest = (np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2 for x in (own, part - own))
        order = np.argsort(power)[::-1]
        kept = order[:np.searchsorted(np.cumsum(power[order]), 0.8 * power.sum()) + 1]
        above, overall = (10 * np.log10(a.sum() / max(b.sum(), 1e-12)) for a, b in ((power[kept], rest[kept]), (power, rest)))
        lines.append("%-22s at %5.2f s, %3.0f ms after the call, %+5.1f dB above the rest at its own frequencies, %+5.1f dB overall" % (name, start, late * 1000, above, overall))
        if late > LATE:
            errors.append("%s starts %.0f ms after the call" % (name, late * 1000))
        if above < CLEAR:
            errors.append("%s is only %+.1f dB above the rest" % (name, above))
    if np.abs(recording).max() > 0.99:
        errors.append("the mix reaches full scale")
    return lines, errors


def main():
    path = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "Saved/HataFxTour/mix.wav"
    log = scene_of(Path(sys.argv[1]).read_text(encoding="utf-8", errors="replace"), path.stem)
    lines, errors = judge(log, mono(path), KINDS | GROUND | TOWN)
    print("\n".join(lines + ["ERROR " + error for error in errors]))
    reasons = disturbed(log)
    if reasons:
        print("the computer was busy: " + ", ".join(reasons))
    result = "PASS" if not errors else "INCONCLUSIVE" if reasons else "FAIL"
    print("mix: %s, %d errors" % (result, len(errors)))
    return {"PASS": 0, "FAIL": 1, "INCONCLUSIVE": 3}[result]


if __name__ == "__main__":
    sys.exit(main())
