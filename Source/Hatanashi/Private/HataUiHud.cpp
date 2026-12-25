#include "HataUiHud.h"
#include "Hatanashi.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataSession.h"
#include "HataUi.h"
#include "HataUiLessons.h"
#include "HataUiSettings.h"
#include "HataUiSigns.h"
#include "HataUnits.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include <algorithm>

namespace HataUi
{
using namespace HataColour;
using HataUiParts::Numeral;

namespace
{
	// feat/game gives the pawn a LockTarget(). Until that branch is merged there is none, and nothing is marked.
	template <class T>
	const AHataFighter* LockTargetOf(const T& Pawn)
	{
		if constexpr (requires { Pawn.LockTarget(); })
		{
			return Pawn.LockTarget();
		}
		else
		{
			return nullptr;
		}
	}

	const hata::MoveDef* MoveOf(const hata::Fighter& F)
	{
		return F.moveIndex >= 0 && static_cast<size_t>(F.moveIndex) < F.def.moves.size() ? &F.def.moves[static_cast<size_t>(F.moveIndex)] : nullptr;
	}

	// The effects can draw marks in the world as well. Two for the same blow would be one too many, so these can be turned off.
	TAutoConsoleVariable<int32> WarningMarks(TEXT("hata.Ui.WarningMarks"), 2,
		TEXT("Warnings drawn by the HUD. 0: none, 1: only at the screen edge for attackers out of view, 2: also above attackers in view."));

