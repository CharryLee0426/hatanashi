// Two rules of a run that chapter 4 needed. Cards that leave each other nothing to do are not offered together (BoonDef::excludes): after 不举旗 no 宽旗, and after 宽旗 no 不举旗, neither in a room, at the shop nor
// in the promise on a door. And a shop or a rest may be met a second time in a run (RoomDef::againMin): the trader who follows the army, or the coins of the second half have no use.
#include "Chapter5.h"
#include <algorithm>
#include <functional>
#include <initializer_list>
#include <map>
#include <set>
#include <tuple>
using namespace shipped;

namespace {

const RunContent& All() { return Five().content; }
bool Has(const std::vector<std::string>& ids, const std::string& id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }
bool RuledOut(const std::string& a, const std::string& b) { return Has(Boon(All(), a).excludes, b) || Has(Boon(All(), b).excludes, a); }
const std::vector<std::string> kNeedTheBanner{"boon_wide_cloth", "boon_deep_pole", "boon_bait_cloth", "boon_fallen_fire", "boon_banner_hedge"};

Profile InRoom(const std::string& chapter, const std::string& room, int depth, std::uint64_t seed, std::vector<std::string> boons, Rank rank = Rank::Hatamoto) {
    Profile p; p.rank = rank; p.run.active = true; p.run.seed = seed; p.run.chapterId = chapter; p.run.roomId = room; p.run.depth = depth; p.run.coins = 500; p.run.boons = std::move(boons);
    return p;
}

// ---- The data ------------------------------------------------------------------------------------------------------------------------------------

void WhatTheFilesSay() {
    int lists = 0;
    for (const BoonDef& b : All().boons) {
        lists += !b.excludes.empty();
        for (const std::string& id : b.excludes) CHECK(Boon(All(), id).id == id && id != b.id);
        if (b.fromChapterId.empty()) CHECK(b.excludes.empty());                         // chapters 1 to 3 know nothing of it
    }
    CHECK(lists == 1 && Boon(All(), "boon_no_banner").excludes == kNeedTheBanner);
    // The others live with it: 绣名 counts whether a banner stands or not, and 背旗 is for whoever leaves it on his back.
    for (const char* id : {"boon_name_thread", "boon_carried_banner"}) CHECK(!RuledOut(id, "boon_no_banner"));
    int again = 0;
    for (const ChapterDef& c : All().chapters) for (const RoomDef& r : c.rooms) if (r.againMin) { ++again; CHECK(r.id == "room_ch4_sutler" && r.depthMin == 4 && r.depthMax == 4 && r.againMin == 8 && r.againMax == 10); }
    CHECK(again == 1);
}

JsonValue& Part(JsonValue& json, const std::string& key) { for (auto& [name, value] : json.object) if (name == key) return value; return json.object.emplace_back(key, JsonValue{}).second; }
JsonValue Text(const char* s) { JsonValue v; v.kind = JsonValue::Kind::String; v.string = s; return v; }
JsonValue Number(double n) { JsonValue v; v.kind = JsonValue::Kind::Number; v.number = n; return v; }
JsonValue Texts(std::initializer_list<const char*> all) { JsonValue v; v.kind = JsonValue::Kind::Array; for (const char* s : all) v.array.push_back(Text(s)); return v; }

// The small world of the loader: a chapter with a shop, a beat and one plain room, and three boons.
Result Load(const std::function<void(JsonValue&)>& change) {
    JsonValue json = Parse(R"({"doorText": {"rest": "{health}", "shop": "s", "hidden": "h", "promotion": "{rank}", "rematch": "r", "boon": "b", "schoolBoon": "{school}", "elite": "{reward}", "rankNames": {"peasant": "a", "ashigaru": "b", "samurai": "c", "hatamoto": "d", "taisho": "e"}},
        "chapters": [{"id": "ch1", "name": "n", "bossId": "boss_x", "startRank": "peasant", "promotesTo": "ashigaru", "roomsBeforeBoss": 6, "rooms": [
            {"id": "room_plain", "name": "p", "kind": "combat", "depthMin": 1, "depthMax": 6, "threatBudget": 3, "enemies": ["enemy_x"]},
            {"id": "room_beat", "name": "t", "kind": "story", "depthMin": 4, "depthMax": 4, "threatBudget": 3, "enemies": ["enemy_x"], "beat": true},
            {"id": "room_shop", "name": "s", "kind": "shop", "depthMin": 2, "depthMax": 2, "threatBudget": 0},
            {"id": "room_rest", "name": "f", "kind": "rest", "depthMin": 3, "depthMax": 3, "threatBudget": 0},
            {"id": "room_boss", "name": "b", "kind": "boss", "depthMin": 7, "depthMax": 7, "threatBudget": 0}]}],
        "boons": [{"id": "boon_a", "name": "a", "school": "s", "rarity": 0, "minRank": "peasant", "description": "d", "behaviour": "x"},
                  {"id": "boon_b", "name": "b", "school": "s", "rarity": 0, "minRank": "peasant", "description": "d", "behaviour": "x"},
                  {"id": "boon_c", "name": "c", "school": "s", "rarity": 0, "minRank": "peasant", "description": "d", "behaviour": "x"}]})");
    change(json);
    RunCatalog catalog; catalog.behaviours = {"x"}; catalog.threatCosts = {{"enemy_x", 1}};
    RunContent out; return LoadRunContent({json}, catalog, out);
}
void WhatTheLoaderRefuses() {
    const auto refused = [](const std::function<void(JsonValue&)>& change, const std::string& word) {
        const Result r = Load(change); const bool good = word.empty() ? r.ok : !r.ok && r.error.find(word) != std::string::npos; CHECK(good);
        if (!good) std::printf("  expected '%s', got '%s'\n", word.c_str(), r.ok ? "accepted" : r.error.c_str());
    };
    const auto boon = [](JsonValue& j, std::size_t i) -> JsonValue& { return Part(j, "boons").array.at(i); };
    const auto room = [](JsonValue& j, std::size_t i) -> JsonValue& { return Part(Part(j, "chapters").array.at(0), "rooms").array.at(i); };
    refused([](JsonValue&) {}, "");
    refused([&](JsonValue& j) { Part(boon(j, 0), "excludes") = Texts({"boon_b"}); }, "");
    refused([&](JsonValue& j) { Part(boon(j, 0), "excludes") = Text("boon_b"); }, "excludes");
    refused([&](JsonValue& j) { Part(boon(j, 0), "excludes") = Texts({"boon_z"}); }, "unknown boon boon_z");
    refused([&](JsonValue& j) { Part(boon(j, 0), "excludes") = Texts({"boon_a"}); }, "rule each other out");
    refused([&](JsonValue& j) { Part(boon(j, 0), "excludes") = Texts({"boon_b"}); Part(boon(j, 0), "requires") = Texts({"boon_b"}); }, "rule each other out");
    refused([&](JsonValue& j) { Part(boon(j, 0), "excludes") = Texts({"boon_b"}); Part(boon(j, 2), "requires") = Texts({"boon_a", "boon_b"}); }, "rule each other out");      // nobody can ever have both of them
    refused([&](JsonValue& j) { Part(boon(j, 0), "excludes") = Texts({"boon_c"}); Part(boon(j, 1), "requires") = Texts({"boon_a"}); Part(boon(j, 2), "requires") = Texts({"boon_b"}); }, "rule each other out");      // nor by way of a third
    const auto twice = [&](std::size_t i, double from, double to) { return [&, i, from, to](JsonValue& j) { Part(room(j, i), "againMin") = Number(from); Part(room(j, i), "againMax") = Number(to); }; };
    refused(twice(2, 3, 6), ""); refused(twice(2, 6, 6), ""); refused(twice(3, 5, 5), "");
    refused(twice(0, 6, 6), "only a shop or a rest"); refused(twice(1, 5, 6), "only a shop or a rest"); refused(twice(4, 6, 6), "only a shop or a rest");
    refused(twice(2, 2, 6), "above depthMax"); refused(twice(2, 5, 4), "above depthMax"); refused(twice(2, 5, 7), "behind the last room"); refused(twice(2, 4, 4), "leave no depth");
    refused([&](JsonValue& j) { Part(room(j, 2), "againMin") = Number(5); }, "againMax");
    refused([&](JsonValue& j) { twice(2, 5, 6)(j); twice(3, 5, 6)(j); }, "only one room");
}

