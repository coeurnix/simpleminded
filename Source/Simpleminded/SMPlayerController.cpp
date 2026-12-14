// Copyright (c) 2026 Coeurnix. MIT License.

#include "SMPlayerController.h"
#include "SMFactoryGameMode.h"
#include "SMGameInstance.h"
#include "SMInteractable.h"
#include "SMUI.h"
#include "FudCharacter.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "UnrealClient.h"
#include "Components/InputComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/SWeakWidget.h"
#include "TryllVoiceInputComponent.h"
#include "TryllVoiceInput.h"
#include "TryllError.h"
#include "TryllSubsystem.h"
#include "Misc/FileHelper.h"
#include "TryllRuntimeSettings.h"

FString GSMMenuTranscript;

namespace
{
	void PreviewShots(APlayerController* PC, const TCHAR* Prefix, std::initializer_list<float> Times)
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("smpreview"))) return;
		float Last = 0.f;
		for (float At : Times)
		{
			Last = At;
			FTimerHandle Shot;
			const FString Path = FPaths::ProjectSavedDir() / TEXT("Screenshots") / FString::Printf(TEXT("%s_%02d.png"), Prefix, int32(At));
			PC->GetWorldTimerManager().SetTimer(Shot, FTimerDelegate::CreateWeakLambda(PC, [Path]()
			{
				FScreenshotRequest::RequestScreenshot(Path, true, false);
			}), At, false);
		}
		FTimerHandle End;
		PC->GetWorldTimerManager().SetTimer(End, FTimerDelegate::CreateWeakLambda(PC, []()
		{
			FGenericPlatformMisc::RequestExit(false);
		}), Last + 1.f, false);
	}

	AActor* StoryCamera(UWorld* World, FName Tag)
	{
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsOfClassWithTag(World, ACameraActor::StaticClass(), Tag, Found);
		return Found.IsEmpty() ? nullptr : Found[0];
	}

	const TCHAR* GMenuMap = TEXT("/Game/Maps/L_MainMenu");
	const TCHAR* GFactoryMap = TEXT("/Game/Maps/L_Factory");

	void ConfigureVoice(UTryllVoiceInputComponent* V)
	{
		V->ModelName = FTryllModelName(USMGameInstance::SttModel);
		V->TargetAgent = nullptr;          // transcribe-only: the game routes the words
		V->bAutoFinishOnSilence = false;   // push-to-talk
		V->MaxUtteranceMs = 30000;
		V->HotwordsStoragePath.Path = USMGameInstance::HotwordsRelativePath();
		V->HotwordsScore = 1.0f;     // stronger boosts make the recognizer hear hotwords in silence
		V->bCreateOnConnect = true;
	}

	/**
	 * Cleans recognizer artifacts: a word stuttered three or more times ("Grubb Grubb Grubb") is
	 * noise from boosted vocabulary, and a leading run of it is dropped entirely.
	 */
	FString CleanTranscript(const FString& In)
	{
		TArray<FString> Words;
		In.ParseIntoArrayWS(Words);
		auto Key = [](const FString& W)
		{
			FString K = W.ToLower();
			while (K.Len() && FString(TEXT(".,!?;:")).Contains(K.Right(1))) K.LeftChopInline(1);
			return K;
		};
		TArray<FString> Out;
		for (int32 i = 0; i < Words.Num();)
		{
			int32 Run = 1;
			while (i + Run < Words.Num() && Key(Words[i + Run]) == Key(Words[i])) ++Run;
			const bool bStutter = Run >= 3 || (Run == 2 && Key(Words[i]) != TEXT("no") && Key(Words[i]) != TEXT("very"));
			// A stutter in the first words is noise, along with anything before it ("Mister Grubb Grubb").
			if (bStutter && i <= 2) Out.Reset();
			else Out.Add(Words[i]);
			i += Run;
		}
		return FString::Join(Out, TEXT(" "));
	}

	void AddToViewport(UGameViewportClient* VP, TSharedRef<SWidget> W, int32 Z)
	{
		if (VP) VP->AddViewportWidgetContent(W, Z);
	}
	void RemoveFromViewport(UGameViewportClient* VP, TSharedPtr<SWidget> W)
	{
		if (VP && W.IsValid()) VP->RemoveViewportWidgetContent(W.ToSharedRef());
	}

	/** Lines shown over the intro. Times are seconds into the soundtrack. */
	void IntroLines(TArray<FSMSubtitle>& Lines, TArray<float>& Times)
	{
		auto L = [&](float T, const TCHAR* Who, const TCHAR* Text)
		{
			FSMSubtitle S; S.Speaker = Who; S.Text = Text; S.Color = FLinearColor(1.f, 0.5f, 0.4f);
			Lines.Add(S); Times.Add(T);
		};
		L(0.f, TEXT(""), TEXT(""));
		L(11.f, TEXT("THE OVERSEER"), TEXT("Four hundred and twelve years in Hell. Want out? Save Fud, and you're free."));
		L(19.f, TEXT("THE OVERSEER"), TEXT("Fud slipped away from a candy factory tour. He ate a whole bin of stale candy and fell asleep."));
		L(28.f, TEXT("THE OVERSEER"), TEXT("He woke up after closing. The doors lock from outside. In thirty minutes, the owner will burn the factory for insurance money. Fud has no idea."));
		L(40.f, TEXT("THE OVERSEER"), TEXT("Watch the cameras. Call each room. Guide him to Control. Restore the alarm and sprinklers so the firemen can get him out."));
	}

	/** Lines shown over the ending movies. Times are seconds into the clip. */
	void EndingLines(bool bWon, TArray<FSMSubtitle>& Lines, TArray<float>& Times)
	{
		auto L = [&](float T, const TCHAR* Who, const TCHAR* Text, FLinearColor C)
		{
			FSMSubtitle S; S.Speaker = Who; S.Text = Text; S.Color = C;
			Lines.Add(S); Times.Add(T);
		};
		const FLinearColor Demon(1.f, 0.45f, 0.35f), Sys(0.85f, 0.85f, 0.85f);
		if (bWon)
		{
			L(0.5f, TEXT(""), TEXT("12:12 AM. Mr. Grubb strikes a match."), Sys);
			L(9.f, TEXT(""), TEXT("The alarm wails. The sprinklers roar."), Sys);
			L(17.f, TEXT(""), TEXT("Fud is carried out, wrapped in a blanket, waving at everyone."), Sys);
			L(25.f, TEXT("THE OVERSEER"), TEXT("He waved at your camera. Did you see? He knew you'd still be watching."), Demon);
			L(32.f, TEXT("THE OVERSEER"), TEXT("Fud's safe. You're free. Turn around."), Demon);
		}
		else
		{
			L(0.5f, TEXT(""), TEXT("12:12 AM. Mr. Grubb strikes a match."), Sys);
			L(9.f, TEXT(""), TEXT("The Sugarbelle Candy Co. burns until dawn."), Sys);
			L(17.f, TEXT("THE OVERSEER"), TEXT("He waited for your call until the line went dead."), Demon);
			L(24.f, TEXT("THE OVERSEER"), TEXT("Another thousand years. There's your glass."), Demon);
		}
	}
}