	float Part(float Value, float Whole) { return Whole > 0.0f ? FMath::Clamp(Value / Whole, 0.0f, 1.0f) : 0.0f; }
	bool Alive(const hata::Fighter& F) { return hata::InFight(F) && F.health > 0.0f; }
	FLinearColor Blend(const FLinearColor& A, const FLinearColor& B, float T) { return FMath::Lerp(A, B, FMath::Clamp(T, 0.0f, 1.0f)); }
	constexpr float PlateWaits = 0.65f, PlateComes = 0.25f;                         // seconds: whoever has something to say on entering a room has begun by then
	constexpr float PlateRead = 1.2f;                                                // seconds in which it can be read: less, and it comes once more
	constexpr float NearFoe = 10.0f, BeforeHim = 4.5f;                               // metres
	const TCHAR* const RowNames[] = {TEXT("一列"), TEXT("二列"), TEXT("三列")};      // of guns
	const FLinearColor WordGround = Hex(0x0C0A09);                                    // under words that have to be read over a bright sky as well
}

void FHataHud::Attach(AHataArena* InArena)
{
	if (Arena.Get() == InArena && InArena)
	{
		return;
	}
	LeaveRoomName();
	Listen(false);
	Arena = InArena;
	Listen(true);
	Ended = Step = 0;
	Seated.Reset();
	StakeShown.Reset();
	StakeDown.Reset();
	StepAge = MissedAge = 99.0f;
	SlopeStrength = LostFor = Astray = 0.0f;
	bSetOut = bStrayed = false;
	StruckAt = -1000;
	Foes.Reset();
	Health = Stamina = FBar();
	PostureStrength = BossStrength = BossBehind = GoalStrength = GoalLost = 0.0f;
	bBossBehind = bBossBroken = false;
	BossLast = hata::kNoFighter;
	NameStrength = 1.0f;
	bGoal = false;
	BarBoxes.Reset();
	Guns.clear();
	for (FGunRow& Row : GunMarks) { Row = FGunRow(); }
	SlowWhole = 0;
	SignsKnown = 0;
	BossPhase = 0;
	BossPhaseTime = 9.0f;
	RoomTime = 99.0f;
	RoomRead = 0.0f;
	bRoomLate = false;
	Purse = -1;
	Banner = {};
	bFieldRow = false;
	Orders = {};
	OrdersBox = FBox2f(ForceInit);
	Questions = {};
	CarriedWhole = 0;
	Fell.Reset();
	FellStrength = 0.0f;
	StubbornAge = Unasked = Struggle = 99.0f;
	PriceFor = PriceStrength = 0.0f;
}

void FHataHud::FBar::Follow(float Value, float Seconds)
{
	if (Shown < 0.0f)
	{
		Shown = Trail = Value;
	}
	Struck = FMath::Max(0.0f, Struck - Seconds);
	if (Value < Shown - 0.001f)
	{
		Wait = 0.45f;
		Struck = 0.22f;
	}
	Shown = Value;
	Wait -= Seconds;
	if (Trail < Shown)
	{
		Trail = Shown;
	}
	else if (Wait <= 0.0f)
	{
		Trail = FMath::Max(Shown, Trail - Seconds * FMath::Max(0.35f, (Trail - Shown) * 3.0f));
	}
}

void FHataHud::Tick(float Seconds)
{
	const FHataFacts& Facts = Ui.Facts();
	PurseTime += Seconds;
	if (Purse != Facts.Coins)
	{
		PurseChange = Purse < 0 ? 0 : (PurseTime < 1.2f ? PurseChange : 0) + Facts.Coins - Purse;
		PurseShown = Purse < 0 ? Facts.Coins : PurseShown;
		Purse = Facts.Coins;
		PurseTime = 0.0f;
	}
	PurseShown = FMath::FInterpTo(PurseShown, static_cast<float>(Purse), Seconds, 9.0f);

	const AHataArena* Fight = Arena.Get();
	const hata::CombatWorld* World = Fight ? Fight->World() : nullptr;
	if (!World)
	{
		return;
	}
	TickRoomName(Seconds);
	if (const hata::Fighter* Me = Fight->PlayerState())
	{
		Health.Follow(Part(Me->health, Me->def.maxHealth), Seconds);
		Stamina.Follow(Part(Me->stamina, Me->def.maxStamina), Seconds);
		SlowWhole = Me->slowTicks > 0 ? FMath::Max(SlowWhole, static_cast<int32>(Me->slowTicks)) : 0;
		const bool bShow = Me->posture > Me->def.maxPosture * 0.03f || Me->phase == hata::Phase::Broken;
		PostureStrength = FMath::FInterpConstantTo(PostureStrength, bShow ? 1.0f : 0.0f, Seconds, bShow ? 8.0f : 2.0f);
	}
	// Whoever has walked away from his post reads it once; then the fight needs the place.
	const bool bLost = Goal.kind == hata::EncounterKind::StandGuard && GoalState.left <= 0 && GoalState.progress <= 0.0f;
	GoalLost = bGoal && bLost ? GoalLost + Seconds : 0.0f;
	TickGoals(Seconds);
	TickBanner(Seconds);
	TickOrders(Seconds);
	GoalStrength = FMath::FInterpConstantTo(GoalStrength, bGoal && GoalLost < 3.0f && !OnTheSlope() ? 1.0f : 0.0f, Seconds, bGoal ? 3.0f : 1.2f);
	for (size_t I = 0; I < Guns.size() && I < UE_ARRAY_COUNT(GunMarks); ++I)
	{
		const int32 Lit = LitOf(Guns[I], World->Now());
		GunMarks[I].Since = Lit == GunMarks[I].Lit ? GunMarks[I].Since + Seconds : 0.0f;
		GunMarks[I].Lit = Lit;
	}
	const hata::FighterId Locked = LockedOn();
	for (const hata::Fighter& F : World->Fighters())
	{
		if (F.team != hata::Team::Enemy)
		{
			continue;
		}
		FFoe& Foe = Foes.FindOrAdd(F.id);
		Foe.Health.Follow(Part(F.health, F.def.maxHealth), Seconds);
		Foe.Posture = Part(F.posture, F.def.maxPosture);
		const bool bShow = Alive(F) && !F.unseen && (F.id == Locked || F.health < F.def.maxHealth || Foe.Posture > 0.03f || (F.coverHits > 0 && F.coverHits < F.def.cover.hits));
		Foe.Strength = FMath::FInterpConstantTo(Foe.Strength, bShow ? 1.0f : 0.0f, Seconds, bShow ? 8.0f : (Alive(F) ? 1.5f : 3.0f));
	}
	const hata::BossDef* Boss = Fight->Boss();
	if (const hata::Fighter* Stands = Fight->BossStands()) { BossLast = Stands->id; }
	const hata::Fighter* Body = BossShown();
	const FFoe* His = Body ? Foes.Find(Body->id) : nullptr;
	const bool bBoss = Body && Alive(*Body);
	if (Boss && His)
	{
		int32 Phase = 0;
		for (size_t I = 0; I < Boss->phases.size(); ++I)
		{
			Phase = His->Health.Shown <= Boss->phases[I].healthBelow ? static_cast<int32>(I) : Phase;
		}
		BossPhaseTime = Phase > BossPhase ? 0.0f : BossPhaseTime + Seconds;
		BossPhase = Phase;
	}
	TickQuestions();
	// While the bar of a beaten boss fades, the name stays as it was: his own keeps standing, and one that has left does not come back.
	const bool bNameless = bBoss && Fight->BossNamed().IsEmpty();
	if (bBoss || BossStrength <= 0.0f)
	{
		NameStrength = FMath::FInterpConstantTo(NameStrength, bNameless ? 0.0f : 1.0f, bNameless || BossStrength > 0.0f ? Seconds : 1.0f, 0.75f);
	}
	BossStrength = FMath::FInterpConstantTo(BossStrength, bBoss ? 1.0f : 0.0f, Seconds, bBoss ? 1.6f : 0.8f);
	BossBehind = FMath::FInterpConstantTo(BossBehind, bBossBehind ? 1.0f : 0.0f, Seconds, bBossBehind ? 6.0f : 2.5f);
	Remember();
}

void FHataHud::LeaveRoomName()
{
	if (!RoomShown.IsEmpty() && !bRoomEarly) { UE_LOG(LogHata, Log, TEXT("the name of %s could be read for %.1f s"), *RoomShown, RoomRead); }
	RoomShown.Reset();
}

// The name of the room, and with it what he wants in this chapter. It waits until nobody speaks, and makes way as soon as somebody attacks, stands before him or
// speaks. When they are at him before it could be read, or have talked to him before the fight, it comes when nobody is left: not in the middle of it, but in
// every room once.
void FHataHud::TickRoomName(float Seconds)
{
	const hata::Fighter* Me = Arena->PlayerState();
	bool bAtHim = false;
	NearestFoe = 1000.0f;
	for (const hata::Fighter& F : Arena->World()->Fighters())
	{
		if (F.team != hata::Team::Enemy || !Me || !Alive(F) || F.unseen) { continue; }
		bAtHim |= F.phase == hata::Phase::Startup;
		NearestFoe = FMath::Min(NearestFoe, hata::Length(F.position - Me->position));
	}
	bAtHim |= NearestFoe < BeforeHim;
	const FString& Room = Ui.Facts().RoomId;
	const bool bNew = RoomShown != Room, bWaits = RoomTime < PlateComes;
	bRoomLate |= Ui.Screen() && (bNew || bWaits);
	if (Ui.Blocking())
	{
		return;
	}
	if (bNew)
	{
		const bool bEarly = !RoomShown.IsEmpty();                    // the next room is known before its arena is there: Attach begins once more
		LeaveRoomName();
		bRoomEarly = bEarly;
		RoomShown = Room;
		RoomTime = -PlateWaits;
		RoomHush = RoomRead = 0.0f;
		return;
	}
	if (bWaits)
	{
		bRoomLate |= bAtHim;
		RoomTime = Ui.Speaks() || (bRoomLate && !Arena->Quiet()) ? -PlateWaits : RoomTime + Seconds;
		RoomStay = NearestFoe < NearFoe ? 2.4f : bGoal ? 2.6f : 3.6f;      // a room with a goal of its own needs the eye sooner, and those who are already there still sooner
		return;
	}
	RoomRead += RoomNameShown() > 0.6f ? Seconds : 0.0f;
	RoomTime += Seconds;
	RoomHush = bAtHim || Ui.Speaks() || RoomHush > 0.0f ? FMath::Min(1.0f, RoomHush + Seconds * 5.0f) : 0.0f;
	if (RoomHush >= 1.0f && RoomRead < PlateRead && RoomTime < RoomStay)
	{
		bRoomLate |= bAtHim;
		RoomTime = -PlateWaits;
		RoomHush = 0.0f;
	}
}

void FHataHud::Remember()
{
	const AHataArena* Fight = Arena.Get();
	const UWorld* World = Ui.World();
	UHataSession* Session = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UHataSession>() : nullptr;
	if (Ui.bTouring || !Session || !Session->Profile().run.active)
	{
		return;
	}
	bool bCalls = false;
	uint32 Read = 0;
	for (const hata::Fighter& F : Fight->World()->Fighters())
	{
		if (F.team == hata::Team::Enemy && Alive(F))
		{
			const FString Does = Fight->MechanicOf(F.id);
			bCalls = bCalls || Does == TEXT("calling");
			Read |= HataSigns::InWhatHeDoes(Does);
		}
	}
	// On the range nobody is shot at: the lanes there are only shown, and the arena does not know them. He sees them all the same.
	const uint32 Drill = bGoal && Goal.kind == hata::EncounterKind::StandGuard && GoalState.progress > 0.0f ? HataSigns::Bit(EHataSign::Lane) : 0;
	Read |= bGoal && Goal.kind == hata::EncounterKind::Seize ? HataSigns::Bit(EHataSign::Field) : 0;
	const uint32 New = (HataSigns::In(*Fight->World(), bCalls, !Guns.empty()) | Drill | Read) & ~SignsKnown;
	for (int32 I = 0; New != 0 && I < static_cast<int32>(EHataSign::Count); ++I)
	{
		const EHataSign Sign = static_cast<EHataSign>(I);
		if ((New & HataSigns::Bit(Sign)) && !Session->Profile().HasFlag(HataSigns::Flag(Sign))) { Session->Edit().SetFlag(HataSigns::Flag(Sign)); }      // reaches the file with the next save
	}
	SignsKnown |= New;
}

bool FHataHud::IsBoss(const hata::Fighter& F) const
{
	const AHataArena* Fight = Arena.Get();
	return Fight && Fight->BossBodies().Contains(F.id);
}

const hata::Fighter* FHataHud::BossShown() const
{
	const AHataArena* Fight = Arena.Get();
	const hata::Fighter* Stands = Fight ? Fight->BossStands() : nullptr;
	return Stands || !Fight || !Fight->World() || Fight->BossBodies().IsEmpty() ? Stands : Fight->World()->Find(BossLast == hata::kNoFighter ? Fight->BossBodies().Last() : BossLast);
}

hata::FighterId FHataHud::LockedOn() const
{
	if (Ui.TourLock != hata::kNoFighter)
	{
		return Ui.TourLock;
	}
	const APlayerController* Player = Ui.Player();
	const AHataCharacter* Pawn = Player ? Cast<AHataCharacter>(Player->GetPawn()) : nullptr;
	const AHataFighter* Target = Pawn ? LockTargetOf(*Pawn) : nullptr;
	return Target ? Target->CoreId : hata::kNoFighter;
}

FVector FHataHud::Above(const hata::Fighter& F, double Centimetres) const
{
	const AHataArena* Fight = Arena.Get();
	const AHataFighter* Body = Fight ? Fight->BodyOf(F.id) : nullptr;
	return (Body ? Body->GetActorLocation() : HataUnits::ToWorld(F.position, 90.0)) + FVector(0.0, 0.0, Centimetres);
}

bool FHataHud::Project(const FHataPaint& Paint, const FVector& Where, FVector2f& Out) const
{
	const APlayerController* Player = Ui.Player();
	FVector2D Pixels;
	if (!Player || !Player->ProjectWorldLocationToScreen(Where, Pixels, false))
	{
		return false;
	}
	Out = FVector2f(Pixels) / Paint.Scale;
	return true;
}

void FHataHud::Rim(const FHataPaint& Paint, const FVector& Where, FVector2f& Out, float& Radians) const
{
	FVector Eye = FVector::ZeroVector;
	FRotator Look = FRotator::ZeroRotator;
	const APlayerController* Player = Ui.Player();
	if (Player)
	{
		Player->GetPlayerViewPoint(Eye, Look);
		// The hero stands in the middle of the picture, so directions count from him and not from the camera behind him.
		if (const APawn* Pawn = Player->GetPawn())
		{
			Eye = Pawn->GetActorLocation();
		}
	}
	const FVector Local = FRotator(0.0, Look.Yaw, 0.0).UnrotateVector(Where - Eye);
	FVector2f Way(static_cast<float>(Local.Y), static_cast<float>(-Local.X));
	Way = Way.IsNearlyZero() ? FVector2f(0.0f, 1.0f) : Way.GetSafeNormal();
	// An oval inside the bars and corners of the HUD.
	const float RadiusX = FMath::Min(Paint.W * 0.5f - 90.0f, Paint.H * 0.86f), RadiusY = Paint.H * 0.5f - TopOfMarks() - 25.0f;
	const float Reach = 1.0f / FMath::Sqrt(FMath::Square(Way.X / RadiusX) + FMath::Square(Way.Y / RadiusY));
	Out = FVector2f(Paint.W * 0.5f, Paint.H * 0.5f) + Way * Reach;
	Radians = FMath::Atan2(Way.X, -Way.Y);
}

// ---- Drawing ----------------------------------------------------------------------------------------------------------------

void FHataHud::DrawBar(FHataPaint& Paint, float X, float Y, float Width, float Height, const FBar& Bar, const FLinearColor& Colour, float Thickness) const
{
	const float Rim = Thickness;
	Paint.Fill(X - Rim, Y - Rim, Width + 2.0f * Rim, Height + 2.0f * Rim, Hex(0x0C0A09, 0.86f));
	Paint.Fill(X, Y, Width, Height, Hex(0x3A312B, 0.60f));
	const float Shown = FMath::Clamp(Bar.Shown, 0.0f, 1.0f), Trail = FMath::Clamp(Bar.Trail, 0.0f, 1.0f);
	if (Trail > Shown)
	{
		Paint.Fill(X + Width * Shown, Y, Width * (Trail - Shown), Height, Hex(0xF2E3BE, 0.90f));
	}
	Paint.Part(TEXT("Bar"), X, Y, Width * Shown, Height, FBox2f(FVector2f(0.0f, 0.0f), FVector2f(Shown, 1.0f)), Blend(Colour, Paper, Bar.Struck * 2.6f));
	Paint.Fill(X, Y, Width * Shown, FMath::Max(1.0f, Height * 0.12f), Hex(0xFFFFFF, 0.16f));
}

void FHataHud::DrawPosture(FHataPaint& Paint, float CentreX, float Y, float HalfWidth, float Height, float Value, bool bBroken) const
{
	Paint.Fill(CentreX - HalfWidth - 2.0f, Y - 2.0f, HalfWidth * 2.0f + 4.0f, Height + 4.0f, Hex(0x0C0A09, 0.82f));
	Paint.Fill(CentreX - HalfWidth, Y, HalfWidth * 2.0f, Height, Hex(0x3A312B, 0.55f));
	const float Danger = FMath::Clamp((Value - 0.65f) / 0.30f, 0.0f, 1.0f);
	FLinearColor Colour = Blend(Posture, CinnabarBright, Danger);
	if (bBroken)
	{
		Colour = Blend(CinnabarBright, Paper, HataEase::Pulse(Paint.Now, 5.0f));
		Value = 1.0f;
	}
	const float Reach = HalfWidth * Value;
	Paint.Part(TEXT("Bar"), CentreX - Reach, Y, Reach * 2.0f, Height, FBox2f(FVector2f(0.5f - Value * 0.4f, 0.0f), FVector2f(0.5f + Value * 0.4f, 1.0f)), Colour);
	// A bright notch in the middle and on both tips, so that the fill level reads at a glance.
	Paint.Fill(CentreX - 1.5f, Y - 3.0f, 3.0f, Height + 6.0f, Paper);
	if (Value > 0.02f)
	{
		Paint.Fill(CentreX - Reach - 1.0f, Y - 2.0f, 3.0f, Height + 4.0f, Thin(Paper, 0.85f));
		Paint.Fill(CentreX + Reach - 2.0f, Y - 2.0f, 3.0f, Height + 4.0f, Thin(Paper, 0.85f));
	}
}

void FHataHud::Paint(FHataPaint& Paint)
{
	const AHataArena* Fight = Arena.Get();
	const hata::Fighter* Me = Fight ? Fight->PlayerState() : nullptr;
	if (!Me)
	{
		return;
	}
	const float Left = Corner(Paint), Right = Paint.W - Left, Top = 44.0f, Bottom = Paint.H - 44.0f;

	const float Low = Me->phase == hata::Phase::Dead ? 1.0f : 1.0f - FMath::Clamp(Health.Shown / 0.35f, 0.0f, 1.0f);
	if (Low > 0.0f)
	{
		Paint.Image(TEXT("Vignette"), 0.0f, 0.0f, Paint.W, Paint.H, Hex(0x7A120A, Low * (0.52f + 0.16f * HataEase::Pulse(Paint.Now, 1.1f))));
	}
	PaintThings(Paint, *Me);
	PaintStakes(Paint);
	PaintFoes(Paint);
	PaintWarnings(Paint, *Me);
	ListBoxes.Reset();                                           // the lists come after the marks, so those keep clear of where they were a picture ago
	PaintRunner(Paint);
	PaintPoles(Paint, *Me);
	PaintBoat(Paint);
	PaintPlayer(Paint, *Me, Left, Right, Bottom);
	PaintBanner(Paint, *Me, Left, Bottom);
	PaintBoons(Paint, Left, Top);
	PaintPurse(Paint, Right, Top);
	PaintOrders(Paint, *Me, Right, FHataUiSettings::Get().bKeyHints ? PaintKit(Paint, *Me, Right, Bottom) - 20.0f : Bottom);
	if (const hata::Fighter* Boss = BossShown())
	{
		PaintBoss(Paint, *Boss);
	}
	PaintGoal(Paint);
	PaintSteps(Paint, *Me);
	PaintMissedBeat(Paint, *Me);
	PaintStubborn(Paint);
	PaintFallen(Paint, Left, Right, Top);
	PaintRoomName(Paint);
	if (Hindered(*Me))
	{
		PaintHindrance(Paint, *Me);
	}
}

void FHataHud::PaintPlayer(FHataPaint& Paint, const hata::Fighter& Me, float Left, float, float Bottom)
{
	const float T = Paint.TextScale;
	const float Y = Bottom - 62.0f, Wide = HealthWide(Me);
	Paint.Image(TEXT("Wash"), Left - 90.0f, Y - 74.0f, 640.0f, 176.0f, Thin(Ink, 0.62f));

	const FHataFacts& Facts = Ui.Facts();
	Paint.Soak(Left, Y - 24.0f, Paint.Width(TEXT("左吉"), 31.0f * T, EHataFont::Brush) + 14.0f + Paint.Width(Facts.RankName, 20.0f * T, EHataFont::Bold), 31.0f * T, 0.62f);
	const float NameWide = Paint.Text(TEXT("左吉"), Left, Y - 24.0f, 31.0f * T, EHataFont::Brush, Paper, EHataAlign::Left, 0.7f);
	Paint.Text(Facts.RankName, Left + NameWide + 14.0f, Y - 21.0f, 20.0f * T, EHataFont::Bold, Paper, EHataAlign::Left, 0.7f);

	const bool bLow = Health.Shown < 0.35f;
	DrawBar(Paint, Left, Y, Wide, 20.0f, Health, bLow ? Blend(Hex(0xC73E2C), Hex(0xF0745C), HataEase::Pulse(Paint.Now, 1.6f)) : HataColour::Health);
	Paint.Text(FString::Printf(TEXT("%d / %d"), FMath::CeilToInt32(FMath::Max(0.0f, Me.health)), FMath::RoundToInt32(Me.def.maxHealth)), Left + Wide - 8.0f, Y + 10.0f, 17.0f * FMath::Min(T, 1.1f), EHataFont::Bold, Paper, EHataAlign::Right, 0.9f);

	const float StaminaWide = 300.0f * FMath::Clamp(Me.def.maxStamina / 100.0f, 0.8f, 1.4f);
	const bool bSpent = Me.stamina < Me.def.maxStamina * 0.15f;
	DrawBar(Paint, Left, Y + 31.0f, StaminaWide, 10.0f, Stamina, bSpent ? Blend(HataColour::Stamina, CinnabarBright, HataEase::Pulse(Paint.Now, 3.0f)) : HataColour::Stamina);

	const AHataArena* Fight = Arena.Get();
	// What a boon holds ready for the next blow, his own or one that is meant for him: it is gone with it, so it stands beside his bar. The words
	// stay above the bar of his posture, and large letters give way before the last of five comes to the word in the middle.
	struct FBadge { const TCHAR* Picture; const TCHAR* Word; FLinearColor Colour; float Share = 1.0f; };
	TArray<FBadge, TInlineAllocator<5>> Badges;
	if (const hata::BoonEffects* Boons = Fight ? Fight->Boons() : nullptr)
	{
		const FLinearColor Moon = Hex(0xBBD3EA);
		if (Boons->Warded()) { Badges.Add({TEXT("SchoolJizo"), TEXT("红围兜"), Gold}); }
		// The ring closes as he walks. When it is whole the next blow does nothing to him; when the room has spared him twice nothing is there.
		if (Boons->Paces() > 0.0f) { Badges.Add({TEXT("ThingSandal"), TEXT("三十七步"), Gold, Boons->Paces()}); }
		if (Boons->Still()) { Badges.Add({TEXT("Drop"), TEXT("止水"), Moon}); }
		// These two last for a moment only, so they beat.
		if (Boons->Answers()) { Badges.Add({TEXT("SchoolMoon"), TEXT("还刃"), Blend(Moon, Hex(0xFFFFFF), HataEase::Pulse(Paint.Now, 2.4f))}); }
		if (Boons->Grazed()) { Badges.Add({TEXT("SchoolSickle"), TEXT("数药"), Blend(Hex(0x74CFE6), Paper, HataEase::Pulse(Paint.Now, 2.4f))}); }
	}
	constexpr float BadgeGap = 14.0f;
	const auto BadgeRoom = [&](const FBadge& One, float Letters) { return FMath::Max(42.0f, Paint.Width(One.Word, Letters, EHataFont::Bold)); };
	float BadgeX = Left + Wide + 16.0f, Letters = 18.0f * T;
	for (; Letters > 14.0f; Letters -= 0.5f)
	{
		float End = BadgeX - BadgeGap;
		for (const FBadge& One : Badges) { End += BadgeRoom(One, Letters) + BadgeGap; }
		if (End <= Paint.W * 0.5f - 40.0f * T - 12.0f) { break; }
	}
	for (const FBadge& One : Badges)
	{
		const float Room = BadgeRoom(One, Letters), X = BadgeX + Room * 0.5f, Middle = Y - 7.0f, WordY = Middle + 33.0f;
		const bool bWhole = One.Share >= 1.0f;
		Paint.Disc(X, Middle, 19.0f, Hex(0x171311, 0.80f), bWhole ? One.Colour : Thin(PaperDim, 0.45f), 2.0f);
		if (!bWhole) { Paint.Arc(X, Middle, 18.0f, 0.0f, One.Share, One.Colour, 3.4f); }
		Paint.Icon(One.Picture, X, Middle, 26.0f, bWhole ? One.Colour : PaperDim);
		for (int32 I = 0; I < 2; ++I) { Paint.Soak(X, WordY, Paint.Width(One.Word, Letters, EHataFont::Bold), Letters, 0.72f, EHataAlign::Centre); }      // so small a word needs a good ground
		Paint.Text(One.Word, X, WordY, Letters, EHataFont::Bold, Blend(bWhole ? One.Colour : PaperDim, Paper, bWhole ? 0.35f : 0.55f), EHataAlign::Centre, 0.85f);
		BadgeX += Room + BadgeGap;
	}
	if (PostureStrength > 0.01f)
	{
		const float Before = Paint.Alpha;
		Paint.Alpha *= PostureStrength;
		const bool bBroken = Me.phase == hata::Phase::Broken;
		const float PostureY = Bottom - 14.0f;
		const FString Word = bBroken ? TEXT("破势") : TEXT("架势");
		const float WordY = PostureY - (bBroken ? 30.0f : 20.0f), Size = (bBroken ? 34.0f : 18.0f) * T;
		Paint.Soak(Paint.W * 0.5f, WordY, Paint.Width(Word, Size, bBroken ? EHataFont::Brush : EHataFont::Bold), Size, 0.74f, EHataAlign::Centre);
		DrawPosture(Paint, Paint.W * 0.5f, PostureY, 200.0f, 10.0f, Part(Me.posture, Me.def.maxPosture), bBroken);
		Paint.Text(Word, Paint.W * 0.5f, WordY, Size, bBroken ? EHataFont::Brush : EHataFont::Bold, bBroken ? CinnabarBright : Paper, EHataAlign::Centre, 0.85f);
		Paint.Alpha = Before;
	}
}

void FHataHud::PaintBoons(FHataPaint& Paint, float Left, float Top)
{
	const TArray<FHataBoonLine>& Boons = Ui.Facts().Boons;
	if (Boons.IsEmpty())
	{
		return;
	}
	const float T = Paint.TextScale, Pitch = 38.0f * T, ColumnWide = 156.0f * T;
	const int32 Rows = 7, Columns = (Boons.Num() + Rows - 1) / Rows;
	const float High = FMath::Min(Boons.Num(), Rows) * Pitch;
	Paint.Image(TEXT("Wash"), Left - 60.0f, Top - 44.0f, Columns * ColumnWide + 100.0f, High + 84.0f, Thin(Ink, 0.20f));      // the ink lies under the words, the rest is only a breath
	ListBoxes.Add(FBox2f(FVector2f(0.0f, Top), FVector2f(Left, Top + High)));
	for (int32 I = 0; I < Boons.Num(); ++I)
	{
		ListBoxes.Last().Max.X = FMath::Max(ListBoxes.Last().Max.X, Left + (I / Rows) * ColumnWide + 36.0f * T + Paint.Width(Boons[I].Name, 21.0f * T, EHataFont::Bold));
		Paint.Soak(Left + (I / Rows) * ColumnWide, Top + (I % Rows + 0.5f) * Pitch, 36.0f * T + Paint.Width(Boons[I].Name, 21.0f * T, EHataFont::Bold), 21.0f * T, 0.70f);
	}
	for (int32 I = 0; I < Boons.Num(); ++I)
	{
		const float X = Left + (I / Rows) * ColumnWide, Y = Top + (I % Rows + 0.5f) * Pitch;
		const FLinearColor Colour = HataUiParts::RarityColour(Boons[I].Rarity, false);
		Paint.Icon(HataUiParts::SchoolPicture(Boons[I].School), X + 14.0f * T, Y, 27.0f * T, Colour);
		Paint.Text(Boons[I].Name, X + 36.0f * T, Y, 21.0f * T, EHataFont::Bold, Paper, EHataAlign::Left, 0.75f);
	}
}

void FHataHud::PaintPurse(FHataPaint& Paint, float Right, float Top)
{
	const FHataFacts& Facts = Ui.Facts();
	const float T = Paint.TextScale, Y = Top + 18.0f;
	const FString Count = FString::FromInt(FMath::RoundToInt32(PurseShown));
	const float Wide = Paint.Width(Count, 32.0f * T, EHataFont::Bold);
	Paint.Image(TEXT("Wash"), Right - 280.0f, Top - 50.0f, 370.0f, 164.0f, Thin(Ink, 0.60f));
	const FString Where = Facts.Depth > 0 ? FString::Printf(TEXT("%s　%d / %d"), *Title(), Facts.Depth, FMath::Max(Facts.Depth, Facts.DepthMax)) : FString();
	Paint.Soak(Right, Y, Wide + 61.0f * T, 32.0f * T, 0.45f, EHataAlign::Right);
	if (!Where.IsEmpty())
	{
		Paint.Soak(Right, Y + 38.0f * T, Paint.Width(Where, 19.0f * T, EHataFont::Bold), 19.0f * T, 0.5f, EHataAlign::Right);
	}
	Paint.Text(TEXT("文"), Right, Y + 2.0f, 21.0f * T, EHataFont::Bold, Paper, EHataAlign::Right, 0.7f);
	Paint.Text(Count, Right - 28.0f * T, Y, 32.0f * T, EHataFont::Bold, Paper, EHataAlign::Right, 0.7f);
	Paint.Icon(TEXT("Coin"), Right - 28.0f * T - Wide - 26.0f * T, Y, 33.0f * T, Gold);
	if (PurseTime < 1.8f && PurseChange != 0)
	{
		const float Rise = HataEase::Out(PurseTime / 0.5f);
		Paint.Text(FString::Printf(TEXT("%+d"), PurseChange), Right - 28.0f * T - Wide - 58.0f * T, Y, 24.0f * T, EHataFont::Bold, Thin(PurseChange > 0 ? Gold : CinnabarBright, FMath::Min(Rise, (1.8f - PurseTime) * 3.0f)), EHataAlign::Right, 0.8f);
	}
	Paint.Text(Where, Right, Y + 38.0f * T, 19.0f * T, EHataFont::Bold, Paper, EHataAlign::Right, 0.75f);
}

float FHataHud::PaintKit(FHataPaint& Paint, const hata::Fighter& Me, float Right, float Bottom)
{
	// The words name what the move does in the hands of this rank.
	const int32 Weapon = FMath::Clamp(static_cast<int32>(Ui.Facts().Rank), 0, 2);
	static const TCHAR* const LightWords[] = {TEXT("镰刀连割"), TEXT("长枪连刺"), TEXT("太刀连斩")};
	static const TCHAR* const ThrustWords[] = {TEXT("竹枪突刺"), TEXT("长枪突进"), TEXT("太刀突刺")};
	static const TCHAR* const HeavyWords[] = {TEXT("镰刀重劈"), TEXT("长枪重砸"), TEXT("太刀重斩")};
	struct FRow { EHataUiAct Act; const TCHAR* Word; bool bNew; bool bIdle = false; };      // bIdle: there is nothing to press it for now
	TArray<FRow, TInlineAllocator<8>> Rows = {{EHataUiAct::Light, LightWords[Weapon], false}, {EHataUiAct::Thrust, ThrustWords[Weapon], false}, {EHataUiAct::Heavy, HeavyWords[Weapon], false},
		{EHataUiAct::Dodge, TEXT("闪避"), false}, {EHataUiAct::Guard, Me.def.parryWindow > 0 ? TEXT("格挡 · 弹刀") : TEXT("格挡"), Me.def.parryWindow > 0}};
	if (Me.def.canBrace)
	{
		Rows.Add({EHataUiAct::Brace, TEXT("架枪"), true});
	}
	if (Banner.Is != EPole::None)
	{
		// One key and three things: which of them it is now depends on where he stands.
		const hata::Prop* Pole = Arena->World()->BannerOf(Me.id);
		const bool bStands = Banner.Is == EPole::Stands, bNear = bStands && Pole && hata::Length(Me.position - Pole->position) <= Me.def.banner.reach;
		Rows.Add({EHataUiAct::Plant, !bStands ? TEXT("立旗") : bNear ? TEXT("拔旗") : TEXT("按住弃旗"), true, !bStands && (Banner.Is == EPole::Given || Me.plant.wait > 0)});
	}
	Rows.Add({EHataUiAct::LockOn, TEXT("锁定"), false});

	const float T = Paint.TextScale, Pitch = 37.0f * T, Size = 27.0f * T;
	const float KeyMiddle = Right - 152.0f * T;
	const float Top = Bottom - Rows.Num() * Pitch;
	Paint.Image(TEXT("Wash"), KeyMiddle - 130.0f * T, Top - 44.0f, 372.0f * T, Rows.Num() * Pitch + 90.0f, Thin(Ink, 0.20f));
	const EHataDevice Device = Ui.Device();
	ListBoxes.Add(FBox2f(FVector2f(KeyMiddle - 40.0f * T, Top), FVector2f(Paint.W, Bottom)));
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		Paint.Soak(KeyMiddle + 40.0f * T, Top + (I + 0.5f) * Pitch, Paint.Width(Rows[I].Word, 20.0f * T, EHataFont::Bold), 20.0f * T, Rows[I].bIdle ? 0.92f : Rows[I].bNew ? 0.78f : 0.70f);
	}
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const float Y = Top + (I + 0.5f) * Pitch;
		const FKey Key = Ui.KeyFor(Rows[I].Act);
		HataUiInput::DrawKey(Paint, Key, Device, KeyMiddle - HataUiInput::KeyWidth(Paint, Key, Device, Size) * 0.5f, Y, Size, false);
		Paint.Text(Rows[I].Word, KeyMiddle + 40.0f * T, Y, 20.0f * T, EHataFont::Bold, Rows[I].bIdle ? Blend(PaperDim, Paper, 0.35f) : Rows[I].bNew ? Blend(Gold, Paper, 0.45f) : Paper, EHataAlign::Left, 0.75f);
	}
	return Top;
}

