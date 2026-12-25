#include "HataFlowShot.h"
#include "Hatanashi.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataFxDirector.h"
#include "Algo/AnyOf.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"

// People kneel, squat and lie. Without a skeleton the height of somebody who stands is as good a guess as any.
FVector HataShot::HeadOf(const AHataFighter& Body)
{
	TArray<USceneComponent*> Parts;
	Body.Visual->GetChildrenComponents(true, Parts);
	for (const USceneComponent* Part : Parts)
	{
		const USkinnedMeshComponent* Skin = Cast<USkinnedMeshComponent>(Part);
		const int32 Bone = Skin && Skin->GetSkinnedAsset() ? Skin->GetBoneIndex(TEXT("head")) : INDEX_NONE;
		if (Bone != INDEX_NONE)
		{
			const FVector Now = Skin->GetBoneLocation(TEXT("head")) + FVector(0.0, 0.0, 8.0);
			// The player often begins to talk while he still slows down from a run, bent forward. The picture is made for the
			// place where his head will be when he stands, a moment later; else it cuts off his brow.
			const FReferenceSkeleton& Bones = Skin->GetSkinnedAsset()->GetRefSkeleton();
			double Tall = 5.0;                                    // at ease he stands 3 cm lower than the skeleton is built
			FTransform Upright = FTransform::Identity;
			for (int32 One = Bone; One != INDEX_NONE; One = Bones.GetParentIndex(One)) { Upright *= Bones.GetRefBonePose()[One]; }
			Tall += Upright.GetLocation().Z * Skin->GetComponentScale().Z;
			const FVector Stands = Body.Feet() + FVector(0.0, 0.0, Tall);
			const AHataCharacter* Hero = Cast<AHataCharacter>(&Body);
			return Hero && Now.Z < Stands.Z && (Hero->bGetsUp || Now.Z > Stands.Z - 30.0) ? Stands : Now;
		}
	}
	return Body.GetActorLocation() + FVector(0.0, 0.0, 70.0);
}

FVector HataShot::FaceOf(const AHataFighter& Body)
{
	TArray<USceneComponent*> Parts;
	Body.Visual->GetChildrenComponents(true, Parts);
	for (const USceneComponent* Part : Parts)
	{
		const USkinnedMeshComponent* Skin = Cast<USkinnedMeshComponent>(Part);
		const int32 Bone = Skin && Skin->GetSkinnedAsset() ? Skin->GetBoneIndex(TEXT("head")) : INDEX_NONE;
		if (Bone != INDEX_NONE)
		{
			// As the skeleton is built he looks along +Y of the mesh. What that is in the bone it is in every pose.
			const FReferenceSkeleton& Bones = Skin->GetSkinnedAsset()->GetRefSkeleton();
			FTransform Built = FTransform::Identity;
			for (int32 One = Bone; One != INDEX_NONE; One = Bones.GetParentIndex(One)) { Built *= Bones.GetRefBonePose()[One]; }
			const FVector InBone = Built.GetRotation().UnrotateVector(FVector::RightVector);
			return Skin->GetSocketTransform(TEXT("head")).GetRotation().RotateVector(InBone).GetSafeNormal(1.0e-4, Body.GetActorForwardVector());
		}
	}
	return Body.GetActorForwardVector();
}

double HataShot::SideOf(const FVector& Eye, const FSubject& Seen, const FSubject& From)
{
	const auto Where = [](const FSubject& One) { return One.Body.IsValid() ? One.Body->GetActorLocation() : One.Thing; };
	const FVector Him = Where(Seen), Me = Where(From);
	if (Seen == From || FVector::Dist2D(Him, Me) < 20.0)
	{
		return 0.0;
	}
	const double Cross = ((Him - Me) ^ (Eye - Me)).Z;
	return (Cross < 0.0 ? -1.0 : 1.0) * (Seen.Body.IsValid() && Seen.Body->IsA<AHataCharacter>() ? -1.0 : 1.0);
}

FString HataShot::Speaking(const FString& State)
{
	FString Names = State;
	if (!Names.RemoveFromStart(TEXT("clip:"))) { return State; }
	TArray<FString> All;
	Names.ParseIntoArray(All, TEXT("|"));
	return TEXT("clip:") + FString::JoinBy(All, TEXT("|"), [](const FString& One) { return One + TEXT("_talk|") + One; });
}

