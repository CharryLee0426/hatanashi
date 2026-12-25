#include "HataFighterVisual.h"
#include "HataAnimClips.h"
#include "HataAnimInstance.h"
#include "HataAnimKit.h"
#include "HataArena.h"
#include "HataBodies.h"
#include "HataFighter.h"
#include "HataSession.h"
#include "HataUnits.h"
#include "Hatanashi.h"
#include "Algo/AnyOf.h"
#include "Algo/Find.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/PackageName.h"

namespace
{
	constexpr double MeshYaw = -90.0;                // the character was modelled facing its own +Y
	constexpr float PoseTicksPerSecond = 60.0f;
	const TCHAR* const HeroMesh = TEXT("SK_Sakichi_A");
	const TCHAR* const LastWords = TEXT("last_words");       // AHataArena::LastWords
	const TCHAR* const SceneClip = TEXT("clip:");            // a scene names the clip itself, "clip:the best|the next best": the first that there is
	const TCHAR* const Misfire = TEXT("gensai_misfire");     // the only other state that says how a man lies there while he is broken
	const TCHAR* const ThrowsPot = TEXT("gensai_pot");       // he may stand behind his ramrod when he does it
	const TCHAR* const EmptyBeat = TEXT("gensai_empty");
	constexpr hata::Tick PotTicks = 40;                      // of the clip
	const TCHAR* const Together = TEXT("twin_both");         // two strike and the rules know one blade
	const TCHAR* const HasSomebody = TEXT("grappler_hold");  // on the fork, whatever has become of the thrust
	const TCHAR* const RingsBell = TEXT("bell_ring");
	const TCHAR* const OnPaper = TEXT("write_kneel");
	const TCHAR* const BannerDown = TEXT("flag_drop");       // the player's own has been struck down
	constexpr const TCHAR* NoSound = TEXT("drum_dead");          // the beat has fallen, and nobody has heard anything
	const TCHAR* const TurnsRound = TEXT("man_turns");
	const TCHAR* const SitsAround = TEXT("man_sits");
	const TCHAR* const GoesAboard = TEXT("board");
	const TCHAR* const HigakiRuns = TEXT("higaki_charge");
	const TCHAR* const HigakiTurns = TEXT("higaki_turns");
	constexpr const TCHAR* HigakiSpent = TEXT("higaki_tired");       // the same state behind the last run of a set: no word of the rules, only of this file
	constexpr const TCHAR* HigakiKneels = TEXT("higaki_halted");
	const TCHAR* const HigakiAlone = TEXT("higaki_alone");
	constexpr int32 HigakiSet = 3;                           // runs, DESIGN.md 4.3
	constexpr int32 LeadAt = 12;                             // custom primitive data: how brightly the edge of the sleeves is lit, LEAD_AT in Tools/Editor/people_assets.py

	// What a mechanicState looks like when the row of the body does not say it, ARCHITECTURE 12.1 and 13.1. A state that shows nothing of its own is not here,
	// and one whose clip does not exist yet changes nothing.
	struct FStateLook
	{
		const TCHAR* State;
		const TCHAR* Clip;
	};
	constexpr FStateLook StateLooks[] = {
		{TEXT("duelist_held"), TEXT("duel_held")}, {TEXT("duelist_drop"), TEXT("duel_held")}, {TEXT("duelist_caught"), TEXT("duel_riposte")}, {TEXT("duelist_lead"), TEXT("duel_ready")},
		{TEXT("ambusher_hide"), TEXT("shadow_crouch")}, {TEXT("ambusher_scrape"), TEXT("shadow_leap")}, {TEXT("ambusher_vanish"), TEXT("shadow_vanish")},
		{TEXT("grappler_level"), TEXT("fork_hook")}, {TEXT("grappler_fixed"), TEXT("fork_hook")}, {TEXT("grappler_hold"), TEXT("fork_hold")}, {TEXT("grappler_rope"), TEXT("fork_rope")},
		{TEXT("twin_lead"), TEXT("twin_ready")}, {TEXT("twin_both"), TEXT("twin_cross")}, {TEXT("twin_bell"), TEXT("twin_fill")}, {TEXT("twin_low"), TEXT("twin_water")},
		{TEXT("nozomi_falls"), TEXT("nozomi_fall")}, {TEXT("saku_reaches"), TEXT("saku_grasp")},
		{TEXT("bell_ring"), TEXT("bell_ring")}, {TEXT("mound_rise"), TEXT("old_rise")}, {TEXT("mound_settle"), TEXT("old_settle")},
		{TEXT("monk_stands"), TEXT("monk_stands")}, {NoSound, TEXT("drum_dead")},
		{HigakiKneels, TEXT("higaki_halted")}, {TEXT("higaki_pole"), TEXT("higaki_halted")}, {HigakiSpent, TEXT("higaki_tired")},
		{TEXT("man_sits"), TEXT("soldier_sit")}, {TEXT("man_rises"), TEXT("soldier_rise")}, {TEXT("man_turns"), TEXT("soldier_answer")},
		// Chapter 5, ARCHITECTURE 14.1. His orders, his blows and the banner are moves and need nothing here; how somebody lies and gets up again is in HataFighterKeep.cpp.
		{TEXT("genkei_open"), TEXT("genkei_open")}, {TEXT("genkei_draw"), TEXT("genkei_draw")}, {TEXT("genkei_reads"), TEXT("genkei_reads")}, {TEXT("genkei_calls"), TEXT("genkei_name")},
		{TEXT("genkei_pole"), TEXT("genkei_hangs")}, {TEXT("genkei_beaten"), TEXT("genkei_hangs")}, {TEXT("genkei_answered"), TEXT("genkei_spent")}, {TEXT("genkei_asks"), TEXT("genkei_asks")},
		{TEXT("attendant_listens"), TEXT("attendant_listens")}, {TEXT("ally_shield"), TEXT("ally_shield")}, {TEXT("ally_holds"), TEXT("ally_holds")}};

	bool SaysNext(const FString& State)                      // the next blade that falls is his, and he shows it
	{
		return State == TEXT("twin_lead") || State == TEXT("duelist_lead");
	}

	bool LightsUp(const FString& State)
	{
		return SaysNext(State) || State == Together || State == TEXT("twin_low") || State == TEXT("twin_bell") || State == TEXT("saku_reaches");
	}

	FString BodyId(FString Id)
	{
		for (const TCHAR* Prefix : {TEXT("enemy_"), TEXT("boss_"), TEXT("npc_")})
		{
			if (Id.RemoveFromStart(Prefix))
			{
				break;
			}
		}
		return Id;
	}

	template <typename T>
	T* LoadHata(const TCHAR* Folder, const FString& Name)
	{
		const FString Package = FString::Printf(TEXT("/Game/Hata/%s/%s"), Folder, *Name);
		return FPackageName::DoesPackageExist(Package) ? LoadObject<T>(nullptr, *(Package + TEXT(".") + Name)) : nullptr;
	}

	float LoopFrame(const FHataAnimClip& Clip, float Ticks)
	{
		return FMath::Fmod(Ticks * Clip.Fps / PoseTicksPerSecond, static_cast<float>(Clip.Frames));
	}

	bool IsStance(hata::Phase Phase)
	{
		return Phase == hata::Phase::Guard || Phase == hata::Phase::Brace;
	}

	bool Strikes(hata::Phase Phase)
	{
		return Phase == hata::Phase::Startup || Phase == hata::Phase::Active || Phase == hata::Phase::Recovery;
	}
}

// --- Building the body ------------------------------------------------------------------------------------------------------

void UHataFighterVisual::Clear()
{
	for (UStaticMeshComponent* Piece : Pieces)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	Pieces.Reset();
	for (UStaticMeshComponent* Piece : Laid)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	Laid.Reset();
	Falls.Reset();
	Fast = FFast();
	Backs = 0.0f;
	Later.Reset();
	for (UStaticMeshComponent* Piece : {BrokenMask.Get(), LostHat.Get()})
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	Main = Off = DrawnBow = Arrow = BrokenMask = LostHat = nullptr;
	MainHeld = OffHeld = nullptr;
	if (Kit)
	{
		Kit->Clear();
		Kit.Reset();
	}
	if (Body)
	{
		Body->DestroyComponent();
		Body = nullptr;
	}
	Solver.Reset();
}

UStaticMeshComponent* UHataFighterVisual::Attach(const TCHAR* Mesh, FName Bone, const FTransform& At, const TCHAR* Folder)
{
	UStaticMesh* Asset = LoadHata<UStaticMesh>(Folder, Mesh);
	if (!Asset || !Body)
	{
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	Piece->SetStaticMesh(Asset);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetCanEverAffectNavigation(false);
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetupAttachment(Body, Bone);
	Piece->SetRelativeTransform(At);
	Piece->RegisterComponent();
	Pieces.Add(Piece);
	return Piece;
}

const UAnimSequence* UHataFighterVisual::Load(const FHataAnimClip* Clip)
{
	if (!Clip)
	{
		return nullptr;
	}
	const FName Key(Clip->Name);
	if (const TObjectPtr<const UAnimSequence>* Found = Sequences.Find(Key))
	{
		return *Found;
	}
	const UAnimSequence* Sequence = Fetch(*Clip);
	if (Kit)
	{
		Kit->Prepare(*Clip);
	}
	return Sequence;
}

const UAnimSequence* UHataFighterVisual::Fetch(const FHataAnimClip& Clip)
{
	const FName Key(Clip.Name);
	if (const TObjectPtr<const UAnimSequence>* Found = Sequences.Find(Key))
	{
		return *Found;
	}
	const UAnimSequence* Sequence = LoadHata<UAnimSequence>(TEXT("Anim"), FString(TEXT("A_")) + Clip.Name);
	if (!Sequence)
	{
		UE_LOG(LogHata, Error, TEXT("Animation A_%s is missing; run Tools/Editor/import_anim.py, and cook /Game/Hata/Anim"), Clip.Name);
	}
	Sequences.Add(Key, Sequence);
	return Sequence;
}

void UHataFighterVisual::BreakMask()
{
	if (!Body || !BrokenMask || BrokenMask->IsVisible())
	{
		return;
	}
	for (UStaticMeshComponent* Piece : Pieces)
	{
		const FString Name = Piece && Piece->GetStaticMesh() ? Piece->GetStaticMesh()->GetName() : FString();
		if (!Name.IsEmpty() && (Name == Row.Mask || Name.StartsWith(TEXT("SM_GonzoMask_"))))      // on a borrowed body, or on his own
		{
			Piece->SetVisibility(false);                         // the face below it is complete
		}
	}
	const FVector Ahead = FRotator(0.0, Yaw, 0.0).Vector(), Aside(-Ahead.Y, Ahead.X, 0.0);
	MaskFrom = Body->GetSocketLocation(TEXT("head")) + Ahead * 14.0;
	MaskTo = MaskFrom + Ahead * 16.0 - Aside * 22.0;             // to his left; the spear lies on the other side
	MaskTo.Z = GetComponentLocation().Z;
	MaskAge = 0.0f;
	BrokenMask->SetVisibility(true);
	DropMask(0.0f);
}

void UHataFighterVisual::DropMask(float Ticks)
{
	constexpr float Gravity = 981.0f, Hop = 7.0f;                // ticks of the small bounce at the end
	if (!BrokenMask || !BrokenMask->IsVisible() || MaskAge > 90.0f)
	{
		return;
	}
	MaskAge += Ticks;
	const float Drop = FMath::Max(static_cast<float>(MaskFrom.Z - MaskTo.Z), 1.0f), Fall = FMath::Sqrt(2.0f * Drop / Gravity) * PoseTicksPerSecond;
	const float Share = FMath::Clamp(MaskAge / Fall, 0.0f, 1.0f), After = FMath::Clamp((MaskAge - Fall) / Hop, 0.0f, 1.0f);
	FVector At = FMath::Lerp(MaskFrom, MaskTo, Share * 0.85f + After * 0.15f);
	At.Z = MaskFrom.Z - Drop * Share * Share + 3.0f * 4.0f * After * (1.0f - After);
	// It leaves the face upright, turned to the front, and has tipped over flat when it lands.
	BrokenMask->SetWorldLocationAndRotation(At, FRotator(0.0, Yaw + MeshYaw + 14.0 * Share, 0.0).Quaternion() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(80.0f * (1.0f - Share))));
}

