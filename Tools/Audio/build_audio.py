#!/usr/bin/env python3
"""Renders every cue in SourceAudio/audio_events.json from its recipe and records the files in LICENSES/assets.csv.

  python3 Tools/Audio/build_audio.py              render everything (about 10 seconds)
  python3 Tools/Audio/build_audio.py Parry Block  render only these cues
  python3 Tools/Audio/build_audio.py --check      render in memory and compare with the committed files
  python3 Tools/Audio/build_audio.py --map        write only the event map that the game reads, Content/Data/audio/events.json

Needs numpy, and ffmpeg for the loops: they are stored as FLAC, which loses nothing and takes less room, and so are the short sounds
that say "packed" (those of chapter 5). Everything else is WAV.
The same machine gives the same samples; another CPU or numpy version may round one differently, so --check allows a difference of
2 steps out of 32768. Every sound is computed: no recording is used.
"""
import argparse
import csv
import datetime
import hashlib
import io
import json
import struct
import subprocess
import sys
import tempfile
import wave
import zlib
from pathlib import Path

import numpy as np

import synth
from recipes import RECIPES

ROOT = Path(__file__).resolve().parents[2]
RUNTIME = "Content/Data/audio/events.json"
FIELDS = ["path", "source_url", "author", "licence", "sha256", "date"]
ROOM_TABLES = ("ambience", "music", "beatMusic", "roomGround")
SUFFIXES = (".wav", ".flac")
MAX_LIMITER_DB = 6.0        # more than this flattens the attack: lower the loudness target or soften the recipe
ROUNDING = 2


def load_events(root):
    return json.loads((root / "SourceAudio" / "audio_events.json").read_text(encoding="utf-8"))


def rooms_in_data(root):
    """Room ids of every chapter that has data, by the word that names the chapter: {"ch1": {"room_ch1_dry_well", ...}}."""
    found = {}
    for path in sorted((root / "Content/Data/run").glob("*.json")):
        for chapter in json.loads(path.read_text(encoding="utf-8")).get("chapters", []):
            for room in chapter["rooms"]:
                found.setdefault(room["id"].split("_")[1], set()).add(room["id"])
    return found


def runtime_text(root, events):
    """The part of the map that the game needs: without explanations, without fields only these tools use, and without rows for
    rooms that are not built yet. validate_data.py refuses an id nobody defines; once the room has data, --map brings its rows."""
    rooms = set().union(*rooms_in_data(root).values())
    events = {key: {k: v for k, v in value.items() if not k.startswith("room_") or k in rooms} if key in ROOM_TABLES else value for key, value in events.items()}
    skipped = ("note", "silent", "lufs", "floorTicks", "maxTicks", "notFor", "only", "planned", "packed")

    def trim(value):
        return {k: trim(v) for k, v in value.items() if k not in skipped} if isinstance(value, dict) else value
    lines = ["  %s: %s" % (json.dumps(key), json.dumps(trim(value), ensure_ascii=False)) for key, value in events.items() if key not in skipped]
    return "{\n" + ",\n".join(lines) + "\n}\n"


def write_map(root, events):
    path = root / RUNTIME
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(runtime_text(root, events), encoding="utf-8")


def file_names(events, only=()):
    """Yields (cue, file stem) for every sound that must exist."""
    for cue, spec in events["cues"].items():
        if not only or cue in only:
            for i in range(1, spec["count"] + 1):
                yield cue, "S_%s_%02d" % (cue, i)


def file_of(root, events, cue, stem):
    """Where the sound is kept."""
    spec = events["cues"][cue]
    return root / "SourceAudio" / (stem + (".flac" if spec.get("loop") or spec.get("packed") else ".wav"))


def render(events, cue, stem):
    """Returns 16-bit samples, shaped (frames, channels)."""
    spec = events["cues"][cue]
    rng = np.random.Generator(np.random.PCG64(zlib.crc32(stem.encode())))
    sound, limited = synth.finish(RECIPES[cue](rng), events["buses"][spec["bus"]]["lufs"], spec.get("loop", False))
    if limited > MAX_LIMITER_DB:
        raise RuntimeError("%s: the limiter takes off %.1f dB" % (stem, limited))
    return np.round(np.atleast_2d(sound).T * 32767).astype("<i2")


def wav_bytes(pcm):
    buffer = io.BytesIO()
    with wave.open(buffer, "wb") as out:
        out.setnchannels(pcm.shape[1])
        out.setsampwidth(2)
        out.setframerate(synth.SR)
        out.writeframes(pcm.tobytes())
    return buffer.getvalue()


