// The lane of a volley on the ground says where it hurts and where a cover shelters: real volleys are fired over men who stand a hand's breadth apart, and what
// the ground shows (Source/Hatanashi/Private/HataFxLane.h, which the material has word for word) is held against who was hit.
#include "../../Source/Hatanashi/Private/HataFxLane.h"
#include "Check.h"
#include "Hata/Ai.h"
#include <algorithm>
#include <string>
#include <vector>
using namespace hata;

namespace {

constexpr float kBody = 0.35f, kStep = 0.1f, kHair = 0.004f;

struct Post { Vec2 at; float radius; int hits; };

PropDef CoverAt(const Post& post) {
    PropDef def;
    def.kind = PropKind::Cover;
    def.at = post.at;
    def.radius = post.radius;
    def.hits = post.hits;
    return def;
}

// Whether the volley hits somebody who stands there from the first tick to the last.
bool Struck(const HazardDef& lane, const std::vector<Post>& posts, Vec2 at) {
    CombatWorld world;
    FighterDef he;
    he.id = "post"; he.maxHealth = 1000.0f; he.radius = kBody;
    const FighterId id = world.Add(he, Team::Player, at, {1, 0});
    for (const Post& post : posts) world.AddProp(CoverAt(post));
    world.AddHazard(lane);
    for (Tick t = 0; t < lane.warn + 2; ++t) world.Step(true);
    return world.Find(id)->health < 1000.0f;
}

void Holds(const char* name, HazardDef lane, const std::vector<Post>& posts) {
    lane.lane = true;
    lane.warn = 2;
    lane.active = 3;
    lane.damage = 10.0f;
    CombatWorld world;
    for (const Post& post : posts) world.AddProp(CoverAt(post));
    const HataFx::FLane shown = HataFx::LaneOf(lane, world.Props());
    const Vec2 way = Normalized(lane.to - lane.from), right{way.y, -way.x};                    // y grows to the right on the ground of the engine
    int struck = 0, lit = 0, shaded = 0, lies = 0, hides = 0;
    for (float along = -1.05f; along < shown.Long + 1.0f; along += kStep) {
        for (float aside = -shown.Wide - 1.03f; aside < shown.Wide + 1.0f; aside += kStep) {
            const bool hit = Struck(lane, posts, lane.from + way * along + right * aside);
            const HataFx::FLaneAt at = HataFx::LaneAt(shown, along, aside);
            const float out = std::max(std::fabs(aside) - shown.Wide, std::max(-along, along - shown.Long));
            // The band itself, and beside it the glow that is as wide as a body: both are dark in the shadow of a cover.
            const bool danger = out <= kBody && at.Shade > 0.0f, sure = std::fabs(out - kBody) > kHair && std::fabs(at.Shade) > kHair;
            struck += hit; lit += at.Edge < 0.0f; shaded += out < 0.0f && at.Shade < 0.0f;
            lies += at.Edge < -kHair && !hit;
            hides += hit && at.Edge > kBody + kHair;
            if (sure) CHECK(danger == hit);
        }
    }
    std::printf("  %s: %d struck, %d lit, %d of the lane in the shade, %d lit for nothing, %d struck in the dark\n", name, struck, lit, shaded, lies, hides);
    CHECK(struck > 500);
    CHECK(lit > 200);
    CHECK(posts.empty() || shaded > 20);
    CHECK(lies == 0);
    CHECK(hides == 0);
}

HazardDef Lane(Vec2 from, Vec2 to, float radius) { HazardDef lane; lane.from = from; lane.to = to; lane.radius = radius; return lane; }

}

int main() {
    // The gunner of the last boss: as wide as his order in the data says.
    JsonValue json;
    CHECK(ParseJson(ReadData("bosses/chapter5.json"), json).ok);
    float wide = 0.0f;
    if (const JsonValue* list = json.Find("bosses")) for (const JsonValue& item : list->array) {
        BossDef def;
        CHECK(LoadBoss(item, def).ok);
        for (const MoveDef& move : def.fighter.moves) if (move.lane) wide = move.range;
    }
    CHECK(wide > 0.0f && wide < HataFx::NarrowLane);          // so it is drawn as light, and not with the borders of the four metres of chapter 2
    CHECK(2.0f > HataFx::NarrowLane);
    const Vec2 window{0.0f, 10.4f}, left{-4.5f, 10.3f};
    Holds("nothing in the way", Lane(window, {1.3f, -6.0f}, wide), {});
    Holds("a pillar in its middle", Lane(left, {-3.9f, -6.0f}, wide), {{{-4.24f, 4.24f}, 0.5f, 0}});
    Holds("a pillar at its side", Lane(left, {-2.4f, -6.0f}, wide), {{{-4.24f, 4.24f}, 0.5f, 0}, {{-4.24f, -4.24f}, 0.5f, 0}});
    Holds("two pillars in one line", Lane(left, {-4.0f, -9.0f}, wide), {{{-4.24f, 4.24f}, 0.5f, 0}, {{-4.24f, -4.24f}, 0.5f, 0}});
    Holds("two bundles side by side", Lane(window, {0.0f, -6.0f}, wide), {{{0.5f, 2.0f}, 0.45f, 3}, {{-0.5f, 2.2f}, 0.45f, 3}});
    Holds("a bundle wider than the lane", Lane(window, {0.0f, -6.0f}, wide), {{{0.1f, 2.0f}, 0.75f, 3}});
    Holds("four metres of chapter 2", Lane({10.5f, 0.0f}, {-13.5f, 0.0f}, 2.0f), {{{2.6f, 0.7f}, 0.7f, 6}, {{5.0f, -1.0f}, 0.9f, 0}});
    // More covers than the ground has room for: it may say danger where there is none, and never the other way round.
    {
        std::vector<Post> many;
        for (int i = 0; i < 6; ++i) many.push_back({{8.0f - 3.0f * static_cast<float>(i), 1.5f - 0.6f * static_cast<float>(i)}, 0.4f, 0});
        HazardDef lane = Lane({10.5f, 0.0f}, {-13.5f, 0.0f}, 2.0f);
        lane.lane = true;
        CombatWorld world;
        for (const Post& post : many) world.AddProp(CoverAt(post));
        const HataFx::FLane shown = HataFx::LaneOf(lane, world.Props());
        for (const HataFx::FLaneStop& stop : shown.Stops) CHECK(stop.w == 1.0f);
        lane.warn = 2; lane.active = 3; lane.damage = 10.0f;
        for (float x = -12.0f; x < 10.0f; x += 0.4f) for (float y = -1.9f; y < 2.0f; y += 0.2f) {
            const HataFx::FLaneAt at = HataFx::LaneAt(shown, 10.5f - x, y);
            if (at.Shade < -kHair) CHECK(!Struck(lane, many, {x, y}));
        }
    }
    return Report("lane_drawing");
}
