// What happens in a room besides the fight: words that are said while it goes on, the goal of the room, the pause between two phases of a
// boss, and who has left for good. All of it comes from data; no chapter is named here.
#include "HataFlow.h"
#include "HataArena.h"
#include "HataBodies.h"
#include "HataCharacter.h"
#include "HataFeedback.h"
#include "HataFighter.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Engine/World.h"

namespace
{
	constexpr float SeenToGo = 2.8f;                             // seconds in which one sees a man climb over the wall before the fight begins
	constexpr float PhasePause = 90.0f / hata::kTicksPerSecond;      // DESIGN.md 4: so long everybody stands still between two phases
	constexpr double HouseholdSpeed = 330.0;                         // cm a second, with a child by the hand

	// So long a line stands there: time to find it, and then to read it.
	constexpr float LeastTime = 1.5f;
	float ReadingTime(const FString& Text) { return FMath::Clamp(0.9f + 0.13f * Text.Len(), LeastTime, 5.0f); }

	// Two scenes in which somebody can be met in a room and waits for an answer: after the fight, and before it.
	bool IsMet(const hata::LineDef& Line) { return Line.scene == "room" || Line.scene == "room_before"; }

	bool ListsIt(const std::vector<std::string>& List, std::string_view Id) { return std::find(List.begin(), List.end(), Id) != List.end(); }
	const hata::LineDef* LineCalled(const std::vector<hata::LineDef>& Lines, const std::string& Id)
	{
		const auto Found = std::find_if(Lines.begin(), Lines.end(), [&Id](const hata::LineDef& Line) { return Line.id == Id; });
		return Id.empty() || Found == Lines.end() ? nullptr : &*Found;
	}
	// Everybody who speaks from this line on.
	TArray<FString> VoicesOf(const std::vector<hata::LineDef>& Lines, const hata::LineDef& Opening)
	{
		TArray<FString> Out;
		int32 Length = 0;
		for (const hata::LineDef* Line = &Opening; Line && Length < 100; Line = LineCalled(Lines, Line->next), ++Length) { Out.AddUnique(HataUnits::ToText(Line->speaker)); }
		return Out;
	}
	// The line that opens the talk to which this one belongs.
	const hata::LineDef& TalkOf(const std::vector<hata::LineDef>& Lines, const hata::LineDef& Line)
	{
		const hata::LineDef* At = &Line;
		for (int32 Length = 0; Length < 100; ++Length)
		{
			const auto Before = std::find_if(Lines.begin(), Lines.end(), [At](const hata::LineDef& Other) { return Other.next == At->id; });
			if (Before == Lines.end()) { break; }
			At = &*Before;
		}
		return *At;
	}
	// Whether this life has the flag or can still get it before the chapter ends. What no line sets comes from somewhere else: then nobody is ruled out.
	bool CanStillHave(const std::vector<hata::LineDef>& Lines, const hata::Profile& Profile, const std::string& Flag, std::vector<std::string> Asked = {})
	{
		if (Profile.HasFlag(Flag)) { return true; }
		if (ListsIt(Asked, Flag)) { return false; }
		Asked.push_back(Flag);
		bool bSet = false;
		for (const hata::LineDef& Line : Lines)
		{
			if (!ListsIt(Line.setsFlags, Flag)) { continue; }
			bSet = true;
			const hata::LineDef& Opening = TalkOf(Lines, Line);
			if ((Opening.chapter.empty() || Opening.chapter == Profile.run.chapterId) && std::all_of(Opening.needsFlags.begin(), Opening.needsFlags.end(), [&](const std::string& Needed) { return CanStillHave(Lines, Profile, Needed, Asked); }))
			{
				return true;
			}
		}
		return !bSet;
	}
}

// ---- Before the fight -------------------------------------------------------------------------------------------------------------

