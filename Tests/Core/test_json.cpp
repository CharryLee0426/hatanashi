#include "Check.h"
#include "Hata/Json.h"
using namespace hata;
int main() {
    JsonValue v;
    CHECK(ParseJson(R"({"a":[1,-2.5,3e2],"s":"\u5de6\u5409 \ud83d\ude00\n","t":true,"n":null})", v).ok);
    CHECK(v.Find("a")->array[1].number == -2.5 && v.Find("a")->array[2].number == 300.0);
    CHECK(v.Str("s", "") == "左吉 😀\n");
    CHECK(v.Bool("t", false) && v.Num("missing", 7) == 7);
    JsonValue again;
    CHECK(ParseJson(WriteJson(v, true), again).ok && WriteJson(again, false) == WriteJson(v, false));
    for (const char* bad : {"", "{", "[1,]", "{\"a\":1,}", "01", "1 2", "\"\\x\"", "\"\\ud800\"", "nul", "{\"a\":1,\"a\":2}", "1e999", "-"}) {
        JsonValue kept; kept.number = 42;
        CHECK(!ParseJson(bad, kept).ok && kept.number == 42);
    }
    CHECK(!ParseJson(std::string(100000, '['), v).ok);
    CHECK(ParseJson("{\n  \"a\": ?\n}", v).error.find("line 2") == 0);
    return Report("json");
}
