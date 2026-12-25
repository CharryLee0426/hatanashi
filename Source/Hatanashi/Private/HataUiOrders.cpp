// What the HUD shows of chapter 5: the three orders with the men who answer them, and the four questions of the last lord.
//
// The orders have their place at the lower right, above the list of the keys and also without it. First how many are left, as wooden slips that can be counted
// and as a number; then a disc for each order with its key and its name below; and above it one line: whom the order that is under way has called and who of them
// has fallen, or why the key that he has just pressed did nothing. The warnings of the fight keep clear of all of it, see ListBoxes.
// Rules: Orders.cpp and BossGenkei.cpp in the core, DESIGN.md 2.6 and 4.4.
#include "HataUiHud.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "GameFramework/PlayerController.h"

namespace HataUi
{
using namespace HataColour;
using namespace HataUiParts;

namespace
{
	struct FOrderLook { hata::OrderKind Kind; EHataUiAct Act; const TCHAR* Picture; const TCHAR* Word; const TCHAR* Does; };
	constexpr FOrderLook OrderLooks[] = {
		{hata::OrderKind::Volley, EHataUiAct::OrderVolley, TEXT("OrderVolley"), TEXT("齐射"), TEXT("放枪")},
		{hata::OrderKind::Charge, EHataUiAct::OrderCharge, TEXT("OrderCharge"), TEXT("突击"), TEXT("上前拖人")},
		{hata::OrderKind::Shield, EHataUiAct::OrderShield, TEXT("OrderShield"), TEXT("护卫"), TEXT("举竹束")}};
	constexpr float RefusedStays = 1.8f, SentStays = 2.6f;       // seconds
	const FLinearColor OrderGround = Hex(0x0E0B0A, 0.80f), OrderRed = Hex(0xF0745C);

	FLinearColor Between(const FLinearColor& A, const FLinearColor& B, float T) { return FMath::Lerp(A, B, FMath::Clamp(T, 0.0f, 1.0f)); }

