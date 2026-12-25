#include "HataFxTour.h"
#include "HataData.h"
#include "HataFeedback.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataFxDirector.h"
#include "HataFxPalette.h"
#include "HataFxSound.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "AudioDevice.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Sound/SoundSubmix.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

using hata::CommandKind;
using hata::Team;
using hata::Telegraph;

namespace
{
	constexpr int32 TourBlockFrames = 40, TourBlocks = 27;
	const TCHAR* const TourVariants[] = {TEXT("without"), TEXT("without its lights"), TEXT("complete")};

	TArray<FString> TourAbsent;                  // a package holds only what the game itself refers to, which may not be every stand-in

	template <class T> T* TourLoad(const TCHAR* Path)
	{
		T* Found = LoadObject<T>(nullptr, Path);
		if (!Found)
		{
			TourAbsent.AddUnique(FPackageName::ObjectPathToObjectName(FString(Path)));
		}
		return Found;
	}

	void HudMarks(int32 Level)
	{
		IConsoleManager& Console = IConsoleManager::Get();
		IConsoleVariable* Marks = Console.FindConsoleVariable(TEXT("hata.Ui.WarningMarks"));
		Marks = Marks ? Marks : Console.RegisterConsoleVariable(TEXT("hata.Ui.WarningMarks"), 0, TEXT("Stand-in of the tour for the HUD's variable."));
		Marks->Set(Level, ECVF_SetByConsole);
	}

	float TourShare(TArray<float> Values, float Share)       // the value that so many of them do not exceed
	{
		Values.Sort();
		return Values.Num() ? Values[FMath::Min(int32(Values.Num() * Share), Values.Num() - 1)] : 0.0f;
	}
}

// ---- The arena ----

void AHataFxTourArena::Clear()
{
	SetActorTickEnabled(false);
	for (const auto& [Id, Body] : Bodies)
	{
		if (AHataFighter* Old = Body.Get())
		{
			Old->Destroy();
		}
	}
	Bodies.Reset();
	BossDef.Reset();
	Memory = {};
	Seen.Reset();
	States.Reset();
	Flying.Reset();
	Effects.Reset();
	Combat = MakeUnique<hata::CombatWorld>();
	Lands.Reset();
	hata::CombatWorld Trial;
	hata::HazardDef Still;
	Still.warn = 9;
	Trial.AddHazard(Still);
	Trial.Step(true);
	bMoves = Trial.Hazards().front().age > 0;
	PlayerId = hata::kNoFighter;
	Run = {};
	CoverX = 1.0e6f;
	bEntered = false;
}

hata::FighterId AHataFxTourArena::Add(const hata::FighterDef& Def, Team Side, hata::Vec2 At, hata::Vec2 Facing, bool bPlayer)
{
	const hata::FighterId Id = Combat->Add(Def, Side, At, Facing);
	Bodies.Add(Id, Embody(*Combat->Find(Id)));
	PlayerId = bPlayer ? Id : PlayerId;
	return Id;
}

AHataFighter* AHataFxTourArena::Embody(const hata::Fighter& F)
{
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AHataFighter* Body = GetWorld()->SpawnActor<AHataFighter>(HataUnits::ToWorld(F.position, 90.0), HataUnits::ToRotation(F.facing), Parameters);
	Body->CoreId = F.id;
	Body->DefId = HataUnits::ToText(F.def.id);
	Body->GetCharacterMovement()->DisableMovement();
	Body->SetActorEnableCollision(false);
	return Body;
}

void AHataFxTourArena::Own(const TArray<std::string>& BoonIds)
{
	hata::RunCatalog Catalog;
	Catalog.behaviours = hata::ImplementedBehaviours();
	hata::Result Loaded = HataData::ForEach(TEXT("enemies"), [&Catalog](const hata::JsonValue& Json)
	{
		for (const hata::JsonValue& One : Json.Find("enemies")->array)
		{
			hata::EnemyDef Def;
			if (const hata::Result Read = hata::LoadEnemy(One, Def); !Read.ok) { return Read; }
			Catalog.Add(Def);
		}
		return hata::Result{};
	});
	Loaded = Loaded.ok ? HataData::ReadRun(Catalog, Content) : Loaded;
	if (!Loaded.ok)
	{
		UE_LOG(LogHata, Error, TEXT("HATA_FXTOUR boons: %s"), *HataUnits::ToText(Loaded.error));
	}
	Run.boons.assign(BoonIds.GetData(), BoonIds.GetData() + BoonIds.Num());
	Run.health = 100.0f;
	Effects = MakeUnique<hata::BoonEffects>(Content, Run);
}

void AHataFxTourArena::State(hata::FighterId Id, const TCHAR* Name) 
{
	States.Add(Id, Name);                        // his body does what the state says: he fills the big gun, he puts it to his shoulder
	OnMechanic.Broadcast(BodyOf(Id), Name);
}

void AHataFxTourArena::Step()
{
	if (Effects && !bEntered)
	{
		Effects->EnterRoom(*Combat, PlayerId);
	}
	bEntered = true;
	for (const hata::Projectile& Shot : std::vector<hata::Projectile>(Combat->Projectiles()))
	{
		const float Room = FMath::Abs(CoverX - Shot.position.x), Next = hata::Length(Shot.velocity) * hata::kFixedDt;
		if (Room < Next && CoverX < 1.0e5f)
		{
			hata::Projectile Stopped = Shot;
			Stopped.position = Stopped.position + hata::Normalized(Shot.velocity) * Room;
			Combat->RemoveProjectile(Shot.id, Room);
			OnShot.Broadcast(Stopped, true);
		}
	}
	Combat->Step(true);
	if (!bMoves)
	{
		MoveThings();
	}
	for (const hata::Projectile& Shot : Combat->Projectiles())
	{
		if (!Flying.Contains(Shot.id))
		{
			Flying.Add(Shot.id);
			OnShot.Broadcast(Shot, false);
		}
	}
	for (const hata::Fighter& F : Combat->Fighters())
	{
		AHataFighter* Body = BodyOf(F.id);
		Body->SetActorLocationAndRotation(HataUnits::ToWorld(F.position, 90.0), HataUnits::ToRotation(F.facing));
		FSeen& Old = Seen.FindOrAdd(F.id);
		if (Old.Phase != F.phase || Old.Move != F.moveIndex || Old.Swing != F.action.swing)
		{
			Old = {F.phase, F.moveIndex, F.action.swing};
			OnPhase.Broadcast(Body, F);
		}
		if (const std::string_view Sits = Combat->Seated(F.id); !Sits.empty() && States.FindRef(F.id) != HataUnits::ToText(std::string(Sits)))
		{
			State(F.id, *HataUnits::ToText(std::string(Sits)));                  // as the arena tells it
		}
		Body->Visual->Present(F, States.FindRef(F.id), 0.0f);
	}
	for (const hata::CombatEvent& Event : Combat->Events())
	{
		UE_LOG(LogHata, Display, TEXT("HATA_FXTOUR event %d of %s, %.1f damage"), int32(Event.outcome), *HataUnits::ToText(Event.moveId), Event.damage);
		const hata::Fighter* From = Combat->Find(Event.attacker);
		const hata::Fighter* To = Combat->Find(Event.target);
		if (From && To)
		{
			FHataHit Hit;
			Hit.Event = Event;
			Hit.Direction = HataUnits::ToWorld(To->position - From->position).GetSafeNormal();
			Hit.Where = HataUnits::ToWorld(To->position, 120.0) - Hit.Direction * 25.0;
			Hit.Attacker = BodyOf(Event.attacker);
			Hit.Target = BodyOf(Event.target);
			Hit.bPlayerHit = Event.target == PlayerId;
			Hit.bPlayerAttacks = Event.attacker == PlayerId;
			OnHit.Broadcast(Hit);
		}
	}
}

hata::PropId AHataFxTourArena::Throw(hata::FighterId Who, hata::Vec2 At, const hata::PropDef& Pot)
{
	hata::PropDef Def = Pot;
	Def.kind = hata::PropKind::Pot;
	Def.at = At;
	Def.carrier = Who;
	const hata::PropId Id = Combat->AddProp(Def);
	hata::Prop& P = *std::find_if(Things().begin(), Things().end(), [Id](const hata::Prop& One) { return One.id == Id; });
	const hata::Fighter* From = Combat->Find(Who);
	if (P.circle >= 0 || !From)
	{
		return Id;
	}
	const hata::Tick Now60 = Combat->Now() + 1;
	hata::HazardDef Circle;
	Circle.from = Circle.to = At;
	Circle.radius = Def.blast.radius;
	Circle.warn = Def.blast.flight + Def.blast.fuse;
	Circle.active = 1;
	Circle.owner = Who;
	P.position = Def.blast.flight > 0 ? From->position : At;
	P.velocity = Def.blast.flight > 0 ? (At - From->position) * (float(hata::kTicksPerSecond) / Def.blast.flight) : hata::Vec2{0.0f, 0.0f};
	P.since = Now60;
	P.fuseEnds = Now60 + Circle.warn;
	P.circle = Combat->AddHazard(Circle);
	Lands.Add(Id, Now60 + Def.blast.flight);
	return Id;
}