// ── Factory controller ────────────────────────────────────────────────────────

ASMPlayerController::ASMPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	bShowMouseCursor = true;
	Voice = CreateDefaultSubobject<UTryllVoiceInputComponent>(TEXT("GhostVoice"));
	ConfigureVoice(Voice);
}

void ASMPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;

	Voice->OnTranscriptUpdate.AddDynamic(this, &ASMPlayerController::HandleTranscript);
	Voice->OnErrorDetailed.AddDynamic(this, &ASMPlayerController::HandleVoiceError);

	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);

	Movie = NewObject<USMCinematic>(this);

	if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>())
	{
		GM->OnGameOver.AddUObject(this, &ASMPlayerController::HandleGameOver);
		if (GM->GetActiveCamera()) ViewCamera(GM->GetActiveCamera());
	}
	if (UGameViewportClient* VP = GetWorld()->GetGameViewport())
	{
		SAssignNew(Hud, SSMHud).Owner(this);
		AddToViewport(VP, Hud.ToSharedRef(), 10);
		// The intro plays over the factory itself, so the level, textures and Fud's brain warm up behind it.
		USMGameInstance* GI = USMGameInstance::Get(this);
		const bool bIntroPreview = FParse::Param(FCommandLine::Get(), TEXT("smpreview")) && FParse::Param(FCommandLine::Get(), TEXT("smintro"));
		if ((GI && GI->bPlayIntro) || bIntroPreview)
		{
			if (GI) GI->bPlayIntro = false;
			PlayIntro();
			if (bIntroPreview) PreviewShots(this, TEXT("intro"), {3.f, 13.f, 21.f, 33.f, 44.f, 52.f});
		}
		else if (FParse::Param(FCommandLine::Get(), TEXT("smpreview")))
		{
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (FParse::Param(FCommandLine::Get(), TEXT("smwin")) || FParse::Param(FCommandLine::Get(), TEXT("smloss")))
				{
					const bool bWin = FParse::Param(FCommandLine::Get(), TEXT("smwin"));
					ShowEnding(bWin);
					if (bWin) PreviewShots(this, TEXT("win"), {3.f, 11.f, 21.f, 30.f, 44.f});
					else PreviewShots(this, TEXT("loss"), {4.f, 13.f, 19.f, 27.f});
					return;
				}
				RemoveFromViewport(GetWorld()->GetGameViewport(), Hud);
				BeginAscent();
				PreviewShots(this, TEXT("ascent"), {1.f, 5.f, 13.f, 19.f});
			}), 4.f, false);
		}
	}
}

void ASMPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameViewportClient* VP = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		RemoveFromViewport(VP, Hud);
		RemoveFromViewport(VP, Pause);
		RemoveFromViewport(VP, MovieOverlay);
	}
	Super::EndPlay(Reason);
}

void ASMPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::C, IE_Pressed, this, &ASMPlayerController::OnCall);
	InputComponent->BindKey(EKeys::H, IE_Pressed, this, &ASMPlayerController::OnHint);
	InputComponent->BindKey(EKeys::One, IE_Pressed, this, &ASMPlayerController::OnCam1);
	InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ASMPlayerController::OnCam2);
	InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ASMPlayerController::OnCam3);
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ASMPlayerController::OnNextCam);
	InputComponent->BindKey(EKeys::Right, IE_Pressed, this, &ASMPlayerController::OnNextCam);
	InputComponent->BindKey(EKeys::Left, IE_Pressed, this, &ASMPlayerController::OnPrevCam);
	InputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ASMPlayerController::OnZoomIn);
	InputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ASMPlayerController::OnZoomOut);
	InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ASMPlayerController::OnTalkPressed);
	InputComponent->BindKey(EKeys::SpaceBar, IE_Released, this, &ASMPlayerController::OnTalkReleased);
	// Holding the left mouse button on the camera picture works like holding SPACE.
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ASMPlayerController::OnTalkPressed);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &ASMPlayerController::OnTalkReleased);
	InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ASMPlayerController::OnFocusChat);
	FInputKeyBinding& Esc = InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASMPlayerController::OnEscape);
	Esc.bExecuteWhenPaused = true;
}

void ASMPlayerController::ViewCamera(ASMSecurityCamera* Camera)
{
	if (!Camera || AscentCamera || MovieOverlay.IsValid()) return;
	if (CurrentCamera != Camera)
	{
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_CamSwitch.SFX_CamSwitch"))) UGameplayStatics::PlaySound2D(this, S, 0.5f);
		if (CurrentCamera) CurrentCamera->ResetView();
	}
	CurrentCamera = Camera;
	Pan = Tilt = 0.f;
	FOV = Camera->DefaultFOV;
	SetViewTarget(Camera);
}

FString ASMPlayerController::GetMicProblem() const
{
	#if !UE_BUILD_SHIPPING
	// The automated caller supplies text directly. No microphone is used.
	if (FParse::Param(FCommandLine::Get(), TEXT("smrecord")) && FParse::Param(FCommandLine::Get(), TEXT("smtest"))) return FString();
#endif
	if (!LastVoiceError.IsEmpty()) return LastVoiceError;
	if (Voice && Voice->IsMicrophoneUnavailable()) return TEXT("(No microphone found. Press ENTER to type instead.)");
	return FString();
}

