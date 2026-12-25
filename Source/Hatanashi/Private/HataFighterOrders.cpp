// The three orders of the player: what he does with the whisk above his hips, while his legs go on walking or stand. The rules let him go five ticks after the
// paper has fallen, and it is still in his hand then: he puts it back while he does nothing else with his hands (order_away). A blow, a leap or his guard comes
// first, and then the whisk goes into his belt by itself (FHataAnimKit::Return).
#include "HataFighterVisual.h"
#include "HataAnimClips.h"
#include "HataAnimKit.h"
#include "HataArena.h"
#include "Hata/Ai.h"
#include "Hata/Combat.h"

namespace
{
	const TCHAR* const Whisk = TEXT("SM_Saihai_A");
	constexpr const char* LastFight = "boss_genkei";
	const TCHAR* const OrderAway = TEXT("order_away");
	constexpr float OrderNever = 1000.0f;
}

bool UHataFighterVisual::Commands(const hata::Fighter& Fighter)
{
	using hata::Phase;
	return Fighter.action.kind == hata::CommandKind::Order && (Fighter.phase == Phase::Startup || Fighter.phase == Phase::Active || Fighter.phase == Phase::Recovery);
}

// Asked before he is posed.
void UHataFighterVisual::HoldWhisk(const hata::Fighter& Fighter, float Ticks)
{
	using hata::Phase;
	if (!bPlayer || !Kit)
	{
		return;
	}
	const bool bEnds = Shown.bOrder && !Commands(Fighter) && AwayAge >= OrderNever && !bFresh;
	AwayAge = Fighter.phase != Phase::Idle || Reaction ? OrderNever : bEnds ? 0.0f : FMath::Min(AwayAge + Ticks, OrderNever);
	// In the last part of the last fight nobody uses such things any more: they are put away, CombatWorld::PutAway, and not taken from him. Nowhere else.
	const bool bNow = Fighter.def.canPlant || Fighter.def.canOrder;
	const hata::BossDef* Boss = !bNow && bHadThings && FightWorld() && Arena.IsValid() ? Arena->Boss() : nullptr;
	bPutAway = !bNow && (bPutAway || (!bFresh && Boss && Boss->fighter.id == LastFight && LastPhaseOfBoss()));
	bHadWhisk = Fighter.def.canOrder || (bHadWhisk && bPutAway);
	bHadThings = bNow;
	Kit->Keeps(Whisk, bHadWhisk);
}

// The upper half of an order, over legs that walk or stand. False: he gives none, and has nothing to put away.
bool UHataFighterVisual::Orders(const hata::Fighter& Fighter, FChoice& Choice, float Time, float Ticks)
{
	if (Commands(Fighter))
	{
		Choice = ChooseMove(Fighter, Time, Ticks);
		Choice.Above = Choice.Clip;
		Choice.AboveFrame = Choice.Frame;
	}
	else
	{
		const FHataAnimClip* Away = AwayAge < OrderNever ? HataAnim::Find(OrderAway) : nullptr;
		if (!Away || AwayAge >= Away->Frames)
		{
			return false;
		}
		Choice.Above = Away;
		Choice.AboveFrame = AwayAge;
		Choice.Blend = 6.0f;
	}
	Choice.bOrder = true;
	Choice.Clip = bWalking ? nullptr : Own(TEXT("ready"));
	Choice.Frame = Choice.Clip ? FMath::Fmod(Clock * Choice.Clip->Fps / 60.0f, static_cast<float>(Choice.Clip->Frames)) : 0.0f;
	return true;
}
