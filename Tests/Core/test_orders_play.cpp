// What the orders are worth to somebody who plays, and that nobody needs them (DESIGN.md 2.6): the same whole man goes through the same rooms of chapter 5, once with the baton in his belt
// and once with it in his hand. With it he loses a quarter less health; without it he gets through every group of every room. What it measures is in test_orders_play's own output, and
// what a program that plays can say and what not stands at the top of Career5.h.
// Shards: 5
#include "Career5.h"
using namespace career5;

namespace {

const std::vector<std::string>& Everybody() { static const std::vector<std::string> all = Taisho().metEnemies; return all; }
// He has met them all, many times, and has come fourteen times to the river: it is his fifth chapter.
Past Knows() { Past past; past.runs = 14; for (const std::string& id : Everybody()) past.fought[id] = 6; return past; }

// One run of nine depths, behind doors that are the same for both, for whoever stands in them has the same luck. He begins every room unhurt, or the one who loses more would see fewer rooms.
struct Tally {
    double lost = 0, seconds = 0; int fights = 0, won = 0, given = 0, wasted = 0, fell = 0, bodies = 0, lay = 0, named = 0, raised = 0, kinds[4] = {};
    void Add(const Fought& f) { lost += f.lost; seconds += f.ticks / 60.0; ++fights; won += f.won; given += f.given; wasted += f.wasted; fell += f.fell; bodies = std::max(bodies, f.bodies); lay += f.lay; named += f.named; raised += f.raised; }
    double Each() const { return lost / fights; }
};
Tally Play(std::uint64_t seed, bool orders, const career4::Kind& kind) {
    Tally out; Profile p = Taisho(); RunDirector d(Five().content, p); d.SetBaseHealth(orders::General().maxHealth); CHECK(d.Begin("ch5", seed).ok);
    Rng dice(seed * 91 + 5); const Past past = Knows(); const moon::Fencer hands = career4::Practised(kind.same.hands, past.runs);
    if (const auto start = d.StartOffers(); !start.empty()) CHECK(d.TakeStart(start[dice.Below(static_cast<std::uint32_t>(start.size()))].id).ok);
    for (int depth = 1; depth <= Keep().roomsBeforeBoss; ++depth) {
        const std::vector<RoomChoice> doors = d.Doors(); if (doors.empty()) { CHECK(false); return out; }
        const RoomChoice door = doors[dice.Below(static_cast<std::uint32_t>(doors.size()))]; CHECK(d.Enter(door.roomId).ok);
        const FightPlan plan = d.Plan(); const std::uint64_t mind = dice.Next(), room = dice.Next();
        if (!plan.enemies.empty()) {
            const FighterDef hero = d.ApplyBoons(orders::General()); p.run.health = hero.maxHealth; BoonEffects boons(Five().content, p.run);
            WholeMan man = TheWholeMan(kind, hands, past, mind, p.run.boons, &boons);
            if (orders) {
                Commander<WholeMan> general(std::move(man), {}, Keep().roomsBeforeBoss - depth); const Fought f = FightRoom(PlaceFor(door.roomId), plan, hero, &boons, &d, general, room); out.Add(f);
                for (int k = 0; k < 4; ++k) out.kinds[k] += general.given[k];
                CHECK(p.run.orders >= 0 && p.run.orders <= Keep().orders.most && p.run.given == f.given && static_cast<int>(p.roster.size() + p.run.fallen.size()) == 9);
            } else { out.Add(FightRoom(PlaceFor(door.roomId), plan, hero, &boons, &d, man, room)); CHECK(p.run.given == 0); }
            p.run.health = hero.maxHealth; d.FightWon();
        }
        std::vector<BoonDef> offers = d.Offers(); std::erase_if(offers, [&](const BoonDef& b) { return d.Price(b) > p.run.coins; });
        if (!offers.empty()) CHECK(d.Take(offers[dice.Below(static_cast<std::uint32_t>(offers.size()))].id).ok); else dice.Next();
    }
    return out;
}

void WhatTheyAreWorth(const char* name, const career4::Kind& kind, double least) {
    constexpr int kRuns = 400;
    Tally sum[2]; double less = 0, spread = 0;
    const auto add = [](Tally& t, const Tally& r) { t.lost += r.lost; t.seconds += r.seconds; t.fights += r.fights; t.won += r.won; t.given += r.given; t.wasted += r.wasted; t.fell += r.fell; t.bodies = std::max(t.bodies, r.bodies); t.lay += r.lay; t.named += r.named; t.raised += r.raised; for (int k = 0; k < 4; ++k) t.kinds[k] += r.kinds[k]; };
    std::vector<double> gains, whole;
    for (int seed = 1; seed <= kRuns; ++seed) { const Tally a = Play(static_cast<std::uint64_t>(seed), false, kind), b = Play(static_cast<std::uint64_t>(seed), true, kind); CHECK(a.fights == b.fights); add(sum[0], a); add(sum[1], b); gains.push_back(a.lost - b.lost); whole.push_back(a.lost); }
    less = 1 - sum[1].lost / sum[0].lost;
    for (std::size_t i = 0; i < gains.size(); ++i) spread += (gains[i] - less * whole[i]) * (gains[i] - less * whole[i]);
    const double error = std::sqrt(spread) / sum[0].lost;                                          // of a ratio over runs that are independent of each other
    std::printf("  %s, %d runs: without an order he loses %.1f in a room and wins %.1f%% of them in %.0f s; with %.2f orders a room %.1f, %.1f%%, %.0f s: %.1f%% less, +-%.1f. %d volleys, %d charges, %d shields; %d wasted, %d men fell, %d bodies at most\n", name, kRuns, sum[0].Each(),
        100.0 * sum[0].won / sum[0].fights, sum[0].seconds / sum[0].fights, 1.0 * sum[1].given / sum[1].fights, sum[1].Each(), 100.0 * sum[1].won / sum[1].fights, sum[1].seconds / sum[1].fights, 100 * less, 100 * error, sum[1].kinds[1], sum[1].kinds[2], sum[1].kinds[3], sum[1].wasted, sum[1].fell, sum[1].bodies);
    std::printf("    the list: %d lay there, %d were called, %d stood up again; with orders %d, %d, %d\n", sum[0].lay, sum[0].named, sum[0].raised, sum[1].lay, sum[1].named, sum[1].raised);
    CHECK(sum[0].lay > 100 && sum[0].raised > 20 && sum[1].lay > 100);                              // the monk of this chapter is there with his list, or it measures another chapter
    CHECK(less >= least && sum[1].won >= sum[0].won && sum[0].bodies <= 5 && sum[1].bodies <= 7 && sum[1].kinds[1] > 0 && sum[1].kinds[2] > 0);
    const Tally once = Play(3, true, kind), twice = Play(3, true, kind); CHECK(once.lost == twice.lost && once.seconds == twice.seconds);
}

// Every group in every room in which it can stand, without a single order, by somebody who comes in unhurt and has not a boon in his bag.
void NobodyNeedsThem(int index, int count) {
    struct Case { std::string room; const std::vector<std::string>* ids; std::string name; }; std::vector<Case> cases;
    for (const RoomDef& room : Keep().rooms) {
        for (std::size_t g = 0; g < room.groups.size(); ++g) cases.push_back({room.id, &room.groups[g], room.id.substr(9) + " " + std::to_string(g + 1)});
        if (room.kind != RoomKind::Combat) continue;
        for (std::size_t g = 0; g < Keep().deck.size(); ++g) {
            int cost = 0, dearest = 0; bool fits = true; for (const std::string& id : Keep().deck[g]) { for (const auto& [who, one] : Five().content.threatCosts) if (who == id) cost += one; for (const auto& [who, ground] : Five().content.needsGround) fits = fits && (who != id || career::Has(room.ground, ground)); }
            for (int depth = room.depthMin; depth <= room.depthMax; ++depth) dearest = std::max(dearest, Keep().budgets[static_cast<std::size_t>(depth - 1)]);
            if (fits && cost <= dearest) cases.push_back({room.id, &Keep().deck[g], room.id.substr(9) + " deck " + std::to_string(g + 1)});
        }
    }
    const Past past = Knows(); constexpr int kFights = 40; int worst = 101; std::string where; double lost = 0; int n = 0;
    for (std::size_t i = 0; i < cases.size(); ++i) {
        if (static_cast<int>(i) % count != index) continue;
        FightPlan plan; for (std::size_t k = 0; k < cases[i].ids->size(); ++k) if (k < 4) plan.enemies.push_back((*cases[i].ids)[k]); else plan.waves.push_back({{(*cases[i].ids)[k]}, 3, 0});
        int won = 0, still = 0;
        for (int seed = 1; seed <= kFights; ++seed) {
            WholeMan man = TheWholeMan(career4::kAverage, career4::Practised(career4::kAverage.same.hands, past.runs), past, static_cast<std::uint64_t>(seed) * 7 + 3);
            const Fought f = FightRoom(PlaceFor(cases[i].room), plan, orders::General(), nullptr, nullptr, man, static_cast<std::uint64_t>(seed) * 131 + i); won += f.won; still += f.endless; lost += f.lost; ++n;
        }
        const int share = won * 100 / kFights; if (share < worst) { worst = share; where = cases[i].name; }
        if (share < 80) std::printf("  %s: won %d%% without an order\n", cases[i].name.c_str(), share);
        CHECK(share >= 50 && still == 0);
    }
    std::printf("  without an order: %d fights, %.1f lost, the hardest of these %s with %d%% won\n", n, lost / n, where.c_str(), worst);
    CHECK(n > 0);
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    // The careful and the average are the whole man of whom DESIGN.md speaks. The weakest makes more mistakes than any order makes good, so less is asked of him.
    if (shard.Owns(0)) WhatTheyAreWorth("careful", career4::kCareful, 0.25);
    if (shard.Owns(1)) WhatTheyAreWorth("average", career4::kAverage, 0.25);
    if (shard.Owns(2)) WhatTheyAreWorth("weakest", career4::kWeakest, 0.20);
    if (shard.count <= 3) { if (shard.Owns(0)) NobodyNeedsThem(0, 1); } else if (shard.index >= 3) NobodyNeedsThem(shard.index - 3, shard.count - 3);
    return Report("orders_play");
}