void HataShot::Follow(ACameraActor& Shot, const AHataFighter& Seen, FVector& Head, float Seconds)
{
	const FVector Eye = Shot.GetActorLocation(), Was = Head;
	Head = FMath::VInterpTo(Head, HeadOf(Seen), Seconds, 5.0f);
	const FRotator Turn = (Head - Eye).Rotation() - (Was - Eye).Rotation();
	Shot.SetActorRotation(FRotator(Shot.GetActorRotation().Pitch + Turn.Pitch, Shot.GetActorRotation().Yaw + Turn.Yaw, 0.0));
}

namespace
{
	constexpr float ShotFieldOfView = 46.0f;
	constexpr double ArmsLength = 130.0;                 // so near to each other one covers the other
	constexpr double LyingLower = 115.0;                 // so much lower is the head of somebody who does not kneel any more

	// The hand in which he holds something as long as a spear: 1 the right one, -1 the left one, 0 neither. At ease he stands it on
	// the ground beside him, and past that shoulder one would see the face of the other cut in two by the shaft. It is asked for the
	// hand and not for the shaft itself, because he comes to rest only while the first line is being said.
	double LongIn(const AHataFighter& Body)
	{
		constexpr double Long = 150.0;
		TArray<USceneComponent*> Parts;
		Body.Visual->GetChildrenComponents(true, Parts);
		for (const USceneComponent* Part : Parts)
		{
			const UStaticMeshComponent* Piece = Cast<UStaticMeshComponent>(Part);
			if (Piece && Piece->GetStaticMesh() && Piece->IsVisible() && Piece->GetStaticMesh()->GetBounds().BoxExtent.GetMax() * 2.0 * Piece->GetComponentScale().GetMax() > Long)
			{
				if (Piece->GetAttachSocketName() == TEXT("hand_r")) { return 1.0; }
				if (Piece->GetAttachSocketName() == TEXT("hand_l")) { return -1.0; }
			}
		}
		return 0.0;
	}

	// Everything here asks for what is seen: slender posts let the camera of the fight through, so its channel would call hidden
	// people and things visible.

	// A cloth that hangs there stops nobody, so no trace meets it, but one sees nothing through it. Up to where the way before it is free.
	double UpToTheCloth(const UWorld& World, const FVector& Eye, const FVector& Wanted)
	{
		constexpr double Before = 22.0;
		const double Length = FVector::Dist(Eye, Wanted);
		double Free = Length;
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
			for (const UStaticMeshComponent* Part : Parts)
			{
				const FString Name = Part->GetStaticMesh() ? Part->GetStaticMesh()->GetName() : FString();
				if (!Name.Contains(TEXT("RedCurtain")) || Name.Contains(TEXT("Pole_"))) { continue; }
				FBox Cloth = Part->GetStaticMesh()->GetBoundingBox();
				Cloth.Max.Z += 25.0;                              // the rope between the poles would cut off a head
				const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Part);
				for (int32 i = 0; i < (Many ? Many->GetInstanceCount() : 1); ++i)
				{
					FTransform Where = Part->GetComponentTransform();
					if (Many) { Many->GetInstanceTransform(i, Where, true); }
					FVector Point, Side;
					float Along = 1.0f;
					const FVector From = Where.InverseTransformPosition(Eye), To = Where.InverseTransformPosition(Wanted);
					if (FMath::LineExtentBoxIntersection(Cloth, From, To, FVector::ZeroVector, Point, Side, Along)) { Free = FMath::Min(Free, FMath::Max(0.0, Along * Length - Before)); }
				}
			}
		}
		return Free;
	}

	// How far from Eye towards Wanted the camera can go before it meets something.
	double FreeWay(const UWorld& World, const FVector& Eye, const FVector& Wanted, const FCollisionQueryParams& Ignoring)
	{
		FHitResult Hit;
		const double Length = FVector::Dist(Eye, Wanted);
		const double Free = World.SweepSingleByChannel(Hit, Eye, Wanted, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(14.0f), Ignoring) ? static_cast<double>(Hit.Distance) : Length;
		return FMath::Min(Free, UpToTheCloth(World, Eye, Wanted));
	}
}