void ASMPlayerController::BeginTalk()
{
	ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>();
	if (bTalking || !GM || !GM->CanTalk() || !Voice) return;
	if (GM->GetFud() && GM->GetFud()->IsBusyTalking()) GM->GetFud()->InterruptSpeech(); // barge-in
	bTalking = true;
	LiveTranscript.Reset();
	LastVoiceError.Reset();
	Voice->BeginUtterance(nullptr);
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_MicOn.SFX_MicOn"))) UGameplayStatics::PlaySound2D(this, S, 0.4f);
}

void ASMPlayerController::EndTalk()
{
	if (!bTalking) return;
	bTalking = false;
	if (Voice) Voice->EndUtterance();
}

void ASMPlayerController::HandleTranscript(const FTryllTranscriptUpdate& Update)
{
	if (Update.Kind == ETryllTranscriptUpdateKind::UtteranceFinal)
	{
		LiveTranscript.Reset();
		const FString Clean = CleanTranscript(Update.Text);
		if (Clean != Update.Text) UE_LOG(LogSimpleminded, Log, TEXT("[STT] cleaned \"%s\" -> \"%s\""), *Update.Text, *Clean);
		SubmitText(Clean);
	}
	else if (!Update.Text.IsEmpty())
	{
		LiveTranscript = CleanTranscript(Update.Text);
	}
}

void ASMPlayerController::HandleVoiceError(const FTryllError& Error)
{
	bTalking = false;
	// Players see a short status; the details go to the log.
	const bool bMissingModel = Error.Message.Contains(TEXT("not found")) || Error.Message.Contains(TEXT("download"), ESearchCase::IgnoreCase);
	LastVoiceError = bMissingModel
		? FString(TEXT("Voice model still downloading - press ENTER to type to Fud"))
		: FString(TEXT("Microphone unavailable - press ENTER to type to Fud"));
	UE_LOG(LogSimpleminded, Warning, TEXT("Voice input error: %s"), *Error.Message);
}

void ASMPlayerController::SubmitText(const FString& Text)
{
	if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>()) GM->SayToFud(Text);
}

#if !UE_BUILD_SHIPPING
// ── Recorded caller (reel capture) ─────────────────────────────────────────────

bool ASMPlayerController::IsRecordedVoiceReady() const
{
	return RecordedVoice.IsValid() && RecordedVoice->IsValid();
}

void ASMPlayerController::TickRecordedVoice()
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("smreel"))) return;
	UTryllSubsystem* Tryll = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTryllSubsystem>() : nullptr;
	if (!RecordedVoice.IsValid() && !bCreatingRecordedVoice && Tryll && Tryll->IsSessionReady())
	{
		// Same STT model and vocabulary as the player's microphone, declared at the files' 16 kHz.
		FTryllVoiceInputConfig Config;
		Config.ModelName = USMGameInstance::SttModel;
		Config.InputFormat.SampleRate = 16000;
		Config.HotwordsStoragePath = UTryllRuntimeSettings::NormalizeStorageRelativePath(USMGameInstance::HotwordsRelativePath());
		Config.HotwordsScore = 1.0f;
		bCreatingRecordedVoice = true;
		TWeakObjectPtr<ASMPlayerController> Weak(this);
		Tryll->RequestCreateVoiceInput(Config, [Weak](TSharedPtr<FTryllVoiceInput> NewVoice, FTryllError Error)
		{
			if (!Weak.IsValid()) return;
			Weak->bCreatingRecordedVoice = false;
			if (!Error.IsOk() || !NewVoice.IsValid())
			{
				UE_LOG(LogTemp, Warning, TEXT("[Reel] recorded voice input failed: %s"), *Error.Message);
				return;
			}
			Weak->RecordedVoice = NewVoice;
			NewVoice->SetOnTranscriptUpdate([Weak](const FTryllTranscriptUpdate& Update)
			{
				if (!Weak.IsValid()) return;
				if (Update.Kind == ETryllTranscriptUpdateKind::UtteranceFinal)
				{
					Weak->bAwaitingRecordedFinal = false;
					Weak->LastRecordedTranscript = Update.Text;
					UE_LOG(LogTemp, Log, TEXT("[Reel] heard \"%s\""), *Update.Text);
				}
				Weak->HandleTranscript(Update);
			});
			NewVoice->SetOnError([Weak](const FTryllError& Err)
			{
				UE_LOG(LogTemp, Warning, TEXT("[Reel] recorded voice error: %s"), *Err.Message);
				if (Weak.IsValid()) { Weak->bTalking = false; Weak->bAwaitingRecordedFinal = false; }
			});
			UE_LOG(LogTemp, Log, TEXT("[Reel] recorded voice input ready"));
		});
	}
	if (!bTalking || RecordedPcm.Num() == 0 || !RecordedVoice.IsValid()) return;
	// Stream what a microphone would have delivered by now, then release the talk key.
	const int32 Due = FMath::Min(RecordedPcm.Num(), FMath::FloorToInt32((FPlatformTime::Seconds() - RecordedStart) * 16000.0));
	if (Due > RecordedSent)
	{
		RecordedVoice->SendAudioBuffer(RecordedPcm.GetData() + RecordedSent, Due - RecordedSent);
		float Peak = 0.f;
		for (int32 i = RecordedSent; i < Due; ++i) Peak = FMath::Max(Peak, FMath::Abs(RecordedPcm[i] / 32768.f));
		MicLevel = Peak;
		RecordedSent = Due;
	}
	if (RecordedSent >= RecordedPcm.Num())
	{
		bTalking = false;
		MicLevel = 0.f;
		RecordedPcm.Reset();
		RecordedVoice->EndUtterance();
	}
}

