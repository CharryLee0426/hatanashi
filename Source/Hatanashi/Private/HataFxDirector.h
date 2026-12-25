#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HataArena.h"
#include "Hata/Encounter.h"
#include "HataFxCloth.h"
#include "HataFxSheets.h"
#include "HataFxWatch.h"
#include "HataFxDirector.generated.h"

class APlayerController;
class UDecalComponent;
class UHataFxCamera;
class UHataFxLibrary;
class UHataFxSound;
class UMaterialInstanceDynamic;
class UMeshComponent;
class UPointLightComponent;
class UPoseableMeshComponent;
class UStaticMeshComponent;

// Turns what the arena reports into sound, light and movement. UHataFeedback spawns one for each map. It only reads the fight.
UCLASS(NotPlaceable, NotBlueprintable, Transient)
class AHataFxDirector : public AActor
{
	GENERATED_BODY()

public:
	AHataFxDirector();
	void Setup(UHataFxLibrary* InLibrary);
	void Attach(AHataArena* InArena, const FString& RoomId);
	void SeesAsHe(hata::FighterId Foe);                                  // the tour: its camera is his, and this is the one he has locked on to. To be called again as they move
	bool ClothHangs(int32 Prop, float& Yaw) const;                       // how the cloth of this banner hangs; false, and Yaw as it was: nobody shows it
	// What an EncounterDirector has reported in the step that has just been done; see UHataFeedback::Encounter.
	void OnEncounter(const hata::EncounterEvent& Event, const std::vector<hata::PointDef>& Points, const hata::VolleyRound& Round);
	void SayLine(const FString& Cue);        // what a line of the story brings with it: without a place, or from behind whoever listens
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UHataFxSound* Sound() const { return Audio; }
	UHataFxCamera* Camera();
	int32 ParticlesWritten() const { return Sheets.Written(); }
	int32 ParticlesLost(EHataSheet Sheet) const { return Sheets.Lost(Sheet); }
	double LastTickMs() const { return TickMs; }
	float Exposure() const;                  // luminance times this is what the picture shows, 1 is white; 0 without a picture
	int32 FireCount() const { return Fires.Num(); }
	void SetShown(bool bShown, bool bLights = true);     // for measuring: hidden, it draws nothing and does nothing
	void FindFires();                        // looks for fire baskets again; the tour places its own

private:
	friend class AHataFxTour;
	struct FTrack
	{
		int32 Warned = -1, Swung = -1, Wound = -1, Ground = INDEX_NONE;     // the first three hold the number of an attack
		int32 WindupTicket = 0, StateTicket = 0;
		FString State;
		FVector Grip = FVector::ZeroVector, Tip = FVector::ZeroVector, Place = FVector::ZeroVector, Sweep = FVector::ZeroVector;     // Sweep: which way the weapon last moved
		FVector Round = FVector::ZeroVector;                                 // the axis around which this swing turns
		float SampledAt = -1.0f, TrailFrom = 0.0f, Walked = 0.0f, MarkSince = 0.0f, GlintAt = 0.0f, Clear = 1.0f;     // Clear: strength of the glint
		FVector LaneFrom = FVector::ZeroVector;                              // where a charge begins
		float LaneYaw = 0.0f, LaneLeft = 1.0f, LandsAt = 0.0f;              // LaneLeft: the share of his run that was still to come there
		hata::Phase Phase = hata::Phase::Idle;                               // at the end of the last frame
		bool bPlaced = false, bLies = false, bWentOff = false;               // bLies: he went Down, so he does not fall again when he dies. bWentOff: the big gun, in this state
		int32 Hissed = -1;                                                   // the attack for which the line of a gun was called final
		float WispDue = 0.0f;
		hata::Tick StateAt = 0;                                              // when State began
	};
	struct FGround { TObjectPtr<UDecalComponent> Decal; TObjectPtr<UMaterialInstanceDynamic> Look; hata::FighterId Owner = hata::kNoFighter; float Strength = 0.0f; bool bKept = false; FVector4f Lies = FVector4f(0.0f, 0.0f, 0.0f, 0.0f); };       // Lies: where its bed was measured
	struct FShot { hata::ProjectileId Id = 0; FVector At = FVector::ZeroVector, Way = FVector::ForwardVector; float Z = 135.0f; int32 Arrow = INDEX_NONE; bool bSeen = true, bBall = false, bRope = false; };
	struct FArrow { TObjectPtr<UStaticMeshComponent> Mesh; float FreeAt = 0.0f; };
	struct FFire { FVector At; float Scale = 1.0f, Base = 0.0f, Seed = 0.0f, Embers = 0.0f; TWeakObjectPtr<class ULocalLightComponent> Light; bool bOwnLight = true; };
	struct FBurst { TObjectPtr<UPointLightComponent> Light; float From = 0.0f, Until = -1.0f, Candela = 0.0f; };
	struct FWarning { hata::FighterId Who; hata::Telegraph Kind; bool bGun = false; };     // bGun: this line is final, whatever the telegraph says
	struct FPot { int32 Id = 0; TObjectPtr<UStaticMeshComponent> Mesh; FVector At = FVector::ZeroVector; float Turn = 0.0f, FromZ = 0.0f, ToZ = 0.0f; bool bSeen = true, bPlaced = false; };
	struct FFuse { int32 Id = 0, Ticket = 0; float Sparks = 0.0f; bool bSeen = true; };
	struct FMuzzle { FVector At, Way; float Reach = 0.0f, Due = 0.0f; };                   // a shot of a volley that is still to come
	struct FStaged { hata::Hazard Ground; hata::Tick Born = 0; };                          // a lane that only the picture knows
	struct FLater { float Due = 0.0f; TFunction<void()> Do; };                              // what follows a moment later: the second blow of a bell, the next clods
	// The rope of a catcher, from his left hand to the knot of its loop: it flies, it holds somebody, or it falls and is hauled in.
	struct FRope
	{
		hata::FighterId Owner = hata::kNoFighter, Caught = hata::kNoFighter;
		hata::ProjectileId Shot = 0;
		TObjectPtr<UStaticMeshComponent> Noose;
		TArray<TObjectPtr<UStaticMeshComponent>> Parts;
		FVector Hand = FVector::ZeroVector, Knot = FVector::ZeroVector, Way = FVector::ForwardVector;
		float Since = 0.0f, Floor = 0.0f;
		bool bWhirls = false, bFlies = false, bHolds = false, bFalls = false, bSeen = false;
	};
	struct FStraw { FVector At; float Due = 0.0f, Until = 0.0f; };                          // it burns and crackles
	// A banner that stands in the ground, falls or lies there. Id: of the prop; Leans: which way it goes when it is struck.
	struct FStandard
	{
		int32 Id = 0;
		hata::FighterId Bearer = hata::kNoFighter;                          // nobody: it is the one of the field
		TObjectPtr<UStaticMeshComponent> Mesh;
		FVector Foot = FVector::ZeroVector, Leans = FVector::ForwardVector;
		float Yaw = 0.0f, Since = 0.0f, Struck = -10.0f, Fell = -1.0f, Loose = -1.0f, FlapDue = 0.0f, Metres = 0.0f, Pressed = 0.0f;      // Since: driven in. Loose: given up. Metres: of its circle. Pressed: how much the circle helps, 0 to 1
		float Degrees = 0.0f;                                               // of the latest blow
		bool bLies = false, bBurnt = false, bLeaves = false;                // bLeaves: he has it with him again, so it goes as soon as nobody would see it go
		bool bBlack = false;                                                // that of a field, and its lord is the last boss
		// Its cloth, HataFxCloth.cpp. Swings: until then it may go round fast. EdgeAt: when one last saw its side. Third, Opens: a place besides those of the camera that has to be seen, and how much. Flies: its ties are cut
		TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;
		FHataSail Sail;
		FHataCloth Shape;                                                   // how wide and how high it hangs
		FVector Third = FVector::ZeroVector;
		FHataTurn Turn;
		FHataTold Told;
		float Swings = 0.0f, LookDue = 0.0f, EdgeAt = 0.0f, Opens = 0.0f, HelpedAt = -10.0f, Before = 0.0f, Flies = 0.0f, Turned = 0.0f;      // Before: how it hung when it was planted, that of the field with its front to the reader. Turned: degrees in the last picture
		bool bWatched = false, bHelps = false, bSieve = false;              // bSieve: it lets the camera see through
	};
	// What feet, poles and spears have left on the ground: pressed grass, trodden earth, a furrow. One decal each, lit like the ground itself.
	struct FTrodden { int32 Key = 0; TObjectPtr<UDecalComponent> Decal; TObjectPtr<UMaterialInstanceDynamic> Look; float Shown = 0.0f, Fades = 1.0f; bool bKept = false; };
	struct FTuft { TWeakObjectPtr<class UInstancedStaticMeshComponent> Group; int32 Instance = 0; FVector2f At = FVector2f::ZeroVector; };       // of grass that a banner can press down
	struct FBent { int32 Tuft = 0, Banner = 0; FTransform Stands; FVector From = FVector::ZeroVector; float Due = 0.0f; bool bDown = true, bDone = false; };       // From: the foot of the pole
	struct FBeat { hata::FighterId Drummer = hata::kNoFighter; hata::Vec2 At; hata::Tick Fell = 0, Until = 0; float Metres = 14.0f, Trickle = 0.0f, Since = 0.0f, Period = 1.0f; int32 Steps = 0; };       // Since: when it fell, in seconds. Period: from one foot to the other and back
	struct FSway { float Share = 0.0f, Degrees = 0.0f; FQuat Rests = FQuat::Identity, Put = FQuat::Identity; bool bHears = false; };       // of a man with a drum in his ears
	struct FThrown { TObjectPtr<UStaticMeshComponent> Mesh; FVector Velocity = FVector::ZeroVector, Axis = FVector::ForwardVector; FQuat Stood = FQuat::Identity; float From = 0.0f, Spin = 0.0f, Half = 0.0f, Ground = 0.0f; bool bLies = false, bWreck = false; };       // Half: how high its middle lies when it lies. bWreck: it stands, falls over and is gone
	struct FShaken { TWeakObjectPtr<UStaticMeshComponent> Piece; FRotator Rests = FRotator::ZeroRotator, Put = FRotator::ZeroRotator; float From = 0.0f, Odd = 1.0f, Degrees = 5.0f; };      // something he wears, and how it hangs when nothing shakes it
	struct FRun { hata::FighterId Who = hata::kNoFighter; int32 Ticket = 0, Swing = 0; FVector Last = FVector::ZeroVector; float Next = 0.0f, Stride = 0.0f, Foot = 1.0f; bool bSeen = false; };     // a charge that is heard for as long as it lasts. Next, Stride: centimetres to the next cloud and to the next step
	struct FBlaze { int32 Id = 0, Place = 0; FVector At = FVector::ZeroVector; float Radius = 1.0f, SmokeDue = 0.0f; bool bSeen = true; };

