#include "HataFlow.h"
#include "HataArena.h"
#include "HataBodies.h"
#include "HataCharacter.h"
#include "HataFeedback.h"
#include "HataFighter.h"
#include "HataFlowCheck.h"
#include "HataFlowInput.h"
#include "HataFlowNight.h"
#include "HataFlowOpening.h"
#include "HataFlowPlainRoom.h"
#include "HataFlowShot.h"
#include "HataFighterVisual.h"
#include "HataRoomActors.h"
#include "HataSession.h"
#include "HataSmoke.h"
#include "HataUiLessons.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/PointLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* BootMap = TEXT("/Game/Hata/Maps/L_Boot");
	const TCHAR* HubMap = TEXT("/Game/Hata/Maps/L_Hub");
	const FString HeroName = TEXT("左吉");
	const FString SharedStep = TEXT("搬来的孩子");              // the second step of the temple belongs to her when all is over, and before that to the men of his list
	const FString SitsOnTheStep = TEXT("clip:soldier_sit|hub_slouch");
	constexpr int32 CutsRound = 6;                               // cuts in a talk of two until it begins again with the first kind of picture
	constexpr double OutOfHisWay = 165.0, GivesWaySpeed = 130.0;       // cm, and cm a second
	constexpr double FromAfar = 900.0;                           // cm: the whole of something that stands as high as a man with his arm up, and the light over it
	constexpr double OutOfHerReach = 170.0;                      // cm: so far he steps back from somebody whose hand he has held
	constexpr float GetsUpFor = 2.7f;                            // seconds: from his knees to his feet
	constexpr double BladePast = 35.0;                           // degrees: so near to somebody he holds his sword past her and not at her

	bool Lists(const std::vector<std::string>& List, std::string_view Id) { return std::find(List.begin(), List.end(), Id) != List.end(); }

	uint64 NewSeed()
	{
		uint64 Seed = 0;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-HataSeed="), Seed) || !Seed)
		{
			return FPlatformTime::Cycles64() ^ (static_cast<uint64>(FDateTime::UtcNow().GetTicks()) << 7);
		}
		static uint64 Runs = 0;
		return Seed * 1000 + Runs++;
	}
}

// ---- Life -------------------------------------------------------------------------------------------------------------------

void UHataFlow::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UHataSession>();
	Collection.InitializeDependency<UHataScreens>();

	// Whoever speaks first besides the player holds a talk. Those who can leave the ferry make room for others of their kind: the
	// child with the stones and the new one share a place.
	std::vector<std::string> Known;
	for (const hata::ChapterStory& Story : Session().Stories())
	{
		for (const auto& [Flag, Who] : Story.leaves)
		{
			Known.push_back(Who);
			SharedPlaces.AddUnique(HataUnits::ToText(Who));
		}
	}
	// Whoever has a body of his own is himself, also when his name contains that of somebody else.
	for (const hata::LineDef& Line : Session().Script())
	{
		if (Line.scene == "hub" && Line.speaker != HataUnits::ToStd(HeroName) && HataBodies::Find(HataUnits::ToText(Line.speaker)) && !Lists(Known, Line.speaker)) { Known.push_back(Line.speaker); }
	}
	for (hata::TalkHolder& Holder : hata::GroupByHolder(Session().Script(), "hub", HataUnits::ToStd(HeroName), Known))
	{
		Talks.Add(HataUnits::ToText(Holder.who), MoveTemp(Holder.lines));
	}
	Watch = MakeShared<FHataInputWatch>();
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().RegisterInputPreProcessor(Watch);
	}
	if (FSlateApplication::IsInitialized() && SomebodyPlays())
	{
		FSlateApplication::Get().OnApplicationActivationStateChanged().AddWeakLambda(this, [this](bool bActive)
		{
			if (!UHataFlowCheck::FrontCounts()) { return; }
			bAway = !bActive;
			if (bAway) { OpenPause(); }
		});
		IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddUObject(this, &UHataFlow::PadChanged);
	}
}

void UHataFlow::Deinitialize()
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Watch);
		FSlateApplication::Get().OnApplicationActivationStateChanged().RemoveAll(this);
		IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().RemoveAll(this);
	}
	Super::Deinitialize();
}

bool UHataFlow::Wanted()
{
	const TCHAR* Line = FCommandLine::Get();
	FString Tool;
	return !FParse::Param(Line, TEXT("HataSmoke")) && !FParse::Param(Line, TEXT("HataNoFlow")) && !FParse::Value(Line, TEXT("-HataRoomShots="), Tool);
}

bool UHataFlow::SomebodyPlays()
{
	const TCHAR* Line = FCommandLine::Get();
	FString Tool;
	if (UHataFlowCheck::Wanted())
	{
		return true;
	}
	return Wanted() && !FApp::IsUnattended() && !FParse::Value(Line, TEXT("-HataAutoplay="), Tool) && !FParse::Param(Line, TEXT("HataMovie")) && !FParse::Param(Line, TEXT("HataUiTour"))
		&& !FParse::Param(Line, TEXT("HataTalkShots")) && !FParse::Value(Line, TEXT("HataTalkShots="), Tool)
		&& !FParse::Param(Line, TEXT("HataFxTour")) && !FParse::Value(Line, TEXT("HataFxTour="), Tool) && !FParse::Value(Line, TEXT("HataAnim="), Tool);
}

UHataSession& UHataFlow::Session() const { return *GetGameInstance()->GetSubsystem<UHataSession>(); }
UHataScreens& UHataFlow::Screens() const { return *GetGameInstance()->GetSubsystem<UHataScreens>(); }
bool UHataFlow::UsingGamepad() const { return Watch.IsValid() && Watch->Gamepad(); }

void UHataFlow::Say(const TCHAR* What, const FString& Detail) const
{
	UE_LOG(LogHata, Display, TEXT("Flow: %s %s"), What, *Detail);
	OnMilestone.Broadcast(What, Detail);
}

void UHataFlow::After(float Seconds, TFunction<void()> Then)
{
	FTimerHandle Handle;
	GetGameInstance()->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, Answered(MoveTemp(Then))), Seconds, false);
}

TFunction<void()> UHataFlow::Answered(TFunction<void()> Then)
{
	return [this, Asked = World, Then = MoveTemp(Then)]
	{
		if (Asked == World)
		{
			Then();
		}
	};
}

FString UHataFlow::MapOf(const FString& RoomId)
{
	// room_ch1_burnt_paddy is /Game/Hata/Maps/Ch1/L_ch1_burnt_paddy
	FString Name = RoomId, Chapter;
#if WITH_EDITOR
	// -HataMapInstead=room_ch5_shut_town:room_ch3_town_bridge,...: plays a room whose map does not exist yet in that of another one, to look at what happens there.
	static const FString Lent = [] { FString Asked; FParse::Value(FCommandLine::Get(), TEXT("-HataMapInstead="), Asked, false); return Asked.IsEmpty() ? Asked : TEXT(",") + Asked + TEXT(","); }();
	if (const int32 At = Lent.Find(TEXT(",") + RoomId + TEXT(":")); At != INDEX_NONE)
	{
		Name = Lent.Mid(At + RoomId.Len() + 2);
		Name.LeftInline(Name.Find(TEXT(",")));
	}
#endif
	Name.RemoveFromStart(TEXT("room_"));
	Name.Split(TEXT("_"), &Chapter, nullptr);
	if (Chapter.IsEmpty())
	{
		return FString();
	}
	Chapter[0] = FChar::ToUpper(Chapter[0]);
	const FString Map = FString::Printf(TEXT("/Game/Hata/Maps/%s/L_%s"), *Chapter, *Name);
	return FPackageName::DoesPackageExist(Map) ? Map : FString();
}

const hata::ChapterStory* UHataFlow::StoryNow() const
{
	const hata::Profile& Profile = Session().Profile();
	return Session().StoryOf(Profile.run.active ? Profile.run.chapterId : Profile.lastRun.chapterId);       // the last talk of a chapter comes after its run
}

FString UHataFlow::PersonOf(const FString& Speaker) const
{
	if (HataBodies::Find(Speaker)) { return Speaker; }
	const FString* Shared = SharedPlaces.FindByPredicate([&Speaker](const FString& Who) { return Speaker.Contains(Who); });
	return Shared ? *Shared : Speaker;
}

bool UHataFlow::WalksUp(const FString& Who) const
{
	const std::vector<hata::ChapterStory>& All = Session().Stories();
	return std::any_of(All.begin(), All.end(), [Name = HataUnits::ToStd(Who)](const hata::ChapterStory& Story) { return Lists(Story.walkUp, Name); });
}

AHataFighter* UHataFlow::BossCalled(const FString& Who) const
{
	const hata::ChapterStory* Story = StoryNow();
	if (!Story || !Fight.IsValid() || !Fight->Boss() || Now != EStage::Room)
	{
		return nullptr;
	}
	for (const auto& [Name, Body] : Story->bossSpeakers)
	{
		if (HataUnits::ToText(Name) == Who && Fight->BossBodies().IsValidIndex(Body)) { return Fight->BodyOf(Fight->BossBodies()[Body]); }
	}
	return nullptr;
}

void UHataFlow::Travel(EPlace Place)
{
	const bool bEnds = hata::EndingOpen(Session().Profile());
	Place = Place == EPlace::Hub && bEnds ? EPlace::Ending : Place;      // nobody waits at the ferry before that has been told
	const std::string Last = Place == EPlace::Ending ? hata::EndingRoom(Session().Content(), Session().Profile()) : std::string();
	Now = EStage::Travelling;
	LeftAt = FPlatformTime::Seconds();
	Next = Place;
	ClearSpots();
	Asides.Reset();
	Screens().ShowSaid(FString(), FString(), 0.0f);               // what was said here does not hang over the next room
	if (Fight.IsValid())
	{
		Fight->Hold(true);
	}
	FString Map = Place == EPlace::Night ? FString(AHataNight::Map) : Place == EPlace::Room ? MapOf(HataUnits::ToText(Session().Profile().run.roomId)) : !Last.empty() ? MapOf(HataUnits::ToText(Last)) : (Place == EPlace::Hub || Place == EPlace::Ending) && FPackageName::DoesPackageExist(HubMap) ? FString(HubMap) : FString();
	if (Map.IsEmpty())
	{
		Map = BootMap;
	}
	Screens().Fade(true, 0.35f, Answered([this, Map]
	{
		Screens().ShowHud(nullptr);
		UGameplayStatics::OpenLevel(GetGameInstance()->GetWorld(), *Map);
	}));
}

void UHataFlow::WorldReady(UWorld& InWorld, AHataCharacter& Hero)
{
	++World;
	Player = &Hero;
	Shot = nullptr;
	Spoken.clear();
	TalkThing.Reset();
	TalkFallen.Reset();
	FallenPose.Reset();
	bFallenLies = bByHim = false;
	Fight = nullptr;
	Ask = EAsk::None;
	bOver = bTalkDue = false;
	bDark = true;
	bHushed = false;
	Asides.Reset();
	AsideMouth = nullptr;
	AsideFor = AsideAge = FrozenFor = 0.0f;
	bFrozen = bPaused = bLooksUp = false;
	PauseCall = 0.0f;
	ShotSide = 0.0;
	Knocking = INDEX_NONE;
	Walkers.Reset();
	Household.Reset();
	Households.Reset();
	Visitors.Reset();
	SeenOff.Reset();
	Things.Reset();
	bOneHasLeft = bTold = bFound = false;
	Poses.Reset();
	Ranks.Reset();
	PoleAt.Reset();
	bSitsAtPole = bKneelsAtPole = bHoldsItOut = bHasTheWhisk = bHeldForHim = bSeenSo = false;
	StepsBack = HeldFor = 0.0f;
	Hurt.Reset();
	StruckAt.Reset();
	Leaning.Reset();
	LooksAt.Reset();
	RedOnHim = 0;
	StoodAt.Reset();
	Roster.Reset();
	Ends = FEnding();
	People.Reset();
	Lights.Reset();
	Usable.Reset();
	Near = INDEX_NONE;
	Shown.Reset();
	Hero.OnInteract.AddUObject(this, &UHataFlow::Interact);
	Hero.OnPause.AddUObject(this, &UHataFlow::OpenPause);

	const auto Collect = [&]
	{
		Markers.Reset();
		for (TActorIterator<AHataMarker> It(&InWorld); It; ++It)
		{
			Markers.Add(*It);
		}
		Markers.Sort([](const AHataMarker& A, const AHataMarker& B) { return A.Order < B.Order; });
	};
	Collect();
	if (Markers.IsEmpty())
	{
		const std::string Last = Next == EPlace::Ending ? hata::EndingRoom(Session().Content(), Session().Profile()) : std::string();
		const hata::ChapterDef* Chapter = Last.empty() ? nullptr : Session().ChapterOfRoom(Last);
		const auto LastRoom = Chapter ? std::find_if(Chapter->rooms.begin(), Chapter->rooms.end(), [&Last](const hata::RoomDef& One) { return One.id == Last; }) : std::vector<hata::RoomDef>::const_iterator();
		const hata::RoomDef* Room = Next == EPlace::Room ? Session().CurrentRoom() : Chapter && LastRoom != Chapter->rooms.end() ? &*LastRoom : nullptr;
		Chapter = Room ? Session().ChapterOfRoom(Room->id) : nullptr;
		const hata::BossDef* Boss = Chapter ? Session().FindBoss(Chapter->bossId) : nullptr;
		if (!Last.empty() && !Room) { HataPlainRoom::BuildHome(InWorld); } else
		{
			HataPlainRoom::Build(InWorld, Room, Room ? SpeakersHere() : TArray<FString>(), Boss, Chapter && Chapter->orders.start > 0 && Room->kind == hata::RoomKind::Story);
		}
		Collect();
	}
	switch (Next)
	{
		case EPlace::Title: StartTitle(); break;
		case EPlace::Hub: StartHub(); break;
		case EPlace::Room: StartRoom(); break;
		case EPlace::Night: StartNight(); break;
		case EPlace::Ending: StartEnding(); break;
	}
}

