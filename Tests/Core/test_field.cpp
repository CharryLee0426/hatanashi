// Men who sit, stand up and change sides, and the banner over which a whole field fights: DESIGN.md 4.3, ARCHITECTURE.md 13.2. What the boss does with
// it belongs to his brain and is tested there; here are the rules on which it stands.
#include "../../Source/HataCore/Private/AiShared.h"
#include "Hata/Boons.h"
#include "Shipped2.h"
using namespace shipped;

namespace {

constexpr Vec2 kRight{1, 0}, kLeft{-1, 0};

FighterDef Body(const char* id, float health = 100) {
    FighterDef d; d.id = id; d.maxHealth = health; d.maxPosture = 1000; d.postureRegenPerSecond = 0; d.canBrace = true;
    MoveDef blow; blow.id = "move_blow"; blow.startup = 2; blow.active = 2; blow.recovery = 4; blow.range = 2; blow.arcDegrees = 100; blow.damage = 10; blow.postureDamage = 20; blow.hitstop = 0; d.moves.push_back(blow);
    MoveDef shot = blow; shot.id = "move_shot"; shot.telegraph = Telegraph::Projectile; shot.projectileSpeed = 30; shot.range = 20; d.moves.push_back(shot);
    MoveDef sweep = blow; sweep.id = "move_heavy"; sweep.telegraph = Telegraph::Heavy; d.moves.push_back(sweep);
    return d;
}
FighterDef Hatamoto() { FighterDef hero = ApplyKit(Data().player, *KitFor(Data().kits, Rank::Hatamoto), true, Rank::Hatamoto, true); hero.moves.push_back(Body("x").moves[0]); return hero; }

// The field of 4.3: the banner in the middle, four men round it, the lord at one end and the player at the other.
struct Field {
    CombatWorld w;
    FighterId me, lord;
    std::vector<FighterId> men;
    std::vector<WorldEvent> told;
    std::vector<CombatEvent> blows;
    Field(bool raised = true) {
        me = w.Add(Hatamoto(), Team::Player, {-9, 0}, kRight);
        lord = w.Add(Body("boss_lord", 820), Team::Enemy, {9, 0}, kLeft);
        for (const Vec2 at : {Vec2{3, 1}, {3, -1}, {1, 3}, {1, -3}}) men.push_back(w.Add(Body("enemy_man"), Team::Enemy, at, kLeft));
        if (!raised) return;
        BossDef def; def.men = {{"enemy_man", "一"}, {"enemy_man", "二"}, {"enemy_man", "三"}, {"enemy_man", "四"}};
        w.SetPoints({{"plant", 0, {5, 5}, kRight, 1}, {"banner", 0, {0, 0}, kRight, 1}});
        SeatField(w, def, lord, men);
    }
    const Fighter& Of(FighterId id) const { return *w.Find(id); }
    const Fighter& Me() const { return Of(me); }
    void Step(int steps = 1) { for (int i = 0; i < steps; ++i) { w.Step(true); told.insert(told.end(), w.WorldEvents().begin(), w.WorldEvents().end()); blows.insert(blows.end(), w.Events().begin(), w.Events().end()); } }
    void Go(Vec2 at) { w.SetTransform(me, at, kRight); }
    void Blow(FighterId who, Vec2 way, const char* move = "move_blow") { w.Submit(who, {CommandKind::Attack, way, move}); Step(9); }
    int Told(WorldEventKind kind) const { int n = 0; for (const WorldEvent& e : told) n += e.kind == kind; return n; }
    int Sitting() const { int n = 0; for (const FighterId id : men) n += w.Seated(id) == "man_sits"; return n; }
    int Fighting(Team team) const { int n = 0; for (const FighterId id : men) n += InFight(Of(id)) && Of(id).team == team; return n; }
    const FieldState& Banner() const { return *w.Field(); }
};

// ---- Sitting, standing up, changing sides --------------------------------------------------------------------------------------------

void SittingMenAreNobody() {
    Field s(false); const FighterId man = s.men[0];
    CHECK(s.w.Seated(man).empty() && s.w.SitDown(man) && s.w.Seated(man) == "man_sits" && !InFight(s.Of(man)) && !s.w.SitDown(man));
    s.Go({1.2f, 1});
    s.Blow(s.me, kRight); s.w.Submit(s.me, {CommandKind::Attack, kRight, "move_shot"}); s.Step(20);                  // no blade, no shot,
    HazardDef fire; fire.from = {3, 1}; fire.radius = 1; fire.active = 30; fire.damage = 5; fire.postureDamage = 10; s.w.AddHazard(fire); s.Step(40);    // no fire
    CHECK(s.blows.empty() && s.Of(man).health == 100 && s.Of(man).posture == 0);
    CHECK(s.w.Inflict(s.me, man, 50, 50, "test") == HitOutcome::Miss && s.Of(man).health == 100);
    // Nor does he strike, block or stand in anybody's line, and no brain is asked for him.
    s.w.Submit(man, {CommandKind::Attack, kLeft, "move_blow"}); s.Step(9); CHECK(s.Of(man).phase == Phase::Idle && s.blows.empty());
    CHECK(ChooseTarget(s.w, s.me, s.me, {}) == s.men[2]);                 // the nearest who stands
    BrainMemory memory; AttackTokens tokens(2); Rng rng(1); EnemyDef def = Enemy("enemy_ashigaru_swarmer");
    for (int i = 0; i < 300; ++i) { const Command c = ThinkEnemy(def, memory, s.w, man, s.me, tokens, rng); CHECK(c.kind == CommandKind::None && tokens.InUse() == 0); s.Step(); }
}

void RisingTakesAMoment() {
    for (const Team team : {Team::Player, Team::Enemy}) {
        Field s(false); const FighterId man = s.men[0]; s.w.SitDown(man); s.Step(5); s.told.clear();
        CHECK(s.w.Rise(man, team) && !s.w.Rise(man, team));
        for (Tick t = 1; t <= 59; ++t) { CHECK(s.w.Seated(man) == (t <= 36 ? "man_rises" : "man_turns")); s.Step(); CHECK(!InFight(s.Of(man)) && s.Of(man).team == Team::Enemy); }
        s.Step();
        CHECK(InFight(s.Of(man)) && s.Of(man).team == team && s.w.Seated(man).empty());
        CHECK(s.told.size() == 2 && s.told[0].kind == WorldEventKind::Rises && s.told[1].kind == WorldEventKind::TeamChanged && s.told[1].tick - s.told[0].tick == 59);
        CHECK(!s.w.Rise(man, team));                                       // he stands there already
    }
    // Somebody who stands only turns round; what he is at is dropped, and nobody can touch him meanwhile.
    Field s(false); const FighterId man = s.men[0]; s.Go({1.5f, 1}); s.w.Submit(man, {CommandKind::Attack, kLeft, "move_blow"}); s.Step(2);
    CHECK(s.w.Rise(man, Team::Player)); s.Step(6); CHECK(s.blows.empty() && s.w.Seated(man) == "man_turns" && s.Of(man).phase == Phase::Idle);
    s.Blow(s.men[1], {0, 1}); CHECK(s.blows.empty()); s.Step(50); CHECK(InFight(s.Of(man)) && s.Of(man).team == Team::Player);
    s.Blow(s.me, kRight); CHECK(s.blows.empty()); s.Blow(s.men[1], {0, 1}); CHECK(s.blows.size() == 1 && s.blows[0].target == man);      // a friend now, and a foe to the others
    // Called to the other side on his way up, he begins anew; and a man who sits down on his way stays.
    Field t(false); const FighterId two = t.men[1]; t.w.SitDown(two); t.w.Rise(two, Team::Player); t.Step(50); CHECK(t.w.Rise(two, Team::Enemy) && t.w.Seated(two) == "man_rises"); t.Step(59); CHECK(!InFight(t.Of(two))); t.Step(); CHECK(InFight(t.Of(two)) && t.Of(two).team == Team::Enemy);
    // The fallen and those who have walked off are not called this way.
    t.w.Inflict(t.me, two, 500, 0, "test"); CHECK(t.Of(two).phase == Phase::Dead && !t.w.Rise(two, Team::Player) && t.w.Seated(two).empty());
    t.w.FindMutable(t.men[2])->out = true; CHECK(!t.w.Rise(t.men[2], Team::Player) && t.w.Seated(t.men[2]).empty());
}

// ---- Whose it is ---------------------------------------------------------------------------------------------------------------------------

void ItBelongsToNobody() {
    Field s; s.Step();
    const FieldState& banner = s.Banner();
    CHECK(banner.owner == FieldOwner::Nobody && banner.progress == 0 && banner.prop && s.w.FindProp(banner.prop)->def.kind == PropKind::Banner && s.w.FindProp(banner.prop)->def.tag == "field_banner" && banner.men == s.men && banner.lord == s.lord);
    CHECK(s.Sitting() == 4 && AttackersAllowed(s.w, 0) == 2 && s.Of(s.lord).fieldShare == 1 && s.Of(s.men[2]).name == "三" && s.told.empty());
    CHECK(!s.w.DrumSilent({0, 0}) && !s.w.InBanner(s.me) && !s.w.BannerOf(s.me));                 // it is not his own
    // Nobody can cut it down, not even a keg beside it, and it stops nothing.
    Field blast; PropDef keg; keg.kind = PropKind::Keg; keg.at = {0.5f, 0}; keg.radius = 0.35f; keg.hits = 1; keg.blast = {2.3f, 0, 45, 5}; keg.damage = 1; keg.postureDamage = 40; const PropId powder = blast.w.AddProp(keg);
    blast.Go({-1.2f, 0}); blast.w.Submit(blast.me, {CommandKind::Attack, kRight, "move_blow"}); blast.Step(80); CHECK(!blast.w.FindProp(powder) && blast.w.FindProp(blast.Banner().prop) && blast.Told(WorldEventKind::FieldFallen) == 0);
    for (const WorldEvent& e : blast.told) CHECK(e.kind != WorldEventKind::PropHit || e.thing != blast.Banner().prop);
    s.Go({-1.2f, 0}); for (int i = 0; i < 6; ++i) s.Blow(s.me, kRight, "move_player_katana_heavy"); CHECK(s.w.FindProp(banner.prop) && s.Told(WorldEventKind::PropHit) == 0);
    // Without a banner in the room the men sit nowhere.
    Field none(false); none.w.SetPoints({}); BossDef def; SeatField(none.w, def, none.lord, none.men); CHECK(!none.w.Field() && InFight(none.Of(none.men[0])) && AttackersAllowed(none.w, 0) == 2);
}

void NinetyTicksWinIt() {
    Field s; s.Go({-1.9f, 0}); s.Step(89); CHECK(s.Banner().progress == 89 && s.Banner().owner == FieldOwner::Nobody && s.told.empty()); s.Step();
    CHECK(s.Banner().owner == FieldOwner::Player && s.told.size() == 5 && s.told[0].kind == WorldEventKind::FieldTaken && s.told[0].id == "player" && s.told[0].who == s.me && s.Told(WorldEventKind::Rises) == 4);
    CHECK(AttackersAllowed(s.w, 0) == 1 && AttackersAllowed(s.w, 1) == 2);
    s.Step(59); CHECK(s.Fighting(Team::Player) == 0 && s.w.Seated(s.men[0]) == "man_turns"); s.Step(); CHECK(s.Fighting(Team::Player) == 4 && s.Told(WorldEventKind::TeamChanged) == 4);
    s.Step(300); CHECK(s.Banner().progress == 0 && s.Told(WorldEventKind::FieldTaken) == 1);
    // Two metres, and not more.
    Field far; far.Go({-2.1f, 0}); far.Step(200); CHECK(far.Banner().progress == 0);
    // It counts in pieces: whoever goes away does not lose what he has.
    Field parts; parts.Go({-1, 0}); parts.Step(40); parts.Go({-6, 0}); parts.Step(200); CHECK(parts.Banner().progress == 40); parts.Go({1, 0}); parts.Step(50); CHECK(parts.Banner().owner == FieldOwner::Player);
}

void BlowsStopTheCount() {
    Field s; s.Go({-1, 0}); s.Step(30); CHECK(s.Banner().progress == 30);
    s.w.SetTransform(s.lord, {-2.5f, 0}, kRight); s.w.Submit(s.lord, {CommandKind::Attack, kRight, "move_blow"}); s.Step(3);
    CHECK(s.blows.size() == 1); const Tick at = s.Banner().progress; CHECK(at == 33); s.Step(29); CHECK(s.Banner().progress == at); s.Step(10); CHECK(s.Banner().progress == at + 10);     // half a second, and it is not set back
    // What he blocks does not stop it, nor a spear that he turns away.
    Field guard; guard.Go({-1, 0}); guard.w.SetTransform(guard.lord, {-2.5f, 0}, kRight); guard.w.Submit(guard.me, {CommandKind::Guard, kLeft, {}}); guard.Step(20);
    guard.w.Submit(guard.lord, {CommandKind::Attack, kRight, "move_blow"}); guard.Step(20); CHECK(guard.blows.size() == 1 && guard.blows[0].outcome == HitOutcome::Blocked && guard.Banner().progress == 40);
    // Somebody whose guard is broken holds nothing.
    Field broken; broken.Go({-1, 0}); broken.Step(10); broken.w.Break(broken.lord, broken.me, 40, "test"); broken.Step(39); CHECK(broken.Banner().progress == 10);
}

void HisOwnBannerHoldsIt() {
    Field s; s.Go({-3, 0}); s.w.Submit(s.me, {CommandKind::Plant, {}, {}}); s.Step(21); CHECK(s.w.BannerOf(s.me) && s.Banner().progress == 1);       // two and a half metres away from it
    s.Go({-9, 0}); s.Step(30); CHECK(s.Banner().progress == 31); s.w.Inflict(s.lord, s.me, 1, 1, "test"); s.Step(10); CHECK(s.Banner().progress == 41);   // wherever he is and whatever befalls him
    CHECK(AttackersAllowed(s.w, 0) == 3);
    s.Go({-1, 0}); s.Step(10); CHECK(s.Banner().progress == 51);              // both are no faster than one
    s.Go({-9, 0}); s.Step(39); CHECK(s.Banner().owner == FieldOwner::Player && AttackersAllowed(s.w, 0) == 2);
    Field far; far.Go({-5.2f, 0}); far.w.Submit(far.me, {CommandKind::Plant, {}, {}}); far.Step(80); CHECK(far.w.BannerOf(far.me) && far.Banner().progress == 0);
    // Given up it holds nothing any more.
    Field given; given.Go({-3, 0}); given.w.Submit(given.me, {CommandKind::Plant, {}, {}}); given.Step(30); given.Go({-8, 0});
    for (int i = 0; i < 40; ++i) { given.w.Submit(given.me, {CommandKind::Plant, {}, {}}); given.Step(); } const Tick at = given.Banner().progress; given.Step(50); CHECK(given.w.BannerOf(given.me)->given && at > 0 && at < 90 && given.Banner().progress == at && given.Banner().owner == FieldOwner::Nobody);
}

void TheMenCannotWinIt() {
    Field s; s.w.Rise(s.men[2], Team::Player); s.Step(60); s.w.SetTransform(s.men[2], {0, 1}, kLeft); s.Step(120); CHECK(InFight(s.Of(s.men[2])) && s.Of(s.men[2]).team == Team::Player && s.Banner().progress == 0);
    CHECK(s.Banner().owner == FieldOwner::Nobody && s.Told(WorldEventKind::FieldTaken) == 0);
    // Somebody else who fights beside him may, and two who stand there are no faster than one.
    Field two; const FighterId friendly = two.w.Add(Body("ally_x"), Team::Player, {0, 1}, kLeft); two.Step(20); CHECK(two.Banner().progress == 20);
    two.Go({-1, 0}); two.Step(30); CHECK(two.Banner().progress == 50); two.w.SetTransform(friendly, {-9, 4}, kRight); two.Step(10); CHECK(two.Banner().progress == 60);
}

// ---- What the boss does with it --------------------------------------------------------------------------------------------------------------

void InHisHands() {
    Field s; s.w.GiveField(FieldOwner::Enemy, 2); s.Step();
    CHECK(s.Banner().owner == FieldOwner::Enemy && AttackersAllowed(s.w, 0) == 3 && AttackersAllowed(s.w, 5) == 4 && s.told[0].id == "enemy" && s.told[0].who == kNoFighter && s.Told(WorldEventKind::Rises) == 2);
    s.Step(60); CHECK(s.Fighting(Team::Enemy) == 2 && s.Sitting() == 2);
    // Half of all posture, whatever it comes from.
    const auto posture = [&] { return s.Of(s.lord).posture; };
    s.Go({7.4f, 0}); s.Blow(s.me, kRight); CHECK(posture() == 10); s.w.Inflict(s.me, s.lord, 0, 30, "test"); CHECK(posture() == 25); s.w.FindMutable(s.lord)->posture = 0;
    s.w.Submit(s.lord, {CommandKind::Guard, kLeft, {}}); s.Step(12); s.Blow(s.me, kRight); CHECK(posture() == 10); s.w.FindMutable(s.lord)->posture = 0;
    // One more man each time; those who fight already go on, and nobody is told anything twice.
    s.told.clear(); s.w.GiveField(FieldOwner::Enemy, 3); s.Step(61); CHECK(s.Fighting(Team::Enemy) == 3 && s.Told(WorldEventKind::FieldTaken) == 0 && s.Told(WorldEventKind::Rises) == 1);
    // The player takes it back: they stop, turn round, and the fourth stands up.
    s.told.clear(); s.w.SetTransform(s.lord, {9, 0}, kLeft); s.Go({-1, 0}); s.w.FindMutable(s.me)->unhurt = 1000; s.Step(90); CHECK(s.Banner().owner == FieldOwner::Player && s.Told(WorldEventKind::Rises) == 4 && s.w.Seated(s.men[0]) == "man_turns" && s.w.Seated(s.men[3]) == "man_rises");
    CHECK(s.Of(s.lord).fieldShare == 1); s.Step(60); CHECK(s.Fighting(Team::Player) == 4);
}

void CarriedAndCutDown() {
    Field s; s.Step(); s.w.LiftField(); CHECK(s.Banner().carried && s.Banner().prop == 0 && s.w.Props().empty()); s.w.GiveField(FieldOwner::Enemy, 1, false);
    s.Go({0, 0}); s.Step(200); CHECK(s.Banner().progress == 0);               // where it stood there is nothing to be won
    s.w.PlantField({5, 5}, 3); CHECK(!s.Banner().carried && s.Banner().at.x == 5 && s.Banner().owner == FieldOwner::Enemy); s.told.clear();
    s.Go({3.5f, 5}); s.w.SetTransform(s.men[0], {6.2f, 5}, kLeft);
    s.Blow(s.men[0], kLeft); CHECK(s.w.FindProp(s.Banner().prop)->hitsLeft == 3);                       // his own men do it no harm
    s.w.FindMutable(s.me)->phase = Phase::Idle; const PropId pole = s.Banner().prop;
    s.Blow(s.me, kRight, "move_player_katana_1"); CHECK(s.w.FindProp(pole)->hitsLeft == 2); s.Step(30);
    s.Blow(s.me, kRight, "move_player_katana_heavy"); s.Step(60); CHECK(s.w.FindProp(pole)->hitsLeft == 1 && s.Told(WorldEventKind::FieldFallen) == 0);     // a heavy blow is one blow
    s.Blow(s.me, kRight, "move_player_katana_1"); s.Step(4);
    CHECK(!s.w.FindProp(pole) && s.Told(WorldEventKind::FieldFallen) == 1 && s.Told(WorldEventKind::PropBroken) == 0 && s.Told(WorldEventKind::BannerFallen) == 0);
    for (const WorldEvent& e : s.told) if (e.kind == WorldEventKind::FieldFallen) CHECK(e.who == s.me && e.at.x == 5 && e.thing == pole);
    CHECK(s.Banner().owner == FieldOwner::Nobody && s.Banner().prop == 0 && !s.Banner().carried && s.Sitting() == 4 && s.Told(WorldEventKind::SatDown) == 1 && s.Of(s.lord).fieldShare == 1 && s.Me().stamina > 0);
    s.Go({5, 5}); s.Step(200); CHECK(s.Banner().progress == 0);               // it lies there; standing over it is no use
    s.w.PlantField({5, -5}, 3); s.w.GiveField(FieldOwner::Enemy, 1); s.Go({4, -5}); s.w.FindMutable(s.me)->unhurt = 1000; s.Step(90); CHECK(s.Banner().owner == FieldOwner::Player);
    // The last part of the fight: back on its mound, everybody sits, and nobody can win it any more.
    s.Step(60); s.w.LiftField(); s.w.PlantField({0, 0}, 0); s.w.GiveField(FieldOwner::Nobody, 0, false); s.told.clear(); s.Go({-1, 0}); s.Step(300);
    CHECK(s.Banner().owner == FieldOwner::Nobody && s.Banner().progress == 0 && s.Sitting() == 4 && AttackersAllowed(s.w, 0) == 2);
}

void WhoFallsHasAName() {
    Field s; s.w.GiveField(FieldOwner::Player, 4); s.Step(61); s.told.clear();
    s.w.SetTransform(s.lord, {4.5f, 1}, kLeft); for (int i = 0; i < 40 && s.Of(s.men[0]).phase != Phase::Down; ++i) s.Blow(s.lord, kLeft);
    CHECK(s.Of(s.men[0]).phase == Phase::Down && s.Told(WorldEventKind::AllyFell) == 1 && s.Told(WorldEventKind::WentDown) == 1);
    for (const WorldEvent& e : s.told) if (e.kind == WorldEventKind::AllyFell) CHECK(e.id == "一" && e.who == s.men[0]);
    // He counts for nobody now, and may be called up again by whoever has the banner. Until then he lies there, takes nobody's place, and does not sit up either.
    s.w.GiveField(FieldOwner::Enemy, 2); s.Step(61); CHECK(s.Fighting(Team::Enemy) == 2 && s.Of(s.men[0]).phase == Phase::Down && s.Of(s.men[1]).team == Team::Enemy && s.Of(s.men[2]).team == Team::Enemy);
    s.told.clear(); s.w.GiveField(FieldOwner::Nobody, 0); s.Step(); CHECK(s.Of(s.men[0]).phase == Phase::Down && s.w.Seated(s.men[0]).empty() && s.Sitting() == 3);
    for (const WorldEvent& e : s.told) CHECK(e.kind != WorldEventKind::SatDown || e.who != s.men[0]);
    s.w.GiveField(FieldOwner::Enemy, 4); s.Step(61); CHECK(s.Fighting(Team::Enemy) == 3 && s.Of(s.men[0]).phase == Phase::Down);
    s.w.SetTeam(s.men[0], Team::Enemy); s.w.Raise(s.men[0], 0.5f); CHECK(InFight(s.Of(s.men[0])) && s.Of(s.men[0]).health == 50);
    s.told.clear(); s.w.Inflict(s.me, s.men[0], 500, 0, "test"); s.Step(); CHECK(s.Told(WorldEventKind::AllyFell) == 0 && s.Told(WorldEventKind::WentDown) == 1);     // on the other side nobody reads his name
    // The lord falls, and all is over with him. Whoever sits stays where he is.
    Field end; end.w.GiveField(FieldOwner::Enemy, 2); end.Step(61); end.w.FallTogether(Team::Enemy); CHECK(end.Of(end.men[0]).phase == Phase::Dead && end.Of(end.men[3]).phase == Phase::Idle && end.w.Seated(end.men[3]) == "man_sits");
    // Nobody stands up for a lord who has fallen a moment ago. Whoever was on his way to the other side goes on.
    for (const Tick on : {1, 30, 59}) {
        Field rises; rises.w.GiveField(FieldOwner::Enemy, 3); rises.Step(static_cast<int>(on)); rises.w.FallTogether(Team::Enemy); CHECK(rises.Sitting() == 4); rises.Step(200); CHECK(rises.Fighting(Team::Enemy) == 0 && rises.Sitting() == 4);
        for (const FighterId id : rises.men) CHECK(rises.Of(id).phase != Phase::Dead);
        Field won; won.w.GiveField(FieldOwner::Player, 2); won.Step(static_cast<int>(on)); won.w.FallTogether(Team::Enemy); won.Step(200); CHECK(won.Fighting(Team::Player) == 2 && won.Fighting(Team::Enemy) == 0 && won.Of(won.lord).phase == Phase::Dead);
    }
}

// The circle of 4.3: beside his banner his posture comes back fast, and whoever draws the room can see how wide it is.
void HisCircle() {
    Field s; s.Step(); const auto regained = [&] { s.w.FindMutable(s.lord)->posture = 200; s.Step(60); return 200 - s.Of(s.lord).posture; };
    const auto at = [&](float away) { s.w.SetTransform(s.lord, s.Banner().at + Vec2{away, 0}, kLeft); s.Step(); };
    CHECK(s.Banner().circle == 0 && s.Banner().regen == 0); at(0.5f); CHECK(regained() == 0);                // on the mound it has none
    s.w.PlantField({5, 5}, 3, 5, 28); CHECK(s.Banner().circle == 5 && s.Banner().regen == 28);
    at(1); CHECK(regained() == 0);                                       // it belongs to nobody
    s.w.GiveField(FieldOwner::Enemy, 1, false); at(4.9f); CHECK(std::fabs(regained() - 28) < 0.1f); at(5.1f); CHECK(regained() == 0); at(1);
    s.w.PlantField({5, 5}, 3, 8, 28); s.w.GiveField(FieldOwner::Enemy, 1, false); at(7.9f); CHECK(std::fabs(regained() - 28) < 0.1f);         // the wider one of the last part
    // It is his alone, and gone with the pole, with the banner in his hands, with whoever wins it, and with him.
    s.w.FindMutable(s.men[0])->posture = 200; s.w.SetTransform(s.men[0], {5, 6}, kLeft); s.Step(60); CHECK(s.Of(s.men[0]).posture == 200);
    s.w.LiftField(); CHECK(s.Banner().circle == 0); s.Step(); CHECK(regained() == 0);
    s.w.PlantField({5, 5}, 1, 5, 28); s.w.GiveField(FieldOwner::Enemy, 1, false); at(1); CHECK(s.Of(s.lord).fieldRegen == 28);
    s.w.GiveField(FieldOwner::Player, 4); s.Step(); CHECK(s.Of(s.lord).fieldRegen == 0 && regained() == 0);
    s.w.GiveField(FieldOwner::Enemy, 1, false); at(1); CHECK(s.Of(s.lord).fieldRegen == 28); s.w.FieldLord(s.men[1]); CHECK(s.Of(s.lord).fieldRegen == 0); s.w.FieldLord(s.lord);
    s.Go({3.5f, 5}); s.Blow(s.me, kRight, "move_player_katana_1"); s.Step(8); CHECK(s.Told(WorldEventKind::FieldFallen) == 1 && s.Banner().circle == 0 && s.Of(s.lord).fieldRegen == 0 && regained() == 0);
}

// The men of the player stop his charge, 4.3: one of them goes down, and he loses his balance. His brain may do both, and whose name it was is told.
void TheyStopHim() {
    Field s; s.w.GiveField(FieldOwner::Player, 4); s.Step(61); s.told.clear();
    s.w.SetTransform(s.men[0], {3, 3}, kRight); s.w.SetTransform(s.men[1], {5, 0.3f}, kRight); s.w.SetTransform(s.men[2], {4, -0.4f}, kRight); s.Go({2, 0});
    const std::vector<FighterId> row = ai_detail::MenAhead(s.w, s.Of(s.lord), 8); CHECK((row == std::vector<FighterId>{s.men[1], s.men[2]}));
    s.w.Inflict(s.lord, row[0], s.Of(row[0]).health, 0, "move_lord_run"); s.w.Break(s.me, s.lord, 90, "men"); s.Step();
    CHECK(s.Of(row[0]).phase == Phase::Down && s.Of(s.lord).phase == Phase::Broken && InFight(s.Of(row[1])) && s.Told(WorldEventKind::WentDown) == 1 && s.Told(WorldEventKind::AllyFell) == 1);
    for (const WorldEvent& e : s.told) if (e.kind == WorldEventKind::AllyFell) CHECK(e.id == "二" && e.who == row[0]);
}

// Struck down, called up and struck down again: a boon that heals for it heals once.
void OneManIsOneKill() {
    RunContent content = Both();
    BoonDef heals; heals.id = "boon_heals"; heals.mods.push_back({ModStat::HealOnKill, 5, 1}); content.boons.push_back(heals);
    RunState run; run.boons = {heals.id};
    BoonEffects effects(content, run); Field s; effects.EnterRoom(s.w, s.me); s.w.GiveField(FieldOwner::Enemy, 4); s.Step(61);
    s.w.FindMutable(s.me)->health = 20; s.w.FindMutable(s.men[0])->health = 1; s.Go({1.5f, 1}); s.Blow(s.me, kRight); const float once = s.Me().health; CHECK(s.Of(s.men[0]).phase == Phase::Down && once > 20);
    s.Step(20); s.w.Raise(s.men[0], 0.01f); s.Step(2); s.Blow(s.me, kRight); CHECK(s.Of(s.men[0]).phase == Phase::Down && s.Me().health == once); s.w.SetHooks(nullptr);
}

// ---- What the brains read of it ---------------------------------------------------------------------------------------------------------

void MenInTheWay() {
    Field s; s.w.GiveField(FieldOwner::Player, 4); s.Step(61);
    s.w.SetTransform(s.men[0], {4, 0.4f}, kRight); s.w.SetTransform(s.men[1], {2, -0.8f}, kRight); s.w.SetTransform(s.men[2], {6, 1.6f}, kRight); s.w.SetTransform(s.men[3], {10, 0}, kLeft);
    s.Go({7, 0}); const FighterId friendly = s.w.Add(Body("ally_x"), Team::Player, {5, 0}, kRight);          // he runs down the player, and whoever is no soldier of this field: neither of them stops him
    using ai_detail::MenAhead;
    CHECK((MenAhead(s.w, s.Of(s.lord), 12) == std::vector<FighterId>{s.men[0], s.men[1]}));                // the nearest first; not who is beside the line, nor behind him
    CHECK((MenAhead(s.w, s.Of(s.lord), 6) == std::vector<FighterId>{s.men[0]}) && MenAhead(s.w, s.Of(s.lord), 1).empty());
    s.w.Inflict(s.lord, s.men[0], 500, 0, "test"); CHECK((MenAhead(s.w, s.Of(s.lord), 12) == std::vector<FighterId>{s.men[1]}));        // whoever lies there stops nobody
    CHECK(InFight(s.Me()) && InFight(s.Of(friendly)));
    Field none(false); none.w.SetTeam(none.men[0], Team::Player); none.w.SetTransform(none.men[0], {5, 0}, kRight); CHECK(MenAhead(none.w, none.Of(none.lord), 12).empty());          // without a banner nobody is a man of it
}

void MenAreRead() {
    JsonValue file = Parse(ReadData("bosses/chapter1.json")); JsonValue gonzo = file.Find("bosses")->array.at(0);
    const auto with = [&](const std::string& men) { JsonValue one = gonzo; one.object.push_back({"men", Parse(men)}); BossDef def; const Result r = LoadBoss(one, def); return std::pair<Result, BossDef>{r, def}; };
    const auto good = with(R"([{"enemy":"enemy_spear_wall","name":"甲"},{"enemy":"enemy_ashigaru_swarmer","name":"乙"}])");
    CHECK(good.first.ok && good.second.men.size() == 2 && good.second.men[1].enemyId == "enemy_ashigaru_swarmer" && good.second.men[1].name == "乙");
    for (const auto& [men, says] : {std::pair<const char*, const char*>{"[]", "men: must be an array of 1 to 4"}, {R"([{"enemy":"boss_x","name":"甲"}])", "men[0].enemy: must be the id of an enemy"}, {R"([{"enemy":"enemy_x"}])", "men[0].name: must be"},
             {R"([{"enemy":"enemy_x","name":"甲"},{"enemy":"enemy_x","name":"甲"}])", "men[1].name: another of them"}, {R"([{"enemy":"enemy_x","name":"甲","team":1}])", "men[0].team: is not known here"}, {"[3]", "men[0]: must be an object"}})
        CHECK(!with(men).first.ok && with(men).first.error.find(says) != std::string::npos);
}

}  // namespace

int main() {
    SittingMenAreNobody(); RisingTakesAMoment();
    ItBelongsToNobody(); NinetyTicksWinIt(); BlowsStopTheCount(); HisOwnBannerHoldsIt(); TheMenCannotWinIt();
    InHisHands(); CarriedAndCutDown(); WhoFallsHasAName(); HisCircle(); OneManIsOneKill();
    MenInTheWay(); TheyStopHim(); MenAreRead();
    return Report("field");
}
