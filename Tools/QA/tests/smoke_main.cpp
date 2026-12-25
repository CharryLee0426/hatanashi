// Runs the engine-free half of -HataSmoke. Built by test_smoke_checks.py.
//   smoke DATA_FOLDER SAVE_FILE         checks the data and a save round trip
//   smoke picture BGRA_FILE WIDTH HEIGHT   judges a raw screenshot and prints it the way the game does
#include "SmokeChecks.h"
#include "SmokePicture.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    const auto read = [](const fs::path& p) { std::ifstream in(p, std::ios::binary); return std::string(std::istreambuf_iterator<char>(in), {}); };
    if (argc == 5 && std::string(argv[1]) == "picture") {
        const std::string raw = read(argv[2]);
        const hata::smoke::Picture picture = hata::smoke::Shrink(reinterpret_cast<const std::uint8_t*>(raw.data()), std::atoi(argv[3]), std::atoi(argv[4]));
        for (const auto& line : hata::smoke::PictureLines(picture)) std::puts(line.c_str());
        const hata::Result verdict = hata::smoke::CheckPicture(picture);
        std::printf("%s %s\n", verdict.ok ? "PASS" : "FAIL", verdict.error.c_str());
        return verdict.ok ? 0 : 1;
    }
    if (argc != 3) return 2;
    const fs::path root = argv[1], save = argv[2];
    std::vector<hata::smoke::DataFile> files;
    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        if (entry.path().extension() == ".json") files.push_back({entry.path().lexically_relative(root).generic_string(), read(entry.path())});
    }
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.path < b.path; });
    hata::Result result = hata::smoke::CheckData(files);
    if (result.ok) {
        std::ofstream(save, std::ios::binary) << hata::smoke::SampleSave();
        result = hata::smoke::CheckReloadedSave(read(save));
    }
    std::printf("%s %zu files %s\n", result.ok ? "PASS" : "FAIL", files.size(), result.error.c_str());
    return result.ok ? 0 : 1;
}
