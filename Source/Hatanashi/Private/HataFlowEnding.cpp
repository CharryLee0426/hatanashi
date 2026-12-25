// The last chapter where it is more than a fight: the row of those whom he calls by their names, the last boss at his desk, and what comes after him. STORY.md section 10,
// ARCHITECTURE.md 14.1 (the marks) and 14.3. The steps of the ending are those of HataCore/Private/Ending.cpp: the save keeps each of them until it has been seen to its end, so
// whoever leaves the game in the middle of one comes back to its beginning. Every step sets its picture while everything is black, for a map that has just been loaded as well as for
// one that is still there. Who does what at which line stands in the table of EndingCue; whoever changes the id of a line changes it there.
#include "HataFlow.h"
#include "HataAnimClips.h"
#include "HataArena.h"
#include "HataBodies.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataFlowShot.h"
#include "HataRoomActors.h"
#include "HataRoomPerson.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "PhysicsEngine/BodySetup.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/PackageName.h"

namespace
{
	const FString Genkei = TEXT("严景"), Alin = TEXT("阿铃"), Hiiragi = TEXT("柊木"), Kanta = TEXT("勘太"), Nun = TEXT("寂舟"), Sakube = TEXT("作兵卫");
	constexpr const char* GreetsAtHome = "room_enter";
	const char* const KeepRoomState = "genkei_men";              // of his men, by which one knows the last boss

	// Clips, the best first: those in front may not have been made yet.
	const TCHAR* const EndKneels = TEXT("clip:hub_kneel");
	const TCHAR* const EndReads = TEXT("clip:alin_read|hub_kneel");
	const TCHAR* const EndWrites = TEXT("clip:alin_write");
	const TCHAR* const EndStands = TEXT("clip:hub_stand");
	const TCHAR* const EndHands = TEXT("clip:write_kneel|alin_write");
	const TCHAR* const EndLeans = TEXT("clip:genkei_sit|hub_slouch");
	const TCHAR* const EndIsGone = TEXT("clip:genkei_sit_end|genkei_sit|hub_slouch");
	const TCHAR* const SleepsLikeThat = TEXT("sakichi_sleep");
	const TCHAR* const EndAboard = TEXT("clip:boat_sit|hub_squat_still");
	const TCHAR* const EndSquats = TEXT("clip:hub_squat");
	const TCHAR* const EndSits = TEXT("clip:hub_slouch");
	const TCHAR* const EndLegs = TEXT("clip:sakube_sit|hub_slouch");
	const TCHAR* const EndReadsOut = TEXT("clip:ledger_held|hub_stand");      // her list is open on her hand
	const TCHAR* const EndPoles = TEXT("clip:boat_pole|hub_stand");
	const TCHAR* const EndWalks = TEXT("clip:alin_walk|board_boat");

	constexpr double AcrossTheDesk = 95.0;                       // cm from the middle of the desk
	constexpr double WindowToDesk = 150.0;                       // from the point under the window to the middle of the desk
	constexpr double KneesAhead = 29.0;                          // so far before the edge he kneels who writes on it: the brush meets the paper 37 cm ahead
	constexpr double ToThePost = 27.0;                           // his back against it, for he sits on his heels
	constexpr double RowRuns = 330.0;                            // cm a second
	constexpr double WaterLies = -50.0, BoatDraws = 24.0;        // of the ferry: "water" in SourceArt/rooms/hub.json; and so deep the boat lies in it
	constexpr double LandingLong = 640.0, LandingHalf = 110.0;   // SM_FerryLanding_A: along +X. In the map it lies along the bank, with one side to the river
	constexpr double LandingPile = 620.0, PileAside = 99.0, PileHigh = 79.0;       // the pile with the rope, on that side
	constexpr double BoatHalf = 330.0, BoatWide = 72.0, BoatFloor = 11.0;     // SM_FerryBoat_A: its bow towards +X, the pivot on the bottom
	constexpr double SailsFastest = 88.0, SailsGains = 13.0;     // cm a second, and a second more
	constexpr double FarBank = 13200.0;                          // from the landing to where the boat lies on the other side
	constexpr float FogThicker = 1.5f, FogByDay = 0.4f;         // of the fog of the ferry
	constexpr double SheKeeps = 125.0, SheStarts = 190.0, SheWalks = 300.0;   // behind him; from so far on she comes after him; cm a second
	constexpr float RisesIn = 0.55f;                             // seconds
	constexpr double AtTheTable = 210.0;
	constexpr double HearthHigh = 125.0, LampFromWall = 120.0;   // cm
	constexpr float HearthLight = 9000.0f, YardLight = 7500.0f;  // candelas
	constexpr float SeesItFirst = 1.0f;                          // the picture has come out of the black before anybody speaks
	constexpr float EndSettles = 0.6f;                           // seconds in which everybody takes his place, while it is black
	constexpr float BlinkOut = 0.8f, BlinkLasts = 0.7f, BlinkIn = 1.2f;

	// A figure is told one clip and not a choice of them: the first that there is. Without one he stands there with his arms spread, as he was modelled.
	FString OneClip(const FString& State)
	{
		FString Names = State;
		TArray<FString> All;
		Names.RemoveFromStart(TEXT("clip:"));
		Names.ParseIntoArray(All, TEXT("|"));
		const FString* Found = All.FindByPredicate([](const FString& Name) { return HataAnim::Find(Name) != nullptr; });
		return Found ? *Found : Names;
	}

	FVector FlatWay(const FVector& Way, const FVector& Otherwise) { return Way.GetSafeNormal2D(1.0e-4, Otherwise); }
	FTransform AsHeSits(const FVector& Feet, double Yaw) { return FTransform(FRotator(0.0, Yaw - 90.0, 0.0), Feet); }       // of a cloth that has been made over a body: SourceArt/scripts/assets_keep.py
}

// ---- Things and people ---------------------------------------------------------------------------------------------------------------------------

const AHataMarker* UHataFlow::PointCalled(const TCHAR* Id, int32 Order) const
{
	const TObjectPtr<AHataMarker>* Found = Markers.FindByPredicate([&](const AHataMarker* Marker) { return Marker && Marker->Id == Id && (Order == INDEX_NONE || Marker->Order == Order); });
	return Found ? Found->Get() : nullptr;
}

AHataFighter* UHataFlow::PutPerson(const FString& Who, const FVector& Where, double Yaw, const TCHAR* State, const TCHAR* BodyId)
{
	const TObjectPtr<AHataFighter>* Here = People.FindByPredicate([&Who](const AHataFighter* One) { return One && One->DisplayName.ToString() == Who; });
	AHataFighter* Person = Here ? Here->Get() : MakePerson(Where, Yaw, Who, BodyId);
	if (!Here) { People.Add(Person); }
	Person->StandInTheWay(false);
	Person->Place(Floor(Where), Yaw, FVector::ZeroVector);
	Person->SetActorHiddenInGame(false);
	const FHataBody* Row = HataBodies::Find(Person->DefId);
	if (Row && Row->Style != TEXT("hub")) { Person->PutDown(); }      // somebody who fights otherwise has nothing in his hands here
	if (State) { Poses.Add(Person, State); } else { Poses.Remove(Person); }
	return Person;
}

AActor* UHataFlow::PutMesh(const FString& Key, const TCHAR* Mesh, const FTransform& Where)
{
	TWeakObjectPtr<AActor> Old;
	if (Things.RemoveAndCopyValue(Key, Old) && Old.IsValid()) { Old->Destroy(); }
	UStaticMesh* What = nullptr;
	for (const TCHAR* Folder : {TEXT("/Game/Hata/Props/"), TEXT("/Game/Hata/Maps/Kit/Meshes/")})
	{
		const FString Path = FString(Folder) + Mesh;
		What = What || !FPackageName::DoesPackageExist(Path) ? What : LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + Mesh));
	}
	AStaticMeshActor* Actor = What ? Player->GetWorld()->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Where) : nullptr;
	UE_CLOG(!Actor, LogHata, Warning, TEXT("Flow: there is no %s to put down"), Mesh);
	if (!Actor) { return nullptr; }
	Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Actor->GetStaticMeshComponent()->SetStaticMesh(What);
	Actor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Actor->FinishSpawning(Where);
	Things.Add(Key, Actor);
	return Actor;
}

AActor* UHataFlow::MoveMesh(const FString& Key, const TCHAR* Mesh, const FVector& Around, double Within, const FTransform& Where)
{
	if (AActor* Has = Things.FindRef(Key).Get())
	{
		Has->SetActorHiddenInGame(false);
		Has->SetActorTransform(Where);
		return Has;
	}
	FPiece Piece;
	FString Name = Mesh;
	Name.RemoveFromStart(TEXT("SM_"));
	AActor* Own = FindPiece(*Name, Around, Piece) && FVector::Dist2D(Piece.Where.GetLocation(), Around) < Within && FMath::Abs(Piece.Where.GetLocation().Z - Around.Z) < 400.0 && Piece.Part->IsVisible() ? TakeOut(Piece) : nullptr;
	if (!Own) { return PutMesh(Key, Mesh, Where); }
	Own->SetActorTransform(Where);
	Own->SetActorEnableCollision(false);
	Things.Add(Key, Own);
	return Own;
}

