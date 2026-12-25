#!/usr/bin/env python3
"""Measures every sound in SourceAudio/ and fails when one breaks the rules in Docs/AUDIO.md.

  python3 Tools/Audio/check_audio.py            run every check
  python3 Tools/Audio/check_audio.py --table    also print the measured tables for the document

Needs numpy, and ffmpeg for loudness and true peak. Nobody has listened to these files: a pass says that the numbers
hold, not that anything sounds good.
"""
import argparse
import csv
import hashlib
import itertools
import json
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

from build_audio import ROOM_TABLES, ROOT, RUNTIME, SUFFIXES, file_names, file_of, load_events, read_sound, rooms_in_data, runtime_text
import music                      # behind build_audio, which reads the recipes first: they and the music import each other
import music_ch3
from synth import SR, band, clock, highpass, k_weight, loudness, samples, tilt

MAX_TOTAL_BYTES = 100_000_000
TICK = 1 / 60
IDENTIFY = 0.1              # seconds: a player must be able to tell the kinds apart from this much sound
MASKED_WINDOW = 0.15
CLICK = 2.5                 # times sharper than its surroundings; the delivered files stay below 2.1
DIP = 12.0                  # dB; the gusts of the wind loop reach 10
BANDS = np.geomspace(100, 12000, 24)
STRUCK = 0.015              # seconds until a struck sound is at its height; a swelling one needs longer
LOUDEST = 0.1               # seconds; about as long as the ear needs to judge how loud something is
SHOWN_SHARE = 0.85          # share of the sign of a blade that has to stand out from the music of the twins, without any ducking
COUNTED = 0.6               # share of a call that has to be heard while the next row aims or fires
ABOVE = 6.0                 # dB between every warning and every other sound that plays while it does
DRUM_APART = 8.0            # dB between the beat of the drummer and the warning of a heavy blow, which is a drum as well; two warnings are 6 apart
TELEGRAPHS = ("Normal", "Heavy", "Unparryable", "Undodgeable", "Charge", "Projectile")        # Telegraph in Combat.h
GROUND = ("Gun", "Lane", "Circle")      # what a weapon or the ground says by itself; rules "gun", "lane" and "circle" of the map
SIGNS = {"Scrape": "ambusher_scrape", "Bell": "twin_bell", "Lead": "twin_lead", "Fixed": "grappler_fixed", "Drop": "duelist_drop"}     # what a body gives away; the state that plays it
KINDS = TELEGRAPHS + GROUND + tuple(SIGNS)
ROWS = ("Low", "Mid", "High")


# ---- measurements ----

def envelope(x, seconds):
    size = samples(seconds)
    return np.sqrt(np.maximum(np.convolve(x ** 2, np.full(size, 1 / size), "same"), 1e-16))


def onset(x):
    """Seconds until the sound first comes within 20 dB of its loudest moment."""
    level = envelope(x, 0.001)
    return int(np.argmax(level > 0.1 * level.max())) / SR


def ending(x):
    """Seconds until the sound has fallen 30 dB below its loudest moment for good."""
    level = envelope(x, 0.005)
    return (len(x) - int(np.argmax(level[::-1] > 10 ** -1.5 * level.max()))) / SR


def loudest(x):
    return int(np.argmax(envelope(x, 0.02))) / SR


def centroid(x):
    power = np.abs(np.fft.rfft(x)) ** 2
    return float(np.sum(np.fft.rfftfreq(len(x), 1 / SR) * power) / np.sum(power))


def strikes(x, window=0.005):
    """Seconds at which something is struck: the level has to drop by 18 dB before the next one counts."""
    level, found, ready = 20 * np.log10(envelope(x, window) / envelope(x, window).max()), [], True
    for i, value in enumerate(level[::48]):
        if ready and value > -10:
            ready = False
            found.append(i * 48 / SR)
        elif value < -18:
            ready = True
    return found


def beats(x, window=0.005):
    return len(strikes(x, window))


def rise(x):
    """Seconds from the start of a sound to where it is nearly at its height (2 dB below its loudest moment)."""
    level = envelope(x, 0.02)
    return max(0.0, int(np.argmax(level > 0.8 * level.max())) / SR - 0.01)


def ripples(x):
    """How often a sound trembles by 3 dB or more while it lasts: none for a steady one, a dozen for a growl."""
    level = envelope(x, 0.004)[::48]
    level = 20 * np.log10(level[level > 0.05 * level.max()] / level.max())
    count, high, low, falling = 0, level[0], level[0], False
    for value in level:
        if falling:
            low = min(low, value)
            if value > low + 3:
                count, falling, high = count + 1, False, value
        else:
            high = max(high, value)
            if value < high - 3:
                falling, low = True, value
    return count


