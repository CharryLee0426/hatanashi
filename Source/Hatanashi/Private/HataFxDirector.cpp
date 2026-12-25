// What the arena reports, and what has to be looked at in every frame. The effects themselves are in HataFxDraw.cpp.
#include "HataFxDirector.h"
#include "HataFighter.h"
#include "HataFxCamera.h"
#include "HataFxLibrary.h"
#include "HataFxPalette.h"
#include "HataFxSettings.h"
#include "HataFxSound.h"
#include "HataFxSweep.h"
#include "HataFighterVisual.h"
#include "HataMarker.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	using hata::HitOutcome;
	using hata::Phase;
	using hata::Telegraph;

	constexpr float FxMsPerTick = 1000.0f / hata::kTicksPerSecond;
	constexpr float FxArrowHeight = 130.0f;                    // as in AHataArena, which sweeps the shots at this height

	const hata::MoveDef* FxMoveOf(const hata::Fighter& F) { return F.moveIndex >= 0 && F.moveIndex < int32(F.def.moves.size()) ? &F.def.moves[F.moveIndex] : nullptr; }
	bool FxKnows(const hata::Fighter& F, const std::string& Id) { return F.def.moves.end() != std::find_if(F.def.moves.begin(), F.def.moves.end(), [&](const hata::MoveDef& M) { return M.id == Id; }); }
	bool FxEndsWith(const std::string& Text, std::string_view End) { return Text.size() >= End.size() && Text.compare(Text.size() - End.size(), End.size(), End) == 0; }
	bool FxIsBoss(const hata::Fighter& F) { return F.def.id.rfind("boss_", 0) == 0; }
	FVector FxToward(hata::Vec2 Way) { return HataUnits::ToWorld(Way).GetSafeNormal(); }          // ToWorld turns metres into centimetres
	float FxTicksLeft(const hata::Fighter& F) { return float(F.action.startup - F.phaseTick); }      // ticks of the wind-up

	// The HUD draws marks of its own, with a word under each: 1 at the edge of the screen, 2 also above the attackers. Two marks
	// for one attack would only confuse, so ours is left out wherever the HUD has one.
	int32 FxHudMarks()
	{
		const IConsoleVariable* Hud = IConsoleManager::Get().FindConsoleVariable(TEXT("hata.Ui.WarningMarks"));
		return Hud ? Hud->GetInt() : 0;
	}
}

void AHataFxDirector::Attach(AHataArena* InArena, const FString& RoomId)
{
	if (AHataArena* Old = Arena.Get())
	{
		Old->OnHit.RemoveAll(this);
		Old->OnPhase.RemoveAll(this);
		Old->OnMechanic.RemoveAll(this);
		Old->OnShot.RemoveAll(this);
	}
	TellCloth();
	KnowWater();
	Arena = InArena;
	Room = RoomId;
	Tracks.Reset();
	Warnings.Reset();
	Marked = hata::kNoFighter;
	bWarded = false;
	Shots.Reset();
	Forget();
	ForgetTown();
	ForgetRed();
	ForgetLast();
	for (FArrow& Arrow : Arrows)
	{
		Arrow.FreeAt = 0.0f;                                   // arrows of the last room
	}
	if (InArena)
	{
		InArena->OnHit.AddUObject(this, &AHataFxDirector::OnHit);
		InArena->OnPhase.AddUObject(this, &AHataFxDirector::OnPhase);
		InArena->OnMechanic.AddUObject(this, &AHataFxDirector::OnMechanic);
		InArena->OnShot.AddUObject(this, &AHataFxDirector::OnShot);
	}
	Bare = Audio->Entry("roomGround", RoomId);
	Bare = Bare.IsEmpty() ? FString(TEXT("mud")) : Bare;
	// The village at the very end is loaded by itself and is in no chapter, so the tables name it as they name the hall of the ending.
	FString Ambience = Audio->Entry("ambience", RoomId == TEXT("room_ch5_home") ? FString(TEXT("ending_home")) : RoomId);
	Ambience = Ambience.IsEmpty() ? Audio->Entry("ambience", TEXT("default")) : Ambience;
	bAshes = Ambience == TEXT("AmbFire");
	FindFires();
	TArray<FVector> Places;
	for (const FFire& Fire : Fires)
	{
		Places.Add(Fire.At);
	}
	Audio->Ambience(Ambience, Places);
	Score = Audio->Entry("beatMusic", RoomId);
	Audio->Music(Audio->Entry("music", RoomId), 0.0f, 2.5f);       // a piece that keeps time waits for the first match
}

void AHataFxDirector::Tick(float DeltaSeconds)
{
	const double Began = FPlatformTime::Seconds();
	Super::Tick(DeltaSeconds);
	Now = float(GetWorld()->GetTimeSeconds());
	if (bShown)
	{
		PlayWarnings();
		for (FGround& Ground : Grounds)
		{
			Ground.bKept = false;
		}
		int32 MarkSlot = 0;
		GlowSlot = 0;
		if (const hata::CombatWorld* World = Arena.IsValid() ? Arena->World() : nullptr)
		{
			for (const hata::Fighter& Fighter : World->Fighters())
			{
				FTrack& Track = Tracks.FindOrAdd(Fighter.id);
				Follow(Fighter, Track, DeltaSeconds);
				DrawWarning(Fighter, Track, MarkSlot);
				DrawSign(Fighter, Track, MarkSlot);
				DrawGunner(Fighter, Track, DeltaSeconds);
				DrawFuse(Fighter, DeltaSeconds);
				DrawCannon(Fighter, Track, DeltaSeconds);
				if (Track.Phase == Phase::Held && Fighter.phase != Phase::Held && hata::InFight(Fighter))
				{
					Audio->PlayAt(Audio->Entry("phase", TEXT("Held"), "onRelease"), Chest(Fighter));
					Scraps(Chest(Fighter), FVector::UpVector, 8, 1, 9.0f, HataPalette::Hemp * 1.6f, float(Feet(Fighter).Z) + 1.0f, 210.0f);
				}
				Track.Phase = Fighter.phase;
				if (Track.LandsAt > 0.0f && Now >= Track.LandsAt)
				{
					Track.LandsAt = 0.0f;
					Fall(Fighter);
				}
			}
			FollowGround(DeltaSeconds);
			FollowShots(DeltaSeconds);
			FollowBoons(DeltaSeconds);
			FollowTown(DeltaSeconds);
			FollowScore();
			FollowRed(DeltaSeconds);
			FollowLast(DeltaSeconds);
		}
		for (int32 Slot = MarkSlot; Slot < MarksShown; ++Slot)
		{
			Sheets.Put(EHataSheet::Mark, Slot, FHataSheets::FNumbers(InPlace, 0.0f));
		}
		MarksShown = MarkSlot;
		for (int32 Slot = GlowSlot; Slot < GlowsShown; ++Slot)
		{
			Sheets.Put(EHataSheet::Glow, Slot, FHataSheets::FNumbers(InPlace, 0.0f));
		}
		GlowsShown = GlowSlot;
		for (FGround& Ground : Grounds)                       // a shape nobody asked for in this frame fades within a fifth of a second
		{
			if (!Ground.bKept && Ground.Strength > 0.0f)
			{
				Ground.Strength = FMath::Max(0.0f, Ground.Strength - DeltaSeconds * 5.0f);
				Ground.Look->SetScalarParameterValue(TEXT("Strength"), Ground.Strength);
				Ground.Decal->SetVisibility(Ground.Strength > 0.0f);
				Ground.Owner = Ground.Strength > 0.0f ? Ground.Owner : hata::kNoFighter;
			}
		}
		TendFires(DeltaSeconds);
	}
	Audio->Tick(DeltaSeconds);
	TickMs = (FPlatformTime::Seconds() - Began) * 1000.0 + EventMs;
	EventMs = 0.0;
}

// ---- Warnings ----

