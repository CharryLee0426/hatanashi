// Chapter 4: banners that are driven in, struck, cut down, given up and pulled out again; the one of a field, and whose it is; the beat of a drum and the
// men who have it in their ears; men who sit, rise and change sides; Higaki's run from its first step to its last, and his circle; a cart that breaks; the
// boat. Nothing here gives light of its own but fire: it is earth, straw, cloth and dust, and the sun or a fire that falls on them.
#include "HataFxDirector.h"
#include "HataFighter.h"
#include "HataFxLibrary.h"
#include "HataFxPalette.h"
#include "HataFxSound.h"
#include "HataRoomActors.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"

namespace
{
	const TCHAR* const RedOwnStands = TEXT("/Game/Hata/Props/SM_SakichiBanner_A");
	const TCHAR* const RedOwnLies = TEXT("/Game/Hata/Props/SM_SakichiBannerDown_A");
	const TCHAR* const RedFieldStands = TEXT("/Game/Hata/Maps/Kit/Meshes/SM_RoomRedBanner_A");
	const TCHAR* const RedFieldLies = TEXT("/Game/Hata/Maps/Kit/Meshes/SM_RoomRedBannerDown_A");
	const TCHAR* const BlackFieldStands = TEXT("/Game/Hata/Props/SM_GenkeiBanner_A");
	const TCHAR* const BlackFieldLies = TEXT("/Game/Hata/Props/SM_GenkeiBannerDown_A");
	const TCHAR* const RedCartStands = TEXT("/Game/Hata/Maps/Kit/Meshes/SM_RoomRedCart_B");
	const TCHAR* const RedBale = TEXT("/Game/Hata/Maps/Kit/Meshes/SM_RiceBale_A");
	constexpr float RedMeets = 0.35f;                          // what is left of two circles that take each other's use away
	constexpr int32 RedPressed = 0, RedClock = 1, RedFurrow = 2;             // Kind in TRODDEN_LOOK of Tools/Editor/import_fx.py
	constexpr int32 RedOwnKey = 1 << 20, RedClockKey = 1, RedFurrowKey = 2;  // Key of FTrodden; that of an own banner is its number above the first
	constexpr float RedOwnLands = 0.47f, RedFieldLands = 0.88f;              // seconds until it lies there, as in BannerFall and PoleFall of Tools/Audio/recipes_ch4.py
	constexpr float RedOwnHigh = 270.0f, RedFieldHigh = 420.0f;              // centimetres
	constexpr float RedFallenReach = 3.0f;                                   // metres: kFallenReach in CombatBoons.cpp
	constexpr float RedSound = 34000.0f;                                     // centimetres a second
	constexpr hata::Tick RedStrokes[] = {20, 40};                            // of the three that call his men, as in DrumStrokes; the third is the beat itself
	constexpr float RedHatLeaves = 10.0f / hata::kTicksPerSecond;            // his hand lets go of it then, HatLeaves in HataFighterDress.cpp: the hat itself belongs to his body
	constexpr float RedShakes = 0.45f;                                        // seconds that straps and scabbards need to come to rest
	constexpr float RedCartFalls = 0.42f;                                     // seconds until the floor of a cart that stands on its side lies flat
	const FLinearColor RedShreds(0.24f, 0.012f, 0.008f), RedWater(0.20f, 0.22f, 0.22f), RedRice(0.62f, 0.54f, 0.36f),
		RedCloud(0.58f, 0.51f, 0.39f);                         // brighter than the earth it comes from, because a cloud gets only a third of the sunlight that falls on the ground

	const hata::MoveDef* RedMoveOf(const hata::Fighter& F) { return F.moveIndex >= 0 && F.moveIndex < int32(F.def.moves.size()) ? &F.def.moves[size_t(F.moveIndex)] : nullptr; }
	bool RedRunsNow(const hata::Fighter& F) { const hata::MoveDef* Move = RedMoveOf(F); return Move && Move->telegraph == hata::Telegraph::Charge && F.phase == hata::Phase::Active; }
	FVector RedToward(hata::Vec2 Way) { return HataUnits::ToWorld(Way).GetSafeNormal(); }
	FVector RedRound(float Turn) { return FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0); }
	bool RedIsField(const FHataFxNews& One) { return One.Prop.tag == "field_banner"; }
	UStaticMesh* RedMeshAt(const TCHAR* Path) { return FPackageName::DoesPackageExist(Path) ? LoadObject<UStaticMesh>(nullptr, *(FString(Path) + TEXT(".") + FPackageName::GetShortName(FString(Path)))) : nullptr; }
}

// ---- Building blocks ----

UStaticMeshComponent* AHataFxDirector::PutThing(const TCHAR* Path)
{
	UStaticMesh* Mesh = RedMeshAt(Path);
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Thing = NewObject<UStaticMeshComponent>(this);
	Thing->SetupAttachment(RootComponent);
	Thing->SetMobility(EComponentMobility::Movable);
	Thing->SetStaticMesh(Mesh);
	Thing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Thing->SetCanEverAffectNavigation(false);
	Thing->SetReceivesDecals(false);
	Thing->RegisterComponent();
	return Thing;
}

void AHataFxDirector::Trod(int32 Key, int32 Kind, const FVector& Foot, float Metres, float Progress, float Strength, float Fades)
{
	const TObjectPtr<UMaterialInterface>* Material = Library ? Library->Materials.Find(TEXT("M_FxTrodden")) : nullptr;
	if (!Material || Metres <= 0.0f)
	{
		return;
	}
	const float Reach = Metres * 100.0f + 45.0f;               // what is thrown out lies a little farther out
	FTrodden* Mark = Trodden.FindByPredicate([Key](const FTrodden& One) { return One.Key == Key; });
	Mark = Mark ? Mark : Trodden.FindByPredicate([](const FTrodden& One) { return One.Key == 0; });
	if (!Mark)
	{
		Mark = &Trodden.AddDefaulted_GetRef();
		Mark->Decal = NewObject<UDecalComponent>(this);
		Mark->Decal->SetupAttachment(RootComponent);
		Mark->Look = UMaterialInstanceDynamic::Create(*Material, this);
		Mark->Decal->SetDecalMaterial(Mark->Look);
		Mark->Decal->SortOrder = 2;                            // on burnt earth, below every warning
		Mark->Decal->SetFadeScreenSize(0.0f);
		Mark->Decal->RegisterComponent();
	}
	if (Mark->Key != Key)
	{
		Mark->Key = Key;
		Mark->Shown = 0.0f;
		Mark->Look->SetScalarParameterValue(TEXT("Seed"), float(Key % 7) * 1.37f);
		Mark->Look->SetVectorParameterValue(TEXT("Bed"), BedOf(Foot, 0.0f, Reach, Reach));     // it is trodden into the ground, and into nobody who stands on it
		for (int32 Row = 0; Row < 4; ++Row)
		{
			FLinearColor Four;
			for (int32 i = 0; i < 4; ++i)
			{
				Four.Component(i) = GrassAt(Foot + FVector((0.5 * i - 0.75) * Reach, (0.5 * Row - 0.75) * Reach, 0.0), Reach * 0.25f);
			}
			Mark->Look->SetVectorParameterValue(*FString::Printf(TEXT("Grass%d"), Row), Four);
		}
	}
	Mark->Decal->DecalSize = FVector(90.0, Reach, Reach);
	Mark->Decal->SetWorldLocationAndRotation(Foot, FRotator(-90.0, 0.0, 0.0));
	Mark->Decal->SetVisibility(true);
	Mark->Decal->MarkRenderStateDirty();
	Mark->Shown = Strength;
	Mark->Fades = Fades;
	Mark->bKept = true;
	for (const TPair<const TCHAR*, float>& Value : {TPair<const TCHAR*, float>(TEXT("Kind"), float(Kind)), {TEXT("Progress"), Progress}, {TEXT("Strength"), Strength}, {TEXT("Width"), Metres}})
	{
		Mark->Look->SetScalarParameterValue(Value.Key, Value.Value);
	}
}

// How much grass grows in each square metre of this room: 0 bare ground, 1 as much as stands on a dyke.
void AHataFxDirector::LookForGrass()
{
	Grass.Reset();
	Tufts.Reset();
	for (TActorIterator<AHataRoomScatter> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(*It);
		for (UInstancedStaticMeshComponent* Group : Groups)
		{
			const FString Name = Group->GetStaticMesh() && Group->IsVisible() ? Group->GetStaticMesh()->GetName() : FString();
			const float Share = Name.Contains(TEXT("GrassTuft")) ? 0.26f : Name.Contains(TEXT("Rice")) ? 0.30f : Name.Contains(TEXT("Susuki")) || Name.Contains(TEXT("Sasa")) || Name.Contains(TEXT("Reeds")) ? 0.70f : 0.0f;
			for (int32 i = 0; Share > 0.0f && i < Group->GetInstanceCount(); ++i)
			{
				FTransform Upright;
				Group->GetInstanceTransform(i, Upright, true);
				float& Here = Grass.FindOrAdd({FMath::FloorToInt32(Upright.GetLocation().X / 100.0), FMath::FloorToInt32(Upright.GetLocation().Y / 100.0)});
				Here = FMath::Min(Here + Share * float(Upright.GetScale3D().X), 1.0f);
				if (Share < 0.5f)                               // what is as high as a man keeps standing
				{
					Tufts.Add({Group, i, FVector2f(FVector2D(Upright.GetLocation()))});
				}
			}
		}
	}
}

float AHataFxDirector::GrassAt(const FVector& Middle, float Half) const
{
	float All = 0.0f;
	int32 Cells = 0;
	for (int32 X = FMath::FloorToInt32((Middle.X - Half) / 100.0); X <= FMath::FloorToInt32((Middle.X + Half) / 100.0); ++X)
	{
		for (int32 Y = FMath::FloorToInt32((Middle.Y - Half) / 100.0); Y <= FMath::FloorToInt32((Middle.Y + Half) / 100.0); ++Y)
		{
			All += Grass.FindRef({X, Y});
			++Cells;
		}
	}
	return Cells ? All / Cells : 0.0f;
}

void AHataFxDirector::BendGrass(int32 Banner, const FVector& Foot, float Metres)
{
	TMap<int32, int32> Known;
	for (int32 k = 0; k < Bent.Num(); ++k) { Known.Add(Bent[k].Tuft, k); }
	for (int32 i = 0; i < Tufts.Num(); ++i)
	{
		const float Out = FVector2f::Distance(Tufts[i].At, FVector2f(FVector2D(Foot)));
		UInstancedStaticMeshComponent* Group = Out < Metres * 100.0f + 8.0f ? Tufts[i].Group.Get() : nullptr;
		if (!Group)
		{
			continue;
		}
		const int32* Old = Known.Find(i);                      // it has not got up yet since the last time
		FBent& One = Old ? Bent[*Old] : Bent.AddDefaulted_GetRef();
		if (!Old) { Group->GetInstanceTransform(Tufts[i].Instance, One.Stands, true); }
		One.Tuft = i;
		One.Banner = Banner;
		One.From = Foot;
		One.Due = Now + 0.04f + 0.36f * Out / (Metres * 100.0f);
		One.bDown = true;
		One.bDone = false;
	}
}

