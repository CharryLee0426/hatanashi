// The tent in which the names are sewn on: the needle in every hand that sews, the red thread from there to the cloth, the corner that he holds for her, and the curtain that somebody lifts and
// pulls shut again. What is said there and by whom stands in the data; here it hangs on the line with which it happens, as in HataFlowStaging.
#include "HataFlow.h"
#include "HataArena.h"
#include "HataBodies.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataRoomPerson.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const TCHAR* const SewsName = TEXT("embroider");             // the pose of whoever sews
	const TCHAR* const SewnCloth = TEXT("RedBannerSpread");
	const TCHAR* const DoorCloth = TEXT("RedCurtain_C");
	const TCHAR* const PressesIt = TEXT("clip:talk_presses|talk_kneel");
	const TCHAR* const RoundThing = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* const PlainStuff = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
	constexpr double NeedleLong = 6.0, NeedleThick = 0.22, ThreadThick = 0.20;       // cm
	constexpr double BesideTheStitch = 58.0;                     // so far from it he kneels
	constexpr double GathersTo = 0.34;                           // of its width: a curtain that somebody holds aside
	constexpr float LiftsIn = 0.4f, ShutsIn = 1.1f;              // seconds
	constexpr float SaysItFirst = 0.6f;                          // and then he turns round to it

	AActor* SewingThing(UWorld& Map, const FLinearColor& Colour)
	{
		UStaticMesh* Round = LoadObject<UStaticMesh>(nullptr, RoundThing);
		AStaticMeshActor* Actor = Round ? Map.SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform::Identity) : nullptr;
		if (!Actor) { return nullptr; }
		UStaticMeshComponent* Part = Actor->GetStaticMeshComponent();
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Round);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		if (UMaterialInstanceDynamic* Stuff = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, PlainStuff), Actor))
		{
			Stuff->SetVectorParameterValue(TEXT("Color"), Colour);
			Part->SetMaterial(0, Stuff);
		}
		Actor->FinishSpawning(FTransform::Identity);
		return Actor;
	}

	// From one place to the other, so thick.
	void SewingSpan(AActor* Thing, const FVector& From, const FVector& To, double Thick)
	{
		if (!Thing) { return; }
		const FVector Way = To - From;
		Thing->SetActorTransform(FTransform(FRotationMatrix::MakeFromZ(Way.GetSafeNormal(1.0e-4, FVector::UpVector)).ToQuat(), (From + To) * 0.5, FVector(Thick / 100.0, Thick / 100.0, FMath::Max(Way.Size(), 0.1) / 100.0)));
	}

	USkeletalMeshComponent* SewingSkin(const AActor& Whose)
	{
		TInlineComponentArray<USkeletalMeshComponent*> Skins(&Whose);
		for (USkeletalMeshComponent* Skin : Skins) { if (Skin->DoesSocketExist(TEXT("hand_r"))) { return Skin; } }
		return nullptr;
	}
}

// When the room is made. Whoever sews here has a needle from the beginning, also while they fight before the tent.
void UHataFlow::PrepareTent()
{
	Tent = FTent();
	for (const FStitches& One : Sewing) { for (const TWeakObjectPtr<AActor>& Thing : {One.Needle, One.Thread}) { if (Thing.IsValid()) { Thing->Destroy(); } } }
	Sewing.Reset();
	UWorld* Map = Player->GetWorld();
	TArray<AActor*> All;
	for (AHataFighter* Person : People)
	{
		const FHataBody* Body = Person ? HataBodies::Find(Person->DisplayName.ToString()) : nullptr;
		if (Body && Body->Pose == SewsName) { All.Add(Person); Tent.Sews = Person; }
	}
	if (All.IsEmpty()) { return; }
	for (TActorIterator<AHataRoomPerson> It(Map); It; ++It) { if (It->Does == SewsName) { All.Add(*It); } }
	for (AActor* Who : All)
	{
		USkeletalMeshComponent* Skin = SewingSkin(*Who);
		if (!Skin) { continue; }
		FStitches& One = Sewing.AddDefaulted_GetRef();
		One.Skin = Skin;
		One.Needle = SewingThing(*Map, FLinearColor(0.62f, 0.62f, 0.60f));
		One.Thread = SewingThing(*Map, FLinearColor(0.42f, 0.015f, 0.012f));
		One.Whose = Who;
	}
	FPiece Cloth;
	if (Tent.Sews.IsValid() && FindPiece(SewnCloth, Tent.Sews->Feet(), Cloth))
	{
		// He is to kneel at the side of the cloth that is nearest to where she sews, across from nobody and beside her.
		const FBox Box = Cloth.Part->GetStaticMesh()->GetBoundingBox().TransformBy(Cloth.Where);
		const FVector Faces = Tent.Sews->GetActorForwardVector().GetSafeNormal2D(), Right = Faces.RotateAngleAxis(90.0, FVector::UpVector);
		Tent.Stitch = Tent.Sews->Feet() + Faces * 52.0 + Right * 6.0 + FVector(0.0, 0.0, 3.0);       // no trace: it would meet whoever sits there
		const auto Beyond = [&](const FVector& Way) { return FMath::Abs(Way.X) > FMath::Abs(Way.Y) ? (Way.X > 0.0 ? Box.Max.X - Tent.Stitch.X : Tent.Stitch.X - Box.Min.X) : Way.Y > 0.0 ? Box.Max.Y - Tent.Stitch.Y : Tent.Stitch.Y - Box.Min.Y; };
		Tent.Along = Beyond(Right) < Beyond(-Right) ? Right : -Right;
		Tent.Across = Faces;
		UE_LOG(LogHata, Verbose, TEXT("tent: cloth %s, stitch %s, he kneels at %s"), *Box.ToString(), *Tent.Stitch.ToString(), *(Tent.Stitch + Tent.Along * BesideTheStitch).ToString());
	}
}

