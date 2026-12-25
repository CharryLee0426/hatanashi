// Guns, lanes of fire, fire pots, kegs, bamboo and burning earth: what AHataFxDirector shows and sounds of the things in a room.
// It reads CombatWorld::Props() and Hazards() and AHataArena::FrameEvents() and nothing else, so whoever adds one of them there needs no call here.
#include "HataFxDirector.h"
#include "HataFxLane.h"
#include "HataRoomBlaze.h"
#include "HataRoomPerson.h"
#include "HataFighter.h"
#include "HataFxLibrary.h"
#include "HataFxPalette.h"
#include "HataFxSound.h"
#include "HataUnits.h"
#include "Algo/Count.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	using EFxNew = FHataFxNews::EKind;

	constexpr float FxTickMs = 1000.0f / hata::kTicksPerSecond;
	constexpr float FxGunHeight = 130.0f;                      // as the shots of the arena
	constexpr float FxAimWidth = 0.3f;                         // metres to each side, only room for its one stroke; below 0.6 the shader draws a line and no lane
	constexpr int32 FxLaneKind = 4, FxCircleKind = 5, FxEmberKind = 6, FxLightKind = 7;      // as in GROUND_COLOUR of Tools/Editor/import_fx.py
	constexpr hata::Tick FxLastTicks = 12;                     // of the warning of a single gunner: his light grows bright
	constexpr float FxBody = 0.35f;                            // the radius of whoever is hit, when nobody is there who could be asked
	constexpr double FxStep = 55.0;                        // cm: what is lower than this and broad can be walked on
	constexpr int32 FxGroundKey = 1000000;                     // the shapes of ground are kept under this number plus their own, those of fighters under their id
	constexpr int32 FxGunsOfLane = 6;                          // muzzles that flash across one lane of a row; a narrow one is that of a single gunner
	constexpr int32 FxFirstBlaze = 48, FxFlamesOfBlaze = 16, FxMostBlazes = 4;     // places in the sheet of flames behind those of the fire baskets
	constexpr float FxLaneRadius = 2.0f;                       // DESIGN.md 4.1: a lane is four metres wide
	constexpr hata::Tick FxThickTicks = 18;                    // the same
	constexpr const char* FxCounter = "boss_gensai";           // only his gunners have somebody who counts for them
	constexpr float FxLit = 0.06f;                             // seconds a flash is overdue when nobody has drawn it yet
	constexpr int32 FxScorches = 6;                            // burnt places that stay to be seen; the oldest makes room
	constexpr float FxEmberSeen = 0.05f, FxEmberMetres = 20.0f;      // share of the picture's height that the glow of a match takes, and how far away it still does
	const FName FxFirePot(TEXT("SM_FirePot_A"));
	constexpr float FxPotScale = 1.25f;                        // in the air and on the ground it is drawn larger than in the hand, or nobody finds it in the grass
	constexpr int32 FxJetOfGun = 11, FxBankOfGun = 4;          // clouds of one shot
	constexpr int32 FxJetsOfBlast = 9, FxCloudsOfJet = 4, FxSootOfBlast = 11, FxVapourOfBlast = 5;
	// Three lanes at once and two blasts in their smoke. With fewer places the last guns would wipe out the smoke of the first.
	static_assert(3 * FxGunsOfLane * (FxJetOfGun + FxBankOfGun) + 2 * (FxJetsOfBlast * FxCloudsOfJet + FxSootOfBlast + FxVapourOfBlast) <= FHataSheets::SmokePlaces);

	int32 FxGunsOf(const hata::HazardDef& Lane) { return Lane.radius < HataFx::NarrowLane ? 1 : FxGunsOfLane; }
	const hata::MoveDef* FxCurrent(const hata::Fighter& F) { return F.moveIndex >= 0 && F.moveIndex < int32(F.def.moves.size()) ? &F.def.moves[F.moveIndex] : nullptr; }
	const TCHAR* FxNameOf(hata::PropKind Kind)
	{
		switch (Kind)
		{
			case hata::PropKind::Cover: return TEXT("Cover");
			case hata::PropKind::Pot: return TEXT("Pot");
			case hata::PropKind::Banner: return TEXT("Banner");
			case hata::PropKind::Rack: return TEXT("Rack");
			case hata::PropKind::Stake: return TEXT("Stake");
			case hata::PropKind::Keg: return TEXT("Keg");
		}
		return TEXT("");
	}
}

// ---- Where ----

float AHataFxDirector::GroundAt(hata::Vec2 At, float Clear) const
{
	// A keg or a stack of stone may stand exactly there. The middle one of five heights is that of the ground around it, and on the edge of a
	// platform still that of the platform.
	const hata::Fighter* Me = Player();
	const double Level = Me ? Feet(*Me).Z : 0.0;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(HataFxFloor), true);
	for (const auto& [Id, Body] : Arena.IsValid() ? Arena->AllBodies() : TMap<hata::FighterId, TWeakObjectPtr<AHataFighter>>())
	{
		Query.AddIgnoredActor(Body.Get());
	}
	TArray<float, TInlineAllocator<5>> Found;
	for (const hata::Vec2 Off : {hata::Vec2{0.0f, 0.0f}, hata::Vec2{Clear, 0.0f}, hata::Vec2{-Clear, 0.0f}, hata::Vec2{0.0f, Clear}, hata::Vec2{0.0f, -Clear}})
	{
		const FVector Place = HataUnits::ToWorld(At + Off, Level);
		Found.Add(GetWorld()->LineTraceSingleByChannel(Hit, Place + FVector(0.0, 0.0, 260.0), Place - FVector(0.0, 0.0, 300.0), ECC_Pawn, Query) ? float(Hit.ImpactPoint.Z) : float(Level));
	}
	Found.Sort();
	return Found[2];
}

// The ground of the map alone is measured: a line lies on it and ends at the foot of what stands there.
FLinearColor AHataFxDirector::BedOf(const FVector& Middle, float Yaw, float HalfLength, float HalfWidth) const
{
	constexpr int32 Along = 11, Across = 3;
	constexpr double Deep = 72.0;                              // as deep as the box of the decal
	const FVector Way = FRotator(0.0, Yaw, 0.0).Vector(), Side(-Way.Y, Way.X, 0.0);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(HataFxBed), true);
	TArray<FVector, TInlineAllocator<Along * Across>> Found;
	for (int32 i = 0; i < Along * Across; ++i)
	{
		const FVector At = Middle + Way * (HalfLength * (2.0 * (i / Across) / (Along - 1) - 1.0)) + Side * (HalfWidth * 0.95 * (i % Across - 1));
		double Highest = -MAX_dbl;
		for (const TWeakObjectPtr<UPrimitiveComponent>& Piece : Earth)
		{
			FHitResult Hit;
			if (Piece.IsValid() && Piece->LineTraceComponent(Hit, At + FVector(0.0, 0.0, Deep), At - FVector(0.0, 0.0, Deep), Query))
			{
				Highest = FMath::Max(Highest, Hit.ImpactPoint.Z);
			}
		}
		if (Highest > At.Z - Deep)
		{
			Found.Add(FVector(At.X, At.Y, Highest));
		}
	}
	FVector4f Bed = HataFx::Bed(Middle, Found);
	// A veranda is no ground of the map, and yet one stands on it. Where a shape touches such a step, colour is laid on that as well.
	for (const FBox& Step : Decks)
	{
		const FVector Off = Step.GetCenter() - Middle, Half = Step.GetExtent();
		const double High = Step.Max.Z - (Bed.X + Bed.Y * Step.GetCenter().X + Bed.Z * Step.GetCenter().Y);
		if (High < FxStep + 15.0 && FMath::Abs(Off | Way) < HalfLength + FMath::Abs(Half.X * Way.X) + FMath::Abs(Half.Y * Way.Y)
			&& FMath::Abs(Off | Side) < HalfWidth + FMath::Abs(Half.X * Side.X) + FMath::Abs(Half.Y * Side.Y))
		{
			Bed.W = FMath::Max(Bed.W, float(High) + 8.0f);
		}
	}
	return FLinearColor(Bed);
}

float AHataFxDirector::NearPlayer(const FVector& At, float Metres) const
{
	return Player() ? FMath::Clamp(1.2f - float(FVector::Dist(At, Feet(*Player()))) / (Metres * 100.0f), 0.0f, 1.0f) : 0.0f;
}

FVector AHataFxDirector::Heard(const FVector& At) const
{
	const FVector Me = Player() ? Chest(*Player()) : At, Way = At - Me;
	return Me + Way.GetClampedToMaxSize(1200.0);
}

bool AHataFxDirector::IsGun(const hata::MoveDef* Move) const
{
	return Move && Move->projectileSpeed >= Audio->Number("gun", "minSpeed", 45.0f);
}