	// What the arena reports
	void OnHit(const FHataHit& Hit);
	void OnPhase(AHataFighter* Body, const hata::Fighter& Fighter);
	void Fall(const hata::Fighter& Fighter);                             // the trunk of a dead man reaches the ground
	void OnMechanic(AHataFighter* Body, const FString& State);
	void OnShot(const hata::Projectile& Shot, bool bStopped);

	// Every frame
	void PlayWarnings();
	void Follow(const hata::Fighter& Fighter, FTrack& Track, float DeltaSeconds);
	void FollowWindup(const hata::Fighter& Fighter, FTrack& Track);
	void DrawTrail(const hata::Fighter& Fighter, FTrack& Track);
	void DrawWarning(const hata::Fighter& Fighter, FTrack& Track, int32& MarkSlot);
	void DrawLane(const hata::Fighter& Fighter, FTrack& Track);
	void DrawSign(const hata::Fighter& Fighter, const FTrack& Track, int32& MarkSlot);      // the light on the blade of the one who strikes next
	bool EdgeOf(const hata::Fighter& Fighter, FVector& From, FVector& To, FVector& Sag) const;       // of that blade; Sag: how far it curves out in its middle
	void Walk(const hata::Fighter& Fighter, FTrack& Track, float DeltaSeconds);
	void FollowShots(float DeltaSeconds);
	void FollowBoons(float DeltaSeconds);
	void TendFires(float DeltaSeconds);

