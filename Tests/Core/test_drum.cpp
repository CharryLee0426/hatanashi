// The drum of chapter 4 as the rules have it, DESIGN.md 3.2 and ARCHITECTURE.md 13.2: whoever hears it rests half as long, one more may attack, and after the three strokes
// everybody lands on the tick that is his. The brain of the drummer (package W3c) only has to say when. The people here are those of the first two chapters.
#include "FieldCh4.h"
#include <memory>
using namespace ch4;

namespace {

constexpr float kHeard = 14.0f;                                          // the range of move_drummer_beat
const char* const kSwarmer = "enemy_ashigaru_swarmer";
const char* const kSpear = "enemy_spear_wall";

// A player who stands where he is and cannot fall, and some who fight him. Nobody drums unless a test says so.
struct Yard {
    CombatWorld w;
    AttackTokens tokens;
    Rng rng;
    FighterId me;
    struct Man { FighterId id; EnemyDef def; BrainMemory memory; int swing = 0, landed = 0; std::vector<Tick> begins, lands; bool stands = false; };       // stands: a body and no more, for the test beats the drum itself
    std::vector<std::unique_ptr<Man>> men;
    explicit Yard(std::uint64_t seed, int places = 2) : tokens(places), rng(seed) {
        FighterDef hero = Bearer(1e6f); hero.maxPosture = 1e6f; hero.staggerTicks = 1;
        me = w.Add(hero, Team::Player, {}, {1, 0});
    }
    Man& Add(const std::string& id, Vec2 at) { men.push_back(std::make_unique<Man>()); Man& man = *men.back(); man.def = Foe(id); man.stands = id == "enemy_drummer"; man.id = w.Add(man.def.fighter, Team::Enemy, at, Normalized(at * -1.0f)); return man; }
    const Fighter& Of(const Man& man) const { return *w.Find(man.id); }
    void Step(int ticks = 1) {
        for (; ticks > 0; --ticks) {
            for (const auto& man : men) if (!man->stands) w.Submit(man->id, ThinkEnemy(man->def, man->memory, w, man->id, me, tokens, rng));
            w.Step(true);
            w.FindMutable(me)->position = {};
            for (const auto& man : men) {
                const Fighter& f = Of(*man);
                const MoveDef* move = ai_detail::CurrentMove(f);
                if (!move || !ai_detail::Harmful(*move)) continue;
                if (f.action.swing != man->swing) { man->swing = f.action.swing; man->begins.push_back(w.Now()); }
                if (f.phase == Phase::Active && man->landed != f.action.swing) { man->landed = f.action.swing; man->lands.push_back(w.Now()); }        // once: a blow that hits freezes him on this tick
            }
        }
    }
    int Call(const Man& drummer, Tick first, Tick gap, float within = kHeard) {
        BrainMemory memory; ai_detail::Mind m{drummer.def, memory, w, tokens, rng, w.Find(drummer.id), w.Find(me), w.Now(), {}, 0, ai_detail::Moment::Free};
        return ai_detail::CallInTurn(m, within, first, gap);
    }
};

// ---- A beat ------------------------------------------------------------------------------------------------------------------------------

void WhoHearsIt() {
    AttackTokens tokens(2);
    tokens.Drum(120, 7, {1, 0}, kHeard);
    CHECK(tokens.Hears(1, {1, 13.9f}, 0) && !tokens.Hears(1, {1, 14.1f}, 0) && tokens.Hears(1, {0, 0}, 119) && !tokens.Hears(1, {0, 0}, 120));
    CHECK(!tokens.Hears(7, {0, 0}, 0));                                   // he does not hurry himself
    // Each drummer has a beat of his own. The place more is one, however many drum.
    tokens.Drum(300, 8, {30, 0}, kHeard);
    CHECK(tokens.Hears(7, {30, 1}, 0) && tokens.TryAcquire(1, 0, 500) && tokens.TryAcquire(2, 0, 500) && tokens.TryAcquire(3, 0, 500) && !tokens.TryAcquire(4, 0, 500)); tokens.Release(3);
    tokens.Drum(0, 8); CHECK(!tokens.Hears(1, {30, 0}, 0) && tokens.Hears(1, {0, 0}, 0) && tokens.TryAcquire(3, 0, 10)); tokens.Release(3);
    tokens.Drum(0, 7); CHECK(!tokens.Hears(1, {0, 0}, 0) && !tokens.TryAcquire(3, 0, 10));
    tokens.Drum(60); CHECK(!tokens.Hears(1, {0, 0}, 0) && tokens.TryAcquire(3, 0, 10));            // one that opens the place and hurries nobody
}

// So many blows does one man begin in ten times a minute; the drum is beaten so many metres away from him, or not at all.
struct Rate { int blows = 0; std::vector<Tick> all, gaps; Tick shortest = 100000; };
// keeps: so near to the player he is put back whenever he is free. The blows of the monk carry him to the player's chest, and there he rests for nobody.
Rate Strikes(const char* who, float away, float keeps = 0.0f) {
    Rate rate;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Yard yard(seed); Yard::Man& man = yard.Add(who, {4, 0});
        for (int i = 0; i < 30; ++i) { if (away >= 0.0f) yard.tokens.Drum(yard.w.Now() + 120, 99, yard.Of(man).position + Vec2{0, away}, kHeard); for (int t = 0; t < 120; ++t) { const Fighter& f = yard.Of(man); if (keeps > 0.0f && !ai_detail::CurrentMove(f) && Length(f.position) < keeps) yard.w.SetTransform(man.id, Normalized(f.position) * keeps, f.facing); yard.Step(); } }
        rate.blows += static_cast<int>(man.begins.size()); rate.all.insert(rate.all.end(), man.begins.begin(), man.begins.end());
        for (std::size_t i = 1; i < man.begins.size(); ++i) { rate.gaps.push_back(man.begins[i] - man.begins[i - 1]); rate.shortest = std::min(rate.shortest, rate.gaps.back()); }
    }
    std::sort(rate.gaps.begin(), rate.gaps.end());
    return rate;
}
void TheyRestHalfAsLong() {
    struct Case { const char* id; float least; Tick move; float keeps = 0.0f; };             // of a charger the run alone takes 149 ticks, so there is less that could be halved
    for (const Case& one : {Case{kSwarmer, 1.8f, 80}, Case{"enemy_archer", 1.6f, 66}, Case{"enemy_shield_bearer", 1.7f, 50}, Case{kSpear, 1.25f, 70}, Case{"enemy_charger", 1.25f, 74}, Case{"enemy_monk", 1.35f, 66, 2.4f}}) {
        const Rate without = Strikes(one.id, -1, one.keeps), near = Strikes(one.id, 3, one.keeps), far = Strikes(one.id, 22, one.keeps);
        const Tick usual = without.gaps[without.gaps.size() / 2], quick = near.gaps[near.gaps.size() / 2];
        std::printf("  %-22s begins a blow every %d ticks, with a drum in his ears every %d, %.2f times as many\n", one.id, static_cast<int>(usual), static_cast<int>(quick), static_cast<double>(near.blows) / without.blows);
        CHECK(static_cast<float>(near.blows) >= one.least * static_cast<float>(without.blows) && near.blows <= 2.2f * static_cast<float>(without.blows));
        CHECK(far.all == without.all);                                    // from too far away it does nothing at all
        CHECK(near.shortest >= one.move);                                 // what he does takes as long as ever: nobody strikes before his last blow is over
    }
}

