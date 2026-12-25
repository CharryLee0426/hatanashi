#pragma once
// Somebody plays the rooms of chapter 5 without the engine: the whole man of chapter 4 (Career4.h), who guards, parries, braces and plants his banner, and beside him, or not, the same man
// who also gives orders. The rooms are circles of the size that DESIGN.md 5.4 gives with the marks that 14.1 asks for; nobody has built one yet. What Career4.h says about programs that play
// goes for this one too: it compares, and it does not know how hard the chapter is for a person. The numbers of the chapter are another part's (W15); this is what the orders are worth.
//
// Career, below, plays the whole chapter as the ones of chapters 2 to 4 do: wounds, orders and men are carried from room to room, the hand on his shoulder and the roll call are there. What stands
// in for something: the rooms, until SourceArt/rooms/<id>.json is there; 严景, who is a coin with the numbers of DESIGN.md 1.2 until BotsGenkei.h is there. Then he fights himself and nothing is
// to be changed here: kGenkei. The boons of the taisho come with run/boons_taisho.json by themselves.
#include "BotsOrders.h"
#include "Career4.h"
#include "Chapter5.h"
#if __has_include("BotsGenkei.h")
#include "BotsGenkei.h"
#define HATA_GENKEI_HIMSELF 1
#endif

namespace career5 {
using namespace room;
using career::Past;

inline const ChapterDef& Keep() { return Five().content.chapters.at(4); }

inline career::Place PlaceFor(const std::string& id) {
    static const std::map<std::string, float> across = {{"two_armies", 24}, {"shut_town", 20}, {"bridge_assault", 16}, {"castle_gate", 22}, {"wounded_store", 14}, {"stone_steps", 20}, {"drum_tower", 18}, {"armoury", 14},
        {"ledger_ruin", 16}, {"inner_bailey", 22}, {"stair_hall", 18}, {"guard_floor", 20}, {"torn_pages", 18}, {"tenshu", 22}};
    career::Place place; const RoomDef& room = RoomOf5(id); const auto found = across.find(id.substr(9)); CHECK(found != across.end());
    place.edge = found == across.end() ? 11.0f : found->second * 0.5f; const float s = place.edge / 11.0f;
    place.start = {-9 * s, 0}; place.spawns = career::Ring(place.edge);
    if (career::Has(room.ground, "cover")) for (const Vec2 at : {Vec2{3, 5.5f}, Vec2{3, -5.5f}, Vec2{-3.5f, 6.5f}}) place.covers.push_back({at * s, career::kBundle, 0});
    if (career::Has(room.ground, "hide")) for (const Vec2 at : {Vec2{7, 6}, Vec2{7, -6}, Vec2{9.5f, 0}}) place.points.push_back({"hide", static_cast<int>(place.points.size()), at * s, {-1, 0}, 1});
    return place;
}

// The room with the people of chapter 5: whoever has learned something has learned it, and the plan brings them as the engine does.
struct Field : orders::Field {
    using orders::Field::Field;
    void Enter(const std::string& id, bool late) {
        const EnemyDef* learned = LaterFor(Five().content, Five().later, id, "ch5");
        if (!learned) { ch4::Field::Enter(id, late); return; }
        const Vec2 at = WhereTheyComeIn(late);
        enemies.push_back({world.Add(learned->fighter, Team::Enemy, at, Hero().position - at), *learned, {}});
    }
    // Who has done what he came for walks off, and nobody can bump into him (ARCHITECTURE.md 14, ManGoes). The circle knows no such bodies: there he stood in a gap between a stone and the
    // player for ever, both of them walking. So he is put a long way outside; the circle brings him back to its wall with every step, and nobody ever sees him there.
    void Go(const Command& hero = {}) {
        orders::Field::Go(hero);
        for (const Fighter& f : world.Fighters()) if (f.team == Team::Player && f.id != player && f.out) world.SetTransform(f.id, {1000.0f + 10.0f * static_cast<float>(f.id), 0}, f.facing);
    }
};

// ---- Who gives orders ------------------------------------------------------------------------------------------------------------------------------

// What somebody does who has understood the three of them, with what he sees on the screen. He keeps his orders for those who look dangerous, takes the one that fits
// those who stand there, and does not press the key while a blow is on its way.
struct OrderHabit {
    int balls = 3;                     // a volley as soon as so many stand before him with nothing between
    int falls = 3;                     // in halves of a man: what somebody is worth to him who will not stand up after his ball
    int hold = 3;                      // the two go in when no more than so many are on their feet
    float fear = 2.0f;                 // and only for somebody who is worth it
    float need = 7.0f;                 // he spends an order on those who look as dangerous as this; on others only what he has left over
    int inRoom = 3;                    // so many in one room
    bool muster = true;                // a volley at the monk who reads his list
};
template <class Man> class Commander {
public:
    Commander(Man man, OrderHabit habit, int fightsAfter = 0) : man_(std::move(man)), habit_(habit), after_(fightsAfter) {}
    int given[4] = {};                 // by kind
    Command operator()(Sim& s) {
        const Command c = man_(s);
        const Baton* baton = s.world.Orders();
        if (!baton || baton->away || baton->kind != OrderKind::None || baton->left <= 0 || baton->men.empty()) return c;
        const Fighter& me = s.Hero();
        if (me.phase != Phase::Idle && me.phase != Phase::Guard) return c;
        for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f)) if (const int eta = ch2::EtaOf(s, f); eta >= 0 && eta < 24) return c;
        Vec2 aim; const OrderKind kind = Which(s, me, aim);
        if (kind == OrderKind::None) return c;
        if (baton->given >= habit_.inRoom || (danger_ < habit_.need && baton->left <= after_ && !(reads_ && kind == OrderKind::Volley))) return c;
        if (s.world.Now() < again_) return c;
        again_ = s.world.Now() + 60; ++given[static_cast<int>(kind)];
        s.world.Submit(s.player, orders::Orders(kind, aim));                                      // beside what his hands do: he can walk with it
        return c;
    }
