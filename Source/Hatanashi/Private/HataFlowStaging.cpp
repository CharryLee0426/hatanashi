// What people do while they talk: who sits down, who gets up, who comes nearer. It hangs on the line with which it happens, so the lines are named
// here, as those of the first night are in HataFlowOpening. Whoever skips a talk finds everybody where he would be at its end.
#include "HataFlow.h"
#include "HataArena.h"
#include "HataArenaThings.h"
#include "HataBodies.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataFlowOpening.h"
#include "HataRoomPerson.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace
{
	constexpr float BrokenOff = 1.7f;                            // so long a line stands there that somebody else ends
	constexpr float LooksUp = 0.7f;                              // seconds from the last word of a man who leaves to his first step
	constexpr double ClimbsAt = 260.0;                           // cm a second
	constexpr double BesideTheWounded = 82.0, BesideTheHorse = 150.0;
	constexpr double FromThePole = 52.0, BeforeThePole = 235.0, KneelsBefore = 182.0, RoundThePole = 205.0, AtHisShoulder = 78.0, Bigger = 1.1, FromHandToHand = 125.0, HandOnWrist = 92.0;
	constexpr double OverHisHead = 24.0, BehindHisHead = 14.0;    // the cloth that covers a dead man: above the middle of his head, over his topknot, and so far past it
	constexpr int32 RanksDeep = 2, RanksWide = 6;                // the soldiers of both sides, as many as one can see
	constexpr float TakenAfter = 1.5f, LetsGoAfter = 0.72f;      // seconds: from the line to the hand that takes it, and until the other one has let go
	constexpr float LooksBack = 1.9f;                            // seconds in which one sees the face of a man who has been shot at from behind his guest
	constexpr float AllAtOnce = 1.5f;                            // seconds into the line until all of them do it

	// mechanicStates of these scenes, see "states" in Content/Data/bodies.
	const TCHAR* const GotUp = TEXT("up");
	const TCHAR* const AtTheHorse = TEXT("squats");
	const TCHAR* const AtThePole = TEXT("at_pole");
	const TCHAR* const HoldsItOut = TEXT("gives_it");
	const TCHAR* const AtThePoleTalks = TEXT("at_pole_talk");
	const TCHAR* const NoMore = TEXT("gone");
	const TCHAR* const TakesIt = TEXT("clip:talk_takes|talk_kneel");
	const TCHAR* const BindsUp = TEXT("tends");
	const TCHAR* const BindsHim = TEXT("binds");                 // on his feet, for the arm he binds up is that of a man who stands
	const TCHAR* const Stands = TEXT("stands_by");
	const TCHAR* const HasIt = TEXT("gives");

	const TCHAR* const HorseMesh = TEXT("Horse");
	const TCHAR* const GhostLook = TEXT("/Game/Hata/FX/M_FxGhost.M_FxGhost");
	const char* const RowOfTheirs = "line_ch5_two_armies";
	const TCHAR* const NobodysSoldier = TEXT("无旗兵");
	constexpr const char* CampOfTheRobe = "room_ch4_marching_camp";
	constexpr const char* UnderTheMat = "line_ch5_intro_first_01";
	const TCHAR* const RobeKey = TEXT("his robe");
	const TCHAR* const SmallFlag = TEXT("RedNobori_D");           // the only one whose last sign he can read
	const TCHAR* const OwnBannerLeans = TEXT("SakichiBanner_A");
	const TCHAR* const OwnBanner = TEXT("/Game/Hata/Props/SM_SakichiBanner_A.SM_SakichiBanner_A");
	const TCHAR* const RolledBanner = TEXT("SM_BannerRolled_A");
	const TCHAR* const RedCloth = TEXT("/Game/Hata/Maps/Kit/Materials/MI_Room_RedBanner_RedNames.MI_Room_RedBanner_RedNames");

	FVector Level(const FVector& Way, const FVector& Otherwise) { return Way.GetSafeNormal2D(1.0e-4, Otherwise); }
}

bool UHataFlow::FindPiece(const TCHAR* Mesh, const FVector& Around, FPiece& Out) const
{
	double Best = TNumericLimits<double>::Max();
	for (TActorIterator<AActor> It(Player->GetWorld()); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
		for (UStaticMeshComponent* Part : Parts)
		{
			if (It->IsA<APawn>() || !Part->GetStaticMesh() || !Part->GetStaticMesh()->GetName().Contains(Mesh)) { continue; }
			const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Part);
			for (int32 i = 0; i < (Many ? Many->GetInstanceCount() : 1); ++i)
			{
				FTransform Where = Part->GetComponentTransform();
				if (Many) { Many->GetInstanceTransform(i, Where, true); }
				const double Far = FVector::Dist2D(Where.GetLocation(), Around);
				if (Far < Best)
				{
					Best = Far;
					Out = {Part, Many ? i : INDEX_NONE, Where};
				}
			}
		}
	}
	return Out.Part.IsValid();
}

