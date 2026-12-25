// What the names of ARCHITECTURE.md 12.1 promise to whoever fills them: that it can be done with the rules as they are. The beat of the twins, the
// turn that an ambusher has for himself and his jump backwards, places to hide, a shelf that a blade cuts to pieces, what the mound always offers,
// two bodies that share a bar, and a line that brings a sound.
#include "Room.h"
#include "Chapter3.h"
#include "../../Source/HataCore/Private/AiShared.h"
#include <initializer_list>
using namespace room;

namespace {

Command Order(CommandKind kind, Vec2 direction, const std::string& move = {}) { Command c; c.kind = kind; c.direction = direction; c.moveId = move; return c; }
JsonValue& Inside(JsonValue& json, const std::string& key) { for (auto& [name, value] : json.object) if (name == key) return value; return json.object.emplace_back(key, JsonValue{}).second; }
void Refuses(const Result& r, const std::string& words) {
    const bool good = !r.ok && r.error.find(words) != std::string::npos;
    CHECK(good);
    if (!good) std::printf("  expected '%s', got '%s'\n", words.c_str(), r.ok ? "accepted" : r.error.c_str());
}
FighterDef Rock() { FighterDef hero = HeroOf(Rank::Samurai, 100000.0f); hero.maxPosture = 100000.0f; hero.parryWindow = 0; return hero; }

// ---- The beat (DESIGN.md 4.2) --------------------------------------------------------------------------------------------------------------

struct Stroke { int body; Tick lands; const char* move; };
// Submits every blow on the tick that the documents name, now + 1 + startup, and cuts his recovery short before it. Says on which ticks they fell,
// counted from the first. `near`: the hero stands in their way, so every blow freezes whoever strikes.
std::vector<Tick> Played(const std::vector<Stroke>& score, bool near) {
    const BossDef& def = Three().twins;
    CombatWorld world;
    const FighterId me = world.Add(Rock(), Team::Player, near ? Vec2{1.2f, 0.0f} : Vec2{-30.0f, 0.0f}, {-1, 0});
    const std::vector<FighterId> ids = AddBoss(world, def, {}, {1, 0});
    constexpr Tick kFirst = 60;
    std::vector<Tick> fell;
    std::vector<int> swings(2, -1);
    for (Tick tick = 0; tick < kFirst + 200; ++tick) {
        for (const Stroke& stroke : score) {
            const FighterId id = ids[static_cast<std::size_t>(stroke.body)];
            const MoveDef& move = def.fighter.moves[static_cast<std::size_t>(combat_detail::FindMove(def.fighter, stroke.move))];
            if (world.Now() + 1 + move.startup != kFirst + stroke.lands) continue;
            if (world.Find(id)->phase == Phase::Recovery) ai_detail::EndSwing(world, id);
            world.Submit(id, Order(CommandKind::Attack, world.Find(me)->position - world.Find(id)->position, stroke.move));
        }
        world.Step(false);
        for (std::size_t i = 0; i < 2; ++i) {
            const Fighter& f = *world.Find(ids[i]);
            if (f.phase != Phase::Active || f.action.swing == swings[i]) continue;
            swings[i] = f.action.swing;
            fell.push_back(world.Now() - kFirst);
        }
    }
    return fell;
}
void TheBeat() {
    const char *cut = "move_twin_cut", *second = "move_twin_cut_2";
    for (const bool near : {false, true}) {
        CHECK((Played({{0, 0, cut}, {1, 45, cut}, {0, 90, cut}}, near) == std::vector<Tick>{0, 45, 90}));                        // the first phase, and the other way round
        CHECK((Played({{0, 0, cut}, {1, 45, cut}, {0, 75, cut}, {1, 135, cut}}, near) == std::vector<Tick>{0, 45, 75, 135}));   // the second
        CHECK((Played({{0, 0, cut}, {0, 55, cut}, {0, 90, second}}, near) == std::vector<Tick>{0, 55, 90}));                    // the third, once he fills the beat himself
        CHECK(Played({{0, 0, cut}, {0, 55, cut}, {0, 90, cut}}, near).size() == 2);                                             // for which the long one comes too late
    }
    const FighterDef& body = Three().twins.fighter;
    const MoveDef &first = body.moves[static_cast<std::size_t>(combat_detail::FindMove(body, cut))], &short_ = body.moves[static_cast<std::size_t>(combat_detail::FindMove(body, second))];
    CHECK(first.next.empty() && first.cancelFrom == 0 && short_.startup < first.startup && short_.range == first.range && short_.damage == first.damage && short_.postureDamage == first.postureDamage && short_.unbroken);
    // Without it the brain of the last phase would have nothing to strike with, so the data are refused.
    JsonValue bosses = Placeholder3("bosses/chapter3.json");
    JsonValue& twins = Inside(bosses, "bosses").array.at(0);
    auto& moves = Inside(twins, "moves").array;
    std::erase_if(moves, [&](const JsonValue& move) { return move.Str("id", "") == second; });
    for (JsonValue& phase : Inside(twins, "phases").array) std::erase_if(Inside(phase, "moves").array, [&](const JsonValue& id) { return id.string == second; });
    BossDef out;
    Refuses(LoadBoss(twins, out), second);
}

void SharedBar() {
    CombatWorld world;
    const FighterId me = world.Add(Rock(), Team::Player, {-6, 0}, {1, 0}), swarmer = world.Add(Enemy(kSwarmer).fighter, Team::Enemy, {6, 0}, {-1, 0});
    const std::vector<FighterId> two = AddBoss(world, Three().twins, {}, {1, 0}), one = AddBoss(world, Data().gonzo, {3, 0}, {1, 0});
    const Fighter &saku = *world.Find(two[0]), &nozomi = *world.Find(two[1]);
    CHECK(ShareABar(saku, nozomi) && ShareABar(nozomi, saku) && !ShareABar(saku, saku) && saku.sharesWith == two[0] && nozomi.sharesWith == two[0]);
    for (const FighterId id : {me, swarmer, one[0]}) CHECK(world.Find(id)->sharesWith == kNoFighter && !ShareABar(*world.Find(id), saku) && !ShareABar(saku, *world.Find(id)));
    CHECK(!ShareABar(*world.Find(me), *world.Find(swarmer)));                          // two who share with nobody do not share with each other
}

// ---- Whose turn it is ------------------------------------------------------------------------------------------------------------------------

void HisOwnTurn() {
    const std::vector<Blow> none;
    AttackTokens tokens(2);
    CHECK(tokens.TryAcquire(1, 0, 100, none, TurnKind::Common) && tokens.TryAcquire(2, 0, 100, none, TurnKind::Common) && !tokens.TryAcquire(3, 0, 100, none, TurnKind::Common));
    CHECK(tokens.TryAcquire(10, 0, 100, none, TurnKind::Ambusher) && tokens.InUse() == 3);                 // two are at it already, and he comes all the same
    CHECK(!tokens.TryAcquire(11, 0, 100, none, TurnKind::Ambusher) && tokens.TryAcquire(10, 5, 100, none, TurnKind::Ambusher) && tokens.InUse() == 3);     // but only one like him
    CHECK(!tokens.TryAcquire(3, 5, 100));                                                                 // and he does not make room for anybody
    tokens.Release(1);
    CHECK(tokens.TryAcquire(3, 5, 100) && !tokens.TryAcquire(4, 5, 100));                                 // nor does he take it from anybody
    tokens.Release(10);
    CHECK(!tokens.TryAcquire(4, 6, 100) && tokens.TryAcquire(11, 6, 100, none, TurnKind::Ambusher));

    AttackTokens four(4);                                                                                 // a banner, a drum, a risk: four are the most in any case
    for (FighterId id = 1; id <= 3; ++id) CHECK(four.TryAcquire(id, 0, 100));
    CHECK(four.TryAcquire(10, 0, 100, none, TurnKind::Ambusher) && !four.TryAcquire(4, 0, 100) && four.InUse() == AttackTokens::kMostAttackers);
    four.Release(10);
    CHECK(four.TryAcquire(4, 1, 100) && !four.TryAcquire(10, 1, 100, none, TurnKind::Ambusher));
    AttackTokens calm(1);
    CHECK(calm.TryAcquire(1, 0, 100) && calm.TryAcquire(10, 0, 100, none, TurnKind::Ambusher) && !calm.TryAcquire(20, 0, 100, none, TurnKind::Grappler));
    AttackTokens hooks(3);                                                                                // a catcher takes one of the places, and is still the only one of his kind
    CHECK(hooks.TryAcquire(20, 0, 100, none, TurnKind::Grappler) && !hooks.TryAcquire(21, 0, 100, none, TurnKind::Grappler) && hooks.TryAcquire(10, 0, 100, none, TurnKind::Ambusher) && hooks.TryAcquire(1, 0, 100) && hooks.TryAcquire(2, 0, 100));
    // Blows that cannot be answered together are kept apart from his as well.
    AttackTokens apart(2);
    CHECK(apart.TryAcquire(1, 0, 100, {{Telegraph::Undodgeable, 40, 44}}, TurnKind::Common) && !apart.TryAcquire(10, 0, 100, {{Telegraph::Unparryable, 60, 62}}, TurnKind::Ambusher) && !apart.Holds(10));
    // He is in the air and cannot be stopped: he keeps his own turn and not one of the others.
    AttackTokens swinging(2);
    swinging.Keep(10, 0, 30, {{Telegraph::Normal, 20, 24}}, TurnKind::Ambusher);
    CHECK(swinging.Holds(10) && swinging.TryAcquire(1, 1, 50) && swinging.TryAcquire(2, 1, 50) && !swinging.TryAcquire(3, 1, 50));

    // What the brains use tells them apart by itself.
    CombatWorld world;
    Rng rng(3);
    AttackTokens turns(2);
    const FighterId me = world.Add(Rock(), Team::Player, {}, {1, 0});
    const EnemyDef &duelist = Enemy3("enemy_duelist"), &ambusher = Enemy3("enemy_ambusher");
    std::vector<BrainMemory> minds(5);
    std::vector<FighterId> ids;
    for (int i = 0; i < 5; ++i) ids.push_back(world.Add((i < 3 ? duelist : ambusher).fighter, Team::Enemy, {2.0f + static_cast<float>(i), static_cast<float>(i)}, {-1, 0}));
    const auto asks = [&](std::size_t i, bool holds = false) {
        const EnemyDef& def = i < 3 ? duelist : ambusher;
        ai_detail::Mind m = ai_detail::Attend(def, minds[i], world, ids[i], me, turns, rng);
        minds[i].step = 1;                                                                                // or the next Attend gives it back
        return holds ? ai_detail::HoldTurn(m) : ai_detail::TakeTurn(m, def.fighter.moves[0]);
    };
    CHECK(asks(0) && asks(1) && !asks(2) && asks(3) && !asks(4) && turns.InUse() == 3);                    // he leaps while two swordsmen are at it, and only one of him
    CHECK(asks(3, true) && !asks(4, true) && !asks(2, true));
    turns.Release(ids[3]);
    CHECK(asks(4, true) && !asks(3, true) && !asks(2));
}

// ---- The man who hides -----------------------------------------------------------------------------------------------------------------------

void JumpsBack() {
    const EnemyDef& def = Enemy3("enemy_ambusher");
    const MoveDef& vanish = def.fighter.moves[static_cast<std::size_t>(combat_detail::FindMove(def.fighter, "move_ambusher_vanish"))];
    CHECK(vanish.lunge == -5.0f && vanish.active >= 5);                                                    // no faster than his leap: he is seen to go
    CombatWorld world;
    world.Add(Rock(), Team::Player, {}, {1, 0});
    const FighterId man = world.Add(def.fighter, Team::Enemy, {2, 0}, {-1, 0});
    world.Submit(man, Order(CommandKind::Attack, {-1, 0}, vanish.id));
    float farthest = 0.0f;
    for (Tick tick = 0; tick < 60; ++tick) {
        const float before = world.Find(man)->position.x;
        world.Step(true);
        farthest = std::max(farthest, world.Find(man)->position.x - before);
        CHECK(world.Events().empty());
    }
    const Fighter& after = *world.Find(man);
    CHECK(std::fabs(after.position.x - 7.0f) < 0.01f && std::fabs(after.position.y) < 0.01f && after.facing.x < -0.99f && after.phase == Phase::Idle && farthest < 1.01f);

    const auto load = [](const std::string& key, double value, double lunge) {
        JsonValue enemies = Placeholder3("enemies/chapter3.json");
        for (JsonValue& one : Inside(enemies, "enemies").array) if (one.Str("id", "") == "enemy_ambusher") for (JsonValue& move : Inside(one, "moves").array) if (move.Str("id", "") == "move_ambusher_vanish") {
            JsonValue number; number.kind = JsonValue::Kind::Number;
            number.number = lunge; Inside(move, "lunge") = number;
            if (!key.empty()) { number.number = value; Inside(move, key) = number; }
            EnemyDef out;
            return LoadEnemy(one, out);
        }
        return Result::Fail("no such move");
    };
    CHECK(load("", 0, -6).ok && load("", 0, 0).ok && load("", 0, 3).ok);
    Refuses(load("", 0, -6.5), "lunge: must be a number from -6");
    for (const char* key : {"damage", "postureDamage", "hold", "slow", "push"}) Refuses(load(key, 1, -5), "lunge: may be below 0 only in a move that does nothing to anybody");       // nobody can read a blow that goes away from him
}

PropDef Shelf(Vec2 at, const std::string& tag = "shelf") {
    static const std::vector<PropDef> known = [] { std::vector<PropDef> list; Good(LoadProps(Parse(ReadData("combat/props_chapter3.json")), list)); return list; }();
    PropDef def = *std::find_if(known.begin(), known.end(), [](const PropDef& one) { return one.tag == "shelf"; });
    def.at = at;
    def.tag = tag;
    return def;
}

void PlacesToHide() {
    CombatWorld world;
    CHECK(ai_detail::HidingPlaces(world).empty());
    world.SetPoints({{"hide", 1, {4, 4}, {1, 0}, 0.9f}, {"hide_shelf", 0, {0, 0}, {0, 1}, 0.9f}, {"stake", 0, {1, 1}, {1, 0}, 0.2f}, {"hide_shelf", 1, {8, 0}, {1, 0}, 0.9f}});
    const auto names = [&] { std::string out; for (const PointDef& p : ai_detail::HidingPlaces(world)) out += p.id + std::to_string(p.order) + " "; return out; };
    CHECK(names() == "hide1 ");                                                                            // grass, cloth and eaves need nothing beside them
    const PropId first = world.AddProp(Shelf({0.6f, 0.7f}));
    CHECK(names() == "hide1 hide_shelf0 ");
    world.AddProp(Shelf({8.0f, 0.8f}, "bamboo"));                                                          // something else stands there
    const PropId far = world.AddProp(Shelf({8.0f, 1.2f}));                                                 // too far away to be behind it
    CHECK(names() == "hide1 hide_shelf0 ");
    world.RemoveProp(far);
    world.AddProp(Shelf({8.0f, 0.9f}));
    CHECK(names() == "hide1 hide_shelf0 hide_shelf1 ");
    // Somebody cuts it to pieces: from the next step on there is no place there.
    const FighterId me = world.Add(HeroOf(Rank::Samurai), Team::Player, {-0.8f, 0.7f}, {1, 0});
    int blows = 0;
    while (world.FindProp(first) && blows < 9) { ++blows; world.Submit(me, Order(CommandKind::Attack, {1, 0}, "move_player_katana_heavy")); for (int i = 0; i < 90; ++i) world.Step(false); }
    CHECK(blows == 2 && names() == "hide1 hide_shelf1 ");
}

// ---- The shelf -------------------------------------------------------------------------------------------------------------------------------

void ShelfUnderBlades() {
    CHECK(Shelf({}).kind == PropKind::Cover && Shelf({}).hits == 3 && Shelf({}).posture == 90.0f);
    const auto cut = [](const FighterDef& who, Team team, const std::string& move, PropDef what, int times, int balls = 0) {
        struct Out { bool stands; float worn; int hits, told; } out{};
        CombatWorld world;
        what.at = {1.3f, 0};
        const FighterId one = world.Add(who, team, {}, {1, 0});
        const PropId id = world.AddProp(what);
        for (int i = 0; i < times; ++i) { world.Submit(one, Order(CommandKind::Attack, {1, 0}, move)); for (int tick = 0; tick < 200; ++tick) { world.Step(false); for (const WorldEvent& e : world.WorldEvents()) out.told += e.thing == id; } }
        const FighterId archer = world.Add(Enemy(kArcher).fighter, Team::Enemy, {9, 0}, {-1, 0});
        for (int i = 0; i < balls; ++i) { world.Submit(archer, Order(CommandKind::Attack, {-1, 0}, Enemy(kArcher).fighter.moves[0].id)); for (int tick = 0; tick < 240; ++tick) world.Step(false); }
        const Prop* prop = world.FindProp(id);
        out.stands = prop != nullptr;
        if (prop) { out.worn = prop->worn; out.hits = prop->hitsLeft; }
        return out;
    };
    FighterDef hero = HeroOf(Rank::Samurai);
    hero.maxStamina = 100000.0f;
    const std::string heavy = "move_player_katana_heavy", light = "move_player_katana_1";
    CHECK(cut(hero, Team::Player, heavy, Shelf({}), 1).stands && cut(hero, Team::Player, heavy, Shelf({}), 1).worn == 48.0f && cut(hero, Team::Player, heavy, Shelf({}), 1).hits == 3 && !cut(hero, Team::Player, heavy, Shelf({}), 2).stands);
    CHECK(cut(hero, Team::Player, light, Shelf({}), 7).stands && !cut(hero, Team::Player, light, Shelf({}), 8).stands);
    CHECK(cut(hero, Team::Player, light, Shelf({}), 1).told == 1);                                         // one PropHit for one blow: it is heard and seen
    for (const char* who : {"enemy_duelist", "enemy_ambusher", "enemy_grappler"}) for (const MoveDef& move : Enemy3(who).fighter.moves) if (move.projectileSpeed <= 0.0f && move.lunge == 0.0f) {
        const auto after = cut(Enemy3(who).fighter, Team::Enemy, move.id, Shelf({}), 4);
        CHECK(after.stands && after.worn == 0.0f && after.hits == 3);                                      // his own hiding place he leaves alone
    }
    // Shots count for themselves: three arrows, whatever the blade has done, and one that is left keeps it standing.
    CHECK(cut(hero, Team::Player, heavy, Shelf({}), 1, 2).stands && cut(hero, Team::Player, heavy, Shelf({}), 1, 2).hits == 1 && cut(hero, Team::Player, heavy, Shelf({}), 1, 2).worn == 48.0f && !cut(hero, Team::Player, heavy, Shelf({}), 1, 3).stands);
    // A bundle of bamboo has no posture: chapter 2 stays as it is, and no blade harms it.
    PropDef bamboo = Shelf({}, "bamboo");
    bamboo.posture = 0.0f;
    const auto bundle = cut(hero, Team::Player, heavy, bamboo, 6);
    CHECK(bundle.stands && bundle.hits == 3 && bundle.worn == 0.0f && bundle.told == 0 && !cut(hero, Team::Player, heavy, bamboo, 1, 3).stands);
    // A cannon counts its `breaks` and not its posture damage; what only posture wears down stands against any number of shots.
    FighterDef cannon = hero;
    cannon.moves[static_cast<std::size_t>(combat_detail::FindMove(cannon, heavy))].breaks = 1;
    const auto shot = cut(cannon, Team::Player, heavy, Shelf({}), 2);
    CHECK(shot.stands && shot.hits == 1 && shot.worn == 0.0f);
    PropDef thick = Shelf({});
    thick.hits = 0;
    CHECK(cut(hero, Team::Player, heavy, thick, 1, 5).stands && !cut(hero, Team::Player, heavy, thick, 2).stands);
}

// ---- What the mound always offers (DESIGN.md 6) ----------------------------------------------------------------------------------------------

constexpr const char* kOfTheMound[] = {"boon_thirty_seven", "boon_unplaned_stake"};
// The run with the boons of the samurai, or with just these two as long as their file is not there.
Result LoadWithBoons(const JsonValue& third, RunContent& out, const std::string& boons = {}) {
    RunCatalog catalog = Three().catalog;
    std::vector<JsonValue> files;
    for (const char* name : {"boons_ashigaru", "boons_chapter2", "boons_peasant", "chapter1", "chapter2", "doors"}) files.push_back(Parse(ReadData("run/" + std::string(name) + ".json")));
    if (Real3("run/boons_samurai.json") && boons.empty()) files.push_back(Parse(ReadData("run/boons_samurai.json")));
    else {
        for (const char* behaviour : {"steps_ward", "first_break_stamina"}) if (std::find(catalog.behaviours.begin(), catalog.behaviours.end(), behaviour) == catalog.behaviours.end()) catalog.behaviours.push_back(behaviour);
        files.push_back(Parse(!boons.empty() ? boons : R"({"boons":[
            {"id":"boon_thirty_seven","name":"三十七步","school":"地藏","rarity":3,"minRank":"samurai","fromChapterId":"ch3","description":"走满 37 米","behaviour":"steps_ward"},
            {"id":"boon_unplaned_stake","name":"未刨之桩","school":"地藏","rarity":3,"minRank":"samurai","fromChapterId":"ch3","description":"失去 40 气力","behaviour":"first_break_stamina"}]})"));
    }
    files.push_back(third);
    return LoadRunContent(files, catalog, out);
}
JsonValue& RoomOf(JsonValue& run, const std::string& id) { for (JsonValue& chapter : Inside(run, "chapters").array) for (JsonValue& room : Inside(chapter, "rooms").array) if (room.Str("id", "") == id) return room; std::abort(); }
JsonValue Words(std::initializer_list<const char*> words) { std::string text; for (const char* word : words) text += (text.empty() ? "\"" : ",\"") + std::string(word) + "\""; return Parse("[" + text + "]"); }

