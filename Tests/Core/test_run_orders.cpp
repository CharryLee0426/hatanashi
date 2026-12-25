// The baton between two rooms, DESIGN.md 2.6 and ARCHITECTURE.md 14.2: how many orders a run begins with and how they come back, who is on the list, who falls and who returns, how many
// enemies there is room for beside his men, and all of it in the save, also in the middle of an order.
#include "BotsOrders.h"
#include "Chapter5.h"
#include <memory>
using namespace shipped;

namespace {

const RunContent& All() { return Five().content; }
const ChapterDef& Chapter() { return All().chapters.at(4); }
const std::vector<std::string> kSeven{"ally_toothless", "ally_yahei", "ally_saburota", "ally_matsukichi", "ally_choshichi", "ally_genkichi", "ally_sahei"};
JsonValue& Part(JsonValue& json, const std::string& key) { for (auto& [name, value] : json.object) if (name == key) return value; return json.object.emplace_back(key, JsonValue{}).second; }

// A run of chapter 5 that goes where it is told.
struct Run5 {
    Profile profile;
    RunContent content = All();
    std::unique_ptr<RunDirector> director;
    explicit Run5(Profile p = Taisho(), std::uint64_t seed = 5) : profile(std::move(p)) { director = std::make_unique<RunDirector>(content, profile); director->SetBaseHealth(140); CHECK(director->Begin("ch5", seed).ok); }
    // Stands in this room at this depth, whatever the doors say; what an entrance does is done by Enter itself, so the rooms before it are of no matter.
    void To(const std::string& id) {
        const RoomDef& room = RoomOf5(id);
        for (RoomDef& other : content.chapters.at(4).rooms) if (other.id == id) { other.depthMin = 1; other.depthMax = 10; }
        for (std::uint64_t seed = 1; seed < 4000; ++seed) {
            profile.run.seed = seed; profile.run.depth = room.kind == RoomKind::Boss ? Chapter().roomsBeforeBoss : room.depthMin - 1; profile.run.beats.clear(); profile.run.roomId.clear(); profile.run.visitedRooms.clear();
            if (director->Enter(id).ok) return;
        }
        std::printf("  no way to %s\n", id.c_str()); CHECK(false);
    }
};

// ---- The data ------------------------------------------------------------------------------------------------------------------------------------

void WhatTheFileSays() {
    const ChapterOrders& orders = Chapter().orders;
    CHECK(orders.start == 5 && orders.most == 6 && orders.elite == 1 && orders.rest == 1 && orders.restMen == 2 && orders.boss == 3 && orders.men == kSeven && orders.more.size() == 2 && orders.moreFlag == "flag_ch4_boat_full");
    CHECK(Chapter().atOnce == 4 && Chapter().lastDoor == "最后一道门" && IsLast(Chapter()));
    for (std::size_t i = 0; i < 4; ++i) CHECK(All().chapters[i].orders.men.empty() && All().chapters[i].atOnce == 0 && !IsLast(All().chapters[i]) && ListOfMen(All(), Taisho(), All().chapters[i].id).empty());
    CHECK(ListOfMen(All(), Taisho(true), "ch5") == orders::Nine() && ListOfMen(All(), Taisho(false), "ch5") == kSeven && ListOfMen(All(), Taisho(), "ch9").empty());
    const JsonValue file = Placeholder5("run/chapter5.json");
    const auto refused = [&](const std::function<void(JsonValue&)>& change, const std::string& word) {
        JsonValue copy = file; change(Part(copy, "chapters").array.at(0)); RunContent out; const Result r = LoadFive(Five().catalog, copy, out);
        const bool good = !r.ok && r.error.find(word) != std::string::npos; CHECK(good); if (!good) std::printf("  expected '%s', got '%s'\n", word.c_str(), r.ok ? "accepted" : r.error.c_str());
    };
    const auto text = [](const char* s) { JsonValue v; v.kind = JsonValue::Kind::String; v.string = s; return v; };
    const auto number = [](double n) { JsonValue v; v.kind = JsonValue::Kind::Number; v.number = n; return v; };
    for (const auto& [key, bad] : std::vector<std::pair<const char*, double>>{{"start", 7}, {"most", 0}, {"most", 10}, {"elite", -1}, {"rest", 0.5}, {"restMen", -1}, {"boss", 7}}) refused([&, key = key, bad = bad](JsonValue& c) { Part(Part(c, "orders"), key) = number(bad); }, key);
    for (const char* key : {"start", "most", "elite", "rest", "restMen", "boss"}) refused([&](JsonValue& c) { std::erase_if(Part(c, "orders").object, [&](const auto& m) { return m.first == key; }); }, key);
    refused([&](JsonValue& c) { Part(Part(c, "orders"), "men").array.resize(4); }, "orders.men");
    refused([&](JsonValue& c) { Part(Part(c, "orders"), "men").array[0] = text("ally_nobody"); }, "unknown ally ally_nobody");
    refused([&](JsonValue& c) { Part(Part(c, "orders"), "men").array[0] = text("ally_yahei"); }, "repeats ally_yahei");
    refused([&](JsonValue& c) { Part(Part(c, "orders"), "more").array[0] = text("ally_yahei"); }, "ally_yahei is on the list twice");
    refused([&](JsonValue& c) { std::erase_if(Part(c, "orders").object, [](const auto& m) { return m.first == "moreFlag"; }); }, "moreFlag");
    refused([&](JsonValue& c) { Part(Part(c, "orders"), "moreFlag") = text("boat"); }, "moreFlag");
    refused([&](JsonValue& c) { Part(Part(c, "orders"), "bos") = number(3); }, "unknown member bos");
    refused([&](JsonValue& c) { Part(c, "atOnce") = number(7); }, "atOnce");
    refused([&](JsonValue& c) { Part(c, "startRank") = text("hatamoto"); }, "lastDoor");
}

// ---- A run ------------------------------------------------------------------------------------------------------------------------------------------

void ARunBegins() {
    for (const bool boat : {true, false}) { Run5 r(Taisho(boat)); CHECK(r.profile.run.orders == 5 && r.profile.run.fallen.empty() && r.profile.roster == (boat ? orders::Nine() : kSeven)); }
    // Whatever the last run has left behind, everybody is there on the next day.
    Profile p = Taisho(); p.roster = {"ally_sahei"}; p.run.fallen = {"ally_kogo"}; p.falls = {{"ally_kogo", 2}}; Run5 r(p); CHECK(r.profile.roster == orders::Nine() && r.profile.run.fallen.empty() && FallsOf(r.profile, "ally_kogo") == 2 && FallsOf(r.profile, "ally_sahei") == 0);
    // The chapters before have none of it, told again or not.
    Profile q = Taisho(); q.roster = {"ally_sahei"}; RunDirector d(All(), q); CHECK(d.Begin("ch4", 3).ok && q.run.orders == 0 && q.roster == std::vector<std::string>{"ally_sahei"});
}

void TheyComeBack() {
    Run5 r; RunState& run = r.profile.run;
    r.To("room_ch5_stone_steps"); CHECK(run.orders == 5);
    r.director->FightWon(); CHECK(run.orders == 5);                                          // a plain fight brings none
    r.To("room_ch5_drum_tower"); CHECK(run.orders == 5);
    run.orders = 1; r.director->FightWon(true); CHECK(run.orders == 2); r.director->FightWon(true); CHECK(run.orders == 2);     // once, however often it is said
    r.To("room_ch5_drum_tower"); r.director->FightWon(false); CHECK(run.orders == 2);          // whoever has not fought there gets nothing
    run.fallen = {"ally_yahei", "ally_kogo", "ally_sahei"}; r.profile.roster = {"ally_genkichi"};
    r.To("room_ch5_wounded_store"); CHECK(run.orders == 3 && run.fallen == std::vector<std::string>{"ally_sahei"} && r.profile.roster == (std::vector<std::string>{"ally_genkichi", "ally_yahei", "ally_kogo"}));
    r.To("room_ch5_wounded_store"); CHECK(run.orders == 4 && run.fallen.empty() && r.profile.roster.size() == 4);
    for (int i = 0; i < 4; ++i) r.To("room_ch5_wounded_store");
    CHECK(run.orders == 6);                                                                  // six and no more
    for (const int left : {0, 2, 3, 6}) { run.orders = left; r.To("room_ch5_tenshu"); CHECK(run.orders == 3); }
    // 独行, by the name of its behaviour: a room without an order brings one, one with an order none.
    r.content.boons.push_back({}); r.content.boons.back().id = "boon_alone"; r.content.boons.back().behaviour = "order_alone"; run.boons = {"boon_alone"};
    for (const int given : {1, 0}) { run.orders = 3; r.To("room_ch5_stone_steps"); CHECK(run.given == 0); run.given = given; r.director->FightWon(); CHECK(run.orders == 4 - given); }
    run.orders = 6; r.To("room_ch5_stone_steps"); r.director->FightWon(); CHECK(run.orders == 6);
    run.orders = 3; r.To("room_ch5_armoury"); r.director->FightWon(false); CHECK(run.orders == 3);      // to walk through a shop is no fight without an order
}

// ---- In the fight ------------------------------------------------------------------------------------------------------------------------------------

const career::Place& Ground() { static const career::Place place = [] { career::Place p; p.edge = 20; p.start = {0, 0}; p.spawns = career::Ring(20); return p; }(); return place; }

// Somebody who stands there and does nothing.
FighterDef Post() { FighterDef post; post.id = "enemy_post"; post.maxHealth = 1000; post.moveSpeed = 0; MoveDef m; m.id = "x"; post.moves.push_back(m); return post; }

void FromTheRunAndBack() {
    Run5 r; r.To("room_ch5_stone_steps");
    orders::Field s(Ground(), 1, HeroIn(All(), "ch5", Rank::Taisho), -1);
    CHECK(!s.world.Orders()); r.director->KeepOrders(s.world); CHECK(r.profile.run.orders == 5);                                          // nobody has handed it to him yet
    r.director->HandBaton(s.world, s.player); CHECK(s.Mine().left == 5 && s.Mine().men == orders::Nine());
    const auto step = [&](int ticks) { for (int i = 0; i < ticks; ++i) { s.Go(); r.director->KeepOrders(s.world); } };
    const FighterDef post = Post(); for (const float y : {1.5f, -1.5f}) s.world.Add(post, Team::Enemy, {6, y}, {-1, 0});          // one for each: whoever finds nobody goes home at once
    s.Go(orders::Orders(OrderKind::Charge, {1, 0})); step(19); CHECK(r.profile.run.orders == 5 && r.profile.run.given == 0);
    step(1); CHECK(r.profile.run.orders == 4 && r.profile.run.given == 1);                                                                 // spent at once
    // The two who are out there stand at the end of the list already, so whatever happens now, a save knows both of them.
    const std::vector<std::string> after{"ally_saburota", "ally_matsukichi", "ally_choshichi", "ally_genkichi", "ally_sahei", "ally_tomekichi", "ally_kogo", "ally_toothless", "ally_yahei"};
    CHECK(r.profile.roster == after); step(80); CHECK(r.profile.roster == after && s.came.size() == 2);
    {   // He closes the game here, and comes back: the room begins anew, the order is gone, and both men are there.
        Profile back; CHECK(LoadProfile(SaveProfile(r.profile), back).ok && back.run.orders == 4 && back.run.given == 0 && back.roster == after && back.run.fallen.empty() && back.run.roomId == "room_ch5_stone_steps");
        RunDirector again(All(), back); orders::Field t(Ground(), 1, HeroIn(All(), "ch5", Rank::Taisho), -1); again.HandBaton(t.world, t.player); CHECK(t.Mine().left == 4 && t.Mine().men == after && t.Mine().kind == OrderKind::None);
    }
    // One of them falls: he is struck from the list on that step, once, and counted for good.
    const std::string who = s.Of(s.came[0]).def.id; s.world.FindMutable(s.came[0])->health = 0; step(1);
    CHECK(who == "ally_toothless" && r.profile.run.fallen == std::vector<std::string>{who} && r.profile.roster.size() == 8 && !career::Has(r.profile.roster, who) && FallsOf(r.profile, who) == 1);
    step(500); std::vector<std::string> without = after; std::erase(without, who);
    CHECK(r.profile.run.fallen.size() == 1 && FallsOf(r.profile, who) == 1 && s.Mine().kind == OrderKind::None && r.profile.roster == without);
    { Profile back; CHECK(LoadProfile(SaveProfile(r.profile), back).ok && back.run.fallen == r.profile.run.fallen && back.falls == r.profile.falls); }
    // In the next room he is not called, and when he is dead the list of the next run has him again.
    r.director->FightWon(); r.To("room_ch5_shut_town"); orders::Field t(Ground(), 1, HeroIn(All(), "ch5", Rank::Taisho), -1); r.director->HandBaton(t.world, t.player); CHECK(t.Mine().men.size() == 8 && t.Mine().men[0] == "ally_saburota");
    CHECK(r.director->Die("enemy_monk").killedBy == "enemy_monk" && r.director->Begin("ch5", 9).ok && r.profile.roster == orders::Nine() && FallsOf(r.profile, who) == 1);
    // Whoever brings strangers (Reinforce) does not put them on the list.
    r.To("room_ch5_tenshu"); orders::Field u(Ground(), 1, HeroIn(All(), "ch5", Rank::Taisho), -1); r.profile.roster.clear(); r.profile.run.fallen = orders::Nine(); r.director->HandBaton(u.world, u.player); u.world.Reinforce(u.player, 3, "ally_newcomer");
    r.director->KeepOrders(u.world); CHECK(u.Mine().men.size() == 3 && FallsOf(r.profile, "ally_newcomer") == 0 && r.profile.roster.empty());
    // Nor does the save know them when one of them has fallen: nobody has heard their names.
    r.profile.run.fallen.clear(); r.profile.roster = {"ally_kogo"}; orders::Field w(Ground(), 1, HeroIn(All(), "ch5", Rank::Taisho), -1); r.director->HandBaton(w.world, w.player); w.world.Reinforce(w.player, 3, "ally_newcomer"); w.world.Add(post, Team::Enemy, {6, 0}, {-1, 0});
    const auto both = [&](int ticks) { for (int i = 0; i < ticks; ++i) { w.Go(); r.director->KeepOrders(w.world); } };
    w.Go(orders::Orders(OrderKind::Shield, {1, 0})); both(40); CHECK(w.came.size() == 2 && w.Of(w.came[0]).def.id == "ally_kogo" && w.Of(w.came[1]).def.id == "ally_newcomer" && r.profile.roster == std::vector<std::string>{"ally_kogo"});
    w.world.FindMutable(w.came[1])->health = 0; both(2); CHECK(w.Of(w.came[1]).phase == Phase::Dead && r.profile.run.fallen.empty() && FallsOf(r.profile, "ally_newcomer") == 0 && r.profile.roster == std::vector<std::string>{"ally_kogo"});
    // A hero without the baton gets none, nor does anybody in another chapter.
    orders::Field v(Ground(), 1, HeroIn(All(), "ch4", Rank::Taisho), -1); r.director->HandBaton(v.world, v.player); CHECK(!v.world.Orders() && !v.Hero().def.canOrder && v.Hero().def.maxHealth == 140);
}

// The books may be made up at any time and as often as one likes: before the room is won and after it, and also for the world of a room that he has left. Nothing is booked twice, and nothing
// is lost.
void BookedOnce() {
    const FighterDef hero = HeroIn(All(), "ch5", Rank::Taisho);
    const auto stand = [&](Run5& r) { auto s = std::make_unique<orders::Field>(Ground(), 1, hero, -1); r.director->HandBaton(s->world, s->player); for (const float y : {1.5f, -1.5f}) s->world.Add(Post(), Team::Enemy, {6, y}, {-1, 0}); return s; };
    const auto step = [&](Run5& r, orders::Field& s, int ticks) { for (int i = 0; i < ticks; ++i) { s.Go(); r.director->KeepOrders(s.world); } };
    {   // What an elite room brings stays with him while the room is still there, and the next order is taken from that.
        Run5 r; r.To("room_ch5_drum_tower"); const auto s = stand(r); s->Go(orders::Orders(OrderKind::Volley, {1, 0})); step(r, *s, 60); CHECK(r.profile.run.orders == 4 && r.profile.run.given == 1);
        r.director->FightWon(); CHECK(r.profile.run.orders == 5); step(r, *s, 20); CHECK(r.profile.run.orders == 5 && r.profile.run.given == 1);
        s->Go(orders::Orders(OrderKind::Volley, {1, 0})); step(r, *s, 60); CHECK(r.profile.run.orders == 4 && r.profile.run.given == 2);
    }
    {   // 独行 as well.
        Run5 r; r.content.boons.push_back({}); r.content.boons.back().id = "boon_alone"; r.content.boons.back().behaviour = "order_alone"; r.profile.run.boons = {"boon_alone"}; r.profile.run.orders = 2;
        r.To("room_ch5_stone_steps"); const auto s = stand(r); step(r, *s, 30); r.director->FightWon(); CHECK(r.profile.run.orders == 3); step(r, *s, 30); CHECK(r.profile.run.orders == 3);
    }
    {   // One falls. He rests, and the one who has fallen is back: the world that he has left changes nothing of that, nor does anybody who falls in it now.
        Run5 r; r.To("room_ch5_stone_steps"); const auto s = stand(r); s->Go(orders::Orders(OrderKind::Charge, {1, 0})); step(r, *s, 60); s->world.FindMutable(s->came[0])->health = 0; step(r, *s, 2);
        const std::string who = s->Of(s->came[0]).def.id; const auto listed = [&] { return static_cast<int>(std::count(r.profile.roster.begin(), r.profile.roster.end(), who)); };
        CHECK(listed() == 0 && r.profile.run.fallen == std::vector<std::string>{who} && FallsOf(r.profile, who) == 1 && r.profile.run.orders == 4);
        r.director->FightWon(); step(r, *s, 5); CHECK(r.profile.run.fallen.size() == 1 && FallsOf(r.profile, who) == 1);
        r.To("room_ch5_wounded_store"); CHECK(r.profile.run.orders == 5 && r.profile.run.fallen.empty() && listed() == 1 && r.profile.run.given == 0);
        s->world.FindMutable(s->came[1])->health = 0; step(r, *s, 30); CHECK(r.profile.run.orders == 5 && r.profile.run.fallen.empty() && listed() == 1 && r.profile.roster.size() == 9 && FallsOf(r.profile, who) == 1 && r.profile.falls.size() == 1 && r.profile.run.given == 0);
        const auto t = stand(r); step(r, *s, 5); CHECK(r.profile.run.orders == 5 && t->Mine().left == 5 && t->Mine().men.size() == 9);
    }
    {   // The room is put up a second time: what was spent the first time is spent, and the first world does not count any more.
        Run5 r; r.To("room_ch5_stone_steps"); const auto s = stand(r); s->Go(orders::Orders(OrderKind::Volley, {1, 0})); step(r, *s, 60); const auto t = stand(r); CHECK(t->Mine().left == 4 && r.profile.run.given == 0);
        s->Go(orders::Orders(OrderKind::Volley, {1, 0})); step(r, *s, 60); CHECK(s->Mine().given == 2 && r.profile.run.orders == 4);
        t->Go(orders::Orders(OrderKind::Volley, {1, 0})); step(r, *t, 60); CHECK(r.profile.run.orders == 3 && r.profile.run.given == 1);
    }
    {   // Whom strangers help out has given more than he had: that is none left, and not less than none.
        Run5 r; r.To("room_ch5_tenshu"); r.profile.run.orders = 1; const auto s = stand(r); s->world.Reinforce(s->player, 3, "ally_newcomer"); for (int i = 0; i < 3; ++i) { s->Go(orders::Orders(OrderKind::Volley, {1, 0})); step(r, *s, 60); }
        CHECK(s->Mine().given == 3 && r.profile.run.given == 3 && r.profile.run.orders == 0);
    }
    { Run5 r; r.To("room_ch5_stone_steps"); const auto s = stand(r); s->Go(orders::Orders(OrderKind::Volley, {1, 0})); step(r, *s, 10); r.director->Die("enemy_monk"); CHECK(r.director->Begin("ch5", 9).ok); step(r, *s, 60); CHECK(s->Mine().given == 1 && r.profile.run.orders == 5 && r.profile.run.given == 0); }      // nor does the run after this one pay for it
}

// ---- Who stands behind the door -------------------------------------------------------------------------------------------------------------------------

void RoomForHisMen() {
    int long5 = 0, veterans = 0, second = 0;
    Run5 r; std::vector<std::string> ids; for (const RoomDef& room : Chapter().rooms) if (!room.groups.empty()) ids.push_back(room.id);
    for (const std::string& id : ids) for (int at = 0; at < 12; ++at) {
        r.To(id); r.profile.run.veteran = at % 4 == 3 ? static_cast<int>(r.director->Spawns().size()) - 1 : at % 4 == 2 ? 0 : -1; r.profile.run.risk = at % 3 == 2 ? "risk_second_wave" : "";
        const std::vector<std::string> all = r.director->Spawns(); const FightPlan plan = r.director->Plan();
        CHECK(plan.enemies.size() == std::min<std::size_t>(all.size(), 4));
        if (r.profile.run.veteran >= 0) { ++veterans; CHECK(plan.veteran >= 0 && plan.enemies[static_cast<std::size_t>(plan.veteran)] == all[static_cast<std::size_t>(r.profile.run.veteran)]); } else CHECK(plan.veteran == -1);
        std::vector<std::string> met = plan.enemies; std::size_t waves = 0;
        for (const WaveDef& w : plan.waves) { if (waves++ < all.size() - plan.enemies.size()) { CHECK(w.enemies.size() == 1 && w.whenLeft == 3 && w.after == 0); met.push_back(w.enemies[0]); } else { ++second; CHECK(static_cast<std::size_t>(w.whenLeft) + w.enemies.size() <= 4); } }
        std::vector<std::string> sorted = all; std::sort(sorted.begin(), sorted.end()); std::sort(met.begin(), met.end()); CHECK(met == sorted);
        long5 += all.size() > 4;
    }
    CHECK(long5 > 0 && veterans > 0 && second > 0);
    // The chapters before stand there as they always did: six at once, and five more when one is left.
    const std::vector<std::string> seven(7, "enemy_spear_wall"); RunContent content = Four().content; content.chapters[3].rooms[1].groups = {seven}; content.chapters[3].rooms[1].threatBudget = 99;
    Profile p = Hatamoto(); RunDirector d(content, p); CHECK(d.Begin("ch4", 1).ok); p.run.depth = 1; p.run.roomId = content.chapters[3].rooms[1].id; p.run.group = 0;
    if (d.Spawns().size() == 7) { const FightPlan plan = d.Plan(); CHECK(plan.enemies.size() == 6 && plan.waves.size() == 1 && plan.waves[0].enemies.size() == 1 && plan.waves[0].whenLeft == 1); } else CHECK(false);
}

void TheDoorAndTheKit() {
    Profile p = Taisho(); RunDirector d(All(), p); CHECK(d.Begin("ch5", 5).ok);
    const RoomDef& keep = RoomOf5("room_ch5_tenshu");
    const auto written = [&] { p.run.depth = Chapter().roomsBeforeBoss; for (const RoomChoice& door : d.Doors()) if (door.kind == RoomKind::Boss) return door.rewardPreview; return std::string("none"); };
    CHECK(written().find("最后一道门") != std::string::npos && written().find(keep.healsText) != std::string::npos);
    Profile::ChapterTime& t = p.times.emplace_back(); t.id = "ch5"; t.cleared = true; CHECK(written().find("最后一道门") == std::string::npos && written().find(All().doorText.rematch) != std::string::npos);
    const FighterDef hero = HeroIn(All(), "ch5", Rank::Taisho); CHECK(hero.maxHealth == 140 && hero.canOrder && hero.canPlant && hero.canBrace && hero.parryWindow == 11);
    // Told again as the taisho, chapters 1 to 4 have his health and nothing that he had not then.
    for (const char* id : {"ch1", "ch2", "ch3", "ch4"}) CHECK(!HeroIn(All(), id, Rank::Taisho).canOrder);
    CHECK(HeroIn(All(), "ch4", Rank::Hatamoto).maxHealth == 130 && !HeroIn(All(), "ch5", Rank::Hatamoto).canOrder);
}

void TheSaveIsTheOldOne() {
    // Nothing of this is in the save of somebody who has not come so far, so nobody can tell from the file that there is a fifth chapter.
    const std::string old = SaveProfile(Hatamoto()); CHECK(old.find("\"falls\"") == std::string::npos && old.find("\"ending\"") == std::string::npos);
    Profile p = Taisho(); p.falls = {{"ally_yahei", 3}, {"ally_kogo", 1}}; p.ending = EndingStep::River; Profile back; CHECK(LoadProfile(SaveProfile(p), back).ok && back.falls == p.falls && back.ending == EndingStep::River && SaveProfile(back) == SaveProfile(p));
}

}  // namespace

int main() {
    WhatTheFileSays();
    ARunBegins();
    TheyComeBack();
    FromTheRunAndBack();
    BookedOnce();
    RoomForHisMen();
    TheDoorAndTheKit();
    TheSaveIsTheOldOne();
    return Report("run_orders");
}