AActor* UHataFlow::TakeOut(const FPiece& Piece) const
{
	UStaticMeshComponent* Part = Piece.Part.Get();
	if (!Part) { return nullptr; }
	AStaticMeshActor* Own = Player->GetWorld()->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Piece.Where);
	UStaticMeshComponent* Same = Own->GetStaticMeshComponent();
	Same->SetMobility(EComponentMobility::Movable);
	Same->SetStaticMesh(Part->GetStaticMesh());
	for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot) { Same->SetMaterial(Slot, Part->GetMaterial(Slot)); }
	Same->SetCollisionProfileName(Part->GetCollisionProfileName());
	Same->SetCollisionResponseToChannels(Part->GetCollisionResponseToChannels());
	Own->FinishSpawning(Piece.Where);
	if (UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(Part))
	{
		// The other copies keep their numbers, so this one is not removed but sunk, as in HataArenaThings.
		Many->UpdateInstanceTransform(Piece.Instance, FTransform(FQuat::Identity, Piece.Where.GetLocation() - FVector(0.0, 0.0, 20000.0), FVector(0.01)), true, true, true);
	}
	else
	{
		Part->SetVisibility(false);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	return Own;
}

// ---- What is said before a fight, and broken off by it ------------------------------------------------------------------------------------------

// Two men sit and talk. Those who end it cannot be seen yet, and the last line is not over when the first shot falls: nobody waits for a key there.
void UHataFlow::ShowEnemies(bool bOn)
{
	for (const hata::Fighter& F : Fight->World()->Fighters())
	{
		AHataFighter* Body = F.team == hata::Team::Enemy ? Fight->BodyOf(F.id) : nullptr;
		if (Body) { Body->SetActorHiddenInGame(!bOn); }
	}
}

// Not while the player looks at the pause menu, or he would not hear it, and find himself in a fight.
// The talk counts as heard with the shot and not before: whoever leaves while the last line stands there hears it from the beginning.
void UHataFlow::ShotFalls(const std::vector<const hata::LineDef*>& Talk, TFunction<void()> Then)
{
	if (Now != EStage::Room || bOver)
	{
		return;
	}
	if (Ask != EAsk::None || Screens().Blocking())
	{
		After(0.2f, [this, Talk, Then = MoveTemp(Then)] { ShotFalls(Talk, Then); });
		return;
	}
	hata::MarkSeen(Talk, Session().Edit());
	Session().Director().SyncClues();
	Save();
	Say(TEXT("broken off"));
	HearLine("GunBehind");
	for (AHataFighter* Person : People)
	{
		if (Person && !Person->IsHidden()) { Person->PutDown(); Poses.Add(Person, GotUp); }
	}
	LeansHisBanner(false);
	// He looks past Sakichi at where it came from, and gets up. Nobody fights before he has said what he thinks and gone, see LetsThemCome.
	const HataShot::FSubject Him{SpeakerHere({Talk.back()})};
	if (Him.Body.IsValid() && Cut(Him, Him))
	{
		bHeldForHim = true;
		HeldFor = 0.0f;
		After(LooksBack, Then);
		return;
	}
	ShowEnemies(true);
	Then();
}

// A map can show his own banner, leaning on something. There is only one: while it leans there it is not on his back, and from the first shot on he has it.
void UHataFlow::LeansHisBanner(bool bOn)
{
	if (!Leaning.IsValid())
	{
		FPiece Piece;
		if (!FindPiece(OwnBannerLeans, Player->Feet(), Piece)) { return; }
		Leaning = TakeOut(Piece);
	}
	if (AActor* Pole = Leaning.Get())
	{
		Pole->SetActorHiddenInGame(!bOn);
		Pole->SetActorEnableCollision(bOn);
		Fight->HasHisBanner(!bOn);
	}
}

// In the pictures of the talk, for as long as there are words. Then the field is his again, in one cut.
void UHataFlow::SeeWhoIsShotAt(AHataFighter* Mouth)
{
	if (!Mouth) { return; }
	const AHataFighter* Him = nullptr;
	for (const AHataFighter* Person : People) { if (Person && Poses.Contains(Person)) { Him = Person; } }
	const HataShot::FSubject Seen{Mouth}, Other{Mouth == Player ? Him : Player.Get()};
	Cut(Seen, Other.Body.IsValid() ? Other : Seen);
}

void UHataFlow::LetsThemCome()
{
	bHeldForHim = false;
	HeldFor = 0.0f;
	ShowEnemies(true);
	EndShot(0.0f);
	Fight->Hold(false);
	Say(TEXT("they come"));
}