	// Guns, fire pots and dangerous ground: HataFxGround.cpp
	void Forget();                                                       // of the last room
	void FollowGround(float DeltaSeconds);
	void Announce(const TArray<FHataFxNews>& All);
	void AnnounceThing(const FHataFxNews& One);
	void DrawGround(const hata::Hazard& Ground);
	void DrawGunner(const hata::Fighter& Fighter, FTrack& Track, float DeltaSeconds);        // his match and his line
	void DrawFuse(const hata::Fighter& Fighter, float DeltaSeconds);     // of a pot that is still in his hand
	void Ember(const FVector& At, float Heat, float Phase, float DeltaSeconds);
	bool SocketOf(hata::FighterId Who, FName Socket, FVector& At) const; // on what he has in his hands
	void DrawCannon(const hata::Fighter& Fighter, FTrack& Track, float DeltaSeconds);
	void FollowPots(float DeltaSeconds);
	void FollowFuse(const hata::Prop& Prop, const FVector& End, USceneComponent* Body, float DeltaSeconds);
	void FollowBlazes(const std::vector<hata::Hazard>& Hazards);
	void FollowBeat(const TArray<FHataFxNews>& News);
	void FollowScore();
	void TimeSlowed();
	bool IsGun(const hata::MoveDef* Move) const;
	void Fire(const hata::Fighter& Fighter);
	void FireLane(const FHataFxNews& News);
	void Muzzle(const FVector& At, const FVector& Way, float Scale);
	void Powder(const FVector& At, const FVector& Way, int32 Count, float Size, float Speed, float Life, float Opacity, bool bBlack, float Floor, float Rise = 26.0f);
	void Explode(const FVector& At, float Metres, bool bClay);
	void Splinter(const FVector& At, int32 Count, float Size, float Floor, float Speed);
	void Glow(const FVector& At, float Size, float Strength, FLinearColor Colour, float Share = 0.0f);
	void MakeScorches();
	void Scorch(const FVector& At, float Metres);
	float GroundAt(hata::Vec2 At, float Clear = 0.6f) const;             // the height of the floor there, also under a thing that is `Clear` metres wide to each side
	FLinearColor BedOf(const FVector& Middle, float Yaw, float HalfLength, float HalfWidth) const;     // the ground under a shape, as "Bed" in GROUND_COLOUR of import_fx.py wants it
	float NearPlayer(const FVector& At, float Metres = 14.0f) const;     // 1 beside him, 0 farther away than that
	FVector Heard(const FVector& At) const;                              // the same direction, near enough for a warning to be heard at its full strength

