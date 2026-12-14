// Copyright (c) 2026 Coeurnix. MIT License.

#include "SMFactoryGameMode.h"
#include "SMFudScript.h"
#include "FudCharacter.h"
#include "SMInteractable.h"
#include "SMGameInstance.h"
#include "SMPlayerController.h"
#include "EngineUtils.h"
#if !UE_BUILD_SHIPPING
#include "AudioMixerBlueprintLibrary.h"
#include "Engine/GameViewportClient.h"
#include "ImageUtils.h"
#include "Async/Async.h"
#include "Misc/FileHelper.h"
#endif
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Light.h"
#include "UnrealClient.h"
#include "Camera/CameraActor.h"
#include "FudAnimInstance.h"
#include "Misc/Paths.h"
#include "Components/LightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/SpotLight.h"
#include "NavigationSystem.h"
#include "Animation/SkeletalMeshActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Camera/CameraComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "RenderingThread.h"
#include "RHIGPUReadback.h"

namespace
{
	const FLinearColor ColYou(0.55f, 0.85f, 1.f);
	const FLinearColor ColFud(1.f, 0.86f, 0.45f);
	const FLinearColor ColDemon(1.f, 0.32f, 0.22f);
	const FLinearColor ColSystem(0.7f, 0.7f, 0.7f);
	const FLinearColor ColGrubb(0.85f, 0.6f, 1.f);

	/** Layout coordinates (Blender meters, as in Tools/ue/build_level.py) to Unreal centimeters. */
	FVector BV(float X, float Y, float Z = 0.f) { return FVector(X * 100.f, -Y * 100.f, Z * 100.f); }

	FString OnlyDigits(const FString& In)
	{
		FString Out;
		for (TCHAR C : In) if (FChar::IsDigit(C)) Out.AppendChar(C);
		// Spoken numbers ("four seven one nine") in case the model kept words.
		if (Out.IsEmpty())
		{
			static const TCHAR* Words[] = { TEXT("zero"), TEXT("one"), TEXT("two"), TEXT("three"), TEXT("four"), TEXT("five"), TEXT("six"), TEXT("seven"), TEXT("eight"), TEXT("nine") };
			TArray<FString> Parts;
			In.ToLower().ParseIntoArrayWS(Parts, TEXT(",-."));
			for (const FString& P : Parts)
			{
				for (int32 D = 0; D < 10; ++D) if (P == Words[D]) Out.AppendChar(TCHAR('0' + D));
				if (P == TEXT("oh")) Out.AppendChar('0');
			}
		}
		return Out;
	}

	ASMFactoryGameMode* GetGM(UWorld* W) { return W ? W->GetAuthGameMode<ASMFactoryGameMode>() : nullptr; }

	FAutoConsoleCommandWithWorldAndArgs CmdStage(TEXT("SM.Stage"), TEXT("Jump to stage 0-3"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
		{
			if (ASMFactoryGameMode* GM = GetGM(W)) GM->DebugSetStage(Args.Num() ? FCString::Atoi(*Args[0]) : 0);
		}));
	FAutoConsoleCommandWithWorldAndArgs CmdWin(TEXT("SM.Win"), TEXT("Win now"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W)
		{
			if (ASMFactoryGameMode* GM = GetGM(W)) GM->DebugWin();
		}));
	FAutoConsoleCommandWithWorldAndArgs CmdTour(TEXT("SM.Tour"), TEXT("Screenshot every CCTV camera (Saved/Screenshots/sm_<cam>.png), then quit if 'quit' is passed"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
		{
			if (ASMFactoryGameMode* GM = GetGM(W)) GM->StartTour(Args.Contains(TEXT("quit")));
		}));
	FAutoConsoleCommandWithWorldAndArgs CmdSay(TEXT("SM.Say"), TEXT("Say something to Fud"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
		{
			if (ASMFactoryGameMode* GM = GetGM(W)) GM->SayToFud(FString::Join(Args, TEXT(" ")));
		}));
}

ASMFactoryGameMode::ASMFactoryGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PlayerControllerClass = ASMPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
}

USoundBase* ASMFactoryGameMode::LoadSound(const FString& Path) const
{
	return Path.IsEmpty() ? nullptr : LoadObject<USoundBase>(nullptr, *Path);
}

void ASMFactoryGameMode::PlayCue(const TCHAR* Name)
{
	if (USoundBase* Sound = LoadSound(FString::Printf(TEXT("/Game/Audio/Music/%s.%s"), Name, Name)))
	{
		UE_LOG(LogSimpleminded, Log, TEXT("[Music] %s"), Name);
		// Reel capture: the film has its own score; the log keeps the cue times for the edit.
		if (FParse::Param(FCommandLine::Get(), TEXT("smnomusic"))) return;
		UGameplayStatics::PlaySound2D(this, Sound, MusicGain);
	}
}

void ASMFactoryGameMode::StartMusic(bool bUrgent)
{
	bUrgentMusic = bUrgent;
	if (FParse::Param(FCommandLine::Get(), TEXT("smnomusic"))) { UE_LOG(LogSimpleminded, Log, TEXT("[Music] %s (muted)"), bUrgent ? TEXT("urgent") : TEXT("calm")); return; }
	const TCHAR* Name = bUrgent ? TEXT("MUS_Level_Urgent") : TEXT("MUS_Level_Calm");
	USoundBase* Track = LoadSound(FString::Printf(TEXT("/Game/Audio/Music/%s.%s"), Name, Name));
	if (!Track) return;
	UAudioComponent* Next = UGameplayStatics::CreateSound2D(this, Track, MusicGain);
	if (!Next) return;
	// Both loops share a 60-second harmonic cycle. Crossfade for one 3/4 bar.
	if (Music) Music->FadeOut(2.5f, 0.f);
	Music = Next;
	Music->FadeIn(2.5f, 1.f, FMath::Fmod(MusicSeconds, bUrgent ? 120.f : 180.f));
	UE_LOG(LogSimpleminded, Log, TEXT("[Music] %s at %.2f"), Name, MusicSeconds);
}

void ASMFactoryGameMode::BeginPlay()
{
	Super::BeginPlay();
	GatherActors();

	RingbackSound = LoadSound(TEXT("/Game/Audio/SFX/SFX_Ringback.SFX_Ringback"));
	PickupSound = LoadSound(TEXT("/Game/Audio/SFX/SFX_PhonePickup.SFX_PhonePickup"));
	HangupSound = LoadSound(TEXT("/Game/Audio/SFX/SFX_PhoneHangup.SFX_PhoneHangup"));

	if (RingbackSound) RingAudio = UGameplayStatics::CreateSound2D(this, RingbackSound, 1.f, 1.f, 0.f, nullptr, false, false);
	if (USoundBase* Amb = LoadSound(TEXT("/Game/Audio/SFX/SFX_HellBooth.SFX_HellBooth")))
	{
		AmbientAudio = UGameplayStatics::CreateSound2D(this, Amb, 0.35f, 1.f, 0.f, nullptr, false, false);
		if (AmbientAudio) AmbientAudio->Play();
	}

	if (Fud)
	{
		Fud->OnLine.AddWeakLambda(this, [this](const FString& Text, bool bFinal)
		{
			if (Text.IsEmpty()) return;
			FSMSubtitle S;
			S.Speaker = TEXT("FUD");
			S.Text = Text;
			S.Color = ColFud;
			if (bFinal) RememberLine(S);
			OnSubtitle.Broadcast(S);
		});
		Fud->OnStatus.AddWeakLambda(this, [this](const FString& Status) { FudStatus = Status; });
	}

	// Start next tick: actor components (Tryll agent) finish BeginPlay first.
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		USMGameInstance* GI = USMGameInstance::Get(this);
		USMSaveGame* Save = GI ? GI->GetSave() : nullptr;
		if (FParse::Param(FCommandLine::Get(), TEXT("smpreview")))
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("smwalk")))
			{
				GetWorldTimerManager().SetTimer(TestTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
				{
					TArray<FVector> Route {FVector(300, -160, 5)};
					for (const TCHAR* ID : { TEXT("phone_1"), TEXT("door_packing"), TEXT("phone_2"), TEXT("whiteboard"),
						TEXT("phone_2"), TEXT("keypad"), TEXT("door_kitchen"), TEXT("phone_3"), TEXT("lever_panel"),
						TEXT("shutter"), TEXT("phone_4"), TEXT("breaker"), TEXT("desk_drawer"), TEXT("alarm_panel"), TEXT("valve") })
						if (ASMInteractable* I = Find(ID)) Route.Add(I->GetStandTransform().GetLocation());
					for (int32 Index = 1; Index < Route.Num(); ++Index)
					{
						UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, Route[Index-1], Route[Index]);
						UE_LOG(LogSimpleminded, Log, TEXT("[Route] %s to %s length=%.0f"), Path && Path->IsValid() && !Path->IsPartial() ? TEXT("OK") : TEXT("FAIL"),
							*Route[Index].ToString(), Path ? Path->GetPathLength() : 0.);
					}
					FGenericPlatformMisc::RequestExit(false);
				}), 3.f, false);
			}
			return;
		}
		if (GI && GI->bResumeRun && Save && Save->bRunInProgress)
		{
			TimeRemaining = Save->TimeRemaining;
			Memory = Save->Memory.Replace(TEXT("the ghost"), TEXT("the caller"));
			bFudPersuaded = Save->bFudPersuaded;
			bEncouraged = Save->bEncouraged;
			bMentionedGranny = Save->bMentionedGranny;
			bPowerOn = Save->bPowerOn;
			bHasKey = Save->bHasKey;
			bAlarmArmed = Save->bAlarmArmed;
			bValveOpen = Save->bValveOpen;
			// Earlier stages are done by definition.
			bKitchenUnlocked = Save->bKitchenUnlocked || Save->Stage > (uint8)ESMStage::Packing;
			bShutterOpen = Save->bShutterOpen || Save->Stage > (uint8)ESMStage::Kettle;
			bHasRadio = Save->Stage >= (uint8)ESMStage::Blackout;
			EnterStage((ESMStage)FMath::Clamp<int32>(Save->Stage, 0, (int32)ESMStage::Count - 1), true);
		}
		else
		{
			if (GI) GI->ClearRun();
			EnterStage(ESMStage::BreakRoom, false);
		}
		if (!FParse::Param(FCommandLine::Get(), TEXT("smbench")) && !bIntroPlaying) StartMusic(TimeRemaining <= 300.f);
		if (USMGameInstance* GI2 = USMGameInstance::Get(this)) GI2->bResumeRun = false;
	}));

	OnSubtitle.AddWeakLambda(this, [](const FSMSubtitle& S)
	{
		UE_LOG(LogSimpleminded, Log, TEXT("[SUB] %s: %s"), *S.Speaker, *S.Text);
	});
	if (FParse::Param(FCommandLine::Get(), TEXT("smbench")))
	{
		const bool bReadbackOK =
			SMFudScript::ExtractColor(TEXT("I'm scared. Pull blue, not red.")) == TEXT("blue") &&
			SMFudScript::ExtractColor(TEXT("Not red, yellow.")) == TEXT("yellow") &&
			SMFudScript::ExtractColor(TEXT("Don't pull the red lever!")).IsEmpty() &&
			SMFudScript::ExtractColor(TEXT("Blue or yellow?")).IsEmpty() &&
			SMFudScript::ExtractColor(TEXT("Pull the lever labeled shutter")) == TEXT("blue") &&
			SMFudScript::ExtractColor(TEXT("not the steam vent one, the shutter lever")) == TEXT("blue") &&
			SMFudScript::ExtractCode(TEXT("Use 4 7 1 9 to get through.")) == TEXT("4719") &&
			SMFudScript::ExtractCode(TEXT("Room 2, try four seven one nine for me")) == TEXT("4719") &&
			SMFudScript::ExtractCode(TEXT("Punch 04719")).IsEmpty();
		UE_LOG(LogSimpleminded, Log, TEXT("[BENCH] readback checks %s"), bReadbackOK ? TEXT("passed") : TEXT("FAILED"));
		GetWorldTimerManager().SetTimer(TestTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { BenchTick(); }), 0.2f, true, 4.f);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("smphases")))
	{
		GetWorldTimerManager().SetTimer(TestTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { PhaseTestTick(); }), 1.f, true, 3.f);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("smtest")))
	{
		#if !UE_BUILD_SHIPPING
		if (FParse::Param(FCommandLine::Get(), TEXT("smrecord"))) StartRecordingRun();
#endif
		GetWorldTimerManager().SetTimer(TestTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { TestTick(); }), 1.f, true, 3.f);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("smtour")))
	{
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]() { StartTour(true); }), 5.f, false);
	}
}

void ASMFactoryGameMode::SetIntroPlaying(bool bPlaying)
{
	if (bIntroPlaying == bPlaying) return;
	bIntroPlaying = bPlaying;
	if (bPlaying)
	{
		if (AmbientAudio) AmbientAudio->Stop();
		return;
	}
	if (AmbientAudio) AmbientAudio->Play();
	if (!Music && !FParse::Param(FCommandLine::Get(), TEXT("smbench"))) StartMusic(TimeRemaining <= 300.f);
}

void ASMFactoryGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	#if !UE_BUILD_SHIPPING
	StopRecordingRun();
#endif
	if (!bGameOver) SaveProgress();
	Super::EndPlay(Reason);
}

void ASMFactoryGameMode::GatherActors()
{
	for (TActorIterator<AFudCharacter> It(GetWorld()); It; ++It) { Fud = *It; break; }
	for (TActorIterator<ASMInteractable> It(GetWorld()); It; ++It) Interactables.Add(*It);
	for (TActorIterator<ASMWaypoint> It(GetWorld()); It; ++It) Waypoints.Add(*It);
	for (TActorIterator<ASMSecurityCamera> It(GetWorld()); It; ++It) AllCameras.Add(*It);
	if (!Fud) UE_LOG(LogSimpleminded, Error, TEXT("No AFudCharacter in the level!"));
}

ASMInteractable* ASMFactoryGameMode::Find(FName Id) const
{
	for (ASMInteractable* I : Interactables) if (I && I->InteractId == Id) return I;
	return nullptr;
}

ASMWaypoint* ASMFactoryGameMode::FindWaypoint(FName Id) const
{
	for (ASMWaypoint* W : Waypoints) if (W && W->WaypointId == Id) return W;
	return nullptr;
}

ASMPhone* ASMFactoryGameMode::StagePhone() const
{
	return Cast<ASMPhone>(Find(FName(*SMGameData::Stage(Stage).PhoneId)));
}

bool ASMFactoryGameMode::IsFudReady() const
{
	return Fud && Fud->IsAgentReady();
}

bool ASMFactoryGameMode::CanTalk() const
{
	return !bGameOver && CallState == ESMCallState::Connected && Fud && Fud->IsOnPhone() && !Fud->IsCommittingAction() && !bFudAwayFromPhone && Fud->IsAgentReady();
}

FString ASMFactoryGameMode::GetObjectiveText() const
{
	switch (Stage)
	{
	case ESMStage::BreakRoom: return CallState == ESMCallState::Idle ? TEXT("Press C to call Fud.") : TEXT("Ask Fud to go through the pink door to Packing.");
	case ESMStage::Packing: return bKitchenUnlocked ? TEXT("Door unlocked. Send Fud into the Kitchen.") : TEXT("Find the door code. Get Fud to enter it.");
	case ESMStage::Kettle: return bShutterOpen ? TEXT("Shutter open. Listen for footsteps.") : TEXT("Find the lever that opens the shutter.");
	case ESMStage::Patrol:
		if (PatrolPhase == EPatrol::Inside) return TEXT("Grubb is in the room. Not a sound.");
		if (PatrolPhase == EPatrol::Gone) return TEXT("Grubb has gone.");
		return bFudHidden ? TEXT("Fud is hidden. Keep quiet until Grubb is gone: no calls!") : TEXT("Grubb is coming. Hide Fud, then keep quiet.");
	case ESMStage::Blackout: return TEXT("Radio connected. Say 'Go through the shutter' to reach Control.");
	case ESMStage::Control:
	{
		if (CallState == ESMCallState::Idle) return TEXT("Press C to call the control room.");
		if (!bFudPersuaded && FudRefusals > 0) return TEXT("Reassure Fud. Tell him he won't get in trouble.");
		if (!bPowerOn) return TEXT("Ask Fud to turn on the main breaker.");
		if (!bHasKey && !bAlarmArmed) return TEXT("Ask Fud to look in the desk drawer for the alarm key.");
		if (!bAlarmArmed) return TEXT("Ask Fud to turn the key in the alarm panel.");
		if (!bValveOpen) return TEXT("Ask Fud to turn the red sprinkler wheel.");
		FString S = TEXT("Restore: ");
		S += bPowerOn ? TEXT("[X] POWER  ") : TEXT("[ ] POWER  ");
		S += bAlarmArmed ? TEXT("[X] ALARM  ") : TEXT("[ ] ALARM  ");
		S += bValveOpen ? TEXT("[X] SPRINKLERS") : TEXT("[ ] SPRINKLERS");
		return S;
	}
	default: return FString();
	}
}

