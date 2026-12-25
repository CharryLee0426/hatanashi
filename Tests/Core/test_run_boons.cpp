// Boon content, offers, shop and rest rules, and how boons change the fighter.
#include "Chapter5.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
using namespace shipped;

namespace {
void Problem(const char* what) { ++g_checks; ++g_failures; std::printf("FAIL %s\n", what); }
bool Owns(const Profile& p, const std::string& id) { return std::find(p.run.boons.begin(), p.run.boons.end(), id) != p.run.boons.end(); }
std::vector<std::string> Ids(const std::vector<BoonDef>& boons) { std::vector<std::string> ids; for (const auto& b : boons) ids.push_back(b.id); return ids; }

// Places the player in a room directly, to test its rules without walking there.
void PutIn(Profile& p, const std::string& room, int depth, std::uint64_t seed = 1) { p.run = RunState{}; p.run.active = true; p.run.seed = seed; p.run.chapterId = "ch1"; p.run.roomId = room; p.run.depth = depth; }

void TestContent(const RunContent& content) {
    std::set<std::string> schools, behaviours, names;
    int peasant = 0;
    for (const auto& b : content.boons) {
        schools.insert(b.school); behaviours.insert(b.behaviour); names.insert(b.name);
        peasant += b.minRank == Rank::Peasant && b.rarity < 3;
        for (const std::string& d : {b.description, b.laterDescription.empty() ? b.description : b.laterDescription, b.thirdDescription.empty() ? b.description : b.thirdDescription, b.fourthDescription.empty() ? b.description : b.fourthDescription}) {
            CHECK(d.find("帧") == std::string::npos);   // a frame has no fixed length for a player
            CHECK(std::any_of(d.begin(), d.end(), [](char c) { return c >= '0' && c <= '9'; }) || b.id == "boon_follow_through");   // a rule without a number is not exact
            for (const auto& mod : b.mods) {
                std::string shown = std::to_string(static_cast<int>(std::lround(mod.add != 0.0f ? std::fabs(mod.add) : std::fabs(mod.mul - 1.0f) * 100))) + (mod.add != 0.0f ? "" : "%");
                if (mod.add != 0.0f && (mod.stat == ModStat::DodgeIFrames || mod.stat == ModStat::ParryWindow)) {   // ticks in the data, seconds on the screen
                    char seconds[32]; std::snprintf(seconds, sizeof seconds, "%.2f 秒", static_cast<double>(std::fabs(mod.add)) / kTicksPerSecond); shown = seconds;
                }
                const bool stated = d.find(" " + shown) != std::string::npos;
                if (!stated) std::printf("%s does not state its stat change of %s\n", b.id.c_str(), shown.c_str());
                CHECK(stated);
            }
        }
    }
    CHECK(content.boons.size() >= 18 && peasant >= 18 && schools.size() >= 3);
    CHECK(behaviours.size() == content.boons.size() && names.size() == content.boons.size());
    CHECK(Boon(content, "boon_shared_wound").name == "共业" && !names.count("同业"));   // shared karma, not a shared trade
}

void TestOffers(const RunContent& content) {
    std::map<std::string, int> offered;
    int bad = 0, themed = 0, themeKept = 0;
    for (std::uint64_t seed = 0; seed < 3000; ++seed) {
        Profile p; p.rank = static_cast<Rank>(seed % 5);
        RunDirector d(content, p); d.Begin("ch1", seed);
        Rng choice(seed);
        while (true) {
            const auto doors = d.Doors();
            if (doors.empty()) break;
            const RoomChoice door = doors[choice.Below(static_cast<std::uint32_t>(doors.size()))];
            d.Enter(door.roomId);
            const auto offers = d.Offers();
            const auto ids = Ids(offers);
            const bool gives = door.kind != RoomKind::Rest && door.kind != RoomKind::Boss;
            bad += ids.size() != (gives ? 3u : 0u) || std::set<std::string>(ids.begin(), ids.end()).size() != ids.size() || ids != Ids(d.Offers());
            for (const auto& b : offers) {
                ++offered[b.id];
                bad += b.minRank > p.rank || Owns(p, b.id) || b.rarity == 3;
                for (const auto& need : b.requires_) bad += !Owns(p, need);
            }
            if (door.rewardPreview.find("的恩赐") != std::string::npos) {
                ++themed;
                themeKept += std::any_of(offers.begin(), offers.end(), [&](const BoonDef& b) { return door.rewardPreview.find(b.school) != std::string::npos; });
            }
            if (offers.empty() || door.kind == RoomKind::Shop) continue;
            CHECK(!d.Take("boon_missing").ok);
            CHECK(d.Take(offers[choice.Below(3)].id).ok);
            CHECK(d.Offers().empty() && !d.Take(offers[0].id).ok && !d.Take(offers[1].id).ok);   // one reward per room
        }
    }
    CHECK(bad == 0);
    CHECK(themed > 0 && themeKept == themed);   // the school on the door is what the room gives
    for (const auto& b : content.boons) if (b.rarity < 3) { if (!offered[b.id]) std::printf("never offered: %s\n", b.id.c_str()); CHECK(offered[b.id] > 0); }
}

void TestPoolRunsOut(const RunContent& content) {
    Profile p; RunDirector d(content, p);
    PutIn(p, "room_ch1_burnt_paddy", 1);
    std::size_t taken = 0, last = 3;
    while (true) {
        const auto offers = d.Offers();
        CHECK(offers.size() <= last);
        last = offers.size();
        if (offers.empty()) break;
        CHECK(d.Take(offers[0].id).ok);
        ++taken;
        p.run.rewardTaken = false;   // next room, as far as rewards are concerned
    }
    const auto expected = std::count_if(content.boons.begin(), content.boons.end(), [](const BoonDef& b) { return b.minRank == Rank::Peasant && b.rarity < 3; });
    CHECK(static_cast<std::ptrdiff_t>(taken) == expected);
    CHECK(!d.Doors().empty() && d.Enter(d.Doors()[0].roomId).ok);   // no reward, but still a way on

    RunContent none = content; none.boons.clear();
    Profile q; RunDirector e(none, q); e.Begin("ch1", 4);
    int rooms = 0;
    while (!e.Doors().empty()) { CHECK(e.Enter(e.Doors()[0].roomId).ok && e.Offers().empty()); ++rooms; }
    CHECK(rooms == 9 && e.DefeatBoss().victory);
}

void TestHiddenReward(const RunContent& content) {
    Profile p; RunDirector d(content, p);
    for (std::uint64_t seed = 0; seed < 200; ++seed) {
        PutIn(p, "room_ch1_dry_well", 5, seed);
        const auto offers = d.Offers();
        CHECK(offers.size() == 3 && std::all_of(offers.begin(), offers.end(), [](const BoonDef& b) { return b.rarity == 3; }));
    }
}

void TestShopAndRest(const RunContent& content) {
    Profile p; RunDirector d(content, p);
    PutIn(p, "room_ch1_peddler", 5);
    const auto offers = d.Offers();
    CHECK(offers.size() == 3);
    if (offers.size() != 3) return;
    const int price = offers[0].rarity == 0 ? 30 : offers[0].rarity == 1 ? 55 : 85;
    for (const auto& b : offers) CHECK(d.Price(b) == (b.rarity == 0 ? 30 : b.rarity == 1 ? 55 : 85) && b.description == Boon(content, b.id).description);
    p.run.coins = price - 1;
    CHECK(!d.Take(offers[0].id).ok && p.run.coins == price - 1 && p.run.boons.empty() && d.Offers().size() == 3);
    p.run.coins = price;
    CHECK(d.Take(offers[0].id).ok && p.run.coins == 0 && p.run.boons.size() == 1);
    PutIn(p, "room_ch1_burnt_paddy", 1);
    const auto free = d.Offers();
    CHECK(!free.empty() && d.Price(free[0]) == 0 && d.Take(free[0].id).ok && p.run.coins == 0);
    p.run.active = false;
    CHECK(d.Price(free[0]) == 0);

    // Coins come from fights that were left through a door, exactly once each.
    Profile q; RunDirector e(content, q);
    int expected = 0, shops = 0, affordable = 0, healed = 0;
    for (std::uint64_t seed = 0; seed < 2000; ++seed) {
        e.Begin("ch1", seed);
        expected = 0;
        while (!e.Doors().empty()) {
            const auto doors = e.Doors();
            RoomChoice door = doors[0];
            for (const auto& x : doors) if (x.kind == RoomKind::Shop || x.kind == RoomKind::Rest) door = x;
            for (const auto& r : content.chapters[0].rooms) if (r.id == q.run.roomId) expected += 3 * r.threatBudget;
            q.run.health = 50.0f;
            e.Enter(door.roomId);
            if (q.run.coins != expected) Problem("wrong payout");
            if (door.kind == RoomKind::Rest) { ++healed; CHECK(q.run.health == 80.0f); } else if (q.run.health != 50.0f) Problem("healed outside a rest room");
            if (door.kind == RoomKind::Shop) { ++shops; affordable += q.run.coins >= 30; }
        }
        e.DefeatBoss();
    }
    CHECK(healed > 0 && shops > 0);
    std::printf("shops visited %d, able to buy a common boon %d\n", shops, affordable);
    CHECK(affordable == shops);

    const auto restAt = [&](float health) {
        PutIn(p, "room_ch1_burnt_paddy", 7);
        for (p.run.seed = 0; p.run.seed < 1000; ++p.run.seed) for (const auto& x : d.Doors()) if (x.kind == RoomKind::Rest) { p.run.health = health; d.Enter(x.roomId); return p.run.health; }
        return -1.0f;
    };
    CHECK(restAt(90.0f) == 100.0f && restAt(130.0f) == 130.0f && restAt(1.0f) == 31.0f);
}

void TestReloadCannotRepeatReward(const RunContent& content) {
    Profile p; RunDirector d(content, p); d.Begin("ch1", 11);
    d.Enter(d.Doors()[0].roomId);
    const auto before = Ids(d.Offers());
    Profile q; RunDirector e(content, q);
    CHECK(LoadProfile(SaveProfile(p), q).ok && Ids(e.Offers()) == before && e.Spawns() == d.Spawns());
    CHECK(e.Take(before[0]).ok);
    Profile r; RunDirector f(content, r);
    CHECK(p.flags.empty() && q.flags.empty());   // what belongs to a run is not among the story flags
    CHECK(LoadProfile(SaveProfile(q), r).ok && f.Offers().empty() && !f.Take(before[1]).ok && !f.Doors().empty());
}

void TestApply(const RunContent& content) {
    FighterDef base; base.moves.resize(2); base.moves[0].damage = 20.0f; base.moves[1].postureDamage = 30.0f;
    Profile p; RunDirector d(content, p);
    PutIn(p, "room_ch1_burnt_paddy", 1);
    CHECK(d.ApplyBoons(base).moves[0].damage == 20.0f && d.ApplyBoons(base).maxHealth == 100.0f);
    p.run.boons = {"boon_follow_through", "boon_second_step", "boon_jizo_bib", "boon_gone"};
    const FighterDef a = d.ApplyBoons(base);
    CHECK(a.moves[0].damage == 20.0f && a.dodgeIFrames == 15 && a.maxHealth == 120.0f && std::fabs(a.moves[1].postureDamage - 37.5f) < 1e-4f);

    RunContent own; own.chapters = content.chapters;
    const auto with = [](std::string id, ModStat stat, float add, float mul) { BoonDef b; b.id = std::move(id); b.mods = {{stat, add, mul}}; return b; };
    own.boons = {with("boon_a", ModStat::MaxHealth, 50.0f, 1.0f), with("boon_b", ModStat::MaxHealth, 0.0f, 2.0f), with("boon_c", ModStat::DodgeIFrames, 500.0f, 1.0f), with("boon_d", ModStat::MaxHealth, -900.0f, 1.0f)};
    Profile q; RunDirector e(own, q);
    q.run.boons = {"boon_a", "boon_b"}; const float ab = e.ApplyBoons(base).maxHealth;
    q.run.boons = {"boon_b", "boon_a"}; const float ba = e.ApplyBoons(base).maxHealth;
    CHECK(ab == 300.0f && ba == 300.0f);
    q.run.boons = {"boon_c", "boon_d"};
    CHECK(e.ApplyBoons(base).dodgeIFrames == base.dodgeTicks - base.dodgeIFrameStart && e.ApplyBoons(base).maxHealth == 1.0f);

    PutIn(p, "room_ch1_dry_well", 5); p.run.health = 40.0f;
    CHECK(d.Take("boon_jizo_bib").ok && p.run.health == 60.0f && Boon(content, "boon_jizo_bib").rarity == 3);   // new health arrives filled
}

// How many boons of each school a rank finds in an ordinary room, by the chapter.
std::map<std::string, int> Pool(const RunContent& content, Rank rank, const std::string& chapter) {
    std::map<std::string, int> pool;
    for (const BoonDef& b : content.boons) if (b.rarity < 3 && b.minRank <= rank && (b.fromChapterId.empty() || b.fromChapterId == chapter)) ++pool[b.school];
    return pool;
}

void TestChapter2(const RunContent& first, const RunContent& both) {
    using Count = std::map<std::string, int>;
    CHECK(Pool(both, Rank::Peasant, "ch1") == (Count{{"镰影", 7}, {"竹枪", 6}, {"怨火", 7}}) && Pool(both, Rank::Ashigaru, "ch1") == (Count{{"镰影", 7}, {"竹枪", 9}, {"怨火", 7}}));
    CHECK(Pool(both, Rank::Ashigaru, "ch2") == (Count{{"镰影", 9}, {"竹枪", 10}, {"怨火", 9}}));                // 28 in all
    CHECK(std::count_if(both.boons.begin(), both.boons.end(), [](const BoonDef& b) { return b.rarity == 3; }) == 3 && both.boons.size() == 31);

    // Told again after chapter 2, chapter 1 offers to the last word what it offered before, whatever rank he has.
    int different = 0, rooms = 0;
    for (std::uint64_t seed = 0; seed < 600; ++seed) {
        Profile p, q; p.rank = q.rank = static_cast<Rank>(seed % 3);
        RunDirector old(first, p), now(both, q); old.Begin("ch1", seed); now.Begin("ch1", seed);
        for (Rng choice(seed); !old.Doors().empty(); ++rooms) {
            const auto doors = old.Doors(), same = now.Doors();
            different += doors.size() != same.size();
            for (std::size_t i = 0; i < std::min(doors.size(), same.size()); ++i) different += doors[i].roomId != same[i].roomId || doors[i].rewardPreview != same[i].rewardPreview;
            const std::string room = doors[choice.Below(static_cast<std::uint32_t>(doors.size()))].roomId;
            old.Enter(room); now.Enter(room);
            const auto offers = Ids(old.Offers());
            different += offers != Ids(now.Offers());
            if (!offers.empty() && old.Take(offers[0]).ok) different += !now.Take(offers[0]).ok;
        }
    }
    CHECK(rooms > 600 * 8 && different == 0);

    // Chapter 2 offers every one of them, keeps what is written on its doors, and shows something of the spear at once.
    std::map<std::string, int> offered;
    int bad = 0, themed = 0, kept = 0, spears = 0, started = 0;
    constexpr int kRuns = 1500;
    for (std::uint64_t seed = 0; seed < kRuns; ++seed) {
        Profile p = Ashigaru(); RunDirector d(both, p); CHECK(d.Begin("ch2", seed).ok);
        Rng choice(seed);
        bool spear = false;
        const auto look = [&](const std::vector<BoonDef>& offers) {
            const auto ids = Ids(offers);
            bad += std::set<std::string>(ids.begin(), ids.end()).size() != ids.size();
            for (const BoonDef& b : offers) { ++offered[b.id]; bad += b.minRank > Rank::Ashigaru || Owns(p, b.id); for (const auto& need : b.requires_) bad += !Owns(p, need); if (p.run.depth <= 1) spear |= b.behaviour.compare(0, 6, "brace_") == 0; }
        };
        const auto start = d.StartOffers();
        look(start); bad += start.size() != 3; for (const BoonDef& b : start) bad += b.rarity != 0;
        if (!start.empty()) started += d.TakeStart(start[choice.Below(3)].id).ok;
        while (!d.Doors().empty()) {
            const auto doors = d.Doors(); const RoomChoice door = doors[choice.Below(static_cast<std::uint32_t>(doors.size()))]; d.Enter(door.roomId);
            const auto offers = d.Offers(); look(offers);
            if (door.rewardPreview.find("的恩赐") != std::string::npos) { ++themed; kept += std::any_of(offers.begin(), offers.end(), [&](const BoonDef& b) { return door.rewardPreview.find(b.school) != std::string::npos; }); }
            if (!offers.empty() && door.kind != RoomKind::Shop) d.Take(offers[choice.Below(static_cast<std::uint32_t>(offers.size()))].id);
        }
        spears += spear;
    }
    CHECK(bad == 0 && started == kRuns && spears == kRuns && themed > kRuns && kept == themed);
    for (const BoonDef& b : both.boons) if (b.rarity < 3) { if (!offered[b.id]) std::printf("never offered: %s\n", b.id.c_str()); CHECK(offered[b.id] > 0); }
    std::printf("chapter 2, offered in %d runs:", kRuns); for (const BoonDef& b : both.boons) if (!b.fromChapterId.empty()) std::printf(" %s %d", b.name.c_str(), offered[b.id]); std::printf("\n");

    // A chapter that nobody knows would keep a boon out of the game without a word.
    std::string text = ReadData("run/boons_chapter2.json"); text.replace(text.find("\"ch2\""), 5, "\"ch7\"");
    RunContent none; std::vector<JsonValue> files{Parse(text)};
    for (const char* name : {"boons_ashigaru", "boons_peasant", "chapter1", "chapter2", "doors"}) files.push_back(Parse(ReadData("run/" + std::string(name) + ".json")));
    const Result result = LoadRunContent(files, Catalog2(), none); CHECK(!result.ok && result.error.find("ch7") != std::string::npos);
}
// What the samurai finds, and where. Chapters 1 and 2 are told again as they were, whatever rank he has reached.
void TestChapter3(const RunContent& both, const RunContent& three) {
    std::map<std::string, int> pool, rare;
    for (const BoonDef& b : three.boons) { if (b.rarity < 3) ++pool[b.school]; if (b.school == "月刃") ++rare["月刃" + std::to_string(b.rarity)]; }
    CHECK(pool == (std::map<std::string, int>{{"镰影", 9}, {"竹枪", 10}, {"怨火", 10}, {"月刃", 8}}) && rare == (std::map<std::string, int>{{"月刃0", 3}, {"月刃1", 3}, {"月刃2", 2}}));
    const std::vector<std::string> mound{"boon_thirty_seven", "boon_unplaned_stake"};
    const auto promised = [&](const std::string& id) { return std::find(mound.begin(), mound.end(), id) != mound.end(); };

    int different = 0, choices = 0;
    for (const char* chapter : {"ch1", "ch2"}) for (std::uint64_t seed = 0; seed < 400; ++seed) {
        Profile p = Samurai(), q = Samurai(); p.rank = q.rank = seed % 2 ? Rank::Samurai : Rank::Hatamoto;
        RunDirector old(both, p), now(three, q); different += old.Begin(chapter, seed).ok != now.Begin(chapter, seed).ok || Ids(old.StartOffers()) != Ids(now.StartOffers());
        for (Rng choice(seed); !old.Doors().empty();) {
            const auto doors = old.Doors(), same = now.Doors();
            different += doors.size() != same.size();
            for (std::size_t i = 0; i < std::min(doors.size(), same.size()); ++i) different += doors[i].roomId != same[i].roomId || doors[i].rewardPreview != same[i].rewardPreview;
            const std::string room = doors[choice.Below(static_cast<std::uint32_t>(doors.size()))].roomId;
            old.Enter(room); now.Enter(room);
            const auto offers = Ids(old.Offers()); different += offers != Ids(now.Offers()); ++choices;
            if (!offers.empty() && old.Take(offers[0]).ok) different += !now.Take(offers[0]).ok;
        }
    }
    CHECK(choices > 800 * 8 && different == 0);

    // Chapter 3 offers every one of them in time, shows something of the new school in the first two choices, and never gives away what is under the mound.
    std::map<std::string, int> offered;
    int bad = 0, blades = 0, themed = 0, kept = 0, mounds = 0;
    constexpr int kRuns = 1500;
    for (std::uint64_t seed = 0; seed < kRuns; ++seed) {
        Profile p = Samurai(); p.rank = seed % 3 ? Rank::Samurai : Rank::Hatamoto; if (seed % 2) p.SetFlag("flag_ch3_mound_open");
        RunDirector d(three, p); CHECK(d.Begin("ch3", seed).ok);
        Rng choice(seed);
        bool blade = false;
        const auto look = [&](const std::vector<BoonDef>& offers, bool secret) {
            const auto ids = Ids(offers);
            bad += std::set<std::string>(ids.begin(), ids.end()).size() != ids.size();
            for (const BoonDef& b : offers) { ++offered[b.id]; bad += Owns(p, b.id) || (b.rarity == 3) != secret; for (const auto& need : b.requires_) bad += !Owns(p, need); if (p.run.depth <= 1) blade |= b.school == "月刃"; }
            if (secret) { ++mounds; bad += offers.size() != 3 || !std::any_of(ids.begin(), ids.end(), promised); }
        };
        const auto start = d.StartOffers();
        look(start, false); bad += start.size() != 3; for (const BoonDef& b : start) bad += b.rarity != 0;
        if (!start.empty()) CHECK(d.TakeStart(start[choice.Below(static_cast<std::uint32_t>(start.size()))].id).ok);
        while (!d.Doors().empty()) {
            const auto doors = d.Doors(); RoomChoice door = doors[choice.Below(static_cast<std::uint32_t>(doors.size()))];
            for (const RoomChoice& other : doors) if (other.kind == RoomKind::Hidden) door = other;
            d.Enter(door.roomId);
            const auto offers = d.Offers(); if (!offers.empty()) look(offers, door.kind == RoomKind::Hidden);
            if (door.rewardPreview.find("的恩赐") != std::string::npos) { ++themed; kept += std::any_of(offers.begin(), offers.end(), [&](const BoonDef& b) { return door.rewardPreview.find(b.school) != std::string::npos; }); }
            if (!offers.empty() && door.kind != RoomKind::Shop) d.Take(offers[choice.Below(static_cast<std::uint32_t>(offers.size()))].id);
        }
        if (p.rank == Rank::Samurai) blades += blade; else ++blades;                       // the retainer has a school of his own, which chapter 4 brings
    }
    CHECK(bad == 0 && blades == kRuns && themed > kRuns && kept == themed && mounds > 100);
    for (const BoonDef& b : three.boons) { if (!offered[b.id]) std::printf("never offered in chapter 3: %s\n", b.id.c_str()); CHECK(offered[b.id] > 0); }
    std::printf("chapter 3, offered in %d runs, %d of them with the mound:", kRuns, mounds); for (const BoonDef& b : three.boons) if (b.fromChapterId == "ch3") std::printf(" %s %d", b.name.c_str(), offered[b.id]); std::printf("\n");

    // The mound keeps its promise until both are his, and still gives something after that.
    for (std::uint64_t seed = 0; seed < 300; ++seed) for (std::size_t owned = 0; owned <= 2; ++owned) {
        Profile p = Samurai(); RunDirector d(three, p); PutIn(p, "room_ch3_nameless_mound", 6, seed); p.run.chapterId = "ch3"; p.run.boons.assign(mound.begin(), mound.begin() + static_cast<std::ptrdiff_t>(owned));
        const auto ids = Ids(d.Offers()); CHECK(ids.size() == 3 && std::any_of(ids.begin(), ids.end(), promised) == (owned < 2));
    }
}

// What the hatamoto finds, and where: a school of his own, and one more for two of the old ones. Chapters 1 to 3 are told again to the last word as they were,
// also to somebody of his rank and of the next one.
void TestChapter4(const RunContent& three, const RunContent& four) {
    using Count = std::map<std::string, int>;
    Count pool, rare;
    for (const BoonDef& b : four.boons) { if (b.rarity < 3) ++pool[b.school]; if (b.school == "旗印") ++rare["旗印" + std::to_string(b.rarity)]; }
    CHECK(pool == (Count{{"镰影", 9}, {"竹枪", 11}, {"怨火", 11}, {"月刃", 8}, {"旗印", 6}}) && rare == (Count{{"旗印0", 3}, {"旗印1", 3}}));
    for (std::size_t i = 0; i < four.boons.size(); ++i) CHECK(i < three.boons.size() ? four.boons[i].id == three.boons[i].id : four.boons[i].fromChapterId == "ch4" && four.boons[i].minRank == Rank::Hatamoto);

    int different = 0, choices = 0, mounds = 0;
    for (const char* chapter : {"ch1", "ch2", "ch3"}) for (std::uint64_t seed = 0; seed < 400; ++seed) {
        Profile p = Hatamoto(), q = Hatamoto(); constexpr Rank kRanks[] = {Rank::Hatamoto, Rank::Taisho, Rank::Samurai}; p.rank = q.rank = kRanks[seed % 3]; if (seed % 2) { p.SetFlag("flag_ch3_mound_open"); q.SetFlag("flag_ch3_mound_open"); }
        RunDirector old(three, p), now(four, q); different += !old.Begin(chapter, seed).ok || !now.Begin(chapter, seed).ok;
        const auto told = [&](const std::vector<BoonDef>& a, const std::vector<BoonDef>& b) { different += Ids(a) != Ids(b); for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i) different += a[i].description != b[i].description; };
        const auto start = old.StartOffers(); told(start, now.StartOffers()); if (!start.empty()) different += !old.TakeStart(start[seed % 3].id).ok || !now.TakeStart(start[seed % 3].id).ok;
        for (Rng choice(seed); !old.Doors().empty();) {
            const auto doors = old.Doors(), same = now.Doors();
            different += doors.size() != same.size();
            for (std::size_t i = 0; i < std::min(doors.size(), same.size()); ++i) different += doors[i].roomId != same[i].roomId || doors[i].rewardPreview != same[i].rewardPreview;
            RoomChoice door = doors[choice.Below(static_cast<std::uint32_t>(doors.size()))]; for (const RoomChoice& other : doors) if (other.kind == RoomKind::Hidden) { door = other; ++mounds; }
            old.Enter(door.roomId); now.Enter(door.roomId);
            const auto offers = old.Offers(); told(offers, now.Offers()); ++choices;
            if (!offers.empty() && old.Take(offers[0].id).ok) different += !now.Take(offers[0].id).ok;
        }
        different += p.run.boons != q.run.boons;
    }
    CHECK(choices > 1200 * 8 && mounds > 50 && different == 0);

