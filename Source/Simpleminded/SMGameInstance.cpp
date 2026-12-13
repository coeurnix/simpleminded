// Copyright (c) 2026 Coeurnix. MIT License.

#include "SMGameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "TryllSubsystem.h"
#include "TryllModelInfo.h"
#include "TryllRuntimeSettings.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"

#if PLATFORM_WINDOWS && !WITH_EDITOR
#include "Windows/WindowsHWrapper.h"

// Tryll normally leaves its server alive for other clients. Packaged games
// spawn a private child on a dedicated port. Never claim an external server.
static void BindPackagedServer()
{
	static HANDLE Job = []() -> HANDLE
	{
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION Limits{};
		Limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		HANDLE Handle = CreateJobObjectW(nullptr, nullptr);
		if (Handle && SetInformationJobObject(Handle, JobObjectExtendedLimitInformation, &Limits, sizeof(Limits)))
			return Handle; // Non-inheritable. Windows closes it even on abnormal game exit.
		if (Handle) CloseHandle(Handle);
		return nullptr;
	}();
	if (!Job) return;
	const FString Expected = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Server/tryll_server.exe"));
	for (FPlatformProcess::FProcEnumerator It; It.MoveNext();)
	{
		const auto Info = It.GetCurrent();
		if (Info.GetParentPID() != FPlatformProcess::GetCurrentProcessId()) continue;
		if (!FPaths::IsSamePath(Info.GetFullPath(), Expected)) continue;
		HANDLE Child = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, false, Info.GetPID());
		if (!Child) continue;
		BOOL Bound = false;
		if (IsProcessInJob(Child, Job, &Bound) && !Bound && !AssignProcessToJobObject(Job, Child))
			UE_LOG(LogSimpleminded, Warning, TEXT("Could not bind the Tryll child to the game (%u)"), (uint32)GetLastError());
		CloseHandle(Child);
	}
}
#else
static void BindPackagedServer() {}
#endif

const TCHAR* USMGameInstance::LlmModel = TEXT("Qwen3.5 9B Abliterated (Q4_K_M)");
const TCHAR* USMGameInstance::TtsModel = TEXT("Pocket TTS (int8)");
const TCHAR* USMGameInstance::SttModel = TEXT("Parakeet TDT 0.6B v3 (int8)");
const TCHAR* USMGameInstance::VadModel = TEXT("Silero VAD");

static const TCHAR* GSlot = TEXT("Simpleminded");

FString USMGameInstance::VoiceModel()
{
	FString Pick;
	if (FParse::Value(FCommandLine::Get(), TEXT("smtts="), Pick))
	{
		if (Pick.StartsWith(TEXT("maya"))) return TEXT("Maya1 3B (i1-Q4_K_M)");
		if (Pick.StartsWith(TEXT("pocket"))) return TEXT("Pocket TTS (int8)");
		if (Pick.StartsWith(TEXT("qwen"))) return TEXT("Qwen3-TTS 12Hz 1.7B Base (Q4_K_M)");
	}
	return TtsModel;
}

void USMGameInstance::Init()
{
	Super::Init();
	BindPackagedServer();
	auto Add = [this](const TCHAR* Name, const TCHAR* Label, const TCHAR* Tip)
	{
		FSMModelState M;
		M.Name = Name;
		M.Label = Label;
		M.Tip = Tip;
		Models.Add(M);
	};
	Add(LlmModel, TEXT("LLM"), TEXT("Large language model: Fud's brain. Qwen 3.5 9B (abliterated, Q4_K_M) decides what Fud says, running on your GPU."));
	Add(*VoiceModel(), TEXT("TTS"), TEXT("Text to speech: Fud's voice. Pocket TTS speaks each line as it is written."));
	Add(SttModel, TEXT("STT"), TEXT("Speech to text: your ears on the line. Parakeet TDT turns your microphone into words for Fud."));
	Add(TEXT("All-MiniLM-L6-v2 (Q4_K_M)"), TEXT("SLM"), TEXT("Small language model: all-MiniLM-L6-v2 embeddings match what you ask to the things Fud knows how to do."));
	Add(VadModel, TEXT("VAD"), TEXT("Voice activity detection: Silero VAD hears when you start and stop talking."));

	WriteHotwords();
	GetSave();
	ApplyVolume();

	if (UTryllSubsystem* T = GetSubsystem<UTryllSubsystem>())
	{
		T->OnConnectionChanged.AddDynamic(this, &USMGameInstance::HandleConnectionChanged);
		T->OnCreateSessionComplete.AddDynamic(this, &USMGameInstance::HandleSessionReady);
		T->OnDownloadProgress.AddDynamic(this, &USMGameInstance::HandleDownloadProgress);
		T->OnDownloadComplete.AddDynamic(this, &USMGameInstance::HandleDownloadComplete);
	}
	PrepareModels();
}

