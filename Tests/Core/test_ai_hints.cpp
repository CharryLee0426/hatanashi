// What the player is told about each enemy must be true: every piece of advice in a counterHint works, and every mistake it
// warns about costs health. Each check names the words it stands for, so whoever rewrites a hint finds the test to change.
#include "Bots.h"
using namespace room;

namespace {

void Says(const std::string& id, const char* words) {
    const bool found = Enemy(id).counterHint.find(words) != std::string::npos;
    CHECK(found);
    if (!found) std::printf("  the hint for %s no longer says: %s\n", id.c_str(), words);
}

// How often one kind of attack hits a hero who follows `bot`. He cannot die or stay staggered, so every attack counts.
struct Tally { int attacks = 0, hits = 0; double Share() const { return attacks ? 100.0 * hits / attacks : 0.0; } };
Tally Provoke(const std::string& id, const std::string& move, float distance, const std::function<Command(Sim&, const Fighter&)>& bot) {
    Tally tally;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        FighterDef hero = HeroOf(Rank::Ashigaru, 1.0e5f); hero.staggerTicks = 1;
        Sim s(seed, 1, hero); s.edge = 500; s.AddEnemy(id, {distance, 0});
        for (int i = 0; i < 40 * 60; ++i) {
            s.world.FindMutable(s.player)->stamina = 100;
            s.Step(bot(s, *s.world.Find(1)));
            const Fighter& foe = *s.world.Find(1);
            tally.attacks += Starts(foe) && MoveOf(foe)->id == move;
            for (const CombatEvent& e : s.world.Events()) tally.hits += e.target == s.player && e.moveId == move && e.damage > 0;
        }
        const Fighter& foe = *s.world.Find(1);
        tally.attacks -= Attacking(foe) && foe.phase == Phase::Startup && MoveOf(foe)->id == move;          // the clock ran out before this one could land
    }
    CHECK(tally.attacks >= 40);
    return tally;
}
void Print(const char* what, const Tally& t) { std::printf("  %-44s %4d attacks, %5.1f%% hit\n", what, t.attacks, t.Share()); }

// ---- Swarmer ----------------------------------------------------------------------------------------------------------

// Three swarmers stand right around a hero who has no time to dodge. For six seconds he either stays where he is or walks
// away from the middle of the group. Returns the health he loses, and how many attacks begin behind his back.
struct Ring { float lost = 0; int behind = 0; };
Ring Surrounded(bool stepsOut) {
    Ring ring;
    for (std::uint64_t seed = 1; seed <= 100; ++seed) {
        Sim s(seed, 2, HeroOf(Rank::Peasant, 1000)); s.AddRing({kSwarmer, kSwarmer, kSwarmer}, 1.8f);
        for (int i = 0; i < 6 * 60; ++i) {
            Vec2 middle;
            for (const Actor& a : s.enemies) middle = middle + s.world.Find(a.id)->position * (1.0f / 3.0f);
            s.Step(stepsOut ? Run(Normalized(s.Hero().position - middle)) : Run({}));
            const Vec2 watched = Nearest(s)->position - s.Hero().position;
            for (const Actor& a : s.enemies) { const Fighter& f = *s.world.Find(a.id); ring.behind += Starts(f) && Dot(f.position - s.Hero().position, watched) < 0; }
        }
        ring.lost += (1000 - s.Hero().health) / 100;
    }
    return ring;
}

