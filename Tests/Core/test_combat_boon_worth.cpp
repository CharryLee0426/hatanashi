// What each boon is worth on the way through chapter 2, and whether the three ways to fight that an ashigaru has are worth the same.
// The player is a program (Chapter.h), here with eyes for pots, powder and covers and with the answer to a bundle. The rooms are circles with a
// few covers, so this compares boons with each other and says no more than that. It runs with the stand-ins of the three enemies of chapter 2 as
// well as with their real brains; the numbers in DESIGN.md 2.8 are those of the real ones.
// Chapter 1 has its own table in test_chapter.cpp. "test_combat_boon_worth 0 1 2000" measures with 2000 players.
// Shards: 12
#include "Chapter.h"
#include "Shipped2.h"
#include <map>

namespace {

using namespace chapter;

const EnemyDef& Anybody(const std::string& id) {
    static const std::vector<EnemyDef> second = [] { std::vector<EnemyDef> all; const JsonValue json = Parse(ReadData("enemies/chapter2.json")); for (const JsonValue& one : json.Find("enemies")->array) { all.emplace_back(); Good(LoadEnemy(one, all.back())); } return all; }();
    for (const EnemyDef& def : second) if (def.fighter.id == id) return def;
    return Enemy(id);
}

// Whether the three enemies of chapter 2 are still played by their stand-ins: a real gunner shows that he takes aim, and loads by himself.
bool StandIns() {
    static const bool so = [] {
        Sim s(1, 1, HeroOf(Rank::Ashigaru), {-6, 0});
        const EnemyDef& gunner = Anybody("enemy_musketeer");
        s.enemies.push_back({s.world.Add(gunner.fighter, Team::Enemy, {6, 0}, {-1, 0}), gunner, {}});
        for (int i = 0; i < 600; ++i) { s.Step({}); if (s.enemies[0].memory.mechanicState == "musketeer_aim") return false; }
        return true;
    }();
    return so;
}

// ---- The room -------------------------------------------------------------------------------------------------------------------

constexpr float kHealth = 110.0f;               // of an ashigaru, DESIGN.md 2.1
constexpr float kCoverBody = 0.55f;             // what of a cover stops a walking man

struct Arena {
    Sim s;
    std::vector<std::pair<PropId, Vec2>> covers;
    std::vector<std::uint8_t> empty;            // by fighter id: he has fired and not loaded yet

