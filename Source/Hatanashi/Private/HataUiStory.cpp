// Dialogue, death and promotion: the screens that tell something.
#include "HataSession.h"
#include "HataUi.h"
#include "HataUiInk.h"
#include "HataUnits.h"

namespace HataUi
{
using namespace HataColour;
using namespace HataUiParts;

namespace
{
	// The register of the dead and of the living is a sheet with columns for village, name and standing, read from right to left.
	// Columns: where the lines between them are, measured from the right edge of the paper.
	void PaintRegister(FHataPaint& Paint, float X, float Y, float Wide, float High, TConstArrayView<float> Columns)
	{
		Paint.Image(TEXT("Letter"), X, Y, Wide, High, FLinearColor::White);
		const float Margin = High * 0.085f;
		for (const float From : Columns)
		{
			Paint.Fill(X + Wide - From, Y + Margin, 1.6f, High - Margin * 2.0f, Hex(0x7A3B2E, 0.42f));
		}
	}

	// ---- Dialogue -----------------------------------------------------------------------------------------------------------

	class FDialogueScreen final : public FHataScreen
	{
	public:
		FDialogueScreen(const TArray<FHataLine>& InLines, TFunction<void(int32)> InBegan) : Lines(InLines), Began(MoveTemp(InBegan)) {}

		virtual void Tick(float Seconds) override
		{
			if (!bOpen)
			{
				bOpen = true;
				if (Lines.IsEmpty())
				{
					Ui->Answer(0);
					return;
				}
				Begin(0);
			}
			if (bHeld && (Hold += Seconds) >= HoldSeconds)
			{
				Skip();
				return;
			}
			if (!bHeld)
			{
				Hold = FMath::Max(0.0f, Hold - Seconds * 3.0f);
			}
			LineAge += Seconds;
			Paged = FMath::FInterpConstantTo(Paged, Lines[Line].bBlankPage ? 1.0f : 0.0f, Seconds, 3.5f);
			if (bLog)
			{
				return;
			}
			const FString& Text = Lines[Line].Text;
			for (Budget += Seconds; Shown < Text.Len() && Budget > 0.0f; ++Shown)
			{
				Budget -= Pause(Text, Shown);
			}
		}

		virtual void Press(EHataKey Key, bool bRepeat) override
		{
			if (bLog)
			{
				if (Key == EHataKey::Up || Key == EHataKey::PageUp) { Scroll += Key == EHataKey::Up ? 70.0f : 320.0f; }
				if (Key == EHataKey::Down || Key == EHataKey::PageDown) { Scroll -= Key == EHataKey::Down ? 70.0f : 320.0f; }
				if (Key == EHataKey::Log || Key == EHataKey::Cancel || Key == EHataKey::Confirm) { bLog = false; }
				return;
			}
			switch (Key)
			{
			case EHataKey::Confirm: Next(); break;
			case EHataKey::Cancel: bHeld = true; break;
			case EHataKey::Log: bLog = true; Scroll = 0.0f; bHeld = false; break;
			default: break;
			}
		}
		virtual void Release(EHataKey Key) override { bHeld = bHeld && Key != EHataKey::Cancel; }
		virtual void Click(int32) override
		{
			if (bLog) { bLog = false; }
			else { Next(); }
		}
		virtual void Wheel(float Delta) override
		{
			if (bLog) { Scroll += Delta * 90.0f; }
			else if (Delta > 0.0f) { bLog = true; Scroll = 0.0f; }
		}

