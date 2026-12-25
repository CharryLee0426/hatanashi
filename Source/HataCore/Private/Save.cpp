// Save format: compact JSON, one line, UTF-8 without a byte order mark or trailing newline:
//   {"game":"hatanashi","version":3,"profile":{...},"checksum":"<16 hex digits>"}
// The checksum is FNV-1a 64 over every byte before `,"checksum"`. It finds damage; it is not protection against cheating.
// Version 1 had no last run, no pending time and no run clock. It kept the rooms visited and the reward taken as flags,
// and lost the clues of a run with that run. ReadProfile migrates it.
// Version 2 knew one chapter. It had no record of the enemies, rooms and groups he has seen, of risks, veterans, beats and the help he was
// given, and none of the men who answer an order. All of that is empty in a save that comes from it, and nothing else changes.
// "paces" of the run is there only when he has walked for a ward (steps_ward, from chapter 3 on): a save without it reads as 0.
#include "RunShared.h"
#include <algorithm>
#include <string_view>
#include <utility>

namespace hata {

namespace {

using Kind = JsonValue::Kind;
using run_detail::kMaxCount;

constexpr std::string_view kGame = "hatanashi", kTailOpen = ",\"checksum\":\"", kTailClose = "\"}";
constexpr std::size_t kHexDigits = 16, kTailSize = kTailOpen.size() + kHexDigits + kTailClose.size();
constexpr double kMaxSeconds = 1.0e9, kMaxHealth = 1.0e6;

std::uint64_t Checksum(std::string_view bytes) {
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (const char c : bytes) h = (h ^ static_cast<unsigned char>(c)) * 0x100000001B3ull;
    return h;
}
std::string Hex(std::uint64_t v) {
    std::string s(kHexDigits, '0');
    for (std::size_t i = kHexDigits; i-- > 0; v >>= 4) s[i] = "0123456789abcdef"[v & 15];
    return s;
}

// Writing clamps to the ranges that reading accepts. An odd value in memory must never cost the player the whole save.
double Clamped(double v, double most) { return std::isfinite(v) ? std::clamp(v, 0.0, most) : 0.0; }

class ObjectWriter {
public:
    ObjectWriter() { value_.kind = Kind::Object; }
    ObjectWriter& Add(std::string_view key, JsonValue v) { value_.object.emplace_back(std::string(key), std::move(v)); return *this; }
    ObjectWriter& Number(std::string_view key, double v) { JsonValue j; j.kind = Kind::Number; j.number = v; return Add(key, std::move(j)); }
    ObjectWriter& Count(std::string_view key, int v) { return Number(key, Clamped(v, kMaxCount)); }
    ObjectWriter& Bool(std::string_view key, bool v) { JsonValue j; j.kind = Kind::Bool; j.boolean = v; return Add(key, std::move(j)); }
    ObjectWriter& Text(std::string_view key, std::string_view v) { return Add(key, String(v)); }
    ObjectWriter& Texts(std::string_view key, const std::vector<std::string>& list) {
        JsonValue j; j.kind = Kind::Array;
        for (const auto& s : list) j.array.push_back(String(s));
        return Add(key, std::move(j));
    }
    JsonValue Take() { return std::move(value_); }
private:
    static JsonValue String(std::string_view v) { JsonValue j; j.kind = Kind::String; j.string = v; return j; }
    JsonValue value_;
};

class ObjectReader {
public:
    std::string error;