void FHataHud::PaintFoes(FHataPaint& Paint)
{
	const AHataArena* Fight = Arena.Get();
	const hata::FighterId Locked = LockedOn();
	const float Named = RoomNameShown();
	const FBox2f Name = RoomNameBox(Paint);
	BarsHidden = 0;
	BarBoxes.Reset();
	for (const hata::Fighter& F : Fight->World()->Fighters())
	{
		const FFoe* Foe = F.team == hata::Team::Enemy ? Foes.Find(F.id) : nullptr;
		if (!Foe)
		{
			continue;
		}
		FVector2f At;
		if (F.id == Locked && Alive(F) && Project(Paint, Above(F, -4.0), At))
		{
			// At the belt: whoever bends forward for a blow brings his face down to where his chest was.
			const float Breath = 22.0f + 1.5f * HataEase::Pulse(Paint.Now, 1.2f);
			Paint.Icon(TEXT("Lock"), At.X, At.Y, Breath + 4.0f, Hex(0x0C0A09, 0.75f));
			Paint.Icon(TEXT("Lock"), At.X, At.Y, Breath, Paper);
			Paint.Disc(At.X, At.Y, 2.4f, CinnabarBright, Hex(0x0C0A09, 0.8f), 1.2f);
		}
		if (IsBoss(F))
		{
			continue;
		}
		// While the mark of his blow stands over him, that one carries the drum.
		const hata::MoveDef* Move = F.phase == hata::Phase::Startup ? MoveOf(F) : nullptr;
		const bool bMarked = Move && Move->telegraph != hata::Telegraph::None && WarningMarks.GetValueOnGameThread() >= 2;
		if (!F.unseen && !bMarked && HearsDrum(F) && Project(Paint, Above(F, 112.0), At))
		{
			PaintDrum(Paint, At.X - 65.0f * Foe->Strength, At.Y + 4.0f, 23.0f);      // beside his bar, or over his head as long as he has none
		}
		if (Fight->Boons() && Fight->Boons()->Baited(F) && Project(Paint, Above(F, 112.0), At))
		{
			// 饵旗: he has struck at it, and suffers more. On the other side of his bar, which he may not have either.
			const float Beside = At.X + 32.0f + ((Fight->Boons()->Marked() == F.id ? 60.0f : 32.0f)) * Foe->Strength;
			Paint.Disc(Beside, At.Y + 4.0f, 15.0f, Hex(0x0E0B0A, 0.88f), Thin(Gold, 0.8f), 1.4f);
			Paint.Icon(TEXT("BannerLeft"), Beside, At.Y + 4.0f, 22.0f, Gold);
		}
		if (Foe->Strength <= 0.01f || !Project(Paint, Above(F, 112.0), At))
		{
			continue;
		}
		const float Before = Paint.Alpha, Wide = 92.0f;
		// While the name of the room is there, nobody's bar lies on it or on the line that tells where to go.
		const bool bAside = Named > 0.0f && Name.Intersect(FBox2f(At - FVector2f(Wide * 0.5f + 4.0f, 32.0f), At + FVector2f(Wide * 0.5f + 28.0f, 36.0f)));
		BarsHidden += bAside ? 1 : 0;
		Paint.Alpha *= Foe->Strength * (bAside ? 1.0f - Named : 1.0f);
		DrawBar(Paint, At.X - Wide * 0.5f, At.Y, Wide, 7.0f, Foe->Health, HataColour::Health, 1.6f);
		if (Paint.Alpha > 0.1f) { BarBoxes.Add(FBox2f(At - FVector2f(Wide * 0.5f + 2.0f, 3.0f), At + FVector2f(Wide * 0.5f + 2.0f, 18.0f))); }
		const bool bBroken = F.phase == hata::Phase::Broken;
		if (Foe->Posture > 0.03f || bBroken)
		{
			DrawPosture(Paint, At.X, At.Y + 12.0f, Wide * 0.5f - 6.0f, 4.0f, Foe->Posture, bBroken);
		}
		if (bBroken)
		{
			Paint.Text(TEXT("破势"), At.X, At.Y - 18.0f, 23.0f, EHataFont::Brush, Gold, EHataAlign::Centre, 0.85f);
		}
		if (F.coverHits > 0 && F.coverHits < F.def.cover.hits)
		{
			// The bundle in his hands looks the same until it falls apart, so what it still stands is told here.
			PaintNotches(Paint, At.X, At.Y + 24.0f, F.coverHits, F.def.cover.hits, Wide - 12.0f);
		}
		if (Fight->Boons() && Fight->Boons()->Marked() == F.id)
		{
			Paint.Icon(TEXT("SchoolFire"), At.X + Wide * 0.5f + 16.0f, At.Y + 2.0f, 22.0f, CinnabarBright);      // 记仇
		}
		Paint.Alpha = Before;
	}
}

