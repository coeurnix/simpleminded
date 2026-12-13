// Copyright (c) 2026 Coeurnix. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AITypes.h"
#include "Navigation/PathFollowingComponent.h"
#include "SMTypes.h"
#include "TryllIntentClassification.h"
#include "FudCharacter.generated.h"

class UTryllAgentComponent;
class UTryllSpeakerComponent;
class UTryllWorkflowAsset;
class UTryllVoiceProfile;
class UAnimSequence;
class ASMPhone;
class UFudAnimInstance;

/** One tool call Fud decided to carry out. */
USTRUCT(BlueprintType)
struct FFudAction
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) FString Name;
	UPROPERTY(BlueprintReadOnly) TMap<FString, FString> Args;
	FString Arg(const FString& Key) const { const FString* V = Args.Find(Key); return V ? *V : FString(); }
};

/** A scripted step of Fud's behaviour (walk, face, animate, wait, run code). */
struct FFudStep
{
	enum class EType : uint8 { MoveTo, Face, Anim, Wait, Call };
	EType Type = EType::Wait;
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	TObjectPtr<UAnimSequence> Anim = nullptr;
	bool bLoop = false;
	float Duration = 0.f;
	TFunction<void()> Fn;

	static FFudStep MoveTo(const FVector& L) { FFudStep S; S.Type = EType::MoveTo; S.Location = L; return S; }
	static FFudStep Face(const FRotator& R) { FFudStep S; S.Type = EType::Face; S.Rotation = R; S.Duration = 0.35f; return S; }
	static FFudStep PlayAnim(UAnimSequence* A, float MaxDuration = -1.f, bool bLoop = false)
	{ FFudStep S; S.Type = EType::Anim; S.Anim = A; S.Duration = MaxDuration; S.bLoop = bLoop; return S; }
	static FFudStep Wait(float T) { FFudStep S; S.Type = EType::Wait; S.Duration = T; return S; }
	static FFudStep Do(TFunction<void()> F) { FFudStep S; S.Type = EType::Call; S.Fn = MoveTemp(F); return S; }
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnFudLine, const FString& /*Text*/, bool /*bFinal*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnFudStatus, const FString&);

/**
 * Fud: the simpleton. Walks the factory on the navmesh, answers land-lines, and talks through a
 * Tryll agent whose workflow is rebuilt for each stage:
 *
 *   reply (GenerateAndSpeak, streamed, Pocket TTS cloned voice) -> gate (Branch: skip actions on [EVENT] turns)
 *     -> frame (Transform: ghost line + Fud's answer) -> act (ToolCall, detect-only, stage tools)
 */
UCLASS()
class SIMPLEMINDED_API AFudCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFudCharacter();

	// ── Tryll ────────────────────────────────────────────────────────────────
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UTryllAgentComponent> Agent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UTryllSpeakerComponent> Speaker;

	/** Builds the navmesh around Fud at runtime (covers the whole factory). */
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UNavigationInvokerComponent> NavInvoker;

	/** Rebuild Fud's agent for a stage (tools differ per stage). */
	void ConfigureAgentForStage(ESMStage Stage, const FString& Memory, bool bPersuaded);
	void Reassure();
	void SetMemory(const FString& Memory);
	bool IsAgentReady() const;
	bool IsBusyTalking() const;
	bool IsCommittingAction() const { return bAwaitingActions || !PendingActions.IsEmpty(); }
	/** The ghost (player) says something into the phone. */
	void HearGhost(const FString& Text);
	/** Tell Fud (on the phone) what just happened, so he reacts out loud. No actions are taken on these. */
	void SendEvent(const FString& Text);
	void InterruptSpeech();
	void SetMood(const FString& DeliveryMode, float Intensity = 0.8f);

	// ── Body ────────────────────────────────────────────────────────────────
	EFudState GetFudState() const { return State; }
	bool IsOnPhone() const { return State == EFudState::OnPhone; }
	/** Dialogue bench: talk without the phone, never act. */
	bool bBenchMode = false;
	bool IsTurnInFlight() const { return bTurnInFlight; }
	const FString& GetCurrentLine() const { return CurrentLine; }
	FString LastIntent, LastAction;
	bool IsIdleForPhone() const;
	ASMPhone* GetHeldPhone() const { return HeldPhone; }

	void PlaceAt(const FTransform& T);
	void FallAsleep();
	void WakeUpAndAnswer(ASMPhone* Phone);
	void AnswerPhone(ASMPhone* Phone);
	void HangUp(bool bAnimate = true);
	/** Grubb's walkie-talkie: Fud hears the ghost wherever he stands (no phone needed). */
	void StartRadio();
	void StopRadio();
	bool HasRadio() const { return bRadio; }
	/** Lower the walkie-talkie for a moment to do something (it stays on). */
	void LowerRadio();
	/** Run a sequence of steps (cancels idle behaviour). OnDone runs at the end. */
	void RunSteps(TArray<FFudStep>&& InSteps, TFunction<void()> OnDone = nullptr);
	bool IsRunningSteps() const { return Steps.Num() > 0 || bStepActive; }

