// Reads the strokes, and moves the brush. Owner: package W12.
#include "Hata/Writing.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace hata {

namespace {

constexpr float kThinnest = 0.005f, kBroadest = 0.16f, kPointsApart = 0.005f;
constexpr std::size_t kFewestPoints = 2, kMostPoints = 40;
constexpr float kTurn = 0.70710678f;            // cosine of 45 degrees: more than that is another way
constexpr float kShortLeg = 0.09f;              // a hook that is shorter comes along with the leg before it
constexpr float kPush = 0.35f;
constexpr float kTicksPerSide = 60.0f;          // for a leg as long as the square
constexpr Tick kQuickestLeg = 8, kSlowestLeg = 40;
constexpr Tick kLift = 9, kNextCharacter = 36;  // the brush is in the air; it goes to the next square
constexpr Tick kLook = 36, kLookLong = 108;     // he looks at what stands there: whoever has skipped the rest is in a hurry
constexpr Tick kHeldSlower = 2;                 // whoever holds his hand is in no hurry
constexpr Tick kSkipTicks = 60;

using JsonKind = JsonValue::Kind;

float InkLength(Vec2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }

std::string OnlyKnows(const JsonValue& json, std::initializer_list<std::string_view> known) {
    if (json.kind != JsonKind::Object) return "must be an object";
    for (const auto& member : json.object) if (std::find(known.begin(), known.end(), member.first) == known.end()) return "unknown member '" + member.first + "'";
    return {};
}

std::string ReadStroke(const JsonValue& json, std::vector<InkPoint>& out) {
    if (json.kind != JsonKind::Array || json.array.size() < kFewestPoints || json.array.size() > kMostPoints) return "must be a list of " + std::to_string(kFewestPoints) + " to " + std::to_string(kMostPoints) + " points";
    for (const JsonValue& point : json.array) {
        const std::string at = "point " + std::to_string(out.size() + 1);
        const bool three = point.kind == JsonKind::Array && point.array.size() == 3 && std::all_of(point.array.begin(), point.array.end(), [](const JsonValue& v) { return v.kind == JsonKind::Number; });
        if (!three) return at + " must be three numbers: x, y and the width of the ink";
        const double x = point.array[0].number, y = point.array[1].number, width = point.array[2].number;
        if (!(x >= 0.0 && x <= 1.0 && y >= 0.0 && y <= 1.0)) return at + " lies outside the square, 0 to 1";
        if (!(width >= static_cast<double>(kThinnest) && width <= static_cast<double>(kBroadest))) return at + ": the width must be 0.005 to 0.16 of the square";
        const InkPoint ink{{static_cast<float>(x), static_cast<float>(y)}, static_cast<float>(width)};
        if (!out.empty() && InkLength(ink.at - out.back().at) < kPointsApart * 0.999f) return at + " lies on the one before it";
        out.push_back(ink);
    }
    return {};
}

std::string ReadCharacter(const JsonValue& json, StrokeChar& out) {
    if (std::string wrong = OnlyKnows(json, {"char", "strokes"}); !wrong.empty()) return wrong;
    out.character = json.Str("char", "");
    if (CharactersOf(out.character).size() != 1) return "char must be one character";
    const JsonValue* strokes = json.Find("strokes");
    if (!strokes || strokes->kind != JsonKind::Array || strokes->array.empty()) return "strokes must be a non-empty list";
    for (const JsonValue& stroke : strokes->array) {
        const std::string wrong = ReadStroke(stroke, out.strokes.emplace_back());
        if (!wrong.empty()) return "stroke " + std::to_string(out.strokes.size()) + ": " + wrong;
    }
    return {};
}

bool ReadStrokeCount(const JsonValue& json, std::string_view key, int least, int most, int& out) {
    const JsonValue* v = json.Find(key);
    if (!v || v->kind != JsonKind::Number || !(v->number >= least && v->number <= most) || std::floor(v->number) != v->number) return false;
    out = static_cast<int>(v->number);
    return true;
}

std::string ReadWriting(const JsonValue& json, const StrokeBook& book, WritingDef& out) {
    if (std::string wrong = OnlyKnows(json, {"id", "text", "given", "hand", "said"}); !wrong.empty()) return wrong;
    out.id = json.Str("id", "");
    if (out.id.compare(0, 6, "write_") != 0) return "id must start with write_";
    out.text = json.Str("text", "");
    if (out.text.empty()) return "text is missing";
    int strokes = 0;
    for (const std::string& character : CharactersOf(out.text)) {
        const StrokeChar* drawn = book.Character(character);
        if (!drawn) return "nobody has drawn " + character;
        strokes += static_cast<int>(drawn->strokes.size());
    }
    if (json.Find("given") && !ReadStrokeCount(json, "given", 0, strokes - 1, out.given)) return "given must leave him at least one of the " + std::to_string(strokes) + " strokes";
    if (const JsonValue* hand = json.Find("hand"); hand && (hand->kind != JsonKind::String || hand->string.empty())) return "hand must be the name of somebody";
    out.hand = json.Str("hand", "");
    const JsonValue* said = json.Find("said");
    if (!said) return {};
    if (said->kind != JsonKind::Array) return "said must be a list";
    for (const JsonValue& item : said->array) {
        WritingDef::Said& one = out.said.emplace_back();
        const std::string at = "said " + std::to_string(out.said.size()) + ": ";
        if (std::string wrong = OnlyKnows(item, {"after", "speaker", "text"}); !wrong.empty()) return at + wrong;
        if (!ReadStrokeCount(item, "after", out.given, strokes, one.after)) return at + "after must be a number of strokes from " + std::to_string(out.given) + " to " + std::to_string(strokes);
        one.speaker = item.Str("speaker", "");
        one.text = item.Str("text", "");
        if (one.speaker.empty() || one.text.empty()) return at + "speaker and text are required";
        if (out.said.size() > 1 && out.said[out.said.size() - 2].after > one.after) return at + "comes after one that is said later";
    }
    return {};
}

// The pulls of one stroke. A leg ends where the line begins to go another way than the leg has gone so far; what is too short to be a pull of its own
// belongs to the one before it, and at the very beginning to the one after it.
std::vector<WritingHand::Leg> LegsOf(const std::vector<InkPoint>& stroke) {
    struct Run { std::size_t from, to; float length; };
    std::vector<Run> runs;
    float whole = 0.0f;
    const auto way = [&](const Run& run) { const Vec2 all = stroke[run.to].at - stroke[run.from].at; const float l = InkLength(all); return l > 1e-5f ? Vec2{all.x / l, all.y / l} : Vec2{1.0f, 0.0f}; };
    for (std::size_t i = 0; i + 1 < stroke.size(); ++i) {
        const Run piece{i, i + 1, InkLength(stroke[i + 1].at - stroke[i].at)};
        whole += piece.length;
        const Vec2 now = way(piece), so = runs.empty() ? now : way(runs.back());
        if (!runs.empty() && now.x * so.x + now.y * so.y >= kTurn) { runs.back().to = i + 1; runs.back().length += piece.length; } else runs.push_back(piece);
    }
    for (std::size_t i = 0; i < runs.size() && runs.size() > 1;) {
        if (runs[i].length >= kShortLeg) { ++i; continue; }
        const std::size_t into = i ? i - 1 : 1;
        runs[into].from = std::min(runs[into].from, runs[i].from);
        runs[into].to = std::max(runs[into].to, runs[i].to);
        runs[into].length += runs[i].length;
        runs.erase(runs.begin() + static_cast<std::ptrdiff_t>(i));
        i = into ? into - 1 : 0;                         // whoever has grown may be long enough now
    }
    std::vector<WritingHand::Leg> legs;
    float at = 0.0f;
    for (const Run& run : runs) {
        WritingHand::Leg leg;
        leg.from = at / whole;
        at += run.length;
        leg.to = &run == &runs.back() ? 1.0f : at / whole;
        // Where the pull goes is where its longest part goes: the hook that came along must not bend it.
        std::size_t end = run.from + 1;
        while (end < run.to && [&] { const Vec2 so = way({run.from, end, 0.0f}), now = way({end, end + 1, 0.0f}); return now.x * so.x + now.y * so.y >= kTurn; }()) ++end;
        const bool begins = InkLength(stroke[end].at - stroke[run.from].at) >= kShortLeg;
        leg.way = begins ? way({run.from, end, 0.0f}) : way(run);
        leg.ticks = std::clamp(static_cast<Tick>(run.length * kTicksPerSide + 0.5f), kQuickestLeg, kSlowestLeg);
        legs.push_back(leg);
    }
    return legs;
}

}  // namespace

