// Chapter 3: the light on the blade that falls next, the kinds of parry, the rope of a catcher, shelves of books, the bell, the slope with its
// counted steps, the mound, and the music of the two who fight as one.
#include "HataFxDirector.h"
#include "HataBodies.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataFxLibrary.h"
#include "HataFxPalette.h"
#include "HataFxSound.h"
#include "HataMarker.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"
#include "GameFramework/PlayerController.h"

namespace
{
	constexpr int32 FxSignKind = 8;                            // of a mark, as in MARK_COLOUR of Tools/Editor/import_fx.py
	constexpr hata::Tick FxLongSign = 64;                      // DESIGN.md 4.2: in the last phase of the twins the sign comes so long before the blade
	constexpr float FxSignHalf = 0.45f, FxSignSeen = 0.0017f;  // centimetres to each side of the edge; and the least share of the picture's height that the whole line takes
	const FName FxSword(TEXT("SM_Katana_A"));                  // its cutting edge from the guard to the point, in its own centimetres, and how far it sags in the middle
	const FVector FxEdgeFrom(9.0, 0.0, -1.4), FxEdgeTo(77.0, 0.0, 1.45), FxEdgeSag(0.0, 0.0, -0.75);
	constexpr int32 FxRopeParts = 14;
	constexpr float FxRopeMesh = 100.0f, FxNooseRadius = 15.0f;        // SM_FxRope and SM_FxNoose as import_fx.py builds them
	constexpr double FxWaistWide = 18.5, FxWaistDeep = 14.5;           // half of the man in the noose at his belt, with his clothes pressed flat
	constexpr float FxRopeDrops = 0.45f, FxRopeHauled = 0.95f;         // seconds until it lies there, and until he has it back
	constexpr float FxMusicOut = 1.2f;                         // seconds
	constexpr hata::Tick FxComparedEvery = 30;                 // the music of the twins and their blades
	constexpr hata::Tick FxSlowTicks = 8;                      // AHataArena slows time to 0.4 for 0.28 s at a perfect dodge: not quite seven ticks of the fight
	constexpr float FxStrokesOfBell[] = {0.0f, 0.62f, 1.27f};  // as in BellStroke of Tools/Audio/recipes_ch3.py

	bool FxHasThing(const std::string& Text, const char* Part) { return Text.find(Part) != std::string::npos; }
	bool FxTownBoss(const hata::Fighter& F) { return F.def.id.rfind("boss_", 0) == 0; }
	bool FxShoots(const hata::Fighter& F, const std::string& Move) { return std::any_of(F.def.moves.begin(), F.def.moves.end(), [&](const hata::MoveDef& One) { return One.id == Move && One.projectileSpeed > 0.0f; }); }
	FVector FxFlat(hata::Vec2 Way) { return HataUnits::ToWorld(Way).GetSafeNormal(); }
}

// ---- Who strikes next ----

const hata::BrainMemory* AHataFxDirector::Leader() const
{
	return !Arena.IsValid() || !Arena->World() || !Arena->BossStands() ? nullptr : Rehearsed ? Rehearsed : Arena->BossMemory();
}

bool AHataFxDirector::LastPhase() const
{
	const hata::BossDef* Boss = Arena.IsValid() ? Arena->Boss() : nullptr;
	const hata::BrainMemory* Memory = Boss ? Leader() : nullptr;
	return Memory && Boss->phases.size() > 1 && Memory->bossPhase + 1 == int32(Boss->phases.size());
}

// The edge of the sword that strikes next, from the guard to the point. Who only shows that he is next holds that one up: the right one, or the left one
// if he stands the other way round. Once he winds up it is the one of his blow, and that may be the other.
bool AHataFxDirector::EdgeOf(const hata::Fighter& F, FVector& From, FVector& To, FVector& Sag) const
{
	FVector Grip, Tip;
	if (!WeaponOf(F, Grip, Tip))
	{
		return false;
	}
	From = FMath::Lerp(Grip, Tip, 0.16);
	To = Tip;
	Sag = FVector::ZeroVector;
	const FHataBody* Look = HataBodies::Find(HataUnits::ToText(F.def.id));
	const FName Hand = Look && Look->bMirror ? TEXT("hand_l") : TEXT("hand_r");
	const UStaticMeshComponent* Blade = nullptr;
	double Nearest = 40.0 * 40.0;                              // squared centimetres from the grip of the blow; farther away it is another weapon
	TInlineComponentArray<UStaticMeshComponent*> Parts(Arena->BodyOf(F.id));
	for (const UStaticMeshComponent* Part : Parts)
	{
		if (!Part->IsVisible() || !Part->GetStaticMesh() || Part->GetStaticMesh()->GetFName() != FxSword)
		{
			continue;
		}
		const double Off = F.phase == hata::Phase::Startup ? FVector::DistSquared(Part->GetComponentLocation(), Grip) : Part->GetAttachSocketName() == Hand ? 0.0 : Nearest;
		if (Off < Nearest)
		{
			Nearest = Off;
			Blade = Part;
		}
	}
	if (Blade)
	{
		const FTransform& At = Blade->GetComponentTransform();
		From = At.TransformPosition(FxEdgeFrom);
		To = At.TransformPosition(FxEdgeTo);
		Sag = At.TransformVector(FxEdgeSag);
	}
	return true;
}

