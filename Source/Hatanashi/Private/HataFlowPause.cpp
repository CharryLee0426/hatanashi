// The talk between two phases of a boss. The field stands still, and the most important sentences of a fight are said there: so one sees who says them. The
// two are drawn apart from each other, for a blow has just met and they stand breast to breast; the rules have everybody where he was, and when the field
// goes on, he is there again, with the camera, the lock and the direction of the stick as they were.
#include "HataFlow.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFlowShot.h"
#include "HataUnits.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"

namespace
{
	const FString PauseSpeaks = TEXT("speaks"), PauseHears;                        // of the "states" in Content/Data/bodies; whoever has none, or listens, stands ready
	constexpr double PauseApart = 235.0;                     // cm between him and whoever speaks: over the shoulder of the one the other can be seen down to his belt
	constexpr double PauseGuns = 620.0;                      // cm: from so far one sees a row of guns

	// A line that comes from somewhere where nobody can be seen, and what one sees meanwhile: the places of this name on the map.
	struct FFromAfar { const char* Line; const TCHAR* Point; };
	constexpr FFromAfar PauseLooks[] = {{"line_ch2_gensai_phase_2_01", TEXT("lane")}};

	// He speaks to somebody else than the player, and when he has said the name, one sees that man.
	constexpr const char* PauseCalls[] = {"line_ch5_genkei_phase_3_02", "line_ch5_genkei_phase_3_again", "line_ch5_genkei_phase_4_02", "line_ch5_genkei_phase_4_scarf_01"};
	constexpr float PauseNamed = 1.7f;                       // seconds
}

TArray<hata::FighterId> UHataFlow::WhoSpeaks() const
{
	TArray<hata::FighterId> Out;
	const auto Add = [&Out, this](const AHataFighter* Mouth)
	{
		if (Mouth && Mouth != Player && Mouth->CoreId != hata::kNoFighter && Fight->BodyOf(Mouth->CoreId) == Mouth) { Out.AddUnique(Mouth->CoreId); }
	};
	for (const FAside& One : Asides) { if (One.Scene == "boss_phase") { Add(One.Mouth.Get()); } }
	const hata::Fighter* Stands = Fight->BossStands();
	if (Out.IsEmpty() && Stands) { Out.Add(Stands->id); }
	return Out;
}

void UHataFlow::StandForTheTalk()
{
	const APlayerController* Owning = Player.IsValid() ? Cast<APlayerController>(Player->GetController()) : nullptr;
	const TArray<hata::FighterId> Who = WhoSpeaks();
	if (bPaused || !Owning || Who.IsEmpty())
	{
		return;
	}
	bPaused = true;
	PauseView = Owning->GetControlRotation();
	ShotWith.Reset();
	Fight->StandApart(Who, PauseApart);
	// What was still being said when it happened stands there for a moment. One sees already who will speak next.
	if (AsideFor > 0.0f) { SeeWhoSpeaks(FString(), Fight->BodyOf(Who[0])); }
}

void UHataFlow::SeeWhoSpeaks(const FString& Line, AHataFighter* Mouth)
{
	HataShot::FSubject Hero{Player.Get()};
	Hero.bFree = true;
	if (PauseVoice.IsValid()) { Fight->Shows(PauseVoice->CoreId, PauseHears); }
	PauseVoice = Mouth;
	PauseCall = 0.0f;
	if (!Mouth)
	{
		const std::string Id = HataUnits::ToStd(Line);
		for (const FFromAfar& One : PauseLooks)
		{
			FVector Middle = FVector::ZeroVector;
			int32 Count = 0;
			for (const AHataMarker* Marker : Markers)
			{
				if (Id == One.Line && Marker && Marker->Kind == EHataMarker::Point && Marker->IdText() == One.Point) { Middle += Marker->GetActorLocation(); ++Count; }
			}
			if (Count > 0)
			{
				HataShot::FSubject There{nullptr, Middle / Count + FVector(0.0, 0.0, 120.0)};
				There.Away = PauseGuns;
				Cut(There, Hero);
			}
		}
		return;
	}
	if (Mouth == Player)
	{
		const hata::Fighter* Boss = Fight->BossStands();
		Cut(Hero, Boss ? HataShot::FSubject{Fight->BodyOf(Boss->id)} : Hero);
		return;
	}
	const FVector Way = Mouth->GetActorLocation() - Player->GetActorLocation();
	Fight->Shows(Player->CoreId, FString(), Way.Rotation().Yaw);       // two can speak one after the other: he looks at the one who does
	Fight->Shows(Mouth->CoreId, Line.IsEmpty() ? PauseHears : PauseSpeaks, Way.Rotation().Yaw + 180.0);
	// Whoever is no part of the fight any more says it from where he lies.
	const hata::Fighter* Himself = Fight->World()->Find(Mouth->CoreId);
	HataShot::FSubject Seen{Mouth};
	Seen.bLies = Himself && Himself->phase == hata::Phase::Dead && !Fight->IsStaged(Mouth->CoreId);
	// Over his shoulder one looks at whoever faces him, and whoever has been turned round just now does. Somebody who sits on the ground can look elsewhere: he is seen from where he looks.
	const bool bFacesHim = Fight->IsStaged(Mouth->CoreId) || (HataShot::FaceOf(*Mouth).GetSafeNormal2D() | -Way.GetSafeNormal2D()) > 0.5;
	Seen.bFree = true;
	if (!bFacesHim || !Cut(Seen, Hero)) { Cut(Seen, Seen); }
	const std::string Id = HataUnits::ToStd(Line);
	if (std::any_of(std::begin(PauseCalls), std::end(PauseCalls), [&Id](const char* One) { return Id == One; })) { PauseCall = PauseNamed; }
}

// Those whom he has called, a moment after he has said their names.
void UHataFlow::SeeWhomHeCalls(float DeltaSeconds)
{
	if (PauseCall <= 0.0f || (PauseCall -= DeltaSeconds) > 0.0f)
	{
		return;
	}
	const hata::Fighter* Boss = Fight->BossStands();
	const AHataFighter* Nearest = nullptr;
	bool bLies = false;
	for (const hata::Fighter& F : Fight->World()->Fighters())
	{
		const AHataFighter* Body = Boss && F.id != Boss->id && F.team == Boss->team ? Fight->BodyOf(F.id) : nullptr;
		if (Body && !Body->IsHidden() && (!Nearest || FVector::Dist2D(Body->Feet(), Player->Feet()) < FVector::Dist2D(Nearest->Feet(), Player->Feet())))
		{
			Nearest = Body;
			bLies = F.phase == hata::Phase::Down || F.phase == hata::Phase::Dead;
		}
	}
	if (Nearest)
	{
		HataShot::FSubject Called{Nearest};
		Called.bLies = bLies;
		Called.bFree = true;
		Cut(Called, Called);
	}
}

void UHataFlow::BackToTheFight()
{
	if (!bPaused)
	{
		return;
	}
	bPaused = false;
	PauseCall = 0.0f;
	Fight->StandAsBefore();
	if (APlayerController* Owning = Player.IsValid() ? Cast<APlayerController>(Player->GetController()) : nullptr) { Owning->SetControlRotation(PauseView); }
	EndShot(0.0f);
	ShotWith.Reset();
}
