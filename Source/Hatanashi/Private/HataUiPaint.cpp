#include "HataUiPaint.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontCache.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace HataUi
{
namespace
{
	const TCHAR* const AssetNames[] = {
		TEXT("FF_HataSerifMedium"), TEXT("FF_HataSerifBold"), TEXT("FF_HataBrush"),
		TEXT("T_UiPaper"), TEXT("T_UiLacquer"), TEXT("T_UiTag"), TEXT("T_UiCard"), TEXT("T_UiLetter"),
		TEXT("T_UiStroke"), TEXT("T_UiLine"), TEXT("T_UiBar"), TEXT("T_UiWash"), TEXT("T_UiBand"), TEXT("T_UiRing"), TEXT("T_UiVignette"),
		TEXT("T_UiDesk"), TEXT("T_UiThumb"), TEXT("T_UiCloth"), TEXT("T_UiCrease"), TEXT("T_UiFold"), TEXT("T_UiLamp"), TEXT("T_UiGlow"), TEXT("T_UiBrush"), TEXT("T_UiHand"),
		TEXT("T_UiTitle"), TEXT("T_UiFerry"), TEXT("T_UiLogo"), TEXT("T_UiSealTitle"), TEXT("T_UiSealProvince"), TEXT("T_UiSealFerry"),
		TEXT("T_UiWarnNormal"), TEXT("T_UiWarnHeavy"), TEXT("T_UiWarnUnparryable"), TEXT("T_UiWarnUndodgeable"), TEXT("T_UiWarnCharge"), TEXT("T_UiWarnProjectile"), TEXT("T_UiWarnGun"), TEXT("T_UiHouse"), TEXT("T_UiHouseOpen"), TEXT("T_UiTorch"),
		TEXT("T_UiWarnRope"), TEXT("T_UiSignHeld"), TEXT("T_UiSignScrape"), TEXT("T_UiSignFork"), TEXT("T_UiBell"), TEXT("T_UiRunner"),
		TEXT("T_UiThingBowl"), TEXT("T_UiThingSandal"), TEXT("T_UiThingComb"), TEXT("T_UiThingFlute"),
		TEXT("T_UiSchoolSickle"), TEXT("T_UiSchoolSpear"), TEXT("T_UiSchoolFire"), TEXT("T_UiSchoolJizo"), TEXT("T_UiSchoolMoon"), TEXT("T_UiSchoolBanner"), TEXT("T_UiSchoolOrders"),
		TEXT("T_UiOrderVolley"), TEXT("T_UiOrderCharge"), TEXT("T_UiOrderShield"),
		TEXT("T_UiBannerRolled"), TEXT("T_UiBannerLeft"), TEXT("T_UiBannerDown"), TEXT("T_UiFieldFlag"), TEXT("T_UiHat"), TEXT("T_UiCord"), TEXT("T_UiBoat"), TEXT("T_UiMan"), TEXT("T_UiDrum"), TEXT("T_UiSignSweep"),
		TEXT("T_UiRoomCombat"), TEXT("T_UiRoomElite"), TEXT("T_UiRoomRest"), TEXT("T_UiRoomShop"), TEXT("T_UiRoomStory"), TEXT("T_UiRoomHidden"), TEXT("T_UiRoomBoss"),
		TEXT("T_UiCoin"), TEXT("T_UiLock"), TEXT("T_UiEdge"), TEXT("T_UiMark"), TEXT("T_UiDrop"), TEXT("T_UiSeal"),
		TEXT("T_UiMouseLeft"), TEXT("T_UiMouseRight"), TEXT("T_UiMouseMiddle"), TEXT("T_UiMouseMove"), TEXT("T_UiPadUp"), TEXT("T_UiPadDown"), TEXT("T_UiPadLeft"), TEXT("T_UiPadRight"), TEXT("T_UiPadStick"),
		TEXT("T_UiPadShapeCross"), TEXT("T_UiPadShapeCircle"), TEXT("T_UiPadShapeSquare"), TEXT("T_UiPadShapeTriangle"),
	};
	const TCHAR* const NoLineStart = TEXT("，。、；：？！…—～·％”’）》〉」』】〕,.;:?!)%");
	const TCHAR* const NoLineEnd = TEXT("“‘（《〈「『【〔(");

	TSharedRef<FSlateFontMeasure> Ruler() { return FSlateApplication::Get().GetRenderer()->GetFontMeasureService(); }
	bool Contains(const TCHAR* Set, TCHAR C) { return FCString::Strchr(Set, C) != nullptr; }
	bool Latin(TCHAR C) { return C < 0x2000 && !FChar::IsWhitespace(C); }
}

TConstArrayView<const TCHAR*> FHataArt::Names() { return AssetNames; }

FHataArt::FHataArt(const TMap<FName, TObjectPtr<UObject>>& Assets)
{
	for (const TCHAR* Name : AssetNames)
	{
		UObject* Asset = Assets.FindRef(Name);
		if (!Asset)
		{
			Missing.Add(Name);
		}
		else if (const UTexture2D* Texture = Cast<UTexture2D>(Asset))
		{
			FSlateBrush& Brush = Brushes.Add(FName(FString(Name).RightChop(4)));       // without "T_Ui"
			Brush.SetResourceObject(Asset);
			Brush.ImageSize = FVector2f(Texture->GetSizeX(), Texture->GetSizeY());
			Brush.DrawAs = ESlateBrushDrawType::Image;
		}
	}
	const TCHAR* const FaceNames[] = {TEXT("FF_HataSerifMedium"), TEXT("FF_HataSerifBold"), TEXT("FF_HataBrush")};
	for (int32 Face = 0; Face < 3; ++Face)
	{
		const UFontFace* Asset = Cast<UFontFace>(Assets.FindRef(FaceNames[Face]));
		if (!Asset)
		{
			continue;
		}
		Faces[Face] = MakeShared<FStandaloneCompositeFont>();
		FTypefaceEntry& Entry = Faces[Face]->DefaultTypeface.Fonts.AddDefaulted_GetRef();
		Entry.Name = TEXT("Default");
		Entry.Font = FFontData(Asset);
	}
}

FSlateFontInfo FHataArt::Font(EHataFont Face, float Size) const
{
	const float Points = Size * 0.75f;           // Slate counts 72 points to 96 units
	const TSharedPtr<FStandaloneCompositeFont>& Found = Faces[static_cast<int32>(Face)];
	return Found ? FSlateFontInfo(StaticCastSharedPtr<const FCompositeFont>(Found), Points) : FCoreStyle::GetDefaultFontStyle(Face == EHataFont::Body ? "Regular" : "Bold", Points);
}

bool FHataArt::HasGlyphs(EHataFont Face, const FString& Text) const
{
	const TSharedPtr<FStandaloneCompositeFont>& Found = Faces[static_cast<int32>(Face)];
	if (!Found)
	{
		return false;
	}
	const TSharedRef<FSlateFontCache> Cache = FSlateApplication::Get().GetRenderer()->GetFontCache();
	for (const TCHAR C : Text)
	{
		if (!Cache->CanLoadCodepoint(Found->DefaultTypeface.Fonts[0].Font, static_cast<UTF32CHAR>(C)))
		{
			return false;
		}
	}
	return true;
}

float FHataPaint::FitScale(const FVector2f& Pixels)
{
	// Small windows get slightly larger units, because Chinese below about 13 pixels turns into grey blocks. Every screen has
	// to fit into 1600 x 940 units.
	const float Fit = FMath::Min(Pixels.Y / 1080.0f, Pixels.X / 1760.0f);
	const float Readable = FMath::Min3(0.72f, Pixels.X / 1600.0f, Pixels.Y / 940.0f);
	return FMath::Max3(Fit, Readable, 0.1f);
}

FHataPaint::FHataPaint(FSlateWindowElementList& InOut, const FGeometry& InGeometry, int32 InLayer, const FHataArt& InArt, TArray<FHataZone>& InZones, TMap<FHataTextKey, TArray<FString>>& InWraps)
	: Layer(InLayer), Scale(FitScale(FVector2f(InGeometry.GetLocalSize()) * InGeometry.Scale)), Art(InArt), Out(InOut), Geometry(InGeometry), Zones(InZones), Wraps(InWraps)
{
	const FVector2f Pixels = FVector2f(Geometry.GetLocalSize()) * Geometry.Scale;
	W = Pixels.X / Scale;
	H = Pixels.Y / Scale;
}

FPaintGeometry FHataPaint::At(float X, float Y, float Width, float Height) const
{
	const float Local = Scale / Geometry.Scale;
	return Geometry.ToPaintGeometry(FVector2f(Width, Height), FSlateLayoutTransform(Local, FVector2f(X + Shift.X, Y + Shift.Y) * Local));
}

void FHataPaint::Image(FName Name, float X, float Y, float Width, float Height, const FLinearColor& Tint, float Radians)
{
	if (const FSlateBrush* Brush = Art.Find(Name))
	{
		Picture(*Brush, X, Y, Width, Height, Tint, Radians);
	}
}

void FHataPaint::Picture(const FSlateBrush& Brush, float X, float Y, float Width, float Height, const FLinearColor& Tint, float Radians)
{
	if (!Brush.GetResourceObject() || Alpha * Tint.A <= 0.002f)
	{
		return;
	}
	if (Radians == 0.0f)
	{
		FSlateDrawElement::MakeBox(Out, ++Layer, At(X, Y, Width, Height), &Brush, ESlateDrawEffect::NoPixelSnapping, Shade(Tint));
	}
	else
	{
		FSlateDrawElement::MakeRotatedBox(Out, ++Layer, At(X, Y, Width, Height), &Brush, ESlateDrawEffect::NoPixelSnapping, Radians, FVector2f(Width, Height) * 0.5f, FSlateDrawElement::RelativeToElement, Shade(Tint));
	}
}

void FHataPaint::Part(FName Name, float X, float Y, float Width, float Height, const FBox2f& Uv, const FLinearColor& Tint)
{
	const FSlateBrush* Brush = Art.Find(Name);
	if (Width <= 0.0f || Alpha * Tint.A <= 0.002f)
	{
		return;
	}
	if (!Brush)
	{
		Fill(X, Y, Width, Height, Tint);
		return;
	}
	FSlateBrush Cropped = *Brush;                // the element copies what it needs
	Cropped.SetUVRegion(Uv);
	FSlateDrawElement::MakeBox(Out, ++Layer, At(X, Y, Width, Height), &Cropped, ESlateDrawEffect::None, Shade(Tint));
}

void FHataPaint::Tiled(FName Name, float X, float Y, float Width, float Height, float TileSize, const FLinearColor& Tint)
{
	Part(Name, X, Y, Width, Height, FBox2f(FVector2f::ZeroVector, FVector2f(FMath::Min(1.0f, Width / TileSize), FMath::Min(1.0f, Height / TileSize))), Tint);
}

void FHataPaint::Cover(FName Name, float X, float Y, float Width, float Height, float TileSize, const FLinearColor& Tint)
{
	const FSlateBrush* Brush = Art.Find(Name);
	if (!Brush || Width <= 0.0f || Height <= 0.0f || Alpha * Tint.A <= 0.002f)
	{
		return;
	}
	FSlateBrush Endless = *Brush;
	Endless.Tiling = ESlateBrushTileType::Both;
	Endless.SetUVRegion(FBox2f(FVector2f::ZeroVector, Brush->ImageSize / TileSize));      // Slate multiplies it by the size of the box over that of the texture
	FSlateDrawElement::MakeBox(Out, ++Layer, At(X, Y, Width, Height), &Endless, ESlateDrawEffect::NoPixelSnapping, Shade(Tint));
}

void FHataPaint::Fade(float X, float Y, float Width, float Height, const FLinearColor& From, const FLinearColor& To, bool bDown)
{
	if (Alpha * FMath::Max(From.A, To.A) > 0.002f)
	{
		FSlateDrawElement::MakeGradient(Out, ++Layer, At(X, Y, Width, Height), {FSlateGradientStop(FVector2f::ZeroVector, Shade(From)), FSlateGradientStop(FVector2f(Width, Height), Shade(To))}, bDown ? Orient_Horizontal : Orient_Vertical);
	}
}

void FHataPaint::Fill(float X, float Y, float Width, float Height, const FLinearColor& Colour)
{
	static const FSlateColorBrush White(FLinearColor::White);
	if (Alpha * Colour.A > 0.002f && Width > 0.0f && Height > 0.0f)
	{
		FSlateDrawElement::MakeBox(Out, ++Layer, At(X, Y, Width, Height), &White, ESlateDrawEffect::None, Shade(Colour));
	}
}

void FHataPaint::Round(float X, float Y, float Width, float Height, float Radius, const FLinearColor& Colour, const FLinearColor& Outline, float Thickness)
{
	if (Width <= 0.0f || Height <= 0.0f || Alpha * FMath::Max(Colour.A, Outline.A) <= 0.002f)
	{
		return;
	}
	const FSlateRoundedBoxBrush Brush(FLinearColor::White, FMath::Min3(Radius, Width * 0.5f, Height * 0.5f), Shade(Outline), Thickness);
	FSlateDrawElement::MakeBox(Out, ++Layer, At(X, Y, Width, Height), &Brush, ESlateDrawEffect::NoPixelSnapping, Shade(Colour));
}

void FHataPaint::Arc(float X, float Y, float Radius, float FromTurn, float ToTurn, const FLinearColor& Colour, float Thickness)
{
	const int32 Steps = FMath::Max(2, FMath::CeilToInt32(FMath::Abs(ToTurn - FromTurn) * 56.0f));
	TArray<FVector2f> Points;
	Points.Reserve(Steps + 1);
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		const float Turn = FMath::Lerp(FromTurn, ToTurn, static_cast<float>(Step) / Steps) * UE_TWO_PI;
		Points.Add(FVector2f(X + FMath::Sin(Turn) * Radius, Y - FMath::Cos(Turn) * Radius));
	}
	Lines(Points, Colour, Thickness);
}