// By hand also where the rules move things: a scene shows one hit at a time, without anybody who strikes.
void AHataFxTourArena::Wear(hata::PropId Id, int32 Hits, float Posture)
{
	const auto P = std::find_if(Things().begin(), Things().end(), [Id](const hata::Prop& One) { return One.id == Id; });
	if (P == Things().end())
	{
		return;
	}
	P->hitsLeft = FMath::Max(0, P->hitsLeft - Hits);
	P->worn += Posture;
	if ((P->def.hits > 0 && P->hitsLeft == 0) || (P->def.posture > 0.0f && P->worn >= P->def.posture))
	{
		Combat->RemoveProp(Id);
	}
}

void AHataFxTourArena::Kick(hata::PropId Id, hata::Vec2 Way)
{
	const auto P = std::find_if(Things().begin(), Things().end(), [Id](const hata::Prop& One) { return One.id == Id; });
	if (bMoves || P == Things().end())
	{
		return;
	}
	const hata::Tick Rolls = FMath::Min(20, P->fuseEnds - Combat->Now());
	P->velocity = hata::Normalized(Way) * (P->def.blast.kick * 3.0f);
	P->def.at = P->position + P->velocity * (Rolls * hata::kFixedDt);
	P->by = PlayerId;
	Lands.Add(Id, Combat->Now() + Rolls);
	for (hata::Hazard& H : Grounds())
	{
		if (H.id == P->circle) { H.def.from = H.def.to = P->def.at; }
	}
}

void AHataFxTourArena::Light(hata::PropId Id)
{
	const auto P = std::find_if(Things().begin(), Things().end(), [Id](const hata::Prop& One) { return One.id == Id; });
	if (P == Things().end())
	{
		return;
	}
	hata::HazardDef Circle;
	Circle.from = Circle.to = P->position;
	Circle.radius = P->def.blast.radius;
	Circle.warn = P->def.blast.fuse;
	Circle.active = 1;
	P->fuseEnds = Combat->Now() + 1 + Circle.warn;
	P->circle = Combat->AddHazard(Circle);
}

void AHataFxTourArena::MoveThings()
{
	const hata::Tick Now60 = Combat->Now();
	for (hata::Prop& P : Things())
	{
		if (const hata::Tick* Down = P.def.kind == hata::PropKind::Pot ? Lands.Find(P.id) : nullptr)
		{
			P.position = Now60 < *Down ? P.position + P.velocity * hata::kFixedDt : P.def.at;
			P.velocity = Now60 < *Down ? P.velocity : hata::Vec2{0.0f, 0.0f};
		}
	}
	for (hata::Hazard& H : Grounds()) { ++H.age; }
	std::erase_if(Grounds(), [](const hata::Hazard& H) { return H.age >= H.def.warn + H.def.active; });
	std::erase_if(Things(), [this](const hata::Prop& P) { return P.circle >= 0 && std::none_of(Grounds().begin(), Grounds().end(), [&P](const hata::Hazard& H) { return H.id == P.circle; }); });
}

// ---- The tour ----

// FApp::SetUseFixedTimeStep has no lasting effect from an actor's tick, because 5.8 keeps the time per task.
void HataFxTour::FixedStep(bool bOn)
{
	if (IConsoleVariable* Rate = IConsoleManager::Get().FindConsoleVariable(TEXT("t.OverrideFPS")))
	{
		Rate->Set(bOn ? float(hata::kTicksPerSecond) : 0.0f, ECVF_SetByConsole);
	}
}

AHataFxTour::AHataFxTour()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void AHataFxTour::BeginPlay()
{
	Super::BeginPlay();
	FParse::Value(FCommandLine::Get(), TEXT("HataFxTour="), Filter);
	bHere = FParse::Param(FCommandLine::Get(), TEXT("HataFxTourHere"));
	Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("HataFxTour"));
	IFileManager::Get().MakeDirectory(*Folder, true);
	FApp::SetUnfocusedVolumeMultiplier(1.0f);    // the recording must not depend on which window is in front
	FApp::SetVolumeMultiplier(1.0f);             // nor on which one was: the engine only looks when that changes, and this one may have gone to the back already
	GEngine->Exec(GetWorld(), TEXT("Log LogHata Verbose"));
	HudMarks(0);                                 // there is no HUD here, whatever its variable says
	Arena = GetWorld()->SpawnActor<AHataFxTourArena>();
	Eye = GetWorld()->SpawnActor<ACameraActor>();
	Eye->GetCameraComponent()->SetConstraintAspectRatio(false);
	Load();
	Plan();
	int32 Every = 0;
	FParse::Value(FCommandLine::Get(), TEXT("HataFxTourEvery="), Every);
	TArray<FString> Asked;
	Filter.ParseIntoArray(Asked, TEXT("+"));
	for (FScene& One : Scenes)
	{
		if (!Filter.IsEmpty() && Filter != TEXT("alone") && !Asked.ContainsByPredicate([&](const FString& Part) { return One.Name.Contains(Part); }))
		{
			One.Length = 0;
		}
		if (Every > 0 && !One.bLive)
		{
			One.Pictures.Reset();
			for (int32 Tick = 2; Tick < One.Length; Tick += Every) { One.Pictures.Add(Tick); }
		}
	}
	Scenes.RemoveAll([](const FScene& One) { return One.Length == 0; });
	Wait = 240;                                  // the first frames compile shaders and fill the global illumination
}

void AHataFxTour::Load()
{
	hata::JsonValue Json;
	bool bGood = HataData::Read(TEXT("combat/player_moves.json"), Json).ok && hata::LoadFighter(Json, Base).ok && hata::LoadKits(Json, Base, Kits).ok;
	for (const TCHAR* Kind : {TEXT("enemies"), TEXT("bosses")})
	{
		bGood = bGood && HataData::ForEach(Kind, [this, bBosses = FString(Kind) == TEXT("bosses")](const hata::JsonValue& Rows)
		{
			hata::Result Read;
			for (const auto& [Name, List] : Rows.object)
			{
				for (const hata::JsonValue& One : List.array)
				{
					hata::FighterDef Def;
					Read = Read.ok ? hata::LoadFighter(One, Def) : Read;
					Foes.Add(Def);
					if (hata::BossDef Boss; Read.ok && bBosses && Name == "bosses")
					{
						Read = hata::LoadBoss(One, Boss);
						Bosses.Add(Boss);
					}
				}
			}
			return Read;
		}).ok;
	}
	if (!bGood)
	{
		Finish(TEXT("the fight data did not load"));
	}
	if (bHere)
	{
		return;
	}
	Lay(TourLoad<UMaterialInterface>(TEXT("/Game/Hata/Materials/MI_PaddySoil.MI_PaddySoil")), 0.5);      // bare earth instead of the white floor of L_Boot
}

hata::FighterDef AHataFxTour::Kit(hata::Rank Rank, bool bBanner) const
{
	const hata::KitDef* Mine = hata::KitFor(Kits, Rank);
	return Mine ? hata::ApplyKit(Base, *Mine, false, hata::Rank::Peasant, bBanner) : Base;
}

const hata::FighterDef& AHataFxTour::Enemy(const char* Id) const
{
	const hata::FighterDef* Found = Foes.FindByPredicate([Id](const hata::FighterDef& Def) { return Def.id == Id; });
	return Found ? *Found : Foes[0];
}

void AHataFxTour::Attack(hata::FighterId Who, const char* Move)
{
	if (const hata::Fighter* F = Arena->Rules().Find(Who))
	{
		Arena->Rules().Submit(Who, {CommandKind::Attack, F->facing, Move});
	}
}

void AHataFxTour::Dress(AHataFighter* Body, const FString& Weapon, hata::Rank Rank)
{
	Body->Visual->Setup(Body->DefId, Rank);
	TInlineComponentArray<UMeshComponent*> Parts(Body);
	if (Parts.ContainsByPredicate([](const UMeshComponent* Part) { return Part->IsA<UStaticMeshComponent>() || (Part->IsA<USkeletalMeshComponent>() && Cast<USkeletalMeshComponent>(Part)->GetSkeletalMeshAsset()); }))
	{
		return;                                  // feat/anim has a body of its own
	}
	USkeletalMeshComponent* Skin = NewObject<USkeletalMeshComponent>(Body);
	Skin->SetSkeletalMesh(TourLoad<USkeletalMesh>(TEXT("/Game/Hata/Characters/SK_Sakichi_A.SK_Sakichi_A")));
	Skin->SetupAttachment(Body->GetRootComponent());
	Skin->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -90.0), FRotator(0.0, -90.0, 0.0));
	Skin->RegisterComponent();
	UStaticMeshComponent* Blade = NewObject<UStaticMeshComponent>(Body);
	Blade->SetStaticMesh(TourLoad<UStaticMesh>(*FString::Printf(TEXT("/Game/Hata/Props/%s.%s"), *Weapon, *Weapon)));
	Blade->SetupAttachment(Body->GetRootComponent());
	Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blade->SetRelativeLocation(FVector(35.0, 28.0, 15.0));
	Blade->RegisterComponent();
	Weapons.Add(Body, Blade);
}

