#pragma once
// Room graph, rewards, promotions, playtime and saves. Owner: run branch, from chapter 2 on package W2.
// DESIGN.md 1.4 to 1.6, 5 and 5.6 have the rules. Whatever is new in chapter 2 is off in the first chapter: it has neither beats nor
// groups, and doors that warn of something, veterans, the choice before the first door and the helping hand begin with the second chapter
// in the list.
#include "Hata/Encounter.h"
#include <algorithm>

namespace hata {

enum class RoomKind : std::uint8_t { Combat, Elite, Rest, Shop, Story, Hidden, Boss };
enum class ModStat : std::uint8_t { Damage, PostureDamage, MaxHealth, MaxStamina, MoveSpeed, DodgeIFrames, ParryWindow, StaminaRegen, HealOnKill, PerfectDodgeDamage, ParryPosture, BraceDamage };

struct StatMod { ModStat stat = ModStat::Damage; float add = 0.0f, mul = 1.0f; };
struct BoonDef { std::string id, name, description, school; int rarity = 0; Rank minRank = Rank::Peasant; std::vector<StatMod> mods; std::string behaviour; std::vector<std::string> requires_;
    std::vector<std::string> excludes;    // whoever has one of these is not offered it, nor these to whoever has it: it is enough that one of the two names the other
   
