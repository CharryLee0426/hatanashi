#pragma once
// The enemies of chapter 3 in the simulated room, the plans of its rooms, and the programs that fight there: the soldier of chapter 2 with a sword in
// his hand. He parries what can be parried, steps out of the fork once its tip is fixed, turns to the scrape behind his back and cuts the rope.
// What sets the programs apart is again one idea about one enemy: the right one, or one of the wrong ones of DESIGN.md 3.3. They prove that the
// rules ask for an answer; how hard it is for a person to find or to give, and how it feels, they cannot tell.
#include "Chapter2.h"
#include "Chapter3.h"
#include <array>

namespace ch3 {
using namespace room;
using ch2::Maker;
using ch2::Reaction;
using ch2::StateOf;
using ch2::StepRoom;

inline const std::string kDuelist = "enemy_duelist", kAmbusher = "enemy_ambusher", kGrappler = "enemy_grappler";
inline bool IsNew(const std::string& id) { return id == kDuelist || id == kAmbusher || id == kGrappler; }

// ---- The room --------------------------------------------------------------------------------------------------------------------

inline const EnemyDef& Foe(const std::string& id) { return IsNew(id) ? Enemy3(id) : ch2::Foe(id); }
inline FighterId Join(Sim& s, const std::string& id, Vec2 at) {
    const EnemyDef& def = Foe(id);
    s.enemies.push_back({s.world.Add(def.fighter, Team::Enemy, at, s.Hero().position - at), def, {}});
    return s.enemies.back().id;
}
// The samurai as he fights in this chapter, with 120 health and a parry window of 11 ticks.
inline FighterDef Hero(float health = 0.0f) {
    FighterDef hero = HeroIn(Three().content, "ch3", Rank::Samurai);
    if (health > 0.0f) hero.maxHealth = health;
    return hero;
}
inline PropDef Shelf(Vec2 at) {
    static const PropDef shelf = [] { std::vector<PropDef> read; Good(LoadProps(Parse(ReadData("combat/props_chapter3.json")), read)); for (const PropDef& p : read) if (p.tag == "shelf") return p; CHECK(false); return PropDef(); }();
    PropDef one = shelf;
    one.at = at;
    return one;
}

// What DESIGN.md 5.2 and ARCHITECTURE.md 12.1 say about the rooms with one of the three in them, put into numbers. The player comes in from -x.
// `shelves`: covers that a blade can cut to pieces, with a place to hide behind each.
struct Plan : career::Place { std::vector<Vec2> shelves; };
inline Plan PlanOf(const std::string& id) {
    static const std::map<std::string, float> across = {{"castle_road", 18}, {"dyers_yard", 20}, {"town_bridge", 16}, {"red_thread_slope", 20}, {"rice_store", 18}, {"old_field", 24}, {"duel_crossing", 18}, {"store_lane", 16},
        {"execution_ground", 20}, {"ledger_outer", 18}, {"inner_gate", 20}, {"book_corridor", 18}};
    const std::string name = id.substr(std::string("room_ch3_").size());
    Plan place;
    const auto found = across.find(name);
    CHECK(found != across.end());
    if (found != across.end()) place.edge = found->second / 2;
    place.start = {1.5f - place.edge, 0};
    place.spawns = career::Ring(place.edge);
    const auto stone = [&](float x, float y, float radius) { place.covers.push_back({{x, y}, radius, 0}); };
    const auto hide = [&](float x, float y) { place.points.push_back({"hide", static_cast<int>(place.points.size()), {x, y}, Normalized(Vec2{x, y}) * -1.0f, 0.9f}); };
    if (name == "dyers_yard") { hide(-2, 7.5f); hide(5.5f, -5.5f); hide(6.5f, 4.5f); for (const float y : {-3.0f, 3.0f}) for (const float x : {-1.5f, 2.5f}) place.posts.push_back({{x, y}, 0.15f}); }
    if (name == "red_thread_slope") { hide(-3, -6.5f); hide(2, 7); stone(3.5f, -2.5f, 1.0f); stone(-1, 3, 0.8f); }
    if (name == "rice_store") { stone(-1.5f, 3.4f, career::kStack); stone(1.5f, -3.4f, career::kStack); stone(4.6f, 2.6f, career::kStack); }
    if (name == "store_lane") { hide(-1.5f, 5.8f); hide(2.5f, -5.6f); hide(5.8f, 2.2f); }
    if (name == "ledger_outer") { hide(-2, 6.8f); hide(4, -5.8f); for (const Vec2 at : {Vec2{-2, -2.6f}, {1.6f, 2.8f}, {3.8f, -1.8f}, {-3.6f, 3}}) stone(at.x, at.y, 0.5f); }
    if (name == "inner_gate") { stone(-1, 3.2f, 1.2f); stone(-1, -3.2f, 1.2f); stone(4.2f, 0.5f, career::kStack); }
    if (name == "book_corridor") { for (const Vec2 at : {Vec2{-3, 2.4f}, {-3, -2.4f}, {2.6f, 0}}) stone(at.x, at.y, 0.45f); place.shelves = {{0, 5}, {0.5f, -5}, {5.4f, 3}}; }
    for (std::size_t i = 0; i < place.shelves.size(); ++i) { const Vec2 out = Normalized(place.shelves[i]); place.points.push_back({"hide_shelf", static_cast<int>(i), place.shelves[i] + out * 0.9f, out * -1.0f, 0.9f}); }
    return place;
}

// A fight in one of them. It is the room of chapter 2 with the people of chapter 3; the bodies walk through a shelf no more than through a stone.
struct Field : career::Field {
    Field(const Plan& plan, std::uint64_t seed, const FighterDef& hero, int attackers) : career::Field(plan, seed, hero, attackers) {
        for (const Vec2 at : plan.shelves) { const PropDef shelf = Shelf(at); posts.push_back({at, shelf.radius * 0.8f}); world.AddProp(shelf); }
        if (plan.edge <= 8.0f && plan.covers.empty() && plan.points.empty()) half = 3.0f;            // the bridge: six metres from rail to rail
    }
    float half = 0.0f;
    void Enter(const std::string& id) {
        if (free.empty()) free = place.spawns;
        std::size_t at = 0;
        while (at + 1 < free.size() && Length(free[at] - Hero().position) < 6.0f) ++at;
        Vec2 spot = free[at] + Vec2{dice.Unit() - 0.5f, dice.Unit() - 0.5f};
        free.erase(free.begin() + static_cast<std::ptrdiff_t>(at));
        if (half > 0) spot.y = std::clamp(spot.y, 0.6f - half, half - 0.6f);
        Join(*this, id, spot);
    }
    void Advance(const Command& hero) {
        StepRoom(*this, hero);
        if (half > 0) for (const Fighter& f : world.Fighters()) if (const float most = half - f.def.radius; std::fabs(f.position.y) > most) world.SetTransform(f.id, {f.position.x, std::clamp(f.position.y, -most, most)}, f.facing);
    }
};

// ---- The samurai ---------------------------------------------------------------------------------------------------------------------------

// Parry: four blades in a row and the guard of the swordsman is gone. Dodge: out of the way of all three, then two cuts. Press: always at him, without
// looking at his blade. AfterTheFirst: strikes back as soon as the first cut has gone by, as with a swarmer. Blocks: the guard stays up, and he strikes when
// the blade is down. TooSoon: parries every blow as if it were the first cut, so whatever is held back finds his window shut.
enum class SwordIdea { Parry, Dodge, Press, AfterTheFirst, Blocks, TooSoon };
enum class BackIdea { Listens, Stares };                                       // turns to the scrape; or looks at one man until that one is dead
enum class ForkIdea { StepsAside, Guards, Braces, WalksAway, TradesBlows };     // the last: strikes at him while the fork is coming
struct Ideas : ch2::Ideas { SwordIdea sword = SwordIdea::Parry; BackIdea back = BackIdea::Listens; ForkIdea fork = ForkIdea::StepsAside; };

class Swordsman : public ch2::Soldier {
public:
    Swordsman(std::uint64_t seed, Ideas ideas = {}, Reaction reaction = {}) : Soldier(seed, ideas, reaction), mine_(ideas) {}
    void Think(const Ideas& ideas) { Soldier::Think(ideas); mine_ = ideas; }

