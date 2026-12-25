// The fan on the ground under a sweep that cannot be dodged says where it hurts: every sweep in the data is struck by the real rules at men who stand a hand's
// breadth apart, and what is lit (Source/Hatanashi/Private/HataFxSweep.h, which the material on the ground has word for word) is held against who was hit.
#include "../../Source/Hatanashi/Private/HataFxSweep.h"
#include "Check.h"
#include "Hata/Ai.h"
#include <algorithm>
#include <filesystem>
#include <vector>
using namespace hata;

namespace {

constexpr float kBody = 0.35f, kStep = 0.1f, kHair = 0.01f;
constexpr float kTooth = 0.07f;      // he comes forward in jumps of a tick; the drawing goes on between two of them, and is so much too large in the gaps

// Everybody in the data who fights against the player, and the members of a boss that has some.
std::vector<FighterDef> Everybody() {
    std::vector<FighterDef> found;
    const auto take = [&found](const FighterDef& who) { found.push_back(who); };
    std::vector<std::string> files;
    for (const char* folder : {"enemies", "bosses"})
        for (const auto& entry : std::filesystem::directory_iterator(std::string(HATA_DATA_DIR) + "/" + folder))
            if (entry.path().extension() == ".json") files.push_back(std::string(folder) + "/" + entry.path().filename().string());
    for (const std::string& file : files) {
        JsonValue json;
        CHECK(ParseJson(ReadData(file), json).ok);
        if (const JsonValue* list = json.Find("enemies")) for (const JsonValue& item : list->array) { EnemyDef def; CHECK(LoadEnemy(item, def).ok); take(def.fighter); }
        if (const JsonValue* list = json.Find("bosses")) for (const JsonValue& item : list->array) {
            BossDef def; CHECK(LoadBoss(item, def).ok); take(def.fighter);
            for (const BossMember& one : def.members) take(one.fighter);
        }
    }
    return found;
}

std::vector<std::pair<std::string, MoveDef>> Sweeps() {
    std::vector<std::pair<std::string, MoveDef>> found;
    for (const FighterDef& who : Everybody()) for (const MoveDef& move : who.moves) if (move.telegraph == Telegraph::Undodgeable) found.push_back({who.id, move});
    return found;
}

// Whether the sweep hits somebody who stands there alone: a blow that has met one man comes no further for the next.
bool Struck(const MoveDef& move, Vec2 at) {
    CombatWorld world;
    FighterDef he, post;
    he.id = "he"; he.moves = {move}; he.radius = kBody;
    post.id = "post"; post.maxHealth = 1000.0f; post.radius = kBody;
    const FighterId id = world.Add(he, Team::Enemy, {}, {1, 0}), one = world.Add(post, Team::Player, at, {-1, 0});
    Command command;
    command.kind = CommandKind::Attack; command.direction = {1, 0}; command.moveId = move.id;
    world.Submit(id, command);
    for (Tick t = 0; t < move.startup + move.active + 3; ++t) world.Step(true);
    return world.Find(one)->health < 1000.0f;
}

void Holds(const std::string& who, const MoveDef& move) {
    const HataFx::FSweep sweep = HataFx::SweepOf(move, kBody);
    int lit = 0, struck = 0, lies = 0, hides = 0, strange = 0;
    for (float x = -5.5f; x < 6.55f; x += kStep) {
        for (float y = -5.5f; y < 5.55f; y += kStep) {
            const float edge = HataFx::SweepAt(sweep, x, y).Edge;
            const bool hit = Struck(move, {x, y});
            lit += edge < 0.0f; struck += hit;
            if (sweep.bPlain) {                                                            // the material has its own few lines for these: the fan of Kind 1
                const float r = std::sqrt(x * x + y * y) / sweep.Reach;
                const bool shown = r < 0.985f && std::fabs(std::atan2(y, x)) < sweep.Half;
                strange += shown ? edge > kHair : edge < -0.06f;
            }
            lies += edge < -(sweep.Run > 0.0f ? kTooth : kHair) && !hit;               // lit, and nothing happens there
            hides += hit && edge > (sweep.bPlain ? kBody : 0.0f) + kHair;               // hit in the dark; of a plain fan the sides are where the blade itself ends
        }
    }
    std::printf("  %s %s: %d places lit, %d struck, %d lit for nothing, %d struck in the dark\n", who.c_str(), move.id.c_str(), lit, struck, lies, hides);
    CHECK(struck > 500);
    CHECK(lies == 0);
    CHECK(hides == 0);
    CHECK(strange == 0);
}

void Fills(const MoveDef& move) {
    // It fills from the inner edge to the outer one, on the way that he looks and to the side of him.
    const HataFx::FSweep sweep = HataFx::SweepOf(move, kBody);
    for (const Vec2 way : {Vec2{1, 0}, Vec2{0.6f, 0.8f}, Vec2{0, 1}, Vec2{0, -1}}) {
        float first = -1.0f, last = -1.0f, before = 0.0f;
        for (float r = 0.0f; r < 6.5f; r += 0.01f) {
            const HataFx::FSweepAt at = HataFx::SweepAt(sweep, way.x * r, way.y * r);
            if (at.Edge >= 0.0f) continue;
            if (first < 0.0f) first = at.Fill;
            CHECK(at.Fill >= before - 0.0001f);
            before = last = at.Fill;
        }
        CHECK(first >= 0.0f && first < 0.03f);
        CHECK(last > 0.97f);
    }
}

// The lane under a charge: it is straight, and he runs as far as the longest of them. At its two far corners the point of his weapon turns a circle, and right behind
// him a body is touched that he does not run at: both are less than a body wide.
int Charges() {
    int found = 0;
    for (const FighterDef& who : Everybody()) {
        const HataFx::FCharge lane = HataFx::ChargeOf(who, kBody, 1.0f);
        const bool points = who.id == "boss_gonzo" || who.id == "boss_twins" || who.id == "boss_saku" || who.id == "boss_nozomi";
        const float narrow = points ? 0.25f : 0.0f;                                         // these run with a point, and their lanes have always been a hand wider than that
        for (const MoveDef& move : who.moves) {
            if (move.telegraph != Telegraph::Charge || move.lunge <= 0.0f) continue;         // a feint draws the lane and does not run
            int struck = 0, lies = 0, hides = 0;
            for (float x = 0.05f; x < lane.Off + lane.Long + 0.6f; x += kStep) for (float y = -1.55f; y < 1.6f; y += kStep) {
                FighterDef he = who, post;
                he.id = "he";
                post.id = "post"; post.maxHealth = 1000.0f; post.maxPosture = 1000.0f; post.radius = kBody;
                CombatWorld world;
                const FighterId id = world.Add(he, Team::Enemy, {}, {1, 0}), one = world.Add(post, Team::Player, {x, y}, {-1, 0});
                Command command;
                command.kind = CommandKind::Attack; command.direction = {1, 0}; command.moveId = move.id;
                world.Submit(id, command);
                for (Tick t = 0; t < move.startup + move.active + 3; ++t) world.Step(true);
                const bool hit = world.Find(one)->health < 1000.0f;
                const float aside = std::fabs(y) - lane.Wide, ahead = x - lane.Off - lane.Long;
                const bool corner = (aside > -kBody && ahead > -3.0f * kBody) || (aside > -0.5f && x - lane.Off < 4.0f * kBody);     // where the point turns, and beside his feet, where he sets out
                struck += hit;
                lies += aside < -kHair - narrow && ahead < -kHair && x > lane.Off && !corner && !hit;
                hides += hit && (aside > kBody + kHair || ahead > kBody + kHair);
            }
            std::printf("  %s %s: a run of %.1f m, %d struck, %d lit for nothing, %d struck in the dark\n", who.id.c_str(), move.id.c_str(), lane.Long, struck, lies, hides);
            CHECK(struck > 300);
            CHECK(lies == 0);
            CHECK(hides == 0);
            ++found;
        }
    }
    return found;
}

}

