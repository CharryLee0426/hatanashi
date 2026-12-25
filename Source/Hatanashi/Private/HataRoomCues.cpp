#include "HataRoomCues.h"
#include "HataFlow.h"
#include "HataRoomPerson.h"
#include "HataScreens.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Algo/Count.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
	const TCHAR* const RoomOpen = TEXT("open");
	constexpr double RoomLeafReach = 330.0;               // of the men who push it, from its middle
	constexpr float RoomLeafWaits = 3.0f;                                 // seconds for his eye; whoever does not look finds it on its way
	constexpr double RoomLeafSeen = 3400.0, RoomLeafNear = 700.0;        // so far away one still sees that it opens; and so near he has it before him anyway
	constexpr float RoomPictureMargin = 5.0f;             // degrees: arms and spears are wider than the point between the feet

	// What was only pretended, for pictures and tests; it works in a world without a game as well.
	struct FRoomPretence { TWeakObjectPtr<const UWorld> World; TSet<FString> Moments; bool bAtOnce = false; };
	FRoomPretence RoomPretence;

	UHataRoomCues* RoomCuesOf(const UWorld* World)
	{
		const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
		return Game ? Game->GetSubsystem<UHataRoomCues>() : nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs RoomCue(TEXT("hata.RoomCue"), TEXT("The people and the gate of this room act as if this moment had come: quiet, open, or the id of a line. With 'now' after it they do so at once, even in the middle of the picture"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arguments, UWorld* World) { UHataRoomCues::Pretend(World, Arguments.IsEmpty() ? RoomOpen : Arguments[0], Arguments.Contains(TEXT("now"))); }));
}

void UHataRoomCues::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UHataFlow* Flow = Cast<UHataFlow>(Collection.InitializeDependency(UHataFlow::StaticClass())))
	{
		Listens = Flow->OnMilestone.AddUObject(this, &UHataRoomCues::Hear);
	}
}

void UHataRoomCues::Deinitialize()
{
	if (UHataFlow* Flow = GetGameInstance()->GetSubsystem<UHataFlow>())
	{
		Flow->OnMilestone.Remove(Listens);
	}
	Super::Deinitialize();
}

void UHataRoomCues::Hear(const TCHAR* What, const FString& Detail)
{
	const UWorld* World = GetGameInstance()->GetWorld();
	if (Here != World)
	{
		Here = World;
		Heard.Reset();
	}
	if (FCString::Strcmp(What, TEXT("line")) == 0)          // the flow says every line of a talk as it comes up
	{
		Heard.Add(Detail);
	}
	else if (FCString::Strcmp(What, TEXT("scene")) == 0)    // "<scene> <id of its first line> <n> lines": at least the first line comes up now
	{
		TArray<FString> Words;
		Detail.ParseIntoArrayWS(Words);
		if (Words.Num() > 1) { Heard.Add(Words[1]); }
	}
	else if (FCString::Strcmp(What, TEXT("quiet")) == 0 || FCString::Strcmp(What, RoomOpen) == 0)
	{
		Heard.Add(What);
	}
	else if (FCString::Strcmp(What, TEXT("door")) == 0)     // said before the rules take him there, and there they give the first of the fallen back to him
	{
		Fallen.Emplace();
		for (const std::string& Man : GetGameInstance()->GetSubsystem<UHataSession>()->Profile().run.fallen) { Fallen->Add(HataUnits::ToText(Man)); }
	}
	else if (FCString::Strcmp(What, TEXT("continue")) == 0)
	{
		Fallen.Reset();
	}
}

bool UHataRoomCues::Has(const UWorld* World, const FString& Moment)
{
	const auto In = [&Moment](const TSet<FString>& Said) { return Said.Contains(Moment) || Said.Contains(RoomOpen); };
	const UHataRoomCues* Cues = RoomCuesOf(World);
	return (Cues && Cues->Here == World && In(Cues->Heard)) || (World && RoomPretence.World == World && In(RoomPretence.Moments));
}

