// The cloth of a banner that stands in the ground: how it hangs so that it hides nobody, whether the wind is in it, and the dust along the rim of its circle.
// The rules know nothing of all this. Where it stands and whom it helps is theirs.
#include "HataFxCloth.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataFxDirector.h"
#include "Hatanashi.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"

FHataCloth FHataCloth::OnPole(const FVector& Foot, float Yaw, float Width, float Top, float Height)
{
	FHataCloth One;
	One.Foot = Foot;
	One.Yaw = Yaw;
	One.From = 2.6f;
	One.To = 2.6f + Width;
	One.Low = Top - Height;
	One.High = Top;
	return One;
}

FHataCloth FHataCloth::Own(const FVector& Foot, float Yaw) { return OnPole(Foot, Yaw, 55.4f, 266.0f, 162.0f); }

FHataCloth FHataCloth::Field(const FVector& Foot, float Yaw)
{
	FHataCloth One;
	One.Foot = Foot;
	One.Yaw = Yaw;
	One.From = -80.0f;
	One.To = 80.0f;
	One.Low = 70.0f;
	One.High = 392.0f;
	One.Before = 11.8f;
	One.bWall = true;                                            // its cloth is a surface of the rooms
	return One;
}

float HataFx::Opens(const FVector& Eye, const FVector& Here, TConstArrayView<FHataSpot> Spots, bool bWall)
{
	double Open = 0.0;
	for (const FHataSpot& Spot : Spots)
	{
		const double Far = FMath::Max(FVector::Dist(Spot.Chest, Eye), 1.0);
		const FVector Way = (Spot.Chest - Eye) / Far;
		const double Along = (Here - Eye) | Way;
		FVector Off = Here - Eye - Way * Along;
		if (bWall)
		{
			Off.Z *= 0.6;
			Open = FMath::Max(Open, (1.0 - FMath::SmoothStep(45.0, 80.0, Off.Size())) * (1.0 - FMath::SmoothStep(Far - 80.0, Far - 40.0, Along)));
			continue;
		}
		const FVector Right = FVector::CrossProduct(Way, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
		const double Above = Off | FVector::CrossProduct(Right, Way);
		const double Shape = 1.0 - FMath::SmoothStep(1.0, 1.38, FVector2D((Off | Right) / 38.0, Above / (Above > 0.0 ? 76.0 : 118.0)).Size() / FMath::Clamp(Along / Far, 0.25, 1.0));
		Open = FMath::Max(Open, Shape * (1.0 - (Spot.bHimself ? FMath::SmoothStep(Far - 8.0, Far + 14.0, Along) : FMath::SmoothStep(Far - 80.0, Far - 40.0, Along))));
	}
	if (!bWall && !Spots.IsEmpty())
	{
		Open = FMath::Max(Open, 1.0 - FMath::SmoothStep(70.0, 150.0, FVector::Dist(Here, Eye)));       // close before the camera it opens as a whole
	}
	return float(Open);
}

float FHataCloth::Hides(const FVector& Eye, const FHataSeen& Who, TConstArrayView<FHataSpot> Spots) const
{
	const FVector Along = FRotator(0.0, Yaw, 0.0).Vector(), Side(-Along.Y, Along.X, 0.0), Middle = Foot + Side * Before;
	const FVector Look = (Who.Feet - Eye).GetSafeNormal2D(), Across(-Look.Y, Look.X, 0.0);
	const double EyeOff = (Eye - Middle) | Side;
	constexpr int32 Rows = 5, Columns = 3;
	float Hidden = 0.0f;
	for (int32 i = 0; i < Rows * Columns; ++i)
	{
		const FVector At = Who.Feet + Across * (Who.Wide * (i % Columns - 1)) + FVector(0.0, 0.0, Who.Tall * (0.1 + 0.2 * (i / Columns)));
		const double Off = (At - Middle) | Side;
		if (EyeOff * Off >= 0.0) { continue; }                    // both on the same side of the cloth
		const FVector Here = FMath::Lerp(Eye, At, EyeOff / (EyeOff - Off));
		const double X = (Here - Middle) | Along, Z = Here.Z - Foot.Z;
		if (X >= From && X <= To && Z >= Low && Z <= High)
		{
			Hidden += Spots.IsEmpty() ? 1.0f : 1.0f - (bWall ? HataFx::WallLets : HataFx::ClothLets) * HataFx::Opens(Eye, Here, Spots, bWall);
		}
	}
	return Hidden / (Rows * Columns);
}

float FHataCloth::Hides(const FVector& Eye, TConstArrayView<FHataSeen> Whom) const
{
	float Hidden = 0.0f, All = 0.0f;
	for (const FHataSeen& Who : Whom)
	{
		Hidden += Who.Matters * Hides(Eye, Who);
		All += Who.Matters;
	}
	return All > 0.0f ? Hidden / All : 0.0f;
}

float FHataCloth::Nears(const FVector& Eye, TConstArrayView<FHataSeen> Whom) const
{
	FHataCloth Wide = *this;
	Wide.To += 14.0f;
	Wide.From -= From < 0.0f ? 14.0f : 0.0f;
	Wide.High += 10.0f;
	Wide.Low -= 10.0f;
	TArray<FHataSeen, TInlineAllocator<16>> Wider(Whom);
	for (FHataSeen& Who : Wider) { Who.Wide += 20.0f; }
	return Wide.Hides(Eye, Wider);
}

float FHataCloth::Beside(const FVector& Feet) const
{
	const FVector2D Along(FRotator(0.0, Yaw, 0.0).Vector()), Side(-Along.Y, Along.X), Pole(Foot), Him(Feet);
	double Least = UE_BIG_NUMBER;
	for (const float Bow : {0.0f, 0.5f, 1.0f})                    // above it hangs straight, and at its foot it stands off
	{
		const FVector2D A = Pole + Side * Before + Along * From, B = Pole + Side * (Before + Bow * Bows) + Along * To;
		Least = FMath::Min(Least, FVector2D::Distance(Him, FMath::ClosestPointOnSegment2D(Him, A, B)));
	}
	return float(Least);
}

float FHataCloth::Broad(const FVector& Eye) const { return FMath::Abs(FMath::Sin(FMath::DegreesToRadians(float((Foot - Eye).Rotation().Yaw) - Yaw))); }

float FHataCloth::Clears(const FVector& Eye, TConstArrayView<FHataSeen> Whom, bool bFresh, float Likes) const
{
	constexpr int32 Ways = 48;
	constexpr float Turn = 360.0f / Ways;
	const float Dear = bFresh ? 0.0001f : 0.0009f, Sweeps = bFresh ? 0.0016f : 0.004f;      // what a degree costs, and one on which it goes through him or before his face
	constexpr float Worst = 0.18f;                               // if there is no other way, better once through him than to go on hiding whom he fights
	float There[Ways], Him[Ways] = {};
	FHataCloth Other = *this;
	for (int32 i = 0; i < Ways; ++i)
	{
		Other.Yaw = Yaw + Turn * i;
		const float In = Whom.IsEmpty() ? 0.0f : 1.0f - FMath::SmoothStep(14.0f, 32.0f, Other.Beside(Whom[0].Feet));
		Him[i] = Whom.IsEmpty() ? 0.0f : In + Other.Hides(Eye, Whom[0]);
		There[i] = Other.Nears(Eye, Whom) + 0.5f * Him[i] - Likes * FMath::Min(Other.Broad(Eye) / 0.7f, 1.0f);      // half turned away it is as good as from the front
	}
	float Best = 0.0f, Least = There[0];
	for (const int32 Sense : {1, -1})
	{
		float Swept = 0.0f;
		for (int32 k = 1; k < Ways; ++k)
		{
			const int32 i = (Sense * k + Ways) % Ways;
			Swept += Him[i] * Turn;
			const float Costs = There[i] + Dear * Turn * k + FMath::Min(Sweeps * Swept, Worst);
			if (Costs < Least - 1.0e-4f)
			{
				Least = Costs;
				Best = Sense * Turn * k;
			}
		}
	}
	return Best;
}

float FHataTurn::Step(float Most, float Keen, float Eases, float Seconds)
{
	Speed = FMath::FInterpTo(Speed, FMath::Clamp(Left * Keen, -Most, Most), Seconds, Eases);
	const float Goes = Speed * Seconds;
	Left -= Goes;
	return Goes;
}

bool FHataTold::Tells(bool bNow, float Now, float Again)
{
	if (bNow == bHelps || Now < Due)
	{
		return false;
	}
	bHelps = bNow;
	Due = Now + Again;
	return true;
}

void FHataSail::Follow(float Wanted, float Seconds)
{
	constexpr float Pull = 62.0f, Holds = 8.0f;
	for (float Left = FMath::Min(Seconds, 1.0f); Left > 0.0f; Left -= 1.0f / 120.0f)
	{
		const float Step = FMath::Min(Left, 1.0f / 120.0f);
		Goes += ((Wanted - Full) * Pull - Goes * Holds) * Step;
		Full += Goes * Step;
	}
}

// ---- The cloth of what stands ----

namespace
{
	constexpr float ClothSwings = 0.55f;                         // seconds that a cloth just planted, or one on which the camera comes back, may go round as fast as it can
	constexpr float ClothFast = 420.0f, ClothSlow = 55.0f, ClothFrees = 130.0f;      // degrees a second. Frees: while it hides him himself. To see it turn is better than a net before one's own man
	constexpr float ClothFieldFast = 170.0f, ClothFieldSlow = 45.0f;       // for the great one, which is as wide as a door
	constexpr float ClothMinds = 0.04f;                          // it turns as soon as it hides so much of them
	constexpr float ClothLooks = 0.2f;                           // seconds between two looks
	constexpr float ClothEdge = 0.45f, ClothWaits = 0.8f;        // so narrow it says nothing any more: after so many seconds it shows its side again, if nobody is behind that
	constexpr float ClothLikes = 0.08f;                          // what it is worth to show its side: as much as a quarter of the one he fights
	constexpr float ClothHimself = 2.0f, ClothOther = 0.3f;      // what it matters that he is seen, and one of those whom he does not fight. Whom he fights: 1
	constexpr float ClothBows = 0.4f;                            // of its width, how far the free corner of a full cloth stands off
	constexpr float ClothFlies = 0.3f;                           // Full of one that has been given up. Its shape is another, Free
	constexpr double ClothOthers = 1200.0;                       // centimetres round the hero in which it minds the others too
	constexpr float ClothLetsGo = 0.25f;                         // seconds that it still helps in the eye of the player: at the edge of the circle the wind does not come and go with every step
	constexpr float ClothRunAgain = 1.1f;                        // seconds between two runs of dust
	constexpr float ClothIsNew = 0.8f;                           // seconds in which the ring that the planting draws says it all
	const FLinearColor ClothDust(0.76f, 0.68f, 0.54f);           // paler than RedCloud: it is a thin line, and on dry earth it would not be seen
	const TCHAR* const ClothOfTheField[] = {TEXT("RedNames"), TEXT("RedThread")};      // what of the great one is cloth. The pole, the rod and its cords stay as they are

	UMaterialInterface* ClothFades(const UMaterialInterface& Look)
	{
		const FString Path = Look.GetOutermost()->GetName() + TEXT("_Fade");
		return FPackageName::DoesPackageExist(Path) ? LoadObject<UMaterialInterface>(nullptr, *(Path + TEXT(".") + FPackageName::GetShortName(Path))) : nullptr;
	}
	FVector ClothChest(const AActor& Who) { return Who.GetActorLocation() + FVector(0.0, 0.0, 25.0); }       // as AHataCharacter::TellMaterials
	const TCHAR* const ClothView = TEXT("/Game/Hata/Materials/MPC_HataView.MPC_HataView");
}

void AHataFxDirector::KeepCloth(const UStaticMesh& Mesh)
{
	for (const FStaticMaterial& Slot : Mesh.GetStaticMaterials())
	{
		for (const TCHAR* Name : ClothOfTheField)
		{
			if (Slot.MaterialInterface && Slot.MaterialInterface->GetName().EndsWith(Name))
			{
				if (UMaterialInterface* Fades = ClothFades(*Slot.MaterialInterface)) { Kept.Add(Fades); }
			}
		}
	}
}

// Its cloth gets materials of its own: with those the camera sees through it, and the wind can be in it or not.
void AHataFxDirector::DressCloth(FStandard& One)
{
	One.Looks.Reset();
	One.bSieve = false;
	One.Shape = One.Bearer == hata::kNoFighter ? FHataCloth::Field(One.Foot, One.Yaw) : FHataCloth::Own(One.Foot, One.Yaw);
	for (int32 Slot = 0; One.Mesh && Slot < One.Mesh->GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* Look = One.Mesh->GetMaterial(Slot);
		float Known = 0.0f;
		if (!Look) { continue; }
		bool bCloth = Look->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Full")), Known);
		if (bCloth)                                              // M_HataFlag knows its size. It may hang on the banner of a field too
		{
			float Width = 0.0f, Top = 0.0f, Height = 0.0f;
			Look->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Width")), Width);
			Look->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Top")), Top);
			Look->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Height")), Height);
			One.Shape = FHataCloth::OnPole(One.Foot, One.Yaw, Width, Top, Height);
		}
		for (const TCHAR* Name : ClothOfTheField)
		{
			if (Look->GetName().EndsWith(Name))
			{
				UMaterialInterface* Fades = ClothFades(*Look);
				Look = Fades ? Fades : Look;
				bCloth = true;
			}
		}
		if (bCloth)
		{
			One.Looks.Add(One.Mesh->CreateDynamicMaterialInstance(Slot, Look));
			One.bSieve |= Look->GetBlendMode() == BLEND_Masked;
		}
	}
}

// Whom the camera has to see past a cloth: him, the one he fights, and less so the others who are near.
int32 AHataFxDirector::SeenByAll(TArray<FHataSeen>& Out, FHataWatch& From) const
{
	const APlayerController* Eyes = Controller();
	const AHataCharacter* Hero = Eyes ? Cast<AHataCharacter>(Eyes->GetPawn()) : nullptr;
	const bool bTour = TourSees != hata::kNoFighter;
	if (!Eyes || !Eyes->PlayerCameraManager || (!bTour && (!Hero || Eyes->GetViewTarget() != Hero)))
	{
		return INDEX_NONE;                                       // a talk has its own camera, and there the cloth is a part of the picture
	}
	From.Him = bTour ? (Player() ? Arena->BodyOf(Player()->id) : nullptr) : Hero;
	From.Locked = bTour ? Arena->BodyOf(TourSees) : Hero->LockTarget();
	if (!From.Him)
	{
		return INDEX_NONE;
	}
	From.Shows = Eyes->PlayerCameraManager->GetCameraLocation();
	// After a talk the picture flies back to his own camera. That is where one will see the cloth from.
	const UCameraComponent* Own = bTour ? nullptr : Hero->FindComponentByClass<UCameraComponent>();
	From.Eye = Own ? Own->GetComponentLocation() : From.Shows;
	const FVector His = From.Him->Feet();
	Out.Add({His, 170.0f, ClothHimself});
	int32 Foe = INDEX_NONE;
	double Nearest = ClothOthers;
	for (const hata::Fighter& F : Arena->World()->Fighters())
	{
		const AHataFighter* Body = F.team == hata::Team::Enemy && hata::InFight(F) ? Arena->BodyOf(F.id) : nullptr;
		const double Far = Body ? FVector::Dist2D(Body->Feet(), His) : ClothOthers;
		if (Body && (Body == From.Locked || (Far < ClothOthers && Out.Num() < 9)))
		{
			const int32 Here = Out.Add({Body->Feet(), 170.0f, ClothOther});
			if (Body == From.Locked || (!From.Locked && Far < Nearest))
			{
				Nearest = Far;
				Foe = Here;
			}
		}
	}
	if (Foe != INDEX_NONE) { Out[Foe].Matters = 1.0f; }
	return FMath::Max(Foe, 0);
}

// The tour has a camera of its own that stands where his would: the cloth turns for it and opens before these two.
void AHataFxDirector::SeesAsHe(hata::FighterId Foe)
{
	TourSees = Foe;
	UMaterialParameterCollection* View = LoadObject<UMaterialParameterCollection>(nullptr, ClothView);
	UMaterialParameterCollectionInstance* Spots = View ? GetWorld()->GetParameterCollectionInstance(View) : nullptr;
	const AHataFighter* Him = Arena.IsValid() && Player() ? Arena->BodyOf(Player()->id) : nullptr;
	const AHataFighter* Other = Arena.IsValid() ? Arena->BodyOf(Foe) : nullptr;
	const auto Spot = [](const AHataFighter* Who) { const FVector At = Who ? ClothChest(*Who) : FVector::ZeroVector; return FLinearColor(At.X, At.Y, At.Z, Who ? 1.0f : 0.0f); };
	if (Spots)
	{
		Spots->SetVectorParameterValue(TEXT("PlayerSpot"), Spot(Him));
		Spots->SetVectorParameterValue(TEXT("LockedSpot"), Spot(Other));
	}
}

void AHataFxDirector::FollowCloth(FStandard& One, float DeltaSeconds)
{
	const bool bField = One.Bearer == hata::kNoFighter, bLoose = One.Loose > 0.0f;
	const hata::CombatWorld& World = *Arena->World();
	TArray<FHataSeen> Whom;
	FHataWatch From;
	const int32 Foe = SeenByAll(Whom, From);
	const float Was = One.Yaw, Likes = bField ? -0.5f * ClothLikes : ClothLikes;       // his own shows its side; the great one stands edge-on to the lane, and the fight passes before it
	float Hidden = 0.0f;
	One.Shape.Foot = One.Foot;
	One.Shape.Yaw = One.Yaw;
	One.Shape.Bows = bField ? 0.0f : ClothBows * (One.Shape.To - One.Shape.From) * FMath::Clamp(One.Sail.Full, 0.0f, 1.0f);
	const bool bAtOnce = Foe == INDEX_NONE && bField && One.bWatched;
	if (Foe == INDEX_NONE && bField)
	{
		One.Yaw = One.Before;                                   // the talks were composed with its front to the reader, and its names want to be read. At once: the picture cuts, or it is black
		One.Turn = {};
	}
	if (Foe != INDEX_NONE)
	{
		FHataCloth Cloth = One.Shape;
		Hidden = Cloth.Hides(From.Eye, Whom[0]);
		const bool bEdge = Cloth.Broad(From.Eye) < ClothEdge;
		One.EdgeAt = bEdge ? One.EdgeAt : Now;
		if (!One.bWatched)                                      // it has just been planted, or a talk is over
		{
			One.Turn.Left = Cloth.Clears(From.Eye, Whom, true, Likes);
			One.Swings = Now + FMath::Max(ClothSwings, FMath::Abs(One.Turn.Left) / ClothFast + 0.25f) * (bField ? 2.0f : 1.0f);
			One.LookDue = One.Swings;
			if (bField && Now - One.Since > 1.0f)                // the great one is not seen to turn when the camera flies back to him
			{
				One.Yaw = FRotator::NormalizeAxis(One.Yaw + One.Turn.Left);
				One.Turn = {};
				One.LookDue = One.Swings = Now;
			}
		}
		else if (Now >= One.LookDue)
		{
			One.LookDue = Now + (Hidden > 0.2f ? 0.5f : 1.0f) * ClothLooks;
			Cloth.Yaw = One.Yaw + One.Turn.Left;
			if (Cloth.Nears(From.Eye, Whom) > ClothMinds || Cloth.Beside(Whom[0].Feet) < 18.0f)
			{
				Cloth.Yaw = One.Yaw;
				One.Turn.Left = Cloth.Clears(From.Eye, Whom, false, Likes);
			}
			else if (bEdge && !bField && FMath::Abs(One.Turn.Left) < 5.0f && Now - One.EdgeAt > ClothWaits)
			{
				Cloth.Yaw = One.Yaw;
				One.Turn.Left = Cloth.Clears(From.Eye, Whom, false, 1.5f * Likes);
				One.EdgeAt = Now;
			}
		}

		// The one who comes at him while his eyes are on another. The hole goes over to the next one; it neither opens nor closes at once.
		const FHataSeen* Other = nullptr;
		double Nearest = 600.0;
		for (int32 i = 1; i < Whom.Num(); ++i)
		{
			const double Far = FVector::Dist2D(Whom[i].Feet, Whom[0].Feet);
			if ((i != Foe || !From.Locked) && Far < Nearest)
			{
				Nearest = Far;
				Other = &Whom[i];
			}
		}
		const FVector At = Other ? Other->Feet + FVector(0.0, 0.0, 113.0) : One.Third;
		One.Third = One.Opens > 0.01f ? FMath::VInterpTo(One.Third, At, DeltaSeconds, 11.0f) : At;
		One.Opens = FMath::FInterpConstantTo(One.Opens, Other ? 1.0f : 0.0f, DeltaSeconds, 4.0f);
		const bool bFast = Now < One.Swings;
		const float Frees = bField ? 0.0f : FMath::Max(FMath::Clamp(Hidden * 2.5f, 0.0f, 1.0f), 1.0f - FMath::SmoothStep(10.0f, 26.0f, One.Shape.Beside(Whom[0].Feet)));
		const float Most = bField ? (bFast ? ClothFieldFast : ClothFieldSlow) : bFast ? ClothFast : FMath::Lerp(ClothSlow, ClothFrees, Frees);
		One.Yaw = FRotator::NormalizeAxis(One.Yaw + One.Turn.Step(Most, bFast ? 9.0f : FMath::Lerp(2.6f, 5.0f, Frees), bFast ? 16.0f : FMath::Lerp(5.0f, 9.0f, Frees), DeltaSeconds));
	}
	One.bWatched = Foe != INDEX_NONE;
	One.Turned = bAtOnce ? 0.0f : FMath::Abs(FMath::FindDeltaAngleDegrees(Was, One.Yaw));

	// Full while it helps somebody, slack while it does not. That of the field is the great one's own: it helps him who has it in his back.
	const hata::FieldState* Field = bField ? World.Field() : nullptr;
	const hata::Fighter* Lord = Field ? World.Find(Field->lord) : nullptr;
	One.HelpedAt = (Lord ? Lord->fieldRegen > 0.0f : World.InBanner(One.Bearer)) ? Now : One.HelpedAt;
	const bool bHelps = Now - One.HelpedAt < ClothLetsGo;
	if (Now - One.Since < ClothIsNew)
	{
		One.Told.bHelps = bHelps;                               // the ring that the planting has drawn says it
	}
	else if (!bField && !bLoose && One.Told.Tells(bHelps, Now, ClothRunAgain))
	{
		RunsRound(One.Foot, One.Metres, bHelps);
	}
	One.bHelps = bHelps;
	One.Flies = FMath::FInterpTo(One.Flies, bLoose ? 1.0f : 0.0f, DeltaSeconds, 7.0f);
	One.Sail.Follow(bLoose ? ClothFlies : bHelps ? HataFx::SailHelps : bField ? HataFx::SailAlone * 0.5f : HataFx::SailIdle, DeltaSeconds);
	for (UMaterialInstanceDynamic* Look : One.Looks)
	{
		if (bField) { Look->SetScalarParameterValue(TEXT("WindFlap"), FMath::Lerp(8.0f, 26.0f, One.Sail.Full)); }       // M_RoomSurface: 16 for a banner that nobody stands under
		Look->SetScalarParameterValue(TEXT("Full"), One.Sail.Full);       // M_HataFlag; the other one knows none of these three
		Look->SetScalarParameterValue(TEXT("Free"), One.Flies);
		Look->SetVectorParameterValue(TEXT("Seen"), FLinearColor(One.Third.X, One.Third.Y, One.Third.Z, One.Opens));
	}
}

void AHataFxDirector::KnowWater()
{
	Waters.Reset();
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("HataWater"))) { Waters.Add(It->GetComponentsBoundingBox(true)); }
	}
}

