// Copyright (c) 2026 Coeurnix. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SMTypes.h"
#include "SMFactoryGameMode.generated.h"

class AFudCharacter;
class ASMPhone;
class ASMInteractable;
class ASMSecurityCamera;
class ASMWaypoint;
class USoundBase;
class UAudioComponent;
struct FFudAction;
struct FFudStep;
class UAnimSequence;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnSMSubtitle, const FSMSubtitle&);
DECLARE_MULTICAST_DELEGATE(FOnSMStageChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnSMGameOver, bool /*bWon*/);

/** Phone-call state from the player's point of view. */
enum class ESMCallState : uint8 { Idle, Ringing, Connected };

/**
 * Runs the factory: the 30-minute countdown, the four puzzle stages, the phone calls between the
 * player (a "ghost" in Hell's security booth) and Fud, the Overseer's hints, and win/lose.
 */
UCLASS()
class SIMPLEMINDED_API ASMFactoryGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASMFactoryGameMode();

	// ── Queries for the HUD ─────────────────────────────────────────────────
	ESMStage GetStage() const { return Stage; }
	float GetTimeRemaining() const { return TimeRemaining; }
	ESMCallState GetCallState() const { return CallState; }
	AFudCharacter* GetFud() const { return Fud; }
	const TArray<ASMSecurityCamera*>& GetStageCameras() const { return StageCameras; }
	int32 GetActiveCameraIndex() const { return ActiveCamera; }
	ASMSecurityCamera* GetActiveCamera() const { return StageCameras.IsValidIndex(ActiveCamera) ? StageCameras[ActiveCamera] : nullptr; }
	bool IsGameOver() const { return bGameOver; }
	/** While the intro plays over the level, the clock, hints and music wait. */
	void SetIntroPlaying(bool bPlaying);
	bool IsIntroPlaying() const { return bIntroPlaying; }
	bool IsFudReady() const;
	FString GetObjectiveText() const;
	const TArray<FSMSubtitle>& GetCallHistory() const { return CallHistory; }
	FString GetFudStatus() const { return FudStatus; }
	bool CanTalk() const;
	/** What Fud has in his pockets, for the HUD. */
	TArray<FString> GetInventory() const;
	/** Is Fud in view of this stage camera (updated a few times a second)? */
	bool IsFudVisibleOn(int32 CameraIndex) const { return FudOnCamera.IsValidIndex(CameraIndex) && FudOnCamera[CameraIndex]; }
	/** A replayed hint is shown as a card, not spoken again. Empty when none is up. */
	FString GetHintCard(float& OutAge) const;
	/** Grubb's rounds: seconds until he comes through the shutter (<0 when he is not on his way). */
	float GetPatrolCountdown() const;
	bool IsGrubbInside() const { return PatrolPhase == EPatrol::Inside; }
	bool IsRadio() const;

	// ── Player actions ──────────────────────────────────────────────────────
	void PlaceCall();
	void HangUpCall();
	void SayToFud(const FString& Text);
	void ReplayHint();
	void SelectCamera(int32 Index);
	void CycleCamera(int32 Delta);

	// ── Called by Fud ───────────────────────────────────────────────────────
	void OnFudAgentReady();
	void OnFudPickedUp(ASMPhone* Phone);
	void ExecuteFudActions(const TArray<FFudAction>& Actions);
	/** A script intent matched the ghost's words. Returns false when Fud won't act on it (yet). */
	bool OnFudIntent(const struct FFudIntent& Intent);
	/** After the ghost talks Fud round, the action he just refused (if any), so he goes and does it. */
	const struct FFudIntent* TakeRetryIntent();

	/** Debug: jump to a stage (console: SM.Stage N). */
	void DebugSetStage(int32 NewStage);
	void DebugWin() { FinishGame(true); }
	void StartTour(bool bQuitAfter);

	FOnSMSubtitle OnSubtitle;
	FOnSMStageChanged OnStageChanged;
	FOnSMGameOver OnGameOver;

	virtual void Tick(float DeltaSeconds) override;

	/** Length of a "good run" target; total time limit. */
	static constexpr float TotalTime = 30.f * 60.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void GatherActors();
	void EnterStage(ESMStage NewStage, bool bFromSave);
	void ApplyStageStateFromProgress();
	void PlayHint(bool bForce);
	void Say(const FString& Speaker, const FString& Text, const FLinearColor& Color, USoundBase* Voice, float Duration = 0.f);
	void SaveProgress();
	void FinishGame(bool bWon);
	void Remember(const FString& Fact);
	void FudReport(const FString& Event, float Delay = 0.f);
	void FudReturnToPhone(const FString& Event);
	void StageCleared();
	void SetPowerLights(bool bOn);

	// Action handlers (return false if the action did not apply in this stage).
	void DoAction(const FFudAction& A, TArray<FFudStep>& Steps, FString& OutEvent, bool& bOutLeavesStage);
	void AddWalkTo(TArray<FFudStep>& Steps, ASMInteractable* Target, UAnimSequence* UseAnim = nullptr, float UseTime = -1.f);
	ASMInteractable* Find(FName Id) const;
	ASMWaypoint* FindWaypoint(FName Id) const;
	ASMPhone* StagePhone() const;

	void PlayCue(const TCHAR* Name);
	void StartMusic(bool bUrgent);
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;
	float MusicSeconds = 0.f;
	float MusicGain = 1.f;
	bool bUrgentMusic = false;

	USoundBase* LoadSound(const FString& Path) const;

	UPROPERTY(Transient) TObjectPtr<AFudCharacter> Fud;
	UPROPERTY(Transient) TArray<TObjectPtr<ASMInteractable>> Interactables;
	UPROPERTY(Transient) TArray<TObjectPtr<ASMWaypoint>> Waypoints;
	UPROPERTY(Transient) TArray<TObjectPtr<ASMSecurityCamera>> AllCameras;
	TArray<ASMSecurityCamera*> StageCameras;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> VoiceAudio;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> RingAudio;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> AmbientAudio;
	UPROPERTY(Transient) TObjectPtr<USoundBase> RingbackSound;
	UPROPERTY(Transient) TObjectPtr<USoundBase> PickupSound;
	UPROPERTY(Transient) TObjectPtr<USoundBase> HangupSound;

	ESMStage Stage = ESMStage::BreakRoom;
	ESMCallState CallState = ESMCallState::Idle;
	float TimeRemaining = TotalTime;
	float SaveClock = 0.f;
	int32 ActiveCamera = 0;
	bool bGameOver = false;
	bool bIntroPlaying = false;
	bool bHintPlayedThisStage = false;
	bool bPendingHint = false;
	float HintDelay = 0.f;
	bool bAnswerStarted = false;
	void TryAnswerCall();
	bool bFudAwayFromPhone = false;
	TSet<int32> WarningsPlayed;
	TArray<FSMSubtitle> CallHistory;
	void RememberLine(const FSMSubtitle& Line);
	FString FudStatus;
	FString Memory;
	FString PendingEventOnPickup;
	TArray<FString> PendingEventLines;
	bool bWinPending = false;
	float WinCountdown = 0.f;

	// Puzzle state
	FString EnteredCode;
	bool bKitchenUnlocked = false;
	bool bMentionedGranny = false;
	bool bEncouraged = false;
	bool HasFudTrust() const { return bMentionedGranny && bEncouraged; }
	FString PickupEvent() const;
	bool bFudPersuaded = false;   // control room: he's scared to touch Mr. Grubb's things until reassured
	int32 FudRefusals = 0;
	FString RefusedIntent;
	bool bRetryReady = false;
	bool bShutterOpen = false;
	bool bPowerOn = false;
	bool bHasKey = false;
	bool bAlarmArmed = false;
	bool bValveOpen = false;
	int32 WrongCodeCount = 0;
	int32 CandyCount = 0;

	// ── Grubb's rounds and the blackout (Kettle Room phases) ────────────────
	void TickPatrol(float DeltaSeconds);
	void BeginGrubbVisit();
	void EndGrubbVisit(bool bCaught);
	void PoseGrubb(const FVector& Location, float Yaw, UAnimSequence* Anim, float Rate = 1.f);
	void SetKettleLights(bool bOn);
	void SetNightVision(bool bOn);
	FVector HideSpot(const FString& Place) const;
	/** Turns "turn left and take three steps" into steps through the dark; describes where he ends up. */
	void PlanMoves(const FString& Said, TArray<FFudStep>& Steps, FString& OutReport);
	void Notice(const FString& Text);
	enum class EPatrol : uint8 { Waiting, Inside, Gone };
	EPatrol PatrolPhase = EPatrol::Waiting;
	float PatrolClock = 0.f, GrubbClock = 0.f, NextFootstep = 0.f;
	static constexpr float PatrolArriveAt = 50.f; // seconds after the patrol hint starts
	bool bFudHidden = false;
	bool bPatrolQueued = false;
	float PatrolQueueDelay = 0.f;
	bool bHasRadio = false;
	bool bKeepCallOnStageChange = false;
	int32 TimesCaught = 0;
	UPROPERTY(Transient) TObjectPtr<class ASkeletalMeshActor> Grubb;
	UPROPERTY(Transient) TObjectPtr<class ASpotLight> GrubbLamp;
	bool bFootstepsTold = false;
	UPROPERTY(Transient) TArray<TObjectPtr<class UPointLightComponent>> IrLamps;
	UAnimSequence* GrubbAnim = nullptr;
	FString HintCardText;
	double HintCardAt = -100.0;
	TArray<bool> FudOnCamera;
	TArray<uint8> MissedVisibilityChecks;
	float VisibilityClock = 0.f;
	void UpdateFudVisibility();

	void TourStep();
	void TestTick();
	void PhaseTestTick();
	int32 PhaseStep = 0;
