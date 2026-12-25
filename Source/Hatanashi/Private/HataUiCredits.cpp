// The credits: whose work is in the game, and what their licences ask to be said. SourceUi/scripts/check_credits.py compares this
// table with LICENSES/assets.csv and with the licence texts that Hatanashi.Build.cs puts into the package: the copyright lines of the
// libraries stand here as they stand there.
#include "HataUi.h"
#include "HataFlow.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace HataUi
{
using namespace HataColour;
using namespace HataUiParts;

namespace
{
	enum class ECredit : uint8 { Head, Name, Text };
	struct FCredit { ECredit Kind; const TCHAR* Words; };

	const FCredit Credits[] = {
		{ECredit::Head, TEXT("无旗")},
		{ECredit::Text, TEXT("故事、规则、图画、模型、动作、音乐和声响，除下面写明的以外，都是为这个游戏做的。汐鸣国和书里的人都是编出来的。")},

		{ECredit::Head, TEXT("引擎")},
		{ECredit::Name, TEXT("Unreal Engine")},
		{ECredit::Text, TEXT("《无旗》 uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.")},
		{ECredit::Text, TEXT("Unreal® Engine, Copyright 1998 - 2026, Epic Games, Inc. All rights reserved.")},

		{ECredit::Head, TEXT("字体")},
		{ECredit::Name, TEXT("思源宋体　Noto Serif SC")},
		{ECredit::Text, TEXT("Adobe and Google (Noto CJK)。SIL Open Font License 1.1。游戏里用的是删减过的字库。")},
		{ECredit::Name, TEXT("马善政楷书　Ma Shan Zheng")},
		{ECredit::Text, TEXT("Copyright 2018 The Ma Shan Zheng Project Authors (https://github.com/googlefonts/mashanzheng)。SIL Open Font License 1.1。游戏里用的是删减过的字库，又拿它自己的笔画拼了“辻”“柊”“薙”三个字。")},
		{ECredit::Text, TEXT("授权原文在这一页的末尾。")},

		{ECredit::Head, TEXT("人物、材质与天光")},
		{ECredit::Text, TEXT("下面各位把作品放进了公有领域（CC0 1.0），并不要求署名。这里写下来，是为了道谢。")},
		{ECredit::Name, TEXT("MakeHuman project")},
		{ECredit::Text, TEXT("Data Collection AB、Joel Palmius、Jonas Hauquier：人体的底模。")},
		{ECredit::Name, TEXT("ambientCG")},
		{ECredit::Text, TEXT("布料、木头、泥土和石头的材质。")},
		{ECredit::Name, TEXT("Poly Haven")},
		{ECredit::Text, TEXT("Rob Tuytel、Dimitrios Savva、Rico Cilliers、Amal Kumar、Charlotte Baglioni、colormass、Dario Barresi、Sergej Majboroda、Greg Zaal、Jarod Guest：材质与天光。")},

		{ECredit::Head, TEXT("随引擎一起的程序库")},
		{ECredit::Text, TEXT("各家授权的原文随游戏一起，在 Engine/Source/ThirdParty/Licenses 文件夹里。")},
		{ECredit::Name, TEXT("libogg")},
		{ECredit::Text, TEXT("Copyright © 2002 Xiph.org Foundation. BSD 3-Clause License.")},
		{ECredit::Name, TEXT("libvorbis")},
		{ECredit::Text, TEXT("Copyright © 2002-2020 Xiph.org Foundation. BSD 3-Clause License.")},
		{ECredit::Name, TEXT("Opus")},
		{ECredit::Text, TEXT("Copyright 2001-2011 Xiph.Org, Skype Limited, Octasic, Jean-Marc Valin, Timothy B. Terriberry, CSIRO, Gregory Maxwell, Mark Borgerding, Erik de Castro Lopo. BSD 3-Clause License.")},
		{ECredit::Text, TEXT("Speex resampler: Copyright © 2007 Jean-Marc Valin. BSD 3-Clause License.")},
		{ECredit::Name, TEXT("FreeType")},
		{ECredit::Text, TEXT("Portions of this software are copyright © 2025 The FreeType Project (https://freetype.org). All rights reserved.")},
		{ECredit::Text, TEXT("Copyright 1996-2002, 2006 by David Turner, Robert Wilhelm, and Werner Lemberg. The FreeType Project License.")},
		{ECredit::Name, TEXT("HarfBuzz")},
		{ECredit::Text, TEXT("Copyright © 2010,2011,2012,2013,2014,2015,2016,2017,2018,2019 Google, Inc. Copyright © 2019 Facebook, Inc. Copyright © 2012 Mozilla Foundation. Copyright © 2011 Codethink Limited. Copyright © 2008,2010 Nokia Corporation and/or its subsidiary(-ies). Copyright © 2009 Keith Stribley. Copyright © 2009 Martin Hosken and SIL International. Copyright © 2007 Chris Wilson. Copyright © 2006 Behdad Esfahbod. Copyright © 2005 David Turner. Copyright © 2004,2007,2008,2009,2010 Red Hat, Inc. Copyright © 1998-2004 David Turner and Werner Lemberg. MIT License (Old MIT).")},
		{ECredit::Name, TEXT("ICU")},
		{ECredit::Text, TEXT("Copyright © 2016-2025 Unicode, Inc. Unicode License V3.")},
		{ECredit::Name, TEXT("libpng")},
		{ECredit::Text, TEXT("Copyright © 1995-2025 The PNG Reference Library Authors. Copyright © 2018-2025 Cosmin Truta. Copyright © 2000-2002, 2004, 2006-2018 Glenn Randers-Pehrson. Copyright © 1998-2000 Glenn Randers-Pehrson. Copyright © 1996-1997 Andreas Dilger. Copyright © 1995-1996 Guy Eric Schalnat, Group 42, Inc. PNG Reference Library License 2.")},
		{ECredit::Name, TEXT("libjpeg-turbo")},
		{ECredit::Text, TEXT("This software is based in part on the work of the Independent JPEG Group.")},
		{ECredit::Text, TEXT("Copyright © 2009-2020 D. R. Commander. All Rights Reserved. Copyright © 2015 Viktor Szathmáry. All Rights Reserved. IJG License、Modified (3-clause) BSD License、zlib License。")},
		{ECredit::Name, TEXT("zlib")},
		{ECredit::Text, TEXT("Copyright © 1995-2026 Jean-loup Gailly and Mark Adler. zlib License.")},
		{ECredit::Name, TEXT("mimalloc")},
		{ECredit::Text, TEXT("Copyright © 2018-2021 Microsoft Corporation, Daan Leijen. MIT License.")},
		{ECredit::Name, TEXT("RapidJSON")},
		{ECredit::Text, TEXT("Copyright © 2015 THL A29 Limited, a Tencent company, and Milo Yip. All rights reserved. MIT License.")},
		{ECredit::Text, TEXT("The msinttypes r29: Copyright © 2006-2013 Alexander Chemeris. All rights reserved. BSD License. json.org, JSON_checker: Copyright © 2002 JSON.org. All Rights Reserved. JSON License.")},
		{ECredit::Name, TEXT("xxHash")},
		{ECredit::Text, TEXT("Copyright © 2012-present, Yann Collet. All rights reserved. BSD 2-Clause License.")},
		{ECredit::Name, TEXT("BLAKE3")},
		{ECredit::Text, TEXT("Copyright 2019 Jack O'Connor and Samuel Neves. CC0 1.0 / Apache License 2.0.")},
		{ECredit::Name, TEXT("oneTBB")},
		{ECredit::Text, TEXT("Copyright © 2005-2025 Intel Corporation. Copyright © 2025 UXL Foundation Contributors. Apache License 2.0.")},
		{ECredit::Name, TEXT("Metal-cpp")},
		{ECredit::Text, TEXT("Copyright © 2024 Apple Inc. Apache License 2.0.")},
		{ECredit::Name, TEXT("Vulkan SDK")},
		{ECredit::Text, TEXT("LunarG, Inc. 各部分的授权见 https://vulkan.lunarg.com/license")},
	};
	const TCHAR* const LawTexts[][2] = {{TEXT("思源宋体"), TEXT("NotoSerifSC-OFL.txt")}, {TEXT("马善政楷书"), TEXT("MaShanZheng-OFL.txt")}};
}

void FHataCredits::Open()
{
	bOpen = true;
	Scroll = Shown = Age = 0.0f;
	if (Pieces.IsEmpty())
	{
		Gather();
	}
}

void FHataCredits::Gather()
{
	for (const FCredit& Line : Credits)
	{
		Pieces.Add({Line.Kind == ECredit::Head ? FPiece::EKind::Head : Line.Kind == ECredit::Name ? FPiece::EKind::Name : FPiece::EKind::Text, Line.Words});
	}
	// Each font's licence wants its text beside the font, so it can be read here and not only in a folder.
	for (const auto& Law : LawTexts)
	{
		FString Whole;
		if (!FFileHelper::LoadFileToString(Whole, *(FPaths::ProjectDir() / TEXT("SourceUi/fonts") / Law[1])))
		{
			UE_LOG(LogTemp, Warning, TEXT("Credits: %s is not in the game's folder"), Law[1]);
			continue;
		}
		Pieces.Add({FPiece::EKind::Head, FString(Law[0]) + TEXT("的授权原文")});
		// The file is broken into short lines; here a paragraph is one piece, and it is broken to the width of the page.
		TArray<FString> Lines;
		Whole.ParseIntoArrayLines(Lines, false);
		FString Paragraph;
		const auto Close = [&]
		{
			if (!Paragraph.IsEmpty()) { Pieces.Add({FPiece::EKind::Law, Paragraph}); }
			Paragraph.Reset();
		};
		for (FString& Line : Lines)
		{
			Line.TrimStartAndEndInline();
			if (Line.IsEmpty() || Line.StartsWith(TEXT("---"))) { Close(); continue; }
			Paragraph += (Paragraph.IsEmpty() ? TEXT("") : TEXT(" ")) + Line;
		}
		Close();
	}
}

void FHataCredits::Press(EHataKey Key, FHataUi& Ui)
{
	switch (Key)
	{
	case EHataKey::Up: case EHataKey::Left: Scroll -= 110.0f; break;
	case EHataKey::Down: case EHataKey::Right: Scroll += 110.0f; break;
	case EHataKey::PageUp: Scroll -= 620.0f; break;
	case EHataKey::PageDown: Scroll += 620.0f; break;
	case EHataKey::Confirm: case EHataKey::Cancel:
		if (Age > 0.2f)
		{
			bOpen = false;
			Ui.Cue(TEXT("confirm"));
		}
		break;
	default: break;
	}
	Scroll = FMath::Clamp(Scroll, 0.0f, Longest);
}

void FHataCredits::Tick(float Seconds)
{
	Age += Seconds;
	Shown = FMath::Abs(Shown - Scroll) < 0.5f ? Scroll : FMath::Lerp(Shown, Scroll, FMath::Min(1.0f, Seconds * 16.0f));
}

void FHataCredits::Click(int32 Zone, FHataUi& Ui)
{
	if (Zone == LeaveZone)
	{
		Press(EHataKey::Cancel, Ui);
	}
}

void FHataCredits::Paint(FHataPaint& Paint, const FHataUi& Ui)
{
	if (!bOpen)
	{
		return;
	}
	const float T = Paint.TextScale, Wide = 1240.0f, High = FMath::Min(Paint.H - 130.0f, 980.0f), X = (Paint.W - Wide) * 0.5f, Y = (Paint.H - High) * 0.5f - 22.0f;
	const float Left = X + 84.0f, Room = Wide - 168.0f - 24.0f, Top = Y + 134.0f, Space = High - 134.0f - 48.0f;
	Dim(Paint, 1.35f);
	Panel(Paint, X, Y, Wide, High);
	Paint.Text(TEXT("致谢"), X + 70.0f, Y + 66.0f, 54.0f, EHataFont::Brush, Paper);
	Paint.Part(TEXT("Line"), X + 62.0f, Y + 100.0f, Wide - 124.0f, 18.0f, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), Thin(Cinnabar, 0.9f));

	// Line by line: what would stick out at the top or at the bottom is left out.
	float At = Top - Shown;
	const float Outer = Paint.Alpha;
	for (int32 I = 0; I < Pieces.Num(); ++I)
	{
		const FPiece& Piece = Pieces[I];
		const bool bHead = Piece.Kind == FPiece::EKind::Head, bName = Piece.Kind == FPiece::EKind::Name, bLaw = Piece.Kind == FPiece::EKind::Law;
		const float Size = (bHead ? 38.0f : bName ? 25.0f : bLaw ? 18.0f : 21.0f) * T, Pitch = Size * 1.5f;
		const EHataFont Face = bHead ? EHataFont::Brush : bName ? EHataFont::Bold : EHataFont::Body;
		At += I == 0 ? 0.0f : bHead ? 44.0f : bName ? 16.0f : bLaw ? 12.0f : 4.0f;
		for (const FString& Line : Paint.Wrap(Piece.Words, Size, Face, Room))
		{
			const float Over = FMath::Min(At - Top + 26.0f, Top + Space - (At + Pitch) + 26.0f) / 26.0f;
			if (Over > 0.0f)
			{
				Paint.Alpha = Outer * FMath::Min(1.0f, Over);
				Paint.Text(Line, Left, At + Pitch * 0.5f, Size, Face, bHead || bName ? Paper : PaperDim);
			}
			At += Pitch;
		}
	}
	Paint.Alpha = Outer;
	const float Total = At + Shown - Top;
	Longest = FMath::Max(0.0f, Total - Space);
	Scroll = FMath::Clamp(Scroll, 0.0f, Longest);
	if (Longest > 0.0f)
	{
		const float Thumb = FMath::Max(36.0f, Space * Space / Total);
		Paint.Fill(X + Wide - 58.0f, Top, 3.0f, Space, Thin(PaperDim, 0.25f));
		Paint.Fill(X + Wide - 60.0f, Top + (Space - Thumb) * Shown / Longest, 7.0f, Thumb, PaperDim);
	}
	const FHint List[] = {{EHataUiAct::Cancel, TEXT("返回")}};
	const float Low = FMath::Min(Y + High + 42.0f, Paint.H - 30.0f);
	Paint.Text(Ui.Device() == EHataDevice::Keyboard ? TEXT("上下键或滚轮翻看") : TEXT("上下翻看"), Paint.W * 0.5f - 26.0f, Low, 21.0f, EHataFont::Bold, PaperDim, EHataAlign::Right);
	const float HintWide = Hints(Paint, Ui, List, Paint.W * 0.5f + 26.0f, Low, 21.0f, EHataAlign::Left, false);
	Paint.Zone(LeaveZone, Paint.W * 0.5f + 10.0f, Low - 24.0f, HintWide + 32.0f, 48.0f);
}

