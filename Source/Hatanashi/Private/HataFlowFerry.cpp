// A room in which somebody has to stay behind: who waits for the boat, who is told to stay, the boat itself, and where the two are found when the
// bank has become quiet. Who they are and what they say stands in the data, where they stand in the map; no chapter and nobody's name is in here.
#include "HataFlow.h"
#include "HataArena.h"
#include "HataBodies.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataFlowShot.h"
#include "HataRoomPerson.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	const TCHAR* const PoleMesh = TEXT("BambooSpear");
	const TCHAR* const FerryMesh = TEXT("FerryBoat");         // the thing that leaves with those who sit in it
	const TCHAR* const StepsAboard = TEXT("board");              // mechanicStates of theirs, see "states" in Content/Data/bodies
	const TCHAR* const SitsAboard = TEXT("aboard");
	const TCHAR* const LiesThere = TEXT("gone");                 // and of the two when nothing more is to be heard from them
	constexpr double MovesUp = 120.0;                            // cm a second: everybody goes one place forward
	constexpr float BoardsFor = 0.8f;                            // seconds from the landing to his seat
	constexpr float GoesAhead = 0.45f;                           // of the time one of them needs: then the first goes up to the boat
	constexpr double SeatApart = 58.0, SeatAside = 20.0;         // two sit side by side, nearly
	constexpr double GivesWay = 85.0;                            // whoever comes so near makes him step aside
	constexpr double BoatFastest = 95.0, BoatGains = 22.0;       // cm a second, and a second more
	constexpr double BoatSeen = 6000.0;                          // so far it is followed
	constexpr double KneelsBesideHim = 118.0;
	constexpr double HisStake = 800.0;                           // a thing that is talked about so near to the boat is the stake it was tied to

	bool FerryPoint(const std::vector<hata::PointDef>& Points, const char* Id, int Order, double Level, FVector& Out)
	{
		const auto Found = std::find_if(Points.begin(), Points.end(), [&](const hata::PointDef& Point) { return Point.id == Id && Point.order == Order; });
		if (Found == Points.end()) { return false; }
		Out = HataUnits::ToWorld(Found->at, Level);
		return true;
	}

	double FerryYaw(const std::vector<hata::PointDef>& Points, const char* Id, int Order)
	{
		const auto Found = std::find_if(Points.begin(), Points.end(), [&](const hata::PointDef& Point) { return Point.id == Id && Point.order == Order; });
		return Found == Points.end() ? 0.0 : HataUnits::ToRotation(Found->facing).Yaw;
	}
}

bool UHataFlow::AtFerry() const
{
	const hata::RoomDef* Room = Now == EStage::Room && Fight.IsValid() ? Session().CurrentRoom() : nullptr;
	return Room && Room->encounter.kind == hata::EncounterKind::Rearguard;
}

FVector UHataFlow::Floor(const FVector& Where, const AActor* Only) const
{
	FHitResult Hit;
	FCollisionQueryParams Passing(SCENE_QUERY_STAT(HataFlowFloor), false, Player.Get());
	const FVector Up(0.0, 0.0, 130.0), Down(0.0, 0.0, 300.0);
	bool bMet = Only ? const_cast<AActor*>(Only)->ActorLineTraceSingle(Hit, Where + Up, Where - Down, ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(HataFlowDeck), true))
		: Player->GetWorld()->LineTraceSingleByChannel(Hit, Where + Up, Where - Down, ECC_Pawn, Passing);
	for (int32 Over = 0; !Only && bMet && Over < 6 && (Hit.bStartPenetrating || Cast<AHataRoomPerson>(Hit.GetActor()) || Cast<APawn>(Hit.GetActor())); ++Over)
	{
		// Nobody stands on somebody's head, and nobody in the air where one of the walls begins that nobody sees.
		if (Hit.bStartPenetrating && Hit.GetComponent()) { Passing.AddIgnoredComponent(Hit.GetComponent()); } else { Passing.AddIgnoredActor(Hit.GetActor()); }
		bMet = Player->GetWorld()->LineTraceSingleByChannel(Hit, Where + Up, Where - Down, ECC_Pawn, Passing);
	}
	return bMet ? FVector(Where.X, Where.Y, Hit.ImpactPoint.Z) : Where;
}

