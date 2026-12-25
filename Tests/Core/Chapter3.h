#pragma once
// Chapters 1 to 3 together, as the game loads them. Every file of chapter 3 that is not in Content/Data yet comes from the placeholders in
// Tests/Data/chapter3; as soon as the real one is there, that one counts, so a test that begins here goes on working when a package is merged.
#include "Hata/Encounter.h"
#include "Hata/Writing.h"
#include "Shipped2.h"

namespace shipped {

inline bool Real3(const std::string& file) { return std::ifstream(std::string(HATA_DATA_DIR) + "/" + file, std::ios::binary).good(); }
inline JsonValue Placeholder3(const std::string& file) {
    if (Real3(file)) return Parse(ReadData(file));
    std::ifstream in(std::string(HATA_TEST_DATA_DIR) + "/chapter3/" + file, std::ios::binary);
    CHECK(in.good());
    std::ostringstream text;
    text << in.rdbuf();
    return Parse(text.str());
}

struct Third {
    std::vector<EnemyDef> enemies;           // the three new ones
    BossDef twins;
    RunCatalog catalog;                      // everybody of chapters 1 to 3
    RunContent content;
    std::vector<LineDef> lines;              // of chapter 3 only
    std::vector<ChapterStory> stories;
    StrokeBook strokes;
};
// The run data of the game with `third` in place of run/chapter3.json.
inline Result LoadThree(const RunCatalog& catalog, const JsonValue& third, RunContent& out) {
    std::vector<JsonValue> files;
    for (const char* name : {"boons_ashigaru", "boons_chapter2", "boons_peasant", "boons_samurai", "chapter1", "chapter2", "doors"}) {
        const std::string file = "run/" + std::string(name) + ".json";
        if (std::string_view(name) != "boons_samurai" || Real3(file)) files.push_back(Parse(ReadData(file)));
    }
    files.push_back(third);
    return LoadRunContent(files, catalog, out);
}
inline const Third& Three() {
    static const Third all = [] {
        Third t;
        t.catalog = Catalog2();
        const JsonValue enemies = Placeholder3("enemies/chapter3.json"), bosses = Placeholder3("bosses/chapter3.json"), lines = Placeholder3("narrative/chapter3.json");
        for (const JsonValue& one : enemies.Find("enemies")->array) { EnemyDef def; Good(LoadEnemy(one, def)); t.catalog.Add(def); t.enemies.push_back(std::move(def)); }
        Good(LoadBoss(bosses.Find("bosses")->array.at(0), t.twins));
        Good(LoadThree(t.catalog, Placeholder3("run/chapter3.json"), t.content));
        Good(LoadLines(lines, t.lines));
        Good(LoadChapterStory(lines, t.stories));
        Good(LoadStrokes(Placeholder3("story/strokes.json"), t.strokes));
        return t;
    }();
    return all;
}
inline const EnemyDef& Enemy3(std::string_view id) {
    for (const EnemyDef& def : Three().enemies) if (def.fighter.id == id) return def;
    std::printf("  no enemy %s in chapter 3\n", std::string(id).c_str()); std::abort();
}
// The hero as he fights in this chapter: with the parry window that his rank has there, and with his banner.
inline FighterDef HeroIn(const RunContent& content, std::string_view chapterId, Rank rank) { return HeroFor(content, Data().player, Data().kits, rank, chapterId); }

// Somebody who has just cleared chapter 2, and met everybody there.
inline Profile Samurai() {
    Profile profile = Ashigaru();
    profile.rank = Rank::Samurai;
    profile.runs = 5;
    profile.SetFlag("flag_ch2_cleared");
    profile.unlockedChapters.push_back("ch3");
    profile.metEnemies = {"enemy_shield_bearer", "enemy_musketeer", "enemy_bomber"};
    Profile::ChapterTime& second = profile.times.emplace_back();
    second.id = "ch2"; second.cleared = true; second.attempts = 4;
    profile.lastRun = {};
    profile.lastRun.chapterId = "ch2"; profile.lastRun.victory = true;
    return profile;
}

}  // namespace shipped