void SwarmerHint() {
    const std::vector<std::string> mob = {kSwarmer, kSwarmer, kSwarmer};
    Says(kSwarmer, "轮着上，有时两人一齐砍来");
    int atOnce[4] = {}, starts[3] = {};
    for (std::uint64_t seed = 1; seed <= 30; ++seed) {
        Sim s(seed, 2, HeroOf(Rank::Peasant, 1.0e5f)); s.AddRing(mob, 6.0f);
        for (int i = 0; i < 40 * 60; ++i) {
            s.Step({});
            int n = 0;
            for (const Actor& a : s.enemies) { const Fighter& f = *s.world.Find(a.id); n += Attacking(f); starts[a.id - 1] += Starts(f); }
            ++atOnce[n];
        }
    }
    std::printf("  swarmers attacking at once: one %d, two %d, three %d ticks; attacks each %d %d %d\n", atOnce[1], atOnce[2], atOnce[3], starts[0], starts[1], starts[2]);
    CHECK(atOnce[3] == 0 && atOnce[2] > 0 && atOnce[2] < atOnce[1]);
    for (const int n : starts) CHECK(n * 4 > (starts[0] + starts[1] + starts[2]));             // nobody only watches

    Says(kSwarmer, "收刀都慢"); Says(kSwarmer, "先躲开，再趁他们收刀还手");
    const Score wait = Play(mob, PunishRecovery, 60, 90), swing = Play(mob, Mash, 60, 90);
    Show("3 swarmers, dodge and answer", wait); Show("3 swarmers, keep swinging", swing);
    CHECK(wait.wins == 60 && wait.lost < swing.lost * 0.4f);

    Says(kSwarmer, "被围住就往外退");
    const Ring stay = Surrounded(false), leave = Surrounded(true);
    std::printf("  surrounded: health lost %.1f in the middle, %.1f on the way out; attacks from behind %d and %d\n", static_cast<double>(stay.lost), static_cast<double>(leave.lost), stay.behind, leave.behind);
    CHECK(leave.lost < stay.lost * 0.5f && leave.behind * 2 < stay.behind);
}

// ---- Spear wall ----------------------------------------------------------------------------------------------------------

