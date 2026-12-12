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

namespace
{
	const FLinearColor ColYou(0.55f, 0.85f, 1.f);
	const FLinearColor ColFud(1.f, 0.86f, 0.45f);
	const FLinearColor ColDemon(1.f, 0.32f, 0.22f);
	const FLinearColor ColSystem(0.7f, 0.7f, 0.7f);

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
		UGameplayStatics::PlaySound2D(this, Sound, MusicGain);
		UE_LOG(LogSimpleminded, Log, TEXT("[Music] %s"), Name);
	}
}

void ASMFactoryGameMode::StartMusic(bool bUrgent)
{
	bUrgentMusic = bUrgent;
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
			Memory = Save->Memory;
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
			EnterStage((ESMStage)FMath::Clamp<int32>(Save->Stage, 0, 3), true);
		}
		else
		{
			if (GI) GI->ClearRun();
			EnterStage(ESMStage::BreakRoom, false);
		}
		if (!FParse::Param(FCommandLine::Get(), TEXT("smbench"))) StartMusic(TimeRemaining <= 300.f);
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
			SMFudScript::ExtractCode(TEXT("Use 4 7 1 9 to get through.")) == TEXT("4719") &&
			SMFudScript::ExtractCode(TEXT("Room 2, try four seven one nine for me")) == TEXT("4719") &&
			SMFudScript::ExtractCode(TEXT("Punch 04719")).IsEmpty();
		UE_LOG(LogSimpleminded, Log, TEXT("[BENCH] readback checks %s"), bReadbackOK ? TEXT("passed") : TEXT("FAILED"));
		GetWorldTimerManager().SetTimer(TestTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { BenchTick(); }), 0.2f, true, 4.f);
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
	case ESMStage::BreakRoom: return TEXT("Wake Fud. Get him to the Packing Floor.");
	case ESMStage::Packing: return bKitchenUnlocked ? TEXT("Door unlocked. Send Fud into the Kitchen.") : TEXT("Find the door code. Get Fud to enter it.");
	case ESMStage::Kettle: return bShutterOpen ? TEXT("Shutter open. Send Fud to the Control Room.") : TEXT("Find the lever that opens the shutter.");
	case ESMStage::Control:
	{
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
	ActiveCamera = 0;
	SelectCamera(0);

	CallState = ESMCallState::Idle;
	bFudAwayFromPhone = false;
	bHintPlayedThisStage = false;
	bPendingHint = true;
	HintDelay = bFromSave || Stage == ESMStage::BreakRoom ? 2.0f : 1.0f;
	for (ASMInteractable* I : Interactables) if (ASMPhone* P = Cast<ASMPhone>(I)) P->StopRinging();

	ApplyStageStateFromProgress();

	if (Fud)
	{
		if (bFromSave || Stage == ESMStage::BreakRoom)
		{
			const FName Start = Stage == ESMStage::BreakRoom ? FName(TEXT("s1_start")) : FName(*FString::Printf(TEXT("s%d_entry"), (int32)Stage + 1));
			if (ASMWaypoint* W = FindWaypoint(Start)) Fud->PlaceAt(W->GetActorTransform());
			if (Stage == ESMStage::BreakRoom) Fud->FallAsleep();
		}
		if (Stage == ESMStage::Control && HasFudTrust()) bFudPersuaded = true;
		Fud->ConfigureAgentForStage(Stage, Memory, bFudPersuaded);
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
}

void ASMFactoryGameMode::DebugSetStage(int32 NewStage)
{
	NewStage = FMath::Clamp(NewStage, 0, 3);
	bKitchenUnlocked = NewStage > 1;
	bShutterOpen = NewStage > 2;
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
	Say(TEXT("THE OVERSEER"), Info.HintText, ColDemon, LoadSound(Info.HintSound));
	bHintPlayedThisStage = true;
}

void ASMFactoryGameMode::ReplayHint()
{
	if (!bGameOver) PlayHint(true);
}

void ASMFactoryGameMode::PlaceCall()
{
	if (bGameOver || !Fud) return;
	if (CallState != ESMCallState::Idle) return;
	ASMPhone* Phone = StagePhone();
	if (!Phone) { UE_LOG(LogSimpleminded, Error, TEXT("Stage has no phone")); return; }
	CallState = ESMCallState::Ringing;
	RingTime = 0.f;
	Phone->StartRinging();
	if (RingAudio) RingAudio->Play();
	FSMSubtitle S;
	S.Speaker = TEXT("");
	S.Text = FString::Printf(TEXT("Calling %s..."), *SMGameData::Stage(Stage).Title);
	S.Color = ColSystem;
	OnSubtitle.Broadcast(S);
}

void ASMFactoryGameMode::HangUpCall()
{
	if (CallState == ESMCallState::Idle) return;
	if (ASMPhone* P = StagePhone()) P->StopRinging();
	if (RingAudio) RingAudio->Stop();
	if (HangupSound) UGameplayStatics::PlaySound2D(this, HangupSound);
	const bool bWasConnected = CallState == ESMCallState::Connected;
	CallState = ESMCallState::Idle;
	if (Fud && Fud->IsOnPhone())
	{
		Fud->HangUp();
		if (bWasConnected) Remember(TEXT("The ghost hung up on you once."));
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
	// If he is already holding the phone (picked up while his brain loaded), greet now.
	if (Fud && Fud->IsOnPhone() && CallState == ESMCallState::Connected && !PendingEventOnPickup.IsEmpty())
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
	PendingEventOnPickup = Event.IsEmpty() ? FString(TEXT("You came back to the phone.")) : Event + TEXT(" You went back and picked up the phone to tell the ghost.");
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
		return TEXT("The ringing phone woke you up from your candy nap, and you picked it up. Answer the phone, sleepy and confused.");
	if (Stage == ESMStage::Control && HasFudTrust())
		return TEXT("You picked up the phone. Say just this: Granny always said I'd know a friend. You cheered me on back there. I'll be brave for you, ghost.");
	if (Stage == ESMStage::Control && !bFudPersuaded)
		return TEXT("You picked up the phone. Tell the ghost you're afraid to touch Mr. Grubb's things. Ask if Granny would want you to help.");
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
			Remember(TEXT("The ghost talked to you about Granny."));
		}
		if (Intent.Id == TEXT("common.praise") && !bEncouraged)
		{
			bEncouraged = true;
			Remember(TEXT("The ghost praised you and it made you feel brave."));
		}
		if (Intent.Id == TEXT("common.insult") && bEncouraged)
		{
			bEncouraged = false;
			Remember(TEXT("Then the ghost hurt your feelings and you lost your nerve."));
		}
		return true;
	}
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
	if (++FudRefusals >= 2) Persuade();
	UE_LOG(LogSimpleminded, Log, TEXT("[FUD] too scared to %s (refusal %d)"), *Intent.Action, FudRefusals);
	return false;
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

	// Put the receiver down on the cradle (the line stays open).
	Steps.Add(FFudStep::Do([this]()
	{
		bFudAwayFromPhone = true;
		Fud->HangUp(false);
		FSMSubtitle S;
		S.Text = TEXT("(Fud set the receiver down. You hear footsteps...)");
		S.Color = ColSystem;
		OnSubtitle.Broadcast(S);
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
				All += TEXT(" The power is on, the fire alarm is armed and the sprinklers are ready: everything the ghost asked for is done! You feel like a real hero.");
				bWinPending = true;
				WinCountdown = 14.f;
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
		const FString Prefix = FString::Printf(TEXT("s%d_"), (int32)Stage + 1);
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
				Remember(TEXT("The ghost woke you up in the break room and led you through the door to the Packing Floor."));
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
				Remember(TEXT("You took another nap on the couch while the ghost was talking. Oops."));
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
					Remember(TEXT("The ghost told you the secret code 4 7 1 9 and you unlocked the kitchen door with it."));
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
						Remember(TEXT("The ghost helped you open the big metal shutter with the blue lever."));
						Report(TEXT("You pulled the blue lever and the big metal door across the room went RRRRATTLE and rolled all the way up! There's a room behind it with a sign."));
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
			AddWalkTo(Steps, Shutter);
			if (ASMWaypoint* W = FindWaypoint(TEXT("s4_entry"))) Steps.Add(FFudStep::MoveTo(W->GetActorLocation()));
			Steps.Add(FFudStep::Do([this]()
			{
				Remember(TEXT("Then you walked through the shutter into Mr. Grubb's control room, where you're not supposed to touch anything."));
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
	// The cuts carry the score for precise synchronization with picture and VO.
	if (!FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Movies") / (bWon ? TEXT("Ending_Win.mp4") : TEXT("Ending_Lose.mp4"))))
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
		NextCapture = FPlatformTime::Seconds() + 1.0 / 20.;
		FScreenshotRequest::RequestScreenshot(true);
	}
#endif
	if (bGameOver) return;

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

	// Ringing: Fud answers when he's free.
	if (CallState == ESMCallState::Ringing && Fud)
	{
		RingTime += DeltaSeconds;
		const bool bAsleep = Fud->GetFudState() == EFudState::Asleep;
		const float AnswerAfter = bAsleep ? 8.5f : 2.5f;
		if (RingTime >= AnswerAfter && (bAsleep || Fud->IsIdleForPhone()))
		{
			UE_LOG(LogSimpleminded, Log, TEXT("[CALL] Fud answers (asleep=%d)"), bAsleep ? 1 : 0);
			if (bAsleep) Fud->WakeUpAndAnswer(StagePhone());
			else Fud->AnswerPhone(StagePhone());
			CallState = ESMCallState::Ringing; // stays ringing until he picks up
			RingTime = -1000.f;                // only trigger once
		}
	}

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
	if (ASMPlayerController* PC = Cast<ASMPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		PC->ViewCamera(StageCameras[ActiveCamera]);
	}
}

void ASMFactoryGameMode::CycleCamera(int32 Delta)
{
	SelectCamera(ActiveCamera + Delta);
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
		static const TArray<TArray<FBenchLine>> L = {
			{ // break room
				{ TEXT("You picked up the ringing phone. The ringing phone woke you up from your candy nap, and you picked it up. Answer the phone, sleepy and confused."), TEXT("!") },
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
				{ TEXT("go under the big metal door into the next room"), TEXT("s3.shutter") },
				{ TEXT("hurry up we don't have much time"), TEXT("common.hurry") },
				FParse::Param(FCommandLine::Get(), TEXT("smtrust"))
					? FBenchLine{ TEXT("well done buddy"), TEXT("common.praise") }
					: FBenchLine{ TEXT("you are the dumbest person I have ever met"), TEXT("common.insult") },
			},
			{ // control
				{ TEXT("pickup"), TEXT("!") },
				{ TEXT("turn the main power back on"), TEXT("s4.breaker") },
				{ TEXT("it's okay, your granny wants you to, you won't get in trouble I promise"), TEXT("s4.persuade") },
				{ TEXT("flip that breaker handle up"), TEXT("s4.breaker") },
				{ TEXT("look in the desk for a little key"), TEXT("s4.drawer") },
				{ TEXT("put the key in the fire alarm and turn it"), TEXT("s4.alarm") },
				{ TEXT("now spin the big red wheel on the pipe"), TEXT("s4.valve") },
				{ TEXT("sorry, can you say that again"), TEXT("") },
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

void ASMFactoryGameMode::StopRecordingRun()
{
	if (!CaptureHandle.IsValid()) return;
	UGameViewportClient::OnScreenshotCaptured().Remove(CaptureHandle);
	CaptureHandle.Reset();
	UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, TEXT("Game"), RecordingDir);
	UE_LOG(LogSimpleminded, Log, TEXT("[Reel] Recorded %.2fs"), FPlatformTime::Seconds() - RecordingStart);
}
#endif

void ASMFactoryGameMode::TestTick()
{
	static const TCHAR* Lines[] = {
		TEXT("Hello Fud! Wake up, it's the ghost on the phone."),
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
	const FString Shot = FPaths::ProjectSavedDir() / TEXT("Screenshots") / FString::Printf(TEXT("smtest_%03d.png"), (int32)TestSeconds);
	const bool bRescue = FParse::Param(FCommandLine::Get(), TEXT("smrescue"));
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
		int32 BestCam = 0;
		if (Stage == ESMStage::BreakRoom && TestLine >= 2) BestCam = 1;
		if (Stage == ESMStage::Packing) BestCam = TestLine >= 4 ? 2 : TestLine == 3 ? 1 : 0;
		if (Stage == ESMStage::Kettle && TestLine >= 6) BestCam = 2;
		if (Stage == ESMStage::Control && (TestLine == 12 || TestLine < 10)) BestCam = 1;
		if (BestCam != ActiveCamera) SelectCamera(BestCam);
	}
	if (TestStage != Stage)
	{
		UE_LOG(LogSimpleminded, Log, TEXT("[TEST] stage %d"), (int32)Stage);
		TestStage = Stage;
		FScreenshotRequest::RequestScreenshot(Shot, true, false);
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
