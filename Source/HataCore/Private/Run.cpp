#include "RunShared.h"
#include <algorithm>
#include <iterator>
#include <limits>
#include <string_view>
#include <utility>

namespace hata {

namespace run_detail {

// Earliest deadline first, which finds a way whenever one exists.
bool Schedule(const ChapterDef& chapter, const std::vector<std::size_t>& rooms, const std::vector<int>& places, std::vector<int>& depthOf) {
    std::size_t placed = 0;
    std::vector<bool> done(rooms.size(), false);
    for (int depth = 1; depth <= chapter.roomsBeforeBoss; ++depth) for (int place = 0; place < places[static_cast<std::size_t>(depth)]; ++place) {
        std::size_t best = rooms.size();
        for (std::size_t i = 0; i < rooms.size(); ++i) {
            const RoomDef& room = chapter.rooms[rooms[i]];
            if (done[i] || room.depthMin > depth || room.depthMax < depth) continue;
            if (best == rooms.size() || room.depthMax < chapter.rooms[rooms[best]].depthMax) best = i;
        }
        if (best == rooms.size()) break;
        done[best] = true;
        depthOf[rooms[best]] = depth;
        ++placed;
    }
    return placed == rooms.size();
}

bool ScheduleAroundBeats(const ChapterDef& chapter, const std::vector<std::size_t>& clueRooms, const std::vector<std::size_t>& others, std::vector<int>& depthOf) {
    std::vector<int> places(static_cast<std::size_t>(chapter.roomsBeforeBoss) + 1, 1);
    const auto close = [&] { for (const RoomDef& room : chapter.rooms) if (room.beat) places[static_cast<std::size_t>(std::clamp(room.depthMin, 1, chapter.roomsBeforeBoss))] = 0; };
    close();
    if (!Schedule(chapter, clueRooms, places, depthOf)) return false;
    std::fill(places.begin(), places.end(), static_cast<int>(kMaxDoors) - 1);
    close();
    for (const std::size_t i : clueRooms) --places[static_cast<std::size_t>(depthOf[i])];
    return Schedule(chapter, others, places, depthOf);
}

const ChapterDef* FindChapter(const RunContent& content, std::string_view id) {
    for (const auto& c : content.chapters) if (c.id == id) return &c;
    return nullptr;
}
const RoomDef* FindRoom(const ChapterDef& chapter, std::string_view id) {
    for (const auto& r : chapter.rooms) if (r.id == id) return &r;
    return nullptr;
}

int CostOf(const RunContent& content, std::string_view enemyId) {
    for (const auto& [id, cost] : content.threatCosts) if (id == enemyId) return cost;
    return 0;
}

Rng Stream(const RunState& run, std::string_view purpose, int depth, std::string_view roomId) {
    std::uint64_t h = 0xCBF29CE484222325ull;
    const auto byte = [&](std::uint64_t b) { h = (h ^ (b & 0xFF)) * 0x100000001B3ull; };
    for (int i = 0; i < 64; i += 8) byte(run.seed >> i);
    for (const std::string_view s : {std::string_view(run.chapterId), purpose, roomId}) { for (const char c : s) byte(static_cast<unsigned char>(c)); byte(0xFF); }
    for (int i = 0; i < 32; i += 8) byte(static_cast<std::uint32_t>(depth) >> i);
    return Rng(h);
}

}  // namespace run_detail

namespace {

using namespace run_detail;

constexpr std::size_t kOfferCount = 3;
constexpr float kRestHeal = 30.0f;
constexpr int kCoinsPerThreat = 3;
constexpr int kMaxCoins = 1'000'000;
constexpr int kPrice[kSecretRarity + 1] = {30, 55, 85, 85};

std::string Join(std::string_view a, std::string_view b, std::string_view c = {}) { std::string s(a); s += b; s += c; return s; }

const BoonDef* FindBoon(const RunContent& content, std::string_view id) {
    for (const auto& b : content.boons) if (b.id == id) return &b;
    return nullptr;
}
const RoomDef* BossRoom(const ChapterDef& chapter) {
    for (const auto& r : chapter.rooms) if (r.kind == RoomKind::Boss) return &r;
    return nullptr;
}

Profile::ChapterTime& TimeFor(Profile& profile, std::string_view chapterId) {
    for (auto& t : profile.times) if (t.id == chapterId) return t;
    profile.times.emplace_back();
    profile.times.back().id = chapterId;
    return profile.times.back();
}

template <typename T> T TakeRandom(std::vector<T>& pool, Rng& rng) {
    const std::size_t i = rng.Below(static_cast<std::uint32_t>(pool.size()));
    T value = pool[i];
    pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(i));
    return value;
}

bool Unlocked(const RoomDef& room, const Profile& profile) { return room.requiresFlag.empty() || profile.HasFlag(room.requiresFlag); }

bool ClearedBefore(const Profile& profile, std::string_view chapterId) {
    return std::any_of(profile.times.begin(), profile.times.end(), [&](const Profile::ChapterTime& t) { return t.id == chapterId && t.cleared; });
}

// A beat he had not seen when this run began. A save is only text, and a room it names may be anything by now: only a beat is one of
// them, and only for beats does the loader make sure that they begin before the boss.
bool AwaitedBeat(const RoomDef& room, const RunState& run) { return room.beat && Has(run.beats, room.id); }

// In a chapter with beats. Those he had not seen when the run began stand at their first depth, alone, and all other rooms are placed
// around them, those with the least choice first: no rest, shop or elite may drop out. The random way can end in a corner; then the
// order that the loader has tried is taken.
std::vector<int> PlaceAroundBeats(const ChapterDef& chapter, const Profile& profile) {
    std::vector<int> depthOf(chapter.rooms.size(), 0);
    std::vector<int> free(static_cast<std::size_t>(chapter.roomsBeforeBoss) + 1, static_cast<int>(kMaxDoors) - 1);
    std::vector<std::size_t> clueRooms, others, seenBeats;
    for (std::size_t i = 0; i < chapter.rooms.size(); ++i) {
        const RoomDef& room = chapter.rooms[i];
        if (AwaitedBeat(room, profile.run)) { depthOf[i] = room.depthMin; free[static_cast<std::size_t>(room.depthMin)] = 0; continue; }
        if (!IsOrdinary(room) || !Unlocked(room, profile) || (room.kind == RoomKind::Combat && room.clueFlags.empty())) continue;
        // A talk without a fight is not heard twice, except by somebody to whom the whole chapter is told again.
        if (room.beat && room.threatBudget == 0 && !ClearedBefore(profile, chapter.id)) continue;
        (room.beat ? seenBeats : room.clueFlags.empty() ? others : clueRooms).push_back(i);
    }
    const std::vector<int> fixed = depthOf;

    Rng rng = Stream(profile.run, "anchors", 0);
    const auto choices = [&](std::size_t i) {
        const RoomDef& room = chapter.rooms[i];
        int count = 0;
        for (int d = std::max(1, room.depthMin); d <= std::min(chapter.roomsBeforeBoss, room.depthMax); ++d) count += free[static_cast<std::size_t>(d)] > 0;
        return count;
    };
    const auto placeAll = [&](std::vector<std::size_t> rooms, int least) {        // least: how many places must be free where one of them goes
        for (std::size_t i = rooms.size(); i > 1; --i) std::swap(rooms[i - 1], rooms[rng.Below(static_cast<std::uint32_t>(i))]);
        std::stable_sort(rooms.begin(), rooms.end(), [&](std::size_t a, std::size_t b) { return choices(a) < choices(b); });
        for (const std::size_t i : rooms) {
            const RoomDef& room = chapter.rooms[i];
            std::vector<int> options;
            int most = least;
            for (int d = std::max(1, room.depthMin); d <= std::min(chapter.roomsBeforeBoss, room.depthMax); ++d) {
                const int here = free[static_cast<std::size_t>(d)];
                if (here > most) { most = here; options.clear(); }
                if (here == most) options.push_back(d);
            }
            if (options.empty()) return false;
            depthOf[i] = options[rng.Below(static_cast<std::uint32_t>(options.size()))];
            --free[static_cast<std::size_t>(depthOf[i])];
        }
        return true;
    };
    std::vector<std::size_t> rest = others;
    rest.insert(rest.end(), seenBeats.begin(), seenBeats.end());
    if (placeAll(clueRooms, static_cast<int>(kMaxDoors) - 1) && placeAll(rest, 1)) return depthOf;
    depthOf = fixed;
    ScheduleAroundBeats(chapter, clueRooms, others, depthOf);
    for (const std::size_t i : seenBeats) depthOf[i] = chapter.rooms[i].depthMin;
    return depthOf;
}

// Everything except plain fights appears at exactly one depth per run. The depth depends only on the seed, not on the
// path taken, and rooms with clues never share a depth: every clue of a run can therefore be collected in that run.
std::vector<int> PlaceAnchors(const ChapterDef& chapter, const Profile& profile) {
    if (std::any_of(chapter.rooms.begin(), chapter.rooms.end(), [](const RoomDef& room) { return room.beat; })) return PlaceAroundBeats(chapter, profile);
    std::vector<int> depthOf(chapter.rooms.size(), 0);
    std::vector<std::size_t> load(static_cast<std::size_t>(chapter.roomsBeforeBoss) + 1, 0);
    std::vector<std::size_t> clueRooms, others;
    for (std::size_t i = 0; i < chapter.rooms.size(); ++i) {
        const RoomDef& room = chapter.rooms[i];
        if (!IsOrdinary(room) || !Unlocked(room, profile)) continue;
        if (!room.clueFlags.empty()) clueRooms.push_back(i);
        else if (room.kind != RoomKind::Combat) others.push_back(i);
    }
    std::stable_sort(clueRooms.begin(), clueRooms.end(), [&](std::size_t a, std::size_t b) { return chapter.rooms[a].depthMax < chapter.rooms[b].depthMax; });

    Rng rng = Stream(profile.run, "anchors", 0);
    const auto place = [&](std::size_t index, std::size_t maxLoad) {
        const RoomDef& room = chapter.rooms[index];
        std::vector<int> options;
        std::size_t least = maxLoad;
        for (int d = std::max(1, room.depthMin); d <= std::min(chapter.roomsBeforeBoss, room.depthMax); ++d) {
            const std::size_t l = load[static_cast<std::size_t>(d)];
            if (l < least) { least = l; options.clear(); }
            if (l == least && l < maxLoad) options.push_back(d);
        }
        if (options.empty()) return false;
        const int depth = options[rng.Below(static_cast<std::uint32_t>(options.size()))];
        depthOf[index] = depth;
        ++load[static_cast<std::size_t>(depth)];
        return true;
    };
    bool apart = true;
    for (const std::size_t i : clueRooms) apart = apart && place(i, 1);
    if (!apart) {
        for (const std::size_t i : clueRooms) depthOf[i] = 0;
        Schedule(chapter, clueRooms, std::vector<int>(load.size(), 1), depthOf);
        std::fill(load.begin(), load.end(), std::size_t{0});
        for (const std::size_t i : clueRooms) ++load[static_cast<std::size_t>(depthOf[i])];
    }
    for (const std::size_t i : others) place(i, kMaxDoors - 1);   // always leaves one door for a plain fight
    return depthOf;
}

// Where a shop or a rest stands for the second time (RoomDef::againMin): never on the depth of a beat that he has not seen, and only where the others leave a place. 0 = nowhere.
int SecondPlace(const ChapterDef& chapter, const Profile& profile, const RoomDef& room, const std::vector<int>& anchors) {
    if (room.againMin <= 0) return 0;
    std::vector<int> options;
    for (int d = room.againMin; d <= std::min(chapter.roomsBeforeBoss, room.againMax); ++d) {
        const bool beat = std::any_of(chapter.rooms.begin(), chapter.rooms.end(), [&](const RoomDef& r) { return r.depthMin == d && AwaitedBeat(r, profile.run); });
        if (!beat && std::count(anchors.begin(), anchors.end(), d) < static_cast<std::ptrdiff_t>(kMaxDoors) - 1) options.push_back(d);
    }
    return options.empty() ? 0 : options[Stream(profile.run, "again", 0, room.id).Below(static_cast<std::uint32_t>(options.size()))];
}

bool HiddenOpen(const RoomDef& room, const Profile& profile) {
    if (room.kind != RoomKind::Hidden || !profile.HasFlag(room.requiresFlag)) return false;
    return profile.run.depth >= room.depthMin && profile.run.depth <= room.depthMax && !Has(profile.run.visitedRooms, room.id);
}

// A combat room he has seen may come anywhere in the half of the chapter in which it begins, and as deep as before.
bool ReachesDepth(const ChapterDef& chapter, const Profile& profile, const RoomDef& room, int depth) {
    if (room.depthMin <= depth && depth <= room.depthMax) return true;
    if (!chapter.halfDepth || !Has(profile.seenRooms, room.id)) return false;
    return room.depthMin <= chapter.halfDepth ? depth <= std::max(chapter.halfDepth, room.depthMax) : depth > chapter.halfDepth;
}

// Whether this chapter offers the boon at all: some speak of things that no earlier one has.
bool IsTold(const RunContent& content, const BoonDef& boon, const ChapterDef* chapter) { return boon.fromChapterId.empty() || (chapter && ReachedChapter(content, chapter->id, boon.fromChapterId)); }

// Whether something that he has already leaves nothing for this one to do: 宽旗 is a dead card in the hands of whoever goes without a banner, and the other way round.
bool IsRuledOut(const RunContent& content, const BoonDef& boon, const std::vector<std::string>& owned) {
    return std::any_of(content.boons.begin(), content.boons.end(), [&](const BoonDef& b) { return Has(owned, b.id) && (Has(boon.excludes, b.id) || Has(b.excludes, boon.id)); });
}

bool Eligible(const RunContent& content, const BoonDef& boon, const Profile& profile, bool secretRoom) {
    if (!IsTold(content, boon, FindChapter(content, profile.run.chapterId))) return false;
    if (Has(profile.run.boons, boon.id) || boon.minRank > profile.rank) return false;
    if (boon.rarity >= kSecretRarity && !secretRoom) return false;
    if (IsRuledOut(content, boon, profile.run.boons)) return false;
    return std::all_of(boon.requires_.begin(), boon.requires_.end(), [&](const std::string& id) { return Has(profile.run.boons, id); });
}

bool GivesThemedBoon(RoomKind kind) { return kind == RoomKind::Combat || kind == RoomKind::Elite || kind == RoomKind::Story; }

// Depends on the seed and the rank only, never on the boons already taken: a school that has nothing for his rank is no promise. Neighbours in the room list get different schools, so
// rooms that share a depth can be put side by side in the data to make their doors a choice.
std::string_view RolledSchool(const RunContent& content, const Profile& profile, const ChapterDef& chapter, const RoomDef& room, int depth) {
    if (!GivesThemedBoon(room.kind)) return {};
    std::vector<std::string_view> schools;
    for (const auto& b : content.boons) if (b.rarity < kSecretRarity && b.minRank <= profile.rank && IsTold(content, b, &chapter) && std::find(schools.begin(), schools.end(), b.school) == schools.end()) schools.push_back(b.school);
    if (schools.empty()) return {};
    const std::size_t shift = Stream(profile.run, "theme", depth).Below(static_cast<std::uint32_t>(schools.size()));
    return schools[(static_cast<std::size_t>(&room - chapter.rooms.data()) + shift) % schools.size()];
}

// The school promised on the door. The room's offers always include one of its boons; empty once the school has run out.
std::string_view ThemeSchool(const RunContent& content, const Profile& profile, const ChapterDef& chapter, const RoomDef& room, int depth) {
    const std::string_view school = RolledSchool(content, profile, chapter, room, depth);
    for (const auto& b : content.boons) if (b.school == school && Eligible(content, b, profile, false)) return school;
    return {};
}

// Replaces the marker in a door text, for example "{rank}". The loader makes sure that it is there.
std::string Fill(std::string text, std::string_view marker, std::string_view value) {
    if (const std::size_t at = text.find(marker); at != std::string::npos) text.replace(at, marker.size(), value);
    return text;
}

std::string Preview(const RunContent& content, const Profile& profile, const ChapterDef& chapter, const RoomDef& room) {
    const DoorText& text = content.doorText;
    const std::size_t rank = static_cast<std::size_t>(chapter.promotesTo);
    switch (room.kind) {
        case RoomKind::Rest: return Fill(text.rest, "{health}", std::to_string(static_cast<int>(kRestHeal)));
        case RoomKind::Shop: return text.shop;
        case RoomKind::Hidden: return text.hidden;
        case RoomKind::Boss: return (chapter.promotesTo > profile.rank && rank < text.rankNames.size() ? Fill(text.promotion, "{rank}", text.rankNames[rank]) : !chapter.lastDoor.empty() && !run_detail::Won(profile, chapter.id) ? chapter.lastDoor : text.rematch) + (room.heals ? "·" + room.healsText : std::string());
        default: break;
    }
    const std::string_view school = ThemeSchool(content, profile, chapter, room, profile.run.depth + 1);
    const std::string reward = school.empty() ? text.boon : Fill(text.schoolBoon, "{school}", school);
    return room.kind == RoomKind::Elite ? Fill(text.elite, "{reward}", reward) : reward;
}

// Whether a boon speaks for what his new rank can do: a school that only this rank has opened, and where there is none, bracing.
std::vector<const BoonDef*> BoonsOfRank(const RunContent& content, const Profile& profile) {
    std::vector<const BoonDef*> fresh, brace;
    for (const BoonDef& b : content.boons) {
        if (!Eligible(content, b, profile, false)) continue;
        const bool opened = b.minRank == profile.rank && std::none_of(content.boons.begin(), content.boons.end(), [&](const BoonDef& o) { return o.school == b.school && o.minRank < profile.rank; });
        if (opened) fresh.push_back(&b);
        if (b.behaviour.compare(0, 6, "brace_") == 0) brace.push_back(&b);
    }
    return fresh.empty() ? brace : fresh;
}

float MaxHealthWithBoons(const RunDirector& director) {
    FighterDef base;
    base.maxHealth = director.BaseHealth();
    return director.ApplyBoons(base).maxHealth;
}

RunSummary Summarise(const Profile& profile) {
    RunState run = profile.run;
    // Nobody can tell yet whether the player is away, and less than a minute has passed: count it as play.
    run_detail::SettlePause(run, true);
    RunSummary s;
    s.chapterId = std::move(run.chapterId);
    s.depth = run.depth;
    s.foundClues = std::move(run.foundClues);
    s.activeTicks = run.activeTicks;
    s.killerBeaten = run.killerBeaten;
    s.help = run.help;
    return s;
}

}  // namespace