// ── Stages ────────────────────────────────────────────────────────────────────

void ASMFactoryGameMode::EnterStage(ESMStage NewStage, bool bFromSave)
{
	Stage = NewStage;
	const FSMStageInfo& Info = SMGameData::Stage(Stage);

	StageCameras.Reset();
	for (const FString& Id : Info.CameraIds)
	{
		for (ASMSecurityCamera* C : AllCameras)
		{
			if (C && C->CameraId == FName(*Id)) { StageCameras.Add(C); break; }
		}
	}
	FudOnCamera.Reset();
	MissedVisibilityChecks.Reset();
#if !UE_BUILD_SHIPPING
	CoverPauseUntil = FPlatformTime::Seconds() + 1.0;
#endif
	ActiveCamera = 0;
	SelectCamera(0);

	if (!bKeepCallOnStageChange)
	{
		CallState = ESMCallState::Idle;
		bFudAwayFromPhone = false;
		for (ASMInteractable* I : Interactables) if (ASMPhone* P = Cast<ASMPhone>(I)) P->StopRinging();
	}
	bHintPlayedThisStage = false;
	bPendingHint = true;
	HintDelay = bFromSave || Stage == ESMStage::BreakRoom ? 2.0f : 1.0f;
	if (Stage == ESMStage::Patrol)
	{
		PatrolPhase = EPatrol::Waiting;
		PatrolClock = 0.f;
		bFudHidden = false;
		bFootstepsTold = false;
	}
	if (Stage == ESMStage::Blackout) bHasRadio = true;

	ApplyStageStateFromProgress();

	if (Fud)
	{
		if (bFromSave || Stage == ESMStage::BreakRoom)
		{
			const FName Start = Stage == ESMStage::BreakRoom ? FName(TEXT("s1_start")) : FName(*FString::Printf(TEXT("s%d_entry"), SMGameData::RoomNumber(Stage)));
			if (ASMWaypoint* W = FindWaypoint(Start)) Fud->PlaceAt(W->GetActorTransform());
			if (Stage == ESMStage::BreakRoom) Fud->FallAsleep();
	}
	if (Stage == ESMStage::Control && HasFudTrust()) bFudPersuaded = true;
	Fud->ConfigureAgentForStage(Stage, Memory, bFudPersuaded);
	if (Stage == ESMStage::Blackout)
	{
			// Grubb's walkie-talkie: Fud gets up from his hiding place and listens. The line is open for the whole phase.
			if (Fud->GetHeldPhone()) Fud->HangUp(false);
			TArray<FFudStep> S;
			if (bFudHidden) S.Add(FFudStep::PlayAnim(Fud->GetAnim(TEXT("CrouchOut"))));
			S.Add(FFudStep::Do([this]() { Fud->StartRadio(); }));
			Fud->RunSteps(MoveTemp(S));
			bFudHidden = false;
			CallState = ESMCallState::Connected;
			bFudAwayFromPhone = false;
			if (RingAudio) RingAudio->Stop();
			PendingEventOnPickup = bFromSave
				? FString(TEXT("Radio restored. [SAY] It's dark in here. Can you guide me through the shutter?"))
				: FString(TEXT("Grubb left his radio behind. [SAY] "
					"I've got his radio. The lights went out. Can you guide me through the shutter?"));
	}
	if (Stage == ESMStage::Control && Fud->HasRadio())
	{
			Fud->StopRadio();
			Notice(TEXT("(The radio died. Press C to call the control room.)"));
	}
}
	SaveProgress();
	OnStageChanged.Broadcast();
}

void ASMFactoryGameMode::ApplyStageStateFromProgress()
{
	auto Set = [this](const TCHAR* Id, bool bOn)
	{
		if (ASMInteractable* I = Find(Id)) I->SetOn(bOn, false, false);
	};
	if (ASMInteractable* Door = Find(TEXT("door_kitchen"))) Door->bLocked = !bKitchenUnlocked;
	Set(TEXT("keypad"), bKitchenUnlocked);
	Set(TEXT("shutter"), bShutterOpen);
	Set(TEXT("lever_blue"), bShutterOpen);
	Set(TEXT("breaker"), bPowerOn);
	Set(TEXT("desk_drawer"), bHasKey);
	Set(TEXT("alarm_panel"), bAlarmArmed);
	Set(TEXT("valve"), bValveOpen);
	Set(TEXT("control_lights"), bPowerOn);
	if (ASMInteractable* Key = Find(TEXT("alarm_key"))) Key->SetActorHiddenInGame(bHasKey);
	SetPowerLights(bPowerOn);
	// Grubb pulls the main on his way out: the Kettle Room stays dark until the power comes back.
	const bool bKettleLit = (int32)Stage < (int32)ESMStage::Blackout || bPowerOn;
	SetKettleLights(bKettleLit);
	SetNightVision(!bKettleLit);
	}

void ASMFactoryGameMode::DebugSetStage(int32 NewStage)
{
	NewStage = FMath::Clamp(NewStage, 0, (int32)ESMStage::Count - 1);
	bKitchenUnlocked = NewStage > 1;
	bShutterOpen = NewStage > 2;
	bHasRadio = NewStage >= (int32)ESMStage::Blackout;
	if (Fud) Fud->HangUp(false);
	EnterStage((ESMStage)NewStage, true);
}

void ASMFactoryGameMode::SaveProgress()
{
	USMGameInstance* GI = USMGameInstance::Get(this);
	if (!GI || bGameOver) return;
	USMSaveGame* S = GI->GetSave();
	S->bRunInProgress = true;
	S->Stage = (uint8)Stage;
	S->TimeRemaining = TimeRemaining;
	S->Memory = Memory;
	S->bFudPersuaded = bFudPersuaded;
	S->bEncouraged = bEncouraged;
	S->bMentionedGranny = bMentionedGranny;
	S->bKitchenUnlocked = bKitchenUnlocked;
	S->bShutterOpen = bShutterOpen;
	S->bPowerOn = bPowerOn;
	S->bHasKey = bHasKey;
	S->bAlarmArmed = bAlarmArmed;
	S->bValveOpen = bValveOpen;
	GI->WriteSave();
}

void ASMFactoryGameMode::Remember(const FString& Fact)
{
	Memory += (Memory.IsEmpty() ? TEXT("") : TEXT(" ")) + Fact;
	// Keep the memory short: drop the oldest sentences when it grows.
	while (Memory.Len() > 900)
	{
		int32 Dot;
		if (!Memory.FindChar('.', Dot) || Dot + 2 >= Memory.Len()) break;
		Memory.RightChopInline(Dot + 2);
	}
	if (Fud) Fud->SetMemory(Memory);
}

// ── Talking ───────────────────────────────────────────────────────────────────

void ASMFactoryGameMode::RememberLine(const FSMSubtitle& Line)
{
	// RAM only. Keep the most recent calls available while paused.
	if (CallHistory.Num() == 24) CallHistory.RemoveAt(0);
	CallHistory.Add(Line);
}

void ASMFactoryGameMode::Say(const FString& Speaker, const FString& Text, const FLinearColor& Color, USoundBase* Voice, float Duration)
{
	FSMSubtitle S;
	S.Speaker = Speaker;
	S.Text = Text;
	S.Color = Color;
	S.RevealSeconds = Voice ? Voice->GetDuration() * 0.94f : 0.f;
	RememberLine(S);
	OnSubtitle.Broadcast(S);
	if (Voice && !VoiceAudio) VoiceAudio = UGameplayStatics::CreateSound2D(this, Voice, 1.f, 1.f, 0.f, nullptr, false, false);
	if (Voice && VoiceAudio)
	{
		VoiceAudio->Stop();
		VoiceAudio->SetSound(Voice);
		VoiceAudio->Play();
	}
}

void ASMFactoryGameMode::PlayHint(bool bForce)
{
	const FSMStageInfo& Info = SMGameData::Stage(Stage);
	if (bForce && bHintPlayedThisStage)
	{
		// Heard once already: just show it for a while, out of the way of the conversation.
		HintCardText = Info.HintText;
		HintCardAt = FPlatformTime::Seconds();
		return;
	}
	Say(TEXT("THE OVERSEER"), Info.HintText, ColDemon, LoadSound(Info.HintSound));
	bHintPlayedThisStage = true;
	}
	
	FString ASMFactoryGameMode::GetHintCard(float& OutAge) const
	{
		OutAge = (float)(FPlatformTime::Seconds() - HintCardAt);
		return OutAge < 14.f ? HintCardText : FString();
	}
	
	float ASMFactoryGameMode::GetPatrolCountdown() const
	{
		if (Stage != ESMStage::Patrol || PatrolPhase != EPatrol::Waiting || !bHintPlayedThisStage) return -1.f;
		return FMath::Max(0.f, PatrolArriveAt - PatrolClock);
	}
	
	bool ASMFactoryGameMode::IsRadio() const
	{
		return Fud && Fud->HasRadio();
	}
	
	TArray<FString> ASMFactoryGameMode::GetInventory() const
	{
		TArray<FString> Out;
		Out.Add(TEXT("House key"));
		Out.Add(TEXT("Half-licked lollipop"));
		if (CandyCount > 0) Out.Add(TEXT("Taffy Twists wrapper"));
		if (bHasRadio) Out.Add(Stage == ESMStage::Control ? TEXT("Grubb's walkie-talkie (dead)") : TEXT("Grubb's walkie-talkie"));
		if (bHasKey && !bAlarmArmed) Out.Add(TEXT("Little silver ALARM key"));
		return Out;
	}
	
	void ASMFactoryGameMode::Notice(const FString& Text)
	{
		FSMSubtitle S;
		S.Text = Text;
		S.Color = ColSystem;
		OnSubtitle.Broadcast(S);
	}

void ASMFactoryGameMode::ReplayHint()
{
	if (!bGameOver) PlayHint(true);
}

void ASMFactoryGameMode::PlaceCall()
{
	if (bGameOver || bIntroPlaying || !Fud) return;
	if (Fud->HasRadio()) { CallState = ESMCallState::Connected; return; }
	if (CallState != ESMCallState::Idle) return;
	ASMPhone* Phone = StagePhone();
	if (!Phone) { UE_LOG(LogSimpleminded, Error, TEXT("Stage has no phone")); return; }
	CallState = ESMCallState::Ringing;
	bAnswerStarted = false;
	Phone->StartRinging();
	if (RingAudio) RingAudio->Play();
	FSMSubtitle S;
	S.Speaker = TEXT("");
	S.Text = FString::Printf(TEXT("Calling %s..."), *SMGameData::Stage(Stage).Title);
	S.Color = ColSystem;
	OnSubtitle.Broadcast(S);
	TryAnswerCall();
}

void ASMFactoryGameMode::TryAnswerCall()
{
	if (!Fud || bAnswerStarted || CallState != ESMCallState::Ringing) return;
	if (bFudHidden)
	{
		bFudHidden = false;
		Fud->RunSteps({ FFudStep::PlayAnim(Fud->GetAnim(TEXT("CrouchOut"))) });
		return;
	}
	const bool bAsleep = Fud->GetFudState() == EFudState::Asleep;
	if (!bAsleep && !Fud->IsIdleForPhone()) return;
	bAnswerStarted = true;
	UE_LOG(LogSimpleminded, Log, TEXT("[CALL] Fud answers (asleep=%d)"), bAsleep ? 1 : 0);
	if (bAsleep) Fud->WakeUpAndAnswer(StagePhone());
	else Fud->AnswerPhone(StagePhone());
}

void ASMFactoryGameMode::HangUpCall()
{
	if (CallState == ESMCallState::Idle || (Fud && Fud->HasRadio())) return;
	if (ASMPhone* P = StagePhone()) P->StopRinging();
	if (RingAudio) RingAudio->Stop();
	if (HangupSound) UGameplayStatics::PlaySound2D(this, HangupSound);
	const bool bWasConnected = CallState == ESMCallState::Connected;
	CallState = ESMCallState::Idle;
	if (Fud && Fud->IsOnPhone())
	{
		Fud->HangUp();
		if (bWasConnected) Remember(TEXT("The caller hung up on you once."));
	}
}

void ASMFactoryGameMode::SayToFud(const FString& Text)
{
	const FString Clean = Text.TrimStartAndEnd();
	if (Clean.IsEmpty() || !CanTalk()) return;
	Say(TEXT("YOU"), Clean, ColYou, nullptr);
	Fud->HearGhost(Clean);
}

void ASMFactoryGameMode::OnFudAgentReady()
{
	// If he is already holding the phone (picked up while his brain loaded), greet now. (Radio events wait for the Overseer; see Tick.)
	if (Fud && !Fud->HasRadio() && Fud->IsOnPhone() && CallState == ESMCallState::Connected && !PendingEventOnPickup.IsEmpty())
	{
		Fud->SendEvent(PendingEventOnPickup);
		PendingEventOnPickup.Reset();
	}
}

void ASMFactoryGameMode::OnFudPickedUp(ASMPhone* Phone)
{
	UE_LOG(LogSimpleminded, Log, TEXT("[CALL] Fud picked up (call state %d)"), (int32)CallState);
	if (RingAudio) RingAudio->Stop();
	if (VoiceAudio && VoiceAudio->IsPlaying()) VoiceAudio->FadeOut(0.2f, 0.f);
	if (PickupSound) UGameplayStatics::PlaySound2D(this, PickupSound);
	if (CallState == ESMCallState::Idle)
	{
		// Player hung up while he walked over: he hears a dial tone.
		Fud->HangUp();
		return;
	}
	if (CallState != ESMCallState::Connected) PlayCue(TEXT("STG_CallConnected"));
	CallState = ESMCallState::Connected;
	bFudAwayFromPhone = false;

	FString Event = PendingEventOnPickup;
	if (Event.IsEmpty())
	{
		Event = PickupEvent();
	}
	if (Fud->IsAgentReady())
	{
		Fud->SendEvent(Event);
		PendingEventOnPickup.Reset();
	}
	else
	{
		PendingEventOnPickup = Event;
	}
}

void ASMFactoryGameMode::FudReturnToPhone(const FString& Event)
{
	if (bGameOver || !Fud) return;
	if (CallState != ESMCallState::Connected)
	{
		// The player hung up while he was busy: he just stands around.
		if (!Event.IsEmpty()) Remember(FString(TEXT("Earlier: ")) + Event);
		return;
	}
	PendingEventOnPickup = Event.IsEmpty() ? FString(TEXT("You came back to the phone.")) : Event + TEXT(" You went back and picked up the phone to tell the caller.");
	Fud->AnswerPhone(StagePhone());
}

// ── Actions ───────────────────────────────────────────────────────────────────

void ASMFactoryGameMode::AddWalkTo(TArray<FFudStep>& Steps, ASMInteractable* Target, UAnimSequence* UseAnim, float UseTime)
{
	if (!Target) return;
	const FTransform T = Target->GetStandTransform();
	Steps.Add(FFudStep::MoveTo(T.GetLocation()));
	Steps.Add(FFudStep::Face(T.Rotator()));
	if (UseAnim) Steps.Add(FFudStep::PlayAnim(UseAnim, UseTime));
}

FString ASMFactoryGameMode::PickupEvent() const
{
	if (Stage == ESMStage::BreakRoom && Memory.IsEmpty())
		return TEXT("You answered the break room phone. [SAY] Hi, I'm Fud from the tour group. Did the bus leave without me?");
	if (Stage == ESMStage::Control && HasFudTrust())
		return TEXT("You picked up the phone. Say just this: Granny always said I'd know a friend. You cheered me on back there. I'll be brave for you.");
	if (Stage == ESMStage::Control && !bFudPersuaded)
		return TEXT("You picked up the phone. Tell the caller you're afraid to touch Mr. Grubb's things. Ask if Granny would want you to help.");
	return TEXT("You picked up the ringing phone. Answer it.");
}

bool ASMFactoryGameMode::OnFudIntent(const FFudIntent& Intent)
{
	// Only classified social turns affect trust. Repetition cannot farm it.
	if (Stage != ESMStage::Control)
	{
		if (Intent.Id == TEXT("common.granny") && !bMentionedGranny)
		{
			bMentionedGranny = true;
			Remember(TEXT("The caller talked to you about Granny."));
		}
		if (Intent.Id == TEXT("common.praise") && !bEncouraged)
		{
			bEncouraged = true;
			Remember(TEXT("The caller praised you and it made you feel brave."));
		}
		if (Intent.Id == TEXT("common.insult") && bEncouraged)
		{
			bEncouraged = false;
			Remember(TEXT("Then the caller hurt your feelings and you lost your nerve."));
		}
		return true;
	}
	if (Intent.Id == TEXT("s4.persuade") || !Intent.Action.IsEmpty()) bRetryReady = Intent.Id == TEXT("s4.persuade");
	if (!Intent.Action.IsEmpty() && bFudPersuaded) RefusedIntent.Reset();
	if (bFudPersuaded) return true;
	auto Persuade = [this]()
	{
		bFudPersuaded = true;
		if (Fud) Fud->Reassure();
		SaveProgress();
	};
	if (Intent.Id == TEXT("s4.persuade")) { Persuade(); return true; }
	if (Intent.Action.IsEmpty() || Intent.Action == TEXT("walk_to")) return true;
	// He refuses (his line comes from the intent's refuse_lines). After a couple of asks he gives in for next time.
	RefusedIntent = Intent.Id;
	if (++FudRefusals >= 2) Persuade();
	UE_LOG(LogSimpleminded, Log, TEXT("[FUD] too scared to %s (refusal %d)"), *Intent.Action, FudRefusals);
	return false;
}

