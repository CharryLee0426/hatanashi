#pragma once
// Plays the whole of chapter 4 without the engine, as Chapter2.h has it for chapter 2: ferry, the choice before the first door, ten rooms, the cart, the fire, the
// three goals, Higaki, death and the next run, until the chapter is cleared. The player is the one of chapter 3 (career3::Person), whose hands shake and who now and
// then has the wrong idea, with a banner in the other hand. How often he errs, what he does at the ferry, and how a person's time follows from a program's are assumptions and
// stand here as numbers. A program is not a player: this compares rooms, groups and choices with each other and shows where runs end; how hard the chapter is for
// a person, and how it feels, it cannot tell.
//
// What is real here and what is not yet:
//   the monk and the drummer   think with their own brains.
//   the rooms                  are circles of the size that DESIGN.md 5.3 gives, with the marks of PlaceFor, until SourceArt/rooms/<id>.json is there; then that one is read.
//   Higaki                     is a coin with the numbers of DESIGN.md 1.2 (Estimated) until BotsHigaki.h is there; then he fights himself, and nothing is to be changed here.
#include "BotsBanner.h"
#include "Career3.h"
#include <set>
#if __has_include("BotsHigaki.h")
#include "BotsHigaki.h"
#define HATA_HIGAKI_HIMSELF 1
#endif

namespace career4 {
using namespace room;
using career::Has;
using career::Past;
using ch4::BannerHabit;
using ch4::Bearer;
using ch4::Field;
using ch4::PlaceFor;
using ch4::WithBanner;
using ch2::StepRoom;

inline const RunContent& All() { return Four().content; }
inline const ChapterDef& Red() { return All().chapters.at(3); }
inline double Share(double part, double whole) { return whole > 0 ? 100.0 * part / whole : 0.0; }
// The standard error, in points, of a share that is really `at` percent and was counted over `whole` cases.
inline double ErrorAt(double at, double whole) { return whole > 0 ? 100.0 * std::sqrt(std::max(at * (100.0 - at) / 10000.0, 0.25 / whole) / whole) : 100.0; }

// ---- The rooms ------------------------------------------------------------------------------------------------------------------------------------

inline career::Place Drawn(const std::string& id) {
    static const std::map<std::string, float> across = {{"marching_camp", 20}, {"red_ridge", 22}, {"fallen_camp", 22}, {"name_tent", 16}, {"horse_fence", 22}, {"dyke", 18}, {"night_meeting", 20}, {"bamboo_line", 22},
        {"empty_village", 20}, {"burnt_granary", 20}, {"red_camp", 22}, {"red_guard", 24}, {"ferry", 22}, {"sutler", 14}, {"field_kitchen", 14}, {"flag_field", 24}};
    career::Place place = PlaceFor(id);
    const auto found = across.find(id.substr(9));
    CHECK(found != across.end());
    const float size = found == across.end() ? 1.0f : found->second * 0.5f / place.edge;
    place.edge *= size;
    place.start = place.start * size;
    for (Vec2& at : place.spawns) at = at * size;
    for (career::Stone& stone : place.covers) stone.at = stone.at * size;
    for (PointDef& p : place.points) p.at = p.at * size;
    return place;
}
inline const career::Place& PlaceOf(const std::string& id) {
    static std::map<std::string, career::Place> all;
    if (const auto known = all.find(id); known != all.end()) return known->second;
    const std::filesystem::path file = career::RoomFolder() / (id + ".json");
    return all[id] = std::filesystem::exists(file) ? career::Read(Parse(career::TextOf(file))) : Drawn(id);
}

// ---- The player -------------------------------------------------------------------------------------------------------------------------------------

// What he does when somebody has to stay behind. says: so many ticks after he has been asked he goes to the boat and says it, -1 = never. boards: he goes himself as
// soon as so many are on board, 99 = never; below: or as soon as he has less than this share of his health.
struct AtFerry { Tick says = 120; int boards = 99; float below = 0.0f; };

// The three of chapter 3, a year later: the same eyes, hands and mistakes. sees is here how often he understands at once what a small red banner on the ground or a
// banner of his own is for; every time he has been there halves what is missing. loses, forgets: how often he loses the first duel with Higaki, and how much less with each that he has fought.
// The average loses as DESIGN.md 1.2 estimates it; the other two are guessed, the careful one from what he loses to Gensai and to the twins.
struct Kind { const career3::Kind& same; float loses, again; AtFerry ferry; };
inline constexpr Kind kCareful{career3::kCareful, 0.25f, 0.8f, {90, 99, 0.15f}}, kAverage{career3::kAverage, 0.70f, 0.8f, {150, 99, 0.25f}}, kWeakest{career3::kWeakest, 0.95f, 0.92f, {300, 99, 0.35f}};
using career3::Practice;
using career3::Practised;

// What the room wants of him beside the fight, as he sees it on the screen.
struct Goal { EncounterKind kind = EncounterKind::None; bool running = false; Vec2 at; float radius = 0; };

// His sword hand, and what he knows. The other hand has the banner: WithBanner, BotsBanner.h. Against everybody he has met before he is the man of chapter 3, to the tick:
// a chapter must not look harder than the one before because somebody else has played it. SameManAsBefore in test_ch4_pacing.cpp holds the two together.
class Retainer : public career3::Person {
public:
    Retainer(const Kind& kind, const moon::Fencer& hands, const Past& past, std::uint64_t seed, const std::vector<std::string>& boons, const BoonEffects* effects, bool sees = true, const Goal* goal = nullptr)
        : Person(kind.same, hands, past, seed, boons, effects), wrong_(kind.same.level.wrong), past_(past), mind_(seed ^ 0xb5297a4du), parries_(hands.parries), shake_(hands.shake), goal_(goal), sees_(sees), hedges_(Has(boons, "boon_banner_hedge")) {}