    Arena(std::uint64_t seed, const FighterDef& hero, Vec2 at, int attackers) : s(seed, attackers, hero, at) {}
    void AddEnemy(const std::string& id, Vec2 at, float health = 1.0f, float posture = 1.0f) {
        EnemyDef def = Anybody(id);
        def.fighter.maxHealth *= health; def.fighter.maxPosture *= posture;
        s.enemies.push_back({s.world.Add(def.fighter, Team::Enemy, at, s.Hero().position - at), def, {}});
    }
    // Bundles that shots wear down and stones that nothing does, and powder where the room is a store of it.
    void Furnish(const RoomDef& room, Rng& rng) {
        const auto spot = [&](float from, float to) { for (;;) { const Vec2 at{(rng.Unit() * 2 - 1) * to, (rng.Unit() * 2 - 1) * to}; const float far = Length(at); if (far >= from && far <= to && std::none_of(s.world.Props().begin(), s.world.Props().end(), [&](const Prop& p) { return Length(p.position - at) < 2.2f; })) return at; } };
        if (chapter::Has(room.ground, "cover")) for (int i = 0; i < 4; ++i) {
            PropDef cover; cover.at = spot(1.5f, 6.5f); cover.radius = 0.7f; cover.hits = i % 2 ? 6 : 0; cover.tag = "cover";
            covers.push_back({s.world.AddProp(cover), cover.at});
        }
        const int kegs = room.id == "room_ch2_powder_store" ? 4 : room.id == "room_ch2_saltpeter_shed" ? 2 : 0;
        for (int i = 0; i < kegs; ++i) { PropDef keg; keg.kind = PropKind::Keg; keg.at = spot(1.0f, 6.5f); keg.radius = 0.35f; keg.hits = 1; keg.damage = 30; keg.postureDamage = 50; keg.blast = {3.0f, 0, 60, 0.0f}; keg.tag = "keg"; s.world.AddProp(keg); }
    }
    void Step(const Command& hero) {
        std::erase_if(covers, [&](const std::pair<PropId, Vec2>& cover) { return !s.world.FindProp(cover.first); });
        s.posts.clear();
        for (const auto& [id, at] : covers) s.posts.push_back({at, kCoverBody});
        s.heroBefore = s.Hero().position;
        s.world.Submit(s.player, hero);
        for (Actor& a : s.enemies) {
            Command c = ThinkEnemy(a.def, a.memory, s.world, a.id, s.player, s.tokens, s.rng);
            // What the stand-ins do not do for themselves: say how far they throw, at the player, and load after a shot. DESIGN.md 3.1, 3.2
            if (c.kind == CommandKind::Attack && StandIns()) {
                const MoveDef& move = MoveNamed(a.def.fighter, c.moveId);
                if (move.blast.radius > 0.0f && c.distance <= 0.0f) c.distance = Length(s.Hero().position - s.world.Find(a.id)->position);
                empty.resize(s.world.Fighters().size());
                std::uint8_t& barrel = empty[static_cast<std::size_t>(a.id)];
                if (move.id == "move_musketeer_shot" && barrel) { s.tokens.Release(a.id); c = {CommandKind::Attack, c.direction, "move_musketeer_reload"}; barrel = 0; }
                else if (move.id == "move_musketeer_shot") barrel = 1;
                else if (move.id == "move_musketeer_reload") barrel = 0;
            }
            s.world.Submit(a.id, c);
        }
        s.world.Step(true);
        s.Collide();
    }
};

// ---- His hands -------------------------------------------------------------------------------------------------------------------

enum class Way { Flank, Cover, Brace };         // 绕背; 贴掩体借火; 架枪烧群
constexpr const char* kWayNames[] = {"flank", "cover and pots", "brace and fire"};

class Hand2 {
public:
    Hand2(const Skill& skill, std::uint64_t seed, const std::vector<std::string>& boons, Style style, Way way) : skill_(skill), rng_(seed), hand_(skill, rng_.Next(), boons, false, style), style_(style), way_(way) {}

    Command operator()(Arena& a) {
        Sim& s = a.s;
        const Command plain = hand_(s);
        const Fighter& me = s.Hero();
        if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken) return plain;
        if (Command c; Fuse(s, c)) return c;
        const bool answers = plain.kind == CommandKind::Dodge || plain.kind == CommandKind::Guard || plain.kind == CommandKind::Brace;
        if (!answers && (me.phase == Phase::Guard || me.phase == Phase::Brace)) return plain;     // first he lowers it: behind a raised guard nobody gets his breath back
        if (Command c; !answers && Barrel(a, c)) return c;
        if (Command c; !answers && way_ == Way::Cover && (Await(s, c) || Rest(a, c))) return c;
        const bool waits = plain.kind == CommandKind::None || (plain.kind == CommandKind::Move && Length(plain.direction) < 0.35f);
        const Fighter* gunner = nullptr;
        for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f) && Far(f) && !(way_ == Way::Cover && f.def.id == "enemy_bomber" && Living(s) > 1) && (!gunner || Length(f.position - me.position) < Length(gunner->position - me.position))) gunner = &f;
        const Fighter* near = Nearest(s);
        if (Command c; !answers && near && Bundle(s, *near, c)) return c;
        if (way_ == Way::Cover && !answers) if (Command c; Hold(a, near, c)) return c;
        if (way_ == Way::Flank && near && waits && Length(near->position - me.position) < 3.5f && Open(*near) == false && !Attacking(*near)) return Around(s, *near);
        // Nobody wins against guns by waiting for them.
        if (waits && gunner && !(near && near != gunner && Length(near->position - me.position) < 3.0f)) return Assault(s, *gunner, Kit(Rank::Ashigaru).thrust);
        return plain;
    }