    Command operator()(Sim& s) {
        const Fighter& me = s.Hero();
        for (const CombatEvent& e : s.world.Events()) if (e.target == s.player && e.outcome == HitOutcome::Parried) { thrown_ = e.attacker; thrownAt_ = s.world.Now(); }
        Look(s);
        Command c = Soldier::operator()(s);
        if (Command counted; CountsOn(s, counted)) c = counted;
        else if (const MoveDef* mine = c.kind == CommandKind::Attack ? &MoveNamed(me.def, c.moveId) : nullptr; mine && NextOfTheString(s) < mine->startup + mine->active + std::max(mine->cancelFrom, 1) + 6) c = Run({});      // he does not strike in between
        // He feels in his hands that he has thrown somebody off balance, and need not see it first.
        if (const Fighter* f = s.world.Find(thrown_); f && f->phase == Phase::Stagger && now_ - thrownAt_ < 30 && c.kind == CommandKind::Move && (me.phase == Phase::Idle || me.phase == Phase::Recovery)) c = Strike(s, *f, true);
        if (me.phase == Phase::Held) c = me.holdTicks > 30 && me.phaseTick > 12 && Affords(s, me.def.dodgeCost) ? ::room::Dodge({}) : Run({});       // he tears at it
        else if (me.slowTicks > 0 && me.slowTicks < 105 && me.phase != Phase::Dodge && c.kind != CommandKind::Guard) if (const Fighter* near = Nearest(s)) c = Cut(near->position - me.position, Mine().light);       // the first cut goes through the rope
        LockOn(s, c);
        return c;
    }

protected:
    const KitDef& Mine() const override { return Kit(Rank::Samurai); }
    static bool IsBehind(const Sim& s, const Fighter& f) { return Dot(s.Hero().facing, f.position - s.Hero().position) < 0; }

