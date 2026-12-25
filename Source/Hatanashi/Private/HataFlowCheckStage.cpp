// The sixth part of -HataFlowCheck, alone with -HataFlowCheckStage: what one sees while somebody speaks. Between two phases of every boss one sees who speaks, the two stand apart, and
// afterwards everybody is where the rules have had him, with the lock and the direction of the stick that he had.
#include "HataFlowCheck.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataBodies.h"
#include "HataFighterVisual.h"
#include "HataFlowShot.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Hata/Ai.h"
#include "Camera/CameraActor.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using EStageAsk = UHataFlow::EAsk;

namespace
{
	const FString StageHero = TEXT("左吉");

	// Degrees between the middle of the picture and a place, sideways and up.
	FVector2D StageOff(const AActor& Camera, const FVector& Place)
	{
		const FVector Local = Camera.GetActorTransform().InverseTransformPositionNoScale(Place);
		return Local.X <= 1.0 ? FVector2D(180.0, 180.0) : FVector2D(FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X)), FMath::RadiansToDegrees(FMath::Atan2(Local.Z, Local.X)));
	}
}

// A profile that has everything behind it up to this chapter and has heard what its boss says before the fight.
void UHataFlowCheck::BeginsBefore(int32 Chapter)
{
	Session().StartNewGame();
	hata::Profile& Profile = Session().Edit();
	const hata::ChapterDef& Now = Session().Content().chapters[static_cast<size_t>(Chapter)];
	Profile.rank = Now.startRank;
	Profile.runs = 12;
	for (const hata::ChapterDef& Before : Session().Content().chapters)
	{
		Profile.unlockedChapters.push_back(Before.id);
		if (Before.id == Now.id) { break; }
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
}

void UHataFlowCheck::ToTheBossOf(int32 Chapter)
{
	const std::string Id = Session().Content().chapters[static_cast<size_t>(Chapter)].id;
	GoInto(Id, Session().FindChapter(Id)->rooms.front().id, 10);
	Until(TEXT("on the way"), [this] { return Said.Contains(TEXT("room")); });
	Act([this] { Said.Reset(); Flow().SkipToBoss(); });
	Until(TEXT("the last room"), [this] { return Said.Contains(TEXT("room")) && Darkness() < 0.02f; });
	Steps.Add({TEXT("nothing is said any more, and he fights"), [this]
	{
		const bool bFights = Playing() && Flow().Arena()->StepsDone() > 0 && Flow().Arena()->BossStands();
		HoldKey(EKeys::Escape, !bFights && Flow().Asking() == EStageAsk::Dialogue && Age >= 20);
		return bFights;
	}, 60 * 60 * 2});
}

void UHataFlowCheck::PausesOf(int32 Chapter)
{
	const auto Arena = [this] { return Flow().Arena(); };
	const FString Name = HataUnits::ToText(Session().Content().chapters[static_cast<size_t>(Chapter)].bossId);
	const hata::BossDef* Boss = Session().FindBoss(Session().Content().chapters[static_cast<size_t>(Chapter)].bossId);
	Act([this, Chapter] { BeginsBefore(Chapter); });
	ToTheBossOf(Chapter);
	const auto View = [this] { return Cast<APlayerController>(Flow().Hero()->GetController())->GetViewTarget(); };
	for (int32 Phase = 1; Phase < static_cast<int32>(Boss->phases.size()); ++Phase)
	{
		const FString Which = FString::Printf(TEXT("%s, after phase %d"), *Name, Phase);
		Until(Which + TEXT(": he has him before him and locks on him"), [this, Arena]
		{
			const hata::Fighter* Stands = Arena()->BossStands();
			if (!Playing() || !Stands || Age < Lasting(40)) { return false; }
			if (Flow().Hero()->LockTarget()) { return true; }
			if (Age % Lasting(40) == 0) { Tap(EKeys::Tab); }
			return Age > Lasting(400);                             // some of them stand where nobody can lock on them
		});
		// Breast to breast, as after a blow: that is what the film showed.
		Act([this, Arena, Phase]
		{
			AtPhase = [this, Arena]
			{
				const hata::Fighter* Stands = Arena()->BossStands();
				if (!Stands) { return; }
				const FVector His = Arena()->FeetOf(Stands->id), Mine = Flow().Hero()->Feet();
				if (FVector::Dist2D(His, Mine) < 2500.0 && FMath::Abs(His.Z - Mine.Z) < 60.0)
				{
					AHataFighter* Locked = Flow().Hero()->LockTarget();
					Arena()->PutPlayer(His + (Mine - His).GetSafeNormal2D(1.0e-4, FVector::ForwardVector) * 92.0, (His - Mine).Rotation().Yaw);
					Flow().Hero()->LockOn(Locked);
				}
				Spots = {Arena()->FeetOf(Flow().Hero()->CoreId), Arena()->FeetOf(Stands->id)};
				Noted = Flow().Hero()->LockTarget() ? Flow().Hero()->LockTarget()->DisplayName.ToString() : FString();
				StickSeen = Flow().Hero()->GetControlRotation();
			};
			Said.Remove(TEXT("phase"));
			Said.Remove(TEXT("said"));
			Counted = 0;
		});
		Until(Which + TEXT(" is over"), [this, Arena, Phase]
		{
			const hata::Fighter* Stands = Arena()->BossStands();
			if (Said.Contains(TEXT("phase"))) { return true; }
			if (Stands && Playing() && hata::InFight(*Stands)) { const_cast<hata::Fighter*>(Stands)->health = FMath::Min(Stands->health, Stands->def.maxHealth * (Arena()->Boss()->phases[static_cast<size_t>(Phase)].healthBelow - 0.005f)); }
			return false;
		});
		Steps.Add({Which + TEXT(": one sees whoever speaks, and nobody stands inside somebody else"), [this, Arena, View, Which]
		{
			if (!Flow().bFrozen) { return Age > 1 || Counted > 0 || !Said.FindRef(TEXT("aside")).StartsWith(TEXT("boss_phase")); }
			const FString Line = Said.FindRef(TEXT("said"));
			if (!Flow().bPaused || Line.IsEmpty() || Flow().AsideAge * 60.0f < 32.0f || Flow().AsideAge * 60.0f >= 32.0f + 60.0f / Fps + 0.01f) { return false; }
			++Counted;
			const AHataFighter* Mouth = Flow().AsideMouth.Get();
			const AHataCharacter* Me = Flow().Hero();
			if (bPictures) { Picture(TEXT("pause_") + Line); }
			if (!Flow().Shot.IsValid() || View() != Flow().Shot.Get()) { Fail(Which + TEXT(": the picture stays behind his back, ") + Line); return false; }
			if (Mouth && Mouth != Me)
			{
				const FVector2D Off = StageOff(*Flow().Shot, HataShot::HeadOf(*Mouth));
				const double Apart = FVector::Dist2D(Mouth->Visual->Trunk(), Me->Visual->Trunk());
				UE_LOG(LogHata, Display, TEXT("pause %s: %.0f cm apart, his head at %.0f %.0f"), *Line, Apart, Off.X, Off.Y);
				if (FMath::Abs(Off.X) > 21.0 || FMath::Abs(Off.Y) > 12.5) { Fail(FString::Printf(TEXT("%s: his head is at %.0f %.0f of the picture, %s"), *Which, Off.X, Off.Y, *Line)); }
				if (Apart < 130.0) { Fail(FString::Printf(TEXT("%s: %.0f cm between the two, %s"), *Which, Apart, *Line)); }
			}
			if (!Arena()->FeetOf(Me->CoreId).Equals(Spots[0], 0.5)) { Fail(Which + TEXT(": the rules have moved him while the field stood still")); }
			return false;
		}});
		Look(Which + TEXT(": then everybody is where he was, and the stick means what it meant"), [this, Arena, View, Name]
		{
			if (Counted == 0) { return true; }                     // he has had nothing to say
			const AHataCharacter* Me = Flow().Hero();
			const FString Locked = Me->LockTarget() ? Me->LockTarget()->DisplayName.ToString() : FString();
			UE_LOG(LogHata, Display, TEXT("after the pause: %d lines, locked on '%s' (before '%s'), turned %.1f"), Counted, *Locked, *Noted, FMath::FindDeltaAngleDegrees(StickSeen.Yaw, Me->GetControlRotation().Yaw));
			return View() == Me && !Arena()->AreApart() && FVector::Dist2D(Me->Feet(), Spots[0]) < 40.0 && Locked == Noted && FMath::Abs(FMath::FindDeltaAngleDegrees(StickSeen.Yaw, Me->GetControlRotation().Yaw)) < 12.0;
		});
		Until(Which + TEXT(": and it goes on"), [this] { return Playing(); });
	}
}

// Everybody whom he has beaten and who has something to say then: in every line of his one sees his face, and in Sakichi's lines nobody is inside him.
void UHataFlowCheck::BeatenOf(int32 Chapter)
{
	const hata::ChapterDef& Now = Session().Content().chapters[static_cast<size_t>(Chapter)];
	const hata::ChapterStory* Story = nullptr;
	for (const hata::ChapterStory& One : Session().Stories()) { if (One.chapter == Now.id) { Story = &One; } }
	FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("-HataFlowCheckOnly="), Only);
	const std::vector<hata::LineDef>& Script = Session().Script();
	bool bFirst = true;
	for (const hata::LineDef& Head : Script)
	{
		if (Head.scene != "room" || Head.chapter != Now.id || !Head.afterFight || Head.roomIds.empty() || (Story && std::count(Story->fallenLines.begin(), Story->fallenLines.end(), Head.id))) { continue; }
		std::vector<std::string> Talk;
		FString Name;
		for (const hata::LineDef* Line = &Head; Line;)
		{
			Talk.push_back(Line->id);
			if (Name.IsEmpty() && HataUnits::ToText(Line->speaker) != StageHero) { Name = HataUnits::ToText(Line->speaker); }
			const auto Next = std::find_if(Script.begin(), Script.end(), [Line](const hata::LineDef& One) { return !Line->next.empty() && One.id == Line->next; });
			Line = Next == Script.end() ? nullptr : &*Next;
		}
		if (Only.StartsWith(TEXT("line_")) && !Head.id.starts_with(TCHAR_TO_UTF8(*Only))) { continue; }
		// The first group of the first room of his in which one of those fights who can be called that.
		const FHataBody* Row = Name.IsEmpty() ? nullptr : HataBodies::Find(Name);
		const hata::RoomDef* Room = nullptr;
		int32 Group = 0;
		for (const std::string& Id : Head.roomIds)
		{
			const hata::RoomDef* There = RoomWith(Now, [&Id](const hata::RoomDef& One) { return One.id == Id; });
			for (int32 i = 0; There && !Room && i < static_cast<int32>(There->groups.size()); ++i)
			{
				for (const std::string& Kind : There->groups[static_cast<size_t>(i)]) { const hata::EnemyDef* One = Session().FindEnemy(Kind); if (One && (HataUnits::ToText(One->displayName) == Name || UHataFlow::SpeaksFor(Name, Kind) || (Row && HataBodies::Find(HataUnits::ToText(Kind)) == Row))) { Room = There; Group = i; } }
			}
		}
		if (!Room) { UE_LOG(LogHata, Display, TEXT("beaten: nobody called %s fights where %s is said"), *Name, *HataUnits::ToText(Head.id)); continue; }
		if (Room->encounter.kind == hata::EncounterKind::Seize) { continue; }              // -HataFlowCheckFourth wins the banner first
		if (bFirst) { Act([this, Chapter] { BeginsBefore(Chapter); }); bFirst = false; }
		const FString Which = HataUnits::ToText(Head.id);
		Act([this, &Script, Talk, Need = Head.needsFlags, Not = Head.blocksFlags, Id = Now.id]
		{
			hata::Profile& Profile = Session().Edit();
			Profile.deaths = 12;
			Profile.runs = 30;
			const auto His = std::find_if(Profile.times.begin(), Profile.times.end(), [&Id](const hata::Profile::ChapterTime& One) { return One.id == Id; });
			hata::Profile::ChapterTime& Time = His == Profile.times.end() ? Profile.times.emplace_back() : *His;
			Time.id = Id;
			Time.attempts = 9;
			Profile.seenLines.clear();
			for (const hata::LineDef& One : Script) { if (std::find(Talk.begin(), Talk.end(), One.id) == Talk.end()) { Profile.seenLines.push_back(One.id); } }
			for (const std::string& Flag : Need) { Profile.SetFlag(Flag); }
			for (const std::string& Flag : Not) { std::erase(Profile.flags, Flag); }
		});
		GoInto(Now.id, Room->id, Room->depthMin, {}, Group);
		Until(Which + TEXT(": he is there"), [this] { return Said.Contains(TEXT("room")); });
		Settle(Which + TEXT(": he has the game in his hands"), [] { return true; });
		Act([this] { bSlays = true; });
		Until(Which + TEXT(": one of them has a word"), [this, First = Head.id] { if (LineNow() != First) { GoesToHim(); } return LineNow() == First; });
		Act([this] { bSlays = false; Noted.Reset(); Counted = 0; });
		Steps.Add({Which + TEXT(": one sees his face while he speaks"), [this, Which]
		{
			const FString Line = HataUnits::ToText(LineNow());
			if (Flow().Asking() != EStageAsk::Dialogue) { return Age > 20; }
			if (Line != Noted) { Noted = Line; Counted = Age; }
			const AHataFighter* Him = Flow().TalkFallen.Get();
			const AHataCharacter* Me = Flow().Hero();
			if (Age - Counted == Lasting(32) && Flow().SpokenNow < static_cast<int32>(Flow().Spoken.size()))
			{
				const FString Who = HataUnits::ToText(Flow().Spoken[static_cast<size_t>(Flow().SpokenNow)]->speaker);
				if (!Him) { Fail(Which + TEXT(": nobody is there who says it, ") + Line); }
				else if (!Flow().Shot.IsValid()) { Fail(Which + TEXT(": the picture stays behind his back, ") + Line); }
				else if (Who != StageHero && !Flow().SpeakerHere({Flow().Spoken[static_cast<size_t>(Flow().SpokenNow)]}))
				{
					const FVector Head = HataShot::HeadOf(*Him), Eye = Flow().Shot->GetActorLocation();
					const FVector2D Off = StageOff(*Flow().Shot, Head);
					const double Meets = HataShot::FaceOf(*Him) | (Eye - Head).GetSafeNormal();
					UE_LOG(LogHata, Display, TEXT("beaten %s: his head at %.0f %.0f, %.0f cm away, his face looks at the lens with %.2f; Sakichi %.0f cm from him"), *Line, Off.X, Off.Y, FVector::Dist(Eye, Head), Meets, FVector::Dist2D(Me->Visual->Trunk(), Him->Visual->Trunk()));
					if (FMath::Abs(Off.X) > 21.0 || FMath::Abs(Off.Y) > 12.5) { Fail(FString::Printf(TEXT("%s: his head is at %.0f %.0f of the picture, %s"), *Which, Off.X, Off.Y, *Line)); }
					if (Meets < 0.05) { Fail(FString::Printf(TEXT("%s: one does not see his face (%.2f), %s"), *Which, Meets, *Line)); }
				}
				if (Him && FVector::Dist2D(Me->Feet(), Him->Visual->Trunk()) < 50.0) { Fail(Which + TEXT(": he stands inside him, ") + Line); }
			}
			if (Age - Counted > Lasting(36) && (Age - Counted) % Lasting(30) == 0) { Tap(EKeys::Enter); }
			return false;
		}, Hearing()});
	}
}

