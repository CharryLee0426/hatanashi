// The title and the pause screen.
#include "HataArena.h"
#include "HataSession.h"
#include "HataUi.h"
#include "HataUiSigns.h"

namespace HataUi
{
using namespace HataColour;
using namespace HataUiParts;

namespace
{
	// ---- Title ------------------------------------------------------------------------------------------------------------------

	class FTitleScreen final : public FHataScreen
	{
	public:
		FTitleScreen(bool bInHasSave, const FString& InProblem, const FString& InRecord) : bHasSave(bInHasSave), Problem(InProblem), Record(InRecord)
		{
			if (bHasSave)
			{
				Rows.Add({EItem::Continue, TEXT("继续")});
			}
			Rows.Add({EItem::Start, bHasSave ? TEXT("从头开始") : TEXT("开始")});
			Rows.Add({EItem::Options, TEXT("设置")});
			Rows.Add({EItem::Credits, TEXT("致谢")});
			Rows.Add({EItem::Quit, TEXT("离开")});
		}

		virtual bool HidesWorld() const override { return true; }
		virtual int32 FirstChoice() const override { return static_cast<int32>(bHasSave ? EHataTitle::Continue : EHataTitle::NewGame); }
		virtual void Tick(float Seconds) override
		{
			Options.Tick(Seconds);
			Credits.Tick(Seconds);
			Ask.Age += Seconds;
		}

		virtual void Press(EHataKey Key, bool) override
		{
			if (Options.bOpen)
			{
				Options.Press(Key, *Ui);
				return;
			}
			if (Credits.bOpen)
			{
				Credits.Press(Key, *Ui);
				return;
			}
			if (Ask.bOpen)
			{
				Answered(Ask.Press(Key));
				return;
			}
			switch (Key)
			{
			case EHataKey::Up: case EHataKey::Left: Focus = (Focus + Rows.Num() - 1) % Rows.Num(); break;
			case EHataKey::Down: case EHataKey::Right: Focus = (Focus + 1) % Rows.Num(); break;
			case EHataKey::Confirm: Confirm(); break;
			default: break;
			}
		}
		virtual void Hover(int32 Zone) override
		{
			if (Options.bOpen) { Options.Hover(Zone); }
			else if (Credits.bOpen) { return; }
			else if (Ask.bOpen) { Ask.Hover(Zone); }
			else if (Rows.IsValidIndex(Zone)) { Focus = Zone; }
		}
		virtual void Click(int32 Zone) override
		{
			if (Options.bOpen) { Options.Click(Zone, *Ui); }
			else if (Credits.bOpen) { Credits.Click(Zone, *Ui); }
			else if (Ask.bOpen) { Answered(Ask.Click(Zone)); }
			else if (Rows.IsValidIndex(Zone)) { Focus = Zone; Confirm(); }
		}
		virtual void Drag(int32 Zone, float Part) override { if (Options.bOpen) { Options.Drag(Zone, Part); } }
		virtual void Wheel(float Delta) override { if (Credits.bOpen) { Credits.Wheel(Delta); } }

