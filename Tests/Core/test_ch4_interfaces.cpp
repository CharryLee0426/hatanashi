// What ARCHITECTURE.md 13 promises to everybody who fills chapter 4: the names stand, the data goes through the loaders of the game, whoever is made a hatamoto may go
// on to chapter 4 and has the banner there and nowhere else, and the game without chapter 4 stays whole.
#include "FieldCh4.h"
using namespace ch4;

namespace {

bool Contains(const std::string& text, std::string_view part) { return text.find(part) != std::string::npos; }
std::vector<std::string> MovesOf(const FighterDef& def) { std::vector<std::string> out; for (const MoveDef& move : def.moves) out.push_back(move.id); std::sort(out.begin(), out.end()); return out; }
std::vector<std::string> Sorted(std::vector<std::string> list) { std::sort(list.begin(), list.end()); return list; }

// ---- 13.1 ---------------------------------------------------------------------------------------------------------------------------------

void TheNamesStand() {
    const EnemyDef &monk = Enemy4("enemy_monk"), &drummer = Enemy4("enemy_drummer");
    CHECK(monk.archetype == Archetype::Monk && monk.threatCost == 4 && drummer.archetype == Archetype::Drummer && drummer.threatCost == 3);
    CHECK(MovesOf(monk.fighter) == Sorted({"move_monk_sweep_1", "move_monk_sweep_2", "move_monk_drop", "move_monk_butt"}) && MovesOf(drummer.fighter) == Sorted({"move_drummer_beat", "move_drummer_signal", "move_drummer_stick"}));
    CHECK(MoveNamed(monk.fighter, "move_monk_sweep_1").next == "move_monk_sweep_2" && MoveNamed(monk.fighter, "move_monk_sweep_1").telegraph == Telegraph::Undodgeable);
    // The beat hurts nobody: whoever counts blows must not count it.
    CHECK(!Harmful(MoveNamed(drummer.fighter, "move_drummer_beat")) && !Harmful(MoveNamed(drummer.fighter, "move_drummer_signal")) && Harmful(MoveNamed(drummer.fighter, "move_drummer_stick")));
    for (const Archetype kind : {Archetype::Monk, Archetype::Drummer, Archetype::AllyHold, Archetype::AllyShield}) CHECK(ai_detail::BrainOf(kind) != nullptr);

    const BossDef& higaki = Four().higaki;
    CHECK(higaki.fighter.id == "boss_higaki" && higaki.displayName == "绯垣" && higaki.phases.size() == 3 && higaki.members.empty());
    CHECK(MovesOf(higaki.fighter) == Sorted({"move_higaki_charge", "move_higaki_cut_1", "move_higaki_cut_2", "move_higaki_sweep", "move_higaki_fall", "move_higaki_shoulder", "move_higaki_plant"}));
    const char* mechanics[] = {"higaki_runs", "higaki_carries", "higaki_watched"};
    for (std::size_t i = 0; i < 3 && i < higaki.phases.size(); ++i) CHECK(higaki.phases[i].mechanic == mechanics[i] && FindMechanic(mechanics[i]) != nullptr);
    std::vector<std::string> kinds;
    for (const BossMan& man : higaki.men) { kinds.push_back(man.enemyId); CHECK(!man.name.empty()); }
    CHECK(kinds == (std::vector<std::string>{"enemy_spear_wall", "enemy_spear_wall", "enemy_ashigaru_swarmer", "enemy_ashigaru_swarmer"}));
}

void TheRoomsStand() {
    const ChapterDef& chapter = Four().content.chapters.at(3);
    CHECK(chapter.id == "ch4" && chapter.name == "赤旗" && chapter.bossId == "boss_higaki" && chapter.rooms.size() == 16 && chapter.roomsBeforeBoss == 10 && chapter.deck.size() >= 15);
    const std::vector<std::pair<std::string, EncounterKind>> goals{{"room_ch4_marching_camp", EncounterKind::HoldBanner}, {"room_ch4_red_camp", EncounterKind::Seize}, {"room_ch4_ferry", EncounterKind::Rearguard}};
    for (const RoomDef& room : chapter.rooms) {
        const auto goal = std::find_if(goals.begin(), goals.end(), [&](const auto& one) { return one.first == room.id; });
        CHECK(room.encounter.kind == (goal == goals.end() ? EncounterKind::None : goal->second) && room.kind != RoomKind::Hidden && room.clueFlags.empty() && room.id.compare(0, 9, "room_ch4_") == 0);
        // Nobody who has to hide comes where there is nothing to hide behind.
        for (const auto& group : room.groups) for (const std::string& id : group) CHECK(id != "enemy_ambusher" || Has(room.ground, "hide"));
    }
    CHECK(RoomOf4("room_ch4_ferry").encounter.wellFlag == "flag_ch4_boat_full" && RoomOf4("room_ch4_flag_field").heals == 200);
}

void EveryNewSceneIsHeard() {
    std::set<std::string> scenes;
    for (const LineDef& line : Four().lines) scenes.insert(line.scene);
    for (const char* scene : {"intro", "room_enter", "room", "veteran", "encounter_order", "encounter_ordered", "encounter_boarded", "encounter_full", "encounter_left", "encounter_fallen", "encounter_seized", "field_yours", "field_his", "field_fallen", "boss_intro", "boss_phase", "boss_defeat"}) {
        CHECK(scenes.count(scene) == 1);
        if (!scenes.count(scene)) std::printf("  no line for %s\n", scene);
    }
    // While a fight goes on nobody waits for a key, so nobody writes a name either.
    const auto line = [](const std::string& scene, const std::string& more) { std::vector<LineDef> out; const Result r = LoadLines(Parse(R"({"version":1,"lines":[{"id":"line_ch4_x","speaker":"左吉","text":"上船。","scene":")" + scene + "\"" + more + "}]}"), out); return r.ok ? std::string() : r.error; };
    for (const char* scene : {"encounter_order", "encounter_ordered", "encounter_boarded", "encounter_full", "encounter_fallen", "encounter_seized", "field_yours", "field_his", "field_fallen"}) CHECK(line(scene, "").empty() && Contains(line(scene, R"(,"write":"write_x")"), "nobody can write in the scene"));
    CHECK(!line("encounter_boardet", "").empty());
}

