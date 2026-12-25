// Where people stand and sit, when they come and when they go, because of what is said. Who does it stands in the data: the lines themselves, the
// "story" of a chapter and the writings. No chapter and nobody's name is in here.
#include "HataFlow.h"
#include "HataArena.h"
#include "HataBodies.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataFlowShot.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "StaticMeshComponentLODInfo.h"
#include "StaticMeshResources.h"
#include "EngineUtils.h"

namespace
{
	constexpr double HandOnHand = 95.0;                          // cm between two who write together
	constexpr double TalkApart = 230.0;                          // and between two who have fought and talk now
	constexpr double RunsAway = 330.0;                           // cm a second
	constexpr double FarOff = 800.0;                             // somebody who has gone, seen past the one who has stayed
	constexpr double OwnLamp = 250.0;                            // as far as this from where he sits it is his lamp
	constexpr double TurnsToHis = 84.0;                          // degrees to his left: there he looks who turns round from his work (ART.md)
	constexpr double BrushAhead = 37.0;                          // before the one who writes on his knees ...
	constexpr double LeastTable = 18.0, MostTable = 50.0;        // ... and so high a table can be for it, the brush meets the paper at 32

	// He kneels down and takes the brush. As long as his body cannot do that he stays as he is.
	template <class TVisual>
	void LetHimWrite(TVisual& Visual, bool bOn)
	{
		if constexpr (requires { Visual.Writes(bOn); }) { Visual.Writes(bOn); }
	}
}

// ---- After a boss --------------------------------------------------------------------------------------------------------------------------

void UHataFlow::PrepareVisitors()
{
	for (const hata::LineDef* Line : hata::SelectScene(Session().Script(), Session().Profile(), Session().Profile().lastRun, "boss_defeat"))
	{
		const FString Who = HataUnits::ToText(Line->speaker);
		if (WalksUp(Who) && !Visitors.Contains(Who) && !SpeakerHere({Line}))
		{
			AHataFighter* Body = MakePerson(Player->Feet() - FVector(0.0, 0.0, 2000.0), 0.0, Who);
			Body->SetActorHiddenInGame(true);
			Visitors.Add(Who, Body);
		}
	}
}

FString UHataFlow::HandIn(const std::vector<const hata::LineDef*>& Talk) const
{
	for (const hata::LineDef* Line : Talk)
	{
		const hata::WritingDef* What = Line->write.empty() ? nullptr : Session().Strokes().Writing(Line->write);
		if (What && !What->hand.empty() && BossCalled(HataUnits::ToText(What->hand))) { return HataUnits::ToText(What->hand); }
	}
	return FString();
}

void UHataFlow::TellAtHerSide(TFunction<void()> Then)
{
	const hata::Profile& Profile = Session().Profile();
	const FString Hand = Session().Noted(UHataSession::ENote::VictoryDue) ? HandIn(hata::SelectScene(Session().Script(), Profile, Profile.lastRun, "boss_defeat")) : FString();
	const AHataFighter* Leads = Hand.IsEmpty() ? nullptr : BossCalled(Hand);
	if (!Leads && Session().Noted(UHataSession::ENote::VictoryDue) && Fight->World()->Field() && !Fight->MenOfTheField().IsEmpty())
	{
		Screens().Fade(true, 0.6f, Answered([this, Then = MoveTemp(Then)]
		{
			SetTheEnd();
			After(0.35f, [this, Then]
			{
				Screens().Fade(false, 1.0f, [] {});
				TellVictory(Then);
			});
		}));
		return;
	}
	if (!Leads)
	{
		Fight->StepBack(Fight->BossAtTheEnd(), TalkApart);         // the last blow leaves the two closer than people talk
		TellVictory(MoveTemp(Then));
		return;
	}
	Screens().Fade(true, 0.6f, Answered([this, Id = Leads->CoreId, Then = MoveTemp(Then)]
	{
		Fight->Calm(true);                                         // whoever lets his hand be led has no sword in it
		const bool bRoom = Fight->Gather(Id, HandOnHand);
		if (!bRoom) { Fight->StepBack(Id, HandOnHand); }           // he may be too far away then, but nobody is stuck in anybody
		Say(TEXT("beside her"), FString::Printf(TEXT("%.0f cm%s"), FVector::Dist2D(Fight->FeetOf(Id), Fight->FeetOf(Player->CoreId)), bRoom ? TEXT("") : TEXT(", no room beside the other one")));
		After(0.35f, [this, Then]
		{
			Screens().Fade(false, 1.0f, [] {});
			TellVictory(Then);
		});
	}));
}

