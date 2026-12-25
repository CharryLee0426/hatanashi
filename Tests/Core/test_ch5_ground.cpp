// What the brain of 严景 stands on, DESIGN.md 4.4 and ARCHITECTURE.md 14.2, rule by rule: a stance that gives back what strikes it from the front, a spear in a post, three blows with one key,
// a black banner that is met with a banner, his two attendants, order against order, the last part without any of it, and parts that somebody has come through before. No brain of his is
// needed for it: whoever writes that finds here how each of them is used.
#include "../../Source/HataCore/Private/GenkeiGround.h"
#include "BotsOrders.h"
#include "Chapter5.h"
using namespace shipped;
using namespace hata::ai_detail;

namespace {

constexpr Vec2 kRight{1, 0}, kLeft{-1, 0};
const BossDef& Genkei() { return Five().genkei; }

FighterDef TheTaisho(float health = 100000) { FighterDef hero = HeroIn(Five().content, "ch5", Rank::Taisho); hero.maxHealth = health; hero.maxPosture = 100000; return hero; }

struct Keep {
    CombatWorld w;
    FighterId me = kNoFighter, he = kNoFighter;
    std::vector<WorldEvent> told;
    std::vector<CombatEvent> blows;
    std::vector<std::pair<FighterId, BrainMemory>> minds;                                   // his attendants think with their own brain
    AttackTokens tokens{2};
    Rng rng{7};
    explicit Keep(Vec2 mine = {-2, 0}, Vec2 his = {0, 0}) { me = w.Add(TheTaisho(), Team::Player, mine, kRight); he = AddBoss(w, Genkei(), his, kLeft).at(0); }
    Fighter& Of(FighterId id) { return *w.FindMutable(id); }
    Fighter& Me() { return Of(me); }
    Fighter& He() { return Of(he); }
    FighterId Man(Vec2 at) { const FighterId id = w.Add(Attendant().fighter, Team::Enemy, at, kLeft); minds.push_back({id, {}}); return id; }
    BrainMemory& Mind(FighterId id) { for (auto& [who, mind] : minds) if (who == id) return mind; std::abort(); }
    void Step(int ticks = 1) {
        for (int i = 0; i < ticks; ++i) {
            for (auto& [id, mind] : minds) w.Submit(id, ThinkEnemy(Attendant(), mind, w, id, me, tokens, rng));
            w.Step(true);
            told.insert(told.end(), w.WorldEvents().begin(), w.WorldEvents().end());
            blows.insert(blows.end(), w.Events().begin(), w.Events().end());
        }
    }
    void Mine(const char* move, Vec2 way = kRight) { w.Submit(me, {CommandKind::Attack, way, move}); }
    void His(const char* move, Vec2 way = kLeft) { w.Submit(he, {CommandKind::Attack, way, move}); }
    int Told(WorldEventKind kind) const { return static_cast<int>(std::count_if(told.begin(), told.end(), [&](const WorldEvent& e) { return e.kind == kind; })); }
    int Outcomes(FighterId by, HitOutcome outcome) const { return static_cast<int>(std::count_if(blows.begin(), blows.end(), [&](const CombatEvent& e) { return e.attacker == by && e.outcome == outcome; })); }
    // One light blow of his that falls now, and then he stands again.
    void Light(int after = 30) { Mine("move_player_katana_1"); Step(after); }
};

// ---- 一: the stance ------------------------------------------------------------------------------------------------------------------------------

void HeGivesItBack() {
    const CounterDef& counter = Genkei().fighter.counter;
    CHECK(counter.from == 30 && counter.health == 6 && counter.posture == 30 && counter.halfAngle == 45 && Genkei().counterState == "genkei_brace");
    // ahead: from where the blow comes, seen from him, in degrees; begins: so many ticks after he has taken the stance the blow begins.
    const auto struck = [](float degrees, int begins, const char* move = "move_player_katana_1") {
        const float a = degrees * 0.01745329f;
        Keep k({-2 * std::cos(a), 2 * std::sin(a)}, {});
        k.w.Submit(k.he, {CommandKind::Brace, kLeft, {}}); k.Step(std::max(begins, 0) + 1);
        CHECK(k.He().phase == Phase::Brace);
        const float health = k.Me().health; k.Mine(move, Vec2{} - k.Me().position); k.Step(40);
        return std::pair<float, float>{health - k.Me().health, k.He().def.maxHealth - k.He().health};
    };
    { const auto [mine, his] = struck(0, 40); CHECK(mine == 6 && his == 0); }
    { const auto [mine, his] = struck(44, 40); CHECK(mine == 6 && his == 0); }
    { const auto [mine, his] = struck(0, 40, "move_player_katana_heavy"); CHECK(mine == 6 && his == 0); }
    { const auto [mine, his] = struck(50, 40); CHECK(mine == 0 && his > 0); }
    { const auto [mine, his] = struck(180, 40); CHECK(mine == 0 && his > 0); }
    { const auto [mine, his] = struck(0, 5); CHECK(mine == 0 && his > 0); }                 // the shaft is not on the ground yet when it lands
    {   // A blow that had begun before he took the stance is a blow like any other, however late it falls.
        Keep k; k.Mine("move_player_katana_heavy"); k.Step(1); k.Of(k.me).def.moves[static_cast<std::size_t>(k.Me().moveIndex)].startup = 60;
        k.w.Submit(k.he, {CommandKind::Brace, kLeft, {}}); const float health = k.Me().health; k.Step(70); CHECK(k.Me().health == health && k.He().health < k.He().def.maxHealth);
    }
    // He turns more slowly while he stands like that, and as fast as ever afterwards.
    Keep k; TurnsAt(Genkei(), k.He(), 120); CHECK(k.He().def.turnDegreesPerSecond == 120);
    k.w.SetTransform(k.me, {0, 2}, kRight); k.w.Submit(k.he, {CommandKind::Move, {0, 1}, {}}); k.Step(10); const float slow = std::fabs(k.He().facing.y);
    TurnsAt(Genkei(), k.He(), 0); CHECK(k.He().def.turnDegreesPerSecond == 300 && slow > 0.3f && slow < 0.36f);
}

// ---- 一: the spear in the post --------------------------------------------------------------------------------------------------------------------

void TheSpearIsCaught() {
    const auto post = [](Keep& k, Vec2 at, const char* tag = "pillar") { PropDef p; p.kind = PropKind::Cover; p.at = at; p.radius = 0.5f; p.hits = 0; p.tag = tag; return k.w.AddProp(p); };
    {   // Behind the post he is safe, and the spear stays in it.
        Keep k({-3, 0}); const std::int32_t pillar = post(k, {-1.6f, 0}); k.His("move_genkei_thrust_1"); k.Step(40);
        CHECK(k.Told(WorldEventKind::Caught) == 1 && k.Me().health == k.Me().def.maxHealth && k.He().caught == pillar);
        for (const WorldEvent& e : k.told) if (e.kind == WorldEventKind::Caught) CHECK(e.who == k.he && e.thing == pillar && e.id == "pillar" && std::fabs(e.at.x + 1.1f) < 1e-3f);
        BrainMemory memory; CHECK(GetStuck(Genkei(), memory, k.He(), k.w.Now(), "genkei_stuck") && memory.mechanicState == "genkei_stuck" && memory.timer == k.w.Now() + 165);
        k.Step(164); CHECK(k.He().phase == Phase::Recovery); k.Step(2); CHECK(k.He().phase == Phase::Idle);
        k.w.SetTransform(k.me, {-1.5f, 1.5f}, {1, -1}); k.told.clear(); k.His("move_genkei_thrust_1", {-1.5f, 1.5f}); k.Step(40); CHECK(k.Told(WorldEventKind::Caught) == 0);      // the next one is free again
    }
    { Keep k({-1.2f, 0}); post(k, {-3, 0}); k.His("move_genkei_thrust_1"); k.Step(40); CHECK(k.Told(WorldEventKind::Caught) == 0 && k.Me().health < k.Me().def.maxHealth); }      // in him it has come to its end
    { Keep k({-9, 0}); post(k, {-4.5f, 0}); k.His("move_genkei_thrust_1"); k.Step(40); CHECK(k.Told(WorldEventKind::Caught) == 0); }                                               // out of its reach
    { Keep k({-9, 0}); post(k, {-2, 0.6f}); k.His("move_genkei_thrust_1"); k.Step(40); CHECK(k.Told(WorldEventKind::Caught) == 0); }                                              // beside its line
    { Keep k({-3, 0}); post(k, {-1.6f, 0}, "bamboo"); k.His("move_genkei_thrust_1"); k.Step(40); CHECK(k.Told(WorldEventKind::Caught) == 0); }                                     // into bamboo it goes
    { Keep k({-3, 0}); post(k, {-1.6f, 0}); k.His("move_genkei_cut_1"); k.Step(45); CHECK(k.Told(WorldEventKind::Caught) == 0); }                                                  // a sword does not stay in it
    { Keep k({-8, 3}); post(k, {-5, 0}); k.His("move_genkei_charge"); k.Step(90); CHECK(k.Told(WorldEventKind::Caught) == 1); for (const WorldEvent& e : k.told) if (e.kind == WorldEventKind::Caught) CHECK(std::fabs(e.at.x + 4.5f) < 1e-3f); }   // the run too
}

// ---- 二: three with one key -----------------------------------------------------------------------------------------------------------------------

void ThreeWithOneKey() {
    const auto reads = [](Keep& k) { k.He().reading = {120, 35}; };
    {   // The third is parried whichever way he looks, and it costs the striker 35 posture and no more.
        Keep k; reads(k); k.w.SetTransform(k.he, {}, kRight); const float whole = k.Me().posture;
        k.Light(); CHECK(k.w.SameKeys(k.me) == 1 && k.Outcomes(k.me, HitOutcome::Hit) == 1); k.w.SetTransform(k.me, {-2, 0}, kRight);
        k.Light(); CHECK(k.w.SameKeys(k.me) == 2 && k.Told(WorldEventKind::KeysRead) == 0); k.w.SetTransform(k.me, {-2, 0}, kRight);
        const float health = k.He().health; k.Mine("move_player_katana_1"); k.Step(1); CHECK(k.Told(WorldEventKind::KeysRead) == 1 && k.w.SameKeys(k.me) == 0);
        k.Step(12); CHECK(k.Outcomes(k.me, HitOutcome::Parried) == 1 && k.He().health == health && k.Me().posture - whole > 34 && k.Me().posture - whole <= 35);
        k.Step(30); k.w.SetTransform(k.me, {-2, 0}, kRight); k.Light(); CHECK(k.w.SameKeys(k.me) == 1 && k.He().health < health);                                              // and he begins anew
    }
    // A string is one key, pressed again and again; the blow that ends it is another one, and so is a thrust.
    {
        Keep k; reads(k); k.Mine("move_player_katana_1"); k.Step(16); k.Mine("move_player_katana_2"); k.Step(17); CHECK(k.w.SameKeys(k.me) == 2); k.Mine("move_player_katana_3"); k.Step(10); CHECK(k.Told(WorldEventKind::KeysRead) == 1);
    }
    for (const char* other : {"move_player_katana_heavy", "move_player_katana_thrust"}) {
        Keep k; reads(k); k.Light(); k.Light(); k.Mine(other); k.Step(40); CHECK(k.Told(WorldEventKind::KeysRead) == 0 && k.w.SameKeys(k.me) == 1 && k.Outcomes(k.me, HitOutcome::Parried) == 0);
    }
    // To wait a moment is an answer too: only what falls into two seconds counts.
    { Keep k; reads(k); k.Light(); k.Light(100); k.Light(); CHECK(k.Told(WorldEventKind::KeysRead) == 0 && k.w.SameKeys(k.me) == 2); k.Step(121); CHECK(k.w.SameKeys(k.me) == 0); }
    for (const int apart : {119, 120}) {                                                   // from the beginning of the first to the beginning of the third, to the tick
        Keep k; reads(k); k.Mine("move_player_katana_1"); k.Step(60); k.Mine("move_player_katana_1"); k.Step(apart - 60); k.Mine("move_player_katana_1"); k.Step(1); CHECK(k.Told(WorldEventKind::KeysRead) == (apart < 120)); CHECK(k.w.SameKeys(k.me) == (apart < 120 ? 0 : 2));
    }
    // While he recovers or reels he counts nothing: that is when it is the player's turn.
    { Keep k; reads(k); k.He().phase = Phase::Recovery; k.He().moveIndex = 0; k.He().phaseTick = 0; k.He().def.moves[0].recovery = 10000; k.He().staggerImmune = 10000; for (int i = 0; i < 5; ++i) { k.w.SetTransform(k.me, {-2, 0}, kRight); k.Light(); } CHECK(k.Told(WorldEventKind::KeysRead) == 0 && k.w.SameKeys(k.me) == 0); }
    // And somebody who does not read never does.
    { Keep k; for (int i = 0; i < 5; ++i) { k.w.SetTransform(k.me, {-2, 0}, kRight); k.Light(); } CHECK(k.Told(WorldEventKind::KeysRead) == 0 && k.w.SameKeys(k.me) == 0); }
}

// ---- 三: the black banner -------------------------------------------------------------------------------------------------------------------------

void TheBlackBanner() {
    const Tuning& tuning = Genkei().tuning;
    for (int n = 0; n < 7; ++n) { const BlackBanner b = BlackBannerNow(tuning, n); CHECK(b.circle == 5.0f + static_cast<float>(n) && std::fabs(b.share - std::min(0.4f + 0.2f * static_cast<float>(n), 1.0f)) < 1e-5f); }
    const auto stands = [](Keep& k, Vec2 at) { k.He().posture = 200; PlantBlack(k.w, Genkei(), k.he, at, BlackBannerNow(Genkei().tuning, 0)); };
    const auto back = [](Keep& k) { const float before = k.He().posture; k.Step(60); return before - k.He().posture; };
    { Keep k({-12, 0}); stands(k, {2, 0}); CHECK(std::fabs(back(k) - 28) < 0.5f); k.w.SetTransform(k.he, {8, 0}, kLeft); k.Step(); CHECK(std::fabs(back(k) - 6) < 0.2f); }          // in the circle, and out of it
    {   // Cut down with three blows; nobody wins it by standing there.
        Keep k({0.5f, 0}, {9, 0}); stands(k, {2, 0}); k.Step(200); CHECK(k.w.Field()->owner == FieldOwner::Enemy && k.w.Field()->progress == 0);
        for (int i = 0; i < 3; ++i) { CHECK(k.Told(WorldEventKind::FieldFallen) == 0); k.w.SetTransform(k.me, {0.5f, 0}, kRight); k.Light(); }
        CHECK(k.Told(WorldEventKind::FieldFallen) == 1 && k.w.Field()->prop == 0);
        k.w.SetTransform(k.he, {2, 0}, kLeft); k.Step(); CHECK(std::fabs(back(k) - 6) < 0.2f);
        stands(k, {4, 4}); CHECK(k.w.Field()->prop != 0 && k.w.Field()->circle == 5);                                                                                               // and he plants the next one
    }
    {   // It shelters nobody: he takes in the circle what he takes everywhere, in health and in posture. And how many blows it stands is a number of his.
        const auto taken = [&](bool banner) {
            Keep k({-2, 0}, {0, 0}); if (banner) stands(k, {3, 0}); k.Step(2); k.He().posture = 0; const float health = k.He().health; float most = 0; k.Mine("move_player_katana_heavy"); for (int i = 0; i < 60; ++i) { k.Step(); most = std::max(most, k.He().posture); }
            return std::pair<float, float>{health - k.He().health, most};
        };
        const auto in = taken(true), out = taken(false); CHECK(in.first > 0 && in.first == out.first && in.second > 0 && in.second == out.second); if (in != out) std::printf("  in his circle he takes %.1f and %.1f, outside %.1f and %.1f\n", static_cast<double>(in.first), static_cast<double>(in.second), static_cast<double>(out.first), static_cast<double>(out.second));
        BossDef thin = Genkei(); for (auto& [name, value] : thin.tuning) if (name == "pole_hits") value = 1; Keep t({0.5f, 0}, {9, 0}); PlantBlack(t.w, thin, t.he, {2, 0}, BlackBannerNow(tuning, 0)); t.Light(); CHECK(t.Told(WorldEventKind::FieldFallen) == 1);
    }
    {   // His own banner inside the circle: neither is good for anything, for as long as both stand.
        Keep k({-1.5f, 0}, {4, 0}); stands(k, {2, 0}); k.w.Add(Attendant().fighter, Team::Enemy, {3, 3}, kLeft); k.w.Add(Attendant().fighter, Team::Enemy, {3, -3}, kLeft);      // against one alone a banner is worth nothing (2.5)
        k.w.Submit(k.me, {CommandKind::Plant, {}, {}}); k.Step(22); CHECK(k.w.BannerOf(k.me) && k.w.BannersMeet() && k.Me().gains.guardShare == 1.0f);
        CHECK(std::fabs(back(k) - 6) < 0.2f);
        k.w.LiftField(); k.Step(2); CHECK(!k.w.BannersMeet() && k.Me().gains.guardShare < 1.0f);                                                                 // his own is worth something again
    }
    {   // One that stands too far away meets nothing.
        Keep k({-6, 0}, {4, 0}); stands(k, {2, 0}); k.w.Add(Attendant().fighter, Team::Enemy, {0, 3}, kLeft); k.w.Add(Attendant().fighter, Team::Enemy, {0, -3}, kLeft); k.w.Submit(k.me, {CommandKind::Plant, {}, {}}); k.Step(22); CHECK(k.w.BannerOf(k.me) && !k.w.BannersMeet() && k.Me().gains.guardShare < 1.0f && back(k) > 27);
    }
    {   // One that he has given up is a bait and nothing else.
        Keep k({-1.5f, 0}, {4, 0}); stands(k, {2, 0}); k.w.Submit(k.me, {CommandKind::Plant, {}, {}}); k.Step(26); CHECK(k.w.BannersMeet());
        k.w.SetTransform(k.me, {-6, 0}, kRight); for (int i = 0; i < 45; ++i) { k.w.Submit(k.me, {CommandKind::Plant, {}, {}}); k.Step(); } CHECK(k.Told(WorldEventKind::BannerLeft) == 1 && !k.w.BannersMeet() && k.w.Field()->prop != 0);
    }
    {   // The banner of Higaki is not of this kind: two of them in one circle are both worth what they were.
        Keep k({-1.5f, 0}, {4, 0}); k.w.RaiseField(FieldDef{}, {2, 0}); k.w.FieldLord(k.he); k.w.GiveField(FieldOwner::Enemy, 0, false, k.he); k.w.PlantField({2, 0}, 3, 5, 28);
        k.w.Submit(k.me, {CommandKind::Plant, {}, {}}); k.Step(26); CHECK(k.w.BannerOf(k.me) && k.w.Field()->owner == FieldOwner::Enemy && k.w.Field()->circle == 5 && !k.w.BannersMeet());
    }
}

// ---- 三 and 四: the attendants --------------------------------------------------------------------------------------------------------------------

void TheAttendants() {
    {   // By themselves they cut, and nothing else, however long it lasts.
        Keep k({-4, 0}, {12, 0}); const FighterId one = k.Man({0, 1}), two = k.Man({0, -1}); std::set<std::string> done;
        for (int i = 0; i < 1800; ++i) { k.Step(); for (const FighterId id : {one, two}) if (const Fighter& f = k.Of(id); f.moveIndex >= 0) done.insert(f.def.moves[static_cast<std::size_t>(f.moveIndex)].id); }
        CHECK(done == std::set<std::string>{"move_attendant_cut"} && k.Outcomes(one, HitOutcome::Hit) > 3 && k.Outcomes(two, HitOutcome::Hit) > 3);
    }
    {   // From the end of one cut to the next there are seventy ticks at least, so there is time to answer.
        Keep k({-1.8f, 0}, {12, 0}); const FighterId one = k.Man({0, 0}); std::vector<Tick> began; for (int i = 0; i < 3000; ++i) { k.Step(); if (k.Of(one).phase == Phase::Startup && k.Of(one).phaseTick == 0) began.push_back(k.w.Now()); }
        const MoveDef& cut = career::MoveNamed(Attendant().fighter, "move_attendant_cut"); int least = 100000; for (std::size_t i = 1; i < began.size(); ++i) least = std::min(least, began[i] - began[i - 1]);
        CHECK(began.size() > 8 && least >= cut.startup + cut.active + cut.recovery + 70 && least <= cut.startup + cut.active + cut.recovery + 100); if (least > 176 || least < 160) std::printf("  the shortest time between two cuts: %d\n", least);
    }
    {   // Told to run, both run, each once.
        Keep k({-6, 0}, {12, 0}); const FighterId one = k.Man({0, 1}), two = k.Man({0, -1}); k.Step(2);
        CHECK(TellMen(k.w, Genkei(), k.he, OrderKind::Charge) == 2); int rushes = 0;
        for (int i = 0; i < 200; ++i) { k.Step(); for (const FighterId id : {one, two}) { const Fighter& f = k.Of(id); rushes += f.phase == Phase::Startup && f.phaseTick == 1 && f.def.moves[static_cast<std::size_t>(f.moveIndex)].id == "move_attendant_rush"; if (rushes && i < 100 && f.moveIndex >= 0) CHECK(k.Mind(id).mechanicState == "attendant_rush"); } }
        CHECK(rushes == 2);
    }
    {   // Told to shield: a bundle each for 300 ticks. From the front nothing gets through, from the side everything.
        Keep k({-2, 0}, {12, 0}); const FighterId one = k.Man({0, 0}); k.Step(1); k.tokens.SetCapacity(0); CHECK(TellMen(k.w, Genkei(), k.he, OrderKind::Shield) == 1);
        k.Step(33); CHECK(k.Mind(one).mechanicState == "attendant_guard" && k.w.FindProp(k.Mind(one).thing) && k.w.FindProp(k.Mind(one).thing)->hitsLeft == 6);
        HearNames(k.w, Genkei(), k.he, 60); k.Step(3); CHECK(k.Mind(one).mechanicState == "attendant_guard" && k.w.FindProp(k.Mind(one).thing));                                  // whoever stands behind his bundle stays there, whatever name he hears
        const float health = k.Of(one).health; k.Light(); CHECK(k.Of(one).health == health);
        k.w.SetTransform(k.me, {0, 1.8f}, {0, -1}); k.Mine("move_player_katana_1", {0, -1}); k.Step(30); CHECK(k.Of(one).health < health);
        k.Step(300); CHECK(!k.w.FindProp(k.Mind(one).thing) && k.Mind(one).mechanicState != "attendant_guard");
    }
    {   // They hear a name: a cut that is on its way does not fall, and for sixty ticks they do nothing. Somebody who runs already runs on.
        Keep k({-1.8f, 0}, {12, 0}); const FighterId one = k.Man({0, 0}); int guard = 0; while (k.Of(one).phase != Phase::Startup && ++guard < 400) k.Step();
        CHECK(k.Of(one).phase == Phase::Startup); k.blows.clear(); HearNames(k.w, Genkei(), k.he, 60);
        // Sixty of them for whoever has been asked on this tick already, one more for whoever has not.
        int listens = 0; for (int i = 0; i < 80; ++i) { k.Step(); listens += k.Mind(one).mechanicState == "attendant_listens" && k.Of(one).phase == Phase::Idle; } CHECK(listens == 61);
        CHECK(k.blows.empty()); k.Step(300); CHECK(!k.blows.empty());
        TellMen(k.w, Genkei(), k.he, OrderKind::Charge); while (k.Mind(one).mechanicState != "attendant_rush") k.Step(); HearNames(k.w, Genkei(), k.he, 60); k.Step(5); CHECK(k.Mind(one).mechanicState == "attendant_rush" && k.Of(one).phase == Phase::Startup);
    }
    {   // Whoever falls lies there for 640 ticks; after 600 he can be called, with the share that the banner gives, and again when he falls again.
        Keep k({-9, 0}, {12, 0}); const FighterId one = k.Man({0, 0}); k.Step(2);
        for (const float share : {0.4f, 0.6f, 1.0f}) {
            k.Of(one).health = 0; k.Step(1); CHECK(k.w.Lies(one) == "man_lies" && MenWhoLie(k.w, Genkei(), k.he).size() == 1 && MenWhoStand(k.w, Genkei(), k.he, {}).empty());
            k.Step(598); CHECK(CallMen(k.w, Genkei(), k.he, 600, share) == 0); k.Step(2); CHECK(CallMen(k.w, Genkei(), k.he, 600, share) == 1 && k.w.Lies(one) == "man_answers" && CallMen(k.w, Genkei(), k.he, 600, share) == 0);
            k.Step(45); CHECK(k.Of(one).phase != Phase::Down && std::fabs(k.Of(one).health - 90 * share) < 0.5f);
        }
        k.Of(one).health = 0; k.Step(641); CHECK(k.Of(one).phase == Phase::Dead && CallMen(k.w, Genkei(), k.he, 0, 1) == 0);                                                    // nobody has called him
    }
    {   // A man whom one of the player's has taken hold of lets go of his bundle.
        orders::Field s([] { static const career::Place p = [] { career::Place at; at.edge = 20; at.start = {-4, 0}; at.spawns = career::Ring(20); return at; }(); return p; }(), 1, orders::General(100000));
        s.enemies.push_back({s.world.Add(Attendant().fighter, Team::Enemy, {1, 0}, {-1, 0}), Attendant(), {}}); const FighterId one = s.enemies.back().id;
        s.world.FindMutable(one)->told = OrderKind::Shield; s.Wait(40); CHECK(s.enemies[0].memory.mechanicState == "attendant_guard");
        s.Give(OrderKind::Charge, {1, 0}); int held = 0; for (int i = 0; i < 240; ++i) { s.Go(); held += std::any_of(s.world.Fighters().begin(), s.world.Fighters().end(), [&](const Fighter& f) { return f.holding == one; }); if (held > 5) CHECK(!s.world.FindProp(s.enemies[0].memory.thing) || s.enemies[0].memory.thing == 0); }
        CHECK(held > 100);
    }
}

// ---- 四: behind the same pillar once too often -------------------------------------------------------------------------------------------------------

void RoundThePillar() {
    const auto pillar = [](Keep& k, Vec2 at) { PropDef p; p.kind = PropKind::Cover; p.at = at; p.radius = 0.5f; p.hits = 0; p.tag = "pillar"; return k.w.AddProp(p); };
    {   // What stands between the player and a place: the pillar behind which he stands, and nothing when he does not, nor a bundle that somebody carries.
        Keep k({-6, 0}, {2, 0}); const PropId post = pillar(k, {-4, 0}), other = pillar(k, {-4, 5}); CHECK(ShelterFrom(k.w, k.me, k.He().position) == post && ShelterFrom(k.w, k.me, {-6, 9}) == 0 && ShelterFrom(k.w, k.me, {-2, 10}) == other && ShelterFrom(k.w, 99, {}) == 0);
        k.w.SetTransform(k.me, {-6, 2}, kRight); CHECK(ShelterFrom(k.w, k.me, k.He().position) == 0); k.w.SetTransform(k.me, {-2, 0}, kRight); CHECK(ShelterFrom(k.w, k.me, k.He().position) == 0);      // before it he is not behind it
        const FighterId one = k.Man({-0.5f, 0}); k.Step(1); TellMen(k.w, Genkei(), k.he, OrderKind::Shield); k.Step(40); CHECK(k.w.FindProp(k.Mind(one).thing) && ShelterFrom(k.w, k.me, k.He().position) == 0);
    }
    // They come round it, one on each side, and strike at him there. By themselves they would stand before it.
    for (const Vec2 stands : {Vec2{-5.2f, 0}, Vec2{-5.0f, 0.3f}, Vec2{-5.0f, -0.3f}}) for (const int men : {2, 1}) {
        Keep k(stands, {2, 0}); const PropId post = pillar(k, {-4, 0}); std::vector<FighterId> sent{k.Man({0, 1})}; if (men == 2) sent.push_back(k.Man({0, -1}));
        const auto apart = [&] { for (const FighterId id : sent) { Fighter& f = k.Of(id); const Vec2 off = f.position - Vec2{-4, 0}; if (Length(off) < 0.5f + f.def.radius) k.w.SetTransform(id, Vec2{-4, 0} + Normalized(off) * (0.5f + f.def.radius), f.facing); } };
        k.Step(1); CHECK(SendRound(k.w, Genkei(), k.he, post, 400) == men && ShelterFrom(k.w, k.me, k.He().position) == post);
        std::map<FighterId, Vec2> from; const float health = k.Me().health;
        for (int i = 0; i < 300; ++i) { k.Step(); apart(); for (const CombatEvent& e : k.w.Events()) if (e.target == k.me && from.count(e.attacker) == 0) from[e.attacker] = k.Of(e.attacker).position; }
        CHECK(static_cast<int>(from.size()) == men && k.Me().health < health); if (men == 2) CHECK(from.size() == 2 && from[sent[0]].y > stands.y + 0.8f && from[sent[1]].y < stands.y - 0.8f);
        for (const auto& [id, at] : from) CHECK(std::fabs(at.y - stands.y) > 0.8f);
    }
    {   // There too he leaves the player as much time between two cuts as anywhere else.
        Keep k({-5.2f, 0}, {2, 0}); const PropId post = pillar(k, {-4, 0}); const FighterId one = k.Man({-4, 2.5f}); k.Step(1); SendRound(k.w, Genkei(), k.he, post, 2000); std::vector<Tick> began;
        for (int i = 0; i < 1900; ++i) { k.w.SetTransform(k.me, {-5.2f, 0}, kRight); k.Step(); if (k.Of(one).phase == Phase::Startup && k.Of(one).phaseTick == 0) began.push_back(k.w.Now()); }
        const MoveDef& cut = career::MoveNamed(Attendant().fighter, "move_attendant_cut"); CHECK(began.size() > 5 && k.Of(one).round == post); for (std::size_t i = 1; i < began.size(); ++i) CHECK(began[i] - began[i - 1] >= cut.startup + cut.active + cut.recovery + 70);
    }
    {   // He comes out: that is what it was for, and they are as they were. So they are when the time is up, when the thing is gone, and when there is none.
        Keep k({-5.2f, 0}, {2, 0}); const PropId post = pillar(k, {-4, 0}); const FighterId one = k.Man({0, 1}); k.Step(1); SendRound(k.w, Genkei(), k.he, post, 400); k.Step(5); CHECK(k.Of(one).round == post); k.w.SetTransform(k.me, {-9, 4}, kRight); k.Step(2); CHECK(k.Of(one).round == 0);
        SendRound(k.w, Genkei(), k.he, post, 20); k.w.SetTransform(k.me, {-5.2f, 0}, kRight); k.Step(10); CHECK(k.Of(one).round == post); k.Step(15); CHECK(k.Of(one).round == 0);
        SendRound(k.w, Genkei(), k.he, post, 400); k.w.RemoveProp(post); k.Step(2); CHECK(k.Of(one).round == 0 && SendRound(k.w, Genkei(), k.he, post, 400) == 0 && SendRound(k.w, Genkei(), k.he, 0, 400) == 0);
    }
    {   // An order goes first, and so does a name that they hear.
        Keep k({-5.2f, 0}, {2, 0}); const PropId post = pillar(k, {-4, 0}); const FighterId one = k.Man({0, 1}); k.Step(1); SendRound(k.w, Genkei(), k.he, post, 400); TellMen(k.w, Genkei(), k.he, OrderKind::Charge); k.Step(3); CHECK(k.Mind(one).mechanicState == "attendant_rush");
        Keep n({-5.2f, 0}, {2, 0}); const PropId there = pillar(n, {-4, 0}); const FighterId two = n.Man({0, 1}); n.Step(1); SendRound(n.w, Genkei(), n.he, there, 400); HearNames(n.w, Genkei(), n.he, 60); n.Step(5); CHECK(n.Mind(two).mechanicState == "attendant_listens"); const Vec2 at = n.Of(two).position; n.Step(40); CHECK(Length(n.Of(two).position - at) < 0.1f); n.Step(60); CHECK(Length(n.Of(two).position - at) > 1);
    }
}

// ---- 四: order against order ----------------------------------------------------------------------------------------------------------------------

void OrderAgainstOrder() {
    using ai_detail::Duel;
    const std::pair<OrderKind, OrderKind> beats[] = {{OrderKind::Shield, OrderKind::Volley}, {OrderKind::Volley, OrderKind::Charge}, {OrderKind::Charge, OrderKind::Shield}};
    for (const OrderKind mine : {OrderKind::Volley, OrderKind::Charge, OrderKind::Shield}) for (const auto& [right, his] : beats) {
        Keep k({-8, 0}); k.w.TakeBaton(k.me, 5, orders::Nine()); k.Step(5); const Tick since = k.w.Now();
        CHECK(OrdersCross(k.w, his, since) == Duel::Unanswered);
        k.w.Submit(k.me, orders::Orders(mine, kRight)); k.Step(21);
        CHECK(OrdersCross(k.w, his, since) == (mine == right ? Duel::Beaten : Duel::Answered));
        // Whatever of his is still going on when the other one begins his own answers that too. What was over by then does not.
        const Duel now = mine == right ? Duel::Beaten : Duel::Answered; CHECK(OrdersCross(k.w, his, k.w.Now() + 1) == now); const Tick later = k.w.Now() + 10; k.Step(20); CHECK(k.w.Orders()->kind == mine && OrdersCross(k.w, his, later) == now);
        for (int i = 0; i < 700 && k.w.Orders()->kind != OrderKind::None; ++i) k.Step(); CHECK(k.w.Orders()->kind == OrderKind::None && OrdersCross(k.w, his, later) == now); k.Step(1);
        CHECK(OrdersCross(k.w, his, k.w.Now()) == Duel::Unanswered);
    }
    { Keep k; CHECK(OrdersCross(k.w, OrderKind::Volley, 0) == Duel::Unanswered); }             // and whoever has no baton answers nothing
}

// ---- 五: without anything ------------------------------------------------------------------------------------------------------------------------

void EverythingIsPutAway() {
    Keep k({-1.5f, 0}, {6, 0}); k.w.SetPoints({{"attendant", 0, {10, 6}, kLeft, 1}, {"attendant", 1, {10, -6}, kLeft, 1}}); k.w.TakeBaton(k.me, 5, orders::Nine());
    PlantBlack(k.w, Genkei(), k.he, {2, 0}, BlackBannerNow(Genkei().tuning, 2)); const FighterId one = k.Man({3, 4}), two = k.Man({3, -4});
    k.w.Submit(k.me, {CommandKind::Plant, {}, {}}); k.Step(30); k.w.Submit(k.me, orders::Orders(OrderKind::Shield, kRight)); k.Step(30); CHECK(k.w.BannerOf(k.me) && k.w.Orders()->kind == OrderKind::Shield);
    k.Of(two).health = 0; k.Step(1); k.told.clear();
    PutEverythingAway(k.w, Genkei(), k.he); k.Step(2);
    CHECK(!k.w.BannerOf(k.me) && k.w.Field()->prop == 0 && !k.Me().def.canPlant && !k.Me().def.canOrder && k.w.Orders()->away && k.w.Orders()->kind == OrderKind::None);
    CHECK(k.Of(two).phase == Phase::Dead && k.Of(one).out && k.Of(one).phase != Phase::Dead && k.Told(WorldEventKind::OrderWasted) == 0);
    k.Step(400); CHECK(LengthOf(k.Of(one).position - Vec2{10, 6}) < 0.5f && k.Mind(one).mechanicState == "attendant_goes");
    k.w.Submit(k.me, {CommandKind::Plant, {}, {}}); k.Step(2); k.w.Submit(k.me, orders::Orders(OrderKind::Volley, kRight)); k.Step(30); CHECK(!k.w.BannerOf(k.me) && k.w.OrdersGiven(k.me) == 1);
}

// ---- What he has lost before ---------------------------------------------------------------------------------------------------------------------

void PartsBehindHim() {
    const BossDef& whole = Genkei();
    CHECK(Worn(whole, 0).fighter.maxHealth == 960);
    for (int passed = 1; passed <= 7; ++passed) {
        const BossDef worn = Worn(whole, passed);
        const int done = std::min(passed, 4);
        CHECK(std::fabs(worn.fighter.maxHealth - (960 - 38.4f * static_cast<float>(done))) < 0.01f && worn.phases[0].healthBelow == 1.0f);
        for (std::size_t i = 0; i < 5; ++i) {
            const float ends = i + 1 < 5 ? worn.phases[i + 1].healthBelow : 0.0f, health = (worn.phases[i].healthBelow - ends) * worn.fighter.maxHealth;
            CHECK(std::fabs(health - (static_cast<int>(i) < done ? 153.6f : 192.0f)) < 0.02f);
        }
    }
    BossDef without = whole; std::erase_if(without.tuning, [](const auto& one) { return one.first == "worn_share"; }); CHECK(Worn(without, 4).fighter.maxHealth == 960);
    // Which parts that are is in the save, and once he has fallen he stands there whole.
    Profile p = Taisho(); CHECK(BossFor(p, whole, "ch5").fighter.maxHealth == 960);
    p.bossPhasesPassed = {{"ch4", 2}, {"ch5", 3}}; CHECK(std::fabs(BossFor(p, whole, "ch5").fighter.maxHealth - (960 - 3 * 38.4f)) < 0.01f);
    p.times.push_back({}); p.times.back().id = "ch5"; CHECK(BossFor(p, whole, "ch5").fighter.maxHealth < 960); p.times.back().cleared = true; CHECK(BossFor(p, whole, "ch5").fighter.maxHealth == 960);
    // What he asks in the last part he asks of somebody who has stood at the mound of his son; of whoever has not he asks nothing, however often they have met.
    for (const bool mound : {false, true}) for (const bool cleared : {false, true}) {
        Profile q = Taisho(); if (mound) q.SetFlag("flag_ch3_mound_son"); else q.ClearFlag("flag_ch3_mound_son"); q.bossPhasesPassed = {{"ch5", 2}}; q.times.push_back({}); q.times.back().id = "ch5"; q.times.back().cleared = cleared;
        const BossDef his = BossFor(q, whole, "ch5"); CHECK(Tuned(his.tuning, "asks_ticks", -1) == (mound ? 300.0f : 0.0f) && Tuned(his.tuning, "answered_ticks", -1) == 150.0f && his.tuning.size() == whole.tuning.size());
    }
    // Nobody else has worn_share, so nobody else is worn.
    Profile h = Hatamoto(); h.bossPhasesPassed = {{"ch4", 2}}; CHECK(BossFor(h, Four().higaki, "ch4").fighter.maxHealth == Four().higaki.fighter.maxHealth);
}

// The first six hundred ticks of a part, on the clock of his own brain.
void WhatIsNewComesFirst() {
    Keep k({-6, 0}); BrainMemory memory; const Tick learn = ToTicks(Tuned(Genkei().tuning, "learn_ticks", 0)); CHECK(learn == 600);
    const auto think = [&](int ticks) { for (int i = 0; i < ticks; ++i) { k.w.Submit(k.he, ThinkBoss(Genkei(), memory, k.w, k.he, k.me, k.rng)); k.Step(); } };
    think(1); CHECK(Learns(memory, k.w.Now(), learn)); think(598); CHECK(Learns(memory, k.w.Now(), learn)); think(2); CHECK(!Learns(memory, k.w.Now(), learn));
    k.He().health = 0.79f * 960; think(2); CHECK(memory.bossPhase == 1 && Learns(memory, k.w.Now(), learn));
}

// The data say what he can do, and the loader keeps them together.
void TheData() {
    CHECK(Genkei().phases.size() == 5 && Genkei().summon.enemyId == "enemy_attendant" && Genkei().summon.count == 2 && Attendant().fighter.downTicks == 640 && Attendant().threatCost == 0);
    const MechanicDef* first = FindMechanic("genkei_brace"); CHECK(first && FindMechanic("genkei_read") && FindMechanic("genkei_banner") && FindMechanic("genkei_order") && FindMechanic("genkei_alone"));
    CHECK(LaterFor(Five().content, Five().later, "enemy_monk", "ch5") == &Monk5() && !LaterFor(Five().content, Five().later, "enemy_monk", "ch4") && !LaterFor(Five().content, Five().later, "enemy_attendant", "ch5"));
    // What somebody learns later: his own id, one move at least that he has not got, and tuning that his brain knows.
    const JsonValue file = Placeholder5("enemies/chapter5.json"); const JsonValue& one = file.Find("later")->array.at(0); LaterEnemy out;
    const auto part = [](JsonValue& in, std::string_view key) -> JsonValue& { for (auto& [name, value] : in.object) if (name == key) return value; std::abort(); };
    const auto refused = [&](const std::function<void(JsonValue&)>& change, const char* word) { JsonValue copy = one; change(copy); const Result r = LoadLaterEnemy(copy, Enemy4("enemy_monk"), out); if (r.ok || r.error.find(word) == std::string::npos) std::printf("  %s: %s\n", word, r.error.c_str()); CHECK(!r.ok && r.error.find(word) != std::string::npos); };
    refused([&](JsonValue& j) { part(j, "id").string = "enemy_charger"; }, "id");
    refused([&](JsonValue& j) { part(part(j, "moves").array.at(0), "id").string = "move_monk_butt"; }, "already");
    refused([&](JsonValue& j) { part(j, "tuning").object[0].first = "muster_rest"; }, "muster_rest");
    refused([&](JsonValue& j) { part(j, "fromChapterId").string.clear(); }, "fromChapterId");
    refused([&](JsonValue& j) { part(part(part(j, "moves").array.at(0), "muster"), "share").number = 1.5; }, "muster");
    refused([&](JsonValue& j) { part(part(j, "moves").array.at(0), "damage").number = 5; }, "muster");
}

}  // namespace

int main() {
    HeGivesItBack();
    TheSpearIsCaught();
    ThreeWithOneKey();
    TheBlackBanner();
    TheAttendants();
    RoundThePillar();
    OrderAgainstOrder();
    EverythingIsPutAway();
    PartsBehindHim();
    WhatIsNewComesFirst();
    TheData();
    return Report("ch5_ground");
}
