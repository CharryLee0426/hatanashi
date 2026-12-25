// What the HUD shows of the two rooms of chapter 3 that ask for something else than a fight, and the word after a parry beside the beat.
//
// The bell: a road like that of the torches in chapter 2, from the bell on the left to the man who runs there, and the same bell over his head,
// or at the edge of the picture when he is out of view. The mound: on the slope only the number of his steps, low beside him; below it one small
// picture for each man and for the stake that is his, and the row of the six things, of which those are bright whose owner sits.
// Rules: Encounter.h, DESIGN.md 5.7 and 6.
#include "HataUiHud.h"
#include "HataArena.h"
#include "HataFighter.h"
#include "HataUiSettings.h"
#include "HataUnits.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include <algorithm>

namespace HataUi
{
using namespace HataColour;
using namespace HataUiParts;

namespace
{
	constexpr float AtTheStone = 1.0f;                           // metres; as in Encounter.cpp
	constexpr int32 LateUpTo = 10;                               // ticks. Whoever presses later than that answers the pain and not the blade
	constexpr int32 EarlyUpTo = 18;                              // ticks since the window has closed. Whoever holds his guard for longer wanted to block
	constexpr float MissedStays = 0.85f;                         // seconds
	const FLinearColor TokenGround = Hex(0x0E0B0A, 0.80f);
}

// ---- What the arena tells -------------------------------------------------------------------------------------------------------------

void FHataHud::Listen(bool bOn)
{
	AHataArena* Fight = Arena.Get();
	if (!Fight)
	{
		return;
	}
	if (bOn)
	{
		Fight->OnGoal.AddRaw(this, &FHataHud::HeardGoal);
		Fight->OnHit.AddRaw(this, &FHataHud::HeardHit);
	}
	else
	{
		Fight->OnGoal.RemoveAll(this);
		Fight->OnHit.RemoveAll(this);
	}
}

void FHataHud::HeardGoal(const hata::EncounterEvent& Event)
{
	using EKind = hata::EncounterEvent::Kind;
	switch (Event.kind)
	{
	case EKind::Paced:
		// 0: he stands at the stone again, or he has left the way. Only the second is worth a word.
		bStrayed = Event.count == 0 && !bSetOut ? bStrayed : false;
		if (Event.count == 0)
		{
			const hata::PointDef* Stone = FirstPoint("pace");
			const hata::Fighter* Me = Arena.IsValid() ? Arena->PlayerState() : nullptr;
			bStrayed = Stone && Me && hata::Length(Me->position - Stone->at) > FMath::Max(Stone->radius, AtTheStone);
			bSetOut = !bStrayed;
		}
		Step = Event.count;
		StepAge = 0.0f;
		break;
	case EKind::Settled:
		if (const std::vector<hata::PointDef>& All = Points(); Event.point >= 0 && Event.point < static_cast<int32>(All.size())) { Seated.AddUnique(StakeNumber(All[static_cast<size_t>(Event.point)])); }
		break;
	case EKind::Opened: OpenedAt = Arena; break;
	case EKind::Done:
		Ended = Event.well ? 1 : 2;
		EndedFor = 0.0f;
		break;
	default: break;
	}
}

void FHataHud::HeardHit(const FHataHit& Hit)
{
	HeardCut(Hit);
	const hata::CombatWorld* World = Arena.IsValid() ? Arena->World() : nullptr;
	const hata::Fighter* Me = Arena.IsValid() ? Arena->PlayerState() : nullptr;
	const hata::Fighter* From = World && Hit.bPlayerHit ? World->Find(Hit.Event.attacker) : nullptr;
	if (!Me || !From || Me->def.parryWindow <= 0)
	{
		return;                                                  // he has not learned it yet
	}
	const auto Move = std::find_if(From->def.moves.begin(), From->def.moves.end(), [&Hit](const hata::MoveDef& One) { return One.id == Hit.Event.moveId; });
	if (Move == From->def.moves.end() || Move->blockOnly || Move->telegraph == hata::Telegraph::Unparryable || Move->telegraph == hata::Telegraph::None)
	{
		return;                                                  // no blade that could be turned away
	}
	if (Hit.Event.outcome == hata::HitOutcome::Blocked && Me->phase == hata::Phase::Guard)
	{
		const int32 Over = Me->phaseTick - Me->parryTicks;
		if (Over >= 0 && Over <= EarlyUpTo) { MissedTheBeat(-(Over + 1), From->id); }
	}
	else if (Hit.Event.outcome == hata::HitOutcome::Hit)
	{
		StruckAt = World->Now();
		StruckBy = From->id;
	}
}

void FHataHud::MissedTheBeat(int32 Ticks, hata::FighterId From)
{
	Missed = Ticks;
	MissedFrom = From;
	MissedAge = 0.0f;
}

void FHataHud::TickGoals(float Seconds)
{
	EndedFor += Seconds;
	StepAge += Seconds;
	MissedAge += Seconds;
	const hata::CombatWorld* World = Arena->World();
	const hata::Fighter* Me = Arena->PlayerState();
	if (World->Now() - StruckAt <= LateUpTo && HataUiInput::JustPressed(EHataUiAct::Guard, Ui.Player()))
	{
		MissedTheBeat(FMath::Max(1, static_cast<int32>(World->Now() - StruckAt)), StruckBy);
		StruckAt = -1000;
	}
	// Whoever stands below knows where he is, also when the HUD was away while he fell.
	if (!Ui.Facts().RoomSign.IsEmpty() && std::any_of(World->Fighters().begin(), World->Fighters().end(), [](const hata::Fighter& F) { return F.team == hata::Team::Enemy && hata::InFight(F) && F.health > 0.0f; })) { OpenedAt = Arena; }
	const bool bSlope = OnTheSlope();
	SlopeStrength = FMath::FInterpConstantTo(SlopeStrength, bSlope ? 1.0f : 0.0f, Seconds, bSlope ? 3.0f : 0.8f);
	const hata::PointDef* Stone = bSlope && Me ? FirstPoint("pace") : nullptr;
	if (Stone)
	{
		const float Near = FMath::Max(Stone->radius, AtTheStone), Away = hata::Length(Me->position - Stone->at);
		if (Away <= Near)
		{
			bSetOut = true;
			bStrayed = false;
		}
		LostFor = bSetOut || Away < Near + 2.5f || Ui.Blocking() ? 0.0f : LostFor + Seconds;
	}
	Astray = FMath::FInterpConstantTo(Astray, Stone && (bStrayed || LostFor > 3.0f) ? 1.0f : 0.0f, Seconds, 4.0f);
}

const std::vector<hata::PointDef>& FHataHud::Points() const { return Ui.bTouring ? Ui.TourPoints : Arena->GoalPoints(); }

const hata::PointDef* FHataHud::PointOf(hata::FighterId Id, const char* Kind) const
{
	const int32* Staged = Ui.TourPointOf.Find(Id);
	const int32 Index = Ui.bTouring ? (Staged ? *Staged : INDEX_NONE) : Arena->PointOf(Id);
	const std::vector<hata::PointDef>& All = Points();
	return Index >= 0 && Index < static_cast<int32>(All.size()) && All[static_cast<size_t>(Index)].id == Kind ? &All[static_cast<size_t>(Index)] : nullptr;
}

const hata::PointDef* FHataHud::FirstPoint(const char* Kind) const
{
	const std::vector<hata::PointDef>& All = Points();
	const auto Found = std::find_if(All.begin(), All.end(), [Kind](const hata::PointDef& One) { return One.id == Kind; });
	return Found == All.end() ? nullptr : &*Found;
}

int32 FHataHud::StakeNumber(const hata::PointDef& Stake) const
{
	const std::vector<hata::PointDef>& All = Points();
	return static_cast<int32>(std::count_if(All.begin(), All.end(), [&Stake](const hata::PointDef& One) { return One.id == Stake.id && One.order < Stake.order; }));
}

bool FHataHud::OnTheSlope() const
{
	const hata::CombatWorld* World = Arena.IsValid() ? Arena->World() : nullptr;
	return bGoal && !Ended && Goal.kind == hata::EncounterKind::Settle && World && Seated.IsEmpty() && FirstPoint("pace")
		&& std::none_of(World->Fighters().begin(), World->Fighters().end(), [](const hata::Fighter& F) { return F.team == hata::Team::Enemy; });
}

FVector FHataHud::Over(const hata::PointDef& Point, double Centimetres) const
{
	const AHataFighter* Body = Arena->BodyOf(Arena->PlayerState()->id);
	return HataUnits::ToWorld(Point.at, (Body ? Body->GetActorLocation().Z - 90.0 : 0.0) + Centimetres);
}

// ---- Pictures in the world ------------------------------------------------------------------------------------------------------------

bool FHataHud::HidesSomebody(const FHataPaint& Paint, const FVector2f& At) const
{
	for (const hata::Fighter& F : Arena->World()->Fighters())
	{
		FVector2f Head, Feet;
		if (F.unseen || !hata::InFight(F) || !Project(Paint, Above(F, 88.0), Head) || !Project(Paint, Above(F, -90.0), Feet)) { continue; }
		const float High = FMath::Max(1.0f, Feet.Y - Head.Y), Half = High * 0.20f + 16.0f;
		if (FMath::Abs(At.X - (Head.X + Feet.X) * 0.5f) < Half && At.Y > Head.Y - 16.0f && At.Y < Feet.Y) { return true; }
	}
	return false;
}

float FHataHud::Lift(const FHataPaint& Paint, const FBox2f& Box) const
{
	const hata::CombatWorld* World = Arena.IsValid() ? Arena->World() : nullptr;
	if (!World)
	{
		return 0.0f;
	}
	float Up = 0.0f;
	for (const hata::Fighter& F : World->Fighters())
	{
		FVector2f Head, Feet;
		if (F.unseen || !hata::InFight(F) || !Project(Paint, Above(F, 126.0), Head) || !Project(Paint, Above(F, -90.0), Feet)) { continue; }
		const float Half = FMath::Max(50.0f, (Feet.Y - Head.Y) * 0.18f);
		if (Box.Max.X > Head.X - Half && Box.Min.X < Head.X + Half && Box.Max.Y > Head.Y && Box.Min.Y < Feet.Y) { Up = FMath::Max(Up, Box.Max.Y - Head.Y); }
	}
	// Nor over a warning, which counts for more than any words.
	for (const FBox2f& Mark : MarkBoxes)
	{
		if (Box.Max.X > Mark.Min.X - 30.0f && Box.Min.X < Mark.Max.X + 30.0f && Box.Max.Y - Up > Mark.Min.Y && Box.Min.Y - Up < Mark.Max.Y) { Up = Box.Max.Y - Mark.Min.Y + 8.0f; }
	}
	return FMath::Min(Up, 220.0f);
}

float FHataHud::Free(float X, float Top, float Bottom) const
{
	for (const TArray<FBox2f>* Boxes : {&MarkBoxes, &BarBoxes})
	{
		for (const FBox2f& Box : *Boxes)
		{
			if (X > Box.Min.X - 4.0f && X < Box.Max.X + 4.0f && Box.Max.Y > Top) { Bottom = FMath::Min(Bottom, FMath::Max(Top, Box.Min.Y - 4.0f)); }
		}
	}
	return Bottom;
}

FBox2f FHataHud::HisBody(const FHataPaint& Paint) const
{
	const hata::Fighter* Me = Arena.IsValid() ? Arena->PlayerState() : nullptr;
	FVector2f Head, Feet;
	if (!Me || !Project(Paint, Above(*Me, 100.0), Head) || !Project(Paint, Above(*Me, -90.0), Feet)) { return FBox2f(ForceInit); }
	const float Half = FMath::Max(50.0f, (Feet.Y - Head.Y) * 0.18f);
	return FBox2f(FVector2f(Head.X - Half, Head.Y), FVector2f(Head.X + Half, Feet.Y));
}

TArray<FBox2f, TInlineAllocator<24>> FHataHud::Warned(const FHataPaint& Paint) const
{
	TArray<FBox2f, TInlineAllocator<24>> All(MarkBoxes);
	All.Append(Paint.Marks);
	return All;
}

FHataHud::FToken FHataHud::PlaceToken(FHataPaint& Paint, const FVector& Where, float Size, bool bPoints, TConstArrayView<FBox2f> Avoid, const FBox2f& Hangs, float Down, bool bThereAnyway) const
{
	constexpr float Between = 4.0f;                              // and whatever it makes room for
	FToken Token;
	FVector2f& At = Token.At;
	Token.bThere = Project(Paint, Where, At) && (bThereAnyway || FBox2f(FVector2f(30.0f, 30.0f), FVector2f(Paint.W - 30.0f, Paint.H - 90.0f)).IsInside(At));
	if (!Token.bThere && !bPoints)
	{
		return Token;
	}
	const FVector2f Disc(Size * 0.5f + 6.0f, Size * 0.5f + 6.0f);
	FBox2f Itself(-Disc, Disc);
	if (Hangs.bIsValid) { Itself += Hangs; }
	TArray<FBox2f, TInlineAllocator<24>> Others(Avoid);
	const float Highest = TopOfMarks() + Size * 0.5f, Edge = Between + 2.0f;
	At.Y += Token.bThere ? Down : 0.0f;
	// Never lower than its place, for there the fight is.
	FBox2f Room(FVector2f(Edge - Itself.Min.X, 0.0f), FVector2f(Paint.W - Edge - Itself.Max.X, 0.0f)), Half = Room;
	if (!Token.bThere)
	{
		Rim(Paint, Where, At, Token.Radians);
		Token.Away = hata::Length(HataUnits::ToCore(Where) - Arena->PlayerState()->position);
		At.Y = FMath::Min(At.Y, FMath::Max(TopOfMarks(), Ui.Lowest() - Size - 40.0f));
		const FVector2f Tip = FVector2f(FMath::Sin(Token.Radians), -FMath::Cos(Token.Radians)) * (Size * 0.5f + 24.0f);
		Itself += FBox2f(Tip - FVector2f(15.0f), Tip + FVector2f(15.0f));
		// What lies behind him is marked beside him and not on his back, on the side on which it is.
		const FBox2f Him = HisBody(Paint);
		const float Out = Size * 0.5f + 12.0f;
		Paint.Him = Him;
		if (Him.bIsValid)
		{
			const bool bLeft = FMath::Sin(Token.Radians) < 0.0f;
			if (Him.ExpandBy(Out).IsInside(At)) { At.X = FMath::Clamp(bLeft ? Him.Min.X - Out : Him.Max.X + Out, 90.0f, Paint.W - 90.0f); }
			(bLeft ? Half.Max.X : Half.Min.X) = Him.GetCenter().X;
			Others.Add(Him);
		}
	}
	Room.Min.Y = Half.Min.Y = FMath::Min(At.Y, Highest);
	Room.Max.Y = Half.Max.Y = At.Y;
	TOptional<FVector2f> Place;
	if (!Others.IsEmpty())
	{
		const FBox2f Wider = Itself.ExpandBy(Between);
		Place = HataUiParts::FreePlace(At, Wider, Others, Half);
		if (!Place.IsSet()) { Place = HataUiParts::FreePlace(At, Wider, Others, Room); }
		if (!Place.IsSet()) { return Token; }
		At = Place.GetValue();
	}
	Token.bShown = true;
	Token.Takes = Itself.ShiftBy(At);
	return Token;
}

void FHataHud::DrawToken(FHataPaint& Paint, const FToken& Token, FName Picture, float Size, const FLinearColor& Colour, float Strength, bool bRing) const
{
	if (!Token.bShown)
	{
		return;
	}
	const float Before = Paint.Alpha;
	const FVector2f& At = Token.At;
	Paint.Alpha *= Strength;
	if (!Token.bThere)
	{
		// The farther away, the smaller: one step behind him and right across the yard are not the same.
		const float Wedge = FMath::GetMappedRangeValueClamped(FVector2f(4.0f, 14.0f), FVector2f(34.0f, 19.0f), Token.Away);
		const FVector2f Tip = At + FVector2f(FMath::Sin(Token.Radians), -FMath::Cos(Token.Radians)) * (Size * 0.5f + 24.0f);
		Paint.Icon(TEXT("Edge"), Tip.X, Tip.Y, Wedge + 8.0f, Hex(0x0E0B0A, 0.8f), Token.Radians);
		Paint.Icon(TEXT("Edge"), Tip.X, Tip.Y, Wedge, Colour, Token.Radians);
	}
	Paint.Disc(At.X, At.Y, Size * 0.5f + 5.0f, TokenGround, bRing ? Colour : Thin(Colour, 0.40f), bRing ? 2.6f : 1.4f);
	Paint.Icon(Picture, At.X, At.Y, Size, Colour);
	if (Paint.Alpha > 0.1f) { Paint.Discs.Add(Token.Takes); }
	Paint.Alpha = Before;
}

// He strikes nobody, so no mark of a blow ever shows where he is.
void FHataHud::PaintRunner(FHataPaint& Paint) const
{
	if (!bGoal || Ended || Goal.kind != hata::EncounterKind::Bell)
	{
		return;
	}
	for (const hata::Fighter& F : Arena->World()->Fighters())
	{
		if (F.team == hata::Team::Enemy && hata::InFight(F) && F.health > 0.0f && PointOf(F.id, "bell"))
		{
			DrawToken(Paint, PlaceToken(Paint, Above(F, 148.0), 37.0f, true, Warned(Paint)), TEXT("Bell"), 34.0f + 3.0f * HataEase::Pulse(Paint.Now, 1.6f), FMath::Lerp(Gold, Paper, 0.2f), 1.0f, true);
		}
	}
}

// The man and the stake that is his carry the same small picture. That of the one he is locked on to is bright, and it shows the way to the stake
// when that is out of view; the others are quiet.
void FHataHud::PaintStakes(FHataPaint& Paint) const
{
	if (!bGoal || Ended || Goal.kind != hata::EncounterKind::Settle)
	{
		return;
	}
	const hata::FighterId Locked = LockedOn();
	// Beside the bar over his head: a mark, its word and the bar itself have the room above. At the left edge of the picture on its other side.
	struct FMan { const hata::PointDef* Stake; bool bHis; FVector2f At; float Size; bool bSeen; };
	TArray<FMan, TInlineAllocator<8>> Men;
	TArray<FBox2f, TInlineAllocator<16>> Taken;
	for (const hata::Fighter& F : Arena->World()->Fighters())
	{
		const hata::PointDef* Stake = F.team == hata::Team::Enemy && !F.out && F.phase != hata::Phase::Dead ? PointOf(F.id, "stake") : nullptr;
		if (!Stake)
		{
			continue;
		}
		FMan Man{Stake, F.id == Locked, FVector2f::ZeroVector, F.id == Locked ? 34.0f : 27.0f, false};
		if (FVector2f At; Project(Paint, Above(F, 112.0), At))
		{
			constexpr float HalfBar = 46.0f;
			const float Out = HalfBar + Man.Size * 0.5f + 13.0f, Round = Man.Size * 0.5f + 5.0f, Least = Round + 6.0f;
			const bool bRight = At.X - Out < Least;
			Man.At = FVector2f(FMath::Clamp(bRight ? At.X + Out + (Arena->Boons() && Arena->Boons()->Marked() == F.id ? 28.0f : 0.0f) : At.X - Out, Least, Paint.W - Least), At.Y + 4.0f);
			// Half of him is still in the picture, or it is nobody's.
			Man.bSeen = At.X > -HalfBar && At.X < Paint.W + HalfBar && At.Y > -Round && !Ui.SaidOverHim().ExpandBy(Round).IsInside(Man.At);
			if (Man.bSeen)
			{
				Taken.Add(FBox2f(Man.At - FVector2f(Round, Round), Man.At + FVector2f(Round, Round)));
				Taken.Add(FBox2f(At - FVector2f(HalfBar + 2.0f, 3.0f), At + FVector2f(HalfBar + 2.0f, 18.0f)));
			}
		}
		Men.Add(Man);
	}
	for (const FMan& Man : Men)
	{
		const int32 Number = StakeNumber(*Man.Stake);
		const FLinearColor Colour = Man.bHis ? FMath::Lerp(Gold, Paper, 0.25f) : Paper;
		const FVector Top = Over(*Man.Stake, 158.0);
		const float Wide = Man.bHis ? 40.0f : 27.0f, Round = Wide * 0.5f + 5.0f;
		FVector2f At;
		const bool bThere = Project(Paint, Top, At);
		// The picture of a man must not seem to hang on somebody else's stake: the one of the stake slides down its post, or goes when he is all over it.
		float Slide = 0.0f;
		const auto Touches = [&] { return Taken.ContainsByPredicate([&](const FBox2f& Box) { return Box.ExpandBy(10.0f).Intersect(FBox2f(At + FVector2f(-Round, Slide - Round), At + FVector2f(Round, Slide + Round))); }); };
		while (bThere && Slide <= 104.0f && Touches()) { Slide += 8.0f; }
		const bool bHidden = Slide > 104.0f;
		Slide = bHidden ? 0.0f : Slide;
		const bool bCovers = bThere && (bHidden || HidesSomebody(Paint, At + FVector2f(0.0f, Slide)) || Ui.SaidOverHim().ExpandBy(20.0f).IsInside(At));
		// Over a man it fades, his own to a shimmer and the others away: it is a mark in the ground and he is the one to look at. Under words too.
		float& Shown = StakeShown.FindOrAdd(Number, 0.0f);
		float& Down = StakeDown.FindOrAdd(Number, Slide);
		const float Seconds = static_cast<float>(FApp::GetDeltaTime());
		Shown = FMath::FInterpConstantTo(Shown, bCovers ? (Man.bHis && !bHidden ? 0.25f : 0.0f) : Man.bHis ? 1.0f : 0.80f, Seconds, 5.0f);
		Down = FMath::FInterpTo(Down, Slide, Seconds, 12.0f);
		if (bThere)
		{
			// It stands on a post, so that nobody takes it for the mark of a man.
			const float Low = At.Y + Wide * 0.5f + 5.0f, Long = Man.bHis ? 26.0f : 17.0f;
			if (Down < Long)
			{
				Paint.Fill(At.X - 3.5f, Low + Down, 7.0f, Long - Down + 1.5f, Thin(TokenGround, Shown));
				Paint.Fill(At.X - 1.5f, Low + Down, 3.0f, Long - Down, Thin(Colour, Shown));
			}
		}
		DrawToken(Paint, PlaceToken(Paint, Top, Wide, Man.bHis, {}, FBox2f(ForceInit), Down), ThingPicture(Number), Wide, Colour, Shown, Man.bHis);
	}
	for (const FMan& Man : Men)
	{
		if (Man.bSeen)
		{
			const FLinearColor Colour = Man.bHis ? FMath::Lerp(Gold, Paper, 0.25f) : Paper;
			Paint.Disc(Man.At.X, Man.At.Y, Man.Size * 0.5f + 5.0f, TokenGround, Man.bHis ? Colour : Thin(Colour, 0.40f), Man.bHis ? 2.6f : 1.4f);
			Paint.Icon(ThingPicture(StakeNumber(*Man.Stake)), Man.At.X, Man.At.Y, Man.Size, Man.bHis ? Colour : Thin(Colour, 0.85f));
		}
	}
}

// ---- Down the slope -------------------------------------------------------------------------------------------------------------------

void FHataHud::PaintSteps(FHataPaint& Paint, const hata::Fighter& Me) const
{
	const float Before = Paint.Alpha, T = Paint.TextScale;
	FVector2f At;
	FVector Eye = FVector::ZeroVector;
	FRotator Look = FRotator::ZeroRotator;
	if (const APlayerController* Player = Ui.Player()) { Player->GetPlayerViewPoint(Eye, Look); }
	if (SlopeStrength > 0.01f && Step > 0 && Project(Paint, Above(Me, -10.0) + FRotationMatrix(Look).GetScaledAxis(EAxis::Y) * 82.0, At))
	{
		// Said under his breath: beside him, one number in place of the other, and paler when he stands still.
		const float Size = 46.0f * T, X = FMath::Min(At.X, Paint.W - 190.0f), Y = FMath::Min(At.Y - 6.0f, Ui.Lowest() - Size * 0.5f - 16.0f) + 9.0f * (1.0f - HataEase::Out(StepAge / 0.16f));
		const FString Word = CountWord(Step);
		Paint.Alpha *= SlopeStrength * HataEase::Out(StepAge / 0.12f) * FMath::Lerp(1.0f, 0.62f, HataEase::In(StepAge, 1.6f, 1.2f));
		Paint.Soak(X, Y, Paint.Width(Word, Size, EHataFont::Brush), Size, 0.60f);
		Paint.Text(Word, X, Y, Size, EHataFont::Brush, Step >= Goal.steps ? Gold : Paper, EHataAlign::Left, 0.8f);
		Paint.Alpha = Before;
	}
	const hata::PointDef* Stone = Astray > 0.01f ? FirstPoint("pace") : nullptr;
	if (Stone)
	{
		Paint.Alpha *= Astray;
		KeyLine(Paint, Ui, bStrayed ? TEXT("走岔了。回到系红线的石头那儿，从头数") : TEXT("从系红线的石头走起"), EHataUiAct::Count, TEXT(""), Paint.H * 0.79f, 25.0f * T, Paper);
		const float Bob = 7.0f * HataEase::Pulse(Paint.Now, 0.9f);
		const FVector Top = Over(*Stone, 120.0);
		if (Project(Paint, Top, At) && FBox2f(FVector2f(30.0f, 30.0f), FVector2f(Paint.W - 30.0f, Paint.H - 90.0f)).IsInside(At))
		{
			Paint.Icon(TEXT("Edge"), At.X, At.Y - 22.0f - Bob, 54.0f, Hex(0x0E0B0A, 0.8f), UE_PI);
			Paint.Icon(TEXT("Edge"), At.X, At.Y - 22.0f - Bob, 43.0f, CinnabarBright, UE_PI);
		}
		else
		{
			float Radians = 0.0f;
			Rim(Paint, Top, At, Radians);
			At.Y = FMath::Min(At.Y, FMath::Max(TopOfMarks(), Ui.Lowest() - 40.0f));
			Paint.Icon(TEXT("Edge"), At.X, At.Y, 52.0f, Hex(0x0E0B0A, 0.8f), Radians);
			Paint.Icon(TEXT("Edge"), At.X, At.Y, 42.0f, CinnabarBright, Radians);
		}
		Paint.Alpha = Before;
	}
}

// ---- Beside the beat ------------------------------------------------------------------------------------------------------------------

// The word stands on the side of him that is turned away from the blade. Under it the beat: the upright line is the blade, the dot is his guard.
void FHataHud::PaintMissedBeat(FHataPaint& Paint, const hata::Fighter& Me) const
{
	FVector2f At, Him;
	if (MissedAge >= MissedStays || !FHataUiSettings::Get().bParryWords || !Project(Paint, Above(Me, 45.0), At))
	{
		return;
	}
	const hata::Fighter* From = Arena->World()->Find(MissedFrom);
	const bool bLeft = From && Project(Paint, Above(*From, 45.0), Him) && Him.X > At.X;
	const float Before = Paint.Alpha, T = Paint.TextScale, Size = 38.0f * T, X = At.X + (bLeft ? -1.0f : 1.0f) * (118.0f + 14.0f * T), Y = At.Y - 10.0f * HataEase::Out(MissedAge / 0.3f);
	const TCHAR* const Word = Missed < 0 ? TEXT("早了") : TEXT("晚了");
	Paint.Alpha *= HataEase::Out(MissedAge / 0.06f) * (1.0f - HataEase::In(MissedAge, MissedStays - 0.25f, 0.25f));
	Paint.Soak(X, Y + 6.0f, FMath::Max(84.0f, Paint.Width(Word, Size, EHataFont::Brush)), Size * 1.35f, 0.78f, EHataAlign::Centre);
	Paint.Text(Word, X, Y, Size, EHataFont::Brush, Paper, EHataAlign::Centre, 0.9f);
	const float LineY = Y + Size * 0.5f + 11.0f, Off = FMath::Sign(static_cast<float>(Missed)) * FMath::Clamp(FMath::Abs(Missed) * 2.0f, 9.0f, 34.0f);
	Paint.Fill(X - 38.0f, LineY - 1.0f, 76.0f, 2.0f, Thin(PaperDim, 0.7f));
	Paint.Fill(X - 1.5f, LineY - 8.0f, 3.0f, 16.0f, Paper);
	Paint.Disc(X + Off, LineY, 5.0f, CinnabarBright, Hex(0x0C0A09, 0.9f), 1.5f);
	Paint.Alpha = Before;
}

// ---- In the block above ---------------------------------------------------------------------------------------------------------------

// From the bell on the left to the man who runs there: what is left of the road is bright, and red when it is short.
void FHataHud::PaintBellRoad(FHataPaint& Paint, float Left, float Wide, float MiddleY) const
{
	const float RoadLeft = Left + 62.0f, RoadRight = Left + Wide - 22.0f, Away = Ended == 2 ? 0.0f : Goal.ticks > 0 ? FMath::Clamp(static_cast<float>(GoalState.left) / Goal.ticks, 0.0f, 1.0f) : 0.0f;
	const float RunnerX = FMath::Lerp(RoadLeft + 20.0f, RoadRight, Away), Stride = Ended ? 0.0f : 3.0f * FMath::Abs(FMath::Sin(static_cast<float>(Paint.Now) * 9.0f));
	const bool bNear = Away < 0.30f && !Ended;
	Paint.Fill(RoadLeft, MiddleY + 19.0f, RoadRight - RoadLeft + 14.0f, 3.0f, Thin(PaperDim, 0.45f));
	if (Ended != 1) { Paint.Fill(RoadLeft, MiddleY + 18.0f, RunnerX - RoadLeft, 5.0f, bNear ? CinnabarBright : Paper); }
	// It swings when it has been struck.
	const float Swing = Ended == 2 ? 0.34f * FMath::Sin(EndedFor * 13.0f) * FMath::Exp(-EndedFor * 0.9f) : 0.0f;
	if (Ended == 2)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			const float Grown = FMath::Frac(EndedFor * 0.9f + I * 0.5f);
			Paint.Arc(Left + 24.0f, MiddleY, 24.0f + 24.0f * Grown, 0.0f, 1.0f, Thin(Gold, 0.8f * (1.0f - Grown)), 3.0f);
		}
	}
	Paint.Icon(TEXT("Bell"), Left + 24.0f, MiddleY - 1.0f, 48.0f, Ended == 2 ? Gold : bNear ? FMath::Lerp(Paper, CinnabarBright, HataEase::Pulse(Paint.Now, 2.2f)) : Paper, Swing);
	Paint.Icon(TEXT("Runner"), RunnerX, MiddleY - 4.0f - Stride, 42.0f, Ended == 1 ? Thin(PaperDim, 0.55f) : FMath::Lerp(Gold, Paper, 0.25f), Ended == 1 ? -1.35f : 0.0f);
}

// Six things, as they hang on the stakes. Whose owner has sat down, his lies on paper.
void FHataHud::PaintThoseWhoSit(FHataPaint& Paint, float Left, float Wide, float MiddleY) const
{
	const int32 Of = FMath::Clamp(Goal.need, 1, 8);
	const float Pitch = FMath::Min(76.0f, Wide / Of), First = Left + (Wide - Pitch * (Of - 1)) * 0.5f;
	for (int32 I = 0; I < Of; ++I)
	{
		const float X = First + I * Pitch;
		const bool bSits = Seated.Contains(I);
		Paint.Disc(X, MiddleY, 24.0f, bSits ? Paper : Hex(0x0C0A09, 0.75f), bSits ? Gold : Thin(PaperDim, 0.55f), bSits ? 2.5f : 1.5f);
		Paint.Icon(ThingPicture(I), X, MiddleY, 33.0f, bSits ? Ink : PaperDim);
	}
}
}