private:
    static float Fears(const std::string& id) {
        static const std::map<std::string, float> known{{"enemy_duelist", 5}, {"enemy_monk", 5}, {"enemy_grappler", 3}, {"enemy_ambusher", 3}, {"enemy_musketeer", 2.5f}, {"enemy_shield_bearer", 2}, {"enemy_spear_wall", 2}, {"enemy_bomber", 2}, {"enemy_charger", 2}};
        const auto one = known.find(id); return one == known.end() ? 1.0f : one->second;
    }
    // Whoever stands off and shoots is not reached by two men with their hands, and whoever charges runs them down.
    static bool Holds(const std::string& id) { return id != "enemy_musketeer" && id != "enemy_archer" && id != "enemy_charger" && id != "enemy_bomber" && id != "enemy_ambusher" && id != "enemy_drummer"; }
    static bool Sheltered(const Sim& s, Vec2 from, Vec2 there) {
        const Vec2 way = there - from; const float far = Length(way);
        return std::any_of(s.world.Props().begin(), s.world.Props().end(), [&](const Prop& p) { const Vec2 to = p.position - from; const float along = far > 0 ? Dot(to, way) / far : 0; return p.def.kind == PropKind::Cover && along > 0 && along < far && std::fabs(way.x * to.y - way.y * to.x) < p.def.radius * far; });
    }
    OrderKind Which(const Sim& s, const Fighter& me, Vec2& aim) {
        reads_ = false; danger_ = 0; int standing = 0, shooters = 0, near = 0; const Fighter* worst = nullptr; const Fighter* monk = nullptr; Vec2 mean{}; std::vector<const Fighter*> open;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team != Team::Enemy || !InFight(f) || f.unseen || f.out) continue;
            const float far = Length(f.position - me.position); const std::string& id = f.def.id; ++standing; near += far < 5; danger_ += Fears(id);
            if (id == "enemy_musketeer" || id == "enemy_archer") { ++shooters; mean = mean + (f.position - me.position); }
            if (id == "enemy_monk") monk = &f;
            if (id != "enemy_shield_bearer" && far < 14 && !Sheltered(s, me.position, f.position)) open.push_back(&f);
            if (Holds(id) && (!worst || Fears(id) > Fears(worst->def.id) || (Fears(id) == Fears(worst->def.id) && far < Length(worst->position - me.position)))) worst = &f;
        }
        const bool lies = std::any_of(s.world.Fighters().begin(), s.world.Fighters().end(), [&](const Fighter& f) { return s.world.Lies(f.id) == "man_lies"; });
        if (habit_.muster && monk && lies && Length(monk->position - me.position) < 14) { reads_ = true; aim = Normalized(monk->position - me.position); return OrderKind::Volley; }
        // Three balls want three who stand before him with nothing between.
        int most = 0; Vec2 where; const float ball = me.def.orders.volley.damage;
        for (const Fighter* f : open) for (const Fighter* g : open) {
            const Vec2 way = Normalized(Normalized(f->position - me.position) + Normalized(g->position - me.position)); int n = 0;
            for (const Fighter* h : open) if (Dot(Normalized(h->position - me.position), way) > 0.87f) n += h->health <= ball ? habit_.falls : 2;
            if (n > most) { most = n; where = way; }
        }
        if (most >= 2 * habit_.balls) { aim = where; return OrderKind::Volley; }
        if (shooters >= 2 && near == 0) { aim = Normalized(mean); return OrderKind::Shield; }
        if (!worst || standing < 2 || standing > habit_.hold || Fears(worst->def.id) < habit_.fear) return OrderKind::None;
        aim = Normalized(worst->position - me.position);
        return OrderKind::Charge;
    }
    Man man_;
    OrderHabit habit_;
    int after_;
    bool reads_ = false;
    float danger_ = 0;
    Tick again_ = 0;
};

