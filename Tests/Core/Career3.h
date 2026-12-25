#pragma once
// Plays the whole of chapter 3 without the engine: ferry, the choice before the first door, ten rooms as they stand in the game (Rooms3.h), the bell, the
// hidden mound, the shop, the fire, the twins, death and the next run, until the chapter is cleared. The player is the samurai of BoonsCh3.h, whose hands
// shake, with the wrong ideas of career::Person: he thinks anew every four seconds, errs more often about somebody he has never fought, and less with every
// run. How often he errs, what he tells of a bell or a stake at first sight, and how a person's time follows from a program's are assumptions and stand here
// as numbers. A program is not a player: this compares rooms, groups and boons with each other and shows where runs end; how hard the chapter is for a
// person, and how it feels, it cannot tell.
#include "BotsTwins.h"
#include "Rooms3.h"

namespace career3 {
using namespace room;
using career::Level;
using career::Past;
using career::Taste;
using moon::Has;

inline const RunContent& All() { return Three().content; }
inline const ChapterDef& Castle() { return All().chapters.at(2); }

// ---- The player ---------------------------------------------------------------------------------------------------------------------------------

// The three of chapter 2 with a sword. sees: how often he understands at once what a runner wants, or finds out within the first fall whose stake is whose; every
// time he has been there halves what is missing. finds: how often he takes a clue along that lies in a cleared room, or hears one at the ferry.
struct Kind { const Level& level; const moon::Fencer& hands; float sees, finds; };
inline constexpr Kind kCareful{career::kCareful, moon::kSteady, 0.9f, 0.95f}, kAverage{career::kAverage, moon::kMiddling, 0.7f, 0.8f}, kWeakest{career::kWeakest, moon::kShaky, 0.4f, 0.6f};
inline constexpr Kind kSlowToLearn{career::kSlowToLearn, moon::kShaky, 0.4f, 0.6f};

inline float Practice(int runs) { float share = 1.0f; for (int i = 0; i < runs; ++i) share *= career::kPerRun; return share; }
inline moon::Fencer Practised(moon::Fencer hands, int runs) {
    const float practice = Practice(runs);
    hands.overlooks *= practice;
    hands.shake = 2.0f + (hands.shake - 2.0f) * practice;
    return hands;
}

class Person : public moon::Blade {
public:
    // sees: he goes for the man who runs, and leads whoever has a stake; otherwise he finds out about the stakes after so many ticks.
    Person(const Kind& kind, const moon::Fencer& hands, const Past& past, std::uint64_t seed, const std::vector<std::string>& boons, const BoonEffects* effects, bool sees = true, Tick later = 2700)
        : Blade(hands, seed, boons, effects), kind_(kind), past_(past), mind_(seed ^ 0x9e3779b9u), boons_(boons), plain_(hands.parries < 0.5f ? ch3::SwordIdea::Dodge : ch3::SwordIdea::Parry), sees_(sees), later_(later) {}
    void Hears(const built::Goal& goal) { goal_ = goal; }