// ---- Cards that rule each other out ------------------------------------------------------------------------------------------------------------------

void NoDeadCards() {
    // Every room of chapters 4 and 5 that gives something, many seeds: with one of them in his hands the others never come, and before that they do.
    for (const auto& [chapter, name, depth] : std::vector<std::tuple<std::string, std::string, int>>{{"ch4", "room_ch4_red_ridge", 2}, {"ch4", "room_ch4_sutler", 4}, {"ch4", "room_ch4_red_guard", 8}, {"ch5", "room_ch5_stone_steps", 4}, {"ch5", "room_ch5_armoury", 7}}) {
        std::map<std::string, int> plain;
        for (const std::string& has : {std::string(), std::string("boon_no_banner"), std::string("boon_wide_cloth"), std::string("boon_banner_hedge"), std::string("boon_name_thread")}) {
            std::map<std::string, int> seen;
            for (std::uint64_t seed = 1; seed <= 500; ++seed) {
                Profile p = InRoom(chapter, name, depth, seed, has.empty() ? std::vector<std::string>{} : std::vector<std::string>{has}, Rank::Taisho); RunDirector d(All(), p);
                const std::vector<BoonDef> offers = d.Offers(); CHECK(offers.size() == 3);
                for (const BoonDef& b : offers) { ++seen[b.id]; CHECK(has.empty() || !RuledOut(has, b.id)); }
            }
            if (has.empty()) { plain = seen; CHECK(plain["boon_no_banner"] > 0); for (const std::string& id : kNeedTheBanner) CHECK(plain[id] > 0); continue; }
            const bool without = has == "boon_no_banner", either = has == "boon_name_thread";
            CHECK((seen["boon_no_banner"] > 0) == either);
            for (const std::string& id : kNeedTheBanner) CHECK(id == has || (seen[id] > 0) == !without);
        }
    }
    // It cannot be taken past the rule either.
    Profile p = InRoom("ch4", "room_ch4_red_ridge", 2, 3, {"boon_no_banner"}); RunDirector d(All(), p);
    for (const std::string& id : kNeedTheBanner) CHECK(!d.Take(id).ok);
    // The choice before the first door knows it as well: whoever began with nothing may be shown each of them, and never two that he could not have together after the first was his.
    std::set<std::string> first;
    for (std::uint64_t seed = 1; seed <= 400; ++seed) { Profile q = Hatamoto(); RunDirector e(All(), q); CHECK(e.Begin("ch4", seed).ok); for (const BoonDef& b : e.StartOffers()) first.insert(b.id); }
    CHECK(first.count("boon_no_banner") && first.count("boon_wide_cloth"));
}