		virtual void Paint(FHataPaint& Paint) override
		{
			if (!Lines.IsValidIndex(Line))
			{
				return;
			}
			const float T = Paint.TextScale;
			const float High = 372.0f, Top = Paint.H - High;
			const float Page = HataEase::In(Paged, 0.0f, 1.0f);
			if (Page > 0.0f)
			{
				// Not a word on it: that is what she wants him to see.
				const float Outer = Paint.Alpha, PageWide = 900.0f, PageHigh = 508.0f, PageX = (Paint.W - PageWide) * 0.5f, PageY = 108.0f + 30.0f * (1.0f - Page);
				Paint.Alpha = Outer * Page;
				Dim(Paint, 0.55f);
				TArray<float> Columns;
				for (int32 I = 1; I <= 8; ++I) { Columns.Add(I * 100.0f); }
				PaintRegister(Paint, PageX, PageY, PageWide, PageHigh, Columns);
				Paint.Alpha = Outer;
			}
			Paint.Image(TEXT("Band"), 0.0f, Top, Paint.W, High, Thin(Ink, 0.93f));

			const float Wide = FMath::Min(1180.0f, Paint.W - 320.0f), Left = (Paint.W - Wide) * 0.5f;
			const FHataLine& Now = Lines[Line];
			const float Enter = HataEase::Out(LineAge / 0.28f);
			const bool bHero = Now.Speaker == TEXT("左吉");
			const float NameY = Top + 132.0f, NameSize = 42.0f * FMath::Min(T, 1.15f);
			if (!Now.Speaker.IsEmpty())
			{
				const float NameWide = Paint.Width(Now.Speaker, NameSize, EHataFont::Brush);
				Paint.Part(TEXT("Stroke"), Left - 40.0f, NameY - 35.0f, (NameWide + 112.0f) * Enter, 70.0f, FBox2f(FVector2f(0.0f, 0.0f), FVector2f(Enter, 1.0f)), bHero ? Hex(0x2E4257) : Cinnabar);
				Paint.Text(Now.Speaker, Left, NameY, NameSize, EHataFont::Brush, Thin(Paper, Enter));
			}
			const float Size = 33.0f * T;
			Paint.Block(Now.Text, Left, Top + 182.0f, Wide, Size, EHataFont::Bold, Paper, 1.52f, EHataAlign::Left, Shown);
			if (Shown >= Now.Text.Len())
			{
				const float Beat = HataEase::Pulse(Paint.Now, 0.9f);
				Paint.Icon(TEXT("Edge"), Left + Wide + 34.0f, Paint.H - 86.0f + Beat * 5.0f, 22.0f, Thin(Paper, 0.55f + 0.45f * Beat), UE_PI);
			}
			const float Y = Paint.H - 34.0f;
			Paint.Text(FString::Printf(TEXT("%d / %d"), Line + 1, Lines.Num()), Left, Y, 18.0f, EHataFont::Body, PaperDim);
			const FHint List[] = {{EHataUiAct::Confirm, TEXT("继续")}, {EHataUiAct::Log, TEXT("记录")}, {EHataUiAct::Cancel, TEXT("按住跳过")}};
			const float HintWide = Hints(Paint, *Ui, List, Left + Wide, Y, 19.0f, EHataAlign::Right, false, 0.85f);
			if (Hold > 0.0f)
			{
				const float Part = FMath::Min(Hold / HoldSeconds, 1.0f);
				Paint.Fill(Left + Wide - HintWide, Y + 20.0f, HintWide * Part, 3.0f, CinnabarBright);
			}
			if (bLog)
			{
				PaintLog(Paint);
			}
		}

		virtual bool Writing() const override { return bOpen && !bLog && Lines.IsValidIndex(Line) && Shown < Lines[Line].Text.Len() && Budget > -0.12f; }

	private:
		static constexpr float HoldSeconds = 0.65f;

		void Begin(int32 Index)
		{
			Line = Index;
			LineAge = Budget = 0.0f;
			Shown = 0;
			if (Began)
			{
				Began(Index);
			}
			Ui->History.Add(Lines[Index]);
			if (Ui->History.Num() > 400)
			{
				Ui->History.RemoveAt(0, 100);
			}
		}

		// Seconds a character stays the last one: an even pace of about 22 a second, with breaths at the marks.
		static float Pause(const FString& Text, int32 Index)
		{
			const TCHAR C = Text[Index];
			const bool bLast = Index + 1 >= Text.Len();
			const float Base = 0.045f;
			if (bLast) { return Base; }
			if (C == TEXT('，') || C == TEXT('、') || C == TEXT('：')) { return Base + 0.13f; }
			if (C == TEXT('。') || C == TEXT('？') || C == TEXT('！') || C == TEXT('；')) { return Base + 0.30f; }
			if (C == TEXT('…') || C == TEXT('—')) { return Base + 0.16f; }
			return Base;
		}

		void Next()
		{
			if (!Settled(0.25f) || !Lines.IsValidIndex(Line))
			{
				return;
			}
			if (Shown < Lines[Line].Text.Len())
			{
				Shown = Lines[Line].Text.Len();
				return;
			}
			if (Line + 1 < Lines.Num())
			{
				Begin(Line + 1);
			}
			else
			{
				Ui->Answer(0);
			}
		}

		void Skip()
		{
			// What was skipped can still be read in the record.
			for (int32 I = Line + 1; I < Lines.Num(); ++I)
			{
				Ui->History.Add(Lines[I]);
			}
			Ui->Cue(TEXT("confirm"));
			Ui->Answer(0);
		}

