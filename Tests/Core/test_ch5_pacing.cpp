// Chapter 5 as a whole, as test_pacing.cpp has it for chapter 2: how many runs and minutes it takes, where they end, how much of a run has been seen before, and what the orders are worth to
// somebody who carries his wounds from room to room. Players, rooms and a person's time are the model of Career5.h, which says what in it is real and what stands in for something that is not
// there yet. As long as 严景 is a coin with the numbers of DESIGN.md 1.2, what is said about the chapter as a whole holds if that estimate does; what is said about its rooms does not hang on
// him. The taisho has no boons of his own yet. A program that plays says nothing about how hard it is for a person: nobody has played this.
// "test_ch5_pacing 0 7 2000" plays with 2000 players.
// Shards: 7
#include "BotsTwins.h"
#include "Career5.h"
#include "Judge.h"

namespace {

using namespace judge;
using namespace career5;

constexpr double kPlannedMinutes = 71, kPlannedFight = 16;            // DESIGN.md 1.1 and 1.2
constexpr int kGivesUp = 60;                                          // runs
int g_players = 400;

// ---- Many players, one after another ------------------------------------------------------------------------------------------------------------------

struct Tally {
    int fights = 0, deaths = 0, given = 0; double lost = 0, seconds = 0, health = 0;
    void Add(const Visit& v) { ++fights; deaths += !v.fight.won; given += v.fight.given; lost += static_cast<double>(v.fight.lost); seconds += v.fight.ticks / 60.0; health += static_cast<double>(v.health / v.full); }
    double Dies() const { return Share(deaths, fights); }
};
struct Played {
    int players = 0, runs = 0, deaths = 0, stuck = 0, endless = 0, fell = 0, again = 0, row = 0;      // again: runs with a room that he came into twice; row: one time right after the other
    std::vector<double> minutes;                                      // sorted
    std::vector<int> wonBy = std::vector<int>(kGivesUp + 1, 0);
    std::map<int, Tally> depths, tries;
    std::map<std::string, Tally> groups, rooms;
    std::map<int, std::array<int, 2>> repeats;                        // by run: fights, and those with a room and a group he knows
    std::map<std::string, int> missed;                                // rooms whose end somebody has never seen when he has cleared the chapter
    Tally all, lord;
    double Runs() const { return static_cast<double>(runs) / players; }
    double Minutes() const { double sum = 0; for (const double m : minutes) sum += m; return sum / players; }
    double MinutesError() const { double sum = 0; for (const double m : minutes) sum += (m - Minutes()) * (m - Minutes()); return std::sqrt(sum / players / players); }
    double At(double share) const { return minutes[static_cast<std::size_t>(share * static_cast<double>(minutes.size() - 1))]; }
    double Won(int run) const { return Share(wonBy[static_cast<std::size_t>(run)], players); }
    Tally Depths(int from, int to) const { Tally sum; for (const auto& [depth, t] : depths) if (depth >= from && depth <= to) { sum.fights += t.fights; sum.deaths += t.deaths; } return sum; }
    double Known(int run) const { const auto it = repeats.find(run); return it == repeats.end() ? 0 : Share(it->second[1], it->second[0]); }
};
Played Play(const Kind& kind, int players, Baton5 baton = Baton5::AsHeThinks) {
    Played out;
    out.players = players;
    for (int k = 1; k <= players; ++k) {
        Career one(kind, static_cast<std::uint64_t>(k) * 7717 + 13);
        one.baton = baton;
        double seconds = 0;
        int tries = 0;
        bool cleared = false;
        std::set<std::string> done;
        for (int run = 1; run <= kGivesUp && !cleared; ++run) {
            const RunLog log = one.PlayRun();
            ++out.runs;
            std::vector<std::string> way;
            for (const Visit& v : log.visits) { way.push_back(v.room); if (v.fight.won) done.insert(v.room); }
            out.again += std::set<std::string>(way.begin(), way.end()).size() < way.size(); out.row += std::adjacent_find(way.begin(), way.end()) != way.end();
            seconds += log.seconds;
            for (const Visit& v : log.visits) {
                out.endless += v.fight.endless;
                out.deaths += !v.fight.won;
                if (v.kind == RoomKind::Boss) { out.tries[std::min(++tries, 6)].Add(v); out.lord.Add(v); continue; }
                if (!v.fight.came) continue;
                const RoomDef& room = RoomIn(Five().content, 4, v.room);
                for (Tally* t : {&out.depths[v.depth], &out.groups[GroupName(room, v.group)], &out.rooms[room.id.substr(9)], &out.all}) t->Add(v);
                out.fell += v.fight.fell;
                auto& again = out.repeats[run];
                ++again[0]; again[1] += v.known;
            }
            cleared = log.cleared;
            if (cleared) for (std::size_t r = static_cast<std::size_t>(run); r < out.wonBy.size(); ++r) ++out.wonBy[r];
        }
        out.stuck += !cleared;
        if (cleared) for (const RoomDef& room : Keep().rooms) out.missed[room.id.substr(9)] += done.count(room.id) == 0;
        out.minutes.push_back(seconds / 60);
    }
    std::sort(out.minutes.begin(), out.minutes.end());
    return out;
}

void Print(const char* name, const Played& p) {
    std::printf("== %s: %d players. %.1f runs and %.0f minutes to clear the chapter (one in ten under %.0f, half under %.0f, one in ten over %.0f), a fight %.1f s, %.2f orders and %.1f health a room, %d men fell\n", name, p.players, p.Runs(), p.Minutes(), p.At(0.1),
        p.At(0.5), p.At(0.9), p.all.seconds / p.all.fights, 1.0 * p.all.given / p.all.fights, p.all.lost / p.all.fights, p.fell);
    std::printf("  cleared by run");
    for (const int run : {1, 2, 3, 4, 5, 6, 8, 10, 12, 20, 30, 40}) std::printf("  %d: %.0f%%", run, p.Won(run));
    std::printf("\n  the lord of the castle%s, by meeting", kGenkeiIsReal ? "" : " (a coin)");
    for (const auto& [n, t] : p.tries) std::printf("  %d%s: %.0f%% of %d", n, n == 6 ? "+" : "", 100 - t.Dies(), t.fights);
    std::printf("\n  by depth, comes with, dies");
    for (const auto& [depth, t] : p.depths) std::printf("  %d: %.0f%%, %.1f%%", depth, 100 * t.health / t.fights, t.Dies());
    std::printf("\n  and dies by thirds of the way ");
    for (const auto& [from, to] : {std::pair{1, 3}, std::pair{4, 6}, std::pair{7, 9}}) std::printf("  %.1f%%", p.Depths(from, to).Dies());
    std::printf("\n  room and group seen before, by run");
    for (const auto& [run, seen] : p.repeats) if (run <= 6) std::printf("  %d: %.1f%%", run, Share(seen[1], seen[0]));
    std::printf("\n  the same room twice in a run %.1f%%, one time right after the other %.1f%%; cleared and never seen the end of", Share(p.again, p.runs), Share(p.row, p.runs));
    std::vector<std::pair<int, std::string>> missed;
    for (const auto& [room, n] : p.missed) if (n) missed.push_back({-n, room});
    std::sort(missed.begin(), missed.end());
    for (const auto& [n, room] : missed) std::printf("  %s %.0f%%", room.c_str(), Share(-n, p.players - p.stuck));
    std::printf("\n");
}
void PrintWhere(const Played& p) {
    const auto lines = [&](const std::map<std::string, Tally>& of, std::size_t most) {
        std::vector<std::pair<int, std::string>> order;
        for (const auto& [name, t] : of) order.push_back({-t.deaths, name});
        std::sort(order.begin(), order.end());
        for (std::size_t i = 0; i < order.size() && i < most; ++i) {
            const Tally& t = of.at(order[i].second);
            std::printf("  %-18s %5d fights, dies in %4.1f%%, %4.1f%% of all deaths, costs %4.1f health and %4.1f s\n", order[i].second.c_str(), t.fights, t.Dies(), Share(t.deaths, p.deaths), t.lost / t.fights, t.seconds / t.fights);
        }
    };
    std::printf("  %d deaths, %.0f%% of them behind the last door. By room:\n", p.deaths, Share(p.lord.deaths, p.deaths));
    lines(p.rooms, 99);
    std::printf("  and the ten groups with the most:\n");
    lines(p.groups, 10);
}

// ---- The bounds of DESIGN.md 1.5 ------------------------------------------------------------------------------------------------------------------------

Judge OfTheChapter(const Played& p) {
    Judge b;
    b.Mean("minutes to clear the chapter", p.Minutes(), p.MinutesError(), 0.8 * kPlannedMinutes, 1.2 * kPlannedMinutes);
    const auto won = [&](int run, double least, double most) { b.Percent("cleared by run " + std::to_string(run), p.wonBy[static_cast<std::size_t>(run)], p.players, least, most); };
    won(1, 8, 25); won(3, 35, 60); won(6, 70, 100); won(12, 95, 100);
    return b;
}
// What does not ask who stands behind the last door.
Judge OfItsRooms(const Played& p) {
    Judge b;
    if (const auto fourth = p.repeats.find(4); fourth != p.repeats.end()) b.Percent("room and group known in run 4", fourth->second[1], fourth->second[0], 0, 15);
    b.Mean("seconds of a fight", p.all.seconds / p.all.fights, 0.1, 0.8 * kPlannedFight, 1.2 * kPlannedFight);
    b.Percent("dies in a fight at depth 1", p.depths.at(1).deaths, p.depths.at(1).fights, 0, 1);
    b.Percent("dies in a fight at depth 2", p.depths.at(2).deaths, p.depths.at(2).fights, 0, 4);
    const std::array<Tally, 3> thirds{p.Depths(1, 3), p.Depths(4, 6), p.Depths(7, 9)};
    const char* const names[] = {"", "dies more at depth 4-6 than at 1-3", "dies more at depth 7-9 than at 4-6"};
    for (std::size_t i = 1; i < thirds.size(); ++i) b.Mean(names[i], thirds[i].Dies() - thirds[i - 1].Dies(), std::hypot(ErrorAt(thirds[i - 1].Dies(), thirds[i - 1].fights), ErrorAt(thirds[i].Dies(), thirds[i].fights)), 0, 100);
    for (const auto& [room, t] : p.rooms) { b.AtMost("dies in " + room, t.deaths, t.fights, 22); b.AtMost("of all deaths, in " + room, t.deaths, p.deaths, 35); }
    for (const auto& [group, t] : p.groups) b.AtMost("of all deaths, by " + group, t.deaths, p.deaths, 12);
    return b;
}

// The other chapters as their own tests have measured them; the first, whose test counts fights alone, as planned. Five hours have been asked for; DESIGN.md 1.5 allows 270 to 330 minutes.
void Compare(const Played& p) {
    struct Row { const char* name; double minutes, tenth, ninetieth, runs, one, three, six, fight, fourth; };
    const Row rows[] = {{"1, as planned", 37, 17, 63, 3.2, 25, 56, 86, 18, -1}, {"2, measured", 59, 19, 99, 4.4, 12, 41, 80, 14.1, 10.1}, {"3, measured", 61, 34, 88, 4.2, 6, 37, 90, 15.8, 14.4}, {"4, measured", 64, 30, 102, 4.3, 5, 40, 87, 16.0, 8.9},
        {"5, planned", 71, 35, 113, 4.3, 15, 44, 78, 16, 12.6}, {"5, this test", p.Minutes(), p.At(0.1), p.At(0.9), p.Runs(), p.Won(1), p.Won(3), p.Won(6), p.all.seconds / p.all.fights, p.Known(4)}};
    std::printf("== beside the other chapters, the average player\n  %-14s %8s %9s %5s   cleared by run 1, 3, 6   a fight   known in run 4\n", "chapter", "minutes", "10-90 %", "runs");
    for (const Row& r : rows) std::printf("  %-14s %8.0f %4.0f-%-4.0f %5.1f   %5.0f%% %5.0f%% %5.0f%%      %5.1f s   %s\n", r.name, r.minutes, r.tenth, r.ninetieth, r.runs, r.one, r.three, r.six, r.fight, r.fourth < 0 ? "-" : (std::to_string(r.fourth).substr(0, 4) + "%").c_str());
    const double whole = 37 + 59 + 61 + 64 + p.Minutes();
    std::printf("  the whole game: %.0f minutes, %.1f hours; 270 to 330 minutes are inside the bounds\n", whole, whole / 60);
    CHECK(kIsSlow || (whole >= 270 && whole <= 330));
}

void Average() {
    const Played p = Play(kAverage, kIsSlow ? g_players : g_players * 5 / 2);          // more of them than elsewhere: the first run stands on its bound, and 400 are too few to say on which side of it (DESIGN.md 5.4)
    Print(kAverage.same.same.level.name, p);
    PrintWhere(p);
    Compare(p);
    CHECK(p.runs > 0 && p.endless == 0);
    if (kIsSlow) return;
    const Judge rooms = OfItsRooms(p), chapter = OfTheChapter(p);
    std::printf("== the bounds of DESIGN.md 1.5\n%s  %s\n%s", rooms.text.c_str(), kGenkeiIsReal ? "and of the whole" : "and of the whole, if he is as strong as DESIGN.md 1.2 estimates", chapter.text.c_str());
    CHECK(rooms.broken.empty() && chapter.broken.empty() && p.stuck == 0);
}
void Careful() {
    const Played p = Play(kCareful, std::max(2, g_players / 2));
    Print(kCareful.same.same.level.name, p);
    CHECK(p.endless == 0);
    CHECK(kIsSlow || (p.stuck == 0 && p.Runs() < 2 && p.Won(3) >= 95));
}
// Everybody comes through in the end. Whoever does not learn his lesson in twenty runs has the hand on his shoulder by then.
void Weakest() {
    const Played p = Play(kWeakest, std::max(2, g_players / 8));
    Print(kWeakest.same.same.level.name, p);
    PrintWhere(p);
    CHECK(p.endless == 0);
    CHECK(kIsSlow || (p.Runs() > 6 && p.Won(kGivesUp) >= 90));
}

// ---- The orders, with the wounds of the rooms before --------------------------------------------------------------------------------------------------------

// The same players until the end of the chapter, with and without the baton in their hands. test_orders_play asks what an order is worth to somebody unhurt; here he pays for a bad room in the next.
void WithAndWithout(const Kind& kind, int players, double worth, double least) {
    Played p[3];
    const Baton5 ways[] = {Baton5::Never, Baton5::AsHeThinks, Baton5::Always};
    const char* const names[] = {"never gives an order", "as he thinks of it", "always thinks of it"};
    std::printf("== %s, %d players\n", kind.same.same.level.name, players);
    for (int i = 0; i < 3; ++i) {
        p[i] = Play(kind, players, ways[i]);
        const Played& one = p[i];
        std::printf("  %-22s %.2f runs, %.0f minutes, by run 3 %.0f%%, 6 %.0f%%, %d %.0f%%; %.2f orders a room, costs %.1f health, dies in %.1f%% of the rooms\n", names[i], one.Runs(), one.Minutes(), one.Won(3), one.Won(6), kGivesUp, one.Won(kGivesUp), 1.0 * one.all.given / one.all.fights, one.all.lost / one.all.fights, one.all.Dies());
        CHECK(one.endless == 0);
    }
    if (kIsSlow) return;
    CHECK(p[0].all.given == 0 && p[1].all.given > 0 && static_cast<double>(p[2].all.given) * p[1].all.fights > static_cast<double>(p[1].all.given) * p[2].all.fights);          // in each fight: who needs fewer runs gives fewer in all
    // Whoever uses them sees the end sooner, and whoever leaves the baton in his belt sees it too.
    CHECK(p[2].Runs() < p[0].Runs() * (1 - worth) && p[1].Runs() < p[0].Runs() * (1 - worth) && p[0].Won(kGivesUp) >= least);
}
// One run, twice, from the same save with the same dice: once without and once with. Whatever differs comes from the orders, except that he chooses another door when he bleeds.
void TheSameRunTwice(const Kind& kind, int players, int runsBefore) {
    struct Way { double lost = 0, came = 0; int fights = 0, deaths = 0; } way[2];
    for (int k = 1; k <= players; ++k) {
        Career before(kind, static_cast<std::uint64_t>(k) * 6113 + 29);
        before.duel = [](RunDirector&, const Profile&, const FighterDef&, BoonEffects&, const Kind&, int, std::uint64_t) { Fought out; out.came = true; out.killer = Keep().bossId; return out; };      // he never gets past him, so the chapter goes on
        for (int run = 0; run < runsBefore; ++run) before.PlayRun();
        for (int with = 0; with < 2; ++with) {
            Career one = before;
            one.baton = with ? Baton5::Always : Baton5::Never;
            const RunLog log = one.PlayRun();
            for (const Visit& v : log.visits) {
                if (v.kind == RoomKind::Boss) { ++way[with].came; continue; }
                if (!v.fight.came) continue;
                ++way[with].fights; way[with].deaths += !v.fight.won; way[with].lost += static_cast<double>(v.fight.lost);
            }
        }
    }
    const double each[] = {way[0].lost / way[0].fights, way[1].lost / way[1].fights}, less = 100 * (1 - each[1] / each[0]);
    std::printf("== %s, run %d, played twice by %d: without %.1f health a fight, dies in %.1f%%, comes to the last door in %.0f%%; with %.1f, %.1f%%, %.0f%%. %.1f%% less\n", kind.same.same.level.name, runsBefore + 1, players, each[0],
        Share(way[0].deaths, way[0].fights), Share(way[0].came, players), each[1], Share(way[1].deaths, way[1].fights), Share(way[1].came, players), less);
    CHECK(kIsSlow || (less > 15 && way[1].came >= way[0].came && way[1].deaths * way[0].fights < way[0].deaths * way[1].fights));          // deaths for each fight: who comes farther has more fights to die in
}

// ---- The tools ---------------------------------------------------------------------------------------------------------------------------------------------

void SameSeedSameCareer() {
    std::vector<double> told[2];
    for (std::vector<double>& log : told) {
        Career one(kAverage, 4242);
        for (int run = 0; run < 3; ++run) { const RunLog r = one.PlayRun(); log.push_back(r.seconds); log.push_back(r.depth); for (const Visit& v : r.visits) { log.push_back(static_cast<double>(v.fight.lost)); log.push_back(static_cast<double>(v.health)); log.push_back(v.fight.ticks); } if (r.cleared) break; }          // then the ending is told, and no new run begins before that
    }
    CHECK(told[0] == told[1] && told[0].size() > 10);
}
// The place for his own mind works: the twins stand in it, in an arena that is made with the same five things as his, and are told how many orders the player brings: never fewer than the three that he is given at the door.
struct Throne : twins::Court {
    static inline int made = 0, most = 0, fewest = 99; static inline float health = 0;
    Throne(std::uint64_t seed, const FighterDef& hero, const BossDef& def, bool marks, int ordersLeft) : twins::Court(seed, hero) { ++made; most = std::max(most, ordersLeft); fewest = std::min(fewest, ordersLeft); health = std::max(health, def.fighter.maxHealth); CHECK(marks && def.fighter.id == Keep().bossId && ordersLeft >= 0 && ordersLeft <= Keep().orders.most); }
};
twins::Habits LearnedTwins5(const Kind& kind, int met) { twins::Habits h = twins::FirstTime(); const career::Level& level = kind.same.same.level; h.eyes = {level.name, level.fastest, level.slowest, level.overlooks, std::max(3, 6 - met)}; if (met >= 1) { h.learnsEmpty = 0; h.counts = true; } if (met >= 2) h.locked = false; return h; }
void SomebodyElseInHisPlace() {
    int won = 0, fought = 0;
    for (std::uint64_t seed = 1; seed <= (kIsSlow ? 1u : 12u); ++seed) {
        Career one(kCareful, seed * 97);
        one.duel = &career5::Fight<Throne, twins::Soldier, &LearnedTwins5>;
        for (int run = 0; run < 3; ++run) {
            const RunLog log = one.PlayRun();
            if (log.visits.back().kind != RoomKind::Boss) continue;
            const Visit& last = log.visits.back();
            ++fought; won += last.fight.won;
            CHECK(last.health == last.full);                          // the wounded have bound his wounds before he goes in
            CHECK(last.fight.ticks > 300 && !last.fight.endless && last.fight.won == log.cleared && (last.fight.won ? last.fight.bossLeft <= 0 : last.fight.killer == Keep().bossId));
            CHECK(one.profile.HasFlag("flag_ch5_cleared") == log.cleared);
            if (log.cleared) break;
        }
    }
    std::printf("== with the twins in his place: %d duels, %d won; %d to %d orders left, he has %.0f health\n", fought, won, Throne::fewest, Throne::most, static_cast<double>(Throne::health));
    CHECK(Throne::made == fought && (kIsSlow || (fought > 6 && won > 0 && Throne::fewest >= Keep().orders.boss && Throne::health == Five().genkei.fighter.maxHealth)));
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    if (argc > 3) g_players = std::max(1, std::atoi(argv[3]));
    else if (kIsSlow) g_players = 2;
    if (shard.Owns(0)) Average();
    if (shard.Owns(1)) Careful();
    if (shard.Owns(2)) Weakest();
    if (shard.Owns(3)) WithAndWithout(kAverage, std::max(2, g_players / 4), 0.2, 95);
    if (shard.Owns(4)) WithAndWithout(kWeakest, std::max(2, g_players / 25), 0.2, 50);
    if (shard.Owns(5)) for (const int runs : {0, 4}) for (const Kind* kind : {&kCareful, &kAverage, &kWeakest}) TheSameRunTwice(*kind, std::max(2, g_players / 4), runs);
    if (shard.Owns(6)) { SameSeedSameCareer(); SomebodyElseInHisPlace(); }
    return Report("ch5_pacing");
}