		virtual void Paint(FHataPaint& Paint) override
		{
			const float Outer = Paint.Alpha;
			Paint.Fill(-2.0f, -2.0f, Paint.W + 4.0f, Paint.H + 4.0f, Ink);
			// The picture covers the screen whatever its shape, and breathes very slowly.
			const float Aspect = 3440.0f / 1440.0f, Grow = 1.0f + 0.022f * (1.0f - FMath::Exp(-Age * 0.06f));
			const float High = FMath::Max(Paint.H, Paint.W / Aspect) * Grow, Wide = High * Aspect;
			Paint.Alpha = Outer * HataEase::In(Age, 0.0f, 0.9f);
			Paint.Image(TEXT("Title"), (Paint.W - Wide) * 0.5f, (Paint.H - High) * 0.6f, Wide, High, FLinearColor::White);

			const float Left = Paint.W * 0.5f - FMath::Min(Paint.W * 0.5f - 120.0f, Paint.H * 1.02f);
			Paint.Alpha = Outer * HataEase::In(Age, 0.45f, 0.9f);
			const float LogoHigh = 570.0f, LogoWide = LogoHigh * 0.5f;
			Paint.Image(TEXT("Logo"), Left - 34.0f, 46.0f, LogoWide, LogoHigh, Ink);
			Paint.Icon(TEXT("SealTitle"), Left + LogoWide + 4.0f, 46.0f + LogoHigh - 108.0f, 84.0f, Cinnabar, 0.04f);

			const float Top = 46.0f + LogoHigh + 52.0f;
			for (int32 I = 0; I < Rows.Num(); ++I)
			{
				Paint.Alpha = Outer * HataEase::In(Age, 0.8f + I * 0.08f, 0.5f);
				MenuRow(Paint, I, Rows[I].Word, Left + 6.0f, Top + I * 63.0f, 420.0f, 35.0f, I == Focus, true);
			}
			if (!Record.IsEmpty())
			{
				Paint.Alpha = Outer * HataEase::In(Age, 1.1f, 0.9f);
				PaintRecord(Paint, Left + 500.0f, 14.0f * (1.0f - HataEase::Out((Age - 1.1f) / 0.9f)));
			}
			Paint.Alpha = Outer;
			if (!Problem.IsEmpty())
			{
				const float SlipWide = 760.0f, TextWide = SlipWide - 110.0f, Size = 23.0f * Paint.TextScale;
				const float TextHigh = Paint.Wrap(Problem, Size, EHataFont::Bold, TextWide).Num() * Size * 1.5f;
				const float X = Paint.W - FMath::Max(60.0f, Left - 40.0f) - SlipWide;
				Paint.Image(TEXT("Letter"), X, 50.0f, SlipWide, TextHigh + 106.0f, FLinearColor::White);
				Paint.Text(TEXT("留意"), X + 54.0f, 92.0f, 31.0f, EHataFont::Brush, Cinnabar);
				Paint.Block(Problem, X + 54.0f, 116.0f, TextWide, Size, EHataFont::Bold, Ink, 1.5f);
			}
			const FHint List[] = {{EHataUiAct::Confirm, TEXT("选定")}};
			Hints(Paint, *Ui, List, Paint.W * 0.5f + FMath::Min(Paint.W * 0.5f - 70.0f, Paint.H * 1.02f), Paint.H - 46.0f, 21.0f, EHataAlign::Right, false, 0.9f);
			Options.Paint(Paint, *Ui);
			Credits.Paint(Paint, *Ui);
			Ask.Paint(Paint, *Ui);
		}

		FHataOptions Options;                    // reached by the picture tour through keys only

	private:
		enum class EItem : uint8 { Continue, Start, Options, Credits, Quit };
		struct FRow { EItem Item; const TCHAR* Word; };