	UAnimSequence* GetAnim(FName Key) const;

	FOnFudLine OnLine;          // streamed text of what Fud is saying
	FOnFudStatus OnStatus;      // short status strings for the HUD ("Fud is thinking...")

	/** Actions decided during the current turn, executed once he stops talking. */
	TArray<FFudAction> PendingActions;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UFUNCTION() void HandleAgentReady();
	UFUNCTION() void HandleAnswerText(const FString& NodeName, const FString& Text, bool bIsFinal);
	UFUNCTION() void HandleTurnComplete(ETryllTurnStatus Status, const FString& DebugInfo, int32 Tokens);
	UFUNCTION() void HandleToolCall(const FString& ToolName, const FString& ArgumentsJson);
	UFUNCTION() void HandleIntent(const FTryllIntentClassification& Classification);
	FString LastGhostText;
	FString LastSpoken;
	UFUNCTION() void HandleAgentError(const FString& Message);
	UFUNCTION() void HandleTtsStarted();
	UFUNCTION() void HandleTtsFinished();
	void HandlePcm(const TArray<float>& Samples, int32 SampleRate);
	void OnMoveFinished(FAIRequestID RequestID, const FPathFollowingResult& Result);

	void LoadAnims();
	void StartNextStep();
	void UpdateLocomotionAnim(float DeltaSeconds);
	void UpdatePhoneAnim();
	void TryRunPendingActions();
	UFudAnimInstance* FudAnim() const;

	UPROPERTY(Transient) TMap<FName, TObjectPtr<UAnimSequence>> Anims;
	UPROPERTY(Transient) TObjectPtr<UTryllWorkflowAsset> Workflow;
	UPROPERTY(Transient) TObjectPtr<UTryllVoiceProfile> Voice;
	UPROPERTY(Transient) TObjectPtr<ASMPhone> HeldPhone;

	EFudState State = EFudState::Idle;
	bool bRadio = false;
	TArray<FFudStep> Steps;
	TFunction<void()> StepsDone;
	bool bStepActive = false;
	float StepTimer = 0.f;
	// Off-the-couch glide while the (root-locked) stand-up animation plays.
	float SlideTime = -1.f, SlideDelay = 0.f, SlideDuration = 1.f;
	FVector SlideFrom = FVector::ZeroVector, SlideTo = FVector::ZeroVector;
	FRotator FaceFrom, FaceTo;
	bool bMoving = false;
	float FootstepTimer = 0.f;
	UPROPERTY(Transient) TObjectPtr<class USoundBase> FootstepSound;

	bool bSpeaking = false;
	bool bTurnInFlight = false;
	bool bAwaitingActions = false;
	float SinceTurnComplete = 0.f;
	float Envelope = 0.f;
	float IdleClock = 0.f;
	float NextFidget = 8.f;
	FString CurrentLine;

	// Subtitle reveal: the text unfolds in step with Fud's voice instead of appearing all at once.
	void ResetSubtitleReveal();
	void UpdateSubtitleReveal(float DeltaSeconds);
	int32 RevealedChars = 0;
	float SpokenSeconds = 0.f;        // audio actually played this turn
	float AudioSecondsReceived = 0.f; // audio synthesized this turn
	float SinceSpeechStopped = 0.f;
	float FallbackSeconds = 0.f;      // reading pace when there is no voice at all
	float CharsPerSecond = 14.f;      // running estimate of Fud's speaking rate
public:
	/** -smwav: every line Fud speaks is kept and written to Saved/TtsDump for listening tests. */
	void DumpSpeech(const FString& Name);
	double SpeechRequestedAt = 0.0;
	double FirstAudioAt = 0.0;
	float GetSinceSpeechStopped() const { return SinceSpeechStopped; }
private:
	/**
	 * Pocket TTS (as the server runs it) leaves a second or more of near-silence after some sentences.
	 * The voice stream passes through here on its way to the speaker, and any pause is held to MaxPauseMs.
	 */
	void InstallPauseLimiter();
	TArray<int16> PauseFrame;
	TArray<int16> PauseOut;
	int32 PauseRunFrames = 0;
	int32 PauseRate = 24000;

	TArray<float> SpeechDump;
	int32 SpeechDumpRate = 24000;
	FString PendingSituation;
	FString PendingMemory;
	ESMStage ConfiguredStage = ESMStage::BreakRoom;
	bool bAgentReady = false;
};
