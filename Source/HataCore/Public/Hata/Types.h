#pragma once
// Shared vocabulary for the engine-independent core. Owner: integrator. Do not edit in feature branches.
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#ifndef HATACORE_API
#define HATACORE_API
#endif

namespace hata {

using Tick = std::int32_t;               // fixed 60 Hz simulation step
constexpr Tick kTicksPerSecond = 60;
constexpr float kFixedDt = 1.0f / 60.0f;

using FighterId = std::int32_t;
constexpr FighterId kNoFighter = -1;

struct Vec2 { float x = 0.0f; float y = 0.0f; };   // metres on the ground plane
inline Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
inline Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
inline Vec2 operator*(Vec2 a, float s) { return {a.x * s, a.y * s}; }
inline float Dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline float Length(Vec2 a) { return std::sqrt(Dot(a, a)); }
inline Vec2 Normalized(Vec2 a) { const float l = Length(a); return l > 1e-5f ? a * (1.0f / l) : Vec2{1.0f, 0.0f}; }

// The five ranks. Each unlocks one new combat decision (see Docs/ARCHITECTURE.md).
enum class Rank : std::uint8_t { Peasant, Ashigaru, Samurai, Hatamoto, Taisho };

// Deterministic across compilers and platforms; never use std::rand or <random> distributions in the core.
// The seed is mixed, because Next() walks the state in equal steps: seeds that lie one step apart would share one stream.
struct Rng {
    std::uint64_t state = 0x9E3779B97F4A7C15ull;
    explicit Rng(std::uint64_t seed = 1) : state(Mix(seed + 0xD1B54A32D192ED03ull)) {}
    std::uint64_t Next() { return Mix(state += 0x9E3779B97F4A7C15ull); }
    static std::uint64_t Mix(std::uint64_t z) {
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    std::uint32_t Below(std::uint32_t n) { return n ? static_cast<std::uint32_t>((Next() >> 32) % n) : 0u; }
    float Unit() { return static_cast<float>(Next() >> 40) * (1.0f / 16777216.0f); }   // [0,1)
};

struct Result {                           // the core reports failure by value: exceptions are disabled in UE
    bool ok = true;
    std::string error;
    static Result Fail(std::string e) { return {false, static_cast<std::string&&>(e)}; }
};

}  // namespace hata
