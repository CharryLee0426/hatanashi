#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Hata/Combat.h"
#include "HataBodies.h"
#include "HataFighterVisual.generated.h"

class AHataArena;
class FHataAnimBody;
class FHataAnimKit;
class UAnimSequence;
class USkeletalMeshComponent;
class UStaticMeshComponent;
struct FHataAnimClip;
struct FHataAnimHeld;
struct FHataAnimRequest;

// The body of a fighter: mesh, weapon and animation. Owner: feat/anim. The arena calls it; it never changes the fight.
UCLASS()
class HATANASHI_API UHataFighterVisual : public USceneComponent
{
	GENERATED_BODY()

public:
	// DefId is a fighter id such as "player" or "enemy_archer". Rank matters for the player only.
	void Setup(const FString& DefId, hata::Rank Rank);
	// Called once per rendered frame with the state after the latest core step. Alpha is how far time has moved to the next step.
	void Present(const hata::Fighter& Fighter, const FString& MechanicState, float Alpha);
	void BreakMask();
	void Speak(bool bNow) { Spoke += bNow && !bSpeaks ? 1 : 0; bSpeaks = bNow; }       // the mouth moves until it is told to stop
	// Where the blow came from that this fighter has just met; the next flinch, stagger or fall goes away from it.
	void StruckBy(const FVector& Attacker) { Striker = Attacker; bStriker = true; }
	// Whether the next light blow meets a fire pot that lies in front of him: then he kicks it. Asked when the blow begins.
	void Kicks(bool bOn) { bPotAhead = bOn; }
	// The player kneels down and writes, for as long as his page is open; then he gets up again. Without the clip, and in a fight, nothing happens.
	void Writes(bool bOn);
	// The player puts his sword away for a talk, in forty ticks: a flick to the side, and then it is in the sheath at his belt and his hands are empty. He
	// listens, and speaks while Speak() says so. False: he takes it out again in twenty. A blow, his own or somebody else's, finds it in his hand and ends this.
	// bAtOnce leaves both ways out, for when nobody sees it: under a black picture, or before he is shown for the first time.
	// The answer: whether he has a sheath to put it into. The pole of chapter 1 and the spear of chapter 2 he sets down beside him, as he does anyway when
	// he has been left alone for a while, only at once.
	bool Rests(bool bOn, bool bAtOnce = false);
	// Beside somebody who sits or lies there, his sword in its sheath on the ground at his right. It is put away first if it has to be, and when this ends
	// he stands, and draws only if Rests() does not hold. Writes() goes on from there, and he writes on his knees with the sword where it lies.
	bool Kneels(bool bOn, bool bAtOnce = false);
	// Somebody has given him this, and from now on he stands there with it in his hand and his sword in its sheath, until the first blow. False: there is
	// no pose for it, and whoever gives it to him has to hang it on him. Comes at once: somebody who is given something is not seen while he takes it.
	bool Holds(const FString& Mesh);
	// He is told something, and does not stand there with a hand on his hip meanwhile.
	void Attends(bool bOn) { bAttends = bOn; }
	// And the other way round: he gives away what he wears or a clip has put into his hand, and from this moment on it is not seen on him any more. False: he
	// has nothing of the kind.
	bool LetGo(const FString& Mesh);
	bool HatLies() const;                                        // he has struck off the red one, and it has come down beside him
	bool AtRest() const { return Resting == ERest::Stands || Resting == ERest::Kneels || Resting == ERest::Writes || Resting == ERest::Puts; }       // the sword is away
	// World position of the weapon's tip and grip, for trails and sparks.
	bool WeaponLine(FVector& OutGrip, FVector& OutTip) const;
	// One of the things he carries or a clip has put into his hands, wherever it is at the moment, by the name of its mesh; nullptr while it is
	// not seen. For smoke, sparks and light on the real thing: its own X runs along it, see the script that made it.
	const UStaticMeshComponent* Thing(const TCHAR* Mesh) const;
	void LetThrough(const FVector& Eye, const FVector* Past);                      // his banner rolled up, when it is in the way of a look at that place; nullptr: there is none
	// Where his chest is on the screen; a man who falls ends up a good metre from his capsule.
	FVector Trunk() const;

private:
	friend class AHataAnimReview;

