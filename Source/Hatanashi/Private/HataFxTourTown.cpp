// The scenes of -HataFxTour for chapter 3. The bodies, ropes and shelves of the chapter come from other parts; where one is not there yet, something
// of about the same size stands in for it. What is looked at here is the light, the dust, the rope and the paper.
#include "HataFxTour.h"
#include "HataData.h"
#include "HataFeedback.h"
#include "HataFighter.h"
#include "HataFxDirector.h"
#include "HataFxPalette.h"
#include "HataFxSound.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

using hata::CommandKind;

namespace
{
	const TCHAR* const TownKatana = TEXT("SM_Katana_A");
	const TCHAR* const TownShelf = TEXT("/Game/Hata/Maps/Kit/Meshes/SM_RoomWorksShelf_A.SM_RoomWorksShelf_A");
}

// A boss as the arena has one: all his bodies, and what their brain would remember.
void AHataFxTourArena::Lead(const hata::BossDef& Def, int32 Phase, hata::Vec2 At)
{
	BossDef = Def;
	Memory = {};
	Memory.bossPhase = Phase;
	for (const hata::FighterId Id : hata::AddBoss(*Combat, Def, At, {-1.0f, 0.0f}))
	{
		Bodies.Add(Id, Embody(*Combat->Find(Id)));
	}
}

void AHataFxTour::Twins(int32 Phase, float X)
{
	const hata::BossDef* Def = Bosses.FindByPredicate([](const hata::BossDef& One) { return !One.members.empty(); });
	if (!Def)
	{
		return;
	}
	const int32 Before = int32(Arena->Rules().Fighters().size());
	Arena->Lead(*Def, Phase, {X, 0.0f});
	const std::vector<hata::Fighter>& All = Arena->Rules().Fighters();
	for (size_t i = size_t(Before); i < All.size(); ++i)
	{
		Dress(Arena->BodyOf(All[i].id), TownKatana);
		(A == hata::kNoFighter ? A : B) = All[i].id;
	}
}

// Both back in their places and as fresh as at the beginning, face to face
void AHataFxTour::Again(hata::Vec2 HisPlace, float Taken, hata::FighterId Who)
{
	hata::Fighter *He = Arena->Rules().FindMutable(Who), *Me = Arena->Rules().FindMutable(Arena->Me());
	He->phase = Me->phase = hata::Phase::Idle;
	He->posture = Me->posture = 0.0f;
	Me->position = {0.0f, 0.0f};
	He->position = HisPlace;
	He->facing = hata::Normalized({-HisPlace.x, -HisPlace.y});
	He->parryTaken = Taken;
}

void AHataFxTour::GuardFrom(FScene& One, int32 First, int32 Ticks)
{
	for (int32 k = First; k < First + Ticks; ++k)
	{
		One.At.Add(k, [this] { Arena->Rules().Submit(Arena->Me(), {CommandKind::Guard, {1.0f, 0.0f}, ""}); });
	}
}

void AHataFxTour::AsPlayer(float X)
{
	const FRotator View(-12.0, 0.0, 0.0);
	const FVector From = FVector(X * 100.0, 0.0, 90.0) - View.Vector() * 460.0 + FVector(0.0, 55.0, 72.0);
	Look(From, From + View.Vector() * 100.0, 76.0f);
}