		// What his first way through has taken: a page of the register, read from right to left, a column for each chapter. All of it is counted by the core.
		void PaintRecord(FHataPaint& Paint, float X, float Down) const
		{
			const UHataSession* Session = Ui->Session();
			if (!Session) { return; }
			const hata::ClearRecord Whole = hata::FirstClear(Session->Content(), Session->Profile());
			const auto Lasted = [](double Seconds)
			{
				const int32 Minutes = FMath::Max(1, FMath::RoundToInt32(Seconds / 60.0));
				return Minutes >= 60 ? FString::Printf(TEXT("%d 小时 %d 分"), Minutes / 60, Minutes % 60) : FString::Printf(TEXT("%d 分"), Minutes);
			};
			const int32 Number = static_cast<int32>(Whole.chapters.size());
			constexpr float Column = 110.0f, Head = 96.0f, High = 292.0f;
			const float Wide = Head + Number * Column + 52.0f, Y = Paint.H - High - 22.0f + Down, Right = X + Wide - 26.0f, Low = Y + High - 48.0f;
			Paint.Image(TEXT("Letter"), X, Y, Wide, High, FLinearColor::White);
			Paint.Column(TEXT("头一回走完"), Right - 38.0f, Y + 24.0f, 35.0f, EHataFont::Brush, Ink, 1.12f);
			for (int32 I = 0; I < Number; ++I)
			{
				const hata::ClearRecord::Chapter& One = Whole.chapters[static_cast<size_t>(I)];
				const hata::ChapterDef* Def = Session->FindChapter(One.id);
				const float Middle = Right - Head - (I + 0.5f) * Column;
				Paint.Fill(Middle + Column * 0.5f - 1.0f, Y + 26.0f, 1.6f, Low - Y - 44.0f, Thin(Cinnabar, 0.55f));
				Paint.Column(Def ? HataUnits::ToText(Def->name) : FString(), Middle, Y + 30.0f, 26.0f, EHataFont::Bold, Ink, 1.10f);
				Paint.Text(Lasted(One.seconds), Middle, Y + 168.0f, FMath::Min(19.0f, 19.0f * (Column - 10.0f) / FMath::Max(1.0f, Paint.Width(Lasted(One.seconds), 19.0f, EHataFont::Bold))), EHataFont::Bold, Ink, EHataAlign::Centre);
				Paint.Text(One.fails > 0 ? FString::Printf(TEXT("倒下 %d 回"), One.fails) : FString(TEXT("没倒下过")), Middle, Y + 196.0f, 18.0f, EHataFont::Bold, One.fails > 0 ? Cinnabar : InkSoft, EHataAlign::Centre);
			}
			Paint.Fill(X + 26.0f, Low - 18.0f, Wide - 52.0f, 1.6f, Thin(Cinnabar, 0.55f));
			const FString All = FString::Printf(TEXT("一共 %s　倒下 %d 回%s"), *Lasted(Whole.seconds), Whole.fails, Whole.byProgram ? TEXT("　程序走的") : TEXT(""));
			Paint.Text(All, X + 40.0f, Low + 5.0f, 22.0f, EHataFont::Bold, Ink);
			Paint.Icon(TEXT("Seal"), Right - 38.0f, Low + 5.0f, 46.0f, Cinnabar, -0.05f);
			Paint.Text(TEXT("毕"), Right - 38.0f, Low + 5.0f, 31.0f, EHataFont::Brush, Paper, EHataAlign::Centre);
		}
		void Finish(EHataTitle Choice)
		{
			Ui->History.Reset();                 // what was said in another game does not belong into the record of this one
			Ui->Cue(TEXT("confirm"));
			Ui->Answer(static_cast<int32>(Choice));
		}
		void Confirm()
		{
			if (!Settled(0.35f))
			{
				return;
			}
			switch (Rows[Focus].Item)
			{
			case EItem::Continue: Finish(EHataTitle::Continue); break;
			case EItem::Start:
				if (!bHasSave)
				{
					Finish(EHataTitle::NewGame);
					return;
				}
				Ask.Open(TEXT("从头开始？"), TEXT("身份、线索和走过的路都从头来过。"), TEXT("从头开始"), TEXT("算了"));
				break;
			case EItem::Options: Options.Open(); break;
			case EItem::Credits: Credits.Open(); break;
			case EItem::Quit: Finish(EHataTitle::QuitGame); break;
			}
		}
		void Answered(int32 Answer)
		{
			if (Answer > 0)
			{
				Finish(EHataTitle::NewGame);
			}
		}

		bool bHasSave = false;
		FString Problem, Record;
		TArray<FRow, TInlineAllocator<5>> Rows;
		FHataCredits Credits;
		FHataAsk Ask;
		int32 Focus = 0;
	};

	// ---- Pause -------------------------------------------------------------------------------------------------------------------

