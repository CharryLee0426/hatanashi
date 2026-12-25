// Chapter 5 as a chapter, from the ferry to the last stroke: a thousand players go through it until the last man has fallen and the ending is told, with orders given and men lost, with
// saves on the way, in the middle of an order and of the ending as well (DESIGN.md 1.4, 2.6, 5.4 and 5.6). It says that the chapter can be walked; it says nothing about how hard it is.
// The people who stand in its rooms are fought in test_orders_play.cpp, and 严景 has no brain yet.
// Shards: 3
#include "BotsOrders.h"
#include "Chapter5.h"
#include <map>
#include <set>
using namespace shipped;
using career::Has;

namespace {

constexpr int kSeeds = 1000;
bool Expect(bool good, std::uint64_t seed, int run, const std::string& what) {
    ++g_checks;
    if (!good && ++g_failures <= 40) std::printf("FAIL seed %llu, run %d: %s\n", static_cast<unsigned long long>(seed), run, what.c_str());
    return good;
}
const RunContent& All() { return Five().content; }
const ChapterDef& Chapter() { return All().chapters.at(4); }
int CostOf(const std::vector<std::string>& group) { int sum = 0; for (const auto& id : group) for (const auto& [name, cost] : All().threatCosts) if (name == id) sum += cost; return sum; }
bool Once(const RoomDef& room) { return room.kind == RoomKind::Rest || room.kind == RoomKind::Shop || room.kind == RoomKind::Elite || !room.clueFlags.empty(); }

struct Tally { int runs = 0, layers = 0, single = 0, saves = 0, cleared = 0, orders = 0, fell = 0, midOrder = 0, fourth = 0, fourthSame = 0; std::set<std::string> rooms, groups; std::map<int, int> rest, shop; } tally;

const std::vector<std::string>& Beats() {
    static const std::vector<std::string> beats = [] { std::vector<std::string> out; for (const RoomDef& room : Chapter().rooms) if (room.beat) out.push_back(room.id); std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return RoomOf5(a).depthMin < RoomOf5(b).depthMin; }); return out; }();
    return beats;
}

// He gives one order in this room, and the game is closed in the middle of it, or not. falls: the first of those who came is struck down.
void OneOrder(RunDirector& director, OrderKind kind, bool falls, bool closes) {
    static const career::Place place = [] { career::Place p; p.edge = 12; p.start = {}; p.spawns = career::Ring(12); return p; }();
    orders::Field s(place, 1, HeroIn(All(), "ch5", Rank::Taisho), -1); director.HandBaton(s.world, s.player);
    FighterDef post; post.id = "enemy_post"; post.maxHealth = 1000; post.moveSpeed = 0; MoveDef none; none.id = "none"; post.moves.push_back(none); s.world.Add(post, Team::Enemy, {8, 0}, {-1, 0});      // against nobody he gives none
    s.Go(orders::Orders(kind, {1, 0})); director.KeepOrders(s.world);
    for (int i = 0; i < (closes ? 30 : 200); ++i) { if (falls && i == 25 && !s.came.empty()) s.world.FindMutable(s.came[0])->health = 0; s.Go(); director.KeepOrders(s.world); }
}

