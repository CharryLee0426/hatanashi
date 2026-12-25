#include "HataAnimReview.h"
#include "HataAnimStage.h"
#include "HataAnimBody.h"
#include "HataAnimClips.h"
#include "HataAnimKit.h"
#include "HataData.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Algo/AnyOf.h"
#include "CanvasTypes.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "ContentStreaming.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "TextureResource.h"
#include "UObject/UObjectIterator.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

namespace
{
	constexpr float ReviewTick = 1.0f / 60.0f;

	struct FOwner
	{
		const TCHAR* Prefix;
		const TCHAR* Id;
		hata::Rank Rank;
	};
	// Whose body shows a clip. The first matching row counts.
	const FOwner ClipOwners[] = {
		{TEXT("genkei_five"), TEXT("boss_genkei_last"), hata::Rank::Peasant},
		{TEXT("genkei_spent"), TEXT("boss_genkei_last"), hata::Rank::Peasant}, {TEXT("genkei_asks"), TEXT("boss_genkei_last"), hata::Rank::Peasant}, {TEXT("genkei_yields"), TEXT("boss_genkei_last"), hata::Rank::Peasant}, {TEXT("genkei_sit"), TEXT("boss_genkei_last"), hata::Rank::Peasant}, {TEXT("genkeilast_"), TEXT("boss_genkei_last"), hata::Rank::Peasant},
		{TEXT("genkei_brace"), TEXT("boss_genkei_keep"), hata::Rank::Peasant}, {TEXT("genkei_thrust"), TEXT("boss_genkei_keep"), hata::Rank::Peasant}, {TEXT("genkei_charge"), TEXT("boss_genkei_keep"), hata::Rank::Peasant}, {TEXT("genkei_stuck"), TEXT("boss_genkei_keep"), hata::Rank::Peasant}, {TEXT("genkei_open"), TEXT("boss_genkei_keep"), hata::Rank::Peasant},
		{TEXT("genkeispear_"), TEXT("boss_genkei_keep"), hata::Rank::Peasant}, {TEXT("genkei"), TEXT("boss_genkei_sword"), hata::Rank::Peasant}, {TEXT("attendant_"), TEXT("enemy_attendant"), hata::Rank::Peasant},
		{TEXT("monk_muster"), TEXT("enemy_monk_of_the_keep"), hata::Rank::Peasant}, {TEXT("down_rise_back_spear"), TEXT("enemy_spear_wall"), hata::Rank::Peasant}, {TEXT("down_rise_spear"), TEXT("enemy_spear_wall"), hata::Rank::Peasant},
		{TEXT("down_rise_back_bow"), TEXT("enemy_archer"), hata::Rank::Peasant}, {TEXT("down_rise_bow"), TEXT("enemy_archer"), hata::Rank::Peasant}, {TEXT("down_rise_back_gun"), TEXT("enemy_musketeer"), hata::Rank::Peasant}, {TEXT("down_rise_gun"), TEXT("enemy_musketeer"), hata::Rank::Peasant},
		{TEXT("down_rise_back_pot"), TEXT("enemy_bomber"), hata::Rank::Peasant}, {TEXT("down_rise_pot"), TEXT("enemy_bomber"), hata::Rank::Peasant}, {TEXT("down_rise_back_shadow"), TEXT("enemy_ambusher"), hata::Rank::Peasant}, {TEXT("down_rise_shadow"), TEXT("enemy_ambusher"), hata::Rank::Peasant},
		{TEXT("down_rise_back_fork"), TEXT("enemy_grappler"), hata::Rank::Peasant}, {TEXT("down_rise_fork"), TEXT("enemy_grappler"), hata::Rank::Peasant}, {TEXT("down_rise_back_drum"), TEXT("enemy_drummer"), hata::Rank::Peasant}, {TEXT("down_rise_drum"), TEXT("enemy_drummer"), hata::Rank::Peasant},
		{TEXT("down_rise_back_bundle"), TEXT("enemy_shield_bearer"), hata::Rank::Peasant}, {TEXT("down_rise_bundle"), TEXT("enemy_shield_bearer"), hata::Rank::Peasant}, {TEXT("down_rise"), TEXT("enemy_ashigaru_swarmer"), hata::Rank::Peasant},
		{TEXT("sakube_sit"), TEXT("npc_sakube"), hata::Rank::Peasant}, {TEXT("alin_read"), TEXT("npc_alin_in_the_keep"), hata::Rank::Peasant}, {TEXT("alin_walk"), TEXT("npc_alin_in_the_keep"), hata::Rank::Peasant}, {TEXT("boat_sit"), TEXT("npc_rabbit_man"), hata::Rank::Peasant}, {TEXT("sakichi_sleep"), TEXT("player"), hata::Rank::Taisho}, {TEXT("hub_sling"), TEXT("npc_wounded_a"), hata::Rank::Peasant}, {TEXT("hub_lie"), TEXT("npc_wounded_c"), hata::Rank::Peasant},
		{TEXT("soldier_sit_wall"), TEXT("enemy_red_wall"), hata::Rank::Peasant}, {TEXT("soldier_rise_wall"), TEXT("enemy_red_wall"), hata::Rank::Peasant}, {TEXT("soldier_answer_wall"), TEXT("enemy_red_wall"), hata::Rank::Peasant},
		{TEXT("soldier_sit"), TEXT("enemy_red_swarmer"), hata::Rank::Peasant}, {TEXT("soldier_rise"), TEXT("enemy_red_swarmer"), hata::Rank::Peasant}, {TEXT("soldier_answer"), TEXT("enemy_red_swarmer"), hata::Rank::Peasant},
		{TEXT("ally_"), TEXT("ally_toothless"), hata::Rank::Peasant}, {TEXT("embroider"), TEXT("npc_embroiderer_old"), hata::Rank::Peasant}, {TEXT("board_boat"), TEXT("npc_ferry_folk"), hata::Rank::Peasant},
		{TEXT("monk_"), TEXT("enemy_monk"), hata::Rank::Peasant}, {TEXT("naginata_"), TEXT("enemy_monk"), hata::Rank::Peasant}, {TEXT("drum_"), TEXT("enemy_drummer"), hata::Rank::Peasant},
		{TEXT("order_"), TEXT("player"), hata::Rank::Taisho}, {TEXT("flag_"), TEXT("player"), hata::Rank::Hatamoto}, {TEXT("higaki_"), TEXT("boss_higaki"), hata::Rank::Peasant},
		{TEXT("duel_"), TEXT("enemy_duelist"), hata::Rank::Peasant}, {TEXT("shadow_"), TEXT("enemy_ambusher"), hata::Rank::Peasant}, {TEXT("fork_"), TEXT("enemy_grappler"), hata::Rank::Peasant},
		{TEXT("dual_"), TEXT("boss_saku"), hata::Rank::Peasant}, {TEXT("twin_"), TEXT("boss_saku"), hata::Rank::Peasant}, {TEXT("saku_"), TEXT("boss_saku"), hata::Rank::Peasant},
		{TEXT("nozomi_"), TEXT("boss_nozomi"), hata::Rank::Peasant},
		{TEXT("old_rise_spear"), TEXT("enemy_wall_old"), hata::Rank::Peasant}, {TEXT("old_settle_spear"), TEXT("enemy_wall_old"), hata::Rank::Peasant},
		{TEXT("old_rise_bow"), TEXT("enemy_archer_old"), hata::Rank::Peasant}, {TEXT("old_settle_bow"), TEXT("enemy_archer_old"), hata::Rank::Peasant},
		{TEXT("old_kneel_spear"), TEXT("enemy_wall_old"), hata::Rank::Peasant}, {TEXT("old_kneel_bow"), TEXT("enemy_archer_old"), hata::Rank::Peasant},
		{TEXT("old_"), TEXT("enemy_swarmer_old"), hata::Rank::Peasant},
		{TEXT("alin_"), TEXT("npc_alin"), hata::Rank::Peasant}, {TEXT("write_kneel"), TEXT("player"), hata::Rank::Samurai}, {TEXT("talk_"), TEXT("player"), hata::Rank::Samurai},
		{TEXT("pot_kick_katana"), TEXT("player"), hata::Rank::Samurai}, {TEXT("pot_kick"), TEXT("player"), hata::Rank::Ashigaru}, {TEXT("held"), TEXT("player"), hata::Rank::Samurai},
		{TEXT("gun_"), TEXT("enemy_musketeer"), hata::Rank::Peasant}, {TEXT("bundle_"), TEXT("enemy_shield_bearer"), hata::Rank::Peasant}, {TEXT("pot_"), TEXT("enemy_bomber"), hata::Rank::Peasant},
		{TEXT("gensai_"), TEXT("boss_gensai"), hata::Rank::Peasant}, {TEXT("soldier_"), TEXT("npc_sentry"), hata::Rank::Peasant}, {TEXT("captive_"), TEXT("npc_captive"), hata::Rank::Peasant},
		{TEXT("villager_"), TEXT("npc_sugino_villager"), hata::Rank::Peasant}, {TEXT("crowd_"), TEXT("npc_kneeler"), hata::Rank::Peasant},
		{TEXT("spear_wall"), TEXT("enemy_spear_wall"), hata::Rank::Peasant}, {TEXT("wall_"), TEXT("enemy_spear_wall"), hata::Rank::Peasant},
		{TEXT("player_sickle"), TEXT("player"), hata::Rank::Peasant}, {TEXT("player_bamboo"), TEXT("player"), hata::Rank::Peasant}, {TEXT("peasant_"), TEXT("player"), hata::Rank::Peasant},
		{TEXT("player_spear"), TEXT("player"), hata::Rank::Ashigaru}, {TEXT("spear_"), TEXT("player"), hata::Rank::Ashigaru},
		{TEXT("player_katana"), TEXT("player"), hata::Rank::Samurai}, {TEXT("katana_"), TEXT("player"), hata::Rank::Samurai},
		{TEXT("ashigaru"), TEXT("enemy_ashigaru_swarmer"), hata::Rank::Peasant}, {TEXT("charger"), TEXT("enemy_charger"), hata::Rank::Peasant},
		{TEXT("archer"), TEXT("enemy_archer"), hata::Rank::Peasant}, {TEXT("bow_"), TEXT("enemy_archer"), hata::Rank::Peasant},
		{TEXT("gonzo"), TEXT("boss_gonzo"), hata::Rank::Peasant}, {TEXT("hub_kneel"), TEXT("npc_nun"), hata::Rank::Peasant},
		{TEXT("hub_squat"), TEXT("npc_child"), hata::Rank::Peasant}, {TEXT("hub_slouch"), TEXT("npc_kahei"), hata::Rank::Peasant}, {TEXT("hub_"), TEXT("npc_yoichi"), hata::Rank::Peasant},
	};

