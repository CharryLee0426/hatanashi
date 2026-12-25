#!/usr/bin/env python3
"""Compares the numbers in Docs/DESIGN.md with the data they describe, so that the document cannot drift.

  python3 Tools/QA/validate_design.py [--root DIR]

Two kinds of places are read. Tables whose rows begin with an id: every row whose id is in the data must say what the data say, and nothing
that is in the data of a chapter with such a table may be missing from it. Chapters 3 to 5 are checked by themselves as soon as they have
data; the rooms of a chapter wait until its enemies are there as well. And sentences: those of chapters 2 to 5 that hold a number of the rules, with the values that must stand in them. Whoever rewrites one of these
sentences changes the pattern here as well; the script says which one it no longer finds.
What was measured (wins, seconds, runs) is not compared: that is what the tests are for.
Exit status: 0 all the same, 1 differences.
"""
import argparse
import json
import math
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
NUMBER = re.compile(r"-?\d+(?:\.\d+)?")
# The short names of the enemies in the groups of section 5.
SHORT = {"杂": "enemy_ashigaru_swarmer", "枪": "enemy_spear_wall", "冲": "enemy_charger", "弓": "enemy_archer", "铳": "enemy_musketeer", "竹": "enemy_shield_bearer",
         "焙": "enemy_bomber", "剑": "enemy_duelist", "捕": "enemy_grappler", "乱": "enemy_ambusher", "鼓": "enemy_drummer", "僧": "enemy_monk"}
KINDS = {"战斗": "combat", "剧情": "story", "精英": "elite", "休息": "rest", "商店": "shop", "Boss": "boss", "隐藏": "hidden"}
GROUND = {"道": "lane", "掩": "cover", "藏": "hide"}
WARNINGS = {"普通": "normal", "重击": "heavy", "不可挡": "unparryable", "不可闪": "undodgeable", "冲锋": "charge", "投射": "projectile", "无": "none"}
CHINESE = {"一": 1, "二": 2, "两": 2, "三": 3, "四": 4, "五": 5, "六": 6}


def numbers(text):
    return [float(n) for n in NUMBER.findall(text)]


def same(said, real):
    if isinstance(said, (list, tuple)) and isinstance(real, (list, tuple)):
        return len(said) == len(real) and all(same(a, b) for a, b in zip(said, real))
    return abs(said - real) < 0.0005 if isinstance(said, (int, float)) and isinstance(real, (int, float)) else said == real


def plain(value):
    if isinstance(value, (list, tuple)):
        return (" " if any(isinstance(v, (list, tuple)) for v in value) else "/").join(plain(v) for v in value) or "nothing"
    return "%g" % value if isinstance(value, float) else str(value)