		void PaintLog(FHataPaint& Paint)
		{
			const float T = Paint.TextScale;
			Dim(Paint, 1.0f);
			const float Wide = 1180.0f, High = Paint.H - 150.0f, X = (Paint.W - Wide) * 0.5f, Y = 66.0f;
			Panel(Paint, X, Y, Wide, High);
			Paint.Text(TEXT("说过的话"), X + 60.0f, Y + 58.0f, 44.0f, EHataFont::Brush, Paper);
			Paint.Part(TEXT("Line"), X + 52.0f, Y + 88.0f, Wide - 104.0f, 18.0f, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), Thin(Cinnabar, 0.9f));
			const float Size = 25.0f * T, NameWide = 190.0f * T, TextWide = Wide - 130.0f - NameWide;
			const float Low = Y + High - 74.0f, HighEdge = Y + 122.0f;
			float Total = 0.0f;
			for (const FHataLine& Past : Ui->History)
			{
				Total += Paint.Wrap(Past.Text, Size, EHataFont::Body, TextWide).Num() * Size * 1.5f + 14.0f;
			}
			Scroll = FMath::Clamp(Scroll, 0.0f, FMath::Max(0.0f, Total - (Low - HighEdge)));
			// From the newest upwards. A row that would cross an edge fades out instead of being cut.
			float Bottom = FMath::Min(Low + Scroll, HighEdge + Total);
			for (int32 I = Ui->History.Num() - 1; I >= 0 && Bottom > HighEdge; --I)
			{
				const FHataLine& Past = Ui->History[I];
				const float RowHigh = Paint.Wrap(Past.Text, Size, EHataFont::Body, TextWide).Num() * Size * 1.5f;
				const float RowTop = Bottom - RowHigh;
				if (RowTop >= HighEdge && Bottom <= Low + 2.0f)
				{
					const bool bSame = I > 0 && Ui->History[I - 1].Speaker == Past.Speaker;
					Paint.Text(Past.Speaker, X + 60.0f, RowTop + Size * 0.75f, Size, EHataFont::Bold, bSame ? Thin(PaperDim, 0.5f) : Past.Speaker == TEXT("左吉") ? Hex(0x9DB9D4) : Hex(0xE58A74));
					Paint.Block(Past.Text, X + 60.0f + NameWide, RowTop, TextWide, Size, EHataFont::Body, Paper, 1.5f);
				}
				Bottom = RowTop - 14.0f;
			}
			const float Spare = Total - (Low - HighEdge);
			if (Spare > 0.0f)
			{
				const float Track = Low - HighEdge, Thumb = FMath::Max(40.0f, Track * Track / Total);
				Paint.Fill(X + Wide - 34.0f, HighEdge, 3.0f, Track, Thin(PaperDim, 0.25f));
				Paint.Fill(X + Wide - 36.0f, HighEdge + (Track - Thumb) * (1.0f - Scroll / Spare), 7.0f, Thumb, PaperDim);
			}
			const FHint List[] = {{EHataUiAct::Log, TEXT("合上")}};
			Hints(Paint, *Ui, List, X + Wide - 60.0f, Y + High - 34.0f, 20.0f, EHataAlign::Right, false);
		}

		TArray<FHataLine> Lines;
		TFunction<void(int32)> Began;
		int32 Line = 0, Shown = 0;
		float LineAge = 0.0f, Budget = 0.0f, Hold = 0.0f, Scroll = 0.0f;
		float Paged = 0.0f;                                      // how far the empty page has come up
		bool bHeld = false, bLog = false, bOpen = false;
	};

	// ---- Death -------------------------------------------------------------------------------------------------------------

	FString ClueWord(const UHataSession* Session, const std::string& Id)
	{
		for (const hata::ChapterStory& Story : Session ? Session->Stories() : std::vector<hata::ChapterStory>())
		{
			for (const hata::ClueWords& Words : Story.clues)
			{
				if (Words.clue == Id && !Words.found.empty()) { return HataUnits::ToText(Words.found); }
			}
		}
		return TEXT("一条新线索");
	}

	class FDeathScreen final : public FHataScreen
	{
	public:
		FDeathScreen(const hata::RunSummary& InSummary, const FString& InKiller) : Summary(InSummary), Killer(InKiller) {}
		virtual bool HidesWorld() const override { return true; }

		virtual void Press(EHataKey Key, bool) override { if (Key == EHataKey::Confirm) { Leave(); } }
		virtual void Click(int32) override { Leave(); }

