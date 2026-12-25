// Keeping a banner up, winning one and holding a ferry, step by step, and then with everybody's brains: DESIGN.md 5.3 and 5.7, ARCHITECTURE.md 13.3.
#include "FieldCh4.h"
using namespace ch4;

namespace {

using Kind = EncounterEvent::Kind;

FighterDef Plain(const char* id) { FighterDef d; d.id = id; d.maxHealth = 100; d.moves.resize(1); d.moves[0].id = "move_cut"; d.moves[0].startup = 5; d.moves[0].active = 1; d.moves[0].recovery = 5; d.moves[0].damage = 1; return d; }
const EncounterDef& Goal(const char* room) { return RoomOf4(room).encounter; }
EncounterDef Read(const std::string& text) { EncounterDef def; Good(LoadEncounter(Parse(text), def)); return def; }
std::string Refusal(const std::string& text) { EncounterDef def; const Result r = LoadEncounter(Parse(text), def); CHECK(!r.ok); return r.error; }
bool Contains(const std::string& text, std::string_view part) { return text.find(part) != std::string::npos; }

struct Scene {
    CombatWorld world;
    EncounterDirector director;
    std::vector<PointDef> points;
    std::vector<std::pair<Tick, EncounterEvent>> log;
    std::vector<FighterId> foes, friends;
    Tick now = 0;
    int stillToCome = 0;
    bool admit = true;                    // the engine puts whoever comes into the world at once
    Vec2 way{30, 0};                      // where the enemies come in, and stay

