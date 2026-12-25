// Playtime record: pauses that turn out to be idle, the time of one run, hidden rooms, failed attempts and the frozen first clear.
#include "Shipped.h"
#include <limits>
using namespace shipped;

namespace {
bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }
const Profile::ChapterTime& Time(const Profile& p, std::string_view id) { for (const auto& t : p.times) if (t.id == id) return t; static const Profile::ChapterTime none; return none; }


void TestAPauseIsAllOrNothing() {
    Profile p; PlayClock c;
    c.Tick(p, "ch1", 1.0, true, false);
    c.Tick(p, "ch1", 60.0, false, false);                        // exactly at the limit it may still turn out to be play
    CHECK(Time(p, "ch1").activeSeconds == 1.0 && Time(p, "ch1").idleSeconds == 0.0 && Time(p, "ch1").pendingActive == 60.0);
    c.Tick(p, "ch1", 0.5, true, false);
    CHECK(Time(p, "ch1").activeSeconds == 61.5 && Time(p, "ch1").idleSeconds == 0.0 && Time(p, "ch1").pendingActive == 0.0);

    c.Tick(p, "ch1", 60.0, false, false);
    c.Tick(p, "ch1", 0.5, false, false);                         // over the limit: the first minute is idle as well
    CHECK(Time(p, "ch1").activeSeconds == 61.5 && Time(p, "ch1").idleSeconds == 60.5 && Time(p, "ch1").pendingActive == 0.0);
    c.Tick(p, "ch1", 100.0, false, false);
    c.Tick(p, "ch1", 0.5, true, false);                          // input ends the pause at once
    c.Tick(p, "ch1", 59.0, false, false);
    c.Tick(p, "ch1", 0.5, true, false);
    CHECK(Time(p, "ch1").activeSeconds == 121.5 && Time(p, "ch1").idleSeconds == 160.5);

    Profile q; PlayClock e;                                      // thirty breaks of ten minutes, one second of play before each
    for (int i = 0; i < 30; ++i) { e.Tick(q, "ch1", 1.0, true, false); for (int s = 0; s < 600; ++s) e.Tick(q, "ch1", 1.0, false, false); }
    CHECK(Time(q, "ch1").activeSeconds == 30.0 && Time(q, "ch1").idleSeconds == 18000.0);
}