void USMGameInstance::Shutdown()
{
	WriteSave();
	Super::Shutdown();
}

USMGameInstance* USMGameInstance::Get(const UObject* WorldContext)
{
	return Cast<USMGameInstance>(UGameplayStatics::GetGameInstance(WorldContext));
}

USMSaveGame* USMGameInstance::GetSave()
{
	if (!Save)
	{
		if (UGameplayStatics::DoesSaveGameExist(GSlot, 0))
		{
			Save = Cast<USMSaveGame>(UGameplayStatics::LoadGameFromSlot(GSlot, 0));
		}
		if (!Save)
		{
			Save = Cast<USMSaveGame>(UGameplayStatics::CreateSaveGameObject(USMSaveGame::StaticClass()));
		}
	}
	return Save;
}

void USMGameInstance::WriteSave()
{
	// Automated runs enter stages and clear progress just like a new game.
	if (FParse::Param(FCommandLine::Get(), TEXT("smpreview")) ||
		FParse::Param(FCommandLine::Get(), TEXT("smbench")) ||
		FParse::Param(FCommandLine::Get(), TEXT("smtest")) ||
		FParse::Param(FCommandLine::Get(), TEXT("smphases")) ||
		FParse::Param(FCommandLine::Get(), TEXT("smtour"))) return;
	if (Save) UGameplayStatics::SaveGameToSlot(Save, GSlot, 0);
}

void USMGameInstance::ClearRun()
{
	USMSaveGame* S = GetSave();
	S->bRunInProgress = false;
	S->Stage = 0;
	S->TimeRemaining = 1800.f;
	S->Memory.Reset();
	S->bMentionedGranny = S->bEncouraged = S->bFudPersuaded = false;
	S->bKitchenUnlocked = S->bShutterOpen = false;
	S->bPowerOn = S->bHasKey = S->bAlarmArmed = S->bValveOpen = false;
	WriteSave();
}

void USMGameInstance::ApplyVolume()
{
	if (GEngine)
	{
		if (FAudioDeviceHandle Dev = GEngine->GetMainAudioDevice())
		{
			Dev->SetTransientPrimaryVolume(GetSave()->MasterVolume);
		}
	}
}