void UHataFlow::TickTent(float DeltaSeconds)
{
	for (FStitches& One : Sewing)
	{
		const USkeletalMeshComponent* Skin = One.Skin.Get();
		if (!Skin || !One.Whose.IsValid()) { continue; }
		const FVector Hand = Skin->GetSocketLocation(TEXT("hand_r")), Knuckles = Skin->DoesSocketExist(TEXT("index_02_r")) ? Skin->GetSocketLocation(TEXT("index_02_r")) : Hand;
		const FVector Tip = Skin->DoesSocketExist(TEXT("index_03_r")) ? Skin->GetSocketLocation(TEXT("index_03_r")) : Knuckles + (Knuckles - Hand).GetSafeNormal() * 3.0;
		// The place where the thread comes out of the cloth is before her, and moves on a little with every stitch.
		if (One.Stitch.IsZero() || Tip.Z < One.Low) { One.Stitch = FVector(Tip.X, Tip.Y, 0.0) + Skin->GetComponentQuat().RotateVector(FVector(0.0, 5.0, 0.0)); One.Low = Tip.Z; }
		const FVector From(One.Stitch.X, One.Stitch.Y, One.Whose->GetActorLocation().Z - One.Whose->GetSimpleCollisionHalfHeight() + 1.5);
		const FVector Points = ((From - Tip).GetSafeNormal(1.0e-4, -FVector::UpVector) + (Tip - Knuckles).GetSafeNormal() * 0.8).GetSafeNormal();
		const bool bSeen = !One.Whose->IsHidden();
		for (const TWeakObjectPtr<AActor>& Thing : {One.Needle, One.Thread}) { if (Thing.IsValid()) { Thing->SetActorHiddenInGame(!bSeen); } }
		SewingSpan(One.Needle.Get(), Tip - Points * NeedleLong * 0.25, Tip + Points * NeedleLong * 0.75, NeedleThick);
		SewingSpan(One.Thread.Get(), Tip - Points * NeedleLong * 0.25, One.bBitten ? Tip - Points * NeedleLong * 0.25 + FVector(0.0, 0.0, -9.0) : From, ThreadThick);
	}
	if (AActor* Curtain = Tent.Curtain.Get(); Curtain && Tent.Drawn != Tent.DrawnTo)
	{
		Tent.Drawn = FMath::FInterpConstantTo(Tent.Drawn, Tent.DrawnTo, DeltaSeconds, 1.0f / (Tent.DrawnTo > Tent.Drawn ? LiftsIn : ShutsIn));
		const float Eased = FMath::SmoothStep(0.0f, 1.0f, Tent.Drawn);
		// It hangs in rings, and is pushed together towards the side that is farther from him who comes in.
		const FBox Box = Cast<AStaticMeshActor>(Curtain)->GetStaticMeshComponent()->GetStaticMesh()->GetBoundingBox();
		const bool bWideX = Box.GetSize().X > Box.GetSize().Y;
		FVector Scale = Tent.Hangs.GetScale3D(), Fixed = FVector::ZeroVector;
		const double Wide = FMath::Lerp(1.0, GathersTo, static_cast<double>(Eased));
		(bWideX ? Fixed.X : Fixed.Y) = (bWideX ? (Tent.bFarEnd ? Box.Max.X : Box.Min.X) : (Tent.bFarEnd ? Box.Max.Y : Box.Min.Y));
		const FVector Holds = Tent.Hangs.TransformPosition(Fixed);
		(bWideX ? Scale.X : Scale.Y) *= Wide;
		FTransform Drawn(Tent.Hangs.GetRotation(), Tent.Hangs.GetLocation(), Scale);
		Drawn.AddToTranslation(Holds - Drawn.TransformPosition(Fixed));
		Curtain->SetActorTransform(Drawn);
	}
	if (AHataFighter* Him = Tent.Shuts.Get(); Him && Ask == EAsk::Dialogue)
	{
		Him->SetActorRotation(FMath::RInterpConstantTo(Him->GetActorRotation(), FRotator(0.0, Tent.ShutsYaw, 0.0), DeltaSeconds, 260.0f));
	}
}

