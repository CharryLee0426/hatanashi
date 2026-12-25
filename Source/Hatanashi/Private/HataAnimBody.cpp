#include "HataAnimBody.h"
#include "HataAnimClips.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AttributesRuntime.h"
#include "BoneContainer.h"
#include "ReferenceSkeleton.h"

namespace
{
	constexpr double LockSlack = 14.0;        // centimetres a planted foot may be away from where the clip wants it
	constexpr double LockTurn = 38.0;         // degrees, the same
	constexpr float StepTicks = 9.0f;
	constexpr double MaxRise = 38.0, MaxSink = 30.0;

	FVector FlatPart(const FVector& V)
	{
		return FVector(V.X, V.Y, 0.0);
	}
}

void FHataAnimBody::Reset()
{
	bBefore = bHeld = bHeldBefore = false;
	BlendLength = 0.0f;
	HandWeight = 0.0f;
	Sink = 0.0;
	Feet[0] = Feet[1] = FFoot();
}

void FHataAnimBody::Bind(const FBoneContainer& Bones)
{
	Serial = Bones.GetSerialNumber();
	const int32 Count = Bones.GetCompactPoseNumBones();
	Parent.SetNum(Count);
	Rest.SetNum(Count);
	Local.SetNum(Count);
	Space.SetNum(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		Parent[I] = Bones.GetParentBoneIndex(FCompactPoseBoneIndex(I)).GetInt();
		Rest[I] = Bones.GetRefPoseTransform(FCompactPoseBoneIndex(I));
	}
	const auto Index = [&Bones](const TCHAR* Name)
	{
		const int32 Pose = Bones.GetPoseBoneIndexForBoneName(Name);
		return Pose == INDEX_NONE ? INDEX_NONE : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Pose)).GetInt();
	};
	Pelvis = Index(TEXT("pelvis"));
	Loins = Index(TEXT("spine_01"));
	Spine = Index(TEXT("spine_02"));
	Chest = Index(TEXT("spine_03"));
	Neck = Index(TEXT("neck_01"));
	Head = Index(TEXT("head"));
	const TCHAR* const LegNames[2][4] = {{TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("ball_l")}, {TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_r")}};
	const TCHAR* const ArmNames[2][3] = {{TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l")}, {TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r")}};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (int32 K = 0; K < 4; ++K)
		{
			Leg[Side][K] = Index(LegNames[Side][K]);
		}
		for (int32 K = 0; K < 3; ++K)
		{
			Arm[Side][K] = Index(ArmNames[Side][K]);
		}
	}
	InTrunk.Init(false, Count);
	for (int32 I = 0; I < Count && Loins != INDEX_NONE; ++I)
	{
		InTrunk[I] = I == Loins || (Parent[I] != INDEX_NONE && InTrunk[Parent[I]]);
	}
	FVector Joint = FVector::ZeroVector;
	for (int32 I = Leg[0][3]; I != INDEX_NONE; I = Parent[I])
	{
		Joint = Rest[I].TransformPosition(Joint);
	}
	BallRest = Joint.Z;
	bBefore = false;       // the bones may have other numbers now
	BlendLength = 0.0f;
}

const FHataAnimSample* FHataAnimBody::Leading() const
{
	if (Request.Above.Clip)
	{
		return &Request.Above;
	}
	const FHataAnimSample* Main = nullptr;
	for (const FHataAnimSample& Clip : Request.Samples)
	{
		Main = Clip.Clip && (!Main || Clip.Weight > Main->Weight) ? &Clip : Main;
	}
	return Main;
}