void UHataFlow::MeetBefore(TFunction<void()> Then)
{
	const std::vector<const hata::LineDef*> Talk = hata::SelectScene(Session().Script(), Session().Profile(), Session().Profile().lastRun, "room_before");
	if (Talk.empty())
	{
		Then();
		return;
	}
	if (!Talk.front()->id.starts_with(RowOfTheirs)) { ShowEnemies(false); }          // that row stands there from the beginning, and is called
	LeansHisBanner(true);
	Fight->Calm(true);
	Reveal(0.6f, [] {});
	PlayScene(Session().Script(), "room_before", [this, Talk, Then = MoveTemp(Then)]
	{
		const hata::LineDef* Last = Talk.back();
		const FString Who = HataUnits::ToText(Last->speaker);
		AHataFighter* Mouth = SpeakerHere({Last});
		if (Mouth) { Frame(HataShot::FSubject{Mouth}, HataShot::FSubject{Player.Get()}); }          // the picture stays in the talk until the shot falls
		Screens().ShowSaid(Who, HataUnits::ToText(Last->text), BrokenOff, Mouth);
		Say(TEXT("said"), HataUnits::ToText(Last->id));
		AsideMouth = Mouth;
		After(BrokenOff, [this, Talk, Then] { ShotFalls(Talk, Then); });
	}, true, {nullptr, Talk.back()->id.c_str()});
}

// The other half of the gate is open: there they stand, and one of them has a word.
void UHataFlow::TheyStandThere() { ShowEnemies(true); }

// He speaks to the row on the other side, and looks there.
void UHataFlow::CallsAcross()
{
	if (AHataFighter* One = OneOfTheirs(NobodysSoldier)) { TalkPartner = One; }
}

// He has said his last word in this room, and it was no friendly one. His horse stands behind the wall, and he goes over the wall.
void UHataFlow::ClimbsAway(const FString& LineId)
{
	const std::vector<hata::LineDef>& Lines = Session().Script();
	const std::string Id = HataUnits::ToStd(LineId);
	const auto Line = std::find_if(Lines.begin(), Lines.end(), [&Id](const hata::LineDef& One) { return One.id == Id; });
	AHataFighter* Leaves = Line == Lines.end() || Now != EStage::Room ? nullptr : SpeakerHere({&*Line});
	if (!Leaves || !People.Contains(Leaves) || !HasLeft(Leaves->DisplayName.ToString()) || !Poses.Contains(Leaves))
	{
		return;
	}
	UWorld* Map = Player->GetWorld();
	const FVector From = Leaves->Feet();
	FPiece Horse;
	const bool bHorse = FindPiece(HorseMesh, From, Horse);
	const AHataMarker* Door = bHorse ? nullptr : NearestDoor(From, false);
	if (!bHorse && !Door)
	{
		return;
	}
	const FVector There = bHorse ? Horse.Where.GetLocation() : Door->GetActorLocation();
	Say(TEXT("goes"), Leaves->DisplayName.ToString());
	SendAway(*Leaves, There, ClimbsAt, GotUp);
	FWalker& Walks = Walkers.Last();
	Walks.Wait = LooksUp;
	if (Walks.Way.IsEmpty()) { Walks.Way.Add(From); }
	// The way through the room ends where nobody else could go on. From there it is straight, over whatever stands in between.
	const FVector Edge = Walks.Way.Last();
	const double Rest = FVector::Dist2D(Edge, There);
	FCollisionQueryParams Passing(SCENE_QUERY_STAT(HataFlowClimbs), false, Leaves);
	for (double Gone = 25.0; Gone < Rest - 90.0; Gone += 25.0)
	{
		FVector Foot = FMath::Lerp(Edge, There, Gone / Rest);
		FHitResult Hit;
		Foot.Z = Map->LineTraceSingleByChannel(Hit, FVector(Foot.X, Foot.Y, Edge.Z + 220.0), FVector(Foot.X, Foot.Y, Edge.Z - 200.0), ECC_Visibility, Passing) ? Hit.ImpactPoint.Z : Edge.Z;
		Walks.Way.Add(Foot);
	}
}

// ---- By the line ---------------------------------------------------------------------------------------------------------------------------------