	// The town, the bell, the slope and the mound: HataFxTown.cpp
	void ForgetTown();                                                   // of the last room
	void FollowTown(float DeltaSeconds);
	void Afterwards(float Seconds, TFunction<void()> Do);
	void StateOfTown(const hata::Fighter& Fighter, const FString& State);        // what a state of chapter 3 looks like
	bool OnTownEncounter(const hata::EncounterEvent& Event, const hata::PointDef* Point);     // false: it is none of these
	FVector Crossing(const hata::Fighter& Target, const hata::Fighter* Attacker, const FVector& Usual) const;
	void Parried(const FHataHit& Hit, const hata::Fighter& Target, const hata::Fighter* Attacker);
	void BreakShelf(const FVector& Foot, float Metres, float Floor);
	void Pages(const FVector& At, const FVector& Way, int32 Count, float Speed, float Floor);
	void Heave(const FVector& Foot, float Metres);                       // the earth lifts
	void Sift(const FVector& From, float Metres, float Yaw, float Floor, float Strength);        // dust comes down from a beam so many metres long
	static bool BellNear(const UWorld* World, const FVector& Place, double Within, FTransform& Frame, FBox& Box);      // the bell that hangs nearest, and its mesh's own size
	FTransform BeamOver(const FVector& Place) const;                     // of the bell that hangs here, or of whatever is overhead. Scale X: its length in metres
	void TendRopes(float DeltaSeconds);
	void Crackle(const FVector& At, float Seconds);
	FRope* RopeOf(hata::FighterId Owner, bool bNew);
	void LayRope(FRope& Rope, float Slack, float Wave);
	void LoseRope(FRope& Rope);