    // Chapter 4 offers every one of them in time, and something of the banner in the first two choices. A door names one of the five schools and keeps its word.
    std::map<std::string, int> offered, doorsOf;
    int bad = 0, banners = 0, themed = 0, kept = 0;
    constexpr int kRuns = 1500;
    for (std::uint64_t seed = 0; seed < kRuns; ++seed) {
        Profile p = Hatamoto(); RunDirector d(four, p); CHECK(d.Begin("ch4", seed).ok);
        Rng choice(seed);
        bool banner = false;
        const auto look = [&](const std::vector<BoonDef>& offers) {
            const auto ids = Ids(offers);
            bad += std::set<std::string>(ids.begin(), ids.end()).size() != ids.size();
            for (const BoonDef& b : offers) { ++offered[b.id]; bad += Owns(p, b.id) || b.rarity == 3; for (const auto& need : b.requires_) bad += !Owns(p, need); if (p.run.depth <= 1) banner |= b.school == "旗印"; }
        };
        const auto start = d.StartOffers();
        look(start); bad += start.size() != 3; for (const BoonDef& b : start) bad += b.rarity != 0;
        if (!start.empty()) CHECK(d.TakeStart(start[choice.Below(static_cast<std::uint32_t>(start.size()))].id).ok);
        while (!d.Doors().empty()) {
            const auto doors = d.Doors(); const RoomChoice door = doors[choice.Below(static_cast<std::uint32_t>(doors.size()))]; d.Enter(door.roomId);
            const auto offers = d.Offers(); look(offers);
            if (door.rewardPreview.find("的恩赐") != std::string::npos) for (const auto& [school, n] : pool) if (door.rewardPreview.find(school) != std::string::npos) { ++themed; ++doorsOf[school]; kept += std::any_of(offers.begin(), offers.end(), [&, name = school](const BoonDef& b) { return b.school == name; }); }
            if (!offers.empty() && door.kind != RoomKind::Shop) d.Take(offers[choice.Below(static_cast<std::uint32_t>(offers.size()))].id);
        }
        banners += banner;
    }
    CHECK(bad == 0 && banners == kRuns && themed > kRuns && kept == themed && doorsOf.size() == 5);
    for (const BoonDef& b : four.boons) if (b.rarity < 3) { if (!offered[b.id]) std::printf("never offered in chapter 4: %s\n", b.id.c_str()); CHECK(offered[b.id] > 0); }
    std::printf("chapter 4, offered in %d runs:", kRuns); for (const BoonDef& b : four.boons) if (b.fromChapterId == "ch4") std::printf(" %s %d", b.name.c_str(), offered[b.id]);
    std::printf("; doors:"); for (const auto& [school, n] : doorsOf) std::printf(" %s %d", school.c_str(), n); std::printf("\n");
}