	class FPauseScreen final : public FHataScreen
	{
	public:
		virtual int32 FirstChoice() const override { return static_cast<int32>(EHataPause::Resume); }
		virtual void Tick(float Seconds) override
		{
			if (Rows.IsEmpty())
			{
				Rows = {{EItem::Resume, TEXT("继续")}, {EItem::Controls, TEXT("操作")}, {EItem::Signs, TEXT("记号")}, {EItem::Boons, TEXT("恩赐")}, {EItem::Options, TEXT("设置")}};
				if (Ui->Facts().bRunActive)
				{
					Rows.Add({EItem::Abandon, TEXT("放弃这一趟")});
				}
				Rows.Add({EItem::Title, TEXT("回到标题")});
				Rows.Add({EItem::Quit, TEXT("退出游戏")});
			}
			Options.Tick(Seconds);
			Ask.Age += Seconds;
		}

		virtual void Press(EHataKey Key, bool) override
		{
			if (Rows.IsEmpty())
			{
				Tick(0.0f);
			}
			if (Options.bOpen)
			{
				Options.Press(Key, *Ui);
				return;
			}
			if (Ask.bOpen)
			{
				Answered(Ask.Press(Key));
				return;
			}
			switch (Key)
			{
			case EHataKey::Up: Turn(-1); break;
			case EHataKey::Down: Turn(1); break;
			case EHataKey::Left: case EHataKey::PageUp: Scroll -= 200.0f; break;
			case EHataKey::Right: case EHataKey::PageDown: Scroll += 200.0f; break;
			case EHataKey::Confirm: Confirm(); break;
			case EHataKey::Cancel: if (Settled(0.15f)) { Finish(EHataPause::Resume); } break;
			default: break;
			}
		}
		virtual void Hover(int32 Zone) override
		{
			if (Options.bOpen) { Options.Hover(Zone); }
			else if (Ask.bOpen) { Ask.Hover(Zone); }
			else if (Rows.IsValidIndex(Zone)) { Turn(Zone - Focus); }
		}
		virtual void Click(int32 Zone) override
		{
			if (Options.bOpen) { Options.Click(Zone, *Ui); }
			else if (Ask.bOpen) { Answered(Ask.Click(Zone)); }
			else if (Rows.IsValidIndex(Zone)) { Turn(Zone - Focus); Confirm(); }
		}
		virtual void Drag(int32 Zone, float Part) override { if (Options.bOpen) { Options.Drag(Zone, Part); } }
		virtual void Wheel(float Delta) override { Scroll -= Delta * 80.0f; }

		virtual void Paint(FHataPaint& Paint) override
		{
			if (Rows.IsEmpty())
			{
				return;
			}
			Dim(Paint, 0.95f);
			const float Wide = 1470.0f, High = 800.0f, X = (Paint.W - Wide) * 0.5f, Y = (Paint.H - High) * 0.5f - 18.0f;
			Panel(Paint, X, Y, Wide, High);
			Paint.Text(TEXT("歇口气"), X + 70.0f, Y + 84.0f, 62.0f, EHataFont::Brush, Paper);
			for (int32 I = 0; I < Rows.Num(); ++I)
			{
				MenuRow(Paint, I, Rows[I].Word, X + 72.0f, Y + 186.0f + I * 64.0f + (Rows[I].Item >= EItem::Abandon ? 26.0f : 0.0f), 300.0f, 31.0f, I == Focus, false);
			}
			// The right half shows what the chosen row is about, so that nothing has to be opened just to look.
			const float Left = X + 420.0f, Room = Wide - 420.0f - 60.0f;
			Paint.Fill(X + 378.0f, Y + 52.0f, 1.5f, High - 104.0f, Thin(PaperDim, 0.30f));
			switch (Rows[Focus].Item)
			{
			case EItem::Resume: PaintNow(Paint, Left, Y + 56.0f, Room); break;
			case EItem::Controls: PaintControls(Paint, Left, Y + 56.0f, Room); break;
			case EItem::Signs: HataSigns::PaintPage(Paint, Ui->Session() ? HataSigns::Known(Ui->Session()->Profile()) : 0, Ui->Facts().Rank, Left, Y + 56.0f, Room, High - 112.0f, Scroll); break;
			case EItem::Boons: PaintBoons(Paint, Left, Y + 56.0f, Room, High - 112.0f); break;
			case EItem::Options: PaintWords(Paint, Left, Y + 56.0f, Room, TEXT("设置"), TEXT("音量、镜头灵敏度、文字大小、画质、分辨率和帧率。")); break;
			case EItem::Abandon: PaintWords(Paint, Left, Y + 56.0f, Room, TEXT("放弃这一趟"), TEXT("回到渡口。恩赐和文钱不会留下，身份、线索和听过的话都在。")); break;
			case EItem::Title: PaintWords(Paint, Left, Y + 56.0f, Room, TEXT("回到标题"), Leaving()); break;
			case EItem::Quit: PaintWords(Paint, Left, Y + 56.0f, Room, TEXT("退出游戏"), Leaving()); break;
			}
			const FHint List[] = {{EHataUiAct::Confirm, TEXT("选定")}, {EHataUiAct::Cancel, TEXT("继续")}};
			Hints(Paint, *Ui, List, Paint.W * 0.5f, FMath::Min(Y + High + 42.0f, Paint.H - 30.0f), 21.0f, EHataAlign::Centre, false);
			Options.Paint(Paint, *Ui);
			Ask.Paint(Paint, *Ui);
		}