void SpearWallHint() {
    Says(kSpear, "正面架着枪，刀砍不进去");
    {   // It may not attack, so it only guards.
        Sim s(4, 0, HeroOf(Rank::Peasant)); s.AddEnemy(kSpear, {2.5f, 0});
        int blocked = 0;
        for (int i = 0; i < 10 * 60; ++i) {
            const Fighter& wall = *s.world.Find(1);
            s.Step(blocked < 5 ? Assault(s, wall) : Command{});
            for (const CombatEvent& e : s.world.Events()) { CHECK(e.outcome == HitOutcome::Blocked); ++blocked; }
            CHECK((i < 5 || wall.phase == Phase::Guard) && wall.health == wall.def.maxHealth);
        }
        CHECK(blocked == 5);
    }

    Says(kSpear, "他转身慢");
    for (const float degrees : {60.0f, 90.0f, 120.0f}) {       // at the rate its data gives, also behind the guard
        Sim s(4, 0, HeroOf(Rank::Peasant)); s.AddEnemy(kSpear, {2.5f, 0});
        for (int i = 0; i < 60; ++i) s.Step({});
        const Fighter& wall = *s.world.Find(1);
        const float turn = degrees * 0.01745329f, x = std::cos(turn), y = std::sin(turn);
        const Vec2 before = wall.facing, spot = wall.position + Vec2{before.x * x - before.y * y, before.x * y + before.y * x} * 2.5f;
        int ticks = 0;
        s.world.SetTransform(s.player, spot, {1, 0});
        for (; ticks < 600 && Dot(wall.facing, Normalized(s.Hero().position - wall.position)) < 0.995f; ++ticks) { s.world.SetTransform(s.player, spot, {1, 0}); s.Step({}); }
        const float rate = degrees / static_cast<float>(ticks) * 60.0f, given = wall.def.turnDegreesPerSecond;
        std::printf("  spear wall turns %3.0f degrees in %d ticks: %.0f degrees per second, its data says %.0f\n", static_cast<double>(degrees), ticks, static_cast<double>(rate), static_cast<double>(given));
        CHECK(rate > given * 0.95f && rate < given * 1.15f && given < HeroOf(Rank::Peasant).turnDegreesPerSecond / 4);
    }

    {   // No shortcut either: raising the guard and starting a thrust must not turn it faster than that.
        const float most = std::cos(Enemy(kSpear).fighter.turnDegreesPerSecond / 60.0f * 0.01745329f) - 0.00001f;
        int raised = 0, thrusts = 0;
        for (std::uint64_t seed = 1; seed <= 10; ++seed) {
            Sim s(seed, 2, HeroOf(Rank::Peasant, 1.0e5f)); s.AddEnemy(kSpear, {5, 0});
            for (int i = 0; i < 60 * 60; ++i) {
                const Vec2 before = s.world.Find(1)->facing;
                const Phase was = s.world.Find(1)->phase;
                s.Step(i / 240 % 2 ? Run(Side(Normalized(s.world.Find(1)->position - s.Hero().position)) * 0.5f) : Command{});
                const Fighter& wall = *s.world.Find(1);
                const bool raises = wall.phase == Phase::Guard && was != Phase::Guard;
                raised += raises; thrusts += Starts(wall);
                if (raises || wall.phase == Phase::Guard || Attacking(wall)) CHECK(Dot(before, wall.facing) >= most);
            }
        }
        CHECK(raised >= 50 && thrusts >= 50);
    }

    Says(kSpear, "只会往正前方捅");
    Sim w(4, 2, HeroOf(Rank::Peasant)); w.AddEnemy(kSpear, {2.0f, 0});
    for (int i = 0; i < 20 * 60; ++i) {
        const Fighter& wall = *w.world.Find(1);
        w.world.SetTransform(w.player, wall.position + Side(wall.facing) * 1.5f, {1, 0});
        w.Step({});
    }
    CHECK(w.Hero().health == 100);
    for (int i = 0; i < 20 * 60 && w.Hero().health == 100; ++i) w.Step({});                    // but it does turn to a hero who stands still
    CHECK(w.Hero().health < 100);

    Says(kSpear, "绕到侧面或背后再动手");
    const Score front = Play({kSpear, kSpear}, Mash, 60, 60), flank = Play({kSpear, kSpear}, TakeFlank, 60, 60);
    Show("2 spears, from the front", front); Show("2 spears, from the flank", flank);
    CHECK(flank.wins == 60 && flank.lost < front.lost * 0.4f);
}

// ---- Charger ---------------------------------------------------------------------------------------------------------------

bool Rushing(const Fighter& f) { const MoveDef* m = MoveOf(f); return m && m->telegraph == Telegraph::Charge && (f.phase == Phase::Startup || f.phase == Phase::Active); }