	struct FCivilian { const TCHAR* Id; const TCHAR* Room; const TCHAR* State; };
	// Who does not fight in chapter 2, in which room, and what he does there; and those who do fight, as they stand and wait.
	const FCivilian Civilians[] = {{TEXT("npc_kneeler"), nullptr, nullptr}, {TEXT("npc_kneeler_b"), nullptr, nullptr}, {TEXT("npc_nun"), nullptr, TEXT("talk")}, {TEXT("npc_captive"), nullptr, nullptr}, {TEXT("npc_captive_b"), nullptr, nullptr},
		{TEXT("npc_sentry"), nullptr, TEXT("turn")}, {TEXT("npc_sentry_b"), nullptr, TEXT("turn")}, {TEXT("npc_sugino_villager"), nullptr, TEXT("kneel")}, {TEXT("npc_sugino_villager"), nullptr, TEXT("flee")},
		{TEXT("npc_sugino_villager"), nullptr, TEXT("talk")}, {TEXT("npc_saltpeter_maker"), nullptr, TEXT("talk")}, {TEXT("npc_toothless"), nullptr, TEXT("talk")}, {TEXT("npc_toothless"), TEXT("room_ch2_sugino"), TEXT("talk")},
		{TEXT("npc_lean_soldier"), nullptr, TEXT("talk")}, {TEXT("npc_lean_soldier"), TEXT("room_ch2_sugino"), TEXT("talk")}, {TEXT("npc_messenger"), nullptr, TEXT("talk")}, {TEXT("npc_sugino_headman"), nullptr, TEXT("talk")},
		{TEXT("enemy_musketeer"), nullptr, nullptr}, {TEXT("enemy_shield_bearer"), nullptr, nullptr}, {TEXT("enemy_bomber"), nullptr, nullptr}, {TEXT("boss_gensai"), nullptr, nullptr},
		{TEXT("npc_alin"), nullptr, TEXT("talk")}, {TEXT("npc_kneeler_town"), nullptr, nullptr}, {TEXT("npc_kneeler_town_b"), nullptr, nullptr}, {TEXT("npc_kneeler_town_c"), nullptr, nullptr},
		{TEXT("enemy_duelist"), nullptr, nullptr}, {TEXT("enemy_grappler"), nullptr, nullptr}, {TEXT("enemy_ambusher"), nullptr, TEXT("ambusher_hide")}, {TEXT("boss_saku"), nullptr, nullptr}, {TEXT("boss_nozomi"), nullptr, nullptr},
		{TEXT("enemy_monk"), nullptr, TEXT("monk_stands")}, {TEXT("enemy_drummer"), nullptr, nullptr}, {TEXT("boss_higaki"), nullptr, nullptr},
		{TEXT("ally_toothless"), nullptr, nullptr}, {TEXT("ally_yahei"), nullptr, nullptr}, {TEXT("ally_saburota"), nullptr, nullptr},
		{TEXT("enemy_red_wall"), nullptr, TEXT("man_sits")}, {TEXT("enemy_red_swarmer"), nullptr, TEXT("man_sits")}, {TEXT("enemy_red_ladle"), nullptr, TEXT("man_sits")},
		{TEXT("npc_embroiderer"), nullptr, nullptr}, {TEXT("npc_embroiderer_b"), nullptr, nullptr}, {TEXT("npc_embroiderer_c"), nullptr, nullptr}, {TEXT("npc_embroiderer_old"), nullptr, TEXT("talk")},
		{TEXT("npc_red_sitter"), nullptr, nullptr}, {TEXT("npc_red_sitter_b"), nullptr, nullptr}, {TEXT("npc_ferry_folk"), nullptr, TEXT("aboard")}, {TEXT("npc_ferry_folk_b"), nullptr, TEXT("aboard")}, {TEXT("npc_ferry_folk_c"), nullptr, TEXT("aboard")},
		{TEXT("npc_wounded_a"), nullptr, TEXT("talk")}, {TEXT("npc_wounded_b"), nullptr, TEXT("talk")}, {TEXT("npc_wounded_c"), nullptr, nullptr}, {TEXT("npc_alin_in_the_keep"), nullptr, TEXT("talk")}};

	const FOwner& ClipOwner(const FString& Clip)
	{
		for (const FOwner& Owner : ClipOwners)
		{
			if (Clip.StartsWith(Owner.Prefix))
			{
				return Owner;
			}
		}
		return ClipOwners[0];
	}

	// The clip of somebody who stands the other way round is shown on her who does.
	const FOwner& ReviewOwner(const FString& Clip)
	{
		static const FOwner Turned = {TEXT(""), TEXT("boss_nozomi"), hata::Rank::Peasant};
		return Clip.EndsWith(TEXT("_m")) ? Turned : ClipOwner(Clip);
	}
}

AHataAnimReviewGameMode::AHataAnimReviewGameMode()
{
	DefaultPawnClass = nullptr;
}

void AHataAnimReviewGameMode::StartPlay()
{
	Super::StartPlay();
	GetWorld()->SpawnActor<AHataAnimReview>();
}

AHataAnimReview::AHataAnimReview()
{
	PrimaryActorTick.bCanEverTick = true;
	Camera = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Camera"));
	RootComponent = Camera;
	Camera->bCaptureEveryFrame = false;
	Camera->bCaptureOnMovement = false;
	Camera->bAlwaysPersistRenderingState = true;
	Camera->CaptureSource = SCS_FinalColorLDR;
	FPostProcessSettings& Post = Camera->PostProcessSettings;
	Post.bOverride_AutoExposureMethod = Post.bOverride_AutoExposureBias = Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureMethod = AEM_Manual;
	Post.AutoExposureBias = 2.6f;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Post.bOverride_VignetteIntensity = Post.bOverride_MotionBlurAmount = Post.bOverride_BloomIntensity = true;
	Post.VignetteIntensity = Post.MotionBlurAmount = Post.BloomIntensity = 0.0f;
}

void AHataAnimReview::Say(const FString& Line)
{
	UE_LOG(LogHata, Display, TEXT("%s"), *Line);
}

bool AHataAnimReview::Wanted(const FString& Name) const
{
	return Only.IsEmpty() || Only.ContainsByPredicate([&Name](const FString& Pattern) { return Name.MatchesWildcard(Pattern); });
}

bool AHataAnimReview::LoadData()
{
	hata::JsonValue Moves;
	return HataData::Read(TEXT("combat/player_moves.json"), Moves).ok && hata::LoadFighter(Moves, Player).ok && hata::LoadKits(Moves, Player, Kits).ok
		&& HataData::ForEach(TEXT("enemies"), [this](const hata::JsonValue& Json)
		{
			hata::Result Read;
			for (const hata::JsonValue& Entry : Json.Find("enemies")->array)
			{
				Read = Read.ok ? hata::LoadEnemy(Entry, Enemies.emplace_back()) : Read;
			}
			return Read;
		}).ok
		&& HataData::ForEach(TEXT("bosses"), [this](const hata::JsonValue& Json)
		{
			hata::Result Read;
			for (const hata::JsonValue& Entry : Json.Find("bosses")->array)
			{
				Read = Read.ok ? hata::LoadBoss(Entry, Bosses.emplace_back()) : Read;
			}
			return Read;
		}).ok;
}

const hata::FighterDef* AHataAnimReview::DefOf(const FString& Id) const
{
	// Each of the three bodies of the last boss, with the moves that he has in that one: they are named after it in SourceArt/scripts.
	if (Id.StartsWith(TEXT("boss_genkei_")))
	{
		static TMap<FString, hata::FighterDef> Parts;
		const hata::FighterDef* Whole = DefOf(TEXT("boss_genkei"));
		if (Whole == &Player) { return Whole; }
		if (!Parts.Contains(Id))
		{
			hata::FighterDef Part = *Whole;
			Part.id = HataUnits::ToStd(Id);
			std::erase_if(Part.moves, [&Id](const hata::MoveDef& Move)
			{
				const FString Name = HataUnits::ToText(Move.id);
				const bool bFive = Name.Contains(TEXT("_five_")), bSpear = Name.Contains(TEXT("_thrust_")) || Name.EndsWith(TEXT("_brace")) || Name.EndsWith(TEXT("_charge")) || Name.EndsWith(TEXT("_stuck"));
				return Id.EndsWith(TEXT("_last")) ? !bFive : Id.EndsWith(TEXT("_keep")) ? !bSpear : bFive || bSpear;
			});
			Parts.Add(Id, MoveTemp(Part));
		}
		return &Parts[Id];
	}
	const std::string Key = HataUnits::ToStd(Id);
	for (const hata::EnemyDef& Enemy : Enemies)
	{
		if (Enemy.fighter.id == Key)
		{
			return &Enemy.fighter;
		}
	}
	for (const hata::BossDef& Boss : Bosses)
	{
		if (Boss.fighter.id == Key)
		{
			return &Boss.fighter;
		}
		for (const hata::BossMember& One : Boss.members)
		{
			if (One.fighter.id == Key)
			{
				return &One.fighter;
			}
		}
	}
	return &Player;
}

void AHataAnimReview::BuildRoom()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	const auto Slab = [this, Cube](const FVector& Place, const FVector& Scale, const FRotator& Turn = FRotator::ZeroRotator)
	{
		AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(Place, Turn);
		Actor->SetMobility(EComponentMobility::Movable);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Actor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
		Actor->GetStaticMeshComponent()->SetCollisionObjectType(ECC_WorldStatic);
		Actor->SetActorScale3D(Scale);
	};
	Slab(FVector(0.0, 0.0, -50.0), FVector(60.0, 60.0, 1.0));
	for (const FVector2D& Side : {FVector2D(1, 0), FVector2D(-1, 0), FVector2D(0, 1), FVector2D(0, -1)})
	{
		Slab(FVector(Side.X, Side.Y, 0.0) * 1800.0 + FVector(0.0, 0.0, 300.0), FVector(Side.X != 0 ? 0.5 : 40.0, Side.Y != 0 ? 0.5 : 40.0, 8.0));
	}
	// Rough ground for the feet, out of the way of everything else: two low steps and a ramp.
	Slab(FVector(-900.0, 900.0, 4.0), FVector(1.2, 3.0, 0.16));
	Slab(FVector(-1000.0, 900.0, 11.0), FVector(1.0, 3.0, 0.22));
	Slab(FVector(-900.0, 1350.0, 10.0), FVector(4.0, 2.0, 0.3), FRotator(12.0, 0.0, 0.0));

	const auto Lamp = [this](const FRotator& Turn, float Lux, const FLinearColor& Tint, bool bShadow)
	{
		UDirectionalLightComponent* Light = NewObject<UDirectionalLightComponent>(this);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetupAttachment(RootComponent);
		Light->SetUsingAbsoluteRotation(true);
		Light->SetIntensity(Lux);
		Light->SetLightColor(Tint);
		Light->SetCastShadows(bShadow);
		Light->SetWorldRotation(Turn);
		Light->RegisterComponent();
	};
	Lamp(FRotator(-48.0, 35.0, 0.0), 4.2f, FLinearColor(1.0f, 0.95f, 0.86f), true);
	Lamp(FRotator(-25.0, -150.0, 0.0), 1.8f, FLinearColor(0.75f, 0.86f, 1.0f), false);
	Lamp(FRotator(-10.0, -60.0, 0.0), 1.1f, FLinearColor(0.9f, 0.93f, 1.0f), false);
}