// The edge of a sleeve lights up for whoever strikes next. In broad daylight that is little, so the edge of the blade catches the light as well: a hair of
// it from the guard to the point, and a gleam that runs along it once and is at the point when the blade falls. It tells whose blow it is, and when. It says
// nothing about the kind of the blow; that is what the marks are for, and they come with the wind-up as always. Far away it grows brighter than it is, not
// thicker: it must not look like a thing that he holds.
void AHataFxDirector::DrawSign(const hata::Fighter& F, const FTrack& Track, int32& MarkSlot)
{
	const bool bUp = F.phase == hata::Phase::Idle || F.phase == hata::Phase::Guard || F.phase == hata::Phase::Startup;
	FVector From, To, Sag;
	const APlayerController* Eyes = Controller();
	if (F.team != hata::Team::Enemy || !bUp || !hata::InFight(F) || !HataFx::SaysNext(Track.State) || MarkSlot >= Sheets.Capacity(EHataSheet::Mark) || !Eyes || !Eyes->PlayerCameraManager || !EdgeOf(F, From, To, Sag))
	{
		return;
	}
	const FMinimalViewInfo View = Eyes->PlayerCameraManager->GetCameraCacheView();
	const FRotationMatrix Axes(View.Rotation);
	const FVector Ahead = Axes.GetUnitAxis(EAxis::X), Right = Axes.GetUnitAxis(EAxis::Y), Up = Axes.GetUnitAxis(EAxis::Z);
	const double Depth0 = (From - View.Location) | Ahead, Depth1 = (To - View.Location) | Ahead, Depth = (Depth0 + Depth1) * 0.5;
	if (FMath::Min(Depth0, Depth1) < 60.0)
	{
		return;
	}
	// Both ends where the picture shows them, on one plane across the view: a blade that points at the eye is short, and its middle is not halfway.
	const auto OnPlane = [&](const FVector& At, double Away) { return FVector2D((At - View.Location) | Right, (At - View.Location) | Up) * (Depth / Away); };
	const FVector2D Guard2 = OnPlane(From, Depth0), Point2 = OnPlane(To, Depth1), Edge = Point2 - Guard2, Centre = (Guard2 + Point2) * 0.5;
	const float Long = FMath::Max(float(Edge.Size()), 12.0f), Size = Long * 1.12f, Unit = 2.0f * 1.12f / Size;      // Unit: a centimetre there, in the numbers of the material
	const bool bWhole = LastPhase();                           // as with the sleeve: half as strong as long as the sign and the wind-up are one
	const FVector Middle = View.Location + Ahead * Depth + Right * Centre.X + Up * Centre.Y;
	const hata::Tick Shown = Arena->World()->Now() - Track.StateAt;
	FHataSheets::FNumbers N(InPlace, 0.0f);
	N[0] = float(Middle.X); N[1] = float(Middle.Y); N[2] = float(Middle.Z); N[3] = float(FxSignKind); N[4] = Size;
	N[5] = HataFx::Sign(Shown, FxLongSign, F.phase == hata::Phase::Startup ? F.action.startup - F.phaseTick : -1);
	N[6] = float(FMath::Atan2(Edge.Y, Edge.X));
	N[8] = FMath::Max(FxSignHalf, 0.5f * HataFx::Wide(float(Depth), View.FOV, FxSignSeen)) * Unit;
	N[9] = float((Sag | Up) * Edge.X - (Sag | Right) * Edge.Y) / Long * Unit;
	N[12] = HataPalette::Edge.R; N[13] = HataPalette::Edge.G; N[14] = HataPalette::Edge.B;
	N[15] = (BehindPlayer(View.Location, (From + To) * 0.5) ? 0.28f : FMath::Clamp(Shown / 4.0f, 0.25f, 1.0f)) * (bWhole ? 1.8f : 1.0f); N[17] = 1.0f;
	Sheets.Put(EHataSheet::Mark, MarkSlot++, N);
}

// ---- A parry ----

// Where the two weapons meet: on that of the one who parries, never on his hands. Without two weapons it is the place that the arena knows.
FVector AHataFxDirector::Crossing(const hata::Fighter& Target, const hata::Fighter* Attacker, const FVector& Usual) const
{
	FVector Grip, Tip, From, To, Mine, His;
	if (!Attacker || !WeaponOf(Target, Grip, Tip) || !WeaponOf(*Attacker, From, To))
	{
		return Usual;
	}
	FMath::SegmentDistToSegmentSafe(FMath::Lerp(Grip, Tip, 0.35), FMath::Lerp(Grip, Tip, 0.85), From, To, Mine, His);
	return FVector::Dist(Mine, Usual) < 110.0 ? Mine : Usual;
}

