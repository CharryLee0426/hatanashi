// Those whom he has beaten, and who have something to say. The fight leaves them as the last blow has thrown them, and nobody can talk with somebody who lies there like the dead: when one of
// them begins to speak, between two pictures, he has sat up, or has turned on his back, and what he fought with lies beside him. How each of them wants to be found is in STORY.md 3 to 11.
#include "HataFlow.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataFlowShot.h"
#include "HataUnits.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include <algorithm>

namespace
{
	enum class EFallenHas : uint8 { Beside, Across, Behind, Upright, Against, Over, Lap };       // what he had: on the ground, over his knees, stuck into the ground at his back, on its feet beside him or at his back, across his belly, between his knees

	struct FFallenPose
	{
		const char* Talk;                                    // how the first line of the talk begins
		const TCHAR* Pose;
		EFallenHas Has = EFallenHas::Beside;
		bool bLies = false;
		bool bHeKneels = false;                              // Sakichi, beside him
	};

	constexpr const TCHAR* FallenSits = TEXT("clip:beaten_sit|hub_slouch");
	constexpr const TCHAR* FallenHead = TEXT("clip:beaten_head|hub_slouch");
	constexpr const TCHAR* FallenLies = TEXT("clip:beaten_lie|hub_lie");

	constexpr FFallenPose FallenPoses[] = {
		{"line_ch2_room_trench", FallenLies, EFallenHas::Over, true},                      // under his bundle
		{"line_ch3_room_bridge", FallenHead, EFallenHas::Across},
		{"line_ch3_room_crossing", FallenLies, EFallenHas::Beside, true, true},
		{"line_ch4_room_ridge", FallenSits, EFallenHas::Behind, false, true},              // against his glaive
		{"line_ch4_room_fallen", FallenSits, EFallenHas::Upright},
		{"line_ch4_room_fence_charger", FallenHead},
		{"line_ch4_room_granary_jar", FallenSits, EFallenHas::Lap},
		{"line_ch4_room_meeting", FallenLies, EFallenHas::Over, true},
		{"line_ch4_room_bamboo", FallenLies, EFallenHas::Beside, true},
		{"line_ch4_room_guard", FallenSits, EFallenHas::Upright},
		{"line_ch5_room_bridge", FallenLies, EFallenHas::Over, true},
		{"line_ch5_room_steps", FallenSits, EFallenHas::Across},
		{"line_ch5_room_drum", FallenSits, EFallenHas::Against},
		{"line_ch5_room_stairs", FallenSits, EFallenHas::Lap},
		{"line_ch5_room_guard", FallenSits, EFallenHas::Beside},
	};
	constexpr int32 HurtAfter = 8;                               // ticks: the blow has met him, and he gives in

	constexpr FFallenPose FallenOther = {"", FallenSits};

	constexpr double FallenTalks = 150.0, FallenBeside = 92.0, FallenKneels = 122.0;       // cm: how far Sakichi stands from a man who sits, from the chest of one who lies, and kneels before one who sits
	constexpr double FallenFar = 3000.0;                     // from further away he has not gone to him

	const FFallenPose& FallenPoseOf(const std::string& Line)
	{
		const FFallenPose* Found = std::find_if(std::begin(FallenPoses), std::end(FallenPoses), [&Line](const FFallenPose& One) { return Line.rfind(One.Talk, 0) == 0; });
		return Found == std::end(FallenPoses) ? FallenOther : *Found;
	}

