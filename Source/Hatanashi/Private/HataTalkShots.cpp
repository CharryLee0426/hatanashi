#include "HataTalkShots.h"
#include "HataCharacter.h"
#include "HataArena.h"
#include "HataFlow.h"
#include "HataMarker.h"
#include "HataSession.h"
#include "HataSmoke.h"
#include "HataUnits.h"
#include "Camera/CameraActor.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace HataTalkShots
{
	bool Wanted(FString& OutList)
	{
#if UE_BUILD_SHIPPING
		return false;
#else
		return FParse::Value(FCommandLine::Get(), TEXT("-HataTalkShots="), OutList) || FParse::Param(FCommandLine::Get(), TEXT("HataTalkShots"));
#endif
	}

	// Degrees between the middle of the picture and a place, sideways and up.
	FVector2D Off(const ACameraActor& Camera, const FVector& Place)
	{
		const FVector Local = Camera.GetActorTransform().InverseTransformPositionNoScale(Place);
		return Local.X <= 1.0 ? FVector2D(180.0, 180.0) : FVector2D(FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X)), FMath::RadiansToDegrees(FMath::Atan2(Local.Z, Local.X)));
	}
}

bool UHataTalkShots::ShouldCreateSubsystem(UObject* Outer) const
{
	FString List;
	return Super::ShouldCreateSubsystem(Outer) && HataTalkShots::Wanted(List);
}

UHataFlow& UHataTalkShots::Flow() const { return *GetGameInstance()->GetSubsystem<UHataFlow>(); }

void UHataTalkShots::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UHataSession>();
	Collection.InitializeDependency<UHataFlow>();
	const UHataSession& Session = *GetGameInstance()->GetSubsystem<UHataSession>();
	FString List;
	HataTalkShots::Wanted(List);
	TArray<FString> Rows;
	bNight = List == TEXT("night");
	bBoss = List == TEXT("boss");
	List = bNight || bBoss ? FString() : List;
	if (!Session.SaveFile().Contains(TEXT("talks")) || (!List.IsEmpty() && !FFileHelper::LoadFileToStringArray(Rows, *List)))
	{
		HataSmoke::Say("HATA_TALK_SHOTS FAIL it needs -HataSaveSlot=talks, and a list that can be read");
		FPlatformMisc::RequestExitWithStatus(false, 1);
		return;
	}
	bFromMaps = List.IsEmpty() && !bNight && !bBoss;
	for (const FString& Row : Rows)
	{
		TArray<FString> Words;
		if (Row.ParseIntoArrayWS(Words) == 5)
		{
			Talks.Add({Words[0], Words[1], FVector(FCString::Atod(*Words[2]), FCString::Atod(*Words[3]), FCString::Atod(*Words[4])) * 100.0});
		}
		else if (Words.Num() == 1)                                // only a room: the markers of its map
		{
			Talks.Add({Words[0]});
			bFromMaps = true;
		}
	}
	if (bFromMaps && Talks.IsEmpty())
	{
		for (const hata::ChapterDef& Chapter : Session.Content().chapters)
		{
			for (const hata::RoomDef& Room : Chapter.rooms)
			{
				if (Room.kind != hata::RoomKind::Boss && !UHataFlow::MapOf(HataUnits::ToText(Room.id)).IsEmpty()) { Talks.Add({HataUnits::ToText(Room.id)}); }      // who fights there wants to talk himself
			}
		}
	}
	FApp::SetFixedDeltaTime(1.0 / 30.0);
	FApp::SetUseFixedTimeStep(true);
	FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &UHataTalkShots::Dress);
	FCoreDelegates::OnBeginFrame.AddUObject(this, &UHataTalkShots::BeginFrame);
}

void UHataTalkShots::Deinitialize()
{
	FWorldDelegates::OnWorldInitializedActors.RemoveAll(this);
	FCoreDelegates::OnBeginFrame.RemoveAll(this);
	Super::Deinitialize();
}