bool ChapterOpen(const RunContent& content, const Profile& profile, std::string_view chapterId) {
    const ChapterDef* chapter = FindChapter(content, chapterId);
    if (!chapter) return false;
    const std::size_t index = static_cast<std::size_t>(chapter - content.chapters.data());
    if (index == 0 || Has(profile.unlockedChapters, chapter->id)) return true;
    for (const auto& t : profile.times) if (t.id == content.chapters[index - 1].id && t.cleared) return true;      // covers saves made before the next chapter was released
    return false;
}

bool ReachedChapter(const RunContent& content, std::string_view chapterId, std::string_view from) {
    if (from.empty()) return true;
    const ChapterDef* chapter = FindChapter(content, chapterId);
    const ChapterDef* first = FindChapter(content, from);
    return chapter && first && first <= chapter;
}

FighterDef HeroFor(const RunContent& content, const FighterDef& base, const std::vector<KitDef>& kits, Rank rank, std::string_view chapterId) {
    const KitDef* kit = KitFor(kits, rank);
    if (!kit) return base;
    const OrdersDef* orders = KitOrders(*kit, rank);
    return ApplyKit(base, *kit, ReachedChapter(content, chapterId, kit->later.fromChapterId), rank, kit->canPlant && ReachedChapter(content, chapterId, kit->banner.fromChapterId),
        orders && ReachedChapter(content, chapterId, orders->fromChapterId));
}