void AHataFxDirector::Forget()
{
	Watch.Forget();
	Calls.Forget();
	Beat = FHataFxBeat();
	Beat.Round = hata::Tick(Audio->Number("beatMusic", "roundTicks", 330.0f));
	Beat.Row = hata::Tick(Audio->Number("beatMusic", "rowTicks", 110.0f));
	for (FPot& Pot : Pots)
	{
		Pot.Mesh->DestroyComponent();
	}
	Pots.Reset();
	for (const FFuse& Fuse : Fuses)
	{
		Audio->Stop(Fuse.Ticket);
	}
	Fuses.Reset();
	Muzzles.Reset();
	Staged.Reset();
	Blazes.Reset();                                           // FindFires, which follows, empties their places in the sheet
	Floors.Reset();
	Earth.Reset();
	Decks.Reset();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Pieces(*It);
		if (It->ActorHasTag(TEXT("HataGround")))               // build_rooms.py puts it on the ground of every room
		{
			Earth.Append(Pieces);
			continue;
		}
		for (const UStaticMeshComponent* Piece : Pieces)
		{
			const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Piece);
			if (!Piece->GetStaticMesh() || !Piece->IsQueryCollisionEnabled() || Piece->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
			{
				continue;
			}
			for (int32 i = 0; i < (Many ? Many->GetInstanceCount() : 1); ++i)
			{
				FTransform Place = Piece->GetComponentTransform();
				if (Many)
				{
					Many->GetInstanceTransform(i, Place, true);
				}
				const FBox Box = Piece->GetStaticMesh()->GetBoundingBox().TransformBy(Place);
				const FVector Size = Box.GetSize();
				if (Size.Z < FxStep && FMath::Min(Size.X, Size.Y) > 80.0)
				{
					Decks.Add(Box);
				}
			}
		}
	}
	for (FGround& Ground : Grounds)
	{
		Ground.Lies = FVector4f(0.0f, 0.0f, 0.0f, 0.0f);
	}
	MakeScorches();
	for (UDecalComponent* Mark : Burnt)
	{
		Mark->SetVisibility(false);
	}
	if (BlazeLight)
	{
		BlazeLight->SetVisibility(false);
	}
}

// ---- Every frame ----

void AHataFxDirector::FollowGround(float DeltaSeconds)
{
	const hata::CombatWorld& World = *Arena->World();
	const hata::Tick Tick = World.Now();
	std::vector<hata::Hazard> Hazards = World.Hazards();
	for (FStaged& One : Staged)
	{
		One.Ground.age = Tick - One.Born + 1;
	}
	Staged.RemoveAll([](const FStaged& One) { return One.Ground.age > One.Ground.def.warn + One.Ground.def.active; });
	for (const FStaged& One : Staged)
	{
		Hazards.push_back(One.Ground);
	}
	const TArray<FHataFxNews> News = Watch.Look(Tick, World.Props(), Hazards, Arena->FrameEvents(), [&World](hata::FighterId Id)
	{
		const hata::Fighter* F = World.Find(Id);
		return F && hata::InFight(*F);
	});
	Announce(News);
	FollowBeat(News);
	for (const hata::Hazard& One : Hazards)
	{
		DrawGround(One);
	}
	FollowPots(DeltaSeconds);
	FollowBlazes(Hazards);
	if (!bScorched && Player() && !Burnt.IsEmpty())
	{
		Burnt[0]->DecalSize = FVector(5.0);
		Burnt[0]->SetWorldLocation(Feet(*Player()) - FVector(0.0, 0.0, 100.0));
		Burnt[0]->SetVisibility(true);
	}
	for (const FMuzzle& One : Muzzles)
	{
		if (One.Due <= Now)
		{
			Muzzle(One.At, One.Way, 0.9f);
			const FVector End = One.At + One.Way * One.Reach;
			const APlayerController* Eyes = Controller();
			const FVector Side = FVector::CrossProduct(One.Way, Eyes && Eyes->PlayerCameraManager ? Eyes->PlayerCameraManager->GetCameraLocation() - (One.At + End) * 0.5 : FVector::UpVector).GetSafeNormal() * 0.8;
			Sheets.Strip(One.At - Side, One.At + Side, Now - 0.03f, End - Side, End + Side, Now, 0.08f, 0.5f, HataPalette::White, true);
			const float Floor = float(End.Z) - FxGunHeight * 0.4f;
			Dust(End, -One.Way, 2, 30.0f, 0.4f, HataPalette::LimeDust, Floor);
			Scraps(End, -One.Way, 3, 3, 3.0f, HataPalette::Lime, Floor, 260.0f);
		}
	}
	Muzzles.RemoveAll([this](const FMuzzle& One) { return One.Due <= Now; });
	for (const FHataFxCalls::FCall& Call : Calls.Due(Tick))
	{
		Audio->PlayAt(Audio->CallOf(Call.Row, Call.Count), HataUnits::ToWorld(Call.At, GroundAt(Call.At) + 160.0f), (Tick - Call.Due) * FxTickMs);
	}
}

void AHataFxDirector::FollowBeat(const TArray<FHataFxNews>& News)
{
	const hata::Tick Tick = Arena->World()->Now();
	const FHataFxNews* Lit = News.FindByPredicate([](const FHataFxNews& One) { return One.Kind == EFxNew::LaneLit && One.Id >= 0; });
	if (Lit)
	{
		Beat.Ignite(Tick - Lit->Late);
	}
	if (Score.IsEmpty() || Beat.Began < 0)
	{
		return;
	}
	const FString Ends = Audio->Entry("beatMusic", TEXT("endsAt"));
	for (const auto& [Id, Track] : Tracks)
	{
		if (Track.State == Ends || (Arena->Boss() && Arena->Quiet()))
		{
			Audio->Music(FString(), 0.0f, 1.5f);               // from here on he has no beat any more
			Score.Reset();
			return;
		}
	}
	if (Lit && Audio->MusicNow() != Score)
	{
		Audio->Music(Score, float(Beat.Place(Tick)) / hata::kTicksPerSecond, 0.05f);
	}
	else if (Lit && Player() && hata::InFight(*Player()))
	{
		// After a perfect dodge the fight runs slowly for a moment, the sound card never does. Whenever a row lights its matches the two are brought together again.
		// Once he has fallen there is nothing to be counted any more.
		const double Played = Audio->MusicSeconds() * hata::kTicksPerSecond;
		if (const hata::Tick Ahead = Beat.Ahead(Tick, Played); FMath::Abs(Ahead) > Audio->Number("beatMusic", "driftTicks", 3.0f))
		{
			Audio->Music(Score, FMath::Max(0.0f, float(Played - Ahead) / hata::kTicksPerSecond), 0.12f);
		}
	}
}

// ---- News ----

void AHataFxDirector::Announce(const TArray<FHataFxNews>& All)
{
	const hata::CombatWorld& World = *Arena->World();
	const FVector Me = Player() ? Feet(*Player()) : FVector::ZeroVector;
	const auto Closest = [&](TFunctionRef<bool(const FHataFxNews&)> bWanted)
	{
		// Several at once are heard once, from the one that concerns him most.
		const FHataFxNews* Best = nullptr;
		double Least = 0.0;
		for (const FHataFxNews& One : All)
		{
			if (bWanted(One))
			{
				const FVector From = HataUnits::ToWorld(One.Ground.from, Me.Z), To = One.Ground.lane ? HataUnits::ToWorld(One.Ground.to, Me.Z) : From;
				const double Away = FMath::PointDistToSegment(Me, From, To);
				Least = !Best || Away < Least ? Away : Least;
				Best = !Best || Away <= Least ? &One : Best;
			}
		}
		return Best;
	};
	const auto Of = [](EFxNew Kind) { return [Kind](const FHataFxNews& One) { return One.Kind == Kind; }; };
	if (const FHataFxNews* One = Closest(Of(EFxNew::LaneLit)))
	{
		Audio->PlayAt(Audio->Entry("lane", FString(), "warn"), Heard(HataUnits::ToWorld(One->At, Me.Z + FxGunHeight)));
	}
	if (const FHataFxNews* One = Closest(Of(EFxNew::LaneFinal)))
	{
		Audio->PlayAt(Audio->Entry("lane", FString(), "final"), Heard(HataUnits::ToWorld(One->At, Me.Z + FxGunHeight)));
	}
	if (const FHataFxNews* One = Closest([](const FHataFxNews& N) { return N.Kind == EFxNew::CircleLit; }))
	{
		Audio->PlayAt(Audio->Entry("circle", FString(), "warn"), Heard(HataUnits::ToWorld(One->At, Me.Z + 30.0f)));
	}
	if (const FHataFxNews* One = Closest(Of(EFxNew::LaneFires)))
	{
		const int32 Lanes = Algo::CountIf(All, Of(EFxNew::LaneFires));
		const FVector At = HataUnits::ToWorld(One->At, Me.Z + FxGunHeight);
		const bool bFar = FVector::Dist2D(At, Me) > Audio->Number("lane", "farMetres", 16.0f) * 100.0f;
		Audio->PlayAt(Audio->Entry("lane", FString(), Lanes > 1 ? (bFar ? "volleyFar" : "volley") : (bFar ? "oneFar" : "one")), At, One->Late * FxTickMs);
		Shake(FVector::UpVector, 1.4f + 2.2f * NearPlayer(At, 26.0f), 0.35f, 0.0f, 0.35f);
		Rumble(0.25f + 0.3f * NearPlayer(At, 26.0f), 0.2f, 0.25f);
	}
	const bool bCounted = std::any_of(World.Fighters().begin(), World.Fighters().end(), [](const hata::Fighter& F) { return F.def.id == FxCounter; });
	for (const FHataFxNews& One : All)
	{
		switch (One.Kind)
		{
			case EFxNew::LaneFires:
				FireLane(One);
				if (bCounted && One.Id >= 0)
				{
					Calls.Fired(FHataFxCalls::RowOf(One.Ground.cause), World.Now() - One.Late, One.At, hata::Tick(Audio->Number("calls", "firstTicks", 42.0f)), hata::Tick(Audio->Number("calls", "everyTicks", 70.0f)));
				}
				break;
			case EFxNew::CircleStrikes:
				if (!One.bBlast && One.Ground.active > 1)
				{
					Audio->PlayAt(Audio->Entry("circle", FString(), "burns"), HataUnits::ToWorld(One.At, GroundAt(One.At) + 30.0f));
					Crackle(HataUnits::ToWorld(One.At, GroundAt(One.At)), float(One.Ground.active) / hata::kTicksPerSecond);
				}
				else if (!One.bBlast)
				{
					Audio->PlayAt(Audio->Entry("prop", TEXT("Pot"), "blast"), HataUnits::ToWorld(One.At, GroundAt(One.At) + 30.0f));
					Explode(HataUnits::ToWorld(One.At, GroundAt(One.At)), One.Ground.radius, false);
				}
				else
				{
					// Which thing it was: the watcher has seen its circle for as long as it burned.
					const bool bKeg = Fuses.ContainsByPredicate([&](const FFuse& F) { const auto* Seen = Watch.Thing(F.Id); return Seen && Seen->Last.circle == One.Id && Seen->Last.def.kind == hata::PropKind::Keg; }) || One.Ground.radius >= 2.9f;
					const FVector At = HataUnits::ToWorld(One.At, GroundAt(One.At));
					Audio->PlayAt(Audio->Entry("prop", bKeg ? TEXT("Keg") : TEXT("Pot"), "blast"), At + FVector(0.0, 0.0, 40.0), One.Late * FxTickMs);
					Audio->PlayAt(Audio->Entry("prop", bKeg ? TEXT("Keg") : TEXT("Pot"), "broken"), At + FVector(0.0, 0.0, 40.0), 0.0f, -8.0f);       // what it was made of
					Explode(At, One.Ground.radius, !bKeg);
				}
				break;
			case EFxNew::LaneLit:
			case EFxNew::LaneFinal:
			case EFxNew::CircleLit:
				break;
			default:
				AnnounceThing(One);
				break;
		}
	}
}