void FHataAnimBody::Sample(FPoseContext& Output)
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const int32 Count = Local.Num();
	const auto Read = [&Bones](const FHataAnimSample& Clip, FCompactPose& Pose)
	{
		FBlendedCurve Curve;
		UE::Anim::FStackAttributeContainer Attributes;
		Pose.SetBoneContainer(&Bones);
		Pose.ResetToRefPose();
		Curve.InitFrom(Bones);
		FAnimationPoseData Data(Pose, Curve, Attributes);
		const double Time = FMath::Clamp(static_cast<double>(Clip.Frame) / Clip.Clip->Fps, 0.0, static_cast<double>(Clip.Sequence->GetPlayLength()));
		Clip.Sequence->GetAnimationPose(Data, FAnimExtractContext(Time));
	};
	float Total = 0.0f;
	FVector Hips = FVector::ZeroVector;
	TArray<FQuat, TInlineAllocator<64>> Sum;
	Sum.Init(FQuat(0, 0, 0, 0), Count);
	for (const FHataAnimSample& Clip : Request.Samples)
	{
		if (!Clip.Sequence || !Clip.Clip || Clip.Weight <= 0.0f)
		{
			continue;
		}
		FCompactPose Pose;
		Read(Clip, Pose);
		for (int32 I = 0; I < Count; ++I)
		{
			const FQuat Turn = Pose[FCompactPoseBoneIndex(I)].GetRotation();
			Sum[I] = Sum[I] + Turn * ((Sum[I] | Turn) < 0.0 ? -Clip.Weight : Clip.Weight);
		}
		if (Pelvis != INDEX_NONE)
		{
			Hips += Pose[FCompactPoseBoneIndex(Pelvis)].GetTranslation() * Clip.Weight;
		}
		Total += Clip.Weight;
	}
	Local = Rest;
	if (Total <= 0.0f)
	{
		return;
	}
	// Only the hips move; every other bone keeps the length it has in this body, so a taller or broader one stays itself.
	for (int32 I = 0; I < Count; ++I)
	{
		if (Sum[I].SizeSquared() > UE_SMALL_NUMBER)
		{
			Local[I].SetRotation(Sum[I].GetNormalized());
		}
	}
	if (Pelvis != INDEX_NONE)
	{
		Local[Pelvis].SetTranslation(Hips / Total * (Rest[Pelvis].GetTranslation().Z / ClipHip));
	}
	if (Request.Above.Clip && Request.Above.Sequence && Loins != INDEX_NONE && Pelvis != INDEX_NONE)
	{
		FCompactPose Pose;
		Read(Request.Above, Pose);
		for (int32 I = 0; I < Count; ++I)
		{
			if (InTrunk[I])
			{
				Local[I].SetRotation(Pose[FCompactPoseBoneIndex(I)].GetRotation());
			}
		}
		// The hips of the walk turn with every step and with its direction; the chest does not follow them.
		if (!Request.bAtBelt)
		{
			const FQuat Hip = Pose[FCompactPoseBoneIndex(Pelvis)].GetRotation();
			Local[Loins].SetRotation((Local[Pelvis].GetRotation().Inverse() * Hip * Local[Loins].GetRotation()).GetNormalized());
		}
	}
}

float FHataAnimBody::Decay(const FOffset& Offset, float Time, float Length)
{
	// Bollo's inertialisation: a fifth-degree curve that starts with the old speed and ends at rest exactly at Length.
	const float X0 = Offset.Value;
	if (X0 <= UE_KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}
	const float V0 = FMath::Min(Offset.Speed, 0.0f);
	const float T1 = V0 < -UE_KINDA_SMALL_NUMBER ? FMath::Min(Length, -5.0f * X0 / V0) : Length;
	if (Time >= T1)
	{
		return 0.0f;
	}
	const float A0 = FMath::Max(0.0f, (-8.0f * V0 * T1 - 20.0f * X0) / (T1 * T1));
	const float T2 = T1 * T1, T3 = T2 * T1, T4 = T3 * T1, T5 = T4 * T1;
	const float A = -(A0 * T2 + 6.0f * V0 * T1 + 12.0f * X0) / (2.0f * T5);
	const float B = (3.0f * A0 * T2 + 16.0f * V0 * T1 + 30.0f * X0) / (2.0f * T4);
	const float C = -(3.0f * A0 * T2 + 12.0f * V0 * T1 + 20.0f * X0) / (2.0f * T3);
	return FMath::Max(((((A * Time + B) * Time + C) * Time + A0 * 0.5f) * Time + V0) * Time + X0, 0.0f);
}

