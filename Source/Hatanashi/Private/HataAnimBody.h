#pragma once
// Turns "show this clip at this frame" into a pose: blends, keeps planted feet planted, puts the left hand on the shaft.
#include "CoreMinimal.h"
#include "Animation/AnimNodeBase.h"

class UAnimSequence;
struct FHataAnimClip;

struct FHataAnimSample
{
	const FHataAnimClip* Clip = nullptr;
	const UAnimSequence* Sequence = nullptr;
	float Frame = 0.0f, Weight = 1.0f;
};

// Filled in by UHataFighterVisual before every evaluation.
struct FHataAnimRequest
{
	TArray<FHataAnimSample, TInlineAllocator<4>> Samples;
	FHataAnimSample Above;                // what he does from the loins up while Samples move his legs; it keeps the way it faces in its own clip
	bool bAtBelt = false;                 // his hands are busy at his belt: then his chest turns with his hips, and Above does not keep its way
	bool bSwitch = false;                 // a new clip starts: carry the old pose over instead of jumping
	float BlendTicks = 6.0f;
	float HeadStart = 0.0f;               // ticks of the blend that are already over; lets a hit show at once
	float Ticks = 0.0f;                   // core ticks since the last evaluation; 0 while hitstop holds the pose
	FTransform MeshToWorld;
	FRotator Look = FRotator::ZeroRotator;     // extra turn of the head: yaw to his left, pitch down
	FVector2D Flinch = FVector2D::ZeroVector;  // degrees the chest is knocked forward and to his left
	FVector Sway = FVector::ZeroVector;        // in the world: how far the hips are ahead of the feet after a halt
	float Breath = 0.0f;                  // of one who lies there: centimetres by which his ribs are lifted off the ground, whichever side of them is up
	float Twitch = 0.0f;                  // and degrees by which his left hand closes
	bool bFeet = true;                    // false for the dead
	bool bGround[2] = {false, false};     // whether a trace found ground under the left and right foot, and its height in the world
	double Ground[2] = {0.0, 0.0};
	FVector GroundNormal[2] = {FVector::UpVector, FVector::UpVector};
};

class FHataAnimBody
{
public:
	FHataAnimRequest Request;

	void Evaluate(FPoseContext& Output);
	void Reset();
	// Ankle positions in the world after the last evaluation, left then right.
	FVector Ankle(int32 Side) const { return Feet[Side].Shown; }
	bool Planted(int32 Side) const { return Feet[Side].bLocked; }

private:
	struct FOffset                        // what is left of the pose before the switch, dying away
	{
		FVector Axis = FVector::ZeroVector;
		float Value = 0.0f, Speed = 0.0f;
	};
	struct FFoot
	{
		bool bLocked = false, bStepping = false;
		FVector Lock = FVector::ZeroVector, Shown = FVector::ZeroVector, Slack = FVector::ZeroVector;
		double LockYaw = 0.0, SlackYaw = 0.0;
		float StepAt = 0.0f;
		double Rise = 0.0;                // of the ground under the foot against the capsule's floor
	};

	void Bind(const FBoneContainer& Bones);
	void Sample(FPoseContext& Output);
	const FHataAnimSample* Leading() const;      // whose hands count: the clip above, or the heaviest of the samples
	void Inertia();
	void BuildSpace();
	void Rotate(int32 Bone, const FQuat& Turn);
	void PlaceFeet();
	void PlaceHand();
	void PlacePalms();
	void Breathe();
	void Limb(int32 Root, int32 Middle, int32 End, const FVector& Goal);
	static float Decay(const FOffset& Offset, float Time, float Length);

	uint16 Serial = 0;
	int32 Pelvis = INDEX_NONE, Loins = INDEX_NONE, Chest = INDEX_NONE, Spine = INDEX_NONE, Neck = INDEX_NONE, Head = INDEX_NONE;
	int32 Leg[2][4], Arm[2][3];           // thigh, calf, foot, ball; upper arm, forearm, hand
	TArray<int32> Parent;
	TArray<bool> InTrunk;                  // the bones from the loins up
	TArray<FTransform> Rest, Local, Space, Before, Older;
	TArray<FOffset> Offsets;
	FOffset HipOffset;
	float BlendAt = 0.0f, BlendLength = 0.0f, BeforeTicks = 1.0f;
	bool bBefore = false;
	double ClipHip = 87.4;                // height of the hips the clips were made for: "pelvis" under "rest" in SourceArt/anim/clips.json

	bool bHeld = false, bHeldBefore = false;
	FTransform Hand, HandBefore;          // the left hand in the right hand's space while it holds the shaft
	FVector HandOffset = FVector::ZeroVector;
	FQuat HandTurn = FQuat::Identity;
	float HandWeight = 0.0f;

	FFoot Feet[2];
	double Sink = 0.0, BallRest = 2.0;    // height of the ball of a standing foot
};
