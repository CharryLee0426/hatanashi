// The loaders for enemies and bosses: what they refuse, what the shipped chapter files promise, and that a typing mistake in
// them is either refused or harmless.
#include "Bots.h"
using namespace room;

namespace {

// Replaces one member of a valid object, or removes it when the value is empty, and expects an error that names `field`.
std::string Edited(const std::string& valid, const std::string& key, const std::string& value) {
    JsonValue json = Parse(valid);
    std::erase_if(json.object, [&](const auto& member) { return member.first == key; });
    if (!value.empty()) json.object.push_back({key, Parse(value)});
    return WriteJson(json, false);
}
template <class Def> void Rejects(Result (*load)(const JsonValue&, Def&), const std::string& text, const std::string& field) {
    Def def; def.fighter.id = "kept"; def.displayName = "kept";
    const Result r = load(Parse(text), def);
    const bool good = !r.ok && r.error.find(field) != std::string::npos && def.fighter.id == "kept" && def.displayName == "kept" && def.fighter.moves.empty();
    CHECK(good);
    if (!good) std::printf("  expected '%s', got '%s'\n", field.c_str(), r.ok ? "accepted" : r.error.c_str());
}

const std::string kBlow = R"({"id":"move_cut","startup":18,"damage":5,"telegraph":"normal"})";
const std::string kEnemy = R"({"id":"enemy_x","archetype":"swarmer","displayName":"甲","counterHint":"躲开","moves":[)" + kBlow + "]}";

void BadEnemies() {
    EnemyDef def;
    CHECK(LoadEnemy(Parse(kEnemy), def).ok && def.archetype == Archetype::Swarmer && def.fighter.parryWindow == 0 && def.threatCost == 1);
    CHECK(LoadEnemy(Parse(Edited(kEnemy, "parryWindow", "7")), def).ok && def.fighter.parryWindow == 7);
    CHECK(LoadEnemy(Parse(Edited(Edited(Edited(kEnemy, "preferredRange", "3.5"), "threatCost", "4"), "thinkInterval", "9")), def).ok && def.preferredRange == 3.5f && def.threatCost == 4 && def.thinkInterval == 9);
    Rejects(LoadEnemy, "[]", "fighter:");
    Rejects(LoadEnemy, Edited(kEnemy, "id", ""), "id:");
    for (const char* key : {"archetype", "displayName", "counterHint"}) for (const char* bad : {"", "\"\"", "3"}) Rejects(LoadEnemy, Edited(kEnemy, key, bad), std::string(key) + ":");
    Rejects(LoadEnemy, Edited(kEnemy, "archetype", R"("ninja")"), "archetype: unknown name 'ninja'");
    Rejects(LoadEnemy, Edited(Edited(kEnemy, "archetype", R"("attendant")"), "threatCost", "0"), "moves: a attendant needs the move");
    Rejects(LoadEnemy, Edited(Edited(kEnemy, "archetype", R"("attendant")"), "threatCost", "2"), "threatCost:");             // he comes with somebody, and no room pays for him
    for (const char* key : {"preferredRange", "aggression", "thinkInterval", "threatCost"}) for (const char* bad : {"0", "-1", "1e9", "\"1\"", "null"}) Rejects(LoadEnemy, Edited(kEnemy, key, bad), std::string(key) + ":");
    Rejects(LoadEnemy, Edited(kEnemy, "aggression", "1.1"), "aggression:");

    const auto withMove = [](const std::string& move) { return Edited(kEnemy, "moves", "[" + move + "]"); };
    Rejects(LoadEnemy, Edited(kEnemy, "moves", ""), "moves: needs at least one attack that hurts");
    Rejects(LoadEnemy, withMove(R"({"id":"move_wave","damage":0,"postureDamage":0})"), "moves: needs at least one attack that hurts");
    Rejects(LoadEnemy, withMove(Edited(kBlow, "startup", "17")), "moves[0].startup: this telegraph needs at least 18 ticks (move_cut)");
    Rejects(LoadEnemy, withMove(Edited(kBlow, "telegraph", R"("none")")), "moves[0].telegraph:");
    for (const char* name : {"\"heavy\"", "\"charge\"", "\"unparryable\"", "\"undodgeable\""}) {
        Rejects(LoadEnemy, withMove(Edited(Edited(kBlow, "startup", "29"), "telegraph", name)), "moves[0].startup: this telegraph needs at least 30 ticks");
    }
    Rejects(LoadEnemy, withMove(Edited(kBlow, "telegraph", R"("projectile")")), "moves[0].projectileSpeed:");
    Rejects(LoadEnemy, withMove(Edited(kBlow, "projectileSpeed", "20")), "moves[0].projectileSpeed:");
    const std::string shot = R"({"id":"move_shot","startup":20,"damage":5,"telegraph":"projectile","projectileSpeed":20})";
    const auto archer = [&](const std::string& speed) { return Edited(Edited(kEnemy, "archetype", R"("archer")"), "moves", "[" + Edited(shot, "projectileSpeed", speed) + "]"); };
    for (const char* good : {"1", "24"}) CHECK(LoadEnemy(Parse(archer(good)), def).ok);
    for (const char* bad : {"1e-9", "0.001", "0.99"}) Rejects(LoadEnemy, archer(bad), "moves[0].projectileSpeed: must be at least 1 metre per second (move_shot)");
    CHECK(LoadEnemy(Parse(withMove(Edited(kBlow, "tracking", "8"))), def).ok && def.fighter.moves[0].tracking == 8);
    Rejects(LoadEnemy, withMove(Edited(kBlow, "tracking", "9")), "moves[0].tracking: must end at least 10 ticks before the attack lands (move_cut)");
    Rejects(LoadEnemy, Edited(kEnemy, "archetype", R"("charger")"), "moves: a charger needs");
    Rejects(LoadEnemy, Edited(kEnemy, "archetype", R"("archer")"), "moves: an archer needs");
    Rejects(LoadEnemy, withMove(shot), "moves: needs a melee attack");
}

void BadBosses() {
    const std::string text = ReadData("bosses/chapter1.json");
    const JsonValue file = Parse(text);
    CHECK(file.Find("bosses") && file.Find("bosses")->array.size() == 1);
    if (!file.Find("bosses") || file.Find("bosses")->array.empty()) return;
    const std::string gonzo = WriteJson(file.Find("bosses")->array[0], false);
    BossDef def;
    CHECK(LoadBoss(Parse(gonzo), def).ok);
    for (const char* key : {"displayName", "title"}) Rejects(LoadBoss, Edited(gonzo, key, ""), std::string(key) + ":");
    for (const char* bad : {"", "[]", "{}", "3"}) Rejects(LoadBoss, Edited(gonzo, "phases", bad), "phases:");

    const std::string phase = R"({"healthBelow":1,"mechanic":"spear_stuck","tempo":1,"moves":["move_gonzo_thrust","move_gonzo_charge"]})";
    const auto phases = [&](const std::string& list) { return Edited(gonzo, "phases", "[" + list + "]"); };
    CHECK(LoadBoss(Parse(phases(phase)), def).ok && def.phases.size() == 1);
    Rejects(LoadBoss, phases("3"), "phases[0].must be an object");
    Rejects(LoadBoss, phases(Edited(phase, "healthBelow", "0.9")), "phases[0].healthBelow:");
    Rejects(LoadBoss, phases(phase + "," + phase), "phases[1].healthBelow:");
    for (const char* bad : {"0", "2", "\"1\""}) Rejects(LoadBoss, phases(Edited(phase, "healthBelow", bad)), "phases[0].healthBelow:");
    for (const char* bad : {"0", "-1", "9"}) Rejects(LoadBoss, phases(Edited(phase, "tempo", bad)), "phases[0].tempo:");
    Rejects(LoadBoss, phases(Edited(phase, "mechanic", "")), "phases[0].mechanic:");
    Rejects(LoadBoss, phases(Edited(phase, "mechanic", R"("dance")")), "phases[0].mechanic: 'dance' is not implemented");
    Rejects(LoadBoss, phases(Edited(phase, "mechanic", R"("charge_feint")")), "needs a move with the role 'feint'");
    Rejects(LoadBoss, phases(Edited(phase, "mechanic", R"("call_ashigaru")")), "needs a move with the role 'call'");
    for (const char* bad : {"", "[]", "[3]", "[\"move_gonzo_thrust\",3]"}) Rejects(LoadBoss, phases(Edited(phase, "moves", bad)), "phases[0].moves:");
    Rejects(LoadBoss, phases(Edited(phase, "moves", R"(["move_gonzo_leap"])")), "no move 'move_gonzo_leap'");
    Rejects(LoadBoss, phases(Edited(phase, "moves", R"(["move_gonzo_charge"])")), "needs a move with the role 'strike'");
    Rejects(LoadBoss, phases(Edited(phase, "moves", R"(["move_gonzo_thrust"])")), "needs a move with the role 'charge' in this phase");
    Rejects(LoadBoss, phases(Edited(phase, "moves", R"(["move_gonzo_thrust","move_gonzo_charge","move_gonzo_feint"])")), "'feint' and 'feinted_charge' only work together");

    // Roles. Each case changes the role of one move, or one member of that move.
    const auto withMove = [&](const std::string& id, const std::string& key, const std::string& value) {
        JsonValue moves = *Parse(gonzo).Find("moves");
        for (JsonValue& move : moves.array) if (move.Str("id", "") == id) move = Parse(Edited(WriteJson(move, false), key, value));
        return Edited(gonzo, "moves", WriteJson(moves, false));
    };
    for (const char* bad : {"", "\"\"", "3", "\"dance\""}) Rejects(LoadBoss, withMove("move_gonzo_thrust", "role", bad), "moves[0].role: must be strike, follow_up, charge, feinted_charge, feint, stuck or call (move_gonzo_thrust)");
    for (const char* harmless : {"stuck", "call", "feint"}) Rejects(LoadBoss, withMove("move_gonzo_smash", "role", '"' + std::string(harmless) + '"'), "must not hurt (move_gonzo_smash)");
    Rejects(LoadBoss, withMove("move_gonzo_call", "role", R"("strike")"), "'strike' needs damage (move_gonzo_call)");
    Rejects(LoadBoss, withMove("move_gonzo_smash", "role", R"("charge")"), "'charge' needs the charge telegraph");
    Rejects(LoadBoss, withMove("move_gonzo_charge", "role", R"("strike")"), "'strike' must not have the charge telegraph");
    Rejects(LoadBoss, withMove("move_gonzo_feint", "telegraph", R"("none")"), "'feint' needs the charge telegraph");         // a feint that looks different fools nobody
    Rejects(LoadBoss, withMove("move_gonzo_smash", "role", R"("follow_up")"), "no move names this follow-up as its next");
    Rejects(LoadBoss, withMove("move_gonzo_quick_charge", "role", R"("charge")"), "there is already a move with the role 'charge'");

    // The call and whom it calls.
    Rejects(LoadBoss, Edited(gonzo, "summon", ""), "summon: a move with the role 'call' needs to know whom it calls");
    for (const char* bad : {"3", "[]", "null"}) Rejects(LoadBoss, Edited(gonzo, "summon", bad), "summon: must be an object");
    for (const char* bad : {R"({"count":2})", R"({"enemyId":"","count":2})", R"({"enemyId":"boss_gonzo","count":2})", R"({"enemyId":3,"count":2})"}) Rejects(LoadBoss, Edited(gonzo, "summon", bad), "summon.enemyId:");
    for (const char* bad : {R"({"enemyId":"enemy_x"})", R"({"enemyId":"enemy_x","count":0})", R"({"enemyId":"enemy_x","count":1.5})", R"({"enemyId":"enemy_x","count":7})", R"({"enemyId":"enemy_x","count":"2"})"}) Rejects(LoadBoss, Edited(gonzo, "summon", bad), "summon.count:");
    CHECK(LoadBoss(Parse(Edited(gonzo, "summon", R"({"enemyId":"enemy_x","count":3})")), def).ok && def.summon.enemyId == "enemy_x" && def.summon.count == 3);
}

const MoveDef* Find(const FighterDef& def, const std::string& id) { for (const MoveDef& m : def.moves) if (m.id == id) return &m; return nullptr; }

void ChapterOne() {
    // The run branch keeps its own copy of these ids and costs, because RunContent cannot see the enemy files.
    const struct { const char* id; Archetype archetype; int cost; } expected[] = {
        {"enemy_ashigaru_swarmer", Archetype::Swarmer, 1}, {"enemy_spear_wall", Archetype::SpearWall, 2}, {"enemy_charger", Archetype::Charger, 3}, {"enemy_archer", Archetype::Archer, 2}};
    const JsonValue file = Parse(ReadData("enemies/chapter1.json"));
    const JsonValue* list = file.Find("enemies");
    CHECK(list && list->array.size() == 4);
    for (std::size_t i = 0; list && i < list->array.size() && i < 4; ++i) {
        EnemyDef def;
        const Result r = LoadEnemy(list->array[i], def);
        CHECK(r.ok); if (!r.ok) std::printf("  %s\n", r.error.c_str());
        CHECK(def.fighter.id == expected[i].id && def.archetype == expected[i].archetype && def.threatCost == expected[i].cost);
        CHECK(def.fighter.parryWindow == 0);                                                    // enemies block, they never parry
        CHECK(def.displayName.size() >= 9 && def.counterHint.size() >= 60);                     // UTF-8: three bytes per character
    }
    BossDef gonzo;
    CHECK(LoadBoss(Parse(ReadData("bosses/chapter1.json")).Find("bosses")->array[0], gonzo).ok);
    CHECK(gonzo.fighter.id == "boss_gonzo" && gonzo.displayName == "鬼面" && gonzo.title == "无旗军组头" && gonzo.phases.size() == 3);
    CHECK(gonzo.phases[0].mechanic == "spear_stuck" && gonzo.phases[1].mechanic == "charge_feint" && gonzo.phases[2].mechanic == "call_ashigaru");
    const MoveDef* stuck = Find(gonzo.fighter, "move_gonzo_stuck"), *charge = Find(gonzo.fighter, "move_gonzo_charge"), *quick = Find(gonzo.fighter, "move_gonzo_quick_charge");
    CHECK(stuck && charge && quick);
    if (stuck && charge && quick) CHECK(stuck->recovery >= 150 && stuck->recovery >= 3 * charge->recovery && quick->startup < charge->startup);
    CHECK(gonzo.roles.size() == gonzo.fighter.moves.size());
    bool known = false;
    for (std::size_t i = 0; list && i < list->array.size(); ++i) known = known || list->array[i].Str("id", "") == gonzo.summon.enemyId;
    CHECK(known);
    // From the first phase on he has something that breaks a guard, something that catches a dodge, and time to read both.
    for (const BossPhaseDef& phase : gonzo.phases) for (const Telegraph wanted : {Telegraph::Normal, Telegraph::Unparryable, Telegraph::Undodgeable, Telegraph::Charge}) {
        bool has = false;
        for (const std::string& id : phase.moves) if (const MoveDef* m = Find(gonzo.fighter, id); m && m->telegraph == wanted && m->damage > 0) { has = true; CHECK(wanted == Telegraph::Normal || id == "move_gonzo_quick_charge" || m->startup >= 42); }
        CHECK(has);
    }
}

// Replaces numbers in the shipped files at random and fights whatever still loads. The sanitizer build watches the arithmetic.
void TypingMistakes() {
    const std::string files[] = {ReadData("enemies/chapter1.json"), ReadData("bosses/chapter1.json")};
    const std::string wrong[] = {"0", "-1", "1e-9", "1e9", "1e300", "36000", "1", "0.5", "null", "\"x\"", "1e6", "999999"};
    const std::string digits = "0123456789.-+e";
    Rng rng(2026);
    int fought = 0, refused = 0;
    for (int round = 0; round < 600; ++round) {
        const bool boss = round % 3 == 0;
        std::string text = files[boss ? 1 : 0];
        for (std::uint32_t edits = 1 + rng.Below(3); edits > 0; --edits) {
            std::vector<std::size_t> numbers;
            for (std::size_t i = 1; i < text.size(); ++i) if (text[i - 1] == ' ' && ((text[i] >= '0' && text[i] <= '9') || text[i] == '-')) numbers.push_back(i);
            const std::size_t from = numbers[rng.Below(static_cast<std::uint32_t>(numbers.size()))];
            std::size_t to = from;
            while (to < text.size() && digits.find(text[to]) != std::string::npos) ++to;
            text = text.substr(0, from) + wrong[rng.Below(12)] + text.substr(to);
        }
        const JsonValue file = Parse(text);
        for (const JsonValue& json : file.Find(boss ? "bosses" : "enemies")->array) {
            Sim s(static_cast<std::uint64_t>(round) + 1, 2, HeroOf(Rank::Peasant));
            if (boss) {
                if (!LoadBoss(json, s.bossDef).ok) { ++refused; continue; }
                s.bossId = s.world.Add(s.bossDef.fighter, Team::Enemy, {4, 0}, {-1, 0});
                if (round % 2) s.world.FindMutable(s.bossId)->health *= 0.3f;
            } else {
                EnemyDef def;
                if (!LoadEnemy(json, def).ok) { ++refused; continue; }
                s.enemies.push_back({s.world.Add(def.fighter, Team::Enemy, {5, 0}, {-1, 0}), def, {}});
            }
            ++fought;
            for (int i = 0; i < 400; ++i) s.Step(i % 40 < 20 ? Guard({1, 0}) : Run({rng.Unit() - 0.5f, rng.Unit() - 0.5f}));
            for (const Fighter& f : s.world.Fighters()) CHECK(std::isfinite(f.position.x) && std::isfinite(f.position.y) && f.health >= 0);
        }
    }
    std::printf("  typing mistakes: %d definitions refused, %d fought\n", refused, fought);
    CHECK(refused > 100 && fought > 500);
}

// What chapter 2 adds. A stance that gives blows back has to be heard, a circle has to show long enough, and a lane is no ball.
void NewWarnings() {
    EnemyDef def;
    const std::string braces = Edited(kEnemy, "canBrace", "true");
    const auto counter = [&](const std::string& json) { return Edited(braces, "counter", json); };
    const std::string good = R"({"from":30,"health":20,"posture":30,"halfAngle":45,"state":"twin_brace"})";
    CHECK(Good(LoadEnemy(Parse(counter(good)), def)) && def.counterState == "twin_brace" && def.fighter.counter.from == 30 && def.fighter.counter.posture == 30);
    CHECK(Good(LoadEnemy(Parse(braces), def)) && def.counterState.empty());
    Rejects(LoadEnemy, counter(Edited(good, "state", "")), "counter.state: must name the mechanicState whose sound begins with the stance");
    for (const char* bad : {"\"\"", "3", "null", "[]"}) Rejects(LoadEnemy, counter(Edited(good, "state", bad)), "counter.state");
    Rejects(LoadEnemy, Edited(counter(good), "canBrace", ""), "counter: only works in a Brace");
    Rejects(LoadEnemy, Edited(counter(good), "canBrace", "false"), "counter: only works in a Brace");

    const auto withMove = [](const std::string& move) { return Edited(kEnemy, "moves", "[" + kBlow + "," + move + "]"); };
    const std::string pot = R"({"id":"move_pot","startup":40,"damage":20,"range":9,"telegraph":"unparryable","blast":{"radius":2.3,"flight":20,"fuse":45,"kick":5}})";
    CHECK(Good(LoadEnemy(Parse(withMove(pot)), def)));
    CHECK(Good(LoadEnemy(Parse(withMove(Edited(pot, "blast", R"({"radius":2,"flight":10,"fuse":20})"))), def)));
    Rejects(LoadEnemy, withMove(Edited(pot, "blast", R"({"radius":2,"flight":9,"fuse":20})")), "moves[1].blast: the circle must show for at least 30 ticks before it goes off (move_pot)");
    for (const char* name : {"\"heavy\"", "\"undodgeable\"", "\"charge\""}) Rejects(LoadEnemy, withMove(Edited(pot, "telegraph", name)), "moves[1].telegraph: a blast lands as a circle");

    const std::string lane = R"({"id":"move_row","startup":48,"tracking":38,"damage":12,"telegraph":"projectile","lane":true})";
    CHECK(Good(LoadEnemy(Parse(withMove(lane)), def)) && def.fighter.moves[1].projectileSpeed == 0 && def.fighter.moves[1].telegraph == Telegraph::Projectile);
    Rejects(LoadEnemy, withMove(Edited(lane, "lane", "false")), "moves[1].projectileSpeed: must go together with the projectile telegraph (move_row)");
    Rejects(LoadEnemy, withMove(Edited(lane, "lane", "1")), "moves[1].lane: must be true or false");
    Rejects(LoadEnemy, withMove(Edited(lane, "projectileSpeed", "20")), "moves[1].lane: needs damage");
    Rejects(LoadEnemy, withMove(Edited(lane, "telegraph", "\"unparryable\"")), "moves[1].lane: needs damage");
    Rejects(LoadEnemy, withMove(Edited(Edited(lane, "damage", "0"), "postureDamage", "0")), "moves[1].lane: needs damage");
    Rejects(LoadEnemy, withMove(Edited(Edited(lane, "tracking", "0"), "startup", "29")), "moves[1].startup: this telegraph needs at least 30 ticks");     // one has to walk out of it

    // What holds, slows, pushes or goes off is an attack, whatever its damage: it needs a warning as well, and as long a one.
    const std::string soft = R"({"id":"move_soft","startup":30,"tracking":20,"damage":0,"postureDamage":0,"telegraph":"unparryable"})";
    for (const auto& [key, value] : {std::pair{"hold", "60"}, std::pair{"slow", "60"}, std::pair{"push", "0.5"}, std::pair{"blast", R"({"radius":2,"fuse":30})"}}) {
        const std::string move = Edited(soft, key, value);
        CHECK(Good(LoadEnemy(Parse(withMove(move)), def)));
        Rejects(LoadEnemy, withMove(Edited(move, "telegraph", "\"none\"")), "moves[1].telegraph: an attack that hurts must announce itself (move_soft)");
        Rejects(LoadEnemy, withMove(Edited(move, "startup", "29")), "moves[1].startup: this telegraph needs at least 30 ticks (move_soft)");
        Rejects(LoadEnemy, withMove(Edited(move, "tracking", "21")), "moves[1].tracking: must end at least 10 ticks before the attack lands (move_soft)");
        Rejects(LoadEnemy, Edited(kEnemy, "moves", "[" + move + "]"), "moves: needs at least one attack that hurts");      // with nothing else he is no enemy
    }
    Rejects(LoadEnemy, withMove(Edited(soft, "blast", R"({"radius":2,"fuse":1})")), "moves[1].blast: the circle must show for at least 30 ticks");
    CHECK(Good(LoadEnemy(Parse(withMove(Edited(Edited(Edited(soft, "telegraph", "\"none\""), "tracking", "0"), "startup", "1"))), def)));      // what does nothing to anybody needs none
}

const std::string kPair = R"({"id":"boss_pair","displayName":"双","title":"刀","counterHint":"换着弹","maxHealth":600,"maxPosture":200,"moveSpeed":3.5,
    "moves":[{"id":"move_pair_cut","role":"strike","startup":30,"damage":5}],
    "members":[{"id":"boss_one","displayName":"一","beside":[0,-1],"moves":[{"id":"move_one_grasp","role":"special","startup":40,"damage":9,"telegraph":"unparryable"}]},{"id":"boss_two","displayName":"二","beside":[0,1],"moveSpeed":4}],
    "phases":[{"healthBelow":1,"mechanic":"load_any","moves":["move_pair_cut"]},{"healthBelow":0.5,"mechanic":"load_any","moves":["move_pair_cut","move_one_grasp"]}]})";
