// Whole runs of chapter 1 without the engine: is it possible, does it ask for skill, and is every room and boon worth its place?
// The players are programs (see Chapter.h), so every number here is an estimate for comparing data, not a forecast and not play
// time. "test_chapter 0 1 1000" plays everything with 1000 players instead of the few that keep the test quick.
// Shards: 8
#include "Chapter.h"
#include <map>

namespace {

using namespace chapter;

constexpr int kRuns = 12;                      // attempts before a player gives up

struct Expected { const Skill& skill; int firstLow, firstHigh, thirdLow, lastLow; };   // percent of players who have won by run 1, 3 and 12
const Expected kLevels[] = {{kPerfect, 85, 100, 97, 100}, {kLate, 70, 98, 95, 100}, {kMiddling, 10, 45, 35, 85}, {kWeak, 0, 10, 0, 0}};

struct RoomTally { int visits = 0, deaths = 0, silent = 0; double lost = 0, seconds = 0; };

void Level(const Expected& level, int players) {
    std::map<std::string, RoomTally> rooms;
    std::vector<int> wonOn(kRuns + 1);
    int runs = 0, wins = 0, bossTries = 0, endless = 0;
    double seconds = 0;
    for (int k = 1; k <= players; ++k) {
        Player player(level.skill, static_cast<std::uint64_t>(k));
        for (int run = 1; run <= kRuns; ++run) {
            const RunLog log = player.PlayRun();
            ++runs; seconds += log.fightTicks / 60.0;
            for (const Visit& v : log.visits) {
                RoomTally& room = rooms[v.room];
                ++room.visits; room.deaths += !v.fight.won; room.silent += v.first && v.silent; room.lost += static_cast<double>(v.fight.lost); room.seconds += v.fight.ticks / 60.0;
                endless += v.fight.endless; bossTries += v.room == "room_ch1_gonzo_camp";
            }
            if (log.cleared) { ++wins; ++wonOn[static_cast<std::size_t>(run)]; break; }
        }
    }
    const auto by = [&](int run) { int n = 0; for (int i = 1; i <= run; ++i) n += wonOn[static_cast<std::size_t>(i)]; return n * 100 / players; };
    std::printf("%s: %d players. Won by run 1: %d%%, 3: %d%%, 6: %d%%, %d: %d%%. Gonzo met in %d%% of runs and beaten in %d%% of those. %.0f s of fighting per run (a program's time, not play time)\n",
        level.skill.name, players, by(1), by(3), by(6), kRuns, by(kRuns), bossTries * 100 / runs, bossTries ? wins * 100 / bossTries : 0, seconds / runs);
    for (const auto& [id, r] : rooms) std::printf("  %-26s visits %5d  deaths %3d%%  health lost %4.1f  %5.1f s\n", id.c_str(), r.visits, r.deaths * 100 / r.visits, r.lost / r.visits, r.seconds / r.visits);
    CHECK(by(1) >= level.firstLow && by(1) <= level.firstHigh && by(3) >= level.thirdLow && by(kRuns) >= level.lastLow);
    CHECK(endless == 0 && bossTries > 0);
    for (const RoomDef& room : Content().chapters[0].rooms) {
        const RoomTally& r = rooms[room.id];
        CHECK(r.visits > 0);                                                             // every room can come up, the dry well included
        CHECK(r.silent == 0);                                                            // and has something to say the first time
        if (room.enemies.empty() || room.kind == RoomKind::Boss || r.visits < 40) continue;
        CHECK(r.lost / r.visits > 1);                                                    // no fight is a formality,
        if (&level.skill == &kMiddling) CHECK(r.deaths * 100 / r.visits <= 35);          // and none is where most runs end
    }
}

// Whoever knows only one thing does not reach the end, whatever boons he is offered and whichever weapon a replay gives him.
void Habits(int players) {
    for (const Named& habit : OneThing()) {
        int wins = 0; double depth = 0;
        for (int k = 1; k <= players; ++k) {
            Player player(kPerfect, static_cast<std::uint64_t>(k), Style::Counter, habit.bot);
            player.profile.rank = habit.rank;
            const RunLog log = player.PlayRun();
            wins += log.cleared; depth += log.depth;
        }
        std::printf("  %-32s wins %d of %d, falls in room %.1f\n", habit.name.c_str(), wins, players, depth / players);
        CHECK(wins == 0);
    }
}

// What a boon is worth to a player who fights the way it rewards: rooms further, with the same seeds and no other boon but the
// one it builds on.
struct Suits { const char* boon; Style style; Rank rank = Rank::Peasant; };
const Suits kSuits[] = {
    {"boon_shadow_counter", Style::Reach}, {"boon_backstab", Style::Reach}, {"boon_dust_veil", Style::Counter}, {"boon_afterimage", Style::Reach}, {"boon_second_step", Style::Reach}, {"boon_harvest_step", Style::Reach}, {"boon_shadow_stitch", Style::Reach},
    {"boon_spear_tip", Style::Reach}, {"boon_rooted", Style::Reach, Rank::Ashigaru}, {"boon_follow_through", Style::Press}, {"boon_pinning", Style::Reach}, {"boon_skewer", Style::Reach}, {"boon_split_guard", Style::Spend},
    {"boon_brace_riposte", Style::Counter, Rank::Ashigaru}, {"boon_brace_advance", Style::Counter, Rank::Ashigaru}, {"boon_brace_shock", Style::Counter, Rank::Ashigaru},
    {"boon_last_ember", Style::Press}, {"boon_grudge_mark", Style::Press}, {"boon_ferry_coin", Style::Counter}, {"boon_borrowed_breath", Style::Reach}, {"boon_corpse_fire", Style::Reach}, {"boon_blood_rush", Style::Reach}, {"boon_shared_wound", Style::Press},
    {"boon_jizo_bib", Style::Counter}, {"boon_jizo_lantern", Style::Counter}, {"boon_jizo_names", Style::Press}};

double Reached(const Suits& suits, const std::vector<std::string>& boons, int players) {
    double rooms = 0;
    for (int k = 1; k <= players; ++k) {
        Player player(kMiddling, static_cast<std::uint64_t>(k), suits.style);
        player.profile.rank = suits.rank;
        const RunLog log = player.PlayRun(boons, false);
        rooms += log.cleared ? 10 : log.depth;
    }
    return rooms / players;
}
void Worth(const Suits& suits, int players) {
    std::vector<std::string> boons = Boon(Content(), suits.boon).requires_;
    const double without = Reached(suits, boons, players);
    boons.push_back(suits.boon);
    const double worth = Reached(suits, boons, players) - without;
    std::printf("  %-22s %-8s %+.2f rooms\n", suits.boon, kStyleNames[static_cast<int>(suits.style)], worth);
    CHECK(worth > 0.04 && worth < 3);                                                    // no dead weight, and none that wins by itself
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int more = argc > 3 ? std::max(1, std::atoi(argv[3])) : 0;
    int job = 0;
    for (const Expected& level : kLevels) if (shard.Owns(job++)) Level(level, more ? more : 150);
    if (shard.Owns(job++)) Habits(more ? more : 40);
    CHECK(std::size(kSuits) == Content().boons.size());
    for (const Suits& suits : kSuits) if (shard.Owns(job++)) Worth(suits, more ? more : 300);
    return Report("chapter");
}
