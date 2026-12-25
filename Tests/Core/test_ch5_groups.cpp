// Which groups of chapter 5 are walls: DESIGN.md 8.5. Every group in every room in which it can stand, with full health, no boon and no order, against four people: a stranger who goes for whoever
// is nearest; the whole man of chapter 4 who meets all of them for the first time, and the same man after eight runs; and the average one of chapter 3 who knows them.
//   out/tests/test_ch5_groups 0 1 200        prints the whole table at once, 200 fights for each number
// As long as a room is not built it is a circle with the marks that ARCHITECTURE.md 14.1 asks for (Career5.h), and the first line says how many are. Who stands on which mark counts for more than
// who is in the group (DESIGN.md 5.1), so the table is to be printed anew when the rooms are there; the bounds below are asked of the real marks by themselves from then on.
// Two groups may be walls for a stranger, the two with two bundles side by side that DESIGN.md 8.5 names: they are there for the order to charge. So they are asked as well whether it answers them.
// Everybody else who can be met has to be fair without an order.
// Shards: 4
#include "Career5.h"
#include "Judge.h"
using namespace career5;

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
constexpr double kNew = 50, kKnows = 70, kHeavyNew = 70, kHeavyKnows = 90;             // as in test_ch4_groups.cpp
const std::set<std::string> kExceptions{"bridge_assault 2", "inner_bailey 1"};

std::string Signs(const std::vector<std::string>& ids) {
    static const std::map<std::string, const char*> sign{{"enemy_monk", "僧"}, {"enemy_drummer", "鼓"}, {"enemy_charger", "冲"}, {"enemy_ashigaru_swarmer", "杂"}, {"enemy_shield_bearer", "竹"}, {"enemy_musketeer", "铳"}, {"enemy_bomber", "焙"}, {"enemy_spear_wall", "枪"}, {"enemy_archer", "弓"}, {"enemy_duelist", "剑"}, {"enemy_grappler", "捕"}, {"enemy_ambusher", "乱"}};
    std::string all;
    for (const std::string& id : ids) { const auto found = sign.find(id); CHECK(found != sign.end()); if (found != sign.end()) all += found->second; }
    return all;
}

// He goes for whoever is nearest and strikes light blows, and sees that somebody who sits at a banner is out of it (as in test_ch4_groups.cpp).
struct Newcomer5 {
    ch3::Stranger man;
    Command operator()(Sim& s) {
        const Command c = man(s);
        const auto sits = [](const Fighter& f) { return f.team == Team::Enemy && f.out; };
        if ((c.kind != CommandKind::Attack && c.kind != CommandKind::Move) || std::none_of(s.world.Fighters().begin(), s.world.Fighters().end(), sits)) return c;
        const Fighter* foe = Nearest(s, [](const Fighter& f) { return !f.out && !f.unseen; });
        return foe && s.Hero().stamina > 28 ? Assault(s, *foe, Kit(Rank::Samurai).light) : c;
    }
};

// The same stranger, who gives one kind of order and nothing else as soon as he may, towards a man with a bundle if there is one.
struct OneOrder {
    Newcomer5 man;
    OrderKind kind;
    int most;
    Tick again = 0;
    Command operator()(Sim& s) {
        const Command c = man(s);
        const Baton* baton = s.world.Orders();
        if (!baton || baton->away || baton->kind != OrderKind::None || baton->left <= 0 || baton->given >= most || s.world.Now() < again || s.Hero().phase != Phase::Idle) return c;
        const Fighter* aim = nullptr;
        for (const Fighter& f : s.world.Fighters()) if (f.team == Team::Enemy && InFight(f) && (!aim || (f.def.id == "enemy_shield_bearer" && aim->def.id != f.def.id))) aim = &f;
        if (!aim) return c;
        again = s.world.Now() + 60;
        s.world.Submit(s.player, ::orders::Orders(kind, Normalized(aim->position - s.Hero().position)));
        return c;
    }
};

struct GroupTally {
    int fights = 0, won = 0;
    double lost = 0, seconds = 0;
    void Add(const Fought& f) { ++fights; won += f.won; lost += static_cast<double>(f.lost); seconds += static_cast<double>(f.ticks) / 60.0; CHECK(!f.endless && f.bodies <= 7); }
    double Wins() const { return judge::Share(won, fights); }
    std::string Text() const { char all[48]; std::snprintf(all, sizeof all, "%3.0f%% -%3.0f %4.1f s", Wins(), lost / fights, seconds / fights); return all; }
};
std::uint64_t DiceOf(const RoomDef& room) { std::uint64_t all = 7; for (const char c : room.id) all = (all * 131 + static_cast<unsigned char>(c)) % 1000003; return all * 10007; }
// orders: he has the baton of the first room of a run, five of them.
template <class Make> GroupTally Measure(const Meeting& m, int fights, bool orders, Make&& make) {
    GroupTally out;
    const FightPlan plan = PlanOf(*m.ids);
    const FighterDef hero = ::orders::General();
    for (int i = 0; i < fights; ++i) {
        const std::uint64_t seed = DiceOf(*m.room) + static_cast<std::uint64_t>(i * 7 + 1), dice = seed * 131 + 5;
        Profile profile = Taisho();
        RunDirector director(Five().content, profile);
        director.SetBaseHealth(hero.maxHealth);
        CHECK(director.Begin("ch5", dice).ok);
        auto man = make(seed);
        const Fought f = FightRoom(PlaceOf(m.room->id), plan, hero, nullptr, orders ? &director : nullptr, man, dice);
        CHECK(orders || f.given == 0);
        out.Add(f);
    }
    return out;
}