bool ASMPlayerController::SpeakRecorded(const FString& WavPath)
{
	ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>();
	if (bTalking || bAwaitingRecordedFinal || !IsRecordedVoiceReady() || !GM || !GM->CanTalk()) return false;
	// 16-bit mono 16 kHz WAV, as reel.py writes it; find the data chunk.
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *WavPath) || Bytes.Num() < 44) { UE_LOG(LogTemp, Warning, TEXT("[Reel] missing %s"), *WavPath); return false; }
	int32 At = 12;
	while (At + 8 <= Bytes.Num())
	{
		const int32 Size = Bytes[At + 4] | (Bytes[At + 5] << 8) | (Bytes[At + 6] << 16) | (Bytes[At + 7] << 24);
		if (FMemory::Memcmp(&Bytes[At], "data", 4) == 0)
		{
			const int32 Count = FMath::Min(Size, Bytes.Num() - At - 8) / 2;
			RecordedPcm.SetNumUninitialized(Count);
			FMemory::Memcpy(RecordedPcm.GetData(), &Bytes[At + 8], Count * 2);
			break;
		}
		At += 8 + Size + (Size & 1);
	}
	if (RecordedPcm.Num() == 0) return false;
	if (GM->GetFud() && GM->GetFud()->IsBusyTalking()) GM->GetFud()->InterruptSpeech();
	FTryllUtteranceOptions Opts;
	Opts.bAutoFinishOnSilence = false;   // push-to-talk, like the player's SPACE key
	Opts.MaxUtteranceMs = 30000;
	RecordedVoice->BeginUtterance(Opts, [](const FTryllError& Error)
	{
		if (!Error.IsOk()) UE_LOG(LogTemp, Warning, TEXT("[Reel] begin utterance: %s"), *Error.Message);
	});
	bTalking = true;
	bAwaitingRecordedFinal = true;
	LiveTranscript.Reset();
	RecordedSent = 0;
	RecordedStart = FPlatformTime::Seconds();
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_MicOn.SFX_MicOn"))) UGameplayStatics::PlaySound2D(this, S, 0.4f);
	return true;
}
#endif

void ASMPlayerController::OnCall()
{
	if (Hud.IsValid() && Hud->IsChatFocused()) return;
	if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>())
	{
		if (GM->GetCallState() == ESMCallState::Idle) GM->PlaceCall(); else GM->HangUpCall();
	}
}

