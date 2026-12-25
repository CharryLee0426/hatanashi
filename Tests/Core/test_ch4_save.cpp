// Whoever has a save of chapter 3 goes on from it into chapter 4: from the ferry, from the middle of a room, from the last door, from the fight with the twins and from the
// moment after it, whatever he has found out about the mound. DESIGN.md 1.6, 5.7 and 6, ARCHITECTURE.md 13.1. The format itself is in test_run_save.cpp.
#include "Chapter4.h"
#include "SavesCh3.h"

namespace {

using namespace shipped;

bool Has(const std::vector<std::string>& all, std::string_view one) { return std::find(all.begin(), all.end(), one) != all.end(); }

struct Saved { const char* name; const char* text; bool active; };
const Saved kSaves[] = {{"the hub", saves3::kHub, false}, {"a room", saves3::kRoom, true}, {"the last door", saves3::kBeforeTheTwins, true}, {"the twins", saves3::kWithTheTwins, true}, {"promoted", saves3::kPromoted, false}};
// How far he has come with the mound, by what a save says of it: DESIGN.md 6.
struct Mound { const char* name; std::vector<std::string> flags; };
const std::vector<Mound>& Mounds() {
    static const std::vector<Mound> all{{"nothing", {}}, {"one clue", {"clue_ch3_blank_stakes"}}, {"open", {"clue_ch3_blank_stakes", "clue_ch3_red_thread", "flag_ch3_mound_open"}},
        {"guessed", {"clue_ch3_blank_stakes", "clue_ch3_marching_count", "flag_ch3_mound_open", "flag_ch3_mound_guess"}},
        {"been there", {"clue_ch3_red_thread", "clue_ch3_marching_count", "flag_ch3_mound_open", "flag_ch3_nameless_mound_found"}},
        {"the son's name", {"clue_ch3_blank_stakes", "clue_ch3_red_thread", "clue_ch3_marching_count", "flag_ch3_mound_open", "flag_ch3_mound_guess", "flag_ch3_nameless_mound_found", "flag_ch3_mound_son"}}};
    return all;
}

// As in test_run_save.cpp: the documented checksum once more.
std::string Sign(const std::string& body) {
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (const char c : body) h = (h ^ static_cast<unsigned char>(c)) * 0x100000001B3ull;
    char hex[17]; std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(h));
    return body + ",\"checksum\":\"" + hex + "\"}";
}
std::string Body(const std::string& save) { return save.substr(0, save.rfind(",\"checksum\"")); }
// The same save of somebody who has come so far with the mound.
std::string With(const std::string& save, const Mound& mound) {
    std::string body = Body(save);
    const std::size_t from = body.find("\"flags\":["), to = body.find(']', from);
    std::string flags = body.substr(from, to - from);
    for (const char* one : {"clue_ch3_blank_stakes", "clue_ch3_red_thread", "clue_ch3_marching_count", "flag_ch3_mound_open", "flag_ch3_mound_guess", "flag_ch3_nameless_mound_found", "flag_ch3_mound_son"})
        if (const std::string there = std::string(",\"") + one + "\""; flags.find(there) != std::string::npos) flags.erase(flags.find(there), there.size());
    for (const std::string& one : mound.flags) flags += ",\"" + one + "\"";
    return Sign(body.substr(0, from) + flags + body.substr(to));
}

struct Player {
    Profile profile;
    RunDirector director{Four().content, profile};
    int saves = 0;
    // He puts the game away and takes it up again: what is written says the same and is written in the same way.
    void Quit() {
        const std::string text = SaveProfile(profile);
        Profile again;
        const Result r = LoadProfile(text, again);
        CHECK(r.ok && SaveProfile(again) == text && text.find("\"version\":3") != std::string::npos);
        if (r.ok) { profile = again; ++saves; }
    }
    const RoomDef& Room(int chapter) const { return RoomIn(Four().content, chapter, profile.run.roomId); }
    // The fight of this room, as far as the run knows of one, and what he picks up afterwards.
    void Clear(int chapter, bool well) {
        const RoomDef& room = Room(chapter);
        if (room.encounter.kind != EncounterKind::None) director.EncounterDone(well);
        profile.run.health = std::min(profile.run.health, 80.0f) + director.FightWon();
        Quit();
        if (const std::vector<BoonDef> offers = director.Offers(); !offers.empty() && director.Take(offers[0].id).ok) Quit();
    }
    // Through the doors that are left, to the lord.
    void ToTheLord(int chapter, bool well, Rng& dice) {
        for (int guard = 0; guard < 20 && (profile.run.roomId.empty() || Room(chapter).kind != RoomKind::Boss); ++guard) {
            const std::vector<RoomChoice> doors = director.Doors();
            CHECK(!doors.empty());
            if (doors.empty() || !director.Enter(doors[dice.Below(static_cast<std::uint32_t>(doors.size()))].roomId).ok) { CHECK(false); return; }
            Quit();
            if (Room(chapter).kind != RoomKind::Boss) Clear(chapter, well);
        }
    }
};
float Most(const Profile& profile, const char* chapter) { return HeroIn(Four().content, chapter, profile.rank).maxHealth; }