void FHataPaint::Lines(const TArray<FVector2f>& Points, const FLinearColor& Colour, float Thickness)
{
	if (Points.Num() > 1 && Alpha * Colour.A > 0.002f)
	{
		FSlateDrawElement::MakeLines(Out, ++Layer, At(0.0f, 0.0f, W, H), Points, ESlateDrawEffect::None, Shade(Colour), true, Thickness);
	}
}

float FHataPaint::Text(const FString& Words, float X, float MiddleY, float Size, EHataFont Face, const FLinearColor& Colour, EHataAlign Align, float Shadow)
{
	if (Words.IsEmpty())
	{
		return 0.0f;
	}
	if (Face == EHataFont::Brush && !Art.HasGlyphs(Face, Words))
	{
		Face = EHataFont::Bold;                  // a whole word in one hand looks better than one foreign character
	}
	FSlateFontInfo Font = Art.Font(Face, Size);
	const FVector2f Extent = FVector2f(Ruler()->Measure(Words, Font, Scale)) / Scale;
	const float Left = X - (Align == EHataAlign::Centre ? Extent.X * 0.5f : Align == EHataAlign::Right ? Extent.X : 0.0f);
	if (Heard && Alpha * Colour.A > 0.3f)
	{
		Heard->Add({Words, FBox2f(FVector2f(Left, MiddleY - Size * 0.5f), FVector2f(Left + Extent.X, MiddleY + Size * 0.5f)), Colour.GetLuminance() < 0.18f});
	}
	if (Alpha * Colour.A > 0.002f)
	{
		// The baseline is a negative distance from the bottom of the line box; characters reach from 0.12 below it to 0.88 above.
		const float Above = static_cast<float>(Ruler()->GetMaxCharacterHeight(Font, Scale) + Ruler()->GetBaseline(Font, Scale)) / Scale;
		const FPaintGeometry Place = At(Left, MiddleY + 0.38f * Size - Above, Extent.X, Extent.Y);
		if (Shadow > 0.0f)
		{
			FSlateFontInfo Halo = Font;
			Halo.OutlineSettings = FFontOutlineSettings(FMath::Max(1, FMath::RoundToInt32(Size * 0.09f)), FLinearColor(0.004f, 0.003f, 0.003f, Shadow * Alpha * Colour.A));
			FSlateDrawElement::MakeText(Out, ++Layer, Place, Words, Halo, ESlateDrawEffect::None, FLinearColor(0.004f, 0.003f, 0.003f, Shadow * Alpha * Colour.A));
		}
		FSlateDrawElement::MakeText(Out, ++Layer, Place, Words, Font, ESlateDrawEffect::None, Shade(Colour));
	}
	return Extent.X;
}