// Whether the guard came up in time or long before, whether steel met steel, whether it was the blow in the beat that had been hers, and whether a boon
// has made it a harder one: all of that is heard and seen, because the next one is parried by it. "late" is the blade: it comes in when the window is
// nearly over, the window as it was when the guard went up. Nothing here hides the hands: whoever parries looks at them for the next blow.
void AHataFxDirector::Parried(const FHataHit& Hit, const hata::Fighter& Target, const hata::Fighter* Attacker)
{
	const FVector At = Crossing(Target, Attacker, Hit.Where), Way = Hit.Direction.GetSafeNormal2D(), Side = FVector::CrossProduct(FVector::UpVector, Way);
	const FVector Shown = InSight(At, Target);                 // in front of his shoulder, which would else stand black in the light
	const bool bMine = Player() && Target.id == Player()->id, bGuards = Target.phase == hata::Phase::Guard && Target.parryTicks > 0;
	if (bMine)
	{
		Guarded.See(Target);                                   // it may have gone up on this very step
	}
	const hata::Tick Window = bMine ? Guarded.Window : Target.parryTicks;
	const float Gone = !bGuards ? 0.0f : bMine ? Guarded.Gone(Target.phaseTick) : float(Target.phaseTick) / Target.parryTicks;
	// What a boon adds to the posture reaches nobody behind an arrow, and no boss: BoonEffects::Parry
	const bool bHarder = bMine && Attacker && !FxTownBoss(*Attacker) && !FxShoots(*Attacker, Hit.Event.moveId);
	const bool bEmpty = Attacker && Attacker->parryTaken >= Audio->Number("hitOutcome", "emptyFrom", 2.0f, "Parried"), bStill = !bEmpty && bHarder && Guarded.bCalm;
	const bool bLate = !bEmpty && !(bMine && Guarded.bCalm) && Gone > Audio->Number("hitOutcome", "lateFromShare", 0.6f, "Parried"), bKeen = !bEmpty && !bStill && !bLate && bHarder && Guarded.Wide(Target.def.parryWindow);
	const bool bSteel = Attacker && Audio->Several("hitOutcome", TEXT("Parried"), "steelOf").Contains(HataUnits::ToText(Attacker->def.id));
	UE_LOG(LogHata, Verbose, TEXT("HATA_PARRY %s: tick %d of a window of %d%s%s%s%s%s"), Attacker ? *HataUnits::ToText(Attacker->def.id) : TEXT("nobody"), int32(Target.phaseTick), int32(Window),
		bLate ? TEXT(", late") : TEXT(""), bSteel ? TEXT(", steel") : TEXT(""), bEmpty ? TEXT(", in the empty beat") : TEXT(""), bStill ? TEXT(", out of stillness") : TEXT(""), bKeen ? TEXT(", with a clean edge") : TEXT(""));
	Audio->PlayAt(Audio->Entry("hitOutcome", TEXT("Parried"), bEmpty ? "empty" : bStill ? "still" : bLate ? "late" : bSteel ? "steel" : "play"), Hit.Where);
	if (bLate)
	{
		// It is caught low on the blade: a dull spark that falls, and little of it.
		Flash(Shown, 0, 24.0f, 44.0f, 0.12f, 1.4f, HataPalette::Spark);
		Sparks(At, -Way * 0.4 - FVector(0.0, 0.0, 0.5), 20, 430.0f, 5.5f, HataPalette::Fire);
		Burst(At, 0.6f, 0.10f, HataPalette::Spark);
		Shake(-Way, 1.5f, 0.3f, -1.2f, 0.18f);
		Rumble(0.25f, 0.35f, 0.10f);
		return;
	}
	const bool bStrong = bEmpty || bStill;
	Flash(Shown, 0, 28.0f, bStrong ? 72.0f : 58.0f, bStrong ? 0.14f : 0.12f, 2.4f, HataPalette::White);
	Sparks(At, -Way + FVector(0.0, 0.0, 0.5), 30, 720.0f, 7.0f, HataPalette::Spark);
	if (bSteel || bKeen || bStill)                             // blade on blade sprays to both sides, along the two edges, and whiter
	{
		const int32 Count = bStill ? 26 : bKeen ? 20 : 12;
		for (const double Left : {1.7, -1.7})
		{
			Sparks(At, Side * Left + FVector(0.0, 0.0, 0.2), Count, bStill ? 1350.0f : bKeen ? 1200.0f : 1050.0f, bStrong ? 9.0f : 7.0f, HataPalette::White, bStill ? 1.5f : 1.0f);
		}
	}
	if (bEmpty)
	{
		// Three times as much of his posture goes here, and nobody has to be told it by a number: the sparks go high and far and stay, the light falls on both
		// of them, and he loses his feet.
		const hata::Fighter& He = Attacker ? *Attacker : Target;
		Sparks(At, FVector::UpVector * 2.0, 40, 1050.0f, 9.0f, HataPalette::Spark, 2.1f);
		Sparks(At, Way * -1.6 + FVector(0.0, 0.0, 0.7), 30, 1250.0f, 9.0f, HataPalette::White, 1.8f);
		Burst(Chest(He) + Way * 55.0 + FVector(0.0, 0.0, 35.0), 1.2f, 0.24f, HataPalette::Spark);
		Dust(Feet(He), -Way * 1.2, 9, 46.0f, 0.3f, HataPalette::Dust, float(Feet(He).Z) + 1.0f, 0.0f, 0.8f);
		Scraps(Feet(He) + FVector(0.0, 0.0, 4.0), -Way + FVector(0.0, 0.0, 0.3), 10, 3, 3.0f, HataPalette::Mud * 1.4f, float(Feet(He).Z) + 1.0f, 270.0f);
	}
	if (bStill)                                                // out of stillness: all of it goes into him, and nothing of it comes back
	{
		Burst(Chest(*Attacker), 1.2f, 0.2f, HataPalette::White);
		Dust(Feet(*Attacker), -Way, 5, 42.0f, 0.24f, HataPalette::Dust, float(Feet(*Attacker).Z) + 1.0f, 0.0f, 0.7f);
	}
	Burst(At, bStrong ? 2.0f : bKeen ? 1.9f : 1.6f, bStrong ? 0.2f : 0.13f, HataPalette::Spark);
	Shake(-Way, bEmpty ? 4.0f : bStill ? 3.4f : 2.4f, bEmpty ? 0.8f : bStill ? 0.6f : 0.5f, bEmpty ? -5.5f : bStill ? -4.6f : -3.6f, bEmpty ? 0.36f : bStill ? 0.3f : 0.24f);
	Rumble(bEmpty ? 0.5f : bStill ? 0.4f : 0.2f, 0.85f, bStrong ? 0.2f : 0.12f);
}

// ---- What the states look like ----

void AHataFxDirector::StateOfTown(const hata::Fighter& F, const FString& State)
{
	const FVector Foot = Feet(F), Way = FxFlat(F.facing);
	const float Floor = float(Foot.Z) + 1.0f;
	if (State == TEXT("ambusher_scrape"))
	{
		// Small: the sound is what warns. Whoever happens to look sees where it came from. On pale ground the dust is hardly seen, and a faint scuff stays.
		const FVector Side(-Way.Y, Way.X, 0.0);
		Stain(Foot - Way * 6.0, 0.48f, HataPalette::Mud * 1.1f, 0.95f, 0.95f);
		for (const double Left : {-1.0, 1.0})                  // to both sides of the sole, for from in front his own legs would hide it
		{
			Dust(Foot + Side * (Left * 16.0), Side * Left * 0.8 - Way * 0.5, 3, 40.0f, 0.34f, HataPalette::Soil * 1.3f, Floor, 0.0f, 0.7f);
			Scraps(Foot + Side * (Left * 14.0) + FVector(0.0, 0.0, 3.0), Side * Left - Way * 0.7 + FVector(0.0, 0.0, 0.5), 7, 3, 3.2f, HataPalette::Mud * 1.7f, Floor, 230.0f);
		}
	}
	else if (State == TEXT("mound_rise"))
	{
		Heave(Foot, F.def.radius + 0.35f);
	}
	else if (State == TEXT("mound_settle"))
	{
		Dust(Foot, FVector::ZeroVector, 4, 44.0f, 0.2f, HataPalette::Soil * 0.8f, Floor, 0.35f, 0.9f);
	}
	else if (State == TEXT("grappler_rope"))
	{
		if (FRope* Rope = RopeOf(F.id, true))
		{
			Rope->bWhirls = true;
			Rope->bFlies = Rope->bHolds = Rope->bFalls = false;
			Rope->Since = Now;
		}
	}
}

