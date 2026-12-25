// The monk's sweeps carry him on while they can hit. Whoever has stepped back or stands beside him is hurt some ticks later, or by the first of them: the blade
// has to be on him in that tick, and no foot of the monk may be dragged along. In the mode "measure" of the workshop; in "fights" two sheets of it,
// from the side and from above, -HataAnimOnly=sweeps.
#include "HataAnimStage.h"
#include "HataAnimClips.h"

namespace
{
	constexpr double SweepMisses = 45.0;             // centimetres between the blade and the middle of whoever is hurt; as for all other blows. The rules touch his edge, at 38
	constexpr double SweepMissesAside = 55.0;        // and of whoever stands far beside him and has stepped back
	constexpr double SweepSlips = 6.0;               // centimetres a foot on the ground may go in a tick
	constexpr double SweepBack = 14.0;               // centimetres by which the hips may go back in a tick
}

void AHataAnimReview::Sweeps(bool bPictures)
{
	const hata::FighterDef* Known = DefOf(TEXT("enemy_monk"));
	if (Known == &Player)
	{
		return;
	}
	const hata::FighterDef Monk = SparringPartner(*Known);
	const auto MoveOf = [&Monk](const char* Id) { const hata::MoveDef* Found = nullptr; for (const hata::MoveDef& One : Monk.moves) { Found = One.id == Id ? &One : Found; } return Found; };
	const hata::MoveDef *First = MoveOf("move_monk_sweep_1"), *Second = MoveOf("move_monk_sweep_2");
	if (!First || !Second)
	{
		return;
	}
	for (int32 Cam = 0; Cam < (bPictures ? 2 : 1); ++Cam)
	{
		if (bPictures)
		{
			BeginSheet(9, FIntPoint(230, 250));
		}
		for (const hata::MoveDef* Move : {First, Second})
		{
			for (const int32 Side : {0, 30, -30, 60, -60})
			{
				FString Table;
				double Worst = 0.0, Slip = 0.0, Back = 0.0;
				for (const float Far : {1.8f, 2.4f, 3.0f, 3.4f, 3.8f, 4.2f, 4.6f, 6.0f})
				{
					if (bPictures && (Far < 3.0f || FMath::Abs(Side) > 30))
					{
						continue;
					}
					FStage Stage(*this);
					const hata::FighterId Me = Stage.Add(Monk, hata::Rank::Peasant, hata::Team::Enemy, {0.0f, 0.0f}, {1.0f, 0.0f});
					const hata::FighterId Him = Stage.Add(SparringPartner(Player), hata::Rank::Samurai, hata::Team::Player, {30.0f, 0.0f}, {-1.0f, 0.0f});
					UHataFighterVisual& Visual = Stage.Visual(0);
					Visual.StageWorld = &Stage.World;
					Visual.StageFoe = Stage.Actors[1];
					Stage.Advance(20);
					Stage.World.Submit(Me, AttackOrder(First->id));
					if (Move == Second)                     // it only comes out of the first
					{
						Stage.Advance(First->startup + First->active + First->recovery - 1);
						Stage.World.Submit(Me, AttackOrder(Second->id));
						Stage.Advance(3);
					}
					else
					{
						Stage.Advance(2);
					}
					const float Turn = FMath::DegreesToRadians(static_cast<float>(Side)), Full = Stage.Get(Him).health;
					FVector Balls[2], Hips = FVector::ZeroVector;
					bool bOn[2] = {false, false}, bHurt = false;
					for (int32 T = 0; T < Move->startup + Move->active + 26; ++T)
					{
						const hata::Fighter& Then = Stage.Get(Me);
						if (Then.phase == hata::Phase::Startup && Then.phaseTick == Then.action.startup - 12)      // he steps back while it is under way
						{
							const hata::Vec2 At = Then.position;
							Stage.World.SetTransform(Him, {At.x + Far * FMath::Cos(Turn), At.y + Far * FMath::Sin(Turn)}, {-1.0f, 0.0f});
						}
						Stage.Advance();
						const hata::Fighter& Now = Stage.Get(Me);
						const bool bNew = !bHurt && Stage.Get(Him).health < Full;
						bHurt |= bNew;
						if (bNew)
						{
							const FVector Axis = HataUnits::ToWorld(Stage.Get(Him).position);
							FVector Grip, Tip, P, Q;
							const bool bBlade = Visual.WeaponLine(Grip, Tip);
							FMath::SegmentDistToSegmentSafe(Grip, Tip, Axis + FVector(0.0, 0.0, 45.0), Axis + FVector(0.0, 0.0, 165.0), P, Q);
							const double Gap = bBlade ? FVector::Dist(P, Q) : 999.0;
							Worst = FMath::Max(Worst, Gap);
							Table += FString::Printf(TEXT("  %.1f m: tick %d, %.0f cm"), Far, Now.phaseTick, Gap);
						}
						const FVector Hip = Visual.Body->GetSocketLocation(TEXT("pelvis"));
						Back = T > 14 ? FMath::Max(Back, Hips.X - Hip.X) : Back;
						if (!Only.IsEmpty() && T > 14 && Cam == 0 && Mode == TEXT("measure"))
						{
							Say(FString::Printf(TEXT("trace %s %d %.1f m %s %d hitstop %d frame %.2f yaw %.0f capsule %.0f hips %.1f (%+.1f) left %.1f %.1f right %.1f %.1f"), *HataUnits::ToText(Move->id), Side, Far, ReviewPhase(Now.phase), Now.phaseTick, Now.hitstop, Visual.Shown.Frame, Visual.Yaw, Visual.GetComponentLocation().X,
								Hip.X, Hip.X - Hips.X, Visual.Body->GetSocketLocation(TEXT("ball_l")).X, Visual.Body->GetSocketLocation(TEXT("ball_l")).Z, Visual.Body->GetSocketLocation(TEXT("ball_r")).X, Visual.Body->GetSocketLocation(TEXT("ball_r")).Z));
						}
						Hips = Hip;
						for (int32 Foot = 0; Foot < 2; ++Foot)
						{
							const FVector Ball = Visual.Body->GetSocketLocation(Foot == 0 ? TEXT("ball_l") : TEXT("ball_r"));
							const bool bDown = Ball.Z < Visual.GetComponentLocation().Z + 2.6 * Visual.Body->GetComponentScale().Z;
							Slip = bDown && bOn[Foot] ? FMath::Max(Slip, FVector::Dist2D(Ball, Balls[Foot])) : Slip;
							bOn[Foot] = bDown;
							Balls[Foot] = Ball;
						}
						const bool bShown = (Now.phase == hata::Phase::Startup && Now.phaseTick == Now.action.startup - 1) || (Now.phase == hata::Phase::Active && (Now.hitstop == 0 || bNew)) || (Now.phase == hata::Phase::Recovery && (Now.phaseTick == 0 || Now.phaseTick == 4));
						if (bPictures && T > 14 && bShown)
						{
							const FVector At = Stage.Actors[0]->GetActorLocation() - FVector(0.0, 0.0, 90.0), Mid = At + FVector(150.0, 0.0, 0.0);
							Shoot(Cam ? FView{Mid + FVector(1.0, 0.0, 900.0), Mid, 48.0f} : FView{Mid + FVector(0.0, -620.0, 160.0), Mid + FVector(0.0, 0.0, 90.0), 48.0f},
								FString::Printf(TEXT("%s %d %.1f m, %s %d%s"), Move == First ? TEXT("1st") : TEXT("2nd"), Side, Far, ReviewPhase(Now.phase), Now.phaseTick, bNew ? TEXT(" HURT") : TEXT("")));
						}
					}
				}
				if (Cam == 0)
				{
					const bool bWrong = Worst > (FMath::Abs(Side) > 30 ? SweepMissesAside : SweepMisses) || Slip > SweepSlips || Back > SweepBack;
					Problems += bWrong ? 1 : 0;
					Say(FString::Printf(TEXT("sweep %s, he stands %3d degrees to the left: the blade %.0f cm from him at most when he is hurt, a foot slips %.1f cm in a tick, the hips go back %.1f cm%s  %s"), *HataUnits::ToText(Move->id), Side, Worst, Slip, Back,
						bWrong ? TEXT("  WRONG") : TEXT(""), *Table));
				}
			}
		}
		if (bPictures)
		{
			EndSheet(Cam ? TEXT("sweeps_top") : TEXT("sweeps_side"));
		}
	}
}