void AHataFxDirector::AnnounceThing(const FHataFxNews& One)
{
	const TCHAR* const Kind = FxNameOf(One.Prop.kind);
	const float Floor = GroundAt(One.At, One.Prop.radius + 0.4f) + 1.0f;
	const FVector Foot = HataUnits::ToWorld(One.At, Floor), Middle = Foot + FVector(0.0, 0.0, 85.0);
	if (AnnounceRed(One, Floor))
	{
		return;
	}
	const bool bShelf = One.Prop.tag == "shelf" || One.Prop.tag == "cabinet", bBamboo = One.Prop.kind == hata::PropKind::Cover && One.Prop.hits > 0 && !bShelf, bStone = One.Prop.kind == hata::PropKind::Cover && !bBamboo && !bShelf;
	const auto Say = [&](const char* Field, const FVector& At, float SkipMs = 0.0f) { Audio->PlayAt(Audio->Entry("prop", bShelf ? TEXT("shelf") : Kind, Field), At, SkipMs); };
	switch (One.Kind)
	{
		case EFxNew::Thrown:
			Say("thrown", Middle + FVector(0.0, 0.0, 60.0), One.Late * FxTickMs);
			break;
		case EFxNew::Landed:
			Say("lands", Foot);
			Dust(Foot, FVector::ZeroVector, 4, 30.0f, 0.24f, HataPalette::Dust, Floor, 0.0f, 0.6f);
			Scraps(Foot, FVector::UpVector, 4, 3, 2.6f, HataPalette::Mud, Floor, 150.0f);
			break;
		case EFxNew::Kicked:
			Say("kicked", Foot);
			Dust(Foot, FVector::ZeroVector, 3, 34.0f, 0.22f, HataPalette::Dust, Floor, 0.0f, 0.6f);
			Sparks(Foot + FVector(0.0, 0.0, 15.0), FVector::UpVector, 8, 260.0f, 3.5f, HataPalette::Spark);
			break;
		case EFxNew::KegLit:
			Say("hit", Middle);
			Sparks(Middle, FVector::UpVector, 14, 330.0f, 4.0f, HataPalette::Spark);
			Scraps(Middle, FVector::UpVector, 5, 2, 8.0f, HataPalette::Wood, Floor, 240.0f);
			break;
		case EFxNew::Hit:
		{
			const FVector At = Middle + FVector(Random.FRandRange(-22.0f, 22.0f), Random.FRandRange(-22.0f, 22.0f), Random.FRandRange(-20.0f, 35.0f));
			Say(bStone ? "stone" : "hit", At);
			if (bStone)
			{
				Dust(At, FVector::ZeroVector, 5, 44.0f, 0.45f, HataPalette::LimeDust, Floor);
				Scraps(At, FVector::UpVector, 9, 3, 3.4f, HataPalette::Lime, Floor, 330.0f);
			}
			else if (bShelf)
			{
				Scraps(At, FVector::UpVector, 7, 2, 11.0f, HataPalette::Wood, Floor, 330.0f);
				Pages(At + FVector(0.0, 0.0, 40.0), (At - (Player() ? Feet(*Player()) : At)).GetSafeNormal2D() * -0.6, 4, 260.0f, Floor);      // out of the front, onto whoever strikes
				Dust(At, FVector::ZeroVector, 2, 30.0f, 0.22f, HataPalette::Dust, Floor, 0.0f, 0.6f);
			}
			else
			{
				Splinter(At, bBamboo ? 9 : 6, 10.0f, Floor, 330.0f);
				Dust(At, FVector::ZeroVector, 2, 30.0f, 0.22f, HataPalette::Dust, Floor, 0.0f, 0.6f);
			}
			break;
		}
		case EFxNew::Broken:
			Say("broken", Middle);
			if (bShelf)
			{
				BreakShelf(Foot, One.Prop.radius, Floor);
				break;
			}
			for (int32 i = 0; i < 7; ++i)                                             // all of it flies apart, not one point in its middle
			{
				const float Turn = 6.283f * Random.GetFraction(), Reach = One.Prop.radius * 100.0f * FMath::Sqrt(Random.GetFraction());
				const FVector Off(FMath::Cos(Turn) * Reach, FMath::Sin(Turn) * Reach, 0.0), From = Middle + Off + FVector(0.0, 0.0, Random.FRandRange(-60.0f, 60.0f));
				Splinter(From, bBamboo ? 5 : 3, 12.0f, Floor, 460.0f);
				Splinter(From, bBamboo ? 2 : 1, 36.0f, Floor, 330.0f);                // whole pieces of a cane
				Dust(Foot + Off + FVector(0.0, 0.0, 30.0), FVector::ZeroVector, 1, 74.0f, 0.32f, HataPalette::Dust, Floor);
			}
			if (One.Prop.kind == hata::PropKind::Rack)
			{
				Sparks(Middle, FVector::UpVector, 26, 360.0f, 5.0f, HataPalette::Match);     // the matches that lay on it
				Powder(Middle, FVector::UpVector, 5, 60.0f, 70.0f, 2.0f, 0.5f, false, Floor);
				// Its row has no fire any more, so nobody counts for it. Racks are numbered as the points of the map are.
				TArray<const hata::PointDef*> Racks;
				for (const hata::PointDef& Point : Arena->World()->Points())
				{
					if (Point.id == "rack")
					{
						Racks.Add(&Point);
					}
				}
				Racks.StableSort([](const hata::PointDef& A, const hata::PointDef& B) { return A.order < B.order; });
				const int32 Row = Racks.IndexOfByPredicate([&](const hata::PointDef* Point) { return hata::Length(Point->at - One.At) < 1.0f; });
				if (Row != INDEX_NONE)
				{
					Calls.Silence(Row + 1);
				}
			}
			Shake(FVector::UpVector, 2.2f * NearPlayer(Middle), 0.3f * NearPlayer(Middle), 0.0f, 0.2f);
			break;
		case EFxNew::Fell:
			Say("falls", Foot);
			Dust(Foot, FVector::ZeroVector, 5, 52.0f, 0.26f, HataPalette::Dust, Floor, 0.0f, 0.8f);
			break;
		default:
			break;
	}
}

