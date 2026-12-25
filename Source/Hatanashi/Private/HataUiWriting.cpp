// He writes it himself, stroke by stroke. hata::WritingHand (Writing.h) knows how far his hand has come; here it only gets what the player
// pushes, and FHataInk lays the ink. Nothing can go wrong, and leaving early changes nothing but the time.
//
// There is no interface on the page: the squares are folds in the paper, the place of the next stroke is where the brush waits, and the way it
// wants to go is light at the edge of the square, seen only by somebody who pushes elsewhere or does not know how to go on.
//
// Two grounds. Alone he writes on paper, on a low desk beside a lamp. When somebody holds his hand (WritingDef::hand) it is a white sash laid
// over a knee, at night (STORY.md, chapter 3): the way is not his to choose, the hand on his is heavy and shakes, and when the last stroke
// stands there it slips away.
#include "HataSession.h"
#include "HataUi.h"
#include "HataUiInk.h"
#include "HataUnits.h"
#include "Misc/App.h"
#include "Hata/Writing.h"

namespace HataUi
{
using namespace HataColour;
using namespace HataUiParts;

namespace
{
	constexpr float WritingSkipSeconds = 0.65f;                  // how long the key is held to leave the rest to itself
	constexpr float PageWide = 1.42f, PageMargin = 0.32f;        // of the sheet, in sides of a square; the margin is above the first and below the last
	constexpr float SashWide = 1.16f;

	float WritingReadingTime(const FString& Text) { return FMath::Clamp(0.8f + 0.12f * Text.Len(), 1.5f, 4.5f); }
	float WritingEase(float T) { return FMath::SmoothStep(0.0f, 1.0f, T); }

	class FWritingScreen final : public FHataScreen
	{
	public:
		FWritingScreen(const hata::StrokeBook& Book, const hata::WritingDef& What) : Writing(What), bHeld(!What.hand.empty())
		{
			for (const std::string& One : hata::CharactersOf(What.text))
			{
				const hata::StrokeChar* Drawn = Book.Character(One);
				Characters.Add(Drawn ? *Drawn : hata::StrokeChar());
			}
			Hand.Start(Book, What);
			Focus = static_cast<float>(Hand.Character());
			At = Was = {Hand.Character(), Hand.Stroke(), Hand.Drawn()};
			Laid = {0, 0, 0.0f};
		}

		virtual void Tick(float Seconds) override
		{
			Clock += Seconds;
			if (bCancel && (HeldFor += Seconds) >= WritingSkipSeconds) { Hand.Skip(); }
			HeldFor = bCancel ? HeldFor : FMath::Max(0.0f, HeldFor - Seconds * 3.0f);
			Drag *= FMath::Exp(-Seconds / 0.09f);
			// The hand counts in the ticks of the rules, whatever the picture does. A long frame is not caught up with: he would miss it.
			for (Owed = FMath::Min(Owed + Seconds, 0.1f); Owed >= hata::kFixedDt && !Hand.Done(); Owed -= hata::kFixedDt)
			{
				Was = At;
				for (const int Due : Hand.Step(Push())) { Waiting.Add(Due); }
				At = {Hand.Character(), Hand.Stroke(), Hand.Drawn()};
			}
			Speak(Seconds);
			if (Scale > 0.0f && Squares.IsEmpty() && FApp::CanEverRender()) { Prepare(); }
			MoveBrush(Seconds);
			const bool bRead = Hand.Skipped() || (Waiting.IsEmpty() && (Said.Text.IsEmpty() || SaidAge >= WritingReadingTime(Said.Text)));
			if (Hand.Done() && bRead && !bAnswered)
			{
				bAnswered = true;
				Ui->Answer(Hand.Skipped() ? 1 : 0);
			}
		}

