// Every one of 10,000 seeds can be finished by four kinds of walkers, and the clues work for each of them.
// Shards: 4
#include "Shipped.h"
#include <algorithm>
#include <set>
using namespace shipped;

namespace {
void Problem(const char* what) { ++g_checks; ++g_failures; std::printf("FAIL %s\n", what); }
constexpr std::uint64_t kSeeds = 10000;
int Cost(const std::string& id) { return id == "enemy_charger" ? 3 : id == "enemy_ashigaru_swarmer" ? 1 : 2; }
bool Same(const std::vector<RoomChoice>& a, const std::vector<RoomChoice>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const RoomChoice& x, const RoomChoice& y) { return x.roomId == y.roomId && x.kind == y.kind && x.rewardPreview == y.rewardPreview; });
}


enum class Style { Wander, IgnoreClues, SeekHidden, OneClue };
struct Walk { bool boss = false, hidden = false, hiddenSeen = false, repeated = false; int fights = 0, rests = 0; std::set<std::string> visited; };

Walk Play(const RunContent& content, std::uint64_t seed, Style style) {
    Walk walk;
    Profile profile;
    RunDirector director(content, profile);
    Rng choice(seed ^ 0xABCDEF);
    CHECK(director.Begin("ch1", seed).ok);
    for (int step = 0; step < 32; ++step) {
        const auto doors = director.Doors();
        std::set<std::string> ids;
        std::size_t forward = 0, hidden = doors.size();
        for (std::size_t i = 0; i < doors.size(); ++i) { ids.insert(doors[i].roomId); if (doors[i].kind == RoomKind::Hidden) hidden = i; else ++forward; }
        if (doors.empty() || !forward || ids.size() != doors.size() || !Same(doors, director.Doors())) { Problem("dead end, duplicate door or unstable doors"); return walk; }
        const bool offered = hidden != doors.size();
        walk.hiddenSeen |= offered;

        std::size_t pick = choice.Below(static_cast<std::uint32_t>(doors.size()));
        if (style == Style::SeekHidden) {
            for (std::size_t i = 0; i < doors.size(); ++i) if (doors[i].kind != RoomKind::Hidden && !Room(content, doors[i].roomId).clueFlags.empty()) pick = i;
            if (offered) pick = hidden;
        } else if (offered) { pick = (hidden + 1) % doors.size(); }
        const RoomChoice door = doors[pick];

        const int depth = profile.run.depth;
        if (!director.Enter(door.roomId).ok || profile.run.depth != depth + (door.kind == RoomKind::Hidden ? 0 : 1)) { Problem("entering an offered door failed"); return walk; }
        walk.repeated |= !walk.visited.insert(door.roomId).second;
        const auto spawns = director.Spawns();
        if (door.kind == RoomKind::Boss) {
            CHECK(spawns == std::vector<std::string>{"boss_gonzo"} && depth == 8 && director.Doors().empty() && director.Offers().empty());
            walk.boss = true;
            return walk;
        }
        const RoomDef& room = Room(content, door.roomId);
        int spent = 0;
        bool allowed = true;
        for (const auto& id : spawns) { spent += Cost(id); allowed &= std::find(room.enemies.begin(), room.enemies.end(), id) != room.enemies.end(); }
        const bool everyKind = std::all_of(room.enemies.begin(), room.enemies.end(), [&](const std::string& id) { return std::find(spawns.begin(), spawns.end(), id) != spawns.end(); });
        if (spent > room.threatBudget || !allowed || !everyKind || spawns != director.Spawns() || (spawns.empty() != room.enemies.empty())) Problem("bad spawns");
        walk.fights += !spawns.empty();
        walk.rests += door.kind == RoomKind::Rest;
        if (door.kind == RoomKind::Hidden) {
            walk.hidden = true;
            std::vector<RoomChoice> before = doors;
            before.erase(before.begin() + static_cast<std::ptrdiff_t>(hidden));
            if (!Same(before, director.Doors())) Problem("the detour changed the doors forward");
        } else if (style != Style::IgnoreClues) {
            for (const auto& clue : room.clueFlags) if (style != Style::OneClue || profile.run.foundClues.empty()) CHECK(director.FindClue(clue).ok);
        }
        const auto offers = director.Offers();
        if (!offers.empty()) CHECK(director.Take(offers[choice.Below(static_cast<std::uint32_t>(offers.size()))].id).ok || door.kind == RoomKind::Shop);
    }
    Problem("the run never ended");
    return walk;
}

void TestSeeds(const RunContent& content, const Shard& shard) {
    const std::uint64_t count = kSeeds / static_cast<std::uint64_t>(shard.count), first = static_cast<std::uint64_t>(shard.index) * count;
    CHECK(kSeeds % static_cast<std::uint64_t>(shard.count) == 0);
    const auto began = g_failures;
    std::uint64_t boss = 0, repeats = 0, wanderHidden = 0, sought = 0, leaked = 0, oneClueLeaked = 0;
    int fewestFights = 99;
    std::set<std::string> seen;
    for (std::uint64_t seed = first; seed < first + count && g_failures < began + 10; ++seed) {
        const Walk a = Play(content, seed, Style::Wander), b = Play(content, seed, Style::SeekHidden), c = Play(content, seed, Style::IgnoreClues), d = Play(content, seed, Style::OneClue);
        boss += a.boss && b.boss && c.boss && d.boss;
        repeats += a.repeated || b.repeated || c.repeated || d.repeated;
        wanderHidden += a.hiddenSeen;
        sought += b.hidden;
        leaked += c.hiddenSeen;
        oneClueLeaked += d.hiddenSeen;
        fewestFights = std::min({fewestFights, a.fights, b.fights, c.fights, d.fights});
        seen.insert(a.visited.begin(), a.visited.end());
        seen.insert(b.visited.begin(), b.visited.end());
    }
    const auto show = [](std::uint64_t n) { return static_cast<unsigned long long>(n); };
    std::printf("seeds %llu to %llu x 4 play styles: boss reached %llu, hidden reached when sought %llu, hidden door seen by chance %llu, rooms repeated %llu, fewest fights %d\n",
        show(first), show(first + count - 1), show(boss), show(sought), show(wanderHidden), show(repeats), fewestFights);
    CHECK(boss == count);
    CHECK(sought == count);
    CHECK(leaked == 0 && oneClueLeaked == 0);
    CHECK(repeats * 1000 < count);
    CHECK(fewestFights >= 5);
    CHECK(seen.size() == content.chapters[0].rooms.size());   // no room is impossible to find
}
}  // namespace

int main(int argc, char** argv) { TestSeeds(Content(), Shard(argc, argv)); return Report("run_graph_seeds"); }
