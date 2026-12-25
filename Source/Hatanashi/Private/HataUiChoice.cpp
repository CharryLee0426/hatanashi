// Boon cards and doors: the screens that offer a choice.
#include "HataUi.h"

namespace HataUi
{
using namespace HataColour;
using namespace HataUiParts;

namespace
{
	// A row of things to choose from. The way out, if there is one, is the last item of the row.
	class FChoiceScreen : public FHataScreen
	{
	public:
		virtual void Press(EHataKey Key, bool) override
		{
			switch (Key)
			{
			case EHataKey::Left: Move(-1); break;
			case EHataKey::Right: Move(1); break;
			case EHataKey::Up: if (bMayLeave && Focus == Count()) { Focus = Before; } break;
			case EHataKey::Down: if (bMayLeave && Focus != Count()) { Before = Focus; Focus = Count(); Since = 0.0f; } break;
			case EHataKey::Confirm: Confirm(); break;
			case EHataKey::Cancel: if (bMayLeave && Settled()) { Ui->Cue(TEXT("confirm")); Ui->Answer(INDEX_NONE); } break;
			default: break;
			}
		}
		virtual void Hover(int32 Zone) override { Select(Zone); }
		virtual void Click(int32 Zone) override
		{
			if (Zone != INDEX_NONE && Select(Zone))
			{
				Confirm();
			}
		}
		virtual void Tick(float Seconds) override
		{
			Since += Seconds;
			Refused = FMath::Max(0.0f, Refused - Seconds);
			if (Count() == 0)
			{
				Ui->Answer(INDEX_NONE);
			}
		}
		virtual int32 FirstChoice() const override
		{
			for (int32 I = 0; I < Count(); ++I) { if (Possible(I)) { return I; } }
			return INDEX_NONE;
		}
		virtual int32 Neutral() const override { return INDEX_NONE; }

	protected:
		virtual int32 Count() const = 0;
		virtual bool Possible(int32) const { return true; }

		void Start(bool bInMayLeave)
		{
			// Nobody may be locked in: when nothing can be taken there is always a way out, and it is what is chosen first.
			bMayLeave = bInMayLeave || FirstChoice() == INDEX_NONE;
			Focus = FirstChoice() == INDEX_NONE ? Count() : FirstChoice();
			Before = 0;
		}
		// 0..1: how far an item has come forward
		float Raised(int32 I) const { return I == Focus ? HataEase::Out(Since / 0.16f) : 0.0f; }
		void PaintLeave(FHataPaint& Paint, const FString& Words, float MiddleY)
		{
			if (bMayLeave)
			{
				const float Size = 28.0f, Wide = Paint.Width(Words, Size, EHataFont::Bold) + 130.0f;
				MenuRow(Paint, Count(), Words, Paint.W * 0.5f - (Wide - 130.0f) * 0.5f, MiddleY, Wide, Size, Focus == Count(), false);
			}
		}

		int32 Focus = 0, Before = 0;
		float Since = 1.0f, Refused = 0.0f;
		bool bMayLeave = false;

	private:
		void Move(int32 Step)
		{
			const int32 Items = Count() + (bMayLeave ? 1 : 0);
			if (Items > 0)
			{
				Focus = (Focus + Step + Items) % Items;
				Since = 0.0f;
			}
		}
		// True when it was already chosen.
		bool Select(int32 Zone)
		{
			if (Zone < 0 || Zone > Count() || Zone == Focus)
			{
				return Zone == Focus;
			}
			Focus = Zone;
			Since = 0.0f;
			return false;
		}
		void Confirm()
		{
			if (!Settled())
			{
				return;
			}
			if (Focus < Count() && !Possible(Focus))
			{
				Refused = 0.5f;
				Ui->Cue(TEXT("deny"));
				return;
			}
			Ui->Cue(Focus < Count() ? TEXT("reward") : TEXT("confirm"));
			Ui->Answer(Focus < Count() ? Focus : INDEX_NONE);
		}
	};