	const TCHAR* WhyWord(hata::OrderBar Bar)
	{
		switch (Bar)
		{
		case hata::OrderBar::UnderWay: return TEXT("上一道令还没完");
		case hata::OrderBar::Spent: return TEXT("令用完了");
		case hata::OrderBar::NoMen: return TEXT("没有人可叫了");
		case hata::OrderBar::NoFoe: return TEXT("眼前没有敌人，令先留着");
		default: return TEXT("");
		}
	}
}

// ---- The orders ---------------------------------------------------------------------------------------------------------------------

void FHataHud::HearKeys(bool bOn)
{
	const APlayerController* Player = bOn ? Ui.Player() : nullptr;
	AHataCharacter* Pawn = Player ? Cast<AHataCharacter>(Player->GetPawn()) : nullptr;
	if (KeysOf.Get() == Pawn) { return; }
	if (AHataCharacter* Old = KeysOf.Get()) { Old->OnOrder.RemoveAll(this); }
	KeysOf = Pawn;
	if (Pawn) { Pawn->OnOrder.AddRaw(this, &FHataHud::Refused); }
}

void FHataHud::Refused(hata::OrderKind Kind, hata::OrderBar Bar)
{
	if (Bar == hata::OrderBar::None || Bar == hata::OrderBar::NotHis || Bar == hata::OrderBar::Away) { return; }
	Orders.Barred = Kind;
	Orders.Why = Bar;
	Orders.BarredAge = 0.0f;
}

void FHataHud::TickOrders(float Seconds)
{
	HearKeys(true);
	Orders.BarredAge += Seconds;
	Orders.Changed += Seconds;
	const hata::Baton* Baton = Arena->World()->Orders();
	const int32 Left = Arena->OrdersLeft();
	if (!Baton || Left == INDEX_NONE)
	{
		Orders.Men.Reset();
		Orders.Left = INDEX_NONE;
		return;
	}
	if (Left != Orders.Left)
	{
		Orders.bMore = Left > Orders.Left;
		Orders.Changed = Orders.Left == INDEX_NONE ? 9.0f : 0.0f;
		Orders.Left = Left;
	}
	const bool bUnderWay = Baton->kind != hata::OrderKind::None;
	if (bUnderWay && (Orders.Since != Baton->since || Orders.Men.Num() != static_cast<int32>(Baton->sent.size())))
	{
		Orders.Since = Baton->since;
		Orders.Kind = Baton->kind;
		Orders.Men.Reset();
		for (const hata::OrderMan& Man : Baton->sent) { Orders.Men.Add({HataUnits::ToText(Man.id), Ui.Session() ? Ui.Session()->NameOf(Man.id) : FString()}); }
	}
	for (int32 I = 0; bUnderWay && I < Orders.Men.Num(); ++I) { Orders.Men[I].bFell |= Baton->sent[static_cast<size_t>(I)].fell; }
	for (const hata::WorldEvent& Event : Arena->FrameEvents())
	{
		if (Event.kind != hata::WorldEventKind::AllyFell) { continue; }
		for (FSentMan& Man : Orders.Men) { Man.bFell |= Man.Id == HataUnits::ToText(Event.id); }
	}
	Orders.MenFor = bUnderWay ? SentStays : FMath::Max(0.0f, Orders.MenFor - Seconds);
	if (Orders.MenFor <= 0.0f) { Orders.Men.Reset(); }
}

void FHataHud::PaintOrders(FHataPaint& Paint, const hata::Fighter& Me, float Right, float Bottom)
{
	const hata::CombatWorld* World = Arena->World();
	const hata::Baton* Baton = World->Orders();
	const int32 Left = Arena->OrdersLeft();
	OrdersBox = FBox2f(ForceInit);
	if (Left == INDEX_NONE || !Baton || Me.phase == hata::Phase::Dead)
	{
		return;
	}
	const float T = Paint.TextScale, Pitch = 106.0f * T, Radius = 30.0f, Letters = Paint.Legible(21.0f * T), Small = Paint.Legible(20.0f * T), KeySize = 27.0f * T;
	const float KeysY = Bottom - 18.0f * T, DiscsY = KeysY - 19.0f * T - 7.0f - Radius, HeadY = DiscsY - Radius - 25.0f * T, LineY = HeadY - 35.0f * T, From = Right - 3.0f * Pitch;
	const EHataDevice Device = Ui.Device();
	const bool bRefused = Orders.BarredAge < RefusedStays, bSpent = Left <= 0;
	const float Jolt = Orders.BarredAge < 0.35f ? FMath::Sin(Orders.BarredAge * 55.0f) * 5.0f * (1.0f - Orders.BarredAge / 0.35f) : 0.0f;

	// The line above. Whoever has pressed a key in vain reads first why.
	const bool bNobody = !bSpent && Baton->kind == hata::OrderKind::None && World->WhyNot(Me.id, hata::OrderKind::Volley) == hata::OrderBar::NoMen;
	// Before the last man, while he gives orders of his own, whoever has none left gets one back for one that he answers by hand. Nothing else would tell him.
	const hata::BossDef* Boss = Arena->Boss();
	const bool bComesBack = bSpent && Orders.Men.IsEmpty() && Boss && BossPhase < static_cast<int32>(Boss->phases.size()) && Boss->phases[static_cast<size_t>(BossPhase)].mechanic == "genkei_order";
	const FString Why = bRefused && Orders.Why != hata::OrderBar::Spent ? WhyWord(Orders.Why) : bNobody && Orders.Men.IsEmpty() ? WhyWord(hata::OrderBar::NoMen) : bComesBack ? TEXT("亲手答对他一道，就有人赶来") : TEXT("");
	const FString Count = bSpent ? FString(WhyWord(hata::OrderBar::Spent)) : FString::Printf(TEXT("还剩 %d 道令"), Left);
	const float CountWide = Paint.Width(Count, Letters, EHataFont::Bold), SlipsWide = Left * 15.0f, HeadWide = CountWide + (Left > 0 ? SlipsWide + 22.0f : 0.0f) + 44.0f;
	TArray<TPair<FString, bool>, TInlineAllocator<4>> Names;
	float NamesWide = 0.0f;
	const TCHAR* Does = TEXT("");
	if (Why.IsEmpty() && !Orders.Men.IsEmpty())
	{
		for (const FSentMan& Man : Orders.Men)
		{
			Names.Add({Man.Name, Man.bFell});
			NamesWide += Paint.Width(Man.Name, Letters, EHataFont::Bold) + 12.0f;
		}
		for (const FOrderLook& One : OrderLooks) { Does = One.Kind == Orders.Kind ? One.Does : Does; }
		NamesWide += Paint.Width(Does, Small, EHataFont::Bold) + 6.0f;
	}
	const float LineWide = Why.IsEmpty() ? NamesWide : Paint.Width(Why, Letters, EHataFont::Bold);

	Paint.Image(TEXT("Wash"), FMath::Min(From, Right - HeadWide) - 90.0f, HeadY - 58.0f * T, FMath::Max(3.0f * Pitch, HeadWide) + 220.0f, Bottom - HeadY + 96.0f * T, Thin(Ink, 0.42f));
	Paint.Soak(Right, HeadY, HeadWide, Letters, 0.74f, EHataAlign::Right);
	if (LineWide > 0.0f) { for (int32 I = 0; I < 2; ++I) { Paint.Soak(Right, LineY, LineWide, Letters, 0.66f, EHataAlign::Right); } }

	// How many. One that has just been given or won beats once.
	const float Beat = Orders.Changed < 0.5f ? 1.0f - Orders.Changed / 0.5f : 0.0f;
	const FLinearColor Counted = bSpent ? Between(OrderRed, Paper, bRefused && Orders.Why == hata::OrderBar::Spent ? 0.0f : 0.45f) : Between(Paper, Gold, Orders.bMore ? Beat : 0.0f);
	const float HeadX = Right + (Orders.Why == hata::OrderBar::Spent ? Jolt : 0.0f);
	Paint.Text(Count, HeadX, HeadY, Letters, EHataFont::Bold, Counted, EHataAlign::Right, 0.85f);
	const float SlipsX = HeadX - CountWide - 22.0f - SlipsWide;
	for (int32 I = 0; I < Left + (Beat > 0.0f && !Orders.bMore ? 1 : 0); ++I)
	{
		const bool bGone = I >= Left;                            // the one that has been given falls out of the row
		const float X = SlipsX + I * 15.0f, High = 24.0f, Y = HeadY - High * 0.5f + (bGone ? (1.0f - Beat) * 22.0f : 0.0f);
		Paint.Round(X, Y, 9.0f, High, 2.0f, Thin(Gold, bGone ? Beat : 1.0f), Hex(0x0E0B0A, bGone ? Beat * 0.8f : 0.8f), 1.5f);
		Paint.Fill(X + 3.0f, Y + 4.0f, 3.0f, 3.0f, Hex(0x3B2A12, bGone ? Beat : 1.0f));
	}
	Paint.Icon(TEXT("SchoolOrders"), HeadX - HeadWide + 15.0f, HeadY, 32.0f, bSpent ? Between(PaperDim, Paper, 0.3f) : Gold);

	for (int32 I = 0; I < UE_ARRAY_COUNT(OrderLooks); ++I)
	{
		const FOrderLook& One = OrderLooks[I];
		const bool bNow = Baton->kind == One.Kind, bReady = World->WhyNot(Me.id, One.Kind) == hata::OrderBar::None, bThis = bRefused && Orders.Barred == One.Kind;
		const float X = From + (I + 0.5f) * Pitch + (bThis ? Jolt : 0.0f);
		const FLinearColor Front = bNow ? Gold : bReady ? Paper : Between(PaperDim, Ink, 0.25f);
		Paint.Disc(X, DiscsY, Radius, OrderGround, bThis ? OrderRed : bNow ? Thin(Gold, 0.35f) : bReady ? Between(Gold, Paper, 0.3f) : Thin(PaperDim, 0.35f), bThis ? 3.4f : bReady ? 2.4f : 1.6f);
		if (bNow)
		{
			// What is left of it runs down, once they are at it; before that the ring only beats.
			const hata::OrdersDef& Def = Me.def.orders;
			const hata::Tick Whole = One.Kind == hata::OrderKind::Charge ? Def.charge.ticks : One.Kind == hata::OrderKind::Shield ? Def.shield.ticks : 0;
			hata::Tick Began = 0;
			for (const hata::OrderMan& Man : Baton->sent)
			{
				const hata::Tick His = One.Kind == hata::OrderKind::Charge ? Man.first : Man.busy;
				Began = !Man.back && His > 0 ? FMath::Max(Began, His) : Began;
			}
			const float Share = Whole > 0 && Began > 0 ? FMath::Clamp(1.0f - static_cast<float>(World->Now() - Began) / Whole, 0.0f, 1.0f) : 1.0f;
			Paint.Arc(X, DiscsY, Radius - 1.0f, 0.0f, Share, Thin(Gold, Began > 0 ? 1.0f : 0.55f + 0.45f * HataEase::Pulse(Paint.Now, 2.0f)), 4.4f);
		}
		Paint.Icon(One.Picture, X, DiscsY, 42.0f, Front);
		const FKey Key = Ui.KeyFor(One.Act);
		const float KeyWide = HataUiInput::KeyWidth(Paint, Key, Device, KeySize), WordWide = Paint.Width(One.Word, Small, EHataFont::Bold), All = KeyWide + 7.0f * T + WordWide;
		for (int32 Coat = 0; Coat < 2; ++Coat) { Paint.Soak(X - All * 0.5f, KeysY, All, Small, 0.62f); }
		HataUiInput::DrawKey(Paint, Key, Device, X - All * 0.5f, KeysY, KeySize, false, bReady || bNow ? 1.0f : 0.72f);
		Paint.Text(One.Word, X + All * 0.5f, KeysY, Small, EHataFont::Bold, bNow ? Between(Gold, Paper, 0.25f) : bReady ? Paper : Between(PaperDim, Paper, 0.2f), EHataAlign::Right, 0.85f);
	}

	if (!Why.IsEmpty())
	{
		Paint.Text(Why, Right, LineY, Letters, EHataFont::Bold, bComesBack ? Between(Gold, Paper, 0.4f) : bRefused ? OrderRed : Between(OrderRed, Paper, 0.45f), EHataAlign::Right, 0.9f);
	}
	else if (!Names.IsEmpty())
	{
		const float Before = Paint.Alpha;
		Paint.Alpha *= FMath::Min(1.0f, Orders.MenFor / 0.5f);
		float X = Right - NamesWide;
		for (const TPair<FString, bool>& One : Names)
		{
			const float Wide = Paint.Text(One.Key, X, LineY, Letters, EHataFont::Bold, One.Value ? Between(PaperDim, Paper, 0.3f) : Between(Gold, Paper, 0.55f), EHataAlign::Left, 0.9f);
			if (One.Value) { Paint.Fill(X - 4.0f, LineY, Wide + 8.0f, 1.8f, OrderRed); }      // struck out, as in his book
			X += Wide + 12.0f;
		}
		Paint.Text(Does, Right, LineY, Small, EHataFont::Bold, Paper, EHataAlign::Right, 0.85f);
		Paint.Alpha = Before;
	}
	OrdersBox = FBox2f(FVector2f(FMath::Min(From - 6.0f, Right - FMath::Max(HeadWide, LineWide) - 8.0f), (LineWide > 0.0f ? LineY : HeadY) - 18.0f * T), FVector2f(Paint.W, Bottom));
	ListBoxes.Add(OrdersBox);
}

// ---- The four questions ---------------------------------------------------------------------------------------------------------------
// In his last part he strikes four times in a row, each blow with an answer of its own, and stands open only for whoever has had the right one four times. The row
// under his bar has the signs that are over his head as well: which one is asked now, and which have been answered.

void FHataHud::TickQuestions()
{
	const hata::BossDef* Boss = Arena->Boss();
	const hata::Fighter* His = Boss ? BossShown() : nullptr;
	const bool bAsks = His && hata::InFight(*His) && BossPhase < static_cast<int32>(Boss->phases.size()) && Boss->phases[static_cast<size_t>(BossPhase)].mechanic == "genkei_alone";
	if (!bAsks)
	{
		Questions = {};
		return;
	}
	Questions.bShown = true;
	const FString Does = Arena->MechanicOf(His->id);
	FQuestion* Last = Questions.Asked > 0 ? &Questions.Four[Questions.Asked - 1] : nullptr;
	if (Last && Last->Is == EAsked::Now && His->phase == hata::Phase::Recovery && His->action.open) { Last->Is = EAsked::Right; }
	if (Does == Questions.Does) { return; }
	Questions.Does = Does;
	Questions.bAll = Does == TEXT("genkei_answered");
	if (Last && Last->Is == EAsked::Now) { Last->Is = Questions.bAll || His->phase == hata::Phase::Broken ? EAsked::Right : EAsked::Wrong; }
	const std::string Name = "move_" + HataUnits::ToStd(Does);
	const auto Move = std::find_if(His->def.moves.begin(), His->def.moves.end(), [&Name](const hata::MoveDef& One) { return One.id == Name; });
	if (!Does.StartsWith(TEXT("genkei_five_")) || Move == His->def.moves.end())
	{
		Questions.bRow = false;                                  // what has become of them stays there until he asks again
		return;
	}
	if (!Questions.bRow || Questions.Asked >= 4)
	{
		for (FQuestion& One : Questions.Four) { One = {}; }
		Questions.Asked = 0;
		Questions.bRow = true;
	}
	Questions.Four[Questions.Asked++] = {Move->telegraph, EAsked::Now};
}

void FHataHud::PaintQuestions(FHataPaint& Paint, float Left, float Wide, float MiddleY) const
{
	const float T = FMath::Min(Paint.TextScale, 1.15f), Size = 20.0f * T, Pitch = 58.0f, Radius = 19.0f, Middle = Left + Wide * 0.5f, Edge = Pitch * 2.0f + 14.0f;
	const FQuestion* Now = Questions.bRow && Questions.Asked > 0 && Questions.Four[Questions.Asked - 1].Is == EAsked::Now ? &Questions.Four[Questions.Asked - 1] : nullptr;
	const FString Whose = Questions.bAll ? TEXT("四问都答上了") : TEXT("他有四问");
	FString What = Questions.bAll ? TEXT("他露了空当，趁现在") : TEXT("全答对，他才露空当");
	if (Now)
	{
		switch (Now->Kind)
		{
		case hata::Telegraph::Heavy: What = TEXT("别挡，让开"); break;
		case hata::Telegraph::Undodgeable: What = TEXT("别闪，按住格挡"); break;
		case hata::Telegraph::Unparryable: What = TEXT("挡不住，闪开"); break;
		default: What = TEXT("挡也行，闪也行"); break;
		}
	}
	const float WhoseWide = Paint.Width(Whose, Size, EHataFont::Bold), WhatWide = Paint.Width(What, Size, EHataFont::Bold);
	const float From = Middle - Edge - WhoseWide - 18.0f, To = Middle + Edge + WhatWide + 18.0f;
	Paint.Round(From, MiddleY - 22.0f, To - From, 44.0f, 5.0f, Hex(0x0C0A09, 0.80f * InkUnder()));
	Paint.Text(Whose, Middle - Edge, MiddleY, Size, EHataFont::Bold, Questions.bAll ? Gold : Paper, EHataAlign::Right, 0.85f);
	Paint.Text(What, Middle + Edge, MiddleY, Size, EHataFont::Bold, Now ? Between(WarnColour(Now->Kind), Paper, 0.35f) : Questions.bAll ? Gold : Paper, EHataAlign::Left, 0.85f);
	for (int32 I = 0; I < 4; ++I)
	{
		const FQuestion& One = Questions.Four[I];
		const float X = Middle + (I - 1.5f) * Pitch;
		const bool bNow = One.Is == EAsked::Now, bRight = One.Is == EAsked::Right, bWrong = One.Is == EAsked::Wrong;
		const FLinearColor Colour = WarnColour(One.Kind);
		if (One.Is == EAsked::Open)
		{
			Paint.Disc(X, MiddleY, Radius - 5.0f, Hex(0x3A312B, 0.6f), Thin(PaperDim, 0.7f), 1.6f);
			continue;
		}
		Paint.Disc(X, MiddleY, Radius, Hex(0x171311, 0.95f), bNow ? Colour : bRight ? Gold : Thin(PaperDim, 0.6f), bRight || bNow ? 3.0f : 1.6f);
		Paint.Icon(WarnPicture(One.Kind), X, MiddleY, bNow ? 29.0f + 4.0f * HataEase::Pulse(Paint.Now, 2.2f) : 27.0f, bNow ? Colour : bRight ? Gold : Thin(PaperDim, 0.75f));
		// Told apart by more than the colour: a tick, or a stroke through it.
		if (bRight)
		{
			const TArray<FVector2f> Tick = {FVector2f(X + 6.0f, MiddleY + 11.0f), FVector2f(X + 12.0f, MiddleY + 17.0f), FVector2f(X + 23.0f, MiddleY + 1.0f)};
			Paint.Lines(Tick, Hex(0x0E0B0A), 7.0f);
			Paint.Lines(Tick, Paper, 3.2f);
		}
		else if (bWrong)
		{
			const TArray<FVector2f> Stroke = {FVector2f(X - 15.0f, MiddleY + 15.0f), FVector2f(X + 15.0f, MiddleY - 15.0f)};
			Paint.Lines(Stroke, Hex(0x0E0B0A), 7.0f);
			Paint.Lines(Stroke, OrderRed, 3.2f);
		}
	}
}
}