		virtual void Press(EHataKey Key, bool bRepeat) override
		{
			if (Key == EHataKey::Cancel) { bCancel = bCancel || (!bRepeat && Settled()); }
			if (const int32 Way = WayOf(Key); Way != INDEX_NONE) { bWays[Way] = true; }
		}
		virtual void Release(EHataKey Key) override
		{
			if (Key == EHataKey::Cancel) { bCancel = false; }
			if (const int32 Way = WayOf(Key); Way != INDEX_NONE) { bWays[Way] = false; }
		}
		virtual bool Grabs() const override { return true; }
		virtual void Grip(bool bHolds) override
		{
			bGrip = bHolds;
			Drag = FVector2f::ZeroVector;
		}
		virtual void Moved(const FVector2f& Units) override { Drag += Units; }
		virtual int32 FirstChoice() const override { return 1; }
		virtual bool PushWanted(FVector2D& Out) const override
		{
			const hata::Vec2 Way = Hand.Wanted();
			Out = FVector2D(Way.x, Way.y);
			return !Hand.Done();
		}

		virtual float Progress() const override
		{
			float Stand = Hand.Written() ? 1.0f : static_cast<float>(Hand.Stroke()) + Hand.Drawn();
			for (int32 C = 0; C < Hand.Character(); ++C) { Stand += static_cast<float>(Characters[C].strokes.size()); }
			return Hand.Written() ? Stand + Hand.Stroke() : Stand;
		}

		virtual void Paint(FHataPaint& Paint) override
		{
			Scale = Paint.Scale;
			const int32 Count = FMath::Max(1, Characters.Num());
			const float T = Paint.TextScale, Free = Paint.H - 120.0f - 30.0f * T;      // below it there are words
			const float Near = FMath::Min(Free * (bHeld ? 0.80f : 0.68f), Paint.W * 0.40f), Far = FMath::Min(Near, (Free - 30.0f) / (Count + 0.5f));
			const float Away = WritingEase(Back), Side = FMath::Lerp(Near, Far, Away), Middle = FMath::Lerp(Focus + 0.5f, Count * 0.5f, Away);
			const FVector2f Corner(Paint.W * 0.5f - Side * 0.5f, Free * 0.5f + 8.0f - Middle * Side);
			const auto Place = [&](const FVector2f& InSides) { return Corner + InSides * Side; };

			if (bHeld) { Knee(Paint, Corner, Side); } else { Desk(Paint, Corner, Side, Count); }
			for (int32 C = 0; C < Squares.Num(); ++C)
			{
				const float X = Corner.X, Y = Corner.Y + C * Side;
				if (Y > Paint.H || Y + Side < 0.0f) { continue; }
				// What he will write lies in the paper like a mark that a wet finger has left. Nobody has drawn it for the hand that is led.
				const float Open = FMath::Clamp(1.0f - FMath::Abs(Focus - C), 0.0f, 1.0f) * (1.0f - Away);
				if (!bHeld) { Paint.Picture(Squares[C]->Trace(), X, Y, Side, Side, Hex(0x6B4A2C, 0.15f * Open)); }
				Paint.Picture(Squares[C]->Picture(), X, Y, Side, Side, FLinearColor::White);
			}
			Hands(Paint, Place, Side);
			Dark(Paint);
			Glimmer(Paint, Place, Side);
			Words(Paint, T);
		}

	private:
		struct FHere
		{
			int32 Character = 0, Stroke = 0;
			float Drawn = 0.0f;
			bool SameStroke(const FHere& O) const { return Character == O.Character && Stroke == O.Stroke; }
		};
		static int32 WayOf(EHataKey Key) { return Key == EHataKey::Left ? 0 : Key == EHataKey::Right ? 1 : Key == EHataKey::Up ? 2 : Key == EHataKey::Down ? 3 : INDEX_NONE; }