AHataRoomPerson* UHataFlow::PutFigure(const TCHAR* Body, const FVector& Where, double Yaw, const TCHAR* Does)
{
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Hata/Characters/%s.%s"), Body, Body));
	const FTransform At(FRotator(0.0, Yaw, 0.0), Where + FVector(0.0, 0.0, 85.0));
	AHataRoomPerson* One = Mesh ? Player->GetWorld()->SpawnActorDeferred<AHataRoomPerson>(AHataRoomPerson::StaticClass(), At) : nullptr;
	if (!One) { return nullptr; }
	One->Body->SetSkeletalMesh(Mesh);
	One->Trunk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	One->Does = OneClip(Does);
	One->Seed = static_cast<float>(Ranks.Num() + 1);
	One->FinishSpawning(At);
	Ranks.Add(One);
	return One;
}

void UHataFlow::LookFrom(const FVector& Eye, const FVector& Look, float FieldOfView)
{
	APlayerController* Owning = Cast<APlayerController>(Player->GetController());
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACameraActor* New = Owning ? Player->GetWorld()->SpawnActor<ACameraActor>(Eye, (Look - Eye).Rotation(), Always) : nullptr;
	if (!New) { return; }
	New->GetCameraComponent()->SetConstraintAspectRatio(false);
	New->GetCameraComponent()->SetFieldOfView(FieldOfView);
	Owning->SetViewTarget(New);
	if (Owning->PlayerCameraManager) { Owning->PlayerCameraManager->SetGameCameraCutThisFrame(); }
	if (Shot.IsValid()) { HataShot::PutAway(*Shot, true); }
	Shot = New;
	ShotSeen = ShotFrom = AskedSeen = AskedFrom = HataShot::FSubject{nullptr, Look};
	ShotSettles = 0;
}

void UHataFlow::DropShot()
{
	APlayerController* Owning = Player.IsValid() ? Cast<APlayerController>(Player->GetController()) : nullptr;
	if (Owning && Shot.IsValid())
	{
		Owning->SetViewTarget(Player.Get());
		HataShot::PutAway(*Shot, true);
	}
	Shot = nullptr;
	ShotSeen = ShotFrom = AskedSeen = AskedFrom = HataShot::FSubject();
}

// Three lights of the night and two of the morning, and more of them for the ending: how many there are is the map's affair, a number beyond the last means the last.
void UHataFlow::ShowDawn(int32 Step, float Seconds)
{
	IConsoleObject* Dawn = IConsoleManager::Get().FindConsoleObject(TEXT("hata.RoomDawn"));
	if (IConsoleCommand* Command = Dawn ? Dawn->AsCommand() : nullptr)
	{
		Command->Execute({FString::FromInt(Step), FString::SanitizeFloat(Seconds)}, Player->GetWorld(), *GLog);
		Say(TEXT("dawn"), FString::FromInt(Step));
	}
}

// ---- The row of those who say their names -----------------------------------------------------------------------------------------------------------

// They stand behind him before the first fight, in the order of the list, every time he comes. They are the very bodies that come when he calls them.
void UHataFlow::PutTheRoster()
{
	const hata::Baton* Baton = Fight->World() ? Fight->World()->Orders() : nullptr;
	for (int32 i = 0; Baton && i < static_cast<int32>(Baton->men.size()); ++i)
	{
		const AHataMarker* Place = PointCalled(TEXT("roster"), i);
		AHataFighter* Body = Place ? Fight->Ready(Baton->men[static_cast<size_t>(i)]) : nullptr;
		if (!Body) { continue; }
		Body->Place(Floor(Place->GetActorLocation()), Place->GetActorRotation().Yaw, FVector::ZeroVector);
		Body->SetActorHiddenInGame(false);
		People.Add(Body);
		Roster.Add(Body);
		Poses.Add(Body, TEXT("clip:soldier_stand"));
	}
	if (!Roster.IsEmpty()) { Say(TEXT("roster"), FString::Printf(TEXT("%d stand there"), Roster.Num())); }
}

void UHataFlow::RosterGoes()
{
	const AHataMarker* Back = MarkerOf(EHataMarker::PlayerStart);
	for (const TWeakObjectPtr<AHataFighter>& One : Roster)
	{
		AHataFighter* Body = One.Get();
		if (!Body || !Back) { continue; }
		Poses.Remove(Body);
		SendAway(*Body, Back->GetActorLocation() - Back->GetActorForwardVector() * 300.0, RowRuns, TEXT(""));
	}
	Roster.Reset();
}

// ---- At his desk, before the fight ----------------------------------------------------------------------------------------------------------------------

bool UHataFlow::MeetsAtTheDesk(bool bFirst)
{
	const AHataMarker* Table = PointCalled(TEXT("desk"), 0);
	AHataFighter* She = SomebodyCalled(Alin);
	if (!Table || !She || !Fight->Boss() || Fight->Boss()->summon.state != KeepRoomState || Fight->BossBodies().IsEmpty())
	{
		return false;
	}
	const FVector At = Table->GetActorLocation(), Way = FlatWay(At - She->Feet(), FVector::BackwardVector), Place = Floor(At + Way * AcrossTheDesk);
	const double Yaw = Way.Rotation().Yaw + 180.0;
	Ends.Desk = Place;
	Ends.Into = Way;
	Poses.Add(She, EndReads);
	if (!bFirst)
	{
		SheGoesBack();
		MoveMesh(TEXT("coat"), TEXT("SM_ThickCoatFolded_A"), At, 260.0, FTransform(FRotator(0.0, Yaw, 0.0), Place + Way.RotateAngleAxis(90.0, FVector::UpVector) * 80.0));
		return true;                                              // he waits with the spear in his hand
	}
	if (AActor* Folded = MoveMesh(TEXT("coat"), TEXT("SM_ThickCoatFolded_A"), At, 260.0, FTransform(FRotator(0.0, Yaw, 0.0), Place + Way.RotateAngleAxis(90.0, FVector::UpVector) * 80.0))) { Folded->SetActorHiddenInGame(true); }
	PutMesh(TEXT("coat on him"), TEXT("SM_ThickCoatShoulders_A"), AsHeSits(Place, Yaw));
	Fight->Stage(Fight->BossBodies()[0], EndKneels, FTransform(FRotator(0.0, Yaw, 0.0), Place));
	Say(TEXT("at the desk"), TEXT("he sits across from her"));
	return true;
}

// She takes the ink and the two bowls and sits down where nobody fights: as far away from the middle as the floor goes, but never nearer than she was.
void UHataFlow::SheGoesBack()
{
	AHataFighter* She = SomebodyCalled(Alin);
	const AHataMarker* Middle = MarkerOf(EHataMarker::Listen);
	if (!She) { return; }
	const FVector From = She->Feet(), Out = FlatWay(From - (Middle ? Middle->GetActorLocation() : FVector::ZeroVector), -Ends.Into);
	const UWorld* Map = Player->GetWorld();
	FCollisionQueryParams Passing(SCENE_QUERY_STAT(HataFlowGoesBack), false, She);
	for (double Away = 220.0; Away > 30.0; Away -= 20.0)
	{
		const FVector Place = Floor(From + Out * Away);
		const bool bFree = FMath::Abs(Place.Z - From.Z) < 90.0 && !Map->SweepTestByChannel(From + FVector(0.0, 0.0, 95.0), Place + FVector(0.0, 0.0, 95.0), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(38.0f), Passing);
		if (bFree)
		{
			She->Place(Place, Out.Rotation().Yaw + 180.0, FVector::ZeroVector);
			break;
		}
	}
	Poses.Add(She, EndKneels);
	Fight->LookAtGround();
	Say(TEXT("goes back"), FString::Printf(TEXT("%.0f cm"), FVector::Dist2D(From, She->Feet())));
}

// He folds the coat, lays it beside the desk, and takes the spear from the post.
void UHataFlow::HeStandsUp()
{
	TWeakObjectPtr<AActor> OnHim;
	if (Things.RemoveAndCopyValue(TEXT("coat on him"), OnHim) && OnHim.IsValid()) { OnHim->Destroy(); }
	if (AActor* Folded = Things.FindRef(TEXT("coat")).Get()) { Folded->SetActorHiddenInGame(false); }
	const auto TakesTheSpear = [this]
	{
		FPiece Spear;                                             // the one that leans there in the map is the one he fights with
		if (FindPiece(TEXT("GenkeiSpear"), Ends.Desk, Spear)) { if (AActor* Leant = TakeOut(Spear)) { Leant->SetActorHiddenInGame(true); } }
	};
	if (Fight->BossBodies().IsEmpty()) { return; }
	const hata::FighterId Lord = Fight->BossBodies()[0];
	if (Ask != EAsk::Dialogue)
	{
		TakesTheSpear();
		Fight->Unstage(Lord);
		return;
	}
	// One sees him get up from the desk, and then, past the one who has come for her, where he stands and with what. BeginFight puts him where the rules have him.
	Fight->Stage(Lord, EndStands, FTransform(FRotator(0.0, (Player->Feet() - Ends.Desk).Rotation().Yaw, 0.0), Ends.Desk));
	bSeenSo = true;
	After(RisesIn, [this, TakesTheSpear, Lord]
	{
		if (Ask != EAsk::Dialogue || !Fight->IsStaged(Lord)) { return; }
		TakesTheSpear();
		Fight->Stage(Lord, FString(), {}, true);
		Cut(HataShot::FSubject{Fight->BodyOf(Lord)}, HataShot::FSubject{Player.Get()});
	});
}

// ---- Step by step ------------------------------------------------------------------------------------------------------------------------------------------