void AHataFxDirector::FollowGrass()
{
	if (Bent.IsEmpty() || Now < BentDue)
	{
		return;
	}
	BentDue = Now + 0.1f;                                     // a whole group is looked through each time one of its tufts moves
	TArray<UInstancedStaticMeshComponent*, TInlineAllocator<8>> Moved;
	for (int32 k = Bent.Num() - 1; k >= 0; --k)
	{
		FBent& One = Bent[k];
		const FStandard* Holds = One.bDown ? StandardOf(One.Banner) : nullptr;
		if (One.bDown && (!Holds || Holds->Loose > 0.0f))
		{
			One.bDown = One.bDone = false;
			One.Due = Now + Random.FRandRange(0.15f, 1.5f);
		}
		UInstancedStaticMeshComponent* Group = Tufts[One.Tuft].Group.Get();
		if (!Group || One.bDone || Now < One.Due)
		{
			continue;
		}
		FTransform New = One.Stands;
		if (One.bDown)
		{
			// Combed away from the pole, and so low that whoever stands in it sees where it still stands.
			const FVector Way = (One.Stands.GetLocation() - One.From).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector), Axis = FVector::CrossProduct(FVector::UpVector, Way);
			New.SetRotation(FQuat(Axis, FMath::DegreesToRadians(Random.FRandRange(26.0f, 44.0f))) * One.Stands.GetRotation());
			New.SetScale3D(One.Stands.GetScale3D() * FVector(1.1, 1.1, Random.FRandRange(0.30f, 0.42f)));
		}
		Group->UpdateInstanceTransform(Tufts[One.Tuft].Instance, New, true, false, true);
		Moved.AddUnique(Group);
		One.bDone = true;
		if (!One.bDown) { Bent.RemoveAtSwap(k); }
	}
	for (UInstancedStaticMeshComponent* Group : Moved)
	{
		// The shadows of a room's grass are drawn once and kept, whatever moves. So once, when the last of its tufts lies or stands again, the group is given to the renderer
		// anew. Letting them follow it instead would have them drawn again in every frame of the next seconds.
		const bool bMore = Bent.ContainsByPredicate([&](const FBent& One) { return !One.bDone && Tufts[One.Tuft].Group == Group; });
		if (bMore) { Group->MarkRenderInstancesDirty(); } else { Group->MarkRenderStateDirty(); }
	}
}

// The height of the ground at each of these places, one look for each: a mound or a slope is not as high everywhere as where somebody stands on it.
void AHataFxDirector::PutOnGround(TArrayView<FVector> Places) const
{
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(HataFxPlaces), true);
	for (const auto& [Id, Body] : Arena.IsValid() ? Arena->AllBodies() : TMap<hata::FighterId, TWeakObjectPtr<AHataFighter>>())
	{
		Query.AddIgnoredActor(Body.Get());
	}
	for (FVector& Place : Places)
	{
		if (GetWorld()->LineTraceSingleByChannel(Hit, Place + FVector(0.0, 0.0, 200.0), Place - FVector(0.0, 0.0, 300.0), ECC_Pawn, Query))
		{
			Place.Z = Hit.ImpactPoint.Z;
		}
	}
}

void AHataFxDirector::RunsOut(const FVector& Foot, float Metres, float Strength, float Stalks, float Floor)
{
	const int32 Clouds = FMath::RoundToInt32(FMath::Lerp(20.0f, 48.0f, FMath::Clamp(Metres / 8.0f, 0.0f, 1.0f)));
	TArray<FVector, TInlineAllocator<48>> Ends;
	for (int32 i = 0; i < Clouds; ++i)
	{
		Ends.Add(FVector(Foot.X, Foot.Y, Floor) + RedRound(6.283f * (i + Random.GetFraction() * 0.7f) / Clouds) * (Metres * 85.0f));
	}
	PutOnGround(Ends);
	for (int32 i = 0; i < Clouds; ++i)
	{
		const FVector Way = (Ends[i] - Foot).GetSafeNormal2D();
		const float Falls = float(Ends[i].Z) + 1.0f - Floor;       // off the mound on which the banner stands, or up a slope
		FHataParticle P;
		// The air stops it, so it comes to rest just inside the edge: with this drag it goes as far as its speed divided by that.
		P.At = Foot + Way * Random.FRandRange(20.0f, 60.0f) + FVector(0.0, 0.0, 8.0);
		P.Drag = 2.6f;
		P.Velocity = Way * (Metres * 100.0f * P.Drag * Random.FRandRange(0.62f, 0.95f)) + FVector(0.0, 0.0, 16.0f + Falls * P.Drag);
		P.Life = Random.FRandRange(0.8f, 1.3f); P.Size0 = 46.0f; P.Size1 = Random.FRandRange(190.0f, 290.0f); P.Gravity = 14.0f; P.Spin = Random.FRandRange(-0.6f, 0.6f); P.Floor = FMath::Min(Floor, Floor + Falls);
		P.Colour = RedCloud * Random.FRandRange(0.75f, 1.0f); P.Strength = 0.24f * Strength;      // wide and thin, or they stay so many separate tufts
		Sheets.Add(EHataSheet::Puff, P, Now, Random);
		for (int32 k = 0; k < FMath::RoundToInt32((i % 2 ? 1 : 2) * Stalks); ++k)
		{
			const FVector Aside = RedRound(6.283f * Random.GetFraction());
			FHataParticle Stalk;
			Stalk.At = Foot + Aside * (Metres * 100.0f * Random.FRandRange(0.1f, 0.7f)) + FVector(0.0, 0.0, 3.0);
			Stalk.Velocity = Aside * Random.FRandRange(120.0f, 330.0f) + FVector(0.0, 0.0, Random.FRandRange(40.0f, 150.0f));
			Stalk.Size0 = Stalk.Size1 = Random.FRandRange(9.0f, 17.0f); Stalk.Life = Random.FRandRange(1.4f, 2.4f); Stalk.Gravity = 420.0f; Stalk.Drag = 3.0f;
			Stalk.Shape = 1.0f; Stalk.Spin = Random.FRandRange(-9.0f, 9.0f); Stalk.Floor = Floor; Stalk.Colour = HataPalette::Straw * Random.FRandRange(0.7f, 1.2f);
			Sheets.Add(EHataSheet::Debris, Stalk, Now, Random);
		}
	}
}

float AHataFxDirector::LitAt(const FVector& At) const
{
	if (SunWay.IsNearlyZero())
	{
		return 1.0f;
	}
	FCollisionQueryParams Query(SCENE_QUERY_STAT(HataFxShade), false);
	return GetWorld()->LineTraceTestByChannel(At + FVector(0.0, 0.0, 14.0) + SunWay * 12.0, At + SunWay * 2500.0, ECC_Pawn, Query) ? 0.42f : 1.0f;
}

// The light of a cloud is worked out for places half a metre apart. Beside somebody's feet, in his own shadow, a round one would be a white ball.
void AHataFxDirector::Low(const FVector& At, const FVector& Way, int32 Count, float Size, float Opacity, FLinearColor Colour, float Floor, float Delay, float Stay)
{
	const float Lit = LitAt(At);
	const float Turn = 6.283f * Random.GetFraction();
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Out = RedRound(Turn + 6.283f * (i + Random.FRandRange(-0.3f, 0.3f)) / FMath::Max(Count, 1));
		FHataParticle P;
		P.At = FVector(At.X, At.Y, FMath::Max(double(Floor), At.Z)) + Out * (Size * Random.FRandRange(0.1f, 0.4f)) + FVector(0.0, 0.0, 2.0);
		P.Velocity = (Out + Way * 1.2) * (Size * Random.FRandRange(0.8f, 1.7f)) + FVector(0.0, 0.0, Size * Random.FRandRange(0.05f, 0.25f));
		P.Life = Random.FRandRange(0.6f, 1.2f) * Stay; P.Size0 = Size * 0.6f; P.Size1 = Size * Random.FRandRange(1.7f, 2.7f); P.Drag = 3.0f; P.Gravity = 18.0f;
		P.Spin = Random.FRandRange(-0.5f, 0.5f); P.Shape = Random.FRandRange(0.8f, 1.5f); P.Floor = Floor; P.Delay = Delay + Random.FRandRange(0.0f, 0.05f);
		P.Colour = Colour * (Lit * Random.FRandRange(0.7f, 1.0f)); P.Strength = Opacity * Random.FRandRange(0.7f, 1.1f);
		Sheets.Add(EHataSheet::Puff, P, Now, Random);
	}
}

void AHataFxDirector::Strips(const FVector& At, const FVector& Way, int32 Count, float Size, FLinearColor Colour, float Floor)
{
	for (int32 i = 0; i < Count; ++i)
	{
		FHataParticle P;
		P.At = At + Random.GetUnitVector() * FVector(9.0, 9.0, 26.0);
		P.Velocity = Way * Random.FRandRange(50.0f, 170.0f) + Random.GetUnitVector() * 45.0 + FVector(0.0, 0.0, Random.FRandRange(-10.0f, 60.0f));
		P.Size0 = P.Size1 = Size * Random.FRandRange(0.55f, 1.3f); P.Life = Random.FRandRange(2.4f, 4.5f); P.Gravity = 260.0f; P.Drag = 3.2f; P.Shape = 7.0f;
		P.Spin = Random.FRandRange(1.5f, 5.0f) * (Random.GetFraction() < 0.5f ? -1.0f : 1.0f); P.Floor = Floor; P.Colour = Colour * Random.FRandRange(0.8f, 1.2f); P.Delay = Random.FRandRange(0.0f, 0.10f);
		Sheets.Add(EHataSheet::Debris, P, Now, Random);
	}
}

UStaticMeshComponent* AHataFxDirector::Throw(const TCHAR* Path, const FTransform& From, const FVector& Velocity, const FVector& Axis, float Spin, float Half)
{
	UStaticMeshComponent* Thing = PutThing(Path);
	if (Thing)
	{
		Thing->SetWorldTransform(From);
		FThrown& New = ThrownOff.AddDefaulted_GetRef();
		New.Mesh = Thing;
		New.Velocity = Velocity;
		New.Axis = Axis;
		New.Spin = Spin;
		New.Half = Half;
		New.Stood = From.GetRotation();
		New.From = Now;
	}
	return Thing;
}

// What flies off a cart comes down, rolls on a little and stays there. The cart itself falls over and lies under its dust when what is left of it can be seen.
void AHataFxDirector::FollowThrown(float DeltaSeconds)
{
	for (int32 i = ThrownOff.Num() - 1; i >= 0; --i)
	{
		FThrown& One = ThrownOff[i];
		if (!One.Mesh || One.bLies)
		{
			continue;
		}
		const float Age = Now - One.From;
		if (One.bWreck)
		{
			const float Falls = FMath::Square(FMath::Clamp(Age / RedCartFalls, 0.0f, 1.0f)), Sinks = FMath::Clamp((Age - RedCartFalls) / 0.16f, 0.0f, 1.0f);
			One.Mesh->SetWorldRotation(FQuat(One.Axis, FMath::DegreesToRadians(84.0f * Falls)) * One.Stood);
			One.Mesh->SetWorldLocation(FVector(One.Mesh->GetComponentLocation().X, One.Mesh->GetComponentLocation().Y, One.Ground - 62.0 * Sinks));
			if (Sinks >= 1.0f)
			{
				One.Mesh->DestroyComponent();
				ThrownOff.RemoveAt(i);
			}
			continue;
		}
		for (float Left = FMath::Min(DeltaSeconds, 0.1f); Left > 0.0f; Left -= 1.0f / 60.0f)
		{
			const float Step = FMath::Min(Left, 1.0f / 60.0f);
			One.Velocity.Z -= 980.0 * Step;
			FVector At = One.Mesh->GetComponentLocation() + One.Velocity * Step;
			FVector Under = At;
			PutOnGround(MakeArrayView(&Under, 1));
			const float Low = float(Under.Z) + One.Half;
			if (At.Z < Low && One.Velocity.Z < 0.0)
			{
				At.Z = Low;
				if (One.Velocity.Z < -140.0) { AHataFxDirector::Low(Under, One.Velocity.GetSafeNormal2D() * 0.6, 3, 40.0f, 0.24f, RedCloud, float(Under.Z) + 1.0f); }
				One.Velocity = FVector(One.Velocity.X * 0.55, One.Velocity.Y * 0.55, -One.Velocity.Z * 0.18);
				One.Spin *= 0.45f;
				One.bLies = One.Velocity.Size2D() < 28.0;
			}
			FQuat Turned = FQuat(One.Axis, FMath::DegreesToRadians(One.Spin * Step)) * One.Mesh->GetComponentQuat();
			if (One.Velocity.Z < 60.0 && At.Z < Low + 14.0)    // it comes to lie on its long side
			{
				const FVector Long = Turned.GetForwardVector();
				Turned = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Long, Long.GetSafeNormal2D()), FMath::Min(1.0f, 12.0f * Step)) * Turned;
			}
			One.Mesh->SetWorldLocationAndRotation(At, Turned);
			if (One.bLies) { break; }
		}
	}
}