// ---- What a room tells ----

bool AHataFxDirector::OnTownEncounter(const hata::EncounterEvent& Event, const hata::PointDef* Point)
{
	using EGoal = hata::EncounterEvent::Kind;
	const FVector Me = Player() ? Feet(*Player()) : FVector::ZeroVector;
	const auto Say = [this](const TCHAR* Key, const FVector& At) { Audio->PlayAt(Audio->Entry("encounter", Key), At); };
	switch (Event.kind)
	{
		case EGoal::Bell:
		{
			const FTransform Beam = BeamOver(Point ? HataUnits::ToWorld(Point->at, GroundAt(Point->at) + 170.0f) : Me + FVector(0.0, 0.0, 170.0));
			const float Floor = Point ? GroundAt(Point->at) + 1.0f : float(Me.Z) + 1.0f;
			Say(TEXT("Bell"), Beam.GetLocation() - FVector(0.0, 0.0, 45.0));
			// What one sees of it is the dust that every stroke shakes off the beam.
			for (int32 i = 0; i < UE_ARRAY_COUNT(FxStrokesOfBell); ++i)
			{
				Afterwards(FxStrokesOfBell[i], [this, Beam, Floor, i] { Sift(Beam.GetLocation(), float(Beam.GetScale3D().X), float(Beam.Rotator().Yaw), Floor, i == 0 ? 1.0f : 0.7f); });
			}
			break;
		}
		case EGoal::Settled:
			if (Point)
			{
				const FVector Stake = HataUnits::ToWorld(Point->at, GroundAt(Point->at));
				Say(TEXT("Settled"), Stake + FVector(0.0, 0.0, 125.0));
				Dust(Stake, FVector::ZeroVector, 3, 30.0f, 0.16f, HataPalette::Dust * 0.7f, float(Stake.Z) + 1.0f, 0.1f, 0.8f);
			}
			break;
		case EGoal::Paced:
		{
			PacedAt = Now;
			const TArray<FString> Tens = Audio->Several("encounter", FString(), "PacedTens");
			const int32 Last = int32(Audio->Number("encounter", "PacedAll", 37.0f));
			const int32 Ten = Event.count > 0 && Event.count % 10 == 0 ? Event.count / 10 - 1 : INDEX_NONE;
			if (Event.count <= 0)
			{
				// From here on he only walks, until he is at the stone. The stone says so, and where it stands.
				PacedAt = -10.0f;
				Say(TEXT("PacedBack"), Point ? HataUnits::ToWorld(Point->at, GroundAt(Point->at) + 45.0f) : Me);
			}
			else if (Event.count == Last)
			{
				Say(TEXT("PacedLast"), Me);
			}
			else if (Tens.IsValidIndex(Ten))
			{
				Audio->PlayAt(Tens[Ten], Me);
			}
			else
			{
				Say(TEXT("Paced"), Me);
			}
			break;
		}
		case EGoal::Opened:
			Say(TEXT("Opened"), Me);
			Heave(Me, 1.5f);
			Afterwards(0.22f, [this, Me] { Heave(Me, 1.9f); });
			Shake(FVector::UpVector, 8.0f, 1.8f, 3.0f, 0.8f);
			Rumble(0.9f, 0.5f, 0.6f);
			Threads.Reset();
			Fell = Me;
			FellAt = Now;
			break;
		default:
			return false;
	}
	return true;
}

void AHataFxDirector::Heave(const FVector& Foot, float Metres)
{
	const float Floor = float(Foot.Z) + 1.0f, Reach = Metres * 100.0f;
	Stain(Foot, Metres * 1.25f, HataPalette::Mud * 0.8f, 0.8f, 0.95f);              // fresh earth is darker than what lies on top, and dull
	for (int32 Wave = 0; Wave < 3; ++Wave)
	{
		Afterwards(0.17f * Wave, [this, Foot, Floor, Reach, Wave]
		{
			for (int32 i = 0; i < 5; ++i)
			{
				const float Turn = 6.283f * (i + Random.GetFraction()) / 5.0f, Out = Reach * Random.FRandRange(0.3f, 0.9f);
				const FVector Way(FMath::Cos(Turn), FMath::Sin(Turn), 0.0), At = Foot + Way * Out;
				Scraps(At + FVector(0.0, 0.0, 6.0), FVector::UpVector * 1.4 + Way * 0.45, 5, 3, Wave == 0 ? 5.0f : 8.5f, HataPalette::Mud * 1.8f, Floor, 390.0f);
				Dust(At, Way * 0.4 + FVector::UpVector * 0.5, 2, 66.0f, 0.36f, HataPalette::Soil, Floor, 0.0f, 0.9f);
			}
			Scraps(Foot + FVector(0.0, 0.0, 10.0), FVector::UpVector, 5, 1, 13.0f, HataPalette::Straw * 0.6f, Floor, 260.0f);       // roots
		});
	}
}

