// The spear of the lord and the posts of his hall. The rules say that a thrust goes into the first post in its line and stays there; the clips were made for one distance, and a post may
// be anywhere from an arm's length to four metres away. So the wood stops the point and not the clip: the shaft runs back through his hands for what is too much of it, he stands as far
// back as his hands need, and for as long as he pulls at it the point does not move, whatever his back does. Then it comes out, and the shaft runs forward again. Only who has a move with
// MoveDef::caughtBy has any of this. In here, too: where the spear goes when he has to let go of it.
#include "HataFighterVisual.h"
#include "HataAnimBody.h"
#include "HataAnimClips.h"
#include "HataAnimKit.h"
#include "HataUnits.h"
#include "Hata/Combat.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include <algorithm>

namespace
{
	const TCHAR* const CaughtSpear = TEXT("SM_GenkeiSpear_A");
	const TCHAR* const CaughtClip = TEXT("genkei_stuck");    // and _two, _low: SourceArt/scripts/anim_moves_genkeispear.py
	constexpr float CaughtPulls = 140.0f;                    // PULLS there: the frame in which it comes out
	// Centimetres. How deep the point goes in; how far before the wood it stays while it only threatens; and what is left between his front hand and the wood.
	constexpr double CaughtDeep = 15.0, CaughtShy = 22.0, CaughtRoom = 30.0;
	constexpr double CaughtSees = 420.0;                     // from him to the wood: further away no spear of his comes
	constexpr double CaughtEdge = 0.6;                       // of its radius: a point that would only graze the post goes in here, and he turns to it
	constexpr double CaughtShort = -165.0;                   // further back nobody holds the shaft who only stands there: his front hand is at the iron
	constexpr float CaughtThrust = 4.0f;                     // frames before the blow in which the point already goes for the wood
	constexpr float CaughtYields = 25.0f, CaughtFollows = 7.0f;              // centimetres a tick, as in HataFighterFork.cpp
	constexpr float CaughtSteps = 3.0f, CaughtShoved = 12.0f, CaughtReturns = 4.0f;       // centimetres a tick: back in the wind-up, back when the wood stops him, and to his place again
	constexpr double CaughtReach = 260.0;                    // from his rear hand to the point, at the end of a thrust
	constexpr double CaughtTurn = 25.0;                      // degrees
	constexpr double LiesAt = 4.5;                           // centimetres: the middle of the shaft over the floor

	constexpr float CaughtTicks = 60.0f;                     // in a second

	FVector2D PlanOf(const FVector& V) { return FVector2D(V.X, V.Y); }
	bool CaughtMoves(hata::Phase Phase) { return Phase == hata::Phase::Startup || Phase == hata::Phase::Active || Phase == hata::Phase::Recovery; }
	const hata::MoveDef* CaughtMove(const hata::Fighter& Fighter) { return Fighter.moveIndex >= 0 && Fighter.moveIndex < static_cast<int32>(Fighter.def.moves.size()) ? &Fighter.def.moves[Fighter.moveIndex] : nullptr; }
}

// The post in the line of his weapon, as CombatWorld::PostBefore has it, or the one that has his spear already.
const hata::Prop* UHataFighterVisual::PostAhead(const hata::Fighter& Fighter)
{
	const auto Known = std::find_if(Fighter.def.moves.begin(), Fighter.def.moves.end(), [](const hata::MoveDef& Move) { return !Move.caughtBy.empty(); });
	const hata::CombatWorld* World = Known != Fighter.def.moves.end() ? FightWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	if (Fighter.caught != 0 && (Fighter.phase == hata::Phase::Active || Fighter.phase == hata::Phase::Recovery))
	{
		return World->FindProp(Fighter.caught);
	}
	const hata::Prop* Post = nullptr;
	double Nearest = CaughtSees / HataUnits::CmPerMetre;
	for (const hata::Prop& Prop : World->Props())
	{
		const double X = Prop.position.x - Fighter.position.x, Y = Prop.position.y - Fighter.position.y;
		const double Ahead = X * Fighter.facing.x + Y * Fighter.facing.y, Aside = FMath::Abs(Fighter.facing.x * Y - Fighter.facing.y * X);
		if (Prop.def.kind == hata::PropKind::Cover && Prop.def.tag == Known->caughtBy && Ahead > 0.0 && Aside <= Prop.def.radius && Ahead - Prop.def.radius < Nearest)
		{
			Nearest = Ahead - Prop.def.radius;
			Post = &Prop;
		}
	}
	return Post;
}