    Scene(const EncounterDef& def, std::vector<PointDef> at, const std::vector<std::string>& group = {}, std::uint64_t seed = 7) : points(std::move(at)) {
        FighterDef hero = Bearer(); hero.moves.push_back(Plain("x").moves[0]);
        world.Add(hero, Team::Player, {0, 0}, {1, 0});
        director.Start(def, points, group, Four().content.threatCosts, seed);
    }
    Scene(const Scene&) = delete;
    Fighter& Me() { return *world.FindMutable(0); }
    const EncounterState& State() const { return director.State(); }
    FighterId Foe(Vec2 at) { foes.push_back(world.Add(Plain("enemy_x"), Team::Enemy, at, {-1, 0})); return foes.back(); }
    void Step(Tick ticks = 1) {
        for (; ticks > 0; --ticks) {
            world.Step(true);
            ++now;
            for (EncounterEvent& event : director.Step(world, 0, stillToCome)) {
                if (event.kind == Kind::Wave && admit) for (const std::string& id : event.enemies) foes.push_back(world.Add(Plain(id.c_str()), Team::Enemy, way + Vec2{0, static_cast<float>(foes.size())}, {-1, 0}));
                if (event.kind == Kind::Comes && admit) {
                    friends.push_back(world.Add(Plain(event.enemies.at(0).c_str()), event.side, points.at(static_cast<std::size_t>(event.point)).at, {1, 0}));
                    director.Joined(world, friends.back(), event.point);
                }
                if (event.kind == Kind::Seized) CHECK(event.who == kNoFighter || world.SitDown(event.who));
                log.emplace_back(now, std::move(event));
            }
        }
    }
    void Plant(int tries = 1) { for (int i = 0; i < tries; ++i) { world.Submit(0, {CommandKind::Plant, {}, {}}); Step(); } }
    void Fells(std::size_t count = 100) { for (const FighterId id : foes) if (count && world.Find(id)->phase != Phase::Dead) { world.FindMutable(id)->phase = Phase::Dead; --count; } }
    int Count(Kind kind) const { return static_cast<int>(std::count_if(log.begin(), log.end(), [&](const auto& e) { return e.second.kind == kind; })); }
    std::vector<Tick> When(Kind kind) const { std::vector<Tick> t; for (const auto& [tick, event] : log) if (event.kind == kind) t.push_back(tick); return t; }
    const EncounterEvent& Last() const { return log.back().second; }
    bool Over(bool well) const { return !State().running && !log.empty() && Last().kind == Kind::Done && Last().well == well && Count(Kind::Done) == 1; }
};

// ---- Keep it up ------------------------------------------------------------------------------------------------------------------------------

void HoldIt() {
    EncounterDef def = Goal("room_ch4_marching_camp");
    CHECK(def.kind == EncounterKind::HoldBanner && def.ticks == 300 && def.pace == 0.85f && !ReplacesPlan(def.kind));
    def.ticks = 600;                                                                                      // long enough to look at everything on the way
    Scene s(def, {}); s.Foe({9, 0}); s.Step(50);
    CHECK(s.State().running && s.State().progress == 0 && s.State().left == 600 && s.log.empty());         // no mark is needed for it
    s.Plant(); s.Step(19); CHECK(s.State().left == 600); s.Step(); CHECK(s.State().left == 599);         // it stands on the twentieth tick after the first of the move
    s.Step(300); CHECK(s.State().left == 299 && std::fabs(s.State().progress - 301.0f / 600) < 1e-5f);
    // It falls: what has been counted stays, and he plants another one.
    const FighterId foe = s.Foe(s.world.BannerOf(0)->position + Vec2{1.0f, 0});
    for (int i = 0; i < 3; ++i) { CHECK(s.world.BannerOf(0)); s.world.Submit(foe, {CommandKind::Attack, {-1, 0}, "move_cut"}); s.Step(15); }
    CHECK(!s.world.BannerOf(0)); const Tick left = s.State().left; s.Step(100); CHECK(s.State().left == left && s.State().running);
    s.Me().plant.wait = 0; s.Plant(); s.Step(30); CHECK(s.State().left < left);
    s.Step(s.State().left - 1); CHECK(s.State().running && s.State().left == 1); s.Step(); CHECK(s.Over(true) && s.State().left == 0); s.Step(100); CHECK(s.log.size() == 1);

    // Whoever strikes all of them down before that has not held it; as long as somebody is still to come, or lies there and may get up, it goes on.
    Scene lost(def, {}); lost.Foe({9, 0}); lost.stillToCome = 1; lost.Plant(); lost.Step(100); lost.Fells(); lost.Step(50); CHECK(lost.State().running);
    const FighterId late = lost.Foe({8, 0}); lost.stillToCome = 0; lost.Step(20); lost.world.FindMutable(late)->phase = Phase::Down; lost.world.FindMutable(late)->def.downTicks = 1000; lost.Step(20); CHECK(lost.State().running);
    lost.world.FindMutable(late)->phase = Phase::Dead; lost.Step(); CHECK(lost.Over(false));
    // Nobody holds it from afar: it counts while he is in its circle himself, to the edge of it, and goes on when he comes back.
    Scene away(def, {}); away.Foe({9, 0}); away.Plant(); away.Step(40); const Vec2 pole = away.world.BannerOf(0)->position; const float edge = away.Me().def.banner.radius; const Tick mark = away.State().left;
    away.world.SetTransform(0, pole + Vec2{0, edge + 0.05f}, {1, 0}); away.Step(200); CHECK(away.State().left == mark && away.world.BannerOf(0) && away.State().running);
    away.world.SetTransform(0, pole + Vec2{0, edge - 0.05f}, {1, 0}); away.Step(200); CHECK(away.State().left == mark - 200);
    away.world.SetTransform(0, {-9, 0}, {1, 0}); away.Step(1000); CHECK(away.State().running && away.State().left == mark - 200); away.Fells(); away.Step(); CHECK(away.Over(false));
    // One that has been given up is not held, not even by him who stands beside it.
    Scene given(def, {}); given.Foe({9, 0}); given.Plant(); given.Step(40); const Tick before = given.State().left; given.world.SetTransform(0, {-6, 0}, {1, 0}); given.Plant(41);
    CHECK(given.world.BannerOf(0)->given); const Tick then = given.State().left; CHECK(then == before); given.world.SetTransform(0, given.world.BannerOf(0)->position + Vec2{0, 1}, {1, 0}); given.Step(60); CHECK(given.State().left == then);
}

void TheyAreSlow() {
    Scene s(Goal("room_ch4_marching_camp"), {});
    const FighterDef& wall = ch4::Foe("enemy_spear_wall").fighter; FighterDef slow = wall; s.director.Shape(slow);
    CHECK(std::fabs(slow.moveSpeed - wall.moveSpeed * 0.85f) < 1e-4f && slow.moves[0].startup == static_cast<Tick>(static_cast<float>(wall.moves[0].startup) / 0.85f + 0.5f) && slow.moves[0].startup > wall.moves[0].startup);
    CHECK(slow.downTicks == wall.downTicks && slow.maxHealth == wall.maxHealth && slow.moves[0].damage == wall.moves[0].damage && slow.moves[0].range == wall.moves[0].range);       // he lies for good, and strikes as hard as ever
    Scene usual(Read(R"({"kind":"hold_banner","ticks":60})"), {}); FighterDef same = wall; usual.director.Shape(same); CHECK(same.moveSpeed == wall.moveSpeed && same.moves[0].startup == wall.moves[0].startup);
}

// ---- Win one -------------------------------------------------------------------------------------------------------------------------------

void SeizeIt() {
    const EncounterDef& def = Goal("room_ch4_red_camp"); const std::vector<PointDef> marks{{"drum", 0, {5, 5}}, {"banner", 0, {3, 0}, {1, 0}, 0.3f}};
    CHECK(def.kind == EncounterKind::Seize && def.ticks == 90 && def.radius == 2 && !ReplacesPlan(def.kind));
    Scene s(def, marks); s.Foe({9, 0}); const FighterId near = s.Foe({6, 3}); const FighterId gone = s.Foe({3, 1}); s.world.FindMutable(gone)->phase = Phase::Dead;
    s.Step(200); CHECK(s.State().running && s.State().progress == 0);
    s.world.SetTransform(0, {1.5f, 0}, {1, 0}); s.Step(40); CHECK(s.State().left == 50);
    s.world.Inflict(near, 0, 1, 1, "test"); s.Step(29); CHECK(s.State().left == 50); s.Step(); CHECK(s.State().left == 49);         // a blow stops it for half a second and takes nothing away
    s.world.SetTransform(0, {0.5f, 0}, {1, 0}); s.Step(50); CHECK(s.State().left == 49);
    s.world.SetTransform(0, {3, -1.9f}, {1, 0}); s.Step(48); CHECK(s.State().running); s.Step();
    CHECK(s.log.size() == 2 && s.log[0].second.kind == Kind::Seized && s.log[0].second.point == 1 && s.log[0].second.who == near && s.Over(true) && s.world.Seated(near) == "man_sits");
    // His own banner beside it does the same while he is elsewhere. The rule is that of the field: CombatWorld::Wins.
    Scene own(def, marks); own.Foe({9, 0}); own.Plant(); own.Step(20); own.world.SetTransform(0, {-8, 0}, {1, 0}); own.Step(88); CHECK(own.State().running && own.State().left == 1); own.Step(); CHECK(own.Over(true));
    Scene far(def, marks); far.Foe({9, 0}); far.world.SetTransform(0, {-3, 0}, {1, 0}); far.Plant(); far.Step(150); CHECK(far.world.BannerOf(0) && far.State().left == 90);
    // All of them lie there, and he has not taken it.
    Scene late(def, marks); late.Foe({9, 0}); late.Step(10); late.Fells(); late.Step(); CHECK(late.Over(false) && late.Count(Kind::Seized) == 0);
    // Nobody stands near it when he has it: nobody sits down.
    Scene none(def, marks); none.stillToCome = 1; none.world.SetTransform(0, {3, 1}, {1, 0}); none.Step(90); CHECK(none.Over(true) && none.log[0].second.who == kNoFighter);
    CHECK(!Scene(def, {{"boat", 0, {0, 0}}}).State().running);
}

// ---- The ferry -------------------------------------------------------------------------------------------------------------------------------

std::vector<PointDef> Bank(int queue = 6, int posts = 2) {
    std::vector<PointDef> points{{"queue", 9, {90, 90}}};
    points.clear();
    for (int i = queue - 1; i >= 0; --i) points.push_back({"queue", i, {-1, static_cast<float>(i)}});
    for (int i = 0; i < posts; ++i) points.push_back({"post", i, {5, static_cast<float>(2 * i)}, {1, 0}, 1});
    points.push_back({"boat", 0, {0, 0}, {-1, 0}, 1});
    return points;
}
const EncounterDef& Ferry() { return Goal("room_ch4_ferry"); }
const std::vector<std::string>& Boatmen(std::size_t i = 0) { return RoomOf4("room_ch4_ferry").groups.at(i); }

void SomebodyStays() {
    CHECK(Ferry().kind == EncounterKind::Rearguard && Ferry().need == 6 && Ferry().men == (std::vector<std::string>{"ally_toothless", "ally_yahei"}) && ReplacesPlan(EncounterKind::Rearguard));
    Scene s(Ferry(), Bank(), Boatmen());
    CHECK(s.State().running && !s.State().asks); s.Step();
    CHECK(s.log.size() == 2 && s.log[0].second.kind == Kind::Wave && s.log[0].second.enemies == (std::vector<std::string>{Boatmen()[0], Boatmen()[1]}) && s.log[1].second.kind == Kind::Asks && s.log[1].second.point == 8 && s.State().asks);
    s.director.Leave(); s.Step(400); CHECK(s.log.size() == 2 && s.State().reached == 0 && s.State().progress == 0);            // nobody boards, nobody else comes, and he cannot go either
    s.director.Order(); s.director.Order(); s.Step();
    CHECK(s.log.size() == 5 && s.log[2].second.kind == Kind::Ordered && !s.State().asks);
    for (int i = 0; i < 2; ++i) { const EncounterEvent& e = s.log[static_cast<std::size_t>(3 + i)].second; CHECK(e.kind == Kind::Comes && e.side == Team::Player && e.enemies == std::vector<std::string>{Ferry().men[static_cast<std::size_t>(i)]} && e.point == 6 + i && s.director.PointOf(s.friends.at(static_cast<std::size_t>(i))) == e.point); }
    CHECK(!s.director.Leads(s.friends[0]) && !s.director.Calms()); FighterDef same = Plain("ally_x"); s.director.Shape(same); CHECK(same.moveSpeed == Plain("ally_x").moveSpeed);
    // The same key says who stays and, later, that he boards himself. Pressed twice in the heat of it, it sends nobody away: a second and a half has to pass, and the screen can see when.
    Scene twice(Ferry(), Bank(), Boatmen()); twice.Step(60); CHECK(!twice.State().mayLeave); twice.director.Order(); twice.Step(); CHECK(twice.Count(Kind::Ordered) == 1);
    for (int i = 1; i < 90; ++i) { twice.Step(); twice.director.Leave(); CHECK(!twice.State().mayLeave && twice.State().running); }
    twice.Step(); CHECK(twice.State().mayLeave && twice.State().running && twice.Count(Kind::Left) == 0);
    twice.director.Leave(); twice.Step(); CHECK(twice.Count(Kind::Left) == 1 && twice.Over(false) && !twice.State().mayLeave);
    // Nobody says anything: they step out by themselves.
    Scene silent(Ferry(), Bank(), Boatmen()); silent.Step(600); CHECK(silent.Count(Kind::Ordered) == 0); silent.Step(); CHECK(silent.Count(Kind::Ordered) == 1 && silent.Count(Kind::Comes) == 2);
    // Said before anybody has asked, it is not said.
    Scene early(Ferry(), Bank(), Boatmen()); early.director.Order(); early.Step(10); CHECK(early.State().asks);
}

void SixBoard() {
    Scene s(Ferry(), Bank(), Boatmen()); s.Step(); s.Fells(); s.director.Order(); s.Step(); const Tick from = s.now;
    s.Step(239); CHECK(s.Count(Kind::Boarded) == 0 && s.State().reached == 0 && s.State().left == 6 * 240 - 239); s.Step(); CHECK(s.Count(Kind::Boarded) == 1);
    // Somebody within three metres of the boat: they wait, and go on where they were.
    s.Step(100); const FighterId foe = s.Foe({2.9f, 0}); s.Step(500); CHECK(s.Count(Kind::Boarded) == 1 && std::fabs(s.State().progress - 100.0f / 240) < 1e-5f);
    s.world.SetTransform(foe, {3.1f, 0}, {-1, 0}); s.Step(139); CHECK(s.Count(Kind::Boarded) == 1); s.Step(); CHECK(s.Count(Kind::Boarded) == 2);
    s.Step(4 * 240 - 1); CHECK(s.State().running && s.State().reached == 5); s.Step(); CHECK(s.Over(true) && s.State().reached == 6 && s.now == from + 6 * 240 + 500);
    const std::vector<Tick> when = s.When(Kind::Boarded); int n = 0;
    for (const auto& [tick, e] : s.log) if (e.kind == Kind::Boarded) { CHECK(e.count == n + 1 && s.points[static_cast<std::size_t>(e.point)].id == "queue" && s.points[static_cast<std::size_t>(e.point)].order == n); ++n; }
    CHECK(when.size() == 6 && when[5] - when[4] == 240); const std::size_t said = s.log.size(); s.Step(1000); CHECK(s.log.size() == said);     // nobody else comes
    // A map with fewer places in the queue than people: they board all the same.
    Scene few(Ferry(), Bank(2), Boatmen()); few.way = {30, 0}; few.Step(); few.director.Order(); few.Step(1 + 6 * 240); CHECK(few.Over(true)); int unseen = 0; for (const auto& [tick, e] : few.log) unseen += e.kind == Kind::Boarded && e.point == -1; CHECK(unseen == 4);
}

void TwoAndTwo() {
    const auto cost = [](const std::vector<std::string>& ids) { int sum = 0; for (const std::string& id : ids) sum += Foe(id).threatCost; return sum; };
    std::set<std::string> drawn;
    for (std::size_t g = 0; g < 2; ++g) for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        Scene s(Ferry(), Bank(), Boatmen(g), seed); s.Step(); s.director.Order(); s.Step(); const Tick from = s.now;
        for (int i = 0; i < 6 * 240 - 1; ++i) { s.Step(); if (s.now % 7 == 0) s.Fells(1); }
        const std::vector<Tick> when = s.When(Kind::Wave); std::vector<std::string> came;
        CHECK(when.size() == 5); for (std::size_t i = 1; i < when.size(); ++i) CHECK(when[i] == from + 300 * static_cast<Tick>(i));
        for (const auto& [tick, e] : s.log) if (e.kind == Kind::Wave) { CHECK(e.enemies.size() <= 2 && !e.enemies.empty()); came.insert(came.end(), e.enemies.begin(), e.enemies.end()); if (came.size() > Boatmen(g).size()) CHECK(e.enemies.size() == 2 && cost(e.enemies) <= Ferry().budget); }
        for (std::size_t i = 0; i < Boatmen(g).size(); ++i) CHECK(came[i] == Boatmen(g)[i]);                          // first those of the group, in their order
        for (std::size_t i = Boatmen(g).size(); i < came.size(); ++i) { CHECK(Has(Boatmen(g), came[i])); drawn.insert(came[i]); }
    }
    CHECK(drawn.size() >= 4);
    // Four at most: whoever strikes nobody down meets no fifth, and the wave comes as soon as there is room.
    Scene s(Ferry(), Bank(), Boatmen()); s.Step(); s.director.Order(); s.Step(400); CHECK(s.foes.size() == 4); s.Step(500); CHECK(s.foes.size() == 4); s.Fells(1); s.Step(5); CHECK(s.foes.size() == 4); s.Fells(1); s.Step(); CHECK(s.foes.size() == 6);
    // Those who have been called and never come are not waited for.
    Scene lost(Ferry(), Bank(), Boatmen()); lost.admit = false; lost.Step(); lost.director.Order(); lost.Step(1 + 6 * 240); CHECK(lost.Over(true) && lost.Count(Kind::Wave) >= 2);
}