// Along the rim, close to the ground, from where he stands round both sides to the far end: the wind of the banner takes hold there, or it lets go and the dust sinks outwards.
void AHataFxDirector::RunsRound(const FVector& Foot, float Metres, bool bBegins)
{
	const FVector From = Player() ? (Feet(*Player()) - Foot).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector) : FVector::ForwardVector;
	const float Start = FMath::Atan2(float(From.Y), float(From.X)), Lit = FMath::Lerp(1.0f, LitAt(Foot), 0.6f);
	const int32 Clouds = FMath::Clamp(FMath::RoundToInt32(Metres * 6.283f / 0.42f), 24, 64);
	TArray<FVector, TInlineAllocator<64>> Rim;
	for (int32 i = 0; i < Clouds; ++i)
	{
		const float Turn = Start + 6.283f * (i + Random.FRandRange(-0.25f, 0.25f)) / Clouds;
		Rim.Add(Foot + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0) * (Metres * 100.0f - 6.0f + Random.FRandRange(-13.0f, 13.0f)));
	}
	PutOnGround(Rim);
	for (int32 i = 0; i < Clouds; ++i)
	{
		const FVector& Here = Rim[i];
		if (FMath::Abs(Here.Z - Foot.Z) > 70.0 || Waters.ContainsByPredicate([&Here](const FBox& Water) { return Water.IsInsideOrOnXY(Here) && Here.Z < Water.Max.Z + 2.0; }))
		{
			continue;                                               // the water beside a dyke has no dust
		}
		const FVector Out = (Rim[i] - Foot).GetSafeNormal2D();
		const float Half = float(i) / Clouds, Side = Half < 0.5f ? 1.0f : -1.0f, Way = 2.0f * FMath::Min(Half, 1.0f - Half);
		const FVector Along = FVector(-Out.Y, Out.X, 0.0) * Side;
		FHataParticle P;
		// They lie half in the ground, no two of one size, and each reaches past the next: a low bank of dust, and not a row of balls.
		const float Big = Random.FRandRange(0.65f, 1.35f);
		P.At = Rim[i] + FVector(0.0, 0.0, 4.0 + 9.0 * Big);
		P.Velocity = bBegins ? Along * 230.0 - Out * 25.0 + FVector(0.0, 0.0, 34.0) : Out * 120.0 + FVector(0.0, 0.0, 8.0);
		P.Life = bBegins ? Random.FRandRange(0.65f, 0.95f) : Random.FRandRange(0.8f, 1.2f);
		P.Size0 = (bBegins ? 58.0f : 68.0f) * Big;
		P.Size1 = P.Size0 * Random.FRandRange(1.7f, 2.3f);
		P.Drag = 2.8f; P.Gravity = bBegins ? 30.0f : 12.0f; P.Spin = Random.FRandRange(-0.8f, 0.8f); P.Floor = float(Rim[i].Z) + 1.0f;
		P.Delay = bBegins ? FMath::Max(0.42f * Way + Random.FRandRange(-0.05f, 0.05f), 0.0f) : Random.FRandRange(0.0f, 0.22f);
		P.Colour = ClothDust * (Lit * Random.FRandRange(0.85f, 1.1f));
		P.Strength = (bBegins ? 0.56f : 0.40f) * FMath::Lerp(1.1f, 0.85f, (Big - 0.65f) / 0.7f);
		Sheets.Add(EHataSheet::Puff, P, Now, Random);
	}
}

