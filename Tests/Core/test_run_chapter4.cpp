// The run through chapter 4 as it stands in Content/Data/run/chapter4.json: which room comes at which depth for whoever has seen none, some or all of its beats, what
// the kitchen, the sutler and the last door do for him, and that nobody comes to a dead end, whatever his save knows. DESIGN.md 1.4, 5.3 and 8.4 (W2).
// test_ch4_walk.cpp plays whole careers; this looks at one rule after the other.
// Shards: 4
#include "FieldCh4.h"
using namespace ch4;

namespace {

const ChapterDef& Chapter() { return Four().content.chapters.at(3); }
const std::string kKitchen = "room_ch4_field_kitchen", kSutler = "room_ch4_sutler", kMeeting = "room_ch4_night_meeting", kField = "room_ch4_flag_field", kCamp = "room_ch4_marching_camp";
const std::vector<std::string>& Beats() { static const std::vector<std::string> all{kCamp, "room_ch4_name_tent", kMeeting, "room_ch4_ferry"}; return all; }
double Share(int part, int all) { return all ? 100.0 * part / all : 0.0; }

// Everything that stands in the table of 5.3 and that no other test names.
void WhatStandsThere() {
    const ChapterDef& chapter = Chapter();
    std::map<RoomKind, int> kinds;
    for (const RoomDef& room : chapter.rooms) ++kinds[room.kind];
    CHECK(kinds[RoomKind::Story] == 4 && kinds[RoomKind::Combat] == 7 && kinds[RoomKind::Elite] == 2 && kinds[RoomKind::Rest] == 1 && kinds[RoomKind::Shop] == 1 && kinds[RoomKind::Boss] == 1);
    std::vector<std::string> beats;
    std::vector<int> first;
    for (int depth = 1; depth <= chapter.roomsBeforeBoss; ++depth) for (const RoomDef& room : chapter.rooms) if (room.beat && room.depthMin == depth) { beats.push_back(room.id); first.push_back(depth); }
    CHECK(beats == Beats() && first == (std::vector<int>{1, 3, 6, 9}));
    for (const RoomDef& room : chapter.rooms) CHECK(!room.beat || room.threatBudget > 0);               // each of them is a fight, so each of them comes again
    CHECK(chapter.startRank == Rank::Hatamoto && chapter.promotesTo == Rank::Taisho && chapter.halfDepth == 6 && chapter.hardHeal == 35);
    // Before the night meeting there is neither a gun nor a pot: nothing of the first half costs so much that the deck would bring one, and no room there names one.
    for (const RoomDef& room : chapter.rooms) if (room.depthMin <= chapter.halfDepth && room.id != kMeeting) for (const auto& group : room.groups) for (const std::string& id : group) CHECK(id != ch2::kGunner && id != ch2::kBomber && id != ch2::kBearer);
    // At the night meeting somebody fires from the wall and the man with the bamboo lies there afterwards, and both are spoken of (narrative/chapter4.json): no group without them.
    for (const auto& group : RoomOf4(kMeeting).groups) CHECK(Has(group, ch2::kGunner) && Has(group, ch2::kBearer));
    for (int depth = 1; depth <= chapter.halfDepth; ++depth) for (const auto& group : chapter.deck) {
        int cost = 0;
        for (const std::string& id : group) cost += Foe(id).threatCost;
        CHECK(cost > chapter.budgets[static_cast<std::size_t>(depth - 1)] || !(Has(group, ch2::kGunner) || Has(group, ch2::kBomber)));
    }
}

// ---- Where they stand ------------------------------------------------------------------------------------------------------------------------

struct Way { std::map<std::string, std::vector<int>> at; std::vector<std::size_t> doors; bool field = false; };
// From the first door to the last, always through a random one.
Way Walk(const Profile& before, std::uint64_t seed) {
    Way way;
    Profile profile = before;
    RunDirector director(Four().content, profile);
    director.SetBaseHealth(130.0f);
    Rng dice(seed ^ 0x5bd1e995u);
    if (!director.Begin("ch4", seed).ok) return way;
    for (int depth = 1; depth <= Chapter().roomsBeforeBoss; ++depth) {
        const std::vector<RoomChoice> doors = director.Doors();
        way.doors.push_back(doors.size());
        if (doors.empty()) return way;
        for (const RoomChoice& door : doors) way.at[door.roomId].push_back(depth);
        if (!director.Enter(doors[dice.Below(static_cast<std::uint32_t>(doors.size()))].roomId).ok) return way;
        director.FightWon();
    }
    const std::vector<RoomChoice> last = director.Doors();
    way.field = last.size() == 1 && last[0].roomId == kField;
    return way;
}
Profile WhoHasSeen(unsigned beats, bool everything = false) {
    Profile profile = Hatamoto();
    for (std::size_t i = 0; i < Beats().size(); ++i) if (beats & (1u << i)) profile.seenRooms.push_back(Beats()[i]);
    if (everything) for (const RoomDef& room : Chapter().rooms) if (!room.beat) profile.seenRooms.push_back(room.id);
    for (const char* id : {"enemy_monk", "enemy_drummer"}) if (beats) profile.metEnemies.push_back(id);
    return profile;
}

// Any beats may be new to a save, in any order: what is left out stands alone at its first depth, the others stand once in their range, and beside them nothing drops out.
void EachOnce(const Shard& shard) {
    constexpr int kSeeds = 400;
    for (unsigned beats = 0; beats < 16; ++beats) {
        if (!shard.Owns(static_cast<int>(beats))) continue;
        std::map<int, int> kitchen, meeting;
        int single = 0, layers = 0;
        for (int seed = 1; seed <= kSeeds; ++seed) {
            const Way way = Walk(WhoHasSeen(beats, seed % 2 == 0), static_cast<std::uint64_t>(seed) * 7919 + beats);
            CHECK(way.field && static_cast<int>(way.doors.size()) == Chapter().roomsBeforeBoss);
            if (!way.field) continue;
            const auto once = [&](const std::string& id) { const auto found = way.at.find(id); return found != way.at.end() && found->second.size() == 1 ? found->second[0] : 0; };
            std::vector<int> alone(static_cast<std::size_t>(Chapter().roomsBeforeBoss) + 1, 0);
            for (std::size_t i = 0; i < Beats().size(); ++i) if (!(beats & (1u << i))) { const int depth = once(Beats()[i]); CHECK(depth == RoomOf4(Beats()[i]).depthMin && way.doors[static_cast<std::size_t>(depth - 1)] == 1); alone[static_cast<std::size_t>(depth)] = 1; }
            for (const RoomDef& room : Chapter().rooms) if (room.kind != RoomKind::Combat && room.kind != RoomKind::Boss) {
                const auto& at = way.at.find(room.id)->second; const int depth = room.againMin && at.size() == 2 ? at[0] : once(room.id);
                if (room.againMin) CHECK(at.size() == 2 && at[1] >= room.againMin && at[1] <= room.againMax && way.doors[static_cast<std::size_t>(at[1] - 1)] >= 2);         // the trader comes twice
                CHECK(depth >= room.depthMin && depth <= room.depthMax); if (depth && !room.beat) CHECK(way.doors[static_cast<std::size_t>(depth - 1)] >= 2);
            }
            for (std::size_t i = 1; i < Beats().size(); ++i) CHECK(once(Beats()[i - 1]) < once(Beats()[i]));                          // the story goes forward, also when he hears it again
            for (int depth = 1; depth <= Chapter().roomsBeforeBoss; ++depth) if (!alone[static_cast<std::size_t>(depth)]) { ++layers; single += way.doors[static_cast<std::size_t>(depth - 1)] == 1; }
            ++kitchen[once(kKitchen)]; ++meeting[once(kMeeting)];
        }
        CHECK(Share(single, layers) <= 3.0);
        const bool told = beats & 4u;
        std::printf("  beats seen %u%u%u%u: the kitchen at depth 5 %.0f%%, 6 %.0f%%, 7 %.0f%%; the meeting at 6 %.0f%%; one door on %.2f%% of the depths\n", beats & 1u, beats >> 1 & 1u, beats >> 2 & 1u, beats >> 3 & 1u, Share(kitchen[5], kSeeds), Share(kitchen[6], kSeeds), Share(kitchen[7], kSeeds), Share(meeting[6], kSeeds), Share(single, layers));
        // DESIGN.md 5.3: at depth 5 to 7. As long as he has not heard the meeting, that is the only door of depth 6; afterwards the kitchen can stand at all three. It comes most
        // often at 5: a room that is offered once goes where the most places are free. Where it stands makes no difference to how far he gets: TheFire of test_ch4_pacing.cpp.
        CHECK(Share(kitchen[5], kSeeds) >= 40.0 && Share(kitchen[7], kSeeds) >= (told ? 4.0 : 25.0));
        CHECK(told ? Share(kitchen[6], kSeeds) >= 10.0 && Share(meeting[6], kSeeds) >= 40.0 && Share(meeting[7], kSeeds) >= 20.0 : kitchen[6] == 0 && meeting[6] == kSeeds);
    }
}

// ---- What the rooms without a fight do -----------------------------------------------------------------------------------------------------------

// A run that stands before the door to `room` at its first depth. The seed is looked for: which door is there is up to the dice.
struct Before {
    Profile profile;
    RunDirector director{Four().content, profile};
    bool found = false;
    Before(const std::string& room, const Profile& from, float health, float help = 0.0f, const std::vector<std::string>& boons = {}) {
        const RoomDef& there = RoomOf4(room);
        for (std::uint64_t seed = 1; seed <= 200 && !found; ++seed) {
            profile = from;
            director.SetBaseHealth(HeroIn(Four().content, "ch4", profile.rank).maxHealth, help);
            CHECK(director.Begin("ch4", seed).ok);
            profile.run.beats.clear();
            profile.run.boons = boons;
            for (int depth = there.depthMin; depth <= there.depthMax && !found; ++depth) {
                profile.run.depth = depth - 1;
                profile.run.roomId = "room_ch4_dyke";                         // he comes from somewhere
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

void FireAndCart() {
    Before kitchen(kKitchen, Hatamoto(), 20);
    CHECK(kitchen.Door().kind == RoomKind::Rest && kitchen.Door().rewardPreview.find("30") != std::string::npos && kitchen.Door().risk.empty() && kitchen.Door().group == -1);
    CHECK(kitchen.Enter() && kitchen.profile.run.health == 50 && kitchen.director.Spawns().empty() && kitchen.director.Offers().empty() && kitchen.director.FightWon() == 0);
    for (const float health : {110.0f, 130.0f}) { Before well(kKitchen, Hatamoto(), health); CHECK(well.Enter() && well.profile.run.health == 130); }               // never above what he has
    Before helped(kKitchen, Hatamoto(), 140, 24); CHECK(helped.Enter() && helped.profile.run.health == 154);                                                       // what he is helped with counts as his own
    // The sutler has three things to sell, none of them too dear for what a run has brought in by then, and he sells one.
    Before cart(kSutler, Hatamoto(), 77);
    CHECK(cart.Door().kind == RoomKind::Shop && cart.Enter() && cart.profile.run.health == 77 && cart.director.Spawns().empty());
    const std::vector<BoonDef> goods = cart.director.Offers();
    CHECK(goods.size() == 3);
    if (goods.empty()) return;
    int cheapest = 1000;
    for (const BoonDef& one : goods) { CHECK(cart.director.Price(one) >= 30); cheapest = std::min(cheapest, cart.director.Price(one)); }
    cart.profile.run.coins = cheapest - 1;
    for (const BoonDef& one : goods) if (cart.director.Price(one) == cheapest) { CHECK(!cart.director.Take(one.id).ok && cart.profile.run.boons.empty()); cart.profile.run.coins = cheapest; CHECK(cart.director.Take(one.id).ok && cart.profile.run.coins == 0 && cart.director.Offers().empty()); break; }
    CHECK(3 * (6 + 7 + 7) >= 55);                                             // the three rooms before him pay for one of the second kind at least
}

// ---- The last door -------------------------------------------------------------------------------------------------------------------------------

// Higaki has his wounds bound for him: whoever comes with one point of health left stands before him whole, whatever he has gathered and however much he is helped.
void HisWoundsAreBound() {
    std::vector<std::string> strong;
    for (const BoonDef& boon : Four().content.boons) for (const auto& mod : boon.mods) if (mod.stat == ModStat::MaxHealth && !Has(strong, boon.id)) strong.push_back(boon.id);
    CHECK(!strong.empty());
    Profile nine = Hatamoto();
    nine.times.push_back({"ch4", 0, 0, 0, 40, false, 0, 0});
    const float help = HelpingHand(Four().content, nine, "ch4");
    CHECK(help == 24);
    for (const Rank rank : {Rank::Hatamoto, Rank::Taisho}) for (const bool much : {false, true}) {
        Profile profile = nine;
        profile.rank = rank;
        Before last(kField, profile, 1, much ? help : 0, much ? strong : std::vector<std::string>{});
        const float most = last.Most();
        CHECK(last.profile.run.depth == 10 && last.director.Doors().size() == 1 && last.Door().kind == RoomKind::Boss);
        CHECK(last.Door().rewardPreview.find("先把伤裹好") != std::string::npos && (last.Door().rewardPreview.find("大将") != std::string::npos) == (rank == Rank::Hatamoto));
        CHECK(last.Enter() && last.profile.run.health == most && most == HeroIn(Four().content, "ch4", rank).maxHealth + (much ? help + 20 * static_cast<float>(strong.size()) : 0) && last.director.Doors().empty());
        CHECK(static_cast<float>(RoomOf4(kField).heals) >= most - 1);
    }
}

// Nobody is made less than he is, and whoever falls before Higaki stays what he was.
void HeIsMadeTaisho() {
    Before lost(kField, Hatamoto(), 90);
    CHECK(lost.Enter());
    lost.director.PassBossPhase(0);
    const RunSummary death = lost.director.Die("boss_higaki");
    CHECK(!death.victory && death.killedBy == "boss_higaki" && lost.profile.rank == Rank::Hatamoto && !lost.profile.HasFlag("flag_ch4_cleared") && ChapterInProgress(Four().content, lost.profile) == "ch4" && lost.profile.bossPhasesPassed.back() == std::pair(std::string("ch4"), 1));

    Before won(kField, Hatamoto(), 90);
    CHECK(won.Enter());
    won.profile.run.fallen = RoomOf4("room_ch4_ferry").encounter.men;
    const RunSummary victory = won.director.DefeatBoss();
    CHECK(victory.victory && victory.chapterId == "ch4" && won.profile.rank == Rank::Taisho && won.profile.HasFlag("flag_ch4_cleared") && !won.profile.run.active && won.profile.run.fallen.empty());
    CHECK(HeroIn(Four().content, "ch4", won.profile.rank).maxHealth == 140 && HelpingHand(Four().content, won.profile, "ch4") == 0);
    // Once more: the door promises no rank any more, and he is what he is.
    Before again(kField, won.profile, 90);
    CHECK(again.Door().rewardPreview.find("大将") == std::string::npos && again.Enter() && again.director.DefeatBoss().victory && again.profile.rank == Rank::Taisho);
    // A samurai who has got hold of a save in which the chapter is open does not get in.
    Profile early = Hatamoto(); early.rank = Rank::Samurai;
    RunDirector director(Four().content, early);
    CHECK(!director.Begin("ch4", 1).ok && !early.run.active);
}

// ---- Saves that know less ------------------------------------------------------------------------------------------------------------------------

// Whoever has gone round every new enemy of chapters 2 and 3, or comes with a save from before those were counted, finds a door at every depth all the same, and no
// room shows him two strangers at once if there is another way.
void NobodyIsStuck(const Shard& shard) {
    std::vector<std::string> kinds;
    for (const auto& [id, cost] : Four().content.threatCosts) kinds.push_back(id);
    for (std::size_t missing = 0; missing <= kinds.size(); ++missing) {
        if (!shard.Owns(static_cast<int>(missing))) continue;
        Profile profile = Hatamoto();
        if (missing < kinds.size()) { profile.metEnemies = kinds; std::erase(profile.metEnemies, kinds[missing]); }
        else profile.metEnemies.clear();
        for (std::uint64_t seed = 1; seed <= 100; ++seed) for (const unsigned beats : {0u, 15u}) {
            Profile one = profile;
            if (beats) for (const std::string& id : Beats()) one.seenRooms.push_back(id);
            const Way way = Walk(one, seed * 104729 + missing);
            CHECK(way.field && std::none_of(way.doors.begin(), way.doors.end(), [](std::size_t n) { return n == 0; }));
        }
    }
}

// No group is written for nothing: whoever has beaten every room's own meets each of the deck sooner or later, and each of them in every room that has the ground for it.
void EveryGroupOfTheDeckComes(const Shard& shard) {
    const ChapterDef& chapter = Chapter();
    Profile profile = WhoHasSeen(15u, true);
    for (const auto& [id, cost] : Four().content.threatCosts) if (std::find(profile.metEnemies.begin(), profile.metEnemies.end(), id) == profile.metEnemies.end()) profile.metEnemies.push_back(id);
    for (const RoomDef& room : chapter.rooms) for (std::size_t g = 0; g < room.groups.size(); ++g) profile.seenGroups.push_back(room.id + "/" + std::to_string(g));
    std::vector<int> met(chapter.deck.size(), 0);
    for (std::uint64_t seed = 1; seed <= 300; ++seed) {
        Profile one = profile;
        RunDirector director(Four().content, one);
        director.SetBaseHealth(130.0f);
        CHECK(director.Begin("ch4", seed * 31 + static_cast<std::uint64_t>(shard.index)).ok);
        for (int depth = 1; depth <= chapter.roomsBeforeBoss; ++depth) {
            const std::vector<RoomChoice> doors = director.Doors();
            for (const RoomChoice& door : doors) if (const int own = static_cast<int>(RoomOf4(door.roomId).groups.size()); door.group >= own && own > 0) ++met[static_cast<std::size_t>(door.group - own)];
            CHECK(!doors.empty() && director.Enter(doors[0].roomId).ok);
        }
    }
    std::printf("  the deck, in 300 runs of somebody who has beaten the rest:");
    for (const int n : met) std::printf(" %d", n);
    std::printf("\n");
    CHECK(std::all_of(met.begin(), met.end(), [](int n) { return n > 0; }));
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    if (shard.Owns(0)) WhatStandsThere();
    if (shard.Owns(1)) { FireAndCart(); HisWoundsAreBound(); }
    if (shard.Owns(2)) HeIsMadeTaisho();
    if (shard.Owns(3)) EveryGroupOfTheDeckComes(shard);
    EachOnce(shard);
    NobodyIsStuck(shard);
    return Report("run_chapter4");
}
