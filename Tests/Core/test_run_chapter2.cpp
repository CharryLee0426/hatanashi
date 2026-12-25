// A thousand players go through chapter 2 again and again until they clear it, and once more after that. DESIGN.md 1.4, 5 and 8.4, row W2.
// Shards: 4
#include "Shipped2.h"
#include <map>
#include <set>
using namespace shipped;

namespace {

constexpr int kSeeds = 1000, kDepths = 9;
const std::vector<std::string> kBeats{"room_ch2_march_road", "room_ch2_copy_house", "room_ch2_range", "room_ch2_sugino"};
const std::vector<int> kBudgets{5, 6, 7, 7, 8, 7, 8, 8, 8};
bool In(const std::vector<std::string>& list, const std::string& id) { return std::find(list.begin(), list.end(), id) != list.end(); }
bool Expect(bool good, std::uint64_t seed, int run, const std::string& what) {
    ++g_checks;
    if (!good && ++g_failures <= 40) std::printf("FAIL seed %llu, run %d: %s\n", static_cast<unsigned long long>(seed), run, what.c_str());
    return good;
}
bool Same(const std::vector<RoomChoice>& a, const std::vector<RoomChoice>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const RoomChoice& x, const RoomChoice& y) { return x.roomId == y.roomId && x.kind == y.kind && x.rewardPreview == y.rewardPreview && x.risk == y.risk && x.group == y.group; });
}
int CostIn(const RunContent& content, const std::string& id) { for (const auto& [name, cost] : content.threatCosts) if (name == id) return cost; return 0; }
int Total(const RunContent& content, const std::vector<std::string>& group) { int sum = 0; for (const auto& id : group) sum += CostIn(content, id); return sum; }

struct Tally {
    int runs = 0, layers = 0, single = 0, plainLayers = 0, risky = 0, deck = 0, own = 0, fresh = 0, fourth = 0, fourthSame = 0, widened = 0, killersMet = 0, veterans = 0, waves = 0, starts = 0;
    std::map<std::string, int> risks, rooms;
    std::map<int, int> fires;                                     // at which depth the way goes past the fire
    std::set<std::string> startBoons;
} tally;

// What a player keeps in his head. It is written down here a second time and not read from the profile.
struct Memory { std::set<std::string> met{"enemy_ashigaru_swarmer", "enemy_spear_wall", "enemy_charger", "enemy_archer"}, beaten, left, pairs; std::size_t beats = 0; };

