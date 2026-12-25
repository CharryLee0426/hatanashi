#include "HataAnimKit.h"
#include "HataAnimClips.h"
#include "HataBodies.h"
#include "Hatanashi.h"
#include "Algo/AnyOf.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Misc/PackageName.h"

namespace
{
	FName KitBone(const FHataAnimHeld& Row)
	{
		return FCString::Strcmp(Row.Bone, TEXT("root")) == 0 ? NAME_None : FName(Row.Bone);
	}

	constexpr float ComesBack = 9.0f;                // ticks, see Return
	constexpr float GoesBack = 11.0f;                // ticks from his hand to his back: the way is longer, and a pole has two ends
	constexpr float SlidesBack = 12.0f;              // ticks, see Slide

	bool InHand(const FHataAnimHeld& Row)
	{
		return FCString::Strncmp(Row.Bone, TEXT("hand_"), 5) == 0;
	}
}

UStaticMesh* FHataAnimKit::Mesh(const FString& Name)
{
	for (const FString& One : {Name, HataBodies::PropFor(Name)})
	{
		for (const TCHAR* Folder : {TEXT("Props"), TEXT("Environment"), TEXT("Maps/Kit/Meshes")})           // a stand-in may be part of a room, and Higaki's banner is
		{
			const FString Package = FString::Printf(TEXT("/Game/Hata/%s/%s"), Folder, *One);
			if (UStaticMesh* Found = !One.IsEmpty() && FPackageName::DoesPackageExist(Package) ? LoadObject<UStaticMesh>(nullptr, *(Package + TEXT(".") + One)) : nullptr)
			{
				return Found;
			}
		}
	}
	return nullptr;
}

FHataAnimKit::FHataAnimKit(USkeletalMeshComponent& InBody, const FString& Stance) : Body(&InBody)
{
	const FString Worn = Stance + TEXT(".worn");
	for (const FHataAnimHeld& Row : HataAnim::Held())
	{
		if (Worn == Row.Style)
		{
			FThing& It = Thing(Row);
			It.Usual = &Row;
			Place(It, &Row, 0.0f);
			bActs = true;
		}
	}
}

FHataAnimKit::FThing& FHataAnimKit::Thing(const FHataAnimHeld& Row)
{
	if (FThing* Known = Things.FindByPredicate([&Row](const FThing& One) { return One.Is(Row); }))
	{
		return *Known;
	}
	FThing& Made = Things.AddDefaulted_GetRef();
	Made.Name = Row.Mesh;
	Made.Which = Row.Which;
	Made.bOurs = true;
	UStaticMesh* Asset = Mesh(Row.Mesh);
	UE_CLOG(!Asset, LogHata, Warning, TEXT("The mesh %s is missing, and nothing stands in for it"), Row.Mesh);
	if (Asset && Body.IsValid())
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Body->GetOwner(), NAME_None, RF_Transient);
		Piece->SetStaticMesh(Asset);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetVisibility(false);
		Piece->SetupAttachment(Body.Get(), KitBone(Row));
		Piece->RegisterComponent();
		Made.Piece = Piece;
	}
	return Made;
}

void FHataAnimKit::Adopt(const FHataAnimHeld& Row, UStaticMeshComponent* Piece)
{
	if (!Piece)
	{
		FThing& It = Thing(Row);                     // nobody could make it from the usual folder
		It.Usual = &Row;
		bActs = true;
	}
	else if (!Things.ContainsByPredicate([&Row](const FThing& One) { return One.Is(Row); }))
	{
		FThing& It = Things.AddDefaulted_GetRef();
		It.Name = Row.Mesh;
		It.Which = Row.Which;
		It.Piece = Piece;
		It.Usual = It.Now = &Row;
	}
}

void FHataAnimKit::Wear(const FHataAnimHeld& Row, UStaticMeshComponent& Piece)
{
	Adopt(Row, &Piece);
	if (FThing* It = Things.FindByPredicate([&Row](const FThing& One) { return One.Is(Row); }))
	{
		It->bWorn = true;
	}
}

