#include "Hata/Narrative.h"
#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace hata {

namespace {

constexpr std::size_t kNone = static_cast<std::size_t>(-1);

bool Contains(const std::vector<std::string>& items, std::string_view item) {
    return std::find(items.begin(), items.end(), item) != items.end();
}

bool StartsWith(std::string_view text, std::string_view prefix) { return text.substr(0, prefix.size()) == prefix; }

// Facts are conditions computed on the spot instead of being stored in the save.
constexpr std::string_view kLastVictory = "fact_last_victory", kVeteranBeaten = "fact_veteran_beaten", kHelpingHand = "fact_helping_hand";

// Clues count from the moment they are found, before the run that found them has ended.
bool Holds(std::string_view flag, const Profile& profile, const RunSummary& last) {
    if (flag == kLastVictory) return last.victory;
    if (flag == kVeteranBeaten) return last.killerBeaten;
    if (flag == kHelpingHand) return (profile.run.active ? profile.run.help : last.help) > 0.0f;
    return profile.HasFlag(flag) || Contains(profile.run.foundClues, flag) || Contains(last.foundClues, flag);
}

// The run being played, else the run that just ended, else the newest chapter, else the start of the story.
std::string_view CurrentChapter(const Profile& profile, const RunSummary& last) {
    if (profile.run.active && !profile.run.chapterId.empty()) return profile.run.chapterId;
    if (!last.chapterId.empty()) return last.chapterId;
    if (!profile.unlockedChapters.empty()) return profile.unlockedChapters.back();
    return "ch1";
}

int PhasesPassed(const Profile& profile, std::string_view chapter) {
    for (const auto& [id, passed] : profile.bossPhasesPassed) if (id == chapter) return passed;
    return 0;
}

constexpr std::string_view kAnyOrder = "any";

// What a scene is about besides the history: a phase of the boss, or an order.
struct About { int phase = 0; const OrderTalk* talk = nullptr; };

bool Applies(const LineDef& line, const Profile& profile, const RunSummary& last, const About& about) {
    const int depth = profile.run.active ? profile.run.depth : last.depth;
    if (profile.deaths < line.minDeaths || profile.deaths > line.maxDeaths) return false;
    if (depth < line.minDepth || depth > line.maxDepth || profile.rank < line.minRank) return false;
    if (!line.roomIds.empty() && !Contains(line.roomIds, profile.run.roomId)) return false;
    if (!line.killedBy.empty() && line.killedBy != last.killedBy) return false;
    if (!line.chapter.empty() && line.chapter != CurrentChapter(profile, last)) return false;
    if (line.minChapterFails > 0 && ChapterFails(profile, CurrentChapter(profile, last)) < line.minChapterFails) return false;       // `chapter` is the present one by now, or empty
    if (line.minPhasesPassed > 0 && PhasesPassed(profile, CurrentChapter(profile, last)) < line.minPhasesPassed) return false;
    if (line.phase > 0 && line.phase != about.phase) return false;
    if (!line.order.empty() && (!about.talk || about.talk->order == OrderKind::None || (line.order != kAnyOrder && line.order != NameOf(about.talk->order)))) return false;
    if (!line.man.empty()) {
        if (StartsWith(line.scene, "order_") && (!about.talk || !Contains(about.talk->men, line.man))) return false;
        if (const int falls = FallsOf(profile, line.man); falls < line.minFalls || falls > line.maxFalls) return false;
    }
    for (const auto& flag : line.needsFlags) if (!Holds(flag, profile, last)) return false;
    for (const auto& flag : line.blocksFlags) if (Holds(flag, profile, last)) return false;
    return true;
}

// For each line, the index its next link points to, or kNone.
std::vector<std::size_t> ResolveLinks(const std::vector<LineDef>& lines) {
    std::unordered_map<std::string_view, std::size_t> byId;
    for (std::size_t i = 0; i < lines.size(); ++i) byId.emplace(lines[i].id, i);
    std::vector<std::size_t> links(lines.size(), kNone);
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].next.empty()) continue;
        if (const auto found = byId.find(lines[i].next); found != byId.end()) links[i] = found->second;
    }
    return links;
}