const EnemyDef* LaterFor(const RunContent& content, const std::vector<LaterEnemy>& later, std::string_view enemyId, std::string_view chapterId) {
    const EnemyDef* found = nullptr;                                                    // the last one that is due: the files come in the order of the chapters
    for (const LaterEnemy& one : later) if (one.def.fighter.id == enemyId && ReachedChapter(content, chapterId, one.fromChapterId)) found = &one.def;
    return found;
}

BossDef BossFor(const Profile& profile, const BossDef& def, std::string_view chapterId) {
    int passed = 0;
    if (!run_detail::Won(profile, chapterId)) for (const auto& [id, phases] : profile.bossPhasesPassed) if (id == chapterId) passed = phases;
    BossDef his = Worn(def, passed);
    // Whom the player has never met at the mound, him he has nothing to ask about, and then his sword does not stop for it either.
    if (!profile.HasFlag("flag_ch3_mound_son")) for (auto& [name, value] : his.tuning) if (name == "asks_ticks") value = 0.0f;
    return his;
}

std::string ChapterInProgress(const RunContent& content, const Profile& profile) {
    for (const auto& chapter : content.chapters) {
        const bool cleared = std::any_of(profile.times.begin(), profile.times.end(), [&](const Profile::ChapterTime& t) { return t.id == chapter.id && t.cleared; });
        if (!cleared && ChapterOpen(content, profile, chapter.id)) return chapter.id;
    }
    return {};
}