AHataFighter* AHataAnimReview::Spawn(const FString& Id, hata::Rank Rank, const FVector& Place, double Yaw)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AHataFighter* Actor = GetWorld()->SpawnActor<AHataFighter>(AHataFighter::StaticClass(), Place + FVector(0.0, 0.0, 90.0), FRotator(0.0, Yaw, 0.0), Params);
	Actor->GetCharacterMovement()->DisableMovement();
	Actor->GetCharacterMovement()->SetComponentTickEnabled(false);
	Actor->DefId = Id;
	Actor->Visual->Setup(Id, Rank);
	return Actor;
}

// --- Pictures ---------------------------------------------------------------------------------------------------------------

void AHataAnimReview::BeginSheet(int32 InColumns, FIntPoint InTile)
{
	Columns = InColumns;
	Tile = InTile;
	Shots = Pending = 0;
	Pixels.Reset();
	for (TObjectPtr<UTextureRenderTarget2D>& Target : Tiles)
	{
		Target = nullptr;
	}
	Tiles.SetNum(8);
	for (TObjectPtr<UTextureRenderTarget2D>& Target : Tiles)
	{
		Target = NewObject<UTextureRenderTarget2D>(this);
		Target->RenderTargetFormat = RTF_RGBA8;
		Target->ClearColor = FLinearColor::Black;
		Target->InitAutoFormat(Tile.X, Tile.Y);
		Target->UpdateResourceImmediate(true);
	}
}

void AHataAnimReview::Shoot(const FView& View, const FString& Label)
{
	UTextureRenderTarget2D* Target = Tiles[Pending];
	Camera->SetWorldLocationAndRotation(View.From, (View.At - View.From).Rotation());
	Camera->FOVAngle = View.Fov;
	Camera->TextureTarget = Target;
	Camera->CaptureScene();
	if (!Label.IsEmpty())
	{
		FCanvas Canvas(Target->GameThread_GetRenderTargetResource(), nullptr, GetWorld(), GetWorld()->GetFeatureLevel());
		Canvas.DrawShadowedString(5.0f, 4.0f, *Label, GEngine->GetSmallFont(), FLinearColor(1.0f, 0.85f, 0.3f));
		Canvas.Flush_GameThread();
	}
	if (++Pending == Tiles.Num())
	{
		Collect();
	}
}

void AHataAnimReview::Collect()
{
	for (int32 I = 0; I < Pending; ++I, ++Shots)
	{
		TArray<FColor> Read;
		Tiles[I]->GameThread_GetRenderTargetResource()->ReadPixels(Read);
		const int32 Row = Shots / Columns, Column = Shots % Columns, Width = Columns * Tile.X;
		if (Pixels.Num() < Width * Tile.Y * (Row + 1))
		{
			Pixels.SetNumZeroed(Width * Tile.Y * (Row + 1));
		}
		for (int32 Y = 0; Y < Tile.Y && Read.Num() == Tile.X * Tile.Y; ++Y)
		{
			for (int32 X = 0; X < Tile.X; ++X)
			{
				FColor Pixel = Read[Y * Tile.X + X];
				Pixel.A = 255;
				Pixels[(Row * Tile.Y + Y) * Width + Column * Tile.X + X] = Pixel;
			}
		}
	}
	Pending = 0;
}

void AHataAnimReview::EndSheet(const FString& Name)
{
	Collect();
	const int32 Width = Columns * Tile.X, Height = Pixels.Num() / FMath::Max(Width, 1);
	const FString File = Folder / Name + TEXT(".jpg");
	if (Height == 0 || !FImageUtils::SaveImageByExtension(*File, FImageView(Pixels.GetData(), Width, Height), 88))
	{
		++Problems;
		Say(TEXT("cannot write ") + File);
	}
}

void AHataAnimReview::Pose(AHataFighter& Actor, FHataAnimKit& Kit, const FHataAnimClip& Clip, float Frame)
{
	UHataFighterVisual& Visual = *Actor.Visual;
	FHataAnimRequest& Request = Visual.Solver->Request;
	Request = FHataAnimRequest();
	Request.bFeet = false;
	Request.MeshToWorld = Visual.Body->GetComponentTransform();
	Visual.Solver->Reset();                                   // or the hand of the last picture would still lie where the shaft was
	Request.Samples.Add({&Clip, Visual.Load(&Clip), Frame, 1.0f});
	Visual.Body->TickAnimation(0.0f, false);
	Visual.Body->RefreshBoneTransforms();
	hata::Fighter Fighter;
	Fighter.phase = Frame < Clip.Startup ? hata::Phase::Startup : hata::Phase::Recovery;
	UHataFighterVisual::FChoice Choice;
	Choice.Clip = &Clip;
	Choice.Frame = Frame;
	Visual.ShowBow(Fighter, Choice);
	Kit.Show(&Clip, Frame);
}

void AHataAnimReview::Sheet(const TArray<const FHataAnimClip*>& Clips, const FString& Name)
{
	BeginSheet(8, FIntPoint(236, 250));
	for (const FHataAnimClip* Clip : Clips)
	{
		const FOwner& Owner = ReviewOwner(Clip->Name);
		const bool bHero = FCString::Strcmp(Owner.Id, TEXT("player")) == 0;
		const bool bLong = Algo::AnyOf(TArray<FString>{TEXT("gonzo"), TEXT("gensai"), TEXT("bundle"), TEXT("gun_"), TEXT("spear"), TEXT("wall"), TEXT("fork"), TEXT("monk"), TEXT("flag_"), TEXT("higaki"), TEXT("genkei")},
			[Owner, Clip](const FString& Part) { return FString(Owner.Id).Contains(Part) || FString(Clip->Name).Contains(Part); });
		AHataFighter* Actor = Spawn(Owner.Id, Owner.Rank, FVector::ZeroVector, 0.0);
		UHataFighterVisual& Visual = *Actor->Visual;
		const TSharedRef<FHataAnimKit> Kit = Visual.Kit.ToSharedRef();
		const double Tall = bLong ? 330.0 : 270.0;
		const auto Zoom = [Tall](double Distance) { return static_cast<float>(FMath::RadiansToDegrees(2.0 * FMath::Atan(Tall * 0.5 / Distance))); };
		// The side view looks at his left; the other is what the player sees: his own back, or an enemy coming at him.
		const FView Side = {FVector(20.0, -900.0, 130.0), FVector(20.0, 0.0, 95.0), Zoom(900.0)};
		const FVector Eye = bHero ? FVector(-411.0, 0.0, 237.0) : FVector(700.0, 60.0, 270.0);
		const FView Game = {Eye, FVector(0.0, 0.0, 95.0), Zoom((Eye - FVector(0.0, 0.0, 95.0)).Size())};
		const int32 Each = Clip->bLoop ? 4 : 8;
		TArray<float> Frames;
		for (int32 K = 0; K < Each; ++K)
		{
			const float R = Clip->Frames - Clip->Startup - Clip->Active, S = Clip->Startup, A = Clip->Active;
			const float Marks[8] = {S * 0.3f, S * 0.65f, S * 0.92f, S, S + A * 0.5f, S + A, S + A + R * 0.4f, S + A + R * 0.8f};
			Frames.Add(Clip->bLoop ? Clip->Frames * K / 4.0f : Clip->Active > 0 ? Marks[K] : Clip->Frames * K / 7.0f);
		}
		for (const FView& View : {Side, Game})
		{
			for (int32 K = 0; K < Each; ++K)
			{
				Pose(*Actor, *Kit, *Clip, Frames[K]);
				Shoot(View, K == 0 ? FString(Clip->Name) : FString::Printf(TEXT("%.0f"), Frames[K]));
			}
		}
		Actor->Destroy();
	}
	EndSheet(Name);
}

void AHataAnimReview::Warnings()
{
	// 12 metres away the 1080 lines of the screen show 10.5 metres of height, a man is 175 lines tall. A tile shows him twice as large.
	constexpr double Away = 1200.0, Seen = 252.0;
	BeginSheet(8, FIntPoint(300, 520));
	for (const FHataAnimClip& Clip : HataAnim::Clips())
	{
		const FOwner& Owner = ReviewOwner(Clip.Name);
		const FString Id(Owner.Id);
		const bool bStates = FString(Clip.Name) == TEXT("gun_aim") || FString(Clip.Name) == TEXT("bundle_plant") || FString(Clip.Name) == TEXT("gensai_fan") || FString(Clip.Name) == TEXT("monk_stands") || FString(Clip.Name) == TEXT("higaki_halted")
			|| FString(Clip.Name) == TEXT("genkei_reads") || FString(Clip.Name) == TEXT("genkei_hangs") || FString(Clip.Name) == TEXT("genkei_spent") || FString(Clip.Name) == TEXT("genkei_asks") || FString(Clip.Name) == TEXT("attendant_listens");
		if (!(Id.StartsWith(TEXT("enemy_")) || Id.StartsWith(TEXT("boss_"))) || (Clip.Startup <= 0 && !bStates) || Clip.Startup == Clip.Frames || !Wanted(Clip.Name))
		{
			continue;
		}
		AHataFighter* Actor = Spawn(Owner.Id, Owner.Rank, FVector::ZeroVector, 0.0);
		const TSharedRef<FHataAnimKit> Kit = Actor->Visual->Kit.ToSharedRef();
		const FView View = {FVector(Away, 90.0, 235.0), FVector(0.0, 0.0, 105.0), static_cast<float>(FMath::RadiansToDegrees(2.0 * FMath::Atan(Seen * 0.5 * 300.0 / 520.0 / Away)))};
		for (const float Share : {0.45f, 0.8f})
		{
			const float Frame = Share * (Clip.Startup > 0 ? Clip.Startup : Clip.Frames * 0.5f);
			Pose(*Actor, *Kit, Clip, Frame);
			Shoot(View, FString::Printf(TEXT("%s %.0f"), Clip.Name, Frame));
		}
		Actor->Destroy();
	}
	EndSheet(TEXT("warnings"));
}