void UHataFlow::Tick(float DeltaSeconds)
{
	UHataSession& S = Session();
	const bool bPlaying = Now != EStage::Title;
	S.TickClock(FApp::GetDeltaTime(), Watch.IsValid() && Watch->TakeAny(), bPlaying);
	KeepLog();
	const bool bTalk = Ask == EAsk::Dialogue && SpokenNow < static_cast<int32>(Spoken.size());
	AHataFighter* Speaker = bTalk ? SpeakerHere({Spoken[SpokenNow]}) : nullptr;
	if (bTalk && !Speaker && TalkFallen.IsValid() && HataUnits::ToText(Spoken[SpokenNow]->speaker) != HeroName && !Session().Cleared(Session().Profile().run.chapterId))
	{
		Speaker = TalkFallen.Get();
	}
	TickFallen(Speaker);
	TickPole(Speaker);
	TickHurt();
	AHataFighter* Speaks = bTalk && !Speaker && HataUnits::ToText(Spoken[SpokenNow]->speaker) == TEXT("左吉") ? Player.Get() : bTalk ? Speaker : AsideMouth.Get();
	if (Voice.IsValid() && Voice != Speaks)
	{
		Voice->Speak(false);
	}
	Voice = Speaks;
	// Nobody talks to people with a drawn sword in his hand. On the way to another map he leaves it where it is until the picture is black.
	if (Player.IsValid() && (Now == EStage::Hub || Now == EStage::Room || Now == EStage::Ending))
	{
		const bool bAtEase = Now != EStage::Room || bTalk || Ask == EAsk::Writing || Ask == EAsk::Promotion || (Fight.IsValid() && Fight->IsCalm());
		Player->Visual->Rests(bAtEase, Now != EStage::Room || bDark);
		Player->Visual->Attends(bTalk && Now != EStage::Hub);
	}
	if (Speaks)
	{
		Speaks->Speak(!bTalk || Screens().Writing());
	}
	// Whoever has no part in a fight gets down while it lasts, if his body has a clip for it ("states": {"hides": ...} in Content/Data/bodies).
	static const FString Hides = TEXT("hides");
	const bool bDanger = Now == EStage::Room && Fight.IsValid() && Fight->LivingEnemies() > 0;
	for (AHataFighter* Person : People)
	{
		if (Person)
		{
			const FHataBody* Body = bDanger ? HataBodies::Find(Person->DisplayName.ToString()) : nullptr;
			// Whoever turns round from his work by himself stays with the one he talks to, and does not go back to it after every line.
			const bool bTalks = Person == Speaker || (bTalk && Person == TalkPartner && TurnsHimself(Person->DisplayName.ToString()));
			const FString* Acts = Poses.Find(Person);
			const FString Lies = Acts ? (Person == Speaker ? HataShot::Speaking(*Acts) : *Acts) : StateAtStake(Person);
			Person->Show(Standing, !Lies.IsEmpty() ? Lies : bTalks && !BackTurned(Person) ? FString(TEXT("talk")) : Body && Body->States.Contains(Hides) ? Hides : FString(), 0.0f);
		}
	}
	AHataCharacter* Hero = Player.Get();
	if (!Hero || !Fight.IsValid())
	{
		return;
	}
	TickAsides(DeltaSeconds);
	TickWalkers(DeltaSeconds);
	TickFerry(DeltaSeconds);
	TickTent(DeltaSeconds);
	if (StepsBack > 0.0f)
	{
		StepsBack -= DeltaSeconds;
		if (const hata::FighterId Lord = Fight->BossAtTheEnd(); Lord != hata::kNoFighter)
		{
			// Whoever has struck the last blow stands breast to breast with a man who now sinks to the ground.
			const double Gap = FVector::Dist2D(Fight->FeetOf(Lord), Fight->FeetOf(Player->CoreId));
			if (Gap < OutOfHisWay) { Fight->StepBack(Lord, FMath::Min(OutOfHisWay, Gap + GivesWaySpeed * DeltaSeconds)); }
		}
	}
	TickEnding(DeltaSeconds);
	DyeHisBanner();
	if ((bAway || (bPadGone && UsingGamepad())) && !Fight->Holding())
	{
		OpenPause();                                              // nobody could play when a talk ended or the map had loaded
	}
	GetsUp = FMath::Max(0.0f, GetsUp - DeltaSeconds);
	Hero->bGetsUp = GetsUp > 0.0f;
	if (ShotSettles > 0 && Shot.IsValid())
	{
		--ShotSettles;                                             // whoever has just been placed takes a few frames to sit down
		HataShot::Aim(*Shot, ShotSeen, ShotFrom, ShotSide);
		ShotHead = ShotSeen.Body.IsValid() ? HataShot::HeadOf(*ShotSeen.Body) : FVector::ZeroVector;
	}
	else if (Shot.IsValid() && (bPaused || bHeldForHim) && ShotSeen.Body.IsValid())
	{
		HataShot::Follow(*Shot, *ShotSeen.Body, ShotHead, DeltaSeconds);
	}
	else if (Shot.IsValid() && Ask == EAsk::Dialogue && ShotSeen.Body.IsValid() && Fight->BossBodies().Contains(ShotSeen.Body->CoreId) && !HandIn(Spoken).IsEmpty())
	{
		HataShot::Follow(*Shot, *ShotSeen.Body, ShotHead, DeltaSeconds);      // she sinks to her knees only while she speaks
	}
	if (Now == EStage::Room && !bOver && Fight->Boons() && Fight->Boons()->Warded() != S.Noted(UHataSession::ENote::WardHeld))
	{
		S.SetNote(UHataSession::ENote::WardHeld, Fight->Boons()->Warded());
	}
	Near = INDEX_NONE;
	if (!Screens().Blocking() && !Fight->Holding())
	{
		double Nearest = TNumericLimits<double>::Max();
		for (int32 i = 0; i < Usable.Num(); ++i)
		{
			const double Distance = FVector::Dist2D(Hero->Feet(), Usable[i].Where);
			if (Distance < Usable[i].Radius && Distance < Nearest)
			{
				Nearest = Distance;
				Near = i;
			}
		}
	}
	const FString Text = Near == INDEX_NONE ? FString() : FString::Printf(TEXT("[%s] %s"), *AHataCharacter::KeyLabel(EHataAct::Interact, UsingGamepad()), *Usable[Near].Prompt);
	if (Text != Shown)
	{
		Shown = Text;
		Screens().ShowPrompt(Text, Near != INDEX_NONE && Usable[Near].Point != INDEX_NONE);
	}
	TickGoal();
}

// What the player spends his time on in this room, for the run log.
void UHataFlow::KeepLog()
{
	hata::RunLogger& Log = Session().Log();
	if (!Log.Open() || Now == EStage::Travelling || Ask == EAsk::Pause)
	{
		return;
	}
	const bool bFights = Now == EStage::Room && Fight.IsValid() && !Fight->Holding() && (Fight->LivingEnemies() > 0 || Fight->StillToCome() > 0 || Fight->GoalState().running);
	const hata::RoomTime Kind = Ask == EAsk::Dialogue || Ask == EAsk::Writing ? hata::RoomTime::Talk : Ask != EAsk::None ? hata::RoomTime::Choose : bFights ? hata::RoomTime::Fight : hata::RoomTime::Walk;
	Log.Add(Kind, FApp::GetDeltaTime());
	if (Now == EStage::Room && !bOver && Fight.IsValid() && Fight->PlayerState())
	{
		Log.Health(Fight->PlayerState()->health);
	}
}

void UHataFlow::Save()
{
	Session().SaveSoon();
}

// ---- What can be used where ---------------------------------------------------------------------------------------------------

const AHataMarker* UHataFlow::MarkerOf(EHataMarker Kind) const
{
	const TObjectPtr<AHataMarker>* Found = Markers.FindByPredicate([Kind](const AHataMarker* Marker) { return Marker && Marker->Kind == Kind; });
	return Found ? Found->Get() : nullptr;
}

void UHataFlow::AddSpot(EHataMarker Kind, const FString& Id, const FString& Prompt, const FVector& Where, double Radius, TFunction<void()> Use, bool bFresh)
{
	Usable.Add({Kind, Id, Prompt, Where, FMath::Max(Radius, 160.0), bFresh, INDEX_NONE, MoveTemp(Use)});
	if (Kind != EHataMarker::Npc)
	{
		PutLamp(Kind, Where);
	}
}

void UHataFlow::PutLamp(EHataMarker Kind, const FVector& Where)
{
	APointLight* Light = GetGameInstance()->GetWorld()->SpawnActor<APointLight>(Where + FVector(0.0, 0.0, 130.0), FRotator::ZeroRotator);
	if (Light)
	{
		UPointLightComponent* Lamp = Light->PointLightComponent;
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(Kind == EHataMarker::Clue ? 6.0f : 14.0f);
		Lamp->SetAttenuationRadius(520.0f);
		Lamp->SetLightColor(Kind == EHataMarker::Door ? FLinearColor(1.0f, 0.62f, 0.3f) : Kind == EHataMarker::Clue ? FLinearColor(1.0f, 0.25f, 0.18f) : FLinearColor(1.0f, 0.82f, 0.45f));
		Lamp->SetCastShadows(false);
		Lights.Add(Light);
	}
}

void UHataFlow::ClearSpots()
{
	Usable.Reset();
	Near = INDEX_NONE;
	if (Knocking != INDEX_NONE && Fight.IsValid())
	{
		Fight->Press(Knocking, false);
	}
	Knocking = INDEX_NONE;
	for (AActor* Light : Lights)
	{
		if (Light)
		{
			Light->Destroy();
		}
	}
	Lights.Reset();
	if (!Shown.IsEmpty())
	{
		Shown.Reset();
		Screens().ShowPrompt(Shown);
	}
}

void UHataFlow::Interact()
{
	if (Ask == EAsk::None && !Screens().Blocking() && Usable.IsValidIndex(Near) && Usable[Near].Use)
	{
		const TFunction<void()> Use = Usable[Near].Use;              // a copy: using it may rebuild the list
		Use();
	}
}