void Career(std::uint64_t seed) {
    const RunContent& content = Both();
    const ChapterDef& chapter = content.chapters.at(1);
    Profile profile = Ashigaru();
    Rng dice(seed * 977 + 5);
    Memory mind;
    bool cleared = false;
    for (int run = 1; run <= 9; ++run) {
        const auto expect = [&](bool good, const std::string& what) { return Expect(good, seed, run, what); };
        const std::string killer = profile.lastRun.killedBy;
        RunDirector director(content, profile);
        const int fails = run - 1;
        const float help = cleared ? 0.0f : 4.0f * static_cast<float>(std::clamp(fails - 3, 0, 6));
        expect(ChapterFails(profile, "ch2") == (cleared ? fails - 1 : fails) && HelpingHand(content, profile, "ch2") == help, "helping hand");
        director.SetBaseHealth(110.0f, HelpingHand(content, profile, "ch2"));
        if (!expect(director.Begin("ch2", dice.Next()).ok && profile.run.health == 110.0f + help && profile.run.help == help, "begin")) return;
        director.SetBaseHealth(110.0f, HelpingHand(content, profile, "ch2"));
        expect(director.BaseHealth() == 110.0f + help, "the help is the same while the run lasts");
        const bool whole = cleared || dice.Below(5) == 0;         // this time he gets through
        const int last = whole ? kDepths : 1 + static_cast<int>(dice.Below(kDepths));
        ++tally.runs;

        const std::vector<BoonDef> start = director.StartOffers();
        bool shownRank = false;
        std::set<std::string> three;
        for (const BoonDef& b : start) { three.insert(b.id); tally.startBoons.insert(b.id); shownRank |= b.behaviour.rfind("brace_", 0) == 0; expect(b.rarity == 0 && b.minRank <= profile.rank, "a start boon that is not plain"); }
        expect(three.size() == 3 && !director.TakeStart("boon_brace_shock").ok, "three different start boons");
        if (dice.Below(4)) { expect(director.TakeStart(start[dice.Below(3)].id).ok && profile.run.boons.size() == 1 && director.StartOffers().empty() && !director.TakeStart(start[0].id).ok, "start boon"); ++tally.starts; }

        std::map<std::string, std::vector<int>> seenAt;          // every door by depth
        bool killerMet = false;
        for (int depth = 1; depth <= last; ++depth) {
            const std::vector<RoomChoice> doors = director.Doors();
            expect(Same(doors, director.Doors()), "doors change while he looks at them");
            if (!expect(!doors.empty(), "a dead end")) return;
            const bool beatHere = mind.beats < kBeats.size() && RoomIn(content, 1, kBeats[mind.beats]).depthMin == depth;
            if (beatHere) expect(doors.size() == 1 && doors[0].roomId == kBeats[mind.beats], "an unseen beat must be the only door of its depth");
            for (std::size_t i = mind.beats; i < kBeats.size(); ++i) for (const RoomChoice& d : doors) expect((beatHere && i == mind.beats) || d.roomId != kBeats[i], "a beat out of turn: " + d.roomId);
            int risky = 0, plain = 0;
            for (const RoomChoice& d : doors) {
                const RoomDef& room = RoomIn(content, 1, d.roomId);
                seenAt[d.roomId].push_back(depth);
                const bool reaches = room.depthMin <= depth && depth <= room.depthMax;
                const bool half = room.kind == RoomKind::Combat && mind.left.count(room.id) && (depth <= 6) == (room.depthMin <= 6);
                tally.widened += !reaches;
                expect(reaches || half, room.id + " at depth " + std::to_string(depth));
                plain += room.kind == RoomKind::Combat;
                risky += !d.risk.empty();
                expect(d.risk.empty() || (room.kind == RoomKind::Combat && depth >= 3), "a risk where there should be none");
                expect((d.group >= 0) == !room.groups.empty(), "group on the door of " + room.id);
                if (d.group < 0) continue;
                const std::size_t own = room.groups.size(), index = static_cast<std::size_t>(d.group);
                std::set<std::string> strange;
                for (const auto& id : index < own ? room.groups[index] : chapter.deck[index - own]) if (!mind.met.count(id)) strange.insert(id);
                expect(strange.size() <= 1, "a door with two kinds that he has never beaten: " + room.id);
            }
            expect(risky <= 1, "two risks on one depth");
            if (!beatHere) {
                ++tally.layers;
                tally.single += doors.size() == 1;
                expect(plain > 0, "no plain fight at depth " + std::to_string(depth));
                if (depth >= 3 && killer.empty()) { ++tally.plainLayers; tally.risky += risky; }
            }

            const RoomChoice door = doors[dice.Below(static_cast<std::uint32_t>(doors.size()))];
            const float before = profile.run.health;
            if (!expect(director.Enter(door.roomId).ok && profile.run.group == door.group && profile.run.risk == door.risk && profile.run.depth == depth, "enter " + door.roomId)) return;
            const RoomDef& room = RoomIn(content, 1, door.roomId);
            ++tally.rooms[room.id];
            if (room.kind == RoomKind::Rest) expect(profile.run.health == std::max(before, std::min(before + 30.0f, director.ApplyBoons([&] { FighterDef hero; hero.maxHealth = director.BaseHealth(); return hero; }()).maxHealth)), "rest");

            const FightPlan plan = director.Plan();
            const std::vector<std::string> foes = director.Spawns();
            if (!room.groups.empty()) {
                const int own = static_cast<int>(room.groups.size());
                const std::vector<std::string>& group = door.group < own ? room.groups[static_cast<std::size_t>(door.group)] : chapter.deck[static_cast<std::size_t>(door.group - own)];
                expect(foes == group && plan.enemies == group, "the group on the door is the one behind it");
                std::set<std::string> kinds(group.begin(), group.end()), strange;
                for (const auto& id : kinds) if (!mind.met.count(id)) strange.insert(id);
                expect(strange.size() <= 1, "two kinds at once that he has never beaten, in " + room.id);
                const std::string key = room.id + "/" + std::to_string(door.group);
                int left = 0;
                for (int g = 0; g < own; ++g) left += !mind.beaten.count(room.id + "/" + std::to_string(g));
                if (door.group < own) { ++tally.own; expect(!mind.beaten.count(key) || !left, "a group for the second time before the others: " + key); }
                else {
                    ++tally.deck;
                    const int cost = Total(content, group), budget = kBudgets[static_cast<std::size_t>(depth - 1)];
                    expect((room.kind == RoomKind::Combat || room.kind == RoomKind::Story) && !left && cost <= budget && cost >= budget - 3, "a group of the deck where it does not belong");
                    for (const auto& [id, ground] : content.needsGround) expect(!kinds.count(id) || In(room.ground, ground), id + " without his ground in " + room.id);
                }
                if (!left && room.kind != RoomKind::Elite) {      // what he has never beaten comes first, as long as there are two of it
                    std::set<int> fresh;
                    for (std::size_t g = 0; g < chapter.deck.size(); ++g) {
                        const std::vector<std::string>& other = chapter.deck[g];
                        const int cost = Total(content, other), budget = kBudgets[static_cast<std::size_t>(depth - 1)];
                        std::set<std::string> unmet;
                        bool fits = cost <= budget && cost >= budget - 3 && !mind.beaten.count("ch2/" + std::to_string(g));
                        for (const auto& id : other) { if (!mind.met.count(id)) unmet.insert(id); for (const auto& [who, ground] : content.needsGround) fits = fits && (id != who || In(room.ground, ground)); }
                        if (fits && unmet.size() <= 1) fresh.insert(own + static_cast<int>(g));
                    }
                    if (fresh.size() >= 2) { ++tally.fresh; expect(fresh.count(door.group) > 0, "a group he has beaten, before the deck has shown the others: " + key); }
                }
                const bool stood = room.encounter.kind == EncounterKind::StandGuard && dice.Below(2);
                if (run == 4 && !stood) { ++tally.fourth; tally.fourthSame += mind.pairs.count(key) > 0; }
                if (!stood) mind.pairs.insert(key);              // who stands guard to the end never sees them

                // Risks and the one who knows him.
                const bool waits = !killerMet && depth >= 3 && room.kind == RoomKind::Combat && killer.rfind("enemy_", 0) == 0 && kinds.count(killer);
                if (waits) { killerMet = true; ++tally.killersMet; expect(door.risk.empty() && plan.veteran >= 0 && group[static_cast<std::size_t>(plan.veteran)] == killer, "his killer has to wait for him"); }
                else expect((plan.veteran >= 0) == (door.risk == "risk_veteran") && plan.veteran < static_cast<int>(group.size()), "a veteran without a reason");
                expect(plan.extraAttackers == static_cast<int>(door.risk == "risk_three") && (door.risk != "risk_three" || group.size() >= 3), "one more attacker");
                expect(plan.waves.size() == static_cast<std::size_t>(door.risk == "risk_second_wave"), "waves");
                for (const WaveDef& wave : plan.waves) {
                    ++tally.waves;
                    expect(wave.after == 90 && wave.whenLeft == static_cast<int>(group.size()) / 2 && !wave.enemies.empty() && Total(content, wave.enemies) <= 4 && wave.whenLeft + wave.enemies.size() <= 6, "second wave");
                    for (const auto& id : wave.enemies) expect(kinds.count(id) > 0, "the second wave brings somebody new");
                }
                if (!door.risk.empty()) ++tally.risks[door.risk];
                tally.veterans += plan.veteran >= 0;
                if (depth == last && !whole) break;               // he falls here

                const bool rewarded = !door.risk.empty() || plan.veteran >= 0 || room.kind == RoomKind::Elite;
                profile.run.health -= std::min(profile.run.health - 1.0f, static_cast<float>(dice.Below(12)));
                const float max = director.ApplyBoons([&] { FighterDef hero; hero.maxHealth = director.BaseHealth(); return hero; }()).maxHealth, now = profile.run.health;
                const float healed = director.FightWon(!stood);
                expect(healed == (rewarded ? std::min(25.0f, max - now) : 0.0f) && profile.run.health == now && director.FightWon(!stood) == 0.0f, "health for a won risk or elite room");
                const std::string name = door.group < own ? key : "ch2/" + std::to_string(door.group - own);      // a group of the deck is the same one in every room
                if (!stood) { mind.beaten.insert(name); mind.met.insert(kinds.begin(), kinds.end()); }
                expect(director.Group() == door.group && director.Spawns() == group, "the fight is another one after it has been won");
                expect(In(profile.seenGroups, name) == (mind.beaten.count(name) > 0), "which groups are remembered");
                if (room.encounter.kind != EncounterKind::None) {
                    const bool well = room.encounter.kind == EncounterKind::StandGuard ? stood : dice.Below(2) == 0;
                    director.EncounterDone(well);
                    expect(!well || profile.HasFlag(room.encounter.wellFlag), "the flag for doing it well");
                    const bool twice = room.encounter.kind == EncounterKind::Warn && well;
                    expect(director.Offers().size() == 3 && director.Take(director.Offers()[0].id).ok && director.Offers().size() == (twice ? 3u : 0u), "one more choice for the whole village");
                    if (twice) expect(director.Take(director.Offers()[1].id).ok && director.Offers().empty(), "but only one more");
                }
            } else {
                expect(foes.empty() && plan.veteran == -1 && plan.waves.empty() && director.FightWon() == 0.0f, "nobody in " + room.id);
                if (depth == last && !whole) break;
            }

            const std::vector<BoonDef> offers = director.Offers();
            if (depth == 1) {
                bool brace = shownRank;
                for (const BoonDef& b : offers) brace |= b.behaviour.rfind("brace_", 0) == 0;
                expect(brace && offers.size() == 3, "the first two choices show nothing of what an ashigaru can do");
            }
            if (!offers.empty() && room.kind != RoomKind::Shop) expect(director.Take(offers[dice.Below(static_cast<std::uint32_t>(offers.size()))].id).ok, "take");
            // The room is over. Whatever he does next, he has seen it when he goes on.
            if (seed % 8 == 0) { Profile again; expect(LoadProfile(SaveProfile(profile), again).ok && Same(director.Doors(), RunDirector(content, again).Doors()), "a save and a restart change the doors"); }
            mind.left.insert(room.id);
            if (beatHere) ++mind.beats;
        }
        // Nothing that comes once in a run may be pushed out by the beats: he has been offered each of them exactly once.
        for (const RoomDef& room : chapter.rooms) if (whole && (room.kind == RoomKind::Rest || room.kind == RoomKind::Shop || room.kind == RoomKind::Elite || room.beat)) expect(seenAt[room.id].size() == 1, room.id + " was offered " + std::to_string(seenAt[room.id].size()) + " times");
        // The fire comes after four or five fights and before the night road, also on his first run: later he would have crossed six rooms without a rest.
        for (const int depth : seenAt["room_ch2_stove_rest"]) { ++tally.fires[depth]; expect(depth == 5 || depth == 6, "the fire is at depth " + std::to_string(depth)); }
        if (whole) {
            const auto doors = director.Doors();
            if (!expect(doors.size() == 1 && doors[0].kind == RoomKind::Boss && doors[0].risk.empty() && director.Enter(doors[0].roomId).ok, "the way to the boss")) return;
            director.PassBossPhase(static_cast<int>(dice.Below(2)));
            if (cleared || dice.Below(2)) {
                const RunSummary won = director.DefeatBoss();
                expect(won.victory && won.killerBeaten == killerMet && won.help == help && profile.rank == Rank::Samurai, "victory");
                if (cleared) return;
                cleared = true;
                continue;
            }
        }
        // He falls, and whoever stood there is to blame.
        const std::vector<std::string> there = director.Spawns();
        const RunSummary dead = director.Die(there.empty() ? "" : there[dice.Below(static_cast<std::uint32_t>(there.size()))]);
        expect(dead.help == help && !dead.victory, "summary");
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const RunContent& content = Both();
    if (shard.Owns(0)) {
        const ChapterDef& chapter = content.chapters.at(1);
        CHECK(content.chapters.size() == 2 && chapter.rooms.size() == 17 && chapter.roomsBeforeBoss == kDepths && chapter.halfDepth == 6 && chapter.budgets == kBudgets && chapter.deck.size() == 20 && content.risks.size() == 3);
        for (const RoomDef& room : chapter.rooms) CHECK(room.beat == In(kBeats, room.id));
        CHECK(RoomIn(content, 1, "room_ch2_range").encounter.kind == EncounterKind::StandGuard && RoomIn(content, 1, "room_ch2_sugino").encounter.kind == EncounterKind::Warn);
    }
    for (int seed = 1; seed <= kSeeds; ++seed) if (shard.Owns(seed)) Career(static_cast<std::uint64_t>(seed));
    const auto share = [](int part, int all) { return all ? 100.0 * part / all : 0.0; };
    std::printf("  %d runs. One door on %.2f%% of the depths without a new beat. A risk on %.1f%% of the depths from 3 on\n", tally.runs, share(tally.single, tally.layers), share(tally.risky, tally.plainLayers));
    std::printf("  %d fights with the room's own groups, %d from the deck. In the fourth run %.1f%% are a room and a group he knows\n", tally.own, tally.deck, share(tally.fourthSame, tally.fourth));
    for (const auto& [risk, count] : tally.risks) std::printf("  %s %d\n", risk.c_str(), count);
    std::printf("  his killer waited %d times, %d veterans, %d second waves, %zu different start boons\n", tally.killersMet, tally.veterans, tally.waves, tally.startBoons.size());
    CHECK(share(tally.single, tally.layers) <= 3.0);
    CHECK(share(tally.risky, tally.plainLayers) > 30.0 && share(tally.risky, tally.plainLayers) < 40.0);
    CHECK(share(tally.fourthSame, tally.fourth) <= 12.0);         // DESIGN.md 1.5 allows 15; whoever does not take any door at random needs the rest
    CHECK(tally.risks.size() == 3 && tally.killersMet > 0 && tally.deck > 0 && tally.fresh > 0 && tally.fires.size() == 2 && tally.widened > 0 && tally.startBoons.size() >= 8);
    CHECK(tally.rooms.size() == 16);                              // every room but the last has been entered
    return Report("run_chapter2");
}