	// Whoever dies lets go of it, and then nothing on his body says any more what it was.
	struct FFallenHad { const char* Kind; const TCHAR* Mesh; };
	constexpr FFallenHad FallenHad[] = {
		{"enemy_ashigaru_swarmer", TEXT("SM_AshigaruSpear_A")}, {"enemy_spear_wall", TEXT("SM_AshigaruSpear_A")}, {"enemy_archer", TEXT("SM_Bow_A")}, {"enemy_shield_bearer", TEXT("SM_BambooBundle_A")}, {"enemy_musketeer", TEXT("SM_Teppo_A")},
		{"enemy_bomber", TEXT("SM_FirePot_A")}, {"enemy_duelist", TEXT("SM_Katana_A")}, {"enemy_grappler", TEXT("SM_Sasumata_A")}, {"enemy_monk", TEXT("SM_Naginata_A")}, {"enemy_drummer", TEXT("SM_JinDaiko_A")},
	};

	// Names of the script that no sign in a fight shows, and who can be meant: the first that is there.
	struct FFallenVoice { const TCHAR* Speaker; const char* Kinds[3]; };
	constexpr FFallenVoice FallenVoices[] = {{TEXT("无旗兵"), {"enemy_ashigaru_swarmer", "enemy_spear_wall", "enemy_archer"}}, {TEXT("枪足轻"), {"enemy_spear_wall", "enemy_ashigaru_swarmer", nullptr}}};

	UStaticMesh* FallenHeld(const hata::Fighter& F)
	{
		const FFallenHad* Row = std::find_if(std::begin(FallenHad), std::end(FallenHad), [&F](const FFallenHad& One) { return F.def.id == One.Kind; });
		return Row == std::end(FallenHad) ? nullptr : LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Hata/Props/%s.%s"), Row->Mesh, Row->Mesh));
	}

	// The drum hangs on him, and the pots at his belt are no weapon in the hand: what stands beside him now is not on him as well.
	void FallenHasNoMore(const AHataFighter& Body, const UStaticMesh& Mesh)
	{
		TArray<USceneComponent*> Parts;
		Body.Visual->GetChildrenComponents(true, Parts);
		for (USceneComponent* Part : Parts)
		{
			UStaticMeshComponent* Piece = Cast<UStaticMeshComponent>(Part);
			if (Piece && Piece->GetStaticMesh() == &Mesh) { Piece->SetHiddenInGame(true); }
		}
	}

	// Turned so that its longest side goes along Along and the thinnest one up, with its lowest point on Ground.
	FTransform FallenLaid(const UStaticMesh& Mesh, const FVector& Ground, const FVector& Along, const FVector& Up)
	{
		const FBox Box = Mesh.GetBoundingBox();
		const FVector Size = Box.GetSize();
		const int32 Long = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : Size.Y >= Size.Z ? 1 : 2;
		int32 Thin = Long == 0 ? 1 : 0;
		for (int32 i = 0; i < 3; ++i) { if (i != Long && Size[i] < Size[Thin]) { Thin = i; } }
		FVector A = FVector::ZeroVector, B = FVector::ZeroVector;
		A[Long] = B[Thin] = 1.0;
		const FQuat Turn = FRotationMatrix::MakeFromXZ(Along, Up).ToQuat() * FRotationMatrix::MakeFromXZ(A, B).ToQuat().Inverse();
		double Lowest = 0.0;
		for (int32 Corner = 0; Corner < 8; ++Corner)
		{
			const FVector Of(Corner & 1 ? Box.Max.X : Box.Min.X, Corner & 2 ? Box.Max.Y : Box.Min.Y, Corner & 4 ? Box.Max.Z : Box.Min.Z);
			Lowest = FMath::Min(Lowest, Turn.RotateVector(Of - Box.GetCenter()).Z);
		}
		return FTransform(Turn, Ground - FVector(0.0, 0.0, Lowest) - Turn.RotateVector(Box.GetCenter()));
	}
}