FVector AHataFxDirector::BoneOf(const hata::Fighter& F, FName Bone, const FVector& Otherwise) const
{
	const AHataFighter* Body = Arena.IsValid() ? Arena->BodyOf(F.id) : nullptr;
	TInlineComponentArray<USkeletalMeshComponent*> Skins;
	if (Body)
	{
		Body->GetComponents(Skins);
	}
	for (const USkeletalMeshComponent* Skin : Skins)
	{
		if (Skin->GetSkeletalMeshAsset() && Skin->GetBoneIndex(Bone) != INDEX_NONE)
		{
			return Skin->GetSocketLocation(Bone);
		}
	}
	return Otherwise;
}

FVector AHataFxDirector::ShoulderOf(const hata::Fighter& F, bool bLeft) const
{
	const FVector Way = RedToward(F.facing), Side = FVector(Way.Y, -Way.X, 0.0) * (bLeft ? 19.0 : -19.0);
	return BoneOf(F, bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r"), Feet(F) + Side + FVector(0.0, 0.0, Height(F) * 0.74)) + FVector(0.0, 0.0, 7.0);
}

// ---- Banners ----

AHataFxDirector::FStandard* AHataFxDirector::StandardOf(int32 Id) { return Standards.FindByPredicate([Id](const FStandard& One) { return One.Id == Id && One.Fell < 0.0f; }); }

AHataFxDirector::FStandard& AHataFxDirector::Raise(int32 Id, hata::FighterId Bearer, const FVector& Foot, float Yaw)
{
	for (int32 i = Standards.Num() - 1; i >= 0; --i)           // it is the same cloth that lay there
	{
		if (Standards[i].Bearer == Bearer)
		{
			if (Standards[i].Mesh) { Standards[i].Mesh->DestroyComponent(); }
			Standards.RemoveAt(i);
		}
	}
	FStandard& New = Standards.AddDefaulted_GetRef();
	New.Id = Id;
	New.Bearer = Bearer;
	const hata::FieldState* Field = Bearer == hata::kNoFighter && Arena.IsValid() && Arena->World() ? Arena->World()->Field() : nullptr;
	const hata::Fighter* Lord = Field ? Arena->World()->Find(Field->lord) : nullptr;
	New.bBlack = Lord && Lord->def.id == "boss_genkei";
	New.Mesh = PutThing(New.bBlack ? BlackFieldStands : Bearer == hata::kNoFighter ? RedFieldStands : RedOwnStands);
	New.Foot = Foot;
	New.Yaw = New.Before = Yaw;
	New.Since = Now;
	DressCloth(New);
	New.FlapDue = Now + Random.FRandRange(0.9f, 2.4f);
	return New;
}

bool AHataFxDirector::AnnounceRed(const FHataFxNews& One, float Floor)
{
	const FVector Foot = HataUnits::ToWorld(One.At, Floor - 1.0f);
	if (One.Prop.kind == hata::PropKind::Cover && One.Prop.tag == "cart")
	{
		const FVector Middle = Foot + FVector(0.0, 0.0, 70.0);
		if (One.Kind == FHataFxNews::EKind::Broken)
		{
			Audio->PlayAt(Audio->Entry("prop", TEXT("cart"), "broken"), Middle);
			BreakCart(Foot, One.Prop.radius, Floor);
			return true;
		}
		if (One.Kind == FHataFxNews::EKind::Hit)
		{
			Audio->PlayAt(Audio->Entry("prop", TEXT("cart"), "hit"), Middle);
			Scraps(Middle, FVector::UpVector, 7, 2, 12.0f, HataPalette::Wood, Floor, 320.0f);
			Dust(Middle, FVector::ZeroVector, 3, 40.0f, 0.24f, HataPalette::Dust, Floor, 0.0f, 0.7f);
			return true;
		}
		return false;
	}
	if (One.Prop.kind != hata::PropKind::Banner || (One.Prop.tag != "banner" && !RedIsField(One)))
	{
		return false;
	}
	const bool bField = RedIsField(One);
	const hata::CombatWorld& World = *Arena->World();
	const auto Say = [&](const char* Field, float High, float GainDb = 0.0f) { Audio->PlayAt(bField ? Audio->Entry("field", FString(), Field) : Audio->Entry("prop", TEXT("Banner"), Field), Foot + FVector(0.0, 0.0, High), 0.0f, GainDb); };
	const auto Striker = [&]
	{
		hata::FighterId Who = hata::kNoFighter;
		for (const hata::WorldEvent& Event : Arena->FrameEvents()) { Who = Event.kind == hata::WorldEventKind::PropHit && Event.thing == One.Id ? Event.who : Who; }
		return Who;
	};
	FStandard* Banner = StandardOf(One.Id);
	switch (One.Kind)
	{
		case FHataFxNews::EKind::Planted:
		{
			const hata::Prop* Prop = World.FindProp(One.Id);
			const hata::Fighter* By = Prop ? World.Find(Prop->by) : nullptr;
			// As it was in his hand, and from there the wind takes it to where it hides nobody: FollowCloth.
			const float Yaw = By ? float(HataUnits::ToRotation(By->facing).Yaw) + 90.0f : 90.0f;
			FStandard& New = Raise(One.Id, By ? By->id : Player() ? Player()->id : hata::FighterId(0), Foot, Yaw);
			New.Before = Yaw - 48.0f;
			New.Metres = By ? By->def.banner.radius : 4.5f;
			New.Struck = Now;
			New.Degrees = 2.2f;
			New.Leans = By ? RedToward(By->facing) : FVector::ForwardVector;
			Say("planted", 60.0f);
			RunsOut(Foot, New.Metres, 1.0f, 1.0f, Floor);
			BendGrass(One.Id, Foot, New.Metres);
			Low(Foot, FVector::ZeroVector, 4, 40.0f, 0.3f, HataPalette::Soil, Floor, 0.0f, 0.9f);
			Scraps(Foot + FVector(0.0, 0.0, 5.0), FVector::UpVector, 9, 3, 3.6f, HataPalette::Mud * 1.5f, Floor, 230.0f);
			Shake(FVector::UpVector, 2.4f * NearPlayer(Foot), 0.25f * NearPlayer(Foot), 0.0f, 0.2f);
			Rumble(0.5f * NearPlayer(Foot), 0.2f, 0.12f);
			break;
		}
		case FHataFxNews::EKind::Hit:
			Say("hit", 110.0f);
			if (Banner) { BannerIsHit(*Banner, Striker(), Floor); }
			break;
		case FHataFxNews::EKind::Broken:
			if (bField)
			{
				break;                                         // FollowField tells of it
			}
			Say("broken", 110.0f);
			if (Banner)
			{
				BannerIsHit(*Banner, Striker(), Floor);
				const FVector Leans = Banner->Leans;
				Banner->Fell = Now;
				Banner->bBurnt = Now - BurntAt < 0.12f;
				Splinter(Foot + FVector(0.0, 0.0, 90.0), 7, 12.0f, Floor, 300.0f);
				Shake(Leans, 3.0f * NearPlayer(Foot), 0.4f * NearPlayer(Foot), 0.0f, 0.3f);
				Rumble(0.5f * NearPlayer(Foot), 0.3f, 0.2f);
				if (Banner->bBurnt)
				{
					Audio->PlayAt(Audio->Entry("prop", TEXT("Banner"), "fire"), Foot + FVector(0.0, 0.0, 60.0));
					// The cloth is alight as it goes down, and what flies off it goes out to where it hurts.
					for (int32 i = 0; i < 14; ++i)
					{
						const FVector Way = RedRound(6.283f * (i + Random.GetFraction() * 0.6f) / 14.0f);
						Sparks(Foot + Way * 30.0 + FVector(0.0, 0.0, 70.0), Way * 1.6 + FVector(0.0, 0.0, 0.25), 5, RedFallenReach * 260.0f, 6.0f, HataPalette::Fire, 1.7f);
						Scraps(Foot + Way * 25.0 + FVector(0.0, 0.0, 90.0), Way + FVector(0.0, 0.0, 0.3), 1, 0, 9.0f, HataPalette::Soot, Floor, RedFallenReach * 190.0f);
						Powder(Foot + Way * 60.0 + FVector(0.0, 0.0, 40.0), Way, 1, 70.0f, 330.0f, 1.3f, 0.3f, true, Floor);
					}
					Flash(Foot + FVector(0.0, 0.0, 95.0), 4, 40.0f, 135.0f, 0.24f, 0.85f, HataPalette::Fire);
					Burst(Foot + FVector(0.0, 0.0, 90.0), 1.0f, 0.45f, HataPalette::Fire);
				}
			}
			break;
		case FHataFxNews::EKind::Pulled:
			Say("pulled", 60.0f);
			Low(Foot, FVector::ZeroVector, 4, 40.0f, 0.3f, HataPalette::Soil, Floor, 0.0f, 0.9f);
			Scraps(Foot + FVector(0.0, 0.0, 6.0), FVector::UpVector * 1.6, 14, 3, 4.4f, HataPalette::Mud * 1.5f, Floor, 330.0f);
			Stain(Foot, 0.24f, HataPalette::Mud * 0.7f, 0.85f, 0.95f);
			Standards.RemoveAll([&](FStandard& S) { const bool bIt = &S == Banner; if (bIt && S.Mesh) { S.Mesh->DestroyComponent(); } return bIt; });
			break;
		case FHataFxNews::EKind::GivenUp:
			Say("given", 150.0f);
			if (Banner)
			{
				Banner->Loose = Now;
				Banner->FlapDue = Now + 0.6f;
				// The wind that lay on the grass is gone; what it held down blows away.
				RunsOut(Foot, Banner->Metres * 0.7f, 0.5f, 0.5f, Floor);
				for (UMaterialInstanceDynamic* Look : Banner->Looks)
				{
					Look->SetScalarParameterValue(TEXT("Sway"), 21.0f);      // M_HataFlag: he has cut the ties at its side, and it flies
				}
			}
			break;
		case FHataFxNews::EKind::Back:
			Say("flaps", 60.0f);
			if (Banner)
			{
				Banner->Fell = Now;                            // nobody holds it any longer
				Banner->bLeaves = true;
			}
			break;
		default:
			break;
	}
	return true;
}

void AHataFxDirector::BannerIsHit(FStandard& Banner, hata::FighterId By, float Floor)
{
	const bool bField = Banner.Bearer == hata::kNoFighter;
	const hata::Fighter* Who = Arena->World()->Find(By);
	const FVector From = Who ? Feet(*Who) : Player() ? Feet(*Player()) : Banner.Foot;
	Banner.Leans = (Banner.Foot - From).GetSafeNormal2D();
	Banner.Leans = Banner.Leans.IsNearlyZero() ? FVector::ForwardVector : Banner.Leans;
	Banner.Struck = Now;
	Banner.Degrees = bField ? 5.0f : 8.0f;
	const FVector At = Banner.Foot + FVector(0.0, 0.0, Random.FRandRange(95.0f, 125.0f)) - Banner.Leans * 4.0;
	Scraps(At, -Banner.Leans + FVector(0.0, 0.0, 0.3), bField ? 9 : 6, 2, bField ? 11.0f : 8.0f, HataPalette::Bamboo, Floor, 330.0f);
	// Threads and strips come off the cloth where it hangs, beside the pole and above everybody's head, and drift down.
	const FVector Cloth = FRotator(0.0, Banner.Yaw, 0.0).Vector();
	Strips(Banner.Foot + Cloth * (bField ? 45.0 : 32.0) + FVector(0.0, 0.0, bField ? 205.0 : 165.0), Banner.Leans, bField ? 3 : 2, bField ? 30.0f : 24.0f, Banner.bBlack ? HataPalette::Ink * 2.0f : bField ? RedShreds : HataPalette::Hemp * 1.6f, Floor);
	Low(Banner.Foot, FVector::ZeroVector, 3, 32.0f, 0.24f, HataPalette::Soil, Floor, 0.0f, 0.8f);      // it works itself loose
	const float Near = NearPlayer(Banner.Foot);
	Shake(Banner.Leans, 1.8f * Near, 0.25f * Near, 0.0f, 0.16f);
	Rumble(0.3f * Near, 0.3f * Near, 0.1f);
}

// 倒旗火, on each of those whom it has reached
void AHataFxDirector::BannerBurns(const FHataHit& Hit)
{
	BurntAt = Now;
	const FVector Foot(Hit.Where.X, Hit.Where.Y, Hit.Where.Z - 85.0);
	Flash(Foot + FVector(0.0, 0.0, 22.0), 4, 24.0f, 72.0f, 0.24f, 0.8f, HataPalette::Fire);
	Sparks(Foot, FVector::UpVector * 1.3, 12, 330.0f, 5.0f, HataPalette::Fire, 1.3f);
	Powder(Foot, FVector::UpVector, 2, 46.0f, 130.0f, 1.2f, 0.28f, true, float(Foot.Z) - 34.0f);
}

void AHataFxDirector::FollowField()
{
	const hata::CombatWorld& World = *Arena->World();
	const hata::FieldState* Field = World.Field();
	const FHataFxField::ENews News = FieldNews.Look(Field);
	const hata::EncounterDef* Goal = Arena->Goal();
	if (Goal && Goal->kind == hata::EncounterKind::Seize && (Arena->GoalState().running || Arena->GoalState().progress >= 1.0f))
	{
		for (const hata::PointDef& Point : World.Points())     // the pole of a camp belongs to the map; how far he has come with it is trodden into the ground in the same way
		{
			if (Point.id == "banner")
			{
				Trod(RedClockKey, RedClock, HataUnits::ToWorld(Point.at, GroundAt(Point.at)), Goal->radius, Arena->GoalState().progress, 1.0f, 1.2f);
				break;
			}
		}
	}
	if (!Field)
	{
		return;
	}
	const float Floor = GroundAt(Field->at) + 1.0f;
	const FVector Foot = HataUnits::ToWorld(Field->at, Floor - 1.0f), Top = Foot + FVector(0.0, 0.0, 170.0);
	const hata::Fighter* Lord = World.Find(Field->lord);
	const auto Say = [&](const char* Key, const FVector& At) { Audio->PlayAt(Audio->Entry("field", FString(), Key), At); };
	FStandard* Banner = Standards.FindByPredicate([](const FStandard& One) { return One.Bearer == hata::kNoFighter; });
	if (Field->prop != 0 && (!Banner || Banner->Id != Field->prop))
	{
		// It is read from its front, and that is turned to where he is. When Higaki puts it down, it stands there as it was in his hand.
		const FVector Reader = Player() ? (Feet(*Player()) - Foot).GetSafeNormal2D() : -FVector::ForwardVector;
		const FVector Front = News == FHataFxField::ENews::Planted && Lord ? RedToward(Lord->facing) : Reader;
		FStandard& New = Raise(Field->prop, hata::kNoFighter, Foot, float(Front.Rotation().Yaw) - 90.0f);
		New.Before = float(Reader.Rotation().Yaw) - 90.0f;
		New.Since = News == FHataFxField::ENews::Planted ? Now : Now - 10.0f;
		Banner = &New;
	}
	switch (News)
	{
		case FHataFxField::ENews::Planted:
			Say("planted", Foot + FVector(0.0, 0.0, 80.0));
			Banner->Struck = Now;
			Banner->Degrees = 2.6f;
			Banner->Leans = Lord ? RedToward(Lord->facing) : FVector::ForwardVector;
			RunsOut(Foot, FMath::Max(Field->circle, 3.0f), 1.25f, 0.8f, Floor);
			Scraps(Foot + FVector(0.0, 0.0, 8.0), FVector::UpVector * 1.3, 16, 3, 5.6f, HataPalette::Mud * 1.5f, Floor, 380.0f);
			Low(Foot, FVector::ZeroVector, 6, 66.0f, 0.34f, RedCloud, Floor);
			Shake(FVector::UpVector, 5.0f * NearPlayer(Foot), 0.7f * NearPlayer(Foot), 0.0f, 0.35f);
			Rumble(0.7f * NearPlayer(Foot), 0.3f, 0.22f);
			break;
		case FHataFxField::ENews::Lifted:
			Say("lifted", Foot + FVector(0.0, 0.0, 110.0));
			Scraps(Foot + FVector(0.0, 0.0, 8.0), FVector::UpVector * 1.7, 18, 3, 6.0f, HataPalette::Mud * 1.5f, Floor, 420.0f);
			Low(Foot, FVector::ZeroVector, 5, 52.0f, 0.30f, HataPalette::Soil, Floor);
			Stain(Foot, 0.4f, HataPalette::Mud * 0.7f, 0.85f, 0.95f);
			Standards.RemoveAll([](FStandard& One) { const bool bIt = One.Bearer == hata::kNoFighter; if (bIt && One.Mesh) { One.Mesh->DestroyComponent(); } return bIt; });
			Banner = nullptr;
			break;
		case FHataFxField::ENews::Fallen:
			Say("fallen", Top);
			if (Banner && Banner->Fell < 0.0f)
			{
				hata::FighterId By = hata::kNoFighter;
				for (const hata::WorldEvent& Event : Arena->FrameEvents()) { By = Event.kind == hata::WorldEventKind::FieldFallen ? Event.who : By; }
				BannerIsHit(*Banner, By, Floor);
				Banner->Fell = Now;
				Splinter(Foot + FVector(0.0, 0.0, 60.0), 14, 20.0f, Floor, 420.0f);
				Shake(Banner->Leans, 5.0f * NearPlayer(Foot, 20.0f), 0.8f * NearPlayer(Foot, 20.0f), -1.0f, 0.5f);
				Rumble(0.8f * NearPlayer(Foot, 20.0f), 0.4f, 0.35f);
			}
			// And then he calls them, one after the other, by their names. None of them moves. The last boss calls nobody any more.
			if (Lord && Lord->def.id == "boss_genkei") { break; }
			Afterwards(Audio->Number("field", "namesTicks", 66.0f) / hata::kTicksPerSecond, [this, Id = Field->lord]
			{
				const hata::Fighter* He = Arena.IsValid() && Arena->World() ? Arena->World()->Find(Id) : nullptr;
				const AHataFighter* Body = He && hata::InFight(*He) ? Arena->BodyOf(Id) : nullptr;
				if (Body) { Audio->PlayAt(Audio->Entry("field", FString(), "names"), Chest(*He) + FVector(0.0, 0.0, 35.0), 0.0f, 0.0f, Body->GetRootComponent()); }
			});
			break;
		case FHataFxField::ENews::Taken:
			Say("taken", Top);
			if (Banner)
			{
				Banner->Struck = Now;
				Banner->Degrees = 3.0f;
				Low(Foot, FVector::ZeroVector, 5, 50.0f, 0.24f, HataPalette::Soil, Floor);
			}
			break;
		case FHataFxField::ENews::None:
			break;
	}
	if (Field->prop == 0 || !Banner)
	{
		return;
	}
	if (Field->owner == hata::FieldOwner::Player || Field->open)
	{
		// Once he has gone all the way round it, his steps stay there: the pole is his, and whoever comes late sees it.
		Trod(RedClockKey, RedClock, Foot, Field->def.radius, Field->owner == hata::FieldOwner::Player ? 1.0f : float(Field->progress) / FMath::Max(Field->def.ticks, 1), 1.0f, 1.2f);
	}
	if (Field->owner == hata::FieldOwner::Enemy && Field->circle > 0.0f)
	{
		// The dust runs out and has drawn it when it settles. As long as his own banner stands in it neither is good for anything, and both circles say so.
		Trod(RedFurrowKey, RedFurrow, Foot, Field->circle, 1.0f, FMath::Clamp((Now - Banner->Since - 0.12f) / 0.3f, 0.0f, 1.0f) * (World.BannersMeet() ? RedMeets : 1.0f), 3.2f);
	}
}

void AHataFxDirector::FollowStandards(float DeltaSeconds)
{
	const hata::CombatWorld& World = *Arena->World();
	for (int32 i = Standards.Num() - 1; i >= 0; --i)
	{
		FStandard& One = Standards[i];
		const bool bField = One.Bearer == hata::kNoFighter;
		const float Floor = float(One.Foot.Z) + 1.0f, High = bField ? RedFieldHigh : RedOwnHigh, Lands = bField ? RedFieldLands : RedOwnLands;
		const hata::Fighter* Bearer = World.Find(One.Bearer);
		if (One.Fell >= 0.0f && !One.bLies && Now - One.Fell >= Lands)
		{
			// The pole has reached the ground. What stood is taken away, and what lies there is another thing: the stump, the rest and the cloth over it.
			One.bLies = true;
			if (One.Mesh) { One.Mesh->DestroyComponent(); }
			One.Mesh = PutThing(One.bBlack ? BlackFieldLies : bField ? RedFieldLies : RedOwnLies);
			// It lies as the ground under it does, all in all: that of the field stands on a mound, and reaches far beyond it.
			FVector Under[6];
			for (int32 k = 0; k < 6; ++k) { Under[k] = One.Foot + One.Leans * (High * (k + 1) / 6.0f); }
			PutOnGround(Under);
			double Rise = 0.0, Run = 0.0;
			for (const FVector& At : Under) { Rise += FVector::Dist2D(At, One.Foot) * (At.Z - One.Foot.Z); Run += FVector::DistSquared2D(At, One.Foot); }
			const double Rises = FMath::Clamp(Rise / Run, -0.45, 0.45);
			if (One.Mesh)
			{
				One.Mesh->SetWorldLocationAndRotation(One.Foot, FRotator(FMath::RadiansToDegrees(FMath::Atan(Rises)), One.Leans.Rotation().Yaw, 0.0));
				if (UMaterialInstanceDynamic* Look = One.bBurnt ? One.Mesh->CreateDynamicMaterialInstance(0) : nullptr)
				{
					Look->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.16f, 0.14f, 0.13f));
				}
			}
			if (One.bBurnt)
			{
				FStaged Fire;                                  // it burns on where it lies, low and not for long, and that hurts nobody any more
				Fire.Born = World.Now();
				Fire.Ground.id = NextStaged--;
				Fire.Ground.def.from = Fire.Ground.def.to = HataUnits::ToCore(One.Foot + One.Leans * 175.0);
				Fire.Ground.def.radius = 0.45f;
				Fire.Ground.def.active = 130;
				Staged.Add(Fire);
				Crackle(One.Foot + One.Leans * 175.0, 2.2f);
			}
			const FVector Side(-One.Leans.Y, One.Leans.X, 0.0);
			for (int32 k = 1; k <= (bField ? 7 : 4); ++k)
			{
				const float Out = High * k / (bField ? 7.5f : 4.4f);
				const FVector At = One.Foot + One.Leans * Out + FVector(0.0, 0.0, Rises * Out);
				Low(At, Side * (k % 2 ? 0.7 : -0.7), bField ? 3 : 2, bField ? 60.0f : 42.0f, 0.34f, RedCloud * 0.9f, float(At.Z) + 1.0f);
				Scraps(At + FVector(0.0, 0.0, 5.0), Side * (k % 2 ? 1.0 : -1.0), 3, k % 2 ? 1 : 3, k % 2 ? 13.0f : 3.4f, k % 2 ? HataPalette::Straw : HataPalette::Mud * 1.5f, float(At.Z) + 1.0f, 210.0f);
			}
			Shake(FVector::UpVector, (bField ? 5.0f : 2.0f) * NearPlayer(One.Foot), 0.4f * NearPlayer(One.Foot), 0.0f, 0.25f);
			Rumble((bField ? 0.7f : 0.3f) * NearPlayer(One.Foot), 0.2f, 0.16f);
		}
		if (One.bLies)
		{
			// His own lies there until he may plant it again: then he has taken it up, and that happens where nobody looks or right beside him.
			const bool bMayGo = !bField && (One.bLeaves || !Bearer || Bearer->plant.wait == 0) && Now - One.Fell > Lands + 0.9f;
			if (bMayGo && (!One.Mesh || !One.Mesh->WasRecentlyRendered(0.2f) || (Bearer && FVector::Dist2D(Feet(*Bearer), One.Foot) < 230.0) || Now - One.Fell > 9.0f))
			{
				Low(One.Foot + One.Leans * 120.0, FVector::ZeroVector, 3, 42.0f, 0.2f, HataPalette::Soil, Floor);
				if (One.Mesh) { One.Mesh->DestroyComponent(); }
				Standards.RemoveAt(i);
			}
			continue;
		}
		if (One.Fell < 0.0f) { FollowCloth(One, DeltaSeconds); }
		const float Age = Now - One.Since;
		float Degrees = HataFx::Quiver(Now - One.Struck, One.Degrees);
		Degrees = One.Fell >= 0.0f ? HataFx::Topples(Now - One.Fell, Lands) : One.Loose > 0.0f ? Degrees + 8.0f * FMath::Clamp((Now - One.Loose) / 0.5f, 0.0f, 1.0f) : Degrees;
		if (One.Mesh)
		{
			const FVector Axis = FVector::CrossProduct(FVector::UpVector, One.Leans).GetSafeNormal();
			const float Sinks = 16.0f * FMath::Square(1.0f - FMath::Clamp(Age / 0.07f, 0.0f, 1.0f));      // the last hand's breadth is seen
			One.Mesh->SetWorldLocationAndRotation(One.Foot + FVector(0.0, 0.0, Sinks), FQuat(Axis, FMath::DegreesToRadians(Degrees)) * FQuat(FRotator(0.0, One.Yaw, 0.0)));
		}
		if (One.Fell >= 0.0f)
		{
			continue;
		}
		const bool bLoose = One.Loose > 0.0f;
		if (!bField && !bLoose)
		{
			// Pressed down wherever it stands, and lower while it helps him. The edge is as plain from outside: that is from where he looks for it.
			One.Pressed = FMath::FInterpConstantTo(One.Pressed, World.InBanner(One.Bearer) ? 1.0f : 0.0f, DeltaSeconds, 3.5f);
			Trod(RedOwnKey + One.Id, RedPressed, One.Foot, One.Metres, One.Pressed, FMath::Clamp((Age - 0.05f) / 0.35f, 0.0f, 1.0f) * (World.BannersMeet() ? RedMeets : 1.0f), 1.1f);
		}
		if (Now >= One.FlapDue)
		{
			One.FlapDue = Now + (bLoose ? Random.FRandRange(0.7f, 1.3f) : Random.FRandRange(2.2f, 4.6f));
			Audio->PlayAt(Audio->Entry("prop", TEXT("Banner"), "flaps"), One.Foot + FVector(0.0, 0.0, High * 0.75f), 0.0f, bLoose ? 1.5f : -3.0f);
		}
	}
	for (FTrodden& Mark : Trodden)
	{
		if (!Mark.bKept && Mark.Key != 0)
		{
			Mark.Shown -= DeltaSeconds * Mark.Fades;            // the grass gets up again
			Mark.Look->SetScalarParameterValue(TEXT("Strength"), FMath::Max(Mark.Shown, 0.0f));
			if (Mark.Shown <= 0.0f)
			{
				Mark.Decal->SetVisibility(false);
				Mark.Key = 0;
			}
		}
		Mark.bKept = false;
	}
}

