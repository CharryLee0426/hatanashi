// Hata.Fx: the cloth of a banner hides nobody whom it can help hiding, and says whether it helps.
#include "HataFxCloth.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr auto ClothTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;
	const FVector ClothTestEye(-420.0, 0.0, 190.0);              // the camera, behind him; he looks along X
	FHataSeen ClothTestMan(double X, double Y, float Matters = 1.0f) { return {FVector(X, Y, 0.0), 170.0f, Matters}; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxClothHides, "Hata.Fx.Cloth.What lies behind it is hidden and nothing else", ClothTestFlags)
bool FHataFxClothHides::RunTest(const FString&)
{
	const FHataSeen Foe = ClothTestMan(300.0, 0.0);
	FHataCloth Great = FHataCloth::Field(FVector(100.0, 0.0, 0.0), 90.0f);
	TestTrue(TEXT("the great one stands before him with its broad side"), Great.Hides(ClothTestEye, Foe) > 0.7f);
	TestEqual(TEXT("whoever stands before it is seen"), Great.Hides(ClothTestEye, ClothTestMan(0.0, 0.0)), 0.0f);
	TestEqual(TEXT("whoever stands beside it is seen"), Great.Hides(ClothTestEye, ClothTestMan(300.0, 400.0)), 0.0f);
	Great.Yaw = 0.0f;
	TestTrue(TEXT("edge-on it hides next to nothing"), Great.Hides(ClothTestEye, Foe) < 0.15f);

	const FHataCloth Right = FHataCloth::Own(FVector(-150.0, 0.0, 0.0), 90.0f), Left = FHataCloth::Own(FVector(-150.0, 0.0, 0.0), -90.0f);
	const FHataSeen Beside = ClothTestMan(100.0, 60.0);
	TestTrue(TEXT("his own hangs on one side of its pole"), Right.Hides(ClothTestEye, Beside) > 0.0f);
	TestEqual(TEXT("and on the other there is nothing"), Left.Hides(ClothTestEye, Beside), 0.0f);
	const FHataSeen Both[] = {Beside, ClothTestMan(100.0, -400.0, 3.0f)};
	TestEqual(TEXT("each of them counts as much as he matters"), Right.Hides(ClothTestEye, Both), Right.Hides(ClothTestEye, Beside) * 0.25f, 0.001f);
	TestEqual(TEXT("nobody is there"), Right.Hides(ClothTestEye, TConstArrayView<FHataSeen>()), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxClothClears, "Hata.Fx.Cloth.It turns until it hides nobody", ClothTestFlags)
bool FHataFxClothClears::RunTest(const FString&)
{
	FRandomStream Dice(4);
	int32 Better = 0, Hidden = 0;
	for (int32 i = 0; i < 200; ++i)
	{
		const FVector Foot(Dice.FRandRange(-250.0f, 250.0f), Dice.FRandRange(-90.0f, 90.0f), 0.0);
		const FHataSeen Whom[] = {ClothTestMan(0.0, 0.0), ClothTestMan(Dice.FRandRange(150.0f, 500.0f), Dice.FRandRange(-150.0f, 150.0f))};
		for (const bool bField : {false, true})
		{
			FHataCloth Cloth = bField ? FHataCloth::Field(Foot, Dice.FRandRange(-180.0f, 180.0f)) : FHataCloth::Own(Foot, Dice.FRandRange(-180.0f, 180.0f));
			const float Was = Cloth.Nears(ClothTestEye, Whom), Old = Cloth.Yaw;
			const bool InHim = Cloth.Beside(Whom[0].Feet) < 32.0f;       // then it has another reason to go
			Cloth.Yaw += Cloth.Clears(ClothTestEye, Whom, false, 0.0f);
			const float Is = Cloth.Nears(ClothTestEye, Whom);
			TestTrue(FString::Printf(TEXT("%d: not worse than it was"), i), Is <= Was + 0.051f || InHim);
			TestTrue(FString::Printf(TEXT("%d: and it stays when nothing is behind it"), i), Was > 0.0f || InHim || FMath::Abs(FMath::FindDeltaAngleDegrees(Old, Cloth.Yaw)) < 45.0f);
			Better += Was > 0.2f && Is < 0.12f;
			Hidden += Was > 0.2f;
			TestTrue(FString::Printf(TEXT("%d: hardly anything of the two is hidden, %.2f"), i, Is), Is < 0.3f);
		}
	}
	TestTrue(TEXT("some of them were hidden"), Hidden > 30);
	TestTrue(FString::Printf(TEXT("%d of %d are free now"), Better, Hidden), Better > Hidden * 0.8f);

	const FHataSeen Him[] = {ClothTestMan(0.0, 0.0)};
	FHataCloth Planted = FHataCloth::Own(FVector(80.0, 200.0, 0.0), 0.0f);
	Planted.Yaw += Planted.Clears(ClothTestEye, Him, true);
	const double Looks = (Planted.Foot - ClothTestEye).Rotation().Yaw;
	TestTrue(TEXT("just planted, and nobody near: one sees its broad side"), FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Looks - Planted.Yaw))) > 0.65);
	TestEqual(TEXT("and it hides nobody"), Planted.Hides(ClothTestEye, Him[0]), 0.0f);
	FHataCloth Great = FHataCloth::Field(FVector(700.0, 60.0, 0.0), 90.0f);
	Great.Yaw += Great.Clears(ClothTestEye, Him, true, -0.04f);
	TestTrue(TEXT("the great one stands edge-on to the lane even if nobody is behind it yet"), Great.Broad(ClothTestEye) < 0.35f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxClothHisHead, "Hata.Fx.Cloth.It goes round him and not through his head", ClothTestFlags)
