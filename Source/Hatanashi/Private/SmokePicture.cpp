#include "SmokePicture.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <utility>

namespace hata::smoke {

Picture Shrink(const std::uint8_t* bgra, int width, int height) {
    constexpr int kMaxWidth = 320;
    Picture out;
    if (!bgra || width <= 0 || height <= 0) return out;
    const int block = std::min((width + kMaxWidth - 1) / kMaxWidth, height);
    out.width = width / block;
    out.height = height / block;
    out.rgb.reserve(static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height) * 3);
    for (int y = 0; y < out.height; ++y) {
        for (int x = 0; x < out.width; ++x) {
            std::array<int, 3> sum{};
            for (int row = y * block; row < (y + 1) * block; ++row) {
                const std::uint8_t* pixel = bgra + (static_cast<std::size_t>(row) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x * block)) * 4;
                for (int i = 0; i < block; ++i, pixel += 4) for (std::size_t c = 0; c < 3; ++c) sum[c] += pixel[2 - c];
            }
            for (const int value : sum) out.rgb.push_back(static_cast<std::uint8_t>(value / (block * block)));
        }
    }
    return out;
}

Result CheckPicture(const Picture& picture) {
    const std::size_t pixels = picture.rgb.size() / 3;
    if (!pixels) return Result::Fail("the picture is empty");
    std::array<int, 3> median{};
    for (std::size_t c = 0; c < 3; ++c) {
        std::array<std::size_t, 256> count{};
        for (std::size_t i = 0; i < pixels; ++i) ++count[picture.rgb[i * 3 + c]];
        for (std::size_t below = count[0]; below * 2 <= pixels; below += count[static_cast<std::size_t>(median[c])]) ++median[c];
    }
    // Noise and a line of debug text on an empty screen must not count as a drawn scene.
    constexpr int kNoise = 12;
    std::size_t different = 0;
    for (std::size_t i = 0; i < pixels; ++i) {
        bool differs = false;
        for (std::size_t c = 0; c < 3; ++c) differs |= std::abs(picture.rgb[i * 3 + c] - median[c]) > kNoise;
        different += differs;
    }
    if (different * 50 >= pixels) return {};
    return Result::Fail("the picture is a single colour, red " + std::to_string(median[0]) + " green " + std::to_string(median[1]) + " blue " + std::to_string(median[2]));
}

std::vector<std::string> PictureLines(const Picture& picture) {
    std::vector<std::string> lines{"HATA_SMOKE PICTURE " + std::to_string(picture.width) + " " + std::to_string(picture.height)};
    const std::size_t rowBytes = static_cast<std::size_t>(picture.width) * 3;
    for (int y = 0; y < picture.height; ++y) {
        std::string line = "HATA_SMOKE ROW " + std::to_string(y) + " ";
        for (std::size_t i = 0; i < rowBytes; ++i) {
            const std::uint8_t value = picture.rgb[static_cast<std::size_t>(y) * rowBytes + i];
            line += "0123456789abcdef"[value >> 4];
            line += "0123456789abcdef"[value & 15];
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

}  // namespace hata::smoke