bool Reaches(const std::vector<std::size_t>& links, std::size_t from, std::size_t to) {
    for (std::size_t steps = 0; steps < links.size(); ++steps) {
        from = links[from];
        if (from == kNone) return false;
        if (from == to) return true;
    }
    return false;
}

// Marks lines that only continue a conversation. In a loop with no way in, the first line in file order still opens it.
std::vector<bool> FindContinuations(const std::vector<std::size_t>& links) {
    std::vector<bool> continues(links.size(), false);
    for (std::size_t from = 0; from < links.size(); ++from) {
        const std::size_t to = links[from];
        if (to != kNone && (from < to || !Reaches(links, to, from))) continues[to] = true;
    }
    return continues;
}

constexpr std::string_view kScenes[] = {"hub", "intro", "boss_intro", "boss_defeat", "room", "room_before", "ending", "room_enter", "encounter_left", "encounter_door", "encounter_bell", "encounter_settled", "encounter_opened",
    "encounter_order", "encounter_ordered", "encounter_boarded", "encounter_full", "encounter_fallen", "encounter_seized", "field_yours", "field_his", "field_fallen", "boss_phase", "veteran",
    "order_given", "order_answer", "order_wasted", "order_none", "order_fallen", "boss_reads", "boss_asks", "boss_orders", "boss_listens", "ending_names", "ending_stroke", "ending_river", "ending_home", "ending_ship"};
constexpr std::string_view kSaidAside[] = {"room_enter", "encounter_left", "encounter_door", "encounter_bell", "encounter_settled", "encounter_opened",
    "encounter_order", "encounter_ordered", "encounter_boarded", "encounter_full", "encounter_fallen", "encounter_seized", "field_yours", "field_his", "field_fallen", "boss_phase", "veteran",
    "order_given", "order_answer", "order_wasted", "order_none", "order_fallen", "boss_reads", "boss_asks", "boss_orders", "boss_listens"};      // nobody waits for a key
constexpr std::string_view kRanks[] = {"peasant", "ashigaru", "samurai", "hatamoto", "taisho"};   // in the order of Rank

bool ReadString(const JsonValue& value, std::string& out) {
    if (value.kind != JsonValue::Kind::String) return false;
    out = value.string;
    return true;
}
bool ReadStrings(const JsonValue& value, std::vector<std::string>& out) {
    if (value.kind != JsonValue::Kind::Array) return false;
    for (const auto& item : value.array) {
        if (item.kind != JsonValue::Kind::String || item.string.empty()) return false;
        out.push_back(item.string);
    }
    return true;
}
bool ReadInt(const JsonValue& value, int& out) {
    constexpr double limit = 1 << 30;
    if (value.kind != JsonValue::Kind::Number || !(value.number >= -limit && value.number <= limit)) return false;
    out = static_cast<int>(value.number);
    return static_cast<double>(out) == value.number;
}
bool ReadBool(const JsonValue& value, bool& out) {
    out = value.boolean;
    return value.kind == JsonValue::Kind::Bool;
}
bool ReadRank(const JsonValue& value, Rank& out) {
    const auto found = std::find(std::begin(kRanks), std::end(kRanks), value.string);
    if (value.kind != JsonValue::Kind::String || found == std::end(kRanks)) return false;
    out = static_cast<Rank>(found - std::begin(kRanks));
    return true;
}