// ---- A fight ---------------------------------------------------------------------------------------------------------------------------------------

struct Fought {
    bool won = false, endless = false; float lost = 0; Tick ticks = 0; int given = 0, wasted = 0, fell = 0, bodies = 0, lay = 0, named = 0, raised = 0; std::string killer;
    bool came = false; std::map<std::string, float> hurt; float bossLeft = 0; int phase = 0;                   // somebody was there to fight; health lost to each kind; of the last man
};

template <class Hands> Fought FightRoom(const career::Place& place, const FightPlan& plan, const FighterDef& hero, BoonEffects* boons, RunDirector* director, Hands& hands, std::uint64_t seed) {
    Fought out; Rng rng(seed);
    Field s(place, rng.Next(), hero, -1); s.more = plan.extraAttackers; out.came = !plan.enemies.empty();
    if (director) director->HandBaton(s.world, s.player);
    for (std::size_t i = 0; i < plan.enemies.size(); ++i) {
        s.Enter(plan.enemies[i], false);
        if (static_cast<int>(i) != plan.veteran) continue;
        Fighter& f = *s.world.FindMutable(s.enemies.back().id); f.def.maxHealth *= plan.veteranHealth; f.def.maxPosture *= plan.veteranPosture; f.health = f.def.maxHealth;
    }
    if (boons) boons->EnterRoom(s.world, s.player);
    const float before = s.Hero().health; std::size_t wave = 0; Tick quiet = 0; career::GetsLoose loose; career4::GoesRound round;
    const auto living = [&] { int n = 0; for (const Fighter& f : s.world.Fighters()) n += f.team == Team::Enemy && StillCounts(f); return n; };       // whoever lies there is one of them
    while (s.Hero().phase != Phase::Dead) {
        if (wave < plan.waves.size() && living() <= plan.waves[wave].whenLeft && ++quiet > plan.waves[wave].after) { for (const std::string& id : plan.waves[wave].enemies) s.Enter(id, true); ++wave; quiet = 0; }
        if (wave == plan.waves.size() && s.Standing() == 0) break;
        const Command c = round(s, loose(s, hands(s)));
        s.Go(c); if (director) director->KeepOrders(s.world);
        out.bodies = std::max(out.bodies, s.Bodies());
        for (const WorldEvent& e : s.world.WorldEvents()) { out.lay += e.kind == WorldEventKind::WentDown; out.named += e.kind == WorldEventKind::Named; out.raised += e.kind == WorldEventKind::Raised; }
        for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.damage > 0 && e.attacker != kNoFighter && e.attacker != s.player) { out.killer = s.world.Find(e.attacker)->def.id; out.hurt[out.killer] += e.damage; }
        if (++out.ticks > career::kEndless) { out.endless = true; break; }
    }
    out.won = s.Hero().phase != Phase::Dead && !out.endless; out.lost = before - s.Hero().health; out.given = s.world.OrdersGiven(s.player);
    out.wasted = s.Told(WorldEventKind::OrderWasted); out.fell = s.Told(WorldEventKind::AllyFell);
    return out;
}