	private:
		enum class EItem : uint8 { Resume, Controls, Signs, Boons, Options, Abandon, Title, Quit };
		struct FRow { EItem Item; const TCHAR* Word; };

		void Turn(int32 By)
		{
			if (By != 0)
			{
				Focus = (Focus + By + Rows.Num()) % Rows.Num();
				Scroll = 0.0f;
			}
		}
		void Finish(EHataPause Choice)
		{
			Ui->Cue(TEXT("confirm"));
			Ui->Answer(static_cast<int32>(Choice));
		}
		void Confirm()
		{
			if (!Settled(0.2f))
			{
				return;
			}
			switch (Rows[Focus].Item)
			{
			case EItem::Resume: Finish(EHataPause::Resume); break;
			case EItem::Options: Options.Open(); break;
			case EItem::Abandon: Ask.Open(TEXT("放弃这一趟？"), TEXT("恩赐和文钱不会留下。"), TEXT("回到渡口"), TEXT("接着走")); break;
			case EItem::Title: Ask.Open(TEXT("回到标题？"), WhatStays(), TEXT("回到标题"), TEXT("接着走")); break;
			case EItem::Quit: Ask.Open(TEXT("退出游戏？"), WhatStays(), TEXT("退出"), TEXT("接着走")); break;
			default: break;
			}
		}
		void Answered(int32 Answer)
		{
			if (Answer > 0)
			{
				const EItem Item = Rows[Focus].Item;
				Finish(Item == EItem::Abandon ? EHataPause::AbandonRun : Item == EItem::Title ? EHataPause::QuitToTitle : EHataPause::QuitGame);
			}
		}

		// What somebody who stops now finds again. A fight starts over with everybody in it, but he keeps the health he has left.
		FString WhatStays() const
		{
			const UHataSession* Session = Ui->Session();
			if (Session && !Session->WriteProblem().IsEmpty())
			{
				return Session->WriteProblem() + TEXT("现在离开，会丢掉上次存好以后的进度。");
			}
			const bool bFight = Ui->Arena() && Ui->Arena()->World() && Ui->Arena()->LivingEnemies() > 0;
			return bFight ? TEXT("进度会存好。这一场要从头打，血量按现在的算。") : TEXT("进度会存好。");
		}
		FString Leaving() const
		{
			const UHataSession* Session = Ui->Session();
			return Session && !Session->WriteProblem().IsEmpty() ? WhatStays() : TEXT("先停在这里。") + WhatStays() + TEXT("下次从“继续”接着走。");
		}

