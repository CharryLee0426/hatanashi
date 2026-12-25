#pragma once
// What the scenes of the animation workshop share: a core world with the actors that show it, and the orders one gives in it.
#include "HataAnimReview.h"
#include "HataFighter.h"
#include "HataFighterVisual.h"
#include "HataUnits.h"

inline const TCHAR* ReviewPhase(hata::Phase Phase)
{
	static const TCHAR* const Names[] = {TEXT("idle"), TEXT("startup"), TEXT("active"), TEXT("recovery"), TEXT("dodge"), TEXT("guard"), TEXT("brace"), TEXT("stagger"), TEXT("broken"), TEXT("dead"), TEXT("held"), TEXT("down")};
	return Names[static_cast<int32>(Phase)];
}

inline hata::Command AttackOrder(const std::string& Move, hata::Vec2 Aim = {1.0f, 0.0f})
{
	hata::Command Command;
	Command.kind = hata::CommandKind::Attack;
	Command.direction = Aim;
	Command.moveId = Move;
	return Command;
}

inline hata::Command PlainOrder(hata::CommandKind Kind, hata::Vec2 Way = {1.0f, 0.0f})
{
	hata::Command Command;
	Command.kind = Kind;
	Command.direction = Way;
	return Command;
}

// Does not die or tire, but staggers like anybody else.
inline hata::FighterDef SparringPartner(const hata::FighterDef& Like)
{
	hata::FighterDef Def = Like;
	Def.maxHealth = Def.maxStamina = 100000.0f;
	return Def;
}

// Stretches or drops every wind-up, as a boon can.
struct FTempo : hata::CombatHooks
{
	float Scale = 1.0f;
	virtual void OnStart(hata::CombatWorld&, const hata::Fighter& Self, hata::Action& Action) override
	{
		if (Action.kind == hata::CommandKind::Attack && Self.team == hata::Team::Player)
		{
			Action.startup = FMath::RoundToInt32(Action.startup * Scale);
		}
	}
	virtual void OnContact(hata::CombatWorld&, hata::Contact&) override {}
	virtual void AfterStep(hata::CombatWorld&, const std::vector<hata::Contact>&) override {}
};

// A little of what the arena does: steps the core and shows every fighter through his visual.
struct AHataAnimReview::FStage
{
	AHataAnimReview& Review;
	hata::CombatWorld World;
	FTempo Tempo;
	TArray<AHataFighter*> Actors;
	TMap<hata::FighterId, FString> States;
	// Where the arena draws them in the frame that falls on a tick: still where the step before has left them. From there it carries them on while the pose goes on
	// (AHataArena::Tick). With the place of this tick instead, whoever lunges would be seen one step ahead of his own feet, and pulled back when the lunge is over.
	TArray<TPair<hata::Vec2, hata::Vec2>> Drawn;
	static inline double Spent = 0.0;
	static inline int64 Shows = 0;

	explicit FStage(AHataAnimReview& InReview) : Review(InReview) { World.SetHooks(&Tempo); }
	~FStage()
	{
		for (AHataFighter* Actor : Actors)
		{
			Actor->Destroy();
		}
	}

	hata::FighterId Add(const hata::FighterDef& Def, hata::Rank Rank, hata::Team Team, hata::Vec2 Place, hata::Vec2 Facing)
	{
		const hata::FighterId Id = World.Add(Def, Team, Place, Facing);
		AHataFighter* Actor = Review.Spawn(HataUnits::ToText(Def.id), Rank, HataUnits::ToWorld(Place), HataUnits::ToRotation(Facing).Yaw);
		Actor->CoreId = Id;
		Actors.Add(Actor);
		Drawn.Reset();
		Show();
		return Id;
	}

	void Show()
	{
		for (int32 I = 0; I < Actors.Num(); ++I)
		{
			AHataFighter* Actor = Actors[I];
			const hata::Fighter* Fighter = World.Find(Actor->CoreId);
			const TPair<hata::Vec2, hata::Vec2> At = Drawn.IsValidIndex(I) ? Drawn[I] : TPair<hata::Vec2, hata::Vec2>(Fighter->position, Fighter->facing);
			Actor->SetActorLocationAndRotation(HataUnits::ToWorld(At.Key, 90.0), HataUnits::ToRotation(At.Value));
			const double Start = FPlatformTime::Seconds();
			Actor->Visual->Present(*Fighter, States.FindRef(Fighter->id), 0.0f);
			Spent += FPlatformTime::Seconds() - Start;
			++Shows;
		}
	}

	void Advance(int32 Ticks = 1)
	{
		for (; Ticks > 0; --Ticks)
		{
			Drawn.Reset();
			for (const AHataFighter* Actor : Actors)
			{
				const hata::Fighter* Fighter = World.Find(Actor->CoreId);
				Drawn.Emplace(Fighter->position, Fighter->facing);
			}
			World.Step(true);
			Show();
		}
		Drawn.Reset();
	}

	const hata::Fighter& Get(hata::FighterId Id) const { return *World.Find(Id); }
	UHataFighterVisual& Visual(int32 Index) const { return *Actors[Index]->Visual; }
};