void ChargerHint() {
    const std::string rush = "move_charger_rush";
    const auto stroll = [](Sim& s, const Fighter& c) { return Run(Side(Normalized(c.position - s.Hero().position))); };

    Says(kCharger, "他沉肩时方向就定死了");
    for (std::uint64_t seed = 1; seed <= 20; ++seed) {
        Sim s(seed, 1, HeroOf(Rank::Peasant, 1.0e5f)); s.edge = 500; s.AddEnemy(kCharger, {4.5f, 0});
        Vec2 line;
        for (int i = 0; i < 30 * 60; ++i) {
            const Fighter& c = *s.world.Find(1);
            const bool before = Rushing(c);
            s.Step(stroll(s, c));
            if (Rushing(c) && before) CHECK(Dot(c.facing, line) > 0.9999f);
            line = c.facing;
        }
    }

    Says(kCharger, "这时往旁边走开就行");
    const Tally still = Provoke(kCharger, rush, 4.5f, [](Sim&, const Fighter&) { return Run({}); });
    const Tally early = Provoke(kCharger, rush, 4.5f, [](Sim& s, const Fighter& c) { return Rushing(c) ? Run(AwayFromLine(s, c)) : Run({}); });
    const Tally walking = Provoke(kCharger, rush, 4.5f, [&](Sim& s, const Fighter& c) { return Rushing(c) ? Run(AwayFromLine(s, c)) : stroll(s, c); });
    Print("charger, stand still", still); Print("charger, walk aside as he lowers his shoulder", early); Print("charger, the same out of a stroll", walking);
    CHECK(still.Share() > 99 && early.Share() < 2 && walking.Share() < 2);        // the last charge may be cut off by the clock

    Says(kCharger, "等他冲起来，走已经来不及，得闪避");
    const auto runs = [](const Fighter& c) { return Rushing(c) && c.phase == Phase::Active; };
    const Tally late = Provoke(kCharger, rush, 4.5f, [&](Sim& s, const Fighter& c) { return runs(c) ? Run(AwayFromLine(s, c)) : Run({}); });
    const Tally dodge = Provoke(kCharger, rush, 4.5f, [&](Sim& s, const Fighter& c) { return runs(c) ? Dodge(AwayFromLine(s, c)) : Run({}); });
    Print("charger, walk aside once he runs", late); Print("charger, dodge aside once he runs", dodge);
    CHECK(late.Share() > 90 && dodge.Share() < 2);

    Says(kCharger, "别往后退");
    const Tally back = Provoke(kCharger, rush, 4.5f, [](Sim& s, const Fighter& c) { return Rushing(c) ? Run(Normalized(s.Hero().position - c.position)) : Run({}); });
    Print("charger, back away", back);
    CHECK(back.Share() > 60);

    Says(kCharger, "也别贴着他硬挡");
    const Tally guard = Provoke(kCharger, "move_charger_shove", 1.2f, [](Sim& s, const Fighter& c) {
        const Vec2 to = c.position - s.Hero().position;
        if (Length(to) <= 1.2f || Attacking(c)) return Guard(to);
        return s.Hero().phase == Phase::Guard ? Lower() : Run(Normalized(to));
    });
    Print("charger, hold guard next to him", guard);
    CHECK(guard.Share() > 80);

    Says(kCharger, "他冲过头收脚很慢，趁机砍他后背");
    const Score behind = Play({kCharger}, Sidestep, 60, 60), mash = Play({kCharger}, Mash, 60, 60);
    Show("charger, step aside and strike", behind); Show("charger, keep swinging", mash);
    CHECK(behind.wins == 60 && behind.lost < 1 && mash.lost > 20);

    Says(kCharger, "学会架枪后，也可以正面顶住他");
    const Score brace = Play({kCharger}, BraceForIt, 60, 60, 6.0f, 11.0f, Rank::Ashigaru);
    Show("charger, brace", brace);
    CHECK(brace.wins == 60 && brace.lost < 1 && brace.seconds < behind.seconds);
}

// ---- Archer ------------------------------------------------------------------------------------------------------------------

// Strafes around the archer at his favourite distance; `turns` decides what happens when the string goes still.
Tally UnderFire(bool turns) {
    float side = 1;
    bool was = false;
    return Provoke(kArcher, "move_archer_shot", 8.5f, [=](Sim& s, const Fighter& a) mutable {
        const bool drawn = Attacking(a) && a.phase == Phase::Startup;
        if (drawn && !was && turns) side = -side;
        was = drawn;
        const Vec2 to = a.position - s.Hero().position;
        return Run(Normalized(Side(Normalized(to)) * side + Normalized(to) * ((Length(to) - 8.5f) * 0.5f)));
    });
}

