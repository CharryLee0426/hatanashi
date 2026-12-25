// What has happened to things and ground since the last frame. See the header.
#include "HataFxWatch.h"
#include "HataFxLane.h"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace
{
	using EFxNews = FHataFxNews::EKind;

	float FxDot(hata::Vec2 A, hata::Vec2 B) { return A.x * B.x + A.y * B.y; }
	float FxCross(hata::Vec2 A, hata::Vec2 B) { return A.x * B.y - A.y * B.x; }
	bool FxFlies(const hata::Prop& P) { return FxDot(P.velocity, P.velocity) > 0.0001f; }
	bool FxIsBanner(const hata::Prop& P) { return P.def.kind == hata::PropKind::Banner && P.def.tag == "banner"; }                // of a bearer, as CombatWorld::Bear plants it
	bool FxIsFieldBanner(const hata::Prop& P) { return P.def.kind == hata::PropKind::Banner && P.def.tag == "field_banner"; }
	bool FxCanBreak(const hata::PropDef& D) { return D.hits > 0 || (D.posture > 0.0f && D.kind != hata::PropKind::Cover); }

	FHataFxNews FxOfGround(EFxNews Kind, const hata::Hazard& H, bool bBlast, hata::Tick Late)
	{
		FHataFxNews News;
		News.Kind = Kind;
		News.Id = H.id;
		News.At = H.def.from;
		News.Ground = H.def;
		News.bBlast = bBlast;
		News.Late = FMath::Max(Late, 0);
		return News;
	}

	FHataFxNews FxOfThing(EFxNews Kind, const hata::Prop& P, hata::Vec2 At, hata::Tick Late = 0)
	{
		FHataFxNews News;
		News.Kind = Kind;
		News.Id = P.id;
		News.At = At;
		News.Prop = P.def;
		News.Late = FMath::Max(Late, 0);
		return News;
	}
}

void FHataFxWatch::Forget()
{
	Grounds.Reset();
	Things.Reset();
	Heard = -1;
}