void UHataRoomCues::Pretend(UWorld* World, const FString& Moment, bool bAtOnce)
{
	if (RoomPretence.World != World) { RoomPretence = {World, {}}; }
	RoomPretence.Moments.Add(Moment);
	RoomPretence.bAtOnce |= bAtOnce;
}

bool UHataRoomCues::AtOnce(const UWorld* World)
{
	return World && RoomPretence.World == World && RoomPretence.bAtOnce;
}

TArray<FString> UHataRoomCues::CameBack(const UWorld* World)
{
	const UHataRoomCues* Cues = RoomCuesOf(World);
	const UHataSession* Session = Cues ? Cues->GetGameInstance()->GetSubsystem<UHataSession>() : nullptr;
	if (!Session)
	{
		return {};
	}
	const hata::Profile& Profile = Session->Profile();
	const auto Has = [](const std::vector<std::string>& List, const FString& Man) { return std::find(List.begin(), List.end(), HataUnits::ToStd(Man)) != List.end(); };
	// Whoever goes on with a saved game has not come through a door. That two came back is then only certain when more had fallen.
	if (!Cues->Fallen.IsSet())
	{
		TArray<FString> Last;
		for (size_t One = Profile.roster.size(); One-- > 0 && Last.Num() < 2 && !Profile.run.fallen.empty();) { Last.Insert(HataUnits::ToText(Profile.roster[One]), 0); }
		return Last;
	}
	return Cues->Fallen->FilterByPredicate([&](const FString& Man) { return Has(Profile.roster, Man) && !Has(Profile.run.fallen, Man); });
}

bool UHataRoomCues::Within(const FVector& Eye, const FRotator& Aim, float Fov, float Aspect, const FVector& Place)
{
	const FVector Local = Aim.UnrotateVector(Place - Eye);
	const float Wide = Fov * 0.5f, High = FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(Wide)) / FMath::Max(Aspect, 0.1f)));
	return Local.X > 0.0 && FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X))) < Wide + RoomPictureMargin
		&& FMath::Abs(FMath::RadiansToDegrees(FMath::Atan2(Local.Z, Local.X))) < High + RoomPictureMargin;
}

bool UHataRoomCues::InPicture(const UWorld* World, const FVector& Feet)
{
	const APlayerController* Viewer = World->GetFirstPlayerController();
	if (!Viewer || !Viewer->PlayerCameraManager)
	{
		return false;
	}
	const UHataScreens* Screens = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UHataScreens>() : nullptr;
	if (Screens && Screens->Darkness() > 0.99f)
	{
		return false;
	}
	FVector Eye;
	FRotator Aim;
	Viewer->PlayerCameraManager->GetCameraViewPoint(Eye, Aim);
	const float Fov = Viewer->PlayerCameraManager->GetFOVAngle();
	FVector2D Size(16.0, 9.0);
	if (const UGameViewportClient* Client = World->GetGameViewport()) { Client->GetViewportSize(Size); }
	const float Aspect = Size.X > 0.0 && Size.Y > 0.0 ? static_cast<float>(Size.X / Size.Y) : 16.0f / 9.0f;
	for (const double High : {10.0, 90.0, 175.0})
	{
		if (FVector::DistSquared(Feet, Eye) < FMath::Square(150.0) || Within(Eye, Aim, Fov, Aspect, Feet + FVector(0.0, 0.0, High))) { return true; }
	}
	return false;
}

// --- The leaf -----------------------------------------------------------------------------------------------------------------

AHataRoomLeaf::AHataRoomLeaf()
{
	PrimaryActorTick.bCanEverTick = true;
	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetCollisionProfileName(TEXT("BlockAll"));
	Leaf->SetCanEverAffectNavigation(false);
	RootComponent = Leaf;
	SetCanBeDamaged(false);
}

float AHataRoomLeaf::Opened(float Share)
{
	const float T = FMath::Clamp(Share, 0.0f, 1.0f);
	return T * T * T * (T * (6.0f * T - 15.0f) + 10.0f);
}