void AHataFxDirector::PlayWarnings()
{
	// Two enemies who begin the same kind of attack in the same tick are heard once, from the one closer to the player.
	const hata::Fighter* Me = Player();
	const auto Distance = [&](const FWarning& W) { const hata::Fighter* F = Arena.IsValid() && Arena->World() ? Arena->World()->Find(W.Who) : nullptr; return F && Me ? hata::Length(F->position - Me->position) : 1.0e6f; };
	Warnings.StableSort([&](const FWarning& A, const FWarning& B) { return Distance(A) < Distance(B); });
	uint32 Heard = 0;
	for (const FWarning& One : Warnings)
	{
		const uint32 Bit = One.bGun ? 1u << 31 : 1u << uint32(One.Kind);
		const hata::Fighter* Fighter = Arena.IsValid() && Arena->World() ? Arena->World()->Find(One.Who) : nullptr;
		const FTrack* Track = Tracks.Find(One.Who);
		if (Track && Audio->Says("mechanicState", Track->State, "insteadOfTelegraph"))
		{
			continue;                                          // what he does has a sound of its own that says more, and two warnings at once say less
		}
		if (Fighter && !(Heard & Bit))
		{
			Heard |= Bit;
			AHataFighter* Body = Arena->BodyOf(One.Who);
			Audio->PlayAt(One.bGun ? Audio->Entry("gun", FString(), "warn") : Audio->Entry("telegraph", HataPalette::Of(One.Kind).Name), Chest(*Fighter), 0.0f, 0.0f, Body ? Body->GetRootComponent() : nullptr);
		}
	}
	Warnings.Reset();
}

void AHataFxDirector::DrawWarning(const hata::Fighter& F, FTrack& Track, int32& MarkSlot)
{
	const hata::MoveDef* Move = FxMoveOf(F);
	const bool bCalling = Track.State == TEXT("calling");
	if (F.team != hata::Team::Enemy || !Move)
	{
		return;
	}
	if (Move->telegraph == Telegraph::Charge && (F.phase == Phase::Startup || F.phase == Phase::Active))
	{
		DrawLane(F, Track);
	}
	if (F.phase != Phase::Startup || (Move->telegraph == Telegraph::None && !bCalling))
	{
		return;
	}
	HataPalette::FWarning Look = bCalling ? HataPalette::FWarning{7, HataPalette::Call, 1.2f, TEXT("Call")} : HataPalette::Of(Move->telegraph);
	const float Progress = F.action.startup > 0 ? FMath::Clamp(float(F.phaseTick) / F.action.startup, 0.0f, 1.0f) : 1.0f;
	FVector At = Feet(F) + FVector(0.0, 0.0, Height(F) + 42.0);
	FVector Grip, Tip;
	const bool bGlint = Look.Kind == 1 && WeaponOf(F, Grip, Tip);
	At = bGlint ? Tip : At;                                   // an ordinary attack only makes the blade glint
	bool bOurs = bCalling || bGlint || FxHudMarks() < 2;      // the HUD has no mark for a call for help
	const APlayerController* Eyes = Controller();
	if (MarkSlot >= Sheets.Capacity(EHataSheet::Mark) || !Eyes || !Eyes->PlayerCameraManager)
	{
		return;
	}
	const FMinimalViewInfo View = Eyes->PlayerCameraManager->GetCameraCacheView();
	const FRotationMatrix Axes(View.Rotation);
	const FVector Ahead = Axes.GetUnitAxis(EAxis::X), Right = Axes.GetUnitAxis(EAxis::Y), Up = Axes.GetUnitAxis(EAxis::Z), Offset = At - View.Location;
	int32 Wide = 16, High = 9;
	Eyes->GetViewportSize(Wide, High);
	const double Depth = Offset | Ahead, TanX = FMath::Tan(FMath::DegreesToRadians(View.FOV * 0.5)), TanY = TanX * High / FMath::Max(Wide, 1);
	double X = (Offset | Right) / (FMath::Max(FMath::Abs(Depth), 1.0) * TanX), Y = (Offset | Up) / (FMath::Max(FMath::Abs(Depth), 1.0) * TanY);
	float Size = FMath::Clamp(float(Depth) * 0.062f, 30.0f, 95.0f);
	if (Depth < 30.0 || FMath::Abs(X) > 0.94 || FMath::Abs(Y) > 0.90)
	{
		// The attacker is out of sight: his mark waits at the edge of the screen on his side.
		bOurs = bCalling || FxHudMarks() < 1;
		if (Depth < 30.0)
		{
			X = X >= 0.0 ? FMath::Max(X, 1.0) : FMath::Min(X, -1.0);
			Y = -0.35;
		}
		constexpr double Close = 220.0;
		At = View.Location + Ahead * Close + Right * (FMath::Clamp(X, -0.92, 0.92) * TanX * Close) + Up * (FMath::Clamp(Y, -0.84, 0.84) * TanY * Close);
		Size = float(Close * TanY * 0.17);
		Look.Size = FMath::Max(Look.Size, 0.9f);
	}
	else if (bGlint && HataFx::SaysNext(Track.State))
	{
		bOurs = false;                                         // DrawSign has put the light on that blade, all along its edge
	}
	if (bOurs)
	{
		FHataSheets::FNumbers N(InPlace, 0.0f);
		N[0] = float(At.X); N[1] = float(At.Y); N[2] = float(At.Z); N[3] = float(Look.Kind); N[4] = Size * Look.Size; N[5] = Progress;
		// The mark shows through bodies. On the player's own back it would look like something of his.
		const float Clear = bGlint && BehindPlayer(View.Location, At) ? 0.28f : 1.0f;
		Track.Clear = Now - Track.MarkSince < 0.02f ? Clear : FMath::FInterpTo(Track.Clear, Clear, GetWorld()->GetDeltaSeconds(), 18.0f);
		N[12] = Look.Colour.R; N[13] = Look.Colour.G; N[14] = Look.Colour.B; N[15] = Track.Clear; N[17] = Now - Track.MarkSince;
		Sheets.Put(EHataSheet::Mark, MarkSlot++, N);
	}

	if (Move->telegraph == Telegraph::Undodgeable)
	{
		// Lit is where it hurts: HataFxSweep.h, held against the rules by Tests/Core/test_sweep_drawing.cpp
		const HataFx::FSweep Sweep = HataFx::SweepOf(*Move, 0.35f);
		const FVector Middle = Feet(F) + FxToward(F.facing) * (Sweep.Run * 50.0);
		if (UMaterialInstanceDynamic* Fan = Shape(F.id, 1, Middle, float(HataUnits::ToRotation(F.facing).Yaw), (Sweep.Reach + Sweep.Run * 0.5f) * 100.0f, Sweep.Reach * 100.0f, Sweep.Half, Progress, 0.0f, Look.Colour, 1.3f))
		{
			Fan->SetVectorParameterValue(TEXT("Ring"), FLinearColor(Sweep.Inner, Sweep.Run, Sweep.Ticks, Sweep.Body));
		}
	}
}

void AHataFxDirector::DrawLane(const hata::Fighter& F, FTrack& Track)
{
	// The lane shows how far the longest run of this fighter still hits, so that a feint draws the same one. It turns with him
	// until the direction is fixed; then its arrows run faster and the ground lights up. While he runs it stays where it is and
	// goes out behind him: the ground is dangerous until he has passed.
	const bool bRuns = F.phase == Phase::Active;
	const float Heads = float(HataUnits::ToRotation(F.facing).Yaw);
	// Whoever bends his run takes his lane with him: from where he is, the way he looks now, and only as long as there is of it.
	const bool bBends = bRuns && FMath::Abs(FMath::FindDeltaAngleDegrees(Track.LaneYaw, Heads)) > 0.1f && !Audio->Entry("chargeRun", HataUnits::ToText(F.def.id)).IsEmpty();
	if (!bRuns || bBends)
	{
		Track.LaneFrom = Feet(F);
		Track.LaneYaw = Heads;
		Track.LaneLeft = bRuns ? 1.0f - float(F.phaseTick) / FMath::Max(FxMoveOf(F)->active, 1) : 1.0f;
	}
	const HataFx::FCharge Charge = HataFx::ChargeOf(F.def, Player() ? Player()->def.radius : 0.35f, Track.LaneLeft);        // held against the rules by Tests/Core/test_sweep_drawing.cpp
	const float Off = Charge.Off, Metres = Charge.Long;
	const float Progress = bRuns ? 1.0f : F.action.startup > 0 ? FMath::Clamp(float(F.phaseTick) / F.action.startup, 0.0f, 1.0f) : 1.0f;
	const float Locked = bRuns || F.phaseTick >= F.action.tracking ? 1.0f : 0.0f, Half = Metres * 50.0f;
	const FVector Ahead = FRotator(0.0, Track.LaneYaw, 0.0).Vector();
	const float Passed = bRuns ? FMath::Clamp(float(((Feet(F) - Track.LaneFrom) | Ahead) / 100.0) / Metres, 0.0f, 1.0f) : 0.0f;
	Shape(F.id, 0, Track.LaneFrom + Ahead * (Half + Off * 100.0f), Track.LaneYaw, Half, Charge.Wide * 100.0f, Metres, bRuns ? 2.0f : 0.35f + Progress * 1.4f, Locked, HataPalette::Of(Telegraph::Charge).Colour, Locked > 0.5f ? 1.5f : 0.9f, Passed);
}