    bool Defend(const Sim& s, const Fighter& threat, int eta, Command& out) const override {
        const Fighter& me = s.Hero();
        const MoveDef& move = *MoveOf(threat);
        const Vec2 from = me.position - threat.position;
        const std::string& who = threat.def.id;
        if (who == kAmbusher && mine_.back == BackIdea::Stares && IsBehind(s, threat)) return false;
        if (who == kDuelist && mine_.sword == SwordIdea::Press) return false;
        if (move.telegraph == Telegraph::Unparryable && who == kGrappler && mine_.fork != ForkIdea::StepsAside) {
            if (mine_.fork == ForkIdea::Guards) { out = Guard(from * -1.0f); return eta <= 20; }
            if (mine_.fork == ForkIdea::Braces) { out = me.phase == Phase::Brace ? Command{} : Command{CommandKind::Brace, from * -1.0f, {}}; return eta <= 24; }
            if (mine_.fork == ForkIdea::WalksAway) { out = Run(Normalized(from)); return true; }
            return false;
        }
        const bool parries = me.def.parryWindow > 0 && (who != kDuelist || (mine_.sword != SwordIdea::Dodge && mine_.sword != SwordIdea::AfterTheFirst));
        if ((move.telegraph != Telegraph::Normal && move.telegraph != Telegraph::Heavy) || !parries) return Soldier::Defend(s, threat, eta, out);
        if (who == kDuelist && mine_.sword == SwordIdea::Blocks) { out = Guard(from * -1.0f); return eta <= 20; }
        if (who == kDuelist && mine_.sword == SwordIdea::TooSoon) {                      // he counts to the first cut, whatever it is that comes
            const int left = 34 - threat.phaseTick;
            if (move.telegraph == Telegraph::Heavy) { out = Guard(from * -1.0f); return threat.phase == Phase::Startup && left <= 3 + eyes_.Early(threat); }
        }
        // Two blades from two sides, almost at once: nobody turns round that fast. One dodge takes him out of the way of both.
        for (const Fighter& f : s.world.Fighters()) {
            if (f.id == threat.id || !eyes_.Sees(f)) continue;
            const int second = ch2::EtaOf(s, f);
            if (second < 0 || second - eta > 13 || Dot(Normalized(from), Normalized(me.position - f.position)) > 0.3f || !Affords(s, me.def.dodgeCost)) continue;
            if (eta > 4) return false;
            out = ::room::Dodge(Side(Normalized(from)) * (Dot(Side(from), me.position) > 0 ? -1.0f : 1.0f));
            return true;
        }
        if (eta > 3 + eyes_.Early(threat)) return false;
        out = Guard(DefenceAim(s.world, s.player, from * -1.0f, false));
        return true;
    }