void UHataFlow::StartEnding()
{
	Now = EStage::Ending;
	Ends.Room = hata::EndingRoom(Session().Content(), Session().Profile());
	// Under a name of its own nothing plays here: from his last words on there is no music until all is over. The keep has the sounds of a room in which nobody fights.
	SpawnArena({}, Ends.Room.empty() ? FString(TEXT("hub")) : Session().ChapterOfRoom(Ends.Room) ? FString(TEXT("ending_keep")) : HataUnits::ToText(Ends.Room));
	Screens().ShowHud(nullptr);
	if (Ends.Room.empty())
	{
		AHataRoomScatter::ShowChapter(GetWorld(), static_cast<int32>(Session().Content().chapters.size()));
		PutThings(TEXT("hub"));
	}
	TellEnding();
}

void UHataFlow::Darken(float Seconds, TFunction<void()> Then)
{
	bDark = true;                                                 // no pause menu from here on
	Asides.Reset();
	Screens().ShowSaid(FString(), FString(), 0.0f);
	Screens().Fade(true, Seconds, Answered([this, Then = MoveTemp(Then)]
	{
		DropShot();
		Then();
	}));
}

// The whole of it, from the room in which he fell to the title. It is entered again after every step, and after every map.
void UHataFlow::TellEnding()
{
	using ENote = UHataSession::ENote;
	UHataSession& S = Session();
	const hata::EndingStep Step = S.Profile().ending;
	if (!hata::EndingOpen(S.Profile()))
	{
		Say(TEXT("ending"), TEXT("told"));
		Screens().ShowCredits(Answered([this] { Travel(EPlace::Title); }));      // the save has flag_game_ended, and the title says what it took
		return;
	}
	if (Ends.Room != hata::EndingRoom(S.Content(), S.Profile()))
	{
		Travel(EPlace::Ending);
		return;
	}
	const bool bDefeat = S.Noted(ENote::VictoryDue);             // his last words come first, and they are kept like a step of their own
	bDark = true;
	Fight->Hold(true);
	FString Name = HataUnits::ToText(std::string(hata::EndingScene(Step)));
	Name.RemoveFromStart(TEXT("ending_"));
	Say(TEXT("ending"), (bDefeat ? FString(TEXT("defeat")) : Name) + (Markers.IsEmpty() || (!Ends.Room.empty() && MapOf(HataUnits::ToText(Ends.Room)).IsEmpty()) ? NoMap : TEXT("")));
	switch (Step)
	{
		case hata::EndingStep::River: SetTheRiver(false); break;
		case hata::EndingStep::Ship: SetTheRiver(true); break;
		case hata::EndingStep::Home: SetTheHome(); break;
		default: SetTheKeep(); break;
	}
	After(EndSettles, [this, Step, bDefeat]
	{
		if (Step == hata::EndingStep::Home)
		{
			Reveal(1.4f, [] {});
			Fight->Hold(false);
			Ends.bWalks = true;
			return;                                               // he goes there himself, see TickEnding
		}
		Reveal(1.6f, [] {});
		After(SeesItFirst, [this, Step, bDefeat]
		{
			if (bDefeat)
			{
				PlayScene(Session().Script(), "boss_defeat", [this]
				{
					Session().SetNote(UHataSession::ENote::VictoryDue, false);
					Save();
					Darken(1.0f, [this] { TellEnding(); });
				}, true);
				return;
			}
			PlayScene(Session().Script(), std::string(hata::EndingScene(Step)).c_str(), [this] { EndingTold(); }, true);
		});
	});
}

// Written down at once. What is still to be seen of it afterwards nobody has to see twice.
void UHataFlow::EndingTold()
{
	const hata::EndingStep Step = Session().Profile().ending;
	hata::MarkSeen(Ends.Greeting, Session().Edit());
	Ends.Greeting.clear();
	if (!Session().Director().EndingDone(Step))
	{
		return;
	}
	Save();
	Say(TEXT("step done"), HataUnits::ToText(std::string(hata::EndingScene(Step))));
	const auto Stays = [this](float Seconds, float Fades) { Ends.Stays = Seconds; Ends.Fades = Fades; };
	switch (Step)
	{
		case hata::EndingStep::Stroke: Stays(1.9f, 1.6f); break;       // three beats
		case hata::EndingStep::River:
			BoatGoes();
			Stays(8.5f, 2.5f);
			break;
		case hata::EndingStep::Ship:
			OnlyTheTwo();
			Stays(4.5f, 2.5f);
			break;
		default: Stays(0.7f, 1.2f); break;
	}
}

bool UHataFlow::BlinksAfter(const std::string& Line) const { return Now == EStage::Ending && (Line == "line_end_names_08" || Line == "line_end_names_67"); }

// "Black for a moment, and then light again": the window has become paler, and more is written.
void UHataFlow::Blink(TFunction<void()> Then)
{
	const bool bSecond = Spoken.size() > static_cast<size_t>(SpokenNow) && Spoken[static_cast<size_t>(SpokenNow)]->id == "line_end_names_67";
	Ask = EAsk::None;
	bDark = true;
	Say(TEXT("blink"), bSecond ? TEXT("it is day") : TEXT("it gets light"));
	Screens().Fade(true, BlinkOut, Answered([this, bSecond, Then = MoveTemp(Then)]
	{
		ShowDawn(bSecond ? 7 : 6, 0.0f);
		LayPage(bSecond);
		After(BlinkLasts, [this, Then]
		{
			bDark = false;
			Screens().Fade(false, BlinkIn, [] {});
			Then();
		});
	}));
}

// The leaf on which he has written lies on the register. The meshes have been made for a hand that holds them upright by the lower edge, so they are laid on their back, and each
// bends its own way.
void UHataFlow::LayPage(bool bSecond)
{
	const FVector Edge = Ends.Desk - Ends.Into * 5.0 - Ends.Side * 15.5 + FVector(0.0, 0.0, Ends.Top + 2.6);
	PutMesh(TEXT("pile"), bSecond ? TEXT("SM_NamePage_B") : TEXT("SM_NamePage_A"), FTransform(FRotator(0.0, Ends.Into.Rotation().Yaw + 4.0, bSecond ? 91.0 : 85.0), Edge));
}

// ---- Who does what at which line ----------------------------------------------------------------------------------------------------------------------------

// As his line begins, like Stage in HataFlowStaging.cpp.
void UHataFlow::EndingCue(size_t Line)
{
	static const TMap<FString, void (UHataFlow::*)()> Cues = {
		{TEXT("line_end_names_12"), &UHataFlow::KantaComes},
		{TEXT("line_end_names_32"), &UHataFlow::ToTheWindow},
		{TEXT("line_end_names_33"), &UHataFlow::AtTheWindow}, {TEXT("line_end_names_34"), &UHataFlow::AtTheWindow}, {TEXT("line_end_names_35"), &UHataFlow::AtTheWindow}, {TEXT("line_end_names_36"), &UHataFlow::AtTheWindow},
		{TEXT("line_end_names_37"), &UHataFlow::ToTheDesk}, {TEXT("line_end_names_child_01"), &UHataFlow::ToTheDesk}, {TEXT("line_end_names_41"), &UHataFlow::ToTheDesk},     // whichever comes first
		{TEXT("line_end_names_54"), &UHataFlow::HeWritesToo},
		{TEXT("line_end_names_dots_02"), &UHataFlow::SheDotsThem},
		{TEXT("line_end_names_75"), &UHataFlow::HisHandFalls},
		{TEXT("line_end_names_77"), &UHataFlow::CoatOverHim},
		{TEXT("line_end_stroke_11"), &UHataFlow::FallsAsleep},
		{TEXT("line_end_stroke_12"), &UHataFlow::ClothOverHim},
		{TEXT("line_end_river_14"), &UHataFlow::ChildAnswers}, {TEXT("line_end_river_child_02"), &UHataFlow::ChildAnswers},
		{TEXT("line_end_river_10"), &UHataFlow::SeenAboard}, {TEXT("line_end_river_27"), &UHataFlow::SeenAboard},
		{TEXT("line_end_river_11"), &UHataFlow::DiceLie},
		{TEXT("line_end_river_20"), &UHataFlow::KaheiRises},
		{TEXT("line_end_river_25"), &UHataFlow::EmptyPlace},
		{TEXT("line_end_home_09"), &UHataFlow::BowlsOnTheTable},
		{TEXT("line_end_ship_01"), &UHataFlow::TheyLookAcross}, {TEXT("line_end_ship_03"), &UHataFlow::TheyLookAcross},
		{TEXT("line_end_ship_02"), &UHataFlow::TheirFaces}, {TEXT("line_end_ship_04"), &UHataFlow::TheirFaces}, {TEXT("line_end_ship_05"), &UHataFlow::TheirFaces},
	};
	BoardThem(Line);
	if (const auto* Cue = Cues.Find(HataUnits::ToText(Spoken[Line]->id))) { (this->**Cue)(); }
	if (Spoken[Line]->id == "line_end_ship_06" || Spoken[Line]->id == "line_end_home_10") { Ends.bWide = false; }
}

// ---- Under the window of the keep -----------------------------------------------------------------------------------------------------------------------------

void UHataFlow::Seat(bool bOn)
{
	Ends.bSeated = bOn;
	Kneel(bOn);
	Fight->PutPlayer(bOn ? Ends.Desk - Ends.Side * (Ends.Half + KneesAhead) : Ends.Window - Ends.Side * 70.0 - Ends.Into * 45.0, bOn ? Ends.Side.Rotation().Yaw : Ends.Into.Rotation().Yaw + 180.0);
}

