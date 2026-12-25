#include "RunShared.h"
#include <algorithm>

namespace hata {

namespace run_detail {

void SettlePause(Profile::ChapterTime& time, bool played) {
    (played ? time.activeSeconds : time.idleSeconds) += time.pendingActive;
    (played ? time.hiddenSeconds : time.idleSeconds) += time.pendingHidden;
    time.pendingActive = time.pendingHidden = 0.0;
}

void SettlePause(RunState& run, bool played) {
    if (!played) { run.pendingTicks = 0.0; return; }
    // The part of a tick that is left over waits for the next step, or a high frame rate would lose all of it.
    const double whole = std::floor(run.pendingTicks + 1e-6);
    run.activeTicks = static_cast<Tick>(std::min<double>(kMaxCount, run.activeTicks + whole));
    run.pendingTicks = std::max(0.0, run.pendingTicks - whole);
}

}  // namespace run_detail

void PlayClock::Tick(Profile& profile, std::string_view chapterId, double dt, bool anyInput, bool inHiddenRoom) {
    const double step = std::isfinite(dt) ? std::max(0.0, dt) : 0.0;
    // One step above the limit is a machine that slept, even when a key arrived with it.
    const bool played = anyInput && step <= kIdleAfterSeconds;
    const bool away = !played && profile.sinceInputSeconds + step > kIdleAfterSeconds;
    profile.sinceInputSeconds = anyInput ? 0.0 : std::min(kIdleAfterSeconds, profile.sinceInputSeconds + step);

    if (!chapterId.empty() && step > 0.0) {
        Profile::ChapterTime* time = nullptr;
        for (auto& t : profile.times) if (t.id == chapterId) time = &t;
        if (!time) { profile.times.emplace_back(); time = &profile.times.back(); time->id = chapterId; }
        if (!time->cleared) (inHiddenRoom ? time->pendingHidden : time->pendingActive) += step;   // the record is the first clear; replays must not change it
        if (profile.run.active && profile.run.chapterId == chapterId) profile.run.pendingTicks += step * kTicksPerSecond;
    }
    if (!played && !away) return;
    for (auto& t : profile.times) run_detail::SettlePause(t, played);   // a pause may have begun in another chapter
    run_detail::SettlePause(profile.run, played);
}

}  // namespace hata
