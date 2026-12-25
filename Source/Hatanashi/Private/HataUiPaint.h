#pragma once
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Textures/SlateShaderResource.h"

class FSlateWindowElementList;
struct FCompositeFont;
struct FGeometry;
struct FStandaloneCompositeFont;

namespace HataUi
{
enum class EHataFont : uint8 { Body, Bold, Brush };
enum class EHataAlign : uint8 { Left, Centre, Right };

// Colours of the whole interface. Ink, paper, wood and one red; every other colour has a meaning.
namespace HataColour
{
	inline FLinearColor Hex(uint32 Rgb, float Alpha = 1.0f)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor(uint8(Rgb >> 16), uint8(Rgb >> 8), uint8(Rgb)));
		C.A = Alpha;
		return C;
	}
	inline FLinearColor Thin(FLinearColor C, float Alpha) { C.A *= Alpha; return C; }
	inline const FLinearColor Ink = Hex(0x171311);
	inline const FLinearColor InkSoft = Hex(0x4A4038);          // secondary text on paper
	inline const FLinearColor Paper = Hex(0xEDE4CF);            // text on dark ground
	inline const FLinearColor PaperDim = Hex(0xB9AC93);         // secondary text on dark ground
	inline const FLinearColor Cinnabar = Hex(0xBE3626);
	inline const FLinearColor CinnabarBright = Hex(0xE2553D);   // the same red on dark ground
	inline const FLinearColor Health = Hex(0xC73E2C);
	inline const FLinearColor Stamina = Hex(0x9CB07A);
	inline const FLinearColor Posture = Hex(0xE0A63A);
	inline const FLinearColor Gold = Hex(0xD9B25F);
}

// Brushes and fonts made from the imported assets. Anything missing is drawn as a plain shape or in the engine's own font.
class FHataArt
{
public:
	explicit FHataArt(const TMap<FName, TObjectPtr<UObject>>& Assets);
	const FSlateBrush* Find(FName Name) const { return Brushes.Find(Name); }
	FSlateFontInfo Font(EHataFont Face, float Size) const;      // Size is the em height in units
	bool HasGlyphs(EHataFont Face, const FString& Text) const;
	bool Complete() const { return Missing.IsEmpty(); }
	const TArray<FName>& MissingNames() const { return Missing; }
	static TConstArrayView<const TCHAR*> Names();

private:
	TMap<FName, FSlateBrush> Brushes;
	TSharedPtr<FStandaloneCompositeFont> Faces[3];
	TArray<FName> Missing;
};

struct FHataTextKey
{
	FString Text;
	int32 Size = 0, Width = 0;
	EHataFont Face = EHataFont::Body;
	bool operator==(const FHataTextKey& O) const { return Size == O.Size && Width == O.Width && Face == O.Face && Text == O.Text; }
	friend uint32 GetTypeHash(const FHataTextKey& K) { return HashCombine(GetTypeHash(K.Text), HashCombine(uint32(K.Size), uint32(K.Width) * 4u + uint32(K.Face))); }
};

// A mouse target of the frame that is on screen, in units.
struct FHataZone { int32 Id = 0; FBox2f Box; };
// Words of the frame that is on screen, for the picture tour.
struct FHataWords { FString Words; FBox2f Box; bool bDark = false; };      // bDark: ink on something light

// One frame of drawing. All lengths are units: the screen is about 1080 units high, whatever its resolution (see FitScale).
// Texts are placed by the middle of their characters, not by the top of a line box, so that every font lines up.
class FHataPaint
{
public:
	FHataPaint(FSlateWindowElementList& InOut, const FGeometry& InGeometry, int32 InLayer, const FHataArt& InArt, TArray<FHataZone>& InZones, TMap<FHataTextKey, TArray<FString>>& InWraps);
	static float FitScale(const FVector2f& Pixels);

