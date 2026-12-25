// Error reporting of LoadFighter and LoadKits, and the shipped player data played through the real rules.
#include "Check.h"
#include "Hata/Combat.h"
using namespace hata;

namespace {

JsonValue Parse(const std::string& text) { JsonValue v; const Result r = ParseJson(text, v); CHECK(r.ok); if (!r.ok) std::printf("%s\n", r.error.c_str()); return v; }

void Rejects(const std::string& text, const char* field) {
    FighterDef def; def.id = "kept"; def.maxHealth = 7;
    const Result r = LoadFighter(Parse(text), def);
    const bool good = !r.ok && r.error.find(field) != std::string::npos && def.id == "kept" && def.maxHealth == 7 && def.moves.empty();
    CHECK(good);
    if (!good) std::printf("  %s -> %s\n", text.c_str(), r.ok ? "accepted" : r.error.c_str());
}

void Errors() {
    for (const char* text : {"[]", "null", "3"}) Rejects(text, "fighter");
    for (const char* text : {"{}", R"({"id":""})", R"({"id":3})", R"({"moves":[]})"}) Rejects(text, "id:");
    for (const char* text : {R"({"id":"a","moves":[{}]})", R"({"id":"a","moves":[{"id":""}]})", R"({"id":"a","moves":[{"startup":3}]})"}) Rejects(text, "moves[0].id:");
    Rejects(R"({"id":"a","moves":{}})", "moves:");
    Rejects(R"({"id":"a","moves":[3]})", "moves[0]:");
    Rejects(R"({"id":"a","moves":[{"id":"move_x"},{"id":"move_y"},{"id":"move_x"}]})", "moves[2].id: duplicate move id 'move_x'");
    Rejects(R"({"id":"a","moves":[{"id":"move_x"},{"id":"move_y","next":"move_z"}]})", "moves[1].next: no move has the id 'move_z'");
    Rejects(R"({"id":"a","moves":[{"id":"move_x","next":5}]})", "moves[0].next:");
    Rejects(R"({"id":"a","moves":[{"id":"move_x","telegraph":"loud"}]})", "moves[0].telegraph:");
    Rejects(R"({"id":"a","moves":[{"id":"move_x","telegraph":2}]})", "moves[0].telegraph:");
    Rejects(R"({"id":"a","moves":[{"id":"move_x","arcDegrees":361}]})", "moves[0].arcDegrees:");
    Rejects(R"({"id":"a","moves":[{"id":"move_x","recovery":10,"cancelFrom":11}]})", "moves[0].cancelFrom:");
    const auto move = [](const std::string& key, const std::string& value) { return R"({"id":"a","moves":[{"id":"move_x",")" + key + "\":" + value + "}]}"; };
    const auto fighter = [](const std::string& key, const std::string& value) { return R"({"id":"a",")" + key + "\":" + value + "}"; };
    for (const char* bad : {"0", "-1", "1e9", "1e300", "\"5\"", "null"}) {
        for (const char* key : {"startup", "active", "recovery", "range", "arcDegrees"}) Rejects(move(key, bad), (std::string("moves[0].") + key + ":").c_str());
        for (const char* key : {"maxHealth", "maxPosture", "radius", "dodgeTicks", "dodgeIFrames", "staggerTicks", "brokenTicks"}) Rejects(fighter(key, bad), (std::string(key) + ":").c_str());
    }
    for (const char* bad : {"-1", "1e9", "true"}) {
        for (const char* key : {"cancelFrom", "tracking", "lunge", "damage", "postureDamage", "staminaCost", "hitstop", "projectileSpeed"}) Rejects(move(key, bad), (std::string("moves[0].") + key + ":").c_str());
        for (const char* key : {"maxStamina", "moveSpeed", "turnDegreesPerSecond", "postureRegenPerSecond", "staminaRegenPerSecond", "dodgeIFrameStart", "perfectDodgeWindow", "parryWindow", "staggerImmunity", "dodgeDistance", "dodgeCost", "guardStaminaPerPosture", "guardMoveScale"}) Rejects(fighter(key, bad), (std::string(key) + ":").c_str());
    }
    Rejects(fighter("guardMoveScale", "1.01"), "guardMoveScale:");
    Rejects(R"({"id":"a","moves":[{"id":"move_x","startup":10,"tracking":11}]})", "moves[0].tracking:");
    for (const char* key : {"braceMove", "parryMove"}) { Rejects(fighter(key, "\"move_z\""), (std::string(key) + ": no move has the id 'move_z'").c_str()); Rejects(fighter(key, "3"), key); }
    for (const char* bad : {"1", "\"yes\"", "null"}) Rejects(fighter("canBrace", bad), "canBrace:");
    Rejects(move("startup", "2.5"), "moves[0].startup:");
    Rejects(move("range", "1e-60"), "moves[0].range:");         // rounds to zero as a float
}

