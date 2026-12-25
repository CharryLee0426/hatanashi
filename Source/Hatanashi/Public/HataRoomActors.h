#pragma once
// Actors that Tools/Editor/build_rooms.py places in the maps. The maps store only these and engine actors.
#include "CoreMinimal.h"
#include "Engine/SkyLight.h"
#include "GameFramework/Actor.h"
#include "HataRoomActors.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

// Many copies of a few meshes in one actor: fences, trees, grass, props and the unseen walls around a room.
UCLASS()
class HATANASHI_API AHataRoomScatter : public AActor
{
	GENERATED_BODY()

public:
	AHataRoomScatter();

	// Adds one instanced component that is saved with the map. CullMetres 0 means never culled.
	UFUNCTION(BlueprintCallable, Category = "Hatanashi")
	UInstancedStaticMeshComponent* AddGroup(FName GroupName, UStaticMesh* Mesh, const TArray<FTransform>& Where, const TArray<UMaterialInterface*>& Materials,
		FName CollisionProfile, float CullMetres, bool bShadow, bool bVisible);

	// The ferry changes with the chapters: what is marked with "from" or "until" in SourceArt/rooms/hub.json is only there in these chapters. 0 means no limit.
	// A map opens as it is in the first chapter. Whoever opens it says which chapter it is.
	UFUNCTION(BlueprintCallable, Category = "Hatanashi", meta = (WorldContext = "WorldContext"))
	static void ShowChapter(const UObject* WorldContext, int32 Chapter);
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	int32 FromChapter = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	int32 UntilChapter = 0;
	// And it is only there when all of these flags of the story are set and none of those: asked once, on entering, like the people of a room (AHataRoomPerson).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TArray<FString> Needs;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TArray<FString> Blocks;
	void ShowWith(const TArray<FString>& Pretended);        // as if these flags were set as well

private:
	void ShowIn(int32 Chapter);
	void Show(bool bThere);
	void Decide();
	int32 Now = 1;                                          // the chapter it was last told
	TArray<FString> AsIf;                                   // and the flags it was told to pretend
};

// A fire: the visible flames plus a light that flickers. The light is the only thing that ticks.
UCLASS()
class HATANASHI_API AHataRoomFire : public AActor
{
	GENERATED_BODY()

public:
	AHataRoomFire();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Hatanashi")
	TObjectPtr<UStaticMeshComponent> Flames;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Flicker = 0.25f;     // share of the brightness that comes and goes
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Seed = 0.0f;
	void Dim(float InShare);   // how much of its light is left when morning comes (AHataRoomDawn)

private:
	float FullIntensity = 0.0f, Share = 1.0f;
};

// A file of soldiers that walks past without end. Each of them is a still mesh that is exchanged for the next pose of the stride a few times a second
// (SourceArt/rooms/scripts/room_kit_march.py), so forty of them cost less than one that is animated. Who reaches the end of the way starts again at
// its beginning; both ends lie where nobody sees them. Nothing touches them, and nothing can happen to them.
UCLASS()
class HATANASHI_API AHataRoomMarch : public AActor
{
	GENERATED_BODY()

public:
	AHataRoomMarch();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// Way: points on the ground in the actor's space. Poses: one stride, all with the same materials. Starts: how far along the way each man begins, in cm.
	UFUNCTION(BlueprintCallable, Category = "Hatanashi")
	void AddFile(const TArray<UStaticMesh*>& InPoses, const TArray<float>& Starts, float Phase, bool bShadow);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TArray<FVector> Way;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Speed = 120.0f;               // cm a second. The feet only stand still on the ground at the speed the poses were made for
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float StrideSeconds = 1.0667f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	bool bLeaves = false;               // nobody begins again at the start of the way: the file gets thinner until the last one has gone
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TArray<FString> Needs;              // flags of the story, as with the people
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TArray<FString> Blocks;
	void ShowWith(const TArray<FString>& Pretended);

private:
	FTransform At(float Along, int32 Man) const;