using WholeMan = ch4::WithBanner<career4::Retainer>;
inline WholeMan TheWholeMan(const career4::Kind& kind, const moon::Fencer& hands, const Past& past, std::uint64_t seed, const std::vector<std::string>& boons = {}, const BoonEffects* effects = nullptr, ch4::BannerHabit cloth = {}) {
    return WholeMan(career4::Retainer(kind, hands, past, seed, boons, effects), cloth);
}

// ---- Groups -------------------------------------------------------------------------------------------------------------------------------------------

// Until a room of the chapter is built it is the circle of PlaceFor; from then on the real one is read.
inline const career::Place& PlaceOf(const std::string& id) {
    static std::map<std::string, career::Place> all;
    if (const auto known = all.find(id); known != all.end()) return known->second;
    const std::filesystem::path file = career::RoomFolder() / (id + ".json");
    return all[id] = std::filesystem::exists(file) ? career::Read(Parse(career::TextOf(file))) : PlaceFor(id);
}
// How many of them somebody has built: what is measured in a circle says nothing about the marks of the real room (DESIGN.md 5.1).
inline int RoomsBuilt() { int n = 0; for (const RoomDef& room : Keep().rooms) n += std::filesystem::exists(career::RoomFolder() / (room.id + ".json")); return n; }
// Every fight that somebody can meet: each group of a room in that room, and each of the deck in every room that draws from it, has the ground for it and stands at a depth that can pay for
// it. A room of this chapter never leaves its own depths (it has no halves), so there is nothing else to ask for. group: as RunState::group has it.
struct Meeting { const RoomDef* room; int group; const std::vector<std::string>* ids; bool own; int cost; };
inline int CostOf(const std::vector<std::string>& ids) { int cost = 0; for (const std::string& id : ids) for (const auto& [who, one] : Five().content.threatCosts) if (who == id) cost += one; return cost; }
inline std::vector<Meeting> Meetings() {
    const ChapterDef& chapter = Keep();
    CHECK(chapter.halfDepth == 0);
    std::vector<Meeting> all;
    for (const RoomDef& room : chapter.rooms) {
        const int own = static_cast<int>(room.groups.size());
        for (int g = 0; g < own; ++g) all.push_back({&room, g, &room.groups[static_cast<std::size_t>(g)], true, CostOf(room.groups[static_cast<std::size_t>(g)])});
        if ((room.kind != RoomKind::Combat && room.kind != RoomKind::Story) || own == 0) continue;
        for (std::size_t g = 0; g < chapter.deck.size(); ++g) {
            const std::vector<std::string>& ids = chapter.deck[g];
            const int cost = CostOf(ids);
            const bool fits = std::all_of(Five().content.needsGround.begin(), Five().content.needsGround.end(), [&](const auto& need) { return !career::Has(ids, need.first) || career::Has(room.ground, need.second); });
            bool comes = false;
            for (int depth = room.depthMin; depth <= room.depthMax; ++depth) { const int budget = chapter.budgets.at(static_cast<std::size_t>(depth - 1)); comes = comes || (cost <= budget && cost >= budget - 3); }
            if (fits && comes) all.push_back({&room, own + static_cast<int>(g), &ids, false, cost});
        }
    }
    return all;
}
inline std::string NameOf(const Meeting& m) { return m.room->id.substr(9) + (m.own ? " " + std::to_string(m.group + 1) : " deck " + std::to_string(m.group - static_cast<int>(m.room->groups.size()) + 1)); }
// As RunDirector::Plan has it without a risk: four stand there, and whoever is left comes in as soon as one of them has fallen.
inline FightPlan PlanOf(const std::vector<std::string>& ids) {
    const std::size_t most = static_cast<std::size_t>(Keep().atOnce);
    FightPlan plan;
    for (std::size_t i = 0; i < ids.size(); ++i) if (i < most) plan.enemies.push_back(ids[i]); else plan.waves.push_back({{ids[i]}, static_cast<int>(most) - 1, 0});
    return plan;
}

// ---- 严景 --------------------------------------------------------------------------------------------------------------------------------------------

