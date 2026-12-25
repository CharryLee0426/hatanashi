// Writing by strokes (ARCHITECTURE.md 12.4): what the file may say, what a typing mistake in it is answered with, how a stroke falls into pulls, and
// the hand: it goes on only while he pushes the right way, never goes back, says what is due, and can always be let go.
//
// With the path of a file it only checks that one:  out/tests/test_writing Content/Data/story/strokes.json
#include "Chapter3.h"
#include <cmath>
using namespace shipped;

namespace {

constexpr const char* kFew = R"({"version":1,"characters":[
    {"char":"一","strokes":[[[0.1,0.5,0.05],[0.5,0.49,0.04],[0.9,0.5,0.06]]]},
    {"char":"口","strokes":[[[0.2,0.2,0.04],[0.2,0.8,0.04]],[[0.2,0.2,0.04],[0.8,0.2,0.05],[0.8,0.8,0.04]],[[0.2,0.8,0.04],[0.8,0.8,0.04]]]}],
    "writings":[{"id":"write_test","text":"一口","said":[{"after":0,"speaker":"阿铃","text":"写。"},{"after":2,"speaker":"左吉","text":"好。"},{"after":4,"speaker":"阿铃","text":"完了。"}]},
        {"id":"write_test_held","text":"口","hand":"朔"},{"id":"write_test_last","text":"一口","given":3,"said":[{"after":3,"speaker":"阿铃","text":"差一笔。"}]}]})";
StrokeBook Few() { StrokeBook book; Good(LoadStrokes(Parse(kFew), book)); return book; }

void Refuses(std::string text, const std::string& from, const std::string& to, const std::string& words) {
    const std::size_t at = text.find(from);
    CHECK(at != std::string::npos);
    if (at == std::string::npos) return;
    StrokeBook book = Few();
    const Result r = LoadStrokes(Parse(text.replace(at, from.size(), to)), book);
    const bool good = !r.ok && r.error.find(words) != std::string::npos && book.characters.size() == 2;        // and the book is left as it was
    CHECK(good);
    if (!good) std::printf("  expected '%s', got '%s'\n", words.c_str(), r.ok ? "accepted" : r.error.c_str());
}
void Refusals() {
    const std::string few = kFew;
    Refuses(few, "\"version\":1", "\"version\":2", "version must be 1");
    Refuses(few, "\"version\"", "\"versoin\"", "unknown member 'versoin'");
    Refuses(few, "\"char\":\"一\"", "\"char\":\"一二\"", "char must be one character");
    Refuses(few, "\"char\":\"口\"", "\"char\":\"一\"", "is there twice");
    Refuses(few, "[0.1,0.5,0.05]", "[0.1,0.5]", "character 1 (一): stroke 1: point 1 must be three numbers");
    Refuses(few, "[0.1,0.5,0.05]", "[0.1,1.5,0.05]", "lies outside the square");
    Refuses(few, "[0.1,0.5,0.05]", "[0.1,0.5,0.5]", "the width must be 0.005 to 0.16");
    Refuses(few, "[0.5,0.49,0.04]", "[0.1,0.501,0.04]", "point 2 lies on the one before it");
    Refuses(few, "[[0.1,0.5,0.05],[0.5,0.49,0.04],[0.9,0.5,0.06]]", "[[0.1,0.5,0.05]]", "must be a list of 2 to 40 points");
    Refuses(few, "\"text\":\"一口\",\"said\"", "\"text\":\"一中\",\"said\"", "writing 1 (write_test): nobody has drawn 中");
    Refuses(few, "write_test_held", "test_held", "id must start with write_");
    Refuses(few, "write_test_held", "write_test", "is there twice");
    Refuses(few, "\"given\":3", "\"given\":4", "given must leave him at least one of the 4 strokes");
    Refuses(few, "\"given\":3,\"said\":[{\"after\":3", "\"given\":3,\"said\":[{\"after\":2", "after must be a number of strokes from 3 to 4");
    Refuses(few, "\"after\":4", "\"after\":1", "comes after one that is said later");
    Refuses(few, "\"text\":\"好。\"", "\"text\":\"\"", "speaker and text are required");
    Refuses(few, "\"hand\":\"朔\"", "\"hand\":\"\"", "hand must be the name of somebody");
    CHECK(CharactersOf("葛叶a左") == (std::vector<std::string>{"葛", "叶", "a", "左"}) && CharactersOf("").empty());
}

