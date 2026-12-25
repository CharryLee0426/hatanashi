// Hata.Fx: what the feedback finds out about the ground, the things and the rhythm of chapter 2, without a picture or a loudspeaker.
#include "HataFxWatch.h"
#include "HataFxLibrary.h"
#include "HataUnits.h"
#include "Algo/AllOf.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr auto FxWatchFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;
	using EFxTold = FHataFxNews::EKind;

	// Two lists as a CombatWorld would show them after a step, and what the watcher makes of them.
	struct FFxStage
	{
		FHataFxWatch Watch;
		std::vector<hata::Prop> Props;
		std::vector<hata::Hazard> Hazards;
		std::vector<hata::WorldEvent> Events;
		TSet<hata::FighterId> Gone;
		TArray<FString> Told;                      // "tick kind late"
		hata::Tick Now = 0;

		static const TCHAR* NameOf(EFxTold Kind)
		{
			const TCHAR* const Names[] = {TEXT("lit"), TEXT("final"), TEXT("fires"), TEXT("circle"), TEXT("strikes"), TEXT("thrown"), TEXT("landed"), TEXT("kicked"), TEXT("keg"), TEXT("hit"), TEXT("broken"), TEXT("fell"), TEXT("planted"), TEXT("pulled"), TEXT("given up"), TEXT("back")};
			static_assert(UE_ARRAY_COUNT(Names) == int32(EFxTold::Back) + 1);
			return Names[int32(Kind)];
		}
		TArray<FHataFxNews> Look()
		{
			TArray<FHataFxNews> News = Watch.Look(Now, Props, Hazards, Events, [this](hata::FighterId Id) { return !Gone.Contains(Id); });
			for (const FHataFxNews& One : News)
			{
				Told.Add(FString::Printf(TEXT("%d %s %d"), Now, NameOf(One.Kind), One.Late));
			}
			Events.clear();
			return News;
		}
		// One step of the rules: ground grows older and is gone after its last active tick; a blast is gone before anybody can look.
		void Step(bool bLook = true)
		{
			++Now;
			for (hata::Hazard& H : Hazards)
			{
				++H.age;
			}
			std::erase_if(Hazards, [](const hata::Hazard& H) { return H.age > H.def.warn + H.def.active || (H.def.active == 1 && H.age > H.def.warn); });
			if (bLook)
			{
				Look();
			}
		}
		FString All() const { return FString::Join(Told, TEXT(", ")); }
	};

	hata::Hazard FxTestLane(int32 Id)
	{
		hata::Hazard Out;
		Out.id = Id;
		Out.def.lane = true;
		Out.def.from = {12.0f, 0.0f};
		Out.def.to = {-12.0f, 0.0f};
		Out.def.radius = 2.0f;
		Out.def.warn = 78;
		Out.def.thick = 18;
		Out.def.active = 20;
		return Out;
	}

	hata::Hazard FxTestCircle(int32 Id, hata::Tick Warn, hata::Tick Active)
	{
		hata::Hazard Out;
		Out.id = Id;
		Out.def.radius = 2.3f;
		Out.def.warn = Warn;
		Out.def.active = Active;
		return Out;
	}

	hata::Prop FxTestThing(int32 Id, hata::PropKind Kind)
	{
		hata::Prop Out;
		Out.id = Id;
		Out.def.kind = Kind;
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxCallsTest, "Hata.Fx.Calls", FxWatchFlags)
bool FHataFxCallsTest::RunTest(const FString&)
{
	FHataFxCalls Calls;
	const auto Listen = [&Calls](hata::Tick From, hata::Tick To, hata::Tick Every = 1)
	{
		TArray<FString> Heard;
		for (hata::Tick Tick = From; Tick <= To; Tick += Every)
		{
			for (const FHataFxCalls::FCall& One : Calls.Due(Tick))
			{
				Heard.Add(FString::Printf(TEXT("%d:%d.%d@%d"), Tick, One.Row, One.Count, One.Due));
			}
		}
		return FString::Join(Heard, TEXT(" "));
	};
	Calls.Fired(1, 100, {}, 42, 70);
	TestEqual(TEXT("three counts, each on its own tick"), Listen(100, 400), FString(TEXT("142:1.0@142 212:1.1@212 282:1.2@282")));
	Calls.Fired(1, 100, {}, 42, 70);
	Calls.Fired(1, 100, {}, 42, 70);
	TestEqual(TEXT("two lanes of one row are counted once"), Listen(100, 400), FString(TEXT("142:1.0@142 212:1.1@212 282:1.2@282")));
	Calls.Fired(1, 0, {}, 42, 70);
	Calls.Fired(2, 110, {}, 42, 70);
	TestEqual(TEXT("rows that take turns do not disturb each other"), Listen(0, 400), FString(TEXT("42:1.0@42 112:1.1@112 152:2.0@152 182:1.2@182 222:2.1@222 292:2.2@292")));
	Calls.Fired(1, 0, {}, 42, 70);
	TestEqual(TEXT("a slow frame hears them late but knows by how much"), Listen(0, 210, 5), FString(TEXT("45:1.0@42 115:1.1@112 185:1.2@182")));
	Calls.Fired(1, 0, {}, 42, 70);
	Calls.Fired(2, 0, {}, 42, 70);
	Listen(0, 60);
	Calls.Silence(1);
	TestEqual(TEXT("a row without matches falls silent, the other goes on"), Listen(61, 400), FString(TEXT("112:2.1@112 182:2.2@182")));
	Calls.Fired(3, 0, {}, 42, 70);
	Calls.Forget();
	TestEqual(TEXT("nobody counts in the next room"), Listen(0, 400), FString());

	TestEqual(TEXT("the row stands at the end of the cause"), FHataFxCalls::RowOf("gensai_row_3"), 3);
	TestEqual(TEXT("no digit, no row"), FHataFxCalls::RowOf("gensai"), 0);
	TestEqual(TEXT("there is no fourth row"), FHataFxCalls::RowOf("gensai_row_4"), 0);
	TestEqual(TEXT("nor a row nought"), FHataFxCalls::RowOf("gensai_row_0"), 0);
	TestEqual(TEXT("no cause, no row"), FHataFxCalls::RowOf(""), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxBeatTest, "Hata.Fx.Beat", FxWatchFlags)
bool FHataFxBeatTest::RunTest(const FString&)
{
	FHataFxBeat Beat;
	TestEqual(TEXT("before the first lane there is no beat"), Beat.Ahead(500, 123.0), 0);
	TestEqual(TEXT("nor a place in the round"), Beat.Place(500), 0);
	Beat.Ignite(1000);
	TestEqual(TEXT("the piece begins with the round"), Beat.Place(1000), 0);
	TestEqual(TEXT("and goes on with it"), Beat.Place(1000 + 330 + 40), 40);
	TestEqual(TEXT("on the beat"), Beat.Ahead(1100, 100.0), 0);
	TestEqual(TEXT("a later repetition is as good"), Beat.Ahead(1100, 100.0 + 330 * 7), 0);
	TestEqual(TEXT("ahead"), Beat.Ahead(1100, 106.0), 6);
	TestEqual(TEXT("behind"), Beat.Ahead(1100, 93.0), -7);
	TestEqual(TEXT("behind, across the start of a round"), Beat.Ahead(1332, 325.0), -7);
	TestEqual(TEXT("never more than half a round"), Beat.Ahead(1000, 200.0), -130);
	Beat.Ignite(1330);
	TestEqual(TEXT("one row: only the start of a round will do"), Beat.Ahead(1330, 110.0), 110);
	Beat.Ignite(1440);
	TestEqual(TEXT("rows that take turns: every third of it will"), Beat.Ahead(1440, 110.0), 0);
	TestEqual(TEXT("and it is still measured"), Beat.Ahead(1440, 224.0), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxScoreTest, "Hata.Fx.Score", FxWatchFlags)
bool FHataFxScoreTest::RunTest(const FString&)
{
	FHataFxScore Score;
	TestFalse(TEXT("without a piece nothing sounds"), Score.Sounds(500));
	Score = {TEXT("MusTwinsLong"), -1, 1530};
	TestFalse(TEXT("nor before the first blade is known"), Score.Sounds(500));
	Score.From = 1000;
	TestFalse(TEXT("nor before it falls"), Score.Sounds(999));
	TestTrue(TEXT("it begins with the first blade"), Score.Sounds(1000));
	TestEqual(TEXT("at its beginning"), Score.Place(1000), 0);
	TestEqual(TEXT("and goes on with them"), Score.Place(1000 + 1530 + 90), 90);
	TestEqual(TEXT("on the blades"), Score.Ahead(1300, 300.0), 0);
	TestEqual(TEXT("ahead"), Score.Ahead(1300, 304.4), 4);
	TestEqual(TEXT("behind"), Score.Ahead(1300, 295.6), -4);
	TestEqual(TEXT("behind, across the start of the piece"), Score.Ahead(1000 + 1530 + 2, 1525.0), -7);
	TestEqual(TEXT("one string late is late, for the hands take turns over more than one"), Score.Ahead(1300, 300.0 - 170.0), -170);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxSignTest, "Hata.Fx.Sign", FxWatchFlags)
bool FHataFxSignTest::RunTest(const FString&)
{
	TestEqual(TEXT("it starts at the guard"), HataFx::Sign(0, 64, -1), 0.0f);
	TestEqual(TEXT("nobody has begun the blow yet: as long as the sign is"), HataFx::Sign(16, 64, -1), 0.25f);
	TestEqual(TEXT("in the wind-up it knows when the blade falls"), HataFx::Sign(24, 64, 40), 0.375f);
	TestEqual(TEXT("a sign that comes with the wind-up runs as fast as that"), HataFx::Sign(20, 64, 20), 0.5f);
	TestEqual(TEXT("it is at the point when it falls"), HataFx::Sign(64, 64, 0), 1.0f);
	TestTrue(TEXT("a sign that nobody follows up never gets quite there"), HataFx::Sign(300, 64, -1) < 1.0f);
	float Last = -1.0f;
	for (hata::Tick i = 0; i <= 64; ++i)                       // 24 ticks of sign, 40 of wind-up
	{
		const float Now = HataFx::Sign(i, 64, i < 24 ? -1 : 64 - i);
		TestTrue(TEXT("it never runs back"), Now > Last);
		Last = Now;
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxGuardTest, "Hata.Fx.Guard", FxWatchFlags)
bool FHataFxGuardTest::RunTest(const FString&)
{
	hata::Fighter Me;
	Me.def.parryWindow = 9;
	const auto Raise = [&Me](hata::Tick At, hata::Tick Window) { Me.phase = hata::Phase::Guard; Me.stanceSince = At; Me.parryTicks = Window; Me.phaseTick = 0; };
	FHataFxGuard Guard;
	Raise(100, 9);
	Guard.See(Me);
	TestFalse(TEXT("his own window is not a wide one"), Guard.Wide(Me.def.parryWindow));
	TestEqual(TEXT("two thirds of it are gone on the sixth tick"), Guard.Gone(6), 6.0f / 9.0f, 0.001f);
	Raise(200, 12);
	Guard.See(Me);
	Me.phaseTick = 10;
	Me.parryTicks = 10;                                        // what BoonEffects::Suffered leaves of it before the parry is shown
	Guard.See(Me);
	TestTrue(TEXT("a boon has made it longer, and that is remembered"), Guard.Wide(Me.def.parryWindow));
	TestEqual(TEXT("it is late by the window as it was"), Guard.Gone(7), 7.0f / 12.0f, 0.001f);
	TestTrue(TEXT("no parry is later than the whole of it"), Guard.Gone(20) <= 1.0f);
	TestFalse(TEXT("he has not been still"), Guard.bCalm);
	Guard.bStill = true;
	Raise(300, 15);
	Guard.See(Me);
	TestTrue(TEXT("this guard comes out of stillness"), Guard.bCalm);
	TestFalse(TEXT("and uses it up"), Guard.bStill);
	Me.phase = hata::Phase::Idle;
	Guard.bStill = true;
	Guard.See(Me);
	TestTrue(TEXT("only a guard uses it up"), Guard.bStill);
	Guard.bStill = false;
	Raise(330, 9);
	Guard.See(Me);
	TestFalse(TEXT("the next one does not"), Guard.bCalm);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxRopeTest, "Hata.Fx.Rope", FxWatchFlags)
bool FHataFxRopeTest::RunTest(const FString&)
{
	const FVector Hand(0.0, 0.0, 120.0), Knot(400.0, 0.0, 100.0);
	TestTrue(TEXT("it begins in his hand"), HataFx::Rope(Hand, Knot, 0.0f, 30.0f, 0.0f).Equals(Hand));
	TestTrue(TEXT("and ends at the loop"), HataFx::Rope(Hand, Knot, 1.0f, 30.0f, 0.0f).Equals(Knot));
	TestTrue(TEXT("in between it hangs"), FMath::IsNearlyEqual(HataFx::Rope(Hand, Knot, 0.5f, 30.0f, 0.0f).Z, 80.0, 0.01));
	TestTrue(TEXT("but not through the floor"), FMath::IsNearlyEqual(HataFx::Rope(Hand, Knot, 0.5f, 300.0f, 2.0f).Z, 2.0, 0.01));
	TestTrue(TEXT("and it is not lifted when an end lies below"), HataFx::Rope(Hand, FVector(400.0, 0.0, -50.0), 1.0f, 10.0f, 0.0f).Z < -49.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxGroundNews, "Hata.Fx.GroundNews", FxWatchFlags)
bool FHataFxGroundNews::RunTest(const FString&)
{
	{
		FFxStage S;
		S.Hazards.push_back(FxTestLane(4));
		for (int32 i = 0; i < 200; ++i)
		{
			S.Step();
		}
		TestEqual(TEXT("a lane: lit, final 18 ticks before the end of its warning, fires on the step after it"), S.All(), FString(TEXT("1 lit 0, 60 final 0, 79 fires 0")));
	}
	{
		FFxStage S;
		S.Hazards.push_back(FxTestLane(4));
		for (int32 i = 1; i <= 200; ++i)
		{
			S.Step(i % 7 == 0);
		}
		TestEqual(TEXT("a slow frame misses nothing and knows how late it is"), S.All(), FString(TEXT("7 lit 6, 63 final 3, 84 fires 5")));
	}
	{
		FFxStage S;
		S.Hazards.push_back(FxTestLane(4));
		for (int32 i = 0; i < 70; ++i)
		{
			S.Step();
		}
		S.Hazards.clear();                                     // its row was scattered
		for (int32 i = 0; i < 60; ++i)
		{
			S.Step();
		}
		TestEqual(TEXT("a lane that is taken away never fires"), S.All(), FString(TEXT("1 lit 0, 60 final 0")));
	}
	{
		FFxStage S;
		S.Hazards.push_back(FxTestLane(4));
		for (int32 i = 1; i <= 200; ++i)
		{
			S.Step(i < 70 || i > 110);
		}
		TestEqual(TEXT("one that fired and was gone between two looks is still told of"), S.All(), FString(TEXT("1 lit 0, 60 final 0, 111 fires 32")));
	}
	{
		FFxStage S;
		S.Hazards.push_back(FxTestCircle(9, 65, 1));
		S.Props.push_back(FxTestThing(3, hata::PropKind::Pot));
		S.Props[0].circle = 9;
		TArray<FHataFxNews> Last;
		for (int32 i = 0; i < 65; ++i)
		{
			S.Step();
		}
		++S.Now;
		S.Hazards.clear();                                     // it lasts one step, so nobody finds it in the list
		S.Props.clear();
		Last = S.Look();
		TestTrue(TEXT("the blast of a pot is told of once, as a blast"), Last.Num() == 1 && Last[0].Kind == EFxTold::CircleStrikes && Last[0].bBlast && Last[0].Late == 0);
		S.Step();
		TestEqual(TEXT("and that is all"), S.All(), FString(TEXT("1 circle 0, 1 landed 1, 66 strikes 0")));
	}
	{
		FFxStage S;
		S.Hazards.push_back(FxTestCircle(9, 0, 100));
		for (int32 i = 0; i < 30; ++i)
		{
			S.Step();
		}
		TestEqual(TEXT("fire that burns from the start was never announced"), S.All(), FString(TEXT("1 strikes 0")));
		S.Watch.Forget();
		S.Told.Reset();
		S.Look();
		TestEqual(TEXT("after Forget everything is new"), S.Told.Num(), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxThingNews, "Hata.Fx.ThingNews", FxWatchFlags)
bool FHataFxThingNews::RunTest(const FString&)
{
	{
		// A pot flies for 20 ticks, lies, is kicked, rolls on and lies again.
		FFxStage S;
		hata::Prop Pot = FxTestThing(1, hata::PropKind::Pot);
		Pot.position = {4.6f, 0.0f};
		Pot.velocity = {-12.0f, 0.0f};
		Pot.since = 8;
		Pot.by = 2;
		S.Props.push_back(Pot);
		S.Now = 10;
		const TArray<FHataFxNews> First = S.Look();
		TestTrue(TEXT("the throw is traced back to the hand"), First.Num() == 1 && First[0].Late == 2 && FMath::IsNearlyEqual(First[0].At.x, 5.0f, 0.001f));
		S.Step();
		S.Props[0].velocity = {};
		S.Step();
		S.Step();
		S.Props[0].velocity = {9.0f, 0.0f};
		S.Props[0].by = 0;
		S.Step();
		S.Props[0].velocity = {};
		S.Step();
		TestEqual(TEXT("thrown, landed, kicked; where it comes to rest makes no sound"), S.All(), FString(TEXT("10 thrown 2, 12 landed 0, 14 kicked 0")));
	}
	{
		FFxStage S;
		S.Props.push_back(FxTestThing(1, hata::PropKind::Keg));
		S.Props[0].def.hits = S.Props[0].hitsLeft = 1;
		S.Look();
		S.Props[0].circle = 5;
		S.Props[0].hitsLeft = 0;
		S.Step();
		S.Props.clear();
		S.Step();
		TestEqual(TEXT("a keg is lit once; its circle tells of the blast"), S.All(), FString(TEXT("1 keg 0")));
	}
	{
		FFxStage S;
		S.Props.push_back(FxTestThing(1, hata::PropKind::Cover));
		S.Props[0].def.hits = S.Props[0].hitsLeft = 6;
		S.Look();
		S.Props[0].hitsLeft = 4;                               // a volley
		S.Events = {{1, hata::WorldEventKind::PropHit, 2, 1, {}}, {1, hata::WorldEventKind::PropHit, 2, 1, {}}};
		S.Step();
		S.Step();
		S.Props.clear();
		S.Events = {{3, hata::WorldEventKind::PropBroken, 2, 1, {}}};
		S.Step();
		TestEqual(TEXT("a bundle is hit, then shot to pieces"), S.All(), FString(TEXT("1 hit 0, 3 broken 0")));
	}
	{
		FFxStage S;
		S.Props.push_back(FxTestThing(1, hata::PropKind::Rack));
		S.Props[0].def.posture = 40.0f;
		S.Look();
		S.Props[0].worn = 18.0f;
		S.Step();
		S.Props.clear();                                       // the frame of its event was missed
		S.Step();
		TestEqual(TEXT("a rack breaks even if its event was missed"), S.All(), FString(TEXT("1 hit 0, 2 broken 0")));
	}
	{
		FFxStage S;
		S.Props.push_back(FxTestThing(1, hata::PropKind::Cover));          // stone
		S.Look();
		S.Events = {{1, hata::WorldEventKind::PropHit, 2, 1, {3.0f, 1.0f}}};
		S.Step();
		S.Events = {{1, hata::WorldEventKind::PropHit, 2, 1, {3.0f, 1.0f}}};      // a frame without a step shows the same list again
		S.Look();
		S.Props.clear();
		S.Step();
		TestEqual(TEXT("a ball on stone is heard once, and stone that is taken away makes no sound"), S.All(), FString(TEXT("1 hit 0")));
	}
	{
		FFxStage S;
		S.Props.push_back(FxTestThing(1, hata::PropKind::Cover));
		S.Props[0].def.carrier = 7;
		S.Props[0].def.hits = S.Props[0].hitsLeft = 8;
		S.Look();
		S.Gone.Add(7);
		S.Props.clear();
		S.Step();
		TestEqual(TEXT("a shield falls with its bearer"), S.All(), FString(TEXT("1 fell 0")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxShelters, "Hata.Fx.Shelters", FxWatchFlags)
bool FHataFxShelters::RunTest(const FString&)
{
	// What is drawn as safe has to be safe: the strips are compared with the answer of the rules at many places in many rooms.
	FRandomStream Random(1573);
	int32 Asked = 0, Safe = 0, Wrong = 0;
	for (int32 Room = 0; Room < 60; ++Room)
	{
		hata::CombatWorld World;
		const int32 Count = Random.RandRange(0, 4);
		for (int32 i = 0; i < Count; ++i)
		{
			hata::PropDef Def;
			Def.kind = i == 3 ? hata::PropKind::Rack : hata::PropKind::Cover;        // a rack shelters nobody
			Def.at = {Random.FRandRange(-8.0f, 8.0f), Random.FRandRange(-4.0f, 4.0f)};
			Def.radius = Random.FRandRange(0.4f, 1.2f);
			World.AddProp(Def);
		}
		hata::HazardDef Lane;
		Lane.lane = true;
		const float Turn = Random.FRandRange(0.0f, 6.28f);
		Lane.from = {10.0f * FMath::Cos(Turn), 10.0f * FMath::Sin(Turn)};
		Lane.to = Lane.from * -1.0f;
		Lane.radius = 2.0f;
		const TArray<FVector4f> Strips = HataFx::Shelters(Lane, World.Props());
		const hata::Vec2 Way = Lane.to * 0.1f, Right = {Way.y, -Way.x};
		for (int32 k = 0; k < 400; ++k)
		{
			const float Along = Random.FRandRange(0.5f, 19.5f), Aside = Random.FRandRange(-1.95f, 1.95f);
			const hata::Vec2 At = Lane.from + Way * Along + Right * Aside;
			bool bDrawn = false, bClose = false;
			for (const FVector4f& Strip : Strips)
			{
				bDrawn |= Along > Strip.X && FMath::Abs(Aside - Strip.Y) <= Strip.Z;
				bClose |= FMath::Abs(FMath::Abs(Aside - Strip.Y) - Strip.Z) < 0.01f || FMath::Abs(Along - Strip.X) < 0.01f;
			}
			if (!bClose)
			{
				++Asked;
				Safe += bDrawn;
				Wrong += bDrawn == hata::Endangers(World, Lane, At, 0.35f);
			}
		}
	}
	TestTrue(TEXT("both answers occur"), Safe > 500 && Asked - Safe > 500);
	TestEqual(TEXT("the picture never contradicts the rules"), Wrong, 0);

	hata::HazardDef Circle;
	TestEqual(TEXT("nothing shelters from a circle"), HataFx::Shelters(Circle, {FxTestThing(1, hata::PropKind::Cover)}).Num(), 0);

	hata::Prop Wall = FxTestThing(1, hata::PropKind::Cover);
	Wall.position = {6.0f, 0.2f};
	Wall.def.radius = 0.7f;
	TestEqual(TEXT("a shot ends at a cover"), HataFx::Free({}, {1.0f, 0.0f}, 20.0f, {Wall}), 6.0f, 0.001f);
	TestEqual(TEXT("or flies past it"), HataFx::Free({0.0f, 2.0f}, {1.0f, 0.0f}, 20.0f, {Wall}), 20.0f, 0.001f);
	TestEqual(TEXT("not at the one that the gunner stands behind"), HataFx::Free({5.6f, 0.0f}, {1.0f, 0.0f}, 20.0f, {Wall}), 20.0f, 0.001f);
	TestEqual(TEXT("a pot leaves the hand and lands on the ground"), HataFx::Arc(0.0f, 6.0f) + HataFx::Arc(1.0f, 6.0f), 0.0f, 0.001f);
	TestTrue(TEXT("and is highest halfway"), HataFx::Arc(0.5f, 6.0f) > HataFx::Arc(0.3f, 6.0f) && HataFx::Arc(0.5f, 6.0f) > HataFx::Arc(0.7f, 6.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxEmbers, "Hata.Fx.Embers", FxWatchFlags)
bool FHataFxEmbers::RunTest(const FString&)
{
	// A camera of 90 degrees sees 13.5 m of height at 12 m, and twice as much at twice the distance.
	TestEqual(TEXT("a twentieth of the picture"), HataFx::Wide(1200.0f, 90.0f, 0.05f), 67.5f, 0.1f);
	TestEqual(TEXT("farther away"), HataFx::Wide(2400.0f, 90.0f, 0.05f), 135.0f, 0.1f);
	// The glows find their places on the meshes. A gun without its socket would burn in the air, a new pot with another fuse beside it.
	for (const TCHAR* Gun : {TEXT("SM_Teppo_A"), TEXT("SM_Tanzutsu_A"), TEXT("SM_Ozutsu_A")})
	{
		const UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Hata/Props/%s.%s"), Gun, Gun));
		for (const TCHAR* Socket : {TEXT("Pan"), TEXT("Muzzle")})
		{
			TestTrue(FString::Printf(TEXT("%s has %s"), Gun, Socket), Mesh && Mesh->FindSocket(Socket));
		}
	}
	const UStaticMesh* Pot = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Hata/Props/SM_FirePot_A.SM_FirePot_A"));
	TestEqual(TEXT("the fuse is the highest point of the pot"), Pot ? Pot->GetBoundingBox().Max.Z : 0.0, HataFx::FuseEnd.Z, 0.3);
	const UHataFxLibrary* Library = LoadObject<UHataFxLibrary>(nullptr, TEXT("/Game/Hata/Fx/DA_HataFx.DA_HataFx"));
	const TObjectPtr<UStaticMesh>* Flies = Library ? Library->Meshes.Find(TEXT("SM_FirePot_A")) : nullptr;
	TestTrue(TEXT("the pot that flies is the one in the hand"), Flies && *Flies == Pot);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxBed, "Hata.Fx.Bed", FxWatchFlags)
bool FHataFxBed::RunTest(const FString&)
{
	// A lane 20 m long and 4 m wide, far from the origin and turned by 30 degrees, measured where the director measures it
	const FVector Middle(-3100.0, 2400.0, 60.0), Way = FRotator(0.0, 30.0, 0.0).Vector(), Side(-Way.Y, Way.X, 0.0);
	const auto Lie = [&](double HalfWidth, TFunctionRef<double(double, double)> Height)
	{
		TArray<FVector> Ground;
		for (int32 i = 0; i < 33; ++i)
		{
			const FVector At = Middle + Way * (1000.0 * (i / 3) / 5.0 - 1000.0) + Side * (HalfWidth * (i % 3 - 1));
			Ground.Add(FVector(At.X, At.Y, Height(At.X, At.Y)));
		}
		return Ground;
	};
	const auto Above = [](const FVector4f& Bed, const FVector& At) { return float(At.Z) - (Bed.X + Bed.Y * float(At.X) + Bed.Z * float(At.Y)); };
	const FVector4f Flat = HataFx::Bed(Middle, Lie(190.0, [](double, double) { return 57.0; }));
	TestEqual(TEXT("level ground is level"), Above(Flat, FVector(-3900.0, 1900.0, 57.0)), 0.0f, 0.1f);
	TestTrue(TEXT("and colour does not reach the knee of a wall"), Flat.W < 30.0f);
	const auto Slope = [](double X, double Y) { return 60.0 + 0.05 * (X + 3100.0) - 0.03 * (Y - 2400.0); };
	const FVector4f Tilted = HataFx::Bed(Middle, Lie(190.0, Slope));
	const FVector End = Middle + Way * 1000.0 + Side * 190.0;
	TestEqual(TEXT("a slope is followed to its end"), Above(Tilted, FVector(End.X, End.Y, Slope(End.X, End.Y))), 0.0f, 0.5f);
	TestEqual(TEXT("and is no reason to climb"), Tilted.W, Flat.W, 0.5f);
	// A bank of 50 cm across the middle: no point of the ground may lie where the colour has gone.
	const auto Bank = [&](double X, double Y) { return 60.0 + (FMath::Abs((FVector(X, Y, 60.0) - Middle) | Way) < 250.0 ? 50.0 : 0.0); };
	const TArray<FVector> Banked = Lie(190.0, Bank);
	const FVector4f Over = HataFx::Bed(Middle, Banked);
	TestTrue(TEXT("the ground itself is never cut"), Algo::AllOf(Banked, [&](const FVector& At) { return Above(Over, At) <= Over.W - 20.0f; }));
	const TArray<FVector> Thin = Lie(28.0, Slope);                 // the aim of one gun
	const FVector4f Line = HataFx::Bed(Middle, Thin);
	TestTrue(TEXT("a thin line follows it as well"), Algo::AllOf(Thin, [&](const FVector& At) { return FMath::Abs(Above(Line, At)) < 2.0f; }));
	TestTrue(TEXT("where no ground is known nothing is cut"), HataFx::Bed(Middle, {}).W > 500.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxGroundMap, "Hata.Fx.GroundMap", FxWatchFlags)
bool FHataFxGroundMap::RunTest(const FString&)
{
	FString Text;
	hata::JsonValue Events;
	if (!TestTrue(TEXT("the event map is there"), FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/audio/events.json")))
		&& hata::ParseJson(HataUnits::ToStd(Text), Events).ok))
	{
		return false;
	}
	const hata::JsonValue* Cues = Events.Find("cues");
	const auto Known = [&](const char* Table, const char* Field, const char* Bus)
	{
		const hata::JsonValue* Row = Events.Find(Table);
		const std::string Name = Row ? Row->Str(Field, "") : "";
		const hata::JsonValue* Cue = Cues ? Cues->Find(Name) : nullptr;
		TestTrue(FString::Printf(TEXT("%hs.%hs is a sound on the bus %hs"), Table, Field, Bus), Cue && Cue->Str("bus", "") == Bus);
		return HataUnits::ToText(Name);
	};
	TSet<FString> Warnings = {Known("gun", "warn", "Warning"), Known("lane", "warn", "Warning"), Known("circle", "warn", "Warning")};
	const hata::JsonValue* Telegraphs = Events.Find("telegraph");
	for (const auto& [Name, Row] : Telegraphs->object)
	{
		const std::string Cue = Row.kind == hata::JsonValue::Kind::String ? Row.string : Row.Str("play", "");
		if (!Cue.empty())                                      // None has none
		{
			Warnings.Add(HataUnits::ToText(Cue));
		}
	}
	TestEqual(TEXT("nine warnings, each with a sound of its own"), Warnings.Num(), 9);
	Known("gun", "near", "Shot");
	Known("gun", "far", "Shot");
	Known("lane", "volley", "Shot");
	Known("lane", "volleyFar", "Shot");

	const hata::JsonValue* Calls = Events.Find("calls");
	TSet<FString> Counts;
	for (const char* Row : {"Low", "Mid", "High"})
	{
		const hata::JsonValue* Three = Calls ? Calls->Find(Row) : nullptr;
		for (int32 i = 0; Three && i < int32(Three->array.size()); ++i)
		{
			const hata::JsonValue* Cue = Cues->Find(Three->array[i].string);
			TestTrue(TEXT("a count is on the bus Call"), Cue && Cue->Str("bus", "") == "Call");
			Counts.Add(HataUnits::ToText(Three->array[i].string));
		}
	}
	TestEqual(TEXT("three counts for each of three rows, no two alike"), Counts.Num(), 9);
	return true;
}

#endif
