#pragma once
// The bounds of DESIGN.md 1.5 for numbers that come out of a few hundred players: a share is off by a few points by luck, and every room that is finished
// throws the dice again. So a bound counts as broken only when the number lies outside by more than two standard errors; the text says how far away each one is.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

// The build with the sanitizers looks for errors of memory in a few runs and proves no share; the other one does.
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define HATA_JUDGE_SLOW 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define HATA_JUDGE_SLOW 1
#endif

namespace judge {

#if defined(HATA_JUDGE_SLOW)
inline constexpr bool kIsSlow = true;
#else
inline constexpr bool kIsSlow = false;
#endif
inline constexpr double kErrors = 2;                                  // so many standard errors outside, and a bound is broken

inline double Share(double part, double whole) { return whole > 0 ? 100.0 * part / whole : 0.0; }
// The standard error, in points, of a share that is really `at` percent and was counted over `whole` cases.
inline double ErrorAt(double at, double whole) { return whole > 0 ? 100.0 * std::sqrt(std::max(at * (100.0 - at) / 10000.0, 0.25 / whole) / whole) : 100.0; }

// The bounds of one table. Each is asked for with what lies between it and the value, in standard errors: below -2 it is broken.
struct Judge {
    std::vector<std::string> broken;
    std::vector<std::pair<std::string, double>> values;
    std::string text;
    void Say(const std::string& what, double value, double least, double most, double errorLow, double errorHigh) {
        const double low = (value - least) / errorLow, high = (most - value) / errorHigh, room = std::min(low, high);
        char line[240];
        std::snprintf(line, sizeof line, "  %-34s %5.1f, may be %g to %g: %s\n", what.c_str(), value, least, most, room < -kErrors ? "BROKEN" : room < 0 ? "outside, but that can be luck" : room < kErrors ? "inside, but close" : "inside");
        text += line;
        if (room < -kErrors) broken.push_back(what);
        values.emplace_back(what, value);
    }
    void Percent(const std::string& what, double part, double whole, double least, double most) { Say(what, Share(part, whole), least, most, ErrorAt(least, whole), ErrorAt(most, whole)); }
    void Mean(const std::string& what, double value, double error, double least, double most) { Say(what, value, least, most, error, error); }
    // Quiet as long as it holds: there are many rooms and groups.
    void AtMost(const std::string& what, double part, double whole, double most) { if (Share(part, whole) > most) Percent(what, part, whole, 0, most); }
};

}  // namespace judge