Result RunDirector::Begin(std::string_view chapterId, std::uint64_t seed) {
    // A run whose chapter or room no longer exists cannot be continued, so it must not block a new one. Before the first door
    // there is no room yet.
    const ChapterDef* running = profile_.run.active ? FindChapter(content_, profile_.run.chapterId) : nullptr;
    if (running && (profile_.run.roomId.empty() || FindRoom(*running, profile_.run.roomId))) return Result::Fail("a run is already active");
    const ChapterDef* chapter = FindChapter(content_, chapterId);
    if (!chapter) return Result::Fail(Join("unknown chapter: ", chapterId));
    if (!ChapterOpen(content_, profile_, chapterId)) return Result::Fail("chapter is locked: " + chapter->id);
    if (profile_.rank < chapter->startRank) return Result::Fail("rank is too low for " + chapter->id);
    if (EndingOpen(profile_)) return Result::Fail("the ending is being told");

    profile_.run = RunState{};
    book_ = 0;
    profile_.run.seed = seed;
    profile_.run.health = baseHealth_;
    profile_.run.help = help_;
    profile_.run.chapterId = chapter->id;
    profile_.run.active = true;
    for (const RoomDef& room : chapter->rooms) if (room.beat && !Has(profile_.seenRooms, room.id)) profile_.run.beats.push_back(room.id);
    if (!Has(profile_.unlockedChapters, chapter->id)) profile_.unlockedChapters.push_back(chapter->id);
    ++profile_.runs;
    Profile::ChapterTime& time = TimeFor(profile_, chapter->id);
    if (!time.cleared) ++time.attempts;
    run_detail::BeginOrders(content_, profile_);
    SyncClues();
    return {};
}

std::uint64_t SeedWithFirstRoom(const RunContent& content, const Profile& profile, std::string_view chapterId, std::string_view roomId, std::uint64_t seed) {
    constexpr int kTries = 256;
    for (int i = 0; i < kTries; ++i) {
        const std::uint64_t tried = seed + static_cast<std::uint64_t>(i) * 1000003u;      // far from the seeds that later runs take
        Profile ahead = profile;
        RunDirector director(content, ahead);
        if (!director.Begin(chapterId, tried).ok) break;
        for (const auto& door : director.Doors()) if (door.roomId == roomId) return tried;
    }
    return seed;
}

