// Chapter 2 as a whole: how many runs and minutes it takes, where they end, which groups end them, and how much of a run has been seen before.
// The bounds are those of DESIGN.md 1.1 to 1.5; a table goes with them. Players, rooms and a person's time are the model of Chapter2.h, so
// what is checked here is that the parts of the chapter fit each other. It is no proof that the chapter is as hard, or as long, for a person.
// A share of a few hundred players is off by a few points by luck, and every room that is finished throws the dice again. So a bound counts as
// broken only when the share lies outside by more than two standard errors; the table says how far away each one is.
// "test_pacing 0 1 2000" plays with 2000 players, "test_pacing 0 1 600 40" asks 40 other sets of 600 players how often the test would fail, and how far its numbers move.
// Shards: 8
#include "Chapter2.h"
#include "Judge.h"
#include <array>

namespace {

using namespace career;
using namespace judge;

constexpr bool kSlowBuild = kIsSlow;                                   // the build with the sanitizers proves no share

constexpr double kPlannedMinutes = 57;                                // DESIGN.md 1.1
constexpr double kMeasuredFight = 14;                                 // seconds. What was measured, not what was planned (that was 20, see DESIGN.md 1.2): it only shows when something drifts
constexpr double kWall = 40;                                          // no group is won less often than this by somebody new to the chapter
int g_players = 600;

bool Near(float a, float b, float slack) { return std::fabs(a - b) <= slack; }

// ---- Many players, one after another -----------------------------------------------------------------------------------------------------

struct Tally { int fights = 0, deaths = 0; double lost = 0, seconds = 0; void Add(const Fought& f) { ++fights; deaths += !f.won; lost += f.lost; seconds += f.ticks / 60.0; } };
struct Played {
    int players = 0, runs = 0, deaths = 0, endless = 0, bossTries = 0, bossWon = 0, bossFirst = 0;
    int hard = 0, rare = 0;                                           // elite rooms and risks that were taken; boons above the common ones that somebody had before Gensai
    double squares = 0;                                               // of the runs of each player
    std::vector<double> minutes;                                      // sorted
    std::vector<int> wonBy = std::vector<int>(41, 0);                 // by run: how many had cleared the chapter by then
    std::map<int, Tally> depths, tries;                               // tries: Gensai, by how often he had been met
    std::map<std::string, Tally> groups, rooms;
    std::map<int, std::array<int, 2>> repeats;                        // by run: fights, and those with a room and a group he knows
    Tally all;
    double Runs() const { return static_cast<double>(runs) / players; }
    double RunsError() const { return std::sqrt(std::max(squares / players - Runs() * Runs(), 0.0) / players); }
    double Minutes() const { double sum = 0; for (const double m : minutes) sum += m; return sum / players; }
    double At(double share) const { return minutes[static_cast<std::size_t>(share * static_cast<double>(minutes.size() - 1))]; }
    int WonBy(int run) const { return wonBy[static_cast<std::size_t>(run)]; }
    double Won(int run) const { return Share(WonBy(run), players); }
    double MinutesError() const { double sum = 0; for (const double m : minutes) sum += (m - Minutes()) * (m - Minutes()); return std::sqrt(sum / players / players); }
    Tally Depths(int from, int to) const { Tally all; for (const auto& [depth, t] : depths) if (depth >= from && depth <= to) { all.fights += t.fights; all.deaths += t.deaths; } return all; }
    double Repeats(int run) const { const auto found = repeats.find(run); return found == repeats.end() ? 0.0 : Share(found->second[1], found->second[0]); }
};

Played Play(const Level& level, int players, int set = 0, const Taste& taste = {}) {
    Played out;
    out.players = players;
    for (int k = 1; k <= players; ++k) {
        Career one(level, static_cast<std::uint64_t>(k + set * players) * 7717 + 13);
        one.taste = taste;
        double seconds = 0;
        int tries = 0;
        const int before = out.runs;
        for (int run = 1; run <= 40; ++run) {
            const RunLog log = one.PlayRun();
            ++out.runs;
            seconds += log.seconds;
            for (const Visit& v : log.visits) {
                out.endless += v.fight.endless;
                out.hard += v.kind == RoomKind::Elite || !v.risk.empty();
                if (v.kind == RoomKind::Boss) for (const BoonDef& b : Both().boons) out.rare += b.rarity > 0 && Has(log.boons, b.id);
                if (v.kind == RoomKind::Boss) { ++out.bossTries; out.bossWon += v.fight.won; out.deaths += !v.fight.won; out.tries[std::min(++tries, 6)].Add(v.fight); continue; }
                if (!v.fight.came) continue;
                const RoomDef& room = RoomIn(Both(), 1, v.room);
                for (Tally* t : {&out.all, &out.depths[v.depth], &out.groups[GroupName(room, v.group)], &out.rooms[room.id.substr(9)]}) t->Add(v.fight);
                out.deaths += !v.fight.won;
                auto& again = out.repeats[run];
                ++again[0]; again[1] += v.known;
            }
            if (log.cleared) { for (int r = run; r <= 40; ++r) ++out.wonBy[static_cast<std::size_t>(r)]; break; }
        }
        out.minutes.push_back(seconds / 60);
        out.squares += static_cast<double>(out.runs - before) * (out.runs - before);
    }
    std::sort(out.minutes.begin(), out.minutes.end());
    return out;
}

void Print(const char* name, const Played& p) {
    std::printf("== %s: %d players. %.1f runs and %.0f minutes to clear the chapter (one in ten under %.0f, one in ten over %.0f), a fight %.1f s\n", name, p.players, p.Runs(), p.Minutes(), p.At(0.1), p.At(0.9), p.all.seconds / p.all.fights);
    std::printf("  cleared by run");
    for (const int run : {1, 2, 3, 4, 5, 6, 8, 10, 12}) std::printf("  %d: %.0f%%", run, p.Won(run));
    std::printf("\n  Gensai, by meeting");
    for (const auto& [n, t] : p.tries) std::printf("  %d%s: %.0f%% of %d", n, n == 6 ? "+" : "", Share(t.fights - t.deaths, t.fights), t.fights);
    std::printf("\n  dies in a fight, by depth");
    for (const auto& [depth, t] : p.depths) std::printf("  %d: %.1f%%", depth, Share(t.deaths, t.fights));
    std::printf("\n  and by thirds of the way ");
    for (const int from : {1, 4, 7}) std::printf("  %.1f%%", Share(p.Depths(from, from + 2).deaths, p.Depths(from, from + 2).fights));
    std::printf("\n  room and group seen before, by run");
    for (int run = 1; run <= 6; ++run) std::printf("  %d: %.1f%%", run, p.Repeats(run));
    std::printf("\n");
}
void PrintWhere(const Played& p) {
    const auto lines = [&](const std::map<std::string, Tally>& of, std::size_t most) {
        std::vector<std::pair<int, std::string>> order;
        for (const auto& [name, t] : of) order.push_back({-t.deaths, name});
        std::sort(order.begin(), order.end());
        for (std::size_t i = 0; i < order.size() && i < most; ++i) {
            const Tally& t = of.at(order[i].second);
            std::printf("  %-18s %5d fights, dies in %4.1f%%, %4.1f%% of all deaths, costs %4.1f health and %4.1f s\n", order[i].second.c_str(), t.fights, Share(t.deaths, t.fights), Share(t.deaths, p.deaths), t.lost / t.fights, t.seconds / t.fights);
        }
    };
    std::printf("  %d deaths, %.0f%% of them at Gensai's. By room:\n", p.deaths, Share(p.bossTries - p.bossWon, p.deaths));
    lines(p.rooms, 99);
    std::printf("  and the ten groups with the most:\n");
    lines(p.groups, 10);
}

Judge OfTheAverage(const Played& p) {
    Judge j;
    j.Mean("minutes to clear the chapter", p.Minutes(), p.MinutesError(), 0.8 * kPlannedMinutes, 1.2 * kPlannedMinutes);
    j.Percent("cleared by run 1", p.WonBy(1), p.players, 8, 25);
    j.Percent("cleared by run 3", p.WonBy(3), p.players, 35, 60);
    j.Percent("cleared by run 6", p.WonBy(6), p.players, 70, 100);
    j.Percent("cleared by run 12", p.WonBy(12), p.players, 95, 100);
    j.Mean("seconds of a fight (drift)", p.all.seconds / p.all.fights, 0.1, 0.8 * kMeasuredFight, 1.2 * kMeasuredFight);
    if (const auto fourth = p.repeats.find(4); fourth != p.repeats.end()) j.Percent("room and group known in run 4", fourth->second[1], fourth->second[0], 0, 15);
    // The first two rooms teach.
    j.Percent("dies in a fight at depth 1", p.depths.at(1).deaths, p.depths.at(1).fights, 0, 1);
    j.Percent("dies in a fight at depth 2", p.depths.at(2).deaths, p.depths.at(2).fights, 0, 4);
    // The way gets harder also for somebody who has already lost blood on it: no rest may come so late that the middle is the worst part.
    std::array<Tally, 3> thirds{p.Depths(1, 3), p.Depths(4, 6), p.Depths(7, 9)};
    const char* const names[] = {"", "dies more at depth 4-6 than at 1-3", "dies more at depth 7-9 than at 4-6"};
    for (std::size_t i = 1; i < thirds.size(); ++i) {
        const double before = Share(thirds[i - 1].deaths, thirds[i - 1].fights), now = Share(thirds[i].deaths, thirds[i].fights);
        j.Mean(names[i], now - before, std::hypot(ErrorAt(before, thirds[i - 1].fights), ErrorAt(now, thirds[i].fights)), 0, 100);
    }
    for (const auto& [room, t] : p.rooms) { j.AtMost("dies in " + room, t.deaths, t.fights, 22); j.AtMost("of all deaths, in " + room, t.deaths, p.deaths, 35); }
    for (const auto& [group, t] : p.groups) j.AtMost("of all deaths, by " + group, t.deaths, p.deaths, 12);
    return j;
}
void Average() {
    const Played p = Play(kAverage, g_players);
    Print(kAverage.name, p);
    PrintWhere(p);
    CHECK(p.endless == 0 && p.runs > 0);
    if (kSlowBuild) return;                                           // too few players for shares
    const Judge j = OfTheAverage(p);
    std::printf("== the bounds of DESIGN.md 1.5\n%s", j.text.c_str());
    CHECK(j.broken.empty());
}
// How often luck alone would break a bound, and how far the numbers move. Not part of the normal run: 40 sets take a quarter of an hour, or two minutes in
// eight parts ("test_pacing 3 8 600 40" plays the third of eight).
void Sets(int sets, const Shard& shard) {
    std::map<std::string, int> broken;
    std::map<std::string, std::vector<double>> values;
    int bad = 0, played = 0;
    for (int set = 1; set <= sets; ++set) {
        if (!shard.Owns(set)) continue;
        const Judge j = OfTheAverage(Play(kAverage, g_players, set));
        ++played;
        bad += !j.broken.empty();
        for (const std::string& what : j.broken) ++broken[what];
        for (const auto& [what, value] : j.values) values[what].push_back(value);
    }
    std::printf("== %d of %d other sets of %d players would fail the test\n", bad, played, g_players);
    for (const auto& [what, n] : broken) std::printf("  %s: %d\n", what.c_str(), n);
    for (const auto& [what, all] : values) {
        double sum = 0;
        for (const double one : all) sum += one;
        std::printf("  %-34s %5.1f on average, %5.1f to %5.1f\n", what.c_str(), sum / static_cast<double>(all.size()), *std::min_element(all.begin(), all.end()), *std::max_element(all.begin(), all.end()));
    }
    CHECK(bad * 20 <= sets);
}
void TheOthers() {
    const int few = std::max(2, g_players / 6);
    const Played careful = Play(kCareful, few), weak = Play(kWeakest, few), slow = Play(kSlowToLearn, few);
    for (const auto& [level, played] : {std::pair{&kCareful, &careful}, std::pair{&kWeakest, &weak}, std::pair{&kSlowToLearn, &slow}}) Print(level->name, *played);
    CHECK(careful.endless == 0 && weak.endless == 0 && slow.endless == 0);
    if (kSlowBuild) return;
    CHECK(careful.Runs() < 2 && careful.Won(3) >= 95);
    CHECK(weak.Runs() > 8 && weak.Won(40) >= 90);                     // for him there is the helping hand; he does get through, if he learns Gensai as fast as assumed
}

// A choice that is never right is no choice (DESIGN.md 1.4 and 2.8). These two compare players who are alike in everything but what they go for.
double RareAtTheDoor(const Played& p) { return static_cast<double>(p.rare) / std::max(1, p.bossTries); }
void PrintTaste(const std::string& name, const Played& p) { std::printf("  %-26s %.2f runs (+- %.2f), %.0f minutes, %.1f hard rooms a run, %.1f better boons at Gensai's door, he is beaten in %.0f%%\n", name.c_str(), p.Runs(), p.RunsError(), p.Minutes(), static_cast<double>(p.hard) / p.runs, RareAtTheDoor(p), Share(p.bossWon, p.bossTries)); }
// Whoever goes for elite rooms and risks does not need more tries than whoever keeps away from them, and stands before Gensai with more.
void HardRoomsPay() {
    const int some = std::max(2, g_players / 2);
    const Played avoids = Play(kAverage, some, 0, {-1}), seeks = Play(kAverage, some, 0, {1});
    PrintTaste("avoids the hard rooms", avoids);
    PrintTaste("goes for them", seeks);
    if (kSlowBuild) return;
    CHECK(static_cast<double>(seeks.hard) / seeks.runs > 1.2 && static_cast<double>(avoids.hard) / avoids.runs < 0.3);
    CHECK(seeks.Runs() <= avoids.Runs() + kErrors * std::hypot(seeks.RunsError(), avoids.RunsError()));
    CHECK(RareAtTheDoor(seeks) >= RareAtTheDoor(avoids) + 0.3);
}
// Three builds, one of each school, bring somebody through in about as many runs.
void SchoolsAreEven() {
    const int some = std::max(2, g_players * 5 / 12);
    double best = 1e9, worst = 0, error = 0;
    for (const char* school : {"镰影", "竹枪", "怨火"}) {
        Taste taste;
        taste.school = school;
        const Played p = Play(kAverage, some, 0, taste);
        PrintTaste(school, p);
        best = std::min(best, p.Runs()); worst = std::max(worst, p.Runs()); error = std::max(error, p.RunsError());
    }
    if (!kSlowBuild) CHECK(worst <= 1.2 * best + kErrors * error);    // 1.55 times before chapter 2 had numbers of its own
}

// ---- The groups by themselves ----------------------------------------------------------------------------------------------------------

struct Named { std::string name, room; const RoomDef* def; std::vector<std::string> ids; int depth; };
bool Fits(const RoomDef& room, const std::vector<std::string>& ids) {
    return std::all_of(Both().needsGround.begin(), Both().needsGround.end(), [&](const auto& need) { return std::find(ids.begin(), ids.end(), need.first) == ids.end() || Has(room.ground, need.second.c_str()); });
}
std::vector<Named> Groups() {
    std::vector<Named> all;
    for (const RoomDef& r : Second().rooms) for (std::size_t i = 0; i < r.groups.size(); ++i) all.push_back({GroupName(r, static_cast<int>(i)), r.id, &r, r.groups[i], r.depthMin});
    for (std::size_t i = 0; i < Second().deck.size(); ++i) {          // in the first room of the deck whose ground they can use
        const std::vector<std::string>& ids = Second().deck[i];
        for (const RoomDef& r : Second().rooms) if (r.kind == RoomKind::Combat && r.groups.size() > 1 && Fits(r, ids)) { all.push_back({"deck " + std::to_string(i + 1), r.id, &r, ids, 0}); break; }
    }
    return all;
}
// Everybody comes in at the start, so this shows the fight itself, without the post or the houses.
template <class Make> Tally Fights(const Place& place, const std::string& room, const std::vector<std::string>& ids, int from, int to, Make&& hands) {
    Tally t;
    RoomDef plain;
    plain.id = room;
    FightPlan plan;
    plan.enemies = ids;
    for (int seed = from; seed <= to; ++seed) { auto one = hands(static_cast<std::uint64_t>(seed) * 131 + 7); t.Add(FightRoom(place, plain, plan, ids, HeroOf(Rank::Ashigaru, 110), nullptr, kAverage, one, static_cast<std::uint64_t>(seed))); }
    return t;
}
template <class Make> Tally Alone(const Named& g, int fights, Make&& hands) { return Fights(PlaceOf(g.room), g.room, g.ids, 1, fights, hands); }

double Wins(const Tally& t) { return Share(t.fights - t.deaths, t.fights); }
Plain NewToHim(std::uint64_t seed) { return Plain(seed); }
// Whether the group is a wall for somebody new to the chapter. As long as that is not clear he fights on, up to eight times as often.
Tally AtTheWall(const Place& place, const std::string& room, const std::vector<std::string>& ids, int fights) {
    Tally t = Fights(place, room, ids, 1, fights, NewToHim);
    for (int more = fights; more < 8 * fights && std::fabs(Wins(t) - kWall) < 3 * ErrorAt(kWall, t.fights); more *= 2) {
        const Tally next = Fights(place, room, ids, more + 1, 2 * more, NewToHim);
        t.fights += next.fights; t.deaths += next.deaths; t.lost += next.lost; t.seconds += next.seconds;
    }
    return t;
}
bool IsWall(const Tally& t) { return Wins(t) < kWall - kErrors * ErrorAt(kWall, t.fights); }

// The one who is named first stands on the first marker, and who stands where decides more than who is there. No order is good in every
// room (DESIGN.md 5.1), so a group that fails in a finished room is tried in all of them. The best five by a few fights are fought again
// with other dice, or the luckiest would win. For a group of the deck the worst of its rooms counts.
struct Order { double wins; std::vector<std::string> ids; };
std::vector<Order> OrdersOf(const std::vector<std::pair<std::string, const Place*>>& places, std::vector<std::string> ids, int fights) {
    std::vector<Order> all;
    const auto worst = [&](const std::vector<std::string>& order, int from, int to) { double least = 100; for (const auto& [room, place] : places) least = std::min(least, Wins(Fights(*place, room, order, from, to, NewToHim))); return least; };
    const auto better = [](const Order& a, const Order& b) { return a.wins > b.wins; };
    std::sort(ids.begin(), ids.end());
    do all.push_back({worst(ids, 1001, 1000 + fights), ids}); while (std::next_permutation(ids.begin(), ids.end()));
    std::stable_sort(all.begin(), all.end(), better);
    const std::size_t again = std::min<std::size_t>(all.size(), 5);
    for (std::size_t i = 0; i < again; ++i) all[i].wins = worst(all[i].ids, 5001, 5000 + 5 * fights);
    std::stable_sort(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(again), better);
    return all;
}
void WhatHelps(const Named& g, const std::vector<std::pair<std::string, const Place*>>& places) {
    if (places.empty()) { std::printf("    its room is only a plan, where everybody stands on any marker: only other people help\n"); return; }
    const std::vector<Order> orders = OrdersOf(places, g.ids, 40);
    std::printf("    %zu orders of the same people%s; the best:\n", orders.size(), places.size() > 1 ? ", each in the worst of its finished rooms" : "");
    for (std::size_t i = 0; i < orders.size() && i < 5; ++i) { std::printf("      %3.0f%%  [", orders[i].wins); for (std::size_t k = 0; k < orders[i].ids.size(); ++k) std::printf("%s\"%s\"", k ? ", " : "", orders[i].ids[k].c_str()); std::printf("]\n"); }
    std::printf(orders.front().wins >= kWall + 15 ? "    Write it into Content/Data/run/chapter2.json like the first of these.\n" : "    No order is safe: move the markers, or take other people.\n");
}

// The plain player knows nothing of this chapter. No group may stop him so surely that the first meeting is a wall (nobody below 40 %), and
// the way gets harder: what the average player loses against the room's own groups grows from the first third to the last.
void EachGroup() {
    const int fights = kSlowBuild ? 2 : 100;
    std::array<Tally, 3> thirds;
    std::printf("== each group against somebody new to the chapter, and against the average player on his fourth run\n");
    for (const Named& g : Groups()) {
        const Tally plain = AtTheWall(PlaceOf(g.room), g.room, g.ids, fights);
        const Past past{3, 0, {{ch2::kBearer, 3}, {ch2::kGunner, 3}, {ch2::kBomber, 3}}};
        const Tally average = Alone(g, fights, [&](std::uint64_t seed) { return Person(kAverage, past, seed); });
        std::printf("  %-18s new: wins %3.0f%%   average: wins %3.0f%%, loses %4.1f in %4.1f s\n", g.name.c_str(), Wins(plain), Wins(average), average.lost / average.fights, average.seconds / average.fights);
        if (kSlowBuild) continue;
        CHECK(Wins(average) >= 85);
        std::vector<std::pair<std::string, const Place*>> finished;
        if (PlaceOf(g.room).built) finished.push_back({g.room, &PlaceOf(g.room)});
        bool wall = IsWall(plain);
        // A group of the deck may come up in any room with its ground, and where the markers lie decides much: it has to be fair in all of them.
        for (const RoomDef& r : Second().rooms) {
            if (g.depth || r.id == g.room || r.groups.empty() || (r.kind != RoomKind::Combat && r.kind != RoomKind::Story) || !Fits(r, g.ids)) continue;
            if (PlaceOf(r.id).built) finished.push_back({r.id, &PlaceOf(r.id)});
            const Tally there = AtTheWall(PlaceOf(r.id), r.id, g.ids, fights / 2);
            if (IsWall(there)) { wall = true; std::printf("    but in %s he wins %.0f%%\n", r.id.c_str(), Wins(there)); }
        }
        CHECK(!wall);
        if (wall) WhatHelps(g, finished);
        if (g.depth && g.def->kind != RoomKind::Elite) { Tally& third = thirds[static_cast<std::size_t>(std::min((g.depth - 1) / 3, 2))]; ++third.fights; third.lost += average.lost / average.fights; }
    }
    for (const Tally& third : thirds) std::printf("  a third of the way costs %.1f health a fight\n", third.lost / std::max(third.fights, 1));
    if (!kSlowBuild) CHECK(thirds[0].lost / thirds[0].fights < thirds[2].lost / thirds[2].fights - 5 && thirds[1].lost / thirds[1].fights < thirds[2].lost / thirds[2].fights);
}

// A room without a map has no markers yet, and the plan gives everybody any place. So the groups with a man behind bundles, the only ones for which
// the place of a single one decides, stand here on the markers of every room that exists, in the order in which they are written. This has caught
// what the plans did not show: a gunner behind the bearer, whom somebody new never reaches.
void OnOtherMarkers() {
    const int fights = kSlowBuild ? 1 : 30;
    std::vector<std::pair<std::string, Place>> real;
    for (const ChapterDef& chapter : Both().chapters) for (const RoomDef& room : chapter.rooms) {
        const std::filesystem::path file = RoomFolder() / (room.id + ".json");
        if (room.threatBudget == 0 || !std::filesystem::exists(file)) continue;
        if (Place place = Read(Parse(TextOf(file))); place.spawns.size() >= 6) real.push_back({room.id.substr(5), std::move(place)});
    }
    CHECK(real.size() >= 15);
    std::printf("== groups with a bearer, in the plans of their rooms with the markers of %zu real rooms\n", real.size());
    for (const Named& g : Groups()) {
        if (!Has(g.ids, ch2::kBearer) || PlaceOf(g.room).built) continue;                     // a finished room is measured as it is
        double sum = 0, least = 100;
        std::string where;
        for (const auto& [name, markers] : real) {
            const Tally t = AtTheWall(Planned(g.room, markers), g.room, g.ids, fights);
            sum += Wins(t);
            if (Wins(t) < least) { least = Wins(t); where = name; }
            if (kSlowBuild) continue;
            CHECK(!IsWall(t));
            if (IsWall(t)) std::printf("    %s: %.0f%% with the markers of %s\n", g.name.c_str(), Wins(t), name.c_str());
        }
        std::printf("  %-18s new: wins %3.0f%% on average, %3.0f%% with the worst markers, those of %s\n", g.name.c_str(), sum / static_cast<double>(real.size()), least, where.c_str());
    }
}

// How long no gun goes off while a gunner is still up. Whoever has learned to count the calls must not wait for a shot that does not come.
template <class Hands> double LongestSilence(const Named& g, Hands hands, std::uint64_t seed, float health, int limit) {
    Field s(PlaceOf(g.room), seed, HeroOf(Rank::Ashigaru, health), 2);
    for (const std::string& id : g.ids) s.Enter(id, false);
    int quiet = 0, longest = 0;
    for (int tick = 0; tick < limit && Living(s) > 0 && s.Hero().phase != Phase::Dead; ++tick) {
        ch2::StepRoom(s, hands(s));
        ++quiet;
        bool gunner = false;
        for (const Actor& a : s.enemies) {
            const Fighter& f = *s.world.Find(a.id);
            if (f.def.id != ch2::kGunner || !InFight(f)) continue;
            gunner = true;
            if (const MoveDef* shot = MoveOf(f); shot && shot->projectileSpeed > 0 && f.phase == Phase::Active && f.phaseTick == 0) quiet = 0;
        }
        if (!gunner) quiet = 0;
        longest = std::max(longest, quiet);
    }
    return longest / 60.0;
}
// Keeps the nearest stone between himself and the nearest gunner, for ever.
Command Hides(Sim& s) {
    const Fighter& me = s.Hero();
    const Fighter* gunner = nullptr;
    const Post* stone = nullptr;
    for (const Actor& a : s.enemies) { const Fighter& f = *s.world.Find(a.id); if (f.def.id == ch2::kGunner && InFight(f) && (!gunner || Length(f.position - me.position) < Length(gunner->position - me.position))) gunner = &f; }
    for (const Post& p : s.posts) if (!stone || Length(p.at - me.position) < Length(stone->at - me.position)) stone = &p;
    if (!gunner || !stone) return {};
    const Vec2 to = stone->at + Normalized(stone->at - gunner->position) * (stone->radius + 0.6f) - me.position;
    return Length(to) > 0.2f ? Run(to) : Command{};
}
void Silences() {
    const int fights = kSlowBuild ? 1 : 60;
    struct Waits { double worst = 0, sum = 0; int n = 0, long12 = 0; void Add(double s) { worst = std::max(worst, s); sum += s; ++n; long12 += s > 12; } };
    std::map<std::string, Waits> all;
    for (const Named& g : Groups()) {
        const auto guns = std::count(g.ids.begin(), g.ids.end(), ch2::kGunner);
        if (guns == 0) continue;
        const std::string who = guns > 1 ? "two guns, " : "one gun, ";
        for (int seed = 1; seed <= fights; ++seed) {
            const std::uint64_t one = static_cast<std::uint64_t>(seed) * 131 + 7;
            const Past past{1, 0, {{ch2::kGunner, 1}}};
            all[who + "he fights"].Add(LongestSilence(g, Person(kAverage, past, one), one, 110, 7200));
            all[who + "he only stands there"].Add(LongestSilence(g, [](Sim&) { return Command{}; }, one, 5000, 2700));
            all[who + "he hides"].Add(LongestSilence(g, Hides, one, 5000, 2700));
            all[who + "he only dodges"].Add(LongestSilence(g, ch2::OnlyDodges()(one), one, 5000, 2700));
        }
    }
    std::printf("== the longest time without a shot while a gunner is up\n");
    for (const auto& [who, w] : all) {
        std::printf("  %-32s on average %4.1f s, over 12 s in %4.1f%%, worst %.1f s\n", who.c_str(), w.sum / w.n, Share(w.long12, w.n), w.worst);
        CHECK(w.worst <= (who[0] == 't' ? 16 : 24));
        if (who[0] == 't' && !kSlowBuild) CHECK(Share(w.long12, w.n) <= 5);             // the slow build has seven fights: one of them is 14 %
    }
}

// ---- The tools ---------------------------------------------------------------------------------------------------------------------------

// The rooms are read from the files of the game once they are there. Until then this is tested on those of chapter 1 and on a small one.
void ReadsARoom() {
    int read = 0;
    for (const RoomDef& room : Both().chapters.at(0).rooms) {
        const std::filesystem::path file = RoomFolder() / (room.id + ".json");
        CHECK(std::filesystem::exists(file));
        const Place place = Read(Parse(TextOf(file)));
        CHECK(place.built && place.edge > 6 && place.edge < 13 && Length(place.start) < place.edge && place.covers.empty());
        for (const Vec2 at : place.spawns) CHECK(Length(at) <= place.edge);
        if (room.threatBudget > 0) CHECK(place.spawns.size() >= 6);
        ++read;
    }
    CHECK(read >= 18);
    const Place small = Read(Parse(R"({"fight": [2, 1, 9], "things": [
        {"m": "LimeStack_A", "at": [3, 1, 0], "s": 2, "cover": 6}, {"m": "Nobody", "at": [2, 4, 0], "s": [1, 2, 1], "cover": 0}, {"m": "PostRope", "at": [2, -1, 0], "post": 0.3}, {"m": "PostRope", "at": [40, 0, 0], "post": 0.3}, {"m": "PostRope", "at": [4, 0, 0]}],
        "markers": {"start": [-20, 1, 0], "enemies": [[5, 1, 0], [30, 1, 0]], "points": [{"id": "keg", "at": [2, 2, 0]}, {"id": "lane", "order": 3, "r": 2.5, "at": [4, 1, 0]}]}})"));
    CHECK(small.edge == 9 && Near(small.start.x, -7.5f, 1e-4f) && Near(small.start.y, 0, 1e-4f));
    CHECK(small.unknown == 1 && small.covers.size() == 2 && small.covers[0].hits == 6 && Near(small.covers[0].radius, 2.833f, 1e-3f) && Near(small.covers[0].at.x, 0.939f, 1e-3f) && small.covers[1].hits == 0 && Near(small.covers[1].radius, 2 * kBundle, 1e-4f));
    CHECK(small.posts.size() == 1 && Near(small.posts[0].radius, 0.3f, 1e-4f) && small.spawns.size() == 2 && Near(small.spawns[1].x, 8.2f, 1e-3f));
    CHECK(small.kegs.size() == 1 && small.points.size() == 1 && small.points[0].order == 3 && small.points[0].radius == 2.5f && Near(small.points[0].at.x, 2, 1e-4f));
    // Trees and rocks are older than the kits, a trunk is thinner than its crown (r, in metres, whatever the scale), and not every mesh stands on its pivot.
    const Place wood = Read(Parse(R"({"fight": [0, 0, 9], "things": [
        {"m": "RockRiver_C", "at": [3, 0], "s": [2, 1, 1], "cover": 0}, {"m": "TreeCedar_B", "at": [-3, 0], "s": 1.45, "r": 0.43, "cover": 0}, {"m": "RockRiver_C", "at": [0, 5], "yaw": 90, "cover": 0}, {"m": "WellStone", "at": [0, -5], "face": 90, "cover": 0}],
        "markers": {"start": [-8, 0], "enemies": []}})"));
    CHECK(wood.unknown == 0 && wood.covers.size() == 4);
    CHECK(Near(wood.covers[0].radius, 2.339f, 1e-3f) && Near(wood.covers[0].at.x, 2.847f, 1e-3f) && Near(wood.covers[0].at.y, -0.014f, 1e-3f));
    CHECK(Near(wood.covers[1].radius, 0.43f, 1e-4f) && Near(wood.covers[2].radius, 1.1695f, 1e-3f) && Near(wood.covers[2].at.y, 4.9235f, 1e-3f) && Near(wood.covers[3].radius, 1.093f, 1e-3f));
}
// Wedged between a stone and the wall, with a gunner on the other side of the stone: he finds the way, and the fight ends.
void FindsTheWayRound() {
    Place place;
    place.edge = 9.4f; place.start = {2.5f, -8.7f}; place.built = true;
    place.covers = {{{2.8f, -6.6f}, 1.9f, 0}, {{7.0f, -2.6f}, 1.2f, 0}};
    place.spawns = {{8.6f, -2.7f}};
    const std::vector<std::string> ids{ch2::kGunner};
    FightPlan plan;
    plan.enemies = ids;
    const Past past;
    for (const Level* level : {&kAverage, &kWeakest}) for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Person one(*level, past, seed);
        const Fought f = FightRoom(place, RoomDef{}, plan, ids, HeroOf(Rank::Ashigaru, 110), nullptr, *level, one, seed);
        CHECK(!f.endless && f.ticks < 90 * 60);
    }
    // Somebody who stands still on purpose, or gets on, is left alone.
    Field s(place, 1, HeroOf(Rank::Ashigaru, 110), 1);
    GetsLoose loose;
    for (int i = 0; i < 400; ++i) { CHECK(loose(s, Command{}).kind == Command{}.kind); s.Step({}); }
    int turns = 0;
    for (int i = 0; i < 400; ++i) { const Vec2 wish{0, 1}; const Command c = loose(s, Run(wish)); turns += Length(c.direction - wish) > 0.01f; s.world.Step(false); }
    CHECK(turns >= 95 && turns <= 105);                                // three seconds of patience, one of going another way, and again
}
// The bounds themselves: luck passes, a real fault does not, and more players see more.
void JudgesFairly() {
    CHECK(Near(static_cast<float>(ErrorAt(35, 600)), 1.95f, 0.01f) && Near(static_cast<float>(ErrorAt(15, 1700)), 0.87f, 0.01f) && ErrorAt(0, 50) > 0 && ErrorAt(10, 0) == 100.0);
    const auto broken = [](double part, double whole, double least, double most) { Judge j; j.Percent("x", part, whole, least, most); return !j.broken.empty(); };
    CHECK(!broken(198, 600, 35, 60) && !broken(210, 600, 35, 60) && broken(180, 600, 35, 60) && broken(400, 600, 35, 60));         // 33, 35, 30 and 67 %
    CHECK(!broken(165, 1000, 0, 15) && broken(1650, 10000, 0, 15) && broken(180, 1000, 0, 15) && !broken(0, 1000, 0, 15));
    CHECK(!broken(1, 60, 0, 1) && broken(12, 600, 0, 1));
    Judge j;
    j.Mean("y", 44.0, 1.0, 45.6, 68.4); CHECK(j.broken.empty());
    j.Mean("y", 43.0, 1.0, 45.6, 68.4); CHECK(j.broken == std::vector<std::string>{"y"});
    const std::string before = j.text;
    j.AtMost("quiet", 1, 100, 22); CHECK(j.text == before);
    j.AtMost("loud", 60, 100, 22); CHECK(j.broken.size() == 2 && j.text.size() > before.size());
    // A made-up chapter in which the third run comes too late, the groups repeat, and the fire stands behind the worst part.
    Played p;
    p.players = 600; p.runs = 2800; p.deaths = 2200;
    p.minutes.assign(600, 57.0); p.minutes[0] = 20;
    for (int run = 1; run <= 40; ++run) p.wonBy[static_cast<std::size_t>(run)] = run < 3 ? 72 : run < 6 ? 230 : run < 12 ? 460 : 599;
    p.all.fights = 100; p.all.seconds = 1400;
    p.repeats[4] = {1700, 240};
    const int died[] = {0, 1, 8, 9, 11, 10, 11, 12, 13};
    for (int depth = 1; depth <= 9; ++depth) { p.depths[depth].fights = 1000; p.depths[depth].deaths = 10 * died[depth - 1]; }
    CHECK(OfTheAverage(p).broken.empty());
    Played late = p; late.wonBy[3] = 170; CHECK(OfTheAverage(late).broken == std::vector<std::string>{"cleared by run 3"});
    Played same = p; same.repeats[4][1] = 310; CHECK(OfTheAverage(same).broken == std::vector<std::string>{"room and group known in run 4"});
    Played hump = p; hump.depths[6].deaths = 210; hump.depths[8].deaths = 40; hump.depths[9].deaths = 60; CHECK(OfTheAverage(hump).broken == std::vector<std::string>{"dies more at depth 7-9 than at 4-6"});
    Played trap = p; trap.rooms["x"] = {200, 70, 0, 0}; trap.groups["x 1"] = {200, 330, 0, 0}; CHECK(OfTheAverage(trap).broken.size() == 2);
}
// The three people of the lime kiln on the markers of a yard: written with the gunner first they are a wall, and the tool finds the order that is none.
void FindsTheOrder() {
    if (kSlowBuild) return;
    Place yard;
    yard.edge = 9.6f; yard.start = {-8.1f, 0}; yard.built = true;
    yard.spawns = {{6.8f, 0.4f}, {-0.8f, -7.6f}, {-2.0f, 8.6f}, {7.2f, -4.4f}, {7.6f, 4.4f}, {4.2f, -2.2f}};
    const std::vector<std::string> ids{ch2::kGunner, ch2::kBearer, kSwarmer};
    const Tally written = AtTheWall(yard, "room_ch2_kiln_row", ids, 100);
    const std::vector<Order> orders = OrdersOf({{"room_ch2_kiln_row", &yard}}, ids, 40);
    std::printf("  gunner, bearer, swarmer in a yard: %.0f%%; the best order %.0f%%, the last %.0f%%\n", Wins(written), orders.front().wins, orders.back().wins);
    CHECK(orders.size() == 6 && IsWall(written) && orders.front().wins >= kWall + 15 && orders.front().ids != ids);
    for (const Order& order : orders) CHECK(std::is_permutation(order.ids.begin(), order.ids.end(), ids.begin(), ids.end()));
    CHECK(OrdersOf({{"room_ch2_kiln_row", &yard}}, {kSwarmer, kSwarmer}, 2).size() == 1);
}
// The plan of a room with other markers: turned and scaled, and nobody inside a stone.
void PutsMarkersIntoAPlan() {
    Place from;
    from.edge = 5; from.start = {0, -4};
    from.spawns = {{0, 4}, {2, 0}, {0.75f, 2.3f}};
    const Place place = Planned("room_ch2_kiln_row", from);
    CHECK(place.built && place.edge == 10 && Near(place.start.x, -8, 1e-3f) && Near(place.start.y, 0, 1e-3f));
    CHECK(place.spawns.size() == 3 && Near(place.spawns[0].x, 8, 1e-3f) && Near(place.spawns[0].y, 0, 1e-3f) && Near(Length(place.spawns[1]), 4, 1e-3f) && Near(place.spawns[1].x, 0, 1e-3f));
    for (const Vec2 at : place.spawns) for (const Stone& stone : place.covers) CHECK(Length(at - stone.at) >= stone.radius + 0.69f);
    CHECK(place.covers.size() == Plan("room_ch2_kiln_row").covers.size());
}
void PlansHoldTheirRooms() {
    int plans = 0;
    for (const RoomDef& room : Second().rooms) {
        if (room.groups.empty()) continue;
        const Place& place = PlaceOf(room.id);
        ++plans;
        CHECK(place.spawns.size() >= 6 && Length(place.start) < place.edge && place.unknown == 0);
        if (Has(room.ground, "cover")) CHECK(place.covers.size() >= 2);
        for (const Stone& stone : place.covers) CHECK(Length(stone.at) < place.edge + 1 && Length(stone.at - place.start) > stone.radius + 0.5f);
        if (room.encounter.kind == EncounterKind::StandGuard) CHECK(std::count_if(place.points.begin(), place.points.end(), [](const PointDef& p) { return p.id == "stand"; }) == 1);
        if (room.encounter.kind == EncounterKind::Warn) CHECK(std::count_if(place.points.begin(), place.points.end(), [](const PointDef& p) { return p.id == "door"; }) == 5);
    }
    CHECK(plans == 14);
}
void SameSeedSameCareer() {
    std::vector<double> told[2];
    for (std::vector<double>& log : told) {
        Career one(kAverage, 4242);
        for (int run = 0; run < 3; ++run) { const RunLog r = one.PlayRun(); log.push_back(r.seconds); log.push_back(r.depth); for (const Visit& v : r.visits) { log.push_back(v.fight.lost); log.push_back(v.health); log.push_back(v.fight.ticks); } if (r.cleared) break; }
    }
    CHECK(told[0] == told[1] && told[0].size() > 10);
}
// He comes to Gensai as well as he can be, whatever the way has cost him, and never better than that.
void RestedAtTheLastDoor() {
    int seen = 0;
    for (std::uint64_t seed = 1; seen < (kSlowBuild ? 1 : 10) && seed < 80; ++seed) {
        Career one(kCareful, seed * 91 + 5);
        const RunLog log = one.PlayRun();
        const Visit& last = log.visits.back();
        if (last.kind != RoomKind::Boss) continue;
        ++seen;
        CHECK(last.health >= 110 && last.health <= 110 + 24 + 40);
    }
    CHECK(seen > 0);
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    if (argc > 3) g_players = std::max(1, std::atoi(argv[3]));
    else if (kSlowBuild) g_players = 3;
    if (argc > 4) { Sets(std::max(1, std::atoi(argv[4])), Shard(argc, argv)); return Report("pacing"); }
    if (shard.Owns(0)) Average();
    if (shard.Owns(1)) TheOthers();
    if (shard.Owns(2)) EachGroup();
    if (shard.Owns(3)) Silences();
    if (shard.Owns(4)) { ReadsARoom(); FindsTheWayRound(); PutsMarkersIntoAPlan(); PlansHoldTheirRooms(); JudgesFairly(); FindsTheOrder(); SameSeedSameCareer(); RestedAtTheLastDoor(); }
    if (shard.Owns(5)) OnOtherMarkers();
    if (shard.Owns(6)) HardRoomsPay();
    if (shard.Owns(7)) SchoolsAreEven();
    return Report("pacing");
}
