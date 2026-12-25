// The second half of -HataFlowCheck: what came with chapter 2. It looks for a room that has what a step needs, so it goes on working when
// rooms are renamed, and it tries out what an unattended player only meets by chance. Fights are ended by the check itself.
#include "HataFlowCheck.h"
#include "HataArena.h"
#include "HataArenaThings.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Components/PrimitiveComponent.h"
#include "Misc/FileHelper.h"

using ELaterAsk = UHataFlow::EAsk;
using ELaterStage = UHataFlow::EStage;

namespace
{
	bool HasGround(const hata::RoomDef& Room, const char* Kind) { return std::find(Room.ground.begin(), Room.ground.end(), Kind) != Room.ground.end(); }
}

const hata::RoomDef* UHataFlowCheck::RoomWith(const hata::ChapterDef& Chapter, TFunctionRef<bool(const hata::RoomDef&)> Good)
{
	for (const hata::RoomDef& Room : Chapter.rooms) { if (Good(Room)) { return &Room; } }
	return nullptr;
}

// Puts him before a room as if he had just come through a door to it.
void UHataFlowCheck::GoInto(const std::string& Chapter, const std::string& Room, int32 Depth, const std::string& Risk, int32 Group)
{
	Act([this, Chapter, Room, Depth, Risk, Group]
	{
		Said.Reset();
		Times.Reset();
		Most = 0;
		hata::RunState& Run = Session().Edit().run;
		Run.active = true;
		Run.chapterId = Chapter;
		Run.roomId = Room;
		Run.depth = Depth;
		Run.risk = Risk;
		Run.group = Group;
		Run.veteran = Risk == "risk_veteran" ? 0 : -1;            // RunDirector::Enter draws him otherwise
		Run.rewardTaken = Run.won = Run.encounterWell = Run.extraTaken = false;
		Session().ForgetRoom();
		Flow().Travel(UHataFlow::EPlace::Room);
	});
}

// The game is closed here and started again. What a check has only put into the memory is written down before that, unless the point of it is whether the game had saved.
void UHataFlowCheck::CloseAndGoOn(const FString& When, bool bKilled)
{
	Act([this, bKilled] { Said.Reset(); Times.Reset(); bSlays = false; if (!bKilled) { Session().WriteSave(); } Session().ReloadSave(); Flow().Seeds.clear(); bDragsHim = true; Flow().Travel(UHataFlow::EPlace::Title); });
	Until(TEXT("closed ") + When + TEXT(": the title"), [this] { return Flow().Asking() == ELaterAsk::Title; });
	Act([this] { bDragsHim = false; });
	Steps.Add({TEXT("and he goes on"), [this]
	{
		if (Said.Contains(TEXT("room")) || Said.Contains(TEXT("hub")) || Said.Contains(TEXT("scene")) || Said.Contains(TEXT("ending"))) { return true; }      // the end of a chapter is told before the ferry can be seen
		if (Age % 40 == 20) { Tap(EKeys::Enter); }
		return false;
	}});
}

// Skips whatever is said, if anything is, until the game is in his hands. Escape alone would open the pause menu where nobody speaks.
void UHataFlowCheck::Settle(const FString& What, TFunction<bool()> Good)
{
	Steps.Add({What, [this, Good = MoveTemp(Good)]
	{
		const bool bTalk = Flow().Asking() == ELaterAsk::Dialogue;
		if (bTalk && bPictures) { HearOut(); }
		HoldKey(EKeys::Escape, bTalk && !bPictures && Age >= 20);
		return !bTalk && Playing() && Darkness() < 0.02f && Good();
	}, Hearing()});
}