// Whether the one whose line it is can be seen, with his face to the lens and nothing before it, and whether everybody stands beside the others and not in them.
void UHataFlowCheck::JudgeLine()
{
	const FString Line = HataUnits::ToText(LineNow());
	if (Line.IsEmpty() || Flow().SpokenNow >= static_cast<int32>(Flow().Spoken.size()) || Darkness() > 0.5f) { return; }
	const hata::LineDef* Now = Flow().Spoken[static_cast<size_t>(Flow().SpokenNow)];
	const FString Who = HataUnits::ToText(Now->speaker);
	const AHataCharacter* Me = Flow().Hero();
	const AHataFighter* Speaks = Who == StageHero ? Me : Flow().SpeakerHere({Now});
	if (!Speaks) { Speaks = Flow().TalkFallen.Get(); }
	const AActor* View = Cast<APlayerController>(Me->GetController())->GetViewTarget();
	if (!Speaks || Speaks->IsHidden()) { UE_LOG(LogHata, Display, TEXT("line %s: %s is only heard"), *Line, *Who); }
	else if (!Flow().Shot.IsValid() || View != Flow().Shot.Get()) { UE_LOG(LogHata, Display, TEXT("line %s: no picture of its own"), *Line); }
	else
	{
		const FVector Head = HataShot::HeadOf(*Speaks), Eye = View->GetActorLocation();
		const FVector2D Off = StageOff(*View, Head);
		const double Meets = HataShot::FaceOf(*Speaks) | (Eye - Head).GetSafeNormal(), Far = FVector::Dist(Eye, Head);
		FHitResult Hit;
		const FCollisionQueryParams Ignoring(SCENE_QUERY_STAT(HataFlowCheckStage), true, Speaks);
		const bool bHidden = GetGameInstance()->GetWorld()->LineTraceSingleByChannel(Hit, Eye, Head + (Eye - Head).GetSafeNormal() * 16.0, ECC_Visibility, Ignoring);
		const bool bOut = FMath::Abs(Off.X) > 21.0 || Off.Y > 12.5 || Off.Y < -5.0;
		UE_LOG(LogHata, Display, TEXT("line %s: %s%s, head at %.0f %.0f, %.0f cm away, face %.2f%s"), *Line, bOut ? TEXT("NOT IN THE PICTURE ") : Meets < 0.05 ? TEXT("NO FACE ") : bHidden ? TEXT("HIDDEN ") : Far > 900.0 ? TEXT("SMALL ") : TEXT(""),
			*Who, Off.X, Off.Y, Far, Meets, bHidden ? *FString::Printf(TEXT(", behind %s"), *GetNameSafe(Hit.GetActor())) : TEXT(""));
	}
	TArray<const AHataFighter*> All;
	for (TActorIterator<AHataFighter> It(GetGameInstance()->GetWorld()); It; ++It) { if (!It->IsHidden() && It->Visual) { All.Add(*It); } }
	for (int32 i = 0; i < All.Num(); ++i)
	{
		for (int32 j = i + 1; j < All.Num(); ++j)
		{
			const FVector Apart = All[i]->Visual->Trunk() - All[j]->Visual->Trunk();
			if (Apart.Size2D() < 34.0 && FMath::Abs(Apart.Z) < 60.0) { UE_LOG(LogHata, Display, TEXT("line %s: INSIDE %s and %s are %.0f cm apart"), *Line, *All[i]->DisplayName.ToString(), *All[j]->DisplayName.ToString(), Apart.Size2D()); }
		}
	}
}

