// Chapter 3 as a whole, as test_pacing.cpp has it for chapter 2: how many runs and minutes it takes, where they end, how much of a run has been seen before;
// and every group that somebody can meet, on the markers of the finished rooms (SourceArt/rooms), by hands that are new to the chapter and by hands that know
// it. The bounds are those of DESIGN.md 1.5 and 5.1. Players, rooms and a person's time are the model of Career3.h: what is checked here is that the parts of
// the chapter fit each other. It is no proof that the chapter is as hard, or as long, for a person.
// "test_pacing_ch3 0 10 2000" plays with 2000 players, "test_pacing_ch3 3 8 600 40" plays the fourth eighth of 40 other sets of 600 and counts how many would fail.
// Shards: 10
#include "Career3.h"
#include "Judge.h"

namespace {

using namespace career3;
using namespace judge;

constexpr double kPlannedMinutes = 68;                                // DESIGN.md 1.1
constexpr double kMeasuredFight = 16;                                 // seconds, as measured: it only shows when something drifts
constexpr double kStranger = 70, kWhoKnows = 90;                      // DESIGN.md 5.1: each group is won so often with full health and without a boon
int g_players = 600;

// ---- Many players, one after another -----------------------------------------------------------------------------------------------------

struct Tally { int fights = 0, deaths = 0; double lost = 0, seconds = 0; void Add(const built::Fought& f) { ++fights; deaths += !f.won; lost += f.lost; seconds += f.ticks / 60.0; } };
struct Played {
    int players = 0, runs = 0, deaths = 0, stuck = 0, endless = 0, hard = 0;
    int moundOpen = 0, moundCame = 0, moundDone = 0, everDone = 0;    // the first three by run, the last by player
    double squares = 0;
    std::vector<double> minutes;                                      // sorted
    std::vector<int> wonBy = std::vector<int>(61, 0);
    std::array<int, 3> lastPhase{};                                   // in which phase of the twins he died
    std::map<int, Tally> depths, tries;
    std::map<std::string, Tally> groups, rooms;
    std::map<int, std::array<int, 4>> repeats;                        // by run: fights, those with a room and a group he knows, and the same for the mound alone
    Tally all, twins;
    double Runs() const { return static_cast<double>(runs) / players; }
    double RunsError() const { return std::sqrt(std::max(squares / players - Runs() * Runs(), 0.0) / players); }
    double Minutes() const { double sum = 0; for (const double m : minutes) sum += m; return sum / players; }
    double MinutesError() const { double sum = 0; for (const double m : minutes) sum += (m - Minutes()) * (m - Minutes()); return std::sqrt(sum / players / players); }
    double At(double share) const { return minutes[static_cast<std::size_t>(share * static_cast<double>(minutes.size() - 1))]; }
    double Won(int run) const { return Share(wonBy[static_cast<std::size_t>(run)], players); }
    Tally Depths(int from, int to) const { Tally sum; for (const auto& [depth, t] : depths) if (depth >= from && depth <= to) { sum.fights += t.fights; sum.deaths += t.deaths; } return sum; }
};

Played Play(const Kind& kind, int players, int set = 0, const Taste& taste = {}) {
    Played out;
    out.players = players;
    for (int k = 1; k <= players; ++k) {
        Career one(kind, static_cast<std::uint64_t>(k + set * players) * 7717 + 13);
        one.taste = taste;
        double seconds = 0;
        int tries = 0;
        bool cleared = false, ever = false;
        const int before = out.runs;
        for (int run = 1; run <= 60 && !cleared; ++run) {
            const RunLog log = one.PlayRun();
            ++out.runs;
            seconds += log.seconds;
            out.moundOpen += log.moundOpen; out.moundDone += log.moundDone; ever = ever || log.moundDone;
            for (const Visit& v : log.visits) {
                out.endless += v.fight.endless;
                out.hard += v.kind == RoomKind::Elite || !v.risk.empty();
                out.moundCame += v.kind == RoomKind::Hidden;
                if (v.kind == RoomKind::Boss) {
                    out.deaths += !v.fight.won; out.tries[std::min(++tries, 6)].Add(v.fight); out.twins.Add(v.fight);
                    if (!v.fight.won) ++out.lastPhase[static_cast<std::size_t>(std::clamp(v.fight.phase, 0, 2))];
                }
                if (v.kind == RoomKind::Boss || !v.fight.came) continue;
                const RoomDef& room = RoomIn(All(), 2, v.room);
                for (Tally* t : {&out.depths[v.depth], &out.groups[GroupName(room, v.group)], &out.rooms[room.id.substr(9)]}) t->Add(v.fight);
                out.deaths += !v.fight.won;
                auto& again = out.repeats[run];
                ++again[0]; again[1] += v.known;                      // the mound as well: it has one group, and whoever goes there twice knows it
                if (v.kind == RoomKind::Hidden) { again[2] += 1; again[3] += v.known; continue; }
                out.all.Add(v.fight);
            }
            cleared = log.cleared;
            if (cleared) for (std::size_t r = static_cast<std::size_t>(run); r < out.wonBy.size(); ++r) ++out.wonBy[r];
        }
        out.stuck += !cleared; out.everDone += ever;
        out.minutes.push_back(seconds / 60);
        out.squares += static_cast<double>(out.runs - before) * (out.runs - before);
    }
    std::sort(out.minutes.begin(), out.minutes.end());
    return out;
}

void Print(const char* name, const Played& p) {
    std::printf("== %s: %d players. %.1f runs and %.0f minutes to clear the chapter (one in ten under %.0f, half under %.0f, one in ten over %.0f), a fight %.1f s\n", name, p.players, p.Runs(), p.Minutes(), p.At(0.1), p.At(0.5), p.At(0.9), p.all.seconds / p.all.fights);
    std::printf("  cleared by run");
    for (const int run : {1, 2, 3, 4, 5, 6, 8, 10, 12, 20, 30, 40}) std::printf("  %d: %.0f%%", run, p.Won(run));
    std::printf("\n  the twins, by meeting");
    for (const auto& [n, t] : p.tries) std::printf("  %d%s: %.0f%% of %d", n, n == 6 ? "+" : "", Share(t.fights - t.deaths, t.fights), t.fights);
    std::printf("; died in their phases %d, %d, %d\n  dies in a fight, by depth", p.lastPhase[0], p.lastPhase[1], p.lastPhase[2]);
    for (const auto& [depth, t] : p.depths) std::printf("  %d: %.1f%%", depth, Share(t.deaths, t.fights));
    std::printf("\n  and by thirds of the way ");
    for (const auto& [from, to] : {std::pair{1, 3}, std::pair{4, 6}, std::pair{7, 10}}) std::printf("  %.1f%%", Share(p.Depths(from, to).deaths, p.Depths(from, to).fights));
    std::printf("\n  room and group seen before, by run");
    for (const auto& [run, seen] : p.repeats) if (run <= 6) std::printf("  %d: %.1f%%", run, Share(seen[1], seen[0]));
    if (const auto fourth = p.repeats.find(4); fourth != p.repeats.end()) std::printf("; in the fourth without the mound %.1f%%", Share(fourth->second[1] - fourth->second[3], fourth->second[0] - fourth->second[2]));
    std::printf("\n  the mound: open in %.0f%% of the runs, entered in %.0f%%, done in %.0f%%; done by %.0f%% of the players before the twins fall\n", Share(p.moundOpen, p.runs), Share(p.moundCame, p.runs), Share(p.moundDone, p.runs), Share(p.everDone, p.players));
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
    std::printf("  %d deaths, %.0f%% of them at the hands of the twins. By room:\n", p.deaths, Share(p.twins.deaths, p.deaths));
    lines(p.rooms, 99);
    std::printf("  and the ten groups with the most:\n");
    lines(p.groups, 10);
}

Judge OfTheAverage(const Played& p) {
    Judge j;
    j.Mean("minutes to clear the chapter", p.Minutes(), p.MinutesError(), 0.8 * kPlannedMinutes, 1.2 * kPlannedMinutes);
    const auto won = [&](int run, double least, double most) { j.Percent("cleared by run " + std::to_string(run), p.wonBy[static_cast<std::size_t>(run)], p.players, least, most); };
    won(1, 8, 25); won(3, 35, 60); won(6, 70, 100); won(12, 95, 100);
    j.Mean("seconds of a fight (drift)", p.all.seconds / p.all.fights, 0.1, 0.8 * kMeasuredFight, 1.2 * kMeasuredFight);
    if (const auto fourth = p.repeats.find(4); fourth != p.repeats.end()) j.Percent("room and group known in run 4", fourth->second[1], fourth->second[0], 0, 15);
    j.Percent("dies in a fight at depth 1", p.depths.at(1).deaths, p.depths.at(1).fights, 0, 1);
    j.Percent("dies in a fight at depth 2", p.depths.at(2).deaths, p.depths.at(2).fights, 0, 4);
    const std::array<Tally, 3> thirds{p.Depths(1, 3), p.Depths(4, 6), p.Depths(7, 10)};
    const char* const names[] = {"", "dies more at depth 4-6 than at 1-3", "dies more at depth 7-10 than at 4-6"};
    for (std::size_t i = 1; i < thirds.size(); ++i) {
        const double before = Share(thirds[i - 1].deaths, thirds[i - 1].fights), now = Share(thirds[i].deaths, thirds[i].fights);
        j.Mean(names[i], now - before, std::hypot(ErrorAt(before, thirds[i - 1].fights), ErrorAt(now, thirds[i].fights)), 0, 100);
    }
    for (const auto& [room, t] : p.rooms) { j.AtMost("dies in " + room, t.deaths, t.fights, 22); j.AtMost("of all deaths, in " + room, t.deaths, p.deaths, 35); }
    for (const auto& [group, t] : p.groups) j.AtMost("of all deaths, by " + group, t.deaths, p.deaths, 12);
    return j;
}
// The mound asks to be led to a stake, and one time in several hundred this program chases the last archer round his until the clock runs out. Nowhere else may that happen.
bool EndsEverywhere(const Played& p) { return p.endless * 100 <= p.moundCame; }

void Average() {
    const Played p = Play(kAverage, g_players);
    Print(kAverage.level.name, p);
    PrintWhere(p);
    CHECK(p.runs > 0 && EndsEverywhere(p));
    if (kIsSlow) return;
    const Judge j = OfTheAverage(p);
    std::printf("== the bounds of DESIGN.md 1.5\n%s", j.text.c_str());
    CHECK(j.broken.empty());
    CHECK(p.stuck == 0);
    // Nobody has to die often before he understands the last phase: there are fewer deaths in it than players, and who meets the two for the third time beats them.
    CHECK(p.lastPhase[2] <= p.players && Share(p.tries.at(3).fights - p.tries.at(3).deaths, p.tries.at(3).fights) >= 80);
    // The hidden mound is found by most before the end, and not by everybody in every run.
    CHECK(Share(p.everDone, p.players) >= 60 && Share(p.moundDone, p.runs) <= 70);
}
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
        std::printf("  %-38s %5.1f on average, %5.1f to %5.1f\n", what.c_str(), sum / static_cast<double>(all.size()), *std::min_element(all.begin(), all.end()), *std::max_element(all.begin(), all.end()));
    }
    CHECK(bad * 20 <= sets);
}
void TheOthers() {
    const Played careful = Play(kCareful, std::max(2, g_players / 6)), weak = Play(kWeakest, std::max(2, g_players / 10));
    Print(kCareful.level.name, careful);
    Print(kWeakest.level.name, weak);
    PrintWhere(weak);
    if (kIsSlow) return;
    CHECK(careful.Runs() < 2 && careful.Won(3) >= 95 && careful.stuck == 0);
    CHECK(weak.Runs() > 8 && weak.Won(40) >= 90 && weak.stuck == 0);
}
void SlowToLearn() {
    const Played slow = Play(kSlowToLearn, std::max(2, g_players / 12));
    Print(kSlowToLearn.level.name, slow);
    CHECK(kIsSlow || slow.stuck == 0);
}
// A door that warns is a choice (DESIGN.md 1.4): whoever goes for those does not need more runs than whoever keeps away from them.
void HardRoomsPay() {
    const int some = std::max(2, g_players * 5 / 12);
    const Played avoids = Play(kAverage, some, 0, {-1}), seeks = Play(kAverage, some, 0, {1});
    for (const auto& [name, p] : {std::pair{"avoids the hard rooms", &avoids}, std::pair{"goes for them", &seeks}}) std::printf("  %-24s %.2f runs (+- %.2f), %.0f minutes, %.1f hard rooms a run\n", name, p->Runs(), p->RunsError(), p->Minutes(), static_cast<double>(p->hard) / p->runs);
    if (kIsSlow) return;
    CHECK(static_cast<double>(seeks.hard) / seeks.runs > static_cast<double>(avoids.hard) / avoids.runs + 0.5);
    CHECK(seeks.Runs() <= avoids.Runs() + kErrors * std::hypot(seeks.RunsError(), avoids.RunsError()));
}

