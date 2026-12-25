#include "HataViewCheck.h"
#include "Hatanashi.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataFighterVisual.h"
#include "HataFlow.h"
#include "HataScreens.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Async/Async.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogHataView, Log, All);

namespace
{
	constexpr double ViewShape = 9.0 / 16.0;                 // of the picture, whatever the window has, and without a window
	constexpr double ViewChest = 15.0;                       // centimetres: the radius of the disc on his chest that has to be seen
	constexpr double ViewNear = 2.5;                         // metres
	constexpr double ViewCounts = 14.0;                      // metres within which another enemy counts: as far as he can lock on
	constexpr int64 ViewSettles = 200;                       // steps before a picture from which on the world is drawn
	constexpr double ViewStrays = 0.02;                      // metres by which he may stand elsewhere than on the tape
	constexpr double ViewSieve = 0.18;                       // what the sieve of build_rooms.py leaves of a thing between the camera and a fighter
	const TCHAR* const ViewRolled = TEXT("SM_BannerRolled_A");

	struct FViewSolid { FVector A = FVector::ZeroVector, B = FVector::ZeroVector; double Radius = 0.0; };
	struct FViewLimb { const TCHAR* From; const TCHAR* To; double Radius; };
	// A man in armour, as wide as he is from behind.
	const FViewLimb ViewLimbs[] = {
		{TEXT("pelvis"), TEXT("spine_02"), 17.0}, {TEXT("spine_02"), TEXT("spine_03"), 19.0}, {TEXT("spine_03"), TEXT("neck_01"), 16.0}, {TEXT("neck_01"), TEXT("head"), 11.0}, {TEXT("head"), TEXT("head"), 14.0},
		{TEXT("upperarm_l"), TEXT("lowerarm_l"), 9.0}, {TEXT("upperarm_r"), TEXT("lowerarm_r"), 9.0}, {TEXT("lowerarm_l"), TEXT("hand_l"), 6.0}, {TEXT("lowerarm_r"), TEXT("hand_r"), 6.0},
		{TEXT("thigh_l"), TEXT("calf_l"), 10.0}, {TEXT("thigh_r"), TEXT("calf_r"), 10.0}, {TEXT("calf_l"), TEXT("foot_l"), 7.0}, {TEXT("calf_r"), TEXT("foot_r"), 7.0},
	};

	const USkeletalMeshComponent* ViewBody(const AHataFighter& Who)
	{
		TInlineComponentArray<USkeletalMeshComponent*> All(&Who);
		for (const USkeletalMeshComponent* One : All) { if (One->DoesSocketExist(TEXT("spine_03"))) { return One; } }
		return nullptr;
	}

	void AddBody(const AHataFighter& Who, TArray<FViewSolid>& To)
	{
		if (const USkeletalMeshComponent* Body = ViewBody(Who); Body && Body->IsVisible())
		{
			for (const FViewLimb& Limb : ViewLimbs) { To.Add({Body->GetSocketLocation(Limb.From), Body->GetSocketLocation(Limb.To), Limb.Radius}); }
		}
	}

	bool Hides(const TArray<FViewSolid>& Solids, const FVector& Eye, const FVector& Point)
	{
		for (const FViewSolid& One : Solids)
		{
			FVector OnRay, OnSolid;
			FMath::SegmentDistToSegmentSafe(Eye, Point, One.A, One.B, OnRay, OnSolid);
			if (FVector::DistSquared(OnRay, OnSolid) < FMath::Square(One.Radius)) { return true; }
		}
		return false;
	}

	int64 StepKey(int32 Arena, int64 Step) { return static_cast<int64>(Arena) * 10000000 + Step; }
}

bool UHataViewCheck::ShouldCreateSubsystem(UObject* Outer) const
{
	FString Any;
	const TCHAR* const Line = FCommandLine::Get();
	return Super::ShouldCreateSubsystem(Outer) && (FParse::Value(Line, TEXT("-HataViewCheck="), Any) || FParse::Value(Line, TEXT("-HataViewKeep="), Any) || FParse::Value(Line, TEXT("-HataViewPlay="), Any));
}

UHataViewCheck* UHataViewCheck::Of(const AActor& Who)
{
	const UGameInstance* Game = Who.GetGameInstance();
	return Game ? Game->GetSubsystem<UHataViewCheck>() : nullptr;
}