bool AHataFxDirector::BellNear(const UWorld* World, const FVector& Place, double Within, FTransform& Frame, FBox& Box)
{
	double Nearest = Within;
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
	{
		const UStaticMesh* Mesh = It->GetWorld() == World ? It->GetStaticMesh() : nullptr;
		if (!Mesh || !Mesh->GetName().Contains(TEXT("KeepBell")))
		{
			continue;
		}
		// The rooms are built out of instances: the component itself lies at the origin of the world, wherever its bells hang.
		const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(*It);
		for (int32 i = 0; i < (Many ? Many->GetInstanceCount() : 1); ++i)
		{
			FTransform One = It->GetComponentTransform();
			if (Many)
			{
				Many->GetInstanceTransform(i, One, true);
			}
			const double Far = FVector::Dist2D(One.GetLocation(), Place);
			if (Far < Nearest)
			{
				Nearest = Far;
				Frame = One;
				Box = Mesh->GetBoundingBox();
			}
		}
	}
	return Nearest < Within;
}

FTransform AHataFxDirector::BeamOver(const FVector& Place) const
{
	FTransform Frame;
	FBox Box;
	if (BellNear(GetWorld(), Place, 350.0, Frame, Box))
	{
		// He who strikes it stands in front of it. Its frame lies along its own X, and the beam is on top.
		const FVector Top(Box.GetCenter().X, Box.GetCenter().Y, Box.Max.Z - 12.0);
		return FTransform(Frame.GetRotation(), Frame.TransformPosition(Top), FVector(Box.GetSize().X * 0.01 * Frame.GetScale3D().X, 1.0, 1.0));
	}
	FHitResult Above;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(HataFxBeam), true);
	const FVector From = Place + FVector(0.0, 0.0, 60.0);
	const bool bBeam = GetWorld()->LineTraceSingleByChannel(Above, From, From + FVector(0.0, 0.0, 700.0), ECC_Visibility, Query);
	return FTransform(FQuat::Identity, bBeam ? Above.ImpactPoint - FVector(0.0, 0.0, 4.0) : Place + FVector(0.0, 0.0, 130.0), FVector(2.0, 1.0, 1.0));
}

void AHataFxDirector::Sift(const FVector& From, float Metres, float Yaw, float Floor, float Strength)
{
	const FVector Along = FRotator(0.0, Yaw, 0.0).Vector();
	// Out of a few cracks, in threads that tear as they fall. Every thread is a row of small puffs that leave one after another.
	constexpr int32 PerCrack = 6;
	const int32 Cracks = FMath::RoundToInt32(6 * Strength);
	FHataParticle P;
	for (int32 i = 0; i < Cracks * PerCrack; ++i)
	{
		if (i % PerCrack == 0)
		{
			P.At = From + Along * (Metres * Random.FRandRange(-48.0f, 48.0f)) + FVector(-Along.Y, Along.X, 0.0) * Random.FRandRange(-7.0f, 7.0f);
			P.Velocity = FVector(Random.FRandRange(-7.0f, 7.0f), Random.FRandRange(-7.0f, 7.0f), -25.0f);
			P.Delay = Random.FRandRange(0.0f, 0.12f);
		}
		P.Life = Random.FRandRange(1.2f, 1.9f); P.Size0 = 5.0f; P.Size1 = Random.FRandRange(16.0f, 30.0f); P.Gravity = 330.0f; P.Drag = 1.3f; P.Floor = Floor;
		P.Spin = Random.FRandRange(-0.4f, 0.4f); P.Delay += Random.FRandRange(0.03f, 0.08f); P.Colour = HataPalette::LimeDust * 0.8f; P.Strength = 0.3f * Strength;
		Sheets.Add(EHataSheet::Puff, P, Now, Random);
		for (int32 k = 0; k < 2; ++k)                          // grains, which are seen where the cloud is not
		{
			FHataParticle Grain = P;
			Grain.At += FVector(Random.FRandRange(-6.0f, 6.0f), Random.FRandRange(-6.0f, 6.0f), 0.0f);
			Grain.Life = 1.9f; Grain.Size0 = Grain.Size1 = Random.FRandRange(0.7f, 1.7f); Grain.Gravity = 620.0f; Grain.Drag = 1.9f; Grain.Shape = 3.0f; Grain.Spin = 6.0f; Grain.Strength = 1.0f;
			Sheets.Add(EHataSheet::Debris, Grain, Now, Random);
		}
	}
}

// ---- Shelves ----

void AHataFxDirector::Pages(const FVector& At, const FVector& Way, int32 Count, float Speed, float Floor)
{
	for (int32 i = 0; i < Count; ++i)
	{
		FHataParticle P;
		P.At = At + Random.GetUnitVector() * 14.0;
		P.Velocity = (Way.GetSafeNormal() * 0.8 + Random.GetUnitVector() * 0.7 + FVector(0.0, 0.0, 0.8)) * Speed * Random.FRandRange(0.4f, 1.0f);
		P.Size0 = P.Size1 = Random.FRandRange(17.0f, 25.0f);
		P.Life = Random.FRandRange(9.0f, 16.0f); P.Gravity = 190.0f; P.Drag = 2.4f; P.Floor = Floor;
		P.Shape = 5.0f; P.Spin = Random.FRandRange(1.6f, 5.0f) * (Random.GetFraction() < 0.5f ? -1.0f : 1.0f);
		P.Colour = HataPalette::Paper * Random.FRandRange(0.8f, 1.1f);
		Sheets.Add(EHataSheet::Debris, P, Now, Random);
	}
}