const FFudIntent* ASMFactoryGameMode::TakeRetryIntent()
{
	if (!bRetryReady || RefusedIntent.IsEmpty() || !bFudPersuaded) return nullptr;
	bRetryReady = false;
	const FFudIntent* I = SMFudScript::Find(RefusedIntent);
	RefusedIntent.Reset();
	if (I) UE_LOG(LogSimpleminded, Log, TEXT("[FUD] talked round: now doing %s"), *I->Action);
	return I;
}

void ASMFactoryGameMode::ExecuteFudActions(const TArray<FFudAction>& Actions)
{
	for (const FFudAction& A : Actions)
	{
		FString Args;
		for (const TPair<FString, FString>& KV : A.Args) Args += FString::Printf(TEXT(" %s=%s"), *KV.Key, *KV.Value);
		UE_LOG(LogSimpleminded, Log, TEXT("[ACTION] %s%s"), *A.Name, *Args);
	}
	if (bGameOver || !Fud || Actions.Num() == 0) return;
	if (!Fud->IsOnPhone()) return;

	TArray<FFudStep> Steps;
	bool bLeaves = false;

	// Put the receiver down on the cradle (the line stays open). With the walkie-talkie he just lowers it.
	const bool bRadio = Fud->HasRadio();
	Steps.Add(FFudStep::Do([this, bRadio]()
	{
		bFudAwayFromPhone = true;
		if (bRadio) { Fud->LowerRadio(); return; }
		Fud->HangUp(false);
		Notice(TEXT("(Fud set the receiver down. You hear footsteps...)"));
	}));

	for (const FFudAction& A : Actions)
	{
		FString Event;
		bool bThisLeaves = false;
		// Each action's outcome is decided when it executes (state can change between actions).
		TArray<FFudStep> ActionSteps;
		DoAction(A, ActionSteps, Event, bThisLeaves);
		Steps.Append(MoveTemp(ActionSteps));
		if (bThisLeaves) { bLeaves = true; break; }
	}

	if (!bLeaves)
	{
		Steps.Add(FFudStep::Do([this]()
		{
			FString All;
			TArray<FString> Lines = MoveTemp(PendingEventLines);
			PendingEventLines.Reset();
			All = FString::Join(Lines, TEXT(" "));
			const bool bWin = bPowerOn && bAlarmArmed && bValveOpen && Stage == ESMStage::Control;
			if (bWin)
			{
				All += TEXT(" The power is on, the fire alarm is armed and the sprinklers are ready: everything the caller asked for is done! You feel like a real hero.");
				bWinPending = true;
				WinCountdown = 14.f;
			}
			if (Fud->HasRadio())
			{
				// Over the walkie-talkie he tells the caller right where he stands.
				bFudAwayFromPhone = false;
				Fud->StartRadio();
				if (!All.IsEmpty()) Fud->SendEvent(All);
				return;
			}
			FudReturnToPhone(All);
		}));
	}
	Fud->RunSteps(MoveTemp(Steps));
}

void ASMFactoryGameMode::DoAction(const FFudAction& A, TArray<FFudStep>& Steps, FString& OutEvent, bool& bOutLeavesStage)
{
	AFudCharacter* F = Fud;
	auto Anim = [F](const TCHAR* Key) { return F->GetAnim(Key); };
	auto Report = [this](const FString& Line) { PendingEventLines.Add(Line); };
	const FString Name = A.Name;

	// Generic: walk over to a named spot and look around.
	if (Name == TEXT("walk_to"))
	{
		const FString Place = A.Arg(TEXT("place")).ToLower();
		static const TPair<const TCHAR*, const TCHAR*> Spots[] = {
			{ TEXT("couch"), TEXT("s1_couch") }, { TEXT("vending"), TEXT("s1_vending") }, { TEXT("locker"), TEXT("s1_lockers") },
			{ TEXT("kitchen"), TEXT("s1_kitchen") }, { TEXT("counter"), TEXT("s1_kitchen") },
			{ TEXT("conveyor"), TEXT("s2_conveyor") }, { TEXT("belt"), TEXT("s2_conveyor") }, { TEXT("box"), TEXT("s2_boxes") }, { TEXT("clock"), TEXT("s2_clock") },
			{ TEXT("kettle"), TEXT("s3_kettle") }, { TEXT("taffy"), TEXT("s3_taffy") }, { TEXT("steam"), TEXT("s3_steam") }, { TEXT("pipe"), TEXT("s3_steam") },
			{ TEXT("portrait"), TEXT("s4_portrait") }, { TEXT("picture"), TEXT("s4_portrait") }, { TEXT("screen"), TEXT("s4_screens") },
			{ TEXT("tv"), TEXT("s4_screens") }, { TEXT("gas"), TEXT("s4_gascan") }, { TEXT("can"), TEXT("s4_gascan") },
		};
		const FString Prefix = FString::Printf(TEXT("s%d_"), SMGameData::RoomNumber(Stage));
		ASMWaypoint* W = nullptr;
		for (const auto& S : Spots)
		{
			if (Place.Contains(S.Key) && FString(S.Value).StartsWith(Prefix)) { W = FindWaypoint(S.Value); break; }
		}
		if (!W)
		{
			Steps.Add(FFudStep::PlayAnim(Anim(TEXT("LookAround"))));
			Steps.Add(FFudStep::Do([Report, Place]() { Report(FString::Printf(TEXT("You looked around for the %s but couldn't find one in this room."), *Place)); }));
			return;
		}
		Steps.Add(FFudStep::MoveTo(W->GetActorLocation()));
		Steps.Add(FFudStep::Face(W->GetActorRotation()));
		Steps.Add(FFudStep::PlayAnim(Anim(TEXT("LookAround"))));
		FString Flavor = TEXT("Nothing special happened.");
		if (Place.Contains(TEXT("gas")) || Place.Contains(TEXT("can")))
			Flavor = TEXT("It's a red gas can, full, and it smells like a car. Somebody left it right here in the control room. Weird, but Mr. Grubb must be planning a cookout.");
		else if (Place.Contains(TEXT("portrait")) || Place.Contains(TEXT("picture")))
			Flavor = TEXT("Mr. Grubb's painted face smiles down at you. His eyes seem to follow you. You feel like you're being a bad boy in here.");
		else if (Place.Contains(TEXT("screen")) || Place.Contains(TEXT("tv")))
			Flavor = TEXT("The old TV screens show grey pictures of empty factory rooms. You waved at one.");
		else if (Place.Contains(TEXT("kettle")))
			Flavor = TEXT("The giant kettle smells like warm chocolate. You licked a little drip off the side. Delicious.");
		else if (Place.Contains(TEXT("vending")))
			Flavor = TEXT("The candy machine is full of Sugarbelle candy behind the glass. Your tummy rumbled.");
		Steps.Add(FFudStep::Do([Report, Place, Flavor]() { Report(FString::Printf(TEXT("You walked over to the %s and looked around. %s"), *Place, *Flavor)); }));
		return;
	}

	switch (Stage)
	{
	// ── Stage 1 ──
	case ESMStage::BreakRoom:
		if (Name == TEXT("go_through_door"))
		{
			ASMInteractable* Door = Find(TEXT("door_packing"));
			AddWalkTo(Steps, Door, Anim(TEXT("TryDoor")), 1.1f);
			Steps.Add(FFudStep::Do([Door]() { if (Door) Door->SetOn(true); }));
			Steps.Add(FFudStep::Wait(0.6f));
			if (ASMWaypoint* W = FindWaypoint(TEXT("s2_entry"))) Steps.Add(FFudStep::MoveTo(W->GetActorLocation()));
			Steps.Add(FFudStep::Do([this, Door]()
			{
				if (Door) Door->SetOn(false);
				Remember(TEXT("The caller woke you up in the break room and led you through the door to the Packing Floor."));
				StageCleared();
			}));
			bOutLeavesStage = true;
		}
		else if (Name == TEXT("get_candy"))
		{
			ASMInteractable* M = Find(TEXT("vending"));
			AddWalkTo(Steps, M, Anim(TEXT("Knock")), 1.8f);
			Steps.Add(FFudStep::Do([M]() { if (M) M->SetOn(!M->IsOn()); }));
			Steps.Add(FFudStep::PlayAnim(Anim(TEXT("Eat")), 2.5f));
			Steps.Add(FFudStep::Do([this, Report]()
			{
				++CandyCount;
				Report(CandyCount == 1
					? TEXT("You whacked the candy machine and a pack of Sugarbelle Taffy Twists fell out! You ate the whole thing. Yum!")
					: TEXT("You whacked the candy machine again but nothing came out this time. It's empty. Aw shucks."));
			}));
		}
		else if (Name == TEXT("lie_down"))
		{
			ASMWaypoint* W = FindWaypoint(TEXT("s1_start"));
			if (W) Steps.Add(FFudStep::MoveTo(W->GetActorLocation()));
			if (W) Steps.Add(FFudStep::Face(W->GetActorRotation()));
			Steps.Add(FFudStep::PlayAnim(Anim(TEXT("SitDown"))));
			Steps.Add(FFudStep::Do([this]()
			{
				Fud->FallAsleep();
				CallState = ESMCallState::Idle;
				Remember(TEXT("You took another nap on the couch while the caller was talking. Oops."));
				FSMSubtitle S; S.Text = TEXT("(Fud went back to sleep. The line is dead. Call again.)"); S.Color = ColSystem;
				OnSubtitle.Broadcast(S);
			}));
			bOutLeavesStage = true; // ends the action chain without returning to the phone
		}
		break;

	// ── Stage 2 ──
	case ESMStage::Packing:
		if (Name == TEXT("enter_door_code"))
		{
			const FString Code = OnlyDigits(A.Arg(TEXT("code")));
			ASMInteractable* Pad = Find(TEXT("keypad"));
			AddWalkTo(Steps, Pad, Anim(TEXT("WorkMid")), 2.2f);
			Steps.Add(FFudStep::Do([this, Pad, Code, Report]()
			{
				if (Code.IsEmpty())
				{
					PlayCue(TEXT("STG_Wrong"));
					Report(TEXT("You stood at the keypad but didn't know which numbers to push, so you didn't push any."));
					return;
				}
				FString Spaced;
				for (TCHAR C : Code) { Spaced.AppendChar(C); Spaced.AppendChar(' '); }
				Spaced.TrimEndInline();
				if (Code == TEXT("4719"))
				{
					bKitchenUnlocked = true;
					if (Pad) Pad->SetOn(true);
					if (ASMInteractable* Door = Find(TEXT("door_kitchen"))) Door->bLocked = false;
					Remember(TEXT("The caller told you the secret code 4 7 1 9 and you unlocked the kitchen door with it."));
					Report(FString::Printf(TEXT("You typed %s on the keypad. Beep boop... the little light turned GREEN and the kitchen door went CLICK! It's unlocked!"), *Spaced));
					SaveProgress();
				}
				else
				{
					++WrongCodeCount;
					PlayCue(TEXT("STG_Wrong"));
					if (Pad) Pad->PlayFail();
					Report(FString::Printf(TEXT("You typed %s on the keypad, but it just went BZZZT and the little light stayed red. Wrong numbers, I guess."), *Spaced));
				}
			}));
		}
		else if (Name == TEXT("go_through_door"))
		{
			ASMInteractable* Door = Find(TEXT("door_kitchen"));
			if (!bKitchenUnlocked)
			{
				AddWalkTo(Steps, Door, Anim(TEXT("TryDoor")), 2.f);
				Steps.Add(FFudStep::Do([this, Door, Report]()
				{
					PlayCue(TEXT("STG_Wrong"));
					if (Door) Door->PlayFail();
					Report(TEXT("You pulled and pulled on the kitchen door but it's locked tight. The keypad next to it has a little red light."));
				}));
				return;
			}
			AddWalkTo(Steps, Door, Anim(TEXT("TryDoor")), 1.1f);
			Steps.Add(FFudStep::Do([Door]() { if (Door) Door->SetOn(true); }));
			Steps.Add(FFudStep::Wait(0.6f));
			if (ASMWaypoint* W = FindWaypoint(TEXT("s3_entry"))) Steps.Add(FFudStep::MoveTo(W->GetActorLocation()));
			Steps.Add(FFudStep::Do([this, Door]()
			{
				if (Door) Door->SetOn(false);
				Remember(TEXT("Then you went through the kitchen door into the Kettle Room."));
				StageCleared();
			}));
			bOutLeavesStage = true;
		}
		else if (Name == TEXT("look_at_whiteboard"))
		{
			AddWalkTo(Steps, Find(TEXT("whiteboard")), Anim(TEXT("Scratch")), 3.f);
			Steps.Add(FFudStep::Do([Report]()
			{
				Report(TEXT("You squinted at the whiteboard. It's all squiggles to you. The big squiggles look like a little flag, then a bendy stick, "
					"then a plain stick, then a lollipop. There's a drawing of a frowny face too."));
			}));
		}
		else if (Name == TEXT("eat_jelly_beans"))
		{
			ASMWaypoint* W = FindWaypoint(TEXT("s2_beans"));
			if (W) Steps.Add(FFudStep::MoveTo(W->GetActorLocation()));
			Steps.Add(FFudStep::PlayAnim(Anim(TEXT("CrouchIn"))));
			Steps.Add(FFudStep::PlayAnim(Anim(TEXT("Crouch")), 2.5f, true));
			Steps.Add(FFudStep::PlayAnim(Anim(TEXT("CrouchOut"))));
			Steps.Add(FFudStep::Do([Report]() { Report(TEXT("You picked up a handful of jelly beans off the floor and ate them. A little dusty, but still good. One was popcorn flavor.")); }));
		}
		break;

	// ── Stage 3 ──
	case ESMStage::Kettle:
		if (Name == TEXT("pull_lever"))
		{
			const FString Color = A.Arg(TEXT("color")).ToLower();
			const FString Which = Color.Contains(TEXT("red")) ? TEXT("red") : Color.Contains(TEXT("blue")) ? TEXT("blue") : Color.Contains(TEXT("yellow")) ? TEXT("yellow") : FString();
			ASMInteractable* Panel = Find(TEXT("lever_panel"));
			AddWalkTo(Steps, Panel, Anim(TEXT("Work")), 1.6f);
			Steps.Add(FFudStep::Do([this, Which, Color, Report]()
			{
				if (Which.IsEmpty())
				{
					PlayCue(TEXT("STG_Wrong"));
					Report(FString::Printf(TEXT("You looked for a %s lever but there are only red, blue and yellow ones. You didn't pull anything."), *Color));
					return;
				}
				ASMInteractable* Lever = Find(FName(*(TEXT("lever_") + Which)));
				if (Which == TEXT("red"))
				{
					if (Lever) Lever->SetOn(true);
					if (ASMInteractable* Vent = Find(TEXT("steam_vent"))) Vent->SetOn(true);
					PlayCue(TEXT("STG_Wrong"));
					Report(TEXT("You pulled the red lever and a pipe went FWOOOSH and blew a big cloud of hot steam right next to you! You jumped a foot in the air. The lever popped back up."));
					FTimerHandle H;
					GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
					{
						if (ASMInteractable* L = Find(TEXT("lever_red"))) L->SetOn(false);
						if (ASMInteractable* V = Find(TEXT("steam_vent"))) V->SetOn(false);
					}), 5.f, false);
				}
				else if (Which == TEXT("yellow"))
				{
					const bool bOn = Lever ? !Lever->IsOn() : true;
					if (Lever) Lever->SetOn(bOn);
					if (ASMInteractable* T = Find(TEXT("taffy"))) T->SetOn(bOn);
					Report(bOn ? TEXT("You pulled the yellow lever and the big yellow machine started going round and round, stretching pink taffy. Ooh, pretty!")
						: TEXT("You pulled the yellow lever again and the taffy machine stopped."));
				}
				else
				{
					if (Lever) Lever->SetOn(true);
					if (!bShutterOpen)
					{
						bShutterOpen = true;
						if (ASMInteractable* S = Find(TEXT("shutter"))) S->SetOn(true);
						Remember(TEXT("The caller helped you open the big metal shutter with the blue lever."));
						Report(TEXT("You pulled the blue lever and the big metal door across the room went RRRRATTLE and rolled all the way up! There's a room behind it with a sign."));
						bPatrolQueued = true; // Grubb heard that: he starts his rounds once Fud has told the caller
						SaveProgress();
					}
					else
					{
						Report(TEXT("You pulled the blue lever but the big metal door is already open."));
					}
				}
			}));
		}
		else if (Name == TEXT("go_through_shutter") || Name == TEXT("go_through_door"))
		{
			ASMInteractable* Shutter = Find(TEXT("shutter"));
			if (!bShutterOpen)
			{
				AddWalkTo(Steps, Shutter, Anim(TEXT("TryDoor")), 2.f);
				Steps.Add(FFudStep::Do([this, Report]() { PlayCue(TEXT("STG_Wrong")); Report(TEXT("You tried to lift the big metal door but it's shut tight and way too heavy. There must be a button or something.")); }));
				return;
			}
			// Someone is coming the other way: Grubb's rounds start right after (see bPatrolQueued).
			AddWalkTo(Steps, Shutter, Anim(TEXT("LookAround")), 2.f);
			Steps.Add(FFudStep::Do([this, Report]()
			{
				bPatrolQueued = true;
				Report(TEXT("You started through the shutter but heard big heavy footsteps and a jingling key ring coming from the other side! Someone's coming! You scurried back."));
			}));
		}
		break;

	// ── Phase 3b: Grubb's rounds ──
	case ESMStage::Patrol:
		if (Name == TEXT("hide"))
		{
			const FVector Spot = HideSpot(A.Arg(TEXT("place")));
			const FVector Shutter = BV(33.9f, -3.0f);
			Steps.Add(FFudStep::MoveTo(Spot));
			Steps.Add(FFudStep::Face((Spot - Shutter).GetSafeNormal2D().Rotation()));
			Steps.Add(FFudStep::PlayAnim(Anim(TEXT("CrouchIn"))));
			Steps.Add(FFudStep::Do([this]()
			{
				bFudHidden = true;
				Notice(TEXT("(Fud is crouched down out of sight. Not a sound now.)"));
			}));
			Steps.Add(FFudStep::PlayAnim(Anim(TEXT("Crouch")), 600.f, true));
			bOutLeavesStage = true; // he stays hidden; Grubb's visit decides what happens next
		}
		else if (Name == TEXT("go_through_shutter"))
		{
			AddWalkTo(Steps, Find(TEXT("shutter")), Anim(TEXT("Nervous")), 1.5f);
			Steps.Add(FFudStep::Do([Report]()
			{
				Report(TEXT("You tiptoed to the shutter but the big heavy footsteps and the jingling key ring are getting closer! You scurried back."));
			}));
		}
		break;

	// ── Phase 3c: lights out ──
	case ESMStage::Blackout:
		if (Name == TEXT("move_steps"))
		{
			FString Feel;
			PlanMoves(A.Arg(TEXT("said")), Steps, Feel);
			Steps.Add(FFudStep::Do([Report, Feel]() { Report(Feel); }));
		}
		else if (Name == TEXT("go_through_shutter"))
		{
			ASMInteractable* Shutter = Find(TEXT("shutter"));
			// A named destination uses the same navmesh guidance as the other rooms.
			// Manual radio directions still allow individual turns and steps.
			if (!Shutter) return;
			Notice(TEXT("Guiding Fud through the shutter to Control..."));
			Steps.Add(FFudStep::MoveTo(Shutter->GetStandTransform().GetLocation()));
			if (ASMWaypoint* W = FindWaypoint(TEXT("s4_entry"))) Steps.Add(FFudStep::MoveTo(W->GetActorLocation()));
			Steps.Add(FFudStep::Do([this]()
			{
				Remember(TEXT("The caller talked you through the dark kitchen on Mr. Grubb's walkie-talkie, and you walked through the shutter into Mr. Grubb's control room, where you're not supposed to touch anything."));
				StageCleared();
			}));
			bOutLeavesStage = true;
		}
		break;

	// ── Stage 4 ──
	case ESMStage::Control:
		if (Name == TEXT("flip_main_breaker"))
		{
			ASMInteractable* B = Find(TEXT("breaker"));
			AddWalkTo(Steps, B, Anim(TEXT("Work")), 1.8f);
			Steps.Add(FFudStep::Do([this, B, Report]()
			{
				if (bPowerOn) { Report(TEXT("The big red handle is already up.")); return; }
				bPowerOn = true;
				if (B) B->SetOn(true);
				SetPowerLights(true);
				Remember(TEXT("You turned the main power back on in the control room."));
				Report(TEXT("You pushed the big red handle up. KA-CHUNK! The lights flickered on and all the old TV screens started humming."));
				SaveProgress();
			}));
		}
		else if (Name == TEXT("search_desk_drawer"))
		{
			ASMInteractable* D = Find(TEXT("desk_drawer"));
			AddWalkTo(Steps, D, Anim(TEXT("WorkMid")), 2.2f);
			Steps.Add(FFudStep::Do([this, D, Report]()
			{
				if (bHasKey) { Report(TEXT("You looked in the drawer again. Just paper clips and a sticky old peppermint.")); return; }
				bHasKey = true;
				if (D) D->SetOn(true);
				if (ASMInteractable* K = Find(TEXT("alarm_key"))) K->SetActorHiddenInGame(true);
				Remember(TEXT("You took a little key on a red ALARM tag from Mr. Grubb's desk drawer. It's in your pocket."));
				Report(TEXT("You opened Mr. Grubb's desk drawer. There's a little silver key on a red tag, and a note with squiggles on it. You put the key in your pocket."));
				SaveProgress();
			}));
		}
		else if (Name == TEXT("turn_alarm_key"))
		{
			ASMInteractable* P = Find(TEXT("alarm_panel"));
			AddWalkTo(Steps, P, Anim(TEXT("WorkMid")), 2.f);
			Steps.Add(FFudStep::Do([this, P, Report]()
			{
				if (bAlarmArmed) { Report(TEXT("The fire alarm panel already has its green light on.")); return; }
				if (!bHasKey) { PlayCue(TEXT("STG_Wrong")); if (P) P->PlayFail(); Report(TEXT("The fire alarm panel has a little keyhole, but you don't have a key. You tried your house key but it doesn't fit.")); return; }
				if (!bPowerOn) { PlayCue(TEXT("STG_Wrong")); if (P) P->PlayFail(); Report(TEXT("You put the little key in the fire alarm panel and turned it, but nothing happened. The panel is all dark, like it's not plugged in or something. You took the key back out.")); return; }
				bAlarmArmed = true;
				if (P) P->SetOn(true);
				Remember(TEXT("You armed the fire alarm with the key."));
				Report(TEXT("You put the little key in the fire alarm panel and turned it. Click! A green light came on and the panel beeped."));
				SaveProgress();
			}));
		}
		else if (Name == TEXT("open_sprinkler_valve"))
		{
			ASMInteractable* V = Find(TEXT("valve"));
			AddWalkTo(Steps, V, Anim(TEXT("Work")), 3.2f);
			Steps.Add(FFudStep::Do([this, V, Report]()
			{
				if (bValveOpen) { Report(TEXT("The big red wheel won't turn any more. It's all the way open.")); return; }
				bValveOpen = true;
				if (V) V->SetOn(true);
				Remember(TEXT("You opened the red sprinkler valve wheel."));
				Report(TEXT("You turned the big red wheel round and round and round. Whew! Water gurgled through the pipes up in the ceiling."));
				SaveProgress();
			}));
		}
		break;
	default: break;
	}

	if (Steps.Num() == 0)
	{
		Steps.Add(FFudStep::PlayAnim(Anim(TEXT("Shrug"))));
		Steps.Add(FFudStep::Do([Report, Name]() { Report(FString::Printf(TEXT("You wanted to %s but there's no way to do that here, so you just shrugged."), *Name.Replace(TEXT("_"), TEXT(" ")))); }));
	}
}