void Career(std::uint64_t seed) {
    const RunContent& content = All(); const ChapterDef& chapter = Chapter();
    const auto ids = [&](const RoomDef& room, int index) -> const std::vector<std::string>& { const int own = static_cast<int>(room.groups.size()); return index < own ? room.groups[static_cast<std::size_t>(index)] : chapter.deck[static_cast<std::size_t>(index - own)]; };
    Rng dice(seed * 983 + 11);
    const bool boat = dice.Below(4) != 0; const std::size_t men = boat ? 9 : 7;
    Profile profile = Taisho(boat); std::set<std::string> pairs; std::size_t beats = 0; int fellBefore = 0;
    for (int run = 1; run <= 8; ++run) {
        const auto expect = [&](bool good, const std::string& what) { return Expect(good, seed, run, what); };
        const auto reload = [&] { Profile back; const Result r = LoadProfile(SaveProfile(profile), back); if (expect(r.ok && SaveProfile(back) == SaveProfile(profile), "the save " + r.error)) { profile = back; ++tally.saves; } };
        const auto listed = [&](const std::string& where) { expect(profile.roster.size() + profile.run.fallen.size() == men && profile.run.orders >= 0 && profile.run.orders <= chapter.orders.most, "the list " + where); for (const std::string& id : profile.run.fallen) expect(!Has(profile.roster, id), id + " has fallen and is on the list"); };
        RunDirector director(content, profile); director.SetBaseHealth(140.0f, HelpingHand(content, profile, "ch5"));
        if (!expect(director.Begin("ch5", dice.Next()).ok && profile.run.fallen.empty() && profile.run.orders == 5 && profile.roster.size() == men, "begin")) return;
        if (const std::vector<BoonDef> plain = director.StartOffers(); !plain.empty()) expect(director.TakeStart(plain[dice.Below(static_cast<std::uint32_t>(plain.size()))].id).ok, "the boon at the start");
        const bool whole = dice.Below(3) == 0; const int last = whole ? chapter.roomsBeforeBoss : 1 + static_cast<int>(dice.Below(static_cast<std::uint32_t>(chapter.roomsBeforeBoss)));
        ++tally.runs; std::map<std::string, std::vector<int>> seenAt;
        for (int depth = 1; depth <= last; ++depth) {
            const std::vector<RoomChoice> doors = director.Doors(); if (!expect(!doors.empty(), "a dead end")) return;
            const bool beatHere = beats < Beats().size() && RoomOf5(Beats()[beats]).depthMin == depth;
            if (beatHere) expect(doors.size() == 1 && doors[0].roomId == Beats()[beats], "an unseen beat must be the only door of its depth");
            int plain = 0;
            for (const RoomChoice& door : doors) {
                const RoomDef& room = RoomOf5(door.roomId); seenAt[door.roomId].push_back(depth); plain += room.kind == RoomKind::Combat;
                expect(door.kind != RoomKind::Hidden && room.depthMin <= depth && depth <= room.depthMax, room.id + " at depth " + std::to_string(depth));               // also those he knows: test_run_chapter5.cpp says why
                if (door.group < 0) continue;
                const std::vector<std::string>& group = ids(room, door.group);
                for (const auto& [id, ground] : content.needsGround) expect(!Has(group, id) || Has(room.ground, ground), id + " without his ground in " + room.id);
                expect(door.group < static_cast<int>(room.groups.size()) ? CostOf(group) <= room.threatBudget : CostOf(group) <= chapter.budgets[static_cast<std::size_t>(depth - 1)], "too much for " + room.id);
            }
            if (!beatHere) { ++tally.layers; tally.single += doors.size() == 1; expect(plain > 0, "no plain fight at depth " + std::to_string(depth)); }
            const RoomChoice door = doors[dice.Below(static_cast<std::uint32_t>(doors.size()))]; const int orders = profile.run.orders; const std::size_t fallen = profile.run.fallen.size();
            if (!expect(director.Enter(door.roomId).ok && profile.run.depth == depth, "enter " + door.roomId)) return;
            const RoomDef& room = RoomOf5(door.roomId); tally.rooms.insert(room.id); listed("behind the door of " + room.id);
            if (room.kind == RoomKind::Rest) expect(profile.run.orders == std::min(orders + 1, 6) && profile.run.fallen.size() == fallen - std::min<std::size_t>(fallen, 2), "at the rest"); else expect(profile.run.orders == orders && profile.run.fallen.size() == fallen, "nothing comes back in " + room.id);
            if (dice.Below(10) == 0) reload();
            if (door.group >= 0) {
                const std::vector<std::string>& group = ids(room, door.group); const bool own = door.group < static_cast<int>(room.groups.size());
                const std::string key = own ? room.id + "/" + std::to_string(door.group) : "ch5/" + std::to_string(door.group - static_cast<int>(room.groups.size())); tally.groups.insert(key);
                if (run == 4) { ++tally.fourth; tally.fourthSame += pairs.count(room.id + key) > 0; }
                pairs.insert(room.id + key); expect(director.Spawns() == group && director.Plan().enemies.size() <= 4, "who comes is who stands on the door");
                if (dice.Below(3) == 0 && profile.run.orders > 0) {
                    // An order in this room, one in four in the middle of which he closes the game: it is spent, and nobody is lost by that alone.
                    const int before = profile.run.orders; const std::size_t alive = profile.roster.size(); const bool falls = dice.Below(3) == 0, closes = dice.Below(4) == 0; const OrderKind kind = static_cast<OrderKind>(1 + dice.Below(3));
                    OneOrder(director, kind, falls, closes); ++tally.orders; tally.midOrder += closes;
                    expect(profile.run.orders == before - 1 && profile.run.given == 1, "one order is spent"); listed("after an order");
                    const int down = static_cast<int>(alive - profile.roster.size()); expect(down == (falls && kind != OrderKind::Volley ? 1 : 0), "who has fallen"); tally.fell += down; fellBefore += down;
                    if (closes || dice.Below(3) == 0) { reload(); expect(profile.run.orders == before - 1 && profile.run.given == 0, "the save knows it"); listed("after the save"); }
                }
                if (depth == last && !whole) break;
                const int held = profile.run.orders; const bool alone = Has(profile.run.boons, "boon_walk_alone") && profile.run.given == 0;          // 独行 brings one home from a room in which he gave none
                director.FightWon(); expect(profile.run.orders == std::min(held + (room.kind == RoomKind::Elite) + alone, 6), "what " + room.id + " brings");
            } else if (depth == last && !whole) break;
            if (const std::vector<BoonDef> offers = director.Offers(); !offers.empty() && room.kind != RoomKind::Shop) director.Take(offers[dice.Below(static_cast<std::uint32_t>(offers.size()))].id);
            if (beatHere) ++beats;
        }
        int counted = 0; for (const auto& [id, count] : profile.falls) counted += count; expect(counted == fellBefore, "how many have fallen in all");
        if (whole) {
            for (const RoomDef& room : chapter.rooms) if (Once(room)) expect(seenAt[room.id].size() == 1, room.id + " was offered " + std::to_string(seenAt[room.id].size()) + " times");
            for (const int depth : seenAt["room_ch5_wounded_store"]) ++tally.rest[depth];
            for (const int depth : seenAt["room_ch5_armoury"]) ++tally.shop[depth];
            const std::vector<RoomChoice> doors = director.Doors();
            if (!expect(doors.size() == 1 && doors[0].kind == RoomKind::Boss && doors[0].rewardPreview.find("最后一道门") != std::string::npos && director.Enter(doors[0].roomId).ok, "the way up")) return;
            expect(profile.run.health == director.ApplyBoons([&] { FighterDef hero; hero.maxHealth = director.BaseHealth(); return hero; }()).maxHealth && profile.run.orders == 3 && director.Spawns() == std::vector<std::string>{chapter.bossId}, "before the last man");
            const int part = static_cast<int>(dice.Below(5)); for (int i = 0; i < part; ++i) director.PassBossPhase(i + 1);
            if (dice.Below(2)) {
                const int tries = profile.times.back().attempts; expect(director.DefeatBoss().victory && profile.rank == Rank::Taisho && EndingOpen(profile) && !profile.run.active, "he has fallen"); ++tally.cleared;
                int played = 0;
                while (EndingOpen(profile) && played < 9) {
                    if (dice.Below(2)) reload();
                    RunDirector now(content, profile); const EndingStep step = profile.ending;
                    expect(!SelectScene(Five().lines, profile, profile.lastRun, EndingScene(step)).empty() && ChapterInProgress(content, profile) == "ch5" && !now.Begin("ch1", 1).ok, "a step of the ending");
                    expect(now.EndingDone(step), "its end"); ++played;
                }
                expect(played == 5 && profile.HasFlag("flag_name_whole") && profile.HasFlag("flag_game_ended"), "the last stroke, and home"); reload();
                const ClearRecord record = FirstClear(content, profile); expect(record.ended && record.complete && record.chapters[4].attempts == tries && record.chapters[4].fails == tries - 1 && tries == run, "the record");
                RunDirector again(content, profile); for (const ChapterDef& one : content.chapters) expect(ChapterOpen(content, profile, one.id), "back to " + one.id);
                expect(again.Begin("ch5", 1).ok && profile.run.orders == 5 && BossFor(profile, Five().genkei, "ch5").fighter.maxHealth == Five().genkei.fighter.maxHealth, "told again"); again.Die("enemy_monk"); expect(profile.ending == EndingStep::Told && RecordText(FirstClear(content, profile)) == RecordText(record), "and the record stays");
                return;
            }
            expect(BossFor(profile, Five().genkei, "ch5").fighter.maxHealth <= Five().genkei.fighter.maxHealth, "what he has lost before");
        }
        const std::vector<std::string> there = director.Spawns(); director.Die(there.empty() ? "" : there[dice.Below(static_cast<std::uint32_t>(there.size()))]);
    }
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv); Five();
    for (int seed = 1; seed <= kSeeds; ++seed) if (shard.Owns(seed)) Career(static_cast<std::uint64_t>(seed));
    const auto share = [](int part, int all) { return all ? 100.0 * part / all : 0.0; };
    std::printf("  %d runs, one door on %.2f%% of the depths without a new beat; in the fourth run %.1f%% are a room and a group he knows; %d orders, %d in the middle of which he left, %d men fell; %d reached the last stroke; %d times saved and loaded\n", tally.runs, share(tally.single, tally.layers), share(tally.fourthSame, tally.fourth), tally.orders, tally.midOrder, tally.fell, tally.cleared, tally.saves);
    for (const auto& [name, at] : {std::pair{"rest", &tally.rest}, std::pair{"shop", &tally.shop}}) { std::printf("  %s:", name); for (const auto& [depth, count] : *at) std::printf(" depth %d %d", depth, count); std::printf("\n"); }
    CHECK(share(tally.single, tally.layers) <= 3.0 && share(tally.fourthSame, tally.fourth) <= 15.0 && tally.cleared > 0 && tally.orders > 0 && tally.midOrder > 0 && tally.fell > 0 && tally.saves > 0);
    std::string never; for (const RoomDef& room : Chapter().rooms) for (std::size_t g = 0; g < room.groups.size(); ++g) if (const std::string key = room.id + "/" + std::to_string(g); !tally.groups.count(key)) never += key + " ";
    CHECK(tally.rooms.size() == 13 && never.empty());
    for (std::size_t g = 0; g < Chapter().deck.size(); ++g) if (const std::string key = "ch5/" + std::to_string(g); !tally.groups.count(key)) never += key + " ";
    if (!never.empty()) std::printf("  never met: %s\n", never.c_str());
    return Report("ch5_walk");
}
