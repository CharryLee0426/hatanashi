// The last chapter in the workshop: that whoever lies there breathes until he is dead and gets up out of the pose in which he fell, that the lord of the castle has one thing less with every
// part and never two swords or none, that the spear stays where he has laid it, that he is seen as he is kept for as long as he is kept, and that his guard is up when the rules say so. In the
// mode "measure"; in "fights" the sheets of it, -HataAnimOnly=keep.
#include "HataAnimStage.h"
#include "HataAnimBody.h"
#include "HataAnimClips.h"
#include "HataAnimKit.h"
#include "HataBodies.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace
{
	const TCHAR* const KeepSword = TEXT("SM_Katana_A");
	const TCHAR* const KeepSpear = TEXT("SM_GenkeiSpear_A");
	const TCHAR* const KeepBamboo = TEXT("SM_BambooBundle_A");
	constexpr double KeepGuardAhead = 25.0;          // centimetres that some of the blade is before his chest while the rules hold his guard up

	bool KeepInHand(const UStaticMeshComponent* Thing) { return Thing && Thing->GetAttachSocketName().ToString().StartsWith(TEXT("hand_")); }
}

void AHataAnimReview::Keep(bool bPictures)
{
	const hata::FighterId Me = 0, Him = 1;
	const hata::FighterDef Foe = SparringPartner(Player);
	const auto Tell = [this](bool bGood, const FString& Line)
	{
		Problems += bGood ? 0 : 1;
		Say(TEXT("keep ") + Line + (bGood ? TEXT("") : TEXT("  WRONG")));
	};

	// --- Men who lie. One who is called, one who is not, one who falls on his back, and one of the mound, who is asked nothing.
	struct FLies { const TCHAR* Id; bool bBehind, bCalled; };
	const FLies Lie[] = {{TEXT("enemy_ashigaru_swarmer"), true, true}, {TEXT("enemy_ashigaru_swarmer"), false, true}, {TEXT("enemy_spear_wall"), true, true}, {TEXT("enemy_archer"), true, true}, {TEXT("enemy_archer"), false, true},
		{TEXT("enemy_musketeer"), true, true}, {TEXT("enemy_bomber"), true, true}, {TEXT("enemy_shield_bearer"), true, true}, {TEXT("enemy_grappler"), true, true}, {TEXT("enemy_ambusher"), true, true},
		{TEXT("enemy_drummer"), true, true}, {TEXT("enemy_attendant"), true, true}, {TEXT("enemy_attendant"), false, true}, {TEXT("enemy_ashigaru_swarmer"), true, false}};
	if (bPictures)
	{
		BeginSheet(8, FIntPoint(330, 250));
	}
	for (const FLies& One : Lie)
	{
		if (DefOf(One.Id) == &Player)
		{
			continue;
		}
		FStage Stage(*this);
		hata::FighterDef Def = *DefOf(One.Id);
		Def.downTicks = 0;
		Stage.Add(Def, hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(Foe, hata::Rank::Peasant, hata::Team::Player, {One.bBehind ? -2.0f : 2.0f, 0.0f}, {One.bBehind ? 1.0f : -1.0f, 0.0f});
		Stage.Visual(0).StageWorld = &Stage.World;
		Stage.Advance(12);
		Stage.World.FindMutable(Me)->lies = 300;                     // as long as somebody stands there who can call him
		Stage.Visual(0).StruckBy(Stage.Actors[1]->GetActorLocation());
		Stage.World.Inflict(Him, Me, 1000000.0f, 0.0f, "test");
		double Low = 1e9, High = -1e9, DeadLow = 1e9, DeadHigh = -1e9, Jump = 0.0, Head = 0.0, Stands = Stage.Visual(0).Body->GetSocketLocation(TEXT("head")).Z;
		int32 Fell = 0, Stood = 0;
		FVector Was = FVector::ZeroVector;
		const UHataFighterVisual& Visual = Stage.Visual(0);
		const int32 CalledAt = 230, Ends = One.bCalled ? CalledAt + 90 : 430;
		for (int32 T = 0; T < Ends; ++T)
		{
			if (T == CalledAt && One.bCalled)
			{
				Stage.World.Answer(Me, 0.4f);
			}
			if (T == CalledAt && !One.bCalled)
			{
				hata::Fighter& Dies = *Stage.World.FindMutable(Me);
				Dies.lies = 0;                                           // nobody can call him any more
				Dies.phase = hata::Phase::Dead;
				Dies.phaseTick = 0;
			}
			Stage.States.Add(Me, FString());
			Stage.Advance();
			const FVector Chest = Visual.Body->GetSocketLocation(TEXT("spine_02")), Hips = Visual.Body->GetSocketLocation(TEXT("pelvis"));
			if (T > 120 && T < CalledAt)
			{
				Low = FMath::Min(Low, Chest.Z);
				High = FMath::Max(High, Chest.Z);
				Fell += Visual.Shown.Clip && FString(Visual.Shown.Clip->Name).Contains(One.bBehind ? TEXT("death_front") : TEXT("death_back")) ? 0 : 1;
			}
			if (T > CalledAt + 60 && !One.bCalled)
			{
				DeadLow = FMath::Min(DeadLow, Chest.Z);
				DeadHigh = FMath::Max(DeadHigh, Chest.Z);
			}
			if (T >= CalledAt - 1)
			{
				Jump = T >= CalledAt ? FMath::Max(Jump, FVector::Dist(Hips, Was)) : Jump;
				Was = Hips;
			}
			Stood = One.bCalled && Stood == 0 && T > CalledAt && Stage.Get(Me).phase != hata::Phase::Down ? T - CalledAt : Stood;
			Head = Visual.Body->GetSocketLocation(TEXT("head")).Z;
			static const int32 At[] = {200, CalledAt + 2, CalledAt + 8, CalledAt + 14, CalledAt + 22, CalledAt + 30, CalledAt + 40, CalledAt + 60};
			if (bPictures && TArrayView<const int32>(At).Contains(T))
			{
				Shoot({FVector(380.0, -300.0, 190.0), FVector(0.0, 0.0, 60.0), 42.0f}, FString::Printf(TEXT("%s%s %d"), One.Id, One.bBehind ? TEXT("") : TEXT(", on his back"), T - CalledAt));
			}
		}
		if (!bPictures)
		{
			const double Breath = High - Low, Dead = One.bCalled ? 0.0 : DeadHigh - DeadLow;
			const bool bGood = Fell == 0 && Breath > 0.8 && Breath < 3.0 && Jump < 14.0 && (One.bCalled ? Stood > 0 && Head > Stands - 15.0 : Dead < 0.05 && Jump < 2.0);
			Tell(bGood, FString::Printf(TEXT("lies: %-24s %-12s his ribs go up and down by %.1f cm%s, hips %.1f cm in a tick at most, %s"), One.Id, One.bBehind ? TEXT("on his face") : TEXT("on his back"), Breath,
				One.bCalled ? TEXT("") : *FString::Printf(TEXT(", and by %.2f when he is dead"), Dead), Jump, One.bCalled ? *FString::Printf(TEXT("stands after %d ticks, head at %.0f cm of %.0f"), Stood, Head, Stands) : TEXT("nobody calls him")));
		}
	}
	if (bPictures)
	{
		EndSheet(TEXT("keep_lies"));
	}

	const hata::FighterDef* Lord = DefOf(TEXT("boss_genkei"));
	if (Lord == &Player)
	{
		return;
	}

	// --- He lays the spear down, draws, and at last there is nothing but the sword.
	{
		FStage Stage(*this);
		hata::FighterDef Def = SparringPartner(*Lord);
		Def.id = "boss_genkei_keep";
		Stage.Add(Def, hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(Foe, hata::Rank::Peasant, hata::Team::Player, {5.0f, 0.0f}, {-1.0f, 0.0f});
		Stage.Visual(0).StageWorld = &Stage.World;
		Stage.Advance(20);
		const UHataFighterVisual& Visual = Stage.Visual(0);
		const bool bSpearFirst = KeepInHand(Visual.Thing(KeepSpear)) && !KeepInHand(Visual.Thing(KeepSword)) && Visual.Thing(KeepSword);
		int32 None = 0, Both = 0;
		FVector Was[2] = {FVector::ZeroVector, FVector::ZeroVector}, Lay = FVector::ZeroVector;
		double Jump = 0.0;
		if (bPictures)
		{
			BeginSheet(8, FIntPoint(330, 400));
		}
		const auto Look = [&](const TCHAR* Name, int32 T)
		{
			const FVector Spot = Stage.Actors[0]->GetActorLocation() + FVector(0.0, 0.0, 0.0);
			Shoot({Spot + FVector(420.0, -330.0, 70.0), Spot, 40.0f}, FString::Printf(TEXT("%s %d"), Name, T));
		};
		for (int32 T = 0; T < 150; ++T)
		{
			Stage.States.Add(Me, T < 44 ? FString(TEXT("genkei_draw")) : FString());
			if (T >= 90)
			{
				Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Move, {-1.0f, 0.0f}));
			}
			Stage.Advance();
			const UStaticMeshComponent* Sword = Visual.Thing(KeepSword);
			None += Sword ? 0 : 1;
			Both += T > 24 && T < 44 && !Sword ? 1 : 0;
			for (int32 End = 0; End < 2 && Sword; ++End)
			{
				const FVector Now = Sword->GetComponentTransform().TransformPosition(FVector(End ? 78.0 : 0.0, 0.0, 0.0)) - Stage.Actors[0]->GetActorLocation();
				Jump = T > 0 && T < 88 ? FMath::Max(Jump, FVector::Dist(Now, Was[End])) : Jump;
				Was[End] = Now;
			}
			static const int32 At[] = {1, 6, 11, 17, 25, 33, 43, 60};
			if (bPictures && TArrayView<const int32>(At).Contains(T))
			{
				Look(TEXT("draws"), T);
			}
		}
		const UStaticMeshComponent* Lies = nullptr;
		TInlineComponentArray<UStaticMeshComponent*> All(Stage.Actors[0]);
		for (const UStaticMeshComponent* Thing : All)
		{
			Lies = Thing->GetStaticMesh() && Thing->GetStaticMesh()->GetName() == KeepSpear && Thing->IsVisible() ? Thing : Lies;
		}
		Lay = Lies ? Lies->GetComponentLocation() : FVector(0.0, 0.0, 1000.0);
		const bool bFar = Lies && FVector::Dist2D(Lay, Stage.Actors[0]->GetActorLocation()) > 100.0;
		if (!bPictures)
		{
			Tell(bSpearFirst && None == 0 && Visual.Style == TEXT("genkeisword") && Lies && !Lies->GetAttachParent() && bFar && Lay.Z < 14.0 && KeepInHand(Visual.Thing(KeepSword)) && Jump < 60.0,
				FString::Printf(TEXT("draws: the spear %s, then the sword, unseen on %d ticks, its ends go %.0f cm in a tick at most; the spear lies there at %.0f cm and he has gone %.0f cm away from it; he is %s"), bSpearFirst ? TEXT("in his hands") : TEXT("is not in his hands"), None, Jump, Lay.Z,
					FVector::Dist2D(Lay, Stage.Actors[0]->GetActorLocation()), *Visual.Style));
		}
		// The last part: the body changes, and the sword does not go anywhere.
		const FString Before = Visual.Body->GetSkeletalMeshAsset()->GetName();
		FVector Hips = Visual.Body->GetSocketLocation(TEXT("pelvis"));
		double Step = 0.0;
		for (int32 T = 0; T < 60; ++T)
		{
			Stage.States.Add(Me, TEXT("genkei_alone"));
			Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Guard));
			if (bPictures && T == 0)
			{
				Look(TEXT("before"), T);
			}
			Stage.Advance();
			const FVector Now = Visual.Body->GetSocketLocation(TEXT("pelvis"));
			Step = T < 3 ? FMath::Max(Step, FVector::Dist(Now, Hips)) : Step;
			Hips = Now;
			if (bPictures && (T == 0 || T == 6 || T == 30))
			{
				Look(TEXT("alone"), T);
			}
		}
		Lies = nullptr;
		TInlineComponentArray<UStaticMeshComponent*> Still(Stage.Actors[0]);
		for (const UStaticMeshComponent* Thing : Still)
		{
			Lies = Thing->GetStaticMesh() && Thing->GetStaticMesh()->GetName() == KeepSpear && Thing->IsVisible() ? Thing : Lies;
		}
		const FString After = Visual.Body->GetSkeletalMeshAsset()->GetName();
		if (!bPictures)
		{
			Tell(After == TEXT("SK_genkei_last") && After != Before && KeepInHand(Visual.Thing(KeepSword)) && Lies && FVector::Dist(Lies->GetComponentLocation(), Lay) < 0.1 && Step < 12.0,
				FString::Printf(TEXT("alone: %s has become %s, his hips go %.1f cm in a tick at most, and the spear %s"), *Before, *After, Step, Lies ? TEXT("still lies there") : TEXT("is gone")));
		}
		else
		{
			EndSheet(TEXT("keep_draws"));
		}
	}

	// --- He is kept where he stands, by the rules and for as long as they say.
	struct FKept { const TCHAR* Body; const TCHAR* State; int32 Ticks; };
	const FKept Kept[] = {{TEXT("boss_genkei_keep"), TEXT("genkei_open"), 90}, {TEXT("boss_genkei_sword"), TEXT("genkei_pole"), 90}, {TEXT("boss_genkei_sword"), TEXT("genkei_beaten"), 120},
		{TEXT("boss_genkei_sword"), TEXT("genkei_beaten"), 54}, {TEXT("boss_genkei_last"), TEXT("genkei_answered"), 150}};
	if (bPictures)
	{
		BeginSheet(8, FIntPoint(330, 330));
	}
	for (const FKept& One : Kept)
	{
		FStage Stage(*this);
		hata::FighterDef Def = SparringPartner(*Lord);
		Def.id = HataUnits::ToStd(One.Body);
		Stage.Add(Def, hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(Foe, hata::Rank::Peasant, hata::Team::Player, {2.0f, 0.0f}, {-1.0f, 0.0f});
		Stage.Advance(20);
		Stage.World.Inflict(hata::kNoFighter, Me, 0.0f, 0.0f, HataUnits::ToStd(One.State), One.Ticks);
		Stage.States.Add(Me, One.State);
		const UHataFighterVisual& Visual = Stage.Visual(0);
		int32 Other = 0, Kept_ = 0;
		float Last = 0.0f, Jumps = 0.0f, Ended = 0.0f;
		for (int32 T = 0; T < One.Ticks + 20; ++T)
		{
			Stage.Advance();
			const bool bKept = Stage.Get(Me).phase == hata::Phase::Stagger;
			if (bKept)
			{
				const FHataAnimClip* Clip = Visual.Shown.Clip;
				Other += Clip && FString(Clip->Name).StartsWith(TEXT("genkei_")) ? 0 : 1;
				const bool bRound = Clip && Clip->LoopTo > Clip->LoopFrom && FMath::IsNearlyEqual(FMath::Abs(Visual.Shown.Frame - Last), Clip->LoopTo - Clip->LoopFrom, 3.0f);       // the same pose at both ends
				Jumps = T > 0 && !bRound ? FMath::Max(Jumps, FMath::Abs(Visual.Shown.Frame - Last)) : Jumps;
				Last = Visual.Shown.Frame;
				Ended = Clip ? Clip->Frames - Last : 1000.0f;
				++Kept_;
			}
			else
			{
				Stage.States.Reset();
			}
			if (bPictures && (T + 1) % ((One.Ticks + 16) / 8) == 0)
			{
				const FVector Spot = Stage.Actors[0]->GetActorLocation();
				Shoot({Spot + FVector(400.0, -260.0, 80.0), Spot, 38.0f}, FString::Printf(TEXT("%s %d"), One.State, T));
			}
		}
		if (!bPictures)
		{
			Tell(Other == 0 && Kept_ >= One.Ticks - 2 && Jumps < 3.2f && Ended < 3.5f, FString::Printf(TEXT("kept: %-16s for %d ticks (%d told), something else on %d of them; the clip goes %.1f frames in a tick at most and is %.1f short of its end"), One.State, Kept_, One.Ticks, Other, Jumps, Ended));
		}
	}
	if (bPictures)
	{
		EndSheet(TEXT("keep_kept"));
	}

	// --- Four questions: a blade before him when nobody has answered, and none when somebody has.
	if (bPictures)
	{
		BeginSheet(8, FIntPoint(330, 330));
	}
	for (const char* Move : {"move_genkei_five_cut", "move_genkei_five_fall", "move_genkei_five_sweep", "move_genkei_five_seize"})
	{
		for (const bool bOpen : {false, true})
		{
			FStage Stage(*this);
			hata::FighterDef Def = SparringPartner(*Lord);
			Def.id = "boss_genkei_last";
			for (hata::MoveDef& One : Def.moves) { One.keepsGuard = true; }
			Stage.Add(Def, hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
			Stage.Add(Foe, hata::Rank::Peasant, hata::Team::Player, {9.0f, 0.0f}, {-1.0f, 0.0f});
			Stage.Advance(12);
			Stage.World.Submit(Me, AttackOrder(Move));
			const UHataFighterVisual& Visual = Stage.Visual(0);
			int32 Before = 0, Read = 0, Shot = 0;
			for (int32 T = 0; T < 60; ++T)
			{
				Stage.Advance();
				hata::Fighter& Now = *Stage.World.FindMutable(Me);
				if (Now.phase == hata::Phase::Recovery)
				{
					Now.action.open = bOpen;
				}
				const float Share = Now.phase == hata::Phase::Recovery ? static_cast<float>(Now.phaseTick) / FMath::Max(Now.def.moves[Now.moveIndex].recovery, 1) : -1.0f;
				if (Share >= 0.65f)
				{
					FVector Grip, Tip;
					const UStaticMeshComponent* Sword = Visual.Thing(KeepSword);
					const FVector Chest = Visual.Trunk(), Ahead = FRotator(0.0, Visual.Yaw, 0.0).Vector();
					bool bShields = false;
					for (double Along = 0.0; Sword && Along <= 70.0; Along += 5.0)
					{
						const FVector Way = Sword->GetComponentTransform().TransformPosition(FVector(Along, 0.0, 0.0)) - Chest;
						bShields |= (Way | Ahead) > KeepGuardAhead && FMath::Abs(Way | FVector(-Ahead.Y, Ahead.X, 0.0)) < 14.0 && FMath::Abs(Way.Z) < 45.0;
					}
					Before += bShields ? 1 : 0;
					++Read;
				}
				static const int32 At[] = {2, 12, 38, 42, 47, 51, 55, 58};
				if (bPictures && TArrayView<const int32>(At).Contains(T) && Shot++ < 8)
				{
					const FVector Spot = Stage.Actors[0]->GetActorLocation();
					Shoot({Spot + FVector(420.0, -120.0, 70.0), Spot, 38.0f}, FString::Printf(TEXT("%s%s %d"), *HataUnits::ToText(Move).RightChop(12), bOpen ? TEXT(", answered") : TEXT(""), T));
				}
			}
			if (!bPictures)
			{
				Tell(Read > 0 && (bOpen ? Before == 0 : Before == Read), FString::Printf(TEXT("asks: %-24s %-12s the blade is before him on %d of the last %d ticks"), *HataUnits::ToText(Move), bOpen ? TEXT("answered") : TEXT("not answered"), Before, Read));
			}
		}
	}
	if (bPictures)
	{
		EndSheet(TEXT("keep_asks"));
	}

	// --- Friends: a man with a spear who has been told to stand before somebody has bamboo before him, and stands or shuffles.
	if (bPictures)
	{
		BeginSheet(8, FIntPoint(330, 330));
	}
	for (const TCHAR* State : {TEXT("ally_shield"), TEXT("ally_holds"), TEXT("ally_comes"), TEXT("ally_goes")})
	{
		FStage Stage(*this);
		Stage.Add(SparringPartner(*DefOf(TEXT("ally_toothless"))), hata::Rank::Peasant, hata::Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Add(Foe, hata::Rank::Peasant, hata::Team::Enemy, {2.0f, 0.0f}, {-1.0f, 0.0f});
		Stage.Advance(12);
		const bool bStands = State[5] == TEXT('s') || State[5] == TEXT('h');
		int32 Right = 0;                             // the bamboo comes up when his hand is down
		for (int32 T = 0; T < 96; ++T)
		{
			Stage.States.Add(Me, State);
			Stage.World.Submit(Me, bStands && T % 2 == 0 ? PlainOrder(hata::CommandKind::Guard) : PlainOrder(hata::CommandKind::Move, {bStands && T < 48 ? 0.0f : State[5] == TEXT('g') ? -1.0f : 1.0f, 0.0f}));
			Stage.Advance();
			const bool bBamboo = Stage.Visual(0).Thing(KeepBamboo) != nullptr, bSpear = Stage.Visual(0).Thing(TEXT("SM_AshigaruSpear_A")) != nullptr;
			Right += bBamboo == (State[5] == TEXT('s')) && bSpear == (State[5] != TEXT('s')) ? 1 : 0;
			if (bPictures && T % 12 == 11)
			{
				const FVector Spot = Stage.Actors[0]->GetActorLocation();
				Shoot({Spot + FVector(260.0, -340.0, 80.0), Spot, 38.0f}, FString::Printf(TEXT("%s %d"), State, T));
			}
		}
		if (!bPictures)
		{
			Tell(Right >= (State[5] == TEXT('s') ? 86 : 94), FString::Printf(TEXT("friend: %-12s has in his hands what he should on %d of 96 ticks"), State, Right));
		}
	}
	if (bPictures)
	{
		EndSheet(TEXT("keep_friends"));
	}
}