// The three of chapter 4 once more. thinks: in how many rooms of his first run he thinks of the orders at all; with every run a fifth of what is missing is gone. loses, again: how often he
// loses his first duel with 严景, and how much less with each that he has fought. The average loses as DESIGN.md 1.2 estimates it, the other two are guessed from what they lose to Higaki; how
// quickly somebody takes to the orders is a guess altogether.
struct Kind { const career4::Kind& same; float loses, again, thinks; };
inline constexpr Kind kCareful{career4::kCareful, 0.27f, 0.8f, 0.9f}, kAverage{career4::kAverage, 0.72f, 0.8f, 0.6f}, kWeakest{career4::kWeakest, 0.95f, 0.92f, 0.35f};
constexpr double kLongToWin = 230, kLongToLose = 125;                 // a person's seconds, DESIGN.md 1.2

using Duel = Fought (*)(RunDirector& director, const Profile& profile, const FighterDef& hero, BoonEffects& boons, const Kind& kind, int met, std::uint64_t seed);        // met: so often has he fought him before
inline Fought Estimated(RunDirector& director, const Profile&, const FighterDef&, BoonEffects&, const Kind& kind, int met, std::uint64_t seed) {
    Fought out; Rng rng(seed); float loses = kind.loses;
    for (int i = 0; i < met; ++i) loses *= kind.again;
    out.came = true; out.won = rng.Unit() >= loses; out.ticks = static_cast<Tick>((out.won ? kLongToWin : kLongToLose) / career::kHuman * 60);
    if (out.won) for (int phase = 0; phase < 4; ++phase) director.PassBossPhase(phase); else out.killer = Keep().bossId;
    return out;
}
// The real one, as in Career4.h: Arena with Step(command), Down(), Left() and Part(), Man(habits, seed), learned(kind, met). If the arena can be told who he is and how many orders are left it is.
template <class Arena, class Man, auto learned>
Fought Fight(RunDirector& director, const Profile& profile, const FighterDef& hero, BoonEffects& boons, const Kind& kind, int met, std::uint64_t seed) {
    Fought out; Rng rng(seed);
    const BossDef def = BossFor(profile, Five().genkei, "ch5");
    const std::uint64_t dice = rng.Next();
    Arena s = [&] { if constexpr (requires { Arena(dice, hero, def, true, 3); }) return Arena(dice, hero, def, true, profile.run.orders); else return Arena(dice, hero); }();
    boons.EnterRoom(s.world, s.player);
    Man man(learned(kind, met), rng.Next());
    const float before = s.Hero().health; out.came = true;
    while (!s.Down() && s.Hero().phase != Phase::Dead && !out.endless) {
        s.Step(man(s));
        if constexpr (requires { s.Part(); }) while (out.phase < s.Part()) director.PassBossPhase(out.phase++);
        out.endless = ++out.ticks > career::kEndless * 2;
    }
    out.won = s.Hero().phase != Phase::Dead && !out.endless; out.lost = before - s.Hero().health; out.bossLeft = s.Left(); out.given = s.world.OrdersGiven(s.player);
    if (!out.won) out.killer = Keep().bossId;
    return out;
}
// Who stands behind the last door. From the day on which it is himself, test_ch5_pacing.cpp asks for the bounds of DESIGN.md 1.5 that hang on him.
#ifdef HATA_GENKEI_HIMSELF
inline genkei::Habits LearnedGenkei(const Kind& kind, int met) {
    genkei::Habits h = genkei::Meeting(met + 1);                      // what somebody understands after so many meetings is with his other programs; the eyes are this player's
    const career::Level& level = kind.same.same.level; float overlooks = level.overlooks;
    for (int i = 0; i < met; ++i) overlooks *= 0.8f;
    h.eyes = {level.name, level.fastest, level.slowest, overlooks, std::max(3, 6 - met)};
    return h;
}
inline constexpr Duel kGenkei = &Fight<genkei::Tower, genkei::General, &LearnedGenkei>;
#else
inline constexpr Duel kGenkei = &Estimated;
#endif
inline constexpr bool kGenkeiIsReal = kGenkei != &Estimated;

// ---- One player, until the last stroke ------------------------------------------------------------------------------------------------------------------------

// A person's time from that of the program: DESIGN.md 1.2 has the numbers. Of the 960 seconds that are told once, the ending among them, those outside the fourteen rooms.
constexpr double kStoryOnce = 960, kStoryLeft = kStoryOnce - 14 * career::kNewRoom;