// ---- Every fighter, every frame ----

void AHataFxDirector::Follow(const hata::Fighter& F, FTrack& Track, float DeltaSeconds)
{
	FollowWindup(F, Track);
	DrawTrail(F, Track);
	Walk(F, Track, DeltaSeconds);
	if (F.phase == Phase::Broken && F.team == hata::Team::Enemy && Now >= Track.GlintAt)
	{
		Track.GlintAt = Now + 0.5f;                           // while his guard is down he can be struck hard; a slow glint says so
		Flash(Chest(F) + FVector(0.0, 0.0, 12.0), 0, 26.0f, 44.0f, 0.42f, 1.1f, HataPalette::White);
	}
}

void AHataFxDirector::FollowWindup(const hata::Fighter& F, FTrack& Track)
{
	const hata::MoveDef* Move = FxMoveOf(F);
	if (F.phase != Phase::Startup || !Move)
	{
		if (Track.WindupTicket)
		{
			Audio->Stop(Track.WindupTicket, 60.0f);
			Track.WindupTicket = 0;
		}
		return;
	}
	if (F.team == hata::Team::Enemy && Track.Warned != F.action.swing)
	{
		OnPhase(Arena->BodyOf(F.id), F);                      // the arena did not report the start; late is better than never
	}
	const float LeftMs = FxTicksLeft(F) * FxMsPerTick;
	if (Move->telegraph == Telegraph::Charge)
	{
		// Its foot comes down at `syncMs`, on the tick on which the direction becomes final. A short wind-up skips the beginning.
		const FString Cue = Audio->Entry("chargeWindup", TEXT("play"));
		const float Sync = Audio->SyncMs(Cue), StartAt = Audio->ChargePlantTicks() * FxMsPerTick + Sync;
		if (Track.Wound != F.action.swing && LeftMs <= StartAt)
		{
			Track.Wound = F.action.swing;
			AHataFighter* Body = Arena->BodyOf(F.id);
			Track.WindupTicket = Audio->PlayAt(Cue, Feet(F), StartAt - LeftMs, 0.0f, Body ? Body->GetRootComponent() : nullptr);
		}
	}
	else if (Move->damage > 0.0f && Move->projectileSpeed <= 0.0f && !FxEndsWith(Move->id, "_brace") && !FxEndsWith(Move->id, "_parry"))
	{
		// The loudest moment of a swing has to fall on the first tick on which it can hit.
		const FString Cue = Audio->SwingFor(HataPalette::Of(Move->telegraph).Name, Move->arcDegrees);
		const float Sync = Audio->SyncMs(Cue);
		if (Track.Swung != F.action.swing && LeftMs <= Sync)
		{
			Track.Swung = F.action.swing;
			Audio->PlayAt(Cue, Chest(F), Sync - LeftMs, F.id == (Player() ? Player()->id : hata::kNoFighter) ? 0.0f : -1.5f);
		}
	}
}

void AHataFxDirector::DrawTrail(const hata::Fighter& F, FTrack& Track)
{
	const hata::MoveDef* Move = FxMoveOf(F);
	const bool bCuts = Move && Move->projectileSpeed <= 0.0f && (Move->damage > 0.0f || Move->postureDamage > 0.0f)
		&& (F.phase == Phase::Active || (F.phase == Phase::Startup && FxTicksLeft(F) <= 4.0f));      // afterwards the weapon is already being drawn back
	FVector Grip, Tip;
	if (!bCuts || !WeaponOf(F, Grip, Tip))
	{
		Track.SampledAt = -1.0f;
		return;
	}
	const FVector OldEdge = Track.Tip - Track.Grip, NewEdge = Tip - Grip, Path = Tip - Track.Tip, Turned = FVector::CrossProduct(OldEdge.GetSafeNormal(), NewEdge.GetSafeNormal());
	const double Forward = Path.GetSafeNormal() | NewEdge.GetSafeNormal();
	const bool bCarried = Move->telegraph == Telegraph::Charge, bThrust = bCarried || FMath::Abs(Forward) > 0.7;
	// A trail never folds back over itself: a point only goes out, and a blade only goes round the way it began.
	const bool bBack = bThrust ? !bCarried && Forward < 0.0 : (Turned | Track.Round) < 0.0;
	if (Track.SampledAt < 0.0f)
	{
		Track.TrailFrom = Now;
		Track.Sweep = Track.Round = FVector::ZeroVector;
	}
	else if (Now > Track.SampledAt && Path.SizeSquared() > 4.0 && !bBack && (!bCarried || (Path.GetSafeNormal2D() | FxToward(F.facing)) > 0.9))
	{
		const float Ramp = FMath::Clamp((Now - Track.TrailFrom) / 0.07f, 0.15f, 1.0f);
		Track.Sweep = Path.GetSafeNormal();
		Track.Round += bThrust ? FVector::ZeroVector : Turned;
		const HataPalette::FWarning Look = HataPalette::Of(Move->telegraph);
		const bool bMine = F.team == hata::Team::Player, bSpecial = Look.Kind >= 2;
		const FLinearColor Colour = FMath::Lerp(HataPalette::Steel, Look.Colour, !bMine && bSpecial ? 0.55f : 0.0f);
		const bool bLong = bCarried && !Audio->Entry("chargeRun", HataUnits::ToText(F.def.id)).IsEmpty();      // two seconds of it: only a glint, or it is a white pole twice as long as his spear
		const float Weight = bLong ? 0.3f : FMath::GetMappedRangeValueClamped(FVector2f(8.0f, 34.0f), FVector2f(0.55f, 1.35f), Move->damage), Life = bLong ? 0.05f : 0.13f + 0.07f * Weight;
		if (bThrust)
		{
			// A thrust moves along its own shaft, where a ribbon between foot and tip would have no width. Whoever charges carries
			// the point in front of him; the bobbing of his run would tear a ribbon into plates.
			const APlayerController* Eyes = Controller();
			const FVector ToEye = Eyes && Eyes->PlayerCameraManager ? Eyes->PlayerCameraManager->GetCameraLocation() - Tip : FVector::UpVector;
			const FVector Side = FVector::CrossProduct(Path, ToEye).GetSafeNormal() * (1.4 + 1.6 * Weight);
			Sheets.Strip(Track.Tip - Side, Track.Tip + Side, Track.SampledAt, Tip - Side, Tip + Side, Now, Life, 2.6f * Weight * Ramp, Colour, true);
		}
		else
		{
			// Frames are far apart compared with the speed of a blade, so the arc between two of them is filled in.
			const double Angle = FMath::Acos(FMath::Clamp(OldEdge.GetSafeNormal() | NewEdge.GetSafeNormal(), -1.0, 1.0));
			const int32 Steps = FMath::Clamp(FMath::CeilToInt32(Angle / 0.12), 1, 12);
			const FQuat Turn = FQuat::FindBetweenVectors(OldEdge, NewEdge);
			FVector FromFoot, FromTip;
			for (int32 i = 0; i <= Steps; ++i)
			{
				const double Share = double(i) / Steps;
				const FVector Edge = FQuat::Slerp(FQuat::Identity, Turn, Share).RotateVector(OldEdge.GetSafeNormal()) * FMath::Lerp(OldEdge.Length(), NewEdge.Length(), Share);
				const FVector Hand = FMath::Lerp(Track.Grip, Grip, Share), Foot = Hand + Edge * 0.42, End = Hand + Edge;
				if (i > 0)
				{
					Sheets.Strip(FromFoot, FromTip, FMath::Lerp(Track.SampledAt, Now, float(i - 1) / Steps), Foot, End, FMath::Lerp(Track.SampledAt, Now, float(i) / Steps), Life, 2.2f * Weight * Ramp, Colour, false);
				}
				FromFoot = Foot;
				FromTip = End;
			}
		}
	}
	Track.Grip = Grip;
	Track.Tip = Tip;
	Track.SampledAt = Now;
}