const FHataAnimClip* UHataFighterVisual::Own(const TCHAR* Suffix) const
{
	return Side(HataAnim::Find(Style, Suffix));
}

const FHataAnimClip* UHataFighterVisual::Side(const FHataAnimClip* Clip) const
{
	const FHataAnimClip* Turned = Clip && Row.bMirror ? HataAnim::Find(FString(Clip->Name) + TEXT("_m")) : nullptr;
	return Turned ? Turned : Clip;
}

const FHataAnimClip* UHataFighterVisual::StateClip(const FString& State) const
{
	if (State.StartsWith(SceneClip))
	{
		TArray<FString> Names;
		State.RightChop(FCString::Strlen(SceneClip)).ParseIntoArray(Names, TEXT("|"));
		for (const FString& One : Names) { if (const FHataAnimClip* Asked = HataAnim::Find(One)) { return Side(Asked); } }
		return nullptr;
	}
	if (const FString* Name = Row.States.Find(State))
	{
		return Side(HataAnim::Find(*Name));
	}
	const FStateLook* Look = State.IsEmpty() ? nullptr : Algo::FindByPredicate(StateLooks, [&State](const FStateLook& One) { return State == One.State; });
	const FHataAnimClip* Clip = nullptr;
	for (FString Armed = Look ? Style : FString(); !Clip && !Armed.IsEmpty(); Armed = HataBodies::BaseOf(Armed))
	{
		Clip = Side(HataAnim::Find(FString(Look->Clip) + TEXT("_") + Armed));       // the men of the mound have one for each weapon
	}
	Clip = Clip || !Look ? Clip : Side(HataAnim::Find(Look->Clip));
	return Clip || State != RingsBell ? Clip : Own(TEXT("idle"));
}

// His state as something that he does by the clock. A blow never is that: when the state outlives the move, or comes before it, he does not
// begin to strike of his own accord.
const FHataAnimClip* UHataFighterVisual::Says(const FString& State) const
{
	return Named && (Named->Active == 0 || Row.States.Contains(State)) ? Named : nullptr;
}

TArray<FString> UHataFighterVisual::StatesShown() const
{
	TArray<FString> States;
	Row.States.GenerateKeyArray(States);
	for (const FStateLook& Look : StateLooks)
	{
		// The first word of a state says whose it is.
		const FString State(Look.State), Whose = State.Left(State.Find(TEXT("_")));
		const bool bHis = Whose == Id || Whose == Style || (Whose == TEXT("twin") && Style == TEXT("dual")) || (Whose == TEXT("mound") && Id.EndsWith(TEXT("_old"))) || (Whose == TEXT("man") && Id.StartsWith(TEXT("red_"))) || (Whose == TEXT("ally") && Id.StartsWith(TEXT("ally_")))
			|| ((Whose == TEXT("genkei") || Whose == TEXT("attendant")) && Id.StartsWith(Whose + TEXT("_")) && !bCivilian);
		if (bHis && StateClip(State))
		{
			States.AddUnique(State);
		}
	}
	return States;
}

const hata::CombatWorld* UHataFighterVisual::FightWorld()
{
	if (StageWorld)
	{
		return StageWorld;
	}
	if (!Arena.IsValid())
	{
		TActorIterator<AHataArena> It(GetWorld());
		Arena = It ? *It : nullptr;
	}
	return Arena.IsValid() ? Arena->World() : nullptr;
}

// Two bodies strike as one, and the rules give the blow to one of them: the other keeps step with it, whatever has become of its length. When the
// blades have fallen he follows through as well, until he has somewhere to go.
const hata::Fighter* UHataFighterVisual::InStepWith(const hata::Fighter& Fighter, const FString& MechanicState)
{
	const bool bNow = MechanicState == Together;
	const bool bFree = Fighter.phase == hata::Phase::Idle || Fighter.phase == hata::Phase::Guard;
	const hata::CombatWorld* World = bFree && !Reaction && (bNow || (bInStep && !bWalking)) ? FightWorld() : nullptr;
	if (World)
	{
		for (const hata::FighterId Twin : StageWorld ? StageBodies : Arena->BossBodies())
		{
			const hata::Fighter* Other = World->Find(Twin);
			if (Other && Twin != Fighter.id && Strikes(Other->phase) && (bNow || (Other->phase == hata::Phase::Recovery && Shown.Serial / 2 == Other->action.swing)))
			{
				return Other;
			}
		}
	}
	return nullptr;
}

// Two things that Gensai does have no mechanicState, because nothing in the rules hangs on them: he looks up at the platform when a row whose
// rack is broken does not fire (GensaiLook::Miscounts in BossGensai.cpp), and in the last phase he throws a pot himself. Read from the world.
FString UHataFighterVisual::SeenState(const hata::Fighter& Fighter, const FString& ToldState)
{
	const FString MechanicState = KeepState(Fighter, ToldState);
	if (MechanicState == HigakiTurns && RunsInRow >= HigakiSet)
	{
		return HigakiSpent;                         // he stands there and gets his breath back
	}
	if (MechanicState == LastWords || !StateClip(EmptyBeat) || !StateClip(ThrowsPot))
	{
		return MechanicState;
	}
	const hata::CombatWorld* World = FightWorld();
	const hata::Fighter* Leader = World && Arena.IsValid() ? Arena->BossStands() : nullptr;
	if (!Leader || Leader->id != Fighter.id || !Arena->BossMemory())
	{
		return MechanicState;
	}
	const hata::Tick Now = World->Now();
	if (MechanicState.IsEmpty())
	{
		for (const hata::Prop& Prop : World->Props())
		{
			if (Prop.def.kind == hata::PropKind::Pot && Prop.def.carrier == Fighter.id && Now - Prop.since < PotTicks)
			{
				return ThrowsPot;
			}
		}
	}
	for (const hata::Hazard& Hazard : World->Hazards())
	{
		if (Hazard.def.lane && Hazard.def.owner == Fighter.id && Hazard.age < Hazard.def.warn)
		{
			return MechanicState;                   // another row has its lanes lit: he has no time to wonder
		}
	}
	const hata::Tuning& Tuning = Arena->Boss()->tuning;
	const int32 Gap = FMath::RoundToInt32(hata::Tuned(Tuning, "row_gap", 110.0f)), Looks = FMath::RoundToInt32(hata::Tuned(Tuning, "empty_ticks", 60.0f));
	hata::BeatClock Beat = Arena->BossMemory()->beat;
	for (const hata::GunRow& Gunners : hata::GunRows(*Arena->Boss(), *Arena->BossMemory(), *World))
	{
		const int32 Round = Beat.Count(Now);
		if (Gunners.silent && Round >= 0 && Now - Beat.from - Round * Beat.every < Looks)
		{
			return EmptyBeat;
		}
		Beat.from += Gap;                           // the next row
	}
	return MechanicState;
}

namespace
{
	// Of the bone, in the space of the body, while it was modelled.
	FTransform HeadModelled(const USkeletalMesh& Mesh)
	{
		const FReferenceSkeleton& Bones = Mesh.GetRefSkeleton();
		FTransform Head = FTransform::Identity;
		for (int32 Bone = Bones.FindBoneIndex(TEXT("head")); Bone != INDEX_NONE; Bone = Bones.GetParentIndex(Bone))
		{
			Head *= Bones.GetRefBonePose()[Bone];
		}
		return Head;
	}
}

USkeletalMesh* UHataFighterVisual::MeshOf(const FHataBody& One, bool& bOutBorrowed)
{
	USkeletalMesh* Mesh = LoadHata<USkeletalMesh>(TEXT("Characters"), TEXT("SK_") + One.Id);
	bOutBorrowed = Mesh == nullptr;
	Mesh = Mesh || One.Mesh.IsEmpty() ? Mesh : LoadHata<USkeletalMesh>(TEXT("Characters"), One.Mesh);
	return Mesh ? Mesh : LoadHata<USkeletalMesh>(TEXT("Characters"), HeroMesh);
}

// The body has this mesh now.
void UHataFighterVisual::Inhabit(USkeletalMesh& Mesh)
{
	if (UHataAnimInstance* Instance = Cast<UHataAnimInstance>(Body->GetAnimInstance()))
	{
		Solver = Instance->Body;
	}
	HeadAtRest = HeadModelled(Mesh).GetRotation();
	Body->SetEvaluateWorldPositionOffset(false);        // Face() asks for it when there is something to see
	bFaceMoves = false;
}

// The weapons of his stance, and what he wears.
void UHataFighterVisual::Arm(const FString& DefId, bool bBorrowed)
{
	const FString Armed = HataAnim::ArmedLike(Style);
	Kit = MakeShared<FHataAnimKit>(*Body, Armed);
	for (const FHataAnimHeld& Held : HataAnim::Held())
	{
		if (Armed == Held.Style)
		{
			UStaticMeshComponent* Piece = Attach(Held.Mesh, Held.Bone, Held.At);
			if (const FString Other = Piece ? FString() : HataBodies::PropFor(Held.Mesh); !Other.IsEmpty())
			{
				Piece = Attach(*Other, Held.Bone, Held.At);                   // with the same grip
			}
			UE_CLOG(!Piece, LogHata, Warning, TEXT("%s: the mesh %s is missing"), *DefId, Held.Mesh);
			Kit->Adopt(Held, Piece);
			(Held.bLeft ? Off : Main) = Piece;
			(Held.bLeft ? OffHeld : MainHeld) = &Held;
		}
		else if (FString How = Held.Style; (bBorrowed || !Row.Mesh.IsEmpty()) && How.RemoveFromStart(TEXT("wear"), ESearchCase::CaseSensitive) && (How.IsEmpty() || How.RemoveFromStart(TEXT("."))))      // over a borrowed body, or things that a body of its own puts on and off
		{
			if (Wears(Held.Mesh) && Row.WearAt.FindRef(Held.Mesh) == How)     // there may be more than one place for a thing
			{
				UStaticMeshComponent* Piece = Attach(Held.Mesh, Held.Bone, Held.At);
				Piece = Piece ? Piece : Attach(Held.Mesh, Held.Bone, Held.At, TEXT("Maps/Kit/Meshes"));
				if (Piece)
				{
					Kit->Wear(Held, *Piece);
				}
			}
		}
	}
	if (Style == TEXT("bow") && OffHeld)
	{
		DrawnBow = Attach(TEXT("SM_Bow_B"), OffHeld->Bone, OffHeld->At);
		Arrow = Attach(TEXT("SM_Arrow_A"), TEXT("hand_r"), FTransform::Identity);
		for (UStaticMeshComponent* Piece : {DrawnBow.Get(), Arrow.Get()})
		{
			if (Piece)
			{
				Piece->SetVisibility(false);
			}
		}
	}
}