TArray<FHataFxNews> FHataFxWatch::Look(hata::Tick Now, const std::vector<hata::Prop>& Props, const std::vector<hata::Hazard>& Hazards,
	const std::vector<hata::WorldEvent>& Events, TFunctionRef<bool(hata::FighterId)> bInFight)
{
	TArray<FHataFxNews> News;
	// ---- Ground. A hazard strikes on the step after the last one of its warning; then its age is warn + 1.
	const auto Strike = [&News](FGroundSeen& Seen, const hata::Hazard& H, hata::Tick Age)
	{
		Seen.bStruck = true;
		News.Add(FxOfGround(H.def.lane ? EFxNews::LaneFires : EFxNews::CircleStrikes, H, Seen.bBlast, Age - H.def.warn - 1));
	};
	TSet<int32> Here;
	for (const hata::Hazard& H : Hazards)
	{
		Here.Add(H.id);
		FGroundSeen* Seen = Grounds.Find(H.id);
		if (!Seen)
		{
			Seen = &Grounds.Add(H.id);
			Seen->bBlast = std::any_of(Props.begin(), Props.end(), [&H](const hata::Prop& P) { return P.circle == H.id; });
			if (H.def.warn > 0)
			{
				News.Add(FxOfGround(H.def.lane ? EFxNews::LaneLit : EFxNews::CircleLit, H, Seen->bBlast, H.age - 1));
			}
		}
		if (H.def.lane && !Seen->bFinal && H.def.thick > 0 && H.def.warn > 0 && H.age >= H.def.warn - H.def.thick)
		{
			Seen->bFinal = true;
			if (H.age <= H.def.warn)
			{
				News.Add(FxOfGround(EFxNews::LaneFinal, H, false, H.age - (H.def.warn - H.def.thick)));
			}
		}
		if (!Seen->bStruck && H.age > H.def.warn)
		{
			Strike(*Seen, H, H.age);
		}
		Seen->Last = H;
		Seen->At = Now;
	}
	for (auto It = Grounds.CreateIterator(); It; ++It)
	{
		if (!Here.Contains(It.Key()))
		{
			const hata::Tick Age = It.Value().Last.age + Now - It.Value().At;
			if (!It.Value().bStruck && Age > It.Value().Last.def.warn)        // a blast lasts one step, so nobody ever sees it in the list
			{
				Strike(It.Value(), It.Value().Last, Age);
			}
			It.RemoveCurrent();
		}
	}

	// ---- Things
	Here.Reset();
	TSet<int32> Struck;                                        // hits that the lists have shown already
	for (const hata::Prop& P : Props)
	{
		Here.Add(P.id);
		FThingSeen* Seen = Things.Find(P.id);
		const bool bPot = P.def.kind == hata::PropKind::Pot;
		if (!Seen)
		{
			Seen = &Things.Add(P.id);
			Seen->From = P.position;
			if (bPot && FxFlies(P))
			{
				const hata::Tick Flown = FMath::Max(Now - P.since, 0);
				Seen->From = P.position + P.velocity * (-hata::kFixedDt * Flown);
				News.Add(FxOfThing(EFxNews::Thrown, P, Seen->From, Flown));
			}
			else if (bPot)
			{
				News.Add(FxOfThing(EFxNews::Landed, P, P.position, Now - P.since - P.def.blast.flight));       // dropped, or the flight was missed
			}
			else if (FxIsBanner(P))
			{
				News.Add(FxOfThing(EFxNews::Planted, P, P.position, Now - P.since));
			}
		}
		else
		{
			const hata::Prop& Old = Seen->Last;
			if (bPot && FxFlies(P) && (!FxFlies(Old) || P.by != Old.by))
			{
				Seen->bKicked = true;
				Seen->From = Old.position;
				News.Add(FxOfThing(EFxNews::Kicked, P, Old.position));
			}
			else if (bPot && !FxFlies(P) && FxFlies(Old) && !Seen->bKicked)
			{
				News.Add(FxOfThing(EFxNews::Landed, P, P.position));
			}
			if (P.def.kind == hata::PropKind::Keg && P.circle >= 0 && Old.circle < 0)
			{
				Struck.Add(P.id);
				News.Add(FxOfThing(EFxNews::KegLit, P, P.position));
			}
			else if (P.hitsLeft < Old.hitsLeft || P.worn > Old.worn)
			{
				Struck.Add(P.id);
				News.Add(FxOfThing(EFxNews::Hit, P, P.position));
			}
			if (P.given && !Old.given)
			{
				News.Add(FxOfThing(EFxNews::GivenUp, P, P.position));
			}
		}
		Seen->Last = P;
		Seen->At = Now;
	}
	for (auto It = Things.CreateIterator(); It; ++It)
	{
		if (Here.Contains(It.Key()))
		{
			continue;
		}
		const hata::Prop& Old = It.Value().Last;
		const auto Tells = [&](hata::WorldEventKind Kind) { return std::any_of(Events.begin(), Events.end(), [&](const hata::WorldEvent& E) { return E.kind == Kind && E.thing == Old.id; }); };
		const bool bTold = Tells(hata::WorldEventKind::PropBroken);
		if (FxIsBanner(Old) || FxIsFieldBanner(Old))
		{
			// A banner is gone from the list whatever has become of it, so only the event says what it was. None: somebody has shouldered that of the field.
			using hata::WorldEventKind;
			const TPair<WorldEventKind, EFxNews> Ways[] = {{WorldEventKind::BannerPulled, EFxNews::Pulled}, {WorldEventKind::BannerBack, EFxNews::Back}, {WorldEventKind::BannerFallen, EFxNews::Broken}};
			for (const TPair<WorldEventKind, EFxNews>& Way : Ways)
			{
				if (Tells(Way.Key)) { News.Add(FxOfThing(Way.Value, Old, Old.position)); break; }
			}
		}
		else if (Old.circle >= 0 && Old.def.kind != hata::PropKind::Cover)
		{
			// It went off; its circle has said so.
		}
		else if (!bTold && Old.def.carrier != hata::kNoFighter && Old.def.kind != hata::PropKind::Pot && !bInFight(Old.def.carrier))
		{
			News.Add(FxOfThing(EFxNews::Fell, Old, Old.position));
		}
		else if (bTold || FxCanBreak(Old.def))
		{
			News.Add(FxOfThing(EFxNews::Broken, Old, Old.position));
		}
		It.RemoveCurrent();
	}

	// ---- What the lists cannot show: a ball on stone that never breaks
	hata::Tick Latest = Heard;
	for (const hata::WorldEvent& E : Events)
	{
		Latest = FMath::Max(Latest, E.tick);
		const FThingSeen* Seen = E.kind == hata::WorldEventKind::PropHit && E.tick > Heard && !Struck.Contains(E.thing) ? Things.Find(E.thing) : nullptr;
		if (Seen && !FxCanBreak(Seen->Last.def) && Seen->Last.def.kind != hata::PropKind::Keg)
		{
			News.Add(FxOfThing(EFxNews::Hit, Seen->Last, E.at));
		}
	}
	Heard = Latest;
	return News;
}