// The room can be seen. What somebody says now he says while it begins: nobody waits for a key.
void UHataFlow::BeginFight()
{
	const hata::Profile& Profile = Session().Profile();
	if (!Fight->BossBodies().IsEmpty())
	{
		Player->LockOn(Fight->BodyOf(Fight->BossBodies()[0]));        // nobody should have to look for him
	}
	for (const hata::FighterId Boss : Fight->BossBodies()) { Fight->Unstage(Boss); }
	if (Fight->Goal() || Fight->LivingEnemies() > 0)
	{
		SayAside("room_enter", Profile.lastRun);
	}
	if (const hata::Fighter* Knows = Fight->World()->Find(Fight->Veteran()))
	{
		// Only somebody of the kind that killed him last time may say that he did it.
		hata::RunSummary Last = Profile.lastRun;
		if (Last.killedBy != Knows->def.id) { Last.killedBy.clear(); }
		SayAside("veteran", Last, Fight->BodyOf(Knows->id));
	}
	OpenGoalDoors();
	RosterGoes();
	if (bHeldForHim) { HeldFor = SeenToGo; } else { Fight->Hold(false); }
}

TArray<FString> UHataFlow::SpeakersHere() const
{
	TArray<FString> Out;
	const std::vector<hata::LineDef>& Lines = Session().Script();
	for (const hata::LineDef& Opening : Lines)
	{
		const bool bCanBeTold = std::all_of(Opening.needsFlags.begin(), Opening.needsFlags.end(), [this](const std::string& Flag) { return Session().Profile().HasFlag(Flag); });
		if (!IsMet(Opening) || !bCanBeTold || !ListsIt(Opening.roomIds, Session().Profile().run.roomId)) { continue; }
		for (const FString& Who : VoicesOf(Lines, Opening))
		{
			if (HataBodies::Find(Who) && Who != TEXT("左吉")) { Out.AddUnique(Who); }
		}
	}
	return Out;
}

// Somebody leaves a room for good when a talk in this very room has set a flag that shuts every talk he could still have here. And he has never
// come when all of them hang on something that only an earlier chapter could have brought: whoever was not freed there is not found here.
bool UHataFlow::HasLeft(const FString& Who) const
{
	const std::vector<hata::LineDef>& Lines = Session().Script();
	const hata::Profile& Profile = Session().Profile();
	bool bSpeaksHere = false;
	for (const hata::LineDef& Opening : Lines)
	{
		const bool bGreets = Opening.scene == "room_enter" && Opening.repeatable;
		if (!(IsMet(Opening) || bGreets) || !ListsIt(Opening.roomIds, Profile.run.roomId) || !VoicesOf(Lines, Opening).ContainsByPredicate([this, &Who](const FString& Sound) { return PersonOf(Sound) == PersonOf(Who); }))
		{
			continue;
		}
		const bool bShut = std::any_of(Opening.blocksFlags.begin(), Opening.blocksFlags.end(), [&](const std::string& Flag)
		{
			return Profile.HasFlag(Flag) && std::any_of(Lines.begin(), Lines.end(), [&Flag](const hata::LineDef& Line) { return IsMet(Line) && ListsIt(Line.setsFlags, Flag); });
		});
		if (bGreets)
		{
			// Whoever has a word for everybody who comes in, every time, belongs here, whatever else he has said already: his voice needs a body.
			if (!bShut && std::all_of(Opening.needsFlags.begin(), Opening.needsFlags.end(), [&Profile](const std::string& Flag) { return Profile.HasFlag(Flag); })) { return false; }
			continue;
		}
		bSpeaksHere = true;
		const bool bNeverCame = std::any_of(Opening.needsFlags.begin(), Opening.needsFlags.end(), [&](const std::string& Flag) { return !CanStillHave(Lines, Profile, Flag); });
		if (!bShut && !bNeverCame)
		{
			return false;
		}
	}
	return bSpeaksHere;
}

TArray<FString> UHataFlow::ComeLater() const
{
	TArray<FString> Before, Later;
	const hata::Profile& Profile = Session().Profile();
	const std::vector<const hata::LineDef*> Talk = hata::SelectScene(Session().Script(), Profile, Profile.lastRun, "room");
	bool bAlone = false;
	for (const hata::LineDef* Line : Talk)
	{
		const FString Who = PersonOf(HataUnits::ToText(Line->speaker));
		if (!Before.Contains(Who)) { (bAlone ? Later : Before).AddUnique(Who); }
		bAlone |= std::any_of(Line->setsFlags.begin(), Line->setsFlags.end(), [&Talk](const std::string& Flag) { return ListsIt(Talk.front()->blocksFlags, Flag); });
	}
	return Later;
}