void AHataFxDirector::OnEncounter(const hata::EncounterEvent& Event, const std::vector<hata::PointDef>& Points, const hata::VolleyRound& Round)
{
	const FTimed Timed{EventMs};
	Now = float(GetWorld()->GetTimeSeconds());
	const hata::CombatWorld* World = Arena.IsValid() ? Arena->World() : nullptr;
	const hata::PointDef* Point = Event.point >= 0 && Event.point < int32(Points.size()) ? &Points[Event.point] : nullptr;
	if (!World)
	{
		return;
	}
	using EGoal = hata::EncounterEvent::Kind;
	if (OnTownEncounter(Event, Point) || OnRedEncounter(Event, Point))
	{
		return;
	}
	switch (Event.kind)
	{
		case EGoal::Ignite:
			if (Point)
			{
				const auto End = std::find_if(Points.begin(), Points.end(), [Point](const hata::PointDef& Other) { return Other.id == Point->id && Other.order == Point->order + 1; });
				if (End != Points.end())
				{
					FStaged New;
					New.Born = World->Now();
					New.Ground.id = NextStaged--;
					New.Ground.def.lane = true;
					New.Ground.def.from = Point->at;
					New.Ground.def.to = End->at;
					New.Ground.def.radius = Point->radius > 0.0f ? Point->radius : FxLaneRadius;
					New.Ground.def.warn = Round.ignite;
					New.Ground.def.active = Round.volley;
					New.Ground.def.thick = FMath::Min(FxThickTicks, Round.ignite);
					New.Ground.def.telegraph = hata::Telegraph::Projectile;
					Staged.Add(New);
				}
			}
			break;
		case EGoal::Count:
		{
			hata::Vec2 Middle;
			int32 Lanes = 0;
			for (const hata::PointDef& One : Points)
			{
				if (One.id == "lane" && One.order % 2 == 0)
				{
					Middle = Middle + One.at;
					++Lanes;
				}
			}
			Middle = Middle * (1.0f / FMath::Max(Lanes, 1));
			Audio->PlayAt(Audio->CallOf(0, Event.count), HataUnits::ToWorld(Middle, GroundAt(Middle) + 160.0f));
			break;
		}
		case EGoal::Knocked:
			if (Point)
			{
				Audio->PlayAt(Audio->Entry("encounter", TEXT("Knocked")), HataUnits::ToWorld(Point->at, GroundAt(Point->at) + 110.0f));
			}
			break;
		case EGoal::Lit:
			if (Point)
			{
				Crackle(HataUnits::ToWorld(Point->at, GroundAt(Point->at)), 1.0e6f);         // until the room is left
			}
			if (Point && !AHataRoomBlaze::Tends(GetWorld(), HataUnits::ToWorld(Point->at)))
			{
				FStaged New;                                  // it burns until the room is left
				New.Born = World->Now();
				New.Ground.id = NextStaged--;
				New.Ground.def.from = New.Ground.def.to = Point->at;
				New.Ground.def.radius = Point->radius > 0.0f ? Point->radius : 0.9f;
				New.Ground.def.active = MAX_int32 / 4;
				Staged.Add(New);
			}
			break;
		case EGoal::Left:
			Staged.RemoveAll([](const FStaged& One) { return One.Ground.def.lane; });       // they hold their fire
			break;
		default:
			break;
	}
}

// ---- Lines and circles ----

void AHataFxDirector::DrawGround(const hata::Hazard& H)
{
	const hata::HazardDef& Def = H.def;
	const bool bStrikes = H.age > Def.warn;
	float* Floor = Floors.Find(H.id);
	const FLinearColor Colour = HataPalette::Of(Def.telegraph).Colour;
	if (Def.lane)
	{
		const hata::Vec2 Line = Def.to - Def.from;
		const float Metres = hata::Length(Line);
		Floor = Floor ? Floor : &Floors.Add(H.id, 0.5f * (GroundAt(Def.from + Line * 0.1f) + GroundAt(Def.to - Line * 0.1f)));
		const FVector Middle = HataUnits::ToWorld((Def.from + Def.to) * 0.5f, *Floor);
		// It becomes thick within three ticks and stays so until nothing flies any more. Its colour and its brightness never change.
		const float Thick = Def.thick > 0 ? FMath::Clamp(float(H.age - (Def.warn - Def.thick)) / 3.0f, 0.0f, 1.0f) : bStrikes ? 1.0f : 0.0f;
		const bool bAlone = FxGunsOf(Def) == 1;                // one gunner behind a slit: what falls through it is light, and his ball comes on the line in its middle
		const float Body = bAlone ? Player() ? Player()->def.radius : FxBody : 0.0f, Last = bStrikes ? 1.0f : FMath::Clamp(float(H.age - (Def.warn - FxLastTicks)) / FxLastTicks, 0.0f, 1.0f);
		const bool bHarmless = bStrikes && Def.damage <= 0.0f && Def.postureDamage <= 0.0f && Def.owner != hata::kNoFighter;       // an order that has been answered: the bundles have it
		if (UMaterialInstanceDynamic* Look = bHarmless ? nullptr : bAlone ? Shape(FxGroundKey + H.id, FxLightKind, Middle, float(HataUnits::ToRotation(Line).Yaw), Metres * 50.0f, (Def.radius + Body) * 100.0f, Metres, FMath::Clamp(H.age / 14.0f, 0.05f, 1.0f), Thick, Colour, 1.0f, Last * Last)
			: Shape(FxGroundKey + H.id, FxLaneKind, Middle, float(HataUnits::ToRotation(Line).Yaw), Metres * 50.0f, Def.radius * 100.0f, Metres, FMath::Clamp(H.age / 14.0f, 0.05f, 1.0f), Thick, Colour, 1.25f))
		{
			Look->SetVectorParameterValue(TEXT("Ring"), FLinearColor(0.0f, 0.0f, 0.0f, Body));
			const TArray<FVector4f> Safe = HataFx::Shelters(Def, Arena->World()->Props());
			const FName Names[] = {TEXT("Cover0"), TEXT("Cover1"), TEXT("Cover2"), TEXT("Cover3")};
			for (int32 i = 0; i < 4; ++i)
			{
				Look->SetVectorParameterValue(Names[i], Safe.IsValidIndex(i) ? FLinearColor(Safe[i].X, Safe[i].Y, Safe[i].Z, 1.0f) : FLinearColor(0.0f, 0.0f, 0.0f, 0.0f));
			}
		}
		if (!bStrikes)
		{
			// The matches of the row, blown into a glow while it takes aim
			const FVector Way = HataUnits::ToWorld(Line).GetSafeNormal(), Aside(-Way.Y, Way.X, 0.0);
			const float Stand = float(AHataRoomPerson::Stand(GetWorld(), HataUnits::ToWorld(Def.from), *Floor));       // some stand on a platform
			const FVector Row = HataUnits::ToWorld(Def.from, Stand + FxGunHeight - 8.0f);
			for (int32 i = 0, Guns = FxGunsOf(Def); i < Guns; ++i)
			{
				const float Breath = 0.75f + 0.25f * FMath::Sin(Now * 7.0f + i * 2.3f + H.id);
				Glow(Row + Aside * ((i - 0.5f * (Guns - 1)) / Guns * 2.0f * Def.radius * 100.0f), 26.0f, Breath * (1.1f + 1.7f * Thick) * FMath::Clamp(H.age / 20.0f, 0.0f, 1.0f), HataPalette::Match, FxEmberSeen * (0.8f + 0.5f * Thick));
			}
		}
		return;
	}
	Floor = Floor ? Floor : &Floors.Add(H.id, GroundAt(Def.from));
	const FVector Middle = HataUnits::ToWorld(Def.from, *Floor);
	const float Radius = Def.radius * 100.0f;
	if (!bStrikes)
	{
		Shape(FxGroundKey + H.id, FxCircleKind, Middle, 0.0f, Radius, Radius, 1.0f, Def.warn > 0 ? float(H.age) / Def.warn : 1.0f, 0.0f, Colour, 1.35f);
	}
	else if (Def.active > 1)
	{
		const float Left = float(Def.warn + Def.active - H.age);
		Shape(FxGroundKey + H.id, FxEmberKind, Middle, 0.0f, Radius, Radius, 1.0f, 1.0f, 0.0f, HataPalette::Fire, 1.5f * FMath::Clamp(Left / 40.0f, 0.0f, 1.0f));
	}
}