	// Banners, the drum, Higaki, men who change sides, the boat: HataFxRed.cpp
	void ForgetRed();                                                    // of the last room
	void FollowRed(float DeltaSeconds);
	bool StateOfRed(const hata::Fighter& Fighter, const FString& State);         // what a state of chapter 4 looks like; false: it is none of these
	bool ManOfTheField(const hata::Fighter& Fighter, const FString& State);      // he sits down, stands up, turns round: seen and heard here, one man after the other
	bool OnRedEncounter(const hata::EncounterEvent& Event, const hata::PointDef* Point);
	bool AnnounceRed(const FHataFxNews& One, float Floor);               // a banner or a cart; false: it is none of these
	void BannerIsHit(FStandard& Banner, hata::FighterId By, float Floor);
	void BannerBurns(const FHataHit& Hit);
	void FollowField();
	void FollowStandards(float DeltaSeconds);
	void FollowDrums(float DeltaSeconds);
	void FollowRuns(float DeltaSeconds);
	void FollowPhaseMusic();
	void FollowBoat();
	void Beaten(const hata::Fighter& Drummer);                           // the beat falls and is heard
	void FollowShaken();
	FVector BoneOf(const hata::Fighter& F, FName Bone, const FVector& Otherwise) const;
	FVector ShoulderOf(const hata::Fighter& F, bool bLeft) const;
	void Jolt(const hata::Fighter& Man, bool bHeard, float Degrees);     // what he wears and does not hold jumps on him
	void Stamps(const hata::Fighter& Man, bool bLeft, float Strength);   // his foot comes down
	void SwayMen(float DeltaSeconds);                                    // whoever has the drum in his ears goes from one foot to the other in time with it
	void Low(const FVector& At, const FVector& Way, int32 Count, float Size, float Opacity, FLinearColor Colour, float Floor, float Delay = 0.0f, float Stay = 1.0f);      // Dust that is no ball: long, flat, close to the ground, and dark where no sun falls
	void Strips(const FVector& At, const FVector& Way, int32 Count, float Size, FLinearColor Colour, float Floor);      // torn off a cloth
	void OffSkin(const FVector& Skin, const FVector& Way, float Floor, float Strength);
	float LitAt(const FVector& At) const;                                // 1 in the sun, less in the shade of something
	UStaticMeshComponent* Throw(const TCHAR* Path, const FTransform& From, const FVector& Velocity, const FVector& Axis, float Spin, float Half);
	void FollowThrown(float DeltaSeconds);
	void BreakCart(const FVector& Foot, float Metres, float Floor);
	void PutOnGround(TArrayView<FVector> Places) const;
	void RunsOut(const FVector& Foot, float Metres, float Strength, float Stalks, float Floor);      // dust that runs out to all sides, low over the ground
	void Trod(int32 Key, int32 Kind, const FVector& Foot, float Metres, float Progress, float Strength, float Fades);
	void LookForGrass();                                                 // of a room, once
	float GrassAt(const FVector& Middle, float Half) const;              // in a square around it: 0 bare ground, 1 all grass
	void BendGrass(int32 Banner, const FVector& Foot, float Metres);     // it goes down from the pole to the edge, and up again when nobody holds the banner any more
	void FollowGrass();
	FVector DrumOf(const hata::Fighter& Drummer) const;                  // the middle of its skin
	FStandard* StandardOf(int32 Id);
	FStandard& Raise(int32 Id, hata::FighterId Bearer, const FVector& Foot, float Yaw);
	UStaticMeshComponent* PutThing(const TCHAR* Path);
	bool CallsForThePole() const;                                        // the next circle of Higaki is the widest there is
	void KeepCloth(const UStaticMesh& Mesh);                             // loads what DressCloth needs for it
	void DressCloth(FStandard& One);
	struct FHataWatch { const AHataFighter* Him = nullptr; const AHataFighter* Locked = nullptr; FVector Eye = FVector::ZeroVector, Shows = FVector::ZeroVector; };      // Eye: his camera. Shows: that of this picture, which may still be on its way there
	int32 SeenByAll(TArray<FHataSeen>& Out, FHataWatch& From) const;     // him first; which of them he fights, 0 = nobody, INDEX_NONE = the camera is not his
	void FollowCloth(FStandard& One, float DeltaSeconds);
	void RunsRound(const FVector& Foot, float Metres, bool bBegins);
	void KnowWater();
	void CountCloth();                                                   // -HataClothCount: in how many pictures of a fight a cloth lies between the camera and him or whom he fights
	void CountSign(const FHataCloth& Cloth, const FVector& Eye, TConstArrayView<FHataSpot> Spots);      // and in how many of those in which it helps him one could read that off it
	void TellCloth();                                                    // and says it at the end of a room