		virtual void Paint(FHataPaint& Paint) override
		{
			Prepare();
			const float Outer = Paint.Alpha, T = Paint.TextScale;
			Paint.Fill(-2.0f, -2.0f, Paint.W + 4.0f, Paint.H + 4.0f, FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
			// The river comes up out of the black.
			const float Aspect = 2580.0f / 1080.0f;
			const float High = FMath::Max(Paint.H, Paint.W / Aspect) * 1.02f, Wide = High * Aspect;
			Paint.Image(TEXT("Ferry"), (Paint.W - Wide) * 0.5f - 10.0f + FMath::Min(Age, 30.0f) * 0.4f, (Paint.H - High) * 0.5f, Wide, High, FLinearColor(1, 1, 1, HataEase::In(Age, 0.3f, 1.8f)));

			const float Left = FMath::Max(110.0f, Paint.W * 0.5f - 780.0f);
			Paint.Alpha = Outer * HataEase::In(Age, 0.6f, 0.9f);
			Paint.Text(Summary.victory ? TEXT("此章已了") : TEXT("倒在半路"), Left, 178.0f, 118.0f, EHataFont::Brush, Paper);
			Paint.Part(TEXT("Line"), Left - 10.0f, 250.0f, 560.0f * HataEase::Out((Age - 0.8f) / 0.8f), 22.0f, FBox2f(FVector2f(0, 0), FVector2f(HataEase::Out((Age - 0.8f) / 0.8f), 1)), Cinnabar);

			float Y = 326.0f;
			const float LabelWide = 170.0f * T;
			for (int32 I = 0; I < Rows.Num(); ++I)
			{
				Paint.Alpha = Outer * HataEase::In(Age, 1.1f + I * 0.16f, 0.5f);
				const float Size = 27.0f * T;
				Paint.Text(Rows[I].Key, Left, Y + Size * 0.75f, 22.0f * T, EHataFont::Bold, PaperDim);
				Y += FMath::Max(Size * 1.5f, Paint.Block(Rows[I].Value, Left + LabelWide, Y, 740.0f - LabelWide, Size, EHataFont::Bold, Paper, 1.5f)) + 12.0f;
			}
			if (!Hint.IsEmpty())
			{
				// What the player could do better next time stands on paper, because it is the line worth reading.
				Paint.Alpha = Outer * HataEase::In(Age, 1.9f, 0.6f);
				const float Size = 23.0f * T, TextWide = 560.0f;
				const float SlipHigh = Paint.Wrap(Hint, Size, EHataFont::Bold, TextWide).Num() * Size * 1.55f + 92.0f;
				const bool bBeside = Y + 22.0f + SlipHigh > Paint.H - 124.0f;          // large text and many clues: to the right
				const float SlipX = bBeside ? Paint.W - Left - TextWide - 20.0f : Left + 6.0f, SlipY = bBeside ? Paint.H - 124.0f - SlipHigh : Y + 22.0f;
				Paint.Image(TEXT("Letter"), SlipX - 40.0f, SlipY, TextWide + 84.0f, SlipHigh, FLinearColor::White);
				Paint.Text(TEXT("下回记着"), SlipX, SlipY + 42.0f, 27.0f, EHataFont::Brush, Cinnabar);
				Paint.Block(Hint, SlipX, SlipY + 62.0f, TextWide, Size, EHataFont::Bold, Ink);
			}
			Paint.Alpha = Outer * HataEase::In(Age, 1.6f, 0.6f);
			Paint.Block(TEXT("恩赐和文钱散在了路上。身份、线索和听过的话，都还在。"), Left, Paint.H - 108.0f, 900.0f, 21.0f * T, EHataFont::Body, PaperDim);
			const FHint List[] = {{EHataUiAct::Confirm, TEXT("回到渡口")}};
			Hints(Paint, *Ui, List, Paint.W - Left, Paint.H - 58.0f, 25.0f, EHataAlign::Right, false);
			Paint.Alpha = Outer;
		}

	private:
		void Leave()
		{
			if (Settled(1.2f))
			{
				Ui->Cue(TEXT("confirm"));
				Ui->Answer(0);
			}
		}

		void Prepare()
		{
			if (!Rows.IsEmpty())
			{
				return;
			}
			const UHataSession* Session = Ui->Session();
			int32 Length = 0;
			for (const hata::ChapterDef& Chapter : Session ? Session->Content().chapters : std::vector<hata::ChapterDef>())
			{
				Length = Chapter.id == Summary.chapterId ? Chapter.roomsBeforeBoss + 1 : Length;
			}
			if (!Killer.IsEmpty())
			{
				Rows.Add({TEXT("死在谁手里"), Killer});
			}
			Rows.Add({TEXT("走到"), Length > 0 ? FString::Printf(TEXT("第 %d 处，共 %d 处"), Summary.depth, FMath::Max(Length, Summary.depth)) : FString::Printf(TEXT("第 %d 处"), Summary.depth)});
			Rows.Add({TEXT("这一趟"), Duration(Summary.activeTicks)});
			FString Clues;
			for (const std::string& Id : Summary.foundClues)
			{
				Clues += (Clues.IsEmpty() ? TEXT("") : TEXT("\n")) + ClueWord(Session, Id);
			}
			if (!Clues.IsEmpty())
			{
				Rows.Add({TEXT("记下"), Clues});
			}
			for (const hata::EnemyDef& Enemy : Session ? Session->Enemies() : TArray<hata::EnemyDef>())
			{
				if (Enemy.fighter.id == Summary.killedBy)
				{
					Hint = HataUnits::ToText(Enemy.counterHint);
				}
			}
			if (const hata::BossDef* Boss = Session ? Session->BossOf(Summary.killedBy) : nullptr)
			{
				Hint = HataUnits::ToText(Boss->counterHint);
			}
		}

		hata::RunSummary Summary;
		FString Killer, Hint;
		TArray<TPair<FString, FString>> Rows;
	};