// A drum is heard at fourteen metres and touches nobody there: no hit, no dodge that would feed a boon, no blow that stops him while he plants or counts at a banner.
// Whatever holds, slows or pushes without hurting is a blow all the same.
void ADrumIsNoBlow() {
    const auto met = [](const MoveDef& move, bool dodges) {
        FighterDef one; one.id = "enemy_test"; one.maxHealth = 100; one.moves = {move};
        FighterDef hero = Bearer(); CombatWorld world;
        const FighterId me = world.Add(hero, Team::Player, {}, {1, 0}), foe = world.Add(one, Team::Enemy, {0.9f, 0}, {-1, 0});
        PropDef rack; rack.kind = PropKind::Rack; rack.at = {-0.5f, 0.8f}; rack.radius = 0.3f; rack.hits = 1; rack.side = Team::Player; world.AddProp(rack);
        world.Submit(foe, {CommandKind::Attack, {-1, 0}, move.id});
        int events = 0;
        for (int i = 0; i < move.startup + move.active + 40; ++i) { if (dodges && i == move.startup - 4) world.Submit(me, {CommandKind::Dodge, {0, 1}, {}}); world.Step(true); events += static_cast<int>(world.Events().size()); for (const WorldEvent& e : world.WorldEvents()) events += e.kind == WorldEventKind::PropHit; }
        return events;
    };
    MoveDef beat = MoveNamed(Enemy4("enemy_drummer").fighter, "move_drummer_beat");
    CHECK(beat.range >= 8.0f && met(beat, false) == 0 && met(beat, true) == 0 && met(MoveNamed(Enemy4("enemy_drummer").fighter, "move_drummer_signal"), false) == 0);
    // The loader sees which is which: nobody can write it in the data, and what hurts always meets people.
    for (const EnemyDef* def : {&Enemy4("enemy_drummer"), &Enemy4("enemy_monk"), &Enemy4("ally_toothless")}) for (const MoveDef& move : def->fighter.moves) CHECK(move.touches == Harmful(move));
    beat.touches = true;
    MoveDef rope = beat; rope.slow = 60; CHECK(met(rope, false) == 1);
    MoveDef fork = beat; fork.hold = 60; CHECK(met(fork, false) == 1);
    MoveDef shove = beat; shove.push = 1; CHECK(met(shove, false) == 1);
    MoveDef blow = beat; blow.damage = 1; CHECK(met(blow, false) == 2 && met(blow, true) >= 1);            // the rack as well
}

// ---- From chapter 3 to the baton -----------------------------------------------------------------------------------------------------------

