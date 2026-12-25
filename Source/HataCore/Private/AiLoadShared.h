#pragma once
// Shared by EnemyLoad.cpp and BossLoad.cpp. Every function returns the text of the first problem, or an empty one.
#include "AiShared.h"
#include <initializer_list>

namespace hata::ai_detail {

inline std::string Quote(std::string_view text) { return "'" + std::string(text) + "'"; }

// Leaves `out` alone when the member is absent; reports a wrong type, NaN or a value outside the range.
std::string ReadNumber(const JsonValue& json, const char* key, double least, double most, double& out);
std::string ReadText(const JsonValue& json, const char* key, std::string& out);
// The member "tuning": numbers for a brain, each under one of the names it lists.
std::string ReadTuning(const JsonValue& json, const std::vector<std::string>& known, Tuning& out);
// The first of the listed moves that the fighter does not have.
std::string MissingMove(const FighterDef& fighter, const std::vector<std::string>& moves);
// The first member of an object that is not in the list, as an error.
std::string UnknownMember(const JsonValue& json, std::initializer_list<std::string_view> known);
// The mechanicState that stands in the member "counter" and announces that stance; LoadBody has made sure that there is one. Empty without a counter.
std::string CounterState(const JsonValue& json);
// The fighter itself with all its moves, each of which must be readable for the player. `own`: what else may stand beside them. "lane" is known
// in every move: it lands as lanes that its brain lays, in place of a ball.
Result LoadBody(const JsonValue& json, const OwnMembers& own, FighterDef& out);

}  // namespace hata::ai_detail