void UHataFlow::LetGo(size_t Line)
{
	const FString Hand = Now == EStage::Room ? HandIn(Spoken) : FString();
	if (Hand.IsEmpty() || HataUnits::ToText(Spoken[Line]->speaker) != Hand)
	{
		return;
	}
	const bool bMore = std::any_of(Spoken.begin() + Line + 1, Spoken.end(), [&Hand](const hata::LineDef* One) { return HataUnits::ToText(One->speaker) == Hand; });
	if (const AHataFighter* Leads = bMore ? nullptr : BossCalled(Hand))
	{
		Fight->LastWords(Leads->CoreId, false);
		Say(TEXT("lets go"), Hand);
	}
}

// With one visitor nothing changes: he stays until the picture goes black. When there are more, the first who has said everything is far away as
// soon as another one goes on, and after that nobody waits any more.
void UHataFlow::SeeOff(size_t Line)
{
	if (Now != EStage::Room || !bOver)
	{
		return;
	}
	const AHataFighter* Speaker = SpeakerHere({Spoken[Line]});
	TArray<AHataFighter*> Done;
	int32 Stay = 0;
	bool bOther = false;
	for (AHataFighter* Person : People)
	{
		if (!Person || Person->IsHidden() || !WalksUp(Person->DisplayName.ToString())) { continue; }
		const bool bMore = std::any_of(Spoken.begin() + Line, Spoken.end(), [&](const hata::LineDef* One) { return SpeakerHere({One}) == Person; });
		if (bMore) { ++Stay; } else { Done.Add(Person); }
		bOther |= Person == Speaker;
	}
	if (Done.IsEmpty() || (Stay == 0 && !bOneHasLeft) || (Stay > 0 && !bOther) || (Stay > 0 && bOneHasLeft))
	{
		return;
	}
	bOneHasLeft = true;
	for (AHataFighter* Person : Done)
	{
		const AHataMarker* Out = Stay > 0 ? NearestDoor(Player->Feet(), true) : nullptr;
		double MissedBy = 0.0;
		const TArray<FVector> Way = Out ? Fight->Ground().FindWay(Person->Feet(), Out->GetActorLocation(), MissedBy) : TArray<FVector>();
		int32 Seen = 0;
		while (Way.IsValidIndex(Seen + 1) && FVector::Dist2D(Way[Seen], Player->Feet()) < FarOff) { ++Seen; }
		Say(TEXT("goes"), Person->DisplayName.ToString());
		SeenOff.AddUnique(Person);
		if (Seen > 0)
		{
			Person->Place(Way[Seen], (Way[Seen] - Way[Seen - 1]).Rotation().Yaw, FVector::ZeroVector);
		}
		else
		{
			Person->SetActorHiddenInGame(true);
			Person->SetActorEnableCollision(false);
		}
	}
}

void UHataFlow::LeaveHimAlone(const std::vector<const hata::LineDef*>& Talk)
{
	TArray<FString> Came;
	for (const hata::LineDef* Line : Talk)
	{
		const FString Who = HataUnits::ToText(Line->speaker);
		if (WalksUp(Who)) { Came.AddUnique(PersonOf(Who)); }
	}
	if (Now != EStage::Room || !bOver || Came.Num() < 2)
	{
		return;
	}
	for (AHataFighter* Person : People)
	{
		if (Person && WalksUp(Person->DisplayName.ToString()))
		{
			SeenOff.AddUnique(Person);
			Person->SetActorHiddenInGame(true);
			Person->SetActorEnableCollision(false);
		}
	}
}