// He sits against his post with his sword beside him. For his last words the other one stands before him, and she sits where she sat during the fight. Then the desk stands under the
// window: she on one side, he on the other, and everybody else round them. For the last stroke nobody is left but the two, and he who sleeps under his coat.
void UHataFlow::SetTheKeep()
{
	const hata::EndingStep Step = Session().Profile().ending;
	const bool bDefeat = Session().Noted(UHataSession::ENote::VictoryDue), bStroke = Step == hata::EndingStep::Stroke;
	const AHataMarker *Middle = MarkerOf(EHataMarker::Listen), *Table = PointCalled(TEXT("desk"), 0), *Hers = PointCalled(*Alin), *Start = MarkerOf(EHataMarker::PlayerStart);
	const FVector Centre = Middle ? Middle->GetActorLocation() : FVector::ZeroVector;
	TArray<const AHataMarker*> Windows;
	for (const AHataMarker* Marker : Markers) { if (Marker && Marker->Id == TEXT("window")) { Windows.Add(Marker); } }
	const AHataMarker* Bright = Windows.IsEmpty() ? nullptr : Windows[Windows.Num() / 2];
	Ends.Window = Floor(Bright ? Bright->GetActorLocation() : Centre + FVector(0.0, 600.0, 0.0));
	Ends.Into = FlatWay(Bright ? Bright->GetActorForwardVector() : Centre - Ends.Window, FVector::BackwardVector);
	Ends.Side = Ends.Into.RotateAngleAxis(90.0, FVector::UpVector);

	const FVector Under = Ends.Window + Ends.Into * WindowToDesk;
	const AHataMarker* Post = nullptr;
	for (const AHataMarker* Marker : Markers)
	{
		if (Marker && Marker->Kind == EHataMarker::Cover && Marker->Id == TEXT("pillar") && (!Post || FVector::Dist2D(Marker->GetActorLocation(), Under) < FVector::Dist2D(Post->GetActorLocation(), Under) - 30.0)) { Post = Marker; }
	}
	const FVector Pole = Floor((Post ? Post->GetActorLocation() : Centre) + FVector(0.0, 0.0, 0.0));
	const FVector Faces = FlatWay(Under - Pole, -Ends.Into), His = Pole + Faces * ((Post ? Post->Radius : 40.0) + ToThePost);
	AHataFighter* He = PutPerson(Genkei, FVector(His.X, His.Y, Ends.Window.Z), Faces.Rotation().Yaw, bStroke ? EndIsGone : EndLeans, TEXT("genkei_last"));
	He->PutDown();
	PutMesh(TEXT("his sword"), TEXT("SM_Katana_A"), FTransform(FRotator(0.0, Faces.Rotation().Yaw + 20.0, 90.0), He->Feet() + Faces.RotateAngleAxis(90.0, FVector::UpVector) * 52.0 + FVector(0.0, 0.0, 4.0)));
	if (bStroke) { CoatOverHim(); }
	ShowDawn(bStroke ? 8 : 5, 0.0f);

	if (bDefeat)
	{
		Ends.bSeated = false;
		Kneel(false);
		Fight->PutPlayer(His + Faces * 185.0, Faces.Rotation().Yaw + 180.0);
		Player->Visual->Kneels(true, true);                      // to an old man who can only sit he does not speak from above
		const FVector Sits = Hers ? Hers->GetActorLocation() : Under;
		PutPerson(Alin, Sits, FlatWay((Table ? Table->GetActorLocation() : Centre) - Sits, FVector::ForwardVector).Rotation().Yaw, EndKneels);
		if (Start) { TalkPartner = He; }
		return;
	}

	// The desk and what lies on it. In the map it stands somewhere else.
	const FVector From = Table ? Table->GetActorLocation() : Under;
	AActor* Desk = MoveMesh(TEXT("desk"), TEXT("SM_RoomKeepDesk_A"), From, 200.0, FTransform(FRotator::ZeroRotator, Under));
	if (Desk)
	{
		Desk->SetActorRotation(FRotator::ZeroRotator);
		// Its collision is the board alone. What one sees is more: a mat to sit on, books, and in most of them a register and an ink stone.
		const FBox Box = Desk->GetComponentsBoundingBox(true);
		const UStaticMeshComponent* Part = Desk->FindComponentByClass<UStaticMeshComponent>();
		const UBodySetup* Solid = Part && Part->GetStaticMesh() ? Part->GetStaticMesh()->GetBodySetup() : nullptr;
		const FBox Shape = Solid ? Solid->AggGeom.CalcAABB(FTransform::Identity) : FBox(ForceInit), Board = Shape.IsValid && Shape.GetSize().GetMin() > 5.0 ? Shape : Box;
		const bool bAlongX = Board.GetExtent().X >= Board.GetExtent().Y;
		Ends.Half = FMath::Min(Board.GetExtent().X, Board.GetExtent().Y);
		Ends.Long = FMath::Max(Board.GetExtent().X, Board.GetExtent().Y);
		Ends.Top = Board.GetSize().Z;
		Ends.Books = Box.GetSize().Z - Ends.Top;
		Desk->SetActorLocationAndRotation(FVector(Under.X, Under.Y, Ends.Window.Z - (Box.Min.Z - Under.Z)), FRotator(0.0, Ends.Into.Rotation().Yaw + (bAlongX ? 0.0 : 90.0), 0.0));
	}
	Ends.Desk = FVector(Under.X, Under.Y, Ends.Window.Z);
	const FVector Top = Ends.Desk + FVector(0.0, 0.0, Ends.Top);
	const double Reads = Ends.Side.Rotation().Yaw;
	const bool bLaid = Ends.Books > 3.0;                          // SM_RoomKeepDesk_A: the register before him, the ink at one end, two closed books at the other
	if (bLaid)
	{
		// What the map has laid beside them would stay behind in the air when the desk is carried away.
		for (const TCHAR* Double : {TEXT("InkStone_A"), TEXT("LedgerOpen_A")})
		{
			FPiece Piece;
			if (!FindPiece(Double, From, Piece) || FVector::Dist(Piece.Where.GetLocation(), From) > 200.0 || !Piece.Part->IsVisible()) { continue; }
			if (AActor* Own = TakeOut(Piece)) { Own->SetActorHiddenInGame(true); }
		}
	}
	else
	{
		MoveMesh(TEXT("ink"), TEXT("SM_InkStone_A"), From, 200.0, FTransform(FRotator(0.0, Reads, 0.0), Top + Ends.Into * 36.0));
		MoveMesh(TEXT("ledger"), TEXT("SM_LedgerOpen_A"), From, 200.0, FTransform(FRotator(0.0, Reads - 90.0, 0.0), Top - Ends.Into * 5.0 - Ends.Side * 4.5));
	}
	MoveMesh(TEXT("bowls"), TEXT("SM_BowlPair_A"), From, 260.0, FTransform(FRotator(0.0, Reads + 3.0, 0.0), Top - Ends.Into * 42.0 + Ends.Side * 4.0 + FVector(0.0, 0.0, bLaid ? Ends.Books : 0.0)));
	if (!bStroke) { MoveMesh(TEXT("coat"), TEXT("SM_ThickCoatFolded_A"), From, 260.0, FTransform(FRotator(0.0, Reads, 0.0), Ends.Desk + Ends.Into * (Ends.Long + 42.0) - Ends.Side * 30.0)); }
	if (bStroke) { LayPage(true); }

	PutPerson(Alin, Ends.Desk + Ends.Side * (Ends.Half + KneesAhead), Reads + 180.0, EndReads);
	Seat(true);
	if (bStroke)
	{
		for (const FString& Gone : {Hiiragi, Kanta})
		{
			if (AHataFighter* One = SomebodyCalled(Gone)) { People.Remove(One); Poses.Remove(One); One->Destroy(); }
		}
		Ends.Backs.Reset();
		AHataRoomPerson::ShowWith(GetWorld(), {TEXT("flag_name_whole")});       // whoever walked past outside has gone
		return;
	}
	PutPerson(Hiiragi, Ends.Desk - Ends.Side * (Ends.Half + KneesAhead + 235.0) + Ends.Into * 78.0, Reads - 12.0, EndStands);
	// He comes up the stairs at his first word, and stands at the window that is farther from the post.
	const AHataMarker* Far = nullptr;
	for (const AHataMarker* One : Windows) { if (One != Bright && (!Far || FVector::Dist2D(One->GetActorLocation(), Pole) > FVector::Dist2D(Far->GetActorLocation(), Pole))) { Far = One; } }
	const FVector Looks = Far ? Far->GetActorLocation() : Ends.Window + Ends.Side * 260.0, Room = Far ? Far->GetActorForwardVector() : Ends.Into;
	AHataFighter* Sees = PutPerson(Kanta, Looks - Room * 40.0, Room.Rotation().Yaw + 180.0, EndStands, TEXT("red_wall"));
	Sees->SetActorHiddenInGame(true);
	Ends.Backs.Add(Sees);
	AHataRoomPerson::ShowWith(GetWorld(), {});
}

void UHataFlow::KantaComes() { if (AHataFighter* He = SomebodyCalled(Kanta)) { He->SetActorHiddenInGame(false); } }

void UHataFlow::ToTheWindow()
{
	KantaComes();
	if (Ends.bSeated) { Seat(false); }
	Ends.bSeated = true;                                          // nobody turns him away from the window while he calls down
	Ends.Backs.Add(Player.Get());
	AtTheWindow();
}

