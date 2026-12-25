// Every moment of chapters 1 to 4 leads into chapter 5 and to the last stroke, whenever the game is put away on the way; and in chapter 5 itself: an order half given, a man fallen, and every
// place between two steps of the ending, with the record of the first clear closed once. DESIGN.md 1.6, 2.6 and 5.6, ARCHITECTURE.md 14.2. The format itself is in test_run_save.cpp, the
// rules of the list and of the baton in test_run_orders.cpp, those of the ending in test_ending.cpp.
// Shards: 4
#include "BotsOrders.h"
#include "Chapter5.h"
#include "SavesCh3.h"
#include "SavesCh4.h"

namespace {

using namespace shipped;
using career::Has;

const RunContent& All() { return Five().content; }
constexpr EndingStep kSteps[] = {EndingStep::Names, EndingStep::Stroke, EndingStep::River, EndingStep::Home, EndingStep::Ship};
std::size_t ChapterAt(std::string_view id) { for (std::size_t i = 0; i < All().chapters.size(); ++i) if (All().chapters[i].id == id) return i; CHECK(false); return 0; }
const Profile::ChapterTime* TimeOf(const Profile& p, std::string_view id) { for (const auto& t : p.times) if (t.id == id) return &t; return nullptr; }

struct Player {
    Profile profile;
    RunDirector director{All(), profile};
    int saves = 0;
    std::vector<std::pair<std::string, std::string>>* keeps = nullptr;       // whoever is only here to be put away: what was going on, and the save
    // He puts the game away and takes it up again: what is written says the same and is written in the same way.
    void Quit(const std::string& when = "") {
        const std::string text = SaveProfile(profile);
        Profile again;
        const Result r = LoadProfile(text, again);
        CHECK(r.ok && SaveProfile(again) == text);
        if (r.ok) { profile = again; ++saves; }
        if (keeps) keeps->push_back({(profile.run.active ? profile.run.chapterId + " " + profile.run.roomId : std::string("the ferry")) + ": " + when, text});
    }
    void Clock(double seconds) { const std::string at = profile.run.active ? profile.run.chapterId : ChapterInProgress(All(), profile); for (double t = 0; t < seconds; t += 0.5) PlayClock().Tick(profile, at, 0.5, t == 0, false); }
    const RoomDef* Room() const { return profile.run.roomId.empty() ? nullptr : &RoomIn(All(), ChapterAt(profile.run.chapterId), profile.run.roomId); }
    void Stands() { director.SetBaseHealth(HeroIn(All(), profile.run.active ? profile.run.chapterId : ChapterInProgress(All(), profile), profile.rank).maxHealth); }
    // The run that he is on, from whatever moment, until its lord has fallen.
    void Win(bool well, Rng& dice) {
        Stands();
        if (!profile.run.roomId.empty() && Room()->kind != RoomKind::Boss) Clear(well);
        if (const std::vector<BoonDef> start = director.StartOffers(); !start.empty()) { CHECK(director.TakeStart(start[dice.Below(static_cast<std::uint32_t>(start.size()))].id).ok); Quit("the first boon"); }
        for (int guard = 0; guard < 20 && (!Room() || Room()->kind != RoomKind::Boss); ++guard) {
            const std::vector<RoomChoice> doors = director.Doors();
            CHECK(!doors.empty());
            if (doors.empty() || !director.Enter(doors[dice.Below(static_cast<std::uint32_t>(doors.size()))].roomId).ok) { CHECK(false); return; }
            Quit("behind the door"); Clock(3);
            if (Room()->kind != RoomKind::Boss) Clear(well);
        }
        for (int phase = 1; phase <= 2; ++phase) { director.PassBossPhase(phase); Quit("a part of the last fight"); }
        CHECK(director.DefeatBoss().victory);
        Quit("the lord has fallen");
    }
    void Clear(bool well) {
        if (!profile.run.won) {
            if (Room()->encounter.kind != EncounterKind::None) { director.EncounterDone(well); Quit("what he came for"); }
            profile.run.health = std::max(1.0f, std::min(profile.run.health, 70.0f)) + director.FightWon();
            Quit("quiet");
        }
        if (const std::vector<BoonDef> offers = director.Offers(); !offers.empty() && director.Take(offers[0].id).ok) Quit("the boon");
    }
};

// From this save on he wins whatever comes, puts the game away after every step, and stands at the end of the story.
void ToTheLastStroke(const std::string& name, const std::string& text, std::uint64_t seed, bool well) {
    Player one;
    CHECK(LoadProfile(text, one.profile).ok);
    const Profile before = one.profile;
    Rng dice(seed);
    int runs = 0;
    while (!one.profile.HasFlag("flag_ch5_cleared") && runs < 8) {
        const int failures = g_failures;
        if (!one.profile.run.active) {
            const std::string next = ChapterInProgress(All(), one.profile);
            CHECK(!next.empty() && ChapterOpen(All(), one.profile, next) && one.profile.rank == All().chapters[ChapterAt(next)].startRank);
            one.Stands();
            CHECK(one.director.Begin(next, dice.Next()).ok);
            ++runs;
            if (next == "ch5") {
                // A taisho with all that is his: health, orders, the list as the ferry of chapter 4 has left it, and nobody on it who has fallen.
                const bool boat = one.profile.HasFlag("flag_ch4_boat_full");
                CHECK(one.profile.rank == Rank::Taisho && one.profile.run.health == 140 && one.profile.run.orders == 5 && one.profile.roster.size() == (boat ? 9u : 7u) && one.profile.roster[0] == "ally_toothless" && one.profile.run.fallen.empty());
                CHECK(BossFor(one.profile, Five().genkei, "ch5").fighter.maxHealth == Five().genkei.fighter.maxHealth && ChapterFails(one.profile, "ch5") == 0);
                CHECK(one.director.Doors().size() == 1 && one.director.Doors()[0].roomId == "room_ch5_two_armies");
            } else CHECK(one.profile.run.orders == 0);
            one.Quit("begun");
        }
        one.Win(well, dice);
        if (g_failures > failures) { std::printf("  from %s\n", name.c_str()); return; }
    }
    for (const EndingStep step : kSteps) { CHECK(one.profile.ending == step); one.Quit("a step"); CHECK(one.director.EndingDone(step)); one.Quit("its end"); }
    const ClearRecord record = FirstClear(All(), one.profile);
    CHECK(record.complete && record.chapters.size() == 5 && one.profile.rank == Rank::Taisho && one.profile.deaths == before.deaths);
    // What he had brought along is still there.
    for (const std::string& id : before.metEnemies) CHECK(Has(one.profile.metEnemies, id));
    for (const std::string& id : before.seenRooms) CHECK(Has(one.profile.seenRooms, id));
    for (const std::string& id : before.unlockedChapters) CHECK(Has(one.profile.unlockedChapters, id));
    for (const std::string& line : before.seenLines) CHECK(Has(one.profile.seenLines, line));
    for (const auto& t : before.times) if (t.cleared) { const auto* now = TimeOf(one.profile, t.id); CHECK(now && now->cleared && now->attempts == t.attempts && now->activeSeconds == t.activeSeconds); }
}

// One player from a new game to the end of chapter 4, put away after every step: each of these saves goes on by itself.
void EveryMoment(const Shard& shard) {
    int moments = 0, mine = 0;
    std::map<std::string, int> in;
    for (const bool well : {true, false}) {
        std::vector<std::pair<std::string, std::string>> all;
        Player one;
        one.keeps = &all;
        Rng dice(well ? 77 : 78);
        one.Quit("a new game");
        for (int run = 0; run < 9 && !one.profile.HasFlag("flag_ch4_cleared"); ++run) {
            one.Stands();
            CHECK(one.director.Begin(ChapterInProgress(All(), one.profile), dice.Next()).ok);
            one.Quit("begun");
            if (run % 2 == 0) {                                                 // the first time in every chapter he falls
                CHECK(one.director.Enter(one.director.Doors()[0].roomId).ok); one.Quit("the first room"); one.director.Die("enemy_archer"); one.Quit("he has fallen");
                continue;
            }
            one.Win(well, dice);
        }
        CHECK(one.profile.rank == Rank::Taisho && one.profile.HasFlag("flag_ch4_boat_full") == well);
        for (const auto& [name, text] : all) {
            ++in[name.substr(0, 3)];
            if (!shard.Owns(moments++)) continue;
            ++mine;
            ToTheLastStroke(name, text, 100 + static_cast<std::uint64_t>(moments), moments % 3 != 0);
        }
    }
    std::printf("  %d moments of chapters 1 to 4, %d of them here:", moments, mine);
    for (const auto& [where, n] : in) std::printf(" %s %d", where.c_str(), n);
    std::printf("\n");
    CHECK(moments > 250 && in["ch1"] > 20 && in["ch2"] > 30 && in["ch3"] > 30 && in["ch4"] > 30);
}

// What the builds before this one have written.
void OldSaves() {
    struct Saved { const char* name; const char* text; bool active; };
    const Saved all[] = {{"chapter 3, the ferry", saves3::kHub, false}, {"chapter 3, a room", saves3::kRoom, true}, {"before the twins", saves3::kBeforeTheTwins, true}, {"with the twins", saves3::kWithTheTwins, true}, {"a hatamoto", saves3::kPromoted, false},
        {"chapter 4, the ferry", saves4::kHub, false}, {"chapter 4, a room", saves4::kRoom, true}, {"the six are on board", saves4::kAtTheFerry, true}, {"before Higaki", saves4::kBeforeHigaki, true}, {"with Higaki", saves4::kWithHigaki, true}, {"a taisho", saves4::kPromoted, false}};
    for (const Saved& save : all) {
        Profile p;
        const Result r = LoadProfile(save.text, p);
        if (!r.ok) std::printf("  %s: %s\n", save.name, r.error.c_str());
        // They know nothing of men who fall or of an ending, are read all the same, and are not written differently as long as there is nothing to say.
        CHECK(r.ok && SaveProfile(p) == save.text && p.run.active == save.active && p.falls.empty() && p.ending == EndingStep::None && !Has(p.unlockedChapters, "ch5"));
        for (const bool well : {true, false}) for (std::uint64_t seed = 1; seed <= 4; ++seed) ToTheLastStroke(save.name, save.text, seed * 31, well);
    }
    Profile taisho, ferry;
    CHECK(LoadProfile(saves4::kPromoted, taisho).ok && LoadProfile(saves4::kAtTheFerry, ferry).ok);
    // Promoted when there was no chapter 5: the way is open all the same, and those who have fallen at the ferry stand on the list again.
    CHECK(taisho.rank == Rank::Taisho && ChapterOpen(All(), taisho, "ch5") && ChapterInProgress(All(), taisho) == "ch5" && ListOfMen(All(), taisho, "ch5").size() == 9);
    CHECK(ferry.run.fallen == (std::vector<std::string>{"ally_toothless", "ally_yahei"}) && !ChapterOpen(All(), ferry, "ch5"));
}

// ---- An order, tick by tick --------------------------------------------------------------------------------------------------------------------------------------

const career::Place& Ground() { static const career::Place place = [] { career::Place p; p.edge = 12; p.start = {}; p.spawns = career::Ring(12); return p; }(); return place; }
struct InARoom {
    Profile profile;
    RunDirector director{All(), profile};
    explicit InARoom(std::uint64_t seed = 5) : profile(Taisho()) {
        director.SetBaseHealth(140);
        CHECK(director.Begin("ch5", seed).ok);
        for (int i = 0; i < 2; ++i) { CHECK(director.Enter(director.Doors()[0].roomId).ok); if (i == 0) { director.FightWon(); if (const auto offers = director.Offers(); !offers.empty()) CHECK(director.Take(offers[0].id).ok); } }
    }
};
FighterDef Post() { FighterDef post; post.id = "enemy_post"; post.maxHealth = 1000; post.moveSpeed = 0; MoveDef none; none.id = "none"; post.moves.push_back(none); return post; }

// He closes the game on every single tick from the key to the last man's way out. The order is spent or it is not, and all men are still there.
void AnOrderHalfGiven() {
    for (const OrderKind kind : {OrderKind::Volley, OrderKind::Charge, OrderKind::Shield}) for (const bool falls : {false, true}) {
        InARoom r;
        orders::Field s(Ground(), 1, HeroIn(All(), "ch5", Rank::Taisho), -1);
        r.director.HandBaton(s.world, s.player);
        s.world.Add(Post(), Team::Enemy, {8, 0}, {-1, 0});
        s.Go(orders::Orders(kind, {1, 0}));
        r.director.KeepOrders(s.world);
        const std::string room = r.profile.run.roomId;
        int unspent = 0, spent = 0, lost = 0;
        std::string fell;
        for (int tick = 1; tick <= 700; ++tick) {
            if (falls && fell.empty() && !s.came.empty() && s.came.size() == 2 && tick > 60) { fell = s.Of(s.came[1]).def.id; s.world.FindMutable(s.came[1])->health = 0; }
            Profile back;
            CHECK(LoadProfile(SaveProfile(r.profile), back).ok);
            // The room begins again from its door, with what the save knows.
            CHECK(back.run.active && back.run.roomId == room && !back.run.won && back.run.given == 0);
            (back.run.orders == 5 ? unspent : spent) += 1;
            CHECK(back.run.orders == 5 || back.run.orders == 4);
            CHECK(back.roster.size() + back.run.fallen.size() == 9);
            for (const std::string& id : orders::Nine()) CHECK(Has(back.roster, id) != Has(back.run.fallen, id));
            lost += !back.run.fallen.empty();
            CHECK(back.run.fallen.empty() ? back.falls.empty() : back.run.fallen == std::vector<std::string>{fell} && FallsOf(back, fell) == 1);
            if (tick % 25 == 1) {
                RunDirector again(All(), back);
                orders::Field t(Ground(), 1, HeroIn(All(), "ch5", Rank::Taisho), -1);
                again.HandBaton(t.world, t.player);
                CHECK(t.Mine().left == back.run.orders && t.Mine().kind == OrderKind::None && t.Mine().given == 0 && t.Mine().men == back.roster && t.came.empty());
                t.world.Add(Post(), Team::Enemy, {8, 0}, {-1, 0});
                t.Go(orders::Orders(kind, {1, 0})); again.KeepOrders(t.world);
                for (int i = 0; i < 30; ++i) { t.Go(); again.KeepOrders(t.world); }
                CHECK(back.run.orders == t.Mine().left && back.run.given == 1);           // and the next one is an order like any other
            }
            s.Go();
            r.director.KeepOrders(s.world);
        }
        CHECK(unspent == 20 && spent == 680);                                             // DESIGN.md 2.6: with the twentieth tick, and not before
        CHECK(falls && kind != OrderKind::Volley ? lost > 600 : lost == 0);
        // It is over, the room is won, and nothing more is taken or given back.
        CHECK(r.profile.run.orders == 4); r.director.FightWon(); CHECK(r.profile.run.orders == 4 && r.profile.run.fallen.size() == (lost > 0 ? 1u : 0u));
    }
}

// Who has fallen stays away until this run is over, whatever happens to the game meanwhile, and is counted once.
void AManHasFallen() {
    InARoom r;
    Player one;
    one.profile = r.profile;
    const std::string who = "ally_choshichi";
    one.profile.roster.erase(std::find(one.profile.roster.begin(), one.profile.roster.end(), who));
    one.profile.run.fallen = {who}; one.profile.falls = {{who, 1}};
    const auto away = [&] { return !Has(one.profile.roster, who) && one.profile.run.fallen == std::vector<std::string>{who} && FallsOf(one.profile, who) == 1; };
    for (int i = 0; i < 3; ++i) { one.Quit(); CHECK(away()); }
    one.director.FightWon(); one.Quit(); CHECK(away());
    // Another room without him, up to the store, where he comes back; he has fallen once all the same.
    bool store = false;
    for (int guard = 0; guard < 9 && !store; ++guard) {
        if (const auto offers = one.director.Offers(); !offers.empty()) CHECK(one.director.Take(offers[0].id).ok);
        CHECK(away());
        const std::vector<RoomChoice> doors = one.director.Doors();
        const RoomChoice* door = &doors.at(0);
        for (const RoomChoice& d : doors) if (d.kind == RoomKind::Rest) { door = &d; store = true; }
        CHECK(one.director.Enter(door->roomId).ok); one.Quit();
        if (!store) { one.director.FightWon(); one.Quit(); }
    }
    CHECK(store && one.profile.run.fallen.empty() && one.profile.roster.size() == 9 && one.profile.roster.back() == who && FallsOf(one.profile, who) == 1);
    // And a run that ends brings back everybody, whichever way it ends.
    for (const bool wins : {false, true}) {
        Player two;
        two.profile = r.profile;
        two.profile.roster.erase(std::find(two.profile.roster.begin(), two.profile.roster.end(), who)); two.profile.run.fallen = {who}; two.profile.falls = {{who, 3}};
        Rng dice(3);
        if (wins) { two.Win(true, dice); for (const EndingStep step : kSteps) CHECK(two.director.EndingDone(step)); } else two.director.Die("enemy_monk");
        two.Quit();
        CHECK(two.director.Begin("ch5", 8).ok && two.profile.run.fallen.empty() && two.profile.roster == orders::Nine() && FallsOf(two.profile, who) >= 3);
    }
}

// ---- The ending --------------------------------------------------------------------------------------------------------------------------------------------------

// Three ways through the five steps with the same time in each: without a break; put away before and after every step; and with a game that breaks off after a step has ended and before anybody has
// written it down, so that he sees that step twice. What is on the disk in the end differs by the seconds that he has really played, and by nothing else.
void BetweenTwoSteps() {
    Player start;
    start.profile = Taisho();
    start.Stands();
    Rng dice(9);
    CHECK(start.director.Begin("ch5", 4).ok);
    start.Win(true, dice);
    const std::string open = SaveProfile(start.profile);
    const auto through = [&](int way) {
        Player one;
        CHECK(LoadProfile(open, one.profile).ok);
        int closed = 0;
        for (const EndingStep step : kSteps) {
            const std::string before = SaveProfile(one.profile);
            if (way == 2) {                                                                // it is lost, and with it what he has played of it
                one.Clock(10); CHECK(one.director.EndingDone(step));
                CHECK(LoadProfile(before, one.profile).ok && one.profile.ending == step);
                CHECK(!FirstClear(All(), one.profile).complete && !one.profile.HasFlag("flag_game_ended"));
            }
            if (way == 1) one.Quit();
            one.Clock(10);
            if (way == 1) one.Quit();                                                      // in the middle of it, with seconds that nobody has counted yet
            CHECK(ChapterInProgress(All(), one.profile) == "ch5");
            for (const ChapterDef& chapter : All().chapters) CHECK(!one.director.Begin(chapter.id, 1).ok);
            CHECK(one.director.EndingDone(step) && !one.director.EndingDone(step));
            if (way == 1) one.Quit();
            closed += FirstClear(All(), one.profile).complete;
        }
        CHECK(closed == 1 && one.profile.ending == EndingStep::Told);
        return SaveProfile(one.profile);
    };
    const std::string straight = through(0), broken = through(1), twice = through(2);
    CHECK(straight == broken && straight == twice);
    Profile told, before;
    CHECK(LoadProfile(straight, told).ok && LoadProfile(open, before).ok);
    CHECK(std::fabs(FirstClear(All(), told).seconds - FirstClear(All(), before).seconds - TimeOf(before, "ch5")->pendingActive - 50) < 1e-9 && FirstClear(All(), told).chapters[4].attempts == 1);
    // Closed is closed: the ending does not open a second time, not even for whoever beats him again, and the clock of the chapter stands still.
    Player again;
    again.profile = told;
    const std::string record = RecordText(FirstClear(All(), told));
    for (int run = 0; run < 3; ++run) {
        again.Stands();
        CHECK(again.director.Begin("ch5", 20 + static_cast<std::uint64_t>(run)).ok);
        again.Clock(30); again.Win(true, dice); again.Clock(30);
        CHECK(!EndingOpen(again.profile) && again.profile.ending == EndingStep::Told && RecordText(FirstClear(All(), again.profile)) == record);
        for (const EndingStep step : kSteps) CHECK(!again.director.EndingDone(step));
    }
}

// A build that leaves chapter 5 out (HataData.cpp does so until its rooms are built) gets a save from one that has it.
void WithoutTheChapter() {
    InARoom r;
    Profile back;
    CHECK(LoadProfile(SaveProfile(r.profile), back).ok);
    RunDirector old(Four().content, back);
    CHECK(old.Doors().empty() && old.Spawns().empty() && ChapterInProgress(Four().content, back).empty() && old.Begin("ch4", 4).ok && back.rank == Rank::Taisho && back.run.orders == 0);
    // In the middle of the ending nothing begins there either, but he gets to its end.
    Player one;
    one.profile = Taisho(); one.Stands();
    Rng dice(2);
    CHECK(one.director.Begin("ch5", 4).ok); one.Win(true, dice);
    RunDirector four(Four().content, one.profile);
    CHECK(!four.Begin("ch4", 1).ok && EndingRoom(Four().content, one.profile).empty());
    for (const EndingStep step : kSteps) CHECK(four.EndingDone(step));
    CHECK(four.Begin("ch4", 1).ok);
}
// The rooms that somebody has to build although no chapter names them.
void RoomsOfTheEnding() {
    const std::vector<std::string> rooms = EndingRooms();
    CHECK(rooms == std::vector<std::string>{"room_ch5_home"});
    std::vector<std::string> gone;
    Profile p = Taisho();
    for (const EndingStep step : kSteps) {
        p.ending = step; p.lastRun.chapterId = "ch5";
        const std::string room = EndingRoom(All(), p);
        bool there = room.empty();
        for (const RoomDef& one : All().chapters.back().rooms) there = there || one.id == room;
        if (!there) gone.push_back(room);
    }
    CHECK(gone == rooms);                                                                  // no more and no fewer than the steps really lead to
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    EveryMoment(shard);
    if (shard.Owns(0)) OldSaves();
    if (shard.Owns(1)) { AnOrderHalfGiven(); AManHasFallen(); }
    if (shard.Owns(2)) { BetweenTwoSteps(); WithoutTheChapter(); RoomsOfTheEnding(); }
    return Report("ch5_save");
}
