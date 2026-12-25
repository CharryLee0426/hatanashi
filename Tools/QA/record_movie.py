#!/usr/bin/env python3
"""Films an unattended run of the packaged game. Needs ffmpeg.

  python3 Tools/QA/record_movie.py Dist/Mac-Development/<app> boss out/boss.mp4 [--seed 3] [--size 1280x720]

The game plays in fixed steps and keeps every second frame, so the film has 30 frames for each second of play however long the
machine needs. It has no sound, and it is not evidence of the frame rate."""
import argparse
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "Build/Scripts"))
import package   # noqa: E402


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("app", type=Path)
    parser.add_argument("script", choices=[name for name in package.AUTOPLAY if name != "save"])
    parser.add_argument("film", type=Path)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--size", default="1280x720")
    parser.add_argument("--timeout", type=int, default=5400)
    parser.add_argument("--with", dest="more", action="append", default=[], metavar="OPTION", help="one more option for the game, such as --with=-HataAutoplayFerry=stay")
    options = parser.parse_args()
    width, height = options.size.split("x")
    game = options.app
    if game.suffix == ".app":
        game = game / "Contents/MacOS" / game.stem.split("-")[0]
    if not game.is_file():
        sys.exit("no game at %s" % game)
    options.film.parent.mkdir(parents=True, exist_ok=True)
    log = options.film.with_suffix(".log")
    for attempt in (1, 2):
        with log.open("wb") as out:
            code = subprocess.run([str(game), "-HataAutoplay=" + options.script, "-HataAutoplayFast", "-HataMovie", "-HataSeed=%d" % options.seed, "-windowed",
                                   "-ResX=" + width, "-ResY=" + height, "-ForceRes", "-nosound", "-stdout", "-FullStdOutLogOutput", "-unattended"] + options.more,
                                  stdout=out, stderr=subprocess.STDOUT, timeout=options.timeout).returncode
        if log.stat().st_size:                   # else it died before its first line, which 5.8.4 sometimes does, see package.py
            break
    text = re.sub(r"(HATA_AUTOPLAY PICTURE \w+ \d+/\d+) .*", r"\1", log.read_text("utf-8", "replace"))   # they would fill the log
    log.write_text(text, "utf-8")
    folder = re.search(r"HATA_MOVIE START (.+?)\s*$", text, re.MULTILINE)
    reason = package.judge_autoplay([text], code, False)
    print("run: " + (reason or "PASS"))
    if not folder:
        sys.exit("the game made no pictures, see %s" % log)
    pictures = Path(folder.group(1))
    count = len(list(pictures.glob("*.jpg")))
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-framerate", "30", "-i", str(pictures / "%06d.jpg"), "-c:v", "libx264", "-crf", "21", "-preset", "medium",
                    "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(options.film)], check=True)
    shutil.rmtree(pictures)
    print("film: %s, %d pictures, %.0f s, %.0f MB" % (options.film, count, count / 30, options.film.stat().st_size / 1e6))
    return 1 if reason else 0


if __name__ == "__main__":
    sys.exit(main())