// Each happens as its line begins.
void UHataFlow::Stage(size_t Before)
{
	static const TMap<FString, void (UHataFlow::*)()> Cues = {
		{TEXT("line_ch4_room_tent_07"), &UHataFlow::AtTheWork},
		{TEXT("line_ch4_room_tent_08"), &UHataFlow::HoldsTheCloth},
		{TEXT("line_ch4_room_tent_09"), &UHataFlow::SheBitesItOff},
		{TEXT("line_ch4_room_tent_10"), &UHataFlow::AtTheWork},
		{TEXT("line_ch4_room_tent_12"), &UHataFlow::SmoothsIt},
		{TEXT("line_ch4_room_tent_13"), &UHataFlow::LiftsTheCurtain},
		{TEXT("line_ch4_room_tent_15"), &UHataFlow::PullsItShut},
		{TEXT("line_ch4_room_ferry_07"), &UHataFlow::SeesHisSandals},
		{TEXT("line_ch4_room_ferry_late_02"), &UHataFlow::SeesHisSandals},
		{TEXT("line_ch4_room_ferry_late_03"), &UHataFlow::SeesHisSandals},
		{TEXT("line_ch4_room_ferry_late_04"), &UHataFlow::SeesHisHand},
		{TEXT("line_ch4_higaki_defeat_06"), &UHataFlow::GivesTheWhisk},
		{TEXT("line_ch4_higaki_defeat_07"), &UHataFlow::TakesTheWhisk},
		{TEXT("line_ch4_higaki_defeat_15"), &UHataFlow::GetsUpFromHim},
		{TEXT("line_ch4_room_meeting_08"), &UHataFlow::SeesHisBanner},
		{TEXT("line_ch4_intro_first_14"), &UHataFlow::SeesTheRobe}, {TEXT("line_ch4_intro_again_01"), &UHataFlow::SeesTheRobe}, {TEXT("line_ch4_intro_bark_robe"), &UHataFlow::SeesTheRobe},
		{TEXT("line_ch4_room_ridge_06"), &UHataFlow::SeesTheFlag},
		{TEXT("line_ch4_higaki_meet_02"), &UHataFlow::TendsHim},
		{TEXT("line_ch4_higaki_meet_10"), &UHataFlow::ToTheirPlaces},
		{TEXT("line_ch4_higaki_defeat_18"), &UHataFlow::KneelsByHim},
		{TEXT("line_ch4_higaki_defeat_19"), &UHataFlow::HearsNoMore},
		{TEXT("line_ch4_higaki_defeat_20"), &UHataFlow::BothSidesStand},
		{TEXT("line_ch4_higaki_defeat_33"), &UHataFlow::AllKneel},
		{TEXT("line_ch4_higaki_defeat_34"), &UHataFlow::StopsTheBrush},
		{TEXT("line_ch4_higaki_defeat_39"), &UHataFlow::AllRise},
		{TEXT("line_ch4_higaki_defeat_40"), &UHataFlow::HandsItOver},
		{TEXT("line_ch4_higaki_defeat_41"), &UHataFlow::TakesTheirBanner},
		{TEXT("line_ch5_two_armies_23"), &UHataFlow::CallsAcross},
		{TEXT("line_ch5_gate_10"), &UHataFlow::TheyStandThere},
		{TEXT("line_ch5_genkei_meet_24"), &UHataFlow::SheGoesBack},
		{TEXT("line_ch5_genkei_meet_25"), &UHataFlow::HeStandsUp},
	};
	for (; Now == EStage::Ending && Staged < FMath::Min(Before, Spoken.size()); ++Staged) { EndingCue(Staged); }
	for (; Now == EStage::Room && Staged < FMath::Min(Before, Spoken.size()); ++Staged)
	{
		if (const auto* Cue = Cues.Find(HataUnits::ToText(Spoken[Staged]->id))) { (this->**Cue)(); }
	}
}

// He turns round: a spot of white from afar, by which they have found the place.
void UHataFlow::SeesHisBanner()
{
	const AActor* Pole = Leaning.Get();
	if (!Pole || Pole->IsHidden()) { return; }
	LooksAt = Pole->GetComponentsBoundingBox(true).GetCenter();
	Say(TEXT("looks at"), TEXT("his own banner"));
}

// The morning of the last chapter begins before it is one: he lies on the ground between two armies, and what he sees while they talk is the night, and the red banner over him. True: that
// is the picture, and it stays until the line that shows the place.
bool UHataFlow::LooksUpFirst(const std::string& Line)
{
	FPiece Banner;
	if (Line != UnderTheMat || !FindPiece(TEXT("RedBanner"), Player->Feet(), Banner)) { return false; }
	const FVector Feet = Player->Feet(), Way = Level(Banner.Where.GetLocation() - Feet, Player->GetActorForwardVector());
	const FVector Eye = Feet + Way * 45.0 + FVector(0.0, 0.0, 34.0);
	LookFrom(Eye, Banner.Where.GetLocation() + FVector(0.0, 0.0, 300.0), 58.0f);
	bLooksUp = true;
	return true;
}

// The nearest of the small red flags on the ridge: he can read one word on it.
// Where he has slept: a mat at the side of the road, and on it, folded, the thick robe that somebody laid over him again. As long as the lord does that, it lies there.
void UHataFlow::PrepareRobe()
{
	const hata::Profile& Profile = Session().Profile();
	if (Now != EStage::Room || Profile.run.roomId != CampOfTheRobe || Session().Cleared(Profile.run.chapterId)) { return; }
	const FVector Ahead = Player->GetActorForwardVector().GetSafeNormal2D(), Side = Ahead.RotateAngleAxis(-90.0, FVector::UpVector);
	const FVector Mat = Floor(Player->Feet() + Ahead * 45.0 + Side * 165.0);
	PutMesh(TEXT("his mat"), TEXT("SM_RoomRoadMat_A"), FTransform(FRotator(0.0, Ahead.Rotation().Yaw + 7.0, 0.0), Mat));
	PutMesh(RobeKey, TEXT("SM_ThickCoatFolded_A"), FTransform(FRotator(0.0, Ahead.Rotation().Yaw + 82.0, 0.0), Mat + Ahead * 34.0 + FVector(0.0, 0.0, 2.0)));
}