	// One entry for all men who walk in step: their component, their poses one after the other in Poses, and where they start in Starts.
	UPROPERTY(VisibleAnywhere, Category = "Hatanashi")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Files;
	UPROPERTY(VisibleAnywhere, Category = "Hatanashi")
	TArray<TObjectPtr<UStaticMesh>> Poses;
	UPROPERTY(VisibleAnywhere, Category = "Hatanashi")
	TArray<float> Phases;
	UPROPERTY(VisibleAnywhere, Category = "Hatanashi")
	TArray<float> Begins;
	float Time = 0.0f;
	float Length = 0.0f;
	TArray<float> Runs;                 // way behind each point of Way
};

// Light from the painted sky. The renderer looks at the dome (a material with "Is Sky") all the time. A capture of its own would stop the game
// for 90 to 140 ms, and on a machine that sees the map for the first time the sky may not be drawn yet: every shadow would stay black.
// While a map opens it looks at the whole dome in every frame, so that the light is there with the first frame that draws the sky. After that
// it does a slice of the work per frame, which is cheaper and more than fast enough for a sky that stands still.
UCLASS()
class HATANASHI_API AHataRoomSky : public ASkyLight
{
	GENERATED_BODY()

public:
	AHataRoomSky();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	float Opening = 0.0f;      // seconds until it is content with slices
};

// One light of a room in which morning comes: "dawn_1" and so on in the "light" of SourceArt/rooms/<id>.json, with everything that a step may change.
USTRUCT(BlueprintType)
struct FHataRoomLight
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float SkyNits = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float SkyCap = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FLinearColor SkyHorizon = FLinearColor::Black;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FLinearColor SkyZenith = FLinearColor::Black;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FLinearColor SkyGlow = FLinearColor::Black;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float SkyScale = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float SunLux = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float SunTemperature = 6500.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float SunPitch = -30.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float SunYaw = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float FogDensity = 0.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FLinearColor FogLuminance = FLinearColor::Black;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	FLinearColor FogGlow = FLinearColor::Black;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Exposure = 0.0f;              // the middle of what the eye gets used to, in EV
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Warmth = 6500.0f;             // white balance
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	float Lamps = 1.0f;                 // how much of the lamps and fires is left

	// Brightness by ratio and not by difference: from a night to a morning it grows a thousandfold, and the eye wants equal steps of it.
	static FHataRoomLight Between(const FHataRoomLight& From, const FHataRoomLight& To, float Share);
};

// Morning comes while one fights: every part of the fight with the last boss has its own light (ARCHITECTURE.md 14.1). There is one in the maps whose room file has "dawn_1" and more steps.
// The map opens in the light of the first step.
UCLASS()
class HATANASHI_API AHataRoomDawn : public AActor
{
	GENERATED_BODY()

public:
	AHataRoomDawn();

	// Glides to the light of this step, 1 being the first, and stays there. Whoever knows which part of the fight it is calls it, as often as he likes: the step that is there or on its way is left alone.
	// A number beyond the last step means the last one. Seconds 0 changes the light at once, for a room that is opened in the middle. Nothing happens in a room without steps.
	UFUNCTION(BlueprintCallable, Category = "Hatanashi", meta = (WorldContext = "WorldContext"))
	static void Show(const UObject* WorldContext, int32 Step, float Seconds = 2.5f);
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TArray<FHataRoomLight> Steps;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TObjectPtr<AActor> Dome;            // the painted sky
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TObjectPtr<AActor> SkyLight;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TObjectPtr<AActor> Sun;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TObjectPtr<AActor> Fog;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hatanashi")
	TObjectPtr<AActor> Look;

	int32 Current() const { return Step; }
	const FHataRoomLight& Now() const { return There; }

private:
	void Glide(int32 InStep, float InSeconds);
	void Apply(const FHataRoomLight& Light);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Sky;
	TArray<TPair<TWeakObjectPtr<class ULightComponent>, float>> Lamps;           // and how bright each burns by night, also the sheets of light that carry the tag "Lamp"
	TArray<TPair<TWeakObjectPtr<class URectLightComponent>, float>> Panes;       // walls of paper, and how much of the sky before them each gives to the room
	FHataRoomLight Before, There;
	int32 Step = 1;
	float Passed = 0.0f, Seconds = 0.0f, HalfRange = 0.25f;
};