// He calls down, and somebody answers whom nobody sees: his face against the light, and over his shoulder what he calls into. The one who hears his own name and goes on talking is
// listened to with a face again.
void UHataFlow::AtTheWindow()
{
	if (Ask != EAsk::Dialogue || Staged >= static_cast<int32>(Spoken.size()) || !Ends.Backs.Contains(Player.Get())) { return; }
	const std::string& Line = Spoken[Staged]->id;
	const bool bDown = Line == "line_end_names_33" || Line == "line_end_names_34";
	if (Line == "line_end_names_34" || Line == "line_end_names_36") { bSeenSo = true; return; }       // the picture stays
	const FVector Feet = Player->Feet(), Head = HataShot::HeadOf(*Player);
	const UWorld* Map = Player->GetWorld();
	FCollisionQueryParams Passing(SCENE_QUERY_STAT(HataFlowWindow), true, Player.Get());
	for (const AHataFighter* One : People) { Passing.AddIgnoredActor(One); }
	double Most = -1.0;
	FVector Best = FVector::ZeroVector;
	for (const double Which : {1.0, -1.0})
	{
		const FVector Eye = bDown ? Feet + Ends.Into * 165.0 + Ends.Side * (Which * 62.0) + FVector(0.0, 0.0, 178.0) : Feet + Ends.Into * 16.0 + Ends.Side * (Which * 172.0) + FVector(0.0, 0.0, 158.0);
		FHitResult Hit;
		const double Free = Map->SweepSingleByChannel(Hit, Head, Eye, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(10.0f), Passing) ? Hit.Distance : FVector::Dist(Head, Eye);
		bool bSomebody = false;
		for (const TWeakObjectPtr<AHataFighter>& One : Ends.Backs) { bSomebody |= One.IsValid() && One != Player && FMath::PointDistToSegment(One->Feet(), Feet, Eye * FVector(1.0, 1.0, 0.0) + FVector(0.0, 0.0, Feet.Z)) < 60.0; }
		const double Worth = Free - (bSomebody ? 120.0 : 0.0);
		if (Worth > Most) { Most = Worth; Best = Head + (Eye - Head).GetSafeNormal() * FMath::Min(Free, FVector::Dist(Head, Eye)); }
	}
	if (bDown) { LookFrom(Best, Feet - Ends.Into * 120.0 + FVector(0.0, 0.0, 128.0), 50.0f); }
	else { LookFrom(Best, Head - Ends.Into * 6.0 - FVector(0.0, 0.0, 14.0), 44.0f); }
	bSeenSo = true;
}

void UHataFlow::ToTheDesk()
{
	if (Ends.Backs.Remove(Player.Get()) > 0) { Seat(true); }
}

void UHataFlow::HeWritesToo()
{
	if (AHataFighter* He = SomebodyCalled(Hiiragi)) { PutPerson(Hiiragi, Ends.Desk + Ends.Into * (Ends.Long + KneesAhead), Ends.Into.Rotation().Yaw + 180.0, EndHands); }
}

void UHataFlow::SheDotsThem()
{
	if (AHataFighter* She = SomebodyCalled(Alin)) { Poses.Add(She, EndWrites); }
}

void UHataFlow::HisHandFalls()
{
	if (AHataFighter* He = SomebodyCalled(Genkei)) { Poses.Add(He, EndIsGone); }
}

void UHataFlow::CoatOverHim()
{
	const AHataFighter* He = SomebodyCalled(Genkei);
	if (!He) { return; }
	if (AActor* Folded = Things.FindRef(TEXT("coat")).Get()) { Folded->SetActorHiddenInGame(true); }
	PutMesh(TEXT("over him"), TEXT("SM_ThickCoatShoulders_A"), AsHeSits(He->Feet(), He->GetActorRotation().Yaw));
	Say(TEXT("covers him"));
}

// He lies down on the desk for a moment.
void UHataFlow::FallsAsleep()
{
	if (!HataAnim::Find(SleepsLikeThat)) { return; }             // until there is a clip for it he only goes on sitting there
	Kneel(false);
	Fight->Acts(FString(TEXT("clip:")) + SleepsLikeThat);
}

// She has looked round, and there was nothing else to cover him with: the red banner, folded twice.
void UHataFlow::ClothOverHim()
{
	const FVector Feet = Player->Feet();
	FPiece Banner;
	if (FindPiece(TEXT("RedBanner"), Feet, Banner)) { if (AActor* Leant = TakeOut(Banner)) { Leant->SetActorHiddenInGame(true); } }
	const TCHAR* const His = TEXT("SM_RedCover_A");               // made for the way he sleeps there. Until there is one, the cloth that has been made for somebody who sits
	const bool bHis = FPackageName::DoesPackageExist(FString(TEXT("/Game/Hata/Props/")) + His);
	AActor* Cloth = PutMesh(TEXT("over sakichi"), bHis ? His : TEXT("SM_ThickCoatShoulders_A"), AsHeSits(Feet, Player->GetActorRotation().Yaw));
	UMaterialInterface* Red = bHis || !Cloth ? nullptr : LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Hata/Maps/Kit/Materials/MI_Room_RedBanner_RedNames.MI_Room_RedBanner_RedNames"));
	UStaticMeshComponent* Sheet = Red ? Cloth->FindComponentByClass<UStaticMeshComponent>() : nullptr;
	for (int32 Slot = 0; Sheet && Slot < Sheet->GetNumMaterials(); ++Slot) { Sheet->SetMaterial(Slot, Red); }
	Say(TEXT("covers him"), TEXT("with the red banner"));
}

// ---- At the river ---------------------------------------------------------------------------------------------------------------------------------------------------

FVector UHataFlow::BoatSeat(int32 Which) const
{
	// Six rows of two, the first at the bow. The deck rises towards the bow and the stern.
	const int32 Row = Which / 2;
	const double Along = 185.0 - 78.0 * Row, Across = Which % 2 ? 27.0 : -27.0;
	const FVector Seat = Ends.Hull + Ends.Out * Along + Ends.Aside * Across, Bottom = Seat + FVector(0.0, 0.0, BoatFloor);
	const AActor* Hull = Ends.Sails.IsEmpty() ? nullptr : Ends.Sails[0].Get();
	const FVector Deck = Hull ? Floor(Seat, Hull) : Seat;
	return Deck.Z > Bottom.Z && Deck.Z < Bottom.Z + 40.0 ? Deck : Bottom;
}

