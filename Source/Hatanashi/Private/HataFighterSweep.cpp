// The monk's sweeps carry him forward while they can hit, so the rules hurt whoever stands far away some ticks later than somebody near, and whoever stands beside
// him with the same tick as somebody before him. A clip has one frame in which the blade goes by one man. So the picture is moved: it goes past him in the
// tick in which he is hurt, wherever he is, and the feet do not mind, because they are off the ground all that time (anim_keys.py, `seeks`).
#include "HataFighterVisual.h"
#include "HataAnimClips.h"
#include "HataFighter.h"
#include "HataUnits.h"
#include "Hata/Combat.h"

namespace
{
	constexpr float SweepAir = 0.9f;                 // of the wind-up: from there on both feet are off the ground
	constexpr float SweepSwift = 3.0f;               // frames a tick at most, when he for whom it is meant has moved
	constexpr float SweepOut = 1.5f;                 // the same once the blade is past him
	constexpr double SweepManRadius = 0.4;
	constexpr double SweepTurns = 0.6, SweepTurnsMost = 45.0;               // he turns to him in the air, for the blade is longest before him: this share of the way, in degrees
	constexpr float SweepTurnsBack = 14.0f;          // ticks
	constexpr float SweepSettles = 0.75f;            // frames a tick: whoever was hurt by the last of it has stopped the monk far ahead of his feet, and he must not be torn back

	double SweepAzimuth(const FVector2D& Facing, const FVector2D& To)       // degrees, to the left
	{
		return FMath::RadiansToDegrees(FMath::Atan2(FVector2D::CrossProduct(Facing, To), Facing | To));
	}

	bool SweepTouches(const hata::MoveDef& Move, const FVector2D& Facing, const FVector2D& To, double Radius)
	{
		const double Away = To.Size();
		return Away <= Move.range + Radius && Away >= Move.innerRadius && FMath::Abs(SweepAzimuth(Facing, To)) <= Move.arcDegrees * 0.5 + FMath::RadiansToDegrees(Radius / FMath::Max(Away, Radius));
	}

	float SweepFrame(const FHataAnimClip& Clip, double Azimuth)
	{
		// Five frames, for a man at the right, half right, ahead, half left and at the left.
		const double Place = FMath::Clamp((Azimuth + 90.0) / 45.0, 0.0, 3.999);
		const int32 First = FMath::FloorToInt32(Place);
		return FMath::Lerp(Clip.Passes[First], Clip.Passes[First + 1], static_cast<float>(Place - First));
	}
}

// The frame of a clip that seeks him; Share is how much of the phase is over, as ChooseMove counts it.
float UHataFighterVisual::Seek(const hata::Fighter& Fighter, const FHataAnimClip& Clip, float Time, float Share, bool bBegins, float Ticks)
{
	using hata::Phase;
	const hata::MoveDef& Move = Fighter.def.moves[Fighter.moveIndex];
	const float End = Clip.Startup + Clip.Active;
	const int32 Last = FMath::Max<int32>(Move.active, 1) - 1;
	// Behind him it goes on at the pace that is left. The blow that has met him has cost the monk the step of that tick, so the picture waits for it as well.
	const auto Behind = [&](float At)
	{
		const float From = Sought.Tick + (Sought.bMet ? 1.0f : 0.0f);
		return FMath::Min(Sought.Frame + FMath::Min((End - Sought.Frame) / FMath::Max(Last + 1.0f - From, 1.0f), SweepOut) * FMath::Max(At - From, 0.0f), End);
	};
	if (bBegins)
	{
		Sought = FSought();
		Sought.Frame = Clip.Passes[2];
	}
	if (Fighter.phase != Phase::Startup && Fighter.phase != Phase::Active)
	{
		const float From = Sought.bPassed ? Behind(Last + 1.0f) : Sought.Shown >= 0.0f ? Sought.Shown : End;
		const float Length = Move.recovery, First = FMath::Min((End - From) / SweepSettles, Length * 0.5f);
		Sought.Turned = Fighter.phase == Phase::Recovery ? 1.0f - FMath::SmoothStep(0.0f, FMath::Min(SweepTurnsBack, Length), Time) : 0.0f;
		if (First > 0.0f && Fighter.phase == Phase::Recovery)
		{
			return Time < First ? From + (End - From) * Time / First : End + (Clip.Frames - End) * FMath::Clamp((Time - First) / (Length - First), 0.0f, 1.0f);
		}
		return From + (Clip.Frames - From) * Share;
	}
	const bool bActive = Fighter.phase == Phase::Active;
	const AActor* Foe = Sought.bPassed ? nullptr : Opponent();
	if (Foe)
	{
		const hata::CombatWorld* World = FightWorld();
		const AHataFighter* Actor = Cast<AHataFighter>(Foe);
		const hata::Fighter* Him = World && Actor ? World->Find(Actor->CoreId) : nullptr;
		const hata::Vec2 Stands = Him ? Him->position : HataUnits::ToCore(Foe->GetActorLocation());
		const FVector2D Facing(Fighter.facing.x, Fighter.facing.y), Gap(Stands.x - Fighter.position.x, Stands.y - Fighter.position.y);
		const double Radius = Him ? Him->def.radius : SweepManRadius, Step = Move.lunge / (Last + 1.0);
		// The rules look whom it touches before they carry him on, except for the tick that stops him because it has.
		const int32 First = bActive ? FMath::Min<int32>(Fighter.phaseTick, Last) : 0;
		const double Gone = bActive && Fighter.hitstop <= 0 ? -Step : 0.0;
		const auto To = [&](int32 Tick) { return Gap - Facing * (Gone + Step * (Tick - First)); };
		int32 Tick = First;
		while (Tick <= Last && !SweepTouches(Move, Facing, To(Tick), Radius))
		{
			++Tick;
		}
		if (Tick > Last)                                 // it will not touch him: the blade goes by where he is nearest to it
		{
			Tick = To(First).Size() > Move.range ? Last : First;
		}
		Sought.Tick = Tick;
		const double Azimuth = SweepAzimuth(Facing, To(Tick));
		Sought.Turn = FMath::Clamp(Azimuth * SweepTurns, -SweepTurnsMost, SweepTurnsMost);
		Sought.Frame = SweepFrame(Clip, Azimuth - Sought.Turn);
	}
	Sought.bPassed |= bActive && Time >= Sought.Tick;
	const float Air = SweepAir * Clip.Startup;
	if (Sought.bPassed)
	{
		Sought.Turned = 1.0f;
		Sought.bMet |= bActive && Fighter.hitstop > 0 && Fighter.phaseTick <= Sought.Tick;
		return Sought.Shown = Behind(Time);
	}
	const float From = FMath::Max(Sought.Frame * Clip.Startup / (Clip.Startup + Sought.Tick), FMath::Min(Sought.Frame, Air));
	const float Want = bActive ? From + (Sought.Frame - From) * Time / FMath::Max(Sought.Tick, 1.0f) : From * Share;
	Sought.Shown = Sought.Shown < 0.0f ? Want : FMath::Clamp(Want, Sought.Shown, Sought.Shown + SweepSwift * FMath::Max(Ticks, 0.0f));
	Sought.Turned = FMath::SmoothStep(Air, FMath::Max(Sought.Frame, Air + 1.0f), Sought.Shown);
	return Sought.Shown;
}