// ---- The groups by themselves ----------------------------------------------------------------------------------------------------------

// Each fight that somebody can meet, with full health and without a boon. Where a man runs for the bell or everybody has a stake of his own, whoever knows the
// room is the person of Career3.h, who has learned that; everywhere else the one of BotsCh3.h. The mound is never fought by a stranger: it opens to nobody in his first run.
struct Judged { double wins, lost, seconds; };
template <class Make> Judged Fights(const built::Meeting& m, int fights, Make&& make) {
    Tally t;
    const FightPlan plan = built::PlanFor(m);
    for (int i = 0; i < fights; ++i) {
        const std::uint64_t seed = static_cast<std::uint64_t>(i);
        auto hands = make(seed * 7 + 1);
        t.Add(built::FightRoom(built::GroundOf(m.room->id), m.room, plan, *m.ids, ch3::Hero(120), nullptr, hands, seed * 131 + 17));
    }
    return {Share(t.fights - t.deaths, t.fights), t.lost / t.fights, t.seconds / t.fights};
}
void EachGroup(bool own, int part, int parts) {
    const int fights = kIsSlow ? 1 : own ? 150 : 60;
    Past known;
    known.runs = 8; known.bossTries = 2;
    for (const auto& [id, cost] : All().threatCosts) known.fought[id] = 8;
    const std::vector<std::string> none;
    const moon::Fencer practised = Practised(kAverage.hands, known.runs);
    std::vector<std::string> bad;
    int met = 0;
    for (const built::Meeting& m : built::Meetings()) {
        if (m.own != own || met++ % parts != part) continue;
        const bool asks = m.room->encounter.kind == EncounterKind::Bell || m.room->encounter.kind == EncounterKind::Settle;
        const Judged knows = asks ? Fights(m, fights, [&](std::uint64_t seed) { return Person(kAverage, practised, known, seed, none, nullptr); }) : Fights(m, fights, [](std::uint64_t seed) { return ch3::Knower(career::kAverage, 8, seed); });
        const bool strange = m.room->kind != RoomKind::Hidden;
        const Judged stranger = strange ? Fights(m, fights, [](std::uint64_t seed) { return ch3::Stranger(seed); }) : Judged{100, 0, 0};
        const bool wall = stranger.wins < kStranger - kErrors * ErrorAt(kStranger, fights) || knows.wins < kWhoKnows - kErrors * ErrorAt(kWhoKnows, fights);
        if (wall) bad.push_back(built::NameOf(m));
        if (own || wall) std::printf("  %-22s stranger %5.1f%%, -%5.1f, %4.1f s   who knows them %5.1f%%, -%5.1f, %4.1f s%s\n", built::NameOf(m).c_str(), stranger.wins, stranger.lost, stranger.seconds, knows.wins, knows.lost, knows.seconds, wall ? "   A WALL" : "");
    }
    CHECK(met > (own ? 30 : 80));
    CHECK(kIsSlow || bad.empty());
}

