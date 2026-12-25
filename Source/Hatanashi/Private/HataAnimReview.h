#pragma once
// A workshop for the animations. It never runs in the game: start it with
//   UnrealEditor Hatanashi.uproject "/Engine/Maps/Entry?game=/Script/Hatanashi.HataAnimReviewGameMode" -game -RenderOffscreen
//     -HataAnim=sheets|warnings|fights|people|mask|measure -HataAnimOut=<folder> [-HataAnimOnly=<wildcards; for measure keep, banner ... or some of its people, "duelist,genkei 1">]
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "Hata/Ai.h"
#include "HataAnimReview.generated.h"

class AHataFighter;
class FHataAnimKit;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
struct FHataAnimClip;

UCLASS(NotBlueprintable)
class AHataAnimReviewGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AHataAnimReviewGameMode();
	virtual void StartPlay() override;
};

UCLASS(NotBlueprintable, NotPlaceable)
class AHataAnimReview : public AActor
{
	GENERATED_BODY()

public:
	AHataAnimReview();
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FView
	{
		FVector From, At;
		float Fov = 30.0f;
	};
	struct FStage;                          // a core world with the actors that show it
	struct FToldState
	{
		FString State;
		const FHataAnimClip* Clip = nullptr;
	};

	bool LoadData();
	const hata::FighterDef* DefOf(const FString& Id) const;
	void BuildRoom();
	AHataFighter* Spawn(const FString& Id, hata::Rank Rank, const FVector& Place, double Yaw);
	void Shoot(const FView& View, const FString& Label);
	void Collect();                         // reads the shot tiles back into the sheet
	void BeginSheet(int32 InColumns, FIntPoint InTile);
	void EndSheet(const FString& Name);
	bool Wanted(const FString& Name) const;

	void Pose(AHataFighter& Actor, FHataAnimKit& Kit, const FHataAnimClip& Clip, float Frame);
	void Sheet(const TArray<const FHataAnimClip*>& Clips, const FString& Name);
	void Warnings();                        // every attack of an enemy at the size it has in the game from 12 metres away
	void Fights();
	void Obstacles();
	void Duet();                            // the twins, who strike in turn: in the mode "fights", for -HataAnimOnly=duet
	void Alive();                           // the same two led by their own brain, against somebody who does one thing: in the mode "fights", for -HataAnimOnly=alive_*
	void LastBlow();                        // and how it ends: in the mode "fights", for -HataAnimOnly=last_blow
	void Talks(bool bPictures);             // where his sword is while he talks: HataTalkReview.cpp
	void Banner(bool bPictures);            // where Sakichi's banner is: HataBannerReview.cpp
	void Commands(bool bPictures);          // the player's orders, and where his whisk is: HataOrdersReview.cpp
	void Keep(bool bPictures);              // the last chapter: who lies and gets up, and what Genkei has left in each part: HataKeepReview.cpp
	void KeepThings(bool bPictures);        // and where his spear, a planted banner and a wall of bamboo are: HataCaughtReview.cpp
	void Field(bool bPictures);             // Higaki's runs, and where the banner of the field is: HataFieldReview.cpp
	void Sides(bool bPictures);             // men who sit, get up and change sides, and those who are led on board: HataSidesReview.cpp
	void Sweeps(bool bPictures);            // whom the monk's sweeps hurt, and where the blade is then: HataSweepReview.cpp
	double Gap(const FStage& Stage, double& InHim) const;
	void People();                          // who does not fight: from all sides, in the rooms that change him, and his face while he speaks
	void Mask();                            // Gonzo's last words: his mask breaks, and close shots of the face below
	void Measure();
	TArray<FToldState> StatesOf(const TCHAR* Id, hata::Rank Rank);
	void MeasureStates(const TCHAR* Id, hata::Rank Rank);
	void MeasureCuts(const TCHAR* Id, hata::Rank Rank);
	void Say(const FString& Line);

	UPROPERTY(Transient)
	TObjectPtr<USceneCaptureComponent2D> Camera;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextureRenderTarget2D>> Tiles;

	hata::FighterDef Player;
	std::vector<hata::KitDef> Kits;
	std::vector<hata::EnemyDef> Enemies;
	std::vector<hata::BossDef> Bosses;
	FString Mode, Folder;
	TArray<FString> Only;
	TArray<TPair<FString, TArray<const FHataAnimClip*>>> Queue;
	int32 Waited = 0, Problems = 0;

	int32 Columns = 8, Shots = 0, Pending = 0;
	FIntPoint Tile = FIntPoint(240, 260);
	TArray<FColor> Pixels;
};
