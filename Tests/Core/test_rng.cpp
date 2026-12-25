// The random streams of the core. Everything that compares many seeds rests on neighbouring seeds being unrelated.
#include "Check.h"
#include "Hata/Types.h"
#include <set>
#include <vector>

using hata::Rng;

int main() {
    constexpr int kSeeds = 300, kDraws = 1000;
    // Counting seeds up, or adding a depth or a flag to one, must not give the same stream some draws later.
    std::set<std::uint64_t> seen;
    for (std::uint64_t seed = 0; seed < kSeeds; ++seed) { Rng rng(seed); for (int i = 0; i < kDraws; ++i) seen.insert(rng.Next()); }
    CHECK(seen.size() == static_cast<std::size_t>(kSeeds) * kDraws);

    // The first draws of neighbouring seeds are spread evenly, and one says nothing about the next.
    std::vector<int> bins(10), pairs(4);
    float last = 0;
    for (std::uint64_t seed = 0; seed < 10000; ++seed) {
        Rng rng(seed);
        const float first = rng.Unit();
        CHECK(first >= 0.0f && first < 1.0f);
        ++bins[static_cast<std::size_t>(first * 10)];
        ++pairs[static_cast<std::size_t>((last < 0.5f ? 0 : 2) + (first < 0.5f ? 0 : 1))];
        last = first;
    }
    for (const int n : bins) CHECK(n > 850 && n < 1150);
    for (const int n : pairs) CHECK(n > 2300 && n < 2700);

    Rng a(5), b(5);
    for (int i = 0; i < 100; ++i) CHECK(a.Next() == b.Next());
    return Report("rng");
}
