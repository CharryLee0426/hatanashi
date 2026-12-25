#pragma once
// Chapters 1 to 5 together, as the game loads them. Every file of chapter 5 that is not in Content/Data yet comes from the placeholders in Tests/Data/chapter5; as soon as the real one is there,
// that one counts, so a test that begins here goes on working when a package is merged. The attendant, what the monk learns and the nine men are real already.
#include "Chapter4.h"

namespace shipped {

inline JsonValue Placeholder5(const std::string& file) {
    if (Real3(file)) return Parse(ReadData(file));
    std::ifstream in(std::string(HATA_TEST_DATA_DIR) + "/chapter5/" + file, std::ios::binary);
    CHECK(in.good());
    std::ostringstream text;
    text << in.rdbuf();
    return Parse(text.str());
}

struct Fifth {
    std::vector<EnemyDef> enemies;           // the attendant
    std::vector<LaterEnemy> later;           // who has learned something since: the monk
    BossDef genkei;
    RunCatalog catalog;                      // everybody of chapters 1 to 5
    RunContent content;
    std::vector<LineDef> lines;              // of chapter 5 only
    std::vector<ChapterStory> stories;
};
// The run data of the game with `fifth` in place of run/chapter5.json. The boons of the taisho name chapter 5, so they never come without it.
inline Result LoadFive(const RunCatalog& catalog, const JsonValue& fifth, RunContent& out) {
    std::vector<JsonValue> files;
    for (const char* name : {"boons_ashigaru", "boons_chapter2", "boons_hatamoto", "boons_peasant", "boons_samurai", "boons_taisho", "chapter1", "chapter2", "doors"}) {
        const std::string file = "run/" + std::string(name) + ".json";
        if (std::string_view(name) != "boons_taisho" || Real3(file)) files.push_back(Parse(ReadData(file)));
    }
    files.push_back(Placeholder3("run/chapter3.json"));
    files.push_back(Placeholder4("run/chapter4.json"));
    files.push_back(fifth);
    return LoadRunContent(files, catalog, out);
}
inline const Fifth& Five() {
    static const Fifth all = [] {
        Fifth f;
        f.catalog = Four().catalog;
        const JsonValue enemies = Placeholder5("enemies/chapter5.json"), bosses = Placeholder5("bosses/chapter5.json"), lines = Placeholder5("narrative/chapter5.json");
        for (const JsonValue& one : enemies.Find("enemies")->array) { EnemyDef def; Good(LoadEnemy(one, def)); f.catalog.Add(def); f.enemies.push_back(std::move(def)); }
        for (const JsonValue& one : enemies.Find("later")->array) { LaterEnemy more; Good(LoadLaterEnemy(one, Enemy4(one.Str("id", "")), more)); f.later.push_back(std::move(more)); }
        Good(LoadBoss(bosses.Find("bosses")->array.at(0), f.genkei));
        Good(LoadFive(f.catalog, Placeholder5("run/chapter5.json"), f.content));
        Good(LoadLines(lines, f.lines));
        Good(LoadChapterStory(lines, f.stories));
        return f;
    }();
    return all;
}
inline const EnemyDef& Attendant() { return Five().enemies.at(0); }
inline const EnemyDef& Monk5() { return Five().later.at(0).def; }
inline const RoomDef& RoomOf5(const std::string& id) { return RoomIn(Five().content, 4, id); }

// Somebody who has just cleared chapter 4, and met everybody there. `boat`: six went on board, and the list has nine names.
inline Profile Taisho(bool boat = true) {
    Profile profile = Hatamoto();
    profile.rank = Rank::Taisho;
    profile.runs = 13;
    profile.SetFlag("flag_ch4_cleared");
    if (boat) profile.SetFlag("flag_ch4_boat_full");
    profile.unlockedChapters.push_back("ch5");
    for (const char* id : {"enemy_monk", "enemy_drummer"}) profile.metEnemies.push_back(id);
    Profile::ChapterTime& fourth = profile.times.emplace_back();
    fourth.id = "ch4"; fourth.cleared = true; fourth.attempts = 5;
    profile.lastRun = {};
    profile.lastRun.chapterId = "ch4"; profile.lastRun.victory = true;
    return profile;
}

}  // namespace shipped