		// The stick as it lies, the mouse as it is drawn, or the four keys, two of them for a slanting way.
		hata::Vec2 Push() const
		{
			const FVector2f Stick = Ui ? Ui->Watcher().Stick() : FVector2f::ZeroVector;
			if (Stick.SizeSquared() > 0.12f) { return {Stick.X, Stick.Y}; }
			if (bGrip && Drag.SizeSquared() > 9.0f) { const FVector2f Way = Drag.GetSafeNormal(); return {Way.X, Way.Y}; }
			const hata::Vec2 Way{static_cast<float>(bWays[1]) - static_cast<float>(bWays[0]), static_cast<float>(bWays[3]) - static_cast<float>(bWays[2])};
			return hata::Length(Way) > 1.0f ? hata::Normalized(Way) : Way;
		}

		// One line after the other, each as long as it takes to read. Whoever writes quickly does not lose one.
		void Speak(float Seconds)
		{
			SaidAge += Seconds;
			if (Hand.Skipped()) { Waiting.Reset(); }
			if (Waiting.IsEmpty() || (!Said.Text.IsEmpty() && SaidAge < WritingReadingTime(Said.Text))) { return; }
			const hata::WritingDef::Said& Line = Writing.said[static_cast<size_t>(Waiting[0])];
			Waiting.RemoveAt(0);
			Said = {HataUnits::ToText(Line.speaker), HataUnits::ToText(Line.text)};
			SaidAge = 0.0f;
			Ui->History.Add(Said);
		}

		void Prepare()
		{
			// About as many texels as the square has pixels: more would flicker, fewer would be soft.
			const int32 Texels = FMath::Clamp(FMath::RoundToInt32(650.0f * Scale * 1.1f), 416, 928);
			int32 Number = 0;
			for (int32 C = 0; C < Characters.Num(); ++C)
			{
				Squares.Add(MakeUnique<FHataInk>(Characters[C], Texels, bHeld ? EHataGround::Cloth : EHataGround::Paper, C + 1));
				for (int32 S = 0; S < static_cast<int32>(Characters[C].strokes.size()) && Number < Writing.given; ++S, ++Number) { Squares[C]->Pull(S, 1.0f, -60.0f); }
			}
			Laid = {Hand.Character(), Hand.Stroke(), 0.0f};
		}

		// Slow where it is set down and where it stops, quick in between: how a pull goes, while the rules count it evenly.
		float Shown(const FHere& Here) const
		{
			for (const hata::WritingHand::Leg& Leg : Hand.Legs())
			{
				if (Leg.character == Here.Character && Leg.stroke == Here.Stroke && Here.Drawn <= Leg.to)
				{
					const float Long = FMath::Max(Leg.to - Leg.from, 1e-4f), Part = FMath::Clamp((Here.Drawn - Leg.from) / Long, 0.0f, 1.0f);
					return Leg.from + Long * (Part - 0.085f * FMath::Sin(Part * UE_TWO_PI));
				}
			}
			return Here.Drawn;
		}

		FVector2f Shake() const
		{
			// She has not much left; he only shakes at his first character, until somebody tells him not to.
			const float Much = bHeld ? 0.0042f + 0.0050f * At.Stroke / 10.0f : At.Character == 0 && At.Stroke < 10 ? 0.0021f : 0.0006f, t = static_cast<float>(Clock);
			return FVector2f(FMath::Sin(t * 33.0f) + 0.7f * FMath::Sin(t * 51.0f + 1.3f), FMath::Sin(t * 37.0f + 0.6f) + 0.7f * FMath::Sin(t * 58.0f)) * Much * 0.6f;
		}