std::vector<RoomChoice> RunDirector::Doors() const {
    const RunState& run = profile_.run;
    const ChapterDef* chapter = run.active ? FindChapter(content_, run.chapterId) : nullptr;
    if (!chapter) return {};
    const RoomDef* boss = BossRoom(*chapter);
    if (boss && run.roomId == boss->id) return {};

    std::vector<const RoomDef*> rooms;
    const int next = run.depth + 1;
    const auto beat = std::find_if(chapter->rooms.begin(), chapter->rooms.end(), [&](const RoomDef& room) { return room.depthMin == next && AwaitedBeat(room, run); });
    if (beat != chapter->rooms.end()) {
        rooms.push_back(&*beat);
    } else if (run.depth < chapter->roomsBeforeBoss) {
        const std::vector<int> anchors = PlaceAnchors(*chapter, profile_);
        std::vector<const RoomDef*> fresh, seen, strange;           // strange: full of people he does not know yet
        const auto unknown = [&](const RoomDef& room) { return DrawGroup(content_, profile_, *chapter, room, next).unknown; };
        for (std::size_t i = 0; i < chapter->rooms.size(); ++i) {
            const RoomDef& room = chapter->rooms[i];
            if ((anchors[i] == next || SecondPlace(*chapter, profile_, room, anchors) == next) && unknown(room) <= 1) rooms.push_back(&room);
            if (anchors[i] || room.kind != RoomKind::Combat || !room.clueFlags.empty() || !ReachesDepth(*chapter, profile_, room, next) || !Unlocked(room, profile_)) continue;
            (unknown(room) > 1 ? strange : Has(run.visitedRooms, room.id) ? seen : fresh).push_back(&room);
        }
        Rng rng = Stream(run, "doors", next);
        const std::size_t wanted = std::max(kMaxDoors - 1 + rng.Below(2), rooms.size() + 1);
        while (rooms.size() < wanted && !fresh.empty()) {
            // Two doors that promise the same school are not a choice, so rooms with a school not shown yet go first.
            std::vector<const RoomDef*> other;
            for (const RoomDef* room : fresh) {
                const std::string_view school = RolledSchool(content_, profile_, *chapter, *room, next);
                if (std::none_of(rooms.begin(), rooms.end(), [&](const RoomDef* shown) { return RolledSchool(content_, profile_, *chapter, *shown, next) == school; })) other.push_back(room);
            }
            const RoomDef* picked = TakeRandom(other.empty() ? fresh : other, rng);
            fresh.erase(std::remove(fresh.begin(), fresh.end(), picked), fresh.end());
            rooms.push_back(picked);
        }
        // A repeat is better than having no choice, but never straight back into the same room if there is another.
        if (seen.size() > 1) seen.erase(std::remove_if(seen.begin(), seen.end(), [&](const RoomDef* room) { return room->id == run.roomId; }), seen.end());
        while (rooms.size() < 2 && !seen.empty()) rooms.push_back(TakeRandom(seen, rng));
        // From the second chapter on, a depth with a shop and an elite has a plain fight as well: a room he has fought in on this run, or,
        // if there is only one with several kinds that are new to him, that one. The first chapter does without it.
        if (IsLater(content_, *chapter) && std::none_of(rooms.begin(), rooms.end(), [](const RoomDef* room) { return room->kind == RoomKind::Combat; })) {
            seen.erase(std::remove_if(seen.begin(), seen.end(), [&](const RoomDef* room) { return room->id == run.roomId; }), seen.end());
            int fewest = std::numeric_limits<int>::max();
            for (const RoomDef* room : strange) fewest = std::min(fewest, unknown(*room));
            strange.erase(std::remove_if(strange.begin(), strange.end(), [&](const RoomDef* room) { return unknown(*room) > fewest; }), strange.end());
            if (std::vector<const RoomDef*>& last = seen.empty() ? strange : seen; !last.empty()) rooms.push_back(TakeRandom(last, rng));
        }
        for (std::size_t i = rooms.size(); i > 1; --i) std::swap(rooms[i - 1], rooms[rng.Below(static_cast<std::uint32_t>(i))]);
    }
    if (rooms.empty() && boss) rooms.push_back(boss);
    for (const auto& room : chapter->rooms) if (HiddenOpen(room, profile_)) rooms.push_back(&room);

    std::vector<RoomChoice> doors;
    for (const RoomDef* room : rooms) {
        const int depth = room->kind == RoomKind::Hidden ? run.depth : next;
        doors.push_back({room->id, room->kind, Preview(content_, profile_, *chapter, *room), {}, DrawGroup(content_, profile_, *chapter, *room, depth).index});
    }
    DrawRisk(content_, profile_, *chapter, next, doors);
    if (chapter->hardHeal > 0) for (RoomChoice& door : doors) if (door.kind == RoomKind::Elite || !door.risk.empty())
        door.rewardPreview = Fill(Fill(content_.doorText.hard, "{health}", std::to_string(chapter->hardHeal)), "{reward}", door.rewardPreview);
    return doors;
}

Result RunDirector::Enter(std::string_view roomId) {
    RunState& run = profile_.run;
    if (!run.active) return Result::Fail("no active run");
    const std::vector<RoomChoice> doors = Doors();
    const auto door = std::find_if(doors.begin(), doors.end(), [&](const RoomChoice& d) { return d.roomId == roomId; });
    if (door == doors.end()) return Result::Fail(Join("no door leads to ", roomId));

    // Leaving a fight is the only proof the core has that it was won, so the coins are paid here.
    const ChapterDef& chapter = *FindChapter(content_, run.chapterId);
    const RoomDef* left = FindRoom(chapter, run.roomId);
    if (left && HasFight(*left)) run.coins = std::min(kMaxCoins, run.coins + kCoinsPerThreat * left->threatBudget);

    if (left) Note(profile_.seenRooms, left->id);
    run.roomId = door->roomId;
    book_ = 0;                                         // whatever still goes on in the room behind him changes nothing any more: see KeepOrders
    // Of a bell the flag says how the last time went: nobody may tell him it was silent after it has rung, also when he did not live to the end of that fight.
    if (const EncounterDef& asks = FindRoom(chapter, run.roomId)->encounter; asks.kind == EncounterKind::Bell) profile_.ClearFlag(asks.wellFlag);
    if (door->kind != RoomKind::Hidden) ++run.depth;   // a detour: the same doors forward are still there afterwards
    run.rewardTaken = run.won = run.encounterWell = run.extraTaken = false;
    run.group = door->group;
    run.risk = door->risk;
    run.veteran = DrawVeteran(content_, profile_, chapter, *FindRoom(chapter, run.roomId));
    if (run.veteran >= 0 && GroupAt(chapter, *FindRoom(chapter, run.roomId), run.group)[static_cast<std::size_t>(run.veteran)] == profile_.lastRun.killedBy) run.killerMet = true;
    Note(run.visitedRooms, run.roomId);
    if (door->kind == RoomKind::Hidden) {
        constexpr std::string_view kRoom = "room_";
        const std::string_view id = run.roomId;
        profile_.SetFlag(Join("flag_", id.substr(0, kRoom.size()) == kRoom ? id.substr(kRoom.size()) : id, "_found"));
    }
    const float heals = door->kind == RoomKind::Rest ? kRestHeal : static_cast<float>(FindRoom(chapter, run.roomId)->heals);
    if (heals > 0) run.health = std::max(run.health, std::min(run.health + heals, MaxHealthWithBoons(*this)));
    run_detail::EnterWithOrders(content_, profile_, door->kind);
    SyncClues();
    return {};
}

