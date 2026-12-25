// Nobody may win by doing one thing, wherever the fight begins. Bots that only guard, dodge, run or press one button meet
// every enemy type from 3 to 10 m, next to a bot that follows the hint. test_ai_fair_gonzo.cpp does the same for the boss.
// Shards: 8
#include "Bots.h"
using namespace room;

namespace {

constexpr int kSeeds = 100;
constexpr int kReliable = kSeeds / 3;                          // winning unhurt more often than this would be a safe habit
constexpr int kNearest = 3, kFarthest = 10;                    // metres; each enemy starts up to 1 m further out

// Each type in the number that fills the smallest rooms of chapter 1, and the pairs that the bigger rooms are made of.
struct Group { const char* name; std::vector<std::string> ids; Bot answer; };
const Group kGroups[] = {
    {"3 swarmers", {kSwarmer, kSwarmer, kSwarmer}, PunishRecovery}, {"2 spear walls", {kSpear, kSpear}, TakeFlank},
    {"1 charger", {kCharger}, Sidestep}, {"2 archers", {kArcher, kArcher}, CloseBetweenShots}, {"archer and spear wall", {kArcher, kSpear}, nullptr}};

void From(const Group& g, float distance) {
    Score answer;
    if (g.answer) {
        answer = Play(g.ids, g.answer, kSeeds, 60, distance);
        std::printf("%s from %.0f m\n", g.name, static_cast<double>(distance)); Show("answers what it sees", answer);
        CHECK(answer.wins >= kSeeds * 98 / 100 && answer.lost < 15);
    }
    for (const Named& n : OneThing()) {
        const Score s = Play(g.ids, n.bot, kSeeds, 60, distance, 11, n.rank);
        if (s.flawless > kReliable) { std::printf("%s from %.0f m\n", g.name, static_cast<double>(distance)); Show(n.name, s); }
        CHECK(s.flawless <= kReliable);
        if (g.answer && n.rank == Rank::Peasant) CHECK(s.wins < kSeeds / 2 || s.lost > 1.5f * answer.lost);
        if (n.name == "only guard") CHECK(s.wins == 0 && s.lost > 50);                 // it loses, if slowly
    }
}

// The last survivor of any group fights alone. Bots that strike at openings already do what the hint says about a swarmer, so
// here only those that know a single thing count. One swarmer alone is meant to be easy: he is the cheapest enemy and no room
// of the chapter holds just one. The long weapons of a replay beat him by reach alone, the sickle and the bamboo spear do not.
void OneOnOne(const std::string& id, const Bot& answer, float distance) {
    const Score good = Play({id}, answer, kSeeds, 60, distance);
    std::printf("one %s from %.0f m\n", id.c_str(), static_cast<double>(distance)); Show("answers what it sees", good);
    CHECK(good.flawless >= kSeeds * 9 / 10);
    for (const Named& n : OneThing()) {
        if (n.name.substr(0, 5) != "only " || (id == kSwarmer && n.rank != Rank::Peasant)) continue;
        const Score s = Play({id}, n.bot, kSeeds, 60, distance, 11, n.rank);
        if (s.flawless > kReliable) Show(n.name, s);
        CHECK(s.flawless <= kReliable);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const std::pair<const std::string&, Bot> duels[] = {{kSwarmer, PunishRecovery}, {kSpear, TakeFlank}, {kCharger, Sidestep}, {kArcher, CloseBetweenShots}};
    int job = 0;
    for (int metres = kNearest; metres <= kFarthest; ++metres) {
        const float distance = static_cast<float>(metres);
        for (const Group& g : kGroups) if (shard.Owns(job++)) From(g, distance);
        for (const auto& [id, answer] : duels) if (shard.Owns(job++)) OneOnOne(id, answer, distance);
    }
    return Report("ai_fair");
}
