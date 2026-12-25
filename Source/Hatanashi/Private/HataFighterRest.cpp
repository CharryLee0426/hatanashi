// Nobody talks to people with a drawn sword in his hand. While a talk lasts the player's sword is in the sheath at his belt, or, when he kneels beside
// somebody, on the ground at his right; what he does to get it there and back again is in SourceArt/scripts/anim_moves_talk.py. The rules know nothing
// of this: it is only how he stands there while he has nothing else to do, and the first blow finds the sword in his hand.
#include "HataFighterVisual.h"
#include "HataAnimClips.h"
#include "HataAnimKit.h"
#include "Hata/Combat.h"

namespace
{
	const TCHAR* const TalkSheathes = TEXT("talk_sheathe");
	const TCHAR* const TalkListens = TEXT("talk_listen");
	const TCHAR* const TalkSpeaks = TEXT("talk_speak");
	const TCHAR* const TalkAttends = TEXT("talk_attend");
	const TCHAR* const TalkHolds = TEXT("talk_banner");
	const TCHAR* const TalkHoldsWhisk = TEXT("talk_whisk");
	const TCHAR* const TalkKneels = TEXT("talk_kneel");
	const TCHAR* const TalkWrites = TEXT("talk_write");
	const TCHAR* const TalkDraws = TEXT("talk_draw");
	constexpr float TalkRate = 60.0f;                        // ticks a second
	constexpr float TalkTurned = 19.0f;                      // frame of talk_sheathe up to which the blade is in the open, and he only has to lower it again

	float TalkRound(const FHataAnimClip& Clip)               // the age at which the round begins, in ticks
	{
		return FMath::Max(Clip.LoopFrom, 0) * TalkRate / Clip.Fps;
	}

	float TalkTail(const FHataAnimClip& Clip, float Ticks)   // what comes after the round
	{
		return FMath::Min<float>(Clip.LoopTo + Ticks * Clip.Fps / TalkRate, Clip.Frames);
	}
}

void UHataFighterVisual::LoadTalk()
{
	for (const TCHAR* Name : {TalkSheathes, TalkListens, TalkAttends, TalkSpeaks, TalkHolds, TalkHoldsWhisk, TalkKneels, TalkWrites, TalkDraws})
	{
		Load(bPlayer && Style == TEXT("katana") ? HataAnim::Find(Name) : nullptr);
	}
}

bool UHataFighterVisual::Rests(bool bOn, bool bAtOnce)
{
	const bool bKnows = bPlayer && Style == TEXT("katana") && HataAnim::Find(TalkSheathes);
	bRestAtOnce |= bAtOnce && bKnows;
	bRests = bOn && bPlayer;
	return bKnows;
}

bool UHataFighterVisual::Kneels(bool bOn, bool bAtOnce)
{
	const bool bKnows = bPlayer && Style == TEXT("katana") && HataAnim::Find(TalkKneels);
	const bool bDown = bKneels || (Resting >= ERest::Kneels && Resting <= ERest::Rises);
	bRestAtOnce |= bAtOnce && bKnows && (bOn || bDown);      // it brings him to his feet at once, and says nothing about his sword
	bKneels = bOn && bPlayer;
	return bKnows;
}

bool UHataFighterVisual::Holds(const FString& Mesh)
{
	for (const TCHAR* Name : {TalkHolds, TalkHoldsWhisk})
	{
		const FHataAnimClip* Clip = bPlayer && Style == TEXT("katana") ? HataAnim::Find(Name) : nullptr;
		if (Clip && HataAnim::HeldIn(*Clip).ContainsByPredicate([&Mesh](const FHataAnimHeld* Row) { return Row->Mesh == Mesh; }))
		{
			bGiven = bRestAtOnce = true;
			bWhisk = Name == TalkHoldsWhisk;
			return true;
		}
	}
	return false;
}

bool UHataFighterVisual::LetGo(const FString& Mesh)
{
	const bool bHad = Thing(*Mesh) != nullptr;
	if (bHad && Kit)
	{
		Kit->Gives(Mesh);
	}
	return bHad;
}

void UHataFighterVisual::Turn(ERest To, float Age)
{
	Resting = To;
	RestAge = Age;
	++RestSerial;
}