struct Visit {
    std::string room, risk; RoomKind kind = RoomKind::Combat; int depth = 0, group = -1; std::vector<std::string> enemies;
    bool veteran = false, first = false, known = false;               // first: he has never been in this room; known: he has fought this group in this room
    float health = 0, full = 0; int orders = 0, men = 0;              // when he came in, and the most health he can have
    Fought fight;
};
struct RunLog { std::vector<Visit> visits; std::vector<std::string> boons; bool cleared = false; std::string killer; int depth = 0; double seconds = 0, fighting = 0; float help = 0; int store = 0; };       // store: the depth at which he sat with the wounded, 0 = nowhere

inline std::string GroupName(const RoomDef& room, int group) {
    const int own = static_cast<int>(room.groups.size());
    return group < 0 ? room.id.substr(9) : group < own ? room.id.substr(9) + " " + std::to_string(group + 1) : "deck " + std::to_string(group - own + 1);
}

enum class Baton5 : std::uint8_t { AsHeThinks, Never, Always };       // whether he gives orders
class Career {
public:
    Career(const Kind& kind, std::uint64_t seed, const RunContent& content = Five().content) : profile(Taisho(seed % 4 != 0)), kind_(kind), content_(content), rng_(seed) {}
    Profile profile;
    Duel duel = kGenkei;
    Baton5 baton = Baton5::AsHeThinks;
    ch4::BannerHabit cloth;                                           // what he does with his banner
    career4::Wish<BoonDef> wants;                                     // as in Career4.h
    career4::Wish<RoomChoice> goes;
    bool unhurt = false;                                              // he comes into every room with all his health: how the orders were measured before the chapter could be played
    int Runs() const { return past_.runs; }
    void Knows(const std::string& enemy) { ++past_.fought[enemy]; }