void UHataFlow::ChangePlaces(const std::vector<const hata::LineDef*>& Talk, size_t Line)
{
	const AHataFighter* Speaker = Now == EStage::Room ? SpeakerHere({Talk[Line]}) : nullptr;
	if (!Speaker || !Speaker->IsHidden() || SeenOff.Contains(Speaker))
	{
		return;
	}
	for (AHataFighter* Person : People)
	{
		if (Person && !SeenOff.Contains(Person))
		{
			const bool bStays = Person->IsHidden() || std::any_of(Talk.begin() + Line, Talk.end(), [&](const hata::LineDef* One) { return SpeakerHere({One}) == Person; });
			Person->SetActorHiddenInGame(!bStays);
			Person->SetActorEnableCollision(bStays);
		}
	}
	Fight->LookAtGround();
}

// ---- Said while the game goes on ----------------------------------------------------------------------------------------------------

bool UHataFlow::SayAside(const char* Scene, const hata::RunSummary& Last, AHataFighter* Mouth, int32 Phase, AHataFighter* Over, const hata::OrderTalk* About)
{
	const std::vector<const hata::LineDef*> Chosen = About ? hata::SelectScene(Session().Script(), Session().Profile(), Last, Scene, *About) : hata::SelectScene(Session().Script(), Session().Profile(), Last, Scene, Phase);
	if (Chosen.empty())
	{
		return false;
	}
	Say(TEXT("aside"), FString::Printf(TEXT("%s %s %d lines"), UTF8_TO_TCHAR(Scene), *HataUnits::ToText(Chosen.front()->id), static_cast<int32>(Chosen.size())));
	for (const hata::LineDef* Line : Chosen)
	{
		const FString Who = HataUnits::ToText(Line->speaker);
		const bool bHimself = Who == Player->DisplayName.ToString();
		Asides.Add({HataUnits::ToText(Line->id), Who, HataUnits::ToText(Line->text), Mouth && !(About && bHimself) ? Mouth : bHimself ? Player.Get() : SpeakerHere({Line}), Line == Chosen.front() ? Chosen : std::vector<const hata::LineDef*>(), Line->sound, Over, Scene});
	}
	return true;
}

void UHataFlow::SayOver(const char* Scene, AHataFighter* Mouth, TConstArrayView<const char*> Behind, const hata::OrderTalk* About)
{
	const hata::RunSummary Last = LastFor();
	if ((About ? hata::SelectScene(Session().Script(), Session().Profile(), Last, Scene, *About) : hata::SelectScene(Session().Script(), Session().Profile(), Last, Scene)).empty())
	{
		return;                                                       // nobody breaks off for somebody who has nothing to say here
	}
	const auto bWaits = [Behind](const FAside& One) { return Behind.ContainsByPredicate([&One](const char* Scene) { return One.Scene == Scene; }); };
	if (Asides.ContainsByPredicate(bWaits)) { Asides.RemoveAll([&bWaits](const FAside& One) { return !bWaits(One); }); } else { MakeWay(); }
	const int32 First = Asides.Num();
	SayAside(Scene, Last, Mouth, 0, nullptr, About);
	// These follow each other quickly, and one can break off the other. What has not been told to its end is told another time.
	if (Asides.Num() > First + 1) { Asides.Last().Marks = MoveTemp(Asides[First].Marks); }
	// His own words stand below, as always. So do those of a boss, with his name: over the head of somebody who stands they would come to lie on the row about the banner.
	for (FAside& One : Asides)
	{
		const bool bLord = One.Mouth.IsValid() && Fight->BossBodies().ContainsByPredicate([this, &One](hata::FighterId Id) { return Fight->BodyOf(Id) == One.Mouth.Get(); });
		One.Over = One.Mouth == Player || bLord ? nullptr : One.Mouth;
	}
}