void AHataFxTour::PlanTown()
{
	for (bool bNight : {false, true})
	{
		const TCHAR* const When = bNight ? TEXT("night") : TEXT("day");
		const auto Make = [&](const TCHAR* Name, TArray<int32> Pictures, int32 Length, int32 Settle = 120)
		{
			FScene One;
			One.Name = FString::Printf(TEXT("town_%s_%s"), Name, When);
			One.bNight = bNight;
			One.Pictures = Pictures;
			One.Length = Length;
			One.Settle = Settle;
			return One;
		};
		// Rooms have lamps at night: what has no light of its own is looked at beside one.
		const auto Add = [&](FScene One)
		{
			if (bNight)
			{
				One.Set = [this, Set = One.Set]
				{
					Set();
					AStaticMeshActor* Basket = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(330.0, -330.0, 0.0), FRotator::ZeroRotator);
					Basket->SetMobility(EComponentMobility::Movable);
					Basket->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Hata/Props/SM_FireBasket_A.SM_FireBasket_A")));
					Props.Add(Basket);
				};
			}
			Scenes.Add(One);
		};
		// The light on the blade that falls next: in the first phases together with the wind-up, in the last one 64 ticks before it
		for (bool bLast : {false, true})
		{
			FScene One = Make(bLast ? TEXT("sign_long") : TEXT("sign"), bLast ? TArray<int32>{8, 22, 40, 58, 66} : TArray<int32>{8, 22, 40, 45}, 80);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, TownKatana); Twins(bLast ? 2 : 0, 3.6f); Look(FVector(-400.0, 30.0, 210.0), FVector(300.0, 0.0, 95.0)); };
			One.At.Add(4, [this] { Arena->State(B, TEXT("twin_lead")); });
			One.At.Add(bLast ? 27 : 5, [this] { Attack(B, "move_twin_cut"); });
			Add(One);
		}
		{
			FScene One = Make(TEXT("sign_white"), {8, 30, 42}, 60);         // on a floor of white sand, where a bright line has nothing dark around it
			One.Set = [=, this] { Stand(hata::Rank::Samurai, TownKatana); Whiten(); Twins(2, 3.6f); Look(FVector(-400.0, 30.0, 210.0), FVector(300.0, 0.0, 95.0)); };
			One.At.Add(4, [this] { Arena->State(A, TEXT("twin_lead")); });
			One.At.Add(27, [this] { Attack(A, "move_twin_cut"); });
			Add(One);
		}
		// The same as the player sees it, near and far. He who stands the other way round, for he holds up the sword of his left hand
		for (const int32 Metres : {4, 12})
		{
			FScene One = Make(*FString::Printf(TEXT("eyes_%dm"), Metres), {8, 20, 40, 58, 64}, 80, 120);
			One.Set = [=, this]
			{
				const float Back = Metres > 8 ? -4.5f : 0.0f;  // the walls stand eleven metres from the middle
				Stand(hata::Rank::Samurai, TownKatana);
				Arena->Rules().SetTransform(Arena->Me(), {Back, 0.0f}, {1.0f, 0.0f});
				Twins(2, Metres + Back);
				AsPlayer(Back);
			};
			One.At.Add(4, [this] { Arena->State(B, TEXT("twin_lead")); });
			One.At.Add(27, [this] { Attack(B, "move_twin_cut"); });
			Add(One);
		}
		{
			// A clean parry and the one in the empty beat, as he sees them
			FScene One = Make(TEXT("eyes_parries"), {}, 200, 120);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, TownKatana); Twins(0, 1.75f); AsPlayer(); };
			for (const int32 i : {0, 1})
			{
				const int32 From = 5 + 120 * i, Falls = From + 1 + Startup("boss_saku", "move_twin_cut");
				One.At.Add(From - 1, [=, this] { Again({1.6f, 0.5f}, i ? 3.0f : 1.0f, B); });
				One.At.Add(From, [this] { Attack(B, "move_twin_cut"); });
				GuardFrom(One, Falls - 3, 9);
				One.Pictures.Append({Falls - 4, Falls + 1, Falls + 3, Falls + 6, Falls + 10, Falls + 16});
			}
			Add(One);
		}
		{
			FScene One = Make(TEXT("scrape"), {6, 12, 22, 40}, 60);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, TownKatana); Against(Enemy("enemy_ambusher"), 2.6f, -1.3f, TownKatana); Behind(); };
			One.At.Add(4, [this] { Arena->State(A, TEXT("ambusher_scrape")); });
			Add(One);
		}
		{
			// It whirls, flies, binds him for two seconds, falls and is hauled in
			FScene One = Make(TEXT("rope"), {12, 26, 38, 42, 46, 60, 110, 163, 172, 186, 200, 225}, 235);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, TownKatana); Against(Enemy("enemy_grappler"), 4.8f, -0.9f); Look(FVector(-260.0, 420.0, 200.0), FVector(220.0, -30.0, 90.0), 70.0f); };
			One.At.Add(4, [this] { Arena->State(A, TEXT("grappler_rope")); });
			One.At.Add(5, [this] { Attack(A, "move_grappler_rope"); });
			Add(One);
			// Into a post, seen as in the fight
			One.Name = FString::Printf(TEXT("town_rope_post_%s"), When);
			One.Pictures = {26, 44, 48, 60, 90};
			One.Length = 120;
			One.Set = [=, this] { Stand(hata::Rank::Samurai, TownKatana); Against(Enemy("enemy_grappler"), 5.6f, -2.4f); Arena->CoverX = 1.6f; Behind(); };
			Add(One);
		}
		{
			// In time, too early, on steel, in the beat that had been hers
			FScene One = Make(TEXT("parries"), {}, 520);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, TownKatana); Against(Enemy("enemy_ashigaru_swarmer"), 1.7f, 0.0f); Look(FVector(-150.0, 330.0, 175.0), FVector(80.0, 0.0, 110.0), 75.0f); };
			for (int32 i = 0; i < 4; ++i)
			{
				const int32 From = 5 + 125 * i, Falls = From + 1 + Startup(i < 2 ? "enemy_ashigaru_swarmer" : "enemy_duelist", i < 2 ? "move_ashigaru_slash" : "move_duelist_cut_1");
				One.At.Add(From - 1, [=, this]
				{
					if (i == 2)                                // the duelist takes his place
					{
						Arena->Rules().FindMutable(A)->phase = hata::Phase::Dead;
						Arena->BodyOf(A)->SetActorHiddenInGame(true);
						A = hata::kNoFighter;
						Against(Enemy("enemy_duelist"), 1.8f, 0.0f, TownKatana);
					}
					Again({i < 2 ? 1.7f : 1.8f, 0.0f}, i == 3 ? 3.0f : 1.0f, A);
				});
				One.At.Add(From, [=, this] { Attack(A, i < 2 ? "move_ashigaru_slash" : "move_duelist_cut_1"); });
				GuardFrom(One, Falls - (i == 1 ? 8 : 3), i == 1 ? 14 : 9);
				One.Pictures.Append({Falls + 1, Falls + 3, Falls + 7, Falls + 14});
			}
			Add(One);
		}
		// With a boon: in the widened window of a clean edge two that are in time and one that is late, and one out of stillness. The log says which is which.
		for (const bool bStill : {false, true})
		{
			FScene One = Make(bStill ? TEXT("parry_still") : TEXT("parry_keen"), {}, bStill ? 170 : 400);
			One.Set = [=, this]
			{
				Arena->Own({bStill ? "boon_still_water" : "boon_clean_edge"});
				Stand(hata::Rank::Samurai, TownKatana);
				Against(Enemy("enemy_duelist"), 1.8f, 0.0f, TownKatana);
				Look(FVector(-150.0, 330.0, 175.0), FVector(80.0, 0.0, 110.0), 75.0f);
			};
			for (int32 i = 0; i < (bStill ? 1 : 3); ++i)
			{
				const int32 From = (bStill ? 60 : 5) + 125 * i, Falls = From + 1 + Startup("enemy_duelist", "move_duelist_cut_1"), Early = bStill ? 12 : i == 0 ? 3 : i == 1 ? 7 : 11;
				One.At.Add(From - 1, [this] { Again({1.8f, 0.0f}, 1.0f, A); });
				One.At.Add(From, [this] { Attack(A, "move_duelist_cut_1"); });
				GuardFrom(One, Falls - Early, Early + 6);
				One.Pictures.Append({Falls + 1, Falls + 3, Falls + 7, Falls + 14});
			}
			Add(One);
		}
		{
			FScene One = Make(TEXT("shelf"), {8, 14, 32, 36, 44, 60, 90, 150, 230, 330}, 340, 200);
			One.Set = [=, this]
			{
				Stand(hata::Rank::Samurai, TownKatana);
				hata::PropDef Shelf;
				Shelf.tag = "shelf";
				Shelf.at = {2.3f, 0.2f};
				Shelf.radius = 0.95f;
				Shelf.hits = 3;
				Shelf.posture = 90.0f;
				Thing = Put(Shelf, TownShelf, 1.0f, 90.0f);
				Behind(330.0f, 185.0f, 120.0f);
			};
			One.At.Add(5, [this] { Arena->Wear(Thing, 1); });
			One.At.Add(30, [this] { Arena->Wear(Thing, 2); });
			Add(One);
		}
		{
			// The bell is struck three times, and somebody comes out of the earth
			FScene One = Make(TEXT("bell"), {14, 30, 55, 95, 140}, 170, 200);
			One.Set = [=, this]
			{
				Stand(hata::Rank::Samurai, TownKatana);
				Behind();
				FTransform Hung;
				FBox Box;
				if (AHataFxDirector::BellNear(GetWorld(), FVector::ZeroVector, 1.0e6, Hung, Box))      // with -HataFxTourHere in the yard where it hangs
				{
					const FVector Bell = Hung.TransformPosition(Box.GetCenter());
					Look(Bell + Hung.GetRotation().GetAxisY() * 420.0 + FVector(0.0, 0.0, 40.0), Bell);
				}
			};
			One.At.Add(4, [this]
			{
				FTransform Hung;
				FBox Box;
				const bool bHangs = AHataFxDirector::BellNear(GetWorld(), FVector::ZeroVector, 1.0e6, Hung, Box);
				Tell(hata::EncounterEvent::Kind::Bell, 0, bHangs ? HataUnits::ToCore(Hung.GetLocation() + Hung.GetRotation().GetAxisY() * 90.0) : hata::Vec2{4.2f, -1.2f});
			});
			Add(One);
		}
		{
			FScene One = Make(TEXT("mound"), {5, 12, 20, 32, 55, 90}, 110, 200);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, TownKatana); Against(Enemy("enemy_ashigaru_swarmer"), 2.4f, -0.8f); Behind(); };
			One.At.Add(4, [this] { Arena->State(A, TEXT("mound_rise")); });
			Add(One);
		}
		{
			FScene One = Make(TEXT("gives"), {8, 16, 30, 60}, 90, 200);
			One.Set = [=, this] { Stand(hata::Rank::Samurai, TownKatana); Behind(); };
			One.At.Add(4, [this] { Tell(hata::EncounterEvent::Kind::Opened, 0, {0.0f, 0.0f}); });
			Add(One);
		}
	}
	{
		// Pages, splinters and ink from close by
		FScene One;
		One.Name = TEXT("town_pages_close");
		One.Set = [=, this] { Stand(hata::Rank::Samurai, TownKatana); Arena->Rules().SetTransform(Arena->Me(), {4.0f, 2.0f}, {1.0f, 0.0f}); Look(FVector(-250.0, 0.0, 150.0), FVector(0.0, 0.0, 85.0), 70.0f); };
		One.At.Add(5, [this] { Fx->Pages(FVector(0.0, 0.0, 120.0), FVector::UpVector, 16, 170.0f, 1.0f); });
		One.Pictures = {15, 40, 80, 150, 240};
		One.Length = 250;
		Scenes.Add(One);
	}
	{
		// In real time: a minute and a half of each piece of the twins on a clock like that of their score, with a pause of the rules in between, as
		// a dodge in the last moment makes one. The log says where the blades were and how far the music was from them.
		FScene One;
		One.Name = TEXT("town_score");
		One.bLive = true;
		One.Set = [=, this] { Stand(hata::Rank::Samurai, TownKatana); Twins(0, 6.0f); Behind(); };
		for (int32 Phase = 0; Phase < 3; ++Phase)
		{
			One.At.Add(2 + 900 * Phase, [=, this]
			{
				Arena->Memory.bossPhase = Phase;
				Arena->Memory.step = 0;
				Arena->Memory.beat = {};
			});
			One.At.Add(60 + 900 * Phase, [this]
			{
				Arena->Memory.step = 1;
				Arena->Memory.beat = {Arena->Rules().Now() + 60, 30};
			});
		}
		// Then the player falls. Time runs slowly for him, so the blades and the sound card part; but the music is left alone and goes on.
		One.At.Add(2700, [this]
		{
			UE_LOG(LogHata, Display, TEXT("HATA_FXTOUR town_score: the player falls, nothing corrects the music any more"));
			Arena->Rules().FindMutable(Arena->Me())->phase = hata::Phase::Dead;
		});
		One.At.Add(2730, [this] { Arena->Memory.beat.from += 40; });
		One.Length = 2880;
		Scenes.Add(One);
	}
}

// What the encounter of a room says, at a place of the tour's choice
void AHataFxTour::Tell(hata::EncounterEvent::Kind What, int32 Count, hata::Vec2 At)
{
	hata::EncounterEvent Event;
	Event.kind = What;
	Event.count = Count;
	hata::PointDef Point;
	Point.at = At;
	Fx->OnTownEncounter(Event, &Point);
}

int32 AHataFxTour::Startup(const char* Who, const char* Move) const
{
	const auto In = [Move](const std::vector<hata::MoveDef>& Moves) { return std::find_if(Moves.begin(), Moves.end(), [Move](const hata::MoveDef& One) { return One.id == Move; }); };
	for (const hata::BossDef& Boss : Bosses)                   // the bodies of one boss have their moves in common
	{
		if (const auto Found = In(Boss.fighter.moves); std::string(Who).rfind("boss_", 0) == 0 && Found != Boss.fighter.moves.end())
		{
			return Found->startup;
		}
	}
	const std::vector<hata::MoveDef>& His = Enemy(Who).moves;
	const auto Found = In(His);
	return Found != His.end() ? Found->startup : 0;
}