void UHataFighterVisual::Disarm()
{
	if (Kit)
	{
		Kit->Lying(Laid);
		Kit->Clear();
		Kit.Reset();
	}
	for (UStaticMeshComponent* Piece : Pieces)
	{
		if (Piece)
		{
			Piece->DestroyComponent();
		}
	}
	Pieces.Reset();
	Main = Off = DrawnBow = Arrow = nullptr;
	MainHeld = OffHeld = nullptr;
}

// The clip, and the things in it on this kit, which may be younger than the clip.
void UHataFighterVisual::Prepare(const FHataAnimClip* Clip)
{
	Load(Clip);
	if (Clip && Kit)
	{
		Kit->Prepare(*Clip);
	}
}

// Everything this fighter can need, so that nothing is read from disk during the fight. Attacks follow in LoadClips().
void UHataFighterVisual::LoadStance()
{
	for (FString Stance = Style; !Stance.IsEmpty(); Stance = HataBodies::BaseOf(Stance))
	{
		for (const FHataAnimClip& Clip : HataAnim::Clips())
		{
			const FString Name(Clip.Name);
			if (Name.StartsWith(Stance + TEXT("_")) && !Name.EndsWith(TEXT("_m")))
			{
				Prepare(Side(&Clip));
			}
		}
		for (const TCHAR* Rise : {TEXT("down_rise_"), TEXT("down_rise_back_")})
		{
			Prepare(bPlayer || bCivilian ? nullptr : Side(HataAnim::Find(Rise + Stance)));
		}
	}
	for (const TMap<FString, FString>* List : {&Row.Clips, &Row.States})
	{
		for (const auto& [For, Clip] : *List)
		{
			Prepare(Side(HataAnim::Find(Clip)));
		}
	}
	for (const FString& State : StatesShown())
	{
		Prepare(StateClip(State));
	}
}

void UHataFighterVisual::LoadClips(const hata::Fighter& Fighter)
{
	for (const hata::MoveDef& Move : Fighter.def.moves)
	{
		const FHataAnimClip* Clip = Side(HataAnim::FindMove(HataUnits::ToText(Move.id)));
		Prepare(Clip);
		for (const TCHAR* Twin : {TEXT("_open"), TEXT("_two"), TEXT("_low")})       // Opened, StuckAfter
		{
			Prepare(Clip && !bPlayer ? HataAnim::Find(FString(Clip->Name) + Twin) : nullptr);
		}
	}
	for (const TCHAR* Extra : {TEXT("player_spear_brace"), TEXT("katana_brace_hit"), TEXT("player_katana_parry")})
	{
		Prepare(bPlayer ? HataAnim::Find(Extra) : nullptr);
	}
}

void UHataFighterVisual::Setup(const FString& DefId, hata::Rank Rank)
{
	Clear();
	Id = BodyId(DefId);
	bPlayer = Id.StartsWith(TEXT("player"));
	if (const FHataBody* Known = bPlayer ? &HataBodies::Hero(Rank) : HataBodies::Find(Id))
	{
		Row = *Known;
		Id = Row.Id;
	}
	else
	{
		// Somebody new: fighters come as enemy_ or boss_, everybody else simply stands there.
		const bool bFighter = DefId.StartsWith(TEXT("enemy_")) || DefId.StartsWith(TEXT("boss_"));
		Row = FHataBody();
		Row.Id = Id;
		Row.Style = bFighter ? TEXT("katana") : TEXT("hub");
		Row.Pose = bFighter ? FString() : FString(TEXT("stand"));
		UE_CLOG(bFighter, LogHata, Warning, TEXT("%s has no row in Content/Data/bodies; he fights with a sword until he gets one"), *DefId);
	}
	Style = Row.Style;
	bCivilian = !Row.Pose.IsEmpty();

	bool bBorrowed = false;
	USkeletalMesh* Mesh = MeshOf(Row, bBorrowed);
	if (bBorrowed && !bPlayer)
	{
		UE_LOG(LogHata, Log, TEXT("SK_%s does not exist yet; %s wears the body of %s"), *Id, *DefId, Mesh ? *Mesh->GetName() : HeroMesh);
	}
	if (!Mesh || !GetOwner())
	{
		UE_LOG(LogHata, Error, TEXT("%s has no body: %s is missing"), *DefId, HeroMesh);
		return;
	}
	Body = NewObject<USkeletalMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	Body->SetSkeletalMeshAsset(Mesh);
	Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Body->SetAnimInstanceClass(UHataAnimInstance::StaticClass());
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetupAttachment(this);
	Body->SetRelativeRotation(FRotator(0.0, MeshYaw, 0.0));
	Body->SetRelativeScale3D(FVector(bBorrowed ? Row.Scale : 1.0f));
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Body->RegisterComponent();
	Body->SetComponentTickEnabled(false);          // Present() poses it, right after the capsule has moved
	Inhabit(*Mesh);
	Arm(DefId, bBorrowed);
	if (Id == TEXT("gonzo") && !bBorrowed)
	{
		// The mask he wears was modelled on his face, in the space of his body.
		Attach(TEXT("SM_GonzoMask_C"), TEXT("head"), HeadModelled(*Mesh).Inverse(), TEXT("Characters"));
	}
	const auto LiesUnseen = [this](UStaticMesh* Asset)      // it waits until he has lost what it shows
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(GetOwner());
		Piece->SetStaticMesh(Asset);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetupAttachment(this);
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetUsingAbsoluteRotation(true);
		Piece->SetUsingAbsoluteScale(true);
		Piece->SetVisibility(false);
		Piece->RegisterComponent();
		return Piece;
	};
	if (UStaticMesh* Halves = Row.BrokenMask.IsEmpty() ? nullptr : LoadHata<UStaticMesh>(TEXT("Props"), Row.BrokenMask))
	{
		BrokenMask = LiesUnseen(Halves);
	}
	if (UStaticMesh* Hat = Row.Wear.Contains(TEXT("SM_RedHat_A")) ? LoadHata<UStaticMesh>(TEXT("Props"), TEXT("SM_RedHat_A")) : nullptr)
	{
		LostHat = LiesUnseen(Hat);
	}

	LoadStance();
	Foresee();
	const UGameInstance* Game = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UHataSession* Session = Game ? Game->GetSubsystem<UHataSession>() : nullptr;
	const hata::RoomDef* Room = Session ? Session->CurrentRoom() : nullptr;
	RestIn(Room ? HataUnits::ToText(Room->id) : FString());
	for (const TCHAR* Extra : {TEXT("held"), TEXT("held_break"), TEXT("pot_kick"), TEXT("pot_kick_katana"), OnPaper, BannerDown, TEXT("order_away")})
	{
		Load(bPlayer ? HataAnim::Find(Extra) : nullptr);
	}
	LoadTalk();
	Ribs = 0.0f;
	bPoleStands = bPoleGiven = bPoleLies = bPoleGone = bHadThings = bHadWhisk = bPutAway = false;
	DropAge = AwayAge = 1000.0f;
	RunsInRow = 0;
	bHasField = bMenSit = bBreaksOff = false;
	bFriend = bAside = bBare = bSwaps = bSinks = bStoodUp = false;
	HatAge = 1000.0f;
	Rival = nullptr;
	TakesAge = SitsAge = RisesAge = 1000.0f;
	Named = nullptr;
	FreeAge = 1000.0f;
	bFresh = true;
	bSpeaks = false;
	BlinkIn = FMath::FRandRange(0.5f, 5.0f);
	Asleep = 0.0f;
	Shown = FChoice();
	Reaction = nullptr;
	Homeward = nullptr;
	bInStep = bWrites = false;
	WroteAge = -1.0f;
	bRests = bKneels = bGiven = bRestAtOnce = bHit = false;
	Turn(ERest::Drawn);
	Lead = Leapt = LeapWant = 0.0f;
	Clock = static_cast<float>(GetTypeHash(GetOwner()->GetFName()) % 600);       // people do not breathe in step
}

void UHataFighterVisual::RestIn(const FString& Room)
{
	const FString* Here = Row.Rooms.Find(Room);
	Row.Pose = Here ? *Here : Row.Pose;
	for (const FString& Rests : {Row.Pose, Row.Pose + TEXT("_talk")})
	{
		Load(bCivilian && !Own(*Rests) ? HataAnim::Find(Rests) : nullptr);           // the crowd has clips under names of their own
	}
}

// --- Reading the fight ------------------------------------------------------------------------------------------------------

const AActor* UHataFighterVisual::Opponent() const
{
	const UWorld* World = GetWorld();
	if (!World || StageFoe.IsValid())
	{
		return StageFoe.Get();
	}
	if (!bPlayer)
	{
		if (Rival.IsValid() || bFriend)
		{
			return Rival.Get();
		}
		const APlayerController* Controller = World->GetFirstPlayerController();
		return Controller && Controller->GetPawn() != GetOwner() ? Controller->GetPawn() : nullptr;
	}
	const AActor* Nearest = nullptr;
	double Best = FMath::Square(1500.0);
	for (TActorIterator<AHataFighter> It(World); It; ++It)
	{
		const bool bFoe = !It->bNoFoe && (It->DefId.StartsWith(TEXT("enemy_")) || It->DefId.StartsWith(TEXT("boss_")));
		const double Distance = FVector::DistSquared2D(It->GetActorLocation(), GetComponentLocation());
		const UHataFighterVisual* One = It->Visual;
		if (*It != GetOwner() && bFoe && !(One && (One->LastPhase == hata::Phase::Dead || One->LastPhase == hata::Phase::Down || One->bFriend || One->LastState == SitsAround)) && Distance < Best)
		{
			Best = Distance;
			Nearest = *It;
		}
	}
	return Nearest;
}