void WhenItStops() {
    // It counts for as long as it can be heard, tick by tick: a pause of 100 ticks of which he has heard the first 34 is over after 66, and one that he hears to its end after half.
    for (const auto& [heard, over] : {std::pair<Tick, Tick>{34, 66}, {1000, 50}, {0, 100}}) {
        Yard yard(3); Yard::Man& man = yard.Add(kSwarmer, {4, 0}); man.def.aggression = 1; man.def.thinkInterval = 1;
        const Tick from = yard.w.Now(); man.memory.timer = from + 100; man.memory.nextThink = 1; yard.tokens.Drum(from + heard, 99, {4, 0}, kHeard);
        bool wants = false; while (!wants && yard.w.Now() < from + 200) { yard.w.Step(true); ai_detail::Mind m = ai_detail::Attend(man.def, man.memory, yard.w, man.id, yard.me, yard.tokens, yard.rng); wants = ai_detail::WantsTurn(m); }
        CHECK(std::abs(yard.w.Now() - from - over) <= 1);
        // What he has heard belongs to this pause alone: the next one begins at nothing.
        man.memory.timer = yard.w.Now() + 100; yard.tokens.Drum(0, 99); ai_detail::Mind m = ai_detail::Attend(man.def, man.memory, yard.w, man.id, yard.me, yard.tokens, yard.rng); CHECK(man.memory.heard == 0 && !ai_detail::WantsTurn(m));
    }
    // He makes up his mind twice as often as well.
    for (const bool drum : {false, true}) {
        Yard yard(3); Yard::Man& man = yard.Add(kSwarmer, {4, 0}); man.memory.nextThink = 1; if (drum) yard.tokens.Drum(1000, 99, {4, 0}, kHeard); yard.w.Step(true);
        ai_detail::Mind m = ai_detail::Attend(man.def, man.memory, yard.w, man.id, yard.me, yard.tokens, yard.rng); ai_detail::WantsTurn(m); CHECK(man.memory.nextThink == yard.w.Now() + (drum ? man.def.thinkInterval / 2 : man.def.thinkInterval));
    }
    // Whoever has beaten it is struck down: it is silent on the same tick, whatever his brain does. Also when one of the player's men keeps him busy.
    for (const bool busy : {false, true}) {
        Yard s(1); Yard::Man& drummer = s.Add(kSwarmer, {4, 0}); s.Add(kSwarmer, {4, 3});
        const FighterId friendly = s.w.Add(Foe("ally_toothless").fighter, Team::Player, {3, 0}, {1, 0});
        s.tokens.Drum(5000, drummer.id, {4, 0}, kHeard); s.Step(5); CHECK(s.tokens.Hears(90, {4, 0}, s.w.Now()));
        if (busy) s.w.FindMutable(friendly)->holding = drummer.id;
        s.w.FindMutable(drummer.id)->health = 0; s.w.FindMutable(drummer.id)->phase = Phase::Dead;
        ThinkEnemy(drummer.def, drummer.memory, s.w, drummer.id, busy ? friendly : s.me, s.tokens, s.rng); CHECK(!s.tokens.Hears(90, {4, 0}, s.w.Now()));
    }
    // A man whom somebody keeps busy hears it as well, and takes no place.
    Yard s(1); Yard::Man& held = s.Add(kSwarmer, {4, 0}); const FighterId friendly = s.w.Add(Foe("ally_toothless").fighter, Team::Player, {2, 0}, {1, 0}); s.w.FindMutable(friendly)->holding = held.id;
    s.tokens.Drum(1000, 99, {4, 0}, kHeard);
    for (int i = 0; i < 20; ++i) { ThinkEnemy(held.def, held.memory, s.w, held.id, friendly, s.tokens, s.rng); s.w.Step(true); } CHECK(held.memory.heard >= 15 && s.tokens.InUse() == 0 && s.tokens.Hears(1, {4, 0}, s.w.Now()));
}

