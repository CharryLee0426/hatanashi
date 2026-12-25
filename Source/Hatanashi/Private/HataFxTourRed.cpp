// The scenes of -HataFxTour for chapter 4: the banners, the men who change sides, the drum, Higaki's run and his circle, the cart. The rules plant, wear and
// fell the banners themselves here; only the blows and the states that a brain would report come from the script.
#include "HataFxTour.h"
#include "HataBodies.h"
#include "HataFeedback.h"
#include "HataFighter.h"
#include "HataFxDirector.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

using hata::CommandKind;
using hata::Team;

namespace
{
	const TCHAR* const RedKatana = TEXT("SM_Katana_A");
	const TCHAR* const RedSpear = TEXT("SM_AshigaruSpear_A");
	const TCHAR* const RedGlaive = TEXT("SM_Naginata_A");
	const TCHAR* const RedCart = TEXT("/Game/Hata/Maps/Kit/Meshes/SM_RoomRedCart_B.SM_RoomRedCart_B");
	const TCHAR* const RedAlone[] = {TEXT("banner_day"), TEXT("falls_day"), TEXT("loose_day"), TEXT("field_day"), TEXT("circle_day"), TEXT("drum_day"), TEXT("run_day"), TEXT("sides_day"), TEXT("fire_night"), TEXT("cart_day")};
	constexpr int32 RedRounds = 5, RedWarm = 24;                // the first round compiles and streams, the first frames of every block spawn the bodies
	constexpr hata::Vec2 RedPole{2.6f, 0.4f};

	// The men of Higaki's camp, in the red hats that they throw away.
	void RedLook(AHataFighter* Body)
	{
		Body->Appear(HataBodies::LookIn(Body->DefId, TEXT("room_ch4_flag_field")), FText::GetEmpty(), 0.3f, hata::Rank::Peasant);
	}

	float RedShare(TArray<float> Values, float Share)
	{
		Values.Sort();
		return Values.Num() ? Values[FMath::Min(int32(Values.Num() * Share), Values.Num() - 1)] : 0.0f;
	}
}

void AHataFxTour::Presses(FScene& One, int32 First, int32 Ticks)
{
	for (int32 k = First; k < First + Ticks; ++k)
	{
		One.At.Add(k, [this] { Arena->Rules().Submit(Arena->Me(), {CommandKind::Plant, {1.0f, 0.0f}, ""}); });
	}
}

// As AHataCharacter::AimCamera does it, once it has come to rest: close up it looks down on both, past him from one side.
void AHataFxTour::AsLocked(hata::FighterId Foe)
{
	const AHataFighter* Him = Arena->BodyOf(Arena->Me());
	const AHataFighter* Other = Arena->BodyOf(Foe);
	if (!Him || !Other)
	{
		return;
	}
	const FVector Offset = Other->Feet() - Him->Feet();
	const double Far = FMath::Clamp((Offset.Size2D() / 100.0 - 2.0) / 7.0, 0.0, 1.0);
	const FRotator View(FMath::Lerp(-21.0, -9.0, Far), Offset.Rotation().Yaw - FMath::Lerp(24.0, 6.0, Far), 0.0);
	const FVector From = Him->Feet() + FVector(0.0, 0.0, 90.0) - View.Vector() * FMath::Lerp(480.0, 560.0, Far) + FRotationMatrix(View).GetUnitAxis(EAxis::Y) * 55.0 * FMath::Lerp(1.7, 1.2, Far) + FVector(0.0, 0.0, 98.0);
	const auto Seen = [&](const AHataFighter& Who) { return FTransform(View, From).InverseTransformPosition(Who.Feet() + FVector(0.0, 0.0, 90.0)).Rotation(); };
	const FRotator Lens(FMath::Clamp((Seen(*Other).Pitch + Seen(*Him).Pitch) * 0.5 + 3.5, -9.0, 4.0), FMath::Clamp(Seen(*Other).Yaw * 0.55 + Seen(*Him).Yaw * 0.45, -14.0, 14.0), 0.0);
	Look(From, From + View.Quaternion().RotateVector(Lens.Vector()) * 100.0, 76.0f);
	Fx->SeesAsHe(Foe);
}

