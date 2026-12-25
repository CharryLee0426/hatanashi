// Hata.Fx: what the feedback makes of the banners, of a field and of a drum. The world in these tests is the real one, and so are the blows.
#include "HataFxWatch.h"
#include "HataData.h"
#include "Hata/Ai.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr auto RedTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

	hata::MoveDef RedMove(const char* Id, float Damage, float Range)
	{
		hata::MoveDef Move;
		Move.id = Id;
		Move.startup = 3;
		Move.active = 1;
		Move.recovery = 3;
		Move.hitstop = 0;
		Move.damage = Damage;
		Move.postureDamage = 0.0f;
		Move.range = Range;
		Move.telegraph = Damage > 0.0f ? hata::Telegraph::Normal : hata::Telegraph::None;
		return Move;
	}

	// He who has the banner, and somebody who strikes at it from the other side
	struct FRedStage
	{
		hata::CombatWorld World;
		FHataFxWatch Watch;
		FHataFxField Field;
		hata::FighterId Me = 0, Foe = 0;
		TArray<FString> Told;

		FRedStage()
		{
			hata::FighterDef Bearer;
			Bearer.id = "bearer";
			Bearer.maxHealth = 10000.0f;
			Bearer.moves = {RedMove("cut", 1.0f, 2.0f), RedMove("plant", 0.0f, 0.0f), RedMove("pull", 0.0f, 0.0f)};
			Bearer.canPlant = true;
			Bearer.banner.plantMove = "plant";
			Bearer.banner.pullMove = "pull";
			Bearer.banner.hits = 3;
			Bearer.banner.poleRadius = 0.6f;
			Bearer.banner.reach = 1.5f;
			Bearer.banner.holdTicks = 10;
			Bearer.banner.decoyTicks = 20;
			Bearer.banner.fallCooldown = Bearer.banner.pullCooldown = Bearer.banner.decoyCooldown = 5;
			hata::FighterDef Other;
			Other.id = "other";
			Other.maxHealth = 10000.0f;
			Other.moves = {RedMove("cut", 1.0f, 2.0f)};
			Me = World.Add(Bearer, hata::Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f});
			Foe = World.Add(Other, hata::Team::Enemy, {1.8f, 0.0f}, {-1.0f, 0.0f});
		}
		void Look()
		{
			const TCHAR* const Things[] = {TEXT("hit"), TEXT("broken"), TEXT("fell"), TEXT("planted"), TEXT("pulled"), TEXT("given up"), TEXT("back")};
			const TCHAR* const Fields[] = {TEXT(""), TEXT("lifted"), TEXT("planted"), TEXT("fallen"), TEXT("taken")};
			for (const FHataFxNews& One : Watch.Look(World.Now(), World.Props(), World.Hazards(), World.WorldEvents(), [this](hata::FighterId Id) { return hata::InFight(*World.Find(Id)); }))
			{
				Told.Add(One.Kind >= FHataFxNews::EKind::Hit ? Things[int32(One.Kind) - int32(FHataFxNews::EKind::Hit)] : TEXT("?"));
			}
			if (const FHataFxField::ENews News = Field.Look(World.Field()); News != FHataFxField::ENews::None)
			{
				Told.Add(FString(TEXT("field ")) + Fields[int32(News)]);
			}
		}
		void Run(int32 Ticks, bool bKey = false, int32 LookEvery = 1)
		{
			for (int32 i = 0; i < Ticks; ++i)
			{
				if (bKey) { World.Submit(Me, {hata::CommandKind::Plant, {1.0f, 0.0f}, ""}); }
				World.Step(false);
				if (World.Now() % LookEvery == 0) { Look(); }
			}
		}
		void Cut(hata::FighterId Who)
		{
			World.Submit(Who, {hata::CommandKind::Attack, World.Find(Who)->facing, "cut"});
			Run(12);
		}
		FString All()
		{
			const FString Out = FString::Join(Told, TEXT(", "));
			Told.Reset();
			return Out;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxBannerNews, "Hata.Fx.BannerNews", RedTestFlags)