bool UHataViewCheck::Draws(const UGameInstance& Game)
{
	const UHataViewCheck* Check = Game.GetSubsystem<UHataViewCheck>();
	return Check && Check->Due(ViewSettles);
}

void UHataViewCheck::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UHataSession>();
	Collection.InitializeDependency<UHataFlow>();
	FString File, Asked;
	TArray<FString> Parts;
	FParse::Value(FCommandLine::Get(), TEXT("-HataViewShots="), Asked);
	Asked.ParseIntoArray(Parts, TEXT("+"));
	for (const FString& One : Parts)
	{
		FString Which, Range, From, To;
		if (One.Split(TEXT(":"), &Which, &Range) && Range.Split(TEXT("-"), &From, &To)) { Shots.Add({FCString::Atoi(*Which), FCString::Atoi64(*From), FCString::Atoi64(*To)}); }
	}
	if (!Shots.IsEmpty()) { UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &UHataViewCheck::Keep); }
	FParse::Value(FCommandLine::Get(), TEXT("-HataViewCheck="), Name);
	FParse::Value(FCommandLine::Get(), TEXT("-HataViewKeep="), Kept);
	bPlays = FParse::Value(FCommandLine::Get(), TEXT("-HataViewPlay="), File);
	if (bPlays) { Read(File); }
	Begins = FCoreDelegates::OnBeginFrame.AddWeakLambda(this, [this]                         // as UHataMovie counts: picture Frame / 2 - 1 of its film
	{
		++Frame;
		if (Due(1)) { FScreenshotRequest::RequestScreenshot(true); }
	});
	Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UHataViewCheck::Look));
}

void UHataViewCheck::Deinitialize()
{
	FTSTicker::RemoveTicker(Ticker);
	FCoreDelegates::OnBeginFrame.Remove(Begins);
	UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
	if (!Kept.IsEmpty())
	{
		UE_LOG(LogHataView, Display, TEXT("HATA_VIEW KEPT %d steps, %s"), Written.Num(), FFileHelper::SaveStringArrayToFile(Written, *Kept) ? TEXT("written") : TEXT("NOT written"));
	}
	if (!Name.IsEmpty())
	{
		FRoom All;
		const auto Say = [](const FString& Where, const FRoom& One)
		{
			const auto Share = [](int32 Part, int32 Of) { return Of > 0 ? 100.0 * Part / Of : 0.0; };
			UE_LOG(LogHataView, Display, TEXT("HATA_VIEW %s: %d pictures, his chest hidden in %.1f%% (by the banner alone in %.1f%%), outside in %.1f%%; nearer than %.1f m %d, hidden %.1f%%; broken %d, hidden %.1f%%; of the others outside %.1f%%, of those who strike %.1f%%"),
				*Where, One.Pictures, Share(One.Hidden, One.Pictures), Share(One.Banner, One.Pictures), Share(One.Outside, One.Pictures), ViewNear, One.Near, Share(One.NearHidden, One.Near), One.Broken, Share(One.BrokenHidden, One.Broken), Share(One.MenOut, One.Men), Share(One.BlowsOut, One.Blows));
		};
		for (const auto& [Where, One] : Rooms)
		{
			Say(Where, One);
			for (int32 FRoom::* Count : {&FRoom::Pictures, &FRoom::Hidden, &FRoom::Banner, &FRoom::Outside, &FRoom::Near, &FRoom::NearHidden, &FRoom::Broken, &FRoom::BrokenHidden, &FRoom::Men, &FRoom::MenOut, &FRoom::Blows, &FRoom::BlowsOut}) { All.*Count += One.*Count; }
		}
		Say(TEXT("all"), All);
		const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("HataView") / (Name + TEXT(".csv")));
		UE_LOG(LogHataView, Display, TEXT("HATA_VIEW END %s %s"), FFileHelper::SaveStringArrayToFile(Pictures, *File) ? TEXT("written") : TEXT("NOT written"), *File);
	}
	Super::Deinitialize();
}

// ---- The tape ---------------------------------------------------------------------------------------------------------------

