#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Hata/Narrative.h"
#include <map>
#include "HataMarker.h"
#include "HataScreens.h"
#include "HataFlow.generated.h"

class AHataArena;
class AHataCharacter;
class AHataFighter;
class UHataSession;
class UPointLightComponent;
struct FHataFight;

namespace HataShot
{
	// Whom or what a picture of a conversation shows: somebody's face, or a thing that is looked at (then without a body).
	struct FSubject
	{
		TWeakObjectPtr<const AHataFighter> Body;
		FVector Thing = FVector::ZeroVector;
		bool bFace = false;                                      // from the front, close and low: somebody who hangs his head shows his face
		bool bLow = false;                                       // from below, with a level lens: he sits, and those who stand round him keep their heads
		double Away = 320.0;                                     // a thing: from how far, when it is shown alone
		bool bLies = false;                                      // on his back: one looks down into his face from beside his chest
		bool bFree = false;                                      // no page of text lies over the lower third, but the health of a boss is at the top: the head belongs just above the middle
		bool operator==(const FSubject& Other) const { return Body == Other.Body && Thing == Other.Thing && bFace == Other.bFace && bLow == Other.bLow && Away == Other.Away && bLies == Other.bLies && bFree == Other.bFree; }
	};
}

// A part of a scene, by the ids of its lines: from First on, and up to the one before Before.
struct FHataPart
{
	const char* First = nullptr;
	const char* Before = nullptr;
};

// The order of things: title, opening, rooms, boss, ferry, and what the player can use where. Owner: feat/game.
// It outlives the maps. AHataGameMode calls WorldReady once per map and Tick on every frame.
UCLASS()
class HATANASHI_API UHataFlow : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	enum class EStage : uint8 { Travelling, Title, Hub, Room, Night, Ending };
	enum class EAsk : uint8 { None, Title, Dialogue, Cards, Doors, Death, Promotion, Pause, Chapters, Start, Writing };
	// Something on the map the player can use by standing next to it.
	struct FSpot
	{
		EHataMarker Kind = EHataMarker::Door;
		FString Id, Prompt;
		FVector Where = FVector::ZeroVector;
		double Radius = 160.0;
		bool bFresh = true;                                      // false for people who have nothing new to say
		int32 Point = INDEX_NONE;                                // a door of the room's goal: the key has to be kept pressed there
		TFunction<void()> Use;
	};

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	void WorldReady(UWorld& World, AHataCharacter& Hero);
	void Tick(float DeltaSeconds);

	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnMilestone, const TCHAR* /*what*/, const FString& /*detail*/);
	FOnMilestone OnMilestone;                                    // for the log and the unattended runs

	EStage Stage() const { return Now; }
	EAsk Asking() const { return Ask; }                          // which screen is up
	const TArray<FHataDoor>& DoorsShown() const { return Doors; }
	const TArray<FHataCard>& CardsShown() const { return Cards; }
	const TArray<FSpot>& Spots() const { return Usable; }
	const FSpot* SpotInReach() const { return Usable.IsValidIndex(Near) ? &Usable[Near] : nullptr; }
	AHataArena* Arena() const { return Fight.Get(); }
	AHataCharacter* Hero() const { return Player.Get(); }
	bool UsingGamepad() const;
	void SkipToBoss();                                           // only for the unattended "boss" script
	static bool Wanted();                                        // false for tools that open maps to look at them
	static bool SomebodyPlays();                                 // false for programs that play, film or take pictures
	static constexpr const TCHAR* NoMap = TEXT(", no map yet: a plain place stands in");       // ends a milestone
	static FString MapOf(const FString& RoomId);                 // the map of a room, or an empty string when there is none yet