	// ---- Promotion ---------------------------------------------------------------------------------------------------------

	class FPromotionScreen final : public FHataScreen
	{
	public:
		FPromotionScreen(const FString& Old, const FString& New, const FString& What) : OldRank(Old), NewRank(New), Decision(What) {}

		virtual void Tick(float) override
		{
			if (!bStamped && Age > SealAt)
			{
				bStamped = true;
				Ui->Cue(TEXT("reward"));
			}
			if (!bSworn && Swears() && Age > SwornAt)
			{
				bSworn = true;
				Ui->Cue(TEXT("thumb"));
			}
		}
		virtual void Press(EHataKey Key, bool) override { if (Key == EHataKey::Confirm) { Leave(); } }
		virtual void Click(int32) override { Leave(); }

		virtual void Paint(FHataPaint& Paint) override
		{
			const float Outer = Paint.Alpha, T = Paint.TextScale;
			Dim(Paint, 1.25f);
			const float Wide = 1420.0f, High = 800.0f, X = (Paint.W - Wide) * 0.5f, Y = (Paint.H - High) * 0.5f - 26.0f + 26.0f * (1.0f - HataEase::Out(Age / 0.5f));

			// Right: the entry, read from right to left: village, name, standing.
			const float Edge = X + Wide - 120.0f;
			const bool bThird = NewRank == TEXT("旗本"), bSecond = bThird || NewRank == TEXT("武士"), bFourth = Commands();
			if (NewRank == TEXT("足轻"))
			{
				// His first entry. There was none before it, and the column of the village stays empty: half a name.
				PaintRegister(Paint, X, Y, Wide, High, {60.0f, 176.0f, 292.0f});
				Paint.Alpha = Outer * HataEase::In(Age, 0.6f, 0.5f);
				Paint.Column(TEXT("左吉"), Edge - 114.0f, Y + 150.0f, 66.0f, EHataFont::Brush, Ink, 1.15f);
			}
			else if (bSecond)
			{
				// The same page. What was empty is filled with the name of a village that is gone, and in the same hour another village loses its line.
				PaintRegister(Paint, X, Y, Wide, High, {60.0f, 176.0f, 292.0f});
				Paint.Column(TEXT("左吉"), Edge - 114.0f, Y + 150.0f, 66.0f, EHataFont::Brush, Ink, 1.15f);
				Paint.Alpha = bThird ? Outer : Outer * HataEase::In(Age, 0.6f, 0.5f);
				Paint.Column(TEXT("葛叶"), Edge + 2.0f, Y + 150.0f, 66.0f, EHataFont::Brush, Ink, 1.15f);
				Paint.Alpha = Outer * (1.0f - 0.5f * HataEase::In(Age, 0.9f, 0.5f));
				const float OldX = Edge - 262.0f, OldTop = Y + 96.0f, OldHigh = Paint.Column(OldRank, OldX, OldTop, 44.0f, EHataFont::Brush, InkSoft, 1.15f);
				Paint.Alpha = Outer;
				Strike(Paint, OldX, OldTop, OldHigh, 0.8f);
				const float LostX = X + 922.0f, LostTop = Y + High - 300.0f;
				if (bThird)
				{
					// This one costs an oath, and it stands in the same register: what he keeps from now on is the book that he wants to change.
					Paint.Alpha = Outer * HataEase::In(Age, 1.3f, 0.5f);
					Paint.Column(TEXT("守账"), LostX + 4.0f, Y + 104.0f, 44.0f, EHataFont::Brush, Ink, 1.15f);
					Paint.Column(TEXT("一页不少"), LostX + 4.0f, Y + 226.0f, 44.0f, EHataFont::Brush, Ink, 1.15f);
					const float Pressed = HataEase::Out((Age - SwornAt) / 0.18f);
					Paint.Alpha = Outer * Pressed;
					Paint.Icon(TEXT("Thumb"), LostX + 8.0f, Y + 506.0f, 96.0f * FMath::Lerp(1.12f, 1.0f, Pressed), Cinnabar, 0.16f);
				}
				else
				{
					Paint.Alpha = Outer * (1.0f - 0.45f * HataEase::In(Age, SealAt + 0.6f, 0.6f));
					const float LostHigh = Paint.Column(TEXT("杉野村"), LostX, LostTop, 40.0f, EHataFont::Brush, InkSoft, 1.15f);
					Paint.Alpha = Outer;
					Strike(Paint, LostX, LostTop, LostHigh, SealAt + 0.5f);
				}
			}
			else if (bFourth)
			{
				// No register this time but the order that lay ready before the war began, with a gap for a name. It is filled in now, all but one stroke,
				// and beside it stands what his first word of command has cost, as it is always written down: as a number.
				PaintRegister(Paint, X, Y, Wide, High, {});
				Paint.Column(TEXT("汐鸣国"), X + Wide - 74.0f, Y + 100.0f, 46.0f, EHataFont::Brush, Ink, 1.15f);
				WriteName(Paint, X + 1076.0f, Y + 96.0f, 142.0f);
				Paint.Alpha = Outer * HataEase::In(Age, SealAt + 0.6f, 0.6f);
				Paint.Column(TEXT("断后"), X + 940.0f, Y + 104.0f, 37.0f, EHataFont::Brush, InkSoft, 1.15f);
				Paint.Column(TEXT("折二名"), X + 940.0f, Y + 216.0f, 37.0f, EHataFont::Brush, InkSoft, 1.15f);
			}
			else
			{
				Paint.Image(TEXT("Letter"), X, Y, Wide, High, FLinearColor::White);
				Paint.Column(TEXT("葛叶村"), Edge, Y + 92.0f, 34.0f, EHataFont::Brush, InkSoft, 1.15f);
				Paint.Column(TEXT("左吉"), Edge, Y + 232.0f, 58.0f, EHataFont::Brush, Ink, 1.15f);
				const float OldX = Edge - 112.0f, OldTop = Y + 150.0f;
				Paint.Alpha = Outer * (1.0f - 0.55f * HataEase::In(Age, 0.9f, 0.5f));
				const float OldHigh = Paint.Column(OldRank, OldX, OldTop, 54.0f, EHataFont::Brush, InkSoft, 1.15f);
				Paint.Alpha = Outer;
				Strike(Paint, OldX, OldTop, OldHigh, 0.7f);
			}
			Paint.Alpha = Outer * HataEase::In(Age, 1.1f, 0.6f);
			const float NewX = bFourth ? X + Wide - 198.0f : Edge - 262.0f, NewSize = NewRank.Len() > 2 ? 118.0f : 154.0f;
			Paint.Column(NewRank, NewX, Y + (bSecond ? 236.0f : 104.0f), bSecond || bFourth ? 138.0f : NewSize, EHataFont::Brush, Ink, 1.10f);
			const float Fall = HataEase::Out((Age - SealAt) / 0.22f);
			if (Age > SealAt)
			{
				const float Size = 128.0f * FMath::Lerp(1.7f, 1.0f, Fall);
				Paint.Alpha = Outer * Fall;
				Paint.Icon(TEXT("SealProvince"), bFourth ? NewX : Edge - 88.0f, Y + High - 176.0f, Size, Cinnabar, -0.07f);
			}
			Paint.Alpha = Outer;
			Paint.Fill(X + 890.0f, Y + 86.0f, 2.0f, High - 172.0f, Hex(0x4A4038, 0.35f));

			// Left: the decision that comes with it.
			Paint.Alpha = Outer * HataEase::In(Age, 1.5f, 0.7f);
			const float Left = X + 104.0f, Room = 730.0f;
			FString Head, Rest = Decision;
			int32 Colon = INDEX_NONE;
			if (Decision.FindChar(TEXT('：'), Colon) && Colon <= 6)
			{
				Head = Decision.Left(Colon);
				Rest = Decision.RightChop(Colon + 1);
			}
			Paint.Text(TEXT("从此多了一个选择"), Left, Y + 116.0f, 25.0f, EHataFont::Bold, InkSoft);
			float At = Y + 146.0f;
			if (!Head.IsEmpty())
			{
				Paint.Text(Head, Left, At + 52.0f, 82.0f, EHataFont::Brush, Cinnabar);
				At += 112.0f;
			}
			At += Paint.Block(Rest, Left, At, Room, 28.0f * T, EHataFont::Bold, Ink, 1.55f) + 26.0f;
			const TArray<FStep> Steps = StepsFor(NewRank, Life());
			for (int32 I = 0; I < Steps.Num(); ++I)
			{
				Paint.Alpha = Outer * HataEase::In(Age, 1.9f + I * 0.22f, 0.5f);
				const float Size = 23.0f * T, TextX = Left + 104.0f;
				const float RowHigh = FMath::Max(66.0f, Paint.Wrap(Steps[I].Text, Size, EHataFont::Bold, Room - 104.0f).Num() * Size * 1.45f);
				if (Steps[I].Picture.IsNone())
				{
					const FKey Key = Ui->KeyFor(Steps[I].Act);
					const float KeyWide = HataUiInput::KeyWidth(Paint, Key, Ui->Device(), 50.0f);
					HataUiInput::DrawKey(Paint, Key, Ui->Device(), Left + 38.0f - KeyWide * 0.5f, At + RowHigh * 0.5f, 50.0f, true);
				}
				else
				{
					Paint.Disc(Left + 38.0f, At + RowHigh * 0.5f, 29.0f, Ink);
					Paint.Icon(Steps[I].Picture, Left + 38.0f, At + RowHigh * 0.5f, 39.0f, Steps[I].Colour);
				}
				const float TextHigh = Paint.Wrap(Steps[I].Text, Size, EHataFont::Bold, Room - 104.0f).Num() * Size * 1.45f;
				Paint.Block(Steps[I].Text, TextX, At + (RowHigh - TextHigh) * 0.5f, Room - 104.0f, Size, EHataFont::Bold, Ink, 1.45f);
				At += RowHigh + 12.0f;
			}
			if (Commands())
			{
				// The price, in the same place as the oath of the page before.
				const float Size = 40.0f * FMath::Min(T, 1.15f), Top = FMath::Max(At + 14.0f, Y + High - 206.0f);
				Paint.Alpha = Outer * HataEase::In(Age, SealAt + 0.6f, 0.5f);
				Paint.Fill(Left, Top, Room - 40.0f, 2.0f, Hex(0x7A3B2E, 0.55f));
				Paint.Text(TEXT("头一道令：断后，折二名"), Left, Top + 34.0f, 25.0f, EHataFont::Bold, Hex(0x8E2418));
				Paint.Text(TEXT("豁牙。弥平。名字，他自己记着。"), Left, Top + 60.0f + Size * 0.62f, Size, EHataFont::Brush, Ink);
			}
			if (Swears())
			{
				// What it costs is no third gift in the list. It stands below a line of its own, and it comes when his thumb comes down on the page.
				const float Size = 40.0f * FMath::Min(T, 1.15f), Top = FMath::Max(At + 14.0f, Y + High - 206.0f);
				Paint.Alpha = Outer * HataEase::In(Age, SwornAt, 0.35f);
				Paint.Fill(Left, Top, Room - 40.0f, 2.0f, Hex(0x7A3B2E, 0.55f));
				Paint.Text(TEXT("手印按下，起了誓"), Left, Top + 34.0f, 25.0f, EHataFont::Bold, Hex(0x8E2418));
				Paint.Text(TEXT("替严景守着那本账，一页也不许少。"), Left, Top + 60.0f + Size * 0.62f, Size, EHataFont::Brush, Ink);
			}
			Paint.Alpha = Outer * HataEase::In(Age, 2.2f, 0.6f);
			const FHint List[] = {{EHataUiAct::Confirm, TEXT("记下了")}};
			Hints(Paint, *Ui, List, Paint.W * 0.5f, FMath::Min(Y + High + 42.0f, Paint.H - 36.0f), 24.0f, EHataAlign::Centre, false);
			Paint.Alpha = Outer;
		}