void FHataAnimKit::Keeps(const TCHAR* Name, bool bOn)
{
	for (FThing& Thing : Things)
	{
		Thing.bAway = Thing.bWorn && Thing.Name == Name ? !bOn : Thing.bAway;
		bActs |= Thing.bAway;
	}
}

void FHataAnimKit::From(const TCHAR* Name, const FTransform& World, float Ticks)
{
	if (FThing* It = Things.FindByPredicate([Name](const FThing& One) { return One.Name == Name; }))
	{
		It->Left = World;
		It->Back = It->BackFor = Ticks;
		It->bFlies = true;
		It->bGently = false;
		It->Seen = World;
	}
}

void FHataAnimKit::Prepare(const FHataAnimClip& Clip)
{
	for (const FHataAnimHeld* Row : HataAnim::HeldIn(Clip))
	{
		Thing(*Row);
		bActs = true;
	}
}

void FHataAnimKit::Place(FThing& Thing, const FHataAnimHeld* Row, float Frame) const
{
	UStaticMeshComponent* Piece = Thing.Piece.Get();
	Thing.Now = Row;
	if (!Piece || !Body.IsValid())
	{
		return;
	}
	Piece->SetVisibility(Row != nullptr);
	if (!Row)
	{
		return;
	}
	const FName Bone = KitBone(*Row);
	if (Piece->GetAttachSocketName() != Bone || Piece->GetAttachParent() != Body.Get())
	{
		Piece->AttachToComponent(Body.Get(), FAttachmentTransformRules::KeepRelativeTransform, Bone);
	}
	const float Share = Row->Last > Row->First ? FMath::Clamp((Frame - Row->First) / (Row->Last - Row->First), 0.0f, 1.0f) : 0.0f;
	FTransform At = Row->At;
	At.AddToTranslation(At.GetRotation().RotateVector(FVector(Row->Run * Share + Thing.Slid * FMath::SmoothStep(0.0f, SlidesBack, Thing.Slides), 0.0, 0.0)));
	if (Row->GrowsFor != 0)
	{
		const float Since = Row->GrowsFor > 0 ? Frame - Row->First : Row->Last - Frame;
		const float Length = FMath::Lerp(Row->Grows, 1.0f, FMath::Clamp(Since / FMath::Abs(Row->GrowsFor), 0.0f, 1.0f));
		const double Shift = Row->GrowsFrom * (1.0 - Length);
		At.AddToTranslation(At.GetRotation().RotateVector(Row->bGrowsAhead ? FVector(Shift, 0.0, 0.0) : FVector(0.0, 0.0, Shift)));
		At.SetScale3D(At.GetScale3D() * FVector(Length, 1.0, Row->bGrowsAhead ? 1.0f : Length));       // the cloth falls open with it
	}
	if (Row->Hop > 0.0f)
	{
		FTransform World = At * Body->GetSocketTransform(Bone);
		World.AddToTranslation(FVector(0.0, 0.0, 4.0 * Row->Hop * Share * (1.0 - Share) * Body->GetComponentScale().Z));
		Piece->SetWorldTransform(World);
		return;
	}
	Piece->SetRelativeTransform(At);
}

void FHataAnimKit::Gives(const FString& Name)
{
	Given.Add(Name);
	bActs = true;
}

void FHataAnimKit::Leaves(const FString& Name) { Left.Add(Name); }

UStaticMeshComponent* FHataAnimKit::Grasped(const FString& Name, const FHataAnimHeld*& OutRow) const
{
	const FThing* It = Things.FindByPredicate([&Name](const FThing& One) { return One.Name == Name && One.Now && InHand(*One.Now) && One.Piece.IsValid(); });
	OutRow = It ? It->Now : nullptr;
	return It && It->Piece->IsVisible() ? It->Piece.Get() : nullptr;
}

UStaticMeshComponent* FHataAnimKit::LetsFall(const FString& Name)
{
	FThing* It = Things.FindByPredicate([&Name](const FThing& One) { return One.Name == Name && One.Now && InHand(*One.Now); });
	UStaticMeshComponent* Piece = It ? It->Piece.Get() : nullptr;
	if (Piece)
	{
		Piece->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		It->Piece = nullptr;
		It->Now = nullptr;
	}
	return Piece;
}