// ---- Who runs away ---------------------------------------------------------------------------------------------------------------------------

const AHataMarker* UHataFlow::NearestDoor(const FVector& From, bool bFarthest) const
{
	const AHataMarker* Best = nullptr;
	const auto Away = [&From](const AHataMarker* Marker) { return FVector::Dist2D(Marker->GetActorLocation(), From); };
	for (const AHataMarker* Marker : Markers)
	{
		// A room without a way on has at least the one by which he came.
		if (Marker && (Marker->Kind == EHataMarker::Door || (bFarthest && Marker->Kind == EHataMarker::PlayerStart)) && (!Best || (Away(Marker) > Away(Best)) == bFarthest)) { Best = Marker; }
	}
	return Best;
}

void UHataFlow::SendAway(AHataFighter& Who, const FVector& There, double Speed, const TCHAR* State)
{
	double MissedBy = 0.0;
	Who.StandInTheWay(false);
	Fight->LookAtGround();
	const TArray<FVector> Way = Fight->Ground().FindWay(Who.Feet(), There, MissedBy);
	People.Remove(&Who);
	Walkers.Add({&Who, Way, 0, 0.0f, Speed, State, false});
}

void UHataFlow::RunAway(const std::vector<const hata::LineDef*>& Talk, size_t Before)
{
	if (Now != EStage::Room)
	{
		return;
	}
	for (size_t i = 0; i < FMath::Min(Before, Talk.size()); ++i)
	{
		const std::vector<hata::ChapterStory>& All = Session().Stories();
		const std::string& Id = Talk[i]->id;
		AHataFighter* Runs = std::any_of(All.begin(), All.end(), [&Id](const hata::ChapterStory& Story) { return std::find(Story.fleeLines.begin(), Story.fleeLines.end(), Id) != Story.fleeLines.end(); }) ? SpeakerHere({Talk[i]}) : nullptr;
		const AHataMarker* Door = Runs && People.Contains(Runs) ? NearestDoor(Runs->Feet(), false) : nullptr;
		if (Door)
		{
			Say(TEXT("runs away"), Runs->DisplayName.ToString());
			Session().SetNote(UHataSession::ENote::Fled, true);
			SendAway(*Runs, Door->GetActorLocation(), RunsAway, TEXT("flee"));
		}
	}
}

void UHataFlow::TakeGifts(const std::vector<const hata::LineDef*>& Talk, size_t Before)
{
	for (size_t i = 0; i < FMath::Min(Before, Talk.size()); ++i)
	{
		AHataFighter* Giver = SpeakerHere({Talk[i]});
		if (!Giver) { Giver = Visitors.FindRef(HataUnits::ToText(Talk[i]->speaker)).Get(); }        // the talk was left before he had come
		const FString Gift = Giver ? Giver->GiveAway(Talk[i]->id, *Player) : FString();
		if (!Gift.IsEmpty()) { Say(TEXT("given"), Gift); }
	}
}

bool UHataFlow::RanBefore(const FString& Who) const
{
	const std::vector<hata::ChapterStory>& All = Session().Stories();
	const std::vector<hata::LineDef>& Lines = Session().Script();
	return Session().Noted(UHataSession::ENote::Fled) && std::any_of(Lines.begin(), Lines.end(), [&](const hata::LineDef& Line)
	{
		return PersonOf(HataUnits::ToText(Line.speaker)) == PersonOf(Who) && std::any_of(All.begin(), All.end(), [&Line](const hata::ChapterStory& Story) { return std::find(Story.fleeLines.begin(), Story.fleeLines.end(), Line.id) != Story.fleeLines.end(); });
	});
}

// ---- Somebody at his work ----------------------------------------------------------------------------------------------------------------------

bool UHataFlow::TurnsHimself(const FString& Who) const
{
	const std::vector<hata::ChapterStory>& All = Session().Stories();
	const std::vector<hata::LineDef>& Lines = Session().Script();
	return std::any_of(All.begin(), All.end(), [&](const hata::ChapterStory& Story)
	{
		const auto Turns = std::find_if(Lines.begin(), Lines.end(), [&Story](const hata::LineDef& Line) { return !Story.turnLine.empty() && Line.id == Story.turnLine; });
		return Turns != Lines.end() && HataUnits::ToText(Turns->speaker) == Who;
	});
}