void AHataFxDirector::BreakShelf(const FVector& Foot, float Metres, float Floor)
{
	// It is as wide as it shelters somebody, and it goes over away from whoever struck it. Paper is light: what flies highest is the pages.
	const FVector Me = Player() ? Feet(*Player()) : Foot - FVector(100.0, 0.0, 0.0), Way = (Foot - Me).GetSafeNormal2D(), Side(-Way.Y, Way.X, 0.0);
	for (int32 i = 0; i < 6; ++i)
	{
		const FVector At = Foot + Side * (Metres * 100.0 * ((i + 0.5) / 3.0 - 1.0)) + FVector(0.0, 0.0, Random.FRandRange(45.0f, 165.0f));
		Scraps(At, Way, 3, 2, 26.0f, HataPalette::Wood, Floor, 360.0f);
		Scraps(At, Way, 2, 0, 15.0f, HataPalette::Indigo * 1.8f, Floor, 230.0f);       // covers
		Pages(At, Way, 4, 380.0f, Floor);
		Dust(FVector(At.X, At.Y, Foot.Z + 25.0), Way * 0.5, 1, 62.0f, 0.24f, HataPalette::Dust, Floor);
	}
	Afterwards(0.16f, [this, Foot, Way, Floor] { Pages(Foot + FVector(0.0, 0.0, 120.0), Way, 8, 300.0f, Floor); });
	// The ink that stood on it
	const FVector Ink = Foot + Way * 55.0 + Side * Random.FRandRange(-40.0f, 40.0f);
	Scraps(Ink + FVector(0.0, 0.0, 70.0), Way, 14, 4, 2.4f, HataPalette::Ink, Floor, 330.0f);
	Afterwards(0.28f, [this, Ink] { Stain(Ink, 0.55f, HataPalette::Ink, 0.92f, 0.12f); });
	Shake(FVector::UpVector, 2.6f * NearPlayer(Foot), 0.4f * NearPlayer(Foot), 0.0f, 0.25f);
}

// ---- The rope ----

FVector AHataFxDirector::LeftHand(const hata::Fighter& F) const
{
	const AHataFighter* Body = Arena.IsValid() ? Arena->BodyOf(F.id) : nullptr;
	TInlineComponentArray<USkeletalMeshComponent*> Skins;
	if (Body)
	{
		Body->GetComponents(Skins);
	}
	for (const USkeletalMeshComponent* Skin : Skins)
	{
		if (Skin->GetSkeletalMeshAsset() && Skin->DoesSocketExist(TEXT("hand_l")))
		{
			return Skin->GetSocketLocation(TEXT("hand_l"));
		}
	}
	const FVector Way = FxFlat(F.facing);
	return Feet(F) + FVector(0.0, 0.0, Height(F) * 0.62) + Way * 35.0 + FVector(Way.Y, -Way.X, 0.0) * 26.0;
}

AHataFxDirector::FRope* AHataFxDirector::RopeOf(hata::FighterId Owner, bool bNew)
{
	FRope* Rope = Ropes.FindByPredicate([Owner](const FRope& One) { return One.Owner == Owner; });
	const TObjectPtr<UStaticMesh>* Line = Library ? Library->Meshes.Find(TEXT("SM_FxRope")) : nullptr;
	const TObjectPtr<UStaticMesh>* Noose = Library ? Library->Meshes.Find(TEXT("SM_FxNoose")) : nullptr;
	if (Rope || !bNew || !Line || !Noose)
	{
		return Rope;
	}
	const auto Make = [this](UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetupAttachment(RootComponent);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Mesh);
		if (UMaterialInstanceDynamic* Look = Part->CreateDynamicMaterialInstance(0))
		{
			// These meshes have no paint, which its material takes for dirt and moss from end to end. Fresh rope is pale, and it has to be seen.
			Look->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.5f, 1.4f, 1.2f));
			for (const TCHAR* Grown : {TEXT("DirtColour"), TEXT("MossColour")})
			{
				Look->SetVectorParameterValue(Grown, FLinearColor(0.35f, 0.275f, 0.165f));
			}
		}
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->RegisterComponent();
		return Part;
	};
	Rope = &Ropes.AddDefaulted_GetRef();
	Rope->Owner = Owner;
	Rope->Noose = Make(*Noose);
	for (int32 i = 0; i < FxRopeParts; ++i)
	{
		Rope->Parts.Add(Make(*Line));
	}
	return Rope;
}

void AHataFxDirector::LoseRope(FRope& Rope)
{
	Rope.Noose->DestroyComponent();
	for (UStaticMeshComponent* Part : Rope.Parts)
	{
		Part->DestroyComponent();
	}
	Rope.Parts.Reset();
}

// Wave: centimetres by which it still swings to the sides on its way
void AHataFxDirector::LayRope(FRope& Rope, float Slack, float Wave)
{
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Rope.Knot - Rope.Hand).GetSafeNormal();
	const auto At = [&](float Share) { return HataFx::Rope(Rope.Hand, Rope.Knot, Share, Slack, Rope.Floor + 1.5f) + Side * (Wave * FMath::Sin(6.283f * (1.6f * Share - 3.2f * Now)) * 4.0f * Share * (1.0f - Share)); };
	FVector From = Rope.Hand;
	for (int32 i = 0; i < Rope.Parts.Num(); ++i)
	{
		const FVector To = At(float(i + 1) / Rope.Parts.Num()), Along = To - From;
		Rope.Parts[i]->SetWorldTransform(FTransform(Along.ToOrientationQuat(), From, FVector(FMath::Max(Along.Size() * 1.02, 0.1) / FxRopeMesh, 1.0, 1.0)));
		From = To;
	}
}

