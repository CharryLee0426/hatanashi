// Chapter 5: his orders and the shots that they bring from outside the picture, men who lie there and still breathe, the dust and the paper of the keep, and
// the wind that comes through its shutters at the beginning of the last part. Like the rest it reads the fight and changes nothing in it.
#include "HataFxDirector.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataFxLibrary.h"
#include "HataFxPalette.h"
#include "HataFxSound.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
	constexpr int32 LastBalls = 3;                              // guns that answer an order for a volley: DESIGN.md 2.6
	constexpr float LastGunsBehind = 900.0f, LastGunsApart = 130.0f, LastGunHeight = 165.0f;      // cm: behind him, outside the picture, over his shoulders
	constexpr float LastGustAfter = 7.0f / hata::kTicksPerSecond;      // he is in the air by then: his clip leaves the ground on that tick
	constexpr float LastBreath = 1.9f;                          // seconds from one breath of a man who lies there to the next
	constexpr float LastHall = 620.0f;                          // cm: as far from him to each side leaves are blown about

	FVector LastToward(hata::Vec2 Way) { return HataUnits::ToWorld(Way).GetSafeNormal(); }
}

void AHataFxDirector::ForgetLast()
{
	Volleys.Reset();
	BallsMet.Reset();
	Breaths.Reset();
	bGust = false;
	const FString Floor = Audio->Entry("paper", FString(), "floor");
	bPapers = !Floor.IsEmpty() && Audio->Entry("roomGround", Room) == Floor;
	bKeep = Audio->Entry("ambience", Room) == TEXT("AmbKeep");
	SiftDue = Now + 2.5f;
	LeafDue = Now + 1.2f;
	if (AHataCharacter* Old = Orders.Get()) { Old->OnOrder.RemoveAll(this); }
	Orders = nullptr;
}

// The key was pressed, and nobody comes: he has given all the orders of this room, or there is nobody left who could follow one.
void AHataFxDirector::OnOrderBarred(hata::OrderKind, hata::OrderBar Bar)
{
	if (Bar == hata::OrderBar::Spent || Bar == hata::OrderBar::NoMen) { Audio->PlayFlat(Audio->Entry("order", FString(), "none")); }
}

bool AHataFxDirector::StateOfLast(const hata::Fighter& F, const FString& State)
{
	const FVector Foot = Feet(F), Way = LastToward(F.facing), Side(-Way.Y, Way.X, 0.0);
	const float Floor = float(Foot.Z) + 1.0f, Near = NearPlayer(Foot);
	if (State == TEXT("man_answers"))
	{
		// Each keeps the voice that his number gives him, as in chapter 4.
		const TArray<FString> Voices = Audio->Several("men", FString(), "answers");
		if (!Voices.IsEmpty()) { Audio->PlayAt(Voices[F.id % Voices.Num()], Foot + FVector(0.0, 0.0, 60.0)); }
		Low(Foot, FVector::ZeroVector, 3, 40.0f, 0.18f, HataPalette::Soil, Floor, 0.1f, 0.9f);
	}
	else if (State == TEXT("genkei_brace"))
	{
		Low(Foot + Side * 40.0, FVector::ZeroVector, 5, 44.0f, 0.26f, HataPalette::Dust, Floor, 0.0f, 0.9f);           // what lay between the boards
		Shake(FVector::UpVector, 1.6f * Near, 0.15f * Near, 0.0f, 0.16f);
	}
	else if (State == TEXT("genkei_stuck"))
	{
		FVector Grip, Tip;
		Tip = WeaponOf(F, Grip, Tip) ? Tip : Chest(F) + Way * 170.0;
		Scraps(Tip, -Way, 14, 2, 12.0f, HataPalette::Wood, Floor, 360.0f);
		Dust(Tip, -Way, 4, 34.0f, 0.24f, HataPalette::Dust, Floor, 0.0f, 0.6f);
		Shake(-Way, 4.0f * Near, 0.7f * Near, -1.2f * Near, 0.35f);
		Rumble(0.6f * Near, 0.3f * Near, 0.25f);
	}
	else if (State == TEXT("genkei_beaten"))
	{
		Low(Foot - Way * 20.0, -Way * 0.8, 5, 46.0f, 0.26f, HataPalette::Dust, Floor, 0.0f, 0.8f);                       // a step back
		Shake(-Way, 2.4f * Near, 0.3f * Near, -1.0f * Near, 0.25f);
	}
	else if (State == TEXT("attendant_rush") || State == TEXT("attendant_guard"))
	{
		for (const float Foot2 : {-1.0f, 1.0f})
		{
			Low(Foot + Side * (16.0 * Foot2), -Way * 0.4 + Side * (0.4 * Foot2), 2, 34.0f, 0.24f, HataPalette::Dust, Floor, Foot2 > 0.0f ? 0.20f : 0.0f, 0.8f);
		}
	}
	else if (State == TEXT("genkei_answered"))
	{
		Pages(Foot + Way * 60.0 + FVector(0.0, 0.0, 30.0), FVector::UpVector, 6, 210.0f, Floor);
	}
	else if (State == TEXT("genkei_alone") && !bGust)
	{
		bGust = true;
		Afterwards(LastGustAfter, [this] { Gust(); });
	}
	return State.StartsWith(TEXT("genkei_")) || State.StartsWith(TEXT("attendant_")) || State.StartsWith(TEXT("ally_")) || State == TEXT("man_lies") || State == TEXT("man_answers");
}

