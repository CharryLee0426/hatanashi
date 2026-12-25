// Chapter 4 as a chapter: a thousand players go through it until they clear it, with saves on the way (DESIGN.md 1.4, 5.3 and 6), every group of every room is
// fought once, and Higaki stands in his field. This
// says that the chapter can be walked from its first door to its last. It says nothing about how hard it is.
// Shards: 4
#include "FieldCh4.h"
#include <tuple>
using namespace ch4;

namespace {

constexpr int kSeeds = 1000;
bool Expect(bool good, std::uint64_t seed, int run, const std::string& what) {
    ++g_checks;
    if (!good && ++g_failures <= 40) std::printf("FAIL seed %llu, run %d: %s\n", static_cast<unsigned long long>(seed), run, what.c_str());
    return good;
}
const ChapterDef& Chapter() { return Four().content.chapters.at(3); }
int Total(const std::vector<std::string>& group) { int sum = 0; for (const auto& id : group) for (const auto& [name, cost] : Four().content.threatCosts) if (name == id) sum += cost; return sum; }
bool Once(const RoomDef& room) { return room.kind == RoomKind::Rest || room.kind == RoomKind::Shop || room.kind == RoomKind::Elite || !room.clueFlags.empty(); }

struct Tally {
    int runs = 0, layers = 0, single = 0, own = 0, deck = 0, fourth = 0, fourthSame = 0, saves = 0, cleared = 0, held = 0, seized = 0, ferried = 0;
    std::map<int, int> kitchen, sutler;
    std::set<std::string> groups, rooms;
} tally;

const std::vector<std::string>& Beats() {
    static const std::vector<std::string> beats = [] { std::vector<std::string> out; for (const RoomDef& room : Chapter().rooms) if (room.beat) out.push_back(room.id); std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return RoomOf4(a).depthMin < RoomOf4(b).depthMin; }); return out; }();
    return beats;
}