void UHataFlow::PlayScene(const std::vector<hata::LineDef>& Script, const char* Scene, TFunction<void()> Then, bool bWhenHeard, const FHataPart& Part)
{
	hata::Profile& Profile = Session().Edit();
	const std::vector<const hata::LineDef*> Chosen = hata::SelectScene(Script, Profile, Profile.lastRun, Scene);
	const auto At = [&Chosen](const char* Id, size_t Otherwise)
	{
		const auto Found = std::find_if(Chosen.begin(), Chosen.end(), [Id](const hata::LineDef* Line) { return Id && Line->id == Id; });
		return Found == Chosen.end() ? Otherwise : static_cast<size_t>(Found - Chosen.begin());
	};
	const size_t First = At(Part.First, 0), End = At(Part.Before, Chosen.size());
	const std::vector<const hata::LineDef*> Told(Chosen.begin() + First, Chosen.begin() + FMath::Max(First, End));
	if (Told.empty())
	{
		Then();
		return;
	}
	Say(TEXT("scene"), FString::Printf(TEXT("%s %s %d lines"), UTF8_TO_TCHAR(Scene), *HataUnits::ToText(Told.front()->id), static_cast<int32>(Told.size())));
	// Marked at once, so that neither skipping nor leaving the game in the middle can lose a flag of the story. A scene that comes only once and
	// that nobody can walk past is marked at its end instead, which skipping reaches as well: whoever leaves in the middle sees it again.
	const auto Mark = [this, Chosen, bWhole = End == Chosen.size()]
	{
		if (!bWhole) { return; }
		hata::MarkSeen(Chosen, Session().Edit());
		Session().Director().SyncClues();
	};
	if (!bWhenHeard)
	{
		Mark();
	}
	Spoken = Told;
	SpokenNow = 0;
	Staged = 0;
	Cuts = 0;
	bSeenSo = false;
	Tent.Shuts.Reset();
	Leaving.Reset();
	for (const hata::ChapterStory& Story : Session().Stories())
	{
		for (const auto& [Flag, Who] : Story.leaves)
		{
			if (std::any_of(Told.begin(), Told.end(), [&Flag](const hata::LineDef* Line) { return Lists(Line->setsFlags, Flag); })) { Leaving = HataUnits::ToText(Who); }
		}
	}
	TalkPartner = SpeakerHere(Told);
	AHataFighter* Fallen = nullptr;
	if (const TOptional<FVector> Thing = ThingTalkedAbout(Told, &Fallen); Thing.IsSet())
	{
		TalkThing = Thing;
	}
	if (Fallen)
	{
		TalkThing.Reset();
		FindsHim(Told.front()->id, *Fallen);
	}
	TellFrom(0, [this, Then = MoveTemp(Then), Mark, bWhenHeard, Told]
	{
		Ask = EAsk::None;
		Stage(Told.size());
		for (size_t i = 0; i < Told.size(); ++i) { ChangePlaces(Told, i); }       // who skips the talk finds the same people there
		RunAway(Told, Told.size());
		TakeGifts(Told, Told.size());
		LeaveHimAlone(Told);
		for (const hata::ChapterStory& Story : Session().Stories())
		{
			const auto Last = std::find_if(Told.begin(), Told.end(), [&Story](const hata::LineDef* Line) { return !Story.darkLine.empty() && Line->id == Story.darkLine; });
			const AHataFighter* Person = Last == Told.end() ? nullptr : SpeakerHere({*Last});
			if (Person)
			{
				SnuffLamp(Person->Feet());
				bTold = true;
			}
		}
		if (bWhenHeard)
		{
			Mark();
		}
		Spoken.clear();
		TalkThing.Reset();
		LeaveHimThere();
		EndShot();
		if (Player.IsValid()) { Player->Visual->Kneels(false, true); }            // who skips the talk still kneels there
		if (Now == EStage::Room && !bOver && Fight->IsCalm()) { Fight->Calm(false); }
		Then();
	});
}

void UHataFlow::TellFrom(int32 First, TFunction<void()> Then)
{
	const std::vector<hata::ChapterStory>& All = Session().Stories();
	TArray<FHataLine> Lines;
	std::string Writes;
	int32 Rest = First;
	bool bBlinks = false;
	for (; Rest < static_cast<int32>(Spoken.size()) && Writes.empty() && !bBlinks; ++Rest)
	{
		const hata::LineDef* Line = Spoken[Rest];
		const bool bPage = std::any_of(All.begin(), All.end(), [Line](const hata::ChapterStory& Story) { return Lists(Story.pageLines, Line->id); });
		Lines.Add({HataUnits::ToText(Line->speaker), HataUnits::ToText(Line->text), bPage});
		Writes = Line->write;
		bBlinks = BlinksAfter(Line->id);
	}
	const auto GoOn = [this, Rest, Then = MoveTemp(Then)]
	{
		if (Rest < static_cast<int32>(Spoken.size())) { TellFrom(Rest, Then); } else { Then(); }
	};
	Ask = EAsk::Dialogue;
	Screens().ShowDialogue(Lines, Answered([this, Writes, GoOn, bBlinks]
	{
		if (bBlinks)
		{
			Blink(GoOn);
			return;
		}
		if (Writes.empty())
		{
			GoOn();
			return;
		}
		Ask = EAsk::Writing;
		const FString Id = HataUnits::ToText(Writes);
		const bool bThere = Screens().ShowWriting(Writes, [this, Asked = World, Id, GoOn](bool bSkipped)
		{
			if (Asked != World) { return; }
			if (StoodAt.IsSet()) { Fight->PutPlayer(StoodAt->GetLocation(), StoodAt->Rotator().Yaw); }     // behind the page: he does not rise with his sword through the table
			StoodAt.Reset();
			if (!Ends.bSeated)
			{
				GetsUp = GetsUpFor;
				Player->bGetsUp = true;
				Kneel(false);
			}
			Say(TEXT("written"), Id + (bSkipped ? TEXT(", skipped") : TEXT(", by his own hand")));
			GoOn();
		});
		Say(TEXT("writing"), Id + (bThere ? TEXT("") : TEXT(" is missing")));
		if (!bThere)
		{
			GoOn();
			return;
		}
		if (Now != EStage::Ending && TalkPartner.IsValid() && TurnsHimself(TalkPartner->DisplayName.ToString()))
		{
			WalkOver(*TalkPartner);                                  // who has skipped the talk still stands at the door
			SitDownAt(*TalkPartner);
		}
		Kneel(true);
	}), [this, Asked = World, First](int32 Line)
	{
		if (Asked == World) { FollowTalk(First + Line); }
	});
}

void UHataFlow::Reveal(float Seconds, TFunction<void()> Then)
{
	if (!bDark && Screens().Darkness() <= 0.0f)
	{
		Then();
		return;
	}
	Seconds = bDark ? Seconds : FMath::Min(Seconds, 0.4f);        // it is coming already, and somebody is in a hurry
	bDark = false;
	Screens().Fade(false, Seconds, Answered(MoveTemp(Then)));
}

void UHataFlow::HearOpening(const std::string& Line)
{
	UWorld& Map = *Player->GetWorld();
	if (Line == HataOpening::Glow)
	{
		const FVector Outside = Player->Feet() + FVector(650.0, 300.0, 100.0);
		HataOpening::Hush(Map, HataOpening::FirstLine, &Outside);
	}
	else if (Line.empty() || Line == HataOpening::DoorGives)
	{
		bHushed = false;
		HataOpening::Unhush(Map, Fight.Get(), HataUnits::ToText(Session().Profile().run.roomId));
	}
	for (const HataOpening::FNoise& Noise : HataOpening::Noises())
	{
		if (Line == Noise.Line)
		{
			After(FMath::Max(Noise.After, 0.01f), [this, &Noise] { if (bDark || bLooksUp || Now == EStage::Night) { HataOpening::Play(*Player->GetWorld(), Noise); } });
		}
	}
}

void UHataFlow::HearLine(const std::string& Sound)
{
	UHataFeedback* Feedback = Sound.empty() || !Player.IsValid() ? nullptr : Player->GetWorld()->GetSubsystem<UHataFeedback>();
	if (Feedback)
	{
		Feedback->Cue(HataUnits::ToText(Sound));
		Say(TEXT("heard"), HataUnits::ToText(Sound));
	}
}

// Shows whoever speaks, seen by the other one. A thing that is talked about comes first, and what he says to himself about the
// place he stands in begins with the view of the place.
void UHataFlow::FollowTalk(int32 Line)
{
	if (Line >= static_cast<int32>(Spoken.size()) || !Player.IsValid() || !Fight.IsValid())
	{
		return;
	}
	SpokenNow = Line;
	Say(TEXT("line"), HataUnits::ToText(Spoken[Line]->id));       // the people and the gate of a room wait for some of them (UHataRoomCues)
	HearLine(Spoken[Line]->sound);
	if (Now == EStage::Night)
	{
		HearOpening(Spoken[Line]->id);
		Night->Follow(Spoken[Line]->id);
		if (Spoken[Line]->id == HataOpening::DraggedAway)
		{
			bDark = true;                                            // she is only heard now
			Screens().Fade(true, 0.5f, [] {});
		}
		else
		{
			Reveal(2.4f, [] {});
		}
		return;
	}
	if (bDark)
	{
		if (Spoken[Line]->id != HataOpening::Outside && !(StoryNow() && Spoken[Line]->id == StoryNow()->revealLine))
		{
			if (Now == EStage::Room) { HearOpening(Spoken[Line]->id); }
			return;
		}
		if (bHushed) { HearOpening(std::string()); }              // the sounds of the place come with the picture of it
		Reveal(1.4f, [] {});                                      // seen from behind, with the place in front of him
		return;
	}
	if (bLooksUp)
	{
		if (!StoryNow() || Spoken[Line]->id != StoryNow()->revealLine)
		{
			HearOpening(Spoken[Line]->id);
			return;                                               // he still lies there, and it is only voices
		}
		bLooksUp = false;
		if (bHushed) { HearOpening(std::string()); }
		EndShot(0.0f);                                            // he is on his feet, and sees the place
		return;
	}
	const std::string MaskBreaks = StoryNow() ? StoryNow()->unmaskLine : std::string();
	const bool bUnmasked = std::any_of(Spoken.begin(), Spoken.begin() + Line + 1, [&MaskBreaks](const hata::LineDef* One) { return One->id == MaskBreaks; });
	AHataFighter* Masked = Fight->BossBodies().IsEmpty() ? nullptr : Fight->BodyOf(Fight->BossBodies()[0]);
	if (Spoken[Line]->id == MaskBreaks && Masked)
	{
		Masked->BreakMask();
	}
	const FString Who = HataUnits::ToText(Spoken[Line]->speaker);
	Stage(static_cast<size_t>(Line) + 1);
	RunAway(Spoken, static_cast<size_t>(Line));
	TakeGifts(Spoken, static_cast<size_t>(Line));
	SeeOff(static_cast<size_t>(Line));
	LetGo(static_cast<size_t>(Line));
	if (StoryNow() && Spoken[Line]->id == StoryNow()->turnLine)
	{
		if (const AHataFighter* Turns = SpeakerHere({Spoken[Line]})) { WalkOver(*Turns); }
	}
	if (Ends.bWide)
	{
		return;
	}
	Tent.Shuts.Reset();
	if (bSeenSo)
	{
		bSeenSo = false;
		if (AHataFighter* Other = SpeakerHere({Spoken[Line]})) { TalkPartner = Other; }
		return;
	}
	const HataShot::FSubject Hero{Player.Get()}, Thing{nullptr, TalkThing.Get(FVector::ZeroVector)};
	// A look marker may bear the id of a line in the middle of a talk, or of the first one of a talk in which somebody speaks who stands there: then it is what is seen while that line is said.
	const FName Said(HataUnits::ToText(Spoken[Line]->id));
	const TObjectPtr<AHataMarker>* Look = Now == EStage::Room ? Markers.FindByPredicate([&Said](const AHataMarker* One) { return One && One->Kind == EHataMarker::Look && One->Id == Said; }) : nullptr;
	if (Look && !LooksAt.IsSet())
	{
		Frame(HataShot::FSubject{nullptr, (*Look)->GetActorLocation()}, Hero);
		return;
	}
	if (TalkThing.IsSet() && Line == 0)
	{
		Frame(Thing, Hero);
		return;
	}
	if (LooksAt.IsSet())
	{
		HataShot::FSubject There{nullptr, LooksAt.GetValue()};
		There.Away = LooksFrom;
		Frame(There, Hero);
		LooksAt.Reset();
		LooksFrom = FromAfar;
		return;
	}
	if (Who == HeroName)
	{
		if (TalkThing.IsSet())
		{
			Frame(Hero, Thing);
		}
		else if (TalkPartner.IsValid())
		{
			// The banner hangs behind the one who sits against its pole, and over his shoulder one would see nothing but the cloth.
			Frame(HataShot::FSubject{Player.Get(), FVector::ZeroVector, PoleAt.IsSet() && TalkPartner == Masked}, TalkPartner == TalkFallen ? Beaten() : HataShot::FSubject{TalkPartner.Get()});
		}
		else if (Line > 0)
		{
			Frame(Hero, Hero);
		}
		return;
	}
	if (Now == EStage::Room && StillInside(Who) && !SpeakerHere({Spoken[Line]}))
	{
		const TObjectPtr<AHataMarker>* Door = Markers.FindByPredicate([&Who](const AHataMarker* One) { return One && One->Kind == EHataMarker::Npc && One->IdText() == Who; });
		if (Door) { PlacePerson((*Door)->GetActorLocation(), (*Door)->GetActorRotation().Yaw, Who); }
	}
	if (WalksUp(Who) && Now == EStage::Room)
	{
		for (const hata::FighterId Body : Fight->BossBodies()) { Fight->LastWords(Body, false); }      // whoever comes now finds the boss dead
		if (People.IsEmpty() && !HandIn(Spoken).IsEmpty())
		{
			Fight->StepBack(Fight->BossAtTheEnd(), OutOfHerReach);         // between two pictures: he has knelt close to her until now
			Player->Visual->Kneels(false, true);
			// The picture is taken in this very moment, so he has to stand there already.
			Player->Place(Fight->FeetOf(Player->CoreId), Player->GetActorRotation().Yaw, FVector::ZeroVector);
			if (const hata::Fighter* Me = Fight->PlayerState()) { Player->Show(*Me, FString(), 0.0f); }
		}
		if (!SpeakerHere({Spoken[Line]})) { Bring(Who); }
	}
	if (AHataFighter* Other = SpeakerHere({Spoken[Line]}))
	{
		ChangePlaces(Spoken, static_cast<size_t>(Line));
		TalkPartner = Other;                                      // somebody who is only heard leaves the picture as it is
		if (const TOptional<FVector> Instead = SeenAs(*Other); Instead.IsSet())
		{
			Frame(HataShot::FSubject{nullptr, Instead.GetValue()}, Hero);
		}
		else
		{
			Frame(HataShot::FSubject{Other, FVector::ZeroVector, bUnmasked && Other == Masked, PoleAt.IsSet() && Other == Masked && !bKneelsAtPole}, Hero);
		}
	}
	else if (TalkFallen.IsValid() && !Session().Cleared(Session().Profile().run.chapterId))
	{
		FrameHim();                                               // one of those whom he has beaten, in every line of his. When it is told once more, it is a child who asks
	}
}

