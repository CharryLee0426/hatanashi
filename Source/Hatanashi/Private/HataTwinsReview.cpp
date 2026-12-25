// The scenes of the animation workshop that are about the twins: the two of them together, first as this file tells them to and then by themselves.
#include "HataAnimStage.h"
#include "HataAnimClips.h"
#include "HataAnimKit.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// The twins as the player sees them, with the places and the beat that their brain gives them: whose blow is next, on whom the light is, and whether
// the two ever go through each other. From his camera and from twelve metres.
void AHataAnimReview::Duet()
{
	if (!Wanted(TEXT("duet")) || DefOf(TEXT("boss_saku")) == &Player)
	{
		return;
	}
	struct FBeat { int32 Tick; int32 Man; const TCHAR* State; const char* Move; };       // from this tick on he shows the state, and he begins the move
	struct FScene { const TCHAR* Name; TArray<FBeat> Beats; int32 First, Every; double Apart, Off[2]; };
	const FScene Scenes[] = {
		{TEXT("one after the other"), {{0, 0, TEXT("twin_rest"), nullptr}, {0, 1, TEXT("twin_rest"), nullptr}, {20, 0, TEXT("twin_lead"), "move_twin_cut"}, {52, 0, TEXT("twin_rest"), nullptr}, {65, 1, TEXT("twin_lead"), "move_twin_cut"},
			{97, 1, TEXT("twin_rest"), nullptr}, {110, 0, TEXT("twin_lead"), "move_twin_cut"}, {142, 0, TEXT("twin_rest"), nullptr}}, 30, 12, 80.0, {1.55, 2.1}},
		{TEXT("the sign long before"), {{0, 0, TEXT("saku_empty"), nullptr}, {0, 1, TEXT("twin_rest"), nullptr}, {20, 0, TEXT("twin_lead"), nullptr}, {55, 0, TEXT("twin_lead"), "move_twin_cut"}, {88, 0, TEXT("saku_empty"), nullptr}}, 24, 8, 80.0, {1.55, 2.1}},
		{TEXT("the other hand"), {{0, 0, TEXT("twin_rest"), nullptr}, {0, 1, TEXT("twin_rest"), nullptr}, {20, 1, TEXT("twin_lead"), "move_twin_cut_2"}, {40, 1, TEXT("twin_rest"), nullptr}}, 24, 5, 80.0, {2.1, 1.55}},
		{TEXT("both at once"), {{0, 0, TEXT("twin_rest"), nullptr}, {0, 1, TEXT("twin_rest"), nullptr}, {20, 0, TEXT("twin_both"), "move_twin_cross"}, {21, 1, TEXT("twin_both"), nullptr}, {79, 1, TEXT("twin_rest"), nullptr}, {79, 0, TEXT("twin_rest"), nullptr}}, 30, 8, 72.0, {1.7, 1.9}},
		{TEXT("along the water"), {{0, 0, TEXT("twin_rest"), nullptr}, {0, 1, TEXT("twin_rest"), nullptr}, {20, 1, TEXT("twin_low"), "move_twin_water"}, {57, 1, TEXT("twin_rest"), nullptr}}, 30, 7, 90.0, {2.6, 3.0}},
		{TEXT("she comes running"), {{0, 0, TEXT("twin_rest"), nullptr}, {0, 1, TEXT("twin_rest"), nullptr}, {20, 1, TEXT("twin_bell"), "move_twin_fill"}, {52, 1, TEXT("twin_rest"), nullptr}}, 30, 5, 100.0, {1.55, 3.0}},
		{TEXT("an open hand"), {{0, 0, TEXT("saku_empty"), nullptr}, {0, 1, TEXT("twin_rest"), nullptr}, {20, 0, TEXT("saku_reaches"), "move_saku_grasp"}, {70, 0, TEXT("saku_empty"), nullptr}}, 32, 11, 80.0, {1.45, 2.1}}};
	// From twelve metres every pixel of a tile is one of the screen: he sees 76 degrees on 1920 of them.
	constexpr int32 Wide = 640;
	const float Same = FMath::RadiansToDegrees(2.0f * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(38.0f)) * Wide / 1920.0f));
	for (const bool bFar : {false, true})
	{
		BeginSheet(4, FIntPoint(bFar ? Wide : 480, 300));
		for (const FScene& Scene : Scenes)
		{
			FStage Stage(*this);
			const auto Spot = [&Scene](int32 Man)
			{
				const float Way = FMath::DegreesToRadians(static_cast<float>(Scene.Apart) * (Man == 0 ? -0.5f : 0.5f)), Off = static_cast<float>(Scene.Off[Man]);
				return hata::Vec2{Off * FMath::Cos(Way), Off * FMath::Sin(Way)};
			};
			const hata::FighterId Hero = Stage.Add(SparringPartner(hata::ApplyKit(Player, *hata::KitFor(Kits, hata::Rank::Samurai))), hata::Rank::Samurai, hata::Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f});
			hata::FighterId Twins[2];
			for (int32 Man = 0; Man < 2; ++Man)
			{
				const hata::Vec2 At = Spot(Man);
				Twins[Man] = Stage.Add(SparringPartner(*DefOf(Man == 0 ? TEXT("boss_saku") : TEXT("boss_nozomi"))), hata::Rank::Peasant, hata::Team::Enemy, At, At * (-1.0f / hata::Length(At)));
			}
			for (int32 Man = 0; Man < 2; ++Man)
			{
				UHataFighterVisual& Visual = Stage.Visual(1 + Man);
				Visual.StageWorld = &Stage.World;
				Visual.StageBodies = {Twins[0], Twins[1]};
				Visual.StageFoe = Stage.Actors[0];
			}
			double Nearest = 1e9, InHim = 1e9;
			for (int32 T = 0, Shot = 0; Shot < 8; ++T)
			{
				Stage.World.Submit(Hero, PlainOrder(hata::CommandKind::Guard));
				for (int32 Man = 0; Man < 2; ++Man)
				{
					const hata::Fighter& She = Stage.Get(Twins[Man]);
					const FBeat* Begins = Scene.Beats.FindByPredicate([T, Man](const FBeat& One) { return One.Tick == T && One.Man == Man; });
					if (Begins)
					{
						Stage.States.Add(Twins[Man], Begins->State);
					}
					const hata::Vec2 Toward = Stage.Get(Hero).position - She.position;
					if (Begins && Begins->Move)
					{
						Stage.World.Submit(Twins[Man], AttackOrder(Begins->Move, Toward));
					}
					else if (She.phase == hata::Phase::Idle)
					{
						Stage.World.Submit(Twins[Man], PlainOrder(hata::CommandKind::Guard, Toward));
					}
				}
				Stage.Advance();
				Nearest = FMath::Min(Nearest, Gap(Stage, InHim));
				if (T >= Scene.First && (T - Scene.First) % Scene.Every == 0)
				{
					const FVector Self = Stage.Actors[0]->GetActorLocation();
					const FView Near = {Self + FVector(-390.0, 45.0, 150.0), Self + FVector(150.0, 0.0, 0.0), 58.0f}, Far = {Self + FVector(-1020.0, 60.0, 260.0), Self + FVector(150.0, 0.0, 0.0), Same};
					const hata::Fighter& She = Stage.Get(Twins[0]);
					Shoot(bFar ? Far : Near, FString::Printf(TEXT("%s %d  %s %d, %s %d"), Shot == 0 ? Scene.Name : TEXT(""), T, ReviewPhase(She.phase), She.phaseTick, ReviewPhase(Stage.Get(Twins[1]).phase), Stage.Get(Twins[1]).phaseTick));
					++Shot;
				}
			}
			const bool bThrough = Nearest < 12.0;
			Problems += bThrough && !bFar ? 1 : 0;
			if (!bFar)
			{
				Say(FString::Printf(TEXT("duet %-22s bodies and blades of the two come within %.0f cm of each other  %s%s"), Scene.Name, Nearest, bThrough ? TEXT("TOO NEAR") : TEXT(""),
					InHim < 12.0 ? TEXT("(and their blades meet in the man they strike)") : TEXT("")));
			}
		}
		EndSheet(bFar ? TEXT("duet_12m") : TEXT("duet_4m"));
	}

	// The edge of the sleeve: dark, as bright as it gets in the first two phases, as in the last one; by day and at dusk.
	TInlineComponentArray<UDirectionalLightComponent*> Lamps(this);
	BeginSheet(3, FIntPoint(620, 480));
	for (const float Day : {1.0f, 0.07f})
	{
		for (UDirectionalLightComponent* Light : Lamps)
		{
			Light->SetIntensity(Light->Intensity * Day);
		}
		for (const float Level : {0.0f, 0.5f, 1.0f})
		{
			FStage Stage(*this);
			Stage.States.Add(Stage.Add(*DefOf(TEXT("boss_saku")), hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f}), TEXT("twin_lead"));
			for (int32 T = 0; T < 40; ++T)
			{
				Stage.Show();
			}
			Stage.Visual(0).Body->SetCustomPrimitiveDataFloat(12, Level);
			Shoot({FVector(400.0, -130.0, 175.0), FVector(0.0, 0.0, 110.0), 34.0f}, FString::Printf(TEXT("sleeve %.1f, %s"), Level, Day < 1.0f ? TEXT("dusk") : TEXT("day")));
		}
	}
	for (UDirectionalLightComponent* Light : Lamps)
	{
		Light->SetIntensity(Light->Intensity / 0.07f);
	}
	EndSheet(TEXT("sleeves"));
}