void AHataFxDirector::Walk(const hata::Fighter& F, FTrack& Track, float DeltaSeconds)
{
	const FVector Place = Feet(F);
	const float Moved = Track.bPlaced ? float(FVector::Dist2D(Place, Track.Place)) : 0.0f;
	Track.Place = Place;
	Track.bPlaced = true;
	const bool bRuns = F.phase == Phase::Active && FxMoveOf(F) && FxMoveOf(F)->lunge > 2.0f;
	const bool bSteps = F.phase == Phase::Idle || F.phase == Phase::Guard || F.phase == Phase::Brace || bRuns;
	if (!bSteps || DeltaSeconds <= 0.0f || Moved > 120.0f)
	{
		return;
	}
	const float Speed = Moved / DeltaSeconds;
	Track.Walked += Moved;
	if (Speed < 40.0f || Track.Walked < FMath::GetMappedRangeValueClamped(FVector2f(100.0f, 600.0f), FVector2f(62.0f, 150.0f), Speed))
	{
		return;
	}
	Track.Walked = 0.0f;
	const FString Surface = SurfaceAt(Place);
	const bool bHeavy = FxIsBoss(F) || bRuns;
	if (!Player() || F.id != Player()->id || Now - PacedAt > 1.3f)       // the steps that are counted have a sound of their own, and only those
	{
		Audio->PlayAt(Audio->Entry("footstep", Surface), Place, 0.0f, bHeavy ? 5.0f : 0.0f);
	}
	const FVector Way = FxToward(F.facing);
	const bool bLime = Surface == TEXT("lime"), bClean = Surface == TEXT("stone") || Surface == TEXT("mat");
	if (!bLime && !bClean && (bHeavy || Speed > 300.0f))
	{
		const float Floor = float(Place.Z) + 1.0f;
		Dust(Place, -Way, bHeavy ? 3 : 1, bHeavy ? 42.0f : 30.0f, bHeavy ? 0.22f : 0.14f, Surface == TEXT("mud") ? HataPalette::Dust * 0.6f : HataPalette::Dust, Floor, 0.0f, 0.65f);
		Scraps(Place + FVector(0.0, 0.0, 4.0), -Way, bHeavy ? 5 : 1, Surface == TEXT("grass") ? 1 : 3, Surface == TEXT("grass") ? 11.0f : 2.4f, Surface == TEXT("grass") ? HataPalette::Straw : HataPalette::Mud, Floor, bHeavy ? 260.0f : 130.0f);
	}
	if (bLime && Speed > 120.0f)                               // burnt lime lies there like flour, and every step stirs it up
	{
		Dust(Place, -Way * 0.6, bHeavy ? 6 : 3, bHeavy ? 64.0f : 42.0f, bHeavy ? 0.40f : 0.30f, HataPalette::LimeDust, float(Place.Z) + 1.0f, 0.0f, 1.3f);
	}
	if (bRuns && F.team == hata::Team::Enemy && Player())
	{
		const float Near = FMath::Clamp(1.0f - hata::Length(F.position - Player()->position) / 12.0f, 0.0f, 1.0f);
		Shake(FVector::UpVector, 1.6f * Near, 0.12f * Near, 0.0f, 0.12f);
	}
}

// ---- Reports ----

void AHataFxDirector::OnPhase(AHataFighter* Body, const hata::Fighter& F)
{
	const FTimed Timed{EventMs};
	Now = float(GetWorld()->GetTimeSeconds());
	FTrack& Track = Tracks.FindOrAdd(F.id);
	const hata::MoveDef* Move = FxMoveOf(F);
	const FVector Ground = Feet(F);
	const float Floor = float(Ground.Z) + 1.0f;
	if (Player() && F.id == Player()->id)
	{
		Guarded.See(F);
	}
	switch (F.phase)
	{
		case Phase::Startup:
			if (F.team == hata::Team::Enemy && Track.Warned != F.action.swing)
			{
				Track.Warned = F.action.swing;
				Track.MarkSince = Now;
				if (Move && Move->telegraph != Telegraph::None)
				{
					// A short wind-up of a gun is all of it final. Whoever takes longer raises it first; DrawGunner hears when he has done.
					const bool bFinal = IsGun(Move) && F.action.startup <= Audio->Number("gun", "shortStartupTicks", 24.0f);
					Track.Hissed = bFinal ? F.action.swing : Track.Hissed;
					Warnings.Add({F.id, Move->telegraph, bFinal});
				}
			}
			break;
		case Phase::Active:
			if (IsGun(Move))
			{
				Fire(F);
			}
			else if (Move && Move->projectileSpeed > 0.0f)
			{
				Audio->PlayAt(Audio->Entry("phase", TEXT("Active")), Chest(F));
			}
			break;
		case Phase::Dodge:
		{
			const FVector Way = FxToward(F.action.aim);
			const FString Surface = SurfaceAt(Ground);
			Audio->PlayAt(Audio->Entry("phase", TEXT("Dodge")), Ground + FVector(0.0, 0.0, 60.0));
			Dust(Ground, -Way, 6, 44.0f, 0.24f, HataPalette::Dust, Floor, 0.0f, 0.65f);
			Scraps(Ground + FVector(0.0, 0.0, 5.0), -Way, 7, Surface == TEXT("mud") ? 3 : 1, Surface == TEXT("mud") ? 2.8f : 13.0f, Surface == TEXT("mud") ? HataPalette::Mud : HataPalette::Straw, Floor, 230.0f);
			break;
		}
		case Phase::Held:
			Audio->PlayAt(Audio->Entry("phase", TEXT("Held")), Chest(F));
			Dust(Ground, FVector::ZeroVector, 3, 34.0f, 0.18f, HataPalette::Dust, Floor, 0.0f, 0.6f);
			if (Player() && F.id == Player()->id)
			{
				Shake(-FxToward(F.facing), 3.0f, 0.5f, 1.2f, 0.25f);
				Rumble(0.5f, 0.3f, 0.2f);
			}
			break;
		case Phase::Down:
			Track.bLies = true;
			Audio->PlayAt(Audio->Entry("phase", TEXT("Down")), Ground);
			Track.LandsAt = Now + 0.5f;
			break;
		case Phase::Dead:
			if (Track.bLies)                                    // he lies there already
			{
				break;
			}
			Audio->PlayAt(Audio->Entry("phase", TEXT("Dead")), Ground);
			Track.LandsAt = Now + 0.5f;
			break;
		case Phase::Idle:
			Track.bLies = false;
			break;
		default:
			break;
	}
}

void AHataFxDirector::Fall(const hata::Fighter& F)
{
	const AHataFighter* Body = Arena.IsValid() ? Arena->BodyOf(F.id) : nullptr;
	const FVector Ground = Feet(F), Trunk = Body && Body->Visual ? Body->Visual->Trunk() : Ground, At(Trunk.X, Trunk.Y, Ground.Z);
	// Thin, close to the ground and out to all sides from under him: he falls onto earth, not into flour.
	const FString Surface = SurfaceAt(At);
	Dust(At, FVector::ZeroVector, 4, 44.0f, 0.11f, Surface == TEXT("mud") ? HataPalette::Dust * 0.5f : HataPalette::Dust * 0.8f, float(Ground.Z) + 1.0f, 0.0f, 0.6f);
	Scraps(At + FVector(0.0, 0.0, 6.0), FVector::ZeroVector, 9, 1, 14.0f, HataPalette::Straw, float(Ground.Z) + 1.0f, 170.0f);
}

