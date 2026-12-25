#include "HataAnimClips.h"
#include "HataBodies.h"
#include "HataAnimClips.inl"

TConstArrayView<FHataAnimClip> HataAnim::Clips()
{
	return MakeArrayView(GHataAnimClips);
}

TConstArrayView<FHataAnimHeld> HataAnim::Held()
{
	return MakeArrayView(GHataAnimHeld);
}

const FHataAnimClip* HataAnim::Find(const FString& Name)
{
	static const TMap<FString, const FHataAnimClip*> Index = []
	{
		TMap<FString, const FHataAnimClip*> Result;
		for (const FHataAnimClip& Clip : GHataAnimClips)
		{
			Result.Add(Clip.Name, &Clip);
		}
		return Result;
	}();
	const FHataAnimClip* const* Found = Index.Find(Name);
	return Found ? *Found : nullptr;
}

const FHataAnimClip* HataAnim::Find(const FString& Style, const FString& Suffix)
{
	for (FString Stance = Style; !Stance.IsEmpty(); Stance = HataBodies::BaseOf(Stance))
	{
		if (const FHataAnimClip* Clip = Find(Stance + TEXT("_") + Suffix))
		{
			return Clip;
		}
	}
	return nullptr;
}

FString HataAnim::ArmedLike(const FString& Style)
{
	for (FString Stance = Style; !Stance.IsEmpty(); Stance = HataBodies::BaseOf(Stance))
	{
		if (Held().ContainsByPredicate([&Stance](const FHataAnimHeld& One) { return Stance == One.Style; }))
		{
			return Stance;
		}
	}
	return Style;
}

TConstArrayView<const FHataAnimHeld*> HataAnim::HeldIn(const FHataAnimClip& Clip)
{
	static const TMap<FString, TArray<const FHataAnimHeld*>> Index = []
	{
		TMap<FString, TArray<const FHataAnimHeld*>> Result;
		for (const FHataAnimHeld& Row : GHataAnimHeld)
		{
			if (Row.First >= 0)
			{
				Result.FindOrAdd(Row.Style).Add(&Row);
			}
		}
		return Result;
	}();
	const TArray<const FHataAnimHeld*>* Found = Index.Find(Clip.Name);
	return Found ? TConstArrayView<const FHataAnimHeld*>(*Found) : TConstArrayView<const FHataAnimHeld*>();
}

float HataAnim::FrameAt(const FHataAnimClip& Clip, float Ticks)
{
	const float Frame = FMath::Max(Ticks, 0.0f) * Clip.Fps / 60.0f;
	if (Clip.bLoop)
	{
		return FMath::Fmod(Frame, static_cast<float>(Clip.Frames));
	}
	const int32 Last = Clip.LoopTo > Clip.LoopFrom ? Clip.LoopTo : Clip.Frames;
	if (Clip.LoopFrom >= 0 && Clip.LoopFrom < Last && Frame > Last)
	{
		return Clip.LoopFrom + FMath::Fmod(Frame - Clip.LoopFrom, static_cast<float>(Last - Clip.LoopFrom));
	}
	return FMath::Min(Frame, static_cast<float>(Clip.Frames));
}

const FHataAnimClip* HataAnim::FindMove(const FString& MoveId)
{
	FString Name = MoveId;
	return Name.RemoveFromStart(TEXT("move_")) ? Find(Name) : nullptr;
}