    // Three blades on one beat: whoever has seen the first knows when the others fall, and need not see them begin. Nobody else has strings.
    bool CountsOn(const Sim& s, Command& out) {
        const Fighter& me = s.Hero();
        if (const Fighter* f = s.world.Find(counted_); !f || !InFight(*f) || !MoveOf(*f)) counted_ = kNoFighter;       // that string is over
        if (mine_.sword == SwordIdea::Press || (me.phase != Phase::Idle && me.phase != Phase::Guard && me.phase != Phase::Recovery)) return false;
        for (const Fighter& f : s.world.Fighters()) {
            const MoveDef* move = MoveOf(f);
            if (f.def.id != kDuelist || !InFight(f) || !move) continue;
            if (!move->next.empty() && eyes_.Sees(f)) counted_ = f.id;
            const bool follows = std::any_of(f.def.moves.begin(), f.def.moves.end(), [&](const MoveDef& m) { return m.next == move->id; });
            if (counted_ != f.id || !follows || f.phase != Phase::Startup) continue;
            const int eta = Eta(s, f);
            if (eta >= 0) soonest_ = std::min(soonest_, eta);
            if (eta >= 0 && Defend(s, f, eta, out)) return true;
        }
        return false;
    }
    // Ticks until the next blade falls that he can count to: of a string that he has seen begin, or of the two who take turns every 45 ticks. After the
    // third of theirs comes nothing for twice as long, but he does not rely on it.
    int NextOfTheString(const Sim& s) const {
        if (mine_.sword != SwordIdea::Press && OnlyThePair(s) && fell_ > 0 && now_ - fell_ < 90) {
            const Tick next = fell_ + (now_ - fell_ < 45 ? 45 : 90);
            return next - now_;
        }
        const Fighter* f = s.world.Find(counted_);
        const MoveDef* move = f && InFight(*f) && mine_.sword != SwordIdea::Press && Length(f->position - s.Hero().position) < 3.2f ? MoveOf(*f) : nullptr;
        if (!move) return 1000;
        if (f->phase == Phase::Startup) return f->action.startup - f->phaseTick;
        return move->next.empty() ? 1000 : move->recovery - (f->phase == Phase::Recovery ? f->phaseTick : 0) + MoveNamed(f->def, move->next).startup;
    }
    // A swordsman at arm's length who has done nothing for a while will do something soon. Whoever is busy with somebody else then is cut.
    bool SwordIsDue(const Sim& s, const Fighter& foe) const {
        if (mine_.sword == SwordIdea::Press) return false;
        for (const Fighter& f : s.world.Fighters()) {
            if (f.id == foe.id || f.def.id != kDuelist || !InFight(f) || f.phase == Phase::Stagger || f.phase == Phase::Broken || Length(f.position - s.Hero().position) > 4.0f) continue;
            const auto it = busy_.find(f.id);
            const bool over = MoveOf(f) ? f.phase == Phase::Recovery && MoveOf(f)->next.empty() : it != busy_.end() && now_ - it->second <= 30;
            if (!over) return true;
        }
        return false;
    }
    // While one of them is down the other goes on with his beat: too fast for a heavy blow.
    static bool AnotherSword(const Sim& s, const Fighter& foe, float within) {
        return std::any_of(s.world.Fighters().begin(), s.world.Fighters().end(), [&](const Fighter& f) { return f.id != foe.id && f.def.id == kDuelist && InFight(f) && f.phase != Phase::Broken && Length(f.position - s.Hero().position) < within; });
    }
    // Two of them who take turns: one beat, and then a rest in which nobody strikes.
    bool OnlyThePair(const Sim& s) const {
        int swords = 0, others = 0;
        for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f)) ++(f.def.id == kDuelist ? swords : others);
        return swords == 2 && others == 0;
    }
    // Whom he has before his eyes. A man who creeps up behind his back he does not see, until he hears him.
    void Look(const Sim& s) {
        const Fighter& me = s.Hero();
        for (const Fighter& f : s.world.Fighters()) if (f.def.id == kAmbusher && !f.unseen && (Dot(me.facing, Normalized(f.position - me.position)) > 0.1f || Length(f.position - me.position) < 1.5f)) seen_[f.id] = s.world.Now();
        for (const Fighter& f : s.world.Fighters()) if (f.def.id == kDuelist && MoveOf(f)) {
            busy_[f.id] = s.world.Now();
            if (f.phase == Phase::Active && f.phaseTick == 0) fell_ = s.world.Now();
        }
    }
    bool Spotted(const Fighter& f) const { const auto it = seen_.find(f.id); return !f.unseen && it != seen_.end() && now_ - it->second < 45; }

    // Whoever has his feet again after a stagger strikes back at once, and nothing stops him for a second. So he begins no blow that cannot be over by then,
    // and gives nobody a second volley while that second lasts.
    Command Strike(const Sim& s, const Fighter& foe, bool defenceless) const override {
        if (foe.def.id == kDuelist && mine_.sword == SwordIdea::Press) return Soldier::Strike(s, foe, defenceless);
        if (foe.def.id != kDuelist && SwordIsDue(s, foe)) return Run({});
        // With a sword anywhere near he keeps his blows short: two cuts, and his hands are free again.
        if (const MoveDef* now = MoveOf(s.Hero()); now && now->id == "move_player_katana_2" && AnotherSword(s, foe, 6.0f)) return Run({});
        if (!Open(foe) && foe.staggerImmune > 15 && !MoveOf(foe) && foe.health > 14) return Run({});
        if (!Open(foe) || (!defenceless && foe.phase != Phase::Stagger)) return Soldier::Strike(s, foe, defenceless);
        const Fighter& me = s.Hero();
        const MoveDef &light = MoveNamed(me.def, Mine().light), &heavy = MoveNamed(me.def, Mine().heavy);
        Tick begins = 60;
        for (const MoveDef& m : foe.def.moves) if (Harmful(m) && m.projectileSpeed <= 0 && !ch2::Throws(m)) begins = std::min(begins, m.startup);
        const int left = foe.phase == Phase::Broken ? foe.brokenTicks - foe.phaseTick : foe.phase == Phase::Stagger ? foe.staggerTicks - foe.phaseTick : MoveOf(foe) ? MoveOf(foe)->recovery - foe.phaseTick : 0;
        const auto ends = [](const MoveDef& m) { return m.startup + m.active + m.hitstop + m.recovery + 6; };
        const MoveDef* mine = MoveOf(me);
        const MoveDef& next = mine && !mine->next.empty() ? MoveNamed(me.def, mine->next) : light;
        if (foe.phase == Phase::Broken && !AnotherSword(s, foe, 6.0f) && left > heavy.startup + 4 && ends(heavy) < left + begins && Affords(s, heavy.staminaCost)) return With(s, foe, Mine().heavy);
        return left > next.startup && ends(next) < left + begins ? With(s, foe, Mine().light) : Run({});
    }

    // Whom he goes for: whoever falls quickly first, the swordsman last. A man who hides cannot be sought; he is where he was last seen.
    float Bias(const Sim& s, const Fighter& f) const override {
        const bool alone = Living(s) == 1;
        if (f.def.id == kAmbusher) return !Spotted(f) ? 30.0f : Open(f) ? -6.0f : -1.0f;
        if (f.def.id == kDuelist) return alone ? 0.0f : mine_.back == BackIdea::Stares ? -20.0f : 3.0f;
        if (f.def.id == kGrappler) return 1.5f;
        return Soldier::Bias(s, f);
    }
    bool HitOther(const Sim& s, const Fighter& foe, Command& out) override {
        const Fighter& me = s.Hero();
        const Vec2 to = foe.position - me.position, from = Normalized(to) * -1.0f;
        const float distance = Length(to);
        if (foe.def.id == kAmbusher) {
            // Hidden he cannot be sought. So he stands and listens for a while before he goes and looks where the man has run to.
            if (Spotted(foe)) { lost_ = now_; out = Strike(s, foe, false); return true; }
            out = now_ - lost_ < 600 ? Run({}) : distance > 2.0f ? Run(to) : With(s, foe, Mine().light);
            return true;
        }
        if (foe.def.id == kGrappler) { out = Strike(s, foe, false); return true; }
        if (foe.def.id != kDuelist) return false;
        const Vec2 waits = distance > 3.2f ? from * -1.0f : Vec2{};                      // he stands his ground: whoever steps back is only followed
        if (mine_.sword == SwordIdea::Press) { out = me.stamina > 6 ? Assault(s, foe, Mine().light) : Run({}); return true; }
        if (mine_.sword == SwordIdea::AfterTheFirst && MoveOf(foe) && foe.phase != Phase::Startup) { out = Assault(s, foe, Mine().light); return true; }
        // Two cuts whenever nothing has happened for a while. The third one in a row he would answer.
        // Of two that take turns it is the last blade of either that counts: with the third of them comes the rest, and that is all somebody has who only
        // dodges. Whoever parries strikes the one he has thrown off balance.
        const bool pair = OnlyThePair(s) && (mine_.sword == SwordIdea::Dodge || mine_.sword == SwordIdea::AfterTheFirst);
        for (const Fighter& f : s.world.Fighters()) if (f.def.id == kDuelist && (pair || f.id == foe.id) && f.phase == Phase::Startup && f.phaseTick <= 1) calm_ = now_;
        const Tick since = now_ - calm_;
        if (since > (pair ? 48 : 100) && !MoveOf(foe) && distance < 3.4f) {
            out = With(s, foe, Mine().light);
            if (out.kind == CommandKind::Attack && me.action.swing != own_) { own_ = me.action.swing; if (++cuts_ >= 2) { cuts_ = 0; calm_ = now_; } }
            return true;
        }
        out = Run(waits);
        return true;
    }

    // Locked on, his eyes stay on one man however he walks, as TurnToTarget of the engine has it. He takes whomever he strikes at.
    void LockOn(Sim& s, const Command& c) {
        Fighter& me = *s.world.FindMutable(s.player);
        const auto fits = [&](FighterId id) { const Fighter* f = s.world.Find(id); return f && InFight(*f) && !f->unseen; };
        if (c.kind == CommandKind::Attack) {
            const Fighter* best = nullptr;
            float most = 0.7f;
            for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && fits(f.id)) if (const float ahead = Dot(Normalized(f.position - me.position), Normalized(c.direction)); ahead > most) { most = ahead; best = &f; }
            if (best) locked_ = best->id;
        }
        if (!fits(locked_)) { const Fighter* near = Nearest(s, [](const Fighter& f) { return !f.unseen; }); locked_ = near ? near->id : kNoFighter; }
        if (locked_ != kNoFighter && me.phase == Phase::Idle && me.hitstop == 0) me.facing = Normalized(s.world.Find(locked_)->position - me.position);
    }

    Ideas mine_;
    int own_ = -1, cuts_ = 0;
    Tick calm_ = 0, lost_ = 0, fell_ = 0, thrownAt_ = -1000;
    FighterId thrown_ = kNoFighter, counted_ = kNoFighter, locked_ = kNoFighter;
    std::map<FighterId, Tick> seen_, busy_;
};

