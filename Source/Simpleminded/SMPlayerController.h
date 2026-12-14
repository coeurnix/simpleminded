// Copyright (c) 2026 Coeurnix. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "SMPlayerController.generated.h"

class UTryllVoiceInputComponent;
class ASMSecurityCamera;
class USMCinematic;
class SSMHud;
class SSMPauseMenu;
class SSMCinematicOverlay;
struct FTryllTranscriptUpdate;
struct FTryllError;

/**
 * The player: a soul in Hell's security booth. Views the factory through CCTV, places calls,
 * talks to Fud with push-to-talk (Tryll offline STT) or by typing.
 */
UCLASS()
class SIMPLEMINDED_API ASMPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASMPlayerController();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UTryllVoiceInputComponent> Voice;

	void ViewCamera(ASMSecurityCamera* Camera);

	// UI → game
	void BeginTalk();
	void EndTalk();
	bool IsTalking() const { return bTalking; }
	void SubmitText(const FString& Text);
	void TogglePause();
	void QuitToMenu();
	float GetMicLevel() const { return MicLevel; }
	FString GetLiveTranscript() const { return LiveTranscript; }
	FString GetMicProblem() const;

#if !UE_BUILD_SHIPPING
	// Reel capture: speak a recorded line through the real Tryll STT (Silero VAD + Parakeet),
	// paced in real time like a held SPACE key. The transcript goes to Fud like any voice turn.
	bool IsRecordedVoiceReady() const;
	bool IsSpeakingRecorded() const { return bTalking || bAwaitingRecordedFinal; }
	bool SpeakRecorded(const FString& WavPath);
	FString LastRecordedTranscript;
#endif

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void SetupInputComponent() override;

	UFUNCTION() void HandleTranscript(const FTryllTranscriptUpdate& Update);
	UFUNCTION() void HandleVoiceError(const FTryllError& Error);
	void HandleGameOver(bool bWon);
	void ShowEnding(bool bWon);
	void PlayIntro();
	void BeginAscent();
	UPROPERTY(Transient) TObjectPtr<AActor> AscentCamera;
	FVector AscentOrigin = FVector::ZeroVector;
	float AscentSeconds = 0.f;

	void OnCall();
	void OnHint();
	void OnCam1();
	void OnCam2();
	void OnCam3();
	void OnNextCam();
	void OnPrevCam();
	void OnZoomIn();
	void OnZoomOut();
	void OnTalkPressed();
	void OnTalkReleased();
	void OnFocusChat();
	void OnEscape();

	TSharedPtr<SSMHud> Hud;
	TSharedPtr<SSMPauseMenu> Pause;
	TSharedPtr<SSMCinematicOverlay> MovieOverlay;
	UPROPERTY(Transient) TObjectPtr<USMCinematic> Movie;
	UPROPERTY(Transient) TObjectPtr<ASMSecurityCamera> CurrentCamera;

	bool bTalking = false;
	float MicLevel = 0.f;
#if !UE_BUILD_SHIPPING
	void TickRecordedVoice();
	TSharedPtr<class FTryllVoiceInput> RecordedVoice;
	bool bCreatingRecordedVoice = false;
	bool bAwaitingRecordedFinal = false;
	TArray<int16> RecordedPcm;
	int32 RecordedSent = 0;
	double RecordedStart = 0.0;
#endif
	FString LiveTranscript;
	FString LastVoiceError;
	float Pan = 0.f, Tilt = 0.f, FOV = 88.f;
	FVector2D LastMouse = FVector2D::ZeroVector;
	bool bDragging = false;
};

/** Main menu level controller. */
UCLASS()
class SIMPLEMINDED_API ASMMenuController : public APlayerController
{
	GENERATED_BODY()
public:
	ASMMenuController();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UTryllVoiceInputComponent> Voice;

	bool HasBooth() const { return bHasBooth; }
	void StartNewGame();
	void ContinueGame();
	void OpenFactory();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void SetupInputComponent() override;
	void OnEscape();
	UFUNCTION() void HandleMenuTranscript(const FTryllTranscriptUpdate& Update);

	bool bHasBooth = false;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> MenuMusic;
	TSharedPtr<class SSMMainMenu> Menu;
};

/** Game mode for the main menu map. */
UCLASS()
class SIMPLEMINDED_API ASMMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ASMMenuGameMode();
};