    Command operator()(Sim& s) {
        if (s.world.Now() >= thinks_) { thinks_ = s.world.Now() + 240; aside_ = Errs("enemy_monk"); front_ = Errs("enemy_drummer"); }
        const Command c = Person::operator()(s);
        if (!sees_ || !goal_ || !goal_->running || goal_->kind != EncounterKind::Seize || c.kind != CommandKind::Move) return c;
        // The small banner is won by whoever stands there unhurt: he lets them come to him, and fights without leaving it.
        const Vec2 home = goal_->at - s.Hero().position;
        const float far = goal_->radius * 0.6f;
        if (Length(home) > far) return Run(home);
        return Dot(c.direction, home) < 0 && Length(home) > far * 0.7f ? Command{} : c;
    }

protected:
    // A sweep goes all the way round. The right answers are the guard at the right moment, and a step inside it; the wrong one is the step aside that has always helped.
    bool Defend(const Sim& s, const Fighter& threat, int eta, Command& out) const override {
        const Telegraph kind = MoveOf(threat)->telegraph;
        // With 旗下枪列 he meets everything that the spear stops with the spear, as long as the circle helps him: as in BoonsCh4.h.
        if (const Fighter& me = s.Hero(); hedges_ && (kind == Telegraph::Normal || kind == Telegraph::Heavy) && s.world.InBanner(s.player) && (me.phase == Phase::Brace || eta >= 10)) {
            const Vec2 to = threat.position - me.position;
            const bool set = me.phase == Phase::Brace && Dot(me.facing, Normalized(to)) > 0.75f;
            if (me.phase != Phase::Brace || set || eta >= 4) { out = set ? Command{} : Command{CommandKind::Brace, to, {}}; return eta <= 24; }
        }
        if (kind != Telegraph::Undodgeable) return Person::Defend(s, threat, eta, out);
        const Vec2 from = s.Hero().position - threat.position;
        if (aside_) { out = ::room::Dodge(Side(Normalized(from))); return eta <= 5 + eyes_.Early(threat); }
        Answer& answer = answers_[threat.id];
        if (answer.swing != threat.action.swing) answer = {threat.action.swing, dice_.Unit() < parries_, (dice_.Unit() + dice_.Unit() + dice_.Unit() + dice_.Unit() - 2.0f) * 1.732f * shake_};
        out = Guard(DefenceAim(s.world, s.player, from * -1.0f, false));
        return static_cast<float>(eta) <= (answer.parries ? static_cast<float>(s.Hero().def.parryWindow) * 0.5f + 1.0f + answer.shake : 14.0f);
    }
    // The drum first: it makes everybody else quicker. Whoever does not know that cuts his way through those who stand before it.
    float Bias(const Sim& s, const Fighter& f) const override { return f.def.id == "enemy_drummer" ? (front_ ? 6.0f : -6.0f) : Person::Bias(s, f); }

private:
    struct Answer { int swing = -1; bool parries = false; float shake = 0; };
    bool Errs(const std::string& who) { const auto known = past_.fought.find(who); return mind_.Unit() < std::min(0.95f, wrong_ * Practice(past_.runs) * (known == past_.fought.end() ? career::kNewToHim : 1.0f)); }
    float wrong_;
    const Past& past_;
    Rng mind_;
    mutable Rng dice_{mind_.Next()};
    float parries_, shake_;
    const Goal* goal_;
    bool sees_, hedges_ = false, aside_ = false, front_ = false;
    Tick thinks_ = 0;
    mutable std::map<FighterId, Answer> answers_;
};

// Where a banner is to be held he plants it for a single man as well.
inline BannerHabit HabitIn(const RoomDef& room, bool sees) { BannerHabit habit; if (sees && room.encounter.kind == EncounterKind::HoldBanner) habit.from = 1; return habit; }

// ---- A fight -----------------------------------------------------------------------------------------------------------------------------------------

struct Fought : career::Fought {
    int boarded = 0, fallen = 0;                                      // the ferry: people on board, and how many of the two who stay behind were struck down
    bool ordered = false, left = false;                               // he has said it himself; he has gone on board before the end
    std::map<std::string, float> hurt;                                // health lost to each kind
};

// Who plays whom. Empty = everybody himself. With a swordsman for the monk and a spear for the drummer the chapter shows what its order of rooms and its deck are worth by
// themselves, with people who have a mind and are known to be fair.
using Cast = std::map<std::string, std::string>;
inline const Cast& Known() { static const Cast cast{{"enemy_monk", "enemy_duelist"}, {"enemy_drummer", "enemy_spear_wall"}}; return cast; }

// What GetsLoose does not see: he walks up to a cart, waits, and walks up to it again, and the last of them stands behind it and does not come: a drummer never does. After a
// quarter of a minute in which nobody has lost anything a person goes round, all the way to the man. Not in the fight with Higaki: if he stands still there, it is he who has to be mended.
class GoesRound {
public:
    Command operator()(const Sim& s, Command c) {
        const Tick now = s.world.Now();
        float sum = 0;
        for (const Fighter& f : s.world.Fighters()) sum += f.health;
        if (sum != whole_) { whole_ = sum; since_ = now; }
        if (now - since_ < 900 || c.kind != CommandKind::Move) return c;
        const Vec2 at = s.Hero().position;
        const Fighter* foe = Nearest(s, [](const Fighter& f) { return !f.out && !f.unseen; });
        if (!foe || (Length(foe->position - at) < kReaches && Clear(s, at, foe->position))) return c;                       // from there on his hands know what to do
        if (now >= looks_ || Length(to_ - at) < 0.2f) { looks_ = now + 15; to_ = Next(s, at, foe->position); }
        return Run(to_ - at);
    }
    // The first bit of the shortest way round everything that stands in the room to a place from which a blade reaches `there`; `there` itself when no way leads to one.
    static Vec2 Next(const Sim& s, Vec2 from, Vec2 there) {
        constexpr float kCell = 0.25f;
        const int half = static_cast<int>(s.edge / kCell) + 1, wide = 2 * half + 1;
        const auto line = [&](float at) { return std::clamp(static_cast<int>(std::lround(at / kCell)) + half, 0, wide - 1); };
        const auto middle = [&](int i) { return Vec2{static_cast<float>(i % wide - half) * kCell, static_cast<float>(i / wide - half) * kCell}; };
        const int mine = line(from.y) * wide + line(from.x);
        std::vector<int> back(static_cast<std::size_t>(wide * wide), -1), edge;                                          // back: the cell that is one nearer to him
        for (int i = 0; i < wide * wide; ++i) if (const Vec2 at = middle(i); Length(at - there) < kReaches - 0.1f && Fits(s, at) && Clear(s, at, there)) { back[static_cast<std::size_t>(i)] = i; edge.push_back(i); }
        for (std::size_t i = 0; i < edge.size() && back[static_cast<std::size_t>(mine)] < 0; ++i) {
            const int x = edge[i] % wide, y = edge[i] / wide;
            for (const auto& [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}, std::pair{1, 1}, std::pair{1, -1}, std::pair{-1, 1}, std::pair{-1, -1}}) {
                if (x + dx < 0 || y + dy < 0 || x + dx >= wide || y + dy >= wide) continue;
                const int next = (y + dy) * wide + x + dx;
                if (back[static_cast<std::size_t>(next)] >= 0 || (next != mine && !Fits(s, middle(next)))) continue;
                back[static_cast<std::size_t>(next)] = edge[i];
                edge.push_back(next);
            }
        }
        int way = mine;
        if (back[static_cast<std::size_t>(mine)] < 0) {                                                                  // squeezed in between a stone and the wall: first out of there
            for (const int i : edge) if (way == mine || Length(middle(i) - from) < Length(middle(way) - from)) way = i;
        } else for (int i = 0; i < 3; ++i) way = back[static_cast<std::size_t>(way)];
        return way == mine ? there : middle(way);
    }

private:
    static constexpr float kReaches = 1.9f;                           // of a blade: he need not touch him
    static bool Fits(const Sim& s, Vec2 at) {
        const float mine = s.Hero().def.radius;
        return Length(at) <= s.edge - mine && std::none_of(s.posts.begin(), s.posts.end(), [&](const Post& post) { return Length(at - post.at) < post.radius + mine; });
    }
    static bool Clear(const Sim& s, Vec2 from, Vec2 to) {
        return std::none_of(s.posts.begin(), s.posts.end(), [&](const Post& post) { return Length(built::NearestOn(from, to, post.at) - post.at) < post.radius; });
    }
    float whole_ = -1;
    Tick since_ = 0, looks_ = 0;
    Vec2 to_;
};

