// What becomes of his sword while he talks: that it goes from the hand into the sheath, to the ground and back without a jump and never through himself,
// in the time that the flow of a room counts on, that a blow finds it in his hand, and that what he is given is really in his hand. In the mode "measure" of the workshop; in "fights" a sheet of it, -HataAnimOnly=talks.
#include "HataAnimStage.h"
#include "HataAnimClips.h"
#include "HataAnimKit.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	const TCHAR* const TalkSword = TEXT("SM_Katana_A");
	const TCHAR* const TalkSheath = TEXT("SM_KatanaSaya_A");
	constexpr double TalkTip = 78.0;                         // centimetres from the guard
	constexpr double TalkMoves = 3.0;                        // so far his hand goes at least from where it hangs while he listens, when he speaks
	constexpr double TalkSnap = 4.0;                         // so far guard or point may move in a tick from where the bone that had them would have them

	constexpr double TalkDeep = 1.5;                         // so far the middle of a blade or a sheath may be inside him, in centimetres
	constexpr double TalkFist = 5.0;                         // so near to the middle finger passes what he holds
	const TCHAR* const TalkGift = TEXT("SM_BannerRolled_A");

	// His body without skin and clothes: whatever is in there goes through him. A line between two joints, `Ahead` centimetres before them, and so thick;
	// of the arm that holds the sword only what is so far away from the fist counts. Measured on SK_Sakichi_B with SourceArt/scripts/anim_body.py.
	struct FTalkCore { const TCHAR *Name, *From, *To; double Radius, Ahead = 0.0, Past = -1000.0; };
	const FTalkCore TalkCores[] = {
		{TEXT("head"), TEXT("neck_01"), TEXT("head"), 8.5}, {TEXT("neck"), TEXT("neck_01"), TEXT("head"), 4.5}, {TEXT("shoulders"), TEXT("upperarm_l"), TEXT("upperarm_r"), 7.5},
		{TEXT("chest"), TEXT("spine_03"), TEXT("neck_01"), 10.5, 4.5}, {TEXT("belly"), TEXT("pelvis"), TEXT("spine_03"), 10.5, 3.0}, {TEXT("hips"), TEXT("thigh_l"), TEXT("thigh_r"), 9.0},
		{TEXT("left upper arm"), TEXT("upperarm_l"), TEXT("lowerarm_l"), 4.0}, {TEXT("left forearm"), TEXT("lowerarm_l"), TEXT("hand_l"), 3.2},
		{TEXT("right upper arm"), TEXT("upperarm_r"), TEXT("lowerarm_r"), 4.0, 0.0, 10.0}, {TEXT("right forearm"), TEXT("lowerarm_r"), TEXT("hand_r"), 3.2, 0.0, 30.0},
		{TEXT("left thigh"), TEXT("thigh_l"), TEXT("calf_l"), 6.5}, {TEXT("right thigh"), TEXT("thigh_r"), TEXT("calf_r"), 6.5}, {TEXT("left leg"), TEXT("calf_l"), TEXT("foot_l"), 4.2}, {TEXT("right leg"), TEXT("calf_r"), TEXT("foot_r"), 4.2}};

	enum class ETalkPlace : uint8 { Hand, Belt, Ground, Between };
	const TCHAR* const TalkPlaces[] = {TEXT("in his hand"), TEXT("in the belt"), TEXT("on the ground"), TEXT("somewhere else")};

	ETalkPlace TalkPlace(const UHataFighterVisual& Visual)
	{
		const UStaticMeshComponent *Sword = Visual.Thing(TalkSword), *Sheath = Visual.Thing(TalkSheath);
		if (!Sword || !Sheath)
		{
			return ETalkPlace::Between;
		}
		const FTransform A = Sword->GetComponentTransform(), B = Sheath->GetComponentTransform();
		const bool bInside = FVector::Dist(A.GetLocation(), B.GetLocation()) < 0.5 && FVector::Dist(A.TransformPosition(FVector(TalkTip, 0.0, 0.0)), B.TransformPosition(FVector(TalkTip, 0.0, 0.0))) < 0.5;
		const bool bBelt = Sheath->GetAttachSocketName() == TEXT("pelvis");
		if (Sword->GetAttachSocketName() == TEXT("hand_r") && !bInside && bBelt)
		{
			return ETalkPlace::Hand;
		}
		return !bInside ? ETalkPlace::Between : bBelt && Sword->GetAttachSocketName() == TEXT("pelvis") ? ETalkPlace::Belt : Sword->GetAttachSocketName().IsNone() ? ETalkPlace::Ground : ETalkPlace::Between;
	}

	// How deep one of the things he handles is in him at the moment, and where. The belt is free, where the sheath hangs, and so is the inside of a sheath.
	double TalkInside(const UHataFighterVisual& Visual, const USkeletalMeshComponent& Body, const FTransform& Worn, const TCHAR*& Where)
	{
		const auto Off = [](const FVector& At, const FTransform& Thing, double From, double To) { return FMath::PointDistToSegment(At, Thing.TransformPosition(FVector(From, 0.0, 0.0)), Thing.TransformPosition(FVector(To, 0.0, 0.0))); };
		const FTransform Belt = Worn * Body.GetSocketTransform(TEXT("pelvis"));
		const FVector Left = Body.GetSocketLocation(TEXT("upperarm_l")) - Body.GetSocketLocation(TEXT("upperarm_r"));
		const UStaticMeshComponent* Sheath = Visual.Thing(TalkSheath);
		struct FThing { const TCHAR* Mesh; double Butt, Tip; };
		double Deepest = 0.0;
		for (const FThing& One : {FThing{TalkSword, -19.0, TalkTip}, FThing{TalkSheath, 0.0, TalkTip}, FThing{TalkGift, -45.0, 85.0}})
		{
			const UStaticMeshComponent* Piece = Visual.Thing(One.Mesh);
			for (double Along = One.Butt; Piece && Along <= One.Tip; Along += 2.0)
			{
				const FVector At = Piece->GetComponentTransform().TransformPosition(FVector(Along, 0.0, 0.0));
				if (Off(At, Belt, -8.0, 80.0) < 3.5 || (Sheath && Piece != Sheath && One.Mesh == TalkSword && Off(At, Sheath->GetComponentTransform(), 0.0, 80.0) < 3.5))
				{
					continue;
				}
				for (const FTalkCore& Core : TalkCores)
				{
					FVector A = Body.GetSocketLocation(Core.From), B = Body.GetSocketLocation(Core.To);
					if (&Core == TalkCores)                      // the skull sits above its joint
					{
						A = B = B + (B - A).GetSafeNormal() * 9.0;
					}
					const FVector Ahead = FVector::CrossProduct(B - A, Left).GetSafeNormal() * Core.Ahead;
					const double Inside = Along < Core.Past ? 0.0 : Core.Radius - FMath::PointDistToSegment(At, A + Ahead, B + Ahead);
					if (Inside > Deepest)
					{
						Deepest = Inside;
						Where = Core.Name;
					}
				}
			}
		}
		return Deepest;
	}
}