void UHataFighterVisual::ReadEvents(const hata::Fighter& Fighter, const FString& MechanicState, float Ticks)
{
	using hata::Phase;
	const bool bStaysDown = !bFresh && Fighter.phase == Phase::Dead && LastPhase == Phase::Down;       // he has lain there, and now nobody calls him any more: he does not fall once more
	const bool bNew = !bStaysDown && (bFresh || Fighter.phase != LastPhase || Fighter.phaseTick < LastPhaseTick);
	PhaseAge = bNew ? 0.0f : PhaseAge + Ticks;
	PhaseSerial += bNew ? 1 : 0;
	StateAge = bFresh || MechanicState != LastState ? 0.0f : StateAge + Ticks;
	if (bFresh || MechanicState != LastState)
	{
		RunsInRow = MechanicState != HigakiRuns ? RunsInRow : LastState == HigakiTurns && !bFresh ? RunsInRow + 1 : 1;
		RisesAge = LastState == HigakiKneels && Shown.Clip && Shown.Clip == Named ? 0.0f : RisesAge;
	}
	const FHataAnimClip* Shows = StateClip(MechanicState);
	NamedAge = bFresh || Shows != Named ? 0.0f : NamedAge + Ticks;       // two states can be one clip: he aims, and then he only stands stiller
	NamedBehind = bFresh || Shows != Named ? 0.0f : NamedBehind;
	Named = Shows;
	FreeAge = bNew && LastPhase == Phase::Held && !bFresh ? 0.0f : FreeAge + Ticks;
	Clock += Ticks;
	RisesAge += Ticks;
	FlinchAge += Ticks;
	ReactionAt += Ticks;

	const bool bStruck = !bFresh && Fighter.health < LastHealth - 0.01f;
	const bool bJolt = !bFresh && Fighter.hitstop > LastHitstop;
	const bool bReels = Fighter.phase == Phase::Stagger || Fighter.phase == Phase::Broken || Fighter.phase == Phase::Down || Fighter.phase == Phase::Dead;
	if (bStruck || (bNew && bReels) || (bJolt && IsStance(Fighter.phase)))
	{
		// Away from the attacker of the last event. Without one (a boon, a fall) it was whoever is fighting this one.
		FVector From = GetForwardVector();
		const AActor* Foe = bStriker ? nullptr : Opponent();
		if (bStriker || Foe)
		{
			From = ((bStriker ? Striker : Foe->GetActorLocation()) - GetComponentLocation()).GetSafeNormal2D(UE_SMALL_NUMBER, From);
		}
		const FVector Facing = FRotator(0.0, Yaw, 0.0).Vector();
		const double Ahead = From | Facing, Leftwards = From | FVector(Facing.Y, -Facing.X, 0.0);
		if (bNew && bReels)
		{
			bFromBehind = Ahead < -0.15;
		}
		if (!bReels)
		{
			FlinchFrom = FVector2D(-Ahead, -Leftwards) * (bStruck ? 17.0 : 9.0);
			FlinchAge = 0.0f;
		}
	}
	bHit = bJolt || (bStruck && bStriker);
	bStriker = false;
	if (!IsStance(Fighter.phase) || (Reaction && ReactionAt >= Reaction->Frames - (Reaction->Startup > 0 ? Reaction->Startup : 0)))
	{
		Reaction = nullptr;
	}
	if (bJolt && IsStance(Fighter.phase))
	{
		// A stance that is struck keeps its phase, so the answer has to be read from the shock alone.
		const bool bParried = Fighter.phase == Phase::Guard && Fighter.def.parryWindow > 0 && Fighter.phaseTick <= Fighter.parryTicks && !bStruck;
		const FHataAnimClip* Answer = nullptr;
		if (Fighter.phase == Phase::Brace)
		{
			Answer = Style == TEXT("katana") ? HataAnim::Find(TEXT("katana_brace_hit")) : HataAnim::Find(TEXT("player_spear_brace"));
		}
		else if (bParried && Style == TEXT("katana"))
		{
			Answer = HataAnim::Find(TEXT("player_katana_parry"));
		}
		Reaction = Answer ? Answer : Own(TEXT("block"));
		ReactionAt = 0.0f;
		++PhaseSerial;
	}
	if (bPlayer && (Fighter.phase != Phase::Idle || bStruck))
	{
		CalmAge = 0.0f;
	}
	else
	{
		CalmAge += Ticks;
	}
}

// How long ago the brain has said what he shows of his own accord. A blow that stops him for a moment does not stop the gunners' count, nor does
// a stagger or a leap: he joins a sign where it is by now, and what he has missed in the middle of one he makes up for at twice the speed.
float UHataFighterVisual::SignAge(float Ticks)
{
	const bool bShown = Shown.Clip == Named || Shown.Above == Named;
	const float MadeUp = bShown ? FMath::Min(NamedBehind, Ticks) : NamedBehind;
	NamedBehind -= MadeUp;
	NamedAge += MadeUp;
	return NamedAge;
}

// Somebody hangs in his hand: the rules keep him there for longer than the move lasts, or let him tear himself loose before it is over.
bool UHataFighterVisual::Grips(const hata::Fighter& Fighter)
{
	const hata::CombatWorld* World = FightWorld();
	return World && Algo::AnyOf(World->Fighters(), [&Fighter](const hata::Fighter& One) { return One.phase == hata::Phase::Held && One.heldBy == Fighter.id; });
}

// The rules may give him his blades back long before his body can be there: his recovery is over from one tick to the next, and he stands in the
// middle of a lunge. He lets the blow come to rest, comes out of it on his own feet, faster than he would have otherwise, and only then he walks or
// stands. A blow that meets his guard meanwhile is caught from where he is, and a sign is given from there: that one waits for nothing but the sword
// that sticks in the ground.
bool UHataFighterVisual::GoesHome(const hata::Fighter& Fighter, bool bSign, float Ticks)
{
	constexpr float Settles = 3.0f, Returns = 1.9f, Hurries = 2.2f;       // frames of the clip in a tick: until the first foot leaves the ground, then, and when his next blow is due
	constexpr double Far = 80.0;                                          // centimetres: the rules carry him further than two steps can
	const bool bFree = Fighter.phase == hata::Phase::Idle || Fighter.phase == hata::Phase::Guard, bNext = bSign && Fighter.phase == hata::Phase::Recovery;
	if (!Homeward && (bFree || bNext) && Shown.Clip && Shown.Clip->Home >= 0 && Shown.Frame >= Shown.Clip->Startup)
	{
		Homeward = Shown.Clip;
		HomeAt = Shown.Frame == Shown.Clip->LoopFrom ? Shown.Clip->LoopTo : Shown.Frame;       // the same picture at both ends of a round
		HomeSerial = Shown.Serial;
		HomeFrom = GetComponentLocation();
	}
	if (!Homeward)
	{
		return false;
	}
	bReaches = Algo::AnyOf(HataAnim::HeldIn(*Homeward), [this](const FHataAnimHeld* Held)
	{
		return FCString::Strcmp(Held->Bone, TEXT("root")) == 0 && HomeAt >= Held->First && HomeAt <= Held->Last && Held->Last < Homeward->Frames;
	});
	HomeAt += Ticks * (bSign && bReaches ? Hurries : HomeAt < Homeward->Home ? Settles : Returns);
	const bool bCarried = HomeAt >= Homeward->Home && FVector::Dist2D(GetComponentLocation(), HomeFrom) > Far;
	if (Shown.Clip != Homeward || !(bFree || bNext) || (!bReaches && (bNext || bCarried)) || HomeAt >= Homeward->Frames)
	{
		Homeward = nullptr;
		if (bWalking)
		{
			SetOff();
		}
		return false;
	}
	return true;
}

// Where he is in his last words. Some have a moment in them that has to last until he has said what it is about: he waits there, round and round,
// and goes on when he begins his second line, or when nobody has said anything for ten seconds.
float UHataFighterVisual::WordsAge(const FHataAnimClip& Clip, float Ticks)
{
	constexpr float Longest = 600.0f;
	if (Clip.WaitTo <= Clip.WaitFrom)
	{
		return PhaseAge;
	}
	if (PhaseAge <= 0.0f || Shown.Clip != &Clip)
	{
		Hung = HungFor = 0.0f;
		SpokeBefore = Spoke;
		bHangs = true;
		bHeard = false;
	}
	if (!bHangs)
	{
		return PhaseAge - Hung;
	}
	const float Rate = Clip.Fps / PoseTicksPerSecond, Frame = (PhaseAge - Hung) * Rate;
	HungFor = Spoke > SpokeBefore && !bHeard ? 0.0f : HungFor + Ticks;
	bHeard = Spoke > SpokeBefore;
	if (Frame >= Clip.WaitFrom && (Spoke > SpokeBefore + 1 || HungFor > Longest))
	{
		bHangs = false;
		Hung = PhaseAge - Clip.WaitTo / Rate;
	}
	else if (Frame >= Clip.WaitTo)
	{
		Hung += (Clip.WaitTo - Clip.WaitFrom) / Rate;
	}
	return PhaseAge - Hung;
}