// goal: is kept up to date for whoever holds it, the hands.
template <class Hands>
Fought FightRoom(const career::Place& place, const RoomDef* room, const FightPlan& plan, const std::vector<std::string>& group, const FighterDef& hero, BoonEffects* boons, Hands& hands, std::uint64_t seed, const AtFerry& ferry = {}, Goal* goal = nullptr, const Cast& cast = {}) {
    Fought out;
    const auto body = [&](const std::string& id) -> const std::string& { const auto other = cast.find(id); return other == cast.end() ? id : other->second; };
    if (plan.enemies.empty()) { out.won = true; return out; }
    Rng rng(seed);
    Field s(place, rng.Next(), hero, AttackersAllowed(CombatWorld(), plan.extraAttackers));
    EncounterDirector encounter;
    if (room) encounter.Start(room->encounter, place.points, group, Four().content.threatCosts, rng.Next());
    const bool asked = encounter.State().running;
    const EncounterKind kind = asked ? room->encounter.kind : EncounterKind::None;
    if (!asked || !ReplacesPlan(kind)) for (std::size_t i = 0; i < plan.enemies.size(); ++i) {
        s.Enter(body(plan.enemies[i]), false, asked ? &encounter : nullptr);
        if (static_cast<int>(i) != plan.veteran) continue;
        Fighter& f = *s.world.FindMutable(s.enemies.back().id);
        f.def.maxHealth *= plan.veteranHealth; f.def.maxPosture *= plan.veteranPosture; f.health = f.def.maxHealth;
    }
    if (boons) boons->EnterRoom(s.world, s.player);
    const auto mark = [&](std::string_view id) { for (const PointDef& p : place.points) if (p.id == id) return p.at; return Vec2{}; };
    const Vec2 boat = mark("boat");
    const float before = s.Hero().health;
    std::string lastBlow = plan.enemies.front();
    std::size_t wave = 0;
    Tick quiet = 0, askedFor = 0;
    career::GetsLoose loose;
    GoesRound round;
    while (s.Hero().phase != Phase::Dead) {
        const bool over = !encounter.State().running;
        if ((over || !ReplacesPlan(kind)) && wave < plan.waves.size() && Living(s) <= plan.waves[wave].whenLeft && ++quiet > plan.waves[wave].after) { for (const std::string& id : plan.waves[wave].enemies) s.Enter(body(id), true, over ? nullptr : &encounter); ++wave; quiet = 0; }
        if (over && (out.left || (wave == plan.waves.size() && s.Standing() == 0))) break;
        s.tokens.SetCapacity(AttackersAllowed(s.world, plan.extraAttackers));
        const EncounterState& state = encounter.State();
        if (goal) *goal = {kind, !over, kind == EncounterKind::Seize ? mark("banner") : boat, asked ? room->encounter.radius : 0.0f};
        Command c = round(s, loose(s, hands(s)));
        // The key at the boat works within two and a half metres of it (ARCHITECTURE.md 13.3): he has to go there first, and goes on defending himself on the way.
        askedFor += state.asks;
        const bool says = state.asks && ferry.says >= 0 && askedFor > ferry.says;
        const bool boards = state.mayLeave && (state.reached >= ferry.boards || s.Hero().health < ferry.below * hero.maxHealth);
        if (says || boards) {
            if (Length(boat - s.Hero().position) <= 2.4f) { if (says) { encounter.Order(); out.ordered = true; } else { encounter.Leave(); out.left = true; } }
            else if (c.kind == CommandKind::Move || c.kind == CommandKind::Attack) c = Run(boat - s.Hero().position);
        }
        StepRoom(s, c);
        out.came = out.came || Living(s) > 0;
        for (const CombatEvent& e : s.world.Events()) {
            if (e.target != s.player || e.damage <= 0 || e.attacker == kNoFighter || e.attacker == s.player) continue;
            lastBlow = s.world.Find(e.attacker)->def.id;
            out.hurt[lastBlow] += e.damage;
        }
        int toCome = 0;
        for (std::size_t i = wave; i < plan.waves.size(); ++i) toCome += static_cast<int>(plan.waves[i].enemies.size());
        if (asked) for (const EncounterEvent& e : encounter.Step(s.world, s.player, toCome)) {
            if (e.kind == EncounterEvent::Kind::Wave) for (const std::string& id : e.enemies) s.Enter(body(id), true);
            if (e.kind == EncounterEvent::Kind::Comes) encounter.Joined(s.world, s.Join(e.enemies.at(0), place.points.at(static_cast<std::size_t>(e.point)).at, e.side), e.point);
            if (e.kind == EncounterEvent::Kind::Seized && e.who != kNoFighter) CHECK(s.world.SitDown(e.who));
            out.boarded += e.kind == EncounterEvent::Kind::Boarded;
            if (e.kind == EncounterEvent::Kind::Done) out.well = e.well;
        }
        if (++out.ticks > career::kEndless) { out.endless = true; break; }
    }
    for (const Fighter& f : s.world.Fighters()) out.fallen += f.team == Team::Player && f.id != s.player && !InFight(f);
    out.won = s.Hero().phase != Phase::Dead && !out.endless;
    out.lost = before - s.Hero().health;
    if (!out.won) out.killer = lastBlow;
    return out;
}