// Nobody tells them here what to do: their own brain, the rules, and somebody who does one thing. What it says about them can come at any moment of a
// blow, and the rules may end a blow before her body has got over it, which no picture of a single clip shows. Counted are the ticks for which one
// can see whose blow is next, against those the brain gives, and how fast a foot goes over the ground when she comes out of a blow.
void AHataAnimReview::Alive()
{
	enum class EDoes { Guards, Parries, Cuts, Stands };
	struct FScene { const TCHAR* Name; float Health; EDoes Does; const TCHAR* Shows; int32 Nth, Every; };
	const FScene Scenes[] = {{TEXT("alive_even_guard"), 1.0f, EDoes::Guards, TEXT("twin_lead"), 4, 4}, {TEXT("alive_even_parry"), 1.0f, EDoes::Parries, TEXT("twin_lead"), 4, 4}, {TEXT("alive_even_cuts"), 1.0f, EDoes::Cuts, TEXT("twin_lead"), 4, 4},
		{TEXT("alive_long_guard"), 0.66f, EDoes::Guards, TEXT("twin_lead"), 4, 4}, {TEXT("alive_empty_guard"), 0.44f, EDoes::Guards, TEXT("saku_empty"), 2, 6}, {TEXT("alive_empty_parry"), 0.44f, EDoes::Parries, TEXT("saku_empty"), 2, 6},
		{TEXT("alive_empty_cuts"), 0.44f, EDoes::Cuts, TEXT("saku_empty"), 2, 6}, {TEXT("alive_grasp"), 0.44f, EDoes::Stands, TEXT("saku_reaches"), 1, 5}};
	constexpr int32 Long = 2400, Most = 24, Home = 48, Late = 5;       // ticks, pictures, ticks after a blow in which she comes home, ticks a sign may be behind
	constexpr double Hasty = 24.0;                                     // centimetres in a tick; as much as a foot has in the middle of a step when she walks behind her blades
	const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("HataAnimLog"));
	const hata::BossDef* Boss = nullptr;
	for (const hata::BossDef& One : Bosses)
	{
		Boss = One.members.size() == 2 ? &One : Boss;
	}
	for (const FScene& Scene : Scenes)
	{
		if (!Boss || !Wanted(Scene.Name))
		{
			continue;
		}
		FStage Stage(*this);
		hata::Rng Dice(7);
		hata::FighterDef Samurai = SparringPartner(hata::ApplyKit(Player, *hata::KitFor(Kits, hata::Rank::Samurai)));
		Samurai.maxPosture = 100000.0f;
		const hata::FighterId Hero = Stage.Add(Samurai, hata::Rank::Samurai, hata::Team::Player, {-3.2f, 0.0f}, {1.0f, 0.0f});
		TArray<hata::FighterId> Ids;
		for (const hata::BossMember& Member : Boss->members)
		{
			Ids.Add(Stage.Add(Member.fighter, hata::Rank::Peasant, hata::Team::Enemy, {1.0f + static_cast<float>(Member.beside.x), -static_cast<float>(Member.beside.y)}, {-1.0f, 0.0f}));
		}
		struct FShe
		{
			hata::BrainMemory Mind;
			FString Was;
			FVector Feet[2];
			int32 Said = -1, Seen = -1, Free = 1000;      // ticks: her sign was given; it could be seen; and since her last blow
		};
		FShe Both[2];
		for (int32 I = 0; I < 3; ++I)
		{
			Stage.World.FindMutable(Stage.Actors[I]->CoreId)->sharesWith = I > 0 ? Ids[0] : Stage.World.Find(Hero)->sharesWith;
			Stage.Visual(I).StageWorld = &Stage.World;
			Stage.Visual(I).StageBodies = {Ids[0], Ids[1]};
			Stage.Visual(I).StageFoe = Stage.Actors[I == 0 ? 1 : 0];
		}
		int32 Blows = 0, Given = 0, Behind = 0, Taken = 0, Since = -1, Met = 0;
		double Fastest = 0.0;
		bool bTold = false;                              // the rules say whose blade is next
		FString Where = TEXT("nowhere");
		BeginSheet(4, FIntPoint(720, 405));
		for (int32 T = 0; T < Long; ++T)
		{
			hata::Fighter& Me = *Stage.World.FindMutable(Hero);
			Me.health = Me.def.maxHealth;
			Me.stamina = Me.def.maxStamina;
			Me.posture = 0.0f;
			int32 Next = 0, Left = 1000;                 // whose blade is the next to come down, and when
			for (int32 Man = 0; Man < 2; ++Man)
			{
				hata::Fighter& She = *Stage.World.FindMutable(Ids[Man]);
				She.health = Scene.Health * Boss->fighter.maxHealth;             // they stay in the phase that the scene is about
				She.posture = FMath::Min(She.posture, 200.0f);
				if (She.phase == hata::Phase::Startup && She.action.startup - She.phaseTick + She.hitstop < Left)
				{
					Left = She.action.startup - She.phaseTick + She.hitstop;
					Next = Man;
				}
			}
			const hata::Vec2 ToNext = Stage.Get(Ids[Next]).position - Me.position, ToSaku = Stage.Get(Ids[0]).position - Me.position;
			hata::Command Order = PlainOrder(Scene.Does == EDoes::Guards || (Scene.Does == EDoes::Parries && Left <= 5) ? hata::CommandKind::Guard : hata::CommandKind::None, ToNext);
			if (Scene.Does == EDoes::Cuts)
			{
				Order = hata::Length(ToSaku) > 1.7f ? PlainOrder(hata::CommandKind::Move, ToSaku * (1.0f / hata::Length(ToSaku))) : AttackOrder("move_player_katana_1", ToSaku);
			}
			Stage.World.Submit(Hero, Order);
			for (int32 Man = 0; Man < 2; ++Man)
			{
				Stage.World.Submit(Ids[Man], hata::ThinkBoss(*Boss, Both[Man].Mind, Stage.World, Ids[Man], Hero, Dice));
				Stage.States.Add(Ids[Man], HataUnits::ToText(Both[Man].Mind.mechanicState));
			}
			Stage.World.Step(true);
			for (int32 A = 0; A < 3; ++A)                // nobody stands inside somebody else: the arena sees to that in the game
			{
				for (int32 B = A + 1; B < 3; ++B)
				{
					const hata::Fighter &One = Stage.Get(Stage.Actors[A]->CoreId), &Two = Stage.Get(Stage.Actors[B]->CoreId);
					const hata::Vec2 Way = Two.position - One.position;
					const float Off = hata::Length(Way), Over = One.def.radius + Two.def.radius - Off;
					if (!One.out && !Two.out && Over > 0.001f && Off > 0.01f)
					{
						const hata::Vec2 Push = Way * (FMath::Min(Over, 0.12f) / Off);
						const hata::Vec2 First = One.position - Push * (A == 0 ? 0.9f : 0.5f), Second = Two.position + Push * (A == 0 ? 0.1f : 0.5f);
						Stage.World.SetTransform(One.id, First, One.facing);
						Stage.World.SetTransform(Two.id, Second, Two.facing);
					}
				}
			}
			Stage.Show();
			bool bShows = false;
			for (int32 Man = 0; Man < 2; ++Man)
			{
				const hata::Fighter& F = Stage.Get(Ids[Man]);
				const UHataFighterVisual& Visual = Stage.Visual(1 + Man);
				const UHataFighterVisual::FChoice& Shown = Visual.Shown;
				FShe& She = Both[Man];
				const FString State = Stage.States.FindRef(F.id);
				bShows |= State != She.Was && State == Scene.Shows;
				bTold |= State.StartsWith(TEXT("twin_"));
				const bool bStrikes = F.phase == hata::Phase::Startup || F.phase == hata::Phase::Active, bNext = State == TEXT("twin_lead");
				if (bNext && (She.Was != State || Stage.Visual(1 + Man).Grips(F)))       // while somebody hangs in her hand she raises nothing
				{
					She.Said = T;
					She.Seen = -1;
				}
				if (She.Said >= 0 && She.Seen < 0 && Visual.Lead > 0.02f && (bStrikes || Shown.Clip == Visual.StateClip(State) || Shown.Above == Visual.StateClip(State)))
				{
					She.Seen = T;
				}
				if (She.Said >= 0 && F.phase == hata::Phase::Active)
				{
					++Blows;
					Given = FMath::Max(Given, T - She.Said);
					Behind = FMath::Max(Behind, (She.Seen < 0 ? T : She.Seen) - She.Said);
					She.Said = -1;
				}
				She.Said = bNext || bStrikes ? She.Said : -1;
				She.Was = State;
				// Whoever is hit is no longer on the way home: that shows at once in everybody, so that the held frame of a hit already shows what it did.
				const bool bHit = F.phase == hata::Phase::Stagger || F.phase == hata::Phase::Broken;
				She.Free = bStrikes ? 0 : bHit ? 1000 : She.Free + 1;
				double Went[2] = {0.0, 0.0};
				for (int32 Side = 0; Side < 2; ++Side)
				{
					const FVector Foot = Visual.Body->GetSocketLocation(Side == 0 ? TEXT("foot_l") : TEXT("foot_r"));
					Went[Side] = T > 0 ? FVector::Dist2D(Foot, She.Feet[Side]) : 0.0;
					She.Feet[Side] = Foot;
					if (She.Free > 0 && She.Free <= Home && Went[Side] > Fastest)
					{
						Fastest = Went[Side];
						Where = FString::Printf(TEXT("%s, tick %d, %d after her blow"), Man == 0 ? TEXT("Saku") : TEXT("Nozomi"), T, She.Free);
					}
				}
				if (bLog)
				{
					Say(FString::Printf(TEXT("ALIVE %s t%d man%d %s %d [%s] clip %s@%.1f above %s@%.1f light %.2f feet %.1f %.1f"), Scene.Name, T, Man, ReviewPhase(F.phase), F.phaseTick, *State,
						Shown.Clip ? Shown.Clip->Name : TEXT("-"), Shown.Frame, Shown.Above ? Shown.Above->Name : TEXT("-"), Shown.AboveFrame, Visual.Lead, Went[0], Went[1]));
				}
			}
			Met += bShows ? 1 : 0;
			Since += Met >= Scene.Nth ? 1 : 0;
			if (Since >= 0 && Since % Scene.Every == 0 && Taken < Most)
			{
				const FVector Self = Stage.Actors[0]->GetActorLocation(), Ahead = (Stage.Actors[1]->GetActorLocation() - Self).GetSafeNormal2D(), Aside(-Ahead.Y, Ahead.X, 0.0);
				const hata::Fighter &Saku = Stage.Get(Ids[0]), &Nozomi = Stage.Get(Ids[1]);
				Shoot({Self - Ahead * 330.0 + Aside * 150.0 + FVector(0.0, 0.0, 130.0), Self + Ahead * 130.0 - Aside * 10.0, 58.0f},
					FString::Printf(TEXT("%d  Saku %s %d %s, Nozomi %s %d %s"), T, ReviewPhase(Saku.phase), Saku.phaseTick, *Both[0].Was, ReviewPhase(Nozomi.phase), Nozomi.phaseTick, *Both[1].Was));
				++Taken;
			}
		}
		if (bTold)
		{
			EndSheet(Scene.Name);
		}
		const bool bLate = Behind > Late, bHasty = Fastest > Hasty, bMute = bTold && Blows == 0;
		Problems += (bLate ? 1 : 0) + (bHasty ? 1 : 0) + (bMute ? 1 : 0);
		const FString Signs = bTold ? FString::Printf(TEXT("%d blows announced%s, up to %d ticks before; the eye has the sign at most %d ticks later%s"), Blows, bMute ? TEXT("  NOT ONE") : TEXT(""), Given, Behind, bLate ? TEXT("  LATE") : TEXT(""))
			: FString(TEXT("the rules here do not say yet whose blade is next, so her sign is NOT LOOKED AT"));
		Say(FString::Printf(TEXT("%-18s %s; on the way home a foot goes at most %.1f cm in a tick (%s)%s"), Scene.Name, *Signs, Fastest, *Where, bHasty ? TEXT("  HASTY") : TEXT("")));
	}
}