namespace
{
	constexpr double CloseThing = 300.0;                 // up to here he and the thing fit into one picture without it getting small
	constexpr double FarThing = 2500.0;                  // from here on one stands in front of it instead of going there

	// How freely a thing is seen: so wide a way must be free, up to so far before it. A thing is fixed to something, or lies on it.
	struct FSight { float Wide; double Before; };
	constexpr FSight ClearSights[] = {{12.0f, 15.0}, {4.0f, 15.0}, {4.0f, 32.0}}, AnySight{12.0f, 80.0};      // the best first; the third is for the middle of a statue

	bool Sees(const UWorld& World, const FVector& Eye, const FVector& Thing, const FCollisionQueryParams& Ignoring, const FSight& Sight)
	{
		FHitResult Hit;
		FCollisionQueryParams Exactly = Ignoring;
		Exactly.bTraceComplex = true;
		return !World.SweepSingleByChannel(Hit, Eye, Thing, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(Sight.Wide), Exactly)
			|| (!Hit.bStartPenetrating && Hit.Distance > FVector::Dist(Eye, Thing) - Sight.Before);
	}

	// A thing that is talked about. Close to it both are in the picture, seen from the side; the one who has walked up to it would
	// hide it otherwise. From further away, or where there is no room for both, the picture shows the thing alone, and what is very
	// far is seen past his shoulder.
	enum class EThingView : uint8 { Both, Alone, Past };
	bool AimAtThing(const UWorld& World, EThingView View, const FVector& Thing, const FVector& Me, double Away, const FCollisionQueryParams& Ignoring, const FSight& Sight, FVector& Eye, FVector& Look)
	{
		const double Apart = FVector::Dist2D(Thing, Me), Low = FMath::Clamp((Thing.Z - Me.Z + 165.0) / 160.0, 0.0, 1.0);      // 0 on the ground, 1 at eye level
		const FVector Toward = (Me - Thing).GetSafeNormal2D(1.0e-4, FVector::ForwardVector);
		const bool bBoth = View == EThingView::Both, bPast = View == EThingView::Past;
		const FVector Centre = bBoth ? FMath::Lerp(Thing, Me, 0.5) : bPast ? Me : Thing;
		const double Way = bBoth ? FMath::Max(200.0 + Apart, (Me.Z - Thing.Z + 14.0) * 3.1) : bPast ? 215.0 : Away;
		const double Height = bBoth ? FMath::Max(Thing.Z, Me.Z - 60.0) + 45.0 : bPast ? Me.Z + 14.0 : Thing.Z + FMath::Lerp(115.0, 20.0, Low);
		for (const double Part : {1.0, 1.2, 0.8, 0.62})
		{
			for (const double Turn : bBoth ? TArray<double>{78.0, -78.0, 58.0, -58.0, 100.0, -100.0} : bPast ? TArray<double>{-15.0, 15.0}
				: Apart < CloseThing ? TArray<double>{90.0, -90.0, 60.0, -60.0, 120.0, -120.0, 180.0} : TArray<double>{26.0, -26.0, 55.0, -55.0, 90.0, -90.0, 0.0, 125.0, -125.0, 155.0, -155.0})
			{
				Eye = Centre + Toward.RotateAngleAxis(Turn, FVector::UpVector) * Way * Part;
				Eye.Z = Height;
				if (bPast && FreeWay(World, Me, Eye, Ignoring) > Way * Part * 0.98)
				{
					Look = Me - Toward * 1000.0 + FVector(0.0, 0.0, FMath::Clamp((Thing.Z - Me.Z) / Apart * 1000.0, -120.0, 320.0) - 60.0);
					return true;
				}
				if (bPast || World.OverlapBlockingTestByChannel(Eye, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(12.0f), Ignoring) || !Sees(World, Eye, Thing, Ignoring, Sight) || (bBoth && !Sees(World, Eye, Me, Ignoring, Sight)))
				{
					continue;
				}
				Look = Thing - FVector(0.0, 0.0, 30.0);
				if (!bBoth)
				{
					return true;
				}
				// His head just below the upper edge, the thing above the text.
				const auto Slope = [&Eye](const FVector& To) { return FMath::RadiansToDegrees(FMath::Atan2(To.Z - Eye.Z, FVector::Dist2D(To, Eye))); };
				const double Head = Slope(Me + FVector(0.0, 0.0, 14.0)), Foot = Slope(Thing);
				if (Head - Foot < 19.0)
				{
					Look = Eye + FRotator(FMath::Max(Head - 12.0, (Head + Foot) * 0.5 - 3.0), (Centre - Eye).Rotation().Yaw, 0.0).Vector() * 100.0;
					return true;
				}
			}
		}
		return false;
	}
}