// ---- Higaki -------------------------------------------------------------------------------------------------------------------------------------------

constexpr double kLongToWin = 180, kLongToLose = 100;                 // a person's seconds, DESIGN.md 1.2
using Duel = Fought (*)(RunDirector& director, const FighterDef& hero, BoonEffects& boons, const Kind& kind, int met, std::uint64_t seed);        // met: so often has he fought him before

inline Fought Estimated(RunDirector& director, const FighterDef&, BoonEffects&, const Kind& kind, int met, std::uint64_t seed) {
    Fought out;
    float loses = kind.loses;
    for (int i = 0; i < met; ++i) loses *= kind.again;
    Rng rng(seed);
    out.came = true;
    out.won = rng.Unit() >= loses;
    out.ticks = static_cast<int>((out.won ? kLongToWin : kLongToLose) / career::kHuman * 60);
    if (out.won) for (int phase = 0; phase < 3; ++phase) director.PassBossPhase(phase);
    else out.killer = Red().bossId;
    return out;
}
// The real one: Arena(seed, hero) with Step(command), Down() and Left(), and Stage() if it counts his phases, as twins::Court has them; Man(habits, seed), a program that is
// called with the arena; learned(kind, met): the habits of somebody who has met him so often, from "first meeting" (DESIGN.md 4.5) on.
template <class Arena, class Man, auto learned>
Fought Fight(RunDirector& director, const FighterDef& hero, BoonEffects& boons, const Kind& kind, int met, std::uint64_t seed) {
    Fought out;
    Rng rng(seed);
    Arena s(rng.Next(), hero);
    boons.EnterRoom(s.world, s.player);
    Man man(learned(kind, met), rng.Next());
    const float before = s.Hero().health;
    out.came = true;
    while (!s.Down() && s.Hero().phase != Phase::Dead && !out.endless) {
        s.Step(man(s));
        if constexpr (requires { s.Stage(); }) while (out.phase < s.Stage()) director.PassBossPhase(out.phase++);
        out.endless = ++out.ticks > career::kEndless * 2;
    }
    out.won = s.Hero().phase != Phase::Dead && !out.endless;
    out.lost = before - s.Hero().health;
    out.bossLeft = s.Left();
    if (!out.won) out.killer = Red().bossId;
    return out;
}
// Higaki himself, as soon as his mind and the programs that fight him are in the tree (feat/ch4-higaki); a coin until then. From that day on test_ch4_pacing.cpp demands the
// bounds of DESIGN.md 1.5 and test_ch4_groups.cpp allows no wall. Till then test_ch4_pacing.cpp plays the template with the twins, so that it is tested.
#ifdef HATA_HIGAKI_HIMSELF
inline higaki::Habits LearnedHigaki(const Kind& kind, int met) {
    higaki::Habits h = higaki::Meeting(met + 1);                      // what somebody understands after so many meetings is with his other programs; the eyes are this player's
    const career::Level& level = kind.same.level;
    float overlooks = level.overlooks;
    for (int i = 0; i < met; ++i) overlooks *= 0.8f;
    h.eyes = {level.name, level.fastest, level.slowest, overlooks, std::max(3, 6 - met)};
    return h;
}
inline constexpr Duel kHigaki = &Fight<higaki::Meadow, higaki::Soldier, &LearnedHigaki>;
#else
inline constexpr Duel kHigaki = &Estimated;
#endif
inline constexpr bool kHigakiIsReal = kHigaki != &Estimated;