// Three ways into it, and each begins where his hands are.
const FHataAnimClip* UHataFighterVisual::StuckAfter(const FHataAnimClip* Clip) const
{
	if (!Clip || FCString::Strcmp(Clip->Name, CaughtClip) != 0 || !Shown.Clip)
	{
		return Clip;
	}
	const FString Before(Shown.Clip->Name);
	const FHataAnimClip* Own = Before.StartsWith(CaughtClip) ? Shown.Clip
		: Before == TEXT("genkei_thrust_1") || Before == TEXT("genkei_thrust_2") ? HataAnim::Find(FString(CaughtClip) + TEXT("_two"))
		: Before == TEXT("genkei_charge") ? HataAnim::Find(FString(CaughtClip) + TEXT("_low")) : Clip;
	return Own ? Own : Clip;
}

// Before the pose: how far behind his place he has to stand for his hands to stay out of the wood.
float UHataFighterVisual::StandsBack(const hata::Fighter& Fighter, const FChoice& Choice, float Ticks)
{
	using hata::Phase;
	const hata::Prop* Post = PostAhead(Fighter);
	const FHataAnimClip* Clip = Choice.Clip;
	const hata::MoveDef* Move = Post && Clip && CaughtMoves(Fighter.phase) ? CaughtMove(Fighter) : nullptr;
	double Want = 0.0;
	float Rate = CaughtReturns;
	if (Move)
	{
		const FVector2D Way = PlanOf(HataUnits::ToWorld(Fighter.facing)).GetSafeNormal(), To = PlanOf(HataUnits::ToWorld(Post->position) - GetComponentLocation());
		const double Aside = FVector2D::CrossProduct(Way, To), Radius = Post->def.radius * HataUnits::CmPerMetre;
		const double Wood = (To | Way) - FMath::Sqrt(FMath::Max(Radius * Radius - Aside * Aside, 0.0));
		const bool bIn = Fast.bIn || (Fighter.caught != 0 && Fighter.phase == Phase::Active);
		if (bIn && Shown.Clip && Choice.Frame < CaughtPulls)
		{
			Want = Fast.Hands + CaughtRoom - Wood;           // as they are seen, wherever the wood is
			Rate = CaughtShoved;
		}
		else if (!Move->caughtBy.empty() && Move->lunge <= 1.0f && Fighter.phase != Phase::Recovery)
		{
			// He sees the post as soon as he winds up, and takes the step back then. A charge is stopped by it, and there his hands are at his hip.
			Want = Move->range * HataUnits::CmPerMetre - CaughtReach + 25.0 + CaughtRoom - Wood;
			Rate = Fighter.phase == Phase::Active || Choice.Frame > Clip->Meet - CaughtThrust ? CaughtShoved : CaughtSteps;
		}
	}
	Want = FMath::Clamp(Want, 0.0, 110.0);
	return Backs = FMath::FInterpConstantTo(Backs, static_cast<float>(Want), Ticks, Want > Backs ? Rate : CaughtReturns);
}

// The kit looks where it had the spear last, and has to find it there.
void UHataFighterVisual::HandBack()
{
	if (UStaticMeshComponent* Spear = Fast.Moved.Get())
	{
		Spear->SetRelativeTransform(Fast.Usual);
	}
	Fast.Moved = nullptr;
}