void ASMPlayerController::OnHint() { if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>()) GM->ReplayHint(); }
void ASMPlayerController::OnCam1() { if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>()) GM->SelectCamera(0); }
void ASMPlayerController::OnCam2() { if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>()) if (GM->GetStageCameras().Num() > 1) GM->SelectCamera(1); }
void ASMPlayerController::OnCam3() { if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>()) if (GM->GetStageCameras().Num() > 2) GM->SelectCamera(2); }
void ASMPlayerController::OnNextCam() { if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>()) GM->CycleCamera(1); }
void ASMPlayerController::OnPrevCam() { if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>()) GM->CycleCamera(-1); }
void ASMPlayerController::OnZoomIn() { FOV = FMath::Max(FOV * 0.85f, CurrentCamera ? CurrentCamera->MinFOV : 18.f); }
void ASMPlayerController::OnZoomOut() { FOV = FMath::Min(FOV / 0.85f, CurrentCamera ? CurrentCamera->DefaultFOV : 88.f); }
void ASMPlayerController::OnTalkPressed() { if (!(Hud.IsValid() && Hud->IsChatFocused())) BeginTalk(); }
void ASMPlayerController::OnTalkReleased() { EndTalk(); }
void ASMPlayerController::OnFocusChat() { if (Hud.IsValid()) Hud->FocusChat(); }
void ASMPlayerController::OnEscape()
{
	if (AscentCamera) QuitToMenu();
	else if (!MovieOverlay.IsValid()) TogglePause();
}

void ASMPlayerController::TogglePause()
{
	UGameViewportClient* VP = GetWorld()->GetGameViewport();
	if (Pause.IsValid())
	{
		RemoveFromViewport(VP, Pause);
		Pause.Reset();
		SetPause(false);
		return;
	}
	EndTalk();
	SAssignNew(Pause, SSMPauseMenu).Owner(this);
	AddToViewport(VP, Pause.ToSharedRef(), 50);
	SetPause(true);
}

void ASMPlayerController::QuitToMenu()
{
	if (USMGameInstance* GI = USMGameInstance::Get(this)) GI->WriteSave();
	SetPause(false);
	UGameplayStatics::OpenLevel(this, FName(GMenuMap));
}

void ASMPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
#if !UE_BUILD_SHIPPING
	TickRecordedVoice();
#endif
	if (AscentCamera)
	{
		const float Prev = AscentSeconds;
		AscentSeconds += DeltaSeconds;
		const float Turn = FMath::SmoothStep(1.4f, 4.8f, AscentSeconds);
		const float Walk = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp((AscentSeconds - 5.4f) / 16.f, 0.f, 1.f), 1.3f);
		const float Forward = 2170.f * Walk;
		const float Height = FMath::Max(0.f, Forward - 250.f) * (1080.f / 1920.f);
		const float Bob = 2.f * FMath::Sin(Forward * PI / 32.f) * FMath::Sin(Walk * PI);
		const float Pitch = -22.f + 24.f * Turn + 17.f * FMath::SmoothStep(5.4f, 9.f, AscentSeconds);
		AscentCamera->SetActorLocationAndRotation(AscentOrigin + FVector(0, Forward, Height + Bob),
			FRotator(Pitch, -90.f + 180.f * Turn, 0.f));
		if (Prev < 17.f && AscentSeconds >= 17.f)
			PlayerCameraManager->StartCameraFade(0.f, 1.f, 4.f, FLinearColor::White, false, true);
		if (AscentSeconds >= 22.f)
		{
			AscentCamera = nullptr;
			QuitToMenu();
		}
		return;
	}

	// Right-mouse drag pans/tilts the camera within its limits.
	if (CurrentCamera)
	{
		float MX, MY;
		if (GetMousePosition(MX, MY))
		{
			const FVector2D M(MX, MY);
			if (IsInputKeyDown(EKeys::RightMouseButton))
			{
				if (bDragging)
				{
					const FVector2D D = M - LastMouse;
					const float Scale = FOV / CurrentCamera->DefaultFOV;
					Pan = FMath::Clamp(Pan + D.X * 0.08f * Scale, -CurrentCamera->PanLimit, CurrentCamera->PanLimit);
					Tilt = FMath::Clamp(Tilt - D.Y * 0.08f * Scale, -CurrentCamera->TiltLimit, CurrentCamera->TiltLimit);
				}
				bDragging = true;
			}
			else
			{
				bDragging = false;
			}
			LastMouse = M;
		}
		// Keyboard pan as well.
		const float KS = 30.f * DeltaSeconds * (FOV / CurrentCamera->DefaultFOV);
		if (!(Hud.IsValid() && Hud->IsChatFocused()))
		{
			if (IsInputKeyDown(EKeys::A)) Pan = FMath::Max(Pan - KS, -CurrentCamera->PanLimit);
			if (IsInputKeyDown(EKeys::D)) Pan = FMath::Min(Pan + KS, CurrentCamera->PanLimit);
			if (IsInputKeyDown(EKeys::W)) Tilt = FMath::Min(Tilt + KS, CurrentCamera->TiltLimit);
			if (IsInputKeyDown(EKeys::S)) Tilt = FMath::Max(Tilt - KS, -CurrentCamera->TiltLimit);
		}
		CurrentCamera->ApplyPanTilt(Pan, Tilt, FMath::FInterpTo(CurrentCamera->Camera->FieldOfView, FOV, DeltaSeconds, 10.f));
	}
}

