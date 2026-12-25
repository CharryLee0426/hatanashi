#!/usr/bin/env python3
"""Whether the player sees whom he fights: puts what -HataViewCheck wrote for the same fights with two cameras side by side.

  python3 Tools/QA/compare_views.py before.csv[,more.csv] after.csv[,more.csv] [--rooms room_a,room_b] [--worst 5]

A picture counts when both files have it, by arena, step and room, and when both played the tape there (-HataViewPlay): only then it is the same
moment. --worst names the moments that became worse most, as arena:step, to look at in a film. HataViewCheck.h says how the files are made.

A camera can show him better at the cost of everything else: by looking down at him it loses the others, and by standing farther off it runs into walls.
So the second table says how steeply it looks, how many of the others are outside the picture, how many of those who are about to strike, and how often a
wall presses the camera in; and rooms where one of these grew by more than 5 points are named below it, however well he can be seen there."""
import argparse
import csv
import sys
from pathlib import Path

HALF = 0.5
SQUEEZED = 0.15         # of the arm
DEARER = 5.0            # points
NEEDS = {"pitch", "men", "men_out", "blows", "blows_out", "squeezed"}


def read(names):
    """(file, arena, step, room) -> the numbers of that picture"""
    found = {}
    for number, name in enumerate(names.split(",")):
        with Path(name).open(encoding="utf-8", newline="") as lines:
            for row in csv.DictReader(lines):
                found[number, int(row["arena"]), int(row["step"]), row["room"]] = {k: float(v) for k, v in row.items() if k not in ("arena", "step", "room")}
    return found


def hidden(one):
    return one["hero"] + one["banner"] >= HALF


def outside(one):
    return one["outside"] >= HALF


def share(rows, test):
    return 100.0 * sum(map(test, rows)) / len(rows) if rows else 0.0


def high(rows, key, part=0.99):
    """the value that only one picture in a hundred goes beyond"""
    values = sorted(abs(one[key]) for one in rows)
    return values[min(len(values) - 1, int(part * len(values)))] if values else 0.0


def mean(rows, key):
    return sum(one[key] for one in rows) / len(rows) if rows else 0.0


def of_all(rows, part, whole):
    """the share of all the men in all the pictures, not of the pictures"""
    count = sum(one[whole] for one in rows)
    return 100.0 * sum(one[part] for one in rows) / count if count else 0.0


def costs(rows):
    return {"others outside": of_all(rows, "men_out", "men"), "blows from outside": of_all(rows, "blows_out", "blows"), "pressed in": share(rows, lambda one: one["squeezed"] > SQUEEZED)}


def cost_line(name, rows):
    cost, broken = costs(rows), [one for one in rows if one["broken"]]
    return "%-30s %6.1f %6.1f | %6d %6.1f | %6d %6.1f | %6.1f" % (name, mean(rows, "pitch"), mean(broken, "pitch"), sum(one["men"] for one in rows), cost["others outside"],
                                                                sum(one["blows"] for one in rows), cost["blows from outside"], cost["pressed in"])


def line(name, rows):
    near = [one for one in rows if one["metres"] < 2.5]
    broken = [one for one in rows if one["broken"]]
    return "%-30s %6d %6.1f %6.1f %6.1f | %6d %6.1f | %5d %6.1f | %5.0f %5.0f %5.1f %5.0f" % (
        name, len(rows), share(rows, hidden), share(rows, lambda one: hidden(one) and one["hero"] < HALF), share(rows, outside), len(near), share(near, hidden), len(broken), share(broken, hidden),
        high(rows, "lens_turn"), high(rows, "lens_way"), high(rows, "stick_off"), high(rows, "stick_turn"))


HEAD = "%-30s %6s %6s %6s %6s | %6s %6s | %5s %6s | %s" % ("room", "seen", "hid %", "by fl.", "out %", "<2.5 m", "hid %", "brok.", "hid %", "p99: turn d/s, way cm/s, stick d, d/s")


COSTS = "%-30s %6s %6s | %6s %6s | %6s %6s | %s" % ("what it costs", "pitch", "brok.", "others", "out %", "blows", "out %", "pressed in %")


def rooms_of(both):
    """each room with its pictures, and all of them together"""
    order = list(dict.fromkeys(key[3] for key in sorted(both)))
    return [(room.replace("room_", ""), [key for key in both if room in (key[3], "all")]) for room in order + ["all"]]


def rows_of(before, after, both, write):
    return [write("%s, %s" % (room, name), [side[key] for key in keys]) for room, keys in rooms_of(both) for name, side in (("before", before), ("after", after))]


def table(before, after, rooms=()):
    both = [key for key in before if key in after and before[key]["same"] == after[key]["same"] == 1 and (not rooms or key[3] in rooms)]
    return [HEAD] + rows_of(before, after, both, line), both


def dearer(before, after, both):
    """what the new camera pays in which room"""
    out = []
    for room, keys in rooms_of(both):
        old, new = costs([before[key] for key in keys]), costs([after[key] for key in keys])
        out += ["DEARER %s: %s %.1f %%, now %.1f %%" % (room, name, old[name], new[name]) for name in old if new[name] > old[name] + DEARER]
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("before")
    parser.add_argument("after")
    parser.add_argument("--rooms", default="")
    parser.add_argument("--worst", type=int, default=0)
    options = parser.parse_args()
    before, after = read(options.before), read(options.after)
    lines, both = table(before, after, [room for room in options.rooms.split(",") if room])
    if not both:
        sys.exit("no picture is in both")
    print("\n".join(lines))
    if all(NEEDS <= row.keys() for side in (before, after) for row in side.values()):       # files from before 2026-12-26 do not say it
        print("\n".join([COSTS] + rows_of(before, after, both, cost_line) + dearer(before, after, both)))
    else:
        print("what it costs is not in these files: measure them once more")
    print("%d of %d and %d pictures are the same moment" % (len(both), len(before), len(after)))
    if options.worst:
        worse = sorted(both, key=lambda key: before[key]["hero"] + before[key]["banner"] - after[key]["hero"] - after[key]["banner"])
        for key in worse[:options.worst]:
            print("%s %d:%d, frame %d and %d: hidden %.2f, now %.2f, at %.1f m" % (key[3], key[1], key[2], before[key]["frame"], after[key]["frame"], before[key]["hero"] + before[key]["banner"],
                                                                                   after[key]["hero"] + after[key]["banner"], after[key]["metres"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