void AHataFxTour::Light(bool bNight)
{
	if (bHere)
	{
		return;
	}
	// Two rooms of chapter 1 in numbers: a grey noon and a night with fires. Exposure is held as the levels hold it.
	FPostProcessSettings& Film = Eye->GetCameraComponent()->PostProcessSettings;
	const float Ev = bNight ? 2.4f : 9.9f;
	Film.bOverride_AutoExposureMinBrightness = Film.bOverride_AutoExposureMaxBrightness = Film.bOverride_AutoExposureSpeedUp = Film.bOverride_AutoExposureSpeedDown = Film.bOverride_AutoExposureBias = true;
	Film.AutoExposureMinBrightness = Ev - 0.25f;
	Film.AutoExposureMaxBrightness = Ev + 0.25f;
	Film.AutoExposureSpeedUp = Film.AutoExposureSpeedDown = 50.0f;
	Film.AutoExposureBias = 0.0f;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (UDirectionalLightComponent* Sun = It->FindComponentByClass<UDirectionalLightComponent>())
		{
			Sun->SetIntensity(bNight ? 2.0f : 5200.0f);
			Sun->SetLightColor(bNight ? FLinearColor(0.55f, 0.68f, 1.0f) : FLinearColor::White);
		}
	}
}

void AHataFxTour::Look(const FVector& From, const FVector& At, float Fov)
{
	Eye->SetActorLocationAndRotation(From, (At - From).Rotation());
	Eye->GetCameraComponent()->SetFieldOfView(Fov);
}

void AHataFxTour::Behind(float Back, float Up, float Side) { Look(FVector(-Back, Side, Up), FVector(250.0, 0.0, 95.0)); }

void AHataFxTour::Arm()
{
	for (const auto& [Id, Body] : Arena->AllBodies())
	{
		AHataFighter* Man = Body.Get();
		const hata::Fighter* F = Arena->Rules().Find(Id);
		if (Man && F && F->phase == hata::Phase::Dead && Weapons.Contains(Man))
		{
			TInlineComponentArray<USkeletalMeshComponent*> Skins(Man);
			for (USkeletalMeshComponent* Skin : Skins)
			{
				Skin->SetRelativeLocationAndRotation(FVector(60.0, 0.0, -72.0), FRotator(0.0, -90.0, 90.0));
			}
		}
		const TObjectPtr<UStaticMeshComponent>* Blade = Man ? Weapons.Find(Man) : nullptr;
		FVector Grip, Tip;
		if (F && Blade && (F->phase == hata::Phase::Active || F->phase == hata::Phase::Startup || F->phase == hata::Phase::Recovery) && Fx->WeaponOf(*F, Grip, Tip))
		{
			(*Blade)->SetWorldLocationAndRotation(Grip, (Tip - Grip).Rotation());
		}
	}
}

void AHataFxTour::Stand(hata::Rank Rank, const TCHAR* Weapon)
{
	Dress(Arena->BodyOf(Arena->Add(Kit(Rank), Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f}, true)), Weapon);
}

hata::FighterId AHataFxTour::Against(const hata::FighterDef& Def, float X, float Y, const TCHAR* Weapon)
{
	const hata::FighterId Id = Arena->Add(Def, Team::Enemy, {X, Y}, hata::Normalized({-X, -Y}), false);
	Dress(Arena->BodyOf(Id), Weapon);
	(A == hata::kNoFighter ? A : B) = Id;
	return Id;
}

hata::PropId AHataFxTour::Put(const hata::PropDef& Def, const TCHAR* Mesh, float Scale, float Yaw)
{
	const hata::PropId Id = Arena->Rules().AddProp(Def);
	AStaticMeshActor* Body = GetWorld()->SpawnActor<AStaticMeshActor>(HataUnits::ToWorld(Def.at), FRotator(0.0, Yaw, 0.0));
	Body->SetMobility(EComponentMobility::Movable);
	Body->GetStaticMeshComponent()->SetStaticMesh(TourLoad<UStaticMesh>(Mesh));
	Body->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);        // what is Cover for the core is left out by every sweep
	Body->SetActorScale3D(FVector(Scale));
	Body->SetActorEnableCollision(false);
	const FVector Off = Body->GetStaticMeshComponent()->Bounds.Origin - Body->GetActorLocation();        // the middle of the mesh onto the place
	Body->AddActorWorldOffset(FVector(-Off.X, -Off.Y, 0.0));
	Props.Add(Body);
	Shown.Add(Id, Body);
	return Id;
}

void AHataFxTour::Lay(UMaterialInterface* Look, double Up)
{
	// In tiles, so that the texture has its real size
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	AActor* Ground = GetWorld()->SpawnActor<AActor>();
	USceneComponent* Root = NewObject<USceneComponent>(Ground);
	Ground->SetRootComponent(Root);
	Root->RegisterComponent();
	for (int32 i = 0; i < 100; ++i)
	{
		UStaticMeshComponent* Tile = NewObject<UStaticMeshComponent>(Ground);
		Tile->SetStaticMesh(Plane);
		Tile->SetMaterial(0, Look);
		Tile->SetupAttachment(Root);
		Tile->SetRelativeLocation(FVector(-1350.0 + 300.0 * (i % 10), -1350.0 + 300.0 * (i / 10), Up));
		Tile->SetRelativeScale3D(FVector(3.0));
		Tile->SetMobility(EComponentMobility::Movable);
		Tile->RegisterComponent();
	}
	if (Up > 1.0)
	{
		Props.Add(Ground);                       // only for one scene
	}
}

// The floor of the lime kilns, the brightest one there is: the pictures of LimeGravel, as the rooms have it but without the paths trodden into it.
void AHataFxTour::Whiten()
{
	UMaterialInstanceDynamic* White = UMaterialInstanceDynamic::Create(TourLoad<UMaterialInterface>(TEXT("/Game/Hata/Materials/MI_PaddySoil.MI_PaddySoil")), this, MakeUniqueObjectName(this, UMaterialInstanceDynamic::StaticClass(), TEXT("TourLimeFloor")));
	TArray<FMaterialParameterInfo> Slots;
	TArray<FGuid> Ids;
	White->GetAllTextureParameterInfo(Slots, Ids);
	for (const FMaterialParameterInfo& Slot : Slots)
	{
		UTexture* Old = nullptr;
		if (White->GetTextureParameterValue(Slot, Old) && Old && Old->GetName().StartsWith(TEXT("T_PaddySoil_")))
		{
			const FString Name = TEXT("T_LimeGravel_") + Old->GetName().RightChop(12);
			White->SetTextureParameterValueByInfo(Slot, TourLoad<UTexture>(*FString::Printf(TEXT("/Game/Hata/Maps/Kit/Textures/%s.%s"), *Name, *Name)));
		}
	}
	White->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.34f, 1.62f, 2.12f));       // MI_LimeWhite in SourceArt/rooms/kits/lime.materials.json
	for (const TCHAR* Grown : {TEXT("DirtColour"), TEXT("MossColour")})
	{
		White->SetVectorParameterValue(Grown, FLinearColor(0.458f, 0.438f, 0.399f));       // the engine's plane is painted full of both; this is the mean of the clean floor
	}
	Lay(White, 1.5);
}