// Somebody without a marker on this map walks up when the fight is over. He stands where there is room, three steps away.
void UHataFlow::Bring(const FString& Who)
{
	const FVector Hero = Player->Feet(), Fallen = TalkPartner.IsValid() ? TalkPartner->GetActorLocation() : Hero + Player->GetActorForwardVector() * 200.0;
	const FVector Away = (Hero - Fallen).GetSafeNormal2D(1.0e-4, -Player->GetActorForwardVector());
	// Nobody steps on those who lie there, or stands in somebody who has come before him.
	const auto Clear = [&](const FVector& Place)
	{
		bool bClear = FVector::Dist2D(Place, Fallen) > 140.0;
		for (const hata::FighterId Id : Fight->BossBodies()) { const AHataFighter* Body = Fight->BodyOf(Id); bClear &= !Body || FVector::Dist2D(Place, Body->Visual->Trunk()) > 130.0; }
		for (const AHataFighter* Person : People) { bClear &= !Person || Person->IsHidden() || FVector::Dist2D(Place, Person->Feet()) > 100.0; }
		return bClear;
	};
	for (const double Metres : {2.6, 1.9, 3.4})
	{
		for (const double Turn : {90.0, -90.0, 60.0, -60.0, 120.0, -120.0, 20.0, -20.0})
		{
			const FVector Place = Hero + Away.RotateAngleAxis(Turn, FVector::UpVector) * Metres * HataUnits::CmPerMetre;
			double MissedBy = 0.0;
			const TArray<FVector> Way = Fight->Ground().FindWay(Hero, Place, MissedBy);
			// The search ends within one cell of the goal. A long way round means that something stands between the two.
			if (MissedBy < 45.0 && Way.Num() < Metres * 100.0 / 45.0 + 4.0 && Clear(Place))
			{
				PlacePerson(Place, (Hero - Place).Rotation().Yaw, Who);
				return;
			}
		}
	}
}

AHataFighter* UHataFlow::SpeakerHere(const std::vector<const hata::LineDef*>& Lines) const
{
	for (const hata::LineDef* Line : Lines)
	{
		const FString Who = HataUnits::ToText(Line->speaker);
		const TObjectPtr<AHataFighter>* Person = People.FindByPredicate([&](const AHataFighter* Other) { return Other && (Other->DisplayName.ToString() == Who || Other->DisplayName.ToString() == PersonOf(Who)); });
		if (Person)
		{
			return *Person;
		}
		if (AHataFighter* Other = SomebodyCalled(Who))
		{
			return Other;
		}
		if (AHataFighter* Boss = BossCalled(Who))                 // he speaks before and after his fight
		{
			return Boss;
		}
	}
	return nullptr;
}

// Two names can mean one man, see "names" in Content/Data/bodies. And whoever speaks can be among those who wait for something, or among those who fight:
// for him, or round the banner of a boss.
AHataFighter* UHataFlow::SomebodyCalled(const FString& Who) const
{
	const FHataBody* His = HataBodies::Find(Who);
	const auto Is = [&](const AHataFighter* Body)
	{
		return Body && (Body->DisplayName.ToString() == Who || (His && His->Names.Num() > 1 && HataBodies::Find(Body->DisplayName.ToString()) == His));
	};
	for (AHataFighter* Person : People) { if (Is(Person)) { return Person; } }
	for (const TArray<FWaits>* All : {&Queue, &Aboard})
	{
		for (const FWaits& One : *All) { if (Is(One.Body.Get())) { return One.Body.Get(); } }
	}
	for (const auto& [Id, Body] : Now == EStage::Room && Fight.IsValid() && Fight->World() ? Fight->AllBodies() : TMap<hata::FighterId, TWeakObjectPtr<AHataFighter>>())
	{
		const hata::Fighter* F = Fight->World()->Find(Id);
		const bool bNamed = F && Body.Get() != Player.Get() && (F->team == hata::Team::Player || Fight->MenOfTheField().Contains(Id));
		if (bNamed && !Body->IsHidden() && Is(Body.Get())) { return Body.Get(); }
	}
	return OneOfTheirs(Who);
}

TOptional<FVector> UHataFlow::ThingTalkedAbout(const std::vector<const hata::LineDef*>& Lines, AHataFighter** OutFallen) const
{
	// Somebody else can stand by, and have his word later: then only the one who bears that name will do.
	const bool bSomebody = SpeakerHere(Lines) != nullptr;
	const bool bUnseen = OutFallen && std::any_of(Lines.begin(), Lines.end(), [this](const hata::LineDef* Line) { const FString Who = HataUnits::ToText(Line->speaker); return Who != HeroName && !WalksUp(Who) && !StillInside(Who) && !SpeakerHere({Line}); });
	if (Now != EStage::Room || (bSomebody && !bUnseen))
	{
		return {};
	}
	const FName Talk(HataUnits::ToText(Lines.front()->id));
	const bool bAlone = std::all_of(Lines.begin(), Lines.end(), [](const hata::LineDef* Line) { return HataUnits::ToText(Line->speaker) == HeroName; });
	const AHataMarker* Found = nullptr;
	for (const AHataMarker* Marker : Markers)
	{
		// A marker without a name stands for what was written for this room, not for a talk that can come up in many of them.
		if (!bSomebody && Marker && Marker->Kind == EHataMarker::Look && (Marker->Id == Talk || (Marker->Id.IsNone() && !Found && bAlone && Lines.front()->roomIds.size() == 1)))
		{
			Found = Marker;
			if (Marker->Id == Talk) { break; }
		}
	}
	if (Found)
	{
		return Found->GetActorLocation();
	}
	// One of those whom he has beaten: whoever bears the name of the speaker, and for some talks simply the nearest. Where a banner was to be won it is the man
	// who has sat down beside it, and when nobody has, one of those who lie there: whatever he fights with, he is one of its soldiers.
	const std::vector<hata::ChapterStory>& All = Session().Stories();
	const bool bAnybody = std::any_of(All.begin(), All.end(), [&Lines](const hata::ChapterStory& Story) { return Lists(Story.fallenLines, Lines.front()->id); });
	const bool bByTheBanner = Fight->Goal() && Fight->Goal()->kind == hata::EncounterKind::Seize && !Session().Cleared(Session().Profile().run.chapterId);       // told once more, a child asks about him
	AHataFighter* Nearest = nullptr;
	double High = 0.0;
	int32 Best = 0;
	const auto Away = [this](const AHataFighter* Body) { return FVector::DistSquared2D(Body->GetActorLocation(), Player->GetActorLocation()); };
	for (const hata::Fighter& F : Fight->World()->Fighters())
	{
		const bool bSits = F.out && Fight->World()->Seated(F.id) != "";
		AHataFighter* Body = F.team == hata::Team::Enemy && (F.phase == hata::Phase::Dead || (bSits && !bAnybody)) ? Fight->BodyOf(F.id) : nullptr;
		if (!Body || Body->IsHidden()) { continue; }
		const FHataBody* Row = HataBodies::Find(HataUnits::ToText(F.def.id));                 // the sign calls him 阵太鼓, and when he speaks he is 鼓手: see "names"
		const bool bNamed = std::any_of(Lines.begin(), Lines.end(), [Body, Row, &F](const hata::LineDef* Line)
		{
			const FString Voice = HataUnits::ToText(Line->speaker);
			return Voice == Body->DisplayName.ToString() || (Row && Row->Names.Contains(Voice)) || SpeaksFor(Voice, F.def.id);
		});
		const int32 Fits = bSomebody ? (bNamed ? 2 : 0) : bByTheBanner && bSits ? 3 : bAnybody || bNamed ? 2 : bByTheBanner ? 1 : 0;
		if (Fits > Best || (Fits > 0 && Fits == Best && Away(Body) < Away(Nearest)))
		{
			Nearest = Body;
			Best = Fits;
			High = bSits || (Row && Row->Style == TEXT("drum")) ? 70.0 : 25.0;             // whoever carries a drum dies on his knees behind it
		}
	}
	if (OutFallen && !bAnybody && !bAlone) { *OutFallen = Nearest; }                     // he has a word himself; of the others Sakichi only speaks
	return Nearest ? TOptional<FVector>(Nearest->Feet() + FVector(0.0, 0.0, High)) : TOptional<FVector>();
}

void UHataFlow::Frame(const HataShot::FSubject& Seen, const HataShot::FSubject& From)
{
	APlayerController* Owning = Player.IsValid() ? Cast<APlayerController>(Player->GetController()) : nullptr;
	if (!Owning || (Shot.IsValid() && AskedSeen == Seen && AskedFrom == From))
	{
		return;
	}
	const HataShot::FSubject& Partner = Seen.Body == Player ? From : Seen;
	if (Partner.Body != Player && !Ends.bSeated)
	{
		const FVector Toward = Player->GetActorLocation() - (Partner.Body.IsValid() ? Partner.Body->GetActorLocation() : Partner.Thing);
		const AHataFighter* Other = Partner.Body.Get();
		const bool bBesideHer = Other && !Player->Visual->AtRest() && (Other->bNoFoe || TurnsHimself(Other->DisplayName.ToString()));
		Fight->FacePlayer((-Toward).GetSafeNormal2D().RotateAngleAxis(bBesideHer ? BladePast : 0.0, FVector::UpVector));
		const TObjectPtr<AHataFighter>* Person = Partner.Body.IsValid() ? People.FindByPredicate([&](const AHataFighter* One) { return One == Partner.Body.Get(); }) : nullptr;
		if (Person && Toward.Size2D() < HataShot::CloseUp && !TurnsHimself((*Person)->DisplayName.ToString()) && !(Now == EStage::Ending && Poses.Contains(*Person)))
		{
			(*Person)->SetActorRotation(FRotator(0.0, Toward.Rotation().Yaw, 0.0));
		}
	}
	// In a long talk of two people the same two pictures would come twenty times. After two of each the lens goes nearer, for one of each: past nobody's shoulder, only his face.
	HataShot::FSubject Shows = Seen;
	const bool bTwo = Seen.Body.IsValid() && From.Body.IsValid() && Seen.Body != From.Body && !Seen.bLow && !Seen.bLies && !Seen.bFace;
	if (bTwo && Cuts % CutsRound >= CutsRound - 2) { Shows.bFace = true; }
	HataShot::FSubject Alone = Seen;
	Alone.bFace = true;
	if (Cut(Shows, From) || (Seen.Body.IsValid() && !Seen.bLies && Cut(Alone, Alone)))       // where there is no room for two there is some for his face
	{
		++Cuts;
		AskedSeen = Seen;
		AskedFrom = From;
	}
}