void UHataFlow::MakeWay()
{
	Asides.Reset();
	CutShort();
}

void UHataFlow::CutShort() { AsideFor = FMath::Clamp(LeastTime - AsideAge, 0.0f, AsideFor); }        // what stands there can still be read

void UHataFlow::TickAsides(float DeltaSeconds)
{
	if (Ask != EAsk::None || Screens().Blocking())
	{
		return;                                                       // everything waits behind a screen
	}
	if (bFrozen) { StandForTheTalk(); }                               // not before: he has spoken in the middle of a step
	SeeWhomHeCalls(DeltaSeconds);
	AsideFor -= DeltaSeconds;
	AsideAge += DeltaSeconds;
	if (AsideFor <= 0.0f)
	{
		AsideFor = 0.0f;
		AsideMouth = nullptr;
		if (!AsideSaid.IsEmpty()) { ClimbsAway(AsideSaid); }
		AsideSaid.Reset();
		// Whoever has waited to greet him can have fallen meanwhile. Then nobody says it, and it is still to be said another time.
		Asides.RemoveAll([this](const FAside& One)
		{
			const hata::Fighter* Knows = One.Scene == "veteran" && One.Mouth.IsValid() && Fight.IsValid() && Fight->World() ? Fight->World()->Find(One.Mouth->CoreId) : nullptr;
			return Knows && Knows->phase == hata::Phase::Dead;
		});
		if (!Asides.IsEmpty())
		{
			const FAside One = Asides[0];
			Asides.RemoveAt(0);
			AsideMouth = One.Mouth;
			AsideSaid = Asides.ContainsByPredicate([&One](const FAside& More) { return More.Speaker == One.Speaker; }) ? FString() : One.Id;
			AsideFor = ReadingTime(One.Text);
			AsideAge = 0.0f;
			Screens().ShowSaid(One.Speaker, One.Text, AsideFor - 0.2f, One.Over.Get());
			Say(TEXT("said"), One.Id);
			if (bPaused) { SeeWhoSpeaks(One.Id, One.Mouth.Get()); }
			if (bHeldForHim) { SeeWhoIsShotAt(One.Mouth.Get()); }
			HearLine(One.Sound);
			hata::MarkSeen(One.Marks, Session().Edit());               // a scene that never came to this line will be told another time
			Session().Director().SyncClues();
		}
	}
	if (HeldFor > 0.0f && AsideFor <= 0.0f && Asides.IsEmpty() && (HeldFor -= DeltaSeconds) <= 0.0f) { LetsThemCome(); }
	FrozenFor -= DeltaSeconds;
	if (bFrozen && FrozenFor <= 0.0f && AsideFor <= 0.0f)
	{
		Thaw();
	}
}

// ---- Between two phases of a boss ------------------------------------------------------------------------------------------------------

void UHataFlow::PhasePassed(int32 Phase)
{
	if (Now != EStage::Room || bOver)
	{
		return;
	}
	Session().Director().PassBossPhase(Phase);
	Save();
	Say(TEXT("phase"), FString::Printf(TEXT("%d is over, health %.0f"), Phase + 1, Session().Profile().run.health));
	ShowDawn(Phase + 2, 2.5f);
	MakeWay();
	if (SayAside("boss_phase", Session().Profile().lastRun, nullptr, Phase + 1))
	{
		bFrozen = true;                                                // a boss who has nothing to say goes on without a pause
		FrozenFor = PhasePause;
		Fight->Hold(true);
	}
}

void UHataFlow::Thaw()
{
	if (bFrozen)
	{
		bFrozen = false;
		BackToTheFight();
		Fight->Hold(false);
	}
}

// ---- What a room asks for ---------------------------------------------------------------------------------------------------------------

