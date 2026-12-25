// The third part of -HataFlowCheck: what came with chapter 3. As in the second one, a room is looked up by what it has, and what is said by the
// "story" of the chapter. What needs a map (the slope, a lamp, a table to write at) is left out in a room that has none.
#include "HataFlowCheck.h"
#include "HataArena.h"
#include "HataBodies.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PointLight.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using EThirdAsk = UHataFlow::EAsk;
using EThirdStage = UHataFlow::EStage;

namespace
{
	const hata::LineDef* FindLine(const std::vector<hata::LineDef>& Lines, const std::string& Id)
	{
		const auto Found = std::find_if(Lines.begin(), Lines.end(), [&Id](const hata::LineDef& Line) { return Line.id == Id; });
		return Found == Lines.end() ? nullptr : &*Found;
	}

	// The first line of the talk that has this line somewhere in it.
	const hata::LineDef* OpeningOf(const std::vector<hata::LineDef>& Lines, const std::string& Id)
	{
		for (const hata::LineDef& Opening : Lines)
		{
			const hata::LineDef* Line = Opening.roomIds.empty() ? nullptr : &Opening;
			for (int32 Length = 0; Line && Line->id != Id && Length < 100; ++Length) { Line = FindLine(Lines, Line->next); }
			if (Line && Line->id == Id) { return &Opening; }
		}
		return nullptr;
	}

	std::string RoomOfLine(const std::vector<hata::LineDef>& Lines, const std::string& Id)
	{
		const hata::LineDef* Opening = OpeningOf(Lines, Id);
		return Opening ? Opening->roomIds.front() : std::string();
	}

	int32 BodiesIn(const UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AHataFighter> It(World); It; ++It) { ++Count; }
		return Count;
	}

	// The lamps of the map near that place: how many there are, or how many of them burn.
	int32 LampsNear(const UWorld* World, const FVector& Where, bool bBurning)
	{
		int32 Count = 0;
		for (TActorIterator<APointLight> It(World); It; ++It)
		{
			Count += FVector::Dist2D(It->GetActorLocation(), Where) < 250.0 && (!bBurning || It->PointLightComponent->IsVisible());
		}
		return Count;
	}

	// The swords of somebody that can be seen: in his hands, or in their sheaths.
	int32 BladesOf(const AHataFighter* Body, bool bInSheath)
	{
		TArray<UStaticMeshComponent*> Parts;
		if (Body) { Body->GetComponents(Parts); }
		int32 Count = 0;
		for (const UStaticMeshComponent* Part : Parts)
		{
			Count += Part->GetStaticMesh() && Part->GetStaticMesh()->GetName() == TEXT("SM_Katana_A") && Part->IsVisible() && !Part->bHiddenInGame && (Part->GetAttachSocketName() == TEXT("pelvis")) == bInSheath;
		}
		return Count;
	}

	// Something with this mesh that can be seen on him.
	bool HasWithHim(const AHataFighter* Body, const FString& Mesh)
	{
		TArray<UStaticMeshComponent*> Parts;
		if (Body) { Body->GetComponents(Parts); }
		return !Mesh.IsEmpty() && Parts.ContainsByPredicate([&Mesh](const UStaticMeshComponent* Part) { return Part->GetStaticMesh() && Part->GetStaticMesh()->GetName() == Mesh && Part->IsVisible() && !Part->bHiddenInGame; });
	}

	// How far a thing with this mesh is from the fingers of his right hand, in centimetres: whatever he holds goes through them.
	double FromHisHand(const AHataFighter* Body, const FString& Mesh)
	{
		TArray<USceneComponent*> Parts;
		if (Body) { Body->Visual->GetChildrenComponents(true, Parts); }
		USceneComponent** Skin = Parts.FindByPredicate([](const USceneComponent* Part) { return Part->DoesSocketExist(TEXT("middle_02_r")); });
		double Nearest = 1000.0;
		for (const USceneComponent* Part : Parts)
		{
			const UStaticMeshComponent* Piece = Cast<UStaticMeshComponent>(Part);
			if (!Skin || !Piece || !Piece->IsVisible() || !Piece->GetStaticMesh() || Piece->GetStaticMesh()->GetName() != Mesh) { continue; }
			const FBox Box = Piece->GetStaticMesh()->GetBoundingBox();
			const FTransform At = Piece->GetComponentTransform();
			Nearest = FMath::Min(Nearest, FMath::PointDistToSegment((*Skin)->GetSocketLocation(TEXT("middle_02_r")), At.TransformPosition(FVector(Box.Min.X, 0.0, 0.0)), At.TransformPosition(FVector(Box.Max.X, 0.0, 0.0))));
		}
		return Nearest;
	}

	// Somebody of a room of this chapter to whom only an earlier chapter can have led him: who it is, where, and the flag that chapter sets.
	struct FHeldOver { std::string Room, Flag; FString Who; };
	TOptional<FHeldOver> OnlyFromBefore(const hata::ChapterDef& Chapter, const std::vector<hata::LineDef>& Lines)
	{
		const auto SetIn = [&Lines](const std::string& Flag, const std::string& Start)
		{
			return std::any_of(Lines.begin(), Lines.end(), [&](const hata::LineDef& One) { return One.id.starts_with(Start) && std::find(One.setsFlags.begin(), One.setsFlags.end(), Flag) != One.setsFlags.end(); });
		};
		for (const hata::RoomDef& Room : Chapter.rooms)
		{
			for (const hata::LineDef& Line : Lines)
			{
				if (Room.kind != hata::RoomKind::Rest || Line.scene != "room" || std::find(Line.roomIds.begin(), Line.roomIds.end(), Room.id) == Line.roomIds.end()) { continue; }
				for (const std::string& Flag : Line.needsFlags)
				{
					if (SetIn(Flag, "line_") && !SetIn(Flag, "line_" + Chapter.id)) { return FHeldOver{Room.id, Flag, HataUnits::ToText(Line.speaker)}; }
				}
			}
		}
		return {};
	}
}

std::string UHataFlowCheck::LineNow() const { return Flow().Asking() == EThirdAsk::Dialogue && !Flow().Spoken.empty() ? Flow().Spoken[Flow().SpokenNow]->id : std::string(); }

AHataFighter* UHataFlowCheck::PersonHere(const FString& Name) const
{
	const TObjectPtr<AHataFighter>* Found = Flow().People.FindByPredicate([&Name](const AHataFighter* One) { return One && !One->IsHidden() && One->DisplayName.ToString() == Name; });
	return Found ? Found->Get() : nullptr;
}