def pitch(x):
    """The note of a voice in Hz, from how the sound repeats itself in its loudest 60 ms."""
    size, at = samples(0.06), samples(loudest(x))
    part = x[max(0, at - size // 2):][:size]
    part = tilt(part * np.hanning(len(part)), lambda f: 1 / np.sqrt(1 + (f / 1200) ** 4))
    match = np.fft.irfft(np.abs(np.fft.rfft(part, 2 * SR // 10)) ** 2)
    low, high = SR // 500, SR // 70
    peaks = [i for i in range(low, high) if match[i] >= match[i - 1] and match[i] > match[i + 1]]
    best = max(match[i] for i in peaks)
    return SR / next(i for i in peaks if match[i] > 0.8 * best)               # the shortest good period: two of them fit as well


def strongest(x, seconds):
    """Loudness (K-weighted) of the loudest stretch of that length, in LUFS."""
    size = samples(seconds)
    total = np.concatenate([[0.0], np.cumsum(np.pad(k_weight(np.atleast_2d(x)) ** 2, ((0, 0), (size, size))).sum(axis=0))])
    return float(-0.691 + 10 * np.log10((total[size:] - total[:-size]).max() / size + 1e-12))


def movement(x):
    """Octaves between the strongest pitch of the first and of the last 60 ms."""
    size, last = samples(0.06), samples(ending(x))
    window = np.hanning(size)
    pitches = [np.fft.rfftfreq(16384, 1 / SR)[np.argmax(np.abs(np.fft.rfft(part * window, 16384)))] for part in (x[:size], x[last - size:last])]
    return float(np.log2(pitches[1] / pitches[0]))


def click(x, loop=False):
    """Finds the sharpest bend that stands alone. Returns (how many times sharper than anything within 5 ms, its time in seconds).

    A struck sound also starts with a sharp bend, but what follows is just as rough; around a click it stays smooth."""
    near, gap, attack = 240, 12, 48                 # samples: 5 ms on either side, without the closest quarter millisecond
    room = 2 * near
    padded = np.concatenate([x[-room:], x, x[:room]]) if loop else np.pad(x, room)
    bend = np.pad(np.abs(np.diff(padded, 2)), 1)
    highest = np.lib.stride_tricks.sliding_window_view(bend, near).max(axis=1)
    at = np.arange(room if loop else room + attack, room + len(x))
    ratio = bend[at] / (np.maximum(highest[at - gap - near + 1], highest[at + gap]) + 0.002)       # 0.002 is about -54 dBFS
    worst = int(np.argmax(ratio))
    return float(ratio[worst]), (at[worst] - room) / SR


def dip(x):
    """How far the quietest 50 ms of a loop fall below its median level, in dB, and when. The end joins the start."""
    size, hop = samples(0.05), samples(0.0125)
    power = np.sum(np.atleast_2d(x) ** 2, axis=0)
    total = np.concatenate([[0], np.cumsum(np.concatenate([power, power[:size]]))])
    starts = np.arange(0, len(power), hop)
    level = 10 * np.log10((total[starts + size] - total[starts]) / size + 1e-12)
    return float(np.median(level) - level.min()), starts[int(np.argmin(level))] / SR


def direction(octaves):
    return "rising" if octaves > 0.2 else "falling" if octaves < -0.2 else "flat"


def cells(x, seconds=None):
    """Power in 24 frequency bands every 5 ms, from the first sample on."""
    size, hop = 1024, 240
    n = samples(seconds) if seconds else len(x)
    x = np.pad(x[:n], (size // 2, size + max(0, n - len(x))))
    starts = np.arange(0, n, hop)
    frames = np.abs(np.fft.rfft(x[starts[:, None] + np.arange(size)] * np.hanning(size), 4096)) ** 2
    with np.errstate(all="ignore"):         # numpy 2.0 with Apple's Accelerate raises false floating-point flags here
        power = frames @ WEIGHTS.T
    if not np.isfinite(power).all():
        raise FloatingPointError("the spectrum is not finite")
    return power


WEIGHTS = np.stack([band(np.fft.rfftfreq(4096, 1 / SR), centre, 0.35) for centre in BANDS])


def look(x, seconds):
    """What the ear gets in the first moments, without the overall level: dB per cell, 35 dB deep."""
    level = 10 * np.log10(cells(x, seconds) + 1e-12)
    return np.maximum(level - level.max(), -35.0)


def distance(a, b):
    return float(np.sqrt(np.mean((a - b) ** 2)))


def ffmpeg_levels(path, loop=False):
    """Returns (loudness in LUFS, true peak in dBTP): integrated for a loop, otherwise the loudest 400 ms.

    Silence is put around the short ones so that they fill a window; it would pull an integrated reading down."""
    room = "" if loop else "adelay=500:all=1,apad=pad_dur=0.6,"
    run = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-nostdin", "-i", str(path), "-af", room + "ebur128=peak=true",
                          "-f", "null", "-"], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, universal_newlines=True)
    text = run.stderr
    moments = [float(m) for m in re.findall(r"\bM:\s*(-?[\d.]+)", text)]
    summary = text[text.rfind("Summary:"):]
    whole, peak = re.search(r"I:\s*(-?[\d.]+) LUFS", summary), re.search(r"Peak:\s*(-?[\d.]+|-?inf) dBFS", summary)
    if run.returncode or not moments or not whole or not peak:
        raise RuntimeError("ffmpeg could not measure %s:\n%s" % (path, text[-800:]))
    return float(whole.group(1)) if loop else max(moments), float(peak.group(1))


# ---- checks: each yields one line of text per problem ----

def check_files(root, events, sounds):
    """Loads the sounds into `sounds` and checks names, format, size and licence rows."""
    folder = root / "SourceAudio"
    wanted = {file_of(root, events, cue, stem).name: cue for cue, stem in file_names(events)}
    found = {p.name for p in folder.iterdir() if p.is_file() and not p.name.startswith(".")} - {"audio_events.json"}
    for name in sorted(found - set(wanted)):
        yield "%s: no cue in audio_events.json asks for it" % name
    with open(root / "LICENSES" / "assets.csv", newline="", encoding="utf-8") as handle:
        rows = {row["path"]: row for row in csv.DictReader(handle)}
    for name, cue in wanted.items():
        if name not in found:
            yield "%s: missing" % name
            continue
        path, loop = folder / name, events["cues"][cue].get("loop", False)
        row = rows.get("SourceAudio/" + name)
        if row is None or row["sha256"] != hashlib.sha256(path.read_bytes()).hexdigest():
            yield "%s: no row with its SHA-256 in LICENSES/assets.csv" % name
        pcm, rate = read_sound(path)
        if rate != SR:
            yield "%s: %d Hz instead of %d" % (name, rate, SR)
        if pcm.shape[1] != (2 if loop else 1):
            yield "%s: %d channel(s); positional sounds are mono and loops stereo" % (name, pcm.shape[1])
            pcm = np.repeat(pcm[:, :1], 2, axis=1) if loop else pcm[:, :1]
        sounds[path.stem] = pcm.T / 32768.0 if loop else pcm[:, 0] / 32768.0
    total = sum(p.stat().st_size for p in folder.iterdir())
    if total > MAX_TOTAL_BYTES:
        yield "SourceAudio: %.1f MB, the limit is %d" % (total / 1e6, MAX_TOTAL_BYTES / 1e6)


def check_levels(root, events, levels):
    stems = [(cue, stem) for cue, stem in file_names(events) if file_of(root, events, cue, stem).exists()]
    with ThreadPoolExecutor(4) as pool:
        measured = pool.map(lambda item: ffmpeg_levels(file_of(root, events, *item), events["cues"][item[0]].get("loop", False)), stems)
        for (cue, stem), (level, peak) in zip(stems, measured):
            target = events["buses"][events["cues"][cue]["bus"]]["lufs"]
            levels[stem] = (level, peak)
            if abs(level - target) > 1.0:
                yield "%s: %.1f LUFS, the target is %d" % (stem, level, target)
            if peak >= -1.0:
                yield "%s: true peak %.1f dBTP, must stay below -1" % (stem, peak)


def check_shapes(events, sounds):
    """Starts, ends, timing marks and real differences between variations."""
    by_cue = {}
    for cue, stem in file_names(events):
        if stem in sounds:
            by_cue.setdefault(cue, []).append(stem)
    for cue, spec in events["cues"].items():
        if spec.get("loop"):
            continue
        if spec["count"] < 3:
            yield "%s: %d variations, at least 3 are needed" % (cue, spec["count"])
        stems = by_cue.get(cue, [])
        for stem in stems:
            x = sounds[stem]
            if max(abs(x[0]), abs(x[-1])) > 0.001:
                yield "%s: does not start and end at silence" % stem
            mark = spec.get("syncMs")
            if mark is None and onset(x) > 0.01:
                yield "%s: starts %.0f ms late" % (stem, onset(x) * 1000)
            if mark is not None and abs(loudest(x) * 1000 - mark) > 25:
                yield "%s: loudest at %.0f ms, syncMs says %d" % (stem, loudest(x) * 1000, mark)
        for a, b in itertools.combinations(stems, 2):
            n = min(len(sounds[a]), len(sounds[b]))
            u, v = sounds[a][:n], sounds[b][:n]
            if np.dot(u, v) > 0.99 * np.sqrt(np.dot(u, u) * np.dot(v, v)):
                yield "%s: the same sound as %s" % (b, a)


def check_small_speakers(events, sounds):
    for cue, stem in file_names(events):
        if stem in sounds:
            loop, x = events["cues"][cue].get("loop", False), np.atleast_2d(sounds[stem])
            lost = loudness(x, loop) - loudness(np.stack([tilt(row, lambda f: highpass(f, 200) ** 2) for row in x]), loop)
            if lost > 6:
                yield "%s: loses %.1f dB on a speaker that ends at 200 Hz" % (stem, lost)


def check_inside(events, sounds):
    """Clicks and holes in the middle of a file, which the checks of starts, ends and seams cannot see."""
    for cue, stem in file_names(events):
        if stem not in sounds:
            continue
        loop = events["cues"][cue].get("loop", False)
        ratio, at = max(click(row, loop) for row in np.atleast_2d(sounds[stem]))
        if ratio > CLICK:
            yield "%s: clicks at %.3f s (%.1f times sharper than its surroundings)" % (stem, at, ratio)
        if loop and events["cues"][cue]["bus"] != "Music":          # music may rest
            depth, at = dip(sounds[stem])
            if depth > DIP:
                yield "%s: a hole at %.2f s, %.0f dB below the usual level" % (stem, at, depth)


def check_loops(events, sounds):
    for cue, stem in file_names(events):
        if not events["cues"][cue].get("loop") or stem not in sounds:
            continue
        x = sounds[stem]
        bend = np.abs(np.diff(np.concatenate([x[:, -2:], x, x[:, :2]], axis=1), 2))
        seam = np.concatenate([bend[:, :3], bend[:, -3:]], axis=1).max()
        usual = np.quantile(bend, 0.999)
        if seam > usual:
            yield "%s: clicks where it repeats (bend %.5f, usually below %.5f)" % (stem, seam, usual)
        block = SR // 4
        level = 10 * np.log10(np.mean((x[:, :x.shape[1] // block * block] ** 2).sum(axis=0).reshape(-1, block), axis=1) + 1e-12)
        steps = np.abs(np.diff(level))
        if events["cues"][cue]["bus"] != "Music" and abs(level[0] - level[-1]) > max(3.0, steps.max()):          # a piece may begin with a stroke
            yield "%s: jumps by %.1f dB where it repeats" % (stem, abs(level[0] - level[-1]))
        if np.corrcoef(x)[0, 1] > 0.95:
            yield "%s: both channels are nearly the same" % stem


def enum_values(header, name):
    body = re.search(r"enum class %s\b[^{]*\{([^}]*)\}" % name, header)
    return re.findall(r"[A-Za-z]\w*", re.sub(r"//.*|=\s*\w+", "", body.group(1))) if body else []


MOVE_DEFAULTS = {"startup": 12, "arcDegrees": 90, "damage": 10, "telegraph": "normal"}      # from MoveDef in Combat.h


def moves_in(value):
    """Yields (fighter id, move) from any data file, with the loader's defaults filled in."""
    if isinstance(value, dict):
        listed = value.get("moves")
        for move in listed if isinstance(listed, list) else []:
            if isinstance(move, dict):          # a boss phase lists only the ids
                yield value.get("id"), dict(MOVE_DEFAULTS, **move)
        value = value.values()
    elif not isinstance(value, list):
        return
    for child in value:
        for item in moves_in(child):
            yield item


def load_moves(root):
    found = []
    for folder in ("combat", "enemies", "bosses"):
        for path in sorted((root / "Content" / "Data" / folder).glob("*.json")):
            found += moves_in(json.loads(path.read_text(encoding="utf-8")))
    return found


def states_in(source):
    """The values a brain gives to mechanicState: string literals next to `state`, and those handed to attack()."""
    source = re.sub(r"//.*", "", source)
    found = set()
    source = re.sub(r"\bTuned\([^()]*\)", "0", source)                  # the names of numbers
    for part in re.findall(r"(?=\b(?:mechanicState|state)\s*[!=]?=\s*([^;]*))", source):
        found |= set(re.findall(r'"(\w+)"', part.split("&&")[0].split("||")[0]))
    found |= set(re.findall(r'\battack\([^;]*?"(\w+)"', source))
    # The brain of Higaki hands his state to State(...) or, as the last thing, to Do(act, ticks, state); it asks its tuning for numbers by names as well.
    for call in re.findall(r"\bState\(\) = ([^;]*);", source) + [parts[-1] for parts in map(arguments, re.finditer(r"\bDo\(", source)) if len(parts) == 3]:
        found |= set(re.findall(r'"(\w+)"', call))
    # What a body does that no brain moves: CombatWorld::Seated.
    for body in re.findall(r"CombatWorld::Seated\([^)]*\) const \{(.*?)\n\}", source, re.S):
        found |= set(re.findall(r'"(\w+)"', body))
    return found


def arguments(call):
    """What stands between the brackets that a match has opened, cut at its own commas."""
    text, depth, parts = call.string[call.end():], 1, [""]
    for letter in text:
        depth += (letter in "([{") - (letter in ")]}")
        if depth == 0:
            return parts
        if letter == "," and depth == 1:
            parts.append("")
        else:
            parts[-1] += letter
    return []


def announced_in(source):
    """States that a file promises in its comments while its brains are still missing. It says so itself: "While `think` is nullptr"."""
    names, base = set(), ""
    for name in re.findall(r'"(\w+)"', " ".join(re.findall(r"//(.*)", source))):         # "load_1" "_2" "_3" is short for three names
        base = re.sub(r"_\d$", "", name) if not name.startswith("_") else base
        names.add(base + name if name.startswith("_") else name)
    return names if "While `think` is nullptr" in source else set()


def promised_in(root):
    """States that ARCHITECTURE.md freezes in its tables `| 值 | 谁 |`; `genkei_five_cut` `_fall` is short for two names."""
    path = root / "Docs/ARCHITECTURE.md"
    found, inside = set(), False
    for line in path.read_text(encoding="utf-8").splitlines() if path.exists() else ():
        inside = line.startswith("| 值 | 谁 |") or (inside and line.startswith("|"))
        names = re.findall(r"`(\w+)`", line.split("|")[1]) if inside else []
        found |= {names[0].rsplit("_", 1)[0] + name if name.startswith("_") else name for name in names}
    return found


def shown_in(root):
    """States that no brain reports but the engine itself shows: those of a goal, and of a boss who has fallen and still speaks."""
    folder = root / "Source/Hatanashi/Private"
    text = "".join((folder / name).read_text(encoding="utf-8") for name in ("HataArena.cpp", "HataFighterVisual.cpp") if (folder / name).exists())
    return set(re.findall(r'\b(?:Shows|Mechanic|LastWords) (?:=|!=) TEXT\("(\w+)"\)', text)) | set(re.findall(r'\bShown = [^;]*?TEXT\("(\w+)"\)', text))


def rooms_of(root):
    """Rooms in the data, and for a chapter without data those in the tables of DESIGN.md."""
    found = rooms_in_data(root)
    design = root / "Docs/DESIGN.md"
    planned = set(re.findall(r"^\| `(room_ch\d_\w+)`", design.read_text(encoding="utf-8"), re.M)) if design.exists() else set()
    return set().union(*found.values(), {room for room in planned if room.split("_")[1] not in found})


def ui_sounds_in(source):
    """Names that a C++ file gives to Ui(...) or Cue(...) as TEXT("..."), also when it chooses between two."""
    return {name for given in re.findall(r"(?:->|\.)(?:Ui|Cue)\(([^;]*)\);", source) for name in re.findall(r'TEXT\("(\w+)"\)', given)}


def lines_of(root):
    """Ids of every line that somebody speaks."""
    return {line["id"] for path in sorted((root / "Content/Data/narrative").glob("*.json")) for line in json.loads(path.read_text(encoding="utf-8")).get("lines", [])}


def swing_cue(events, move):
    rule = events["swing"]
    if move["telegraph"].lower() in [kind.lower() for kind in rule["heavyTelegraphs"]]:
        return rule["heavy"]
    return rule["narrowArc"] if move["arcDegrees"] <= rule["narrowArcMaxDegrees"] else rule["otherwise"]


def check_events(root, events, moves):
    """Every value the rules can report has a sound or a stated reason for silence, and every sound has a use."""
    header = (root / "Source/HataCore/Public/Hata/Combat.h").read_text(encoding="utf-8")
    for enum, table in (("Telegraph", "telegraph"), ("HitOutcome", "hitOutcome"), ("Phase", "phase")):
        values = enum_values(header, enum)
        for value in values:
            if value not in events[table]:
                yield "audio_events.json: %s::%s has no entry in '%s'" % (enum, value, table)
        for value in sorted(set(events[table]) - set(values)):
            yield "audio_events.json: '%s' names %s, which Combat.h does not have" % (table, value)
    states, announced = set(), set()
    for path in sorted((root / "Source/HataCore/Private").glob("*.cpp")):
        if path.name.startswith(("Boss", "Enemy", "Banner")):          # one file for the common brains, one for each chapter or boss, and the men who sit
            states |= states_in(path.read_text(encoding="utf-8"))
            announced |= announced_in(path.read_text(encoding="utf-8"))
    for path in sorted((root / "Content/Data/bosses").glob("*.json")):
        for boss in json.loads(path.read_text(encoding="utf-8"))["bosses"]:
            states |= {boss["summon"]["state"]} if "state" in boss.get("summon", {}) else set()
            states |= {member["leaveState"] for member in boss.get("members", []) if "leaveState" in member}
    shown = shown_in(root)
    states |= shown | promised_in(root)
    for state in sorted(states - set(events["mechanicState"])):
        yield "audio_events.json: the brains report the state %s, which has no entry in 'mechanicState'" % state
    for state in sorted(set(events["mechanicState"]) - states):
        if events["mechanicState"][state].get("planned") or state in announced:    # its brain is still being written; both may be merged in any order
            continue
        yield "audio_events.json: 'mechanicState' names %s, which no brain reports" % state
    for table in ("telegraph", "hitOutcome", "phase", "mechanicState"):
        for value, entry in events[table].items():
            if ("play" in entry) == ("silent" in entry):
                yield "audio_events.json: %s.%s needs either 'play' or 'silent'" % (table, value)
            if "from" in entry and '"%s"' % entry.get("play") not in json.dumps(events.get(entry["from"], {})):
                yield "audio_events.json: %s.%s leaves %s to '%s', which does not play it" % (table, value, entry.get("play"), entry["from"])
    for kind in sorted(set(events["swing"]["heavyTelegraphs"]) - set(enum_values(header, "Telegraph"))):
        yield "audio_events.json: swing.heavyTelegraphs names %s, which Combat.h does not have" % kind
    text = json.dumps({k: v for k, v in events.items() if k not in ("cues", "buses", "note")})
    kinds = enum_values(header, "PropKind")
    for value in kinds:
        if value not in events["prop"]:
            yield "audio_events.json: PropKind::%s has no entry in 'prop'" % value
    for value in sorted(set(events["prop"]) - set(kinds) - {"note", "shelf", "cart"}):
        yield "audio_events.json: 'prop' names %s, which Combat.h does not have" % value
    for cue, spec in events["cues"].items():
        if '"%s"' % cue not in text:
            yield "audio_events.json: nothing plays %s" % cue
        if spec["bus"] not in events["buses"]:
            yield "audio_events.json: %s uses the unknown bus %s" % (cue, spec["bus"])
    for word in sorted(set(re.findall(r'"((?:Warn|Hit|Swing|Foot|Amb|Mus|Ui|Bow|Charge|Help|Horn|Ward|Grudge|Gun|Volley|Call|Cannon|Bundle|Pot|Rack|Load|Stone|Blast|Fire|Door|Cut|Runner|Parry|Bell|Twin|Step|Shelf|Stake|Mound|Rope|Held|Hook|Sleeve|Nozomi|Genkei|Sakichi|Attendant|Brush|Paper|Lamp|Straw|Thread|Ground|Monk|Drum|Gear|Higaki|Man|Men|Banner|Pole|Field|Cloth|Hat|Cart|Boat)[A-Z]\w+)"', text)) - set(events["cues"])):
        yield "audio_events.json: %s is not a cue" % word
    for fighter in sorted({owner for owner, _ in moves} - set(events["bodyMaterial"])):
        yield "audio_events.json: no bodyMaterial for %s" % fighter
    rooms = rooms_of(root)
    for table in ROOM_TABLES:
        for room in sorted({name for name in events[table] if name.startswith("room_")} - rooms):
            yield "audio_events.json: %s names the unknown room %s" % (table, room)
    for room, ground in sorted(events["roomGround"].items()):
        if room.startswith("room_") and ground not in events["footstep"]:
            yield "audio_events.json: %s is made of %s, which has no footstep" % (room, ground)
    for fighter in sorted(set(events["hitOutcome"]["Parried"]["steelOf"]) - set(events["bodyMaterial"])):
        yield "audio_events.json: hitOutcome.Parried names the unknown fighter %s" % fighter
    for line in sorted({name for name in events["ambience"] if name.startswith("line_")} - lines_of(root)):
        yield "audio_events.json: ambience names the unknown line %s" % line
    used = {}
    for path in sorted((root / "Source/Hatanashi").rglob("*.cpp")):
        for name in ui_sounds_in(path.read_text(encoding="utf-8")):
            used.setdefault(name, path.name)
    for name in sorted(set(used) - set(events["ui"])):
        yield "audio_events.json: %s plays the sound %s, which has no row in 'ui'" % (used[name], name)
    for name in sorted(set(events["ui"]) - set(used)) if used else ():
        yield "audio_events.json: 'ui' has a row %s that no code plays" % name


def check_runtime(root, events):
    """The game reads its own copy of the map, because SourceAudio is not packaged."""
    path = root / RUNTIME
    if not path.exists() or path.read_text(encoding="utf-8") != runtime_text(root, events):
        yield "%s: not what audio_events.json gives; run Tools/Audio/build_audio.py --map" % RUNTIME


def warning_cue(events, kind):
    if kind in SIGNS:
        return events["mechanicState"][SIGNS[kind]]["play"]
    return events[kind.lower()]["warn"] if kind in GROUND else events["telegraph"][kind]["play"]


def budget(events, moves, kind):
    """The shortest wind-up a warning can get: the loader's floor, or less if some enemy's data has less."""
    if kind in GROUND:
        return events[kind.lower()]["floorTicks"]
    if kind in SIGNS:
        return events["mechanicState"][SIGNS[kind]]["floorTicks"]
    ticks = [move["startup"] for owner, move in moves if owner != "player" and move["telegraph"].lower() == kind.lower()]
    return min([events["telegraph"][kind]["floorTicks"]] + ticks)


def check_timing(events, sounds, moves):
    for kind in KINDS:
        ticks = budget(events, moves, kind)
        for cue, stem in file_names(events, [warning_cue(events, kind)]):
            if stem in sounds and ending(sounds[stem]) > ticks * TICK:
                yield "%s: lasts %.0f ms, but a %s attack may land after %d ticks (%.0f ms)" % (stem, ending(sounds[stem]) * 1000, kind, ticks, ticks * TICK * 1000)
    for owner, move in moves:                      # a swing starts syncMs before the Active phase, so it needs that much wind-up
        if not move.get("damage") or move.get("projectileSpeed") or move["telegraph"].lower() == "charge" or move["id"].endswith(("_brace", "_parry")):
            continue
        cue = swing_cue(events, move)
        if events["cues"][cue]["syncMs"] > move["startup"] * TICK * 1000:
            yield "%s: %s needs %d ms before the blow, the move winds up for %d ticks" % (move["id"], cue, events["cues"][cue]["syncMs"], move["startup"])
    for owner, move in moves:                      # the same for the blow that a warned enemy attack announces
        if owner != "player" and move["telegraph"].lower() == "none" and move.get("damage"):
            yield "%s: hurts, but promises no warning" % move["id"]
    draw = events["mechanicState"]["aim"]
    for cue, stem in file_names(events, [draw["play"]]):
        if stem in sounds and not 0.75 * draw["maxTicks"] * TICK < ending(sounds[stem]) <= draw["maxTicks"] * TICK:
            yield "%s: the string must creak for most of the %d aiming ticks and be quiet at the end" % (stem, draw["maxTicks"])


def traits(x):
    return dict(centroid=centroid(x), beats=beats(x), movement=direction(movement(x)), length=ending(x), swells=rise(x) >= STRUCK)


def differences(a, b):
    """The plain-language ways in which two sounds differ."""
    ratio = lambda key: max(a[key], b[key]) / min(a[key], b[key])
    found = ["register"] if ratio("centroid") >= 1.5 else []
    found += ["beats"] if a["beats"] != b["beats"] else []
    found += ["movement"] if a["movement"] != b["movement"] else []
    found += ["start"] if a["swells"] != b["swells"] else []
    return found + (["length"] if ratio("length") >= 1.5 else [])


def senses(x):
    """The three things by which a warning of the ground or of a weapon has to differ from every other: how it starts, how high it is, how it beats."""
    return dict(start="struck" if rise(x) < STRUCK else "swelling", band=centroid(x), peak=float(BANDS[np.argmax(cells(x).sum(axis=0))]), beats=beats(x), growl=ripples(x) > 8, length=ending(x))


def senses_apart(a, b):
    found = ["start"] if a["start"] != b["start"] else []
    found += ["band"] if any(max(a[key], b[key]) >= 2 ** 0.5 * min(a[key], b[key]) for key in ("band", "peak")) else []          # half an octave between their middles or strongest parts
    rhythm = a["beats"] != b["beats"] or a["growl"] != b["growl"] or max(a["length"], b["length"]) >= 1.5 * min(a["length"], b["length"])
    return found + (["rhythm"] if rhythm else [])


def warnings_of(events, sounds):
    return {kind: [stem for _, stem in file_names(events, [warning_cue(events, kind)]) if stem in sounds] for kind in KINDS}


def separation(looks):
    """Smallest distance between two groups divided by the largest distance inside one. Above 1, the nearest neighbour is always right."""
    inside = max(distance(a, b) for group in looks for a, b in itertools.combinations(group, 2))
    between = min(distance(a, b) for g, h in itertools.combinations(looks, 2) for a in g for b in h)
    return between / inside, between, inside


def check_kinds(events, sounds):
    """The warnings can be told apart early, by more than one trait, and are unlike every other sound."""
    stems = warnings_of(events, sounds)
    if not all(len(group) >= 2 for group in stems.values()):
        yield "warnings: at least two files of every kind are needed to compare them"
        return
    early = {kind: [look(sounds[s], IDENTIFY) for s in group] for kind, group in stems.items()}
    inside = max(distance(a, b) for group in early.values() for a, b in itertools.combinations(group, 2))
    for one, two in itertools.combinations(KINDS, 2):
        nearest = min(distance(a, b) for a in early[one] for b in early[two])
        if nearest < 2 * inside:
            yield "Warn%s and Warn%s: too alike in the first %.0f ms (%.1f dB apart, variations differ by up to %.1f)" % (one, two, IDENTIFY * 1000, nearest, inside)
        for a, b in itertools.product(stems[one], stems[two]):
            traits_apart = differences(traits(sounds[a]), traits(sounds[b]))
            if len(traits_apart) < 2:
                yield "%s and %s: differ only in %s" % (a, b, ", ".join(traits_apart) or "nothing")
            by_ear = senses_apart(senses(sounds[a]), senses(sounds[b]))
            if len(by_ear) < 2:
                yield "%s and %s: of start, band and rhythm only %s differs" % (a, b, ", ".join(by_ear) or "nothing")
    others = {stem: look(sounds[stem], MASKED_WINDOW) for cue, stem in file_names(events)
              if stem in sounds and events["cues"][cue]["bus"] != "Warning" and not events["cues"][cue].get("loop")}
    for kind, group in stems.items():
        for stem in group:
            mine = look(sounds[stem], MASKED_WINDOW)
            nearest = min(others, key=lambda other: distance(mine, others[other]))
            if distance(mine, others[nearest]) < 1.5 * inside:
                yield "%s: easily mistaken for %s" % (stem, nearest)


def quietest(events, cue):
    """The least gain with which a state plays this warning, in dB."""
    return min((row.get("gainDb", 0.0) for row in events["mechanicState"].values() if row.get("play") == cue), default=0.0)


def margins(events, sounds):
    """For every warning, as the game plays it: the sound that comes closest to it in loudness while it ducks the others, and how many dB lie between."""
    others = []
    for cue, stem in file_names(events):
        spec = events["cues"][cue]
        if stem in sounds and spec["bus"] != "Warning" and not spec.get("loop"):
            others.append((strongest(sounds[stem], LOUDEST) + events["buses"][spec["bus"]]["duckDb"], stem))
    level, loudest_one = max(others)
    return {kind: (min(strongest(sounds[s], LOUDEST) for s in group) + quietest(events, "Warn" + kind) - level, loudest_one) for kind, group in warnings_of(events, sounds).items() if group}


def check_margins(events, sounds):
    for kind, (margin, stem) in margins(events, sounds).items():
        if margin < ABOVE:
            yield "Warn%s: only %.1f dB louder than %s, %.0f are needed" % (kind, margin, stem, ABOVE)


def round_of(root):
    """The four parts of a round of the guns in ticks, from the data of the boss; None while no data has them."""
    for path in sorted((root / "Content/Data/bosses").glob("*.json")):
        for boss in json.loads(path.read_text(encoding="utf-8")).get("bosses", []):
            tuning = boss.get("tuning", {})
            if "ignite_ticks" in tuning:
                return {name: tuning[name + "_ticks"] for name in ("ignite", "volley", "smoke", "count") if name + "_ticks" in tuning}
    return None


def check_calls(root, events, sounds):
    """The three calls of a reload come evenly, count themselves, and tell the three rows of guns apart; the music keeps the same beat."""
    calls, beat = events["calls"], round_of(root)
    parts = dict(music.ROUND, **(beat or {}))
    if parts != music.ROUND:
        yield "music.py: the round is %s, the data of the boss says %s" % (music.ROUND, parts)
    if calls["firstTicks"] != parts["volley"] + parts["smoke"] or calls["everyTicks"] != parts["count"]:
        yield "audio_events.json: the calls come %d ticks after the volley and every %d, the round says %d and %d" % (
            calls["firstTicks"], calls["everyTicks"], parts["volley"] + parts["smoke"], parts["count"])
    if events["beatMusic"]["roundTicks"] != parts["ignite"] + parts["volley"] + parts["smoke"] + 3 * parts["count"]:
        yield "audio_events.json: beatMusic.roundTicks is not the length of a round"
    voices = {}
    for name, cues in [(row, calls[row]) for row in ROWS] + [("the lone gunner", [events["mechanicState"]["musketeer_load_%d" % i]["play"] for i in (1, 2, 3)])]:
        starts = []
        for number, cue in enumerate(cues, 1):
            for _, stem in file_names(events, [cue]):
                if stem not in sounds:
                    continue
                x = sounds[stem]
                starts.append(onset(x))
                if ending(x) > calls["everyTicks"] * TICK:
                    yield "%s: %.0f ms long, the next call comes after %.0f" % (stem, ending(x) * 1000, calls["everyTicks"] * TICK * 1000)
                if name in ROWS:
                    voices.setdefault(name, []).append(pitch(x))
                    strokes = beats(x, 0.015)                  # longer than the period of the lowest voice
                    if strokes != number:
                        yield "%s: %d strokes, call %d must have %d" % (stem, strokes, number, number)
        if starts and max(starts) - min(starts) > TICK:
            yield "%s: the calls start %.0f ms apart from file to file, one tick is allowed" % (name, (max(starts) - min(starts)) * 1000)
    for low, high in zip(ROWS, ROWS[1:]):
        if low in voices and high in voices and min(voices[high]) < 1.4 * max(voices[low]):
            yield "rows %s and %s: the voices are only %.0f and %.0f Hz high, half an octave is needed" % (low, high, max(voices[low]), min(voices[high]))


def check_beat(events, sounds):
    """The piece for the guns: a stroke on each count, and next to nothing while the row fires."""
    stem, parts = "S_MusGensai_01", music.ROUND
    if stem not in sounds:
        return
    x, length = sounds[stem].sum(axis=0), samples(music.ROUND_TICKS * TICK)
    if abs(x.size / length - round(x.size / length)) > 1e-4:
        yield "%s: does not hold a whole number of rounds" % stem
        return
    level = envelope(x, 0.01)
    fire = parts["ignite"]
    for turn in range(round(x.size / length)):
        at = lambda tick: turn * length + samples(tick * TICK)
        quiet = np.sqrt(np.mean(level[at(fire + 4):at(fire + parts["volley"])] ** 2))
        for count in range(3):
            tick = fire + parts["volley"] + parts["smoke"] + count * parts["count"]
            stroke, before = level[at(tick):at(tick + 4)].max(), level[at(tick - 4):at(tick) - 240].max()
            if stroke < 1.6 * before:
                yield "%s: no stroke on count %d of round %d" % (stem, count + 1, turn + 1)
            if stroke < 2.5 * quiet:
                yield "%s: round %d is not quiet while the row fires" % (stem, turn + 1)


def tuning_of(root, word):
    """The tuning of the boss whose data has this word; nothing while no data has it."""
    for path in sorted((root / "Content/Data/bosses").glob("*.json")):
        for boss in json.loads(path.read_text(encoding="utf-8")).get("bosses", []):
            if word in boss.get("tuning", {}):
                return boss["tuning"]
    return {}


def check_twins(root, events, sounds):
    """The three pieces for the twins: their length is whole rounds of the score, a stroke stands on every blade, and in the last one the sign of the
    next blade comes out of near silence."""
    data = tuning_of(root, "beat_even")
    for name, ticks in music_ch3.BEAT.items():
        key = "rest_ticks" if name == "rest" else "beat_" + name
        if data.get(key, ticks) != ticks:
            yield "music_ch3.py: %s is %d ticks, the data of the boss says %d" % (name, ticks, data[key])
    pieces = {cue for key, cue in events["twinMusic"].items() if key.startswith("twin_")}
    for cue in sorted(pieces ^ set(music_ch3.SCORES)):
        yield "%s: has no score in music_ch3.py, or no row in twinMusic" % cue
    signs = [cells(sounds[stem], 0.4) for _, stem in file_names(events, [warning_cue(events, "Lead")]) if stem in sounds]
    for cue, (cycle, blades) in music_ch3.SCORES.items():
        stem = "S_%s_01" % cue
        if stem not in sounds:
            continue
        x, length = sounds[stem].sum(axis=0), samples(cycle * TICK)
        if abs(x.size / length - round(x.size / length)) > 1e-4:
            yield "%s: does not hold a whole number of rounds" % stem
            continue
        level = envelope(x, 0.01)
        for turn in range(round(x.size / length)):
            for tick in blades:
                at = turn * length + samples(tick * TICK)
                before = level[np.arange(at - 1200, at - 300) % x.size].max()
                if level[np.arange(at, at + samples(4 * TICK)) % x.size].max() < 1.6 * before:
                    yield "%s: no stroke on the blade at tick %d of round %d" % (stem, tick, turn + 1)
                if cue == events["twinMusic"]["twin_empty"] and signs:
                    first = at + samples(music_ch3.SHOWN[0] * TICK)
                    under = cells(x[np.arange(first, first + samples(0.4)) % x.size] / 2, 0.4)
                    share = min(heard(sign, under, 0.4) for sign in signs)
                    if share < SHOWN_SHARE:
                        yield "%s: only %.0f%% of the sign for the next blade is heard behind tick %d of round %d, %.0f%% is the minimum" % (stem, share * 100, tick, turn + 1, SHOWN_SHARE * 100)


def check_steps(events, sounds):
    """The slope can be walked with closed eyes: every step begins alike, and the tenth, the twentieth and the thirtieth say which ten is full."""
    row = events["encounter"]
    plain = [stem for _, stem in file_names(events, [row["Paced"]]) if stem in sounds]
    for tens, cue in enumerate(row["PacedTens"], 1):
        for _, stem in file_names(events, [cue]):
            if stem not in sounds or not plain:
                continue
            x = sounds[stem]
            beads = beats(tilt(x[samples(0.11):], lambda f: band(f, 523, 0.5)), 0.012)
            if beads != tens:
                yield "%s: %d beads, step %d must have %d" % (stem, beads, 10 * tens, tens)


def check_halves(events, sounds):
    """The two halves of the line of the twins: whoever begins ends on the note on which the other goes on, and each of them has her own throat."""
    ends, starts, throats = [], [], {}
    states = events["mechanicState"]
    for state, sample in (("twin_call", ends), ("twin_answer", starts)):
        for key in ("play", "boss_nozomi"):
            for _, stem in file_names(events, [states[state][key]]):
                if stem in sounds:
                    x = sounds[stem]
                    part = x[samples(0.43):samples(0.55)] if state == "twin_call" else x[samples(0.02):samples(0.12)]
                    sample.append(pitch(part))
                    throats.setdefault(key, []).append(centroid(x))
    if ends and starts and max(ends + starts) > 1.06 * min(ends + starts):
        yield "the twins: the first half ends at %.0f to %.0f Hz, the second begins at %.0f to %.0f" % (min(ends), max(ends), min(starts), max(starts))
    if len(throats) == 2 and min(throats["boss_nozomi"]) < 1.4 * max(throats["play"]):
        yield "the twins: their voices are too alike (%.0f and %.0f Hz)" % (max(throats["play"]), min(throats["boss_nozomi"]))


def check_drum(events, sounds, moves):
    """The beat of the drummer is a rule: nobody takes it for a heavy blow, and nobody takes a drum that is dumb for one that is heard. His three
    strokes come evenly, and the third of them is the beat."""
    states, group = events["mechanicState"], lambda cue: [(stem, sounds[stem]) for _, stem in file_names(events, [cue]) if stem in sounds]
    beat, dead, strokes = (group(states[state].get("play", "")) for state in ("drum_on", "drum_dead", "drum_signal"))
    heavy = [look(x, IDENTIFY) for _, x in group(warning_cue(events, "Heavy"))]
    for stem, x in beat:
        nearest = min((distance(look(x, IDENTIFY), other) for other in heavy), default=99.0)
        if nearest < DRUM_APART:
            yield "%s: too like the warning of a heavy blow (%.1f dB apart, %.0f are needed)" % (stem, nearest, DRUM_APART)
        if direction(movement(x)) != direction(0.0):
            yield "%s: its note moves by %+.1f octaves; that belongs to the warning of a heavy blow" % (stem, movement(x))
    for stem, x in dead:
        shortest = min((ending(other) for _, other in beat), default=9.0)
        if ending(x) > 0.5 * shortest:
            yield "%s: rings for %.0f ms, a dead drum may do so for half as long as a beat (%.0f)" % (stem, ending(x) * 1000, shortest * 1000)
        if beat and strongest(x, LOUDEST) > min(strongest(other, LOUDEST) for _, other in beat) - 3.0:
            yield "%s: as loud as a beat that is heard" % stem
    for startup in [move["startup"] for _, move in moves if move["id"] == "move_drummer_signal"]:
        for stem, x in strokes:
            found = strikes(x, 0.015)
            if len(found) != 2 or any(abs(at - k * startup / 3 * TICK) > TICK for k, at in enumerate(found, 1)):
                yield "%s: strokes at %s ms, they have to fall at %.0f and %.0f" % (stem, ", ".join("%.0f" % (at * 1000) for at in found), startup / 3 * TICK * 1000, startup * 2 / 3 * TICK * 1000)
            if ending(x) > startup * TICK:
                yield "%s: still rings when the third stroke falls" % stem


def check_people(events, sounds):
    """Who calls and who answers can be told by ear: three men with three voices, an order of two notes, the one that points at the pole of four, and as
    many names as he has men. The two cuts of the monk that ask for different answers are far apart in height."""
    group = lambda cue: [(stem, sounds[stem]) for _, stem in file_names(events, [cue]) if stem in sounds]
    voices = [[pitch(x[samples(0.04):samples(0.17)]) for _, x in group(cue)] for cue in events["men"]["answers"]]
    for cue, own in zip(events["men"]["answers"], voices):
        if own and max(own) > 1.12 * min(own):
            yield "%s: one man with several voices (%.0f to %.0f Hz)" % (cue, min(own), max(own))
    men = list(zip(events["men"]["answers"], voices))
    for (one, low), (two, high) in zip(men, men[1:]):
        if low and high and min(high) < 1.25 * max(low):
            yield "%s and %s: %.0f and %.0f Hz, two men have to be told apart" % (one, two, max(low), min(high))
    calls = events["mechanicState"]["higaki_calls"]
    for cue, window, count in ((calls.get("play", ""), 0.015, 2), (calls.get("widest", ""), 0.015, 4), (events["field"]["names"], 0.05, 4)):
        for stem, x in group(cue):
            if beats(x, window) != count:
                yield "%s: %d calls are heard, there have to be %d" % (stem, beats(x, window), count)
    states = events["mechanicState"]
    wide, high = ([centroid(x) for _, x in group(states[state].get("play", ""))] for state in ("monk_wide", "monk_high"))
    if wide and high and min(high) < 2 * max(wide):
        yield "the monk: his level cut (%.0f Hz) and the one from above (%.0f Hz) are less than an octave apart" % (max(wide), min(high))


def last_note(x):
    """How far a call has gone from its first note when it ends, in octaves: what tells three orders apart that have no words."""
    level = envelope(x, 0.01)
    lasts = np.flatnonzero(level > 0.25 * level.max())
    part = lambda at: x[max(0, at - samples(0.06)):at + samples(0.06)]
    return float(np.log2(pitch(part(lasts[-1] - samples(0.10))) / pitch(part(lasts[0] + samples(0.07)))))


def check_orders(events, sounds):
    """An order can be told with closed eyes, his own and that of Genkei: the volley stays on its note, the charge climbs, the shield falls. Each man
    keeps his throat. The four questions of the last part differ in how long or how high they are."""
    states, row = events["mechanicState"], events["order"]
    group = lambda cue: [(stem, sounds[stem]) for _, stem in file_names(events, [cue]) if stem in sounds]
    throats = {}
    for kind, least, most in (("volley", -0.12, 0.12), ("charge", 0.6, 1.3), ("shield", -1.2, -0.3)):
        for who, cue in (("his own", row[kind]), ("Genkei's", states["genkei_order_" + kind].get("play", ""))):
            for stem, x in group(cue):
                gone = last_note(x)
                if not least <= gone <= most:
                    yield "%s: ends %+.2f octaves from where it began, an order for the %s has to lie between %+.2f and %+.2f" % (stem, gone, kind, least, most)
                throats.setdefault(who, {}).setdefault(kind, []).append(pitch(x[samples(0.04):samples(0.12)]))
    for kind in throats.get("his own", {}):
        if min(throats["his own"][kind]) < 1.3 * max(throats.get("Genkei's", {}).get(kind, [0])):
            yield "the orders for the %s: the two who give them sound alike" % kind
    asks = [(state, [senses(x) for _, x in group(states[state].get("play", ""))]) for state in sorted(states) if state.startswith("genkei_five_")]
    for (one, firsts), (two, seconds) in itertools.combinations(asks, 2):
        if any(not senses_apart(a, b) for a in firsts for b in seconds):
            yield "%s and %s: nothing tells these two questions apart" % (one, two)


def heard(warning, masker, seconds=MASKED_WINDOW):
    """Share of the warning's strong cells (within 15 dB of its peak) that stand 3 dB or more above the masker."""
    frames = min(len(warning), samples(seconds) // 240)
    mine, other = warning[:frames], masker[:frames]
    strong = mine > mine.max() * 10 ** -1.5
    return float(np.mean(mine[strong] > 2 * other[strong]))


def maskers(events, sounds):
    """Cells of each other sound under a warning that starts with it, or that starts at its loudest moment.

    Yields (name, untouched cells, ducked cells). Ducking takes 20 ms to act."""
    frames = samples(0.5) // 240
    fade = np.minimum(1.0, np.arange(frames) * 240 / SR / 0.02)[:, None]
    for cue, stem in file_names(events):
        spec = events["cues"][cue]
        if stem not in sounds or spec["bus"] == "Warning":
            continue
        x = sounds[stem].sum(axis=0) if spec.get("loop") else sounds[stem]
        duck = 10 ** (events["buses"][spec["bus"]]["duckDb"] / 10 * fade)
        total = np.cumsum(x ** 2)
        starts = [int(np.argmax(total[4800:] - total[:-4800]))] if spec.get("loop") else [0, max(0, samples(loudest(x)) - 480)]
        for start in starts:
            plain = cells(x[start:], 0.5)[:frames]
            yield stem, plain, plain * duck


CROWD = ("SwingLight_01", "SwingHeavy_01", "HitArmour_01", "Block_01", "FootMud_01", "FootMud_02", "AmbFire_01")


def masking(events, sounds):
    """For every kind: worst share heard under one sound without and with ducking, under a crowd, and under another warning."""
    table = {}
    others = list(maskers(events, sounds))
    crowd = sum(max((duck for stem, _, duck in others if stem == "S_" + name), key=lambda c: c.sum()) for name in CROWD if "S_" + name in sounds)
    mine = {kind: [cells(sounds[s], 0.5) for s in group] for kind, group in warnings_of(events, sounds).items()}
    for kind, group in mine.items():
        plain = min((min(heard(w, c) for w in group), stem) for stem, c, _ in others)
        ducked = min((min(heard(w, c) for w in group), stem) for stem, _, c in others)
        rival = min((min(heard(w, r) for w in group for r in rivals), other) for other, rivals in mine.items() if other != kind)
        table[kind] = dict(plain=plain, ducked=ducked, crowd=min(heard(w, crowd) for w in group), rival=rival)
    return table


def check_masking(events, sounds):
    if any(not group for group in warnings_of(events, sounds).values()):
        return
    for kind, row in masking(events, sounds).items():
        for name, share, least, by in (("one other sound", row["ducked"][0], 0.6, row["ducked"][1]), ("a crowded moment", row["crowd"], 0.4, "crowd"),
                                       ("a second warning", row["rival"][0], 0.3, row["rival"][1])):
            if share < least:
                yield "Warn%s: only %.0f%% of its first %.0f ms stands out from %s (%s), %.0f%% is the minimum" % (kind, share * 100, MASKED_WINDOW * 1000, name, by, least * 100)


def drawn_back(spans, frames):
    """0 to 1 for every 5 ms, as FHataMixer fades: 1 while one of the (first, last) frames sounds."""
    level, out = 0.0, np.zeros(frames)
    for i in range(frames):
        level += 0.005 / 0.02 if any(first <= i < last for first, last in spans) else -0.005 / 0.15
        out[i] = level = min(1.0, max(0.0, level))
    return out


def counts(events, sounds):
    """(row, number) -> worst share of a call that is heard in the second phase, where a row follows the other every rowTicks. The lines, the
    lock and the volley of the rows around it and the music of the boss all sound as the game plays them, with what the mixer takes away."""
    calls, lane, buses = events["calls"], events["lane"], events["buses"]
    every, round_ticks, ignite = events["beatMusic"]["rowTicks"], events["beatMusic"]["roundTicks"], music.ROUND["ignite"]
    first, frames = -ignite, samples((3 * every + ignite) * TICK) // 240                 # the ticks count from the volley of this row
    frame = lambda tick: samples((tick - first) * TICK) // 240
    field = lambda cue, name: buses[events["cues"][cue]["bus"]].get(name, 0) if cue in events["cues"] else buses["Music"].get(name, 0)
    group = lambda cue: [sounds[stem] for _, stem in file_names(events, [cue]) if stem in sounds]
    mono = lambda x: x.mean(0) if x.ndim > 1 else x
    found = {}

    def lay(cue, sound, tick):
        """Cells of one sound on the common clock."""
        out, power, at = np.zeros((frames, len(BANDS))), cells(mono(sound)), frame(tick)
        power = power[:frames - at]
        out[at:at + len(power)] = power
        return cue, out, (at, at + len(power))

    tune, files = group(events["beatMusic"]["tour"]), {cue: group(cue) for cue in (lane["warn"], lane["final"], lane["volley"])}
    if not tune or not all(files.values()):
        return found
    for index, row in enumerate(ROWS):
        begin = samples((round_ticks + index * every) * TICK)                             # the second round, so that the music is under way
        under = lay(events["beatMusic"]["tour"], mono(tune[0])[begin:begin + samples((3 * every + ignite) * TICK)], first)
        for turn in range(max(map(len, files.values()))):
            pick = lambda cue: files[cue][turn % len(files[cue])]
            rest = [under] + [lay(cue, pick(cue), k * every - before) for k in range(3) for cue, before in ((lane["warn"], ignite), (lane["final"], events["gun"]["floorTicks"]), (lane["volley"], 0))]
            warned = drawn_back([span for cue, _, span in rest if events["cues"].get(cue, {}).get("bus") == "Warning"], frames)
            for number, cue in enumerate(calls[row]):
                for x in group(cue):
                    _, mine, span = lay(cue, x, calls["firstTicks"] + number * calls["everyTicks"])
                    called = drawn_back([span], frames)
                    gain = lambda one: 10 ** (np.minimum(field(one, "duckDb") * warned, field(one, "underCallDb") * called) / 10)[:, None]
                    part = slice(*span)
                    share = heard((mine * gain(cue))[part], sum(power * gain(one) for one, power, _ in rest)[part], (span[1] - span[0]) * 0.005)
                    found[row, number + 1] = min(found.get((row, number + 1), 1.0), share)
    return found


def check_counts(events, sounds):
    for (row, number), share in counts(events, sounds).items():
        if share < COUNTED:
            yield "%s row: only %.0f%% of call %d is heard over the next row in the second phase, %.0f%% is the minimum" % (row, share * 100, number, COUNTED * 100)


# ---- report ----

def tables(events, sounds, levels, moves):
    yield "| kind | onset ms | rise ms | length ms | shortest wind-up ms | centroid Hz | beats | trembles | pitch, octaves | true peak dBTP | above the loudest other sound dB |"
    yield "|---|---|---|---|---|---|---|---|---|---|---|"
    margin = margins(events, sounds)
    span = lambda values, form: form % min(values) if form % min(values) == form % max(values) else (form + " to " + form) % (min(values), max(values))
    stems = warnings_of(events, sounds)
    for kind in KINDS:
        xs = [sounds[s] for s in stems[kind]]
        yield "| %s | %s | %s | %s | %.0f | %s | %s | %s | %s | %s | %.1f (%s) |" % (
            kind, span([onset(x) * 1000 for x in xs], "%.1f"), span([rise(x) * 1000 for x in xs], "%.0f"), span([ending(x) * 1000 for x in xs], "%.0f"), budget(events, moves, kind) * TICK * 1000,
            span([centroid(x) for x in xs], "%.0f"), span([beats(x) for x in xs], "%d"), span([ripples(x) for x in xs], "%d"), span([movement(x) for x in xs], "%+.2f"),
            span([levels[s][1] for s in stems[kind]], "%.1f"), margin[kind][0], margin[kind][1][2:-3])
    yield ""
    early = {kind: [look(sounds[s], IDENTIFY) for s in stems[kind]] for kind in KINDS}
    yield "| first 100 ms, dB | " + " | ".join(KINDS) + " |"
    yield "|---|" + "---|" * len(KINDS)
    for one in KINDS:
        row = [max([distance(a, b) for a, b in itertools.combinations(early[one], 2)]) if one == two else min(distance(a, b) for a in early[one] for b in early[two]) for two in KINDS]
        yield "| %s | %s |" % (one, " | ".join("%.1f" % value for value in row))
    for ms in (30, 50, 75, 100, 150):
        yield "separation after %d ms: %.1f" % (ms, separation([[look(sounds[s], ms / 1000) for s in stems[kind]] for kind in KINDS])[0])
    yield ""
    yield "| kind | one sound, no ducking | one sound, ducked | crowd, ducked | second warning |"
    yield "|---|---|---|---|---|"
    for kind, row in masking(events, sounds).items():
        yield "| %s | %.0f%% (%s) | %.0f%% (%s) | %.0f%% | %.0f%% (%s) |" % (kind, row["plain"][0] * 100, row["plain"][1], row["ducked"][0] * 100, row["ducked"][1],
                                                                  row["crowd"] * 100, row["rival"][0] * 100, row["rival"][1])
    yield ""
    yield "| call | voice Hz | strokes | onset ms | length ms |"
    yield "|---|---|---|---|---|"
    for cue in [cue for row in ROWS for cue in events["calls"][row]] + ["Load1", "Load2", "Load3"]:
        xs = [sounds[stem] for _, stem in file_names(events, [cue])]
        voice = span([pitch(x) for x in xs], "%.0f") if cue.startswith("Call") else "-"
        yield "| %s | %s | %s | %s | %s |" % (cue, voice, span([beats(x, 0.015) for x in xs], "%d"), span([onset(x) * 1000 for x in xs], "%.1f"), span([ending(x) * 1000 for x in xs], "%.0f"))
    yield ""
    yield "| cue | files | length s | loudness LUFS | highest true peak dBTP |"
    yield "|---|---|---|---|---|"
    for cue in events["cues"]:
        mine = [stem for _, stem in file_names(events, [cue])]
        yield "| %s | %d | %s | %s | %.1f |" % (cue, len(mine), span([sounds[s].shape[-1] / SR for s in mine], "%.2f"), span([levels[s][0] for s in mine], "%.1f"), max(levels[s][1] for s in mine))


def run(root, table=False):
    """Returns the list of problems."""
    events, moves, sounds, levels = load_events(root), load_moves(root), {}, {}
    for path in (root / "SourceAudio").iterdir():
        if path.suffix in SUFFIXES and path.read_bytes()[:7] == b"version":
            return ["%s: only a Git LFS pointer; run 'git lfs pull' first" % path.name]
    errors = list(check_files(root, events, sounds))
    errors += check_levels(root, events, levels)
    errors += check_events(root, events, moves)
    errors += check_shapes(events, sounds)
    errors += check_small_speakers(events, sounds)
    errors += check_loops(events, sounds)
    errors += check_inside(events, sounds)
    errors += check_runtime(root, events)
    errors += check_timing(events, sounds, moves)
    errors += check_kinds(events, sounds)
    errors += check_margins(events, sounds)
    errors += check_masking(events, sounds)
    errors += check_drum(events, sounds, moves)
    errors += check_people(events, sounds)
    errors += check_orders(events, sounds)
    errors += check_calls(root, events, sounds)
    errors += check_beat(events, sounds)
    errors += check_counts(events, sounds)
    errors += check_twins(root, events, sounds)
    errors += check_steps(events, sounds)
    errors += check_halves(events, sounds)
    if table and len(sounds) == sum(1 for _ in file_names(events)):
        print("\n".join(tables(events, sounds, levels, moves)))
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--table", action="store_true")
    args = parser.parse_args()
    errors = run(args.root, args.table)
    for text in errors:
        print("ERROR  " + text)
    print("audio: %s, %d errors" % ("FAIL" if errors else "PASS", len(errors)))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