private:
    static bool Far(const Fighter& f) { return f.def.id == kArcher || f.def.id == "enemy_musketeer" || f.def.id == "enemy_bomber"; }

    Tick Delay() { return skill_.fastest + static_cast<Tick>(rng_.Below(static_cast<std::uint32_t>(skill_.slowest - skill_.fastest + 1))) + (rng_.Unit() < skill_.overlooks ? 1000 : 0); }

    // Whoever has seen a man take aim is ready for the moment at which the line stands still, and steps out of it.
    bool Barrel(const Arena& a, Command& out) {
        const Fighter& me = a.s.Hero();
        const Tick now = a.s.world.Now();
        aims_.resize(a.s.world.Fighters().size());
        bool leaves = false;
        for (const Actor& actor : a.s.enemies) {
            const Fighter& f = *a.s.world.Find(actor.id);
            Aim& aim = aims_[static_cast<std::size_t>(actor.id)];
            const bool fires = f.phase == Phase::Startup && MoveOf(f)->projectileSpeed > 0.0f;
            if (!InFight(f) || (!fires && actor.memory.mechanicState != "aim" && actor.memory.mechanicState != "musketeer_aim")) { aim = {}; continue; }
            if (aim.since == 0) aim = {now, Delay()};
            if (leaves || !fires || now - aim.since < aim.delay || f.phaseTick < 3) continue;
            const Vec2 to = me.position - f.position;
            if (Dot(to, f.facing) < 0 || std::fabs(Dot(to, Side(f.facing))) > 0.9f) continue;
            const int left = f.action.startup - f.phaseTick;
            out = left < 6 && std::fabs(Dot(to, Side(f.facing))) < 0.5f && me.stamina >= me.def.dodgeCost ? Dodge(AwayFromLine(a.s, f)) : Run(AwayFromLine(a.s, f));
            leaves = true;
        }
        return leaves;
    }
    // A bundle that somebody holds up in front of him stops everything, and he turns as fast as anybody can run round him: three heavy blows open
    // it, struck when there is breath for them and nothing else is on its way (DESIGN.md 3.3). Whoever does not know this fights him for a minute,
    // and then every boon that wears him down looks like a wonder.
    static bool Bundle(const Sim& s, const Fighter& foe, Command& out) {
        if (foe.coverHits <= 0 || foe.phase == Phase::Broken || foe.phase == Phase::Stagger) return false;
        const Fighter& me = s.Hero();
        const std::string& blow = Kit(Rank::Ashigaru).heavy;
        const MoveDef& heavy = MoveNamed(me.def, blow);
        const Vec2 to = foe.position - me.position;
        if (Length(to) > 5.0f) return false;
        if (me.stamina < heavy.staminaCost) out = Run(Length(to) < 2.8f ? Normalized(to) * -1.0f : Vec2{});
        else if (Attacking(foe) && foe.phase == Phase::Startup && foe.action.startup - foe.phaseTick < heavy.startup) return false;
        else out = Length(to) > 1.9f ? Run(Normalized(to)) : Cut(to, blow);
        return true;
    }
    // Short of breath: to the nearest cover, and there he stays until he has it back. He does so with and without 靠壁, so that the table
    // shows what the boon is worth and not what the habit is.
    bool Rest(const Arena& a, Command& out) {
        const Fighter& me = a.s.Hero();
        resting_ = me.stamina < (resting_ ? 99.0f : 55.0f);
        if (!resting_) return false;
        const Vec2* best = nullptr;
        for (const auto& [id, at] : a.covers) if (!best || Length(at - me.position) < Length(*best - me.position)) best = &at;
        if (!best || Length(*best - me.position) > 7.0f) return false;
        const Fighter* near = Nearest(a.s);
        const Vec2 spot = *best + (near ? Normalized(*best - near->position) : Vec2{1, 0}) * 1.2f, to = spot - me.position;
        out = Length(to) > 0.25f ? Run(Normalized(to)) : Run({});
        return true;
    }
    // Whatever is about to go off: out of the circle, or, for whoever makes use of it, back with it to where they stand thickest.
    bool Fuse(const Sim& s, Command& out) {
        const Fighter& me = s.Hero();
        for (const Hazard& h : s.world.Hazards()) {
            if (h.def.lane || h.def.harms == Harms::Enemies || h.def.damage <= 0.0f) continue;
            auto seen = std::find_if(fuses_.begin(), fuses_.end(), [&](const std::pair<HazardId, Tick>& one) { return one.first == h.id; });
            if (seen == fuses_.end()) { fuses_.push_back({h.id, s.world.Now() - expected_ < 5 ? 0 : std::min(Delay(), 40)}); seen = fuses_.end() - 1; }         // he hears it hiss in the end
            if (h.age < seen->second) continue;
            const Tick left = h.def.warn - h.age;
            const Prop* pot = nullptr;
            for (const Prop& p : s.world.Props()) if (p.circle == h.id && p.def.kind == PropKind::Pot) pot = &p;
            if (pot && pot->by != s.player && left > 13 && (way_ == Way::Cover || Covers(h.def, me.position, me.def.radius)) && Return(s, *pot, left, out)) return true;
            HazardDef wider = h.def; wider.radius += 0.25f;
            if (!Covers(wider, me.position, me.def.radius)) continue;
            const Vec2 away = me.position - h.def.from;
            const float open = wider.radius + me.def.radius - Length(away);
            if (open > static_cast<float>(left) * me.def.moveSpeed / 60.0f && left > 4 && left < 26 && me.stamina >= me.def.dodgeCost) { out = Dodge(Normalized(away)); return true; }
            out = Run(Normalized(away)); return true;
        }
        return false;
    }
    // Gets behind the pot, as seen from where they stand thickest, and sends it there. Whoever has not learned it does so only when he happens to stand right.
    bool Return(const Sim& s, const Prop& pot, Tick left, Command& out) const {
        const Fighter& me = s.Hero();
        const MoveDef& light = MoveNamed(me.def, Kit(Rank::Ashigaru).light);
        const Vec2 at = pot.def.at, mine = at - me.position;
        Vec2 best; float worth = 0;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.team != Team::Enemy || !InFight(f) || Length(f.position - at) > pot.def.blast.kick + 2.5f) continue;
            const Vec2 way = Normalized(f.position - at), lands = at + way * pot.def.blast.kick, spot = at - way * 1.6f;
            const float walk = Length(spot - me.position) - 0.3f;
            const bool ready = Dot(way, Normalized(mine)) > 0.95f && Length(mine) < light.range;
            if (!ready && (way_ != Way::Cover || walk > static_cast<float>(left - 16) * me.def.moveSpeed / 60.0f)) continue;
            float n = ready ? 0.5f : 0.0f; for (const Fighter& g : s.world.Fighters()) n += g.team == Team::Enemy && InFight(g) && Length(g.position - lands) < pot.def.blast.radius + 0.3f;
            if (n >= 1.0f && n > worth) { worth = n; best = way; }
        }
        if (worth <= 0 || me.stamina < light.staminaCost) return false;
        if (Dot(best, Normalized(mine)) > 0.95f && Length(mine) < light.range) { out = s.world.Now() + light.startup > pot.lands ? Cut(best, light.id) : Run({}); return true; }
        out = Run(Normalized(at - best * 1.6f - me.position));
        return true;
    }
    // He sees the arm go back and is there before the pot is.
    bool Await(const Sim& s, Command& out) {
        for (const Fighter& f : s.world.Fighters()) {
            const MoveDef* move = MoveOf(f);
            if (f.team != Team::Enemy || f.phase != Phase::Startup || !move || move->blast.radius <= 0.0f || move->blast.kick <= 0.0f || f.phaseTick < skill_.slowest) continue;
            Prop pot;
            pot.def.at = f.position + f.facing * std::min(f.action.distance, move->range);
            pot.def.blast = move->blast;
            const Tick flies = f.action.startup - f.phaseTick + move->blast.flight;
            pot.lands = s.world.Now() + flies;
            if (Return(s, pot, flies + move->blast.fuse, out)) { expected_ = s.world.Now(); return true; }
        }
        return false;
    }
    // He fights from a cover: there he waits for those who come, with the stone between him and whoever shoots, and there he catches his
    // breath. When only gunners are left and none of them has a ball for him, he goes and gets them.
    bool Hold(const Arena& a, const Fighter* near, Command& out) const {
        const Fighter& me = a.s.Hero();
        const Fighter* gunner = nullptr;
        bool others = false;
        for (const Fighter& f : a.s.world.Fighters()) {
            if (f.team != Team::Enemy || !InFight(f)) continue;
            if (!Far(f)) others = true; else if (!gunner || Length(f.position - me.position) < Length(gunner->position - me.position)) gunner = &f;
        }
        if (!near || Length(near->position - me.position) < (style_ == Style::Counter ? 2.4f : 3.6f) || !others) return false;
        const Vec2* best = nullptr;
        for (const auto& [id, at] : a.covers) if (!best || Length(at - me.position) < Length(*best - me.position)) best = &at;
        if (!best) return false;
        const Vec2 spot = *best + Normalized(*best - (gunner ? gunner : near)->position) * 1.2f, to = spot - me.position;
        out = Length(to) > 0.25f ? Run(Normalized(to)) : Run({});
        return true;
    }
    static Command Around(const Sim& s, const Fighter& foe) {
        const Vec2 to = foe.position - s.Hero().position, from = Normalized(to) * -1.0f;
        if (Dot(foe.facing, from) < -0.3f) return Assault(s, foe, Kit(Rank::Ashigaru).light);
        const Vec2 side = Dot(Side(foe.facing), from) < 0 ? Side(from) * -1.0f : Side(from);
        return Run(Normalized(side + from * (1.7f - Length(to))));
    }

    Skill skill_;
    Rng rng_;
    chapter::Hand hand_;
    Style style_;
    Way way_;
    std::vector<std::pair<HazardId, Tick>> fuses_;
    struct Aim { Tick since = 0, delay = 0; };
    std::vector<Aim> aims_;                     // by fighter id
    bool resting_ = false;
    Tick expected_ = -1000;                     // when he last got ready for a pot
};