void Accepts() {
    FighterDef def;
    CHECK(LoadFighter(Parse(R"({"id":"enemy_x","displayName":"足轻","maxHealth":40,"dodgeTicks":20,"staggerImmunity":33,"guardStaminaPerPosture":0.25,"moves":[
        {"id":"move_a","startup":1,"tracking":1,"active":2,"recovery":3,"cancelFrom":3,"range":0.5,"arcDegrees":360,"lunge":1.5,"damage":4,"postureDamage":5,"staminaCost":6,"hitstop":0,"telegraph":"Undodgeable","projectileSpeed":7.5,"next":"move_b"},
        {"id":"move_b","next":"move_a"}],"canBrace":true,"braceMove":"move_b","parryMove":"move_a"})"), def).ok);
    CHECK(def.canBrace && def.braceMove == "move_b" && def.parryMove == "move_a");
    CHECK(def.id == "enemy_x" && def.maxHealth == 40 && def.dodgeTicks == 20 && def.staggerImmunity == 33 && def.guardStaminaPerPosture == 0.25f && def.moves[0].tracking == 1 && def.maxPosture == FighterDef{}.maxPosture && def.moves.size() == 2);
    const MoveDef& a = def.moves[0];
    CHECK(a.startup == 1 && a.active == 2 && a.recovery == 3 && a.cancelFrom == 3 && a.range == 0.5f && a.arcDegrees == 360 && a.lunge == 1.5f && a.damage == 4 && a.postureDamage == 5);
    CHECK(a.staminaCost == 6 && a.hitstop == 0 && a.telegraph == Telegraph::Undodgeable && a.projectileSpeed == 7.5f && a.next == "move_b");
    CHECK(def.moves[1].startup == MoveDef{}.startup && def.moves[1].telegraph == Telegraph::Normal);
    CHECK(LoadFighter(Parse(R"({"id":"enemy_x","guardMoveScale":1})"), def).ok && def.guardMoveScale == 1.0f && FighterDef{}.guardMoveScale == 0.4f);
    CHECK(LoadFighter(Parse(R"({"id":"dummy"})"), def).ok && def.id == "dummy" && def.moves.empty() && !def.canBrace);
}

void KitErrors() {
    FighterDef fighter; fighter.moves.resize(3); fighter.moves[0].id = "move_a"; fighter.moves[1].id = "move_b"; fighter.moves[2].id = "move_c";
    const auto load = [&](const std::string& kits, const char* field) {
        std::vector<KitDef> out(1); out[0].light = "kept";
        const Result r = LoadKits(Parse("{\"kits\":" + kits + "}"), fighter, out);
        const bool good = !r.ok && r.error.find(field) != std::string::npos && out.size() == 1 && out[0].light == "kept";
        CHECK(good); if (!good) std::printf("  %s -> %s\n", kits.c_str(), r.ok ? "accepted" : r.error.c_str());
    };
    const std::string attacks = R"("light":"move_a","thrust":"move_b","heavy":"move_c")", first = R"({"rank":"peasant",)" + attacks + "}";
    for (const char* bad : {"[]", "{}", "null"}) load(bad, "kits:");
    load("[3]", "kits[0]:");
    load("[{" + attacks + "}]", "kits[0].rank:");
    load(R"([{"rank":"ronin",)" + attacks + "}]", "kits[0].rank:");
    load(R"([{"rank":"samurai",)" + attacks + "}]", "kits[0].rank:");                          // the first rank would have no kit
    load("[" + first + "," + first + "]", "kits[1].rank:");
    load(R"([{"rank":"peasant","light":"move_a","thrust":"move_b"}])", "kits[0].heavy:");
    load(R"([{"rank":"peasant","light":"move_z","thrust":"move_b","heavy":"move_c"}])", "kits[0].light: no move has the id 'move_z'");
    load(R"([{"rank":"peasant","canBrace":true,)" + attacks + "}]", "kits[0].braceMove:");
    load(R"([{"rank":"peasant","canBrace":1,)" + attacks + "}]", "kits[0].canBrace:");
    load(R"([{"rank":"peasant","parryWindow":9,)" + attacks + "}]", "kits[0].parryMove:");
    load(R"([{"rank":"peasant","parryWindow":-1,)" + attacks + "}]", "kits[0].parryWindow:");
    std::vector<KitDef> none; CHECK(!LoadKits(Parse("{}"), fighter, none).ok && !KitFor(none, Rank::Taisho));

    // A chain that loops must not hang, and a kit that names missing moves leaves them out.
    fighter.moves[0].next = "move_b"; fighter.moves[1].next = "move_a";
    KitDef kit; kit.light = "move_a"; kit.thrust = "move_gone";
    CHECK(ApplyKit(fighter, kit).moves.size() == 2);
}