// Unknown members are errors: a misspelt condition would otherwise silently show a line at the wrong time.
Result ReadLine(const JsonValue& json, LineDef& line) {
    if (json.kind != JsonValue::Kind::Object) return Result::Fail("a line must be an object");
    line.id = json.Str("id", "");
    if (line.id.empty()) return Result::Fail("a line has no id");
    for (const auto& [key, value] : json.object) {
        bool good = false;
        if (key == "id") good = ReadString(value, line.id);
        else if (key == "speaker") good = ReadString(value, line.speaker);
        else if (key == "text") good = ReadString(value, line.text);
        else if (key == "scene") good = ReadString(value, line.scene);
        else if (key == "killedBy") good = ReadString(value, line.killedBy);
        else if (key == "chapter") good = ReadString(value, line.chapter);
        else if (key == "next") good = ReadString(value, line.next);
        else if (key == "needsFlags") good = ReadStrings(value, line.needsFlags);
        else if (key == "blocksFlags") good = ReadStrings(value, line.blocksFlags);
        else if (key == "setsFlags") good = ReadStrings(value, line.setsFlags);
        else if (key == "minDeaths") good = ReadInt(value, line.minDeaths);
        else if (key == "maxDeaths") good = ReadInt(value, line.maxDeaths);
        else if (key == "priority") good = ReadInt(value, line.priority);
        else if (key == "roomIds") good = ReadStrings(value, line.roomIds) && !line.roomIds.empty();
        else if (key == "minDepth") good = ReadInt(value, line.minDepth);
        else if (key == "maxDepth") good = ReadInt(value, line.maxDepth);
        else if (key == "minChapterFails") good = ReadInt(value, line.minChapterFails) && line.minChapterFails >= 1;        // 0 would say nothing
        else if (key == "minPhasesPassed") good = ReadInt(value, line.minPhasesPassed) && line.minPhasesPassed >= 1;
        else if (key == "phase") good = ReadInt(value, line.phase) && line.phase >= 1;
        else if (key == "order") good = ReadString(value, line.order) && (line.order == "volley" || line.order == "charge" || line.order == "shield" || line.order == kAnyOrder);
        else if (key == "man") good = ReadString(value, line.man) && StartsWith(line.man, "ally_");
        else if (key == "minFalls") good = ReadInt(value, line.minFalls) && line.minFalls >= 1;
        else if (key == "maxFalls") good = ReadInt(value, line.maxFalls) && line.maxFalls >= 0;
        else if (key == "minRank") good = ReadRank(value, line.minRank);
        else if (key == "afterFight") good = ReadBool(value, line.afterFight);
        else if (key == "repeatable") good = ReadBool(value, line.repeatable);
        else if (key == "write") good = ReadString(value, line.write) && StartsWith(line.write, "write_");
        else if (key == "sound") good = ReadString(value, line.sound) && !line.sound.empty();
        else if (key == "note") good = value.kind == JsonValue::Kind::String;   // staging direction for people, not shown
        else return Result::Fail(line.id + ": unknown member '" + key + "'");
        if (!good) return Result::Fail(line.id + ": '" + key + "' has the wrong type or value");
    }
    if (line.speaker.empty() || line.text.empty()) return Result::Fail(line.id + ": speaker and text are required");
    if (std::find(std::begin(kScenes), std::end(kScenes), line.scene) == std::end(kScenes)) return Result::Fail(line.id + ": unknown scene '" + line.scene + "'");
    if (line.minDeaths > line.maxDeaths) return Result::Fail(line.id + ": minDeaths is above maxDeaths");
    if (line.minDepth > line.maxDepth) return Result::Fail(line.id + ": minDepth is above maxDepth");
    if (line.afterFight && line.roomIds.empty()) return Result::Fail(line.id + ": afterFight needs roomIds, or nothing can check that there was a fight");
    if (!line.write.empty() && std::find(std::begin(kSaidAside), std::end(kSaidAside), line.scene) != std::end(kSaidAside)) return Result::Fail(line.id + ": nobody can write in the scene " + line.scene + ", the fight goes on");
    if (line.phase && line.scene != "boss_phase") return Result::Fail(line.id + ": phase means nothing outside the scene boss_phase");
    if (!line.order.empty() && !StartsWith(line.scene, "order_") && line.scene != "boss_orders" && line.scene != "boss_listens") return Result::Fail(line.id + ": order means nothing outside the order_ scenes, boss_orders and boss_listens");
    if (line.order == kAnyOrder && line.scene != "boss_listens") return Result::Fail(line.id + ": there is always an order in the scene " + line.scene + ", so 'any' says nothing");
    if (line.scene == "order_answer" && line.man.empty()) return Result::Fail(line.id + ": somebody answers, so it needs man");
    if (line.minFalls > line.maxFalls) return Result::Fail(line.id + ": minFalls is above maxFalls");
    if (line.man.empty() && (line.minFalls > 0 || line.maxFalls < LineDef{}.maxFalls)) return Result::Fail(line.id + ": minFalls and maxFalls need man, or nobody knows whose");
    for (const auto& room : line.roomIds) if (!StartsWith(room, "room_")) return Result::Fail(line.id + ": '" + room + "' is not a room id");
    for (const auto* flags : {&line.needsFlags, &line.blocksFlags}) {
        for (const auto& flag : *flags) {
            if (StartsWith(flag, "fact_") && flag != kLastVictory && flag != kVeteranBeaten && flag != kHelpingHand) return Result::Fail(line.id + ": unknown fact '" + flag + "'");
            if (StartsWith(flag, "room_")) return Result::Fail(line.id + ": '" + flag + "' is a room, not a flag; use roomIds");
        }
    }
    for (const auto& flag : line.setsFlags) if (StartsWith(flag, "fact_")) return Result::Fail(line.id + ": facts are computed and cannot be set");
    return {};
}

}  // namespace

