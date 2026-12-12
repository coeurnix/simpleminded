// Copyright (c) 2026 Coeurnix. MIT License.

#include "FudAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BonePose.h"

static float AdvanceTime(float Time, float Delta, float Length, bool bLoop)
{
	Time += Delta;
	if (Length <= 0.f) return 0.f;
	if (bLoop)
	{
		Time = FMath::Fmod(Time, Length);
		if (Time < 0.f) Time += Length;
		return Time;
	}
	return FMath::Clamp(Time, 0.f, Length);
}

float UFudAnimInstance::Play(UAnimSequence* Anim, bool bLoop, float BlendTime, float StartTime, float PlayRate)
{
	if (!Anim) return 0.f;
	if (Anim == Current && bLoop && bLoopCurrent)
	{
		Rate = PlayRate;
		return Anim->GetPlayLength();
	}
	Previous = Current;
	PreviousTime = CurrentTime;
	bLoopPrevious = bLoopCurrent;
	PrevRate = Rate;
	Current = Anim;
	CurrentTime = StartTime;
	bLoopCurrent = bLoop;
	Rate = PlayRate;
	BlendDuration = FMath::Max(BlendTime, 0.f);
	BlendElapsed = Previous ? 0.f : BlendDuration;
	return Anim->GetPlayLength() / FMath::Max(PlayRate, 0.01f);
}

bool UFudAnimInstance::IsFinished() const
{
	return Current && !bLoopCurrent && CurrentTime >= Current->GetPlayLength() - KINDA_SMALL_NUMBER;
}

void UFudAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (Current)
	{
		CurrentTime = AdvanceTime(CurrentTime, DeltaSeconds * Rate, Current->GetPlayLength(), bLoopCurrent);
	}
	if (Previous && BlendElapsed < BlendDuration)
	{
		PreviousTime = AdvanceTime(PreviousTime, DeltaSeconds * PrevRate, Previous->GetPlayLength(), bLoopPrevious);
	}
	BlendElapsed = FMath::Min(BlendElapsed + DeltaSeconds, BlendDuration);
}

void FFudAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	const UFudAnimInstance* Inst = CastChecked<UFudAnimInstance>(InAnimInstance);
	Snapshot.Current = Inst->Current;
	Snapshot.Previous = Inst->Previous;
	Snapshot.CurrentTime = Inst->CurrentTime;
	Snapshot.PreviousTime = Inst->PreviousTime;
	Snapshot.BlendAlpha = (Inst->BlendDuration > 0.f && Inst->Previous)
		? FMath::Clamp(Inst->BlendElapsed / Inst->BlendDuration, 0.f, 1.f) : 1.f;
	Snapshot.BlendAlpha = FMath::InterpEaseInOut(0.f, 1.f, Snapshot.BlendAlpha, 2.f);
	Snapshot.JawOpen = Inst->JawOpen;
	Snapshot.HeadTilt = Inst->HeadTilt;
	Snapshot.RootLockBone = Inst->RootLockBone;
	Snapshot.JawBone = Inst->JawBone;
	Snapshot.HeadBone = Inst->HeadBone;
}

static void SampleInto(UAnimSequence* Seq, float Time, FPoseContext& Out)
{
	FAnimationPoseData PoseData(Out);
	FAnimExtractContext Ctx(static_cast<double>(Time), false);
	Seq->GetAnimationPose(PoseData, Ctx);
}

static FCompactPoseBoneIndex FindCompact(const FBoneContainer& Bones, FName Name)
{
	if (Name.IsNone()) return FCompactPoseBoneIndex(INDEX_NONE);
	const int32 MeshIndex = Bones.GetPoseBoneIndexForBoneName(Name);
	if (MeshIndex == INDEX_NONE) return FCompactPoseBoneIndex(INDEX_NONE);
	return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
}

bool FFudAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	UAnimSequence* Cur = Snapshot.Current;
	UAnimSequence* Prev = Snapshot.Previous;
	if (!Cur)
	{
		Output.ResetToRefPose();
		return true;
	}

	if (Prev && Snapshot.BlendAlpha < 1.f)
	{
		FPoseContext A(Output);
		FPoseContext B(Output);
		SampleInto(Prev, Snapshot.PreviousTime, A);
		SampleInto(Cur, Snapshot.CurrentTime, B);
		FAnimationPoseData PA(A), PB(B), POut(Output);
		FAnimationRuntime::BlendTwoPosesTogether(PB, PA, Snapshot.BlendAlpha, POut);
	}
	else
	{
		SampleInto(Cur, Snapshot.CurrentTime, Output);
	}

	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();

	// Keep in-place: remove horizontal drift of the biped root that some Rocketbox clips carry.
	const FCompactPoseBoneIndex Root = FindCompact(Bones, Snapshot.RootLockBone);
	if (Root.GetInt() != INDEX_NONE)
	{
		FTransform& T = Output.Pose[Root];
		const FTransform& Ref = Output.Pose.GetRefPose(Root);
		FVector L = T.GetLocation();
		const FVector R = Ref.GetLocation();
		// The biped root's up axis varies by export; keep the vertical component and lock the other two.
		const int32 UpAxis = (FMath::Abs(R.Z) >= FMath::Abs(R.Y) && FMath::Abs(R.Z) >= FMath::Abs(R.X)) ? 2
			: (FMath::Abs(R.Y) >= FMath::Abs(R.X) ? 1 : 0);
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			if (Axis != UpAxis) L[Axis] = R[Axis];
		}
		T.SetLocation(L);
	}

	if (Snapshot.JawOpen > 0.01f)
	{
		const FCompactPoseBoneIndex Jaw = FindCompact(Bones, Snapshot.JawBone);
		if (Jaw.GetInt() != INDEX_NONE)
		{
			FTransform& T = Output.Pose[Jaw];
			const FQuat Open(FVector(0, 0, 1), FMath::DegreesToRadians(-14.f * Snapshot.JawOpen));
			T.SetRotation(T.GetRotation() * Open);
		}
	}
	if (FMath::Abs(Snapshot.HeadTilt) > 0.01f)
	{
		const FCompactPoseBoneIndex Head = FindCompact(Bones, Snapshot.HeadBone);
		if (Head.GetInt() != INDEX_NONE)
		{
			FTransform& T = Output.Pose[Head];
			T.SetRotation(T.GetRotation() * FQuat(FVector(0, 0, 1), FMath::DegreesToRadians(Snapshot.HeadTilt)));
		}
	}
	return true;
}