void AHataFxDirector::TendRopes(float DeltaSeconds)
{
	const hata::CombatWorld& World = *Arena->World();
	for (int32 i = Ropes.Num() - 1; i >= 0; --i)
	{
		FRope& Rope = Ropes[i];
		const hata::Fighter* Owner = World.Find(Rope.Owner);
		const bool bStands = Owner && hata::InFight(*Owner);
		if (bStands)
		{
			Rope.Hand = LeftHand(*Owner);
			Rope.Floor = float(Feet(*Owner).Z);
		}
		const auto Drop = [&]
		{
			Rope.bWhirls = Rope.bFlies = Rope.bHolds = false;
			Rope.bFalls = true;
			Rope.Since = Now;
		};
		if (Rope.bWhirls)
		{
			// It goes round beside his hand until he lets go: whoever sees that knows what will come, and that it comes from afar.
			if (!bStands || Owner->phase != hata::Phase::Startup)
			{
				if (Now - Rope.Since > 0.1f) { Drop(); }
			}
			const FVector Way = Owner ? FxFlat(Owner->facing) : FVector::ForwardVector;
			const float Turn = -(Now - Rope.Since) * 15.0f;
			const FVector Out = Way * FMath::Cos(Turn) + FVector::UpVector * FMath::Sin(Turn);
			Rope.Knot = Rope.Hand + Out * 34.0;
			Rope.Noose->SetWorldTransform(FTransform(Out.ToOrientationQuat(), Rope.Knot, FVector(1.15)));
			LayRope(Rope, 0.0f, 0.0f);
			continue;
		}
		if (Rope.bFlies)
		{
			const bool bGoes = std::any_of(World.Projectiles().begin(), World.Projectiles().end(), [&](const hata::Projectile& Shot) { return Shot.id == Rope.Shot; });
			if (!bGoes)
			{
				const auto Held = std::find_if(World.Fighters().begin(), World.Fighters().end(), [&](const hata::Fighter& F) { return F.slowTicks > 0 && F.id != Rope.Owner && FVector::Dist2D(Feet(F), Rope.Knot) < 260.0; });
				if (Held != World.Fighters().end())
				{
					Rope.bFlies = false;
					Rope.bHolds = true;
					Rope.Caught = Held->id;
				}
				else
				{
					Drop();
				}
			}
			else
			{
				const FVector Side = FVector::CrossProduct(FVector::UpVector, Rope.Way);
				Rope.Noose->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Rope.Way, FVector::UpVector + Side * (0.7f * FMath::Sin(Now * 19.0f))).ToQuat(), Rope.Knot, FVector(1.35)));
				LayRope(Rope, 10.0f + 0.05f * float(FVector::Dist(Rope.Hand, Rope.Knot)), 13.0f);
				continue;
			}
		}
		if (Rope.bHolds)
		{
			const hata::Fighter* Caught = World.Find(Rope.Caught);
			if (!Caught || !hata::InFight(*Caught) || Caught->slowTicks <= 0 || !bStands)
			{
				Audio->PlayAt(Audio->Entry("phase", TEXT("Held"), "onRelease"), Rope.Knot);
				Scraps(Rope.Knot, FVector::UpVector, 8, 1, 9.0f, HataPalette::Hemp * 1.6f, Rope.Floor + 1.0f, 210.0f);
				Drop();
			}
			else
			{
				// Round his body, and tight: it bites into his clothes, sits askew where it is pulled, and trembles.
				const AHataFighter* Body = Arena->BodyOf(Rope.Caught);
				const FVector Trunk = Body && Body->Visual ? Body->Visual->Trunk() : Chest(*Caught) - FVector(0.0, 0.0, 20.0);
				const FVector Pull = (Rope.Hand - Trunk).GetSafeNormal2D(), Across(-Pull.Y, Pull.X, 0.0), Front = FxFlat(Caught->facing);
				const double Ahead = Pull | Front, Aside = Across | Front;       // a man is broader than he is deep
				const double Along = FMath::Sqrt(FMath::Square(FxWaistDeep * Ahead) + FMath::Square(FxWaistWide * Aside)), Broad = FMath::Sqrt(FMath::Square(FxWaistDeep * Aside) + FMath::Square(FxWaistWide * Ahead));
				Rope.Knot = Trunk + Pull * (Along + 1.0) + FVector(0.0, 0.0, 3.0 + 0.4 * FMath::Sin(Now * 31.0f));
				Rope.Noose->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(-Pull - FVector(0.0, 0.0, 0.24) + Across * 0.06, FVector::UpVector).ToQuat(), Rope.Knot, FVector(Along / FxNooseRadius, Broad / FxNooseRadius, 0.9)));
				LayRope(Rope, 5.0f, 1.2f);
				continue;
			}
		}
		// It falls, lies there for a moment, and he hauls it in. From a dead hand it just falls.
		const float Age = Now - Rope.Since;
		if (Age > FxRopeHauled + (bStands ? 0.0f : 0.8f))
		{
			LoseRope(Rope);
			Ropes.RemoveAt(i);
			continue;
		}
		Rope.Hand.Z = bStands ? Rope.Hand.Z : FMath::Max(Rope.Hand.Z - 420.0 * Age * DeltaSeconds * 2.0, double(Rope.Floor) + 2.0);
		Rope.Knot.Z = FMath::Max(Rope.Knot.Z - 981.0 * Age * DeltaSeconds, double(Rope.Floor) + 2.0);
		if (bStands && Age > FxRopeDrops)
		{
			Rope.Knot = FMath::Lerp(Rope.Knot, Rope.Hand, FMath::Clamp(DeltaSeconds * 9.0f, 0.0f, 1.0f));
		}
		const FVector Along = (Rope.Knot - Rope.Hand).GetSafeNormal2D();
		Rope.Noose->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Along.IsNearlyZero() ? FVector::ForwardVector : Along, FVector::UpVector).ToQuat(), Rope.Knot, FVector(1.35)));
		LayRope(Rope, FMath::Min(60.0f, 0.3f * float(FVector::Dist(Rope.Hand, Rope.Knot))), 5.0f);
	}
}

// ---- The twins ----

// Whose blade falls is written in a score, and the music of each phase is written on the same one. It begins with the first blade and is brought back to
// them whenever the fight has waited: a dodge in the last moment slows the fight down, and a screen stops it, but the sound card goes on.
// Ten ticks are lost to the music there. It gets them back as soon as time runs as usual, and is not touched before. When the player falls, time slows down
// as well, and there is no blade any more for which it would have to be in time: it goes on by itself to its end.
void AHataFxDirector::TimeSlowed()
{
	SlowTill = Arena->World()->Now() + FxSlowTicks;
	BladesAt = -FxComparedEvery;
}