// Nobody has changed the format under the players: what was written then is read and written again to the byte.
void NothingIsLost() {
    for (const Saved& save : kSaves) {
        Profile profile;
        const Result r = LoadProfile(save.text, profile);
        if (!r.ok) std::printf("  %s: %s\n", save.name, r.error.c_str());
        CHECK(r.ok && SaveProfile(profile) == save.text && profile.run.active == save.active && profile.run.fallen.empty() && profile.run.orders == 0 && !profile.HasFlag("flag_ch4_cleared"));
        CHECK(Sign(Body(save.text)) == save.text && !Has(profile.unlockedChapters, "ch4"));
        std::size_t accepted = 0;
        for (std::size_t i = 0; i < std::string_view(save.text).size(); ++i) { std::string text = save.text; text[i] = static_cast<char>(text[i] ^ 1); Profile out; accepted += LoadProfile(text, out).ok; }
        CHECK(accepted == 0);
    }
    Profile hub, room, last, twins, promoted;
    CHECK(LoadProfile(saves3::kHub, hub).ok && LoadProfile(saves3::kRoom, room).ok && LoadProfile(saves3::kBeforeTheTwins, last).ok && LoadProfile(saves3::kWithTheTwins, twins).ok && LoadProfile(saves3::kPromoted, promoted).ok);
    CHECK(hub.rank == Rank::Samurai && hub.lastRun.killedBy == "enemy_duelist" && ChapterInProgress(Four().content, hub) == "ch3" && !ChapterOpen(Four().content, hub, "ch4"));
    CHECK(room.run.roomId == "room_ch3_ledger_outer" && room.run.depth == 6 && room.run.risk == "risk_three" && room.run.health == 61.5f && !room.run.won);
    CHECK(last.run.depth == 10 && last.run.won && last.run.rewardTaken && last.run.health == 33.5f && last.HasFlag("flag_ch3_nameless_mound_found"));
    CHECK(twins.run.roomId == "room_ch3_ledger_court" && twins.bossPhasesPassed.back() == std::pair(std::string("ch3"), 1) && twins.run.health == 77.25f);
    CHECK(promoted.rank == Rank::Hatamoto && promoted.HasFlag("flag_ch3_cleared") && promoted.HasFlag("flag_promotion_due") && promoted.lastRun.victory);
    // Before the last door of chapter 3 his breath still comes back to him: the rule has not become that of chapter 4.
    RunDirector director(Four().content, last);
    director.SetBaseHealth(Most(last, "ch3"));
    const std::vector<RoomChoice> doors = director.Doors();
    CHECK(doors.size() == 1 && doors[0].kind == RoomKind::Boss && doors[0].rewardPreview.find("先把气喘匀") != std::string::npos && director.Enter(doors[0].roomId).ok && last.run.health == director.ApplyBoons(HeroIn(Four().content, "ch3", last.rank)).maxHealth);
}