void FHataAnimBody::Inertia()
{
	const int32 Count = Local.Num();
	if (Request.bSwitch && bBefore && Before.Num() == Count)
	{
		const bool bOlder = Older.Num() == Count && BeforeTicks > UE_KINDA_SMALL_NUMBER;
		Offsets.SetNum(Count);
		for (int32 I = 0; I < Count; ++I)
		{
			FQuat Turn = Before[I].GetRotation() * Local[I].GetRotation().Inverse();
			Turn.EnforceShortestArcWith(FQuat::Identity);
			double Angle;
			Turn.ToAxisAndAngle(Offsets[I].Axis, Angle);
			Offsets[I].Value = static_cast<float>(Angle);
			Offsets[I].Speed = 0.0f;
			if (bOlder)
			{
				FQuat Last = Older[I].GetRotation() * Local[I].GetRotation().Inverse();
				Last.EnforceShortestArcWith(FQuat::Identity);
				const double Was = 2.0 * FMath::Atan2(FVector(Last.X, Last.Y, Last.Z) | Offsets[I].Axis, Last.W);
				Offsets[I].Speed = static_cast<float>(FMath::UnwindRadians(Angle - Was) / BeforeTicks);
			}
		}
		if (Pelvis != INDEX_NONE)
		{
			const FVector Gap = Before[Pelvis].GetTranslation() - Local[Pelvis].GetTranslation();
			HipOffset.Value = static_cast<float>(Gap.Size());
			HipOffset.Axis = Gap.GetSafeNormal();
			HipOffset.Speed = bOlder ? static_cast<float>(((Before[Pelvis].GetTranslation() - Older[Pelvis].GetTranslation()) | HipOffset.Axis) / BeforeTicks) : 0.0f;
		}
		BlendLength = FMath::Max(Request.BlendTicks, 0.01f);
		BlendAt = Request.HeadStart;
	}
	else
	{
		BlendAt += Request.Ticks;
	}
	if (BlendAt < BlendLength && Offsets.Num() == Count)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			if (Offsets[I].Value > UE_KINDA_SMALL_NUMBER)
			{
				Local[I].SetRotation((FQuat(Offsets[I].Axis, Decay(Offsets[I], BlendAt, BlendLength)) * Local[I].GetRotation()).GetNormalized());
			}
		}
		if (Pelvis != INDEX_NONE)
		{
			Local[Pelvis].AddToTranslation(HipOffset.Axis * Decay(HipOffset, BlendAt, BlendLength));
		}
	}
	if (Request.Ticks > 0.0f || !bBefore)
	{
		Older = bBefore ? Before : Local;
		BeforeTicks = FMath::Max(Request.Ticks, 0.05f);
	}
	Before = Local;
	bBefore = true;
}

void FHataAnimBody::BuildSpace()
{
	for (int32 I = 0; I < Local.Num(); ++I)
	{
		Space[I] = Parent[I] == INDEX_NONE ? Local[I] : Local[I] * Space[Parent[I]];
	}
}

void FHataAnimBody::Rotate(int32 Bone, const FQuat& Turn)
{
	// Turns a bone in the body's space around its own joint. The caller rebuilds Space afterwards.
	if (Bone != INDEX_NONE && Parent[Bone] != INDEX_NONE)
	{
		const FQuat Up = Space[Parent[Bone]].GetRotation();
		Local[Bone].SetRotation((Up.Inverse() * Turn * Up * Local[Bone].GetRotation()).GetNormalized());
	}
}