void FHataHud::PaintBoss(FHataPaint& Paint, const hata::Fighter& F)
{
	const hata::BossDef* Boss = Arena->Boss();
	const FFoe* Foe = Foes.Find(F.id);
	if (!Boss || !Foe || BossStrength <= 0.01f)
	{
		return;
	}
	const float Before = Paint.Alpha;
	Paint.Alpha *= BossStrength;
	const float T = Paint.TextScale;
	const float Wide = FMath::Min(860.0f, Paint.W - 860.0f), Left = (Paint.W - Wide) * 0.5f, Y = 88.0f;
	const bool bGuns = !Guns.empty(), bRow = RowUnder();
	const float Low = Y + (bRow ? 83.0f : 39.0f);
	// With three rows the block is high enough to hide him when he stands far up in the picture. Then its ground gives way; the words stay.
	bBossBehind = false;
	for (const hata::FighterId Id : Arena->BossBodies())
	{
		const hata::Fighter* Body = Arena->World()->Find(Id);
		for (const double Height : {68.0, 35.0})                 // his head and his chest, from the middle of his body
		{
			FVector2f At;
			bBossBehind = bBossBehind || (bRow && Body && Project(Paint, Above(*Body, Height), At) && At.X > Left - 30.0f && At.X < Left + Wide + 30.0f && At.Y > -40.0f && At.Y < Low + 14.0f);
		}
	}
	const float Ground = InkUnder();
	bBossBroken = F.phase == hata::Phase::Broken;
	Paint.Image(TEXT("Wash"), Left - 110.0f, 0.0f, Wide + 220.0f, bRow ? 214.0f : 164.0f, Thin(Ink, bRow ? 0.80f * Ground : 0.62f));
	Paint.Keep(Left, 36.0f, Wide, Low - 36.0f);
	// Of two the bar can carry the name of one: it goes with her, and nothing takes its place.
	const FString Name = HataUnits::ToText(Boss->displayName);
	Paint.Soak(Left, 54.0f, Paint.Width(Name, 40.0f * T, EHataFont::Brush), 40.0f * T, 0.72f * Ground * NameStrength);      // the wash is thin at its corner
	const float NameWide = NameStrength > 0.01f ? Paint.Text(Name, Left, 54.0f, 40.0f * T, EHataFont::Brush, Thin(Paper, NameStrength), EHataAlign::Left, 0.75f * NameStrength) : Paint.Width(Name, 40.0f * T, EHataFont::Brush);
	Paint.Soak(Left + NameWide + 18.0f, 60.0f, Paint.Width(HataUnits::ToText(Boss->title), 20.0f * T, EHataFont::Bold), 20.0f * T, 0.45f);
	Paint.Text(HataUnits::ToText(Boss->title), Left + NameWide + 18.0f, 60.0f, 20.0f * T, EHataFont::Bold, Paper, EHataAlign::Left, 0.75f);

	// One seal for each phase; a finished one is only an outline.
	const int32 Phases = static_cast<int32>(Boss->phases.size());
	for (int32 I = 0; I < Phases; ++I)
	{
		const float X = Left + Wide - 13.0f - (Phases - 1 - I) * 32.0f;
		const bool bDone = I < BossPhase, bNow = I == BossPhase;
		const float Beat = bNow && BossPhaseTime < 1.2f ? 1.0f + 0.7f * (1.0f - BossPhaseTime / 1.2f) : 1.0f;
		Paint.Round(X - 9.0f * Beat, 58.0f - 9.0f * Beat, 18.0f * Beat, 18.0f * Beat, 3.0f, bDone ? Hex(0x171311, 0.4f) : bNow ? CinnabarBright : Thin(Cinnabar, 0.75f), bDone ? PaperDim : Paper, bNow ? 2.0f : 1.4f);
	}
	Paint.Alpha = Before * HataEase::In(BossStrength, 0.1f, 0.9f);
	DrawBar(Paint, Left, Y, Wide, 17.0f, Foe->Health, HataColour::Health, 2.5f);
	for (int32 I = 1; I < Phases; ++I)
	{
		Paint.Fill(Left + Wide * Boss->phases[static_cast<size_t>(I)].healthBelow - 1.5f, Y - 5.0f, 3.0f, 27.0f, Paper);
	}
	DrawPosture(Paint, Paint.W * 0.5f, Y + 29.0f, Wide * 0.36f, 7.0f, Foe->Posture, F.phase == hata::Phase::Broken);
	if (F.phase == hata::Phase::Broken)
	{
		Paint.Text(TEXT("破势"), Paint.W * 0.5f, Y + (bRow ? 104.0f : 62.0f), 36.0f * T, EHataFont::Brush, Gold, EHataAlign::Centre, 0.85f);
	}
	if (bGuns)
	{
		PaintGuns(Paint, Left, Wide, Y + 64.0f, Ground);
	}
	else if (bFieldRow)
	{
		PaintFieldRow(Paint, Left, Wide, Y + 64.0f);
	}
	else if (Questions.bShown)
	{
		PaintQuestions(Paint, Left, Wide, Y + 64.0f);
	}
	Paint.Alpha = Before;
}