void Career(std::uint64_t seed) {
    const RunContent& content = Four().content;
    const ChapterDef& chapter = Chapter();
    const auto ids = [&](const RoomDef& room, int index) -> const std::vector<std::string>& { const int own = static_cast<int>(room.groups.size()); return index < own ? room.groups[static_cast<std::size_t>(index)] : chapter.deck[static_cast<std::size_t>(index - own)]; };
    Profile profile = Hatamoto();
    Rng dice(seed * 983 + 11);
    std::set<std::string> met, pairs, left;
    for (const auto& [id, cost] : content.threatCosts) if (id != "enemy_monk" && id != "enemy_drummer") met.insert(id);
    if (dice.Below(4) == 0) { std::erase(profile.metEnemies, "enemy_ambusher"); met.erase("enemy_ambusher"); }          // who has gone round every ambusher of chapter 3
    std::size_t beats = 0;
    for (int run = 1; run <= 8; ++run) {
        const auto expect = [&](bool good, const std::string& what) { return Expect(good, seed, run, what); };
        // He leaves the game and comes back now and then. What is on the disk is all that there is.
        const auto reload = [&] { Profile back; const Result r = LoadProfile(SaveProfile(profile), back); if (expect(r.ok && SaveProfile(back) == SaveProfile(profile), "the save " + r.error)) { profile = back; ++tally.saves; } };
        RunDirector director(content, profile);
        director.SetBaseHealth(130.0f, HelpingHand(content, profile, "ch4"));
        if (!expect(director.Begin("ch4", dice.Next()).ok && profile.run.fallen.empty(), "begin")) return;
        if (const std::vector<BoonDef> plain = director.StartOffers(); !plain.empty()) expect(director.TakeStart(plain[dice.Below(static_cast<std::uint32_t>(plain.size()))].id).ok, "the boon at the start");
        const bool whole = dice.Below(4) == 0;
        const int last = whole ? chapter.roomsBeforeBoss : 1 + static_cast<int>(dice.Below(static_cast<std::uint32_t>(chapter.roomsBeforeBoss)));
        ++tally.runs;
        std::map<std::string, std::vector<int>> seenAt;
        std::vector<std::string> stayed;                                             // for the whole run: the ferry is behind him when he comes to the next camp
        for (int depth = 1; depth <= last; ++depth) {
            const std::vector<RoomChoice> doors = director.Doors();
            if (!expect(!doors.empty(), "a dead end")) return;
            const bool beatHere = beats < Beats().size() && RoomOf4(Beats()[beats]).depthMin == depth;
            if (beatHere) expect(doors.size() == 1 && doors[0].roomId == Beats()[beats], "an unseen beat must be the only door of its depth");
            int plain = 0;
            for (const RoomChoice& door : doors) {
                const RoomDef& room = RoomOf4(door.roomId);
                seenAt[door.roomId].push_back(depth);
                plain += room.kind == RoomKind::Combat;
                expect(door.kind != RoomKind::Hidden && ((room.depthMin <= depth && depth <= room.depthMax) || (room.againMin && room.againMin <= depth && depth <= room.againMax) || (room.kind == RoomKind::Combat && left.count(room.id))), room.id + " at depth " + std::to_string(depth));
                if (door.group < 0) continue;
                const std::vector<std::string>& group = ids(room, door.group);
                std::set<std::string> strange;
                for (const auto& id : group) if (!met.count(id)) strange.insert(id);
                expect(strange.size() <= 1, "a door with two kinds that he has never beaten: " + room.id);
                for (const auto& [id, ground] : content.needsGround) expect(!Has(group, id) || Has(room.ground, ground), id + " without his ground in " + room.id);
                expect(door.group < static_cast<int>(room.groups.size()) ? Total(group) <= room.threatBudget : Total(group) <= chapter.budgets[static_cast<std::size_t>(depth - 1)], "too much for " + room.id);
            }
            if (!beatHere) { ++tally.layers; tally.single += doors.size() == 1; expect(plain > 0, "no plain fight at depth " + std::to_string(depth)); }
            const RoomChoice door = doors[dice.Below(static_cast<std::uint32_t>(doors.size()))];
            if (!expect(director.Enter(door.roomId).ok && profile.run.depth == depth, "enter " + door.roomId)) return;
            const RoomDef& room = RoomOf4(door.roomId);
            tally.rooms.insert(room.id);
            if (dice.Below(10) == 0) reload();
            if (door.group >= 0) {
                const std::vector<std::string>& group = ids(room, door.group);
                const bool own = door.group < static_cast<int>(room.groups.size());
                const std::string key = own ? room.id + "/" + std::to_string(door.group) : "ch4/" + std::to_string(door.group - static_cast<int>(room.groups.size()));
                tally.groups.insert(key);
                ++(own ? tally.own : tally.deck);
                if (run == 4) { ++tally.fourth; tally.fourthSame += pairs.count(room.id + key) > 0; }
                pairs.insert(room.id + key);
                expect(director.Spawns() == group, "who comes is who stands on the door");
                if (depth == last && !whole) break;
                if (room.encounter.kind != EncounterKind::None) {
                    const bool well = dice.Below(2) != 0;
                    director.EncounterDone(well);
                    tally.held += room.encounter.kind == EncounterKind::HoldBanner; tally.seized += room.encounter.kind == EncounterKind::Seize; tally.ferried += room.encounter.kind == EncounterKind::Rearguard;
                    stayed.insert(stayed.end(), room.encounter.men.begin(), room.encounter.men.end());
                    expect(profile.run.fallen == stayed, "who has stayed behind");
                    if (!room.encounter.wellFlag.empty()) expect(!well || profile.HasFlag(room.encounter.wellFlag), "what is remembered of it");
                    if (dice.Below(4) == 0) reload();
                    expect(profile.run.fallen == stayed, "and after a save");
                }
                director.FightWon();
                met.insert(group.begin(), group.end());
            } else if (depth == last && !whole) break;
            if (const std::vector<BoonDef> offers = director.Offers(); !offers.empty() && room.kind != RoomKind::Shop) director.Take(offers[dice.Below(static_cast<std::uint32_t>(offers.size()))].id);
            left.insert(room.id);
            if (beatHere) ++beats;
        }
        if (whole) for (const RoomDef& room : chapter.rooms) if (Once(room)) expect(seenAt[room.id].size() == (room.againMin ? 2u : 1u), room.id + " was offered " + std::to_string(seenAt[room.id].size()) + " times");
        for (const int depth : seenAt["room_ch4_field_kitchen"]) ++tally.kitchen[depth];
        for (const int depth : seenAt["room_ch4_sutler"]) ++tally.sutler[depth];
        if (whole) {
            const std::vector<RoomChoice> doors = director.Doors();
            if (!expect(doors.size() == 1 && doors[0].kind == RoomKind::Boss && director.Enter(doors[0].roomId).ok, "the way to Higaki")) return;
            expect(profile.run.health == director.ApplyBoons([&] { FighterDef hero; hero.maxHealth = director.BaseHealth(); return hero; }()).maxHealth, "he has bound his wounds");
            expect(director.Spawns() == std::vector<std::string>{chapter.bossId}, "who waits there");
            if (dice.Below(2)) {
                const RunSummary summary = director.DefeatBoss();
                ++tally.cleared;
                expect(summary.victory && profile.rank == Rank::Taisho && profile.HasFlag("flag_ch4_cleared") && !profile.run.active, "victory");
                reload();
                RunDirector again(content, profile);                                        // chapter 5 is not there: he can go back to any of the four
                for (const char* id : {"ch1", "ch2", "ch3", "ch4"}) expect(ChapterOpen(content, profile, id), std::string("back to ") + id);
                expect(!again.Begin("ch5", 1).ok, "there is no chapter 5");
                return;
            }
        }
        const std::vector<std::string> there = director.Spawns();
        director.Die(there.empty() ? "" : there[dice.Below(static_cast<std::uint32_t>(there.size()))]);
    }
}