// Fog, and the last trip. The boat lies beside the landing with its bow to the river, and everybody whom the lines name is there. Or, one morning much later: the boat on the far
// side, and two who look at it.
void UHataFlow::SetTheRiver(bool bAcross)
{
	const hata::Profile& Profile = Session().Profile();
	const AHataMarker *Middle = MarkerOf(EHataMarker::Listen), *Start = MarkerOf(EHataMarker::PlayerStart);
	const FVector Centre = Middle ? Middle->GetActorLocation() : FVector::ZeroVector;
	FPiece Jetty;
	const bool bJetty = FindPiece(TEXT("FerryLanding"), Centre, Jetty);
	Ends.Landing = bJetty ? Jetty.Where.TransformPosition(FVector(LandingLong * 0.5, 0.0, 0.0)) : Floor(Centre + FVector(300.0, 300.0, 0.0));
	// The river is where the ground falls away.
	const UWorld* Map = Player->GetWorld();
	const FVector Along = bJetty ? Jetty.Where.GetRotation().GetForwardVector() : FVector::ForwardVector;
	double Deepest = 0.0;
	Ends.Out = FlatWay(Ends.Landing - Centre, FVector::RightVector);
	for (int32 Quarter = 0; Quarter < 4; ++Quarter)
	{
		const FVector Way = Along.RotateAngleAxis(90.0 * Quarter, FVector::UpVector).GetSafeNormal2D();
		double Deep = 0.0;
		for (double Far = 500.0; Far < 2100.0; Far += 400.0)
		{
			const FVector Spot = Ends.Landing + Way * Far;
			FHitResult Hit;
			if (Map->LineTraceSingleByChannel(Hit, Spot + FVector(0.0, 0.0, 2000.0), Spot - FVector(0.0, 0.0, 2000.0), ECC_Visibility)) { Deep += Ends.Landing.Z - Hit.ImpactPoint.Z; }
		}
		if (Deep > Deepest)
		{
			Deepest = Deep;
			Ends.Out = Way;
		}
	}
	Ends.Aside = Ends.Out.RotateAngleAxis(-90.0, FVector::UpVector);        // to the left of whoever looks over the river
	const double Water = bJetty ? WaterLies : Ends.Landing.Z;
	const bool bAcrossIt = FMath::Abs(Along | Ends.Out) < 0.5;
	Ends.Edge = bAcrossIt ? LandingHalf : LandingLong * 0.5;
	Ends.Hull = Ends.Landing * FVector(1.0, 1.0, 0.0) + Ends.Out * (Ends.Edge + BoatHalf + 14.0) + FVector(0.0, 0.0, Water - BoatDraws);
	Ends.Pile = bJetty ? Jetty.Where.TransformPosition(FVector(LandingPile, PileAside * ((Jetty.Where.GetRotation().GetRightVector() | Ends.Out) > 0.0 ? 1.0 : -1.0), PileHigh)) : Ends.Landing + Ends.Out * 60.0 + FVector(0.0, 0.0, 40.0);
	for (TActorIterator<AExponentialHeightFog> It(Player->GetWorld()); It; ++It)
	{
		UExponentialHeightFogComponent* Fog = It->GetComponent();
		if (!Fog) { continue; }
		Ends.Fog = Ends.Fog > 0.0f ? Ends.Fog : Fog->FogDensity;
		Fog->SetFogDensity(Ends.Fog * (bAcross ? FogByDay : FogThicker));
	}

	// Kahei's boat: the hull that has stood on the bank since the first chapter, and whatever has been built into it.
	const double Turned = Ends.Out.Rotation().Yaw;
	FPiece Lies;
	if (Ends.Sails.IsEmpty() && FindPiece(TEXT("FerryBoat"), Ends.Landing, Lies))
	{
		const FTransform Was = Lies.Where;
		const FTransform There(FRotator(0.0, Turned, 0.0), Ends.Hull);
		TArray<FPiece> Whole = {Lies};
		for (TActorIterator<AActor> It(Player->GetWorld()); It; ++It)
		{
			TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
			for (UStaticMeshComponent* Part : Parts)
			{
				const bool bBuiltIn = Part->GetStaticMesh() && Part->IsVisible() && !It->IsHidden() && Part->GetStaticMesh() != Lies.Part->GetStaticMesh() && (Part->GetStaticMesh()->GetName().Contains(TEXT("Boat")) || Part->GetStaticMesh()->GetName().Contains(TEXT("Strakes")));
				const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Part);
				for (int32 i = 0; bBuiltIn && i < (Many ? Many->GetInstanceCount() : 1); ++i)
				{
					FTransform At = Part->GetComponentTransform();
					if (Many) { Many->GetInstanceTransform(i, At, true); }
					if (FVector::Dist(At.GetLocation(), Was.GetLocation()) < 80.0) { Whole.Add({Part, Many ? i : INDEX_NONE, At}); }
				}
			}
		}
		for (const FPiece& Part : Whole) { if (AActor* Own = TakeOut(Part)) { Ends.Sails.Add(Own); } }
		for (const TWeakObjectPtr<AActor>& Part : Ends.Sails)
		{
			Part->SetActorTransform(Part->GetActorTransform() * Was.Inverse() * There);
			Part->SetActorEnableCollision(true);
		}
	}
	if (Ends.Sails.IsEmpty())
	{
		if (AActor* Hull = PutMesh(TEXT("boat"), TEXT("SM_FerryBoat_A"), FTransform(FRotator(0.0, Turned, 0.0), Ends.Hull))) { Ends.Sails.Add(Hull); }
	}
	const FVector Bank = Ends.Landing + Ends.Out * (Ends.Edge - 85.0);
	if (bAcross)
	{
		const FVector Far = Ends.Out * FarBank + Ends.Aside * 100.0;
		for (const TWeakObjectPtr<AActor>& Part : Ends.Sails) { if (Part.IsValid()) { Part->AddActorWorldOffset(Far); Part->SetActorRotation(FRotator(0.0, Turned + 74.0, 0.0)); } }
		Ends.Hull += Far;
		Fight->PutPlayer(Floor(Bank - Ends.Aside * 38.0), Turned);
		PutPerson(Alin, Bank + Ends.Aside * 38.0, Turned, EndStands);       // at his left
		return;
	}

	// He stands on the landing beside the boat, with the red banner still over his shoulders.
	const FVector Plank = Ends.Landing + Ends.Out * (Ends.Edge - 45.0);
	Fight->PutPlayer(Floor(Plank - Ends.Out * 40.0 - Ends.Aside * 125.0), Ends.Aside.Rotation().Yaw + 10.0);
	if (AActor* Cloak = PutMesh(TEXT("cloak"), TEXT("SM_RedCloak_A"), AsHeSits(Player->Feet(), Player->GetActorRotation().Yaw))) { Cloak->AttachToActor(Player.Get(), FAttachmentTransformRules::KeepWorldTransform); }

	const auto Sits = [this, Turned](const TCHAR* Who, int32 Which, const TCHAR* Body = nullptr)
	{
		AHataFighter* One = PutPerson(Who, BoatSeat(Which), Turned + (Which % 2 ? -14.0 : 14.0), EndAboard, Body);
		One->Place(BoatSeat(Which), Turned + (Which % 2 ? -14.0 : 14.0), FVector::ZeroVector);
		return One;
	};
	const auto WillSit = [this](AHataFighter* One, int32 Which) { Ends.Seats.Add(One, Which); };
	Sits(TEXT("抱兔子的人"), 5);
	Sits(*Genkei, 11, TEXT("genkei_last"));
	Sits(TEXT("又四郎"), 10);
	const TCHAR* const Bodies[] = {TEXT("SK_attendant"), TEXT("SK_attendant_c")};
	for (int32 i = 0; i < 2; ++i) { if (AHataRoomPerson* One = PutFigure(Bodies[i], BoatSeat(8 + i), Turned + (i ? -10.0 : 10.0), EndAboard)) { Ends.Sails.Add(One); } }
	AHataFighter* Poles = PutPerson(TEXT("长七"), Ends.Hull - Ends.Out * 262.0, Turned, EndPoles, TEXT("ally_choshichi"));
	Poles->Place(Ends.Hull - Ends.Out * 262.0 + FVector(0.0, 0.0, BoatFloor + 6.0), Turned, FVector::ZeroVector);
	if (AActor* Pole = HataAnim::Find(TEXT("boat_pole")) ? nullptr : PutMesh(TEXT("pole"), TEXT("SM_BoatPole_A"), FTransform(FRotator(0.0, 0.0, 0.0), Ends.Hull - Ends.Out * 240.0 - Ends.Aside * 34.0 + FVector(0.0, 0.0, BoatFloor)))) { Ends.Sails.Add(Pole); }

	AHataFighter* Calls = PutPerson(Nun, Plank + Ends.Aside * 20.0, Turned + 180.0 + 20.0, EndReadsOut);
	WillSit(Calls, 0);
	WillSit(PutPerson(TEXT("孙七"), Plank - Ends.Out * 100.0 + Ends.Aside * 25.0, Turned, EndStands, TEXT("toothless")), 6);
	const auto Place = [this, &Start](const TCHAR* Marker) { const AHataMarker* Found = PointCalled(Marker); return Found ? Found->GetActorTransform() : FTransform(Start ? Start->GetActorLocation() : Ends.Landing); };
	if (Profile.HasFlag("flag_met_yoichi")) { WillSit(PutPerson(TEXT("与市"), Plank - Ends.Out * 188.0 + Ends.Aside * 8.0, Turned - 12.0, EndStands), 4); }
	const FTransform Tower = Place(TEXT("孩子"));
	const bool bNamed = Profile.HasFlag("flag_ch1_child_named");
	WillSit(PutPerson(bNamed ? TEXT("寅太") : TEXT("阿豆"), Tower.GetLocation(), Tower.Rotator().Yaw, EndSquats, TEXT("child")), 7);
	if (Profile.HasFlag("flag_met_kahei"))
	{
		const FTransform Bench = Place(TEXT("嘉平"));
		WillSit(PutPerson(TEXT("嘉平"), Bench.GetLocation(), Bench.Rotator().Yaw, EndSits), 3);
	}
	// Those of the row who have nothing to say: on the bank they wait, and they are aboard when the picture comes to the others.
	const TCHAR* const Waits[] = {TEXT("SK_sugino_villager"), TEXT("SK_ferry_folk"), TEXT("SK_lean_soldier")};
	for (int32 i = 0; i < UE_ARRAY_COUNT(Waits); ++i)
	{
		const FVector Row = Plank - Ends.Out * (285.0 + 88.0 * i) + Ends.Aside * (46.0 - 30.0 * (i % 2));
		for (TActorIterator<AHataRoomPerson> It(Player->GetWorld()); It; ++It)
		{
			if (Ranks.Contains(*It) || FVector::Dist2D(It->GetActorLocation(), Row) > 95.0) { continue; }
			It->SetActorHiddenInGame(true);                       // somebody of the map stands in that place
			It->SetActorEnableCollision(false);
		}
		if (AHataRoomPerson* One = PutFigure(Waits[i], Floor(Row), Turned + 6.0 - 9.0 * i, TEXT("soldier_stand"))) { One->Tags.Add(TEXT("waits")); }
	}
	PutMesh(TEXT("dice"), TEXT("SM_Dice_A"), FTransform(FRotator(0.0, 25.0, 0.0), Ends.Pile));
	if (AActor* Dice = Things.FindRef(TEXT("dice")).Get()) { Dice->SetActorHiddenInGame(true); }
}

// Whoever has nothing more to say has gone on board when somebody else goes on.
void UHataFlow::BoardThem(size_t Line)
{
	for (const auto& [Who, Which] : TMap<TWeakObjectPtr<AHataFighter>, int32>(Ends.Seats))
	{
		AHataFighter* One = Who.Get();
		const FString Name = One ? One->DisplayName.ToString() : FString();
		const bool bMore = One && std::any_of(Spoken.begin() + static_cast<std::ptrdiff_t>(Line), Spoken.end(), [&Name](const hata::LineDef* Other) { return HataUnits::ToText(Other->speaker) == Name; });
		if (!One || bMore || Name == Nun) { continue; }
		const double Yaw = Ends.Out.Rotation().Yaw + (Which % 2 ? -14.0 : 14.0);
		One->Place(BoatSeat(Which), Yaw, FVector::ZeroVector);
		Poses.Add(One, EndAboard);
		Ends.Seats.Remove(Who);
		Say(TEXT("goes on board"), Name);
	}
	if (Ends.Seats.Num() == 1)
	{
		// Only she is left on the landing, and those who waited in the row have found a place as well.
		int32 Gone = 0;
		for (const TWeakObjectPtr<AHataRoomPerson>& One : Ranks)
		{
			if (One.IsValid() && One->Tags.Remove(TEXT("waits")) > 0) { One->SetActorHiddenInGame(true); ++Gone; }
		}
		if (AHataRoomPerson* Sat = Gone > 0 ? PutFigure(TEXT("SK_sugino_villager"), BoatSeat(2), Ends.Out.Rotation().Yaw + 14.0, EndAboard) : nullptr) { Ends.Sails.Add(Sat); }
	}
}