namespace
{
	// What the lamps and fires round him throw on a face already, in lux. The ones behind his head do nothing for it.
	double LitAlready(const UWorld& World, const FVector& Face, const FVector& Looks, const FVector& Eye, const ACameraActor& Shot)
	{
		double Sum = 0.0;
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			if (*It == &Shot || It->IsHidden() || It->IsA<ACameraActor>()) { continue; }
			TInlineComponentArray<UPointLightComponent*> Lamps(*It);
			for (const UPointLightComponent* Lamp : Lamps)
			{
				const FVector To = Lamp->GetComponentLocation() - Face;
				const double Far = To.Size();
				if (!Lamp->IsVisible() || !Lamp->bAffectsWorld || Far > Lamp->AttenuationRadius || Far < 1.0) { continue; }
				const FVector Way = To / Far;
				// Half of what one sees of him looks where he looks, the other half looks at the lens.
				const double Meets = 0.5 * FMath::Max(0.0, Way | Looks) + 0.5 * FMath::Max(0.0, Way | (Eye - Face).GetSafeNormal());
				Sum += Lamp->ComputeLightBrightness() / 10000.0 * Meets / FMath::Square(FMath::Max(Far, 30.0) / 100.0);
			}
		}
		return Sum;
	}

	// The same for the sun, times the exposure: nothing for somebody who has it in his back, or stands in the shade. OutSun: how strong it is at all.
	double SunOn(const UWorld& World, const AHataFighter& Body, const FVector& Face, const FVector& Looks, const FVector& Eye, float Exposure, double& OutSun)
	{
		double Sum = OutSun = 0.0;
		for (TActorIterator<ADirectionalLight> It(&World); It; ++It)
		{
			const ULightComponent* Sun = It->GetLightComponent();
			if (!Sun || !Sun->IsVisible() || !Sun->bAffectsWorld) { continue; }
			const FVector Way = -Sun->GetForwardVector();
			OutSun = FMath::Max(OutSun, Sun->Intensity * static_cast<double>(Exposure));
			FHitResult Hit;
			FCollisionQueryParams Ignoring(SCENE_QUERY_STAT(HataShotSun), true, &Body);
			if (World.LineTraceSingleByChannel(Hit, Face + Way * 25.0, Face + Way * 4000.0, ECC_Visibility, Ignoring)) { continue; }
			Sum += Sun->Intensity * Exposure * (0.5 * FMath::Max(0.0, Way | Looks) + 0.5 * FMath::Max(0.0, Way | (Eye - Face).GetSafeNormal()));
		}
		return Sum;
	}

	// At night a fire behind somebody leaves nothing of his face, and neither does the sun by day. A weak light beside the lens, as from one more fire or from a bright wall, is
	// enough to read it by. Whoever sits at the fire itself, or looks into the sun, needs none: he would turn into wax.
	void LightFace(ACameraActor& Shot, const AHataFighter& Body, const FVector& Face, bool bAgainstTheSun)
	{
		constexpr float Night = 0.02f;                            // of the exposure; the darkest of the days has a tenth of it
		constexpr double Lux = 1.0, Least = 0.12, ByDay = 0.8;                // on the face, times the exposure
		const TActorIterator<AHataFxDirector> Director(Shot.GetWorld());
		const float Exposure = Director ? Director->Exposure() : 0.0f;
		if (Exposure <= 0.0f)
		{
			return;
		}
		const FVector Looks = HataShot::FaceOf(Body), Eye = Shot.GetActorLocation();
		const bool bDay = Exposure < Night;
		double Sun = 0.0;
		const double Lit = LitAlready(*Shot.GetWorld(), Face, Looks, Eye, Shot) * Exposure + (bDay ? SunOn(*Shot.GetWorld(), Body, Face, Looks, Eye, Exposure, Sun) : 0.0);
		const double Wanted = !bDay ? FMath::Max(Least, Lux - Lit) : bAgainstTheSun ? Lux : FMath::Max(0.0, ByDay - Lit);
		UE_LOG(LogHata, Verbose, TEXT("light on %s: exposure %.5f, sun %.2f, lit %.2f, more %.2f"), *Body.DisplayName.ToString(), Exposure, Sun, Lit, Wanted);
		UPointLightComponent* Fill = Shot.FindComponentByClass<UPointLightComponent>();
		if (!Fill)
		{
			Fill = NewObject<UPointLightComponent>(&Shot);
			Fill->SetupAttachment(Shot.GetRootComponent());
			Fill->SetMobility(EComponentMobility::Movable);
			Fill->IntensityUnits = ELightUnits::Candelas;
			Fill->bUseTemperature = true;
			Fill->SourceRadius = 25.0f;
			Fill->SetCastShadows(false);
			Fill->SetRelativeLocation(FVector(0.0, 70.0, -20.0));
			Fill->RegisterComponent();
		}
		Fill->SetTemperature(bDay && !bAgainstTheSun ? 4800.0f : Lit < 0.2 && !bAgainstTheSun ? 3900.0f : 2900.0f);       // by a fire it is the colour of the fire, and where there is none it is not
		const double Metres = FVector::Dist(Fill->GetComponentLocation(), Face) / 100.0;
		Fill->SetAttenuationRadius(static_cast<float>(Metres * 100.0 + 120.0));
		Fill->SetIntensity(static_cast<float>(Wanted / Exposure * Metres * Metres));
	}
}

