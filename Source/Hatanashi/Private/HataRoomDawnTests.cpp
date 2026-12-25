// Hata.Room.Dawn: the light of a room in which morning comes while one fights. It glides, it arrives, and nobody disturbs it by asking twice.
#include "HataRoomActors.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHataRoomDawnTest, "Hata.Room.Dawn", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FHataRoomDawnTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>();
	Sun->SetMobility(EComponentMobility::Movable);
	APointLight* Lamp = World->SpawnActor<APointLight>();
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->PointLightComponent->SetIntensity(500.0f);
	APostProcessVolume* Look = World->SpawnActor<APostProcessVolume>();
	Look->Settings.AutoExposureMinBrightness = 0.75f;
	Look->Settings.AutoExposureMaxBrightness = 1.25f;
	const auto Fire = [World](float Flicker)
	{
		AHataRoomFire* One = World->SpawnActor<AHataRoomFire>();
		One->Light->SetIntensity(1000.0f);
		One->Flicker = Flicker;
		return One;
	};
	AHataRoomFire* Still = Fire(0.0f);
	AHataRoomFire* Wild = Fire(0.25f);
	AHataRoomDawn* Dawn = World->SpawnActor<AHataRoomDawn>();
	Dawn->Sun = Sun;
	Dawn->Look = Look;
	Dawn->Steps.SetNum(3);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FHataRoomLight& Step = Dawn->Steps[Index];
		Step.SkyNits = FMath::Pow(10.0f, static_cast<float>(Index));          // 1, 10, 100
		Step.SunLux = 8.0f;
		Step.SunYaw = Index == 2 ? 90.0f : -100.0f;                            // the moon goes, the sun comes from elsewhere
		Step.Exposure = 1.0f + Index;
		Step.Lamps = 1.0f - 0.25f * Index;
	}
	World->BeginPlay();
	Wild->DispatchBeginPlay();
	Dawn->DispatchBeginPlay();

	TestEqual(TEXT("begins with the first step"), Dawn->Current(), 1);
	TestFalse(TEXT("does nothing while nothing changes"), Dawn->IsActorTickEnabled());

	AHataRoomDawn::Show(World, 2, 2.0f);
	TestTrue(TEXT("glides"), Dawn->IsActorTickEnabled());
	TestEqual(TEXT("and does not jump"), Dawn->Now().SkyNits, 1.0f);
	Dawn->Tick(1.0f);
	TestTrue(TEXT("half way is the middle of the ratio, not of the difference"), FMath::IsNearlyEqual(Dawn->Now().SkyNits, 3.16f, 0.05f));
	TestTrue(TEXT("the lamp on its way"), FMath::IsNearlyEqual(Lamp->PointLightComponent->Intensity, 437.5f, 1.0f));
	const float There = Dawn->Now().SkyNits;
	AHataRoomDawn::Show(World, 2, 2.0f);
	Dawn->Tick(0.5f);
	TestTrue(TEXT("asked again it goes on and does not begin anew"), Dawn->Now().SkyNits > There + 1.0f);
	Dawn->Tick(1.0f);
	TestEqual(TEXT("arrives"), Dawn->Now().SkyNits, 10.0f);
	TestFalse(TEXT("and rests"), Dawn->IsActorTickEnabled());
	TestTrue(TEXT("the eye keeps its range"), FMath::IsNearlyEqual(Look->Settings.AutoExposureMinBrightness, 1.75f, 0.001f) && FMath::IsNearlyEqual(Look->Settings.AutoExposureMaxBrightness, 2.25f, 0.001f));

	// It has 0.75 of the lamps now. A steady fire that begins after the dawn has spoken still learns of it, and one that flickers goes on doing so.
	Still->DispatchBeginPlay();
	TestTrue(TEXT("a steady fire"), FMath::IsNearlyEqual(Still->Light->Intensity, 750.0f, 0.1f));
	Wild->Tick(0.03f);
	TestTrue(TEXT("a wild fire"), Wild->Light->Intensity > 74.0f && Wild->Light->Intensity <= 940.0f && Wild->IsActorTickEnabled());

	// The sun moves by 170 degrees: it never stands in between, and it is dark when it leaves.
	AHataRoomDawn::Show(World, 7, 2.0f);
	TestEqual(TEXT("beyond the last step is the last one"), Dawn->Current(), 3);
	bool bSwept = false;
	float Darkest = 8.0f;
	for (int32 Frame = 0; Frame < 200; ++Frame)
	{
		Dawn->Tick(0.0101f);
		const double Yaw = Sun->GetActorRotation().Yaw;
		bSwept |= !FMath::IsNearlyEqual(Yaw, -100.0, 0.1) && !FMath::IsNearlyEqual(Yaw, 90.0, 0.1);
		Darkest = FMath::Min(Darkest, Sun->GetLightComponent()->Intensity);
	}
	TestFalse(TEXT("no shadow sweeps through the room"), bSwept);
	TestTrue(TEXT("the sun is out while it moves"), Darkest < 0.2f);
	TestTrue(TEXT("and back at the end"), FMath::IsNearlyEqual(Sun->GetLightComponent()->Intensity, 8.0f, 0.001f) && FMath::IsNearlyEqual(Sun->GetActorRotation().Yaw, 90.0, 0.1));

	TestTrue(TEXT("the steady fire at the last step"), FMath::IsNearlyEqual(Still->Light->Intensity, 500.0f, 0.1f));

	AHataRoomDawn::Show(World, 1, 0.0f);
	TestTrue(TEXT("in no time at all, for a room that opens in the middle"), Dawn->Now().SkyNits == 1.0f && !Dawn->IsActorTickEnabled() && FMath::IsNearlyEqual(Lamp->PointLightComponent->Intensity, 500.0f, 0.01f));
	Dawn->Destroy();
	AHataRoomDawn::Show(World, 2);                             // a room without a dawn
	AHataRoomDawn::Show(nullptr, 2);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return !HasAnyErrors();
}

#endif