void ArcherHint() {
    Says(kArcher, "他站定瞄准时，弦一静就换个方向走");
    const Tally turn = UnderFire(true), keep = UnderFire(false), still = Provoke(kArcher, "move_archer_shot", 8.5f, [](Sim&, const Fighter&) { return Run({}); });
    Print("archer, turn when the string goes still", turn); Print("archer, keep going", keep); Print("archer, stand still", still);
    CHECK(turn.Share() < 5 && keep.Share() > 35 && still.Share() > 95);

    // He stands while he aims, his line is final once the string is still, and then he needs time for the next arrow.
    Says(kArcher, "射完要重新搭箭");
    {
        Sim s(3, 1, HeroOf(Rank::Peasant, 1.0e5f)); s.edge = 500; s.AddEnemy(kArcher, {8.5f, 0});
        Vec2 line, at;
        int last = -1000, shots = 0, shortest = 100000;
        for (int i = 0; i < 60 * 60; ++i) {
            const Fighter& a = *s.world.Find(1);
            const bool aiming = s.enemies[0].memory.mechanicState == "aim", drawn = Attacking(a);
            s.Step(Run(Side(Normalized(a.position - s.Hero().position))));
            if (aiming && s.enemies[0].memory.mechanicState == "aim") CHECK(Length(a.position - at) < 0.001f);
            if (drawn && Attacking(a)) CHECK(Dot(a.facing, line) > 0.9999f);
            line = a.facing; at = a.position;
            if (!s.world.Projectiles().empty() && s.world.Projectiles().back().from.x == s.world.Projectiles().back().position.x) { if (shots++) shortest = std::min(shortest, i - last); last = i; }
        }
        const float way = static_cast<float>(shortest) / 60.0f * HeroOf(Rank::Peasant).moveSpeed;
        std::printf("  archer: %d arrows, at least %d ticks apart, time to walk %.1f m\n", shots, shortest, static_cast<double>(way));
        CHECK(shots > 10 && way > 8.5f - 1.95f);
    }

    Says(kArcher, "趁这个空当贴上去");
    const std::vector<std::string> pair = {kArcher, kArcher};
    const Score close = Play(pair, CloseBetweenShots, 60, 60, 9.0f), straight = Play(pair, Mash, 60, 60, 9.0f), far = Play(pair, StayFar, 60, 60, 9.0f);
    Show("2 archers, close in between shots", close); Show("2 archers, walk straight in", straight); Show("2 archers, stay far", far);
    CHECK(close.wins == 60 && close.lost < straight.lost * 0.4f && far.wins == 0 && far.lost > 50);

    Says(kArcher, "贴近了他会跳开，落地就放一箭；跳两次便没了气力，只能跑");
    for (std::uint64_t seed = 1; seed <= 50; ++seed) {
        Sim s(seed, 2, HeroOf(Rank::Peasant, 1000)); s.edge = 500; s.AddEnemy(kArcher, {4, 0});
        const Fighter& archer = *s.world.Find(1);
        std::vector<int> hops, shots;
        for (int i = 0; i < 6 * 60; ++i) {
            const Phase before = archer.phase;
            s.Step(Run(Normalized(archer.position - s.Hero().position)));
            if (before != Phase::Dodge && archer.phase == Phase::Dodge) hops.push_back(i);
            if (before != Phase::Startup && Attacking(archer)) shots.push_back(i);
        }
        CHECK(hops.size() >= 2 && !shots.empty());
        if (hops.size() < 2 || shots.empty()) continue;
        CHECK(shots[0] > hops[0] && shots[0] - hops[0] <= archer.def.dodgeTicks + 4);
        CHECK(hops.size() == 2 || hops[2] - hops[1] > 2 * 60);
    }
    // With no room to land he gets no shot off.
    Sim s(4, 2, HeroOf(Rank::Peasant)); s.AddEnemy(kArcher, {1.5f, 0});
    for (int i = 0; i < 20 * 60; ++i) {
        const Fighter& archer = *s.world.Find(1);
        s.world.SetTransform(s.player, archer.position - Vec2{1.5f, 0}, {1, 0});
        s.Step({});
        CHECK(!Attacking(archer));
    }
}

}  // namespace

int main() {
    SwarmerHint();
    SpearWallHint();
    ChargerHint();
    ArcherHint();
    return Report("ai_hints");
}