void AHataFxDirector::OnMechanic(AHataFighter* Body, const FString& State)
{
	const FTimed Timed{EventMs};
	Now = float(GetWorld()->GetTimeSeconds());
	const hata::Fighter* F = Body && Arena.IsValid() && Arena->World() ? Arena->World()->Find(Body->CoreId) : nullptr;
	if (!F)
	{
		return;
	}
	FTrack& Track = Tracks.FindOrAdd(F->id);
	if (Track.StateTicket)
	{
		Audio->Stop(Track.StateTicket, 50.0f);
		Track.StateTicket = 0;
	}
	Track.State = State;
	Track.StateAt = Arena->World()->Now();
	Track.bWentOff = false;
	if (ManOfTheField(*F, State))
	{
		return;
	}
	// A row with "from" says where the sound comes from: the line of a gun, a lane, the calls. Those are played when they happen. A row may name
	// another sound for one of two people, under his id, and say how much softer it is as long as a boss is not in his last phase.
	const FString His = Audio->Entry("mechanicState", State, F->def.id.c_str());
	const FString Widest = Audio->Entry("mechanicState", State, "widest");      // his call before the circle that is as wide as they get
	if (const FString Cue = !Widest.IsEmpty() && CallsForThePole() ? Widest : His.IsEmpty() ? Audio->Entry("mechanicState", State) : His; !Cue.IsEmpty() && Audio->Entry("mechanicState", State, "from").IsEmpty())
	{
		const std::string Row = HataUnits::ToStd(State);
		const float Usual = Audio->Number("mechanicState", "gainDb", 0.0f, Row.c_str()), Gain = LastPhase() ? Audio->Number("mechanicState", "lastPhaseGainDb", Usual, Row.c_str()) : Usual;
		const int32 Ticket = Audio->PlayAt(Cue, Chest(*F), 0.0f, Gain, Body->GetRootComponent());
		Track.StateTicket = Audio->StopsWithState(State) ? Ticket : 0;
	}
	const float Floor = float(Feet(*F).Z) + 1.0f;
	const float Near = Player() ? FMath::Clamp(1.25f - hata::Length(F->position - Player()->position) / 14.0f, 0.0f, 1.0f) : 0.0f;
	if (State == TEXT("spear_stuck"))
	{
		FVector Grip, Tip;
		if (!WeaponOf(*F, Grip, Tip))
		{
			Tip = Chest(*F) + FxToward(F->facing) * 160.0;
		}
		const FVector Back = -FxToward(F->facing);
		Scraps(Tip, Back, 16, 2, 13.0f, HataPalette::Wood, Floor, 380.0f);
		Dust(Tip, Back, 5, 36.0f, 0.28f, HataPalette::Dust, Floor, 0.0f, 0.6f);
		Flash(Tip, 2, 40.0f, 150.0f, 0.28f, 1.4f, HataPalette::White);
		Shake(Back, 5.0f * Near, 0.9f * Near, -1.5f * Near, 0.4f);
		Rumble(0.7f * Near, 0.3f * Near, 0.3f);
	}
	else if (State == TEXT("charge_locked"))
	{
		Dust(Feet(*F), -FxToward(F->facing), 8, 42.0f, 0.2f, HataPalette::Dust, Floor, 0.0f, 0.6f);
		Shake(FVector::UpVector, 1.6f * Near, 0.15f * Near, 0.0f, 0.18f);
	}
	else if (State == TEXT("call_ashigaru"))
	{
		Flash(Feet(*F), 3, 80.0f, 700.0f, 0.6f, 1.6f, HataPalette::Call);
	}
	else if (!StateOfRed(*F, State) && !StateOfLast(*F, State))
	{
		StateOfTown(*F, State);
	}
}

void AHataFxDirector::OnShot(const hata::Projectile& Shot, bool bStopped)
{
	const FTimed Timed{EventMs};
	Now = float(GetWorld()->GetTimeSeconds());
	FShot* Mine = Shots.FindByPredicate([&](const FShot& One) { return One.Id == Shot.id; });
	const FVector Way = FxToward(Shot.velocity);
	if (!Mine)
	{
		const hata::Fighter* Owner = Arena.IsValid() && Arena->World() ? Arena->World()->Find(Shot.owner) : nullptr;
		FShot New;
		New.Id = Shot.id;
		New.Z = (Owner ? float(Feet(*Owner).Z) : 0.0f) + FxArrowHeight;
		New.At = HataUnits::ToWorld(Shot.position, New.Z);
		New.Way = Way;
		New.bBall = hata::Length(Shot.velocity) >= Audio->Number("gun", "minSpeed", 45.0f);
		const hata::MoveDef* Thrown = Owner ? FxMoveOf(*Owner) : nullptr;
		New.bRope = Thrown && FxEndsWith(Thrown->id, "_rope");
		if (New.bRope)
		{
			if (FRope* Rope = RopeOf(Owner->id, true))
			{
				Rope->Shot = Shot.id;
				Rope->bWhirls = Rope->bHolds = Rope->bFalls = false;
				Rope->bFlies = true;
				Rope->Way = Way;
				Rope->Since = Now;
			}
		}
		Mine = &Shots.Add_GetRef(New);
	}
	if (!bStopped)
	{
		return;
	}
	const FVector At = HataUnits::ToWorld(Shot.position, Mine->At.Z);           // the arena has moved it to the cover, where it stays for a while
	if (Mine->bBall)
	{
		Audio->PlayAt(Audio->Entry("gun", FString(), "hitsScenery"), At);
		Sparks(At, -Way, 5, 380.0f, 3.0f, HataPalette::Spark);
		Scraps(At, -Way, 9, 3, 3.2f, HataPalette::Lime, float(At.Z) - FxArrowHeight, 320.0f);
		Dust(At, -Way, 5, 40.0f, 0.42f, HataPalette::LimeDust, float(At.Z) - FxArrowHeight);
		Shots.RemoveAll([&](const FShot& One) { return One.Id == Shot.id; });
		return;
	}
	if (Mine->bRope)                                         // it slaps against what stands there, and TendRopes lets it fall
	{
		Audio->PlayAt(Audio->Entry("bodyMaterial", TEXT("scenery")), At, 0.0f, -6.0f);
		Dust(At, -Way, 2, 24.0f, 0.2f, HataPalette::Dust, float(At.Z) - FxArrowHeight, 0.0f, 0.6f);
		Shots.RemoveAll([&](const FShot& One) { return One.Id == Shot.id; });
		return;
	}
	Audio->PlayAt(Audio->Entry("projectileHitsScenery", FString()), At);
	Scraps(At, -Way, 6, 2, 7.0f, HataPalette::Wood, float(At.Z) - FxArrowHeight, 210.0f);
	Dust(At, -Way, 2, 26.0f, 0.3f, HataPalette::Dust, float(At.Z) - FxArrowHeight);
	if (Arrows.IsValidIndex(Mine->Arrow))
	{
		Arrows[Mine->Arrow].Mesh->SetWorldLocationAndRotation(At + Way * 9.0, Way.Rotation());
		Arrows[Mine->Arrow].FreeAt = Now + 14.0f;
	}
	Shots.RemoveAll([&](const FShot& One) { return One.Id == Shot.id; });
}

