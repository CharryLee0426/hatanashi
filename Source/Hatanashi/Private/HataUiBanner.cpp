// What the HUD shows of chapter 4: the banner that he plants, the one that a field fights over, the drum, the ferry and those who stay on the bank.
//
// His banner has its place above his name: one of four pictures that nobody can take for each other (rolled up on his back, planted, given up, cut
// down), the points of the pole, what the circle gives him while it does, and how long he has to wait. In the world a disc hangs over the pole as soon
// as he is three metres away, and goes to the rim of the picture when the pole is out of it. The circles on the ground are the effects' business.
// The banner of a field has a picture of its own, and beside it whose it is: a soldier's hat, or the white cord of those who have changed sides.
// Rules: Banner.cpp and Encounter.cpp in the core, DESIGN.md 2.5, 4.3 and 5.7.
#include "HataUiHud.h"
#include "HataArena.h"
#include "HataFighter.h"
#include "HataSession.h"
#include "HataUiLessons.h"
#include "HataUnits.h"
#include "Misc/ScopeExit.h"
#include <algorithm>

namespace HataUi
{
using namespace HataColour;
using namespace HataUiParts;

namespace
{
	constexpr double PoleTop = 425.0;                            // centimetres: a hand above the cloth
	constexpr float SeenFrom = 3.0f;                             // metres. Nearer than that he sees the pole itself
	constexpr float NameStays = 4.2f, NameComes = 0.25f, NameGoes = 0.6f;       // seconds
	constexpr int32 NamesAtOnce = 3;
	constexpr float StubbornStays = 0.9f;
	constexpr float UsefulStays = 1.0f;                          // men who come and go at the edge of what a banner feels must not make the words flicker
	const FLinearColor BannerGround = Hex(0x0E0B0A, 0.80f);

	int32 SecondsOf(int32 Ticks) { return FMath::Max(1, FMath::CeilToInt32(static_cast<float>(Ticks) / hata::kTicksPerSecond)); }
	FLinearColor Mixed(const FLinearColor& A, const FLinearColor& B, float T) { return FMath::Lerp(A, B, FMath::Clamp(T, 0.0f, 1.0f)); }

	// Two upright strokes: it has stopped, and what there is of it stays.
	void Stopped(FHataPaint& Paint, float X, float Y, float High, const FLinearColor& Colour)
	{
		for (const float Side : {-1.0f, 1.0f})
		{
			Paint.Fill(X + Side * High * 0.24f - High * 0.13f - 2.0f, Y - High * 0.5f - 2.0f, High * 0.26f + 4.0f, High + 4.0f, Hex(0x0C0A09, 0.9f));
			Paint.Fill(X + Side * High * 0.24f - High * 0.13f, Y - High * 0.5f, High * 0.26f, High, Colour);
		}
	}

