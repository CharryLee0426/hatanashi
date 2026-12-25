#pragma once
#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "Math/RandomStream.h"

class AActor;
class UInstancedStaticMeshComponent;
class UHataFxLibrary;

enum class EHataSheet : uint8 { Spark, Puff, Debris, Trail, Flash, Flame, Mark, Smoke, Glow, Count };

// A particle at birth. Its material computes the rest from the game time, so a living particle costs the game thread nothing.
struct FHataParticle
{
	FVector At = FVector::ZeroVector, Velocity = FVector::ZeroVector;
	float Life = 0.5f, Size0 = 4.0f, Size1 = 4.0f;       // centimetres, first and last
	float Gravity = 0.0f, Drag = 1.0f;                   // cm/s2, 1/s
	FLinearColor Colour = FLinearColor::White;
	float Strength = 1.0f;                               // brightness, or opacity for dust
	float Shape = 0.0f, Spin = 0.0f, Floor = -1.0e6f;    // see the shader code in Tools/Editor/import_fx.py
	float Delay = 0.0f;
};

// One instanced quad mesh per material, used as a ring: a new particle takes the place of the oldest one.
class FHataSheets
{
public:
	static constexpr int32 Numbers = 20;
	static constexpr int32 SmokePlaces = 512;            // HataFxGround.cpp checks that the thickest moment of a fight fits into it
	using FNumbers = TStaticArray<float, Numbers>;

	void Create(AActor* Owner, const UHataFxLibrary& Library);
	void Add(EHataSheet Sheet, const FHataParticle& Particle, float Now, FRandomStream& Random);
	void Strip(const FVector& Foot0, const FVector& Tip0, float Time0, const FVector& Foot1, const FVector& Tip1, float Time1, float Life, float Strength, FLinearColor Colour, bool bThin);
	// Marks, flames and glows are written to a place of their own, as often as needed.
	void Put(EHataSheet Sheet, int32 Slot, const FNumbers& Values);
	int32 Capacity(EHataSheet Sheet) const;
	int32 Written() const { return Writes; }             // since Create, for the tour
	int32 Lost(EHataSheet Sheet) const { return Cut[static_cast<int32>(Sheet)]; }     // particles that had to go with more than a fifth of their life left: the ring is too small
	void Show(bool bVisible);

private:
	void Write(EHataSheet Sheet, const FNumbers& Values);
	UInstancedStaticMeshComponent* Meshes[static_cast<int32>(EHataSheet::Count)] = {};   // kept alive by the owning actor
	int32 Next[static_cast<int32>(EHataSheet::Count)] = {};
	TArray<float> Until[static_cast<int32>(EHataSheet::Count)];      // when the particle in each place has a fifth of its life left
	int32 Cut[static_cast<int32>(EHataSheet::Count)] = {};
	int32 Writes = 0;
};
