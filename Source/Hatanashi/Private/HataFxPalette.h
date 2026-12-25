#pragma once
#include "CoreMinimal.h"
#include "Hata/Combat.h"

// Colours are linear. Warnings also differ in shape, place and movement, so none of them depends on telling colours apart.
namespace HataPalette
{
	inline const FLinearColor Dust(0.33f, 0.32f, 0.26f), Mud(0.055f, 0.038f, 0.026f), Straw(0.52f, 0.38f, 0.16f), Wood(0.30f, 0.20f, 0.11f), Smoke(0.028f, 0.027f, 0.027f),
		Blood(0.085f, 0.003f, 0.002f), Hemp(0.17f, 0.145f, 0.105f), Indigo(0.03f, 0.04f, 0.075f), Red(0.42f, 0.02f, 0.012f), Ash(0.06f, 0.057f, 0.055f),
		Spark(1.0f, 0.62f, 0.26f), Steel(0.72f, 0.80f, 0.90f), White(1.0f, 0.93f, 0.80f), Fire(1.0f, 0.42f, 0.12f), Air(0.55f, 0.78f, 1.0f), Grudge(0.62f, 0.02f, 0.05f), Call(1.0f, 0.86f, 0.55f), Struck(1.0f, 0.10f, 0.05f),
		Powder(0.88f, 0.87f, 0.84f), Soot(0.045f, 0.042f, 0.04f), Lime(0.60f, 0.585f, 0.53f), Bamboo(0.46f, 0.40f, 0.17f), Clay(0.16f, 0.085f, 0.05f), Match(1.0f, 0.20f, 0.03f),
		Paper(0.72f, 0.66f, 0.52f), Soil(0.34f, 0.275f, 0.195f), Ink(0.006f, 0.006f, 0.008f), Edge(0.90f, 0.96f, 1.0f),
		LimeDust(1.0f, 0.97f, 0.90f);      // whiter than any lime, because a cloud gets only a third of the sunlight that falls on the ground

	// Kind is the number the mark's shader draws: 0 nothing, 1 to 6 as in hata::Telegraph, 7 a call for help.
	struct FWarning { int32 Kind; FLinearColor Colour; float Size; const TCHAR* Name; };
	inline FWarning Of(hata::Telegraph Telegraph)
	{
		switch (Telegraph)
		{
			case hata::Telegraph::Normal: return {1, {1.0f, 0.95f, 0.82f}, 0.75f, TEXT("Normal")};
			case hata::Telegraph::Heavy: return {2, {1.0f, 0.34f, 0.01f}, 1.0f, TEXT("Heavy")};
			case hata::Telegraph::Unparryable: return {3, {1.0f, 0.05f, 0.02f}, 1.0f, TEXT("Unparryable")};
			case hata::Telegraph::Undodgeable: return {4, {0.36f, 0.10f, 1.0f}, 1.05f, TEXT("Undodgeable")};
			case hata::Telegraph::Charge: return {5, {1.0f, 0.70f, 0.02f}, 1.05f, TEXT("Charge")};
			// Sky blue, as the interface has it, and no turquoise: whoever cannot tell red from green sees that as the white of the lime lines on the range.
			case hata::Telegraph::Projectile: return {6, {0.03f, 0.56f, 1.0f}, 1.05f, TEXT("Projectile")};
			case hata::Telegraph::None: break;
		}
		return {0, FLinearColor::Black, 0.0f, TEXT("None")};
	}
}