void FHataPaint::Soak(float X, float MiddleY, float Width, float Size, float Strength, EHataAlign Align)
{
	// The wash is dense from a tenth to five sixths of its width and from a sixth to five sixths of its height.
	const float Left = X - (Align == EHataAlign::Centre ? Width * 0.5f : Align == EHataAlign::Right ? Width : 0.0f), High = Size * 1.6f + 20.0f;
	Image(TEXT("Wash"), Left - 0.16f * Width - 0.7f * Size, MiddleY - High * 0.5f, Width * 1.4f + Size * 1.6f, High, HataColour::Thin(HataColour::Ink, Strength));
}

float FHataPaint::Width(const FString& Words, float Size, EHataFont Face) const
{
	return Words.IsEmpty() ? 0.0f : static_cast<float>(Ruler()->Measure(Words, Art.Font(Face == EHataFont::Brush && !Art.HasGlyphs(Face, Words) ? EHataFont::Bold : Face, Size), Scale).X) / Scale;
}

const TArray<FString>& FHataPaint::Wrap(const FString& Words, float Size, EHataFont Face, float MaxWidth)
{
	const FHataTextKey Key{Words, FMath::RoundToInt32(Size * 8.0f * Scale), FMath::RoundToInt32(MaxWidth), Face};
	if (const TArray<FString>* Known = Wraps.Find(Key))
	{
		return *Known;
	}
	if (Wraps.Num() > 600)
	{
		Wraps.Reset();
	}
	const auto Break = [&](float Limit)
	{
		TArray<FString> Result;
		FString Line;
		float Used = 0.0f;
		for (int32 I = 0; I < Words.Len();)
		{
			if (Words[I] == TEXT('\n'))
			{
				Result.Add(Line);
				Line.Reset();
				Used = 0.0f;
				++I;
				continue;
			}
			// One piece that must stay together: opening marks, then a character or a number, then all closing marks.
			int32 End = I;
			while (End < Words.Len() - 1 && Contains(NoLineEnd, Words[End])) { ++End; }
			if (Latin(Words[End]))
			{
				while (End < Words.Len() && Latin(Words[End])) { ++End; }
			}
			else
			{
				++End;
			}
			while (End < Words.Len() && Contains(NoLineStart, Words[End])) { ++End; }
			const FString Piece = Words.Mid(I, End - I);
			const float PieceWidth = Width(Piece, Size, Face);
			if (Used + PieceWidth > Limit && !Line.IsEmpty())
			{
				Line.TrimEndInline();
				Result.Add(Line);
				Line.Reset();
				Used = 0.0f;
				if (Piece == TEXT(" "))
				{
					I = End;
					continue;
				}
			}
			Line += Piece;
			Used += PieceWidth;
			I = End;
		}
		if (!Line.IsEmpty() || Result.IsEmpty())
		{
			Result.Add(Line);
		}
		return Result;
	};
	TArray<FString> Result = Break(MaxWidth);
	// One or two characters alone on the last line look like a mistake: a slightly narrower setting gives them company.
	const auto Lonely = [](const TArray<FString>& Rows)
	{
		int32 Letters = 0;
		for (const TCHAR C : Rows.Last()) { Letters += Contains(NoLineStart, C) ? 0 : 1; }
		return Rows.Num() > 1 && Letters < 3;
	};
	if (!Words.Contains(TEXT("\n")) && Lonely(Result))
	{
		for (float Limit = MaxWidth - Size; Limit > MaxWidth * 0.7f; Limit -= Size * 0.5f)
		{
			TArray<FString> Other = Break(Limit);
			if (Other.Num() > Result.Num()) { break; }
			if (!Lonely(Other)) { Result = MoveTemp(Other); break; }
		}
	}
	return Wraps.Add(Key, MoveTemp(Result));
}