void OrHeGoes() {
    Scene s(Ferry(), Bank(), Boatmen()); s.Step(); s.director.Order(); s.Step(300); s.director.Leave(); s.Step();
    CHECK(s.Over(false) && s.log[s.log.size() - 2].second.kind == Kind::Left && s.State().reached == 1); s.Step(400); CHECK(s.Last().kind == Kind::Done);
    // A map without the marks: an ordinary fight.
    for (const std::vector<PointDef>& marks : {Bank(6, 1), Bank(6, 0), std::vector<PointDef>{{"post", 0, {0, 0}}, {"post", 1, {0, 1}}}}) { Scene bare(Ferry(), marks, Boatmen()); CHECK(!bare.State().running); bare.director.Order(); bare.director.Leave(); bare.Step(700); CHECK(bare.log.empty()); }
    CHECK(!Scene(Ferry(), Bank(), {}).State().running);
}

// ---- Data and the run ------------------------------------------------------------------------------------------------------------------------

void ItIsChecked() {
    const std::string ferry = R"({"kind":"rearguard","need":6,"every":240,"radius":3,"waveEvery":300,"budget":6,"men":)";
    CHECK(Contains(Refusal(ferry + "[]}"), "men: must be an array of 1 to 4 ids") && Contains(Refusal(ferry + "3}"), "men: must be") && Contains(Refusal(ferry + R"(["enemy_archer"]})"), "must name an ally_") && Contains(Refusal(ferry + R"(["ally_yahei","ally_yahei"]})"), "names ally_yahei twice"));
    CHECK(Contains(Refusal(R"({"kind":"seize","ticks":90,"radius":2,"men":["ally_yahei"]})"), "men: means nothing to a seize") && Contains(Refusal(R"({"kind":"hold_banner"})"), "ticks: a hold_banner needs it") && Contains(Refusal(R"({"kind":"hold_banner","ticks":60,"pace":0.1})"), "pace") && Contains(Refusal(R"({"kind":"hold_banner","ticks":60,"radius":2})"), "radius: means nothing to a hold_banner"));
    // In a room they must be men that there are, and there must be somebody against whom they hold it.
    const auto room = [](const std::string& from, const std::string& to) {
        std::string text; { std::ifstream in(std::string(Real3("run/chapter4.json") ? HATA_DATA_DIR "/" : HATA_TEST_DATA_DIR "/chapter4/") + "run/chapter4.json", std::ios::binary); std::ostringstream all; all << in.rdbuf(); text = all.str(); }
        const std::size_t at = text.find(from); CHECK(at != std::string::npos); if (at != std::string::npos) text.replace(at, from.size(), to);
        RunContent out; const Result r = LoadFour(Four().catalog, Parse(text), out); return r.ok ? std::string() : r.error;
    };
    CHECK(Contains(room("\"ally_yahei\"", "\"ally_nobody\""), "encounter.men: unknown ally ally_nobody") && Contains(room(R"(, "men": ["ally_toothless", "ally_yahei"])", ""), "needs somebody who stays behind"));
    CHECK(Contains(room(R"(["enemy_monk"],)", R"(["ally_yahei"],)"), "unknown enemy ally_yahei"));           // no group has an ally in it
    CHECK(Four().catalog.allies.size() == 10 && std::none_of(Four().content.threatCosts.begin(), Four().content.threatCosts.end(), [](const auto& one) { return one.first.compare(0, 5, "ally_") == 0; }));
}