// ---- One run ---------------------------------------------------------------------------------------------------------------------

// endlessly: he never falls. Whenever he is nearly down he has all his health again, and what he loses is only written down.
struct Trip { int rooms = 0; bool atTheDoor = false, endless = false, endlessly = false; double lost = 0; int fights = 0; };

bool FightRoom2(const RunDirector& director, Profile& profile, BoonEffects& boons, const Skill& skill, std::uint64_t seed, Style style, Way way, Trip& trip) {
    const FightPlan plan = director.Plan();
    if (plan.enemies.empty()) return true;
    Rng rng(seed);
    const float edge = 9.0f + 2.5f * rng.Unit();
    Arena a(rng.Next(), director.ApplyBoons(HeroOf(Rank::Ashigaru, kHealth)), {1.5f - edge, 0}, AttackersAllowed(CombatWorld(), plan.extraAttackers));
    a.s.edge = edge;
    a.Furnish(RoomIn(Both(), 1, profile.run.roomId), rng);
    const auto enter = [&](const std::string& id, bool veteran) {
        Vec2 at;
        do at = {(rng.Unit() * 2 - 1) * edge, (rng.Unit() * 2 - 1) * edge}; while (Length(at) > edge - 1 || Length(at - a.s.Hero().position) < 6);
        a.AddEnemy(id, at, veteran ? plan.veteranHealth : 1.0f, veteran ? plan.veteranPosture : 1.0f);
    };
    for (std::size_t i = 0; i < plan.enemies.size(); ++i) enter(plan.enemies[i], static_cast<int>(i) == plan.veteran);
    boons.EnterRoom(a.s.world, a.s.player);
    Hand2 hand(skill, rng.Next(), profile.run.boons, style, way);
    const float before = a.s.Hero().health;
    std::size_t wave = 0; Tick quiet = 0; int ticks = 0;
    while (a.s.Hero().phase != Phase::Dead && !trip.endless) {
        if (wave < plan.waves.size() && Living(a.s) <= plan.waves[wave].whenLeft && ++quiet > plan.waves[wave].after) { for (const std::string& id : plan.waves[wave].enemies) enter(id, false); ++wave; quiet = 0; }
        if (Living(a.s) == 0 && wave == plan.waves.size()) break;
        a.Step(hand(a));
        trip.endless = ++ticks > 5 * 60 * 60;
        if (Fighter& me = *a.s.world.FindMutable(a.s.player); trip.endlessly && me.health < 40.0f && me.phase != Phase::Dead) { trip.lost += static_cast<double>(me.def.maxHealth - me.health); me.health = me.def.maxHealth; }
    }
    trip.lost += static_cast<double>(before - a.s.Hero().health); ++trip.fights;
    return a.s.Hero().phase != Phase::Dead && !trip.endless;
}

