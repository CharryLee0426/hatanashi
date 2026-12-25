#include "HataUiTourStage.h"
#include "HataUnits.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

FString UHataUiTourSession::Load()
{
	const FString Root = FPaths::ProjectContentDir() / TEXT("Data");
	TArray<FString> Paths;
	IFileManager::Get().FindFilesRecursive(Paths, *Root, TEXT("*.json"), true, false);
	Paths.Sort();
	std::vector<hata::JsonValue> RunFiles;
	hata::RunCatalog Catalog;
	for (const FString& Path : Paths)
	{
		const FString Below = Path.RightChop(Root.Len() + 1);         // the folder decides, wherever the project itself lies
		TArray<uint8> Bytes;
		hata::JsonValue Json;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path))
		{
			return Path;
		}
		hata::Result Result = hata::ParseJson(std::string(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num())), Json);
		if (Result.ok && Below.StartsWith(TEXT("narrative/"))) 
		{
			Result = hata::LoadLines(Json, Lines);
			Result = Result.ok ? hata::LoadChapterStory(Json, ChapterStories) : Result;
		}
		if (const hata::JsonValue* List = Json.Find("enemies"); Result.ok && List && Below.StartsWith(TEXT("enemies/")))
		{
			for (const hata::JsonValue& Item : List->array)
			{
				hata::EnemyDef Enemy;
				Result = Result.ok ? hata::LoadEnemy(Item, Enemy) : Result;
				Catalog.Add(Enemy);
				EnemyDefs.Add(Enemy);
			}
		}
		if (const hata::JsonValue* List = Json.Find("bosses"); Result.ok && List && Below.StartsWith(TEXT("bosses/")))
		{
			for (const hata::JsonValue& Item : List->array)
			{
				hata::BossDef Boss;
				Result = Result.ok ? hata::LoadBoss(Item, Boss) : Result;
				BossDefs.Add(Boss);
			}
		}
		if (Result.ok && Below == TEXT("combat/player_moves.json"))
		{
			Result = hata::LoadFighter(Json, hata::OwnMembers{{"kits"}, {}}, PlayerDef);
			Result = Result.ok ? hata::LoadKits(Json, PlayerDef, PlayerKits) : Result;
		}
		if (Result.ok && Below.StartsWith(TEXT("story/"))) { Result = hata::LoadStrokes(Json, StrokesKnown); }
		if (Below.StartsWith(TEXT("run/"))) { RunFiles.push_back(Json); }
		if (!Result.ok)
		{
			return Path + TEXT(": ") + HataUnits::ToText(Result.error);
		}
	}
	Catalog.behaviours = hata::ImplementedBehaviours();
	const hata::Result Result = hata::LoadRunContent(RunFiles, Catalog, RunContent);
	return Result.ok ? FString() : HataUnits::ToText(Result.error);
}