		void MoveBrush(float Seconds)
		{
			const bool bOver = Hand.Written(), bAir = !bOver && Hand.Wanted().x == 0.0f && Hand.Wanted().y == 0.0f;
			FHere Here = At;
			if (Was.SameStroke(At) && !bOver) { Here.Drawn = FMath::Lerp(Was.Drawn, At.Drawn, FMath::Clamp(Owed / hata::kFixedDt, 0.0f, 1.0f)); }
			const bool bMoves = At.Drawn > Was.Drawn || !Was.SameStroke(At), bOnPaper = !bOver && !bAir && (Here.Drawn > 0.0f || bMoves);
			if (bOnPaper && !bDown) { Ui->Cue(TEXT("brush")); }
			bDown = bOnPaper;
			Rested = bOnPaper && !bMoves ? Rested + Seconds : 0.0f;
			Idle = bAir || bOver || bMoves ? 0.0f : Idle + Seconds;
			const float Hinted = bHeld || bOver ? 0.0f : Hand.Wrong() ? 1.0f : Idle > 2.5f ? 0.6f : 0.0f;
			Hint = FMath::FInterpConstantTo(Hint, Hinted, Seconds, Hinted > Hint ? 7.0f : 2.5f);
			if (const hata::Vec2 Way = Hand.Wanted(); Way.x != 0.0f || Way.y != 0.0f) { Wanted = FVector2f(Way.x, Way.y); }

			const float Clear = static_cast<float>(Clock);
			if (Squares.IsValidIndex(Here.Character))
			{
				// What has been finished since, and as much of this one as he has drawn.
				for (; Laid.Character < Here.Character || (Laid.Character == Here.Character && Laid.Stroke < Here.Stroke);)
				{
					if (Laid.Stroke < static_cast<int32>(Characters[Laid.Character].strokes.size())) { Squares[Laid.Character]->Pull(Laid.Stroke++, 1.0f, Clear, Shake()); }
					else { ++Laid.Character; Laid.Stroke = 0; }
				}
				const float Share = bOver ? 1.0f : Shown(Here);
				if (Share > 0.0f) { Squares[Here.Character]->Pull(Here.Stroke, Share, Clear, Shake(), 1.0f + 0.12f * FMath::Min(Rested / 1.6f, 1.0f) * (Rested > 0.15f)); }
				for (const TUniquePtr<FHataInk>& Square : Squares) { Square->Dry(Clear); }
				const FHataInk::FTip Tip = Squares[Here.Character]->TipAt(Here.Stroke, Share);
				const FVector2f Goal = Tip.At + FVector2f(0.0f, Here.Character) + (bOnPaper ? Shake() : FVector2f::ZeroVector) + (bOver ? FVector2f(0.30f, 0.34f) : FVector2f::ZeroVector);
				const float Speed = bOver ? 1.6f : 13.0f;
				Brush = bOnPaper && Height < 0.12f ? Goal : FVector2f(FMath::Vector2DInterpTo(FVector2D(Brush), FVector2D(Goal), Seconds, Speed));
				if (bNew) { Brush = Goal; bNew = false; }
				Pressed = FMath::FInterpTo(Pressed, bOnPaper ? Tip.Width : 0.03f, Seconds, 22.0f);
			}
			Height = FMath::FInterpTo(Height, bOver ? 1.8f : bOnPaper ? 0.0f : bAir ? 0.85f : 0.34f, Seconds, bOnPaper ? 26.0f : 11.0f);
			Left = FMath::FInterpConstantTo(Left, bOver ? 1.0f : 0.0f, Seconds, bHeld ? 0.75f : 1.6f);

			// The paper is drawn on to the next square; when everything stands there one sees it as a whole.
			if (!bOver && At.Character != Page) { Page = At.Character; Ui->Cue(TEXT("paper")); }
			Focus = FMath::FInterpTo(Focus, static_cast<float>(At.Character), Seconds, Hand.Skipped() ? 14.0f : 5.5f);
			Back = FMath::FInterpConstantTo(Back, bOver && Clock > 0.2 ? 1.0f : 0.0f, Seconds, Hand.Skipped() ? 2.6f : 1.1f);
		}

		// ---- What one sees ----------------------------------------------------------------------------------------------------------