void AHataFxDirector::DrawGunner(const hata::Fighter& F, FTrack& Track, float DeltaSeconds)
{
	const auto Gun = std::find_if(F.def.moves.begin(), F.def.moves.end(), [this](const hata::MoveDef& Move) { return IsGun(&Move); });
	if (Gun == F.def.moves.end() || !hata::InFight(F))
	{
		return;
	}
	const hata::MoveDef* Move = FxCurrent(F);
	const bool bShoots = F.phase == hata::Phase::Startup && IsGun(Move), bAims = !bShoots && F.phase == hata::Phase::Idle && Track.State.EndsWith(TEXT("_aim"));
	const bool bFinal = bShoots && F.phaseTick >= F.action.tracking;
	if (bFinal && Track.Hissed != F.action.swing)
	{
		Track.Hissed = F.action.swing;
		Audio->PlayAt(Audio->Entry("gun", FString(), "warn"), Heard(Chest(F)));
	}
	// His match, on the pan of the gun that he holds. It breathes while he waits, is blown bright when he raises the gun and flares before the shot.
	const FVector Way = HataUnits::ToWorld(F.facing).GetSafeNormal(), Foot = Feet(F);
	FVector Match;
	if (!SocketOf(F.id, TEXT("Pan"), Match))
	{
		if (!bAims && !bShoots)
		{
			return;                                            // it hangs at his belt, and there no match burns
		}
		FVector Grip, Tip;
		const bool bHeld = WeaponOf(F, Grip, Tip) && (F.phase != hata::Phase::Idle || FVector::Dist(Grip, Tip) > 1.0);
		Match = bHeld ? Grip + (Tip - Grip) * 0.12 + FVector(0.0, 0.0, 5.0) : Foot + FVector(0.0, 0.0, Height(F) * 0.66) + Way * 42.0 + FVector(-Way.Y, Way.X, 0.0) * 14.0;
	}
	Ember(Match, bFinal ? 1.0f : bAims || bShoots ? 0.55f : 0.0f, F.id * 1.7f, DeltaSeconds);
	if (Now >= Track.WispDue)
	{
		Track.WispDue = Now + 0.35f;
		FHataParticle P;
		P.At = Match; P.Velocity = FVector(8.0, 3.0, 26.0); P.Life = 1.3f; P.Size0 = 3.0f; P.Size1 = 17.0f; P.Drag = 0.4f; P.Colour = HataPalette::Powder; P.Strength = 0.10f; P.Spin = Random.FRandRange(-0.6f, 0.6f);
		Sheets.Add(EHataSheet::Puff, P, Now, Random);
	}
	if (!bAims && !bShoots)
	{
		return;
	}
	// The line on the ground, as far as a ball gets: to the first cover, to a wall, or to the end of its range.
	const float Reach = HataFx::Free(F.position, F.facing, Gun->range, Arena->World()->Props());
	FHitResult Wall;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(HataFxAim), false);
	for (const auto& [Id, Other] : Arena->AllBodies())
	{
		Query.AddIgnoredActor(Other.Get());
	}
	const FVector Eye = Foot + FVector(0.0, 0.0, FxGunHeight);
	const float Metres = GetWorld()->LineTraceSingleByChannel(Wall, Eye, Eye + Way * Reach * 100.0, ECC_Pawn, Query) ? FMath::Max(1.0f, Wall.Distance / 100.0f) : Reach;
	const float Off = F.def.radius * 100.0f;
	Shape(F.id, FxLaneKind, Foot + Way * (Metres * 50.0f + Off * 0.5f), float(HataUnits::ToRotation(F.facing).Yaw), FMath::Max(Metres * 50.0f - Off * 0.5f, 10.0f), FxAimWidth * 100.0f, FMath::Max(Metres - F.def.radius, 0.2f), 1.0f, bFinal ? 1.0f : 0.0f, HataPalette::Of(hata::Telegraph::Projectile).Colour, 1.25f);
}

// ---- Small fires that warn ----

bool AHataFxDirector::SocketOf(hata::FighterId Who, FName Socket, FVector& At) const
{
	const AHataFighter* Body = Arena.IsValid() ? Arena->BodyOf(Who) : nullptr;
	TInlineComponentArray<UStaticMeshComponent*> Pieces;
	if (Body)
	{
		Body->GetComponents(Pieces);
	}
	for (const UStaticMeshComponent* Piece : Pieces)
	{
		if (Piece->IsVisible() && Piece->GetStaticMesh() && Piece->GetAttachSocketName().ToString().StartsWith(TEXT("hand_")) && Piece->DoesSocketExist(Socket))
		{
			At = Piece->GetSocketLocation(Socket);
			return true;
		}
	}
	return false;
}

// A match or the end of a fuse that a man carries. Heat: 0 it only smoulders, 1 it is about to do harm.
void AHataFxDirector::Ember(const FVector& At, float Heat, float Phase, float DeltaSeconds)
{
	const float Breath = 0.82f + 0.18f * FMath::Sin(Now * FMath::Lerp(2.6f, 9.0f, Heat) + Phase);
	Glow(At, FMath::Lerp(26.0f, 46.0f, Heat), Breath * FMath::Lerp(1.5f, 3.2f, Heat), HataPalette::Match, FMath::Lerp(FxEmberSeen, FxEmberSeen * 1.7f, Heat));
	const float PerSecond = FMath::Lerp(1.6f, 22.0f, Heat * Heat);
	const int32 Count = FMath::Min(3, FMath::FloorToInt32(PerSecond * DeltaSeconds + Random.GetFraction()));
	Sparks(At, FVector::UpVector * 0.9, Count, FMath::Lerp(70.0f, 150.0f, Heat), FMath::Lerp(2.6f, 4.2f, Heat), HataPalette::Spark);
}

// The pot that a man has in his hand: its fuse burns there already. What he does with it says how soon it will leave the hand.
void AHataFxDirector::DrawFuse(const hata::Fighter& F, float DeltaSeconds)
{
	const AHataFighter* Body = Arena->BodyOf(F.id);
	TInlineComponentArray<UStaticMeshComponent*> Pieces;
	if (Body && hata::InFight(F))
	{
		Body->GetComponents(Pieces);
	}
	for (const UStaticMeshComponent* Piece : Pieces)
	{
		if (Piece->IsVisible() && Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetFName() == FxFirePot)
		{
			Ember(Piece->GetComponentTransform().TransformPosition(HataFx::FuseEnd), F.phase == hata::Phase::Startup ? 1.0f : 0.25f, F.id * 2.3f, DeltaSeconds);
		}
	}
}

// ---- Fire ----

void AHataFxDirector::Fire(const hata::Fighter& F)
{
	const FVector Way = HataUnits::ToWorld(F.facing).GetSafeNormal(), At = Feet(F) + FVector(0.0, 0.0, FxGunHeight) + Way * 95.0;
	const bool bMine = Player() && F.id == Player()->id, bFar = Player() && hata::Length(F.position - Player()->position) > Audio->Number("gun", "farMetres", 16.0f);
	Audio->PlayAt(Audio->Entry("gun", FString(), bFar ? "far" : "near"), At);
	Muzzle(At, Way, 1.0f);
	Shake(bMine ? -Way : Way, 1.0f + 3.0f * NearPlayer(At), 0.5f * NearPlayer(At), 0.0f, 0.18f);
	Rumble(0.4f * NearPlayer(At), 0.35f * NearPlayer(At), 0.12f);
}

void AHataFxDirector::FireLane(const FHataFxNews& News)
{
	const hata::HazardDef& Def = News.Ground;
	const hata::Vec2 Line = Def.to - Def.from;
	const float Metres = hata::Length(Line), Floor = GroundAt(Def.from);
	const float Stand = float(AHataRoomPerson::Stand(GetWorld(), HataUnits::ToWorld(Def.from), Floor));          // some shoot from a platform
	const FVector Way = HataUnits::ToWorld(Line).GetSafeNormal(), Aside(-Way.Y, Way.X, 0.0);
	const TArray<FVector4f> Safe = HataFx::Shelters(Def, Arena->World()->Props());
	const int32 Guns = FxGunsOf(Def);
	for (int32 i = 0; i < Guns; ++i)
	{
		// They do not fire as one: the first at once, the last when the lane is almost over. A single gunner fires along the line in the middle.
		const float Off = Guns == 1 ? 0.0f : ((i + Random.FRandRange(0.3f, 0.7f)) / Guns * 2.0f - 1.0f) * Def.radius;
		float Reach = Metres * Random.FRandRange(0.72f, 0.98f);
		for (const FVector4f& Cover : Safe)
		{
			Reach = FMath::Abs(Off - Cover.Y) <= Cover.Z ? FMath::Min(Reach, Cover.X) : Reach;
		}
		const int32 Turn = Guns == 1 ? 0 : (i * 5 + 2) % Guns;
		const float Wait = float(Def.active) * 0.72f * Turn / Guns + (Turn ? Random.FRandRange(-0.8f, 0.8f) : 0.0f);
		const FVector At = HataUnits::ToWorld(Def.from, Stand + FxGunHeight) + Aside * (Off * 100.0) + Way * 40.0;
		// Shot slightly downwards, for that is where the ground lights up.
		const FVector End = HataUnits::ToWorld(Def.from, Floor + FxGunHeight * 0.4f) + Aside * (Off * 100.0) + Way * (Reach * 100.0);
		Muzzles.Add({At, (End - At).GetSafeNormal(), float(FVector::Dist(At, End)), Now + FMath::Max(0.0f, Wait - News.Late) / hata::kTicksPerSecond});
	}
}