// The banner of a field with four men who sit round it, and Higaki, whose it is
void AHataFxTour::Field(hata::FieldOwner Owner, float Circle, bool bLord)
{
	hata::CombatWorld& World = Arena->Rules();
	if (bLord)
	{
		Against(Enemy("boss_higaki"), 5.2f, -0.6f, RedSpear);
	}
	World.RaiseField({}, RedPole);
	int32 Number = 0;
	for (const hata::Vec2 At : {hata::Vec2{4.4f, 2.3f}, {5.4f, 1.6f}, {4.0f, -2.6f}, {5.2f, -2.4f}})
	{
		const hata::FighterId Id = Arena->Add(Enemy(Number++ % 2 ? "enemy_ashigaru_swarmer" : "enemy_spear_wall"), Team::Enemy, At, hata::Normalized(RedPole - At), false);
		RedLook(Arena->BodyOf(Id));
		Dress(Arena->BodyOf(Id), RedSpear);
		World.JoinField(Id);
	}
	if (bLord)
	{
		World.FieldLord(A);
	}
	World.GiveField(Owner, 0);
	if (Owner == hata::FieldOwner::Enemy)
	{
		World.PlantField(RedPole, 3, Circle, 28.0f);
	}
}

void AHataFxTour::PlanRed()
{
	int32 Cuts = 0;
	for (const hata::MoveDef& Move : Base.moves) { Cuts = Move.id == "move_player_katana_1" ? Move.startup : Cuts; }
	for (bool bNight : {false, true})
	{
		const TCHAR* const When = bNight ? TEXT("night") : TEXT("day");
		const auto Make = [&](const TCHAR* Name, TArray<int32> Pictures, int32 Length)
		{
			FScene One;
			One.Name = FString::Printf(TEXT("red_%s_%s"), Name, When);
			One.bNight = bNight;
			One.Pictures = Pictures;
			One.Length = Length;
			One.Settle = 120;
			return One;
		};
		const auto Add = [&](FScene One)
		{
			if (bNight)                                        // what has no light of its own is looked at beside a fire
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
		const auto Bearer = [=, this]
		{
			Dress(Arena->BodyOf(Arena->Add(Kit(hata::Rank::Hatamoto, true), Team::Player, {0.0f, 0.0f}, {1.0f, 0.0f}, true)), RedKatana, hata::Rank::Hatamoto);
		};
		const auto Three = [=, this](float X)
		{
			Against(Enemy("enemy_spear_wall"), X, 0.0f, RedSpear);
			Against(Enemy("enemy_ashigaru_swarmer"), X + 0.6f, 1.9f, RedKatana);
			Against(Enemy("enemy_ashigaru_swarmer"), X + 0.4f, -2.1f, RedKatana);
		};
		{
			// Driven in: seen from behind him, then with one step to the side; he walks out of the circle at the end and the grass rises a little
			FScene One = Make(TEXT("banner"), {22, 27, 32, 42, 70, 110, 190}, 200);
			One.Set = [=, this] { Bearer(); Three(3.6f); Behind(470.0f, 210.0f, 70.0f); };
			Presses(One, 4, 2);
			One.At.Add(120, [this] { Arena->Rules().SetTransform(Arena->Me(), {-1.2f, 5.2f}, {1.0f, 0.0f}); });
			Add(One);
			One = Make(TEXT("banner_above"), {27, 34, 60, 110, 190}, 200);
			One.Set = [=, this] { Bearer(); Three(3.6f); Look(FVector(-560.0, 420.0, 620.0), FVector(40.0, 0.0, 0.0), 80.0f); };
			Presses(One, 4, 2);
			One.At.Add(120, [this] { Arena->Rules().SetTransform(Arena->Me(), {-1.2f, 5.2f}, {1.0f, 0.0f}); });
			Add(One);
		}
		{
			// Whether it helps, without a word and without colour, and as he sees it who looks at one of them: two run off and come back, and nothing else changes. The cloth
			// falls slack and fills again, and dust runs along the rim. Then the one he looks at steps behind the cloth, and it lets him be seen and still says what it says.
			FScene One = Make(TEXT("helps"), {24, 30, 36, 42, 60, 88, 108, 114, 122, 135, 160, 176, 182, 188, 196, 230, 244, 256, 280, 330}, 340);
			One.Set = [=, this] { Bearer(); Three(3.0f); };
			One.Each = [this] { AsLocked(A); };
			Presses(One, 4, 2);
			One.At.Add(90, [this] { Arena->Rules().SetTransform(B, {16.0f, 9.0f}, {-1.0f, 0.0f}); Arena->Rules().SetTransform(B - 1, {17.0f, -9.0f}, {-1.0f, 0.0f}); });
			One.At.Add(170, [this] { Arena->Rules().SetTransform(B, {3.4f, -2.1f}, {-1.0f, 0.4f}); Arena->Rules().SetTransform(B - 1, {3.6f, 1.9f}, {-1.0f, -0.4f}); });
			for (int32 i = 0; i < 24; ++i)
			{
				One.At.Add(236 + i, [this, i] { const float Turn = -0.05f * (i + 1); Arena->Rules().SetTransform(A, {3.0f * FMath::Cos(Turn), 3.0f * FMath::Sin(Turn)}, {-FMath::Cos(Turn), -FMath::Sin(Turn)}); });
			}
			Add(One);
		}
		{
			// The shapes of a cloth beside each other: the white one full, slack and cut loose, the black one of Genkei, which a second arm holds at its foot, full and slack
			FScene One = Make(TEXT("cloths"), {5, 20, 35, 50}, 55);
			One.Set = [=, this]
			{
				Bearer();
				Arena->Rules().SetTransform(Arena->Me(), {-9.0f, 0.0f}, {1.0f, 0.0f});
				int32 Number = 0;
				for (const auto& [Path, Full, Free] : {std::tuple(TEXT("/Game/Hata/Props/SM_SakichiBanner_A.SM_SakichiBanner_A"), 1.0f, 0.0f), std::tuple(TEXT("/Game/Hata/Props/SM_SakichiBanner_A.SM_SakichiBanner_A"), 0.0f, 0.0f),
					std::tuple(TEXT("/Game/Hata/Props/SM_SakichiBanner_A.SM_SakichiBanner_A"), 0.3f, 1.0f), std::tuple(TEXT("/Game/Hata/Props/SM_GenkeiBanner_A.SM_GenkeiBanner_A"), 1.0f, 0.0f), std::tuple(TEXT("/Game/Hata/Props/SM_GenkeiBanner_A.SM_GenkeiBanner_A"), 0.0f, 0.0f)})
				{
					AStaticMeshActor* Banner = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(0.0, -320.0 + 140.0 * Number++, 0.0), FRotator(0.0, 65.0, 0.0));
					UStaticMeshComponent* Mesh = Banner->GetStaticMeshComponent();
					Mesh->SetMobility(EComponentMobility::Movable);
					Mesh->SetStaticMesh(TourLoad<UStaticMesh>(Path));
					Mesh->SetReceivesDecals(false);
					for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
					{
						UMaterialInstanceDynamic* Look = Mesh->CreateDynamicMaterialInstance(Slot);
						Look->SetScalarParameterValue(TEXT("Full"), Full);
						Look->SetScalarParameterValue(TEXT("Free"), Free);
						if (Free > 0.0f) { Look->SetScalarParameterValue(TEXT("Sway"), 21.0f); }
					}
					Props.Add(Banner);
				}
				Look(FVector(-620.0, -20.0, 210.0), FVector(0.0, -20.0, 150.0), 62.0f);
			};
			Add(One);
		}
		{
			// Three blows on the pole, the third fells it; there it lies
			FScene One = Make(TEXT("falls"), {}, 330);
			One.Set = [=, this] { Bearer(); Three(2.0f); Behind(430.0f, 190.0f, 150.0f); };
			Presses(One, 4, 2);
			One.At.Add(40, [this] { Arena->Rules().SetTransform(Arena->Me(), {-1.6f, -0.9f}, {1.0f, 0.0f}); });
			for (int32 i = 0; i < 3; ++i)
			{
				const int32 From = 60 + 75 * i, Falls = From + 1 + Startup("enemy_ashigaru_swarmer", "move_ashigaru_slash");
				One.At.Add(From - 1, [this]
				{
					hata::Fighter* He = Arena->Rules().FindMutable(B);
					He->phase = hata::Phase::Idle;
					He->position = {1.7f, 0.5f};
					He->facing = hata::Normalized({-1.2f, -0.5f});
				});
				One.At.Add(From, [this] { Attack(B, "move_ashigaru_slash"); });
				One.Pictures.Append(i < 2 ? TArray<int32>{Falls + 1, Falls + 6} : TArray<int32>{Falls + 2, Falls + 12, Falls + 22, Falls + 30, Falls + 40, Falls + 70});
			}
			Add(One);
		}
		{
			// Given up: the cloth flies, the grass rises, and after two seconds it is with him again
			FScene One = Make(TEXT("loose"), {35, 88, 100, 120, 160, 205, 225}, 240);
			One.Set = [=, this] { Bearer(); Three(3.6f); Behind(520.0f, 220.0f, 140.0f); };
			Presses(One, 4, 2);
			One.At.Add(38, [this] { Arena->Rules().SetTransform(Arena->Me(), {-1.5f, -0.8f}, {1.0f, 0.0f}); });
			Presses(One, 44, 42);
			Add(One);
			One = Make(TEXT("pulled"), {60, 78, 82, 90, 110}, 130);
			One.Set = [=, this] { Bearer(); Three(3.6f); Behind(400.0f, 180.0f, 110.0f); };
			Presses(One, 4, 2);
			Presses(One, 62, 2);
			Add(One);
		}
		{
			// The banner of the field: he stands beside it, the earth round it is trodden dark like the hand of a clock, and it is his; two men rise for him
			FScene One = Make(TEXT("field"), {6, 30, 60, 85, 98, 104, 130, 150, 165, 190}, 200);
			One.Set = [=, this] { Bearer(); Field(hata::FieldOwner::Nobody, 0.0f, true); Behind(480.0f, 230.0f, 60.0f); };
			One.At.Add(5, [this] { Arena->Rules().SetTransform(Arena->Me(), {1.4f, 1.0f}, {1.0f, 0.0f}); });
			Add(One);
		}
		{
			// The same from where the player sees it, at the place of the pole of room_ch4_flag_field: with -HataFxTourHere there, dark earth on a mound under a low sun.
			// Then he walks away from it, and it still shows whose it is.
			FScene One = Make(TEXT("mound"), {4, 20, 40, 60, 80, 94, 110, 150, 190}, 200);
			One.Set = [=, this]
			{
				Bearer();
				Arena->Rules().SetTransform(Arena->Me(), {-4.4f, 0.0f}, {1.0f, 0.0f});
				Arena->Rules().RaiseField({}, {0.0f, 0.0f});
				int32 Number = 0;
				for (const hata::Vec2 At : {hata::Vec2{-1.8f, 2.4f}, {1.8f, 2.4f}, {-2.4f, -2.0f}, {2.6f, -1.8f}})
				{
					const hata::FighterId Id = Arena->Add(Enemy(Number++ % 2 ? "enemy_ashigaru_swarmer" : "enemy_spear_wall"), Team::Enemy, At, hata::Normalized(hata::Vec2{} - At), false);
					RedLook(Arena->BodyOf(Id));
					Dress(Arena->BodyOf(Id), RedSpear);
					Arena->Rules().JoinField(Id);
				}
				Arena->Rules().GiveField(hata::FieldOwner::Nobody, 0);
				AsPlayer(-1.6f);
			};
			One.At.Add(5, [this] { Arena->Rules().SetTransform(Arena->Me(), {-1.5f, 0.7f}, {1.0f, 0.0f}); });
			One.At.Add(160, [this] { Arena->Rules().SetTransform(Arena->Me(), {-4.4f, 0.0f}, {1.0f, 0.0f}); });
			Add(One);
		}
		{
			// Lifted, driven in with a circle, struck three times, down; and then he calls their names
			FScene One = Make(TEXT("circle"), {8, 44, 48, 54, 66, 110}, 420);
			One.Set = [=, this] { Bearer(); Field(hata::FieldOwner::Enemy, 0.0f, true); Arena->Rules().SetTransform(Arena->Me(), {-0.4f, 1.2f}, {1.0f, 0.0f}); Behind(560.0f, 280.0f, 60.0f); };
			One.At.Add(6, [this] { Arena->Rules().LiftField(); });
			One.At.Add(40, [this]
			{
				Arena->Rules().SetTransform(A, {RedPole.x + 1.0f, RedPole.y - 0.5f}, {-1.0f, 0.2f});
				Arena->Rules().PlantField(RedPole, 3, 5.0f, 28.0f);
			});
			for (int32 i = 0; i < 3; ++i)
			{
				const int32 From = 130 + 60 * i, Falls = From + 1 + Cuts;
				One.At.Add(From - 1, [this] { Arena->Rules().SetTransform(Arena->Me(), {RedPole.x - 1.3f, RedPole.y + 0.4f}, hata::Normalized({1.0f, -0.3f})); });
				One.At.Add(From, [this] { Attack(Arena->Me(), "move_player_katana_1"); });
				One.Pictures.Append(i < 2 ? TArray<int32>{Falls + 2} : TArray<int32>{Falls + 2, Falls + 20, Falls + 40, Falls + 54, Falls + 62, Falls + 100});
			}
			Add(One);
			One = Make(TEXT("circle_above"), {50, 70, 120}, 130);
			One.Set = [=, this] { Bearer(); Field(hata::FieldOwner::Enemy, 0.0f, true); Look(FVector(-420.0, 330.0, 640.0), FVector(260.0, -40.0, 0.0), 82.0f); };
			One.At.Add(40, [this] { Arena->Rules().PlantField(RedPole, 3, 5.0f, 28.0f); });
			Add(One);
		}
		{
			// One beat and what it leaves on those who have heard it; then the same drum with his banner beside it
			FScene One = Make(TEXT("drum"), {50, 54, 57, 60, 66, 76, 110, 170, 176, 230, 234}, 260);
			One.Set = [=, this]
			{
				Bearer();
				Against(Enemy("enemy_drummer"), 5.6f, -0.6f, RedSpear);
				Against(Enemy("enemy_ashigaru_swarmer"), 2.5f, 1.0f, RedKatana);
				Against(Enemy("enemy_spear_wall"), 3.2f, -1.6f, RedSpear);
				Behind();
			};
			One.At.Add(4, [this] { Arena->State(A, TEXT("drum_beat")); });
			One.At.Add(5, [this] { Attack(A, "move_drummer_beat"); });
			One.At.Add(6 + Startup("enemy_drummer", "move_drummer_beat"), [this] { Arena->State(A, TEXT("drum_on")); });
			One.At.Add(178, [this] { Attack(A, "move_drummer_beat"); });
			One.At.Add(179 + Startup("enemy_drummer", "move_drummer_beat"), [this] { Arena->State(A, TEXT("drum_dead")); });
			Add(One);
			// From close by: what is seen on a man
			One.Name = FString::Printf(TEXT("red_drum_close_%s"), When);
			One.Pictures = {40, 56, 58, 61, 66, 80, 112, 118};
			One.Length = 130;
			One.Set = [=, this, Set = One.Set] { Set(); Look(FVector(40.0, -40.0, 165.0), FVector(260.0, -110.0, 118.0), 60.0f); };
			Add(One);
		}
		{
			// His run bends after him, is stopped and turned
			FScene One = Make(TEXT("run"), {40, 66, 74, 86, 98, 110, 124, 130, 150}, 170);
			One.Set = [=, this] { Bearer(); Arena->Rules().SetTransform(Arena->Me(), {0.0f, 1.0f}, {1.0f, 0.0f}); Against(Enemy("boss_higaki"), 9.5f, -2.2f, RedSpear); Look(FVector(-420.0, 210.0, 330.0), FVector(380.0, -40.0, 60.0), 82.0f); };
			One.At.Add(4, [this] { Attack(A, "move_higaki_charge"); });
			const int32 Runs = 5 + Startup("boss_higaki", "move_higaki_charge");
			for (int32 k = 0; k < 50; ++k)
			{
				One.At.Add(Runs + 4 + k, [this]
				{
					hata::Fighter* He = Arena->Rules().FindMutable(A);
					const float Turn = FMath::DegreesToRadians(-1.0f), X = He->facing.x, Y = He->facing.y;
					He->facing = {X * FMath::Cos(Turn) - Y * FMath::Sin(Turn), X * FMath::Sin(Turn) + Y * FMath::Cos(Turn)};
				});
			}
			One.At.Add(Runs + 56, [this] { Arena->Rules().FindMutable(A)->phase = hata::Phase::Idle; Arena->State(A, TEXT("higaki_halted")); });
			Add(One);
		}
		{
			// The glaive monk's wide sweep: from where the player sees it, and from above the ring in which nothing is met, how far he comes with it
			FScene One = Make(TEXT("monk_wide"), {12, 26, 40, 54, 58, 62}, 90);
			One.Set = [=, this] { Bearer(); Against(Enemy("enemy_monk"), 3.0f, 0.0f, RedGlaive); AsPlayer(0.0f); };
			One.At.Add(4, [this] { Attack(A, "move_monk_sweep_1"); });
			Add(One);
			One.Name = FString::Printf(TEXT("red_monk_above_%s"), When);
			One.Pictures = {26, 54};
			One.Set = [=, this, Set = One.Set] { Set(); Look(FVector(-180.0, 0.0, 780.0), FVector(170.0, 0.0, 0.0), 76.0f); };
			Add(One);
		}
		{
			// 倒旗火: three blows, and it goes down burning among them
			FScene One = Make(TEXT("fire"), {}, 290);
			One.Set = [=, this] { Arena->Own({"boon_fallen_fire"}); Bearer(); Three(2.0f); Behind(470.0f, 200.0f, 150.0f); };
			Presses(One, 4, 2);
			One.At.Add(40, [this] { Arena->Rules().SetTransform(Arena->Me(), {-1.9f, -0.9f}, {1.0f, 0.0f}); });
			for (int32 i = 0; i < 3; ++i)
			{
				const int32 From = 60 + 50 * i, Falls = From + 1 + Startup("enemy_ashigaru_swarmer", "move_ashigaru_slash");
				One.At.Add(From - 1, [this]
				{
					hata::Fighter* He = Arena->Rules().FindMutable(B);
					He->phase = hata::Phase::Idle;
					He->position = {1.7f, 0.5f};
					He->facing = hata::Normalized({-1.2f, -0.5f});
				});
				One.At.Add(From, [this] { Attack(B, "move_ashigaru_slash"); });
				if (i == 2) { One.Pictures = {Falls + 1, Falls + 3, Falls + 6, Falls + 12, Falls + 20, Falls + 34, Falls + 60, Falls + 90}; }
			}
			Add(One);
		}
		{
			FScene One = Make(TEXT("cart"), {8, 32, 36, 42, 54, 80, 130}, 140);
			One.Set = [=, this]
			{
				Bearer();
				Arena->Rules().SetTransform(Arena->Me(), {-0.4f, 1.4f}, {1.0f, 0.0f});
				Against(Enemy("boss_higaki"), 3.4f, -0.5f, RedSpear);
				hata::PropDef Cart;
				Cart.tag = "cart";
				Cart.at = {2.2f, -0.5f};
				Cart.radius = 0.9f;
				Cart.hits = 2;
				Thing = Put(Cart, RedCart, 1.0f, 90.0f);
				Behind(400.0f, 200.0f, 150.0f);
			};
			One.At.Add(6, [this] { Arena->Wear(Thing, 1); });
			One.At.Add(30, [this] { Arena->Wear(Thing, 1); });
			Add(One);
		}
		{
			// They rise one after the other, throw their hats away and answer; seen from near and from the side, for the cloth hangs before them
			FScene One = Make(TEXT("sides"), {6, 16, 24, 32, 40, 46, 52, 58, 64, 72, 84, 100, 130, 180}, 190);
			One.Set = [=, this] { Bearer(); Field(hata::FieldOwner::Enemy, 0.0f, true); Look(FVector(330.0, 640.0, 165.0), FVector(490.0, 120.0, 95.0), 62.0f); Arena->Rules().SetTransform(A, {8.5f, -3.4f}, {-1.0f, 0.0f}); };
			One.At.Add(8, [this] { Arena->Rules().GiveField(hata::FieldOwner::Player); });
			Add(One);
		}
	}
}