// Across the cloth, from as high as somebody who stands: their two faces, their hands, and what she sews. Nearer: 1 for both, less for the hands.
void UHataFlow::SeesTheWork(double Nearer)
{
	if (!Tent.Sews.IsValid() || Tent.Stitch.IsZero()) { return; }
	const FVector Middle = Tent.Stitch + Tent.Along * 10.0;
	const FVector From = (Tent.Across * 330.0 - Tent.Along * 45.0) * Nearer;
	const double High = 95.0 + 60.0 * Nearer;
	// What she sews lies a little below the middle of the picture: under that comes the text.
	const FRotator Way(-(FMath::RadiansToDegrees(FMath::Atan2(High, From.Size2D())) - 1.5), (-From).Rotation().Yaw, 0.0);
	const FVector Eye = Middle + From + FVector(0.0, 0.0, High);
	LookFrom(Eye, Eye + Way.Vector() * 300.0, 60.0f);
	bSeenSo = true;
}

void UHataFlow::AtTheWork() { SeesTheWork(1.0); }

// He has laid his sword on the ground, squats at the corner and holds it down with both hands. The thread goes by his fingers.
void UHataFlow::HoldsTheCloth()
{
	if (!TalkPartner.IsValid()) { return; }
	if (Tent.Sews != TalkPartner || Tent.Stitch.IsZero())
	{
		WalkOver(*TalkPartner);
		Player->Visual->Kneels(true);
		return;
	}
	const FVector Corner = Tent.Stitch + Tent.Along * BesideTheStitch;
	Fight->PutPlayer(FVector(Corner.X, Corner.Y, Tent.Sews->Feet().Z), (-Tent.Along).Rotation().Yaw);
	Fight->Calm(true);
	Player->Visual->Kneels(true, true);
	Fight->Acts(PressesIt);
	Say(TEXT("holds the cloth"));
	SeesTheWork(0.86);
}

void UHataFlow::SheBitesItOff()
{
	if (!Tent.Sews.IsValid()) { return; }
	After(1.4f, [this] { for (FStitches& One : Sewing) { One.bBitten |= One.Whose == Tent.Sews.Get(); } });
	HataShot::FSubject Her{Tent.Sews.Get()};
	Her.bFace = true;
	bSeenSo = Cut(Her, Her);
}

void UHataFlow::SmoothsIt() { SeesTheWork(0.72); }

void UHataFlow::LetsTheClothGo()
{
	Fight->Acts(FString());
	Player->Visual->Kneels(false);
}

// One hears him, and then one sees the curtain fly.
void UHataFlow::LiftsTheCurtain()
{
	const AHataFighter* Comes = Staged < Spoken.size() ? SpeakerHere({Spoken[Staged]}) : nullptr;
	FPiece Cloth;
	if (!Comes) { return; }
	if (!Tent.Curtain.IsValid())
	{
		if (!FindPiece(DoorCloth, Comes->Feet(), Cloth) || FVector::Dist2D(Cloth.Where.GetLocation(), Comes->Feet()) > 400.0) { return; }
		Tent.Hangs = Cloth.Where;
		Tent.Curtain = TakeOut(Cloth);
		if (!Tent.Curtain.IsValid()) { return; }
		const FBox Box = Cloth.Part->GetStaticMesh()->GetBoundingBox();
		const bool bWideX = Box.GetSize().X > Box.GetSize().Y;
		const FVector Low = Cloth.Where.TransformPosition(bWideX ? FVector(Box.Min.X, 0.0, 0.0) : FVector(0.0, Box.Min.Y, 0.0)), High = Cloth.Where.TransformPosition(bWideX ? FVector(Box.Max.X, 0.0, 0.0) : FVector(0.0, Box.Max.Y, 0.0));
		Tent.bFarEnd = FVector::Dist2D(High, Comes->Feet()) > FVector::Dist2D(Low, Comes->Feet());
		Tent.ShutsYaw = ((Low + High) * 0.5 - Comes->Feet()).Rotation().Yaw;
	}
	Tent.DrawnTo = 1.0f;
	Say(TEXT("curtain"), TEXT("lifted"));
}

// "Close it, it is draughty." He turns round and does it.
void UHataFlow::PullsItShut()
{
	AHataFighter* Him = Staged < Spoken.size() ? SpeakerHere({Spoken[Staged]}) : nullptr;
	LetsTheClothGo();
	if (!Him || !Tent.Curtain.IsValid()) { return; }
	const std::string Line = Spoken[Staged]->id;
	if (Ask != EAsk::Dialogue) { Tent.DrawnTo = 0.0f; return; }
	After(SaysItFirst, [this, Him = TWeakObjectPtr<AHataFighter>(Him), Line]
	{
		Tent.DrawnTo = 0.0f;
		if (Ask == EAsk::Dialogue && SpokenNow < static_cast<int32>(Spoken.size()) && Spoken[SpokenNow]->id == Line) { Tent.Shuts = Him; }
		Say(TEXT("curtain"), TEXT("shut"));
	});
}
