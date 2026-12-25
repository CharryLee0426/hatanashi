// The options panel. What the engine keeps itself goes through UGameUserSettings, the strength of effects through UHataFxSettings, the rest
// through FHataUiSettings.
#include "HataUi.h"
#include "HataFxSettings.h"
#include "HataUiSettings.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"

namespace HataUi
{
using namespace HataColour;
using namespace HataUiParts;

namespace
{
	const float TextSteps[] = {0.9f, 1.0f, 1.15f, 1.3f};
	const TCHAR* const TextNames[] = {TEXT("小"), TEXT("标准"), TEXT("大"), TEXT("特大")};
	const TCHAR* const QualityNames[] = {TEXT("低"), TEXT("中"), TEXT("高"), TEXT("极高")};
	const float Limits[] = {30.0f, 60.0f, 90.0f, 120.0f, 0.0f};              // 0 = no limit

	UGameUserSettings* EngineOptions() { return GEngine ? GEngine->GetGameUserSettings() : nullptr; }

	template <int32 Number>
	int32 Nearest(const float (&Steps)[Number], float Value)
	{
		int32 Best = 0;
		for (int32 I = 1; I < Number; ++I) { if (FMath::Abs(Steps[I] - Value) < FMath::Abs(Steps[Best] - Value)) { Best = I; } }
		return Best;
	}

	float InTenths(float Value) { return FMath::Clamp(FMath::RoundToFloat(Value * 10.0f) / 10.0f, 0.0f, 1.0f); }

	int32 LimitIndex(float Limit) { return Limit <= 0.0f ? 4 : Nearest(Limits, Limit) % 4; }
}

float* FHataOptions::Strength(int32 Row)
{
	UHataFxSettings& Fx = UHataFxSettings::Get();
	switch (Row)
	{
	case Music: return &Fx.MusicVolume;
	case Shake: return &Fx.CameraShake;
	case Rumble: return &Fx.Rumble;
	case Flashes: return &Fx.Flashes;
	case Blood: return &Fx.Blood;
	default: return nullptr;
	}
}

void FHataOptions::Open()
{
	bOpen = true;
	Focus = 0;
	Age = 0.0f;
	ListSizes();
}

void FHataOptions::ListSizes()
{
	Sizes.Reset();
	const UGameUserSettings* Engine = EngineOptions();
	if (Engine && Engine->GetFullscreenMode() == EWindowMode::Fullscreen)
	{
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Sizes);
	}
	else
	{
		UKismetSystemLibrary::GetConvenientWindowedResolutions(Sizes);
	}
	if (Engine)
	{
		Sizes.AddUnique(Engine->GetScreenResolution());
	}
	Sizes.RemoveAll([](const FIntPoint& Size) { return Size.X < 1024 || Size.Y < 576; });
	Sizes.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
}

void FHataOptions::Close()
{
	if (ApplyIn >= 0.0f)
	{
		ApplyIn = 0.0f;
		Tick(0.01f);
	}
	FHataUiSettings::Set(FHataUiSettings::Get(), true);
	UHataFxSettings::Get().Save();
	bOpen = false;
}

void FHataOptions::Tick(float Seconds)
{
	Age += Seconds;
	// Changing the window or the quality takes a moment, so it waits until the player has stopped turning the knob.
	if (ApplyIn >= 0.0f && (ApplyIn -= Seconds) < 0.0f)
	{
		if (UGameUserSettings* Engine = EngineOptions())
		{
			Engine->ApplySettings(false);
		}
		ApplyIn = -1.0f;
	}
}

bool FHataOptions::Usable(int32 Row) const
{
	const UGameUserSettings* Engine = EngineOptions();
	const bool bEngine = Row >= Quality && Row <= VSync;
	// Without a border the window always has the size of the screen.
	return !bEngine || (Engine && (Row != Resolution || Engine->GetFullscreenMode() != EWindowMode::WindowedFullscreen));
}