void UHataFlow::SeesTheRobe()
{
	const AActor* Robe = Things.FindRef(RobeKey).Get();
	if (!Robe || Ask != EAsk::Dialogue) { return; }
	const FVector At = Robe->GetComponentsBoundingBox(true).GetCenter(), ToHim = Level(Player->Feet() - At, FVector::BackwardVector);
	LookFrom(At + ToHim.RotateAngleAxis(38.0, FVector::UpVector) * 125.0 + FVector(0.0, 0.0, 98.0), At - FVector(0.0, 0.0, 14.0), 46.0f);
	bSeenSo = true;
}

void UHataFlow::SeesTheFlag()
{
	FPiece Flag;
	if (!FindPiece(SmallFlag, Player->Feet(), Flag)) { return; }
	// The cloth goes from the pole along its X, and what is sewn on it is read from its +Y. The sign is the lower of two, a hand's breadth above the middle.
	const FVector Sign(22.0, 0.0, 184.0);
	LookFrom(Flag.Where.TransformPosition(Sign + FVector(34.0, 170.0, -6.0)), Flag.Where.TransformPosition(Sign - FVector(0.0, 0.0, 24.0)), 46.0f);
	bSeenSo = true;
}

// ---- The field with the banner

// Before anything is said: he squats by his horse, with his back to whoever has come.
void UHataFlow::SetTheMeeting()
{
	const std::vector<const hata::LineDef*> Talk = hata::SelectScene(Session().Script(), Session().Profile(), Session().Profile().lastRun, "boss_intro");
	if (MeetsAtTheDesk(std::any_of(Talk.begin(), Talk.end(), [](const hata::LineDef* Line) { return Line->id == "line_ch5_genkei_meet_25"; }))) { return; }
	FPiece Horse;
	if (Talk.size() < 5 || Fight->MenOfTheField().IsEmpty() || Fight->BossBodies().IsEmpty() || !FindPiece(HorseMesh, Player->Feet(), Horse))
	{
		return;                                                   // the next time he waits for him with the spear in his hand
	}
	const FVector At = Horse.Where.GetLocation(), ToHim = Level(Player->Feet() - At, FVector::BackwardVector);
	Fight->Stage(Fight->BossBodies()[0], AtTheHorse, FTransform(FRotator(0.0, ToHim.Rotation().Yaw + 180.0, 0.0), Floor(At + ToHim * BesideTheHorse)));
}

void UHataFlow::TendsHim()
{
	if (Fight->MenOfTheField().IsEmpty()) { return; }
	const FVector Side = Player->GetActorForwardVector().RotateAngleAxis(48.0, FVector::UpVector);
	Fight->Stage(Fight->MenOfTheField()[0], BindsHim, FTransform(FRotator(0.0, Side.Rotation().Yaw + 180.0, 0.0), Floor(Player->Feet() + Side * BesideTheWounded)));
}

void UHataFlow::ToTheirPlaces()
{
	if (!Fight->BossBodies().IsEmpty()) { Fight->Unstage(Fight->BossBodies()[0]); }
	for (const hata::FighterId Man : Fight->MenOfTheField()) { Fight->Unstage(Man); }
}

// The fight is over. While the picture is black he is sat down against the pole of his banner, and those who are left of the four stand round him.
bool UHataFlow::SetTheEnd()
{
	const hata::FieldState* Field = Fight->World()->Field();
	const hata::FighterId Lord = Fight->BossAtTheEnd();
	if (!Field || Lord == hata::kNoFighter || Fight->MenOfTheField().IsEmpty())
	{
		return false;
	}
	const FVector Pole = Floor(Fight->RaiseTheirBanner());
	const FVector Wanted = Level(Player->Feet() - Pole, FVector::BackwardVector);
	FVector Out = Wanted;
	for (const double Turn : {0.0, 40.0, -40.0, 80.0, -80.0, 125.0, -125.0, 180.0})
	{
		const FVector Place = Pole + Wanted.RotateAngleAxis(Turn, FVector::UpVector) * BeforeThePole;
		double MissedBy = 0.0;
		Fight->Ground().FindWay(Player->Feet(), Place, MissedBy);
		if (MissedBy < 45.0)
		{
			Out = Wanted.RotateAngleAxis(Turn, FVector::UpVector);
			break;
		}
	}
	PoleAt = Pole;
	PoleFaces = Out;
	Fight->Calm(true);
	Fight->HasHisBanner(true);                                      // it does not stay behind in the field
	Fight->Stage(Lord, AtThePole, FTransform(Out.Rotation(), Floor(Pole + Out * FromThePole)), false, true);
	Fight->PutPlayer(Floor(Pole + Out * KneelsBefore), Out.Rotation().Yaw + 180.0);
	Player->Visual->Kneels(true, true);                             // "and you still squat here?"
	bKneelsAtPole = bSitsAtPole = true;
	bHoldsItOut = bHasTheWhisk = false;
	int32 Which = 0;
	for (const hata::FighterId Man : Fight->MenOfTheField())
	{
		constexpr double Round[] = {96.0, -104.0, 142.0, -150.0};      // beside him and behind, nobody before him
		const FVector Way = Out.RotateAngleAxis(Round[Which++ % UE_ARRAY_COUNT(Round)], FVector::UpVector);
		Fight->Stage(Man, StandsThere(Man, true), FTransform(FRotator(0.0, Way.Rotation().Yaw + 180.0, 0.0), Floor(Pole + Way * RoundThePole)));
		if (AHataFighter* Body = Fight->BodyOf(Man)) { Body->BareHead(); }
	}
	Say(TEXT("at the pole"), FString::Printf(TEXT("%d stand round him"), Which));
	return true;
}