// ---- The tools ----------------------------------------------------------------------------------------------------------------------------

// The finished rooms can be read, and everybody who may stand there has a marker, on the floor and at least five metres from the way in.
void RoomsHold() {
    int rooms = 0;
    for (const RoomDef& room : Castle().rooms) {
        if (room.groups.empty()) continue;
        ++rooms;
        const built::Ground& ground = built::GroundOf(room.id);
        std::size_t most = 0;
        for (const auto& group : room.groups) most = std::max(most, group.size());
        CHECK(ground.spawns.size() >= most && ground.unknown == 0 && ground.walls.size() >= 3);
        CHECK(built::Inside(ground.walls, ground.start));
        for (const Vec2 at : ground.spawns) CHECK(built::Inside(ground.walls, at) && Length(at - ground.start) > (room.encounter.kind == EncounterKind::Settle ? 3.0f : 5.0f));          // in the mound they stand up around him
        if (moon::Has(room.ground, "cover")) CHECK(!ground.covers.empty());
    }
    CHECK(rooms == 13);
}
void SameSeedSameCareer() {
    std::vector<double> told[2];
    for (std::vector<double>& log : told) {
        Career one(kAverage, 4242);
        for (int run = 0; run < 3; ++run) { const RunLog r = one.PlayRun(); log.push_back(r.seconds); log.push_back(r.depth); for (const Visit& v : r.visits) { log.push_back(v.fight.lost); log.push_back(v.health); log.push_back(v.fight.ticks); } }
    }
    CHECK(told[0] == told[1] && told[0].size() > 10);
}
// What he learns helps him. A step that made him worse than before (he struck on and on behind the last blade, into the next string) once cost the average player a run and hid behind the mean.
void LearnsForward() {
    if (kIsSlow) return;
    for (const Kind* kind : {&kAverage, &kWeakest}) {
        double before = 0;
        for (int met = 0; met < 6; ++met) {
            const twins::Tally t = twins::Fight(twins::As(Learned(kind->level.name, kind->level.fastest, kind->level.slowest, kind->level.overlooks, met)), 1, 120);
            const double now = Share(t.wins, t.fights);
            CHECK(now >= before - 3 * ErrorAt(50, t.fights) && (met < 3 || now > 40));
            before = now;
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    if (argc > 3) g_players = std::max(1, std::atoi(argv[3]));
    else if (kIsSlow) g_players = 2;
    if (argc > 4) { Sets(std::max(1, std::atoi(argv[4])), shard); return Report("pacing_ch3"); }
    if (shard.Owns(0)) Average();
    if (shard.Owns(1)) TheOthers();
    if (shard.Owns(2)) { SlowToLearn(); RoomsHold(); SameSeedSameCareer(); LearnsForward(); }
    if (shard.Owns(3)) HardRoomsPay();
    for (int part = 0; part < 3; ++part) if (shard.Owns(4 + part)) EachGroup(true, part, 3);
    for (int part = 0; part < 3; ++part) if (shard.Owns(7 + part)) EachGroup(false, part, 3);
    return Report("pacing_ch3");
}
