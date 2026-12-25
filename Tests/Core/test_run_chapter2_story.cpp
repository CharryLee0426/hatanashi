// The run and the script of chapter 2 together, through the calls that the engine makes: the first ten failures always bring something
// new to the ferry, and everybody has words for what really happened. DESIGN.md 1.4 and 8.4, row W2.
// Shards: 4
#include "Shipped2.h"
#include <set>
using namespace shipped;

namespace {

constexpr int kPlayers = 1000, kFailures = 10;
const std::vector<LineDef>& Lines() {
    static const std::vector<LineDef> lines = [] { std::vector<LineDef> all = Script(); Good(LoadLines(Parse(ReadData("narrative/chapter2.json")), all)); return all; }();
    return lines;
}
// The selector looks at every line, so each scene gets a list of its own: no talk goes on in another scene.
const std::vector<LineDef>& Of(const std::string& scene) {
    static std::vector<std::pair<std::string, std::vector<LineDef>>> lists;
    for (const auto& [name, list] : lists) if (name == scene) return list;
    std::vector<LineDef>& list = lists.emplace_back(scene, std::vector<LineDef>{}).second;
    for (const LineDef& line : Lines()) if (line.scene == scene) list.push_back(line);
    return list;
}
struct Heard { int helped = 0, veterans = 0, own = 0, barks = 0, doors = 0, left = 0; } heard;

bool Say(Profile& profile, const RunSummary& last, const char* scene, std::vector<const LineDef*>* out = nullptr) {
    const auto shown = SelectScene(Of(scene), profile, last, scene);
    MarkSeen(shown, profile);
    if (out) *out = shown;
    return !shown.empty() && !shown.front()->repeatable;
}

void Player(std::uint64_t seed) {
    Rng dice(seed * 31 + 7);
    Profile profile = Ashigaru();
    for (const char* met : {"flag_met_nun", "flag_met_yoichi", "flag_met_kahei"}) if (dice.Below(4)) profile.SetFlag(met);
    RunDirector director(Both(), profile);
    const bool help = dice.Below(4) != 0, talks = dice.Below(2) == 0;
    const int skill = static_cast<int>(dice.Below(4));
    for (int fail = 1; fail <= kFailures; ++fail) {
        director.SetBaseHealth(110, help ? HelpingHand(Both(), profile, "ch2") : 0.0f);
        CHECK(director.Begin("ch2", dice.Next()).ok);
        (void)Say(profile, profile.lastRun, "intro");
        const int last = std::min(10, 1 + static_cast<int>(dice.Below(4)) + 2 * skill);
        bool beaten = false;
        for (int depth = 1; depth <= last; ++depth) {
            const auto doors = director.Doors();
            const RoomChoice door = doors[dice.Below(static_cast<std::uint32_t>(doors.size()))];
            CHECK(director.Enter(door.roomId).ok);
            (void)Say(profile, profile.lastRun, "room_enter");
            const FightPlan plan = director.Plan();
            const bool falls = depth == last;
            if (plan.veteran >= 0) {
                const bool his = plan.enemies[static_cast<std::size_t>(plan.veteran)] == profile.lastRun.killedBy;
                RunSummary before = profile.lastRun;
                if (!his) before.killedBy.clear();
                std::vector<const LineDef*> shown;
                ++(Say(profile, before, "veteran", &shown) ? heard.own : heard.barks);
                CHECK(!shown.empty() && (shown[0]->killedBy.empty() || his));
                beaten |= his && !falls;
            }
            if (falls) break;
            const RoomDef& room = RoomIn(Both(), 1, door.roomId);
            const bool well = dice.Below(2) == 0;
            if (room.encounter.kind == EncounterKind::StandGuard && !well) { std::vector<const LineDef*> shown; (void)Say(profile, profile.lastRun, "encounter_left", &shown); heard.left += !shown.empty(); }
            if (room.encounter.kind == EncounterKind::Warn) for (int i = 0; i < (well ? 5 : 3); ++i) heard.doors += Say(profile, profile.lastRun, "encounter_door");
            (void)director.FightWon(room.encounter.kind != EncounterKind::StandGuard || !well);
            if (room.encounter.kind != EncounterKind::None) director.EncounterDone(well);
            (void)Say(profile, profile.lastRun, "room");
        }
        const std::vector<std::string> there = director.Spawns();
        const bool boss = last == 10;
        if (boss) { (void)Say(profile, profile.lastRun, "boss_intro"); director.PassBossPhase(static_cast<int>(dice.Below(3))); }
        const float helped = profile.run.help;
        const RunSummary dead = director.Die(boss ? "boss_gensai" : there.empty() ? "" : there[dice.Below(static_cast<std::uint32_t>(there.size()))]);
        CHECK(dead.killerBeaten == beaten && dead.help == helped);
        std::vector<const LineDef*> shown;
        for (bool first = true, more = true; more; first = false) {
            more = Say(profile, profile.lastRun, "hub", &shown);
            if (first) { CHECK(more); if (!more) std::printf("  player %llu hears nothing new after failure %d\n", static_cast<unsigned long long>(seed), fail); }
            for (const LineDef* line : shown) {
                heard.helped += line->id == "line_hub_ch2_helping_hand_01";
                heard.veterans += line->id == "line_hub_ch2_veteran_01";
                if (line->id == "line_hub_ch2_helping_hand_01") CHECK(help && helped > 0.0f && fail >= 5);
                if (line->id == "line_hub_ch2_veteran_01") CHECK(beaten);
            }
            if (!talks) break;
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    for (int player = 1; player <= kPlayers; ++player) if (shard.Owns(player)) Player(static_cast<std::uint64_t>(player));
    std::printf("  at the ferry: %d times about the helping hand, %d about a beaten veteran. On the road: %d veterans with words of their own, %d with a bark, %d houses, %d left posts\n",
        heard.helped, heard.veterans, heard.own, heard.barks, heard.doors, heard.left);
    CHECK(heard.helped && heard.veterans && heard.own && heard.barks && heard.doors && heard.left);
    return Report("run_chapter2_story");
}