void UHataFlow::Rises(const TCHAR* Who)
{
	AHataFighter* One = SomebodyCalled(Who);
	if (!One) { return; }
	Poses.Add(One, EndStands);
	if (Ask != EAsk::Dialogue || Staged >= static_cast<int32>(Spoken.size())) { return; }
	// The picture was made for somebody who sits. As he gets up it changes to one of somebody who stands.
	After(RisesIn, [this, Him = TWeakObjectPtr<AHataFighter>(One)]
	{
		if (Him.IsValid() && Ask == EAsk::Dialogue && SpokenNow < static_cast<int32>(Spoken.size()) && SpeakerHere({Spoken[SpokenNow]}) == Him) { Cut(HataShot::FSubject{Him.Get()}, HataShot::FSubject{Player.Get()}); }
	});
}
void UHataFlow::ChildAnswers()
{
	Rises(TEXT("寅太"));
	Rises(TEXT("阿豆"));
}
void UHataFlow::KaheiRises() { Rises(TEXT("嘉平")); }

// Two dice on a pile of the landing, side by side.
void UHataFlow::DiceLie()
{
	AActor* Dice = Things.FindRef(TEXT("dice")).Get();
	if (!Dice) { return; }
	Dice->SetActorHiddenInGame(false);
	const FVector At = Dice->GetActorLocation();
	LookFrom(At - Ends.Out * 40.0 + Ends.Aside * 14.0 + FVector(0.0, 0.0, 34.0), At - FVector(0.0, 0.0, 3.5), 32.0f);
	bSeenSo = true;
}

// There is a place left as wide as a hand, at the bow.
void UHataFlow::EmptyPlace()
{
	const FVector Seat = BoatSeat(1);
	LookFrom(Seat + Ends.Out * 172.0 + Ends.Aside * 66.0 + FVector(0.0, 0.0, 142.0), Seat - Ends.Out * 40.0 + FVector(0.0, 0.0, 34.0), 54.0f);
	bSeenSo = true;
}

// Whoever sits or stands in the boat is seen from the bow, over those who sit before him: from the bank there is a hull and no face.
void UHataFlow::SeenAboard()
{
	const AHataFighter* One = Staged < static_cast<int32>(Spoken.size()) ? SpeakerHere({Spoken[Staged]}) : nullptr;
	if (!One || Ask != EAsk::Dialogue) { return; }
	const FVector Head = HataShot::HeadOf(*One);
	LookFrom(Head + Ends.Out * 168.0 + Ends.Aside * 58.0 + FVector(0.0, 0.0, 44.0), Head - FVector(0.0, 0.0, 26.0), 44.0f);
	bSeenSo = true;
}

// She nods, and the boat goes out into the fog. He stands there until it cannot be seen any more.
void UHataFlow::BoatGoes()
{
	if (AHataFighter* She = SomebodyCalled(Nun))
	{
		She->Place(Ends.Hull + Ends.Out * 215.0 + FVector(0.0, 0.0, BoatFloor + 16.0), Ends.Out.Rotation().Yaw + 180.0, FVector::ZeroVector);
		Poses.Add(She, EndReadsOut);
	}
	for (AHataFighter* One : People) { if (One && FVector::Dist2D(One->Feet(), Ends.Hull) < BoatHalf + 40.0) { Ends.Sails.Add(One); } }
	Ends.bWide = Ends.bSails = true;
	const FVector Stands = Ends.Landing + Ends.Out * (Ends.Edge - 60.0) + Ends.Aside * 70.0;
	Fight->PutPlayer(Floor(Stands), (Ends.Out - Ends.Aside * 0.1).Rotation().Yaw);
	const FVector Eye = Floor(Stands) - Ends.Out * 330.0 - Ends.Aside * 60.0 + FVector(0.0, 0.0, 176.0);
	LookFrom(Eye, Eye + Ends.Out * 1000.0 - Ends.Aside * 25.0 - FVector(0.0, 0.0, 95.0), 46.0f);
	Say(TEXT("the boat leaves"), FString::Printf(TEXT("%d with it"), Ends.Sails.Num()));
}

void UHataFlow::TheyLookAcross()
{
	Ends.bWide = true;
	const FVector Between = (Player->Feet() + (SomebodyCalled(Alin) ? SomebodyCalled(Alin)->Feet() : Player->Feet())) * 0.5;
	LookFrom(Between - Ends.Out * 360.0 + Ends.Aside * 60.0 + FVector(0.0, 0.0, 158.0), Between + Ends.Out * 900.0 + Ends.Aside * 60.0 + FVector(0.0, 0.0, 92.0), 42.0f);
}

// From the water: what they look at has two faces to show.
void UHataFlow::TheirFaces()
{
	const AHataFighter* She = SomebodyCalled(Alin);
	if (!She || Ask != EAsk::Dialogue) { return; }
	Ends.bWide = true;
	const bool bNearer = Staged < static_cast<int32>(Spoken.size()) && Spoken[Staged]->id != "line_end_ship_02";
	const FVector Between = (Player->Feet() + She->Feet()) * 0.5;
	LookFrom(Between + Ends.Out * (bNearer ? 215.0 : 300.0) + Ends.Aside * (bNearer ? -46.0 : 70.0) + FVector(0.0, 0.0, 142.0), Between + FVector(0.0, 0.0, bNearer ? 126.0 : 116.0), 42.0f);
}

// The two have gone home. The boat still lies on the other side.
void UHataFlow::OnlyTheTwo()
{
	TheyLookAcross();
	for (AHataFighter* One : People) { if (One) { One->SetActorHiddenInGame(true); } }
	Player->SetActorHiddenInGame(true);
}

// ---- At home ----------------------------------------------------------------------------------------------------------------------------------------------------------

// Under that roof nothing comes in but what the yard throws back, and outside it is noon: he would be a shadow beside his own hearth. The fire lights them from one side, the open front from
// the other. How much is right for this map alone, whose exposure is fixed.
void UHataFlow::LightTheHouse(const FVector& Table)
{
	FPiece Hearth;
	const FVector Fire = FindPiece(TEXT("RoomHearth"), Table, Hearth) && FVector::Dist2D(Hearth.Where.GetLocation(), Table) < 400.0 ? Hearth.Where.GetLocation() : Table + FVector(230.0, 0.0, 0.0);
	const FVector Front = FlatWay(Table - Fire, FVector::BackwardVector);
	const auto Lamp = [this](const TCHAR* Key, const FVector& Where, float Candelas, float Kelvin, float Reach)
	{
		APointLight* Light = Player->GetWorld()->SpawnActor<APointLight>(Where, FRotator::ZeroRotator);
		if (!Light) { return; }
		UPointLightComponent* Part = Light->PointLightComponent;
		Part->SetMobility(EComponentMobility::Movable);
		Part->IntensityUnits = ELightUnits::Candelas;
		Part->SetIntensity(Candelas);
		Part->SetUseTemperature(true);
		Part->SetTemperature(Kelvin);
		Part->SetAttenuationRadius(Reach);
		Part->SetSourceRadius(45.0f);
		Part->SetCastShadows(false);
		Things.Add(Key, Light);
	};
	// A lamp close to a wall is a white hole in the wall.
	const auto OffTheWall = [this, &Table](const FVector& Way, double Far, double High)
	{
		const FVector From = Table + FVector(0.0, 0.0, High);
		FHitResult Hit;
		FCollisionQueryParams Passing(SCENE_QUERY_STAT(HataFlowHouse), false, Player.Get());
		const double Free = Player->GetWorld()->LineTraceSingleByChannel(Hit, From, From + Way * (Far + LampFromWall), ECC_Visibility, Passing) ? Hit.Distance - LampFromWall : Far;
		return From + Way * FMath::Clamp(Free, 20.0, Far);
	};
	Lamp(TEXT("light of the hearth"), OffTheWall(-Front, 150.0, HearthHigh), HearthLight, 2900.0f, 620.0f);
	Lamp(TEXT("light of the yard"), OffTheWall(Front, 170.0, 185.0), YardLight, 5600.0f, 520.0f);
}