bool FHataFxBannerNews::RunTest(const FString&)
{
	FRedStage S;
	S.Look();
	S.Run(1, true);
	S.Run(8);
	TestEqual(TEXT("driven in, and told once"), S.All(), FString(TEXT("planted")));
	S.World.SetTransform(S.Me, {-3.0f, 0.0f}, {1.0f, 0.0f});
	S.Cut(S.Foe);
	S.Cut(S.Foe);
	TestEqual(TEXT("two blows on the pole"), S.All(), FString(TEXT("hit, hit")));
	S.Cut(S.Foe);
	TestEqual(TEXT("the third cuts it down, and that is not one more blow"), S.All(), FString(TEXT("broken")));
	S.Run(10);
	S.World.SetTransform(S.Me, {0.0f, 0.0f}, {1.0f, 0.0f});
	S.Run(1, true);
	S.Run(10);
	S.Run(1, true);
	S.Run(10);
	TestEqual(TEXT("planted again, and pulled out"), S.All(), FString(TEXT("planted, pulled")));
	S.Run(1, true);
	S.Run(10);
	S.World.SetTransform(S.Me, {-3.0f, 0.0f}, {1.0f, 0.0f});
	S.Run(12, true);
	TestEqual(TEXT("given up from afar"), S.All(), FString(TEXT("planted, given up")));
	S.Run(30);
	TestEqual(TEXT("and when its time is over he has it back, which is neither pulled nor broken"), S.All(), FString(TEXT("back")));

	FRedStage Slow;                                            // a frame of several steps, in which it was put up and struck
	Slow.Look();
	Slow.Run(1, true, 1000);
	Slow.World.Step(false);
	Slow.World.Step(false);
	Slow.World.Step(false);
	Slow.World.Step(false);
	Slow.World.Step(false);
	const TArray<FHataFxNews> Late = Slow.Watch.Look(Slow.World.Now(), Slow.World.Props(), Slow.World.Hazards(), Slow.World.WorldEvents(), [](hata::FighterId) { return true; });
	TestTrue(TEXT("a slow frame knows for how long it has stood there"), Late.Num() == 1 && Late[0].Kind == FHataFxNews::EKind::Planted && Late[0].Late == Slow.World.Now() - Slow.World.Props()[0].since && Late[0].Late > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxFieldNews, "Hata.Fx.FieldNews", RedTestFlags)
bool FHataFxFieldNews::RunTest(const FString&)
{
	using hata::FieldOwner;
	FRedStage S;
	S.World.RaiseField({2.0f, 20, 5, 0.5f}, {-6.0f, 0.0f});
	S.World.GiveField(FieldOwner::Enemy);
	S.Look();
	TestEqual(TEXT("it has stood there before anybody came in"), S.All(), FString());
	S.World.SetTransform(S.Me, {-6.5f, 0.5f}, {1.0f, 0.0f});
	S.Run(40);
	TestEqual(TEXT("he stands beside it until it is his"), S.All(), FString(TEXT("field taken")));
	S.World.GiveField(FieldOwner::Nobody, 0, false);
	S.Run(2);
	TestEqual(TEXT("nobody's: no one has won it, so there is nothing to shout about"), S.All(), FString());
	S.World.LiftField();
	S.Run(2);
	S.World.GiveField(FieldOwner::Enemy, 1, false);
	S.World.PlantField({0.9f, 0.0f}, 2, 5.0f, 28.0f);
	S.Run(2);
	TestEqual(TEXT("shouldered, and put up again: whose it is from then on goes without saying"), S.All(), FString(TEXT("field lifted, field planted")));
	S.World.SetTransform(S.Me, {0.0f, 0.0f}, {1.0f, 0.0f});
	S.World.SetTransform(S.Foe, {9.0f, 0.0f}, {-1.0f, 0.0f});
	S.Cut(S.Me);
	TestEqual(TEXT("a blow on the pole"), S.All(), FString(TEXT("hit")));
	S.Cut(S.Me);
	TestEqual(TEXT("and one that fells it: nobody has taken it, and it is no banner of his that broke"), S.All(), FString(TEXT("field fallen")));
	S.World.LiftField();
	S.Run(1);
	TestEqual(TEXT("he takes it up from the ground"), S.All(), FString(TEXT("field lifted")));
	S.Run(20);
	TestEqual(TEXT("and carries it"), S.All(), FString());
	S.Field.Forget();
	S.World.PlantField({4.0f, 0.0f}, 0);
	S.Run(2);
	TestEqual(TEXT("after Forget it has stood there all along"), S.All(), FString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxDrumTest, "Hata.Fx.Drum", RedTestFlags)
bool FHataFxDrumTest::RunTest(const FString&)
{
	hata::CombatWorld World;
	hata::FighterDef Def;
	Def.id = "man";
	const auto Man = [&](hata::Team Side, float X) { return World.Add(Def, Side, {X, 0.0f}, {-1.0f, 0.0f}); };
	const hata::FighterId Drummer = Man(hata::Team::Enemy, 0.0f), Near = Man(hata::Team::Enemy, 13.9f), Far = Man(hata::Team::Enemy, 14.1f), Mine = Man(hata::Team::Player, 3.0f), Dead = Man(hata::Team::Enemy, 4.0f), Other = Man(hata::Team::Enemy, 5.0f);
	World.FindMutable(Dead)->phase = hata::Phase::Dead;
	const hata::Vec2 Fell{0.0f, 0.0f};
	World.SetTransform(Drummer, {-6.0f, 0.0f}, {-1.0f, 0.0f});     // he has walked on since; what counts is where the beat fell
	const auto Hears = [&](hata::FighterId Id) { return HataFx::HearsDrum(*World.Find(Id), *World.Find(Drummer), Fell, 14.0f); };
	TestTrue(TEXT("a mate in time with it"), Hears(Near));
	TestFalse(TEXT("one step farther away"), Hears(Far));
	TestFalse(TEXT("not the player, whom it does not help"), Hears(Mine));
	TestFalse(TEXT("nor the dead"), Hears(Dead));
	TestFalse(TEXT("nor he who beats it"), Hears(Drummer));
	// Dust on somebody whom it does not help, or none on somebody whom it does, would be a lie: this is asked of the rules themselves.
	hata::AttackTokens Tokens;
	Tokens.Drum(World.Now() + 60, Drummer, Fell, 14.0f);
	for (const hata::FighterId Id : {Drummer, Near, Far, Other})
	{
		TestEqual(TEXT("as the brains have it"), Hears(Id), Tokens.Hears(Id, World.Find(Id)->position, World.Now()));
	}
	return true;
}

// The drummer of the game beats for a minute, and on no tick may the picture say anything else than the rules: the three strokes come later than a beat would.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxDrumLastsTest, "Hata.Fx.DrumLasts", RedTestFlags)
bool FHataFxDrumLastsTest::RunTest(const FString&)
{
	hata::EnemyDef Def;
	const hata::Result Read = HataData::ForEach(TEXT("enemies"), [&Def](const hata::JsonValue& Rows)
	{
		hata::Result All;
		for (const auto& [Name, List] : Rows.object)
		{
			if (Name != "enemies") { continue; }                // "later" is what a chapter adds to somebody who is defined elsewhere
			for (const hata::JsonValue& One : List.array)
			{
				hata::EnemyDef Enemy;
				All = All.ok ? hata::LoadEnemy(One, Enemy) : All;
				if (Enemy.fighter.id == "enemy_drummer") { Def = Enemy; }
			}
		}
		return All;
	});
	if (!TestTrue(TEXT("there is a drummer"), Read.ok && Def.fighter.id == "enemy_drummer"))
	{
		return false;
	}
	hata::CombatWorld World;
	hata::FighterDef Man;
	Man.id = "man";
	Man.maxHealth = 10000.0f;
	const hata::FighterId Drummer = World.Add(Def.fighter, hata::Team::Enemy, {9.0f, 0.0f}, {-1.0f, 0.0f}), Mate = World.Add(Man, hata::Team::Enemy, {4.0f, 0.0f}, {-1.0f, 0.0f}), Me = World.Add(Man, hata::Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f});
	hata::AttackTokens Tokens;
	hata::BrainMemory Memory;
	hata::Rng Rng(7);
	hata::Tick Until = 0;
	int32 Beats = 0, Wrong = 0, Heard = 0, Signals = 0, Fell = 0;
	std::string Before;
	for (int32 i = 0; i < 3600; ++i)
	{
		World.Submit(Drummer, hata::ThinkEnemy(Def, Memory, World, Drummer, Me, Tokens, Rng));
		const bool bFell = Memory.mechanicState == "drum_on" && Before != "drum_on";
		Before = Memory.mechanicState;
		World.Step(false);
		if (bFell)
		{
			const hata::Fighter& He = *World.Find(Drummer);
			const bool bSignal = He.moveIndex >= 0 && He.def.moves[size_t(He.moveIndex)].id == "move_drummer_signal";
			Beats = bSignal ? 0 : Beats + 1;
			Signals += bSignal;
			++Fell;
			Until = World.Now() + HataFx::DrumLasts(He.def, Beats, FMath::RoundToInt32(hata::Tuned(Def.tuning, "beat_every", 120.0f)), FMath::RoundToInt32(hata::Tuned(Def.tuning, "signal_after", 3.0f)));
		}
		const bool bRules = Tokens.Hears(Mate, World.Find(Mate)->position, World.Now());
		Heard += bRules;
		Wrong += bRules != (World.Now() < Until);
	}
	TestTrue(TEXT("beats and signals were heard"), Fell > 20 && Signals > 4 && Heard > 3000);
	TestEqual(TEXT("ticks on which the picture says something else than the rules"), Wrong, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxPoleTest, "Hata.Fx.Pole", RedTestFlags)
bool FHataFxPoleTest::RunTest(const FString&)
{
	TestEqual(TEXT("it leans at the blow"), HataFx::Quiver(0.0f, 8.0f), 8.0f, 0.001f);
	TestEqual(TEXT("and not before it"), HataFx::Quiver(-0.1f, 8.0f), 0.0f);
	TestTrue(TEXT("it swings back over the middle"), HataFx::Quiver(0.108f, 8.0f) < -3.0f);
	TestTrue(TEXT("and stands still within a second"), FMath::Abs(HataFx::Quiver(1.0f, 8.0f)) < 0.05f);
	TestEqual(TEXT("a pole that falls stands first"), HataFx::Topples(0.0f, 0.88f), 0.0f);
	TestTrue(TEXT("hangs for a moment"), HataFx::Topples(0.44f, 0.88f) < 20.0f);
	TestEqual(TEXT("lies when it is heard to land"), HataFx::Topples(0.88f, 0.88f), 90.0f, 0.001f);
	TestEqual(TEXT("and stays there"), HataFx::Topples(5.0f, 0.88f), 90.0f, 0.001f);
	float Before = 0.0f;
	for (float Seconds = 0.0f; Seconds < 1.0f; Seconds += 0.02f)
	{
		const float Degrees = HataFx::Topples(Seconds, 0.88f);
		TestTrue(TEXT("never back up"), Degrees >= Before);
		Before = Degrees;
	}
	return true;
}

#endif