		static void Head(FHataPaint& Paint, float X, float Y, const FString& Words, float Size = 42.0f)
		{
			Paint.Text(Words, X, Y + 22.0f, Size, EHataFont::Brush, Paper);
		}

		static void PaintWords(FHataPaint& Paint, float X, float Y, float Wide, const TCHAR* Title, const FString& Text)
		{
			Head(Paint, X, Y, Title);
			Paint.Block(Text, X, Y + 72.0f, Wide * 0.86f, 26.0f * Paint.TextScale, EHataFont::Body, PaperDim);
		}

		void PaintNow(FHataPaint& Paint, float X, float Y, float Wide)
		{
			const FHataFacts& Facts = Ui->Facts();
			const float T = Paint.TextScale;
			Head(Paint, X, Y, Facts.ChapterName.IsEmpty() ? FString(TEXT("此刻")) : Facts.ChapterName);
			TArray<TPair<const TCHAR*, FString>, TInlineAllocator<6>> Lines;
			Lines.Add({TEXT("身份"), Facts.RankName});
			if (Facts.Depth > 0)
			{
				Lines.Add({TEXT("在哪里"), FString::Printf(TEXT("%s　第 %d 处，共 %d 处"), *Ui->RoomTitle(), Facts.Depth, FMath::Max(Facts.Depth, Facts.DepthMax))});
				Lines.Add({TEXT("文钱"), FString::Printf(TEXT("%d 文"), Facts.Coins)});
			}
			if (!Facts.Goal.IsEmpty())
			{
				Lines.Add({TEXT("要做的事"), Facts.Goal});
			}
			float At = Y + 84.0f;
			for (const TPair<const TCHAR*, FString>& Line : Lines)
			{
				Paint.Text(Line.Key, X, At + 20.0f, 22.0f * T, EHataFont::Bold, PaperDim);
				At += FMath::Max(44.0f, Paint.Block(Line.Value, X + 170.0f * T, At, Wide - 170.0f * T, 27.0f * T, EHataFont::Bold, Paper, 1.45f)) + 8.0f;
			}
			if (Facts.Boons.Num() > 0)
			{
				At += 24.0f;
				Paint.Text(TEXT("带着的恩赐"), X, At + 16.0f, 22.0f * T, EHataFont::Bold, PaperDim);
				At += 62.0f;
				float Across = X;
				for (const FHataBoonLine& Boon : Facts.Boons)
				{
					const float Need = 48.0f * T + Paint.Width(Boon.Name, 25.0f * T, EHataFont::Bold) + 34.0f;
					if (Across + Need > X + Wide && Across > X)
					{
						Across = X;
						At += 50.0f * T;
					}
					Paint.Icon(SchoolPicture(Boon.School), Across + 17.0f * T, At, 33.0f * T, RarityColour(Boon.Rarity, false));
					Paint.Text(Boon.Name, Across + 42.0f * T, At, 25.0f * T, EHataFont::Bold, Paper);
					Across += Need;
				}
			}
		}

