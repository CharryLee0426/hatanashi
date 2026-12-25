#include "HataFxCamera.h"
#include "HataFxSettings.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"

namespace
{
	constexpr int32 FxMaxKicks = 6;
	constexpr float FxMostPush = 9.0f, FxMostTurn = 2.0f, FxMostZoom = 6.0f;     // several blows at once must not throw the view about
}

void UHataFxCamera::Kick(const FHataKick& Kick)
{
	if (Active.Num() >= FxMaxKicks)
	{
		Active.RemoveAt(0);
	}
	bOdd = !bOdd;
	Active.Add({Kick, 0.0f, bOdd ? 1.0f : -1.0f});
}

void UHataFxCamera::Hurt(float Strength) { Pain = FMath::Clamp(FMath::Max(Pain, Strength), 0.0f, 1.0f); }

FHataKick UHataFxCamera::Now() const
{
	FHataKick Sum;
	for (const FActive& One : Active)
	{
		const float Share = One.Age / FMath::Max(One.Kick.Seconds, 0.01f), Left = FMath::Square(FMath::Max(0.0f, 1.0f - Share));
		// The push is at its strongest at once and swings back twice. The zoom has no swing, or it would read as a stutter.
		Sum.Push += One.Kick.Push * Left * FMath::Cos(One.Age * 62.0f);
		Sum.Turn += One.Kick.Turn * Left * One.Sign * FMath::Sin(One.Age * 71.0f + 0.9f);
		Sum.Zoom += One.Kick.Zoom * Left * FMath::Min(1.0f, One.Age / 0.03f);
	}
	Sum.Push = Sum.Push.GetClampedToMaxSize(FxMostPush);
	Sum.Turn = FMath::Clamp(Sum.Turn, -FxMostTurn, FxMostTurn);
	Sum.Zoom = FMath::Clamp(Sum.Zoom, -FxMostZoom, FxMostZoom);
	return Sum;
}

bool UHataFxCamera::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	Super::ModifyCamera(DeltaTime, InOutPOV);
	if (const float Scale = FMath::Clamp(UHataFxSettings::Get().CameraShake, 0.0f, 1.0f); Scale > 0.0f && Active.Num() > 0)
	{
		const FHataKick Sum = Now();
		InOutPOV.Location += Sum.Push * Scale;
		InOutPOV.Rotation += FRotator(Sum.Turn * Scale * 0.6f, 0.0f, Sum.Turn * Scale);
		InOutPOV.FOV = FMath::Clamp(InOutPOV.FOV + Sum.Zoom * Scale, 20.0f, 130.0f);
	}
	if ((bMoved || Active.Num() > 0) && CameraOwner)
	{
		// Motion blur would smear the whole picture over a kick, at the moment the player has to read the fight. The frame after
		// the last kick counts too: after a hitch the view can jump back in one step.
		FPostProcessSettings Sharp;
		Sharp.bOverride_MotionBlurAmount = true;
		Sharp.MotionBlurAmount = 0.0f;
		CameraOwner->AddCachedPPBlend(Sharp, 1.0f);
	}
	bMoved = Active.Num() > 0;
	if (Pain > 0.0f && CameraOwner)
	{
		FPostProcessSettings Film;
		Film.bOverride_VignetteIntensity = Film.bOverride_SceneColorTint = true;
		Film.VignetteIntensity = 1.3f;
		Film.SceneColorTint = FLinearColor(1.0f, 0.86f, 0.82f);          // hardly: a lane of blue light has to stay blue while he is hit
		CameraOwner->AddCachedPPBlend(Film, Pain * 0.75f * FMath::Clamp(UHataFxSettings::Get().Flashes, 0.0f, 1.0f));
		Pain = FMath::Max(0.0f, Pain - DeltaTime * 2.6f);
	}
	for (FActive& One : Active)
	{
		One.Age += DeltaTime;
	}
	Active.RemoveAll([](const FActive& One) { return One.Age >= One.Kick.Seconds; });
	return false;
}