void AHataFxTour::Plan()
{
	const auto Place = [this](hata::Rank Rank, const TCHAR* Weapon) { Stand(Rank, Weapon); };
	const auto Foe = [this](const hata::FighterDef& Def, float X, float Y, const TCHAR* Weapon = TEXT("SM_AshigaruSpear_A")) { return Against(Def, X, Y, Weapon); };
	const auto Katana = TEXT("SM_Katana_A");

	// First in real time, for Tools/Audio/check_mix.py: every warning while ten blows a second are heard around the player.
	// What the loudspeakers would play goes to Saved/HataFxTour/mix.wav; the loudspeakers themselves stay silent. Then once more on the field of chapter 4, to
	// mix_red.wav: under the wind of its flags and the busiest piece of Higaki, and with the drum on the very tick of the warning, one tick after it and two.
	for (const bool bRed : {false, true})
	{
		FScene One;
		One.Name = bRed ? TEXT("mix_red") : TEXT("mix");
		One.bLive = true;
		One.Set = [=, this]
		{
			Place(hata::Rank::Samurai, Katana);
			Foe(Enemy("boss_gonzo"), 5.0f, 1.0f);
			Foe(Enemy("enemy_ashigaru_swarmer"), 3.0f, -2.0f);
			Foe(Enemy("enemy_archer"), 12.0f, 2.0f);
			Foe(Enemy("tour"), 4.0f, 4.0f);
			Foe(Enemy("enemy_musketeer"), 11.0f, -3.0f);
			for (int32 i = 0; i < 5; ++i)
			{
				Foe(Enemy(i == 0 ? "enemy_ambusher" : i == 3 ? "enemy_grappler" : "enemy_duelist"), i == 0 ? -4.0f : 3.5f, 1.5f * i - 3.0f);
			}
			Behind();
		};
		const FString Noise[] = {TEXT("HitArmour"), TEXT("SwingHeavy"), TEXT("Block"), TEXT("HitFlesh"), TEXT("Footstep"), TEXT("SwingLight"), TEXT("GuardBreak"), TEXT("BodyFall")};
		for (int32 i = 0; i < 230; ++i)
		{
			One.At.FindOrAdd(30 + 6 * i) = [=, this] { Fx->Sound()->PlayAt(Noise[i % 8], FVector(130.0 * FMath::Cos(i * 2.4), 130.0 * FMath::Sin(i * 2.4), 100.0)); };
		}
		if (bRed)
		{
			One.At.Add(2, [this] { Fx->Sound()->Music(TEXT("MusHigakiRuns"), 0.0f, 0.3f); });
		}
		for (int32 i = 0; i < 14; ++i)                       // and the beat of a drum two ticks into every warning (chapter 4)
		{
			TFunction<void()>& Then = One.At.FindOrAdd(63 + 99 * i - (bRed ? i % 3 : 0));
			Then = [this, Before = Then] { if (Before) { Before(); } Fx->Sound()->PlayAt(TEXT("DrumBeat"), FVector(900.0, 300.0, 100.0)); };
		}
		const TPair<int32, const char*> Threats[] = {{0, "move_gonzo_smash"}, {1, "move_ashigaru_slash"}, {0, "move_gonzo_sweep"}, {2, "move_archer_shot"}, {3, "move_tour_heavy"}, {0, "move_gonzo_charge"}, {4, "move_musketeer_shot"}};
		for (int32 i = 0; i < 7; ++i)
		{
			One.At.Add(61 + 99 * i, [=, this] { Attack(hata::FighterId(1 + Threats[i].Key), Threats[i].Value); });
		}
		// The ground of chapter 2: a lane, then a circle. Both are taken away before they strike, for what is checked here is the warning.
		for (bool bLane : {true, false})
		{
			One.At.Add(bLane ? 754 : 853, [=, this]
			{
				hata::HazardDef Def;
				Def.lane = bLane;
				Def.from = bLane ? hata::Vec2{12.0f, 1.0f} : hata::Vec2{1.0f, 1.0f};
				Def.to = {-12.0f, 1.0f};
				Def.radius = 2.0f;
				Def.warn = 78;
				Def.active = 20;
				Danger = Arena->Rules().AddHazard(Def);
			});
			One.At.Add(bLane ? 814 : 913, [this] { Arena->Rules().RemoveHazard(Danger); });
		}
		// Chapter 3: warnings that come from a state and not from a wind-up. An ambusher comes from behind.
		const TCHAR* const States[] = {TEXT("ambusher_scrape"), TEXT("twin_bell"), TEXT("twin_lead"), TEXT("grappler_fixed"), TEXT("duelist_drop")};
		for (int32 i = 0; i < 5; ++i)
		{
			One.At.Add(952 + 99 * i, [=, this] { Arena->State(hata::FighterId(6 + i), States[i]); });
			One.At.Add(985 + 99 * i, [=, this] { Arena->State(hata::FighterId(6 + i), TEXT("")); });
		}
		One.Length = 1455;
		Scenes.Add(One);
	}

	// Warnings, one kind at a time, on the first tick, in the middle and just before the blow
	struct FKind { const TCHAR* Name; const char* Who; const char* Move; float Metres; int32 Startup; };
	const TArray<FKind> Kinds = {{TEXT("normal"), "enemy_ashigaru_swarmer", "move_ashigaru_slash", 3.0f, 24}, {TEXT("heavy"), "tour", "move_tour_heavy", 3.0f, 40},
		{TEXT("unparryable"), "boss_gonzo", "move_gonzo_smash", 3.4f, 46}, {TEXT("undodgeable"), "boss_gonzo", "move_gonzo_sweep", 3.4f, 42},
		{TEXT("charge"), "boss_gonzo", "move_gonzo_charge", 7.0f, 52}, {TEXT("projectile"), "enemy_archer", "move_archer_shot", 8.0f, 26}};
	hata::FighterDef Heavy = Enemy("enemy_ashigaru_swarmer");        // no enemy of chapter 1 uses this warning, but the rules know it
	Heavy.id = "tour";
	Heavy.moves[0].id = "move_tour_heavy";
	Heavy.moves[0].startup = 40;
	Heavy.moves[0].telegraph = Telegraph::Heavy;
	Foes.Add(Heavy);
	for (bool bNight : {false, true})
	{
		for (const FKind& Kind : Kinds)
		{
			FScene One;
			One.Name = FString::Printf(TEXT("warn_%s_%s"), Kind.Name, bNight ? TEXT("night") : TEXT("day"));
			One.bNight = bNight;
			One.Set = [=, this] { Place(hata::Rank::Samurai, Katana); Foe(Enemy(Kind.Who), Kind.Metres, 0.6f); Behind(); };
			One.At.Add(5, [=, this] { Attack(A, Kind.Move); });
			One.Pictures = bNight ? TArray<int32>{5 + Kind.Startup * 3 / 4} : TArray<int32>{6, 5 + Kind.Startup / 2, 4 + Kind.Startup};
			One.Length = 70;
			Scenes.Add(One);
		}
	}
	for (bool bHud : {false, true})
	{
		FScene One;
		One.Name = bHud ? TEXT("warn_beside_hud") : TEXT("warn_all_together");     // what is left for the world when the HUD draws marks
		One.Set = [=, this]
		{
			HudMarks(bHud ? 2 : 0);
			Place(hata::Rank::Samurai, Katana);
			for (int32 i = 0; i < Kinds.Num(); ++i)
			{
				const hata::FighterId Id = Foe(Enemy(Kinds[i].Who), 7.5f, 4.4f - 1.75f * i);
				Arena->Rules().Submit(Id, {CommandKind::Attack, {-1.0f, 0.0f}, Kinds[i].Move});
			}
			Look(FVector(-250.0, 0.0, 240.0), FVector(700.0, 0.0, 130.0), 78.0f);
		};
		One.Pictures = {12, 20};
		One.Length = 60;
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("warn_out_of_sight");
		One.Set = [=, this] { HudMarks(0); Place(hata::Rank::Samurai, Katana); Foe(Enemy("boss_gonzo"), -9.0f, 3.0f); Behind(); };
		One.At.Add(5, [this] { Attack(A, "move_gonzo_smash"); });
		One.Pictures = {28};
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("boss_calls");
		One.Set = [=, this] { Place(hata::Rank::Samurai, Katana); Foe(Enemy("boss_gonzo"), 5.0f, 0.5f); Behind(); };
		One.At.Add(5, [this] { Attack(A, "move_gonzo_call"); Arena->State(A, TEXT("calling")); });
		One.At.Add(48, [this] { Arena->State(A, TEXT("call_ashigaru")); });
		One.Pictures = {26, 56};
		One.Length = 80;
		Scenes.Add(One);
	}

	// Swings and what they meet
	struct FBlow { const TCHAR* Name; hata::Rank Rank; const TCHAR* Weapon; const char* Move; const char* Foe; float Metres; int32 Startup; };
	for (const FBlow& Blow : {FBlow{TEXT("cut_light"), hata::Rank::Samurai, TEXT("SM_Katana_A"), "move_player_katana_1", "enemy_ashigaru_swarmer", 1.7f, 8},
			 FBlow{TEXT("cut_heavy_armour"), hata::Rank::Samurai, TEXT("SM_Katana_A"), "move_player_katana_heavy", "enemy_spear_wall", 1.9f, 24},
			 FBlow{TEXT("thrust_bamboo"), hata::Rank::Peasant, TEXT("SM_BambooSpear_A"), "move_player_bamboo_thrust", "enemy_ashigaru_swarmer", 2.6f, 11},
			 FBlow{TEXT("sickle"), hata::Rank::Peasant, TEXT("SM_Sickle_A"), "move_player_sickle_3", "enemy_archer", 1.6f, 10}})
	{
		FScene One;
		One.Name = Blow.Name;
		One.Set = [=, this] { Place(Blow.Rank, Blow.Weapon); Foe(Enemy(Blow.Foe), Blow.Metres, 0.0f); Look(FVector(-120.0, 330.0, 185.0), FVector(110.0, 0.0, 105.0), 75.0f); };
		One.At.Add(5, [=, this] { Arena->Rules().FindMutable(Arena->Me())->moveIndex = -1; Attack(Arena->Me(), Blow.Move); });
		One.Pictures = {5 + Blow.Startup + 1, 5 + Blow.Startup + 3, 5 + Blow.Startup + 9, 5 + Blow.Startup + 30};
		One.Length = 70;
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("kill");
		One.Set = [=, this] { Place(hata::Rank::Samurai, Katana); Foe(Enemy("enemy_ashigaru_swarmer"), 1.9f, 0.0f); Arena->Rules().FindMutable(A)->health = 5.0f; Look(FVector(-120.0, 330.0, 185.0), FVector(140.0, 0.0, 80.0), 75.0f); };
		One.At.Add(5, [this] { Attack(Arena->Me(), "move_player_katana_heavy"); });
		One.Pictures = {31, 36, 56};
		One.Length = 80;
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("player_hit");
		One.Set = [=, this] { Place(hata::Rank::Samurai, Katana); Foe(Enemy("boss_gonzo"), 2.6f, 0.0f); Behind(380.0f, 180.0f, 90.0f); };
		One.At.Add(5, [this] { Attack(A, "move_gonzo_smash"); });
		One.Pictures = {53, 58};
		One.Length = 90;
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("block");
		One.Set = [=, this] { Place(hata::Rank::Ashigaru, TEXT("SM_AshigaruSpear_A")); Foe(Enemy("enemy_ashigaru_swarmer"), 1.7f, 0.0f); Look(FVector(-120.0, 330.0, 185.0), FVector(90.0, 0.0, 105.0), 75.0f); };
		One.At.Add(5, [this] { Attack(A, "move_ashigaru_slash"); });
		for (int32 i = 6; i < 44; ++i) { One.At.Add(i, [this] { Arena->Rules().Submit(Arena->Me(), {CommandKind::Guard, {1.0f, 0.0f}, ""}); }); }
		One.Pictures = {30, 39, 41, 45};
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("parry");
		One.Set = [=, this] { Place(hata::Rank::Samurai, Katana); Foe(Enemy("enemy_ashigaru_swarmer"), 1.7f, 0.0f); Look(FVector(-150.0, 330.0, 175.0), FVector(80.0, 0.0, 110.0), 75.0f); };
		One.At.Add(5, [this] { Attack(A, "move_ashigaru_slash"); });
		GuardFrom(One, 6 + Startup("enemy_ashigaru_swarmer", "move_ashigaru_slash") - 3, 9);       // in time: a guard that is up for longer only blocks
		One.Pictures = {30, 39, 41, 45};
		Scenes.Add(One);
		One.Name = TEXT("parry_night");
		One.bNight = true;
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("perfect_dodge");
		One.Set = [=, this] { Place(hata::Rank::Samurai, Katana); Foe(Enemy("enemy_ashigaru_swarmer"), 1.6f, 0.0f); Behind(400.0f, 190.0f, 90.0f); };
		One.At.Add(5, [this] { Attack(A, "move_ashigaru_slash"); });
		One.At.Add(6 + Startup("enemy_ashigaru_swarmer", "move_ashigaru_slash") - 3, [this] { Arena->Rules().Submit(Arena->Me(), {CommandKind::Dodge, {0.0f, 1.0f}, ""}); });
		One.Pictures = {39, 42, 49};
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("posture_break");
		One.Set = [=, this] { Place(hata::Rank::Samurai, Katana); Foe(Enemy("enemy_spear_wall"), 1.9f, 0.0f); Arena->Rules().FindMutable(A)->posture = 90.0f; Look(FVector(-170.0, 320.0, 185.0), FVector(120.0, 0.0, 110.0), 75.0f); };
		One.At.Add(5, [this] { Attack(Arena->Me(), "move_player_katana_heavy"); });
		One.Pictures = {31, 35, 42, 75};
		One.Length = 90;
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("arrow");
		One.Set = [=, this]
		{
			Place(hata::Rank::Samurai, Katana);
			Foe(Enemy("enemy_archer"), 9.0f, 0.0f);
			Arena->CoverX = 1.5f;
			AStaticMeshActor* Post = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(140.0, 0.0, 0.0), FRotator::ZeroRotator);
			Post->SetMobility(EComponentMobility::Movable);
			Post->GetStaticMeshComponent()->SetStaticMesh(TourLoad<UStaticMesh>(TEXT("/Game/Hata/Environment/SM_MinkaPost_A.SM_MinkaPost_A")));
			Props.Add(Post);
			Look(FVector(20.0, 330.0, 190.0), FVector(330.0, 0.0, 120.0), 75.0f);
		};
		One.At.Add(5, [this] { Attack(A, "move_archer_shot"); });
		One.Pictures = {40, 44, 48, 53, 70};
		One.Length = 90;
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("charge_and_stuck");
		One.Set = [=, this] { Place(hata::Rank::Samurai, Katana); Arena->Rules().SetTransform(Arena->Me(), {0.0f, -3.0f}, {1.0f, 0.0f}); Foe(Enemy("boss_gonzo"), 8.0f, 0.0f); Look(FVector(-330.0, 520.0, 230.0), FVector(330.0, 40.0, 60.0), 80.0f); };
		One.At.Add(5, [this] { Attack(A, "move_gonzo_charge"); Arena->State(A, TEXT("charge_windup")); });
		One.At.Add(45, [this] { Arena->State(A, TEXT("charge_locked")); });
		One.At.Add(57, [this] { Arena->State(A, TEXT("charge")); });
		One.At.Add(80, [this]
		{
			hata::Fighter* Boss = Arena->Rules().FindMutable(A);         // as CatchSpear in Boss.cpp does it
			Boss->phase = hata::Phase::Recovery;
			Boss->phaseTick = 0;
			Boss->desiredVelocity = {};
			Arena->State(A, TEXT("spear_stuck"));
		});
		One.Pictures = {30, 52, 70, 83, 92};
		One.Length = 130;
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("dodge_dust");
		One.Set = [=, this] { Place(hata::Rank::Samurai, Katana); Behind(360.0f, 170.0f, 90.0f); };
		One.At.Add(5, [this] { Arena->Rules().Submit(Arena->Me(), {CommandKind::Dodge, {0.7f, 0.7f}, ""}); });
		One.Pictures = {10, 18, 30};
		Scenes.Add(One);
	}
	{
		FScene One;
		One.Name = TEXT("boons");
		One.Set = [=, this]
		{
			Place(hata::Rank::Samurai, Katana);
			Foe(Enemy("enemy_ashigaru_swarmer"), 1.7f, 0.0f);
			Arena->Own({"boon_afterimage", "boon_grudge_mark", "boon_jizo_bib"});
			Behind(430.0f, 190.0f, 120.0f);
		};
		One.At.Add(20, [this] { Attack(A, "move_ashigaru_slash"); });      // spends the ward
		One.At.Add(130, [this] { Attack(A, "move_ashigaru_slash"); });     // hurts, so he is marked
		One.At.Add(185, [this] { Arena->Rules().Submit(Arena->Me(), {CommandKind::Dodge, {-0.4f, 0.9f}, ""}); });
		One.Pictures = {4, 15, 28, 40, 48, 50, 53, 58, 66, 175, 196, 215};
		One.Length = 290;
		Scenes.Add(One);
		One.Name = TEXT("boons_night");
		One.bNight = true;
		Scenes.Add(One);
	}
	{
		// Every small piece from close by: cloth, straw, splinters, earth, blood
		FScene One;
		One.Name = TEXT("debris_close");
		One.Set = [=, this] { Place(hata::Rank::Samurai, Katana); Arena->Rules().SetTransform(Arena->Me(), {4.0f, 2.0f}, {1.0f, 0.0f}); Look(FVector(-190.0, 0.0, 110.0), FVector(0.0, 0.0, 65.0), 70.0f); };
		One.At.Add(5, [this]
		{
			const FLinearColor Colours[] = {HataPalette::Hemp, HataPalette::Straw, HataPalette::Wood, HataPalette::Mud};
			const float Sizes[] = {7.0f, 12.0f, 11.0f, 3.0f};
			for (int32 i = 0; i < 4; ++i)
			{
				Fx->Scraps(FVector(0.0, -90.0 + 45.0 * i, 90.0), FVector::ZeroVector, 14, i, Sizes[i], Colours[i], 1.0f, 170.0f);
			}
			Fx->Blood(FVector(0.0, 90.0, 90.0), FVector(0.0, 0.0, 0.3), 24.0f, 1.0f);
		});
		One.Pictures = {12, 20, 40, 90};
		One.Length = 100;
		Scenes.Add(One);
	}
	for (bool bNight : {true, false})
	{
		FScene One;
		One.Name = bNight ? TEXT("fire_night") : TEXT("fire_day");
		One.bNight = bNight;
		One.Set = [=, this]
		{
			Place(hata::Rank::Peasant, TEXT("SM_BambooSpear_A"));
			AStaticMeshActor* Basket = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(190.0, -40.0, 0.0), FRotator::ZeroRotator);
			Basket->SetMobility(EComponentMobility::Movable);
			Basket->GetStaticMeshComponent()->SetStaticMesh(TourLoad<UStaticMesh>(TEXT("/Game/Hata/Props/SM_FireBasket_A.SM_FireBasket_A")));
			Props.Add(Basket);
			Look(FVector(-150.0, 190.0, 165.0), FVector(120.0, -60.0, 120.0), 65.0f);
		};
		One.Pictures = {80, 87, 120};
		One.Length = 130;
		Scenes.Add(One);
	}
	PlanGround();
	PlanTown();
	PlanRed();
}