// ---- The drum ----

FVector AHataFxDirector::DrumOf(const hata::Fighter& F) const
{
	const AHataFighter* Body = Arena.IsValid() ? Arena->BodyOf(F.id) : nullptr;
	TInlineComponentArray<UStaticMeshComponent*> Pieces;
	if (Body)
	{
		Body->GetComponents(Pieces);
	}
	for (const UStaticMeshComponent* Piece : Pieces)
	{
		if (Piece->IsVisible() && Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetName().Contains(TEXT("JinDaiko")))
		{
			return Piece->Bounds.Origin + RedToward(F.facing) * 12.0;
		}
	}
	return Feet(F) + FVector(0.0, 0.0, Height(F) * 0.58) + RedToward(F.facing) * 46.0;
}

// The ground jumps as the beat goes over it: grains and a little dust, as high as a hand at his feet and hardly a finger at the edge. Whoever hears it jumps too.
void AHataFxDirector::Beaten(const hata::Fighter& F)
{
	const hata::CombatWorld& World = *Arena->World();
	const FVector Foot = Feet(F), Skin = DrumOf(F);
	const float Floor = float(Foot.Z) + 1.0f;
	const hata::MoveDef* Move = RedMoveOf(F);
	FBeat* Drum = Beats.FindByPredicate([&](const FBeat& One) { return One.Drummer == F.id; });
	Drum = Drum ? Drum : &Beats.AddDefaulted_GetRef();
	Drum->Drummer = F.id;
	Drum->At = F.position;
	Drum->Fell = World.Now();
	Drum->Metres = Move && Move->range > 4.0f ? Move->range : 14.0f;
	const UGameInstance* Game = GetGameInstance();
	const UHataSession* Session = Game ? Game->GetSubsystem<UHataSession>() : nullptr;
	const hata::EnemyDef* Known = Session ? Session->FindEnemy(F.def.id) : nullptr;
	const hata::Tuning Tuning = Known ? Known->tuning : hata::Tuning();
	const hata::Tick Every = FMath::Max(FMath::RoundToInt32(hata::Tuned(Tuning, "beat_every", 120.0f)), 1);
	int32& Fallen = DrumBeats.FindOrAdd(F.id);
	Fallen = Move && Move->id == "move_drummer_signal" ? 0 : Fallen + 1;
	Drum->Until = World.Now() + HataFx::DrumLasts(F.def, Fallen, Every, FMath::Max(FMath::RoundToInt32(hata::Tuned(Tuning, "signal_after", 3.0f)), 1));      // the next one renews it
	Drum->Since = Now;
	Drum->Period = Every * 0.5f / hata::kTicksPerSecond;
	Drum->Steps = 0;
	OffSkin(Skin, RedToward(F.facing), Floor, 1.0f);
	// Two thirds of it where he looks, the rest over the whole of it: a spiral each, so that it is even and never the same twice.
	const APlayerController* Eyes = Controller();
	const FVector Before = Player() ? Feet(*Player()) + (Eyes && Eyes->PlayerCameraManager ? Eyes->PlayerCameraManager->GetCameraRotation().Vector().GetSafeNormal2D() * 260.0 : FVector::ZeroVector) : Foot;
	constexpr int32 Heaps = 108, Near = 72;
	TArray<FVector, TInlineAllocator<Heaps>> Places;
	for (int32 i = 0; i < Heaps; ++i)
	{
		const bool bNear = i < Near;
		const float Share = FMath::Sqrt(((bNear ? i : i - Near) + Random.GetFraction()) / (bNear ? Near : Heaps - Near));
		const FVector Out = RedRound(2.39996f * i + Random.FRandRange(-0.25f, 0.25f)) * (100.0f * (bNear ? 0.4f + Share * 6.0f : 0.8f + Share * (Drum->Metres - 0.8f)));
		Places.Add((bNear ? Before : Foot) + Out);
	}
	PutOnGround(Places);
	for (int32 i = 0; i < Heaps; ++i)
	{
		const bool bNear = i < Near;
		const FVector& At = Places[i];
		const float Low = float(At.Z) + 1.0f;
		const float Metres = float(FVector::Dist2D(At, Foot)) / 100.0f, Hop = FMath::Lerp(1.0f, 0.55f, Metres / Drum->Metres);
		if (Metres > Drum->Metres)
		{
			continue;                                          // to there and no farther
		}
		FHataParticle P;
		P.At = FVector(At.X, At.Y, Low + 0.5f);
		P.Velocity = (At - Foot).GetSafeNormal2D() * 14.0 + FVector(0.0, 0.0, 170.0f * Hop * Random.FRandRange(0.8f, 1.2f));
		P.Life = Random.FRandRange(0.55f, 0.8f); P.Size0 = 17.0f; P.Size1 = 30.0f; P.Gravity = 980.0f; P.Drag = 0.4f; P.Shape = 6.0f; P.Floor = Low; P.Delay = Metres * 100.0f / RedSound;
		P.Colour = HataPalette::Soil * Random.FRandRange(0.3f, 0.8f);
		Sheets.Add(EHataSheet::Debris, P, Now, Random);
		if (bNear ? i % 3 != 0 : i % 2 == 0)                    // thin and wide, so that they run into each other: a haze that stands up from the ground, and no row of tufts
		{
			FHataParticle Cloud;
			Cloud.At = P.At; Cloud.Velocity = FVector(0.0, 0.0, 45.0f * Hop); Cloud.Life = Random.FRandRange(0.55f, 0.9f); Cloud.Size0 = 80.0f; Cloud.Size1 = Random.FRandRange(190.0f, 270.0f); Cloud.Drag = 3.5f; Cloud.Gravity = 70.0f;
			Cloud.Spin = Random.FRandRange(-0.5f, 0.5f); Cloud.Floor = Low; Cloud.Delay = P.Delay; Cloud.Colour = RedCloud * Random.FRandRange(0.7f, 0.95f); Cloud.Strength = 0.17f * Hop;
			Sheets.Add(EHataSheet::Puff, Cloud, Now, Random);
		}
	}
	TArray<const hata::Fighter*> Men;
	for (const hata::Fighter& Man : World.Fighters())
	{
		if (HataFx::HearsDrum(Man, F, Drum->At, Drum->Metres)) { Men.Add(&Man); }
	}
	const FVector Mine = Player() ? Feet(*Player()) : Foot;
	Men.StableSort([&](const hata::Fighter& A, const hata::Fighter& B) { return FVector::DistSquared(Feet(A), Mine) < FVector::DistSquared(Feet(B), Mine); });
	const int32 Most = int32(Audio->Number("drum", "most", 3.0f));
	for (int32 i = 0; i < Men.Num(); ++i)
	{
		Jolt(*Men[i], i < Most, 13.0f);
		Stamps(*Men[i], true, 1.0f);
	}
	Shake(FVector::UpVector, 1.6f * NearPlayer(Foot), 0.0f, 0.0f, 0.12f);
	Rumble(0.25f * NearPlayer(Foot), 0.0f, 0.08f);
}