	private:
		static constexpr float SealAt = 1.75f, SwornAt = SealAt + 0.55f;
		struct FStep { FName Picture; FLinearColor Colour; EHataUiAct Act; FString Text; };

		// What the core really does: see Judge() in Combat.cpp and the kits in player_moves.json.
		static TArray<FStep> StepsFor(const FString& Rank, const FString& Life)
		{
			if (Rank == TEXT("足轻"))
			{
				return {{NAME_None, Ink, EHataUiAct::Brace, TEXT("按住架枪，枪尖朝着来路。架着枪走不动，也防不住别的攻击。")},
					{TEXT("WarnCharge"), WarnColour(hata::Telegraph::Charge), EHataUiAct::Brace, TEXT("见到冲锋的记号，在他撞到之前架稳：他自己撞上枪尖，受重创。")},
					{TEXT("SchoolSpear"), Paper, EHataUiAct::Light, TEXT("镰刀换成了长枪。够得更远，贴身时要自己让出距离。")}};
			}
			if (Rank == TEXT("武士"))
			{
				return {{NAME_None, Ink, EHataUiAct::Guard, TEXT("在刀落下的那一瞬格挡，就是弹刀：敌人架势大损，你不耗气力。早了只是普通格挡。")},
					{TEXT("WarnUnparryable"), WarnColour(hata::Telegraph::Unparryable), EHataUiAct::Dodge, TEXT("带叉的记号弹不开也挡不住，只能闪开。")}};
			}
			if (Rank == TEXT("旗本"))
			{
				TArray<FStep> Steps = {{TEXT("HouseOpen"), Gold, EHataUiAct::Count, TEXT("账所和天守，从此进得去。阿铃就在里头。")}};
				if (!Life.IsEmpty()) { Steps.Add({TEXT("Drop"), CinnabarBright, EHataUiAct::Count, Life}); }
				return Steps;
			}
			if (Rank == TEXT("大将"))
			{
				TArray<FStep> Steps = {{TEXT("HouseOpen"), Gold, EHataUiAct::Count, TEXT("天守底下，从此带得了兵去。照例，只有大将能。")}};
				if (!Life.IsEmpty()) { Steps.Add({TEXT("Drop"), CinnabarBright, EHataUiAct::Count, Life}); }
				return Steps;
			}
			return {};
		}

