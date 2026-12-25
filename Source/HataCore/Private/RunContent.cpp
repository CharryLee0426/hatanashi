// Loads the files of Content/Data/run: doors.json, one file for each chapter and one for the boons of each rank. Every rule the director relies on is checked here, so bad data fails at load time
// and never as a dead end in the middle of a run.
#include "RunShared.h"
#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <string_view>
#include <utility>

namespace hata {

namespace {

using Kind = JsonValue::Kind;

constexpr int kMaxRooms = 40;
constexpr int kMaxRarity = 3;
constexpr std::string_view kRoomKinds[] = {"combat", "elite", "rest", "shop", "story", "hidden", "boss"};
constexpr std::string_view kStats[] = {"damage", "posture_damage", "max_health", "max_stamina", "move_speed", "dodge_iframes", "parry_window", "stamina_regen", "heal_on_kill", "perfect_dodge_damage", "parry_posture", "brace_damage"};

template <typename E, std::size_t N> bool ParseName(const std::string_view (&names)[N], std::string_view text, E& out) {
    for (std::size_t i = 0; i < N; ++i) if (names[i] == text) { out = static_cast<E>(i); return true; }
    return false;
}

constexpr std::string_view kRisks[] = {run_detail::kRiskThree, run_detail::kRiskSecondWave, run_detail::kRiskVeteran};

int CostOf(const RunCatalog& catalog, std::string_view enemyId) {
    for (const auto& [id, cost] : catalog.threatCosts) if (id == enemyId) return cost;
    return 0;
}

// Keeps the first error and remembers which object it came from.
class Reader {
public:
    std::string where, error;