void AHataUiTourArena::Stage(UHataUiTourSession& Session, const FVector& Feet, double Yaw, TConstArrayView<FHataUiTourFoe> Foes, int32 Ticks, const hata::BossDef* InBoss)
{
	Combat = MakeUnique<hata::CombatWorld>();
	Bodies.Reset();
	BossDef.Reset();
	BossIds.Reset();
	Tokens.Emplace(2);
	Memories.Reset();
	Dice = hata::Rng(7);
	States.Reset();
	AHataArena::Session = nullptr;
	bQuiet = false;
	if (InBoss)
	{
		BossDef = *InBoss;
	}
	const FRotationMatrix Heading(FRotator(0.0, Yaw, 0.0));
	const hata::Vec2 Here = HataUnits::ToCore(Feet);
	hata::FighterDef Me = Session.PlayerBase();
	if (Session.Profile().rank >= hata::Rank::Hatamoto)          // with his banner, as the game makes him
	{
		Me = hata::HeroFor(Session.Content(), Me, Session.Kits(), Session.Profile().rank, Session.Run().chapterId);
	}
	else if (const hata::KitDef* Kit = hata::KitFor(Session.Kits(), Session.Profile().rank))
	{
		Me = hata::ApplyKit(Me, *Kit);
	}
	PlayerId = Combat->Add(Me, hata::Team::Player, Here, HataUnits::ToFacing(FRotator(0.0, Yaw, 0.0)));
	Effects = MakeUnique<hata::BoonEffects>(Session.Content(), Session.Run());
	Combat->SetHooks(Effects.Get());
	Effects->EnterRoom(*Combat, PlayerId);

	TArray<hata::FighterId> Ids;
	for (const FHataUiTourFoe& Foe : Foes)
	{
		hata::FighterDef Def = *Foe.Def;
		for (hata::MoveDef& Move : Def.moves)
		{
			if (Foe.bHeavy && Move.telegraph != hata::Telegraph::None) { Move.telegraph = hata::Telegraph::Heavy; }
		}
		const hata::Vec2 There = HataUnits::ToCore(Feet + Heading.TransformVector(FVector(Foe.Ahead, Foe.Aside, 0.0) * HataUnits::CmPerMetre));
		const hata::Vec2 Way{Here.x - There.x, Here.y - There.y};
		const float Length = FMath::Max(0.01f, hata::Length(Way));
		const float Turned = Foe.Side == hata::Team::Enemy ? Length : -Length;                  // his own men look the way he does
		Ids.Add(Combat->Add(Def, Foe.Side, There, {Way.x / Turned, Way.y / Turned}));
		Combat->FindMutable(Ids.Last())->health = Def.maxHealth * Foe.Health;
		if (InBoss && (Def.id == InBoss->fighter.id || std::any_of(InBoss->members.begin(), InBoss->members.end(), [&Def](const hata::BossMember& One) { return One.fighter.id == Def.id; })))
		{
			BossIds.Add(Ids.Last());
		}
	}
	for (int32 Tick = 0; Tick < Ticks; ++Tick)
	{
		for (int32 I = 0; I < Foes.Num(); ++I)
		{
			if (Foes[I].Move && Foes[I].After == Tick)
			{
				hata::Command Command;
				Command.kind = hata::CommandKind::Attack;
				Command.direction = Combat->Find(Ids[I])->facing;
				Command.moveId = Foes[I].Move;
				Combat->Submit(Ids[I], Command);
			}
		}
		Combat->Step(false);
	}
	for (int32 I = 0; I < Foes.Num(); ++I)
	{
		hata::Fighter* Foe = Combat->FindMutable(Ids[I]);
		Foe->posture = Foe->def.maxPosture * Foes[I].Posture;
		if (Foes[I].bBroken) { Foe->phase = hata::Phase::Broken; }
	}
}

void AHataUiTourArena::GiveBaton(UHataUiTourSession& From, int32 Left, const std::vector<std::string>& Men)
{
	AHataArena::Session = &From;
	From.Run().orders = Left;
	Combat->TakeBaton(PlayerId, Left, Men);
}

void AHataUiTourArena::Does(hata::FighterId Id, const TCHAR* What)
{
	if (States.Num() <= Id) { States.SetNum(Id + 1); }
	States[Id].Mechanic = What;
}

void AHataUiTourArena::AllFall()
{
	for (const hata::Fighter& F : Combat->Fighters())
	{
		if (F.team == hata::Team::Enemy) { hata::Fighter& Man = *Combat->FindMutable(F.id); Man.health = 0.0f; Man.phase = hata::Phase::Dead; }
	}
	bQuiet = true;
}

void AHataUiTourArena::Live(TConstArrayView<TPair<hata::FighterId, const hata::EnemyDef*>> Minds, int32 Ticks, TFunctionRef<bool()> Each)
{
	for (int32 Tick = 0; Tick < Ticks; ++Tick)
	{
		for (const auto& [Id, Enemy] : Minds) { Combat->Submit(Id, hata::ThinkEnemy(*Enemy, Memories.FindOrAdd(Id), *Combat, Id, PlayerId, *Tokens, Dice)); }
		Combat->Step(true);                                      // here nobody else moves them
		if (!Each()) { return; }
	}
}