// A hand at his side, if he is one of those who have been struck down. Rises: he comes up from his knee first.
FString UHataFlow::StandsThere(hata::FighterId Man, bool bRises) const { return !Hurt.Contains(Man) ? FString(Stands) : bRises ? FString(TEXT("clip:hurt_rises|soldier_stand")) : FString(TEXT("clip:hurt_stand|soldier_stand")); }

void UHataFlow::TickPole(const AHataFighter* Speaker)
{
	const hata::FighterId Lord = bSitsAtPole && !bHoldsItOut && PoleAt.IsSet() && Fight.IsValid() ? Fight->BossAtTheEnd() : hata::kNoFighter;
	if (Lord != hata::kNoFighter) { Fight->Shows(Lord, Speaker && Speaker == Fight->BodyOf(Lord) ? AtThePoleTalks : AtThePole); }
}

// The whisk comes out of his belt, and he holds it out until it is taken. Whoever is in a hurry finds it in Sakichi's hand.
void UHataFlow::GivesTheWhisk()
{
	if (!PoleAt.IsSet() || bHasTheWhisk) { return; }
	bHoldsItOut = true;
	Fight->Stage(Fight->BossAtTheEnd(), HoldsItOut, {}, false, true);
	if (Ask == EAsk::Dialogue) { After(TakenAfter, [this] { if (bKneelsAtPole) { TakesTheWhisk(); } }); }
}

void UHataFlow::TakesTheWhisk()
{
	if (!PoleAt.IsSet() || bHasTheWhisk || !bKneelsAtPole) { return; }
	bHasTheWhisk = true;
	TakeGifts(Spoken, FMath::Min(Spoken.size(), static_cast<size_t>(FMath::Max(SpokenNow, 0)) + 1));
	Fight->Acts(TakesIt);
	After(LetsGoAfter, [this]
	{
		if (!bHoldsItOut || !PoleAt.IsSet()) { return; }
		bHoldsItOut = false;
		Fight->Stage(Fight->BossAtTheEnd(), AtThePole, {}, false, true);
	});
}

void UHataFlow::GetsUpFromHim()
{
	if (!bKneelsAtPole) { return; }
	bKneelsAtPole = false;
	Fight->Acts(FString());
	Player->Visual->Kneels(false, true);
	if (bHoldsItOut)
	{
		bHoldsItOut = false;
		Fight->Stage(Fight->BossAtTheEnd(), AtThePole, {}, false, true);
	}
}

void UHataFlow::KneelsByHim()
{
	if (!PoleAt.IsSet()) { return; }
	const FVector Him = PoleAt.GetValue() + PoleFaces * FromThePole, Side = PoleFaces.RotateAngleAxis(82.0, FVector::UpVector);
	Fight->Stage(Fight->MenOfTheField()[0], BindsUp, FTransform(FRotator(0.0, Side.Rotation().Yaw + 180.0, 0.0), Floor(Him + Side * AtHisShoulder)));
}

void UHataFlow::HearsNoMore()
{
	bSitsAtPole = false;
	if (PoleAt.IsSet()) { Fight->Stage(Fight->BossAtTheEnd(), NoMore, {}); }
}

// The cloth of his own banner without its pole, over the back and the head of the dead man and down over his knees to the ground. No wind moves it any more. The mesh
// stands on a slope over him, and its material lets it fall on him: "Laid" of M_HataFlag, Tools/Editor/people_assets.py.
void UHataFlow::CoversHim()
{
	UStaticMesh* Cloth = LoadObject<UStaticMesh>(nullptr, OwnBanner);
	AStaticMeshActor* Laid = Cloth ? Player->GetWorld()->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform::Identity) : nullptr;
	if (!Laid) { return; }
	UStaticMeshComponent* Sheet = Laid->GetStaticMeshComponent();
	Sheet->SetMobility(EComponentMobility::Movable);
	Sheet->SetStaticMesh(Cloth);
	Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sheet->SetReceivesDecals(false);                             // the footprints round the pole would lie on it
	UMaterialInstanceDynamic* Nothing = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, GhostLook), Laid);
	if (Nothing) { Nothing->SetScalarParameterValue(TEXT("Gone"), 1.0f); }
	const FTransform Over = ClothOver(*Cloth);
	const FVector Slope = Over.GetUnitAxis(EAxis::Z), Crown = Over.TransformPosition(FVector(0.0, 0.0, Cloth->GetBoundingBox().Max.Z - 6.0)) - Slope * BehindHisHead;
	const double High = Crown.Z - Floor(PoleAt.GetValue() + PoleFaces * FromThePole).Z;
	for (int32 Slot = 0; Slot < Sheet->GetNumMaterials(); ++Slot)
	{
		const UMaterialInterface* Has = Sheet->GetMaterial(Slot);
		if (!Has) { continue; }
		if (!Has->GetName().Contains(TEXT("Cloth")))
		{
			if (Nothing) { Sheet->SetMaterial(Slot, Nothing); }
			continue;
		}
		UMaterialInstanceDynamic* Fallen = Sheet->CreateDynamicMaterialInstance(Slot);
		Fallen->SetScalarParameterValue(TEXT("Full"), 0.0f);
		Fallen->SetScalarParameterValue(TEXT("Sway"), 0.0f);
		Fallen->SetVectorParameterValue(TEXT("Laid"), FLinearColor(Slope.Size2D(), Slope.Z, Bigger, High / 100.0));
	}
	Laid->FinishSpawning(Over);
	Fight->HasHisBanner(false);
	Things.Add(TEXT("over him"), Laid);
}