bool UHataFlow::Cut(const HataShot::FSubject& Seen, const HataShot::FSubject& From)
{
	APlayerController* Owning = Player.IsValid() ? Cast<APlayerController>(Player->GetController()) : nullptr;
	const AHataFighter* With = Seen.Body == Player ? From.Body.Get() : Seen.Body.Get();
	if (!Owning)
	{
		return false;
	}
	if (With && With != Player && ShotWith != With)
	{
		ShotWith = With;                                          // with somebody else it begins anew
		ShotSide = 0.0;
	}
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACameraActor* New = Player->GetWorld()->SpawnActor<ACameraActor>(Player->GetActorLocation(), FRotator::ZeroRotator, Always);
	if (!New || !HataShot::Aim(*New, Seen, From, ShotSide))
	{
		if (New) { New->Destroy(); }                              // no room for this one: the picture stays as it is
		return false;
	}
	Owning->SetViewTarget(New);                                   // a cut: on the way the camera would pass through walls and smear
	if (Owning->PlayerCameraManager) { Owning->PlayerCameraManager->SetGameCameraCutThisFrame(); }
	if (Shot.IsValid()) { HataShot::PutAway(*Shot, true); }
	Shot = New;
	ShotSeen = AskedSeen = Seen;
	ShotFrom = AskedFrom = From;
	ShotSettles = 6;
	if (With && With != Player && Seen.Body.IsValid() && From.Body.IsValid()) { ShotSide = HataShot::SideOf(New->GetActorLocation(), Seen, From); }
	return true;
}

void UHataFlow::EndShot(float Seconds)
{
	if (Now == EStage::Ending) { return; }                        // the last picture stays until it is black, see Darken
	APlayerController* Owning = Player.IsValid() ? Cast<APlayerController>(Player->GetController()) : nullptr;
	// He does not leave his banner behind. When one sees him again he has taken it up, so there is a cut and no gliding past the place where it was.
	const bool bTakesIt = Leaning.IsValid() && !Leaning->IsHidden() && Fight.IsValid() && Fight->LivingEnemies() == 0;
	if (Owning && Shot.IsValid())
	{
		const bool bCut = bTakesIt || Seconds <= 0.0f;
		Owning->SetViewTargetWithBlend(Player.Get(), bCut ? 0.0f : Seconds, VTBlend_EaseInOut, 2.0f);
		if (bCut && Owning->PlayerCameraManager) { Owning->PlayerCameraManager->SetGameCameraCutThisFrame(); }
		HataShot::PutAway(*Shot, bCut);
	}
	Shot = nullptr;
	if (bTakesIt) { LeansHisBanner(false); }
}

AHataFighter* UHataFlow::TalkWaiting() const
{
	const hata::Profile& Profile = Session().Profile();
	return SpeakerHere(hata::SelectScene(Session().Script(), Profile, Profile.lastRun, "room"));
}

void UHataFlow::HearOut(TFunction<void()> Then)
{
	if (!bTalkDue)
	{
		Then();
		return;
	}
	bTalkDue = false;
	PlayScene(Session().Script(), "room", [this, Then = MoveTemp(Then)]
	{
		Session().SetNote(UHataSession::ENote::Told, true);
		Save();
		OpenRoom();
		Then();
	});
}

// ---- Title --------------------------------------------------------------------------------------------------------------------

void UHataFlow::StartTitle()
{
	Now = EStage::Title;
	Session().ReloadSave();
	SpawnArena({}, TEXT("hub"));
	Screens().ShowHud(nullptr);
	AskTitle();                                                    // it has its own picture; the empty map behind it stays black
}

void UHataFlow::AskTitle()
{
	UHataSession& S = Session();
	const bool bBroken = !S.ContentError().IsEmpty();
	const FString Problem = bBroken ? TEXT("游戏数据无法读取，请重新安装：") + S.ContentError() : S.SaveProblem().IsEmpty() ? S.WriteProblem() : S.SaveProblem();
	if (bBroken && !SomebodyPlays())
	{
		// Nobody can go on from here, and a program would press the same key for ever. The one that plays has said so already (HataAutoplay.cpp).
		FString Script;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-HataAutoplay="), Script)) { HataSmoke::Say(TCHAR_TO_UTF8(*(TEXT("HATA_AUTOPLAY FAIL the data of the game cannot be read: ") + S.ContentError()))); }
		FPlatformMisc::RequestExitWithStatus(false, 1);
	}
	Ask = EAsk::Title;
	Say(TEXT("title"), Problem);
	Screens().ShowTitle(S.HasSave() && !bBroken, Problem, [this, bBroken, Asked = World](EHataTitle Answer)
	{
		if (Asked != World)
		{
			return;
		}
		Ask = EAsk::None;
		UHataSession& Current = Session();
		if (Answer == EHataTitle::QuitGame)
		{
			FPlatformMisc::RequestExit(false);
		}
		else if (bBroken)
		{
			AskTitle();
		}
		else if (Answer == EHataTitle::NewGame || !Current.HasSave())
		{
			Current.StartNewGame();
			Seeds.clear();
			Say(TEXT("new game"));
			SetOut();
		}
		else if (hata::EndingOpen(Current.Profile()))
		{
			Say(TEXT("continue"), TEXT("ending"));
			Travel(EPlace::Ending);
		}
		else if (Current.CurrentRoom())
		{
			Say(TEXT("continue"), HataUnits::ToText(Current.Profile().run.roomId));
			Travel(EPlace::Room);
		}
		else if (Current.Profile().runs == 0)
		{
			SetOut();
		}
		else
		{
			Say(TEXT("continue"), TEXT("hub"));
			Travel(EPlace::Hub);
		}
	}, S.RecordLine());
}

// ---- The ferry ------------------------------------------------------------------------------------------------------------------

void UHataFlow::StartHub()
{
	SpawnArena({}, TEXT("hub"));
	// If the game was closed before the end of the chapter had been told, it is told now, over black.
	TellVictory([this]
	{
		Reveal(0.8f, [] {});
		ArriveInHub();
	});
}

void UHataFlow::ArriveInHub()
{
	Now = EStage::Hub;
	Screens().ShowHud(Fight.Get());
	Say(TEXT("hub"), FString::Printf(TEXT("deaths %d%s"), Session().Profile().deaths, FPackageName::DoesPackageExist(HubMap) ? TEXT("") : NoMap));
	const auto Open = [this] { Fight->Hold(false); };
	AHataRoomScatter::ShowChapter(GetWorld(), FMath::Max(1, static_cast<int32>(OpenChapters().size())));     // what the river has brought since
	RefreshHub();
	if (!Session().Noted(UHataSession::ENote::HubTalkDue))
	{
		Open();
		return;
	}
	// The first talk after a run begins by itself.
	Session().SetNote(UHataSession::ENote::HubTalkDue, false);
	PlayScene(Session().Script(), "hub", [this, Open] { HubTalkEnds(Open); });
}

// What somebody at the ferry would say now.
std::vector<const hata::LineDef*> UHataFlow::OfferOf(const FString& Who) const
{
	const std::vector<hata::LineDef>* Talk = Talks.Find(Who);
	const hata::Profile& Profile = Session().Profile();
	return Talk ? hata::SelectScene(*Talk, Profile, Profile.lastRun, "hub") : std::vector<const hata::LineDef*>();
}

// Somebody can cross the river when the talk is over, like the child whose name has just been read out. She goes while the picture is black.
void UHataFlow::HubTalkEnds(TFunction<void()> Then)
{
	Save();
	const FString Who = Leaving;
	Leaving.Reset();
	const int32 Leaves = Who.IsEmpty() ? INDEX_NONE : People.IndexOfByPredicate([&Who](const AHataFighter* Person) { return Person && Person->DisplayName.ToString() == Who; });
	if (Leaves == INDEX_NONE)
	{
		RefreshHub();
		Then();
		return;
	}
	Say(TEXT("crosses"), Who);
	Fight->Hold(true);
	ClearSpots();
	bDark = true;
	Screens().Fade(true, 0.7f, Answered([this, Then = MoveTemp(Then), Gone = TWeakObjectPtr<AHataFighter>(People[Leaves])]
	{
		People.Remove(Gone.Get());
		if (Gone.IsValid()) { Gone->Destroy(); }
		Fight->LookAtGround();                                    // nobody stands there any more
		RefreshHub();
		After(1.1f, [this, Then]
		{
			Fight->Hold(false);
			Then();
			Reveal(1.2f, [] {});
		});
	}));
}

// Somebody who talks and does not fight.
void UHataFlow::PlacePerson(FVector Feet, double Yaw, const FString& Who, const TCHAR* BodyId)
{
	FHitResult Ground;
	UWorld* Map = Fight->GetWorld();
	if (Map->LineTraceSingleByChannel(Ground, Feet + FVector(0.0, 0.0, 120.0), Feet - FVector(0.0, 0.0, 300.0), ECC_Pawn))
	{
		Feet.Z = Ground.ImpactPoint.Z;
	}
	TWeakObjectPtr<AHataFighter> Ready;
	Visitors.RemoveAndCopyValue(Who, Ready);
	AHataFighter* Person = Ready.IsValid() ? Ready.Get() : MakePerson(Feet, Yaw, Who, BodyId);
	Person->Place(Feet, Yaw, FVector::ZeroVector);
	Person->SetActorHiddenInGame(false);
	Person->StandInTheWay();
	People.Add(Person);
	Fight->LookAtGround();
}

AHataFighter* UHataFlow::MakePerson(const FVector& Middle, double Yaw, const FString& Who, const TCHAR* BodyId)
{
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AHataFighter* Person = Fight->GetWorld()->SpawnActor<AHataFighter>(Middle + FVector(0.0, 0.0, AHataFighter::HalfHeight), FRotator(0.0, Yaw, 0.0), Always);
	const FHataBody* Known = HataBodies::Find(Who);
	const FString Id = TEXT("npc_") + (BodyId ? FString(BodyId) : Known ? Known->Id : Who);
	Person->Appear(Now == EStage::Room || Now == EStage::Ending ? HataBodies::LookIn(Id, HataUnits::ToText(Now == EStage::Room ? Session().Profile().run.roomId : Ends.Room)) : Id, FText::FromString(Who), 0.3f, hata::Rank::Peasant);
	return Person;
}

// Whoever answers his orders sits at the ferry in between: the one who has something new to say, or else another one after every run. Body: his row in Content/Data/bodies.
FString UHataFlow::ManOnTheStep(FString& Body) const
{
	const hata::Profile& Profile = Session().Profile();
	std::vector<std::string> Men;
	for (const hata::ChapterDef& Chapter : Session().Content().chapters)
	{
		if (Chapter.orders.start <= 0 || !hata::ChapterOpen(Session().Content(), Profile, Chapter.id)) { continue; }
		Men.insert(Men.end(), Chapter.orders.men.begin(), Chapter.orders.men.end());
		if (Profile.HasFlag(Chapter.orders.moreFlag)) { Men.insert(Men.end(), Chapter.orders.more.begin(), Chapter.orders.more.end()); }
	}
	FString Best;
	int32 Worth = 0;
	for (size_t i = 0; i < Men.size(); ++i)
	{
		const std::string& Id = Men[(i + static_cast<size_t>(FMath::Max(0, Profile.runs))) % Men.size()];
		const FString Who = Session().NameOf(Id);
		const std::vector<const hata::LineDef*> Offer = OfferOf(Who);
		const bool bHere = People.ContainsByPredicate([&Who](const AHataFighter* Person) { return Person && Person->DisplayName.ToString() == Who; });
		const bool bElsewhere = Markers.ContainsByPredicate([&Who](const AHataMarker* Marker) { return Marker && Marker->Kind == EHataMarker::Npc && Marker->IdText() == Who; });
		const int32 Has = bElsewhere ? 0 : bHere ? 3 : Offer.empty() ? 0 : Offer.front()->repeatable ? 1 : 2;
		if (Has > Worth)
		{
			Worth = Has;
			Best = Who;
			Body = HataUnits::ToText(Id);
		}
	}
	return Best;
}