float FHataPaint::Block(const FString& Words, float X, float Top, float MaxWidth, float Size, EHataFont Face, const FLinearColor& Colour, float LineHeight, EHataAlign Align, int32 Visible, float Shadow)
{
	const TArray<FString> Rows = Wrap(Words, Size, Face, MaxWidth);
	const float Pitch = Size * LineHeight;
	const float AnchorX = X + (Align == EHataAlign::Centre ? MaxWidth * 0.5f : Align == EHataAlign::Right ? MaxWidth : 0.0f);
	float Middle = Top + Pitch * 0.5f;
	for (const FString& Row : Rows)
	{
		if (Visible > 0)
		{
			Text(Visible >= Row.Len() ? Row : Row.Left(Visible), AnchorX, Middle, Size, Face, Colour, Align, Shadow);
		}
		Visible -= FMath::Min(Visible, Row.Len());
		Middle += Pitch;
	}
	return Rows.Num() * Pitch;
}

float FHataPaint::Column(const FString& Words, float MiddleX, float Top, float Size, EHataFont Face, const FLinearColor& Colour, float Pitch)
{
	if (Face == EHataFont::Brush && !Art.HasGlyphs(Face, Words))
	{
		Face = EHataFont::Bold;
	}
	for (int32 I = 0; I < Words.Len(); ++I)
	{
		Text(Words.Mid(I, 1), MiddleX, Top + (I + 0.5f) * Size * Pitch, Size, Face, Colour, EHataAlign::Centre);
	}
	return Words.Len() * Size * Pitch;
}

void FHataPaint::Zone(int32 Id, float X, float Y, float Width, float Height)
{
	if (bZones)
	{
		Zones.Add({Id, FBox2f(FVector2f(X, Y) + Shift, FVector2f(X + Width, Y + Height) + Shift)});
	}
}
}