// The door promises a school only if the room can keep it. With 不举旗, 绣名 and 背旗 in his hands there is nothing left of 旗印, although three of its cards are still in the box.
void TheDoorKeepsItsWord() {
    int promised = 0, before = 0;
    for (const bool empty : {false, true}) for (std::uint64_t seed = 1; seed <= 400; ++seed) {
        Profile p = Hatamoto(); RunDirector d(All(), p); CHECK(d.Begin("ch4", seed).ok);
        p.run.boons = empty ? std::vector<std::string>{"boon_no_banner", "boon_name_thread", "boon_carried_banner"} : std::vector<std::string>{"boon_no_banner"};
        p.run.beats.clear(); p.run.startTaken = true;
        const std::vector<std::string> own = p.run.boons;
        for (int depth = 0; depth < 5; ++depth) {
            const auto doors = d.Doors(); CHECK(!doors.empty()); if (doors.empty()) break;
            for (const RoomChoice& door : doors) if (door.rewardPreview.find("旗印") != std::string::npos) {
                ++(empty ? promised : before);
                Profile copy = p; RunDirector there(All(), copy); CHECK(there.Enter(door.roomId).ok); copy.run.encounterWell = false;
                const auto offers = there.Offers();
                CHECK(std::any_of(offers.begin(), offers.end(), [](const BoonDef& b) { return b.school == "旗印"; }));
            }
            CHECK(d.Enter(doors[seed % doors.size()].roomId).ok); p.run.rewardTaken = true; p.run.boons = own;
        }
    }
    CHECK(promised == 0 && before > 50);
}