	// What the body is doing, as far as pictures are concerned. A change of Clip or Serial starts a blend.
	struct FChoice
	{
		const FHataAnimClip* Clip = nullptr;      // nullptr while walking or running, which mixes several clips
		const FHataAnimClip* Above = nullptr;     // and what he does from the loins up while he walks
		float AboveFrame = 0.0f;
		float Frame = 0.0f;
		int32 Serial = 0;
		float Blend = 6.0f, HeadStart = 0.0f;
		bool bOrder = false;                      // Above is what counts, and what it has in its hands is seen; the legs only carry it
	};

	// What he does with his sword because of a talk, in this order: HataFighterRest.cpp.
	enum class ERest : uint8 { Drawn, Sheathes, Stands, Kneels, Writes, Puts, Rises, Draws };

	UStaticMeshComponent* Attach(const TCHAR* Mesh, FName Bone, const FTransform& At, const TCHAR* Folder = TEXT("Props"));
	const UAnimSequence* Load(const FHataAnimClip* Clip);
	const UAnimSequence* Fetch(const FHataAnimClip& Clip);           // the clip alone, without the things in it
	// What Setup does, in parts: Become does some of them once more.
	static USkeletalMesh* MeshOf(const FHataBody& One, bool& bOutBorrowed);
	void Inhabit(USkeletalMesh& Mesh);
	void Arm(const FString& DefId, bool bBorrowed);
	void Disarm();
	void LoadClips(const hata::Fighter& Fighter);
	void LoadStance();
	void Prepare(const FHataAnimClip* Clip);
	const FHataAnimClip* Own(const TCHAR* Suffix) const;
	const FHataAnimClip* Side(const FHataAnimClip* Clip) const;       // the same clip, turned round for those who stand the other way round
	const FHataAnimClip* StateClip(const FString& State) const;
	const FHataAnimClip* Says(const FString& State) const;
	TArray<FString> StatesShown() const;           // every state that looks like something on this body
	const hata::CombatWorld* FightWorld();
	bool LastPhaseOfBoss();
	const hata::Fighter* InStepWith(const hata::Fighter& Fighter, const FString& MechanicState);
	bool Grips(const hata::Fighter& Fighter);
	bool GoesHome(const hata::Fighter& Fighter, bool bSign, float Ticks);
	float WordsAge(const FHataAnimClip& Clip, float Ticks);
	void SetOff();                                  // which foot goes first, when he begins to walk
	FString SeenState(const hata::Fighter& Fighter, const FString& MechanicState);
	void Clear();
	void RestIn(const FString& Room);               // people stand differently in some rooms, see FHataBody::Rooms
	void ReadEvents(const hata::Fighter& Fighter, const FString& MechanicState, float Ticks);
	FChoice Choose(const hata::Fighter& Fighter, const FString& MechanicState, float Alpha, float Ticks);
	FChoice ChooseMove(const hata::Fighter& Fighter, float Time, float Ticks);
	float Seek(const hata::Fighter& Fighter, const FHataAnimClip& Clip, float Time, float Share, bool bBegins, float Ticks);       // HataFighterSweep.cpp
	float SignAge(float Ticks);
	void Light(const hata::Fighter& Fighter, const FString& MechanicState, float Ticks);
	float Leap(const hata::Fighter& Fighter, const FChoice& Choice, float Ticks);
	void Walk(FHataAnimRequest& Request, bool bGuard, float Ticks);
	double Heading(const hata::Fighter& Fighter, float Ticks);
	void FindGround(FHataAnimRequest& Request) const;
	void ShowBow(const hata::Fighter& Fighter, const FChoice& Choice);
	void GiveWay(const hata::Fighter& Fighter, const FChoice& Choice, bool bHolds, float Ticks);       // HataFighterFork.cpp
	bool AtTalk(FChoice& Choice, float Ticks);       // HataFighterRest.cpp, as are the two below
	void Turn(ERest To, float Age = 0.0f);
	void LoadTalk();
	void Carry(const hata::Fighter& Fighter, float Ticks);        // HataFighterBanner.cpp
	void PutBack(const FHataAnimClip* Next);
	void CarryField(const hata::Fighter& Fighter, const FString& MechanicState, float Ticks);       // the one that stands in the field, as far as it is on somebody's back
	static bool Commands(const hata::Fighter& Fighter);        // HataFighterOrders.cpp, as are the two below
	void HoldWhisk(const hata::Fighter& Fighter, float Ticks);
	bool Orders(const hata::Fighter& Fighter, FChoice& Choice, float Time, float Ticks);
	const hata::Prop* PostAhead(const hata::Fighter& Fighter);        // HataFighterCaught.cpp, as are the six below
	const FHataAnimClip* StuckAfter(const FHataAnimClip* Clip) const;
	float StandsBack(const hata::Fighter& Fighter, const FChoice& Choice, float Ticks);
	void Caught(const hata::Fighter& Fighter, const FChoice& Choice, float Ticks);
	void HandBack();
	void LetFall(UStaticMeshComponent* Piece);
	void Fall(float Ticks);
	FString KeepState(const hata::Fighter& Fighter, const FString& Told);        // HataFighterKeep.cpp, as are the six below
	const FHataAnimClip* RisesFrom() const;
	bool AsHeIsKept(const hata::Fighter& Fighter, const FString& MechanicState, float Time, FChoice& Choice) const;
	const FHataAnimClip* Opened(const hata::Fighter& Fighter, const FHataAnimClip* Clip) const;
	void Breathe(FHataAnimRequest& Request, const FString& MechanicState, float Ticks);
	void Become(const hata::Fighter& Fighter, const FString& MechanicState);
	void Foresee();
	bool Wears(const TCHAR* Mesh) const;            // his row says so, or it belongs to how he fights
	bool OfHisOwn(FChoice& Choice) const;           // what the rules have no word for
	void Dress(const hata::Fighter& Fighter, const FString& MechanicState, float Ticks);        // HataFighterDress.cpp, as are the three below
	void DropHat(float Ticks);
	double FloorUnder(const FVector& Place, double Feet) const;
	bool ChangesSides(FChoice& Choice, const FString& MechanicState) const;
	void LookForRival(float Ticks);
	void DropMask(float Ticks);
	void Face(float DeltaSeconds, bool bSpeaking);
	const AActor* Opponent() const;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Laid;  // what he has laid down for good, FHataAnimKit::Leaves
	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMesh>> Later;        // the bodies that he will have, FHataBody::Becomes
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Main;          // right hand
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Off;           // left hand
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> DrawnBow;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Arrow;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BrokenMask;    // two halves, on their way to the ground or lying there
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> LostHat;       // the red one, once he has struck it off
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<const UAnimSequence>> Sequences;