// How the cloth of this banner hangs at this moment. His hand takes it as it is.
bool AHataFxDirector::ClothHangs(int32 Prop, float& Yaw) const
{
	const FStandard* One = Standards.FindByPredicate([Prop](const FStandard& S) { return S.Id == Prop && S.Fell < 0.0f && S.Mesh; });
	Yaw = One ? One->Yaw : Yaw;
	return One != nullptr;
}

// What a test asks for, and nobody else: -HataClothCount. A cloth taken for a board, a man for fifteen points. In the same pictures it counts what the cloth would
// have hidden as it was before it turned and opened: 42 degrees to the right of him who planted it, that of the field with its front to the player, both of them tight.
void AHataFxDirector::CountCloth()
{
	static const bool bAsked = FParse::Param(FCommandLine::Get(), TEXT("HataClothCount"));
	if (!bAsked || !Player())
	{
		return;
	}
	TArray<FHataSeen> Whom;
	FHataWatch From;
	const int32 Foe = SeenByAll(Whom, From);
	if (Foe == INDEX_NONE)
	{
		for (const FStandard& One : Standards) { Signs.InTalks += One.Fell < 0.0f ? One.Turned : 0.0f; }       // nobody may see a cloth turn that nothing turns
		return;
	}
	if (!hata::InFight(*Player()) || Arena->Quiet())
	{
		return;
	}
	const FVector Eye = From.Shows;
	TArray<FHataSpot, TInlineAllocator<3>> Spots{{ClothChest(*From.Him), true}};
	if (From.Locked) { Spots.Add({ClothChest(*From.Locked)}); }
	for (int32 Way = 0; Way < 2; ++Way)
	{
		const bool bNow = Way == 1;
		FClothCount& Count = Clothed[Way];
		float Behind[2] = {}, Unseen[2] = {};
		for (const FStandard& One : Standards)
		{
			if (One.Fell >= 0.0f || !One.Mesh) { continue; }
			FHataCloth Cloth = One.Shape;
			Cloth.Foot = One.Foot;
			Cloth.Yaw = bNow ? One.Yaw : One.Before;
			Cloth.Bows *= bNow ? 1.0f : 0.0f;
			TArray<FHataSpot, TInlineAllocator<3>> Open(Spots);
			if (One.Opens > 0.5f && !Cloth.bWall) { Open.Add({One.Third}); }      // a surface of the rooms knows no third place
			for (int32 i = 0; i < (Foe > 0 ? 2 : 1); ++i)
			{
				const FHataSeen& Seen = Whom[i ? Foe : 0];
				Behind[i] = FMath::Max(Behind[i], Cloth.Hides(Eye, Seen));
				Unseen[i] = FMath::Max(Unseen[i], bNow && One.bSieve ? Cloth.Hides(Eye, Seen, Open) : Cloth.Hides(Eye, Seen));
			}
			Count.InHim += One.Bearer != hata::kNoFighter && Cloth.Beside(Whom[0].Feet) < 15.0f;
			if (bNow && One.bHelps && One.Bearer == Player()->id && One.Loose < 0.0f && Now - One.Since > ClothIsNew) { CountSign(Cloth, Eye, Open); }
		}
		++Count.Pictures;
		for (int32 i = 0; i < 3; ++i)
		{
			Count.Between[i] += (i < 2 ? Behind[i] : FMath::Max(Behind[0], Behind[1])) >= 0.2f;
			Count.Half[i] += (i < 2 ? Behind[i] : FMath::Max(Behind[0], Behind[1])) >= 0.5f;
			Count.Hidden[i] += (i < 2 ? Unseen[i] : FMath::Max(Unseen[0], Unseen[1])) >= 0.5f;
		}
		Count.Lasts = FMath::Max(Unseen[0], Unseen[1]) >= 0.2f ? Count.Lasts + GetWorld()->GetDeltaSeconds() : 0.0f;
		Count.Longest = FMath::Max(Count.Longest, Count.Lasts);
	}
}