// ---- Every group stands up and can be beaten ------------------------------------------------------------------------------------------------

struct Fought { int fights = 0, won = 0, endless = 0, struck = 0; } fought;
// Two thousand health, so that it ends by the enemies falling and not by him.
void EveryGroup(const Shard& shard) {
    int turn = 0;
    const auto fight = [&](const RoomDef& room, const std::vector<std::string>& group) {
        const auto once = [&](std::uint64_t seed) {
            Field s(PlaceFor(room.id), seed, Bearer(2000), 2);
            ch3::Swordsman man(seed);
            for (const std::string& id : group) s.Enter(id, false);
            int blows = 0;
            for (int tick = 0; tick < 60 * 240 && s.Standing() > 0 && s.Hero().phase != Phase::Dead; ++tick) { s.tokens.SetCapacity(AttackersAllowed(s.world, 0)); ch3::StepRoom(s, man(s)); for (const CombatEvent& e : s.world.Events()) blows += e.target == s.player; }
            return std::tuple{s.Standing(), s.Hero().health, blows};
        };
        const auto [standing, health, blows] = once(static_cast<std::uint64_t>(turn));
        ++fought.fights; fought.won += standing == 0; fought.endless += standing > 0 && health > 0; fought.struck += blows > 0;
        if (standing > 0) std::printf("  %s: %d of %zu still stand after four minutes (%s ...)\n", room.id.c_str(), standing, group.size(), group[0].c_str());
        if (turn % 9 == 0) CHECK((once(static_cast<std::uint64_t>(turn)) == std::tuple{standing, health, blows}));
    };
    for (const RoomDef& room : Chapter().rooms) for (const auto& group : room.groups) if (++turn; shard.Owns(turn)) fight(room, group);
    for (const auto& group : Chapter().deck) if (++turn; shard.Owns(turn)) fight(RoomOf4("room_ch4_empty_village"), group);        // the only one with every kind of ground
    std::printf("  %d groups fought: %d beaten, he was touched in %d\n", fought.fights, fought.won, fought.struck);
    CHECK(fought.fights > 0 && fought.won == fought.fights && fought.struck * 2 >= fought.fights);
}

// ---- Higaki -------------------------------------------------------------------------------------------------------------------------------