void WhoHasFallen() {
    for (const bool well : {true, false}) {
        Profile profile = Hatamoto(); RunDirector director(Four().content, profile);
        CHECK(director.Begin("ch4", 7).ok); profile.run.roomId = "room_ch4_ferry"; profile.run.depth = 9;
        director.EncounterDone(well); director.EncounterDone(well);
        CHECK(profile.run.fallen == Ferry().men && profile.HasFlag("flag_ch4_boat_full") == well && profile.run.encounterWell == well);
        Profile back; CHECK(LoadProfile(SaveProfile(profile), back).ok && back.run.fallen == Ferry().men);        // and the save remembers them
        profile.run.roomId = "room_ch4_red_camp"; director.EncounterDone(true); CHECK(profile.run.fallen == Ferry().men);
    }
}

// ---- With everybody's brains ----------------------------------------------------------------------------------------------------------------

struct Ferried { bool won = false, well = false, endless = false; int fallen = 0, boarded = 0; float lost = 0, seconds = 0, held = 0; };
Ferried HoldTheFerry(std::uint64_t seed, bool stays, std::size_t group, float health = 0.0f) {
    const RoomDef& room = RoomOf4("room_ch4_ferry"); const career::Place place = PlaceFor(room.id);
    Field s(place, seed, Bearer(health), 2);
    EncounterDirector ferry; ferry.Start(room.encounter, place.points, room.groups[group], Four().content.threatCosts, seed);
    ch3::Swordsman man(seed); Ferried out; const float whole = s.Hero().health; int asked = 0, held = 0;
    for (int tick = 0;; ++tick) {
        if (tick > 60 * 180) { out.endless = true; break; }
        if (s.Hero().phase == Phase::Dead) break;
        if (!ferry.State().running && (s.Standing() == 0 || !out.well)) { out.won = true; break; }
        s.tokens.SetCapacity(AttackersAllowed(s.world, 0));
        if (ferry.State().asks && ++asked == 90) ferry.Order();
        if (!stays && ferry.State().reached >= 2) ferry.Leave();
        ch3::StepRoom(s, man(s));
        for (const Fighter& f : s.world.Fighters()) held += f.holding != kNoFighter;
        for (const EncounterEvent& e : ferry.Step(s.world, s.player)) {
            if (e.kind == Kind::Wave) for (const std::string& id : e.enemies) s.Enter(id, true);
            if (e.kind == Kind::Comes) { const PointDef& post = place.points[static_cast<std::size_t>(e.point)]; ferry.Joined(s.world, s.Join(e.enemies[0], post.at, e.side), e.point); }
            out.boarded += e.kind == Kind::Boarded;
            if (e.kind == Kind::Done) out.well = e.well;
        }
        out.seconds += kFixedDt;
    }
    for (const Fighter& f : s.world.Fighters()) out.fallen += f.team == Team::Player && f.id != s.player && !InFight(f);
    out.lost = whole - s.Hero().health; out.held = static_cast<float>(held) * kFixedDt;
    return out;
}
void ItCanBeHeld() {
    for (const bool stays : {true, false}) {
        int won = 0, well = 0, endless = 0, fallen = 0; float lost = 0, seconds = 0, held = 0;
        for (std::uint64_t seed = 1; seed <= 40; ++seed) { const Ferried f = HoldTheFerry(seed, stays, seed % 2); won += f.won; well += f.well; endless += f.endless; fallen += f.fallen; lost += f.lost / 40; seconds += f.seconds / 40; held += f.held / 40; CHECK(!f.well || f.boarded == 6); }
        std::printf("  the ferry, %s: 40 fights, over well %d, won %d, the two of them struck down %d times, %.0f health lost, %.0f s; an enemy held by one of them for %.0f s\n", stays ? "to the last man" : "he goes after two", well, won, fallen, static_cast<double>(lost), static_cast<double>(seconds), static_cast<double>(held));
        CHECK(endless == 0 && (stays ? well >= 24 && held > 5 : well == 0 && won >= 30));
    }
    // Twice the same.
    const Ferried a = HoldTheFerry(3, true, 1), b = HoldTheFerry(3, true, 1); CHECK(a.lost == b.lost && a.seconds == b.seconds && a.fallen == b.fallen);
}

}  // namespace

int main() {
    HoldIt(); TheyAreSlow(); SeizeIt();
    SomebodyStays(); SixBoard(); TwoAndTwo(); OrHeGoes();
    ItIsChecked(); WhoHasFallen();
    ItCanBeHeld();
    return Report("ch4_encounter");
}
