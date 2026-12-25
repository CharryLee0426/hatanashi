// What is said while orders are given: he calls his men by their names, the first of them answers, and whoever falls says one thing more. And what the last boss says
// about orders, his own and those of the player. The scenes are those of ARCHITECTURE.md 14.1; no chapter is named here, for only a world in which somebody has the baton
// tells of any of this.
#include "HataFlow.h"
#include "HataArena.h"
#include "HataCharacter.h"
#include "HataFighter.h"
#include "HataSession.h"
#include "HataUnits.h"

namespace
{
	hata::OrderKind OrderCalled(std::string_view Name)
	{
		for (const hata::OrderKind Kind : {hata::OrderKind::Volley, hata::OrderKind::Charge, hata::OrderKind::Shield}) { if (Name == hata::NameOf(Kind)) { return Kind; } }
		return hata::OrderKind::None;
	}
	const FString BossGivesOrder = TEXT("genkei_order_"), BossAsks = TEXT("genkei_asks"), ManListens = TEXT("attendant_listens");
}

// The last run, as the scenes of this chapter have to see it: they are asked while its run is still going on, or in the ending, when it is over.
hata::RunSummary UHataFlow::LastFor() const
{
	const hata::Profile& Profile = Session().Profile();
	hata::RunSummary Last = Profile.lastRun;
	if (Profile.run.active) { Last.chapterId = Profile.run.chapterId; }
	else if (hata::EndingOpen(Profile) && !Session().Content().chapters.empty()) { Last.chapterId = Session().Content().chapters.back().id; }
	return Last;
}

FString UHataFlow::NamesOf(const std::vector<std::string>& Men) const
{
	TArray<FString> Names;
	for (const std::string& Id : Men) { Names.Add(Session().NameOf(Id)); }
	return FString::Join(Names, TEXT("、"));
}

// True when it has to be written down at once: an order cannot be taken back, and whoever has fallen stays where he is, also when the game is closed in the next second.
bool UHataFlow::HearOrders(const hata::WorldEvent& Event)
{
	using EKind = hata::WorldEventKind;
	const hata::CombatWorld& Field = *Fight->World();
	const hata::Baton* Baton = Field.Orders();
	if (!Baton)
	{
		return false;
	}
	switch (Event.kind)
	{
		case EKind::OrderGiven:
		{
			hata::OrderTalk About{OrderCalled(Event.id), {}};
			for (const hata::OrderMan& Man : Baton->sent) { About.men.push_back(Man.id); }
			Say(TEXT("order"), FString::Printf(TEXT("%s: %s, %d left"), *HataUnits::ToText(Event.id), *NamesOf(About.men), Baton->left));
			SayOver("order_given", nullptr, {}, &About);
			bAnswerDue = true;
			return true;
		}
		case EKind::ManComes:
			if (bAnswerDue)
			{
				bAnswerDue = false;
				const hata::OrderTalk About{Baton->last, {Event.id}};
				const hata::OrderMan* Man = Event.thing >= 0 && Event.thing < static_cast<int32>(Baton->sent.size()) ? &Baton->sent[static_cast<size_t>(Event.thing)] : nullptr;
				SayOver("order_answer", Man ? Fight->BodyOf(Man->body) : nullptr, {"order_given"}, &About);
			}
			return false;
		case EKind::OrderWasted:
		{
			const hata::OrderTalk About{OrderCalled(Event.id), {}};
			Say(TEXT("order"), HataUnits::ToText(Event.id) + TEXT(" wasted"));
			SayOver("order_wasted", nullptr, {}, &About);
			return false;
		}
		case EKind::ManGoes: Say(TEXT("order"), NamesOf({Event.id}) + TEXT(" goes")); return false;
		case EKind::ManRetires: Say(TEXT("order"), NamesOf({Event.id}) + TEXT(" would have fallen, and goes back")); return false;
		case EKind::AllyFell:
		{
			const hata::Fighter* Man = Field.Find(Event.who);
			if (!Man || !Man->ordered) { return false; }
			const hata::OrderTalk About{Baton->last, {Event.id}};
			Say(TEXT("man fell"), FString::Printf(TEXT("%s, %d times by now"), *NamesOf(About.men), hata::FallsOf(Session().Profile(), Event.id)));
			SayOver("order_fallen", Fight->BodyOf(Event.who), {}, &About);
			return true;
		}
		case EKind::KeysRead:
			if (!bKeysRead)
			{
				bKeysRead = true;
				SayOver("boss_reads", Fight->BodyOf(Event.who));
			}
			return false;
		default: return false;
	}
}

// He has pressed the key and has none left. Whoever goes on pressing is not told so with every press.
void UHataFlow::OrderBarred(hata::OrderKind Kind, hata::OrderBar Bar)
{
	Say(TEXT("order key"), FString::Printf(TEXT("%s, bar %d"), UTF8_TO_TCHAR(hata::NameOf(Kind)), static_cast<int32>(Bar)));
	if (Bar == hata::OrderBar::Spent && Now == EStage::Room && !bOver && Asides.IsEmpty() && AsideFor <= 0.0f)
	{
		const hata::OrderTalk About{Kind, {}};
		SayOver("order_none", nullptr, {}, &About);
	}
}

void UHataFlow::HearBoss(AHataFighter* Body, const FString& State)
{
	const hata::BossDef* Boss = Fight.IsValid() ? Fight->Boss() : nullptr;
	if (Now != EStage::Room || bOver || !Boss || !Body)
	{
		return;
	}
	if (State.StartsWith(BossGivesOrder))
	{
		const hata::OrderTalk About{OrderCalled(HataUnits::ToStd(State.RightChop(BossGivesOrder.Len()))), {}};
		Say(TEXT("boss order"), State.RightChop(BossGivesOrder.Len()));
		SayOver("boss_orders", Body, {}, &About);
		AsideFor = 0.0f;                                              // by these words one knows which it is, and there are 90 ticks to answer it
	}
	else if (State == BossAsks)
	{
		SayOver("boss_asks");
	}
	else if (const hata::Baton* Baton = State == ManListens ? Fight->World()->Orders() : nullptr; Baton && Baton->given != HeardOrder)
	{
		// Both of his men can listen to one and the same order: that is said once.
		HeardOrder = Baton->given;
		hata::OrderTalk About;
		const hata::Fighter* Lord = Fight->BossStands();
		const FString His = Lord ? Fight->MechanicOf(Lord->id) : FString();
		for (const hata::Fighter& F : Fight->World()->Fighters()) { if (F.team == hata::Team::Enemy && hata::InFight(F) && F.told != hata::OrderKind::None) { About.order = F.told; } }
		if (About.order == hata::OrderKind::None && Lord && Lord->phase == hata::Phase::Startup && His.StartsWith(BossGivesOrder)) { About.order = OrderCalled(HataUnits::ToStd(His.RightChop(BossGivesOrder.Len()))); }
		SayOver("boss_listens", nullptr, {"order_given", "boss_orders"}, &About);
	}
}