bool UHataFlow::BackTurned(const AHataFighter* Person) const
{
	const hata::ChapterStory* Story = Ask == EAsk::Dialogue && Person ? StoryNow() : nullptr;
	if (!Story || Story->turnLine.empty())
	{
		return false;
	}
	const auto Turns = std::find_if(Spoken.begin(), Spoken.end(), [Story](const hata::LineDef* Line) { return Line->id == Story->turnLine; });
	return Turns != Spoken.end() && SpokenNow < static_cast<int32>(Turns - Spoken.begin()) && SpeakerHere({*Turns}) == Person;
}

// His back, as long as it is turned. Somebody behind a window is seen as the window with his shadow on it: where that is stands in the marker of
// what is said about it.
TOptional<FVector> UHataFlow::SeenAs(const AHataFighter& Speaker) const
{
	if (BackTurned(&Speaker))
	{
		return Speaker.Feet() + FVector(0.0, 0.0, 90.0);
	}
	if (Ends.Backs.Contains(const_cast<AHataFighter*>(&Speaker)))
	{
		return Speaker.Feet() + FVector(0.0, 0.0, 135.0);
	}
	if (Now != EStage::Room || !TurnsHimself(Speaker.DisplayName.ToString()))
	{
		return {};
	}
	FCollisionQueryParams Passing(SCENE_QUERY_STAT(HataFlowWindow), false, &Speaker);
	Passing.AddIgnoredActor(Player.Get());
	const FVector His = Speaker.Feet() + FVector(0.0, 0.0, 100.0), Mine = Player->Feet() + FVector(0.0, 0.0, 150.0);
	if (!Player->GetWorld()->LineTraceTestByChannel(Mine, His, ECC_Visibility, Passing))
	{
		return {};
	}
	const AHataMarker* Best = nullptr;
	for (const AHataMarker* Marker : Markers)
	{
		if (Marker && Marker->Kind == EHataMarker::Look && FVector::Dist(Marker->GetActorLocation(), His) < (Best ? FVector::Dist(Best->GetActorLocation(), His) : OwnLamp)) { Best = Marker; }
	}
	return Best ? TOptional<FVector>(Best->GetActorLocation()) : TOptional<FVector>();
}

void UHataFlow::WalkOver(const AHataFighter& To)
{
	if (FVector::Dist2D(Player->Feet(), To.Feet()) < 200.0)
	{
		return;
	}
	const double Yaw = To.GetActorRotation().Yaw;
	for (const double Metres : {1.7, 1.55, 1.9, 1.35, 1.15})        // the point of his sword is a good metre before him, and there is a table
	{
		for (const double Turn : {0.0, -20.0, 20.0, -40.0, 40.0, -65.0, 65.0})
		{
			const FVector Place = To.Feet() + FRotator(0.0, Yaw - TurnsToHis + Turn, 0.0).Vector() * Metres * HataUnits::CmPerMetre;
			double MissedBy = 0.0;
			Fight->Ground().FindWay(Player->Feet(), Place, MissedBy);
			if (MissedBy < 30.0)
			{
				Fight->PutPlayer(Place, (To.Feet() - Place).Rotation().Yaw);
				Fight->Calm(true);
				Say(TEXT("walks over"), FString::Printf(TEXT("%.0f cm from %s"), FVector::Dist2D(Place, To.Feet()), *To.DisplayName.ToString()));
				return;
			}
		}
	}
}