// What he does instead of standing ready. False: his sword is in his hand, and nothing here has anything to say.
bool UHataFighterVisual::AtTalk(FChoice& Choice, float Ticks)
{
	if (Style != TEXT("katana"))
	{
		return false;                                        // a pole or a spear he only lets sink, see Choose
	}
	const bool bAway = bRests || bKneels || bGiven;
	bool bAtOnce = bRestAtOnce || bFresh;
	bRestAtOnce = false;
	if (Resting == ERest::Drawn && (!bAway || (WroteAge >= 0.0f && !bAtOnce)))          // he still writes beside his drawn sword: first he gets up
	{
		return false;
	}
	const FHataAnimClip *Sheathes = HataAnim::Find(TalkSheathes), *Kneels = HataAnim::Find(TalkKneels), *Writes = HataAnim::Find(TalkWrites), *Draws = HataAnim::Find(TalkDraws);
	const FHataAnimClip* Stands = HataAnim::Find(bGiven ? (bWhisk ? TalkHoldsWhisk : TalkHolds) : bSpeaks ? TalkSpeaks : bAttends && HataAnim::Find(TalkAttends) ? TalkAttends : TalkListens);
	if (!Sheathes || !Kneels || !Writes || !Draws || !Stands)
	{
		return false;
	}
	WroteAge = -1.0f;
	const bool bDown = (bKneels || bWrites) && !bWalking;
	RestAge += Ticks;
	// Whoever says "at once" on every tick has it once: he is already there.
	const bool bThere = !bAway ? Resting == ERest::Drawn : !bDown ? Resting == ERest::Stands : Resting == ERest::Writes || Resting == ERest::Puts || (Resting == ERest::Kneels && RestAge >= TalkRound(*Kneels));
	bAtOnce &= !bThere;
	if (bAtOnce)
	{
		Turn(!bAway ? ERest::Drawn : bDown ? ERest::Kneels : ERest::Stands, bDown ? TalkRound(*Kneels) : 0.0f);
	}
	else if (bWalking && Resting >= ERest::Kneels && Resting <= ERest::Rises)
	{
		Turn(ERest::Stands);                                 // somebody leads him away
	}

	// One thing after the other, each to its end; only what goes round can be left at any time.
	for (ERest Before = ERest::Drawn; Resting != Before && Resting != ERest::Drawn;)
	{
		Before = Resting;
		switch (Resting)
		{
		case ERest::Sheathes:
			Choice.Clip = Sheathes;
			Choice.Frame = HataAnim::FrameAt(*Sheathes, RestAge);
			Choice.Blend = 8.0f;
			if (!bAway && Choice.Frame < TalkTurned)
			{
				Turn(ERest::Drawn);
			}
			else if (Choice.Frame >= Sheathes->Frames)
			{
				Turn(ERest::Stands);
			}
			break;
		case ERest::Stands:
			Choice.Clip = Stands;
			Choice.Frame = FMath::Fmod(Clock * Stands->Fps / TalkRate, static_cast<float>(Stands->Frames));
			Choice.Blend = bGiven ? 0.0f : 18.0f;            // it is in his hand, and does not fly there
			if (!bAway || bDown)
			{
				Turn(bAway ? ERest::Kneels : ERest::Draws);
			}
			break;
		case ERest::Kneels:
			Choice.Clip = Kneels;
			Choice.Frame = HataAnim::FrameAt(*Kneels, RestAge);
			Choice.Blend = 12.0f;
			if (RestAge >= TalkRound(*Kneels) && (bWrites || !bDown))
			{
				Turn(bWrites ? ERest::Writes : ERest::Rises);
			}
			break;
		case ERest::Writes:
			Choice.Clip = Writes;
			Choice.Frame = HataAnim::FrameAt(*Writes, RestAge);
			Choice.Blend = 14.0f;
			if (RestAge >= TalkRound(*Writes) && !bWrites)
			{
				Turn(ERest::Puts);
			}
			break;
		case ERest::Puts:
			Choice.Clip = Writes;
			Choice.Frame = TalkTail(*Writes, RestAge);
			Choice.Blend = 14.0f;
			if (Choice.Frame >= Writes->Frames)
			{
				Turn(ERest::Kneels, TalkRound(*Kneels));
			}
			break;
		case ERest::Rises:
			Choice.Clip = Kneels;
			Choice.Frame = TalkTail(*Kneels, RestAge);
			Choice.Blend = 14.0f;
			if (Choice.Frame >= Kneels->Frames)
			{
				Turn(ERest::Stands);
			}
			break;
		case ERest::Draws:
			Choice.Clip = Draws;
			Choice.Frame = HataAnim::FrameAt(*Draws, RestAge);
			Choice.Blend = 4.0f;
			if (Choice.Frame >= Draws->Frames)
			{
				Turn(ERest::Drawn);
				CalmAge = 0.0f;                              // he has not drawn it to let it hang
			}
			break;
		default:
			break;
		}
	}
	if (Resting == ERest::Drawn)
	{
		if (bAway && !bAtOnce)
		{
			Turn(ERest::Sheathes);
			Choice.Clip = Sheathes;
			Choice.Frame = 0.0f;
			Choice.Blend = 8.0f;
		}
		else
		{
			Choice = FChoice();
			return false;
		}
	}
	Choice.Serial = 10 + RestSerial;
	Choice.Blend = bAtOnce ? 0.0f : Choice.Blend;
	Choice.HeadStart = Choice.Blend > 0.0f ? 0.0f : 1.0f;    // not even one picture of how he stood before the cut
	if (bWalking)                                            // his legs walk, and the rest of him goes on with it
	{
		Choice.Above = Choice.Clip;
		Choice.AboveFrame = Choice.Frame;
		Choice.Clip = nullptr;
		Choice.Serial = 1;
		Choice.Blend = Shown.Above ? Choice.Blend : FMath::Max(Choice.Blend, 7.0f);       // his hand has to be there when the sword leaves the belt
	}
	return true;
}