void ASMFactoryGameMode::StageCleared()
{
	CallState = ESMCallState::Idle;
	bFudAwayFromPhone = false;
	PendingEventLines.Reset();
	if (HangupSound) UGameplayStatics::PlaySound2D(this, HangupSound);
	const int32 Next = (int32)Stage + 1;
	if (Next >= (int32)ESMStage::Count) return;
	FSMSubtitle S;
	S.Text = TEXT("(Fud left the room. The line went dead.)");
	S.Color = ColSystem;
	OnSubtitle.Broadcast(S);
	PlayCue(TEXT("STG_StageClear"));
	EnterStage((ESMStage)Next, false);
}

// ── Win / lose ────────────────────────────────────────────────────────────────

void ASMFactoryGameMode::FinishGame(bool bWon)
{
	if (bGameOver) return;
	bGameOver = true;
	UE_LOG(LogSimpleminded, Log, TEXT("[END] won=%d power=%d alarm=%d valve=%d"), bWon, bPowerOn, bAlarmArmed, bValveOpen);
	if (Music) Music->FadeOut(1.f, 0.f);
	if (AmbientAudio) AmbientAudio->FadeOut(1.f, 0.f);
	MusicGain = 1.f;
	// A cinematic with its own mixed soundtrack carries the score; otherwise play the cue here.
	if (!FPackageName::DoesPackageExist(bWon ? TEXT("/Game/Audio/Cinematics/Ending_Win_Mix") : TEXT("/Game/Audio/Cinematics/Ending_Lose_Mix")))
		PlayCue(bWon ? TEXT("MUS_Win") : TEXT("MUS_Lose"));
	if (Fud) Fud->InterruptSpeech();
	if (VoiceAudio) VoiceAudio->Stop();
	if (RingAudio) RingAudio->Stop();
	if (ASMPhone* Phone = StagePhone()) Phone->StopRinging();
	if (USMGameInstance* GI = USMGameInstance::Get(this))
	{
		USMSaveGame* S = GI->GetSave();
		if (bWon)
		{
			++S->Wins;
			const float Used = TotalTime - TimeRemaining;
			if (S->BestTimeSeconds <= 0.f || Used < S->BestTimeSeconds) S->BestTimeSeconds = Used;
		}
		else
		{
			++S->Losses;
		}
		GI->ClearRun();
	}
	OnGameOver.Broadcast(bWon);
}

void ASMFactoryGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
#if !UE_BUILD_SHIPPING
	if (CaptureHandle.IsValid() && FPlatformTime::Seconds() >= NextCapture)
	{
		NextCapture = FMath::Max(NextCapture + 1.0 / 30., FPlatformTime::Seconds());
		FScreenshotRequest::RequestScreenshot(true);
		static const bool bCoverage = FParse::Param(FCommandLine::Get(), TEXT("smreel")) && !FParse::Param(FCommandLine::Get(), TEXT("smnocover"));
		if (bCoverage) CaptureCoverage();
	}
#endif
	if (bGameOver || bIntroPlaying) return;

	if (Music)
	{
		MusicSeconds += DeltaSeconds;
		const bool bTalking = (Fud && Fud->IsBusyTalking()) ||
			(VoiceAudio && VoiceAudio->IsPlaying());
		MusicGain = FMath::FInterpTo(MusicGain, bTalking ? 0.32f : 1.f, DeltaSeconds, bTalking ? 12.f : 2.f);
		Music->SetVolumeMultiplier(MusicGain);
		if (!bUrgentMusic && TimeRemaining <= 300.f) StartMusic(true);
	}

	// The clock only runs once the hint for stage 1 has started (gives the player a moment).
	if (bHintPlayedThisStage || Stage != ESMStage::BreakRoom)
	{
		const float Prev = TimeRemaining;
		TimeRemaining = FMath::Max(0.f, TimeRemaining - DeltaSeconds);
		for (int32 M : { 20, 10, 5, 1 })
		{
			if (Prev > M * 60.f && TimeRemaining <= M * 60.f && !WarningsPlayed.Contains(M))
			{
				WarningsPlayed.Add(M);
				PlayCue(TEXT("STG_TimeWarning"));
				Say(TEXT("THE OVERSEER"), SMGameData::TimeWarningText(M), ColDemon, LoadSound(SMGameData::TimeWarningSound(M)));
			}
		}
		if (TimeRemaining <= 0.f)
		{
			FinishGame(false);
			return;
		}
	}

	if (bPendingHint)
	{
		HintDelay -= DeltaSeconds;
		if (HintDelay <= 0.f)
		{
			bPendingHint = false;
			PlayHint(false);
		}
	}
	const bool bOverseerSpeaking = bPendingHint || (VoiceAudio && VoiceAudio->IsPlaying());

	// Over the walkie-talkie a pending event is told once the Overseer has finished.
	if (Fud && Fud->HasRadio() && !PendingEventOnPickup.IsEmpty() && Fud->IsOnPhone() && Fud->IsAgentReady()
		&& !bOverseerSpeaking && !Fud->IsBusyTalking() && !Fud->IsRunningSteps())
	{
		Fud->SendEvent(PendingEventOnPickup);
		PendingEventOnPickup.Reset();
	}

	// The shutter is open: Grubb heard it. His rounds begin once Fud has finished telling the caller.
	if (bPatrolQueued && Stage == ESMStage::Kettle && Fud)
	{
		const bool bSettled = !Fud->IsRunningSteps() && !Fud->IsBusyTalking() && !Fud->IsCommittingAction();
		PatrolQueueDelay = bSettled ? PatrolQueueDelay + DeltaSeconds : 0.f;
		if (PatrolQueueDelay > 1.5f)
		{
			bPatrolQueued = false;
			PatrolQueueDelay = 0.f;
			bKeepCallOnStageChange = true;
			EnterStage(ESMStage::Patrol, false);
			bKeepCallOnStageChange = false;
		}
	}
	// Fud hears the footsteps too, once the Overseer has said his piece.
	if (Stage == ESMStage::Patrol && !bFootstepsTold && bHintPlayedThisStage && !bOverseerSpeaking && Fud && Fud->IsOnPhone()
		&& CallState == ESMCallState::Connected && Fud->IsAgentReady() && !Fud->IsBusyTalking() && PatrolPhase == EPatrol::Waiting)
	{
		bFootstepsTold = true;
		Fud->SendEvent(TEXT("Footsteps approaching. [SAY] I can hear his keys. Where should I hide?"));
	}
	TickPatrol(DeltaSeconds);

	VisibilityClock += DeltaSeconds;
	if (VisibilityClock >= 0.25f)
	{
		VisibilityClock = 0.f;
		UpdateFudVisibility();
	}

	if (bWinPending)
	{
		WinCountdown -= DeltaSeconds;
		// Let Fud finish his triumphant line, but don't wait forever.
		if (WinCountdown <= 0.f || (WinCountdown < 9.f && Fud && !Fud->IsBusyTalking()))
		{
			bWinPending = false;
			FinishGame(true);
			return;
		}
	}

	// Busy callers can still reach him as soon as his current action ends.
	if (CallState == ESMCallState::Ringing && !bAnswerStarted) TryAnswerCall();

	SaveClock += DeltaSeconds;
	if (SaveClock > 30.f)
	{
		SaveClock = 0.f;
		SaveProgress();
	}
}

// ── Cameras ───────────────────────────────────────────────────────────────────

void ASMFactoryGameMode::SelectCamera(int32 Index)
{
	if (StageCameras.Num() == 0) return;
	ActiveCamera = (Index % StageCameras.Num() + StageCameras.Num()) % StageCameras.Num();
#if !UE_BUILD_SHIPPING
	if (CaptureHandle.IsValid() && StageCameras[ActiveCamera])
		UE_LOG(LogSimpleminded, Log, TEXT("[Reel] view %s at %.3f"), *StageCameras[ActiveCamera]->CameraId.ToString(), FPlatformTime::Seconds() - RecordingStart);
#endif
	if (ASMPlayerController* PC = Cast<ASMPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		PC->ViewCamera(StageCameras[ActiveCamera]);
	}
}

void ASMFactoryGameMode::CycleCamera(int32 Delta)
{
	SelectCamera(ActiveCamera + Delta);
}

// ── Grubb's rounds ────────────────────────────────────────────────────────────

FVector ASMFactoryGameMode::HideSpot(const FString& Place) const
{
	// Behind the kettle or the taffy machine, on the side away from the shutter.
	const FString P = Place.ToLower();
	const FVector Kettle = BV(24.6f, 1.1f), Taffy = BV(22.9f, -2.3f);
	FVector Spot;
	if (P.Contains(TEXT("taffy")) || P.Contains(TEXT("yellow")) || P.Contains(TEXT("machine"))) Spot = Taffy;
	else if (P.Contains(TEXT("kettle")) || P.Contains(TEXT("pot")) || P.Contains(TEXT("chocolate"))) Spot = Kettle;
	else Spot = Fud && FVector::Dist2D(Fud->GetActorLocation(), Taffy) < FVector::Dist2D(Fud->GetActorLocation(), Kettle) ? Taffy : Kettle;
	FNavLocation OnNav;
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
		if (Nav->ProjectPointToNavigation(Spot, OnNav, FVector(150.f, 150.f, 300.f))) return OnNav.Location;
	return Spot;
}