	// A ring that fills. While it stands still it is broken into short strokes, so that nobody has to tell two colours apart.
	void Fills(FHataPaint& Paint, const FVector2f& At, float Radius, float Share, const FLinearColor& Colour, bool bStands)
	{
		Paint.Arc(At.X, At.Y, Radius, 0.0f, 1.0f, Hex(0x0E0B0A, 0.75f), 7.0f);
		constexpr int32 Strokes = 16;
		if (!bStands)
		{
			Paint.Arc(At.X, At.Y, Radius, 0.0f, Share, Colour, 4.2f);
			return;
		}
		for (int32 I = 0; I < Strokes && I < Share * Strokes; ++I) { Paint.Arc(At.X, At.Y, Radius, (I + 0.2f) / Strokes, FMath::Min(Share, (I + 0.7f) / Strokes), Colour, 4.2f); }
	}
}

// ---- What there is to know of it --------------------------------------------------------------------------------------------------------

void FHataHud::TickBanner(float Seconds)
{
	const hata::CombatWorld* World = Arena->World();
	const hata::Fighter* Me = Arena->PlayerState();
	Banner.Chipped += Seconds;
	StubbornAge += Seconds;
	TickPrice(Seconds);
	const hata::FieldState* Field = World->Field();
	// Once he fights alone nobody can win it any more, and it only stands there.
	// Nor when he carries it into a part in which he plants it no more.
	const hata::BossDef* Boss = Arena->Boss();
	const std::string_view Part = Boss && BossPhase < static_cast<int32>(Boss->phases.size()) ? std::string_view(Boss->phases[static_cast<size_t>(BossPhase)].mechanic) : std::string_view();
	bFieldRow = Field && Boss && Part != "genkei_order" && Part != "genkei_alone" && (Field->owner != hata::FieldOwner::Nobody || Field->open || Field->carried || Field->prop == 0);
	for (const hata::WorldEvent& Event : Arena->FrameEvents())
	{
		if (Event.kind == hata::WorldEventKind::AllyFell) { SomebodyFell(HataUnits::ToText(Event.id)); }
	}
	if (!Me || !Me->def.canPlant)
	{
		Banner.Is = EPole::None;
		return;
	}
	const hata::Prop* Pole = World->BannerOf(Me->id);
	const int32 Carries = Arena->Boons() ? static_cast<int32>(Arena->Boons()->CarriedFor()) : 0;
	CarriedWhole = Carries > 0 ? FMath::Max(CarriedWhole, Carries) : 0;
	// How he has lost it shows in how long he has to wait: longest when it was cut down.
	Banner.Whole = Me->plant.wait > Banner.Wait ? Me->plant.wait : Me->plant.wait > 0 ? Banner.Whole : 0;
	Banner.Wait = Me->plant.wait;
	Banner.Is = Pole ? (Pole->given ? EPole::Given : EPole::Stands) : Banner.Whole > Me->def.banner.decoyCooldown ? EPole::Down : EPole::Carried;
	Banner.Chipped = Pole && Pole->hitsLeft < Banner.Points ? 0.0f : Banner.Chipped;
	Banner.Points = Pole ? Pole->hitsLeft : 0;
	Banner.bInside = Pole && hata::Length(Me->position - Pole->position) <= Me->def.banner.radius;
	Banner.bHelps = World->InBanner(Me->id);
	Banner.Foes = static_cast<int32>(std::count_if(World->Fighters().begin(), World->Fighters().end(), [](const hata::Fighter& F) { return F.team == hata::Team::Enemy && hata::StillCounts(F) && !F.unseen; }));
	Banner.Useful = PlantHelps(*Me) ? UsefulStays : Banner.Foes == 0 ? 0.0f : FMath::Max(0.0f, Banner.Useful - Seconds);
}

// What a banner can do is in Banner.cpp and Encounter.cpp of the core: help him against several, hold a camp, win another banner, take the drum's voice away
// and the strength from the circle in which Higaki stands. Beside one man alone it does nothing, unless it burns when it falls or he can be lured with it.
// And whoever is better off as long as he has not planted it in this room is not told to, except where the room asks for it.
bool FHataHud::PlantHelps(const hata::Fighter& Me) const
{
	const hata::CombatWorld* World = Arena->World();
	const hata::BannerDef& Def = Me.def.banner;
	int32 Near = 0;
	bool bDrum = false, bLured = false;                          // a boss does not strike at a banner that has been given up
	for (const hata::Fighter& F : World->Fighters())
	{
		if (F.team != hata::Team::Enemy || !hata::InFight(F) || F.unseen) { continue; }
		const float Away = hata::Length(F.position - Me.position);
		Near += Away <= Def.feltWithin;
		bLured |= Away <= Def.feltWithin && !IsBoss(F);
		bDrum |= Away <= Def.radius && Arena->MechanicOf(F.id).StartsWith(TEXT("drum_"));
	}
	const bool bAsked = bGoal && !Ended, bHold = bAsked && Goal.kind == hata::EncounterKind::HoldBanner;
	const hata::PointDef* Theirs = bAsked && Goal.kind == hata::EncounterKind::Seize ? FirstPoint("banner") : nullptr;
	const hata::FieldState* Field = bFieldRow && Banner.Foes > 0 ? World->Field() : nullptr;
	const float ToField = Field && Field->prop != 0 ? hata::Length(Field->at - Me.position) : 1000.0f;
	const bool bWins = Theirs ? hata::Length(Theirs->at - Me.position) <= Def.radius : Field && Field->open && Field->owner != hata::FieldOwner::Player && ToField <= Def.radius;
	const bool bMeet = Field && Field->owner == hata::FieldOwner::Enemy && Field->circle > 0.0f && ToField <= Def.radius + Field->circle;
	if (bHold || bWins || bMeet) { return true; }
	if (Arena->Boons() && Arena->Boons()->BannerFree()) { return false; }
	return bDrum || Near >= Def.needs || (bLured && HasBoon(TEXT("boon_bait_cloth"))) || (Near > 0 && HasBoon(TEXT("boon_fallen_fire")));
}

// Asked of the rules and not of what the drummer is doing: the beat is in their ears while he lifts his sticks for the next one, and while he walks.
bool FHataHud::HearsDrum(const hata::Fighter& F) const
{
	return Arena.IsValid() && F.team == hata::Team::Enemy && hata::InFight(F) && Arena->HearsDrum(F.id);
}

// His cut has met somebody who goes on with his blow all the same. That has to be said on the spot, or he learns it by dying.
void FHataHud::HeardCut(const FHataHit& Hit)
{
	const hata::Fighter* Him = Hit.bPlayerAttacks && Hit.Event.outcome == hata::HitOutcome::Hit && Arena->World() ? Arena->World()->Find(Hit.Event.target) : nullptr;
	if (Him && Him->phase == hata::Phase::Startup && Him->staggerImmune > 0 && HearsDrum(*Him)) { GoesOn(Him->id); }
}

void FHataHud::GoesOn(hata::FighterId Who)
{
	Stubborn = Who;
	StubbornAge = 0.0f;
}

void FHataHud::SomebodyFell(const FString& Id)
{
	const UHataSession* Session = Id.StartsWith(TEXT("ally_")) ? Ui.Session() : nullptr;
	const FString Name = Session ? Session->NameOf(HataUnits::ToStd(Id)) : Id;
	if (!Name.IsEmpty()) { Fell.Add({Name}); }
}

FHataHud::EWin FHataHud::Winning(const hata::Vec2& At, float Radius, hata::Tick Quiet) const
{
	const hata::CombatWorld* World = Arena->World();
	const hata::Fighter* Me = Arena->PlayerState();
	const hata::Prop* Own = Me ? World->BannerOf(Me->id) : nullptr;
	if (!Me) { return EWin::Away; }
	if (Own && !Own->given && hata::Length(Own->position - At) <= Me->def.banner.radius) { return EWin::ByBanner; }
	return World->Wins(*Me, At, Radius, Quiet) ? EWin::Wins : hata::Length(Me->position - At) <= Radius ? EWin::Struck : EWin::Away;
}

bool FHataHud::HasBoon(const TCHAR* Id) const
{
	return Ui.Facts().Boons.ContainsByPredicate([Id](const FHataBoonLine& One) { return One.Id == Id; });
}

// ---- Above his name -------------------------------------------------------------------------------------------------------------------

void FHataHud::PaintBanner(FHataPaint& Paint, const hata::Fighter& Me, float Left, float Bottom)
{
	if (Banner.Is == EPole::None || Me.phase == hata::Phase::Dead)
	{
		return;
	}
	const hata::CombatWorld* World = Arena->World();
	const hata::Prop* Pole = World->BannerOf(Me.id);
	const float T = Paint.TextScale, Radius = 27.0f, Y = Bottom - 62.0f - 27.0f - 24.0f * T - Radius, X = Left + Radius, WordsX = Left + Radius * 2.0f + 16.0f;
	const float Size = Paint.Legible(21.0f * T), Small = Paint.Legible(20.0f * T);
	const bool bGivesUp = Me.plant.held > 0;
	// Nothing twice: a room that has him stand by his banner says above what is wrong with it, and the line that teaches says what to do about it.
	const bool bToldAbove = bGoal && Goal.kind == hata::EncounterKind::HoldBanner, bNobody = Banner.Foes == 0, bTaught = Ui.Lessons().OnShow() == EHataLesson::BannerFar && !AtTheBoat();
	const FLinearColor Bright = Mixed(Gold, Paper, 0.25f);

	FName Picture = TEXT("BannerRolled");
	FString Word, More;
	FLinearColor Colour = Paper;
	switch (Banner.Is)
	{
	case EPole::Stands:
		Picture = TEXT("SchoolBanner");
		if (bGivesUp) { Word = TEXT("正在弃旗"); More = TEXT("一松手，就不弃了"); Colour = Mixed(CinnabarBright, Paper, 0.48f); }
		else if (Banner.bHelps) { Word = TEXT("旗护着你"); More = TEXT("回气快　挡得省　打得沉"); Colour = Bright; }
		else if (bNobody) { Word = TEXT("旗立着"); Colour = Mixed(PaperDim, Paper, 0.4f); }      // nothing is left that it could help against, so nothing calls him back to it either
		else if (Banner.bInside) { Word = TEXT("旗立着"); More = bToldAbove ? TEXT("") : TEXT("附近敌人少，它还帮不上"); }
		else { Word = TEXT("你在圈外"); More = bToldAbove || bTaught ? TEXT("") : TEXT("回到旗边，它才护得着你"); }
		break;
	case EPole::Given:
		Picture = TEXT("BannerLeft");
		Word = TEXT("旗弃了");
		More = FString::Printf(TEXT("引开近处的敌人，还有 %d 秒"), SecondsOf(Me.plant.back - World->Now()));
		break;
	case EPole::Down:
		Picture = TEXT("BannerDown");
		Word = TEXT("旗倒了");
		More = bToldAbove ? FString() : FString::Printf(TEXT("%d 秒后能再立"), SecondsOf(Me.plant.wait));
		Colour = Mixed(CinnabarBright, Paper, 0.48f);
		break;
	default:
		Word = Me.plant.wait > 0 ? TEXT("旗在背上") : Banner.Useful > 0.0f ? TEXT("可以立旗") : TEXT("");       // where it would do nothing only the picture is there
		More = Me.plant.wait > 0 && !bToldAbove ? FString::Printf(TEXT("%d 秒后能再立"), SecondsOf(Me.plant.wait)) : FString();
		Colour = Me.plant.wait > 0 || Banner.Useful <= 0.0f ? Mixed(PaperDim, Paper, 0.4f) : Bright;
		break;
	}
	const float WordWide = Paint.Width(Word, Size, EHataFont::Bold), MoreWide = More.IsEmpty() ? 0.0f : Paint.Width(More, Small, EHataFont::Bold);
	const float Row = FMath::Max(14.0f * T, Small * 0.66f), WordY = More.IsEmpty() ? Y : Y - Row, MoreY = Y + Row;
	if (!Word.IsEmpty())
	{
		Paint.Image(TEXT("Wash"), Left - 90.0f, Y - 62.0f, FMath::Max(420.0f, MoreWide + 260.0f), 128.0f, Thin(Ink, 0.45f));
		for (int32 I = 0; I < 2; ++I) { Paint.Soak(WordsX, WordY, WordWide, Size, 0.62f); }
	}
	if (!More.IsEmpty()) { for (int32 I = 0; I < 2; ++I) { Paint.Soak(WordsX, MoreY, MoreWide, Small, 0.66f); } }

	// The ring: how much is left of the wait, of the time as a decoy, or how far he has come with giving it up.
	const bool bLies = Banner.Is == EPole::Down;
	Paint.Disc(X, Y, Radius, BannerGround, Thin(Colour, Banner.Is == EPole::Stands && Banner.bHelps ? 1.0f : 0.45f), Banner.bHelps ? 3.0f : 1.6f);
	if (Me.plant.wait > 0 && Banner.Whole > 0) { Paint.Arc(X, Y, Radius - 1.0f, 0.0f, 1.0f - static_cast<float>(Me.plant.wait) / Banner.Whole, bLies ? Colour : Paper, 4.0f); }
	else if (Banner.Is == EPole::Given) { Paint.Arc(X, Y, Radius - 1.0f, 0.0f, FMath::Clamp(static_cast<float>(Me.plant.back - World->Now()) / FMath::Max(1, static_cast<int32>(Me.def.banner.decoyTicks)), 0.0f, 1.0f), Paper, 4.0f); }
	else if (bGivesUp) { Fills(Paint, FVector2f(X, Y), Radius + 1.0f, static_cast<float>(Me.plant.held) / FMath::Max(1, static_cast<int32>(Me.def.banner.holdTicks)), CinnabarBright, false); }
	const float Beat = Banner.Is == EPole::Stands && Banner.Chipped < 0.3f ? 1.0f + 0.35f * (1.0f - Banner.Chipped / 0.3f) : 1.0f;
	Paint.Icon(Picture, X, Y, 36.0f * Beat, Colour);
	Paint.Text(Word, WordsX, WordY, Size, EHataFont::Bold, Colour, EHataAlign::Left, 0.85f);
	if (Pole && Banner.Is == EPole::Stands) { PaintPoints(Paint, WordsX + WordWide + 18.0f, WordY, *Pole); }
	Paint.Text(More, WordsX, MoreY, Small, EHataFont::Bold, Paper, EHataAlign::Left, 0.85f);

	// The boons that live on this banner, in a row behind the words. Their place does not move with the words.
	const hata::BoonEffects* Boons = Arena->Boons();
	float BadgeX = FMath::Max(Left + 318.0f * T, WordsX + FMath::Max(WordWide + (Pole ? 24.0f + 15.0f * Pole->def.hits : 0.0f), MoreWide) + 20.0f);
	const float Letters = 18.0f * T;
	const auto Badge = [&](const TCHAR* Name, FName Sign, float Share, bool bWhole, const FLinearColor& Tint)
	{
		const float Room = FMath::Max(42.0f, Paint.Width(Name, Letters, EHataFont::Bold)), Middle = BadgeX + Room * 0.5f;
		Paint.Disc(Middle, Y - 7.0f, 19.0f, BannerGround, Thin(PaperDim, 0.45f), 1.6f);
		Paint.Arc(Middle, Y - 7.0f, 18.5f, 0.0f, Share, Tint, bWhole ? 3.2f : 2.6f);
		if (!Sign.IsNone()) { Paint.Icon(Sign, Middle, Y - 7.0f, 26.0f, Tint); }
		for (int32 I = 0; I < 2; ++I) { Paint.Soak(Middle, Y + 27.0f, Paint.Width(Name, Letters, EHataFont::Bold), Letters, 0.72f, EHataAlign::Centre); }
		Paint.Text(Name, Middle, Y + 27.0f, Letters, EHataFont::Bold, Mixed(Tint, Paper, 0.45f), EHataAlign::Centre, 0.85f);
		BadgeX += Room + 14.0f;
		return Middle;
	};
	if (!Boons) { return; }
	if (const int32 Names = Boons->Names(); Names > 0)
	{
		// The number itself, as it would be sewn on; four stretches of the ring, one for each name.
		const float Middle = Badge(TEXT("绣名"), NAME_None, 0.0f, true, Gold);
		for (int32 I = 0; I < 4; ++I) { Paint.Arc(Middle, Y - 7.0f, 18.5f, I * 0.25f + 0.03f, I * 0.25f + 0.22f, I < Names ? Gold : Thin(PaperDim, 0.35f), I < Names ? 3.6f : 2.0f); }
		Paint.Text(CountWord(Names), Middle, Y - 7.0f, 25.0f, EHataFont::Brush, Mixed(Gold, Paper, 0.35f), EHataAlign::Centre);
	}
	if (HasBoon(TEXT("boon_carried_banner")) && Banner.Is == EPole::Carried)
	{
		// The ring is the share of the circle that goes with him: all of it at first, and then half for good.
		const float Lasts = static_cast<float>(Boons->CarriedFor()) / FMath::Max(CarriedWhole, 1);
		Badge(TEXT("背旗"), TEXT("BannerRolled"), 0.5f + 0.5f * FMath::Clamp(Lasts, 0.0f, 1.0f), Boons->CarriedFor() > 0, Boons->CarriedFor() > 0 ? Gold : Mixed(Gold, PaperDim, 0.5f));
	}
	if (Boons->BannerFree())
	{
		const float Middle = Badge(TEXT("不举旗"), TEXT("BannerRolled"), 1.0f, true, Mixed(Gold, Paper, 0.2f));
		Paint.Lines({FVector2f(Middle - 12.0f, Y - 19.0f), FVector2f(Middle + 12.0f, Y + 5.0f)}, Hex(0x0E0B0A, 0.95f), 6.5f);
		Paint.Lines({FVector2f(Middle - 12.0f, Y - 19.0f), FVector2f(Middle + 12.0f, Y + 5.0f)}, Paper, 2.6f);
	}
	if (Boons->Hedges()) { Badge(TEXT("枪列"), TEXT("SchoolSpear"), 1.0f, true, Gold); }
}

// The points of the pole: whole ones filled, lost ones only an outline.
void FHataHud::PaintPoints(FHataPaint& Paint, float Left, float Y, const hata::Prop& Pole) const
{
	for (int32 I = 0; I < Pole.def.hits; ++I)
	{
		const float X = Left + I * 15.0f;
		const bool bWhole = I < Pole.hitsLeft;
		Paint.Fill(X - 1.5f, Y - 10.5f, 13.0f, 21.0f, Hex(0x0C0A09, 0.88f));
		Paint.Round(X, Y - 9.0f, 10.0f, 18.0f, 1.0f, bWhole ? Hex(0xE9D9A6) : FLinearColor::Transparent, bWhole ? FLinearColor::Transparent : PaperDim, bWhole ? 0.0f : 1.4f);
	}
}

// ---- Over the poles --------------------------------------------------------------------------------------------------------------------

bool FHataHud::PoleInView(const FHataPaint& Paint, const hata::Vec2& Foot, FVector& Top, FVector2f& At) const
{
	hata::PointDef Place;
	Place.at = Foot;
	FVector2f Middle;
	Top = Over(Place, PoleTop);
	const FBox2f Picture(FVector2f(30.0f, 60.0f), FVector2f(Paint.W - 30.0f, Paint.H - 90.0f));
	return Project(Paint, Over(Place, 130.0), Middle) && Picture.IsInside(Middle) && Project(Paint, Top, At);
}

// The name of the room comes first: what would lie on it waits until it has gone.
float FHataHud::BesideName(FHataPaint& Paint, const FVector2f& At) const
{
	const float Named = RoomNameShown();
	return Named > 0.0f && RoomNameBox(Paint).Intersect(FBox2f(At - FVector2f(38.0f, 34.0f), At + FVector2f(46.0f, 58.0f))) ? 1.0f - Named : 1.0f;
}

// Both poles, his own first: when both are out of view on the same side the other one moves aside.
void FHataHud::PaintPoles(FHataPaint& Paint, const hata::Fighter& Me)
{
	const float Whole = Paint.Alpha;
	PoleBoxes.Reset();
	TArray<FBox2f, TInlineAllocator<24>> Taken = Warned(Paint);
	ON_SCOPE_EXIT { Paint.Alpha = Whole; };
	struct FHung { FVector2f At = FVector2f::ZeroVector; bool bAbove = false, bShown = false; };      // bAbove: its points are above the disc
	// Cells: how far from the middle of the disc its points are. bOwned: with the small picture of whose it is.
	const auto Hang = [&](const hata::Vec2& Foot, FName Picture, float Size, const FLinearColor& Colour, bool bRing, int32 Points, float Cells, bool bOwned)
	{
		FHung Hung;
		FVector Top;
		FVector2f Rough;
		// Of a pole that stands so near that its top is above the picture, the disc hangs at the upper edge.
		const float Highest = TopOfMarks() + Size * 0.5f;
		const bool bThere = PoleInView(Paint, Foot, Top, Rough);
		const float Down = bThere && Rough.Y < Highest ? Highest - Rough.Y : 0.0f;
		// Its points are below the disc, or above it when the wedge that shows the way is there.
		float Radians = 0.0f;
		if (!bThere) { Rim(Paint, Top, Rough, Radians); }
		Hung.bAbove = !bThere && FMath::Cos(Radians) < -0.2f;
		const float Side = Hung.bAbove ? -1.0f : 1.0f, Half = Points * 7.5f + 1.5f;
		FBox2f Hangs(FVector2f(-30.0f, -30.0f), FVector2f(30.0f, 30.0f));       // the ring that fills
		if (Points > 0) { Hangs += FBox2f(FVector2f(-Half, Side * Cells - 10.5f), FVector2f(Half, Side * Cells + 10.5f)); }
		if (bOwned) { Hangs += FBox2f(FVector2f(7.0f, Side * 19.0f - 14.0f), FVector2f(35.0f, Side * 19.0f + 14.0f)); }
		const FToken Token = PlaceToken(Paint, Top, Size, true, Taken, Hangs, Down, Down > 0.0f);
		if (!Token.bShown) { return Hung; }                      // warnings everywhere: they count for more, and they are soon gone
		Paint.Alpha = Token.bThere ? Whole * BesideName(Paint, Token.At) : Whole;
		DrawToken(Paint, Token, Picture, Size, Colour, 1.0f, bRing);
		PoleBoxes.Add(Token.Takes.ExpandBy(6.0f));
		Taken.Add(PoleBoxes.Last());
		Hung.At = Token.At;
		Hung.bShown = true;
		return Hung;
	};
	const hata::Prop* Pole = Banner.Is == EPole::Stands || Banner.Is == EPole::Given ? Arena->World()->BannerOf(Me.id) : nullptr;
	if (Pole)
	{
		const bool bGiven = Banner.Is == EPole::Given;
		FVector Top;
		FVector2f At;
		const bool bNear = hata::Length(Me.position - Pole->position) <= SeenFrom && PoleInView(Paint, Pole->position, Top, At);
		if (!bNear)
		{
			const FHung Hung = Hang(Pole->position, bGiven ? TEXT("BannerLeft") : TEXT("SchoolBanner"), 34.0f, bGiven ? PaperDim : Banner.bHelps ? Mixed(Gold, Paper, 0.25f) : Paper, !bGiven, bGiven ? 0 : Pole->def.hits, 38.0f, false);
			if (Hung.bShown && Me.plant.held > 0) { Fills(Paint, Hung.At, 26.0f, static_cast<float>(Me.plant.held) / FMath::Max(1, static_cast<int32>(Me.def.banner.holdTicks)), CinnabarBright, false); }
			if (Hung.bShown && !bGiven) { PaintPoints(Paint, Hung.At.X - Pole->def.hits * 7.5f + 2.0f, Hung.At.Y + (Hung.bAbove ? -38.0f : 38.0f), *Pole); }
		}
	}
	// That of the field, or of the camp that he is to take it from.
	const hata::FieldState* Field = bFieldRow ? Arena->World()->Field() : nullptr;
	const hata::PointDef* Theirs = bGoal && !Ended && Goal.kind == hata::EncounterKind::Seize ? FirstPoint("banner") : nullptr;
	if ((!Field || Field->prop == 0) && !Theirs)
	{
		return;
	}
	const hata::Vec2 Foot = Theirs ? Theirs->at : Field->at;
	const hata::FieldOwner Owner = Theirs ? hata::FieldOwner::Enemy : Field->owner;
	const bool bOpen = Theirs || (Field->open && Owner != hata::FieldOwner::Player);
	const EWin Win = bOpen ? (Theirs ? Winning(Foot, Goal.radius, hata::FieldDef().quiet) : Winning(Foot, Field->def.radius, Field->def.quiet)) : EWin::Away;
	const float Share = !bOpen ? 0.0f : Theirs ? FMath::Clamp(GoalState.progress, 0.0f, 1.0f) : static_cast<float>(Field->progress) / FMath::Max(1, static_cast<int32>(Field->def.ticks));
	const bool bCounts = Win == EWin::Wins || Win == EWin::ByBanner;
	const FLinearColor Colour = Owner == hata::FieldOwner::Player ? Paper : bCounts ? Mixed(Gold, Paper, 0.25f) : Mixed(Hex(0xF0745C), Paper, Owner == hata::FieldOwner::Enemy ? 0.15f : 0.75f);
	const hata::Prop* His = Field && !Theirs && Field->circle > 0.0f ? Arena->World()->FindProp(Field->prop) : nullptr;
	const FHung Hung = Hang(Foot, TEXT("FieldFlag"), 34.0f, Colour, bCounts, His ? His->def.hits : 0, 44.0f, Owner != hata::FieldOwner::Nobody);
	if (!Hung.bShown)
	{
		return;
	}
	const float Side = Hung.bAbove ? -1.0f : 1.0f;
	if (Share > 0.0f) { Fills(Paint, Hung.At, 26.0f, Share, Gold, !bCounts); }
	PaintOwner(Paint, Owner, Hung.At.X + 21.0f, Hung.At.Y + Side * 19.0f, 24.0f);
	if (His && His->def.hits > 0) { PaintPoints(Paint, Hung.At.X - His->def.hits * 7.5f + 2.0f, Hung.At.Y + Side * 44.0f, *His); }
}

void FHataHud::PaintOwner(FHataPaint& Paint, hata::FieldOwner Owner, float X, float Y, float Size) const
{
	if (Owner == hata::FieldOwner::Nobody)
	{
		return;
	}
	const bool bHis = Owner == hata::FieldOwner::Player;
	Paint.Disc(X, Y, Size * 0.5f + 2.0f, bHis ? Hex(0x26221E) : Hex(0x5A1810), Thin(Paper, 0.75f), 1.2f);
	Paint.Icon(bHis ? TEXT("Cord") : TEXT("Hat"), X, Y, Size, Paper);
}

// ---- Under the bar of the boss --------------------------------------------------------------------------------------------------------

// Whose the banner of the field is, who fights for it, and what he can do about it now.
void FHataHud::PaintFieldRow(FHataPaint& Paint, float Left, float Wide, float MiddleY)
{
	const hata::CombatWorld* World = Arena->World();
	const hata::FieldState* Field = World->Field();
	if (!Field)
	{
		return;
	}
	const float T = FMath::Min(Paint.TextScale, 1.15f), Size = 20.0f * T, Gauge = 190.0f, After = 34.0f, Middle = Left + Wide * 0.5f, Room = Wide * 0.5f - Gauge * 0.5f - After - 2.0f;      // After: from the gauge to the words behind it, with room for the strokes that say it has stopped
	const hata::Prop* Pole = Field->prop != 0 ? World->FindProp(Field->prop) : nullptr;
	const hata::Fighter* Lord = World->Find(Field->lord);
	const bool bFell = Field->prop == 0 && !Field->carried, bHisCircle = Pole && Field->circle > 0.0f, bOpen = Pole && Field->open && Field->owner != hata::FieldOwner::Player;
	const EWin Win = bOpen ? Winning(Field->at, Field->def.radius, Field->def.quiet) : EWin::Away;
	FString Whose, What;
	FLinearColor Said = Paper;
	// Always what he can do about it now, and not only how things stand.
	const bool bDazed = Lord && (Lord->phase == hata::Phase::Stagger || Lord->phase == hata::Phase::Broken);
	if (bFell) { Whose = TEXT("旗倒了"); What = bDazed ? TEXT("他愣住了，趁现在") : TEXT("他得回去扛起来"); Said = bDazed ? Mixed(Gold, Paper, 0.3f) : Paper; }
	else if (Field->carried) { Whose = TEXT("旗在他手里"); What = TEXT("等他插下，去砍旗杆"); }
	else if (bHisCircle) { Whose = TEXT("旗是他的"); What = Lord && Lord->fieldRegen > 0.0f ? TEXT("砍旗杆，或者引他出圈") : TEXT("他离了旗，趁现在"); Said = Lord && Lord->fieldRegen > 0.0f ? Paper : Mixed(Gold, Paper, 0.3f); }
	else if (Field->owner == hata::FieldOwner::Player) { Whose = TEXT("旗是你的"); What = TEXT("他们替你打"); Said = Mixed(Gold, Paper, 0.3f); }
	else
	{
		Whose = Field->owner == hata::FieldOwner::Enemy ? TEXT("旗是他们的") : TEXT("旗还没主");
		What = Win == EWin::Wins ? TEXT("站住，正在夺") : Win == EWin::ByBanner ? TEXT("你的旗替你夺着") : Win == EWin::Struck ? TEXT("挨了刀，缓一缓再夺") : TEXT("去旗边站住");
		Said = Win == EWin::Struck ? Mixed(Hex(0xF0745C), Paper, 0.35f) : Win == EWin::Away ? Paper : Mixed(Gold, Paper, 0.3f);
	}
	const auto Fits = [&](const FString& Words, float Wider) { return FMath::Min(Size, Size * Wider / FMath::Max(1.0f, Paint.Width(Words, Size, EHataFont::Bold))); };
	const float WhoseSize = Fits(Whose, Room - 40.0f), WhatSize = Fits(What, Room), WhoseWide = Paint.Width(Whose, WhoseSize, EHataFont::Bold), WhatWide = Paint.Width(What, WhatSize, EHataFont::Bold);
	const float From = Middle - Gauge * 0.5f - 22.0f - WhoseWide - 62.0f, To = Middle + Gauge * 0.5f + After + WhatWide + 14.0f;
	Paint.Round(From, MiddleY - 20.0f, To - From, 40.0f, 5.0f, Hex(0x0C0A09, 0.80f * InkUnder()));
	Paint.Icon(bFell ? TEXT("BannerDown") : TEXT("FieldFlag"), From + 26.0f, MiddleY, 30.0f, Paper);
	PaintOwner(Paint, Field->owner, From + 42.0f, MiddleY + 9.0f, 17.0f);
	Paint.Text(Whose, Middle - Gauge * 0.5f - 22.0f, MiddleY, WhoseSize, EHataFont::Bold, Paper, EHataAlign::Right, 0.85f);
	Paint.Text(What, Middle + Gauge * 0.5f + After, MiddleY, WhatSize, EHataFont::Bold, Said, EHataAlign::Left, 0.85f);
	if (bHisCircle)
	{
		PaintPoints(Paint, Middle - Pole->def.hits * 7.5f + 2.0f, MiddleY, *Pole);
	}
	else if (bOpen)
	{
		const float Share = FMath::Clamp(static_cast<float>(Field->progress) / FMath::Max(1, static_cast<int32>(Field->def.ticks)), 0.0f, 1.0f);
		Paint.Fill(Middle - Gauge * 0.5f - 2.0f, MiddleY - 8.0f, Gauge + 4.0f, 16.0f, Hex(0x3A312B, 0.95f));
		Paint.Part(TEXT("Bar"), Middle - Gauge * 0.5f, MiddleY - 6.0f, Gauge * Share, 12.0f, FBox2f(FVector2f(0, 0), FVector2f(Share, 1)), Gold);
		if (Share > 0.0f && Win != EWin::Wins && Win != EWin::ByBanner) { Stopped(Paint, Middle + Gauge * 0.5f + After * 0.5f, MiddleY, 20.0f, Paper); }
	}
	else
	{
		// Those who fight for it, one small man each.
		int32 Men = 0;
		for (const hata::FighterId Id : Field->men)
		{
			const hata::Fighter* Man = World->Find(Id);
			Men += Man && hata::InFight(*Man) && (Field->owner == hata::FieldOwner::Player) == (Man->team == hata::Team::Player) ? 1 : 0;
		}
		Men = FMath::Min(Men, 8);
		for (int32 I = 0; I < Men; ++I) { Paint.Icon(TEXT("Man"), Middle + (I - (Men - 1) * 0.5f) * 23.0f, MiddleY, 22.0f, Field->owner == hata::FieldOwner::Player ? Paper : Hex(0xF0745C)); }
	}
}

// ---- What a room asks for ------------------------------------------------------------------------------------------------------------

const TCHAR* FHataHud::BannerGoal(FString& Words, FLinearColor& Colour, bool& bAlarm) const
{
	const FLinearColor Bright = Mixed(Gold, Paper, 0.3f);
	const hata::Fighter* Me = Arena->PlayerState();
	bAlarm = false;
	Colour = Paper;
	if (Goal.kind == hata::EncounterKind::HoldBanner)
	{
		const int32 Wait = Me ? static_cast<int32>(Me->plant.wait) : 0;
		if (Ended == 1) { Words = TEXT("守住了"); Colour = Bright; }
		else if (Ended == 2) { Words = TEXT("人都倒了，旗没守满"); }
		else if (Banner.Is == EPole::Stands && Banner.bInside) { Words = FString::Printf(TEXT("别出圈，再守 %d 秒"), SecondsOf(GoalState.left)); Colour = Bright; }
		else if (Banner.Is == EPole::Stands) { Words = TEXT("你在圈外，不算数"); bAlarm = true; }
		else if (Banner.Is == EPole::Given) { Words = TEXT("弃了的旗不算数"); bAlarm = true; }
		else if (Wait > 0) { Words = FString::Printf(TEXT("%s%d 秒后再立"), Banner.Is == EPole::Down ? TEXT("旗倒了，") : TEXT(""), SecondsOf(Wait)); bAlarm = Banner.Is == EPole::Down; }
		else { Words = TEXT("立起旗，守在圈里"); }
		return TEXT("守旗");
	}
	if (Goal.kind == hata::EncounterKind::Seize)
	{
		const hata::PointDef* Point = FirstPoint("banner");
		const EWin Win = Point ? Winning(Point->at, Goal.radius, hata::FieldDef().quiet) : EWin::Away;
		if (Ended == 1) { Words = TEXT("旗夺下来了"); Colour = Bright; }
		else if (Ended == 2) { Words = TEXT("人都倒了，旗没夺下"); }
		else if (Win == EWin::ByBanner) { Words = TEXT("你的旗插在边上，替你夺着"); Colour = Bright; }
		else if (Win == EWin::Wins) { Words = TEXT("站住，别挨刀"); Colour = Bright; }
		else if (Win == EWin::Struck) { Words = TEXT("挨了刀，缓一缓再夺"); bAlarm = true; }
		else { Words = GoalState.progress > 0.0f ? TEXT("离远了，回旗边站住") : TEXT("去他们的旗边站住"); }
		return TEXT("夺旗");
	}
	const int32 Missing = FMath::Max(0, Goal.need - GoalState.reached);
	if (Ended == 1) { Words = TEXT("都上了船"); Colour = Bright; }
	else if (Ended == 2) { Words = FString::Printf(TEXT("船走了，还有%s个在岸上"), Numeral(Missing)); }
	else if (GoalState.asks) { Words = TEXT("总得有人留下。去船边说一声"); Colour = Bright; }
	else if (BoatHeld()) { Words = TEXT("船边有敌人，没人敢上"); bAlarm = true; }
	else { Words = FString::Printf(TEXT("守住船边，还有%s个没上船"), Numeral(Missing)); }
	return TEXT("断后");
}

// Somebody of the enemy stands so near to the boat that nobody goes on board.
bool FHataHud::BoatHeld() const
{
	const hata::PointDef* Boat = FirstPoint("boat");
	const std::vector<hata::Fighter>& All = Arena->World()->Fighters();
	return Boat && std::any_of(All.begin(), All.end(), [&](const hata::Fighter& F) { return F.team == hata::Team::Enemy && hata::InFight(F) && hata::Length(F.position - Boat->at) <= Goal.radius; });
}

void FHataHud::PaintBannerGoal(FHataPaint& Paint, float Left, float Wide, float MiddleY) const
{
	const float Share = Ended == 1 ? 1.0f : FMath::Clamp(GoalState.progress, 0.0f, 1.0f);
	if (Goal.kind == hata::EncounterKind::Rearguard)
	{
		PaintFerry(Paint, Left, Wide, MiddleY);
		return;
	}
	const bool bHold = Goal.kind == hata::EncounterKind::HoldBanner;
	const hata::PointDef* Point = bHold ? nullptr : FirstPoint("banner");
	const EWin Win = Point ? Winning(Point->at, Goal.radius, hata::FieldDef().quiet) : EWin::Away;
	const bool bCounts = Ended || (bHold ? Banner.Is == EPole::Stands && Banner.bInside : Win == EWin::Wins || Win == EWin::ByBanner);
	const float BarLeft = Left + 58.0f, BarWide = Wide - 58.0f - 36.0f;      // behind it there is room for the strokes that say it has stopped
	Paint.Icon(bHold ? TEXT("SchoolBanner") : TEXT("FieldFlag"), Left + 22.0f, MiddleY, 42.0f, bCounts ? Mixed(Gold, Paper, 0.25f) : PaperDim);
	if (!bHold) { PaintOwner(Paint, Ended == 1 ? hata::FieldOwner::Player : hata::FieldOwner::Enemy, Left + 40.0f, MiddleY + 14.0f, 19.0f); }
	Paint.Fill(BarLeft - 2.0f, MiddleY - 9.0f, BarWide + 4.0f, 18.0f, Hex(0x0C0A09, 0.86f));
	Paint.Part(TEXT("Bar"), BarLeft, MiddleY - 7.0f, BarWide * Share, 14.0f, FBox2f(FVector2f(0, 0), FVector2f(Share, 1)), bCounts ? Gold : Mixed(Gold, Hex(0x3A312B), 0.62f));
	if (!bCounts && Share > 0.0f) { Stopped(Paint, Left + Wide - 14.0f, MiddleY, 24.0f, Paper); }
}

// The boat, and a place for each of them: whoever sits in it is bright, the next one comes as his ring closes.
void FHataHud::PaintFerry(FHataPaint& Paint, float Left, float Wide, float MiddleY) const
{
	const int32 Of = FMath::Clamp(Goal.need, 1, 8), On = Ended == 1 ? Of : FMath::Clamp(GoalState.reached, 0, Of);
	const bool bHeld = !Ended && !GoalState.asks && BoatHeld();
	const float Pitch = FMath::Min(68.0f, (Wide - 150.0f) / Of), First = Left + (Wide - Pitch * (Of - 1) - 92.0f) * 0.5f + 92.0f;
	Paint.Icon(TEXT("Boat"), First - 78.0f, MiddleY - 2.0f, 58.0f, Ended == 2 ? PaperDim : Paper);
	for (int32 I = 0; I < Of; ++I)
	{
		const float X = First + I * Pitch;
		const bool bOn = I < On, bNext = I == On && !Ended && !GoalState.asks;
		Paint.Disc(X, MiddleY, 22.0f, bOn ? Paper : Hex(0x0C0A09, 0.80f), bOn ? Gold : Thin(PaperDim, 0.65f), bOn ? 2.5f : 1.5f);
		Paint.Icon(TEXT("Man"), X, MiddleY, 27.0f, bOn ? Ink : bNext ? Paper : Thin(PaperDim, 0.75f));
		if (bNext && GoalState.progress > 0.0f) { Fills(Paint, FVector2f(X, MiddleY), 22.0f, FMath::Clamp(GoalState.progress, 0.0f, 1.0f), bHeld ? PaperDim : Gold, bHeld); }
		if (bNext && bHeld) { Stopped(Paint, X, MiddleY, 22.0f, Paper); }
	}
}

// Where the boat is: loud while they wait for his word, quiet after that.
void FHataHud::PaintBoat(FHataPaint& Paint) const
{
	const hata::PointDef* Boat = bGoal && !Ended && Goal.kind == hata::EncounterKind::Rearguard ? FirstPoint("boat") : nullptr;
	if (!Boat)
	{
		return;
	}
	const bool bHeld = !GoalState.asks && BoatHeld();
	const float Size = GoalState.asks ? 38.0f + 3.0f * HataEase::Pulse(Paint.Now, 1.2f) : 32.0f;
	const float Whole = Paint.Alpha;
	TArray<FBox2f, TInlineAllocator<24>> Away = Warned(Paint);
	Away.Append(PoleBoxes);
	const FToken Token = PlaceToken(Paint, Over(*Boat, 270.0), 41.0f, true, Away, bHeld ? FBox2f(FVector2f(-26.0f, -26.0f), FVector2f(33.0f, 31.0f)) : FBox2f(ForceInit));
	if (!Token.bShown)
	{
		return;
	}
	Paint.Alpha *= Token.bThere ? BesideName(Paint, Token.At) : 1.0f;
	DrawToken(Paint, Token, TEXT("Boat"), Size, GoalState.asks ? Mixed(Gold, Paper, 0.25f) : bHeld ? Hex(0xF0745C) : Paper, 1.0f, GoalState.asks || bHeld);
	if (bHeld) { Stopped(Paint, Token.At.X + 20.0f, Token.At.Y + 18.0f, 19.0f, Paper); }
	Paint.Alpha = Whole;
}

// What going on board now costs him, and what waiting is worth: under the key, where he decides it.
float FHataHud::PromptRise() const
{
	return WhatLeavingCosts().IsEmpty() ? 0.0f : 26.0f;
}

bool FHataHud::AtTheBoat() const { return Ui.Prompting() && !WhatLeavingCosts().IsEmpty(); }

FString FHataHud::WhatLeavingCosts() const
{
	return bGoal && !Ended && Goal.kind == hata::EncounterKind::Rearguard && GoalState.mayLeave ? FString::Printf(TEXT("现在走，恩赐就没了。等%s个都上了船，能缓口气，回 %d 点生命"), Numeral(Goal.need), hata::RunDirector::kFullBoatHeal) : FString();
}

// He stands there for the whole fight, so the line has its say when he comes and then only while nobody strikes at him: the ground in front of him
// belongs to the fight. The prompt above it does not move. Whoever goes away for a moment and comes back has read it already.
void FHataHud::TickPrice(float Seconds)
{
	constexpr float ReadIn = 7.0f, GoneFor = 3.0f, Calm = 1.5f;
	const bool bThere = AtTheBoat();
	Unasked = bThere ? 0.0f : Unasked + Seconds;
	PriceFor = Unasked > GoneFor ? 0.0f : bThere && !Ui.Blocking() ? PriceFor + Seconds : PriceFor;
	Struggle = MarkBoxes.IsEmpty() ? Struggle + Seconds : 0.0f;
	const bool bShows = PriceFor < ReadIn || Struggle > Calm;
	PriceStrength = FMath::FInterpConstantTo(PriceStrength, bShows ? 1.0f : 0.0f, Seconds, bShows ? 5.0f : 2.5f);
}

// ---- Those who fall ------------------------------------------------------------------------------------------------------------------

// One of three places beside the fight. A warning that comes there takes it at once: the names go to another place, and their time stands still
// for as long as nobody can read them.
void FHataHud::PaintFallen(FHataPaint& Paint, float Left, float Right, float Top)
{
	if (Fell.IsEmpty())
	{
		return;
	}
	const float T = Paint.TextScale, Pitch = 56.0f * T, Size = 41.0f * T, Small = 20.0f * T;
	const TCHAR* const Word = TEXT("倒下了");
	const int32 Rows = FMath::Min(Fell.Num(), NamesAtOnce);
	const float WordWide = Paint.Width(Word, Small, EHataFont::Bold);
	float Wide = 0.0f;
	for (int32 I = 0; I < Rows; ++I) { Wide = FMath::Max(Wide, Paint.Width(Fell[I].Name, Size, EHataFont::Brush)); }
	const float All = Wide + 16.0f + WordWide + 28.0f, High = Rows * Pitch;
	const FVector2f Places[] = {{Right - All, Top + 112.0f * T}, {Left - 14.0f, Paint.H * 0.44f}, {Right - All, Paint.H * 0.46f}};
	const auto BoxOf = [&](int32 Place) { return FBox2f(Places[Place], Places[Place] + FVector2f(All, High)); };
	const auto IsFree = [&](int32 Place)
	{
		const FBox2f Box = BoxOf(Place).ExpandBy(10.0f);
		const auto Meets = [&Box](const FBox2f& Other) { return Other.Intersect(Box); };
		return !OrdersBox.Intersect(Box) && !MarkBoxes.ContainsByPredicate(Meets) && !Paint.Marks.ContainsByPredicate(Meets) && !Ui.SaidOverHim().Intersect(Box);
	};
	if (!IsFree(FellAt))
	{
		FellStrength = 0.0f;
		for (int32 I = 0; I < UE_ARRAY_COUNT(Places); ++I) { if (IsFree(I)) { FellAt = I; break; } }
		if (!IsFree(FellAt)) { return; }
	}
	const float Seconds = Ui.Blocking() ? 0.0f : FMath::Min(0.05f, static_cast<float>(FApp::GetDeltaTime()));      // a frame that hangs takes nothing from the time to read
	FellStrength = FMath::Min(1.0f, FellStrength + Seconds / NameComes);
	const float Before = Paint.Alpha;
	const FVector2f At = Places[FellAt];
	for (int32 I = 0; I < Rows; ++I)
	{
		FFellow& One = Fell[I];
		One.Shown += FellStrength >= 0.5f ? Seconds : 0.0f;
		const float Y = At.Y + Pitch * (I + 0.5f), NameWide = Paint.Width(One.Name, Size, EHataFont::Brush), X = FellAt == 1 ? At.X + 14.0f : At.X + All - 14.0f - WordWide - 16.0f - NameWide;
		Paint.Alpha = Before * FellStrength * FMath::Min(1.0f, One.Shown / NameComes) * (1.0f - HataEase::In(One.Shown, NameStays - NameGoes, NameGoes));
		Paint.Image(TEXT("Stroke"), X - 34.0f, Y - Size * 0.78f, NameWide + WordWide + 110.0f, Size * 1.56f, Thin(Ink, 0.84f));
		Paint.Soak(X, Y, NameWide + 16.0f + WordWide, Size, 0.72f);
		Paint.Text(One.Name, X, Y, Size, EHataFont::Brush, Paper, EHataAlign::Left, 0.8f);
		Paint.Text(Word, X + NameWide + 16.0f, Y + 5.0f * T, Small, EHataFont::Bold, Paper, EHataAlign::Left, 0.85f);
	}
	Paint.Alpha = Before;
	Paint.Keep(At.X, At.Y, All, High);
	Fell.RemoveAll([](const FFellow& One) { return One.Shown >= NameStays; });
}

// ---- The drum ------------------------------------------------------------------------------------------------------------------------

void FHataHud::PaintDrum(FHataPaint& Paint, float X, float Y, float Size) const
{
	Paint.Disc(X, Y, Size * 0.5f + 3.5f, Hex(0x0E0B0A, 0.88f), Thin(Paper, 0.55f), 1.2f);
	Paint.Icon(TEXT("Drum"), X, Y, Size, Hex(0xF2C14E));
}

// Beside him and not over him, where the mark of his blow is: that blow is still coming.
void FHataHud::PaintStubborn(FHataPaint& Paint) const
{
	const hata::Fighter* Him = StubbornAge < StubbornStays ? Arena->World()->Find(Stubborn) : nullptr;
	const hata::Fighter* Me = Arena->PlayerState();
	FVector2f At, Mine;
	if (!Him || !hata::InFight(*Him) || !Project(Paint, Above(*Him, 40.0), At))
	{
		return;
	}
	const bool bLeft = Me && Project(Paint, Above(*Me, 40.0), Mine) && Mine.X > At.X;
	const float Before = Paint.Alpha, T = Paint.TextScale, Size = 34.0f * T;
	const TCHAR* const Word = TEXT("没收手");
	const float Wide = Paint.Width(Word, Size, EHataFont::Brush) + Size + 10.0f;
	const float X = FMath::Clamp(At.X + (bLeft ? -(70.0f + Wide) : 70.0f), 40.0f, Paint.W - Wide - 40.0f), Y = At.Y - 8.0f * HataEase::Out(StubbornAge / 0.25f);
	Paint.Alpha *= HataEase::Out(StubbornAge / 0.06f) * (1.0f - HataEase::In(StubbornAge, StubbornStays - 0.25f, 0.25f));
	Paint.Soak(X, Y, Wide, Size * 1.2f, 0.80f);
	PaintDrum(Paint, X + Size * 0.5f, Y, Size * 0.82f);
	Paint.Text(Word, X + Size + 10.0f, Y, Size, EHataFont::Brush, Paper, EHataAlign::Left, 0.9f);
	Paint.Alpha = Before;
}
}