struct Row { Meeting meeting; GroupTally stranger, fresh, knows, again; };
bool IsWall(const Row& r) { return r.stranger.Wins() < kNew || r.fresh.Wins() < kNew || r.knows.Wins() < kKnows || r.again.Wins() < kKnows; }
bool IsHeavy(const Row& r) { return r.stranger.Wins() < kHeavyNew || r.fresh.Wins() < kHeavyNew || r.knows.Wins() < kHeavyKnows || r.again.Wins() < kHeavyKnows; }

// Nothing that a door can show is left out: every group of a room, every group of the deck somewhere, and the two exceptions are what they are said to be.
void AllOfThem(const std::vector<Meeting>& all) {
    std::set<int> decks;
    int own = 0, written = 0, two = 0;
    for (const Meeting& m : all) { own += m.own; if (!m.own) decks.insert(m.group - static_cast<int>(m.room->groups.size())); }
    for (const RoomDef& room : Keep().rooms) written += static_cast<int>(room.groups.size());
    CHECK(own == written && decks.size() == Keep().deck.size());
    for (const Meeting& m : all) {
        const auto many = [&](const char* id) { return std::count(m.ids->begin(), m.ids->end(), id); };
        const bool bundles = many("enemy_shield_bearer") >= 2 && many("enemy_bomber") == 0;
        two += bundles;
        CHECK(bundles == (kExceptions.count(NameOf(m)) > 0));
    }
    CHECK(two == static_cast<int>(kExceptions.size()));
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int fights = argc > 3 ? std::max(1, std::atoi(argv[3])) : kFights;
    const std::vector<Meeting> all = Meetings();
    AllOfThem(all);
    Past none, known;
    known.runs = 8;
    for (const auto& [id, cost] : Five().content.threatCosts) known.fought[id] = 8;
    const moon::Fencer hands = career4::kAverage.same.hands, practised = career4::Practised(hands, 8);
    std::printf("  %zu meetings, %d of the %zu rooms are built and the others circles, %d fights for each number: wins, health lost of %.0f, seconds\n", all.size(), RoomsBuilt(), Keep().rooms.size(), fights, static_cast<double>(::orders::General().maxHealth));
    int walls = 0, heavy = 0;
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (!shard.Owns(static_cast<int>(i))) continue;
        Row r{all[i], {}, {}, {}, {}};
        const std::string name = NameOf(r.meeting);
        const bool exception = kExceptions.count(name) > 0;
        r.stranger = Measure(r.meeting, fights, false, [](std::uint64_t seed) { return Newcomer5{ch3::Stranger(seed)}; });
        r.fresh = Measure(r.meeting, fights, false, [&](std::uint64_t seed) { return TheWholeMan(career4::kAverage, hands, none, seed); });
        r.knows = Measure(r.meeting, fights, false, [](std::uint64_t seed) { return ch3::Knower(career::kAverage, 8, seed); });
        r.again = Measure(r.meeting, fights, false, [&](std::uint64_t seed) { return TheWholeMan(career4::kAverage, practised, known, seed); });
        walls += IsWall(r); heavy += IsHeavy(r) && !IsWall(r);
        std::printf("  %-22s %2d  stranger %s | whole, new %s | knows them %s | whole, again %s | %-6s %s\n", name.c_str(), r.meeting.cost, r.stranger.Text().c_str(), r.fresh.Text().c_str(), r.knows.Text().c_str(), r.again.Text().c_str(), IsWall(r) ? "WALL" : IsHeavy(r) ? "heavy" : "", Signs(*r.meeting.ids).c_str());
        if (fights >= 60 && !exception) CHECK(!IsWall(r));
        if (!exception) continue;
        // One charge opens the way, and neither of the other two does, not even three times: it is the room in which one learns what the charge is for.
        const auto gives = [&](OrderKind kind, int most) { return Measure(r.meeting, fights, true, [=](std::uint64_t seed) { return OneOrder{{ch3::Stranger(seed)}, kind, most}; }); };
        const GroupTally charge = gives(OrderKind::Charge, 1), volleys = gives(OrderKind::Volley, 3), shields = gives(OrderKind::Shield, 3);
        std::printf("  %-22s     the stranger with one charge %s, with three volleys %s, three times behind bundles %s\n", "", charge.Text().c_str(), volleys.Text().c_str(), shields.Text().c_str());
        if (fights < 60) continue;
        CHECK(r.fresh.Wins() >= kHeavyNew && r.knows.Wins() >= kHeavyKnows && r.again.Wins() >= kHeavyKnows);
        CHECK(charge.Wins() >= kHeavyNew && charge.Wins() >= r.stranger.Wins() + 30 && charge.Wins() > volleys.Wins() + 10 && charge.Wins() > shields.Wins() + 10);
    }
    std::printf("  %d walls (somebody new wins under %.0f%%, or somebody who knows them under %.0f%%), %d heavy (under %.0f%% or %.0f%%)\n", walls, kNew, kKnows, heavy, kHeavyNew, kHeavyKnows);
    return Report("ch5_groups");
}