// ---- The three strokes ----------------------------------------------------------------------------------------------------------------------

void EverybodyOnHisTick() {
    for (const std::vector<const char*>& group : {std::vector<const char*>{kSwarmer, kSwarmer, kSwarmer}, {kSpear, kSpear}, {kSpear, kSwarmer, kSwarmer}, {"enemy_shield_bearer", "enemy_shield_bearer"}}) for (std::uint64_t seed = 1; seed <= 25; ++seed) {
        Yard s(seed); std::vector<Yard::Man*> men; float turn = 0;
        for (const char* id : group) { men.push_back(&s.Add(id, {4 * std::cos(turn), 4 * std::sin(turn)})); turn += 0.9f; }
        Yard::Man& drummer = s.Add("enemy_drummer", {9, 0});
        const auto beat = [&](int ticks) { for (int i = 0; i < ticks; ++i) { if (s.w.Now() % 120 == 0) s.tokens.Drum(s.w.Now() + 120, drummer.id, {9, 0}, kHeard); s.Step(); } };
        beat(400 + static_cast<int>(seed) * 7);
        const Tick first = s.w.Now() + 120; CHECK(s.Call(drummer, first, 40) == static_cast<int>(group.size()));
        std::vector<Tick> ticks, his;
        for (Yard::Man* man : men) { his.push_back(s.tokens.CalledFor(man->id, s.w.Now())); ticks.push_back(first + 40 * static_cast<Tick>(ticks.size())); s.w.FindMutable(man->id)->def.maxHealth = 1e6f; }
        std::vector<Tick> sorted = his; std::sort(sorted.begin(), sorted.end()); CHECK(sorted == ticks);
        const Tick last = ticks.back(); std::vector<std::size_t> before; for (Yard::Man* man : men) before.push_back(man->begins.size());
        beat(static_cast<int>(last - s.w.Now()) + 5);
        for (std::size_t i = 0; i < men.size(); ++i) {
            std::vector<Tick> blows; for (std::size_t n = before[i]; n < men[i]->begins.size(); ++n) if (men[i]->begins[n] <= last) blows.push_back(men[i]->begins[n]);
            CHECK(blows.size() == 1 && !men[i]->lands.empty() && men[i]->lands.back() == his[i]);          // one blow each, to the tick, and nobody in between
        }
        beat(300); for (std::size_t i = 0; i < men.size(); ++i) CHECK(men[i]->begins.size() > before[i] + 1);             // and then they fight on
    }
}