// There is a table before somebody who sits at his work. The one who is to write goes down on his knees where it lies under his brush: across from
// her, or at a side.
void UHataFlow::SitDownAt(const AHataFighter& Of)
{
	const UWorld* Map = Player->GetWorld();
	FCollisionQueryParams Passing(SCENE_QUERY_STAT(HataFlowTable), true, &Of);
	Passing.AddIgnoredActor(Player.Get());
	const FVector Table = Of.Feet() + Of.GetActorForwardVector() * 78.0;
	const auto HighAt = [&](const FVector& Where)
	{
		FHitResult Hit;
		const FVector Foot(Where.X, Where.Y, Of.Feet().Z);
		return Map->LineTraceSingleByChannel(Hit, Foot + FVector(0.0, 0.0, 120.0), Foot - FVector(0.0, 0.0, 30.0), ECC_Visibility, Passing) ? Hit.ImpactPoint.Z - Foot.Z : 0.0;
	};
	const double Yaw = Of.GetActorRotation().Yaw;
	for (const double Turn : {90.0, 0.0, -90.0, 60.0, 30.0, -60.0, -30.0})
	{
		const FVector Out = FRotator(0.0, Yaw + Turn, 0.0).Vector();
		for (double Away = 140.0; Away > 55.0; Away -= 5.0)
		{
			const FVector Place = Table + Out * Away;
			const double High = HighAt(Place - Out * BrushAhead);
			if (High < LeastTable) { continue; }
			double MissedBy = 0.0;
			Fight->Ground().FindWay(Player->Feet(), Place, MissedBy);
			if (High < MostTable && HighAt(Place) < 12.0 && MissedBy < 35.0)
			{
				StoodAt = FTransform(FRotator(0.0, Player->GetActorRotation().Yaw, 0.0), Player->Feet());
				Fight->PutPlayer(Place, Yaw + Turn + 180.0);
				Say(TEXT("sits down"), FString::Printf(TEXT("at a table %.0f cm high"), High));
				return;
			}
			break;                                                // that is the edge on this side, and he cannot sit there
		}
	}
}

void UHataFlow::Kneel(bool bOn)
{
	if (Player.IsValid() && (Now == EStage::Room || Now == EStage::Ending || !bOn)) { LetHimWrite(*Player->Visual, bOn); }
	if (Player.IsValid() && bOn && !HandIn(Spoken).IsEmpty()) { Player->Visual->Kneels(true); }       // and stays beside her when it is written, until somebody comes
}

// The child of the town below the castle stays behind his door while men fight in his street. From the second time on he sits on his doorstep.
bool UHataFlow::StillInside(const FString& Who) const
{
	const hata::Profile& Profile = Session().Profile();
	return Profile.run.roomId == "room_ch5_shut_town" && Who == TEXT("城下的孩子") && !Profile.HasFlag("flag_ch5_nobody_knelt");
}

// Everything that he could say in this room he says only up to some hour of the night, and it is later than that.
bool UHataFlow::TooLateFor(const FString& Who) const
{
	const std::vector<hata::LineDef>& Lines = Session().Script();
	const hata::RunState& Run = Session().Profile().run;
	const auto Called = [&Lines](const std::string& Id) { return std::find_if(Lines.begin(), Lines.end(), [&Id](const hata::LineDef& Line) { return Line.id == Id; }); };
	bool bSpeaks = false;
	for (const hata::LineDef& Opening : Lines)
	{
		if (Opening.scene != "room" || std::find(Opening.roomIds.begin(), Opening.roomIds.end(), Run.roomId) == Opening.roomIds.end()) { continue; }
		bool bHis = false;
		int32 Length = 0;
		for (auto Line = Lines.begin() + (&Opening - Lines.data()); Line != Lines.end() && !bHis && Length < 100; Line = Line->next.empty() ? Lines.end() : Called(Line->next), ++Length)
		{
			bHis = PersonOf(HataUnits::ToText(Line->speaker)) == PersonOf(Who);
		}
		if (bHis && Run.depth <= Opening.maxDepth) { return false; }
		bSpeaks |= bHis;
	}
	return bSpeaks;
}

void UHataFlow::SnuffLamp(const FVector& Where)
{
	int32 Out = 0;
	for (TActorIterator<APointLight> It(Player->GetWorld()); It; ++It)
	{
		if (!Lights.Contains(*It) && FVector::Dist2D(It->GetActorLocation(), Where) < OwnLamp && FMath::Abs(It->GetActorLocation().Z - Where.Z) < 300.0)
		{
			It->PointLightComponent->SetVisibility(false);
			++Out;
		}
	}
	Say(TEXT("lamp out"), FString::Printf(TEXT("%d"), Out));
}