// He has gone to him, and the other one has found a way to look at him.
void UHataFlow::FindsHim(const std::string& Line, AHataFighter& Fallen)
{
	const FFallenPose& How = FallenPoseOf(Line);
	const hata::FighterId Id = Fallen.CoreId;
	const bool bSitsAlready = !Fight->World()->Seated(Id).empty();       // by the banner that he has lost
	TalkPartner = &Fallen;
	TalkFallen = &Fallen;
	bFallenLies = How.bLies && !bSitsAlready;
	bByHim = false;
	FallenPose = bSitsAlready ? FString() : FString(How.Pose);
	if (Fight->IsStaged(Id)) { return; }
	const FVector Head = HataShot::HeadOf(Fallen), Hips = Floor(Fallen.Visual->Trunk()), Hero = Player->Feet();
	const FVector ToHim = (Hero - Hips).GetSafeNormal2D(1.0e-4, FVector::ForwardVector);
	const FVector Down = (Fallen.Visual->Trunk() - Head).GetSafeNormal2D(1.0e-4, Fallen.GetActorForwardVector());        // from his head to his feet
	// Where Sakichi has gone: near enough to talk without shouting, on the side from which he came.
	const bool bKneels = How.bHeKneels && !bSitsAlready;
	const FVector Middle = bFallenLies ? (Head + Hips) * 0.5 : Hips;
	const double Away = bFallenLies ? (How.Has == EFallenHas::Over ? FallenTalks : FallenBeside) : bKneels ? FallenKneels : FallenTalks;
	FVector Stands = Hero;
	bool bThere = false;
	if (FVector::Dist2D(Hero, Hips) < FallenFar)
	{
		const FVector First = !bFallenLies ? ToHim : (Down.RotateAngleAxis(90.0, FVector::UpVector) | ToHim) > 0.0 ? Down.RotateAngleAxis(78.0, FVector::UpVector) : Down.RotateAngleAxis(-78.0, FVector::UpVector);
		for (const double Turn : bFallenLies ? TArray<double>{0.0, 180.0, 25.0, -25.0, 155.0, -155.0} : TArray<double>{0.0, 30.0, -30.0, 60.0, -60.0, 95.0, -95.0, 135.0, -135.0, 180.0})
		{
			const FVector Place = Middle + First.RotateAngleAxis(Turn, FVector::UpVector) * Away;
			double MissedBy = 0.0;
			Fight->Ground().FindWay(Hero, Place, MissedBy);
			bool bClear = MissedBy < 45.0;
			for (const hata::Fighter& F : Fight->World()->Fighters())
			{
				const AHataFighter* Other = F.id == Id || F.id == Player->CoreId ? nullptr : Fight->BodyOf(F.id);
				bClear &= !Other || Other->IsHidden() || (FVector::Dist2D(Other->Visual->Trunk(), Place) > 65.0 && FVector::Dist2D(Other->Feet(), Place) > 50.0);
			}
			if (bClear)
			{
				Stands = Floor(Place);
				bThere = true;
				break;
			}
		}
	}
	if (bThere)
	{
		Fight->PutPlayer(Stands, ((bFallenLies ? Head : Hips) - Stands).Rotation().Yaw);
		Player->Visual->Rests(true, true);
		if (bKneels) { Player->Visual->Kneels(true, true); }
		bByHim = bKneels;
	}
	if (bSitsAlready) { return; }

	const hata::Fighter* Himself = Fight->World()->Find(Id);
	UStaticMesh* Had = Himself ? FallenHeld(*Himself) : nullptr;
	const FVector Faces = bFallenLies ? Down : (Stands - Hips).GetSafeNormal2D(1.0e-4, ToHim).RotateAngleAxis(16.0, FVector::UpVector);
	const FVector Right = Faces.RotateAngleAxis(90.0, FVector::UpVector);
	const bool bDrum = Himself && Himself->def.id == "enemy_drummer";
	Fight->Stage(Id, FallenPose, FTransform(Faces.Rotation(), Hips), bDrum);             // his sticks he keeps
	Say(TEXT("found"), Fallen.DisplayName.ToString() + (bFallenLies ? TEXT(" lies there") : TEXT(" has sat up")));
	if (!Had) { return; }
	FallenHasNoMore(Fallen, *Had);
	const FString Key = FString::Printf(TEXT("of the fallen %d"), Id), What = Had->GetName();
	const FBox Box = Had->GetBoundingBox();
	const bool bLong = Box.GetExtent().GetMax() > 60.0;
	const auto OnItsFeet = [&](const FVector& Place, const FVector& Looks) { PutMesh(Key, *What, FTransform(Looks.Rotation(), Floor(Place) - FVector(0.0, 0.0, Box.Min.Z))); };
	switch (How.Has)
	{
	case EFallenHas::Behind:
	{
		const FVector Leans = (FVector::UpVector * 0.99 - Faces * 0.10).GetSafeNormal();
		FTransform Stuck = FallenLaid(*Had, Floor(Hips - Faces * 27.0 + Right * 6.0), Leans, Right);
		Stuck.AddToTranslation(FVector(0.0, 0.0, -12.0));
		PutMesh(Key, *What, Stuck);
		break;
	}
	case EFallenHas::Across: PutMesh(Key, *What, FallenLaid(*Had, Hips + Faces * 33.0 + FVector(0.0, 0.0, 40.0), Right.RotateAngleAxis(-7.0, FVector::UpVector), FVector::UpVector)); break;
	case EFallenHas::Over: PutMesh(Key, *What, FallenLaid(*Had, Hips + Faces * 14.0 + FVector(0.0, 0.0, 22.0), Right.RotateAngleAxis(14.0, FVector::UpVector), FVector::UpVector)); break;
	case EFallenHas::Upright: OnItsFeet(Hips + Right * 78.0 - Faces * 12.0, Right); break;
	case EFallenHas::Against: OnItsFeet(Hips - Faces * 52.0, Faces); break;
	case EFallenHas::Lap: OnItsFeet(Hips + Faces * 30.0, Faces); break;
	default:
	{
		// Not under him and not under Sakichi: on the side of his right hand, or on the other one when Sakichi is there.
		const double Side = ((Stands - Hips) | Right) > 40.0 ? -1.0 : 1.0;
		PutMesh(Key, *What, FallenLaid(*Had, Floor(Hips + Right * Side * (bLong ? 74.0 : 58.0) + Faces * (bFallenLies ? -10.0 : 18.0)), Faces.RotateAngleAxis(Side * 9.0, FVector::UpVector), FVector::UpVector));
	}
	}
}