void Members() {
    CHECK(RegisterMechanic({"load_any", nullptr, {}, {}, {}, {}}));
    BossDef def;
    const bool read = Good(LoadBoss(Parse(kPair), def)) && def.members.size() == 2 && def.members[0].roles.size() == 2 && def.phases.size() == 2;
    CHECK(read);
    if (!read) return;
    CHECK(def.phases[1].moves.size() == 2);
    CHECK(def.fighter.moves.size() == 1 && def.members[0].fighter.moves.size() == 2 && def.members[0].roles[1] == BossRole::Special && def.members[1].fighter.moves.size() == 1);
    CHECK(def.members[1].fighter.moveSpeed == 4 && def.members[0].fighter.moveSpeed == 3.5f && def.members[1].fighter.maxHealth == 600 && def.members[1].displayName == "二" && def.members[1].beside.y == 1);

    // One thing at a time is changed in the first member, or in the list, or in the boss.
    const auto one = [](const std::string& key, const std::string& value) {
        JsonValue json = Parse(kPair);
        for (auto& [name, list] : json.object) if (name == "members") list.array[0] = Parse(Edited(WriteJson(list.array[0], false), key, value));
        return WriteJson(json, false);
    };
    for (const char* key : {"maxHealth", "maxPosture", "postureRegenPerSecond", "brokenTicks", "downTicks"}) Rejects(LoadBoss, one(key, "10"), std::string("members[0].") + key + ": is that of the boss");
    Rejects(LoadBoss, one("id", ""), "members[0].id: must be a non-empty string");
    Rejects(LoadBoss, one("id", "\"enemy_one\""), "members[0].id: must start with boss_");
    Rejects(LoadBoss, one("id", "\"boss_pair\""), "members[0].id: the boss himself has it already");
    Rejects(LoadBoss, one("id", "\"boss_two\""), "members[1].id: another member has it already");
    Rejects(LoadBoss, one("displayName", ""), "members[0].displayName:");
    for (const char* bad : {"", "3", "[1]", "[1,2,3]", "[1,null]", "[11,0]"}) Rejects(LoadBoss, one("beside", bad), "members[0].beside: must be two numbers");
    Rejects(LoadBoss, one("beside", "[0,0.9]"), "members[1].beside: stands on the spot of boss_one");
    Rejects(LoadBoss, one("moves", "3"), "members[0].moves:");
    Rejects(LoadBoss, one("moves", R"([{"id":"move_one_grasp","startup":40,"damage":9}])"), "members[0].moves[1].role");
    Rejects(LoadBoss, one("moves", R"([{"id":"move_one_grasp","role":"strike","startup":10,"damage":9}])"), "members[0].moves[1].startup: this telegraph needs");   // the promise holds for him as well
    Rejects(LoadBoss, one("moves", R"([{"id":"move_pair_cut","role":"strike","startup":30,"damage":9}])"), "members[0].moves[1]");          // a name twice
    Rejects(LoadBoss, one("moves", "[]"), "moves: this fighter has no move 'move_one_grasp'");                                              // a phase asks for it
    for (const char* key : {"phases", "summon", "title", "counterHint", "tuning"}) Rejects(LoadBoss, one(key, "{}"), std::string("members[0].") + key);
    for (const char* bad : {"2", "[]", "{}", R"([{"id":"boss_one","displayName":"一","beside":[0,-1]}])"}) Rejects(LoadBoss, Edited(kPair, "members", bad), "members: must be an array of 2 to 4 bodies");
    Rejects(LoadBoss, Edited(kPair, "members", "[1,2]"), "members[0].must be an object");
    Rejects(LoadBoss, Edited(kPair, "downTicks", "120"), "downTicks: several bodies with one bar fall for good");

    // The counter is that of the boss, or a member has one of his own; it has to be heard in both cases.
    const std::string braces = Edited(Edited(kPair, "canBrace", "true"), "counter", R"({"from":30,"health":20,"posture":30,"halfAngle":45,"state":"pair_brace"})");
    CHECK(Good(LoadBoss(Parse(braces), def)) && def.counterState == "pair_brace" && def.members[0].counterState == "pair_brace");
    CHECK(Good(LoadBoss(Parse(one("canBrace", "true")), def)) && def.members[0].fighter.canBrace && !def.members[1].fighter.canBrace);
    Rejects(LoadBoss, one("counter", R"({"from":30,"health":20,"posture":30,"halfAngle":45,"state":"pair_brace"})"), "members[0].counter: only works in a Brace");
    Rejects(LoadBoss, Edited(braces, "counter", R"({"from":30,"health":20,"posture":30,"halfAngle":45})"), "counter.state:");

    // A mechanic is known or the file is refused, and what it needs may lie with any of the bodies.
    const auto phases = [](const std::string& mechanic) { return Edited(kPair, "phases", R"([{"healthBelow":1,"mechanic":")" + mechanic + R"(","moves":["move_pair_cut","move_one_grasp"]}])"); };
    CHECK(RegisterMechanic({"load_special", nullptr, {}, {BossRole::Special}, {}, {}}) && RegisterMechanic({"load_charge", nullptr, {}, {BossRole::Charge}, {}, {}}));
    CHECK(Good(LoadBoss(Parse(phases("load_special")), def)) && def.phases[0].mechanic == "load_special");
    Rejects(LoadBoss, phases("load_charge"), "phases");
    for (const char* bad : {"load_specia", "Load_special", "load_special ", "gensai_volley2"}) Rejects(LoadBoss, phases(bad), "mechanic");
}

}  // namespace

int main() { BadEnemies(); BadBosses(); NewWarnings(); Members(); ChapterOne(); TypingMistakes(); return Report("ai_load"); }