UStaticMeshComponent* FHataAnimKit::Dropped()
{
	UStaticMeshComponent* Piece = Lost.Get();
	Lost = nullptr;
	return Piece;
}

void FHataAnimKit::Lying(TArray<TObjectPtr<UStaticMeshComponent>>& Out)
{
	for (const TWeakObjectPtr<UStaticMeshComponent>& Piece : Laid)
	{
		if (Piece.IsValid())
		{
			Out.Add(Piece.Get());
		}
	}
	Laid.Reset();
}

void FHataAnimKit::Show(const FHataAnimClip* Clip, float Frame, float Ticks)
{
	if (!bActs)
	{
		return;
	}
	constexpr float Fetch = 26.0f;                   // ticks
	Rows = Clip ? HataAnim::HeldIn(*Clip) : TConstArrayView<const FHataAnimHeld*>();
	for (FThing& Thing : Things)
	{
		// What he has thrown is not back in his hand on the tick on which the core lets him go: he takes the next one out on his way.
		Thing.Gone = Thing.bWorn ? 0.0f : !Rows.IsEmpty() ? (Thing.Usual && !Thing.Now ? Fetch : 0.0f) : FMath::Max(Thing.Gone - Ticks, 0.0f);
		const bool bUntold = Rows.IsEmpty() || (Thing.bWorn && !Algo::AnyOf(Rows, [&Thing](const FHataAnimHeld* One) { return Thing.Is(*One); }));
		const FHataAnimHeld* Row = bUntold && !Thing.bAway && Thing.Gone <= 0.0f ? Thing.Usual : nullptr;
		for (const FHataAnimHeld* One : Rows)
		{
			Row = !Row && Thing.Is(*One) && Frame >= One->First && Frame < One->Last + 1 ? One : Row;
		}
		Row = Given.Contains(Thing.Name) ? nullptr : Row;
		if (!Row && Thing.Now && Left.Contains(Thing.Name) && (KitBone(*Thing.Now).IsNone() || InHand(*Thing.Now)) && Thing.Piece.IsValid())
		{
			Thing.Piece->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			if (InHand(*Thing.Now))
			{
				Thing.Piece->SetWorldTransform(Thing.Seen);      // the blow has moved the hand already
				Lost = Thing.Piece;
			}
			else
			{
				Laid.Add(Thing.Piece);
			}
			Thing.Piece = nullptr;                   // and nobody moves it any more
			Thing.Now = nullptr;
			continue;
		}
		if (Row || Thing.Now)
		{
			Return(Thing, Row, Ticks);
			Slide(Thing, Row, Ticks);
			Place(Thing, Row, Frame);
			if (UStaticMeshComponent* Piece = Thing.Back > 0.0f ? Thing.Piece.Get() : nullptr)
			{
				const float Part = 1.0f - Thing.Back / Thing.BackFor, Share = Thing.bGently ? FMath::SmoothStep(0.0f, 1.0f, Part) : Thing.bFlies ? Part : FMath::Square(Part);
				const FTransform To = Piece->GetComponentTransform();
				FTransform World;
				World.Blend(Thing.Left, To, Share);
				if (Thing.bGently || Thing.bFlies)
				{
					// His back turns away under it while it comes: the shorter way round may become the longer one, and it goes on the way that it went.
					const FQuat From = Thing.Left.GetRotation(), One = FQuat::SlerpFullPath(From, To.GetRotation(), Share), Other = FQuat::SlerpFullPath(From, To.GetRotation() * -1.0, Share);
					World.SetRotation(One.AngularDistance(Thing.Seen.GetRotation()) < Other.AngularDistance(Thing.Seen.GetRotation()) ? One : Other);
				}
				Piece->SetWorldTransform(World);
			}
			Thing.Seen = Thing.Piece.IsValid() ? Thing.Piece->GetComponentTransform() : Thing.Seen;
		}
	}
}