UHataFighterVisual::FChoice UHataFighterVisual::ChooseMove(const hata::Fighter& Fighter, float Time, float Ticks)
{
	using hata::Phase;
	FChoice Choice;
	const bool bBegins = bFresh || Shown.Serial / 2 != Fighter.action.swing || (Fighter.phase == Phase::Startup && PhaseAge <= 0.0f);
	ShortAt = bBegins ? -1.0f : ShortAt;
	GripsUntil = bBegins ? -1.0f : GripsUntil;
	LetGoAt = bBegins ? -1.0f : LetGoAt;
	bBreaksOff &= !bBegins;
	Choice.Serial = Fighter.action.swing * 2;
	if (Fighter.moveIndex < 0 || Fighter.moveIndex >= static_cast<int32>(Fighter.def.moves.size()))
	{
		Choice.Clip = Own(TEXT("ready"));
		return Choice;
	}
	const hata::MoveDef& Move = Fighter.def.moves[Fighter.moveIndex];
	const FString MoveId = HataUnits::ToText(Move.id);
	Choice.Clip = Side(HataAnim::FindMove(MoveId));
	if (const FString* StandIn = Choice.Clip ? nullptr : Row.Clips.Find(MoveId))
	{
		Choice.Clip = Side(HataAnim::Find(*StandIn));
	}
	if (const FHataAnimClip* Spent = RunsInRow >= HigakiSet && Choice.Clip ? HataAnim::Find(FString(Choice.Clip->Name) + TEXT("_tired")) : nullptr)
	{
		Choice.Clip = Spent;                          // of the same length in all its parts
	}
	Choice.Clip = StuckAfter(Opened(Fighter, Choice.Clip));
	if (!Choice.Clip)
	{
		// anim_build.py and import_anim.py refuse such data, so this is only seen while somebody is adding a move.
		bool bKnown = false;
		Missing.Add(MoveId, &bKnown);
		UE_CLOG(!bKnown, LogHata, Error, TEXT("%s has no clip; another attack stands in for it"), *MoveId);
		Choice.Clip = HataAnim::Find(HataBodies::StrikeOf(Style));
	}
	if (Named && Choice.Clip && Row.States.FindKey(Choice.Clip->Name))
	{
		// A drill in several parts, or a thing that is set down: the brain says how far he is.
		Choice.Clip = Named;
		if (Named->Active == 0)
		{
			Choice.Frame = HataAnim::FrameAt(*Named, FMath::Min(NamedAge, PhaseAge));
			return Choice;
		}
	}
	if (bBegins)
	{
		const bool bAnswer = Move.id == Fighter.def.braceMove || Move.id == Fighter.def.parryMove;
		// The blade that has said whose blow this is does not go down to be raised once more.
		const FHataAnimClip* Before = Shown.Above ? Shown.Above : Shown.Clip;
		SignedTo = !bFresh && Choice.Clip->Sign >= 0 && SaysNext(LastState) && Before && Before->Active == 0 && Before == StateClip(LastState) ? FMath::Min<float>(Choice.Clip->Sign, Shown.Above ? Shown.AboveFrame : Shown.Frame) : 0.0f;
		bKicking = bPlayer && bPotAhead && !bAnswer && Fighter.action.kind != hata::CommandKind::Plant && Fighter.action.kind != hata::CommandKind::Order && Move.telegraph != hata::Telegraph::Heavy && (Style == TEXT("katana") || Style == TEXT("spear"));
	}
	Choice.Clip = bKicking ? HataAnim::Find(Style == TEXT("katana") ? TEXT("pot_kick_katana") : TEXT("pot_kick")) : Choice.Clip;
	// Each phase of the clip is stretched over the same phase of the core, whatever a hook has done to its length. The core
	// lands a hit on the first active tick and holds that picture, so by then the weapon has already arrived.
	const float M = Choice.Clip->Meet, End = Choice.Clip->Startup + Choice.Clip->Active, R = Choice.Clip->Frames - End;
	bool bSnatches = ShortAt >= 0.0f;
	const auto Share = [Time](hata::Tick Length) { return Length > 0 ? FMath::Clamp(Time / static_cast<float>(Length), 0.0f, 1.0f) : 1.0f; };
	switch (Fighter.phase)
	{
	case Phase::Startup:
		if (!bBegins && Choice.Clip->CutFrom >= 0 && Fighter.action.startup < LastStartup)
		{
			ShortAt = Time;                           // somebody has made him hurry, wherever he was with it
			ShortFrom = Shown.Frame;
		}
		Choice.Frame = SignedTo + (M - SignedTo) * Share(Fighter.action.startup);
		Choice.Blend = FMath::Clamp(Fighter.action.startup * 0.45f, 2.0f, Shown.Clip && Shown.Clip == StateClip(HigakiKneels) ? 18.0f : 6.0f);       // from a knee it takes longer
		if (ShortAt >= 0.0f)
		{
			// He finishes what he cannot leave undone in a hurry, and lets go of the rest. Then comes what has to be seen, as fast as it was made
			// or in two thirds of the time that is left, and the end of the wind-up in what remains. Whoever is past one of these does not go back.
			const float From = FMath::Max<float>(ShortFrom, Choice.Clip->CutFrom), To = FMath::Max<float>(From, Choice.Clip->CutTo);
			const float Left = FMath::Max(Fighter.action.startup - ShortAt, 1.0f), Since = Time - ShortAt, Undone = FMath::Max(Choice.Clip->CutAfter - ShortFrom, 0.0f);
			const float Rush = FMath::Min(Undone / 2.0f, Left / 3.0f), First = FMath::Min(To - From, (Left - Rush) * 2.0f / 3.0f), Then = Since - Rush;
			bSnatches = Then >= 0.0f;
			Choice.Frame = !bSnatches ? ShortFrom + Undone * Since / Rush : Then < First ? From + (To - From) * Then / First : To + (M - To) * FMath::Clamp((Then - First) / (Left - Rush - First), 0.0f, 1.0f);
			Choice.Blend = 7.0f;
		}
		break;
	case Phase::Active:
		Choice.Frame = M + (End - M) * Share(Move.active);
		Choice.Blend = 2.5f;                          // only matters without any wind-up: straight into the blow
		Choice.HeadStart = 1.8f;
		break;
	default:
		Choice.Frame = End + R * Share(Move.recovery);
		Choice.Blend = 5.0f;
		bBreaksOff |= Choice.Clip->Active > 60 && Shown.Clip == Choice.Clip && End - Shown.Frame > 8.0f && LastPhase == Phase::Active;       // a run is over wherever it has met somebody
		Choice.Blend = bBreaksOff ? 9.0f : Choice.Blend;
		if (Move.hold > 0 && Choice.Clip->LoopTo > Choice.Clip->LoopFrom)
		{
			if (Choice.Frame >= Choice.Clip->LoopFrom && LetGoAt < 0.0f && Grips(Fighter))
			{
				Choice.Frame = HataAnim::FrameAt(*Choice.Clip, End + PhaseAge);
				GripsUntil = Time;
			}
			else if (GripsUntil >= 0.0f)
			{
				// What is left of the clip fits into what is left of the recovery.
				LetGoAt = GripsUntil;
				Choice.Frame = Choice.Clip->LoopTo + (Choice.Clip->Frames - Choice.Clip->LoopTo) * FMath::Clamp((Time - LetGoAt) / FMath::Max(Move.recovery - LetGoAt, 1.0f), 0.0f, 1.0f);
			}
			else if (Choice.Clip->Home >= 0 && Choice.Frame > Choice.Clip->LoopFrom)
			{
				// There is nobody to tug at. The hand stays out for a moment, and then she goes for the sword that she will need for the next blow.
				constexpr float Stays = 3.0f;
				const float Past = Choice.Frame - Choice.Clip->LoopFrom - Stays;
				Choice.Frame = Past < 0.0f ? Choice.Clip->LoopFrom : FMath::Min<float>(Choice.Clip->LoopTo + Past, Choice.Clip->Frames);
			}
		}
		break;
	}
	if (Choice.Clip->Passes[2] >= 0.0f)
	{
		const hata::Tick Length = Fighter.phase == Phase::Startup ? Fighter.action.startup : Fighter.phase == Phase::Active ? Move.active : Move.recovery;
		Choice.Frame = Seek(Fighter, *Choice.Clip, Time, Share(Length), bBegins, Ticks);
	}
	Choice.Serial += bSnatches || bBreaksOff ? 1 : 0;     // a blend into what he snatches up, not a jump
	return Choice;
}