void AHataAnimReview::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Waited == 0)
	{
		FParse::Value(FCommandLine::Get(), TEXT("HataAnim="), Mode);
		FParse::Value(FCommandLine::Get(), TEXT("HataAnimOut="), Folder);
		FString Patterns;
		FParse::Value(FCommandLine::Get(), TEXT("HataAnimOnly="), Patterns, false);
		Patterns.ParseIntoArray(Only, TEXT(","));
		if (!LoadData() || Folder.IsEmpty())
		{
			Say(TEXT("HATA_ANIM_REVIEW FAIL: no data, or no -HataAnimOut"));
			FPlatformMisc::RequestExitWithStatus(false, 1);
			SetActorTickEnabled(false);
			return;
		}
		BuildRoom();
		// One of everybody, so that all materials are asked for before the first picture.
		for (const FOwner& Owner : ClipOwners)
		{
			AHataFighter* Early = Spawn(Owner.Id, Owner.Rank, FVector(0.0, 0.0, 0.0), 0.0);
			Early->SetLifeSpan(0.5f);
			if (Mode == TEXT("mask"))
			{
				Early->Visual->BreakMask();
			}
		}
		for (const FCivilian& Person : Civilians)
		{
			AHataFighter* Early = Mode == TEXT("people") || Mode == TEXT("fights") ? Spawn(Person.Id, hata::Rank::Peasant, FVector::ZeroVector, 0.0) : nullptr;
			if (Early)
			{
				if (Mode == TEXT("fights"))
				{
					Early->SetLifeSpan(0.5f);           // nobody clears the stage there as People() does
				}
				Early->Visual->RestIn(Person.Room ? Person.Room : TEXT(""));
				Early->Visual->Present(hata::Fighter(), TEXT(""), 0.0f);               // takes out what he holds
			}
		}
		if (Mode == TEXT("sheets"))
		{
			TArray<const FHataAnimClip*> Clips;
			for (const FHataAnimClip& Clip : HataAnim::Clips())
			{
				if (Wanted(Clip.Name))
				{
					Clips.Add(&Clip);
				}
			}
			FString Group;
			int32 Rows = 99, Number = 0;
			for (const FHataAnimClip* Clip : Clips)
			{
				FString Head = Clip->Name;
				Head.Split(TEXT("_"), &Head, nullptr);
				const int32 Need = Clip->bLoop ? 1 : 2;
				if (Head != Group || Rows + Need > 6)
				{
					Number = Head == Group ? Number + 1 : 1;
					Group = Head;
					Rows = 0;
					Queue.Emplace(FString::Printf(TEXT("%s_%02d"), *Group, Number), TArray<const FHataAnimClip*>());
				}
				Queue.Last().Value.Add(Clip);
				Rows += Need;
			}
		}
	}
	// The room needs a few frames to be drawn properly, and its shaders have to exist.
	if (++Waited < 60)
	{
		if (Waited == 50 && Mode != TEXT("measure"))
		{
			// A whole sheet is taken within one frame: nothing finer than what is there by then would ever come.
			for (TObjectIterator<UStaticMesh> It; It; ++It)
			{
				It->SetForceMipLevelsToBeResident(600.0f);
			}
			for (TObjectIterator<USkeletalMesh> It; It; ++It)
			{
				It->SetForceMipLevelsToBeResident(600.0f);
			}
			IStreamingManager::Get().StreamAllResources(10.0f);
		}
#if WITH_EDITOR
		if (Waited == 30 && GShaderCompilingManager)
		{
			GShaderCompilingManager->FinishAllCompilation();
		}
#endif
		if (Waited % 10 == 0 && Mode != TEXT("measure"))
		{
			BeginSheet(1, Tile);
			Shoot({FVector(0.0, -900.0, 130.0), FVector(0.0, 0.0, 95.0), 30.0f}, FString());
			Collect();
		}
		return;
	}
	GetWorld()->DeltaTimeSeconds = ReviewTick;       // Present() reads it, and this tool shows many ticks in one frame
	if (!Queue.IsEmpty())
	{
		Sheet(Queue[0].Value, Queue[0].Key);
		Queue.RemoveAt(0);
		return;
	}
	if (Mode == TEXT("fights"))
	{
		Fights();
		Obstacles();
		Duet();
		Alive();
		LastBlow();
		if (Wanted(TEXT("talks")))
		{
			Talks(true);
		}
		if (Wanted(TEXT("banner")))
		{
			Banner(true);
		}
		if (Wanted(TEXT("orders")))
		{
			Commands(true);
		}
		if (Wanted(TEXT("keep")))
		{
			Keep(true);
			KeepThings(true);
		}
		if (Wanted(TEXT("field")))
		{
			Field(true);
		}
		if (Wanted(TEXT("sides")))
		{
			Sides(true);
		}
		if (Wanted(TEXT("sweeps")))
		{
			Sweeps(true);
		}
	}
	else if (Mode == TEXT("warnings"))
	{
		Warnings();
	}
	else if (Mode == TEXT("people"))
	{
		People();
	}
	else if (Mode == TEXT("mask"))
	{
		Mask();
	}
	else if (Mode == TEXT("measure"))
	{
		Measure();
	}
	Say(Problems == 0 ? FString(TEXT("HATA_ANIM_REVIEW PASS")) : FString::Printf(TEXT("HATA_ANIM_REVIEW FAIL %d"), Problems));
	GLog->Flush();
	FPlatformMisc::RequestExitWithStatus(false, Problems == 0 ? 0 : 1);
	SetActorTickEnabled(false);
}

// --- The runtime with the real rules ----------------------------------------------------------------------------------------

namespace
{
	// Distance between a blade and the axis of a standing body, from knee to crown.
	double BladeGap(const FVector& Grip, const FVector& Tip, const FVector& Feet)
	{
		FVector A, B;
		FMath::SegmentDistToSegmentSafe(Grip, Tip, Feet + FVector(0.0, 0.0, 45.0), Feet + FVector(0.0, 0.0, 165.0), A, B);
		return FVector::Dist(A, B);
	}

	hata::Vec2 Compass(int32 K)
	{
		return {FMath::Cos(UE_PI * K / 4.0f), FMath::Sin(UE_PI * K / 4.0f)};
	}
}

