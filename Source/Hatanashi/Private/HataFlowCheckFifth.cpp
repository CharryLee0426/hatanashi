// The fifth part of -HataFlowCheck: what came with chapter 5. His orders and the men who answer them, whoever lies there and is called up again, the last boss at his desk, and every step
// of the ending. In the middle of each the game is closed and opened again.
#include "HataFlowCheck.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hata/Ai.h"
#include "Camera/CameraActor.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"

using EFifthAsk = UHataFlow::EAsk;
using EFifthStage = UHataFlow::EStage;
using EFifthNote = UHataSession::ENote;

namespace
{
	int32 LyingIn(const AHataArena* Arena)
	{
		int32 Count = 0;
		for (const hata::Fighter& F : Arena->World()->Fighters()) { Count += !Arena->World()->Lies(F.id).empty(); }
		return Count;
	}

	hata::Fighter* OneOf(const AHataArena* Arena, TFunctionRef<bool(const hata::Fighter&)> Good)
	{
		for (const hata::Fighter& F : Arena->World()->Fighters()) { if (Good(F)) { return const_cast<hata::Fighter*>(&F); } }
		return nullptr;
	}
}

void UHataFlowCheck::PlanFifth()
{
	if (Session().Content().chapters.size() < 5)
	{
		return;
	}
	const hata::ChapterDef& Chapter = Session().Content().chapters[4];
	const std::string Fifth = Chapter.id;
	const hata::RoomDef* Roll = RoomWith(Chapter, [](const hata::RoomDef& Room) { return Room.kind == hata::RoomKind::Combat && !Room.groups.empty() && std::count(Room.groups[0].begin(), Room.groups[0].end(), "enemy_monk") == 1; });
	const hata::RoomDef* Fight = RoomWith(Chapter, [](const hata::RoomDef& Room) { return Room.kind == hata::RoomKind::Combat && !Room.groups.empty() && Room.groups[0].size() > 3 && std::count(Room.groups[0].begin(), Room.groups[0].end(), "enemy_monk") == 0; });
	const hata::RoomDef* First = RoomWith(Chapter, [](const hata::RoomDef& Room) { return Room.kind == hata::RoomKind::Story && Room.depthMin == 1; });
	if (Chapter.orders.start <= 0 || !Roll || !Fight || !First || !hata::IsLast(Chapter))
	{
		Look(TEXT("the fifth chapter has orders, a room with a monk and one without, and is the last"), [] { return false; });
		return;
	}
	const auto Arena = [this] { return Flow().Arena(); };
	const auto Baton = [Arena] { return Arena() && Arena()->World() ? Arena()->World()->Orders() : nullptr; };
	const auto AtLine = [this](const char* Id) { return [this, Id] { return LineNow() == Id; }; };
	const auto Seen = [this](const TCHAR* Who) { return [this, Who] { return PersonHere(Who) != nullptr; }; };
	const auto Told = [this](const TCHAR* What, const TCHAR* Start) { return [this, What, Start] { const FString* Detail = Said.Find(What); return Detail && Detail->StartsWith(Start); }; };
	const auto Strike = [this](hata::Harms Whom, hata::Vec2 Spot, float Wide = 0.6f)
	{
		hata::HazardDef Circle;
		Circle.from = Circle.to = Spot;
		Circle.radius = Wide;
		Circle.active = 1;
		Circle.damage = 9999.0f;
		Circle.harms = Whom;
		Circle.cause = "check";
		const_cast<hata::CombatWorld*>(Flow().Arena()->World())->AddHazard(Circle);
	};
	const auto Into = [this, Fifth](const std::string& Room, int32 Depth, int32 Group = 0)
	{
		GoInto(Fifth, Room, Depth, {}, Group);
		Settle(FString::Printf(TEXT("he goes into %s at depth %d"), *HataUnits::ToText(Room), Depth), [this] { return Said.Contains(TEXT("room")); });
	};
	const auto Reload = [this](const FString& When)
	{
		CloseAndGoOn(When, true);
		Settle(TEXT("and has the game in his hands"), [] { return true; });
	};
	const auto Orders = [this, &Chapter](int32 Left) { Act([this, Left, &Chapter] { Session().Edit().run.orders = Left; Session().Edit().run.fallen.clear(); Session().Edit().falls.clear(); Session().Edit().roster = Chapter.orders.men; }); };

	FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("-HataFlowCheckOnly="), Only);
	const auto Wanted = [Only](const TCHAR* Part) { return Only.IsEmpty() || Only == Part; };

	const auto Begin = [this, Fifth]
	{
		Session().StartNewGame();
		hata::Profile& Profile = Session().Edit();
		Profile.rank = Session().FindChapter(Fifth)->startRank;
		Profile.runs = 12;
		for (const hata::ChapterDef& Before : Session().Content().chapters)
		{
			Profile.unlockedChapters.push_back(Before.id);
			if (Before.id == Fifth) { break; }
			Profile.SetFlag("flag_" + Before.id + "_cleared");
			hata::Profile::ChapterTime& Time = Profile.times.emplace_back();
			Time.id = Before.id;
			Time.cleared = true;
			Time.activeSeconds = 100.0;
		}
		for (const char* Flag : {"flag_met_yoichi", "flag_met_kahei", "flag_ch4_jar"}) { Profile.SetFlag(Flag); }
		Profile.run = hata::RunState();
		bSlays = false;
		Health = 100.0f;
		Flow().Seeds.clear();
		Said.Reset();
	};
	Act([this, Begin] { Begin(); Flow().Travel(UHataFlow::EPlace::Hub); });
	Settle(TEXT("the ferry before the last chapter"), [this] { return Said.Contains(TEXT("hub")); });

	// ---- An order, and what the save knows of it ----
	const auto Free = [Arena] { const hata::Fighter* Me = Arena()->PlayerState(); return Me && Me->phase == hata::Phase::Idle; };
	const auto Call = [=, this](const TCHAR* What, FKey Key)
	{
		Until(TEXT("he can lift his baton"), Free);
		Tap(What, Key, [Baton] { return Baton() && Baton()->kind != hata::OrderKind::None; });
	};
	if (Wanted(TEXT("orders")))
	{
		// The first room of the chapter, and the row of those whom he calls.
		Orders(5);
		GoInto(Fifth, First->id, 1);
		Until(TEXT("somebody speaks before the first fight"), [this] { return Said.Contains(TEXT("room")) && Darkness() < 0.02f; });
		Look(TEXT("where the map has places for them they stand there, in the order of the list"), [this, &Chapter]
		{
			const bool bPlaces = Flow().PointCalled(TEXT("roster"), 0) != nullptr;
			return !bPlaces || Flow().Roster.Num() >= static_cast<int32>(Chapter.orders.men.size());
		});
		Settle(TEXT("the fight begins"), [Arena] { return Arena()->StepsDone() > 0; });
		Look(TEXT("and nobody stands in the row any more"), [this] { return Flow().Roster.IsEmpty(); });

		Orders(3);
		Into(Fight->id, 4);
		Look(TEXT("he has three orders"), [Baton] { return Baton() && Baton()->left == 3; });
		Call(TEXT("he calls for the shields"), EKeys::Three);
		Act([this] { Counted = Session().Profile().run.orders; });
		Look(TEXT("one of them is spent at once, in the save as well"), [this, Baton] { return Baton()->left == 2 && Counted == 2; });
		CloseAndGoOn(TEXT("in the very moment of the order"), true);
		Settle(TEXT("and has the game in his hands"), [] { return true; });
		Look(TEXT("it is spent, and nobody is on his way"), [Baton] { return Baton() && Baton()->left == 2 && Baton()->kind == hata::OrderKind::None; });

		Call(TEXT("he calls them once more"), EKeys::Three);
		Until(TEXT("one of them is there"), [Baton] { return !Baton()->sent.empty() && Baton()->sent.front().body != hata::kNoFighter; });
		Act([this, Baton, Arena, Strike]
		{
			const hata::Fighter* Man = Arena()->World()->Find(Baton()->sent.front().body);
			Noted = HataUnits::ToText(Baton()->sent.front().id);
			Strike(hata::Harms::Player, Man->position);
		});
		Until(TEXT("he falls"), [this, Baton] { return std::count(Baton()->fallen.begin(), Baton()->fallen.end(), HataUnits::ToStd(Noted)) == 1; });
		Idle(6);
		Look(TEXT("the save knows it"), [this] { const std::vector<std::string>& Gone = Session().Profile().run.fallen; return std::count(Gone.begin(), Gone.end(), HataUnits::ToStd(Noted)) == 1; });
		CloseAndGoOn(TEXT("a moment after he has fallen"), true);
		Settle(TEXT("and has the game in his hands"), [] { return true; });
		Look(TEXT("he stays fallen, and nobody calls him"), [this, Baton]
		{
			const std::vector<std::string>& Gone = Session().Profile().run.fallen;
			return std::count(Gone.begin(), Gone.end(), HataUnits::ToStd(Noted)) == 1 && Baton()->left == 1 && std::count(Baton()->men.begin(), Baton()->men.end(), HataUnits::ToStd(Noted)) == 0;
		});
		Look(TEXT("never more than seven bodies"), [Arena] { return Arena()->BodiesNow() <= 7; });
		Act([this] { bSlays = true; });
		Until(TEXT("the room is quiet"), [this] { return Said.Contains(TEXT("quiet")); });
		Act([this] { bSlays = false; Counted = Session().Profile().run.orders; });
		Settle(TEXT("and opens"), [this] { return Said.Contains(TEXT("open")); });
		Press(TEXT("in a quiet room the key costs nothing"), EKeys::One, [this, Baton] { return Baton()->left == Counted && Baton()->kind == hata::OrderKind::None; });
		Reload(TEXT("in the room he has won"));
		Settle(TEXT("it is open"), [this] { return Said.Contains(TEXT("open")); });
		Look(TEXT("and he has as many orders as before"), [this, Baton] { return Baton() && Baton()->left == Counted; });
	}

	// ---- The list of the dead ----
	const auto Monk = [Arena] { return OneOf(Arena(), [](const hata::Fighter& F) { return F.def.id == "enemy_monk" && F.phase != hata::Phase::Dead; }); };
	const auto Falls = [Arena](bool bAll)
	{
		for (const hata::Fighter& F : Arena()->World()->Fighters())
		{
			hata::Fighter& One = const_cast<hata::Fighter&>(F);
			if (One.team == hata::Team::Enemy && One.def.id != "enemy_monk" && hata::InFight(One) && One.lies > 0)
			{
				hata::HazardDef Circle;
				Circle.from = Circle.to = One.position;
				Circle.radius = 0.3f;
				Circle.active = 1;
				Circle.damage = 9999.0f;
				Circle.harms = hata::Harms::Enemies;
				Circle.cause = "check";
				const_cast<hata::CombatWorld*>(Arena()->World())->AddHazard(Circle);
				if (!bAll) { return true; }
			}
		}
		return false;
	};
	if (Wanted(TEXT("monk")))
	{
		Orders(0);
		Into(Roll->id, Roll->depthMin);
		Until(TEXT("the monk stands there, and those with him would not be dead at once"), [Arena, Monk] { return Monk() && OneOf(Arena(), [](const hata::Fighter& F) { return F.lies > 0; }); });
		Until(TEXT("one of them falls"), [Arena, Falls] { return LyingIn(Arena()) > 0 || (Falls(false) && false); });
		Look(TEXT("he lies there, his body is still seen, and the room is not quiet"), [this, Arena]
		{
			const hata::Fighter* Lying = OneOf(Arena(), [Arena](const hata::Fighter& F) { return !Arena()->World()->Lies(F.id).empty(); });
			const AHataFighter* Body = Lying ? Arena()->BodyOf(Lying->id) : nullptr;
			return Body && !Body->IsHidden() && !Said.Contains(TEXT("quiet"));
		});
		Until(TEXT("the monk reads his name, and he gets up"), [this, Arena, Monk]
		{
			if (hata::Fighter* Reads = Monk()) { Reads->health = Reads->def.maxHealth; }
			const hata::Fighter* Up = OneOf(Arena(), [](const hata::Fighter& F) { return F.answered && hata::InFight(F); });
			if (!Up && LyingIn(Arena()) == 0 && !Said.Contains(TEXT("quiet")))
			{
				// He has lain there too long, or was the last who could be called.
				if (const hata::Fighter* Next = OneOf(Arena(), [](const hata::Fighter& F) { return F.lies > 0 && hata::InFight(F); })) { const_cast<hata::Fighter*>(Next)->health = 0.5f; }
			}
			return Up != nullptr;
		});

		Into(Roll->id, Roll->depthMin);
		Until(TEXT("all the others of this wave lie there, and the monk stands"), [this, Arena, Falls, Monk]
		{
			const hata::Fighter* Reads = Monk();
			const bool bAll = Reads && LyingIn(Arena()) > 0 && !OneOf(Arena(), [](const hata::Fighter& F) { return F.team == hata::Team::Enemy && F.def.id != "enemy_monk" && hata::InFight(F); });
			if (!bAll) { Falls(true); }
			return bAll;
		});
		Act([this, Arena] { Counted = Arena()->StillToCome(); });
		Idle(30);
		Look(TEXT("the room is not quiet, for he can still call them"), [this] { return !Said.Contains(TEXT("quiet")); });
		Until(TEXT("the monk falls, and all who lie there are dead with him"), [this, Arena, Monk]
		{
			hata::Fighter* Reads = Monk();
			if (!Reads) { return LyingIn(Arena()) == 0; }
			const hata::Fighter* Up = OneOf(Arena(), [](const hata::Fighter& F) { return F.team == hata::Team::Enemy && F.def.id != "enemy_monk" && hata::InFight(F); });
			if (LyingIn(Arena()) == 0 && !Up) { return false; }
			hata::HazardDef Circle;
			Circle.from = Circle.to = Reads->position;
			Circle.radius = 0.3f;
			Circle.active = 1;
			Circle.damage = 9999.0f;
			Circle.harms = hata::Harms::Enemies;
			Circle.cause = "check";
			const_cast<hata::CombatWorld*>(Arena()->World())->AddHazard(Circle);
			return false;
		});
		Act([this] { bSlays = true; });
		Until(TEXT("now it is quiet"), [this] { return Said.Contains(TEXT("quiet")); });
		Act([this] { bSlays = false; });
		Settle(TEXT("and open"), [this] { return Said.Contains(TEXT("open")); });
		Look(TEXT("never more than six against him"), [this] { return Most <= 6; });
	}

	// ---- He at his desk ----
	const TCHAR *const Genkei = TEXT("严景"), *const Alin = TEXT("阿铃");
	const auto Keep = [Arena] { return Arena() && Arena()->Boss() != nullptr; };
	const auto ToHim = [=, this](const TCHAR* What)
	{
		GoInto(Fifth, Fight->id, 4);
		Settle(TEXT("he sets out for the last room"), [this] { return Said.Contains(TEXT("room")); });
		Act([this] { Said.Reset(); Flow().SkipToBoss(); });
		Until(What, [this] { return Said.Contains(TEXT("room")) && Darkness() < 0.02f; });
	};
	if (Wanted(TEXT("genkei")))
	{
		Orders(5);
		Act([this] { std::erase_if(Session().Edit().seenLines, [](const std::string& Line) { return Line.rfind("line_ch5_genkei_", 0) == 0; }); });
		ToHim(TEXT("the last room"));
		Until(TEXT("he speaks before he fights"), [this, Arena, AtLine] { return AtLine("line_ch5_genkei_meet_01")() && Arena()->StepsDone() == 0; });
		Look(TEXT("he sits at the desk, across from her"), [this, Arena, Alin]
		{
			const AHataFighter *He = Arena()->BodyOf(Arena()->BossBodies()[0]), *She = PersonHere(Alin);
			const AHataMarker* Desk = Flow().PointCalled(TEXT("desk"), 0);
			return Arena()->IsStaged(Arena()->BossBodies()[0]) && She && Desk && FVector::Dist2D(He->Feet(), Desk->GetActorLocation()) < 130.0 && FVector::Dist2D(She->Feet(), Desk->GetActorLocation()) < 200.0;
		});
		Act([this, Alin] { Spots = {PersonHere(Alin)->Feet()}; });
		Tap(TEXT("he goes on"), EKeys::Enter, AtLine("line_ch5_genkei_meet_24"));
		Look(TEXT("she takes the ink and goes back"), [this, Alin] { const AHataFighter* She = PersonHere(Alin); return She && FVector::Dist2D(She->Feet(), Spots[0]) > 30.0; });
		Tap(TEXT("he stands up"), EKeys::Enter, AtLine("line_ch5_genkei_meet_25"));
		Settle(TEXT("he fights, on his own feet"), [Arena] { return Arena()->StepsDone() > 0 && !Arena()->IsStaged(Arena()->BossBodies()[0]); });
		Look(TEXT("never more than six bodies with him"), [Arena] { return Arena()->BodiesNow() <= 6; });
		Reload(TEXT("in the fight with him"));
		Look(TEXT("he does not sit there again, and she is out of the way"), [this, Arena, Keep, Alin] { return Keep() && !Arena()->IsStaged(Arena()->BossBodies()[0]) && PersonHere(Alin) != nullptr; });
		// Each part has its own light, and his two men come out of the places that the map has for them.
		Until(TEXT("through all of his parts, up to the last"), [this, Arena]
		{
			const hata::Fighter* Boss = Arena()->BossStands();
			const hata::BrainMemory* Mind = Arena()->BossMemory();
			Counted = FMath::Max(Counted, Arena()->BodiesNow());
			if (Counted > 6) { Fail(FString::Printf(TEXT("%d bodies with the last boss"), Counted)); return false; }
			if (!Boss || !Mind) { return false; }
			if (Mind->bossPhase + 1 >= static_cast<int32>(Arena()->Boss()->phases.size())) { return true; }
			if (hata::InFight(*Boss) && Age % Lasting(240) == Lasting(200)) { const_cast<hata::Fighter*>(Boss)->health = FMath::Min(Boss->health, Boss->def.maxHealth * (Arena()->Boss()->phases[static_cast<size_t>(Mind->bossPhase) + 1].healthBelow - 0.005f)); }
			return false;
		});
		Settle(TEXT("the last part goes on"), [] { return true; });
	}

	// ---- What comes after him ----
	// From the save that his fall leaves behind. Every step is closed in its middle, and begins again there and nowhere else.
	const auto Fallen = [this, Begin, Fifth, &Chapter](bool bChild)
	{
		Begin();
		hata::Profile& Profile = Session().Edit();
		if (bChild) { Profile.SetFlag("flag_ch1_child_named"); }
		Profile.run.active = true;
		Profile.run.chapterId = Fifth;
		for (const hata::RoomDef& Room : Chapter.rooms) { if (Room.kind == hata::RoomKind::Boss) { Profile.run.roomId = Room.id; } }
		Session().Director().DefeatBoss(false);
		Session().SetNote(EFifthNote::VictoryDue, true);
		Session().WriteSave();
	};
	const auto Step = [this](const TCHAR* Name) { return [this, Name] { const FString* Now = Said.Find(TEXT("ending")); return Now && Now->StartsWith(Name); }; };
	const auto Speaks = [this] { return !LineNow().empty() && Darkness() < 0.02f && Flow().Asking() == EFifthAsk::Dialogue; };
	// A page takes no key before it lies there, and one that has been down since then does not count.
	const auto OnThePage = [this, Frames = MakeShared<int32>(0)](bool bPage) { *Frames = bPage ? *Frames + 1 : 0; return *Frames * 60 / Fps; };
	const auto Hear = [this, OnThePage](const FString& What, TFunction<bool()> Good)
	{
		// Through every line and every page, as somebody would who reads slowly and somebody who does not at all.
		Steps.Add({What, [this, OnThePage, Good = MoveTemp(Good)]
		{
			if (Good()) { HoldKey(EKeys::Escape, false); return true; }
			const bool bPage = Flow().Asking() == EFifthAsk::Writing;
			HoldKey(EKeys::Escape, OnThePage(bPage) > 20);
			if (!bPage && Darkness() < 0.02f) { HearOut(); }
			return false;
		}, 3 * Hearing()});
	};
	const auto Closed = [=, this](const TCHAR* Name, const char* FirstLine, const TCHAR* Which)
	{
		CloseAndGoOn(FString::Printf(TEXT("in the middle of it (%s)"), Name), true);
		Until(FString::Printf(TEXT("%s begins again, from its first line"), Which), [=, this] { return Step(Name)() && Speaks() && LineNow() == FirstLine; });
	};
	// Between two steps the last picture stands for a while, and there the menu can open: with the key, or because the game is not in front any more. However long he stays away,
	// nothing goes on behind it.
	const auto StaysAway = [=, this](const TCHAR* Name, bool bInFront)
	{
		const FString Which = Name;
		Hear(Which + TEXT(" is told to its end"), [this, Which] { return Said.FindRef(TEXT("step done")) == TEXT("ending_") + Which; });
		if (bInFront) { Press(TEXT("the menu opens in the picture that comes after ") + Which, EKeys::Escape, [this] { return Flow().Asking() == EFifthAsk::Pause; }); }
		else
		{
			Act([] { HataFlowKeys::Focus(false); });
			Until(TEXT("somebody else comes to the front in the picture that comes after ") + Which, [this] { return Flow().Asking() == EFifthAsk::Pause; });
			Act([] { HataFlowKeys::Focus(true); });
		}
		Act([this] { Spots = {Flow().Ends.Hull}; });
		Steps.Add({TEXT("behind the menu nothing goes on"), [this, Which]
		{
			if (Flow().Asking() != EFifthAsk::Pause || Darkness() > 0.0f || !Said.FindRef(TEXT("ending")).StartsWith(Which) || !Flow().Ends.Hull.Equals(Spots[0], 0.1))
			{
				Fail(FString::Printf(TEXT("%.1f s after the menu was opened the ending goes on behind it (%s): screen %d, black %.2f, %s, the boat has gone %.0f cm"), static_cast<double>(Age) / Fps, *Which,
					static_cast<int32>(Flow().Asking()), Darkness(), *Said.FindRef(TEXT("ending")), FVector::Dist(Flow().Ends.Hull, Spots[0])));
			}
			return Age > Lasting(60 * 16);
		}});
	};
	const auto ComesBack = [this] { Tap(TEXT("he comes back"), EKeys::Escape, [this] { return Flow().Asking() == EFifthAsk::None; }); };
	const auto ToTitle = [this](const FString& Site)
	{
		Act([this] { Said.Reset(); });
		for (const FKey Key : {EKeys::Up, EKeys::Up, EKeys::Enter, EKeys::Right, EKeys::Enter})
		{
			Idle(20);
			Act([Key] { Tap(Key); });
		}
		Until(TEXT("whoever chooses the title in the menu gets there: ") + Site, [this] { return Said.Contains(TEXT("to title")) && Flow().Asking() == EFifthAsk::Title; });
	};
	const auto Files = [this] { FString Text; Session().FinishSaving(); FFileHelper::LoadFileToString(Text, *Session().RecordFile()); return Text; };
	if (Wanted(TEXT("ending")))
	{
		// The fall itself, in the fight.
		Act([this, Begin] { Begin(); });
		Orders(5);
		ToHim(TEXT("the last room, for the end of it"));
		Settle(TEXT("he fights"), [Arena, Keep] { return Keep() && Arena()->StepsDone() > 0; });
		Act([this] { bSlays = true; });
		Until(TEXT("he falls"), [this] { return Said.Contains(TEXT("boss down")); });
		Act([this] { bSlays = false; });
		Look(TEXT("the save knows at once that something is still to be told"), [this] { return hata::EndingOpen(Session().Profile()) && Session().Noted(EFifthNote::VictoryDue) && !Session().Profile().run.active; });
		Until(TEXT("he speaks once more, and nobody is at the ferry"), [=, this] { return Step(TEXT("defeat"))() && Speaks() && AtLine("line_ch5_genkei_defeat_01")() && !Said.Contains(TEXT("hub")); });
		Look(TEXT("he sits against his post"), [this, Seen, Genkei] { return Seen(Genkei)() && Flow().Poses.Contains(PersonHere(Genkei)); });
		Tap(TEXT("he goes on"), EKeys::Enter, [this] { return LineNow() == "line_ch5_genkei_defeat_04"; });
		Closed(TEXT("defeat"), "line_ch5_genkei_defeat_01", TEXT("his last word"));

		Hear(TEXT("then the names, at the desk under the window"), [=, this] { return Step(TEXT("names"))() && Speaks() && AtLine("line_end_names_01")(); });
		Look(TEXT("he has said his last words, and nobody hears them twice"), [this] { return !Session().Noted(EFifthNote::VictoryDue); });
		Look(TEXT("she sits across from him, the clerk stands behind him, and nobody is at the window"), [this, Seen, Alin] { return Seen(Alin)() && Seen(TEXT("柊木"))() && PersonHere(TEXT("勘太")) == nullptr && Flow().Ends.bSeated; });
		Hear(TEXT("it is black for a moment"), [this] { return Said.Contains(TEXT("blink")); });
		Until(TEXT("and light again"), [this] { return Darkness() < 0.02f && !Flow().bDark; });
		Hear(TEXT("one comes up the stairs and looks out"), [=, this] { return AtLine("line_end_names_12")() && Seen(TEXT("勘太"))(); });
		Hear(TEXT("a page"), [this] { return Flow().Asking() == EFifthAsk::Writing; });
		Closed(TEXT("names"), "line_end_names_01", TEXT("the naming, although he was writing"));
		Hear(TEXT("he goes to the window himself"), AtLine("line_end_names_32"));
		Look(TEXT("and stands there"), [this] { return FVector::Dist2D(Flow().Hero()->Feet(), Flow().Ends.Window) < 140.0; });
		Hear(TEXT("and comes back to the desk"), AtLine("line_end_names_41"));
		Look(TEXT("where he sits"), [this] { return FVector::Dist2D(Flow().Hero()->Feet(), Flow().Ends.Desk) < 140.0; });
		Hear(TEXT("his hand falls"), AtLine("line_end_names_75"));
		Look(TEXT("and he does not look up"), [this, Genkei] { const FString* Does = Flow().Poses.Find(PersonHere(Genkei)); return Does && Does->Contains(TEXT("end")); });
		Hear(TEXT("somebody covers him"), [this] { return Said.Contains(TEXT("covers him")); });
		StaysAway(TEXT("names"), false);
		ComesBack();

		Hear(TEXT("the last stroke"), [=, this] { return Step(TEXT("stroke"))() && Speaks() && AtLine("line_end_stroke_01")(); });
		Look(TEXT("nobody is there but the two, and he who sleeps"), [this, Seen, Alin, Genkei] { return Seen(Alin)() && Seen(Genkei)() && PersonHere(TEXT("柊木")) == nullptr && PersonHere(TEXT("勘太")) == nullptr; });
		Hear(TEXT("up to the page"), [this] { return Flow().Asking() == EFifthAsk::Writing; });
		Closed(TEXT("stroke"), "line_end_stroke_01", TEXT("the last stroke"));
		Hear(TEXT("he sleeps"), AtLine("line_end_stroke_11"));
		Hear(TEXT("and she covers him with the banner"), [this] { return Said.FindRef(TEXT("covers him")).Contains(TEXT("red")); });
		StaysAway(TEXT("stroke"), true);
		ComesBack();

		Hear(TEXT("the river"), [=, this] { return Step(TEXT("river"))() && Speaks() && AtLine("line_end_river_01")(); });
		Look(TEXT("his name is whole"), [this] { return Session().Profile().HasFlag("flag_name_whole") && !Session().Profile().HasFlag("flag_boat_left"); });
		Look(TEXT("she stands at the boat, and it is the ferry"), [this, Seen] { return Seen(TEXT("寂舟"))() && Flow().Ends.Room.empty() && !Flow().Ends.Sails.IsEmpty(); });
		Hear(TEXT("somebody goes on board"), [this] { return Said.Contains(TEXT("goes on board")); });
		Closed(TEXT("river"), "line_end_river_01", TEXT("the farewell"));
		Look(TEXT("and everybody is on the bank again"), [this] { return Flow().Ends.Seats.Num() >= 5; });
		Hear(TEXT("the boat leaves"), [this] { return Said.Contains(TEXT("the boat leaves")); });
		Look(TEXT("everybody is in it, and the save knows it at once"), [this] { return Flow().Ends.Sails.Num() >= 8 && Session().Profile().HasFlag("flag_boat_left"); });
		StaysAway(TEXT("river"), true);
		ComesBack();
		Idle(30);
		Look(TEXT("the boat goes on from where it was"), [this] { const double Gone = FVector::Dist(Flow().Ends.Hull, Spots[0]); return Gone > 1.0 && Gone < 100.0; });
		StaysAway(TEXT("river"), false);
		ToTitle(TEXT("while the boat leaves"));
		Tap(TEXT("he goes on"), EKeys::Enter, [this] { return Said.FindRef(TEXT("continue")) == TEXT("ending"); });

		Until(TEXT("the way home"), [=, this] { return Step(TEXT("home"))() && Playing() && Darkness() < 0.02f; });
		Look(TEXT("she is with him, and the old man sits there"), [this, Seen, Alin] { return Seen(Alin)() && Seen(TEXT("作兵卫"))(); });
		Until(TEXT("somebody greets him without being asked"), [this] { return Said.Contains(TEXT("said")); });
		Tap(TEXT("the menu opens here"), EKeys::Escape, [this] { return Flow().Asking() == EFifthAsk::Pause; });
		Tap(TEXT("and closes"), EKeys::Escape, [this] { return Playing(); });
		CloseAndGoOn(TEXT("on the way"), true);
		Until(TEXT("he is at the beginning of the way again"), [=, this] { return Step(TEXT("home"))() && Playing() && Darkness() < 0.02f; });
		Until(TEXT("and they greet him again"), [this] { return Said.FindRef(TEXT("said")).StartsWith(TEXT("line_end_enter_home_01")); });
		const auto ToTheTable = [=, this]
		{
			Act([this, Arena]
			{
				const AHataMarker* Table = Flow().PointCalled(TEXT("bowl"), 0);
				if (!Table) { Fail(TEXT("there is no table at home")); return; }
				const FVector Way = (Flow().Hero()->Feet() - Table->GetActorLocation()).GetSafeNormal2D();
				Arena()->PutPlayer(Arena()->OnGround(Table->GetActorLocation() * FVector(1.0, 1.0, 0.0) + Way * 190.0 + FVector(0.0, 0.0, Flow().Hero()->Feet().Z)), 0.0);
			});
			Until(TEXT("at the table they sit down"), [=, this] { return Speaks() && AtLine("line_end_home_01")(); });
		};
		ToTheTable();
		CloseAndGoOn(TEXT("at the table"), true);
		Until(TEXT("he walks once more"), [=, this] { return Step(TEXT("home"))() && Playing() && Darkness() < 0.02f && Flow().Ends.bWalks; });
		ToTheTable();
		Hear(TEXT("two bowls stand there"), [this] { return Said.Contains(TEXT("two bowls")); });
		Look(TEXT("and are seen from close by, not over his shoulder"), [this]
		{
			const AActor *Both = Flow().Things.FindRef(TEXT("bowls")).Get(), *Camera = Flow().Shot.Get();
			return Both && Camera && !Both->IsHidden() && Flow().Ends.bWide && FVector::Dist(Both->GetActorLocation(), Camera->GetActorLocation()) < 130.0;
		});
		StaysAway(TEXT("home"), true);
		ComesBack();

		Hear(TEXT("the river once more, by day"), [=, this] { return Step(TEXT("ship"))() && Speaks() && AtLine("line_end_ship_01")(); });
		Look(TEXT("nobody but the two, and the boat on the far side"), [this, Seen, Alin] { return Seen(Alin)() && PersonHere(TEXT("寂舟")) == nullptr && FVector::Dist2D(Flow().Ends.Hull, Flow().Hero()->Feet()) > 2000.0; });
		Closed(TEXT("ship"), "line_end_ship_01", TEXT("the last of it"));
		StaysAway(TEXT("ship"), false);
		ToTitle(TEXT("in the last picture of all"));
		Hear(TEXT("then the title"), [this] { return Flow().Asking() == EFifthAsk::Title; });
		Look(TEXT("all of it has been told, once"), [this] { return Session().Profile().ending == hata::EndingStep::Told && Session().Profile().HasFlag("flag_game_ended") && Times.FindRef(TEXT("step done")) == 1; });
		Look(TEXT("and what it took stands beside the save"), [Files] { return Files().Contains(TEXT("\"complete\":true")); });
		Act([this, Files] { Noted = Files(); Said.Reset(); });
		const auto NobodyGone = [this]
		{
			for (const AHataFighter* One : Flow().People) { if (One && !One->IsHidden() && hata::IsGone(Session().Stories(), Session().Profile(), HataUnits::ToStd(One->DisplayName.ToString()))) { return false; } }
			return true;
		};
		Tap(TEXT("he goes back to the ferry"), EKeys::Enter, [this] { return Said.Contains(TEXT("hub")); });
		Settle(TEXT("and can walk about"), [this] { return !Said.Contains(TEXT("ending")); });
		Look(TEXT("nobody who has crossed the river is there"), NobodyGone);
		Reload(TEXT("at the ferry, after all of it"));
		Look(TEXT("nothing of it is told again"), [=, this] { return !Said.Contains(TEXT("ending")) && NobodyGone() && Files() == Noted; });
		// It does not happen any more that the game goes elsewhere behind the menu. If it ever does, what he chooses there still counts.
		Press(TEXT("the menu at the ferry"), EKeys::Escape, [this] { return Flow().Asking() == EFifthAsk::Pause; });
		Act([this] { bDragsHim = true; Said.Reset(); Flow().Travel(UHataFlow::EPlace::Hub); });
		Until(TEXT("another map is loaded under it"), [this] { return Said.Contains(TEXT("hub")) && Darkness() < 0.02f; });
		Act([this] { bDragsHim = false; });
		ToTitle(TEXT("in a menu that is older than the map"));
	}

	// The same for somebody who has met nobody, has the name of the child, and skips everything.
	if (Wanted(TEXT("ending")) || Wanted(TEXT("skipped")))
	{
		Act([Fallen] { Fallen(true); });
		Act([this] { for (const char* Flag : {"flag_met_yoichi", "flag_met_kahei"}) { std::erase(Session().Edit().flags, Flag); } });
		CloseAndGoOn(TEXT("right after his fall"), true);
		// One press leaves one thing: after a page he lets go and presses again, or the talk behind it goes on by itself.
		Steps.Add({TEXT("whoever skips every line and every page comes to the title as well"), [this, Arena, Before = EFifthAsk::None, Frames = 0]() mutable
		{
			const EFifthAsk Now = Flow().Asking();
			const bool bTalk = Now == EFifthAsk::Writing || Now == EFifthAsk::Dialogue;
			Frames = Now == Before ? Frames + 1 : 0;
			Before = Now;
			HoldKey(EKeys::Escape, bTalk && Frames * 60 / Fps > 20);
			if (Flow().Ends.bWalks && Playing() && Darkness() < 0.02f)
			{
				const AHataMarker* Table = Flow().PointCalled(TEXT("bowl"), 0);
				if (Table) { Arena()->PutPlayer(Arena()->OnGround(Table->GetActorLocation() * FVector(1.0, 1.0, 0.0) - Table->GetActorForwardVector() * -170.0 + FVector(0.0, 0.0, Flow().Hero()->Feet().Z)), 0.0); }
			}
			return !bTalk && Flow().Asking() == EFifthAsk::Title;
		}, 60 * 60 * 4});
		Look(TEXT("with all five steps behind him"), [this] { return Session().Profile().ending == hata::EndingStep::Told && Times.FindRef(TEXT("step done")) == 5; });
	}
}