// What lies on the skin of a drum jumps off it: grains, and a breath so thin that nobody takes it for something he holds.
void AHataFxDirector::OffSkin(const FVector& Skin, const FVector& Way, float Floor, float Strength)
{
	Scraps(Skin, Way * 0.6 + FVector(0.0, 0.0, 1.0), FMath::RoundToInt32(9.0f * Strength), 6, 7.0f, HataPalette::Soil * 0.8f, Floor, 150.0f * Strength);
	FHataParticle P;
	P.At = Skin; P.Velocity = Way * 60.0 + FVector(0.0, 0.0, 26.0); P.Life = 0.5f; P.Size0 = 12.0f; P.Size1 = 46.0f; P.Drag = 3.0f; P.Shape = 1.2f; P.Floor = Floor;
	P.Colour = RedCloud * (0.6f * LitAt(Skin)); P.Strength = 0.14f * Strength;
	Sheets.Add(EHataSheet::Puff, P, Now, Random);
}

void AHataFxDirector::Stamps(const hata::Fighter& Man, bool bLeft, float Strength)
{
	const FVector Foot = Feet(Man), Way = RedToward(Man.facing), Side(-Way.Y, Way.X, 0.0);
	const FVector At = Foot + Side * (bLeft ? -17.0 : 17.0) + Way * 8.0;
	Low(At, FVector::ZeroVector, Strength > 0.8f ? 4 : 2, 30.0f + 8.0f * Strength, 0.30f * Strength, RedCloud * 0.9f, float(Foot.Z) + 1.0f, 0.0f, 0.8f);
	Scraps(At + FVector(0.0, 0.0, 3.0), FVector::UpVector, Strength > 0.8f ? 3 : 1, 3, 3.0f, HataPalette::Mud * 1.6f, float(Foot.Z) + 1.0f, 190.0f * Strength);
}