void UHataFlow::OpenGoalDoors()
{
	const hata::EncounterDef* Goal = Fight->Goal();
	if (!Goal || !Fight->GoalState().running)
	{
		return;
	}
	for (const AHataMarker* Marker : Markers)
	{
		if (!Marker || Marker->Kind != EHataMarker::Point)
		{
			continue;
		}
		const std::string Id = HataUnits::ToStd(Marker->IdText());
		const std::vector<hata::PointDef>& Points = Fight->GoalPoints();
		const auto Found = std::find_if(Points.begin(), Points.end(), [&](const hata::PointDef& Point) { return Point.id == Id && Point.order == Marker->Order; });
		const int32 Index = Found == Points.end() ? INDEX_NONE : static_cast<int32>(Found - Points.begin());
		if (Goal->kind == hata::EncounterKind::StandGuard && Id == "stand")
		{
			PutLamp(EHataMarker::Reward, Marker->GetActorLocation());
		}
		if (Index != INDEX_NONE && Fight->MayPress(Index))
		{
			AddSpot(EHataMarker::Point, Marker->IdText(), TEXT("敲门"), Marker->GetActorLocation(), Marker->Radius, {});
			Usable.Last().Point = Index;
		}
	}
}

// The key is kept pressed at a door. The core decides when he has knocked long enough, and what interrupts him.
void UHataFlow::TickGoal()
{
	HearField();
	AskAtTheBoat();
	Screens().ShowGoal(Fight->Goal(), Fight->GoalState());
	Screens().ShowGuns(Fight->Boss() && Fight->BossMemory() ? hata::GunRows(*Fight->Boss(), *Fight->BossMemory(), *Fight->World()) : std::vector<hata::GunRow>());
	const int32 Wanted = Usable.IsValidIndex(Near) && Ask == EAsk::None && Player->InteractHeld() ? Usable[Near].Point : INDEX_NONE;
	if (Wanted != Knocking)
	{
		if (Knocking != INDEX_NONE) { Fight->Press(Knocking, false); }
		if (Wanted != INDEX_NONE) { Fight->Press(Wanted, true); }
		Knocking = Wanted;
	}
}

void UHataFlow::HearField()
{
	if (Now != EStage::Room || bOver)
	{
		return;
	}
	bool bWrite = false;
	for (const hata::WorldEvent& Event : Fight->FrameEvents())
	{
		bWrite |= HearOrders(Event);
		switch (Event.kind)
		{
			case hata::WorldEventKind::FieldTaken:
				Say(TEXT("field"), HataUnits::ToText(Event.id));
				// He has called his men when it fell, and one of them answers: whoever has it next waits for that.
				if (Event.id == "player") { SayOver("field_yours", nullptr, {"field_fallen"}); } else if (Event.id == "enemy") { SayOver("field_his", nullptr, {"field_fallen"}); }
				break;
			case hata::WorldEventKind::FieldFallen:
				Say(TEXT("field"), TEXT("the banner is down"));
				SayOver("field_fallen");
				break;
			case hata::WorldEventKind::BannerPlanted: Say(TEXT("banner"), TEXT("planted")); break;
			case hata::WorldEventKind::BannerPulled: Say(TEXT("banner"), TEXT("taken back")); break;
			case hata::WorldEventKind::BannerLeft: Say(TEXT("banner"), TEXT("left to them")); break;
			case hata::WorldEventKind::BannerFallen: Say(TEXT("banner"), TEXT("fallen")); break;
			case hata::WorldEventKind::AllyFell:
				if (const hata::Fighter* Friend = Fight->World()->Find(Event.who); Friend && Friend->ordered) { break; }
				Say(TEXT("friend fell"), HataUnits::ToText(Event.id));
				SayOver("encounter_fallen");
				break;
			default: break;
		}
	}
	if (bWrite) { Save(); }
}