// Every leaf that has been written in this house comes across the hall in one breath, from one side to the other, and the floor is paper from then on.
void AHataFxDirector::Gust()
{
	const hata::Fighter* Me = Player();
	if (!Me)
	{
		return;
	}
	Audio->PlayFlat(Audio->Entry("paper", FString(), "gust"));
	bPapers = true;
	const APlayerController* Eyes = Controller();
	const FVector Sees = Eyes && Eyes->PlayerCameraManager ? Eyes->PlayerCameraManager->GetCameraRotation().Vector().GetSafeNormal2D() : LastToward(Me->facing);
	const FVector Wind(-Sees.Y, Sees.X, 0.0), Foot = Feet(*Me);  // across the picture, so that it covers neither of the two for long
	const float Floor = float(Foot.Z) + 1.0f;
	for (int32 Wave = 0; Wave < 7; ++Wave)
	{
		Afterwards(0.09f * Wave, [this, Wind, Sees, Foot, Floor]
		{
			for (int32 i = 0; i < 5; ++i)
			{
				const FVector At = Foot - Wind * Random.FRandRange(380.0f, LastHall) + Sees * Random.FRandRange(-160.0f, 760.0f) + FVector(0.0, 0.0, Random.FRandRange(25.0f, 270.0f));
				Pages(At, Wind + FVector(0.0, 0.0, 0.25), 2, Random.FRandRange(820.0f, 1250.0f), Floor);
			}
			Dust(Foot - Wind * Random.FRandRange(300.0f, 560.0f) + Sees * Random.FRandRange(0.0f, 500.0f) + FVector(0.0, 0.0, 25.0), Wind * 1.4, 2, 90.0f, 0.14f, HataPalette::Dust, Floor, 0.0f, 0.8f);
		});
	}
	Shake(Wind, 3.0f, 0.35f, 0.0f, 0.5f);
	Rumble(0.35f, 0.2f, 0.4f);
}