	// Orders and their shots, breath, dust and paper of the keep: HataFxLast.cpp
	struct FLastVolley { hata::FighterId Who = hata::kNoFighter; hata::Tick Given = 0; hata::Vec2 At, Aim; int32 Rounds = 0; };      // an order for a volley whose shots are still to come
	void ForgetLast();                                                   // of the last room
	void FollowLast(float DeltaSeconds);
	bool StateOfLast(const hata::Fighter& Fighter, const FString& State);        // what a state of chapter 5 looks like; false: it is none of these
	void VolleyFalls(const FLastVolley& One, bool bSecond);
	void Gust();
	void OnOrderBarred(hata::OrderKind Kind, hata::OrderBar Bar);

	// Building blocks
	void Sparks(const FVector& At, const FVector& Way, int32 Count, float Speed, float Strength, FLinearColor Colour, float Stay = 1.0f);
	void Dust(const FVector& At, const FVector& Way, int32 Count, float Size, float Opacity, FLinearColor Colour, float Floor, float Delay = 0.0f, float Stay = 1.0f);     // Stay shortens its life
	void Scraps(const FVector& At, const FVector& Way, int32 Count, int32 Shape, float Size, FLinearColor Colour, float Floor, float Speed = 260.0f);
	void Blood(const FVector& At, const FVector& Way, float Damage, float Floor);
	void Flash(const FVector& At, int32 Shape, float From, float To, float Life, float Strength, FLinearColor Colour);
	void Burst(const FVector& At, float Glare, float Seconds, FLinearColor Colour);
	void Shake(const FVector& Way, float Cm, float Degrees, float Zoom, float Seconds);
	void Rumble(float Heavy, float Light, float Seconds);
	void Hurt(float Strength);
	void Stain(const FVector& At, float Metres, FLinearColor Colour, float Strength, float Dull = 0.35f);      // Dull: ink and blood shine, earth does not
	UMaterialInstanceDynamic* Shape(hata::FighterId Owner, int32 Kind, const FVector& Middle, float Yaw, float HalfLength, float HalfWidth, float Aspect, float Progress, float Locked, FLinearColor Colour, float Strength, float Passed = 0.0f);
	UStaticMeshComponent* NewArrow();
	void GhostOf(const AActor& Body, const FVector& Feet);

