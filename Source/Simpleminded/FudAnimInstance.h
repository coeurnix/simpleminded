// Copyright (c) 2026 Coeurnix. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "FudAnimInstance.generated.h"

class UAnimSequence;

/** Snapshot of the animation state, copied to the worker thread each update. */
struct FFudAnimSnapshot
{
	TObjectPtr<UAnimSequence> Current = nullptr;
	TObjectPtr<UAnimSequence> Previous = nullptr;
	float CurrentTime = 0.f;
	float PreviousTime = 0.f;
	float BlendAlpha = 1.f;     // weight of Current
	float JawOpen = 0.f;        // 0..1, driven by speech amplitude
	float HeadTilt = 0.f;       // degrees, small procedural nod while listening
	FName RootLockBone;
	FName JawBone;
	FName HeadBone;
	float RootLockZ = 0.f;
	bool bLockRootZ = false;
};

/** Proxy that samples and crossfades two sequences without an AnimBlueprint graph. */
struct FFudAnimInstanceProxy : public FAnimInstanceProxy
{
	FFudAnimInstanceProxy() = default;
	explicit FFudAnimInstanceProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	FFudAnimSnapshot Snapshot;
};

/**
 * Fud's animation instance. Game code calls Play(Anim, bLoop, BlendTime); the instance crossfades
 * from whatever was playing. Speech amplitude opens the jaw procedurally.
 */
UCLASS(Transient)
class SIMPLEMINDED_API UFudAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Crossfade to a new sequence. Returns the sequence length in seconds. */
	float Play(UAnimSequence* Anim, bool bLoop, float BlendTime = 0.25f, float StartTime = 0.f, float PlayRate = 1.f);

	UAnimSequence* GetCurrent() const { return Current; }
	bool IsFinished() const;
	float GetCurrentTime() const { return CurrentTime; }

	/** 0..1 speech envelope, set every frame by the character. */
	float JawOpen = 0.f;
	/** Bone names for the Rocketbox biped (overridable). */
	FName RootLockBone = TEXT("Bip01");
	FName JawBone = TEXT("Bip01 MJaw");
	FName HeadBone = TEXT("Bip01 Head");

	float HeadTilt = 0.f;

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FFudAnimInstanceProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete InProxy; }

private:
	friend struct FFudAnimInstanceProxy;

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Current = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Previous = nullptr;
	float CurrentTime = 0.f;
	float PreviousTime = 0.f;
	float Rate = 1.f;
	float PrevRate = 1.f;
	bool bLoopCurrent = true;
	bool bLoopPrevious = true;
	float BlendDuration = 0.25f;
	float BlendElapsed = 1.f;
};