std::vector<std::string> RunDirector::Spawns() const {
    const RunState& run = profile_.run;
    const ChapterDef* chapter = run.active ? FindChapter(content_, run.chapterId) : nullptr;
    const RoomDef* room = chapter ? FindRoom(*chapter, run.roomId) : nullptr;
    if (!room) return {};
    if (room->kind == RoomKind::Boss) return {chapter->bossId};
    if (!HasFight(*room)) return {};
    if (!room->groups.empty()) return GroupAt(*chapter, *room, Group());

    std::vector<std::string> spawns;
    int budget = room->threatBudget;
    const auto add = [&](const std::string& id) { spawns.push_back(id); budget -= CostOf(content_, id); };
    const auto fits = [&](const std::string& id) { const int cost = CostOf(content_, id); return cost > 0 && cost <= budget; };
    // One of each first: the mix is what makes a room different, so it must not be left to chance.
    for (const auto& id : room->enemies) if (fits(id)) add(id);
    Rng rng = Stream(run, "spawns", run.depth, room->id);
    while (true) {
        std::vector<const std::string*> pool;
        for (const auto& id : room->enemies) if (fits(id)) pool.push_back(&id);
        if (pool.empty()) return spawns;
        add(*pool[rng.Below(static_cast<std::uint32_t>(pool.size()))]);
    }
}

int RunDirector::Group() const {
    const RunState& run = profile_.run;
    const ChapterDef* chapter = run.active ? FindChapter(content_, run.chapterId) : nullptr;
    const RoomDef* room = chapter ? FindRoom(*chapter, run.roomId) : nullptr;
    if (!room) return -1;
    return GroupAt(*chapter, *room, run.group).empty() ? DrawGroup(content_, profile_, *chapter, *room, run.depth).index : run.group;
}

void RunDirector::EncounterDone(bool well) {
    RunState& run = profile_.run;
    const ChapterDef* chapter = run.active ? FindChapter(content_, run.chapterId) : nullptr;
    const RoomDef* room = chapter ? FindRoom(*chapter, run.roomId) : nullptr;
    if (!room || room->encounter.kind == EncounterKind::None) return;
    for (const std::string& id : room->encounter.men) if (std::find(run.fallen.begin(), run.fallen.end(), id) == run.fallen.end()) run.fallen.push_back(id);
    if (!well) {
        // He has gone on board and left them to it. That is no fight won, so there is nothing to choose from; FightWon asks here as well.
        if (room->encounter.kind == EncounterKind::Rearguard && !run.encounterWell) run.rewardTaken = true;
        return;
    }
    run.encounterWell = true;
    if (!room->encounter.wellFlag.empty()) profile_.SetFlag(room->encounter.wellFlag);
}

void RunDirector::PassBossPhase(int phase) {
    const ChapterDef* chapter = profile_.run.active ? FindChapter(content_, profile_.run.chapterId) : nullptr;
    const RoomDef* room = chapter ? FindRoom(*chapter, profile_.run.roomId) : nullptr;
    constexpr int kMostPhases = 9;
    if (!room || room->kind != RoomKind::Boss || phase < 0 || phase >= kMostPhases) return;
    auto& passed = profile_.bossPhasesPassed;
    auto best = std::find_if(passed.begin(), passed.end(), [&](const auto& one) { return one.first == chapter->id; });
    if (best == passed.end()) best = passed.insert(passed.end(), {chapter->id, 0});
    best->second = std::max(best->second, phase + 1);
}

int ChapterFails(const Profile& profile, std::string_view chapterId) {
    for (const auto& t : profile.times) {
        if (t.id != chapterId) continue;
        const bool playing = !t.cleared && profile.run.active && profile.run.chapterId == chapterId;
        return std::max(0, t.attempts - (run_detail::Won(profile, chapterId) || playing ? 1 : 0));               // the one that was won; Begin stops counting after it
    }
    return 0;
}

float HelpingHand(const RunContent& content, const Profile& profile, std::string_view chapterId) {
    constexpr int kFailsBefore = 3, kMostSteps = 6;
    constexpr float kHealthPerStep = 4.0f;
    const ChapterDef* chapter = FindChapter(content, chapterId);
    if (!chapter || !IsLater(content, *chapter) || ClearedBefore(profile, chapterId)) return 0.0f;
    return kHealthPerStep * static_cast<float>(std::clamp(ChapterFails(profile, chapterId) - kFailsBefore, 0, kMostSteps));
}

const std::string& BoonText(const RunContent& content, const Profile& profile, const BoonDef& boon) {
    const ChapterDef* chapter = profile.run.active ? FindChapter(content, profile.run.chapterId) : nullptr;
    if (chapter && !boon.fourthDescription.empty() && ReachedChapter(content, chapter->id, "ch4")) return boon.fourthDescription;
    if (chapter && !boon.thirdDescription.empty() && ReachedChapter(content, chapter->id, "ch3")) return boon.thirdDescription;
    return chapter && IsLater(content, *chapter) && !boon.laterDescription.empty() ? boon.laterDescription : boon.description;
}