void UHataFlow::RefreshHub()
{
	ClearSpots();
	PutThings(TEXT("hub"));
	for (const AHataMarker* Marker : Markers)
	{
		if (!Marker || Marker->Kind != EHataMarker::Npc)
		{
			continue;
		}
		FString Who = PersonOf(Marker->IdText()), Body;
		if (Who == SharedStep && OfferOf(Who).empty()) { Who = ManOnTheStep(Body); }        // one place for all of them, and one of them at a time
		if (Who.IsEmpty() || hata::IsGone(Session().Stories(), Session().Profile(), HataUnits::ToStd(Who)))
		{
			continue;                                              // he has crossed the river
		}
		const std::vector<const hata::LineDef*> Offer = OfferOf(Who);
		// Nobody waits at the ferry before the story has brought him there.
		if (Offer.empty())
		{
			continue;                                              // whoever has run out of words stays until the next visit
		}
		if (!People.ContainsByPredicate([&](const AHataFighter* Person) { return Person && Person->DisplayName.ToString() == Who; }))
		{
			PlacePerson(Marker->GetActorLocation(), Marker->GetActorRotation().Yaw, Who, Body.IsEmpty() ? nullptr : *Body);
			if (!Body.IsEmpty())
			{
				People.Last()->PutDown();
				Poses.Add(People.Last(), SitsOnTheStep);
			}
		}
		const bool bNew = !Offer.front()->repeatable;
		AddSpot(EHataMarker::Npc, Who, (bNew ? TEXT("有话要说：") : TEXT("搭话：")) + Who, Marker->GetActorLocation(), Marker->Radius, [this, Who]
		{
			PlayScene(Talks[Who], "hub", [this] { HubTalkEnds([] {}); });
		}, bNew);
	}
	if (const AHataMarker* Door = MarkerOf(EHataMarker::Door))
	{
		// With one chapter to go to, the door leads there. With more, it says where the story goes on, and then he is asked.
		const std::vector<std::string> Open = OpenChapters();
		const std::string Onward = hata::ChapterInProgress(Session().Content(), Session().Profile());
		const FString Prompt = Open.size() > 1 && Onward.empty() ? FString(TEXT("挑一段来讲")) : SetOutWords(Onward.empty() && !Open.empty() ? Open.front() : Onward);
		AddSpot(EHataMarker::Door, FString(), Prompt, Door->GetActorLocation(), Door->Radius, [this] { AskChapter(); });
	}
}

// The chapter he is working on first, then the others in their order.
std::vector<std::string> UHataFlow::OpenChapters() const
{
	const hata::RunContent& Content = Session().Content();
	const hata::Profile& Profile = Session().Profile();
	std::vector<std::string> Open;
	for (const hata::ChapterDef& Chapter : Content.chapters)
	{
		if (hata::ChapterOpen(Content, Profile, Chapter.id)) { Open.push_back(Chapter.id); }
	}
	const auto Onward = std::find(Open.begin(), Open.end(), hata::ChapterInProgress(Content, Profile));
	if (Onward != Open.end()) { std::rotate(Open.begin(), Onward, Onward + 1); }
	return Open;
}

FString UHataFlow::SetOutWords(const std::string& ChapterId) const
{
	const hata::ChapterStory* Story = Session().StoryOf(ChapterId);
	return Story ? HataUnits::ToText(Session().Cleared(ChapterId) ? Story->setOutAgain : Story->setOut) : FString(TEXT("上路"));
}

void UHataFlow::AskChapter()
{
	const std::vector<std::string> Open = OpenChapters();
	if (Open.size() < 2)
	{
		SetOut(Open.empty() ? std::string() : Open.front());
		return;
	}
	Doors.Reset();
	for (const std::string& Id : Open)
	{
		Doors.Add(UHataScreens::ChapterOf(Session(), Id));
	}
	Ask = EAsk::Chapters;
	Screens().ShowChapters(Doors, [this, Open, Asked = World](int32 Picked)
	{
		if (Asked != World)
		{
			return;
		}
		Ask = EAsk::None;
		if (Picked >= 0 && Picked < static_cast<int32>(Open.size()))
		{
			Say(TEXT("chapter"), HataUnits::ToText(Open[Picked]));
			SetOut(Open[Picked]);
		}
	});
}

// ---- Rooms ------------------------------------------------------------------------------------------------------------------------

namespace
{
	TArray<FHataDoor> Describe(const UHataSession& Session, const std::vector<hata::RoomChoice>& Choices)
	{
		TArray<FHataDoor> Out;
		for (const hata::RoomChoice& Choice : Choices)
		{
			Out.Add(UHataScreens::DoorOf(Session, Choice));
		}
		return Out;
	}

	FHataCard CardOf(const hata::BoonDef& Boon, int32 Price, int32 Coins)
	{
		return {HataUnits::ToText(Boon.id), HataUnits::ToText(Boon.name), HataUnits::ToText(Boon.description), HataUnits::ToText(Boon.school), Boon.rarity, Price, Coins >= Price};
	}
}

void UHataFlow::SetOut(std::string ChapterId)
{
	UHataSession& S = Session();
	ChapterId = ChapterId.empty() ? S.Content().chapters.front().id : ChapterId;
	const hata::ChapterDef* Chapter = S.FindChapter(ChapterId);
	const std::string FirstRoom = Chapter ? Chapter->firstRoom : std::string();
	if (S.Profile().run.active && !S.CurrentRoom())
	{
		S.Edit().run = hata::RunState();                           // it had not gone through a door yet: it begins again
	}
	// The first rooms are shown before the run begins, so that the player can still change his mind. He finds the same ones when
	// he comes back, also after a look at another chapter.
	uint64& Seed = Seeds[ChapterId];
	if (!Seed)
	{
		Seed = S.Profile().runs == 0 && !FirstRoom.empty() ? hata::SeedWithFirstRoom(S.Content(), S.Profile(), ChapterId, FirstRoom, NewSeed()) : NewSeed();
	}
	hata::Profile Preview = S.Profile();
	hata::RunDirector Ahead(S.Content(), Preview);
	S.MakeReady(Ahead, ChapterId);
	if (const hata::Result Begun = Ahead.Begin(ChapterId, Seed); !Begun.ok)
	{
		UE_LOG(LogHata, Error, TEXT("Cannot begin a run: %s"), *HataUnits::ToText(Begun.error));
		if (Now == EStage::Title) { AskTitle(); }
		return;
	}
	// From the second chapter on he takes something along. Whatever he picks, the run does not begin before he has gone through a door.
	Cards.Reset();
	for (const hata::BoonDef& Boon : Ahead.StartOffers()) { Cards.Add(CardOf(Boon, 0, 0)); }
	if (Cards.IsEmpty())
	{
		AskFirstDoor(ChapterId, {});
		return;
	}
	Ask = EAsk::Start;
	Screens().ShowStart(Cards, true, [this, ChapterId, Asked = World](int32 Picked)
	{
		if (Asked != World)
		{
			return;
		}
		Ask = EAsk::None;
		if (Cards.IsValidIndex(Picked))
		{
			AskFirstDoor(ChapterId, HataUnits::ToStd(Cards[Picked].Id));
		}
	});
}

void UHataFlow::AskFirstDoor(const std::string& ChapterId, const std::string& Gift)
{
	UHataSession& S = Session();
	const uint64 Seed = Seeds[ChapterId];
	const hata::ChapterDef* Chapter = S.FindChapter(ChapterId);
	const std::string FirstRoom = Chapter ? Chapter->firstRoom : std::string();
	hata::Profile Preview = S.Profile();
	hata::RunDirector Ahead(S.Content(), Preview);
	S.MakeReady(Ahead, ChapterId);
	Ahead.Begin(ChapterId, Seed);
	if (!Gift.empty()) { Ahead.TakeStart(Gift); }
	const std::vector<hata::RoomChoice> Choices = Ahead.Doors();
	const auto Go = [this, ChapterId, Gift, Chosen = Seed, Choices](int32 Picked)
	{
		UHataSession& Current = Session();
		hata::RunDirector& Rules = Current.Director();
		Current.MakeReady(Rules, ChapterId);
		Rules.Begin(ChapterId, Chosen);
		if (!Gift.empty())
		{
			const hata::Result Taken = Rules.TakeStart(Gift);
			Say(TEXT("start"), HataUnits::ToText(Taken.ok ? Gift : Taken.error));
		}
		Seeds.erase(ChapterId);
		Current.ForgetRoom();
		Current.SetNote(UHataSession::ENote::IntroDue, true);
		Say(TEXT("run"), FString::Printf(TEXT("%d, seed %llu"), Current.Profile().runs, Chosen));
		EnterRoom(Choices[static_cast<size_t>(Picked)].roomId);
	};
	Doors = Describe(S, Choices);
	if (S.Profile().runs == 0)
	{
		// Nobody can choose yet between rooms he knows nothing about, and the first fight has to be one in which a beginner can learn.
		const auto First = std::find_if(Choices.begin(), Choices.end(), [&FirstRoom](const hata::RoomChoice& Choice) { return Choice.roomId == FirstRoom; });
		Go(First == Choices.end() ? 0 : static_cast<int32>(First - Choices.begin()));
		return;
	}
	Ask = EAsk::Doors;
	Screens().ShowDoors(Doors, [this, Go, Asked = World](int32 Picked)
	{
		if (Asked != World)
		{
			return;
		}
		Ask = EAsk::None;
		if (Doors.IsValidIndex(Picked))
		{
			Go(Picked);
		}
	});
}

// The save is written when the room has been set up, not here: a game that stops on the way continues in the room before.
void UHataFlow::EnterRoom(const std::string& RoomId)
{
	UHataSession& S = Session();
	S.EndRoomLog("door");
	if (const hata::Result Entered = S.Director().Enter(RoomId); !Entered.ok)
	{
		UE_LOG(LogHata, Error, TEXT("Cannot enter: %s"), *HataUnits::ToText(Entered.error));
		return;
	}
	S.Log().Enter(S.Profile(), false);
	S.ForgetRoom();
	Travel(TellsNight() ? EPlace::Night : EPlace::Room);
}

bool UHataFlow::TellsNight() const
{
	const UHataSession& S = Session();
	if (!S.Noted(UHataSession::ENote::IntroDue) || !AHataNight::Possible())
	{
		return false;
	}
	const std::vector<const hata::LineDef*> Opening = hata::SelectScene(S.Script(), S.Profile(), S.Profile().lastRun, "intro");
	return !Opening.empty() && Opening.front()->id == HataOpening::FirstLine;
}

// What happens before the player can do anything is seen in the house. The save already stands in the first room: a game that is
// closed here goes on there, and tells the whole opening over black.
void UHataFlow::StartNight()
{
	Now = EStage::Night;
	SpawnArena({}, TEXT("hub"));
	Player->SetActorHiddenInGame(true);
	Save();
	Session().Log().Add(hata::RoomTime::Load, FPlatformTime::Seconds() - LeftAt);
	Screens().ShowHud(nullptr);
	Say(TEXT("night"));
	HataOpening::Hush(*Player->GetWorld(), HataOpening::FirstLine, nullptr);
	bHushed = true;
	Night = Player->GetWorld()->SpawnActor<AHataNight>();
	Night->Begin();
	PlayScene(Session().Script(), "intro", [this]
	{
		bNightTold = true;
		Travel(EPlace::Room);
	}, true, {nullptr, HataOpening::Outside});
}

void UHataFlow::SkipToBoss()
{
	UHataSession& S = Session();
	const hata::ChapterDef* Chapter = S.FindChapter(S.Profile().run.chapterId);
	S.Edit().run.depth = Chapter ? Chapter->roomsBeforeBoss : 0;
	S.Edit().run.rewardTaken = true;
	for (const hata::RoomChoice& Choice : S.Director().Doors())
	{
		if (Choice.kind == hata::RoomKind::Boss)
		{
			EnterRoom(Choice.roomId);
			return;
		}
	}
	UE_LOG(LogHata, Error, TEXT("No door leads to the boss"));
}

