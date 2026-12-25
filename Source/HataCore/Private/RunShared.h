#pragma once
// Rules shared by the run, content, save and clock sources. Private to the run branch.
#include "Hata/Run.h"
#include <cstddef>
#include <string_view>

namespace hata::run_detail {

constexpr std::string_view kRankKeys[] = {"peasant", "ashigaru", "samurai", "hatamoto", "taisho"};
constexpr std::size_t kRankCount = sizeof(kRankKeys) / sizeof(kRankKeys[0]);
constexpr int kMaxCount = 1'000'000'000;          // the largest whole number a save holds
constexpr int kCluesToOpen = 2;                   // clues of a hidden room that open it
constexpr int kSecretRarity = 3;                  // of a boon: offered in hidden rooms only
constexpr std::size_t kMaxDoors = 3;              // the hidden door comes on top of these
constexpr std::string_view kRiskThree = "risk_three", kRiskSecondWave = "risk_second_wave", kRiskVeteran = "risk_veteran";
constexpr int kDeckSlack = 3;                     // a group of the deck costs at most so much less than the depth can pay

inline bool ParseRank(std::string_view key, Rank& out) {
    for (std::size_t i = 0; i < kRankCount; ++i) if (kRankKeys[i] == key) { out = static_cast<Rank>(i); return true; }
    return false;
}
inline bool IsOrdinary(const RoomDef& room) { return room.kind != RoomKind::Hidden && room.kind != RoomKind::Boss; }
inline bool HasFight(const RoomDef& room) { return room.kind != RoomKind::Boss && room.threatBudget > 0 && !room.enemies.empty(); }
inline bool Has(const std::vector<std::string>& list, std::string_view id) { return std::find(list.begin(), list.end(), id) != list.end(); }
inline void Note(std::vector<std::string>& list, std::string_view id) { if (!Has(list, id)) list.emplace_back(id); }

const ChapterDef* FindChapter(const RunContent& content, std::string_view id);
const RoomDef* FindRoom(const ChapterDef& chapter, std::string_view id);
int CostOf(const RunContent& content, std::string_view enemyId);
// Every roll gets its own stream, so asking twice, or asking in another order, never changes an answer.
Rng Stream(const RunState& run, std::string_view purpose, int depth, std::string_view roomId = {});
// Risks, veterans, the choice before the first door and the helping hand begin with the second chapter.
inline bool IsLater(const RunContent& content, const ChapterDef& chapter) { return &chapter != content.chapters.data(); }

// Finds a depth for every listed room whenever there is one, when places[d] of them may share depth d.
bool Schedule(const ChapterDef& chapter, const std::vector<std::size_t>& rooms, const std::vector<int>& places, std::vector<int>& depthOf);
// A depth for every room of a chapter with beats that has just one per run: rooms with clues apart, at most kMaxDoors - 1 on a depth, and
// nobody but the beat itself where a beat begins. The loader refuses a chapter for which this fails.
bool ScheduleAroundBeats(const ChapterDef& chapter, const std::vector<std::size_t>& clueRooms, const std::vector<std::size_t>& others, std::vector<int>& depthOf);

// RunOrders.cpp: what the baton has to do with Begin, Enter and FightWon.
void BeginOrders(const RunContent& content, Profile& profile);
void EnterWithOrders(const RunContent& content, Profile& profile, RoomKind kind);
void MoreOrders(const RunContent& content, RunState& run, int more);
// Ending.cpp
std::string_view NameOf(EndingStep step);
bool ParseEnding(std::string_view name, EndingStep& out);
bool Won(const Profile& profile, std::string_view chapterId);        // cleared, or its boss has fallen and the ending is being told

// RunFights.cpp: who stands behind a door.
constexpr std::size_t kMaxFoes = 6;               // seven bodies on the screen, and one of them is his
inline std::size_t AtOnce(const ChapterDef& chapter) { return chapter.atOnce > 0 ? static_cast<std::size_t>(chapter.atOnce) : kMaxFoes; }
struct GroupPick { int index = -1, unknown = 0; };                    // unknown: how many kinds in it he has never beaten
inline bool DrawsFromDeck(const RoomDef& room) { return (room.kind == RoomKind::Combat || room.kind == RoomKind::Story) && !room.groups.empty(); }
bool GroundFits(const RunContent& content, const RoomDef& room, const std::vector<std::string>& group);
GroupPick DrawGroup(const RunContent& content, const Profile& profile, const ChapterDef& chapter, const RoomDef& room, int depth);
const std::vector<std::string>& GroupAt(const ChapterDef& chapter, const RoomDef& room, int index);
void DrawRisk(const RunContent& content, const Profile& profile, const ChapterDef& chapter, int depth, std::vector<RoomChoice>& doors);
int DrawVeteran(const RunContent& content, const Profile& profile, const ChapterDef& chapter, const RoomDef& room);       // of the room he has just entered

// Ends the time held since the last input: it was play, or the player was away.
void SettlePause(Profile::ChapterTime& time, bool played);
void SettlePause(RunState& run, bool played);

}  // namespace hata::run_detail