Trip Go(std::uint64_t seed, const Skill& skill, Style style, Way way, const std::vector<std::string>& boons, const std::function<const BoonDef*(const std::vector<BoonDef>&, Rng&)>& choose = nullptr, bool endlessly = false) {
    Trip trip;
    trip.endlessly = endlessly;
    Rng rng(seed);
    Profile profile = Ashigaru();
    RunDirector director(Both(), profile);
    director.SetBaseHealth(kHealth);
    CHECK(director.Begin("ch2", rng.Next()).ok);
    if (choose) { const auto start = director.StartOffers(); if (const BoonDef* b = choose(start, rng)) CHECK(director.TakeStart(b->id).ok); }
    else profile.run.boons = boons;
    BoonEffects effects(Both(), profile.run);
    for (;;) {
        const auto doors = director.Doors();
        CHECK(!doors.empty()); if (doors.empty()) return trip;
        const RoomChoice* door = &doors[rng.Below(static_cast<std::uint32_t>(doors.size()))];
        for (const RoomChoice& other : doors) if (other.kind == RoomKind::Rest && profile.run.health < 65) door = &other;
        if (door->kind == RoomKind::Boss) { trip.rooms = 10; trip.atTheDoor = true; return trip; }
        const RoomKind kind = door->kind;
        CHECK(director.Enter(door->roomId).ok);
        const bool stands = FightRoom2(director, profile, effects, skill, rng.Next(), style, way, trip);
        if (!stands && !endlessly) { trip.rooms = profile.run.depth; return trip; }
        if (endlessly) profile.run.health = kHealth;
        if (kind != RoomKind::Rest && kind != RoomKind::Shop) profile.run.health = std::min(profile.run.health + director.FightWon(), director.ApplyBoons(HeroOf(Rank::Ashigaru, kHealth)).maxHealth);
        if (!choose) continue;
        std::vector<BoonDef> offers = director.Offers();
        std::erase_if(offers, [&](const BoonDef& b) { return director.Price(b) > profile.run.coins; });
        if (const BoonDef* b = choose(offers, rng)) CHECK(director.Take(b->id).ok);
    }
}

