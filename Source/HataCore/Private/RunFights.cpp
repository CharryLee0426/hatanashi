// Who stands behind a door: the group, what the door warns of, and the one who knows the hero. DESIGN.md 1.4.
// Nothing here has any effect on a room without groups, and nothing about risks and veterans on the first chapter.
#include "RunShared.h"
#include <algorithm>
#include <limits>
#include <string_view>

namespace hata {

namespace run_detail {

namespace {

constexpr int kRiskFromDepth = 3;
constexpr std::uint32_t kRiskPercent = 35;
constexpr Tick kHornTicks = 90;
constexpr int kSecondWaveBudget = 4;
constexpr std::size_t kFreshAtLeast = 2;

// The first chapter shows its four kinds without keeping a record, and saves from before version 3 have none.
bool KnowsKind(const RunContent& content, const Profile& profile, std::string_view enemyId) {
    if (Has(profile.metEnemies, enemyId)) return true;
    return !content.chapters.empty() && std::any_of(content.chapters.front().rooms.begin(), content.chapters.front().rooms.end(), [&](const RoomDef& room) { return Has(room.enemies, enemyId); });
}

int UnknownKinds(const RunContent& content, const Profile& profile, const std::vector<std::string>& group) {
    int count = 0;
    for (auto it = group.begin(); it != group.end(); ++it) count += std::find(group.begin(), it, *it) == it && !KnowsKind(content, profile, *it);
    return count;
}

int GroupCost(const RunContent& content, const std::vector<std::string>& group) {
    int total = 0;
    for (const auto& id : group) total += CostOf(content, id);
    return total;
}

std::string GroupKey(const ChapterDef& chapter, const RoomDef& room, int index) {
    const int own = static_cast<int>(room.groups.size());
    return index < own ? room.id + "/" + std::to_string(index) : chapter.id + "/" + std::to_string(index - own);
}

// The one who killed him last time stands in this group, and has not been met on this run.
bool KillerWaits(const RunContent& content, const Profile& profile, const ChapterDef& chapter, RoomKind kind, int depth, const std::vector<std::string>& group) {
    constexpr std::string_view kEnemy = "enemy_";     // a boss does not wait on the road
    const std::string_view killer = profile.lastRun.killedBy;
    return IsLater(content, chapter) && depth >= kRiskFromDepth && kind == RoomKind::Combat && !profile.run.killerMet && killer.substr(0, kEnemy.size()) == kEnemy && Has(group, killer);
}

// Four points of the same kinds that stand there already, so nobody comes who is new to him or whom the ground does not suit.
std::vector<std::string> SecondWave(const RunContent& content, const RunState& run, const std::vector<std::string>& group, std::size_t places) {
    std::vector<std::string> wave;
    Rng rng = Stream(run, "wave", run.depth, run.roomId);
    for (int budget = kSecondWaveBudget; wave.size() < places;) {
        std::vector<const std::string*> pool;
        for (auto it = group.begin(); it != group.end(); ++it) if (std::find(group.begin(), it, *it) == it && CostOf(content, *it) > 0 && CostOf(content, *it) <= budget) pool.push_back(&*it);
        if (pool.empty()) break;
        wave.push_back(*pool[rng.Below(static_cast<std::uint32_t>(pool.size()))]);
        budget -= CostOf(content, wave.back());
    }
    return wave;
}

}  // namespace

bool GroundFits(const RunContent& content, const RoomDef& room, const std::vector<std::string>& group) {
    return std::all_of(content.needsGround.begin(), content.needsGround.end(), [&](const auto& need) { return !Has(group, need.first) || Has(room.ground, need.second); });
}

const std::vector<std::string>& GroupAt(const ChapterDef& chapter, const RoomDef& room, int index) {
    static const std::vector<std::string> none;
    const std::size_t i = static_cast<std::size_t>(index);
    if (index < 0 || i >= room.groups.size() + chapter.deck.size()) return none;
    return i < room.groups.size() ? room.groups[i] : chapter.deck[i - room.groups.size()];
}

// The room's own groups first, none twice before he has beaten all of them. After that they are drawn together with the deck of the
// chapter, in combat and story rooms: an elite stays as hard as it was written. As long as the deck has two or more groups for this door
// that he has beaten nowhere yet, only those come; a single one would stand behind every door. More than one kind that he has never
// beaten is too much at once; when nothing else is left, the group with the fewest of them is named all the same, and the caller sees by
// `unknown` that this door had better stay away.
GroupPick DrawGroup(const RunContent& content, const Profile& profile, const ChapterDef& chapter, const RoomDef& room, int depth) {
    const int own = static_cast<int>(room.groups.size()), deck = static_cast<int>(chapter.deck.size());
    if (!own) return {};
    const auto unknown = [&](int i) { return UnknownKinds(content, profile, GroupAt(chapter, room, i)); };
    std::vector<int> pool;
    bool allBeaten = true;
    for (int i = 0; i < own; ++i) {
        if (Has(profile.seenGroups, GroupKey(chapter, room, i))) continue;
        allBeaten = false;
        if (unknown(i) <= 1) pool.push_back(i);
    }
    if (pool.empty()) {
        for (int i = 0; i < own; ++i) if (Has(profile.seenGroups, GroupKey(chapter, room, i)) && unknown(i) <= 1) pool.push_back(i);
        const int budget = depth >= 1 && depth <= static_cast<int>(chapter.budgets.size()) ? chapter.budgets[static_cast<std::size_t>(depth - 1)] : room.threatBudget;
        std::vector<int> fresh;
        for (int i = own; allBeaten && DrawsFromDeck(room) && i < own + deck; ++i) {
            const std::vector<std::string>& group = GroupAt(chapter, room, i);
            const int cost = GroupCost(content, group);
            if (cost > budget || cost < budget - kDeckSlack || !GroundFits(content, room, group) || unknown(i) > 1) continue;
            pool.push_back(i);
            if (!Has(profile.seenGroups, GroupKey(chapter, room, i))) fresh.push_back(i);
        }
        if (fresh.size() >= kFreshAtLeast) pool = std::move(fresh);
    }
    if (pool.empty()) {
        int fewest = std::numeric_limits<int>::max();
        for (int i = 0; i < own; ++i) {
            const int count = unknown(i);
            if (count < fewest) pool.clear();
            fewest = std::min(fewest, count);
            if (count == fewest) pool.push_back(i);
        }
    }
    const int index = pool[Stream(profile.run, "group", depth, room.id).Below(static_cast<std::uint32_t>(pool.size()))];
    return {index, unknown(index)};
}

// One plain fight of a depth may be more than it looks, and says so. Not the one in which his killer waits: one surprise is enough.
void DrawRisk(const RunContent& content, const Profile& profile, const ChapterDef& chapter, int depth, std::vector<RoomChoice>& doors) {
    if (!IsLater(content, chapter) || depth < kRiskFromDepth || content.risks.empty()) return;
    Rng rng = Stream(profile.run, "risk", depth);
    if (rng.Below(100) >= kRiskPercent) return;
    std::vector<RoomChoice*> plain;
    for (RoomChoice& door : doors) {
        const RoomDef* room = door.kind == RoomKind::Combat ? FindRoom(chapter, door.roomId) : nullptr;
        if (room && door.group >= 0 && !KillerWaits(content, profile, chapter, door.kind, depth, GroupAt(chapter, *room, door.group))) plain.push_back(&door);
    }
    if (plain.empty()) return;
    RoomChoice& door = *plain[rng.Below(static_cast<std::uint32_t>(plain.size()))];
    const std::size_t foes = GroupAt(chapter, *FindRoom(chapter, door.roomId), door.group).size();
    std::vector<const RiskDef*> fitting;
    for (const RiskDef& risk : content.risks) if (risk.id != kRiskThree || foes >= 3) fitting.push_back(&risk);        // three at once need to be three
    if (!fitting.empty()) door.risk = fitting[rng.Below(static_cast<std::uint32_t>(fitting.size()))]->id;
}

int DrawVeteran(const RunContent& content, const Profile& profile, const ChapterDef& chapter, const RoomDef& room) {
    const RunState& run = profile.run;
    const std::vector<std::string>& group = GroupAt(chapter, room, run.group);
    if (KillerWaits(content, profile, chapter, room.kind, run.depth, group)) return static_cast<int>(std::find(group.begin(), group.end(), profile.lastRun.killedBy) - group.begin());
    if (run.risk != kRiskVeteran || group.empty()) return -1;
    return static_cast<int>(Stream(run, "veteran", run.depth, room.id).Below(static_cast<std::uint32_t>(std::min(group.size(), AtOnce(chapter)))));
}

}  // namespace run_detail

FightPlan RunDirector::Plan() const {
    using namespace run_detail;
    const RunState& run = profile_.run;
    FightPlan plan;
    plan.enemies = Spawns();
    if (Group() < 0) return plan;
    std::vector<std::string> all = plan.enemies;
    const ChapterDef* chapter = FindChapter(content_, run.chapterId);
    const RoomDef* room = chapter ? FindRoom(*chapter, run.roomId) : nullptr;
    if (room && room->alone > 0) {                    // an elite room, so there is neither a risk nor a veteran; and the loader has seen that somebody is left
        const auto rest = all.begin() + room->alone;
        for (auto next = all.begin() + 1; next < rest; ++next) plan.waves.push_back({{*next}, 0, 0});
        plan.waves.push_back({{rest, all.end()}, 0, 0});
        plan.enemies.resize(1);
        return plan;
    }
    const std::size_t most = chapter ? AtOnce(*chapter) : kMaxFoes;
    int veteran = run.veteran;
    if (chapter && chapter->atOnce > 0) {
        if (veteran >= static_cast<int>(most) && veteran < static_cast<int>(all.size())) { std::swap(all[0], all[static_cast<std::size_t>(veteran)]); veteran = 0; }     // whoever waits for him stands there from the beginning
        for (std::size_t next = most; next < all.size(); ++next) plan.waves.push_back({{all[next]}, static_cast<int>(most) - 1, 0});
        plan.enemies = all;
    } else for (std::size_t from = kMaxFoes; from < all.size(); from += kMaxFoes - 1) {
        WaveDef& wave = plan.waves.emplace_back();
        wave.enemies.assign(all.begin() + static_cast<std::ptrdiff_t>(from), all.begin() + static_cast<std::ptrdiff_t>(std::min(all.size(), from + kMaxFoes - 1)));
    }
    plan.enemies.resize(std::min(all.size(), most));
    plan.veteran = veteran < static_cast<int>(plan.enemies.size()) ? veteran : -1;
    plan.extraAttackers = run.risk == kRiskThree ? 1 : 0;
    if (run.risk == kRiskSecondWave) {
        const std::size_t half = plan.enemies.size() / 2;
        WaveDef wave{SecondWave(content_, run, all, most - half), static_cast<int>(half), kHornTicks};
        if (!wave.enemies.empty()) plan.waves.push_back(std::move(wave));
    }
    return plan;
}

float RunDirector::FightWon(bool fought) {
    using namespace run_detail;
    RunState& run = profile_.run;
    const ChapterDef* chapter = run.active ? FindChapter(content_, run.chapterId) : nullptr;
    const RoomDef* room = chapter ? FindRoom(*chapter, run.roomId) : nullptr;
    if (!room || !HasFight(*room) || run.won) return 0.0f;
    run.won = true;
    if (room->encounter.kind == EncounterKind::Rearguard && run.rewardTaken && !run.encounterWell) fought = false;        // he left before the end: EncounterDone
    const std::vector<std::string> beaten = Spawns();
    if (fought) {
        for (const auto& id : beaten) Note(profile_.metEnemies, id);
        if (Group() >= 0) Note(profile_.seenGroups, GroupKey(*chapter, *room, Group()));
    }
    if (fought && room->kind == RoomKind::Elite) MoreOrders(content_, run, chapter->orders.elite);
    if (fought && run.given == 0 && std::any_of(run.boons.begin(), run.boons.end(), [&](const std::string& id) {
        return std::any_of(content_.boons.begin(), content_.boons.end(), [&](const BoonDef& b) { return b.id == id && b.behaviour == "order_alone"; }); })) MoreOrders(content_, run, 1);
    const bool veteran = run.veteran >= 0 && run.veteran < static_cast<int>(beaten.size());
    if (veteran && run.killerMet && beaten[static_cast<std::size_t>(run.veteran)] == profile_.lastRun.killedBy) run.killerBeaten = true;
    // Whoever has held the ferry until all of them were on board: a gourd of water comes flying from the boat. DESIGN.md 5.7 has what it is worth.
    const bool full = room->encounter.kind == EncounterKind::Rearguard && run.encounterWell;
    const int heals = (veteran || !run.risk.empty() || room->kind == RoomKind::Elite ? chapter->hardHeal : 0) + (full ? kFullBoatHeal : 0);
    if (heals <= 0) return 0.0f;
    FighterDef hero;
    hero.maxHealth = baseHealth_;
    return std::clamp(ApplyBoons(hero).maxHealth - run.health, 0.0f, static_cast<float>(heals));
}

}  // namespace hata