void AHataFxDirector::Muzzle(const FVector& At, const FVector& Way, float Scale)
{
	Flash(At + Way * 26.0 * Scale, 4, 34.0f * Scale, 105.0f * Scale, 0.10f, 1.6f, HataPalette::Fire);
	Flash(At + Way * 8.0, 0, 120.0f * Scale, 60.0f * Scale, 0.05f, 2.4f, HataPalette::White);
	Flash(At + Way * 58.0 * Scale, 4, 24.0f * Scale, 78.0f * Scale, 0.08f, 1.4f, HataPalette::Fire);
	Sparks(At, Way * 2.4, FMath::RoundToInt32(9 * Scale), 760.0f, 4.5f, HataPalette::Spark);
	Burst(At + Way * 40.0, 0.9f * Scale, 0.09f, HataPalette::Fire);
	const float Floor = float(At.Z) - FxGunHeight;
	// A jet that the air stops within two metres, then a bank that the wind takes away. It is gone 120 ticks after the shot, and it stands at
	// the gun, above the ground. The lines lie under it: one that is drawn while it hangs there is dimmed for its first steps, not for the rest.
	Powder(At + Way * 30.0 * Scale, Way, FMath::RoundToInt32(FxJetOfGun * Scale), 104.0f * Scale, 1150.0f * Scale, 1.9f, 0.62f, false, Floor);
	Powder(At + Way * 15.0 * Scale, Way * 0.4 + FVector(0.0, 0.0, 0.25), FxBankOfGun, 112.0f * Scale, 330.0f * Scale, 1.95f, 0.5f, false, Floor);
}

void AHataFxDirector::Powder(const FVector& At, const FVector& Way, int32 Count, float Size, float Speed, float Life, float Opacity, bool bBlack, float Floor, float Rise)
{
	for (int32 i = 0; i < Count; ++i)
	{
		const float Share = Count > 1 ? FMath::Clamp((i + Random.FRandRange(-0.45f, 0.45f)) / (Count - 1), 0.0f, 1.0f) : 0.5f;
		FHataParticle P;
		P.At = At + Random.GetUnitVector() * (Size * 0.12);
		P.Velocity = Way * Speed * FMath::Lerp(0.12f, 1.0f, Share) + Random.GetUnitVector() * (Speed * 0.10 + Size * 0.55);
		P.Life = FMath::Min(Life * Random.FRandRange(0.8f, 1.05f), bBlack ? 6.0f : 2.0f);
		P.Size0 = Size * FMath::Lerp(0.42f, 0.24f, Share); P.Size1 = Size * Random.FRandRange(1.3f, 2.2f) * FMath::Lerp(1.15f, 0.8f, Share);
		P.Drag = 4.6f; P.Gravity = -Rise * 4.6f * 0.5f; P.Spin = Random.FRandRange(-0.35f, 0.35f); P.Floor = Floor;
		P.Colour = (bBlack ? HataPalette::Soot : HataPalette::Powder) * Random.FRandRange(0.88f, 1.08f);
		P.Strength = Opacity * Random.FRandRange(0.8f, 1.0f); P.Shape = bBlack ? 1.0f : 0.0f;
		Sheets.Add(EHataSheet::Smoke, P, Now, Random);
	}
}

void AHataFxDirector::Explode(const FVector& Foot, float Metres, bool bClay)
{
	const float Radius = Metres * 100.0f, Floor = float(Foot.Z) + 1.0f, Big = Metres / 2.3f;
	const FVector Heart = Foot + FVector(0.0, 0.0, 45.0 * Big);
	Flash(Heart, 4, 210.0f * Big, 250.0f * Big, 0.06f, 4.5f, HataPalette::White);       // for two or three frames only light
	Flash(Heart, 4, 90.0f * Big, 330.0f * Big, 0.24f, 2.0f, HataPalette::Fire);
	for (int32 i = 0; i < 4; ++i)
	{
		const float Turn = 6.283f * (i + Random.GetFraction()) / 4.0f;
		Flash(Heart + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.35) * 62.0 * Big, 4, 50.0f * Big, 210.0f * Big, Random.FRandRange(0.26f, 0.40f), 1.5f, HataPalette::Fire);
	}
	Burst(Heart, 3.2f, 0.30f, HataPalette::Fire);
	Sparks(Heart, FVector::UpVector, 40, 950.0f, 6.0f, HataPalette::Spark);
	// Earth in jets out to all sides, soot that rolls up in the middle, white powder smoke between them
	for (int32 i = 0; i < FxJetsOfBlast; ++i)
	{
		const float Turn = 6.283f * (i + Random.GetFraction() * 0.6f) / FxJetsOfBlast;
		const FVector Way(FMath::Cos(Turn), FMath::Sin(Turn), Random.FRandRange(0.25f, 0.9f));
		const bool bSoot = i % 3 != 0;
		Powder(Foot + Way * 25.0, Way.GetSafeNormal(), FxCloudsOfJet, 92.0f * Big, (bSoot ? 1080.0f : 640.0f) * Big, 1.8f, bSoot ? 0.5f : 0.4f, bSoot, Floor);
		// The air that it pushes away takes the dust along the ground with it, as far as it harms.
		Dust(Foot + FVector(Way.X, Way.Y, 0.0) * 40.0, FVector(Way.X, Way.Y, 0.0) * (Radius * 2.2 / 64.0), 1, 64.0f, 0.34f, HataPalette::Dust, Floor);
		Scraps(Foot + FVector(0.0, 0.0, 8.0), Way * 2.0, 5, 3, 4.6f, HataPalette::Mud * 1.4f, Floor, 760.0f);
	}
	Powder(Heart, FVector::UpVector, FxSootOfBlast, 165.0f * Big, 700.0f * Big, 2.9f, 0.62f, true, Floor, 60.0f);
	Powder(Heart, FVector::ZeroVector, FxVapourOfBlast, 190.0f * Big, 300.0f * Big, 2.2f, 0.45f, false, Floor);
	Dust(Foot, FVector::ZeroVector, 9, 100.0f * Big, 0.38f, HataPalette::Dust, Floor);
	if (bClay)
	{
		Scraps(Heart, FVector::UpVector, 18, 3, 6.5f, HataPalette::Clay, Floor, 900.0f);
	}
	else
	{
		Splinter(Heart, 22, 22.0f, Floor, 900.0f);
	}
	Scorch(Foot, Metres * 0.62f);
	const float Near = NearPlayer(Foot, 13.0f);
	Shake(FVector::UpVector, 9.0f * Near, 1.6f * Near, 2.2f * Near, 0.5f);
	Rumble(Near, 0.6f * Near, 0.35f);
}

void AHataFxDirector::Splinter(const FVector& At, int32 Count, float Size, float Floor, float Speed)
{
	const int32 Pale = Count / 2;
	Scraps(At, FVector::UpVector, Pale, 2, Size, HataPalette::Bamboo, Floor, Speed);
	Scraps(At, FVector::UpVector, Count - Pale, 2, Size * 0.8f, HataPalette::Straw * 1.1f, Floor, Speed);
}

// They are made before the first blast, and one of them waits below the player's feet: only what is in view gets its shader, and without one
// the engine shows a red square of its own.
void AHataFxDirector::MakeScorches()
{
	const TObjectPtr<UMaterialInterface>* Material = Library ? Library->Materials.Find(TEXT("M_FxStain")) : nullptr;
	while (Material && Burnt.Num() < FxScorches)
	{
		UDecalComponent* New = NewObject<UDecalComponent>(this);
		New->SetupAttachment(RootComponent);
		UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(*Material, this);
		Look->SetVectorParameterValue(TEXT("Colour"), HataPalette::Soot * 0.5f);
		Look->SetScalarParameterValue(TEXT("Strength"), 0.78f);
		New->SetDecalMaterial(Look);
		New->SortOrder = 1;                                   // below every warning
		New->SetFadeScreenSize(0.0f);
		New->SetVisibility(false);
		New->RegisterComponent();
		Burnt.Add(New);
		bScorched = false;
	}
}

void AHataFxDirector::Scorch(const FVector& At, float Metres) { Stain(At, Metres, HataPalette::Soot * 0.5f, 0.78f); }

void AHataFxDirector::Stain(const FVector& At, float Metres, FLinearColor Colour, float Strength, float Dull)
{
	if (Burnt.IsEmpty())
	{
		return;
	}
	bScorched = true;
	UDecalComponent* Mark = Burnt[NextBurnt];
	NextBurnt = (NextBurnt + 1) % Burnt.Num();
	Mark->DecalSize = FVector(50.0, Metres * 100.0, Metres * 100.0);
	Mark->SetWorldLocationAndRotation(At, FRotator(-90.0, Random.FRandRange(0.0f, 360.0f), 0.0));
	UMaterialInstanceDynamic* Look = CastChecked<UMaterialInstanceDynamic>(Mark->GetDecalMaterial());
	Look->SetScalarParameterValue(TEXT("Seed"), Random.GetFraction() * 7.0f);
	Look->SetScalarParameterValue(TEXT("Strength"), Strength);
	Look->SetScalarParameterValue(TEXT("Dull"), Dull);
	Look->SetVectorParameterValue(TEXT("Colour"), Colour);
	FLinearColor Bed = BedOf(At, 0.0f, Metres * 100.0f, Metres * 100.0f);
	Bed.A -= 14.0f;                                           // it soaks into the ground: not on the back of whoever lies there
	Look->SetVectorParameterValue(TEXT("Bed"), Bed);
	Mark->SetVisibility(true);
	Mark->MarkRenderStateDirty();
}