void UHataFlow::SetTheHome()
{
	const AHataMarker *Start = MarkerOf(EHataMarker::PlayerStart), *Old = PointCalled(*Sakube), *Bowls = PointCalled(TEXT("bowl"), 0);
	const FVector From = Start ? Start->GetActorLocation() : Player->Feet(), Ahead = Start ? Start->GetActorForwardVector() : FVector::ForwardVector, Right = Ahead.RotateAngleAxis(90.0, FVector::UpVector);
	PutPerson(Alin, From - Ahead * 40.0 - Right * 95.0, Ahead.Rotation().Yaw, EndStands);
	const FVector Sits = Old ? Old->GetActorLocation() : From + Ahead * 330.0 + Right * 210.0;
	PutPerson(Sakube, Sits, Old ? Old->GetActorRotation().Yaw : (From - Sits).Rotation().Yaw, EndLegs)->StandInTheWay();
	Fight->LookAtGround();
	if (Bowls)
	{
		LightTheHouse(Bowls->GetActorLocation());
		PutLamp(EHataMarker::Point, Bowls->GetActorLocation());
		if (AActor* Both = MoveMesh(TEXT("bowls"), TEXT("SM_BowlPair_A"), Bowls->GetActorLocation(), 200.0, Bowls->GetActorTransform())) { Both->SetActorHiddenInGame(true); }       // she brings them later
	}

	// What is said on the way needs no key, and comes when he can see who says it. The lines ask for the room, and there is no run that could be in it.
	std::string& Here = Session().Edit().run.roomId;
	const std::string Was = Here;
	Here = Ends.Room;
	Ends.Greeting = hata::SelectScene(Session().Script(), Session().Profile(), LastFor(), GreetsAtHome);
	Here = Was;
	After(EndSettles + 1.2f, [this]
	{
		Ends.bGreeted = true;
		for (const hata::LineDef* Line : Ends.Greeting)
		{
			const FString Who = HataUnits::ToText(Line->speaker);
			Asides.Add({HataUnits::ToText(Line->id), Who, HataUnits::ToText(Line->text), Who == Player->DisplayName.ToString() ? Player.Get() : SpeakerHere({Line}), {}, Line->sound, nullptr, GreetsAtHome});
		}
	});
}

void UHataFlow::TickEnding(float DeltaSeconds)
{
	if (Now != EStage::Ending || Ask != EAsk::None || Screens().Blocking())
	{
		return;                                                       // behind the pause menu everything waits, the boat as well
	}
	if (Ends.bSails)
	{
		Ends.Speed = FMath::Min(SailsFastest, Ends.Speed + SailsGains * DeltaSeconds);
		for (const TWeakObjectPtr<AActor>& Part : Ends.Sails) { if (Part.IsValid()) { Part->AddActorWorldOffset(Ends.Out * (Ends.Speed * DeltaSeconds)); } }
		Ends.Hull += Ends.Out * (Ends.Speed * DeltaSeconds);
	}
	if (Ends.Stays > 0.0f)
	{
		Ends.Stays -= DeltaSeconds;
		if (Ends.Stays <= 0.0f) { Darken(Ends.Fades, [this] { After(0.8f, [this] { TellEnding(); }); }); }
		return;
	}
	if (!Ends.bWalks || Fight->Holding())
	{
		return;
	}
	const FVector Me = Player->Feet();
	const AHataMarker *Bowls = PointCalled(TEXT("bowl"), 0), *Hers = PointCalled(*Alin);
	const auto IsBy = [&Me](const AHataMarker* Marker, double Within) { return Marker && FVector::Dist2D(Marker->GetActorLocation(), Me) < Within; };
	const bool bHersIsThere = Hers && Bowls && FVector::Dist2D(Hers->GetActorLocation(), Bowls->GetActorLocation()) < 400.0;
	const bool bHeard = Ends.bGreeted && Asides.IsEmpty() && AsideFor <= 0.0f;       // whoever runs still hears what they call to him
	if (bHeard && (IsBy(Bowls, AtTheTable) || (bHersIsThere && IsBy(Hers, AtTheTable * 0.8)) || (!Bowls && (IsBy(Hers, AtTheTable) || IsBy(MarkerOf(EHataMarker::Door), AtTheTable)))))
	{
		Ends.bWalks = false;
		Fight->Hold(true);
		ClearSpots();
		Say(TEXT("at the table"));
		Darken(0.6f, [this]
		{
			AsideFor = 0.0f;
			SitDownAtHome();
			After(EndSettles, [this]
			{
				Reveal(1.2f, [] {});
				After(SeesItFirst, [this] { PlayScene(Session().Script(), std::string(hata::EndingScene(hata::EndingStep::Home)).c_str(), [this] { EndingTold(); }, true); });
			});
		});
		return;
	}
	// She goes with him, a little behind.
	AHataFighter* She = SomebodyCalled(Alin);
	if (!She) { return; }
	const FVector Feet = She->Feet();
	const double Apart = FVector::Dist2D(Feet, Me);
	Ends.PathDue -= DeltaSeconds;
	if (Ends.PathDue <= 0.0f)
	{
		Ends.PathDue = 0.35f;
		double MissedBy = 0.0;
		Ends.Path = Apart > SheStarts || (Apart > SheKeeps && !Ends.Path.IsEmpty()) ? Fight->Ground().FindWay(Feet, Me, MissedBy) : TArray<FVector>();
	}
	while (!Ends.Path.IsEmpty() && FVector::Dist2D(Ends.Path[0], Feet) < 30.0) { Ends.Path.RemoveAt(0); }
	const FString* Does = Poses.Find(She);
	if (Ends.Path.IsEmpty() || Apart < SheKeeps)
	{
		Ends.Path.Reset();
		if (!Does || *Does != EndStands) { Poses.Add(She, EndStands); }
		She->Place(Feet, FMath::FixedTurn(static_cast<float>(She->GetActorRotation().Yaw), static_cast<float>((Me - Feet).Rotation().Yaw), 200.0f * DeltaSeconds), FVector::ZeroVector);
		return;
	}
	const double Speed = FMath::Min(SheWalks, 110.0 + (Apart - SheKeeps) * 1.6);
	const FVector Step = (Ends.Path[0] - Feet).GetClampedToMaxSize(Speed * DeltaSeconds);
	if (!Does || *Does != EndWalks) { Poses.Add(She, EndWalks); }
	She->Place(Floor(Feet + Step), FMath::FixedTurn(static_cast<float>(She->GetActorRotation().Yaw), static_cast<float>(Step.Rotation().Yaw), 420.0f * DeltaSeconds), DeltaSeconds > 0.0f ? Step / DeltaSeconds : FVector::ZeroVector);
}

// He on one side of the low table, she on the other. Where she sits says her marker, if it lies there.
void UHataFlow::SitDownAtHome()
{
	const AHataMarker *Bowls = PointCalled(TEXT("bowl"), 0), *Hers = PointCalled(*Alin);
	const FVector Table = Bowls ? Bowls->GetActorLocation() : Player->Feet() + Player->GetActorForwardVector() * 90.0;
	const bool bHers = Hers && FVector::Dist2D(Hers->GetActorLocation(), Table) < 260.0;
	const FVector Wanted = bHers ? FlatWay(Table - Hers->GetActorLocation(), FVector::ForwardVector) : FlatWay(Player->Feet() - Table, FVector::BackwardVector);
	const UWorld* Map = Player->GetWorld();
	FCollisionQueryParams Passing(SCENE_QUERY_STAT(HataFlowHome), false, Player.Get());
	for (const AHataFighter* One : People) { Passing.AddIgnoredActor(One); }
	const auto Free = [&](const FVector& Way) { return !Map->OverlapBlockingTestByChannel(Floor(Table + Way * 92.0) + FVector(0.0, 0.0, 95.0), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(30.0f), Passing); };
	FVector Side = Wanted;
	for (const double Turn : {0.0, 90.0, -90.0, 180.0, 45.0, -45.0})
	{
		const FVector Way = Wanted.RotateAngleAxis(Turn, FVector::UpVector);
		if (Free(Way) && (bHers || Free(-Way)))
		{
			Side = Way;
			break;
		}
	}
	Ends.bSeated = true;
	Fight->PutPlayer(Floor(Table + Side * 92.0), Side.Rotation().Yaw + 180.0);
	Player->Visual->Kneels(true, true);
	PutPerson(Alin, bHers ? Hers->GetActorLocation() : Table - Side * 92.0, bHers ? (Table - Hers->GetActorLocation()).Rotation().Yaw : Side.Rotation().Yaw, EndKneels);
}

// One bowl, and another. Over his shoulder one of them would be hidden behind his arm. So the picture comes close while she counts them, from beside the table, where nobody sits.
void UHataFlow::BowlsOnTheTable()
{
	AActor* Both = Things.FindRef(TEXT("bowls")).Get();
	if (!Both) { return; }
	Both->SetActorHiddenInGame(false);
	Say(TEXT("two bowls"));
	const FVector Bowls = Both->GetComponentsBoundingBox(true).GetCenter(), Hers = SomebodyCalled(Alin) ? SomebodyCalled(Alin)->Feet() : Player->Feet();
	const FVector Across = FlatWay(Hers - Player->Feet(), FVector::ForwardVector);
	const UWorld* Map = Player->GetWorld();
	FCollisionQueryParams Passing(SCENE_QUERY_STAT(HataFlowBowls), true, Both);
	for (const double Turn : {-125.0, 125.0, -90.0, 90.0, -55.0, 55.0})
	{
		const FVector Eye = Bowls + Across.RotateAngleAxis(Turn, FVector::UpVector) * 88.0 + FVector(0.0, 0.0, 58.0);
		FHitResult Hit;
		if (Map->SweepSingleByChannel(Hit, Eye, Bowls + FVector(0.0, 0.0, 8.0), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(6.0f), Passing)) { continue; }
		Ends.bWide = true;
		LookFrom(Eye, Bowls - FVector(0.0, 0.0, 14.0), 42.0f);           // above the text
		return;
	}
}
