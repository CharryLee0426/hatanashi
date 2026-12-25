#pragma once
// The core works in metres on a right-handed ground plane; Unreal in centimetres with Y pointing the other way.
// Contract file: only the integrator changes it. Every conversion in the game goes through here.
#include "CoreMinimal.h"
#include "Hata/Types.h"

namespace HataUnits
{
	constexpr double CmPerMetre = 100.0;
	inline FVector ToWorld(hata::Vec2 P, double Z = 0.0) { return FVector(P.x * CmPerMetre, -P.y * CmPerMetre, Z); }
	inline hata::Vec2 ToCore(const FVector& P) { return {static_cast<float>(P.X / CmPerMetre), static_cast<float>(-P.Y / CmPerMetre)}; }
	inline FRotator ToRotation(hata::Vec2 Facing) { return FRotator(0.0, FMath::RadiansToDegrees(FMath::Atan2(-static_cast<double>(Facing.y), static_cast<double>(Facing.x))), 0.0); }
	inline hata::Vec2 ToFacing(const FRotator& R) { const double A = FMath::DegreesToRadians(R.Yaw); return {static_cast<float>(FMath::Cos(A)), static_cast<float>(-FMath::Sin(A))}; }
	inline FString ToText(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
	inline std::string ToStd(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
}
