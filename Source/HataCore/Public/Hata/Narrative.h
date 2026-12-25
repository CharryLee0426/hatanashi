#pragma once
// Chooses hub and story lines from facts about the player's history. Owner: narrative branch; for chapter 2, package W2.
#include "Hata/Run.h"

namespace hata {

struct LineDef {
    std::string id, speaker, text, scene;             // text is Simplified Chinese; scene: one of those listed above SelectScene
    std::vector<std::string> needsFlags, blocksFlags, setsFlags;
    std::string killedBy, chapter;                    // empty matches anything
    std::vector<std::string> roomIds;                 // the player is in one of these rooms; empty matches anywhere
    int minDeaths = 0, maxDeaths = 1 << 30, priority = 0;
    int minDepth = 0, maxDepth = 1 << 30;             // depth of the current run, or at the ferry of the run that just ended
    int minChapterFails = 0;                          // ChapterFails of `chapter`, or of the present one when that is empty
    int minPhasesPassed = 0;                          // so many phases of the boss of that chapter were survived at least once: Profile::bossPhasesPassed
    int phase = 0;                                    // only in boss_phase: the phase that has just ended, from 1; 0 matches any
    std::string order;                                // only in the order_ scenes, boss_orders and boss_listens: "volley", "charge" or "shield"; empty matches any, and none. In boss_listens
                                                      // also "any": one of the three, whichever it was
    std::string man;                                  // the id of an ally. In the order_ scenes he is one of those it is about; anywhere else he is the one whose falls are counted
    int minFalls = 0, maxFalls = 1 << 30;             // how often `man` has fallen over all runs: FallsOf. An order_fallen is asked after KeepOrders, so it is 1 the first time
    Rank minRank = Rank::Peasant;
    bool afterFight = false;                          // talks about beaten enemies, so every room in roomIds must have a fight
    bool repeatable = false;                          // story lines play once; only ambient barks repeat
    std::string next;                                 // continues a conversation
    std::string write;                                // the id of a WritingDef: once this line has been closed he writes that, and then the talk goes on. Only where somebody waits for a key
    std::string sound;                                // heard when this line begins, from nowhere in particular: one of "cues" in SourceAudio/audio_events.json, as a bell far away
};

HATACORE_API Result LoadLines(const JsonValue& json, std::vector<LineDef>& out);
// Returns the highest-priority unseen conversation, following next links. Pure: it does not mark lines as seen. When the engine asks:
//   hub, intro        at the ferry, and when he sets out
//   room_enter        he is in the room, it can be seen, and nobody has moved yet; before an encounter begins to count
//   room              the room has gone quiet: after the last enemy falls, or at once where there is no fight. Again after a clue is found
//   veteran           before the fight in a room whose FightPlan has a veteran. `last.killedBy` must be empty unless that man is of the kind
//                     that killed him last time, or he would remember something that somebody else has done
//   encounter_left    EncounterEvent::Kind::Left
//   encounter_door    EncounterEvent::Kind::Knocked: once for every door
//   encounter_bell, encounter_settled, encounter_opened      Kind::Bell, Kind::Settled (once for every man who sits down), Kind::Opened
//   encounter_order, encounter_ordered, encounter_boarded    the ferry of chapter 4: Kind::Asks, Kind::Ordered, Kind::Boarded (once for everybody who boards);
//   encounter_full, encounter_fallen                         Kind::Done with `well`, and WorldEventKind::AllyFell while the encounter runs or after it. Kind::Left there is
//                                                            encounter_left: he has gone on board before the others
//   encounter_seized  Kind::Seized
//   field_yours, field_his, field_fallen      the banner of a boss: WorldEventKind::FieldTaken with id "player" or "enemy", and FieldFallen, when it has been cut down
//   boss_intro, boss_phase, boss_defeat      boss_phase: while the field stands still between two phases; `phase` is the one that has ended
//   ending
//   order_given       WorldEventKind::OrderGiven, with the men who were called; order_answer: ManComes, for the first of them, once for an order
//   order_wasted      OrderWasted; order_none: he pressed the key and has none left (WhyNot is Spent); order_fallen: AllyFell, of a man who came on an order
//   boss_reads        the first KeysRead of a run; boss_asks: the mechanicState genkei_asks
//   boss_orders       the mechanicStates genkei_order_volley, _charge and _shield, with OrderTalk::order; the men of the talk stay empty, for he calls nobody by name
//   boss_listens      an attendant's mechanicState attendant_listens, once for an order of the player's however many of them listen. OrderTalk::order is the order that the boss has given and
//                     nobody has carried out yet, or None
//   ending_names, ending_stroke, ending_river, ending_home, ending_ship       EndingScene(profile.ending), each until EndingDone
// Nobody waits for a key in room_enter, veteran, the encounter_, field_ and order_ scenes, boss_phase, boss_reads, boss_asks, boss_orders and boss_listens: these are said during the fight.
//
// Three flags are never stored but answered on the spot. fact_last_victory: the last run beat its boss. fact_veteran_beaten: on the last
// run he struck down the man who knew him. fact_helping_hand: this run, or at the ferry the last one, had more health by HelpingHand.
HATACORE_API std::vector<const LineDef*> SelectScene(const std::vector<LineDef>& lines, const Profile& profile, const RunSummary& last, std::string_view scene, int phase = 0);
// The same for the order_ scenes, boss_orders and boss_listens: which order it was, and the ids of the men it is about.
struct OrderTalk { OrderKind order = OrderKind::None; std::vector<std::string> men; };
HATACORE_API std::vector<const LineDef*> SelectScene(const std::vector<LineDef>& lines, const Profile& profile, const RunSummary& last, std::string_view scene, const OrderTalk& about);
// Pass the whole scene even when the player skips it: story flags and clues are set here.
HATACORE_API void MarkSeen(const std::vector<const LineDef*>& shown, Profile& profile);

// What the engine has to know about a chapter besides its rooms and lines: the member "story" of its narrative file. With it a chapter
// needs data and no code. Everything but `chapter`, `setOut` and `setOutAgain` may be left out.
struct ClueWords { std::string clue, look, found; };  // look: what stands over it in the room; found: how the death screen names it
struct ChapterStory {
    std::string chapter;
    std::string goalFlag, goal;                       // his aim, on screen from this flag on until the chapter is cleared
    std::string nextGoalFlag, nextGoal;               // what stands there instead from this flag on: in the middle of the chapter he wants something else
    std::string setOut, setOutAgain;                  // what stands over the door of the ferry, before and after the chapter is cleared
    std::vector<ClueWords> clues;
    std::vector<std::string> walkUp;                  // people without a place of their own: they come up to him when they have something to say
    std::vector<std::pair<std::string, int>> bossSpeakers;       // speaker names of the boss, and which of its bodies says it (0 = the first)
    std::string unmaskLine;                           // from this line on the first of them shows his face
    std::string revealLine;                           // an opening with this line in it begins over black, and the picture comes with this line
    std::string turnLine;                             // who says it sits at his work with his back to the door, and turns round with this line, not before
    std::string darkLine;                             // when the talk with this line in it is over, he has blown out the lamp beside him
    std::vector<std::string> fleeLines;               // whoever says one of them runs away with it, into the nearest door
    std::vector<std::string> fallenLines;             // talks about the face of somebody he has just struck down
    std::vector<std::string> pageLines;               // lines under which the page of the account book is shown
    std::vector<std::pair<std::string, std::string>> leaves;     // flag -> who leaves the ferry when a talk there has set it
    std::vector<std::pair<std::string, std::vector<std::string>>> gone;       // flag -> the speakers who are not at the ferry from then on, whichever chapter their words are from: see LeaveOutTheGone
};
// Reads "story" when the file has one, and leaves `out` alone otherwise. LoadLines reads the lines of the same file.
HATACORE_API Result LoadChapterStory(const JsonValue& json, std::vector<ChapterStory>& out);
// What he wants in this chapter now. Empty before the story has told it, and when the chapter is cleared.
HATACORE_API std::string GoalNow(const ChapterStory& story, const Profile& profile);

// Whoever stands in a `gone` neither speaks nor is seen at the ferry once its flag is set. For the words, call this once when the files of all chapters are read: every talk of the scene hub in
// which one of them opens his mouth, be it with the last line, is closed by that flag from then on, and SelectScene and GroupByHolder need not know about it. The other scenes stay as they are:
// somebody who plays an old chapter once more meets them in its rooms, and an intro is not a talk at the ferry. For the figure, ask IsGone with the name of his place, that is TalkHolder::who.
HATACORE_API void LeaveOutTheGone(std::vector<LineDef>& lines, const std::vector<ChapterStory>& stories);
HATACORE_API bool IsGone(const std::vector<ChapterStory>& stories, const Profile& profile, std::string_view speaker);

// Every conversation of a scene, sorted by the person who holds it: the first one who speaks in it besides the hero. Somebody
// whose name contains one of `known` counts as that person, so "垒石头的孩子" and "新来的孩子" are both "孩子". The longest one that
// fits decides: who has a body and a place of his own belongs into `known` with his whole name, or "搬来的孩子", who is alive, sits
// there in the body of the dead one. Two openings can share how they go on; such a line is in the list once, or SelectScene would
// take its second copy for an opening of its own.
struct TalkHolder { std::string who; std::vector<LineDef> lines; };
HATACORE_API std::vector<TalkHolder> GroupByHolder(const std::vector<LineDef>& lines, std::string_view scene, std::string_view hero, const std::vector<std::string>& known);

}  // namespace hata