void FHataAnimBody::Limb(int32 Root, int32 Middle, int32 End, const FVector& Goal)
{
	const FVector H = Space[Root].GetTranslation(), K = Space[Middle].GetTranslation(), A = Space[End].GetTranslation();
	const double Upper = (K - H).Size(), Lower = (A - K).Size();
	const FVector Line = Goal - H;
	const double Distance = FMath::Clamp(Line.Size(), FMath::Abs(Upper - Lower) + 1.0, (Upper + Lower) * 0.9995);
	const FVector Axis = Line.GetSafeNormal();
	// The joint keeps bending in the plane the clip bends it in, turned along with the limb.
	const FQuat Swing = FQuat::FindBetweenVectors(A - H, Line);
	FVector Bend = Swing.RotateVector(K - H);
	Bend = (Bend - Axis * (Bend | Axis)).GetSafeNormal();
	if (Bend.IsNearlyZero() || Axis.IsNearlyZero())
	{
		return;
	}
	const double Along = (Upper * Upper - Lower * Lower + Distance * Distance) / (2.0 * Distance);
	const FVector Joint = H + Axis * Along + Bend * FMath::Sqrt(FMath::Max(Upper * Upper - Along * Along, 0.0));
	const FVector Tip = H + Axis * Distance;
	const FQuat EndTurn = Space[End].GetRotation();
	const FQuat First = FQuat::FindBetweenVectors(Swing.RotateVector(K - H), Joint - H) * Swing;
	Space[Root].SetRotation((First * Space[Root].GetRotation()).GetNormalized());
	const FVector Shin = First.RotateVector(A - K);
	Space[Middle].SetRotation((FQuat::FindBetweenVectors(Shin, Tip - Joint) * First * Space[Middle].GetRotation()).GetNormalized());
	Space[Middle].SetTranslation(Joint);
	Space[End].SetTranslation(Tip);
	Space[End].SetRotation(EndTurn);
	for (const int32 Bone : {Root, Middle, End})
	{
		Local[Bone].SetRotation((Space[Parent[Bone]].GetRotation().Inverse() * Space[Bone].GetRotation()).GetNormalized());
	}
}