// ---- What a boon is worth --------------------------------------------------------------------------------------------------------------

// Each boon with the player who has a use for it: found by trying all four styles with all three ways against the real enemies of chapter 2, on
// other seeds than the ones below.
struct Suits { const char* boon; Style style; Way way; };
const Suits kSuits[] = {
    {"boon_shadow_counter", Style::Reach, Way::Brace}, {"boon_backstab", Style::Reach, Way::Brace}, {"boon_dust_veil", Style::Reach, Way::Brace}, {"boon_afterimage", Style::Reach, Way::Brace}, {"boon_second_step", Style::Reach, Way::Brace},
    {"boon_harvest_step", Style::Press, Way::Flank}, {"boon_shadow_stitch", Style::Reach, Way::Cover}, {"boon_powder_count", Style::Reach, Way::Brace}, {"boon_gap_runner", Style::Press, Way::Cover},
    {"boon_spear_tip", Style::Spend, Way::Flank}, {"boon_rooted", Style::Spend, Way::Flank}, {"boon_follow_through", Style::Spend, Way::Cover}, {"boon_pinning", Style::Press, Way::Brace}, {"boon_skewer", Style::Reach, Way::Brace}, {"boon_split_guard", Style::Press, Way::Cover},
    {"boon_brace_riposte", Style::Counter, Way::Cover}, {"boon_brace_advance", Style::Press, Way::Cover}, {"boon_brace_shock", Style::Counter, Way::Flank}, {"boon_cover_breath", Style::Press, Way::Cover},
    {"boon_last_ember", Style::Reach, Way::Brace}, {"boon_grudge_mark", Style::Reach, Way::Brace}, {"boon_ferry_coin", Style::Counter, Way::Flank}, {"boon_borrowed_breath", Style::Reach, Way::Brace}, {"boon_corpse_fire", Style::Reach, Way::Brace},
    {"boon_blood_rush", Style::Reach, Way::Brace}, {"boon_shared_wound", Style::Reach, Way::Brace}, {"boon_brace_powder", Style::Reach, Way::Brace}, {"boon_return_fire", Style::Reach, Way::Cover},
    {"boon_jizo_bib", Style::Press, Way::Flank}, {"boon_jizo_lantern", Style::Counter, Way::Cover}, {"boon_jizo_names", Style::Press, Way::Flank}};

