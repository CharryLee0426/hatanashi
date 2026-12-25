#include "SmokeChecks.h"
#include "Hata/Ai.h"
#include "Hata/Boons.h"
#include "Hata/Narrative.h"
#include <algorithm>

namespace hata::smoke {

namespace {

Profile SampleProfile() {
    Profile p;
    p.rank = Rank::Ashigaru;
    p.deaths = 3;
    p.runs = 4;
    p.flags = {"flag_smoke"};
    p.seenLines = {"line_smoke"};
    p.unlockedChapters = {"ch1", "ch2"};
    Profile::ChapterTime time;
    time.id = "ch1";
    time.activeSeconds = 1234.5;
    time.idleSeconds = 60.25;
    time.hiddenSeconds = 12.0;
    time.attempts = 4;
    time.cleared = true;
    p.times.push_back(time);
    // A run in the middle, as it is when somebody closes the game in a room.
    p.run.active = true;
    p.run.seed = 0xFEDCBA9876543210ull;
    p.run.chapterId = "ch1";
    p.run.roomId = "room_smoke";
    p.run.depth = 4;
    p.run.health = 61.5f;
    p.run.coins = 42;
    p.run.boons = {"boon_smoke"};
    p.run.foundClues = {"clue_smoke"};
    p.run.visitedRooms = {"room_smoke_before", "room_smoke"};
    p.run.rewardTaken = true;
    p.run.activeTicks = 7200;
    p.run.pendingTicks = 0.25;
    p.lastRun.chapterId = "ch1";
    p.lastRun.killedBy = "enemy_smoke";
    p.lastRun.depth = 6;
    return p;
}

}  // namespace

Result CheckData(const std::vector<DataFile>& files) {
    if (files.empty()) return Result::Fail("no JSON files under Content/Data");
    std::vector<JsonValue> run;
    RunCatalog catalog;
    std::vector<LineDef> lines;
    std::vector<ChapterStory> stories;
    std::vector<EnemyDef> known;
    std::vector<std::pair<std::string, JsonValue>> later;                 // whoever learns something can stand in a file that comes after this one
    for (const DataFile& file : files) {
        JsonValue json;
        Result r = ParseJson(file.text, json);
        if (r.ok && file.path.rfind("narrative/", 0) == 0) r = LoadLines(json, lines);
        if (r.ok && file.path.rfind("narrative/", 0) == 0) r = LoadChapterStory(json, stories);
        if (!r.ok) return Result::Fail(file.path + ": " + r.error);
        if (file.path.rfind("enemies/", 0) == 0) {
            const JsonValue* enemies = json.Find("enemies");
            if (!enemies) return Result::Fail(file.path + ": no enemies");
            for (const JsonValue& item : enemies->array) {
                EnemyDef enemy;
                r = LoadEnemy(item, enemy);
                if (!r.ok) return Result::Fail(file.path + ": " + r.error);
                catalog.Add(enemy);
                known.push_back(std::move(enemy));
            }
            if (const JsonValue* more = json.Find("later")) for (const JsonValue& item : more->array) later.emplace_back(file.path, item);
        }
        if (file.path.rfind("bosses/", 0) == 0) {
            const JsonValue* bosses = json.Find("bosses");
            if (!bosses) return Result::Fail(file.path + ": no bosses");
            for (const JsonValue& item : bosses->array) {
                BossDef boss;
                r = LoadBoss(item, boss);
                if (!r.ok) return Result::Fail(file.path + ": " + r.error);
            }
        }
        if (file.path == "combat/player_moves.json") {
            FighterDef player;
            std::vector<KitDef> kits;
            r = LoadFighter(json, OwnMembers{{"kits"}, {}}, player);
            if (r.ok) r = LoadKits(json, player, kits);
            if (!r.ok) return Result::Fail(file.path + ": " + r.error);
        }
        if (file.path.rfind("combat/props", 0) == 0) {
            std::vector<PropDef> props;
            r = LoadProps(json, props);
            if (!r.ok) return Result::Fail(file.path + ": " + r.error);
        }
        if (file.path.rfind("run/", 0) == 0) run.push_back(std::move(json));
    }
    for (const auto& [path, item] : later) {
        const std::string id = item.Str("id", "");
        const auto before = std::find_if(known.begin(), known.end(), [&id](const EnemyDef& enemy) { return enemy.fighter.id == id; });
        LaterEnemy enemy;
        const Result r = before == known.end() ? Result::Fail("later: nobody is called '" + id + "'") : LoadLaterEnemy(item, *before, enemy);
        if (!r.ok) return Result::Fail(path + ": " + r.error);
    }
    catalog.behaviours = ImplementedBehaviours();
    RunContent content;
    Result r = LoadRunContent(run, catalog, content);
    if (!r.ok) return Result::Fail("run data: " + r.error);
    if (content.chapters.empty()) return Result::Fail("run data has no chapters");
    if (lines.empty()) return Result::Fail("narrative data has no lines");
    return {};
}

std::string SampleSave() { return SaveProfile(SampleProfile()); }

Result CheckReloadedSave(std::string_view reloaded) {
    const std::string expected = SampleSave();
    Profile loaded;
    Result r = LoadProfile(reloaded, loaded);
    if (!r.ok) return Result::Fail("reloaded save: " + r.error);
    if (loaded.deaths != 3 || loaded.rank != Rank::Ashigaru || !loaded.HasFlag("flag_smoke") || loaded.run.seed != 0xFEDCBA9876543210ull || loaded.run.roomId != "room_smoke" || SaveProfile(loaded) != expected) {
        return Result::Fail("the reloaded save differs from the one written");
    }
    std::string damaged(reloaded);
    const std::size_t at = damaged.find("flag_smoke");
    if (at == std::string::npos) return Result::Fail("the save does not contain its story flags");
    damaged[at + 5] = 'S';
    if (LoadProfile(damaged, loaded).ok) return Result::Fail("a damaged save was accepted");
    return {};
}

}  // namespace hata::smoke