	TWeakObjectPtr<AHataArena> Arena;               // whose world FightWorld gives
	// What the review of the animations has instead of an arena: a world, whoever strikes with one breath there, and whom he fights.
	const hata::CombatWorld* StageWorld = nullptr;
	TArray<hata::FighterId> StageBodies;
	TWeakObjectPtr<const AActor> StageFoe;
	TSharedPtr<FHataAnimBody> Solver;
	TSharedPtr<FHataAnimKit> Kit;                   // the same weapons, and whatever a clip takes up or lays down
	const FHataAnimHeld* MainHeld = nullptr;
	const FHataAnimHeld* OffHeld = nullptr;
	FHataBody Row;                                  // what Content/Data/bodies says about him
	FString Id, Style;
	bool bPlayer = false, bCivilian = false;

	bool bFresh = true;                             // nothing has been shown yet
	FChoice Shown;
	hata::Phase LastPhase = hata::Phase::Idle;
	hata::Tick LastPhaseTick = 0, LastHitstop = 0, LastStartup = 0;
	float GripsUntil = -1.0f, LetGoAt = -1.0f;       // ticks of the recovery: until when somebody was in the hand, and when he was not any more
	float ShortAt = -1.0f, ShortFrom = 0.0f;        // the tick of the wind-up in which the core has cut it short, and the frame he was in; -1: it has not
	float LastHealth = 0.0f;
	FString LastState;
	int32 PhaseSerial = 0;
	float PhaseAge = 0.0f, StateAge = 0.0f, CalmAge = 0.0f, Clock = 0.0f;
	const FHataAnimClip* Named = nullptr;           // the clip of his mechanicState, for how long already, and how long nothing holds him any more
	float NamedAge = 0.0f, FreeAge = 1000.0f;
	float NamedBehind = 0.0f;                       // ticks for which a blow has held him since, see SignAge
	struct FSought { float Frame = 0.0f, Tick = 0.0f, Shown = -1.0f; double Turn = 0.0; float Turned = 0.0f; bool bPassed = false, bMet = false; };       // where and when the blade goes by him, what is seen, by how many degrees he turns to him to the left, how much of that he has done, whether it has gone by and met him
	FSought Sought;                                 // of a sweep, see Seek
	float SignedTo = 0.0f;                          // the frame of the wind-up in which this blow began, because the blade was up already
	bool bPotAhead = false, bKicking = false;
	bool bInStep = false;                           // he strikes with somebody else's blow
	const FHataAnimClip* Homeward = nullptr;        // the blow out of which he is coming although the rules have ended it, and how far he is; see GoesHome
	float HomeAt = 0.0f;
	int32 HomeSerial = 0;
	FVector HomeFrom = FVector::ZeroVector;         // where he stood when it was ended
	bool bReaches = false;                          // his sword still sticks in the ground, and he is on his way to it
	bool bWrites = false;
	ERest Resting = ERest::Drawn;
	bool bRests = false, bKneels = false, bGiven = false, bRestAtOnce = false;
	bool bAttends = false, bWhisk = false;          // bWhisk: what he has been given is the whisk and not the banner
	bool bHit = false;                              // somebody's blow has met him since the last look; to lose health is not enough, that also happens on loading
	float RestAge = 0.0f;                           // ticks since he began with it
	int32 RestSerial = 0;
	float WroteAge = -1.0f;                         // ticks since he began, or since he laid the brush down; -1: neither
	float Lead = 0.0f;                              // the light on his sleeves
	float Ribs = 0.0f;                              // how much of a breath is seen of one who lies there
	float Leapt = 0.0f, LeapWant = 0.0f;          // see Leap
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> PoleSieve;                              // see LetThrough
	bool bPoleStands = false, bPoleGiven = false, bPoleLies = false;               // his banner: in the field, given up there, on the ground
	FTransform PoleAt = FTransform::Identity;
	float DropAge = 1000.0f;                        // ticks since it was struck down while he had nothing else to do
	float AwayAge = 1000.0f;                        // ticks since he began to put the whisk back into his belt
	bool bHadThings = false, bHadWhisk = false, bPutAway = false;       // he may plant or give orders; he has the whisk; both are put away for the rest of a fight
	bool bPoleGone = false;                         // his banner stood in the field when it was put away
	int32 RunsInRow = 0;                            // of Higaki: the third in a row is another one than the first
	bool bHasField = false, bMenSit = false;        // the banner of the field is on his back; he has told his men to sit down
	FTransform FieldAt = FTransform::Identity;      // where it stood last
	float TakesAge = 1000.0f, SitsAge = 1000.0f, RisesAge = 1000.0f;       // ticks since he took it, since he told them, and since he may get up from his knee
	bool bBreaksOff = false;                        // this blow has ended long before its clip: the rest is a blend and no jump
	bool bFriend = false, bAside = false;           // he fights for the player, or is about to; he is out of the fight at the moment
	bool bBare = false, bSwaps = false;             // the red hat is off; it goes off or on in the answer that he gives now
	bool bSinks = false, bStoodUp = false;          // he stood when he was told to sit; he stands already when he is told to get up
	FTransform HatFrom = FTransform::Identity;
	FVector HatTo = FVector::ZeroVector;
	float HatAge = 1000.0f, RivalAge = 0.0f;        // ticks since it left his head, and since he looked who is nearest
	bool bRivalOfFriend = false;                    // that was while he was on the player's side
	TWeakObjectPtr<const AActor> Rival;             // whom he has before him, when that is not the player
	const FHataAnimClip* Reaction = nullptr;        // a short answer inside a stance: blocked, parried, braced
	float ReactionAt = 0.0f;
	FVector MaskFrom = FVector::ZeroVector, MaskTo = FVector::ZeroVector;
	float MaskAge = 0.0f;
	bool bFromBehind = false;
	FVector Striker = FVector::ZeroVector;
	bool bStriker = false;                          // set since the last look
	FVector2D FlinchFrom = FVector2D::ZeroVector;
	float FlinchAge = 1000.0f;
	FVector LastPlace = FVector::ZeroVector, Velocity = FVector::ZeroVector;
	bool bWalking = false;
	float StridePhase = 0.0f, Pace = 0.0f, Stalled = 0.0f, HaltSpeed = 0.0f;       // smoothed speed; ticks without a step; how fast he was before he stood
	double StrideWay = 0.0;                         // where he walked in the last frame, against where he looks
	FVector Sway = FVector::ZeroVector, SwaySpeed = FVector::ZeroVector;            // of the hips over the feet after a halt, in cm and ticks
	double Yaw = 0.0, DodgeTwist = 0.0;
	float Given = 0.0f;                             // centimetres by which the catcher's fork has slid through his fists, see GiveWay
	// The spear in the post: whether it is in, and where; by how many centimetres the shaft has run through his hands and by how much it is turned in them; by how many degrees he has turned
	// to it; how far before his place his front hand is, in centimetres; and the shaft that has been moved, with where the clip has it. See HataFighterCaught.cpp.
	struct FFast { bool bIn = false; FVector At = FVector::ZeroVector; float Slid = 0.0f, Aims = 0.0f; FQuat Bent = FQuat::Identity; double Hands = 0.0; TWeakObjectPtr<UStaticMeshComponent> Moved; FTransform Usual = FTransform::Identity; };
	FFast Fast;
	float Backs = 0.0f;                             // centimetres by which he stands behind his place because of it
	struct FFall { TWeakObjectPtr<UStaticMeshComponent> Piece; FTransform From, To; FVector2D Ends = FVector2D::ZeroVector; float Takes = 1.0f, Age = 0.0f; };
	TArray<FFall> Falls;                            // what he had to let go of and is not on the floor yet; all of it is in Laid
	double LookYaw = 0.0, LookPitch = 0.0;
	TSet<FString> Missing;                          // moves without a clip that were already reported
	bool bSpeaks = false, bFaceMoves = false;       // the second: the materials move lids and lips at the moment
	int32 Spoke = 0, SpokeBefore = 0;               // how many times he has begun to speak, and how many it was when his last words began; see WordsAge
	float Hung = 0.0f, HungFor = 0.0f;              // ticks by which his last words are behind their clock because he waits in them, and for how long he has waited
	bool bHangs = false, bHeard = false;            // he still waits; his first line has begun
	float BlinkIn = 0.0f, BlinkAge = 1.0f, Asleep = 0.0f;          // seconds until the next blink, and since the last one began
	float Syllable = 1.0f, SyllableTime = 0.2f, Loud = 0.0f, Mouth = 0.0f;
	FQuat HeadAtRest = FQuat::Identity;             // of the bone, in the space the body was modelled in
};