		void PaintControls(FHataPaint& Paint, float X, float Y, float Wide)
		{
			struct FKeyLine { EHataUiAct Act; const TCHAR* Name; const TCHAR* Text; };
			const hata::Rank Rank = Ui->Facts().Rank;
			TArray<FKeyLine, TInlineAllocator<12>> Keys = {
				{EHataUiAct::Move, TEXT("移动"), TEXT("")}, {EHataUiAct::Look, TEXT("镜头"), TEXT("")},
				{EHataUiAct::Light, TEXT("轻攻击"), TEXT("快，连按成三段")}, {EHataUiAct::Thrust, TEXT("突刺"), TEXT("够得最远，但很窄")}, {EHataUiAct::Heavy, TEXT("重攻击"), TEXT("慢，最伤架势")},
				{EHataUiAct::Dodge, TEXT("闪避"), TEXT("闪开的一瞬打不着你")},
				{EHataUiAct::Guard, TEXT("格挡"), Rank >= hata::Rank::Samurai ? TEXT("看准时机就是弹刀") : TEXT("只防正面，费气力")}};
			if (Rank >= hata::Rank::Ashigaru)
			{
				Keys.Add({EHataUiAct::Brace, TEXT("架枪"), TEXT("按住，等冲锋撞上来")});
			}
			const hata::Fighter* Me = Ui->Arena() ? Ui->Arena()->PlayerState() : nullptr;
			if (Me && Me->def.canPlant)                  // the banner is his from a chapter on, not from a rank on
			{
				Keys.Add({EHataUiAct::Plant, TEXT("立旗"), TEXT("再按拔起，离远了按住弃旗")});
			}
			if (Me && Me->def.canOrder)
			{
				Keys.Append({{EHataUiAct::OrderVolley, TEXT("令·齐射"), TEXT("三个人各放一枪，躲着的打不着")}, {EHataUiAct::OrderCharge, TEXT("令·突击"), TEXT("两个人上去，一人拖住一个")},
					{EHataUiAct::OrderShield, TEXT("令·护卫"), TEXT("两个人举着竹束，挡在前头")}});
			}
			Keys.Append({{EHataUiAct::LockOn, TEXT("锁定"), TEXT("再按一次松开")}, {EHataUiAct::Interact, TEXT("交谈、拾取"), TEXT("")}, {EHataUiAct::Pause, TEXT("歇口气"), TEXT("")}});
			Head(Paint, X, Y, TEXT("操作"));
			const float T = FMath::Min(Paint.TextScale, 1.12f), Pitch = FMath::Min(56.0f, 560.0f / (Keys.Num() - 1)), Middle = X + 58.0f;      // as long as the eleven lines that a samurai has
			for (int32 I = 0; I < Keys.Num(); ++I)
			{
				const float RowY = Y + 96.0f + I * Pitch;
				const FKey Key = Ui->KeyFor(Keys[I].Act);
				const bool bWasd = Keys[I].Act == EHataUiAct::Move && Ui->Device() == EHataDevice::Keyboard;
				if (bWasd)
				{
					Paint.Text(TEXT("W A S D"), Middle, RowY, 23.0f, EHataFont::Bold, Paper, EHataAlign::Centre);
				}
				else
				{
					HataUiInput::DrawKey(Paint, Key, Ui->Device(), Middle - HataUiInput::KeyWidth(Paint, Key, Ui->Device(), 38.0f) * 0.5f, RowY, 38.0f, false);
				}
				const float NameWide = Paint.Text(Keys[I].Name, X + 126.0f, RowY, 25.0f * T, EHataFont::Bold, Paper);
				Paint.Text(Keys[I].Text, X + 126.0f + FMath::Max(NameWide + 16.0f, 96.0f * T), RowY, 20.0f * T, EHataFont::Body, PaperDim);
			}
			// The bars that he has himself. What his enemies show has a page of its own, "记号".
			const float Right = X + Wide * 0.55f, Long = Wide * 0.45f;
			Head(Paint, Right, Y, TEXT("自己的三条"));
			struct FBarLine { const TCHAR* Name; const TCHAR* Text; FLinearColor Colour; float Part; };
			const FBarLine Bars[] = {{TEXT("血"), TEXT("左下角红的那条。空了，这一趟就到头了。"), HataColour::Health, 0.72f},
				{TEXT("气力"), TEXT("红条底下绿的那条。出手、闪避、格挡都费气力，停手就慢慢回来。"), HataColour::Stamina, 0.48f},
				{TEXT("架势"), TEXT("挨打、硬挡，画面底下金的那条就涨。涨满了站不稳，一时动不了。敌人也有这一条。"), Posture, 0.60f}};
			for (int32 I = 0; I < 3; ++I)
			{
				const float RowY = Y + 106.0f + I * 168.0f;
				Paint.Text(Bars[I].Name, Right, RowY, 25.0f * T, EHataFont::Bold, Paper);
				Paint.Fill(Right + 84.0f, RowY - 7.0f, Long - 100.0f, 14.0f, Hex(0x0C0A09, 0.86f));
				Paint.Part(TEXT("Bar"), Right + 86.0f, RowY - 5.0f, (Long - 104.0f) * Bars[I].Part, 10.0f, FBox2f(FVector2f(0, 0), FVector2f(Bars[I].Part, 1)), Bars[I].Colour);
				Paint.Block(Bars[I].Text, Right, RowY + 26.0f, Long, 20.0f * T, EHataFont::Body, PaperDim, 1.45f);
			}
		}