    Command operator()(Sim& s) {
        if (s.world.Now() >= thinks_) { thinks_ = s.world.Now() + 240; Think(Thought()); }
        return Blade::operator()(s);
    }

protected:
    // Whoever has the wrong idea about somebody does what goes with it, and does not think of his window.
    bool Defend(const Sim& s, const Fighter& threat, int eta, Command& out) const override {
        // His own blade is still out: a guard and a brace have to wait until it is back, a dodge need not. The programs of BotsCh3.h go on asking for the guard, and that is where
        // they lose most to a charge that sets off while they strike at somebody else.
        const Fighter& me = s.Hero();
        const MoveDef *mine = MoveOf(me), &his = *MoveOf(threat);
        if (me.phase == Phase::Recovery && mine && his.telegraph != Telegraph::Undodgeable && Affords(s, me.def.dodgeCost) && mine->recovery - me.phaseTick > eta - 3) {
            out = ::room::Dodge(his.telegraph == Telegraph::Charge ? AwayFromLine(s, threat) : AwayFromLine(s, threat) * 0.5f + Normalized(threat.position - me.position) * 0.87f);
            return eta <= 5 + eyes_.Early(threat);
        }
        const bool errs = (threat.def.id == ch3::kDuelist && mine_.sword != plain_) || (threat.def.id == ch3::kAmbusher && mine_.back == ch3::BackIdea::Stares && IsBehind(s, threat));
        return errs ? Swordsman::Defend(s, threat, eta, out) : Blade::Defend(s, threat, eta, out);
    }
    float Bias(const Sim& s, const Fighter& f) const override {
        if (sees_ && f.id == goal_.runner) return -60.0f;
        if (const built::Goal::Led* led = LedBy(f.id); led && Leads(s)) return Length(f.position - led->to);                             // whoever is nearest to his stake
        return Blade::Bias(s, f);
    }
    bool HitOther(const Sim& s, const Fighter& foe, Command& out) override {
        if (sees_ && foe.id == goal_.runner) { out = With(s, foe, Mine().light); return true; }
        const built::Goal::Led* led = LedBy(foe.id);
        if (!led || !Leads(s)) return Blade::HitOther(s, foe, out);
        // On the line behind the stake, and wait there until he comes; an archer, who keeps his distance, is driven to it from the far side.
        const Vec2 from = foe.position - led->to, me = s.Hero().position;
        const bool bow = ch2::Shot(foe) != nullptr;
        const Vec2 falls = from + foe.desiredVelocity * (bow ? 0.2f : 0.0f);          // an archer walks on while the blade comes down: struck when he stands on the stake he falls behind it
        if (Length(falls) < led->radius * 0.85f) { out = Blade::Strike(s, foe, false); return true; }
        const Vec2 spot = bow ? foe.position + Normalized(from) * 1.4f : led->to - Normalized(from) * 1.3f;
        out = Length(spot - me) > 0.4f ? Run(spot - me) : Run({});
        return true;
    }

private:
    const built::Goal::Led* LedBy(FighterId id) const { for (const built::Goal::Led& led : goal_.led) if (led.who == id) return &led; return nullptr; }
    bool Leads(const Sim& s) const { return sees_ || s.world.Now() > later_; }
    bool Errs(float share, const std::string& who) { const auto known = past_.fought.find(who); return mind_.Unit() < std::min(0.95f, share * Practice(past_.runs) * (known == past_.fought.end() ? career::kNewToHim : 1.0f)); }
    ch3::Ideas Thought() {
        const Level& level = kind_.level;
        ch3::Ideas ideas;
        ideas.sword = plain_;
        if (Errs(level.wrong, ch2::kBearer)) ideas.shield = std::array{ch2::ShieldIdea::Circle, ch2::ShieldIdea::AfterHisBlow, ch2::ShieldIdea::Chip}[mind_.Below(3)];
        if (Errs(level.wrong, ch2::kBomber)) ideas.pot = std::array{ch2::PotIdea::StandAndGuard, ch2::PotIdea::DodgeOnTheSpot}[mind_.Below(2)];
        if (Errs(level.forgets, ch2::kGunner)) ideas.gun = std::array{ch2::GunIdea::RushIn, ch2::GunIdea::TradeBlows, ch2::GunIdea::Overlook}[mind_.Below(3)];
        if (Errs(level.wrong, ch3::kDuelist)) ideas.sword = std::array{ch3::SwordIdea::Dodge, ch3::SwordIdea::Press, ch3::SwordIdea::TooSoon}[mind_.Below(3)];
        if (Errs(level.wrong, ch3::kAmbusher)) ideas.back = ch3::BackIdea::Stares;
        if (Errs(level.wrong, ch3::kGrappler)) ideas.fork = std::array{ch3::ForkIdea::Guards, ch3::ForkIdea::WalksAway, ch3::ForkIdea::TradesBlows}[mind_.Below(3)];
        return ideas;
    }
    const Kind& kind_;
    const Past& past_;
    Rng mind_;
    std::vector<std::string> boons_;
    ch3::SwordIdea plain_;
    bool sees_;
    Tick later_, thinks_ = 0;
    built::Goal goal_;
};

// ---- The twins ------------------------------------------------------------------------------------------------------------------------------------

// He understands one thing about the two with every fight, as career::HabitsOf has it for Gensai: first he is the one of "first meeting" (DESIGN.md 4.5); then he
// keeps his hands still in the empty beat and counts, looks around him, strikes only behind the last blade, and not more often than he has time for.
inline twins::Habits Learned(const char* name, Tick fastest, Tick slowest, float overlooks, int met) {
    twins::Habits h = twins::FirstTime();
    for (int i = 0; i < met; ++i) overlooks *= 0.8f;
    h.eyes = {name, fastest, slowest, overlooks, std::max(3, 6 - met)};
    if (met >= 1) { h.learnsEmpty = 0; h.counts = true; }
    if (met >= 2) h.locked = false;
    if (met >= 3) { h.greedy = false; h.hits = 2; }          // both at once: who waits for the last blade and then strikes on and on strikes into the next string, and fares worse than before
    return h;
}

struct Fought : built::Fought { int phase = 0; float bossLeft = 0; };

inline Fought FightTwins(RunDirector& director, const FighterDef& hero, BoonEffects& boons, const twins::Habits& habits, std::uint64_t seed) {
    Fought out;
    Rng rng(seed);
    twins::Court s(rng.Next(), hero);
    boons.EnterRoom(s.world, s.player);
    twins::Soldier bot(habits, rng.Next());
    const float before = s.Hero().health;
    out.came = true;
    while (!s.Down() && s.Hero().phase != Phase::Dead && !out.endless) {
        s.Step(bot(s));
        while (out.phase < s.Stage()) director.PassBossPhase(out.phase++);
        out.endless = ++out.ticks > built::kEndless * 2;
    }
    out.won = s.Hero().phase != Phase::Dead && !out.endless;
    out.lost = before - s.Hero().health;
    out.bossLeft = s.Left();
    if (!out.won) out.killer = Castle().bossId;
    return out;
}

// ---- One player, until he has cleared the chapter ----------------------------------------------------------------------------------------------------

// A person's time from that of the program: DESIGN.md 1.2 has the numbers. kStoryLeft: of the 600 seconds that are told once, those outside the sixteen rooms.
constexpr double kStoryLeft = 600 - 16 * career::kNewRoom;

struct Visit {
    std::string room, risk;
    RoomKind kind = RoomKind::Combat;
    int depth = 0, group = -1;
    std::vector<std::string> enemies;
    bool veteran = false, first = false, known = false;               // first: he has never been in this room; known: he has fought this group in this room
    float health = 0;                                                 // when he came in
    Fought fight;
};
struct RunLog { std::vector<Visit> visits; std::vector<std::string> boons; bool cleared = false; std::string killer; int depth = 0; double seconds = 0, fighting = 0, hidden = 0; float help = 0; bool moundOpen = false, moundDone = false; };

inline std::string GroupName(const RoomDef& room, int group) {
    const int own = static_cast<int>(room.groups.size());
    return group < 0 ? room.id.substr(9) : group < own ? room.id.substr(9) + " " + std::to_string(group + 1) : "deck " + std::to_string(group - own + 1);
}

class Career {
public:
    Career(const Kind& kind, std::uint64_t seed) : profile(Samurai()), kind_(kind), rng_(seed) {}
    Profile profile;
    Taste taste;
    bool helped = true;                                               // whether he lets himself be helped (DESIGN.md 1.4)
    std::string school;                                               // he fights and chooses as this school wants it; empty = as it comes
    int Runs() const { return past_.runs; }
    int Meetings() const { return past_.bossTries; }
    void Knows(const std::string& enemy) { ++past_.fought[enemy]; }