// Everybody who is there when the picture comes: the two at their posts, the others in a row, in the order in which the script lets them board.
void UHataFlow::PrepareFerry(bool bWon)
{
	Boat.Reset();
	Queue.Reset();
	Aboard.Reset();
	AtStake.Reset();
	BoatSpeed = BoatWay = 0.0;
	bBoatLeaves = bLeftFirst = false;
	if (!AtFerry())
	{
		return;
	}
	const std::vector<hata::PointDef>& Points = Fight->GoalPoints();
	const double Level = Player->Feet().Z;
	FVector Landing;
	if (!FerryPoint(Points, "boat", 0, Level, Landing))
	{
		return;
	}
	BoatAt = Landing;
	UWorld* Map = Player->GetWorld();
	FPiece Lies;
	if (FindPiece(FerryMesh, Landing, Lies) && FVector::Dist2D(Lies.Where.GetLocation(), Landing) < HisStake)
	{
		if (AActor* Hull = TakeOut(Lies)) { Boat.Add(Hull); }
	}
	if (!Boat.IsEmpty())
	{
		const FBox Hull = Boat[0]->GetComponentsBoundingBox(true).ExpandBy(FVector(60.0, 60.0, 200.0));
		TArray<FVector> Poling;
		for (TActorIterator<AHataRoomPerson> It(Map); It; ++It) { if (Hull.IsInside(It->GetActorLocation())) { Boat.Add(*It); Poling.Add(It->GetActorLocation()); } }
		for (const FVector& Man : Poling)
		{
			FPiece Pole;                                         // it stands in his hands, but belongs to the map
			if (FindPiece(PoleMesh, Man, Pole) && FVector::Dist2D(Pole.Where.GetLocation(), Man) < 90.0) { if (AActor* His = TakeOut(Pole)) { Boat.Add(His); } }
		}
	}
	if (bWon)
	{
		HideBoat();                                              // it has left before the game was closed
		if (!Session().Cleared(Session().Profile().run.chapterId)) { LayThemDown(false); }
		return;
	}
	if (!Fight->Goal() || !Fight->GoalState().running)
	{
		return;                                                  // the map lacks something, and it is a fight like any other
	}
	const std::vector<std::string>& Men = Fight->Goal()->men;
	for (size_t i = 0; i < Men.size(); ++i)
	{
		FVector Post;
		AHataFighter* Body = Fight->Ready(Men[i]);
		if (Body && FerryPoint(Points, "post", static_cast<int>(i), Level, Post))
		{
			Body->Place(Floor(Post), FerryYaw(Points, "post", static_cast<int>(i)), FVector::ZeroVector);
			Body->SetActorHiddenInGame(false);
			People.Add(Body);
		}
	}
	std::vector<const hata::LineDef*> Says;
	for (const hata::LineDef& Line : Session().Script())
	{
		if (Line.scene == "encounter_boarded" && !Line.repeatable && std::find(Line.roomIds.begin(), Line.roomIds.end(), Session().Profile().run.roomId) != Line.roomIds.end()) { Says.push_back(&Line); }
	}
	std::stable_sort(Says.begin(), Says.end(), [](const hata::LineDef* A, const hata::LineDef* B) { return A->priority > B->priority; });
	for (int32 i = 0; i < Fight->Goal()->need; ++i)
	{
		FVector Place;
		if (static_cast<size_t>(i) >= Says.size() || !FerryPoint(Points, "queue", i, Level, Place)) { break; }
		const double Yaw = FerryYaw(Points, "queue", i);
		Place = Floor(Place);
		Queue.Add({MakePerson(Place, Yaw, HataUnits::ToText(Says[static_cast<size_t>(i)]->speaker)), Yaw});
		Places.Add(Place);
	}
}

