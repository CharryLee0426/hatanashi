#pragma once
// The lane of a volley as the ground shows it, and the rule behind it (Covers and Sheltered in HataCore). No Unreal types: Tests/Core holds the two together.
#include "Hata/Combat.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace HataFx
{
// Metres along the lane from the guns, metres aside, half its width; w: 1, there is one. y grows to the right of the way in which it flies, as in the engine.
struct FLaneStop { float x = 0.0f, y = 0.0f, z = 0.0f, w = 0.0f; };
struct FLane { float Long = 0.0f, Wide = 0.0f; std::array<FLaneStop, 4> Stops{}; };
// Metres to each side. A lane that is narrower is that of a single gunner: the ground shows it as the light that falls through his slit, with one line in it. A wider
// one belongs to a row of guns and has borders and arrows.
inline constexpr float NarrowLane = 1.0f;
struct FLaneAt { float Edge = 0.0f, Shade = 0.0f; };

// Those covers that take a part out of this lane, the nearest first. One that stands wholly in the shelter of another adds nothing. More than four in one lane:
// the far ones are left out, and there the ground says "danger" where there is none, never the other way round.
inline FLane LaneOf(const hata::HazardDef& Def, const std::vector<hata::Prop>& Props)
{
	FLane Lane;
	const hata::Vec2 Line = Def.to - Def.from;
	Lane.Long = hata::Length(Line);
	Lane.Wide = Def.radius;
	if (!Def.lane || Lane.Long < 0.01f)
	{
		return Lane;
	}
	const hata::Vec2 Way = Line * (1.0f / Lane.Long);
	std::vector<FLaneStop> Found;
	for (const hata::Prop& P : Props)
	{
		const hata::Vec2 Off = P.position - Def.from;
		const float Along = Off.x * Way.x + Off.y * Way.y, Aside = Off.x * Way.y - Off.y * Way.x;       // the y axis of the core points to the left in the engine
		if (P.def.kind == hata::PropKind::Cover && Along > 0.0f && Along < Lane.Long && std::fabs(Aside) < Def.radius + P.def.radius)
		{
			Found.push_back({Along, Aside, P.def.radius, 1.0f});
		}
	}
	std::stable_sort(Found.begin(), Found.end(), [](const FLaneStop& A, const FLaneStop& B) { return A.x < B.x; });
	std::size_t Kept = 0;
	for (const FLaneStop& One : Found)
	{
		const bool bHidden = std::any_of(Lane.Stops.begin(), Lane.Stops.begin() + Kept, [&One](const FLaneStop& K) { return One.y - One.z >= K.y - K.z && One.y + One.z <= K.y + K.z; });
		if (!bHidden && Kept < Lane.Stops.size())
		{
			Lane.Stops[Kept++] = One;
		}
	}
	return Lane;
}

// Lit where Edge is negative.
inline FLaneAt LaneAt(const FLane& Lane, float AlongX, float AsideY)
{
	using std::abs; using std::max; using std::min;
	const float Long = Lane.Long, Wide = Lane.Wide;
	const auto& Stops = Lane.Stops;
#include "HataFxLane.inl"
	return {Edge, Shade};
}
}
