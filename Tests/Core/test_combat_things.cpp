// Things and dangerous ground: what a cover stops and what wears it down, the lanes of a volley, circles and fire, pots that are thrown and
// kicked, kegs and their chains, racks, and what the world tells of all this.
#include "Shipped.h"
using namespace shipped;

namespace {

constexpr Vec2 kRight{1, 0}, kLeft{-1, 0}, kUp{0, 1};

MoveDef Swing(const char* id, Tick startup, Tick active, Tick recovery, float damage = 10, float posture = 10, Telegraph telegraph = Telegraph::Normal) {
    MoveDef m; m.id = id; m.startup = startup; m.active = active; m.recovery = recovery; m.damage = damage; m.postureDamage = posture; m.telegraph = telegraph; m.hitstop = 0;
    return m;
}
MoveDef Ball(bool all = true) {
    MoveDef m = Swing("move_ball", 2, 2, 2, 24, 34, Telegraph::Projectile); m.projectileSpeed = 60; m.range = 18; m.blockOnly = true; m.blockScale = 1.8f; m.harmsAll = all;
    return m;
}
MoveDef Pot(Tick flight = 20) { MoveDef m = Swing("move_throw", 40, 2, 50, 20, 40, Telegraph::Unparryable); m.tracking = 30; m.range = 9; m.blast = {2.3f, flight, 45, 5}; return m; }
FighterDef Body(std::vector<MoveDef> moves = {}) { FighterDef d; d.id = "body"; d.maxHealth = d.maxPosture = 1000; d.postureRegenPerSecond = d.staminaRegenPerSecond = 0; d.moves = std::move(moves); return d; }
FighterDef Bearer() { FighterDef d = Body(); d.id = "bearer"; d.cover = {0.7f, 6}; d.brokenTicks = 150; return d; }
PropDef Thing(PropKind kind, Vec2 at, int hits = 0, float radius = 0.7f) { PropDef p; p.kind = kind; p.at = at; p.hits = hits; p.radius = radius; p.tag = "thing"; return p; }
PropDef Keg(Vec2 at) { std::vector<PropDef> all; Good(LoadProps(Parse(ReadData("combat/props.json")), all)); CHECK(all.size() == 1 && all[0].kind == PropKind::Keg); all[0].at = at; return all[0]; }
HazardDef Lane(Tick warn = 60) {                                   // from above to below, four metres wide: the volley of Gensai
    HazardDef h; h.lane = true; h.from = {0, 10}; h.to = {0, -10}; h.radius = 2; h.warn = warn; h.active = 20; h.damage = 24; h.postureDamage = 34; h.blockScale = 3; h.blockOnly = true; h.telegraph = Telegraph::Projectile; h.cause = "volley";
    return h;
}
Command Do(CommandKind kind, Vec2 direction = {}) { return {kind, direction, {}}; }
Command Attack(const std::string& id, Vec2 direction = {}) { return {CommandKind::Attack, direction, id}; }
void Run(CombatWorld& w, int steps) { for (int i = 0; i < steps; ++i) w.Step(true); }
bool Near(float a, float b, float by = 1e-3f) { return std::fabs(a - b) < by; }
int Told(const CombatWorld& w, WorldEventKind kind) { int n = 0; for (const WorldEvent& e : w.WorldEvents()) n += e.kind == kind; return n; }
struct Log { std::vector<WorldEvent> world; std::vector<CombatEvent> blows; int Of(WorldEventKind kind) const { int n = 0; for (const WorldEvent& e : world) n += e.kind == kind; return n; } };
Log Watch(CombatWorld& w, int steps) {
    Log log;
    for (int i = 0; i < steps; ++i) {
        w.Step(true);
        for (const WorldEvent& e : w.WorldEvents()) { CHECK(e.tick == w.Now()); log.world.push_back(e); }
        for (const CombatEvent& e : w.Events()) { CHECK(e.tick == w.Now()); log.blows.push_back(e); }
    }
    return log;
}

// ---- Cover ------------------------------------------------------------------------------------------------------------------------

void CoverStopsShots() {
    for (const bool all : {false, true}) for (const bool ofFriend : {false, true}) {             // of both sides, from both sides
        CombatWorld w; w.Add(Body({Ball(all)}), ofFriend ? Team::Player : Team::Enemy, {0, 0}, kRight); w.Add(Body(), ofFriend ? Team::Enemy : Team::Player, {8, 0}, kLeft);
        const PropId bundle = w.AddProp(Thing(PropKind::Cover, {5, 0.6f}, 6));
        for (int shot = 1; shot <= 6; ++shot) {
            w.Submit(0, Attack("move_ball", kRight)); const Log log = Watch(w, 12);
            CHECK(log.Of(WorldEventKind::PropHit) == 1 && log.world[0].thing == bundle && log.world[0].who == 0 && Near(log.world[0].at.x, 5, 0.01f) && log.blows.empty() && w.Projectiles().empty());
            CHECK(log.Of(WorldEventKind::PropBroken) == (shot == 6) && (shot == 6 || w.FindProp(bundle)->hitsLeft == 6 - shot));
        }
        CHECK(!w.FindProp(bundle) && w.Find(1)->health == 1000);
        w.Submit(0, Attack("move_ball", kRight)); Run(w, 14); CHECK(w.Find(1)->health == 976);
    }
    CombatWorld w; w.Add(Body({Ball()}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {6, 0}, kLeft); const PropId stone = w.AddProp(Thing(PropKind::Cover, {5, 0}));
    for (int i = 0; i < 20; ++i) { w.Submit(0, Attack("move_ball", kRight)); Run(w, 12); }
    CHECK(w.FindProp(stone) && w.Find(1)->health == 1000);                                       // stone never breaks
    // Whoever leans against it from behind is safe on every spot, whoever stands before it is not, nor beside it.
    for (int i = 0; i < 60; ++i) {
        const float x = 4.02f + 0.0333f * static_cast<float>(i);
        CombatWorld v = w; v.SetTransform(1, {x, 0}, kLeft); v.Submit(0, Attack("move_ball", kRight)); Run(v, 12);
        CHECK((v.Find(1)->health < 1000) == (x < 5));
    }
    CombatWorld beside = w; beside.SetTransform(0, {0, 0.75f}, kRight); beside.SetTransform(1, {6, 0.75f}, kLeft); beside.Submit(0, Attack("move_ball", kRight)); Run(beside, 12); CHECK(beside.Find(1)->health == 976);
    beside.SetTransform(0, {5.2f, 0}, kRight); beside.SetTransform(1, {9, 0}, kLeft); beside.Submit(0, Attack("move_ball", kRight)); Run(beside, 12); CHECK(beside.Find(1)->health == 952);     // he shoots from behind it
    // The engine has found a wall in front of the cover: the shot is gone before it.
    CombatWorld wall; wall.Add(Body({Ball()}), Team::Enemy, {0, 0}, kRight); const PropId behind = wall.AddProp(Thing(PropKind::Cover, {1.5f, 0}, 6)); wall.Submit(0, Attack("move_ball", kRight)); Run(wall, 3);
    CHECK(wall.Projectiles().size() == 1 && wall.RemoveProjectile(wall.Projectiles()[0].id, 0.5f)); Run(wall, 5); CHECK(wall.FindProp(behind)->hitsLeft == 6 && wall.Projectiles().empty());
}

void BlowsAndCover() {
    MoveDef cannon = Swing("move_cannon", 10, 3, 10, 30, 50, Telegraph::Heavy); cannon.range = 10; cannon.arcDegrees = 30; cannon.breaks = 99;
    MoveDef cut = Swing("move_cut", 5, 2, 5); cut.range = 3;
    {   // An ordinary blow neither harms it nor is held up by it.
        CombatWorld w; w.Add(Body({cut}), Team::Player, {0, 0}, kRight); w.Add(Body(), Team::Enemy, {2, 0}, kLeft); const PropId bundle = w.AddProp(Thing(PropKind::Cover, {1, 0}, 1));
        w.Submit(0, Attack("move_cut", kRight)); const Log log = Watch(w, 12); CHECK(log.world.empty() && w.FindProp(bundle)->hitsLeft == 1 && w.Find(1)->health == 990);
    }
    for (const int hits : {0, 3, 120}) {                                                         // stone, a bundle, something the cannon does not break either
        CombatWorld w; w.Add(Body({cannon}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {6, 0}, kLeft); w.Add(Body(), Team::Player, {6, 1.4f}, kLeft); const PropId id = w.AddProp(Thing(PropKind::Cover, {5, 0}, hits));
        w.Submit(0, Attack("move_cannon", kRight)); const Log log = Watch(w, 20);
        CHECK(w.Find(1)->health == (hits == 3 ? 970 : 1000) && w.Find(2)->health == 970 && (w.FindProp(id) == nullptr) == (hits == 3) && log.Of(WorldEventKind::PropBroken) == (hits == 3) && log.Of(WorldEventKind::PropHit) == 1);
        if (hits == 120) CHECK(w.FindProp(id)->hitsLeft == 21);                                   // once, although the blade is out for three ticks
    }
}

void CarriedShields() {
    CombatWorld w; w.Add(Body({Ball()}), Team::Enemy, {0, 0}, kRight); w.Add(Bearer(), Team::Player, {5, 0}, kLeft); w.Add(Body(), Team::Player, {7, 0}, kLeft);
    CHECK(w.Props().size() == 1 && w.Props()[0].def.carrier == 1 && Near(w.Props()[0].position.x, 4.3f) && w.Props()[0].def.radius == 0.7f && w.Props()[0].hitsLeft == 6);
    const PropId first = w.Props()[0].id;
    w.SetTransform(1, {5, 3}, kUp); CHECK(Near(w.Props()[0].position.x, 5) && Near(w.Props()[0].position.y, 3.7f)); w.SetTransform(1, {5, 0}, kLeft);
    w.Submit(1, Do(CommandKind::Move, kUp)); Run(w, 10); CHECK(Near(w.Props()[0].position.y, w.Find(1)->position.y + 0.7f, 0.1f) && w.Props()[0].id == first); w.SetTransform(1, {5, 0}, kLeft);
    w.Submit(0, Attack("move_ball", kRight)); Run(w, 12); CHECK(w.Find(1)->health == 1000 && w.Find(2)->health == 1000 && w.Find(1)->coverHits == 5 && w.FindProp(first)->hitsLeft == 5);
    // It shelters whoever is behind it from a lane, the carrier included, and it stops the shots of his own side.
    HazardDef lane = Lane(3); lane.from = {0, 0}; lane.to = {12, 0}; CHECK(!Endangers(w, lane, {5, 0}, 0.4f) && !Endangers(w, lane, {7, 0}, 0.4f) && Endangers(w, lane, {3, 0}, 0.4f));
    CombatWorld own = w; own.SetTeam(1, Team::Enemy); CHECK(own.FindProp(first)->def.side == Team::Enemy); own.Submit(0, Attack("move_ball", kRight)); Run(own, 12); CHECK(own.Find(2)->health == 1000 && own.Find(1)->coverHits == 4);
    // It is gone without a word while he is out of the fight, and as worn as before when he comes back.
    for (int how = 0; how < 3; ++how) {
        CombatWorld v = w; v.FindMutable(1)->def.downTicks = how == 1 ? 50 : 0; if (how == 2) v.FindMutable(1)->out = true; else v.Inflict(0, 1, 5000, 0, "test");
        const Log log = Watch(v, 3); CHECK(v.Props().empty() && log.Of(WorldEventKind::PropBroken) == 0); v.Submit(0, Attack("move_ball", kRight)); Run(v, 12); CHECK(v.Find(2)->health == 976);
        if (how == 1) { v.Raise(1, 0.5f); v.Step(true); CHECK(v.Props().size() == 1 && v.Props()[0].hitsLeft == 5); }
    }
    // His own shots pass it.
    FighterDef both = Bearer(); both.moves = {Ball()}; CombatWorld shooter; shooter.Add(both, Team::Enemy, {0, 0}, kRight); shooter.Add(Body(), Team::Player, {5, 0}, kLeft); shooter.Submit(0, Attack("move_ball", kRight)); Run(shooter, 12);
    CHECK(shooter.Find(1)->health == 976 && shooter.Find(0)->coverHits == 6);
    // A blast smashes it and breaks his posture.
    CombatWorld blast = w; blast.AddProp([] { PropDef p = Keg({5, 2}); return p; }()); blast.Add(Body({Swing("move_cut", 2, 2, 2)}), Team::Player, {5, 3.2f}, {0, -1}); blast.Submit(3, Attack("move_cut", {0, -1}));
    const Log log = Watch(blast, 70); int broken = 0; for (const CombatEvent& e : log.blows) broken += e.outcome == HitOutcome::PostureBroken && e.target == 1;
    CHECK(broken == 1 && log.Of(WorldEventKind::PropBroken) == 1 && blast.Find(1)->phase == Phase::Broken && blast.Find(1)->coverHits == 0 && blast.Find(1)->health == 970 && blast.Props().empty());
}

// ---- Lanes ---------------------------------------------------------------------------------------------------------------------------

void Lanes() {
    // Both sides, once each; the warning is told once, and so is the volley. Sixty steps of warning, then the first that hurts.
    CombatWorld w; w.Add(Body(), Team::Player, {0, 0}, kUp); w.Add(Body(), Team::Enemy, {1, 3}, kUp); w.Add(Body(), Team::Player, {3, 0}, kUp); w.Add(Body(), Team::Enemy, {0, -3}, kUp); w.FindMutable(3)->out = true;
    const HazardId id = w.AddHazard(Lane());
    const Log before = Watch(w, 60); CHECK(before.blows.empty() && before.world.size() == 1 && before.world[0].kind == WorldEventKind::HazardWarned && before.world[0].thing == id && before.world[0].tick == 2 && before.world[0].radius == 2 && before.world[0].id == "volley");
    const Log at = Watch(w, 1); CHECK(at.blows.size() == 2 && at.Of(WorldEventKind::HazardStruck) == 1 && at.blows[0].attacker == kNoFighter && at.blows[0].moveId == "volley" && at.blows[0].damage == 24);
    const Log after = Watch(w, 19); CHECK(after.blows.empty() && after.world.empty() && !w.FindHazard(id));
    CHECK(w.Find(0)->health == 976 && w.Find(1)->health == 976 && w.Find(2)->health == 1000 && w.Find(3)->health == 1000);
    // A guard always breaks on it, however early or late it is raised, and never parries.
    for (const int early : {1, 5, 40}) {
        CombatWorld g; FighterDef hero = ApplyKit(Data().player, *KitFor(Data().kits, Rank::Samurai)); g.Add(hero, Team::Player, {0, 0}, kUp); g.AddHazard(Lane()); Run(g, 60 - early); g.Submit(0, Do(CommandKind::Guard, kUp)); Run(g, early + 1);
        CHECK(g.Events().size() == 1 && g.Events()[0].outcome == HitOutcome::PostureBroken && g.Find(0)->phase == Phase::Broken && g.Find(0)->health == hero.maxHealth);
    }
    // Whose side it harms, who is to blame. The one to blame can be hit as well, but then nobody is.
    for (const Harms harms : {Harms::All, Harms::Player, Harms::Enemies}) {
        CombatWorld h; h.Add(Body(), Team::Player, {0, 0}, kUp); h.Add(Body(), Team::Enemy, {0, 3}, kUp); HazardDef lane = Lane(0); lane.harms = harms; lane.owner = 1; h.AddHazard(lane); const Log log = Watch(h, 25);
        CHECK((h.Find(0)->health < 1000) == (harms != Harms::Enemies) && (h.Find(1)->health < 1000) == (harms != Harms::Player));
        for (const CombatEvent& e : log.blows) CHECK(e.attacker == (e.target == 1 ? kNoFighter : 1));
        CHECK(log.world.size() == 1 && log.world[0].kind == WorldEventKind::HazardStruck && log.world[0].tick == 1 && log.world[0].who == 1);       // without a warning it strikes at once
    }
    // A volley that hurts nobody is only a picture: it stops at nothing and wears nothing down.
    CombatWorld quiet; quiet.Add(Body(), Team::Player, {0, 0}, kUp); HazardDef harmless = Lane(5); harmless.damage = harmless.postureDamage = 0; quiet.AddHazard(harmless); const PropId cover = quiet.AddProp(Thing(PropKind::Cover, {1, 0}, 1)); const Log log = Watch(quiet, 40);
    CHECK(log.blows.empty() && log.world.size() == 2 && quiet.FindProp(cover)->hitsLeft == 1);
}

void OutOfTheLane() {
    // A dodge only helps whoever is out of the lane by the time its i-frames are over.
    FighterDef hero = ApplyKit(Data().player, *KitFor(Data().kits, Rank::Peasant)); hero.maxHealth = 1000;
    int inside = 0, outside = 0;
    for (const bool sideways : {false, true}) for (int early = 0; early < 13; ++early) {
        CombatWorld w; w.Add(hero, Team::Player, {sideways ? 0.4f : 0, 0}, kUp); w.AddHazard(Lane()); Run(w, 58 - early); w.Submit(0, Do(CommandKind::Dodge, sideways ? kRight : kUp)); Run(w, 40 + early);
        (sideways ? outside : inside) += w.Find(0)->health == 1000;
    }
    CHECK(inside == 0 && outside > 5);
    // While it lasts nothing touches him, not even in the middle of the volley; the moment it is over he is hit.
    CombatWorld w; FighterDef still = hero; still.dodgeDistance = 0; w.Add(still, Team::Player, {0, 0}, kUp); w.AddHazard(Lane()); Run(w, 55); w.Submit(0, Do(CommandKind::Dodge, kUp)); int hit = 0;
    for (int i = 1; i <= 40; ++i) { w.Step(true); if (!hit && w.Find(0)->health < 1000) hit = i; }
    CHECK(hit == 1 + still.dodgeIFrameStart + still.dodgeIFrames);
}

void VolleysAndCover() {
    // Three volleys break a bundle. It shelters to the end of the third, and falls then; whoever is there on the fourth is hit.
    CombatWorld w; w.Add(Body(), Team::Player, {0.3f, -1.5f}, kUp); w.Add(Body(), Team::Enemy, {0.3f, 1.5f}, kUp); w.Add(Body(), Team::Player, {1.5f, -1.5f}, kUp); const PropId bundle = w.AddProp(Thing(PropKind::Cover, {0, 0}, 6)), second = w.AddProp(Thing(PropKind::Cover, {0, -4}, 6)), away = w.AddProp(Thing(PropKind::Cover, {5, 0}, 6));
    for (int volley = 1; volley <= 4; ++volley) {
        w.AddHazard(Lane(10)); const Log first = Watch(w, 11);
        CHECK(first.Of(WorldEventKind::PropHit) == 1 && first.Of(WorldEventKind::PropBroken) == 0);
        if (volley <= 3) CHECK(w.FindProp(bundle) && w.FindProp(bundle)->hitsLeft == 6 - 2 * volley);
        const Log middle = Watch(w, 18); CHECK(middle.world.empty() && (volley == 4 || w.FindProp(bundle)));
        const Log last = Watch(w, 1); CHECK(last.Of(WorldEventKind::PropBroken) == (volley == 3) && (w.FindProp(bundle) != nullptr) == (volley < 3));
        const float left = static_cast<float>(1000 - 24 * volley); CHECK(w.Find(0)->health == (volley < 4 ? 1000 : 976) && w.Find(1)->health == left && w.Find(2)->health == left);
    }
    CHECK(w.FindProp(second)->hitsLeft == 4 && w.FindProp(away)->hitsLeft == 6);                    // the one behind took only the fourth
    CombatWorld stone; stone.Add(Body(), Team::Player, {0, -1}, kUp); stone.AddProp(Thing(PropKind::Cover, {0, 0})); for (int i = 0; i < 9; ++i) stone.AddHazard(Lane(i)); Run(stone, 60); CHECK(stone.Find(0)->health == 1000 && stone.Props().size() == 1);
    // A cover that is gone in the middle of it shelters no longer.
    CombatWorld half; half.Add(Body(), Team::Player, {0, -1}, kUp); const PropId taken = half.AddProp(Thing(PropKind::Cover, {0, 0})); half.AddHazard(Lane(0)); Run(half, 5); CHECK(half.Find(0)->health == 1000); half.RemoveProp(taken); half.Step(true); CHECK(half.Find(0)->health == 976);
}

// ---- Circles and fire -------------------------------------------------------------------------------------------------------------------

void Circles() {
    HazardDef circle; circle.from = {0, 0}; circle.radius = 3; circle.innerRadius = 1.5f; circle.warn = 30; circle.active = 1; circle.damage = 10; circle.postureDamage = 20; circle.cause = "ring";
    for (const float x : {1.0f, 1.6f, 3.3f, 3.5f}) for (const int answer : {0, 1, 2}) {                // nothing, a guard, a dodge on the spot
        CombatWorld w; FighterDef d = Body(); d.dodgeDistance = 0; w.Add(d, Team::Player, {x, 0}, kLeft); w.AddHazard(circle); Run(w, 24); if (answer) w.Submit(0, Do(answer == 1 ? CommandKind::Guard : CommandKind::Dodge, kLeft)); Run(w, 10);
        CHECK(w.Find(0)->health == (x > 1.5f && x < 3.4f ? 990 : 1000));
    }
    // Fire: three every half second for as long as somebody stands in it, and it trips nobody.
    HazardDef fire; fire.from = {0, 0}; fire.radius = 1.5f; fire.active = 180; fire.every = 30; fire.damage = 3; fire.cause = "fire";
    CombatWorld w; FighterDef d = Body(); d.dodgeDistance = 0; w.Add(d, Team::Player, {0, 0}, kLeft); w.Add(Body(), Team::Enemy, {4, 0}, kLeft); w.AddHazard(fire); const PropId bundle = w.AddProp(Thing(PropKind::Cover, {1, 0}, 1));
    const Log log = Watch(w, 90); CHECK(log.blows.size() == 3 && log.blows[1].tick - log.blows[0].tick == 30 && w.Find(0)->health == 991);
    w.Submit(0, Do(CommandKind::Dodge, kLeft)); Watch(w, 5); CHECK(w.Find(0)->health == 988 && w.Find(0)->phase == Phase::Dodge && w.Find(0)->hitstop == 0);
    w.SetTransform(0, {5, 0}, kLeft); Run(w, 60); w.SetTransform(1, {0, 0}, kLeft); Run(w, 100); CHECK(w.Find(0)->health == 988 && w.Find(1)->health == 997 && w.Hazards().empty() && w.FindProp(bundle));
}

// ---- Pots --------------------------------------------------------------------------------------------------------------------------------

void Pots() {
    CombatWorld w; w.Add(Body({Pot()}), Team::Enemy, {0, 0}, kRight); w.Add(Body(), Team::Player, {8, 0}, kLeft); w.Add(Body(), Team::Enemy, {6, 1}, kLeft); w.Add(Body(), Team::Player, {11, 0}, kLeft);
    Command toss = Attack("move_throw", kRight); toss.distance = 7; w.Submit(0, toss); Run(w, 40); CHECK(w.Props().empty()); w.Step(true);
    CHECK(w.Props().size() == 1 && w.Hazards().size() == 1); const PropId id = w.Props()[0].id; const HazardId circle = w.FindProp(id)->circle; const Tick thrown = w.Now();
    CHECK(w.FindProp(id)->position.x == 0 && w.FindProp(id)->fuseEnds == thrown + 65 && w.FindProp(id)->lands == thrown + 20 && w.FindHazard(circle)->def.from.x == 7 && w.FindHazard(circle)->def.radius == 2.3f && w.FindProp(id)->by == 0);
    Run(w, 10); CHECK(Near(w.FindProp(id)->position.x, 3.5f)); Run(w, 10); CHECK(w.FindProp(id)->position.x == 7 && w.FindProp(id)->velocity.x == 0);
    const Log quiet = Watch(w, 44); CHECK(quiet.blows.empty() && quiet.world.empty() && w.FindProp(id));
    const Log boom = Watch(w, 1); CHECK(w.Now() == thrown + 65 && boom.blows.size() == 2 && boom.world.size() == 1 && boom.world[0].kind == WorldEventKind::HazardStruck && boom.world[0].thing == circle && boom.world[0].radius == 2.3f && boom.world[0].id == "move_throw" && boom.world[0].at.x == 7);
    CHECK(w.Props().empty() && w.Hazards().empty() && w.Find(1)->health == 980 && w.Find(2)->health == 980 && w.Find(1)->posture == 40 && w.Find(0)->health == 1000 && w.Find(3)->health == 1000 && w.Find(1)->hitstop == 8);
    for (const CombatEvent& e : boom.blows) CHECK(e.attacker == 0 && e.moveId == "move_throw");
    // How far: never beyond the range, and as long as the throw tracks, a Move may change it.
    const auto lands = [](float at, float moved, int when) {
        CombatWorld v; v.Add(Body({Pot()}), Team::Enemy, {0, 0}, kRight); Command c = Attack("move_throw", kRight); c.distance = at; v.Submit(0, c); Run(v, when); if (moved > 0) { Command m = Do(CommandKind::Move, kRight); m.distance = moved; v.Submit(0, m); } Run(v, 41 - when); CHECK(v.Props().size() == 1); return v.Props()[0].def.at.x;
    };
    CHECK(lands(0, 0, 1) == 9 && lands(4, 0, 1) == 4 && lands(30, 0, 1) == 9 && lands(4, 6, 10) == 6 && lands(4, 6, 31) == 4);
    // Dropped at his own feet it hurts himself, and nobody is to blame for that.
    CombatWorld drop; MoveDef feet = Pot(0); feet.range = 0.1f; drop.Add(Body({feet}), Team::Enemy, {0, 0}, kRight); drop.Submit(0, Attack("move_throw", kRight)); const Log own = Watch(drop, 100);
    CHECK(own.blows.size() == 1 && own.blows[0].target == 0 && own.blows[0].attacker == kNoFighter && own.blows[0].tick == 41 + 45);
    // A wall in its way: it drops there, and so does its circle.
    CombatWorld wall; wall.Add(Body({Pot()}), Team::Enemy, {0, 0}, kRight); wall.Submit(0, Attack("move_throw", kRight)); Run(wall, 46); const PropId hit = wall.Props()[0].id; wall.LandProp(hit, {2, 0});
    CHECK(wall.FindProp(hit)->position.x == 2 && wall.FindHazard(wall.FindProp(hit)->circle)->def.from.x == 2); Run(wall, 5); CHECK(wall.FindProp(hit)->position.x == 2); wall.LandProp(hit, {4, 0}); CHECK(wall.FindProp(hit)->position.x == 2);
    // Taken away, its circle goes with it; and the other way round.
    CombatWorld gone = wall; gone.RemoveProp(hit); CHECK(gone.Hazards().empty()); gone = wall; gone.RemoveHazard(gone.Hazards()[0].id); Run(gone, 1); CHECK(gone.Props().empty()); const Log none = Watch(gone, 100); CHECK(none.blows.empty() && none.world.empty());
}

void Kicks() {
    MoveDef light = Swing("move_light", 5, 2, 5), heavy = Swing("move_heavy", 5, 2, 5, 10, 10, Telegraph::Heavy), feint = Swing("move_feint", 5, 2, 5, 0, 0);
    const auto lying = [&](int waited) {
        CombatWorld w; w.Add(Body({Pot(), light}), Team::Enemy, {0, 0}, kRight); w.Add(Body({light, heavy, feint}), Team::Player, {8, 0}, kLeft); w.Add(Body(), Team::Enemy, {2.5f, 0.5f}, kRight);
        Command c = Attack("move_throw", kRight); c.distance = 7; w.Submit(0, c); Run(w, 41 + waited); return w;
    };
    for (const char* id : {"move_light", "move_heavy", "move_feint"}) {
        CombatWorld w = lying(20); const PropId pot = w.Props()[0].id; const Tick ends = w.Props()[0].fuseEnds; const bool kicks = std::string(id) == "move_light";
        w.Submit(1, Attack(id, kLeft)); const Log log = Watch(w, 7); CHECK(log.Of(WorldEventKind::PotKicked) == (kicks ? 1 : 0));
        if (!kicks) { CHECK(w.FindProp(pot)->position.x == 7); continue; }
        CHECK(log.world[0].who == 1 && log.world[0].thing == pot && w.FindProp(pot)->fuseEnds == ends && w.FindHazard(w.FindProp(pot)->circle)->def.from.x == 2 && w.FindProp(pot)->position.x < 7);
        Run(w, 20); CHECK(Near(w.FindProp(pot)->position.x, 2) && w.FindProp(pot)->velocity.x == 0);
        const Log boom = Watch(w, ends - w.Now()); CHECK(boom.blows.size() == 2 && w.Now() == ends && w.Find(0)->health == 980 && w.Find(2)->health == 980 && w.Find(1)->health == 1000);
        for (const CombatEvent& e : boom.blows) CHECK(e.attacker == 1 && e.moveId == "move_throw");   // it is his now
    }
    {   // Still in the air it cannot be kicked, although the blade passes right through it.
        CombatWorld w = lying(5); w.SetTransform(1, {5, 0}, kLeft); w.Submit(1, Attack("move_light", kLeft)); Run(w, 6); CHECK(SwingReaches(*w.Find(1), w.Props()[0].position, w.Props()[0].def.radius));
        const Log log = Watch(w, 2); CHECK(log.Of(WorldEventKind::PotKicked) == 0 && w.Props()[0].def.at.x == 7);
    }
    {   // His own side leaves it alone.
        CombatWorld w = lying(20 + 30); w.SetTransform(0, {6, 0}, kRight); CHECK(w.Find(0)->phase == Phase::Idle || w.Find(0)->phase == Phase::Recovery); int reached = 0, kicked = 0;
        for (int i = 0; i < 14; ++i) { w.Submit(0, Attack("move_light", kRight)); w.Step(true); reached += !w.Props().empty() && SwingReaches(*w.Find(0), w.Props()[0].position, 0.35f); kicked += Told(w, WorldEventKind::PotKicked); }
        CHECK(reached > 0 && kicked == 0);
    }
    {   // Kicked late it goes off on its way, right where it is by then.
        CombatWorld w = lying(20 + 45 - 14); w.Submit(1, Attack("move_light", kLeft)); const Log log = Watch(w, 14); float at = 99; for (const WorldEvent& e : log.world) if (e.kind == WorldEventKind::HazardStruck) at = e.at.x;
        CHECK(log.Of(WorldEventKind::PotKicked) == 1 && w.Props().empty() && Near(at, 7 - 0.25f * 9, 0.26f));
    }
    { CombatWorld w = lying(20 + 45 - 6); w.Submit(1, Attack("move_light", kLeft)); const Log log = Watch(w, 8); CHECK(log.Of(WorldEventKind::PotKicked) == 0 && log.Of(WorldEventKind::HazardStruck) == 1); }          // too late by a step
}

// ---- Kegs and racks --------------------------------------------------------------------------------------------------------------------------

void Kegs() {
    MoveDef cut = Swing("move_cut", 5, 2, 5); cut.range = 1.5f;
    for (int how = 0; how < 5; ++how) {                                                           // a blade of either side, a ball, a volley, fire
        CombatWorld w; w.Add(Body({cut, Ball(false)}), how == 1 ? Team::Enemy : Team::Player, {0, 0}, kRight); w.Add(Body(), Team::Enemy, {3, 2.5f}, kLeft); w.Add(Body(), Team::Player, {3, -2.5f}, kLeft); w.Add(Body(), Team::Enemy, {3, 3.5f}, kLeft);
        const PropId keg = w.AddProp(Keg({1.5f, 0})); Run(w, 200); CHECK(w.FindProp(keg)->circle == -1 && w.Hazards().empty());      // left alone it does nothing
        if (how < 3) w.Submit(0, Attack(how == 2 ? "move_ball" : "move_cut", kRight)); else { HazardDef h; h.lane = how == 3; h.from = {1.5f, how == 3 ? -1.0f : 0.0f}; h.to = {1.5f, 1}; h.radius = 0.2f; h.active = 5; h.damage = 1; w.AddHazard(h); }
        Tick lit = 0; for (int i = 0; i < 20 && !lit; ++i) { w.Step(true); if (w.FindProp(keg)->circle >= 0) lit = w.Now(); }
        CHECK(lit > 0 && w.FindProp(keg)->fuseEnds == lit + 60 && Told(w, WorldEventKind::PropHit) == 1 && w.FindHazard(w.FindProp(keg)->circle)->def.radius == 3);
        if (how < 2) w.Submit(0, Attack("move_cut", kRight));                                     // once lit, it is lit
        const Log fuse = Watch(w, 59); CHECK(fuse.world.empty() && fuse.blows.empty() && w.FindProp(keg)->position.x == 1.5f);
        const Log boom = Watch(w, 1); CHECK(w.Now() == lit + 60 && boom.world.size() == 1 && boom.world[0].id == "keg" && boom.world[0].radius == 3 && !w.FindProp(keg));
        CHECK(w.Find(0)->health == 970 && w.Find(1)->health == 970 && w.Find(2)->health == 970 && w.Find(3)->health == 1000 && w.Find(1)->posture == 50);
        for (const CombatEvent& e : boom.blows) CHECK(e.attacker == (how < 3 && e.target != 0 ? 0 : kNoFighter));
    }
    // One lights the next, each with its whole fuse; a blast also smashes what can break and wears down the rest.
    CombatWorld w; w.Add(Body({cut}), Team::Player, {0, 0}, kRight); for (int i = 0; i < 4; ++i) w.AddProp(Keg({1.5f + 3.2f * static_cast<float>(i), 0}));
    const PropId bundle = w.AddProp(Thing(PropKind::Cover, {1.5f, 3.5f}, 6)), stone = w.AddProp(Thing(PropKind::Cover, {1.5f, -2})), rack = w.AddProp([] { PropDef r = Thing(PropKind::Rack, {0, 2}, 0, 0.3f); r.posture = 80; return r; }());
    w.Submit(0, Attack("move_cut", kRight)); const Log log = Watch(w, 400); std::vector<Tick> booms; for (const WorldEvent& e : log.world) if (e.kind == WorldEventKind::HazardStruck) booms.push_back(e.tick);
    CHECK(booms.size() == 4 && booms[1] - booms[0] == 60 && booms[2] - booms[1] == 60 && booms[3] - booms[2] == 60 && w.Hazards().empty());
    CHECK(!w.FindProp(bundle) && w.FindProp(stone) && w.FindProp(rack)->worn == 50 && w.Find(0)->health == 970 && w.Props().size() == 2);
    // A shot ends at a keg; whoever stands behind it has only the keg to fear.
    CombatWorld v; v.Add(Body({Ball()}), Team::Enemy, {0, 0}, kRight); v.Add(Body(), Team::Player, {9, 0}, kLeft); v.AddProp(Keg({5, 0})); v.Submit(0, Attack("move_ball", kRight)); Run(v, 20); CHECK(v.Find(1)->health == 1000 && v.Projectiles().empty() && v.Hazards().size() == 1);
}

void RacksAndStakes() {
    MoveDef cut = Swing("move_cut", 5, 3, 5, 10, 15);
    PropDef rack = Thing(PropKind::Rack, {1.5f, 0}); rack.posture = 40; PropDef stake = Thing(PropKind::Stake, {1.5f, 0}, 3);
    for (const bool posture : {true, false}) {
        CombatWorld w; w.Add(Body({cut, Ball(false)}), Team::Player, {0, 0}, kRight); w.Add(Body({cut}), Team::Enemy, {3, 0}, kLeft); const PropId id = w.AddProp(posture ? rack : stake);
        w.Submit(1, Attack("move_cut", kLeft)); Run(w, 20); CHECK(w.FindProp(id)->worn == 0 && w.FindProp(id)->hitsLeft == (posture ? 0 : 3));       // not the blows of its own side
        for (int blow = 1; blow <= 3; ++blow) { w.Submit(0, Attack("move_cut", kRight)); const Log log = Watch(w, 20); CHECK(log.Of(WorldEventKind::PropHit) == 1 && log.Of(WorldEventKind::PropBroken) == (blow == 3) && (w.FindProp(id) != nullptr) == (blow < 3)); }
        CombatWorld shot; shot.Add(Body({Ball(false)}), Team::Player, {0, 0}, kRight); const PropId far = shot.AddProp([&] { PropDef p = posture ? rack : stake; p.at = {6, 0}; return p; }()); shot.Submit(0, Attack("move_ball", kRight)); Run(shot, 15);
        CHECK(posture ? shot.FindProp(far)->worn == 34 : shot.FindProp(far)->hitsLeft == 2);
    }
}

// ---- What is told, and to whom ------------------------------------------------------------------------------------------------------------------

struct Listener final : CombatHooks {
    std::vector<WorldEvent> heard; int steps = 0, inStep = 0, late = 0; bool answers = false, inflicts = false; CombatWorld* world = nullptr;
    void OnStart(CombatWorld&, const Fighter&, Action&) override {}
    void OnContact(CombatWorld&, Contact& c) override { if (c.hazard >= 0) CHECK(c.moveIndex == -1 && c.swing == -1 && c.ranged && world->FindHazard(c.hazard)); else CHECK(c.moveIndex >= 0); }
    void AfterStep(CombatWorld& w, const std::vector<Contact>&) override { ++steps; inStep = static_cast<int>(heard.size()); if (inflicts) { inflicts = false; w.Inflict(0, 1, 5000, 0, "test"); } }
    void OnWorldEvent(CombatWorld& w, const WorldEvent& e) override {
        CHECK(e.tick == w.Now()); heard.push_back(e);
        if (answers) w.SetTeam(1, w.Find(1)->team == Team::Enemy ? Team::Player : Team::Enemy);          // which is told of in turn, without end
    }
};
void Listeners() {
    Listener hook; CombatWorld w; hook.world = &w; w.SetHooks(&hook); MoveDef cut = Swing("move_cut", 5, 2, 5); FighterDef faller = Body(); faller.downTicks = 20;
    w.Add(Body({cut}), Team::Player, {0, 0}, kRight); w.Add(faller, Team::Enemy, {9, 0}, kLeft); w.AddProp(Keg({1.5f, 0})); w.Submit(0, Attack("move_cut", kRight)); w.SetTeam(1, Team::Player); w.SetTeam(1, Team::Enemy);
    std::size_t told = 0; for (int i = 0; i < 80; ++i) { if (i == 40) hook.inflicts = true; w.Step(true); told += w.WorldEvents().size(); CHECK(hook.heard.size() == told); }
    CHECK(told == 2 + 1 + 1 + 1 && hook.heard[0].kind == WorldEventKind::TeamChanged && hook.heard[2].kind == WorldEventKind::PropHit && hook.heard[3].kind == WorldEventKind::WentDown && hook.heard[4].kind == WorldEventKind::HazardStruck && hook.steps == 80);
    hook.answers = true; w.SetTeam(0, Team::Enemy); w.Step(true); const std::size_t once = hook.heard.size() - told; CHECK(once > 100 && once <= 1000); hook.answers = false; w.Step(true); CHECK(w.WorldEvents().empty());
    // A hook that takes a hazard away as it strikes spares whoever comes after.
    struct Mercy final : CombatHooks { void OnStart(CombatWorld&, const Fighter&, Action&) override {} void OnContact(CombatWorld& x, Contact& c) override { if (c.hazard >= 0) x.RemoveHazard(c.hazard); } void AfterStep(CombatWorld&, const std::vector<Contact>&) override {} } mercy;
    CombatWorld v; v.SetHooks(&mercy); v.Add(Body(), Team::Player, {0, 0}, kUp); v.AddHazard(Lane(0)); Run(v, 3); CHECK(v.Find(0)->health == 1000 && v.Events().empty() && v.Hazards().empty());
}

void Nonsense() {
    CombatWorld w; w.Add(Body(), Team::Player, {0, 0}, kRight); const float nan = std::nanf("");
    PropDef p = Keg({nan, 0}); p.kind = PropKind::Pot; p.blast.flight = -5; p.blast.fuse = -5; w.AddProp(p); HazardDef h = Lane(-7); h.from = {nan, nan}; h.active = -3; w.AddHazard(h); PropDef orphan = Thing(PropKind::Cover, {1, 1}); orphan.carrier = 55; w.AddProp(orphan);
    w.LandProp(99, {0, 0}); w.LandProp(1, {nan, 0}); CHECK(!w.RemoveProp(99) && !w.FindHazard(99) && !w.FindHazardMutable(-1)); Run(w, 5);
    CHECK(w.Props().empty() && w.Hazards().empty() && std::isfinite(w.Find(0)->health) && w.Find(0)->health == 970);
}

}  // namespace

int main() {
    CoverStopsShots(); BlowsAndCover(); CarriedShields(); Lanes(); OutOfTheLane(); VolleysAndCover(); Circles(); Pots(); Kicks(); Kegs(); RacksAndStakes(); Listeners(); Nonsense();
    return Report("combat_things");
}