// The guns stand behind him, outside the picture. Whoever was struck has been told of by OnHit on this very step, and every bundle that stopped a ball by PropHit.
void AHataFxDirector::VolleyFalls(const FLastVolley& One, bool bSecond)
{
	const hata::CombatWorld& World = *Arena->World();
	const FVector Way = LastToward(One.Aim), Side(-Way.Y, Way.X, 0.0), From = HataUnits::ToWorld(One.At, GroundAt(One.At));
	TArray<FVector> Ends = BallsMet;
	for (const hata::WorldEvent& Event : Arena->FrameEvents())
	{
		if ((Event.kind == hata::WorldEventKind::PropHit || Event.kind == hata::WorldEventKind::PropBroken) && Event.who == One.Who && Ends.Num() < LastBalls)
		{
			const FVector At = HataUnits::ToWorld(Event.at, GroundAt(Event.at) + 105.0f);
			Ends.Add(At);
			Splinter(At, 7, 13.0f, float(At.Z) - 104.0f, 330.0f);
		}
	}
	const int32 Met = Ends.Num();
	for (int32 i = Met; i < LastBalls; ++i)                    // the others go past everybody and into whatever stands there
	{
		const FVector Off = (Way + Side * Random.FRandRange(-0.34f, 0.34f)).GetSafeNormal(), Muzzle = From + FVector(0.0, 0.0, 140.0);
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(HataFxVolley), true);
		for (const auto& [Id, Body] : Arena->AllBodies()) { Query.AddIgnoredActor(Body.Get()); }
		const bool bStops = GetWorld()->LineTraceSingleByChannel(Hit, Muzzle, Muzzle + Off * 1700.0 - FVector(0.0, 0.0, 60.0), ECC_Visibility, Query);
		const FVector End = bStops ? Hit.ImpactPoint : Muzzle + Off * 1700.0;
		Ends.Add(End);
		if (bStops)
		{
			Dust(End, -Off, 2, 26.0f, 0.3f, HataPalette::LimeDust, float(From.Z) + 1.0f, 0.02f, 0.7f);
			Scraps(End, -Off, 4, 2, 7.0f, HataPalette::Wood, float(From.Z) + 1.0f, 260.0f);
		}
	}
	const FString Near = Audio->Entry("order", FString(), "shotNear"), Far = Audio->Entry("order", FString(), "shot");
	for (int32 i = 0; i < Ends.Num(); ++i)
	{
		const FVector Gun = From - Way * LastGunsBehind + Side * (LastGunsApart * (i - 1)) + FVector(0.0, 0.0, LastGunHeight), Shot = (Ends[i] - Gun).GetSafeNormal(), Edge = FVector::CrossProduct(Shot, FVector::UpVector).GetSafeNormal() * 1.6;
		Sheets.Strip(Gun - Edge, Gun + Edge, Now - 0.03f, Ends[i] - Edge, Ends[i] + Edge, Now, 0.14f, 0.9f, HataPalette::White, true);
		// One crack for the ball that comes over his shoulder, and the two others behind it: three guns, not one.
		Afterwards(0.035f * i, [this, Cue = i == 0 && !bSecond ? Near : Far, Gun] { Audio->PlayAt(Cue, Heard(Gun)); });
	}
	UE_LOG(LogHata, Verbose, TEXT("HATA_VOLLEY %s round: %d of %d balls met somebody or something"), bSecond ? TEXT("second") : TEXT("first"), Met, Ends.Num());
	Shake(Way, 2.0f, 0.25f, 0.0f, 0.18f);
	Rumble(0.4f, 0.4f, 0.12f);
	(void)World;
}