		static void Shade(FHataPaint& Paint, float X, float Y, float Wide, float High, float Reach, float Strength)
		{
			for (int32 I = 0; I < 6; ++I)
			{
				const float Out = Reach * (1.0f - I / 6.0f);
				Paint.Round(X - Out, Y - Out, Wide + Out * 2.0f, High + Out * 2.0f, Out + 4.0f, FLinearColor(0.0f, 0.0f, 0.0f, Strength / 6.0f * (1.0f + I * 0.25f)));
			}
		}

		void Desk(FHataPaint& Paint, const FVector2f& Corner, float Side, int32 Count) const
		{
			const float Broad = FMath::Max3(Paint.W, Paint.H * 2.0f, 2160.0f) + 12.0f, Lift = (Focus * 0.05f + Back * 0.06f) * 60.0f;
			Paint.Fill(-4.0f, -4.0f, Paint.W + 8.0f, Paint.H + 8.0f, FLinearColor::Black);
			Paint.Image(TEXT("Desk"), (Paint.W - Broad) * 0.5f, (Paint.H - Broad * 0.5f) * 0.5f - Lift, Broad, Broad * 0.5f, FLinearColor(1.0f, 0.86f, 0.66f));
			const float X = Corner.X - (PageWide - 1.0f) * 0.5f * Side, Y = Corner.Y - PageMargin * Side, Wide = PageWide * Side, High = (Count + PageMargin * 2.0f) * Side;
			Shade(Paint, X + 12.0f, Y + 16.0f, Wide, High, 34.0f, 0.62f);
			Paint.Cover(TEXT("Paper"), X, Y, Wide, High, Side * 1.32f, FLinearColor(1.0f, 0.875f, 0.665f));
			// It was folded once along each side of the squares, and pressed flat again.
			const float Thick = FMath::Max(14.0f, Side * 0.044f);
			const auto Fold = [&](float X0, float Y0, float Long, bool bUpright, float Strength)
			{
				if (bUpright) { Paint.Image(TEXT("Crease"), X0 - Long * 0.5f, Y0 + Long * 0.5f - Thick * 0.5f, Long, Thick, FLinearColor(1.0f, 0.9f, 0.75f, Strength), UE_HALF_PI); }
				else { Paint.Image(TEXT("Crease"), X0, Y0 - Thick * 0.5f, Long, Thick, FLinearColor(1.0f, 0.9f, 0.75f, Strength)); }
			};
			for (int32 I = 0; I <= Count; ++I) { Fold(X, Corner.Y + I * Side, Wide, false, 0.50f); }
			Fold(Corner.X, Y, High, true, 0.42f);
			Fold(Corner.X + Side, Y, High, true, 0.46f);
		}

		void Knee(FHataPaint& Paint, const FVector2f& Corner, float Side) const
		{
			Paint.Fill(-4.0f, -4.0f, Paint.W + 8.0f, Paint.H + 8.0f, FLinearColor::Black);
			Paint.Cover(TEXT("Cloth"), -4.0f, -4.0f, Paint.W + 8.0f, Paint.H + 8.0f, Side * 1.9f, FLinearColor(0.040f, 0.044f, 0.064f));
			const float Wide = SashWide * Side, X = Corner.X - (SashWide - 1.0f) * 0.5f * Side, Y = -30.0f, High = Paint.H + 60.0f;
			Shade(Paint, X + 10.0f, Y, Wide, High, 40.0f, 0.70f);
			Paint.Cover(TEXT("Cloth"), X, Y, Wide, High, Side * 0.62f, FLinearColor(0.60f, 0.66f, 0.80f));
			// It lies over a knee: both sides fall away from the light, and it is hemmed by hand.
			const FLinearColor Deep = Hex(0x0C1020, 0.62f), None = Hex(0x0C1020, 0.0f);
			Paint.Fade(X, Y, Wide * 0.26f, High, Hex(0x0C1020, 0.34f), None, false);
			Paint.Fade(X + Wide * 0.60f, Y, Wide * 0.40f, High, None, Deep, false);
			for (const float Hem : {Side * 0.026f, Wide - Side * 0.030f}) { Paint.Fill(X + Hem, Y, FMath::Max(1.0f, Side * 0.0032f), High, Hex(0x141828, 0.34f)); }
			// She has worn it rolled up at her waist. No two folds are alike, and none goes all the way across.
			struct FFold { float Down, From, To, Strength, Lean; };
			for (const FFold& One : {FFold{0.03f, 0.02f, 0.60f, 0.62f, -0.060f}, FFold{0.28f, 0.42f, 0.98f, 0.40f, 0.035f}, FFold{0.72f, 0.05f, 0.44f, 0.36f, 0.090f}, FFold{0.86f, 0.24f, 0.97f, 0.66f, -0.030f}, FFold{1.13f, 0.10f, 0.72f, 0.45f, 0.050f}})
			{
				const float Long = (One.To - One.From) * Wide, Thick = Side * 0.13f;
				Paint.Image(TEXT("Fold"), X + One.From * Wide, Corner.Y + One.Down * Side - Thick * 0.5f, Long, Thick, FLinearColor(0.62f, 0.68f, 0.88f, One.Strength), One.Lean);
			}
		}