def flac_bytes(pcm):
    with tempfile.TemporaryDirectory() as temp:
        path = Path(temp) / "loop.flac"                 # not through a pipe: the encoder goes back to the start to write the length
        subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-f", "s16le", "-ar", str(synth.SR), "-ac", str(pcm.shape[1]), "-i", "pipe:0", "-c:a", "flac",
                        "-compression_level", "12", "-map_metadata", "-1", "-fflags", "+bitexact", "-flags:a", "+bitexact", str(path)], input=pcm.tobytes(), check=True)
        return path.read_bytes()


def read_sound(path):
    """(16-bit samples shaped (frames, channels), sample rate) of a WAV or a FLAC file."""
    if path.suffix == ".flac":
        run = subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-i", str(path), "-f", "wav", "-c:a", "pcm_s16le", "-fflags", "+bitexact", "pipe:1"], capture_output=True, check=True)
        data = run.stdout
        channels, rate = struct.unpack("<HI", data[22:28])
        return np.frombuffer(data[data.index(b"data") + 8:], "<i2").reshape(-1, channels), rate       # the length in the header says nothing in a pipe
    with wave.open(str(path), "rb") as source:
        if source.getsampwidth() != 2:
            raise ValueError("%s: %d-bit, not 16-bit" % (path.name, 8 * source.getsampwidth()))
        return np.frombuffer(source.readframes(source.getnframes()), "<i2").reshape(-1, source.getnchannels()), source.getframerate()


def update_licences(root, rendered, wanted):
    """Changes only the rows below SourceAudio/: updates them in place, drops deleted files, adds new ones at the end."""
    path = root / "LICENSES" / "assets.csv"
    lines = path.read_text(encoding="utf-8").splitlines()
    today, seen, kept = datetime.date.today().isoformat(), set(), []

    def row(name, digest, date):
        out = io.StringIO()
        csv.DictWriter(out, FIELDS, lineterminator="").writerow(
            dict(path=name, source_url="", author="Hatanashi project (synthesised by Tools/Audio/recipes.py)", licence="Original", sha256=digest, date=date))
        return out.getvalue()
    for line in lines:
        if line.startswith("SourceAudio/"):
            old = dict(zip(FIELDS, next(csv.reader([line]))))
            name = old["path"]
            if name not in wanted or name in seen:
                continue
            seen.add(name)
            if name in rendered and rendered[name] != old["sha256"]:
                line = row(name, rendered[name], today)
        kept.append(line)
    kept += [row(name, digest, today) for name, digest in rendered.items() if name not in seen]
    path.write_text("\n".join(kept) + "\n", encoding="utf-8")


def compare(root, events, only):
    errors = []
    for cue, stem in file_names(events, only):
        path = file_of(root, events, cue, stem)
        expected = render(events, cue, stem)
        if not path.exists():
            errors.append("%s: missing" % path.name)
            continue
        found = read_sound(path)[0]
        if found.shape != expected.shape:
            errors.append("%s: has shape %s, the recipe gives %s" % (path.name, found.shape, expected.shape))
        elif np.max(np.abs(found.astype(int) - expected)) > ROUNDING:
            errors.append("%s: differs from its recipe" % path.name)
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("cues", nargs="*")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--map", action="store_true")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    events = load_events(args.root)
    mismatch = set(events["cues"]) ^ set(RECIPES) | (set(args.cues) - set(RECIPES))
    if mismatch:
        parser.error("no recipe or no entry in audio_events.json: " + ", ".join(sorted(mismatch)))
    if args.check:
        errors = compare(args.root, events, args.cues)
        for text in errors:
            print("ERROR  " + text)
        print("recipes: %s, %d errors" % ("FAIL" if errors else "PASS", len(errors)))
        return 1 if errors else 0

    write_map(args.root, events)
    if args.map:
        print("wrote " + RUNTIME)
        return 0

    folder, rendered = args.root / "SourceAudio", {}
    wanted = {"SourceAudio/" + file_of(args.root, events, cue, stem).name for cue, stem in file_names(events)}
    for cue, stem in file_names(events, args.cues):
        path, pcm = file_of(args.root, events, cue, stem), render(events, cue, stem)
        if path.suffix == ".wav" or not path.exists() or not np.array_equal(read_sound(path)[0], pcm):        # another encoder would write other bytes for the same samples
            path.write_bytes(wav_bytes(pcm) if path.suffix == ".wav" else flac_bytes(pcm))
        rendered["SourceAudio/" + path.name] = hashlib.sha256(path.read_bytes()).hexdigest()
    for path in folder.iterdir():
        if path.suffix in SUFFIXES and "SourceAudio/" + path.name not in wanted:
            path.unlink()
    update_licences(args.root, rendered, wanted)
    print("rendered %d files, SourceAudio is %.1f MB" % (len(rendered), sum(p.stat().st_size for p in folder.iterdir()) / 1e6))
    return 0


if __name__ == "__main__":
    sys.exit(main())