    RunLog PlayRun() {
        RunLog log; RunDirector director(content_, profile);
        const float health = HeroIn(content_, "ch5", Rank::Taisho).maxHealth;
        log.help = HelpingHand(content_, profile, "ch5");
        const float full = health + log.help;
        FighterDef body = HeroIn(content_, "ch5", Rank::Taisho); body.maxHealth = full;
        director.SetBaseHealth(health, log.help);
        CHECK(director.Begin("ch5", rng_.Next()).ok);
        if (const auto start = director.StartOffers(); !start.empty()) CHECK(director.TakeStart(Best(start).id).ok);
        log.seconds += past_.runs ? career::kAtTheFerry : 0;
        const moon::Fencer hands = career4::Practised(kind_.same.same.hands, past_.runs);
        const float thinks = baton == Baton5::Never ? 0.0f : baton == Baton5::Always ? 1.0f : 1.0f - (1.0f - kind_.thinks) * std::pow(0.8f, static_cast<float>(past_.runs));
        for (;;) {
            const std::vector<RoomChoice> doors = director.Doors(); CHECK(!doors.empty()); if (doors.empty()) return log;
            const RoomChoice door = Choose(doors, full); CHECK(director.Enter(door.roomId).ok);
            const RoomDef& room = RoomIn(content_, 4, door.roomId);
            Visit visit;
            visit.room = room.id; visit.kind = room.kind; visit.risk = profile.run.risk; visit.depth = profile.run.depth; visit.group = director.Group(); visit.first = rooms_.insert(room.id).second;
            const FighterDef hero = director.ApplyBoons(body);
            if (unhurt) profile.run.health = hero.maxHealth;
            visit.health = profile.run.health; visit.full = hero.maxHealth; visit.orders = profile.run.orders; visit.men = static_cast<int>(profile.roster.size());
            BoonEffects boons(content_, profile.run);
            const bool gives = rng_.Unit() < thinks;
            if (room.kind == RoomKind::Rest) log.store = profile.run.depth;
            if (room.kind == RoomKind::Boss) visit.fight = duel(director, profile, hero, boons, kind_, past_.bossTries++, rng_.Next());
            else {
                const FightPlan plan = director.Plan();
                visit.enemies = plan.enemies; visit.veteran = plan.veteran >= 0;
                for (const WaveDef& wave : plan.waves) visit.enemies.insert(visit.enemies.end(), wave.enemies.begin(), wave.enemies.end());
                if (plan.enemies.empty()) visit.fight.won = true;
                else {
                    std::string same = room.id;                       // by who is in it: the deck may have a group that some room has as well
                    std::vector<std::string> sorted = director.Spawns(); std::sort(sorted.begin(), sorted.end());
                    for (const std::string& id : sorted) same += " " + id;
                    visit.known = !groups_.insert(same).second;
                    WholeMan man = TheWholeMan(kind_.same, hands, past_, rng_.Next(), profile.run.boons, &boons, cloth);
                    const std::uint64_t dice = rng_.Next();
                    if (gives) { Commander<WholeMan> general(std::move(man), {}, Keep().roomsBeforeBoss - profile.run.depth); visit.fight = FightRoom(PlaceOf(room.id), plan, hero, &boons, &director, general, dice); }
                    else visit.fight = FightRoom(PlaceOf(room.id), plan, hero, &boons, &director, man, dice);
                    const std::set<std::string> kinds(visit.enemies.begin(), visit.enemies.end());
                    for (const std::string& id : kinds) ++past_.fought[id];
                }
            }
            const Fought& fight = visit.fight;
            const double seconds = static_cast<double>(fight.ticks) / 60.0;
            log.seconds += seconds * career::kHuman + career::kLoading + (room.kind == RoomKind::Rest ? career::kAtTheFire : room.kind == RoomKind::Shop ? career::kInTheShop : career::kAroundRoom) + (visit.first ? career::kNewRoom : 0);
            log.fighting += seconds; log.visits.push_back(visit);
            if (!fight.won || room.kind == RoomKind::Boss) {
                log.cleared = fight.won; log.depth = profile.run.depth; log.boons = profile.run.boons; log.killer = fight.killer;
                if (fight.won) { director.DefeatBoss(); log.seconds += kStoryLeft; } else director.Die(fight.killer);
                ++past_.runs;
                return log;
            }
            if (fight.came) profile.run.health = std::min(profile.run.health + director.FightWon(), director.ApplyBoons(body).maxHealth);
            std::vector<BoonDef> offers = director.Offers(); std::erase_if(offers, [&](const BoonDef& b) { return director.Price(b) > profile.run.coins; });
            if (!offers.empty()) CHECK(director.Take(Best(offers).id).ok);
        }
    }

private:
    // Whoever is hurt goes to the fire if there is one, and keeps out of the way of an elite and of a door that warns him. Otherwise any door. As in chapter 4.
    const RoomChoice& Choose(const std::vector<RoomChoice>& doors, float full) {
        if (goes) if (const RoomChoice* own = goes(doors, profile, rng_)) return *own;
        const float share = profile.run.health / full; std::vector<const RoomChoice*> open;
        for (const RoomChoice& door : doors) if (door.kind == RoomKind::Rest && share < 0.6f) return door;
        for (const RoomChoice& door : doors) if (share >= 0.5f || (door.kind != RoomKind::Elite && door.risk.empty())) open.push_back(&door);
        if (open.empty()) for (const RoomChoice& door : doors) open.push_back(&door);
        return *open[rng_.Below(static_cast<std::uint32_t>(open.size()))];
    }
    // What test_combat_boon_worth_ch3.cpp found to be worth most, for whoever looks for it. Those of the taisho nobody has measured yet: they are taken like any other.
    const BoonDef& Best(const std::vector<BoonDef>& offers) {
        if (wants) if (const BoonDef* own = wants(offers, profile, rng_)) return *own;
        static const std::vector<std::string> order{"boon_jizo_bib", "boon_moon_debt", "boon_afterimage", "boon_grudge_mark", "boon_moon_pair", "boon_ferry_coin", "boon_blood_rush", "boon_sheath_breath", "boon_borrowed_breath", "boon_corpse_fire", "boon_last_ember"};
        if (rng_.Unit() < kind_.same.same.level.judges) for (const std::string& id : order) for (const BoonDef& b : offers) if (b.id == id) return b;
        return offers[rng_.Below(static_cast<std::uint32_t>(offers.size()))];
    }
    const Kind& kind_; const RunContent& content_; Rng rng_; Past past_; std::set<std::string> rooms_, groups_;
};

}  // namespace career5