	FVector Feet(const hata::Fighter& Fighter) const;
	FVector Chest(const hata::Fighter& Fighter) const;
	float Height(const hata::Fighter& Fighter) const;
	FVector InSight(const FVector& At, const hata::Fighter& Body) const;      // the same place, but in front of this body for the camera
	bool BehindPlayer(const FVector& Eye, const FVector& At) const;
	bool WeaponOf(const hata::Fighter& Fighter, FVector& Grip, FVector& Tip) const;
	FVector LeftHand(const hata::Fighter& Fighter) const;
	bool LastPhase() const;                                              // of the boss of this room
	void Stage(const hata::BrainMemory* Of) { Rehearsed = Of; }             // the tour has no brains: what its boss would remember
	const hata::BrainMemory* Leader() const;                             // what the boss remembers whose bar is shown; null without one
	const hata::BrainMemory* Rehearsed = nullptr;
	FString SurfaceAt(const FVector& Feet) const;
	const hata::Fighter* Player() const { return Arena.IsValid() ? Arena->PlayerState() : nullptr; }
	APlayerController* Controller() const;

	UPROPERTY(Transient) TObjectPtr<UHataFxLibrary> Library;
	UPROPERTY(Transient) TObjectPtr<UHataFxSound> Audio;
	UPROPERTY(Transient) TObjectPtr<UHataFxCamera> CameraFx;
	UPROPERTY(Transient) TArray<TObjectPtr<UMeshComponent>> Ghost;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> GhostLooks;
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Kept;                 // the materials of the ground shapes, which plain structs cannot hold, and the banners of chapter 4 before anybody plants one