constexpr std::uint64_t kFresh = 1000000;       // seeds from here on

// What each player lost on the whole way when he cannot fall, or how many rooms far he came when he can.
const std::vector<double>& Played(const Suits& suits, const std::vector<std::string>& boons, int players, bool endlessly) {
    static std::map<std::string, std::vector<double>> known;
    std::string key = std::string(kStyleNames[static_cast<int>(suits.style)]) + kWayNames[static_cast<int>(suits.way)] + (endlessly ? "!" : "");
    for (const std::string& b : boons) key += b;
    std::vector<double>& all = known[key];
    if (all.empty()) for (int k = 0; k < players; ++k) { const Trip t = Go(kFresh + static_cast<std::uint64_t>(k), kMiddling, suits.style, suits.way, boons, nullptr, endlessly); CHECK(!t.endless); all.push_back(endlessly ? t.lost : t.rooms); }
    return all;
}
// In rooms: the health that it saves on the way to the boss, divided by what one of the nine rooms before him costs without it. The same
// players walk both times, so the error is that of the differences. Two boons do nothing before the health is gone: they are measured
// by how many rooms further he comes.
void Worth(const Suits& suits, int players) {
    const bool atTheEnd = std::string_view(suits.boon) == "boon_last_ember" || std::string_view(suits.boon) == "boon_ferry_coin";
    std::vector<std::string> boons = Boon(Both(), suits.boon).requires_;
    const std::vector<double>& without = Played(suits, boons, players, !atTheEnd);
    boons.push_back(suits.boon);
    const std::vector<double>& with = Played(suits, boons, players, !atTheEnd);
    double before = 0, after = 0;
    for (const double one : without) before += one / players;
    for (const double one : with) after += one / players;
    const double room = atTheEnd ? -1.0 : before / 9.0, worth = (before - after) / room;
    double squares = 0;
    for (std::size_t k = 0; k < with.size(); ++k) { const double off = (without[k] - with[k]) / room - worth; squares += off * off; }
    const double error = std::sqrt(squares) / players;
    std::printf("  %s (%-20s) %-8s %-15s %s %6.1f -> %6.1f: %+.2f rooms, give or take %.2f\n", Boon(Both(), suits.boon).name.c_str(), suits.boon, kStyleNames[static_cast<int>(suits.style)], kWayNames[static_cast<int>(suits.way)], atTheEnd ? "rooms       " : "health lost ", before, after, worth, error);
    // No dead weight, and none that wins by itself. A few hundred players cannot tell 0.04 from 0.1, so what fails here is only what lies
    // outside for certain; whoever changes a boon looks at the table with some thousand players.
    // The three of a hidden room may be worth more: chapter 2 has no such room and never offers them.
    const bool hidden = Boon(Both(), suits.boon).rarity >= 3;
    CHECK(worth + 2 * error > 0.04 && worth - 2 * error < (hidden ? 4 : 3));
}

