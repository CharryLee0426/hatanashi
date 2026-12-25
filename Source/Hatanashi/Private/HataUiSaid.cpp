// What is said while the game goes on: over a door, before a fight, between two phases of a boss. One line at a time, low in the picture,
// above the prompt (0.79 of the height) and the lessons (0.88). Nobody has to press a key, so it is short and stays as long as it takes to read.
// Words that belong to a man who sits there stand over his head, without his name; when he goes out of the picture they come down to the others.
#include "HataUi.h"
#include "HataUiHud.h"
#include "GameFramework/PlayerController.h"

namespace HataUi
{
namespace
{
	constexpr float OverHisHead = 62.0f;                           // centimetres above the middle of his body: he sits, or kneels

	// The brush runs dry before the last letters, and there a bright sky would show through: ink under each row, as under the name of a room.
	void Grounds(FHataPaint& Paint, const TArray<FString>& Rows, float X, float Top, float Pitch, float Size, EHataAlign Align)
	{
		for (int32 I = 0; I < Rows.Num(); ++I) { Paint.Soak(X, Top + Pitch * (I + 0.5f), Paint.Width(Rows[I], Size, EHataFont::Body), Size, 0.92f, Align); }
	}
}

void FHataUi::ShowSaid(const FString& Speaker, const FString& Text, float Seconds, const AActor* Over)
{
	if (bTouring && !bTourCall)
	{
		return;
	}
	if (!Text.IsEmpty())
	{
		Saying = Text;                           // an empty one lets the last fade out as it was
		SaidBy = Speaker;
		SaidOver = Over;
		FVector2f At;
		SaidLift = -1.0f;
		SaidLiftWanted = 0.0f;
		SaidLow = SaidAbove(Canvas.X, Canvas.Y, At) ? 0.0f : 1.0f;
		History.Add({Speaker, Text});
	}
	SaidFor = Text.IsEmpty() ? 0.0f : Seconds;
	SaidAge = 0.0f;
}

bool FHataUi::SaidAbove(float Wide, float High, FVector2f& Out) const
{
	const APlayerController* Owning = SaidOver.IsValid() ? Player() : nullptr;
	FVector2D Pixels;
	if (!Owning || !Owning->ProjectWorldLocationToScreen(SaidOver->GetActorLocation() + FVector(0.0, 0.0, OverHisHead), Pixels, false))
	{
		return false;
	}
	Out = FVector2f(Pixels) / PaintScale;
	return Out.X > 60.0f && Out.X < Wide - 60.0f && Out.Y > High * 0.16f && Out.Y < High * 0.80f;
}

void FHataUi::TickSaid(float Seconds)
{
	if (Current || Owner.bBlocking)
	{
		SaidStrength = FMath::FInterpConstantTo(SaidStrength, 0.0f, Seconds, 8.0f);
		return;                                  // it waits behind the screen, as the fight does
	}
	SaidAge += Seconds;
	SaidStrength = FMath::FInterpConstantTo(SaidStrength, SaidAge < SaidFor ? 1.0f : 0.0f, Seconds, 6.0f);
	SaidLift = SaidLift < 0.0f ? SaidLift : FMath::FInterpTo(SaidLift, SaidLiftWanted, Seconds, 5.0f);
	SaidRise = FMath::FInterpTo(SaidRise, PromptStrength > 0.01f ? Hud->PromptRise() : 0.0f, Seconds, 10.0f);
	FVector2f At;
	SaidLow = FMath::FInterpConstantTo(SaidLow, SaidAbove(Canvas.X, Canvas.Y, At) ? 0.0f : 1.0f, Seconds, 4.0f);
}

void FHataUi::PaintSaid(FHataPaint& Paint)
{
	SaidThread = SaidBox = FBox2f(FVector2f(-9000.0f, -9000.0f), FVector2f(-9000.0f, -9000.0f));      // nowhere
	if (SaidStrength <= 0.01f || Saying.IsEmpty())
	{
		return;
	}
	const float Was = Paint.Alpha, Size = 27.0f * Paint.TextScale, Pitch = Size * 1.5f;
	FVector2f Above;
	if (SaidLow < 0.5f && SaidAbove(Paint.W, Paint.H, Above))
	{
		// Few words, so narrow rows: they must not reach over the man beside him.
		const TArray<FString>& Rows = Paint.Wrap(Saying, Size, EHataFont::Body, FMath::Min(Paint.W * 0.30f, 420.0f * Paint.TextScale));
		float Wide = 0.0f;
		for (const FString& Row : Rows) { Wide = FMath::Max(Wide, Paint.Width(Row, Size, EHataFont::Body)); }
		const float High = Pitch * Rows.Num(), Middle = FMath::Clamp(Above.X, Wide * 0.5f + 60.0f, FMath::Max(Wide * 0.5f + 60.0f, Paint.W - Wide * 0.5f - 60.0f));
		// Only ever higher while it is one line: words that go up and down with every blow cannot be read.
		SaidLiftWanted = FMath::Max(SaidLiftWanted, Hud->Lift(Paint, FBox2f(FVector2f(Middle - Wide * 0.5f, Above.Y - 20.0f - High), FVector2f(Middle + Wide * 0.5f, Above.Y - 20.0f))));
		SaidLift = SaidLift < 0.0f ? SaidLiftWanted : SaidLift;
		const float Bottom = FMath::Max(Above.Y - 20.0f - SaidLift, 150.0f + High) - 6.0f * HataEase::Out(SaidAge / 0.5f);
		SaidBox = FBox2f(FVector2f(Middle - Wide * 0.5f - 24.0f, Bottom - High), FVector2f(Middle + Wide * 0.5f + 24.0f, Bottom));
		Paint.Alpha = SaidStrength * (1.0f - SaidLow * 2.0f);
		Grounds(Paint, Rows, Middle, Bottom - High, Pitch, Size, EHataAlign::Centre);
		Paint.Image(TEXT("Stroke"), Middle - Wide * 0.5f - 46.0f, Bottom - High - Size * 0.38f, Wide * 1.16f + 100.0f, High + Size * 0.76f, HataColour::Thin(HataColour::Ink, 0.76f));
		// A line leads down to him. It never crosses the mark of a blow or the bar of somebody before him: there it thins out and ends.
		const float From = Bottom + 6.0f, To = Hud->Free(Above.X, From, Above.Y);
		if (To - From > 14.0f)
		{
			const FLinearColor Dark = HataColour::Hex(0x0C0A09, 0.55f), Pale = HataColour::Thin(HataColour::Paper, 0.85f);
			const bool bCut = To < Above.Y - 1.0f;
			Paint.Fade(Above.X - 2.5f, From, 5.0f, To - From, Dark, bCut ? HataColour::Thin(Dark, 0.0f) : Dark, true);
			Paint.Fade(Above.X - 1.0f, From, 2.0f, To - From, Pale, bCut ? HataColour::Thin(Pale, 0.0f) : Pale, true);
			SaidThread = FBox2f(FVector2f(Above.X - 2.5f, From), FVector2f(Above.X + 2.5f, To));
		}
		for (int32 I = 0; I < Rows.Num(); ++I)
		{
			Paint.Text(Rows[I], Middle, Bottom - High + Pitch * (I + 0.5f), Size, EHataFont::Body, HataColour::Paper, EHataAlign::Centre, 0.6f);
		}
		Paint.Alpha = Was;
		return;
	}
	const float NameSize = Size * 0.78f, Gap = Size * 0.7f, Widest = FMath::Min(Paint.W - 260.0f, 1080.0f);
	const TArray<FString>& Rows = Paint.Wrap(Saying, Size, EHataFont::Body, Widest);
	float Wide = 0.0f;
	for (const FString& Row : Rows) { Wide = FMath::Max(Wide, Paint.Width(Row, Size, EHataFont::Body)); }
	const float Name = SaidBy.IsEmpty() ? 0.0f : Paint.Width(SaidBy, NameSize, EHataFont::Bold) + Gap;
	const float High = Pitch * Rows.Num(), Left = (Paint.W - Wide - Name) * 0.5f, Bottom = Paint.H * 0.75f - SaidRise * Paint.TextScale;
	Paint.Alpha = SaidStrength * FMath::Clamp(SaidLow * 2.0f - 1.0f, 0.0f, 1.0f);
	if (!SaidBy.IsEmpty()) { Paint.Soak(Left, Bottom - High + Pitch * 0.5f, Name - Gap, NameSize, 0.92f, EHataAlign::Left); }
	Grounds(Paint, Rows, Left + Name, Bottom - High, Pitch, Size, EHataAlign::Left);
	Paint.Image(TEXT("Stroke"), Left - 60.0f, Bottom - High - Size * 0.45f, (Wide + Name) * 1.18f + 170.0f, High + Size * 0.9f, HataColour::Thin(HataColour::Ink, 0.72f));
	Paint.Keep(Left - 40.0f, Bottom - High - Size * 0.45f, Wide + Name + 80.0f, High + Size * 0.9f);
	Paint.Text(SaidBy, Left, Bottom - High + Pitch * 0.5f, NameSize, EHataFont::Bold, HataColour::Gold, EHataAlign::Left, 0.6f);
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		Paint.Text(Rows[i], Left + Name, Bottom - High + Pitch * (i + 0.5f), Size, EHataFont::Body, HataColour::Paper, EHataAlign::Left, 0.6f);
	}
	Paint.Alpha = Was;
}
}