hata::HazardId AHataFxTour::AimLane(int32 Number, int32 Row)
{
	// The gun platform of Gensai, seen from the south: five lanes, each four metres wide
	hata::HazardDef Def;
	Def.lane = true;
	Def.from = {10.5f, 8.0f - 4.0f * Number};
	Def.to = {-13.5f, 8.0f - 4.0f * Number};
	Def.radius = 2.0f;
	Def.warn = 78;
	Def.thick = 18;
	Def.active = 20;
	Def.telegraph = Telegraph::Projectile;
	Def.cause = "gensai_row_" + std::to_string(Row);
	return Arena->Rules().AddHazard(Def);
}

void AHataFxTour::PlanGround()
{
	const TCHAR* const Katana = TEXT("SM_Katana_A");
	const TCHAR* const Bundle = TEXT("/Game/Hata/Environment/SM_FenceBamboo_A.SM_FenceBamboo_A");      // stand-ins: the lime kit has the real ones
	const TCHAR* const Stones = TEXT("/Game/Hata/Props/SM_StonePile_A.SM_StonePile_A");
	const auto Cover = [](float X, float Y, int32 Hits, float Radius)
	{
		hata::PropDef Def;
		Def.at = {X, Y};
		Def.hits = Hits;
		Def.radius = Radius;
		return Def;
	};
	const auto Pot = []
	{
		hata::PropDef Def;
		Def.blast = {2.3f, 20, 45, 5.0f};
		return Def;
	};
	const auto Lane = [this](int32 Number, int32 Row) { return AimLane(Number, Row); };
	for (bool bNight : {false, true})
	{
		const TCHAR* const When = bNight ? TEXT("night") : TEXT("day");
		const auto Scene60 = [&](const TCHAR* Name, TArray<int32> Pictures, int32 Length)
		{
			FScene One;
			One.Name = FString::Printf(TEXT("ground_%s_%s"), Name, When);
			One.bNight = bNight;
			One.Pictures = Pictures;
			One.Length = Length;
			One.Settle = 200;                                  // the smoke of a blast hangs in the air for three seconds
			return One;
		};
		{
			// One gunner: he waits behind a thin line, it becomes thick, he fires, and his smoke drifts away
			FScene One = Scene60(TEXT("gun"), {30, 52, 62, 64, 68, 80, 110, 150, 184}, 190);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, Katana); Against(Enemy("enemy_musketeer"), 8.0f, 3.4f); Behind(); };
			One.At.Add(3, [this] { Arena->State(A, TEXT("musketeer_aim")); });
			One.At.Add(41, [this] { Arena->State(A, TEXT("musketeer_locked")); Attack(A, "move_musketeer_shot"); });
			Scenes.Add(One);
			// The same shot from close by, to judge the smoke
			One.Name = FString::Printf(TEXT("ground_smoke_%s"), When);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, Katana); Against(Enemy("enemy_musketeer"), 5.0f, 0.0f); Look(FVector(430.0, 760.0, 190.0), FVector(330.0, 0.0, 130.0), 50.0f); };
			One.Pictures = {58, 62, 63, 65, 68, 74, 85, 100, 125, 150, 175, 184};
			Scenes.Add(One);
		}
		{
			// Four small fires, twelve metres from the camera: a gun that is carried, one that is raised, one whose line is final, a pot in the hand
			FScene One = Scene60(TEXT("ember"), {20, 45, 60}, 64);
			One.Set = [=, this]
			{
				Stand(hata::Rank::Samurai, Katana);
				for (int32 i = 0; i < 4; ++i) { Against(Enemy(i == 3 ? "enemy_bomber" : "enemy_musketeer"), 8.4f, 4.5f - 2.6f * i); }
				Behind();
			};
			One.At.Add(3, [this] { Arena->State(2, TEXT("musketeer_aim")); Arena->State(3, TEXT("musketeer_aim")); });
			One.At.Add(30, [this] { Arena->State(3, TEXT("musketeer_locked")); Attack(3, "move_musketeer_shot"); });
			Scenes.Add(One);
		}
		{
			// Three of the five lanes, a bundle of bamboo and a stack of stone in the middle one
			FScene One = Scene60(TEXT("lanes"), {9, 45, 78, 87, 92, 100, 125, 170, 205}, 210);
			One.Set = [=, this]
			{
				Stand(hata::Rank::Samurai, Katana);
				Arena->Rules().SetTransform(Arena->Me(), {0.0f, 0.4f}, {1.0f, 0.0f});
				Thing = Put(Cover(2.6f, 0.7f, 2, 0.7f), Bundle, 0.8f, 90.0f);
				Put(Cover(5.0f, -7.0f, 0, 0.9f), Stones);
				Look(FVector(-430.0, 60.0, 215.0), FVector(420.0, 0.0, 60.0), 82.0f);
			};
			One.At.Add(5, [=] { Lane(0, 1); Lane(2, 1); Lane(4, 1); });
			One.At.Add(100, [this] { Arena->Wear(Thing, 2); });
			Scenes.Add(One);
		}
		{
			// The second phase: one row fires while the next one takes aim. The lines have to be seen through the smoke of the row before.
			FScene One = Scene60(TEXT("rows"), {100, 135, 170, 192, 215}, 230);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, Katana); Look(FVector(-430.0, 60.0, 215.0), FVector(420.0, 0.0, 60.0), 82.0f); };
			One.At.Add(5, [=] { Lane(0, 1); Lane(2, 1); });
			One.At.Add(115, [=] { Lane(1, 2); Lane(2, 2); });
			Scenes.Add(One);
		}
		{
			// Every line and circle on white lime, where a bright line has nothing dark around it: thin, thick, in the smoke, and a charge
			FScene One = Scene60(TEXT("white"), {30, 74, 92, 125, 160, 186}, 200);
			One.Set = [=, this]
			{
				Stand(hata::Rank::Samurai, Katana);
				Whiten();
				Arena->Rules().SetTransform(Arena->Me(), {0.0f, 0.4f}, {1.0f, 0.0f});
				Against(Enemy("enemy_musketeer"), 7.0f, 6.0f);
				Against(Enemy("enemy_charger"), 7.0f, -1.2f);
				Look(FVector(-430.0, 60.0, 215.0), FVector(420.0, 0.0, 60.0), 82.0f);
			};
			One.At.Add(5, [=, this]
			{
				Arena->State(A, TEXT("musketeer_aim"));
				Lane(2, 1);
				hata::HazardDef Circle;
				Circle.from = Circle.to = {4.2f, -4.6f};
				Circle.radius = 2.3f;
				Circle.warn = 80;
				Circle.active = 1;
				Arena->Rules().AddHazard(Circle);
			});
			One.At.Add(110, [=] { Lane(1, 2); Lane(2, 2); });
			One.At.Add(155, [this] { Attack(B, "move_charger_rush"); });
			Scenes.Add(One);
		}
		{
			FScene One = Scene60(TEXT("pot"), {14, 24, 45, 68, 71, 74, 78, 86, 105, 150, 200}, 210);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, Katana); Against(Enemy("enemy_bomber"), 7.5f, 1.8f); Behind(); };
			One.At.Add(4, [=, this] { Arena->Throw(A, {2.8f, -1.9f}, Pot()); });
			Scenes.Add(One);
		}
		{
			FScene One = Scene60(TEXT("kick"), {41, 46, 58, 72, 80}, 120);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, Katana); Against(Enemy("enemy_bomber"), 7.0f, 0.4f); Behind(); };
			One.At.Add(4, [=, this] { Thing = Arena->Throw(A, {1.5f, -0.5f}, Pot()); });
			One.At.Add(30, [this] { Arena->Rules().FindMutable(Arena->Me())->moveIndex = -1; Attack(Arena->Me(), "move_player_katana_1"); });
			One.At.Add(39, [this] { Arena->Kick(Thing, {1.0f, -0.25f}); });
			Scenes.Add(One);
		}
		{
			FScene One = Scene60(TEXT("keg"), {10, 40, 64, 67, 71, 80, 110}, 130);
			One.Set = [=, this]
			{
				Stand(hata::Rank::Samurai, Katana);
				hata::PropDef Keg = Cover(4.0f, -1.7f, 1, 0.35f);
				Keg.kind = hata::PropKind::Keg;
				Keg.blast = {3.0f, 0, 60, 0.0f};
				Thing = Put(Keg, TEXT("/Game/Hata/Environment/SM_WellStone_A.SM_WellStone_A"), 0.45f);
				Behind();
			};
			One.At.Add(4, [this] { Arena->Light(Thing); });
			Scenes.Add(One);
		}
		{
			// A ball in the bamboo, the last one that it can bear, a ball on stone
			FScene One = Scene60(TEXT("bundle"), {8, 34, 38, 48, 90}, 100);
			One.Set = [=, this]
			{
				Stand(hata::Rank::Samurai, Katana);
				Arena->Rules().SetTransform(Arena->Me(), {-0.6f, -0.9f}, {1.0f, 0.0f});
				Thing = Put(Cover(2.2f, 0.5f, 6, 0.7f), Bundle, 0.8f, 90.0f);
				Behind(330.0f, 180.0f, 90.0f);
			};
			One.At.Add(5, [this] { Arena->Wear(Thing, 1); });
			One.At.Add(32, [this] { Arena->Wear(Thing, 5); });
			Scenes.Add(One);
		}
		{
			FScene One = Scene60(TEXT("rack"), {8, 32, 38, 60}, 90);
			One.Set = [=, this]
			{
				Stand(hata::Rank::Samurai, Katana);
				hata::PropDef Rack = Cover(2.4f, -1.3f, 0, 0.5f);
				Rack.kind = hata::PropKind::Rack;
				Rack.posture = 40.0f;
				Thing = Put(Rack, TEXT("/Game/Hata/Environment/SM_FenceBamboo_A.SM_FenceBamboo_A"), 0.6f, 90.0f);
				Behind(330.0f, 180.0f, 90.0f);
			};
			One.At.Add(5, [this] { Arena->Wear(Thing, 0, 18.0f); });
			One.At.Add(30, [this] { Arena->Wear(Thing, 0, 30.0f); });
			Scenes.Add(One);
		}
		{
			FScene One = Scene60(TEXT("fire"), {12, 60, 110, 170, 200}, 210);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, Katana); Behind(); };
			One.At.Add(4, [this]
			{
				hata::HazardDef Def;
				Def.from = Def.to = {3.0f, -1.9f};
				Def.radius = 1.6f;
				Def.warn = 30;
				Def.active = 160;
				Def.every = 30;
				Arena->Rules().AddHazard(Def);
			});
			Scenes.Add(One);
		}
		{
			// The third phase of Gensai: he fills the big gun, the fuse turns white, it goes off in his arms; and the other way it can end
			FScene One = Scene60(TEXT("cannon"), {30, 75, 102, 106, 116, 140, 222, 226, 236, 262}, 280);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, Katana); Against(Enemy("boss_gensai"), 4.6f, -1.7f); Behind(); };
			const TPair<int32, const TCHAR*> States[] = {{4, TEXT("gensai_load")}, {60, TEXT("gensai_white")}, {100, TEXT("gensai_misfire")}, {160, TEXT("gensai_load")}, {190, TEXT("gensai_white")}, {220, TEXT("gensai_fire")}};
			for (const auto& [At, State] : States)
			{
				One.At.Add(At, [=, this]
				{
					Arena->State(A, State);
					if (FString(State) == TEXT("gensai_load"))
					{
						hata::Fighter* Boss = Arena->Rules().FindMutable(A);     // as ThinkCannon in BossGensai.cpp does it; the second time he still kneels
						Boss->phase = hata::Phase::Idle;
						Boss->moveIndex = -1;
						Attack(A, "move_gensai_cannon");
					}
					else if (FString(State) == TEXT("gensai_misfire"))
					{
						Arena->Rules().Break(hata::kNoFighter, A, 180, "gensai_misfire");
					}
				});
			}
			Scenes.Add(One);
		}
	}
	{
		// Three rounds of Gensai in real time, for the ear of Tools/Audio/check_rhythm.py: lines, volleys, calls and music on their ticks.
		FScene One;
		One.Name = TEXT("rhythm");
		One.bLive = true;
		One.Set = [=, this] { Stand(hata::Rank::Samurai, Katana); Against(Enemy("boss_gensai"), 9.0f, 3.0f); Behind(); };
		for (int32 i = 0; i < 3; ++i)
		{
			One.At.Add(60 + 330 * i, [=] { Lane(i % 2, 1 + i); Lane(3, 1 + i); });
		}
		One.Length = 60 + 330 * 3;
		Scenes.Add(One);
		// The same three rows as they follow each other in his second phase, every 110 ticks, so that the calls of one fall on the lines and
		// the volley of the next. In the last three volleys a fire pot goes off as well.
		One.Name = TEXT("threefold");
		One.At.Reset();
		for (int32 i = 0; i < 9; ++i)
		{
			One.At.Add(60 + 110 * i, [=, this]
			{
				Lane(i % 3, 1 + i % 3);
				Lane(i % 3 + 2, 1 + i % 3);
			});
			if (i >= 6)
			{
				One.At.Add(78 + 110 * i, [=, this] { Arena->Throw(A, {3.5f, -2.0f}, Pot()); });       // it goes off 5 ticks after the volley began
			}
		}
		One.Length = 60 + 110 * 8 + 330;
		Scenes.Add(One);
	}
	for (bool bHeld : {true, false})
	{
		FScene One;
		One.Name = bHeld ? TEXT("ground_held") : TEXT("ground_lime");
		if (bHeld)
		{
			One.Set = [=, this] { Stand(hata::Rank::Samurai, Katana); Against(Enemy("enemy_ashigaru_swarmer"), 1.8f, 0.0f); Behind(330.0f, 180.0f, 90.0f); };
			for (int32 i = 5; i < 45; ++i)
			{
				One.At.Add(i, [this] { hata::Fighter* Me = Arena->Rules().FindMutable(Arena->Me()); Me->phase = hata::Phase::Held; Me->holdTicks = 56; });
			}
			One.At.Add(45, [this] { Arena->Rules().FindMutable(Arena->Me())->phase = hata::Phase::Idle; });
			One.Pictures = {8, 48, 54};
		}
		else
		{
			One.Set = [=, this]
			{
				Stand(hata::Rank::Samurai, Katana);
				Arena->Rules().SetTransform(Arena->Me(), {-2.0f, 0.5f}, {1.0f, 0.0f});
				Whiten();
				Behind(560.0f, 190.0f, 120.0f);
			};
			for (int32 i = 5; i < 70; ++i)
			{
				One.At.Add(i, [this] { Arena->Rules().Submit(Arena->Me(), {CommandKind::Move, {1.0f, -0.15f}, ""}); });
			}
			One.Pictures = {25, 45, 65};
			One.Length = 80;
		}
		Scenes.Add(One);
	}
}