    std::string fromChapterId;            // the first chapter in which it is offered; empty = every one. What an earlier chapter offers stays as it was
    std::string laterDescription;         // from chapter 2 on, where it works with other numbers there; empty = the same. BoonText chooses
    std::string thirdDescription;         // the same from chapter 3 on
    std::string fourthDescription; };     // and from chapter 4 on
struct RoomDef { std::string id, name; RoomKind kind = RoomKind::Combat; int depthMin = 0, depthMax = 99, threatBudget = 6; std::vector<std::string> enemies, clueFlags; std::string requiresFlag;
    // From chapter 2 on. A room names either `enemies`, from which its budget is spent at random, or `groups`; then `enemies` is filled with everybody in them.
    std::vector<std::vector<std::string>> groups;     // fights written by hand; one of them is drawn, and each costs at most threatBudget
    std::vector<std::string> ground;                  // what the ground offers: "lane" (a straight run), "cover", "hide". Decides which groups of the deck fit
    bool beat = false;                                // the story needs this room: until he has left it alive it is the only door at depthMin. With a budget of 0 it may have no enemies
    int posts = 0;                                    // slender posts that the fight needs close to the middle; validate_rooms.py counts them
    EncounterDef encounter;
    int heals = 0;                                    // only of a boss room: so much health is given back before he goes in, but not more than he can have,
    std::string healsText;                            // and this is written on the door behind the rest
    std::string sign;                                 // what is written on its door in place of `name`, when the name would give it away; empty = the name
    std::vector<std::string> offersOneOf;             // one of these boons at least is among the three he may choose from here, as long as he does not own them all
    int againMin = 0, againMax = 0;                   // only of a shop or a rest: he meets it a second time in the run, somewhere from here to there; 0 = once
    int alone = 0;                                    // so many at the head of the group fight him one after another; the rest come in together once the last of those has fallen
};
// In an ordinary room, clueFlags are the clues to be found there. In a hidden room they are the clues that open it, and
// requiresFlag is what RunDirector::SyncClues sets once enough of them are known. hubClues come from a talk in the hub.
// promotesTo is the same as startRank where the chapter grants no rank: the last one leaves it out of its file.
// The baton of command on a run of this chapter: DESIGN.md 2.6. Without `men` the chapter has none.
struct ChapterOrders {
    int start = 0, most = 0;              // orders at the beginning, and as many as he can ever have
    int elite = 0, rest = 0, restMen = 0; // so many more after an elite room, and at a rest; so many of the fallen are back there
    int boss = 0;                         // he goes to the boss with so many at least
    std::vector<std::string> men, more;   // the list, by the ids of allies; `more` are on it only with the flag
    std::string moreFlag;
};
struct ChapterDef { std::string id, name, bossId; Rank startRank = Rank::Peasant, promotesTo = Rank::Ashigaru; int roomsBeforeBoss = 8; std::vector<RoomDef> rooms; std::vector<std::string> hubClues;
    std::string firstRoom;                            // where the very first run of a new game begins; empty, or in a later chapter: any door
    std::vector<std::vector<std::string>> deck;       // more groups, for combat and story rooms whose own groups have all been beaten
    std::vector<int> budgets;                         // for each depth from 1: what a group of the deck may cost there, and at most 3 less; empty: the budget of the room decides
    int halfDepth = 0;                                // the last depth of the first half; combat rooms seen before may come anywhere in their half; 0 = no halves
    ChapterOrders orders;
    int atOnce = 0;                                   // so many enemies stand there at once, the rest come as soon as one of them has fallen: there must be room for his men. 0 = six
    std::string lastDoor;                             // what is written on the door of the boss of a chapter that grants no rank, before he has been beaten; empty = as after it
    int hardHeal = 0;                                 // so much health does he get back who has won an elite room, a door with a risk or a fight with a veteran; the door says it
};

// Simplified Chinese texts on the doors. {health}, {rank}, {school} and {reward} are filled in by the director. `hard` is for a door behind which
// ChapterDef::hardHeal waits; it may be missing where no chapter has that.
struct DoorText { std::string rest, shop, hidden, promotion, rematch, boon, schoolBoon, elite, hard; std::vector<std::string> rankNames;
    std::vector<std::string> rankDecisions;           // by rank: what the new rank lets him decide. {guard}, {brace}, {plant}, {order} are keys that the engine fills in
};
// What the other branches provide: every enemy with his cost and the ground he needs, and the boon behaviours that exist in code.
struct RunCatalog { std::vector<std::pair<std::string, int>> threatCosts; std::vector<std::string> behaviours;
    std::vector<std::pair<std::string, std::string>> needsGround = {};       // EnemyDef::ground by enemy id, only of those who need something
    std::vector<std::string> allies = {};         // those who cost nothing, because no group has them and nobody draws them: they fight for the player. A rearguard names them
    void Add(const EnemyDef& enemy) { if (enemy.threatCost == 0) { allies.push_back(enemy.fighter.id); return; } threatCosts.emplace_back(enemy.fighter.id, enemy.threatCost); if (!enemy.ground.empty()) needsGround.emplace_back(enemy.fighter.id, enemy.ground); }
};
// What a door can warn of, and what is written on it then: "risk_three" (one more may attack at once), "risk_second_wave" (more of them
// come when half are left), "risk_veteran" (one of them is stronger). The list may be in any file of the run data.
struct RiskDef { std::string id, text; };
struct RunContent { std::vector<ChapterDef> chapters; std::vector<BoonDef> boons; std::vector<std::pair<std::string, int>> threatCosts; DoorText doorText; std::vector<RiskDef> risks;
    std::vector<std::pair<std::string, std::string>> needsGround;            // from the catalog: a group of the deck fits a room that has everything its men need
};

struct RoomChoice { std::string roomId; RoomKind kind = RoomKind::Combat; std::string rewardPreview; std::string risk = {};         // risk: a RiskDef id, or empty
    int group = -1;                                   // the group behind this door, as RunState::group will have it; -1 = the room has none
};
struct RunState { std::uint64_t seed = 0; std::string chapterId, roomId; int depth = 0; float health = 100.0f; int coins = 0; std::vector<std::string> boons, foundClues; bool active = false; std::vector<std::string> visitedRooms; bool rewardTaken = false; Tick activeTicks = 0; double pendingTicks = 0.0;
    std::string risk;                                 // of the present room
    int group = -1;                                   // the group that is fought in the present room: an index into its groups, then into the deck; -1 = none
    int orders = 0;                                   // orders left. Nothing sets it before chapter 5; the save has it
    std::vector<std::string> fallen;                  // who of his men has fallen on this run, by id: from the ferry of chapter 4 on, see EncounterDone
    bool startTaken = false;                          // the boon that is chosen before the first door
    std::vector<std::string> beats;                   // the beats he had not seen when this run began. Each is the only door on its first depth
    // Of the present room; Enter sets them anew. veteran: index into Plan().enemies of the one who knows him, or -1. won: FightWon has been
    // here. encounterWell: what the room asked for went as well as possible. extraTaken: the second choice that this gives has been made.
    int veteran = -1;
    bool won = false, encounterWell = false, extraTaken = false;
    // Whoever killed him last time is waiting for him once in this run: he has met the man, and beaten him.
    bool killerMet = false, killerBeaten = false;
    float help = 0.0f;                                // how much of the health this run began with came from the HelpingHand
    int given = 0;                                    // orders given in the present room; not in the save, for the room begins anew
    float paces = 0.0f;                               // metres on the way to the next ward of steps_ward, from room to room; BoonEffects counts them. In the save only when there are any
};
// activeTicks is the time played in that one run, hidden rooms included and pauses of over a minute left out.
// Everything about the fight in the present room that the engine has to know before it begins.
// A wave comes in `after` ticks after no more than whenLeft enemies are left. A room is not quiet while one is still to come.
struct WaveDef { std::vector<std::string> enemies; int whenLeft = 1; Tick after = 0; };
struct FightPlan {
    std::vector<std::string> enemies;                 // who stands there at the beginning: Spawns(), as far as there is room for them on the screen
    std::vector<WaveDef> waves;                       // in order: whoever waits for his turn (RoomDef::alone), those for whom there was no room, those whom a risk calls
    int extraAttackers = 0;                           // for AttackersAllowed
    int veteran = -1;                                 // index into enemies of the one who knows the hero, or -1; he has this much more health and posture
    float veteranHealth = 1.6f, veteranPosture = 1.3f;
};
struct RunSummary { std::string chapterId, killedBy; int depth = 0; bool victory = false; std::vector<std::string> foundClues; Tick activeTicks = 0;
    bool killerBeaten = false;                        // on this run he put down the man who had killed him on the one before
    float help = 0.0f;                                // RunState::help
};

// What is left of the ending. Each step stays in the save until the player has seen it to its end: see RunDirector::EndingDone.
enum class EndingStep : std::uint8_t { None, Names, Stroke, River, Home, Ship, Told };

// Kept across deaths.
struct Profile {
    static constexpr int kVersion = 3;
    Rank rank = Rank::Peasant;
    int deaths = 0, runs = 0;
    std::vector<std::string> flags, seenLines, unlockedChapters;   // flags also hold every clue ever found
    // Pending time is what passed since the last input. PlayClock decides later whether it was play or idling.
    struct ChapterTime { std::string id; double activeSeconds = 0.0, idleSeconds = 0.0, hiddenSeconds = 0.0; int attempts = 0; bool cleared = false; double pendingActive = 0.0, pendingHidden = 0.0; };
    std::vector<ChapterTime> times;
    double sinceInputSeconds = 0.0;                              // stops counting at PlayClock::kIdleAfterSeconds
    RunState run;
    RunSummary lastRun;                                          // written by Die and DefeatBoss; empty before the first run ends
    // Of any run. A room, and with it a beat, counts as seen when he has left it alive: Enter of the next room writes it, or DefeatBoss. Who
    // dies or gives up in it meets it again. FightWon writes the enemies he has beaten and the group, as "<room id>/<index>" for a group of
    // the room and "<chapter id>/<index>" for one of the deck.
    std::vector<std::string> metEnemies, seenRooms, seenGroups;
    std::vector<std::string> roster;                             // the men who answer an order, the next ones first. Nothing sets it before chapter 5
    std::vector<std::pair<std::string, int>> falls;              // how often each of them has fallen, over all runs. In the save only when somebody has
    EndingStep ending = EndingStep::None;                        // the step that comes next, or is being played. In the save only when there is one
    std::vector<std::pair<std::string, int>> bossPhasesPassed;   // by chapter id: the most phases of its boss that were ever survived
    bool HasFlag(std::string_view f) const { for (const auto& x : flags) if (x == f) return true; return false; }
    void SetFlag(std::string_view f) { if (!HasFlag(f)) flags.emplace_back(f); }
    void ClearFlag(std::string_view f) { flags.erase(std::remove(flags.begin(), flags.end(), f), flags.end()); }
};

class HATACORE_API RunDirector {
public:
    static constexpr int kFullBoatHeal = 30;                   // health for whoever has held the ferry until everybody was on board; the line under 上船 names it (DESIGN.md 5.7)
    RunDirector(const RunContent& content, Profile& profile) : content_(content), profile_(profile) {}
    // The health of the present rank, KitDef::maxHealth, without boons; and `help`, the HelpingHand of the chapter, when the player lets
    // himself be helped. Tell it before Begin and after every promotion: a run begins with both together, a rest heals up to that, and a
    // boon adds to it. They are told apart only so that somebody can speak about the help.
    void SetBaseHealth(float health, float help = 0.0f) { help_ = help > 0.0f ? help : 0.0f; baseHealth_ = (health > 0.0f ? health : 100.0f) + help_; }
    float BaseHealth() const { return baseHealth_; }                                    // with the help
    Result Begin(std::string_view chapterId, std::uint64_t seed);
    std::vector<RoomChoice> Doors() const;                       // deterministic for a given seed and depth
    Result Enter(std::string_view roomId);
    std::vector<std::string> Spawns() const;                     // enemy ids that fit the room's threat budget, or one of its groups
    int Group() const;                                           // the group of the present room, RunState::group. Where that is missing it is drawn again, which is the same one until the fight is won
    FightPlan Plan() const;                                      // Spawns() and what makes this fight special
    // The room has gone quiet: remembers whom and which group he has beaten; `fought` is false when nobody came, because he stood guard to
    // the end. After a rearguard that he has left it counts as false whatever is passed. Returns the health that a won risk or elite room gives back (ChapterDef::hardHeal), and a rearguard that has seen everybody on board (30), as far as it fits under his maximum. The caller gives it to the fighter in
    // the world, because BoonEffects copies his health into the run after every step. Asking again in the same room gives nothing more.
    float FightWon(bool fought = true);
    // The encounter of this room is over, EncounterEvent::Kind::Done. Those who stayed behind for him in a rearguard are in RunState::fallen from now on,
    // however it went and whether anybody has seen them fall. When it went well this sets its wellFlag, and for a warned village
    // there is a second choice of three after the first. A rearguard that he has left before everybody was on board is no fight won: Offers is empty.
    // Not a win: call this first, and only for somebody who has come out of the room alive, and FightWon after it once the room is quiet.
    void EncounterDone(bool well);
    void PassBossPhase(int phase);                               // he has survived this phase of the boss, 0 for the first
    // The baton, in a chapter that has ChapterOrders. HandBaton: when a fight begins and the hero stands in the world. KeepOrders: after every step of it, and once more when the room is
    // over: an order that was given is spent, and whoever fell has fallen, also when the game is closed in the middle of it. Only what is new since the last time is booked, so it may be
    // called as often as one likes, also after FightWon, which has given him one more, and also for the world of a room that he has left (Enter) or that has been put up again (HandBaton):
    // nothing of that is booked any more.
    void HandBaton(CombatWorld& world, FighterId hero);
    void KeepOrders(const CombatWorld& world);
    // The player has come to the end of this step of the ending. False when it is not the open one: nothing happens twice. The last one closes the record of the first clear.
    bool EndingDone(EndingStep step);
    std::vector<BoonDef> StartOffers() const;                    // before the first door, from chapter 2 on: one of three plain boons for nothing. Empty once taken, and in every room
    Result TakeStart(std::string_view boonId);
    std::vector<BoonDef> Offers() const;                         // three distinct eligible boons. Ask again after Take: a room can have two choices
    Result Take(std::string_view boonId);
    int Price(const BoonDef& boon) const;                        // coins that Take charges here: 0 outside a shop
    Result FindClue(std::string_view clueId);                    // the player found a clue placed in the current room; kept for good
    void SyncClues();                                            // opens hidden rooms with enough known clues; the hub calls it after MarkSeen
    RunSummary Die(std::string_view killedBy);                   // clears the run, keeps story flags and rank. Any body of the boss may be named: lastRun.killedBy is the boss, ChapterDef::bossId
    RunSummary DefeatBoss(bool spearCaught = false);             // promotes when the chapter grants a rank; Gonzo talks about a spear that was caught in this fight
    FighterDef ApplyBoons(const FighterDef& base) const;
private:
    void AddBoon(std::string_view boonId);
    const RunContent& content_;
    Profile& profile_;
    float baseHealth_ = 100.0f, help_ = 0.0f;
    int books_ = 0, book_ = 0;                                   // the batons that have been handed out; the one that counts now, 0 = none
    std::size_t booked_ = 0;                                     // so many of its fallen have been struck off the list. Of its orders RunState::given knows it
};

// Whether a run of this chapter may begin: the first one always, every other once the one before it has been cleared.
HATACORE_API bool ChapterOpen(const RunContent& content, const Profile& profile, std::string_view chapterId);
// Whether this chapter is `from` or comes after it: for whatever begins with a chapter and stays, a boon (BoonDef::fromChapterId) or a longer
// parry window (KitDef::later) or the banner (BannerDef::fromChapterId). Always true with an empty `from`; false when either of them is not loaded, as with the empty id of nobody's run.
HATACORE_API bool ReachedChapter(const RunContent& content, std::string_view chapterId, std::string_view from);
// The fighter that somebody of this rank is in this chapter: his kit, with what KitDef::later says and with his banner, if it is time for them. Whoever
// plays the game, the engine as well as a program, asks this one and not ApplyKit. Before RunDirector::ApplyBoons, which adds to it. Without a kit: `base`.
HATACORE_API FighterDef HeroFor(const RunContent& content, const FighterDef& base, const std::vector<KitDef>& kits, Rank rank, std::string_view chapterId);
// The same for an enemy who learns something later on (LaterEnemy in Ai.h): what he is in this chapter, or nullptr when he is still the one of his own file.
HATACORE_API const EnemyDef* LaterFor(const RunContent& content, const std::vector<LaterEnemy>& later, std::string_view enemyId, std::string_view chapterId);
// The boss of this chapter as this player meets him now: Worn by the parts that he has come through before (Profile::bossPhasesPassed), and whole again once the chapter has been cleared.
// `asks_ticks` of his tuning is 0 for whoever has no flag_ch3_mound_son: then he has nothing to ask.
HATACORE_API BossDef BossFor(const Profile& profile, const BossDef& def, std::string_view chapterId);
// Who is on the list of this chapter, all of them, as a run begins with it: nine, or seven. Empty where nobody takes orders.
HATACORE_API std::vector<std::string> ListOfMen(const RunContent& content, const Profile& profile, std::string_view chapterId);
HATACORE_API int FallsOf(const Profile& profile, std::string_view man);
// The last chapter grants no rank. When its boss falls for the first time an ending is open: Begin refuses every chapter until all of it has been told. The engine asks after loading a save,
// goes to EndingRoom (the id of a room, empty = the ferry) and plays the lines of EndingScene(profile.ending).
HATACORE_API bool IsLast(const ChapterDef& chapter);
HATACORE_API bool EndingOpen(const Profile& profile);
HATACORE_API std::string_view EndingScene(EndingStep step);
HATACORE_API std::string EndingRoom(const RunContent& content, const Profile& profile);
// The rooms of the ending that stand in no chapter. Whoever asks whether everything is built asks for these with the rooms of the chapter that IsLast: without them the ending goes nowhere.
HATACORE_API std::vector<std::string> EndingRooms();
// How often a run of this chapter has ended in anything but a victory, giving up included. The run that is being played does not count.
HATACORE_API int ChapterFails(const Profile& profile, std::string_view chapterId);
// What is true of this boon in the run that he is on: its description, or from chapter 2 on its laterDescription, from chapter 3 on its thirdDescription, from chapter 4 on its fourthDescription. Offers() and StartOffers() have
// it in `description` already; whoever shows the boons that he owns asks here.
HATACORE_API const std::string& BoonText(const RunContent& content, const Profile& profile, const BoonDef& boon);
// 扶一把: so much more health than his rank has, after he has fallen often in this chapter: 4 for each time after the third, at most 24,
// and nothing once it is cleared. In the first chapter it is always 0, as nobody there would tell him why. It does not ask whether the
// player wants it: that switch belongs to the settings, so the engine asks only when it is on, and gives the answer to SetBaseHealth.
HATACORE_API float HelpingHand(const RunContent& content, const Profile& profile, std::string_view chapterId);
// The first open chapter that has not been cleared. It is the one the player is working on, so the time at the ferry counts for it.
// Empty when every open chapter has been cleared.
HATACORE_API std::string ChapterInProgress(const RunContent& content, const Profile& profile);

// The first seed from this one on whose first doors lead to the room, so that a new game can always begin in the same place.
// The seed itself when none does.
HATACORE_API std::uint64_t SeedWithFirstRoom(const RunContent& content, const Profile& profile, std::string_view chapterId, std::string_view roomId, std::uint64_t seed);

// Counts time for the first-clear record: retries count, idle time and hidden rooms are kept separately. Time without
// input is held in the profile until the next input makes it play, or until the pause passes the limit and all of it is
// idle, the first minute included. All state is in the profile, so a save in the middle of a pause changes nothing.
class HATACORE_API PlayClock {
public:
    static constexpr double kIdleAfterSeconds = 60.0;
    void Tick(Profile& profile, std::string_view chapterId, double dt, bool anyInput, bool inHiddenRoom);
};

// The record of the first clear, as it stands. `seconds` is play in the chapters until each of them was cleared for the first time, with every run that failed and the time at the ferry between
// them; idle time and hidden rooms are beside it and in no sum. `complete`: every chapter is cleared and the ending has been told; from then on nothing changes it. Whoever has let a program
// play sets flag_played_by_program: that is no record of a player.
struct ClearRecord {
    struct Chapter { std::string id; double seconds = 0.0, hiddenSeconds = 0.0, idleSeconds = 0.0; int attempts = 0, fails = 0; bool cleared = false; };
    std::vector<Chapter> chapters;
    double seconds = 0.0;
    int fails = 0;
    bool ended = false, complete = false, byProgram = false;
};
HATACORE_API ClearRecord FirstClear(const RunContent& content, const Profile& profile);
HATACORE_API std::string RecordText(const ClearRecord& record);           // one line of JSON

// Every file of Content/Data/run, in the order of their names. Each may have "doorText" (only one of them), "risks", "chapters" and "boons".
// Boons are put into the order in which the catalog lists their behaviours, so it does not matter which file a boon is in.
HATACORE_API Result LoadRunContent(const std::vector<JsonValue>& files, const RunCatalog& catalog, RunContent& out);
HATACORE_API Result LoadRunContent(const JsonValue& chapters, const JsonValue& boons, const RunCatalog& catalog, RunContent& out);   // rejects enemies and behaviours missing from the catalog
HATACORE_API std::string SaveProfile(const Profile& profile);              // versioned JSON with a checksum
HATACORE_API Result LoadProfile(std::string_view text, Profile& out);      // migrates older saves, rejects corrupt or newer ones, never half-loads

}  // namespace hata