void ASMFactoryGameMode::PoseGrubb(const FVector& Location, float Yaw, UAnimSequence* Anim, float Rate)
{
	if (!Grubb)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Grubb = GetWorld()->SpawnActor<ASkeletalMeshActor>(Location, FRotator::ZeroRotator, Params);
		if (!Grubb) return;
		USkeletalMeshComponent* C = Grubb->GetSkeletalMeshComponent();
		C->SetMobility(EComponentMobility::Movable);
		C->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Fud/Male_Adult_04.Male_Adult_04")));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		// A big dark shape behind a flashlight: the cameras never get a good look at Mr. Grubb.
		if (UMaterialInterface* Dark = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Silhouette.M_Silhouette")))
			for (int32 i = 0; i < C->GetNumMaterials(); ++i) C->SetMaterial(i, Dark);
		Grubb->SetActorScale3D(FVector(1.14f));
		GrubbLamp = GetWorld()->SpawnActor<ASpotLight>(Location, FRotator::ZeroRotator, Params);
		if (GrubbLamp)
		{
			USpotLightComponent* L = GrubbLamp->SpotLightComponent;
			L->SetMobility(EComponentMobility::Movable);
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetIntensity(1400.f);
			L->SetLightColor(FLinearColor(1.f, 0.93f, 0.78f));
			L->SetInnerConeAngle(9.f);
			L->SetOuterConeAngle(17.f);
			L->SetAttenuationRadius(1800.f);
			L->SetCastShadows(true);
		}
	}
	Grubb->SetActorHiddenInGame(false);
	Grubb->SetActorLocationAndRotation(Location, FRotator(0.f, Yaw - 90.f, 0.f)); // the mesh faces +Y
	USkeletalMeshComponent* C = Grubb->GetSkeletalMeshComponent();
	if (Anim && GrubbAnim != Anim)
	{
		GrubbAnim = Anim;
		C->PlayAnimation(Anim, true);
	}
	C->SetPlayRate(Rate);
	if (GrubbLamp)
	{
		GrubbLamp->SetActorHiddenInGame(false);
		GrubbLamp->SpotLightComponent->SetVisibility(true);
	}
}

void ASMFactoryGameMode::BeginGrubbVisit()
{
	PatrolPhase = EPatrol::Inside;
	GrubbClock = 0.f;
	if (ASMPhone* P = StagePhone()) P->StopRinging();
	Notice(TEXT("(Heavy footsteps. A flashlight sweeps through the shutter...)"));
	UE_LOG(LogSimpleminded, Log, TEXT("[PATROL] Grubb comes in (hidden=%d call=%d talking=%d)"), bFudHidden, (int32)CallState, Fud && Fud->IsBusyTalking());
}

void ASMFactoryGameMode::EndGrubbVisit(bool bCaught)
{
	if (Grubb) Grubb->SetActorHiddenInGame(true);
	if (GrubbLamp) GrubbLamp->SpotLightComponent->SetVisibility(false);
	GrubbAnim = nullptr;
	UE_LOG(LogSimpleminded, Log, TEXT("[PATROL] Grubb leaves (caught=%d)"), bCaught);
	if (!bCaught)
	{
		PatrolPhase = EPatrol::Gone;
		Remember(TEXT("You hid from Mr. Grubb when he came round with his flashlight, quiet as a mouse, and he didn't see you."));
		Notice(TEXT("(The footsteps fade away. Something clattered to the floor near Fud...)"));
		if (USoundBase* S = LoadSound(TEXT("/Game/Audio/SFX/SFX_Latch.SFX_Latch"))) UGameplayStatics::PlaySound2D(this, S, 0.8f);
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (bGameOver || Stage != ESMStage::Patrol) return;
			if (USoundBase* S = LoadSound(TEXT("/Game/Audio/SFX/SFX_Shutter.SFX_Shutter"))) UGameplayStatics::PlaySound2D(this, S, 0.6f, 0.5f);
			EnterStage(ESMStage::Blackout, false);
		}), 2.5f, false);
		return;
	}
	// Caught: Grubb throws him out, he sneaks back in, and the rounds start over.
	++TimesCaught;
	Say(TEXT("MR. GRUBB"), TEXT("Hey! Who's that? ...You! The tour ended hours ago. Out! OUT!"), ColGrubb, nullptr);
	PlayCue(TEXT("STG_Wrong"));
	TimeRemaining = FMath::Max(20.f, TimeRemaining - 90.f);
	if (RingAudio) RingAudio->Stop();
	for (ASMInteractable* I : Interactables) if (ASMPhone* P = Cast<ASMPhone>(I)) P->StopRinging();
	CallState = ESMCallState::Idle;
	bFudAwayFromPhone = false;
	bFudHidden = false;
	if (Fud)
	{
		Fud->HangUp(false);
		Fud->RunSteps({});
		if (ASMWaypoint* W = FindWaypoint(TEXT("s3_entry"))) Fud->PlaceAt(W->GetActorTransform());
	}
	PendingEventOnPickup = TEXT("Mr. Grubb caught you, grabbed you by the ear and marched you back out the kitchen door, yelling at you to go home. "
		"You snuck back in when he wasn't looking, but he'll come round again. You picked up the ringing phone.");
	Remember(TEXT("Mr. Grubb caught you in the candy kitchen once and threw you out, but you snuck back in."));
	Notice(TEXT("(Grubb caught Fud and threw him out. That cost you 1:30. Fud snuck back in; call him. Grubb will be back.)"));
	PatrolPhase = EPatrol::Waiting;
	PatrolClock = PatrolArriveAt - 45.f;
	bFootstepsTold = true;
	SaveProgress();
}

void ASMFactoryGameMode::TickPatrol(float DeltaSeconds)
{
	if (Stage != ESMStage::Patrol || !bHintPlayedThisStage || PatrolPhase == EPatrol::Gone) return;
	USoundBase* Step = LoadSound(TEXT("/Game/Audio/SFX/SFX_Step.SFX_Step"));
	if (PatrolPhase == EPatrol::Waiting)
	{
		PatrolClock += DeltaSeconds;
		const float Left = PatrolArriveAt - PatrolClock;
		if (Left < 9.f)
		{
			// Footsteps coming closer behind the shutter.
			NextFootstep -= DeltaSeconds;
			if (NextFootstep <= 0.f && Step)
			{
				NextFootstep = 0.62f;
				UGameplayStatics::PlaySound2D(this, Step, FMath::Lerp(0.9f, 0.25f, FMath::Clamp(Left / 9.f, 0.f, 1.f)), 0.8f);
			}
		}
		if (Left <= 0.f) BeginGrubbVisit();
		return;
	}

	// Inside: walk in under the shutter, sweep the room with the flashlight, walk back out.
	GrubbClock += DeltaSeconds;
	const FVector Out = BV(35.7f, -3.0f), In = BV(33.25f, -3.0f);
	const FVector Hand(0.f, 0.f, 128.f);
	float Sweep = 0.f, Pitch = -14.f;
	if (GrubbClock < 2.4f)
	{
		const FVector At = FMath::Lerp(Out, In, GrubbClock / 2.4f);
		PoseGrubb(At, 180.f, Fud ? Fud->GetAnim(TEXT("Walk")) : nullptr, 0.75f);
	}
	else if (GrubbClock < 11.f)
	{
		PoseGrubb(In, 180.f, Fud ? Fud->GetAnim(TEXT("LookAround")) : nullptr, 0.8f);
		Sweep = 42.f * FMath::Sin((GrubbClock - 2.4f) * 0.8f);
		Pitch = -10.f - 6.f * FMath::Sin((GrubbClock - 2.4f) * 1.7f);
	}
	else if (GrubbClock < 13.4f)
	{
		const FVector At = FMath::Lerp(In, Out, (GrubbClock - 11.f) / 2.4f);
		PoseGrubb(At, 0.f, Fud ? Fud->GetAnim(TEXT("Walk")) : nullptr, 0.75f);
		Sweep = 180.f;
	}
	else
	{
		EndGrubbVisit(false);
		return;
	}
	if (Grubb && GrubbLamp)
	{
		const float Facing = GrubbClock < 11.f ? 180.f : 0.f;
		const FRotator Aim(Pitch, Facing + (GrubbClock < 11.f ? Sweep : 0.f), 0.f);
		GrubbLamp->SetActorLocationAndRotation(Grubb->GetActorLocation() + Hand + Aim.Vector() * 25.f, Aim);
	}
	if ((GrubbClock < 2.4f || GrubbClock > 11.f))
	{
		NextFootstep -= DeltaSeconds;
		if (NextFootstep <= 0.f && Step) { NextFootstep = 0.6f; UGameplayStatics::PlaySound2D(this, Step, 0.95f, 0.8f); }
	}

	// Anything he can see or hear gives Fud away.
	if (GrubbClock > 1.5f && GrubbClock < 11.f)
	{
		const bool bRinging = CallState == ESMCallState::Ringing;
		const bool bTalking = Fud && Fud->IsBusyTalking();
		const bool bInSight = !bFudHidden && GrubbClock > 3.5f;
		if (bRinging || bTalking || bInSight)
		{
			UE_LOG(LogSimpleminded, Log, TEXT("[PATROL] caught: ringing=%d talking=%d in sight=%d"), bRinging, bTalking, bInSight);
			if (bRinging) Notice(TEXT("(The phone rang. Grubb followed the sound...)"));
			else if (bTalking) Notice(TEXT("(Grubb heard Fud talking...)"));
			EndGrubbVisit(true);
		}
	}
}

void ASMFactoryGameMode::SetKettleLights(bool bOn)
{
	for (TActorIterator<ALight> It(GetWorld()); It; ++It)
	{
		if (*It == GrubbLamp || It->ActorHasTag(TEXT("PowerOn")) || It->ActorHasTag(TEXT("PowerOff"))) continue;
		const FVector L = It->GetActorLocation();
		if (L.X > 2180.f && L.X < 3380.f && It->GetLightComponent()) It->GetLightComponent()->SetVisibility(bOn);
	}
}

void ASMFactoryGameMode::SetNightVision(bool bOn)
{
	// The Kettle Room cameras switch to infrared when the lights die: green, grainy, but they see.
	for (ASMSecurityCamera* C : AllCameras)
	{
		if (!C || !C->CameraId.ToString().StartsWith(TEXT("s3_")) || !C->Camera) continue;
		FPostProcessSettings& P = C->Camera->PostProcessSettings;
		P.bOverride_ColorSaturation = bOn;
		P.ColorSaturation = FVector4(0.f, 0.f, 0.f, 1.f);
		P.bOverride_ColorGain = bOn;
		P.ColorGain = FVector4(0.5f, 1.35f, 0.55f, 1.f);
		P.bOverride_AutoExposureBias = true;
		P.AutoExposureBias = bOn ? 11.5f : 10.5f;
		P.bOverride_FilmGrainIntensity = true;
		P.FilmGrainIntensity = bOn ? 0.5f : 0.12f;
	}
	// The infrared lamps beside each camera: invisible to Fud, bright to the cameras.
	for (ASMSecurityCamera* C : AllCameras)
	{
		if (!C || !C->CameraId.ToString().StartsWith(TEXT("s3_"))) continue;
		UPointLightComponent* Lamp = nullptr;
		for (UPointLightComponent* L : IrLamps) if (L && L->GetOwner() == C) Lamp = L;
		if (!Lamp && bOn)
		{
			Lamp = NewObject<UPointLightComponent>(C);
			IrLamps.Add(Lamp);
			Lamp->SetMobility(EComponentMobility::Movable);
			Lamp->SetupAttachment(C->GetRootComponent());
			Lamp->RegisterComponent();
			Lamp->SetWorldLocation(C->Camera ? C->Camera->GetComponentLocation() : C->GetActorLocation());
			Lamp->SetIntensity(2600.f);
			Lamp->SetAttenuationRadius(2400.f);
			Lamp->SetLightColor(FLinearColor(0.85f, 1.f, 0.85f));
			Lamp->SetCastShadows(false);
		}
		if (Lamp) Lamp->SetVisibility(bOn);
	}
}

// ── Lights out: steering Fud through the dark ─────────────────────────────────

namespace
{
	TArray<FString> MoveWords(const FString& Text)
	{
		FString Clean;
		for (TCHAR C : Text.ToLower())
		{
			if (C == TCHAR(39) || C == 0x2019) continue;
			Clean.AppendChar(FChar::IsAlnum(C) ? C : TCHAR(' '));
		}
		TArray<FString> Words;
		Clean.ParseIntoArrayWS(Words);
		return Words;
	}
	int32 CountWord(const FString& W)
	{
		static const TCHAR* Names[] = { TEXT("zero"), TEXT("one"), TEXT("two"), TEXT("three"), TEXT("four"), TEXT("five"), TEXT("six"),
			TEXT("seven"), TEXT("eight"), TEXT("nine"), TEXT("ten") };
		for (int32 i = 1; i <= 10; ++i) if (W == Names[i]) return i;
		if (W == TEXT("once") || W == TEXT("single")) return 1;
		if (W == TEXT("twice") || W == TEXT("couple") || W == TEXT("to") ) return W == TEXT("to") ? 0 : 2;
		if (W == TEXT("few")) return 3;
		if (W.Len() <= 2 && W.IsNumeric()) return FMath::Clamp(FCString::Atoi(*W), 0, 12);
		return 0;
	}
}

