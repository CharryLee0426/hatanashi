// Hata.Ui.Signs: the page of the pause menu knows a sign as soon as it could be seen, and no other.
#include "HataUiSigns.h"
#include "HataUi.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataUiSignsTest, "Hata.Ui.Signs", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FHataUiSignsTest::RunTest(const FString&)
{
	using namespace HataUi;
	using HataSigns::Bit;
	const auto With = [](hata::Telegraph Kind, bool bBlockOnly, hata::Team Side)
	{
		hata::CombatWorld World;
		hata::FighterDef Def;
		Def.id = "somebody";
		hata::MoveDef Move;
		Move.id = "move_blow";
		Move.startup = 20;
		Move.telegraph = Kind;
		Move.blockOnly = bBlockOnly;
		Def.moves = {Move};
		const hata::FighterId Id = World.Add(Def, Side, {}, {1.0f, 0.0f});
		hata::Command Blow;
		Blow.kind = hata::CommandKind::Attack;
		Blow.direction = {1.0f, 0.0f};
		Blow.moveId = Move.id;
		World.Submit(Id, Blow);
		for (int32 I = 0; I < 3; ++I) { World.Step(true); }
		return HataSigns::In(World, false, false);
	};
	const TPair<hata::Telegraph, EHataSign> Kinds[] = {{hata::Telegraph::Normal, EHataSign::Normal}, {hata::Telegraph::Heavy, EHataSign::Heavy}, {hata::Telegraph::Unparryable, EHataSign::Unparryable},
		{hata::Telegraph::Undodgeable, EHataSign::Undodgeable}, {hata::Telegraph::Charge, EHataSign::Charge}, {hata::Telegraph::Projectile, EHataSign::Arrow}};
	for (const auto& [Kind, Sign] : Kinds)
	{
		TestEqual(FString::Printf(TEXT("a blow shows %s and nothing else"), HataSigns::Name(Sign)), With(Kind, false, hata::Team::Enemy), Bit(Sign));
	}
	TestEqual(TEXT("a ball is no arrow"), With(hata::Telegraph::Projectile, true, hata::Team::Enemy), Bit(EHataSign::Gun));
	TestEqual(TEXT("a blow without a mark teaches none"), With(hata::Telegraph::None, false, hata::Team::Enemy), 0u);
	TestEqual(TEXT("neither does his own"), With(hata::Telegraph::Heavy, false, hata::Team::Player), 0u);

	hata::CombatWorld World;
	hata::HazardDef Lane;
	Lane.lane = true;
	Lane.to = {10.0f, 0.0f};
	Lane.warn = 5;
	Lane.active = 5;
	Lane.damage = 10.0f;
	World.AddHazard(Lane);
	TestEqual(TEXT("a lane"), HataSigns::In(World, false, false), Bit(EHataSign::Lane));
	hata::HazardDef Fire = Lane;                                 // a boon of his own burns
	Fire.lane = false;
	Fire.harms = hata::Harms::Enemies;
	World.AddHazard(Fire);
	TestEqual(TEXT("what only harms the others is no warning"), HataSigns::In(World, false, false), Bit(EHataSign::Lane));
	Fire.harms = hata::Harms::All;
	World.AddHazard(Fire);
	TestEqual(TEXT("a circle beside it"), HataSigns::In(World, false, false), Bit(EHataSign::Lane) | Bit(EHataSign::Circle));
	for (int32 I = 0; I < 6; ++I) { World.Step(true); }
	TestEqual(TEXT("when it has gone off it warns no more"), HataSigns::In(World, false, false), 0u);
	hata::PropDef Bundle;
	Bundle.kind = hata::PropKind::Cover;
	Bundle.hits = 3;
	World.AddProp(Bundle);
	TestEqual(TEXT("a whole bundle shows no notches"), HataSigns::In(World, false, false), 0u);
	const_cast<hata::Prop&>(World.Props().back()).hitsLeft = 2;
	TestEqual(TEXT("one that was hit does"), HataSigns::In(World, false, false), Bit(EHataSign::Notches));
	TestEqual(TEXT("calls and rows come from outside"), HataSigns::In(World, true, true), Bit(EHataSign::Notches) | Bit(EHataSign::Call) | Bit(EHataSign::Rows));

	TestEqual(TEXT("a blade that is held up"), HataSigns::InWhatHeDoes(TEXT("duelist_held")), Bit(EHataSign::Held));
	TestEqual(TEXT("the scrape from behind"), HataSigns::InWhatHeDoes(TEXT("ambusher_scrape")), Bit(EHataSign::Scrape));
	TestEqual(TEXT("one who hides gives nothing away"), HataSigns::InWhatHeDoes(TEXT("ambusher_hide")), 0u);
	for (const TCHAR* State : {TEXT("grappler_level"), TEXT("grappler_fixed"), TEXT("grappler_hold")}) { TestEqual(TEXT("the fork"), HataSigns::InWhatHeDoes(State), Bit(EHataSign::Fork)); }
	TestEqual(TEXT("the bell"), HataSigns::InWhatHeDoes(TEXT("bell_run")), Bit(EHataSign::Bell));
	for (const TCHAR* State : {TEXT("monk_wide"), TEXT("monk_back")}) { TestEqual(TEXT("the blade that is laid flat"), HataSigns::InWhatHeDoes(State), Bit(EHataSign::Sweep)); }
	TestEqual(TEXT("his blow from above has the mark of a heavy one and no page of its own"), HataSigns::InWhatHeDoes(TEXT("monk_high")), 0u);
	TestEqual(TEXT("the drum that is heard"), HataSigns::InWhatHeDoes(TEXT("drum_on")), Bit(EHataSign::Drum));
	TestEqual(TEXT("a dead one is none"), HataSigns::InWhatHeDoes(TEXT("drum_dead")), 0u);
	{
		// A pole of his own, one that he has given up, and the banner of a field.
		hata::CombatWorld Camp;
		hata::PropDef Pole;
		Pole.kind = hata::PropKind::Banner;
		Pole.hits = 3;
		Pole.side = hata::Team::Player;
		Camp.AddProp(Pole);
		TestEqual(TEXT("his own pole"), HataSigns::In(Camp, false, false), Bit(EHataSign::Pole));
		const_cast<hata::Prop&>(Camp.Props().back()).given = true;
		TestEqual(TEXT("one that he has given up counts for nothing"), HataSigns::In(Camp, false, false), 0u);
		Camp.RaiseField(hata::FieldDef(), {3.0f, 0.0f});
		TestEqual(TEXT("the banner of the field is no pole of his"), HataSigns::In(Camp, false, false), Bit(EHataSign::Field));
	}
	TestEqual(TEXT("a man without a mechanic shows none"), HataSigns::InWhatHeDoes(FString()), 0u);
	{
		hata::MoveDef Rope;
		Rope.telegraph = hata::Telegraph::Projectile;
		Rope.slow = 120;
		TestTrue(TEXT("a rope is no arrow"), HataUiParts::ShotOf(Rope) == HataUiParts::EShot::Rope);
		Rope.blockOnly = true;
		TestTrue(TEXT("whatever no blade turns away is a ball"), HataUiParts::ShotOf(Rope) == HataUiParts::EShot::Ball);
		Rope.telegraph = hata::Telegraph::Unparryable;
		TestTrue(TEXT("and what does not fly is neither"), HataUiParts::ShotOf(Rope) == HataUiParts::EShot::Arrow);
	}

	hata::Profile Profile;
	TestEqual(TEXT("a new profile knows none"), HataSigns::Known(Profile), 0u);
	TSet<FString> Names;
	uint32 All = 0;
	for (int32 I = 0; I < static_cast<int32>(EHataSign::Count); ++I)
	{
		const EHataSign Sign = static_cast<EHataSign>(I);
		Profile.SetFlag(HataSigns::Flag(Sign));
		All |= Bit(Sign);
		TestEqual(TEXT("each flag adds its own"), HataSigns::Known(Profile), All);
		Names.Add(HataSigns::Name(Sign));
	}
	TestEqual(TEXT("each has a name of its own"), Names.Num(), static_cast<int32>(EHataSign::Count));
	// Two things that cost a life when the page keeps them to itself: the thin line is no lane but one man taking aim, and no guard holds in a lane.
	TestTrue(TEXT("the gun speaks of its line on the ground"), FString(HataSigns::Text(EHataSign::Gun)).Contains(TEXT("地上的细线")));
	TestTrue(TEXT("the lane says that it cannot be blocked"), FString(HataSigns::Text(EHataSign::Lane)).Contains(TEXT("挡不住")));
	// The monk: the mark says that no dodge helps, and it is his sign that says where to go. Of the drum: what still stops whoever hears it.
	TestTrue(TEXT("the flat blade says where to go"), FString(HataSigns::Text(EHataSign::Sweep)).Contains(TEXT("怀里")));
	TestTrue(TEXT("the drum says that a cut stops nobody"), FString(HataSigns::Text(EHataSign::Drum)).Contains(TEXT("不收手")));
	TestFalse(TEXT("and only the lane says so"), FString(HataSigns::Text(EHataSign::Gun)).Contains(TEXT("挡不住")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataUiPlacesTest, "Hata.Ui.Places", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FHataUiPlacesTest::RunTest(const FString&)
{
	using HataUi::HataUiParts::FreePlace;
	const FBox2f Itself(FVector2f(-30.0f, -26.0f), FVector2f(35.0f, 55.0f)), Room(FVector2f(40.0f, 200.0f), FVector2f(1880.0f, 700.0f));
	const auto Lies = [&Itself](const FVector2f& At, TConstArrayView<FBox2f> Boxes) { return Boxes.ContainsByPredicate([&](const FBox2f& Box) { return Itself.ShiftBy(At).ExpandBy(-0.1f).Intersect(Box); }); };
	const FVector2f Far(500.0f, 400.0f);
	TestTrue(TEXT("nothing in the way: where it wants to be"), FreePlace(Far, Itself, {}, Room) == TOptional<FVector2f>(Far));
	{
		// Two marks with a gap that is too narrow: out of the first one is into the second.
		const FBox2f Two[] = {FBox2f(FVector2f(700.0f, 280.0f), FVector2f(824.0f, 400.0f)), FBox2f(FVector2f(850.0f, 280.0f), FVector2f(974.0f, 400.0f))};
		const TOptional<FVector2f> Place = FreePlace(FVector2f(826.0f, 264.0f), Itself, Two, Room);
		TestTrue(TEXT("two marks side by side: above them and not between them"), Place.IsSet() && !Lies(Place.GetValue(), Two) && Place->Y < 264.0f && Place->X == 826.0f);
		const FBox2f Everywhere[] = {FBox2f(FVector2f(0.0f, 0.0f), FVector2f(1920.0f, 1080.0f))};
		TestFalse(TEXT("no room at all: nowhere"), FreePlace(Far, Itself, Everywhere, Room).IsSet());
	}
	FRandomStream Dice(11);
	int32 Moved = 0, Bad = 0, Farther = 0, Lost = 0;
	for (int32 Round = 0; Round < 1000; ++Round)
	{
		TArray<FBox2f> Boxes;
		for (int32 I = 0, Number = 1 + Dice.RandHelper(9); I < Number; ++I)
		{
			const FVector2f Corner(Dice.FRandRange(0.0f, 1800.0f), Dice.FRandRange(150.0f, 650.0f));
			Boxes.Add(FBox2f(Corner, Corner + FVector2f(Dice.FRandRange(40.0f, 420.0f), Dice.FRandRange(40.0f, 300.0f))));
		}
		const FVector2f At(Dice.FRandRange(Room.Min.X, Room.Max.X), Dice.FRandRange(Room.Min.Y, Room.Max.Y));
		const auto Way = [&At](const FVector2f& To) { return FMath::Abs(To.X - At.X) + 0.6f * FMath::Abs(To.Y - At.Y); };
		const TOptional<FVector2f> Place = FreePlace(At, Itself, Boxes, Room);
		Moved += Place.IsSet() && Place.GetValue() != At;
		Bad += Place.IsSet() && (Lies(Place.GetValue(), Boxes) || !Room.ExpandBy(0.01f).IsInside(Place.GetValue()));
		for (float X = Room.Min.X; X <= Room.Max.X; X += 10.0f)
		{
			for (float Y = Room.Min.Y; Y <= Room.Max.Y; Y += 10.0f)
			{
				const FVector2f Other(X, Y);
				if (Itself.ShiftBy(Other).Intersect(Boxes[0]) || Lies(Other, Boxes)) { continue; }
				if (!Place.IsSet()) { ++Lost; }
				else if (Way(Other) < Way(Place.GetValue()) - 0.3f) { ++Farther; }
			}
		}
	}
	TestTrue(FString::Printf(TEXT("it had to move often enough to say anything: %d times in 1000"), Moved), Moved > 150);
	AddInfo(FString::Printf(TEXT("moved %d times in 1000"), Moved));
	TestEqual(TEXT("it never lies on anything, nor out of its room"), Bad, 0);
	TestEqual(TEXT("there is no nearer place"), Farther, 0);
	TestEqual(TEXT("it finds one when there is one"), Lost, 0);
	return true;
}
#endif
