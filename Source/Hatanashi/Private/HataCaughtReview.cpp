// The last chapter in the workshop, second part: things and where they are. That the spear of the lord sticks in the post and not in the man behind it, however near the post was, and that
// its point stays there until he pulls it out; that he drops it when he is kept from laying it down; that a banner stands upright where the rules have it on the tick on which it is planted;
// and that a wall of bamboo comes out of the ground. Begun by Keep(): in the mode "measure", and in "fights" the sheets.
#include "HataAnimStage.h"
#include "HataAnimClips.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif

namespace
{
	const TCHAR* const StuckSpear = TEXT("SM_GenkeiSpear_A");
	const TCHAR* const StuckSword = TEXT("SM_Katana_A");

	const UStaticMeshComponent* StuckThing(const AActor* Of, const TCHAR* Mesh)       // wherever it is, also when he has it no more
	{
		TInlineComponentArray<UStaticMeshComponent*> All(Of);
		for (const UStaticMeshComponent* Thing : All)
		{
			if (Thing->GetStaticMesh() && Thing->GetStaticMesh()->GetName() == Mesh && Thing->IsVisible())
			{
				return Thing;
			}
		}
		return nullptr;
	}
}

void AHataAnimReview::KeepThings(bool bPictures)
{
	const hata::FighterId Me = 0;
	const hata::FighterDef Foe = SparringPartner(Player);
	const hata::FighterDef* Lord = DefOf(TEXT("boss_genkei"));
	if (Lord == &Player)
	{
		return;
	}
	const auto Tell = [this](bool bGood, const FString& Line)
	{
		Problems += bGood ? 0 : 1;
		Say(TEXT("keep ") + Line + (bGood ? TEXT("") : TEXT("  WRONG")));
	};

	// --- The spear in the post. Metres: from him to the wood, and the middle of the post beside his line.
	struct FPost { const char* Move; double Wood, Aside; };
	const FPost Posts[] = {{"move_genkei_thrust_1", 1.1, 0.0}, {"move_genkei_thrust_1", 2.0, 0.42}, {"move_genkei_thrust_2", 2.0, -0.42}, {"move_genkei_thrust_2", 0.6, 0.0}, {"move_genkei_thrust_3", 3.1, 0.0}, {"move_genkei_thrust_3", 1.4, 0.2}, {"move_genkei_charge", 4.5, 0.0}, {"move_genkei_charge", 2.6, -0.3}};
	constexpr double Radius = 50.0;
	if (bPictures)
	{
		BeginSheet(8, FIntPoint(330, 300));
	}
	double Free = 0.0;                               // his hips in the same blow when nothing stops it
	for (int32 Each = 0; Each < 2 * UE_ARRAY_COUNT(Posts); ++Each)
	{
		const FPost& One = Posts[Each / 2];
		const bool bPost = Each % 2 == 1;
		if (!bPost && bPictures)
		{
			continue;
		}
		FStage Stage(*this);
		hata::FighterDef Def = SparringPartner(*Lord);
		Def.id = "boss_genkei_keep";
		Stage.Add(Def, hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(Foe, hata::Rank::Peasant, hata::Team::Player, {static_cast<float>(One.Wood + 1.9), 0.0f}, {-1.0f, 0.0f});
		Stage.Visual(0).StageWorld = &Stage.World;
		hata::PropDef Cover;
		Cover.at = {static_cast<float>(One.Wood + FMath::Sqrt(Radius * Radius - FMath::Square(One.Aside * 100.0)) / 100.0), static_cast<float>(One.Aside)};
		Cover.radius = static_cast<float>(Radius / 100.0);
		Cover.tag = "pillar";
		if (bPost)
		{
			Stage.World.AddProp(Cover);
		}
		const FVector Middle = HataUnits::ToWorld(Cover.at);
		AStaticMeshActor* Pole = nullptr;
		if (bPictures)
		{
			Pole = GetWorld()->SpawnActor<AStaticMeshActor>();
			Pole->SetMobility(EComponentMobility::Movable);
			Pole->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
			Pole->SetActorLocation(Middle + FVector(0.0, 0.0, 125.0));
			Pole->SetActorScale3D(FVector(Radius / 50.0, Radius / 50.0, 2.5));
		}
		Stage.Advance(20);
		Stage.World.Submit(Me, AttackOrder(One.Move));
		const UHataFighterVisual& Visual = Stage.Visual(0);
		int32 Since = -1, Held = 0;
		double Shallow = 1e9, Deep = -1e9, Moves = 0.0, Before = -1e9, Room = 1e9, Off = 0.0, Hips = 0.0, After = 0.0, Runs = 0.0, Flies = 0.0;
		FVector Point = FVector::ZeroVector, WasHips = Visual.Body->GetSocketLocation(TEXT("pelvis")) - Stage.Actors[0]->GetActorLocation();
		FString Clip;
		for (int32 T = 0; T < 300; ++T)
		{
			Stage.Advance();
			for (const hata::WorldEvent& Event : Stage.World.WorldEvents())
			{
				if (Event.kind == hata::WorldEventKind::Caught && Event.who == Me)          // what GetStuck() of the brain does
				{
					hata::Fighter& Now = *Stage.World.FindMutable(Me);
					for (int32 M = 0; M < static_cast<int32>(Now.def.moves.size()); ++M)
					{
						if (Now.def.moves[M].id == "move_genkei_stuck")
						{
							Now.phase = hata::Phase::Recovery;
							Now.phaseTick = 0;
							Now.moveIndex = M;
							Now.desiredVelocity = {};
						}
					}
					Since = 0;
				}
			}
			FVector Grip, Tip;
			if (!Visual.WeaponLine(Grip, Tip))
			{
				Tip = FVector::ZeroVector;
			}
			const FVector Now = Visual.Body->GetSocketLocation(TEXT("pelvis")), Rear = Visual.Body->GetSocketLocation(TEXT("hand_r")), Front = Visual.Body->GetSocketLocation(TEXT("hand_l"));
			const FVector Line = (Tip - Grip).GetSafeNormal();
			const double In = Radius - FVector::Dist2D(Tip, Middle);
			const bool bSticks = Visual.Shown.Clip && FString(Visual.Shown.Clip->Name).StartsWith(TEXT("genkei_stuck")) && Visual.Shown.Frame < 139.0f;
			const FVector There = Now - Stage.Actors[0]->GetActorLocation();
			Hips = T > 0 ? FMath::Max(Hips, FVector::Dist(There, WasHips)) : Hips;
			WasHips = There;
			if (Since < 0)
			{
				Before = FMath::Max(Before, In);
			}
			else if (bSticks)
			{
				Clip = Visual.Shown.Clip->Name;
				Moves = Held > 0 ? FMath::Max(Moves, FVector::Dist(Tip, Point)) : Moves;
				Shallow = FMath::Min(Shallow, In);
				Deep = FMath::Max(Deep, In);
				for (const FVector& Hand : {Rear, Front})
				{
					Room = FMath::Min(Room, FVector::Dist2D(Hand, Middle) - Radius);
				}
				Room = FMath::Min(Room, FVector::Dist2D(Now, Middle) - Radius);
				const float Frame = Visual.Shown.Frame;
				Off = Held > 4 ? FMath::Max(Off, FMath::PointDistToLine(Rear, Line, Tip)) : Off;
				Off = Held > 4 && FHataAnimClip::Within(Visual.Shown.Clip->Holds, Frame) ? FMath::Max(Off, FMath::PointDistToLine(Front, Line, Tip)) : Off;
				Runs = FMath::Max(Runs, static_cast<double>(-Visual.Fast.Slid));
				Point = Tip;
				++Held;
			}
			else
			{
				After = In;
				Flies = Since > 142 ? FMath::Max(Flies, FVector::Dist(Tip, Point)) : Flies;
				Point = Tip;
			}
			Since += Since >= 0 ? 1 : 0;
			static const int32 At[] = {1, 6, 14, 40, 90, 138, 146, 162};
			if (bPictures && (TArrayView<const int32>(At).Contains(Since)))
			{
				const FVector Spot = Stage.Actors[0]->GetActorLocation() + FVector(100.0, 0.0, 0.0);
				Shoot({Spot + FVector(-40.0, -620.0, 130.0), Spot, 40.0f}, FString::Printf(TEXT("%s, wood at %.1f m, %d"), *HataUnits::ToText(One.Move).RightChop(12), One.Wood, Since));
			}
		}
		if (Pole)
		{
			Pole->Destroy();
		}
		if (!bPost)
		{
			Free = Hips;
		}
		else if (!bPictures)
		{
			Tell(Held > 120 && Before < 20.0 && Shallow > 4.0 && Deep < 30.0 && Moves < 2.0 && Room > 5.0 && Off < 12.0 && Hips < Free + 5.0 && Flies < 40.0 && (After < 0.0 || One.Wood < 1.0), FString::Printf(TEXT("caught: %-20s the wood at %.1f m, %+.2f beside him: %-16s for %d ticks; the point is %.1f to %.1f cm in it (%.1f before the rules say so) and moves by %.2f cm in a tick at most; hands and hips %.0f cm before it, the shaft %.0f cm back in hands that are %.1f cm from it; hips %.1f cm in a tick (%.1f without a post); it comes out by %.0f cm in a tick at most, and at the end it is %.0f cm before it"),
				*HataUnits::ToText(One.Move).RightChop(5), One.Wood, One.Aside, *Clip, Held, Shallow, Deep, Before, Moves, Room, Runs, Off, Hips, Free, Flies, -After));
		}
	}
	if (bPictures)
	{
		EndSheet(TEXT("keep_caught"));
		BeginSheet(8, FIntPoint(330, 330));
	}

	// --- He is kept from laying it down: by a blow while he does it, and because the fight goes on without that.
	struct FLoses { const TCHAR* State; int32 Struck; };         // the tick of the draw in which a blow meets him; -1: none
	for (const FLoses& One : {FLoses{TEXT("genkei_draw"), 6}, FLoses{TEXT("genkei_draw"), 14}, FLoses{TEXT("genkei_draw"), 20}, FLoses{TEXT("genkei_men"), -1}, FLoses{TEXT("genkei_alone"), -1}})
	{
		FStage Stage(*this);
		hata::FighterDef Def = SparringPartner(*Lord);
		Def.id = "boss_genkei_keep";
		Stage.Add(Def, hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(Foe, hata::Rank::Peasant, hata::Team::Player, {2.0f, 0.0f}, {-1.0f, 0.0f});
		Stage.Visual(0).StageWorld = &Stage.World;
		Stage.Advance(20);
		const UHataFighterVisual& Visual = Stage.Visual(0);
		int32 NoSpear = 0, NoSword = 0;
		double Jump[2] = {0.0, 0.0};
		int32 When[2] = {0, 0};
		FVector Was[2][2];
		for (int32 T = 0; T < 110; ++T)
		{
			if (T == One.Struck)
			{
				Stage.World.Inflict(hata::kNoFighter, Me, 0.0f, 0.0f, "", 40);
				Stage.States.Reset();
			}
			else if (One.Struck < 0 || T < One.Struck)
			{
				Stage.States.Add(Me, One.State);
			}
			const UStaticMeshComponent* Things[2] = {StuckThing(Stage.Actors[0], StuckSpear), StuckThing(Stage.Actors[0], StuckSword)};
			for (int32 K = 0; K < 2 && T == 0; ++K)
			{
				Was[K][0] = Things[K] ? Things[K]->GetComponentTransform().TransformPosition(FVector(K ? 0.0 : -120.0, 0.0, 0.0)) : FVector::ZeroVector;
				Was[K][1] = Things[K] ? Things[K]->GetComponentTransform().TransformPosition(FVector(K ? 70.0 : 170.0, 0.0, 0.0)) : FVector::ZeroVector;
			}
			Stage.Advance();
			Things[0] = StuckThing(Stage.Actors[0], StuckSpear);
			Things[1] = StuckThing(Stage.Actors[0], StuckSword);
			NoSpear += Things[0] ? 0 : 1;
			NoSword += Things[1] ? 0 : 1;
			for (int32 K = 0; K < 2; ++K)
			{
				for (int32 End = 0; End < 2 && Things[K]; ++End)
				{
					const FVector Now = Things[K]->GetComponentTransform().TransformPosition(FVector(K ? (End ? 70.0 : 0.0) : End ? 170.0 : -120.0, 0.0, 0.0));
					const double Way = FVector::Dist(Now, Was[K][End]);
					When[K] = Way > Jump[K] ? T : When[K];
					Jump[K] = FMath::Max(Jump[K], Way);
					Was[K][End] = Now;
				}
			}
			static const int32 At[] = {1, 8, 16, 22, 28, 36, 50, 90};
			if (bPictures && TArrayView<const int32>(At).Contains(T))
			{
				const FVector Spot = Stage.Actors[0]->GetActorLocation();
				Shoot({Spot + FVector(420.0, -330.0, 70.0), Spot, 42.0f}, FString::Printf(TEXT("%s, struck at %d: %d"), One.State, One.Struck, T));
			}
		}
		const UStaticMeshComponent* Lies = StuckThing(Stage.Actors[0], StuckSpear);
		const double High = Lies ? Lies->GetComponentLocation().Z : 1000.0, Leans = Lies ? FMath::Abs(Lies->GetComponentTransform().GetUnitAxis(EAxis::X).Z) : 1.0;
		if (!bPictures)
		{
			Tell(NoSpear == 0 && NoSword == 0 && Lies && !Lies->GetAttachParent() && High < 14.0 && Leans < 0.06 && Jump[0] < 55.0 && Jump[1] < 55.0 && Visual.Thing(StuckSword) && Visual.Thing(StuckSword)->GetAttachSocketName() == TEXT("hand_r"),
				FString::Printf(TEXT("loses: %-13s %-16s the spear is gone on %d ticks and lies at %.0f cm in the end, its ends go %.0f cm in a tick at most (%d); the sword is gone on %d, and its ends go %.0f (%d)"), One.State, One.Struck < 0 ? TEXT("shown at once") : *FString::Printf(TEXT("struck at %d"), One.Struck), NoSpear, High, Jump[0], When[0], NoSword, Jump[1], When[1]));
		}
	}

	// --- A banner is planted: on the tick on which the arena begins to draw it, his is where the rules have it, and upright.
	struct FPlants { const TCHAR* Boss; const TCHAR* Body; const char* Move; const TCHAR* Banner; };
	for (const FPlants& One : {FPlants{TEXT("boss_genkei"), TEXT("boss_genkei_sword"), "move_genkei_plant", TEXT("SM_GenkeiBanner_A")}, FPlants{TEXT("boss_higaki"), TEXT("boss_higaki"), "move_higaki_plant", TEXT("SM_RoomRedBanner_A")}})
	{
		if (DefOf(One.Boss) == &Player)
		{
			continue;
		}
		FStage Stage(*this);
		hata::FighterDef Def = SparringPartner(*DefOf(One.Boss));
		Def.id = HataUnits::ToStd(One.Body);
		Stage.Add(Def, hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(Foe, hata::Rank::Peasant, hata::Team::Player, {9.0f, 0.0f}, {-1.0f, 0.0f});
		Stage.Advance(20);
#if WITH_EDITOR
		FAssetCompilingManager::Get().FinishAllCompilation();        // a mesh that is not built yet is not in the picture
#endif
		Stage.World.Submit(Me, AttackOrder(One.Move));
		bool bDone = false;
		for (int32 T = 0; T < 90 && !bDone; ++T)
		{
			Stage.Advance();
			const UStaticMeshComponent* Pole = StuckThing(Stage.Actors[0], One.Banner);
			static const int32 At[] = {8, 16, 24, 30, 34, 38, 41};
			if (bPictures && TArrayView<const int32>(At).Contains(T))
			{
				const FVector Spot = Stage.Actors[0]->GetActorLocation();
				Shoot({Spot + FVector(120.0, -560.0, 90.0), Spot + FVector(0.0, 0.0, 40.0), 42.0f}, FString::Printf(TEXT("%s %d"), *HataUnits::ToText(One.Move).RightChop(5), T));
			}
			bDone = Stage.Get(Me).phase == hata::Phase::Active;
			if (bDone && bPictures)
			{
				const FVector Spot = Stage.Actors[0]->GetActorLocation();
				Shoot({Spot + FVector(120.0, -560.0, 90.0), Spot + FVector(0.0, 0.0, 40.0), 42.0f}, FString::Printf(TEXT("%s, planted"), *HataUnits::ToText(One.Move).RightChop(5)));
			}
			else if (bDone)
			{
				const FVector Foot = Pole ? Pole->GetComponentLocation() - HataUnits::ToWorld(Stage.Get(Me).position) - FVector(60.0, 0.0, 0.0) : FVector(1000.0);
				const double Leans = Pole ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Pole->GetComponentTransform().GetUnitAxis(EAxis::Z).Z, -1.0, 1.0))) : 90.0;
				Tell(Foot.Size() < 15.0 && Leans < 6.0, FString::Printf(TEXT("plants: %-18s the foot of the pole is %.0f cm from where it will stand, and it leans by %.1f degrees"), *HataUnits::ToText(One.Move).RightChop(5), Foot.Size(), Leans));
			}
		}
	}

	// --- A wall of bamboo: its foot is on the ground from the first frame to the last, and it does not go anywhere but up and down.
	for (const bool bFriend : {false, true})
	{
		const TCHAR* Who = bFriend ? TEXT("ally_toothless") : TEXT("enemy_attendant");
		if (DefOf(Who) == &Player)
		{
			continue;
		}
		FStage Stage(*this);
		Stage.Add(SparringPartner(*DefOf(Who)), hata::Rank::Peasant, bFriend ? hata::Team::Player : hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(Foe, hata::Rank::Peasant, bFriend ? hata::Team::Enemy : hata::Team::Player, {9.0f, 0.0f}, {-1.0f, 0.0f});
		Stage.Advance(20);
		const UHataFighterVisual& Visual = Stage.Visual(0);
		int32 SeenFor = 0;
		double Lowest = 1e9, Highest = -1e9, First = 0.0, Last = 0.0, Tall = 0.0, Wanders = 0.0;
		FVector Stands = FVector::ZeroVector;
		if (!bFriend)
		{
			Stage.World.Submit(Me, AttackOrder("move_attendant_guard"));
		}
		for (int32 T = 0; T < (bFriend ? 90 : 420); ++T)
		{
			if (bFriend)
			{
				Stage.States.Add(Me, TEXT("ally_shield"));
			}
			Stage.Advance();
			if (const UStaticMeshComponent* Wall = Visual.Thing(TEXT("SM_BambooBundle_A")))
			{
				const FBox Box = Wall->GetStaticMesh()->GetBoundingBox();
				const FVector Foot = Wall->GetComponentTransform().TransformPosition(FVector(Box.Min.X, 0.0, Box.GetCenter().Z)), Top = Wall->GetComponentTransform().TransformPosition(FVector(Box.Max.X, 0.0, Box.GetCenter().Z));
				Lowest = FMath::Min(Lowest, Foot.Z);
				Highest = FMath::Max(Highest, Foot.Z);
				First = SeenFor == 0 ? Top.Z : First;
				Last = Top.Z;
				Tall = FMath::Max(Tall, Top.Z);
				Stands = SeenFor == 0 ? Foot : Stands;
				Wanders = FMath::Max(Wanders, FVector::Dist2D(Foot, Stands));
				++SeenFor;
			}
			static const int32 His[] = {8, 10, 13, 18, 60, 326, 331, 335}, Friends[] = {1, 3, 6, 9, 12, 18, 30, 80};
			if (bPictures && (bFriend ? TArrayView<const int32>(Friends) : TArrayView<const int32>(His)).Contains(T))
			{
				const FVector Spot = Stage.Actors[0]->GetActorLocation();
				Shoot({Spot + FVector(330.0, -400.0, 60.0), Spot, 40.0f}, FString::Printf(TEXT("%s %d"), Who, T));
			}
		}
		if (!bPictures)
		{
			Tell(SeenFor > 60 && Lowest > -14.0 && Highest < 14.0 && First < 45.0 && Tall > 100.0 && Wanders < 22.0 && (bFriend || Last < 45.0), FString::Printf(TEXT("bamboo: %-16s seen for %d ticks, its foot at %.0f to %.0f cm over the ground and never further than %.0f cm from where it came up; its top at %.0f cm first, %.0f in the middle and %.0f at last"), Who, SeenFor, Lowest, Highest, Wanders, First, Tall, Last));
		}
	}
	if (bPictures)
	{
		EndSheet(TEXT("keep_things"));
	}
}