const MoveDef* Move(const FighterDef& def, const std::string& id) { for (const MoveDef& m : def.moves) if (m.id == id) return &m; return nullptr; }
Command Press(const std::string& id) { return {CommandKind::Attack, {}, id}; }

void PlayerKits() {
    const JsonValue json = Parse(ReadData("combat/player_moves.json"));
    FighterDef player;
    const Result r = LoadFighter(json, player);
    CHECK(r.ok); if (!r.ok) { std::printf("  %s\n", r.error.c_str()); return; }
    CHECK(player.id == "player" && player.dodgeIFrameStart <= 3 && player.dodgeIFrameStart + player.dodgeIFrames <= player.dodgeTicks);
    CHECK(player.dodgeTicks - player.dodgeIFrameStart - player.dodgeIFrames >= 6);         // spamming dodge must leave a gap
    const FighterDef base = player;
    std::vector<KitDef> kits;
    const Result k = LoadKits(json, base, kits);
    CHECK(k.ok && kits.size() == 4); if (!k.ok || kits.size() != 4) { std::printf("  %s\n", k.error.c_str()); return; }
    // Promoted beyond the last kit, the player keeps it.
    const Rank expected[] = {Rank::Peasant, Rank::Ashigaru, Rank::Samurai, Rank::Hatamoto, Rank::Hatamoto};
    for (int rank = 0; rank < 5; ++rank) CHECK(KitFor(kits, static_cast<Rank>(rank)) && KitFor(kits, static_cast<Rank>(rank))->rank == expected[rank]);

    for (const KitDef& kit : kits) {
        player = ApplyKit(base, kit);
        CHECK(player.canBrace == (kit.rank >= Rank::Ashigaru) && (player.parryWindow > 0) == (kit.rank >= Rank::Samurai));
        const std::size_t reactions = (player.canBrace ? 1u : 0u) + (player.parryWindow > 0 ? 1u : 0u);
        CHECK(player.moves.size() == 5 + reactions);                    // a chain of three, thrust, heavy
        CHECK(player.maxHealth == (kit.rank == Rank::Peasant ? 100.0f : kit.rank == Rank::Ashigaru ? 110.0f : kit.rank == Rank::Samurai ? 120.0f : 130.0f));             // DESIGN.md 2.1
        const MoveDef* light = Move(player, kit.light), *thrust = Move(player, kit.thrust), *heavy = Move(player, kit.heavy);
        {   // The core itself refuses what the rank has not learned: bracing, and the weapons of the other ranks.
            CombatWorld w; w.Add(player, Team::Player, {0, 0}, {1, 0});
            w.Submit(0, {CommandKind::Brace, {1, 0}, {}}); w.Step(true); CHECK((w.Find(0)->phase == Phase::Brace) == kit.canBrace);
            for (const KitDef& other : kits) if (other.light != kit.light) { CombatWorld v; v.Add(player, Team::Player, {0, 0}, {1, 0}); v.Submit(0, Press(other.light)); v.Step(true); CHECK(v.Find(0)->phase == Phase::Idle); }
        }
        CHECK(light && thrust && heavy);
        if (!light || !thrust || !heavy) continue;
        CHECK(light->startup <= 9 && light->startup + light->active + light->cancelFrom <= 20);  // answers within 150 ms, three cuts a second
        CHECK(thrust->range > light->range && thrust->startup <= 14 && heavy->postureDamage > 2 * light->postureDamage && heavy->telegraph == Telegraph::Heavy);

        // Mashing the light button plays the whole chain into a target, staggers it, and never runs the player dry.
        CombatWorld w; w.Add(player, Team::Player, {0, 0}, {1, 0});
        FighterDef dummy; dummy.id = "dummy"; dummy.maxHealth = 1000; w.Add(dummy, Team::Enemy, {1.6f, 0}, {-1, 0});
        std::vector<std::string> landed; bool staggered = false;
        for (int i = 0; i < 100 && landed.size() < 3; ++i) {
            w.Submit(0, Press(light->id)); w.Step(false);
            for (const CombatEvent& e : w.Events()) landed.push_back(e.moveId);
            staggered = staggered || w.Find(1)->phase == Phase::Stagger;
        }
        CHECK(landed.size() == 3 && staggered && w.Find(0)->stamina > 50);
        if (landed.size() == 3) CHECK(landed[0] == light->id && landed[1] == light->next && landed[2] == Move(player, light->next)->next);

        // Every bound attack lands from its range and gives way to a dodge on the promised recovery tick.
        for (const MoveDef* move : {light, thrust, heavy}) {
            CombatWorld v; v.Add(player, Team::Player, {0, 0}, {1, 0}); v.Add(dummy, Team::Enemy, {move->range, 0}, {-1, 0});
            v.Submit(0, Press(move->id)); int hits = 0;
            while (v.Find(0)->phase != Phase::Recovery && v.Now() < 200) { v.Step(false); hits += static_cast<int>(v.Events().size()); }
            CHECK(hits == 1 && move->cancelFrom > 0);
            for (int i = 0; i < move->cancelFrom; ++i) { v.Submit(0, {CommandKind::Dodge, {0, 1}, {}}); CHECK(v.Find(0)->phase == Phase::Recovery); v.Step(false); }
            CHECK(v.Find(0)->phase == Phase::Dodge);
        }
    }
    player = ApplyKit(base, kits[1]);
    // Brace: the ashigaru's answer to a charge. Even a target too heavy to stagger is stopped.
    FighterDef rider; rider.id = "rider"; rider.maxHealth = 200; rider.maxPosture = 1000;
    MoveDef charge; charge.id = "move_charge"; charge.startup = 30; charge.active = 40; charge.lunge = 12; charge.telegraph = Telegraph::Charge; charge.damage = 40; charge.range = 1.5f;
    rider.moves = {charge};
    for (const bool brace : {true, false}) {
        CombatWorld w; w.Add(player, Team::Player, {0, 0}, {1, 0}); w.Add(rider, Team::Enemy, {8, 0}, {-1, 0});
        w.Submit(1, Press("move_charge")); if (brace) w.Submit(0, {CommandKind::Brace, {1, 0}, {}});
        for (int i = 0; i < 60; ++i) w.Step(true);
        CHECK(w.Find(0)->health == player.maxHealth - (brace ? 0.0f : 40.0f) && w.Find(1)->health == (brace ? 155.0f : 200.0f));
        CHECK(!brace || w.Find(1)->position.x > 0.5f);
    }
    // Parry: the samurai's answer. The katana's own number is what the attacker suffers.
    const FighterDef samurai = ApplyKit(base, kits[2]);
    FighterDef foe; foe.id = "foe"; foe.moves.resize(1); foe.moves[0].id = "move_cut"; foe.postureRegenPerSecond = 0;
    CombatWorld w; w.Add(samurai, Team::Player, {0, 0}, {1, 0}); w.Add(foe, Team::Enemy, {1.5f, 0}, {-1, 0});
    w.Submit(1, Press("move_cut")); for (int i = 0; i < 8; ++i) w.Step(true);
    w.Submit(0, {CommandKind::Guard, {1, 0}, {}}); for (int i = 0; i < 5; ++i) w.Step(true);
    CHECK(w.Find(0)->health == samurai.maxHealth && w.Find(1)->posture == 35.0f && w.Find(1)->phase == Phase::Stagger);
}