// What each effect of the chapter costs by itself: the same scene again and again with and without the feedback, as fast as the machine can.
bool AHataFxTour::MeasureAlone(float DeltaSeconds)
{
	static_assert(UE_ARRAY_COUNT(RedAlone) <= 16);
	const int32 Number = AloneBlock / (2 * RedRounds), Round = AloneBlock / 2 % RedRounds;
	const bool bOn = AloneBlock % 2 == 1;
	if (Number >= int32(UE_ARRAY_COUNT(RedAlone)))
	{
		return false;
	}
	const FScene* One = Scenes.FindByPredicate([&](const FScene& Of) { return Of.Name == FString(TEXT("red_")) + RedAlone[Number]; });
	FString Only;                                              // -HataFxTourAlone=banner: these alone, when one thing has to be measured again
	if (!One || (FParse::Value(FCommandLine::Get(), TEXT("HataFxTourAlone="), Only) && !One->Name.Contains(Only)))
	{
		++AloneBlock;
		return true;
	}
	FStatUnitData* Unit = GetWorld()->GetGameViewport() ? GetWorld()->GetGameViewport()->GetStatUnitData() : nullptr;
	if (AloneBlock == 0 && Tick60 == 0)
	{
		HataFxTour::FixedStep(false);
		for (const TCHAR* Command : {TEXT("t.MaxFPS 0"), TEXT("r.VSync 0"), TEXT("stat unit")}) { GEngine->Exec(GetWorld(), Command); }
	}
	if (Tick60 == 0)
	{
		for (AActor* Prop : Props) { Prop->Destroy(); }
		Props.Reset();
		Shown.Reset();
		Weapons.Reset();
		Arena->Clear();
		A = B = hata::kNoFighter;
		One->Set();
		Light(One->bNight);
		GetWorld()->GetSubsystem<UHataFeedback>()->Attach(Arena, One->bNight ? TEXT("room_ch1_burnt_paddy") : TEXT("room_ch1_supply_road"));
		for (TActorIterator<AHataFxDirector> It(GetWorld()); It; ++It) { Fx = *It; }
		Fx->Stage(&Arena->Memory);
		Fx->SetShown(bOn, bOn);
	}
	if (const TFunction<void()>* Do = One->At.Find(Tick60))
	{
		(*Do)();
	}
	Arena->Step();
	Arm();
	if (Unit && Round > 0 && Tick60 > RedWarm)
	{
		Costs[bOn][0].Add(Unit->RawGameThreadTime);
		Costs[bOn][1].Add(Unit->RawRenderThreadTime);
		Costs[bOn][2].Add(Unit->RawGPUFrameTime[0]);
		Costs[bOn][3].Add(float(Fx->LastTickMs()));
		Costs[bOn][4].Add(Unit->RawFrameTime);
	}
	if (bOn && Tick60 > 1)
	{
		Worst.SetNumZeroed(FMath::Max(Worst.Num(), Round + 1));
		FVector2f& Slowest = Worst[Round];
		Slowest = float(Fx->LastTickMs()) > Slowest.X ? FVector2f(float(Fx->LastTickMs()), Tick60) : Slowest;
	}
	if (++Tick60 <= One->Length)
	{
		return true;
	}
	Tick60 = 0;
	if (++AloneBlock % (2 * RedRounds) == 0)
	{
		FString Line;
		const TCHAR* const Names[] = {TEXT("game thread"), TEXT("render thread"), TEXT("GPU"), TEXT("own tick"), TEXT("whole frame")};
		// A beat or a fall is one frame, which no median shows. The slowest one of all rounds is as often as not somebody else's work on the same computer, so each round has its own.
		TArray<float> Each;
		FString When;
		for (const FVector2f& Slowest : Worst) { Each.Add(Slowest.X); When += FString::Printf(TEXT(" %.2f@%d"), Slowest.X, int32(Slowest.Y)); }
		Line = FString::Printf(TEXT(", own slowest frame of a round %.2f ms (median; from the very first round on, ms@tick:%s)"), RedShare(Each, 0.5f), *When);
		Worst.Reset();
		for (int32 i = 0; i < 5; ++i)
		{
			Line += FString::Printf(TEXT(", %s %+.2f ms (one frame in ten %+.2f)"), Names[i], RedShare(Costs[1][i], 0.5f) - (i != 3 ? RedShare(Costs[0][i], 0.5f) : 0.0f), RedShare(Costs[1][i], 0.9f) - (i != 3 ? RedShare(Costs[0][i], 0.9f) : 0.0f));
			Costs[0][i].Reset();
			Costs[1][i].Reset();
		}
		UE_LOG(LogHata, Display, TEXT("HATA_FXTOUR alone %s%s"), RedAlone[Number], *Line);
	}
	return true;
}