// The blow that does not come down, given to somebody who stands nearly behind her when the fight is over. It has to be meant for him, and it has to
// hang there until he has read what she says about it, however long he takes; and when nobody says anything it must not hang for ever.
void AHataAnimReview::LastBlow()
{
	if (!Wanted(TEXT("last_blow")) || DefOf(TEXT("boss_saku")) == &Player)
	{
		return;
	}
	BeginSheet(5, FIntPoint(560, 400));
	for (const bool bTalks : {true, false})
	{
		constexpr int32 First = 134, Written = 40, Second = 420, Talk = 760;       // ticks: her first line, how long it takes to be written, her second line, and the end of the scene
		FStage Stage(*this);
		const hata::FighterId Hero = Stage.Add(SparringPartner(hata::ApplyKit(Player, *hata::KitFor(Kits, hata::Rank::Samurai))), hata::Rank::Samurai, hata::Team::Player, {-1.7f, 1.0f}, {0.86f, -0.5f});
		const hata::FighterId Saku = Stage.Add(*DefOf(TEXT("boss_saku")), hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
		Stage.Visual(0).StageFoe = Stage.Actors[1];
		Stage.Visual(1).StageFoe = Stage.Actors[0];
		Stage.Advance(60);
		Stage.World.FindMutable(Saku)->phase = hata::Phase::Broken;       // as the arena does it, for as long as they talk
		Stage.World.FindMutable(Saku)->brokenTicks = 100000;
		Stage.States.Add(Saku, TEXT("last_words"));
		const UHataFighterVisual& Visual = Stage.Visual(1);
		const auto Tip = [&Visual] { return Visual.Main && Visual.MainHeld ? Visual.Main->GetComponentTransform().TransformPosition(FVector(Visual.MainHeld->Tip, 0.0, 0.0)).Z : 0.0; };
		double Lowest = 1e9, Off = 180.0;
		int32 Sinks = -1;
		for (int32 T = 0; T < Talk + (bTalks ? 0 : 200); ++T)
		{
			if (bTalks && (T == First || T == First + Written || T == Second || T == Second + Written))
			{
				Stage.Actors[1]->Speak(T == First || T == Second);
			}
			Stage.Advance();
			Sinks = Sinks < 0 && T > 30 && Tip() < 120.0 ? T : Sinks;
			Lowest = T > 30 && T < Second ? FMath::Min(Lowest, Tip()) : Lowest;
			const FVector To = Stage.Actors[0]->GetActorLocation() - Stage.Actors[1]->GetActorLocation();
			Off = T == 30 ? FMath::Abs(FMath::FindDeltaAngleDegrees(Visual.Yaw, To.Rotation().Yaw)) : Off;
			if (bTalks && (T < 30 ? T % 6 == 0 : T < Second ? T % 60 == 0 : T % 30 == 0))
			{
				Shoot({FVector(-120.0, -520.0, 170.0), FVector(-70.0, 30.0, 80.0), 44.0f}, FString::Printf(TEXT("%d  %s"), T, T < First ? TEXT("silent") : T < Second ? TEXT("her first line stands there") : TEXT("her second line")));
			}
		}
		const bool bWrong = Off > 5.0 || (bTalks ? Lowest < 120.0 || Sinks < Second || Sinks > Second + 60 : Sinks < 0);
		Problems += bWrong ? 1 : 0;
		Say(FString::Printf(TEXT("last_blow, %s: after half a second she looks %.0f degrees past him, her sword begins to sink at tick %d%s  %s"), bTalks ? TEXT("she talks") : TEXT("nobody says a word"), Off, Sinks,
			bTalks ? *FString::Printf(TEXT(" (her second line comes at %d)"), Second) : TEXT(""), bWrong ? TEXT("WRONG") : TEXT("")));
	}
	EndSheet(TEXT("last_blow"));
}

// The smallest distance between the two of them in centimetres: arms, legs, trunk and blades, as lines without thickness. Where two blades meet in
// the man whom both of them strike, it goes to `InHim`: that is where they have to meet.
double AHataAnimReview::Gap(const FStage& Stage, double& InHim) const
{
	static const TPair<const TCHAR*, const TCHAR*> Limbs[] = {{TEXT("pelvis"), TEXT("neck_01")}, {TEXT("neck_01"), TEXT("head")}, {TEXT("upperarm_l"), TEXT("lowerarm_l")}, {TEXT("lowerarm_l"), TEXT("hand_l")},
		{TEXT("upperarm_r"), TEXT("lowerarm_r")}, {TEXT("lowerarm_r"), TEXT("hand_r")}, {TEXT("thigh_l"), TEXT("calf_l")}, {TEXT("calf_l"), TEXT("foot_l")}, {TEXT("thigh_r"), TEXT("calf_r")}, {TEXT("calf_r"), TEXT("foot_r")}};
	TArray<TPair<FVector, FVector>> Lines[2];
	for (int32 Man = 0; Man < 2; ++Man)
	{
		const UHataFighterVisual& Visual = Stage.Visual(1 + Man);
		for (const auto& [From, To] : Limbs)
		{
			Lines[Man].Emplace(Visual.Body->GetSocketLocation(From), Visual.Body->GetSocketLocation(To));
		}
		for (const auto& [Piece, Held] : {TPair<const UStaticMeshComponent*, const FHataAnimHeld*>(Visual.Main, Visual.MainHeld), TPair<const UStaticMeshComponent*, const FHataAnimHeld*>(Visual.Off, Visual.OffHeld)})
		{
			if (Piece && Held)
			{
				Lines[Man].Emplace(Piece->GetComponentTransform().TransformPosition(FVector(Held->Grip, 0.0, 0.0)), Piece->GetComponentTransform().TransformPosition(FVector(Held->Tip, 0.0, 0.0)));
			}
		}
	}
	double Best = 1e9;
	const FVector Him = Stage.Actors[0]->GetActorLocation();
	for (int32 I = 0; I < Lines[0].Num(); ++I)
	{
		for (int32 K = 0; K < Lines[1].Num(); ++K)
		{
			FVector A, B;
			FMath::SegmentDistToSegmentSafe(Lines[0][I].Key, Lines[0][I].Value, Lines[1][K].Key, Lines[1][K].Value, A, B);
			const bool bBlades = I >= UE_ARRAY_COUNT(Limbs) && K >= UE_ARRAY_COUNT(Limbs);
			double& Where = bBlades && FVector::Dist2D((A + B) * 0.5, Him) < 45.0 ? InHim : Best;
			Where = FMath::Min(Where, FVector::Dist(A, B));
		}
	}
	return Best;
}