FTransform UHataFlow::ClothOver(const UStaticMesh& Cloth) const
{
	// The mesh stands: the pole goes up along Z, and the cloth hangs beside it, its upper edge 6 cm below the tip.
	const FBox Box = Cloth.GetBoundingBox();
	const FVector UpperEdge(Box.GetCenter().X, 0.0, Box.Max.Z - 6.0), Ground = Floor(PoleAt.GetValue() + PoleFaces * FromThePole);
	const AHataFighter* Dead = Fight->BodyOf(Fight->BossAtTheEnd());
	const FVector Crown = (Dead ? HataShot::HeadOf(*Dead) : Ground + FVector(0.0, 0.0, 100.0)) + FVector(0.0, 0.0, OverHisHead);
	const double Long = (Box.Max.Z - 100.0) * Bigger - BehindHisHead, Steep = FMath::Asin(FMath::Clamp((Crown.Z - Ground.Z) / Long, 0.3, 0.9));      // its lower edge touches the ground
	const FVector Along = FVector::UpVector * FMath::Sin(Steep) - PoleFaces * FMath::Cos(Steep);
	const FQuat Lies = FRotationMatrix::MakeFromZX(Along, FVector::CrossProduct(FVector::UpVector, PoleFaces)).ToQuat();
	return FTransform(Lies, Crown + Along * BehindHisHead - Lies.RotateVector(UpperEdge * Bigger), FVector(Bigger));
}

// The soldiers of both sides. They belong to the picture only, and there are as many as one can see.
void UHataFlow::BothSidesStand()
{
	if (!PoleAt.IsSet()) { return; }
	Fight->PutPlayer(Floor(PoleAt.GetValue() + PoleFaces * BeforeThePole), PoleFaces.Rotation().Yaw + 180.0);
	Fight->Calm(true);
	CoversHim();
	RankAndFile(false);
}

void UHataFlow::RankAndFile(bool bKneel)
{
	for (const TWeakObjectPtr<AHataRoomPerson>& One : Ranks) { if (One.IsValid()) { One->Destroy(); } }
	Ranks.Reset();
	if (!PoleAt.IsSet())
	{
		return;
	}
	const TCHAR* const Bodies[] = {TEXT("SK_red_wall"), TEXT("SK_ferry_folk"), TEXT("SK_red_swarmer"), TEXT("SK_ferry_folk_b"), TEXT("SK_red_sitter_b"), TEXT("SK_ferry_folk_c")};
	const FVector Hero = PoleAt.GetValue() + PoleFaces * BeforeThePole;
	const double Yaw = PoleFaces.Rotation().Yaw;
	for (int32 i = 0; i < RanksDeep * RanksWide; ++i)
	{
		// Behind him two bows, open where one looks along at the man at the pole.
		const int32 Row = i / RanksWide, Along = i % RanksWide;
		const double Turn = Yaw + (Along - (RanksWide - 1) * 0.5) * 25.0 + Row * 12.0, Away = 430.0 + Row * 170.0 + ((i * 37) % 11) * 6.0;
		const FVector Place = Floor(Hero + FRotator(0.0, Turn, 0.0).Vector() * Away);
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Hata/Characters/%s.%s"), Bodies[i % UE_ARRAY_COUNT(Bodies)], Bodies[i % UE_ARRAY_COUNT(Bodies)]));
		const FTransform At(FRotator(0.0, (Hero - Place).Rotation().Yaw + ((i * 53) % 13) - 6.0, 0.0), Place + FVector(0.0, 0.0, 85.0));
		AHataRoomPerson* One = Mesh ? Player->GetWorld()->SpawnActorDeferred<AHataRoomPerson>(AHataRoomPerson::StaticClass(), At) : nullptr;
		if (!One) { continue; }
		One->Body->SetSkeletalMesh(Mesh);
		One->Trunk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		One->Does = bKneel ? TEXT("hub_kneel") : TEXT("soldier_stand");
		One->Seed = static_cast<float>(i + 1);
		One->FinishSpawning(At);
		Ranks.Add(One);
	}
	for (const hata::FighterId Man : Fight->MenOfTheField())
	{
		if (Man != Fight->MenOfTheField()[0]) { Fight->Stage(Man, bKneel ? FString(BindsUp) : StandsThere(Man), {}); }
	}
}