// ---- Three ways to fight ----------------------------------------------------------------------------------------------------------------

// 绕背, 贴掩体借火, 架枪烧群. Each player takes first what names the thing he does, then anything of the schools that those belong to, and
// else whatever there is; which of them, chance decides. No order of merit: that would only show how well the list was made.
struct Build { const char* name; Way way; std::vector<std::string> wants, schools; };
const Build kBuilds[] = {
    {"绕背", Way::Flank, {"boon_backstab", "boon_shadow_counter", "boon_second_step", "boon_powder_count", "boon_gap_runner"}, {"镰影"}},
    {"贴掩体借火", Way::Cover, {"boon_cover_breath", "boon_return_fire"}, {"竹枪", "怨火"}},
    {"架枪烧群", Way::Brace, {"boon_brace_powder", "boon_brace_riposte", "boon_brace_advance", "boon_brace_shock", "boon_corpse_fire"}, {"竹枪", "怨火"}}};
const BoonDef* Prefers(const Build& build, const std::vector<BoonDef>& offers, Rng& rng) {
    const BoonDef* best = nullptr; int rank = 0; std::uint32_t equal = 0;
    for (const BoonDef& b : offers) {
        const int worth = chapter::Has(build.wants, b.id) ? 3 : chapter::Has(build.schools, b.school) ? 2 : 1;
        if (worth > rank) { rank = worth; equal = 0; }
        if (worth == rank && rng.Below(++equal) == 0) best = &b;
    }
    return best;
}
struct Won { int doors = 0; double rooms = 0; };
Won Walk(const Build& build, const Skill& skill, Style style, int players) {
    Won won;
    for (int k = 0; k < players; ++k) {
        const Trip t = Go(2 * kFresh + static_cast<std::uint64_t>(k), skill, style, build.way, {}, [&](const std::vector<BoonDef>& offers, Rng& rng) { return Prefers(build, offers, rng); });
        CHECK(!t.endless); won.doors += t.atTheDoor; won.rooms += t.rooms / static_cast<double>(players);
    }
    return won;
}
void Builds(int players) {
    double least = 100, most = 0;
    for (const Build& build : kBuilds) {
        const Won won = Walk(build, kMiddling, Style::Counter, players);
        const double share = 100.0 * won.doors / players;
        least = std::min(least, share); most = std::max(most, share);
        std::printf("  %-15s choosing his boons himself: %4.1f %% of %d come to the boss, %.2f rooms\n", build.name, share, players, won.rooms);
    }
    std::printf("  that is %.1f points apart\n", most - least);
    CHECK(least > 0 && most - least <= 15.0);                                            // DESIGN.md 2.8 and 8.4
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int more = argc > 3 ? std::max(1, std::atoi(argv[3])) : 0;
    int job = 0;
    CHECK(std::size(kSuits) == Both().boons.size());
    std::printf("  the enemies of chapter 2 are %s\n", StandIns() ? "stand-ins" : "the real ones");
    for (Suits suits : kSuits) if (shard.Owns(job++)) {
        if (StandIns() && std::string_view(suits.boon) == "boon_spear_tip") suits.style = Style::Reach;       // they walk onto the point of a heavy blow as nobody real does: 3.7 rooms, where it is 2.5
        Worth(suits, more ? more : 240);
    }
    if (shard.Owns(job++)) Builds(more ? more : 500);
    return Report("combat_boon_worth");
}