// Whether that voice can be the one of such a man. OneOfTheirs: the nearest of those who still stand there, before the first blow.
bool UHataFlow::SpeaksFor(const FString& Who, const std::string& Kind)
{
	const FFallenVoice* Row = std::find_if(std::begin(FallenVoices), std::end(FallenVoices), [&Who](const FFallenVoice& One) { return Who == One.Speaker; });
	return Row != std::end(FallenVoices) && std::any_of(std::begin(Row->Kinds), std::end(Row->Kinds), [&Kind](const char* One) { return One && Kind == One; });
}

AHataFighter* UHataFlow::OneOfTheirs(const FString& Who) const
{
	AHataFighter* Nearest = nullptr;
	if (Now != EStage::Room || !Fight.IsValid() || !Fight->World() || Fight->StepsDone() > 0) { return nullptr; }
	for (const hata::Fighter& F : Fight->World()->Fighters())
	{
		AHataFighter* Body = F.team == hata::Team::Enemy && hata::InFight(F) && SpeaksFor(Who, F.def.id) ? Fight->BodyOf(F.id) : nullptr;
		if (Body && !Body->IsHidden() && (!Nearest || FVector::Dist2D(Body->Feet(), Player->Feet()) < FVector::Dist2D(Nearest->Feet(), Player->Feet()))) { Nearest = Body; }
	}
	return Nearest;
}

// He, whatever the talk has made of him.
HataShot::FSubject UHataFlow::Beaten() const
{
	HataShot::FSubject Out{TalkFallen.Get()};
	Out.bLies = bFallenLies;
	Out.bFace = !bFallenLies;                                     // close, from as low as he sits
	return Out;
}