void FHataAnimBody::PlaceFeet()
{
	const FTransform& World = Request.MeshToWorld;
	const float Ticks = Request.Ticks;
	const double Scale = World.GetScale3D().Z, Floor = World.GetLocation().Z;
	const FHataAnimSample* Main = nullptr;
	for (const FHataAnimSample& Clip : Request.Samples)
	{
		if (Clip.Clip && (!Main || Clip.Weight > Main->Weight))
		{
			Main = &Clip;
		}
	}
	const FVector Sway = Request.bFeet ? World.InverseTransformVector(FlatPart(Request.Sway)) : FVector::ZeroVector;
	FVector Goal[2];
	FQuat Turn[2];
	double Need = 0.0;
	const float Fade = FMath::Exp(-Ticks / 3.5f);
	double Above[2];              // of the ball over where it is when the foot stands
	bool bStands[2];
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 Ball = Leg[Side][3];
		Above[Side] = Ball != INDEX_NONE ? (Space[Ball].GetTranslation().Z - BallRest) * Scale : 0.0;
		// In a gait a foot that is down carries the body. In an attack it may be drawn along on purpose, and the clip tells.
		bStands[Side] = Request.bFeet && Main && (FHataAnimClip::Within(Side == 0 ? Main->Clip->Left : Main->Clip->Right, Main->Frame) || (Main->Clip->Speed > 0.0f && Above[Side] < 0.8 * Scale));
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 Bone = Leg[Side][2];
		if (Bone == INDEX_NONE || Leg[Side][0] == INDEX_NONE || Leg[Side][1] == INDEX_NONE)
		{
			return;
		}
		FFoot& Foot = Feet[Side];
		const FTransform Ankle = Space[Bone] * World;
		// A foot stands on its ball: the heel may rise and the ankle swing over it without the foot leaving its place.
		const int32 Ball = Leg[Side][3];
		const FVector Toe = Ball != INDEX_NONE ? FlatPart((Space[Ball] * World).GetLocation() - Ankle.GetLocation()) : FVector(1.0, 0.0, 0.0);
		const FVector Want = Ankle.GetLocation() + Toe;
		const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(Toe.Y, Toe.X));
		const bool bContact = bStands[Side];

		// Height of the ground, eased so that a step edge does not kick the leg.
		const double Rise = Request.bFeet && Request.bGround[Side] ? FMath::Clamp(Request.Ground[Side] - Floor, -MaxRise, MaxRise) : 0.0;
		Foot.Rise = FMath::Lerp(Rise, Foot.Rise, FMath::Exp(-Ticks / 3.0f));

		const bool bJump = FlatPart(Ankle.GetLocation() - Foot.Shown).Size() > 110.0;      // teleported, or the very first frame
		if (bJump)
		{
			Foot = FFoot();
			Foot.Rise = Rise;
		}
		const double Error = FlatPart(Want - Foot.Lock).Size(), Twist = FMath::FindDeltaAngleDegrees(Foot.LockYaw, Yaw);
		const FFoot& Other = Feet[1 - Side];
		if (Foot.bLocked)
		{
			const bool bFar = Error > LockSlack * Scale || FMath::Abs(Twist) > LockTurn;
			if (!bContact)
			{
				Foot.bLocked = false;
				Foot.Slack = FlatPart(Foot.Lock - Want);
				Foot.SlackYaw = -Twist;
			}
			else if (bFar && ((!Other.bStepping && bStands[1 - Side]) || Error > 36.0 * Scale))
			{
				Foot.bLocked = false;
				Foot.bStepping = true;
				Foot.StepAt = 0.0f;
			}
		}
		FVector Shown = Want;
		double ShownYaw = Yaw;
		if (Foot.bStepping)
		{
			// Too far from where it should stand: lift it and set it down there, instead of dragging it over the ground.
			Foot.StepAt += Ticks;
			const float S = FMath::Clamp(Foot.StepAt / StepTicks, 0.0f, 1.0f), Ease = S * S * (3.0f - 2.0f * S);
			Shown = FMath::Lerp(FVector(Foot.Lock.X, Foot.Lock.Y, Want.Z), Want, static_cast<double>(Ease));
			Shown.Z += FMath::Sin(UE_PI * S) * FMath::Clamp(Error * 0.4, 4.0, 10.0);
			ShownYaw = Foot.LockYaw + Twist * Ease;
			if (S >= 1.0f || !bContact)
			{
				Foot.bStepping = false;
				Foot.Slack = FlatPart(Shown - Want);
				Foot.SlackYaw = FMath::FindDeltaAngleDegrees(Yaw, ShownYaw);
			}
		}
		else if (Foot.bLocked)
		{
			Shown = FVector(Foot.Lock.X, Foot.Lock.Y, Want.Z);
			ShownYaw = Foot.LockYaw;
		}
		else
		{
			if (Above[Side] > 1.0 * Scale)       // not while the sole still touches: that would be a slide
			{
				Foot.Slack *= Fade;
				Foot.SlackYaw *= Fade;
			}
			Shown += Foot.Slack;
			ShownYaw += Foot.SlackYaw;
		}
		const double Lift = Space[Bone].GetTranslation().Z * Scale;
		if (bContact && !Foot.bLocked && !Foot.bStepping && Lift < 20.0 * Scale)
		{
			Foot.bLocked = true;
			Foot.Lock = Shown;
			Foot.LockYaw = ShownYaw;
		}
		const double Turned = FMath::FindDeltaAngleDegrees(Yaw, ShownYaw);
		Shown -= Toe.RotateAngleAxis(Turned, FVector::UpVector);
		Shown.Z += Foot.Rise + (Request.bFeet ? FMath::Max(-Above[Side], 0.0) : 0.0);      // blending may push a foot through the floor
		Foot.Shown = Shown;
		Goal[Side] = World.InverseTransformPosition(Shown);
		// Turn with the lock, and lie on a slope as long as the foot is near the ground.
		FQuat Tilt = FQuat::Identity;
		if (Request.bFeet && Request.bGround[Side])
		{
			const FVector Up = FMath::VInterpNormalRotationTo(FVector::UpVector, Request.GroundNormal[Side], 1.0f, 24.0f);
			Tilt = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(FVector::UpVector, Up), FMath::Clamp(1.0 - (Lift - 12.0) / 14.0, 0.0, 1.0));
		}
		const FQuat InWorld = Tilt * FQuat(FVector::UpVector, FMath::DegreesToRadians(Turned)) * Ankle.GetRotation();
		Turn[Side] = World.GetRotation().Inverse() * InWorld;

		const FVector Hip = Space[Leg[Side][0]].GetTranslation();
		const double Length = (Space[Leg[Side][1]].GetTranslation() - Hip).Size() + (Space[Bone].GetTranslation() - Space[Leg[Side][1]].GetTranslation()).Size();
		const FVector Gap = Goal[Side] - Hip - Sway;
		const double Reach = FMath::Sqrt(FMath::Max(FMath::Square(Length * 0.995) - Gap.SizeSquared2D(), 100.0));
		if (bContact || Foot.bStepping)
		{
			Need = FMath::Max(Need, -Gap.Z - Reach);
		}
	}
	// Both legs must reach the ground: the lower foot pulls the hips down.
	Need = Request.bFeet ? FMath::Clamp(Need, 0.0, MaxSink) : 0.0;
	Sink = FMath::Lerp(Need, Sink, FMath::Exp(-Ticks / (Need > Sink ? 1.5f : 6.0f)));
	if ((Sink > 0.01 || !Sway.IsNearlyZero(0.01)) && Pelvis != INDEX_NONE)
	{
		const FVector Drop = Space[Parent[Pelvis] == INDEX_NONE ? Pelvis : Parent[Pelvis]].InverseTransformVector(Sway - FVector(0.0, 0.0, Sink));
		Local[Pelvis].AddToTranslation(Drop);
		BuildSpace();
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Space[Leg[Side][2]].SetRotation(Turn[Side]);
		Limb(Leg[Side][0], Leg[Side][1], Leg[Side][2], Goal[Side]);
	}
	BuildSpace();
}