std::vector<std::string> CharactersOf(std::string_view text) {
    std::vector<std::string> characters;
    for (const char c : text) {
        if ((static_cast<unsigned char>(c) & 0xC0u) != 0x80u || characters.empty()) characters.emplace_back();
        characters.back().push_back(c);
    }
    return characters;
}

// A later file adds to the book, and what it draws anew takes the place of the old.
template <class Item> static void PutIntoBook(std::vector<Item>& list, const Item& one, std::string Item::*name) {
    for (Item& old : list) if (old.*name == one.*name) { old = one; return; }
    list.push_back(one);
}

const StrokeChar* StrokeBook::Character(std::string_view character) const { for (const StrokeChar& c : characters) if (c.character == character) return &c; return nullptr; }
const WritingDef* StrokeBook::Writing(std::string_view id) const { for (const WritingDef& w : writings) if (w.id == id) return &w; return nullptr; }

Result LoadStrokes(const JsonValue& json, StrokeBook& out) {
    StrokeBook book, all = out;                          // this file, and with it what was there before
    if (const std::string wrong = OnlyKnows(json, {"version", "characters", "writings"}); !wrong.empty()) return Result::Fail("strokes: " + wrong);
    if (const JsonValue* version = json.Find("version"); !version || version->kind != JsonKind::Number || version->number != 1.0) return Result::Fail("strokes: version must be 1");
    const JsonValue* characters = json.Find("characters"), *writings = json.Find("writings");
    if (!characters || characters->kind != JsonKind::Array || !writings || writings->kind != JsonKind::Array) return Result::Fail("strokes: characters and writings must be lists");
    for (const JsonValue& item : characters->array) {
        StrokeChar one;
        const std::string at = "character " + std::to_string(book.characters.size() + 1);
        if (const std::string wrong = ReadCharacter(item, one); !wrong.empty()) return Result::Fail(at + (one.character.empty() ? "" : " (" + one.character + ")") + ": " + wrong);
        if (book.Character(one.character)) return Result::Fail(at + ": " + one.character + " is there twice");
        PutIntoBook(all.characters, one, &StrokeChar::character);
        book.characters.push_back(std::move(one));
    }
    for (const JsonValue& item : writings->array) {
        WritingDef one;
        const std::string at = "writing " + std::to_string(book.writings.size() + 1);
        if (const std::string wrong = ReadWriting(item, all, one); !wrong.empty()) return Result::Fail(at + (one.id.empty() ? "" : " (" + one.id + ")") + ": " + wrong);
        if (book.Writing(one.id)) return Result::Fail(at + ": " + one.id + " is there twice");
        PutIntoBook(all.writings, one, &WritingDef::id);
        book.writings.push_back(std::move(one));
    }
    out = std::move(all);
    return {};
}