// Share: how much of the height of the picture it takes at the least, up to FxEmberMetres. What warns is no smaller for being far away.
void AHataFxDirector::Glow(const FVector& At, float Size, float Strength, FLinearColor Colour, float Share)
{
	if (GlowSlot >= Sheets.Capacity(EHataSheet::Glow))
	{
		return;
	}
	const APlayerController* Eyes = Share > 0.0f ? Controller() : nullptr;
	if (Eyes && Eyes->PlayerCameraManager)
	{
		const APlayerCameraManager& Camera = *Eyes->PlayerCameraManager;
		const float Away = FMath::Min(float(FVector::Dist(Camera.GetCameraLocation(), At)), FxEmberMetres * 100.0f);
		Size = FMath::Max(Size, HataFx::Wide(Away, Camera.GetFOVAngle(), Share));
	}
	FHataSheets::FNumbers N(InPlace, 0.0f);
	N[0] = float(At.X); N[1] = float(At.Y); N[2] = float(At.Z); N[3] = Now - FxLit; N[7] = 100.0f; N[8] = N[9] = Size;
	N[12] = Colour.R; N[13] = Colour.G; N[14] = Colour.B; N[15] = Strength; N[17] = 5.0f;
	N[19] = FMath::Max(9.0f, Size * 0.25f);                    // so much nearer to the eye, that the hand and the barrel beside it do not hide it
	Sheets.Put(EHataSheet::Glow, GlowSlot++, N);
}

// ---- The big gun ----

void AHataFxDirector::DrawCannon(const hata::Fighter& F, FTrack& Track, float DeltaSeconds)
{
	const bool bLoads = Track.State == TEXT("gensai_load"), bWhite = Track.State == TEXT("gensai_white");
	const bool bFires = Track.State == TEXT("gensai_fire"), bBursts = Track.State == TEXT("gensai_misfire");
	if (!bLoads && !bWhite && !bFires && !bBursts)
	{
		return;
	}
	const FVector Way = HataUnits::ToWorld(F.facing).GetSafeNormal(), Aside(-Way.Y, Way.X, 0.0);
	FVector Breech, Mouth;
	if (!SocketOf(F.id, TEXT("Pan"), Breech) || !SocketOf(F.id, TEXT("Muzzle"), Mouth))
	{
		Breech = Feet(F) + FVector(0.0, 0.0, Height(F) * 0.62) + Way * 34.0 - Aside * 16.0;
		Mouth = Breech + Way * 82.0 + Aside * 6.0;
	}
	const float Floor = float(Feet(F).Z) + 1.0f;
	if (bLoads || bWhite)
	{
		// Loading only smoulders. The white fuse is the one white light in the fight: now a heavy blow makes it go off in his arms.
		// Struck too early he snatches the gun up and there is no white: then the match spits for the last half second.
		const bool bSpits = bLoads && F.action.startup - F.phaseTick <= 30;
		const float Flicker = 0.75f + 0.25f * FMath::Sin(Now * 41.0f) * FMath::Sin(Now * 27.0f);
		Glow(Breech, bWhite ? 150.0f : bSpits ? 60.0f : 30.0f, bWhite ? 4.2f * Flicker : bSpits ? 3.0f * Flicker : 1.8f, bWhite ? HataPalette::White : HataPalette::Match, FxEmberSeen * (bWhite ? 2.0f : 1.0f));
		const float PerSecond = bWhite ? 190.0f : bSpits ? 110.0f : 9.0f;
		const int32 Count = FMath::FloorToInt32(PerSecond * DeltaSeconds + Random.GetFraction());
		Sparks(Breech, FVector::UpVector * 0.8 - Way * 0.3, Count, bWhite ? 420.0f : bSpits ? 300.0f : 120.0f, bWhite ? 6.5f : bSpits ? 4.5f : 2.5f, bWhite ? HataPalette::White : HataPalette::Spark);
		if (Now >= Track.WispDue)
		{
			Track.WispDue = Now + (bWhite ? 0.06f : 0.3f);
			Powder(Breech, FVector::UpVector, 1, bWhite ? 34.0f : 16.0f, 90.0f, 1.0f, bWhite ? 0.32f : 0.16f, false, Floor);
		}
		return;
	}
	if (Track.bWentOff)
	{
		return;
	}
	Track.bWentOff = true;
	const float Near = NearPlayer(Mouth, 20.0f);
	if (bFires)
	{
		Muzzle(Mouth, Way, 1.8f);
		Flash(Mouth + Way * 90.0, 4, 80.0f, 290.0f, 0.18f, 1.8f, HataPalette::Fire);
		Powder(Mouth + Way * 60.0, Way, 7, 120.0f, 1500.0f, 1.8f, 0.55f, false, Floor);     // it has to be seen past: what comes next is a volley
		for (int32 i = 1; i <= 6; ++i)                        // the shot tears up the ground in front of him, ten metres far
		{
			const FVector At = Feet(F) + Way * (150.0 * i) + Aside * Random.FRandRange(-38.0f, 38.0f) * i;
			Dust(At, Way, 3, 60.0f, 0.4f, HataPalette::LimeDust, Floor, 0.012f * i);
			Scraps(At, Way, 4, 3, 4.0f, HataPalette::Mud, Floor, 420.0f);
		}
		Shake(Way, 3.0f + 7.0f * Near, 1.4f * Near, 1.6f * Near, 0.45f);
	}
	else
	{
		Flash(Breech, 0, 380.0f, 160.0f, 0.08f, 3.2f, HataPalette::White);
		Flash(Breech + FVector(0.0, 0.0, 40.0), 4, 70.0f, 290.0f, 0.26f, 1.9f, HataPalette::Fire);
		Sparks(Breech, FVector::UpVector, 46, 900.0f, 6.5f, HataPalette::Spark);
		Powder(Breech, FVector::UpVector, 9, 130.0f, 1300.0f, 1.9f, 0.85f, false, Floor, 60.0f);
		Powder(Breech, FVector::UpVector, 6, 120.0f, 500.0f, 2.6f, 0.75f, true, Floor, 60.0f);
		Scraps(Breech, FVector::UpVector, 12, 2, 12.0f, HataPalette::Wood, Floor, 620.0f);
		Burst(Breech, 2.6f, 0.3f, HataPalette::Fire);
		Shake(FVector::UpVector, 2.0f + 6.0f * Near, 1.2f * Near, -2.0f * Near, 0.4f);
	}
	Rumble(0.4f + 0.6f * Near, 0.4f * Near, 0.35f);
}

// ---- Fire pots, kegs, burning earth ----

void AHataFxDirector::FollowPots(float DeltaSeconds)
{
	for (FPot& Pot : Pots) { Pot.bSeen = false; }
	for (FFuse& Fuse : Fuses) { Fuse.bSeen = false; }
	const hata::CombatWorld& World = *Arena->World();
	for (const hata::Prop& P : World.Props())
	{
		if (P.def.kind == hata::PropKind::Keg)
		{
			if (P.circle >= 0)
			{
				const float* Floor = Floors.Find(P.id);
				Floor = Floor ? Floor : &Floors.Add(P.id, GroundAt(P.position));
				FollowFuse(P, HataUnits::ToWorld(P.position, *Floor + 72.0f), nullptr, DeltaSeconds);
			}
			continue;
		}
		const FHataFxWatch::FThingSeen* Seen = P.def.kind == hata::PropKind::Pot ? Watch.Thing(P.id) : nullptr;
		if (!Seen)
		{
			continue;
		}
		FPot* Pot = Pots.FindByPredicate([&](const FPot& One) { return One.Id == P.id; });
		if (!Pot)
		{
			const TObjectPtr<UStaticMesh>* Mesh = Library ? Library->Meshes.Find(FxFirePot) : nullptr;
			UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(this);
			Body->SetupAttachment(RootComponent);
			Body->SetMobility(EComponentMobility::Movable);
			Body->SetStaticMesh(Mesh ? Mesh->Get() : nullptr);
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Body->SetCanEverAffectNavigation(false);
			Body->SetRelativeScale3D(FVector(FxPotScale));
			Body->RegisterComponent();
			Pot = &Pots.AddDefaulted_GetRef();
			Pot->Id = P.id;
			Pot->Mesh = Body;
			Pot->FromZ = GroundAt(Seen->From) + 165.0f;        // it leaves a raised hand
			Pot->ToZ = GroundAt(P.def.at) + 7.0f;
		}
		Pot->bSeen = true;
		// Between two steps of the core it glides on by itself and is pulled towards the true place, like the arrows.
		const FVector Flat = HataUnits::ToWorld(P.velocity);
		const bool bFlies = Flat.SizeSquared() > 1.0, bRolls = bFlies && Seen->bKicked;
		const FVector True = HataUnits::ToWorld(P.position);
		Pot->At = Pot->bPlaced ? FMath::Lerp(Pot->At + Flat * DeltaSeconds, True, 0.35) : True;
		Pot->bPlaced = true;
		const double Way = FMath::Max(FVector::Dist2D(HataUnits::ToWorld(Seen->From), HataUnits::ToWorld(P.def.at)), 1.0);
		const float Share = bFlies ? FMath::Clamp(float(FVector::Dist2D(HataUnits::ToWorld(Seen->From), Pot->At) / Way), 0.0f, 1.0f) : 1.0f;
		const float Z = !bFlies || bRolls ? Pot->ToZ + (bRolls ? 9.0f * FMath::Abs(FMath::Sin(Share * 9.0f)) * (1.0f - Share) : 0.0f) : FMath::Lerp(Pot->FromZ, Pot->ToZ, Share * Share) + HataFx::Arc(Share, float(Way) / 100.0f) * 0.5f;
		Pot->Turn += bFlies ? DeltaSeconds * float(Flat.Size()) / 9.5f * (bRolls ? 1.0f : 0.35f) : 0.0f;
		const FVector At(Pot->At.X, Pot->At.Y, Z);
		// It turns over around the axis across its way; once it lies it keeps the last slope.
		const FVector Across = FVector::CrossProduct(FVector::UpVector, bFlies ? Flat.GetSafeNormal() : FVector::ForwardVector).GetSafeNormal();
		const FQuat Turned = bFlies ? FQuat(Across, Pot->Turn) : Pot->Mesh->GetComponentQuat();
		Pot->Mesh->SetWorldLocationAndRotation(At, Turned);
		FollowFuse(P, At + Turned.RotateVector(HataFx::FuseEnd * FxPotScale), Pot->Mesh, DeltaSeconds);
	}
	for (int32 i = Pots.Num() - 1; i >= 0; --i)
	{
		if (!Pots[i].bSeen)
		{
			Pots[i].Mesh->DestroyComponent();
			Pots.RemoveAt(i);
		}
	}
	for (int32 i = Fuses.Num() - 1; i >= 0; --i)
	{
		if (!Fuses[i].bSeen)
		{
			Audio->Stop(Fuses[i].Ticket, 15.0f);
			Fuses.RemoveAt(i);
		}
	}
}