FHataFxField::ENews FHataFxField::Look(const hata::FieldState* Field)
{
	if (!Field)
	{
		bKnown = false;
		return ENews::None;
	}
	ENews News = ENews::None;
	if (bKnown)
	{
		News = Field->carried && !bCarried ? ENews::Lifted : Field->prop != 0 && Field->prop != Prop ? ENews::Planted : Field->prop == 0 && Prop != 0 ? ENews::Fallen
			: Field->owner != Owner && Field->owner != hata::FieldOwner::Nobody ? ENews::Taken : ENews::None;
	}
	bKnown = true;
	bCarried = Field->carried;
	Prop = Field->prop;
	Owner = Field->owner;
	return News;
}

int32 FHataFxCalls::RowOf(const std::string& Cause)
{
	const int32 Row = Cause.empty() || !std::isdigit(static_cast<unsigned char>(Cause.back())) ? 0 : Cause.back() - '0';
	return Row >= 1 && Row <= 3 ? Row : 0;
}

void FHataFxCalls::Fired(int32 Row, hata::Tick Tick, hata::Vec2 At, hata::Tick First, hata::Tick Every)
{
	Waiting.RemoveAll([Row](const FCall& One) { return One.Row == Row; });       // two lanes of one row fire together and are counted once
	for (int32 i = 0; i < 3; ++i)
	{
		Waiting.Add({Row, i, Tick + First + i * Every, At});
	}
}

void FHataFxCalls::Silence(int32 Row)
{
	Waiting.RemoveAll([Row](const FCall& One) { return One.Row == Row; });
}

TArray<FHataFxCalls::FCall> FHataFxCalls::Due(hata::Tick Now)
{
	TArray<FCall> Out;
	for (const FCall& One : Waiting)
	{
		if (One.Due <= Now)
		{
			Out.Add(One);
		}
	}
	Waiting.RemoveAll([Now](const FCall& One) { return One.Due <= Now; });
	return Out;
}

hata::Tick FHataFxBeat::Ahead(hata::Tick Now, double Played) const
{
	if (Began < 0)
	{
		return 0;
	}
	// While rows take turns every one of them begins on a stroke of the music, whichever it is.
	const hata::Tick Cycle = Every > 0 && Every < Round * 3 / 4 ? Row : Round;
	const hata::Tick Off = (static_cast<hata::Tick>(std::lround(Played)) - (Now - Began)) % Cycle;
	const hata::Tick Up = Off < 0 ? Off + Cycle : Off;
	return Up > Cycle / 2 ? Up - Cycle : Up;
}

hata::Tick FHataFxScore::Ahead(hata::Tick Now, double Played) const
{
	if (!Sounds(Now))
	{
		return 0;
	}
	const hata::Tick Off = (static_cast<hata::Tick>(std::lround(Played)) - (Now - From)) % Length, Up = Off < 0 ? Off + Length : Off;
	return Up > Length / 2 ? Up - Length : Up;
}

void FHataFxGuard::See(const hata::Fighter& F)
{
	if (F.phase == hata::Phase::Guard && F.stanceSince != Since)
	{
		Since = F.stanceSince;
		Window = F.parryTicks;
		bCalm = bStill;
		bStill = false;
	}
}

float FHataFxGuard::Gone(hata::Tick At) const
{
	return float(At) / FMath::Max3(Window, At, 1);
}

float HataFx::Quiver(float Seconds, float Degrees)
{
	return Seconds < 0.0f ? 0.0f : Degrees * FMath::Exp(-5.5f * Seconds) * FMath::Cos(29.0f * Seconds);
}

float HataFx::Topples(float Seconds, float Lands)
{
	return 90.0f * FMath::Pow(FMath::Clamp(Seconds / FMath::Max(Lands, 0.01f), 0.0f, 1.0f), 2.4f);
}

bool HataFx::HearsDrum(const hata::Fighter& F, const hata::Fighter& Drummer, hata::Vec2 Fell, float Metres)
{
	return F.id != Drummer.id && F.team == Drummer.team && hata::InFight(F) && hata::Length(F.position - Fell) <= Metres;
}