// ---- One player, until he has cleared the chapter --------------------------------------------------------------------------------------------------------

// A person's time from that of the program: DESIGN.md 1.2 has the numbers. Of the 600 seconds that are told once, those outside the sixteen rooms.
constexpr double kStoryLeft = 600 - 16 * career::kNewRoom;

struct Visit {
    std::string room, risk;
    RoomKind kind = RoomKind::Combat;
    int depth = 0, group = -1;
    std::vector<std::string> enemies;
    bool veteran = false, first = false, known = false;               // first: he has never been in this room; known: he has fought this group in this room
    float health = 0, full = 0;                                       // when he came in, and the most he can have
    Fought fight;
};
struct RunLog { std::vector<Visit> visits; std::vector<std::string> boons; bool cleared = false; std::string killer; int depth = 0; double seconds = 0, fighting = 0; float help = 0; int kitchen = 0; };       // kitchen: the depth at which he sat at the fire, 0 = nowhere

inline std::string GroupName(const RoomDef& room, int group) {
    const int own = static_cast<int>(room.groups.size());
    return group < 0 ? room.id.substr(9) : group < own ? room.id.substr(9) + " " + std::to_string(group + 1) : "deck " + std::to_string(group - own + 1);
}

template <class Thing> using Wish = std::function<const Thing*(const std::vector<Thing>& all, const Profile& profile, Rng& dice)>;
class Career {
public:
    Career(const Kind& kind, std::uint64_t seed, const RunContent& content = All()) : profile(Hatamoto()), ferry(kind.ferry), kind_(kind), content_(content), rng_(seed) {}
    Profile profile;
    Duel duel = kHigaki;
    AtFerry ferry;
    Cast cast;
    BannerHabit cloth;                                                // what he does with his banner; the camp asks for it, and there everybody plants it
    Wish<BoonDef> wants;                                              // what he takes, of what he is offered or can pay for, and through which door he goes; nothing or nullptr = as he always does
    Wish<RoomChoice> goes;
    int Runs() const { return past_.runs; }