// Three marks for each row of guns: they are lit when it has fired, and one goes out with every count. When the third is out the lanes
// light up. Before his first round nobody counts, and the marks go by the clock.
int32 FHataHud::LitOf(const hata::GunRow& Row, hata::Tick Now) const
{
	const hata::BossDef* Boss = Arena.IsValid() ? Arena->Boss() : nullptr;
	const float Count = FMath::Max(1.0f, Boss ? hata::Tuned(Boss->tuning, "count_ticks", 70.0f) : 70.0f);
	return Now >= Row.lights ? 0 : FMath::Clamp(FMath::Min(3 - Row.calls, FMath::CeilToInt32((Row.lights - Now) / Count) - 1), 0, 3);
}

void FHataHud::PaintGuns(FHataPaint& Paint, float Left, float Wide, float MiddleY, float Ground)
{
	const hata::BossDef* Boss = Arena->Boss();
	const hata::Tick Now = Arena->World()->Now();
	const int32 Number = FMath::Min(static_cast<int32>(Guns.size()), static_cast<int32>(UE_ARRAY_COUNT(GunMarks)));
	const float T = FMath::Min(Paint.TextScale, 1.15f), Pitch = 36.0f, Radius = 9.5f, Final = Boss ? hata::Tuned(Boss->tuning, "thick_ticks", 18.0f) : 18.0f;
	const FLinearColor Lane = HataUiParts::WarnColour(hata::Telegraph::Projectile);
	const float Side = Pitch + Radius + 18.0f, Strip = Number > 1 ? Wide : 2.0f * (Side + 42.0f * T + 14.0f);
	Paint.Round(Left + (Wide - Strip) * 0.5f, MiddleY - 19.0f, Strip, 38.0f, 5.0f, Thin(WordGround, 0.70f * Ground));
	for (int32 I = 0; I < Number; ++I)
	{
		const hata::GunRow& Row = Guns[static_cast<size_t>(I)];
		const float Middle = Left + Wide * (I + 0.5f) / Number, First = Middle - Pitch;
		const bool bBurns = !Row.silent && Now >= Row.lights && Now <= Row.fires, bFinal = bBurns && Row.fires - Now <= Final;
		if (Number > 1)
		{
			Paint.Text(RowNames[I], Middle - Side, MiddleY, 20.0f * T, EHataFont::Bold, Row.silent ? PaperDim : Paper, EHataAlign::Right, 0.8f);
		}
		if (bBurns)
		{
			// The strip burns down to the shot. It has the colour of the lanes on the ground, and nothing else here is a strip.
			const float Share = FMath::Clamp(static_cast<float>(Row.fires - Now) / FMath::Max(1, static_cast<int32>(Row.fires - Row.lights)), 0.0f, 1.0f), High = bFinal ? 15.0f : 8.0f;
			const float Long = 2.0f * (Pitch + Radius);
			Paint.Fill(Middle - Long * 0.5f - 2.0f, MiddleY - High * 0.5f - 2.0f, Long + 4.0f, High + 4.0f, Hex(0x0C0A09, 0.88f));
			Paint.Fill(Middle - Long * 0.5f, MiddleY - High * 0.5f, Long * Share, High, bFinal ? Paper : Lane);
			Paint.Text(bFinal ? TEXT("放") : TEXT("点火"), Middle + Side, MiddleY, 20.0f * T, EHataFont::Bold, Blend(Lane, Paper, bFinal ? 1.0f : 0.35f), EHataAlign::Left, 0.85f);
			continue;
		}
		for (int32 Mark = 0; Mark < 3; ++Mark)
		{
			// The first to go out is the one on the left.
			const float X = First + Mark * Pitch;
			const bool bLit = !Row.silent && Mark >= 3 - GunMarks[I].Lit, bJustOut = !Row.silent && Mark == 2 - GunMarks[I].Lit && GunMarks[I].Since < 0.35f;
			const float Swell = bLit && GunMarks[I].Lit == 3 ? 1.0f + 0.6f * (1.0f - HataEase::Out(GunMarks[I].Since / 0.3f)) : 1.0f;
			Paint.Disc(X, MiddleY, Radius * Swell, bLit ? Gold : Hex(0x0C0A09, 0.80f), bLit ? Hex(0x0C0A09, 0.9f) : Thin(PaperDim, 0.75f), 2.0f);
			if (bJustOut)
			{
				const float Gone = GunMarks[I].Since / 0.35f;
				Paint.Arc(X, MiddleY, Radius + 13.0f * Gone, 0.0f, 1.0f, Thin(Gold, 1.0f - Gone), 3.0f);
			}
		}
		if (Row.silent)
		{
			Paint.Fill(First - Radius - 5.0f, MiddleY - 1.5f, 2.0f * (Pitch + Radius + 5.0f), 3.0f, PaperDim);
			Paint.Text(TEXT("哑了"), Middle + Side, MiddleY, 20.0f * T, EHataFont::Bold, PaperDim, EHataAlign::Left, 0.85f);
		}
		else
		{
			Paint.Text(TEXT("装药"), Middle + Side, MiddleY, 20.0f * T, EHataFont::Bold, Blend(PaperDim, Paper, 0.6f), EHataAlign::Left, 0.85f);      // what the three marks count
		}
	}
}

int32 FHataHud::RowOf(const hata::Prop& Rack) const
{
	// The racks stand on the places called rack, and the rows count these in their order: PointsNamed in BossGensai.cpp.
	const std::vector<hata::PointDef>& Points = Arena->World()->Points();
	const auto Own = std::find_if(Points.begin(), Points.end(), [&Rack](const hata::PointDef& P) { return P.id == "rack" && hata::Length(P.at - Rack.def.at) < 0.5f; });
	if (Own == Points.end())
	{
		return INDEX_NONE;
	}
	int32 Row = 0;
	for (auto P = Points.begin(); P != Points.end(); ++P)
	{
		Row += P->id == "rack" && (P->order < Own->order || (P->order == Own->order && P < Own)) ? 1 : 0;
	}
	return Row;
}

void FHataHud::SetGoal(const hata::EncounterDef* InGoal, const hata::EncounterState& State)
{
	// How it has ended stands there for a moment: with a bell and in the mound that is the point of it all.
	if (bGoal && Ended && EndedFor < 2.8f)
	{
		return;
	}
	bGoal = InGoal && State.running && Shows(InGoal->kind);
	if (bGoal)
	{
		Ended = 0;
		Goal = *InGoal;
		GoalState = State;
	}
}