// After the pose, with the spear where the clip has it.
void UHataFighterVisual::Caught(const hata::Fighter& Fighter, const FChoice& Choice, float Ticks)
{
	using hata::Phase;
	const FHataAnimHeld* Held = nullptr;
	UStaticMeshComponent* Spear = Kit ? Kit->Grasped(CaughtSpear, Held) : nullptr;
	const hata::Prop* Post = Spear ? PostAhead(Fighter) : nullptr;
	if (!Spear || (!Post && !Fast.bIn && Fast.Slid == 0.0f && Fast.Aims == 0.0f))
	{
		Fast = FFast();
		return;
	}
	const FTransform Usual = Spear->GetComponentTransform();
	const FVector Along = Usual.GetUnitAxis(EAxis::X), Rear = Body->GetSocketLocation(TEXT("hand_r")), Front = Body->GetSocketLocation(TEXT("hand_l"));
	const double Grips = (Rear - Usual.GetLocation()) | Along, Reaches = Held->Tip - Grips, Level = FMath::Max(Along.Size2D(), 0.2);
	const FVector Hand = Usual.GetLocation() + Along * Grips;       // the middle of the shaft where his rear hand is round it
	const FVector2D Way = PlanOf(Along).GetSafeNormal();
	const FVector2D Forward = PlanOf(FRotator(0.0, Yaw, 0.0).Vector());
	const float Meet = Choice.Clip ? Choice.Clip->Meet : 0.0f;
	const bool bStrikes = CaughtMoves(Fighter.phase), bStuck = Choice.Clip && FString(Choice.Clip->Name).StartsWith(CaughtClip);
	const bool bIn = Post && Fighter.caught != 0 && ((Fighter.phase == Phase::Active && !bStuck) || (bStuck && Choice.Frame < CaughtPulls));

	// Where the line of the shaft goes into the wood: from his hand, in the plan.
	double Wood = 1e6, Aside = 0.0, Radius = 0.0;
	FVector2D Middle = FVector2D::ZeroVector;
	if (Post)
	{
		Radius = Post->def.radius * HataUnits::CmPerMetre;
		Middle = PlanOf(HataUnits::ToWorld(Post->position)) - PlanOf(Hand);
		Aside = FVector2D::CrossProduct(Way, Middle);
		const double In = bIn ? FMath::Clamp(Aside, -CaughtEdge * Radius, CaughtEdge * Radius) : Aside;
		Wood = FMath::Abs(In) < Radius ? (Middle | Way) - FMath::Sqrt(Radius * Radius - In * In) : 1e6;
		Aside -= In;
	}
	// What his hands take before him, for StandsBack: without the step back that he has taken already.
	const double Between = Choice.Clip && FHataAnimClip::Within(Choice.Clip->Holds, Choice.Frame) ? FMath::Max((Front - Rear) | Along, 0.0) : 0.0;
	Fast.Hands = ((PlanOf(Hand - GetComponentLocation()) + Way * Between * Level) | Forward) + Backs;

	if (bIn)
	{
		if (!Fast.bIn)
		{
			Fast.At = Hand + FVector(Way * (Wood + CaughtDeep) + FVector2D(-Way.Y, Way.X) * Aside, Along.Z / Level * (Wood + CaughtDeep));
			Fast.bIn = true;
		}
		// He turns until the shaft points there by itself; what is missing the shaft does alone. His hands stay on it, for they are what it turns about.
		const FVector Line = Fast.At - Hand;
		const double Beside = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(FVector2D::CrossProduct(Way, PlanOf(Line).GetSafeNormal()), -1.0, 1.0)));
		Fast.Aims = FMath::Clamp(Fast.Aims + static_cast<float>(Beside) * FMath::Min(0.35f * Ticks, 1.0f), -CaughtTurn, CaughtTurn);
		Fast.Bent = FQuat::FindBetweenNormals(Along, Line.GetSafeNormal());
		Fast.Slid = static_cast<float>(Line.Size() - Reaches);
	}
	else
	{
		Fast.bIn = false;
		Fast.Aims = FMath::FInterpConstantTo(Fast.Aims, 0.0f, Ticks, 1.5f);
		Fast.Bent = FQuat::Slerp(Fast.Bent, FQuat::Identity, FMath::Min(0.25f * Ticks, 1.0f));
		const bool bThreatens = Fighter.phase == Phase::Startup || Fighter.phase == Phase::Active, bGoes = bThreatens && Choice.Frame >= Meet - CaughtThrust;
		const hata::MoveDef* Move = CaughtMove(Fighter);     // the cut from the side goes by a post, or through it: the rules do not stop it either
		const bool bUp = bStrikes ? bStuck || (Move && !Move->caughtBy.empty()) : Fighter.phase != Phase::Dead && Fighter.phase != Phase::Down;
		const double Want = bUp && Wood < 1e5 ? FMath::Min((Wood + (bGoes ? CaughtDeep : -CaughtShy)) / Level - Reaches, 0.0) : 0.0;
		const float To = static_cast<float>(bStrikes ? Want : FMath::Max(Want, CaughtShort));
		Fast.Slid = bFresh ? To : To < Fast.Slid ? (bThreatens ? To : FMath::Max(To, Fast.Slid - CaughtYields * Ticks)) : FMath::Min(To, Fast.Slid + CaughtFollows * Ticks);
	}
	if (Fast.Slid == 0.0f && Fast.Bent.IsIdentity(1e-4f))
	{
		return;
	}
	const FQuat Turn = Fast.Bent * Usual.GetRotation();
	Fast.Moved = Spear;
	Fast.Usual = Spear->GetRelativeTransform();
	Spear->SetWorldLocationAndRotation(Hand + Turn.GetAxisX() * (Fast.Slid - Grips), Turn);
}

