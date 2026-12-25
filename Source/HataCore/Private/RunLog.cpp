#include "Hata/RunLog.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace hata {

void RunLogger::Enter(const Profile& profile, bool resumed) {
    record_ = {};
    record_.chapterId = profile.run.chapterId;
    record_.roomId = profile.run.roomId;
    record_.risk = profile.run.risk;
    record_.group = profile.run.group;
    record_.run = profile.runs;
    record_.depth = profile.run.depth;
    record_.resumed = resumed;
    knowsHealth_ = false;
    open_ = profile.run.active && !profile.run.roomId.empty();
}

void RunLogger::Add(RoomTime kind, double seconds) {
    const bool sane = std::isfinite(seconds) && seconds > 0.0 && (seconds <= 60.0 || kind == RoomTime::Load);     // a frame of a minute is a machine that slept
    if (open_ && sane) record_.seconds[static_cast<std::size_t>(kind)] += seconds;
}

void RunLogger::Health(float now) {
    if (!open_ || !std::isfinite(now)) return;
    if (knowsHealth_) record_.healthLost += std::max(0.0f, health_ - now);
    health_ = now;
    knowsHealth_ = true;
}

void RunLogger::Settle(std::string_view end) {
    if (open_ && record_.end.empty()) record_.end = end;
}

std::string RunLogger::Leave(std::string_view end, std::string_view killedBy) {
    if (!open_) return {};
    if (record_.end.empty()) {
        record_.end = end;
        record_.killedBy = killedBy;
        if (end == "death") Health(0.0f);                        // the blow that killed him: the world stops before anybody asks for his health again
    }
    open_ = false;
    return RecordLine(record_);
}

std::string RecordLine(const RoomRecord& record) {
    std::string line;
    const auto key = [&](const char* name) { line += (line.empty() ? "{\"" : ",\"") + std::string(name) + "\":"; };
    const auto text = [&](const char* name, const std::string& value) {
        JsonValue json;
        json.kind = JsonValue::Kind::String;
        json.string = value;
        key(name);
        line += WriteJson(json, false);
    };
    // A tenth is all that anybody reads.
    const auto number = [&](const char* name, double value) {
        char digits[48];
        std::snprintf(digits, sizeof digits, "%.12g", std::round(value * 10.0) / 10.0);
        key(name);
        line += digits;
    };
    text("chapter", record.chapterId);
    number("run", record.run);
    number("depth", record.depth);
    text("room", record.roomId);
    number("group", record.group);
    text("risk", record.risk);
    constexpr const char* kKeys[] = {"fight", "talk", "choose", "walk", "load"};
    for (std::size_t i = 0; i < 5; ++i) number(kKeys[i], record.seconds[i]);
    number("healthLost", record.healthLost);
    text("end", record.end);
    text("killedBy", record.killedBy);
    if (record.resumed) {
        key("resumed");
        line += "true";
    }
    return line + "}";
}

}  // namespace hata
