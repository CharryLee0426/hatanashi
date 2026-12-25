// The three goals of chapter 4 as somebody meets them who does not play them as they were meant: who comes to the ferry with 20 health, who says who stays and falls, who puts
// the game away in the middle, who never touches the key, who only runs, who leaves the banner in the bag. DESIGN.md 5.7, ARCHITECTURE.md 13.3. The rules one by one are in
// test_ch4_encounter.cpp; here a whole room is played, and then happens what the engine does with it: EncounterDone, FightWon, the choice of three, the save, the next door.
// Shards: 3
#include "Career4.h"
using namespace career4;

namespace {

const std::string kFerry = "room_ch4_ferry", kRedCamp = "room_ch4_red_camp", kMarch = "room_ch4_marching_camp";
constexpr const char* kFull = "flag_ch4_boat_full";
const std::vector<std::string> kTheTwo{"ally_toothless", "ally_yahei"};
constexpr float kWhole = 130;

// One room of one run, with everything before it and after it as HataFlow has it.
struct Evening {
    Profile profile = Hatamoto();
    RunDirector director{All(), profile};
    std::uint64_t seed;
    Past past;
    Fought fight;

    Evening(const std::string& id, int group, float health, std::uint64_t dice, const char* risk = "") : seed(dice) {
        const RoomDef& room = RoomIn(All(), 3, id);
        for (const char* kind : {"enemy_monk", "enemy_drummer"}) profile.metEnemies.push_back(kind);
        for (const RoomDef& other : Red().rooms) if (other.beat && other.id != id) profile.seenRooms.push_back(other.id);
        director.SetBaseHealth(kWhole);
        CHECK(director.Begin("ch4", dice).ok);
        profile.run.roomId = "room_ch4_red_camp";                                             // he comes from somewhere
        for (profile.run.depth = room.depthMin - 1; profile.run.roomId != id && profile.run.depth < room.depthMax;) {
            for (const RoomChoice& door : director.Doors()) if (door.roomId == id) { CHECK(director.Enter(id).ok); break; }
            if (profile.run.roomId != id) ++profile.run.depth;
        }
        if (profile.run.roomId != id) { profile.run.roomId = id; profile.run.depth = room.depthMin; profile.run.won = profile.run.rewardTaken = false; }       // no door led there with these dice
        profile.run.group = group; profile.run.risk = risk; profile.run.veteran = -1; profile.run.health = health;
        Quit();                                                                               // the engine saves at the door
    }
    // The game is put away and taken up again.
    void Quit() { Profile again; Good(LoadProfile(SaveProfile(profile), again)); profile = again; }
    const RoomDef& Room() const { return RoomIn(All(), 3, profile.run.roomId); }