// Every save, with every way the mound can have gone, to the end of chapter 4 and back; put away after every step.
void IntoChapterFour() {
    int ways = 0, saves = 0;
    for (const Saved& save : kSaves) for (const Mound& mound : Mounds()) for (const bool well : {true, false}) {
        Player one;
        const std::string text = With(save.text, mound);
        CHECK(LoadProfile(text, one.profile).ok && SaveProfile(one.profile) == text);
        const Profile before = one.profile;
        Rng dice(static_cast<std::uint64_t>(++ways) * 7919);
        one.director.SetBaseHealth(Most(one.profile, "ch3"), HelpingHand(Four().content, one.profile, "ch3"));
        if (!before.HasFlag("flag_ch3_cleared")) {
            CHECK(!ChapterOpen(Four().content, one.profile, "ch4"));
            if (!save.active) { CHECK(!one.director.Begin("ch4", 5).ok && one.director.Begin("ch3", 5).ok); one.Quit(); }
            else { CHECK(!one.director.Begin("ch3", 5).ok); if (!one.profile.run.won && one.Room(2).kind != RoomKind::Boss) one.Clear(2, well); }
            one.ToTheLord(2, well, dice);
            CHECK(one.director.DefeatBoss().victory && one.profile.unlockedChapters.back() == "ch4");
            one.Quit();
        }
        // He is a hatamoto now, and the way lies open, also for whoever was promoted when there was no chapter 4 yet.
        CHECK(one.profile.rank == Rank::Hatamoto && ChapterInProgress(Four().content, one.profile) == "ch4" && ChapterOpen(Four().content, one.profile, "ch4") && !ChapterOpen(Four().content, one.profile, "ch5"));
        CHECK(Most(one.profile, "ch4") == 130 && HeroIn(Four().content, "ch4", one.profile.rank).canPlant && HelpingHand(Four().content, one.profile, "ch4") == 0);
        for (const std::string& flag : mound.flags) CHECK(one.profile.HasFlag(flag));
        CHECK(one.profile.HasFlag("flag_ch3_mound_son") == Has(mound.flags, "flag_ch3_mound_son"));                      // the night meeting asks for this one
        one.director.SetBaseHealth(130);
        CHECK(one.director.Begin("ch4", 40 + dice.Below(1000)).ok && one.profile.run.health == 130 && one.profile.run.beats.size() == 4 && one.profile.run.fallen.empty());
        one.Quit();
        const std::vector<BoonDef> start = one.director.StartOffers();
        CHECK(start.size() == 3 && one.director.TakeStart(start[0].id).ok);
        one.Quit();
        CHECK(one.director.Doors().size() == 1 && one.director.Doors()[0].roomId == "room_ch4_marching_camp");
        one.ToTheLord(3, well, dice);
        CHECK(one.profile.run.fallen == (std::vector<std::string>{"ally_toothless", "ally_yahei"}) && one.profile.HasFlag("flag_ch4_boat_full") == well && one.profile.run.health >= 130);
        if (dice.Below(2)) {                                                          // he falls before Higaki, and nothing of it comes undone
            one.director.PassBossPhase(0); one.director.Die("boss_higaki"); one.Quit();
            CHECK(one.profile.rank == Rank::Hatamoto && one.profile.run.fallen.empty() && one.profile.HasFlag("flag_ch4_boat_full") == well && HelpingHand(Four().content, one.profile, "ch4") == 0);
            CHECK(one.director.Begin("ch4", 77).ok && one.profile.run.beats.empty());                                     // he has heard all four
            one.Quit(); one.ToTheLord(3, well, dice);
        }
        CHECK(one.director.DefeatBoss().victory && one.profile.rank == Rank::Taisho && one.profile.run.fallen.empty() && !one.profile.run.active);
        one.Quit();
        CHECK(one.profile.rank == Rank::Taisho && Most(one.profile, "ch4") == 140 && one.profile.HasFlag("flag_ch4_cleared") && ChapterInProgress(Four().content, one.profile).empty());
        // What he brought along is still there.
        for (const std::string& flag : before.flags) CHECK(one.profile.HasFlag(flag) || (flag == "flag_ch3_bell_silent" && save.text == saves3::kHub && !well));       // of the bell it says how the last time went
        for (const std::string& line : before.seenLines) CHECK(Has(one.profile.seenLines, line));
        for (const std::string& id : before.seenRooms) CHECK(Has(one.profile.seenRooms, id));
        for (const std::string& id : before.metEnemies) CHECK(Has(one.profile.metEnemies, id));
        for (std::size_t i = 0; i < 2; ++i) CHECK(one.profile.times[i].cleared && one.profile.times[i].activeSeconds == before.times[i].activeSeconds && one.profile.times[i].attempts == before.times[i].attempts);
        CHECK(one.profile.times.size() == 4 && one.profile.times[3].id == "ch4" && one.profile.times[3].cleared);
        // As a taisho back into any of the four, with what the rank gives him there.
        for (const char* id : {"ch1", "ch2", "ch3", "ch4"}) { Player again; again.profile = one.profile; again.director.SetBaseHealth(Most(again.profile, id)); CHECK(again.director.Begin(id, 3).ok && again.profile.run.health == 140); again.Quit(); CHECK(!again.director.Doors().empty()); }
        saves += one.saves;
    }
    std::printf("  %d ways from a save of chapter 3 to the end of chapter 4, put away and taken up again %d times\n", ways, saves);
    CHECK(ways == 60);
}

// The names of the fallen, whoever they are and however many.
void TheNames() {
    Profile profile = Hatamoto();
    RunDirector director(Four().content, profile);
    CHECK(director.Begin("ch4", 9).ok);
    for (const std::vector<std::string>& names : {std::vector<std::string>{}, {"ally_toothless"}, {"ally_yahei", "ally_toothless"}, {"npc_\"q\"", "豁牙", ""}}) {
        profile.run.fallen = names;
        Profile again;
        CHECK(LoadProfile(SaveProfile(profile), again).ok && again.run.fallen == names);
        CHECK(!LoadProfile(Sign(Body(SaveProfile(profile)).replace(Body(SaveProfile(profile)).find("\"fallen\":["), 10, "\"fallen\":[7,")), again).ok && again.run.fallen == names);
    }
    // A save from the middle of chapter 4 in a build that does not have it: that run is lost and nothing else.
    profile.run.roomId = "room_ch4_ferry"; profile.run.fallen = {"ally_toothless"};
    Profile back;
    CHECK(LoadProfile(SaveProfile(profile), back).ok);
    RunDirector old(Three().content, back);
    CHECK(old.Doors().empty() && old.Offers().empty() && old.Spawns().empty() && ChapterInProgress(Three().content, back).empty() && old.Begin("ch3", 4).ok && back.rank == Rank::Hatamoto && back.run.fallen.empty());
}

}  // namespace

int main() {
    NothingIsLost();
    IntoChapterFour();
    TheNames();
    return Report("ch4_save");
}
