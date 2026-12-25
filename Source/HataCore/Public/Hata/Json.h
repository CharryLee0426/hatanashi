#pragma once
// Minimal JSON reader/writer used by both the game and the tests, so both load identical data. Owner: run branch.
#include "Hata/Types.h"
#include <string_view>
#include <utility>

namespace hata {

class HATACORE_API JsonValue {
public:
    enum class Kind : std::uint8_t { Null, Bool, Number, String, Array, Object };
    Kind kind = Kind::Null;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<JsonValue> array;
    std::vector<std::pair<std::string, JsonValue>> object;   // keeps file order

    const JsonValue* Find(std::string_view key) const;
    double Num(std::string_view key, double fallback) const;
    std::string Str(std::string_view key, std::string_view fallback) const;
    bool Bool(std::string_view key, bool fallback) const;
    std::vector<std::string> StrList(std::string_view key) const;
};

HATACORE_API Result ParseJson(std::string_view text, JsonValue& out);   // error carries line and column
HATACORE_API std::string WriteJson(const JsonValue& value, bool pretty);

}  // namespace hata