void AHataFxDirector::FollowLast(float DeltaSeconds)
{
	const hata::CombatWorld& World = *Arena->World();
	const APlayerController* Eyes = Controller();
	if (AHataCharacter* He = Eyes ? Cast<AHataCharacter>(Eyes->GetPawn()) : nullptr; He && He != Orders.Get())
	{
		Orders = He;
		He->OnOrder.AddUObject(this, &AHataFxDirector::OnOrderBarred);
	}
	for (const hata::WorldEvent& Event : Arena->FrameEvents())
	{
		const hata::Fighter* Who = World.Find(Event.who);
		const AHataFighter* Body = Who ? Arena->BodyOf(Who->id) : nullptr;
		switch (Event.kind)
		{
			case hata::WorldEventKind::OrderGiven:
				if (Who)
				{
					Audio->PlayAt(Audio->Entry("order", FString(), Event.id.c_str()), Chest(*Who) + FVector(0.0, 0.0, 35.0), 0.0f, 0.0f, Body ? Body->GetRootComponent() : nullptr);
					if (Event.id == "volley") { Volleys.Add({Who->id, Event.tick, Event.at, Who->facing, 0}); }
				}
				break;
			case hata::WorldEventKind::OrderWasted: Audio->PlayFlat(Audio->Entry("order", FString(), "wasted")); break;
			case hata::WorldEventKind::ManComes:
			{
				const TArray<FString> Voices = Audio->Several("men", FString(), "answers");
				if (!Voices.IsEmpty())
				{
					Afterwards(0.28f + 0.22f * Event.thing, [this, Voice = Voices[Event.thing % Voices.Num()], At = HataUnits::ToWorld(Event.at, GroundAt(Event.at) + 150.0f)] { Audio->PlayAt(Voice, Heard(At)); });
				}
				break;
			}
			case hata::WorldEventKind::Caught:                  // the weapon is in the post, and what it has torn out of it flies back
			{
				const FVector At = HataUnits::ToWorld(Event.at, GroundAt(Event.at) + 120.0f);
				Scraps(At, FVector::UpVector, 12, 2, 12.0f, HataPalette::Wood, float(At.Z) - 119.0f, 340.0f);
				Dust(At, FVector::ZeroVector, 3, 32.0f, 0.24f, HataPalette::Dust, float(At.Z) - 119.0f, 0.0f, 0.6f);
				break;
			}
			default: break;
		}
	}
	for (int32 i = Volleys.Num() - 1; i >= 0; --i)
	{
		FLastVolley& One = Volleys[i];
		const hata::Fighter* Who = World.Find(One.Who);
		if (!Who)
		{
			Volleys.RemoveAt(i);
			continue;
		}
		const auto& Rule = Who->def.orders.volley;
		if (World.Now() >= One.Given + Rule.after + One.Rounds * Rule.again)
		{
			VolleyFalls(One, One.Rounds > 0);
			if (++One.Rounds > (Rule.again > 0 ? 1 : 0)) { Volleys.RemoveAt(i); }
		}
	}
	BallsMet.Reset();

	// Whoever can still be called breathes, and one sees it. The dead do not.
	for (const hata::Fighter& F : World.Fighters())
	{
		if (World.Lies(F.id) != "man_lies")
		{
			continue;
		}
		float& Due = Breaths.FindOrAdd(F.id, Now + 0.8f);
		if (Now >= Due)
		{
			Due = Now + LastBreath * Random.FRandRange(0.9f, 1.1f);
			const AHataFighter* Body = Arena->BodyOf(F.id);
			const FVector Foot = Feet(F), Trunk = Body && Body->Visual ? Body->Visual->Trunk() : Foot;
			Low(FVector(Trunk.X, Trunk.Y, Foot.Z + 14.0) + LastToward(F.facing) * 34.0, LastToward(F.facing) * 0.25, 2, 17.0f, 0.30f, HataPalette::Powder, float(Foot.Z) + 6.0f, 0.0f, 0.7f);
		}
	}

	const hata::Fighter* Me = Player();
	if (!bKeep || !Me)
	{
		return;
	}
	const FVector Foot = Feet(*Me);
	const float Floor = float(Foot.Z) + 1.0f;
	const auto Beside = [&] { const float Turn = Random.FRandRange(0.0f, UE_TWO_PI); return Foot + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0) * Random.FRandRange(230.0f, LastHall); };
	if (Now >= SiftDue)                                        // six floors walk about over his head
	{
		SiftDue = Now + Random.FRandRange(2.8f, 6.0f);
		const FVector At = Beside();
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(HataFxBeam), true);
		if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.0, 0.0, 190.0), At + FVector(0.0, 0.0, 720.0), ECC_Visibility, Query) && Hit.ImpactNormal.Z < -0.7)
		{
			Sift(Hit.ImpactPoint - FVector(0.0, 0.0, 3.0), 1.1f, Random.FRandRange(0.0f, 180.0f), Floor, 0.4f);
		}
	}
	if (bPapers && Now >= LeafDue)                             // and what lies there cannot lie still
	{
		LeafDue = Now + Random.FRandRange(0.5f, 1.5f);
		const FVector At = Beside();
		Pages(FVector(At.X, At.Y, Foot.Z + Random.FRandRange(4.0f, 60.0f)), FVector(Random.FRandRange(-1.0f, 1.0f), Random.FRandRange(-1.0f, 1.0f), 0.1), 1, 170.0f, Floor);
	}
}