void FHataAnimBody::PlaceHand()
{
	if (Arm[0][0] == INDEX_NONE || Arm[1][2] == INDEX_NONE)
	{
		return;
	}
	const float Blend = BlendLength > 0.0f ? FMath::Clamp(BlendAt / BlendLength, 0.0f, 1.0f) : 1.0f;
	const float Rest01 = 1.0f - Blend * Blend * (3.0f - 2.0f * Blend);
	FTransform Goal = Hand;
	if (Request.bSwitch)
	{
		const bool bBoth = bHeld && bHeldBefore;
		HandOffset = bBoth ? HandBefore.GetTranslation() - Hand.GetTranslation() : FVector::ZeroVector;
		HandTurn = bBoth ? HandBefore.GetRotation() * Hand.GetRotation().Inverse() : FQuat::Identity;
	}
	Goal.AddToTranslation(HandOffset * Rest01);
	Goal.SetRotation((FQuat::Slerp(FQuat::Identity, HandTurn, Rest01) * Goal.GetRotation()).GetNormalized());
	if (bHeld)
	{
		HandBefore = Goal;
	}
	else
	{
		Goal = HandBefore;
	}
	const float Pace = Request.Ticks / 4.0f;
	HandWeight = FMath::Clamp(HandWeight + (bHeld ? Pace : -Pace), 0.0f, 1.0f);
	bHeldBefore = bHeld;
	if (HandWeight <= 0.0f)
	{
		return;
	}
	const FTransform Place = Goal * Space[Arm[1][2]];
	const int32 Bone = Arm[0][2];
	const FVector Want = FMath::Lerp(Space[Bone].GetTranslation(), Place.GetTranslation(), static_cast<double>(HandWeight));
	Space[Bone].SetRotation(FQuat::Slerp(Space[Bone].GetRotation(), Place.GetRotation(), HandWeight));
	Limb(Arm[0][0], Arm[0][1], Bone, Want);
	BuildSpace();
}