    RunLog PlayRun() {
        RunLog log;
        RunDirector director(content_, profile);
        const float health = Kit(Rank::Hatamoto).maxHealth;
        log.help = HelpingHand(content_, profile, "ch4");
        const float full = health + log.help;
        const FighterDef body = Bearer(full);
        director.SetBaseHealth(health, log.help);
        CHECK(director.Begin("ch4", rng_.Next()).ok);
        if (const auto start = director.StartOffers(); !start.empty()) CHECK(director.TakeStart(Best(start).id).ok);
        log.seconds += past_.runs ? career::kAtTheFerry : 0;
        const moon::Fencer hands = Practised(kind_.same.hands, past_.runs);
        for (;;) {
            const std::vector<RoomChoice> doors = director.Doors();
            CHECK(!doors.empty());
            if (doors.empty()) return log;
            const RoomChoice door = Choose(doors, full);
            CHECK(director.Enter(door.roomId).ok);
            const RoomDef& room = RoomIn(content_, 3, door.roomId);
            Visit visit;
            visit.room = room.id; visit.kind = room.kind; visit.risk = profile.run.risk; visit.depth = profile.run.depth; visit.group = director.Group();
            visit.first = rooms_.insert(room.id).second;
            const FighterDef hero = director.ApplyBoons(body);
            visit.health = profile.run.health; visit.full = hero.maxHealth;
            BoonEffects boons(content_, profile.run);
            const bool sees = rng_.Unit() < 1.0f - (1.0f - kind_.same.sees) * std::pow(0.5f, static_cast<float>(been_[room.id]));
            ++been_[room.id];
            if (room.kind == RoomKind::Rest) log.kitchen = profile.run.depth;
            if (room.kind == RoomKind::Boss) visit.fight = duel(director, hero, boons, kind_, past_.bossTries++, rng_.Next());
            else {
                const FightPlan plan = director.Plan();
                visit.enemies = plan.enemies; visit.veteran = plan.veteran >= 0;
                for (const WaveDef& wave : plan.waves) visit.enemies.insert(visit.enemies.end(), wave.enemies.begin(), wave.enemies.end());
                if (plan.enemies.empty()) visit.fight.won = true;
                else {
                    std::string same = room.id;                       // by who is in it: the deck may have a group that some room has as well
                    std::vector<std::string> sorted = director.Spawns();
                    std::sort(sorted.begin(), sorted.end());
                    for (const std::string& id : sorted) same += " " + id;
                    visit.known = !groups_.insert(same).second;
                    Goal goal;
                    WithBanner person(Retainer(kind_, hands, past_, rng_.Next(), profile.run.boons, &boons, sees, &goal), HabitOf(room, sees));
                    visit.fight = FightRoom(PlaceOf(room.id), &room, plan, director.Spawns(), hero, &boons, person, rng_.Next(), ferry, &goal, cast);
                    std::set<std::string> kinds;
                    for (const std::string& id : visit.enemies) { const auto other = cast.find(id); kinds.insert(other == cast.end() ? id : other->second); }
                    for (const std::string& id : kinds) ++past_.fought[id];
                }
            }
            const Fought& fight = visit.fight;
            log.seconds += fight.ticks / 60.0 * career::kHuman + career::kLoading + (room.kind == RoomKind::Rest ? career::kAtTheFire : room.kind == RoomKind::Shop ? career::kInTheShop : career::kAroundRoom) + (visit.first ? career::kNewRoom : 0);
            log.fighting += fight.ticks / 60.0;
            log.visits.push_back(visit);
            if (!fight.won || room.kind == RoomKind::Boss) {
                log.cleared = fight.won; log.depth = profile.run.depth; log.boons = profile.run.boons; log.killer = fight.killer;
                if (fight.won) { director.DefeatBoss(); log.seconds += kStoryLeft; } else director.Die(fight.killer);
                ++past_.runs;
                return log;
            }
            if (fight.came) {
                if (room.encounter.kind != EncounterKind::None) director.EncounterDone(fight.well);
                profile.run.health = std::min(profile.run.health + director.FightWon(), director.ApplyBoons(body).maxHealth);
            }
            std::vector<BoonDef> offers = director.Offers();
            std::erase_if(offers, [&](const BoonDef& b) { return director.Price(b) > profile.run.coins; });
            if (!offers.empty()) CHECK(director.Take(Best(offers).id).ok);
        }
    }

private:
    BannerHabit HabitOf(const RoomDef& room, bool sees) const { const BannerHabit asked = HabitIn(room, sees); if (asked.from == 1) return asked; BannerHabit own = cloth; own.from = asked.from; return own; }
    // Whoever is hurt goes to the fire if there is one, and keeps out of the way of an elite and of a door that warns him. Otherwise any door.
    const RoomChoice& Choose(const std::vector<RoomChoice>& doors, float full) {
        if (goes) if (const RoomChoice* own = goes(doors, profile, rng_)) return *own;
        const float share = profile.run.health / full;
        std::vector<const RoomChoice*> open;
        for (const RoomChoice& door : doors) if (door.kind == RoomKind::Rest && share < 0.6f) return door;
        for (const RoomChoice& door : doors) if (share >= 0.5f || (door.kind != RoomKind::Elite && door.risk.empty())) open.push_back(&door);
        if (open.empty()) for (const RoomChoice& door : doors) open.push_back(&door);
        return *open[rng_.Below(static_cast<std::uint32_t>(open.size()))];
    }
    // What test_combat_boon_worth_ch3.cpp found to be worth most, for whoever looks for it. Nobody has measured those of the hatamoto yet: they are taken like any other.
    const BoonDef& Best(const std::vector<BoonDef>& offers) {
        if (wants) if (const BoonDef* own = wants(offers, profile, rng_)) return *own;
        static const std::vector<std::string> order{"boon_jizo_bib", "boon_moon_debt", "boon_afterimage", "boon_grudge_mark", "boon_moon_pair", "boon_ferry_coin", "boon_blood_rush", "boon_sheath_breath", "boon_borrowed_breath", "boon_corpse_fire", "boon_last_ember"};
        if (rng_.Unit() < kind_.same.level.judges) for (const std::string& id : order) for (const BoonDef& b : offers) if (b.id == id) return b;
        return offers[rng_.Below(static_cast<std::uint32_t>(offers.size()))];
    }