// What the room asks for, where a boss has his bar: these rooms have none.
void FHataHud::PaintGoal(FHataPaint& Paint)
{
	if (GoalStrength <= 0.01f)
	{
		return;
	}
	const float Before = Paint.Alpha, T = Paint.TextScale, Wide = 600.0f, Left = (Paint.W - Wide) * 0.5f, LineY = 50.0f, BarY = 96.0f + 30.0f * FMath::Max(0.0f, T - 1.0f);
	Paint.Alpha *= GoalStrength;
	Paint.Image(TEXT("Wash"), Left - 110.0f, -14.0f, Wide + 220.0f, 164.0f, Thin(Ink, 0.92f));      // dense: it tells him what to do, also under a bright sky
	Paint.Keep(Left, LineY - 24.0f, Wide, BarY + 18.0f - LineY + 24.0f);
	const auto Alarm = [&](float WordsWide, float MiddleY, float Size)      // red ink under words that end on the right
	{
		Paint.Image(TEXT("Stroke"), Left + Wide - WordsWide - 30.0f, MiddleY - Size, WordsWide + 90.0f, Size * 2.0f, Blend(Cinnabar, Ink, 0.16f));
	};
	const auto Line = [&](const TCHAR* Name, const FString& Words, const FLinearColor& Colour, bool bAlarm = false)
	{
		const float NameWide = Paint.Text(Name, Left, LineY, 38.0f * T, EHataFont::Brush, Paper, EHataAlign::Left, 0.75f) + 20.0f;
		const float Size = FMath::Min(22.0f * T, 22.0f * T * (Wide - NameWide) / FMath::Max(1.0f, Paint.Width(Words, 22.0f * T, EHataFont::Bold)));
		const float WordsWide = Paint.Width(Words, Size, EHataFont::Bold);
		if (bAlarm) { Alarm(WordsWide, LineY + 3.0f, Size); }
		else { Paint.Soak(Left + Wide, LineY + 3.0f, WordsWide, Size, 0.55f, EHataAlign::Right); }      // the wash is thin at its end
		Paint.Text(Words, Left + Wide, LineY + 3.0f, Size, EHataFont::Bold, Colour, EHataAlign::Right, 0.8f);
	};
	if (Goal.kind == hata::EncounterKind::StandGuard)
	{
		const int32 Rounds = FMath::Max(1, static_cast<int32>(Goal.ticks / FMath::Max(1, static_cast<int32>(Goal.round.Length()))));
		const bool bWaits = GoalState.progress <= 0.0f && GoalState.left > 0;
		const int32 Now = FMath::Min(Rounds, 1 + FMath::FloorToInt32(GoalState.progress * Rounds));
		if (GoalLost > 0.0f) { Line(TEXT("站哨"), TEXT("离了哨位，他们上来拦你了"), Paper, true); }
		else if (bWaits) { Line(TEXT("站哨"), TEXT("走进圈里，站着别动"), Blend(Gold, Paper, HataEase::Pulse(Paint.Now, 0.9f))); }
		else { Line(TEXT("站哨"), FString::Printf(TEXT("别出圈。第%s轮，共%s轮"), Numeral(Now, true), Numeral(Rounds)), Paper); }
		// One stretch for each round, so that he sees how often they will fire yet. Counting the calls is up to him: it is what this room teaches.
		const float Share = GoalLost > 0.0f ? 0.0f : FMath::Clamp(GoalState.progress, 0.0f, 1.0f);
		Paint.Fill(Left - 2.0f, BarY - 9.0f, Wide + 4.0f, 18.0f, Hex(0x0C0A09, 0.86f));
		Paint.Part(TEXT("Bar"), Left, BarY - 7.0f, Wide * Share, 14.0f, FBox2f(FVector2f(0, 0), FVector2f(Share, 1)), Gold);
		for (int32 I = 1; I < Rounds; ++I) { Paint.Fill(Left + Wide * I / Rounds - 1.5f, BarY - 12.0f, 3.0f, 24.0f, Paper); }
	}
	else if (Goal.kind == hata::EncounterKind::Bell)
	{
		if (Ended == 2) { Line(TEXT("钟"), TEXT("敲响了。又来一拨"), Paper, true); }
		else if (Ended == 1) { Line(TEXT("钟"), TEXT("拦下了，没响"), Blend(Gold, Paper, 0.3f)); }
		else { Line(TEXT("钟"), TEXT("有人跑去敲钟，拦下他"), Paper); }
		PaintBellRoad(Paint, Left, Wide, BarY);
	}
	else if (Goal.kind == hata::EncounterKind::Settle)
	{
		const int32 Sit = Seated.Num(), Stand = FMath::Max(0, Goal.need - Sit);
		Line(TEXT("无名冢"), Sit == 0 ? FString(TEXT("把人引到他自己的桩边，叫他停手")) : Stand > 0 ? FString::Printf(TEXT("坐下了%s个，还有%s个在找"), Numeral(Sit), Numeral(Stand)) : FString(TEXT("都坐下了")), Stand > 0 ? Paper : Blend(Gold, Paper, 0.3f));
		PaintThoseWhoSit(Paint, Left, Wide, BarY);
	}
	else if (Goal.kind != hata::EncounterKind::Warn)
	{
		FString Words;
		FLinearColor Colour = Paper;
		bool bAlarm = false;
		const TCHAR* const Name = BannerGoal(Words, Colour, bAlarm);
		Line(Name, Words, Colour, bAlarm);
		PaintBannerGoal(Paint, Left, Wide, BarY);
	}
	else
	{
		const int32 Of = FMath::Clamp(Goal.of, 1, 8), Open = FMath::Clamp(GoalState.reached, 0, Of), Missing = Goal.need - Open;
		Line(TEXT("报信"), Missing > 0 ? FString::Printf(TEXT("还得敲开%s户"), Numeral(Missing)) : Open < Of ? FString::Printf(TEXT("够了。还有%s户睡着"), Numeral(Of - Open)) : FString(TEXT("全村都叫醒了")), Missing > 0 ? Paper : Blend(Gold, Paper, 0.3f));
		const float Pitch = 54.0f;
		for (int32 I = 0; I < Of; ++I)
		{
			const float X = Left + 22.0f + I * Pitch + (I >= Goal.need ? 16.0f : 0.0f);
			Paint.Icon(I < Open ? TEXT("HouseOpen") : TEXT("House"), X, BarY, 44.0f, I < Open ? Gold : Thin(PaperDim, 0.85f));
		}
		if (Goal.need > 0 && Goal.need < Of) { Paint.Fill(Left + 22.0f + Goal.need * Pitch - Pitch * 0.5f + 7.0f, BarY - 17.0f, 2.0f, 34.0f, Thin(Paper, 0.6f)); }
		// The torches come up the road to the houses.
		const float RoadLeft = Left + 22.0f + Of * Pitch + 18.0f, RoadRight = Left + Wide - 12.0f, Away = Goal.ticks > 0 ? FMath::Clamp(static_cast<float>(GoalState.left) / Goal.ticks, 0.0f, 1.0f) : 0.0f;
		const float Glow = HataEase::Pulse(Paint.Now, Away > 0.0f ? 1.6f : 3.0f), TorchX = FMath::Lerp(RoadLeft + 14.0f, RoadRight, Away);
		if (Away > 0.0f)
		{
			Paint.Fill(RoadLeft, BarY + 12.0f, RoadRight - RoadLeft, 3.0f, Thin(PaperDim, 0.45f));
			Paint.Fill(RoadLeft, BarY + 11.0f, TorchX - RoadLeft, 5.0f, Away < 0.25f ? CinnabarBright : Paper);
			Paint.Icon(TEXT("Torch"), TorchX, BarY - 8.0f, 42.0f + 3.0f * Glow, Blend(Hex(0xF08A32), Paper, 0.25f * Glow));
		}
		else
		{
			const TCHAR* const Come = TEXT("火把进村了");
			const float Size = 22.0f * FMath::Min(T, 1.15f), WordWide = Paint.Width(Come, Size, EHataFont::Bold);
			Alarm(WordWide, BarY, Size);
			Paint.Text(Come, Left + Wide, BarY, Size, EHataFont::Bold, Paper, EHataAlign::Right, 0.8f);
			Paint.Icon(TEXT("Torch"), Left + Wide - WordWide - 48.0f, BarY - 4.0f, 40.0f + 4.0f * Glow, Blend(Hex(0xF08A32), Paper, 0.25f * Glow));
		}
	}
	Paint.Alpha = Before;
}

void FHataHud::PaintNotches(FHataPaint& Paint, float CentreX, float Y, int32 Left, int32 Whole, float Wide) const
{
	const float Pitch = Wide / FMath::Max(1, Whole);
	for (int32 I = 0; I < Whole; ++I)
	{
		const float X = CentreX - Wide * 0.5f + I * Pitch;
		Paint.Fill(X, Y, Pitch - 1.0f, 9.0f, Hex(0x0C0A09, 0.85f));
		Paint.Fill(X + 1.5f, Y + 1.5f, Pitch - 4.0f, 6.0f, I < Left ? Hex(0xC9C178) : Hex(0x3A312B, 0.8f));
	}
}

// How long a bundle or a rack will stand cannot be seen on it. It is told only after the first hit, and only close by.
void FHataHud::PaintThings(FHataPaint& Paint, const hata::Fighter& Me)
{
	const AHataFighter* Body = Arena->BodyOf(Me.id);
	const double Floor = Body ? Body->GetActorLocation().Z - 90.0 : 0.0;
	const float Block = FMath::Min(860.0f, Paint.W - 860.0f) * 0.5f;                  // half as wide as the bar of the boss
	TArray<FBox2f, TInlineAllocator<4>> Tags;
	for (const hata::Prop& P : Arena->World()->Props())
	{
		const bool bCover = P.def.kind == hata::PropKind::Cover && P.def.carrier == hata::kNoFighter && P.def.hits > 0 && P.hitsLeft < P.def.hits;
		const bool bWorn = P.def.posture > 0.0f && P.worn > 0.0f, bNear = hata::Length(P.position - Me.position) <= 12.0f;
		// While three rows take turns he chooses which one to silence, so each rack says whose it is.
		const int32 Row = P.def.kind == hata::PropKind::Rack && Guns.size() > 1 ? RowOf(P) : INDEX_NONE;
		const bool bNamed = Row >= 0 && Row < FMath::Min(static_cast<int32>(Guns.size()), static_cast<int32>(UE_ARRAY_COUNT(RowNames)));
		FVector2f At;
		if ((!bNamed && !(bNear && (bCover || bWorn))) || !Project(Paint, HataUnits::ToWorld(P.position, Floor + 205.0), At))
		{
			continue;
		}
		if (bNamed)
		{
			// The racks stand far back, so their tops are mostly behind the count. As long as something of the rack shows below it, the
			// name hangs there; beside the count it keeps its place above the rack.
			const float Size = 20.0f * FMath::Min(Paint.TextScale, 1.15f), Half = Paint.Width(RowNames[Row], Size, EHataFont::Bold) * 0.5f + 9.0f, High = Size * 1.6f;
			const bool bUnder = FMath::Abs(At.X - Paint.W * 0.5f) < Block + Half + 10.0f;
			const float Least = bUnder ? TopOfMarks() - 40.0f : High + 14.0f;
			FVector2f Foot;
			const bool bShows = At.Y > Least || (Project(Paint, HataUnits::ToWorld(P.position, Floor), Foot) && Foot.Y > Least);
			const float Ground = bUnder && At.Y < Least ? InkUnder() : 1.0f;                // he may stand there as well
			At.Y = FMath::Max(At.Y, Least);
			if (bUnder && bBossBroken && FMath::Abs(At.X - Paint.W * 0.5f) < Half + 60.0f * Paint.TextScale)
			{
				At.Y = FMath::Max(At.Y, Least + 24.0f + 28.0f * Paint.TextScale);              // below the word for his broken posture
			}
			const auto Box = [&At, Half, High] { return FBox2f(FVector2f(At.X - Half, At.Y - 6.0f - High), FVector2f(At.X + Half, At.Y - 6.0f)); };
			for (const FBox2f& Other : Tags)                      // seen from the side they stand one behind the other
			{
				if (Other.Intersect(Box())) { At.Y = Other.Max.Y + High + 10.0f; }
			}
			if (bShows)
			{
				Tags.Add(Box());
				Paint.Round(At.X - Half, At.Y - 6.0f - High, Half * 2.0f, High, 4.0f, Thin(WordGround, 0.76f * Ground));
				Paint.Text(RowNames[Row], At.X, At.Y - 6.0f - High * 0.5f, Size, EHataFont::Bold, Paper, EHataAlign::Centre, 0.8f);
			}
		}
		if (bCover)
		{
			PaintNotches(Paint, At.X, At.Y, P.hitsLeft, P.def.hits, 84.0f);
		}
		else if (bWorn && bNear)
		{
			const float Share = 1.0f - Part(P.worn, P.def.posture);
			Paint.Fill(At.X - 44.0f, At.Y, 88.0f, 9.0f, Hex(0x0C0A09, 0.85f));
			Paint.Fill(At.X - 42.5f, At.Y + 1.5f, 85.0f * Share, 6.0f, Posture);
		}
	}
}

void FHataHud::PaintHindrance(FHataPaint& Paint, const hata::Fighter& Me)
{
	constexpr int32 Torn = 30;                                   // a dodge shortens the hold to this
	const bool bHeld = Me.phase == hata::Phase::Held;
	const int32 Left = bHeld ? Me.holdTicks - Me.phaseTick : Me.slowTicks, Whole = FMath::Max(1, bHeld ? static_cast<int32>(Me.holdTicks) : SlowWhole);
	const float T = Paint.TextScale, Row = 25.0f * T * 1.15f;                        // half as high as the ink of a line
	// Clear of the line that teaches, which stands below it: with large letters the two used to touch.
	const float Y = FMath::Min(Paint.H * 0.79f, FHataLessons::MiddleY(Paint.H) - Row - 30.0f - 15.0f - Row);
	float Wide = 0.0f;
	if (!bHeld)
	{
		Wide = HataUiParts::KeyLine(Paint, Ui, TEXT("绳子缠住了脚，闪不开，按"), EHataUiAct::Light, TEXT("割断"), Y, 25.0f * T, Paper);
	}
	else if (Me.holdTicks <= Torn)
	{
		Wide = HataUiParts::KeyLine(Paint, Ui, TEXT("快挣开了"), EHataUiAct::Count, TEXT(""), Y, 25.0f * T, Gold);
	}
	else if (Me.stamina < Me.def.dodgeCost)
	{
		Wide = HataUiParts::KeyLine(Paint, Ui, TEXT("被叉住了，气力不够，挣不动"), EHataUiAct::Count, TEXT(""), Y, 25.0f * T, CinnabarBright);
	}
	else
	{
		Wide = HataUiParts::KeyLine(Paint, Ui, TEXT("被叉住了，按"), EHataUiAct::Dodge, TEXT("挣脱"), Y, 25.0f * T, Paper);
	}
	// How long it goes on by itself.
	const float Bar = FMath::Max(260.0f, Wide), Share = FMath::Clamp(static_cast<float>(Left) / Whole, 0.0f, 1.0f), BarY = Y + Row + 6.0f;
	Paint.Fill((Paint.W - Bar) * 0.5f - 2.0f, BarY - 2.0f, Bar + 4.0f, 11.0f, Hex(0x0C0A09, 0.86f));
	Paint.Fill((Paint.W - Bar * Share) * 0.5f, BarY, Bar * Share, 7.0f, bHeld ? CinnabarBright : PaperDim);
	Paint.Keep((Paint.W - Bar) * 0.5f, BarY - 2.0f, Bar, 11.0f);
}