// Whoever kneels with his hands on the ground has them there whatever the length of his back and his arms.
void FHataAnimBody::PlacePalms()
{
	const FHataAnimSample* Main = Leading();
	const double Palm = Main ? Main->Clip->Palm : 0.0f;
	for (int32 Side = 0; Side < 2 && Palm > 0.0 && Arm[0][0] != INDEX_NONE && Arm[1][0] != INDEX_NONE; ++Side)
	{
		FVector Goal = Space[Arm[Side][2]].GetTranslation();
		const double Off = Palm - Goal.Z;
		Goal.Z += Off * FMath::Clamp((28.0 - FMath::Abs(Off)) / 12.0, 0.0, 1.0);        // not while he is still on his way down
		Limb(Arm[Side][0], Arm[Side][1], Arm[Side][2], Goal);
	}
	if (Palm > 0.0)
	{
		BuildSpace();
	}
}

// Only the ribs: whatever hangs on them, his neck and his shoulders, stays where it lies.
void FHataAnimBody::Breathe()
{
	if (Request.Breath > 0.001f && Spine != INDEX_NONE && Chest != INDEX_NONE)
	{
		const FVector Up = Request.MeshToWorld.InverseTransformVector(FVector(0.0, 0.0, Request.Breath));
		Local[Spine].AddToTranslation(Space[Parent[Spine]].InverseTransformVector(Up));
		for (int32 I = 0; I < Local.Num(); ++I)
		{
			if (Parent[I] == Chest)
			{
				Local[I].AddToTranslation(-Space[Chest].InverseTransformVector(Up));
			}
		}
	}
	if (Request.Twitch > 0.01f && Arm[0][2] != INDEX_NONE)
	{
		Local[Arm[0][2]].SetRotation((Local[Arm[0][2]].GetRotation() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Request.Twitch))).GetNormalized());
	}
}

void FHataAnimBody::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	if (Bones.GetSerialNumber() != Serial || Local.Num() != Bones.GetCompactPoseNumBones())
	{
		Bind(Bones);
	}
	const bool bFirst = !bBefore;
	Sample(Output);

	// Where the clips themselves put the left hand on the shaft, before any blending pulls the hands apart.
	const FHataAnimSample* Main = Leading();
	bHeld = Main && FHataAnimClip::Within(Main->Clip->Holds, Main->Frame);
	if (bHeld && Arm[0][2] != INDEX_NONE && Arm[1][2] != INDEX_NONE)
	{
		BuildSpace();
		Hand = Space[Arm[0][2]].GetRelativeTransform(Space[Arm[1][2]]);
	}
	Inertia();
	if (bFirst)
	{
		HandWeight = bHeld ? 1.0f : 0.0f;
	}
	BuildSpace();

	if (!Request.Flinch.IsNearlyZero())
	{
		// The body faces +Y in its own space, so leaning forward turns around X and leaning to his left (+X) around Y.
		const FQuat Jerk = FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-Request.Flinch.X)) * FQuat(FVector::RightVector, FMath::DegreesToRadians(Request.Flinch.Y));
		Rotate(Spine, FQuat::Slerp(FQuat::Identity, Jerk, 0.5));
		BuildSpace();
		Rotate(Chest, FQuat::Slerp(FQuat::Identity, Jerk, 0.5));
		BuildSpace();
	}
	if (!Request.Look.IsNearlyZero())
	{
		const FQuat Turn = FQuat(FVector::UpVector, FMath::DegreesToRadians(-Request.Look.Yaw)) * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-Request.Look.Pitch));
		Rotate(Neck, FQuat::Slerp(FQuat::Identity, Turn, 0.4));
		BuildSpace();
		Rotate(Head, FQuat::Slerp(FQuat::Identity, Turn, 0.6));
		BuildSpace();
	}
	PlaceFeet();
	PlaceHand();
	PlacePalms();
	Breathe();
	for (int32 I = 0; I < Local.Num(); ++I)
	{
		Output.Pose[FCompactPoseBoneIndex(I)] = Local[I];
	}
	Output.Pose.NormalizeRotations();
}