		// The tip of the brush, and what the light makes of the hand that holds it.
		template <class FPlace> void Hands(FHataPaint& Paint, const FPlace& Place, float Side) const
		{
			if (Squares.IsEmpty()) { return; }
			const float Outer = Paint.Alpha, Big = Side / 590.0f;
			const FVector2f Lean = Wanted * (Hint * 7.0f * Big * HataEase::Pulse(Paint.Now, 1.6f));
			const FVector2f Belly = Place(Brush) + Lean, Tip = Belly - FVector2f(1.0f, 1.0f) * (UE_INV_SQRT_2 * 0.62f * Pressed * Side);
			const float Lift = Height * 26.0f * Big, Shadow = 960.0f * Big * (1.0f + 0.10f * Height), From = 60.0f / 512.0f;
			const FLinearColor Night = bHeld ? Hex(0x05070F) : Hex(0x1A0F08);
			Paint.Alpha = Outer * (1.0f - (bHeld ? 0.0f : Left));
			Paint.Image(TEXT("Hand"), Tip.X - Shadow * From + Lift * 1.25f + 5.0f, Tip.Y - Shadow * From + Lift * 1.0f + 6.0f, Shadow, Shadow, Thin(Night, 0.60f / (1.0f + 0.5f * Height)));
			if (bHeld)
			{
				// Hers on his: wider, later, never still. At the end it does not lift, it slides off.
				const float Hers = Shadow * 1.34f, Fall = Left * Left, t = static_cast<float>(Clock);
				const FVector2f Off(34.0f * Big + 5.0f * FMath::Sin(t * 4.1f) + 5.0f * FMath::Sin(t * 27.0f) * 0.4f + 190.0f * Fall * Big, 30.0f * Big + 4.0f * FMath::Sin(t * 3.3f + 1.0f) + 640.0f * Fall * Big);
				Paint.Alpha = Outer * (1.0f - 0.55f * Left);
				Paint.Image(TEXT("Hand"), Tip.X - Hers * From + Off.X, Tip.Y - Hers * From + Off.Y, Hers, Hers, Thin(Night, 0.52f), 0.10f + 0.35f * Fall);
				Paint.Alpha = Outer * (1.0f - Left);
			}
			const float Long = 300.0f * Big * (0.94f + 0.05f * Height + 1.1f * FMath::Clamp(Pressed - 0.03f, 0.0f, 0.06f));
			Paint.Image(TEXT("Brush"), Tip.X - Long * 0.125f - Lift * 0.30f, Tip.Y - Long * 0.125f - Lift * 0.42f, Long, Long, bHeld ? FLinearColor(0.50f, 0.58f, 0.80f) : FLinearColor(1.0f, 0.90f, 0.72f));
			Paint.Alpha = Outer;
		}

