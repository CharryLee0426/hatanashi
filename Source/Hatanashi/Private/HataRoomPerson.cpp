#include "HataRoomPerson.h"
#include "HataAnimClips.h"
#include "HataAnimInstance.h"
#include "HataAnimKit.h"
#include "HataArena.h"
#include "HataBodies.h"
#include "HataFighter.h"
#include "HataRoomActors.h"
#include "HataRoomCues.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Algo/AllOf.h"
#include "Algo/AnyOf.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr float RoomTicksPerSecond = 60.0f;
	constexpr double RoomPalm = 2.2;                    // from the root of the middle finger to what stands on an open hand
	constexpr double RoomLaneReach = 250.0;             // of the first end of a lane from its gunner; two lanes are at least four metres apart
	constexpr double RoomCloseBy = 1100.0;              // whoever is further away moves thirty times a second
	constexpr float RoomUnseen = 0.25f;                 // seconds out of the picture before he changes his place: what the camera says is a picture old when a talk cuts to another one
	constexpr double RoomElbows = 95.0;                 // so near to somebody else nobody steps into the picture
	constexpr float RoomStepSpeed = 26.0f;              // cm a second for which the loop push_step was made
	const TCHAR* const RoomGunner = TEXT("gunner");
	const TCHAR* const RoomGunStance = TEXT("gun");

	FAutoConsoleCommandWithWorldAndArgs RoomFlags(TEXT("hata.RoomFlags"), TEXT("Shows the people of this room as if these flags of the story were set as well"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arguments, UWorld* World) { AHataRoomPerson::ShowWith(World, Arguments); }));
}

AHataRoomPerson::AHataRoomPerson()
{
	PrimaryActorTick.bCanEverTick = true;
	Trunk = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Trunk"));
	Trunk->InitCapsuleSize(27.0f, 85.0f);
	Trunk->SetCollisionProfileName(TEXT("BlockAll"));
	Trunk->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);       // it would jump forward each time it passes him; he gives way instead
	Trunk->SetCanEverAffectNavigation(false);
	RootComponent = Trunk;
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Trunk);
	Body->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -85.0), FRotator(0.0, -90.0, 0.0));      // modelled facing its own +Y
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	SetCanBeDamaged(false);
}

AHataRoomPerson::FPart AHataRoomPerson::Find(const TCHAR* Name)
{
	const FString Path = FString::Printf(TEXT("/Game/Hata/Anim/A_%s.A_%s"), Name, Name);
	FPart Found{HataAnim::Find(FString(Name)), LoadObject<UAnimSequence>(nullptr, *Path)};
	Kept.Add(Found.Sequence);
	UE_CLOG(!Found.Clip || !Found.Sequence, LogHata, Error, TEXT("%s: there is no clip %s"), *GetName(), Name);
	if (Kit && Found.Clip)
	{
		Kit->Prepare(*Found.Clip);
	}
	return Found;
}

bool AHataRoomPerson::StoryAllows(const AActor* Asks, const TArray<FString>& Needs, const TArray<FString>& Blocks, const TArray<FString>& Pretended)
{
	const UGameInstance* Game = Asks->GetGameInstance();
	const UHataSession* Session = Game ? Game->GetSubsystem<UHataSession>() : nullptr;
	const auto Set = [&](const FString& Flag) { return Pretended.Contains(Flag) || (Session && Session->Profile().HasFlag(TCHAR_TO_UTF8(*Flag))); };
	return Algo::AllOf(Needs, Set) && !Algo::AnyOf(Blocks, Set);
}

void AHataRoomPerson::ShowWith(const UWorld* World, const TArray<FString>& Pretended)
{
	for (TActorIterator<AHataRoomPerson> It(World); It; ++It)
	{
		const bool bThere = It->MayBeSeen(Pretended);
		It->SetActorHiddenInGame(!bThere);
		It->SetActorTickEnabled((bThere || !It->Moment.IsEmpty()) && It->Parts[Aims].Sequence);
	}
	for (TActorIterator<AHataRoomScatter> It(World); It; ++It)
	{
		It->ShowWith(Pretended);
	}
	for (TActorIterator<AHataRoomMarch> It(World); It; ++It)
	{
		It->ShowWith(Pretended);
	}
}

