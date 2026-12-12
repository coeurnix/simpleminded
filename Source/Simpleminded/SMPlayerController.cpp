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
		V->HotwordsScore = 2.0f;
		V->bCreateOnConnect = true;
	}

	void AddToViewport(UGameViewportClient* VP, TSharedRef<SWidget> W, int32 Z)
	{
		if (VP) VP->AddViewportWidgetContent(W, Z);
	}
	void RemoveFromViewport(UGameViewportClient* VP, TSharedPtr<SWidget> W)
	{
		if (VP && W.IsValid()) VP->RemoveViewportWidgetContent(W.ToSharedRef());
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
			L(25.f, TEXT("THE OVERSEER"), TEXT("Well. You actually listened to someone. How very unlike you."), Demon);
			L(32.f, TEXT("THE OVERSEER"), TEXT("A deal is a deal, darling. Turn around."), Demon);
		}
		else
		{
			L(0.5f, TEXT(""), TEXT("12:12 AM. Mr. Grubb strikes a match."), Sys);
			L(9.f, TEXT(""), TEXT("The Sugarbelle Candy Co. burns until dawn."), Sys);
			L(17.f, TEXT("THE OVERSEER"), TEXT("Tsk. All you had to do was talk to him like he mattered."), Demon);
			L(24.f, TEXT("THE OVERSEER"), TEXT("One thousand more years of timeout. Pick up your glass."), Demon);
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

	Movie = NewObject<USMMovie>(this);

	if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>())
	{
		GM->OnGameOver.AddUObject(this, &ASMPlayerController::HandleGameOver);
		if (GM->GetActiveCamera()) ViewCamera(GM->GetActiveCamera());
	}
	if (UGameViewportClient* VP = GetWorld()->GetGameViewport())
	{
		SAssignNew(Hud, SSMHud).Owner(this);
		AddToViewport(VP, Hud.ToSharedRef(), 10);
		if (FParse::Param(FCommandLine::Get(), TEXT("smpreview")))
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
	InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ASMPlayerController::OnFocusChat);
	FInputKeyBinding& Esc = InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASMPlayerController::OnEscape);
	Esc.bExecuteWhenPaused = true;
}

void ASMPlayerController::ViewCamera(ASMSecurityCamera* Camera)
{
	if (!Camera || AscentCamera || MovieOverlay.IsValid()) return;
	if (CurrentCamera != Camera)
	{
		SwitchFlash = 1.f;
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
		SubmitText(Update.Text);
	}
	else if (!Update.Text.IsEmpty())
	{
		LiveTranscript = Update.Text;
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
	SwitchFlash = FMath::Max(0.f, SwitchFlash - DeltaSeconds * 6.f);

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
	Movie->Play(this, bWon ? TEXT("Ending_Win.mp4") : TEXT("Ending_Lose.mp4"));
	TWeakObjectPtr<ASMPlayerController> Weak(this);
	SAssignNew(MovieOverlay, SSMMovieOverlay)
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
	Movie = NewObject<USMMovie>(this);
	if (UGameViewportClient* VP = GetWorld()->GetGameViewport())
	{
		SAssignNew(Menu, SSMMainMenu).Owner(this);
		AddToViewport(VP, Menu.ToSharedRef(), 10);
		if (FParse::Param(FCommandLine::Get(), TEXT("smpreview")) && FParse::Param(FCommandLine::Get(), TEXT("smintro")))
		{
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				PlayIntroThen([]() { FGenericPlatformMisc::RequestExit(false); });
				PreviewShots(this, TEXT("intro"), {3.f, 13.f, 21.f, 33.f, 44.f, 52.f});
			}), 3.f, false);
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
		RemoveFromViewport(VP, MovieOverlay);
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
	PlayIntroThen([this]() { OpenFactory(); });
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

void ASMMenuController::PlayIntroThen(TFunction<void()> Then)
{
	UGameViewportClient* VP = GetWorld()->GetGameViewport();
	TArray<FSMSubtitle> Lines;
	TArray<float> Times;
	auto L = [&](float T, const TCHAR* Who, const TCHAR* Text)
	{
		FSMSubtitle S; S.Speaker = Who; S.Text = Text; S.Color = FLinearColor(1.f, 0.5f, 0.4f);
		Lines.Add(S); Times.Add(T);
	};
	// Match the performance starts in SourceArt/Cinematics/scripts/edit.py.
	L(0.f, TEXT(""), TEXT(""));
	L(11.f, TEXT("THE OVERSEER"), TEXT("Well, well. Pouring and emptying, pouring and emptying. Four hundred and twelve years of it."));
	L(19.f, TEXT("THE OVERSEER"), TEXT("Upstairs has reviewed your file. Prideful. Cruel to the slower among you. But not... altogether rotten."));
	L(28.f, TEXT("THE OVERSEER"), TEXT("So: one good deed. Save a simple man named Fud. He's locked in a candy factory, and in thirty minutes the owner burns it down for the insurance."));
	L(40.f, TEXT("THE OVERSEER"), TEXT("You get cameras. And a telephone. Make him turn the alarm and the sprinklers back on... if you can get him to listen."));
	if (MenuMusic) MenuMusic->FadeOut(0.6f, 0.f);
	Movie->Play(this, TEXT("Intro.mp4"));
	TWeakObjectPtr<ASMMenuController> Weak(this);
	TSharedPtr<TFunction<void()>> ThenPtr = MakeShared<TFunction<void()>>(MoveTemp(Then));
	if (Menu.IsValid()) Menu->SetVisibility(EVisibility::Collapsed);
	SAssignNew(MovieOverlay, SSMMovieOverlay)
		.Movie(Movie)
		.Lines(Lines)
		.LineTimes(Times)
		.OnFinished(FSimpleDelegate::CreateLambda([Weak, ThenPtr]()
		{
			if (Weak.IsValid() && ThenPtr.IsValid() && *ThenPtr)
			{
				if (USMGameInstance* GI = USMGameInstance::Get(Weak.Get())) { GI->GetSave()->bSeenIntro = true; GI->WriteSave(); }
				(*ThenPtr)();
			}
		}));
	AddToViewport(VP, MovieOverlay.ToSharedRef(), 100);
	FSlateApplication::Get().SetKeyboardFocus(MovieOverlay, EFocusCause::SetDirectly);
}
