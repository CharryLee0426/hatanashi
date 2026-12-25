#pragma once
// The ink on one square, texel by texel. A brush with a belly and a tip leaves it; it creeps along the fibres for a moment, shines while it is
// wet and dries dull, and a long pull runs dry and shows the hairs. HataUiWriting.cpp moves the brush; SourceUi/scripts/build_strokes.py has
// the same brush for whoever draws the strokes.
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Hata/Writing.h"

class UTexture2D;

namespace HataUi
{
enum class EHataGround : uint8 { Paper, Cloth };

class FHataInk
{
public:
	static constexpr int32 Tile = 32;
	static constexpr float DrySeconds = 4.5f;                    // until nothing changes any more
	// Texels along one side, a multiple of Tile. Seed: no two squares have the same fibres.
	FHataInk(const hata::StrokeChar& What, int32 Texels, EHataGround Ground, int32 Seed);

	struct FTip { FVector2f At = FVector2f::ZeroVector; float Width = 0.0f; };       // the middle of the belly, in shares of the square
	FTip TipAt(int32 Stroke, float Share) const;
	// The brush goes on along this stroke, up to this share of its length. Shake: how far the hand is off its way now. Swell: more ink than
	// the stroke asks for, where the brush rests.
	void Pull(int32 Stroke, float Share, float Now, const FVector2f& Shake = FVector2f::ZeroVector, float Swell = 1.0f);
	void Dry(float Now);                                         // colours whatever has changed since, and sends it to the picture
	const FSlateBrush& Picture() const { return Ink; }
	const FSlateBrush& Trace() const { return Shape; }           // the whole character as a mask: what is still to be written
	int32 Recoloured() const { return Sent; }                    // texels of the last Dry

private:
	// Run: from the beginning of the stroke, in sides. Hairs: how far they may part here, 0 where it turns and where a press closes the stroke.
	// Spent: how little ink is left in the brush, whatever the way it has gone.
	struct FSample { FVector2f At, Way; float Width, Share, Run, Hairs = 1.0f, Spent = 0.0f; };
	void Stamp(const FSample& Where, int32 Stroke, float Now);
	FColor Colour(int32 X, int32 Y, float Now) const;
	void Lay(TStrongObjectPtr<UTexture2D>& Texture, FSlateBrush& Brush, const TArray<FColor>& Pixels, int32 Size);

	const int32 Side;
	const EHataGround Ground;
	const int32 Seed;
	const float Fine;                                            // texels here for one at 768, the size at which it was tuned
	TArray<TArray<FSample>> Ways;
	FVector2f Shook = FVector2f::ZeroVector;                     // the Shake of the last Pull
	TArray<int32> Next;                                          // of each stroke: the first sample that is not on the paper yet
	TArray<float> Deep;                                          // texels from the edge of the ink, positive inside
	TArray<float> Born;                                          // when the brush was there last
	TArray<float> Bare;                                          // 0..1: how much of the paper the hairs have left free
	TArray<float> Fresh;                                         // of each tile: its newest Born
	TArray<bool> Touched;                                        // of each tile: since the last Dry
	TStrongObjectPtr<UTexture2D> InkTexture, ShapeTexture;
	FSlateBrush Ink, Shape;
	uint32 Frame = 0;
	int32 Sent = 0;
};
}