// If somebody stands there who can be spoken to he does it.
void UHataFlowCheck::GoesToHim()
{
	const UHataFlow::FSpot* Person = Flow().Usable.FindByPredicate([](const UHataFlow::FSpot& One) { return One.Kind == EHataMarker::Npc; });
	if (!Person || !Playing() || Age % 30 != 0) { return; }
	const FVector Hero = Flow().Hero()->Feet(), Way = (Hero - Person->Where).GetSafeNormal2D(1.0e-4, FVector::ForwardVector);
	const FVector Place = Person->Where * FVector(1.0, 1.0, 0.0) + Way * FMath::Min(Person->Radius * 0.85, 170.0) + FVector(0.0, 0.0, Hero.Z);
	Flow().Arena()->PutPlayer(Flow().Arena()->OnGround(Place), (-Way).Rotation().Yaw);
	const TFunction<void()> Use = Person->Use;
	Use();
}

// Every other talk of the rooms, one after the other, each in the first room in which it is held: whatever somebody says who stands there, what comes before a fight, and what Sakichi says alone.
void UHataFlowCheck::TalksOf(int32 Chapter)
{
	const hata::ChapterDef& Now = Session().Content().chapters[static_cast<size_t>(Chapter)];
	FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("-HataFlowCheckOnly="), Only);
	const std::vector<hata::LineDef>& Script = Session().Script();
	bool bFirst = true;
	for (const hata::LineDef& Head : Script)
	{
		const bool bBefore = Head.scene == "room_before";
		if ((!bBefore && Head.scene != "room") || Head.chapter != Now.id || Head.roomIds.empty() || (Only.StartsWith(TEXT("line_")) && !Head.id.starts_with(TCHAR_TO_UTF8(*Only)))) { continue; }
		std::vector<std::string> Talk;
		for (const hata::LineDef* Line = &Head; Line;)
		{
			Talk.push_back(Line->id);
			const auto Next = std::find_if(Script.begin(), Script.end(), [Line](const hata::LineDef& One) { return !Line->next.empty() && One.id == Line->next; });
			Line = Next == Script.end() ? nullptr : &*Next;
		}
		const hata::RoomDef* Room = RoomWith(Now, [&Head](const hata::RoomDef& One) { return std::find(Head.roomIds.begin(), Head.roomIds.end(), One.id) != Head.roomIds.end(); });
		const FString Which = HataUnits::ToText(Head.id);
		if (!Room || Room->encounter.kind == hata::EncounterKind::Seize) { UE_LOG(LogHata, Display, TEXT("talks: %s is not held here"), *Which); continue; }
		if (bFirst) { Act([this, Chapter] { BeginsBefore(Chapter); }); bFirst = false; }
		Act([this, &Script, Talk, Need = Head.needsFlags, Not = Head.blocksFlags, Id = Now.id]
		{
			hata::Profile& Profile = Session().Edit();
			Profile.deaths = 12;
			Profile.runs = 30;
			const auto His = std::find_if(Profile.times.begin(), Profile.times.end(), [&Id](const hata::Profile::ChapterTime& One) { return One.id == Id; });
			hata::Profile::ChapterTime& Time = His == Profile.times.end() ? Profile.times.emplace_back() : *His;
			Time.id = Id;
			Time.attempts = 9;
			Profile.seenLines.clear();
			for (const hata::LineDef& One : Script) { if (std::find(Talk.begin(), Talk.end(), One.id) == Talk.end()) { Profile.seenLines.push_back(One.id); } }
			for (const std::string& Flag : Need) { Profile.SetFlag(Flag); }
			for (const std::string& Flag : Not) { std::erase(Profile.flags, Flag); }
		});
		GoInto(Now.id, Room->id, Room->depthMin);
		Until(Which + TEXT(": he is there"), [this] { return Said.Contains(TEXT("room")) && Darkness() < 0.05f; });
		Act([this, bBefore] { bSlays = !bBefore; Counted = 0; });
		// Somebody who stands there speaks when he is spoken to; everything else comes by itself, and what cannot come here is only written down.
		Steps.Add({Which + TEXT(": it is said"), [this, First = Head.id, Which]
		{
			if (LineNow() == First) { Counted = 1; return true; }
			GoesToHim();
			if (!LineNow().empty() && LineNow() != First) { HoldKey(EKeys::Escape, Age % 60 < 50); }
			if (Age > Lasting(60 * 14)) { UE_LOG(LogHata, Display, TEXT("talks: %s did not come"), *Which); return true; }
			return false;
		}, 60 * 60});
		Act([this] { HoldKey(EKeys::Escape, false); bSlays = false; Noted.Reset(); });
		Steps.Add({Which + TEXT(": every line of it is looked at"), [this, Which]
		{
			if (Counted == 0) { return true; }
			const FString Line = HataUnits::ToText(LineNow());
			if (Line.IsEmpty()) { return Age > 20; }
			if (Line != Noted) { Noted = Line; Counted = Age + 1; }
			if (Age + 1 - Counted == Lasting(32)) { JudgeLine(); }
			if (Age + 1 - Counted > Lasting(36) && (Age - Counted) % Lasting(30) == 0) { Tap(EKeys::Enter); }
			return false;
		}, Hearing()});
	}
}