// While his banner helps him: whether one could read that off its cloth. It has to be in the picture, for the most part solid, and not turned edge-on.
void AHataFxDirector::CountSign(const FHataCloth& Cloth, const FVector& Eye, TConstArrayView<FHataSpot> Spots)
{
	const APlayerCameraManager& Camera = *Controller()->PlayerCameraManager;
	const FRotationMatrix View(Camera.GetCameraRotation());
	const double Wide = FMath::Tan(FMath::DegreesToRadians(Camera.GetFOVAngle() * 0.5)), High = Wide * 9.0 / 16.0;
	const FVector Along = FRotator(0.0, Cloth.Yaw, 0.0).Vector();
	constexpr int32 Columns = 6, Rows = 12;
	int32 In = 0;
	float Solid[2] = {};
	for (int32 i = 0; i < Columns * Rows; ++i)
	{
		const FVector At = Cloth.Foot + Along * FMath::Lerp(Cloth.From, Cloth.To, (i % Columns + 0.5f) / Columns) + FVector(0.0, 0.0, FMath::Lerp(Cloth.Low, Cloth.High, (i / Columns + 0.5f) / Rows)), Off = At - Eye;
		const double Deep = Off | View.GetUnitAxis(EAxis::X);
		if (Deep < 10.0 || FMath::Abs(Off | View.GetUnitAxis(EAxis::Y)) > Wide * Deep || FMath::Abs(Off | View.GetUnitAxis(EAxis::Z)) > High * Deep) { continue; }
		++In;
		const float Close = 1.0f - float(FMath::SmoothStep(70.0, 150.0, Off.Size()));
		Solid[0] += 1.0f - HataFx::WallLets * FMath::Max(HataFx::Opens(Eye, At, Spots, true), Close);       // with the wide hole of a wall, which it had at first
		Solid[1] += 1.0f - HataFx::ClothLets * HataFx::Opens(Eye, At, Spots);
	}
	const bool bIn = In >= 0.6f * Columns * Rows, bBroad = Cloth.Broad(Eye) >= 0.5f;
	++Signs.Helps;
	Signs.Out += !bIn;
	Signs.Edge += !bBroad;
	for (int32 i = 0; i < 2; ++i)
	{
		Signs.Thin[i] += bIn && Solid[i] < 0.6f * In;
		Signs.Reads[i] += bIn && bBroad && Solid[i] >= 0.6f * In;
	}
}