UHataFighterVisual::FChoice UHataFighterVisual::Choose(const hata::Fighter& Fighter, const FString& MechanicState, float Alpha, float Ticks)
{
	using hata::Phase;
	const float Time = Fighter.phaseTick + (Fighter.hitstop > 0 ? 0.0f : Alpha);
	const auto Stretch = [Time](const FHataAnimClip* Clip, hata::Tick Length) { return Clip && Length > 0 ? Clip->Frames * FMath::Clamp(Time / Length, 0.0f, 1.0f) : 0.0f; };
	FChoice Choice;
	// He is told to rest while the last blow of the fight still swings out: only what begins after that ends the talk.
	if ((Resting != ERest::Drawn || bRests || bKneels || bGiven) && (Fighter.phase == Phase::Idle ? bHit : LastPhase == Phase::Idle || Resting != ERest::Drawn))
	{
		Turn(ERest::Drawn);
		bRests = bKneels = bGiven = false;
	}
	const hata::Fighter* Leads = InStepWith(Fighter, MechanicState);
	bInStep = Leads != nullptr;
	if (Leads)
	{
		return ChooseMove(*Leads, Leads->phaseTick + (Leads->hitstop > 0 ? 0.0f : Alpha), Ticks);
	}
	if ((Fighter.phase == Phase::Idle || Fighter.phase == Phase::Guard) && !bWalking && Shown.Clip && Shown.Clip->Active > 0 && Shown.Clip->LoopTo > Shown.Clip->LoopFrom && Grips(Fighter))
	{
		Choice = Shown;                               // the blow is over, and she still has him
		Choice.Frame = HataAnim::FrameAt(*Shown.Clip, Shown.Frame + Ticks);
		return Choice;
	}
	const bool bSign = SaysNext(MechanicState) && Named && Named->Active == 0 && (Fighter.phase != Phase::Recovery || !Grips(Fighter));
	if (GoesHome(Fighter, bSign, Ticks))
	{
		Choice.Clip = Homeward;
		Choice.Frame = HomeAt;
		Choice.Serial = Reaction ? PhaseSerial : HomeSerial;
		if (Reaction)
		{
			Choice.Above = Reaction;
			Choice.AboveFrame = FMath::Min<float>(Reaction->Startup + ReactionAt, Reaction->Frames);
			Choice.Blend = 2.5f;
			Choice.HeadStart = 1.25f;
		}
		else if (bSign && !bReaches)
		{
			Choice.Above = Named;
			Choice.AboveFrame = HataAnim::FrameAt(*Named, SignAge(Ticks));
			Choice.Blend = 7.0f;
		}
		return Choice;
	}
	switch (Fighter.phase)
	{
	case Phase::Startup:
	case Phase::Active:
	case Phase::Recovery:
		if ((MechanicState == HasSomebody || MechanicState == NoSound) && Named && Fighter.phase != Phase::Startup)
		{
			Choice.Clip = Named;                  // the thrust has met somebody, and from there on he keeps him; or he looks at his drum
			Choice.Frame = HataAnim::FrameAt(*Named, NamedAge);
			return Choice;
		}
		if (Fighter.phase == Phase::Recovery && bSign)
		{
			Choice.Clip = Named;                  // his next blow is announced before the last one is over: that is all there is to count by
			Choice.Frame = HataAnim::FrameAt(*Named, SignAge(Ticks));
			Choice.Blend = 9.0f;
			return Choice;
		}
		if (Orders(Fighter, Choice, Time, Ticks))
		{
			return Choice;
		}
		return ChooseMove(Fighter, Time, Ticks);

	case Phase::Held:                                 // he is gripped and can only tear at it
	{
		const FHataAnimClip* Tears = bPlayer && Style == TEXT("katana") ? HataAnim::Find(TEXT("held")) : nullptr;       // nobody holds him before he has a sword
		Choice.Clip = Tears ? Tears : Own(TEXT("stagger_front"));
		Choice.Frame = !Choice.Clip ? 0.0f : Tears ? HataAnim::FrameAt(*Tears, PhaseAge) : 0.35f * Choice.Clip->Frames;
		Choice.Serial = PhaseSerial;
		return Choice;
	}

	case Phase::Down:                                 // until he gets up again, or does not
	case Phase::Dead:
		if (const FHataAnimClip* Fallen = StateClip(LastWords); Fallen && !Fallen->bLoop && (bFresh || Shown.Clip == Fallen))
		{
			// He was lying there already when he spoke. Whatever still moved stops, or he does what is left for him to do.
			const bool bEnds = Fallen->LoopTo > Fallen->LoopFrom;
			Choice.Clip = Fallen;
			Choice.Frame = bFresh ? Fallen->Frames : bEnds ? FMath::Min<float>(Fallen->LoopTo + PhaseAge * Fallen->Fps / PoseTicksPerSecond, Fallen->Frames) : Shown.Frame;
			Choice.Serial = bEnds ? 2 : Shown.Serial;
			Choice.Blend = 16.0f;
			return Choice;
		}
		if (AsHeIsKept(Fighter, MechanicState, Time, Choice))
		{
			return Choice;
		}
		// Who leaves the fight for good and alive lies down his own way, BossMember::leaveState; everybody else falls.
		Choice.Clip = Fighter.out && Named && !Named->bLoop ? Named : Own(bFromBehind ? TEXT("death_front") : TEXT("death_back"));
		Choice.Frame = Choice.Clip ? (bFresh ? Choice.Clip->Frames : HataAnim::FrameAt(*Choice.Clip, PhaseAge)) : 0.0f;
		Choice.Blend = Shown.Clip && Shown.Clip == RisesFrom() ? 18.0f : 4.0f;       // he was getting up when the last who could call him fell: he sinks back
		Choice.HeadStart = 2.8f;                      // the held frame of a hit already shows what it did
		Choice.Serial = 1;
		return Choice;

	case Phase::Broken:
		if (MechanicState == LastWords)
		{
			Choice.Clip = Named ? Named : Own(LastWords);        // he has sunk down and talks
			Choice.Frame = Choice.Clip ? HataAnim::FrameAt(*Choice.Clip, WordsAge(*Choice.Clip, Ticks)) : 0.0f;
			Choice.Blend = 14.0f;
			Choice.Serial = Choice.Clip && Choice.Clip->WaitTo > Choice.Clip->WaitFrom && !bHangs ? 3 : 1;
			return Choice;
		}
		// What else his brain says goes on without him: the gunners count, whether he still stands or not.
		Choice.Clip = Named && MechanicState == Misfire ? Named : Own(TEXT("broken"));
		Choice.Frame = Stretch(Choice.Clip, Fighter.brokenTicks > 0 ? Fighter.brokenTicks : Fighter.def.brokenTicks);       // 0: a picture that only sets the phase
		Choice.Blend = 4.0f;
		Choice.HeadStart = 2.8f;
		Choice.Serial = PhaseSerial;
		return Choice;

	case Phase::Stagger:
		if (AsHeIsKept(Fighter, MechanicState, Time, Choice))
		{
			return Choice;
		}
		Choice.Clip = Own(bFromBehind ? TEXT("stagger_back") : TEXT("stagger_front"));
		Choice.Frame = Stretch(Choice.Clip, Fighter.staggerTicks);
		Choice.Blend = 4.0f;
		Choice.HeadStart = 2.8f;
		Choice.Serial = PhaseSerial;
		return Choice;

	case Phase::Dodge:
	{
		Choice.Clip = Shown.Clip;
		if (PhaseAge <= 0.0f)
		{
			// The quarter he leaps into. Heading() turns the body by what is left, so that the feet follow the capsule.
			static const TCHAR* const Names[4] = {TEXT("dodge_forward"), TEXT("dodge_right"), TEXT("dodge_back"), TEXT("dodge_left")};
			const double Relative = FMath::FindDeltaAngleDegrees(Yaw, HataUnits::ToRotation(Fighter.action.aim).Yaw);
			const int32 Quarter = FMath::RoundToInt32(Relative / 90.0);
			DodgeTwist = Yaw + Relative - Quarter * 90.0;
			Choice.Clip = Own(Names[Quarter & 3]);
		}
		Choice.Frame = Stretch(Choice.Clip, Fighter.def.dodgeTicks);
		Choice.Blend = 2.5f;
		Choice.Serial = PhaseSerial;
		return Choice;
	}

	case Phase::Guard:
	case Phase::Brace:
		if (Named && MechanicState == ThrowsPot && !bWalking && !Reaction)
		{
			Choice.Clip = Named;
			Choice.Frame = HataAnim::FrameAt(*Named, SignAge(Ticks));
			Choice.Blend = 5.0f;
			return Choice;
		}
		if (Reaction)
		{
			Choice.Clip = Reaction;
			Choice.Frame = FMath::Min<float>(Reaction->Startup + ReactionAt, Reaction->Frames);
			Choice.Blend = 2.5f;
			Choice.HeadStart = 1.25f;
			Choice.Serial = PhaseSerial;
			return Choice;
		}
		if (OfHisOwn(Choice))
		{
			return Choice;
		}
		if (const FHataAnimClip* Sign = Fighter.phase == Phase::Guard && !Row.States.Contains(MechanicState) ? Says(MechanicState) : nullptr)
		{
			(bWalking ? Choice.Above : Choice.Clip) = Sign;       // whoever fights from behind his blades gives his signs from there
			(bWalking ? Choice.AboveFrame : Choice.Frame) = HataAnim::FrameAt(*Sign, SignAge(Ticks));
			Choice.Serial = bWalking ? 2 : 0;
			Choice.Blend = 7.0f;
			return Choice;
		}
		if (bWalking && Fighter.phase == Phase::Guard)
		{
			Choice.Serial = 2;
			Choice.Blend = Shown.Clip && Shown.Clip->Home >= 0 ? 12.0f : 6.0f;       // the rules have carried him off before he was home
			return Choice;
		}
		Choice.Clip = Fighter.phase == Phase::Brace ? Own(TEXT("brace")) : nullptr;
		Choice.Clip = Choice.Clip ? Choice.Clip : Own(TEXT("guard"));
		Choice.Blend = Fighter.phaseTick < 8 ? 4.0f : 7.0f;
		break;

	default:
		if (Named && MechanicState.StartsWith(SceneClip))
		{
			// What a scene has him do comes before everything that he would do of his own accord. Steps go with the ground.
			const bool bSteps = Named->Speed > 0.0f;
			StridePhase = bSteps ? FMath::Frac(StridePhase + static_cast<float>(Velocity.Size2D()) * Ticks * Named->Fps / (PoseTicksPerSecond * Named->Speed * Named->Frames)) : StridePhase;
			Choice.Clip = Named;
			Choice.Frame = bSteps ? StridePhase * Named->Frames : HataAnim::FrameAt(*Named, NamedAge);
			Choice.Blend = 14.0f;
			return Choice;
		}
		if (bCivilian)
		{
			// Somebody is led to the ferry: the only ones of them who walk, and they do it on the way there as well as on the plank.
			const FHataAnimClip* Aboard = bWalking && (!Named || MechanicState == GoesAboard) && Row.States.Contains(GoesAboard) ? StateClip(GoesAboard) : nullptr;
			if (Aboard && Aboard->Speed > 0.0f)
			{
				StridePhase = FMath::Frac(StridePhase + static_cast<float>(Velocity.Size2D()) * Ticks * Aboard->Fps / (PoseTicksPerSecond * Aboard->Speed * Aboard->Frames));
				Choice.Clip = Aboard;
				Choice.Frame = StridePhase * Aboard->Frames;
				Choice.Blend = 9.0f;
				return Choice;
			}
			if (Named)
			{
				Choice.Clip = Named;
				Choice.Frame = HataAnim::FrameAt(*Named, NamedAge);
				Choice.Blend = 14.0f;
				return Choice;
			}
			const FString Talk = Row.Pose == TEXT("squat") ? TEXT("squat_still") : Row.Pose + TEXT("_talk");
			for (const FString& Rests : {MechanicState == TEXT("talk") ? Talk : Row.Pose, Row.Pose})
			{
				Choice.Clip = Choice.Clip ? Choice.Clip : Own(*Rests);
				Choice.Clip = Choice.Clip ? Choice.Clip : HataAnim::Find(Rests);
			}
			Choice.Blend = 24.0f;
			break;
		}
		if (AtTalk(Choice, Ticks) || ChangesSides(Choice, MechanicState) || OfHisOwn(Choice) || Orders(Fighter, Choice, Time, Ticks))
		{
			return Choice;
		}
		if (const FHataAnimClip* Paper = WroteAge >= 0.0f ? HataAnim::Find(OnPaper) : nullptr)
		{
			// The last part of the clip, in which he gets up again, begins where the round ends.
			WroteAge += Ticks;
			Choice.Clip = Paper;
			Choice.Frame = bWrites ? HataAnim::FrameAt(*Paper, WroteAge) : FMath::Min<float>(Paper->LoopTo + WroteAge * Paper->Fps / PoseTicksPerSecond, Paper->Frames);
			Choice.Serial = bWrites ? 0 : 3;
			Choice.Blend = 14.0f;
			WroteAge = bWalking || (!bWrites && Choice.Frame >= Paper->Frames) ? -1.0f : WroteAge;
			if (WroteAge >= 0.0f)
			{
				return Choice;
			}
			Choice = FChoice();
		}
		const FHataAnimClip* Startles = bPlayer && Style == TEXT("katana") ? HataAnim::Find(BannerDown) : nullptr;
		Startles = Startles && DropAge < Startles->Frames ? Startles : nullptr;
		if (const FHataAnimClip* Loose = Says(MechanicState) ? Says(MechanicState) : bPlayer && FreeAge < 30.0f && Style == TEXT("katana") ? HataAnim::Find(TEXT("held_break")) : Startles)
		{
			const float Frame = HataAnim::FrameAt(*Loose, Loose == Named ? SignAge(Ticks) : Loose == Startles ? DropAge : FreeAge);
			(bWalking ? Choice.Above : Choice.Clip) = Loose;
			(bWalking ? Choice.AboveFrame : Choice.Frame) = Frame;
			Choice.Serial = bWalking ? 1 : 0;
			Choice.Blend = 7.0f;
			return Choice;
		}
		if (MechanicState == TEXT("aim") && Style == TEXT("bow"))
		{
			Choice.Clip = Own(TEXT("draw"));
			Choice.Frame = Choice.Clip ? FMath::Min<float>(StateAge, Choice.Clip->Frames) : 0.0f;
			Choice.Blend = 5.0f;
			return Choice;
		}
		if (bWalking)
		{
			Choice.Serial = 1;
			Choice.Blend = 7.0f;
			return Choice;
		}
		// The player lets his weapons sink when nobody is near, and for a talk at once; soldiers stay ready.
		if (bPlayer && CalmAge > 90.0f && CalmAge - Ticks <= 90.0f && Opponent())
		{
			CalmAge = 0.0f;
		}
		Choice.Clip = Own(bPlayer && (CalmAge > 90.0f || bRests || bKneels) ? TEXT("idle") : TEXT("ready"));
		Choice.Blend = Shown.Clip && Shown.Clip->bLoop ? 20.0f : 8.0f + 1.6f * HaltSpeed;       // out of a run it takes a moment to stand
		break;
	}
	Choice.Frame = Choice.Clip ? LoopFrame(*Choice.Clip, Clock) : 0.0f;
	return Choice;
}

void UHataFighterVisual::Writes(bool bOn)
{
	if (bOn != bWrites && (bOn || WroteAge >= 0.0f))
	{
		WroteAge = 0.0f;
	}
	bWrites = bOn;
	WroteAge = bPlayer && Style == TEXT("katana") ? WroteAge : -1.0f;        // it is a sword that he lays beside him
}

bool UHataFighterVisual::LastPhaseOfBoss()
{
	const hata::BossDef* Boss = FightWorld() && Arena.IsValid() ? Arena->Boss() : nullptr;
	const hata::BrainMemory* Memory = Boss ? Arena->BossMemory() : nullptr;
	return Memory && Boss->phases.size() > 1 && Memory->bossPhase + 1 == static_cast<int32>(Boss->phases.size());
}

// Whose blow is next can be seen on the edge of his sleeves: half as bright as they can get, and in the last phase of a boss as bright, for there the
// sign comes long before the blade. It goes out as the blade falls.
void UHataFighterVisual::Light(const hata::Fighter& Fighter, const FString& MechanicState, float Ticks)
{
	using hata::Phase;
	const bool bLit = Fighter.phase == Phase::Recovery ? SaysNext(MechanicState) : LightsUp(MechanicState) && (Fighter.phase == Phase::Idle || Fighter.phase == Phase::Guard || Fighter.phase == Phase::Startup || Fighter.phase == Phase::Active);
	if (!bLit && Lead <= 0.0f)
	{
		return;
	}
	const float Want = !bLit ? 0.0f : LastPhaseOfBoss() ? 1.0f : 0.5f;
	Lead = FMath::FInterpConstantTo(Lead, Want, Ticks, Want > Lead ? 0.15f : 0.07f);
	Body->SetCustomPrimitiveDataFloat(LeadAt, Lead);
}