// A counter may say what it is announced by. The fighter alone does not have to: that is asked of enemies and bosses, see test_ai_load.
void CounterAndFuse() {
    const auto with = [](const std::string& counter) { return R"({"id":"a","canBrace":true,"counter":)" + counter + "}"; };
    FighterDef def;
    CHECK(LoadFighter(Parse(with(R"({"from":30,"health":20,"posture":30,"halfAngle":45})")), def).ok && def.counter.from == 30);
    CHECK(LoadFighter(Parse(with(R"({"from":30,"health":20,"posture":30,"halfAngle":45,"state":"twin_brace"})")), def).ok && def.counter.halfAngle == 45);
    Rejects(with(R"({"from":30,"halfAngle":45,"state":3})"), "counter.state:");
    Rejects(with(R"({"from":30,"halfAngle":45,"stat":"x"})"), "counter.stat: is not known here");
    // Nobody can walk out of a circle that shows for less than half a second, whoever lit it.
    const auto keg = [](const char* blast) { return Parse(std::string(R"({"props":[{"tag":"keg","kind":"keg","hits":1,"damage":30,"blast":)") + blast + "}]}"); };
    std::vector<PropDef> props;
    CHECK(LoadProps(keg(R"({"radius":3,"fuse":30})"), props).ok && LoadProps(keg(R"({"radius":3,"flight":20,"fuse":10})"), props).ok);
    for (const char* bad : {R"({"radius":3})", R"({"radius":3,"fuse":29})", R"({"radius":3,"flight":10,"fuse":19})"}) {
        const Result r = LoadProps(keg(bad), props);
        CHECK(!r.ok && r.error.find("props[0].blast: must burn for at least 30 ticks") != std::string::npos);
    }
}

}  // namespace

int main() { Errors(); Accepts(); KitErrors(); PlayerKits(); CounterAndFuse(); return Report("combat_load"); }
