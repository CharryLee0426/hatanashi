#pragma once
// The fan on the ground under a sweep that cannot be dodged, and the rule behind it (SectorTouches in HataCore). No Unreal types: Tests/Core holds the two together.
#include "Hata/Combat.h"
#include <algorithm>
#include <cmath>

namespace HataFx
{
// Half: radians. Most sweeps are a plain fan round the place where he stands; its sides are drawn where the blade itself ends, and a body's radius further out it
// still hurts. One with a ring or a step forward is drawn as it is, with all that (bPlain false).
struct FSweep
{
	float Reach = 0.0f, Inner = 0.0f, Run = 0.0f, Ticks = 1.0f, Half = 0.0f, Body = 0.0f;
	bool bPlain = true;
};

inline FSweep SweepOf(const hata::MoveDef& Move, float Radius)
{
	FSweep Sweep;
	Sweep.Reach = Move.range + Radius;
	Sweep.Inner = Move.innerRadius;
	Sweep.Ticks = static_cast<float>(std::max(Move.active, 1));
	Sweep.Run = Move.lunge * (Sweep.Ticks - 1.0f) / Sweep.Ticks;          // the core looks for somebody before the last step
	Sweep.Half = Move.arcDegrees * 0.5f * 3.14159265f / 180.0f;
	Sweep.bPlain = Sweep.Inner <= 0.0f && Sweep.Run <= 0.0f;
	Sweep.Body = Sweep.bPlain ? 0.0f : Radius;
	return Sweep;
}

// The lane under a charge: how far whoever runs still hits, and as wide as he is with his weapon. Metres; Off: from his middle to where it begins. `Struck` is the radius
// of whoever is hit, `Left` the share of his run that is still to come. The longest charge of a fighter counts, so that a feint draws the same one.
struct FCharge { float Off = 0.0f, Long = 0.0f, Wide = 0.0f; };

inline FCharge ChargeOf(const hata::FighterDef& Def, float Struck, float Left)
{
	FCharge Lane;
	Lane.Off = Def.radius * 0.6f;
	Lane.Wide = Def.radius + 0.42f;
	for (const hata::MoveDef& Move : Def.moves)
	{
		const float Ticks = static_cast<float>(std::max(Move.active, 1));      // the core looks for somebody before the last step, as in ReachOf (Ai.cpp)
		if (Move.telegraph == hata::Telegraph::Charge) { Lane.Long = std::max(Lane.Long, Move.range + Move.lunge * Left * (Ticks - 1.0f) / Ticks + Struck - Lane.Off); }
	}
	return Lane;
}

struct FSweepAt { float Edge = 0.0f, Fill = 0.0f; };

// AtX, AtY: metres from where he winds up, X ahead of him. Lit where Edge is negative.
inline FSweepAt SweepAt(const FSweep& Sweep, float AtX, float AtY)
{
	using std::abs; using std::max; using std::min; using std::sqrt;
	const auto saturate = [](float Value) { return std::clamp(Value, 0.0f, 1.0f); };
	const float Reach = Sweep.Reach, Inner = Sweep.Inner, Run = Sweep.Run, Ticks = Sweep.Ticks, Body = Sweep.Body, HalfCos = std::cos(Sweep.Half), HalfSin = std::sin(Sweep.Half);
#include "HataFxSweep.inl"
	return {Edge, Fill};
}
}