void WhoIsCalled() {
    Yard s(5); Yard::Man &drummer = s.Add("enemy_drummer", {9, 0}), &far = s.Add(kSwarmer, {5, 0}), &near = s.Add(kSwarmer, {3, 0}), &striking = s.Add(kSwarmer, {1.5f, 0}), &sits = s.Add(kSwarmer, {4, 4}), &deaf = s.Add(kSwarmer, {-6, 0}), &busy = s.Add(kSwarmer, {4, -4});
    s.w.SitDown(sits.id); const FighterId friendly = s.w.Add(Foe("ally_yahei").fighter, Team::Player, {4, -3}, {1, 0}); s.w.FindMutable(friendly)->holding = busy.id;
    s.w.Submit(striking.id, {CommandKind::Attack, {-1, 0}, striking.def.fighter.moves[0].id}); s.w.Step(true);
    CHECK(s.Call(drummer, 200, 40) == 3);                                 // the nearest first, whoever is at it already last
    const auto lands = [&](const Yard::Man& man) { return s.tokens.CalledFor(man.id, s.w.Now()); };
    CHECK(lands(near) == 200 && lands(far) == 240 && lands(striking) == 280 && lands(sits) == 0 && lands(deaf) == 0 && lands(busy) == 0 && lands(drummer) == 0);
    CHECK(s.tokens.CalledFor(near.id, 203) == 200 && s.tokens.CalledFor(near.id, 204) == 0 && s.tokens.InTurn(280) && !s.tokens.InTurn(281));
    // Called again he has another tick, and with 0 he does as he likes.
    s.tokens.Call(near.id, 500); CHECK(lands(near) == 500); s.tokens.Call(near.id, 0); CHECK(lands(near) == 0 && lands(far) == 240);
    // Whoever is staggered waits for no drum: he answers at once, or the same blow again would beat him.
    s.w.Inflict(s.me, far.id, 1, 1, "test", 20); s.Step(); CHECK(lands(far) == 0 && lands(striking) == 280);
    s.Step(40); CHECK(s.Of(far).phase != Phase::Stagger && s.Of(far).staggerImmune > 0); ai_detail::Mind m = ai_detail::Attend(far.def, far.memory, s.w, far.id, s.me, s.tokens, s.rng); far.memory.nextThink = 0; far.memory.timer = 0; CHECK(ai_detail::WantsTurn(m));
    // The others, who have no tick, keep out of it until the last one has struck.
    ai_detail::Mind other = ai_detail::Attend(deaf.def, deaf.memory, s.w, deaf.id, s.me, s.tokens, s.rng); deaf.def.aggression = 1; bool wants = false;
    for (int i = 0; i < 50; ++i) { deaf.memory.nextThink = deaf.memory.timer = 0; wants = wants || ai_detail::WantsTurn(other); } CHECK(!wants);
    // Except whoever is kept busy: he strikes at the man who does it, whatever the drum says to the others.
    ai_detail::Mind fights = ai_detail::Attend(busy.def, busy.memory, s.w, busy.id, friendly, s.tokens, s.rng); busy.def.aggression = 1; busy.memory.nextThink = busy.memory.timer = 0; CHECK(s.tokens.InTurn(s.w.Now()) && ai_detail::WantsTurn(fights));
    s.tokens.Call(striking.id, 0); deaf.memory.nextThink = deaf.memory.timer = 0; CHECK(ai_detail::WantsTurn(other));
    // He goes too, and with him his call.
    s.tokens.Call(near.id, 900); s.w.FindMutable(near.id)->phase = Phase::Dead; ThinkEnemy(near.def, near.memory, s.w, near.id, s.me, s.tokens, s.rng); CHECK(lands(near) == 0 && !s.tokens.InTurn(s.w.Now()));
}