void USMGameInstance::WriteHotwords()
{
	if (FPlatformProperties::RequiresCookedData()) return;
	const UTryllRuntimeSettings* RS = GetDefault<UTryllRuntimeSettings>();
	FString Root = RS ? RS->StorageDataFolder : FString(TEXT("TryllStorage"));
	if (FPaths::IsRelative(Root)) Root = FPaths::Combine(FPaths::ProjectDir(), Root);
	IFileManager::Get().MakeDirectory(*(Root / TEXT("Simpleminded/voices/fud")), true);
	const FString File = FPaths::Combine(Root, HotwordsRelativePath());
	FFileHelper::SaveStringToFile(SMGameData::Hotwords(), *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	// Fud's voice reference clips ship in Content/Voices (staged as loose files); Pocket TTS reads them from storage.
	IFileManager& FM = IFileManager::Get();
	const FString SrcDir = FPaths::ProjectContentDir() / TEXT("Voices/fud");
	const FString DstDir = FPaths::Combine(Root, TEXT("Simpleminded/voices/fud"));
	TArray<FString> Clips;
	FM.FindFiles(Clips, *(SrcDir / TEXT("*.wav")), true, false);
	for (const FString& Clip : Clips)
	{
		const FString Dst = DstDir / Clip;
		if (FM.FileSize(*Dst) != FM.FileSize(*(SrcDir / Clip))) FM.Copy(*Dst, *(SrcDir / Clip), true, true);
	}
}

FSMModelState* USMGameInstance::FindModel(const FString& Name)
{
	return Models.FindByPredicate([&](const FSMModelState& M) { return M.Name == Name; });
}

bool USMGameInstance::IsTryllConnected() const
{
	const UTryllSubsystem* T = GetSubsystem<UTryllSubsystem>();
	return T && T->IsConnected() && T->IsSessionReady();
}

bool USMGameInstance::AreModelsReady() const
{
	for (const FSMModelState& M : Models) if (!M.bReady) return false;
	return IsTryllConnected();
}

FString USMGameInstance::GetTryllStatusText() const
{
	if (!IsTryllConnected())
	{
		return LastError.IsEmpty() ? FString(TEXT("Starting the Tryll Engine...")) : LastError;
	}
	return AreModelsReady() ? FString(TEXT("All models ready.")) : FString(TEXT("Preparing models..."));
}

void USMGameInstance::PrepareModels()
{
	UTryllSubsystem* T = GetSubsystem<UTryllSubsystem>();
	if (!T) { LastError = TEXT("Tryll plugin not available."); return; }
	if (!T->IsConnected())
	{
		T->Connect();
		return; // continues in HandleSessionReady
	}
	if (T->IsSessionReady()) ListAndDownload();
}

void USMGameInstance::HandleConnectionChanged(bool bConnected)
{
	if (bConnected) BindPackagedServer();
	if (!bConnected)
	{
		LastError = TEXT("Lost connection to the Tryll Engine; reconnecting...");
		OnModelsChanged.Broadcast();
	}
}

void USMGameInstance::HandleSessionReady(bool bSuccess)
{
	if (!bSuccess)
	{
		LastError = TEXT("Tryll session failed to start.");
		OnModelsChanged.Broadcast();
		return;
	}
	LastError.Reset();
	ListAndDownload();
}

void USMGameInstance::ListAndDownload()
{
	UTryllSubsystem* T = GetSubsystem<UTryllSubsystem>();
	if (!T || bListing) return;
	bListing = true;
	TWeakObjectPtr<USMGameInstance> WeakThis(this);
	T->RequestListModels([WeakThis](TArray<FTryllModelInfo> List, FTryllError Err)
	{
		USMGameInstance* Self = WeakThis.Get();
		if (!Self) return;
		Self->bListing = false;
		UTryllSubsystem* T2 = Self->GetSubsystem<UTryllSubsystem>();
		for (FSMModelState& M : Self->Models)
		{
			const FTryllModelInfo* Info = List.FindByPredicate([&](const FTryllModelInfo& I) { return I.Name == M.Name; });
			if (!Info)
			{
				M.Error = TEXT("Not in the model catalog.");
				continue;
			}
			switch (Info->Status)
			{
			case ETryllModelStatus::Local:
			case ETryllModelStatus::Loaded:
			case ETryllModelStatus::Downloaded:
				M.bReady = true;
				M.bDownloading = false;
				M.Percent = 100.f;
				M.Error.Reset();
				break;
			case ETryllModelStatus::Downloading:
				M.bDownloading = true;
				break;
			default:
				if (!M.bDownloading && T2)
				{
					UE_LOG(LogSimpleminded, Log, TEXT("Downloading model %s"), *M.Name);
					M.bDownloading = true;
					M.Error.Reset();
					T2->RequestDownloadModel(M.Name);
				}
				break;
			}
		}
		Self->OnModelsChanged.Broadcast();
	});
}

void USMGameInstance::HandleDownloadProgress(const FString& ModelName, int64 Bytes, int64 Total, float Percent)
{
	if (FSMModelState* M = FindModel(ModelName))
	{
		M->bDownloading = true;
		M->Percent = Percent;
		OnModelsChanged.Broadcast();
	}
}

void USMGameInstance::HandleDownloadComplete(const FString& ModelName, bool bSuccess, const FString& Error)
{
	if (FSMModelState* M = FindModel(ModelName))
	{
		M->bDownloading = false;
		M->bReady = bSuccess;
		M->Percent = bSuccess ? 100.f : M->Percent;
		M->Error = bSuccess ? FString() : Error;
		OnModelsChanged.Broadcast();
	}
}
