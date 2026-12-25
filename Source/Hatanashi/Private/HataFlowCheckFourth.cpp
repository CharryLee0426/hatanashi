// The fourth part of -HataFlowCheck: what came with chapter 4. The banner, the three goals, and the talks in which people move. In the middle of each the
// game is closed and opened again. A room is looked up by its goal; the talks are looked up by their lines, as in HataFlowStaging.
#include "HataFlowCheck.h"
#include "HataSmoke.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataRoomPerson.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using EFourthAsk = UHataFlow::EAsk;

namespace
{
	const hata::PointDef* PointCalled(const AHataArena* Arena, const char* Id, int Order = 0)
	{
		for (const hata::PointDef& Point : Arena->GoalPoints()) { if (Point.id == Id && Point.order == Order) { return &Point; } }
		return nullptr;
	}

	int32 SittingIn(const AHataArena* Arena)
	{
		int32 Count = 0;
		for (const hata::Fighter& F : Arena->World()->Fighters()) { Count += !Arena->World()->Seated(F.id).empty(); }
		return Count;
	}

	void PushPad(const FKey& Axis, float Way)
	{
		FSlateApplication::Get().OnControllerAnalog(Axis.GetFName(), FPlatformUserId::CreateFromInternalId(0), FInputDeviceId::CreateFromInternalId(0), Way);
	}
}