// Appends, so that several chapter files share one list. On failure `out` is left as it was.
Result LoadLines(const JsonValue& json, std::vector<LineDef>& out) {
    const JsonValue* items = json.Find("lines");
    if (!items || items->kind != JsonValue::Kind::Array) return Result::Fail("expected an object with a 'lines' array");
    std::vector<LineDef> all = out;
    for (const auto& item : items->array) {
        LineDef line;
        if (Result read = ReadLine(item, line); !read.ok) return read;
        all.push_back(std::move(line));
    }
    std::unordered_map<std::string_view, std::size_t> ids;
    for (std::size_t i = 0; i < all.size(); ++i) if (!ids.emplace(all[i].id, i).second) return Result::Fail(all[i].id + ": duplicate id");
    const std::vector<std::size_t> links = ResolveLinks(all);
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].next.empty()) continue;
        if (links[i] == kNone) return Result::Fail(all[i].id + ": next line '" + all[i].next + "' does not exist");
        if (all[links[i]].scene != all[i].scene) return Result::Fail(all[i].id + ": next line '" + all[i].next + "' is in another scene");
        if (Reaches(links, i, i)) return Result::Fail(all[i].id + ": next links form a loop");
    }
    out = std::move(all);
    return {};
}

Result LoadChapterStory(const JsonValue& json, std::vector<ChapterStory>& out) {
    const JsonValue* story = json.Find("story");
    if (!story) return {};
    if (story->kind != JsonValue::Kind::Object) return Result::Fail("story: must be an object");
    ChapterStory read;
    const auto isObject = [](const JsonValue& v) { return v.kind == JsonValue::Kind::Object && !v.object.empty(); };
    for (const auto& [key, value] : story->object) {
        bool good = false;
        if (key == "chapter") good = ReadString(value, read.chapter);
        else if (key == "goalFlag") good = ReadString(value, read.goalFlag) && StartsWith(read.goalFlag, "flag_");
        else if (key == "goal") good = ReadString(value, read.goal);
        else if (key == "nextGoalFlag") good = ReadString(value, read.nextGoalFlag) && StartsWith(read.nextGoalFlag, "flag_");
        else if (key == "nextGoal") good = ReadString(value, read.nextGoal);
        else if (key == "setOut") good = ReadString(value, read.setOut);
        else if (key == "setOutAgain") good = ReadString(value, read.setOutAgain);
        else if (key == "unmaskLine") good = ReadString(value, read.unmaskLine);
        else if (key == "revealLine") good = ReadString(value, read.revealLine);
        else if (key == "turnLine") good = ReadString(value, read.turnLine);
        else if (key == "darkLine") good = ReadString(value, read.darkLine);
        else if (key == "walkUp") good = ReadStrings(value, read.walkUp);
        else if (key == "fallenLines") good = ReadStrings(value, read.fallenLines);
        else if (key == "fleeLines") good = ReadStrings(value, read.fleeLines);
        else if (key == "pageLines") good = ReadStrings(value, read.pageLines);
        else if (key == "bossSpeakers") {
            good = isObject(value);
            for (const auto& [name, body] : value.object) { int index = 0; good = good && ReadInt(body, index) && index >= 0; read.bossSpeakers.emplace_back(name, index); }
        } else if (key == "leaves") {
            good = isObject(value);
            for (const auto& [flag, who] : value.object) { good = good && StartsWith(flag, "flag_") && ReadString(who, read.leaves.emplace_back(flag, "").second); }
        } else if (key == "gone") {
            good = isObject(value);
            for (const auto& [flag, who] : value.object) { auto& names = read.gone.emplace_back(flag, std::vector<std::string>{}).second; good = good && StartsWith(flag, "flag_") && ReadStrings(who, names) && !names.empty(); }
        } else if (key == "clues") {
            good = isObject(value);
            for (const auto& [clue, words] : value.object) {
                ClueWords& one = read.clues.emplace_back();
                one = {clue, words.Str("look", ""), words.Str("found", "")};
                good = good && StartsWith(clue, "clue_") && isObject(words) && words.object.size() == static_cast<std::size_t>(!one.look.empty()) + static_cast<std::size_t>(!one.found.empty());
            }
        } else return Result::Fail("story: unknown member '" + key + "'");
        if (!good) return Result::Fail("story: '" + key + "' has the wrong type or value");
    }
    if (read.chapter.empty() || read.setOut.empty() || read.setOutAgain.empty()) return Result::Fail("story: chapter, setOut and setOutAgain are required");
    if (read.goal.empty() != read.goalFlag.empty()) return Result::Fail("story: goal and goalFlag only go together");
    if (read.nextGoal.empty() != read.nextGoalFlag.empty()) return Result::Fail("story: nextGoal and nextGoalFlag only go together");
    if (!read.nextGoal.empty() && (read.goal.empty() || read.nextGoalFlag == read.goalFlag)) return Result::Fail("story: nextGoal follows a goal, and has a flag of its own");
    for (const auto& other : out) if (other.chapter == read.chapter) return Result::Fail("story: " + read.chapter + " has one already");
    out.push_back(std::move(read));
    return {};
}

