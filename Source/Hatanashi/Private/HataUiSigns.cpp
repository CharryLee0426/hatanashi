#include "HataUiSigns.h"
#include "HataUi.h"
#include "HataUnits.h"

namespace HataUi
{
using namespace HataColour;
using namespace HataUiParts;

namespace
{
	// Braced: said to somebody who can brace his spear, in place of Text. The rules behind it all are Judge() and Endangers() in the core.
	struct FSignText { const char* Flag; const TCHAR* Name; const TCHAR* Text; const TCHAR* Braced; };
	constexpr FSignText SignTexts[] = {
		{"normal", TEXT("寻常"), TEXT("怎么防都行。外圈合拢的那一刻，刀就落下。"), nullptr},
		{"heavy", TEXT("重击"), TEXT("打不断他。挡得住，但很费气力，让开更省。"), nullptr},
		{"unparryable", TEXT("不可挡"), TEXT("格挡没用，闪开。"), nullptr},
		{"undodgeable", TEXT("不可闪"), TEXT("闪避没用，按住格挡。地上亮到哪儿，他就扫到哪儿。"), nullptr},
		{"charge", TEXT("冲锋"), TEXT("外圈合拢，他才起步，往旁边让开。地上的道一变亮，他就不再拐弯。"), TEXT("往旁边让开，或者架枪迎上去。地上的道一变亮，他就不再拐弯。")},
		{"arrow", TEXT("箭"), TEXT("外圈合拢，箭才离弦。闪开、挡住，或者躲到遮挡后头。"), nullptr},
		{"gun", TEXT("铁炮"), TEXT("地上的细线是他在瞄你，线一变粗就响。走开、闪开，或者躲起来。硬挡很费气力，弹不回去。"), nullptr},
		{"call", TEXT("喊人"), TEXT("号声一圈圈往外荡，他在叫帮手。趁早打断他，人就来不了。"), nullptr},
		{"lane", TEXT("亮起的道"), TEXT("一排铁炮要打的地方。两边的线一变粗，马上就响。挡不住：走出去，或者躲到石垛后头。"), nullptr},
		{"circle", TEXT("亮起的圈"), TEXT("要炸开的地方。里头的圈收拢就炸，跑到外头去。"), nullptr},
		{"rows", TEXT("三个点"), TEXT("那一列铁炮装药要三步，喊一声灭一个。三个全灭，道就亮了。"), nullptr},
		{"notches", TEXT("竹束上的格"), TEXT("它还挡得住几下。格子全暗，竹束就散了。"), nullptr},
		{"held", TEXT("举着的刀"), TEXT("刀举着不落，是等你先动。盯住他的肩膀，肩膀一沉，刀就下来。"), nullptr},
		{"scrape", TEXT("背后的擦地声"), TEXT("脚在地上一擦，就有人从背后扑来。朝那一边转过身去挡。"), nullptr},
		{"fork", TEXT("捕叉"), TEXT("叉尖跟着你转，先别动；它一停住，马上往旁边闪。被叉住了就按一下闪避，挣得快些。"), nullptr},
		{"rope", TEXT("绳"), TEXT("挡得住，也闪得开。一旦缠上身，跑不快也闪不了，出一刀，绳子就断。"), nullptr},
		{"bell", TEXT("报信的钟"), TEXT("头上有这口钟的人，正跑去敲钟。抢在他前头拦下，不然又来一拨。"), nullptr},
		{"sweep", TEXT("放平的薙刀"), TEXT("刃一放平就扫一整圈，闪不开，退了他还跟上一步。钻进他脚边那圈暗地；来不及就格挡。"), nullptr},
		{"drum", TEXT("阵太鼓"), TEXT("头边有它的人听得见鼓：歇得短，挨刀也不收手，弹开才拦得住。旗插到鼓边，鼓就哑了。"), nullptr},
		{"pole", TEXT("旗杆上的格"), TEXT("旗还挨得住几刀：离它站开半步，别让刀连它一起扫。重击、冲锋和炸开的火，一下就倒。"), nullptr},
		{"field", TEXT("两军争的旗"), TEXT("画着斗笠归他们，画着白绳归你。站到旗边别挨刀，就能夺；你的旗插在边上，也算。"), nullptr}};
	static_assert(UE_ARRAY_COUNT(SignTexts) == static_cast<int32>(EHataSign::Count));

