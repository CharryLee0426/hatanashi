// Hata.Room.Cues: people who come or change their place at a moment of the story, and the gate that they push open.
#include "HataRoomCues.h"
#include "HataFighter.h"
#include "HataRoomPerson.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataRoomCuesTest, "Hata.Room.Cues", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FHataRoomCuesTest::RunTest(const FString& Parameters)
{
	// The lens: 90 degrees wide, 16 to 9, along +X.
	const auto Sees = [](double X, double Y, double Z) { return UHataRoomCues::Within(FVector::ZeroVector, FRotator::ZeroRotator, 90.0f, 16.0f / 9.0f, FVector(X, Y, Z)); };
	TestTrue(TEXT("before the lens"), Sees(500.0, 0.0, 0.0));
	TestTrue(TEXT("at the edge"), Sees(500.0, 520.0, 0.0));
	TestFalse(TEXT("beside the picture"), Sees(500.0, 900.0, 0.0));
	TestFalse(TEXT("above it"), Sees(500.0, 0.0, 450.0));
	TestFalse(TEXT("behind"), Sees(-500.0, 0.0, 0.0));
	TestEqual(TEXT("a leaf is shut at first"), AHataRoomLeaf::Opened(0.0f), 0.0f);
	TestEqual(TEXT("and open at the end"), AHataRoomLeaf::Opened(1.0f), 1.0f);
	TestTrue(TEXT("a heavy one: it starts slowly"), AHataRoomLeaf::Opened(0.2f) < 0.1f);

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	const auto Man = [World](const FString& Moment, const FVector& First, const FVector& Then, bool bNotBefore, bool bPushes)
	{
		AHataRoomPerson* One = World->SpawnActorDeferred<AHataRoomPerson>(AHataRoomPerson::StaticClass(), FTransform(First));
		One->Moment = Moment;
		One->There = FTransform(FRotator(0.0, 90.0, 0.0), Then);
		One->bNotBefore = bNotBefore;
		One->bPushes = bPushes;
		One->ThereTrunk = bPushes ? 0.0f : 30.0f;
		One->FinishSpawning(FTransform(First));
		return One;
	};
	AHataRoomPerson* Moves = Man(TEXT("line_a"), FVector(0.0, 0.0, 85.0), FVector(900.0, 0.0, 85.0), false, false);
	AHataRoomPerson* Comes = Man(TEXT("line_b"), FVector(0.0, 900.0, 85.0), FVector(0.0, 900.0, 85.0), true, false);
	AHataRoomPerson* Waits = Man(TEXT("line_a"), FVector(0.0, -900.0, 85.0), FVector(2000.0, 0.0, 85.0), false, false);
	AHataRoomPerson* Pushes[2] = {Man(TEXT("line_c"), FVector(5000.0, 60.0, 85.0), FVector(5000.0, 60.0, 85.0), true, true), Man(TEXT("line_c"), FVector(5000.0, 160.0, 85.0), FVector(5000.0, 160.0, 85.0), true, true)};
	AHataFighter* Lies = World->SpawnActor<AHataFighter>(FVector(2040.0, 0.0, 85.0), FRotator::ZeroRotator);
	AHataRoomLeaf* Leaf = World->SpawnActor<AHataRoomLeaf>(FVector(5070.0, 0.0, 0.0), FRotator::ZeroRotator);
	Leaf->Moment = TEXT("open");
	Leaf->Opens = 60.0f;
	Leaf->Seconds = 2.0f;
	World->BeginPlay();
	for (AHataRoomPerson* One : {Moves, Comes, Waits, Pushes[0], Pushes[1]}) { One->DispatchBeginPlay(); }
	const auto Run = [&](float Seconds)
	{
		for (float Passed = 0.0f; Passed < Seconds; Passed += 0.05f)
		{
			for (AHataRoomPerson* One : {Moves, Comes, Waits, Pushes[0], Pushes[1]}) { One->Tick(0.05f); }
			Leaf->Tick(0.05f);
		}
	};
	Run(1.0f);
	TestTrue(TEXT("whoever waits for a moment is not seen before it"), Comes->IsHidden() && Pushes[0]->IsHidden());
	TestTrue(TEXT("and is no obstacle"), Comes->Trunk->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	TestFalse(TEXT("the other one stands where he was"), Moves->IsHidden() || Moves->IsThere());

	UHataRoomCues::Pretend(World, TEXT("line_a"));
	Run(1.0f);
	TestTrue(TEXT("at his moment he is at his second place"), Moves->IsThere() && FVector::Dist2D(Moves->GetActorLocation(), FVector(900.0, 0.0, 0.0)) < 1.0);
	TestTrue(TEXT("where nobody walks through him"), Moves->Trunk->GetCollisionEnabled() != ECollisionEnabled::NoCollision);
	TestTrue(TEXT("this is not the moment of the others"), Comes->IsHidden() && Pushes[0]->IsHidden());
	TestFalse(TEXT("nobody goes where somebody lies"), Waits->IsThere());
	if (Lies) { Lies->SetActorLocation(FVector(3000.0, 0.0, 85.0)); }
	Run(0.5f);
	TestTrue(TEXT("until he is gone"), Waits->IsThere());

	UHataRoomCues::Pretend(World, TEXT("open"));
	Run(0.1f);
	TestTrue(TEXT("nobody comes in the very moment, for the picture may just be changing"), Comes->IsHidden());
	Run(0.4f);
	TestFalse(TEXT("when the room opens everybody comes who still waits"), Comes->IsHidden() || Pushes[0]->IsHidden() || Pushes[1]->IsHidden());
	UHataRoomCues::Pretend(World, TEXT("line_c"));
	const double Reach = FVector::Dist2D(Pushes[1]->GetActorLocation(), Leaf->GetActorLocation());
	Run(1.0f);
	TestTrue(TEXT("nobody looks in this world: the leaf waits for a while"), Leaf->IsReady() && !Leaf->IsSeen() && FMath::IsNearlyZero(Leaf->GetActorRotation().Yaw, 0.01));
	Run(2.8f);
	TestTrue(TEXT("the leaf moves"), Leaf->GetActorRotation().Yaw > 5.0 && Leaf->GetActorRotation().Yaw < 55.0);
	Run(2.0f);
	TestTrue(TEXT("and stands open"), FMath::IsNearlyEqual(Leaf->GetActorRotation().Yaw, 60.0, 0.1));
	TestTrue(TEXT("the men went with it, no nearer to its hinge and no further"), FMath::IsNearlyEqual(FVector::Dist2D(Pushes[1]->GetActorLocation(), Leaf->GetActorLocation()), Reach, 0.5)
		&& FVector::Dist2D(Pushes[1]->GetActorLocation(), FVector(5000.0, 160.0, 0.0)) > 100.0);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