	// ---- Boons ---------------------------------------------------------------------------------------------------------------

	class FCardScreen final : public FChoiceScreen
	{
	public:
		// bInStart: the boon that is chosen before the first door, for nothing.
		FCardScreen(const TArray<FHataCard>& InCards, int32 InCoins, bool bInMayLeave, bool bInStart = false) : Cards(InCards), Coins(InCoins), bStart(bInStart)
		{
			bShop = Cards.ContainsByPredicate([](const FHataCard& Card) { return Card.Price > 0; });
			Start(bInMayLeave);
		}

		virtual void Paint(FHataPaint& Paint) override
		{
			const float Outer = Paint.Alpha;
			Dim(Paint, 1.0f);
			Paint.Text(bShop ? TEXT("行商的货") : bStart ? TEXT("带一份上路") : TEXT("择一份恩赐"), Paint.W * 0.5f, 82.0f, 62.0f, EHataFont::Brush, Paper, EHataAlign::Centre);
			Paint.Text(bShop ? TEXT("只收文钱，不问来历") : TEXT("只管这一趟，倒下就散"), Paint.W * 0.5f, 136.0f, 23.0f, EHataFont::Bold, PaperDim, EHataAlign::Centre);
			if (bShop)
			{
				const float Right = Paint.W * 0.5f + 650.0f;
				Paint.Text(TEXT("文"), Right, 84.0f, 23.0f, EHataFont::Bold, PaperDim, EHataAlign::Right);
				const float Wide = Paint.Text(FString::FromInt(Coins), Right - 32.0f, 82.0f, 40.0f, EHataFont::Bold, Paper, EHataAlign::Right);
				Paint.Icon(TEXT("Coin"), Right - 60.0f - Wide, 82.0f, 40.0f, Gold);
			}
			const int32 Number = Cards.Num();
			const float Gap = 40.0f, Wide = FMath::Min(408.0f, (Paint.W - 160.0f - Gap * (Number - 1)) / FMath::Max(1, Number)), High = 660.0f;
			const float Left = (Paint.W - Number * Wide - (Number - 1) * Gap) * 0.5f, Top = 184.0f + FMath::Max(0.0f, (Paint.H - 1000.0f) * 0.5f);
			for (int32 I = 0; I < Number; ++I)
			{
				const float Enter = HataEase::Out((Age - 0.06f - I * 0.07f) / 0.35f);
				Paint.Alpha = Outer * Enter;
				float X = Left + I * (Wide + Gap);
				if (I == Focus && Refused > 0.0f)
				{
					X += FMath::Sin(Refused * 60.0f) * 9.0f * Refused * 2.0f;
				}
				PaintCard(Paint, I, X, Top + 40.0f * (1.0f - Enter) - 16.0f * Raised(I), Wide, High);
			}
			Paint.Alpha = Outer;
			PaintLeave(Paint, bShop ? TEXT("什么也不买") : bStart ? TEXT("先不上路") : TEXT("先不要"), Top + High + 52.0f);
			const FHint Take[] = {{EHataUiAct::Confirm, bShop ? TEXT("买下") : bStart ? TEXT("带上") : TEXT("收下")}, {EHataUiAct::Cancel, bStart ? TEXT("留下") : TEXT("离开")}};
			Hints(Paint, *Ui, MakeArrayView(Take, bMayLeave ? 2 : 1), Paint.W * 0.5f + 650.0f, Top + High + 52.0f, 21.0f, EHataAlign::Right, false, 0.9f);
		}

	protected:
		virtual int32 Count() const override { return Cards.Num(); }
		virtual bool Possible(int32 I) const override { return Cards[I].bAffordable; }

