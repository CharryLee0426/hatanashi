#pragma once
// What each room took: one line of JSON for every room that was entered. It is how the lengths of the chapters are measured with real
// players (DESIGN.md 1.5). The engine writes the lines next to the save file; they never leave the machine. Owner: run branch.
#include "Hata/Run.h"

namespace hata {

enum class RoomTime : std::uint8_t { Fight, Talk, Choose, Walk, Load };        // Choose: boons and doors; Walk: everything else on foot

struct RoomRecord {
    std::string chapterId, roomId, risk;
    std::string end, killedBy;                           // end: "door", "boss", "death", "gave_up" or "quit"; killedBy: with "death"
    int run = 0, depth = 0, group = -1;                  // run: which one of this profile, from 1; group: RunState::group, first those of the room and then the deck; -1 = drawn from the budget
    double seconds[5] = {};                              // by RoomTime
    float healthLost = 0.0f;                             // everything he lost, whatever he got back in between
    bool resumed = false;                                // the game was started again in this room, so the times before that are missing
};

// One object for the whole session. Nothing here touches the profile, so it can be switched off without changing a run.
class HATACORE_API RunLogger {
public:
    void Enter(const Profile& profile, bool resumed);    // after RunDirector::Enter; a record that is still open is dropped, so end it before
    void Add(RoomTime kind, double seconds);             // real time; a step of more than a minute is a machine that slept and counts as nothing
    void Health(float now);                              // on every frame of a room, or at every change
    bool Open() const { return open_; }
    // The room is decided, but he is still in it: the talk after a boss. Time goes on counting, and whatever Leave is told later, the line
    // says this. Does nothing when it is settled already.
    void Settle(std::string_view end);
    // Ends the record and returns its line without a line break. Empty when none was open. A death takes the health that was left with it.
    std::string Leave(std::string_view end, std::string_view killedBy = {});
private:
    RoomRecord record_;
    float health_ = 0.0f;
    bool open_ = false, knowsHealth_ = false;
};

HATACORE_API std::string RecordLine(const RoomRecord& record);

}  // namespace hata