void AHataFxDirector::OnHit(const FHataHit& Hit)
{
	const FTimed Timed{EventMs};
	Now = float(GetWorld()->GetTimeSeconds());
	const hata::CombatWorld* World = Arena.IsValid() ? Arena->World() : nullptr;
	const hata::Fighter* Target = World ? World->Find(Hit.Event.target) : nullptr;
	const hata::Fighter* Attacker = World ? World->Find(Hit.Event.attacker) : nullptr;
	if (!Target)
	{
		return;
	}
	if (Hit.Event.outcome == HitOutcome::Hit && FxEndsWith(Hit.Event.moveId, "_rope"))       // it binds and does no harm: no blood, no red
	{
		const FVector Round = Chest(*Target) - FVector(0.0, 0.0, 20.0);
		Audio->PlayAt(Audio->Entry("phase", TEXT("Held")), Round);
		Scraps(Round, FVector::UpVector, 6, 1, 8.0f, HataPalette::Hemp * 1.6f, float(Feet(*Target).Z) + 1.0f, 170.0f);
		if (Hit.bPlayerHit)
		{
			Shake(-Hit.Direction.GetSafeNormal2D(), 3.0f, 0.5f, 1.0f, 0.25f);
			Rumble(0.4f, 0.35f, 0.18f);
		}
		return;
	}
	if (Attacker && !Hit.Event.moveId.empty() && Hit.Event.moveId == Attacker->def.orders.volleyMove)
	{
		BallsMet.Add(Hit.Where);
	}
	const FString Outcome = [&]
	{
		switch (Hit.Event.outcome)
		{
			case HitOutcome::Hit: return TEXT("Hit");
			case HitOutcome::Dodged: return TEXT("Dodged");
			case HitOutcome::PerfectDodge: return TEXT("PerfectDodge");
			case HitOutcome::Blocked: return TEXT("Blocked");
			case HitOutcome::Parried: return TEXT("Parried");
			case HitOutcome::Braced: return TEXT("Braced");
			case HitOutcome::Killed: return TEXT("Killed");
			case HitOutcome::PostureBroken: return TEXT("PostureBroken");
			case HitOutcome::Miss: break;
		}
		return TEXT("Miss");
	}();
	const FString TargetId = HataUnits::ToText(Target->def.id);
	const bool bBoon = Attacker && !Hit.Event.moveId.empty() && !FxKnows(*Attacker, Hit.Event.moveId);     // harm done by a boon carries the boon's name
	const bool bGuarded = Tracks.FindOrAdd(Target->id).Phase == Phase::Guard;
	FString Cue = Audio->Entry("hitOutcome", Outcome, bGuarded && !Audio->Entry("hitOutcome", Outcome, "ifTargetWasGuarding").IsEmpty() ? "ifTargetWasGuarding" : "play");
	Cue = Cue == TEXT("bodyMaterial") ? Audio->Entry("bodyMaterial", TargetId) : Hit.Event.outcome == HitOutcome::Parried && !bBoon ? FString() : Cue;      // Parried() says which of its sounds it is
	const FVector At = Hit.Where, Way = Hit.Direction.GetSafeNormal2D();
	if (!Cue.IsEmpty())
	{
		Audio->PlayAt(Cue, At, 0.0f, bBoon ? -5.0f : 0.0f);
	}

	const float Floor = float(Feet(*Target).Z) + 1.0f, Damage = FMath::Max(0.0f, Hit.Event.damage), Weight = FMath::Clamp(Damage / 24.0f, 0.25f, 1.6f);
	const bool bArmour = Audio->Entry("bodyMaterial", TargetId) == TEXT("HitArmour"), bMine = Hit.bPlayerHit, bMyBlow = Hit.bPlayerAttacks;
	if (bBoon)
	{
		if (Hit.Event.moveId == "kill_explosion")
		{
			Flash(At, 2, 60.0f, 260.0f, 0.3f, 1.6f, HataPalette::Fire);
			Sparks(At, FVector::UpVector, 22, 430.0f, 5.0f, HataPalette::Fire);
			Dust(At, FVector::ZeroVector, 5, 110.0f, 0.4f, HataPalette::Smoke, Floor);
			Burst(At, 1.2f, 0.25f, HataPalette::Fire);
		}
		else if (Hit.Event.moveId == "banner_fire")
		{
			BannerBurns(Hit);
		}
		else if (Hit.Event.moveId == "brace_shockwave")
		{
			Dust(FVector(At.X, At.Y, Floor), FVector::ZeroVector, 8, 120.0f, 0.4f, HataPalette::Dust, Floor);
		}
		else
		{
			Sparks(At, FVector::UpVector, 6, 160.0f, 2.5f, HataPalette::Grudge);
		}
		return;
	}
	switch (Hit.Event.outcome)
	{
		case HitOutcome::Hit:
		case HitOutcome::Killed:
		{
			const bool bKilled = Hit.Event.outcome == HitOutcome::Killed;
			// Pieces fly the way the blade went. Straight on they would disappear inside the body that was struck.
			const FTrack* From = Attacker ? Tracks.Find(Attacker->id) : nullptr;
			const FVector Along = (From && From->Sweep.IsNormalized() ? From->Sweep : FVector::CrossProduct(Way, FVector::UpVector)) - Way * 0.35;
			const FVector Seen = bMine ? InSight(At, *Target) : At;      // his own body stands between the camera and the wound
			Blood(Seen, Along, Damage * (bArmour ? 0.5f : 1.0f), Floor);
			Scraps(Seen, Along, FMath::RoundToInt32(4.0f + 4.0f * Weight), 0, 7.0f, bMine ? HataPalette::Indigo * 1.6f : HataPalette::Hemp * 1.3f, Floor, 420.0f);
			Scraps(Seen, Along, 4, 1, 12.0f, HataPalette::Straw, Floor, 420.0f);
			if (bArmour)
			{
				Sparks(At, Way, 7, 420.0f, 3.5f, HataPalette::Spark);
			}
			Dust(At, Way, 2, 15.0f + 10.0f * Weight, 0.12f, HataPalette::Dust, Floor, 0.0f, 0.35f);      // out of the cloth, and gone before the next wind-up
			if (bMine)
			{
				// Red with a white heart: taken. Amber and splinters: held, with a ring if it was a charge (below). Pale blue, on the ground: he slipped past it.
				Flash(Seen, 0, 90.0f + 30.0f * Weight, 150.0f + 60.0f * Weight, 0.2f, 2.6f, HataPalette::Struck);
				Flash(Seen, 0, 40.0f + 20.0f * Weight, 64.0f + 30.0f * Weight, 0.09f, 2.4f, HataPalette::White);
				Hurt(0.35f + 0.4f * Weight);
				Shake(Way, 3.2f + 3.6f * Weight, 0.5f + 0.7f * Weight, 1.4f * Weight, 0.24f + 0.1f * Weight);
				Rumble(0.45f + 0.4f * Weight, 0.3f, 0.16f + 0.1f * Weight);
			}
			else if (bMyBlow)
			{
				Flash(At, 0, 34.0f + 30.0f * Weight, 52.0f + 44.0f * Weight, 0.09f, 1.5f, HataPalette::White);
				Shake(Way, 0.9f + 1.5f * Weight, 0.12f + 0.25f * Weight, bKilled ? -2.4f : -0.9f * Weight, bKilled ? 0.26f : 0.14f);
				Rumble(0.12f + 0.32f * Weight + (bKilled ? 0.15f : 0.0f), 0.2f, bKilled ? 0.18f : 0.09f);
			}
			break;
		}
		case HitOutcome::Blocked:
		case HitOutcome::Braced:
		{
			const bool bCharge = Hit.Event.outcome == HitOutcome::Braced;
			const FVector Seen = InSight(bCharge ? At : Crossing(*Target, Attacker, At), *Target);
			if (bCharge)
			{
				Flash(Seen, 0, 90.0f, 220.0f, 0.14f, 3.0f, HataPalette::Spark);
				Flash(Seen, 1, 46.0f, 260.0f, 0.22f, 1.5f, HataPalette::Spark);
			}
			else
			{
				Flash(Seen, 0, 24.0f, 46.0f, 0.12f, 2.0f, HataPalette::Spark);      // he holds, and no more: less than a parry, and his hands stay in sight
			}
			Sparks(Seen, FVector::CrossProduct(Way, FVector::UpVector) - Way * 0.4, 9, 520.0f, 5.0f, HataPalette::Spark);      // to both sides, off the shaft
			Sparks(Seen, FVector::CrossProduct(FVector::UpVector, Way) - Way * 0.4, 9, 520.0f, 5.0f, HataPalette::Spark);
			Scraps(Seen, -Way, 7, 2, 8.0f, HataPalette::Wood * 1.3f, Floor, 300.0f);
			Dust(FVector(At.X, At.Y, Floor), Way, 4, 40.0f, 0.2f, HataPalette::Dust, Floor, 0.0f, 0.6f);
			if (bMine || bMyBlow)
			{
				Shake(Way, 1.8f + Weight, 0.3f, 0.0f, 0.15f);
				Rumble(0.35f, 0.25f, 0.11f);
			}
			break;
		}
		case HitOutcome::Parried:
			Parried(Hit, *Target, Attacker);
			break;
		case HitOutcome::PerfectDodge:
			Flash(Feet(*Target), 3, 70.0f, 380.0f, 0.36f, 1.5f, HataPalette::Air);
			Flash(InSight(Chest(*Target), *Target), 0, 130.0f, 40.0f, 0.2f, 1.8f, HataPalette::Air);
			Dust(Feet(*Target), FVector::ZeroVector, 4, 42.0f, 0.18f, HataPalette::Dust, Floor, 0.0f, 0.6f);
			if (bMine)
			{
				Shake(FVector::ZeroVector, 0.0f, 0.0f, 3.2f, 0.34f);
				Rumble(0.0f, 0.4f, 0.12f);
				TimeSlowed();
			}
			break;
		case HitOutcome::PostureBroken:
			Flash(bMine ? InSight(Chest(*Target), *Target) : Chest(*Target), 2, 110.0f, 300.0f, 0.4f, 2.4f, bMine ? HataPalette::Red * 2.4f : HataPalette::White);
			Flash(Feet(*Target), 3, 80.0f, 460.0f, 0.34f, 1.6f, bMine ? HataPalette::Red * 2.0f : HataPalette::Call);
			Sparks(Chest(*Target), Way, 16, 520.0f, 4.5f, HataPalette::Spark);
			Scraps(Chest(*Target), Way, 8, bGuarded ? 2 : 0, 8.0f, bGuarded ? HataPalette::Wood : HataPalette::Hemp, Floor, 340.0f);
			Dust(FVector(At.X, At.Y, Floor), FVector::ZeroVector, 7, 52.0f, 0.24f, HataPalette::Dust, Floor, 0.0f, 0.6f);
			Burst(Chest(*Target), 1.0f, 0.2f, HataPalette::White);
			if (bMine)
			{
				Hurt(1.0f);
				Shake(Way, 6.0f, 1.3f, 2.0f, 0.45f);
				Rumble(0.95f, 0.5f, 0.4f);
			}
			else if (bMyBlow)
			{
				Shake(Way, 3.2f, 0.7f, -3.4f, 0.32f);
				Rumble(0.6f, 0.4f, 0.24f);
			}
			break;
		case HitOutcome::Dodged:
		case HitOutcome::Miss:
			break;
	}
}