void ASMPlayerController::HandleGameOver(bool bWon)
{
	EndTalk();
	// Give the last line a beat, then roll the ending.
	FTimerHandle H;
	GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, bWon]() { ShowEnding(bWon); }), bWon ? 1.0f : 2.0f, false);
	if (!bWon)
	{
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_FireWhoosh.SFX_FireWhoosh"))) UGameplayStatics::PlaySound2D(this, S);
	}
}

void ASMPlayerController::ShowEnding(bool bWon)
{
	UGameViewportClient* VP = GetWorld()->GetGameViewport();
	RemoveFromViewport(VP, Hud);
	TArray<FSMSubtitle> Lines;
	TArray<float> Times;
	EndingLines(bWon, Lines, Times);
	Movie->Play(this, bWon ? TEXT("Ending_Win") : TEXT("Ending_Lose"), Times.Num() ? Times.Last() + 7.f : 10.f);
	TWeakObjectPtr<ASMPlayerController> Weak(this);
	SAssignNew(MovieOverlay, SSMCinematicOverlay)
		.Movie(Movie)
		.Lines(Lines)
		.LineTimes(Times)
		.OnFinished(FSimpleDelegate::CreateLambda([Weak, bWon]()
		{
			if (!Weak.IsValid()) return;
			if (bWon) Weak->BeginAscent();
			else Weak->QuitToMenu();
		}));
	AddToViewport(VP, MovieOverlay.ToSharedRef(), 100);
	FSlateApplication::Get().SetKeyboardFocus(MovieOverlay, EFocusCause::SetDirectly);
}

void ASMPlayerController::PlayIntro()
{
	UGameViewportClient* VP = GetWorld()->GetGameViewport();
	ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>();
	if (GM) GM->SetIntroPlaying(true);
	TArray<FSMSubtitle> Lines;
	TArray<float> Times;
	IntroLines(Lines, Times);
	Movie->Play(this, TEXT("Intro"), Times.Last() + 9.f);
	TWeakObjectPtr<ASMPlayerController> Weak(this);
	SAssignNew(MovieOverlay, SSMCinematicOverlay)
		.Movie(Movie)
		.Lines(Lines)
		.LineTimes(Times)
		.OnFinished(FSimpleDelegate::CreateLambda([Weak]()
		{
			if (!Weak.IsValid()) return;
			UGameViewportClient* V = Weak->GetWorld()->GetGameViewport();
			RemoveFromViewport(V, Weak->MovieOverlay);
			Weak->MovieOverlay.Reset();
			// Camera switches made while the intro covered the screen were ignored: look through the active one now.
			if (ASMFactoryGameMode* M = Weak->GetWorld()->GetAuthGameMode<ASMFactoryGameMode>())
				if (ASMSecurityCamera* Cam = M->GetActiveCamera()) Weak->ViewCamera(Cam);
			if (USMGameInstance* G = USMGameInstance::Get(Weak.Get())) { G->GetSave()->bSeenIntro = true; G->WriteSave(); }
			if (ASMFactoryGameMode* M = Weak->GetWorld()->GetAuthGameMode<ASMFactoryGameMode>()) M->SetIntroPlaying(false);
			if (FParse::Param(FCommandLine::Get(), TEXT("smpreview"))) FGenericPlatformMisc::RequestExit(false);
		}));
	AddToViewport(VP, MovieOverlay.ToSharedRef(), 100);
	FSlateApplication::Get().SetKeyboardFocus(MovieOverlay, EFocusCause::SetDirectly);
}

// ── Menu controller ───────────────────────────────────────────────────────────