void UHataViewCheck::Pass(AHataCharacter& Hero, const hata::CombatWorld& World, hata::Vec2& Push, hata::Vec2& Aim)
{
	if (!Hero.Arena.IsValid()) { return; }
	const int64 Step = Hero.Arena->StepsDone();
	if (Arena != Hero.Arena.Get() || Step < Steps)
	{
		Arena = Hero.Arena.Get();
		++Arenas;
	}
	Steps = Step;
	const hata::Fighter* Me = World.Find(Hero.CoreId);
	if (!Me) { return; }
	if (!Kept.IsEmpty())
	{
		FString Line = FString::Printf(TEXT("%d %lld %d %.9g %.9g %.9g %.9g %.9g %.9g %d%d%d"), Arenas, Steps, Hero.Locked.IsValid() ? static_cast<int32>(Hero.Locked->CoreId) : -1, Push.x, Push.y, Aim.x, Aim.y,
			Me->position.x, Me->position.y, Hero.bGuardHeld, Hero.bBraceHeld, Hero.bPlantHeld || Hero.bPlantPressed);
		for (int32 I = 0; I < Hero.Presses.Num(); ++I) { Line += FString::Printf(TEXT(" %d:%s"), static_cast<int32>(Hero.Presses[I]), *HataUnits::ToText(Hero.PressedMoves[I])); }
		Written.Add(Line);
	}
	const FStep* Then = bPlays && Lost != Arenas ? Tape.Find(StepKey(Arenas, Steps)) : nullptr;
	if (!Then)
	{
		if (bPlays && Lost != Arenas)
		{
			Lost = Arenas;
			UE_LOG(LogHataView, Warning, TEXT("HATA_VIEW LOST arena %d step %lld: the tape has nothing for it"), Arenas, Steps);
		}
		return;
	}
	if (hata::Length(Then->At - Me->position) > ViewStrays)
	{
		Lost = Arenas;
		UE_LOG(LogHataView, Warning, TEXT("HATA_VIEW LOST arena %d step %lld: he stands %.2f m from where he stood"), Arenas, Steps, hata::Length(Then->At - Me->position));
		return;
	}
	Push = Then->Push;
	Aim = Then->Aim;
	Hero.Locked = Then->Locked >= 0 ? Hero.Arena->BodyOf(static_cast<hata::FighterId>(Then->Locked)) : nullptr;
	Hero.bGuardHeld = Then->bGuard;
	Hero.bBraceHeld = Then->bBrace;
	Hero.bPlantHeld = false;
	Hero.bPlantPressed = Then->bPlant;
	Hero.Presses.Reset();
	Hero.PressedMoves.Reset();
	for (const auto& [Kind, Move] : Then->Pressed)
	{
		Hero.Presses.Add(static_cast<hata::CommandKind>(Kind));
		Hero.PressedMoves.Add(Move);
	}
}

void UHataViewCheck::Read(const FString& File)
{
	TArray<FString> Lines, Parts;
	FFileHelper::LoadFileToStringArray(Lines, *File);
	for (const FString& Line : Lines)
	{
		if (Line.ParseIntoArray(Parts, TEXT(" ")) < 10) { continue; }
		const auto Two = [&Parts](int32 At) { return hata::Vec2{FCString::Atof(*Parts[At]), FCString::Atof(*Parts[At + 1])}; };
		FStep& One = Tape.Add(StepKey(FCString::Atoi(*Parts[0]), FCString::Atoi64(*Parts[1])));
		One.Locked = FCString::Atoi(*Parts[2]);
		One.Push = Two(3);
		One.Aim = Two(5);
		One.At = Two(7);
		One.bGuard = Parts[9][0] == TEXT('1');
		One.bBrace = Parts[9][1] == TEXT('1');
		One.bPlant = Parts[9][2] == TEXT('1');
		for (int32 I = 10; I < Parts.Num(); ++I)
		{
			FString Kind, Move;
			Parts[I].Split(TEXT(":"), &Kind, &Move);
			One.Pressed.Add({FCString::Atoi(*Kind), HataUnits::ToStd(Move)});
		}
	}
	UE_LOG(LogHataView, Display, TEXT("HATA_VIEW PLAYS %d steps of %s"), Tape.Num(), *File);
}

// ---- The picture ------------------------------------------------------------------------------------------------------------