void UHataFlowCheck::PlanThird()
{
	if (Session().Content().chapters.size() < 3)
	{
		return;
	}
	const hata::ChapterDef& Chapter = Session().Content().chapters[2];
	const std::string Third = Chapter.id;
	const hata::ChapterStory* const Story = Session().StoryOf(Third);
	const std::vector<hata::LineDef>& Lines = Session().Script();
	const auto Asking = [this](EThirdAsk Ask) { return [this, Ask] { return Flow().Asking() == Ask; }; };
	const auto Arena = [this] { return Flow().Arena(); };
	const auto Slay = [this](bool bOn) { Act([this, bOn] { bSlays = bOn; }); };
	const auto Goal = [this](const TCHAR* Start) { return [this, Start] { return Said.FindRef(TEXT("goals")).Contains(FString(TEXT("|")) + Start); }; };
	const auto Into = [this, Third](const std::string& Room, int32 Depth, int32 Group = 0)
	{
		GoInto(Third, Room, Depth, {}, Group);
		Settle(FString::Printf(TEXT("he goes into %s at depth %d"), *HataUnits::ToText(Room), Depth), [this] { return Said.Contains(TEXT("room")); });
	};
	const auto Reload = [this](const FString& When)
	{
		CloseAndGoOn(When);
		Settle(TEXT("and has the game in his hands"), [] { return true; });
	};
	const auto Falls = [this](TFunctionRef<bool(const hata::Fighter&)> Who)
	{
		for (const hata::Fighter& F : Flow().Arena()->World()->Fighters())
		{
			hata::Fighter& Enemy = const_cast<hata::Fighter&>(F);
			if (Enemy.team == hata::Team::Enemy && hata::InFight(Enemy) && Who(Enemy)) { Enemy.health = 0.0f; Enemy.phase = hata::Phase::Dead; }
		}
	};
	// A room that he has won and in which everything has been said is only open when he comes back to it.
	const auto NothingNew = [=, this](const FString& When)
	{
		Reload(When);
		Settle(TEXT("the room is open"), [this] { return Said.Contains(TEXT("open")); });
		Look(TEXT("and nobody tells it again"), [this] { return !Said.FindRef(TEXT("scene")).StartsWith(TEXT("room")); });
	};
	const auto MostBodies = [this] { Look(TEXT("never more than seven bodies"), [this] { return Most <= 6; }); };

	// -HataFlowCheckOnly=mound does only that one of the parts below.
	FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("-HataFlowCheckOnly="), Only);
	const auto Wanted = [Only](const TCHAR* Part) { return Only.IsEmpty() || Only == Part; };

	Act([this, Third]
	{
		Session().StartNewGame();
		hata::Profile& Profile = Session().Edit();
		Profile.rank = Session().FindChapter(Third)->startRank;
		Profile.runs = 6;
		for (const hata::ChapterDef& Before : Session().Content().chapters)
		{
			Profile.unlockedChapters.push_back(Before.id);
			if (Before.id == Third) { break; }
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
	Settle(TEXT("the ferry before the third chapter"), [this] { return Said.Contains(TEXT("hub")); });
	Look(TEXT("the door leads on to it"), [this, Third]
	{
		const UHataFlow::FSpot* Door = Flow().Usable.FindByPredicate([](const UHataFlow::FSpot& One) { return One.Kind == EHataMarker::Door; });
		return Door && Door->Prompt == Flow().SetOutWords(Third) && Flow().OpenChapters().front() == Third;
	});
	Look(TEXT("nothing lies there of what has not happened yet"), [this] { return Flow().Things.IsEmpty(); });
	if (Wanted(TEXT("things")))
	{
		Act([this]
		{
			for (const FHataThing& One : HataBodies::Things()) { Session().Edit().SetFlag(One.Flag); }
			Flow().RefreshHub();
			for (const TPair<FString, TWeakObjectPtr<AActor>>& One : Flow().Things)      // to where the pictures show it
			{
				const FVector There = One.Value->GetActorLocation(), Place = There + FVector(120.0, -130.0, 0.0);
				Flow().Arena()->PutPlayer(Flow().Arena()->OnGround(FVector(Place.X, Place.Y, Flow().Hero()->Feet().Z)), (There - Place).Rotation().Yaw - 16.0);
			}
		});
		Idle(60);
		Look(TEXT("and everything that has"), [this] { return Flow().Things.Num() == HataBodies::Things().Num() && !HataBodies::Things().IsEmpty(); });
		Act([this] { for (const FHataThing& One : HataBodies::Things()) { std::erase(Session().Edit().flags, One.Flag); } });
	}

	// ---- Somebody runs away in the middle of a talk ----
	const hata::LineDef* const Runs = Wanted(TEXT("runs")) && Story && !Story->fleeLines.empty() ? FindLine(Lines, Story->fleeLines.front()) : nullptr;
	if (Runs)
	{
		const FString Who = HataUnits::ToText(Runs->speaker);
		const std::string With = Runs->id, After = Runs->next;
		Into(RoomOfLine(Lines, With), 1);
		Slay(true);
		Until(TEXT("the talk of the first room"), [this] { return !LineNow().empty() && Said.FindRef(TEXT("scene")).StartsWith(TEXT("room")); });
		Slay(false);
		Look(Who + TEXT(" stands there"), [this, Who] { return PersonHere(Who) != nullptr; });
		Tap(TEXT("he shouts"), EKeys::Enter, [this, With] { return LineNow() == With; });
		Look(TEXT("and still stands there"), [this, Who] { return PersonHere(Who) != nullptr && Flow().Walkers.IsEmpty(); });
		Tap(TEXT("then he runs"), EKeys::Enter, [this, Who, After] { return LineNow() == After && !PersonHere(Who) && Flow().Walkers.Num() == 1; });
		Act([this] { Spots = {Flow().Walkers[0].Body->Feet()}; });
		Idle(30);
		Look(TEXT("while the others go on talking"), [this] { return !LineNow().empty() && Flow().Walkers.Num() == 1 && FVector::Dist2D(Spots[0], Flow().Walkers[0].Body->Feet()) > 60.0; });
		Until(TEXT("and has gone through a door"), [this] { return Flow().Walkers.IsEmpty(); });
		Settle(TEXT("the room opens"), [this] { return Said.Contains(TEXT("open")); });
		NothingNew(TEXT("after that talk"));
		Look(Who + TEXT(" has not come back"), [this, Who] { return PersonHere(Who) == nullptr; });
	}

	// ---- One after the other ----
	if (const hata::RoomDef* Alone = !Wanted(TEXT("alone")) ? nullptr : RoomWith(Chapter, [](const hata::RoomDef& Room) { return Room.alone > 0; }))
	{
		const int32 Others = static_cast<int32>(Alone->groups[0].size()) - Alone->alone;
		const auto Wait = [this, Others, One = Alone->alone] { return Flow().Arena()->Onlookers().Num() == Others && Flow().Arena()->StillToCome() == Others && Flow().Arena()->LivingEnemies() == One; };
		Into(Alone->id, 5);
		Look(TEXT("one fights and the others wait"), Wait);
		Look(TEXT("they can be seen, and stand away from him and from each other"), [this]
		{
			Spots.Reset();
			bool bGood = true;
			for (const AHataFighter* One : Flow().Arena()->Onlookers())
			{
				bGood &= !One->IsHidden() && One->GetActorEnableCollision() && FVector::Dist2D(One->Feet(), Flow().Hero()->Feet()) > 350.0;
				for (const FVector& Other : Spots) { bGood &= FVector::Dist2D(One->Feet(), Other) > 200.0; }
				Spots.Add(One->Feet());
			}
			return bGood;
		});
		Look(TEXT("from where he comes in he sees how many there are"), [this]
		{
			const FRotator Looks(0.0, Flow().Hero()->GetControlRotation().Yaw, 0.0);
			const FVector Eye = Flow().Arena()->EyeBehindHim();
			FCollisionQueryParams Bodies(SCENE_QUERY_STAT(HataFlowCheckView), false);
			for (TActorIterator<AHataFighter> It(Flow().GetWorld()); It; ++It) { Bodies.AddIgnoredActor(*It); }
			for (const AHataFighter* One : Flow().Arena()->Onlookers())
			{
				const FVector Breast = One->Feet() + FVector(0.0, 0.0, 120.0);
				if (((Breast - Eye).GetSafeNormal2D() | Looks.Vector()) < 0.85 || Flow().GetWorld()->LineTraceTestByChannel(Eye, Breast, ECC_Visibility, Bodies)) { return false; }
			}
			return true;
		});
		Idle(150);
		Look(TEXT("they have not moved"), [this]
		{
			const TArray<AHataFighter*> Now = Flow().Arena()->Onlookers();
			return Now.Num() == Spots.Num() && !Now.ContainsByPredicate([this](const AHataFighter* One) { return !Spots.ContainsByPredicate([One](const FVector& Was) { return FVector::Dist2D(One->Feet(), Was) < 3.0; }); });
		});
		Act([Falls] { Falls([](const hata::Fighter&) { return true; }); });
		Until(TEXT("the next step forward from where they stood, the last two of them together"), [this, Others]
		{
			const int32 Came = Flow().Arena()->LivingEnemies();
			if (!Came) { return false; }
			for (const hata::Fighter& F : Flow().Arena()->World()->Fighters())
			{
				const FVector Feet = Flow().Arena()->FeetOf(F.id);
				if (F.team == hata::Team::Enemy && hata::InFight(F) && !Spots.ContainsByPredicate([&Feet](const FVector& Was) { return FVector::Dist2D(Feet, Was) < 60.0; })) { Fail(TEXT("he comes from somewhere else")); }
			}
			return Came + Flow().Arena()->Onlookers().Num() == Others;
		});
		Reload(TEXT("between the first of them and the second"));
		Look(TEXT("they wait there again"), Wait);
		Slay(true);
		Until(TEXT("all of them have had their turn"), [this] { return Said.Contains(TEXT("quiet")); });
		Slay(false);
		Look(TEXT("nobody waits any more"), [this] { return Flow().Arena()->Onlookers().IsEmpty(); });
		Settle(TEXT("the way is free"), [this] { return Said.Contains(TEXT("open")); });
		NothingNew(TEXT("after the last of them"));
	}

	// ---- Whom an earlier chapter has brought here, or not ----
	if (const TOptional<FHeldOver> One = OnlyFromBefore(Chapter, Lines); One && Wanted(TEXT("before")))
	{
		const auto Marked = [this, Who = One->Who] { return Flow().Markers.ContainsByPredicate([&Who](const AHataMarker* Marker) { return Marker && Marker->Kind == EHataMarker::Npc && Marker->IdText() == Who; }); };
		Act([this, Flag = One->Flag] { std::erase(Session().Edit().flags, Flag); });
		Into(One->Room, 5);
		Look(One->Who + TEXT(" is not there when he has never met her"), [this, Who = One->Who] { return PersonHere(Who) == nullptr; });
		Act([this, Flag = One->Flag] { Session().Edit().SetFlag(Flag); });
		Into(One->Room, 5);
		Look(TEXT("and is when he has"), [this, Marked, Who = One->Who] { return !Marked() || PersonHere(Who) != nullptr; });
	}

	// ---- On the fork ----
	int32 WithFork = 0;
	const hata::RoomDef* const Forks = RoomWith(Chapter, [&WithFork](const hata::RoomDef& Room)
	{
		for (size_t i = 0; Room.kind == hata::RoomKind::Combat && Room.encounter.kind == hata::EncounterKind::None && i < Room.groups.size(); ++i)
		{
			if (std::find(Room.groups[i].begin(), Room.groups[i].end(), "enemy_grappler") != Room.groups[i].end()) { WithFork = static_cast<int32>(i); return true; }
		}
		return false;
	});
	if (Forks && Wanted(TEXT("fork")))
	{
		const auto Held = [this] { const hata::Fighter& Me = *Flow().Arena()->PlayerState(); return Me.phase == hata::Phase::Held && Flow().Arena()->MechanicOf(Me.heldBy) == TEXT("grappler_hold"); };
		Into(Forks->id, 4, WithFork);
		Act([Falls] { Falls([](const hata::Fighter& F) { return F.def.id != "enemy_grappler"; }); });
		Until(TEXT("a man with a fork has caught him"), Held);
		Idle(45);
		Look(TEXT("he hangs at the end of its shaft"), [this, Held]
		{
			const double Apart = FVector::Dist2D(Flow().Arena()->FeetOf(Flow().Arena()->PlayerState()->id), Flow().Arena()->FeetOf(Flow().Arena()->PlayerState()->heldBy));
			return Held() && FMath::Abs(Apart - 220.0) < 15.0;
		});
		Slay(true);
		Until(TEXT("he is free when the other one has fallen"), [this] { return Flow().Arena()->Quiet() && Flow().Arena()->PlayerState()->phase == hata::Phase::Idle; });
		Slay(false);
		MostBodies();
	}

	// ---- The bell, and the window behind it ----
	if (const hata::RoomDef* Bell = !Wanted(TEXT("bell")) ? nullptr : RoomWith(Chapter, [](const hata::RoomDef& Room) { return Room.encounter.kind == hata::EncounterKind::Bell; }))
	{
		const int32 Group = static_cast<int32>(Bell->groups[0].size());
		const auto Begins = [this, Group] { return Flow().Arena()->GoalState().running && Flow().Arena()->LivingEnemies() + Flow().Arena()->StillToCome() <= Group + 1; };
		const auto Runner = [this] { for (const auto& [Id, Body] : Flow().Arena()->AllBodies()) { if (Flow().Arena()->Director.Leads(Id)) { return Id; } } return hata::kNoFighter; };
		const auto AtHome = [this](bool bThere)
		{
			int32 Known = 0;
			for (const AHataMarker* Marker : Flow().Markers)
			{
				if (!Marker || Marker->Kind != EHataMarker::Npc) { continue; }
				++Known;
				const bool bBurns = LampsNear(Flow().GetWorld(), Marker->GetActorLocation(), true) > 0, bAny = LampsNear(Flow().GetWorld(), Marker->GetActorLocation(), false) > 0;
				if ((PersonHere(Marker->IdText()) != nullptr) != bThere || (bAny && bBurns != bThere)) { return false; }
			}
			return Known > 0 || !bThere;                          // a plain place has nobody who would not speak
		};
		Act([this, Room = Bell->id]
		{
			// She knows him: then she is one of those who can speak in this room.
			for (const hata::LineDef& Line : Session().Script())
			{
				if (Line.scene != "room" || Line.maxDepth > 100 || std::find(Line.roomIds.begin(), Line.roomIds.end(), Room) == Line.roomIds.end()) { continue; }
				for (const std::string& Flag : Line.needsFlags) { Session().Edit().SetFlag(Flag); }
				if (!Line.needsFlags.empty()) { break; }
			}
		});
		Into(Bell->id, 8);
		Look(TEXT("somebody still sits at work behind the window"), [AtHome] { return AtHome(true); });
		Look(TEXT("those whom the bell calls are not there"), Begins);
		Look(TEXT("everybody whom the bell can call has a body already"), [this] { Counted = BodiesIn(Flow().GetWorld()); return Flow().Arena()->Reserve.Num() >= static_cast<int32>(Flow().Arena()->Director.Called().size()); });
		Until(TEXT("one of them runs"), [Runner] { return Runner() != hata::kNoFighter; });
		Act([this] { Since = Flow().Arena()->AllBodies().Num(); });
		Until(TEXT("nobody stops him, and it rings"), Goal(TEXT("the bell")));
		Until(TEXT("they come in"), [this] { return Flow().Arena()->AllBodies().Num() > Since; });
		Look(TEXT("and none of them was made in the middle of the fight"), [this] { return BodiesIn(Flow().GetWorld()) == Counted; });
		Reload(TEXT("while the bell rings"));
		Look(TEXT("he runs once more"), Begins);
		Look(TEXT("she still sits there"), [AtHome] { return AtHome(true); });
		Until(TEXT("he is there"), [Runner] { return Runner() != hata::kNoFighter; });
		Act([Falls] { Falls([](const hata::Fighter&) { return true; }); });
		Until(TEXT("stopped, and the bell stays silent"), [this, Goal] { return Said.Contains(TEXT("quiet")) && Session().Profile().run.encounterWell && Goal(TEXT("done well"))(); });
		Settle(TEXT("then the room opens"), [this] { return Said.Contains(TEXT("open")); });
		MostBodies();
		Into(Bell->id, 9);
		Look(TEXT("one door later the window is dark"), [AtHome] { return AtHome(false); });
	}

	// ---- Somebody who sits with her back to the door, and has him write ----
	const hata::LineDef* const Turns = Story && Wanted(TEXT("writes")) ? FindLine(Lines, Story->turnLine) : nullptr;
	if (Turns)
	{
		const std::string Room = RoomOfLine(Lines, Turns->id), With = Turns->id, Dark = Story->darkLine;
		const FString Who = HataUnits::ToText(Turns->speaker);
		const auto Back = [this, Who] { return Flow().BackTurned(PersonHere(Who)); };
		const auto Talks = [this] { return !LineNow().empty() && Said.FindRef(TEXT("scene")).StartsWith(TEXT("room")); };
		const auto Lamp = [this, Who](bool bBurning) { const AHataFighter* She = PersonHere(Who); return She ? LampsNear(Flow().GetWorld(), She->Feet(), bBurning) : -1; };
		Act([this, Opening = OpeningOf(Lines, With)]                // as if he had never been here
		{
			for (const std::string& Flag : Opening->blocksFlags) { std::erase(Session().Edit().flags, Flag); }
			std::erase(Session().Edit().seenLines, Opening->id);
		});
		GoInto(Third, Room, 8);
		Until(TEXT("the talk begins by itself"), Talks);
		Act([this, Who] { Since = PersonHere(Who) ? PersonHere(Who)->GetActorRotation().Yaw : 0.0; Spots = {Flow().Hero()->Feet()}; });
		Look(TEXT("she has her back to him"), Back);
		Tap(TEXT("she turns round when she knows him, not before"), EKeys::Enter, [this, With, Back]
		{
			const bool bNow = LineNow() == With;
			if (bNow == Back()) { Fail(TEXT("her back and her words do not fit")); }
			return bNow;
		});
		Look(TEXT("he has come to her, and nobody has turned her body"), [this, Who]
		{
			const AHataFighter* She = PersonHere(Who);
			return She && FMath::IsNearlyEqual(She->GetActorRotation().Yaw, Since, 0.5) && FVector::Dist2D(She->Feet(), Flow().Hero()->Feet()) < 215.0;
		});
		Skip(TEXT("then she has him write"), Asking(EThirdAsk::Writing));
		CloseAndGoOn(TEXT("while he writes"));
		Until(TEXT("she tells it from the beginning"), [Talks, Back] { return Talks() && Back(); });
		Skip(TEXT("and has him write again"), Asking(EThirdAsk::Writing));
		Idle(50);
		Act([this] { Counted = Flow().StoodAt.IsSet(); Spots = {Flow().StoodAt.IsSet() ? Flow().StoodAt->GetLocation() : Flow().Hero()->Feet()}; });
		Skip(TEXT("he can leave it, and she goes on"), [this] { return !LineNow().empty(); });
		Look(TEXT("he gets up where he had stood before"), [this] { return !Flow().StoodAt.IsSet() && FVector::Dist2D(Flow().Hero()->Feet(), Spots[0]) < 5.0; });
		Look(TEXT("that is near her"), [this, Who] { const AHataFighter* She = PersonHere(Who); return She && FVector::Dist2D(She->Feet(), Flow().Hero()->Feet()) < 260.0; });
		Idle(30);
		Settle(TEXT("to the end"), [this] { return Said.Contains(TEXT("open")); });
		Look(TEXT("the lamp is out"), [Lamp] { return Lamp(true) == 0; });
		const auto Done = [this, Dark]
		{
			const std::vector<std::string>& Seen = Session().Profile().seenLines;
			return std::find(Seen.begin(), Seen.end(), Dark) != Seen.end() && !Flow().bTalkDue && !Flow().Usable.ContainsByPredicate([](const UHataFlow::FSpot& One) { return One.Kind == EHataMarker::Npc; });
		};
		Look(TEXT("and she has no more to say tonight"), Done);
		Reload(TEXT("after that"));
		Settle(TEXT("the room is open"), [this] { return Said.Contains(TEXT("open")); });
		Look(TEXT("the lamp stays out"), [Lamp] { return Lamp(true) == 0; });
		Look(TEXT("and she has nothing to add"), Done);
	}

	// ---- The mound ----
	if (const hata::RoomDef* Mound = !Wanted(TEXT("mound")) ? nullptr : RoomWith(Chapter, [](const hata::RoomDef& Room) { return Room.encounter.kind == hata::EncounterKind::Settle; }))
	{
		const auto Place = [this](const char* Id) -> const hata::PointDef*
		{
			const std::vector<hata::PointDef>& All = Flow().Arena()->GoalPoints();
			const auto Found = std::find_if(All.begin(), All.end(), [Id](const hata::PointDef& One) { return One.id == Id; });
			return Found == All.end() ? nullptr : &*Found;
		};
		// So many steps from the stone, and so far beside the way.
		const auto Walks = [this, Place](double Paces, double Aside)
		{
			if (const hata::PointDef* Stone = Place("pace"))
			{
				const FVector Ahead = HataUnits::ToWorld(Stone->facing).GetSafeNormal2D();
				const double High = Flow().Hero()->Feet().Z;
				Flow().Arena()->PutPlayer(HataUnits::ToWorld(Stone->at, High) + Ahead * (Paces * 65.0 + 5.0) + FVector::CrossProduct(FVector::UpVector, Ahead) * Aside, Ahead.Rotation().Yaw);
			}
		};
		const auto OnSlope = [this, Place](TFunction<bool()> Good) { return [this, Place, Good] { return !Place("pace") || Good(); }; };
		const auto Count = [this] { return FMath::RoundToInt32(Flow().Arena()->GoalState().progress * 37.0f); };
		Into(Mound->id, 5);
		Look(TEXT("nobody is there yet"), [this] { return Flow().Arena()->GoalState().running && Flow().Arena()->GoalState().reached == 0; });
		Act([Walks] { Walks(0.0, 0.0); });
		Idle(6);
		Steps.Add({TEXT("his steps are counted from the stone on"), OnSlope([this, Walks, Count] { if (Age % 4 == 0) { Walks(FMath::Min(12, Age / 4), 0.0); } return Count() == 12; })});
		Act([Walks] { Walks(3.0, 250.0); });
		Until(TEXT("beside the way the count is lost"), OnSlope([Goal, Count] { return Goal(TEXT("back to the stone"))() && Count() == 0; }));
		Act([Walks] { Walks(20.0, 0.0); });
		Idle(12);
		Look(TEXT("and does not begin anew on the way"), OnSlope([Count] { return Count() == 0; }));
		Act([Walks] { Walks(0.0, 0.0); });
		Idle(6);
		Act([Walks] { Walks(9.0, 0.0); });
		Until(TEXT("only at the stone"), OnSlope([Count] { return Count() == 9; }));
		Reload(TEXT("on the slope"));
		Look(TEXT("he stands at the top again, without a step"), OnSlope([this, Count] { return Count() == 0 && Flow().Arena()->LivingEnemies() == 0; }));
		Act([Walks] { Walks(0.0, 0.0); });
		Idle(6);
		Act([Walks] { Walks(37.0, 0.0); });
		Until(TEXT("with the last step the ground gives way"), OnSlope(Goal(TEXT("the ground gives way"))));
		Until(TEXT("it grows dark, and nobody can open a menu now"), OnSlope([this] { return Darkness() > 0.99f && Flow().bDark; }));
		Until(TEXT("he comes to himself between the stakes"), OnSlope([this, Place]
		{
			const hata::PointDef* Stand = Place("stand");
			return Said.Contains(TEXT("comes to himself")) && Darkness() < 0.02f && Stand && FVector::Dist2D(Flow().Hero()->Feet(), HataUnits::ToWorld(Stand->at, 0.0)) < 60.0;
		}));
		const auto Standing = [this] { return Flow().Arena()->LivingEnemies(); };
		Until(TEXT("then they come, not more than three at a time"), [this, Standing, AtOnce = Mound->encounter.atOnce] { if (Standing() > AtOnce) { Fail(TEXT("too many at once")); } return Standing() > 0; });
		// Whoever is driven or lured up the slope goes back down: his stake is not up there.
		const auto FromStand = [this, Place](int32 Who) { return FVector::Dist2D(Flow().Arena()->FeetOf(Who), HataUnits::ToWorld(Place("stand")->at, 0.0)); };
		Act([this, Place]
		{
			if (!Place("pace")) { return; }
			FHitResult Slope;                                    // he is four metres below it now
			const hata::PointDef& Stone = *Place("pace");
			const FVector Ahead = HataUnits::ToWorld(Stone.facing).GetSafeNormal2D(), Up = HataUnits::ToWorld(Stone.at, 0.0) + Ahead * 265.0;
			Flow().GetWorld()->LineTraceSingleByChannel(Slope, Up + FVector(0.0, 0.0, 1500.0), Up - FVector(0.0, 0.0, 500.0), ECC_Pawn);
			Flow().Arena()->PutPlayer(Slope.ImpactPoint, Ahead.Rotation().Yaw);
			const AHataArena& Fight = *Flow().Arena();
			for (const hata::Fighter& F : Fight.World()->Fighters()) { if (Fight.PointOf(F.id) >= 0 && !F.out && hata::InFight(F)) { Counted = F.id; } }
		});
		Idle(6);
		Act([this, Place]
		{
			if (!Place("pace")) { return; }
			const FVector Beside = Flow().Arena()->OnGround(Flow().Hero()->Feet() + Flow().Hero()->GetActorForwardVector() * 260.0);
			Flow().Arena()->SetDown(Counted, {Beside, Beside.Z}, Flow().Hero()->GetActorRotation().Yaw + 180.0);
		});
		Look(TEXT("one of them is far up the slope beside him"), OnSlope([this, FromStand] { return FromStand(Counted) > 1600.0; }));
		Until(TEXT("and goes back to the stakes by himself"), OnSlope([this, FromStand] { return FromStand(Counted) < 1300.0 && FVector::Dist2D(Flow().Hero()->Feet(), Flow().Arena()->FeetOf(Counted)) > 500.0; }));
		Act([this, Place] { if (Place("pace")) { Flow().Arena()->PutPlayer(Flow().Arena()->OnGround(HataUnits::ToWorld(Place("stand")->at, Flow().Arena()->FeetOf(Counted).Z)), Flow().Hero()->GetActorRotation().Yaw); } });
		Act([this] { Said.Remove(TEXT("goals")); Said.Remove(TEXT("aside")); Counted = 0; });
		// One after the other is put before his stake and staggers there: what a player brings about in a minute.
		const auto LeadsOne = [this]
		{
			AHataArena& Fight = *Flow().Arena();
			for (const hata::Fighter& F : Fight.World()->Fighters())
			{
				const int32 Point = Fight.PointOf(F.id);
				hata::Fighter& Man = const_cast<hata::Fighter&>(F);
				const bool bReeling = F.phase == hata::Phase::Stagger || F.phase == hata::Phase::Broken || F.phase == hata::Phase::Down || F.phase == hata::Phase::Held;
				if (Point < 0 || F.out || !hata::InFight(F) || bReeling) { continue; }       // whoever has a spear stands there with it before him most of the time
				const FVector There = Fight.OnGround(HataUnits::ToWorld(Fight.GoalPoints()[static_cast<size_t>(Point)].at, Fight.FeetOf(F.id).Z));
				Fight.SetDown(F.id, {There, There.Z}, 30.0);
				Man.phase = hata::Phase::Stagger;
				Man.phaseTick = 0;
				Man.staggerTicks = 30;
				Counted = F.id;
				return true;
			}
			return false;
		};
		const auto Sat = [this]() -> const AHataArena::FSitting* { return Flow().Arena()->Sitting.FindByPredicate([this](const AHataArena::FSitting& One) { return One.Id == Counted; }); };
		Until(TEXT("one of them staggers at his stake"), LeadsOne);
		Until(TEXT("and sits down"), [Goal, Sat] { return Goal(TEXT("one sits down"))() && Sat(); });
		Act([this, Sat]                                              // to where he sees the man, the stake and what is between them; and the pictures show it
		{
			const FVector Stake = Sat()->Stake, From = (Sat()->Place - Stake).GetSafeNormal2D(), Hero = Flow().Hero()->Feet();
			const FVector One = Stake + From.RotateAngleAxis(75.0, FVector::UpVector) * 320.0, Other = Stake + From.RotateAngleAxis(-75.0, FVector::UpVector) * 320.0;
			const FVector Place = FVector::Dist2D(One, Hero) < FVector::Dist2D(Other, Hero) ? One : Other;
			Flow().Arena()->PutPlayer(Place, (Stake - Place).Rotation().Yaw - 13.0);
		});
		Until(TEXT("something is said over him"), [this] { return Said.FindRef(TEXT("aside")).StartsWith(TEXT("encounter_settled")) && Flow().Asides.IsEmpty() && Flow().AsideFor > 0.0f; });
		Idle(25);
		Look(TEXT("he still has his thing with him"), [this, Sat] { return !Sat()->bHung; });
		Idle(45);
		Look(TEXT("he has turned to the stake, half a metre before it"), [this, Sat]
		{
			const FVector Feet = Flow().Arena()->FeetOf(Counted), To = Sat()->Stake - Feet;
			const double Yaw = Flow().Arena()->BodyOf(Counted)->GetActorRotation().Yaw;
			return FMath::Abs(To.Size2D() - 50.0) < 14.0 && FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, To.Rotation().Yaw)) < 12.0;
		});
		Until(TEXT("then it hangs on the stake"), [this, Sat]
		{
			if (!Sat()->bHung) { return false; }
			const UStaticMeshComponent* Thing = Flow().Arena()->Belongings.FindRef(Counted).Get();        // none as long as the props are not in the project
			return !Thing || (!Thing->GetAttachParent() && FVector::Dist2D(Thing->GetComponentLocation(), Sat()->Stake) < 20.0);
		});
		Idle(80);
		Look(TEXT("and he sits before it"), [this] { return Flow().Arena()->World()->Find(Counted)->out; });
		Steps.Add({TEXT("all of them sit"), [this, LeadsOne]
		{
			if (Age % Lasting(20) == 0) { LeadsOne(); }
			if (Flow().Arena()->LivingEnemies() > 3) { Fail(TEXT("too many at once")); }
			return Said.Contains(TEXT("quiet"));
		}});
		Settle(TEXT("and the room opens"), [this] { return Said.Contains(TEXT("open")) && Session().Profile().run.encounterWell; });
		Look(TEXT("every one of them before his own stake"), [this] { return Flow().Arena()->Sitting.Num() == Flow().Arena()->GoalState().reached && !Flow().Arena()->Sitting.ContainsByPredicate([](const AHataArena::FSitting& One) { return !One.bHung; }); });
		NothingNew(TEXT("after the last of them sat down"));
	}
	if (Wanted(TEXT("twins"))) { PlanTwins(Third); }
}

