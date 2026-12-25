#include "HataUiLessons.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataFlow.h"
#include "HataSession.h"
#include "HataUi.h"
#include "HataUiHud.h"
#include "HataUiSettings.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace HataUi
{
using namespace HataColour;

namespace
{
	// The key stands between the two parts. Count: no key.
	struct FLessonText { const TCHAR* Name; const TCHAR* Before; EHataUiAct Act; const TCHAR* After; };
	constexpr FLessonText LessonTexts[] = {
		{TEXT("blast"), TEXT("圈里马上要炸，跑到圈外面去"), EHataUiAct::Count, TEXT("")},
		{TEXT("lane"), TEXT("地上亮的道是铁炮要打的，走出去，或者躲到石垛后头"), EHataUiAct::Count, TEXT("")},
		{TEXT("walk"), TEXT("用 W A S D 走动，鼠标转头"), EHataUiAct::Count, TEXT("")},
		{TEXT("strike"), TEXT("走到他跟前，按"), EHataUiAct::Light, TEXT("砍")},
		{TEXT("brace"), TEXT("他冲过来了，站稳，按住"), EHataUiAct::Brace, TEXT("架枪")},
		{TEXT("heavy"), TEXT("这一下又沉又慢，硬挡很费气力，按"), EHataUiAct::Dodge, TEXT("让开")},
		{TEXT("undodgeable"), TEXT("这一下闪避没用，按住"), EHataUiAct::Guard, TEXT("格挡")},
		{TEXT("parry"), TEXT("弹的是拍子，不是刀。等刀落下那一瞬，按"), EHataUiAct::Guard, TEXT("弹开")},
		{TEXT("dodge"), TEXT("他要出手了，按"), EHataUiAct::Dodge, TEXT("闪避")},
		{TEXT("guard"), TEXT("一刀接着一刀，按住"), EHataUiAct::Guard, TEXT("格挡，每挡一下都费气力")},
		{TEXT("stamina"), TEXT("气力见底了。先别出手，走开两步，绿条自己会回来"), EHataUiAct::Count, TEXT("")},
		{TEXT("thrust"), TEXT("镰刀够不着他，按"), EHataUiAct::Thrust, TEXT("用竹枪突刺")},
		{TEXT("lock_on"), TEXT("人不止一个，按"), EHataUiAct::LockOn, TEXT("盯住当中一个")},
		{TEXT("banner"), TEXT("人围上来了，按"), EHataUiAct::Plant, TEXT("插下旗。站在圈里，挡得省，打得沉")},
		{TEXT("banner_far"), TEXT("离了圈，旗护不着你。回旗边按"), EHataUiAct::Plant, TEXT("拔起，来不及就按住弃旗")},
		{TEXT("order"), TEXT("敌人多就下令，按"), EHataUiAct::OrderVolley, TEXT("放一排枪。令用一道，少一道")},
		{TEXT("reward"), TEXT("泛着金光的地方有恩赐，走过去按"), EHataUiAct::Interact, TEXT("取")},
		{TEXT("door"), TEXT("亮着火光的是去路，走过去按"), EHataUiAct::Interact, TEXT("选一条")}};
	static_assert(UE_ARRAY_COUNT(LessonTexts) == static_cast<int32>(EHataLesson::Count));

	constexpr float LessonStays = 4.0f;                          // after the last reason to show it
	constexpr float LessonPraise = 0.9f;
	constexpr float LockOnEnough = 6.0f;

	const FLessonText& TextOf(EHataLesson Lesson) { return LessonTexts[static_cast<int32>(Lesson)]; }
	std::string LessonFlag(EHataLesson Lesson) { return "flag_lesson_" + HataUnits::ToStd(TextOf(Lesson).Name); }
	bool InFight(EHataLesson Lesson) { return Lesson < EHataLesson::Reward; }
	// At the boat there are three lines low in the picture already, and what he has to read there is what going on board costs.
	bool Waits(EHataLesson Lesson, const FHataUi& Ui) { return (Lesson == EHataLesson::Banner || Lesson == EHataLesson::BannerFar) && Ui.Fight().AtTheBoat(); }
}

bool FHataLessons::Wanted()
{
	return FHataUiSettings::Get().bLessons && (UHataFlow::SomebodyPlays() || FParse::Param(FCommandLine::Get(), TEXT("HataLessons")));
}

const TCHAR* FHataLessons::Name(EHataLesson Lesson) { return Lesson == EHataLesson::Count ? TEXT("") : TextOf(Lesson).Name; }

void FHataLessons::Attach(AHataArena* InArena)
{
	if (AHataArena* Old = Arena.Get())
	{
		Old->OnHit.RemoveAll(this);
	}
	Arena = InArena;
	if (InArena)
	{
		InArena->OnHit.AddRaw(this, &FHataLessons::Heard);
	}
	Shown = EHataLesson::Count;
	Strength = 0.0f;
	Praise = -1.0f;
	SinceBlow = 99.0f;
	Struck = FMarks(InPlace, false);
	bPretend = false;
}

void FHataLessons::Pretend(EHataLesson Lesson)
{
	Shown = Lesson;
	Strength = 1.0f;
	Praise = -1.0f;
	bPretend = Lesson != EHataLesson::Count;
}

void FHataLessons::Heard(const FHataHit& Hit)
{
	using hata::HitOutcome;
	const HitOutcome Outcome = Hit.Event.outcome;
	const auto Learned = [this](EHataLesson Lesson) { Struck[static_cast<int32>(Lesson)] = true; };
	if (Hit.bPlayerHit)
	{
		SinceBlow = 0.0f;
		const bool bHeld = Outcome == HitOutcome::Blocked || Outcome == HitOutcome::Parried;
		if (Outcome == HitOutcome::Dodged || Outcome == HitOutcome::PerfectDodge) { Learned(EHataLesson::Dodge); }
		if (bHeld) { Learned(EHataLesson::Guard); }
		if (Outcome == HitOutcome::Parried) { Learned(EHataLesson::Parry); }
		if (bHeld && Hit.Telegraph == hata::Telegraph::Undodgeable) { Learned(EHataLesson::Undodgeable); }
		if (Hit.Telegraph == hata::Telegraph::Heavy && (bHeld || Outcome == HitOutcome::Dodged || Outcome == HitOutcome::PerfectDodge)) { Learned(EHataLesson::Heavy); }
		if (Outcome == HitOutcome::Braced) { Learned(EHataLesson::Brace); }
	}
	else if (Hit.bPlayerAttacks && Outcome != HitOutcome::Miss)
	{
		Learned(Hit.Event.moveId.ends_with("bamboo_thrust") ? EHataLesson::Thrust : EHataLesson::Strike);
	}
}

void FHataLessons::Look(const AHataArena& Fight, const hata::Fighter& Me, const UHataSession& Session, FMarks& Due, FMarks& Done) const
{
	const auto Is = [](FMarks& Marks, EHataLesson Lesson) -> bool& { return Marks[static_cast<int32>(Lesson)]; };
	const hata::Profile& Profile = Session.Profile();
	int32 Living = 0, Blows = 0;
	float Nearest = 1.0e6f;
	for (const hata::Fighter& F : Fight.World()->Fighters())
	{
		if (F.team != hata::Team::Enemy || !hata::InFight(F))
		{
			continue;
		}
		++Living;
		const float Away = hata::Length(F.position - Me.position);
		Nearest = FMath::Min(Nearest, Away);
		const hata::MoveDef* Move = F.phase == hata::Phase::Startup && F.moveIndex >= 0 && F.moveIndex < static_cast<int32>(F.def.moves.size()) ? &F.def.moves[static_cast<size_t>(F.moveIndex)] : nullptr;
		if (Move && Move->telegraph == hata::Telegraph::Charge && Me.def.canBrace && Away < 11.0f)
		{
			Is(Due, EHataLesson::Brace) = true;                  // he runs much farther than his blade reaches
			continue;
		}
		if (!Move || Move->telegraph == hata::Telegraph::None || Away > Move->range + Move->lunge + Me.def.radius + 0.5f)
		{
			continue;
		}
		if (Move->telegraph == hata::Telegraph::Undodgeable)
		{
			Is(Due, EHataLesson::Undodgeable) = true;
			continue;
		}
		if (Move->telegraph == hata::Telegraph::Heavy) { Is(Due, EHataLesson::Heavy) = true; }
		if (Me.def.parryWindow > 0 && Move->telegraph == hata::Telegraph::Normal) { Is(Due, EHataLesson::Parry) = true; }
		Is(Due, EHataLesson::Dodge) = true;
		Blows += Move->telegraph != hata::Telegraph::Unparryable ? 1 : 0;
	}
	// Ground that is about to hurt. It is learned when he has left it while it was still only a warning.
	bool bLane = false, bCircle = false;
	for (const hata::Hazard& Ground : Fight.World()->Hazards())
	{
		if (Ground.def.harms == hata::Harms::Enemies || Ground.def.damage <= 0.0f || Ground.age >= Ground.def.warn)
		{
			continue;
		}
		(Ground.def.lane ? bLane : bCircle) = true;
		if (hata::Endangers(*Fight.World(), Ground.def, Me.position, Me.def.radius)) { Is(Due, Ground.def.lane ? EHataLesson::Lane : EHataLesson::Blast) = true; }
	}
	// Walking and cutting are for him who begins, and for nobody who comes with an old save. One man alone never strikes twice at once: he who has dodged once is told what else he can do.
	const bool bBegins = Profile.rank == hata::Rank::Peasant && !Profile.HasFlag("flag_lesson_door");
	Is(Due, EHataLesson::Guard) = Blows > 1 || (Blows > 0 && (SinceBlow < 1.0f || (bBegins && Profile.HasFlag("flag_lesson_dodge"))));
	Is(Due, EHataLesson::Stamina) = Living > 0 && Me.stamina < Me.def.maxStamina * 0.15f;
	Is(Due, EHataLesson::Walk) = bBegins && Living > 0;
	Is(Due, EHataLesson::Strike) = bBegins && Living > 0 && Nearest < 4.0f;
	Is(Due, EHataLesson::Thrust) = Profile.rank == hata::Rank::Peasant && Nearest > 2.0f && Nearest < 4.4f && Me.phase == hata::Phase::Idle;
	const APlayerController* Owning = Ui.Player();
	const AHataCharacter* Hero = Owning ? Cast<AHataCharacter>(Owning->GetPawn()) : nullptr;
	Is(Due, EHataLesson::LockOn) = Living > 1 && LockOnRead < LockOnEnough;
	// His banner: when it would help him, and then, once he has left it standing, what he can do about that.
	const hata::Prop* Pole = Me.def.canPlant ? Fight.World()->BannerOf(Me.id) : nullptr;
	const float FromPole = Pole ? hata::Length(Me.position - Pole->position) : 0.0f;
	Is(Due, EHataLesson::Banner) = Me.def.canPlant && !Pole && Me.plant.wait == 0 && Living >= Me.def.banner.needs && Nearest < Me.def.banner.feltWithin;
	Is(Done, EHataLesson::Banner) = Pole != nullptr;
	Is(Due, EHataLesson::BannerFar) = Pole && !Pole->given && Living > 0 && FromPole > Me.def.banner.radius + 1.0f;
	Is(Done, EHataLesson::BannerFar) = Pole && (Pole->given || (Shown == EHataLesson::BannerFar && Praise < 0.0f && Age > 1.5f && FromPole <= Me.def.banner.radius));
	// His orders: when several are there and nothing stands between him and one.
	const hata::Baton* Baton = Me.def.canOrder ? Fight.World()->Orders() : nullptr;
	Is(Due, EHataLesson::Order) = Baton && Living > 1 && Nearest < 12.0f && Fight.World()->WhyNot(Me.id, hata::OrderKind::Volley) == hata::OrderBar::None;
	Is(Done, EHataLesson::Order) = Baton && Baton->given > 0;
	// A fork that holds him has a line of its own, and nothing else that a line could name can be done. With a rope round his feet he cannot dodge.
	if (Me.phase == hata::Phase::Held) { Due = FMarks(InPlace, false); }
	else if (Me.slowTicks > 0) { Is(Due, EHataLesson::Dodge) = Is(Due, EHataLesson::Heavy) = false; }
	Is(Done, EHataLesson::LockOn) = Living > 1 && Hero && Hero->LockTarget();

	const bool bShown = Shown != EHataLesson::Count && Praise < 0.0f && Age > 0.15f;
	Is(Done, EHataLesson::Walk) = bShown && Shown == EHataLesson::Walk && Age > 1.2f && FVector2D::Distance(Set, FVector2D(Me.position.x, Me.position.y)) > 1.5;
	Is(Done, EHataLesson::Dodge) = bShown && Shown == EHataLesson::Dodge && Me.phase == hata::Phase::Dodge;
	Is(Done, EHataLesson::Lane) = bShown && Shown == EHataLesson::Lane && bLane && !Is(Due, EHataLesson::Lane);
	Is(Done, EHataLesson::Blast) = bShown && Shown == EHataLesson::Blast && bCircle && !Is(Due, EHataLesson::Blast);
	Is(Done, EHataLesson::Stamina) = bShown && Shown == EHataLesson::Stamina && Age > 2.0f && Me.stamina > Me.def.maxStamina * 0.6f;

	const UHataFlow* Flow = Owning && Owning->GetGameInstance() ? Owning->GetGameInstance()->GetSubsystem<UHataFlow>() : nullptr;
	if (Flow && Fight.Quiet() && Flow->Stage() == UHataFlow::EStage::Room)
	{
		const auto Has = [Flow](EHataMarker Kind) { return Flow->Spots().ContainsByPredicate([Kind](const UHataFlow::FSpot& Spot) { return Spot.Kind == Kind; }); };
		const bool bShop = Ui.Facts().RoomKind == hata::RoomKind::Shop;
		Is(Due, EHataLesson::Reward) = Has(EHataMarker::Reward) && !bShop;
		Is(Due, EHataLesson::Door) = Has(EHataMarker::Door) && !Has(EHataMarker::Reward);
		Is(Done, EHataLesson::Reward) = Profile.run.rewardTaken && !bShop;
	}
	Is(Done, EHataLesson::Door) = Profile.run.depth > 1;
}

void FHataLessons::Tick(float Seconds)
{
	if (bPretend || Ui.bTouring)
	{
		return;
	}
	const AHataArena* Fight = Arena.Get();
	const hata::Fighter* Me = Fight ? Fight->PlayerState() : nullptr;
	const UWorld* World = Ui.World();
	UHataSession* Session = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UHataSession>() : nullptr;
	if (!Me || !Session || !Session->Profile().run.active || Me->phase == hata::Phase::Dead || !Wanted())
	{
		Strength = FMath::FInterpConstantTo(Strength, 0.0f, Seconds, 6.0f);
		Shown = Strength > 0.0f ? Shown : EHataLesson::Count;
		return;
	}
	if (Fight->Holding() || Ui.Blocking())
	{
		return;                                                  // the line waits with the fight
	}
	SinceBlow += Seconds;
	Age += Seconds;
	LockOnRead += Shown == EHataLesson::LockOn ? Seconds : 0.0f;
	FMarks Due(InPlace, false), Done(InPlace, false);
	Look(*Fight, *Me, *Session, Due, Done);
	for (const EHataLesson Lesson : {EHataLesson::Banner, EHataLesson::BannerFar}) { Due[static_cast<int32>(Lesson)] &= !Waits(Lesson, Ui); }
	EHataLesson Best = EHataLesson::Count;
	for (int32 I = 0; I < static_cast<int32>(EHataLesson::Count); ++I)
	{
		const EHataLesson Lesson = static_cast<EHataLesson>(I);
		const bool bKnown = Session->Profile().HasFlag(LessonFlag(Lesson));
		if (!bKnown && (Done[I] || Struck[I]))
		{
			Session->Edit().SetFlag(LessonFlag(Lesson));         // reaches the file with the next save
			UE_LOG(LogHata, Display, TEXT("Lesson: %s learned%s"), Name(Lesson), Shown == Lesson ? TEXT("") : TEXT(" before it was shown"));
			Praise = Shown == Lesson ? LessonPraise : Praise;
		}
		else if (!bKnown && Due[I] && Best == EHataLesson::Count)
		{
			Best = Lesson;
		}
	}
	Struck = FMarks(InPlace, false);

	bool bStays = Shown != EHataLesson::Count;
	if (bStays && Session->Profile().HasFlag(LessonFlag(Shown)))
	{
		Praise = FMath::Max(0.0f, Praise - Seconds);             // the line stays golden while it goes
		bStays = Praise > 0.0f;
	}
	else if (bStays)
	{
		Unasked = Due[static_cast<int32>(Shown)] ? 0.0f : Unasked + Seconds;
		bStays = Unasked < (InFight(Shown) == Fight->Quiet() || Waits(Shown, Ui) ? 0.2f : LessonStays) && Best >= Shown;
	}
	if (!bStays)
	{
		if (Best != EHataLesson::Count && Best < Shown)          // no time to fade: a blow is coming
		{
			Strength = 0.0f;
		}
		Strength = FMath::FInterpConstantTo(Strength, 0.0f, Seconds, 5.0f);
		if (Strength <= 0.0f)
		{
			Shown = Best;
			Praise = -1.0f;
			Age = Unasked = 0.0f;
			Set = FVector2D(Me->position.x, Me->position.y);
			if (Best != EHataLesson::Count)
			{
				UE_LOG(LogHata, Display, TEXT("Lesson: %s shown"), Name(Best));
			}
		}
		return;
	}
	Strength = FMath::FInterpConstantTo(Strength, 1.0f, Seconds, 8.0f);
}

void FHataLessons::Paint(FHataPaint& Paint) const
{
	if (Shown == EHataLesson::Count || Strength <= 0.01f)
	{
		return;
	}
	const hata::Fighter* Me = Arena.IsValid() ? Arena->PlayerState() : nullptr;
	if (Me && Me->phase == hata::Phase::Held && InFight(Shown))
	{
		return;                                                  // at once: that line says "dodge" as well, and means something else
	}
	if (Waits(Shown, Ui)) { return; }
	const FLessonText& Line = TextOf(Shown);
	const float Alpha = Paint.Alpha;
	Paint.Alpha *= Strength;
	// A long line in large letters gives way to the bar of his health, which grows with him.
	const float Least = Me ? FHataHud::Corner(Paint) + FHataHud::HealthWide(*Me) + 56.0f : 0.0f;
	const bool bSticks = Shown == EHataLesson::Walk && Ui.Device() != EHataDevice::Keyboard;
	// Whoever begins does not look for small letters down there.
	const float Size = (Shown == EHataLesson::Walk || Shown == EHataLesson::Strike || (Me && !bPretend && Shown == EHataLesson::Dodge) ? 32.0f : 25.0f) * Paint.TextScale;
	HataUiParts::KeyLine(Paint, Ui, bSticks ? TEXT("左摇杆走动，右摇杆转头") : Line.Before, Line.Act, Line.After, MiddleY(Paint.H), Size, Praise >= 0.0f ? Gold : Paper, Least);
	Paint.Alpha = Alpha;
}
}
