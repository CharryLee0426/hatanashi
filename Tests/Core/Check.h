#pragma once
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
inline int g_checks = 0, g_failures = 0;
#define CHECK(expr) do { ++g_checks; if (!(expr)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #expr); } } while (0)
inline int Report(const char* name) { std::printf("%s: %d checks, %d failures\n", name, g_checks, g_failures); return g_failures || !g_checks ? 1 : 0; }
// Reads a file below Content/Data, e.g. ReadData("enemies/chapter1.json"). Fails the test when it is missing.
inline std::string ReadData(const std::string& relative) { std::ifstream in(std::string(HATA_DATA_DIR) + "/" + relative, std::ios::binary); CHECK(in.good()); std::ostringstream s; s << in.rdbuf(); return s.str(); }

// A slow test says "// Shards: 4" on a line of its own. CMake then runs it four times side by side, each time with a part of
// its jobs: "test_x 0 4", "test_x 1 4" and so on. Without arguments it does everything.
struct Shard {
    int index = 0, count = 1;
    Shard(int argc, char** argv) { if (argc >= 3) { index = std::atoi(argv[1]); count = std::atoi(argv[2]); } CHECK(count > 0 && index >= 0 && index < count); }
    bool Owns(int job) const { return job % count == index; }
    int Of(int total) const { int n = 0; for (int job = index; job < total; job += count) ++n; return n; }       // how many of `total` jobs it has
};