// Plays a writing with somebody who always pushes where he should. Returns the ticks.
int WriteAll(const StrokeBook& book, const WritingDef& writing, std::vector<int>& said, bool wrongFirst = false) {
    WritingHand hand;
    hand.Start(book, writing);
    int ticks = 0;
    float before = 0.0f;
    std::pair<int, int> at{hand.Character(), hand.Stroke()};
    for (; ticks < 60 * 120 && !hand.Done(); ++ticks) {
        const Vec2 way = hand.Wanted();
        if (wrongFirst && ticks % 2 == 0 && (way.x != 0.0f || way.y != 0.0f)) {                      // away from it: nothing moves, and he is told
            const float drawn = hand.Drawn();
            for (const int one : hand.Step(way * -1.0f)) said.push_back(one);
            CHECK(hand.Wrong() == writing.hand.empty() && (!writing.hand.empty() || hand.Drawn() == drawn));
            continue;
        }
        for (const int one : hand.Step(way)) said.push_back(one);
        const std::pair<int, int> now{hand.Character(), hand.Stroke()};
        CHECK(now >= at && !hand.Wrong());
        if (now == at) CHECK(hand.Drawn() >= before);                                                // never back
        before = hand.Drawn();
        at = now;
    }
    CHECK(hand.Done() && !hand.Skipped() && hand.Drawn() == 1.0f);
    return ticks;
}

void TheHand() {
    const StrokeBook book = Few();
    const WritingDef &whole = *book.Writing("write_test"), &held = *book.Writing("write_test_held"), &last = *book.Writing("write_test_last");
    WritingHand hand;
    hand.Start(book, whole);
    CHECK(hand.Legs().size() == 5 && hand.Legs()[2].character == 1 && hand.Legs()[2].stroke == 1 && hand.Legs()[3].stroke == 1 && hand.Legs()[2].to == hand.Legs()[3].from && hand.Legs()[3].to == 1.0f);       // the corner is two pulls
    CHECK(hand.Wanted().x > 0.99f && !hand.Done() && hand.Drawn() == 0.0f);
    for (int i = 0; i < 100; ++i) hand.Step({});                                                     // he may take his time
    CHECK(hand.Drawn() == 0.0f && !hand.Wrong());
    for (int i = 0; i < 100; ++i) hand.Step({0.2f, 0.0f});                                           // a stick that lies almost still
    CHECK(hand.Drawn() == 0.0f);
    for (int i = 0; i < 10; ++i) hand.Step({0.8f, 0.55f});                                           // 35 degrees off is near enough
    const float drawn = hand.Drawn();
    CHECK(drawn > 0.0f && !hand.Wrong());
    for (int i = 0; i < 50; ++i) { hand.Step({0.0f, 1.0f}); CHECK(hand.Wrong()); }                   // down is not to the right
    CHECK(hand.Drawn() == drawn);
    for (int i = 0; i < 50; ++i) hand.Step({});                                                      // he lets go: it stays where it is
    CHECK(hand.Drawn() == drawn && !hand.Wrong());

    std::vector<int> said;
    const int quick = WriteAll(book, whole, said);
    CHECK(said == (std::vector<int>{0, 1, 2}));
    std::vector<int> again;
    CHECK(WriteAll(book, whole, again, true) > quick && again == said);
    const int alone = WriteAll(book, last, said), guided = WriteAll(book, held, said, true);
    CHECK(said == (std::vector<int>{0, 1, 2, 0}) && alone < quick && guided > alone);
    WritingHand one;
    one.Start(book, last);
    CHECK(one.Legs().size() == 1 && one.Character() == 1 && one.Stroke() == 2);
    // Whoever has his hand held may push anywhere, but not leave it lying.
    one.Start(book, held);
    for (int i = 0; i < 30; ++i) one.Step({});
    CHECK(one.Drawn() == 0.0f);
    one.Step({-1.0f, 0.0f});
    CHECK(one.Drawn() > 0.0f && !one.Wrong());
}