void ASMPlayerController::BeginAscent()
{
	RemoveFromViewport(GetWorld()->GetGameViewport(), MovieOverlay);
	AscentCamera = StoryCamera(GetWorld(), TEXT("Ascent"));
	if (!AscentCamera) { QuitToMenu(); return; }
	if (USoundBase* Hymn = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Music/MUS_Win.MUS_Win")))
		UGameplayStatics::PlaySound2D(this, Hymn, 0.88f, 1.f, 57.f);
	AscentOrigin = AscentCamera->GetActorLocation();
	CurrentCamera = nullptr;
	SetViewTarget(AscentCamera);
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
	PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.75f, FLinearColor::Black);
}

ASMMenuGameMode::ASMMenuGameMode()
{
	PlayerControllerClass = ASMMenuController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
}

ASMMenuController::ASMMenuController()
{
	bShowMouseCursor = true;
	Voice = CreateDefaultSubobject<UTryllVoiceInputComponent>(TEXT("MicTest"));
	ConfigureVoice(Voice);
}

void ASMMenuController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;
	if (AActor* Booth = StoryCamera(GetWorld(), TEXT("Booth")))
	{
		bAutoManageActiveCameraTarget = false;
		SetViewTarget(Booth);
		bHasBooth = true;
	}
	GSMMenuTranscript.Reset();
	Voice->OnTranscriptUpdate.AddDynamic(this, &ASMMenuController::HandleMenuTranscript);
	FInputModeUIOnly Mode;
	SetInputMode(Mode);
	if (UGameViewportClient* VP = GetWorld()->GetGameViewport())
	{
		SAssignNew(Menu, SSMMainMenu).Owner(this);
		AddToViewport(VP, Menu.ToSharedRef(), 10);
		if (FParse::Param(FCommandLine::Get(), TEXT("smpreview")) && FParse::Param(FCommandLine::Get(), TEXT("smintro")))
		{
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (USMGameInstance* GI = USMGameInstance::Get(this)) GI->bPlayIntro = true;
				OpenFactory();
			}), 3.f, false);
		}
		else if (FParse::Param(FCommandLine::Get(), TEXT("smviamenu")))
		{
			// Packaged-build checks: leave the menu for the factory the way "Begin" does, then let the test switches run.
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]() { OpenFactory(); }), 3.f, false);
		}
		else if (FParse::Param(FCommandLine::Get(), TEXT("smpreview")))
		{
			PreviewShots(this, TEXT("menu"), {6.f, 10.f, 14.f});
			FTimerHandle H, Restart;
			GetWorldTimerManager().SetTimer(Restart, FTimerDelegate::CreateWeakLambda(this, [this]() { Menu->ShowPage(3); }), 12.f, false);
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]() { Menu->ShowPage(1); }), 7.f, false);
		}
	}
	if (USoundBase* Music = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Music/MUS_Menu.MUS_Menu")))
	{
		MenuMusic = UGameplayStatics::SpawnSound2D(this, Music, 0.68f);
	}
}

void ASMMenuController::HandleMenuTranscript(const FTryllTranscriptUpdate& Update)
{
	if (!Update.Text.IsEmpty()) GSMMenuTranscript = Update.Text;
}

void ASMMenuController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameViewportClient* VP = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		RemoveFromViewport(VP, Menu);
	}
	Super::EndPlay(Reason);
}

void ASMMenuController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASMMenuController::OnEscape);
}

void ASMMenuController::OnEscape()
{
	if (Menu.IsValid()) Menu->HandleBack();
}

void ASMMenuController::StartNewGame()
{
	if (USMGameInstance* GI = USMGameInstance::Get(this))
	{
		GI->ClearRun();
		GI->bResumeRun = false;
	}
	if (USMGameInstance* GI = USMGameInstance::Get(this)) GI->bPlayIntro = true;
	if (MenuMusic) MenuMusic->FadeOut(0.4f, 0.f);
	if (Menu.IsValid()) Menu->SetVisibility(EVisibility::Collapsed);
	// Let the menu disappear for a frame before the (blocking) map load.
	FTimerHandle H;
	GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]() { OpenFactory(); }), 0.45f, false);
}

void ASMMenuController::ContinueGame()
{
	if (USMGameInstance* GI = USMGameInstance::Get(this)) GI->bResumeRun = true;
	OpenFactory();
}

void ASMMenuController::OpenFactory()
{
	UGameplayStatics::OpenLevel(this, FName(GFactoryMap));
}