void AHataFxDirector::Jolt(const hata::Fighter& Man, bool bHeard, float Degrees)
{
	const FVector Foot = Feet(Man);
	for (const bool bLeft : {true, false})                       // what lay on his shoulders is thrown off them: grains, for a cloud beside his head would look like something he wears
	{
		const FVector Shoulder = ShoulderOf(Man, bLeft);
		FHataParticle P;
		P.At = Shoulder; P.Velocity = (Shoulder - Foot).GetSafeNormal2D() * Random.FRandRange(30.0f, 70.0f) + FVector(0.0, 0.0, Random.FRandRange(9.0f, 13.5f) * Degrees);
		P.Life = 0.9f; P.Size0 = 9.0f; P.Size1 = 18.0f; P.Gravity = 980.0f; P.Drag = 0.8f; P.Shape = 6.0f; P.Floor = float(Foot.Z) + 1.0f; P.Colour = HataPalette::Soil * 0.7f;
		Sheets.Add(EHataSheet::Debris, P, Now, Random);
	}
	// What he wears and does not hold jumps on him: the hat, the scabbard, what hangs on his back.
	const AHataFighter* Body = Arena->BodyOf(Man.id);
	TInlineComponentArray<UStaticMeshComponent*> Pieces;
	if (Body)
	{
		Body->GetComponents(Pieces);
	}
	for (UStaticMeshComponent* Piece : Pieces)
	{
		const FString Socket = Piece->GetAttachSocketName().ToString();
		if (Piece->IsVisible() && Piece->GetStaticMesh() && Socket != TEXT("None") && !Socket.StartsWith(TEXT("hand_")))
		{
			if (FShaken* Old = Shaken.FindByPredicate([Piece](const FShaken& One) { return One.Piece == Piece; }))
			{
				Old->From = Now;
				Old->Degrees = Degrees;
				continue;
			}
			FShaken& New = Shaken.AddDefaulted_GetRef();
			New.Degrees = Degrees;
			New.Piece = Piece;
			New.Rests = New.Put = Piece->GetRelativeRotation();
			New.From = Now;
			New.Odd = Random.FRandRange(0.8f, 1.2f);
		}
	}
	if (bHeard)
	{
		Audio->PlayAt(Audio->Entry("drum", FString(), "gear"), Chest(Man));
	}
}

// Whoever else turns such a piece in the meantime has the last word.
void AHataFxDirector::FollowShaken()
{
	for (int32 i = Shaken.Num() - 1; i >= 0; --i)
	{
		FShaken& One = Shaken[i];
		UStaticMeshComponent* Piece = One.Piece.Get();
		const float Age = Now - One.From;
		if (Piece && Piece->GetRelativeRotation().Equals(One.Put, 0.05))
		{
			const float Degrees = Age < RedShakes ? One.Degrees * FMath::Square(1.0f - Age / RedShakes) * FMath::Sin(Age * 46.0f * One.Odd) : 0.0f;
			Piece->SetRelativeRotation(One.Rests + FRotator(Degrees, 0.0, Degrees * 0.6));
			One.Put = Piece->GetRelativeRotation();
			if (Age < RedShakes) { continue; }
		}
		Shaken.RemoveAt(i);
	}
}

// As long as it is in their ears nothing on them comes to rest: grains trickle off their shoulders.
void AHataFxDirector::FollowDrums(float DeltaSeconds)
{
	const hata::CombatWorld& World = *Arena->World();
	Beats.RemoveAll([&](const FBeat& One) { const hata::Fighter* F = World.Find(One.Drummer); return !F || !hata::InFight(*F) || World.Now() >= One.Until; });
	for (FBeat& Drum : Beats)
	{
		const hata::Fighter& Drummer = *World.Find(Drum.Drummer);
		const FTrack* Track = Tracks.Find(Drum.Drummer);
		if (Track && Track->State == TEXT("drum_signal"))
		{
			for (const hata::Tick Stroke : RedStrokes)          // the first two of the three, on his drum alone
			{
				const hata::Tick Since = World.Now() - Track->StateAt;
				if (Since >= Stroke && Drum.Fell < Track->StateAt + Stroke)
				{
					Drum.Fell = World.Now();
					OffSkin(DrumOf(Drummer), RedToward(Drummer.facing), float(Feet(Drummer).Z) + 1.0f, 0.7f);
				}
			}
		}
		if (Now < Drum.Trickle)
		{
			continue;
		}
		Drum.Trickle = Now + 0.28f;
		for (const hata::Fighter& Man : World.Fighters())
		{
			if (!HataFx::HearsDrum(Man, Drummer, Drum.At, Drum.Metres))
			{
				continue;
			}
			const FVector Foot = Feet(Man), Shoulder = ShoulderOf(Man, Random.GetFraction() < 0.5f);
			FHataParticle P;
			P.At = Shoulder; P.Velocity = (Shoulder - Foot).GetSafeNormal2D() * 22.0 + FVector(0.0, 0.0, 30.0); P.Life = 0.8f; P.Size0 = 6.0f; P.Size1 = 13.0f; P.Gravity = 700.0f; P.Drag = 1.2f; P.Shape = 6.0f;
			P.Colour = HataPalette::Soil * 0.6f; P.Floor = float(Foot.Z) + 1.0f;
			Sheets.Add(EHataSheet::Debris, P, Now, Random);
		}
	}
}

// The rules let him strike twice as often and take no notice of a cut, and at five metres nobody sees dust on a shoulder. What is seen from there, and at night, is how a
// man stands: whoever has the drum in his ears goes from one foot to the other with it, all of them together, and stamps when it falls. Who does not hear it stands still.
void AHataFxDirector::SwayMen(float DeltaSeconds)
{
	const hata::CombatWorld& World = *Arena->World();
	for (TPair<hata::FighterId, FSway>& One : Sways) { One.Value.bHears = false; }
	for (FBeat& Drum : Beats)
	{
		const hata::Fighter* Drummer = World.Find(Drum.Drummer);
		const float Age = Now - Drum.Since;
		const int32 Steps = FMath::FloorToInt32(Age / (0.5f * Drum.Period));
		const bool bLands = Steps > Drum.Steps;                 // on the beat itself Beaten has let them stamp
		Drum.Steps = Steps;
		const float Turn = FMath::Cos(6.28318f * Age / Drum.Period), Goes = FMath::Sign(Turn) * FMath::Pow(FMath::Abs(Turn), 0.65f) * (4.6f + 4.4f * FMath::Exp(-2.6f * Age));      // he rests on a foot and does not float over the middle
		for (const hata::Fighter& Man : World.Fighters())
		{
			if (!Drummer || !HataFx::HearsDrum(Man, *Drummer, Drum.At, Drum.Metres) || Man.def.id.rfind("boss_", 0) == 0)
			{
				continue;
			}
			FSway& One = Sways.FindOrAdd(Man.id);
			// A blow that comes has to be read as ever, and whoever is stopped or thrown moves as that says.
			const float Free = Man.phase == hata::Phase::Idle ? 1.0f : Man.phase == hata::Phase::Recovery ? 0.45f : Man.phase == hata::Phase::Startup || Man.phase == hata::Phase::Active ? 0.2f : 0.0f;
			One.bHears = true;
			One.Degrees = FMath::FInterpTo(One.Degrees, Goes * Free, DeltaSeconds, 15.0f);
			if (bLands && Free >= 1.0f && FVector::Dist2D(Feet(Man), Player() ? Feet(*Player()) : Feet(Man)) < 1600.0)
			{
				Stamps(Man, Steps % 2 == 0, 0.5f);
				Jolt(Man, false, 6.0f);
			}
		}
	}
	for (auto It = Sways.CreateIterator(); It; ++It)
	{
		FSway& One = It->Value;
		const hata::Fighter* Man = World.Find(It->Key);
		AHataFighter* Body = Man ? Arena->BodyOf(It->Key) : nullptr;
		One.Share = FMath::FInterpConstantTo(One.Share, One.bHears ? 1.0f : 0.0f, DeltaSeconds, One.bHears ? 5.0f : 2.5f);
		USkeletalMeshComponent* Skin = nullptr;
		TInlineComponentArray<USkeletalMeshComponent*> Skins;
		if (Body) { Body->GetComponents(Skins); }
		for (USkeletalMeshComponent* Each : Skins)              // the one on which the others hang
		{
			Skin = !Skin && Each->GetSkeletalMeshAsset() && !Cast<USkeletalMeshComponent>(Each->GetAttachParent()) ? Each : Skin;
		}
		if (Skin)
		{
			// His body is put where he looks in every frame in which he is drawn; in one in which nobody did that, what was added here is taken off first.
			const FQuat Posed = Skin->GetComponentQuat();
			One.Rests = Posed.Equals(One.Put, 1.0e-4) ? One.Rests : Posed;
			One.Put = FQuat(RedToward(Man->facing), FMath::DegreesToRadians(One.Degrees * One.Share)) * One.Rests;
			Skin->SetWorldRotation(One.Put);
			One.Put = Skin->GetComponentQuat();
		}
		if (!Skin || One.Share <= 0.0f) { It.RemoveCurrent(); }
	}
}