void AHataFxTour::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->GetViewTarget() != Eye)
	{
		Player->SetViewTarget(Eye);
		if (APawn* Pawn = Player->GetPawn())
		{
			Pawn->SetActorHiddenInGame(true);
			Pawn->SetActorEnableCollision(false);
		}
	}
	if (MeasuredFrame >= 0)
	{
		Measure();
		return;
	}
#if WITH_EDITOR
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		return;
	}
#endif
	if (Wait > 0)
	{
		if (--Wait == 0)
		{
			Tick60 = 0;
			++Scene;
		}
		return;
	}
	if (Filter == TEXT("alone"))
	{
		if (!MeasureAlone(DeltaSeconds)) { Finish(FString()); }
		return;
	}
	if (!Scenes.IsValidIndex(Scene))
	{
		Measure();
		return;
	}
	FScene& One = Scenes[Scene];
	if (One.bLive && !GetWorld()->GetAudioDeviceRaw())
	{
		TourAbsent.AddUnique(TEXT("a sound device"));        // -nosound: there is nothing to record
		UE_LOG(LogHata, Display, TEXT("HATA_FXTOUR left out %s, which records sound"), *One.Name);
		++Scene;
		return;
	}
	if (Tick60 == 0)
	{
		for (AActor* Prop : Props)
		{
			Prop->Destroy();
		}
		Props.Reset();
		Shown.Reset();
		Weapons.Reset();
		Arena->Clear();
		A = B = hata::kNoFighter;
		HataFxTour::FixedStep(!One.bLive);                           // one frame is one tick, however long a picture takes
		One.Set();
		Light(One.bNight);
		UHataFeedback* Feedback = GetWorld()->GetSubsystem<UHataFeedback>();
		Feedback->Attach(Arena, One.Name == TEXT("mix_red") ? TEXT("room_ch4_flag_field") : One.bLive && One.Name != TEXT("mix") ? TEXT("tour") : One.bNight ? TEXT("room_ch1_burnt_paddy") : TEXT("room_ch1_supply_road"));
		for (TActorIterator<AHataFxDirector> It(GetWorld()); It; ++It)
		{
			Fx = *It;
		}
		Fx->Stage(&Arena->Memory);
		Fx->SeesAsHe(hata::kNoFighter);
		Wait = -One.Settle;
	}
	if (One.Each) { One.Each(); }
	if (Wait < 0)                                // the scene stands still while light and exposure adapt
	{
		++Wait;
		Tick60 = 1;
#if WITH_EDITOR
		if (Wait == 0 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
		{
			Wait = -One.Settle;
		}
#endif
		return;
	}
	if (Tick60 == 1 && One.bLive && !bRecording)     // a frame can be shorter than a tick and come here twice
	{
		bRecording = true;
		USoundSubmix& Main = GetWorld()->GetAudioDeviceRaw()->GetMainSubmixObject();
		Main.SetSubmixOutputVolume(this, 0.0f);          // comes after the recording in the chain
		UAudioMixerBlueprintLibrary::StartRecordingOutput(this, One.Length / 60.0f + 2.0f, &Main);
		UE_LOG(LogHata, Display, TEXT("HATA_SOUND recording"));
		Owed = 0.0f;
	}
	Owed = One.bLive ? FMath::Min(Owed + DeltaSeconds * hata::kTicksPerSecond, 8.0f) : 1.0f;
	for (; One.bLive && Owed >= 2.0f && Tick60 < One.Length; Owed -= 1.0f, ++Tick60)       // more than one tick of the rules in this frame
	{
		if (const TFunction<void()>* Do = One.At.Find(Tick60))
		{
			(*Do)();
		}
		Arena->Step();
	}
	if (Owed < 1.0f)
	{
		return;
	}
	Owed -= 1.0f;
	if (const TFunction<void()>* Do = One.At.Find(Tick60))
	{
		(*Do)();
	}
	Arena->Step();
	Arm();
	for (const auto& [Id, Body] : Shown)
	{
		if (Body.IsValid() && !Arena->Rules().FindProp(Id))
		{
			// Of a cart its pieces are left, in the same frame, as FHataArenaThings::TakeDown does it.
			UStaticMeshComponent* Was = Body->FindComponentByClass<UStaticMeshComponent>();
			if (Was && Was->GetStaticMesh() && Was->GetStaticMesh()->GetName().StartsWith(TEXT("SM_RoomRedCart")))
			{
				Was->SetStaticMesh(TourLoad<UStaticMesh>(TEXT("/Game/Hata/Maps/Kit/Meshes/SM_RoomRedCart_C.SM_RoomRedCart_C")));
				continue;
			}
			Body->SetActorHiddenInGame(true);
		}
	}
	if (One.Pictures.Contains(Tick60))
	{
		const FString Path = Folder / FString::Printf(TEXT("%s_%03d.png"), *One.Name, Tick60);
		FScreenshotRequest::RequestScreenshot(Path, false, false);
		++Shots;
	}
	if (++Tick60 > One.Length)
	{
		UE_LOG(LogHata, Display, TEXT("HATA_FXTOUR scene %s"), *One.Name);
		CountLost(One.Name);
		if (One.bLive)
		{
			USoundSubmix& Main = GetWorld()->GetAudioDeviceRaw()->GetMainSubmixObject();
			bRecording = false;
			UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, One.Name, Folder, &Main);
		}
		Tick60 = 0;
		++Scene;
	}
}