void AHataAnimReview::Mask()
{
	FStage Stage(*this);
	const hata::FighterId Gonzo = Stage.Add(*DefOf(TEXT("boss_gonzo")), hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
	Stage.World.FindMutable(Gonzo)->phase = hata::Phase::Broken;
	Stage.States.Add(Gonzo, TEXT("last_words"));
	const auto Wait = [&Stage](int32 Ticks) { for (; Ticks > 0; --Ticks) { Stage.Show(); } };
	const auto Face = [&Stage](double Turn, double Away, float Fov) -> FView
	{
		const FVector Head = Stage.Visual(0).Body->GetSocketLocation(TEXT("head")) + FVector(5.0, 0.0, 6.0);
		return {Head + FRotator(-8.0, Turn, 0.0).RotateVector(FVector(Away, 0.0, 0.0)), Head, Fov};
	};
	Wait(60);
	BeginSheet(4, FIntPoint(480, 480));
	const FView Whole = {FVector(330.0, -170.0, 110.0), FVector(20.0, 0.0, 55.0), 34.0f};
	Shoot(Whole, TEXT("masked"));
	Stage.Visual(0).BreakMask();
	for (int32 Ticks = 0; Ticks < 40; Ticks += 6)
	{
		Shoot(Whole, FString::Printf(TEXT("%d ticks after"), Ticks));
		Wait(6);
	}
	Wait(120);
	EndSheet(TEXT("mask_falls"));
	BeginSheet(3, FIntPoint(900, 900));
	Shoot(Face(0.0, 120.0, 24.0f), TEXT("front"));
	Shoot(Face(-40.0, 120.0, 24.0f), TEXT("three quarters"));
	Shoot(Face(-90.0, 120.0, 24.0f), TEXT("side"));
	EndSheet(TEXT("mask_face"));
}

void AHataAnimReview::People()
{
	for (TActorIterator<AHataFighter> It(GetWorld()); It; ++It)
	{
		It->Destroy();                      // they came to have their meshes and textures loaded, see Tick()
	}
	for (const FCivilian& Person : Civilians)
	{
		const FString Name = FString(Person.Id).RightChop(FString(Person.Id).Find(TEXT("_")) + 1) + (Person.Room ? TEXT("_") + FString(Person.Room).RightChop(9) : FString()) + (Person.State ? FString(TEXT("_")) + Person.State : FString());
		if (!Wanted(Name))
		{
			continue;
		}
		AHataFighter* Actor = Spawn(Person.Id, hata::Rank::Peasant, FVector::ZeroVector, 0.0);
		UHataFighterVisual& Visual = *Actor->Visual;
		if (Person.Room)
		{
			Visual.RestIn(Person.Room);
		}
		const hata::Fighter Fighter;
		const auto Wait = [&](int32 Ticks, const TCHAR* State) { for (; Ticks > 0; --Ticks) { Visual.Present(Fighter, State ? State : TEXT(""), 0.0f); } };
		Wait(60, nullptr);
		bool bLow = Visual.Body->GetSocketLocation(TEXT("head")).Z < 80.0;
		const auto From = [&bLow](double Turn, double Away) -> FView
		{
			const FVector At(bLow ? 25.0 : 10.0, 0.0, bLow ? 28.0 : 88.0);
			return {At + FRotator(0.0, Turn, 0.0).RotateVector(FVector(Away, 0.0, 0.0)) + FVector(0.0, 0.0, bLow ? 30.0 : 25.0), At, bLow ? 26.0f : 38.0f};
		};
		BeginSheet(6, FIntPoint(420, 520));
		for (const double Turn : {0.0, -45.0, -90.0, 180.0, 90.0, 45.0})
		{
			Shoot(From(Turn, 330.0), FString::Printf(TEXT("%s rests, %.0f"), *Name, Turn));
			Wait(20, nullptr);
		}
		const bool bTalks = Person.State && FString(TEXT("talk")) == Person.State;
		Visual.Speak(bTalks);
		bLow = bLow || (Person.State && FString(TEXT("kneel")) == Person.State);
		if (Person.State)
		{
			const FHataAnimClip* Clip = Visual.StateClip(Person.State);
			const int32 Every = Clip ? FMath::Max(Clip->Frames * 60 / Clip->Fps / 5, 5) : 24;
			for (int32 K = 0; K < 6; ++K)
			{
				Shoot(From(K % 2 ? -50.0 : 20.0, 330.0), FString::Printf(TEXT("%s, %d ticks"), Person.State, K * Every));
				Wait(Every, Person.State);
			}
		}
		if (bTalks)
		{
			AHataFighter* Listener = Spawn(TEXT("player"), hata::Rank::Samurai, FRotator(0.0, 45.0, 0.0).RotateVector(FVector(190.0, 0.0, 0.0)), -135.0);
			Listener->SetActorHiddenInGame(true);
			for (int32 K = 0; K < 12; ++K)
			{
				if (K == 6)
				{
					GetWorld()->GetFirstPlayerController()->Possess(Listener);            // from here on there is somebody to look at
					Wait(60, Person.State);
				}
				const FVector Head = Visual.Body->GetSocketLocation(TEXT("head")) + FVector(4.0, 0.0, 6.0);
				Shoot({Head + FRotator(-4.0, K % 3 == 2 ? -45.0 : 0.0, 0.0).RotateVector(FVector(110.0, 0.0, 0.0)), Head, 22.0f}, FString::Printf(TEXT("mouth %.2f"), Visual.Mouth));
				Wait(5, Person.State);
			}
			GetWorld()->GetFirstPlayerController()->UnPossess();
			Listener->Destroy();
		}
		EndSheet(TEXT("people_") + Name);
		Actor->Destroy();
	}
}

void AHataAnimReview::Fights()
{
	struct FCast { const TCHAR* Id; hata::Rank Rank; hata::FighterDef Def; };
	TArray<FCast> Casts;
	for (const hata::KitDef& Kit : Kits)
	{
		static const TCHAR* const Names[] = {TEXT("player_peasant"), TEXT("player_ashigaru"), TEXT("player_samurai"), TEXT("player_hatamoto"), TEXT("player_taisho")};
		Casts.Add({Names[static_cast<int32>(Kit.rank)], Kit.rank, hata::ApplyKit(Player, Kit, true, Kit.rank, Kit.canPlant)});
	}
	for (const TCHAR* Id : {TEXT("enemy_ashigaru_swarmer"), TEXT("enemy_spear_wall"), TEXT("enemy_charger"), TEXT("enemy_archer"), TEXT("boss_gonzo"),
		TEXT("enemy_shield_bearer"), TEXT("enemy_musketeer"), TEXT("enemy_bomber"), TEXT("boss_gensai"),
		TEXT("enemy_duelist"), TEXT("enemy_ambusher"), TEXT("enemy_grappler"), TEXT("boss_saku"), TEXT("boss_nozomi"),
		TEXT("enemy_monk"), TEXT("enemy_drummer"), TEXT("boss_higaki"), TEXT("ally_toothless"), TEXT("ally_yahei"), TEXT("ally_saburota"),
		TEXT("enemy_attendant"), TEXT("boss_genkei_keep"), TEXT("boss_genkei_sword"), TEXT("boss_genkei_last")})
	{
		if (DefOf(Id) == &Player)
		{
			continue;                           // his chapter has no data yet, see -HataExtraData
		}
		Casts.Add({Id, hata::Rank::Peasant, *DefOf(Id)});
	}
	for (const FCast& Cast : Casts)
	{
		if (!Wanted(Cast.Id))
		{
			continue;
		}
		const bool bHero = FString(Cast.Id).StartsWith(TEXT("player"));
		const hata::Team Side = bHero ? hata::Team::Player : hata::Team::Enemy, Other = bHero ? hata::Team::Enemy : hata::Team::Player;
		const hata::FighterDef Foe = SparringPartner(bHero ? *DefOf(TEXT("enemy_ashigaru_swarmer")) : hata::ApplyKit(Player, *hata::KitFor(Kits, hata::Rank::Samurai)));
		BeginSheet(8, FIntPoint(300, 230));
		const auto Look = [bHero](const FStage& Stage)
		{
			// As the player sees it: from behind his own man, a little to the side so that nobody hides the other.
			const FVector Self = Stage.Actors[bHero ? 0 : 1]->GetActorLocation(), Enemy = Stage.Actors[bHero ? 1 : 0]->GetActorLocation();
			const FVector Ahead = (Enemy - Self).GetSafeNormal2D(), Aside(-Ahead.Y, Ahead.X, 0.0);
			return FView{Self - Ahead * 380.0 + Aside * 170.0 + FVector(0.0, 0.0, 130.0), Self + Ahead * 110.0, 48.0f};
		};
		// Moves: the wind-up twice, the first active tick, the blow held by hitstop, the recovery and the way back to rest.
		for (const hata::MoveDef& Move : Cast.Def.moves)
		{
			FStage Stage(*this);
			const float Away = Move.projectileSpeed > 0.0f ? 6.0f : FMath::Max(Move.range * 0.72f + Move.lunge * (Move.lunge > 2.0f ? 0.7f : 0.4f), 1.1f);
			const hata::FighterId Self = Stage.Add(SparringPartner(Cast.Def), Cast.Rank, Side, {0.0f, 0.0f}, {1.0f, 0.0f});
			Stage.Add(Foe, hata::Rank::Samurai, Other, {Away, 0.0f}, {-1.0f, 0.0f});
			Stage.Advance(12);
			if (Move.projectileSpeed > 0.0f)
			{
				Stage.States.Add(Self, TEXT("aim"));
				Stage.Advance(24);
				Stage.States.Reset();
			}
			Stage.World.Submit(Self, AttackOrder(Move.id));
			const int32 S = Move.startup, A = Move.active, R = Move.recovery;
			const int32 At[8] = {S * 4 / 10, S * 3 / 4, S, S + 2, S + A, S + A + R * 35 / 100, S + A + R * 7 / 10, S + A + R + 12};
			int32 Past = -1;
			for (int32 K = 0; K < 8; ++K)
			{
				for (; Past < At[K]; ++Past)
				{
					Stage.Advance();
				}
				const hata::Fighter& Now = Stage.Get(Self);
				Shoot(Look(Stage), FString::Printf(TEXT("%s %s %d%s"), K == 0 ? *HataUnits::ToText(Move.id).RightChop(5) : TEXT(""), ReviewPhase(Now.phase), Now.phaseTick, Now.hitstop > 0 ? TEXT(" held") : TEXT("")));
			}
		}
		EndSheet(FString(TEXT("fight_")) + Cast.Id);

		// Everything that is not an attack. The core numbers fighters from 0 in the order they were added.
		const hata::FighterId Me = 0, Him = 1;
		BeginSheet(8, FIntPoint(300, 230));
		const auto Row = [&](const TCHAR* Name, TFunctionRef<void(FStage&, int32)> Each, int32 Every, int32 Before = 12)
		{
			FStage Stage(*this);
			Stage.Add(SparringPartner(Cast.Def), Cast.Rank, Side, {0.0f, 0.0f}, {1.0f, 0.0f});
			Stage.Add(Foe, hata::Rank::Samurai, Other, {2.0f, 0.0f}, {-1.0f, 0.0f});
			Stage.Advance(Before);
			for (int32 T = 0; T < 8 * Every; ++T)
			{
				Each(Stage, T);
				Stage.Advance();
				if ((T + 1) % Every == 0)
				{
					const hata::Fighter& Now = Stage.Get(Me);
					Shoot(Look(Stage), FString::Printf(TEXT("%s %s %d"), T < Every ? Name : TEXT(""), ReviewPhase(Now.phase), Now.phaseTick));
				}
			}
		};
		
		const std::string Cut = Foe.moves[0].id;
		for (int32 K = 0; K < 4; ++K)
		{
			static const TCHAR* const Names[4] = {TEXT("dodge f"), TEXT("dodge l"), TEXT("dodge b"), TEXT("dodge r")};
			Row(Names[K], [&](FStage& Stage, int32 T) { if (T == 0) { Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Dodge, Compass(K * 2))); } }, 4);
		}
		Row(TEXT("blocks"), [&](FStage& Stage, int32 T)
		{
			Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Guard));
			if (T == 16) { Stage.World.Submit(Him, AttackOrder(Cut, {-1.0f, 0.0f})); }
		}, 7);
		Row(TEXT("struck"), [&](FStage& Stage, int32 T)
		{
			if (T == 2) { Stage.World.Inflict(Him, Me, 10.0f, 1.0f, "test", Cast.Def.staggerTicks); }
		}, 4);
		Row(TEXT("broken"), [&](FStage& Stage, int32 T)
		{
			if (T == 2) { Stage.World.Inflict(Him, Me, 1.0f, 1000000.0f, "test"); }
		}, 16);
		Row(TEXT("dies"), [&](FStage& Stage, int32 T)
		{
			if (T == 2) { Stage.World.Inflict(Him, Me, 1000000.0f, 1.0f, "test"); }
		}, 11);
		if (Cast.Def.canBrace)
		{
			Row(TEXT("brace"), [&](FStage& Stage, int32 T)
			{
				Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Brace));
				if (T == 30) { Stage.World.FindMutable(Me)->hitstop = 8; }
			}, 7);
		}
		Row(TEXT("circles"), [&](FStage& Stage, int32 T)
		{
			Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Move, Compass(2 + T / 48)));
		}, 12);
		EndSheet(FString(TEXT("other_")) + Cast.Id);

		// What the brain says without a move, or while one lasts: standing, on the way, and in the phase that goes with it.
		const TArray<FToldState> Told = bHero ? TArray<FToldState>() : StatesOf(Cast.Id, Cast.Rank);
		if (!bHero && Told.IsEmpty())
		{
			continue;
		}
		BeginSheet(8, FIntPoint(300, 230));
		if (bHero)
		{
			Row(TEXT("held, torn loose"), [&](FStage& Stage, int32 T)
			{
				if (T == 0)
				{
					hata::Fighter& Self = *Stage.World.FindMutable(Me);
					Self.phase = hata::Phase::Held;
					Self.phaseTick = 0;
					Self.holdTicks = 40;
				}
			}, 9);
		}
		else
		{
			const FString* First = nullptr;
			for (const auto& [State, Clip] : Told)
			{
				const bool bLow = State == TEXT("last_words") || State.EndsWith(TEXT("misfire"));
				Row(*State, [&](FStage& Stage, int32 T)
				{
					if (T == 0 && bLow)
					{
						Stage.World.FindMutable(Me)->def.brokenTicks = Clip->Frames * 60 / Clip->Fps + 1;
						Stage.World.Inflict(Him, Me, 1.0f, 1000000.0f, "test");
					}
					Stage.States.Add(Me, State);
				}, FMath::Max(Clip ? Clip->Frames * 60 / Clip->Fps / 8 : 8, 4));
				First = First ? First : &State;
			}
			Row(TEXT("the first, broken"), [&](FStage& Stage, int32 T)
			{
				if (T == 2) { Stage.World.Inflict(Him, Me, 1.0f, 1000000.0f, "test"); }
				Stage.States.Add(Me, *First);
			}, 16);
			Row(TEXT("the first, walking"), [&](FStage& Stage, int32)
			{
				Stage.States.Add(Me, *First);
				Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Move, Compass(2)));
			}, 8);
			for (const hata::MoveDef& Move : Cast.Def.moves)
			{
				// Struck while he winds up, he has only thirty ticks left (ARCHITECTURE.md 11.4): the clip goes on from its cut.
				const FHataAnimClip* Clip = HataAnim::FindMove(HataUnits::ToText(Move.id));
				for (const int32 Hit : {4, 10, 40, 55})
				{
					if (Clip && Clip->CutFrom >= 0)
					{
						Row(*FString::Printf(TEXT("struck at %d"), Hit), [&](FStage& Stage, int32 T)
						{
							if (T == 0) { Stage.World.Submit(Me, AttackOrder(Move.id)); }
							if (T == Hit) { hata::Action& Now = Stage.World.FindMutable(Me)->action; Now.startup = FMath::Min(Now.startup, Hit + 30); }
						}, (Hit + 50) / 8);
					}
				}
			}
			const auto Drill = std::find_if(Cast.Def.moves.begin(), Cast.Def.moves.end(), [](const hata::MoveDef& Move) { return Move.id == "move_musketeer_reload"; });
			if (Drill != Cast.Def.moves.end())
			{
				Row(TEXT("the whole drill"), [&](FStage& Stage, int32 T)
				{
					if (T == 0) { Stage.World.Submit(Me, AttackOrder(Drill->id)); }
					Stage.States.Add(Me, FString::Printf(TEXT("musketeer_load_%d"), 1 + FMath::Min(T * 3 / FMath::Max(Drill->startup, 1), 2)));
				}, Drill->startup / 8);
			}
		}
		EndSheet(FString(TEXT("state_")) + Cast.Id);
	}
}