void WritingHand::Start(const StrokeBook& book, const WritingDef& writing) {
    *this = WritingHand();
    held_ = !writing.hand.empty();
    given_ = writing.given;
    for (const WritingDef::Said& one : writing.said) after_.push_back(one.after);
    int number = 0, character = 0;
    for (const std::string& name : CharactersOf(writing.text)) {
        const StrokeChar* drawn = book.Character(name);
        if (drawn) for (std::size_t s = 0; s < drawn->strokes.size(); ++s) if (number++ >= writing.given) for (Leg leg : LegsOf(drawn->strokes[s])) {
            leg.character = character;
            leg.stroke = static_cast<int>(s);
            if (held_) leg.ticks *= kHeldSlower;
            legs_.push_back(leg);
        }
        ++character;
    }
    done_ = legs_.empty();
}

int WritingHand::Character() const { return legs_.empty() ? 0 : legs_[std::min(leg_, legs_.size() - 1)].character; }
int WritingHand::Stroke() const { return legs_.empty() ? 0 : legs_[std::min(leg_, legs_.size() - 1)].stroke; }
float WritingHand::Drawn() const {
    if (leg_ >= legs_.size()) return 1.0f;
    const Leg& leg = legs_[leg_];
    return leg.from + (leg.to - leg.from) * static_cast<float>(inLeg_) / static_cast<float>(leg.ticks);
}
Vec2 WritingHand::Wanted() const { return leg_ < legs_.size() && !rest_ ? legs_[leg_].way : Vec2{}; }

void WritingHand::Skip() {
    if (done_ || skipped_) return;
    skipped_ = true;
    wrong_ = false;
    rest_ = leg_ < legs_.size() ? 0 : std::min(rest_, kLook);
    skip_ = kSkipTicks;
    told_ = after_.size();
}

std::vector<int> WritingHand::Step(Vec2 push) {
    std::vector<int> due;
    if (done_) return due;
    int stand = given_;                                  // strokes that stand there
    for (std::size_t i = 0; i < leg_; ++i) stand += legs_[i].to >= 1.0f;
    for (; told_ < after_.size() && after_[told_] <= stand; ++told_) due.push_back(static_cast<int>(told_));
    wrong_ = false;
    if (leg_ >= legs_.size()) { done_ = --rest_ <= 0; return due; }
    if (skipped_) {                                      // as many ticks of ink on every tick as it takes to be ready in time
        Tick left = -inLeg_;
        for (std::size_t i = leg_; i < legs_.size(); ++i) left += legs_[i].ticks;
        for (Tick ink = (left + skip_ - 1) / std::max(skip_, 1); ink > 0 && leg_ < legs_.size(); --ink) if (++inLeg_ >= legs_[leg_].ticks) { ++leg_; inLeg_ = 0; }
        --skip_;
        if (leg_ >= legs_.size()) rest_ = kLook;
        return due;
    }
    if (rest_ > 0) { --rest_; return due; }
    const float strength = InkLength(push);
    if (strength < kPush) return due;
    const Leg& leg = legs_[leg_];
    if (!held_ && push.x * leg.way.x + push.y * leg.way.y < strength * kTurn * 0.999f) { wrong_ = true; return due; }
    if (++inLeg_ < leg.ticks) return due;
    inLeg_ = 0;
    ++leg_;
    if (leg_ >= legs_.size()) rest_ = kLookLong;
    else if (legs_[leg_].character != leg.character) rest_ = kNextCharacter;
    else if (legs_[leg_].stroke != leg.stroke) rest_ = kLift;
    return due;
}

}  // namespace hata