// ---- Arrows, boons, fires ----

void AHataFxDirector::FollowShots(float DeltaSeconds)
{
	for (FShot& One : Shots)
	{
		One.bSeen = false;
	}
	for (const hata::Projectile& Shot : Arena->World()->Projectiles())
	{
		FShot* Mine = Shots.FindByPredicate([&](const FShot& One) { return One.Id == Shot.id; });
		if (!Mine)
		{
			OnShot(Shot, false);
			Mine = &Shots.Last();
		}
		Mine->bSeen = true;
		if (Mine->bBall)
		{
			// Nobody sees a ball. What stays for a moment is the line it has drawn through the air.
			const FVector Behind = HataUnits::ToWorld(Shot.from, Mine->Z), At = HataUnits::ToWorld(Shot.position, Mine->Z);
			const APlayerController* Eyes = Controller();
			const FVector Side = FVector::CrossProduct(FxToward(Shot.velocity), Eyes && Eyes->PlayerCameraManager ? Eyes->PlayerCameraManager->GetCameraLocation() - At : FVector::UpVector).GetSafeNormal() * 0.8;
			if (FVector::DistSquared(Mine->At, At) > 1.0)
			{
				Sheets.Strip(Mine->At - Side, Mine->At + Side, Now - DeltaSeconds, At - Side, At + Side, Now, 0.08f, 0.8f, HataPalette::White, true);
			}
			Mine->At = At;
			continue;
		}
		if (Mine->Arrow == INDEX_NONE && !Mine->bRope)
		{
			Mine->Arrow = Arrows.IndexOfByPredicate([this](const FArrow& Arrow) { return Arrow.FreeAt < Now; });
			if (Mine->Arrow == INDEX_NONE)
			{
				if (UStaticMeshComponent* Mesh = NewArrow())
				{
					Mine->Arrow = Arrows.Add({Mesh, 0.0f});
				}
			}
			if (!Arrows.IsValidIndex(Mine->Arrow))
			{
				continue;
			}
			Arrows[Mine->Arrow].Mesh->SetVisibility(true);
		}
		// The core moves a shot 60 times a second. Between two steps it glides on by itself and is pulled towards the true place.
		const FVector Way = FxToward(Shot.velocity), Before = Mine->At;
		const double Step = hata::Length(Shot.velocity) * 100.0 * DeltaSeconds;
		const FVector True = HataUnits::ToWorld(Shot.position, Mine->Z - 0.4 * FVector::Dist2D(HataUnits::ToWorld(Shot.position), HataUnits::ToWorld(Shot.from)));
		Mine->At = FMath::Lerp(Mine->At + Way * Step, True, 0.35);
		Mine->Way = Way;
		if (FRope* Rope = Mine->bRope ? RopeOf(Shot.owner, false) : nullptr)
		{
			Rope->Knot = Mine->At;
			Rope->Way = Way;
		}
		else if (Arrows.IsValidIndex(Mine->Arrow))
		{
			FArrow& Arrow = Arrows[Mine->Arrow];
			Arrow.FreeAt = Now + 0.25f;
			Arrow.Mesh->SetWorldLocationAndRotation(Mine->At + Way * 45.0, Way.Rotation());
		}
		const APlayerController* Eyes = Controller();
		const FVector ToEye = Eyes && Eyes->PlayerCameraManager ? Eyes->PlayerCameraManager->GetCameraLocation() - Mine->At : FVector::UpVector;
		const FVector Side = FVector::CrossProduct(Way, ToEye).GetSafeNormal() * 2.6;
		if (FVector::DistSquared(Before, Mine->At) > 1.0)
		{
			const HataPalette::FWarning Look = HataPalette::Of(Telegraph::Projectile);
			Sheets.Strip(Before - Side, Before + Side, Now - DeltaSeconds, Mine->At - Side, Mine->At + Side, Now, Mine->bRope ? 0.14f : 0.24f, Mine->bRope ? 0.55f : 1.7f, Mine->bRope ? HataPalette::Straw : FMath::Lerp(HataPalette::White, Look.Colour, 0.45f), true);
		}
	}
	Shots.RemoveAll([](const FShot& One) { return !One.bSeen; });          // it hit somebody or flew too far
	for (FArrow& Arrow : Arrows)
	{
		if (Arrow.FreeAt < Now && Arrow.Mesh->IsVisible())
		{
			Arrow.Mesh->SetVisibility(false);
		}
	}
}