    bool Fail(std::string_view why) { if (error.empty()) { error = where; error += ": "; error += why; } return false; }
    bool Shape(const JsonValue& v, std::initializer_list<std::string_view> keys) {
        if (v.kind != Kind::Object) return Fail("expected an object");
        for (const auto& member : v.object) if (std::find(keys.begin(), keys.end(), member.first) == keys.end()) return Fail("unknown member " + member.first);
        return true;
    }
    bool Text(const JsonValue& v, std::string_view key, std::string& out, bool required = true) {
        const JsonValue* m = v.Find(key);
        if (!m && !required) return true;
        if (!m || m->kind != Kind::String || (required && m->string.empty())) return Bad(key, "must be a non-empty string");
        out = m->string;
        return true;
    }
    bool Int(const JsonValue& v, std::string_view key, int least, int most, int& out) {
        const JsonValue* m = v.Find(key);
        if (!m || m->kind != Kind::Number || std::floor(m->number) != m->number || m->number < least || m->number > most)
            return Bad(key, "must be a whole number from " + std::to_string(least) + " to " + std::to_string(most));
        out = static_cast<int>(m->number);
        return true;
    }
    bool Factor(const JsonValue& v, std::string_view key, double least, float& out) {
        const JsonValue* m = v.Find(key);
        if (!m) return true;
        if (m->kind != Kind::Number || m->number < least || m->number > 1000.0) return Bad(key, "is out of range");
        out = static_cast<float>(m->number);
        return true;
    }
    bool Texts(const JsonValue& v, std::string_view key, std::vector<std::string>& out) {
        const JsonValue* m = v.Find(key);
        if (!m) return true;
        if (m->kind != Kind::Array) return Bad(key, "must be a list");
        for (const auto& item : m->array) {
            if (item.kind != Kind::String || item.string.empty()) return Bad(key, "must hold non-empty strings");
            if (std::find(out.begin(), out.end(), item.string) != out.end()) return Bad(key, "repeats " + item.string);
            out.push_back(item.string);
        }
        return true;
    }
    bool Flag(const JsonValue& v, std::string_view key, bool& out) {
        const JsonValue* m = v.Find(key);
        if (m && m->kind != Kind::Bool) return Bad(key, "must be true or false");
        if (m) out = m->boolean;
        return true;
    }
    // One whole number for each depth before the boss.
    bool PerDepth(const JsonValue& v, std::string_view key, int depths, std::vector<int>& out) {
        const JsonValue* m = v.Find(key);
        if (!m) return true;
        const auto good = [](const JsonValue& n) { return n.kind == Kind::Number && std::floor(n.number) == n.number && n.number >= 1.0 && n.number <= 100.0; };
        if (m->kind != Kind::Array || m->array.size() != static_cast<std::size_t>(depths) || !std::all_of(m->array.begin(), m->array.end(), good))
            return Bad(key, "must be " + std::to_string(depths) + " whole numbers from 1 to 100, one for each depth before the boss");
        for (const auto& n : m->array) out.push_back(static_cast<int>(n.number));
        return true;
    }
    // A list of groups, each a non-empty list in which the same enemy may stand more than once.
    bool Groups(const JsonValue& v, std::string_view key, std::vector<std::vector<std::string>>& out) {
        const JsonValue* m = v.Find(key);
        if (!m) return true;
        if (m->kind != Kind::Array || m->array.empty()) return Bad(key, "must be a non-empty list of groups");
        for (const auto& group : m->array) {
            if (group.kind != Kind::Array || group.array.empty()) return Bad(key, "must hold non-empty lists of enemies");
            std::vector<std::string>& members = out.emplace_back();
            for (const auto& item : group.array) {
                if (item.kind != Kind::String || item.string.empty()) return Bad(key, "must hold the ids of enemies");
                members.push_back(item.string);
            }
        }
        return true;
    }
    bool RankName(const JsonValue& v, std::string_view key, Rank& out) {
        std::string text;
        return Text(v, key, text) && (run_detail::ParseRank(text, out) || Bad(key, "is not a rank: " + text));
    }
    bool Id(const JsonValue& v, std::string_view prefix, std::string& out) {
        if (!Text(v, "id", out)) return false;
        if (std::string_view(out).substr(0, prefix.size()) != prefix) return Fail("id " + out + " must start with " + std::string(prefix));
        for (const char c : out) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return Fail("id " + out + " must be lower snake case");
        return true;
    }

private:
    bool Bad(std::string_view key, std::string_view why) { std::string s(key); s += ' '; s += why; return Fail(s); }
};

bool CheckClueIds(Reader& in, const std::vector<std::string>& clues) {
    for (const auto& clue : clues) if (clue.compare(0, 5, "clue_") != 0) return in.Fail("clue " + clue + " must start with clue_");
    return true;
}

bool PayGroup(Reader& in, const RunCatalog& catalog, const std::vector<std::string>& group, int& total) {
    total = 0;
    for (const auto& id : group) {
        const int cost = CostOf(catalog, id);
        if (!cost) return in.Fail("unknown enemy " + id);
        total += cost;
    }
    return true;
}

bool LoadRoom(Reader& in, const JsonValue& json, const RunCatalog& catalog, RoomDef& room) {
    std::string kind;
    if (!in.Shape(json, {"id", "name", "kind", "depthMin", "depthMax", "threatBudget", "enemies", "clueFlags", "requiresFlag", "groups", "ground", "beat", "posts", "encounter", "heals", "healsText", "sign", "offersOneOf", "alone", "againMin", "againMax"})) return false;
    if (!in.Id(json, "room_", room.id)) return false;
    in.where = room.id;
    if (!in.Text(json, "name", room.name) || !in.Text(json, "kind", kind) || (json.Find("sign") && !in.Text(json, "sign", room.sign))) return false;
    if (!ParseName(kRoomKinds, kind, room.kind)) return in.Fail("unknown kind " + kind);
    if (!in.Int(json, "depthMin", 0, kMaxRooms + 1, room.depthMin) || !in.Int(json, "depthMax", 0, kMaxRooms + 1, room.depthMax)) return false;
    if (room.depthMin > room.depthMax) return in.Fail("depthMin is above depthMax");
    if (!in.Int(json, "threatBudget", 0, 100, room.threatBudget)) return false;
    if (!in.Texts(json, "enemies", room.enemies) || !in.Texts(json, "clueFlags", room.clueFlags) || !in.Text(json, "requiresFlag", room.requiresFlag, false)) return false;
    if (!CheckClueIds(in, room.clueFlags)) return false;
    if (!in.Groups(json, "groups", room.groups) || !in.Texts(json, "ground", room.ground) || !in.Flag(json, "beat", room.beat) || (json.Find("posts") && !in.Int(json, "posts", 1, 40, room.posts))) return false;
    for (const auto& tag : room.ground) if (tag != "lane" && tag != "cover" && tag != "hide") return in.Fail("ground must be lane, cover or hide, not " + tag);
    if (room.beat && room.kind != RoomKind::Story) return in.Fail("only a story room can be a beat");
    if (const JsonValue* encounter = json.Find("encounter")) if (const Result read = LoadEncounter(*encounter, room.encounter); !read.ok) return in.Fail(read.error);
    if (!room.groups.empty() && !room.enemies.empty()) return in.Fail("names enemies and groups; only one of them can decide who is there");
    if ((room.encounter.kind == EncounterKind::StandGuard || room.encounter.kind == EncounterKind::Warn || room.encounter.kind == EncounterKind::Rearguard) && room.groups.empty()) return in.Fail("needs groups: somebody has to come");
    if (room.encounter.kind == EncounterKind::Rearguard && room.encounter.men.empty()) return in.Fail("encounter.men: a rearguard needs somebody who stays behind");
    for (const auto& id : room.encounter.men) if (std::find(catalog.allies.begin(), catalog.allies.end(), id) == catalog.allies.end()) return in.Fail("encounter.men: unknown ally " + id);

    if (json.Find("heals") || json.Find("healsText")) {
        if (room.kind != RoomKind::Boss) return in.Fail("only a boss room heals him before he goes in");
        if (!in.Int(json, "heals", 1, 999, room.heals) || !in.Text(json, "healsText", room.healsText)) return false;
    }

    if (!in.Texts(json, "offersOneOf", room.offersOneOf)) return false;
    for (const auto& id : room.offersOneOf) if (id.compare(0, 5, "boon_") != 0) return in.Fail("offersOneOf must name boons, not " + id);
    if (!room.offersOneOf.empty() && (room.kind == RoomKind::Rest || room.kind == RoomKind::Boss)) return in.Fail("offersOneOf means nothing in a room without a choice of boons");

    if (json.Find("alone")) {
        if (!in.Int(json, "alone", 1, 5, room.alone)) return false;
        // Neither a risk nor a group of the deck comes into an elite room.
        if (room.kind != RoomKind::Elite || room.groups.empty() || room.encounter.kind != EncounterKind::None) return in.Fail("alone is only for an elite room with groups that asks for nothing else");
        for (const auto& group : room.groups) if (group.size() <= static_cast<std::size_t>(room.alone)) return in.Fail("alone: every group must have somebody left for the last fight");
    }

    if (json.Find("againMin") || json.Find("againMax")) {
        if (room.kind != RoomKind::Shop && room.kind != RoomKind::Rest) return in.Fail("only a shop or a rest can be met twice in a run");
        if (!in.Int(json, "againMin", 1, kMaxRooms, room.againMin) || !in.Int(json, "againMax", 1, kMaxRooms, room.againMax)) return false;
        if (room.againMin <= room.depthMax || room.againMin > room.againMax) return in.Fail("againMin must be above depthMax and not above againMax");
    }

    const bool fights = room.kind == RoomKind::Combat || room.kind == RoomKind::Elite || room.kind == RoomKind::Story || room.kind == RoomKind::Hidden;
    if (!fights) return (room.enemies.empty() && room.groups.empty() && room.threatBudget == 0) || in.Fail("only rooms with a fight may list enemies or a threat budget");
    int total = 0;
    for (std::size_t i = 0; i < room.groups.size(); ++i) {
        if (!PayGroup(in, catalog, room.groups[i], total)) return false;
        if (total > room.threatBudget) return in.Fail("group " + std::to_string(i + 1) + " costs " + std::to_string(total) + ", more than the threatBudget");
        for (const auto& [id, ground] : catalog.needsGround) {
            const bool there = std::find(room.groups[i].begin(), room.groups[i].end(), id) != room.groups[i].end();
            if (there && std::find(room.ground.begin(), room.ground.end(), ground) == room.ground.end()) return in.Fail(id + " in group " + std::to_string(i + 1) + " needs the ground " + ground);
        }
        for (const auto& id : room.groups[i]) if (std::find(room.enemies.begin(), room.enemies.end(), id) == room.enemies.end()) room.enemies.push_back(id);
    }
    if (!room.groups.empty()) return true;
    if (room.enemies.empty()) return (room.beat && room.threatBudget == 0) || in.Fail("needs enemies");
    if (!PayGroup(in, catalog, room.enemies, total)) return false;
    return total <= room.threatBudget || in.Fail("threatBudget cannot pay for one of each enemy");
}

// Until a beat has been seen it is the only door on its first depth, so no other one may begin there, and everything that has just one
// place in a run must find it elsewhere.
bool CheckBeats(Reader& in, const ChapterDef& chapter) {
    std::vector<std::size_t> clueRooms, others;
    std::vector<int> begins;
    for (std::size_t i = 0; i < chapter.rooms.size(); ++i) {
        const RoomDef& room = chapter.rooms[i];
        if (room.beat) {
            in.where = room.id;
            if (room.depthMin < 1 || room.depthMin > chapter.roomsBeforeBoss) return in.Fail("a beat must begin at a depth from 1 to " + std::to_string(chapter.roomsBeforeBoss));
            if (std::find(begins.begin(), begins.end(), room.depthMin) != begins.end()) return in.Fail("another beat begins at depth " + std::to_string(room.depthMin) + " already");
            if (!room.requiresFlag.empty()) return in.Fail("a beat comes to everybody, so it cannot have a requiresFlag");
            begins.push_back(room.depthMin);
        } else if (run_detail::IsOrdinary(room) && !room.clueFlags.empty()) clueRooms.push_back(i);
        else if (run_detail::IsOrdinary(room) && room.kind != RoomKind::Combat) others.push_back(i);
    }
    if (begins.empty()) return true;
    in.where = chapter.id;
    std::vector<int> depthOf(chapter.rooms.size(), 0);
    if (run_detail::ScheduleAroundBeats(chapter, clueRooms, others, depthOf)) return true;
    for (const auto* list : {&clueRooms, &others}) for (const std::size_t i : *list) if (!depthOf[i]) return in.Fail(chapter.rooms[i].id + " finds no place beside the beats that have not been seen");
    return in.Fail("the rooms find no place beside the beats");
}

// A group of the deck that fits nowhere was meant to come and never would.
bool CheckDeck(Reader& in, const RunCatalog& catalog, const ChapterDef& chapter) {
    RunContent ground;                                // only what GroundFits reads
    ground.needsGround = catalog.needsGround;
    for (std::size_t i = 0; i < chapter.deck.size(); ++i) {
        int cost = 0;
        in.where = chapter.id + " deck " + std::to_string(i + 1);
        if (!PayGroup(in, catalog, chapter.deck[i], cost)) return false;
        const bool fits = std::any_of(chapter.rooms.begin(), chapter.rooms.end(), [&](const RoomDef& room) {
            if (!run_detail::DrawsFromDeck(room) || !run_detail::GroundFits(ground, room, chapter.deck[i])) return false;
            for (int depth = std::max(1, room.depthMin); depth <= std::min(chapter.roomsBeforeBoss, room.depthMax); ++depth) {
                const int budget = chapter.budgets.empty() ? room.threatBudget : chapter.budgets[static_cast<std::size_t>(depth - 1)];
                if (cost <= budget && cost >= budget - run_detail::kDeckSlack) return true;
            }
            return false;
        });
        if (!fits) return in.Fail("costs " + std::to_string(cost) + " and fits no room by ground and budget");
    }
    return true;
}

bool CheckChapter(Reader& in, const ChapterDef& chapter) {
    in.where = chapter.id;
    if (std::count_if(chapter.rooms.begin(), chapter.rooms.end(), [](const RoomDef& r) { return r.kind == RoomKind::Boss; }) != 1) return in.Fail("needs exactly one boss room");
    for (int depth = 1; depth <= chapter.roomsBeforeBoss; ++depth) {
        const bool covered = std::any_of(chapter.rooms.begin(), chapter.rooms.end(), [&](const RoomDef& r) {
            return r.kind == RoomKind::Combat && r.clueFlags.empty() && r.requiresFlag.empty() && r.depthMin <= depth && depth <= r.depthMax; });
        if (!covered) return in.Fail("no combat room is always available at depth " + std::to_string(depth));
    }
    for (const RoomDef& room : chapter.rooms) {
        if (room.againMin <= 0) continue;
        in.where = room.id;
        if (room.againMax > chapter.roomsBeforeBoss) return in.Fail("againMax is behind the last room before the boss");
        int left = room.againMax - room.againMin + 1;
        for (const RoomDef& other : chapter.rooms) {
            left -= other.beat && other.depthMin >= room.againMin && other.depthMin <= room.againMax;
            if (other.againMin > 0 && other.id != room.id) return in.Fail("only one room of a chapter can be met twice in a run");
        }
        if (left <= 0) return in.Fail("the beats leave no depth on which it could be met again");
    }
    in.where = chapter.id;
    std::vector<std::size_t> clueRooms;
    for (std::size_t i = 0; i < chapter.rooms.size(); ++i) if (run_detail::IsOrdinary(chapter.rooms[i]) && !chapter.rooms[i].clueFlags.empty()) clueRooms.push_back(i);
    std::vector<int> depthOf(chapter.rooms.size(), 0);
    if (!run_detail::Schedule(chapter, clueRooms, std::vector<int>(static_cast<std::size_t>(chapter.roomsBeforeBoss) + 1, 1), depthOf)) return in.Fail("rooms with clues cannot be given separate depths");
    std::vector<std::string> opening;   // every clue that opens a hidden room of this chapter
    for (const auto& hidden : chapter.rooms) {
        if (hidden.kind != RoomKind::Hidden) continue;
        in.where = hidden.id;
        if (hidden.requiresFlag.compare(0, 5, "flag_") != 0) return in.Fail("requiresFlag must name the flag_ that opens it");
        if (static_cast<int>(hidden.clueFlags.size()) <= run_detail::kCluesToOpen) return in.Fail("needs more clues than the number that opens it");
        int inRooms = 0;
        for (const auto& clue : hidden.clueFlags) {
            opening.push_back(clue);
            const auto holds = [&](const std::vector<std::string>& list) { return std::find(list.begin(), list.end(), clue) != list.end(); };
            const bool placed = std::any_of(clueRooms.begin(), clueRooms.end(), [&](std::size_t i) {
                const RoomDef& r = chapter.rooms[i];
                return r.requiresFlag.empty() && r.depthMax <= hidden.depthMax && holds(r.clueFlags); });
            if (placed) ++inRooms;
            else if (!holds(chapter.hubClues)) return in.Fail("clue " + clue + " is neither in hubClues nor in an ordinary room that comes early enough");
        }
        if (inRooms < run_detail::kCluesToOpen) return in.Fail("needs enough clues in ordinary rooms to open without a talk in the hub");
    }
    in.where = chapter.id;
    for (const auto& clue : chapter.hubClues) {
        if (std::find(opening.begin(), opening.end(), clue) == opening.end()) return in.Fail("hub clue " + clue + " opens no hidden room");
        for (const std::size_t i : clueRooms) for (const auto& other : chapter.rooms[i].clueFlags) if (other == clue) return in.Fail("clue " + clue + " is both in hubClues and in " + chapter.rooms[i].id);
    }
    return true;
}

// Whom an order calls must be somebody who can fight for him, and an order that nobody can answer is none.
bool LoadOrders(Reader& in, const JsonValue& json, const RunCatalog& catalog, ChapterOrders& out) {
    constexpr int kMost = 9, kFewest = 5;               // two and three of them are under way at most, and some have to be left when some have fallen
    if (!in.Shape(json, {"start", "most", "elite", "rest", "restMen", "boss", "men", "more", "moreFlag"})) return false;
    if (!in.Int(json, "most", 1, kMost, out.most) || !in.Int(json, "start", 0, out.most, out.start) || !in.Int(json, "elite", 0, kMost, out.elite) || !in.Int(json, "rest", 0, kMost, out.rest)
        || !in.Int(json, "restMen", 0, kMost, out.restMen) || !in.Int(json, "boss", 0, out.most, out.boss)) return false;
    if (!in.Texts(json, "men", out.men) || !in.Texts(json, "more", out.more) || !in.Text(json, "moreFlag", out.moreFlag, false)) return false;
    if (out.men.size() < static_cast<std::size_t>(kFewest)) return in.Fail("orders.men: needs " + std::to_string(kFewest) + " at least");
    if (out.more.empty() != out.moreFlag.empty() || (!out.moreFlag.empty() && out.moreFlag.compare(0, 5, "flag_") != 0)) return in.Fail("orders.more: goes with moreFlag, the flag_ with which they are on the list");
    for (const auto* list : {&out.men, &out.more}) for (const std::string& id : *list) {
        if (std::find(catalog.allies.begin(), catalog.allies.end(), id) == catalog.allies.end()) return in.Fail("orders: unknown ally " + id);
        if (list == &out.more && std::find(out.men.begin(), out.men.end(), id) != out.men.end()) return in.Fail("orders: " + id + " is on the list twice");
    }
    return true;
}

bool LoadChapter(Reader& in, const JsonValue& json, const RunCatalog& catalog, ChapterDef& chapter) {
    if (!in.Shape(json, {"id", "name", "bossId", "startRank", "promotesTo", "roomsBeforeBoss", "hubClues", "rooms", "firstRoom", "deck", "budgets", "halfDepth", "hardHeal", "orders", "atOnce", "lastDoor"}) || !in.Id(json, "ch", chapter.id)) return false;
    in.where = chapter.id;
    if (!in.Text(json, "name", chapter.name) || !in.Text(json, "bossId", chapter.bossId)) return false;
    if (chapter.bossId.compare(0, 5, "boss_") != 0) return in.Fail("bossId must start with boss_");
    if (!in.RankName(json, "startRank", chapter.startRank) || (json.Find("promotesTo") && !in.RankName(json, "promotesTo", chapter.promotesTo)) || !in.Int(json, "roomsBeforeBoss", 1, kMaxRooms, chapter.roomsBeforeBoss)) return false;
    if (!json.Find("promotesTo")) chapter.promotesTo = chapter.startRank;              // the last chapter: there is nothing above him
    if (chapter.promotesTo < chapter.startRank) return in.Fail("promotesTo is below startRank");
    if (json.Find("atOnce") && !in.Int(json, "atOnce", 1, static_cast<int>(run_detail::kMaxFoes), chapter.atOnce)) return false;
    if (json.Find("lastDoor") && !in.Text(json, "lastDoor", chapter.lastDoor)) return false;
    if (!chapter.lastDoor.empty() && chapter.promotesTo != chapter.startRank) return in.Fail("lastDoor is for a chapter that grants no rank");
    if (const JsonValue* orders = json.Find("orders"); orders && !LoadOrders(in, *orders, catalog, chapter.orders)) return false;
    if (!in.Texts(json, "hubClues", chapter.hubClues) || !CheckClueIds(in, chapter.hubClues)) return false;
    const JsonValue* rooms = json.Find("rooms");
    if (!rooms || rooms->kind != Kind::Array) return in.Fail("rooms must be a list");
    for (const auto& item : rooms->array) {
        RoomDef room;
        in.where = chapter.id + " room " + std::to_string(chapter.rooms.size() + 1);
        if (!LoadRoom(in, item, catalog, room)) return false;
        for (const auto& other : chapter.rooms) if (other.id == room.id) return in.Fail("duplicate id");
        chapter.rooms.push_back(std::move(room));
    }
    in.where = chapter.id;
    if (!in.Text(json, "firstRoom", chapter.firstRoom, false) || !in.Groups(json, "deck", chapter.deck) || !in.PerDepth(json, "budgets", chapter.roomsBeforeBoss, chapter.budgets) || (json.Find("halfDepth") && !in.Int(json, "halfDepth", 1, chapter.roomsBeforeBoss - 1, chapter.halfDepth)) || (json.Find("hardHeal") && !in.Int(json, "hardHeal", 1, 1000, chapter.hardHeal))) return false;
    const auto starts = [&](const RoomDef& r) { return r.id == chapter.firstRoom && r.depthMin <= 1 && run_detail::IsOrdinary(r); };
    if (!chapter.firstRoom.empty() && std::none_of(chapter.rooms.begin(), chapter.rooms.end(), starts)) return in.Fail("firstRoom must be one of its rooms at depth 1");
    return CheckDeck(in, catalog, chapter) && CheckBeats(in, chapter) && CheckChapter(in, chapter);
}

bool LoadBoon(Reader& in, const JsonValue& json, const RunCatalog& catalog, BoonDef& boon) {
    if (!in.Shape(json, {"id", "name", "school", "rarity", "minRank", "description", "behaviour", "mods", "requires", "excludes", "fromChapterId", "laterDescription", "thirdDescription", "fourthDescription"}) || !in.Id(json, "boon_", boon.id)) return false;
    in.where = boon.id;
    if (!in.Text(json, "name", boon.name) || !in.Text(json, "school", boon.school) || !in.Text(json, "description", boon.description) || !in.Text(json, "behaviour", boon.behaviour)) return false;
    if (!in.Int(json, "rarity", 0, kMaxRarity, boon.rarity) || !in.RankName(json, "minRank", boon.minRank) || !in.Texts(json, "requires", boon.requires_) || !in.Texts(json, "excludes", boon.excludes)) return false;
    if ((json.Find("fromChapterId") && !in.Text(json, "fromChapterId", boon.fromChapterId)) || (json.Find("laterDescription") && !in.Text(json, "laterDescription", boon.laterDescription)) ||
        (json.Find("thirdDescription") && !in.Text(json, "thirdDescription", boon.thirdDescription)) || (json.Find("fourthDescription") && !in.Text(json, "fourthDescription", boon.fourthDescription))) return false;
    // A boon that promises something no code does would be a lie on the reward screen.
    if (std::find(catalog.behaviours.begin(), catalog.behaviours.end(), boon.behaviour) == catalog.behaviours.end()) return in.Fail("the game does not implement behaviour " + boon.behaviour);
    const JsonValue* mods = json.Find("mods");
    if (!mods) return true;
    if (mods->kind != Kind::Array) return in.Fail("mods must be a list");
    for (const auto& item : mods->array) {
        StatMod mod;
        std::string stat;
        if (!in.Shape(item, {"stat", "add", "mul"}) || !in.Text(item, "stat", stat)) return false;
        if (!ParseName(kStats, stat, mod.stat)) return in.Fail("unknown stat " + stat);
        if (!in.Factor(item, "add", -1000.0, mod.add) || !in.Factor(item, "mul", 0.01, mod.mul)) return false;
        boon.mods.push_back(mod);
    }
    return true;
}

// Two that rule each other out can never be owned together, so nothing may ask for both of them.
bool CheckExclusions(Reader& in, const std::vector<BoonDef>& boons) {
    const auto find = [&](const std::string& id) { return std::find_if(boons.begin(), boons.end(), [&](const BoonDef& b) { return b.id == id; }); };
    for (const auto& b : boons) {
        in.where = b.id;
        for (const std::string& id : b.excludes) if (find(id) == boons.end()) return in.Fail("excludes an unknown boon " + id);
        std::vector<std::string> chain{b.id};                                        // with everything that he must have for it
        for (std::size_t i = 0; i < chain.size(); ++i) for (const std::string& id : find(chain[i])->requires_) if (std::find(chain.begin(), chain.end(), id) == chain.end()) chain.push_back(id);
        for (const std::string& one : chain) for (const std::string& other : find(one)->excludes) if (std::find(chain.begin(), chain.end(), other) != chain.end()) return in.Fail("needs both " + one + " and " + other + ", which rule each other out");
    }
    return true;
}

// A boon whose requirements can never all be owned would silently drop out of the game.
bool CheckRequirements(Reader& in, const std::vector<BoonDef>& boons) {
    std::vector<std::string> reachable;
    for (bool grew = true; grew;) {
        grew = false;
        for (const auto& b : boons) {
            const auto has = [&](const std::string& id) { return std::find(reachable.begin(), reachable.end(), id) != reachable.end(); };
            if (has(b.id) || !std::all_of(b.requires_.begin(), b.requires_.end(), has)) continue;
            reachable.push_back(b.id);
            grew = true;
        }
    }
    for (const auto& b : boons) if (std::find(reachable.begin(), reachable.end(), b.id) == reachable.end()) { in.where = b.id; return in.Fail("its requirements can never be met"); }
    return CheckExclusions(in, boons);
}

bool LoadDoorText(Reader& in, const JsonValue& chapters, DoorText& out) {
    const JsonValue* json = chapters.Find("doorText");
    in.where = "doorText";
    if (!json) return in.Fail("is missing");
    const struct { std::string_view key, marker; std::string& text; } fields[] = {
        {"rest", "{health}", out.rest}, {"shop", "", out.shop}, {"hidden", "", out.hidden}, {"promotion", "{rank}", out.promotion}, {"rematch", "", out.rematch},
        {"boon", "", out.boon}, {"schoolBoon", "{school}", out.schoolBoon}, {"elite", "{reward}", out.elite}};
    if (!in.Shape(*json, {"rest", "shop", "hidden", "promotion", "rematch", "boon", "schoolBoon", "elite", "hard", "rankNames", "rankDecisions"})) return false;
    for (const auto& field : fields) {
        if (!in.Text(*json, field.key, field.text)) return false;
        if (field.text.find(field.marker) == std::string::npos) return in.Fail(std::string(field.key) + " must contain " + std::string(field.marker));
    }
    if (json->Find("hard") && !in.Text(*json, "hard", out.hard)) return false;
    if (!out.hard.empty()) for (const std::string_view marker : {"{reward}", "{health}"}) if (out.hard.find(marker) == std::string::npos) return in.Fail("hard must contain " + std::string(marker));
    const JsonValue* names = json->Find("rankNames");
    if (!names) return in.Fail("rankNames is missing");
    if (!in.Shape(*names, {"peasant", "ashigaru", "samurai", "hatamoto", "taisho"})) return false;
    for (const std::string_view rank : run_detail::kRankKeys) if (!in.Text(*names, rank, out.rankNames.emplace_back())) return false;
    out.rankDecisions.resize(out.rankNames.size());
    if (const JsonValue* decisions = json->Find("rankDecisions")) {
        if (!in.Shape(*decisions, {"ashigaru", "samurai", "hatamoto", "taisho"})) return false;
        for (std::size_t i = 1; i < out.rankDecisions.size(); ++i) if (!in.Text(*decisions, run_detail::kRankKeys[i], out.rankDecisions[i], false)) return false;
    }
    return true;
}

bool LoadRisks(Reader& in, const JsonValue& list, std::vector<RiskDef>& out) {
    in.where = "risks";
    if (list.kind != Kind::Array) return in.Fail("must be a list");
    for (const auto& item : list.array) {
        RiskDef risk;
        if (!in.Shape(item, {"id", "text"}) || !in.Id(item, "risk_", risk.id) || !in.Text(item, "text", risk.text)) return false;
        if (std::find(std::begin(kRisks), std::end(kRisks), risk.id) == std::end(kRisks)) return in.Fail("the game does not know " + risk.id);
        if (std::any_of(out.begin(), out.end(), [&](const RiskDef& other) { return other.id == risk.id; })) return in.Fail(risk.id + " is there twice");
        out.push_back(std::move(risk));
    }
    return true;
}

// A promise that nobody could keep. The boons of a chapter come in a file of their own, and perhaps later than the chapter: until the first of
// them is there, none of them is missed.
bool CheckPromises(Reader& in, const RunContent& content) {
    for (const auto& chapter : content.chapters) for (const auto& room : chapter.rooms) for (const auto& id : room.offersOneOf) {
        in.where = room.id;
        const auto boon = std::find_if(content.boons.begin(), content.boons.end(), [&](const BoonDef& b) { return b.id == id; });
        if (boon == content.boons.end()) {
            if (std::any_of(content.boons.begin(), content.boons.end(), [&](const BoonDef& b) { return b.fromChapterId == chapter.id; })) return in.Fail("offersOneOf: there is no " + id);
        } else if (boon->rarity >= run_detail::kSecretRarity && room.kind != RoomKind::Hidden) return in.Fail("offersOneOf: only a hidden room has " + id);
    }
    return true;
}

bool LoadAll(Reader& in, const std::vector<const JsonValue*>& files, const RunCatalog& catalog, RunContent& out) {
    in.where = "catalog";
    for (const auto& [id, cost] : catalog.threatCosts) if (cost < 1) return in.Fail("the threat cost of " + id + " must be at least 1");
    out.threatCosts = catalog.threatCosts;
    out.needsGround = catalog.needsGround;
    const JsonValue* doors = nullptr;
    for (const JsonValue* file : files) {
        in.where = "run data";
        if (!in.Shape(*file, {"doorText", "risks", "chapters", "boons"})) return false;
        if (file->Find("doorText") && doors) { in.where = "doorText"; return in.Fail("is there twice"); }
        if (file->Find("doorText")) doors = file;
        if (const JsonValue* risks = file->Find("risks"); risks && !LoadRisks(in, *risks, out.risks)) return false;
    }
    const JsonValue none;
    if (!LoadDoorText(in, doors ? *doors : none, out.doorText)) return false;
    for (const JsonValue* file : files) {
        const JsonValue* list = file->Find("chapters");
        if (!list) continue;
        in.where = "chapters";
        if (list->kind != Kind::Array) return in.Fail("needs a list");
        for (const auto& item : list->array) {
            ChapterDef chapter;
            in.where = "chapter " + std::to_string(out.chapters.size() + 1);
            if (!LoadChapter(in, item, catalog, chapter)) return false;
            for (const auto& other : out.chapters) if (other.id == chapter.id) { in.where = chapter.id; return in.Fail("duplicate id"); }
            if (chapter.hardHeal > 0 && out.doorText.hard.empty()) { in.where = chapter.id; return in.Fail("has a hardHeal, but doorText has no \"hard\" that says so on the door"); }
            out.chapters.push_back(std::move(chapter));
        }
    }
    in.where = "chapters";
    if (out.chapters.empty()) return in.Fail("needs a non-empty list");
    bool boons = false;
    for (const JsonValue* file : files) {
        const JsonValue* list = file->Find("boons");
        if (!list) continue;
        in.where = "boons";
        if (list->kind != Kind::Array) return in.Fail("needs a list");
        boons = true;
        for (const auto& item : list->array) {
            BoonDef boon;
            in.where = "boon " + std::to_string(out.boons.size() + 1);
            if (!LoadBoon(in, item, catalog, boon)) return false;
            for (const auto& other : out.boons) if (other.id == boon.id) return in.Fail("duplicate id");
            if (!boon.fromChapterId.empty() && std::none_of(out.chapters.begin(), out.chapters.end(), [&](const ChapterDef& c) { return c.id == boon.fromChapterId; })) return in.Fail("unknown chapter " + boon.fromChapterId);
            out.boons.push_back(std::move(boon));
        }
    }
    in.where = "boons";
    if (!boons) return in.Fail("needs a list");
    // What a seed offers depends on this order, so it must not depend on how the boons are spread over files.
    const auto place = [&](const BoonDef& boon) { return std::find(catalog.behaviours.begin(), catalog.behaviours.end(), boon.behaviour) - catalog.behaviours.begin(); };
    std::stable_sort(out.boons.begin(), out.boons.end(), [&](const BoonDef& a, const BoonDef& b) { return place(a) < place(b); });
    return CheckRequirements(in, out.boons) && CheckPromises(in, out);
}

}  // namespace

Result LoadRunContent(const std::vector<JsonValue>& files, const RunCatalog& catalog, RunContent& out) {
    Reader in;
    RunContent loaded;
    std::vector<const JsonValue*> all;
    for (const JsonValue& file : files) all.push_back(&file);
    if (!LoadAll(in, all, catalog, loaded)) return Result::Fail(in.error);
    out = std::move(loaded);
    return {};
}

Result LoadRunContent(const JsonValue& chapters, const JsonValue& boons, const RunCatalog& catalog, RunContent& out) { return LoadRunContent(std::vector<JsonValue>{chapters, boons}, catalog, out); }

}  // namespace hata