void UHataFlow::GoalSays(const hata::EncounterEvent& Event)
{
	using EKind = hata::EncounterEvent::Kind;
	if (Now != EStage::Room || bOver || !Fight->Goal())
	{
		return;
	}
	const std::vector<hata::PointDef>& Points = Fight->GoalPoints();
	if (UHataFeedback* Feedback = Player->GetWorld()->GetSubsystem<UHataFeedback>())
	{
		Feedback->Encounter(Event, Points, Fight->Goal()->round);
	}
	switch (Event.kind)
	{
		case EKind::Wave: Say(TEXT("goal"), FString::Printf(TEXT("%d enemies come in"), static_cast<int32>(Event.enemies.size()))); break;
		case EKind::Left:
			if (AtFerry())
			{
				Say(TEXT("goal"), FString::Printf(TEXT("he goes on board before the others, %d have"), Fight->GoalState().reached));
				bLeftFirst = true;                                     // RoomQuiet follows in this very step
				ClearSpots();
				break;
			}
			Say(TEXT("goal"), TEXT("he has left his post"));
			ClearSpots();
			MakeWay();
			SayAside("encounter_left", Session().Profile().lastRun);
			break;
		case EKind::Knocked:
			Say(TEXT("goal"), FString::Printf(TEXT("door %d is open"), Fight->GoalState().reached));
			ClearSpots();
			OpenGoalDoors();
			MakeWay();
			SayAside("encounter_door", Session().Profile().lastRun);
			if (Event.point >= 0 && Event.point < static_cast<int32>(Points.size()))
			{
				Households.Add(HataUnits::ToWorld(Points[static_cast<size_t>(Event.point)].at, Player->Feet().Z));
			}
			break;
		case EKind::Comes: Say(TEXT("goal"), FString::Printf(TEXT("somebody comes who belongs to point %d"), Event.point)); break;
		case EKind::Bell:
			Say(TEXT("goal"), TEXT("the bell has been rung"));
			MakeWay();
			SayAside("encounter_bell", Session().Profile().lastRun);
			break;
		case EKind::Settled:
			Say(TEXT("goal"), FString::Printf(TEXT("one sits down at point %d"), Event.point));
			MakeWay();
			SayAside("encounter_settled", Session().Profile().lastRun, nullptr, 0, Fight->BodyOf(Event.who));       // it is one of them who speaks, whichever: the words stand over the one who sits
			break;
		case EKind::Paced:
			if (Event.count == 0) { Say(TEXT("goal"), TEXT("back to the stone")); } else if (Event.count % 10 == 0) { Say(TEXT("goal"), FString::Printf(TEXT("step %d"), Event.count)); }
			break;
		case EKind::Opened:
			Say(TEXT("goal"), TEXT("the ground gives way"));
			MakeWay();
			SayAside("encounter_opened", Session().Profile().lastRun);
			FallInto(Event.point);
			break;
		case EKind::Seized:
			Say(TEXT("goal"), TEXT("the banner is his"));
			SayOver("encounter_seized", Fight->BodyOf(Event.who));
			break;
		case EKind::Asks:
			Say(TEXT("goal"), TEXT("who stays"));
			SayOver("encounter_order");
			break;
		case EKind::Ordered:
			Say(TEXT("goal"), TEXT("the two stay"));
			// The question ends with his own words, and they are the order. Whoever is at the boat before the others have finished says them now.
			Asides.RemoveAll([this](const FAside& One) { return One.Mouth != Player; });
			CutShort();
			SayOver("encounter_ordered", nullptr, {"encounter_order"});
			TheyStay();
			break;
		case EKind::Boarded:
			Say(TEXT("goal"), FString::Printf(TEXT("%d on board"), Event.count));
			OneBoards(Event.count);
			SayOver("encounter_boarded", nullptr, {"encounter_ordered"});
			break;
		case EKind::Done:
			Say(TEXT("goal"), Event.well ? TEXT("done well") : TEXT("done"));
			ClearSpots();
			if (AtFerry() && Event.well)
			{
				BoatLeaves();
				SayAside("encounter_full", Session().Profile().lastRun);       // after the words of the last one
			}
			break;
		default: break;
	}
}

