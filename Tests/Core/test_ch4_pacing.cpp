// Chapter 4 as a whole, as test_pacing.cpp has it for chapter 2: how many runs and minutes it takes, where they end, how much of a run has been seen before, what the
// fire is worth at which depth, and what the ferry costs whoever stays and whoever goes. Players, rooms and a person's time are the model of Career4.h, which says what in
// it is real and what stands in for something that nobody has written yet. As long as Higaki is a coin and the monk and the drummer are stand-ins, the numbers show that the
// parts of the chapter fit each other and how long it is if the estimates hold; they say nothing about how hard it is.
// "test_ch4_pacing 0 6 2000" plays with 2000 players.
// Shards: 6
#include "BotsTwins.h"
#include "Career4.h"

// The build with the sanitizers looks for errors of memory in a few runs and proves no share; the other one does.
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HATA_PACING4_SLOW 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define HATA_PACING4_SLOW 1
#endif

namespace {

using namespace career4;

#if defined(HATA_PACING4_SLOW)
constexpr bool kSlow = true;
#else
constexpr bool kSlow = false;
#endif
constexpr double kPlannedMinutes = 70, kPlannedFight = 15.5;          // DESIGN.md 1.1 and 1.2
constexpr double kErrors = 2;                                         // a bound is broken when a number lies outside by so many standard errors: a few hundred players are off by some points by luck
int g_players = 500;

// ---- Many players, one after another ------------------------------------------------------------------------------------------------------------------

struct Tally { int fights = 0, deaths = 0; double lost = 0, seconds = 0; void Add(const Fought& f) { ++fights; deaths += !f.won; lost += static_cast<double>(f.lost); seconds += f.ticks / 60.0; } double Dies() const { return Share(deaths, fights); } };
struct Played {
    int players = 0, runs = 0, deaths = 0, stuck = 0, endless = 0;
    std::vector<double> minutes;                                      // sorted
    std::vector<int> wonBy = std::vector<int>(61, 0);
    std::map<int, Tally> depths, tries;
    std::map<std::string, Tally> groups, rooms;
    std::map<int, std::array<int, 2>> repeats;                        // by run: fights, and those with a room and a group he knows
    Tally all, lord, ferry;
    std::map<std::string, std::array<double, 3>> people;              // by who: how many of them he met, health lost to them, deaths by their hand
    int ordered = 0, boarded = 0, stayed = 0, left = 0;
    std::map<int, std::array<double, 5>> fires;                       // by the depth of the kitchen, 0 = none: runs that came to depth 8 or farther; health there; came to Higaki; cleared; sat at the fire
    double Runs() const { return static_cast<double>(runs) / players; }
    double Minutes() const { double sum = 0; for (const double m : minutes) sum += m; return sum / players; }
    double MinutesError() const { double sum = 0; for (const double m : minutes) sum += (m - Minutes()) * (m - Minutes()); return std::sqrt(sum / players / players); }
    double At(double share) const { return minutes[static_cast<std::size_t>(share * static_cast<double>(minutes.size() - 1))]; }
    double Won(int run) const { return Share(wonBy[static_cast<std::size_t>(run)], players); }
    Tally Depths(int from, int to) const { Tally sum; for (const auto& [depth, t] : depths) if (depth >= from && depth <= to) { sum.fights += t.fights; sum.deaths += t.deaths; } return sum; }
    double Known(int run) const { const auto it = repeats.find(run); return it == repeats.end() ? 0 : Share(it->second[1], it->second[0]); }
};

template <class Shape> Played Play(const Kind& kind, int players, int set, Shape&& shape, const RunContent& content = All()) {
    Played out;
    out.players = players;
    for (int k = 1; k <= players; ++k) {
        Career one(kind, static_cast<std::uint64_t>(k + set * players) * 7717 + 13, content);
        shape(one);
        double seconds = 0;
        int tries = 0;
        bool cleared = false;
        for (int run = 1; run <= 60 && !cleared; ++run) {
            const RunLog log = one.PlayRun();
            ++out.runs;
            seconds += log.seconds;
            bool cameFar = false, door = false;
            for (const Visit& v : log.visits) {
                out.endless += v.fight.endless;
                if (v.depth >= 8 && !cameFar) { cameFar = true; auto& fire = out.fires[log.kitchen]; ++fire[0]; fire[1] += static_cast<double>(v.health / v.full); }
                if (v.kind == RoomKind::Boss) { door = true; out.deaths += !v.fight.won; out.tries[std::min(++tries, 6)].Add(v.fight); out.lord.Add(v.fight); }
                if (v.kind == RoomKind::Boss || !v.fight.came) continue;
                const RoomDef& room = RoomIn(content, 3, v.room);
                for (Tally* t : {&out.depths[v.depth], &out.groups[GroupName(room, v.group)], &out.rooms[room.id.substr(9)], &out.all}) t->Add(v.fight);
                if (room.encounter.kind == EncounterKind::Rearguard) { out.ferry.Add(v.fight); out.ordered += v.fight.ordered; out.boarded += v.fight.boarded; out.stayed += v.fight.well; out.left += v.fight.left; }
                for (const std::string& id : v.enemies) ++out.people[id][0];
                for (const auto& [id, lost] : v.fight.hurt) out.people[id][1] += static_cast<double>(lost);
                if (!v.fight.won) ++out.people[v.fight.killer][2];
                out.deaths += !v.fight.won;
                auto& again = out.repeats[run];
                ++again[0]; again[1] += v.known;
            }
            auto& fire = out.fires[log.kitchen];
            fire[2] += door; fire[3] += log.cleared; ++fire[4];
            cleared = log.cleared;
            if (cleared) for (std::size_t r = static_cast<std::size_t>(run); r < out.wonBy.size(); ++r) ++out.wonBy[r];
        }
        out.stuck += !cleared;
        out.minutes.push_back(seconds / 60);
    }
    std::sort(out.minutes.begin(), out.minutes.end());
    return out;
}
Played Play(const Kind& kind, int players, int set = 0) { return Play(kind, players, set, [](Career&) {}); }

void Print(const char* name, const Played& p) {
    std::printf("== %s: %d players. %.1f runs and %.0f minutes to clear the chapter (one in ten under %.0f, half under %.0f, one in ten over %.0f), a fight %.1f s\n", name, p.players, p.Runs(), p.Minutes(), p.At(0.1), p.At(0.5), p.At(0.9), p.all.seconds / p.all.fights);
    std::printf("  cleared by run");
    for (const int run : {1, 2, 3, 4, 5, 6, 8, 10, 12, 20, 30, 40}) std::printf("  %d: %.0f%%", run, p.Won(run));
    std::printf("\n  Higaki%s, by meeting", kHigakiIsReal ? "" : " (a coin)");
    for (const auto& [n, t] : p.tries) std::printf("  %d%s: %.0f%% of %d", n, n == 6 ? "+" : "", 100 - t.Dies(), t.fights);
    std::printf("\n  dies in a fight, by depth");
    for (const auto& [depth, t] : p.depths) std::printf("  %d: %.1f%%", depth, t.Dies());
    std::printf("\n  and by thirds of the way ");
    for (const auto& [from, to] : {std::pair{1, 3}, std::pair{4, 6}, std::pair{7, 10}}) std::printf("  %.1f%%", p.Depths(from, to).Dies());
    std::printf("\n  room and group seen before, by run");
    for (const auto& [run, seen] : p.repeats) if (run <= 6) std::printf("  %d: %.1f%%", run, Share(seen[1], seen[0]));
    std::printf("\n  the ferry: %d times, he says it himself in %.0f%%, all six on board %.0f%%, he goes before that %.0f%%, dies there %.1f%%, costs %.0f health\n", p.ferry.fights, Share(p.ordered, p.ferry.fights), Share(p.stayed, p.ferry.fights), Share(p.left, p.ferry.fights), p.ferry.Dies(), p.ferry.lost / std::max(1, p.ferry.fights));
    std::printf("  the fire: ");
    for (const auto& [depth, f] : p.fires) std::printf(" %s %d: %.0f runs, comes to depth 8 with %.0f%% of his health, to the lord %.0f%%, clears %.0f%%;", depth ? "at" : "none", depth, f[4], 100 * f[1] / std::max(1.0, f[0]), Share(f[2], f[4]), Share(f[3], f[4]));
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
    std::printf("  %d deaths, %.0f%% of them at the hands of Higaki. By room:\n", p.deaths, Share(p.lord.deaths, p.deaths));
    lines(p.rooms, 99);
    std::printf("  and the ten groups with the most:\n");
    lines(p.groups, 10);
    std::printf("  who does it:");
    for (const auto& [id, t] : p.people) std::printf("  %s %.0f met, %.1f health each, %.0f%% of the deaths;", id.substr(id.find('_') + 1).c_str(), t[0], t[1] / std::max(1.0, t[0]), Share(t[2], p.deaths - p.lord.deaths));
    std::printf("\n");
}

// ---- The bounds of DESIGN.md 1.5 ------------------------------------------------------------------------------------------------------------------------

struct Bounds {
    std::vector<std::string> broken;
    std::string text;
    void Say(const std::string& what, double value, double least, double most, double errorLow, double errorHigh) {
        const double room = std::min((value - least) / errorLow, (most - value) / errorHigh);
        char line[240];
        std::snprintf(line, sizeof line, "  %-34s %5.1f, may be %g to %g: %s\n", what.c_str(), value, least, most, room < -kErrors ? "BROKEN" : room < 0 ? "outside, but that can be luck" : room < kErrors ? "inside, but close" : "inside");
        text += line;
        if (room < -kErrors) broken.push_back(what);
    }
    void Percent(const std::string& what, double part, double whole, double least, double most) { Say(what, Share(part, whole), least, most, ErrorAt(least, whole), ErrorAt(most, whole)); }
    void Mean(const std::string& what, double value, double error, double least, double most) { Say(what, value, least, most, error, error); }
    void AtMost(const std::string& what, double part, double whole, double most) { if (Share(part, whole) > most) Percent(what, part, whole, 0, most); }       // quiet as long as it holds
};
// What has to hold whoever thinks for the enemies: it does not repeat itself. How long it is can only be asked of people who are finished: `length`.
Bounds OfTheChapter(const Played& p, bool length) {
    Bounds b;
    if (length) b.Mean("minutes to clear the chapter", p.Minutes(), p.MinutesError(), 0.8 * kPlannedMinutes, 1.2 * kPlannedMinutes);
    if (const auto fourth = p.repeats.find(4); fourth != p.repeats.end()) b.Percent("room and group known in run 4", fourth->second[1], fourth->second[0], 0, 15);
    return b;
}
// And what only the real brains can answer. Nobody is asked for it before kHigaki is his own mind: till then it is printed and nothing more.
Bounds OfTheBrains(const Played& p) {
    Bounds b;
    const auto won = [&](int run, double least, double most) { b.Percent("cleared by run " + std::to_string(run), p.wonBy[static_cast<std::size_t>(run)], p.players, least, most); };
    won(1, 8, 25); won(3, 35, 60); won(6, 70, 100); won(12, 95, 100);
    b.Mean("seconds of a fight", p.all.seconds / p.all.fights, 0.1, 0.8 * kPlannedFight, 1.2 * kPlannedFight);
    b.Percent("dies in a fight at depth 1", p.depths.at(1).deaths, p.depths.at(1).fights, 0, 1);
    b.Percent("dies in a fight at depth 2", p.depths.at(2).deaths, p.depths.at(2).fights, 0, 4);
    const std::array<Tally, 3> thirds{p.Depths(1, 3), p.Depths(4, 6), p.Depths(7, 10)};
    const char* const names[] = {"", "dies more at depth 4-6 than at 1-3", "dies more at depth 7-10 than at 4-6"};
    for (std::size_t i = 1; i < thirds.size(); ++i) b.Mean(names[i], thirds[i].Dies() - thirds[i - 1].Dies(), std::hypot(ErrorAt(thirds[i - 1].Dies(), thirds[i - 1].fights), ErrorAt(thirds[i].Dies(), thirds[i].fights)), 0, 100);
    for (const auto& [room, t] : p.rooms) { b.AtMost("dies in " + room, t.deaths, t.fights, 22); b.AtMost("of all deaths, in " + room, t.deaths, p.deaths, 35); }
    for (const auto& [group, t] : p.groups) b.AtMost("of all deaths, by " + group, t.deaths, p.deaths, 12);
    return b;
}

// The other chapters as they stand in DESIGN.md 1.1 and 1.2: the first as planned (its programs won 25, 56 and 86 % by run 1, 3 and 6), the second and the third as their own tests have measured
// them (test_pacing, and test_pacing_ch3 of feat/ch3-balance), the fifth as planned. Five hours are what has been asked for; DESIGN.md 1.5 allows 270 to 330 minutes.
void Compare(const Played& p, bool length) {
    struct Row { const char* name; double minutes, tenth, ninetieth, runs, one, three, six, fight, fourth; };
    const Row rows[] = {{"1, as planned", 37, 17, 63, 3.2, 25, 56, 86, 18, -1}, {"2, measured", 59, 19, 99, 4.4, 12, 41, 80, 14.1, 10.1}, {"3, measured", 61, 34, 88, 4.2, 6, 37, 90, 15.8, 14.4},
        {"4, planned", 70, 30, 115, 4.6, 15, 44, 78, 15.5, 8.2}, {"4, this test", p.Minutes(), p.At(0.1), p.At(0.9), p.Runs(), p.Won(1), p.Won(3), p.Won(6), p.all.seconds / p.all.fights, p.Known(4)}, {"5, as planned", 71, 35, 113, 4.3, 15, 44, 78, 16, 12.6}};
    std::printf("== beside the other chapters, the average player\n  %-14s %8s %9s %5s   cleared by run 1, 3, 6   a fight   known in run 4\n", "chapter", "minutes", "10-90 %", "runs");
    for (const Row& r : rows) std::printf("  %-14s %8.0f %4.0f-%-4.0f %5.1f   %5.0f%% %5.0f%% %5.0f%%      %5.1f s   %s\n", r.name, r.minutes, r.tenth, r.ninetieth, r.runs, r.one, r.three, r.six, r.fight, r.fourth < 0 ? "-" : (std::to_string(r.fourth).substr(0, 4) + "%").c_str());
    const double whole = 37 + 59 + 61 + p.Minutes() + 71;
    std::printf("  the whole game: %.0f minutes, %.1f hours; asked for are 5 hours, and 270 to 330 minutes are inside the bounds\n", whole, whole / 60);
    CHECK(kSlow || !length || (whole >= 270 && whole <= 330));
}

void Average() {
    const Played p = Play(kAverage, g_players);
    Print(kAverage.same.level.name, p);
    PrintWhere(p);
    Compare(p, kHigakiIsReal);
    CHECK(p.runs > 0 && p.endless == 0);
    if (kSlow) return;
    const Bounds always = OfTheChapter(p, kHigakiIsReal), later = OfTheBrains(p);
    if (!kHigakiIsReal) std::printf("== %.0f minutes; planned are %.0f. Not asked for as long as Higaki is a coin\n", p.Minutes(), kPlannedMinutes);
    std::printf("== the bounds of DESIGN.md 1.5\n%s  %s\n%s", always.text.c_str(), kHigakiIsReal ? "and" : "and, not asked for as long as Higaki is a coin:", later.text.c_str());
    CHECK(always.broken.empty() && p.stuck == 0);
    CHECK(!kHigakiIsReal || later.broken.empty());
}
// The same rooms with people who are known to be fair: what is wrong here is wrong with the order of the rooms or with the deck, and no brain will mend it.
void WithPeopleOneKnows() {
    const Played p = Play(kAverage, g_players, 0, [](Career& one) { one.cast = Known(); });
    Print("average, a swordsman for the monk and a spear for the drummer", p);
    PrintWhere(p);
    Compare(p, false);
    CHECK(p.endless == 0);
    if (kSlow) return;
    const Bounds always = OfTheChapter(p, false), later = OfTheBrains(p);          // nor how long they take: with a swordsman and a spear in their places it is an easier chapter, and Average() asks the real one
    std::printf("== the bounds of DESIGN.md 1.5\n%s  and, not asked for: these are not the people of the chapter\n%s", always.text.c_str(), later.text.c_str());
    CHECK(always.broken.empty() && p.stuck == 0);
}
void TheOthers() {
    const Played careful = Play(kCareful, std::max(2, g_players / 6)), weak = Play(kWeakest, std::max(2, g_players / 10));
    Print(kCareful.same.level.name, careful);
    Print(kWeakest.same.level.name, weak);
    PrintWhere(weak);
    CHECK(careful.endless == 0 && weak.endless == 0);
    if (kSlow) return;
    // Everybody comes through in the end, the better one sooner. How soon, 1.5 asks of the real people only.
    CHECK(careful.stuck == 0 && weak.stuck == 0 && weak.Runs() > careful.Runs() && careful.Won(3) >= 80);
    CHECK(!kHigakiIsReal || (careful.Runs() < 2 && careful.Won(3) >= 95 && weak.Won(40) >= 90));
}

// ---- The fire --------------------------------------------------------------------------------------------------------------------------------------------

// The rooms of the game with the kitchen and the meeting at other depths.
RunContent With(int kitchenFrom, int kitchenTo, int meetingFrom, int meetingTo) {
    JsonValue file = Placeholder4("run/chapter4.json");
    const auto member = [](JsonValue& of, std::string_view name) -> JsonValue& { for (auto& [key, value] : of.object) if (key == name) return value; CHECK(false); return of; };
    for (JsonValue& room : member(member(file, "chapters").array.at(0), "rooms").array) {
        const std::string id = room.Find("id")->string;
        if (id != "room_ch4_field_kitchen" && id != "room_ch4_night_meeting") continue;
        const bool fire = id == "room_ch4_field_kitchen";
        member(room, "depthMin").number = fire ? kitchenFrom : meetingFrom;
        member(room, "depthMax").number = fire ? kitchenTo : meetingTo;
    }
    RunContent content;
    Good(LoadFour(Four().catalog, file, content));
    return content;
}
void TheFire() {
    struct Way { const char* name; int from, to, meets, till; };
    for (const Way& way : {Way{"the kitchen 5 to 7, the meeting 6 (as it was)", 5, 7, 6, 6}, Way{"the kitchen 5 to 7, the meeting 6 to 7 (as it is)", 5, 7, 6, 7}, Way{"the kitchen always at 5", 5, 5, 6, 6}, Way{"the kitchen at 6, the meeting at 7", 6, 6, 7, 7}, Way{"the kitchen always at 7", 7, 7, 6, 6}}) {
        const RunContent content = With(way.from, way.to, way.meets, way.till);
        const Played p = Play(kAverage, std::max(2, g_players / 4), 0, [](Career&) {}, content);
        std::printf("== %s: %.2f runs, %.0f minutes, dies by thirds %.1f %.1f %.1f%%, at depth 5 to 8 %.1f %.1f %.1f %.1f%%, known in run 4 %.1f%%\n ", way.name, p.Runs(), p.Minutes(), p.Depths(1, 3).Dies(), p.Depths(4, 6).Dies(), p.Depths(7, 10).Dies(), p.Depths(5, 5).Dies(), p.Depths(6, 6).Dies(), p.Depths(7, 7).Dies(), p.Depths(8, 8).Dies(), p.Known(4));
        for (const auto& [depth, f] : p.fires) std::printf(" %s %d: %.0f runs, comes to depth 8 with %.0f%%, to the lord %.0f%%;", depth ? "fire at" : "no fire", depth, f[4], 100 * f[1] / std::max(1.0, f[0]), Share(f[2], f[4]));
        std::printf("\n");
    }
}

// ---- The ferry -------------------------------------------------------------------------------------------------------------------------------------------

void StaysOrGoes() {
    struct Way { const char* name; AtFerry ferry; };
    for (const Way& way : {Way{"stays to the end", {150, 99, 0}}, Way{"goes when he is nearly down", {150, 99, 0.25f}}, Way{"goes after three", {150, 3, 0}}, Way{"goes at once", {0, 0, 0}}, Way{"never presses the key", {-1, 99, 0}}}) {
        const Played p = Play(kAverage, std::max(2, g_players / 4), 0, [&](Career& one) { one.ferry = way.ferry; });
        std::printf("== %-28s %.2f runs, %.1f minutes; the ferry: %4d times, dies there %4.1f%%, costs %3.0f health and %4.1f s, %.1f of six on board, all six %3.0f%%; dies at depth 10 %.1f%%\n", way.name, p.Runs(), p.Minutes(), p.ferry.fights, p.ferry.Dies(), p.ferry.lost / std::max(1, p.ferry.fights), p.ferry.seconds / std::max(1, p.ferry.fights), static_cast<double>(p.boarded) / std::max(1, p.ferry.fights), Share(p.stayed, p.ferry.fights), p.Depths(10, 10).Dies());
        CHECK(p.endless == 0);
    }
}

// ---- The tools ---------------------------------------------------------------------------------------------------------------------------------------------

void SameSeedSameCareer() {
    std::vector<double> told[2];
    for (std::vector<double>& log : told) {
        Career one(kAverage, 4242);
        for (int run = 0; run < 3; ++run) { const RunLog r = one.PlayRun(); log.push_back(r.seconds); log.push_back(r.depth); for (const Visit& v : r.visits) { log.push_back(static_cast<double>(v.fight.lost)); log.push_back(static_cast<double>(v.health)); log.push_back(v.fight.ticks); } if (r.cleared) break; }          // his career is over then, and a run more would not begin
    }
    CHECK(told[0] == told[1] && told[0].size() > 10);
}
// The place for Higaki's mind works: the twins stand in it, with a mind of their own.
twins::Habits LearnedTwins(const Kind& kind, int met) { twins::Habits h = twins::FirstTime(); const career::Level& level = kind.same.level; h.eyes = {level.name, level.fastest, level.slowest, level.overlooks, std::max(3, 6 - met)}; if (met >= 1) { h.learnsEmpty = 0; h.counts = true; } if (met >= 2) h.locked = false; return h; }
void SomebodyElseInHisPlace() {
    int won = 0, fought = 0;
    for (std::uint64_t seed = 1; seed <= (kSlow ? 1u : 12u); ++seed) {
        Career one(kCareful, seed * 97);
        one.duel = &career4::Fight<twins::Court, twins::Soldier, &LearnedTwins>;
        for (int run = 0; run < 3; ++run) {
            const RunLog log = one.PlayRun();
            if (log.visits.back().kind != RoomKind::Boss) continue;
            const Fought& duel = log.visits.back().fight;
            ++fought; won += duel.won;
            CHECK(duel.ticks > 300 && !duel.endless && duel.won == log.cleared && (duel.won ? duel.bossLeft <= 0 : duel.killer == Red().bossId));
            CHECK(one.profile.HasFlag("flag_ch4_cleared") == log.cleared || !log.cleared);
            if (log.cleared) break;
        }
    }
    std::printf("== with the twins in his place: %d duels, %d won\n", fought, won);
    CHECK(kSlow || (fought > 6 && won > 0));
}

// The average player of chapter 4 is the average player of chapter 3, or the two chapters cannot be compared: against people of chapters 1 to 3 the two fight the same fight, to the
// tick. Once they did not. The man of chapter 3 dodges while his own blade is still out and the one of chapter 4 stood there with his guard asked for: that alone was 1.2 runs.
template <class Man> struct Watched {
    Man man;
    int* late;                                                        // dodges out of his own blow
    Command operator()(Sim& s) { const Command c = man(s); *late += c.kind == CommandKind::Dodge && s.Hero().phase == Phase::Recovery; return c; }
};
void SameManAsBefore() {
    const Past past;
    const RoomDef& room = RoomIn(All(), 3, "room_ch4_horse_fence");
    int late = 0, won = 0, fights = 0;
    for (const Kind* kind : {&kCareful, &kAverage, &kWeakest}) for (const std::vector<std::string>& group : room.groups) for (std::uint64_t seed = 1; seed <= (kSlow ? 1u : 12u); ++seed) {
        FightPlan plan;
        plan.enemies = group;
        int before = 0, now = 0;
        Watched<career3::Person> third{career3::Person(kind->same, kind->same.hands, past, seed, {}, nullptr), &before};
        Watched<Retainer> fourth{Retainer(*kind, kind->same.hands, past, seed, {}, nullptr), &now};
        const Fought a = FightRoom(PlaceOf(room.id), &room, plan, group, Bearer(40), nullptr, third, seed * 131), b = FightRoom(PlaceOf(room.id), &room, plan, group, Bearer(40), nullptr, fourth, seed * 131);
        CHECK(a.ticks == b.ticks && a.lost == b.lost && a.won == b.won && before == now);
        late += now; won += b.won; ++fights;
    }
    CHECK(kSlow || (late > fights / 4 && won > 0 && won < fights));
    std::printf("== the man of chapter 3 and the man of chapter 4: %d fights, the same to the tick; %d dodges out of a blow of his own\n", fights, late);
}
// Somebody stands still behind a wall of carts that is open on the far side only. Whoever walks straight at him walks for ever; after a quarter of a minute he goes round.
void HeFindsTheWayRound() {
    career::Place place;
    place.edge = 11.0f;
    place.start = {-6, 0};
    place.spawns = {{3, 0}};
    for (const Vec2 at : {Vec2{1, -2.4f}, Vec2{1, -1.2f}, Vec2{1, 0}, Vec2{1, 1.2f}, Vec2{1, 2.4f}, Vec2{2.2f, -2.8f}, Vec2{2.2f, 2.8f}, Vec2{3.4f, -2.8f}, Vec2{3.4f, 2.8f}}) place.covers.push_back({at, 0.7f, 0});
    for (const bool goes : {false, true}) {
        Field s(place, 7, Bearer(), 1);
        s.thinker = [](Sim&, Actor&) { return Command{}; };
        s.Enter("enemy_drummer", false);
        GoesRound round;
        Tick there = 0;
        while (!there && s.world.Now() < 2400) {
            const Vec2 to = s.enemies.empty() ? Vec2{} : s.world.Find(s.enemies.back().id)->position - s.Hero().position;
            if (Length(to) < 1.5f) there = s.world.Now();
            const Command straight = Run(to);
            StepRoom(s, goes ? round(s, straight) : straight);
        }
        CHECK(goes ? there > 900 && there < 1500 : there == 0);
        if (goes) std::printf("== round the carts: there after %d ticks\n", there);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    if (argc > 3) g_players = std::max(1, std::atoi(argv[3]));
    else if (kSlow) g_players = 2;
    if (shard.Owns(0)) Average();
    if (shard.Owns(1)) WithPeopleOneKnows();
    if (shard.Owns(5)) TheOthers();
    if (shard.Owns(2)) TheFire();
    if (shard.Owns(3)) StaysOrGoes();
    if (shard.Owns(4)) { SameManAsBefore(); HeFindsTheWayRound(); SameSeedSameCareer(); SomebodyElseInHisPlace(); }
    return Report("ch4_pacing");
}