hata::Tick HataFx::DrumLasts(const hata::FighterDef& Drummer, int32 Beats, hata::Tick Every, int32 After)
{
	const auto Find = [&](const char* Id) -> const hata::MoveDef*
	{
		for (const hata::MoveDef& Move : Drummer.moves) { if (Move.id == Id) { return &Move; } }
		return nullptr;
	};
	const hata::MoveDef *Beat = Find("move_drummer_beat"), *Strokes = Find("move_drummer_signal"), *This = Beats == 0 ? Strokes : Beat, *Next = Beats >= After ? Strokes : Beat;
	return This && Next ? FMath::Max(Every, FMath::Max(This->active + This->recovery, Every - Next->startup) + Next->startup) : Every;
}

float HataFx::Sign(hata::Tick Shown, hata::Tick Whole, hata::Tick Left)
{
	const hata::Tick All = Left >= 0 ? Shown + Left : FMath::Max(Whole, Shown + 1);
	return All > 0 ? FMath::Clamp(float(Shown) / All, 0.0f, 1.0f) : 1.0f;
}

FVector HataFx::Rope(const FVector& Hand, const FVector& Knot, float Share, float Slack, float Floor)
{
	FVector At = FMath::Lerp(Hand, Knot, double(Share));
	At.Z = FMath::Max(At.Z - 4.0 * Slack * Share * (1.0f - Share), FMath::Min(double(Floor), FMath::Min(Hand.Z, Knot.Z)));
	return At;
}

TArray<FVector4f> HataFx::Shelters(const hata::HazardDef& Lane, const std::vector<hata::Prop>& Props)
{
	TArray<FVector4f> Out;
	for (const FLaneStop& One : LaneOf(Lane, Props).Stops)
	{
		if (One.w > 0.5f) { Out.Add(FVector4f(One.x, One.y, One.z, One.w)); }
	}
	return Out;
}

float HataFx::Free(hata::Vec2 From, hata::Vec2 Way, float Reach, const std::vector<hata::Prop>& Props)
{
	for (const hata::Prop& P : Props)
	{
		const hata::Vec2 Offset = P.position - From;
		const float Along = FxDot(Offset, Way);
		if (P.def.kind == hata::PropKind::Cover && Along > 0.6f && Along < Reach && FMath::Abs(FxCross(Way, Offset)) <= P.def.radius)      // not the one he stands behind
		{
			Reach = Along;
		}
	}
	return Reach;
}

float HataFx::Arc(float Share, float Metres)
{
	const float S = FMath::Clamp(Share, 0.0f, 1.0f);
	return 4.0f * (40.0f + 14.0f * Metres) * S * (1.0f - S);
}

FVector4f HataFx::Bed(const FVector& Middle, TConstArrayView<FVector> Ground)
{
	constexpr double Foot = 24.0;
	if (Ground.IsEmpty())
	{
		return FVector4f(float(Middle.Z), 0.0f, 0.0f, 1000.0f);      // nothing known: rather a stain on a wall than a warning with a piece missing
	}
	FVector Mean = FVector::ZeroVector;                          // from Middle, for the squares of large numbers would eat the small ones
	for (const FVector& At : Ground)
	{
		Mean += (At - Middle) / Ground.Num();
	}
	double XX = 1.0, YY = 1.0, XY = 0.0, XZ = 0.0, YZ = 0.0;       // not quite nothing, for a thin line says nothing about the ground beside it
	for (const FVector& At : Ground)
	{
		const FVector D = At - Middle - Mean;
		XX += D.X * D.X; YY += D.Y * D.Y; XY += D.X * D.Y; XZ += D.X * D.Z; YZ += D.Y * D.Z;
	}
	const double Whole = XX * YY - XY * XY, SlopeX = (XZ * YY - YZ * XY) / Whole, SlopeY = (YZ * XX - XZ * XY) / Whole;
	const FVector Centre = Middle + Mean;
	double Bulge = 0.0;
	for (const FVector& At : Ground)
	{
		Bulge = FMath::Max(Bulge, At.Z - Centre.Z - SlopeX * (At.X - Centre.X) - SlopeY * (At.Y - Centre.Y));
	}
	return FVector4f(float(Centre.Z - SlopeX * Centre.X - SlopeY * Centre.Y), float(SlopeX), float(SlopeY), float(Foot + Bulge));
}

float HataFx::Wide(float Away, float FovDegrees, float Share)
{
	return Away * 2.0f * FMath::Tan(FMath::DegreesToRadians(FovDegrees * 0.5f)) * 9.0f / 16.0f * Share;
}