std::string GoalNow(const ChapterStory& story, const Profile& profile) {
    if (story.goalFlag.empty() || !profile.HasFlag(story.goalFlag) || profile.HasFlag("flag_" + story.chapter + "_cleared")) return {};
    return !story.nextGoalFlag.empty() && profile.HasFlag(story.nextGoalFlag) ? story.nextGoal : story.goal;
}

void LeaveOutTheGone(std::vector<LineDef>& lines, const std::vector<ChapterStory>& stories) {
    const std::vector<std::size_t> links = ResolveLinks(lines);
    const std::vector<bool> continues = FindContinuations(links);
    for (std::size_t head = 0; head < lines.size(); ++head) {
        if (lines[head].scene != "hub" || continues[head]) continue;
        for (const ChapterStory& story : stories) for (const auto& [flag, names] : story.gone) {
            bool speaks = false;
            std::size_t i = head;
            for (std::size_t steps = 0; i != kNone && steps < lines.size() && !speaks; ++steps, i = links[i]) speaks = Contains(names, lines[i].speaker);
            if (speaks && !Contains(lines[head].blocksFlags, flag)) lines[head].blocksFlags.push_back(flag);
        }
    }
}

bool IsGone(const std::vector<ChapterStory>& stories, const Profile& profile, std::string_view speaker) {
    for (const ChapterStory& story : stories) for (const auto& [flag, names] : story.gone) if (profile.HasFlag(flag) && Contains(names, speaker)) return true;
    return false;
}