// ---- The trader comes back -----------------------------------------------------------------------------------------------------------------------------

void TheTraderComesBack() {
    const ChapterDef& chapter = All().chapters.at(3);
    for (const bool first : {true, false}) {
        std::map<int, int> at; int doorsMost = 0, alone = 0, changed = 0, bought = 0;
        for (std::uint64_t seed = 1; seed <= 600; ++seed) {
            Profile p = Hatamoto(); RunDirector d(All(), p); d.SetBaseHealth(130); CHECK(d.Begin("ch4", seed).ok);
            if (!first) p.run.beats.clear();                       // he has seen every beat
            int early = 0, late = 0; std::vector<std::string> shelf[2];
            for (int depth = 1; depth <= chapter.roomsBeforeBoss; ++depth) {
                const auto doors = d.Doors(); CHECK(!doors.empty()); if (doors.empty()) break;
                doorsMost = std::max(doorsMost, static_cast<int>(doors.size()));
                const RoomChoice* shop = nullptr; for (const RoomChoice& door : doors) if (door.roomId == "room_ch4_sutler") { CHECK(!shop); shop = &door; }
                if (shop) { ++at[depth]; ++(depth <= 4 ? early : late); alone += doors.size() == 1; CHECK(shop->kind == RoomKind::Shop && shop->risk.empty()); }
                // The same doors, however often he looks, and whichever way he has come.
                const auto again = d.Doors(); CHECK(again.size() == doors.size() && again.front().roomId == doors.front().roomId);
                CHECK(d.Enter(shop ? shop->roomId : doors[seed % doors.size()].roomId).ok);
                if (!shop) { p.run.rewardTaken = true; continue; }
                const auto offers = d.Offers(); CHECK(offers.size() == 3 && d.Price(offers[0]) > 0);
                for (const BoonDef& b : offers) shelf[depth > 4].push_back(b.id);
                p.run.coins = 100; if (depth > 4) { CHECK(d.Take(offers[0].id).ok && p.run.coins == 100 - d.Price(offers[0])); ++bought; CHECK(d.Offers().empty()); }        // he may buy there, although he has been in this room before, and once
            }
            CHECK(early == 1 && late == 1); changed += shelf[0] != shelf[1];
        }
        CHECK(at.size() == (first ? 3u : 4u) && at[4] == 600 && at[8] > 100 && at[10] > 100 && at[9] == (first ? 0 : at[9]) && (first || at[9] > 100));         // the ferry is alone on depth 9 until he has seen it
        CHECK(doorsMost <= 4 && alone == 0 && changed > 590 && bought == 600);
    }
    // In no other chapter does a room without a fight come twice.
    for (const char* id : {"ch1", "ch2", "ch3", "ch5"}) for (std::uint64_t seed = 1; seed <= 100; ++seed) {
        Profile p = Taisho(); RunDirector d(All(), p); CHECK(d.Begin(id, seed).ok); p.run.beats.clear(); std::set<std::string> met;
        while (true) {
            const auto doors = d.Doors(); if (doors.empty()) break;
            for (const RoomChoice& door : doors) if (door.kind == RoomKind::Shop || door.kind == RoomKind::Rest) CHECK(met.insert(door.roomId).second);
            CHECK(d.Enter(doors[0].roomId).ok); p.run.rewardTaken = true; if (doors[0].kind == RoomKind::Boss) break;
        }
    }
}

}  // namespace

int main() {
    WhatTheFilesSay(); WhatTheLoaderRefuses(); NoDeadCards(); TheDoorKeepsItsWord(); TheTraderComesBack();
    return Report("run_excludes");
}