#if !UE_BUILD_SHIPPING
	void StartRecordingRun();
	void StopRecordingRun();
	FDelegateHandle CaptureHandle;
	FString RecordingDir;
	double RecordingStart = 0., NextCapture = 0.;
	/** -smreel coverage: every stage camera the player is not looking through, recorded clean at 1080p. */
	void CaptureCoverage();
	double CoverPauseUntil = 0.;
	FName CoverCamera;
#endif
	UPROPERTY(Transient) TMap<FName, TObjectPtr<class USceneCaptureComponent2D>> CoverCaptures;
	UPROPERTY(Transient) TMap<FName, TObjectPtr<class UTextureRenderTarget2D>> CoverTargets;
	FTimerHandle TestTimer;
	// -smbench: fast dialogue bench (no walking/phone), all stages, logs intent/action/reply/latency per line.
	void BenchTick();
	int32 BenchStage = -1, BenchLine = 0, BenchHits = 0, BenchTotal = 0;
	bool bBenchSent = false;
	double BenchSentAt = 0.0, BenchStageAt = 0.0;
	float TestSeconds = 0.f;
	float TestWait = 0.f;
	int32 TestLine = 0;
	ESMStage TestStage = ESMStage::Count;
	TArray<ASMSecurityCamera*> TourCams;
	int32 TourIndex = -1;
	bool bTourQuit = false;
	bool bTourFudShot = false;
};