    const Kind& kind_;
    const RunContent& content_;
    Rng rng_;
    Past past_;
    std::set<std::string> rooms_, groups_;
    std::map<std::string, int> been_;
};

// ---- Groups -----------------------------------------------------------------------------------------------------------------------------------------------

// Every fight that somebody can meet: each group of a room in that room, and each of the deck in every room that takes groups of the deck, has the ground for it and
// comes at a depth at which it is neither too dear nor too cheap (DrawGroup and the doors have the rules). group: as RunState::group has it.
struct Meeting { const RoomDef* room; int group; const std::vector<std::string>* ids; bool own; int cost; };
inline int CostOf(const std::vector<std::string>& ids) { int cost = 0; for (const std::string& id : ids) for (const auto& [who, one] : All().threatCosts) if (who == id) cost += one; return cost; }
inline std::vector<Meeting> Meetings() {
    const ChapterDef& chapter = Red();
    std::vector<Meeting> all;
    for (const RoomDef& room : chapter.rooms) {
        const int own = static_cast<int>(room.groups.size());
        for (int g = 0; g < own; ++g) all.push_back({&room, g, &room.groups[static_cast<std::size_t>(g)], true, CostOf(room.groups[static_cast<std::size_t>(g)])});
        if ((room.kind != RoomKind::Combat && room.kind != RoomKind::Story) || own == 0) continue;
        const bool roams = room.kind == RoomKind::Combat;             // once he knows it, a plain fight comes anywhere in its half of the chapter
        const int half = chapter.halfDepth, from = !roams ? room.depthMin : room.depthMin <= half ? 1 : half + 1, to = !roams ? room.depthMax : room.depthMin > half ? chapter.roomsBeforeBoss : std::max(half, room.depthMax);
        for (std::size_t g = 0; g < chapter.deck.size(); ++g) {
            const std::vector<std::string>& ids = chapter.deck[g];
            const int cost = CostOf(ids);
            const bool fits = std::all_of(All().needsGround.begin(), All().needsGround.end(), [&](const auto& need) { return !Has(ids, need.first) || Has(room.ground, need.second); });
            bool comes = false;
            for (int depth = from; depth <= to; ++depth) { const int budget = chapter.budgets.at(static_cast<std::size_t>(depth - 1)); comes = comes || (cost <= budget && cost >= budget - 3); }
            if (fits && comes) all.push_back({&room, own + static_cast<int>(g), &ids, false, cost});
        }
    }
    return all;
}
inline std::string NameOf(const Meeting& m) { return m.room->id.substr(9) + (m.own ? " " + std::to_string(m.group + 1) : " deck " + std::to_string(m.group - static_cast<int>(m.room->groups.size()) + 1)); }

}  // namespace career4