	private:
		void PaintCard(FHataPaint& Paint, int32 I, float X, float Y, float Wide, float High)
		{
			const FHataCard& Card = Cards[I];
			const float T = Paint.TextScale, Up = Raised(I), Middle = X + Wide * 0.5f, Before = Paint.Alpha;
			const FLinearColor Rare = RarityColour(Card.Rarity, true);
			if (Up > 0.0f)
			{
				Paint.Image(TEXT("Wash"), X - 90.0f, Y - 60.0f, Wide + 180.0f, High + 120.0f, Thin(Hex(0xF3DFA8), 0.24f * Up));
			}
			// A card that is not chosen lies in the shade, but stays readable.
			const float Light = FMath::Lerp(0.52f, 1.0f, Up);
			Paint.Image(TEXT("Card"), X, Y, Wide, High, FLinearColor(Light, Light, Light, 1.0f));

			Paint.Disc(Middle, Y + 104.0f, 55.0f, Ink, Rare, 3.0f);
			Paint.Icon(SchoolPicture(Card.School), Middle, Y + 104.0f, 74.0f, RarityColour(Card.Rarity, false));
			Paint.Text(Card.Title, Middle, Y + 208.0f, 62.0f, EHataFont::Brush, Ink, EHataAlign::Centre);
			// School and rarity in words, with as many marks as the rarity counts.
			const FString School = Card.School.IsEmpty() ? FString(RarityName(Card.Rarity)) : Card.School + TEXT("　") + RarityName(Card.Rarity);
			const float SchoolWide = Paint.Width(School, 22.0f, EHataFont::Bold), Marks = (Card.Rarity + 1) * 17.0f;
			const float SchoolLeft = Middle - (SchoolWide + 14.0f + Marks) * 0.5f;
			Paint.Text(School, SchoolLeft, Y + 262.0f, 22.0f, EHataFont::Bold, Rare);
			for (int32 Mark = 0; Mark <= Card.Rarity; ++Mark)
			{
				Paint.Disc(SchoolLeft + SchoolWide + 21.0f + Mark * 17.0f, Y + 262.0f, 5.5f, Rare);
			}
			Paint.Part(TEXT("Line"), X + 48.0f, Y + 284.0f, Wide - 96.0f, 16.0f, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), Thin(Ink, 0.7f));

			const bool bPriced = Card.Price > 0;
			const float TextWide = Wide - 88.0f, Space = High - 316.0f - (bPriced ? 104.0f : 48.0f);
			const float Size = FitSize(Paint, Card.Body, 24.0f * T, EHataFont::Bold, TextWide, Space, 1.5f);
			Paint.Block(Card.Body, X + 44.0f, Y + 312.0f, TextWide, Size, EHataFont::Bold, Ink, 1.5f);
			if (bPriced)
			{
				const FLinearColor Colour = Card.bAffordable ? Ink : Cinnabar;
				const FString Price = FString::FromInt(Card.Price) + TEXT(" 文");
				const float PriceWide = Paint.Width(Price, 31.0f, EHataFont::Bold), PriceY = Y + High - 68.0f;
				Paint.Icon(TEXT("Coin"), Middle - PriceWide * 0.5f - 6.0f, PriceY, 34.0f, Card.bAffordable ? Hex(0x85600F) : Cinnabar);
				Paint.Text(Price, Middle + 18.0f, PriceY, 31.0f, EHataFont::Bold, Colour, EHataAlign::Centre);
				if (!Card.bAffordable)
				{
					Paint.Text(TEXT("文钱不够"), Middle, PriceY + 33.0f, 20.0f, EHataFont::Bold, Cinnabar, EHataAlign::Centre);
				}
			}
			if (Up > 0.0f)
			{
				Paint.Part(TEXT("Stroke"), Middle - 90.0f * Up, Y + High - 16.0f, 180.0f * Up, 26.0f, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), Cinnabar);
			}
			Paint.Alpha = Before;
			Paint.Zone(I, X, Y, Wide, High);
		}