// She has stuck her second sword into the ground, and a blow throws her out of what she was doing with the empty hand: it does not jump there. Nor does
// Sakichi's banner jump out of his hand on to his back.
void FHataAnimKit::Return(FThing& Thing, const FHataAnimHeld* Row, float Ticks) const
{
	const UStaticMeshComponent* Piece = Thing.Piece.Get();
	Thing.Back = FMath::Max(Thing.Back - Ticks, 0.0f);
	// Nor does the sword of the lord, who draws it while the spear falls and is kept from it.
	const bool bTakesUp = Row && (Thing.Which > 0 || !Left.IsEmpty()) && Thing.Now && !InHand(*Thing.Now) && InHand(*Row), bPutsAway = Row && Thing.bWorn && Row == Thing.Usual && Thing.Now && InHand(*Thing.Now);
	if (Piece && (bTakesUp || bPutsAway) && FCString::Strcmp(Thing.Now->Style, Row->Style) != 0)
	{
		// What he puts away comes from where it was seen last: the blow has moved the hand with it already.
		Thing.Left = bPutsAway ? Thing.Seen : Piece->GetComponentTransform();
		Thing.Back = Thing.BackFor = bPutsAway ? GoesBack : ComesBack;
		Thing.bFlies = false;
		Thing.bGently = bPutsAway;
	}
}

// The monk has both hands at the end of his shaft when his second sweep does not come, or a blow meets him there: it runs back through his fist, and does not jump.
void FHataAnimKit::Slide(FThing& Thing, const FHataAnimHeld* Row, float Ticks)
{
	const UStaticMeshComponent* Piece = Thing.Piece.Get();
	Thing.Slides = Row == Thing.Now ? FMath::Max(Thing.Slides - Ticks, 0.0f) : 0.0f;
	if (Piece && Row && Row == Thing.Usual && Thing.Now && Row != Thing.Now && InHand(*Row) && Thing.Back <= 0.0f && FCString::Strcmp(Thing.Now->Bone, Row->Bone) == 0)
	{
		const FTransform Was = Piece->GetRelativeTransform();
		const FVector Way = Row->At.GetRotation().UnrotateVector(Was.GetLocation() - Row->At.GetLocation());
		if (Row->At.GetRotation().AngularDistance(Was.GetRotation()) < 0.05 && FVector2D(Way.Y, Way.Z).Size() < 1.0 && FMath::Abs(Way.X) > 4.0)
		{
			Thing.Slid = Way.X;
			Thing.Slides = SlidesBack;
		}
	}
}

bool FHataAnimKit::FThing::Is(const FHataAnimHeld& Row) const
{
	return Which == Row.Which && Name == Row.Mesh;
}

bool FHataAnimKit::Line(FVector& OutGrip, FVector& OutTip) const
{
	for (const FHataAnimHeld* Row : Rows)
	{
		if (const FThing* It = InHand(*Row) ? Things.FindByPredicate([Row](const FThing& One) { return One.Now == Row && One.Piece.IsValid(); }) : nullptr)
		{
			const FTransform& At = It->Piece->GetComponentTransform();
			OutGrip = At.TransformPosition(FVector(Row->Grip, 0.0, -Row->Under));
			OutTip = At.TransformPosition(FVector(Row->Tip, 0.0, -Row->Under));
			return true;
		}
	}
	return false;
}

UStaticMeshComponent* FHataAnimKit::Seen(const FString& Name) const
{
	const FThing* It = Things.FindByPredicate([&Name](const FThing& One) { return One.Name == Name && (One.Now || !One.bOurs); });
	UStaticMeshComponent* Piece = It ? It->Piece.Get() : nullptr;
	return Piece && Piece->IsVisible() ? Piece : nullptr;
}

void FHataAnimKit::Clear()
{
	for (const FThing& Thing : Things)
	{
		if (UStaticMeshComponent* Piece = Thing.bOurs ? Thing.Piece.Get() : nullptr)
		{
			Piece->DestroyComponent();
		}
	}
	Things.Reset();
	Given.Reset();
	Left.Reset();
	for (const TWeakObjectPtr<UStaticMeshComponent>& Piece : Laid)
	{
		if (Piece.IsValid())
		{
			Piece->DestroyComponent();
		}
	}
	Laid.Reset();
	Rows = {};
	bActs = false;
}