// The programs of chapter 1 with the sword in hand: they ask for the blows of their own time, and get his first cut under those names.
inline FighterDef Veteran(float health = 0.0f) {
    FighterDef hero = Hero(health);
    for (const std::string& name : {kSickle, Kit(Rank::Ashigaru).light}) { MoveDef cut = MoveNamed(hero, Kit(Rank::Samurai).light); cut.id = name; cut.next.clear(); hero.moves.push_back(cut); }
    return hero;
}
inline Bot WithSword(Bot program) {
    return [program](Sim& s) {
        Command c = program(s);
        if (c.kind == CommandKind::Attack) c.moveId = Kit(Rank::Samurai).light;
        return c;
    };
}
inline Maker With(Ideas ideas, Reaction reaction = {}) { return [=](std::uint64_t seed) { return Bot([man = Swordsman(seed, ideas, reaction)](Sim& s) mutable { return man(s); }); }; }
inline Maker Old(Bot program, Reaction reaction = {}) { return ch2::Old(WithSword(std::move(program)), reaction); }
// Those who wait: one gets out of the way and never strikes, one hides behind his guard and strikes only at whoever is open.
inline Maker OnlyDodges() {
    return [](std::uint64_t seed) { Ideas ideas; ideas.sword = SwordIdea::Dodge; return Bot([man = Swordsman(seed, ideas)](Sim& s) mutable { const Command c = man(s); return c.kind == CommandKind::Attack ? Run({}) : c; }); };
}
inline Maker OnlyGuards() { return [](std::uint64_t seed) { return WithSword(ch2::OnlyGuards()(seed)); }; }
// The same as the first, but he has his back to the wall: nobody finds a way behind it.
inline Maker BackToTheWall() {
    return [](std::uint64_t seed) { return Bot([dodges = OnlyDodges()(seed)](Sim& s) { const Vec2 at = s.Hero().position; const Command c = dodges(s); return Length(at) < s.edge - 0.8f && c.kind == CommandKind::Move ? Run(Length(at) > 0.1f ? Normalized(at) : Vec2{-1, 0}) : c; }); };
}