std::vector<BoonDef> RunDirector::StartOffers() const {
    const RunState& run = profile_.run;
    const ChapterDef* chapter = run.active ? FindChapter(content_, run.chapterId) : nullptr;
    if (!chapter || !IsLater(content_, *chapter) || !run.roomId.empty() || run.startTaken) return {};
    std::vector<const BoonDef*> pool;
    for (const auto& b : content_.boons) if (b.rarity == 0 && Eligible(content_, b, profile_, false)) pool.push_back(&b);
    Rng rng = Stream(run, "start", 0);
    std::vector<BoonDef> offers;
    while (offers.size() < kOfferCount && !pool.empty()) offers.push_back(*TakeRandom(pool, rng));
    for (BoonDef& offer : offers) offer.description = BoonText(content_, profile_, offer);
    return offers;
}

Result RunDirector::TakeStart(std::string_view boonId) {
    const std::vector<BoonDef> offers = StartOffers();
    if (std::none_of(offers.begin(), offers.end(), [&](const BoonDef& b) { return b.id == boonId; })) return Result::Fail(Join("not on offer before the first door: ", boonId));
    AddBoon(boonId);
    profile_.run.startTaken = true;
    return {};
}

void RunDirector::AddBoon(std::string_view boonId) {
    RunState& run = profile_.run;
    const float before = MaxHealthWithBoons(*this);
    run.boons.emplace_back(boonId);
    run.health += std::max(0.0f, MaxHealthWithBoons(*this) - before);
}

std::vector<BoonDef> RunDirector::Offers() const {
    const RunState& run = profile_.run;
    const ChapterDef* chapter = run.active ? FindChapter(content_, run.chapterId) : nullptr;
    const RoomDef* room = chapter ? FindRoom(*chapter, run.roomId) : nullptr;
    if (!room || room->kind == RoomKind::Rest || room->kind == RoomKind::Boss) return {};
    // Whoever has warned the whole village may choose once more.
    const bool extra = run.rewardTaken && run.encounterWell && room->encounter.kind == EncounterKind::Warn && !run.extraTaken;
    if (run.rewardTaken && !extra) return {};

    const bool secret = room->kind == RoomKind::Hidden;
    const std::string_view theme = ThemeSchool(content_, profile_, *chapter, *room, run.depth);
    std::vector<const BoonDef*> pool, picked;
    for (const auto& b : content_.boons) if (Eligible(content_, b, profile_, secret)) pool.push_back(&b);

    constexpr std::uint32_t kPlain[kSecretRarity + 1] = {60, 30, 10, 0}, kRich[kSecretRarity + 1] = {30, 45, 25, 0};
    const bool hard = room->kind == RoomKind::Elite || !run.risk.empty() || run.veteran >= 0;
    const auto& weights = GivesThemedBoon(room->kind) && !hard ? kPlain : kRich;
    Rng rng = Stream(run, extra ? "offers_extra" : "offers", run.depth, room->id);
    const auto pick = [&](auto&& wanted, auto&& weightOf) {
        std::uint32_t total = 0;
        for (const BoonDef* b : pool) if (wanted(*b)) total += weightOf(*b);
        if (!total) return false;
        std::uint32_t roll = rng.Below(total);
        for (std::size_t i = 0; i < pool.size(); ++i) {
            const std::uint32_t weight = wanted(*pool[i]) ? weightOf(*pool[i]) : 0;
            if (roll >= weight) { roll -= weight; continue; }
            picked.push_back(pool[i]);
            pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(i));
            return true;
        }
        return false;
    };
    const auto byRarity = [&](const BoonDef& b) { return weights[std::clamp(b.rarity, 0, kSecretRarity)]; };
    if (!room->offersOneOf.empty()) pick([&](const BoonDef& b) { return Has(room->offersOneOf, b.id); }, [](const BoonDef&) { return 1u; });
    if (secret) while (picked.size() < kOfferCount && pick([](const BoonDef& b) { return b.rarity >= kSecretRarity; }, [](const BoonDef&) { return 1u; })) {}
    if (!theme.empty()) pick([&](const BoonDef& b) { return b.school == theme; }, byRarity);
    // From the second chapter on, one of the first two choices of a run has to show something of his new rank: the choice before the
    // first door, or else the one in the first room.
    if (IsLater(content_, *chapter) && run.depth == 1 && !secret && !extra) {
        Profile before = profile_;
        before.run.boons.clear();
        before.run.roomId.clear();
        before.run.startTaken = false;
        std::vector<const BoonDef*> wanted = BoonsOfRank(content_, before);
        const auto isWanted = [&](std::string_view id) { return std::any_of(wanted.begin(), wanted.end(), [&](const BoonDef* b) { return b->id == id; }); };
        const std::vector<BoonDef> start = RunDirector(content_, before).StartOffers();
        const bool shown = std::any_of(start.begin(), start.end(), [&](const BoonDef& b) { return isWanted(b.id); }) || std::any_of(picked.begin(), picked.end(), [&](const BoonDef* b) { return isWanted(b->id); });
        if (!shown) pick([&](const BoonDef& b) { return isWanted(b.id); }, byRarity);
    }
    while (picked.size() < kOfferCount && pick([](const BoonDef&) { return true; }, byRarity)) {}

    std::vector<BoonDef> offers;
    for (const BoonDef* b : picked) { offers.push_back(*b); offers.back().description = BoonText(content_, profile_, *b); }
    return offers;
}

Result RunDirector::Take(std::string_view boonId) {
    RunState& run = profile_.run;
    if (!run.active) return Result::Fail("no active run");
    const std::vector<BoonDef> offers = Offers();
    const auto offer = std::find_if(offers.begin(), offers.end(), [&](const BoonDef& b) { return b.id == boonId; });
    if (offer == offers.end()) return Result::Fail(Join("not on offer: ", boonId));
    const int price = Price(*offer);
    if (run.coins < price) return Result::Fail("not enough coins: costs " + std::to_string(price) + ", has " + std::to_string(run.coins));
    run.coins -= price;
    AddBoon(offer->id);
    (run.rewardTaken ? run.extraTaken : run.rewardTaken) = true;
    return {};
}