	void Image(FName Name, float X, float Y, float Width, float Height, const FLinearColor& Tint, float Radians = 0.0f);
	void Picture(const FSlateBrush& Brush, float X, float Y, float Width, float Height, const FLinearColor& Tint, float Radians = 0.0f);      // one that is no asset
	void Icon(FName Name, float CentreX, float CentreY, float Size, const FLinearColor& Tint, float Radians = 0.0f) { Image(Name, CentreX - Size * 0.5f, CentreY - Size * 0.5f, Size, Size, Tint, Radians); }
	// The part of a texture given by U and V, for bars that shorten without squeezing the brush marks.
	void Part(FName Name, float X, float Y, float Width, float Height, const FBox2f& Uv, const FLinearColor& Tint);
	void Tiled(FName Name, float X, float Y, float Width, float Height, float TileSize, const FLinearColor& Tint);
	void Cover(FName Name, float X, float Y, float Width, float Height, float TileSize, const FLinearColor& Tint);      // a surface that goes on for ever
	void Fill(float X, float Y, float Width, float Height, const FLinearColor& Colour);
	void Fade(float X, float Y, float Width, float Height, const FLinearColor& From, const FLinearColor& To, bool bDown);      // from one colour to the other, down or to the right
	void Round(float X, float Y, float Width, float Height, float Radius, const FLinearColor& Colour, const FLinearColor& Outline = FLinearColor::Transparent, float Thickness = 0.0f);
	void Disc(float X, float Y, float Radius, const FLinearColor& Colour, const FLinearColor& Outline = FLinearColor::Transparent, float Thickness = 0.0f) { Round(X - Radius, Y - Radius, Radius * 2, Radius * 2, Radius, Colour, Outline, Thickness); }
	void Arc(float X, float Y, float Radius, float FromTurn, float ToTurn, const FLinearColor& Colour, float Thickness);      // in turns, clockwise from the top
	void Lines(const TArray<FVector2f>& Points, const FLinearColor& Colour, float Thickness);

	// Returns the width. Shadow is the strength of a dark outline for texts that stand on the world itself.
	float Text(const FString& Words, float X, float MiddleY, float Size, EHataFont Face, const FLinearColor& Colour, EHataAlign Align = EHataAlign::Left, float Shadow = 0.0f);
	// Ink behind one line of words, no wider than they are, so that they can be read over a bright sky. Before all words of its block.
	void Soak(float X, float MiddleY, float Width, float Size, float Strength = 0.5f, EHataAlign Align = EHataAlign::Left);
	float Width(const FString& Words, float Size, EHataFont Face) const;
	// Breaks Chinese text by the usual rules: no line starts with a closing mark and none ends with an opening one.
	const TArray<FString>& Wrap(const FString& Words, float Size, EHataFont Face, float MaxWidth);
	// Draws wrapped lines from the top down and returns the height used. Visible limits the number of characters.
	float Block(const FString& Words, float X, float Top, float MaxWidth, float Size, EHataFont Face, const FLinearColor& Colour, float LineHeight = 1.55f, EHataAlign Align = EHataAlign::Left, int32 Visible = MAX_int32, float Shadow = 0.0f);
	// Characters one below the other; returns the height used.
	float Column(const FString& Words, float MiddleX, float Top, float Size, EHataFont Face, const FLinearColor& Colour, float Pitch = 1.12f);
	void Zone(int32 Id, float X, float Y, float Width, float Height);
	// Words that nothing may cover during a fight. The marks of coming attacks stay above those in the lower half: FHataUi::Lowest.
	void Keep(float X, float Y, float Width, float Height) { Kept.Add(FBox2f(FVector2f(X, Y), FVector2f(X + Width, Y + Height))); }

	TArray<FBox2f> Kept, Marks;               // Marks: where such marks were drawn
	TArray<FBox2f> Discs;                     // small pictures that hang over a place or show the way to it
	FBox2f Him = FBox2f(ForceInit);           // where he stood when the last of them was drawn that shows the way to something out of view
	TArray<FHataWords>* Heard = nullptr;      // where to write down what is drawn as text; null: nowhere
	float W = 0.0f, H = 0.0f;                 // the screen in units
	float Alpha = 1.0f;                       // multiplies everything
	FVector2f Shift = FVector2f::ZeroVector;  // moves everything
	float TextScale = 1.0f;                   // the player's choice; applied by the screens where text can grow
	double Now = 0.0;
	bool bZones = true;                       // off for a screen that is only fading out
	int32 Layer = 0;
	const float Scale;                        // pixels per unit
	float Legible(float Size) const { return FMath::Max(Size, 16.0f / Scale); }      // for what has to be read in the middle of a fight: never fewer than 16 pixels high
	const FHataArt& Art;

private:
	FLinearColor Shade(const FLinearColor& Colour) const { return FLinearColor(Colour.R, Colour.G, Colour.B, Colour.A * Alpha); }
	FPaintGeometry At(float X, float Y, float Width, float Height) const;

	FSlateWindowElementList& Out;
	const FGeometry& Geometry;
	TArray<FHataZone>& Zones;
	TMap<FHataTextKey, TArray<FString>>& Wraps;
};

namespace HataEase
{
	inline float In(float Time, float From, float Length) { return FMath::SmoothStep(0.0f, 1.0f, Length > 0.0f ? (Time - From) / Length : (Time >= From ? 1.0f : 0.0f)); }
	inline float Out(float T) { T = 1.0f - FMath::Clamp(T, 0.0f, 1.0f); return 1.0f - T * T * T; }
	inline float Pulse(double Now, float PerSecond) { return 0.5f + 0.5f * static_cast<float>(FMath::Sin(Now * PerSecond * UE_DOUBLE_TWO_PI)); }
}
}