void AHataFxDirector::FollowFuse(const hata::Prop& P, const FVector& End, USceneComponent* Body, float DeltaSeconds)
{
	FFuse* Fuse = Fuses.FindByPredicate([&](const FFuse& One) { return One.Id == P.id; });
	Fuse = Fuse ? Fuse : &Fuses.Add_GetRef({P.id});
	Fuse->bSeen = true;
	const TCHAR* const Kind = FxNameOf(P.def.kind);
	const float LeftMs = P.fuseEnds > 0 ? (P.fuseEnds - Arena->World()->Now()) * FxTickMs : 0.0f;
	const float WholeMs = Audio->Number("prop", "fuseMs", 1100.0f, P.def.kind == hata::PropKind::Keg ? "Keg" : "Pot");
	const FHataFxWatch::FThingSeen* Seen = Watch.Thing(P.id);
	const bool bLies = P.def.kind == hata::PropKind::Keg || (Seen && (Seen->bKicked || hata::Length(P.velocity) < 0.01f));
	if (!Fuse->Ticket && bLies && LeftMs > 80.0f && LeftMs <= WholeMs)
	{
		Fuse->Ticket = Audio->PlayAt(Audio->Entry("prop", Kind, "fuse"), End, WholeMs - LeftMs, 0.0f, Body);       // its last crackle is the blast
	}
	// It burns faster and brighter the less is left of it.
	const float Haste = 1.0f - FMath::Clamp(LeftMs / WholeMs, 0.0f, 1.0f);
	Glow(End, 34.0f + 40.0f * Haste, (1.8f + 2.2f * Haste) * (0.8f + 0.2f * FMath::Sin(Now * 53.0f)), HataPalette::Spark, FxEmberSeen * (1.2f + 0.8f * Haste));
	Fuse->Sparks += DeltaSeconds * (45.0f + 110.0f * Haste);
	const int32 Count = FMath::FloorToInt32(Fuse->Sparks);
	Fuse->Sparks -= Count;
	Sparks(End, FVector::UpVector * 0.7, FMath::Min(Count, 8), 190.0f, 4.5f, HataPalette::Spark);
	if (Random.GetFraction() < DeltaSeconds * 16.0f)
	{
		Powder(End, FVector::UpVector, 1, 17.0f, 60.0f, 0.8f, 0.28f, false, float(End.Z) - 60.0f);
	}
}

void AHataFxDirector::FollowBlazes(const std::vector<hata::Hazard>& Hazards)
{
	for (FBlaze& Blaze : Blazes) { Blaze.bSeen = false; }
	const auto Put = [this](const FBlaze& Blaze, float Strength)
	{
		for (int32 k = 0; k < FxFlamesOfBlaze; ++k)
		{
			FHataSheets::FNumbers N(InPlace, 0.0f);
			const float Out = FMath::Sqrt((k + 0.4f) / FxFlamesOfBlaze) * Blaze.Radius * 88.0f, Turn = 2.399963f * k + Blaze.Id;      // spread evenly, without a pattern
			const float Tall = 1.0f - 0.45f * Out / (Blaze.Radius * 88.0f), Odd = FMath::Frac(0.618f * k + 0.13f * Blaze.Id);
			N[0] = float(Blaze.At.X) + Out * FMath::Cos(Turn); N[1] = float(Blaze.At.Y) + Out * FMath::Sin(Turn); N[2] = float(Blaze.At.Z) - 4.0f;
			N[8] = (66.0f + 54.0f * FMath::Frac(Odd * 7.3f)) * (Blaze.Radius < 0.6f ? 0.6f : 1.0f); N[9] = (58.0f + 76.0f * Odd) * Tall * (Blaze.Radius < 0.6f ? 0.55f : 1.0f); N[15] = Strength; N[16] = Odd; N[17] = 1.0f;
			Sheets.Put(EHataSheet::Flame, FxFirstBlaze + Blaze.Place * FxFlamesOfBlaze + k, N);
		}
	};
	const FBlaze* Closest = nullptr;
	const FVector Me = Player() ? Feet(*Player()) : FVector::ZeroVector;
	for (const hata::Hazard& H : Hazards)
	{
		if (H.def.lane || H.age <= H.def.warn || H.def.active <= 1)
		{
			continue;
		}
		FBlaze* Blaze = Blazes.FindByPredicate([&](const FBlaze& One) { return One.Id == H.id; });
		if (!Blaze)
		{
			int32 Place = 0;
			while (Blazes.ContainsByPredicate([Place](const FBlaze& One) { return One.Place == Place; })) { ++Place; }
			if (Place >= FxMostBlazes)
			{
				continue;                                      // the embers on the ground are drawn all the same
			}
			Blaze = &Blazes.AddDefaulted_GetRef();
			Blaze->Id = H.id;
			Blaze->Place = Place;
			Blaze->At = HataUnits::ToWorld(H.def.from, GroundAt(H.def.from));
			Blaze->Radius = H.def.radius;
			Put(*Blaze, 1.0f);
		}
		Blaze->bSeen = true;
		if (Now >= Blaze->SmokeDue)
		{
			Blaze->SmokeDue = Now + 0.22f;
			const float Turn = Random.FRandRange(0.0f, 6.283f), Out = Random.FRandRange(0.0f, 0.7f) * Blaze->Radius * 100.0f;
			Powder(Blaze->At + FVector(Out * FMath::Cos(Turn), Out * FMath::Sin(Turn), 75.0), FVector::UpVector, 1, 80.0f, 90.0f, 2.6f, 0.32f, true, float(Blaze->At.Z), 62.0f);
			Sparks(Blaze->At + FVector(Out * FMath::Sin(Turn), Out * FMath::Cos(Turn), 40.0), FVector::UpVector, 2, 190.0f, 4.0f, HataPalette::Fire);
		}
	}
	for (int32 i = Blazes.Num() - 1; i >= 0; --i)
	{
		if (!Blazes[i].bSeen)
		{
			Put(Blazes[i], 0.0f);
			Blazes.RemoveAt(i);
		}
	}
	for (const FBlaze& Blaze : Blazes)
	{
		Closest = !Closest || FVector::DistSquared(Blaze.At, Me) < FVector::DistSquared(Closest->At, Me) ? &Blaze : Closest;
	}
	if (Closest && !BlazeLight)
	{
		BlazeLight = NewObject<UPointLightComponent>(this);
		BlazeLight->SetupAttachment(RootComponent);
		BlazeLight->SetMobility(EComponentMobility::Movable);
		BlazeLight->IntensityUnits = ELightUnits::Candelas;
		BlazeLight->SetLightColor(FLinearColor(1.0f, 0.50f, 0.20f));
		BlazeLight->SetAttenuationRadius(1200.0f);
		BlazeLight->SetCastShadows(false);
		BlazeLight->RegisterComponent();
	}
	if (BlazeLight)
	{
		BlazeLight->SetVisibility(Closest != nullptr);
		if (Closest)
		{
			BlazeLight->SetWorldLocation(Closest->At + FVector(0.0, 0.0, 70.0));
			BlazeLight->SetIntensity(95.0f * (1.0f + 0.07f * FMath::Sin(Now * 5.3f) + 0.05f * FMath::Sin(Now * 9.1f)));
		}
	}
}