// What stands over the key at the boat: first who stays, and when somebody does, that he goes himself. In between, and before, nothing.
void UHataFlow::AskAtTheBoat()
{
	const hata::EncounterState& State = Fight->GoalState();
	// From the first moment on, also while they still talk about it: the clock runs, and the enemies are there.
	const FString Wanted = !AtFerry() || bOver || !Fight->Goal() || !State.running ? FString() : State.asks ? FString(TEXT("谁留下")) : State.mayLeave ? FString(TEXT("上船")) : FString();
	const int32 There = Usable.IndexOfByPredicate([](const FSpot& Spot) { return Spot.Kind == EHataMarker::Point && Spot.Point == INDEX_NONE; });
	if (There == INDEX_NONE ? Wanted.IsEmpty() : Usable[There].Prompt == Wanted)
	{
		return;
	}
	ClearSpots();                                                // nothing else can be used while this goes on
	if (Wanted.IsEmpty())
	{
		return;
	}
	const auto Place = std::find_if(Fight->GoalPoints().begin(), Fight->GoalPoints().end(), [](const hata::PointDef& Point) { return Point.id == "boat"; });
	const bool bAsks = State.asks;
	Usable.Add({EHataMarker::Point, TEXT("boat"), Wanted, BoatAt, Place->radius * HataUnits::CmPerMetre, true, INDEX_NONE, [this, bAsks]
	{
		if (bAsks) { Fight->Order(); } else { Fight->Leave(); }
	}});
	if (bAsks) { PutLamp(EHataMarker::Point, BoatAt); }          // the light calls him to the boat only as long as it is his men he sends
	Say(TEXT("asks"), Wanted);
}

// He has given the order, or they have not waited for it. From the next step on the two at the posts belong to the fight, the very bodies that stood there.
void UHataFlow::TheyStay()
{
	for (const std::string& Man : Fight->Goal()->men)
	{
		if (AHataFighter* Body = Fight->Ready(Man)) { People.Remove(Body); }
	}
}

FVector UHataFlow::SeatOf(int32 Which) const
{
	const AActor* Hull = Boat.IsEmpty() ? nullptr : Boat[0].Get();
	if (!Hull) { return BoatAt; }
	const FVector Along = Hull->GetActorForwardVector().GetSafeNormal2D(), Across = FVector::CrossProduct(FVector::UpVector, Along);
	const FVector Seat = Hull->GetActorLocation() + Along * (SeatApart * (Which - 2.5)) + Across * (Which % 2 ? SeatAside : -SeatAside);
	return Floor(Seat, Hull);
}

// The last place on the landing before one steps over into the boat.
FVector UHataFlow::EdgeAt(const FVector& Seat) const
{
	FVector Edge = Floor(BoatAt);
	const double Level = Edge.Z;
	for (double Part = 0.1; Part < 1.0; Part += 0.1)
	{
		const FVector Further = Floor(FMath::Lerp(BoatAt, Seat, Part));
		if (FMath::Abs(Further.Z - Level) > 12.0) { break; }
		Edge = Further;
	}
	return Edge;
}

void UHataFlow::OneBoards(int32 Count)
{
	if (Queue.IsEmpty())
	{
		return;
	}
	FWaits One = Queue[0];
	Queue.RemoveAt(0);
	if (AHataFighter* Body = One.Body.Get())
	{
		One.From = Body->Feet();
		One.Seat = Count - 1;
		One.Age = 0.0f;
		Aboard.Add(One);
	}
}

void UHataFlow::HideBoat()
{
	for (const TWeakObjectPtr<AActor>& Part : Boat)
	{
		if (Part.IsValid()) { Part->SetActorHiddenInGame(true); Part->SetActorEnableCollision(false); }
	}
	for (const TArray<FWaits>* All : {&Queue, &Aboard})
	{
		for (const FWaits& One : *All) { if (One.Body.IsValid()) { One.Body->SetActorHiddenInGame(true); } }
	}
	Boat.Reset();
	Queue.Reset();
	Aboard.Reset();
	bBoatLeaves = false;
}