void UHataFlow::PutThings(const FString& Place)
{
	UWorld* Map = Player->GetWorld();
	for (const FHataThing& One : HataBodies::Things())
	{
		const FString Flag = HataUnits::ToText(One.Flag);
		if (One.Place != Place || Things.Contains(Flag) || !Session().Profile().HasFlag(One.Flag))
		{
			continue;
		}
		const FVector Spot(One.At.GetLocation().X, One.At.GetLocation().Y, Player->Feet().Z);
		FHitResult Ground;
		FCollisionQueryParams Passing(SCENE_QUERY_STAT(HataFlowThing), false);
		const double High = Map->LineTraceSingleByChannel(Ground, Spot + FVector(0.0, 0.0, 300.0), Spot - FVector(0.0, 0.0, 400.0), ECC_Pawn, Passing) ? Ground.ImpactPoint.Z : Spot.Z;
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(One.Mesh + TEXT(".") + FPackageName::GetShortName(One.Mesh)));
		UMaterialInterface* Skin = One.Material.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *(One.Material + TEXT(".") + FPackageName::GetShortName(One.Material)));
		AStaticMeshActor* Actor = Mesh ? Map->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform::Identity) : nullptr;
		UE_CLOG(!Actor, LogHata, Warning, TEXT("What belongs to %s cannot be shown: %s"), *Flag, *One.Mesh);
		if (!Actor) { continue; }
		UStaticMeshComponent* Piece = Actor->GetStaticMeshComponent();
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetStaticMesh(Mesh);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Skin) { Piece->SetMaterial(0, Skin); }
		if (One.Mesh.StartsWith(TEXT("/Engine/")) && Mesh->GetRenderData())
		{
			// Our surfaces read dirt and moss from the colours of the vertices, and a plain shape is white all over: then it would be all moss.
			Piece->SetLODDataCount(1, 1);
			FColorVertexBuffer* Clean = new FColorVertexBuffer;       // belongs to the component from now on
			Clean->InitFromSingleColor(FColor(0, 0, 128), Mesh->GetRenderData()->LODResources[0].GetNumVertices());
			Piece->LODData[0].OverrideVertexColors = Clean;
			BeginInitResource(Clean);
			Piece->MarkRenderStateDirty();
		}
		Actor->FinishSpawning(FTransform(One.At.GetRotation(), FVector(Spot.X, Spot.Y, High + One.At.GetLocation().Z), One.At.GetScale3D()));
		Things.Add(Flag, Actor);
		Say(TEXT("thing"), Flag);
	}
}

// ---- The ground gives way --------------------------------------------------------------------------------------------------------------------------

void UHataFlow::FallInto(int32 Point)
{
	const std::vector<hata::PointDef>& Points = Fight->GoalPoints();
	if (Point < 0 || Point >= static_cast<int32>(Points.size()))
	{
		return;
	}
	const FString Id = HataUnits::ToText(Points[static_cast<size_t>(Point)].id);
	const TObjectPtr<AHataMarker>* There = Markers.FindByPredicate([&](const AHataMarker* Marker) { return Marker && Marker->Kind == EHataMarker::Point && Marker->IdText() == Id && Marker->Order == Points[static_cast<size_t>(Point)].order; });
	if (!There)
	{
		return;                                                   // the men come all the same, EncounterDirector sees to that
	}
	bDark = true;                                                 // no pause menu from here on
	After(0.9f, [this, Place = (*There)->GetActorTransform()]
	{
		Screens().Fade(true, 0.9f, Answered([this, Place]
		{
			Fight->Hold(true);
			Fight->PutPlayer(Place.GetLocation(), Place.Rotator().Yaw);
			Say(TEXT("comes to himself"));
			After(0.6f, [this]
			{
				Fight->Hold(false);
				Reveal(1.4f, [] {});
			});
		}));
	});
}