		// All light comes from the upper left: the lamp, or the moon.
		void Dark(FHataPaint& Paint) const
		{
			const float t = static_cast<float>(Clock), Flicker = bHeld ? 0.0f : 0.5f * FMath::Sin(t * 1.7f) + 0.3f * FMath::Sin(t * 4.3f + 0.7f) + 0.2f * FMath::Sin(t * 9.1f);
			const float Size = (bHeld ? 3000.0f : 3560.0f) * (1.0f + 0.010f * Flicker), X = Paint.W * 0.5f - 95.0f, Y = Paint.H * 0.35f;
			const FLinearColor Night = bHeld ? Hex(0x03050B) : Hex(0x070302);
			Paint.Image(TEXT("Lamp"), X - Size * 0.5f, Y - Size * 0.5f, Size, Size, Night);
			// Ultrawide: what the picture of the dark does not reach is dark.
			for (const float Beyond : {X - Size * 0.5f, Paint.W - X - Size * 0.5f})
			{
				if (Beyond > 0.0f) { Paint.Fill(Beyond == X - Size * 0.5f ? -4.0f : Paint.W - Beyond, -4.0f, Beyond + 4.0f, Paint.H + 8.0f, Thin(Night, 0.93f)); }
			}
		}

		// Where the pull goes, at the edge of the square he is in: a little light.
		template <class FPlace> void Glimmer(FHataPaint& Paint, const FPlace& Place, float Side) const
		{
			if (Hint <= 0.01f) { return; }
			const float Beat = 0.70f + 0.30f * HataEase::Pulse(Paint.Now, 1.6f), Most = FMath::Max(FMath::Abs(Wanted.X), FMath::Abs(Wanted.Y));
			const FVector2f Edge = Place(FVector2f(0.5f, At.Character + 0.5f) + Wanted * (0.5f / FMath::Max(Most, 0.01f)));
			// An ember under the paper: dark round it and bright in it, so that it is seen without its red as well.
			const float Wide = Side * 0.46f;
			Paint.Icon(TEXT("Glow"), Edge.X, Edge.Y, Wide * 0.86f, Hex(0x4A1E0C, 0.72f * Hint * Beat));
			Paint.Icon(TEXT("Glow"), Edge.X, Edge.Y, Wide * 0.50f, Hex(0xB93A18, 0.74f * Hint * Beat));
			Paint.Icon(TEXT("Glow"), Edge.X, Edge.Y, Wide * 0.22f, Hex(0xFFF6DC, 0.95f * Hint * Beat));
		}

