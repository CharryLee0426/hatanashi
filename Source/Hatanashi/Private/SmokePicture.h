#pragma once
// Judges and sends the screenshot that -HataSmoke takes. Needs no Unreal types, so Tools/QA can test it without the engine.
#include "Hata/Types.h"

namespace hata::smoke {

struct Picture { int width = 0, height = 0; std::vector<std::uint8_t> rgb; };   // rows from the top, 3 bytes per pixel

// Averages whole blocks of a screenshot (4 bytes per pixel: blue, green, red, alpha) until it is at most 320 pixels wide.
Picture Shrink(const std::uint8_t* bgra, int width, int height);
Result CheckPicture(const Picture& picture);             // rejects an empty picture and one that is a single colour
// Text form for standard output: packaged Mac games are sandboxed, so they cannot save a file next to the report.
std::vector<std::string> PictureLines(const Picture& picture);

}  // namespace hata::smoke