// ---- People --------------------------------------------------------------------------------------------------------------------------------

// Somebody who has learned nothing about this chapter: the one of chapter 2 (career::Plain) with a sword. He goes for whoever is nearest, strikes light
// blows as long as he has breath, and dodges what he sees coming, 20 ticks after it shows. That his new blade can parry he has not found out yet, and
// he does not know that a third blow in a row is answered. What strikes from behind he hears no better than anything else.
class Stranger {
public:
    explicit Stranger(std::uint64_t seed, std::string button = Kit(Rank::Samurai).light) : eyes_(seed, {20, 20}), button_(std::move(button)) {}
    Command operator()(Sim& s) {
        eyes_.Watch(s);
        const Fighter& me = s.Hero();
        if (me.phase == Phase::Held) return me.holdTicks > 30 && me.phaseTick > 20 && me.stamina >= me.def.dodgeCost ? ::room::Dodge({}) : Run({});
        if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken) return Run({});
        if (Command c; Escapes(s, c)) return c;
        if (me.phase == Phase::Guard) return Lower();
        const Fighter* foe = Nearest(s, [](const Fighter& f) { return !f.unseen; });
        if (!foe) foe = Nearest(s);                                                     // the last one has hidden: he goes and looks for him
        return foe && me.stamina > 28 ? Assault(s, *foe, button_) : Run({});
    }
