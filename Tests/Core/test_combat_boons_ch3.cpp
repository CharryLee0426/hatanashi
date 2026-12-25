// The eleven boons that chapter 3 adds, each with it and without it and just outside its limits, and what they do beside each other: the
// parry window, what a parry costs, arrows that fly back, two bodies with one bar, wards and the first break of a room.
#include "BoonFight.h"
#include "Chapter3.h"
using namespace boon_fight;

namespace {

using Boons = std::vector<std::string>;

FighterDef Parrier(Tick window = 11) {
    FighterDef d = Hero(); d.parryWindow = window;
    MoveDef heavy = Swing("move_heavy", Telegraph::Heavy, 30, 20); heavy.startup = 3; heavy.arcDegrees = 90; heavy.range = 1.6f; d.moves.push_back(heavy);
    return d;
}
const std::string& Card(const char* id) { return Boon(Three().content, id).description; }
struct Duel : Fight { explicit Duel(Boons owned, const FighterDef& hero = Parrier()) : Fight(std::move(owned), hero, Three().content) { run.chapterId = "ch3"; } };
FighterDef Big(const char* id = "enemy_x", float posture = 1000) { FighterDef d = Enemy(id); d.maxPosture = posture; return d; }
Command GuardAt(const Fight& f, FighterId foe) { return {CommandKind::Guard, f.w.Find(foe)->position - f.w.Find(0)->position, {}}; }
const Command kDown{CommandKind::ReleaseGuard, {}, {}};

// A blow lands on `tick`, two ticks after the guard has gone up. The next one may follow 25 ticks later.
void Parry(Fight& f, Tick tick, FighterId foe, const char* move = "normal") {
    f.To(tick - 6); f.w.Submit(foe, Attack(move, f.Me().position - f.F(foe).position)); f.At(tick - 2, 0, GuardAt(f, foe)); f.To(tick);
    CHECK(f.First() == HitOutcome::Parried); f.w.Submit(0, kDown);
}
// Whether a guard that goes up on tick `up` parries what lands `after` ticks later.
bool Catches(const Boons& owned, Tick after, Tick up = 30, Tick window = 11) {
    Duel f(owned, Parrier(window)); const FighterId a = f.Add({1.5f, 0}, Big()); f.Open();
    f.To(up - 10); f.w.Submit(0, Attack("move_cut", kLeft));                               // ten ticks earlier he strikes at the air, unless a test wants him still
    f.To(up - 1);
    if (up + after - 6 <= up - 1) { f.To(up + after - 6); }
    for (Tick t = up; t <= up + after; ++t) { if (t == up + after - 5) f.w.Submit(a, Attack("normal", kLeft)); if (t == up) f.w.Submit(0, kGuard); f.w.Step(true); }
    CHECK(f.First() == HitOutcome::Parried || f.First() == HitOutcome::Blocked);
    return f.First() == HitOutcome::Parried;
}
int Window(const Boons& owned, Tick up = 30, Tick own = 11) { int n = 5; while (n < 40 && Catches(owned, n, up, own)) ++n; return Catches(owned, 5, up, own) ? n : 0; }

// How long the window is after `quiet` ticks without a blow or a dodge.
int Rested(Boons owned, Tick quiet, const Command& deed) {
    Duel f(std::move(owned)); const FighterId a = f.Add({1.5f, 0}, Big()); f.Open(); f.At(5, 0, deed);
    while (f.Me().phase != Phase::Idle) f.w.Step(true);
    const Tick last = f.w.Now() - 1;                                                       // the last tick on which he was at it
    f.At(last + quiet + 1, 0, kGuard); (void)a;
    return f.Me().parryTicks;
}

void TheWindow() {
    CHECK(Window({}) == 11 && Window({"boon_clean_edge"}) == 14 && Window({"boon_moon_debt"}) == 8);
    CHECK(Window({"boon_clean_edge", "boon_moon_debt"}) == 8 && Window({"boon_clean_edge"}, 30, 9) == 12);
    CHECK(Window({"boon_clean_edge"}, 30, 15) == 16 && Window({"boon_clean_edge"}, 30, 20) == 20);          // never beyond 16, unless it is wider without them
    const Command cut = Attack("move_cut", kLeft);
    CHECK(Tells(Card("boon_still_water"), {Seconds(45), Seconds(Rested({"boon_still_water"}, 45, cut)), 35}));             // the 10 and the 35 are measured in LongerAndHeavier
    CHECK(Tells(Card("boon_clean_edge"), {Seconds(Window({"boon_clean_edge"}) - Window({})), 10}));
    for (const Command& deed : {cut, kDodge}) {
        CHECK(Rested({"boon_still_water"}, 44, deed) == 11 && Rested({"boon_still_water"}, 45, deed) == 15 && Rested({}, 200, deed) == 11);
        CHECK(Rested({"boon_still_water", "boon_clean_edge"}, 44, deed) == 14 && Rested({"boon_still_water", "boon_clean_edge"}, 45, deed) == 16);
        CHECK(Rested({"boon_still_water", "boon_clean_edge", "boon_moon_debt"}, 45, deed) == 8);
    }
    {   // a room begins like a deed; a wide window is used up by raising the guard, and so the stillness begins anew; walking and being struck do not matter
        Duel f({"boon_still_water"}); const FighterId a = f.Add({1.5f, 0}, Big()); f.Open();
        for (Tick t = 1; t <= 44; ++t) { f.At(t, 0, Walk(kUp)); CHECK(!f.boons.Still()); }
        f.Me().position = {0, 0}; f.At(45, 0, kGuard); CHECK(f.Me().parryTicks == 11 && f.boons.Still()); f.At(46, 0, kDown); f.To(90); CHECK(f.boons.Still());
        f.Struck(100, a); CHECK(f.Me().health == 90.0f && f.boons.Still()); f.To(130);
        f.At(131, 0, kGuard); CHECK(f.Me().parryTicks == 15 && !f.boons.Still()); f.At(132, 0, kDown); f.To(175); CHECK(!f.boons.Still()); f.To(176); CHECK(f.boons.Still());
        f.At(177, 0, Attack("move_cut", kLeft)); CHECK(!f.boons.Still());
    }
    {   // a guard that is pressed again too early parries nothing, and it does not use up anything
        Duel f({"boon_still_water"}); f.Add({9, 0}); f.Open(); f.At(36, 0, kGuard); f.At(37, 0, kDown); f.At(51, 0, kGuard); CHECK(f.Me().phase == Phase::Guard && f.boons.Still());
        CHECK(f.Me().phaseTick >= f.Me().parryTicks);
    }
}

// Once it has parried, a wide window is as long as his own: a guard that is let go does not keep him there any longer than without the boon.
void AfterTheParry() {
    for (const Boons& owned : {Boons{}, Boons{"boon_clean_edge"}, Boons{"boon_still_water"}, Boons{"boon_moon_debt"}}) {
        const bool debt = owned == Boons{"boon_moon_debt"};
        Duel f(owned); const FighterId a = f.Add({1.5f, 0}, Big()); f.Open(); Parry(f, 80, a);          // the guard is up since tick 78
        CHECK(f.Me().parryTicks == (debt ? 8 : 11)); f.To(78 + (debt ? 7 : 10)); CHECK(f.Me().phase == Phase::Guard); f.To(78 + (debt ? 9 : 12)); CHECK(f.Me().phase == Phase::Idle);
        Duel g(owned); g.Add({9, 0}); g.Open(); g.At(78, 0, kGuard); g.At(79, 0, kDown); const Tick wide = debt ? 8 : owned.empty() ? 11 : owned[0] == "boon_clean_edge" ? 14 : 15;
        g.To(78 + wide - 1); CHECK(g.Me().phase == Phase::Guard); g.To(78 + wide + 1); CHECK(g.Me().phase == Phase::Idle);             // nothing came: all of it
    }
    // However early he has raised it, on the tick of a parry the guard is still within its window: HataFighterVisual asks for nothing else when it chooses between
    // the picture of a parry and that of a block.
    for (const Boons& owned : {Boons{}, Boons{"boon_clean_edge"}, Boons{"boon_still_water"}, Boons{"boon_still_water", "boon_clean_edge"}, Boons{"boon_moon_debt"}}) {
        int parries = 0;
        for (Tick early = 0; early < 20; ++early) {
            Duel f(owned); const FighterId a = f.Add({1.5f, 0}, Big()); f.Open(); f.To(59);
            for (Tick t = 60; t <= 80; ++t) { if (t == 75) f.w.Submit(a, Attack("normal", kLeft)); if (t == 80 - early) f.w.Submit(0, kGuard); f.w.Step(true); }       // the blow lands on tick 80
            const bool parried = f.First() == HitOutcome::Parried; parries += parried;
            CHECK((parried || f.First() == HitOutcome::Blocked) && f.Me().phase == Phase::Guard && (parried ? f.Me().phaseTick <= f.Me().parryTicks : f.Me().phaseTick >= f.Me().parryTicks));
        }
        CHECK(parries == (owned.empty() ? 11 : owned == Boons{"boon_moon_debt"} ? 8 : owned.size() == 2 ? 16 : owned[0] == "boon_clean_edge" ? 14 : 15));
    }
}

// What the two that make the window longer add to the parry itself, for whoever does not need the longer window; not against a boss, and beside whatever multiplies it.
void LongerAndHeavier() {
    const auto weighs = [](const Boons& owned, Tick rests, const char* id = "enemy_x", float health = 100.0f) {
        Duel f(owned); f.run.health = health; const FighterId a = f.Add({1.5f, 0}, Big(id)); f.Open(); f.At(60 - rests, 0, Attack("move_cut", kUp)); Parry(f, 64, a); return f.F(a).posture; };
    CHECK(Near(weighs({}, 10), 40.0f) && Near(weighs({"boon_clean_edge"}, 10), 50.0f) && Near(weighs({"boon_still_water"}, 10), 40.0f) && Near(weighs({"boon_still_water"}, 59), 75.0f));
    CHECK(Near(weighs({"boon_still_water", "boon_clean_edge"}, 59), 85.0f) && Near(weighs({"boon_still_water", "boon_clean_edge", "boon_red_edge"}, 59, "enemy_x", 30.0f), 40.0f * 1.8f + 45.0f));
    for (const Tick rests : {10, 59}) CHECK(Near(weighs({"boon_still_water", "boon_clean_edge"}, rests, "boss_x"), 40.0f));
    CHECK(Near(weighs({"boon_still_water", "boon_clean_edge", "boon_moon_debt"}, 59), 85.0f + 750.0f));          // the window stays at 8, the weight counts
    {   // only the guard that came out of the stillness; the next one is one like any other
        Duel f({"boon_still_water"}); const FighterId a = f.Add({1.5f, 0}, Big()); f.Open(); Parry(f, 80, a); CHECK(Near(f.F(a).posture, 75.0f)); Parry(f, 110, a); CHECK(Near(f.F(a).posture, 115.0f)); Parry(f, 170, a); CHECK(Near(f.F(a).posture, 190.0f));
    }
}

// Four of the older ones have other numbers from chapter 3 on, and their texts say so; nothing else about them is new.
void OtherNumbers() {
    for (const char* chapter : {"", "ch1", "ch2", "ch3"}) for (const char* id : {"enemy_x", "boss_x"}) {
        const bool now = std::string_view(chapter) == "ch3", third = now && id[0] == 'e';           // 余烬 makes no difference between them
        { Duel f({"boon_shadow_counter"}); f.run.chapterId = chapter; const FighterId a = f.Add({1.5f, 0}, Big(id)); f.Open(); f.w.Submit(a, Attack("normal", kLeft)); f.At(1, 0, kDodge); f.To(6); CHECK(f.First() == HitOutcome::PerfectDodge && Near(f.Cut(40, a).x, third ? 20.0f : 16.0f)); }
        { Duel f({"boon_backstab"}); f.run.chapterId = chapter; const FighterId a = f.Add({1.5f, 0}, Big(id), kRight); f.Open(); CHECK(Near(f.Cut(5, a).x, third ? 16.0f : 12.5f)); }
        { Duel f({"boon_second_step"}); f.run.chapterId = chapter; const FighterId a = f.Add({1.5f, 0}, Big(id)); f.Open(); f.At(1, 0, kDodge); CHECK(Near(f.Cut(40, a).x, third ? 15.0f : 12.5f)); }
        { Duel f({"boon_last_ember"}); f.run.chapterId = chapter; f.run.health = 20; const FighterId a = f.Add({1.5f, 0}, Big(id)); f.Open(); CHECK(Near(f.Cut(5, a).x, now ? 15.6f : 18.0f)); }
    }
    const auto bare = [](std::string text) { if (const auto at = text.find("（对首领 "); at != std::string::npos) text.erase(at, text.find("）", at) + 3 - at); std::erase_if(text, [](char c) { return c >= '0' && c <= '9'; }); return text; };
    int changed = 0;
    Profile samurai = Samurai(); CHECK(RunDirector(Three().content, samurai).Begin("ch3", 1).ok);
    for (const BoonDef& b : Three().content.boons) {
        const std::string& text = BoonText(Three().content, samurai, b);
        CHECK(&text == (!b.thirdDescription.empty() ? &b.thirdDescription : !b.laterDescription.empty() ? &b.laterDescription : &b.description));
        if (b.thirdDescription.empty()) continue;
        ++changed; CHECK(bare(b.thirdDescription) == bare(b.description) && b.thirdDescription != b.description);
        const auto says = [&](const char* id, const char* after) { if (b.id == id) CHECK(text.find(after) != std::string::npos && b.description.find(after) == std::string::npos); };
        says("boon_shadow_counter", "伤害提高 100%"); says("boon_backstab", "伤害提高 60%"); says("boon_second_step", "伤害提高 50%"); says("boon_last_ember", "已损失生命的 7%");
    }
    CHECK(changed == 4);
    CHECK(Tells(Boon(Three().content, "boon_shadow_counter").thirdDescription, {1.5f, 100, 60}) && Tells(Boon(Three().content, "boon_backstab").thirdDescription, {60, 25, 80, 60}));
    CHECK(Tells(Boon(Three().content, "boon_second_step").thirdDescription, {0.03f, 0.5f, 50, 25, 0.5f}) && Tells(Boon(Three().content, "boon_last_ember").thirdDescription, {35, 7}));
}

// 影缝: once in ten seconds for a boss, however many bodies he has.
void OneBossTwoBodies() {
    for (const bool together : {true, false}) {
        FighterDef quick = Parrier(); quick.dodgeTicks = 10;
        Duel f({"boon_afterimage", "boon_shadow_stitch"}, quick); const FighterId a = f.Add({1.5f, 0}, Big("boss_a")), b = f.Add({-1.5f, 0}, Big("boss_b"), kRight); if (together) f.F(a).sharesWith = f.F(b).sharesWith = a; f.Open();
        const auto caught = [&](Tick dodge, FighterId who) { const float before = f.F(who).posture; f.At(dodge, 0, kDodge); f.Struck(dodge + 20, who); return f.F(who).posture > before; };
        CHECK(caught(10, a)); CHECK(caught(200, b) == !together); CHECK(!caught(400, a)); CHECK(caught(900, b));
    }
}

void AnsweringCut() {
    CHECK(Tells(Card("boon_answering_cut"), {Seconds(45), 50}));
    for (const bool owned : {true, false}) for (const Tick start : {45, 46}) {
        Duel f(owned ? Boons{"boon_answering_cut"} : Boons{}); const FighterId a = f.Add({1.5f, 0}, Big()); f.Open(); Parry(f, 10, a); CHECK(f.boons.Answers() == owned);
        CHECK(Near(f.Cut(10 + start + 1, a).x, owned && start == 45 ? 15.0f : 10.0f) && !f.boons.Answers());
        CHECK(Near(f.Cut(70, a).x, 10.0f));                                                // the first cut only
    }
    {   // one into the air uses it up; another parry renews it
        Duel f({"boon_answering_cut"}); const FighterId a = f.Add({1.5f, 0}, Big()); f.Open(); Parry(f, 10, a); f.At(25, 0, Attack("move_cut", kLeft)); CHECK(!f.boons.Answers());
        CHECK(Near(f.Cut(35, a).x, 10.0f)); Parry(f, 60, a); CHECK(Near(f.Cut(80, a).x, 15.0f));
    }
    {   // what is only blocked gives nothing; an arrow does
        Duel f({"boon_answering_cut"}); const FighterId a = f.Add({1.5f, 0}, Big()), archer = f.Add({8, 0.0f}); f.Open(); f.At(5, 0, kGuard); f.Struck(30, a); CHECK(f.First() == HitOutcome::Blocked && !f.boons.Answers());
        f.w.Submit(0, kDown); f.F(a).position = {1.5f, 3}; f.To(60); f.w.Submit(archer, Attack("shot", kLeft)); f.At(66, 0, kGuard); f.To(75); CHECK(f.boons.Answers());
    }
}

void SheathBreath() {
    CHECK(Tells(Card("boon_sheath_breath"), {12, 2, 4 * 2}));
    for (const bool owned : {true, false}) {                                               // the blade in front is parried, the one from behind kills him on the same tick: nothing heals the dead
        Duel f(owned ? Boons{"boon_sheath_breath"} : Boons{}); f.run.health = 5; const FighterId front = f.Add({1.5f, 0}, Big()), back = f.Add({-1.5f, 0}, Big(), kRight); f.Open();
        f.To(4); f.w.Submit(front, Attack("normal", kLeft)); f.w.Submit(back, Attack("normal", kRight)); f.At(8, 0, GuardAt(f, front)); f.To(10);
        CHECK(f.First() == HitOutcome::Parried && f.Me().phase == Phase::Dead && f.Me().health == 0.0f && f.run.health == 0.0f);
    }
    for (const bool owned : {true, false}) for (const float had : {50.0f, 95.0f}) {
        Duel f(owned ? Boons{"boon_sheath_breath"} : Boons{}); const FighterId a = f.Add({1.5f, 0}, Big()); f.Open(); f.Me().stamina = had; Parry(f, 10, a);
        CHECK(Near(f.Me().stamina, owned ? std::min(had + 12.0f, 100.0f) : had));
        f.At(40, 0, kGuard); f.To(54); const float before = f.Me().stamina; f.Struck(60, a); CHECK(f.First() == HitOutcome::Blocked && f.Me().stamina < before);
    }
    for (const float had : {88.0f, 89.0f}) for (const float health : {50.0f, 100.0f}) {     // what he has no room for heals him, four times in a room, and never beyond his health
        FighterDef calm = Parrier(); calm.staminaRegenPerSecond = 0; Duel f({"boon_sheath_breath"}, calm); f.run.health = health; const FighterId a = f.Add({1.5f, 0}, Big("enemy_x", 5000)); f.Open(); float now = health;
        for (int i = 0; i < 6; ++i) { f.To(4 + 40 * i); f.Me().stamina = had; Parry(f, 10 + 40 * i, a); if (had > 88.0f && health < 100.0f && i < 4) now += 2.0f; CHECK(Near(f.Me().health, now)); }
        f.Open(); f.To(f.w.Now() + 20); f.Me().stamina = had; Parry(f, f.w.Now() + 10, a); CHECK(Near(f.Me().health, now + (had > 88.0f && health < 100.0f ? 2.0f : 0.0f)));       // the next room
    }
}

void MoonPair() {
    CHECK(Tells(Card("boon_moon_pair"), {Seconds(90), 40}));
    for (const bool owned : {true, false}) for (const Tick later : {30, 90, 91}) {
        Duel f(owned ? Boons{"boon_moon_pair"} : Boons{}); const FighterId a = f.Add({1.5f, 0.5f}, Big()), b = f.Add({1.5f, -0.5f}, Big()); f.Open();
        Parry(f, 10, a); CHECK(Near(f.F(a).posture, 40.0f)); Parry(f, 10 + later, b);
        const float more = owned && later <= 90 ? 40.0f : 0.0f; CHECK(Near(f.F(a).posture, 40.0f + more) && Near(f.F(b).posture, 40.0f + more) && f.Count("parry_two_men") == (more > 0.0f));
    }
    {   // the same man twice is one man, and he counts from the second time on; when both have paid, the next two begin anew
        Duel f({"boon_moon_pair"}); const FighterId a = f.Add({1.5f, 0.5f}, Big()), b = f.Add({1.5f, -0.5f}, Big()); f.Open();
        Parry(f, 10, a); Parry(f, 80, a); CHECK(Near(f.F(a).posture, 80.0f)); Parry(f, 160, b); CHECK(Near(f.F(a).posture, 120.0f) && Near(f.F(b).posture, 80.0f));
        Parry(f, 190, a); CHECK(Near(f.F(a).posture, 160.0f) && Near(f.F(b).posture, 80.0f)); Parry(f, 220, b); CHECK(Near(f.F(a).posture, 200.0f) && Near(f.F(b).posture, 160.0f));
    }
    {   // two on the same tick
        Duel f({"boon_moon_pair"}); const FighterId a = f.Add({1.5f, 0.3f}, Big()), b = f.Add({1.5f, -0.3f}, Big()); f.Open();
        f.To(4); for (const FighterId id : {a, b}) f.w.Submit(id, Attack("normal", kLeft)); f.At(8, 0, kGuard); f.To(10); CHECK(Near(f.F(a).posture, 80.0f) && Near(f.F(b).posture, 80.0f));
    }
    {   // two bodies with one bar are two men, but the bar pays once
        Duel f({"boon_moon_pair"}); const FighterId a = f.Add({1.5f, 0.5f}, Big("boss_a")), b = f.Add({1.5f, -0.5f}, Big("boss_b")); f.F(a).sharesWith = f.F(b).sharesWith = a; f.Open();
        Parry(f, 10, a); Parry(f, 40, b); CHECK(Near(f.F(a).posture, 40.0f) && Near(f.F(b).posture, 80.0f) && f.Count("parry_two_men") == 0);
    }
    {   // it weighs on the first man and does not stop his blade, and it can break him; whoever has fallen meanwhile feels nothing
        for (const float had : {0.0f, 100.0f}) {
            FighterDef string = Big("enemy_x", 120); string.moves[0].unbroken = true; string.moves[1].startup = 60;
            Duel f({"boon_moon_pair"}); const FighterId a = f.Add({1.5f, 0.5f}, string), b = f.Add({1.5f, -0.5f}, Big()); f.Open(); Parry(f, 10, a); f.F(a).posture = had; f.At(20, a, Attack("heavy", {-1, 0}));
            Parry(f, 45, b); CHECK(f.F(a).phase == (had > 0.0f ? Phase::Broken : Phase::Startup)); CHECK(had > 0.0f || Near(f.F(a).posture, 40.0f));
        }
        Duel f({"boon_moon_pair"}); const FighterId a = f.Add({1.5f, 0.5f}, Big()), b = f.Add({1.5f, -0.5f}, Big()); f.Open(); Parry(f, 10, a); f.Kill(30, a); f.F(b).posture = 0; Parry(f, 60, b); CHECK(Near(f.F(b).posture, 80.0f) && f.F(a).phase == Phase::Dead);
    }
    {   // an arrow is not its archer
        Duel f({"boon_moon_pair"}); const FighterId a = f.Add({1.5f, 0.5f}, Big()), archer = f.Add({7, 0}, Big()); f.Open(); Parry(f, 10, a);
        f.To(40); f.w.Submit(archer, Attack("shot", kLeft)); f.At(48, 0, kGuard); f.To(56); CHECK(Near(f.F(a).posture, 40.0f) && f.F(archer).posture == 0.0f);
        f.w.Submit(0, kDown); Parry(f, 90, a); CHECK(Near(f.F(a).posture, 80.0f));
    }
}

void ArrowTurn() {
    enum Kind { kArrow, kBall, kRope };
    CHECK(Tells(Card("boon_arrow_turn"), {4}));                                             // 10 and 30 become 40 and 120
    for (const bool owned : {true, false}) for (const Kind kind : {kArrow, kBall, kRope}) for (const bool between : {false, true}) {
        FighterDef archer = Big(); if (kind == kBall) archer.moves[4].blockOnly = true; if (kind == kRope) archer.moves[4].damage = 0;
        Duel f(owned ? Boons{"boon_arrow_turn", "boon_spear_tip", "boon_rooted"} : Boons{}); const FighterId a = f.Add({7, 0}, archer), b = between ? f.Add({4, 0.1f}, Big()) : kNoFighter; f.Open();
        f.w.Submit(a, Attack("shot", kLeft)); f.At(9, 0, kGuard); HitOutcome what = HitOutcome::Miss; int hits = 0;
        for (; f.w.Now() < 40; f.w.Step(true)) for (const CombatEvent& e : f.w.Events()) { if (e.target == 0) what = e.outcome; hits += e.attacker == 0 && e.outcome == HitOutcome::Hit; }
        CHECK(what == (kind == kBall ? HitOutcome::Blocked : HitOutcome::Parried));
        const bool back = owned && kind == kArrow; const Fighter& struck = f.F(between ? b : a);
        CHECK(hits == static_cast<int>(back) && Near(struck.health, back ? 60.0f : 100.0f) && Near(struck.posture, back ? 120.0f : 0.0f));      // no bonus of his blade is on it: the spear tip would make it 54
        if (between) CHECK(f.F(a).health == 100.0f);
    }
    {   // a boss gets back what he has sent
        Duel f({"boon_arrow_turn"}); const FighterId a = f.Add({7, 0}, Big("boss_x")); f.Open(); f.w.Submit(a, Attack("shot", kLeft)); f.At(9, 0, kGuard); f.To(30); CHECK(Near(f.F(a).health, 90.0f) && Near(f.F(a).posture, 30.0f));
    }
    {   // whoever dies of it is his kill
        Duel f({"boon_arrow_turn", "boon_harvest_step"}); const FighterId a = f.Add({7, 0}); f.Open(); f.F(a).health = 5; f.w.Submit(a, Attack("shot", kLeft)); f.At(9, 0, kGuard); f.To(30); CHECK(f.F(a).phase == Phase::Dead);
        f.w.Submit(0, kDown); f.At(40, 0, kDodge); CHECK(f.Me().stamina == 100.0f);
    }
}

void MoonDebt() {
    for (const char* id : {"enemy_x", "boss_x"}) for (const float taken : {1.0f, 0.5f}) for (const bool owned : {true, false}) {
        Duel f(owned ? Boons{"boon_moon_debt"} : Boons{}); const FighterId a = f.Add({1.5f, 0}, Big(id, 200)); f.F(a).parryTaken = taken; f.Open(); Parry(f, 10, a);
        const float share = !owned ? 0.0f : id[0] == 'b' ? 16.0f : 150.0f; CHECK(Near(f.F(a).posture, (40.0f + share) * taken));
    }
    CHECK(Tells(Card("boon_moon_debt"), {Seconds(Window({"boon_moon_debt"})), 75, 8}));
    // With the samurai's own parry one is enough for whoever is no boss, at his full bar. Not for a veteran.
    const FighterDef samurai = HeroIn(Three().content, "ch3", Rank::Samurai);
    float parry = 0.0f;
    for (const MoveDef& move : samurai.moves) if (move.id == samurai.parryMove) parry = move.postureDamage;
    std::size_t men = 0;
    for (const char* file : {"enemies/chapter1.json", "enemies/chapter2.json", "enemies/chapter3.json"}) {
        const JsonValue json = Parse(ReadData(file));
        for (const JsonValue& one : json.Find("enemies")->array) { EnemyDef e; Good(LoadEnemy(one, e)); ++men; CHECK(parry + 0.75f * e.fighter.maxPosture > e.fighter.maxPosture); }
    }
    CHECK(men == Three().catalog.threatCosts.size());
}

void HalfMoon() {
    CHECK(Tells(Card("boon_half_moon"), {180}));                                            // Polar(78) is outside the 90 degrees of the blow itself; the edges of the half circle are below
    for (const float degrees : {88.0f, 125.0f}) { Duel f({"boon_half_moon"}); const FighterId a = f.Add({1.5f, 0}, Big("enemy_x", 50)), b = f.Add(Polar(degrees, 1.5f), Big()); f.Open(); f.F(a).posture = 20; Parry(f, 10, a); f.At(20, 0, Attack("move_heavy")); f.To(30); CHECK((f.F(b).health < 100.0f) == (degrees < 90.0f)); }
    const Vec2 side = Polar(78, 1.5f);
    for (const int how : {0, 1, 2, 3, 4}) {                                                   // broken by a parry; by something else; without the boon; a light cut; he lies too far away
        Duel f(how == 2 ? Boons{} : Boons{"boon_half_moon"}); const FighterId a = f.Add({1.5f, 0}, Big("enemy_x", 50)), b = f.Add(side, Big()); f.Open(); f.F(a).posture = 20;
        if (how == 1) f.w.Break(kNoFighter, a, 120, "misfire"); else Parry(f, 10, a);
        f.To(12); CHECK(f.F(a).phase == Phase::Broken); if (how == 4) f.F(a).position = {5, 0};
        f.At(20, 0, Attack(how == 3 ? "move_cut" : "move_heavy")); f.To(30);
        CHECK((f.F(b).health < 100.0f) == (how == 0) && (f.F(a).health < 100.0f) == (how != 4));
        if (how == 0) CHECK(Near(f.F(b).health, 40.0f)); if (how == 1 || how == 2) CHECK(f.F(a).health > 55.0f);      // twice as strong, for everybody whom it reaches
    }
    {   // when he is up again it is over
        FighterDef quick = Big("enemy_x", 50); quick.brokenTicks = 20; Duel f({"boon_half_moon"}); const FighterId a = f.Add({1.5f, 0}, quick), b = f.Add(side, Big()); f.Open(); f.F(a).posture = 20; Parry(f, 10, a); f.To(50);
        CHECK(f.F(a).phase != Phase::Broken); f.w.Break(kNoFighter, a, 120, "misfire"); f.At(60, 0, Attack("move_heavy")); f.To(70); CHECK(f.F(b).health == 100.0f && f.F(a).health < 100.0f);
    }
    {   // both bodies of one boss are broken by the parry of either
        Duel f({"boon_half_moon"}); const FighterId a = f.Add({-1.5f, 0}, Big("boss_a", 50), kRight), twin = f.Add({1.5f, 0}, Big("boss_b", 50)), b = f.Add(side, Big()); f.F(a).sharesWith = f.F(twin).sharesWith = a; f.Open(); f.F(a).posture = 20;
        Parry(f, 10, a); f.w.Break(kNoFighter, twin, 120, "shared"); f.At(24, 0, Attack("move_heavy")); f.To(34); CHECK(Near(f.F(b).health, 40.0f) && f.F(twin).health < 100.0f && f.F(twin).health > 55.0f);        // as wide against a boss, but no stronger
    }
    {   // the first of two men, broken by the second, was broken by a parry
        Duel f({"boon_half_moon", "boon_moon_pair"}); const FighterId a = f.Add({1.5f, 0}, Big("enemy_x", 100)), c = f.Add({-1.5f, 0}, Big(), kRight), b = f.Add(side, Big()); f.Open(); Parry(f, 10, a); f.F(a).posture = 80; Parry(f, 40, c);
        CHECK(f.F(a).phase == Phase::Broken); f.At(54, 0, Attack("move_heavy")); f.To(64); CHECK(f.F(b).health < 100.0f);
    }
}

void RedEdge() {
    CHECK(Tells(Card("boon_red_edge"), {35, 80}));
    for (const float health : {35.0f, 35.5f}) for (const Boons& owned : {Boons{}, Boons{"boon_red_edge"}, Boons{"boon_red_edge", "boon_moon_debt"}}) {
        Duel f(owned); f.run.health = health; const FighterId a = f.Add({1.5f, 0}, Big("enemy_x", 400)); f.Open(); Parry(f, 10, a);
        const bool red = !owned.empty() && health <= 35.0f; CHECK(Near(f.F(a).posture, 40.0f * (red ? 1.8f : 1.0f) + (owned.size() == 2 ? 300.0f : 0.0f)));       // the share of the bar is not multiplied
    }
}

// Walks up and down until he has gone `metres`, and says on which tick the ward was there.
Tick March(Duel& f, float metres) {
    float gone = 0.0f;
    while (gone < metres && !f.boons.PacedOut()) { const Vec2 before = f.Me().position; f.w.Submit(0, Walk(static_cast<int>(gone / 3.0f) % 2 == 0 ? kUp : kUp * -1.0f)); f.w.Step(true); gone += Length(f.Me().position - before); }
    return f.boons.PacedOut() ? f.w.Now() : 0;
}
void ThirtySeven() {
    CHECK(Tells(Card("boon_thirty_seven"), {37, 2}));
    {   // twice in a room, then nobody counts any more; the next room begins anew, and what he brought with him is one of its two
        Duel f({"boon_thirty_seven"}); const FighterId a = f.Add({1.5f, -20}); f.Open();
        for (int room = 0; room < 2; ++room) {
            for (int i = 0; i < 2; ++i) { CHECK(March(f, 37.2f) > 0); f.F(a).position = f.Me().position + Vec2{1.5f, 0}; const float before = f.Me().health; f.Struck(f.w.Now() + 8, a); CHECK(f.Me().health == before && f.Me().health > 0.0f && !f.boons.PacedOut()); f.F(a).position = {1.5f, -20}; f.To(f.w.Now() + 10); }
            CHECK(March(f, 80) == 0 && f.boons.Paces() == 0.0f); f.F(a).position = f.Me().position + Vec2{1.5f, 0}; const float before = f.Me().health; f.Struck(f.w.Now() + 8, a); CHECK(f.Me().health == before - 10.0f);
            f.F(a).position = {1.5f, -20}; f.To(f.w.Now() + 40); f.Open();
        }
        f.run.paces = 37.0f; f.Open(); CHECK(f.boons.PacedOut());
        f.F(a).position = f.Me().position + Vec2{1.5f, 0}; f.Struck(f.w.Now() + 8, a); f.F(a).position = {1.5f, -20}; f.To(f.w.Now() + 10); CHECK(March(f, 37.2f) > 0); f.F(a).position = f.Me().position + Vec2{1.5f, 0}; f.Struck(f.w.Now() + 8, a); CHECK(!f.boons.PacedOut() && March(f, 80) == 0);
    }
    {   // what he parries leaves it to him
        Duel f({"boon_thirty_seven"}); const FighterId a = f.Add({1.5f, 0}, Big()); f.run.paces = 37.0f; f.Open(); Parry(f, 10, a); CHECK(f.boons.PacedOut());
    }
    {
        Duel f({"boon_thirty_seven"}); const FighterId a = f.Add({1.5f, -20}); f.Open(); CHECK(March(f, 36.8f) == 0 && f.boons.Paces() > 0.98f); CHECK(March(f, 0.4f) > 0 && f.boons.Paces() == 1.0f);
        f.F(a).position = f.Me().position + Vec2{1.5f, 0}; f.Struck(f.w.Now() + 8, a); CHECK(f.First() == HitOutcome::Hit && f.Me().health == 100.0f && f.Me().posture == 0.0f && f.Me().phase != Phase::Stagger && !f.boons.PacedOut() && f.boons.Paces() < 0.01f);
        f.Struck(f.w.Now() + 10, a); CHECK(f.Me().health == 90.0f); CHECK(March(f, 36.8f) == 0 && March(f, 0.4f) > 0);
        f.At(f.w.Now() + 1, 0, kGuard); f.To(f.w.Now() + 12);                                // what he blocks uses it up as well
        f.F(a).position = f.Me().position + Vec2{1.5f, 0}; f.Struck(f.w.Now() + 8, a); CHECK(f.First() == HitOutcome::Blocked && f.Me().stamina == 100.0f && !f.boons.PacedOut());
        f.Open(); CHECK(March(f, 20) == 0); const float gone = f.boons.Paces(); f.Open(); CHECK(gone > 0.5f && f.boons.Paces() == gone);      // the next room goes on with it
        f.F(a).health = 0; f.To(f.w.Now() + 2); CHECK(March(f, 30) == 0 && Near(f.boons.Paces(), gone, 0.01f));      // where nobody is left to fight nobody counts
    }
    {   // without it nobody counts; neither a dodge nor a shove is a step, nor walking against a wall
        Duel off({}); off.Add({1.5f, -20}); off.Open(); CHECK(March(off, 40) == 0 && off.boons.Paces() == 0.0f);
        FighterDef leaper = Parrier(); leaper.dodgeDistance = 3.6f; Duel f({"boon_thirty_seven"}, leaper); f.Add({1.5f, -20}); f.Open(); for (Tick t = 1; t < 900; t += 30) { f.Me().stamina = 100; f.At(t, 0, kDodge); } CHECK(Length(f.Me().position) > 40.0f && f.boons.Paces() == 0.0f);
        f.Me().push = {60, 0}; f.Me().pushTicks = 20; f.To(f.w.Now() + 30); CHECK(f.boons.Paces() == 0.0f);
        for (int i = 0; i < 900; ++i) { f.w.Submit(0, Walk(kUp)); f.w.Step(false); } CHECK(f.boons.Paces() == 0.0f);
    }
    {   // beside the red bib: the one that comes back goes first
        Duel f({"boon_thirty_seven", "boon_jizo_bib"}); const FighterId a = f.Add({1.5f, -20}); f.Open(); CHECK(March(f, 37.2f) > 0 && f.boons.Warded()); f.F(a).position = f.Me().position + Vec2{1.5f, 0};
        f.Struck(f.w.Now() + 8, a); CHECK(!f.boons.PacedOut() && f.boons.Warded()); f.Struck(f.w.Now() + 10, a); CHECK(!f.boons.Warded() && f.Me().health == 100.0f); f.Struck(f.w.Now() + 10, a); CHECK(f.Me().health == 90.0f);
    }
}

void UnplanedStake() {
    CHECK(Tells(Card("boon_unplaned_stake"), {40}));
    for (const char* id : {"enemy_x", "boss_x"}) for (const int doing : {0, 1, 2, 3, 4}) {      // he stands; his blow is on its way; it falls; it is over; he guards. A boss breaks whom he catches at it
        FighterDef slow = Parrier(); slow.moves[0].startup = doing == 1 ? 30 : 1; slow.moves[0].active = doing == 2 ? 30 : 1; slow.moves[0].recovery = doing == 3 ? 30 : 1; slow.moves[0].cancelFrom = 0;
        Duel f({"boon_unplaned_stake"}, slow); const FighterId a = f.Add({1.5f, 0}, Enemy(id)); f.Open(); f.To(10); if (doing == 4) f.w.Submit(0, kGuard); else if (doing > 0) f.w.Submit(0, Attack("move_cut", kUp)); f.To(24);
        constexpr Phase kAt[] = {Phase::Idle, Phase::Startup, Phase::Active, Phase::Recovery, Phase::Guard};
        CHECK(f.Me().phase == kAt[doing]);
        f.Me().posture = 95; f.Struck(30, a); const bool falls = id[0] == 'b' && doing > 0 && doing < 4;
        CHECK((f.Me().phase == Phase::Broken) == falls); if (!falls) { CHECK(f.Me().posture == 0.0f && f.Me().stamina <= 60.0f); continue; }
        while (f.Me().phase == Phase::Broken) f.w.Step(true);                              // it is still to come: nothing has been used up
        f.Me().posture = 95; f.Struck(f.w.Now() + 30, a); CHECK(f.Me().phase != Phase::Broken && f.Me().posture == 0.0f);
    }
    for (const bool owned : {true, false}) {
        Duel f(owned ? Boons{"boon_unplaned_stake"} : Boons{}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.Me().posture = 69; f.Struck(10, a); CHECK(Near(f.Me().posture, 99.0f) && f.Me().stamina == 100.0f);       // not yet
        f.Struck(40, a); CHECK((f.Me().phase == Phase::Broken) != owned && Near(f.Me().health, 80.0f)); if (!owned) continue;
        CHECK(f.Me().posture == 0.0f && f.Me().stamina == 60.0f && f.Me().phase != Phase::Stagger && f.First() == HitOutcome::Hit);
        f.Me().posture = 90; f.Struck(60, a); CHECK(f.Me().phase == Phase::Broken);          // the first one only
        f.Open(); f.Me().phase = Phase::Idle; f.Me().posture = 90; f.Me().stamina = 30; f.Struck(200, a); CHECK(f.Me().phase != Phase::Broken && f.Me().stamina == 0.0f);          // the next room; what he has not got is not asked of him
    }
    for (const bool owned : {true, false}) {                                               // behind the guard: out of breath, or the bar is full
        for (const bool breath : {true, false}) {
            Duel f(owned ? Boons{"boon_unplaned_stake"} : Boons{}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.At(2, 0, kGuard); if (breath) f.Me().posture = 90; else f.Me().stamina = 20;
            f.Struck(30, a); CHECK(f.Me().phase == (owned ? Phase::Guard : Phase::Broken) && f.Me().health == 100.0f && Near(f.Me().stamina, breath ? (owned ? 60.0f : 70.0f) : 0.0f)); if (owned) CHECK(f.Me().posture == 0.0f);
        }
        Duel f(owned ? Boons{"boon_unplaned_stake"} : Boons{}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.At(2, 0, kGuard); f.Me().posture = 90; f.Struck(30, a, "undodgeable"); CHECK(f.Me().phase == Phase::Guard && Near(f.Me().posture, 99.0f));       // that never breaks a guard, so nothing is spent
        f.To(60); f.w.Submit(0, kDown); f.To(62); f.Struck(70, a); CHECK((f.Me().phase == Phase::Broken) != owned);
    }
    {   // a ward takes the blow before there is a break to be spared; a blow that kills, kills
        Duel f({"boon_unplaned_stake", "boon_jizo_bib"}); const FighterId a = f.Add({1.5f, 0}); f.Open(); f.Me().posture = 90; f.Struck(10, a); CHECK(f.Me().posture == 90.0f && f.Me().stamina == 100.0f); f.Struck(20, a); CHECK(f.Me().posture == 0.0f && f.Me().stamina == 60.0f);
        Duel g({"boon_unplaned_stake"}); const FighterId b = g.Add({1.5f, 0}); g.run.health = 5; g.Open(); g.Me().posture = 90; g.Struck(10, b); CHECK(g.Me().phase == Phase::Dead && g.Me().stamina == 100.0f);
    }
}

void WhatIsWritten() {
    const Boons order{"boon_clean_edge", "boon_answering_cut", "boon_sheath_breath", "boon_moon_pair", "boon_arrow_turn", "boon_still_water", "boon_moon_debt", "boon_half_moon", "boon_red_edge", "boon_thirty_seven", "boon_unplaned_stake"};
    const std::vector<BoonDef>& all = Three().content.boons;
    CHECK(all.size() == 42 && ImplementedBehaviours().size() >= 42);
    for (std::size_t i = 0; i < order.size() && i + 31 < all.size(); ++i) {
        const BoonDef& b = all[31 + i];
        CHECK(b.id == order[i] && b.behaviour == ImplementedBehaviours()[31 + i] && b.minRank == Rank::Samurai && b.fromChapterId == "ch3" && b.mods.empty() && b.requires_.empty());
        CHECK(b.school == (i < 8 ? "月刃" : i == 8 ? "怨火" : "地藏") && (b.rarity == 3) == (i > 8));
    }
}

}  // namespace

int main() {
    WhatIsWritten(); TheWindow(); AfterTheParry(); LongerAndHeavier(); OtherNumbers(); OneBossTwoBodies(); AnsweringCut(); SheathBreath(); MoonPair(); ArrowTurn(); MoonDebt(); HalfMoon(); RedEdge(); ThirtySeven(); UnplanedStake();
    return Report("combat_boons_ch3");
}
