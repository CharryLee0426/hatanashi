#pragma once
// The table of baked clips. The numbers come from SourceArt/scripts/anim_build.py through HataAnimClips.inl.
#include "CoreMinimal.h"

struct FHataSpan
{
	int16 First = -1, Last = -1;
};

struct FHataAnimClip
{
	const TCHAR* Name = nullptr;
	int32 Frames = 0, Fps = 60;
	bool bLoop = false;
	int32 Startup = 0, Active = 0;       // in frames; an attack recovers in the rest
	float Meet = 0.0f;                   // the frame in which the weapon is in its target; the core hits on the first active tick
	float Speed = 0.0f;                  // metres per second at which the feet of a gait stand still on the ground
	FHataSpan Left[8], Right[8];         // frames in which each foot stands
	FHataSpan Holds[8];                  // frames in which the left hand is on the main weapon's shaft
	int32 LoopFrom = -1;                 // held longer than it lasts, it goes round again from this frame; -1: it stops in its last one
	// When the core shortens a wind-up that has begun: he hurries to the first of these frames, if he is not there yet, leaves out what comes
	// between it and the second, goes on from there as fast as it was made, and from the third he hurries again. -1: nobody shortens it.
	int32 CutAfter = -1, CutFrom = -1, CutTo = -1;
	float Palm = 0.0f;                   // > 0: both hands lie on the ground, and this is how high above it the wrists are, in centimetres
	int32 LoopTo = -1;                   // it goes back to LoopFrom from here and not from its end: what comes after is played once, when the state is over
	int32 Sign = -1;                     // the frame of a wind-up in which the blade is up: who has given the sign for this blow already goes on from here
	// Metres by which the game may carry him further ahead than the clip goes, when his enemy stands that far away, and the frames between which
	// he is on his way there (the first two) and on his way back (the others); both feet are off the ground then.
	float Advance = 0.0f;
	int16 AdvanceAt[4] = {-1, -1, -1, -1};
	bool bGrabs = false;                 // what strikes is his open left hand, whatever he holds in the other
	int32 Home = -1;                     // the rules may end this recovery early: the frame in which the first foot leaves the lunge, see UHataFighterVisual::GoesHome
	int32 WaitFrom = -1, WaitTo = -1;    // of last words: it goes round here until his first line has been heard, see UHataFighterVisual::WordsAge
	// Of a sweep that carries him: the frames in which the blade goes by a man at his right, half right, ahead, half left and at his left; -1: the clip is
	// shown as it is. Both feet are off the ground from nine tenths of the wind-up to the end of the active frames. See UHataFighterVisual::Seek.
	float Passes[5] = {-1.0f, -1.0f, -1.0f, -1.0f, -1.0f};

	static bool Within(const FHataSpan (&Spans)[8], float Frame)
	{
		for (const FHataSpan& Span : Spans)
		{
			if (Span.First >= 0 && Frame >= Span.First && Frame <= Span.Last)
			{
				return true;
			}
		}
		return false;
	}
};

struct FHataAnimHeld
{
	const TCHAR* Style;                  // a fighting style; "<style>.worn" for what hangs on its body; "wear" for loose armour; or a clip, see First
	bool bLeft;
	const TCHAR* Mesh;
	const TCHAR* Bone;                   // "root": it lies on the ground, in the space of the whole body
	float Tip, Grip;                     // along the mesh's X axis, centimetres; in a clip that strikes, Tip is the end that hits
	FTransform At;                       // of the mesh in the bone
	// A clip that takes something up, hands it over or lets it go has rows of its own. While it plays they replace all those of its stance.
	int16 First = -1, Last = -1;         // the frames in which it is seen; -1: the row belongs to a stance
	float Hop = 0.0f;                    // how high it flies from the hand and back between First and Last, in centimetres
	float Run = 0.0f;                    // how far it has slid through the hand along its own X by Last
	float Under = 0.0f;                  // how far beside that axis, along its own -Z, it strikes: the face of a bundle that is held by its handle
	int8 Which = 0;                      // 1: the second of two with the same mesh, the sword of the left hand for one who has two
	// A pole that comes out of a rolled one, or goes back into it: its share of the whole length in the first frame, and in how many it is whole; with a
	// number below zero it is whole until so many frames before Last, and has shrunk to that share by then. It stays where its foot is, GrowsFrom cm along its Z.
	float Grows = 0.0f;
	int16 GrowsFor = 0;
	float GrowsFrom = 0.0f;
	bool bGrowsAhead = false;            // it lies along its X, as a bundle of bamboo does, and grows that way
};

namespace HataAnim
{
	TConstArrayView<FHataAnimClip> Clips();
	TConstArrayView<FHataAnimHeld> Held();
	const FHataAnimClip* Find(const FString& Name);
	// Tries "<Style>_<Suffix>" and then the stance it is derived from, see Content/Data/bodies.
	const FHataAnimClip* Find(const FString& Style, const FString& Suffix);
	FString ArmedLike(const FString& Style);         // the stance whose weapons it carries: its own, or that of its base
	// The rows of a clip that has some of its own, the thing that strikes before the others; empty for all other clips.
	TConstArrayView<const FHataAnimHeld*> HeldIn(const FHataAnimClip& Clip);
	// Where a clip is so many core ticks after it began: round and round, from LoopFrom on again, or still in its last frame.
	float FrameAt(const FHataAnimClip& Clip, float Ticks);
	// The clip of a move id such as "move_gonzo_smash", or nullptr.
	const FHataAnimClip* FindMove(const FString& MoveId);
}