void TestFrameRateDoesNotMatter() {
    for (const double fps : {1.0, 30.0, 60.0, 144.0}) {
        Profile p; PlayClock c;
        p.run.active = true; p.run.chapterId = "ch1";
        const auto idleFor = [&](int seconds) { for (int i = 0; i < static_cast<int>(fps) * seconds; ++i) c.Tick(p, "ch1", 1.0 / fps, false, false); };
        for (int i = 0; i < static_cast<int>(fps) * 10; ++i) c.Tick(p, "ch1", 1.0 / fps, true, false);
        idleFor(50);
        c.Tick(p, "ch1", 1.0 / fps, true, false);
        const double played = 60.0 + 1.0 / fps;
        CHECK(Near(Time(p, "ch1").activeSeconds, played) && Time(p, "ch1").idleSeconds == 0.0);
        CHECK(std::fabs(p.run.activeTicks + p.run.pendingTicks - played * kTicksPerSecond) < 1e-3 && p.run.pendingTicks < 1.0);
        idleFor(100);
        CHECK(Near(Time(p, "ch1").activeSeconds, played) && Near(Time(p, "ch1").idleSeconds, 100.0));
    }
    Profile p; PlayClock c;
    c.Tick(p, "ch1", 1.0, true, false);
    c.Tick(p, "ch1", 30.0, false, false);
    c.Tick(p, "ch1", 3600.0, true, false);                       // the machine slept, and a key woke it
    CHECK(Time(p, "ch1").activeSeconds == 1.0 && Time(p, "ch1").idleSeconds == 3630.0);
    for (const double dt : {0.0, -5.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) c.Tick(p, "ch1", dt, true, false);
    CHECK(Time(p, "ch1").activeSeconds == 1.0 && Time(p, "ch1").idleSeconds == 3630.0);
}

void TestHiddenAndChapters() {
    Profile p; PlayClock c;
    c.Tick(p, "ch1", 10.0, true, false);
    c.Tick(p, "ch1", 7.0, true, true);
    c.Tick(p, "ch1", 5.0, false, true);
    c.Tick(p, "ch1", 5.0, false, false);                         // one pause across a door is split between both
    c.Tick(p, "ch1", 1.0, true, false);
    CHECK(Time(p, "ch1").activeSeconds == 16.0 && Time(p, "ch1").hiddenSeconds == 12.0 && Time(p, "ch1").idleSeconds == 0.0);
    c.Tick(p, "ch1", 70.0, false, true);                         // idling in a hidden room is idle, not hidden time
    CHECK(Time(p, "ch1").activeSeconds == 16.0 && Time(p, "ch1").hiddenSeconds == 12.0 && Time(p, "ch1").idleSeconds == 70.0);
    c.Tick(p, "ch2", 3.0, true, false);
    CHECK(p.times.size() == 2 && Time(p, "ch2").activeSeconds == 3.0 && Time(p, "ch1").activeSeconds == 16.0);
    c.Tick(p, "ch1", 5.0, false, false);
    c.Tick(p, "", 50.0, false, false);                           // not recorded, but it still counts towards being idle
    c.Tick(p, "ch2", 20.0, false, false);
    CHECK(p.times.size() == 2 && Time(p, "ch2").activeSeconds == 3.0 && Time(p, "ch2").idleSeconds == 20.0 && Time(p, "ch1").idleSeconds == 75.0);
}

void TestPendingSurvivesSaving() {
    for (const double afterwards : {20.0, 40.0}) for (const bool reload : {false, true}) {
        Profile p; PlayClock first, second;
        p.run.active = true; p.run.chapterId = "ch1";
        first.Tick(p, "ch1", 1.0, true, false);
        first.Tick(p, "ch1", 20.0, false, false);
        first.Tick(p, "ch1", 10.0, false, true);
        if (reload) { Profile q; CHECK(LoadProfile(SaveProfile(p), q).ok); p = q; }
        (reload ? second : first).Tick(p, "ch1", afterwards, false, false);   // 50 seconds away in all, or 70
        (reload ? second : first).Tick(p, "ch1", 1.0, true, false);
        const Profile::ChapterTime& t = Time(p, "ch1");
        const bool played = afterwards == 20.0;
        CHECK(t.activeSeconds == (played ? 42.0 : 2.0) && t.hiddenSeconds == (played ? 10.0 : 0.0) && t.idleSeconds == (played ? 0.0 : 70.0));
        CHECK(p.run.activeTicks == (played ? 52 : 2) * kTicksPerSecond);
    }
}

void TestTimeOfOneRun(const RunContent& content) {
    Profile p; PlayClock c; RunDirector d(content, p);
    for (int i = 1; i <= 5; ++i) {
        d.Begin("ch1", 1);
        c.Tick(p, "ch1", 50.0, true, false);
        CHECK(d.Die("enemy_archer").activeTicks == 50 * kTicksPerSecond && p.lastRun.activeTicks == 50 * kTicksPerSecond && Time(p, "ch1").activeSeconds == 50.0 * i);
    }
    // Hidden rooms are part of the run although the record leaves them out. The hub and another chapter are not.
    c.Tick(p, "ch1", 9.0, true, false);
    d.Begin("ch1", 1);
    c.Tick(p, "ch1", 10.0, true, false); c.Tick(p, "ch1", 5.0, true, true); c.Tick(p, "", 7.0, true, false); c.Tick(p, "ch2", 7.0, true, false);
    CHECK(d.Die("enemy_archer").activeTicks == 15 * kTicksPerSecond);
    // Dying during a short pause counts it for the run. A pause that was already too long does not count.
    d.Begin("ch1", 1); c.Tick(p, "ch1", 10.0, true, false); c.Tick(p, "ch1", 4.0, false, false);
    CHECK(d.Die("enemy_archer").activeTicks == 14 * kTicksPerSecond && Time(p, "ch1").pendingActive == 4.0);
    c.Tick(p, "ch1", 600.0, false, false);                       // the player had left: for the record the whole pause is idle
    CHECK(Time(p, "ch1").pendingActive == 0.0 && Time(p, "ch1").activeSeconds == 279.0 && Time(p, "ch1").idleSeconds == 604.0);
    d.Begin("ch1", 1); c.Tick(p, "ch1", 10.0, true, false); c.Tick(p, "ch1", 90.0, false, false);
    CHECK(d.Die("enemy_archer").activeTicks == 10 * kTicksPerSecond);
}

void TestRetriesCountAndClearFreezes(const RunContent& content) {
    Profile p; PlayClock c; RunDirector d(content, p);
    for (int i = 0; i < 3; ++i) { d.Begin("ch1", 1); c.Tick(p, "ch1", 40.0, true, false); d.Die("enemy_archer"); }
    CHECK(Time(p, "ch1").activeSeconds == 120.0 && Time(p, "ch1").attempts == 3 && !Time(p, "ch1").cleared);
    d.Begin("ch1", 1);
    c.Tick(p, "ch1", 30.0, true, false);
    c.Tick(p, "ch1", 2.0, false, false);                         // the last seconds before the boss falls belong to the record
    while (!d.Doors().empty()) d.Enter(d.Doors()[0].roomId);
    const RunSummary won = d.DefeatBoss();
    CHECK(won.victory && won.activeTicks == 32 * kTicksPerSecond && Time(p, "ch1").attempts == 4 && Time(p, "ch1").cleared);
    CHECK(Time(p, "ch1").activeSeconds == 152.0 && Time(p, "ch1").pendingActive == 0.0);
    c.Tick(p, "ch1", 500.0, false, false);
    d.Begin("ch1", 2); c.Tick(p, "ch1", 50.0, true, false); c.Tick(p, "ch1", 500.0, false, false);
    CHECK(d.Die("enemy_archer").activeTicks == 50 * kTicksPerSecond);   // a replay still has a time of its own
    CHECK(Time(p, "ch1").activeSeconds == 152.0 && Time(p, "ch1").idleSeconds == 0.0 && Time(p, "ch1").attempts == 4);   // the first-clear record stands
}
}  // namespace

int main() {
    const RunContent content = Content();
    TestAPauseIsAllOrNothing();
    TestFrameRateDoesNotMatter();
    TestHiddenAndChapters();
    TestPendingSurvivesSaving();
    TestTimeOfOneRun(content);
    TestRetriesCountAndClearFreezes(content);
    return Report("run_clock");
}