		void Words(FHataPaint& Paint, float T) const
		{
			const float Outer = Paint.Alpha, High = 150.0f + 40.0f * T;
			Paint.Fade(-4.0f, Paint.H - High, Paint.W + 8.0f, High * 0.45f, Hex(0x070403, 0.0f), Hex(0x070403, 0.86f), true);
			Paint.Fill(-4.0f, Paint.H - High * 0.55f, Paint.W + 8.0f, High * 0.55f + 4.0f, Hex(0x070403, 0.86f));
			if (!Said.Text.IsEmpty() && !Hand.Skipped())
			{
				const float Size = 31.0f * T, Name = Paint.Width(Said.Speaker, Size * 0.86f, EHataFont::Bold) + 24.0f, Start = (Paint.W - Name - Paint.Width(Said.Text, Size, EHataFont::Bold)) * 0.5f, Y = Paint.H - 62.0f - 26.0f * T;
				const float Gone = Waiting.IsEmpty() ? FMath::Clamp((SaidAge - WritingReadingTime(Said.Text) - 1.2f) / 0.6f, 0.0f, 1.0f) : 0.0f;
				Paint.Alpha = Outer * HataEase::Out(SaidAge / 0.25f) * (1.0f - Gone);
				Paint.Text(Said.Speaker, Start, Y, Size * 0.86f, EHataFont::Bold, Gold, EHataAlign::Left, 0.6f);
				Paint.Text(Said.Text, Start + Name, Y, Size, EHataFont::Bold, Paper, EHataAlign::Left, 0.6f);
				Paint.Alpha = Outer;
			}

			// How to do it is said until he has done it a few times, and again when he is stuck.
			struct FWay { TArray<FKey> Keys; FString Text; };
			TArray<FWay> Ways;
			const EHataDevice Device = Ui->Device();
			const bool bTell = (At.Character == 0 && At.Stroke < 5) || Idle > 2.5f || Hint > 0.3f;
			const TCHAR* const How = bHeld ? TEXT("跟着她的手") : TEXT("顺着笔势推");
			if (bTell && Device == EHataDevice::Keyboard)
			{
				Ways.Add({{EKeys::LeftMouseButton}, bHeld ? TEXT("按住，跟着她的手") : TEXT("按住，顺着笔势拖")});
				Ways.Add({{EKeys::Left, EKeys::Up, EKeys::Down, EKeys::Right}, How});
			}
			else if (bTell) { Ways.Add({{EKeys::Gamepad_Left2D}, How}); }
			Ways.Add({{Ui->KeyFor(EHataUiAct::Cancel)}, TEXT("按住跳过")});
			const float Size = 21.0f * FMath::Min(T, 1.2f), Cap = Size * 1.5f, Gap = 36.0f;
			float All = -Gap;
			for (const FWay& Way : Ways)
			{
				for (const FKey& Key : Way.Keys) { All += HataUiInput::KeyWidth(Paint, Key, Device, Cap) + 5.0f; }
				All += 5.0f + Paint.Width(Way.Text, Size, EHataFont::Body) + Gap;
			}
			float X = (Paint.W - All) * 0.5f;
			const float Y = Paint.H - 34.0f;
			for (const FWay& Way : Ways)
			{
				const float Begin = X;
				for (const FKey& Key : Way.Keys) { X += HataUiInput::DrawKey(Paint, Key, Device, X, Y, Cap, false) + 5.0f; }
				X += 5.0f;
				X += Paint.Text(Way.Text, X, Y, Size, EHataFont::Body, PaperDim);
				if (&Way == &Ways.Last() && HeldFor > 0.0f) { Paint.Fill(Begin, Y + Cap * 0.5f + 5.0f, (X - Begin) * FMath::Min(HeldFor / WritingSkipSeconds, 1.0f), 3.0f, CinnabarBright); }
				X += Gap;
			}
		}

		hata::WritingDef Writing;
		const bool bHeld;                                        // another hand leads his
		TArray<hata::StrokeChar> Characters;
		TArray<TUniquePtr<FHataInk>> Squares;                    // the ink of each character, once it is known how large it will be seen
		hata::WritingHand Hand;
		FHere At, Was, Laid;                                     // of the hand now and a tick ago; and up to where the ink is on the paper
		TArray<int32> Waiting;                                   // lines that are due and have not been said yet
		FHataLine Said;
		double Clock = 0.0;
		FVector2f Drag = FVector2f::ZeroVector, Brush = FVector2f::ZeroVector, Wanted = FVector2f(1.0f, 0.0f);      // Brush: in sides, from the corner of the first square
		float Owed = 0.0f, HeldFor = 0.0f, SaidAge = 0.0f, Scale = 0.0f;
		float Focus = 0.0f, Back = 0.0f, Height = 0.4f, Pressed = 0.03f, Hint = 0.0f, Rested = 0.0f, Idle = 0.0f, Left = 0.0f;
		int32 Page = 0;
		bool bWays[4] = {}, bCancel = false, bGrip = false, bAnswered = false, bDown = false, bNew = true;
	};
}

TSharedRef<FHataScreen> MakeWritingScreen(const hata::StrokeBook& Book, const hata::WritingDef& What) { return MakeShared<FWritingScreen>(Book, What); }
}
