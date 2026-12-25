#pragma once
// Characters that he writes himself, stroke by stroke: what they look like, and how far his hand has come. Owner: package W12; the strokes
// themselves are Content/Data/story/strokes.json, package W14. ARCHITECTURE.md 12.4 has the format.
//
// Nothing can go wrong while he writes, and nothing in the story depends on whether he wrote or skipped it.
#include "Hata/Json.h"
#include "Hata/Types.h"
#include <string>
#include <string_view>
#include <vector>

namespace hata {

// All in the square of the character: 0..1 from its upper left corner, x to the right, y down. width: of the ink there, as a share of the side.
struct InkPoint { Vec2 at; float width = 0.0f; };
struct StrokeChar { std::string character; std::vector<std::vector<InkPoint>> strokes; };      // in the order in which they are written
struct WritingDef {
    std::string id, text;                 // text: every character of it is in StrokeBook::characters
    std::string hand;                     // who holds his hand, a name as in the lines; empty = he writes alone
    int given = 0;                        // so many strokes of the whole text stand there already
    struct Said { int after = 0; std::string speaker, text; };        // after: when so many strokes of the whole text stand there
    std::vector<Said> said;               // in that order; nobody waits for a key
};
struct HATACORE_API StrokeBook {
    std::vector<StrokeChar> characters;
    std::vector<WritingDef> writings;
    const StrokeChar* Character(std::string_view character) const;
    const WritingDef* Writing(std::string_view id) const;
};
HATACORE_API Result LoadStrokes(const JsonValue& json, StrokeBook& out);                        // adds to what `out` holds: a later file may write with the characters of an earlier one
HATACORE_API std::vector<std::string> CharactersOf(std::string_view text);                     // UTF-8, one string for each character

// The hand that writes. The screen calls Step once for every tick with the direction that the player holds, and draws what stands there:
// everything before Character() and Stroke(), and Drawn() of that one.
class HATACORE_API WritingHand {
public:
    // One pull of the brush: the stretch of a stroke that goes one way. A stroke that turns by more than 45 degrees is more than one.
    struct Leg { int character = 0, stroke = 0; float from = 0.0f, to = 0.0f; Vec2 way; Tick ticks = 0; };     // from, to: share of the length of the stroke
    void Start(const StrokeBook& book, const WritingDef& writing);
    // push: x right, y down; its length counts up to 1, and less than 0.35 is no push. Returns which of WritingDef::said are due now.
    std::vector<int> Step(Vec2 push);
    void Skip();                          // the rest writes itself in a second, and nobody says anything any more
    bool Done() const { return done_; }   // everything stands there, and he has had a moment to look at it
    bool Skipped() const { return skipped_; }
    bool Written() const { return leg_ >= legs_.size(); }                            // the last stroke stands there, and he looks at it
    int Character() const;                // index into the characters of the text
    int Stroke() const;
    float Drawn() const;                  // 0..1 of that stroke
    Vec2 Wanted() const;                  // where he has to push now; {0, 0} between two strokes and at the end
    bool Wrong() const { return wrong_; } // he pushes, and it is another way: show him Wanted()
    const std::vector<Leg>& Legs() const { return legs_; }
private:
    std::vector<Leg> legs_;
    std::vector<int> after_;              // of each `said`
    std::size_t leg_ = 0, told_ = 0;
    int given_ = 0;
    Tick inLeg_ = 0, rest_ = 0, skip_ = 0;
    bool held_ = false, done_ = false, wrong_ = false, skipped_ = false;
};

}  // namespace hata