    template <class Man> const Fought& PlayAs(Man& man, const AtFerry& ferry = {}, Goal* goal = nullptr) {
        BoonEffects boons(All(), profile.run);
        fight = FightRoom(PlaceOf(profile.run.roomId), &Room(), director.Plan(), director.Spawns(), director.ApplyBoons(Bearer(kWhole)), &boons, man, seed * 31 + 7, ferry, goal);
        CHECK(!fight.endless);
        return fight;
    }
    const Fought& Play(const AtFerry& ferry = {}, bool sees = true) {
        Goal goal;
        WithBanner person(Retainer(kAverage, Practised(kAverage.same.hands, 4), past, seed, {}, nullptr, sees, &goal), HabitIn(Room(), sees));
        return PlayAs(person, ferry, &goal);
    }
    // UHataFlow::RoomQuiet, or his death. Returns what the fight gives back.
    float After() {
        if (!fight.won) { director.Die(fight.killer); return 0; }
        director.EncounterDone(fight.well);
        const float back = director.FightWon(fight.came);
        profile.run.health = std::min(profile.run.health + back, kWhole);
        Quit();
        return back;
    }
    bool GoesOn() { return !director.Doors().empty() && director.Enter(director.Doors()[0].roomId).ok; }
};
bool Knows(const Profile& profile, const std::string& group) { return Has(profile.seenGroups, group); }

// ---- The ferry ---------------------------------------------------------------------------------------------------------------------------------------------

// The question can be answered at the landing only. Whoever comes in more than so many metres from the boat has to get past the first two before he may say anything at all, and
// with 20 health half of them do not (feat/ch4-rooms-b as of 366062cd, where he comes in 20 metres away; at 9 metres all of them live). DESIGN.md 5.7 asks for less than ten.
constexpr float kNearTheBoat = 10;
bool ComesInNearTheBoat() { const career::Place& place = PlaceOf(kFerry); for (const PointDef& p : place.points) if (p.id == "boat") return Length(p.at - place.start) <= kNearTheBoat; return false; }

// Whoever comes with little may say it and go, and lives; he has not won the fight, and everything says so. Whoever stays at all costs mostly falls.
void TwentyHealth(const Shard& shard) {
    struct Way { const char* name; AtFerry ferry; int lives = 0, full = 0; double aboard = 0, seconds = 0; };
    std::vector<Way> ways{{"goes as soon as he may", {0, 0, 0}}, {"sees two of them on board first", {0, 2, 0}}, {"stays at all costs", {0, 99, 0}}, {"never touches the key", {-1, 99, 0}}};
    constexpr int kFights = 60;
    for (Way& way : ways) for (int i = 0; i < kFights; ++i) {
        const std::uint64_t seed = static_cast<std::uint64_t>(i + shard.index * kFights) + 1;
        Evening one(kFerry, i % 2, 20, seed);
        one.Play(way.ferry);
        way.lives += one.fight.won; way.full += one.fight.well; way.aboard += one.fight.boarded; way.seconds += one.fight.ticks / 60.0;
        CHECK(!one.fight.left || !one.fight.well);
        const Profile before = one.profile;
        const float back = one.After(), gourd = one.fight.well ? std::min(30.0f, kWhole - before.run.health) : 0.0f;
        if (!one.fight.won) continue;
        // Whether he has gone or stayed: he stands behind the ferry, there is a way on, and those two are gone.
        CHECK(one.profile.run.fallen == kTheTwo && one.profile.run.depth == 9 && one.profile.run.won && back == gourd && one.profile.HasFlag(kFull) == one.fight.well);
        const std::string group = kFerry + "/" + std::to_string(i % 2);
        CHECK(one.director.Offers().size() == (one.fight.well ? 3u : 0u) && Knows(one.profile, group) == one.fight.well);
        if (one.fight.left) CHECK(one.profile.metEnemies == before.metEnemies && one.profile.run.health > 0 && one.profile.run.health <= 20);
        const int coins = one.profile.run.coins;
        CHECK(one.GoesOn() && one.profile.run.depth == 10 && one.profile.run.fallen == kTheTwo && one.profile.run.coins == coins + 3 * RoomIn(All(), 3, kFerry).threatBudget);
        CHECK(Has(one.profile.seenRooms, kFerry));                                                                  // it has been told: the next time the ferry is a room like any other
    }
    for (const Way& way : ways) std::printf("  with 20 health to the ferry, %-32s lives in %3.0f%%, all six on board in %3.0f%%, %.1f of them, %.0f s\n", way.name, Share(way.lives, kFights), Share(way.full, kFights), way.aboard / kFights, way.seconds / kFights);
    CHECK(ways[0].full == 0 && ways[0].lives >= ways[2].lives + 0.25 * kFights);
    if (ComesInNearTheBoat()) CHECK(ways[0].lives >= 0.95 * kFights);
    else std::printf("  OPEN: he comes in too far from the boat to say it and live, see DESIGN.md 5.7. SourceArt/rooms/%s.json, markers.start\n", kFerry.c_str());
}

// A gourd of water from the boat that has got away full, once, as far as it fits, and on top of what a hard fight gives back. Not for whoever is on board himself, and not in any other
// room with a goal.
void TheGourd() {
    const auto after = [](const std::string& room, bool well, float health, const char* risk = "") {
        Evening one(room, 0, health, 3, risk);
        one.director.EncounterDone(well);
        const float back = one.director.FightWon();
        CHECK(one.director.FightWon() == 0);
        one.Quit();
        CHECK(one.director.FightWon() == 0);
        return back;
    };
    CHECK(after(kFerry, true, 50) == 30 && after(kFerry, true, kWhole - 12) == 12 && after(kFerry, true, kWhole) == 0);
    CHECK(after(kFerry, false, 50) == 0);
    for (const std::string& other : {kRedCamp, kMarch}) CHECK(after(other, true, 50) == 0);
    const float hard = static_cast<float>(Red().hardHeal);
    CHECK(hard > 0 && after(kFerry, true, 20, "risk_three") == hard + 30 && after(kFerry, false, 20, "risk_three") == hard && after(kRedCamp, true, 20, "risk_three") == hard);
    // Nobody has told the rules that the goal is over: what is not known to have gone well gives nothing.
    Evening silent(kFerry, 0, 50, 3);
    CHECK(silent.director.FightWon() == 0);
}

// He has said it and falls: the boat was not full, nobody has fallen for him, the ferry is still to be told, and the next run begins like any other.
void SaysItAndFalls() {
    int fell = 0;
    for (std::uint64_t seed = 1; seed <= 40 && fell < 5; ++seed) {
        Evening one(kFerry, 0, 8, seed);
        if (one.Play({0, 99, 0}).won) continue;
        ++fell;
        CHECK((one.fight.ordered || !ComesInNearTheBoat()) && !one.fight.killer.empty() && one.fight.killer.compare(0, 6, "enemy_") == 0);
        one.After();
        const Profile dead = one.profile;
        CHECK(!dead.run.active && dead.run.fallen.empty() && !dead.HasFlag(kFull) && !Has(dead.seenRooms, kFerry) && !Knows(dead, kFerry + "/0") && dead.lastRun.killedBy == one.fight.killer);
        // The blow and the last man on board in one step: nothing that is said about a run that is over changes anything.
        one.director.EncounterDone(true); CHECK(one.director.FightWon() == 0 && one.director.Offers().empty() && SaveProfile(one.profile) == SaveProfile(dead));
        one.Quit();
        CHECK(one.director.Begin("ch4", seed + 500).ok && one.profile.run.beats == std::vector<std::string>{kFerry} && one.profile.run.fallen.empty());
        one.profile.run.depth = 8; one.profile.run.roomId = "room_ch4_dyke";
        const std::vector<RoomChoice> doors = one.director.Doors();
        CHECK(doors.size() == 1 && doors[0].roomId == kFerry);
    }
    CHECK(fell == 5);
}

// All six are on board, and he falls to those who are still ashore. That is a death like any other: the room was not quiet yet, and the boat is not remembered.
// And whoever is struck down in the very step in which the sixth would have stepped on board has not seen it.
void FallsAfterTheSixth() {
    Evening one(kFerry, 0, 60, 3);
    const career::Place& place = PlaceOf(kFerry);
    for (const bool before : {true, false}) {
        Field s(place, 5, Bearer(kWhole), 2);
        EncounterDirector goal;
        goal.Start(one.Room().encounter, place.points, one.director.Spawns(), Four().content.threatCosts, 5);
        int boarded = 0, done = 0;
        const auto step = [&] { s.world.Step(true); for (const EncounterEvent& e : goal.Step(s.world, s.player)) { boarded += e.kind == EncounterEvent::Kind::Boarded; done += e.kind == EncounterEvent::Kind::Done; if (e.kind == EncounterEvent::Kind::Wave) for (const std::string& id : e.enemies) s.Enter(id, true); } };
        step(); goal.Order();
        for (int i = 0; i < 6 * 240 + (before ? 0 : 1); ++i) step();
        CHECK(boarded == (before ? 5 : 6) && done == !before && s.Standing() > 0);
        s.world.FindMutable(s.player)->phase = Phase::Dead;
        for (int i = 0; i < 600; ++i) step();
        CHECK(boarded == (before ? 5 : 6) && done == !before && goal.State().running == before);
    }
    one.fight.well = true; one.fight.won = false; one.fight.killer = "enemy_monk";
    one.After();
    CHECK(!one.profile.HasFlag(kFull) && one.profile.run.fallen.empty() && !Has(one.profile.seenRooms, kFerry));
}

// Put away in the middle: the room begins again as he found it. Put away afterwards: it stays as it went, the two are named once, and the same three lie there.
void PutAway() {
    for (const bool stays : {true, false}) for (int group = 0; group < 2; ++group) {
        std::uint64_t seed = 1;
        for (; seed < 40; ++seed) { Evening tried(kFerry, group, kWhole, seed); tried.Play({30, stays ? 99 : 2, 0}); if (tried.fight.won && tried.fight.well == stays) break; }
        Evening one(kFerry, group, kWhole, seed);
        const std::string door = SaveProfile(one.profile);
        const std::vector<std::string> who = one.director.Spawns();
        CHECK(who == RoomIn(All(), 3, kFerry).groups[static_cast<std::size_t>(group)]);
        one.Play({30, stays ? 99 : 2, 0});
        CHECK(one.fight.won && one.fight.well == stays && one.fight.left == !stays);
        // In the middle: what is on the disk is the door. The two who had stepped out stand in the queue again, nobody is counted, and it is played the same way once more.
        Evening again(kFerry, group, kWhole, seed);
        Good(LoadProfile(door, again.profile));
        CHECK(again.profile.run.fallen.empty() && !again.profile.run.won && !again.profile.HasFlag(kFull) && again.director.Spawns() == who && again.director.FightWon(false) == 0);
        Good(LoadProfile(door, again.profile));
        again.Play({30, stays ? 99 : 2, 0});
        CHECK(again.fight.ticks == one.fight.ticks && again.fight.lost == one.fight.lost && again.fight.boarded == one.fight.boarded);
        // Afterwards.
        one.After();
        const auto ids = [&] { std::vector<std::string> out; for (const BoonDef& b : one.director.Offers()) out.push_back(b.id); return out; };
        const std::vector<std::string> three = ids();
        CHECK(three.size() == (stays ? 3u : 0u) && one.profile.run.encounterWell == stays);
        const std::string after = SaveProfile(one.profile);
        one.Quit();
        CHECK(SaveProfile(one.profile) == after && ids() == three && one.profile.run.fallen == kTheTwo);
        one.director.EncounterDone(stays); CHECK(one.director.FightWon() == 0 && SaveProfile(one.profile) == after);        // said twice it is not done twice
        if (stays) { one.director.EncounterDone(false); CHECK(SaveProfile(one.profile) == after); }                           // and what has gone well has gone well
        if (stays) { CHECK(one.director.Take(three[0]).ok); one.Quit(); CHECK(ids().empty()); }
        else for (const BoonDef& b : All().boons) CHECK(!one.director.Take(b.id).ok);
        // The names go with him to the lord, through every save, and end with the run.
        CHECK(one.GoesOn()); one.Quit(); CHECK(one.profile.run.fallen == kTheTwo && one.director.Offers().size() == 3);
        one.director.FightWon();
        CHECK(one.GoesOn() && one.Room().kind == RoomKind::Boss); one.Quit(); CHECK(one.profile.run.fallen == kTheTwo);
        const RunSummary end = one.director.DefeatBoss();
        CHECK(end.victory && one.profile.run.fallen.empty() && one.profile.HasFlag(kFull) == stays);
    }
    // Once full is full: that flag speaks of what he has brought about, not of the last time (ARCHITECTURE.md 13.1). Whoever goes on board early on a later run does not lose it.
    Evening later(kFerry, 0, kWhole, 2);
    later.profile.SetFlag(kFull);
    later.Play({0, 0, 0}); later.After();
    CHECK(later.fight.left && later.profile.HasFlag(kFull) && later.director.Offers().empty());
}

// He never touches the key. They step out by themselves after ten seconds, the six go on board all the same, and nothing is held against him.
void NeverTouchesTheKey(const Shard& shard) {
    constexpr int kFights = 40;
    int won[2] = {}, well[2] = {}; double seconds[2] = {};
    for (int i = 0; i < kFights; ++i) for (const bool says : {false, true}) {
        Evening one(kFerry, i % 2, kWhole, static_cast<std::uint64_t>(i + shard.index * kFights) + 100);
        one.Play({says ? 30 : -1, 99, 0});
        CHECK((one.fight.ordered == says || (says && !ComesInNearTheBoat())) && !one.fight.left && (!one.fight.won || (one.fight.well && one.fight.boarded == 6)));
        won[says] += one.fight.won; well[says] += one.fight.well; seconds[says] += one.fight.ticks / 60.0 / kFights;
        one.After();
        if (one.fight.won) CHECK(one.profile.HasFlag(kFull) && one.director.Offers().size() == 3 && one.GoesOn());
    }
    std::printf("  whole to the ferry: says it, lives in %.0f%%, %.0f s; never touches the key, %.0f%%, %.0f s\n", Share(won[1], kFights), seconds[1], Share(won[0], kFights), seconds[0]);
    CHECK(won[0] >= 0.7 * kFights && std::abs(won[0] - won[1]) <= 0.25 * kFights && seconds[0] > seconds[1]);
}

// Whoever only runs until the six are on board, and fights then. He has it easier than he who holds the landing: everybody goes for him, nobody for the boat, and as long as he
// strikes nobody down no more than four come (kMostAshore). To let the six wait while he is far from the boat does not mend it, tried with 6 to 10 metres: whoever fights
// where the enemies are waits for them for ever, and whoever runs round the whole place loses no more than before. So it stays, and this says what it is worth.
struct Runner {
    Vec2 round; float far;
    Goal* goal;
    WithBanner<Retainer> then;
    Command operator()(Sim& s) {
        if (!goal->running) return then(s);
        const Vec2 out = s.Hero().position - round; const float now = Length(out);
        const Vec2 along = now > 0.1f ? Side(Normalized(out)) : Vec2{0, 1};
        return Run(along + Normalized(out) * ((far - now) * 0.6f));
    }
};
void OnlyRuns(const Shard& shard) {
    constexpr int kFights = 40;
    struct Way { const char* name; float round, far; int lives = 0; double lost = 0, seconds = 0; };
    std::vector<Way> ways{{"holds the landing", 0, 0}, {"runs round the whole place", 0, 0.82f}, {"runs round the far half", 0.42f, 0.42f}};
    for (Way& way : ways) for (int i = 0; i < kFights; ++i) {
        const std::uint64_t seed = static_cast<std::uint64_t>(i + shard.index * kFights) + 300;
        Evening one(kFerry, i % 2, kWhole, seed);
        const float edge = PlaceOf(kFerry).edge;
        Goal goal;
        if (way.far == 0) one.Play({30, 99, 0});
        else { Runner man{{way.round * edge, 0}, way.far * edge, &goal, WithBanner(Retainer(kAverage, Practised(kAverage.same.hands, 4), one.past, seed, {}, nullptr, true, &goal))}; one.PlayAs(man, {0, 99, 0}, &goal); }
        way.lives += one.fight.won; way.lost += static_cast<double>(one.fight.lost) / kFights; way.seconds += one.fight.ticks / 60.0 / kFights;
    }
    for (const Way& way : ways) std::printf("  whole to the ferry, %-28s lives in %3.0f%%, loses %3.0f, %.0f s\n", way.name, Share(way.lives, kFights), way.lost, way.seconds);
    CHECK(ways[0].lives >= 0.8 * kFights && ways[2].lost >= 15 && ways[2].seconds >= 26);              // it costs blood and time all the same
}

// ---- The small banner --------------------------------------------------------------------------------------------------------------------------------------

// Whoever does not see what it is for strikes them all down, and that is a fight won like any other: the choice, the group, the way on.
void LeavesItStanding(const Shard& shard) {
    constexpr int kFights = 40;
    for (const char* risk : {"", "risk_second_wave"}) for (const bool sees : {true, false}) {
        int won = 0, taken = 0; double lost = 0;
        for (int i = 0; i < kFights; ++i) {
            const int group = i % 3;
            Evening one(kRedCamp, group, kWhole, static_cast<std::uint64_t>(i + shard.index * kFights) + 600, risk);
            one.Play({}, sees);
            won += one.fight.won; taken += one.fight.well; lost += static_cast<double>(one.fight.lost) / kFights;
            if (!one.fight.won) { one.After(); CHECK(one.profile.run.fallen.empty()); continue; }
            one.profile.run.health = 50;
            const float back = one.After();
            CHECK(back == (*risk ? 35 : 0) && one.profile.run.health == 50 + back);                       // twice as many, and what that gives, whether he has taken the banner or not
            CHECK(one.profile.run.fallen.empty() && one.profile.run.encounterWell == one.fight.well && Knows(one.profile, kRedCamp + "/" + std::to_string(group)) && one.director.Offers().size() == 3 && one.GoesOn());
        }
        std::printf("  the red camp%s, %s: lives in %3.0f%%, takes the banner in %3.0f%%, loses %.0f\n", *risk ? " with a second wave" : "", sees ? "sees what it is for" : "does not see it", Share(won, kFights), Share(taken, kFights), lost);
    }
}

// Those who are still to come are not forgotten when he has taken it, and the last man who sits down ends the fight.
void WhoSits() {
    const RoomDef& room = RoomIn(All(), 3, kRedCamp);
    const career::Place& place = PlaceOf(kRedCamp);
    Vec2 at{}; for (const PointDef& p : place.points) if (p.id == "banner") at = p.at;
    for (const int toCome : {0, 2}) {
        Field s(place, 9, Bearer(kWhole), 1);
        EncounterDirector goal;
        goal.Start(room.encounter, place.points, room.groups[0], Four().content.threatCosts, 9);
        const FighterId last = s.Join("enemy_charger", at + Vec2{8, 0});
        s.world.SetTransform(s.player, at, {1, 0});
        int seized = 0, done = 0;
        for (int i = 0; i < 90; ++i) { s.world.Step(true); for (const EncounterEvent& e : goal.Step(s.world, s.player, toCome)) { seized += e.kind == EncounterEvent::Kind::Seized && e.who == last && s.world.SitDown(e.who); done += e.kind == EncounterEvent::Kind::Done && e.well; } }
        CHECK(seized == 1 && done == 1 && s.Standing() == 0 && !s.world.Seated(last).empty() && !goal.State().running);
        for (int i = 0; i < 300; ++i) { s.world.Step(true); CHECK(goal.Step(s.world, s.player, toCome).empty()); }
        CHECK(s.world.Find(last)->out && InFight(s.Hero()));                                       // he does not get up any more
        // Nobody sits down for a dead man: struck down in the last step before it is his, he has not taken it.
        Field dead(place, 9, Bearer(kWhole), 1);
        EncounterDirector lost;
        lost.Start(room.encounter, place.points, room.groups[0], Four().content.threatCosts, 9);
        dead.Join("enemy_charger", at + Vec2{8, 0});
        dead.world.SetTransform(dead.player, at, {1, 0});
        for (int i = 0; i < 89; ++i) { dead.world.Step(true); CHECK(lost.Step(dead.world, dead.player, toCome).empty()); }
        dead.world.FindMutable(dead.player)->phase = Phase::Dead;
        for (int i = 0; i < 100; ++i) { dead.world.Step(true); CHECK(lost.Step(dead.world, dead.player, toCome).empty()); }
        CHECK(dead.Standing() == 1);
    }
}

// ---- His own banner ----------------------------------------------------------------------------------------------------------------------------------------

// The first room of the chapter: whoever leaves the banner in the bag gets through as well, and nobody holds it against him. In a later run a taisho walks through here with it, too.
// The men of this room are soon struck down, by a program sooner than by a person, and then there is nobody left to hold it against: that is not his fault either. Whoever wants to
// see it through plants it, stays in the circle and only defends himself, and mostly sees it through before they have cut it down.
struct Patient {
    Goal* goal;
    Retainer man;
    int planted = 0;
    Command operator()(Sim& s) {
        const Command c = man(s);
        const Fighter& me = s.Hero();
        if (!goal->running) return c;
        const Prop* mine = s.world.BannerOf(s.player);
        if (!mine) {
            if (Living(s) == 0 || me.plant.wait > 0 || me.phase != Phase::Idle) return c;
            ++planted; s.world.Submit(s.player, {CommandKind::Plant, {}, {}});
            return {};
        }
        const Vec2 home = mine->position - me.position;
        const bool strays = Length(home) > me.def.banner.radius * 0.5f;
        return c.kind == CommandKind::Attack || c.kind == CommandKind::Move ? (strays ? Run(home) : Command{}) : c;
    }
};
void LeavesItInTheBag(const Shard& shard) {
    constexpr int kFights = 40;
    struct Way { const char* name; int won = 0, held = 0; double lost = 0, seconds = 0; };
    std::vector<Way> ways{{"leaves it in the bag"}, {"plants it and fights"}, {"plants it and holds it"}};
    for (int i = 0; i < kFights; ++i) for (std::size_t how = 0; how < ways.size(); ++how) {
        const std::uint64_t seed = static_cast<std::uint64_t>(i + shard.index * kFights) + 900;
        Evening one(kMarch, i % 2, kWhole, seed);
        Goal goal;
        Retainer alone(kAverage, kAverage.same.hands, one.past, seed, {}, nullptr, true, &goal);
        if (how == 0) one.PlayAs(alone, {}, &goal);
        else if (how == 1) one.Play();
        else { Patient patient{&goal, alone}; one.PlayAs(patient, {}, &goal); }
        Way& way = ways[how];
        way.won += one.fight.won; way.held += one.fight.well; way.lost += static_cast<double>(one.fight.lost) / kFights; way.seconds += one.fight.ticks / 60.0 / kFights;
        if (!one.fight.won) continue;
        one.After();
        CHECK(one.profile.run.encounterWell == one.fight.well && one.profile.run.fallen.empty() && one.director.Offers().size() == 3 && Knows(one.profile, kMarch + "/" + std::to_string(i % 2)) && one.GoesOn());
    }
    for (const Way& way : ways) std::printf("  the marching camp, %-24s lives in %3.0f%%, holds it in %3.0f%%, loses %.0f, %.0f s\n", way.name, Share(way.won, kFights), Share(way.held, kFights), way.lost, way.seconds);
    CHECK(ways[0].held == 0 && ways[2].held >= 0.5 * kFights);
    for (const Way& way : ways) CHECK(way.won >= 0.9 * kFights);
    for (const Rank rank : {Rank::Hatamoto, Rank::Taisho}) CHECK(HeroIn(All(), "ch4", rank).banner.radius > 0);
}

// He has begun to give his banner up, the last of them who stood there falls, and he is back beside the pole with the button still down. The rule takes it back on a press only: a
// program that goes on holding stands there for ever, and once one did, for five minutes.
void LetsGoOfTheButton() {
    for (const Tick held : {0, 3, 30}) {
        Sim s(11, 1, Bearer(), {});
        const auto down = [&] { s.world.Submit(s.player, {CommandKind::Plant, {}, {}}); };
        for (int i = 0; i < 240 && !s.world.BannerOf(s.player); ++i) { if (i == 0) down(); s.Step({}); }
        const Prop* pole = s.world.BannerOf(s.player);
        CHECK(pole);
        if (!pole) return;
        const Vec2 at = pole->position;
        for (int i = 0; i < 60; ++i) s.Step({});
        s.world.SetTransform(s.player, at + Vec2{4, 0}, {1, 0});
        for (Tick i = 0; i < held; ++i) { down(); s.Step({}); }
        CHECK(s.world.BannerOf(s.player) && !s.world.BannerOf(s.player)->given);
        s.world.SetTransform(s.player, at + Vec2{0.6f, 0}, {1, 0});
        WithBanner hands([](Sim&) { return Command{}; });
        for (int i = 0; i < 120; ++i) s.Step(hands(s));
        CHECK(!s.world.BannerOf(s.player) && s.Hero().plant.wait > 0);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    TwentyHealth(shard);
    NeverTouchesTheKey(shard);
    OnlyRuns(shard);
    LeavesItStanding(shard);
    LeavesItInTheBag(shard);
    if (shard.Owns(0)) { TheGourd(); SaysItAndFalls(); FallsAfterTheSixth(); }
    if (shard.Owns(1)) { PutAway(); LetsGoOfTheButton(); }
    if (shard.Owns(2)) WhoSits();
    return Report("ch4_player");
}