// Centimetres by which he is seen ahead of the place that the rules give him. One move carries further than its picture: the clip leaps so far for
// somebody who stands that far away, and stays where it is for somebody who is near.
float UHataFighterVisual::Leap(const hata::Fighter& Fighter, const FChoice& Choice, float Ticks)
{
	const FHataAnimClip* Clip = Choice.Clip;
	if (!Clip || Clip->Advance <= 0.0f || !Strikes(Fighter.phase) || Fighter.moveIndex < 0)
	{
		Leapt *= FMath::Exp(-Ticks / 5.0f);
		return Leapt = Leapt < 0.2f ? 0.0f : Leapt;
	}
	if (Choice.Frame <= Clip->AdvanceAt[0])
	{
		const AActor* Foe = Opponent();
		const double Reaches = Fighter.def.moves[Fighter.moveIndex].range - Clip->Advance - 0.1;
		LeapWant = Foe ? static_cast<float>(FMath::Clamp(FVector::Dist2D(Foe->GetActorLocation(), GetComponentLocation()) / HataUnits::CmPerMetre - Reaches, 0.0, static_cast<double>(Clip->Advance)) * HataUnits::CmPerMetre) : 0.0f;
	}
	const float There = FMath::SmoothStep<float>(Clip->AdvanceAt[0], Clip->AdvanceAt[1], Choice.Frame), Back = FMath::SmoothStep<float>(Clip->AdvanceAt[2], Clip->AdvanceAt[3], Choice.Frame);
	return Leapt = LeapWant * (There - Back);
}

double UHataFighterVisual::Heading(const hata::Fighter& Fighter, float Ticks)
{
	using hata::Phase;
	const double Core = GetComponentRotation().Yaw;
	double Want = Core;
	if (bFresh)
	{
		Yaw = Core;
	}
	const bool bFree = Fighter.phase == Phase::Idle || Fighter.phase == Phase::Guard;
	const bool bHasHim = LastState == TEXT("grappler_hold") && (bFree || Fighter.phase == Phase::Active || Fighter.phase == Phase::Recovery);    // he brings him before him
	if (!bPlayer && !bCivilian && (bHasHim || (Fighter.phase == Phase::Idle && (!Named || bWalking || LastState == TurnsRound))))      // one who takes aim points where the rules say
	{
		// The core turns a walking enemy to where he walks. On screen he keeps his eyes and his weapon on the player.
		if (const AActor* Foe = Opponent(); Foe && FVector::Dist2D(Foe->GetActorLocation(), GetComponentLocation()) < 2500.0)
		{
			Want = (Foe->GetActorLocation() - GetComponentLocation()).Rotation().Yaw;
		}
	}
	else if (Fighter.phase == Phase::Dodge)
	{
		Want = DodgeTwist;
	}
	else if (const FVector Pole = PoleAt.GetLocation() - GetComponentLocation(); Fighter.action.kind == hata::CommandKind::Plant && bPoleStands && Fighter.phase == Phase::Startup && Pole.Size2D() > 20.0)
	{
		Want = Pole.Rotation().Yaw;                 // he may take it from an arm's length on any side, and the rules turn him to nobody
	}
	else if (const FHataAnimClip* Words = Fighter.phase == Phase::Broken && LastState == LastWords ? Shown.Clip : nullptr; Words && Words->WaitTo > Words->WaitFrom)
	{
		// The blow that does not come down is meant for somebody. She turns to him wherever the last one has left him, and where she kneels she stays.
		const AActor* Foe = bHangs ? Opponent() : nullptr;
		Want = Foe ? (Foe->GetActorLocation() - GetComponentLocation()).Rotation().Yaw : Yaw;
		Yaw = FRotator::NormalizeAxis(Yaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, Want), -12.0 * Ticks, 12.0 * Ticks));
		return Yaw;
	}
	else if (Fighter.phase == Phase::Dead || Fighter.phase == Phase::Down)
	{
		return Yaw;
	}
	else if (Strikes(Fighter.phase) && Shown.Clip && Shown.Clip->Passes[2] >= 0.0f)
	{
		Want -= Sought.Turn * Sought.Turned;
	}
	Want += Fast.Aims;                              // to where his spear sticks
	const double Gap = FMath::FindDeltaAngleDegrees(Yaw, Want);
	const double Rate = bHasHim ? 2.5 : bFree ? (bPlayer ? 16.0 : 8.0) : Fighter.phase == Phase::Active ? 90.0 : FMath::Max(14.0, FMath::Abs(Gap) * 0.4);
	Yaw = FRotator::NormalizeAxis(Yaw + FMath::Clamp(Gap, -Rate * Ticks, Rate * Ticks));
	return Yaw;
}

void UHataFighterVisual::Walk(FHataAnimRequest& Request, bool bGuard, float Ticks)
{
	static const TCHAR* const Ways[8] = {TEXT("f"), TEXT("fl"), TEXT("l"), TEXT("bl"), TEXT("b"), TEXT("br"), TEXT("r"), TEXT("fr")};
	const float Speed = Velocity.Size2D();
	const FVector Facing = FRotator(0.0, Yaw, 0.0).Vector();
	const double Angle = FMath::RadiansToDegrees(FMath::Atan2(Velocity | FVector(Facing.Y, -Facing.X, 0.0), Velocity | Facing));
	const double Step = FMath::Fmod(Angle + 360.0, 360.0) / 45.0;
	const int32 First = FMath::FloorToInt32(Step) % 8;
	const float Between = static_cast<float>(FMath::Frac(Step));
	const bool bStalk = bGuard && Own(TEXT("stalk_f"));
	const float Run = bStalk ? 0.0f : FMath::SmoothStep(1.9f, 3.9f, Pace);      // turning about he goes through no speed, but he does not stop running
	if (!Request.bSwitch && FMath::Abs(FMath::FindDeltaAngleDegrees(StrideWay, Angle)) > 40.0)
	{
		Request.bSwitch = true;                       // other clips from one frame to the next
		Request.BlendTicks = 9.0f;
		Request.HeadStart = 0.0f;
	}
	StrideWay = Angle;

	float Stride = 0.0f;
	for (int32 K = 0; K < 4; ++K)
	{
		const bool bRun = K >= 2;
		const float Weight = (K % 2 ? Between : 1.0f - Between) * (bRun ? Run : 1.0f - Run);
		const FHataAnimClip* Clip = Weight > 0.02f ? Own(*FString::Printf(TEXT("%s_%s"), bRun ? TEXT("run") : bStalk ? TEXT("stalk") : TEXT("walk"), Ways[(First + K % 2) % 8])) : nullptr;
		if (Clip)
		{
			Request.Samples.Add({Clip, Load(Clip), 0.0f, Weight});
			Stride += Weight * Clip->Speed * Clip->Frames / Clip->Fps;
		}
	}
	// One stride of ground takes one turn of the cycle, so the feet keep pace at any speed.
	if (Stride > 0.05f)
	{
		StridePhase = FMath::Frac(StridePhase + Speed / Stride * Ticks / PoseTicksPerSecond);
	}
	for (FHataAnimSample& Sample : Request.Samples)
	{
		Sample.Frame = StridePhase * Sample.Clip->Frames;
	}
}

void UHataFighterVisual::SetOff()
{
	// With the foot that is behind; the one ahead already stands where a stride would have put it.
	StridePhase = ((Solver->Ankle(0) - Solver->Ankle(1)) | Velocity) >= 0.0 ? 0.18f : 0.68f;
}

void UHataFighterVisual::FindGround(FHataAnimRequest& Request) const
{
	const UWorld* World = GetWorld();
	const double Floor = GetComponentLocation().Z;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HataFeet), false, GetOwner());
	for (int32 Side = 0; Side < 2 && World; ++Side)
	{
		const FVector Foot = Solver->Ankle(Side);
		FHitResult Hit;
		Request.bGround[Side] = !bFresh && World->LineTraceSingleByObjectType(Hit, FVector(Foot.X, Foot.Y, Floor + 45.0), FVector(Foot.X, Foot.Y, Floor - 45.0),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params) && !Hit.bStartPenetrating;
		if (Request.bGround[Side])
		{
			Request.Ground[Side] = Hit.ImpactPoint.Z;
			Request.GroundNormal[Side] = Hit.ImpactNormal;
		}
	}
}

// --- One frame --------------------------------------------------------------------------------------------------------------