void TestChapter5(const RunContent& four, const RunContent& five) {
    using Count = std::map<std::string, int>;
    Count pool, rare;
    for (const BoonDef& b : five.boons) { if (b.rarity < 3) ++pool[b.school]; if (b.school == "军配") ++rare["军配" + std::to_string(b.rarity)]; }
    CHECK(pool == (Count{{"镰影", 9}, {"竹枪", 11}, {"怨火", 11}, {"月刃", 8}, {"旗印", 6}, {"军配", 6}}) && rare == (Count{{"军配0", 2}, {"军配1", 4}}));
    CHECK(five.boons.size() == four.boons.size() + 6);
    for (const char* id : {"boon_long_drum", "boon_spare_men"}) CHECK(Boon(five, id).rarity == 0);        // what is offered at the door of every run: both help whoever gives the order that fits
    for (std::size_t i = 0; i < five.boons.size(); ++i) CHECK(i < four.boons.size() ? five.boons[i].id == four.boons[i].id : five.boons[i].fromChapterId == "ch5" && five.boons[i].minRank == Rank::Taisho);

    // The four chapters before offer what they have always offered, behind the same doors, also to a taisho who plays them again.
    int different = 0, choices = 0, mounds = 0;
    for (const char* chapter : {"ch1", "ch2", "ch3", "ch4"}) for (std::uint64_t seed = 0; seed < 400; ++seed) {
        Profile p = Taisho(), q = Taisho(); if (seed % 3 == 0) p.rank = q.rank = Rank::Hatamoto; if (seed % 2) { p.SetFlag("flag_ch3_mound_open"); q.SetFlag("flag_ch3_mound_open"); }
        RunDirector old(four, p), now(five, q); different += !old.Begin(chapter, seed).ok || !now.Begin(chapter, seed).ok;
        const auto told = [&](const std::vector<BoonDef>& a, const std::vector<BoonDef>& b) { different += Ids(a) != Ids(b); for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i) different += a[i].description != b[i].description; };
        const auto start = old.StartOffers(); told(start, now.StartOffers()); if (!start.empty()) different += !old.TakeStart(start[seed % 3].id).ok || !now.TakeStart(start[seed % 3].id).ok;
        for (Rng choice(seed); !old.Doors().empty();) {
            const auto doors = old.Doors(), same = now.Doors();
            different += doors.size() != same.size();
            for (std::size_t i = 0; i < std::min(doors.size(), same.size()); ++i) different += doors[i].roomId != same[i].roomId || doors[i].rewardPreview != same[i].rewardPreview;
            RoomChoice door = doors[choice.Below(static_cast<std::uint32_t>(doors.size()))]; for (const RoomChoice& other : doors) if (other.kind == RoomKind::Hidden) { door = other; ++mounds; }
            old.Enter(door.roomId); now.Enter(door.roomId);
            const auto offers = old.Offers(); told(offers, now.Offers()); ++choices;
            if (!offers.empty() && old.Take(offers[0].id).ok) different += !now.Take(offers[0].id).ok;
        }
        different += p.run.boons != q.run.boons;
    }
    CHECK(choices > 1600 * 8 && mounds > 50 && different == 0);

    // Chapter 5 offers every one of them in time, and something of the baton in the first two choices. A door names one of the six schools and keeps its word.
    std::map<std::string, int> offered, doorsOf;
    int bad = 0, batons = 0, themed = 0, kept = 0, met = 0, had = 0;
    constexpr int kRuns = 1500;
    for (std::uint64_t seed = 0; seed < kRuns; ++seed) {
        Profile p = Taisho(); RunDirector d(five, p); CHECK(d.Begin("ch5", seed).ok);
        Rng choice(seed);
        bool baton = false, seen = false;
        const auto look = [&](const std::vector<BoonDef>& offers) {
            const auto ids = Ids(offers);
            bad += std::set<std::string>(ids.begin(), ids.end()).size() != ids.size();
            for (const BoonDef& b : offers) { ++offered[b.id]; bad += Owns(p, b.id) || b.rarity == 3; for (const auto& need : b.requires_) bad += !Owns(p, need); seen |= b.school == "军配"; if (p.run.depth <= 1) baton |= b.school == "军配"; }
        };
        const auto start = d.StartOffers();
        look(start); bad += start.size() != 3; for (const BoonDef& b : start) bad += b.rarity != 0;
        if (!start.empty()) CHECK(d.TakeStart(start[choice.Below(static_cast<std::uint32_t>(start.size()))].id).ok);
        while (!d.Doors().empty()) {
            const auto doors = d.Doors(); const RoomChoice door = doors[choice.Below(static_cast<std::uint32_t>(doors.size()))]; d.Enter(door.roomId);
            const auto offers = d.Offers(); look(offers);
            if (door.rewardPreview.find("的恩赐") != std::string::npos) for (const auto& [school, n] : pool) if (door.rewardPreview.find(school) != std::string::npos) { ++themed; ++doorsOf[school]; kept += std::any_of(offers.begin(), offers.end(), [&, name = school](const BoonDef& b) { return b.school == name; }); }
            if (!offers.empty() && door.kind != RoomKind::Shop) d.Take(offers[choice.Below(static_cast<std::uint32_t>(offers.size()))].id);
        }
        batons += baton; met += seen; had += std::any_of(p.run.boons.begin(), p.run.boons.end(), [&](const std::string& id) { return Boon(five, id).school == "军配"; });
    }
    CHECK(bad == 0 && batons == kRuns && themed > kRuns && kept == themed && doorsOf.size() == 6);
    for (const BoonDef& b : five.boons) if (b.rarity < 3) { if (!offered[b.id]) std::printf("never offered in chapter 5: %s\n", b.id.c_str()); CHECK(offered[b.id] > 0); }
    std::printf("chapter 5, offered in %d runs to the last door:", kRuns); for (const BoonDef& b : five.boons) if (b.fromChapterId == "ch5") std::printf(" %s %d", b.name.c_str(), offered[b.id]);
    std::printf("; seen one of the six in %d, taken one in %d of them by whoever takes anything; doors:", met, had); for (const auto& [school, n] : doorsOf) std::printf(" %s %d", school.c_str(), n); std::printf("\n");
}

