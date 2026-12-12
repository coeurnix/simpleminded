// Copyright (c) 2026 Coeurnix. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "SMPlayerController.generated.h"

class UTryllVoiceInputComponent;
class ASMSecurityCamera;
class USMMovie;
class SSMHud;
class SSMPauseMenu;
class SSMMovieOverlay;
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
	float GetCameraSwitchFlash() const { return SwitchFlash; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void SetupInputComponent() override;

	UFUNCTION() void HandleTranscript(const FTryllTranscriptUpdate& Update);
	UFUNCTION() void HandleVoiceError(const FTryllError& Error);
	void HandleGameOver(bool bWon);
	void ShowEnding(bool bWon);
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
	TSharedPtr<SSMMovieOverlay> MovieOverlay;
	UPROPERTY(Transient) TObjectPtr<USMMovie> Movie;
	UPROPERTY(Transient) TObjectPtr<ASMSecurityCamera> CurrentCamera;

	bool bTalking = false;
	float MicLevel = 0.f;
	FString LiveTranscript;
	FString LastVoiceError;
	float Pan = 0.f, Tilt = 0.f, FOV = 88.f;
	float SwitchFlash = 0.f;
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
	void PlayIntroThen(TFunction<void()> Then);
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
	TSharedPtr<SSMMovieOverlay> MovieOverlay;
	UPROPERTY(Transient) TObjectPtr<USMMovie> Movie;
};

/** Game mode for the main menu map. */
UCLASS()
class SIMPLEMINDED_API ASMMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ASMMenuGameMode();
};