void AHataFxDirector::FollowScore()
{
	const hata::BossDef* Boss = Arena->Boss();
	const hata::BrainMemory* Memory = Boss && !Arena->Quiet() ? Leader() : nullptr;
	const bool bPhase = Memory && Memory->bossPhase >= 0 && Memory->bossPhase < int32(Boss->phases.size());
	const FString Mechanic = bPhase ? HataUnits::ToText(Boss->phases[size_t(Memory->bossPhase)].mechanic) : FString();
	const FString Piece = Mechanic.IsEmpty() ? FString() : Audio->Entry("twinMusic", Mechanic);
	if (Piece != Blades.Piece)
	{
		if (Audio->MusicNow() == Blades.Piece && !Blades.Piece.IsEmpty())
		{
			Audio->Music(FString(), 0.0f, FxMusicOut);
		}
		Blades = {Piece, -1, hata::Tick(FMath::RoundToInt32(Audio->Seconds(Piece) * hata::kTicksPerSecond))};
		BladesAt = SlowTill = -1;
	}
	if (Piece.IsEmpty() || Memory->step <= 0 || Memory->beat.every <= 0 || !Player() || !hata::InFight(*Player()))
	{
		return;
	}
	const hata::Tick Tick = Arena->World()->Now();
	const bool bNew = Memory->beat.from != Blades.From;
	Blades.From = Memory->beat.from;
	if (!Blades.Sounds(Tick) || Tick < SlowTill || (!bNew && Tick < BladesAt + FxComparedEvery))
	{
		return;
	}
	BladesAt = Tick;
	const hata::Tick Ahead = Audio->MusicNow() == Piece ? Blades.Ahead(Tick, Audio->MusicSeconds() * hata::kTicksPerSecond) : MAX_int32;
	UE_LOG(LogHata, Verbose, TEXT("HATA_SCORE %s at %d, ahead by %d"), *Piece, int32(Blades.Place(Tick)), Ahead == MAX_int32 ? 0 : int32(Ahead));
	if (FMath::Abs(Ahead) > Audio->Number("twinMusic", "driftTicks", 3.0f))
	{
		Audio->Music(Piece, float(Blades.Place(Tick)) / hata::kTicksPerSecond, Ahead == MAX_int32 ? 0.05f : 0.12f);
	}
}

// ---- Every frame ----

void AHataFxDirector::Afterwards(float Seconds, TFunction<void()> Do) { Later.Add({Now + Seconds, MoveTemp(Do)}); }

void AHataFxDirector::Crackle(const FVector& At, float Seconds)
{
	if (!Straws.ContainsByPredicate([&](const FStraw& One) { return FVector::DistSquared(One.At, At) < 100.0 && One.Until > Now; }))
	{
		Straws.Add({At, Now + 0.25f, Now + Seconds});
	}
}

void AHataFxDirector::ForgetTown()
{
	for (FRope& Rope : Ropes)
	{
		LoseRope(Rope);
	}
	Ropes.Reset();
	Later.Reset();
	Straws.Reset();
	Threads.Reset();
	Blades = FHataFxScore();
	Guarded = FHataFxGuard();
	PacedAt = FellAt = -10.0f;
	ThreadDue = 0.0f;
	for (TActorIterator<AHataMarker> It(GetWorld()); It; ++It)
	{
		// The stone is a clue at the foot of one slope, and on the other the place from which the steps are counted.
		const std::string Id = HataUnits::ToStd(It->IdText());
		if ((It->Kind == EHataMarker::Clue && FxHasThing(Id, "red_thread")) || (It->Kind == EHataMarker::Point && Id == "pace"))
		{
			Threads.Add(It->GetActorLocation() + FVector(0.0, 0.0, 45.0));
		}
	}
}

void AHataFxDirector::FollowTown(float DeltaSeconds)
{
	for (int32 i = 0; i < Later.Num();)                       // one of them may add another
	{
		if (Later[i].Due <= Now)
		{
			const TFunction<void()> Do = MoveTemp(Later[i].Do);
			Later.RemoveAt(i);
			Do();
			continue;
		}
		++i;
	}
	TendRopes(DeltaSeconds);
	const FVector Me = Player() ? Feet(*Player()) : FVector::ZeroVector;
	Straws.RemoveAll([this](const FStraw& One) { return One.Until <= Now; });
	for (FStraw& One : Straws)
	{
		if (Now >= One.Due)
		{
			One.Due = Now + Random.FRandRange(0.28f, 0.95f);
			Audio->PlayAt(Audio->Entry("place", TEXT("straw")), One.At + FVector(0.0, 0.0, 40.0));
		}
	}
	if (Now >= ThreadDue && !Threads.IsEmpty())
	{
		// The wind takes the loose end now and then. Only whoever stands near hears it.
		ThreadDue = Now + 0.4f;
		for (const FVector& Stone : Threads)
		{
			if (FVector::Dist2D(Stone, Me) < Audio->Number("place", "threadMetres", 5.0f) * 100.0f)
			{
				Audio->PlayAt(Audio->Entry("place", TEXT("thread")), Stone);
				ThreadDue = Now + Random.FRandRange(1.9f, 4.4f);
				break;
			}
		}
	}
	if (FellAt > 0.0f && Now - FellAt < 12.0f && FVector::Dist2D(Me, Fell) > 300.0)
	{
		// He comes to himself under the hole: what has not come down with him does so now.
		FellAt = -10.0f;
		const float Floor = float(Me.Z) + 1.0f;
		for (int32 i = 0; i < 5; ++i)
		{
			Afterwards(0.25f + 0.3f * i, [this, Me, Floor]
			{
				const FVector At = Me + FVector(Random.FRandRange(-110.0f, 110.0f), Random.FRandRange(-110.0f, 110.0f), 330.0f);
				Scraps(At, -FVector::UpVector, 5, 3, 4.5f, HataPalette::Mud * 1.4f, Floor, 120.0f);
				Dust(At, -FVector::UpVector * 1.6, 2, 46.0f, 0.24f, HataPalette::Soil * 0.8f, Floor);
			});
		}
	}
}