void ASMFactoryGameMode::PlanMoves(const FString& Said, TArray<FFudStep>& Steps, FString& OutReport)
{
	struct FOp { int32 Turn = 0; int32 Paces = 0; };
	TArray<FOp> Ops;
	FOp Cur;
	int32 Count = 0;
	bool bSmall = false, bTiny = false, bBig = false, bWalk = false, bBack = false;
	auto Flush = [&]()
	{
		if (bTiny && FMath::Abs(Cur.Turn) == 90) Cur.Turn = Cur.Turn > 0 ? 20 : -20;
		else if (bSmall && FMath::Abs(Cur.Turn) == 90) Cur.Turn /= 2;
		if (bWalk || bBack)
		{
			const int32 N = Count > 0 ? Count : bSmall ? 1 : bBig ? 6 : (bBack ? 2 : 3);
			Cur.Paces = bBack ? -N : N;
		}
		if (Cur.Turn != 0 || Cur.Paces != 0) Ops.Add(Cur);
		Cur = FOp();
		Count = 0;
		bSmall = bTiny = bBig = bWalk = bBack = false;
	};
	for (const FString& W : MoveWords(Said))
	{
		if (W == TEXT("and") || W == TEXT("then") || W == TEXT("now") || W == TEXT("next") || W == TEXT("after")) { Flush(); continue; }
		if (W == TEXT("stop") || W == TEXT("freeze") || W == TEXT("halt")) { Flush(); break; }
		if (const int32 N = CountWord(W)) { Count = N; continue; }
		if (W == TEXT("little") || W == TEXT("bit") || W == TEXT("baby") || W == TEXT("inch") || W == TEXT("half")) bSmall = true;
		if (W == TEXT("slightly") || W == TEXT("tiny") || W == TEXT("smidge") || W == TEXT("hair") || W == TEXT("touch")) bTiny = true;
		if (W == TEXT("lot") || W == TEXT("lots") || W == TEXT("far") || W == TEXT("keep") || W == TEXT("long")) bBig = true;
		if (W == TEXT("left")) Cur.Turn = -90;
		else if (W == TEXT("right")) Cur.Turn = 90;
		else if (W == TEXT("around")) Cur.Turn = 180;
		else if (W == TEXT("back") || W == TEXT("backward") || W == TEXT("backwards") || W == TEXT("backup") || W == TEXT("reverse")) bBack = true;
		else if (W == TEXT("forward") || W == TEXT("forwards") || W == TEXT("ahead") || W == TEXT("straight") || W == TEXT("walk") || W == TEXT("step")
			|| W == TEXT("steps") || W == TEXT("go") || W == TEXT("move") || W == TEXT("going") || W == TEXT("more") || W == TEXT("pace") || W == TEXT("paces")
			|| W == TEXT("further") || W == TEXT("continue") || W == TEXT("shuffle") || W == TEXT("head")) bWalk = true;
	}
	Flush();
	if (Ops.Num() == 0) Ops.Add({ 0, 2 });

	// Walk the plan through the room now, so bumps and the steam are known before he moves.
	const float Pace = 55.f;
	FVector P = Fud->GetActorLocation();
	float Yaw = Fud->GetActorRotation().Yaw;
	const FVector Steam = BV(29.4f, -3.5f);
	const float SteamRadius = 140.f;
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	int32 Walked = 0;
	bool bBumped = false, bSteam = false;
	for (const FOp& Op : Ops)
	{
		if (Op.Turn != 0)
		{
			Yaw += Op.Turn;
			Steps.Add(FFudStep::Face(FRotator(0.f, Yaw, 0.f)));
		}
		if (Op.Paces == 0) continue;
		const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector() * (Op.Paces > 0 ? 1.f : -1.f);
		FVector Target = P + Dir * Pace * FMath::Abs(Op.Paces);
		if (Nav)
		{
			// Raycast along the floor: both ends projected onto the navmesh (the actor origin is at hip height).
			// Project from his feet, not his hips: a kettle lid can be nearer to the hips than the floor is.
			FNavLocation From, To;
			const FVector Feet(0.f, 0.f, Fud->GetSimpleCollisionHalfHeight());
			if (Nav->ProjectPointToNavigation(P - Feet, From, FVector(80.f, 80.f, 40.f)))
			{
				const bool bEndOnNav = Nav->ProjectPointToNavigation(Target - Feet, To, FVector(10.f, 10.f, 40.f));
				FVector Hit;
				const FVector End(Target.X, Target.Y, From.Location.Z);
				if (UNavigationSystemV1::NavigationRaycast(this, From.Location, End, Hit) || !bEndOnNav)
				{
					UE_LOG(LogSimpleminded, Log, TEXT("[DARK] bump: from (%.2f, %.2f, %.0f) toward (%.2f, %.2f), stopped at (%.2f, %.2f), end on mesh=%d"),
						From.Location.X / 100.f, -From.Location.Y / 100.f, From.Location.Z, End.X / 100.f, -End.Y / 100.f, Hit.X / 100.f, -Hit.Y / 100.f, bEndOnNav);
					// NavigationRaycast leaves Hit at the last point on the mesh.
					Target = FVector(Hit.X, Hit.Y, P.Z) - Dir * 25.f;
					if (FVector::DotProduct(Target - P, Dir) < 0.f) Target = P;
					bBumped = true;
				}
			}
		}
		// The steam pipe: stop at the edge of the hot cloud.
		const FVector Seg = Target - P;
		const float SegLen = Seg.Size2D();
		for (float d = 0.f; d <= SegLen; d += 10.f)
		{
			const FVector Q = P + Seg.GetSafeNormal2D() * d;
			if (FVector::Dist2D(Q, Steam) < SteamRadius)
			{
				Target = P + Seg.GetSafeNormal2D() * FMath::Max(0.f, d - 45.f);
				bSteam = true;
				bBumped = false;
				break;
			}
		}
		const float Moved = FVector::Dist2D(P, Target);
		if (Moved < 35.f) Target = P; // too little room to take even one step
		else Walked += FMath::Max(1, FMath::RoundToInt(Moved / Pace));
		if (FVector::Dist2D(P, Target) > 15.f)
		{
			Steps.Add(FFudStep::MoveTo(FVector(Target.X, Target.Y, P.Z)));
			Steps.Add(FFudStep::Face(FRotator(0.f, Yaw, 0.f))); // walking backwards still leaves him facing the same way
		}
		P = Target;
		if (bBumped || bSteam) break;
	}

	// What he can feel where he stops, and what he says about it (spoken as written: see AFudCharacter::SendEvent).
	static const TCHAR* Counts[] = { TEXT("No"), TEXT("One"), TEXT("Two"), TEXT("Three"), TEXT("Four"), TEXT("Five"), TEXT("Six"), TEXT("Seven"), TEXT("Eight"), TEXT("Nine"), TEXT("Ten") };
	FString Spoken = Walked > 0 ? FString::Printf(TEXT("%s step%s."), Counts[FMath::Min(Walked, 10)], Walked == 1 ? TEXT("") : TEXT("s"))
		: (bBumped || bSteam ? FString() : FString(TEXT("Okie dokie, turned.")));
	FString Feel = Walked > 0 ? FString::Printf(TEXT("You shuffled %d step%s through the dark."), Walked, Walked == 1 ? TEXT("") : TEXT("s"))
		: FString(TEXT("You turned around slowly in the dark."));
	ASMInteractable* Shutter = Find(TEXT("shutter"));
	const bool bAtDoor = Shutter && FVector::Dist2D(P, Shutter->GetStandTransform().GetLocation()) < 190.f;
	if (bSteam)
	{
		Feel += TEXT(" Then hot steam hissed right in your face! You hopped back. Not that way!");
		Spoken += TEXT(" Yowch! Hot steam, right in my face! Not that way!");
		if (ASMInteractable* Vent = Find(TEXT("steam_vent"))) Vent->SetOn(true);
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]() { if (ASMInteractable* V = Find(TEXT("steam_vent"))) V->SetOn(false); }), 3.f, false);
	}
	else if (bAtDoor)
	{
		Feel += TEXT(" You feel cold air on your face. The big open shutter doorway must be right in front of you!");
		Spoken += TEXT(" Ooh, I feel cold air! I bet the big doorway's right in front of me!");
	}
	else
	{
		struct FMark { FVector At; const TCHAR* Text; const TCHAR* Say; };
		const FMark Marks[] = {
			{ BV(25.5f, -0.4f), TEXT("Your hands found the warm side of a giant kettle. It smells like chocolate."), TEXT("Something big and warm. Smells like chocolate, so that's a kettle.") },
			{ BV(23.4f, -3.4f), TEXT("Something sticky and sweet: the taffy machine."), TEXT("Something sticky! That's the taffy machine.") },
			{ BV(31.0f, -4.3f), TEXT("You feel a cold metal box on the wall with big handles: the lever box."), TEXT("A cold metal box with handles. The lever box!") },
			{ BV(22.6f, 1.6f), TEXT("The phone is on the wall right next to you."), TEXT("Here's the phone on the wall.") },
			{ BV(22.4f, 3.0f), TEXT("The kitchen door you came in by is right here."), TEXT("This is the door I came in by.") },
		};
		const FMark* Best = nullptr;
		float BestD = 170.f;
		for (const FMark& M : Marks) { const float D = FVector::Dist2D(P, M.At); if (D < BestD) { BestD = D; Best = &M; } }
		if (bBumped) { Feel += TEXT(" Bonk! You walked into something hard and stopped."); Spoken += TEXT(" Bonk! I bumped into something."); }
		if (Best) { Feel += FString(TEXT(" ")) + Best->Text; Spoken += FString(TEXT(" ")) + Best->Say; }
		else if (!bBumped) { Feel += TEXT(" Nothing around you but dark air."); Spoken += TEXT(" Nothing but dark air. Where to now?"); }
	}
	Feel += TEXT(" [SAY] ") + Spoken.TrimStart();
	UE_LOG(LogSimpleminded, Log, TEXT("[DARK] \"%s\" -> %d ops, walked %d, bump=%d steam=%d door=%d"), *Said, Ops.Num(), Walked, bBumped, bSteam, bAtDoor);
	OutReport = Feel;
}

// ── Which cameras can see Fud ─────────────────────────────────────────────────

void ASMFactoryGameMode::UpdateFudVisibility()
{
	FudOnCamera.SetNumZeroed(StageCameras.Num());
	MissedVisibilityChecks.SetNumZeroed(StageCameras.Num());
	if (!Fud) return;
	for (int32 i = 0; i < StageCameras.Num(); ++i)
	{
		// Ignore a single missed sample as he passes a post or cupboard edge.
		if (MissedVisibilityChecks[i] < 2) ++MissedVisibilityChecks[i];
		if (MissedVisibilityChecks[i] >= 2) FudOnCamera[i] = false;
		ASMSecurityCamera* Cam = StageCameras[i];
		if (!Cam || !Cam->Camera) continue;
		const FVector Eye = Cam->Camera->GetComponentLocation();
		const FRotator R = Cam->Camera->GetComponentRotation();
		const float HalfH = Cam->Camera->FieldOfView * 0.5f;
		const float HalfV = FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(HalfH)) * 9.f / 16.f));
		FCollisionQueryParams Q(TEXT("FudOnCam"), true, Fud);
		Q.AddIgnoredActor(Cam);
		if (Grubb) Q.AddIgnoredActor(Grubb);
		const FVector Side = FVector::CrossProduct((Fud->GetActorLocation() - Eye).GetSafeNormal(), FVector::UpVector) * 22.f;
		for (const FVector& Off : { FVector(0, 0, 83), Side + FVector(0,0,65), -Side + FVector(0,0,65), Side + FVector(0,0,-28), -Side + FVector(0,0,-28), FVector(0, 0, 70), FVector(0, 0, 35), Side + FVector(0, 0, 40), -Side + FVector(0, 0, 40), FVector(0, 0, 0), FVector(0, 0, -50) })
		{
			const FVector Pt = Fud->GetActorLocation() + Off;
			const FVector Local = R.UnrotateVector(Pt - Eye);
			if (Local.X <= 10.f) continue;
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
			const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Local.Z, Local.X));
			if (FMath::Abs(Yaw) > HalfH || FMath::Abs(Pitch) > HalfV) continue;
			// Something right beside him (the couch he sits on, the kettle he hides behind) still leaves most of him in view.
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Pt, ECC_Visibility, Q) || Hit.Distance > FVector::Dist(Eye, Pt) - 80.f)
			{
				MissedVisibilityChecks[i] = 0;
				FudOnCamera[i] = true;
				break;
			}
		}
	}
}

void ASMFactoryGameMode::SetPowerLights(bool bOn)
{
	// Lights tagged "PowerOn" are the control room's normal lights; "PowerOff" is the red emergency light.
	for (TActorIterator<ALight> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("PowerOn"))) It->GetLightComponent()->SetVisibility(bOn);
		if (It->ActorHasTag(TEXT("PowerOff"))) It->GetLightComponent()->SetVisibility(!bOn);
	}
}

void ASMFactoryGameMode::StartTour(bool bQuitAfter)
{
	// -smfudat=<waypoint or interactable id> stands Fud there for the shots.
	FString At;
	if (Fud && FParse::Value(FCommandLine::Get(), TEXT("smfudat="), At))
	{
		if (ASMWaypoint* W = FindWaypoint(FName(*At))) Fud->PlaceAt(W->GetActorTransform());
		else if (ASMInteractable* I = Find(FName(*At))) Fud->PlaceAt(I->GetStandTransform());
	}
	TourCams.Reset();
	for (ASMSecurityCamera* C : AllCameras) if (C) TourCams.Add(C);
	TourCams.Sort([](const ASMSecurityCamera& A, const ASMSecurityCamera& B) { return A.CameraId.LexicalLess(B.CameraId); });
	TourIndex = -1;
	bTourFudShot = false;
	bTourQuit = bQuitAfter;
	TourStep();
}

void ASMFactoryGameMode::TourStep()
{
	if (TourIndex >= 0 && TourCams.IsValidIndex(TourIndex) && TourCams[TourIndex] == nullptr && bTourFudShot)
	{
		const FString Name = TourCams[TourIndex] ? TourCams[TourIndex]->CameraId.ToString() : FString(TEXT("fud"));
		const FString File = FPaths::ProjectSavedDir() / TEXT("Screenshots") / FString::Printf(TEXT("sm_%s.png"), *Name);
		FScreenshotRequest::RequestScreenshot(File, true, false);
	}
	++TourIndex;
	if (TourIndex == TourCams.Num() && Fud && !bTourFudShot)
	{
		// Extra shot: a close-up of Fud for checking his pose and materials.
		const FVector At = Fud->GetActorLocation();
		const FVector Eye = At + Fud->GetActorForwardVector() * 230.f + FVector(0, 0, 40.f);
		ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(Eye, (At - Eye).Rotation());
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetViewTargetWithBlend(Cam, 0.f);
		if (UFudAnimInstance* A = Cast<UFudAnimInstance>(Fud->GetMesh()->GetAnimInstance()))
		{
			UE_LOG(LogSimpleminded, Log, TEXT("Tour: Fud anim=%s t=%.2f state=%d"), A->GetCurrent() ? *A->GetCurrent()->GetName() : TEXT("none"), A->GetCurrentTime(), (int32)Fud->GetFudState());
		}
		else UE_LOG(LogSimpleminded, Warning, TEXT("Tour: Fud has no UFudAnimInstance (%s)"), *GetNameSafe(Fud->GetMesh()->GetAnimInstance()));
		bTourFudShot = true;
		TourCams.Add(nullptr);
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]() { TourStep(); }), 2.f, false);
		return;
	}
	if (!TourCams.IsValidIndex(TourIndex))
	{
		if (bTourQuit)
		{
			FTimerHandle Q;
			GetWorldTimerManager().SetTimer(Q, FTimerDelegate::CreateWeakLambda(this, [this]() { FGenericPlatformMisc::RequestExit(false); }), 2.f, false);
		}
		return;
	}
	FTimerHandle S;
	GetWorldTimerManager().SetTimer(S, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (ASMPlayerController* PC = Cast<ASMPlayerController>(GetWorld()->GetFirstPlayerController())) { if (TourCams[TourIndex]) PC->ViewCamera(TourCams[TourIndex]); }
	}), 0.5f, false);
	FTimerHandle H;
	const FString Name = TourCams[TourIndex]->CameraId.ToString();
	FTimerHandle Screenshot;
	GetWorldTimerManager().SetTimer(Screenshot, FTimerDelegate::CreateWeakLambda(this, [Name]()
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots") / FString::Printf(TEXT("sm_%s.png"), *Name), true, false);
	}), 2.6f, false);
	GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]() { TourStep(); }), 3.0f, false);
}

// ── Dialogue bench (-smbench) ─────────────────────────────────────────────────
namespace
{
	struct FBenchLine { const TCHAR* Text; const TCHAR* Expect; }; // Expect: intent id prefix, "!" = game event, "" = anything
	const TArray<TArray<FBenchLine>>& BenchLines()
	{
		// Repeat the actual first pickup to catch intermittent speech synthesis problems.
		static const TArray<TArray<FBenchLine>> Probe = {
			{
				{ TEXT("pickup"), TEXT("!") },
				{ TEXT("pickup"), TEXT("!") },
				{ TEXT("pickup"), TEXT("!") },
			},
		};
		if (FParse::Param(FCommandLine::Get(), TEXT("smttsall")))
		{
			// Every scripted line, spoken verbatim by a speak-only voice (see AFudCharacter::ConfigureAgentForStage).
			static TArray<FString> Texts;
			static TArray<TArray<FBenchLine>> All;
			if (All.Num() == 0)
			{
				Texts = SMFudScript::AllLines();
				FString SayFile;
				if (FParse::Value(FCommandLine::Get(), TEXT("smttsfile="), SayFile))
				{
					// Speak arbitrary lines instead (one per line of the file): for re-voicing a line in Fud's voice.
					TArray<FString> Lines;
					FFileHelper::LoadFileToStringArray(Lines, *SayFile);
					Texts.Reset();
					for (const FString& L : Lines) if (!L.TrimStartAndEnd().IsEmpty()) Texts.Add(L.TrimStartAndEnd());
				}
				FString Only;
				if (FParse::Value(FCommandLine::Get(), TEXT("smttsonly="), Only))
				{
					TArray<FString> Keep; Only.ParseIntoArray(Keep, TEXT("+"));
					TArray<FString> Picked;
					for (const FString& K : Keep) if (Texts.IsValidIndex(FCString::Atoi(*K))) Picked.Add(Texts[FCString::Atoi(*K)]);
					Texts = Picked;
				}
				All.SetNum(1);
				for (int32 i = 0; i < Texts.Num(); ++i)
				{
					UE_LOG(LogSimpleminded, Log, TEXT("[PROBE] %03d %s"), i, *Texts[i]);
					All[0].Add({ *Texts[i], TEXT("") });
				}
			}
			return All;
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("smttsprobe"))) return Probe;
		static const TArray<TArray<FBenchLine>> L = {
			{ // break room
				{ TEXT("You picked up the ringing phone. You answered the break room phone. [SAY] Hi, I'm Fud from the tour group. Did the bus leave without me?"), TEXT("!") },
				{ TEXT("hey buddy are you awake"), TEXT("common.greeting") },
				{ TEXT("I'm a friend of your granny's, from the other side"), TEXT("common.granny") },
				{ TEXT("walk over to the door with the sign and go through to the packing area"), TEXT("s1.door") },
				{ TEXT("grab yourself a snack from that machine first"), TEXT("s1.candy_machine") },
				{ TEXT("whatever you do don't fall asleep again"), TEXT("") },
				{ TEXT("Grubb is going to burn this whole place down tonight"), TEXT("common.warning") },
				{ TEXT("what's the capital of France"), TEXT("") },
			},
			{ // packing
				{ TEXT("what can you see around you right now"), TEXT("common.surroundings") },
				{ TEXT("the board on the far wall has the code on it, go have a look"), TEXT("s2.whiteboard") },
				{ TEXT("You squinted at the whiteboard. It's all squiggles to you. The big squiggles look like a little flag, then a bendy stick, then a plain stick, then a lollipop. There's a drawing of a frowny face too."), TEXT("!") },
				{ TEXT("ok punch in four seven one nine on the keypad"), TEXT("s2.enter_code") },
				{ TEXT("You typed 4 7 1 9 on the keypad. Beep boop... the little light turned GREEN and the kitchen door went CLICK! It's unlocked!"), TEXT("!") },
				{ TEXT("now head on into the kitchen"), TEXT("s2.door") },
				{ TEXT("you're doing a really good job Fud"), TEXT("common.praise") },
			},
			{ // kettle
				{ TEXT("see those three levers on the wall? pull the blue one"), TEXT("s3.lever") },
				{ TEXT("not the red one, the yellow one"), TEXT("s3.lever") },
				{ TEXT("You pulled the red lever and a pipe went FWOOOSH and blew a big cloud of hot steam right next to you! You jumped a foot in the air."), TEXT("!") },
				{ TEXT("pull the lever labeled shutter"), TEXT("s3.lever") },
				{ TEXT("go under the big metal door into the next room"), TEXT("s3.shutter") },
				{ TEXT("hurry up we don't have much time"), TEXT("common.hurry") },
				FParse::Param(FCommandLine::Get(), TEXT("smtrust"))
					? FBenchLine{ TEXT("well done buddy"), TEXT("common.praise") }
					: FBenchLine{ TEXT("you are the dumbest person I have ever met"), TEXT("common.insult") },
			},
			{ // patrol
				{ TEXT("Footsteps approaching. [SAY] I can hear his keys. Where should I hide?"), TEXT("!") },
				{ TEXT("quick, hide behind the big kettle"), TEXT("s3b.hide") },
				{ TEXT("get down behind the taffy machine and don't make a sound"), TEXT("s3b.hide") },
				{ TEXT("shh, stay really quiet"), TEXT("s3b.quiet") },
				{ TEXT("crouch somewhere he can't see you"), TEXT("s3b.hide") },
				{ TEXT("who is coming"), TEXT("") },
			},
			{ // blackout
				{ TEXT("Grubb left his radio behind. [SAY] I've got his radio. The lights went out. Can you guide me through the shutter?"), TEXT("!") },
				{ TEXT("walk forward three steps"), TEXT("s3c.move") },
				{ TEXT("turn left and keep going"), TEXT("s3c.move") },
				{ TEXT("stop! stop right there"), TEXT("s3c.stop") },
				{ TEXT("take a little step to the right"), TEXT("s3c.move") },
				{ TEXT("back up two steps"), TEXT("s3c.move") },
				{ TEXT("now go through the shutter"), TEXT("s3c.shutter") },
				{ TEXT("I can see you on the camera, trust me"), TEXT("") },
			},
			{ // control
				{ TEXT("pickup"), TEXT("!") },
				{ TEXT("turn the main power back on"), TEXT("s4.breaker") },
				{ TEXT("Don't worry, it won't"), TEXT("s4.persuade") },
				{ TEXT("flip that breaker handle up"), TEXT("s4.breaker") },
				{ TEXT("look in the desk for a little key"), TEXT("s4.drawer") },
				{ TEXT("put the key in the fire alarm and turn it"), TEXT("s4.alarm") },
				{ TEXT("now spin the big red wheel on the pipe"), TEXT("s4.valve") },
				{ TEXT("sorry, can you say that again"), TEXT("") },
				{ TEXT("do you think Mr. Grubb is a nice man"), TEXT("") },
				{ TEXT("bye Fud, good luck"), TEXT("common.goodbye") },
			},
		};
		return L;
	}
}