namespace
{
	// What no trace meets and what stands before a face all the same: shafts and banners in somebody's hands or on his back, the banners of a room, and people.
	struct FVeil { FTransform Where; FBox Box; const AHataFighter* Whose = nullptr; };

	TArray<FVeil> VeilsOf(const UWorld& World, const FVector& Near)
	{
		constexpr double Within = 1500.0, Thick = 4.0;
		TArray<FVeil> All;
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			const AHataFighter* Somebody = Cast<AHataFighter>(*It);
			if (It->IsHidden() || (Somebody && FVector::Dist2D(Somebody->GetActorLocation(), Near) > Within)) { continue; }
			TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
			for (const UStaticMeshComponent* Part : Parts)
			{
				if (!Part->GetStaticMesh() || !Part->IsVisible() || Part->bHiddenInGame) { continue; }
				const FString Name = Part->GetStaticMesh()->GetName();
				const FBox Box = Part->GetStaticMesh()->GetBoundingBox();
				const bool bCloth = Name.Contains(TEXT("RedBanner_")) || Name.Contains(TEXT("RedNobori")) || Name.Contains(TEXT("SakichiBanner"));
				if (Somebody ? Box.GetExtent().GetMax() * Part->GetComponentScale().GetMax() < 30.0 : !bCloth) { continue; }
				const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Part);
				for (int32 i = 0; i < (Many ? Many->GetInstanceCount() : 1); ++i)
				{
					FTransform Where = Part->GetComponentTransform();
					if (Many) { Many->GetInstanceTransform(i, Where, true); }
					if (FVector::Dist2D(Where.GetLocation(), Near) < Within) { All.Add({Where, Box.ExpandBy(bCloth ? Thick * 2.0 : Thick), Somebody}); }
				}
			}
		}
		return All;
	}

	// How good a place is as far as these go: 1 when nothing of it is before his face and nobody fills half of the picture.
	double Unveiled(const UWorld& World, const TArray<FVeil>& Veils, const FVector& Eye, const FVector& Head, const AHataFighter& Seen, const AHataFighter* Shoulder)
	{
		const FVector Way = (Head - Eye).GetSafeNormal(), Before = Head - Way * 14.0;
		double Worth = 1.0;
		for (const FVeil& One : Veils)
		{
			FVector Point, Side;
			float Along = 1.0f;
			const FVector From = One.Where.InverseTransformPosition(Eye), To = One.Where.InverseTransformPosition(Before);
			if (FMath::LineExtentBoxIntersection(One.Box, From, To, FVector::ZeroVector, Point, Side, Along)) { Worth = FMath::Min(Worth, One.Box.GetExtent().GetMin() > 14.0 ? 0.3 : 0.45); }
		}
		const double Far = FVector::Dist2D(Eye, Head);
		for (TActorIterator<AHataFighter> It(&World); It; ++It)
		{
			if (*It == &Seen || *It == Shoulder || It->IsHidden() || !It->Visual) { continue; }
			const FVector Crown = HataShot::HeadOf(**It), Trunk = It->Visual->Trunk();
			if (FVector::Dist2D(Trunk, Eye) > Far + 40.0 || Crown.Z < Eye.Z - 90.0) { continue; }
			const FVector Flat = (Trunk - Eye).GetSafeNormal2D(), Middle = Way.GetSafeNormal2D();
			const double Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Flat | Middle, -1.0, 1.0)));
			const double Wide = FMath::RadiansToDegrees(FMath::Atan2(30.0, FMath::Max(1.0, FVector::Dist2D(Trunk, Eye))));       // half of his shoulders
			const double Hides = FMath::PointDistToSegment(FVector(Trunk.X, Trunk.Y, 0.0), FVector(Eye.X, Eye.Y, 0.0), FVector(Head.X, Head.Y, 0.0));
			if (Hides < 24.0 && FVector::Dist2D(Trunk, Head) > 30.0 && Crown.Z > Head.Z - 40.0) { Worth = FMath::Min(Worth, 0.3); }
			else if (Off - Wide < 21.0 && Wide > 11.0) { Worth = FMath::Min(Worth, 0.55); }                      // he fills a third of it, and is cut off
		}
		return Worth;
	}
}

