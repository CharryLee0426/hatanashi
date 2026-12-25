// What comes after the last boss, and the record of the first clear. Owner: W0. DESIGN.md 1.6 and 5.6, STORY.md section 8, ARCHITECTURE.md 14.2.
//
// The chapter that grants no rank is the last one. When its boss falls for the first time the run is over and the ending is open: five steps, each of which is kept in the save until the
// player has come to its end, so that he can leave the game in the middle of any of them. No run begins meanwhile. The record of the last chapter, and with it that of the whole game,
// is closed by the last step: what he writes and whom he sees at the end is play as well.
#include "RunShared.h"
#include <algorithm>
#include <cstdio>
#include <iterator>

namespace hata {

using namespace run_detail;

namespace {

struct Step { EndingStep step; std::string_view name, scene, roomId; };
// An empty room is the ferry. The first two are played where he fell.
constexpr std::string_view kKeep = "boss";
constexpr Step kSteps[] = {{EndingStep::None, "", "", ""}, {EndingStep::Names, "names", "ending_names", kKeep}, {EndingStep::Stroke, "stroke", "ending_stroke", kKeep}, {EndingStep::River, "river", "ending_river", ""},
    {EndingStep::Home, "home", "ending_home", "room_ch5_home"}, {EndingStep::Ship, "ship", "ending_ship", ""}, {EndingStep::Told, "told", "", ""}};
const Step& StepOf(EndingStep step) { return kSteps[std::min(static_cast<std::size_t>(step), std::size(kSteps) - 1)]; }

std::string Number(double value) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.1f", value);
    return text;
}

}  // namespace

namespace run_detail {

std::string_view NameOf(EndingStep step) { return StepOf(step).name; }
bool ParseEnding(std::string_view name, EndingStep& out) {
    for (const Step& one : kSteps) if (!one.name.empty() && one.name == name) { out = one.step; return true; }
    return false;
}
bool Won(const Profile& profile, std::string_view chapterId) {
    for (const auto& t : profile.times) if (t.id == chapterId && t.cleared) return true;
    return EndingOpen(profile) && profile.lastRun.victory && profile.lastRun.chapterId == chapterId;
}

}  // namespace run_detail

bool IsLast(const ChapterDef& chapter) { return chapter.promotesTo == chapter.startRank; }
bool EndingOpen(const Profile& profile) { return profile.ending != EndingStep::None && profile.ending != EndingStep::Told; }
std::string_view EndingScene(EndingStep step) { return StepOf(step).scene; }
std::string EndingRoom(const RunContent& content, const Profile& profile) {
    const std::string_view place = StepOf(profile.ending).roomId;
    if (place != kKeep) return std::string(place);
    if (const ChapterDef* chapter = FindChapter(content, profile.lastRun.chapterId)) for (const RoomDef& room : chapter->rooms) if (room.kind == RoomKind::Boss) return room.id;
    return {};
}
std::vector<std::string> EndingRooms() {
    std::vector<std::string> rooms;
    for (const Step& one : kSteps) if (!one.roomId.empty() && one.roomId != kKeep) rooms.emplace_back(one.roomId);
    return rooms;
}

bool RunDirector::EndingDone(EndingStep step) {
    if (!EndingOpen(profile_) || step != profile_.ending) return false;                 // a key pressed twice, or a scene from another place
    if (step == EndingStep::Stroke) profile_.SetFlag("flag_name_whole");
    if (step == EndingStep::River) profile_.SetFlag("flag_boat_left");                    // whoever has crossed is not at the ferry any more, and it is seen once more before the end
    if (step != EndingStep::Ship) { profile_.ending = static_cast<EndingStep>(static_cast<int>(step) + 1); return true; }
    profile_.ending = EndingStep::Told;
    profile_.SetFlag("flag_game_ended");
    for (Profile::ChapterTime& time : profile_.times) {
        if (time.id != profile_.lastRun.chapterId || time.cleared) continue;
        SettlePause(time, true);                                                        // as with every other chapter: the seconds since the last key were play
        time.cleared = true;
    }
    return true;
}

ClearRecord FirstClear(const RunContent& content, const Profile& profile) {
    ClearRecord record;
    record.ended = profile.ending == EndingStep::Told;
    record.complete = record.ended && !content.chapters.empty();
    record.byProgram = profile.HasFlag("flag_played_by_program");
    for (const ChapterDef& chapter : content.chapters) {
        ClearRecord::Chapter one;
        one.id = chapter.id;
        for (const auto& t : profile.times) if (t.id == chapter.id) {
            one.seconds = t.activeSeconds; one.hiddenSeconds = t.hiddenSeconds; one.idleSeconds = t.idleSeconds; one.attempts = t.attempts; one.cleared = t.cleared;
        }
        one.fails = ChapterFails(profile, chapter.id);
        record.complete = record.complete && one.cleared;
        record.seconds += one.seconds;
        record.fails += one.fails;
        record.chapters.push_back(std::move(one));
    }
    return record;
}

std::string RecordText(const ClearRecord& record) {
    std::string text = std::string("{\"game\":\"hatanashi\",\"record\":\"first_clear\",\"complete\":") + (record.complete ? "true" : "false") + ",\"byProgram\":" + (record.byProgram ? "true" : "false")
        + ",\"seconds\":" + Number(record.seconds) + ",\"fails\":" + std::to_string(record.fails) + ",\"chapters\":[";
    for (const ClearRecord::Chapter& one : record.chapters) {
        if (&one != record.chapters.data()) text += ",";
        text += "{\"id\":\"" + one.id + "\",\"cleared\":" + (one.cleared ? "true" : "false") + ",\"seconds\":" + Number(one.seconds) + ",\"attempts\":" + std::to_string(one.attempts) + ",\"fails\":" + std::to_string(one.fails)
            + ",\"hiddenSeconds\":" + Number(one.hiddenSeconds) + ",\"idleSeconds\":" + Number(one.idleSeconds) + "}";
    }
    return text + "]}";
}

}  // namespace hata