    RunLog PlayRun() {
        RunLog log;
        RunDirector director(All(), profile);
        if (past_.runs > 0 && rng_.Unit() < kind_.finds) { profile.SetFlag("clue_ch3_marching_count"); director.SyncClues(); }          // he hums it at the ferry from the first return on
        const float health = Kit(Rank::Samurai).maxHealth;
        log.help = helped ? HelpingHand(All(), profile, "ch3") : 0.0f;
        const float full = health + log.help;
        const FighterDef body = ch3::Hero(full);
        director.SetBaseHealth(health, log.help);
        CHECK(director.Begin("ch3", rng_.Next()).ok);
        if (const auto start = director.StartOffers(); !start.empty()) CHECK(director.TakeStart(Best(start).id).ok);
        log.seconds += past_.runs ? career::kAtTheFerry : 0;
        moon::Fencer hands = Practised(kind_.hands, past_.runs);
        if (school == "镰影") hands = moon::Dodging(hands);
        for (;;) {
            const std::vector<RoomChoice> doors = director.Doors();
            CHECK(!doors.empty());
            if (doors.empty()) return log;
            const RoomChoice door = Choose(doors, full);
            CHECK(director.Enter(door.roomId).ok);
            const RoomDef& room = RoomIn(All(), 2, door.roomId);
            Visit visit;
            visit.room = room.id; visit.kind = room.kind; visit.risk = profile.run.risk; visit.depth = profile.run.depth; visit.group = director.Group(); visit.health = profile.run.health;
            visit.first = rooms_.insert(room.id).second;
            const FighterDef hero = director.ApplyBoons(body);
            BoonEffects boons(All(), profile.run);
            const bool sees = rng_.Unit() < 1.0f - (1.0f - kind_.sees) * std::pow(0.5f, static_cast<float>(been_[room.id]));
            ++been_[room.id];
            if (room.kind == RoomKind::Boss) {
                const int met = static_cast<int>(static_cast<float>(past_.bossTries) * kind_.level.grasps);
                visit.fight = FightTwins(director, hero, boons, Learned(kind_.level.name, kind_.level.fastest, kind_.level.slowest, kind_.level.overlooks, met), rng_.Next());
                ++past_.bossTries;
            } else {
                const FightPlan plan = director.Plan();
                visit.enemies = plan.enemies; visit.veteran = plan.veteran >= 0;
                for (const WaveDef& wave : plan.waves) visit.enemies.insert(visit.enemies.end(), wave.enemies.begin(), wave.enemies.end());
                if (plan.enemies.empty()) visit.fight.won = true;
                else {
                    std::string same = room.id;                       // by who is in it: the deck may have a group that some room has as well
                    std::vector<std::string> sorted = director.Spawns();
                    std::sort(sorted.begin(), sorted.end());
                    for (const std::string& id : sorted) same += " " + id;
                    visit.known = groups_.count(same) > 0;
                    Person person(kind_, hands, past_, rng_.Next(), profile.run.boons, &boons, sees, static_cast<Tick>(1800.0f / kind_.sees));
                    static_cast<built::Fought&>(visit.fight) = built::FightRoom(built::GroundOf(room.id), &room, plan, director.Spawns(), hero, &boons, person, rng_.Next());
                    groups_.insert(same);
                    const std::set<std::string> kinds(visit.enemies.begin(), visit.enemies.end());
                    for (const std::string& id : kinds) ++past_.fought[id];
                }
            }
            const Fought& fight = visit.fight;
            const bool hidden = room.kind == RoomKind::Hidden;
            const double seconds = fight.ticks / 60.0 * career::kHuman + career::kLoading + (room.kind == RoomKind::Rest ? career::kAtTheFire : room.kind == RoomKind::Shop ? career::kInTheShop : career::kAroundRoom) + (visit.first ? career::kNewRoom : 0);
            (hidden ? log.hidden : log.seconds) += seconds;           // what passes in a hidden room is no part of the time to the first clear
            if (!hidden) log.fighting += fight.ticks / 60.0;
            log.visits.push_back(visit);
            log.moundDone = log.moundDone || (hidden && fight.won);
            log.moundOpen = profile.HasFlag("flag_ch3_mound_open");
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
            for (const std::string& clue : room.clueFlags) if (!hidden && rng_.Unit() < kind_.finds) { CHECK(director.FindClue(clue).ok); director.SyncClues(); }
            std::vector<BoonDef> offers = director.Offers();
            std::erase_if(offers, [&](const BoonDef& b) { return director.Price(b) > profile.run.coins; });
            if (!offers.empty()) CHECK(director.Take(Best(offers).id).ok);
        }
    }

private:
    // Whoever is hurt goes to the fire if there is one, and keeps out of the way of an elite and of a door that warns him. A door that he has never seen draws him in
    // when he feels well. Otherwise any door.
    const RoomChoice& Choose(const std::vector<RoomChoice>& doors, float full) {
        const float share = profile.run.health / full;
        std::vector<const RoomChoice*> open;
        for (const RoomChoice& door : doors) if (door.kind == RoomKind::Rest && share < 0.6f) return door;
        for (const RoomChoice& door : doors) if (door.kind == RoomKind::Hidden && share >= 0.6f) return door;
        const auto hard = [](const RoomChoice& door) { return door.kind == RoomKind::Elite || !door.risk.empty(); };
        const auto shown = [](const RoomChoice& door) { return door.kind != RoomKind::Hidden; };
        if (taste.hard) {
            const bool goes = taste.hard > 0 && share >= taste.brave;
            for (const bool wants : {goes, false}) if (open.empty()) for (const RoomChoice& door : doors) if (shown(door) && hard(door) == wants) open.push_back(&door);
        } else if (!school.empty()) for (const RoomChoice& door : doors) if (shown(door) && door.rewardPreview.find(school) != std::string::npos && (share >= 0.5f || !hard(door))) open.push_back(&door);
        if (open.empty()) for (const RoomChoice& door : doors) if (shown(door) && (share >= 0.5f || !hard(door))) open.push_back(&door);
        if (open.empty()) for (const RoomChoice& door : doors) if (shown(door)) open.push_back(&door);
        return *open[rng_.Below(static_cast<std::uint32_t>(open.size()))];
    }
    // What test_combat_boon_worth_ch3.cpp found to be worth most, for whoever looks for it.
    const BoonDef& Best(const std::vector<BoonDef>& offers) {
        static const std::vector<std::string> order{"boon_jizo_bib", "boon_moon_debt", "boon_afterimage", "boon_grudge_mark", "boon_moon_pair", "boon_ferry_coin", "boon_blood_rush", "boon_sheath_breath", "boon_borrowed_breath", "boon_corpse_fire", "boon_last_ember"};
        if (!school.empty()) return *moon::OfSchool(school, offers, rng_);
        if (rng_.Unit() < kind_.level.judges) for (const std::string& id : order) for (const BoonDef& b : offers) if (b.id == id) return b;
        return offers[rng_.Below(static_cast<std::uint32_t>(offers.size()))];
    }

    const Kind& kind_;
    Rng rng_;
    Past past_;
    std::set<std::string> rooms_, groups_;
    std::map<std::string, int> been_;
};

}  // namespace career3