TArray<AHataRoomPerson*> AHataRoomLeaf::Mine() const
{
	const FVector Middle = Leaf->Bounds.Origin;
	TArray<AHataRoomPerson*> Found;
	for (TActorIterator<AHataRoomPerson> It(GetWorld()); It; ++It)
	{
		const double Far = FVector::Dist2D(It->There.GetLocation(), Middle);
		bool bMine = It->bPushes && Far < RoomLeafReach;
		for (TActorIterator<AHataRoomLeaf> Other(GetWorld()); bMine && Other; ++Other)
		{
			bMine = *Other == this || FVector::Dist2D(It->There.GetLocation(), Other->Leaf->Bounds.Origin) >= Far;
		}
		if (bMine) { Found.Add(*It); }
	}
	return Found;
}

bool AHataRoomLeaf::IsReady() const
{
	const UWorld* World = GetWorld();
	if (Moment.IsEmpty() || !UHataRoomCues::Has(World, Moment))
	{
		return false;
	}
	const TArray<AHataRoomPerson*> Pushing = Mine();
	const int32 There = Algo::CountIf(Pushing, [](const AHataRoomPerson* Man) { return Man->IsThere(); });
	return UHataRoomCues::AtOnce(World) ? There == Pushing.Num() : There * 2 >= Pushing.Num();
}

bool AHataRoomLeaf::IsSeen() const
{
	const UWorld* World = GetWorld();
	const APlayerController* Viewer = World->GetFirstPlayerController();
	const APawn* Hero = Viewer ? Viewer->GetPawn() : nullptr;
	const FVector Middle = Leaf->Bounds.Origin;
	const bool bLooks = Viewer && Viewer->PlayerCameraManager && FVector::Dist(Viewer->PlayerCameraManager->GetCameraLocation(), Middle) < RoomLeafSeen
		&& UHataRoomCues::InPicture(World, FVector(Middle.X, Middle.Y, GetActorLocation().Z));
	return bLooks || (Hero && FVector::Dist2D(Hero->GetActorLocation(), Middle) < RoomLeafNear);
}

void AHataRoomLeaf::Begin()
{
	bMoves = true;
	Shut = GetActorRotation();
	for (AHataRoomPerson* Man : Mine())
	{
		if (Man->IsThere()) { Men.Add({Man, Man->GetActorTransform().GetRelativeTransform(FTransform(Shut, GetActorLocation()))}); }
	}
}

void AHataRoomLeaf::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bMoves)
	{
		if ((Search -= DeltaSeconds) > 0.0f) { return; }
		Search = 0.2f;
		if (!IsReady()) { return; }
		if (!IsSeen() && !UHataRoomCues::AtOnce(GetWorld()) && (Waited += 0.2f) < RoomLeafWaits) { return; }
		Begin();
	}
	const float Before = Opened(Passed / Seconds);
	Passed += UHataRoomCues::AtOnce(GetWorld()) ? Seconds : DeltaSeconds;
	const float Now = Opened(Passed / Seconds);
	const FTransform Hinge(FRotator(Shut.Pitch, Shut.Yaw + Opens * Now, Shut.Roll), GetActorLocation());
	SetActorRotation(Hinge.Rotator());
	for (const FMan& Man : Men)
	{
		if (!Man.Body.IsValid()) { continue; }
		const double Way = Man.At.GetTranslation().Size2D() * FMath::DegreesToRadians(FMath::Abs(Opens) * (Now - Before));
		FTransform At = Man.At * Hinge;
		At.SetScale3D(Man.Body->GetActorScale3D());
		Man.Body->GoesAlong(At, DeltaSeconds > 0.0f ? static_cast<float>(Way) / DeltaSeconds : 0.0f);
	}
	if (Passed >= Seconds)
	{
		for (const FMan& Man : Men) { if (Man.Body.IsValid()) { Man.Body->GoesAlong(Man.Body->GetActorTransform(), 0.0f); } }
		SetActorTickEnabled(false);
	}
}