// ---- After the ending ------------------------------------------------------------------------------------------------------------------

namespace
{
	// The same things in short. Everything with its licence stands in the credits of the title.
	struct FEndLine { ECredit Kind; const TCHAR* Words; };
	const FEndLine EndPages[][6] = {
		{{ECredit::Text, TEXT("故事、规则、图画、模型、动作、音乐和声响，")}, {ECredit::Text, TEXT("除了后面写明的，都是为这个游戏做的。")}, {ECredit::Text, TEXT("汐鸣国和书里的人，都是编出来的。")}},
		{{ECredit::Head, TEXT("引擎")}, {ECredit::Name, TEXT("Unreal® Engine")}, {ECredit::Text, TEXT("Copyright 1998 - 2026, Epic Games, Inc. All rights reserved.")},
			{ECredit::Head, TEXT("字体")}, {ECredit::Name, TEXT("思源宋体　马善政楷书")}, {ECredit::Text, TEXT("Adobe and Google　The Ma Shan Zheng Project Authors　SIL Open Font License 1.1")}},
		{{ECredit::Head, TEXT("道谢")}, {ECredit::Name, TEXT("MakeHuman project　ambientCG　Poly Haven")}, {ECredit::Text, TEXT("他们把人体的底模、材质和天光放进了公有领域。")},
			{ECredit::Text, TEXT("各人的名字、程序库和授权原文，都在标题的“致谢”里。")}, {ECredit::Name, TEXT("也多谢你，陪他走到这里。")}},
	};