namespace
{
	// Whoever lies on his back is seen from beside his chest and from above, his head in the upper half of the picture and nobody's knees before it.
	double AimDown(const UWorld& World, const AHataFighter& Seen, const FVector& Head, const HataShot::FSubject& From, double Side, const FCollisionQueryParams& Ignoring, FVector& Eye, FVector& Look)
	{
		const FVector Trunk = Seen.Visual->Trunk();
		const FVector Down = (Trunk - Head).GetSafeNormal2D(1.0e-4, -Seen.GetActorForwardVector());      // from his head to his feet
		const FVector Other = From.Body.IsValid() && From.Body != &Seen ? From.Body->GetActorLocation() : From.Thing;
		const bool bTwo = From.Body.IsValid() && From.Body != &Seen;
		const TArray<FVeil> Veils = VeilsOf(World, Head);
		double Most = -1.0;
		for (const double Turn : {38.0, -38.0, 58.0, -58.0, 18.0, -18.0, 84.0, -84.0})
		{
			const FVector Wanted = Head + Down.RotateAngleAxis(Turn, FVector::UpVector) * 108.0 + FVector(0.0, 0.0, 122.0);
			const double Room = FreeWay(World, Head + FVector(0.0, 0.0, 12.0), Wanted, Ignoring) / FVector::Dist(Head, Wanted);
			const FVector Place = FMath::Lerp(Head, Wanted, FMath::Clamp(Room, 0.2, 1.0));
			const double Knees = bTwo ? FMath::PointDistToSegment(FVector(Other.X, Other.Y, 0.0), FVector(Place.X, Place.Y, 0.0), FVector(Head.X, Head.Y, 0.0)) : 1000.0;
			const bool bOther = Side != 0.0 && HataShot::SideOf(Place, {&Seen}, From) * Side < 0.0;
			const double Worth = Room * (Knees < 55.0 ? 0.35 : 1.0) * (bOther ? 0.7 : 1.0) * Unveiled(World, Veils, Place, Head, Seen, nullptr);
			if (Worth > Most + 0.05)
			{
				Most = Worth;
				Eye = Place;
			}
		}
		Look = Head + Down * 26.0 - FVector(0.0, 0.0, 12.0);
		return Most;
	}
}

void HataShot::PutAway(ACameraActor& Shot, bool bCut)
{
	Shot.SetLifeSpan(1.0f);
	UPointLightComponent* Fill = bCut ? Shot.FindComponentByClass<UPointLightComponent>() : nullptr;
	if (Fill) { Fill->SetVisibility(false); }
}