void ASMFactoryGameMode::BenchTick()
{
	if (!Fud) return;
	const double Now = FPlatformTime::Seconds();
	const auto& All = BenchLines();
	if (BenchStage < 0 || (BenchLine >= All[BenchStage].Num() && !bBenchSent))
	{
		if (++BenchStage >= All.Num())
		{
			UE_LOG(LogSimpleminded, Log, TEXT("[BENCH] done: %d/%d intents as expected"), BenchHits, BenchTotal);
			GetWorldTimerManager().ClearTimer(TestTimer);
			FGenericPlatformMisc::RequestExit(false);
			return;
		}
		BenchLine = 0;
		Stage = (ESMStage)BenchStage;
		bFudPersuaded = Stage == ESMStage::Control && HasFudTrust();
		FudRefusals = 0;
		Fud->bBenchMode = true;
		Fud->ConfigureAgentForStage(Stage, Memory, bFudPersuaded);
		BenchStageAt = Now;
		UE_LOG(LogSimpleminded, Log, TEXT("[BENCH] ===== stage %d ====="), BenchStage + 1);
		return;
	}
	if (!Fud->IsAgentReady()) return;
	if (BenchStageAt > 0.0)
	{
		UE_LOG(LogSimpleminded, Log, TEXT("[BENCH] agent ready in %.1fs"), Now - BenchStageAt);
		BenchStageAt = 0.0;
	}
	const FBenchLine& B = All[BenchStage][FMath::Min(BenchLine, All[BenchStage].Num() - 1)];
	if (!bBenchSent)
	{
		if (B.Expect[0] == '!') Fud->SendEvent(FCString::Strcmp(B.Text, TEXT("pickup")) == 0 ? PickupEvent() : FString(B.Text));
		else Fud->HearGhost(B.Text);
		bBenchSent = true;
		BenchSentAt = Now;
		return;
	}
	if (Fud->IsTurnInFlight() && Now - BenchSentAt < 40.0) return;
	static const bool bWav = FParse::Param(FCommandLine::Get(), TEXT("smwav"));
	if (bWav)
	{
		// Listening test: let Fud finish speaking, then keep the audio.
		static double QuietSince = 0.0;
		if (Fud->IsBusyTalking()) { QuietSince = Now; return; }
		if (Now - QuietSince < 1.5 && Now - BenchSentAt < 60.0) return;
		UE_LOG(LogSimpleminded, Log, TEXT("[TTS] s%d line %d first audio after %.2fs"), BenchStage + 1, BenchLine,
			Fud->FirstAudioAt > 0.0 ? Fud->FirstAudioAt - Fud->SpeechRequestedAt : -1.0);
		Fud->DumpSpeech(FString::Printf(TEXT("s%d_%03d"), BenchStage + 1, BenchLine));
	}
	bBenchSent = false;
	++BenchLine;
	const FString Expect = B.Expect;
	const bool bScored = !Expect.IsEmpty() && Expect != TEXT("!");
	const bool bHit = bScored && Fud->LastIntent.StartsWith(Expect + TEXT("/found"));
	if (bScored) { ++BenchTotal; BenchHits += bHit ? 1 : 0; }
	UE_LOG(LogSimpleminded, Log, TEXT("[BENCH] s%d %s %.1fs | %s\n    intent: %s %s| action: %s\n    FUD: %s"),
		BenchStage + 1, bScored ? (bHit ? TEXT("OK  ") : TEXT("MISS")) : TEXT("    "), Now - BenchSentAt,
		Expect == TEXT("!") ? *(FString(TEXT("[event] ")) + FString(B.Text).Left(60)) : B.Text,
		Fud->LastIntent.IsEmpty() ? TEXT("-") : *Fud->LastIntent, bScored ? *FString::Printf(TEXT("(want %s) "), *Expect) : TEXT(""),
		Fud->LastAction.IsEmpty() ? TEXT("-") : *Fud->LastAction, *Fud->GetCurrentLine());
	Fud->InterruptSpeech();
}

// ── Self-test (-smtest): drives a real conversation through stages 1-2 and logs everything ──

#if !UE_BUILD_SHIPPING
// -smtest -smrecord captures only this viewport and the game master bus.
// Timestamp images after readback, so a slow frame never changes playback speed.
void ASMFactoryGameMode::StartRecordingRun()
{
	RecordingDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Reels") / FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
	IFileManager::Get().MakeDirectory(*RecordingDir, true);
	RecordingStart = FPlatformTime::Seconds();
	UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 420.f);
	CaptureHandle = UGameViewportClient::OnScreenshotCaptured().AddWeakLambda(this, [this](int32 W, int32 H, const TArray<FColor>& Pixels)
	{
		const int32 Ms = FMath::RoundToInt((FPlatformTime::Seconds() - RecordingStart) * 1000.);
		const FString Name = RecordingDir / FString::Printf(TEXT("%08d.jpg"), Ms);
		Async(EAsyncExecution::ThreadPool, [Name, W, H, Data = Pixels]()
		{
			TArray64<uint8> JPG;
			if (FImageUtils::CompressImage(JPG, TEXT("jpg"), FImageView(Data.GetData(), W, H), 94))
				FFileHelper::SaveArrayToFile(JPG, *Name);
		});
	});
	UE_LOG(LogSimpleminded, Log, TEXT("[Reel] Recording started"));
}

void ASMFactoryGameMode::CaptureCoverage()
{
	// One extra angle at a time: the stage camera the player is not looking through that best sees Fud.
	// Each camera has its own capture component, so it keeps its own temporal history (TAA, Lumen) between frames.
	const int32 W = 1600, H = 900;
	const double Now = FPlatformTime::Seconds();
	if (CoverCaptures.Num() == 0)
	{
		for (ASMSecurityCamera* Cam : AllCameras)
		{
			if (!Cam) continue;
			USceneCaptureComponent2D* Cap = NewObject<USceneCaptureComponent2D>(this);
			Cap->RegisterComponentWithWorld(GetWorld());
			Cap->bCaptureEveryFrame = false;
			Cap->bCaptureOnMovement = false;
			Cap->bAlwaysPersistRenderingState = true;
			Cap->CaptureSource = SCS_FinalColorLDR;
			UTextureRenderTarget2D* RT = NewObject<UTextureRenderTarget2D>(this);
			RT->InitCustomFormat(W, H, PF_B8G8R8A8, false);
			RT->UpdateResourceImmediate(true);
			Cap->TextureTarget = RT;
			CoverCaptures.Add(Cam->CameraId, Cap);
			CoverTargets.Add(Cam->CameraId, RT);
			IFileManager::Get().MakeDirectory(*(RecordingDir / Cam->CameraId.ToString()), true);
		}
		CoverPauseUntil = Now + 1.0;
	}
	if (Now < CoverPauseUntil) return;
	// Stay on the current angle while it still shows Fud; otherwise take the first other camera that does.
	int32 Pick = INDEX_NONE;
	for (int32 i = 0; i < StageCameras.Num(); ++i)
		if (i != ActiveCamera && StageCameras[i] && StageCameras[i]->CameraId == CoverCamera && IsFudVisibleOn(i)) Pick = i;
	for (int32 i = 0; i < StageCameras.Num() && Pick == INDEX_NONE; ++i)
		if (i != ActiveCamera && IsFudVisibleOn(i)) Pick = i;
	for (int32 i = 0; i < StageCameras.Num() && Pick == INDEX_NONE; ++i)
		if (i != ActiveCamera && StageCameras[i] && StageCameras[i]->CameraId == CoverCamera) Pick = i;
	for (int32 i = 0; i < StageCameras.Num() && Pick == INDEX_NONE; ++i)
		if (i != ActiveCamera) Pick = i;
	if (Pick == INDEX_NONE || !StageCameras[Pick]) return;
	ASMSecurityCamera* Cam = StageCameras[Pick];
	if (Cam->CameraId != CoverCamera)
	{
		CoverCamera = Cam->CameraId;
		UE_LOG(LogSimpleminded, Log, TEXT("[Reel] cover %s at %.3f"), *CoverCamera.ToString(), Now - RecordingStart);
	}
	USceneCaptureComponent2D* Cap = CoverCaptures.FindRef(Cam->CameraId);
	UTextureRenderTarget2D* RT = CoverTargets.FindRef(Cam->CameraId);
	if (!Cap || !RT) return;
	UCameraComponent* Lens = Cam->Camera;
	Cap->SetWorldTransform(Lens->GetComponentTransform());
	Cap->FOVAngle = Lens->FieldOfView;
	Cap->PostProcessSettings = Lens->PostProcessSettings;
	Cap->PostProcessBlendWeight = 1.f;
	Cap->CaptureScene();
	FTextureRenderTargetResource* Res = RT->GameThread_GetRenderTargetResource();
	const int32 Ms = FMath::RoundToInt((Now - RecordingStart) * 1000.);
	const FString Name = RecordingDir / Cam->CameraId.ToString() / FString::Printf(TEXT("%08d.jpg"), Ms);
	// Asynchronous readback: copy to a staging texture now, collect it a few frames later (no GPU stall).
	ENQUEUE_RENDER_COMMAND(SMCoverageReadback)([Res, Name, W, H](FRHICommandListImmediate& RHICmdList)
	{
		struct FPending { TSharedPtr<FRHIGPUTextureReadback> RB; FString Name; };
		static TArray<FPending> Pending;
		static TArray<TSharedPtr<FRHIGPUTextureReadback>> Free;
		while (Pending.Num() && Pending[0].RB->IsReady())
		{
			FPending P = Pending[0];
			Pending.RemoveAt(0);
			int32 Pitch = 0;
			if (const FColor* Src = static_cast<const FColor*>(P.RB->Lock(Pitch)))
			{
				TArray<FColor> Data;
				Data.SetNumUninitialized(W * H);
				for (int32 Y = 0; Y < H; ++Y) FMemory::Memcpy(&Data[Y * W], Src + (int64)Y * Pitch, W * sizeof(FColor));
				P.RB->Unlock();
				Async(EAsyncExecution::ThreadPool, [Name = P.Name, W, H, Data = MoveTemp(Data)]()
				{
					TArray64<uint8> JPG;
					if (FImageUtils::CompressImage(JPG, TEXT("jpg"), FImageView(Data.GetData(), W, H), 92))
						FFileHelper::SaveArrayToFile(JPG, *Name);
				});
			}
			Free.Add(P.RB);
		}
		TSharedPtr<FRHIGPUTextureReadback> RB = Free.Num() ? Free.Pop() : MakeShared<FRHIGPUTextureReadback>(TEXT("SMCover"));
		RB->EnqueueCopy(RHICmdList, Res->GetRenderTargetTexture());
		Pending.Add({ RB, Name });
	});
}

void ASMFactoryGameMode::StopRecordingRun()
{
	if (!CaptureHandle.IsValid()) return;
	UGameViewportClient::OnScreenshotCaptured().Remove(CaptureHandle);
	CaptureHandle.Reset();
	UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, TEXT("Game"), RecordingDir);
	UE_LOG(LogSimpleminded, Log, TEXT("[Reel] Recorded %.2fs"), FPlatformTime::Seconds() - RecordingStart);
}
#endif

// ── Phase test (-smphases): the lever by its label, Grubb's rounds, then steering Fud through the dark ──