void UHataFlow::TickFerry(float DeltaSeconds)
{
	if (Queue.IsEmpty() && Aboard.IsEmpty() && !bBoatLeaves)
	{
		return;
	}
	const bool bStands = Fight->Holding() || Ask == EAsk::Pause || Screens().Blocking();
	const float Seconds = bStands ? 0.0f : DeltaSeconds;
	const auto Show = [&](AHataFighter& Body, const FVector& Feet, double Yaw, const FString& State)
	{
		const FVector Before = Body.Feet();
		Body.Place(Feet, Yaw, Seconds > 0.0f ? (Feet - Before) / Seconds : FVector::ZeroVector);
		hata::Fighter Looks = Standing;
		Looks.position = HataUnits::ToCore(Feet);
		Looks.facing = HataUnits::ToFacing(FRotator(0.0, Yaw, 0.0));
		Body.Show(Looks, State, 0.0f);
	};
	// One after the other goes a place forward. As long as an enemy stands at the boat nobody goes on, as the rules have it.
	const float Progress = Fight->Goal() && Fight->GoalState().running && !Fight->GoalState().asks ? Fight->GoalState().progress : 0.0f;
	for (int32 i = 0; i < Queue.Num(); ++i)
	{
		AHataFighter* Body = Queue[i].Body.Get();
		if (!Body) { continue; }
		const bool bNext = i == 0 && Progress > GoesAhead;
		FVector Aim = bNext ? EdgeAt(SeatOf(Aboard.Num())) : Places.IsValidIndex(i) ? Places[i] : Body->Feet();
		const FVector Feet = Body->Feet();
		for (const hata::Fighter& F : Fight->World()->Fighters())
		{
			const FVector Other = Fight->FeetOf(F.id), Apart = (Aim - Other) * FVector(1.0, 1.0, 0.0);
			if (hata::InFight(F) && Apart.Size() < GivesWay) { Aim = Other + Apart.GetSafeNormal(1.0e-4, FVector::RightVector) * GivesWay; }
		}
		const FVector Way = (Aim - Feet) * FVector(1.0, 1.0, 0.0);
		const bool bGoes = Way.Size() > 4.0 && Seconds > 0.0f;
		const FVector To = bGoes ? Floor(Feet + Way.GetClampedToMaxSize(MovesUp * Seconds)) : Feet;
		const double Yaw = Way.Size() > 25.0 ? Way.Rotation().Yaw : Queue[i].Yaw;
		Show(*Body, To, FMath::FixedTurn(static_cast<float>(Body->GetActorRotation().Yaw), static_cast<float>(Yaw), 360.0f * Seconds), FString());
	}
	if (bBoatLeaves)
	{
		BoatSpeed = FMath::Min(BoatFastest, BoatSpeed + BoatGains * Seconds);
		const FVector Drift = BoatOut * (BoatSpeed * Seconds);
		BoatWay += Drift.Size();
		for (const TWeakObjectPtr<AActor>& Part : Boat) { if (Part.IsValid()) { Part->AddActorWorldOffset(Drift); } }
	}
	for (FWaits& One : Aboard)
	{
		AHataFighter* Body = One.Body.Get();
		if (!Body) { continue; }
		One.Age += Seconds;
		const float Part = FMath::Clamp(One.Age / BoardsFor, 0.0f, 1.0f);
		const FVector Seat = SeatOf(One.Seat);
		const FVector Feet = FMath::Lerp(One.From, Seat, static_cast<double>(FMath::SmoothStep(0.0f, 1.0f, Part)));
		const double Yaw = Part < 1.0f ? (Seat - One.From).Rotation().Yaw : BoatOut.Rotation().Yaw;
		Show(*Body, Feet, FMath::FixedTurn(static_cast<float>(Body->GetActorRotation().Yaw), static_cast<float>(Yaw), 240.0f * Seconds), Part < 1.0f ? StepsAboard : SitsAboard);
		if (Boat.IsEmpty() && Part >= 1.0f) { Body->SetActorHiddenInGame(true); }        // a place without a boat: he is simply away
	}
	if (BoatWay > BoatSeen) { HideBoat(); }
}