void UHataViewCheck::Keep(int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	if (!Due(0) || static_cast<int64>(Pixels.Num()) != static_cast<int64>(Width) * Height) { return; }
	const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("HataView") / Name / FString::Printf(TEXT("%02d_%05lld.jpg"), Arenas, Steps));
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [File, Width, Height, Copy = Pixels]
	{
		TArray64<uint8> Jpeg;
		if (FImageUtils::CompressImage(Jpeg, TEXT("jpg"), FImageView(Copy.GetData(), Width, Height), 90)) { FFileHelper::SaveArrayToFile(Jpeg, *File); }
	});
}

bool UHataViewCheck::Look(float DeltaSeconds)
{
	const APlayerController* Eyes = GetGameInstance()->GetFirstLocalPlayerController();
	const AHataCharacter* Hero = Eyes ? Cast<AHataCharacter>(Eyes->GetPawn()) : nullptr;
	const UHataScreens* Screens = GetGameInstance()->GetSubsystem<UHataScreens>();
	const AHataArena* Fight = Hero ? Hero->Arena.Get() : nullptr;
	const AHataFighter* Him = Hero ? Hero->LockTarget() : nullptr;
	const hata::Fighter* Me = Fight && Fight->World() ? Fight->World()->Find(Hero->CoreId) : nullptr;
	const hata::Fighter* Foe = Me && Him ? Fight->World()->Find(Him->CoreId) : nullptr;
	const USkeletalMeshComponent* Chest = Him ? ViewBody(*Him) : nullptr;
	if (Name.IsEmpty() || !Eyes->PlayerCameraManager || Eyes->GetViewTarget() != Hero || (Screens && Screens->Blocking()) || !Foe || !Chest || Fight->Quiet() || Me->phase == hata::Phase::Dead || Fight->StepsDone() == Looked)
	{
		Before = -1;
		return true;
	}
	Looked = Fight->StepsDone();
	if (Pictures.IsEmpty()) { Pictures.Add(TEXT("arena,step,room,frame,metres,broken,hero,banner,others,outside,lens_turn,lens_way,stick_off,stick_turn,same,back,side,up,shift,squeezed,pitch,men,men_out,blows,blows_out")); }

	const FMinimalViewInfo& View = Eyes->PlayerCameraManager->GetCameraCacheView();
	const FVector Middle = Chest->GetSocketLocation(TEXT("spine_03")), To = (Middle - View.Location).GetSafeNormal();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, To).GetSafeNormal(), Up = FVector::CrossProduct(To, Side);
	TArray<FViewSolid> Mine, Rolled, Others;
	AddBody(*Hero, Mine);
	double Holds = 1.0;                                      // what the banner on his back lets through counts as little as is seen of it
	if (const UStaticMeshComponent* Banner = Hero->Visual ? Hero->Visual->Thing(ViewRolled) : nullptr)
	{
		const FTransform& At = Banner->GetComponentTransform();
		const double Thick = At.GetScale3D().Y;
		Rolled.Add({At.TransformPosition(FVector(-45.0, 0.0, 0.0)), At.TransformPosition(FVector(85.0, 0.0, 0.0)), 1.6 * Thick});
		Rolled.Add({At.TransformPosition(FVector(11.5, 0.0, 0.0)), At.TransformPosition(FVector(80.0, 0.0, 0.0)), 3.6 * Thick});
		const UMaterialInterface* Cloth = Banner->GetMaterial(0);
		Holds = Cloth && Cloth->GetName().EndsWith(TEXT("_Fade")) ? ViewSieve : 1.0;
	}
	const double Wide = FMath::Tan(FMath::DegreesToRadians(View.FOV * 0.5)), High = Wide * ViewShape;
	const auto Leaves = [&](const FVector& Point) { const FVector In = View.Rotation.UnrotateVector(Point - View.Location); return In.X < 1.0 || FMath::Abs(In.Y) > In.X * Wide || FMath::Abs(In.Z) > In.X * High; };
	// A camera that shows the one well by looking down at him loses the others, and they strike from outside the picture.
	int32 Men = 0, MenOut = 0, Blows = 0, BlowsOut = 0;
	for (const auto& [Id, Body] : Fight->AllBodies())
	{
		const hata::Fighter* One = Fight->World()->Find(Id);
		if (!Body.IsValid() || !One || One->phase == hata::Phase::Dead || Body.Get() == Hero || Body.Get() == Him) { continue; }
		AddBody(*Body, Others);
		if (One->team != hata::Team::Enemy || !hata::InFight(*One) || One->unseen || hata::Length(One->position - Me->position) > ViewCounts) { continue; }
		const bool bOut = Leaves(Body->GetActorLocation() + FVector(0.0, 0.0, 30.0)), bStrikes = One->phase == hata::Phase::Startup;
		++Men;
		MenOut += bOut;
		Blows += bStrikes;
		BlowsOut += bStrikes && bOut;
	}

	double ByHero = 0.0, ByBanner = 0.0, ByOthers = 0.0, Outside = 0.0;
	int32 Points = 0;
	for (int32 Ring = 0; Ring < 3; ++Ring)
	{
		for (int32 I = 0, Count = FMath::Max(1, Ring * 6); I < Count; ++I, ++Points)
		{
			const double Angle = UE_DOUBLE_TWO_PI * I / Count;
			const FVector Point = Middle + (Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle)) * (ViewChest * Ring * 0.5);
			if (Leaves(Point)) { Outside += 1.0; }
			else if (Hides(Mine, View.Location, Point)) { ByHero += 1.0; }
			else if (Hides(Rolled, View.Location, Point)) { ByBanner += Holds; }
			else if (Hides(Others, View.Location, Point)) { ByOthers += 1.0; }
		}
	}
	ByHero /= Points;
	ByBanner /= Points;
	ByOthers /= Points;
	Outside /= Points;

	// What the camera does from one picture to the next: how fast it turns and moves, seen from the hero, and what that does to the stick.
	const FVector Now = View.Rotation.Vector(), Place = View.Location - Hero->GetActorLocation();
	const double Bearing = (Him->GetActorLocation() - Hero->GetActorLocation()).Rotation().Yaw, Wrong = FMath::FindDeltaAngleDegrees(Bearing, Hero->StickYaw());
	const bool bGoesOn = Before == Foe->id && DeltaSeconds > 0.0f;
	const double Turn = bGoesOn ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Now | Way, -1.0, 1.0))) / DeltaSeconds : 0.0, Moves = bGoesOn ? FVector::Dist(Place, Eye) / DeltaSeconds : 0.0;
	const double Slips = bGoesOn ? FMath::FindDeltaAngleDegrees(Off, Wrong) / DeltaSeconds : 0.0;
	Before = Foe->id;
	Eye = Place;
	Way = Now;
	Off = Wrong;

	const UHataSession* Session = GetGameInstance()->GetSubsystem<UHataSession>();
	const FString Room = HataUnits::ToText(Session->Profile().run.roomId);
	const double Metres = hata::Length(Foe->position - Me->position);
	const FVector Stands = FRotator(0.0, Bearing, 0.0).UnrotateVector(Place);      // of the camera: before, right of and above the hero, who looks at the other
	const bool bBroken = Foe->phase == hata::Phase::Broken, bHidden = ByHero + ByBanner >= 0.5, bOutside = Outside >= 0.5;
	FRoom& Count = Rooms.FindOrAdd(Room);
	++Count.Pictures;
	Count.Hidden += bHidden;
	Count.Banner += bHidden && ByHero < 0.5;
	Count.Outside += bOutside;
	Count.Near += Metres < ViewNear;
	Count.NearHidden += Metres < ViewNear && bHidden;
	Count.Broken += bBroken;
	Count.BrokenHidden += bBroken && bHidden;
	Count.Men += Men;
	Count.MenOut += MenOut;
	Count.Blows += Blows;
	Count.BlowsOut += BlowsOut;
	Pictures.Add(FString::Printf(TEXT("%d,%lld,%s,%d,%.2f,%d,%.2f,%.2f,%.2f,%.2f,%.0f,%.0f,%.1f,%.0f,%d,%.0f,%.0f,%.0f,%.1f,%.2f,%.1f,%d,%d,%d,%d"), Arenas, Looked, *Room, Frame, Metres, bBroken, ByHero, ByBanner, ByOthers, Outside, Turn, Moves, Wrong, Slips, bPlays ? Lost != Arenas : !Kept.IsEmpty(), -Stands.X, Stands.Y, Stands.Z, Hero->LockShift, Hero->Squeezed, View.Rotation.Pitch, Men, MenOut, Blows, BlowsOut));
	return true;
}
