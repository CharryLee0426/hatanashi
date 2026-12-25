#!/usr/bin/env python3
"""How long somebody has played until he had come through the whole game for the first time, read from his save.

  python3 Tools/QA/read_record.py Saved/SaveGames/HataSave.json [--json]

Prints a line for every chapter and one for the game; --json prints the one line that the game itself makes of it (RecordText in Source/HataCore/Private/Ending.cpp).
It only reads. The time is active play until each chapter was cleared for the first time, every run that failed and the ferry between them included; hidden rooms and the time
he was away stand beside it and are in no sum. The record is complete when all five chapters are cleared and the ending has been played to its last line.
Exit status: 0 the record is complete, 1 there is one that is not, 2 this is no save, or a damaged one.
"""
import argparse
import json
import sys
from pathlib import Path

CHAPTERS = 5


def checksum(data):
    value = 14695981039346656037
    for byte in data:
        value = (value ^ byte) * 1099511628211 & (1 << 64) - 1
    return "%016x" % value


def load(data):
    """The profile in the bytes of a save. Raises ValueError for whatever the game would not load either."""
    save = json.loads(data.decode("utf-8"))
    if not isinstance(save, dict) or save.get("game") != "hatanashi" or not isinstance(save.get("profile"), dict):
        raise ValueError("this is no save of the game")
    if save.get("checksum") != checksum(data[:data.rfind(b',"checksum"')]):
        raise ValueError("the save is damaged, or somebody has changed it by hand: its checksum is wrong")
    return save["profile"]


def record(profile):
    ending, run, last = profile.get("ending", ""), profile["run"], profile.get("lastRun", {})
    chapters = []
    for time in profile["times"]:
        name = time["chapter"]
        won = time["cleared"] or ending not in ("", "told") and last.get("victory") and last.get("chapter") == name
        playing = not time["cleared"] and run.get("active") and run.get("chapterId") == name
        chapters.append({"id": name, "cleared": time["cleared"], "seconds": time["active"], "attempts": time["attempts"], "fails": max(0, time["attempts"] - (1 if won or playing else 0)),
                         "hiddenSeconds": time["hidden"], "idleSeconds": time["idle"]})
    chapters.sort(key=lambda c: c["id"])
    return {"game": "hatanashi", "record": "first_clear", "complete": ending == "told" and len(chapters) == CHAPTERS and all(c["cleared"] for c in chapters),
            "byProgram": "flag_played_by_program" in profile["flags"], "seconds": sum(c["seconds"] for c in chapters), "fails": sum(c["fails"] for c in chapters), "chapters": chapters}


def line(value):
    """As the game writes it: seconds with one digit, no spaces."""
    if isinstance(value, dict):
        return "{" + ",".join('"%s":%s' % (key, "%.1f" % one if key.lower().endswith("seconds") else line(one)) for key, one in value.items()) + "}"
    if isinstance(value, list):
        return "[" + ",".join(line(one) for one in value) + "]"
    return json.dumps(value, ensure_ascii=False)


def clock(seconds):
    whole = int(round(seconds))
    return "%d:%02d:%02d" % (whole // 3600, whole // 60 % 60, whole % 60)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("save", type=Path)
    parser.add_argument("--json", action="store_true")
    options = parser.parse_args()
    try:
        found = record(load(options.save.read_bytes()))
    except (OSError, ValueError, KeyError, TypeError) as error:
        print("record: %s: %s" % (options.save, error), file=sys.stderr)
        return 2
    if options.json:
        print(line(found))
    else:
        for one in found["chapters"]:
            print("%s  %s  %d runs, %d failed%s, away %s, hidden rooms %s" % (one["id"], clock(one["seconds"]), one["attempts"], one["fails"], "" if one["cleared"] else ", not cleared yet", clock(one["idleSeconds"]), clock(one["hiddenSeconds"])))
        print("all  %s  %d failed%s%s" % (clock(found["seconds"]), found["fails"], "" if found["complete"] else ", NOT COMPLETE", ", played by a program" if found["byProgram"] else ""))
    return 0 if found["complete"] else 1


if __name__ == "__main__":
    sys.exit(main())
