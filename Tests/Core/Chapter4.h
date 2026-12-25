#pragma once
// Chapters 1 to 4 together, as the game loads them. Every file of chapter 4 that is not in Content/Data yet comes from the placeholders in Tests/Data/chapter4; as
// soon as the real one is there, that one counts, so a test that begins here goes on working when a package is merged. The three allies are real already.
#include "Chapter3.h"

namespace shipped {

inline JsonValue Placeholder4(const std::string& file) {
    if (Real3(file)) return Parse(ReadData(file));
    std::ifstream in(std::string(HATA_TEST_DATA_DIR) + "/chapter4/" + file, std::ios::binary);
    CHECK(in.good());
    std::ostringstream text;
    text << in.rdbuf();
    return Parse(text.str());
}

struct Fourth {
    std::vector<EnemyDef> enemies;           // the two new ones, and the three who fight for him
    BossDef higaki;
    RunCatalog catalog;                      // everybody of chapters 1 to 4
    RunContent content;
    std::vector<LineDef> lines;              // of chapter 4 only
    std::vector<ChapterStory> stories;
};
// The run data of the game with `fourth` in place of run/chapter4.json. The boons of the hatamoto name chapter 4, so they never come without it.
inline Result LoadFour(const RunCatalog& catalog, const JsonValue& fourth, RunContent& out) {
    std::vector<JsonValue> files;
    for (const char* name : {"boons_ashigaru", "boons_chapter2", "boons_hatamoto", "boons_peasant", "boons_samurai", "chapter1", "chapter2", "doors"}) {
        const std::string file = "run/" + std::string(name) + ".json";
        if ((std::string_view(name) != "boons_samurai" && std::string_view(name) != "boons_hatamoto") || Real3(file)) files.push_back(Parse(ReadData(file)));
    }
    files.push_back(Placeholder3("run/chapter3.json"));
    files.push_back(fourth);
    return LoadRunContent(files, catalog, out);
}
inline const Fourth& Four() {
    static const Fourth all = [] {
        Fourth f;
        f.catalog = Three().catalog;
        const JsonValue enemies = Placeholder4("enemies/chapter4.json"), allies = Parse(ReadData("enemies/allies.json")), bosses = Placeholder4("bosses/chapter4.json"), lines = Placeholder4("narrative/chapter4.json");
        for (const JsonValue* file : {&enemies, &allies}) for (const JsonValue& one : file->Find("enemies")->array) { EnemyDef def; Good(LoadEnemy(one, def)); f.catalog.Add(def); f.enemies.push_back(std::move(def)); }
        Good(LoadBoss(bosses.Find("bosses")->array.at(0), f.higaki));
        Good(LoadFour(f.catalog, Placeholder4("run/chapter4.json"), f.content));
        Good(LoadLines(lines, f.lines));
        Good(LoadChapterStory(lines, f.stories));
        return f;
    }();
    return all;
}
inline bool IsNew4(std::string_view id) { return std::any_of(Four().enemies.begin(), Four().enemies.end(), [&](const EnemyDef& def) { return def.fighter.id == id; }); }
inline const EnemyDef& Enemy4(std::string_view id) {
    for (const EnemyDef& def : Four().enemies) if (def.fighter.id == id) return def;
    std::printf("  no enemy or ally %s in chapter 4\n", std::string(id).c_str()); std::abort();
}
inline const RoomDef& RoomOf4(const std::string& id) { return RoomIn(Four().content, 3, id); }

// Somebody who has just cleared chapter 3, and met everybody there.
inline Profile Hatamoto() {
    Profile profile = Samurai();
    profile.rank = Rank::Hatamoto;
    profile.runs = 9;
    profile.SetFlag("flag_ch3_cleared");
    profile.unlockedChapters.push_back("ch4");
    for (const char* id : {"enemy_duelist", "enemy_ambusher", "enemy_grappler"}) profile.metEnemies.push_back(id);
    Profile::ChapterTime& third = profile.times.emplace_back();
    third.id = "ch3"; third.cleared = true; third.attempts = 4;
    profile.lastRun = {};
    profile.lastRun.chapterId = "ch3"; profile.lastRun.victory = true;
    return profile;
}

}  // namespace shipped