int main() {
    const auto sweeps = Sweeps();
    CHECK(sweeps.size() >= 6);
    int rings = 0;
    for (const auto& [who, move] : sweeps) {
        Holds(who, move);
        if (move.innerRadius <= 0.0f && move.lunge == 0.0f) continue;
        ++rings;
        CHECK(!HataFx::SweepOf(move, kBody).bPlain);
        Fills(move);
        // Close to the monk it is dark: whoever steps in to him is told so. It is lit as far as he comes.
        if (who == "enemy_monk") {
            const HataFx::FSweep sweep = HataFx::SweepOf(move, kBody);
            CHECK(HataFx::SweepAt(sweep, 0.9f, 0.0f).Edge > 0.0f);
            CHECK(HataFx::SweepAt(sweep, 1.4f, 0.0f).Edge > 0.0f);
            CHECK(HataFx::SweepAt(sweep, 1.7f, 0.0f).Edge < 0.0f);
            CHECK(HataFx::SweepAt(sweep, 4.6f, 0.0f).Edge < 0.0f);
            CHECK(HataFx::SweepAt(sweep, 4.9f, 0.0f).Edge > 0.0f);
        }
    }
    CHECK(rings >= 2);
    CHECK(std::any_of(sweeps.begin(), sweeps.end(), [](const auto& one) { return one.first == "boss_genkei" && one.second.id == "move_genkei_five_sweep"; }));
    CHECK(Charges() >= 6);
    return Report("sweep_drawing");
}