// Over the shoulder of somebody who stands one sees of a man on the ground a small head behind a large leg: only when both are down it is a picture of both.
void UHataFlow::FrameHim()
{
	const HataShot::FSubject Him = Beaten();
	Frame(Him, bFallenLies || bByHim ? HataShot::FSubject{Player.Get()} : Him);
}

void UHataFlow::LeaveHimThere()
{
	TickFallen(nullptr);                                         // he stays as he is, and is silent
	TalkFallen.Reset();
	FallenPose.Reset();
	bFallenLies = bByHim = false;
}

void UHataFlow::TickFallen(const AHataFighter* Speaker)
{
	if (TalkFallen.IsValid() && !FallenPose.IsEmpty() && Fight.IsValid()) { Fight->Shows(TalkFallen->CoreId, Speaker == TalkFallen ? HataShot::Speaking(FallenPose) : FallenPose); }
}

// ---- The men of a boss ------------------------------------------------------------------------------------------------------------------------------------------

// The rules have one of them out until the banner changes hands. One sees him go down on one knee with his hand where it hurts, and he stays there and breathes; when they call him he gets up.
void UHataFlow::TickHurt()
{
	if (Now != EStage::Room || !Fight.IsValid() || !Fight->World() || PoleAt.IsSet()) { return; }
	for (const hata::FighterId Man : Fight->MenOfTheField())
	{
		const hata::Fighter* F = Fight->World()->Find(Man);
		const AHataFighter* Body = Fight->BodyOf(Man);
		const bool bDown = F && F->phase == hata::Phase::Dead;
		if (!bDown) { StruckAt.Remove(Man); }
		if (!Body || bDown == Hurt.Contains(Man)) { continue; }
		const int64 Step = static_cast<int64>(Fight->StepsDone());
		if (bDown && (F->hitstop > 0 || Step < StruckAt.FindOrAdd(Man, Step) + HurtAfter)) { continue; }
		const FString Key = FString::Printf(TEXT("of the hurt %d"), Man);
		if (bDown)
		{
			Hurt.Add(Man);
			Fight->Stage(Man, TEXT("clip:hurt_kneel|hub_kneel"), {});
			const FVector Feet = Fight->FeetOf(Man), Faces = Body->GetActorForwardVector().GetSafeNormal2D();
			if (UStaticMesh* Had = FallenHeld(*F)) { PutMesh(Key, *Had->GetName(), FallenLaid(*Had, Floor(Feet + Faces.RotateAngleAxis(90.0, FVector::UpVector) * 62.0), Faces.RotateAngleAxis(14.0, FVector::UpVector), FVector::UpVector)); }
			Say(TEXT("hurt"), Body->DisplayName.ToString());
		}
		else
		{
			Hurt.Remove(Man);
			Fight->Unstage(Man);
			TWeakObjectPtr<AActor> Weapon;
			if (Things.RemoveAndCopyValue(Key, Weapon) && Weapon.IsValid()) { Weapon->Destroy(); }
			Say(TEXT("hurt"), Body->DisplayName.ToString() + TEXT(" gets up"));
		}
	}
}

// The last thing that a boss says who still sits where he fell, when somebody lies there because of him. It is written for the phase that ends with him.
bool UHataFlow::CallsTheHurt()
{
	const hata::BossDef* Boss = Fight->Boss();
	const int32 Last = Boss ? static_cast<int32>(Boss->phases.size()) : 0;
	const std::vector<const hata::LineDef*> Calls = hata::SelectScene(Session().Script(), Session().Profile(), Session().Profile().lastRun, "boss_phase", Last);
	return !Hurt.IsEmpty() && !Calls.empty() && Calls.front()->phase == Last && SayAside("boss_phase", Session().Profile().lastRun, nullptr, Last);
}