void TheWayUp() {
    const RunContent& content = Four().content;
    Profile profile = Samurai();
    CHECK(!ChapterOpen(content, profile, "ch4"));
    RunDirector third(content, profile);
    CHECK(third.Begin("ch3", 5).ok);
    for (const RoomDef& room : content.chapters.at(2).rooms) if (room.kind == RoomKind::Boss) profile.run.roomId = room.id;
    CHECK(third.DefeatBoss().victory && profile.rank == Rank::Hatamoto && ChapterOpen(content, profile, "ch4"));
    RunDirector fourth(content, profile);
    CHECK(fourth.Begin("ch4", 5).ok); profile.run.roomId = "room_ch4_flag_field";
    CHECK(fourth.DefeatBoss().victory && profile.rank == Rank::Taisho && profile.HasFlag("flag_ch4_cleared"));
    // Somebody who goes back to chapter 1 afterwards is not made less than he is.
    RunDirector first(content, profile);
    CHECK(first.Begin("ch1", 5).ok); for (const RoomDef& room : content.chapters.at(0).rooms) if (room.kind == RoomKind::Boss) profile.run.roomId = room.id;
    first.DefeatBoss(); CHECK(profile.rank == Rank::Taisho);
    // The words for both promotions are there.
    for (const Rank rank : {Rank::Hatamoto, Rank::Taisho}) CHECK(!content.doorText.rankDecisions.at(static_cast<std::size_t>(rank)).empty());
    CHECK(Contains(content.doorText.rankDecisions.at(static_cast<std::size_t>(Rank::Taisho)), "采配"));
    for (const char* flag : {"flag_ch4_cleared", "flag_ch4_boat_full"}) { Profile back; CHECK(LoadProfile(SaveProfile(profile), back).ok && back.HasFlag(flag) == profile.HasFlag(flag)); }
}

void TheBannerComesWithTheChapter() {
    const RunContent& content = Four().content;
    for (const char* id : {"ch1", "ch2", "ch3", "ch4"}) for (const Rank rank : {Rank::Peasant, Rank::Ashigaru, Rank::Samurai, Rank::Hatamoto, Rank::Taisho}) {
        const FighterDef hero = HeroIn(content, id, rank);
        CHECK(hero.canPlant == (std::string_view(id) == "ch4" && rank >= Rank::Hatamoto));
        CHECK(rank < Rank::Hatamoto || hero.maxHealth == (rank == Rank::Hatamoto ? 130 : 140));
    }
    // The baton of chapter 5 is a name and no more: he fights as the hatamoto does.
    const FighterDef hatamoto = HeroIn(content, "ch4", Rank::Hatamoto), taisho = HeroIn(content, "ch4", Rank::Taisho);
    CHECK(MovesOf(hatamoto) == MovesOf(taisho) && hatamoto.parryWindow == 11 && taisho.parryWindow == 11 && Has(MovesOf(hatamoto), "move_player_flag_plant"));
}

// What FinishedOnly in the engine rests on (13.4): without the room list of chapter 4 the game is the one of three chapters, whoever has gone through chapter 3 is a
// hatamoto and stays one, and a boon that speaks of chapter 4 takes everything down with it, so its file must be left out as well.
void WithoutChapterFour() {
    const RunContent& three = Three().content;
    CHECK(three.chapters.size() == 3);
    Profile profile = Hatamoto();
    CHECK(!ChapterOpen(three, profile, "ch4") && ChapterOpen(three, profile, "ch3") && !ReachedChapter(three, "ch3", "ch4") && !HeroIn(three, "ch3", Rank::Hatamoto).canPlant);
    RunDirector director(three, profile);
    CHECK(!director.Begin("ch4", 5).ok && !profile.run.active);
    Profile back; CHECK(LoadProfile(SaveProfile(profile), back).ok && back.rank == Rank::Hatamoto);
    // A boon that is there already, once more under another name and for chapter 4 only: so nothing but the chapter can be wrong with it.
    JsonValue boon = Parse(ReadData("run/boons_chapter2.json"));
    std::vector<JsonValue>& list = [&]() -> std::vector<JsonValue>& { for (auto& [key, value] : boon.object) if (key == "boons") return value.array; std::abort(); }();
    list.resize(1);
    const auto set = [&](const std::string& key, const char* text) { for (auto& [name, value] : list[0].object) if (name == key) { value = Parse(text); return; } list[0].object.push_back({key, Parse(text)}); };
    set("id", "\"boon_test_of_chapter_4\""); set("fromChapterId", "\"ch4\"");
    const auto with = [&](bool fourth) {
        std::vector<JsonValue> files;
        for (const char* name : {"run/boons_ashigaru.json", "run/boons_chapter2.json", "run/boons_peasant.json", "run/chapter1.json", "run/chapter2.json", "run/doors.json"}) files.push_back(Parse(ReadData(name)));
        files.push_back(Placeholder3("run/chapter3.json"));
        if (fourth) files.push_back(Placeholder4("run/chapter4.json"));
        files.push_back(boon);
        RunContent out; const Result r = LoadRunContent(files, Four().catalog, out); return r.ok ? std::string() : r.error;
    };
    const std::string together = with(true), alone = with(false);
    CHECK(together.empty() && Contains(alone, "ch4"));
    if (!together.empty()) std::printf("  with chapter 4: %s\n", together.c_str());
    std::printf("  a boon of chapter 4 without chapter 4 is refused with: %s\n", alone.c_str());
}

}  // namespace

int main() {
    TheNamesStand(); TheRoomsStand(); EveryNewSceneIsHeard(); ADrumIsNoBlow();
    TheWayUp(); TheBannerComesWithTheChapter(); WithoutChapterFour();
    return Report("ch4_interfaces");
}