private:
	friend class UHataFlowCheck;                                 // both look at it from inside, see there
	friend class UHataTalkShots;
	friend class UHataAutoplay;                                  // only its script about damaged saves, to go back to the title
	enum class EPlace : uint8 { Title, Hub, Room, Night, Ending };

	void Travel(EPlace Place);
	void StartTitle();
	void AskTitle();
	void StartHub();
	void ArriveInHub();
	void StartRoom();
	void StartNight();                                           // the first part of the opening, in the house
	bool TellsNight() const;
	void SetOut(std::string ChapterId = {});                     // from the hub, or from the title in a new game; empty: the first chapter
	void AskFirstDoor(const std::string& ChapterId, const std::string& Gift);    // with what he has chosen to take along; empty: nothing
	void AskChapter();                                           // at the ferry's door, when more than one chapter is open
	std::vector<std::string> OpenChapters() const;
	FString SetOutWords(const std::string& ChapterId) const;
	void EnterRoom(const std::string& RoomId);
	void SpawnArena(const FHataFight& Setup, const FString& Room);
	void BeginFight();                                           // the room can be seen, and everything that has to be said before is said
	TArray<FString> SpeakersHere() const;                        // of the talks that he can hear in this room, those who have a body; for a plain place
	bool HasLeft(const FString& Who) const;                      // what he had to say in this room has sent him away for good
	TArray<FString> ComeLater() const;                           // into this room: their first words follow the line that sends the others away
	void ChangePlaces(const std::vector<const hata::LineDef*>& Talk, size_t Line);       // when one of them speaks: they are there now, and whoever has nothing more to say has gone
	// Said while the game goes on, one line after the other. Without a body the voice comes from somewhere.
	bool SayAside(const char* Scene, const hata::RunSummary& Last, AHataFighter* Mouth = nullptr, int32 Phase = 0, AHataFighter* Over = nullptr, const hata::OrderTalk* About = nullptr);
	void MakeWay();                                              // for the answer to what has just happened: nobody finishes an older speech first
	void CutShort();                                             // the line on screen: it stands there as long as it takes to read it, and no longer
	void TickAsides(float DeltaSeconds);
	void HearLine(const std::string& Sound);                      // LineDef::sound, on the moment the line begins
	void PhasePassed(int32 Phase);                               // the boss goes on to the next one: the field stands still while somebody speaks
	void Thaw();                                                 // and then moves again, also when somebody died in that very step
	// A room that asks for something besides the fight.
	void GoalSays(const hata::EncounterEvent& Event);
	void OpenGoalDoors();
	void TickGoal();
	void PrepareHousehold();
	void SendHousehold(const FVector& Door);                     // two people leave the house and go the way out
	void TickWalkers(float DeltaSeconds);
	void SayOver(const char* Scene, AHataFighter* Mouth = nullptr, TConstArrayView<const char*> Behind = {}, const hata::OrderTalk* About = nullptr);       // an answer to what has just happened, over the head of whoever gives it. Behind: scenes that are told to their end first
	void HearField();                                            // whose the banner of a boss is, and who has fallen beside him
	// HataFlowOrders.cpp: what is said about orders.
	bool HearOrders(const hata::WorldEvent& Event);              // whether the save has to know of it at once
	void OrderBarred(hata::OrderKind Kind, hata::OrderBar Bar);
	void HearBoss(AHataFighter* Body, const FString& State);
	hata::RunSummary LastFor() const;
	FString NamesOf(const std::vector<std::string>& Men) const;
	// HataFlowFerry.cpp: a room in which somebody has to stay behind.
	bool AtFerry() const;
	FVector Floor(const FVector& Where, const AActor* Only = nullptr) const;
	void PrepareFerry(bool bWon);                                // who waits there, and who will stay; when it is over already, who lies there
	void AskAtTheBoat();
	void TheyStay();
	void OneBoards(int32 Count);
	void BoatLeaves();
	void HideBoat();
	void TickFerry(float DeltaSeconds);
	FVector SeatOf(int32 Which) const;
	FVector EdgeAt(const FVector& Seat) const;
	void LayThemDown(bool bHeroToo);
	FString StateAtStake(const AHataFighter* Person) const;
	void LeavesThem();                                           // he goes on board before the others
	void FindsThem();                                            // or stays until the last one has
	// HataFlowStaging.cpp: what people do while they talk, by the line with which they do it.
	struct FPiece { TWeakObjectPtr<class UStaticMeshComponent> Part; int32 Instance = INDEX_NONE; FTransform Where; };
	bool FindPiece(const TCHAR* Mesh, const FVector& Around, FPiece& Out) const;           // the nearest thing of the map whose mesh has this in its name; the maps draw many of them at once
	AActor* TakeOut(const FPiece& Piece) const;                  // the same thing as an actor of its own, which can move
	void ShowEnemies(bool bOn);
	void ShotFalls(const std::vector<const hata::LineDef*>& Talk, TFunction<void()> Then);
	void LeansHisBanner(bool bOn);
	void MeetBefore(TFunction<void()> Then);                     // the scene room_before: a talk that the fight breaks off in its last line
	void ClimbsAway(const FString& LineId);                      // whoever has said this in passing and is not to be found here again
	void Stage(size_t Before);                                   // everything up to this line of the talk on screen
	void SeesHisBanner();
	void HoldsTheCloth();                                        // HataFlowTent.cpp, up to PullsItShut
	void SeesTheWork(double Nearer);
	void AtTheWork();
	void SheBitesItOff();
	void SmoothsIt();
	void LetsTheClothGo();
	void LiftsTheCurtain();
	void PullsItShut();
	void TickTent(float DeltaSeconds);
	void TickPole(const AHataFighter* Speaker);
	void TickHurt();                                             // HataFlowFallen.cpp: the men of a boss are his friends' brothers, not dead
	FString StandsThere(hata::FighterId Man, bool bRises = false) const;
	bool CallsTheHurt();
	void GivesTheWhisk();
	void TakesTheWhisk();
	void GetsUpFromHim();
	void SeesHisSandals();
	void SeesHisHand();
	void LetsThemCome();                                         // the one who was shot at has gone, and the fight that waited for it begins
	void PrepareTent();
	void SeeWhoIsShotAt(AHataFighter* Mouth);
	void SetTheMeeting();                                        // before the first word: he squats by his horse
	void TendsHim();
	void ToTheirPlaces();
	bool SetTheEnd();                                            // before the last talk: he sits against the pole of his banner. False: nothing here is made for that
	void KneelsByHim();
	void HearsNoMore();
	void CoversHim();
	FTransform ClothOver(const class UStaticMesh& Cloth) const;
	void BothSidesStand();
	void RankAndFile(bool bKneel);
	void AllTogether(bool bKneel);
	void AllKneel();
	void AllRise();
	void ShowAll();
	void StopsTheBrush();
	void SeesTheFlag();
	void PrepareRobe();
	void SeesTheRobe();
	void TheyStandThere();
	void CallsAcross();
	void HandsItOver();
	void TakesTheirBanner();
	void DyeHisBanner();
	// HataFlowEnding.cpp: those whom he calls by their names stand in a row before the fight; the last boss at his desk; and what comes after him, step by step.
	void PutTheRoster();
	void RosterGoes();
	bool MeetsAtTheDesk(bool bFirst);                            // the first time he sits there with her. False: no desk here
	void SheGoesBack();
	void HeStandsUp();
	void ShowDawn(int32 Step, float Seconds);                    // the light of the room, 1 being the first, where the map has more than one
	void StartEnding();                                          // the map of the step that the save holds is loaded
	void TellEnding();                                           // what comes next of it, on this map or on another one
	void EndingTold();                                           // the step has been seen to its end
	void Darken(float Seconds, TFunction<void()> Then);
	void Blink(TFunction<void()> Then);                          // black for a moment, and it is an hour later
	bool BlinksAfter(const std::string& Line) const;
	void LayPage(bool bSecond);
	void EndingCue(size_t Line);
	void TickEnding(float DeltaSeconds);
	void SetTheKeep();
	void Seat(bool bOn);
	void ToTheWindow();
	void AtTheWindow();
	void SeenAboard();
	void TheirFaces();
	void ToTheDesk();
	void KantaComes();
	void HeWritesToo();
	void SheDotsThem();
	void HisHandFalls();
	void CoatOverHim();
	void FallsAsleep();
	void ClothOverHim();
	void SetTheRiver(bool bAcross);                              // the boat at the landing and everybody round it, or on the far side and nobody
	void BoardThem(size_t Line);                                 // whoever has said everything sits in the boat
	void Rises(const TCHAR* Who);
	void ChildAnswers();
	void KaheiRises();
	void DiceLie();
	void EmptyPlace();
	void TheyLookAcross();
	void OnlyTheTwo();
	void BoatGoes();
	void LightTheHouse(const FVector& Table);
	bool LooksUpFirst(const std::string& Line);                 // the picture over an opening of which he hears only voices
	void SetTheHome();
	void SitDownAtHome();
	void BowlsOnTheTable();
	const AHataMarker* PointCalled(const TCHAR* Id, int32 Order = INDEX_NONE) const;
	AHataFighter* PutPerson(const FString& Who, const FVector& Where, double Yaw, const TCHAR* State, const TCHAR* BodyId = nullptr);
	AActor* PutMesh(const FString& Key, const TCHAR* Mesh, const FTransform& Where);     // a thing of the props or of the kit, by a name of its own; the one that had it before goes
	AActor* MoveMesh(const FString& Key, const TCHAR* Mesh, const FVector& Around, double Within, const FTransform& Where);        // the one that the map has there, or a new one
	class AHataRoomPerson* PutFigure(const TCHAR* Body, const FVector& Where, double Yaw, const TCHAR* Does);
	FVector BoatSeat(int32 Which) const;
	void LookFrom(const FVector& Eye, const FVector& Look, float FieldOfView);      // a picture that stays until somebody else is to be seen
	void DropShot();
	// With bWhenHeard the lines count as heard when the talk is over, not when it begins. A part that stops before the end does not count.
	void PlayScene(const std::vector<hata::LineDef>& Script, const char* Scene, TFunction<void()> Then, bool bWhenHeard = false, const FHataPart& Part = {});
	// Shows `Spoken` from this line on. A line with LineDef::write ends the page: he writes that, and then the talk goes on.
	void TellFrom(int32 First, TFunction<void()> Then);
	void Reveal(float Seconds, TFunction<void()> Then);          // the first look at a map; afterwards it only calls Then
	void HearOpening(const std::string& Line);                   // what is heard over black while this line is spoken; empty: it is over
	void RoomQuiet();
	void AfterFight();
	void OpenRoom();                                             // the fight is over: rewards, clues and doors
	void AskReward();
	void AskDoors();
	void PickClue(const FString& Clue);
	void PlayerDied(std::string_view Killer);
	void BossFell();
	void TellVictory(TFunction<void()> Then);                    // what the save still holds of the end of a chapter
	void OpenPause();
	void PadChanged(EInputDeviceConnectionState State, FPlatformUserId User, FInputDeviceId Pad);
	void Interact();
	void Abandon();
	void RefreshHub();
	FString ManOnTheStep(FString& Body) const;
	void PutThings(const FString& Place);                        // what stands there because of what has happened: HataBodies::Things
	std::vector<const hata::LineDef*> OfferOf(const FString& Who) const;
	void HubTalkEnds(TFunction<void()> Then);
	void PlacePerson(FVector Feet, double Yaw, const FString& Who, const TCHAR* BodyId = nullptr);
	AHataFighter* MakePerson(const FVector& Middle, double Yaw, const FString& Who, const TCHAR* BodyId = nullptr);       // BodyId: a row of Content/Data/bodies that is his only here
	void Bring(const FString& Who);
	// HataFlowPeople.cpp: where people stand, sit and go because of what is said.
	void PrepareVisitors();                                      // who walks up when the boss has fallen, made while the picture is black
	void SeeOff(size_t Line);                                    // one of them who has said everything goes his way, when somebody else goes on
	void LeaveHimAlone(const std::vector<const hata::LineDef*>& Talk);                   // when several had come: that talk is over, heard or skipped, and nobody stands there any more
	bool RanBefore(const FString& Who) const;                    // in this very room, before the game was closed
	void SendAway(AHataFighter& Who, const FVector& There, double Speed, const TCHAR* State);
	void TakeGifts(const std::vector<const hata::LineDef*>& Talk, size_t Before);        // what somebody has given him with one of the lines that have been said is in his hands now
	void RunAway(const std::vector<const hata::LineDef*>& Talk, size_t Before);          // ChapterStory::fleeLines, of the lines that have been said
	const AHataMarker* NearestDoor(const FVector& From, bool bFarthest) const;
	FString HandIn(const std::vector<const hata::LineDef*>& Talk) const;                 // who holds his hand in something he writes in this talk
	void TellAtHerSide(TFunction<void()> Then);                  // TellVictory in the room. After a boss who holds his hand the three are put beside each other first
	void LetGo(size_t Line);                                     // her last word: the hand opens
	void Kneel(bool bOn);                                        // he writes
	bool StillInside(const FString& Who) const;                  // he comes out of his door when the fight is over and he begins to speak
	bool TooLateFor(const FString& Who) const;                   // everything that he could say in this room belongs to an earlier hour: LineDef::maxDepth
	void SnuffLamp(const FVector& Where);
	bool TurnsHimself(const FString& Who) const;                 // he sits at his work: his body stays as it is, and his clip turns to whoever talks to him
	bool BackTurned(const AHataFighter* Person) const;           // ChapterStory::turnLine has not been said yet in this talk
	TOptional<FVector> SeenAs(const AHataFighter& Speaker) const;                        // the picture shows this instead of his face: his back, or the window he sits behind
	void WalkOver(const AHataFighter& To);                       // he goes to somebody who turns round to him, between two pictures
	void SitDownAt(const AHataFighter& Of);                      // and sits down at the table of somebody who has him write there
	void FallInto(int32 Point);                                  // the ground has given way: black, and he comes to himself elsewhere
	// What the "story" of the chapters says, see hata::ChapterStory.
	const hata::ChapterStory* StoryNow() const;                  // of the run that goes on or has just ended
	FString PersonOf(const FString& Speaker) const;              // who that is: several speakers can be one body
	bool WalksUp(const FString& Who) const;
	AHataFighter* BossCalled(const FString& Who) const;
	void KeepLog();
	void FollowTalk(int32 Line);                                 // turns the picture to whoever says this line
	AHataFighter* SpeakerHere(const std::vector<const hata::LineDef*>& Lines) const;       // the body on this map of somebody who speaks in them
	AHataFighter* SomebodyCalled(const FString& Who) const;
	TOptional<FVector> ThingTalkedAbout(const std::vector<const hata::LineDef*>& Lines, AHataFighter** OutFallen = nullptr) const;      // by somebody who is alone with it. The other: when it is one of those whom he has beaten
	// HataFlowFallen.cpp: the talk with one of those.
	void FindsHim(const std::string& Line, AHataFighter& Fallen);
	static bool SpeaksFor(const FString& Who, const std::string& Kind);
	AHataFighter* OneOfTheirs(const FString& Who) const;
	HataShot::FSubject Beaten() const;
	void FrameHim();
	void TickFallen(const AHataFighter* Speaker);
	void LeaveHimThere();
	AHataFighter* TalkWaiting() const;                           // who in this room has something to say
	void HearOut(TFunction<void()> Then);                        // lets him say it first
	void Frame(const HataShot::FSubject& Seen, const HataShot::FSubject& From);
	bool Cut(const HataShot::FSubject& Seen, const HataShot::FSubject& From);      // only the picture: nobody turns round for it. False when there is no room for this one
	void EndShot(float Seconds = 0.35f);
	// HataFlowPause.cpp: what one sees while the boss speaks between two phases.
	void StandForTheTalk();
	void SeeWhoSpeaks(const FString& Line, AHataFighter* Mouth);
	void SeeWhomHeCalls(float DeltaSeconds);
	void BackToTheFight();
	TArray<hata::FighterId> WhoSpeaks() const;
	void Save();
	void After(float Seconds, TFunction<void()> Then);
	TFunction<void()> Answered(TFunction<void()> Then);          // drops the answer when the map has changed in the meantime
	const AHataMarker* MarkerOf(EHataMarker Kind) const;
	void AddSpot(EHataMarker Kind, const FString& Id, const FString& Prompt, const FVector& Where, double Radius, TFunction<void()> Use, bool bFresh = true);
	void PutLamp(EHataMarker Kind, const FVector& Where);
	void ClearSpots();
	void Say(const TCHAR* What, const FString& Detail = FString()) const;
	FString RankName(hata::Rank Rank) const;

	UHataSession& Session() const;
	UHataScreens& Screens() const;

	TWeakObjectPtr<AHataArena> Fight;
	TWeakObjectPtr<AHataCharacter> Player;
	UPROPERTY(Transient)
	TArray<TObjectPtr<AHataMarker>> Markers;
	UPROPERTY(Transient)
	TArray<TObjectPtr<AHataFighter>> People;                     // the bodies at the Npc markers
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> Lights;                           // show where something can be used
	hata::Fighter Standing;                                      // what the bodies of the people present
	TMap<FString, std::vector<hata::LineDef>> Talks;             // hub conversations by the person who holds them
	TSharedPtr<class FHataInputWatch> Watch;
	TArray<FSpot> Usable;
	TArray<FHataDoor> Doors;
	TArray<FHataCard> Cards;
	FString Shown;                                               // the prompt on screen
	int32 Near = INDEX_NONE;
	int32 World = 0;                                             // counts maps
	std::map<std::string, uint64> Seeds;                         // by chapter: of the run whose first doors were shown and that has not begun
	EStage Now = EStage::Travelling;
	EPlace Next = EPlace::Title;
	EAsk Ask = EAsk::None;
	TWeakObjectPtr<class ACameraActor> Shot;
	TWeakObjectPtr<class AHataNight> Night;
	HataShot::FSubject ShotSeen, ShotFrom;
	double ShotSide = 0.0;                                       // see HataShot::SideOf
	TWeakObjectPtr<const AHataFighter> ShotWith;                 // the one with whom he speaks from this side
	std::vector<const hata::LineDef*> Spoken;                    // the conversation on screen
	int32 SpokenNow = 0;                                         // which of its lines
	TWeakObjectPtr<AHataFighter> TalkPartner;
	TWeakObjectPtr<AHataFighter> Voice;                          // whose mouth moves
	TWeakObjectPtr<AHataFighter> TalkFallen;                     // one of those whom he has beaten, and who speaks with him now
	FString FallenPose;                                          // what he does meanwhile; empty while the rules say it
	bool bFallenLies = false, bByHim = false;                    // the other one: Sakichi has knelt down beside him
	TOptional<FVector> TalkThing;                                // what this conversation is about: a clue, or the thing at a Look marker
	HataShot::FSubject AskedSeen, AskedFrom;                     // what ShotSeen and ShotFrom were before the picture was varied, see Frame
	int32 Cuts = 0;                                              // in this talk
	int32 ShotSettles = 0;
	float GetsUp = 0.0f;                                         // so long he is still getting to his feet: pictures are made for where his head will be
	FVector ShotHead = FVector::ZeroVector;                      // where the head was that the picture shows
	bool bTalkDue = false;                                       // somebody in this room waits to be spoken to
	bool bTold = false;                                          // what this room is about has been told while he stood in it
	bool bOver = false;                                          // the fight of this map is decided
	struct FAside { FString Id, Speaker, Text; TWeakObjectPtr<AHataFighter> Mouth; std::vector<const hata::LineDef*> Marks; std::string Sound; TWeakObjectPtr<AHataFighter> Over; std::string Scene; };      // Marks: the scene that counts as told with it. Over: whose head it stands above
	TArray<FAside> Asides;                                       // still to be said
	TWeakObjectPtr<AHataFighter> AsideMouth;                     // who says the one on screen
	FString AsideSaid;                                           // its id, when he has nothing more to say after it
	float AsideFor = 0.0f, AsideAge = 0.0f;                      // seconds that it still stands there, and that it has stood there
	float FrozenFor = 0.0f;                                      // the field stands still between two phases, for so long at least
	bool bFrozen = false, bPaused = false;                       // bPaused: the two have been put apart for it, see StandForTheTalk
	bool bLooksUp = false;                                       // see LooksUpFirst
	TWeakObjectPtr<AHataFighter> PauseVoice;
	float PauseCall = 0.0f;                                      // seconds until one sees those to whom he speaks
	FRotator PauseView = FRotator::ZeroRotator;                  // where the player looked in the fight, and what the stick meant
	int32 Knocking = INDEX_NONE;                                 // the point at which the key is kept pressed
	struct FWalker { TWeakObjectPtr<AHataFighter> Body; TArray<FVector> Way; int32 At = 0; float Wait = 0.0f; double Speed = 0.0; FString State; bool bHousehold = true; };
	TArray<FWalker> Walkers;                                     // one household at a time is on the road
	struct FWaits { TWeakObjectPtr<AHataFighter> Body; double Yaw = 0.0; FVector From = FVector::ZeroVector; int32 Seat = 0; float Age = 0.0f; };
	TArray<FWaits> Queue, Aboard;                                // for the boat, and in it
	TArray<FVector> Places;                                      // of the queue
	struct FFallen { TWeakObjectPtr<AHataFighter> Body; bool bSpeaks = false; };
	TArray<FFallen> AtStake;                                     // the two who have stayed, when the bank is quiet
	TArray<TWeakObjectPtr<AActor>> Boat;                         // the hull first, then who poles it
	FVector BoatAt = FVector::ZeroVector, BoatOut = FVector::ForwardVector;               // where one goes on board, and where it goes
	double BoatSpeed = 0.0, BoatWay = 0.0;
	bool bBoatLeaves = false, bLeftFirst = false, bFound = false;                         // the third: that picture has been shown
	std::vector<const hata::LineDef*> LeftWords;                 // what is said over black when he has left them
	size_t Staged = 0;                                           // so many lines of `Spoken` have been acted
	TMap<TWeakObjectPtr<AHataFighter>, FString> Poses;           // what one of the People does instead of what he always does there
	bool bSeenSo = false;                                        // a cue has made the picture for this line itself
	TOptional<FVector> LooksAt;                                  // what is to be seen while this line is said, and not the one who says it
	double LooksFrom = 900.0;                                    // and from how far, cm
	TWeakObjectPtr<AActor> Leaning;                              // his own banner, as the map shows it
	TOptional<FVector> PoleAt;                                   // see SetTheEnd
	FVector PoleFaces = FVector::ForwardVector;
	TArray<hata::FighterId> Hurt;                                // of the men of the field, whoever has been struck down
	TMap<hata::FighterId, int64> StruckAt;                       // the step in which he was seen to fall: the rules count no further for a dead man
	bool bSitsAtPole = false, bKneelsAtPole = false, bHoldsItOut = false, bHasTheWhisk = false;
	float StepsBack = 0.0f;                                      // seconds in which he still gives way to somebody who sinks to the ground before him
	bool bHeldForHim = false;                                    // a talk has been broken off by a shot, and nobody fights until the other one has gone
	float HeldFor = 0.0f;
	struct FStitches { TWeakObjectPtr<class USkeletalMeshComponent> Skin; TWeakObjectPtr<AActor> Whose, Needle, Thread; FVector Stitch = FVector::ZeroVector; double Low = 1.0e9; bool bBitten = false; };
	TArray<FStitches> Sewing;                                    // everybody here who has a needle
	struct FTent                                                 // where the one who talks sews, and the curtain at the door
	{
		TWeakObjectPtr<AHataFighter> Sews, Shuts;                // Shuts: who turns round to the curtain now
		TWeakObjectPtr<AActor> Curtain;
		FVector Stitch = FVector::ZeroVector, Along = FVector::ForwardVector, Across = FVector::RightVector;      // Along: from there to where he kneels. Across: where she looks
		FTransform Hangs = FTransform::Identity;                 // the curtain, as the map has it
		float Drawn = 0.0f, DrawnTo = 0.0f;                      // 1: pulled aside
		bool bFarEnd = false;                                    // it is fixed at the end of its mesh with the higher number
		double ShutsYaw = 0.0;
	} Tent;
	TArray<TWeakObjectPtr<class AHataRoomPerson>> Ranks;
	int32 RedOnHim = 0;                                          // frames for which the rolled banner is looked for in the hands of RedIn
	TWeakObjectPtr<AHataFighter> RedIn;
	TMap<FString, TWeakObjectPtr<AHataFighter>> Visitors;        // see PrepareVisitors
	bool bOneHasLeft = false;                                    // of those who came after the boss
	TArray<TWeakObjectPtr<AHataFighter>> SeenOff;                // and who that was: nothing that is said brings them back
	TOptional<FTransform> StoodAt;                               // before he sat down to write
	TArray<TWeakObjectPtr<AHataFighter>> Household;              // their two bodies
	TArray<FVector> Households;                                  // the doors of those who wait until it is clear
	FString Leaving;                                             // who leaves the ferry when the talk on screen is over
	TArray<FString> SharedPlaces;                                // people whose names contain one of these share one body at the ferry
	TMap<FString, TWeakObjectPtr<AActor>> Things;                // by their flag
	double LeftAt = 0.0;                                         // when the way to this map began
	bool bAnswerDue = false, bKeysRead = false;                  // nobody of those whom he has called has answered yet; the boss has said that he reads him
	TArray<TWeakObjectPtr<AHataFighter>> Roster;                 // see PutTheRoster
	// Where the ending stands, on this map.
	struct FEnding
	{
		std::string Room;                                        // for which this map was loaded; empty: the ferry
		bool bSeated = false, bWalks = false, bWide = false, bSails = false, bGreeted = false;    // he sits at the desk; he goes home on his own feet; one picture for several lines; the boat is on its way; what is said on the way home has begun
		FVector Desk = FVector::ZeroVector, Window = FVector::ZeroVector, Into = FVector::ForwardVector, Side = FVector::RightVector;      // Into: from the window into the room. Side: from him to her
		double Half = 30.0, Long = 60.0, Top = 30.0;             // of the desk, cm
		FVector Landing = FVector::ZeroVector, Out = FVector::ForwardVector, Aside = FVector::RightVector, Hull = FVector::ZeroVector;     // Out: over the river. Hull: amidships, on the bottom
		TArray<TWeakObjectPtr<AActor>> Sails;                    // everything that goes with the boat
		TMap<TWeakObjectPtr<AHataFighter>, int32> Seats;         // who will sit where
		TSet<TWeakObjectPtr<AHataFighter>> Backs;                // who looks away from the room while he speaks
		FVector Pile = FVector::ZeroVector;                      // the top of the pile with the rope
		double Books = 0.0;                                      // so far the highest thing on the desk stands above its board
		double Edge = 110.0;                                     // from the middle of the landing to the water
		float Fog = 0.0f;                                        // as the map has it
		double Speed = 0.0;
		float Stays = 0.0f, Fades = 0.0f;                        // the step has been told: so long its last picture is still to be seen, and in so many seconds it gets black. Not a timer, which would go on behind the pause menu
		TArray<FVector> Path;                                    // of her who goes with him
		float PathDue = 0.0f;
		std::vector<const hata::LineDef*> Greeting;              // said on the way, and heard only when the step is over
	} Ends;
	int32 HeardOrder = 0;                                        // of his orders in this room, the last to which the men of the boss have listened
	bool bSpearCaught = false;                                   // Gonzo's, by a post, at some time in this fight
	bool bDark = true;                                           // this map has not been shown yet
	bool bNightTold = false;                                     // the part of the opening that happens in the house has been seen
	bool bHushed = false;                                        // the sounds of the room wait until the opening has reached them
	bool bAway = false;                                          // the game is not in front
	bool bPadGone = false;                                       // the gamepad that was played with has been switched off
};