		void PaintBoons(FHataPaint& Paint, float X, float Y, float Wide, float High)
		{
			const TArray<FHataBoonLine>& Boons = Ui->Facts().Boons;
			Head(Paint, X, Y, TEXT("恩赐"));
			if (Boons.IsEmpty())
			{
				Paint.Block(TEXT("还没有。打赢一场，就能择一份。"), X, Y + 72.0f, Wide, 26.0f * Paint.TextScale, EHataFont::Body, PaperDim);
				return;
			}
			const float T = Paint.TextScale, Size = 21.0f * T, TextX = X + 74.0f, TextWide = Wide - 74.0f - 30.0f, Top = Y + 74.0f, Space = High - 74.0f;
			TArray<float, TInlineAllocator<16>> Heights;
			float Total = 0.0f;
			for (const FHataBoonLine& Boon : Boons)
			{
				Heights.Add(38.0f * T + Paint.Wrap(Boon.Body, Size, EHataFont::Body, TextWide).Num() * Size * 1.45f + 20.0f);
				Total += Heights.Last();
			}
			Scroll = FMath::Clamp(Scroll, 0.0f, FMath::Max(0.0f, Total - Space));
			float At = Top - Scroll;
			for (int32 I = 0; I < Boons.Num(); ++I)
			{
				// Rows that would stick out are left away as a whole; the bar on the right shows that there is more.
				if (At >= Top - 2.0f && At + Heights[I] - 18.0f <= Top + Space)
				{
					const FLinearColor Colour = RarityColour(Boons[I].Rarity, false);
					Paint.Icon(SchoolPicture(Boons[I].School), X + 28.0f, At + 26.0f, 48.0f, Colour);
					const float NameWide = Paint.Text(Boons[I].Name, TextX, At + 16.0f, 26.0f * T, EHataFont::Bold, Paper);
					Paint.Text(Boons[I].School + TEXT("　") + RarityName(Boons[I].Rarity), TextX + NameWide + 18.0f, At + 18.0f, 19.0f * T, EHataFont::Bold, Colour);
					Paint.Block(Boons[I].Body, TextX, At + 36.0f * T, TextWide, Size, EHataFont::Body, PaperDim, 1.45f);
				}
				At += Heights[I];
			}
			if (Total > Space)
			{
				const float Thumb = Space * Space / Total;
				Paint.Text(FString::Printf(TEXT("共 %d 份，左右键翻看"), Boons.Num()), X + Wide - 24.0f, Y + 24.0f, 20.0f, EHataFont::Bold, PaperDim, EHataAlign::Right);
				Paint.Fill(X + Wide - 4.0f, Top, 3.0f, Space, Thin(PaperDim, 0.25f));
				Paint.Fill(X + Wide - 6.0f, Top + (Space - Thumb) * Scroll / (Total - Space), 7.0f, Thumb, PaperDim);
			}
		}

		TArray<FRow, TInlineAllocator<9>> Rows;
		FHataOptions Options;
		FHataAsk Ask;
		int32 Focus = 0;
		float Scroll = 0.0f;
	};
}

TSharedRef<FHataScreen> MakeTitleScreen(bool bHasSave, const FString& Problem, const FString& Record) { return MakeShared<FTitleScreen>(bHasSave, Problem, Record); }
TSharedRef<FHataScreen> MakePauseScreen() { return MakeShared<FPauseScreen>(); }
}
