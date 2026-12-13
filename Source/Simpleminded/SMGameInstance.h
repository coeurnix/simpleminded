// Copyright (c) 2026 Coeurnix. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GameFramework/SaveGame.h"
#include "SMTypes.h"
#include "SMGameInstance.generated.h"

/** The single save slot: settings plus a mid-run checkpoint (saved at each stage and every minute). */
UCLASS()
class SIMPLEMINDED_API USMSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	// Settings
	UPROPERTY() float MasterVolume = 1.f;
	UPROPERTY() float VoiceVolume = 1.f;
	UPROPERTY() bool bSubtitles = true;
	UPROPERTY() bool bSetupDone = false;
	UPROPERTY() bool bSeenIntro = false;
	UPROPERTY() bool bPushToTalk = true;

	// Run in progress
	UPROPERTY() bool bRunInProgress = false;
	UPROPERTY() uint8 Stage = 0;
	UPROPERTY() float TimeRemaining = 1800.f;
	UPROPERTY() FString Memory;
	UPROPERTY() bool bMentionedGranny = false;
	UPROPERTY() bool bEncouraged = false;
	UPROPERTY() bool bFudPersuaded = false;
	UPROPERTY() bool bKitchenUnlocked = false;
	UPROPERTY() bool bShutterOpen = false;
	UPROPERTY() bool bPowerOn = false;
	UPROPERTY() bool bHasKey = false;
	UPROPERTY() bool bAlarmArmed = false;
	UPROPERTY() bool bValveOpen = false;

	// Records
	UPROPERTY() int32 Wins = 0;
	UPROPERTY() int32 Losses = 0;
	UPROPERTY() float BestTimeSeconds = 0.f;
};

/** One model the game needs, and how it's doing. */
struct FSMModelState
{
	FString Name;
	FString Label;
	FString Tip;
	bool bReady = false;
	bool bDownloading = false;
	float Percent = 0.f;
	FString Error;
};

DECLARE_MULTICAST_DELEGATE(FOnSMModelsChanged);

UCLASS()
class SIMPLEMINDED_API USMGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	static USMGameInstance* Get(const UObject* WorldContext);

	USMSaveGame* GetSave();
	void WriteSave();
	void ClearRun();

	// ── Tryll model preparation ─────────────────────────────────────────────
	/** Connects (if needed), lists models, downloads anything missing. Safe to call repeatedly. */
	void PrepareModels();
	bool AreModelsReady() const;
	bool IsTryllConnected() const;
	const TArray<FSMModelState>& GetModelStates() const { return Models; }
	FString GetTryllStatusText() const;
	FOnSMModelsChanged OnModelsChanged;

	/** Absolute path of the hotwords file inside TryllStorage (written at startup). */
	static FString HotwordsRelativePath() { return TEXT("Simpleminded/hotwords.txt"); }

	static const TCHAR* LlmModel;
	static const TCHAR* TtsModel;
	/** The TTS model in use: TtsModel, or a development override (-smtts=pocket|maya). */
	static FString VoiceModel();
	static const TCHAR* SttModel;
	static const TCHAR* VadModel;

	/** "Continue" from the main menu requested. */
	bool bResumeRun = false;
	/** Set by the menu: the factory opens with the intro cinematic playing over it. */
	bool bPlayIntro = false;

	void ApplyVolume();

protected:
	UFUNCTION() void HandleConnectionChanged(bool bConnected);
	UFUNCTION() void HandleSessionReady(bool bSuccess);
	UFUNCTION() void HandleDownloadProgress(const FString& ModelName, int64 Bytes, int64 Total, float Percent);
	UFUNCTION() void HandleDownloadComplete(const FString& ModelName, bool bSuccess, const FString& Error);
	void ListAndDownload();
	void WriteHotwords();
	FSMModelState* FindModel(const FString& Name);

	UPROPERTY(Transient) TObjectPtr<USMSaveGame> Save;
	TArray<FSMModelState> Models;
	bool bListing = false;
	FString LastError;
};