	TWeakObjectPtr<AHataArena> Arena;
	TSharedPtr<class FHataExposure, ESPMode::ThreadSafe> Film;
	FHataSheets Sheets;
	TMap<hata::FighterId, FTrack> Tracks;
	TArray<FGround> Grounds;
	TArray<FShot> Shots;
	TArray<FArrow> Arrows;
	TArray<FFire> Fires;
	TArray<FBurst> Bursts;
	TArray<FWarning> Warnings;
	TArray<TWeakObjectPtr<UMeshComponent>> Warded;
	FHataFxWatch Watch;
	FHataFxCalls Calls;
	FHataFxBeat Beat;
	TArray<FPot> Pots;
	TArray<FFuse> Fuses;
	TArray<FMuzzle> Muzzles;
	TArray<FStaged> Staged;
	TArray<FBlaze> Blazes;
	TMap<int32, float> Floors;                                           // of ground and things, by their number
	UPROPERTY(Transient) TArray<TObjectPtr<UDecalComponent>> Burnt;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> BlazeLight;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> Earth;                   // the ground of this map itself, without anything that stands on it
	TArray<FBox> Decks;                                                  // and what is low and broad enough on it to be stood on: verandas, slabs
	FString Score;                                                       // the piece that keeps time with this fight
	FHataFxScore Blades;                                                 // the piece of this phase of a boss whose blades fall by a score
	hata::Tick BladesAt = -1;                                            // when it was last compared with the fight
	hata::Tick SlowTill = -1;                                            // after a perfect dodge the fight runs slowly for a moment, the sound card does not
	FHataFxGuard Guarded;                                                // the guard of the player as it was when it went up
	TArray<FLater> Later;
	TArray<FRope> Ropes;
	TArray<FStraw> Straws;
	TArray<FVector> Threads;                                             // stones with a red thread
	TArray<FStandard> Standards;
	TArray<FTrodden> Trodden;
	TMap<FIntPoint, float> Grass;                                        // by square metres
	TArray<FTuft> Tufts;
	TArray<FBent> Bent;
	float BentDue = 0.0f;
	TArray<FBeat> Beats;
	TArray<FShaken> Shaken;
	TArray<FRun> Runs;
	TArray<FThrown> ThrownOff;
	TMap<hata::FighterId, FSway> Sways;
	TMap<hata::FighterId, int32> DrumBeats;                              // since the last three strokes of each drummer
	FVector SunWay = FVector::ZeroVector;                                // towards it; zero: there is none
	FHataFxField FieldNews;
	TArray<FLastVolley> Volleys;
	TArray<FVector> BallsMet;                                            // whom the shots of an order have met in this frame, and where
	TMap<hata::FighterId, float> Breaths;                                // when whoever lies there breathes next
	TWeakObjectPtr<class AHataCharacter> Orders;                         // who says that an order cannot be given
	float SiftDue = 0.0f, LeafDue = 0.0f;
	bool bGust = false, bPapers = false, bKeep = false;                  // the wind has come; the floor is covered with leaves; this room is inside the keep
	FString Phases;                                                      // the piece of this phase of a boss who has no beat
	hata::Tick TurnsAt = -1;                                             // when the last man turned round, and how many had done so then
	int32 TurnsBefore = 0;
	float BurntAt = -10.0f, BoatDue = 0.0f;
	struct FClothCount { int32 Pictures = 0, Between[3] = {}, Half[3] = {}, Hidden[3] = {}, InHim = 0; float Longest = 0.0f, Lasts = 0.0f; };      // of him, of whom he fights, of either. Between: a fifth of the body lies behind it. Half: half of it. Hidden: half of it, and the sieve does not show it. Longest: seconds. InHim: his own hangs in his head or his trunk
	struct FSignCount { int32 Helps = 0, Reads[2] = {}, Thin[2] = {}, Out = 0, Edge = 0; float InTalks = 0.0f; };      // [0] with the hole of a wall, [1] with its own. InTalks: degrees that cloth turned before the camera of a talk
	TArray<FBox> Waters;                                                 // the water of this room: no dust rises there
	FClothCount Clothed[2];                                              // as it was before it turned and opened, and as it is
	FSignCount Signs;
	hata::FighterId TourSees = hata::kNoFighter;                         // SeesAsHe
	float ThreadDue = 0.0f, PacedAt = -10.0f, FellAt = -10.0f;           // PacedAt: his last step that was counted. FellAt: when the ground gave way
	FVector Fell = FVector::ZeroVector;                                  // and where
	int32 NextStaged = -1, GlowsShown = 0, GlowSlot = 0, NextBurnt = 0;
	bool bScorched = false;                                         // one of them has been used
	FRandomStream Random;
	FString Room, Bare = TEXT("mud");                                    // Bare: what the ground of this room is made of, as a key of "footstep"
	hata::FighterId Marked = hata::kNoFighter;
	FVector GhostAt = FVector::ZeroVector;
	float GhostGone = 1.0f, AshDue = 0.0f, WispDue = 0.0f, Now = 0.0f;
	double TickMs = 0.0, EventMs = 0.0;                                 // what the events of the rules cost is counted with the tick that follows them
	struct FTimed { double& Sum; const double Began = FPlatformTime::Seconds(); ~FTimed() { Sum += (FPlatformTime::Seconds() - Began) * 1000.0; } };
	float WardSince = 0.0f, WardGlow = 0.5f;
	FLinearColor WardColour = FLinearColor::Black;
	bool bWarded = false, bAshes = false, bShown = true, bRedReady = false;
	int32 MarksShown = 0;
};