FString FHataOptions::Value(int32 Row, float& OutPart) const
{
	const FHataUiSettings& Mine = FHataUiSettings::Get();
	const UGameUserSettings* Engine = EngineOptions();
	OutPart = -1.0f;
	if (const float* Share = Strength(Row))
	{
		OutPart = FMath::Clamp(*Share, 0.0f, 1.0f);
		return OutPart > 0.0f ? FString::Printf(TEXT("%d"), FMath::RoundToInt32(OutPart * 100.0f)) : FString(TEXT("关"));
	}
	switch (Row)
	{
	case Volume: OutPart = Mine.Volume; return FString::Printf(TEXT("%d"), FMath::RoundToInt32(Mine.Volume * 100.0f));
	case LookSpeed: OutPart = (Mine.LookSpeed - 0.2f) / 2.8f; return FString::Printf(TEXT("%.1f"), Mine.LookSpeed);
	case Invert: return Mine.bInvertLook ? TEXT("开") : TEXT("关");
	case TextSize: return TextNames[Nearest(TextSteps, Mine.TextScale)];
	case Hints: return Mine.bKeyHints ? TEXT("显示") : TEXT("隐藏");
	case Lessons: return Mine.bLessons ? TEXT("开") : TEXT("关");
	case ParryWords: return Mine.bParryWords ? TEXT("开") : TEXT("关");
	case Help: return Mine.bHelpingHand ? TEXT("开") : TEXT("关");
	case Quality:
	{
		const int32 Level = Engine ? Engine->GetOverallScalabilityLevel() : -1;
		return Level < 0 ? TEXT("自定") : QualityNames[FMath::Min(Level, 3)];
	}
	case Resolution:
		if (Engine && !Usable(Row)) { return TEXT("随屏幕"); }
		return Engine ? FString::Printf(TEXT("%d × %d"), Engine->GetScreenResolution().X, Engine->GetScreenResolution().Y) : FString();
	case Window:
		return !Engine ? TEXT("") : Engine->GetFullscreenMode() == EWindowMode::Windowed ? TEXT("窗口") : Engine->GetFullscreenMode() == EWindowMode::Fullscreen ? TEXT("全屏") : TEXT("无边框全屏");
	case FrameLimit:
	{
		const int32 Index = LimitIndex(Engine ? Engine->GetFrameRateLimit() : 0.0f);
		return Index == 4 ? FString(TEXT("不限")) : FString::Printf(TEXT("%.0f 帧"), Limits[Index]);
	}
	case VSync: return Engine && Engine->IsVSyncEnabled() ? TEXT("开") : TEXT("关");
	default: return FString();
	}
}

void FHataOptions::Change(int32 Row, int32 Step)
{
	FHataUiSettings Mine = FHataUiSettings::Get();
	UGameUserSettings* Engine = EngineOptions();
	if (Step == 0 || !Usable(Row))
	{
		return;
	}
	if (float* Share = Strength(Row))
	{
		*Share = InTenths(*Share + Step * 0.1f);
		return;
	}
	switch (Row)
	{
	case Volume: Mine.Volume = FMath::RoundToFloat(Mine.Volume * 20.0f + Step) / 20.0f; break;
	case LookSpeed: Mine.LookSpeed = FMath::RoundToFloat(Mine.LookSpeed * 10.0f + Step) / 10.0f; break;
	case Invert: Mine.bInvertLook = !Mine.bInvertLook; break;
	case TextSize: Mine.TextScale = TextSteps[FMath::Clamp(Nearest(TextSteps, Mine.TextScale) + Step, 0, 3)]; break;
	case Hints: Mine.bKeyHints = !Mine.bKeyHints; break;
	case Lessons: Mine.bLessons = !Mine.bLessons; break;
	case ParryWords: Mine.bParryWords = !Mine.bParryWords; break;
	case Help: Mine.bHelpingHand = !Mine.bHelpingHand; break;
	case Quality: Engine->SetOverallScalabilityLevel(FMath::Clamp((Engine->GetOverallScalabilityLevel() < 0 ? 2 : Engine->GetOverallScalabilityLevel()) + Step, 0, 3)); Graphics(); break;
	case Resolution:
	{
		const int32 Now = Sizes.IndexOfByKey(Engine->GetScreenResolution());
		if (Sizes.Num() > 0)
		{
			Engine->SetScreenResolution(Sizes[FMath::Clamp(FMath::Max(Now, 0) + Step, 0, Sizes.Num() - 1)]);
			Graphics();
		}
		break;
	}
	case Window:
	{
		const EWindowMode::Type Order[] = {EWindowMode::Windowed, EWindowMode::WindowedFullscreen, EWindowMode::Fullscreen};
		const int32 Now = Engine->GetFullscreenMode() == EWindowMode::Windowed ? 0 : Engine->GetFullscreenMode() == EWindowMode::WindowedFullscreen ? 1 : 2;
		const int32 Next = FMath::Clamp(Now + Step, 0, 2);
		if (Next != Now)
		{
			Engine->SetFullscreenMode(Order[Next]);
			ListSizes();
			Graphics();
		}
		break;
	}
	case FrameLimit: Engine->SetFrameRateLimit(Limits[FMath::Clamp(LimitIndex(Engine->GetFrameRateLimit()) + Step, 0, 4)]); Graphics(); break;
	case VSync: Engine->SetVSyncEnabled(!Engine->IsVSyncEnabled()); Graphics(); break;
	default: return;
	}
	FHataUiSettings::Set(Mine, false);           // heard and seen at once; the file is written when the panel closes
}