void FHataHud::Warning(FHataPaint& Paint, hata::Telegraph Kind, HataUiParts::EShot Shot, float X, float Y, float Size, float Progress, float SecondsLeft, bool bWord)
{
	const FLinearColor Colour = HataUiParts::WarnColour(Kind);
	const bool bPlain = Kind == hata::Telegraph::Normal;
	const float R = Size * 0.5f * (bPlain ? 0.80f : 1.0f);
	Progress = FMath::Clamp(Progress, 0.0f, 1.0f);
	const bool bNow = SecondsLeft <= 0.12f;
	Paint.Disc(X, Y, R + 3.0f, bNow ? Thin(Colour, 0.95f) : Hex(0x0E0B0A, 0.78f), bNow ? Paper : Hex(0x0E0B0A, 0.9f), 2.0f);
	Paint.Icon(HataUiParts::WarnPicture(Kind, Shot), X, Y, R * (bPlain ? 1.95f : 1.36f), bNow ? Ink : Colour);
	// The ring falls onto the rim exactly when the blow does.
	const float Ring = R + 5.0f + (1.0f - Progress) * R * 1.35f;
	Paint.Arc(X, Y, Ring, 0.0f, 1.0f, Hex(0x0E0B0A, 0.55f * FMath::Min(1.0f, Progress * 5.0f)), 6.5f);
	Paint.Arc(X, Y, Ring, 0.0f, 1.0f, Thin(bNow ? Paper : Colour, FMath::Min(1.0f, Progress * 5.0f)), 3.4f);
	const TCHAR* Word = HataUiParts::WarnWord(Kind, Shot);
	if (bWord && *Word)
	{
		// The ring passes over this place on its way in, so the word lies on a dark strip in front of it.
		const float Letters = WordSize(Paint), Half = Paint.Width(Word, Letters, EHataFont::Bold) * 0.5f + 9.0f, High = Letters * 0.66f;
		Paint.Round(X - Half, Y + R + 24.0f - High, Half * 2.0f, High * 2.0f, 5.0f, Hex(0x0E0B0A, 0.86f), Thin(Colour, 0.55f), 1.0f);
		Paint.Text(Word, X, Y + R + 24.0f, Letters, EHataFont::Bold, Blend(Colour, Paper, 0.45f), EHataAlign::Centre, 0.9f);
	}
}

void FHataHud::PaintWarnings(FHataPaint& Paint, const hata::Fighter& Me)
{
	const AHataArena* Fight = Arena.Get();
	if (Fight->AreApart()) { return; }                                // the field stands still while they talk, and nobody is about to strike
	const FBox2f Seen(FVector2f(0.0f, -260.0f), FVector2f(Paint.W, Paint.H - 90.0f));
	// bWedge: he is out of view, or his mark could not stay over his head, so a wedge shows the way to him. Due: seconds until it meets the hero; whoever has run
	// past him meets nobody any more. Lies: where he is from left to right, however far out of the picture.
	struct FMark { FVector2f At, Head; hata::Telegraph Kind; HataUiParts::EShot Shot; float Size, Progress, SecondsLeft, Radians, Due, Lies; hata::FighterId Who; bool bWedge, bDrum, bPast; };
	TArray<FMark, TInlineAllocator<16>> Marks;
	FVector Eye = FVector::ZeroVector;
	FRotator Look = FRotator::ZeroRotator;
	if (const APlayerController* Player = Ui.Player())
	{
		Player->GetPlayerViewPoint(Eye, Look);
	}
	const FVector Right = FRotationMatrix(Look).GetScaledAxis(EAxis::Y);
	const float Letters = WordSize(Paint);
	constexpr float Past = 1000.0f;                              // seconds
	// What there is of a mark to its left and right, with its word and its wedge.
	const auto Reach = [&](const FMark& One, float Way)
	{
		const float Word = FMath::Max(One.Size * 0.5f + 5.0f, Paint.Width(HataUiParts::WarnWord(One.Kind, One.Shot), Letters, EHataFont::Bold) * 0.5f + 9.0f);
		return FMath::Max(Word, One.bWedge ? FMath::Sin(One.Radians) * Way * (One.Size * 0.5f + 39.0f) + 25.0f : 0.0f);
	};
	// Between which places its middle may stand: a mark that lies under the list of his boons or on that of his keys warns nobody.
	const auto Free = [&](const FMark& One)
	{
		FVector2f Ends(FMath::Max(80.0f, Reach(One, -1.0f)), Paint.W - FMath::Max(80.0f, Reach(One, 1.0f)));
		for (const FBox2f& List : ListBoxes)
		{
			if (One.At.Y + One.Size * 0.5f + 24.0f + Letters * 0.66f < List.Min.Y || One.At.Y - One.Size * 0.5f - 5.0f > List.Max.Y) { continue; }
			if (List.GetCenter().X < Paint.W * 0.5f) { Ends.X = FMath::Max(Ends.X, List.Max.X + 12.0f + Reach(One, -1.0f)); }
			else { Ends.Y = FMath::Min(Ends.Y, List.Min.X - 12.0f - Reach(One, 1.0f)); }
		}
		return Ends;
	};
	const auto Mark = [&](const FVector& Head, const hata::MoveDef& Move, hata::Telegraph Kind, float Size, float Progress, float SecondsLeft, float Due, hata::FighterId Who = hata::kNoFighter, bool bDrum = false)
	{
		FMark New{FVector2f::ZeroVector, FVector2f::ZeroVector, Kind, HataUiParts::ShotOf(Move), Size, Progress, SecondsLeft, 0.0f, Due, 0.0f, Who, false, bDrum, Due >= Past};
		bool bEdge = false;
		// Half of a man can stand in the picture when his head is just outside: he counts as seen as long as a shoulder is.
		FVector2f Shoulder;
		if (Project(Paint, Head, New.At) && (Seen.IsInside(New.At) || (Project(Paint, Head + Right * (New.At.X < 0.0f ? 50.0 : -50.0), Shoulder) && Seen.IsInside(Shoulder))))
		{
			// Above the bar of the attacker, with room for the word between the two. The head of somebody close can be above
			// the picture; the mark then stays at the upper edge.
			New.Head = New.At;
			New.Lies = New.At.X;
			New.At.Y = FMath::Max(New.At.Y - Size * 0.5f - 44.0f, TopOfMarks());
		}
		else
		{
			bEdge = New.bWedge = true;
			Rim(Paint, Head, New.At, New.Radians);
			const float Aside = FMath::Sin(New.Radians);
			New.Lies = FMath::Abs(Aside) > 0.3f ? Paint.W * (0.5f + FMath::Sign(Aside)) + New.At.X * 0.01f : New.At.X;      // of two on the same side the place on the rim decides
		}
		// Neither the word below it nor its wedge may reach into a line at the bottom: that line would cover them, or they the key on it.
		const float Word = Size * 0.5f + 24.0f + Letters * 0.66f, Wedge = New.bWedge ? (Size * 0.5f + 39.0f) * FMath::Max(0.0f, -FMath::Cos(New.Radians)) + 30.0f : 0.0f;
		New.At.Y = FMath::Min(New.At.Y, FMath::Max(TopOfMarks(), Ui.Lowest() - FMath::Max(Word, Wedge) - 6.0f));
		FVector2f Ends = Free(New);
		if (!bEdge && (New.At.X < Ends.X || New.At.X > Ends.Y) && FMath::Abs(New.Head.X - FMath::Clamp(New.At.X, Ends.X, Ends.Y)) > Size * 0.75f)
		{
			// As long as he can be seen, his mark stays with him. Here it cannot, so it points at him.
			New.bWedge = true;
			New.Radians = New.Head.X < Ends.X ? -UE_HALF_PI : UE_HALF_PI;
			Ends = Free(New);
		}
		New.At.X = FMath::Clamp(New.At.X, Ends.X, Ends.Y);
		New.bWedge &= !New.bPast;
		if (WarningMarks.GetValueOnGameThread() >= (bEdge ? 1 : 2))
		{
			Marks.Add(New);
		}
	};
	for (const hata::Fighter& F : Fight->World()->Fighters())
	{
		const hata::MoveDef* Move = MoveOf(F);
		const bool bRuns = Move && Move->telegraph == hata::Telegraph::Charge && F.phase == hata::Phase::Active;       // on his way he is as dangerous as before it: the mark stays until the run is over
		if (F.team != hata::Team::Enemy || (F.phase != hata::Phase::Startup && !bRuns) || !Move || Move->telegraph == hata::Telegraph::None)
		{
			continue;
		}
		const float Startup = FMath::Max(1.0f, static_cast<float>(F.action.startup));      // not the move's: a boon can lengthen it
		const float Left = bRuns ? 0.0f : FMath::Max(0.0f, Startup - F.phaseTick + F.hitstop) / hata::kTicksPerSecond;
		// Once he runs it counts how soon he is here, and nothing any more when he is past.
		const float Ahead = hata::Dot(Me.position - F.position, F.facing), Due = !bRuns ? Left : Ahead < -0.4f ? Past : FMath::Max(0.0f, Ahead) / FMath::Max(1.0f, hata::Length(F.desiredVelocity));
		Mark(Above(F, IsBoss(F) ? 124.0 : 112.0), *Move, Move->telegraph, IsBoss(F) ? 74.0f : 60.0f, bRuns ? 1.0f : F.phaseTick / Startup, Left, Due, F.id, HearsDrum(F));
	}
	// Shots that come from out of view and will pass close to the hero.
	for (const hata::Projectile& Shot : Fight->World()->Projectiles())
	{
		const hata::Fighter* Owner = Fight->World()->Find(Shot.owner);
		const hata::Vec2 Away = Me.position - Shot.position;
		const float Speed = hata::Length(Shot.velocity), Ahead = Speed > 0.0f ? hata::Dot(Away, Shot.velocity) / Speed : 0.0f;
		const float Beside = FMath::Sqrt(FMath::Max(0.0f, hata::Dot(Away, Away) - Ahead * Ahead));
		FVector2f At;
		const FVector Where = HataUnits::ToWorld(Shot.position, Above(Me, 30.0).Z);
		const hata::MoveDef* Move = Owner && Shot.moveIndex >= 0 && Shot.moveIndex < static_cast<int32>(Owner->def.moves.size()) ? &Owner->def.moves[static_cast<size_t>(Shot.moveIndex)] : nullptr;
		if (!Move || Owner->team != hata::Team::Enemy || Ahead <= 0.0f || Beside > 1.6f || (Project(Paint, Where, At) && Seen.IsInside(At)))
		{
			continue;
		}
		const float Seconds = Ahead / Speed;
		Mark(Where, *Move, hata::Telegraph::Projectile, 60.0f, 1.0f - Seconds / 0.6f, Seconds, Seconds);
	}
	// The most urgent mark keeps its place and is drawn last; others that would cover it move aside, to the side on which their man is. Where there is no room on
	// that side it makes room for them: beside it on the wrong side the wedge of one would point at the mark of the other, and the two would change places as
	// soon as the other one becomes more urgent. Only where that does not help either they go below it.
	Marks.StableSort([](const FMark& A, const FMark& B) { return A.Due < B.Due; });
	const auto Fits = [](float X, const FVector2f& Ends) { return X > Ends.X - 20.0f && X < Ends.Y + 20.0f; };
	bool bMoved = true;
	for (int32 Pass = 0; bMoved && Pass < 4; ++Pass)
	{
		bMoved = false;
		for (int32 I = 1; I < Marks.Num(); ++I)
		{
			for (int32 J = 0; J < I; ++J)
			{
				FMark &Gives = Marks[I], &Keeps = Marks[J];
				const FVector2f Apart = Gives.At - Keeps.At;
				const float Need = (Gives.Size + Keeps.Size) * 0.5f + 26.0f;
				const float Beside = FMath::Max(Need, Letters * 3.6f + 24.0f);       // the longest word has three letters
				if (FMath::Abs(Apart.X) >= Beside - 0.5f || FMath::Abs(Apart.Y) >= Need) { continue; }
				const float Side = Gives.Lies < Keeps.Lies ? -1.0f : 1.0f, Word = 24.0f + Letters * 0.66f;
				const FVector2f Ends = Free(Gives);
				const float Aside = Keeps.At.X + Side * Beside, Edge = Side < 0.0f ? Ends.X : Ends.Y, Below = Keeps.At.Y + (Keeps.Size + Gives.Size) * 0.5f + Word + 14.0f;
				bMoved = true;
				if (Fits(Aside, Ends)) { Gives.At.X = Aside; }
				else if (Fits(Edge - Side * Beside, Free(Keeps)))
				{
					Gives.At.X = Edge;
					Keeps.At.X = Edge - Side * Beside;
				}
				else if (Below + Gives.Size * 0.5f + Word < Ui.Lowest())
				{
					Gives.At.Y = Below;
					const FVector2f There = Free(Gives);
					Gives.At.X = FMath::Clamp(Gives.At.X, There.X, There.Y);
				}
				else { Gives.At.X = Keeps.At.X - Side * Beside; }
			}
		}
	}
	MarkBoxes.Reset();
	MarkOf.Reset();
	const float Whole = Paint.Alpha;
	for (const FMark& One : Marks)
	{
		MarkOf.Add(One.Who, {One.At, One.Lies, One.bPast});
		const float Ring = One.Size * 1.04f;                       // the ring that closes begins about twice as wide as the mark
		MarkBoxes.Add(FBox2f(One.At - FVector2f(Ring, Ring), One.At + FVector2f(Ring, Ring)));
	}
	for (int32 I = Marks.Num() - 1; I >= 0; --I)
	{
		const FMark& M = Marks[I];
		Paint.Alpha = Whole * (M.bPast ? 0.5f : 1.0f);
		if (M.bWedge)
		{
			// The wedge points at the attacker, and it grows as the blow comes nearer.
			const FVector2f Way(FMath::Sin(M.Radians), -FMath::Cos(M.Radians));
			const FVector2f Tip = M.At + Way * (M.Size * 0.5f + 34.0f + 5.0f * HataEase::Pulse(Paint.Now, 3.0f));
			Paint.Icon(TEXT("Edge"), Tip.X, Tip.Y, 50.0f + 10.0f * M.Progress, Hex(0x0E0B0A, 0.8f), M.Radians);
			Paint.Icon(TEXT("Edge"), Tip.X, Tip.Y, 40.0f + 10.0f * M.Progress, HataUiParts::WarnColour(M.Kind), M.Radians);
			Paint.Marks.Add(FBox2f(Tip - FVector2f(25.0f), Tip + FVector2f(25.0f)));
		}
		Warning(Paint, M.Kind, M.Shot, M.At.X, M.At.Y, M.Size, M.Progress, M.SecondsLeft, true);
		if (M.bDrum) { PaintDrum(Paint, M.At.X + M.Size * 0.46f, M.At.Y - M.Size * 0.42f, 25.0f); }      // no cut stops this one
		const FVector2f Half(FMath::Max(M.Size * 0.5f + 5.0f, Paint.Width(HataUiParts::WarnWord(M.Kind, M.Shot), Letters, EHataFont::Bold) * 0.5f + 9.0f), M.Size * 0.5f + 5.0f);
		Paint.Marks.Add(FBox2f(M.At - Half, M.At + FVector2f(Half.X, M.Size * 0.5f + 24.0f + Letters * 0.66f)));
	}
	Paint.Alpha = Whole;
}

