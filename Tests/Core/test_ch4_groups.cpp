// Which groups of chapter 4 are walls: DESIGN.md 8.5. Every group in every room in which it can stand, against the whole man who has never met these people and against the
// average one who has met them eight times. The suspects come first, in the order in which they have to be looked at when a brain is new; the rule for that is Suspicion().
//   out/tests/test_ch4_groups 0 1 200        prints the whole table at once, 200 fights for each number
// With the brains of feat/ch4-enemies 09dc624e there is no wall and nothing heavy.
// Rooms that are only drawn can be the same circle with the same marks. The first line says how many of the meetings really differ; every room has its own dice, so that the same group
// in two such rooms is at least tried with other luck and does not come out twice to the last digit.
// Shards: 4
#include "Career4.h"
using namespace career4;

namespace {

#if defined(__SANITIZE_ADDRESS__)
constexpr int kFights = 4;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
constexpr int kFights = 4;
#else
constexpr int kFights = 60;
#endif
#else
constexpr int kFights = 60;
#endif
// 8.5: whatever wins under seven tenths is replaced. A person who knows them should fall to a group now and then, not one time in ten.
constexpr double kStranger = 50, kKnows = 70, kHeavyStranger = 70, kHeavyKnows = 90;

const std::string kMonk = "enemy_monk", kDrummer = "enemy_drummer", kCharger = "enemy_charger", kSwarmer = "enemy_ashigaru_swarmer", kShield = ch2::kBearer, kGunner = ch2::kGunner, kBomber = ch2::kBomber;
int Many(const std::vector<std::string>& ids, const std::string& who) { return static_cast<int>(std::count(ids.begin(), ids.end(), who)); }
std::string Signs(const std::vector<std::string>& ids) {
    static const std::map<std::string, const char*> sign{{kMonk, "僧"}, {kDrummer, "鼓"}, {kCharger, "冲"}, {kSwarmer, "杂"}, {kShield, "竹"}, {kGunner, "铳"}, {kBomber, "焙"}, {"enemy_spear_wall", "枪"}, {"enemy_archer", "弓"}, {"enemy_duelist", "剑"}, {"enemy_grappler", "捕"}, {"enemy_ambusher", "乱"}};
    std::string all;
    for (const std::string& id : ids) { const auto found = sign.find(id); CHECK(found != sign.end()); if (found != sign.end()) all += found->second; }
    return all;
}

// The order in which they are looked at, and why. It comes from the walls of chapter 2 and from three groups that were taken out of this chapter; a smaller number is more suspicious.
struct Reason { int rank; const char* why; };
Reason Suspicion(const RoomDef& room, const std::vector<std::string>& ids) {
    const int monks = Many(ids, kMonk), others = static_cast<int>(ids.size()) - monks;
    if (monks && Many(ids, kCharger) && others >= 2) return {1, "a monk, a charger and anybody else"};
    if (monks && others >= 3) return {2, room.encounter.kind == EncounterKind::Rearguard ? "a monk with three at the ferry" : "a monk with three others"};
    if (monks >= 2) return {3, "two monks"};
    if (monks && room.encounter.kind == EncounterKind::Rearguard) return {4, "a monk at the ferry"};
    if (monks && Many(ids, kDrummer)) return {5, "a monk to a drum"};
    if (monks && others >= 2) return {6, "a monk with two others"};
    if ((Many(ids, kGunner) && Many(ids, kShield)) || (Many(ids, kCharger) && Many(ids, kShield))) return {7, "a shield before a gun or a charge"};
    if (Many(ids, kDrummer) && (Many(ids, kCharger) || Many(ids, kGunner))) return {8, "a drum for those who hit hardest"};
    if (monks || Many(ids, kDrummer)) return {9, "somebody new"};
    return {10, "all of them known"};
}

// The stranger of chapter 3 goes for whoever is nearest, and that is for ever the man who has sat down beside the small banner. A person sees that he sits.
struct Newcomer4 {
    ch3::Stranger man;
    Command operator()(Sim& s) {
        const Command c = man(s);
        const auto sits = [](const Fighter& f) { return f.team == Team::Enemy && f.out; };
        if ((c.kind != CommandKind::Attack && c.kind != CommandKind::Move) || std::none_of(s.world.Fighters().begin(), s.world.Fighters().end(), sits)) return c;
        const Fighter* foe = Nearest(s, [](const Fighter& f) { return !f.out && !f.unseen; });
        return foe && s.Hero().stamina > 28 ? Assault(s, *foe, Kit(Rank::Samurai).light) : c;
    }
};

struct Count {
    int fights = 0, won = 0;
    double lost = 0, seconds = 0;
    void Add(const Fought& f) { ++fights; won += f.won; lost += static_cast<double>(f.lost); seconds += f.ticks / 60.0; CHECK(!f.endless); }
    double Wins() const { return Share(won, fights); }
};
std::uint64_t DiceOf(const RoomDef& room) { std::uint64_t all = 7; for (const char c : room.id) all = (all * 131 + static_cast<unsigned char>(c)) % 1000003; return all * 10007; }
// Everything that a fight can notice of the room and of who is in it.
std::string Seen(const Meeting& m) {
    const career::Place& place = PlaceOf(m.room->id);
    std::string all = std::to_string(static_cast<int>(m.room->encounter.kind)) + " " + std::to_string(place.edge);
    const auto add = [&](Vec2 at, float size) { all += " " + std::to_string(at.x) + " " + std::to_string(at.y) + " " + std::to_string(size); };
    add(place.start, 0);
    for (const career::Stone& stone : place.covers) add(stone.at, stone.radius);
    for (const Post& post : place.posts) add(post.at, post.radius);
    for (const Vec2 at : place.spawns) add(at, 1);
    for (const PointDef& p : place.points) if (p.id != "hide" || Has(*m.ids, ch3::kAmbusher)) { all += " " + p.id; add(p.at, p.radius); }       // nobody else hides
    for (const std::string& id : *m.ids) all += " " + id;
    return all;
}
template <class Make> Count Measure(const Meeting& m, int fights, Make&& make) {
    Count out;
    FightPlan plan;
    plan.enemies = *m.ids;
    if (plan.enemies.size() > 5) plan.enemies.resize(5);
    for (int i = 0; i < fights; ++i) {
        const std::uint64_t seed = DiceOf(*m.room) + static_cast<std::uint64_t>(i * 7 + 1);
        auto man = make(seed);
        out.Add(FightRoom(PlaceOf(m.room->id), m.room, plan, *m.ids, Bearer(), nullptr, man, seed * 131 + 5, {120, 99, 0}));
    }
    return out;
}

struct Row { Meeting meeting; Reason reason; bool isNew = false; Count stranger, knows, holds; };
bool IsWall(const Row& r) { return r.stranger.Wins() < kStranger || r.knows.Wins() < kKnows; }
bool IsHeavy(const Row& r) { return r.stranger.Wins() < kHeavyStranger || r.knows.Wins() < kHeavyKnows; }

void TheOrder() {
    const RoomDef &ferry = RoomIn(All(), 3, "room_ch4_ferry"), &dyke = RoomIn(All(), 3, "room_ch4_dyke");
    CHECK(Suspicion(dyke, {kMonk, kCharger, kSwarmer}).rank < Suspicion(dyke, {kMonk, kSwarmer, kSwarmer, kSwarmer}).rank && Suspicion(ferry, {kMonk, kSwarmer}).rank < Suspicion(dyke, {kMonk, kSwarmer}).rank && Suspicion(dyke, {kSwarmer}).rank == 10);
    // Nothing that a door can show is left out: the walk of test_ch4_walk.cpp meets the same groups.
    const std::vector<Meeting> all = Meetings();
    std::set<std::string> decks; int own = 0;
    for (const Meeting& m : all) { own += m.own; if (!m.own) decks.insert(std::to_string(m.group - static_cast<int>(m.room->groups.size()))); }
    int written = 0; for (const RoomDef& room : Red().rooms) written += static_cast<int>(room.groups.size());
    CHECK(own == written && decks.size() == Red().deck.size());
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int fights = argc > 3 ? std::max(1, std::atoi(argv[3])) : kFights;
    TheOrder();
    std::vector<Row> rows;
    for (const Meeting& m : Meetings()) rows.push_back({m, Suspicion(*m.room, *m.ids), Has(*m.ids, kMonk) || Has(*m.ids, kDrummer), {}, {}, {}});
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.reason.rank != b.reason.rank ? a.reason.rank < b.reason.rank : a.meeting.cost > b.meeting.cost; });
    Past known;
    known.runs = 8;
    for (const auto& [id, cost] : All().threatCosts) known.fought[id] = 8;
    const moon::Fencer hands = Practised(kAverage.same.hands, 8);
    const bool real = [] { const ai_detail::EnemyBrainDef *monk = ai_detail::BrainOf(Archetype::Monk), *drummer = ai_detail::BrainOf(Archetype::Drummer); return monk && monk->think && drummer && drummer->think; }();
    std::set<std::string> different;
    for (const Row& r : rows) different.insert(Seen(r.meeting));
    CHECK(different.size() <= rows.size() && different.size() > Red().deck.size() + 20);
    std::printf("  %zu meetings, %zu of them different, %d fights for each number, the monk and the drummer %s. wins, health lost, seconds\n", rows.size(), different.size(), fights, real ? "with their own brains" : "are STAND-INS: their rows say how it is measured and not how it is");
    int walls = 0, heavy = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (!shard.Owns(static_cast<int>(i))) continue;
        Row& r = rows[i];
        r.stranger = Measure(r.meeting, fights, [](std::uint64_t seed) { return Newcomer4{ch3::Stranger(seed)}; });
        r.knows = Measure(r.meeting, fights, [](std::uint64_t seed) { return ch3::Knower(career::kAverage, 8, seed); });
        r.holds = Measure(r.meeting, fights, [&](std::uint64_t seed) { return WithBanner(Retainer(kAverage, hands, known, seed, {}, nullptr), HabitIn(*r.meeting.room, true)); });
        walls += IsWall(r); heavy += IsHeavy(r) && !IsWall(r);
        std::printf("  %2zu %-22s %2d  stranger %3.0f%% -%3.0f %4.1f s | knows them %3.0f%% -%3.0f %4.1f s | with banner %3.0f%% -%3.0f %4.1f s | %-6s %s  (%s)\n", i + 1, NameOf(r.meeting).c_str(), r.meeting.cost, r.stranger.Wins(), r.stranger.lost / fights, r.stranger.seconds / fights,
            r.knows.Wins(), r.knows.lost / fights, r.knows.seconds / fights, r.holds.Wins(), r.holds.lost / fights, r.holds.seconds / fights, IsWall(r) ? "WALL" : IsHeavy(r) ? "heavy" : "", Signs(*r.meeting.ids).c_str(), r.reason.why);
        // Those who are finished must be fair today. The others from the day on which Higaki has his mind and the chapter is judged as a whole: kHigaki in Career4.h.
        if (fights >= 60 && (!r.isNew || (real && kHigakiIsReal))) CHECK(!IsWall(r));
    }
    std::printf("  %d walls (a stranger wins under %.0f%%, or who knows them under %.0f%%), %d heavy (under %.0f%% or %.0f%%)\n", walls, kStranger, kKnows, heavy, kHeavyStranger, kHeavyKnows);
    return Report("ch4_groups");
}
