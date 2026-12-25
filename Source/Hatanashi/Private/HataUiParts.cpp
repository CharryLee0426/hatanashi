#include "HataUi.h"

namespace HataUi
{
using namespace HataColour;

float HataUiParts::Hints(FHataPaint& Paint, const FHataUi& Ui, TConstArrayView<FHint> List, float X, float MiddleY, float Size, EHataAlign Align, bool bDark, float Strength)
{
	const float KeySize = Size * 1.32f, Gap = Size * 0.42f, Between = Size * 1.5f;
	// He walks with four keys, and one of them alone would be a wrong answer: written out, as on the page of the keys.
	const TCHAR* const Four = TEXT("W A S D");
	const auto Walks = [&Ui](const FHint& Hint) { return Hint.Act == EHataUiAct::Move && Ui.Device() == EHataDevice::Keyboard; };
	float Wide = 0.0f;
	for (const FHint& Hint : List)
	{
		Wide += (Walks(Hint) ? Paint.Width(Four, Size, EHataFont::Bold) : HataUiInput::KeyWidth(Paint, Ui.KeyFor(Hint.Act), Ui.Device(), KeySize)) + Gap + Paint.Width(Hint.Text, Size, EHataFont::Bold) + Between;
	}
	Wide = FMath::Max(0.0f, Wide - Between);
	float At = X - (Align == EHataAlign::Right ? Wide : Align == EHataAlign::Centre ? Wide * 0.5f : 0.0f);
	FLinearColor Colour = bDark ? Ink : Paper;
	Colour.A *= Strength;
	for (const FHint& Hint : List)
	{
		At += (Walks(Hint) ? Paint.Text(Four, At, MiddleY, Size, EHataFont::Bold, Colour, EHataAlign::Left, bDark ? 0.0f : 0.6f) : HataUiInput::DrawKey(Paint, Ui.KeyFor(Hint.Act), Ui.Device(), At, MiddleY, KeySize, bDark, Strength)) + Gap;
		At += Paint.Text(Hint.Text, At, MiddleY, Size, EHataFont::Bold, Colour, EHataAlign::Left, bDark ? 0.0f : 0.6f) + Between;
	}
	return Wide;
}

float HataUiParts::KeyLine(FHataPaint& Paint, const FHataUi& Ui, const FString& Before, EHataUiAct Act, const FString& After, float MiddleY, float Size, const FLinearColor& Colour, float Least)
{
	const bool bKey = Act != EHataUiAct::Count;
	const FKey Key = bKey ? Ui.KeyFor(Act) : FKey();
	float Wide = 0.0f, KeyWide = 0.0f;
	for (int32 Pass = 0; Pass < 2; ++Pass)                       // a second time when the first is too wide for the screen
	{
		KeyWide = bKey ? HataUiInput::KeyWidth(Paint, Key, Ui.Device(), Size * 1.35f) + Size * 0.8f : 0.0f;
		Wide = Paint.Width(Before, Size, EHataFont::Bold) + KeyWide + Paint.Width(After, Size, EHataFont::Bold);
		if (Wide <= Paint.W - 160.0f) { break; }
		Size *= (Paint.W - 160.0f) / Wide;
	}
	float X = FMath::Max((Paint.W - Wide) * 0.5f, FMath::Min(Least, Paint.W * 0.84f - Wide));      // and does not reach the keys on the right for that
	const float High = Size * 2.3f;
	Paint.Image(TEXT("Stroke"), X - 64.0f, MiddleY - High * 0.5f, Wide + 150.0f, High, Thin(Ink, 0.80f));
	Paint.Soak(X, MiddleY, Wide, Size, 0.45f);                 // the stroke runs dry towards its end
	Paint.Soak(X + Wide * 0.5f, MiddleY, Wide * 0.5f, Size, 0.62f);
	Paint.Keep(X - 40.0f, MiddleY - High * 0.5f, Wide + 80.0f, High);
	X += Paint.Text(Before, X, MiddleY, Size, EHataFont::Bold, Colour, EHataAlign::Left, 0.6f);
	if (bKey)
	{
		X += Size * 0.4f;
		X += HataUiInput::DrawKey(Paint, Key, Ui.Device(), X, MiddleY, Size * 1.35f, false) + Size * 0.4f;
		Paint.Text(After, X, MiddleY, Size, EHataFont::Bold, Colour, EHataAlign::Left, 0.6f);
	}
	return Wide;
}

void HataUiParts::Dim(FHataPaint& Paint, float Strength)
{
	Paint.Fill(-2.0f, -2.0f, Paint.W + 4.0f, Paint.H + 4.0f, Hex(0x0B0908, 0.62f * Strength));
	Paint.Image(TEXT("Vignette"), 0.0f, 0.0f, Paint.W, Paint.H, Hex(0x0B0908, 0.75f * Strength));
}

void HataUiParts::Panel(FHataPaint& Paint, float X, float Y, float Width, float Height)
{
	Paint.Round(X - 12.0f, Y - 6.0f, Width + 24.0f, Height + 24.0f, 14.0f, Hex(0x000000, 0.34f));
	Paint.Round(X - 3.0f, Y - 3.0f, Width + 6.0f, Height + 6.0f, 5.0f, Hex(0x2B1C16));
	Paint.Tiled(TEXT("Lacquer"), X, Y, Width, Height, 1024.0f, FLinearColor::White);
	Paint.Round(X + 9.0f, Y + 9.0f, Width - 18.0f, Height - 18.0f, 2.0f, FLinearColor::Transparent, Hex(0xB08A52, 0.42f), 1.4f);
}

FName HataUiParts::SchoolPicture(const FString& School)
{
	return School == TEXT("镰影") ? TEXT("SchoolSickle") : School == TEXT("竹枪") ? TEXT("SchoolSpear") : School == TEXT("怨火") ? TEXT("SchoolFire") : School == TEXT("地藏") ? TEXT("SchoolJizo") : School == TEXT("月刃") ? TEXT("SchoolMoon") : School == TEXT("旗印") ? TEXT("SchoolBanner") : School == TEXT("军配") ? TEXT("SchoolOrders") : TEXT("Drop");
}

FLinearColor HataUiParts::RarityColour(int32 Rarity, bool bOnPaper)
{
	switch (Rarity)
	{
	case 0: return bOnPaper ? Hex(0x3B332D) : Hex(0xD8CDB6);
	case 1: return bOnPaper ? Hex(0x274C6E) : Hex(0x8FB6D6);
	case 2: return bOnPaper ? Hex(0xA32B1D) : Hex(0xEE7A62);
	default: return bOnPaper ? Hex(0x85600F) : Hex(0xE6BE62);
	}
}

const TCHAR* HataUiParts::RarityName(int32 Rarity)
{
	static const TCHAR* const Names[] = {TEXT("寻常"), TEXT("少见"), TEXT("稀有"), TEXT("难得一遇")};
	return Names[FMath::Clamp(Rarity, 0, 3)];
}

FName HataUiParts::RoomPicture(hata::RoomKind Kind)
{
	static const TCHAR* const Names[] = {TEXT("RoomCombat"), TEXT("RoomElite"), TEXT("RoomRest"), TEXT("RoomShop"), TEXT("RoomStory"), TEXT("RoomHidden"), TEXT("RoomBoss")};
	return Names[FMath::Clamp(static_cast<int32>(Kind), 0, 6)];
}

const TCHAR* HataUiParts::RoomWord(hata::RoomKind Kind)
{
	static const TCHAR* const Names[] = {TEXT("战斗"), TEXT("强敌"), TEXT("歇脚"), TEXT("行商"), TEXT("旧事"), TEXT("暗路"), TEXT("首领")};
	return Names[FMath::Clamp(static_cast<int32>(Kind), 0, 6)];
}

HataUiParts::EShot HataUiParts::ShotOf(const hata::MoveDef& Move)
{
	return Move.telegraph != hata::Telegraph::Projectile ? EShot::Arrow : Move.blockOnly ? EShot::Ball : Move.slow > 0 ? EShot::Rope : EShot::Arrow;
}

FName HataUiParts::ThingPicture(int32 Order)
{
	static const TCHAR* const Things[] = {TEXT("ThingBowl"), TEXT("SchoolSickle"), TEXT("ThingSandal"), TEXT("ThingComb"), TEXT("Coin"), TEXT("ThingFlute")};
	return Order >= 0 && Order < static_cast<int32>(UE_ARRAY_COUNT(Things)) ? FName(Things[Order]) : FName(TEXT("Drop"));
}

FName HataUiParts::WarnPicture(hata::Telegraph Kind, EShot Shot)
{
	switch (Kind)
	{
	case hata::Telegraph::Heavy: return TEXT("WarnHeavy");
	case hata::Telegraph::Unparryable: return TEXT("WarnUnparryable");
	case hata::Telegraph::Undodgeable: return TEXT("WarnUndodgeable");
	case hata::Telegraph::Charge: return TEXT("WarnCharge");
	case hata::Telegraph::Projectile: return Shot == EShot::Ball ? TEXT("WarnGun") : Shot == EShot::Rope ? TEXT("WarnRope") : TEXT("WarnProjectile");
	default: return TEXT("WarnNormal");
	}
}

const TCHAR* HataUiParts::WarnWord(hata::Telegraph Kind, EShot Shot)
{
	// Unparryable attacks go through a plain guard as well, and undodgeable ones ignore the dodge but not the guard.
	switch (Kind)
	{
	case hata::Telegraph::Heavy: return TEXT("重击");
	case hata::Telegraph::Unparryable: return TEXT("不可挡");
	case hata::Telegraph::Undodgeable: return TEXT("不可闪");
	case hata::Telegraph::Charge: return TEXT("冲锋");
	case hata::Telegraph::Projectile: return Shot == EShot::Ball ? TEXT("铁炮") : Shot == EShot::Rope ? TEXT("绳") : TEXT("箭");
	default: return TEXT("");
	}
}

FLinearColor HataUiParts::WarnColour(hata::Telegraph Kind)
{
	switch (Kind)
	{
	case hata::Telegraph::Heavy: return Hex(0xF08A32);
	case hata::Telegraph::Unparryable: return Hex(0xF04A3A);
	case hata::Telegraph::Undodgeable: return Hex(0xB98BF2);
	case hata::Telegraph::Charge: return Hex(0xF6D23C);
	case hata::Telegraph::Projectile: return Hex(0x74CFE6);
	default: return Hex(0xF1E7D0);
	}
}

const TCHAR* HataUiParts::Numeral(int32 Number, bool bInOrder)
{
	static const TCHAR* const Words[] = {TEXT("零"), TEXT("一"), TEXT("两"), TEXT("三"), TEXT("四"), TEXT("五"), TEXT("六"), TEXT("七"), TEXT("八"), TEXT("九"), TEXT("十")};
	return Number == 2 && bInOrder ? TEXT("二") : Words[FMath::Clamp(Number, 0, 10)];
}

// The boxes that its middle must not enter are those of the others, each grown by what the thing takes up. The nearest free place lies straight above,
// straight beside, or in a corner that two of them make: all of these are tried.
TOptional<FVector2f> HataUiParts::FreePlace(const FVector2f& At, const FBox2f& Itself, TConstArrayView<FBox2f> Boxes, const FBox2f& Room)
{
	constexpr float Aside = 1.0f, Along = 0.6f, Touching = 0.01f;
	TArray<FBox2f, TInlineAllocator<24>> Shut;
	for (const FBox2f& Box : Boxes) { Shut.Add(FBox2f(Box.Min - Itself.Max, Box.Max - Itself.Min)); }
	const auto IsFree = [&Shut](const FVector2f& Place)
	{
		return !Shut.ContainsByPredicate([&Place](const FBox2f& Box) { return Place.X > Box.Min.X + Touching && Place.X < Box.Max.X - Touching && Place.Y > Box.Min.Y + Touching && Place.Y < Box.Max.Y - Touching; });
	};
	if (IsFree(At)) { return At; }
	TArray<float, TInlineAllocator<48>> Across = {FMath::Clamp(At.X, Room.Min.X, FMath::Max(Room.Min.X, Room.Max.X))}, Up = {FMath::Clamp(At.Y, Room.Min.Y, FMath::Max(Room.Min.Y, Room.Max.Y))};
	for (const FBox2f& Box : Shut)
	{
		for (const float X : {Box.Min.X, Box.Max.X}) { if (X >= Room.Min.X && X <= Room.Max.X) { Across.Add(X); } }
		for (const float Y : {Box.Min.Y, Box.Max.Y}) { if (Y >= Room.Min.Y && Y <= Room.Max.Y) { Up.Add(Y); } }
	}
	TOptional<FVector2f> Best;
	float Least = UE_BIG_NUMBER;
	for (const float X : Across)
	{
		for (const float Y : Up)
		{
			const float Way = Aside * FMath::Abs(X - At.X) + Along * FMath::Abs(Y - At.Y);
			if (Way < Least && IsFree(FVector2f(X, Y)))
			{
				Best = FVector2f(X, Y);
				Least = Way;
			}
		}
	}
	return Best;
}

FString HataUiParts::CountWord(int32 Number)
{
	static const TCHAR* const Digits[] = {TEXT(""), TEXT("一"), TEXT("二"), TEXT("三"), TEXT("四"), TEXT("五"), TEXT("六"), TEXT("七"), TEXT("八"), TEXT("九")};
	const int32 Whole = FMath::Clamp(Number, 0, 999), Hundreds = Whole / 100, Tens = Whole / 10 % 10, Ones = Whole % 10;
	FString Words = Hundreds > 0 ? FString(Digits[Hundreds]) + TEXT("百") : FString();
	if (Tens > 0) { Words += (Tens > 1 || Hundreds > 0 ? FString(Digits[Tens]) : FString()) + TEXT("十"); }
	else if (Hundreds > 0 && Ones > 0) { Words += TEXT("零"); }
	return Words + Digits[Ones];
}

FString HataUiParts::Duration(int32 Ticks)
{
	const int32 Seconds = FMath::Max(0, Ticks) / hata::kTicksPerSecond;
	return Seconds < 60 ? FString::Printf(TEXT("%d 秒"), Seconds) : FString::Printf(TEXT("%d 分 %02d 秒"), Seconds / 60, Seconds % 60);
}

float HataUiParts::FitSize(FHataPaint& Paint, const FString& Words, float Size, EHataFont Face, float MaxWidth, float MaxHeight, float LineHeight)
{
	while (Size > 14.0f && Paint.Wrap(Words, Size, Face, MaxWidth).Num() * Size * LineHeight > MaxHeight)
	{
		Size -= 1.0f;
	}
	return Size;
}

void HataUiParts::MenuRow(FHataPaint& Paint, int32 Zone, const FString& Words, float X, float MiddleY, float Wide, float Size, bool bChosen, bool bOnPaper, float Strength)
{
	if (bChosen)
	{
		const float Stroke = FMath::Min(Wide, Paint.Width(Words, Size, EHataFont::Bold) + 120.0f);
		Paint.Image(TEXT("Stroke"), X - 34.0f, MiddleY - Size * 0.98f, Stroke, Size * 1.96f, Thin(Cinnabar, Strength));
	}
	Paint.Text(Words, X, MiddleY, Size, EHataFont::Bold, Thin(bChosen ? Paper : bOnPaper ? Ink : PaperDim, Strength), EHataAlign::Left, bChosen || bOnPaper ? 0.0f : 0.5f);
	Paint.Zone(Zone, X - 34.0f, MiddleY - Size, Wide, Size * 2.0f);
}

void FHataAsk::Open(const FString& InTitle, const FString& InText, const FString& InYes, const FString& InNo)
{
	Title = InTitle;
	Text = InText;
	Yes = InYes;
	No = InNo;
	bOpen = true;
	bYes = false;
	Age = 0.0f;
}

void FHataAsk::Paint(FHataPaint& Paint, const FHataUi& Ui)
{
	if (!bOpen)
	{
		return;
	}
	const float T = Paint.TextScale, Wide = 760.0f, TextWide = Wide - 150.0f;
	const float TextHigh = Paint.Wrap(Text, 25.0f * T, EHataFont::Bold, TextWide).Num() * 25.0f * T * 1.55f;
	const float High = 262.0f + TextHigh, X = (Paint.W - Wide) * 0.5f, Y = (Paint.H - High) * 0.5f;
	HataUiParts::Dim(Paint, 0.9f);
	Paint.Image(TEXT("Letter"), X, Y, Wide, High, FLinearColor::White);
	Paint.Text(Title, X + 75.0f, Y + 74.0f, 46.0f, EHataFont::Brush, Ink);
	Paint.Block(Text, X + 75.0f, Y + 118.0f, TextWide, 25.0f * T, EHataFont::Bold, InkSoft);
	const float RowY = Y + High - 80.0f;
	HataUiParts::MenuRow(Paint, FirstZone, No, X + 100.0f, RowY, 270.0f, 29.0f, !bYes, true);
	HataUiParts::MenuRow(Paint, FirstZone + 1, Yes, X + 410.0f, RowY, 300.0f, 29.0f, bYes, true);
	const HataUiParts::FHint List[] = {{EHataUiAct::Confirm, TEXT("就这样")}, {EHataUiAct::Cancel, TEXT("返回")}};
	HataUiParts::Hints(Paint, Ui, List, Paint.W * 0.5f, FMath::Min(Y + High + 38.0f, Paint.H - 30.0f), 21.0f, EHataAlign::Centre, false);
}

int32 FHataAsk::Press(EHataKey Key)
{
	switch (Key)
	{
	case EHataKey::Left: case EHataKey::Up: bYes = false; return 0;
	case EHataKey::Right: case EHataKey::Down: bYes = true; return 0;
	case EHataKey::Cancel: bOpen = false; return -1;
	case EHataKey::Confirm: bOpen = false; return bYes ? 1 : -1;
	default: return 0;
	}
}

int32 FHataAsk::Click(int32 Zone)
{
	if (Zone != FirstZone && Zone != FirstZone + 1)
	{
		return 0;
	}
	bOpen = false;
	return Zone == FirstZone ? -1 : 1;
}

void FHataAsk::Hover(int32 Zone)
{
	if (Zone == FirstZone || Zone == FirstZone + 1)
	{
		bYes = Zone != FirstZone;
	}
}
}