bool AHataRoomPerson::MayBeSeen(const TArray<FString>& Pretended) const
{
	return StoryAllows(this, Needs, Blocks, Pretended) && (!bNotBefore || bCame) && (Returns == 0 || !Pretended.IsEmpty() || UHataRoomCues::CameBack(GetWorld()).Num() >= Returns);
}

AHataRoomPerson::FPart AHataRoomPerson::Take(UAnimSequence* Sequence, TSharedPtr<FHataAnimClip>& Clip)
{
	Clip = MakeShared<FHataAnimClip>();
	Clip->Fps = 30;
	Clip->Frames = FMath::RoundToInt32(Sequence->GetPlayLength() * Clip->Fps);
	Clip->bLoop = true;
	return {Clip.Get(), Sequence};
}

void AHataRoomPerson::BeginPlay()
{
	Super::BeginPlay();
	// Asked once, on entering: nobody appears or vanishes before one's eyes because of what is being said. Whoever depends on a flag has no trunk, so he is no obstacle either way.
	// Whoever waits for a moment asks for it in Tick, and comes where nobody looks.
	if (!MayBeSeen({}))
	{
		SetActorHiddenInGame(true);
	}
	if (bNotBefore || (Returns > 0 && IsHidden()))
	{
		Trunk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (Returns > 0 && !IsHidden())
	{
		const FHataBody* His = HataBodies::Find(UHataRoomCues::CameBack(GetWorld())[Returns - 1]);
		if (USkeletalMesh* Own = His && !His->Mesh.IsEmpty() ? LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Hata/Characters/%s.%s"), *His->Mesh, *His->Mesh)) : nullptr)
		{
			Body->SetSkeletalMeshAsset(Own);
			Body->EmptyOverrideMaterials();
		}
	}
	if (!Body->GetSkeletalMeshAsset())
	{
		SetActorTickEnabled(false);
		return;
	}
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UHataAnimInstance::StaticClass());
	Body->SetComponentTickEnabled(false);                               // Pose() does it
	if (Loop)
	{
		Parts[Aims] = Take(Loop, LoopClip);
	}
	else
	{
		const bool bGunner = Does == RoomGunner;
		Kit = MakeShared<FHataAnimKit>(*Body, bGunner ? RoomGunStance : TEXT("crowd"));
		if (bGunner)
		{
			for (const FHataAnimHeld& Held : HataAnim::Held())
			{
				if (FCString::Strcmp(Held.Style, RoomGunStance) == 0)
				{
					Kit->Adopt(Held, nullptr);
				}
			}
			const TCHAR* const Names[Acts] = {TEXT("gun_aim"), TEXT("gun_fire"), TEXT("gun_reload_1"), TEXT("gun_reload_2"), TEXT("gun_reload_3"), TEXT("gun_idle")};
			for (int32 One = 0; One < Acts; ++One)
			{
				Parts[One] = Find(Names[One]);
			}
		}
		else
		{
			Parts[Aims] = Find(*Does);
		}
	}
	if (!Alarm.IsEmpty())
	{
		Parts[Rests] = Find(*Alarm);
	}
	if ((Holds || Left) && Parts[Aims].Clip && Parts[Aims].Sequence)
	{
		TakeUp();
	}
	TInlineComponentArray<UMeshComponent*> Worn(this);
	for (UMeshComponent* Piece : Worn)
	{
		for (int32 Slot = 0; Slot < Piece->GetNumMaterials(); ++Slot)
		{
			if (const TObjectPtr<UMaterialInterface>* Sieve = GivesWay.Find(Piece->GetMaterial(Slot)))
			{
				Piece->SetMaterial(Slot, *Sieve);
			}
		}
	}
	for (const FPart& Part : Parts)
	{
		if ((&Part == Parts || Does == RoomGunner) && (!Part.Clip || !Part.Sequence))
		{
			SetActorTickEnabled(false);                                 // it has been said; he stands there as he was modelled
			return;
		}
	}
	Age = Parts[Aims].Clip->Frames * RoomTicksPerSecond / Parts[Aims].Clip->Fps * FMath::Frac(Seed * 0.618f) + 60.0f;
	Pose(0.0f);
	SetActorTickEnabled(!IsHidden() || !Moment.IsEmpty());
}

bool AHataRoomPerson::Taken() const
{
	for (TActorIterator<AHataFighter> It(GetWorld()); It; ++It)
	{
		if (!It->IsHidden() && FVector::Dist2D(It->GetActorLocation(), There.GetLocation()) < RoomElbows) { return true; }
	}
	return false;
}

// The moment is there and nobody sees it: he is at his second place.
void AHataRoomPerson::Come(float DeltaSeconds)
{
	const FVector Down(0.0, 0.0, 85.0 * GetActorScale3D().Z);
	if (!UHataRoomCues::Has(GetWorld(), Moment) || !StoryAllows(this, Needs, Blocks, {}))
	{
		return;
	}
	const bool bSeen = UHataRoomCues::InPicture(GetWorld(), There.GetLocation() - Down) || (!bNotBefore && UHataRoomCues::InPicture(GetWorld(), GetActorLocation() - Down));
	Unseen = bSeen ? 0.0f : Unseen + DeltaSeconds;
	if ((Unseen < RoomUnseen && !UHataRoomCues::AtOnce(GetWorld())) || Taken())
	{
		return;
	}
	bCame = true;
	FTransform At = There;
	At.SetScale3D(GetActorScale3D());
	SetActorTransform(At, false, nullptr, ETeleportType::TeleportPhysics);
	if (ThereLoop)
	{
		Parts[Aims] = Take(ThereLoop, ThereClip);
	}
	Act = Aims;
	bPosed = false;                                                     // nothing to blend from
	Age = Parts[Aims].Clip ? Parts[Aims].Clip->Frames * RoomTicksPerSecond / Parts[Aims].Clip->Fps * FMath::Frac(Seed * 0.618f) : 0.0f;
	if (ThereTrunk > 0.0f)
	{
		Trunk->SetCapsuleSize(ThereTrunk / GetActorScale3D().X, 85.0f);
		Trunk->SetCollisionProfileName(TEXT("BlockAll"));
		Trunk->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
	else
	{
		Trunk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	SetActorHiddenInGame(false);
	if (Parts[Aims].Clip) { Pose(0.0f); }
}

void AHataRoomPerson::GoesAlong(const FTransform& At, float Speed)
{
	SetActorTransform(At, false, nullptr, ETeleportType::TeleportPhysics);
	const bool bMoves = Speed > 0.5f && Steps;
	Pace = bMoves ? FMath::Clamp(Speed / RoomStepSpeed, 0.15f, 2.0f) : 1.0f;
	if (bMoves == bSteps)
	{
		return;
	}
	bSteps = bMoves;
	if (bSteps)
	{
		Parts[Rests] = Take(Steps, StepsClip);
	}
	Turn(bSteps ? Rests : Aims, 60.0f * FMath::Frac(Seed * 0.618f), 24.0f);
}

UStaticMeshComponent* AHataRoomPerson::Attach(UStaticMesh* Mesh, FName Bone, FName Name)
{
	UStaticMeshComponent* Held = NewObject<UStaticMeshComponent>(this, Name);
	Held->SetStaticMesh(Mesh);
	Held->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Held->SetCanEverAffectNavigation(false);
	Held->SetupAttachment(Body, Bone);
	Held->RegisterComponent();
	AddInstanceComponent(Held);
	return Held;
}

void AHataRoomPerson::TakeUp()
{
	static const FName LeftGrip(TEXT("middle_01_l")), RightGrip(TEXT("middle_01_r")), LeftHand(TEXT("hand_l")), RightHand(TEXT("hand_r"));
	if (Holds)
	{
		Age = 0.0f;
		Pose(0.0f);
		bPosed = false;                                                 // the loop itself begins anywhere, and nothing is to blend from this
		// Between both hands; on the palm of the right one if the left has something of its own.
		const FVector Right = Body->GetBoneLocation(RightGrip), Middle = (Body->GetBoneLocation(LeftGrip) + Right) * 0.5 - FVector(0.0, 0.0, Holds->GetBounds().Origin.Z);
		Attach(Holds, RightHand, TEXT("Held"))->SetWorldTransform(FTransform(GetActorRotation(), Left ? Right + FVector(0.0, 0.0, RoomPalm) : Middle, FVector(GetActorScale3D().Z)));
	}
	for (const FHataAnimHeld& Row : HataAnim::Held())
	{
		if (Left && Row.bLeft && FCString::Strcmp(Row.Style, TEXT("bow")) == 0)          // the same grip as that of the archers on their bow
		{
			Attach(Left, LeftHand, TEXT("HeldLeft"))->SetRelativeTransform(Row.At);
			break;
		}
	}
}

TArray<UMaterialInterface*> AHataRoomPerson::Looks() const
{
	TArray<UMaterialInterface*> Found;
	TInlineComponentArray<UMeshComponent*> Worn(this);
	for (const UMeshComponent* Piece : Worn)
	{
		if (Piece->IsVisible())
		{
			Found.Append(Piece->GetMaterials());
		}
	}
	return Found;
}

// --- What he hears ------------------------------------------------------------------------------------------------------------

void AHataRoomPerson::Turn(EAct Next, float From, float Blend)
{
	bSwitch |= Act != Next || Next == Fires;
	Act = Next;
	Age = From;
	NextBlend = Blend;
}

bool AHataRoomPerson::IsMine(const FVector& Muzzle) const
{
	return Does == RoomGunner && FVector::Dist2D(Muzzle, GetActorLocation()) < RoomLaneReach;
}

double AHataRoomPerson::Stand(const UWorld* World, const FVector& Muzzle, double Floor)
{
	for (TActorIterator<AHataRoomPerson> It(World); It; ++It)
	{
		if (It->IsMine(Muzzle))
		{
			return It->Body->GetComponentLocation().Z;                  // his soles; the actor itself is in the middle of the capsule
		}
	}
	return Floor;
}

void AHataRoomPerson::HearVolley(const FVector& Muzzle)
{
	if (IsMine(Muzzle))
	{
		Turn(Fires, Parts[Fires].Clip->Meet * RoomTicksPerSecond / Parts[Fires].Clip->Fps, 2.5f);         // the ball is out: straight into the kick
	}
	else if (Does != RoomGunner && StartleAge > 20.0f)
	{
		StartleAge = 0.0f;
		Startle = FMath::GetMappedRangeValueClamped(FVector2D(500.0, 3000.0), FVector2D(1.0, 0.45), FVector::Dist2D(Muzzle, GetActorLocation()));
	}
}

// He ducks when it begins and gets up again when nobody is left. While the picture is held for a talk he stays as he is.
void AHataRoomPerson::HearFight()
{
	if (Does == RoomGunner || bCame || !Parts[Rests].Clip || !Parts[Rests].Sequence || !Arena.IsValid() || !Arena->World() || Arena->Holding())
	{
		return;
	}
	const bool bFight = !Arena->Quiet() && Arena->LivingEnemies() > 0;
	if (bFight != (Act == Rests))
	{
		Turn(bFight ? Rests : Aims, 60.0f * FMath::Frac(Seed * 0.618f), 26.0f + 14.0f * FMath::Frac(Seed * 0.37f));        // not all of them at the same moment
	}
}

void AHataRoomPerson::FindArena()
{
	if (TActorIterator<AHataArena> It(GetWorld()); It)
	{
		Arena = *It;
		// The room in which one learns to count: nobody is hurt there, so the fight itself knows of no lanes.
		It->OnGoal.AddWeakLambda(this, [this](const hata::EncounterEvent& Event)
		{
			using EGoal = hata::EncounterEvent::Kind;
			if (Event.kind == EGoal::Done && Does == RoomGunner)
			{
				Turn(Rests, 0.0f, 40.0f);
			}
			if ((Event.kind != EGoal::Ignite && Event.kind != EGoal::Volley) || !Arena.IsValid() || Event.point < 0 || Event.point >= static_cast<int32>(Arena->GoalPoints().size()))
			{
				return;
			}
			const FVector Muzzle = HataUnits::ToWorld(Arena->GoalPoints()[Event.point].at, GetActorLocation().Z);
			if (Event.kind == EGoal::Volley)
			{
				HearVolley(Muzzle);
			}
			else if (IsMine(Muzzle) && Act != Aims)
			{
				Turn(Aims, 0.0f, 12.0f);
			}
		});
	}
}

void AHataRoomPerson::Listen()
{
	const hata::CombatWorld* World = Arena.IsValid() ? Arena->World() : nullptr;
	if (!World || Arena->Holding())
	{
		return;
	}
	const hata::Hazard* Lit = nullptr;
	for (const hata::Hazard& Ground : World->Hazards())
	{
		// A lane begins at the muzzles. Whoever is no gunner listens to all of them, and to the next one only when that has gone off.
		const bool bMine = Ground.def.lane && Ground.def.cause.starts_with("gensai_row") && (Does != RoomGunner || IsMine(HataUnits::ToWorld(Ground.def.from, GetActorLocation().Z)));
		Lit = bMine && (Ground.age <= Ground.def.warn || Ground.id == Lane) && (!Lit || Ground.id == Lane) ? &Ground : Lit;
	}
	if (Lane != INDEX_NONE && World->Now() >= LaneFires)                // a slow frame may see it only when it is over
	{
		HearVolley(Does == RoomGunner || !Lit ? GetActorLocation() : HataUnits::ToWorld(Lit->def.from, GetActorLocation().Z));
		Lane = INDEX_NONE;
	}
	else if (Lit && Lit->id != Lane && Lit->age <= Lit->def.warn)
	{
		Lane = Lit->id;
		LaneFires = World->Now() + Lit->def.warn - Lit->age;
		if (Does == RoomGunner && Act != Aims && Act != Fires)
		{
			Turn(Aims, 0.0f, 12.0f);
		}
	}
	else if (!Lit)
	{
		Lane = INDEX_NONE;                                              // called off
	}
	const hata::BrainMemory* Boss = Arena->BossMemory();
	if (Does == RoomGunner && Lane == INDEX_NONE && Act == Aims && Arena->Boss() && (Arena->Quiet() || (Boss && Boss->bossPhase >= 2)))
	{
		Turn(Rests, 0.0f, 40.0f);                                       // their matches are out
	}
}

// --- One frame ----------------------------------------------------------------------------------------------------------------

void AHataRoomPerson::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Ticks = FMath::Min(DeltaSeconds * RoomTicksPerSecond, 8.0f);
	if (!Moment.IsEmpty() && !bCame)
	{
		Come(DeltaSeconds);
		if (IsHidden()) { return; }
	}
	if (!Arena.IsValid() && (Search -= Ticks) <= 0.0f)
	{
		Search = 30.0f;
		FindArena();
	}
	Listen();
	HearFight();
	Age += Ticks * Pace;
	StartleAge += Ticks;
	Unposed += Ticks;
	if (Act >= Fires && Act <= Primes && Age >= Parts[Act].Clip->Frames * RoomTicksPerSecond / Parts[Act].Clip->Fps)
	{
		Turn(Act == Primes ? Aims : static_cast<EAct>(Act + 1), 0.0f, 8.0f);
	}
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	const bool bClose = Viewer && Viewer->PlayerCameraManager && FVector::DistSquared(Viewer->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) < FMath::Square(RoomCloseBy);
	if (Body->WasRecentlyRendered(0.3f) && (bClose || bSwitch || Unposed >= 1.9f))
	{
		Pose(Unposed);
	}
}

void AHataRoomPerson::Pose(float Ticks)
{
	UHataAnimInstance* Instance = Cast<UHataAnimInstance>(Body->GetAnimInstance());
	if (!Instance)
	{
		return;
	}
	if (!bPosed || Ticks > 30.0f)
	{
		Instance->Body->Reset();                                        // nobody has seen him for a while, so there is nothing to blend from
		bSwitch = false;
	}
	const FPart& Part = Parts[Act];
	const float Frame = HataAnim::FrameAt(*Part.Clip, Age);
	FHataAnimRequest& Request = Instance->Body->Request;
	Request = FHataAnimRequest();
	Request.MeshToWorld = Body->GetComponentTransform();
	Request.Ticks = FMath::Min(Ticks, 8.0f);
	Request.bFeet = false;
	Request.bSwitch = bSwitch;
	Request.BlendTicks = NextBlend;
	Request.Samples.Add({Part.Clip, Part.Sequence, Frame, 1.0f});
	if (const float Shock = StartleAge / 6.0f; Shock < 8.0f)
	{
		const double Bend = Startle * Shock * FMath::Exp(1.0f - Shock);         // the shoulders jump up and forward at once, and come down slowly
		Request.Flinch = FVector2D(11.0 * Bend, 0.0);
		Request.Look = FRotator(9.0 * Bend, 0.0, 0.0);
	}
	Body->TickAnimation(Ticks / RoomTicksPerSecond, false);
	Body->RefreshBoneTransforms();
	if (Kit)
	{
		Kit->Show(Part.Clip, Frame);
	}
	bSwitch = false;
	bPosed = true;
	Unposed = 0.0f;
}