// The common brain leads him still, so nobody fetches the banner back. What is to be seen: his men sit and count for nobody, the player wins the banner, they get
// up and strike at Higaki, and the fight ends.
void HigakiInHisField() {
    const BossDef& higaki = Four().higaki;
    CHECK(higaki.men.size() == 4 && higaki.phases.size() == 3);
    int struckByMen = 0, sat = 0, won = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Field s(Ground4(), seed, Bearer(100000), 2);
        const FighterId lord = AddBoss(s.world, higaki, {6, 0}, {-1, 0}).at(0);
        BrainMemory mind; std::vector<FighterId> men;
        for (std::size_t i = 0; i < higaki.men.size(); ++i) men.push_back(s.Join(higaki.men[i].enemyId, {static_cast<float>(i) - 1.5f, i % 2 ? 2.2f : -2.2f}));
        s.world.SetPoints({{"banner", 0, {0, 0}, {1, 0}, 0.4f}});
        SeatField(s.world, higaki, lord, men);
        CHECK(s.world.Field() && s.world.Field()->owner == FieldOwner::Nobody);
        for (const FighterId man : men) { CHECK(s.world.Seated(man) == "man_sits"); ++sat; }
        CHECK(AttackersAllowed(s.world, 0) == 2);
        bool taken = false; int tick = 0;
        for (; tick < 60 * 300 && InFight(*s.world.Find(lord)); ++tick) {
            const Fighter& foe = *s.world.Find(lord); const Vec2 to = foe.position - s.Hero().position;
            // He stands at the banner until it is his, and then goes for Higaki with the light cut.
            const Command c = !taken ? (Length(s.Hero().position) > 1.0f ? Run(Normalized(s.Hero().position * -1.0f)) : Command{}) : Length(to) < 2.0f ? Cut(to, Kit(Rank::Hatamoto).light) : Run(Normalized(to));
            s.world.Submit(lord, ThinkBoss(higaki, mind, s.world, lord, s.player, s.rng));
            ch3::StepRoom(s, c);
            for (const WorldEvent& e : s.world.WorldEvents()) if (e.kind == WorldEventKind::FieldTaken && e.id == "player") taken = true;
            for (const CombatEvent& e : s.world.Events()) for (const FighterId man : men) struckByMen += e.attacker == man && e.target == lord;
        }
        won += !InFight(*s.world.Find(lord)); CHECK(taken);
        for (const FighterId man : men) CHECK(s.world.Find(man)->team == Team::Player || s.world.Find(man)->phase == Phase::Dead || !s.world.Seated(man).empty());
    }
    std::printf("  Higaki: beaten in %d of 6 fields, %d blows by the men who had been his\n", won, struckByMen);
    CHECK(won == 6 && struckByMen > 0 && sat == 24);
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    Four();
    EveryGroup(shard);
    if (shard.Owns(0)) HigakiInHisField();
    for (int seed = 1; seed <= kSeeds; ++seed) if (shard.Owns(seed)) Career(static_cast<std::uint64_t>(seed));
    const auto share = [](int part, int all) { return all ? 100.0 * part / all : 0.0; };
    std::printf("  %d runs, one door on %.2f%% of the depths without a new beat; %d fights with the room's own groups, %d from the deck; in the fourth run %.1f%% are a room and a group he knows\n", tally.runs, share(tally.single, tally.layers), tally.own, tally.deck, share(tally.fourthSame, tally.fourth));
    for (const auto& [name, at] : {std::pair{"kitchen", &tally.kitchen}, std::pair{"sutler", &tally.sutler}}) { std::printf("  %s:", name); for (const auto& [depth, count] : *at) std::printf(" depth %d %d", depth, count); std::printf("\n"); }
    std::printf("  %d cleared the chapter; %d banners held, %d seized, %d ferries; %d times saved and loaded\n", tally.cleared, tally.held, tally.seized, tally.ferried, tally.saves);
    CHECK(share(tally.single, tally.layers) <= 3.0 && share(tally.fourthSame, tally.fourth) <= 15.0 && tally.cleared > 0 && tally.held > 0 && tally.seized > 0 && tally.ferried > 0 && tally.saves > 0);
    std::string never;
    for (const RoomDef& room : Chapter().rooms) for (std::size_t g = 0; g < room.groups.size(); ++g) if (const std::string key = room.id + "/" + std::to_string(g); !tally.groups.count(key)) never += key + " ";
    CHECK(tally.rooms.size() == 15 && never.empty());
    // Two groups of the deck fit one room only, and only for somebody who has beaten all that is written for it: luck in a quarter of the careers. test_run_chapter4.cpp asks for each of them.
    for (std::size_t g = 0; g < Chapter().deck.size(); ++g) if (const std::string key = "ch4/" + std::to_string(g); !tally.groups.count(key)) never += key + " ";
    if (!never.empty()) std::printf("  never fought: %s\n", never.c_str());
    return Report("ch4_walk");
}