// The people behind the doors, made while the picture is still black. Two bodies are enough: only one household is on the road at a time,
// and the picture holds no more beside those who fight.
void UHataFlow::PrepareHousehold()
{
	const std::vector<hata::LineDef>& Lines = Session().Script();
	const auto Villager = std::find_if(Lines.begin(), Lines.end(), [this](const hata::LineDef& Line) { return Line.scene == "encounter_door" && ListsIt(Line.roomIds, Session().Profile().run.roomId); });
	if (!Fight->Goal() || Fight->Goal()->kind != hata::EncounterKind::Warn || Villager == Lines.end())
	{
		return;
	}
	const FString Who = HataUnits::ToText(Villager->speaker);
	const FHataBody* Known = HataBodies::Find(Who);
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < 2; ++i)
	{
		AHataFighter* Body = Player->GetWorld()->SpawnActor<AHataFighter>(Player->GetActorLocation() - FVector(0.0, 0.0, 2000.0), FRotator::ZeroRotator, Always);
		Body->Appear(HataBodies::LookIn(TEXT("npc_") + (Known ? Known->Id : Who), HataUnits::ToText(Session().Profile().run.roomId)), FText::FromString(Who), 0.3f, hata::Rank::Peasant);
		Body->SetActorHiddenInGame(true);
		Household.Add(Body);
	}
}

void UHataFlow::SendHousehold(const FVector& Door)
{
	const AHataMarker* Out = nullptr;                                  // away from the torches: the way out that is farthest from here
	for (const AHataMarker* Marker : Markers)
	{
		if (Marker && Marker->Kind == EHataMarker::Door && (!Out || FVector::Dist2D(Marker->GetActorLocation(), Door) > FVector::Dist2D(Out->GetActorLocation(), Door))) { Out = Marker; }
	}
	double MissedBy = 0.0;
	const TArray<FVector> Way = Out && !Household.IsEmpty() ? Fight->Ground().FindWay(Door, Out->GetActorLocation(), MissedBy) : TArray<FVector>();
	for (int32 i = 0; Way.Num() > 1 && i < Household.Num(); ++i)
	{
		if (AHataFighter* Body = Household[i].Get())
		{
			Body->Place(Way[0], (Way[1] - Way[0]).Rotation().Yaw, FVector::ZeroVector);
			Walkers.Add({Body, Way, 0, 0.9f * i, HouseholdSpeed, TEXT("flee"), true});
		}
	}
}

void UHataFlow::TickWalkers(float DeltaSeconds)
{
	if (!Households.IsEmpty() && !Walkers.ContainsByPredicate([](const FWalker& One) { return One.bHousehold; }))
	{
		const FVector Door = Households[0];
		Households.RemoveAt(0);
		SendHousehold(Door);
	}
	if (Fight->Holding() || Ask == EAsk::Pause)
	{
		return;                                                       // while others talk they walk on: a talk can begin when a household is on its way
	}
	for (int32 i = Walkers.Num() - 1; i >= 0; --i)
	{
		FWalker& One = Walkers[i];
		AHataFighter* Body = One.Body.Get();
		if (Body && Body->CoreId != hata::kNoFighter)
		{
			Walkers.RemoveAt(i);                                       // an order has called him while he was still walking off
			continue;
		}
		One.Wait -= DeltaSeconds;
		if (Body && One.Wait > 0.0f)
		{
			continue;                                                  // the second one still stands in the door
		}
		const FVector Feet = Body ? Body->Feet() : FVector::ZeroVector;
		while (One.Way.IsValidIndex(One.At) && FVector::Dist2D(Feet, One.Way[One.At]) < 30.0) { ++One.At; }
		if (!Body || !One.Way.IsValidIndex(One.At))
		{
			if (Body) { Body->SetActorHiddenInGame(true); }
			Walkers.RemoveAt(i);
			continue;
		}
		const FVector Step = (One.Way[One.At] - Feet).GetClampedToMaxSize(One.Speed * DeltaSeconds);
		Body->SetActorHiddenInGame(false);
		Body->Place(Feet + Step, Step.Rotation().Yaw, DeltaSeconds > 0.0f ? Step / DeltaSeconds : FVector::ZeroVector);
		hata::Fighter Runs = Standing;
		Runs.position = HataUnits::ToCore(Feet);
		Runs.facing = HataUnits::ToFacing(Step.Rotation());
		Body->Show(Runs, One.State, 0.0f);
	}
}