class Design:
    def __init__(self, root):
        self.errors, self.waits, self.checked = [], [], 0
        self.text = (root / "Docs/DESIGN.md").read_text(encoding="utf-8")
        self.enemies, self.later, self.bosses, self.chapters, self.boons, self.risks, self.props = {}, [], {}, {}, {}, {}, {}
        data = root / "Content/Data"
        for path in sorted(data.glob("enemies/*.json")):
            document = self.read(path)
            self.enemies.update((e["id"], e) for e in document.get("enemies", []))
            self.later += document.get("later", [])                    # what somebody learns in a later chapter: his moves stand in 3.2 beside those that he has always had
        for path in sorted(data.glob("bosses/*.json")):
            self.bosses.update((b["id"], b) for b in self.read(path).get("bosses", []))
        for path in sorted(data.glob("run/*.json")):
            document = self.read(path)
            self.chapters.update((c["id"], c) for c in document.get("chapters", []))
            self.boons.update((b["id"], b) for b in document.get("boons", []))
            self.risks.update((r["id"], r) for r in document.get("risks", []))
        self.props = {p["tag"]: p for p in self.read(data / "combat/props.json")["props"]}
        self.player = self.read(data / "combat/player_moves.json")
        self.core = root / "Source/HataCore/Private"

    @staticmethod
    def read(path):
        return json.loads(path.read_text(encoding="utf-8"))

    def constant(self, file, name):
        """A number that stands in the rules and not in the data; a list of them when it is one there."""
        found = re.search(r"\b%s(?:\[[^]]*\])?(?: = |\{)([^;]*?)[,;}] *(?:k[A-Z]|//|$)" % name, (self.core / file).read_text(encoding="utf-8"), re.M)
        values = numbers(found.group(1)) if found else []
        if not values:
            self.errors.append("%s: there is no number %s any more; change validate_design.py too" % (file, name))
            return float("nan")
        return values if len(values) > 1 else values[0]

    def section(self, number):
        """The text from the heading "### 4.1 ..." (or "## 4. ...") to the next heading of the same or a higher level."""
        match = re.search(r"^(#{2,3}) %s\.? .*$" % re.escape(number), self.text, re.M)
        if not match:
            self.errors.append("DESIGN.md has no section %s" % number)
            return ""
        rest = self.text[match.end():]
        end = re.search(r"^#{2,%d} " % len(match.group(1)), rest, re.M)
        return rest[:end.start()] if end else rest

    def rows(self, number, first=None):
        """The rows of the tables of a section as lists of cells. `first`: only those whose first cell contains it."""
        found = [[cell.strip() for cell in re.split(r"(?<!\\)\|", line)[1:-1]] for line in self.section(number).splitlines() if line.startswith("|") and not re.fullmatch(r"[|:\- ]+", line)]
        return [r for r in found if r and (first is None or first in r[0])]

    def says(self, where, what, said, real):
        self.checked += 1
        if not same(said, real):
            self.errors.append("%s: %s is %s in DESIGN.md, %s in the data" % (where, what, plain(said), plain(real)))

    # ---- Tables ----

    def body(self, where, enemy, cells):
        """`cells`: the last six of a row of 3.1 and of 3.7."""
        self.says(where, "health/posture/stamina", numbers(cells[0]), [enemy["maxHealth"], enemy["maxPosture"], enemy.get("maxStamina", 100)])
        self.says(where, "the recovery of posture", numbers(cells[1]), [enemy["postureRegenPerSecond"]])
        self.says(where, "stagger/broken", numbers(cells[2]), [enemy["staggerTicks"], enemy["brokenTicks"]])
        self.says(where, "the speed", numbers(cells[3]), [enemy["moveSpeed"]])
        self.says(where, "the turning", numbers(cells[4]), [enemy["turnDegreesPerSecond"]] + ([enemy["tuning"]["aim_turn"]] if "aim_turn" in enemy.get("tuning", {}) else []))
        self.says(where, "the distance", numbers(cells[5]), [enemy["preferredRange"]])

    def names(self):
        for row in self.rows("3.1", "`enemy_"):
            name = row[0].strip("`")
            enemy = self.enemies.get(name)
            if not enemy:
                continue
            where = "3.1 " + name
            self.says(where, "the name", row[1], enemy["displayName"])
            self.says(where, "the cost", numbers(row[4]), [enemy["threatCost"]])
            self.body(where, enemy, row[5:11])
        listed = {row[0].strip("`") for row in self.rows("3.1", "`enemy_")}
        self.missing("3.1", set(self.enemies) - self.first_chapter() - self.allies(), listed)
        costs = {"杂兵": "enemy_ashigaru_swarmer", "枪列": "enemy_spear_wall", "弓手": "enemy_archer", "冲阵武者": "enemy_charger"}
        old = re.search(r"现有四种费用不变：(.*?)。", self.section("3.1"))
        for part in old.group(1).split("、") if old else []:
            who = next(name for word, name in costs.items() if word in part)
            self.says("3.1", "the cost of " + who, numbers(part), [self.enemies[who]["threatCost"]])

    def allies(self):
        """Who fights for the player, and the two who come with the last boss. They stand in 3.7 and in no room."""
        return {name for name in self.enemies if name.startswith("ally_") or name == "enemy_attendant"}

    def friends(self):
        listed, moves = set(), {}
        for row in self.rows("3.7", "`ally_") + self.rows("3.7", "`enemy_"):
            name = row[0].strip("`")
            ally = self.enemies.get(name)
            listed.add(name)
            if not ally:
                self.errors.append("3.7: %s stands in the table and is not in the data" % name)
                continue
            self.says("3.7 " + name, "the name", row[1], ally["displayName"])
            self.says("3.7 " + name, "the brain", row[2].strip("`"), ally["archetype"])
            self.body("3.7 " + name, ally, row[3:9])
        self.missing("3.7", self.allies(), listed)
        for row in self.rows("3.7"):
            found = re.fullmatch(r"`(move_\w+)`", row[1]) if len(row) > 6 else None
            if found:
                moves[found.group(1)] = row
        # Two of them have the same thrust: every one of them is compared with the one row.
        for name in sorted(self.allies()):
            for move in self.enemies[name]["moves"]:
                if move["id"] in moves:
                    self.move("3.7 %s %s" % (name, move["id"]), move, moves[move["id"]][2:6] + [moves[move["id"]][6]])
        self.missing("3.7", {m["id"] for name in self.allies() for m in self.enemies[name]["moves"]}, set(moves))

    def first_chapter(self):
        """Everybody who can stand in a room of chapter 1: he is older than this document."""
        return {name for room in self.chapters.get("ch1", {}).get("rooms", []) for group in [room.get("enemies", [])] + room.get("groups", []) for name in group}

    def missing(self, where, real, listed):
        for name in sorted(real - listed):
            self.errors.append("%s: %s is in the data but in no row of the table" % (where, name))

    def move(self, where, move, cells):
        """`cells`: windows, reach, harm, warning, everything else that is said about it."""
        windows, reach, harm, warning = cells[:4]
        # What stands behind a comma there is about one case more: the last run of a set, a blow that cannot be broken.
        self.says(where, "startup/tracking/active/recovery", numbers(windows.split("，")[0]), [move["startup"], move.get("tracking", 0), move["active"], move["recovery"]])
        if NUMBER.search(harm):
            self.says(where, "damage/posture", numbers(harm.split("，")[0]), [move["damage"], move["postureDamage"]])
            push = re.search(r"推 ([\d.]+) 米", harm)
            if push or move.get("push") and not cells[4]:
                self.says(where, "the push", [float(push.group(1))] if push else [], [move.get("push", 0)])
        elif move.get("damage"):
            self.errors.append("%s: DESIGN.md gives no damage, the data say %g" % (where, move["damage"]))
        self.says(where, "the warning", WARNINGS.get(re.split(r"[·（ +]", warning)[0], warning), move["telegraph"])
        # What the reach consists of is written in words; each word that is there has to be right.
        arc = re.search(r"([\d.]+)°", reach)
        if arc:
            self.says(where, "the angle", [float(arc.group(1))], [move["arcDegrees"]])
        lunge = re.search(r"(前冲|后撤) ([\d.]+) 米", reach)
        if lunge:
            self.says(where, "the lunge", [float(lunge.group(2)) * (-1 if lunge.group(1) == "后撤" else 1)], [move.get("lunge", 0)])
        elif move.get("lunge", 0) < 0:
            self.errors.append("%s: he jumps back %g metres in the data, and DESIGN.md does not say so" % (where, -move["lunge"]))
        speed = re.search(r"([\d.]+) 米/秒", reach)
        if speed and move["telegraph"] == "charge":
            self.says(where, "how fast he runs", [float(speed.group(1))], [move.get("lunge", 0) * 60 / move["active"]])
        elif speed:
            self.says(where, "the speed of the ball", [float(speed.group(1))], [move.get("projectileSpeed", 0)])
        inner = re.search(r"内圈 ([\d.]+) 米", reach)
        if inner or move.get("innerRadius"):
            self.says(where, "the ring inside which nobody is hit", [float(inner.group(1))] if inner else [], [move.get("innerRadius", 0)])
        circle = re.search(r"(?<!内)圈 ([\d.]+) 米", reach)
        if circle:
            self.says(where, "the circle", [float(circle.group(1))], [move.get("blast", {}).get("radius", 0)])
        far = re.search(r"(?:^|[，前] ?)(?:身前 )?([\d.]+) 米(?!/)", re.sub(r"(?:前冲|后撤) [\d.]+ 米|[落点]*圈 [\d.]+ 米|\*\*内圈.*", "", reach))
        if far:
            self.says(where, "the reach", [float(far.group(1))], [move["range"]])

    def moves(self):
        listed, reach = set(), ""
        known = list(self.enemies.values()) + self.later
        for row in self.rows("3.2"):
            if len(row) > 6:
                reach = row[3] = reach if row[3] == "同上" else row[3]
            found = re.fullmatch(r"`(move_\w+)`", row[1]) if len(row) > 6 else None
            owner = next((e for e in known for m in e["moves"] if found and m["id"] == found.group(1)), None)
            if owner:
                move = next(m for m in owner["moves"] if m["id"] == found.group(1))
                listed.add(move["id"])
                self.move("3.2 " + move["id"], move, row[2:6] + [row[6]])
        self.missing("3.2", {m["id"] for e in known if e["id"] not in self.first_chapter() | self.allies() for m in e["moves"]}, listed)

    def boss(self, number, name):
        boss = self.bosses.get(name)
        if not boss:
            return
        first = {"boss_gensai": "玄斋", "boss_genkei": "严景"}.get(name, boss["displayName"])
        for row in self.rows("4", first)[:1]:
            self.says("4 " + name, "health/posture", numbers(row[1]), [boss["maxHealth"], boss["maxPosture"]])
            self.says("4 " + name, "the recovery of posture", numbers(row[2]), [boss["postureRegenPerSecond"]])
            self.says("4 " + name, "stagger/broken", numbers(row[3]), [boss["staggerTicks"], boss["brokenTicks"]])
            self.says("4 " + name, "the speed", numbers(row[4]), [boss["moveSpeed"]])
            self.says("4 " + name, "the turning", numbers(row[5]), [boss["turnDegreesPerSecond"]])
        moves = boss["moves"] + [m for member in boss.get("members", []) for m in member.get("moves", [])]
        listed = set()
        for row in self.rows(number):
            found = re.search(r"`(move_\w+?)(_1)?`(?: 接 `_2`)?", row[0])
            move = next((m for m in moves if found and m["id"] == found.group(1) + (found.group(2) or "")), None)
            if not move or len(row) < 5:
                continue
            listed.add(move["id"])
            parts = row[1].split("→")
            self.move("%s %s" % (number, move["id"]), move, [parts[0]] + row[2:5] + [""])
            follow = move
            for part in parts[1:]:                                     # the rest of the string, each of them one arrow further
                follow = next((m for m in moves if m["id"] == follow.get("next")), None)
                if not follow:
                    self.errors.append("%s %s: DESIGN.md has %d blows in this string, the data have fewer" % (number, move["id"], len(parts)))
                    break
                listed.add(follow["id"])
                self.move("%s %s" % (number, follow["id"]), follow, [part] + row[2:5] + [""])
        self.missing(number, {m["id"] for m in moves}, listed)
        ends = [p["healthBelow"] * 100 for p in boss["phases"]] + [0]
        phases = [r for r in self.rows(number) if len(r) > 1 and re.match(r"[一二三四五] ", r[0]) and re.match(r"\d+–\d+%", r[1])]
        self.says(number, "the number of phases", [len(phases)], [len(boss["phases"])])
        for i, row in enumerate(phases[:len(boss["phases"])]):
            self.says("%s phase %d" % (number, i + 1), "from/to health", numbers(row[1].replace("–", " ")), [round(ends[i], 3), round(ends[i + 1], 3)])
            mechanic = re.search(r"`(\w+)`", row[0])
            if mechanic:
                self.says("%s phase %d" % (number, i + 1), "the mechanic", mechanic.group(1), boss["phases"][i]["mechanic"])

    def group(self, text):
        return [SHORT.get(letter, letter) for letter in text.strip()]

    def rooms(self, number, name):
        chapter = self.chapters.get(name)
        if not chapter:
            return
        rooms, listed = {r["id"]: r for r in chapter["rooms"]}, set()
        # Rooms and enemies come from different branches. Without the enemies nobody knows what a group costs; that an id is wrong is for validate_data.py to say.
        strangers = {e for group in chapter.get("deck", []) + [g for r in rooms.values() for g in r.get("groups", [])] for e in group} - set(self.enemies)
        if strangers:
            self.waits.append("%s: the rooms of %s are not compared yet, the data have no %s" % (number, name, ", ".join(sorted(strangers))))
            return
        for row in self.rows(number, "`room_"):
            room_id = re.search(r"room_\w+", row[0]).group(0)
            room = rooms.get(room_id)
            if not room:
                self.errors.append("%s: %s is not in the data" % (number, room_id))
                continue
            listed.add(room_id)
            where = "%s %s" % (number, room_id)
            self.says(where, "the name", row[1], room["name"])
            self.says(where, "the kind", KINDS.get(re.split(r"[·*† ]", row[2])[0], row[2]), room["kind"])
            self.says(where, "whether it is a beat", "拍" in row[2], bool(room.get("beat")))
            depths = numbers(row[3].replace("–", " "))
            again = [room[key] for key in ("againMin", "againMax") if key in room]         # met a second time in the run: "4，又 8–10"
            self.says(where, "whether he meets it twice in a run", "又" in row[3], bool(again))
            if again and "又" in row[3]:
                self.says(where, "the depth of the second time", [depths[-2], depths[-1]], again)
                depths = depths[:-2]
            self.says(where, "the depth", [depths[0], depths[-1]], [room["depthMin"], room["depthMax"]])
            self.says(where, "the budget", numbers(row[4]), [room["threatBudget"]])
            self.says(where, "the ground", "".join(sorted(row[9].replace("—", "").strip() if room["kind"] not in ("shop", "rest", "boss") else "")),
                      "".join(sorted(short for short, ground in GROUND.items() if ground in room.get("ground", []))))
            if room.get("groups"):
                self.says(where, "the groups", [self.group(g) for g in row[10].split("/")] if row[10] != "—" else [], room["groups"])
            for group in room.get("groups", []):
                cost = sum(self.enemies[e]["threatCost"] for e in group)
                if cost > room["threatBudget"]:
                    self.errors.append("%s: a group costs %d, more than the budget %d" % (where, cost, room["threatBudget"]))
            if room.get("heals"):
                healed = re.search(r"`heals`(?: (\d+))?", row[11])
                self.says(where, "what he gets back at the door", numbers(healed.group(0)) or [room["heals"]] if healed else [], [room["heals"]])
                self.says(where, "whether the words on the door are there", "「%s」" % room.get("healsText") in row[11], True)
            if room.get("sign"):
                self.says(where, "whether DESIGN.md has the sign over the door", "门牌「%s」" % room["sign"] in self.text, True)
            encounter = room.get("encounter")
            if encounter and "`%s`" % encounter["kind"] not in row[11]:
                self.errors.append("%s: DESIGN.md does not name the goal %s" % (where, encounter["kind"]))
        self.missing(number, set(rooms), listed)
        heading = re.search(r"^### %s .*?(\d+) 间[^\n]*`roomsBeforeBoss` (\d+)" % re.escape(number), self.text, re.M)
        if heading:
            self.says(number, "the rooms without the boss, and roomsBeforeBoss", [float(heading.group(1)), float(heading.group(2))], [sum(r["kind"] not in ("boss", "hidden") for r in rooms.values()), chapter["roomsBeforeBoss"]])
        body = self.section(number)
        half = re.search(r"半章：1–(\d+)", body)
        if half and "halfDepth" in chapter:
            self.says(number, "the half of the chapter", [float(half.group(1))], [chapter["halfDepth"]])
        hard = re.search(r"险门、精英打赢回 (\d+)", body)
        if hard:
            self.says(number, "the health after a hard fight", [float(hard.group(1))], [chapter.get("hardHeal", 0)])
        budgets = re.search(r"各层预算 ([\d /]+)", body)
        if budgets and "budgets" in chapter:
            self.says(number, "the budgets of the depths", numbers(budgets.group(1)), chapter["budgets"])
        deck = re.search(r"章牌组 (\d+) 组，按费用：(.*?)。", body)
        if deck and "deck" in chapter:
            self.says(number, "the size of the deck", [float(deck.group(1))], [len(chapter["deck"])])
            said, real = [], sorted((sum(self.enemies[e]["threatCost"] for e in g), sorted(g)) for g in chapter["deck"])
            for part in deck.group(2).split("；"):
                cost = float(re.search(r"（(\d+)）", part).group(1))
                said += [(cost, sorted(self.group(g))) for g in re.sub(r"（\d+）", "", part).split("、")]
            self.says(number, "the deck", sorted(said), real)

    def gifts(self):
        listed = set()
        for row in self.rows("2.8", "`boon_"):
            for name in re.findall(r"boon_\w+", row[0]):
                boon = self.boons.get(name)
                if not boon or len(row) < 4:
                    continue
                listed.add(name)
                self.says("2.8 " + name, "the name", row[1], boon["name"])
                school, rarity = re.match(r"(\S*)\s*(\d)", row[2]).groups()
                self.says("2.8 " + name, "school and rarity", (school + rarity), "%s%d" % (boon["school"], boon["rarity"]))
        self.missing("2.8", {name for name, b in self.boons.items() if b.get("fromChapterId", "ch1") != "ch1"}, listed)
        later = {b["name"]: b for b in self.boons.values() if "laterDescription" in b}
        names = set()
        for row in self.rows("2.8"):
            found = re.match(r"(\S+)（(\S+) (\d)）", row[0])
            if not found or found.group(1) not in later or len(row) != 3:
                continue
            boon = later[found.group(1)]
            names.add(boon["name"])
            for column, member in ((1, "description"), (2, "laterDescription")):
                for number in re.findall(r"\d+(?:\.\d+)?", row[column]):
                    self.checked += 1
                    if not re.search(r"(?<![\d.])%s(?![\d.])" % number, boon[member]):
                        self.errors.append("2.8 %s: DESIGN.md says %s, but the text of the boon (%s) does not" % (boon["id"], number, member))
        for name in sorted(set(later) - names):
            self.errors.append("2.8: %s has other numbers from chapter 2 on, but no row says so" % name)
        third = {b["name"]: b for b in self.boons.values() if "thirdDescription" in b}
        names = set()
        text = self.text[self.text.index("**第三章起再换"):]
        for line in text[:text.index("\n\n", text.index("\n|"))].split("\n"):
            row = [cell.strip() for cell in line.strip("|").split("|")]
            found = re.match(r"(\S+?)(?:（|$)", row[0])
            if len(row) != 3 or not found or found.group(1) not in third:
                continue
            boon = third[found.group(1)]
            names.add(boon["name"])
            for number in re.findall(r"\d+(?:\.\d+)?", row[2]):
                self.checked += 1
                if not re.search(r"(?<![\d.])%s(?![\d.])" % number, boon["thirdDescription"]):
                    self.errors.append("2.8 %s: DESIGN.md says %s, but the text of the boon (thirdDescription) does not" % (boon["id"], number))
        for name in sorted(set(third) - names):
            self.errors.append("2.8: %s has other numbers from chapter 3 on, but no row says so" % name)

    def dangers(self):
        for row in self.rows("1.4", "`risk_"):
            risk = self.risks.get(row[0].strip("`"))
            if risk:
                self.says("1.4 " + risk["id"], "the words on the door", row[1], risk["text"])

    def ranks(self):
        words = {"足轻": "ashigaru", "武士": "samurai", "旗本": "hatamoto", "大将": "taisho"}
        kits = {k["rank"]: k for k in self.player["kits"]}
        kits.update({up["rank"]: up for k in self.player["kits"] for up in k.get("higher", [])})       # who has risen beyond the last kit keeps it
        for row in self.rows("2.1"):
            kit = kits.get(words.get(row[1] if len(row) > 1 else "", ""))
            if kit:
                self.says("2.1 " + row[1], "the health", numbers(row[2]), [kit["maxHealth"]])
        for row in self.rows("1.1"):
            chapter = self.chapters.get("ch%d" % CHINESE.get(row[0][:1], 0))
            if chapter:
                self.says("1.1 " + chapter["id"], "roomsBeforeBoss", numbers(row[2]), [chapter["roomsBeforeBoss"]])

    # ---- Sentences ----

    def sentence(self, number, pattern, real):
        """`pattern` must stand exactly once in the section; its groups are the numbers in it, in Arabic or Chinese figures."""
        found = re.findall(pattern, self.section(number))
        if len(found) != 1:
            self.errors.append("%s: '%s' stands there %d times instead of once; if the sentence has changed, change it in validate_design.py too" % (number, pattern, len(found)))
            return
        said = [found[0]] if isinstance(found[0], str) else list(found[0])
        self.says(number, "'%s'" % pattern, [float(CHINESE.get(one, one)) for one in said], real)

    def sentences(self):
        ch2, gensai = self.chapters.get("ch2"), self.bosses.get("boss_gensai")
        if not ch2 or not gensai:
            return
        t = gensai["tuning"]
        move = {m["id"][len("move_"):]: m for source in list(self.enemies.values()) + [gensai, self.player] for m in source["moves"]}
        room = {r["id"][len("room_ch2_"):]: r for r in ch2["rooms"]}
        guard, warn = room["range"]["encounter"], room["sugino"]["encounter"]
        cannon, brace, shot, pot = move["gensai_cannon"], move["player_spear_brace"], move["musketeer_shot"], move["bomber_throw"]["blast"]
        bearer, gun = self.enemies["enemy_shield_bearer"], self.enemies["enemy_musketeer"]
        keg = self.props["keg"]
        orders = next(up["orders"] for kit in self.player["kits"] for up in kit.get("higher", []) if "orders" in up)
        fights, boons, front = (lambda name: self.constant("RunFights.cpp", name)), (lambda name: self.constant("CombatBoons.cpp", name)), self.constant("Combat.cpp", "kBraceFrontCos")
        steps, each = self.constant("Run.cpp", "kMostSteps"), self.constant("Run.cpp", "kHealthPerStep")

        def percent(name):                       # 1.18 is 18 more, 0.7 is 30 less
            return round(abs(boons(name) - 1) * 100, 3)

        mark, heals, coins, riposte = boons("kMarkBonus"), boons("kMarkHeals"), boons("kFerryCoins"), boons("kRiposteHeals")
        loads = 3 * t["count_ticks"]
        round_ticks = t["ignite_ticks"] + t["volley_ticks"] + t["smoke_ticks"] + loads
        block = shot["postureDamage"] * shot["blockScale"]
        said = [
            ("1.4", r"并回 (\d+) 血；打赢精英房同样回 (\d+)", [ch2["hardHeal"]] * 2),
            ("1.4", r"打赢恢复 (\d+) 点生命", [ch2["hardHeal"]]),
            ("1.4", r"第 (\d) 层以后每层 (\d+)% 让一扇普通战斗门带险", [fights("kRiskFromDepth"), fights("kRiskPercent")]),
            ("1.4", r"剩一半人时响号角 (\d+) 刻，再来 (\d) 点预算", [fights("kHornTicks"), fights("kSecondWaveBudget")]),
            ("1.4", r"失败满 (\d) 次后，每再失败一次血量上限 \+(\d)，至多 \+(\d+)", [self.constant("Run.cpp", "kFailsBefore"), each, steps * each]),
            ("1.4", r"第二章写 (\d+)，等于回满", [room["gun_platform"]["heals"]]),
            ("2.2", r"投射·铁炮（新） \| 可 \| 扣 (\d+) 气力，也涨 (\d+) 架势", [int(block)] * 2),
            ("2.2", r"响 (\d+) 刻，长过无敌的 (\d+) 刻", [t["volley_ticks"], self.player["dodgeIFrames"]]),
            ("2.2", r"闪避（(\d+) 气力）", [self.player["dodgeCost"]]),
            ("2.3", r"起手 (\d+) 刻，正面 (\d+)°，返还 (\d+)/(\d+)，收 (\d+) 刻", [brace["startup"], round(2 * math.degrees(math.acos(front))), brace["damage"], brace["postureDamage"], brace["recovery"]]),
            ("2.3", r"朝瞄准方向飞 (\d+) 米", [pot["kick"]]),
            ("2.3", r"引信 (\d+) 刻，半径 (\d+) 米，(\d+)/(\d+)，敌我都伤", [keg["blast"]["fuse"], keg["blast"]["radius"], keg["damage"], keg["postureDamage"]]),
            ("2.8", r"弹丸或箭在 (\d) 米内擦过后", [boons("kGraze")]),
            ("2.8", r"(\d) 米内没有敌人在起手时，移速 \+(\d+)%，箭、弹丸和爆炸对他的伤害 −(\d+)%", [boons("kGapSight"), percent("kGapPace"), percent("kGapShots")]),
            ("2.8", r"离掩体 ([\d.]+) 米内，气力回复 ×([\d.]+)，受到的伤害 −(\d+)%", [boons("kCoverSide"), boons("kCoverBreathing"), percent("kCoverHurts")]),
            ("2.8", r"对方脚下起火：半径 ([\d.]+) 米，(\d+) 刻，每 (\d+) 刻 (\d+) 伤害", [boons("kFireRadius"), boons("kFireTicks"), boons("kFireEvery"), boons("kFireDamage")]),
            ("2.8", r"踢回的焙烙，半径 ([\d.]+) → ([\d.]+) 米，对敌伤害 \+(\d+)%", [pot["radius"], pot["radius"] + boons("kPotWider"), percent("kPotDamage")]),
            ("2.8", r"对标记的人伤害 \+(\d+)%，标记期间杀死他回 (\d+) 血 \| \+(\d+)%，回 (\d+) 血", [round((mark[0] - 1) * 100), heals[0], round((mark[1] - 1) * 100), heals[1]]),
            ("2.8", r"身上有 (\d+) 文以上时.*?\| 要有 (\d+) 文", coins),
            ("2.8", r"第一次架枪迎击成功回 (\d+) 血", [riposte[1]]),
            ("2.8", r"影缝对首领 (\d+) 秒至多一次，共业还 (\d+)%", [boons("kTrapAgain") / 60, boons("kShared")[1] * 100]),
            ("2.8", r"突击 (\d+) → (\d+) 刻 \|", [orders["charge"]["ticks"], boons("kLongCharge")]),
            ("2.8", r"竹束各挡 (\d+) → (\d+) 次，立 (\d+) → (\d+) 刻", [orders["shield"]["hits"], boons("kDoubleHits"), orders["shield"]["ticks"], boons("kDoubleTime")]),
            ("2.8", r"齐射 (\d+) 刻后再来一轮，伤害减半", [boons("kSecondRound")]),
            ("2.8", r"血量 ≤(\d+)% 时下令，回 (\d+) 血，\*\*首领在场时 (\d+)\*\*", [boons("kCalledBelow") * 100, boons("kCalledHeals"), boons("kCalledBoss")]),
            ("2.8", r"人在场时，他受到的伤害 −(\d+)%，\*\*首领在场时 −(\d+)%\*\*", [percent("kAttended"), percent("kAttendedBoss")]),
            ("2.8", r"本间没下令：伤害 \+(\d+)%，受到的伤害 −(\d+)%；\*\*首领在场时不必攒满，只有伤害 \+(\d+)%\*\*", [percent("kAloneDamage"), percent("kAloneHurt"), percent("kAloneBoss")]),
            ("3.2", r"至少隔 (\d+) 刻一次；离你", [bearer["tuning"]["press_every"]]),
            ("3.2", r"至少隔 (\d+) 刻一次，要站在线上", [bearer["tuning"]["plant_every"]]),
            ("3.2", r"把人推开 (\d+) 米；收招只有头 (\d+) 刻没有盾", [move["shield_press"]["push"], move["shield_press"]["guardOpen"]]),
            ("3.2", r"竹束半径 ([\d.]+) 米", [bearer["cover"]["radius"]]),
            ("3.2", r"线以 (\d+)°/秒跟着你。.*?你在线里 (\d+) 米内起手任何一招；你走进 (\d+) 米；端满 (\d+) 刻", [gun["tuning"]["aim_turn"], gun["tuning"]["fires_at_swing_within"], gun["tuning"]["fires_within"], gun["tuning"]["aim_ticks"]]),
            ("3.2", r"三声，每声 (\d+) 刻：", [move["musketeer_reload"]["startup"] / 3]),
            ("3.2", r"飞 (\d+) 刻，落地引信 (\d+) 刻", [pot["flight"], pot["fuse"]]),
            ("3.2", r"(\d+) 米内被逼近时丢下就跑，引信 (\d+) 刻", [self.enemies["enemy_bomber"]["tuning"]["drop_within"], move["bomber_drop"]["blast"]["fuse"]]),
            ("3.2", r"架势 <(\d+) 的攻击，架势和气力都只算(.)成", [bearer["guardFullFrom"], bearer["guardPostureScale"] * 10]),
            ("3.2", r"竹束本身是掩体，挡 (\d) 发弹丸", [bearer["cover"]["hits"]]),
            ("3.1", r"\*\*竹束手改了三个数\*\*.*?默认 0.4，最多 1），他写 (\d)：", [bearer["guardMoveScale"]]),
            ("3.3", r"找 (\d)–(\d) 米的空地", [self.enemies["enemy_bomber"]["tuning"]["throw_from"], self.enemies["enemy_bomber"]["tuning"]["throw_to"]]),
            ("3.3", r"两名错开 (\d+) 刻", [gun["tuning"]["partner_gap"]]),
            ("3.3", r"硬挡：每发 (\d+) 气力", [int(block)]),
            ("4.1", r"台脚立 3 座火绳架，一座管一列枪，各 (\d+) 架势", [t["rack_posture"]]),
            ("4.1", r"一轮 (\d+) 刻：点火 (\d+)（要打的射道亮线，最后 (\d+) 刻变粗）→ 放 (\d+) → 白烟 (\d+) → 装填 (\d+)，三声，每声 (\d+)。射道里 (\d+)/(\d+)", [round_ticks, t["ignite_ticks"], t["thick_ticks"], t["volley_ticks"], t["smoke_ticks"], loads, t["count_ticks"], t["lane_damage"], t["lane_posture"]]),
            ("4.1", r"自己挨那一轮：血 −(\d+)，架势 \+(\d+)，愣 (\d+) 刻", [t["lane_damage"], t["late_posture"], t["late_ticks"]]),
            ("4.1", r"第一列点火的头 (\d+) 刻", [t["sign_ticks"]]),
            ("4.1", r"点火前 (\d+) 刻内刚有人敲过他的通条，也不给", [t["wary_ticks"]]),
            ("4.1", r"架势只吃 (\d+)%", [gensai["guardPostureScale"] * 100]),
            ("4.1", r"连打第二下的收招（(\d+) 刻）", [move["gensai_ramrod_2"]["guardOpen"]]),
            ("4.1", r"隔着石垛扔的焙烙 \| 同焙烙手：飞 (\d+) 刻，引信 (\d+) 刻 \| ([\d.]+) 米 \| (\d+)/(\d+)", [pot["flight"], pot["fuse"], pot["radius"], t["pot_damage"], t["pot_posture"]]),
            ("4.1", r"整整 (\d+) 刻。", [t["empty_ticks"]]),
            ("4.1", r"短铳只在 (\d)–(\d) 米之间放", [t["pistol_from"], t["pistol_to"]]),
            ("4.1", r"每段开头先空 (\d+) 刻才点第一次火", [t["lead_ticks"]]),
            ("4.1", r"三列错开 (\d+) 刻 \| 每列两条道，空档 (\d+) 刻.*?那一拍就空出来\*\*，空档变 (\d+) 刻", [t["row_gap"], t["row_gap"], 2 * t["row_gap"]]),
            ("4.1", r"每轮 (\d+) 刻，18 米", [t["smoke_ticks"] + loads]),
            ("4.1", r"每 (\d+) 刻冲来一名冲阵武者", [t["runner_every"]]),
            ("4.1", r"引信变白的 (\d+)–(\d+) 刻内打中他 (\d+) 架势（枪重击 (\d+)）", [t["white_from"], t["white_to"], t["misfire_posture"], move["player_spear_heavy"]["postureDamage"]]),
            ("4.1", r"失 (\d+) 血，破防 (\d+) 刻；每放出过一发，下次走火多失 (\d+)，至多多 (\d+)", [t["misfire_damage"], t["misfire_broken_ticks"], t["powder_damage"], t["powder_most"]]),
            ("4.1", r"放炮前 (\d+) 刻脚下亮圈，与炮同一刻；上次走火以后每放出一发，早亮 (\d+) 刻，至多 (\d+) 刻", [t["flash_ticks"], t["flash_sooner"], t["flash_ticks"] + t["flash_measures"] * t["flash_sooner"]]),
            ("4.1", r"他身边 (\d+) 米，前后左右都算，每放出一发宽 (\d+) 米，至多 (\d+) 米", [t["flash_metres"], t["flash_wider"], t["flash_metres"] + t["flash_measures"] * t["flash_wider"]]),
            ("4.1", r"(\d+)/(\d+)，每放出一发 \+(\d+) 血，至多 (\d+) \|", [t["flash_damage"], t["flash_posture"], t["flash_harder"], t["flash_damage"] + t["flash_measures"] * t["flash_harder"]]),
            ("4.1", r"起手 (\d+)，(\d+) 刻变白，白 (\d+) 刻", [cannon["startup"], t["white_from"], t["white_to"] - t["white_from"]]),
            ("4.1", r"再过 (\d+) 刻就响，上次走火以后每放出过一发，多 (\d+) 刻，至多 (\d+) 刻", [t["early_ticks"], t["early_later"], t["early_ticks"] + t["flash_measures"] * t["early_later"]]),
            ("4.1", r"炮口的火光烧他身边的人，头一发 (\d+) 米，以后每放出一发宽 (\d+) 米，至多 (\d+) 米", [t["flash_metres"], t["flash_wider"], t["flash_metres"] + t["flash_measures"] * t["flash_wider"]]),
            ("4.1", r"装填有 (\d+) 刻，抱起大筒", [t["white_from"]]),
            ("4.1", r"收招只有 (\d+) 刻，不再是白打", [cannon["recovery"]]),
            ("4.1", r"至多(.)份：火光宽 (\d+) 米、多烧 (\d+) 血、早亮 (\d+) 刻；两发之间也少歇 (\d+) 刻，(\d+) → (\d+)", [t["flash_measures"], t["flash_wider"], t["flash_harder"], t["flash_sooner"], t["cannon_hurry"], t["cannon_pause"], t["cannon_pause"] - t["flash_measures"] * t["cannon_hurry"]]),
            ("4.1", r"头一发几乎不疼\*\*（(\d+) 血）", [t["flash_damage"]]),
            ("4.1", r"站在他身边要烧掉 (\d+) 血", [t["flash_damage"] + t["flash_measures"] * t["flash_harder"]]),
            ("4.1", r"却有 (\d+) 刻找不到人", [t["cannon_waits"]]),
            ("4.1", r"两次出招之间隔 (\d+) 刻。\n", [t["cannon_rest"]]),
            ("4.1", r"合入足轻的五个恩赐后定为 (\d+)", [gensai["maxHealth"]]),
            ("4.1", r"以后来（(\d+) 刻起），此后每 (\d+) 刻", [t["runner_first"], t["runner_every"]]),
            ("4.1", r"第一发大筒在 (\d+) 刻以后：.*?两发之间也是 (\d+) 刻，上次走火以后每放出一发少 (\d+) 刻，最短 (\d+)。", [t["cannon_pause"], t["cannon_pause"], t["cannon_hurry"], t["cannon_pause"] - t["flash_measures"] * t["cannon_hurry"]]),
            ("4.1", r"躲着不出来 = (\d+) 刻没离开 (\d+) 米；丢过一次还不走，(\d+) 刻后再丢，此后每次早 (\d+) 刻", [t["hide_ticks"], t["hide_metres"], t["hide_again"], t["hide_sooner"]]),
            ("5.1", r"灶棚 \| 休息 \|.*?\| 回 (\d+) \|", [self.constant("Run.cpp", "kRestHeal")]),
            ("5.7", r"在 (\d+) 米圈里站 (\d+) 刻，正好(.)轮齐射", [guard["radius"], guard["ticks"], guard["ticks"] / (sum(guard["round"].values()) + 2 * guard["round"]["count"])]),
            ("5.7", r"(\d) 户，门前按住交互 (\d+) 刻", [warn["of"], self.constant("Encounter.cpp", "kKnockTicks")]),
            ("5.7", r"火把队第 (\d+) 刻到，.*?每 (\d+) 刻点着一处柴垛", [warn["ticks"], warn["every"]]),
            ("5.7", r"敲开 (\d) 户过关；(\d) 户全开", [warn["need"], warn["of"]]),
        ]
        for number, pattern, real in said:
            self.sentence(number, pattern, real)
        # The range teaches the rhythm of Gensai: that is not a number of the document but the promise under it.
        self.says("5.7", "the round at the range", [guard["round"][k] for k in ("ignite", "volley", "smoke", "count")], [t[k + "_ticks"] for k in ("ignite", "volley", "smoke", "count")])

    def sentences_of_chapter_3(self):
        """What the brains of chapter 3 read. A number that the data leave out is the one in the brain, and nobody can compare it."""
        later = next(k["later"] for k in self.player["kits"] if "later" in k)
        self.sentence("2.4", r"\| 窗口 \| (\d+) 刻；", [later["parryWindow"]])
        self.sentence("2.4", r"第一、二章里武士也弹得了刀，那时仍是 (\d+) 刻", [next(k["parryWindow"] for k in self.player["kits"] if "later" in k)])
        twins = self.bosses.get("boss_twins")
        told = {"enemy_ambusher": ("3.3", r"等你背对 (\d+)° 以上；被正眼看满 (\d+) 刻", ("behind_degrees", "seen_ticks")),
                "enemy_grappler": ("3.3", r"走在你和剑客连线的侧面 (\d+)–(\d+)°", ("side_from", "side_to")),
                "enemy_duelist": ("3.3", r"别的剑客退到 (\d+) 米外等.*?甲乙甲，每 (\d+) 刻落一刀", ("waits_at", "pair_beat"))}
        for name, (number, pattern, keys) in told.items():
            tuning = self.enemies.get(name, {}).get("tuning", {})
            if all(key in tuning for key in keys):
                self.sentence(number, pattern, [tuning[key] for key in keys])
        for room in self.chapters.get("ch3", {}).get("rooms", []):
            goal = room.get("encounter", {})
            if goal.get("kind") == "bell":
                self.sentence("5.7", r"跑向钟，(\d+) 刻到 \| 拦下就没有增援；没拦下多来 (\d+) 点预算", [goal["ticks"], goal["budget"]])
            for boon in room.get("offersOneOf", []):
                self.says("6", "whether DESIGN.md promises " + boon, "必含" in self.section("6") and "`%s`" % boon in self.section("6"), True)
        if not twins:
            return
        leaves = {m["id"]: m["leavesIn"] for m in twins["members"] if "leavesIn" in m}
        self.sentence("4.2", r"望在三段的第一刻退下是数据（成员的 `leavesIn` (\d)、`leaveState`）", list(leaves.values()))
        self.says("4.2", "who leaves", ["boss_nozomi"], list(leaves))
        moves = {m["id"]: m for m in twins["moves"]}
        for pattern, name in ((r"起手 (\d+) 刻代替 (\d+)，刀落在哪一刻不变", "move_twin_cut"),):
            self.sentence("4.2", pattern, [moves[name]["startup"] * 1.25, moves[name]["startup"]])
        for name in ("move_twin_cut", "move_twin_cut_2"):
            self.sentence("4.2", r"\| `%s` \|.*挡下算 ([\d.]+) 倍" % name, [moves[name].get("blockScale", 1)])
        tuning, gain = twins["tuning"], next(m for m in self.player["moves"] if m["id"] == self.player["parryMove"])["postureDamage"]
        for pattern, keys in ((r"连着打中同一人 (\d+) 下，中间没有弹开", ("fill_after",)),
                              (r"夹角保持 (\d+)–(\d+)°", ("gap_from", "gap_to")),
                              (r"●0 ○(\d+) ●90，下一串反过来，歇 (\d+) ", ("beat_even", "rest_ticks")),
                              (r"补一刀，落在第 (\d+) 刻", ("empty_cut",))):
            if all(key in tuning for key in keys):
                self.sentence("4.2", pattern, [tuning[key] for key in keys])
        if "same_man" in tuning:
            self.sentence("4.2", r"不是上一次那个人，架势 \+(\d+)；连着弹同一个人只加 ([\d.]+)", [gain, gain * tuning["same_man"]])
        if "beat_long" in tuning and "beat_short" in tuning:
            even, short, long = tuning["beat_even"], tuning["beat_short"], tuning["beat_long"]
            self.sentence("4.2", r"●0 ○(\d+) ●(\d+) ○(\d+)；", [even, even + short, even + short + long])

    def sentences_of_chapter_4(self):
        """The banner of 2.5, the men who hold a ferry, and what the rooms ask for."""
        kit = next((k for k in self.player["kits"] if "banner" in k), None)
        if not kit:
            self.errors.append("2.5: no kit has a banner")
            return
        banner = kit["banner"]
        moves = {m["id"]: m for m in self.player["moves"]}
        plant, pull = moves[banner["plantMove"]], moves[banner["pullMove"]]
        whole = lambda move: move["startup"] + move["active"] + move["recovery"]
        stamina = self.player["staminaRegenPerSecond"]
        self.sentence("2.5", r"\| 输入 \| .*?旗边 ([\d.]+) 米内再点，拔旗；离得更远时按住 (\d+) 刻", [banner["reach"], banner["holdTicks"]])
        self.sentence("2.5", r"\| 插 \| (\d+) 刻；前 (\d+) 刻内挨打就取消", [whole(plant), plant["startup"]])
        self.sentence("2.5", r"\| 圈 \| 半径 ([\d.]+) 米", [banner["radius"]])
        self.sentence("2.5", r"气力回复 (\d+) → (\d+)/秒；挡下时气力与架势都只算 ([\d.]+)；造成的架势 ×([\d.]+)", [stamina, stamina * banner["staminaRegen"], banner["guardShare"], banner["postureShare"]])
        self.sentence("2.5", r"只在旗 (\d+) 米内有 (\d) 名以上没坐下的敌人时生效", [banner["feltWithin"], banner["needs"]])
        self.sentence("2.5", r"\| 耐久 \| (\d) 撑。普通招扫过旗杆（([\d.]+) 米）去 1 撑；重击、冲锋、爆炸去 (\d) 撑", [banner["hits"], banner["poleRadius"], banner["wearHeavy"]])
        self.says("2.5", "what a blast takes from the pole", [banner["wearHeavy"]], [banner["wearBlast"]])
        self.sentence("2.5", r"立即失 (\d+) 气力，(\d+) 刻内不能再立", [banner["fallStamina"], banner["fallCooldown"]])
        self.sentence("2.5", r"\| 拔旗 \| (\d+) 刻，冷却 (\d+) 刻", [whole(pull), banner["pullCooldown"]])
        self.sentence("2.5", r"旗留 (\d+) 刻当诱饵，(\d+) 米内的敌人转去打旗；之后回手，冷却 (\d+) 刻", [banner["decoyTicks"], banner["decoyRadius"], banner["decoyCooldown"]])
        self.sentence("2.5", r"插要 (\d+)/(\d+)/(\d+)，拔要 (\d+)/(\d+)/(\d+)，", [plant["startup"], plant["active"], plant["recovery"], pull["startup"], pull["active"], pull["recovery"]])
        toothless, saburota = self.enemies.get("ally_toothless"), self.enemies.get("ally_saburota")
        if toothless and saburota:
            self.sentence("3.7", r"3.6 米内、离他站的地方 (\d+) 米以内", [toothless["tuning"]["leash"]])
            self.sentence("3.7", r"站在你前面 ([\d.]+) 米、.*?束的半径 ([\d.]+) 米，挡 (\d) 发", [saburota["tuning"]["ahead"], saburota["cover"]["radius"], saburota["cover"]["hits"]])
        for room in self.chapters.get("ch4", {}).get("rooms", []):
            goal = room.get("encounter", {})
            if goal.get("kind") == "hold_banner":
                self.sentence("5.7", r"自己的旗立着、人在圈里，一共 (\d+) 刻；敌人出招、转身和脚步都慢，只有平时的 ([\d.]+)", [goal["ticks"], goal["pace"]])
                self.sentence("5.3", r"目标 `hold_banner`：守旗 (\d+) 刻", [goal["ticks"]])
            if goal.get("kind") == "seize":
                self.sentence("5.7", r"\| `seize` 争旗 \| `\w+` \| 旗边 (\d) 米累计 (\d+) 刻不挨打", [goal["radius"], goal["ticks"]])
            if goal.get("kind") == "rearguard":
                self.sentence("5.7", r"船边 (\d) 人是静态人像，码头 (\d) 米内没有敌人时每 (\d+) 刻有一人", [goal["need"], goal["radius"], goal["every"]])
                self.sentence("5.7", r"敌人每 (\d+) 刻加一波，每波 2 人", [goal["waveEvery"]])
                self.sentence("5.7", r"新抽的和同来的合起来不超过 (\d) 点", [goal["budget"]])

    def sentences_of_chapter_5(self):
        """The baton of 2.6, the monk who reads the list, whom he calls, and what the last boss counts in ticks."""
        orders = next((up["orders"] for k in self.player["kits"] for up in k.get("higher", []) if "orders" in up), None)
        if not orders:
            self.errors.append("2.6: nobody has the baton")
            return
        moves = {m["id"]: m for m in self.player["moves"]}
        given = [moves[orders[key]] for key in ("volleyMove", "chargeMove", "shieldMove")]
        self.says("2.6", "the three orders, one like the other", [m["startup"] for m in given], [given[0]["startup"]] * 3)
        startup = given[0]["startup"]
        volley, charge, shield, man = orders["volley"], orders["charge"], orders["shield"], orders["man"]
        self.sentence("2.6", r"\| 起手 \| (\d+) 刻，可走（×([\d.]+)）", [startup, orders["walk"]])
        self.sentence("2.6", r"\*\*第 (\d+) 刻才算下令。\*\*", [startup])
        self.sentence("2.6", r"\| 齐射 \| [^|]* \| (\d) \| 按下 (\d+) 刻后，瞄准方向 ±(\d+)°、(\d+) 米内最近的 (\d) 人各中一发 (\d+)/(\d+)",
                      [volley["men"], startup + volley["after"], volley["halfAngle"], volley["range"], volley["men"], volley["damage"], volley["posture"]])
        self.sentence("2.6", r"\| 突击 \| [^|]* \| (\d) \| 两人进场，各缠住一名敌人 (\d+) 刻，\*\*把他拉离原位 (\d) 米\*\*；被缠的不占名额，每 (\d+) 刻受 (\d+) 架势",
                      [charge["men"], charge["ticks"], charge["pull"], charge["every"], charge["posture"]])
        self.sentence("2.6", r"\| 护卫 \| [^|]* \| (\d) \| 两人举竹束跟在身前 ±(\d+)°，(\d+) 刻，各挡 (\d) 次", [shield["men"], shield["halfAngle"], shield["ticks"], shield["hits"]])
        self.sentence("2.6", r"\*\*突击从左吉身后 (\d) 米跑上来\*\*", [orders["from"]])
        self.sentence("2.8", r"\| 突击 (\d+) → \d+ 刻 \|", [charge["ticks"]])
        self.sentence("3.7", r"不管是谁：(\d+)/(\d+)，每秒 (\d) 米跑上来，半径 ([\d.]+)", [man["health"], man["posture"], man["speed"], man["radius"]])
        chapter = self.chapters.get("ch5", {})
        run = chapter.get("orders")
        if run:
            self.sentence("2.6", r"\| 次数 \| 每趟 (\d)，上限 (\d)；精英房后 \+(\d)，休息处 \+(\d)；进 Boss 一律 (\d) 次：", [run["start"], run["most"], run["elite"], run["rest"], run["boss"]])
            self.sentence("2.6", r"\| 名单 \| (\d) 人；第四章渡口没让 \d 个人都上船则 (\d) 人", [len(run["men"]) + len(run["more"]), len(run["men"])])
            self.sentence("2.6", r"休息处回来 (\d) 人，下一趟全员归队", [run["restMen"]])
            self.sentence("2.6", r"\*\*场上同时站 (\d) 个敌人，不是 6 个\*\*", [chapter["atOnce"]])
            self.says("2.6", "the names on the list, in their order", re.search(r"- 名单：(.*?)。", self.section("2.6")).group(1).split("、"), [self.enemies.get(one, {}).get("displayName", one) for one in run["men"] + run["more"]])
        attendant = self.enemies.get("enemy_attendant")
        for monk in self.later:
            for move in monk["moves"]:
                if "muster" in move:
                    muster = move["muster"]
                    self.sentence("3.2", r"血空的人躺 (\d+) 刻才算死；念完，最近躺下的一人以 (\d+)% 血站起，每人一次。起手里挨 (\d+) 架势就断", [muster["lies"], muster["share"] * 100, muster["breaks"]])
                    self.sentence("3.2", r"离上一次念完满 (\d+) 刻，才念", [monk["tuning"]["muster_rests"]])
                    self.sentence("3.2", r"\*\*起手从 72 刻改成 (\d+)。\*\*", [move["startup"]])
        if attendant:
            self.sentence("3.7", r"\*\*近习\*\*倒下躺 (\d+) 刻", [attendant["downTicks"]])
        genkei = self.bosses.get("boss_genkei")
        if not genkei:
            return
        t, counter = genkei["tuning"], genkei["counter"]
        own = {m["id"][len("move_genkei_"):]: m for m in genkei["moves"]}
        for pattern, real in (
                (r"枪柄顿地，(\d+) 刻后架住，持续 (\d+) 刻；这时从正面 (\d+)° 打他或撞他，你受 (\d+)/(\d+)", [counter["from"], own["brace"]["active"], 2 * counter["halfAngle"], counter["health"], counter["posture"]]),
                (r"架枪时他转身只有 (\d+)°/秒；引他刺进柱子，卡枪 (\d+) 刻", [t["brace_turn"], own["stuck"]["recovery"]]),
                (r"收架 (\d+) 刻；三连刺后 (\d+) 刻；冲锋被架后 (\d+) 刻", [t["open_brace"], t["open_thrust"], t["open_charge"]]),
                (r"(\d+) 刻内连续三次用同一个键.*?你 \+(\d+) 架势", [t["read_window"], t["read_posture"]]),
                (r"四连收招 (\d+) 刻", [own["cut_4"]["recovery"]]),
                (r"半径 (\d) 米，圈内他架势回复 (\d+)/秒；倒下的 (\d) 名近习 (\d+) 刻后以 (\d+)% 血站起", [t["circle"], t["circle_regen"], genkei["summon"]["count"], t["rise_after"], t["rise_share"] * 100]),
                (r"下一次圈大 (\d) 米，站起来的近习多留(.)成血", [t["circle_step"], t["rise_step"] * 10]),
                (r"或砍旗杆 (\d) 下 \|", [t["pole_hits"]]),
                (r"旗倒他愣 (\d+) 刻", [t["pole_ticks"]]),
                (r"旗立满 (\d+) 刻没人动，他就地重插", [t["stands_ticks"]]),
                (r"再在圈外站满 (\d+) 刻，他就出来一趟", [t["lure_ticks"]]),
                (r"出两刀就收，架势只吃 (\d+)%", [t["circle_posture"] * 100]),
                (r"旗倒以后 (\d+) 刻，他再去插下一面", [t["plants_again"]]),
                (r"倒下的近习躺满 (\d+) 刻，下一道令以前站起来", [t["order_rise"]]),
                (r"三选一.*?克中他愣 (\d+) 刻", [t["beaten_ticks"]]),
                (r"克中 (\d+) 刻；慢答案 (\d+) 刻", [t["beaten_ticks"], t["slow_ticks"]]),
                (r"命中相隔 (\d+) 刻", [t["question_every"]]),
                (r"四问全答对，他愣 (\d+) 刻", [t["answered_ticks"]]),
                (r"串末收招 (\d+) 刻", [t["last_recovery"]]),
                (r"听见自己人被叫到，停 (\d+) 刻", [t["listens_ticks"]]),
                (r"他的刀停 (\d+) 刻，只此一次", [t["asks_ticks"]]),
                (r"克中(.)道、令又用光，他自己提刀过来", [t["comes_himself"]]),
                (r"打在他身上只有六成（`volley_share` ([\d.]+)）", [t["volley_share"]]),
                (r"自己的旗圈里、整个第四段，是 (\d+)°/秒", [t["watch_turn"]]),
                (r"再来时该段血量 ×([\d.]+)", [t["worn_share"]]),
                (r"每段前 (\d+) 刻只出该段一种招", [t["learn_ticks"]])):
            self.sentence("4.4", pattern, real)

    def run(self):
        self.ranks()
        self.dangers()
        self.gifts()
        self.names()
        self.moves()
        self.friends()
        for number, name in (("4.1", "boss_gensai"), ("4.2", "boss_twins"), ("4.3", "boss_higaki"), ("4.4", "boss_genkei")):
            self.boss(number, name)
        for number, name in (("5.1", "ch2"), ("5.2", "ch3"), ("5.3", "ch4"), ("5.4", "ch5")):
            self.rooms(number, name)
        self.sentences()
        self.sentences_of_chapter_3()
        self.sentences_of_chapter_4()
        self.sentences_of_chapter_5()
        return self


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=ROOT)
    design = Design(parser.parse_args().root).run()
    for wait in design.waits:
        print("WAIT   " + wait)
    for error in design.errors:
        print("ERROR  " + error)
    print("design: %s, %d numbers and names compared, %d differ" % ("FAIL" if design.errors else "PASS", design.checked, len(design.errors)))
    return 1 if design.errors else 0


if __name__ == "__main__":
    sys.exit(main())