void AHataAnimReview::Obstacles()
{
	if (!Wanted(TEXT("ground")))
	{
		return;
	}
	BeginSheet(4, FIntPoint(480, 360));
	const FVector2D Spots[4] = {FVector2D(-948.0, 900.0), FVector2D(-900.0, 1350.0), FVector2D(-840.0, 900.0), FVector2D(-760.0, 1330.0)};
	for (const double Turn : {0.0, 90.0})
	{
		for (const FVector2D& Spot : Spots)
		{
			// Height of the capsule's floor there, as the character movement would find it.
			FHitResult Hit;
			const bool bGround = GetWorld()->LineTraceSingleByObjectType(Hit, FVector(Spot, 200.0), FVector(Spot, -60.0), FCollisionObjectQueryParams(ECC_WorldStatic));
			AHataFighter* Actor = Spawn(TEXT("player"), hata::Rank::Ashigaru, FVector(Spot, bGround ? Hit.ImpactPoint.Z : 0.0), Turn);
			hata::Fighter Fighter;
			Fighter.def = hata::ApplyKit(Player, *hata::KitFor(Kits, hata::Rank::Ashigaru));
			Fighter.health = 100.0f;
			for (int32 T = 0; T < 40; ++T)
			{
				Actor->Visual->Present(Fighter, FString(), 0.0f);
			}
			const FVector At = Actor->GetActorLocation() - FVector(0.0, 0.0, 30.0);
			Shoot({At + FVector(120.0, -420.0, 90.0), At, 34.0f}, FString::Printf(TEXT("yaw %.0f"), Turn));
			Actor->Destroy();
		}
	}
	EndSheet(TEXT("ground"));
}

// What a fighter shows by the clock because his brain says so. A state that only goes with a blow is seen in the pictures of the blow.
TArray<AHataAnimReview::FToldState> AHataAnimReview::StatesOf(const TCHAR* Id, hata::Rank Rank)
{
	TArray<FToldState> Told;
	AHataFighter* Actor = Spawn(Id, Rank, FVector::ZeroVector, 0.0);
	UHataFighterVisual& Visual = *Actor->Visual;
	for (const FString& State : Visual.StatesShown())
	{
		if (const FHataAnimClip* Clip = Visual.StateClip(State); !Clip || Clip->Active == 0 || Visual.Row.States.Contains(State))
		{
			Told.Add({State, Clip});
		}
	}
	Actor->Destroy();
	return Told;
}