void UHataFlowCheck::PlanStage()
{
	FString Only;
	FParse::Value(FCommandLine::Get(), TEXT("-HataFlowCheckOnly="), Only);
	const auto Wanted = [&Only](const FString& Part) { return Only.IsEmpty() || Only == Part; };
	if (Wanted(TEXT("hurt")))
	{
		// The men of Higaki are the brothers of his own: whoever is struck down goes on a knee and gets up when he is called.
		Act([this] { BeginsBefore(3); });
		ToTheBossOf(3);
		const auto Standing = [this]
		{
			TArray<hata::FighterId> All;
			for (const hata::FighterId Man : Flow().Arena()->MenOfTheField()) { const hata::Fighter* F = Flow().Arena()->World()->Find(Man); if (F && hata::InFight(*F)) { All.Add(Man); } }
			return All;
		};
		Act([this] { for (int32 i = 0; i < 2; ++i) { const_cast<hata::CombatWorld*>(Flow().Arena()->World())->Rise(Flow().Arena()->MenOfTheField()[i], hata::Team::Enemy); } });
		Until(TEXT("two of his men stand up for him"), [Standing] { return Standing().Num() >= 2; });
		Idle(60);
		Act([this, Standing]
		{
			AHataArena* Field = Flow().Arena();
			for (const hata::FighterId Man : Standing())
			{
				hata::Fighter* F = const_cast<hata::Fighter*>(Field->World()->Find(Man));
				const FVector His = Field->FeetOf(Man), Faces = Field->BodyOf(Man)->GetActorForwardVector().GetSafeNormal2D();
				Field->PutPlayer(His + Faces * 260.0, Faces.Rotation().Yaw + 180.0);
				F->health = 0.0f;
				F->phase = hata::Phase::Dead;
				F->phaseTick = 0;
			}
		});
		Until(TEXT("two of his men are down on a knee"), [this] { return Flow().Hurt.Num() == 2; });
		Idle(75);
		Act([this] { if (bPictures) { Picture(TEXT("hurt_kneels")); } });
		Idle(5);
		Act([this] { bSlays = true; });
		Until(TEXT("then he falls himself, and calls them"), [this] { return Said.FindRef(TEXT("said")) == TEXT("line_ch4_higaki_phase_3_hurt"); });
		Idle(20);
		Act([this] { bSlays = false; if (bPictures) { Picture(TEXT("hurt_called")); } });
		Until(TEXT("and before he says his last words nobody of them lies there like the dead"), [this]
		{
			if (bPictures && Age % Lasting(40) == 0) { Picture(FString::Printf(TEXT("hurt_after_%02d"), Age / Lasting(40))); }
			return Flow().Asking() == EStageAsk::Dialogue && Darkness() < 0.02f;
		});
		Skip(TEXT("the talk after it"), [this] { return Flow().Asking() != EStageAsk::Dialogue; });
	}
	if (Wanted(TEXT("opening")))
	{
		// The last chapter: while they are only voices one sees what he sees from the ground, and no box on black.
		const auto Line = [this] { return Flow().SpokenNow < static_cast<int32>(Flow().Spoken.size()) ? Flow().Spoken[Flow().SpokenNow]->id : std::string(); };
		Act([this] { BeginsBefore(4); Session().SetNote(UHataSession::ENote::IntroDue, true); });
		GoInto("ch5", Session().FindChapter("ch5")->rooms.front().id, 0);
		Until(TEXT("the first words of the last chapter are heard with a picture"), [this, Line] { return Flow().Asking() == EStageAsk::Dialogue && Line() == "line_ch5_intro_first_01" && Flow().bLooksUp && Flow().Shot.IsValid() && Darkness() < 0.02f; });
		Tap(TEXT("and at the first who is seen he stands in the place"), EKeys::Enter, [this, Line] { return Flow().Asking() == EStageAsk::Dialogue && Line() == "line_ch5_intro_first_05" && !Flow().bLooksUp && Darkness() < 0.02f; });
		Skip(TEXT("then they are called by their names"), [this, Line] { return Flow().Asking() == EStageAsk::Dialogue && Line().rfind("line_ch5_two_armies", 0) == 0; });
		Skip(TEXT("then he has the game in his hands"), [this] { return Flow().Asking() == EStageAsk::None && Darkness() < 0.02f; });
	}
	for (int32 Chapter = 0; Chapter < static_cast<int32>(Session().Content().chapters.size()); ++Chapter)
	{
		if (Wanted(TEXT("beaten")) || Only == FString::Printf(TEXT("beaten%d"), Chapter + 1) || Only.StartsWith(FString::Printf(TEXT("line_ch%d_room"), Chapter + 1))) { BeatenOf(Chapter); }
		if (Wanted(TEXT("talks")) || Only == FString::Printf(TEXT("talks%d"), Chapter + 1) || Only.StartsWith(FString::Printf(TEXT("line_ch%d_"), Chapter + 1))) { TalksOf(Chapter); }
		if (Wanted(TEXT("pauses")) || Only == FString::Printf(TEXT("pauses%d"), Chapter + 1)) { PausesOf(Chapter); }
	}
}