bool HataShot::Aim(ACameraActor& Shot, const FSubject& Seen, const FSubject& From, double Side)
{
	const UWorld* World = Shot.GetWorld();
	const bool bAlone = Seen == From, bThing = !Seen.Body.IsValid();
	const FVector Him = bThing ? Seen.Thing : HeadOf(*Seen.Body), Me = From.Body.IsValid() ? HeadOf(*From.Body) : From.Thing;
	FCollisionQueryParams Ignoring(SCENE_QUERY_STAT(HataShot), false);
	for (const FSubject& One : {Seen, From})
	{
		if (One.Body.IsValid()) { Ignoring.AddIgnoredActor(One.Body.Get()); }
	}

	FVector Best = Me, Look;
	if (bThing)
	{
		const double Apart = FVector::Dist2D(Him, Me);
		const auto Try = [&](EThingView View, const FSight& Sight) { return AimAtThing(*World, View, Him, Me, Seen.Away, Ignoring, Sight, Best, Look); };
		const auto Clearly = [&](EThingView View) { return Algo::AnyOf(ClearSights, [&](const FSight& Sight) { return Try(View, Sight); }); };
		const bool bBothFit = Apart < CloseThing;
		// A knot can be on the far side of its post. Only when no place shows the near side, one behind the post will do.
		const bool bFound = Apart > FarThing ? Try(EThingView::Past, AnySight)
			: (bBothFit && Clearly(EThingView::Both)) || Clearly(EThingView::Alone) || (bBothFit && Try(EThingView::Both, AnySight)) || Try(EThingView::Alone, AnySight);
		if (!bFound)
		{
			return false;
		}
	}
	else if (Seen.bLies)
	{
		if (AimDown(*World, *Seen.Body, Him, From, Side, Ignoring, Best, Look) < 0.3)
		{
			return false;
		}
	}
	else
	{
		// Somebody who has turned to go, or sinks to the ground, looks elsewhere than his feet point. Alone he is seen from where he looks.
		const FVector Face = FaceOf(*Seen.Body), Points = Seen.Body->GetActorForwardVector();
		const FVector Ahead = bAlone && Face.Size2D() > 0.45 && (Face.GetSafeNormal2D() | Points) < 0.6 ? Face.GetSafeNormal2D() : Points;
		const FVector Between = (Me - Him).GetSafeNormal2D(1.0e-4, Ahead);
		// Who sits in a hub or a room turns round to him, but a boss on his knees stays as he fell. From behind his back one would see
		// nothing but armour, so he is then shown alone, from his front.
		const bool bTurnedAway = FVector::DotProduct(Ahead.GetSafeNormal2D(1.0e-4, Between), Between) < 0.25;
		const bool bNear = !bAlone && !Seen.bFace && !Seen.bLow && !bTurnedAway && FVector::Dist2D(Him, Me) < CloseUp;
		// Somebody who sits would be hidden behind the one who stands, and so close that a hand can lie on a hand everybody who is not taller than the
		// other. And over the shoulder of somebody who lies there one sees no face.
		const double Lower = Me.Z - Him.Z;
		const bool bBoth = bNear && From.Body.IsValid() && !From.bLies && Lower < (FVector::Dist2D(Him, Me) < ArmsLength ? -20.0 : 40.0) && Lower > -LyingLower;
		const FVector Front = bNear ? Between : Ahead.GetSafeNormal2D(1.0e-4, Between);
		// Four places are tried, first over the shoulder without a spear. The one with the most room wins.
		const double Shaft = bBoth ? LongIn(*From.Body) : 0.0, First = Shaft > 0.0 ? 1.0 : -1.0;
		const double Own = bBoth ? 0.0 : LongIn(*Seen.Body);  // his own spear stands before his face for whoever looks from that side
		double Most = -1.0, MostRoom = -1.0;
		const TArray<FVeil> Veils = VeilsOf(*World, Him);
		for (const double Turn : bBoth ? TArray<double>{22.0 * First, 44.0 * First, -22.0 * First, -44.0 * First, 33.0 * First, -33.0 * First} : Seen.bFace ? TArray<double>{24.0, -24.0, 40.0, -40.0, 6.0, 56.0, -56.0} : Seen.bLow ? TArray<double>{-54.0, 54.0, -68.0, 68.0, -40.0, 40.0} : bNear ? TArray<double>{-42.0, 42.0, -65.0, 65.0, -28.0, 28.0, -54.0, 54.0} : TArray<double>{28.0, -28.0, 62.0, -62.0, 44.0, -44.0, 12.0, -12.0})
		{
			const FVector Way = Front.RotateAngleAxis(Turn, FVector::UpVector);
			const FVector Wanted = bBoth ? Me + Way * 205.0 + FVector(0.0, 0.0, 12.0) : Seen.bFace ? Him + Way * 165.0 - FVector(0.0, 0.0, 16.0) : Seen.bLow ? Him + Way * 300.0 - FVector(0.0, 0.0, 34.0) : Him + Way * (bNear ? 260.0 : 330.0) + FVector(0.0, 0.0, 22.0);
			const double Room = FreeWay(*World, Him, Wanted, Ignoring) / FVector::Dist(Him, Wanted);
			const FVector Place = FMath::Lerp(Him, Wanted, FMath::Clamp(Room, 0.2, 1.0));
			const bool bVeiled = bBoth && UpToTheCloth(*World, Me, Place) < FVector::Dist(Me, Place) - 25.0;      // nor may a curtain hide the one whose shoulder it is
			const double Free = bVeiled ? Room * 0.5 : (Shaft != 0.0 && Turn * First < 0.0) || Own * Turn > 0.0 ? Room * 0.6 : Room;      // rather a closer picture than one past the shaft
			const double Worth = Free * Unveiled(*World, Veils, Place, Him, *Seen.Body, bBoth ? From.Body.Get() : nullptr) * (Side != 0.0 && SideOf(Place, Seen, From) * Side < 0.0 ? 0.55 : 1.0);
			if (Worth > Most + 0.05)
			{
				Most = Worth;
				MostRoom = Free;
				Best = Place;
			}
		}
		if (MostRoom < 0.45)
		{
			return false;                                     // in a corner the usual view shows more
		}
		// The text covers the lower third of the picture, so the heads belong above the middle.
		Look = (bBoth ? FMath::Lerp(Him, Me, 0.3) : Him) - FVector(0.0, 0.0, Seen.bFree ? (bBoth ? 14.0 : 12.0) : bBoth ? 48.0 : Seen.bFace ? 16.0 : Seen.bLow ? 24.0 : bNear ? 28.0 : 36.0);
		if (bBoth)
		{
			// The one who stands before somebody on his knees would lose his head: then the picture looks up as far as it takes.
			const double Cut = Seen.bFree ? 6.5 : 12.6, Below = Seen.bFree ? 5.5 : 11.0;       // degrees above the middle: the edge of the picture, and where his crown belongs
			const auto Slope = [&Best](const FVector& To) { return FMath::RadiansToDegrees(FMath::Atan2(To.Z - Best.Z, FVector::Dist2D(To, Best))); };
			const double Crown = Slope(Him + FVector(0.0, 0.0, 14.0));
			if (Crown - Slope(Look) > Cut) { Look = Best + FRotator(Crown - Below, (Look - Best).Rotation().Yaw, 0.0).Vector() * 100.0; }
		}
	}
	Shot.SetActorLocationAndRotation(Best, (Look - Best).Rotation());
	if (!bThing)
	{
		LightFace(Shot, *Seen.Body, Him, Seen.bLow);
	}
	UCameraComponent* Lens = Shot.GetCameraComponent();
	Lens->SetConstraintAspectRatio(false);
	Lens->SetFieldOfView(ShotFieldOfView);
	// A soft background, so that the one who speaks stands out.
	FPostProcessSettings& Settings = Lens->PostProcessSettings;
	Settings.bOverride_DepthOfFieldFocalDistance = Settings.bOverride_DepthOfFieldFstop = Settings.bOverride_DepthOfFieldSensorWidth = true;
	Settings.DepthOfFieldFocalDistance = static_cast<float>(FMath::Min(FVector::Dist(Best, Him), 3000.0));
	Settings.DepthOfFieldFstop = bThing ? 8.0f : 2.8f;        // a thing is shown together with where it is
	Settings.DepthOfFieldSensorWidth = 36.0f;
	return true;
}