		bool Swears() const { return NewRank == TEXT("旗本"); }
		bool Commands() const { return NewRank == TEXT("大将"); }

		// 葛叶左吉, stroke by stroke. The last one of the last character is not written: he has held the hand back.
		void WriteName(FHataPaint& Paint, float MiddleX, float Top, float Side)
		{
			if (Name.IsEmpty() && Ui->Session())
			{
				const int32 Texels = FMath::Clamp(FMath::RoundToInt32(Side * Paint.Scale * 1.1f / FHataInk::Tile), 4, 12) * FHataInk::Tile;
				for (const std::string& One : hata::CharactersOf("葛叶左吉"))
				{
					const hata::StrokeChar* Known = Ui->Session()->Strokes().Character(One);
					if (!Known) { Name.Reset(); break; }
					Strokes.Add(static_cast<int32>(Known->strokes.size()));
					Name.Add(MakeUnique<FHataInk>(*Known, Texels, EHataGround::Paper, Name.Num() + 21));
				}
				if (!Name.IsEmpty()) { --Strokes.Last(); }
			}
			if (Name.IsEmpty())
			{
				Paint.Column(TEXT("葛叶左吉"), MiddleX, Top, Side * 0.86f, EHataFont::Brush, Ink, 1.15f);
				return;
			}
			constexpr float From = 0.45f, Each = 0.052f;
			float Due = (Age - From) / Each;
			for (int32 C = 0; C < Name.Num(); ++C)
			{
				for (int32 S = 0; S < Strokes[C]; ++S, Due -= 1.0f)
				{
					if (Due > 0.0f) { Name[C]->Pull(S, FMath::Min(Due, 1.0f), Age); }
				}
				Name[C]->Dry(Age);
				Paint.Picture(Name[C]->Picture(), MiddleX - Side * 0.5f, Top + C * Side * 1.02f, Side, Side, FLinearColor::White);
			}
		}