void UHataFighterVisual::Present(const hata::Fighter& Fighter, const FString& ToldState, float Alpha)
{
	using hata::Phase;
	if (!Body || !Solver || !GetWorld())
	{
		return;
	}
	const FString MechanicState = SeenState(Fighter, ToldState);
	const float Delta = GetWorld()->GetDeltaSeconds();
	const float Passed = FMath::Min(Delta * PoseTicksPerSecond, 8.0f), Ticks = Fighter.hitstop > 0 ? 0.0f : Passed;
	NamedBehind += Passed - Ticks;
	if (bFresh)
	{
		LoadClips(Fighter);
	}

	// The speed the eye sees, whatever moved the capsule. Jumps to another place do not count. The core stops a runner from one
	// tick to the next; somebody in the way can hold him up for a tick as well, so only the second one without a step is a halt.
	const FVector Place = GetComponentLocation();
	const FVector Moved = (Place - LastPlace) / HataUnits::CmPerMetre;
	double Fastest = 22.0, Longest = 1.5;         // metres a second, and in one picture; nobody charges faster, so a longer step has put him somewhere else
	if (Fighter.phase == Phase::Active && Fighter.moveIndex >= 0 && Fighter.moveIndex < static_cast<int32>(Fighter.def.moves.size()))
	{
		// But for those who cross half a court while the blade is out: there the body is where it is seen, and its pose goes on.
		const hata::MoveDef& Move = Fighter.def.moves[Fighter.moveIndex];
		if (const double Darts = FMath::Abs(Move.lunge) * PoseTicksPerSecond / FMath::Max(Move.active, 1); Darts > Fastest)
		{
			Longest = FMath::Max(Longest, Darts * 1.1 * FMath::Max(Ticks, 1.0f) / PoseTicksPerSecond);
			Fastest = Darts * 1.1;
		}
	}
	if (bFresh || Moved.Size2D() > Longest || Moved.Size2D() * PoseTicksPerSecond > Fastest * FMath::Max(Ticks, 1.0f))
	{
		Solver->Reset();
		Velocity = FVector::ZeroVector;
		Pace = Stalled = HaltSpeed = 0.0f;
		Sway = SwaySpeed = FVector::ZeroVector;
	}
	else if (Ticks > 0.05f)
	{
		const FVector Now = FVector(Moved.X, Moved.Y, 0.0) * PoseTicksPerSecond / Ticks;
		const bool bStep = Now.Size2D() >= 0.35;
		if (!bStep && Stalled <= 0.0f && bWalking)
		{
			// He stops his feet, not his weight: the hips go on for a hand's breadth and come back over them.
			SwaySpeed += Velocity * (HataUnits::CmPerMetre / PoseTicksPerSecond * 0.65);
		}
		Stalled = bStep ? 0.0f : Stalled + Ticks;
		if (bStep)
		{
			Velocity = FMath::Lerp(Now, Velocity, static_cast<double>(FMath::Exp(-Ticks / 2.5f)));
			Pace = FMath::Lerp(static_cast<float>(Now.Size2D()), Pace, FMath::Exp(-Ticks / 5.0f));
		}
		else if (Stalled > 1.5f && !Velocity.IsNearlyZero())
		{
			HaltSpeed = bWalking ? static_cast<float>(Velocity.Size2D()) : 0.0f;
			Velocity = FVector::ZeroVector;
			Pace = 0.0f;
		}
		constexpr double Stiff = 0.22;                // critically damped, and exact for any frame rate
		const FVector Pull = SwaySpeed + Sway * Stiff;
		const double Left = FMath::Exp(-Stiff * Ticks);
		Sway = (Sway + Pull * Ticks) * Left;
		SwaySpeed = (SwaySpeed - Pull * (Stiff * Ticks)) * Left;
	}
	LastPlace = Place;
	const bool bAfoot = Fighter.phase == Phase::Idle || Fighter.phase == Phase::Guard || Commands(Fighter);
	const bool bMoves = bAfoot && Velocity.Size2D() > (bWalking ? 0.25 : 0.45);
	if (bMoves && !bWalking && !bFresh)
	{
		SetOff();
	}
	bWalking = bMoves;

	Become(Fighter, MechanicState);
	ReadEvents(Fighter, MechanicState, Ticks);
	DropMask(Delta * PoseTicksPerSecond);
	HoldWhisk(Fighter, Ticks);
	Carry(Fighter, Ticks);
	CarryField(Fighter, MechanicState, Ticks);
	Dress(Fighter, MechanicState, Ticks);
	const FChoice Choice = Choose(Fighter, MechanicState, Alpha, Ticks);
	PutBack(Choice.Clip);
	Body->SetWorldRotation(FRotator(0.0, Heading(Fighter, Ticks) + MeshYaw, 0.0));
	const float Was = Leapt - Backs;
	if (Leap(Fighter, Choice, Ticks) - StandsBack(Fighter, Choice, Ticks) != 0.0f || Was != 0.0f)
	{
		Body->SetWorldLocation(Place + FRotator(0.0, Yaw, 0.0).Vector() * (Leapt - Backs));
	}
	Light(Fighter, MechanicState, Ticks);

	FHataAnimRequest& Request = Solver->Request;
	Request = FHataAnimRequest();
	Request.MeshToWorld = Body->GetComponentTransform();
	Request.Ticks = Ticks;
	Request.bSwitch = !bFresh && (Choice.Clip != Shown.Clip || Choice.Above != Shown.Above || Choice.Serial != Shown.Serial);
	Request.BlendTicks = Choice.Blend;
	Request.HeadStart = Choice.HeadStart;
	Request.bFeet = Fighter.phase != Phase::Dead && !bCivilian;
	Request.Sway = Sway;
	if (Choice.Clip)
	{
		Request.Samples.Add({Choice.Clip, Load(Choice.Clip), Choice.Frame, 1.0f});
	}
	else
	{
		Walk(Request, Choice.Serial == 2 && !Choice.bOrder, Ticks);
	}
	Request.Above = {Choice.Above, Load(Choice.Above), Choice.AboveFrame, 1.0f};
	Request.bAtBelt = Resting == ERest::Sheathes || Resting == ERest::Draws;
	if (Request.bFeet)
	{
		FindGround(Request);
	}

	// Eyes on the opponent, and a jerk of the chest for every wound that does not stagger.
	double WantYaw = 0.0, WantPitch = 0.0;
	const bool bWatches = !bPlayer && (bAfoot || Fighter.phase == Phase::Startup);
	if (const AActor* Foe = bWatches ? Opponent() : nullptr)
	{
		const FVector Gap = Foe->GetActorLocation() - (Place + FVector(0.0, 0.0, 90.0));
		if (Gap.Size2D() < (bCivilian ? 420.0 : 2500.0) && Gap.Size2D() > 30.0)
		{
			WantYaw = -FMath::FindDeltaAngleDegrees(Yaw, Gap.Rotation().Yaw);
			WantYaw = FMath::Abs(WantYaw) > 110.0 ? 0.0 : FMath::Clamp(WantYaw, -58.0, 58.0);
			WantPitch = FMath::Clamp(-Gap.Rotation().Pitch, -20.0, 25.0);
		}
	}
	const double Ease = 1.0 - FMath::Exp(-Ticks / (bCivilian ? 14.0 : 6.0));
	LookYaw += (WantYaw - LookYaw) * Ease;
	LookPitch += (WantPitch - LookPitch) * Ease;
	Request.Look = FRotator(LookPitch, LookYaw, 0.0);
	Request.Flinch = FlinchAge < 24.0f ? FlinchFrom * (FMath::Exp(-FlinchAge / 5.0f) * FMath::Cos(FlinchAge * 0.30f)) : FVector2D::ZeroVector;

	Breathe(Solver->Request, MechanicState, Ticks);
	Body->TickAnimation(Delta, false);
	Body->RefreshBoneTransforms();
	Face(Delta, bSpeaks);
	ShowBow(Fighter, Choice);
	const bool bTrunk = !Choice.Clip || Choice.bOrder;
	HandBack();
	Kit->Show(bTrunk ? Choice.Above : Choice.Clip, bTrunk ? Choice.AboveFrame : Choice.Frame, Ticks);
	GiveWay(Fighter, Choice, MechanicState == TEXT("grappler_hold"), Ticks);
	Caught(Fighter, Choice, Ticks);
	LetFall(Kit->Dropped());
	Fall(Ticks);

	Shown = Choice;
	LastPhase = Fighter.phase;
	LastPhaseTick = Fighter.phaseTick;
	LastStartup = Fighter.action.startup;
	LastHitstop = Fighter.hitstop;
	LastHealth = Fighter.health;
	LastState = MechanicState;
	bFresh = false;
}

// Lids and lips. There are no bones for them: the materials move the points of the face as far as the numbers say that are set here
// (FACE in Tools/Editor/people_assets.py). That costs a little, so it is asked for only while somebody close by blinks or speaks.
void UHataFighterVisual::Face(float DeltaSeconds, bool bSpeaking)
{
	constexpr float Shut = 0.07f, Stay = 0.03f, Open = 0.15f;                 // seconds of a blink
	constexpr double Near = 550.0;
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	const FVector Eyes = Body->GetSocketLocation(TEXT("head"));
	const bool bNear = Viewer && Viewer->PlayerCameraManager && FVector::DistSquared(Viewer->PlayerCameraManager->GetCameraLocation(), Eyes) < FMath::Square(Near);

	BlinkAge += DeltaSeconds;
	BlinkIn -= DeltaSeconds;
	if (BlinkIn <= 0.0f)
	{
		BlinkAge = 0.0f;
		BlinkIn = FMath::FRand() < 0.12f ? 0.34f : FMath::FRandRange(2.0f, 6.0f) * (bSpeaking ? 0.75f : 1.0f);        // now and then twice
	}
	const float Blink = BlinkAge < Shut ? FMath::SmoothStep(0.0f, Shut, BlinkAge) : 1.0f - FMath::SmoothStep(Shut + Stay, Shut + Stay + Open, BlinkAge);
	Asleep = FMath::FInterpConstantTo(Asleep, LastPhase == hata::Phase::Dead ? 1.0f : 0.0f, DeltaSeconds, 1.4f);      // the eyes of the dead fall shut
	const float Lids = FMath::Max(Blink, FMath::SmoothStep(0.0f, 1.0f, Asleep));

	// Four or five syllables a second, no two as loud, and a breath now and then. The lips close between them.
	Syllable += DeltaSeconds / SyllableTime;
	if (Syllable >= 1.0f)
	{
		Syllable = FMath::Frac(Syllable);
		SyllableTime = FMath::FRandRange(0.15f, 0.27f);
		Loud = FMath::FRand() < 0.14f ? 0.0f : FMath::FRandRange(0.45f, 1.15f);
	}
	const float Wanted = bSpeaking ? Loud * FMath::Square(FMath::Sin(Syllable * UE_PI)) : 0.0f;
	Mouth = FMath::Lerp(Wanted, Mouth, FMath::Exp(-DeltaSeconds / 0.018f));

	const bool bMoves = bNear && (Lids > 0.002f || Mouth > 0.004f);
	if (bMoves)
	{
		const FQuat Turn = Body->GetSocketQuaternion(TEXT("head")) * HeadAtRest.Inverse();
		Body->SetCustomPrimitiveDataVector4(4, FVector4(Lids, Mouth, 0.0, 0.0));
		Body->SetCustomPrimitiveDataVector4(8, FVector4(Turn.X, Turn.Y, Turn.Z, Turn.W));
	}
	if (bMoves != bFaceMoves)
	{
		bFaceMoves = bMoves;
		Body->SetEvaluateWorldPositionOffset(bMoves);
	}
}

void UHataFighterVisual::ShowBow(const hata::Fighter& Fighter, const FChoice& Choice)
{
	if (!Off || !Arrow || !DrawnBow || Style != TEXT("bow"))
	{
		return;
	}
	const bool bNocked = Choice.Clip && ((Choice.Clip == Own(TEXT("draw")) && Choice.Frame > 5.0f) || (Choice.Clip->Startup > 0 && Fighter.phase == hata::Phase::Startup));
	// The string hand closes around the same spot as around any other grip.
	const FVector Nock = Body->GetSocketTransform(TEXT("hand_r")).TransformPosition(FVector(-2.2, -8.4, 1.1));
	const FVector Rest = Off->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, 2.5));
	const bool bDrawn = bNocked && FVector::Dist(Nock, Rest) > 48.0;
	Off->SetVisibility(!bDrawn);
	DrawnBow->SetVisibility(bDrawn);
	Arrow->SetVisibility(bNocked);
	if (bNocked)
	{
		Arrow->SetWorldLocationAndRotation(Nock, FRotationMatrix::MakeFromXZ(Rest - Nock, FVector::UpVector).ToQuat());
	}
}

const UStaticMeshComponent* UHataFighterVisual::Thing(const TCHAR* Mesh) const
{
	return Kit ? Kit->Seen(Mesh) : nullptr;
}

FVector UHataFighterVisual::Trunk() const
{
	return Body ? Body->GetSocketLocation(TEXT("spine_02")) : GetComponentLocation();
}

bool UHataFighterVisual::WeaponLine(FVector& OutGrip, FVector& OutTip) const
{
	if (Shown.Clip && Shown.Clip->bGrabs && Body)
	{
		const FVector Wrist = Body->GetSocketLocation(TEXT("hand_l"));
		OutGrip = Body->GetSocketLocation(TEXT("lowerarm_l"));
		OutTip = Wrist + (Wrist - OutGrip).GetSafeNormal() * 16.0;          // to the middle of the fingers
		return true;
	}
	if (Kit && Kit->Line(OutGrip, OutTip))
	{
		return true;
	}
	static const FHataAnimClip* const Pole = HataAnim::Find(TEXT("player_bamboo_thrust"));
	const bool bLeft = !Main || (Shown.Clip == Pole && Off);
	const UStaticMeshComponent* Piece = bLeft ? Off : Main;
	const FHataAnimHeld* Held = bLeft ? OffHeld : MainHeld;
	if (!Piece || !Held || Style == TEXT("bow"))
	{
		return false;
	}
	const FTransform& At = Piece->GetComponentTransform();
	OutGrip = At.TransformPosition(FVector(Held->Grip, 0.0, 0.0));
	// A sickle cuts with the point of its hook, which hangs below the end of the handle.
	const bool bHook = FCString::Strcmp(Held->Mesh, TEXT("SM_Sickle_A")) == 0;
	OutTip = At.TransformPosition(FVector(Held->Tip, 0.0, bHook ? -21.0 : 0.0));
	return true;
}