bool FHataOptions::Press(EHataKey Key, FHataUi& Ui)
{
	const auto Step = [this](int32 By)
	{
		do { Focus = (Focus + By + RowCount) % RowCount; } while (!Usable(Focus));
	};
	switch (Key)
	{
	case EHataKey::Up: Step(-1); break;
	case EHataKey::Down: Step(1); break;
	case EHataKey::Left: Change(Focus, -1); break;
	case EHataKey::Right: Change(Focus, 1); break;
	case EHataKey::Cancel: Close(); return false;
	case EHataKey::Confirm:
		if (Focus == Back)
		{
			Close();
			return false;
		}
		if (Focus == Reset)
		{
			FHataUiSettings::Set(FHataUiSettings(), true);
			for (int32 Row = 0; Row < RowCount; ++Row)
			{
				if (float* Share = Strength(Row)) { *Share = 1.0f; }
			}
			UHataFxSettings::Get().Save();
			if (UGameUserSettings* Engine = EngineOptions())
			{
				Engine->SetOverallScalabilityLevel(2);
				Engine->SetFrameRateLimit(60.0f);
				Engine->SetVSyncEnabled(true);
				Graphics();
			}
			Ui.Cue(TEXT("confirm"));
		}
		else if (Focus == Invert || Focus == Hints || Focus == Lessons || Focus == ParryWords || Focus == Help || Focus == VSync)
		{
			Change(Focus, 1);
		}
		break;
	default: break;
	}
	return true;
}

bool FHataOptions::Click(int32 Zone, FHataUi& Ui)
{
	const int32 Row = (Zone - FirstZone) / 4, Part = (Zone - FirstZone) % 4;     // 0 the row, 1 less, 2 more, 3 the slider
	if (Zone < FirstZone || Row >= RowCount || !Usable(Row))
	{
		return true;
	}
	Focus = Row;
	if (Part == 1 || Part == 2)
	{
		Change(Row, Part == 1 ? -1 : 1);
	}
	else if (Part == 0 && Row >= Reset)
	{
		return Press(EHataKey::Confirm, Ui);
	}
	return true;
}

void FHataOptions::Hover(int32 Zone)
{
	const int32 Row = (Zone - FirstZone) / 4;
	if (Zone >= FirstZone && Row < RowCount && Usable(Row))
	{
		Focus = Row;
	}
}

void FHataOptions::Drag(int32 Zone, float Part)
{
	const int32 Row = (Zone - FirstZone) / 4;
	if (Zone < FirstZone || (Zone - FirstZone) % 4 != 3)
	{
		return;
	}
	if (float* Share = Strength(Row))
	{
		*Share = InTenths(Part);
		return;
	}
	FHataUiSettings Mine = FHataUiSettings::Get();
	if (Row == Volume) { Mine.Volume = FMath::RoundToFloat(Part * 20.0f) / 20.0f; }
	if (Row == LookSpeed) { Mine.LookSpeed = FMath::RoundToFloat((0.2f + Part * 2.8f) * 10.0f) / 10.0f; }
	FHataUiSettings::Set(Mine, false);
}