    bool Object(const JsonValue& parent, std::string_view key, const JsonValue*& out) { return Get(parent, key, Kind::Object, out); }
    bool Array(const JsonValue& parent, std::string_view key, const JsonValue*& out) { return Get(parent, key, Kind::Array, out); }
    bool Number(const JsonValue& parent, std::string_view key, double most, double& out) {
        const JsonValue* v = nullptr;
        if (!Get(parent, key, Kind::Number, v)) return false;
        if (!(v->number >= 0.0 && v->number <= most)) return Fail(key, "is out of range");
        out = v->number;
        return true;
    }
    bool Count(const JsonValue& parent, std::string_view key, int& out) {
        double v = 0.0;
        if (!Number(parent, key, kMaxCount, v)) return false;
        if (std::floor(v) != v) return Fail(key, "is not a whole number");
        out = static_cast<int>(v);
        return true;
    }
    // The place of something in a list, or -1 for nothing.
    bool Index(const JsonValue& parent, std::string_view key, int& out) {
        const JsonValue* v = nullptr;
        if (!Get(parent, key, Kind::Number, v)) return false;
        if (v->number == -1.0) { out = -1; return true; }
        return Count(parent, key, out);
    }
    bool Bool(const JsonValue& parent, std::string_view key, bool& out) { const JsonValue* v = nullptr; if (!Get(parent, key, Kind::Bool, v)) return false; out = v->boolean; return true; }
    bool Text(const JsonValue& parent, std::string_view key, std::string& out) { const JsonValue* v = nullptr; if (!Get(parent, key, Kind::String, v)) return false; out = v->string; return true; }
    bool Texts(const JsonValue& parent, std::string_view key, std::vector<std::string>& out) {
        const JsonValue* v = nullptr;
        if (!Array(parent, key, v)) return false;
        for (const auto& item : v->array) { if (item.kind != Kind::String) return Fail(key, "must hold strings"); out.push_back(item.string); }
        return true;
    }
    bool Fail(std::string_view key, std::string_view why) { if (error.empty()) { error = "save: "; error += key; error += ' '; error += why; } return false; }

private:
    bool Get(const JsonValue& parent, std::string_view key, Kind kind, const JsonValue*& out) {
        out = parent.kind == Kind::Object ? parent.Find(key) : nullptr;
        if (!out) return Fail(key, "is missing");
        return out->kind == kind || Fail(key, "has the wrong type");
    }
};

bool ReadRun(ObjectReader& in, const JsonValue& json, int version, RunState& run) {
    std::string seed;
    double health = 0.0;
    if (!in.Text(json, "seed", seed) || !in.Text(json, "chapter", run.chapterId) || !in.Text(json, "room", run.roomId) || !in.Count(json, "depth", run.depth)) return false;
    if (!in.Number(json, "health", kMaxHealth, health) || !in.Count(json, "coins", run.coins)) return false;
    if (!in.Texts(json, "boons", run.boons) || !in.Texts(json, "clues", run.foundClues) || !in.Bool(json, "active", run.active)) return false;
    run.health = static_cast<float>(health);
    for (const char c : seed) {
        const std::size_t digit = std::string_view("0123456789abcdef").find(c);
        if (seed.size() != kHexDigits || digit == std::string_view::npos) return in.Fail("seed", "is not 16 hex digits");
        run.seed = run.seed << 4 | digit;
    }
    if (seed.empty()) return in.Fail("seed", "is not 16 hex digits");
    if (run.active && run.chapterId.empty()) return in.Fail("chapter", "is missing from an active run");
    if (version < 2) return true;
    if (!in.Texts(json, "visited", run.visitedRooms) || !in.Bool(json, "rewardTaken", run.rewardTaken) || !in.Count(json, "activeTicks", run.activeTicks) || !in.Number(json, "pendingTicks", kMaxCount, run.pendingTicks)) return false;
    if (version < 3) return true;
    if (!in.Text(json, "risk", run.risk) || !in.Index(json, "group", run.group) || !in.Index(json, "veteran", run.veteran) || !in.Texts(json, "beats", run.beats) || !in.Number(json, "help", kMaxHealth, health)) return false;
    run.help = static_cast<float>(health);
    if (json.Find("paces")) {
        if (!in.Number(json, "paces", kMaxCount, health)) return false;
        run.paces = static_cast<float>(health);
    }
    return in.Count(json, "orders", run.orders) && in.Texts(json, "fallen", run.fallen) && in.Bool(json, "startTaken", run.startTaken) && in.Bool(json, "won", run.won) && in.Bool(json, "encounterWell", run.encounterWell)
        && in.Bool(json, "extraTaken", run.extraTaken) && in.Bool(json, "killerMet", run.killerMet) && in.Bool(json, "killerBeaten", run.killerBeaten);
}

bool ReadLastRun(ObjectReader& in, const JsonValue& json, int version, RunSummary& last) {
    if (!in.Text(json, "chapter", last.chapterId) || !in.Text(json, "killedBy", last.killedBy) || !in.Count(json, "depth", last.depth) || !in.Bool(json, "victory", last.victory)
        || !in.Texts(json, "clues", last.foundClues) || !in.Count(json, "activeTicks", last.activeTicks)) return false;
    double help = 0.0;
    if (version >= 3 && (!in.Bool(json, "killerBeaten", last.killerBeaten) || !in.Number(json, "help", kMaxHealth, help))) return false;
    last.help = static_cast<float>(help);
    return true;
}

bool ReadSeen(ObjectReader& in, const JsonValue& json, Profile& p) {
    const JsonValue* phases = nullptr;
    if (!in.Texts(json, "metEnemies", p.metEnemies) || !in.Texts(json, "seenRooms", p.seenRooms) || !in.Texts(json, "seenGroups", p.seenGroups) || !in.Texts(json, "roster", p.roster) || !in.Array(json, "bossPhases", phases)) return false;
    for (const auto& item : phases->array) {
        auto& [chapter, passed] = p.bossPhasesPassed.emplace_back();
        if (!in.Text(item, "chapter", chapter) || !in.Count(item, "passed", passed)) return false;
    }
    if (json.Find("falls")) {
        const JsonValue* falls = nullptr;
        if (!in.Array(json, "falls", falls)) return false;
        for (const auto& item : falls->array) {
            auto& [man, count] = p.falls.emplace_back();
            if (!in.Text(item, "man", man) || !in.Count(item, "count", count)) return false;
        }
    }
    if (json.Find("ending")) {
        std::string ending;
        if (!in.Text(json, "ending", ending)) return false;
        if (!run_detail::ParseEnding(ending, p.ending)) return in.Fail("ending", "is unknown");
    }
    return true;
}

void MigrateFromVersion1(Profile& p) {
    // Two clues of version 1 were the same finds in the same rooms under other names. The third one no longer exists.
    const auto rename = [](std::vector<std::string>& ids) {
        ids.erase(std::remove(ids.begin(), ids.end(), "clue_ch1_torn_register"), ids.end());
        std::replace(ids.begin(), ids.end(), std::string("clue_ch1_dry_bucket"), std::string("clue_ch1_well_rope"));
        std::replace(ids.begin(), ids.end(), std::string("clue_ch1_red_bib"), std::string("clue_ch1_jizo_facing"));
    };
    std::vector<std::string> kept;
    for (std::string& flag : p.flags) {
        constexpr std::string_view kRun = "flag_run_", kVisited = "flag_run_visited_";
        const std::string_view text = flag;
        if (text.substr(0, kRun.size()) != kRun) kept.push_back(std::move(flag));
        else if (text.substr(0, kVisited.size()) == kVisited) p.run.visitedRooms.emplace_back(text.substr(kVisited.size()));
        else p.run.rewardTaken = true;             // the only other flag with this prefix
    }
    p.flags = std::move(kept);
    rename(p.flags);
    rename(p.run.foundClues);
    for (const auto& clue : p.run.foundClues) p.SetFlag(clue);
}

bool ReadProfile(ObjectReader& in, const JsonValue& json, int version, Profile& p) {
    std::string rank;
    const JsonValue *times = nullptr, *run = nullptr, *last = nullptr;
    if (!in.Text(json, "rank", rank)) return false;
    if (!run_detail::ParseRank(rank, p.rank)) return in.Fail("rank", "is unknown");
    if (!in.Count(json, "deaths", p.deaths) || !in.Count(json, "runs", p.runs)) return false;
    if (!in.Texts(json, "flags", p.flags) || !in.Texts(json, "seenLines", p.seenLines) || !in.Texts(json, "unlockedChapters", p.unlockedChapters)) return false;
    if (!in.Array(json, "times", times) || !in.Object(json, "run", run)) return false;
    for (const auto& item : times->array) {
        Profile::ChapterTime t;
        if (!in.Text(item, "chapter", t.id) || !in.Number(item, "active", kMaxSeconds, t.activeSeconds) || !in.Number(item, "idle", kMaxSeconds, t.idleSeconds)) return false;
        if (!in.Number(item, "hidden", kMaxSeconds, t.hiddenSeconds) || !in.Count(item, "attempts", t.attempts) || !in.Bool(item, "cleared", t.cleared)) return false;
        if (version >= 2 && (!in.Number(item, "pendingActive", kMaxSeconds, t.pendingActive) || !in.Number(item, "pendingHidden", kMaxSeconds, t.pendingHidden))) return false;
        p.times.push_back(std::move(t));
    }
    if (!ReadRun(in, *run, version, p.run)) return false;
    if (version < 2) { MigrateFromVersion1(p); return true; }
    return in.Number(json, "sinceInput", PlayClock::kIdleAfterSeconds, p.sinceInputSeconds) && in.Object(json, "lastRun", last) && ReadLastRun(in, *last, version, p.lastRun) && (version < 3 || ReadSeen(in, json, p));
}

}  // namespace

std::string SaveProfile(const Profile& profile) {
    JsonValue times;
    times.kind = Kind::Array;
    for (const auto& t : profile.times) {
        times.array.push_back(ObjectWriter().Text("chapter", t.id).Number("active", Clamped(t.activeSeconds, kMaxSeconds)).Number("idle", Clamped(t.idleSeconds, kMaxSeconds))
            .Number("hidden", Clamped(t.hiddenSeconds, kMaxSeconds)).Count("attempts", t.attempts).Bool("cleared", t.cleared)
            .Number("pendingActive", Clamped(t.pendingActive, kMaxSeconds)).Number("pendingHidden", Clamped(t.pendingHidden, kMaxSeconds)).Take());
    }
    const RunState& r = profile.run;
    ObjectWriter running;
    running.Text("seed", Hex(r.seed)).Text("chapter", r.chapterId).Text("room", r.roomId).Count("depth", r.depth)
        .Number("health", Clamped(r.health, kMaxHealth)).Count("coins", r.coins).Texts("boons", r.boons).Texts("clues", r.foundClues)
        .Bool("active", r.active && !r.chapterId.empty()).Texts("visited", r.visitedRooms).Bool("rewardTaken", r.rewardTaken)
        .Count("activeTicks", r.activeTicks).Number("pendingTicks", Clamped(r.pendingTicks, kMaxCount))
        .Text("risk", r.risk).Number("group", std::clamp(r.group, -1, kMaxCount)).Number("veteran", std::clamp(r.veteran, -1, kMaxCount)).Texts("beats", r.beats).Number("help", Clamped(r.help, kMaxHealth))
        .Count("orders", r.orders).Texts("fallen", r.fallen).Bool("startTaken", r.startTaken).Bool("won", r.won).Bool("encounterWell", r.encounterWell)
        .Bool("extraTaken", r.extraTaken).Bool("killerMet", r.killerMet).Bool("killerBeaten", r.killerBeaten);
    if (r.paces > 0.0f) running.Number("paces", Clamped(r.paces, kMaxCount));
    JsonValue run = running.Take();
    const RunSummary& l = profile.lastRun;
    JsonValue last = ObjectWriter().Text("chapter", l.chapterId).Text("killedBy", l.killedBy).Count("depth", l.depth).Bool("victory", l.victory)
        .Texts("clues", l.foundClues).Count("activeTicks", l.activeTicks).Bool("killerBeaten", l.killerBeaten).Number("help", Clamped(l.help, kMaxHealth)).Take();
    JsonValue phases;
    phases.kind = Kind::Array;
    for (const auto& [chapter, passed] : profile.bossPhasesPassed) phases.array.push_back(ObjectWriter().Text("chapter", chapter).Count("passed", passed).Take());
    const std::size_t rank = std::min(static_cast<std::size_t>(profile.rank), run_detail::kRankCount - 1);
    ObjectWriter whole;
    whole.Text("rank", run_detail::kRankKeys[rank]).Count("deaths", profile.deaths).Count("runs", profile.runs)
        .Texts("flags", profile.flags).Texts("seenLines", profile.seenLines).Texts("unlockedChapters", profile.unlockedChapters)
        .Add("times", std::move(times)).Number("sinceInput", Clamped(profile.sinceInputSeconds, PlayClock::kIdleAfterSeconds))
        .Add("run", std::move(run)).Add("lastRun", std::move(last))
        .Texts("metEnemies", profile.metEnemies).Texts("seenRooms", profile.seenRooms).Texts("seenGroups", profile.seenGroups).Texts("roster", profile.roster).Add("bossPhases", std::move(phases));
    if (!profile.falls.empty()) {
        JsonValue falls;
        falls.kind = Kind::Array;
        for (const auto& [man, count] : profile.falls) falls.array.push_back(ObjectWriter().Text("man", man).Count("count", count).Take());
        whole.Add("falls", std::move(falls));
    }
    if (profile.ending != EndingStep::None) whole.Text("ending", run_detail::NameOf(profile.ending));
    JsonValue body = whole.Take();
    std::string text = WriteJson(ObjectWriter().Text("game", kGame).Count("version", Profile::kVersion).Add("profile", std::move(body)).Take(), false);
    text.pop_back();   // reopen the object to append the checksum of everything written so far
    const std::string sum = Hex(Checksum(text));
    text += kTailOpen;
    text += sum;
    text += kTailClose;
    return text;
}

Result LoadProfile(std::string_view text, Profile& out) {
    // Checked on the raw bytes: two different texts can parse to the same numbers, and an altered file must not pass.
    if (text.size() <= kTailSize) return Result::Fail("save: too short");
    const std::string_view body = text.substr(0, text.size() - kTailSize), tail = text.substr(body.size());
    if (tail.substr(0, kTailOpen.size()) != kTailOpen || tail.substr(kTailOpen.size() + kHexDigits) != kTailClose) return Result::Fail("save: incomplete or not a save file");
    if (tail.substr(kTailOpen.size(), kHexDigits) != Hex(Checksum(body))) return Result::Fail("save: checksum does not match");

    JsonValue root;
    if (Result parsed = ParseJson(text, root); !parsed.ok) return parsed;
    ObjectReader in;
    std::string game;
    int version = 0;
    const JsonValue* json = nullptr;
    if (!in.Text(root, "game", game) || !in.Count(root, "version", version)) return Result::Fail(in.error);
    if (game != kGame) return Result::Fail("save: belongs to another game");
    if (version > Profile::kVersion) return Result::Fail("save: version " + std::to_string(version) + " is newer than this build, which reads up to " + std::to_string(Profile::kVersion));
    if (version < 1) return Result::Fail("save: version is out of range");
    Profile loaded;
    if (!in.Object(root, "profile", json) || !ReadProfile(in, *json, version, loaded)) return Result::Fail(in.error);
    out = std::move(loaded);
    return {};
}

}  // namespace hata
