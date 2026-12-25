#pragma once
// What the game ships for chapter 1, loaded once through the real loaders and in the order the engine layer uses.
#include "Check.h"
#include "Hata/Ai.h"
#include "Hata/Boons.h"
#include "Hata/Narrative.h"

namespace shipped {
using namespace hata;

inline bool Good(const Result& r) { CHECK(r.ok); if (!r.ok) std::printf("  %s\n", r.error.c_str()); return r.ok; }
inline JsonValue Parse(const std::string& text) { JsonValue v; Good(ParseJson(text, v)); return v; }
inline std::vector<JsonValue> List(const std::string& file, const char* key) { const JsonValue json = Parse(ReadData(file)); const JsonValue* list = json.Find(key); CHECK(list && !list->array.empty()); return list ? list->array : std::vector<JsonValue>{}; }

// Several files of run data as the text of one: their members one after the other, and the entries of the lists that both have
// together. The tests that spoil a piece of the data edit this text, so it keeps every character of the files.
inline std::string OneText(const std::string& first, const std::string& second) {
    const std::string boons = "\"boons\": [";
    if (first.find(boons) != std::string::npos && second.find(boons) != std::string::npos)
        return first.substr(0, first.find_last_not_of(" \n", first.rfind(']') - 1) + 1) + "," + second.substr(second.find(boons) + boons.size());
    return first.substr(0, first.find_last_not_of(" \n", first.rfind('}') - 1) + 1) + "," + second.substr(second.find('{') + 1);
}
inline std::string ChapterText() { return OneText(ReadData("run/doors.json"), ReadData("run/chapter1.json")); }
inline std::string BoonText() { return OneText(ReadData("run/boons_peasant.json"), ReadData("run/boons_ashigaru.json")); }

struct Fighters { std::vector<EnemyDef> enemies; BossDef gonzo; FighterDef player; std::vector<KitDef> kits; };
inline const Fighters& Data() {
    static const Fighters data = [] {
        Fighters f;
        for (const JsonValue& json : List("enemies/chapter1.json", "enemies")) { EnemyDef def; Good(LoadEnemy(json, def)); f.enemies.push_back(def); }
        for (const JsonValue& json : List("bosses/chapter1.json", "bosses")) Good(LoadBoss(json, f.gonzo));
        const JsonValue player = Parse(ReadData("combat/player_moves.json"));
        Good(LoadFighter(player, OwnMembers{{"kits"}, {}}, f.player));
        Good(LoadKits(player, f.player, f.kits));
        return f;
    }();
    return data;
}
inline const EnemyDef& Enemy(const std::string& id) {
    for (const EnemyDef& def : Data().enemies) if (def.fighter.id == id) return def;
    std::printf("  no enemy %s\n", id.c_str()); CHECK(false);
    static const EnemyDef none; return none;
}
inline const KitDef& Kit(Rank rank) { return *KitFor(Data().kits, rank); }

// What exists besides the run data: the enemies with their costs, and the boon behaviours in the code.
inline RunCatalog Catalog() {
    RunCatalog catalog;
    for (const EnemyDef& def : Data().enemies) catalog.Add(def);
    catalog.behaviours = ImplementedBehaviours();
    return catalog;
}
inline const RunContent& Content() {
    static const RunContent content = [] { RunContent c;
        std::vector<JsonValue> files;
        for (const char* name : {"boons_ashigaru", "boons_peasant", "chapter1", "doors"}) files.push_back(Parse(ReadData("run/" + std::string(name) + ".json")));
        Good(LoadRunContent(files, Catalog(), c));
        return c;
    }();
    return content;
}
inline const RoomDef& Room(const RunContent& content, const std::string& id) { for (const RoomDef& r : content.chapters.at(0).rooms) if (r.id == id) return r; std::printf("  no room %s\n", id.c_str()); std::abort(); }
inline const BoonDef& Boon(const RunContent& content, const std::string& id) { for (const BoonDef& b : content.boons) if (b.id == id) return b; std::printf("  no boon %s\n", id.c_str()); std::abort(); }

inline const std::vector<LineDef>& Script() {
    static const std::vector<LineDef> lines = [] { std::vector<LineDef> l; Good(LoadLines(Parse(ReadData("narrative/chapter1.json")), l)); return l; }();
    return lines;
}

}  // namespace shipped