void AHataFxDirector::FollowBoons(float DeltaSeconds)
{
	const hata::BoonEffects* Boons = Arena->Boons();
	const hata::Fighter* Me = Player();
	AHataFighter* Body = Me ? Arena->BodyOf(Me->id) : nullptr;
	if (!Boons || !Me)
	{
		return;
	}
	Guarded.bStill = Boons->Still();

	const hata::Vec2* Image = Boons->Afterimage();
	if (Image && Body)
	{
		const FVector At = HataUnits::ToWorld(*Image, Feet(*Me).Z);
		if (GhostGone >= 1.0f || FVector::DistSquared2D(At, GhostAt) > 100.0)
		{
			GhostAt = At;
			GhostOf(*Body, At);
		}
		GhostGone = 0.0f;
	}
	else if (GhostGone < 1.0f)
	{
		GhostGone = FMath::Min(1.0f, GhostGone + DeltaSeconds * 3.5f);
		if (GhostGone >= 1.0f)
		{
			for (UMeshComponent* Part : Ghost)
			{
				Part->DestroyComponent();
			}
			Ghost.Reset();
			GhostLooks.Reset();
		}
	}
	for (UMaterialInstanceDynamic* Look : GhostLooks)
	{
		Look->SetScalarParameterValue(TEXT("Gone"), GhostGone);
	}

	const hata::FighterId Mark = Boons->Marked();
	const hata::Fighter* Foe = Mark == hata::kNoFighter ? nullptr : Arena->World()->Find(Mark);
	if (Foe && hata::InFight(*Foe))
	{
		if (Mark != Marked)
		{
			Audio->PlayAt(Audio->Entry("boon", TEXT("marked")), Chest(*Foe));
		}
		const float Half = (Foe->def.radius + 0.45f) * 100.0f;
		Shape(-2, 2, Feet(*Foe), 0.0f, Half, Half, 1.0f, 1.0f, 0.0f, HataPalette::Grudge, 1.5f);
		if ((WispDue -= DeltaSeconds) <= 0.0f)
		{
			WispDue = 0.11f;
			FHataParticle P;
			const float Turn = Random.FRandRange(0.0f, 6.283f);
			P.At = Feet(*Foe) + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.05) * (Half * 0.8f);
			P.Velocity = FVector(0.0, 0.0, Random.FRandRange(50.0f, 95.0f));
			P.Life = 1.1f; P.Size0 = 4.5f; P.Size1 = 1.5f; P.Drag = 0.6f; P.Colour = HataPalette::Grudge; P.Strength = 3.0f; P.Spin = 14.0f;
			Sheets.Add(EHataSheet::Spark, P, Now, Random);
		}
		Marked = Mark;
	}
	else
	{
		Marked = hata::kNoFighter;
	}

	// The glow shows that the ward has come, and is gone after half a second. The sign next to the health bar tells that it is there.
	// It is in the materials themselves (WARD in people_assets.py), because Nanite draws no overlay on a skinned mesh in 5.8.4.
	if (!Warded.IsEmpty())
	{
		const float Left = FMath::Max(1.0f - FMath::Abs(Now - WardSince) / WardGlow, 0.0f);
		for (const TWeakObjectPtr<UMeshComponent>& Part : Warded)
		{
			if (Part.IsValid())
			{
				Part->SetCustomPrimitiveDataVector4(0, FVector4(WardColour.R, WardColour.G, WardColour.B, 0.7f * Left));
			}
		}
		if (Now >= WardSince + WardGlow)
		{
			Warded.Reset();
		}
	}
	const bool bWard = Boons->Warded() && Me->phase != Phase::Dead;
	if (bWard != bWarded && Body)
	{
		bWarded = bWard;
		WardSince = bWard ? FMath::Max(Now, 1.6f) : Now;                  // not while a room fades in: before the eye has got used to it he is a red man
		if (Me->phase != Phase::Dead)                             // once when it comes and once, shorter and brighter, when it breaks
		{
			WardGlow = bWard ? 0.5f : 0.22f;
			WardColour = HataPalette::Red * (bWard ? 1.9f : 3.2f);
			TInlineComponentArray<UMeshComponent*> Parts(Body);
			for (UMeshComponent* Part : Parts)
			{
				Warded.AddUnique(Part);
			}
		}
		if (!bWard && Me->phase != Phase::Dead)
		{
			const FVector At = Chest(*Me);
			Audio->PlayAt(Audio->Entry("boon", TEXT("wardBroken")), At);
			Scraps(At, FVector::ZeroVector, 14, 0, 8.0f, HataPalette::Red, float(Feet(*Me).Z) + 1.0f, 300.0f);
			Flash(Feet(*Me), 3, 80.0f, 340.0f, 0.34f, 1.6f, HataPalette::Red * 2.0f);
			Flash(InSight(At, *Me), 2, 60.0f, 170.0f, 0.3f, 1.5f, HataPalette::Red * 2.4f);
		}
	}
}

void AHataFxDirector::TendFires(float DeltaSeconds)
{
	const hata::Fighter* Me = Player();
	const APlayerController* Eyes = Controller();
	const FVector Middle = Me ? Feet(*Me) : Eyes && Eyes->PlayerCameraManager ? Eyes->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	for (FFire& Fire : Fires)
	{
		if (ULocalLightComponent* Light = Fire.bOwnLight ? Fire.Light.Get() : nullptr)
		{
			// Three slow waves that never meet: the light breathes by less than a tenth, so the scene stays readable.
			const float T = Now + Fire.Seed * 40.0f;
			Light->SetIntensity(Fire.Base * (1.0f + 0.045f * FMath::Sin(T * 5.3f) + 0.03f * FMath::Sin(T * 9.1f + 1.0f) + 0.02f * FMath::Sin(T * 14.7f + 2.0f)));
		}
		if (FVector::DistSquared(Fire.At, Middle) > FMath::Square(3500.0) || (Fire.Embers -= DeltaSeconds) > 0.0f)
		{
			continue;
		}
		Fire.Embers = Random.FRandRange(0.1f, 0.3f);
		FHataParticle P;
		P.At = Fire.At + Random.GetUnitVector() * (13.0f * Fire.Scale) + FVector(0.0, 0.0, 14.0 * Fire.Scale);
		P.Velocity = FVector(Random.FRandRange(-16.0f, 26.0f), Random.FRandRange(-18.0f, 18.0f), Random.FRandRange(80.0f, 170.0f));
		P.Life = Random.FRandRange(1.0f, 2.4f); P.Size0 = Random.FRandRange(0.8f, 1.7f); P.Size1 = 0.5f; P.Gravity = -26.0f; P.Drag = 0.7f;
		P.Colour = HataPalette::Fire; P.Strength = 8.0f; P.Spin = Random.FRandRange(8.0f, 26.0f);
		Sheets.Add(EHataSheet::Spark, P, Now, Random);
		if (Random.GetFraction() < 0.4f)
		{
			FHataParticle Smoke;
			Smoke.At = Fire.At + FVector(0.0, 0.0, 62.0 * Fire.Scale);
			Smoke.Velocity = FVector(Random.FRandRange(6.0f, 22.0f), Random.FRandRange(-8.0f, 8.0f), Random.FRandRange(60.0f, 90.0f));
			Smoke.Life = 2.8f; Smoke.Size0 = 26.0f * Fire.Scale; Smoke.Size1 = 110.0f * Fire.Scale; Smoke.Drag = 0.25f; Smoke.Colour = HataPalette::Smoke; Smoke.Strength = 0.085f; Smoke.Spin = Random.FRandRange(-0.4f, 0.4f);
			Sheets.Add(EHataSheet::Puff, Smoke, Now, Random);
		}
	}
	if (bAshes && (AshDue -= DeltaSeconds) <= 0.0f)
	{
		// Burnt rooms: flakes of ash and a few live embers drift past.
		AshDue = 0.12f;
		FHataParticle P;
		P.At = Middle + FVector(Random.FRandRange(-1100.0f, 1100.0f), Random.FRandRange(-1100.0f, 1100.0f), Random.FRandRange(60.0f, 420.0f));
		P.Velocity = FVector(Random.FRandRange(14.0f, 46.0f), Random.FRandRange(-14.0f, 14.0f), 0.0);
		P.Life = 5.0f; P.Drag = 0.05f; P.Size0 = P.Size1 = Random.FRandRange(1.2f, 2.6f);
		if (Random.GetFraction() < 0.3f)
		{
			P.Colour = HataPalette::Fire; P.Strength = 3.0f; P.Spin = 30.0f; P.Size0 = P.Size1 = 0.9f;
			Sheets.Add(EHataSheet::Spark, P, Now, Random);
		}
		else
		{
			P.Colour = HataPalette::Ash; P.Gravity = 1.6f; P.Spin = Random.FRandRange(-3.0f, 3.0f); P.Floor = float(Middle.Z);
			Sheets.Add(EHataSheet::Debris, P, Now, Random);
		}
	}
	for (FBurst& One : Bursts)
	{
		const float Share = One.Until > Now ? (One.Until - Now) / FMath::Max(One.Until - One.From, 0.01f) : 0.0f;
		if (One.Light->IsVisible())
		{
			One.Light->SetIntensity(One.Candela * Share * Share);
			One.Light->SetVisibility(Share > 0.0f);
		}
	}
}