// "All of them at once": the picture is wide then, and it lasts as long as the line. Skipped, it is only done.
void UHataFlow::AllTogether(bool bKneel)
{
	if (Ask != EAsk::Dialogue || !PoleAt.IsSet())
	{
		RankAndFile(bKneel);
		return;
	}
	const std::string Line = Spoken[Staged]->id;
	After(AllAtOnce, [this, bKneel, Line]
	{
		if (Ask != EAsk::Dialogue || SpokenNow >= static_cast<int32>(Spoken.size()) || Ranks.IsEmpty()) { return; }
		RankAndFile(bKneel);
		Say(TEXT("all of them"), bKneel ? TEXT("kneel") : TEXT("rise"));
		if (Spoken[SpokenNow]->id == Line) { ShowAll(); }
	});
}

void UHataFlow::AllKneel() { AllTogether(true); }
void UHataFlow::AllRise() { AllTogether(false); }

// From beside the pole, past him, at all who stand before him.
void UHataFlow::ShowAll()
{
	APlayerController* Owning = Cast<APlayerController>(Player->GetController());
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Side = PoleFaces.RotateAngleAxis(90.0, FVector::UpVector);
	const FVector Eye = PoleAt.GetValue() - PoleFaces * 120.0 + Side * 215.0 + FVector(0.0, 0.0, 235.0), Look = PoleAt.GetValue() + PoleFaces * 560.0 + FVector(0.0, 0.0, 40.0);
	ACameraActor* New = Owning ? Player->GetWorld()->SpawnActor<ACameraActor>(Eye, (Look - Eye).Rotation(), Always) : nullptr;
	if (!New) { return; }
	New->GetCameraComponent()->SetConstraintAspectRatio(false);
	New->GetCameraComponent()->SetFieldOfView(62.0f);
	Owning->SetViewTarget(New);
	if (Owning->PlayerCameraManager) { Owning->PlayerCameraManager->SetGameCameraCutThisFrame(); }
	if (Shot.IsValid()) { HataShot::PutAway(*Shot, true); }
	Shot = New;
	ShotSeen = ShotFrom = AskedSeen = AskedFrom = HataShot::FSubject{nullptr, Look};
	ShotSettles = 0;
}

// He has put his hand on the wrist of the one who writes.
void UHataFlow::StopsTheBrush()
{
	const AHataFighter* Writes = Spoken.empty() ? nullptr : SpeakerHere({Spoken[Staged]});
	if (!Writes || !PoleAt.IsSet()) { return; }
	const FVector Way = Level(Player->Feet() - Writes->Feet(), PoleFaces);
	Fight->PutPlayer(Writes->Feet() + Way * HandOnWrist, Way.Rotation().Yaw + 180.0);
	Fight->Calm(true);
	Say(TEXT("holds his hand"));
}

// The names are on his shoulder now, and the pole is bare.
// The one who has knelt by him gets up and brings it.
void UHataFlow::HandsItOver()
{
	if (!PoleAt.IsSet()) { return; }
	const hata::FighterId Man = Fight->MenOfTheField()[0];
	const FVector ToHim = Level(PoleAt.GetValue() - Player->Feet(), -PoleFaces).RotateAngleAxis(34.0, FVector::UpVector);
	Fight->TakeTheirBanner();
	Fight->Stage(Man, HasIt, FTransform(FRotator(0.0, ToHim.Rotation().Yaw + 180.0, 0.0), Floor(Player->Feet() + ToHim * FromHandToHand)), true);
	RedIn = Fight->BodyOf(Man);
	RedOnHim = 30;
}

void UHataFlow::TakesTheirBanner()
{
	if (!PoleAt.IsSet()) { return; }
	Fight->Stage(Fight->MenOfTheField()[0], StandsThere(Fight->MenOfTheField()[0]), {});
	Player->Visual->Holds(RolledBanner);
	RedIn = Player.Get();
	RedOnHim = 30;
	Say(TEXT("given"), TEXT("the red banner"));
}

// What somebody holds is made when his pose begins, a frame or two later.
void UHataFlow::DyeHisBanner()
{
	if (RedOnHim <= 0 || !RedIn.IsValid()) { return; }
	--RedOnHim;
	UMaterialInterface* Red = LoadObject<UMaterialInterface>(nullptr, RedCloth);
	if (UStaticMeshComponent* Rolled = const_cast<UStaticMeshComponent*>(RedIn->Visual->Thing(RolledBanner)); Rolled && Red)
	{
		for (int32 Slot = 0; Slot < Rolled->GetNumMaterials(); ++Slot)
		{
			const UMaterialInterface* Has = Rolled->GetMaterial(Slot);
			if (Has && Has->GetName().Contains(TEXT("Cloth"))) { Rolled->SetMaterial(Slot, Red); }
		}
		RedOnHim = 0;
	}
}