// ---- What the states look like ----

bool AHataFxDirector::CallsForThePole() const
{
	const hata::FieldState* Field = Arena->World()->Field();
	const hata::BossDef* Boss = Arena->Boss();
	return Field && Boss && Field->circle + hata::Tuned(Boss->tuning, "circle_step", 1.0f) >= hata::Tuned(Boss->tuning, "circle_most", 8.0f);
}

bool AHataFxDirector::StateOfRed(const hata::Fighter& F, const FString& State)
{
	const FVector Foot = Feet(F), Way = RedToward(F.facing);
	const float Floor = float(Foot.Z) + 1.0f;
	if (State == TEXT("drum_on"))
	{
		Beaten(F);
	}
	else if (State == TEXT("drum_dead"))
	{
		// Only what lies on the skin moves, and it falls back on it. The ground does not hear it, and neither do they.
		Beats.RemoveAll([&](const FBeat& One) { return One.Drummer == F.id; });
		Dust(DrumOf(F), Way * 0.3, 2, 14.0f, 0.3f, HataPalette::Dust, Floor, 0.0f, 0.5f);
	}
	else if (State == TEXT("higaki_halted"))
	{
		const float Near = NearPlayer(Foot);
		Low(Foot + Way * 50.0, Way * 1.3, 9, 62.0f, 0.34f, RedCloud * 0.9f, Floor);
		Scraps(Foot + Way * 40.0 + FVector(0.0, 0.0, 6.0), Way * 1.4 + FVector(0.0, 0.0, 0.3), 12, 3, 4.2f, HataPalette::Mud * 1.5f, Floor, 340.0f);
		Shake(Way, 5.0f * Near, 0.8f * Near, -1.4f * Near, 0.35f);
		Rumble(0.7f * Near, 0.4f * Near, 0.25f);
	}
	else if (State == TEXT("higaki_turns"))
	{
		const FVector Side(-Way.Y, Way.X, 0.0);
		Low(Foot, Way * 0.9 + Side * 0.4, 6, 46.0f, 0.34f, RedCloud * 0.9f, Floor, 0.0f, 0.9f);      // he digs his heels in
		Scraps(Foot + FVector(0.0, 0.0, 5.0), Way, 7, 3, 3.6f, HataPalette::Mud * 1.5f, Floor, 230.0f);
	}
	else if (State == TEXT("monk_stands"))
	{
		Low(Foot, FVector::ZeroVector, 3, 32.0f, 0.22f, HataPalette::Soil, Floor, 0.0f, 0.8f);          // the butt of the shaft, set down
	}
	else if (State != TEXT("drum_beat") && State != TEXT("drum_signal") && State != TEXT("drum_away") && !State.StartsWith(TEXT("higaki_")) && !State.StartsWith(TEXT("monk_")))
	{
		return false;
	}
	return true;
}

// Four who move on the same tick are heard as one man. Each keeps his own time and his own voice.
bool AHataFxDirector::ManOfTheField(const hata::Fighter& F, const FString& State)
{
	const bool bSits = State == TEXT("man_sits"), bRises = State == TEXT("man_rises"), bTurns = State == TEXT("man_turns");
	if (!bSits && !bRises && !bTurns)
	{
		return false;
	}
	const hata::Tick Tick = Arena->World()->Now();
	const FVector Foot = Feet(F), Way = RedToward(F.facing);
	const float Floor = float(Foot.Z) + 1.0f;
	if (bSits && Tick < 5)
	{
		return true;                                           // he has sat there all along
	}
	if (!bTurns)
	{
		Afterwards(0.07f * (F.id % 4) + Random.FRandRange(0.0f, 0.05f), [this, State, Foot, Way, Floor, bSits]
		{
			Audio->PlayAt(Audio->Entry("mechanicState", State), Foot + FVector(0.0, 0.0, 60.0));
			Low(Foot + Way * 12.0, FVector::ZeroVector, bSits ? 3 : 2, 34.0f, 0.20f, HataPalette::Soil, Floor, bSits ? 0.32f : 0.1f, 0.9f);
		});
		return true;
	}
	TurnsBefore = Tick == TurnsAt ? TurnsBefore + 1 : 0;       // how many have answered before him
	TurnsAt = Tick;
	const TArray<FString> Voices = Audio->Several("men", FString(), "answers");
	const FString Voice = Voices.IsEmpty() ? Audio->Entry("mechanicState", State) : Voices[F.id % Voices.Num()];
	Afterwards(TurnsBefore * Audio->Number("men", "apartTicks", 13.0f) / hata::kTicksPerSecond, [this, Id = F.id, Voice]
	{
		const hata::Fighter* He = Arena.IsValid() && Arena->World() ? Arena->World()->Find(Id) : nullptr;
		if (He && He->phase != hata::Phase::Dead) { Audio->PlayAt(Voice, Chest(*He) + FVector(0.0, 0.0, 30.0)); }
	});
	if (F.risesFor == hata::Team::Player)
	{
		Afterwards(RedHatLeaves, [this, Id = F.id]
		{
			const hata::Fighter* He = Arena.IsValid() && Arena->World() ? Arena->World()->Find(Id) : nullptr;
			if (He && He->phase != hata::Phase::Dead) { Audio->PlayAt(Audio->Entry("field", FString(), "hat"), Chest(*He) + FVector(0.0, 0.0, 30.0)); }
		});
	}
	return true;
}

// ---- A run from its first step to its last ----

void AHataFxDirector::FollowRuns(float DeltaSeconds)
{
	for (FRun& Run : Runs)
	{
		Run.bSeen = false;
	}
	for (const hata::Fighter& F : Arena->World()->Fighters())
	{
		const FString Cue = RedRunsNow(F) ? Audio->Entry("chargeRun", HataUnits::ToText(F.def.id)) : FString();
		if (Cue.IsEmpty())
		{
			continue;
		}
		FRun* Run = Runs.FindByPredicate([&](const FRun& One) { return One.Who == F.id && One.Swing == F.action.swing; });
		if (!Run)
		{
			const AHataFighter* Body = Arena->BodyOf(F.id);
			Run = &Runs.AddDefaulted_GetRef();
			Run->Who = F.id;
			Run->Swing = F.action.swing;
			Run->Last = Feet(F);
			Run->Ticket = Audio->PlayAt(Cue, Chest(F), F.phaseTick * 1000.0f / hata::kTicksPerSecond, 0.0f, Body ? Body->GetRootComponent() : nullptr);
		}
		Run->bSeen = true;
		// What his feet throw up hangs behind him and shows where he has come from: one long low bank along his way, and at every step a kick of earth to the side. It is
		// counted in centimetres, not in frames, so that it is as thick at every speed; no two clouds are as large, as far apart or as old as the next.
		const FVector Foot = Feet(F), Gone = Foot - Run->Last;
		const float Far = float(Gone.Size2D());
		if (Far > 1.0f && Far < 300.0f)
		{
			const FVector Way = Gone.GetSafeNormal2D(), Side(-Way.Y, Way.X, 0.0);
			const float Floor = float(Foot.Z) + 1.0f, Lit = LitAt(Foot - Way * 60.0);
			for (; Run->Next <= Far; Run->Next += Random.FRandRange(9.0f, 30.0f))
			{
				FHataParticle P;
				P.At = Run->Last + Way * (Run->Next - Random.FRandRange(10.0f, 70.0f)) + Side * (Random.FRandRange(-1.0f, 1.0f) * Random.FRandRange(6.0f, 44.0f)) + FVector(0.0, 0.0, Random.FRandRange(2.0f, 14.0f));
				P.Velocity = Way * Random.FRandRange(50.0f, 210.0f) + Side * Random.FRandRange(-38.0f, 38.0f) + FVector(0.0, 0.0, Random.FRandRange(6.0f, 34.0f));
				P.Life = Random.FRandRange(0.8f, 2.0f); P.Size0 = Random.FRandRange(34.0f, 64.0f); P.Size1 = Random.FRandRange(110.0f, 235.0f); P.Drag = Random.FRandRange(1.8f, 2.8f); P.Gravity = 12.0f;
				P.Spin = Random.FRandRange(-0.5f, 0.5f); P.Floor = Floor; P.Shape = Random.FRandRange(0.7f, 1.6f); P.Delay = Random.FRandRange(0.0f, 0.06f);
				P.Colour = RedCloud * (Lit * Random.FRandRange(0.6f, 0.9f)); P.Strength = Random.FRandRange(0.13f, 0.25f);
				Sheets.Add(EHataSheet::Puff, P, Now, Random);
			}
			for (; Run->Stride <= Far; Run->Stride += Random.FRandRange(82.0f, 104.0f))
			{
				const FVector At = Run->Last + Way * Run->Stride + Side * (13.0 * Run->Foot);
				Run->Foot = -Run->Foot;
				Low(At, -Way * 0.9 + Side * (0.3 * Run->Foot), 2, 34.0f, 0.36f, RedCloud * 0.85f, Floor, 0.0f, 0.8f);
				Scraps(At + FVector(0.0, 0.0, 4.0), -Way * 0.9 + FVector(0.0, 0.0, 0.6), 3, 3, 3.6f, HataPalette::Mud * 1.6f, Floor, 330.0f);
			}
			Run->Next -= Far;
			Run->Stride -= Far;
		}
		Run->Last = Foot;
	}
	for (const FRun& Run : Runs)
	{
		if (!Run.bSeen)
		{
			Audio->Stop(Run.Ticket, 90.0f);
		}
	}
	Runs.RemoveAll([](const FRun& One) { return !One.bSeen; });
}