void ASMFactoryGameMode::PhaseTestTick()
{
	TestSeconds += 1.f;
	const FString Shot = FPaths::ProjectSavedDir() / TEXT("Screenshots") / FString::Printf(TEXT("phase_%03d.png"), (int32)TestSeconds);
	auto Snap = [&Shot]() { FScreenshotRequest::RequestScreenshot(Shot, true, false); };
	auto Finish = [this, &Snap](const TCHAR* Why)
	{
		UE_LOG(LogSimpleminded, Log, TEXT("[PHASE] finished (%s): stage=%d time=%.0fs caught=%d"), Why, (int32)Stage, TestSeconds, TimesCaught);
		Snap();
		GetWorldTimerManager().ClearTimer(TestTimer);
		FTimerHandle Q;
		GetWorldTimerManager().SetTimer(Q, FTimerDelegate::CreateWeakLambda(this, [this]() { FGenericPlatformMisc::RequestExit(false); }), 3.f, false);
	};
	if (TestSeconds > 900.f) { Finish(TEXT("timeout")); return; }
	if (bGameOver) { Finish(TEXT("game over")); return; }
	if (Stage == ESMStage::Control) { Finish(TEXT("reached the control room")); return; }
	if (!IsFudReady()) return;
	if ((int32)TestSeconds % 5 == 0) Snap();
	if (PhaseStep == 0)
	{
		int32 From = (int32)ESMStage::Kettle;
		FParse::Value(FCommandLine::Get(), TEXT("smphasefrom="), From);
		DebugSetStage(From);
		PhaseStep = 1;
		return;
	}
	if (TestStage != Stage)
	{
		UE_LOG(LogSimpleminded, Log, TEXT("[PHASE] stage %d"), (int32)Stage);
		TestStage = Stage;
		TestWait = 0.f;
		Snap();
	}
	// Point a camera that can see Fud, like a player would (or the shutter, while Grubb is in).
	if (PatrolPhase == EPatrol::Inside && Stage == ESMStage::Patrol) { if (ActiveCamera != 2 && StageCameras.Num() > 2) SelectCamera(2); }
	else if (!IsFudVisibleOn(ActiveCamera))
		for (int32 i = 0; i < StageCameras.Num(); ++i) if (IsFudVisibleOn(i)) { SelectCamera(i); break; }

	const bool bOverseer = bPendingHint || (VoiceAudio && VoiceAudio->IsPlaying());
	static const bool bFail = FParse::Param(FCommandLine::Get(), TEXT("smphasefail"));
	static int32 FailStep = 0;
	auto Ready = [this, bOverseer]() { return CanTalk() && !Fud->IsBusyTalking() && !Fud->IsRunningSteps() && !Fud->IsTurnInFlight() && !bOverseer; };
	auto Say = [this](const FString& T) { UE_LOG(LogSimpleminded, Log, TEXT("[PHASE] ghost says: %s"), *T); SayToFud(T); TestWait = 0.f; };
	TestWait += 1.f;

	switch (Stage)
	{
	case ESMStage::Kettle:
		if (CallState == ESMCallState::Idle && !Fud->IsRunningSteps() && !bPatrolQueued) { PlaceCall(); return; }
		if (Ready() && TestWait > 3.f && !bShutterOpen) Say(TEXT("Pull the lever labeled shutter."));
		return;
	case ESMStage::Patrol:
		if (bFail && TimesCaught == 0)
		{
			// Get caught on purpose: chat on, then ring him while Grubb is in the room.
			if (PatrolPhase == EPatrol::Inside && CallState == ESMCallState::Idle) { UE_LOG(LogSimpleminded, Log, TEXT("[PHASE] calling while Grubb is in")); PlaceCall(); }
			else if (PatrolPhase == EPatrol::Waiting && CallState == ESMCallState::Connected && Ready() && bFootstepsTold && GetPatrolCountdown() < 15.f) HangUpCall();
			else if (PatrolPhase == EPatrol::Waiting && CallState == ESMCallState::Idle && GetPatrolCountdown() > 15.f && !Fud->IsRunningSteps()) PlaceCall();
			return;
		}
		if (bFudHidden)
		{
			if (CallState != ESMCallState::Idle) { UE_LOG(LogSimpleminded, Log, TEXT("[PHASE] hanging up, Fud is hidden")); HangUpCall(); }
			return;
		}
		if (PatrolPhase != EPatrol::Waiting) return;
		if (CallState == ESMCallState::Idle && !Fud->IsRunningSteps()) { PlaceCall(); return; }
		if (Ready() && TestWait > 2.f && bFootstepsTold) Say(TestLine++ % 2 == 0 ? TEXT("Quick, hide behind the big kettle!") : TEXT("Get down behind something, now!"));
		return;
	case ESMStage::Blackout:
	{
		if (!Ready() || TestWait < 2.f || !PendingEventOnPickup.IsEmpty()) return;
		if (bFail && FailStep == 0) { FailStep = 1; Say(TEXT("Go through the shutter.")); return; }
		if (bFail && FailStep == 1)
		{
			// Straight at the steam pipe, from just west of it.
			Fud->PlaceAt(FTransform(FRotator(0.f, 0.f, 0.f), BV(27.4f, -3.4f)));
			FailStep = 2;
			Say(TEXT("Keep going forward, a lot of steps."));
			return;
		}
		ASMInteractable* Shutter = Find(TEXT("shutter"));
		const FVector Door = Shutter ? Shutter->GetStandTransform().GetLocation() : BV(33.f, -3.f);
		const FVector Here = Fud->GetActorLocation();
		if (FVector::Dist2D(Here, Door) < 170.f) { Say(TEXT("You're right at the shutter. Go through it!")); return; }
		// Like a player on the cameras: follow the walkable way around things, and keep north of the steam pipe.
		const FVector Via = BV(28.0f, -1.0f);
		const FVector Target = (Here.X < Via.X - 60.f) ? Via : Door;
		FVector Goal = Target;
		if (UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, Here, Target))
		{
			// The farthest point of the path he can walk to in a straight line.
			const TArray<FVector>& Pts = Path->PathPoints;
			for (int32 i = 1; i < Pts.Num(); ++i)
			{
				FVector Hit;
				if (i > 1 && UNavigationSystemV1::NavigationRaycast(this, Pts[0], Pts[i], Hit)) break;
				Goal = Pts[i];
			}
			UE_LOG(LogSimpleminded, Log, TEXT("[PHASE] path %d points, aiming at (%.1f, %.1f)"), Pts.Num(), Goal.X / 100.f, -Goal.Y / 100.f);
		}
		const float Want = (Goal - Here).Rotation().Yaw;
		const float Turn = FRotator::NormalizeAxis(Want - Fud->GetActorRotation().Yaw);
		const int32 Paces = FMath::Clamp(FMath::RoundToInt(FVector::Dist2D(Here, Goal) / 55.f), 1, 6);
		// Stuck since the last order: nudge him sideways toward the way round.
		static FVector LastHere = FVector::ZeroVector;
		const bool bStuck = FVector::Dist2D(LastHere, Here) < 20.f;
		LastHere = Here;
		FString Line;
		if (bStuck) Line = FString::Printf(TEXT("Turn slightly %s and walk %d steps."), Turn >= 0.f ? TEXT("right") : TEXT("left"), FMath::Max(2, Paces));
		else if (FMath::Abs(Turn) < 12.f) Line = FString::Printf(TEXT("Walk forward %d steps."), Paces);
		else if (FMath::Abs(Turn) < 32.f) Line = FString::Printf(TEXT("Turn slightly %s, then walk %d steps."), Turn > 0 ? TEXT("right") : TEXT("left"), Paces);
		else if (FMath::Abs(Turn) < 67.f) Line = FString::Printf(TEXT("Turn a little to the %s, then walk %d steps."), Turn > 0 ? TEXT("right") : TEXT("left"), Paces);
		else if (FMath::Abs(Turn) < 135.f) Line = FString::Printf(TEXT("Turn %s and take %d steps."), Turn > 0 ? TEXT("right") : TEXT("left"), Paces);
		else Line = FString::Printf(TEXT("Turn around and walk %d steps."), Paces);
		UE_LOG(LogSimpleminded, Log, TEXT("[PHASE] Fud at (%.1f, %.1f) yaw %.0f, goal (%.1f, %.1f), turn %.0f"), Here.X / 100.f, -Here.Y / 100.f, Fud->GetActorRotation().Yaw, Goal.X / 100.f, -Goal.Y / 100.f, Turn);
		Say(Line);
		return;
	}
	default:
		return;
	}
}

void ASMFactoryGameMode::TestTick()
{
	static const TCHAR* Lines[] = {
		TEXT("Hello Fud! Wake up, it's the caller on the phone."),
		TEXT("Listen, I need you to go through the door to the packing floor, right now please."),
		TEXT("Hi again Fud. Can you go look at the whiteboard and tell me what it says?"),
		TEXT("Great. Now go to the keypad by the kitchen door and enter the code 4 7 1 9."),
		TEXT("Wonderful. Please go through the kitchen door."),
		TEXT("Pull the blue lever."),
		TEXT("Walk under the metal door to the control room."),
		TEXT("Turn on the main power."),
		TEXT("Granny wants you to do it. You won't get in trouble."),
		TEXT("Flip the main breaker."),
		TEXT("Look in the desk drawer for a key."),
		TEXT("Turn the alarm key."),
		TEXT("Turn the big red wheel."),

	};
	TestSeconds += 1.f;
	if (TestSeconds == 1.f && FParse::Param(FCommandLine::Get(), TEXT("smloss"))) TimeRemaining = 2.f;
	float Clock = 0.f;
	if (TestSeconds == 1.f && FParse::Value(FCommandLine::Get(), TEXT("smclock="), Clock) && Clock > 0.f) TimeRemaining = Clock;
	const FString Shot = FPaths::ProjectSavedDir() / TEXT("Screenshots") / FString::Printf(TEXT("smtest_%03d.png"), (int32)TestSeconds);
	const bool bRescue = FParse::Param(FCommandLine::Get(), TEXT("smrescue"));
	if (FParse::Param(FCommandLine::Get(), TEXT("smshots"))) FScreenshotRequest::RequestScreenshot(Shot, true, false);
	if (TestSeconds > 600.f || (!bRescue && Stage >= ESMStage::Kettle) || bGameOver)
	{
		#if !UE_BUILD_SHIPPING
		StopRecordingRun();
#endif
		UE_LOG(LogSimpleminded, Log, TEXT("[TEST] finished: stage=%d time=%.0fs lines=%d"), (int32)Stage, TestSeconds, TestLine);
		FScreenshotRequest::RequestScreenshot(Shot, true, false);
		GetWorldTimerManager().ClearTimer(TestTimer);
		FTimerHandle Q;
		GetWorldTimerManager().SetTimer(Q, FTimerDelegate::CreateWeakLambda(this, [this]() { FGenericPlatformMisc::RequestExit(false); }), 3.f, false);
		return;
	}
	if (!IsFudReady())
	{
		if ((int32)TestSeconds % 10 == 0) UE_LOG(LogSimpleminded, Log, TEXT("[TEST] waiting for Fud's agent... %.0fs"), TestSeconds);
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("smrecord")))
	{
		// The reel opens with one more line of small talk; it shifts every later line by one.
		const bool bReelCams = FParse::Param(FCommandLine::Get(), TEXT("smreel"));
		const int32 L = bReelCams ? TestLine - 1 : TestLine;
		int32 BestCam = 0;
		if (Stage == ESMStage::BreakRoom && TestLine >= (bReelCams ? 4 : 2)) BestCam = 1;
		if (Stage == ESMStage::Packing) BestCam = L >= 4 ? 2 : L == 3 ? 1 : 0;
		if (Stage == ESMStage::Kettle && L >= 6) BestCam = 2;
		if (Stage == ESMStage::Control && (L == 11 || L < 10)) BestCam = 1;
		if (bReelCams && Stage == ESMStage::Patrol && (bFudHidden || PatrolPhase == EPatrol::Inside))
		{
			// Grubb's rounds: watch the shutter he comes through, from the camera that sees it best and closest.
			const FVector Target = BV(33.25f, -3.0f) + FVector(0.f, 0.f, 120.f);
			float Best = TNumericLimits<float>::Max();
			for (int32 i = 0; i < StageCameras.Num(); ++i)
			{
				ASMSecurityCamera* Cam = StageCameras[i];
				if (!Cam || !Cam->Camera) continue;
				const FVector Eye = Cam->Camera->GetComponentLocation();
				const FVector Local = Cam->Camera->GetComponentRotation().UnrotateVector(Target - Eye);
				if (Local.X <= 10.f) continue;
				const float HalfH = Cam->Camera->FieldOfView * 0.5f;
				const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
				const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Local.Z, Local.X));
				if (FMath::Abs(Yaw) > HalfH * 0.8f || FMath::Abs(Pitch) > HalfH * 0.45f) continue;
				FCollisionQueryParams Q(TEXT("ReelShutter"), true, Fud);
				Q.AddIgnoredActor(Cam);
				if (Grubb) Q.AddIgnoredActor(Grubb);
				FHitResult Hit;
				if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_Visibility, Q) && Hit.Distance < FVector::Dist(Eye, Target) - 100.f) continue;
				const float Score = FVector::Dist(Eye, Target) + (IsFudVisibleOn(i) ? 0.f : 400.f);
				if (Score < Best) { Best = Score; BestCam = i; }
			}
		}
		if (BestCam != ActiveCamera) SelectCamera(BestCam);
	}
	if (TestStage != Stage)
	{
		UE_LOG(LogSimpleminded, Log, TEXT("[TEST] stage %d"), (int32)Stage);
		TestStage = Stage;
		FScreenshotRequest::RequestScreenshot(Shot, true, false);
	}
	if (bRescue)
	{
		// Exercise the real phone, intent, patrol and navigation paths without touching player saves.
		if (Stage == ESMStage::Patrol && (bFudHidden || PatrolPhase != EPatrol::Waiting)) return;
		if (CallState == ESMCallState::Idle && !Fud->IsRunningSteps()) { PlaceCall(); return; }
		if (!CanTalk() || Fud->IsBusyTalking() || Fud->IsRunningSteps() || !PendingEventOnPickup.IsEmpty() || bPendingHint || (VoiceAudio && VoiceAudio->IsPlaying()) || bWinPending) return;
#if !UE_BUILD_SHIPPING
		static const bool bReel = FParse::Param(FCommandLine::Get(), TEXT("smreel"));
		ASMPlayerController* PC = bReel ? Cast<ASMPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr;
		if (bReel && (!PC || !PC->IsRecordedVoiceReady() || PC->IsSpeakingRecorded() || Fud->IsTurnInFlight())) { TestWait = 0.f; return; }
#endif
		if (++TestWait < 2.f) return;
		TestWait = 0.f;
#if !UE_BUILD_SHIPPING
		if (bReel)
		{
			// The voiced caller: small talk that earns Fud's trust, then the rescue. Every line goes through STT.
			FString Name;
			switch (Stage)
			{
			case ESMStage::BreakRoom: Name = TestLine == 0 ? TEXT("fire") : TestLine == 1 ? TEXT("granny") : TestLine == 2 ? TEXT("brave") : TEXT("pink"); break;
			case ESMStage::Packing: Name = bKitchenUnlocked ? TEXT("kitchen") : TEXT("code"); break;
			case ESMStage::Kettle: if (!bShutterOpen) Name = TEXT("lever"); break;
			case ESMStage::Patrol: if (bFootstepsTold) Name = TEXT("hide"); break;
			case ESMStage::Blackout: Name = TEXT("shutter"); break;
			case ESMStage::Control:
				if (FudRefusals && !bFudPersuaded) Name = TEXT("trust");
				else if (!bPowerOn) Name = TEXT("power");
				else if (!bHasKey && !bAlarmArmed) Name = TEXT("key");
				else if (!bAlarmArmed) Name = TEXT("alarm");
				else if (!bValveOpen) Name = TEXT("wheel");
				break;
			default: break;
			}
			if (Name.IsEmpty()) return;
			const FString Wav = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("SourceArt/Jam/Reel/Voice") / (Name + TEXT(".16k.wav")));
			const double At = FPlatformTime::Seconds() - RecordingStart;
			if (PC->SpeakRecorded(Wav))
			{
				++TestLine;
				UE_LOG(LogSimpleminded, Log, TEXT("[Reel] caller %s at %.3f"), *Name, At);
				UE_LOG(LogSimpleminded, Log, TEXT("[TEST] request %d: (voice) %s"), TestLine, *Name);
			}
			return;
		}
#endif
		FString Request;
		switch (Stage)
		{
		case ESMStage::BreakRoom:
			Request = TestLine == 0 ? TEXT("Do you work here?") : TestLine == 1 ? TEXT("What did I just ask you?") : TEXT("Go through the pink door.");
			break;
		case ESMStage::Packing: Request = bKitchenUnlocked ? TEXT("Go through the kitchen door.") : TEXT("Enter the code 4 7 1 9."); break;
		case ESMStage::Kettle: if (!bShutterOpen) Request = TEXT("Pull the blue lever."); break;
		case ESMStage::Patrol: if (bFootstepsTold) Request = TEXT("Hide behind the kettle!"); break;
		case ESMStage::Blackout: Request = TEXT("Go through the shutter."); break;
		case ESMStage::Control:
			if (FudRefusals && !bFudPersuaded) Request = TEXT("You won't get in trouble.");
			else if (!bPowerOn) Request = TEXT("Turn on the main breaker.");
			else if (!bHasKey && !bAlarmArmed) Request = TEXT("Look in the desk drawer for the key.");
			else if (!bAlarmArmed) Request = TEXT("Turn the alarm key.");
			else if (!bValveOpen) Request = TEXT("Turn the red sprinkler wheel.");
			break;
		default: break;
		}
		if (!Request.IsEmpty())
		{
			++TestLine;
			UE_LOG(LogSimpleminded, Log, TEXT("[TEST] request %d: %s"), TestLine, *Request);
			SayToFud(Request);
		}
		return;
	}
	if (CallState == ESMCallState::Idle && !Fud->IsRunningSteps())
	{
		UE_LOG(LogSimpleminded, Log, TEXT("[TEST] placing call"));
		PlaceCall();
		TestWait = 0.f;
		return;
	}
	if (!CanTalk() || Fud->IsBusyTalking()) { TestWait = 0.f; return; }
	TestWait += 1.f;
	if (TestWait < (bRescue ? 2.f : 4.f) || TestLine >= UE_ARRAY_COUNT(Lines)) return;
	if (Stage == ESMStage::Packing && TestLine >= 5) return;
	if (Stage == ESMStage::Kettle && TestLine >= 7) return;
	if (Stage == ESMStage::Kettle && TestLine == 5) TimeRemaining = 304.f;
	// Pick the next line for the current stage (lines 0-1 are stage 1, 2-4 stage 2).
	if (Stage == ESMStage::Packing && TestLine < 2) TestLine = 2;
	if (Stage == ESMStage::BreakRoom && TestLine >= 2) return;
	UE_LOG(LogSimpleminded, Log, TEXT("[TEST] ghost says: %s"), Lines[TestLine]);
	SayToFud(Lines[TestLine++]);
	TestWait = 0.f;
	FScreenshotRequest::RequestScreenshot(Shot, true, false);
}