private:
    bool Escapes(const Sim& s, Command& out) const {
        const Fighter& me = s.Hero();
        const bool breath = me.stamina >= me.def.dodgeCost && me.slowTicks == 0;
        for (const Fighter& f : s.world.Fighters()) {
            const MoveDef* m = MoveOf(f);
            if (!eyes_.Sees(f) || !m) continue;
            const Vec2 from = me.position - f.position, side = AwayFromLine(s, f);
            if (m->projectileSpeed > 0) {
                if (f.phase != Phase::Startup || Dot(from, f.facing) < 0 || std::fabs(Dot(from, Side(f.facing))) > 0.8f || (!m->blockOnly && f.action.startup - f.phaseTick > 12)) continue;
                out = breath ? ::room::Dodge(side) : Run(side);
                return true;
            }
            const int eta = ch2::EtaOf(s, f);
            if (eta < 0 || eta > 6) continue;
            out = !breath ? Guard(from * -1.0f) : ::room::Dodge(m->telegraph == Telegraph::Charge ? side : side * 0.7f + Normalized(from) * -0.7f);
            return true;
        }
        for (const Hazard& h : s.world.Hazards()) {
            const Vec2 off = me.position - h.def.from;
            const float deep = h.def.radius + me.def.radius + 0.15f - Length(off);
            if (h.def.lane || deep < 0 || !eyes_.Sees(h)) continue;
            const Vec2 way = Length(off) > 0.05f ? Normalized(off) : Vec2{1, 0};
            out = static_cast<float>(h.def.warn - h.age) < deep / (me.def.moveSpeed * kFixedDt) + 4 && breath ? ::room::Dodge(way) : Run(way);
            return true;
        }
        return false;
    }
    ch2::Eyes eyes_;
    std::string button_;
};