void LettingGo() {
    const StrokeBook book = Few();
    const WritingDef& whole = *book.Writing("write_test");
    for (const int after : {0, 1, 30, 100}) {
        WritingHand hand;
        hand.Start(book, whole);
        for (int i = 0; i < after; ++i) hand.Step(hand.Wanted());
        CHECK(!hand.Done());
        hand.Skip();
        hand.Skip();
        int ticks = 0;
        for (; ticks < 1000 && !hand.Done(); ++ticks) CHECK(hand.Step({}).empty());                  // nobody says anything any more
        CHECK(hand.Skipped() && hand.Done() && hand.Drawn() == 1.0f && ticks >= 36 && ticks <= 60 + 36 + 1);
        CHECK(hand.Step({1, 0}).empty());
        hand.Skip();
        CHECK(hand.Done());
    }
    // He has written it to the end: he looks at it for longer than somebody who let go, and may let go of that as well.
    const auto look = [&](int after) {
        WritingHand hand;
        hand.Start(book, whole);
        while (!hand.Written()) { CHECK(!hand.Done() && hand.Drawn() < 1.0f); hand.Step(hand.Wanted()); }
        CHECK(!hand.Done() && hand.Drawn() == 1.0f && hand.Character() == 1 && hand.Stroke() == 2 && hand.Wanted().x == 0.0f && hand.Wanted().y == 0.0f);
        int ticks = 0;
        for (; ticks < 1000 && !hand.Done(); ++ticks) {
            if (ticks == after) hand.Skip();
            hand.Step({1, 0});
            CHECK(hand.Written() && !hand.Wrong());
        }
        return ticks;
    };
    CHECK(look(-1) == 108 && look(0) == 36 && look(20) == 56 && look(100) == 108);
    WritingHand gone;
    gone.Start(book, whole);
    gone.Skip();
    int ink = 0;
    for (; !gone.Written(); ++ink) gone.Step({});
    CHECK(ink <= 60 && !gone.Done());                                                                // the ink is ready in a second
    WritingHand nothing;
    nothing.Start(book, WritingDef{});
    CHECK(nothing.Written());
    CHECK(nothing.Done() && nothing.Character() == 0 && nothing.Stroke() == 0 && nothing.Wanted().x == 0.0f);
}

// What the game has, or its stand-in: every line that asks for a writing finds it, and each can be written to the end in a time that nobody minds.
void WhatThereIs(const StrokeBook& book) {
    for (const WritingDef& writing : book.writings) {
        std::vector<int> said;
        const int ticks = WriteAll(book, writing, said);
        int strokes = 0;
        for (const std::string& c : CharactersOf(writing.text)) strokes += static_cast<int>(book.Character(c)->strokes.size());
        std::printf("  %s: %d strokes, %.1f seconds for somebody who never hesitates\n", writing.id.c_str(), strokes - writing.given, ticks / 60.0);
        CHECK(said.size() == writing.said.size() && ticks < 60 * 45);
    }
}
void LinesThatWrite() {
    int asked = 0;
    for (const LineDef& line : Three().lines) if (!line.write.empty()) { ++asked; CHECK(Three().strokes.Writing(line.write)); }
    CHECK(asked >= 2);
    const auto line = [](const std::string& more, const std::string& scene = "room") {
        std::vector<LineDef> out;
        return LoadLines(Parse(R"({"lines":[{"id":"line_x","speaker":"阿铃","text":"写。","scene":")" + scene + "\"," + more + "}]}"), out);
    };
    CHECK(line(R"("write":"write_ch3_saku")").ok && line(R"("write":"write_ch3_saku")", "boss_defeat").ok && line(R"("write":"write_ch3_saku")", "ending").ok);
    CHECK(line(R"("write":"saku")").error.find("'write' has the wrong type or value") != std::string::npos && !line(R"("write":3)").ok);
    for (const char* scene : {"room_enter", "encounter_left", "encounter_door", "encounter_bell", "encounter_settled", "encounter_opened", "boss_phase", "veteran"}) CHECK(line(R"("write":"write_ch3_saku")", scene).error.find("nobody can write in the scene") != std::string::npos);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2) {
        std::ifstream in(argv[1], std::ios::binary);
        CHECK(in.good());
        std::ostringstream text;
        text << in.rdbuf();
        StrokeBook book;
        if (Good(LoadStrokes(Parse(text.str()), book))) WhatThereIs(book);
        return Report("writing");
    }
    Refusals();
    TheHand();
    LettingGo();
    WhatThereIs(Three().strokes);
    LinesThatWrite();
    return Report("writing");
}
