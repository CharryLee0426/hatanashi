#pragma once
// Chapters 1 and 2 together, as the game loads them.
#include "Shipped.h"
#include <algorithm>

namespace shipped {

inline RunCatalog Catalog2() {
    RunCatalog catalog = Catalog();
    const JsonValue json = Parse(ReadData("enemies/chapter2.json"));
    for (const JsonValue& one : json.Find("enemies")->array) { EnemyDef def; Good(LoadEnemy(one, def)); catalog.Add(def); }
    return catalog;
}
// The files of the game, with `second` in place of run/chapter2.json when it is given.
inline Result LoadBoth(RunContent& out, const JsonValue* second = nullptr) {
    std::vector<JsonValue> files;
    for (const char* name : {"boons_ashigaru", "boons_chapter2", "boons_peasant", "chapter1", "doors"}) files.push_back(Parse(ReadData("run/" + std::string(name) + ".json")));
    files.push_back(second ? *second : Parse(ReadData("run/chapter2.json")));
    return LoadRunContent(files, Catalog2(), out);
}
inline const RunContent& Both() { static const RunContent content = [] { RunContent c; Good(LoadBoth(c)); return c; }(); return content; }

// Somebody who has just cleared chapter 1.
inline Profile Ashigaru() {
    Profile profile;
    profile.rank = Rank::Ashigaru;
    profile.runs = 1;
    profile.SetFlag("flag_ch1_cleared");
    profile.unlockedChapters = {"ch1", "ch2"};
    Profile::ChapterTime& first = profile.times.emplace_back();
    first.id = "ch1"; first.cleared = true; first.attempts = 1;
    profile.lastRun.chapterId = "ch1"; profile.lastRun.victory = true;
    return profile;
}
inline const RoomDef& RoomIn(const RunContent& content, std::size_t chapter, const std::string& id) {
    for (const RoomDef& r : content.chapters.at(chapter).rooms) if (r.id == id) return r;
    std::printf("  no room %s\n", id.c_str()); std::abort();
}

}  // namespace shipped