// An arrow and a run are on their way for a while: what counts is when they are there.
void WhatIsOnItsWay() {
    int on = 0, all = 0;
    for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        Yard s(seed); Yard::Man &archer = s.Add("enemy_archer", {7, 0}), &charger = s.Add("enemy_charger", {4, 3}), &drummer = s.Add("enemy_drummer", {9, -3});
        s.Step(30); CHECK(s.Call(drummer, s.w.Now() + 160, 60) == 2);
        const std::vector<std::pair<FighterId, Tick>> due{{archer.id, s.tokens.CalledFor(archer.id, s.w.Now())}, {charger.id, s.tokens.CalledFor(charger.id, s.w.Now())}};
        std::map<FighterId, Tick> there; const Tick from = s.w.Now() + 90;
        for (int i = 0; i < 240; ++i) { s.Step(); if (s.w.Now() > from) for (const CombatEvent& e : s.w.Events()) if (e.target == s.me) there.try_emplace(e.attacker, e.tick); }
        for (const auto& [id, tick] : due) { ++all; on += there.count(id) && there[id] >= tick - 1 && there[id] <= tick + 5; }
    }
    std::printf("  an archer and a charger who are called: %d of %d arrive on their tick\n", on, all); CHECK(on >= all * 3 / 4);
}

// The stand-in has nothing but these calls, and the whole of it can be heard: a beat every two seconds, the strokes after the third, blows forty ticks apart.
void TheyMakeADrummer() {
    int beats = 0, strokes = 0, pairs = 0, apart = 0;
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        Yard s(seed); Yard::Man &one = s.Add(kSwarmer, {4, 1}), &two = s.Add(kSwarmer, {4, -1}); EnemyDef def = Foe("enemy_drummer"); const FighterId drummer = s.w.Add(def.fighter, Team::Enemy, {11, 0}, {-1, 0}); BrainMemory memory; Tick called = 0;
        for (int i = 0; i < 3600; ++i) {
            s.w.Submit(drummer, ThinkEnemy(def, memory, s.w, drummer, s.me, s.tokens, s.rng)); s.Step();
            const Fighter& f = *s.w.Find(drummer); const MoveDef* move = ai_detail::CurrentMove(f);
            if (move && f.phase == Phase::Active && f.phaseTick == 0 && f.hitstop == 0) { beats += move->id == "move_drummer_beat"; strokes += move->id == "move_drummer_signal"; if (move->id == "move_drummer_signal") called = s.w.Now(); }
            if (called && s.w.Now() == called + 164) { ++pairs; apart += !one.lands.empty() && !two.lands.empty() && std::abs(one.lands.back() - two.lands.back()) == 40; }
        }
    }
    std::printf("  the stand-in drums: %d beats and %d times the three strokes in ten minutes; after %d of %d of them the two of them land forty ticks apart\n", beats, strokes, apart, pairs);
    CHECK(beats >= 200 && strokes >= 60 && apart * 10 >= pairs * 9 && pairs >= 60);
}

}  // namespace

int main() {
    WhoHearsIt(); TheyRestHalfAsLong(); WhenItStops();
    EverybodyOnHisTick(); WhoIsCalled(); WhatIsOnItsWay(); TheyMakeADrummer();
    return Report("drum");
}
