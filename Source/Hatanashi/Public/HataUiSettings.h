#pragma once
#include "CoreMinimal.h"

// Options of the player that the engine does not keep itself. The settings screen writes them; anybody may read them.
// Quality, resolution and frame limit are in UGameUserSettings. Owner: feat/ui.
struct HATANASHI_API FHataUiSettings
{
	float Volume = 0.8f;             // 0..1, applied to the whole mix by the settings screen
	float LookSpeed = 1.0f;          // 0.2..3, multiplies mouse and stick
	bool bInvertLook = false;
	float TextScale = 1.0f;          // 0.9..1.3
	bool bKeyHints = true;           // the reminder of the kit in the corner
	bool bLessons = true;            // a line that names a move when it is needed for the first time
	bool bParryWords = true;         // 早了, 晚了: a word beside him when his guard has missed the beat
	bool bHelpingHand = true;        // 扶一把: whoever has fallen often in a chapter sets out with more health. Ask it before hata::HelpingHand, and give 0 when it is off

	static const FHataUiSettings& Get();
	static void Set(const FHataUiSettings& Wanted, bool bSave);
	// What the pawn should do with a look input, in the engine's convention that a positive pitch looks up.
	FVector2D Look(const FVector2D& Axis) const { return FVector2D(Axis.X * LookSpeed, Axis.Y * LookSpeed * (bInvertLook ? -1.0 : 1.0)); }
};