void MoundKeepsItsPromise() {
    const JsonValue third = Placeholder3("run/chapter3.json");
    RunContent content, without;
    CHECK(LoadWithBoons(third, content).ok);
    JsonValue silent = third;
    std::erase_if(RoomOf(silent, "room_ch3_nameless_mound").object, [](const auto& member) { return member.first == "offersOneOf"; });
    CHECK(LoadWithBoons(silent, without).ok);
    const auto offers = [](const RunContent& from, const char* room, std::uint64_t seed, std::vector<std::string> owned) {
        Profile profile = Samurai();
        profile.run.active = true;
        profile.run.seed = seed;
        profile.run.chapterId = "ch3";
        profile.run.roomId = room;
        profile.run.depth = 5;
        profile.run.boons = std::move(owned);
        std::vector<std::string> ids;
        for (const BoonDef& b : RunDirector(from, profile).Offers()) ids.push_back(b.id);
        return ids;
    };
    const auto of = [](const std::vector<std::string>& ids) { return std::count_if(ids.begin(), ids.end(), [](const std::string& id) { return id == kOfTheMound[0] || id == kOfTheMound[1]; }); };
    const auto has = [](const std::vector<std::string>& ids, const char* id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
    int first = 0, second = 0, both = 0, missed = 0;
    for (std::uint64_t seed = 1; seed <= 400; ++seed) {
        const auto ids = offers(content, "room_ch3_nameless_mound", seed, {});
        CHECK(ids.size() == 3 && of(ids) >= 1 && std::set<std::string>(ids.begin(), ids.end()).size() == 3 && ids == offers(content, "room_ch3_nameless_mound", seed, {}));
        first += has(ids, kOfTheMound[0]); second += has(ids, kOfTheMound[1]); both += of(ids) == 2;
        missed += of(offers(without, "room_ch3_nameless_mound", seed, {})) == 0;
        CHECK(has(offers(content, "room_ch3_nameless_mound", seed, {kOfTheMound[0]}), kOfTheMound[1]) && has(offers(content, "room_ch3_nameless_mound", seed, {kOfTheMound[1]}), kOfTheMound[0]));
        const auto rest = offers(content, "room_ch3_nameless_mound", seed, {kOfTheMound[0], kOfTheMound[1]});         // he has them both: whatever is left
        CHECK(!rest.empty() && of(rest) == 0);
        CHECK(offers(content, "room_ch3_old_field", seed, {}) == offers(without, "room_ch3_old_field", seed, {}));    // nothing else has moved
    }
    CHECK(first > 200 && second > 200 && both > 60 && missed > 10);                                       // either of them, and without the promise there are choices with neither

    // What a mistake in the data is answered with.
    const auto refuses = [&](const char* room, const JsonValue& list, const std::string& words, const std::string& boons = {}) { JsonValue run = third; Inside(RoomOf(run, room), "offersOneOf") = list; RunContent out; Refuses(LoadWithBoons(run, out, boons), words); };
    refuses("room_ch3_nameless_mound", Words({"boon_nobody_knows"}), "offersOneOf: there is no boon_nobody_knows");
    refuses("room_ch3_nameless_mound", Words({"clue_ch3_red_thread"}), "offersOneOf must name boons");
    refuses("room_ch3_nameless_mound", Parse("3"), "offersOneOf must be a list");
    refuses("room_ch3_tea_hut", Words({"boon_thirty_seven"}), "offersOneOf means nothing in a room without a choice");
    refuses("room_ch3_old_field", Words({"boon_thirty_seven"}), "offersOneOf: only a hidden room has boon_thirty_seven");
    // The chapter may be there before its boons: until the first of them comes, none is missed.
    RunContent early;
    CHECK(LoadWithBoons(third, early, R"({"boons":[]})").ok && RoomIn(early, 2, "room_ch3_nameless_mound").offersOneOf.size() == 2 && offers(early, "room_ch3_nameless_mound", 1, {}).size() == 3);
}

void LinesWithASound() {
    std::vector<LineDef> lines;
    CHECK(LoadLines(Parse(R"({"lines":[{"id":"line_a","speaker":"左吉","text":"外头在敲钟。","scene":"room","sound":"BellFar"},{"id":"line_b","speaker":"左吉","text":"走。","scene":"room"}]})"), lines).ok);
    CHECK(lines.size() == 2 && lines[0].sound == "BellFar" && lines[1].sound.empty());
    for (const char* wrong : {"\"\"", "3", "[\"BellFar\"]"}) Refuses(LoadLines(Parse(R"({"lines":[{"id":"line_a","speaker":"左吉","text":"走。","scene":"room","sound":)" + std::string(wrong) + "}]}"), lines), "'sound' has the wrong type or value");
}

}  // namespace

int main() {
    TheBeat();
    SharedBar();
    HisOwnTurn();
    JumpsBack();
    PlacesToHide();
    ShelfUnderBlades();
    MoundKeepsItsPromise();
    LinesWithASound();
    return Report("ch3_names");
}