// Those who have found one thing that they can do and do nothing else: the heavy blow for ever; the same, but out of the way of whatever they see coming.
inline Maker OnlyHeavy() { return [](std::uint64_t) { return Press(Kit(Rank::Samurai).heavy); }; }
inline Maker DodgesAndHeavy() { return [](std::uint64_t seed) { return Bot([man = Stranger(seed, Kit(Rank::Samurai).heavy)](Sim& s) mutable { return man(s); }); }; }
// So many light cuts, away for a while, and back again. He keeps out of reach of every blade that he sees, and goes round where the ground ends.
inline Maker CutsAndRuns(int cuts, Tick away) {
    return [=](std::uint64_t) {
        return Bot([=, until = Tick{0}, begun = 0, last = -1](Sim& s) mutable {
            const Fighter& me = s.Hero();
            const Fighter* foe = Nearest(s);
            if (!foe) return Command{};
            const Vec2 to = foe->position - me.position;
            if (me.phase == Phase::Startup && me.action.swing != last) { last = me.action.swing; ++begun; }
            if (me.phase == Phase::Dodge || me.phase == Phase::Stagger || me.phase == Phase::Broken) return Command{};
            if (begun >= cuts) { begun = 0; until = s.world.Now() + away; }
            if (s.world.Now() >= until && !(Attacking(*foe) && Length(to) < 3.6f)) return Length(to) < 2.45f ? Cut(to, Kit(Rank::Samurai).light) : Run(Normalized(to));
            const Vec2 out = Normalized(to) * -1.0f, in = Length(me.position) > 0.1f ? Normalized(me.position) * -1.0f : Vec2{1, 0};
            return Run(Length(me.position) > 7.0f ? Normalized(Side(in) * (Dot(Side(in), out) >= 0 ? 1.0f : -1.0f) + in * 0.3f) : out);
        });
    };
}

// Somebody who has met all three of them several times, with the habits of career::Person: he thinks anew every four seconds, and now and then the wrong
// thing. How often is a guess, the same as in chapter 2: `wrong` of the level for each of the new ideas, less with every run.
class Knower {
public:
    Knower(const career::Level& level, int runs, std::uint64_t seed) : level_(level), rng_(seed), practice_(Practice(runs)), man_(rng_.Next(), {}, {level.fastest, level.slowest, level.overlooks * practice_}) {}
    Command operator()(Sim& s) {
        if (s.world.Now() >= thinks_) { thinks_ = s.world.Now() + 240; man_.Think(Thought()); }
        return man_(s);
    }
private:
    static float Practice(int runs) { float share = 1.0f; for (int i = 0; i < runs; ++i) share *= career::kPerRun; return share; }
    bool Errs(float share) { return rng_.Unit() < std::min(0.95f, share * practice_); }
    Ideas Thought() {
        Ideas ideas;
        if (Errs(level_.wrong)) ideas.shield = std::array{ch2::ShieldIdea::Circle, ch2::ShieldIdea::AfterHisBlow, ch2::ShieldIdea::Chip}[rng_.Below(3)];
        if (Errs(level_.wrong)) ideas.pot = std::array{ch2::PotIdea::StandAndGuard, ch2::PotIdea::DodgeOnTheSpot}[rng_.Below(2)];
        if (Errs(level_.forgets)) ideas.gun = std::array{ch2::GunIdea::RushIn, ch2::GunIdea::TradeBlows, ch2::GunIdea::Overlook}[rng_.Below(3)];
        if (Errs(level_.wrong)) ideas.sword = std::array{SwordIdea::Dodge, SwordIdea::Press, SwordIdea::TooSoon}[rng_.Below(3)];
        if (Errs(level_.wrong)) ideas.back = BackIdea::Stares;
        if (Errs(level_.wrong)) ideas.fork = std::array{ForkIdea::Guards, ForkIdea::WalksAway, ForkIdea::TradesBlows}[rng_.Below(3)];
        return ideas;
    }
    const career::Level& level_;
    Rng rng_;
    float practice_;
    Swordsman man_;
    Tick thinks_ = 0;
};

}  // namespace ch3