bool FHataFxClothHisHead::RunTest(const FString&)
{
	const FHataSeen Him = {FVector::ZeroVector, 170.0f, 2.0f};
	TestTrue(TEXT("it hangs in him"), FHataCloth::Own(FVector(50.0, 0.0, 0.0), 180.0f).Beside(Him.Feet) < 1.0f);
	TestEqual(TEXT("it hangs away from him"), FHataCloth::Own(FVector(50.0, 0.0, 0.0), 0.0f).Beside(Him.Feet), 52.6f, 0.1f);
	FHataCloth Bellied = FHataCloth::Own(FVector(50.0, 0.0, 0.0), 160.0f);
	const float Flat = Bellied.Beside(Him.Feet);
	Bellied.Bows = 22.0f;
	TestTrue(TEXT("a full cloth reaches farther to its right"), Bellied.Beside(Him.Feet) < Flat - 5.0f);

	// He plants it 50 centimetres before him, wherever he looks, and the cloth hangs to his right as it did in his hand. The camera is behind him, the enemy somewhere.
	int32 Through = 0, Before = 0, Rests = 0, All = 0;
	for (int32 i = 0; i < 360; i += 5)
	{
		for (const float Foe : {-60.0f, -20.0f, 0.0f, 20.0f, 60.0f})
		{
			const FVector Foot = FRotator(0.0, i, 0.0).Vector() * 50.0;
			const FHataSeen Whom[] = {Him, {FRotator(0.0, Foe, 0.0).Vector() * 260.0, 170.0f, 1.0f}};
			FHataCloth Cloth = FHataCloth::Own(Foot, i + 90.0f);
			Cloth.Bows = 22.0f;
			const float Left = Cloth.Clears(ClothTestEye, Whom, true, 0.12f);
			float Least = 1000.0f, Most = 0.0f;
			for (float At = 10.0f; At < FMath::Abs(Left); At += 5.0f)
			{
				FHataCloth On = Cloth;
				On.Yaw += Left < 0.0f ? -At : At;
				Least = FMath::Min(Least, On.Beside(Him.Feet));
				Most = FMath::Max(Most, On.Hides(ClothTestEye, Him));
			}
			Cloth.Yaw += Left;
			++All;
			Through += Least < 15.0f;
			Before += Most > 0.4f;
			Rests += Cloth.Beside(Him.Feet) < 25.0f || Cloth.Hides(ClothTestEye, Him) > 0.1f;
		}
	}
	TestEqual(FString::Printf(TEXT("of %d plantings so many sweep through him"), All), Through, 0);
	TestTrue(FString::Printf(TEXT("and %d before his face"), Before), Before < All / 12);
	TestEqual(TEXT("in none does it come to rest there"), Rests, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxClothTurn, "Hata.Fx.Cloth.It turns without a jump and says every change", ClothTestFlags)
bool FHataFxClothTurn::RunTest(const FString&)
{
	for (const float Step : {1.0f / 144.0f, 1.0f / 30.0f})
	{
		FHataTurn Turn;
		Turn.Left = -270.0f;
		float Went = 0.0f, Largest = 0.0f, Was = 0.0f;
		for (float T = 0.0f; T < 1.6f; T += Step)
		{
			Went += Turn.Step(420.0f, 9.0f, 16.0f, Step);
			Largest = FMath::Max(Largest, FMath::Abs(Turn.Speed - Was));
			Was = Turn.Speed;
		}
		TestEqual(TEXT("the long way round, and there it stays"), Went, -270.0f, 2.0f);
		TestTrue(TEXT("it does not start with a jerk"), Largest < 420.0f * 16.0f * Step + 1.0f);
	}
	FHataTold Told;
	TestTrue(TEXT("it begins"), Told.Tells(true, 5.0f, 1.1f));
	TestFalse(TEXT("said once"), Told.Tells(true, 5.1f, 1.1f));
	TestFalse(TEXT("it ends while that dust still flies"), Told.Tells(false, 5.5f, 1.1f));
	TestTrue(TEXT("and is said as soon as there is room"), Told.Tells(false, 6.2f, 1.1f));
	TestFalse(TEXT("a flicker"), Told.Tells(true, 6.5f, 1.1f));
	TestFalse(TEXT("that is over is not said"), Told.Tells(false, 7.4f, 1.1f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxClothSieve, "Hata.Fx.Cloth.What is still behind it is seen through it", ClothTestFlags)
bool FHataFxClothSieve::RunTest(const FString&)
{
	const FHataSeen Foe = ClothTestMan(300.0, 0.0);
	const FVector Chest = Foe.Feet + FVector(0.0, 0.0, 113.0), Half = FMath::Lerp(ClothTestEye, Chest, 0.5);
	const TArray<FHataSpot> Spot = {{Chest}}, Himself = {{Chest, true}};
	const FHataCloth Great = FHataCloth::Field(FVector(100.0, 0.0, 0.0), 90.0f);
	for (const bool bWall : {true, false})
	{
		TestEqual(TEXT("open on the way to him"), HataFx::Opens(ClothTestEye, Half, Spot, bWall), 1.0f, 0.001f);
		TestEqual(TEXT("tight a metre beside it"), HataFx::Opens(ClothTestEye, Half + FVector(0.0, 100.0, 0.0), Spot, bWall), 0.0f);
		TestEqual(TEXT("tight behind him"), HataFx::Opens(ClothTestEye, Chest + (Chest - ClothTestEye).GetSafeNormal() * 60.0, Spot, bWall), 0.0f);
	}
	TestEqual(TEXT("a wall opens wide"), HataFx::Opens(ClothTestEye, Half + FVector(0.0, 40.0, 0.0), Spot, true), 1.0f, 0.001f);
	TestEqual(TEXT("a cloth only as wide as he is seen from there"), HataFx::Opens(ClothTestEye, Half + FVector(0.0, 40.0, 0.0), Spot), 0.0f);
	const FVector Against = Chest - (Chest - ClothTestEye).GetSafeNormal() * 12.0;
	TestEqual(TEXT("what hangs against an enemy stays tight"), HataFx::Opens(ClothTestEye, Against, Spot), 0.0f);
	TestTrue(TEXT("and before his own face it opens"), HataFx::Opens(ClothTestEye, Against, Himself) > 0.95f);
	TestTrue(TEXT("less than a third of him stays hidden"), Great.Hides(ClothTestEye, Foe, Spot) < 0.34f);
	FHataCloth White = FHataCloth::Own(FVector(100.0, -30.0, 0.0), 90.0f);
	TestTrue(TEXT("the white one before him"), White.Hides(ClothTestEye, Foe) > 0.15f);
	TestTrue(TEXT("and next to nothing of him hidden by it"), White.Hides(ClothTestEye, Foe, Spot) < 0.2f * White.Hides(ClothTestEye, Foe));
	TestEqual(TEXT("nobody is named: it is tight"), Great.Hides(ClothTestEye, Foe, TConstArrayView<FHataSpot>()), Great.Hides(ClothTestEye, Foe));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataFxClothSail, "Hata.Fx.Cloth.The wind fills it and leaves it", ClothTestFlags)
bool FHataFxClothSail::RunTest(const FString&)
{
	for (const float Step : {1.0f / 144.0f, 1.0f / 60.0f, 1.0f / 20.0f})
	{
		FHataSail Sail;
		float Most = 0.0f, Largest = 0.0f;
		const auto Run = [&](float Wanted, float Seconds)
		{
			for (float T = 0.0f; T < Seconds; T += Step)
			{
				const float Was = Sail.Full;
				Sail.Follow(Wanted, Step);
				Most = FMath::Max(Most, Sail.Full);
				Largest = FMath::Max(Largest, FMath::Abs(Sail.Full - Was) / Step);
			}
		};
		Run(HataFx::SailHelps, 0.35f);
		TestTrue(TEXT("one sees at once that it helps"), Sail.Full > 0.9f);
		Run(HataFx::SailHelps, 1.5f);
		TestEqual(TEXT("full"), Sail.Full, HataFx::SailHelps, 0.02f);
		TestTrue(TEXT("it goes a little too far first"), Most > 1.02f && Most < 1.2f);
		Run(HataFx::SailIdle, 0.45f);
		TestTrue(TEXT("and at once that it does not"), Sail.Full < 0.15f);
		Run(HataFx::SailIdle, 1.5f);
		TestEqual(TEXT("slack"), Sail.Full, HataFx::SailIdle, 0.02f);
		TestTrue(TEXT("it never jumps"), Largest < 9.0f);
	}
	FHataSail Long;
	Long.Follow(1.0f, 30.0f);
	TestTrue(TEXT("a long picture does not tear it"), FMath::IsFinite(Long.Full) && FMath::Abs(Long.Full - 1.0f) < 0.3f);
	return true;
}

#endif