// The spear that is in his hand while he becomes somebody who has none, or while the draw in which he would have laid it down comes to nothing: it falls where he stands, and lies there as it
// would have lain.
void UHataFighterVisual::LetFall(UStaticMeshComponent* Piece)
{
	if (!Piece)
	{
		return;
	}
	Fast.Moved = Fast.Moved == Piece ? nullptr : Fast.Moved;      // it falls from where it is seen
	FFall& One = Falls.AddDefaulted_GetRef();
	One.Piece = Piece;
	One.From = Piece->GetComponentTransform();
	const FVector Along = One.From.GetUnitAxis(EAxis::X);
	const FVector Level = Along.Size2D() > 0.1 ? Along.GetSafeNormal2D() : FRotator(0.0, Yaw, 0.0).Vector();
	const FBox Box = Piece->GetStaticMesh()->GetBoundingBox();
	const double Middle = Box.GetCenter().X;
	FVector At = One.From.TransformPosition(FVector(Middle, 0.0, 0.0));
	At.Z = FloorUnder(At, GetComponentLocation().Z) + LiesAt;
	One.Ends = FVector2D(Box.Min.X, Box.Max.X);
	One.To = FTransform(FQuat::FindBetweenNormals(Along, Level) * One.From.GetRotation(), At - Level * Middle, One.From.GetScale3D());
	One.Takes = FMath::Max(CaughtTicks * FMath::Sqrt(2.0f * static_cast<float>(FMath::Max(One.From.TransformPosition(FVector(Middle, 0.0, 0.0)).Z - At.Z, 1.0)) / 981.0f), 4.0f);
	Laid.AddUnique(Piece);
	Pieces.Remove(Piece);
}

void UHataFighterVisual::Fall(float Ticks)
{
	constexpr float Bounce = 9.0f, High = 4.0f;              // ticks and centimetres
	for (int32 i = Falls.Num() - 1; i >= 0; --i)
	{
		FFall& One = Falls[i];
		UStaticMeshComponent* Piece = One.Piece.Get();
		One.Age += Ticks;
		if (!Piece || One.Age >= One.Takes + Bounce)
		{
			if (Piece)
			{
				Piece->SetWorldTransform(One.To);
			}
			Falls.RemoveAt(i);
			continue;
		}
		const float Share = FMath::Min(One.Age / One.Takes, 1.0f), Up = FMath::Max(One.Age - One.Takes, 0.0f) / Bounce;
		FTransform Now = One.To;
		Now.SetRotation(FQuat::Slerp(One.From.GetRotation(), One.To.GetRotation(), Share));
		const FVector Along = Now.GetUnitAxis(EAxis::X);
		const double Middle = 0.5 * (One.Ends.X + One.Ends.Y);
		const FVector From = One.From.TransformPosition(FVector(Middle, 0.0, 0.0)), To = One.To.TransformPosition(FVector(Middle, 0.0, 0.0));
		FVector At(FMath::Lerp(From.X, To.X, Share), FMath::Lerp(From.Y, To.Y, Share), FMath::Lerp(From.Z, To.Z, FMath::Square(Share)) + 4.0f * High * Up * (1.0f - Up));
		At.Z = FMath::Max(At.Z, To.Z + FMath::Abs(Along.Z) * 0.5 * (One.Ends.Y - One.Ends.X));       // one end is on the floor before the other
		Now.SetLocation(At - Along * Middle);
		Piece->SetWorldTransform(Now);
	}
}