void UHataFlow::SpawnArena(const FHataFight& Setup, const FString& Room)
{
	UWorld* Map = Player->GetWorld();
	AHataArena* Arena = Map->SpawnActor<AHataArena>();
	Fight = Arena;
	Player->SetPeaceful(Now != EStage::Room);
	Arena->Begin(Session(), *Player, Setup);
	Arena->OnQuiet.AddUObject(this, &UHataFlow::RoomQuiet);
	Arena->OnPlayerDied.AddUObject(this, &UHataFlow::PlayerDied);
	Arena->OnGoal.AddUObject(this, &UHataFlow::GoalSays);
	Arena->OnBossPhase.AddUObject(this, &UHataFlow::PhasePassed);
	Arena->OnWave.AddWeakLambda(this, [this](bool bHorn)
	{
		Say(TEXT("wave"), bHorn ? TEXT("called by a horn") : TEXT(""));
		UHataFeedback* Feedback = bHorn ? Player->GetWorld()->GetSubsystem<UHataFeedback>() : nullptr;
		if (Feedback) { Feedback->Ui(TEXT("horn")); }
	});
	bSpearCaught = false;
	Arena->OnMechanic.AddWeakLambda(this, [this](AHataFighter*, const FString& State) { bSpearCaught |= State == TEXT("spear_stuck"); });
	Arena->OnMechanic.AddUObject(this, &UHataFlow::HearBoss);
	Player->OnOrder.RemoveAll(this);
	Player->OnOrder.AddUObject(this, &UHataFlow::OrderBarred);
	bAnswerDue = bKeysRead = false;
	HeardOrder = 0;
	if (UHataFeedback* Feedback = Map->GetSubsystem<UHataFeedback>())
	{
		Feedback->Attach(Arena, Room);
	}
}

void UHataFlow::StartRoom()
{
	using ENote = UHataSession::ENote;
	Now = EStage::Room;
	UHataSession& S = Session();
	const hata::RoomDef* Room = S.CurrentRoom();
	if (!Room)
	{
		UE_LOG(LogHata, Error, TEXT("The save names a room that does not exist"));
		Travel(EPlace::Hub);
		return;
	}
	const bool bReturning = S.Noted(ENote::Entered), bWon = S.Noted(ENote::Won) || S.Profile().run.rewardTaken || S.Profile().run.won;
	FHataFight Setup;
	Setup.bReturning = bReturning;
	if (!bWon)
	{
		Setup.Plan = S.Director().Plan();
		Setup.Goal = Room->encounter;
		Setup.Group = S.Director().Spawns();
		Setup.bInSight = Room->alone > 0;
		// Who has never got past a first room meets its men one by one, the others wait in sight: the first human player had three on him at once
		// and was dead after 23 seconds without one dodge. The rules know nothing of it, and nobody else sees it.
		if (HataUi::FHataLessons::Wanted() && S.Profile().rank == hata::Rank::Peasant && S.Profile().run.depth == 1 && !S.Profile().HasFlag("flag_lesson_door") && Setup.Plan.waves.empty())
		{
			while (Setup.Plan.enemies.size() > 1)
			{
				Setup.Plan.waves.insert(Setup.Plan.waves.begin(), hata::WaveDef{{Setup.Plan.enemies.back()}, 0, 0});
				Setup.Plan.enemies.pop_back();
			}
			Setup.bInSight = true;
		}
	}
	const FString Id = HataUnits::ToText(Room->id);
	if (!S.Log().Open())
	{
		S.Edit().run.group = S.Director().Group();                 // the save file does not have it
		S.Log().Enter(S.Profile(), true);
	}
	S.Log().Add(hata::RoomTime::Load, FPlatformTime::Seconds() - LeftAt);
	SpawnArena(Setup, Id);
	PrepareHousehold();
	for (const AHataMarker* Marker : Markers)
	{
		if (!Marker || Marker->Kind != EHataMarker::Npc || HasLeft(Marker->IdText()) || RanBefore(Marker->IdText()))
		{
			continue;
		}
		if (TooLateFor(Marker->IdText()))
		{
			SnuffLamp(Marker->GetActorLocation());                 // he has gone to bed, or does not want to be seen
			continue;
		}
		if (StillInside(Marker->IdText())) { continue; }
		PlacePerson(Marker->GetActorLocation(), Marker->GetActorRotation().Yaw, Marker->IdText());
	}
	if (Room->kind == hata::RoomKind::Boss && !bWon)
	{
		PrepareVisitors();
		ShowDawn(1 + (Fight->BossMemory() ? Fight->BossMemory()->bossPhase : 0), 0.0f);
	}
	if (!bWon) { PutTheRoster(); }
	for (const hata::LineDef& Line : S.Script())
	{
		const bool bPutOut = bReturning && bWon && std::any_of(S.Stories().begin(), S.Stories().end(), [&Line](const hata::ChapterStory& Story) { return Story.darkLine == Line.id; }) && Lists(S.Profile().seenLines, Line.id);
		if (const AHataFighter* Person = bPutOut ? SpeakerHere({&Line}) : nullptr)
		{
			SnuffLamp(Person->Feet());                             // the game was closed after that talk, in this very room
			bTold = true;
		}
	}
	bTold |= bWon && S.Noted(ENote::Told);                         // nor is there anything more to say when he comes back to it
	PrepareFerry(bWon);
	PrepareTent();
	PrepareRobe();
	LeansHisBanner(false);
	const TArray<FString> Later = bTold ? TArray<FString>() : ComeLater();
	for (AHataFighter* Person : People)
	{
		if (Person && Later.Contains(PersonOf(Person->DisplayName.ToString())))
		{
			Person->SetActorHiddenInGame(true);                    // made now, while the picture is black
			Person->SetActorEnableCollision(false);
			Fight->LookAtGround();
		}
	}
	S.SetNote(ENote::Entered, true);
	S.SetNote(ENote::WardHeld, Fight->Boons()->Warded());
	Save();
	Screens().ShowHud(Fight.Get());
	Say(TEXT("room"), FString::Printf(TEXT("%s depth %d enemies %d health %.0f coins %d%s"), *Id, S.Profile().run.depth, Fight->LivingEnemies(), S.Profile().run.health, S.Profile().run.coins,
		*FString::Printf(TEXT("%s%s"), bReturning ? TEXT(" returning") : TEXT(""), MapOf(Id).IsEmpty() ? NoMap : TEXT(""))));
	for (const FString& Thing : Fight->Lacks())
	{
		UE_LOG(LogHata, Error, TEXT("%s has not got %s"), *Id, *Thing);
		Say(TEXT("lacks"), Id + TEXT(": ") + Thing);
	}

	if (Fight->Goal() || Fight->StillToCome() > 0 || Fight->Veteran() != hata::kNoFighter || !S.Profile().run.risk.empty())
	{
		Say(TEXT("fight"), FString::Printf(TEXT("goal %d later %d veteran %d risk %s"), Fight->Goal() ? static_cast<int32>(Fight->Goal()->kind) : 0, Fight->StillToCome(), Fight->Veteran(), *HataUnits::ToText(S.Profile().run.risk)));
	}
	const bool bBoss = Room->kind == hata::RoomKind::Boss;
	// The enemies do not move before the player can see them.
	const auto Fighting = [this]
	{
		if (Fight->IsCalm()) { Fight->Calm(false); }
		Reveal(0.6f, [this] { BeginFight(); });
	};
	const auto Meeting = [this, bBoss, Fighting]
	{
		if (!bBoss)
		{
			MeetBefore(Fighting);
			return;
		}
		Fight->Calm(true, true);                                  // whoever has sheaths draws only when everything has been said
		SetTheMeeting();
		Reveal(0.6f, [] {});
		PlayScene(Session().Script(), "boss_intro", Fighting);
	};
	if (S.Noted(ENote::IntroDue))
	{
		const std::vector<const hata::LineDef*> Opening = hata::SelectScene(S.Script(), S.Profile(), S.Profile().lastRun, "intro");
		const FHataPart Rest = {bNightTold ? HataOpening::Outside : nullptr, nullptr};
		const std::string Reveals = StoryNow() ? StoryNow()->revealLine : std::string();
		const bool bOverBlack = !Opening.empty() && (Opening.front()->id == HataOpening::FirstLine
			|| std::any_of(Opening.begin(), Opening.end(), [&Reveals](const hata::LineDef* Line) { return Line->id == Reveals; }));
		bHushed = !bNightTold && bOverBlack;
		if (bHushed)
		{
			HataOpening::Hush(*Player->GetWorld(), Opening.front()->id, nullptr);
		}
		else if (!bNightTold)
		{
			Reveal(0.6f, [] {});
		}
		bNightTold = false;
		const auto Opens = [this, Meeting, Rest]
		{
			PlayScene(Session().Script(), "intro", [this, Meeting]
			{
				bLooksUp = false;
				if (bHushed) { HearOpening(std::string()); }
				Session().SetNote(ENote::IntroDue, false);
				Save();
				Meeting();
			}, true, Rest);
		};
		if (bHushed && LooksUpFirst(Opening.front()->id)) { Reveal(1.3f, Opens); } else { Opens(); }
	}
	else
	{
		Meeting();
	}
}

void UHataFlow::RoomQuiet()
{
	if (Now != EStage::Room || bOver)
	{
		return;
	}
	const hata::RoomDef* Room = Session().CurrentRoom();
	if (Room && Room->kind == hata::RoomKind::Boss)
	{
		BossFell();
		return;
	}
	const bool bFought = Fight->AllBodies().Num() > 1;
	hata::RunDirector& Rules = Session().Director();
	Rules.KeepOrders(*Fight->World());                               // before FightWon: a room that was won without an order gives one back to whoever has the boon for it
	if (Fight->Goal())
	{
		Rules.EncounterDone(Fight->GoalWell());
	}
	Fight->Heal(Rules.FightWon(bFought));
	Session().SetNote(UHataSession::ENote::Won, true);
	if (bLeftFirst)
	{
		LeftWords = hata::SelectScene(Session().Script(), Session().Profile(), Session().Profile().lastRun, "encounter_left");
		hata::MarkSeen(LeftWords, Session().Edit());             // what is told from here on hangs on it, also when the game is closed in the next second
		Rules.SyncClues();
	}
	Save();
	Say(TEXT("quiet"), FString::Printf(TEXT("health %.0f"), Session().Profile().run.health));
	if (bLeftFirst)
	{
		LeavesThem();
		return;
	}
	if (bFought)
	{
		Fight->SlowDown(0.35f, 0.5f);
	}
	After(bFought ? 1.4f : 0.7f, [this] { AfterFight(); });
}

void UHataFlow::AfterFight()
{
	if (Now != EStage::Room || bOver)                                // he has given up in the meantime
	{
		return;
	}
	// The player has opened the pause menu in the meantime, or somebody has not finished yet.
	if (Ask != EAsk::None || Screens().Blocking() || !Asides.IsEmpty() || AsideFor > 0.0f)
	{
		After(0.2f, [this] { AfterFight(); });
		return;
	}
	if (AtFerry() && Fight->Goal() && !bFound && !bLeftFirst && !Session().Cleared(Session().Profile().run.chapterId))
	{
		bFound = true;
		FindsThem();
		return;
	}
	// A person in the room speaks when he is spoken to. Everything else is said at once, and so is whatever a beat of the story is about:
	// nobody can walk past that.
	const hata::RoomDef* Room = Session().CurrentRoom();
	const auto Open = [this]
	{
		bTalkDue = TalkWaiting() != nullptr && !bTold;
		Session().SetNote(UHataSession::ENote::Told, !bTalkDue);
		Save();
		OpenRoom();
	};
	const bool bBeat = Room && Room->beat;
	if (bTold || (TalkWaiting() && !bBeat))
	{
		Open();
		return;
	}
	// Whoever leaves the game in the middle of a beat hears it again. Whoever has heard it to the end has heard what there is to hear: with the flags that it
	// sets the same people would have something for somebody who comes a second time, and would say it in the next breath, or when the game is opened again.
	const bool bHears = bBeat && !hata::SelectScene(Session().Script(), Session().Profile(), Session().Profile().lastRun, "room").empty();
	if (bHears) { LeansHisBanner(true); }
	PlayScene(Session().Script(), "room", [this, Open, bHears] { bTold |= bHears; Open(); }, bBeat);
}