	class FEndCredits final : public FHataScreen
	{
	public:
		virtual bool HidesWorld() const override { return true; }
		virtual void Press(EHataKey Key, bool) override { if (Key == EHataKey::Confirm || Key == EHataKey::Cancel) { Leave(); } }
		virtual void Click(int32) override { Leave(); }
		virtual void Tick(float) override
		{
			const float Whole = Opens + Stays() * UE_ARRAY_COUNT(EndPages);
			if (!bGone && Age >= (LeftAt < Whole ? LeftAt + Goes : Whole))
			{
				bGone = true;
				Ui->Answer(0);
			}
		}
		virtual void Paint(FHataPaint& Paint) override
		{
			Paint.Fill(-2.0f, -2.0f, Paint.W + 4.0f, Paint.H + 4.0f, FLinearColor::Black);
			const float T = Paint.TextScale, Middle = Paint.W * 0.5f, Outer = Paint.Alpha * (1.0f - HataEase::In(Age, LeftAt, Goes));
			const int32 Page = FMath::Clamp(FMath::FloorToInt32((Age - Opens) / Stays()), 0, static_cast<int32>(UE_ARRAY_COUNT(EndPages)) - 1);
			const float Since = Age - Opens - Page * Stays();
			Paint.Alpha = Outer * HataEase::In(Since, 0.0f, 1.0f) * (1.0f - HataEase::In(Since, Stays() - 0.9f, 0.9f));
			const auto SizeOf = [T](ECredit Kind) { return (Kind == ECredit::Head ? 46.0f : Kind == ECredit::Name ? 35.0f : 27.0f) * T; };
			float High = 0.0f;
			for (const FEndLine& Line : EndPages[Page]) { High += Line.Words ? SizeOf(Line.Kind) * (Line.Kind == ECredit::Head ? 2.6f : 1.9f) : 0.0f; }
			float Y = (Paint.H - High) * 0.5f;
			if (Page == 0)
			{
				constexpr float LogoHigh = 460.0f;
				Y += LogoHigh * 0.5f;
				Paint.Image(TEXT("Logo"), Middle - LogoHigh * 0.25f, Y - LogoHigh - 30.0f, LogoHigh * 0.5f, LogoHigh, Paper);
				Paint.Icon(TEXT("SealTitle"), Middle + LogoHigh * 0.25f + 34.0f, Y - 84.0f, 70.0f, Cinnabar, 0.04f);
			}
			for (const FEndLine& Line : EndPages[Page])
			{
				if (!Line.Words) { continue; }
				const float Size = SizeOf(Line.Kind), Pitch = Size * (Line.Kind == ECredit::Head ? 2.6f : 1.9f);
				const EHataFont Face = Line.Kind == ECredit::Head ? EHataFont::Brush : Line.Kind == ECredit::Name ? EHataFont::Bold : EHataFont::Body;
				const float Fits = FMath::Min(Size, Size * (Paint.W - 160.0f) / FMath::Max(1.0f, Paint.Width(Line.Words, Size, Face)));
				Paint.Text(Line.Words, Middle, Y + Pitch * (Line.Kind == ECredit::Head ? 0.68f : 0.5f), Fits, Face, Line.Kind == ECredit::Head ? CinnabarBright : Line.Kind == ECredit::Name ? Paper : Hex(0xCFC4AB), EHataAlign::Centre);
				Y += Pitch;
			}
			Paint.Alpha = Outer * HataEase::In(Age, 2.0f, 1.0f) * 0.85f;
			const FHint List[] = {{EHataUiAct::Confirm, TEXT("到标题")}};
			Hints(Paint, *Ui, List, Paint.W * 0.5f + FMath::Min(Paint.W * 0.5f - 70.0f, Paint.H * 1.02f), Paint.H - 46.0f, 21.0f, EHataAlign::Right, false, 0.9f);
			Paint.Alpha = Outer;
		}

	private:
		void Leave()
		{
			if (Settled(0.6f) && LeftAt > Age) { LeftAt = Age; Ui->Cue(TEXT("confirm")); }
		}
		float Stays() const { return UHataFlow::SomebodyPlays() || Ui->bTouring ? 6.5f : 1.0f; }      // a program that plays reads nothing
		static constexpr float Opens = 0.3f, Goes = 0.6f;
		float LeftAt = 1.0e6f;
		bool bGone = false;
	};
}

TSharedRef<FHataScreen> MakeEndCreditsScreen() { return MakeShared<FEndCredits>(); }
}