		// What the new standing adds to his life, by the kits. Nothing if they add nothing.
		FString Life() const
		{
			const UHataSession* Session = Ui->Session();
			if (!Session)
			{
				return FString();
			}
			const auto Has = [Session](const FString& Name)
			{
				const std::vector<std::string>& Names = Session->Content().doorText.rankNames;
				for (size_t I = 0; I < Names.size(); ++I)
				{
					if (HataUnits::ToText(Names[I]) == Name)
					{
						const hata::Rank Rank = static_cast<hata::Rank>(I);
						const hata::KitDef* Kit = hata::KitFor(Session->Kits(), Rank);
						return Kit ? FMath::RoundToInt32(hata::KitHealth(*Kit, Rank)) : 0;
					}
				}
				return 0;
			};
			const int32 Before = Has(OldRank), After = Has(NewRank);
			const TCHAR* const Why = Commands() ? TEXT("一路走到这儿，身子又硬实了些。") : TEXT("领了旗本的禄米，身子也养硬实了。");
			return Before > 0 && After > Before ? FString::Printf(TEXT("%s\n生命添%s点，合%s。"), Why, *CountWord(After - Before), *CountWord(After)) : FString();
		}

		// A red stroke down a column, from From seconds on.
		void Strike(FHataPaint& Paint, float X, float Top, float High, float From) const
		{
			const float Struck = HataEase::Out((Age - From) / 0.35f);
			if (Struck > 0.0f)
			{
				Paint.Lines({FVector2f(X - 6.0f, Top - 10.0f), FVector2f(X + 4.0f, Top - 10.0f + (High + 20.0f) * Struck)}, Cinnabar, 7.0f);
			}
		}

		void Leave()
		{
			if (Settled(1.4f))
			{
				Ui->Cue(TEXT("confirm"));
				Ui->Answer(0);
			}
		}

		FString OldRank, NewRank, Decision;
		bool bStamped = false, bSworn = false;
		TArray<TUniquePtr<FHataInk>> Name;                       // see WriteName
		TArray<int32> Strokes;                                   // how many of each stand there in the end
	};
}

TSharedRef<FHataScreen> MakeDialogueScreen(const TArray<FHataLine>& Lines, TFunction<void(int32)> Began) { return MakeShared<FDialogueScreen>(Lines, MoveTemp(Began)); }
TSharedRef<FHataScreen> MakeDeathScreen(const hata::RunSummary& Summary, const FString& KillerName) { return MakeShared<FDeathScreen>(Summary, KillerName); }
TSharedRef<FHataScreen> MakePromotionScreen(const FString& OldRank, const FString& NewRank, const FString& NewDecision) { return MakeShared<FPromotionScreen>(OldRank, NewRank, NewDecision); }
}