void AHataFxDirector::TellCloth()
{
	for (FClothCount& One : Clothed)
	{
		if (One.Pictures > 0)
		{
			UE_LOG(LogHata, Display, TEXT("HATA_CLOTH %s %s: pictures %d; a fifth behind cloth: he %d, whom he fights %d, either %d; half behind cloth: %d %d %d; half not to be seen: %d %d %d; longest %.2f s; the cloth hangs in him %d"),
				&One == &Clothed[0] ? TEXT("before") : TEXT("now"), *Room, One.Pictures, One.Between[0], One.Between[1], One.Between[2], One.Half[0], One.Half[1], One.Half[2],
				One.Hidden[0], One.Hidden[1], One.Hidden[2], One.Longest, One.InHim);
		}
		One = {};
	}
	if (Signs.Helps > 0 || Signs.InTalks > 0.0f)
	{
		UE_LOG(LogHata, Display, TEXT("HATA_CLOTH sign %s: it helps in %d pictures; to be read off the cloth in %d (with the hole of a wall %d); out of the picture %d, edge-on %d, too thin %d (%d); degrees turned while a talk had its camera %.1f"),
			*Room, Signs.Helps, Signs.Reads[1], Signs.Reads[0], Signs.Out, Signs.Edge, Signs.Thin[1], Signs.Thin[0], Signs.InTalks);
	}
	Signs = {};
}
