// Chapter 3 as data and as a chapter: everything loads through the loaders of the game, the fights can be stood, and a thousand players go through it
// until they clear it (DESIGN.md 1.4, 5.2, 6 and 8.4). Until the packages of chapter 3 have written their files, these are the placeholders in
// Tests/Data/chapter3; afterwards the same tests hold for the real ones.
// Shards: 4
#include "Room.h"
#include "Chapter3.h"
#include <map>
using namespace room;

namespace {

constexpr int kSeeds = 1000;
bool Within(const std::vector<std::string>& list, const std::string& id) { return std::find(list.begin(), list.end(), id) != list.end(); }
bool Expect(bool good, std::uint64_t seed, int run, const std::string& what) {
    ++g_checks;
    if (!good && ++g_failures <= 40) std::printf("FAIL seed %llu, run %d: %s\n", static_cast<unsigned long long>(seed), run, what.c_str());
    return good;
}
int Total(const RunContent& content, const std::vector<std::string>& group) { int sum = 0; for (const auto& id : group) for (const auto& [name, cost] : content.threatCosts) if (name == id) sum += cost; return sum; }

void WhatThereIs() {
    CHECK(Three().enemies.size() == 3);
    const EnemyDef &duelist = Enemy3("enemy_duelist"), &ambusher = Enemy3("enemy_ambusher"), &grappler = Enemy3("enemy_grappler");
    CHECK(duelist.archetype == Archetype::Duelist && duelist.threatCost == 3 && ambusher.archetype == Archetype::Ambusher && ambusher.threatCost == 2 && grappler.archetype == Archetype::Grappler && grappler.threatCost == 2);
    // DESIGN.md 3.2: the three cuts come in one string that no parry stops but the last; the fork holds; the rope slows; the shove pushes.
    const MoveDef &first = MoveNamed(duelist.fighter, "move_duelist_cut_1"), &second = MoveNamed(duelist.fighter, "move_duelist_cut_2"), &third = MoveNamed(duelist.fighter, "move_duelist_cut_3");
    CHECK(first.next == second.id && second.next == third.id && third.next.empty() && first.unbroken && second.unbroken && !third.unbroken);
    const MoveDef &fork = MoveNamed(grappler.fighter, "move_grappler_hook"), &rope = MoveNamed(grappler.fighter, "move_grappler_rope");
    CHECK(fork.hold == 90 && fork.telegraph == Telegraph::Unparryable && rope.slow == 120 && rope.projectileSpeed == 14.0f && !rope.blockOnly && MoveNamed(grappler.fighter, "move_grappler_shove").push == 2.0f);
    CHECK(!Harmful(MoveNamed(ambusher.fighter, "move_ambusher_vanish")) && Within(ambusher.ground.empty() ? std::vector<std::string>{} : std::vector<std::string>{ambusher.ground}, "hide"));

    const BossDef& twins = Three().twins;
    CHECK(twins.fighter.id == "boss_twins" && twins.members.size() == 2 && twins.members[0].fighter.id == "boss_saku" && twins.members[1].fighter.id == "boss_nozomi" && twins.displayName == "望" && twins.members[0].displayName == "朔");
    CHECK(twins.phases.size() == 3 && twins.phases[0].mechanic == "twin_even" && twins.phases[1].mechanic == "twin_long_short" && twins.phases[2].mechanic == "twin_empty");
    for (const BossPhaseDef& phase : twins.phases) CHECK(FindMechanic(phase.mechanic) != nullptr);

    const RunContent& content = Three().content;
    const ChapterDef& chapter = content.chapters.at(2);
    int hidden = 0;
    for (const RoomDef& room : chapter.rooms) hidden += room.kind == RoomKind::Hidden;
    CHECK(content.chapters.size() == 3 && chapter.id == "ch3" && chapter.rooms.size() == 17 && hidden == 1 && chapter.roomsBeforeBoss == 10 && chapter.halfDepth == 5 && chapter.hardHeal == 25 && chapter.deck.size() >= 14);
    CHECK(chapter.startRank == Rank::Samurai && chapter.promotesTo == Rank::Hatamoto && chapter.bossId == twins.fighter.id && RoomIn(content, 2, "room_ch3_ledger_court").heals == 200);
    // Whoever is made a hatamoto is told what that means.
    CHECK(content.doorText.rankDecisions.size() == 5 && !content.doorText.rankDecisions[static_cast<std::size_t>(Rank::Hatamoto)].empty());

    const ChapterStory* story = nullptr;
    for (const ChapterStory& one : Three().stories) if (one.chapter == "ch3") story = &one;
    CHECK(story && story->bossSpeakers.size() == 2 && story->clues.size() == 3 && Within(story->walkUp, "严景"));
    for (const char* scene : {"intro", "boss_intro", "boss_defeat"}) CHECK(std::any_of(Three().lines.begin(), Three().lines.end(), [&](const LineDef& line) { return line.scene == scene; }));
    for (const int phase : {1, 2}) CHECK(std::any_of(Three().lines.begin(), Three().lines.end(), [&](const LineDef& line) { return line.scene == "boss_phase" && line.phase == phase; }));
}

// Whatever brains there are: twice the same, nobody falls over the data, and the twins strike in all three phases, both of them while both are there.
void TheyCanBeFought() {
    const RunContent& content = Three().content;
    const auto fight = [&](const std::vector<std::string>& group) {
        Sim sim(77, 2, HeroOf(Rank::Samurai, 100000.0f), {});
        for (std::size_t i = 0; i < group.size(); ++i) {
            const EnemyDef* def = nullptr;
            for (const EnemyDef& one : Three().enemies) if (one.fighter.id == group[i]) def = &one;
            const std::vector<JsonValue>& second = [] () -> const std::vector<JsonValue>& { static const std::vector<JsonValue> list = List("enemies/chapter2.json", "enemies"); return list; }();
            EnemyDef two;
            for (const JsonValue& json : second) if (!def && json.Str("id", "") == group[i]) { Good(LoadEnemy(json, two)); def = &two; }
            if (!def) def = &Enemy(group[i]);
            const Vec2 at{5.0f + static_cast<float>(i), static_cast<float>(i) * 1.5f - 2.0f};
            sim.enemies.push_back({sim.world.Add(def->fighter, Team::Enemy, at, Vec2{} - at), *def, {}});
        }
        float lost = 0.0f;
        for (int tick = 0; tick < 60 * 20; ++tick) { sim.Step({}); for (const CombatEvent& e : sim.world.Events()) if (e.target == sim.player) lost += e.damage; }
        return lost;
    };
    for (const char* id : {"room_ch3_castle_road", "room_ch3_ledger_outer", "room_ch3_book_corridor"}) for (const auto& group : RoomIn(content, 2, id).groups) CHECK(fight(group) == fight(group));

    const BossDef& twins = Three().twins;
    for (const float share : {1.0f, 0.5f, 0.2f}) {
        CombatWorld world;
        Rng rng(5);
        const FighterId hero = world.Add(HeroOf(Rank::Samurai, 100000.0f), Team::Player, {}, {1, 0});
        const std::vector<FighterId> ids = AddBoss(world, twins, {4, 0}, {-1, 0});
        std::vector<BrainMemory> minds(ids.size());
        for (std::size_t i = 0; i < ids.size(); ++i) world.Submit(ids[i], ThinkBoss(twins, minds[i], world, ids[i], hero, rng));
        world.Step(true);
        if (share < 1.0f) world.Inflict(hero, ids[0], twins.fighter.maxHealth * (1.0f - share), 0.0f, "test");
        std::set<FighterId> struck;
        for (int tick = 0; tick < 60 * 40; ++tick) {
            for (std::size_t i = 0; i < ids.size(); ++i) world.Submit(ids[i], ThinkBoss(twins, minds[i], world, ids[i], hero, rng));
            world.Step(true);
            for (const CombatEvent& e : world.Events()) if (e.target == hero && e.damage > 0.0f) struck.insert(e.attacker);
        }
        CHECK(struck.size() == (share < 0.3f ? 1u : 2u) && struck.count(ids[0]) == 1);
        CHECK(world.Find(ids[1])->out == (share < 0.3f) && minds[0].bossPhase == (share == 1.0f ? 0 : share == 0.5f ? 1 : 2));
    }
}

// The crossing: the first swordsman comes alone, the other two together once he has fallen. DESIGN.md 5.2: those two take turns.
void OneAfterAnother() {
    const auto in = [](const RunContent& content, const char* id) {
        Profile profile = Samurai();
        RunDirector director(content, profile);
        CHECK(director.Begin("ch3", 7).ok);
        profile.run.roomId = id;
        profile.run.depth = 5;
        profile.run.group = 0;
        const FightPlan plan = director.Plan();
        std::vector<std::vector<std::string>> parts{plan.enemies};
        for (const WaveDef& wave : plan.waves) { CHECK(wave.whenLeft == 0 && wave.after == 0); parts.push_back(wave.enemies); }     // no horn: he only steps up
        CHECK(plan.veteran == -1 && director.Spawns() == RoomIn(content, 2, id).groups[0]);
        director.FightWon();
        CHECK(Within(profile.metEnemies, "enemy_duelist"));
        return parts;
    };
    using Parts = std::vector<std::vector<std::string>>;
    const std::string sword = "enemy_duelist";
    CHECK(RoomIn(Three().content, 2, "room_ch3_duel_crossing").alone == 1 && in(Three().content, "room_ch3_duel_crossing") == (Parts{{sword}, {sword, sword}}));
    CHECK(in(Three().content, "room_ch3_execution_ground").size() == 1);              // the other elite room: all at once, as ever

    const auto changed = [](const std::string& room, const std::string& from, const std::string& to, RunContent& out) {
        std::string text = ReadData("run/chapter3.json");
        const std::size_t at = text.find(from, text.find("\"" + room + "\""));
        CHECK(at != std::string::npos);
        text.replace(at, from.size(), to);
        return LoadThree(Three().catalog, Parse(text), out);
    };
    RunContent two, bad;
    CHECK(changed("room_ch3_duel_crossing", "\"alone\": 1", "\"alone\": 2", two).ok && in(two, "room_ch3_duel_crossing") == (Parts{{sword}, {sword}, {sword}}));
    const auto refuses = [&](const std::string& room, const std::string& from, const std::string& to, const std::string& words) {
        const Result read = changed(room, from, to, bad);
        CHECK(!read.ok && read.error.find(room) != std::string::npos && read.error.find(words) != std::string::npos);
    };
    refuses("room_ch3_duel_crossing", "\"alone\": 1", "\"alone\": 0", "alone must be a whole number from 1 to 5");
    refuses("room_ch3_duel_crossing", "\"alone\": 1", "\"alone\": 3", "every group must have somebody left");
    refuses("room_ch3_store_lane", "\"kind\": \"combat\"", "\"alone\": 1, \"kind\": \"combat\"", "only for an elite room");        // a risk or a group of the deck could come there
    refuses("room_ch3_tea_hut", "\"kind\": \"rest\"", "\"alone\": 1, \"kind\": \"rest\"", "only for an elite room");
}

struct Tally {
    int runs = 0, layers = 0, single = 0, deck = 0, own = 0, fourth = 0, fourthSame = 0, strangeRooms = 0, mounds = 0, cleared = 0, clearedWithBoth = 0;
    std::map<int, int> tea, market;
    std::set<std::string> groups, rooms;
} tally;

struct Memory3 { std::set<std::string> met, pairs, left; std::size_t beats = 0; };
const std::vector<std::string>& Beats() {
    static const std::vector<std::string> beats = [] { std::vector<std::string> out; for (const RoomDef& room : Three().content.chapters.at(2).rooms) if (room.beat) out.push_back(room.id); std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return RoomIn(Three().content, 2, a).depthMin < RoomIn(Three().content, 2, b).depthMin; }); return out; }();
    return beats;
}