// The boss with two bodies, up to the ferry.
void UHataFlowCheck::PlanTwins(const std::string& Third)
{
	const auto Asking = [this](EThirdAsk Ask) { return [this, Ask] { return Flow().Asking() == Ask; }; };
	const auto Body = [this](int32 Which) { const TArray<hata::FighterId>& All = Flow().Arena()->BossBodies(); return All.IsValidIndex(Which) ? Flow().Arena()->World()->Find(All[Which]) : nullptr; };
	const auto Ends = [this] { return Flow().Arena()->World()->Find(Flow().Arena()->BossAtTheEnd()); };
	const auto Goes = [this, Ends]() -> const hata::Fighter*             // the one who leaves the fight before the end
	{
		for (const hata::FighterId Id : Flow().Arena()->BossBodies()) { if (Id != Ends()->id) { return Flow().Arena()->World()->Find(Id); } }
		return nullptr;
	};
	const auto Hurt = [this](float Share)
	{
		Act([this, Share] { if (const hata::Fighter* Boss = Flow().Arena()->BossStands()) { const_cast<hata::Fighter*>(Boss)->health = Boss->def.maxHealth * Share; } });
	};
	const auto Over = [this](const TCHAR* Which) { return [this, Which] { return Said.FindRef(TEXT("phase")).StartsWith(Which); }; };
	const auto Both = [this, Body] { return Flow().Arena()->BossBodies().Num() == 2 && hata::InFight(*Body(0)) && hata::InFight(*Body(1)) && !Body(0)->out && !Body(1)->out; };
	const auto ToTheEnd = [=, this]
	{
		Settle(TEXT("the fight begins"), [this] { return Flow().Arena()->Boss() != nullptr && Flow().Arena()->StepsDone() > 0; });
		Hurt(0.6f);
		Until(TEXT("the first phase is over, and something is said"), [this, Over] { return Over(TEXT("1 is over"))() && Said.FindRef(TEXT("aside")).StartsWith(TEXT("boss_phase")); });
	};
	const auto Second = [=, this]
	{
		Until(TEXT("both of them go on"), [this, Both] { return Playing() && Both(); });
		Act([this] { Flow().Hero()->LockOn(nullptr); Said.Remove(TEXT("aside")); });
		Hurt(0.4f);
		Until(TEXT("so is the second"), [this, Over] { return Over(TEXT("2 is over"))() && Said.FindRef(TEXT("aside")).StartsWith(TEXT("boss_phase")); });
	};

	Act([this, Third] { Said.Reset(); Most = 0; Health = 100.0f; });
	GoInto(Third, Session().FindChapter(Third)->rooms.front().id, 10);
	Until(TEXT("the way to the court"), [this] { return Said.Contains(TEXT("room")); });
	Act([this] { Said.Reset(); Flow().SkipToBoss(); });
	Until(TEXT("they are seen before anybody moves"), [this] { return Said.Contains(TEXT("room")) && !LineNow().empty() && Darkness() < 0.02f && Flow().Arena()->StepsDone() == 0; });
	Look(TEXT("both of them have been there since the door closed"), [this, Body] { return Flow().Arena()->BossBodies().Num() == 2 && !Flow().Arena()->BodyOf(Body(0)->id)->IsHidden() && !Flow().Arena()->BodyOf(Body(1)->id)->IsHidden(); });
	const auto Blades = [this](bool bInSheath)
	{
		TArray<int32> All = {BladesOf(Flow().Hero(), bInSheath)};
		for (const hata::FighterId Id : Flow().Arena()->BossBodies()) { All.Add(BladesOf(Flow().Arena()->BodyOf(Id), bInSheath)); }
		return All;
	};
	Look(TEXT("nobody has drawn as long as they talk"), [this, Blades] { return Flow().Arena()->IsCalm() && Blades(true) == TArray<int32>{1, 2, 2} && Blades(false) == TArray<int32>{0, 0, 0}; });
	Look(TEXT("and so have those who come after them"), [this] { Counted = BodiesIn(Flow().GetWorld()); return !Flow().Visitors.IsEmpty(); });
	Settle(TEXT("then they draw"), [this, Blades] { return !Flow().Arena()->IsCalm() && Flow().Arena()->StepsDone() > 0 && Blades(true) == TArray<int32>{0, 0, 0} && !Blades(false).Contains(0); });
	ToTheEnd();
	CloseAndGoOn(TEXT("between two phases"));
	Settle(TEXT("both begin again with all their health"), [this, Both] { const hata::Fighter* Boss = Flow().Arena()->BossStands(); return Boss && Both() && Boss->health == Boss->def.maxHealth; });
	ToTheEnd();
	Second();
	Until(TEXT("one of them falls and stays"), [Goes] { return Goes() && Goes()->out; });
	Look(TEXT("her name is not over the bar any more"), [this, Goes] { return !Flow().Arena()->BossNamed().Contains(Session().NameOf(Goes()->def.id)); });
	Until(TEXT("it goes on with the other one"), [this] { return Playing(); });
	Press(TEXT("whom he looks at now"), EKeys::Tab, [this, Ends] { return Flow().Hero()->LockTarget() && Flow().Hero()->LockTarget()->CoreId == Ends()->id; });
	CloseAndGoOn(TEXT("when one of them lies there"));
	Settle(TEXT("both stand there once more"), [this, Both] { return Both(); });
	Look(TEXT("never more than six bodies"), [this] { return Most <= 5; });
	ToTheEnd();
	Second();
	Until(TEXT("and it goes on"), [this] { return Playing(); });
	Hurt(0.0f);
	Act([this, Ends] { const_cast<hata::Fighter*>(Ends())->phase = hata::Phase::Dead; });
	Until(TEXT("the other one falls too"), [this] { return Said.Contains(TEXT("boss down")); });
	Until(TEXT("the picture goes black"), [this] { return Darkness() > 0.99f; });
	Until(TEXT("and she speaks"), [this] { return !LineNow().empty() && Darkness() < 0.02f; });
	Look(TEXT("a hand can lie on a hand"), [this, Ends, Goes]
	{
		const FVector Hers = Flow().Arena()->FeetOf(Ends()->id), Mine = Flow().Hero()->Feet(), Lies = Flow().Arena()->BodyOf(Goes()->id)->Visual->Trunk();
		return FMath::Abs(FVector::Dist2D(Hers, Mine) - 95.0) < 12.0 && FVector::Dist2D(Hers, Lies) < 110.0 && FVector::Dist2D(Mine, Lies) > 70.0;
	});
	const auto Last = [this](const FString& Who) { int32 Found = INDEX_NONE; for (size_t i = 0; i < Flow().Spoken.size(); ++i) { if (HataUnits::ToText(Flow().Spoken[i]->speaker) == Who) { Found = static_cast<int32>(i); } } return Found; };
	Skip(TEXT("she leads his hand"), Asking(EThirdAsk::Writing));
	Look(TEXT("nobody else is there yet"), [this] { return Flow().People.IsEmpty(); });
	CloseAndGoOn(TEXT("while she leads his hand"));
	Until(TEXT("it is told again, over black"), [this] { return !LineNow().empty() && Said.FindRef(TEXT("scene")).StartsWith(TEXT("boss_defeat")) && Darkness() > 0.99f; });
	Look(TEXT("the chapter is behind him all the same"), [this, Third] { return Session().Cleared(Third); });

	const auto Again = [=, this]
	{
		Act([this, Third]
		{
			hata::Profile& Profile = Session().Edit();
			std::erase(Profile.flags, "flag_" + Third + "_cleared");
			std::erase_if(Profile.flags, [&Third](const std::string& Flag) { return Flag.starts_with("flag_" + Third); });
			std::erase_if(Profile.seenLines, [&Third](const std::string& Line) { return Line.starts_with("line_" + Third); });
			Profile.rank = Session().FindChapter(Third)->startRank;
			for (hata::Profile::ChapterTime& Time : Profile.times) { if (Time.id == Third) { Time.cleared = false; } }
			Session().SetNote(UHataSession::ENote::VictoryDue, false);
			Session().SetNote(UHataSession::ENote::PromotionDue, false);
		});
		GoInto(Third, Session().FindChapter(Third)->rooms.front().id, 10);
		Until(TEXT("back to the court"), [this] { return Said.Contains(TEXT("room")); });
		Act([this] { Said.Reset(); Flow().SkipToBoss(); });
		Settle(TEXT("they fight once more"), [this] { return Said.Contains(TEXT("room")) && Flow().Arena()->Boss() != nullptr && Flow().Arena()->StepsDone() > 0; });
		Act([this] { Counted = BodiesIn(Flow().GetWorld()); });
		ToTheEnd();
		Second();
		Until(TEXT("one is left"), [this] { return Playing(); });
		Hurt(0.0f);
		Act([this, Ends] { const_cast<hata::Fighter*>(Ends())->phase = hata::Phase::Dead; });
		Until(TEXT("she speaks once more"), [this] { return !LineNow().empty() && Darkness() < 0.02f && Said.FindRef(TEXT("scene")).StartsWith(TEXT("boss_defeat")); });
		Skip(TEXT("up to the paper"), Asking(EThirdAsk::Writing));
		Idle(50);
		Skip(TEXT("he can leave that too"), [this] { return !LineNow().empty(); });
	};
	const auto Alone = [this]                                    // nobody who came to them is still there, or back again
	{
		const std::vector<std::string>& Come = Session().StoryOf(Session().Content().chapters[2].id)->walkUp;
		return !Flow().People.ContainsByPredicate([&Come](const AHataFighter* One) { return One && !One->IsHidden() && std::find(Come.begin(), Come.end(), HataUnits::ToStd(One->DisplayName.ToString())) != Come.end(); });
	};

	// ---- Once more, without a break ----
	Again();
	Tap(TEXT("with her last word she lets go of him"), EKeys::Enter, [this, Last, Ends]
	{
		const int32 Word = Last(Session().NameOf(Ends()->def.id));
		const bool bLet = Said.Contains(TEXT("lets go"));
		if (bLet != (Flow().SpokenNow >= Word)) { Fail(TEXT("the hand and the words do not fit")); }
		return bLet;
	});
	Tap(TEXT("somebody walks up"), EKeys::Enter, [this] { return Flow().People.Num() == 1; });
	Look(TEXT("he has stepped back from her, and his sword is in its sheath"), [this, Ends] { return FVector::Dist2D(Flow().Arena()->FeetOf(Ends()->id), Flow().Hero()->Feet()) > 150.0 && BladesOf(Flow().Hero(), true) == 1 && BladesOf(Flow().Hero(), false) == 0; });
	Look(TEXT("and he is on his feet"), [this] { return Flow().Hero()->Visual->Trunk().Z - Flow().Hero()->Feet().Z > 90.0; });
	Act([this] { Noted = Flow().People[0]->DisplayName.ToString(); });
	Tap(TEXT("and another one"), EKeys::Enter, [this] { return Flow().People.Num() == 2; });
	Look(TEXT("none of them was made only now, and nobody stands in anybody"), [this]
	{
		bool bGood = BodiesIn(Flow().GetWorld()) == Counted && FVector::Dist2D(Flow().People[0]->Feet(), Flow().People[1]->Feet()) > 95.0;
		for (const AHataFighter* One : Flow().People)
		{
			bGood &= FVector::Dist2D(One->Feet(), Flow().Hero()->Feet()) > 90.0;
			for (const hata::FighterId Id : Flow().Arena()->BossBodies()) { bGood &= FVector::Dist2D(One->Feet(), Flow().Arena()->BodyOf(Id)->Visual->Trunk()) > 110.0; }
		}
		return bGood;
	});
	Tap(TEXT("the first of them goes when he has said everything"), EKeys::Enter, [this, Last]
	{
		const AHataFighter* First = PersonHere(Noted);
		const bool bGone = !First || FVector::Dist2D(First->Feet(), Flow().Hero()->Feet()) > 600.0;
		if (bGone != (Said.FindRef(TEXT("goes")) == Noted)) { Fail(TEXT("he is not where he should be")); }
		if (bGone && Flow().SpokenNow <= Last(Noted)) { Fail(TEXT("he goes in the middle of what he says")); }
		return bGone;
	});
	Tap(TEXT("then the other one"), EKeys::Enter, [this] { return Times.FindRef(TEXT("goes")) >= 2; });
	Look(TEXT("he is alone at the end"), [this] { return !LineNow().empty() && !Flow().People.ContainsByPredicate([this](const AHataFighter* One) { return One && !One->IsHidden() && FVector::Dist2D(One->Feet(), Flow().Hero()->Feet()) < 500.0; }); });
	Look(TEXT("with what he was given in his hands"), [this]
	{
		const FString Gift = Said.FindRef(TEXT("given"));
		return Times.FindRef(TEXT("given")) == 1 && HasWithHim(Flow().Hero(), Gift) && FromHisHand(Flow().Hero(), Gift) < 5.0;
	});
	Skip(TEXT("then he rises"), Asking(EThirdAsk::Promotion));
	Look(TEXT("and still is, at every step up"), Alone);

	// ---- And who does not want to hear all of it ----
	Again();
	Tap(TEXT("she lets go of him"), EKeys::Enter, [this] { return Said.Contains(TEXT("lets go")); });
	Tap(TEXT("the first of them is there"), EKeys::Enter, [this] { return Flow().People.Num() == 1; });
	Skip(TEXT("he rises without having heard the rest"), Asking(EThirdAsk::Promotion));
	Look(TEXT("and is alone then too"), Alone);
	Look(TEXT("and has been given the same"), [this] { const FString Gift = Said.FindRef(TEXT("given")); return HasWithHim(Flow().Hero(), Gift) && FromHisHand(Flow().Hero(), Gift) < 5.0; });
	Idle(60);
	Look(TEXT("and stays so"), Alone);
	Tap(TEXT("and goes back to the ferry"), EKeys::Enter, [this] { return Said.Contains(TEXT("hub")); });
	Settle(TEXT("with the third chapter behind him"), [this, Third] { return Session().Cleared(Third) && Session().Profile().rank == Session().FindChapter(Third)->promotesTo; });
	Look(TEXT("where it goes on, or all of it can be told again"), [this, Third]
	{
		const std::vector<hata::ChapterDef>& All = Session().Content().chapters;
		const UHataFlow::FSpot* Door = Flow().Usable.FindByPredicate([](const UHataFlow::FSpot& One) { return One.Kind == EHataMarker::Door; });
		const bool bLast = All.back().id == Third;
		return Door && Flow().OpenChapters().size() == (bLast ? 3u : 4u) && (bLast ? hata::ChapterInProgress(Session().Content(), Session().Profile()).empty() && Door->Prompt == TEXT("挑一段来讲") : Door->Prompt == Flow().SetOutWords(All[3].id));
	});
}