void UHataFlowCheck::PlanLater()
{
	if (Session().Content().chapters.size() < 2)
	{
		return;
	}
	const hata::ChapterDef& Chapter = Session().Content().chapters[1];
	const std::string First = Session().Content().chapters[0].id, Second = Chapter.id;
	const hata::RoomDef* Covered = RoomWith(Chapter, [](const hata::RoomDef& Room) { return Room.kind == hata::RoomKind::Combat && Room.groups.size() > 1 && Room.groups[1].size() > 3 && HasGround(Room, "cover"); });
	const hata::RoomDef* Guarded = RoomWith(Chapter, [](const hata::RoomDef& Room) { return Room.encounter.kind == hata::EncounterKind::StandGuard; });
	const hata::RoomDef* Village = RoomWith(Chapter, [](const hata::RoomDef& Room) { return Room.encounter.kind == hata::EncounterKind::Warn; });
	if (!Covered || !Guarded || !Village)
	{
		Look(TEXT("the second chapter has a room with cover, one to stand guard in and one to warn"), [] { return false; });
		return;
	}
	const auto Asking = [this](ELaterAsk Ask) { return [this, Ask] { return Flow().Asking() == Ask; }; };
	const auto Free = [this] { return Playing() && Darkness() < 0.02f; };
	const auto Told = [this](const TCHAR* What, const TCHAR* Start) { return [this, What, Start] { const FString* Detail = Said.Find(What); return Detail && Detail->StartsWith(Start); }; };
	const auto Arena = [this] { return Flow().Arena(); };
	const auto Things = [this](hata::PropKind Kind) { return static_cast<int32>(std::count_if(Flow().Arena()->World()->Props().begin(), Flow().Arena()->World()->Props().end(), [Kind](const hata::Prop& One) { return One.def.kind == Kind && One.def.carrier == hata::kNoFighter; })); };
	const auto Marked = [this](EHataMarker Kind, const TCHAR* Id) { return static_cast<int32>(Flow().Markers.FilterByPredicate([=](const AHataMarker* One) { return One && One->Kind == Kind && (!Id || One->Id == Id); }).Num()); };
	const auto Solid = [this](hata::Vec2 Spot)
	{
		FCollisionQueryParams Bodies;
		for (const auto& [Id, Body] : Flow().Arena()->AllBodies()) { Bodies.AddIgnoredActor(Body.Get()); }
		const FVector Middle = HataUnits::ToWorld(Spot, Flow().Hero()->Feet().Z + 60.0);
		return Flow().GetWorld()->OverlapBlockingTestByChannel(Middle, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(20.0f), Bodies);
	};
	// The scene of the line that somebody says while the game goes on.
	const auto Hears = [this](const char* Scene)
	{
		return [this, Scene]
		{
			const std::string Id = HataUnits::ToStd(Said.FindRef(TEXT("said")));
			const std::vector<hata::LineDef>& Lines = Session().Script();
			return std::any_of(Lines.begin(), Lines.end(), [&](const hata::LineDef& Line) { return Line.id == Id && Line.scene == Scene; });
		};
	};
	const auto Soon = [this](const FString& What, int32 Frames, TFunction<bool()> Good) { Steps.Add({What, MoveTemp(Good), Frames}); };
	const auto Slay = [this](bool bOn) { Act([this, bOn] { bSlays = bOn; }); };
	const auto Into = [this, Second](const std::string& Room, const std::string& Risk = {}, int32 Group = 0)
	{
		GoInto(Second, Room, 4, Risk, Group);
		Settle(FString::Printf(TEXT("he goes into %s"), *HataUnits::ToText(Room)), [this] { return Said.Contains(TEXT("room")); });
	};
	const auto Reload = [this](const FString& When)
	{
		CloseAndGoOn(When);
		Settle(TEXT("and has the game in his hands"), [] { return true; });
	};

	// ---- Something to take along, before the first door ----
	const auto Cards = [this] { FString Out; for (const FHataCard& Card : Flow().CardsShown()) { Out += Card.Id + TEXT(" "); } return Out; };
	Act([this, First]
	{
		Session().StartNewGame();
		hata::Profile& Profile = Session().Edit();
		Profile.rank = Session().Content().chapters[1].startRank;
		Profile.runs = 1;
		Profile.SetFlag("flag_" + First + "_cleared");
		Profile.unlockedChapters = {First, Session().Content().chapters[1].id};
		hata::Profile::ChapterTime& Time = Profile.times.emplace_back();
		Time.id = First;
		Time.cleared = true;
		Time.activeSeconds = 100.0;
		Profile.run = hata::RunState();
		Flow().Seeds.clear();
		Said.Reset();
		Flow().Travel(UHataFlow::EPlace::Hub);
	});
	Settle(TEXT("the ferry before the second chapter"), [this] { return Said.Contains(TEXT("hub")); });
	Act([this, Second] { Flow().SetOut(Second); });
	Until(TEXT("something to take along is offered"), Asking(ELaterAsk::Start));
	Look(TEXT("three things"), [this] { return Flow().CardsShown().Num() == 3; });
	Act([this, Cards] { Noted = Cards(); });
	Tap(TEXT("he stays for now"), EKeys::Escape, Free);
	Look(TEXT("and nothing has begun"), [this] { return !Session().Profile().run.active; });
	Act([this, Second] { Flow().SetOut(Second); });
	Until(TEXT("asked again"), Asking(ELaterAsk::Start));
	Look(TEXT("he is offered the same three"), [this, Cards] { return Cards() == Noted; });
	Reload(TEXT("before he has chosen"));
	Look(TEXT("at the ferry, without a run"), [this] { return Flow().Stage() == ELaterStage::Hub && !Session().Profile().run.active; });
	Act([this, Second] { Flow().SetOut(Second); });
	Until(TEXT("and is asked again"), Asking(ELaterAsk::Start));
	Act([this] { Noted = Flow().CardsShown()[0].Id; Said.Reset(); });
	Tap(TEXT("he takes the first"), EKeys::Enter, Asking(ELaterAsk::Doors));
	Look(TEXT("still nothing has begun"), [this] { return !Session().Profile().run.active; });
	Tap(TEXT("he goes through the first door"), EKeys::Enter, [this] { return Flow().Stage() == ELaterStage::Room && Said.Contains(TEXT("room")); });
	Look(TEXT("and has it with him"), [this] { const std::vector<std::string>& Has = Session().Profile().run.boons; return Has.size() == 1 && Has[0] == HataUnits::ToStd(Noted) && Session().Profile().run.startTaken; });
	const auto Line = [this] { return Flow().Asking() == ELaterAsk::Dialogue && !Flow().Spoken.empty() ? Flow().Spoken[Flow().SpokenNow]->id : std::string(); };
	const std::string Reveals = Session().StoryOf(Second) ? Session().StoryOf(Second)->revealLine : std::string();
	Until(TEXT("the first morning begins with his voice, over black"), [this, Line] { return !Line().empty() && Darkness() > 0.99f; });
	Tap(TEXT("nothing is seen up to the line that brings the picture"), EKeys::Enter, [this, Line, Reveals]
	{
		const bool bCome = Line() == Reveals;
		if (!bCome && Darkness() < 0.99f) { Fail(TEXT("the picture comes too early")); }
		return bCome;
	});
	Until(TEXT("and it comes while he still speaks"), [this, Line, Reveals] { return Line() == Reveals && Darkness() < 0.02f; });
	Settle(TEXT("the first room begins"), [] { return true; });
	Until(TEXT("somebody speaks while the fight goes on"), [this, Told, Arena] { return Told(TEXT("aside"), TEXT("room_enter"))() && !Arena()->Holding() && Flow().Asking() == ELaterAsk::None; });
	Act([this] { Since = 0.0; for (const hata::Profile::ChapterTime& Time : Session().Profile().times) { Since += Time.id == Session().Content().chapters[0].id ? Time.activeSeconds : 0.0; } });
	Look(TEXT("the first chapter has not grown by the time of the second"), [this] { return FMath::IsNearlyEqual(Since, 100.0, 0.001); });

	// ---- Things that stand in a room ----
	Into(Covered->id, {}, 1);
	Look(TEXT("every cover of the map stands in the fight"), [=] { return Things(hata::PropKind::Cover) > 0 && Things(hata::PropKind::Cover) == Marked(EHataMarker::Cover, nullptr); });
	Act([this]
	{
		hata::PropDef Pot;
		Pot.kind = hata::PropKind::Pot;
		Pot.at = Flow().Arena()->PlayerState()->position + hata::Vec2{0.0f, 40.0f};                // far behind the edge of the room
		Pot.carrier = Flow().Arena()->World()->Fighters().back().id;
		Pot.blast = {2.0f, 60, 90, 5.0f};
		Pot.damage = 1.0f;
		Counted = const_cast<hata::CombatWorld*>(Flow().Arena()->World())->AddProp(Pot);
	});
	Until(TEXT("a pot that meets a wall drops there"), [this]
	{
		const hata::Prop* Pot = Flow().Arena()->World()->FindProp(Counted);
		if (!Pot) { Fail(TEXT("the pot went off in the air")); return false; }
		return Pot->lands <= Flow().Arena()->World()->Now() && hata::Length(Pot->position - Flow().Arena()->PlayerState()->position) < 30.0f;
	});

	// ---- The room is won while a pot still burns at his feet ----
	const auto Pots = [this] { const std::vector<hata::Prop>& All = Flow().Arena()->World()->Props(); return std::any_of(All.begin(), All.end(), [](const hata::Prop& One) { return One.def.kind == hata::PropKind::Pot; }); };
	const auto Burn = [this]                                      // one that kills him, thrown by the last of the others
	{
		hata::CombatWorld& World = *const_cast<hata::CombatWorld*>(Flow().Arena()->World());
		hata::Fighter& Me = *World.FindMutable(Flow().Arena()->PlayerState()->id);
		Health = 0.0f;                                            // from here on nobody gives him any
		Me.health = 10.0f;
		hata::PropDef Pot;
		Pot.kind = hata::PropKind::Pot;
		Pot.at = Me.position;
		Pot.carrier = World.Fighters().back().id;
		Pot.blast = {2.3f, 0, 60, 5.0f};
		Pot.damage = 500.0f;
		World.AddProp(Pot);
	};
	const auto Lives = [this] { const hata::Fighter& Me = *Flow().Arena()->PlayerState(); return hata::InFight(Me) && Me.health == 10.0f && !Said.Contains(TEXT("death")); };
	Into(Covered->id, {}, 1);
	Act(Burn);
	Slay(true);
	Until(TEXT("the last one falls while a pot burns at his feet"), [this, Pots] { return Said.Contains(TEXT("quiet")) && Pots(); });
	Until(TEXT("it goes off"), [Pots] { return !Pots(); });
	Idle(3);
	Look(TEXT("and does him no harm: the room is won"), Lives);
	Act([this]
	{
		hata::CombatWorld& World = *const_cast<hata::CombatWorld*>(Flow().Arena()->World());
		const hata::Fighter& Me = *Flow().Arena()->PlayerState();
		hata::Projectile Ball;
		Ball.id = 90000;
		Ball.owner = World.Fighters().back().id;
		Ball.moveIndex = 0;
		Ball.position = Ball.from = Me.position + Me.facing * 1.8f;
		Ball.velocity = Me.facing * -6.0f;
		Ball.ttl = 60;
		const_cast<std::vector<hata::Projectile>&>(World.Projectiles()).push_back(Ball);
	});
	Until(TEXT("a ball that is still in the air ends at him"), [this] { return Flow().Arena()->World()->Projectiles().empty(); });
	Idle(3);
	Look(TEXT("and does him no harm either"), Lives);
	Slay(false);
	Act([this] { Health = 100.0f; });

	// ---- More of them ----
	Into(Covered->id, "risk_second_wave", 1);
	Look(TEXT("a second wave is still to come"), [Arena] { return Arena()->StillToCome() > 0 && Arena()->LivingEnemies() > 0; });
	Act([this, Arena] { Counted = Arena()->StillToCome() + Arena()->LivingEnemies(); Health = 50.0f; });
	Slay(true);
	Until(TEXT("it is called when the first has fallen"), [this] { return Said.Contains(TEXT("wave")); });
	Look(TEXT("until then the room is not quiet"), [this] { return !Said.Contains(TEXT("quiet")) && !Flow().Arena()->Quiet(); });
	Reload(TEXT("between two waves"));
	Look(TEXT("all of them stand there again"), [this, Arena] { return Arena()->StillToCome() + Arena()->LivingEnemies() == Counted && Arena()->StillToCome() > 0; });
	Slay(true);
	Until(TEXT("the second wave comes in"), [this, Arena] { return Said.Contains(TEXT("wave")) && Arena()->StillToCome() == 0; });
	Until(TEXT("the room is quiet, and the risk gives twenty-five health back"), Told(TEXT("quiet"), TEXT("health 75")));
	Look(TEXT("never more than seven bodies"), [this] { return Most <= 6; });
	Act([this] { bSlays = false; Health = 100.0f; });

	// ---- Somebody who knows him ----
	Act([this, Covered] { Session().Edit().lastRun.killedBy = Covered->groups[1][0]; });
	Act([this] { Session().Edit().runs = 3; });
	Into(Covered->id, "risk_veteran", 1);
	Look(TEXT("one of them knows him"), [Arena] { return Arena()->Veteran() != hata::kNoFighter; });
	Look(TEXT("and is harder to beat"), [this, Arena] { const hata::Fighter* One = Arena()->World()->Find(Arena()->Veteran()); const hata::EnemyDef* Kind = One ? Session().FindEnemy(One->def.id) : nullptr; return Kind && One->def.maxHealth > Kind->fighter.maxHealth * 1.5f && One->def.maxPosture > Kind->fighter.maxPosture * 1.2f; });

	// ---- Standing guard ----
	Into(Guarded->id);
	Look(TEXT("nobody is there while he stands guard"), [Arena] { return Arena()->Goal() && Arena()->GoalState().running && Arena()->LivingEnemies() == 0; });
	Reload(TEXT("while he stands guard"));
	Look(TEXT("he stands guard again from the beginning"), [Arena] { return Arena()->Goal() && Arena()->GoalState().running && Arena()->LivingEnemies() == 0; });
	Until(TEXT("whoever stays away from the post is fetched"), [this, Arena] { return Arena()->LivingEnemies() > 0; });
	Look(TEXT("and called back"), Told(TEXT("aside"), TEXT("encounter_left")));
	Slay(true);
	Until(TEXT("then the room is quiet, only not well done"), [this] { return Said.Contains(TEXT("quiet")) && !Session().Profile().run.encounterWell; });
	Slay(false);

	// ---- Nobody else is to blame ----
	Into(Guarded->id);
	Act([this]
	{
		Health = 0.0f;
		hata::HazardDef Circle;
		Circle.from = Flow().Arena()->PlayerState()->position;
		Circle.radius = 1.5f;
		Circle.active = 1;
		Circle.damage = 500.0f;
		Circle.harms = hata::Harms::Player;
		Circle.cause = "check";
		const_cast<hata::CombatWorld*>(Flow().Arena()->World())->AddHazard(Circle);
	});
	Until(TEXT("he dies in the middle of it, and nobody is named"), [this] { return Flow().Asking() == ELaterAsk::Death && Session().Profile().lastRun.killedBy.empty(); });
	Act([this] { Health = 100.0f; Said.Reset(); });
	Tap(TEXT("and wakes at the ferry"), EKeys::Enter, [this] { return Said.Contains(TEXT("hub")); });
	Settle(TEXT("without a run"), [this] { return !Session().Profile().run.active; });

	// ---- The village ----
	const auto Placed = [this] { return Flow().People.Num(); };
	Into(Village->id);
	Look(TEXT("people are in the village, and nobody else yet"), [Placed, Arena] { return Placed() > 0 && Arena()->LivingEnemies() == 0 && Arena()->GoalState().running; });
	const auto Names = [this](bool bThere) { FString Out; for (const AHataFighter* One : Flow().People) { if (One && One->IsHidden() != bThere) { Out += One->DisplayName.ToString() + TEXT(" "); } } return Out; };
	Look(TEXT("those who come with the torches are not there yet"), [Names] { return !Names(true).IsEmpty() && !Names(false).IsEmpty(); });
	Act([this, Names] { Noted = Names(false); });
	Look(TEXT("there are doors to knock at"), [this, Village] { return Flow().Usable.FilterByPredicate([](const UHataFlow::FSpot& One) { return One.Point != INDEX_NONE; }).Num() >= Village->encounter.need; });
	const auto OnTheRoad = [this] { return Flow().Household.ContainsByPredicate([](const TWeakObjectPtr<AHataFighter>& One) { return One.IsValid() && !One->IsHidden(); }); };
	const auto Knocked = [this](int32 Door) { Act([this, Door] { Said.Remove(TEXT("said")); hata::EncounterEvent Opened; Opened.kind = hata::EncounterEvent::Kind::Knocked; Opened.point = Door; Flow().GoalSays(Opened); }); };
	Look(TEXT("he has more to say than there is time for before the first door"), [this] { return !Flow().Asides.IsEmpty(); });
	Knocked(0);
	Soon(TEXT("whoever opens the first door is heard at once"), 95, Hears("encounter_door"));
	Until(TEXT("two people leave a house that has been warned"), OnTheRoad);
	Knocked(1);
	Soon(TEXT("so is the second, whatever else is being said"), 95, Hears("encounter_door"));
	Until(TEXT("and are gone when they are out of the village, those behind them too"), [this, OnTheRoad] { return !OnTheRoad() && Flow().Households.IsEmpty() && Flow().Walkers.IsEmpty(); });
	Act([this]
	{
		Said.Reset();
		Times.Reset();
		Session().Edit().run.encounterWell = true;                  // as if every door had been opened in time
		Flow().Arena()->OnQuiet.Broadcast();
	});
	Until(TEXT("the talk of the room comes by itself"), [this] { return Flow().Asking() == ELaterAsk::Dialogue && Said.FindRef(TEXT("scene")).StartsWith(TEXT("room")); });
	Act([this] { Flow().Households.Add(HataUnits::ToWorld(Flow().Arena()->GoalPoints()[0].at, Flow().Hero()->Feet().Z)); });
	Soon(TEXT("who is on the road walks on while the others talk"), 60, [this, OnTheRoad] { return Flow().Asking() == ELaterAsk::Dialogue && OnTheRoad() && !Flow().Walkers.IsEmpty() && Flow().Walkers[0].At > 1; });
	Settle(TEXT("then the room opens"), [this] { return Said.Contains(TEXT("open")); });
	Look(TEXT("who has been warned has gone, and those with the torches stand there"), [this, Names] { return Names(true) == Noted; });
	Act([this] { Flow().AskReward(); });
	Until(TEXT("the reward"), Asking(ELaterAsk::Cards));
	Tap(TEXT("after the first choice the second comes at once"), EKeys::Enter, [this] { return Times.FindRef(TEXT("boon")) == 1 && Flow().Asking() == ELaterAsk::Cards; });
	Tap(TEXT("he can leave it for later"), EKeys::Escape, Free);
	Look(TEXT("and it still lies there"), [this] { return Flow().Usable.ContainsByPredicate([](const UHataFlow::FSpot& One) { return One.Kind == EHataMarker::Reward; }); });
	Reload(TEXT("with the second choice still to make"));
	Settle(TEXT("and it lies there again, in a room that stays quiet"), [this, Arena] { return Arena()->LivingEnemies() == 0 && !Arena()->GoalState().running && Flow().Usable.ContainsByPredicate([](const UHataFlow::FSpot& One) { return One.Kind == EHataMarker::Reward; }); });
	Act([this] { Flow().AskReward(); });
	Until(TEXT("the second choice"), Asking(ELaterAsk::Cards));
	Tap(TEXT("and there is no third"), EKeys::Enter, [this, Free] { return Times.FindRef(TEXT("boon")) == 1 && Free() && Session().Director().Offers().empty(); });
	Into(Village->id);
	Look(TEXT("they are not there any more once they have been warned"), [Placed] { return Placed() == 0; });

	// ---- Between two phases of a boss ----
	const auto Shapes = [this]
	{
		TInlineComponentArray<UPrimitiveComponent*> Parts(Flow().Arena());
		return static_cast<int32>(Parts.FilterByPredicate([](const UPrimitiveComponent* One) { return One->ComponentHasTag(FHataArenaThings::CoverTag); }).Num());
	};
	Act([this] { Said.Reset(); Flow().SkipToBoss(); });
	Until(TEXT("the boss of the second chapter speaks before he fights"), [this] { return Said.Contains(TEXT("room")) && Flow().Asking() == ELaterAsk::Dialogue && Darkness() < 0.02f && Flow().Arena()->StepsDone() == 0; });
	Look(TEXT("his racks can be seen already"), [this, Solid]
	{
		const TArray<TObjectPtr<AHataMarker>> Racks = Flow().Markers.FilterByPredicate([](const AHataMarker* One) { return One && One->Kind == EHataMarker::Point && One->Id == TEXT("rack"); });
		return !Racks.IsEmpty() && !Racks.ContainsByPredicate([Solid](const AHataMarker* One) { return !Solid(HataUnits::ToCore(One->GetActorLocation())); });
	});
	Act([this, Shapes] { Counted = Shapes(); });
	Settle(TEXT("then he fights"), [this] { return Flow().Arena()->Boss() != nullptr && Flow().Arena()->StepsDone() > 0; });
	Look(TEXT("nothing stands there twice"), [this, Shapes] { return Shapes() == Counted; });
	Look(TEXT("every rack and every cover stands"), [=] { return Things(hata::PropKind::Cover) == Marked(EHataMarker::Cover, nullptr) && Things(hata::PropKind::Rack) == Marked(EHataMarker::Point, TEXT("rack")); });
	const auto Weakest = [this]() -> const hata::Prop*
	{
		for (const hata::Prop& One : Flow().Arena()->World()->Props()) { if (One.def.kind == hata::PropKind::Cover && One.hitsLeft > 0 && One.def.carrier == hata::kNoFighter) { return &One; } }
		return nullptr;
	};
	Act([this, Weakest, Solid]
	{
		const hata::Prop* Bundle = Weakest();
		if (!Bundle) { Fail(TEXT("no cover before this boss can be shot to pieces")); return; }
		Where = Bundle->position;
		if (!Solid(Where)) { Fail(TEXT("there is nothing where the bundle stands")); return; }
		hata::HazardDef Lane;
		Lane.lane = true;
		Lane.from = Where + hata::Vec2{3.0f, 0.0f};
		Lane.to = Where - hata::Vec2{3.0f, 0.0f};
		Lane.radius = 0.3f;
		Lane.active = 1;
		Lane.damage = 1.0f;
		Lane.harms = hata::Harms::Enemies;
		for (int32 i = 0; i < 5; ++i) { const_cast<hata::CombatWorld*>(Flow().Arena()->World())->AddHazard(Lane); }
	});
	Until(TEXT("a bundle that is shot to pieces is no longer in the way"), [this, Solid, Things, Marked] { return !Solid(Where) && Things(hata::PropKind::Cover) == Marked(EHataMarker::Cover, nullptr) - 1; });
	const auto Hurt = [this](float Share)
	{
		Act([this, Share] { if (const hata::Fighter* Boss = Flow().Arena()->BossStands()) { const_cast<hata::Fighter*>(Boss)->health = Boss->def.maxHealth * Share; } });
	};
	Hurt(0.6f);
	Until(TEXT("everybody stands still between the first and the second phase"), [this, Told, Arena] { return Told(TEXT("aside"), TEXT("boss_phase"))() && Arena()->Holding(); });
	Look(TEXT("that he has come so far is in the save file already"), [this, Second]
	{
		FString Text;
		hata::Profile Written;
		Session().FinishSaving();
		const bool bRead = FFileHelper::LoadFileToString(Text, *Session().SaveFile()) && hata::LoadProfile(HataUnits::ToStd(Text), Written).ok;
		return bRead && std::any_of(Written.bossPhasesPassed.begin(), Written.bossPhasesPassed.end(), [&Second](const auto& One) { return One.first == Second && One.second == 1; });
	});
	Act([this] { Since = Seconds(); });
	Reload(TEXT("while everybody stands still"));
	Look(TEXT("the boss begins again with all his health"), [Arena] { const hata::Fighter* Boss = Arena()->BossStands(); return Boss && Boss->health == Boss->def.maxHealth && !Arena()->Holding(); });
	Hurt(0.6f);
	Until(TEXT("again he comes to the second phase"), Told(TEXT("phase"), TEXT("1 is over")));
	Act([this] { Since = Seconds(); });
	Until(TEXT("and goes on"), Free);
	Hurt(0.25f);
	Until(TEXT("and to the third"), Told(TEXT("phase"), TEXT("2 is over")));
	Act([this] { Since = Seconds(); });
	Until(TEXT("it goes on"), Free);
	Look(TEXT("after a second and a half at the least"), [this] { return Seconds() - Since >= 1.46; });
	Look(TEXT("never more than six bodies"), [this] { return Most <= 5; });

	// ---- Somebody dies in the very step in which a phase passes ----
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
	const auto FallIsSeen = [this, Arena](const TCHAR* What)
	{
		Act([this, Arena] { Counted = static_cast<int32>(Arena()->StepsDone()); });
		Idle(30);
		Look(What, [this, Arena] { return !Arena()->Holding() && Arena()->StepsDone() > Counted + 3; });
	};
	Reload(TEXT("in the third phase"));
	Act([this, Strike] { AtPhase = [this, Strike] { Health = 0.0f; Strike(hata::Harms::Player, Flow().Arena()->PlayerState()->position); }; });
	Hurt(0.6f);
	Until(TEXT("he dies in the step in which the first phase ends"), [this] { return Said.Contains(TEXT("phase")) && Said.Contains(TEXT("death")); });
	FallIsSeen(TEXT("and his fall is seen, the picture does not stand still"));
	Until(TEXT("then the death screen"), Asking(ELaterAsk::Death));
	Act([this] { Health = 100.0f; Said.Reset(); });
	Tap(TEXT("he wakes at the ferry once more"), EKeys::Enter, [this] { return Said.Contains(TEXT("hub")); });
	Settle(TEXT("and can go on"), [] { return true; });

	Into(Covered->id, {}, 1);
	Act([this] { Said.Reset(); Flow().SkipToBoss(); });
	Settle(TEXT("the boss once more"), [this] { return Said.Contains(TEXT("room")) && Flow().Arena()->Boss() != nullptr; });
	Act([this, Strike, Burn] { AtPhase = [this, Strike, Burn] { Burn(); Strike(hata::Harms::Enemies, Flow().Arena()->BossStands()->position); }; });
	Hurt(0.6f);
	Until(TEXT("he falls in the step in which his first phase ends, and a pot of his still burns"), [this, Pots] { return Said.Contains(TEXT("phase")) && Said.Contains(TEXT("boss down")) && Pots(); });
	FallIsSeen(TEXT("his fall is seen as well"));
	Until(TEXT("the talk over him"), Asking(ELaterAsk::Dialogue));
	Look(TEXT("to which the hero listens on his feet"), [Lives, Pots] { return !Pots() && Lives(); });
	Act([this] { Health = 100.0f; });
	Skip(TEXT("then he rises"), Asking(ELaterAsk::Promotion));
	Tap(TEXT("and goes back to the ferry"), EKeys::Enter, [this] { return Said.Contains(TEXT("hub")); });
	Settle(TEXT("with the chapter behind him"), [this, Second] { return Session().Cleared(Second) && !Said.Contains(TEXT("death")); });
}