void AHataAnimReview::Talks(bool bPictures)
{
	struct FStep { const TCHAR* Name; int32 At; TFunction<void(UHataFighterVisual&, FStage&)> Does; int32 Within; ETalkPlace Place; };       // Place: where the sword is `Within` ticks later, and stays until the next step
	struct FScene { const TCHAR* Name; TArray<FStep> Steps; int32 Ticks; int32 WalksFrom = 0, WalksTo = 0; bool bAgain = false, bGift = false; };       // bAgain: he is told on every tick; bGift: he holds it from the last step on
	hata::FighterId Me = 0, Him = 0;
	const auto Rests = [](bool bOn, bool bAtOnce = false) { return [bOn, bAtOnce](UHataFighterVisual& Visual, FStage&) { Visual.Rests(bOn, bAtOnce); }; };
	const auto Kneels = [](bool bOn, bool bAtOnce = false) { return [bOn, bAtOnce](UHataFighterVisual& Visual, FStage&) { Visual.Kneels(bOn, bAtOnce); }; };
	const auto Writes = [](bool bOn) { return [bOn](UHataFighterVisual& Visual, FStage&) { Visual.Writes(bOn); }; };
	const auto Speaks = [](bool bOn) { return [bOn](UHataFighterVisual& Visual, FStage&) { Visual.Speak(bOn); }; };
	const auto Holds = [](UHataFighterVisual& Visual, FStage&) { Visual.Holds(TalkGift); };
	const auto Weaker = [&](UHataFighterVisual&, FStage& Stage) { Stage.World.FindMutable(Me)->health *= 0.6f; };       // as when a run goes on, and he is given the health that he had
	const auto Struck = [&](UHataFighterVisual&, FStage& Stage) { Stage.World.Inflict(Him, Me, 1.0f, 1.0f, "test", 16); };
	const auto Strikes = [&](UHataFighterVisual&, FStage& Stage) { Stage.World.Submit(Me, AttackOrder(Stage.Get(Me).def.moves[0].id)); };
	const FScene Scenes[] = {
		{TEXT("a talk"), {{TEXT("he stands"), 0, nullptr, 0, ETalkPlace::Hand}, {TEXT("Rests(true)"), 4, Rests(true), 40, ETalkPlace::Belt}, {TEXT("speaks"), 80, Speaks(true), 0, ETalkPlace::Belt},
			{TEXT("Rests(false)"), 160, Rests(false), 20, ETalkPlace::Hand}}, 200},
		{TEXT("beside somebody"), {{TEXT("Rests(true)"), 4, Rests(true), 40, ETalkPlace::Belt}, {TEXT("Kneels(true)"), 60, Kneels(true), 110, ETalkPlace::Ground}, {TEXT("Writes(true)"), 200, Writes(true), 0, ETalkPlace::Ground},
			{TEXT("Writes(false)"), 420, Writes(false), 0, ETalkPlace::Ground}, {TEXT("Kneels(false)"), 520, Kneels(false), 108, ETalkPlace::Belt}, {TEXT("Rests(false)"), 700, Rests(false), 20, ETalkPlace::Hand}}, 760},
		{TEXT("kneels at once"), {{TEXT("Kneels(true)"), 4, Kneels(true), 150, ETalkPlace::Ground}, {TEXT("Kneels(false)"), 200, Kneels(false), 150, ETalkPlace::Hand}}, 400},
		{TEXT("under black"), {{TEXT("Kneels, at once"), 4, Kneels(true, true), 1, ETalkPlace::Ground}, {TEXT("off, at once"), 40, Kneels(false, true), 1, ETalkPlace::Hand}, {TEXT("Rests, at once"), 60, Rests(true, true), 1, ETalkPlace::Belt}}, 100},
		{TEXT("struck"), {{TEXT("Rests(true)"), 4, Rests(true), 40, ETalkPlace::Belt}, {TEXT("a blow"), 70, Struck, 1, ETalkPlace::Hand}}, 160},
		{TEXT("strikes"), {{TEXT("Kneels, at once"), 4, Kneels(true, true), 1, ETalkPlace::Ground}, {TEXT("his own blow"), 70, Strikes, 1, ETalkPlace::Hand}}, 160},
		{TEXT("walks on"), {{TEXT("Rests(true)"), 4, Rests(true), 40, ETalkPlace::Belt}, {TEXT("Rests(false)"), 120, Rests(false), 20, ETalkPlace::Hand}}, 180, 60, 180},
		{TEXT("walks all the while"), {{TEXT("Rests(true)"), 80, Rests(true), 40, ETalkPlace::Belt}, {TEXT("Rests(false)"), 160, Rests(false), 20, ETalkPlace::Hand}}, 220, 60, 220},
		{TEXT("stops on the way"), {{TEXT("Rests(true)"), 80, Rests(true), 40, ETalkPlace::Belt}, {TEXT("Rests(false)"), 160, Rests(false), 20, ETalkPlace::Hand}}, 220, 60, 100},
		{TEXT("sets out on the way"), {{TEXT("Rests(true)"), 80, Rests(true), 40, ETalkPlace::Belt}, {TEXT("Rests(false)"), 160, Rests(false), 20, ETalkPlace::Hand}}, 220, 100, 163},
		{TEXT("told every tick"), {{TEXT("Rests, at once and again"), 4, Rests(true, true), 1, ETalkPlace::Belt}, {TEXT("speaks"), 60, Speaks(true), 0, ETalkPlace::Belt}, {TEXT("listens"), 160, Speaks(false), 0, ETalkPlace::Belt}}, 240, 0, 0, true},
		{TEXT("thinks better of it"), {{TEXT("Rests(true)"), 4, Rests(true), 60, ETalkPlace::Between}, {TEXT("Rests(false)"), 12, Rests(false), 1, ETalkPlace::Hand}}, 60},
		{TEXT("goes on hurt"), {{TEXT("Rests, at once"), 0, Rests(true, true), 1, ETalkPlace::Belt}, {TEXT("less health, no blow"), 2, Weaker, 0, ETalkPlace::Belt}}, 60},
		{TEXT("up from beside her"), {{TEXT("Rests, at once"), 0, Rests(true, true), 1, ETalkPlace::Belt}, {TEXT("Kneels, at once"), 4, Kneels(true, true), 1, ETalkPlace::Ground}, {TEXT("on his feet, at once"), 40, Kneels(false, true), 1, ETalkPlace::Belt}}, 80},
		{TEXT("a gift"), {{TEXT("Rests(true)"), 4, Rests(true), 40, ETalkPlace::Belt}, {TEXT("Holds, at once"), 60, Holds, 1, ETalkPlace::Belt}, {TEXT("speaks"), 120, Speaks(true), 0, ETalkPlace::Belt}}, 260, 0, 0, false, true},
		{TEXT("struck with a gift"), {{TEXT("Holds, at once"), 4, Holds, 1, ETalkPlace::Belt}, {TEXT("a blow"), 40, Struck, 1, ETalkPlace::Hand}}, 100}};
	if (bPictures)
	{
		BeginSheet(8, FIntPoint(300, 340));
	}
	for (const FScene& Scene : Scenes)
	{
		FStage Stage(*this);
		Me = Stage.Add(SparringPartner(hata::ApplyKit(Player, *hata::KitFor(Kits, hata::Rank::Samurai))), hata::Rank::Samurai, hata::Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f});
		Him = Stage.Add(SparringPartner(Player), hata::Rank::Peasant, hata::Team::Enemy, {9.0f, 6.0f}, {-1.0f, 0.0f});
		Stage.Advance(20);
		UHataFighterVisual& Visual = Stage.Visual(0);
		const FStep* Now = nullptr;
		FTransform Seat[2];                                  // of the sword and its sheath on the bones that had them a tick ago
		FName Had[2];
		double Snap[2] = {0.0, 0.0}, Jerk = 0.0, Moves = 0.0, Deep = 0.0, Fist = 0.0;
		const FTransform Worn = Visual.Thing(TalkSheath) ? Visual.Thing(TalkSheath)->GetRelativeTransform() : FTransform::Identity;
		FString Through;
		FVector Hand = FVector::ZeroVector, Hung = FVector::ZeroVector;
		FString Wrong;
		int32 Next = 0;
		for (int32 T = 0; T < Scene.Ticks; ++T)
		{
			if (Scene.Steps.IsValidIndex(Next) && Scene.Steps[Next].At == T)
			{
				Now = &Scene.Steps[Next++];
				if (Now->Does)
				{
					Now->Does(Visual, Stage);
				}
			}
			if (T >= Scene.WalksFrom && T < Scene.WalksTo)
			{
				Stage.World.Submit(Me, PlainOrder(hata::CommandKind::Move));
			}
			if (Scene.bAgain && Now)
			{
				Visual.Rests(true, true);
			}
			Stage.Advance();
			const FVector Wrist = Visual.Body->GetSocketTransform(TEXT("hand_r")).GetRelativeTransform(Visual.Body->GetSocketTransform(TEXT("pelvis"))).GetLocation();
			const bool bCut = Now && T == Now->At + 1 && FString(Now->Name).Contains(TEXT("at once"));        // the picture after a cut shows him as he stays
			Jerk = bCut || (Scene.bAgain && Now && T > Scene.Steps[0].At + 1) ? FMath::Max(Jerk, FVector::Dist(Wrist, Hand)) : Jerk;
			Hung = T == 20 ? Wrist : Hung;
			Moves = Scene.bAgain && T > 20 ? FMath::Max(Moves, FVector::Dist(Wrist, Hung)) : Moves;
			Hand = Wrist;
			const ETalkPlace Place = TalkPlace(Visual);
			if (Now && Now->Place != ETalkPlace::Between && T - Now->At >= Now->Within && Place != Now->Place && Wrong.IsEmpty())
			{
				Wrong = FString::Printf(TEXT("%s: %d ticks later the sword is %s and not %s"), Now->Name, T - Now->At, TalkPlaces[static_cast<int32>(Place)], TalkPlaces[static_cast<int32>(Now->Place)]);
			}
			if (Stage.Get(Me).phase == hata::Phase::Idle)
			{
				const TCHAR* Where = TEXT("");
				if (const double Inside = TalkInside(Visual, *Visual.Body, Worn, Where); Inside > Deep)
				{
					Deep = Inside;
					Through = FString::Printf(TEXT("%s +%d: through his %s"), Now ? Now->Name : TEXT("before"), Now ? T - Now->At : T, Where);
				}
			}
			if (Scene.bGift && Next > 1)
			{
				const UStaticMeshComponent* Gift = Visual.Thing(TalkGift);
				const FTransform Pole = Gift ? Gift->GetComponentTransform() : FTransform::Identity;
				Fist = Gift ? FMath::Max(Fist, FMath::PointDistToSegment(Visual.Body->GetSocketLocation(TEXT("middle_02_r")), Pole.TransformPosition(FVector(-40.0, 0.0, 0.0)), Pole.TransformPosition(FVector(8.0, 0.0, 0.0)))) : 1000.0;
			}
			// What the bone that had it would have made of it, against where it is now: neither when it changes bones nor after that may it jump.
			for (const int32 Which : {0, 1})
			{
				const UStaticMeshComponent* Piece = Visual.Thing(Which == 0 ? TalkSword : TalkSheath);
				if (Piece && T > 0 && Stage.Get(Me).phase == hata::Phase::Idle && !FString(Now ? Now->Name : TEXT("")).Contains(TEXT("at once")))
				{
					const FTransform Would = Seat[Which] * Visual.Body->GetSocketTransform(Had[Which]), Is = Piece->GetComponentTransform();
					for (const double Along : {0.0, TalkTip})
					{
						Snap[Which] = FMath::Max(Snap[Which], FVector::Dist(Would.TransformPosition(FVector(Along, 0.0, 0.0)), Is.TransformPosition(FVector(Along, 0.0, 0.0))));
					}
				}
				Had[Which] = Piece ? Piece->GetAttachSocketName() : NAME_None;
				Seat[Which] = Piece ? Piece->GetRelativeTransform() : FTransform::Identity;
			}
			const int32 Since = Now ? T - Now->At : 1;
			const bool bWalks = Scene.WalksTo == Scene.Ticks && Scene.WalksFrom < 80 && Scene.Steps[0].At == 80;
			if (bPictures && (&Scene == &Scenes[0] || &Scene == &Scenes[1] || Scene.bGift || bWalks) && ((Since % 60 == 0 && !bWalks) || (&Scene != &Scenes[1] && Now && Since <= 40 && Since % 8 == 0)))
			{
				const FVector At = Stage.Actors[0]->GetActorLocation() - FVector(0.0, 0.0, 15.0);
				Shoot({At + FVector(300.0, 170.0, 45.0), At, 32.0f}, FString::Printf(TEXT("%s +%d"), Now ? Now->Name : TEXT(""), Since));
			}
		}
		const bool bSnaps = FMath::Max3(Snap[0], Snap[1], Jerk) > TalkSnap;
		if (Scene.bAgain && Moves < TalkMoves)               // a new beginning on every tick holds him in the pose that he had before it
		{
			Wrong = FString::Printf(TEXT("his hand moves %.1f cm while he speaks: he is frozen"), Moves);
		}
		if (Fist > TalkFist)
		{
			Wrong = FString::Printf(TEXT("what he was given is %.0f cm from his hand"), Fist);
		}
		Problems += (Wrong.IsEmpty() ? 0 : 1) + (bSnaps ? 1 : 0) + (Deep > TalkDeep ? 1 : 0);
		Say(FString::Printf(TEXT("talk %-20s the sword jumps %.1f cm at most, the sheath %.1f, the hand %.1f%s%s  %s%s"), Scene.Name, Snap[0], Snap[1], Jerk, bSnaps ? TEXT(" TOO FAR") : TEXT(""),
			Scene.bGift ? *FString::Printf(TEXT(", the gift is %.1f from his finger"), Fist) : TEXT(""), Deep > 0.0 ? *FString::Printf(TEXT("%s%s, %.1f cm  "), Deep > TalkDeep ? TEXT("WRONG ") : TEXT(""), *Through, Deep) : TEXT(""),
			Wrong.IsEmpty() ? TEXT("") : *(TEXT("WRONG ") + Wrong)));
	}
	if (bPictures)
	{
		EndSheet(TEXT("talks"));
	}
}