	const FSignText& SignOf(EHataSign Sign) { return SignTexts[static_cast<int32>(Sign)]; }

	void SignMark(FHataPaint& Paint, hata::Telegraph Kind, EShot Shot, float X, float Y)
	{
		const FLinearColor Colour = WarnColour(Kind);
		Paint.Disc(X, Y, 29.0f, Hex(0x0E0B0A, 0.8f), Thin(Colour, 0.7f), 2.0f);
		Paint.Icon(WarnPicture(Kind, Shot), X, Y, 39.0f, Colour);
	}

	// What stands over nobody's head in the fight, and is only drawn here: the body itself or a sound is the sign.
	FLinearColor SignDrawing(FHataPaint& Paint, FName Picture, const FLinearColor& Colour, float X, float Y)
	{
		Paint.Disc(X, Y, 29.0f, Hex(0x0E0B0A, 0.8f), Thin(PaperDim, 0.45f), 1.5f);
		Paint.Icon(Picture, X, Y, 42.0f, Colour);
		return Colour;
	}

	// The same shape and colour as in the fight, small.
	FLinearColor SignPicture(FHataPaint& Paint, EHataSign Sign, float X, float Y)
	{
		using hata::Telegraph;
		switch (Sign)
		{
		case EHataSign::Heavy: SignMark(Paint, Telegraph::Heavy, EShot::Arrow, X, Y); return WarnColour(Telegraph::Heavy);
		case EHataSign::Unparryable: SignMark(Paint, Telegraph::Unparryable, EShot::Arrow, X, Y); return WarnColour(Telegraph::Unparryable);
		case EHataSign::Undodgeable: SignMark(Paint, Telegraph::Undodgeable, EShot::Arrow, X, Y); return WarnColour(Telegraph::Undodgeable);
		case EHataSign::Charge: SignMark(Paint, Telegraph::Charge, EShot::Arrow, X, Y); return WarnColour(Telegraph::Charge);
		case EHataSign::Arrow: SignMark(Paint, Telegraph::Projectile, EShot::Arrow, X, Y); return WarnColour(Telegraph::Projectile);
		case EHataSign::Gun: SignMark(Paint, Telegraph::Projectile, EShot::Ball, X, Y); return WarnColour(Telegraph::Projectile);
		case EHataSign::Call:
			for (int32 I = 0; I < 3; ++I)
			{
				for (const float Side : {0.0f, 0.5f}) { Paint.Arc(X, Y, 9.0f + I * 9.0f, Side + 0.13f, Side + 0.37f, Thin(Gold, 1.0f - 0.25f * I), 3.0f); }
			}
			Paint.Disc(X, Y, 3.5f, Paper);
			return Gold;
		case EHataSign::Lane:
		{
			const FLinearColor Colour = WarnColour(Telegraph::Projectile);
			for (const float Side : {-1.0f, 1.0f}) { Paint.Lines({FVector2f(X + Side * 24.0f, Y + 27.0f), FVector2f(X + Side * 14.0f, Y - 27.0f)}, Colour, 4.0f); }
			for (int32 I = 0; I < 3; ++I)
			{
				const float Across = 12.0f - I * 2.0f, Top = Y + 12.0f - I * 15.0f;
				Paint.Lines({FVector2f(X - Across, Top + 7.0f), FVector2f(X, Top), FVector2f(X + Across, Top + 7.0f)}, Thin(Colour, 0.55f), 2.4f);
			}
			return Colour;
		}
		case EHataSign::Circle:
		{
			const FLinearColor Colour = WarnColour(Telegraph::Unparryable);
			Paint.Arc(X, Y, 27.0f, 0.0f, 1.0f, Colour, 4.0f);
			Paint.Arc(X, Y, 17.0f, 0.0f, 1.0f, Thin(Colour, 0.75f), 2.6f);
			for (const float Side : {-1.0f, 1.0f}) { Paint.Lines({FVector2f(X - 6.0f, Y - 6.0f * Side), FVector2f(X + 6.0f, Y + 6.0f * Side)}, Colour, 3.4f); }
			return Colour;
		}
		case EHataSign::Rows:
			for (int32 I = 0; I < 3; ++I) { Paint.Disc(X + (I - 1) * 21.0f, Y, 8.0f, I > 0 ? Gold : Hex(0x0C0A09, 0.80f), I > 0 ? Hex(0x0C0A09, 0.9f) : Thin(PaperDim, 0.75f), 2.0f); }
			return Gold;
		case EHataSign::Notches:
			for (int32 I = 0; I < 3; ++I)
			{
				Paint.Fill(X - 30.0f + I * 20.0f, Y - 6.0f, 19.0f, 12.0f, Hex(0x0C0A09, 0.85f));
				Paint.Fill(X - 28.0f + I * 20.0f, Y - 4.0f, 15.0f, 8.0f, I < 2 ? Hex(0xC9C178) : Hex(0x3A312B, 0.9f));
			}
			return Hex(0xC9C178);
		case EHataSign::Held: return SignDrawing(Paint, TEXT("SignHeld"), Paper, X, Y);
		case EHataSign::Scrape: return SignDrawing(Paint, TEXT("SignScrape"), Paper, X, Y);
		case EHataSign::Fork: return SignDrawing(Paint, TEXT("SignFork"), WarnColour(Telegraph::Unparryable), X, Y);
		case EHataSign::Rope: SignMark(Paint, Telegraph::Projectile, EShot::Rope, X, Y); return WarnColour(Telegraph::Projectile);
		case EHataSign::Bell: return SignDrawing(Paint, TEXT("Bell"), Gold, X, Y);
		case EHataSign::Sweep: return SignDrawing(Paint, TEXT("SignSweep"), WarnColour(Telegraph::Undodgeable), X, Y);
		case EHataSign::Drum: return SignDrawing(Paint, TEXT("Drum"), Hex(0xF2C14E), X, Y);
		case EHataSign::Pole:
			for (int32 I = 0; I < 3; ++I)
			{
				const float At = X + (I - 1) * 17.0f;
				Paint.Fill(At - 7.5f, Y - 13.5f, 15.0f, 27.0f, Hex(0x0C0A09, 0.88f));
				Paint.Round(At - 5.5f, Y - 11.5f, 11.0f, 23.0f, 1.0f, I < 2 ? Hex(0xE9D9A6) : FLinearColor::Transparent, I < 2 ? FLinearColor::Transparent : PaperDim, I < 2 ? 0.0f : 1.4f);
			}
			return Hex(0xE9D9A6);
		case EHataSign::Field:
			SignDrawing(Paint, TEXT("FieldFlag"), Paper, X, Y);
			for (const float Side : {-1.0f, 1.0f})
			{
				Paint.Disc(X + Side * 20.0f, Y + 20.0f, 12.5f, Side < 0.0f ? Hex(0x5A1810) : Hex(0x26221E), Thin(Paper, 0.75f), 1.2f);
				Paint.Icon(Side < 0.0f ? TEXT("Hat") : TEXT("Cord"), X + Side * 20.0f, Y + 20.0f, 20.0f, Paper);
			}
			return Paper;
		default: SignMark(Paint, Telegraph::Normal, EShot::Arrow, X, Y); return WarnColour(Telegraph::Normal);
		}
	}
}

std::string HataSigns::Flag(EHataSign Sign) { return std::string("flag_sign_") + SignOf(Sign).Flag; }
const TCHAR* HataSigns::Name(EHataSign Sign) { return SignOf(Sign).Name; }
const TCHAR* HataSigns::Text(EHataSign Sign) { return SignOf(Sign).Text; }

uint32 HataSigns::In(const hata::CombatWorld& World, bool bCalls, bool bRows)
{
	uint32 Seen = (bCalls ? Bit(EHataSign::Call) : 0) | (bRows ? Bit(EHataSign::Rows) : 0);
	for (const hata::Fighter& F : World.Fighters())
	{
		const hata::MoveDef* Move = F.team == hata::Team::Enemy && F.phase == hata::Phase::Startup && F.moveIndex >= 0 && F.moveIndex < static_cast<int32>(F.def.moves.size()) ? &F.def.moves[static_cast<size_t>(F.moveIndex)] : nullptr;
		switch (Move ? Move->telegraph : hata::Telegraph::None)
		{
		case hata::Telegraph::Normal: Seen |= Bit(EHataSign::Normal); break;
		case hata::Telegraph::Heavy: Seen |= Bit(EHataSign::Heavy); break;
		case hata::Telegraph::Unparryable: Seen |= Bit(EHataSign::Unparryable); break;
		case hata::Telegraph::Undodgeable: Seen |= Bit(EHataSign::Undodgeable); break;
		case hata::Telegraph::Charge: Seen |= Bit(EHataSign::Charge); break;
		case hata::Telegraph::Projectile: Seen |= Bit(ShotOf(*Move) == EShot::Ball ? EHataSign::Gun : ShotOf(*Move) == EShot::Rope ? EHataSign::Rope : EHataSign::Arrow); break;
		default: break;
		}
		Seen |= F.team == hata::Team::Enemy && F.coverHits > 0 && F.coverHits < F.def.cover.hits ? Bit(EHataSign::Notches) : 0;
	}
	for (const hata::Hazard& Ground : World.Hazards())
	{
		if (Ground.def.harms != hata::Harms::Enemies && Ground.def.damage > 0.0f && Ground.age < Ground.def.warn) { Seen |= Bit(Ground.def.lane ? EHataSign::Lane : EHataSign::Circle); }
	}
	for (const hata::Prop& P : World.Props())
	{
		Seen |= P.def.kind == hata::PropKind::Cover && P.def.carrier == hata::kNoFighter && P.hitsLeft > 0 && P.hitsLeft < P.def.hits ? Bit(EHataSign::Notches) : 0;
		Seen |= P.def.kind == hata::PropKind::Banner && P.def.side == hata::Team::Player && !P.given ? Bit(EHataSign::Pole) : 0;
	}
	Seen |= World.Field() ? Bit(EHataSign::Field) : 0;
	return Seen;
}

uint32 HataSigns::InWhatHeDoes(const FString& Mechanic)
{
	if (Mechanic == TEXT("duelist_held") || Mechanic == TEXT("duelist_drop")) { return Bit(EHataSign::Held); }
	if (Mechanic == TEXT("ambusher_scrape")) { return Bit(EHataSign::Scrape); }
	if (Mechanic == TEXT("grappler_level") || Mechanic == TEXT("grappler_fixed") || Mechanic == TEXT("grappler_hold")) { return Bit(EHataSign::Fork); }
	if (Mechanic == TEXT("monk_wide") || Mechanic == TEXT("monk_back")) { return Bit(EHataSign::Sweep); }
	if (Mechanic == TEXT("drum_on")) { return Bit(EHataSign::Drum); }
	return Mechanic == TEXT("bell_run") ? Bit(EHataSign::Bell) : 0;
}

uint32 HataSigns::Known(const hata::Profile& Profile)
{
	uint32 Bits = 0;
	for (int32 I = 0; I < static_cast<int32>(EHataSign::Count); ++I) { Bits |= Profile.HasFlag(Flag(static_cast<EHataSign>(I))) ? 1u << I : 0; }
	return Bits;
}

void HataSigns::PaintPage(FHataPaint& Paint, uint32 Known, hata::Rank Rank, float X, float Y, float Wide, float High, float& Scroll)
{
	Paint.Text(TEXT("记号"), X, Y + 22.0f, 42.0f, EHataFont::Brush, Paper);
	if (Known == 0)
	{
		Paint.Block(TEXT("还没有遇上。打斗里头一回见到的记号，会记在这里。"), X, Y + 72.0f, Wide * 0.86f, 26.0f * Paint.TextScale, EHataFont::Body, PaperDim);
		return;
	}
	struct FEntry { EHataSign Sign; const TCHAR* Text; float High = 0.0f; };
	TArray<FEntry, TInlineAllocator<24>> Entries;
	for (int32 I = 0; I < static_cast<int32>(EHataSign::Count); ++I)
	{
		const EHataSign Sign = static_cast<EHataSign>(I);
		const FSignText& Line = SignOf(Sign);
		if (Known & Bit(Sign)) { Entries.Add({Sign, Line.Braced && Rank >= hata::Rank::Ashigaru ? Line.Braced : Line.Text}); }
	}
	constexpr float Picture = 78.0f, LineHigh = 1.34f, Gap = 8.0f;
	const float T = Paint.TextScale, NameHigh = 31.0f * T, Size = 21.0f * T, Top = Y + 78.0f, Space = High - 78.0f;
	// Both halves beside each other when they fit, for one look is better than two. Otherwise one list as wide as the page that can be turned:
	// whoever has asked for large words gets large words.
	bool bPair = Entries.Num() > 6;
	int32 Half = Entries.Num();
	float Words = 0.0f, Total = 0.0f;
	const auto Measure = [&]
	{
		Words = (bPair ? Wide * 0.49f : Wide - 30.0f) - Picture;
		Half = bPair ? (Entries.Num() + 1) / 2 : Entries.Num();
		float Column[2] = {0.0f, 0.0f};
		for (int32 I = 0; I < Entries.Num(); ++I)
		{
			Entries[I].High = FMath::Max(66.0f, NameHigh + Paint.Wrap(Entries[I].Text, Size, EHataFont::Body, Words).Num() * Size * LineHigh);
			Column[I / Half] += Entries[I].High + (I % Half ? Gap : 0.0f);
		}
		Total = FMath::Max(Column[0], Column[1]);
	};
	Measure();
	if (bPair && Total > Space)
	{
		bPair = false;
		Measure();
	}
	const bool bTurns = !bPair && Total > Space;
	Scroll = bTurns ? FMath::Clamp(Scroll, 0.0f, Total - Space) : 0.0f;
	Paint.Text(bTurns ? TEXT("只记你见过的，左右键翻看") : TEXT("只记你见过的"), X + Wide - (bTurns ? 24.0f : 0.0f), Y + 26.0f, 20.0f * FMath::Min(T, 1.15f), EHataFont::Bold, PaperDim, EHataAlign::Right);
	float At = Top - Scroll;
	for (int32 I = 0; I < Entries.Num(); ++I)
	{
		const FEntry& One = Entries[I];
		At = I % Half ? At + Gap : I ? Top : At;
		// A row that would stick out is left away as a whole; the bar on the right shows that there is more.
		if (At >= Top - 2.0f && At + One.High <= Top + Space + 2.0f)
		{
			const float Left = X + (I / Half) * Wide * 0.51f;
			const FLinearColor Colour = SignPicture(Paint, One.Sign, Left + 32.0f, At + 34.0f);
			Paint.Text(SignOf(One.Sign).Name, Left + Picture, At + NameHigh * 0.5f, 24.0f * T, EHataFont::Bold, Colour);
			Paint.Block(One.Text, Left + Picture, At + NameHigh, Words, Size, EHataFont::Body, FMath::Lerp(PaperDim, Paper, 0.35f), LineHigh);
		}
		At += One.High;
	}
	if (bTurns)
	{
		const float Thumb = Space * Space / Total;
		Paint.Fill(X + Wide - 4.0f, Top, 3.0f, Space, Thin(PaperDim, 0.25f));
		Paint.Fill(X + Wide - 6.0f, Top + (Space - Thumb) * Scroll / (Total - Space), 7.0f, Thumb, PaperDim);
	}
}
}