		TArray<FHataCard> Cards;
		int32 Coins = 0;
		bool bShop = false, bStart = false;
	};

	// ---- Doors ----------------------------------------------------------------------------------------------------------------

	class FDoorScreen final : public FChoiceScreen
	{
	public:
		explicit FDoorScreen(const TArray<FHataDoor>& InDoors) : Doors(InDoors) { Start(true); }

		virtual void Paint(FHataPaint& Paint) override
		{
			const float Outer = Paint.Alpha;
			Dim(Paint, 0.9f);
			Paint.Text(TEXT("往哪边走"), Paint.W * 0.5f, 82.0f, 62.0f, EHataFont::Brush, Paper, EHataAlign::Centre);
			const int32 Number = Doors.Num();
			const float Wide = 292.0f, High = 540.0f, Gap = FMath::Min(120.0f, (Paint.W - 200.0f - Number * Wide) / FMath::Max(1, Number));
			const float Left = (Paint.W - Number * Wide - (Number - 1) * Gap) * 0.5f, Top = 196.0f + FMath::Max(0.0f, (Paint.H - 1000.0f) * 0.4f);
			// The tags hang from one rope.
			const float RopeY = Top - 52.0f;
			TArray<FVector2f> Rope;
			for (int32 I = 0; I <= 24; ++I)
			{
				const float Part = I / 24.0f;
				Rope.Add(FVector2f(FMath::Lerp(Left - 130.0f, Left + Number * Wide + (Number - 1) * Gap + 130.0f, Part), RopeY - 14.0f + 56.0f * Part * (1.0f - Part)));
			}
			Paint.Lines(Rope, Hex(0x0C0A09), 8.0f);
			Paint.Lines(Rope, Hex(0x8C7350), 4.5f);
			for (int32 I = 0; I < Number; ++I)
			{
				const float Enter = HataEase::Out((Age - 0.05f - I * 0.08f) / 0.40f);
				Paint.Alpha = Outer * Enter;
				// Freshly hung tags still swing a little.
				const float Swing = FMath::Sin(Age * 5.0f + I * 1.7f) * 9.0f * FMath::Exp(-Age * 1.5f);
				PaintDoor(Paint, I, Left + I * (Wide + Gap) + Swing, Top - 50.0f * (1.0f - Enter) + 14.0f * Raised(I), Wide, High, RopeY, FMath::Min(84.0f, Gap - 26.0f));
			}
			Paint.Alpha = Outer;
			const float Low = FMath::Min(Top + High + 202.0f, Paint.H - 40.0f);
			PaintLeave(Paint, TEXT("先留在这里"), Low);
			const FHint Take[] = {{EHataUiAct::Confirm, TEXT("上路")}, {EHataUiAct::Cancel, TEXT("留下")}};
			Hints(Paint, *Ui, Take, Paint.W * 0.5f + 650.0f, Low, 21.0f, EHataAlign::Right, false, 0.9f);
		}

	protected:
		virtual int32 Count() const override { return Doors.Num(); }

	private:
		// A list of men breaks after a comma, never inside of a name.
		static FString Unbroken(FHataPaint& Paint, const FString& Words, float Size, float Wide)
		{
			TArray<FString> Parts;
			Words.ParseIntoArray(Parts, TEXT("、"));
			FString Out, Line;
			for (int32 I = 0; I < Parts.Num(); ++I)
			{
				const FString Part = Parts[I] + (I + 1 < Parts.Num() ? TEXT("、") : TEXT(""));
				if (!Line.IsEmpty() && Paint.Width(Line + Part, Size, EHataFont::Bold) > Wide)
				{
					Out += Line + TEXT("\n");
					Line.Reset();
				}
				Line += Part;
			}
			return Out + Line;
		}

		void PaintDoor(FHataPaint& Paint, int32 I, float X, float Y, float Wide, float High, float RopeY, float Wider)
		{
			const FHataDoor& Door = Doors[I];
			const float T = Paint.TextScale, Up = Raised(I), Middle = X + Wide * 0.5f;
			const FLinearColor Burnt = Hex(0x140B06);
			Paint.Lines({FVector2f(Middle, RopeY - 4.0f), FVector2f(Middle, Y + 44.0f)}, Hex(0x8C7350), 4.0f);
			if (Up > 0.0f)
			{
				Paint.Image(TEXT("Wash"), X - 80.0f, Y - 50.0f, Wide + 160.0f, High + 100.0f, Thin(Hex(0xF3DFA8), 0.26f * Up));
			}
			const float Light = FMath::Lerp(0.90f, 1.0f, Up);         // the others hang in the shade, but what is burnt into them can be read
			Paint.Image(TEXT("Tag"), X, Y, Wide, High, FLinearColor(Light, Light, Light, 1.0f));

			Paint.Disc(Middle, Y + 122.0f, 43.0f, Burnt);
			Paint.Icon(RoomPicture(Door.Kind), Middle, Y + 122.0f, 58.0f, Door.Kind == hata::RoomKind::Boss || Door.Kind == hata::RoomKind::Elite ? CinnabarBright : Paper);
			Paint.Text(Door.Word.IsEmpty() ? FString(RoomWord(Door.Kind)) : Door.Word, Middle, Y + 188.0f, 23.0f, EHataFont::Bold, Burnt, EHataAlign::Centre);
			const int32 Letters = FMath::Max(1, Door.Name.Len());
			const float Size = FMath::Min(68.0f, 290.0f / (Letters * 1.08f)), NameHigh = Letters * Size * 1.08f;
			Paint.Column(Door.Name, Door.Risk.IsEmpty() ? Middle : Middle - 34.0f, Y + 212.0f + (298.0f - NameHigh) * 0.5f, Size, EHataFont::Brush, Burnt, 1.08f);
			if (!Door.Risk.IsEmpty())
			{
				// A warning is pasted over the wood beside the name, from top to bottom like every notice.
				const float Letter = FMath::Min(32.0f, 262.0f / (Door.Risk.Len() * 1.14f)), StripWide = Letter + 26.0f, StripHigh = Door.Risk.Len() * Letter * 1.14f + 34.0f;
				const float StripX = X + Wide - 44.0f - StripWide, StripY = Y + 214.0f;
				Paint.Fill(StripX + 3.0f, StripY + 5.0f, StripWide, StripHigh, Hex(0x140B06, 0.45f));
				Paint.Fill(StripX, StripY, StripWide, StripHigh, FLinearColor(Cinnabar.R * Light, Cinnabar.G * Light, Cinnabar.B * Light, 1.0f));
				Paint.Round(StripX + 4.0f, StripY + 4.0f, StripWide - 8.0f, StripHigh - 8.0f, 0.0f, FLinearColor::Transparent, Thin(Paper, 0.75f), 1.6f);
				Paint.Column(Door.Risk, StripX + StripWide * 0.5f, StripY + 19.0f, Letter, EHataFont::Bold, Paper, 1.14f);
			}

			// What is to be had there and who is in the way, on a slip of paper tied below.
			struct FWords { FString Text; float Size; FLinearColor Colour; FString Lines; };
			TArray<FWords, TInlineAllocator<4>> Slip;
			if (!Door.Reward.IsEmpty()) { Slip.Add({Door.Reward, 23.0f, Ink}); }
			if (!Door.Risk.IsEmpty()) { Slip.Add({TEXT("打赢了，恩赐更好"), 21.0f, Cinnabar}); }
			if (!Door.Orders.IsEmpty()) { Slip.Add({Door.Orders, 21.0f, Hex(0x7A1D10)}); }
			if (!Door.Behind.IsEmpty()) { Slip.Add({TEXT("守着：") + Door.Behind, 21.0f, InkSoft}); }
			if (!Slip.IsEmpty())
			{
				const float SlipWide = Wide + Wider, TextWide = SlipWide - 48.0f, Between = 7.0f;
				float Grow = T, TextHigh = 0.0f;
				for (;; Grow -= 0.05f)                             // large letters give way before the slip runs into the last row
				{
					TextHigh = Between * (Slip.Num() - 1);
					for (FWords& Words : Slip)
					{
						Words.Lines = Unbroken(Paint, Words.Text, Words.Size * Grow, TextWide);
						TextHigh += Paint.Wrap(Words.Lines, Words.Size * Grow, EHataFont::Bold, TextWide).Num() * Words.Size * Grow * 1.35f;
					}
					if (TextHigh <= 142.0f || Grow < 0.8f) { break; }
				}
				const float SlipY = Y + High - 10.0f;
				Paint.Image(TEXT("Letter"), Middle - SlipWide * 0.5f, SlipY, SlipWide, TextHigh + 34.0f, FLinearColor(Light, Light, Light, 1.0f));
				float At = SlipY + 17.0f;
				for (const FWords& Words : Slip)
				{
					At += Paint.Block(Words.Lines, Middle - TextWide * 0.5f, At, TextWide, Words.Size * Grow, EHataFont::Bold, Words.Colour, 1.35f, EHataAlign::Centre) + Between;
				}
			}
			if (Up > 0.0f)
			{
				const float SealSize = 58.0f * FMath::Lerp(1.5f, 1.0f, Up);
				Paint.Icon(TEXT("Seal"), X + 40.0f, Y + High - 60.0f, SealSize, Thin(Cinnabar, Up));
				Paint.Text(TEXT("去"), X + 40.0f, Y + High - 60.0f, SealSize * 0.66f, EHataFont::Bold, Thin(Paper, Up), EHataAlign::Centre);
			}
			Paint.Zone(I, X, Y, Wide, High + 80.0f);
		}

		TArray<FHataDoor> Doors;
	};

	// ---- Chapters ---------------------------------------------------------------------------------------------------------------

	// At the ferry, once there is more than one way to go: a sheet of the register for each chapter.
	class FChapterScreen final : public FChoiceScreen
	{
	public:
		explicit FChapterScreen(const TArray<FHataDoor>& InPages) : Pages(InPages) { Start(true); }

		virtual void Paint(FHataPaint& Paint) override
		{
			const float Outer = Paint.Alpha;
			Dim(Paint, 1.0f);
			Paint.Text(TEXT("走哪一段路"), Paint.W * 0.5f, 82.0f, 62.0f, EHataFont::Brush, Paper, EHataAlign::Centre);
			const int32 Number = Pages.Num();
			const float Gap = Number > 3 ? 28.0f : 64.0f, High = 690.0f;
			const float Wide = FMath::Min(372.0f, (Paint.W - 160.0f - Gap * (Number - 1)) / FMath::Max(1, Number));
			const float Left = (Paint.W - Number * Wide - (Number - 1) * Gap) * 0.5f, Top = 152.0f + FMath::Max(0.0f, (Paint.H - 1000.0f) * 0.5f);
			for (int32 I = 0; I < Number; ++I)
			{
				const float Enter = HataEase::Out((Age - 0.06f - I * 0.07f) / 0.35f);
				Paint.Alpha = Outer * Enter;
				PaintPage(Paint, I, Left + I * (Wide + Gap), Top + 40.0f * (1.0f - Enter) - 14.0f * Raised(I), Wide, High);
			}
			Paint.Alpha = Outer;
			const float Low = Top + High + 56.0f;
			PaintLeave(Paint, TEXT("先留在这里"), Low);
			const FHint Take[] = {{EHataUiAct::Confirm, TEXT("上路")}, {EHataUiAct::Cancel, TEXT("留下")}};
			Hints(Paint, *Ui, Take, Paint.W * 0.5f + 650.0f, Low, 21.0f, EHataAlign::Right, false, 0.9f);
		}

	protected:
		virtual int32 Count() const override { return Pages.Num(); }

	private:
		void PaintPage(FHataPaint& Paint, int32 I, float X, float Y, float Wide, float High)
		{
			const FHataDoor& Page = Pages[I];
			const float T = Paint.TextScale, Up = Raised(I), Middle = X + Wide * 0.5f, Before = Paint.Alpha;
			if (Up > 0.0f)
			{
				Paint.Image(TEXT("Wash"), X - 80.0f, Y - 56.0f, Wide + 160.0f, High + 112.0f, Thin(Hex(0xF3DFA8), 0.24f * Up));
			}
			const float Light = FMath::Lerp(0.55f, 1.0f, Up);
			Paint.Image(TEXT("Letter"), X, Y, Wide, High, FLinearColor(Light, Light, Light, 1.0f));
			for (int32 Side = -1; Side <= 1; Side += 2)             // the lines of the register, one on each side of the name
			{
				Paint.Fill(Middle + Side * 62.0f - 0.8f, Y + 92.0f, 1.6f, 338.0f, Hex(0x7A3B2E, 0.42f));
			}
			Paint.Text(Page.Word, Middle, Y + 58.0f, 24.0f, EHataFont::Bold, InkSoft, EHataAlign::Centre);
			const int32 Letters = FMath::Max(1, Page.Name.Len());
			const float Size = FMath::Min(82.0f, 326.0f / (Letters * 1.08f)), NameHigh = Letters * Size * 1.08f;
			Paint.Column(Page.Name, Middle, Y + 98.0f + (326.0f - NameHigh) * 0.5f, Size, EHataFont::Brush, Ink, 1.08f);
			Paint.Part(TEXT("Line"), X + 44.0f, Y + 442.0f, Wide - 88.0f, 16.0f, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), Thin(Ink, 0.7f));
			const float TextWide = Wide - 76.0f;
			const float WordsSize = FitSize(Paint, Page.Reward, 25.0f * T, EHataFont::Bold, TextWide, 112.0f, 1.45f);
			Paint.Block(Page.Reward, Middle - TextWide * 0.5f, Y + 478.0f, TextWide, WordsSize, EHataFont::Bold, Ink, 1.45f, EHataAlign::Centre);
			if (Page.bDone)
			{
				Paint.Icon(TEXT("Seal"), X + Wide - 74.0f, Y + High - 72.0f, 66.0f, Thin(Cinnabar, 0.9f), -0.08f);
				Paint.Text(TEXT("了"), X + Wide - 74.0f, Y + High - 72.0f, 42.0f, EHataFont::Bold, Paper, EHataAlign::Centre);
			}
			const float StateSize = FitSize(Paint, Page.Behind, 21.0f * T, EHataFont::Bold, TextWide, 34.0f * T, 1.4f);
			Paint.Text(Page.Behind, Page.bDone ? X + Wide * 0.5f - 34.0f : Middle, Y + High - 70.0f, StateSize, EHataFont::Bold, InkSoft, EHataAlign::Centre);
			if (Up > 0.0f)
			{
				Paint.Part(TEXT("Stroke"), Middle - 80.0f * Up, Y + High - 16.0f, 160.0f * Up, 26.0f, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), Cinnabar);
			}
			Paint.Alpha = Before;
			Paint.Zone(I, X, Y, Wide, High);
		}

		TArray<FHataDoor> Pages;
	};
}

TSharedRef<FHataScreen> MakeCardScreen(const TArray<FHataCard>& Cards, int32 Coins, bool bMayLeave) { return MakeShared<FCardScreen>(Cards, Coins, bMayLeave); }
TSharedRef<FHataScreen> MakeStartScreen(const TArray<FHataCard>& Cards, bool bMayLeave) { return MakeShared<FCardScreen>(Cards, 0, bMayLeave, true); }
TSharedRef<FHataScreen> MakeDoorScreen(const TArray<FHataDoor>& Doors) { return MakeShared<FDoorScreen>(Doors); }
TSharedRef<FHataScreen> MakeChapterScreen(const TArray<FHataDoor>& Chapters) { return MakeShared<FChapterScreen>(Chapters); }
}