void FHataOptions::Paint(FHataPaint& Paint, const FHataUi& Ui)
{
	if (!bOpen)
	{
		return;
	}
	static const TCHAR* const Names[] = {TEXT("主音量"), TEXT("音乐"), TEXT("镜头灵敏度"), TEXT("镜头上下反转"), TEXT("文字大小"), TEXT("战斗按键提示"), TEXT("操作提示"), TEXT("弹刀早晚"), TEXT("扶一把"), TEXT("镜头晃动"), TEXT("手柄震动"), TEXT("闪光"), TEXT("血迹"), TEXT("画质"), TEXT("分辨率"), TEXT("显示方式"), TEXT("帧率上限"), TEXT("垂直同步"), TEXT("恢复默认"), TEXT("返回")};
	static_assert(UE_ARRAY_COUNT(Names) == RowCount);
	const float Pitch = 38.0f, Wide = 980.0f, NoteHigh = 44.0f, High = 148.0f + RowCount * Pitch + 26.0f + NoteHigh;
	const float X = (Paint.W - Wide) * 0.5f, Y = (Paint.H - High) * 0.5f - 20.0f;
	Dim(Paint, 1.1f);
	Panel(Paint, X, Y, Wide, High);
	Paint.Text(TEXT("设置"), X + 70.0f, Y + 62.0f, 50.0f, EHataFont::Brush, Paper);
	Paint.Part(TEXT("Line"), X + 62.0f, Y + 92.0f, Wide - 124.0f, 18.0f, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), Thin(Cinnabar, 0.9f));
	const float ValueX = X + 660.0f, SliderWide = 300.0f, Size = 26.0f * FMath::Min(Paint.TextScale, 1.15f);
	for (int32 Row = 0; Row < RowCount; ++Row)
	{
		const float RowY = Y + 138.0f + Row * Pitch + (Row >= Reset ? NoteHigh + 8.0f : 0.0f);
		const bool bChosen = Row == Focus, bUsable = Usable(Row);
		const int32 Zone = FirstZone + Row * 4;
		Paint.Zone(Zone, X + 40.0f, RowY - Pitch * 0.5f, Wide - 80.0f, Pitch);
		if (bChosen)
		{
			Paint.Image(TEXT("Stroke"), X + 36.0f, RowY - 21.0f, 330.0f, 42.0f, Cinnabar);
		}
		Paint.Text(Names[Row], X + 70.0f, RowY, Size, EHataFont::Bold, !bUsable ? Thin(PaperDim, 0.5f) : bChosen ? Paper : PaperDim);
		if (Row >= Reset)
		{
			continue;
		}
		float Part = 0.0f;
		const FString Text = Value(Row, Part);
		if (Part >= 0.0f)
		{
			const float Left = ValueX - SliderWide * 0.5f;
			Paint.Fill(Left, RowY - 2.0f, SliderWide, 4.0f, Thin(PaperDim, 0.35f));
			Paint.Part(TEXT("Bar"), Left, RowY - 4.0f, SliderWide * Part, 8.0f, FBox2f(FVector2f(0, 0), FVector2f(Part, 1)), bChosen ? CinnabarBright : PaperDim);
			Paint.Disc(Left + SliderWide * Part, RowY, bChosen ? 11.0f : 9.0f, Paper, Ink, 2.0f);
			Paint.Text(Text, X + Wide - 74.0f, RowY, Size, EHataFont::Bold, bChosen ? Paper : PaperDim, EHataAlign::Right);
			Paint.Zone(Zone + 3, Left, RowY - Pitch * 0.5f, SliderWide, Pitch);
		}
		else
		{
			Paint.Text(Text, ValueX, RowY, Size, EHataFont::Bold, !bUsable ? Thin(PaperDim, 0.5f) : bChosen ? Paper : PaperDim, EHataAlign::Centre);
			if (bUsable)
			{
				const FLinearColor Arrow = bChosen ? CinnabarBright : Thin(PaperDim, 0.45f);
				Paint.Icon(TEXT("Edge"), ValueX - SliderWide * 0.5f, RowY, 24.0f, Arrow, -UE_HALF_PI);
				Paint.Icon(TEXT("Edge"), ValueX + SliderWide * 0.5f, RowY, 24.0f, Arrow, UE_HALF_PI);
				Paint.Zone(Zone + 1, ValueX - SliderWide * 0.5f - 30.0f, RowY - Pitch * 0.5f, 60.0f, Pitch);
				Paint.Zone(Zone + 2, ValueX + SliderWide * 0.5f - 30.0f, RowY - Pitch * 0.5f, 60.0f, Pitch);
			}
		}
	}
	// What the chosen row does, where its name does not say it.
	const TCHAR* const Note = Focus == Help ? TEXT("扶一把：在同一章里屡屡倒下，再出发时血量会多出一截，过了这一章就收回。")
		: Focus == Lessons ? TEXT("头一回用得着某个动作时，提一句该按哪个键。") : Focus == ParryWords ? TEXT("弹刀没赶上拍子时，身边写一声“早了”或“晚了”。") : Focus == Hints ? TEXT("打斗时，右下角列出每个动作的按键。") : Focus == Music ? TEXT("只管乐曲。打斗里的预警和报数照旧，关掉也不误事。") : Focus == FrameLimit ? TEXT("上限低一些，机器不那么烫。") : TEXT("");
	Paint.Text(Note, X + 70.0f, Y + 138.0f + (Reset - 1) * Pitch + Pitch * 0.5f + NoteHigh * 0.5f + 2.0f, 21.0f * FMath::Min(Paint.TextScale, 1.12f), EHataFont::Bold, Gold);
	const FHint List[] = {{EHataUiAct::Confirm, TEXT("选定")}, {EHataUiAct::Cancel, TEXT("返回")}};
	HataUiParts::Hints(Paint, Ui, List, Paint.W * 0.5f, FMath::Min(Y + High + 40.0f, Paint.H - 30.0f), 21.0f, EHataAlign::Centre, false);
}
}
