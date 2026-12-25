// The run through chapter 5 as it stands in Content/Data/run/chapter5.json: that the rooms come in the order in which the castle is taken, whatever a save has seen; what the store, the
// armoury and the last door do for him; and that nobody comes to a dead end. DESIGN.md 5.4 and 5.6, STORY.md chapter 5. test_ch5_walk.cpp plays whole careers; this looks at one rule after
// the other.
// Shards: 4
#include "BotsOrders.h"
#include "Chapter5.h"
#include <map>
#include <set>
using namespace shipped;
using career::Has;

namespace {

const ChapterDef& Chapter() { return Five().content.chapters.at(4); }
const std::string kArmies = "room_ch5_two_armies", kRuin = "room_ch5_ledger_ruin", kPages = "room_ch5_torn_pages", kStore = "room_ch5_wounded_store", kArmoury = "room_ch5_armoury", kLast = "room_ch5_tenshu";
const std::vector<std::string>& Beats() { static const std::vector<std::string> all{kArmies, kRuin, kPages}; return all; }
double Share(int part, int all) { return all ? 100.0 * part / all : 0.0; }

// The way as the story tells it: before the town, the town and its bridge, the gate, the slope behind it with the store and what is left of the ledger house, the bailey, and what lies behind
// the door of the keep. Whoever has come to a place never stands at an earlier one again in the same run.
const std::vector<std::vector<std::string>>& Places() {
    static const std::vector<std::vector<std::string>> all{{"two_armies"}, {"shut_town", "bridge_assault"}, {"castle_gate"}, {"ledger_ruin", "stone_steps", "wounded_store"}, {"inner_bailey"}, {"stair_hall", "guard_floor", "drum_tower", "armoury", "torn_pages"}, {"tenshu"}};
    return all;
}
int PlaceIndex(const std::string& id) {
    for (std::size_t i = 0; i < Places().size(); ++i) if (Has(Places()[i], id.substr(9))) return static_cast<int>(i);
    CHECK(false);
    return -1;
}

// Everything that stands in the table of 5.4 and that no other test names.
void WhatStandsThere() {
    const ChapterDef& chapter = Chapter();
    std::map<RoomKind, int> kinds;
    for (const RoomDef& room : chapter.rooms) ++kinds[room.kind];
    CHECK(chapter.rooms.size() == 14 && kinds[RoomKind::Story] == 3 && kinds[RoomKind::Combat] == 7 && kinds[RoomKind::Elite] == 1 && kinds[RoomKind::Rest] == 1 && kinds[RoomKind::Shop] == 1 && kinds[RoomKind::Boss] == 1);
    std::vector<std::string> beats;
    std::vector<int> first;
    for (int depth = 1; depth <= chapter.roomsBeforeBoss; ++depth) for (const RoomDef& room : chapter.rooms) if (room.beat && room.depthMin == depth) { beats.push_back(room.id); first.push_back(depth); }
    CHECK(beats == Beats() && first == (std::vector<int>{1, 4, 9}));
    for (const RoomDef& room : chapter.rooms) CHECK(!room.beat || (room.threatBudget > 0 && room.depthMin == room.depthMax));                    // a fight, so it comes again, and always at its own place
    CHECK(chapter.roomsBeforeBoss == 9 && chapter.startRank == Rank::Taisho && chapter.promotesTo == Rank::Taisho && chapter.hardHeal == 35 && chapter.atOnce == 4 && chapter.lastDoor == "最后一道门");
    CHECK(chapter.halfDepth == 0);                                            // with halves whoever knows the bridge would meet it behind the gate
    // The places stand in the file and in the depths in the order of the way, and nobody can skip back: a place ends no later than the next one begins, so that both share a depth at most.
    int before = 0, ends = 0;
    std::map<int, std::pair<int, int>> spans;
    for (const RoomDef& room : chapter.rooms) {
        const int at = PlaceIndex(room.id);
        CHECK(at >= before);
        before = std::max(before, at);
        auto [span, fresh] = spans.try_emplace(at, room.depthMin, room.depthMax);
        if (!fresh) span->second = {std::min(span->second.first, room.depthMin), std::max(span->second.second, room.depthMax)};
    }
    for (const auto& [at, span] : spans) { CHECK(span.first >= ends); ends = span.second; }
    CHECK(spans.size() == Places().size() && ends == 10);
    // Who is spoken of when he comes in or when it is over (narrative/chapter5.json) stands there the first times, that is in every group of the room itself.
    const auto always = [](const char* room, const char* who) { for (const auto& group : RoomOf5(std::string("room_ch5_") + room).groups) CHECK(Has(group, who)); };
    always("inner_bailey", "enemy_musketeer"); always("stair_hall", "enemy_bomber"); always("guard_floor", "enemy_duelist"); always("guard_floor", "enemy_grappler"); always("torn_pages", "enemy_ambusher"); always("stone_steps", "enemy_monk");
    // Nobody uses fire among the paper, whatever the deck brings.
    for (const char* id : {"enemy_bomber", "enemy_musketeer"}) { bool needs = false; for (const auto& [who, ground] : Five().content.needsGround) needs = needs || (who == id && !Has(RoomOf5(kPages).ground, ground)); CHECK(needs); }
}

// ---- Where they stand --------------------------------------------------------------------------------------------------------------------------------

struct Way { std::map<std::string, std::vector<int>> at; std::vector<std::vector<std::string>> doors; std::vector<std::string> taken; bool last = false; };
// From the first door to the last, always through a random one.
Way Walk(const Profile& before, std::uint64_t seed) {
    Way way;
    Profile profile = before;
    RunDirector director(Five().content, profile);
    director.SetBaseHealth(140.0f);
    Rng dice(seed ^ 0x5bd1e995u);
    if (!director.Begin("ch5", seed).ok) return way;
    for (int depth = 1; depth <= Chapter().roomsBeforeBoss; ++depth) {
        const std::vector<RoomChoice> doors = director.Doors();
        way.doors.emplace_back();
        if (doors.empty()) return way;
        for (const RoomChoice& door : doors) { way.at[door.roomId].push_back(depth); way.doors.back().push_back(door.roomId); }
        way.taken.push_back(doors[dice.Below(static_cast<std::uint32_t>(doors.size()))].roomId);
        if (!director.Enter(way.taken.back()).ok) return way;
        director.FightWon();
    }
    const std::vector<RoomChoice> last = director.Doors();
    way.last = last.size() == 1 && last[0].roomId == kLast;
    return way;
}
Profile WhoHasSeen(unsigned beats, bool everything = false) {
    Profile profile = Taisho();
    for (std::size_t i = 0; i < Beats().size(); ++i) if (beats & (1u << i)) profile.seenRooms.push_back(Beats()[i]);
    if (everything) for (const RoomDef& room : Chapter().rooms) if (!room.beat) profile.seenRooms.push_back(room.id);
    return profile;
}

// The bridge before the gate, the ruin before the bailey, the stairs and the guard floor behind it: in every run, whatever he has seen, and whichever door he takes.
void TheCastleIsTakenInOrder(const Shard& shard) {
    constexpr int kSeeds = 600;
    for (unsigned beats = 0; beats < 8; ++beats) {
        if (!shard.Owns(static_cast<int>(beats))) continue;
        std::map<int, int> store, armoury;
        int single = 0, layers = 0, back = 0, second = 0;
        for (int seed = 1; seed <= kSeeds; ++seed) {
            const Way way = Walk(WhoHasSeen(beats, seed % 2 == 0), static_cast<std::uint64_t>(seed) * 7919 + beats);
            CHECK(way.last && static_cast<int>(way.doors.size()) == Chapter().roomsBeforeBoss);
            if (!way.last) continue;
            int stands = 0;
            for (std::size_t depth = 1; depth <= way.doors.size(); ++depth) {
                // Not only the door he takes: every door that he sees leads on, or stays where he is.
                for (const std::string& id : way.doors[depth - 1]) { const RoomDef& room = RoomOf5(id); CHECK(PlaceIndex(id) >= stands && room.depthMin <= static_cast<int>(depth) && static_cast<int>(depth) <= room.depthMax); }
                stands = PlaceIndex(way.taken[depth - 1]);
                if (depth > 1 && way.taken[depth - 1] == way.taken[depth - 2]) { ++back; second += depth == 2; CHECK(way.taken[depth - 1] == "room_ch5_shut_town"); }
            }
            const auto once = [&](const std::string& id) { const auto found = way.at.find(id); return found != way.at.end() && found->second.size() == 1 ? found->second[0] : 0; };
            std::vector<bool> alone(static_cast<std::size_t>(Chapter().roomsBeforeBoss) + 1, false);
            for (std::size_t i = 0; i < Beats().size(); ++i) if (!(beats & (1u << i))) { const int depth = once(Beats()[i]); CHECK(depth == RoomOf5(Beats()[i]).depthMin && way.doors[static_cast<std::size_t>(depth - 1)].size() == 1); alone[static_cast<std::size_t>(depth)] = true; }
            for (const RoomDef& room : Chapter().rooms) if (room.kind != RoomKind::Combat && room.kind != RoomKind::Boss) { const int depth = once(room.id); CHECK(depth >= room.depthMin && depth <= room.depthMax); if (depth && !room.beat) CHECK(way.doors[static_cast<std::size_t>(depth - 1)].size() >= 2); }
            for (int depth = 1; depth <= Chapter().roomsBeforeBoss; ++depth) if (!alone[static_cast<std::size_t>(depth)]) { ++layers; single += way.doors[static_cast<std::size_t>(depth - 1)].size() == 1; }
            ++store[once(kStore)]; ++armoury[once(kArmoury)];
        }
        std::printf("  beats seen %u%u%u: the store always at 5, the armoury at 7 %.0f%%, 8 %.0f%%; one door on %.2f%% of the depths; back into the same room %d times, %d of them at depth 2\n", beats & 1u, beats >> 1 & 1u, beats >> 2 & 1u, Share(armoury[7], kSeeds), Share(armoury[8], kSeeds), Share(single, layers), back, second);
        // DESIGN.md 5.4: a rest in the middle, a shop before the last floors, and no depth with one door only. What comes once stands where there would be nothing else beside the room he
        // has just left: the ruin at 4, the store at 5, the armoury and the drum at 7 and 8. Only the town has nothing beside it but the bridge.
        CHECK(single == 0 && store[5] == kSeeds && armoury[7] > 0 && armoury[8] > 0 && armoury[7] + armoury[8] == kSeeds);
        CHECK(back == second && ((beats & 1u) ? back > 0 : back == 0));
    }
}

// How often somebody comes into a room for the second time in the same run, other people in it: DESIGN.md 1.4 and 5.4. Six runs one after another through random doors, every one of them to the
// last door. Before the gate there are only the town and its bridge, so a room behind another one of the same name is always the town. Chapters 3 and 4 beside it, by the same count.
struct Twice { int runs = 0, again = 0, row = 0; std::set<std::string> inARow; };
Twice CountTwice(std::size_t chapter, int careers) {
    Twice out;
    const ChapterDef& ch = Five().content.chapters.at(chapter);
    for (int career = 1; career <= careers; ++career) {
        Profile profile = Taisho();
        for (int run = 1; run <= 6; ++run) {
            RunDirector director(Five().content, profile);
            director.SetBaseHealth(140.0f);
            CHECK(director.Begin(ch.id, static_cast<std::uint64_t>(career) * 7919 + static_cast<std::uint64_t>(run) * 104729).ok);
            Rng dice(static_cast<std::uint64_t>(career * 31 + run));
            std::vector<std::string> way;
            for (std::vector<RoomChoice> doors = director.Doors(); !doors.empty() && doors[0].kind != RoomKind::Boss; doors = director.Doors()) {
                const RoomChoice door = doors[dice.Below(static_cast<std::uint32_t>(doors.size()))];
                if (!director.Enter(door.roomId).ok) break;
                director.FightWon();
                way.push_back(door.roomId);
            }
            ++out.runs;
            out.again += std::set<std::string>(way.begin(), way.end()).size() < way.size();
            const auto row = std::adjacent_find(way.begin(), way.end());
            if (row != way.end()) { ++out.row; out.inARow.insert(*row); }
            director.Die("");
        }
    }
    return out;
}
void TheSameStreetTwice() {
    constexpr int kCareers = 1000;
    for (const std::size_t chapter : {2u, 3u, 4u}) {
        const Twice t = CountTwice(chapter, kCareers);
        std::printf("  %s: %d whole runs through random doors, into the same room twice in %.1f%% of them, one time right after the other in %.1f%%\n", Five().content.chapters[chapter].id.c_str(), t.runs, Share(t.again, t.runs), Share(t.row, t.runs));
        if (chapter != 4) continue;
        // One run in five has the empty town at 1 and at 2. No order of the depths gets rid of it, a third plain room before the gate would (DESIGN.md 5.4). More than one in four is too much.
        CHECK(t.inARow == std::set<std::string>{"room_ch5_shut_town"} && Share(t.row, t.runs) <= 25 && Share(t.again, t.runs) <= 50);
    }
}

// ---- What the rooms without a fight do ------------------------------------------------------------------------------------------------------------------

// A run that stands before the door to `room`. The seed is looked for: which door is there is up to the dice.
struct Before {
    Profile profile;
    RunDirector director{Five().content, profile};
    bool found = false;
    Before(const std::string& room, const Profile& from, float health, float help = 0.0f, const std::vector<std::string>& boons = {}) {
        const RoomDef& there = RoomOf5(room);
        for (std::uint64_t seed = 1; seed <= 200 && !found; ++seed) {
            profile = from;
            director.SetBaseHealth(HeroIn(Five().content, "ch5", profile.rank).maxHealth, help);
            CHECK(director.Begin("ch5", seed).ok);
            profile.run.beats.clear();
            profile.run.boons = boons;
            for (int depth = there.depthMin; depth <= there.depthMax && !found; ++depth) {
                profile.run.depth = depth - 1;
                profile.run.roomId = "room_ch5_stone_steps";                  // he comes from somewhere
                for (const RoomChoice& door : director.Doors()) if (door.roomId == room) { door_ = door; found = true; }
            }
            if (!found) director.Die("");
        }
        CHECK(found);
        profile.run.health = health;
    }
    const RoomChoice& Door() const { return door_; }
    bool Enter() { return director.Enter(door_.roomId).ok; }
    float Most() { FighterDef hero; hero.maxHealth = director.BaseHealth(); return director.ApplyBoons(hero).maxHealth; }
private:
    RoomChoice door_;
};
Profile BeatsBehindHim() { Profile profile = Taisho(); for (const std::string& id : Beats()) profile.seenRooms.push_back(id); return profile; }

// Thirty points of health, an order, and two of those who have fallen are on the list again.
void TheWounded() {
    Before store(kStore, BeatsBehindHim(), 20);
    CHECK(store.Door().kind == RoomKind::Rest && store.Door().rewardPreview.find("30") != std::string::npos && store.Door().risk.empty() && store.Door().group == -1);
    RunState& run = store.profile.run;
    for (int i = 0; i < 3; ++i) { run.fallen.push_back(store.profile.roster.front()); store.profile.roster.erase(store.profile.roster.begin()); }
    run.orders = 2;
    const std::vector<std::string> fell = run.fallen;
    CHECK(store.Enter() && run.health == 50 && run.orders == 3 && run.fallen == std::vector<std::string>{fell[2]} && store.profile.roster.size() == 8 && Has(store.profile.roster, fell[0]) && Has(store.profile.roster, fell[1]));
    CHECK(store.director.Spawns().empty() && store.director.Offers().empty() && store.director.FightWon() == 0 && run.orders == 3);
    Before full(kStore, BeatsBehindHim(), 139); full.profile.run.orders = 6; CHECK(full.Enter() && full.profile.run.health == 140 && full.profile.run.orders == 6);      // never above what he has
    Before helped(kStore, BeatsBehindHim(), 150, 24); CHECK(helped.Enter() && helped.profile.run.health == 164);                                                          // what he is helped with counts as his own
    Before shop(kArmoury, BeatsBehindHim(), 77);
    shop.profile.run.orders = 2;
    CHECK(shop.Door().kind == RoomKind::Shop && shop.Enter() && shop.profile.run.health == 77 && shop.profile.run.orders == 2 && shop.director.Spawns().empty() && shop.director.Offers().size() == 3);
}

// Whoever comes with one point of health left stands before 严景 whole, whatever he has gathered and however much he is helped, and with three orders at least.
void HisWoundsAreBound() {
    std::vector<std::string> strong;
    for (const BoonDef& boon : Five().content.boons) for (const auto& mod : boon.mods) if (mod.stat == ModStat::MaxHealth && !Has(strong, boon.id)) strong.push_back(boon.id);
    CHECK(!strong.empty());
    Profile nine = BeatsBehindHim();
    nine.times.push_back({"ch5", 0, 0, 0, 40, false, 0, 0});
    const float help = HelpingHand(Five().content, nine, "ch5");
    CHECK(help == 24);
    for (const bool much : {false, true}) for (const int orders : {0, 3, 6}) {
        Before last(kLast, nine, 1, much ? help : 0, much ? strong : std::vector<std::string>{});
        last.profile.run.orders = orders;
        const float most = last.Most();
        CHECK(last.profile.run.depth == 9 && last.director.Doors().size() == 1 && last.Door().kind == RoomKind::Boss && last.Door().rewardPreview.find("伤都扎上了") != std::string::npos && last.Door().rewardPreview.find("最后一道门") != std::string::npos);
        CHECK(last.Enter() && last.profile.run.health == most && most == 140 + (much ? help + 20 * static_cast<float>(strong.size()) : 0) && last.profile.run.orders == 3 && last.director.Doors().empty());
        CHECK(static_cast<float>(RoomOf5(kLast).heals) >= most - 1);
    }
}

// ---- Saves that know less -----------------------------------------------------------------------------------------------------------------------------------

// Whoever has gone round any one kind of enemy on his way, or comes with a save that has not counted them, finds a door at every depth all the same.
void NobodyIsStuck(const Shard& shard) {
    std::vector<std::string> kinds;
    for (const auto& [id, cost] : Five().content.threatCosts) kinds.push_back(id);
    for (std::size_t missing = 0; missing <= kinds.size(); ++missing) {
        if (!shard.Owns(static_cast<int>(missing))) continue;
        Profile profile = Taisho();
        if (missing < kinds.size()) { profile.metEnemies = kinds; std::erase(profile.metEnemies, kinds[missing]); }
        else profile.metEnemies.clear();
        for (std::uint64_t seed = 1; seed <= 100; ++seed) for (const bool beats : {false, true}) {
            Profile one = profile;
            if (beats) for (const std::string& id : Beats()) one.seenRooms.push_back(id);
            const Way way = Walk(one, seed * 104729 + missing);
            CHECK(way.last && std::none_of(way.doors.begin(), way.doors.end(), [](const auto& doors) { return doors.empty(); }));
        }
    }
}

// No group is written for nothing: whoever has beaten every room's own meets each of the deck sooner or later.
void EveryGroupOfTheDeckComes(const Shard& shard) {
    const ChapterDef& chapter = Chapter();
    Profile profile = WhoHasSeen(7u, true);
    for (const auto& [id, cost] : Five().content.threatCosts) if (!Has(profile.metEnemies, id)) profile.metEnemies.push_back(id);
    for (const RoomDef& room : chapter.rooms) for (std::size_t g = 0; g < room.groups.size(); ++g) profile.seenGroups.push_back(room.id + "/" + std::to_string(g));
    std::vector<int> met(chapter.deck.size(), 0);
    for (std::uint64_t seed = 1; seed <= 300; ++seed) {
        Profile one = profile;
        RunDirector director(Five().content, one);
        director.SetBaseHealth(140.0f);
        CHECK(director.Begin("ch5", seed * 31 + static_cast<std::uint64_t>(shard.index)).ok);
        for (int depth = 1; depth <= chapter.roomsBeforeBoss; ++depth) {
            const std::vector<RoomChoice> doors = director.Doors();
            for (const RoomChoice& door : doors) if (const int own = static_cast<int>(RoomOf5(door.roomId).groups.size()); door.group >= own && own > 0) ++met[static_cast<std::size_t>(door.group - own)];
            CHECK(!doors.empty() && director.Enter(doors[0].roomId).ok);
        }
    }
    std::printf("  the deck, in 300 runs of somebody who has beaten the rest:");
    for (const int n : met) std::printf(" %d", n);
    std::printf("\n");
    CHECK(met.size() == 20 && std::all_of(met.begin(), met.end(), [](int n) { return n > 0; }));
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    if (shard.Owns(0)) WhatStandsThere();
    if (shard.Owns(1)) { TheWounded(); HisWoundsAreBound(); }
    if (shard.Owns(2)) TheSameStreetTwice();
    if (shard.Owns(3)) EveryGroupOfTheDeckComes(shard);
    TheCastleIsTakenInOrder(shard);
    NobodyIsStuck(shard);
    return Report("run_chapter5");
}