// 三十七步 says that the way goes on in the next room, so it goes on after a save as well. Whoever has walked for nothing has a save like everybody else's.
void TestPacesAreKept(const RunContent& three) {
    for (const float walked : {0.0f, 12.34f, 37.0f}) {
        Profile p = Samurai(); RunDirector d(three, p); CHECK(d.Begin("ch3", 5).ok); p.run.boons = {"boon_thirty_seven"}; CHECK(d.Enter(d.Doors()[0].roomId).ok); p.run.paces = walked;
        const std::string text = SaveProfile(p); Profile q; q.run.paces = 5.0f;
        CHECK(LoadProfile(text, q).ok && q.run.paces == walked && SaveProfile(q) == text && (text.find("\"paces\"") != std::string::npos) == (walked > 0.0f));
        CHECK(d.Enter(d.Doors()[0].roomId).ok && p.run.paces == walked);                    // the next room
        d.Die("enemy_duelist"); CHECK(d.Begin("ch3", 6).ok && p.run.paces == 0.0f);          // a new run begins at nothing
    }
    {   // the last bytes of a save are the sum of the rest: a value that nobody wrote is refused for what it says, not for the sum
        Profile p = Samurai(); p.run.paces = 12.0f; const std::string text = SaveProfile(p), key = "\"paces\":12";
        const std::size_t at = text.find(key), tail = text.rfind(",\"checksum\""); CHECK(at != std::string::npos && at < tail);
        for (const char* other : {"12", "-1", "\"12\"", "null", "2000000000"}) {
            std::string body = text.substr(0, at) + "\"paces\":" + other + text.substr(at + key.size(), tail - at - key.size());
            std::uint64_t sum = 14695981039346656037ull; for (const char c : body) sum = (sum ^ static_cast<unsigned char>(c)) * 1099511628211ull;
            char digits[17]; std::snprintf(digits, sizeof digits, "%016llx", static_cast<unsigned long long>(sum));
            Profile q; CHECK(LoadProfile(body + ",\"checksum\":\"" + digits + "\"}", q).ok == (std::string(other) == "12"));
        }
    }
    for (const float odd : {-3.0f, std::nanf(""), 1e30f}) { Profile p = Samurai(); p.run.paces = odd; Profile q; CHECK(LoadProfile(SaveProfile(p), q).ok && q.run.paces >= 0.0f); }
}
}  // namespace

int main() {
    const RunContent content = Content();
    if (content.chapters.empty()) return Report("run_boons");
    TestContent(content);
    TestOffers(content);
    TestPoolRunsOut(content);
    TestHiddenReward(content);
    TestShopAndRest(content);
    TestReloadCannotRepeatReward(content);
    TestApply(content);
    TestContent(Both());
    TestChapter2(content, Both());
    TestContent(Three().content);
    TestChapter3(Both(), Three().content);
    TestContent(Four().content);
    TestChapter4(Three().content, Four().content);
    TestChapter5(Four().content, Five().content);
    TestContent(Five().content);
    TestPacesAreKept(Three().content);
    return Report("run_boons");
}