namespace {

std::vector<const LineDef*> Select(const std::vector<LineDef>& lines, const Profile& profile, const RunSummary& last, std::string_view scene, const About& about) {
    const std::vector<std::size_t> links = ResolveLinks(lines);
    const std::vector<bool> continues = FindContinuations(links);

    // seenLines is ordered by when a line was last heard, so the fallback is the bark the player heard longest ago.
    std::size_t fresh = kNone, stale = kNone, staleHeard = kNone;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const LineDef& line = lines[i];
        if (line.scene != scene || continues[i] || !Applies(line, profile, last, about)) continue;
        const auto seen = std::find(profile.seenLines.begin(), profile.seenLines.end(), line.id);
        if (seen == profile.seenLines.end()) {
            if (fresh == kNone || line.priority > lines[fresh].priority) fresh = i;
        } else if (line.repeatable) {
            const std::size_t heard = static_cast<std::size_t>(seen - profile.seenLines.begin());
            if (stale == kNone || heard < staleHeard) { stale = i; staleHeard = heard; }
        }
    }

    std::vector<const LineDef*> shown;
    std::vector<bool> visited(lines.size(), false);
    // A continuation whose conditions fail is skipped, not a full stop: this lets one reply inside a talk be optional.
    for (std::size_t i = fresh != kNone ? fresh : stale; i != kNone && !visited[i]; i = links[i]) {
        visited[i] = true;
        const LineDef& line = lines[i];
        if (!line.repeatable && Contains(profile.seenLines, line.id)) continue;
        if (Applies(line, profile, last, about)) shown.push_back(&line);
    }
    return shown;
}

}  // namespace

std::vector<const LineDef*> SelectScene(const std::vector<LineDef>& lines, const Profile& profile, const RunSummary& last, std::string_view scene, int phase) { return Select(lines, profile, last, scene, {phase, nullptr}); }
std::vector<const LineDef*> SelectScene(const std::vector<LineDef>& lines, const Profile& profile, const RunSummary& last, std::string_view scene, const OrderTalk& about) { return Select(lines, profile, last, scene, {0, &about}); }

void MarkSeen(const std::vector<const LineDef*>& shown, Profile& profile) {
    for (const LineDef* line : shown) {
        if (!line) continue;
        profile.seenLines.erase(std::remove(profile.seenLines.begin(), profile.seenLines.end(), line->id), profile.seenLines.end());
        profile.seenLines.push_back(line->id);
        for (const auto& flag : line->setsFlags) profile.SetFlag(flag);
    }
}

std::vector<TalkHolder> GroupByHolder(const std::vector<LineDef>& lines, std::string_view scene, std::string_view hero, const std::vector<std::string>& known) {
    const std::vector<std::size_t> links = ResolveLinks(lines);
    const std::vector<bool> continues = FindContinuations(links);
    std::vector<TalkHolder> holders;
    for (std::size_t head = 0; head < lines.size(); ++head) {
        if (lines[head].scene != scene || continues[head]) continue;
        std::vector<std::size_t> talk;
        for (std::size_t i = head; i != kNone && std::find(talk.begin(), talk.end(), i) == talk.end(); i = links[i]) talk.push_back(i);

        std::string who;                                 // stays empty when he only talks to himself
        for (const std::size_t i : talk) if (lines[i].speaker != hero) { who = lines[i].speaker; break; }
        const std::string* place = nullptr;
        for (const auto& name : known) if (!name.empty() && who.find(name) != std::string::npos && (!place || name.size() > place->size())) place = &name;
        if (place) who = *place;
        auto holder = std::find_if(holders.begin(), holders.end(), [&](const TalkHolder& h) { return h.who == who; });
        if (holder == holders.end()) holder = holders.insert(holders.end(), TalkHolder{who, {}});
        for (const std::size_t i : talk) {
            const bool there = std::any_of(holder->lines.begin(), holder->lines.end(), [&](const LineDef& line) { return line.id == lines[i].id; });
            if (!there) holder->lines.push_back(lines[i]);
        }
    }
    return holders;
}

}  // namespace hata