void UHataFlowCheck::PlanFourth()
{
	if (Session().Content().chapters.size() < 4)
	{
		return;
	}
	const hata::ChapterDef& Chapter = Session().Content().chapters[3];
	const std::string Fourth = Chapter.id;
	const auto With = [&Chapter](hata::EncounterKind Kind) { return RoomWith(Chapter, [Kind](const hata::RoomDef& Room) { return Room.encounter.kind == Kind; }); };
	const hata::RoomDef *Held = With(hata::EncounterKind::HoldBanner), *Taken = With(hata::EncounterKind::Seize), *Ferry = With(hata::EncounterKind::Rearguard);
	const auto Known = [&Chapter](const char* Id) { return RoomWith(Chapter, [Id](const hata::RoomDef& Room) { return Room.id == Id; }) != nullptr; };
	if (!Held || !Taken || !Ferry || !Known("room_ch4_name_tent") || !Known("room_ch4_night_meeting"))
	{
		Look(TEXT("the fourth chapter has its three goals and its two talks"), [] { return false; });
		return;
	}
	const auto Arena = [this] { return Flow().Arena(); };
	const auto Slay = [this](bool bOn) { Act([this, bOn] { bSlays = bOn; }); };
	const auto Goal = [this](const TCHAR* Start) { return [this, Start] { return Said.FindRef(TEXT("goals")).Contains(FString(TEXT("|")) + Start); }; };
	const auto Told = [this](const TCHAR* What, const TCHAR* Start) { return [this, What, Start] { const FString* Detail = Said.Find(What); return Detail && Detail->StartsWith(Start); }; };
	const auto AtLine = [this](const char* Id) { return [this, Id] { return LineNow() == Id; }; };
	const auto Into = [this, Fourth](const std::string& Room, int32 Depth, int32 Group = 0)
	{
		GoInto(Fourth, Room, Depth, {}, Group);
		Settle(FString::Printf(TEXT("he goes into %s at depth %d"), *HataUnits::ToText(Room), Depth), [this] { return Said.Contains(TEXT("room")); });
	};
	const auto Reload = [this](const FString& When)
	{
		CloseAndGoOn(When);
		Settle(TEXT("and has the game in his hands"), [] { return true; });
	};
	const auto NothingNew = [=, this](const FString& When)
	{
		Reload(When);
		Settle(TEXT("the room is open"), [this] { return Said.Contains(TEXT("open")); });
		Look(TEXT("and nobody tells it again"), [this] { return !Said.FindRef(TEXT("scene")).StartsWith(TEXT("room")); });
	};
	const auto Seven = [this] { Look(TEXT("never more than seven bodies"), [this] { return Most <= 6; }); };
	const auto GoTo = [this, Arena](const char* Name, double Aside)
	{
		Act([this, Arena, Name, Aside]
		{
			const hata::PointDef* Place = PointCalled(Arena(), Name);
			if (!Place) { Fail(FString::Printf(TEXT("there is no point %s"), UTF8_TO_TCHAR(Name))); return; }
			Arena()->PutPlayer(Arena()->OnGround(HataUnits::ToWorld(Place->at, Flow().Hero()->Feet().Z) + FVector(Aside, 0.0, 0.0)), 0.0);
		});
	};
	const auto Strike = [this](hata::Harms Whom, hata::Vec2 Spot)
	{
		hata::HazardDef Circle;
		Circle.from = Circle.to = Spot;
		Circle.active = 1;
		Circle.damage = 9999.0f;
		Circle.harms = Whom;
		Circle.cause = "check";
		const_cast<hata::CombatWorld*>(Flow().Arena()->World())->AddHazard(Circle);
	};
	const auto Dies = [this, Strike] { Strike(hata::Harms::Player, Flow().Arena()->PlayerState()->position); };
	const auto Wakes = [this](const FString& What)
	{
		Until(What, [this] { return Flow().Asking() == EFourthAsk::Death; });
		Act([this] { Health = 100.0f; Said.Reset(); });
		Tap(TEXT("he wakes at the ferry"), EKeys::Enter, [this] { return Said.Contains(TEXT("hub")); });
		Settle(TEXT("and can go on"), [] { return true; });
	};
	const auto Seen = [this](const TCHAR* Who) { return [this, Who] { return PersonHere(Who) != nullptr; }; };
	const auto Nowhere = [this](const TCHAR* Who) { return [this, Who] { return PersonHere(Who) == nullptr; }; };

	FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("-HataFlowCheckOnly="), Only);
	const auto Wanted = [Only](const TCHAR* Part) { return Only.IsEmpty() || Only == Part; };

	Act([this, Fourth]
	{
		Session().StartNewGame();
		hata::Profile& Profile = Session().Edit();
		Profile.rank = Session().FindChapter(Fourth)->startRank;
		Profile.runs = 9;
		for (const hata::ChapterDef& Before : Session().Content().chapters)
		{
			Profile.unlockedChapters.push_back(Before.id);
			if (Before.id == Fourth) { break; }
			Profile.SetFlag("flag_" + Before.id + "_cleared");
			hata::Profile::ChapterTime& Time = Profile.times.emplace_back();
			Time.id = Before.id;
			Time.cleared = true;
			Time.activeSeconds = 100.0;
		}
		Profile.run = hata::RunState();
		bSlays = false;
		Health = 100.0f;
		Flow().Seeds.clear();
		Said.Reset();
		Flow().Travel(UHataFlow::EPlace::Hub);
	});
	Settle(TEXT("the ferry before the fourth chapter"), [this] { return Said.Contains(TEXT("hub")); });

	// ---- His own banner has to stand ----
	const auto Pole = [Arena] { return Arena()->World()->BannerOf(Arena()->PlayerState()->id); };
	const auto Free = [this, Arena] { const hata::Fighter* Me = Arena()->PlayerState(); return Me && Me->phase == hata::Phase::Idle && Me->plant.wait == 0; };
	if (Wanted(TEXT("camp")))
	{
		Into(Held->id, 1);
		Look(TEXT("the goal runs and nothing is won yet"), [Arena] { return Arena()->Goal() && Arena()->GoalState().running && Arena()->GoalState().progress < 0.5f; });
		Tap(TEXT("he plants his banner with the key"), EKeys::R, [this] { return Said.Contains(TEXT("banner")) && Said[TEXT("banner")] == TEXT("planted"); });
		Until(TEXT("and it counts"), [Arena] { return Arena()->GoalState().progress > 0.1f; });
		Reload(TEXT("while it stands"));
		Look(TEXT("it stands nowhere, and the count begins again"), [Arena, Pole] { return !Pole() && Arena()->Goal() && Arena()->GoalState().running && Arena()->GoalState().progress < 0.05f; });
		Until(TEXT("he is free"), Free);
		Tap(TEXT("he plants it again"), EKeys::R, [this] { return Said.Contains(TEXT("banner")) && Said[TEXT("banner")] == TEXT("planted"); });
		Until(TEXT("the time is over"), Goal(TEXT("done")));
		Slay(true);
		Until(TEXT("the room is quiet"), [this] { return Said.Contains(TEXT("quiet")); });
		Slay(false);
		Settle(TEXT("and opens"), [this] { return Said.Contains(TEXT("open")); });
		Seven();
		NothingNew(TEXT("in the room he has won"));
		// One of them speaks to whoever comes in, every time, whatever has happened since. His voice needs a body.
		const TCHAR* const Clerk = TEXT("柊木");
		for (const char* Mark : {"flag_ch4_men", "flag_ch4_first_order", "flag_ch4_cleared"})
		{
			Act([this, Mark] { Session().Edit().SetFlag(Mark); });
			Into(Held->id, 1);
			Look(FString::Printf(TEXT("the clerk stands there with %s"), UTF8_TO_TCHAR(Mark)), Seen(Clerk));
		}
		Act([this] { for (const char* Flag : {"flag_ch4_first_order", "flag_ch4_cleared"}) { std::erase(Session().Edit().flags, Flag); } });
	}

	const auto ToTheDoors = [this, Arena]
	{
		for (const AHataMarker* Marker : Flow().Markers)
		{
			double MissedBy = 0.0;
			if (Marker && Marker->Kind == EHataMarker::Door) { Arena()->Ground().FindWay(Flow().Hero()->Feet(), Marker->GetActorLocation(), MissedBy); }
			if (MissedBy > 250.0) { return false; }
		}
		return true;
	};

	// ---- A banner that he takes from them ----
	if (Wanted(TEXT("red")))
	{
		const auto Plants = [=, this]
		{
			GoTo("banner", 60.0);
			Until(TEXT("he is free"), Free);
			Tap(TEXT("his own banner beside theirs"), EKeys::R, [this] { return Said.Contains(TEXT("banner")) && Said[TEXT("banner")] == TEXT("planted"); });
		};
		Into(Taken->id, 8);
		Plants();
		Until(TEXT("theirs is being won"), [Arena] { return Arena()->GoalState().progress > 0.1f; });
		Reload(TEXT("before it is his"));
		Look(TEXT("it is theirs again"), [Arena] { return Arena()->Goal() && Arena()->GoalState().running && Arena()->GoalState().progress < 0.05f; });
		Plants();
		// The blow lands in the very step in which the last tick would be counted.
		Until(TEXT("one step before it changes its owner"), [this, Arena, Dies]
		{
			const hata::EncounterState& State = Arena()->GoalState();
			if (State.progress <= 0.0f || State.left > 1) { return false; }
			Health = 0.0f;
			Dies();
			return true;
		});
		Until(TEXT("he falls"), [this] { return Said.Contains(TEXT("death")); });
		Look(TEXT("and the room is not won"), [this] { return !Said.Contains(TEXT("quiet")) && !Session().Profile().run.active; });
		Wakes(TEXT("his death is shown"));
		Into(Taken->id, 8);
		Plants();
		Until(TEXT("this time it is his"), Goal(TEXT("the banner is his")));
		Look(TEXT("the one beside it sits down, and the others go on fighting"), [this, Arena] { return !Said.Contains(TEXT("quiet")) && Arena()->LivingEnemies() > 0 && SittingIn(Arena()) == 1; });
		Slay(true);
		Until(TEXT("until they have fallen"), [this, Arena] { return Said.Contains(TEXT("quiet")) && Arena()->LivingEnemies() == 0 && SittingIn(Arena()) == 1; });
		Slay(false);
		Settle(TEXT("the room opens"), [this] { return Said.Contains(TEXT("open")); });
		Look(TEXT("and nobody who sits is in his way to the doors"), ToTheDoors);
		Seven();
		NothingNew(TEXT("beside the one who sits"));
		// Whoever sits down speaks for them, whatever he fights with; and when nobody has sat down, one of those who lie there.
		const auto ShowsOne = [this, Arena](bool bSits)
		{
			const HataShot::FSubject& Shown = Flow().ShotSeen;
			for (const hata::Fighter& F : Arena()->World()->Fighters())
			{
				const bool bFits = bSits ? !Arena()->World()->Seated(F.id).empty() : F.team == hata::Team::Enemy && F.phase == hata::Phase::Dead;
				if (bFits && Flow().Shot.IsValid() && Shown.Body == Arena()->BodyOf(F.id)) { return true; }
			}
			return false;
		};
		for (int32 Which = 0; Which <= static_cast<int32>(Taken->groups.size()); ++Which)
		{
			const bool bSits = Which < static_cast<int32>(Taken->groups.size());
			Act([this] { std::erase_if(Session().Edit().seenLines, [](const std::string& Line) { return Line.rfind("line_ch4_room_red_camp", 0) == 0; }); });
			Into(Taken->id, 8, bSits ? Which : 0);
			if (bSits)
			{
				Plants();
				Until(TEXT("their banner is his"), Goal(TEXT("the banner is his")));
			}
			Slay(true);
			Until(TEXT("somebody speaks when it is quiet"), AtLine("line_ch4_room_red_camp_01"));
			Slay(false);
			Idle(120);                                                                  // the last of them is still falling
			Look(FString::Printf(TEXT("and is seen, group %d, %s"), Which, bSits ? TEXT("sitting") : TEXT("lying")), [ShowsOne, bSits] { return ShowsOne(bSits); });
			Tap(TEXT("he is asked about it"), EKeys::Enter, AtLine("line_ch4_room_red_camp_02"));
			Look(TEXT("by somebody who is seen as well"), [this] { return Flow().ShotSeen.Body.Get() == Flow().Hero(); });
			Tap(TEXT("and when he answers"), EKeys::Enter, AtLine("line_ch4_room_red_camp_03"));
			Look(TEXT("the picture is his again"), [ShowsOne, bSits] { return ShowsOne(bSits); });
			Settle(TEXT("until he can go on"), [this] { return Said.Contains(TEXT("open")); });
		}
		// Somebody who knows him waits until the others have said why they hate him since that night. He has his word before the banner can be won, unless he has fallen by then.
		for (const bool bFalls : {false, true})
		{
			Act([this] { std::erase(Session().Edit().seenLines, "line_ch4_enter_red_camp_guns"); Session().Edit().SetFlag("flag_ch4_betrayed"); });
			GoInto(Fourth, Taken->id, 8, "risk_veteran");
			Until(TEXT("they shout at him, and one of them has something to say as well"), [this, Told]
			{
				return Told(TEXT("said"), TEXT("line_ch4_enter_red_camp_guns"))() && Flow().Asides.Num() == 1 && Flow().Asides[0].Scene == "veteran";
			});
			if (!bFalls)
			{
				Steps.Add({TEXT("he says it, four seconds later at the most"), Told(TEXT("said"), TEXT("line_ch4_veteran_")), 4 * 60});
				continue;
			}
			Act([Arena] { hata::Fighter& Knows = const_cast<hata::Fighter&>(*Arena()->World()->Find(Arena()->Veteran())); Knows.health = 0.0f; Knows.phase = hata::Phase::Dead; });
			Until(TEXT("the others come to the end of it"), [this] { return Flow().Asides.IsEmpty() && Flow().AsideFor <= 0.0f; });
			Look(TEXT("and whoever has fallen says nothing"), Told(TEXT("said"), TEXT("line_ch4_enter_red_camp_guns")));
		}
		Act([this] { std::erase(Session().Edit().flags, "flag_ch4_betrayed"); });
	}

	// ---- Who stays ----
	const auto Order = [=, this]
	{
		GoTo("boat", -120.0);
		Tap(TEXT("he says who stays"), EKeys::E, Goal(TEXT("the two stay")));
		Until(TEXT("both have come to their posts"), [Arena] { return Arena()->GoalState().mayLeave; });
	};
	const auto Stake = [this](int32 Both) { return [this, Both] { return Flow().AtStake.Num() == Both; }; };
	if (Wanted(TEXT("ferry")))
	{
		Into(Ferry->id, 9);
		Look(TEXT("six wait, and the two stand by the boat"), [this] { return Flow().Queue.Num() == 6 && Flow().Aboard.IsEmpty(); });
		Until(TEXT("he is asked who stays"), Goal(TEXT("who stays")));
		Steps.Add({TEXT("and can say it at once, while they still talk about it"), [this] { return Flow().Usable.ContainsByPredicate([](const UHataFlow::FSpot& Spot) { return Spot.Prompt == TEXT("谁留下"); }) && Flow().Asides.Num() > 1; }, 5});
		GoTo("boat", -120.0);
		Tap(TEXT("he does, in the first second"), EKeys::E, Goal(TEXT("the two stay")));
		Until(TEXT("then he says so himself"), Told(TEXT("said"), TEXT("line_ch4_order_04")));
		Until(TEXT("the first of the two answers"), Told(TEXT("said"), TEXT("line_ch4_ordered_01")));
		Until(TEXT("and the other, although somebody boards already"), Told(TEXT("said"), TEXT("line_ch4_ordered_02")));
		Until(TEXT("the first is on board"), Goal(TEXT("1 on board")));
		Reload(TEXT("when one of the six sits in the boat"));
		Look(TEXT("all six wait again"), [this] { return Flow().Queue.Num() == 6 && Flow().Aboard.IsEmpty(); });
		Order();
		Act([this, Dies] { Health = 0.0f; Dies(); });
		Wakes(TEXT("he dies after the order"));
		Look(TEXT("and has not given any order yet, for those who tell it"), [this] { return !Session().Profile().HasFlag("flag_ch4_first_order") && !Session().Profile().HasFlag("flag_ch4_left_first"); });

		Into(Ferry->id, 9);
		Order();
		Slay(true);
		Until(TEXT("all six are on board"), Goal(TEXT("done well")));
		Slay(false);
		Until(TEXT("the boat has left with them"), [this] { return Flow().Queue.IsEmpty() && Flow().Aboard.Num() == 6 && Flow().bBoatLeaves; });
		Until(TEXT("the two are found by the stake"), [this, Stake] { return Stake(2)() && !LineNow().empty() && Darkness() < 0.02f; });
		Look(TEXT("nobody of them stands there as well"), [this, Arena]
		{
			for (const auto& [Id, Body] : Arena()->AllBodies()) { if (Arena()->World()->Find(Id)->team == hata::Team::Player && Body.Get() != Flow().Hero() && !Body->IsHidden()) { return false; } }
			return true;
		});
		Settle(TEXT("the room opens"), [this] { return Said.Contains(TEXT("open")); });
		Seven();
		NothingNew(TEXT("beside the two"));
		Look(TEXT("they still lie there, and there is no boat"), [this, Stake] { return Stake(2)() && Flow().Queue.IsEmpty() && Flow().Aboard.IsEmpty(); });

		// The same for whoever goes first.
		Act([this] { for (const char* Flag : {"flag_ch4_first_order", "flag_ch4_boat_full"}) { std::erase(Session().Edit().flags, Flag); } });
		Into(Ferry->id, 9);
		Order();
		Until(TEXT("the same key now takes him on board"), [this] { return Flow().SpotInReach() != nullptr; });
		Tap(TEXT("he goes before the others"), EKeys::E, Goal(TEXT("he goes on board")));
		Until(TEXT("the man at the pole says it over black"), [this] { return !LineNow().empty() && Darkness() > 0.99f; });
		Until(TEXT("then he stands by the stake"), [this, Stake] { if (Flow().Asking() == EFourthAsk::Dialogue) { HearOut(); } return Stake(2)() && Darkness() < 0.02f; });
		Settle(TEXT("the room opens"), [this] { return Said.Contains(TEXT("open")); });
		Look(TEXT("with nothing to choose from"), [this] { return Session().Director().Offers().empty(); });
		NothingNew(TEXT("after he has gone first"));
		Look(TEXT("they lie there"), Stake(2));
	}

	// ---- Behind the curtain ----
	const TCHAR* const Lord = TEXT("绯垣");
	if (Wanted(TEXT("tent")))
	{
		Into("room_ch4_name_tent", 3);
		const auto Ladles = [Arena](int32 Wanted)
		{
			return [Arena, Wanted]
			{
				int32 Count = 0;
				for (const auto& [Id, Body] : Arena()->AllBodies()) { Count += Body.IsValid() && Body->DefId.EndsWith(TEXT("red_ladle")); }
				return Count == Wanted;
			};
		};
		// What is stuck in his belt one sees from behind. The first of the red ones is he, or stands where he stood.
		const auto FromBehind = [this, Arena](const TCHAR* What)
		{
			Act([this, Arena]
			{
				for (const hata::Fighter& Man : Arena()->World()->Fighters())
				{
					const AHataFighter* Body = Man.team == hata::Team::Enemy ? Arena()->BodyOf(Man.id) : nullptr;
					if (!Body || !Body->DefId.StartsWith(TEXT("enemy_red_"))) { continue; }
					Arena()->PutPlayer(Arena()->OnGround(HataUnits::ToWorld(Man.position + Man.facing * -1.3f, Flow().Hero()->Feet().Z)), HataUnits::ToRotation(Man.facing).Yaw + 14.0);
					return;
				}
			});
			Idle(3);
			Look(What, [Arena] { return Arena()->LivingEnemies() > 0; });
		};
		FromBehind(TEXT("a ladle in the belt of one of them"));
		Look(TEXT("her son is one of them"), Ladles(1));
		Look(TEXT("she sits there, and he has not come yet"), [this, Lord] { return PersonHere(TEXT("绣旗的女人")) != nullptr && PersonHere(Lord) == nullptr; });
		Slay(true);
		Until(TEXT("she speaks when it is quiet"), AtLine("line_ch4_room_tent_01"));
		Slay(false);
		Tap(TEXT("he holds the cloth for her"), EKeys::Enter, [this, AtLine] { return AtLine("line_ch4_room_tent_09")() && Flow().Hero()->Visual->AtRest() && FVector::Dist2D(Flow().Hero()->Feet(), PersonHere(TEXT("绣旗的女人"))->Feet()) < 240.0; });
		Tap(TEXT("up to her last stitch"), EKeys::Enter, AtLine("line_ch4_room_tent_12"));
		Look(TEXT("nobody else is in the tent"), Nowhere(Lord));
		Tap(TEXT("then he is there"), EKeys::Enter, [AtLine, Seen, Lord] { return AtLine("line_ch4_room_tent_13")() && Seen(Lord)(); });
		Look(TEXT("and she has not gone"), Seen(TEXT("绣旗的女人")));
		Settle(TEXT("the room opens"), [this] { return Said.Contains(TEXT("open")); });
		NothingNew(TEXT("in the tent"));
		Look(TEXT("he does not come again, and she sews"), [this, Lord] { return PersonHere(TEXT("绣旗的女人")) != nullptr && PersonHere(Lord) == nullptr; });
		Into("room_ch4_name_tent", 3);
		Look(TEXT("nor the next time"), Nowhere(Lord));
		FromBehind(TEXT("whoever stands in front of the tent now"));
		Look(TEXT("is not her son: his name is sewn on"), Ladles(0));
	}

	// ---- Broken off by a shot ----
	if (Wanted(TEXT("meeting")))
	{
		const auto Hidden = [this, Arena](bool bOn)
		{
			for (const auto& [Id, Body] : Arena()->AllBodies()) { if (Arena()->World()->Find(Id)->team == hata::Team::Enemy && Body->IsHidden() != bOn) { return false; } }
			return Arena()->LivingEnemies() > 0;
		};
		// The map shows his own banner. It is there or on his back, and never both.
		const auto Leans = [this, Arena](bool bOn) { return Flow().Leaning.IsValid() && Flow().Leaning->IsHidden() != bOn && Arena()->PlayerState()->def.canPlant != bOn; };
		GoInto(Fourth, "room_ch4_night_meeting", 6);
		Until(TEXT("the two talk before anybody fights"), [this, AtLine, Arena] { return AtLine("line_ch4_meeting_01")() && Darkness() < 0.02f && Arena()->StepsDone() == 0; });
		Look(TEXT("he sits there, and nobody else can be seen"), [Seen, Lord, Hidden] { return Seen(Lord)() && Hidden(true); });
		Look(TEXT("his banner leans at the door"), [Leans] { return Leans(true); });
		Tap(TEXT("they go on"), EKeys::Enter, AtLine("line_ch4_meeting_14"));
		CloseAndGoOn(TEXT("in the middle of it"));
		Until(TEXT("they talk again, from the first line"), [this, AtLine, Seen, Lord] { return AtLine("line_ch4_meeting_01")() && Seen(Lord)(); });
		Tap(TEXT("up to the last line, that nobody waits for"), EKeys::Enter, Told(TEXT("said"), TEXT("line_ch4_meeting_20")));
		Tap(TEXT("he opens the menu before the shot"), EKeys::Escape, [this] { return Flow().Asking() == EFourthAsk::Pause; });
		Look(TEXT("and it does not count as heard"), [this] { return !Said.Contains(TEXT("broken off")) && !Session().Profile().HasFlag("flag_ch4_shot"); });
		CloseAndGoOn(TEXT("between the last line and the shot"));
		Until(TEXT("they talk once more, from the first line"), [this, AtLine, Seen, Lord] { return AtLine("line_ch4_meeting_01")() && Seen(Lord)(); });
		Tap(TEXT("up to the last line but one"), EKeys::Enter, AtLine("line_ch4_meeting_19"));
		Act([this] { Said.Reset(); });
		Tap(TEXT("the last one nobody waits for"), EKeys::Enter, Told(TEXT("said"), TEXT("line_ch4_meeting_20")));
		Look(TEXT("and still nobody is seen"), [Hidden] { return Hidden(true); });
		Until(TEXT("a shot from behind him"), [this] { return Said.Contains(TEXT("broken off")) && Said.FindRef(TEXT("heard")) == TEXT("GunBehind"); });
		Until(TEXT("the lord asks whose gun that was"), Told(TEXT("said"), TEXT("line_ch4_enter_meeting_01")));
		Look(TEXT("and nobody fights while he speaks"), [Hidden, Arena] { return Hidden(true) && Arena()->StepsDone() == 0; });
		Until(TEXT("and goes"), Told(TEXT("goes"), Lord));
		Until(TEXT("then they come, and the fight has begun"), [this, Hidden] { return Said.Contains(TEXT("they come")) && Playing() && Hidden(false); });
		Look(TEXT("he has taken his banner"), [Leans] { return Leans(false); });
		Until(TEXT("over the wall"), [this, Lord] { return Flow().Walkers.IsEmpty() && PersonHere(Lord) == nullptr; });
		Reload(TEXT("in the fight that followed"));
		Look(TEXT("he does not sit there any more, and nobody hides"), [this, Lord, Hidden] { return PersonHere(Lord) == nullptr && !Said.Contains(TEXT("scene")) && Hidden(false); });
		Slay(true);
		Until(TEXT("all of them have fallen"), [this] { return Said.Contains(TEXT("quiet")); });
		Slay(false);
		Until(TEXT("one of them still speaks"), AtLine("line_ch4_room_meeting_01"));
		Tap(TEXT("he turns round"), EKeys::Enter, [this, AtLine] { return AtLine("line_ch4_room_meeting_08")() && Said.Contains(TEXT("looks at")); });
		Look(TEXT("his banner leans in the light, and is what one sees"), [this, Leans] { return Leans(true) && !Flow().ShotSeen.Body.IsValid() && FVector::Dist(Flow().ShotSeen.Thing, Flow().Leaning->GetActorLocation()) < 250.0; });
		Idle(60);
		Settle(TEXT("the room opens"), [this] { return Said.Contains(TEXT("open")); });
		Look(TEXT("he does not leave his banner behind"), [Leans] { return Leans(false); });
		Seven();
		NothingNew(TEXT("by the cold fire"));
		Look(TEXT("he has his banner"), [Leans] { return Leans(false); });
		Into("room_ch4_night_meeting", 6);
		Look(TEXT("the next time the place by the fire is empty"), Nowhere(Lord));
		// Skipped from the first word on.
		Act([this] { for (const char* Flag : {"flag_ch4_shot", "flag_ch4_betrayed"}) { std::erase(Session().Edit().flags, Flag); } Session().Edit().seenLines.clear(); });
		GoInto(Fourth, "room_ch4_night_meeting", 6);
		Until(TEXT("once more from the beginning"), AtLine("line_ch4_meeting_01"));
		Until(TEXT("whoever skips it hears the last line as well"), [this, Told]
		{
			HoldKey(EKeys::Escape, Flow().Asking() == EFourthAsk::Dialogue);
			return Told(TEXT("said"), TEXT("line_ch4_meeting_20"))() && Flow().Asking() != EFourthAsk::Dialogue;
		});
		Tap(TEXT("he looks at the menu"), EKeys::Escape, [this] { return Flow().Asking() == EFourthAsk::Pause; });
		Idle(180);
		Look(TEXT("and meanwhile nobody shoots"), [this, Hidden] { return !Said.Contains(TEXT("broken off")) && Hidden(true) && Flow().Asking() == EFourthAsk::Pause; });
		Tap(TEXT("he goes on, and there is the shot"), EKeys::Escape, [this, Hidden] { return Said.Contains(TEXT("broken off")) && Hidden(false) && Playing(); });
		Until(TEXT("and he goes as well"), Told(TEXT("goes"), Lord));
	}

	// ---- All the others, with everybody who can be met there ----
	if (Wanted(TEXT("rooms")))
	{
		for (const hata::RoomDef& Room : Chapter.rooms)
		{
			if (Room.encounter.kind != hata::EncounterKind::None || Room.kind == hata::RoomKind::Boss || Room.id == "room_ch4_name_tent" || Room.id == "room_ch4_night_meeting") { continue; }
			for (int32 Group = 0; Group < FMath::Max(1, static_cast<int32>(Room.groups.size())); ++Group)
			{
				Into(Room.id, Room.depthMin, Group);
				Slay(true);
				Until(TEXT("it is quiet"), [this] { return Said.Contains(TEXT("quiet")); });
				Slay(false);
				Settle(TEXT("and open"), [this] { return Said.Contains(TEXT("open")); });
				Look(TEXT("he can go to every door"), ToTheDoors);
				Seven();
			}
		}
		// Whoever speaks when it is quiet has fought there, whatever the group: he lies in the picture as often as he speaks.
		struct FSpeaks { const char* Room; const char* Talk; const char* Enemy; const TCHAR* Voice; };
		for (const FSpeaks& One : {FSpeaks{"room_ch4_red_ridge", "line_ch4_room_ridge_0", "enemy_monk", TEXT("薙刀僧")}, FSpeaks{"room_ch4_fallen_camp", "line_ch4_room_fallen_0", "enemy_drummer", TEXT("鼓手")},
			FSpeaks{"room_ch4_burnt_granary", "line_ch4_room_granary_jar_", "enemy_bomber", TEXT("焙烙手")}, FSpeaks{"room_ch4_red_guard", "line_ch4_room_guard_0", "enemy_drummer", TEXT("鼓手")}})
		{
			const hata::RoomDef* Room = RoomWith(Chapter, [&One](const hata::RoomDef& There) { return There.id == One.Room; });
			for (int32 Group = 0; Room && Group < static_cast<int32>(Room->groups.size()); ++Group)
			{
				Act([this, One] { std::erase_if(Session().Edit().seenLines, [One](const std::string& Line) { return Line.starts_with(One.Talk); }); Session().Edit().deaths = FMath::Max(Session().Edit().deaths, 1); });
				Into(One.Room, Room->depthMin, Group);
				Slay(true);
				Until(FString::Printf(TEXT("%s speaks, group %d"), One.Voice, Group), [this, One] { return LineNow().starts_with(One.Talk); });
				Slay(false);
				Idle(120);
				const auto Lies = [this, Arena, One]
				{
					const HataShot::FSubject& Shown = Flow().ShotSeen;
					if (!Flow().Shot.IsValid() || HataUnits::ToText(Flow().Spoken[Flow().SpokenNow]->speaker) != One.Voice) { return false; }
					for (const hata::Fighter& F : Arena()->World()->Fighters()) { if (F.def.id == One.Enemy && Shown.Body == Arena()->BodyOf(F.id)) { return true; } }
					return false;
				};
				Tap(TEXT("he is seen in a later line of his"), EKeys::Enter, [this, Lies] { return Flow().SpokenNow > 0 && Lies(); });
				Settle(TEXT("until he can go on"), [this] { return Said.Contains(TEXT("open")); });
			}
		}
	}

	// ---- The view while he is locked on, and just after it ----
	if (Wanted(TEXT("view")) && Known("room_ch4_red_ridge"))
	{
		// Nobody moves. One stands close before him, one 30 degrees to the left of that one and one 40 degrees to the right.
		const auto Foe = [Arena](int32 Which) -> AHataFighter*
		{
			for (const hata::Fighter& F : Arena()->World()->Fighters()) { if (F.team == hata::Team::Enemy && Which-- == 0) { return Arena()->BodyOf(F.id); } }
			return nullptr;
		};
		const auto Turned = [this] { return FRotator::NormalizeAxis(Flow().Hero()->GetControlRotation().Yaw); };
		const auto Beside = [=, this](const TCHAR* What)
		{
			Act([this, Foe] { Flow().Hero()->LockOn(Foe(0)); Since = Seconds(); });
			Until(What, [this] { return Seconds() > Since + 2.5 && Flow().Hero()->LockShift > 24.0; });
		};
		Into("room_ch4_red_ridge", 1, 1);
		Act([this, Arena, Foe]
		{
			Arena()->Hold(true);
			const FVector Feet = Flow().Hero()->Feet();
			const double Ahead[] = {120.0, 220.0, 220.0}, Aside[] = {0.0, -30.0, 40.0};
			for (int32 i = 0; i < 3; ++i)
			{
				if (!Foe(i)) { Fail(TEXT("there are not three of them")); return; }
				Arena()->SetDown(Foe(i)->CoreId, {Feet + FRotator(0.0, Aside[i], 0.0).RotateVector(FVector(Ahead[i], 0.0, 0.0)), Feet.Z}, 180.0);
			}
		});
		for (const int32 Side : {1, -1})
		{
			Beside(TEXT("the camera has gone round to one side of the man before him"));
			Until(Side > 0 ? TEXT("a flick to the right finds the one who stands to the right of that man") : TEXT("and one to the left the one on the left"), [this, Foe, Side]
			{
				const AHataFighter* Now = Flow().Hero()->LockTarget();
				PushPad(EKeys::Gamepad_RightX, Now == Foe(0) ? static_cast<float>(Side) : 0.0f);
				if (Now != Foe(0) && Now != Foe(Side > 0 ? 2 : 1)) { Fail(TEXT("the lock has gone to the wrong man")); }
				return Now != Foe(0);
			});
			Act([] { PushPad(EKeys::Gamepad_RightX, 0.0f); });
			Idle(30);
		}
		Beside(TEXT("the camera stands beside him again"));
		Act([this, Turned] { Flow().Hero()->LockOn(nullptr); Swung = Turned(); });
		Idle(90);
		Look(TEXT("he is free, his hands are still, and the view as well"), [this, Turned] { return !Flow().Hero()->LockTarget() && FMath::Abs(FMath::FindDeltaAngleDegrees(Swung, Turned())) < 0.5; });
		Beside(TEXT("and beside him once more"));
		Act([] { PushPad(EKeys::Gamepad_LeftY, 1.0f); });
		Until(TEXT("he pushes forward"), [this] { PushPad(EKeys::Gamepad_LeftY, 1.0f); return Flow().Hero()->Stick.Size() > 0.5; });
		Act([this, Turned] { Flow().Hero()->LockOn(nullptr); Swung = Turned(); Went = FRotator::NormalizeAxis(Flow().Hero()->StickYaw()); });
		Until(TEXT("he is free, walks on where he walked, and the view comes round to it slowly"), [this, Turned]
		{
			PushPad(EKeys::Gamepad_LeftY, 1.0f);
			const double Now = Turned(), Step = FMath::Abs(FMath::FindDeltaAngleDegrees(Swung, Now)), Off = FMath::Abs(FMath::FindDeltaAngleDegrees(Went, Flow().Hero()->StickYaw()));
			if (Step * Fps > 31.0 || Off > 0.5) { Fail(FString::Printf(TEXT("the view turns by %.0f degrees a second, his way has turned by %.1f"), Step * Fps, Off)); }
			Swung = Now;
			return FMath::IsNearlyZero(Flow().Hero()->LockShift);
		});
		Act([Arena] { PushPad(EKeys::Gamepad_LeftY, 0.0f); Arena()->Hold(false); });
	}

	// ---- The field with the banner ----
	if (Wanted(TEXT("field")))
	{
		const auto Man = [Arena](int32 Which) { return Arena()->MenOfTheField()[Which]; };
		const auto Chief = [Arena] { return Arena()->BossBodies()[0]; };
		const auto Hurt = [this, Arena](float Share) { Act([Arena, Share] { if (const hata::Fighter* Boss = Arena()->BossStands()) { const_cast<hata::Fighter*>(Boss)->health = Boss->def.maxHealth * Share; } }); };
		Into(Held->id, 1);
		Act([this] { Said.Reset(); Flow().SkipToBoss(); });
		Until(TEXT("he speaks before he fights"), [this, AtLine, Arena] { return AtLine("line_ch4_higaki_meet_01")() && Darkness() < 0.02f && Arena()->StepsDone() == 0; });
		Look(TEXT("by his horse, with his back to whoever comes"), [this, Arena, Chief]
		{
			const AHataFighter* Body = Arena()->BodyOf(Chief());
			return Arena()->IsStaged(Chief()) && FVector::DotProduct(Body->GetActorForwardVector(), (Flow().Hero()->Feet() - Body->Feet()).GetSafeNormal2D()) < -0.7;
		});
		Tap(TEXT("one of his men binds up his arm"), EKeys::Enter, [this, AtLine, Arena, Man] { return AtLine("line_ch4_higaki_meet_03")() && Arena()->IsStaged(Man(0)) && FVector::Dist2D(Arena()->BodyOf(Man(0))->Feet(), Flow().Hero()->Feet()) < 110.0; });
		Tap(TEXT("then both go where they belong"), EKeys::Enter, [this, AtLine, Arena, Man, Chief] { return AtLine("line_ch4_higaki_meet_10")() && !Arena()->IsStaged(Man(0)) && !Arena()->IsStaged(Chief()); });
		Settle(TEXT("he fights"), [Arena] { return Arena()->StepsDone() > 0 && Arena()->MenOfTheField().Num() == 4; });
		Look(TEXT("and the four sit"), [Arena] { return SittingIn(Arena()) == 4; });
		Hurt(0.6f);
		Until(TEXT("the first phase is over"), Told(TEXT("phase"), TEXT("1 is over")));
		Until(TEXT("it goes on"), [this] { return Playing(); });
		Reload(TEXT("in the second phase"));
		Look(TEXT("he does not squat by his horse again when they have met"), [this, Arena, Chief] { return !Arena()->IsStaged(Chief()) && Arena()->BossStands() && Arena()->BossStands()->health == Arena()->BossStands()->def.maxHealth; });
		Look(TEXT("never more than six bodies with him"), [Arena] { return Arena()->BodiesNow() <= 6; });

		// The banner of the field changes its owner in the step that comes: he stands by it and needs one tick more.
		const auto Field = [Arena] { return const_cast<hata::FieldState*>(Arena()->World()->Field()); };
		const auto OnHisSide = [Arena, Man]
		{
			int32 Count = 0;
			for (int32 i = 0; i < 4; ++i) { const hata::Fighter* One = Arena()->World()->Find(Man(i)); Count += One->team == hata::Team::Player && !One->seated; }
			return Count;
		};
		const auto InOneStep = [=, this](const TCHAR* What, const TFunction<void()>& Do)
		{
			Until(What, [this, Arena, Field, Do]
			{
				hata::Fighter* Me = const_cast<hata::Fighter*>(Arena()->PlayerState());
				hata::FieldState* Banner = Field();
				if (!Banner || !Banner->prop || !Banner->open || Banner->owner == hata::FieldOwner::Player || !hata::InFight(*Me) || Me->phase != hata::Phase::Idle) { return false; }
				if (hata::Length(Me->position - Banner->at) > Banner->def.radius)
				{
					Arena()->PutPlayer(Arena()->OnGround(HataUnits::ToWorld(Banner->at, Flow().Hero()->Feet().Z) - FVector(90.0, 0.0, 0.0)), 0.0);
					return false;
				}
				Me->unhurt = FMath::Max(Me->unhurt, Banner->def.quiet);
				Banner->progress = Banner->def.ticks - 1;
				Do();
				Said.Remove(TEXT("field"));
				return true;
			});
		};
		InOneStep(TEXT("one step more, and he is struck in that one"), [this, Dies] { Health = 0.0f; Dies(); });
		Until(TEXT("the banner is his and he falls, both in one step"), [this, Field] { return Said.Contains(TEXT("death")) && Field()->owner == hata::FieldOwner::Player; });
		Look(TEXT("and nobody tells a dead man that it is his"), [this] { return !Said.Contains(TEXT("field")) && !Said.Contains(TEXT("boss down")) && !Session().Profile().run.active; });
		Idle(30);
		Look(TEXT("his fall is seen, the picture does not stand still"), [Arena] { return !Arena()->Holding(); });
		Wakes(TEXT("then the death screen, although four rise for him"));
		Look(TEXT("and he is no general"), [this, Fourth] { return !Session().Cleared(Fourth) && Session().Profile().rank != hata::Rank::Taisho; });

		Into(Held->id, 1);
		Act([this] { Said.Reset(); Flow().SkipToBoss(); });
		Settle(TEXT("he goes there again"), [Arena] { return Arena()->Boss() && Arena()->StepsDone() > 0; });
		Look(TEXT("the banner is nobody's once more, and four sit"), [Arena, Field] { return Field()->owner == hata::FieldOwner::Nobody && SittingIn(Arena()) == 4; });
		InOneStep(TEXT("one step more"), [] {});
		Until(TEXT("now it is his"), Told(TEXT("field"), TEXT("player")));
		Until(TEXT("and all four rise for him"), [OnHisSide] { return OnHisSide() == 4; });
		Until(TEXT("each has struck off his red hat, and it lies there"), [Arena, Man]
		{
			int32 Down = 0;
			for (int32 i = 0; i < 4; ++i) { const AHataFighter* Body = Arena()->BodyOf(Man(i)); Down += Body && Body->Visual->HatLies(); }
			return Down == 4;
		});
		Hurt(0.6f);
		Until(TEXT("then Higaki takes it back"), Told(TEXT("field"), TEXT("enemy")));
		Look(TEXT("and nobody fights for him any more"), [Arena, Field, OnHisSide] { return Field()->owner == hata::FieldOwner::Enemy && OnHisSide() == 0; });
		// The last of the three blows at the pole.
		Until(TEXT("he has planted it, and it is cut down"), [this, Arena, Field, Told, Chief]
		{
			if (Told(TEXT("aside"), TEXT("field_fallen"))()) { return true; }
			hata::CombatWorld* Rules = const_cast<hata::CombatWorld*>(Arena()->World());
			const hata::Fighter* Me = Arena()->PlayerState();
			hata::Prop* Pole = const_cast<hata::Prop*>(Rules->FindProp(Field()->prop));
			if (!Pole || Field()->owner != hata::FieldOwner::Enemy || Me->phase != hata::Phase::Idle) { return false; }
			Pole->hitsLeft = 1;
			const hata::Vec2 Away = hata::Normalized(Pole->position - Rules->Find(Chief())->position);
			Arena()->PutPlayer(Arena()->OnGround(HataUnits::ToWorld(Pole->position + Away * 1.2f, Flow().Hero()->Feet().Z)), HataUnits::ToRotation(Away * -1.0f).Yaw);
			Rules->Submit(Me->id, {hata::CommandKind::Attack, Away * -1.0f, "move_player_katana_1"});
			return false;
		});
		Until(TEXT("he calls his men"), Told(TEXT("said"), TEXT("line_ch4_field_fallen_01")));
		Until(TEXT("one of them answers"), Told(TEXT("said"), TEXT("line_ch4_field_fallen_02")));
		Until(TEXT("and only then somebody says that he has it back"), Told(TEXT("said"), TEXT("line_ch4_field_his")));
		Reload(TEXT("after it has changed hands twice"));
		Look(TEXT("they sit and are nobody's"), [Arena, Field, OnHisSide] { return Field()->owner == hata::FieldOwner::Nobody && SittingIn(Arena()) == 4 && OnHisSide() == 0; });
		// What stops his run: he takes aim at Sakichi, who stands behind it. The map has to have it where the core looks for it, and as large.
		const auto RunsInto = [=, this](const TCHAR* What, const char* Tag, bool bBreaks)
		{
			const auto Standing = [Arena, Tag] { int32 Count = 0; for (const hata::Prop& One : Arena()->World()->Props()) { Count += One.def.tag == Tag; } return Count; };
			Act([this, Arena, Chief, Standing]
			{
				Counted = Standing();
				Said.Remove(TEXT("stopped"));
				Arena()->OnHit.AddWeakLambda(this, [this, Lord = Chief()](const FHataHit& Hit) { if (Hit.Event.target == Lord && Hit.Event.moveId.rfind("higaki_", 0) == 0) { Said.Add(TEXT("stopped"), HataUnits::ToText(Hit.Event.moveId)); } });
			});
			Until(What, [this, Arena, Chief, Tag, Standing, bBreaks]
			{
				const hata::Fighter* Lord = Arena()->World()->Find(Chief());
				// He also stands still when he is out of breath behind three blows over the horse, and that proves nothing.
				const bool bRanInto = Said.FindRef(TEXT("stopped")) == TEXT("higaki_ran_into");
				const hata::Prop* Nearest = nullptr;
				for (const hata::Prop& One : Arena()->World()->Props())
				{
					if (One.def.tag == Tag && (!Nearest || hata::Length(One.position - Lord->position) < hata::Length(Nearest->position - Lord->position))) { Nearest = &One; }
				}
				const hata::Vec2 Way = Nearest ? Nearest->position - Lord->position : hata::Vec2{};
				const bool bBroken = Standing() < Counted;
				if (bRanInto && (bBreaks ? bBroken : !bBroken && Nearest && hata::Length(Way) < Nearest->def.radius + 1.5f)) { return true; }
				if (bRanInto && Nearest && hata::Length(Way) < Nearest->def.radius + 1.5f)
				{
					Fail(FString::Printf(TEXT("he has run into the %s, and it still stands, for %d more"), UTF8_TO_TCHAR(Tag), Nearest->hitsLeft));
					return false;
				}
				if (!Nearest || bBroken) { return false; }                             // he stays where it was, for the picture
				Arena()->PutPlayer(Arena()->OnGround(HataUnits::ToWorld(Nearest->position + Way * ((Nearest->def.radius + 0.9f) / hata::Length(Way)), Flow().Hero()->Feet().Z)), 0.0);
				return false;
			});
			Until(TEXT("and goes on"), [Arena, Chief] { return Arena()->MechanicOf(Chief()) != TEXT("higaki_halted"); });
		};
		RunsInto(TEXT("he runs into the cart, and it breaks"), "cart", true);
		RunsInto(TEXT("he has learnt nothing from that, and runs into the dead horse"), "horse", false);
		InOneStep(TEXT("one step more, and Higaki is struck in that one"), [this, Arena, Strike] { Strike(hata::Harms::Enemies, Arena()->BossStands()->position); });
		Until(TEXT("both in one step"), [this, Field] { return Said.Contains(TEXT("boss down")) && Field()->owner == hata::FieldOwner::Player; });
		Until(TEXT("he sits against the pole of his banner, and it stands"), [this, AtLine, Arena, Chief]
		{
			const hata::FieldState* Field = Arena()->World()->Field();
			return AtLine("line_ch4_higaki_defeat_01")() && Darkness() < 0.02f && Arena()->IsStaged(Chief()) && Field && Field->prop
				&& FVector::Dist2D(Arena()->BodyOf(Chief())->Feet(), HataUnits::ToWorld(Field->at, 0.0)) < 80.0;
		});
		Look(TEXT("his four men stand round him"), [Arena, Man] { for (int32 i = 0; i < 4; ++i) { if (!Arena()->IsStaged(Man(i)) || Arena()->BodyOf(Man(i))->IsHidden()) { return false; } } return true; });
		Tap(TEXT("the player answers him"), EKeys::Enter, AtLine("line_ch4_higaki_defeat_02"));
		Look(TEXT("and is seen from this side of the banner"), [this]
		{
			return Flow().ShotSeen.Body == Flow().Hero() && Flow().Shot.IsValid() && FVector::DotProduct(Flow().Shot->GetActorLocation() - Flow().PoleAt.Get(FVector::ZeroVector), Flow().PoleFaces) > 20.0;
		});
		Idle(60);
		Tap(TEXT("he hands over his baton"), EKeys::Enter, [this, AtLine] { return AtLine("line_ch4_higaki_defeat_08")() && Said.FindRef(TEXT("given")).Contains(TEXT("Saihai")); });
		Tap(TEXT("he says no more"), EKeys::Enter, AtLine("line_ch4_higaki_defeat_19"));
		const auto Reading = [this] { int32 Count = 0; for (const TWeakObjectPtr<AHataRoomPerson>& One : Flow().Ranks) { Count += One.IsValid(); } return Count; };
		Tap(TEXT("the soldiers of both sides look on"), EKeys::Enter, [this, AtLine, Reading] { return AtLine("line_ch4_higaki_defeat_21")() && Reading() == 12 && PersonHere(TEXT("柊木")) != nullptr; });
		Look(TEXT("his own banner lies over him, and nowhere else is there another one"), [this, Arena] { return Flow().Things.Contains(TEXT("over him")) && !Arena()->PlayerState()->def.canPlant && !Arena()->World()->BannerOf(Arena()->PlayerState()->id); });
		Tap(TEXT("the name is written"), EKeys::Enter, AtLine("line_ch4_higaki_defeat_33"));
		Until(TEXT("all of them kneel"), [Told, Reading] { return Told(TEXT("all of them"), TEXT("kneel"))() && Reading() == 12; });
		Tap(TEXT("he stops the brush"), EKeys::Enter, [this, AtLine] { return AtLine("line_ch4_higaki_defeat_35")() && Said.Contains(TEXT("holds his hand")); });
		Tap(TEXT("he tells them to get up"), EKeys::Enter, AtLine("line_ch4_higaki_defeat_39"));
		Until(TEXT("all of them do"), Told(TEXT("all of them"), TEXT("rise")));
		Tap(TEXT("the banner is his"), EKeys::Enter, [this, AtLine, Arena] { return AtLine("line_ch4_higaki_defeat_41")() && !Arena()->World()->Field()->prop; });
		Skip(TEXT("he is a general"), [this] { return Flow().Asking() == EFourthAsk::Promotion; });
		Tap(TEXT("and goes back to the ferry"), EKeys::Enter, [this] { return Said.Contains(TEXT("hub")); });
		Settle(TEXT("with the chapter behind him"), [this, Fourth] { return Session().Cleared(Fourth) && Session().Profile().rank == hata::Rank::Taisho; });

	}
	if (Wanted(TEXT("again")))
	{
		// Closed while the last of them speaks: what is still to be told is told, and it ends in the same place.
		Act([this, Fourth]
		{
			hata::Profile& Profile = Session().Edit();
			Profile.rank = Session().FindChapter(Fourth)->startRank;
			for (const char* Flag : {"flag_ch4_promoted", "flag_ch4_cleared"}) { std::erase(Profile.flags, Flag); }
			std::erase_if(Profile.times, [&Fourth](const hata::Profile::ChapterTime& One) { return One.id == Fourth; });
			Profile.seenLines.clear();                           // or he would tell the short form of it
		});
		Into(Held->id, 1);
		Act([this] { Said.Reset(); Flow().SkipToBoss(); });
		Settle(TEXT("he fights once more"), [Arena] { return Arena()->Boss() && Arena()->StepsDone() > 0; });
		Slay(true);
		Until(TEXT("and falls"), [this] { return Said.Contains(TEXT("boss down")); });
		Slay(false);
		Until(TEXT("he speaks"), AtLine("line_ch4_higaki_defeat_01"));
		Tap(TEXT("for a while"), EKeys::Enter, AtLine("line_ch4_higaki_defeat_25"));
		CloseAndGoOn(TEXT("while the name is still to be written"));
		Until(TEXT("it is told again, over black"), [this, AtLine] { return AtLine("line_ch4_higaki_defeat_01")() && Darkness() > 0.99f; });
		Skip(TEXT("he is a general once more"), [this] { return Flow().Asking() == EFourthAsk::Promotion; });
		Tap(TEXT("and stands at the ferry"), EKeys::Enter, [this] { return Said.Contains(TEXT("hub")); });
		Settle(TEXT("with everything behind him"), [this, Fourth] { return Session().Cleared(Fourth) && Session().Profile().rank == hata::Rank::Taisho; });
	}
}