int RunDirector::Price(const BoonDef& boon) const {
    const ChapterDef* chapter = profile_.run.active ? FindChapter(content_, profile_.run.chapterId) : nullptr;
    const RoomDef* room = chapter ? FindRoom(*chapter, profile_.run.roomId) : nullptr;
    return room && room->kind == RoomKind::Shop ? kPrice[std::clamp(boon.rarity, 0, kSecretRarity)] : 0;
}

Result RunDirector::FindClue(std::string_view clueId) {
    RunState& run = profile_.run;
    const ChapterDef* chapter = run.active ? FindChapter(content_, run.chapterId) : nullptr;
    const RoomDef* room = chapter ? FindRoom(*chapter, run.roomId) : nullptr;
    if (!room || !IsOrdinary(*room) || !Has(room->clueFlags, clueId)) return Result::Fail(Join("not in this room: ", clueId));
    if (!Has(run.foundClues, clueId)) run.foundClues.emplace_back(clueId);
    profile_.SetFlag(clueId);
    SyncClues();
    return {};
}

// The only place that counts clues. Story data and doors read the flag it sets.
void RunDirector::SyncClues() {
    for (const auto& chapter : content_.chapters) for (const auto& room : chapter.rooms) {
        if (room.kind != RoomKind::Hidden) continue;
        const auto known = std::count_if(room.clueFlags.begin(), room.clueFlags.end(), [&](const std::string& clue) { return profile_.HasFlag(clue); });
        if (known >= run_detail::kCluesToOpen) profile_.SetFlag(room.requiresFlag);
    }
}

RunSummary RunDirector::Die(std::string_view killedBy) {
    if (!profile_.run.active) return {};   // two lethal hits in one frame are one death
    RunSummary summary = Summarise(profile_);
    // A boss with several bodies is one opponent: afterwards it is he who is spoken of, whichever of them has struck.
    constexpr std::string_view kBoss = "boss_";
    const ChapterDef* chapter = FindChapter(content_, profile_.run.chapterId);
    summary.killedBy = chapter && killedBy.substr(0, kBoss.size()) == kBoss ? std::string_view(chapter->bossId) : killedBy;
    ++profile_.deaths;
    profile_.lastRun = summary;
    profile_.run = RunState{};
    return summary;
}

RunSummary RunDirector::DefeatBoss(bool spearCaught) {
    const ChapterDef* chapter = profile_.run.active ? FindChapter(content_, profile_.run.chapterId) : nullptr;
    const RoomDef* room = chapter ? FindRoom(*chapter, profile_.run.roomId) : nullptr;
    if (!room || room->kind != RoomKind::Boss) return {};
    RunSummary summary = Summarise(profile_);
    summary.victory = true;
    Note(profile_.seenRooms, room->id);
    profile_.rank = std::max(profile_.rank, chapter->promotesTo);
    profile_.SetFlag(Join("flag_", chapter->id, "_cleared"));
    if (chapter->id == "ch1") {                                // of this fight alone: what is said about it afterwards must fit
        if (spearCaught) profile_.SetFlag("flag_ch1_spear_caught");
        else profile_.ClearFlag("flag_ch1_spear_caught");
    }
    Profile::ChapterTime& time = TimeFor(profile_, chapter->id);
    // The record stops here, so the seconds since the last input count now. That of the last chapter goes on to the end of the ending, which is told once: see EndingDone.
    if (IsLast(*chapter) && !time.cleared) profile_.ending = EndingStep::Names;
    else {
        if (!time.cleared) run_detail::SettlePause(time, true);
        time.cleared = true;
    }
    const std::size_t next = static_cast<std::size_t>(chapter - content_.chapters.data()) + 1;
    if (next < content_.chapters.size() && !Has(profile_.unlockedChapters, content_.chapters[next].id)) profile_.unlockedChapters.push_back(content_.chapters[next].id);
    profile_.lastRun = summary;
    profile_.run = RunState{};
    return summary;
}

FighterDef RunDirector::ApplyBoons(const FighterDef& base) const {
    constexpr std::size_t kStats = static_cast<std::size_t>(ModStat::BraceDamage) + 1;
    float add[kStats] = {}, mul[kStats];
    std::fill(std::begin(mul), std::end(mul), 1.0f);
    for (const auto& id : profile_.run.boons) {
        const BoonDef* boon = FindBoon(content_, id);
        if (!boon) continue;
        for (const auto& mod : boon->mods) { add[static_cast<std::size_t>(mod.stat)] += mod.add; mul[static_cast<std::size_t>(mod.stat)] *= mod.mul; }
    }
    // Additions first, then factors, so the order in which boons were taken does not matter.
    const auto apply = [&](ModStat stat, float value, float least) { const auto i = static_cast<std::size_t>(stat); return std::max(least, (value + add[i]) * mul[i]); };
    const auto applyTicks = [&](ModStat stat, Tick value) { return static_cast<Tick>(std::lround(apply(stat, static_cast<float>(value), 0.0f))); };

    FighterDef out = base;
    out.maxHealth = apply(ModStat::MaxHealth, base.maxHealth, 1.0f);
    out.maxStamina = apply(ModStat::MaxStamina, base.maxStamina, 1.0f);
    out.moveSpeed = apply(ModStat::MoveSpeed, base.moveSpeed, 0.5f);
    out.staminaRegenPerSecond = apply(ModStat::StaminaRegen, base.staminaRegenPerSecond, 0.0f);
    out.dodgeIFrames = std::min(applyTicks(ModStat::DodgeIFrames, base.dodgeIFrames), std::max(base.dodgeIFrames, base.dodgeTicks - base.dodgeIFrameStart));
    out.parryWindow = applyTicks(ModStat::ParryWindow, base.parryWindow);
    for (auto& move : out.moves) {
        move.damage = apply(ModStat::Damage, move.damage, 0.0f);
        move.postureDamage = apply(ModStat::PostureDamage, move.postureDamage, 0.0f);
    }
    // HealOnKill, PerfectDodgeDamage, ParryPosture and BraceDamage have no FighterDef field: BoonEffects applies them during a fight.
    return out;
}

}  // namespace hata