// Puts the thing on the map when it comes from a list, and the hero where he would stand: beside a clue, otherwise at the reward.
void UHataTalkShots::Dress(const FActorsInitializedParams& Params)
{
	if (!Params.World || !Params.World->IsGameWorld() || bNight || bBoss || !Talks.IsValidIndex(At) || Params.World->GetOutermost()->GetName() != UHataFlow::MapOf(Talks[At].Room))
	{
		return;
	}
	AHataMarker *Start = nullptr, *Reward = nullptr, *Clue = nullptr;
	TArray<AHataMarker*> Looks;
	for (TActorIterator<AHataMarker> It(Params.World); It; ++It)
	{
		switch (It->Kind)
		{
			case EHataMarker::PlayerStart: Start = *It; break;
			case EHataMarker::Reward: Reward = *It; break;
			case EHataMarker::Clue: Clue = *It; break;
			case EHataMarker::Look: Looks.Add(*It); break;
			default: break;
		}
	}
	if (bFromMaps && Talks[At].Line.IsEmpty())
	{
		const FString Room = Talks[At].Room;
		int32 Where = At;
		for (const AHataMarker* Look : Looks)
		{
			if (!Look->Id.IsNone()) { Talks.Insert({Room, Look->IdText(), Look->GetActorLocation()}, Where++); }
		}
		if (Where == At)
		{
			return;                                              // nothing to see here
		}
		Talks.RemoveAt(Where);                                   // the room itself has done its part
	}
	const FTalk& Now = Talks[At];
	if (!bFromMaps)
	{
		for (AHataMarker* Look : Looks) { Look->Destroy(); }
		if (AHataMarker* Look = Params.World->SpawnActor<AHataMarker>(Now.Thing, FRotator::ZeroRotator))
		{
			Look->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			Look->Kind = EHataMarker::Look;
			Look->Id = FName(*Now.Line);
		}
	}
	const bool bClue = Now.Line.Contains(TEXT("_clue_"));
	if (Start && (bClue ? Clue : Reward))
	{
		Start->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		Start->SetActorLocation((bClue ? Clue : Reward)->GetActorLocation());
	}
}

void UHataTalkShots::Judge(int32 Line)
{
	const FTalk& Talk = Talks[At];
	const ACameraActor* Camera = Flow().Shot.Get();
	const FVector Hero = Flow().Hero() ? Flow().Hero()->GetActorLocation() + FVector(0.0, 0.0, 70.0) : FVector::ZeroVector;
	const double Apart = FVector::Dist2D(Hero, Talk.Thing);
	const bool bThing = Line == 0 || !Flow().ShotSeen.Body.IsValid();             // the second line may have a marker of its own
	const FVector2D Thing = Camera ? HataTalkShots::Off(*Camera, Line == 0 || !bThing ? Talk.Thing : Flow().ShotSeen.Thing) : FVector2D(180.0, 180.0), Him = Camera ? HataTalkShots::Off(*Camera, Hero) : Thing;
	const auto Within = [](const FVector2D& Angle) { return FMath::Abs(Angle.X) < 22.0 && FMath::Abs(Angle.Y) < 13.0; };        // of 46 by 27 degrees
	const bool bGood = Within(bThing ? Thing : Him);
	Bad += bGood ? 0 : 1;
	HataSmoke::Say(TCHAR_TO_UTF8(*FString::Printf(TEXT("HATA_TALK_SHOTS %s %s %s line %d: %.1f m away, thing at %.0f %.0f, hero at %.0f %.0f"), bGood ? TEXT("ok") : TEXT("BAD"), *Talk.Room, *Talk.Line, Line + 1,
		Apart / 100.0, Thing.X, Thing.Y, Him.X, Him.Y)));
	FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("TalkShots") / FString::Printf(TEXT("%s_%s_%d.png"), *Talk.Room.RightChop(9), *Talk.Line.RightChop(9), Line + 1)), true, false);
	++Pictures;
}