void AHataFxTour::CountLost(const FString& Where)
{
	const TCHAR* const Names[] = {TEXT("sparks"), TEXT("dust"), TEXT("debris"), TEXT("trails"), TEXT("flashes"), TEXT("flames"), TEXT("marks"), TEXT("smoke"), TEXT("glows")};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(EHataSheet::Count));
	for (int32 i = 0; i < UE_ARRAY_COUNT(Names); ++i)
	{
		const int32 Lost = Fx->ParticlesLost(static_cast<EHataSheet>(i));
		if (Lost > LostBefore[i])
		{
			UE_LOG(LogHata, Display, TEXT("HATA_FXTOUR %s: %d %s cut short by newer ones"), *Where, Lost - LostBefore[i], Names[i]);
		}
		LostBefore[i] = Lost;
	}
}

void AHataFxTour::Measure()
{
	FStatUnitData* Unit = GetWorld()->GetGameViewport() ? GetWorld()->GetGameViewport()->GetStatUnitData() : nullptr;
	if (MeasuredFrame < 0)
	{
		if (!Filter.IsEmpty() && !Filter.Contains(TEXT("cost")))
		{
			Finish(FString());
			return;
		}
		HataFxTour::FixedStep(false);
		// First six enemies who all swing at once, four fires, the player cutting back, at night in a burnt room. Then, by day, the second
		// phase of Gensai: every 110 ticks one row fires two lanes into the smoke of the last, and something goes off in between.
		Tick60 = 0;
		Arena->Clear();
		Weapons.Reset();
		for (AActor* Prop : Props) { Prop->Destroy(); }
		Props.Reset();
		Dress(Arena->BodyOf(Arena->Add(Kit(hata::Rank::Samurai), Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f}, true)), TEXT("SM_Katana_A"));
		if (bGuns)
		{
			for (int32 i = 0; i < 4; ++i)
			{
				Dress(Arena->BodyOf(Arena->Add(Enemy(i ? "enemy_musketeer" : "boss_gensai"), Team::Enemy, {4.0f + i, 3.0f - 2.0f * i}, {-1.0f, 0.0f}, false)), TEXT("SM_AshigaruSpear_A"));
			}
		}
		for (int32 i = 0; i < (bGuns ? 0 : 6); ++i)
		{
			const float Turn = 6.283f * i / 6.0f;
			const hata::Vec2 At{1.9f * FMath::Cos(Turn), 1.9f * FMath::Sin(Turn)};
			Dress(Arena->BodyOf(Arena->Add(Enemy(i % 2 ? "enemy_ashigaru_swarmer" : "boss_gonzo"), Team::Enemy, At, hata::Normalized({-At.x, -At.y}), false)), TEXT("SM_AshigaruSpear_A"));
			if (i < 4)
			{
				AStaticMeshActor* Basket = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(420.0 * FMath::Cos(Turn + 0.4f), 420.0 * FMath::Sin(Turn + 0.4f), 0.0), FRotator::ZeroRotator);
				Basket->SetMobility(EComponentMobility::Movable);
				Basket->GetStaticMeshComponent()->SetStaticMesh(TourLoad<UStaticMesh>(TEXT("/Game/Hata/Props/SM_FireBasket_A.SM_FireBasket_A")));
				Props.Add(Basket);
			}
		}
		Light(!bGuns);
		Behind(560.0f, 260.0f, 0.0f);
		GetWorld()->GetSubsystem<UHataFeedback>()->Attach(Arena, TEXT("room_ch1_burnt_paddy"));
		for (TActorIterator<AHataFxDirector> It(GetWorld()); It; ++It)
		{
			Fx = *It;                                                        // no scene ran before when only the cost was asked for
		}
		for (const TCHAR* Command : {TEXT("t.MaxFPS 0"), TEXT("r.VSync 0"), TEXT("stat unit")})
		{
			if (!bGuns)                                                      // the last one is a switch: a second time it would stop the clocks
			{
				GEngine->Exec(GetWorld(), Command);
			}
		}
		MeasuredFrame = 0;
		return;
	}
	for (const hata::Fighter& F : std::vector<hata::Fighter>(Arena->Rules().Fighters()))
	{
		hata::Fighter* Live = Arena->Rules().FindMutable(F.id);
		Live->health = Live->def.maxHealth;                                  // nobody may fall, so every block of frames shows the same fight
		Live->stamina = Live->def.maxStamina;
		Live->posture = 0.0f;
		if (F.phase == hata::Phase::Idle && !bGuns)
		{
			const bool bMine = F.id == Arena->Me();
			Attack(F.id, bMine ? "move_player_katana_3" : F.def.id == "boss_gonzo" ? (Tick60 % 120 < 60 ? "move_gonzo_sweep" : "move_gonzo_thrust") : "move_ashigaru_slash");
		}
	}
	if (bGuns && Tick60 % 110 == 0)
	{
		const int32 Row = Tick60 / 110 % 3;
		AimLane(Row, Row + 1);
		AimLane(Row + 2, Row + 1);
		hata::HazardDef Pot;
		Pot.from = Pot.to = {3.0f, Row - 1.0f};
		Pot.radius = 2.3f;
		Pot.warn = 45;
		Pot.active = 1;
		Arena->Rules().AddHazard(Pot);
	}
	Arena->Step();
	Arm();
	++Tick60;
	const int32 Block = MeasuredFrame / TourBlockFrames, Inside = MeasuredFrame % TourBlockFrames, On = Block % 3;
	if (Inside == 0)
	{
		Fx->SetShown(On > 0, On > 1);
	}
	if (Inside > 10 && Block >= 3 && Unit)                                   // the first round only warms up
	{
		Costs[On][0].Add(Unit->RawGameThreadTime);
		Costs[On][1].Add(Unit->RawRenderThreadTime);
		Costs[On][2].Add(Unit->RawGPUFrameTime[0]);
		Costs[On][3].Add(float(Fx->LastTickMs()));
	}
	if (Block == 5 && Inside == 25)
	{
		FScreenshotRequest::RequestScreenshot(Folder / (bGuns ? TEXT("worst_guns.png") : TEXT("worst_case.png")), false, false);
		++Shots;
	}
	if (++MeasuredFrame >= TourBlocks * TourBlockFrames)
	{
		const TCHAR* Names[] = {TEXT("game thread"), TEXT("render thread"), TEXT("GPU"), TEXT("own tick")};
		for (int32 i = 0; i < 4; ++i)
		{
			for (int32 k = 0; k < 3; ++k)
			{
				UE_LOG(LogHata, Display, TEXT("HATA_FXTOUR cost %s%s %s: %.2f ms, one frame in ten above %.2f ms"), bGuns ? TEXT("of guns, ") : TEXT(""), Names[i], TourVariants[k], TourShare(Costs[k][i], 0.5f), TourShare(Costs[k][i], 0.9f));
				Costs[k][i].Reset();
			}
		}
		CountLost(bGuns ? TEXT("cost of guns") : TEXT("cost"));
		if (!bGuns)
		{
			bGuns = true;
			MeasuredFrame = -1;
			return;
		}
		Finish(FString());
	}
}

void AHataFxTour::Finish(const FString& Problem)
{
	SetActorTickEnabled(false);
	const FString Absent = TourAbsent.IsEmpty() ? FString() : TEXT("INCOMPLETE, missing: ") + FString::Join(TourAbsent, TEXT(", "));
	const FString Result = !Problem.IsEmpty() ? TEXT("FAIL ") + Problem : !Absent.IsEmpty() ? Absent : FString(TEXT("PASS"));
	UE_LOG(LogHata, Display, TEXT("HATA_FXTOUR %s, %d pictures in %s"), *Result, Shots, *Folder);
	// The line above is what counts: on Mac the engine drops the status and always exits with 0.
	FPlatformMisc::RequestExitWithStatus(false, !Problem.IsEmpty() ? 1 : !Absent.IsEmpty() ? 3 : 0);
}