void UHataFlow::BoatLeaves()
{
	const AHataMarker* In = MarkerOf(EHataMarker::PlayerStart);
	BoatOut = ((BoatAt - (In ? In->GetActorLocation() : Player->Feet())) * FVector(1.0, 1.0, 0.0)).GetSafeNormal(1.0e-4, FVector::ForwardVector);
	bBoatLeaves = !Boat.IsEmpty();
}

// ---- When the bank is quiet -------------------------------------------------------------------------------------------------------------

// The two, where the talk finds them: one leans against the stake the boat was tied to, the other lies beside him. They are not the bodies of the fight,
// so the room looks the same to somebody who comes back to it after the game was closed. While the picture is black.
void UHataFlow::LayThemDown(bool bHeroToo)
{
	const hata::RoomDef* Room = Session().CurrentRoom();
	if (!Room || !AtStake.IsEmpty())
	{
		return;
	}
	const AHataMarker* Stake = nullptr;
	for (const AHataMarker* Marker : Markers)
	{
		const auto Away = [this](const AHataMarker* One) { return FVector::Dist2D(One->GetActorLocation(), BoatAt); };
		if (Marker && Marker->Kind == EHataMarker::Look && Away(Marker) < (Stake ? Away(Stake) : HisStake)) { Stake = Marker; }
	}
	FVector Post = BoatAt;
	FerryPoint(Fight->GoalPoints(), "post", static_cast<int>(Room->encounter.men.size()) - 1, Player->Feet().Z, Post);
	const FVector At = Stake ? Stake->GetActorLocation() * FVector(1.0, 1.0, 0.0) + FVector(0.0, 0.0, Post.Z) : Post;
	const AHataMarker* In = MarkerOf(EHataMarker::PlayerStart);
	const FVector Inland = (((In ? In->GetActorLocation() : Player->Feet()) - At) * FVector(1.0, 1.0, 0.0)).GetSafeNormal(1.0e-4, FVector::ForwardVector);
	const std::vector<const hata::LineDef*> Talk = hata::SelectScene(Session().Script(), Session().Profile(), Session().Profile().lastRun, "room");
	for (size_t i = 0; i < Room->encounter.men.size(); ++i)
	{
		const hata::EnemyDef* Man = Session().FindEnemy(Room->encounter.men[i]);
		const FString Who = Man ? HataUnits::ToText(Man->displayName) : FString();
		// The first has his back to the wood. The next one fell towards him, face down.
		const FVector Side = Inland.RotateAngleAxis(78.0 * static_cast<double>(i), FVector::UpVector);
		const FVector Feet = Floor(At + (i == 0 ? Inland * 42.0 : Side * 195.0));
		const double Yaw = i == 0 ? Inland.Rotation().Yaw : (At + Inland * 60.0 - Feet).Rotation().Yaw;
		AHataFighter* Body = MakePerson(Feet, Yaw, Who);
		Body->Place(Feet, Yaw, FVector::ZeroVector);
		People.Add(Body);
		const bool bSpeaks = !bTold && std::any_of(Talk.begin(), Talk.end(), [&](const hata::LineDef* Line) { return HataUnits::ToText(Line->speaker) == Who; });
		AtStake.Add({Body, bSpeaks});
	}
	if (bHeroToo)
	{
		for (const double Turn : {-22.0, 0.0, 22.0, -45.0, 45.0, -70.0})
		{
			double MissedBy = 0.0;
			const FVector Place = Floor(At + Inland.RotateAngleAxis(Turn, FVector::UpVector) * 42.0 + Inland.RotateAngleAxis(Turn, FVector::UpVector) * KneelsBesideHim);
			Fight->Ground().FindWay(Player->Feet(), Place, MissedBy);
			if (MissedBy < 45.0)
			{
				Fight->PutPlayer(Place, (At - Place).Rotation().Yaw);
				Player->Visual->Kneels(true, true);          // nobody stands before a dying man with a hand on his hip
				break;
			}
		}
	}
	Fight->LookAtGround();
	Say(TEXT("at the stake"), FString::Printf(TEXT("%d, he stands %.0f cm away"), AtStake.Num(), FVector::Dist2D(Player->Feet(), At)));
}