void UHataTalkShots::BeginFrame()
{
	UHataFlow& F = Flow();
	UHataSession& Session = *GetGameInstance()->GetSubsystem<UHataSession>();
	const auto Confirm = []
	{
		FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0));
		FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0));
	};
	++Age;
	switch (Step)
	{
	case EStep::Wait:
		if (F.Asking() != UHataFlow::EAsk::Title || Age < 30) { break; }
		Session.StartNewGame();
		if (bNight) { F.SetOut(); }
		if (bBoss)
		{
			Session.Director().Begin(Session.Content().chapters.front().id, 7);
			F.SkipToBoss();
		}
		Go(bNight ? EStep::Night : bBoss ? EStep::Boss : EStep::Travel);
		break;
	case EStep::Boss:
		if (F.Stage() != UHataFlow::EStage::Room) { break; }
		if (F.Asking() == UHataFlow::EAsk::Dialogue && Age % 10 == 0) { Confirm(); }
		if (F.Asking() == UHataFlow::EAsk::None && F.Arena() && !F.Arena()->Holding() && Age > 60)
		{
			for (const hata::Fighter& One : F.Arena()->World()->Fighters())
			{
				hata::Fighter& Enemy = const_cast<hata::Fighter&>(One);
				if (Enemy.team == hata::Team::Enemy) { Enemy.health = 0.0f; Enemy.phase = hata::Phase::Dead; }
			}
			At = -1;                                             // no line has been seen yet
			Go(EStep::Fallen);
		}
		break;
	case EStep::Fallen:
		if (F.Asking() != UHataFlow::EAsk::Dialogue)
		{
			if (Age > 400 || F.SpokenNow > 12) { Go(EStep::Travel); }
			break;
		}
		Age = F.SpokenNow == At ? Age : 0;
		At = F.SpokenNow;
		if (Age == 50)
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("TalkShots") / FString::Printf(TEXT("boss_%02d.png"), At + 1)), true, false);
			++Pictures;
		}
		if (Age > 54 && Age % 6 == 0) { Confirm(); }
		if (At > 13) { Go(EStep::Travel); }
		break;
	case EStep::Night:
		if (F.Stage() != UHataFlow::EStage::Night || F.Asking() != UHataFlow::EAsk::Dialogue)
		{
			if (F.Stage() == UHataFlow::EStage::Room) { Go(EStep::Travel); }
			Age = 0;
			break;
		}
		if (Age % 180 == 60 || Age % 180 == 100 || Age % 180 == 165)
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("TalkShots") / FString::Printf(TEXT("night_%d_%d.png"), F.SpokenNow + 1, Age % 180)), true, false);
			++Pictures;
		}
		if (Age % 180 == 170) { Confirm(); }
		if (Age % 180 == 175 && F.SpokenNow == Age / 180) { Confirm(); }
		break;
	case EStep::Travel:
	{
		if (!Talks.IsValidIndex(At))
		{
			HataSmoke::Say(TCHAR_TO_UTF8(*FString::Printf(TEXT("HATA_TALK_SHOTS %s %d pictures, %d bad"), Bad ? TEXT("FAIL") : TEXT("PASS"), Pictures, Bad)));
			FPlatformMisc::RequestExitWithStatus(false, Bad ? 1 : 0);
			Go(EStep::Leave);
			At = MAX_int32;
			break;
		}
		if (const hata::ChapterDef* Chapter = Session.ChapterOfRoom(HataUnits::ToStd(Talks[At].Room)); Chapter && (!Session.Profile().run.active || Session.Profile().run.chapterId != Chapter->id))
		{
			hata::Profile& Edited = Session.Edit();
			Edited.run = {};                                     // the run of the chapter before would shut the door on this one
			Edited.rank = std::max(Edited.rank, Chapter->startRank);
			Edited.unlockedChapters.push_back(Chapter->id);
			if (const hata::Result Begun = Session.Director().Begin(Chapter->id, 7); !Begun.ok)
			{
				HataSmoke::Say(TCHAR_TO_UTF8(*FString::Printf(TEXT("HATA_TALK_SHOTS FAIL %s does not begin: %s"), *HataUnits::ToText(Chapter->id), *HataUnits::ToText(Begun.error))));
				FPlatformMisc::RequestExitWithStatus(false, 1);
				Go(EStep::Leave);
				At = MAX_int32;
				break;
			}
		}
		Session.Edit().run.roomId = HataUnits::ToStd(Talks[At].Room);
		Session.Edit().run.depth = 1;
		Session.ForgetRoom();
		Session.SetNote(UHataSession::ENote::Won, true);         // nobody fights
		Session.SetNote(UHataSession::ENote::IntroDue, false);
		F.Travel(UHataFlow::EPlace::Room);
		Go(EStep::Talk);
		break;
	}
	case EStep::Talk:
	{
		if (F.Stage() != UHataFlow::EStage::Room || F.Asking() != UHataFlow::EAsk::None || !F.Arena() || F.Arena()->Holding())
		{
			if (Age > 3000)                                      // 100 seconds of the game: nothing will come any more
			{
				++Bad;
				HataSmoke::Say(TCHAR_TO_UTF8(*FString::Printf(TEXT("HATA_TALK_SHOTS BAD %s: the room does not get ready"), Talks.IsValidIndex(At) ? *Talks[At].Room : TEXT("?"))));
				Go(EStep::Leave);
			}
			break;
		}
		F.bOver = true;                                          // the room says nothing by itself
		if (!Talks.IsValidIndex(At) || Talks[At].Line.IsEmpty())
		{
			Go(EStep::Leave);
			break;
		}
		if (!bFromMaps)                                          // in the list the height counts from the ground
		{
			FVector& Thing = Talks[At].Thing;
			TArray<double> Heights;
			for (int32 i = 0; i < 6; ++i)                        // beside the thing, which may be solid itself
			{
				FHitResult Hit;
				const FVector Above = FVector(Thing.X, Thing.Y, F.Hero()->Feet().Z + 250.0) + FVector(90.0, 0.0, 0.0).RotateAngleAxis(i * 60.0, FVector::UpVector);
				if (F.GetWorld()->LineTraceSingleByChannel(Hit, Above, Above - FVector(0.0, 0.0, 900.0), ECC_Pawn)) { Heights.Add(Hit.ImpactPoint.Z); }
			}
			Heights.Sort();
			Thing.Z += Heights.IsEmpty() ? 0.0 : Heights[Heights.Num() / 2];
			for (AHataMarker* Look : F.Markers)
			{
				if (Look && Look->Kind == EHataMarker::Look) { Look->SetActorLocation(Thing); }
			}
		}
		Chain.clear();
		std::string Wanted = HataUnits::ToStd(Talks[At].Line);
		for (size_t i = 0; i < Session.Script().size() && !Wanted.empty(); ++i)
		{
			if (Session.Script()[i].id == Wanted)
			{
				hata::LineDef Line;
				Line.id = Wanted;
				Line.speaker = Session.Script()[i].speaker;
				Line.text = Session.Script()[i].text;
				Line.scene = "room";
				Line.repeatable = true;
				Line.roomIds = Session.Script()[i].roomIds;
				Line.next = Wanted = Session.Script()[i].next;
				Chain.push_back(Line);
				i = static_cast<size_t>(-1);
			}
		}
		Chain.empty() ? Go(EStep::Leave) : F.PlayScene(Chain, "room", [] {});
		if (!Chain.empty()) { Go(EStep::First); }
		break;
	}
	case EStep::First:
		if (Age == 75) { Judge(0); }
		if (Age == 85) { Confirm(); }                            // the first press ends the writing of the line if it still goes on
		if (Age == 95 && F.SpokenNow == 0) { Confirm(); }
		if (Age == 110) { Go(Chain.size() > 1 ? EStep::Second : EStep::Leave); }
		break;
	case EStep::Second:
		if (Age == 45) { Judge(1); }
		if (Age == 55) { Go(EStep::Leave); }
		break;
	case EStep::Leave:
		if (At == MAX_int32) { break; }
		++At;
		Go(EStep::Travel);
		break;
	}
}