void Career(std::uint64_t seed) {
    const RunContent& content = Three().content;
    const ChapterDef& chapter = content.chapters.at(2);
    const auto ids = [&](const RoomDef& room, int index) -> const std::vector<std::string>& { const int own = static_cast<int>(room.groups.size()); return index < own ? room.groups[static_cast<std::size_t>(index)] : chapter.deck[static_cast<std::size_t>(index - own)]; };
    Profile profile = Samurai();
    Rng dice(seed * 977 + 5);
    Memory3 mind;
    mind.met = {"enemy_ashigaru_swarmer", "enemy_spear_wall", "enemy_charger", "enemy_archer", "enemy_shield_bearer", "enemy_musketeer", "enemy_bomber"};
    if (dice.Below(4) == 0) { std::erase(profile.metEnemies, "enemy_bomber"); mind.met.erase("enemy_bomber"); }          // who went round every bomber in chapter 2
    for (int run = 1; run <= 8; ++run) {
        const auto expect = [&](bool good, const std::string& what) { return Expect(good, seed, run, what); };
        RunDirector director(content, profile);
        if (run == 2) { profile.SetFlag("clue_ch3_marching_count"); director.SyncClues(); }                              // at the ferry, from the first time he comes back
        director.SetBaseHealth(120.0f, HelpingHand(content, profile, "ch3"));
        if (!expect(director.Begin("ch3", dice.Next()).ok, "begin")) return;
        const bool whole = dice.Below(4) == 0;
        const int last = whole ? chapter.roomsBeforeBoss : 1 + static_cast<int>(dice.Below(static_cast<std::uint32_t>(chapter.roomsBeforeBoss)));
        ++tally.runs;
        std::map<std::string, std::vector<int>> seenAt;
        bool mound = false;
        for (int depth = 1; depth <= last; ++depth) {
            std::vector<RoomChoice> doors = director.Doors();
            // The mound: open as soon as he has two of the three clues, from its depth on, beside the other doors, once in a run.
            const auto clues = std::count_if(chapter.rooms.begin(), chapter.rooms.end(), [](const RoomDef&) { return false; }) + profile.HasFlag("clue_ch3_blank_stakes") + profile.HasFlag("clue_ch3_red_thread") + profile.HasFlag("clue_ch3_marching_count");
            const auto hidden = std::find_if(doors.begin(), doors.end(), [](const RoomChoice& door) { return door.kind == RoomKind::Hidden; });
            expect(profile.HasFlag("flag_ch3_mound_open") == (clues >= 2), "the mound opens with two clues of three");
            if (hidden != doors.end()) {
                expect(clues >= 2 && !mound && hidden->roomId == "room_ch3_nameless_mound" && doors.size() >= 2, "a hidden door where it does not belong");
                if (dice.Below(2)) {
                    const int before = profile.run.depth;
                    if (!expect(director.Enter(hidden->roomId).ok && profile.run.depth == before && director.Spawns().size() == 6, "into the mound")) return;
                    expect(profile.HasFlag("flag_ch3_nameless_mound_found"), "the mound is found");
                    director.FightWon();
                    const std::vector<BoonDef> offers = director.Offers();
                    if (!offers.empty()) director.Take(offers[0].id);
                    mound = true;
                    ++tally.mounds;
                    doors = director.Doors();
                }
                std::erase_if(doors, [](const RoomChoice& door) { return door.kind == RoomKind::Hidden; });
            }
            if (!expect(!doors.empty(), "a dead end")) return;
            const bool beatHere = mind.beats < Beats().size() && RoomIn(content, 2, Beats()[mind.beats]).depthMin == depth;
            if (beatHere) expect(doors.size() == 1 && doors[0].roomId == Beats()[mind.beats], "an unseen beat must be the only door of its depth");
            int plain = 0, strangers = 0;
            for (const RoomChoice& door : doors) {
                const RoomDef& room = RoomIn(content, 2, door.roomId);
                seenAt[door.roomId].push_back(depth);
                plain += room.kind == RoomKind::Combat;
                expect((room.depthMin <= depth && depth <= room.depthMax) || (room.kind == RoomKind::Combat && mind.left.count(room.id)), room.id + " at depth " + std::to_string(depth));
                if (door.group < 0) continue;
                const std::vector<std::string>& group = ids(room, door.group);
                std::set<std::string> strange;
                for (const auto& id : group) if (!mind.met.count(id)) strange.insert(id);
                strangers += strange.size() > 1;
                for (const auto& [id, ground] : content.needsGround) expect(!Within(group, id) || Within(room.ground, ground), id + " without his ground in " + room.id);
                expect(door.group < static_cast<int>(room.groups.size()) ? Total(content, group) <= room.threatBudget : Total(content, group) <= chapter.budgets[static_cast<std::size_t>(depth - 1)], "too much for " + room.id);
            }
            if (!beatHere) { ++tally.layers; tally.single += doors.size() == 1; expect(plain > 0, "no plain fight at depth " + std::to_string(depth)); }
            tally.strangeRooms += strangers;
            expect(strangers == 0, "a door with two kinds that he has never beaten");

            const RoomChoice door = doors[dice.Below(static_cast<std::uint32_t>(doors.size()))];
            if (!expect(director.Enter(door.roomId).ok && profile.run.depth == depth, "enter " + door.roomId)) return;
            const RoomDef& room = RoomIn(content, 2, door.roomId);
            tally.rooms.insert(room.id);
            for (const std::string& clue : room.clueFlags) if (dice.Below(8)) { expect(director.FindClue(clue).ok, "clue"); director.SyncClues(); }
            if (door.group >= 0) {
                const std::vector<std::string>& group = ids(room, door.group);
                const bool own = door.group < static_cast<int>(room.groups.size());
                const std::string key = own ? room.id + "/" + std::to_string(door.group) : "ch3/" + std::to_string(door.group - static_cast<int>(room.groups.size()));
                tally.groups.insert(key);
                ++(own ? tally.own : tally.deck);
                if (run == 4) { ++tally.fourth; tally.fourthSame += mind.pairs.count(room.id + key) > 0; }
                mind.pairs.insert(room.id + key);
                const FightPlan plan = director.Plan();
                std::size_t there = plan.enemies.size();
                for (const WaveDef& wave : plan.waves) there += profile.run.risk == "risk_second_wave" ? 0 : wave.enemies.size();
                expect(there == group.size() && (plan.waves.size() == (room.alone > 0) || !profile.run.risk.empty()), "everybody of the group comes, and only once");
                if (depth == last && !whole) break;
                director.FightWon();
                mind.met.insert(group.begin(), group.end());
            } else if (depth == last && !whole) break;
            const std::vector<BoonDef> offers = director.Offers();
            if (!offers.empty() && room.kind != RoomKind::Shop) director.Take(offers[dice.Below(static_cast<std::uint32_t>(offers.size()))].id);
            mind.left.insert(room.id);
            if (beatHere) ++mind.beats;
        }
        for (const RoomDef& room : chapter.rooms) if (whole && (room.kind == RoomKind::Rest || room.kind == RoomKind::Shop || room.kind == RoomKind::Elite || !room.clueFlags.empty()) && room.kind != RoomKind::Hidden) expect(seenAt[room.id].size() == 1, room.id + " was offered " + std::to_string(seenAt[room.id].size()) + " times");
        for (const int depth : seenAt["room_ch3_tea_hut"]) ++tally.tea[depth];
        for (const int depth : seenAt["room_ch3_night_market"]) ++tally.market[depth];
        if (whole) {
            std::vector<RoomChoice> doors = director.Doors();
            std::erase_if(doors, [](const RoomChoice& door) { return door.kind == RoomKind::Hidden; });
            if (!expect(doors.size() == 1 && doors[0].kind == RoomKind::Boss && director.Enter(doors[0].roomId).ok, "the way to the twins")) return;
            expect(profile.run.health == director.ApplyBoons([&] { FighterDef hero; hero.maxHealth = director.BaseHealth(); return hero; }()).maxHealth, "he has got his breath back");
            expect(director.Spawns() == std::vector<std::string>{chapter.bossId}, "who waits there");
            if (dice.Below(2)) {
                director.DefeatBoss();
                ++tally.cleared;
                tally.clearedWithBoth += profile.HasFlag("flag_ch3_mound_open");
                expect(profile.rank == Rank::Hatamoto && profile.HasFlag("flag_ch3_cleared"), "victory");
                return;
            }
            director.Die("boss_saku");
            continue;
        }
        const std::vector<std::string> there = director.Spawns();
        director.Die(there.empty() ? "" : there[dice.Below(static_cast<std::uint32_t>(there.size()))]);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    if (shard.Owns(0)) { WhatThereIs(); OneAfterAnother(); TheyCanBeFought(); }
    Three();
    for (int seed = 1; seed <= kSeeds; ++seed) if (shard.Owns(seed)) Career(static_cast<std::uint64_t>(seed));
    const auto share = [](int part, int all) { return all ? 100.0 * part / all : 0.0; };
    std::printf("  %d runs, one door on %.2f%% of the depths without a new beat; %d fights with the room's own groups, %d from the deck; in the fourth run %.1f%% are a room and a group he knows\n", tally.runs, share(tally.single, tally.layers), tally.own, tally.deck, share(tally.fourthSame, tally.fourth));
    for (const auto& [name, at] : {std::pair{"tea", &tally.tea}, std::pair{"market", &tally.market}}) { std::printf("  %s:", name); for (const auto& [depth, count] : *at) std::printf(" depth %d %d", depth, count); std::printf("\n"); }
    std::printf("  %d times in the mound; %d cleared the chapter, %.0f%% of them had two of the clues\n", tally.mounds, tally.cleared, share(tally.clearedWithBoth, tally.cleared));
    CHECK(share(tally.single, tally.layers) <= 3.0 && share(tally.fourthSame, tally.fourth) <= 15.0 && tally.mounds > 0);
    // Every room but the last and the hidden one has been entered, and every group has been fought: none waits for a depth or a ground that never comes.
    std::string never;
    const ChapterDef& chapter = Three().content.chapters.at(2);
    for (const RoomDef& room : chapter.rooms) if (room.kind != RoomKind::Hidden) for (std::size_t g = 0; g < room.groups.size(); ++g) if (const std::string key = room.id + "/" + std::to_string(g); !tally.groups.count(key)) never += key + " ";
    for (std::size_t g = 0; g < chapter.deck.size(); ++g) if (const std::string key = "ch3/" + std::to_string(g); !tally.groups.count(key)) never += key + " ";
    CHECK(tally.rooms.size() == 15 && never.empty());
    if (!never.empty()) std::printf("  never fought: %s\n", never.c_str());
    return Report("run_chapter3");
}