void UHataFlow::OpenRoom()
{
	ClearSpots();
	UHataSession& S = Session();
	const hata::RoomDef* Room = S.CurrentRoom();
	if (!Room || bOver)
	{
		return;
	}
	const FVector Middle = Player->Feet();
	if (!S.Director().Offers().empty())
	{
		const AHataMarker* Seller = Room->kind == hata::RoomKind::Shop ? MarkerOf(EHataMarker::Npc) : nullptr;
		const AHataMarker* Reward = Seller ? Seller : MarkerOf(EHataMarker::Reward);
		AddSpot(EHataMarker::Reward, FString(), Room->kind == hata::RoomKind::Shop ? TEXT("看看他的货") : TEXT("取得恩赐"), Reward ? Reward->GetActorLocation() : Middle, Reward ? Reward->Radius : 200.0,
			[this, Seller] { if (Seller) { HearOut([this] { AskReward(); }); } else { AskReward(); } });
	}
	if (const AHataFighter* Person = bTalkDue ? TalkWaiting() : nullptr)
	{
		const FString Who = Person->DisplayName.ToString();
		const TObjectPtr<AHataMarker>* Place = Markers.FindByPredicate([&Who](const AHataMarker* Marker) { return Marker && Marker->Kind == EHataMarker::Npc && Marker->IdText() == Who; });
		const double Within = TurnsHimself(Who) && Place ? FMath::Max(200.0, static_cast<double>((*Place)->Radius)) : 200.0;        // he does not get up, and there can be a window between them
		AddSpot(EHataMarker::Npc, Who, TEXT("有话要说：") + Who, Person->GetActorLocation(), Within, [this] { HearOut([] {}); });
	}
	for (const AHataMarker* Marker : Markers)
	{
		if (Marker && Marker->Kind == EHataMarker::Clue)
		{
			const FString Clue = Marker->IdText();
			const std::string Id = HataUnits::ToStd(Clue);
			if (std::find(Room->clueFlags.begin(), Room->clueFlags.end(), Id) != Room->clueFlags.end() && !S.Profile().HasFlag(Id))
			{
				FString Word = TEXT("查看");
				for (const hata::ChapterStory& Story : S.Stories())
				{
					for (const hata::ClueWords& Words : Story.clues) { Word = Words.clue == Id && !Words.look.empty() ? HataUnits::ToText(Words.look) : Word; }
				}
				AddSpot(EHataMarker::Clue, Clue, Word, Marker->GetActorLocation(), Marker->Radius, [this, Clue] { PickClue(Clue); });
			}
		}
	}
	bool bAnyDoor = false;
	for (const AHataMarker* Marker : Markers)
	{
		if (Marker && Marker->Kind == EHataMarker::Door)
		{
			bAnyDoor = true;
			AddSpot(EHataMarker::Door, FString(), TEXT("选一条路"), Marker->GetActorLocation(), Marker->Radius, [this] { HearOut([this] { AskDoors(); }); });
		}
	}
	if (!bAnyDoor)
	{
		AddSpot(EHataMarker::Door, FString(), TEXT("选一条路"), Middle, 300.0, [this] { HearOut([this] { AskDoors(); }); });
	}
	Say(TEXT("open"), FString::Printf(TEXT("%d spots"), Usable.Num()));
}

void UHataFlow::PickClue(const FString& Clue)
{
	const hata::Result Found = Session().Director().FindClue(HataUnits::ToStd(Clue));
	Say(TEXT("clue"), Found.ok ? Clue : HataUnits::ToText(Found.error));
	Save();
	for (const AHataMarker* Marker : Markers)
	{
		if (Marker && Marker->Kind == EHataMarker::Clue && Marker->IdText() == Clue) { TalkThing = Marker->GetActorLocation() + FVector(0.0, 0.0, 60.0); }
	}
	PlayScene(Session().Script(), "room", [this] { Save(); OpenRoom(); });
}

void UHataFlow::AskReward()
{
	UHataSession& S = Session();
	Cards.Reset();
	for (const hata::BoonDef& Boon : S.Director().Offers())
	{
		Cards.Add(CardOf(Boon, S.Director().Price(Boon), S.Profile().run.coins));
	}
	Ask = EAsk::Cards;
	Screens().ShowCards(Cards, S.Profile().run.coins, true, [this, Asked = World](int32 Picked)
	{
		if (Asked != World)
		{
			return;
		}
		Ask = EAsk::None;
		if (Cards.IsValidIndex(Picked))
		{
			const hata::Result Taken = Session().Director().Take(HataUnits::ToStd(Cards[Picked].Id));
			Say(TEXT("boon"), Taken.ok ? Cards[Picked].Id + TEXT(" ") + Cards[Picked].Title : HataUnits::ToText(Taken.error));
			if (Taken.ok)
			{
				Fight->RefreshPlayer();
				Save();
				OpenRoom();
				if (!Session().Director().Offers().empty())
				{
					AskReward();                                   // he has earned a second choice in this room
				}
			}
		}
	});
}

void UHataFlow::AskDoors()
{
	const std::vector<hata::RoomChoice> Choices = Session().Director().Doors();
	Doors = Describe(Session(), Choices);
	Ask = EAsk::Doors;
	Screens().ShowDoors(Doors, [this, Asked = World](int32 Picked)
	{
		if (Asked != World)
		{
			return;
		}
		Ask = EAsk::None;
		if (Doors.IsValidIndex(Picked))
		{
			Say(TEXT("door"), Doors[Picked].RoomId);
			EnterRoom(HataUnits::ToStd(Doors[Picked].RoomId));
		}
	});
}

// ---- Endings of a run ---------------------------------------------------------------------------------------------------------------

void UHataFlow::PlayerDied(std::string_view Killer)
{
	if (Now != EStage::Room || bOver)
	{
		return;
	}
	bOver = true;
	Thaw();
	Asides.Reset();
	ClearSpots();
	UHataSession& S = Session();
	// Written at once: closing the window does not undo a death.
	Fight->Retire();
	const hata::RunSummary Summary = S.Director().Die(Killer);
	S.EndRoomLog("death", Killer);
	S.ForgetRoom();
	S.SetNote(UHataSession::ENote::IntroDue, false);
	S.SetNote(UHataSession::ENote::HubTalkDue, true);
	Save();
	const FString Name = S.NameOf(Killer);
	Say(TEXT("death"), FString::Printf(TEXT("depth %d by %s"), Summary.depth, *HataUnits::ToText(std::string(Killer))));
	Fight->SlowDown(0.3f, 1.6f);
	After(1.9f, [this, Summary, Name]
	{
		Fight->Hold(true);
		Screens().ShowHud(nullptr);
		Ask = EAsk::Death;
		Screens().ShowDeath(Summary, Name, Answered([this] { Ask = EAsk::None; Travel(EPlace::Hub); }));
	});
}

void UHataFlow::BossFell()
{
	bOver = true;
	Thaw();
	Asides.Reset();
	ClearSpots();
	UHataSession& S = Session();
	const hata::Rank Before = S.Profile().rank;
	Fight->Retire();
	const hata::RunSummary Summary = S.Director().DefeatBoss(bSpearCaught);
	S.Log().Settle("boss");                                      // the talk over him still belongs to this room
	S.ForgetRoom();
	const bool bEnds = hata::EndingOpen(S.Profile());            // the last boss of all, for the first time: nobody waits at the ferry, and no new rank
	S.SetNote(UHataSession::ENote::HubTalkDue, !bEnds);
	S.SetNote(UHataSession::ENote::VictoryDue, true);
	S.SetNote(UHataSession::ENote::PromotionDue, S.Profile().rank > Before);
	Save();
	Say(TEXT("boss down"), FString::Printf(TEXT("%s, %d s in this run"), *HataUnits::ToText(Summary.chapterId), Summary.activeTicks / hata::kTicksPerSecond));
	Fight->SlowDown(0.25f, 1.6f);
	for (const hata::FighterId Body : Fight->BossBodies()) { Fight->LastWords(Body, true); }
	StepsBack = 1.6f;
	After(CallsTheHurt() ? 4.2f : 2.8f, [this, bEnds]
	{
		Fight->Hold(true);
		Screens().ShowHud(nullptr);
		if (bEnds)
		{
			Session().EndRoomLog("boss");
			Travel(EPlace::Ending);                              // the same room once more, in the morning: whoever closes the game now finds it so as well
			return;
		}
		TellAtHerSide([this]
		{
			Session().EndRoomLog("boss");
			Travel(EPlace::Hub);
		});
	});
}

// The talk over the beaten man and the new rank come once in the whole game. The save keeps both as still to be told until the
// player has left them behind.
void UHataFlow::TellVictory(TFunction<void()> Then)
{
	using ENote = UHataSession::ENote;
	UHataSession& S = Session();
	if (S.Noted(ENote::VictoryDue))
	{
		PlayScene(S.Script(), "boss_defeat", [this, Then = MoveTemp(Then)]
		{
			Session().SetNote(ENote::VictoryDue, false);
			Save();
			TellVictory(Then);
		}, true);
		return;
	}
	if (!S.Noted(ENote::PromotionDue))
	{
		Then();
		return;
	}
	const hata::Rank New = S.Profile().rank;
	const hata::ChapterDef* Chapter = S.FindChapter(S.Profile().lastRun.chapterId);
	const hata::Rank Old = Chapter ? Chapter->startRank : New;
	const std::vector<std::string>& Decisions = S.Content().doorText.rankDecisions;
	FString Decision = static_cast<size_t>(New) < Decisions.size() ? HataUnits::ToText(Decisions[static_cast<size_t>(New)]) : FString();
	Decision.ReplaceInline(TEXT("{brace}"), *AHataCharacter::KeyLabel(EHataAct::Brace, UsingGamepad()));
	Decision.ReplaceInline(TEXT("{guard}"), *AHataCharacter::KeyLabel(EHataAct::Guard, UsingGamepad()));
	Decision.ReplaceInline(TEXT("{plant}"), *AHataCharacter::KeyLabel(EHataAct::Plant, UsingGamepad()));
	Say(TEXT("promotion"), RankName(Old) + TEXT(" -> ") + RankName(New));
	Ask = EAsk::Promotion;
	Screens().ShowPromotion(RankName(Old), RankName(New), Decision, Answered([this, Then = MoveTemp(Then)]
	{
		Ask = EAsk::None;
		Session().SetNote(ENote::PromotionDue, false);
		Save();
		Then();
	}));
}

FString UHataFlow::RankName(hata::Rank Rank) const
{
	const std::vector<std::string>& Names = Session().Content().doorText.rankNames;
	const size_t Index = static_cast<size_t>(Rank);
	return Index < Names.size() ? HataUnits::ToText(Names[Index]) : FString();
}

void UHataFlow::OpenPause()
{
	if (Ask != EAsk::None || Screens().Blocking() || bOver || bDark || (Now != EStage::Hub && Now != EStage::Room && Now != EStage::Ending))
	{
		return;
	}
	const TCHAR* Why = bAway ? TEXT("the game is not in front") : bPadGone ? TEXT("the gamepad is gone") : TEXT("");
	bAway = bPadGone = false;
	Ask = EAsk::Pause;
	Say(TEXT("pause"), Why);
	Screens().ShowPause([this, Asked = World](EHataPause Answer)
	{
		if (Asked != World && Answer != EHataPause::QuitToTitle && Answer != EHataPause::QuitGame)
		{
			return;                                                   // no map changes behind the menu; if one ever does, whoever wants to leave can
		}
		Ask = EAsk::None;
		switch (Answer)
		{
			case EHataPause::Resume: break;
			case EHataPause::AbandonRun: Abandon(); break;
			case EHataPause::QuitToTitle: Save(); Session().EndRoomLog("quit"); Say(TEXT("to title")); Travel(EPlace::Title); break;
			case EHataPause::QuitGame: Save(); Say(TEXT("quit")); FPlatformMisc::RequestExit(false); break;
		}
	});
}

void UHataFlow::PadChanged(EInputDeviceConnectionState State, FPlatformUserId, FInputDeviceId)
{
	bPadGone = State == EInputDeviceConnectionState::Disconnected && UsingGamepad();
	if (bPadGone)
	{
		OpenPause();
	}
}

// Giving up counts as a death without a killer: he lies down, and wakes at the ferry.
void UHataFlow::Abandon()
{
	if (Now != EStage::Room)
	{
		return;
	}
	bOver = true;
	UHataSession& S = Session();
	Fight->Retire();
	S.Director().Die("");
	S.EndRoomLog("gave_up");
	S.ForgetRoom();
	S.SetNote(UHataSession::ENote::IntroDue, false);
	S.SetNote(UHataSession::ENote::HubTalkDue, true);
	Save();
	Say(TEXT("abandoned"));
	Travel(EPlace::Hub);
}
