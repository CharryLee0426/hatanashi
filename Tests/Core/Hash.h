#pragma once
// FNV-1a over the exact bits of a fight. Two runs that differ in the last bit of one number get different values.
#include "Hata/Combat.h"
#include <bit>

struct Hash {
    std::uint64_t value = 14695981039346656037ull;
    void Add(std::uint32_t x) { for (int i = 0; i < 4; ++i) value = (value ^ ((x >> (8 * i)) & 0xFFu)) * 1099511628211ull; }
    void Add(std::int32_t x) { Add(static_cast<std::uint32_t>(x)); }
    void Add(float x) { Add(std::bit_cast<std::uint32_t>(x)); }
    void Add(hata::Vec2 v) { Add(v.x); Add(v.y); }
    void Add(const std::string& text) { for (const char c : text) Add(static_cast<std::int32_t>(c)); }
};