void AHataFxDirector::BreakCart(const FVector& Foot, float Metres, float Floor)
{
	const hata::Fighter* Ran = nullptr;                         // whoever runs into it is the nearest of those who run
	for (const hata::Fighter& F : Arena->World()->Fighters())
	{
		const hata::MoveDef* Move = RedMoveOf(F);
		const bool bRan = Move && Move->telegraph == hata::Telegraph::Charge;
		Ran = bRan && (!Ran || FVector::DistSquared(Feet(F), Foot) < FVector::DistSquared(Feet(*Ran), Foot)) ? &F : Ran;
	}
	const FVector Way = Ran ? RedToward(Ran->facing) : FVector::ForwardVector;
	// In this frame the arena has put its pieces where it stood (FHataArenaThings::TakeDown). So the cart itself falls over them once more, under its dust, and its bales fly.
	FTransform Stood(FRotator(0.0, Way.Rotation().Yaw - 90.0, 0.0), FVector(Foot.X, Foot.Y, Floor - 1.0f));
	TInlineComponentArray<UStaticMeshComponent*> Pieces(Arena.Get());
	for (const UStaticMeshComponent* Piece : Pieces)
	{
		if (Piece->GetStaticMesh() && Piece->GetStaticMesh()->GetName().StartsWith(TEXT("SM_RoomRedCart")) && FVector::Dist2D(Piece->GetComponentLocation(), Foot) < 60.0) { Stood = Piece->GetComponentTransform(); }
	}
	const FVector Wall = Stood.GetRotation().GetForwardVector(), Side(-Way.Y, Way.X, 0.0);        // its floor stands like a wall along X
	if (Throw(RedCartStands, Stood, FVector::ZeroVector, Wall * ((FVector::CrossProduct(Wall, FVector::UpVector) | Way) > 0.0 ? 1.0 : -1.0), 0.0f, 0.0f))
	{
		ThrownOff.Last().bWreck = true;
		ThrownOff.Last().Ground = float(Stood.GetLocation().Z);
	}
	for (int32 i = 0; i < 3; ++i)
	{
		const FVector At = Foot + Side * (62.0 * (i - 1)) + FVector(0.0, 0.0, 34.0 + 22.0 * (i == 1));
		Throw(RedBale, FTransform(FRotator(0.0, Side.Rotation().Yaw + Random.FRandRange(-25.0f, 25.0f), 0.0), At, FVector(0.86)), Way * Random.FRandRange(190.0f, 400.0f) + Side * (75.0 * (i - 1) + Random.FRandRange(-45.0f, 45.0f)) + FVector(0.0, 0.0, Random.FRandRange(170.0f, 310.0f)),
			(Side + Way * Random.FRandRange(-0.4f, 0.4f)).GetSafeNormal(), Random.FRandRange(150.0f, 330.0f), 17.0f);
	}
	for (int32 i = 0; i < 9; ++i)
	{
		const FVector At = Foot + Side * (Metres * 100.0f * Random.FRandRange(-0.9f, 0.9f)) + FVector(0.0, 0.0, Random.FRandRange(25.0f, 95.0f));
		Scraps(At, Way + FVector(0.0, 0.0, 0.35), 2, 2, 54.0f, HataPalette::Wood * 0.6f, Floor, 330.0f);          // boards and spokes
		Scraps(At, Way + FVector(0.0, 0.0, 0.5), 4, 2, 15.0f, HataPalette::Wood * 0.9f, Floor, 400.0f);
		Scraps(At, Way * 0.6 + FVector(0.0, 0.0, 0.6), 4, 1, 21.0f, HataPalette::Straw * 0.8f, Floor, 380.0f);     // of the bales
	}
	for (int32 k = 0; k < 3; ++k)                               // straw dust in three breaths: from the blow, from what falls, and when it lies there
	{
		Low(Foot + Way * (30.0 * k) + FVector(0.0, 0.0, 46.0 - 18.0 * k), Way * (0.9 - 0.2 * k), 7, 72.0f + 14.0f * k, 0.32f, RedCloud * 0.8f, Floor, 0.17f * k, 1.2f);
	}
	for (int32 i = 0; i < 12; ++i)                              // and what was in them
	{
		FHataParticle P;
		P.At = Foot + Side * (Metres * 100.0f * Random.FRandRange(-0.7f, 0.7f)) + FVector(0.0, 0.0, 55.0);
		P.Velocity = Way * Random.FRandRange(60.0f, 330.0f) + Side * Random.FRandRange(-120.0f, 120.0f) + FVector(0.0, 0.0, Random.FRandRange(60.0f, 260.0f));
		P.Life = Random.FRandRange(6.0f, 9.0f); P.Size0 = 24.0f; P.Size1 = 44.0f; P.Gravity = 980.0f; P.Drag = 0.6f; P.Shape = 6.0f; P.Floor = Floor; P.Colour = RedRice;
		Sheets.Add(EHataSheet::Debris, P, Now, Random);
	}
	const float Near = NearPlayer(Foot);
	Shake(Way, 7.0f * Near, 1.2f * Near, 0.0f, 0.45f);
	Rumble(0.9f * Near, 0.5f * Near, 0.35f);
}

// ---- The ferry ----

bool AHataFxDirector::OnRedEncounter(const hata::EncounterEvent& Event, const hata::PointDef* Point)
{
	using EGoal = hata::EncounterEvent::Kind;
	const auto Boat = [this]
	{
		const hata::PointDef* Found = nullptr;
		for (const hata::PointDef& One : Arena->World()->Points()) { Found = !Found && One.id == "boat" ? &One : Found; }
		return Found ? HataUnits::ToWorld(Found->at, GroundAt(Found->at)) : Player() ? Feet(*Player()) : FVector::ZeroVector;
	};
	const auto Say = [this](const TCHAR* Key, const FVector& At) { Audio->PlayAt(Audio->Entry("encounter", Key), At); };
	const auto Splash = [this](const FVector& At, int32 Drops)
	{
		Scraps(At, FVector::UpVector * 1.4, Drops, 4, 2.2f, RedWater, float(At.Z) - 20.0f, 260.0f);
	};
	switch (Event.kind)
	{
		case EGoal::Seized:
		{
			const FVector Foot = Point ? HataUnits::ToWorld(Point->at, GroundAt(Point->at)) : Player() ? Feet(*Player()) : FVector::ZeroVector;
			Say(TEXT("Seized"), Foot + FVector(0.0, 0.0, 170.0));
			Low(Foot, FVector::ZeroVector, 5, 50.0f, 0.24f, HataPalette::Soil, float(Foot.Z) + 1.0f);
			return true;
		}
		case EGoal::Asks:
			Say(TEXT("Asks"), Boat() + FVector(0.0, 0.0, 60.0));
			return true;
		case EGoal::Ordered:
			Say(TEXT("Ordered"), Player() ? Feet(*Player()) + FVector(0.0, 0.0, 60.0) : Boat());
			return true;
		case EGoal::Boarded:
			Say(TEXT("Boarded"), Boat() + FVector(0.0, 0.0, 30.0));
			Splash(Boat(), 9);
			BoatDue = Now + 1.8f;
			return true;
		case EGoal::Left:
		case EGoal::Done:
			if (Arena->Goal() && Arena->Goal()->kind == hata::EncounterKind::Rearguard)
			{
				Say(TEXT("Leaves"), Boat() + FVector(0.0, 0.0, 30.0));
				Splash(Boat(), 14);
				BoatDue = -1.0f;                               // and it is away
			}
			return false;                                      // the lanes of other rooms go out as well
		default:
			return false;
	}
}

void AHataFxDirector::FollowBoat()
{
	if (BoatDue < 0.0f || Now < BoatDue)
	{
		return;
	}
	BoatDue = Now + Random.FRandRange(3.2f, 6.0f);
	for (const hata::PointDef& Point : Arena->World()->Points())
	{
		if (Point.id == "boat")
		{
			Audio->PlayAt(Audio->Entry("place", TEXT("boat")), HataUnits::ToWorld(Point.at, GroundAt(Point.at) + 20.0f));
			return;
		}
	}
	BoatDue = -1.0f;                                           // there is none here
}

// ---- The music of a boss who has no beat ----

void AHataFxDirector::FollowPhaseMusic()
{
	const hata::BossDef* Boss = Arena->Boss();
	const hata::BrainMemory* Memory = Boss && !Arena->Quiet() ? Leader() : nullptr;
	const bool bFights = Memory && (Memory->step > 0 || !Phases.IsEmpty()) && Memory->bossPhase >= 0 && Memory->bossPhase < int32(Boss->phases.size());
	const FString Piece = bFights ? Audio->Entry("phaseMusic", HataUnits::ToText(Boss->phases[size_t(Memory->bossPhase)].mechanic)) : FString();
	if (Piece != Phases)
	{
		Audio->Music(Piece, 0.0f, Audio->Number("phaseMusic", "fadeSeconds", 2.5f), Piece.IsEmpty() ? 0.0f : Audio->Number("phaseMusic", TCHAR_TO_UTF8(*Piece), 0.0f, "softer"));
		Phases = Piece;
	}
}

void AHataFxDirector::SayLine(const FString& Cue)
{
	const APlayerController* Eyes = Controller();
	if (!Audio->Several("line", FString(), "behind").Contains(Cue) || !Eyes || !Eyes->PlayerCameraManager)
	{
		Audio->PlayFlat(Cue);
		return;
	}
	// Behind whoever looks at the picture: that is where the two of them have their backs.
	const FVector From = Eyes->PlayerCameraManager->GetCameraLocation(), Way = Eyes->PlayerCameraManager->GetCameraRotation().Vector().GetSafeNormal2D();
	Audio->PlayAt(Cue, From - Way * 900.0 + FVector::CrossProduct(FVector::UpVector, Way) * 260.0);
}

// ---- Every room, every frame ----

void AHataFxDirector::ForgetRed()
{
	for (const FStandard& One : Standards)
	{
		if (One.Mesh) { One.Mesh->DestroyComponent(); }
	}
	for (const FRun& One : Runs)
	{
		Audio->Stop(One.Ticket);
	}
	for (FTrodden& One : Trodden)
	{
		One.Decal->SetVisibility(false);
		One.Key = 0;
	}
	for (const FShaken& One : Shaken)
	{
		if (UStaticMeshComponent* Piece = One.Piece.Get(); Piece && Piece->GetRelativeRotation().Equals(One.Put, 0.05)) { Piece->SetRelativeRotation(One.Rests); }
	}
	for (const FBent& One : Bent)
	{
		if (UInstancedStaticMeshComponent* Group = Tufts[One.Tuft].Group.Get()) { Group->UpdateInstanceTransform(Tufts[One.Tuft].Instance, One.Stands, true, true, true); }
	}
	Bent.Reset();
	BentDue = 0.0f;
	Shaken.Reset();
	Standards.Reset();
	Runs.Reset();
	Beats.Reset();
	for (const FThrown& One : ThrownOff)
	{
		if (One.Mesh) { One.Mesh->DestroyComponent(); }
	}
	ThrownOff.Reset();
	Sways.Reset();
	DrumBeats.Reset();
	FieldNews.Forget();
	Phases.Reset();
	TurnsAt = -1;
	TurnsBefore = 0;
	BurntAt = -10.0f;
	BoatDue = 0.0f;
}

void AHataFxDirector::FollowRed(float DeltaSeconds)
{
	// All that can come to stand or lie here is loaded while the room begins. On the tick on which a banner falls it would cost a third of a frame.
	const hata::CombatWorld& World = *Arena->World();
	const bool bField = World.Field() != nullptr, bOwn = Player() && Player()->def.canPlant;
	if (!bRedReady && (bField || bOwn))
	{
		bRedReady = true;
		float Most = 0.0f;
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
		{
			if (It->GetLightComponent()->IsVisible() && It->GetLightComponent()->Intensity > Most)
			{
				Most = It->GetLightComponent()->Intensity;
				SunWay = -It->GetActorForwardVector();
			}
		}
		for (const TCHAR* Path : {RedOwnStands, RedOwnLies, RedFieldStands, RedFieldLies, BlackFieldStands, BlackFieldLies, RedCartStands, RedBale})
		{
			if (UStaticMesh* Mesh = RedMeshAt(Path)) { Kept.Add(Mesh); KeepCloth(*Mesh); }
		}
		LookForGrass();
	}
	FollowField();
	FollowStandards(DeltaSeconds);
	CountCloth();
	FollowGrass();
	FollowDrums(DeltaSeconds);
	SwayMen(DeltaSeconds);
	FollowShaken();
	FollowThrown(DeltaSeconds);
	FollowRuns(DeltaSeconds);
	FollowPhaseMusic();
	FollowBoat();
}