// Whoever lies on his face shows how his sandals are tied.
void UHataFlow::SeesHisSandals()
{
	const AHataFighter* Lies = AtStake.Num() > 1 ? AtStake[1].Body.Get() : nullptr;
	if (!Lies) { return; }
	const FVector Trunk = Lies->Visual->Trunk(), Head = HataShot::HeadOf(*Lies), Feet = Floor(Trunk + (Trunk - Head).GetSafeNormal2D() * 78.0) + FVector(0.0, 0.0, 8.0), Down = (Feet - Head).GetSafeNormal2D();
	const FVector Side = Down.RotateAngleAxis(90.0, FVector::UpVector) * ((Player->Feet() - Feet | Down.RotateAngleAxis(90.0, FVector::UpVector)) > 0.0 ? 1.0 : -1.0);
	LookFrom(Feet + Down * 125.0 + Side * 70.0 + FVector(0.0, 0.0, 78.0), Feet - Down * 30.0 - FVector(0.0, 0.0, 14.0), 46.0f);
	bSeenSo = true;
}

// And the first one what he has in his fist.
void UHataFlow::SeesHisHand()
{
	if (AtStake.IsEmpty() || !AtStake[0].Body.IsValid()) { return; }
	HataShot::FSubject Him{AtStake[0].Body.Get()};
	Him.bFace = true;
	bSeenSo = Cut(Him, Him);
}

// Up to his last word in this talk he is there. Then, and for whoever comes back later, he is not.
FString UHataFlow::StateAtStake(const AHataFighter* Person) const
{
	const FFallen* His = AtStake.FindByPredicate([Person](const FFallen& One) { return One.Body == Person; });
	if (!His) { return FString(); }
	const bool bTalk = Ask == EAsk::Dialogue && !Spoken.empty();
	const bool bMore = bTalk ? std::any_of(Spoken.begin() + FMath::Clamp(SpokenNow, 0, static_cast<int32>(Spoken.size())), Spoken.end(), [&](const hata::LineDef* Line) { return SpeakerHere({Line}) == Person; }) : His->bSpeaks && !bTold;
	return bMore ? FString() : FString(LiesThere);
}

// He went on board before the others. What is said then is said over black; when the picture comes back he has waded ashore, and nobody else stands there.
void UHataFlow::LeavesThem()
{
	bDark = true;
	Asides.Reset();
	AsideFor = 0.0f;
	Screens().ShowSaid(FString(), FString(), 0.0f);
	const std::vector<const hata::LineDef*> Said = LeftWords;
	LeftWords.clear();
	Screens().Fade(true, 0.45f, Answered([this, Said]
	{
		Fight->Hold(true);
		Fight->ClearField();
		HideBoat();
		if (!Session().Cleared(Session().Profile().run.chapterId)) { LayThemDown(true); }
		const auto Ashore = [this]
		{
			Ask = EAsk::None;
			Spoken.clear();
			After(1.0f, [this]
			{
				Fight->Hold(false);
				Reveal(1.4f, [] {});
				AfterFight();
			});
		};
		if (Said.empty()) { Ashore(); return; }
		Say(TEXT("scene"), FString::Printf(TEXT("encounter_left %s %d lines"), *HataUnits::ToText(Said.front()->id), static_cast<int32>(Said.size())));
		Spoken = Said;
		SpokenNow = 0;
		TellFrom(0, Ashore);
	}));
}

// All of them are on board and the last enemy has fallen: between two pictures the two have sunk down.
void UHataFlow::FindsThem()
{
	bDark = true;
	Screens().Fade(true, 0.7f, Answered([this]
	{
		Fight->Hold(true);
		Fight->ClearField();
		HideBoat();
		LayThemDown(true);
		After(1.0f, [this]
		{
			Fight->Hold(false);
			Reveal(1.4f, [] {});
			AfterFight();
		});
	}));
}