const FString& FHataHud::Title() const
{
	const FHataFacts& Facts = Ui.Facts();
	const bool bKnows = OpenedAt.IsValid() && (!Arena.IsValid() || OpenedAt == Arena);
	return Facts.RoomSign.IsEmpty() || bKnows ? Facts.RoomName : Facts.RoomSign;
}

float FHataHud::RoomNameShown() const
{
	const FHataFacts& Facts = Ui.Facts();
	const bool bGone = RoomTime > RoomStay || RoomHush >= 1.0f || Facts.RoomName.IsEmpty() || Facts.RoomKind == hata::RoomKind::Boss;      // a boss brings his own name
	return bGone ? 0.0f : (1.0f - RoomHush) * FMath::Min(HataEase::In(RoomTime, PlateComes, 0.5f), 1.0f - HataEase::In(RoomTime, RoomStay - 0.8f, 0.8f));
}

FBox2f FHataHud::RoomNameBox(FHataPaint& Paint) const
{
	const FHataFacts& Facts = Ui.Facts();
	const float T = Paint.TextScale, X = Paint.W * 0.5f, Y = Paint.H * 0.27f;
	const float Goes = Facts.Goal.IsEmpty() || Facts.bRoomAsks ? 0.0f : Paint.Width(Facts.Goal, 25.0f * T, EHataFont::Bold) + 24.0f;
	const float Half = 0.5f * FMath::Max(Goes, FMath::Max(360.0f, Paint.Width(Title(), 66.0f * T, EHataFont::Brush) + 170.0f));
	return FBox2f(FVector2f(X - Half, Y - 58.0f), FVector2f(X + Half, Goes > 0.0f ? Y + 82.0f + 18.0f * T : Y + 58.0f));
}

void FHataHud::PaintRoomName(FHataPaint& Paint)
{
	const FHataFacts& Facts = Ui.Facts();
	const float Before = Paint.Alpha, Shown = RoomNameShown();
	if (Shown <= 0.0f)
	{
		return;
	}
	Paint.Alpha *= Shown;
	const float X = Paint.W * 0.5f, Y = Paint.H * 0.27f, T = Paint.TextScale;
	const FString& Name = Title();
	const float Wide = FMath::Max(360.0f, Paint.Width(Name, 66.0f * T, EHataFont::Brush) + 170.0f);
	const float Drawn = HataEase::Out((RoomTime - PlateComes) / 0.7f);
	// The brush runs dry before the last letters, and there the sky would show through.
	Paint.Soak(X - 14.0f, Y, Paint.Width(Name, 66.0f * T, EHataFont::Brush), 66.0f * T, 0.72f * Drawn, EHataAlign::Centre);
	Paint.Part(TEXT("Stroke"), X - Wide * 0.5f, Y - 58.0f, Wide * Drawn, 116.0f, FBox2f(FVector2f(0.0f, 0.0f), FVector2f(Drawn, 1.0f)), Thin(Ink, 0.86f));
	Paint.Text(Name, X - 14.0f, Y, 66.0f * T, EHataFont::Brush, Thin(Paper, HataEase::In(RoomTime, 0.45f, 0.4f)), EHataAlign::Centre);
	if (!Facts.Goal.IsEmpty() && !Facts.bRoomAsks)
	{
		// Where the chapter leads. Of a room that itself asks for something, that alone is told, and nothing before it is time.
		const float Told = HataEase::In(RoomTime, 0.7f, 0.5f);
		Paint.Soak(X, Y + 82.0f, Paint.Width(Facts.Goal, 25.0f * T, EHataFont::Bold), 25.0f * T, 0.90f * Told, EHataAlign::Centre);
		Paint.Text(Facts.Goal, X, Y + 82.0f, 25.0f * T, EHataFont::Bold, Thin(Paper, Told), EHataAlign::Centre, 0.85f);
	}
	Paint.Alpha = Before;
}

void FHataHud::PaintPrompt(FHataPaint& Paint, const FString& Text, bool bHold)
{
	const hata::Fighter* Me = Arena.IsValid() ? Arena->PlayerState() : nullptr;
	if (Me && Hindered(*Me))
	{
		return;                                                  // that line has the place, and he cannot use anything now
	}
	// feat/game writes the key into the text, "[E] 交谈". The picture of the key says it better.
	FString Words = Text;
	int32 Close = INDEX_NONE;
	if (Words.StartsWith(TEXT("[")) && Words.FindChar(TEXT(']'), Close))
	{
		Words = Words.RightChop(Close + 1).TrimStart();
	}
	const float T = Paint.TextScale, Size = 27.0f * T, KeySize = 36.0f * T;
	const FKey Key = Ui.KeyFor(EHataUiAct::Interact);
	const FString Press = bHold ? TEXT("按住") : TEXT("");
	const float KeyWide = HataUiInput::KeyWidth(Paint, Key, Ui.Device(), KeySize), WordWide = Paint.Width(Words, Size, EHataFont::Bold), PressWide = bHold ? Paint.Width(Press, Size, EHataFont::Bold) + 14.0f : 0.0f;
	const FString Price = WhatLeavingCosts();
	const float Small = 21.0f * T, PriceWide = Price.IsEmpty() ? 0.0f : Paint.Width(Price, Small, EHataFont::Bold);
	const float Wide = PressWide + KeyWide + 14.0f + WordWide, X = (Paint.W - Wide) * 0.5f, Y = Paint.H * 0.79f - PromptRise() * T;
	Paint.Image(TEXT("Stroke"), X - 70.0f, Y - 42.0f, Wide + 170.0f, 84.0f, Thin(Ink, 0.84f));
	Paint.Keep(X - 40.0f, Y - 42.0f, Wide + 80.0f, 84.0f);
	if (!Price.IsEmpty() && PriceStrength > 0.01f)
	{
		const float Before = Paint.Alpha;
		Paint.Alpha *= PriceStrength;
		const float PriceY = Y + 21.0f * T + Small + 12.0f;
		for (int32 I = 0; I < 2; ++I) { Paint.Soak(Paint.W * 0.5f, PriceY, PriceWide, Small, 0.85f, EHataAlign::Centre); }
		Paint.Image(TEXT("Stroke"), (Paint.W - PriceWide) * 0.5f - 50.0f, PriceY - Small * 1.05f, PriceWide * 1.12f + 100.0f, Small * 2.1f, Thin(Ink, 0.80f));
		Paint.Text(Price, Paint.W * 0.5f, PriceY, Small, EHataFont::Bold, Paper, EHataAlign::Centre, 0.8f);
		Paint.Keep((Paint.W - PriceWide) * 0.5f, PriceY - Small * 0.8f, PriceWide, Small * 1.6f);
		Paint.Alpha = Before;
	}
	Paint.Text(Press, X, Y, Size, EHataFont::Bold, Paper);
	HataUiInput::DrawKey(Paint, Key, Ui.Device(), X + PressWide, Y, KeySize, false);
	Paint.Text(Words, X + PressWide + KeyWide + 14.0f, Y, Size, EHataFont::Bold, Paper);
	if (bHold)
	{
		// The line fills while the key is down, and empties at once when something interrupts him.
		const float Share = bGoal ? FMath::Clamp(GoalState.progress, 0.0f, 1.0f) : 0.0f, LineY = Y + KeySize * 0.5f + 9.0f;
		Paint.Fill(X - 2.0f, LineY - 2.0f, Wide + 4.0f, 11.0f, Hex(0x0C0A09, 0.86f));
		Paint.Part(TEXT("Bar"), X, LineY, Wide * Share, 7.0f, FBox2f(FVector2f(0, 0), FVector2f(Share, 1)), Gold);
	}
}
}