// What the brain says must neither hide that somebody is broken nor begin late because he was busy when it was said.
void AHataAnimReview::MeasureStates(const TCHAR* Id, hata::Rank Rank)
{
	const hata::FighterDef Def = SparringPartner(*DefOf(Id));
	for (const auto& [State, Clip] : FString(Id) == TEXT("player") ? TArray<FToldState>() : StatesOf(Id, Rank))
	{
		const bool bLies = State == TEXT("last_words") || State.EndsWith(TEXT("misfire"));       // these two show how
		for (const TCHAR* Meanwhile : {TEXT("broken"), TEXT("staggered"), TEXT("held")})        // the last: a blow stops him for a moment while he shows it
		{
			const bool bBreaks = Meanwhile[0] == TEXT('b'), bStaggers = Meanwhile[0] == TEXT('s');
			if (!Clip || (bLies && !bBreaks) || State == TEXT("genkei_open"))           // the last: seen only while it keeps him, see Keep()
			{
				continue;
			}
			FStage Stage(*this);
			const hata::FighterId Me = Stage.Add(Def, Rank, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
			const hata::FighterId Him = Stage.Add(SparringPartner(Player), hata::Rank::Samurai, hata::Team::Player, {2.0f, 0.0f}, {-1.0f, 0.0f});
			Stage.Advance(12);
			constexpr int32 Ticks = 36;
			for (int32 T = 0; T <= Ticks; ++T)
			{
				if (T == 2 && (bBreaks || bStaggers))
				{
					Stage.World.Inflict(Him, Me, 1.0f, bBreaks ? 1000000.0f : 1.0f, "test", bBreaks ? 0 : 16);
				}
				if (T == (bStaggers ? 3 : 10) && !bBreaks)
				{
					Stage.World.FindMutable(Me)->hitstop = 8;
				}
				Stage.States.Add(Me, State);
				Stage.Advance();
			}
			const UHataFighterVisual& Visual = Stage.Visual(0);
			const FHataAnimClip* Shows = Visual.Shown.Clip;
			const FHataAnimClip* Right = bBreaks && !bLies ? Visual.Own(TEXT("broken")) : Clip;
			const float Late = bBreaks || !Shows ? 0.0f : HataAnim::FrameAt(*Clip, Ticks) - Visual.Shown.Frame;
			const bool bWrong = Shows != Right || FMath::Abs(Late) > 1.0f;
			Problems += bWrong ? 1 : 0;
			Say(FString::Printf(TEXT("state %-20s %-9s shows %s, %.0f frames late  %s"), *State, Meanwhile, Shows ? Shows->Name : TEXT("walking"), Late, bWrong ? TEXT("WRONG") : TEXT("")));
		}
	}
}

// How far the thing that strikes moves in one tick when the core cuts a wind-up short, for a blow on every tick before the last that may do so.
void AHataAnimReview::MeasureCuts(const TCHAR* Id, hata::Rank Rank)
{
	constexpr double Most = 30.0;                 // centimetres
	constexpr int32 Early = 30;                   // ticks that are left, early_ticks in bosses/chapter2.json
	const hata::FighterDef Def = SparringPartner(*DefOf(Id));
	for (const hata::MoveDef& Move : Def.moves)
	{
		const FHataAnimClip* Clip = HataAnim::FindMove(HataUnits::ToText(Move.id));
		if (!Clip || Clip->CutFrom < 0 || HataAnim::HeldIn(*Clip).IsEmpty())
		{
			continue;
		}
		const FHataAnimHeld& Held = *HataAnim::HeldIn(*Clip)[0];
		for (const int32 Startup : {Move.startup, Move.startup * 5 / 4})             // shown for the first time it takes a quarter longer
		{
			double Worst = 0.0, Whole = 0.0;
			int32 At = 0, WholeAt = 0;
			for (int32 Hit = 0; Hit < Startup - Early; ++Hit)                            // 0: nobody strikes him
			{
				FStage Stage(*this);
				const hata::FighterId Me = Stage.Add(Def, Rank, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
				Stage.Add(SparringPartner(Player), hata::Rank::Samurai, hata::Team::Player, {2.0f, 0.0f}, {-1.0f, 0.0f});
				Stage.Advance(12);
				Stage.World.Submit(Me, AttackOrder(Move.id));
				FVector Was[2];
				for (int32 T = 0; T <= (Hit ? Hit + Early : Startup); ++T)
				{
					Stage.Advance();
					hata::Fighter& Now = *Stage.World.FindMutable(Me);
					const UStaticMeshComponent* Thing = Stage.Visual(0).Thing(Held.Mesh);
					const FTransform Place = Thing ? Thing->GetComponentTransform() : FTransform::Identity;
					for (int32 End = 0; End < 2; ++End)
					{
						const FVector Is = Place.TransformPosition(FVector(End ? Held.Tip : Held.Grip, 0.0, 0.0));
						const double Way = T > 0 && Now.phase == hata::Phase::Startup ? FVector::Dist(Is, Was[End]) : 0.0;
						Was[End] = Is;
						if (Way > (Hit ? Worst : Whole))
						{
							(Hit ? Worst : Whole) = Way;
							(Hit ? At : WholeAt) = Hit ? Hit : T;
						}
					}
					if (T == 0 || Now.phaseTick == Hit)
					{
						Now.action.startup = T == 0 ? Startup : FMath::Min(Now.action.startup, Hit + Early);
					}
				}
			}
			const bool bJumps = Worst > Most;
			Problems += bJumps ? 1 : 0;
			Say(FString::Printf(TEXT("cut %s of %d: %s moves at most %.0f cm in a tick when he is struck (at %d), and %.0f cm when nobody strikes him (at %d)  %s"), *HataUnits::ToText(Move.id), Startup, Held.Mesh, Worst, At, Whole, WholeAt, bJumps ? TEXT("JUMPS") : TEXT("")));
		}
	}
}

void AHataAnimReview::Measure()
{
	if (!Only.IsEmpty() && (Wanted(TEXT("sweeps")) || Wanted(TEXT("banner")) || Wanted(TEXT("orders")) || Wanted(TEXT("keep"))))         // one of them alone, in a few seconds
	{
		Wanted(TEXT("sweeps")) ? Sweeps(false) : Wanted(TEXT("banner")) ? Banner(false) : Wanted(TEXT("orders")) ? Commands(false) : Keep(false);
		if (Wanted(TEXT("keep")))
		{
			KeepThings(false);
		}
		return;
	}
	double WorstBlade = 0.0, WorstLock = 0.0, WorstSkate = 0.0, WorstFreeze = 0.0;
	FString FreezeWhere;
	int32 Strikes = 0;

	// How far each foot travels over the ground while it stands on it, whatever the solver believes about it.
	struct FFeet
	{
		FVector Start[2], Lock[2];
		bool bDown[2] = {false, false}, bLocked[2] = {false, false};
		double Skate = 0.0, Drift = 0.0;
		double Hover = 0.0;         // sum over the ticks of how high the lower foot was; a walker has one down nearly all the time
		int32 Reads = 0;
		FString Where, DriftWhere;

		void Read(const UHataFighterVisual& Visual, const USkeletalMeshComponent& Body, const FHataAnimBody& Solver, const FString& Now)
		{
			double Lower = 1e9;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FVector Ball = Body.GetSocketLocation(Side == 0 ? TEXT("ball_l") : TEXT("ball_r"));
				const double Low = Visual.GetComponentLocation().Z + 2.6 * Body.GetComponentScale().Z;
				const bool bNow = Ball.Z < Low;
				Lower = FMath::Min(Lower, Ball.Z - Low);
				if (bNow && !bDown[Side])
				{
					Start[Side] = Ball;
				}
				if (bNow && FVector::Dist2D(Ball, Start[Side]) > Skate)
				{
					Skate = FVector::Dist2D(Ball, Start[Side]);
					Where = Now;
				}
				bDown[Side] = bNow;
				const bool bLock = Solver.Planted(Side);
				if (bLock && !bLocked[Side])
				{
					Lock[Side] = Ball;
				}
				if (bLock && FVector::Dist2D(Ball, Lock[Side]) > Drift)
				{
					Drift = FVector::Dist2D(Ball, Lock[Side]);
					DriftWhere = Now + (Side == 0 ? TEXT(" left") : TEXT(" right"));
				}
				bLocked[Side] = bLock;
			}
			Hover += FMath::Max(Lower, 0.0);
			++Reads;
		}
	};

	struct FCase { const TCHAR* Name; const TCHAR* Id; hata::Rank Rank; };
	const FCase Cases[] = {{TEXT("peasant"), TEXT("player"), hata::Rank::Peasant}, {TEXT("ashigaru"), TEXT("player"), hata::Rank::Ashigaru}, {TEXT("samurai"), TEXT("player"), hata::Rank::Samurai},
		{TEXT("swarmer"), TEXT("enemy_ashigaru_swarmer"), hata::Rank::Peasant}, {TEXT("wall"), TEXT("enemy_spear_wall"), hata::Rank::Peasant}, {TEXT("charger"), TEXT("enemy_charger"), hata::Rank::Peasant},
		{TEXT("archer"), TEXT("enemy_archer"), hata::Rank::Peasant}, {TEXT("gonzo"), TEXT("boss_gonzo"), hata::Rank::Peasant},
		{TEXT("shield"), TEXT("enemy_shield_bearer"), hata::Rank::Peasant}, {TEXT("musketeer"), TEXT("enemy_musketeer"), hata::Rank::Peasant},
		{TEXT("bomber"), TEXT("enemy_bomber"), hata::Rank::Peasant}, {TEXT("gensai"), TEXT("boss_gensai"), hata::Rank::Peasant},
		{TEXT("duelist"), TEXT("enemy_duelist"), hata::Rank::Peasant}, {TEXT("ambusher"), TEXT("enemy_ambusher"), hata::Rank::Peasant}, {TEXT("grappler"), TEXT("enemy_grappler"), hata::Rank::Peasant},
		{TEXT("saku"), TEXT("boss_saku"), hata::Rank::Peasant}, {TEXT("nozomi"), TEXT("boss_nozomi"), hata::Rank::Peasant},
		{TEXT("monk"), TEXT("enemy_monk"), hata::Rank::Peasant}, {TEXT("drummer"), TEXT("enemy_drummer"), hata::Rank::Peasant}, {TEXT("higaki"), TEXT("boss_higaki"), hata::Rank::Peasant},
		{TEXT("toothless"), TEXT("ally_toothless"), hata::Rank::Peasant}, {TEXT("yahei"), TEXT("ally_yahei"), hata::Rank::Peasant}, {TEXT("saburota"), TEXT("ally_saburota"), hata::Rank::Peasant},
		{TEXT("attendant"), TEXT("enemy_attendant"), hata::Rank::Peasant}, {TEXT("genkei 1"), TEXT("boss_genkei_keep"), hata::Rank::Peasant}, {TEXT("genkei 2-4"), TEXT("boss_genkei_sword"), hata::Rank::Peasant}, {TEXT("genkei 5"), TEXT("boss_genkei_last"), hata::Rank::Peasant}};
	constexpr double Slides = 8.0;                    // centimetres that a ball of a foot may travel on the ground in a blow, for those who came with chapter 4; the clips before them stay as they are
	constexpr double Drifts = 3.0;                    // the same of a foot that carries him
	const TArray<FString> Newest = {TEXT("monk"), TEXT("drummer"), TEXT("higaki"), TEXT("toothless"), TEXT("yahei"), TEXT("saburota"), TEXT("attendant"), TEXT("genkei 1"), TEXT("genkei 2-4"), TEXT("genkei 5")};
	const auto Named = [this](const FCase& Case) { return Only.Contains(FString(Case.Name)); };
	bool bSome = false;                               // -HataAnimOnly="duelist,genkei 1": these alone
	for (const FCase& Case : Cases)
	{
		bSome |= Named(Case);
	}
	const auto Absent = [this, &Named, &bSome](const FCase& Case) { return (bSome && !Named(Case)) || (FString(Case.Id) != TEXT("player") && DefOf(Case.Id) == &Player); };       // or his chapter has no data yet
	for (const FCase& Case : Cases)
	{
		if (Absent(Case))
		{
			continue;
		}
		const bool bHero = FString(Case.Id) == TEXT("player");
		hata::FighterDef Def = bHero ? hata::ApplyKit(Player, *hata::KitFor(Kits, Case.Rank)) : *DefOf(Case.Id);
		const hata::FighterDef Foe = SparringPartner(Player);
		for (const hata::MoveDef& Move : Def.moves)
		{
			for (const float Scale : {0.0f, 1.0f, 1.3f})
			{
				FStage Stage(*this);
				Stage.Tempo.Scale = Scale;
				// The core only lets a hook change the player's side here, so everybody fights on it. The target stands where a
				// blow should land: well inside the range, after most of the lunge.
				const hata::FighterId Self = Stage.Add(SparringPartner(Def), Case.Rank, hata::Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f});
				const float Away = Move.range * 0.72f + Move.lunge * (Move.lunge > 2.0f ? 0.7f : 0.4f);
				// A later blow of a string is never the first thing he does: it begins where the one before it leaves him. (Without any wind-up no enemy strikes at all: there
				// the blow is looked at alone, as it always was, and those of the last boss not at all.)
				const auto Lead = std::find_if(Def.moves.begin(), Def.moves.end(), [&Move](const hata::MoveDef& One) { return One.next == Move.id; });
				const bool bFollows = !bHero && Lead != Def.moves.end() && Scale > 0.0f;
				if (Scale <= 0.0f && Lead != Def.moves.end() && FString(Case.Id).StartsWith(TEXT("boss_genkei")))
				{
					continue;
				}
				if (bFollows)
				{
					Stage.Advance(20);
					Stage.World.Submit(Self, AttackOrder(Lead->id));
					for (int32 T = 0; T < 400 && !hata::MayFollow(Stage.Get(Self), Lead->cancelFrom > 0 ? Lead->cancelFrom : Lead->recovery); ++T)
					{
						Stage.Advance();
					}
				}
				const hata::Vec2 From = Stage.Get(Self).position;
				const hata::FighterId Target = Stage.Add(Foe, hata::Rank::Peasant, hata::Team::Enemy, {From.x + Away, From.y}, {-1.0f, 0.0f});
				if (!bFollows)
				{
					Stage.Advance(20);
				}
				Stage.World.Submit(Self, AttackOrder(Move.id));
				UHataFighterVisual& Visual = Stage.Visual(0);
				FFeet Feet;
				double Active = 1e9, Early = 1e9, First = 1e9;
				int32 HeldTicks = 0;
				TArray<FTransform> Before;
				FTransform Stood = FTransform::Identity;
				bool bWasHeld = false;
				const int32 Length = FMath::RoundToInt32(Move.startup * Scale) + Move.active + Move.recovery + Move.hitstop + 16;
				for (int32 T = 0; T < Length; ++T)
				{
					Stage.Advance();
					const hata::Fighter& Now = Stage.Get(Self);
					FVector Grip, Tip;
					const FVector Body = HataUnits::ToWorld(Stage.Get(Target).position);
					if (Visual.WeaponLine(Grip, Tip))
					{
						const double Gap = BladeGap(Grip, Tip, Body);
						Active = Now.phase == hata::Phase::Active ? FMath::Min(Active, Gap) : Active;
						First = Now.phase == hata::Phase::Active && Now.phaseTick == 0 ? FMath::Min(First, Gap) : First;
						Early = Now.phase == hata::Phase::Startup ? FMath::Min(Early, Gap) : Early;
					}
					Feet.Read(Visual, *Visual.Body, *Visual.Solver, FString::Printf(TEXT("%s %s x%.1f %s %d"), Case.Name, *HataUnits::ToText(Move.id), Scale, ReviewPhase(Now.phase), Now.phaseTick));
					// Compared with the frame before, a pose held by hitstop must not have changed at all.
					const TArray<FTransform>& Bones = Visual.Body->GetComponentSpaceTransforms();
					if (Now.hitstop > 0 && bWasHeld)
					{
						++HeldTicks;
						for (int32 B = 0; B < Bones.Num(); ++B)
						{
							const double Moved = FVector::Dist(Bones[B].GetTranslation(), Before[B].GetTranslation());
							if (Moved > WorstFreeze)
							{
								WorstFreeze = Moved;
								FreezeWhere = FString::Printf(TEXT("%s %s x%.1f %s %d, %s while he moves %.1f cm and %.1f degrees"), Case.Name, *HataUnits::ToText(Move.id), Scale, ReviewPhase(Now.phase), Now.phaseTick, *Visual.Body->GetBoneName(B).ToString(),
									FVector::Dist(Visual.Body->GetComponentLocation(), Stood.GetLocation()), FMath::RadiansToDegrees(Visual.Body->GetComponentQuat().AngularDistance(Stood.GetRotation())));
							}
						}
					}
					bWasHeld = Now.hitstop > 0;
					Before = Bones;
					Stood = Visual.Body->GetComponentTransform();
				}
				// The charger strikes with his shoulder. Answers to a braced charge or a parry are never started as attacks.
				const bool bShoulder = Move.id == "move_charger_shove" || Move.id == "move_charger_rush" || Move.id == "move_higaki_shoulder" || Move.id == "move_higaki_charge" || Move.id == "move_attendant_rush";
				const bool bShot = Move.projectileSpeed > 0.0f || Move.range > 5.0f || Move.blast.radius > 0.0f;
				const bool bHurts = Move.damage > 0.0f && !bShot && !bShoulder && Move.id != Def.braceMove && Move.id != Def.parryMove;
				const bool bRun = Move.lunge > 2.0f;      // a charge hits somewhere on its way
				if (bHurts)
				{
					++Strikes;
					WorstBlade = FMath::Max(WorstBlade, bRun ? Active : First);
					if ((bRun ? Active : First) > 45.0)
					{
						++Problems;
					}
				}
				WorstLock = FMath::Max(WorstLock, Feet.Drift);
				WorstSkate = FMath::Max(WorstSkate, Feet.Skate);
				const bool bSlides = Feet.Skate > Slides && Newest.Contains(Case.Name) && (Scale > 0.0f || !FString(Case.Id).StartsWith(TEXT("boss_genkei")));       // no blow of his comes without its wind-up
				Problems += bSlides ? 1 : 0;
				Say(FString::Printf(TEXT("move %-10s %-26s x%.1f  blade to target: first active tick %4.0f cm, later %4.0f cm, wind-up %4.0f cm  planted %.1f cm  skate %4.1f cm%s  held ticks %d  %s%s%s"), Case.Name, *HataUnits::ToText(Move.id), Scale,
					FMath::Min(First, 999.0), FMath::Min(Active, 999.0), FMath::Min(Early, 999.0), Feet.Drift, Feet.Skate, Feet.Skate > Slides ? *FString::Printf(TEXT(" (%s)"), *Feet.Where) : TEXT(""), HeldTicks, bHurts && (bRun ? Active : First) > 45.0 ? TEXT("MISSES") : TEXT(""), bSlides ? TEXT("SLIDES") : TEXT(""),
					Feet.Drift > Drifts ? *FString::Printf(TEXT("DRIFTS (%s)"), *Feet.DriftWhere) : TEXT("")));
			}
		}

		// Walking and running in every direction, with starts, stops and turns; guarding while walking; dodging.
		for (const float Pace : {0.4f, 1.0f})
		{
			FStage Stage(*this);
			const hata::FighterId Self = Stage.Add(Def, Case.Rank, bHero ? hata::Team::Player : hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
			Stage.World.FindMutable(Self)->moveScale = Pace;
			FFeet Feet;
			for (int32 T = 0; T < 900; ++T)
			{
				if (T % 90 < 70)
				{
					Stage.World.Submit(Self, PlainOrder(hata::CommandKind::Move, Compass(T / 90)));
				}
				Stage.Advance();
				Feet.Read(Stage.Visual(0), *Stage.Visual(0).Body, *Stage.Visual(0).Solver, FString::Printf(TEXT("%s tick %d"), Case.Name, T));
			}
			WorstLock = FMath::Max(WorstLock, Feet.Drift);
			WorstSkate = FMath::Max(WorstSkate, Feet.Skate);
			const double Hover = Feet.Hover / FMath::Max(Feet.Reads, 1);
			const bool bFloats = Hover > (Pace < 0.5f ? 1.5 : 5.0);       // running has moments with both feet off the ground
			Problems += bFloats ? 1 : 0;
			Say(FString::Printf(TEXT("walk %-10s at %.1f m/s  planted %.1f cm  skate %.1f cm  lower foot %.1f cm up on average  at %s  %s"), Case.Name, Def.moveSpeed * Pace, Feet.Drift, Feet.Skate, Hover, *Feet.Where, bFloats ? TEXT("FLOATS") : TEXT("")));
		}
	}
	for (const FCase& Case : Cases)
	{
		if (!Absent(Case))
		{
			MeasureStates(Case.Id, Case.Rank);
			MeasureCuts(Case.Id, Case.Rank);
		}
	}
	Talks(false);
	Banner(false);
	Commands(false);
	Keep(false);
	KeepThings(false);
	Field(false);
	Sides(false);
	Sweeps(false);
	// How abruptly hips and head change their way from one tick to the next when one thing follows another. Seen from the ground
	// and seen from the capsule, whichever is calmer: the rules may stop the capsule at once, the body must not.
	for (const FCase& Case : Cases)
	{
		if (Absent(Case))
		{
			continue;
		}
		const bool bHero = FString(Case.Id) == TEXT("player");
		const hata::FighterDef Def = SparringPartner(bHero ? hata::ApplyKit(Player, *hata::KitFor(Kits, Case.Rank)) : *DefOf(Case.Id));
		const std::string First = Def.moves[0].id;
		using FOrders = TFunction<void(FStage&, hata::FighterId, hata::FighterId, int32)>;
		const auto Run = [](FStage& Stage, hata::FighterId Me, int32 Way = 0) { Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Move, Compass(Way))); };
		const TPair<const TCHAR*, FOrders> Scenes[] = {
			{TEXT("run, stop"), [&](FStage& Stage, hata::FighterId Me, hata::FighterId, int32 T) { if (T < 50) { Run(Stage, Me); } }},
			{TEXT("run, turn about"), [&](FStage& Stage, hata::FighterId Me, hata::FighterId, int32 T) { Run(Stage, Me, T < 50 ? 0 : 4); }},
			{TEXT("run, strike, run"), [&](FStage& Stage, hata::FighterId Me, hata::FighterId, int32 T) { if (T == 40) { Stage.World.Submit(Me, AttackOrder(First)); } else { Run(Stage, Me); } }},
			{TEXT("run, dodge, run"), [&](FStage& Stage, hata::FighterId Me, hata::FighterId, int32 T) { if (T == 40) { Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Dodge)); } else { Run(Stage, Me); } }},
			{TEXT("dodge aside, stand"), [&](FStage& Stage, hata::FighterId Me, hata::FighterId, int32 T) { if (T == 4) { Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Dodge, Compass(2))); } }},
			{TEXT("hit while running"), [&](FStage& Stage, hata::FighterId Me, hata::FighterId Him, int32 T) { Run(Stage, Me); if (T == 40) { Stage.World.Inflict(Him, Me, 10.0f, 1.0f, "test", Def.staggerTicks); } }},
			{TEXT("hit in a strike"), [&](FStage& Stage, hata::FighterId Me, hata::FighterId Him, int32 T) { if (T == 4) { Stage.World.Submit(Me, AttackOrder(First)); } if (T == 14) { Stage.World.Inflict(Him, Me, 10.0f, 1.0f, "test", Def.staggerTicks); } }},
			{TEXT("guard, let go"), [&](FStage& Stage, hata::FighterId Me, hata::FighterId, int32 T) { if (T < 40) { Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Guard)); } }},
			{TEXT("broken, rises"), [&](FStage& Stage, hata::FighterId Me, hata::FighterId Him, int32 T) { if (T == 4) { Stage.World.Inflict(Him, Me, 1.0f, 1000000.0f, "test"); } }},
			{TEXT("dies running"), [&](FStage& Stage, hata::FighterId Me, hata::FighterId Him, int32 T) { if (T < 40) { Run(Stage, Me); } if (T == 40) { Stage.World.Inflict(Him, Me, 1000000.0f, 1.0f, "test"); } }}};
		for (const TPair<const TCHAR*, FOrders>& Scene : Scenes)
		{
			FStage Stage(*this);
			const hata::FighterId Me = Stage.Add(Def, Case.Rank, bHero ? hata::Team::Player : hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
			const hata::FighterId Him = Stage.Add(SparringPartner(Player), hata::Rank::Peasant, bHero ? hata::Team::Enemy : hata::Team::Player, {9.0f, 1.5f}, {-1.0f, 0.0f});
			Stage.Advance(20);
			double Worst = 0.0;
			FString Where;
			FVector Path[2][2][3];           // hips and head; from the ground, from the capsule; three ticks
			const FName Bones[2] = {TEXT("pelvis"), TEXT("head")};
			const bool bTrace = !Only.IsEmpty() && Wanted(FString(Case.Name) + TEXT(" ") + Scene.Key);
			for (int32 T = 0, Read = 0; T < 190; ++T)
			{
				Scene.Value(Stage, Me, Him, T);
				Stage.Advance();
				const hata::Fighter& Now = Stage.Get(Me);
				Read = Now.hitstop > 0 ? 0 : Read + 1;
				for (int32 B = 0; B < 2; ++B)
				{
					const FVector At = Stage.Visual(0).Body->GetSocketLocation(Bones[B]);
					const FVector Seen[2] = {At, At - Stage.Actors[0]->GetActorLocation()};
					double Jerk[2];
					for (int32 S = 0; S < 2; ++S)
					{
						FVector* P = Path[B][S];
						P[0] = P[1]; P[1] = P[2]; P[2] = Seen[S];
						Jerk[S] = (P[2] - 2.0 * P[1] + P[0]).Size();
					}
					if (bTrace)
					{
						Say(FString::Printf(TEXT("trace %s %s %3d %-8s %3d %-6s  capsule %s  from it %s  jolt %4.1f %4.1f  %s"), Case.Name, Scene.Key, T, ReviewPhase(Now.phase), Now.phaseTick, *Bones[B].ToString(),
							*Stage.Actors[0]->GetActorLocation().ToCompactString(), *Seen[1].ToCompactString(), Jerk[0], Jerk[1], Stage.Visual(0).Shown.Clip ? Stage.Visual(0).Shown.Clip->Name : TEXT("walking")));
					}
					if (Read > 3 && FMath::Min(Jerk[0], Jerk[1]) > Worst)
					{
						Worst = FMath::Min(Jerk[0], Jerk[1]);
						Where = FString::Printf(TEXT("%s, tick %d, %s %d"), *Bones[B].ToString(), T, ReviewPhase(Now.phase), Now.phaseTick);
					}
				}
			}
			Say(FString::Printf(TEXT("jolt %-10s %-20s %5.1f cm in a tick  (%s)"), Case.Name, Scene.Key, Worst, *Where));
		}
	}
	Say(FString::Printf(TEXT("%d strikes; worst distance of the blade from the target's axis %.0f cm; planted foot moves at most %.1f cm; a ball of a foot on the ground travels at most %.1f cm; held poses move %.4f cm%s; one body costs %.3f ms a frame"),
		Strikes, WorstBlade, WorstLock, WorstSkate, WorstFreeze, WorstFreeze > 0.01 ? *FString::Printf(TEXT(" (%s)"), *FreezeWhere) : TEXT(""), FStage::Spent * 1000.0 / FMath::Max<int64>(FStage::Shows, 1)));
	Problems += WorstLock > Drifts ? 1 : 0;
	Problems += WorstFreeze > 0.01 ? 1 : 0;
}
