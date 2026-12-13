// Copyright (c) 2026 Coeurnix. MIT License.

#include "FudCharacter.h"
#include "FudAnimInstance.h"
#include "NavigationInvokerComponent.h"
#include "SMInteractable.h"
#include "SMFactoryGameMode.h"
#include "SMGameInstance.h"
#include "AIController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TryllAgentComponent.h"
#include "TryllAgent.h"
#include "TryllSpeakerComponent.h"
#include "TryllWorkflowAsset.h"
#include "TryllVoiceProfile.h"
#include "TryllAgentVariables.h"
#include "TryllGraphDescription.h"
#include "Generated/TryllNodeParamsFactory.h"
#include "TryllIntentClassification.h"
#include "TryllRuntimeSettings.h"
#include "SMFudScript.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

namespace
{
	const TCHAR* GAnimDir = TEXT("/Game/Characters/Fud/Anims/");
	const FName GHandBone = TEXT("Bip01 R Hand");

	struct FAnimDef { const TCHAR* Key; const TCHAR* Asset; };
	const FAnimDef GAnimDefs[] = {
		{ TEXT("Idle"), TEXT("m_idle_neutral_01") },
		{ TEXT("Idle2"), TEXT("m_idle_neutral_02") },
		{ TEXT("Scratch"), TEXT("m_idle_scratch_head_01") },
		{ TEXT("LookAround"), TEXT("m_idle_look_around_01") },
		{ TEXT("Nervous"), TEXT("m_idle_nervous_01") },
		{ TEXT("Yawn"), TEXT("m_idle_yawn_01") },
		{ TEXT("PhoneTalk"), TEXT("m_cell_phone_talk_01") },
		{ TEXT("PhoneListen"), TEXT("m_cell_phone_listen_01") },
		{ TEXT("Excited"), TEXT("m_gestic_talk_excited_01") },
		{ TEXT("Shrug"), TEXT("m_gestic_shrug_01") },
		{ TEXT("Accept"), TEXT("m_gestic_listen_accept_01") },
		{ TEXT("Deny"), TEXT("m_gestic_listen_deny_01") },
		{ TEXT("Cheer"), TEXT("m_cheer_01") },
		{ TEXT("Clap"), TEXT("m_claphands_01") },
		{ TEXT("Work"), TEXT("m_work_table") },
		{ TEXT("WorkMid"), TEXT("m_work_mid") },
		{ TEXT("Knock"), TEXT("m_knock_door") },
		{ TEXT("TryDoor"), TEXT("m_try_door_outwards") },
		{ TEXT("SitIdle"), TEXT("m_sit_chair_breathe_01") },
		{ TEXT("SitYawn"), TEXT("m_sit_chair_idle_yawn") },
		{ TEXT("StandUp"), TEXT("m_sit_stand_up_chair_01") },
		{ TEXT("SitDown"), TEXT("m_sit_down_chair_01") },
		{ TEXT("Crouch"), TEXT("m_crouch_idle") },
		{ TEXT("CrouchIn"), TEXT("m_crouch_in") },
		{ TEXT("CrouchOut"), TEXT("m_crouch_out") },
		{ TEXT("Laugh"), TEXT("m_gestic_laugh_loud") },
		{ TEXT("Eat"), TEXT("m_drink_drinking") },
		{ TEXT("Walk"), TEXT("m_walk_funny_01") },
		{ TEXT("Walk2"), TEXT("m_walk_funny_02") },
		{ TEXT("Run"), TEXT("m_run_funny_02") },
	};
}

AFudCharacter::AFudCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetAnimInstanceClass(UFudAnimInstance::StaticClass());
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = 115.f;
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 240.f, 0.f);
	Move->MaxAcceleration = 400.f;
	Move->BrakingDecelerationWalking = 600.f;
	bUseControllerRotationYaw = false;

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	Agent = CreateDefaultSubobject<UTryllAgentComponent>(TEXT("FudAgent"));
	Agent->bAutoCreateOnConnect = false;
	Agent->bMaintainDialogueHistory = true;
	Speaker = CreateDefaultSubobject<UTryllSpeakerComponent>(TEXT("FudVoice"));
	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
	NavInvoker->SetGenerationRadii(4500.f, 5500.f);
}

void AFudCharacter::BeginPlay()
{
	Super::BeginPlay();
	FootstepSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/SFX/SFX_Step.SFX_Step"));
	LoadAnims();

	// Placed instances can come out of the level without the native anim instance: make sure it runs.
	USkeletalMeshComponent* SkelMesh = GetMesh();
	SkelMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	if (!Cast<UFudAnimInstance>(SkelMesh->GetAnimInstance()))
	{
		SkelMesh->SetAnimInstanceClass(UFudAnimInstance::StaticClass());
		SkelMesh->InitAnim(true);
	}
	UE_LOG(LogSimpleminded, Log, TEXT("Fud anim instance: %s (mesh %s)"), *GetNameSafe(SkelMesh->GetAnimInstance()), *GetNameSafe(SkelMesh->GetSkeletalMeshAsset()));

	Agent->Speaker = Speaker;
	Agent->OnAgentReady.AddDynamic(this, &AFudCharacter::HandleAgentReady);
	Agent->OnAnswerText.AddDynamic(this, &AFudCharacter::HandleAnswerText);
	Agent->OnTurnComplete.AddDynamic(this, &AFudCharacter::HandleTurnComplete);
	Agent->OnToolCall.AddDynamic(this, &AFudCharacter::HandleToolCall);
	Agent->OnIntentClassified.AddDynamic(this, &AFudCharacter::HandleIntent);
	Agent->OnError.AddDynamic(this, &AFudCharacter::HandleAgentError);
	Speaker->OnTtsAudioStarted.AddDynamic(this, &AFudCharacter::HandleTtsStarted);
	Speaker->OnTtsAudioFinished.AddDynamic(this, &AFudCharacter::HandleTtsFinished);
	Speaker->OnTtsPcm.AddUObject(this, &AFudCharacter::HandlePcm);

	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->GetPathFollowingComponent()->OnRequestFinished.AddUObject(this, &AFudCharacter::OnMoveFinished);
	}

	if (UFudAnimInstance* A = FudAnim())
	{
		A->Play(GetAnim(TEXT("Idle")), true, 0.f);
	}
}

void AFudCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Agent) Agent->DestroyAgent();
	Super::EndPlay(Reason);
}

void AFudCharacter::LoadAnims()
{
	for (const FAnimDef& D : GAnimDefs)
	{
		const FString Path = FString::Printf(TEXT("%s%s.%s"), GAnimDir, D.Asset, D.Asset);
		if (UAnimSequence* S = LoadObject<UAnimSequence>(nullptr, *Path))
		{
			Anims.Add(D.Key, S);
		}
		else
		{
			UE_LOG(LogSimpleminded, Warning, TEXT("Fud animation missing: %s"), *Path);
		}
	}
}

UAnimSequence* AFudCharacter::GetAnim(FName Key) const
{
	const TObjectPtr<UAnimSequence>* A = Anims.Find(Key);
	return A ? A->Get() : nullptr;
}

UFudAnimInstance* AFudCharacter::FudAnim() const
{
	return Cast<UFudAnimInstance>(GetMesh()->GetAnimInstance());
}

// ── Agent ─────────────────────────────────────────────────────────────────────

void AFudCharacter::ConfigureAgentForStage(ESMStage Stage, const FString& Memory, bool bPersuaded)
{
	const FSMStageInfo& Info = SMGameData::Stage(Stage);
	ConfiguredStage = Stage;
	if (Stage == ESMStage::BreakRoom && Memory.IsEmpty())
	{
		LastGhostText.Reset();
		LastSpoken.Reset();
	}
	bAgentReady = false;
	bAwaitingActions = false;
	PendingActions.Reset();

	Workflow = NewObject<UTryllWorkflowAsset>(this, TEXT("FudWorkflow"));

	// 1) reply: Fud's spoken answer, streamed straight into Fud's cloned voice (Pocket TTS).
	UTryllGenerateAndSpeakParams* Reply = UTryllNodeParamsFactory::MakeGenerateAndSpeakParams(Workflow);
	Reply->bOverrideSystemPrompt = true;
	Reply->SystemPrompt = SMGameData::FudPersona();
	Reply->bOverrideTemplate = true;
	Reply->Template = TEXT(
		"(Stage directions for Fud, not spoken by the caller.)\n"
		"Where you are and what you see right now: {{var.situation}}\n"
		"What has happened so far tonight: {{var.memory}}\n"
		"Things you could do here if the caller asks: {{var.abilities}}\n"
		"{{#instructions}}{{text}}\n{{/instructions}}");
	Reply->Placement = ETryllPlacement::BeforeUserAsUser; // Qwen3.5 templates allow only one (leading) system message
	Reply->Sampling.bOverrideTemperature = true;
	Reply->Sampling.Temperature = 0.35f;
	Reply->Sampling.bOverrideMaxTokens = true;
	Reply->Sampling.MaxTokens = 64;
	Reply->OutputFilter.bStripAsteriskSpans = true;
	Reply->OutputFilter.bStripSpeakerPrefix = true;
	Reply->OutputFilter.bStripParenSpans = true;
	// Speak each line in one piece: separate synthesis calls per clause left long, unnatural gaps at commas.
	Reply->MinSentenceChars = 400;
	Reply->FirstChunkMaxChars = 0;
	Reply->DefaultExit = TEXT("gate");

	// 2) gate: game events ("[EVENT] ...") only get a spoken reaction, never actions.
	UTryllBranchParams* Gate = UTryllNodeParamsFactory::MakeBranchParams(Workflow);
	Gate->Test = ETryllBranchTest::Regex;
	Gate->Values = { TEXT("^\\[EVENT\\]") };
	Gate->ThenExit = TEXT("");
	Gate->ElseExit = TEXT("frame");

	// Script-book mode (preferred): the caller's line is matched against example phrasings with Tryll's embedding
	// ClassifyIntent; the matched intent attaches Fud's menu of lines (IntentToInstruction) and the game performs the
	// intent's action. The LLM only voices one of the scripted lines, so he stays on track.
	FString KbPath;
	if (SMFudScript::IsLoaded())
	{
		const UTryllRuntimeSettings* RS = GetDefault<UTryllRuntimeSettings>();
		FString Root = RS ? RS->StorageDataFolder : FString(TEXT("TryllStorage"));
		if (FPaths::IsRelative(Root)) Root = FPaths::Combine(FPaths::ProjectDir(), Root);
		KbPath = SMFudScript::WriteStageKb(Stage, Root);
	}
	const bool bScript = !KbPath.IsEmpty();
	UTryllClassifyIntentParams* Classify = nullptr;
	UTryllIntentToInstructionParams* Beat = nullptr;
	UTryllIntentToInstructionParams* Hesitate = nullptr;
	UTryllBranchParams* Trust = nullptr;
	auto* EventKind = UTryllNodeParamsFactory::MakeBranchParams(Workflow);
	auto* Question = UTryllNodeParamsFactory::MakeBranchParams(Workflow);
	auto* ReadLine = UTryllNodeParamsFactory::MakeTransformParams(Workflow);
	auto* ReadVoice = UTryllNodeParamsFactory::MakeSpeakParams(Workflow);
	if (bScript)
	{
		// Exact lines (recall, directions, pickup) bypass both generation and action matching.
		Gate->ThenExit = TEXT("eventKind");

		EventKind->Test = ETryllBranchTest::Equals;
		EventKind->Values = { TEXT("[EVENT] readback") };
		EventKind->ThenExit = TEXT("readback");
		EventKind->ElseExit = TEXT("reply");

		ReadLine->Template = TEXT("{{var.readback}}");
		ReadLine->DefaultExit = TEXT("readbackVoice");

		ReadVoice->bOverrideInput = true;
		ReadVoice->Input = FTryllSlotInput(TEXT("readback"));
		ReadVoice->MinSentenceChars = 400;
		// Questions about past actions and explicitly cancelled commands must not move Fud.

		Question->Test = ETryllBranchTest::Regex;
		Question->Values = { TEXT("^[ ]*([Dd]id you |[Hh]ave you |[Ww]hy did |[Ww]hat did |[Ww]hat does |[Ww]hat happens if |[Ww]here is |[Ww]here are |[Ww]ho is |[Aa]re you |[Ii]s the |[Ii]s it |[Hh]ow did )") };
		Question->ThenExit = TEXT("clarify");
		Question->ElseExit = TEXT("classify");
		Gate->ElseExit = TEXT("question");
		Reply->DefaultExit = TEXT("");

		Classify = UTryllNodeParamsFactory::MakeClassifyIntentParams(Workflow);
		Classify->EmbeddedStringStorage.Path = KbPath;
		Classify->MetadataField = TEXT("intent");
		Classify->MatchMode = ETryllIntentMatchMode::NearestExample;
		Classify->Threshold = 0.43f;
		Classify->Margin = 0.055f;
		Classify->NotifyClient = ETryllNotifyClient::Always;
		Classify->FoundExit = TEXT("trust");
		Classify->UnsureExit = TEXT("clarify");
		Classify->NotFoundExit = TEXT("clarify");

		// Resolve willingness before generation. Never give Qwen a choice between
		// an acceptance and a refusal for the same physical action.
		Trust = UTryllNodeParamsFactory::MakeBranchParams(Workflow);
		Trust->Test = ETryllBranchTest::Equals;
		Trust->bOverrideVariable = true;
		Trust->Variable = TEXT("courage");
		Trust->Values = { TEXT("afraid") };
		Trust->ThenExit = TEXT("hesitate");
		Trust->ElseExit = TEXT("beat");
		Hesitate = UTryllNodeParamsFactory::MakeIntentToInstructionParams(Workflow);
		Hesitate->DefaultExit = TEXT("decision");
		Beat = UTryllNodeParamsFactory::MakeIntentToInstructionParams(Workflow);
		for (const FFudIntent* I : SMFudScript::ForStage(Stage))
		{
			Beat->InlineKeys.Add(I->Id);
			FTryllLocalizableText T;
			Hesitate->InlineKeys.Add(I->Id);
			T.Text = SMFudScript::Instruction(*I, true);
			Hesitate->Instructions.Add(T);
			T.Text = SMFudScript::Instruction(*I, false);
			Beat->Instructions.Add(T);
		}
		Beat->bOverrideOutputName = true;
		Beat->OutputName = FTryllSlotName(TEXT("beat"));
		Beat->DefaultExit = TEXT("decision");
	}
	UE_LOG(LogSimpleminded, Log, TEXT("Fud brain for stage %d: %s"), (int32)Stage, bScript ? *FString(TEXT("script book ") + KbPath) : TEXT("free LLM + action picker"));

	// 3) frame: put the caller's words and Fud's answer side by side for the action picker.
	UTryllTransformParams* Frame = UTryllNodeParamsFactory::MakeTransformParams(Workflow);
	Frame->Template = TEXT(
		"Situation: {{var.situation}}\n"
		"The caller said: {{user_message}}\n"
		"Fud answered: {{slot.reply}}\n"
		"Which action(s) does Fud now go and do, if any?");
	Frame->DefaultExit = TEXT("act");

	// 4) act: Fud's body picks from the stage's action menu (detected, executed by the game).
	UTryllToolCallParams* Act = UTryllNodeParamsFactory::MakeToolCallParams(Workflow);
	Act->bOverrideInput = true;
	Act->Input = FTryllSlotInput(TEXT("frame"));
	Act->bOverrideSystemPrompt = true;
	Act->SystemPrompt = SMGameData::ActionSystemPrompt();
	Act->Mode = ETryllToolCallMode::DetectOnly;
	Act->bParallelToolCalls = true;
	Act->Disposition = ETryllToolCallDisposition::Notify;
	Act->Sampling.bOverrideTemperature = true;
	Act->Sampling.Temperature = 0.f;
	Act->Sampling.bOverrideMaxTokens = true;
	Act->Sampling.MaxTokens = 220;
	FString Abilities;
	for (const FSMToolSpec& T : Info.Tools)
	{
		FTryllToolDefinition Def;
		Def.Name = T.Name;
		Def.Description = T.Description;
		for (const TPair<FString, FString>& P : T.Params)
		{
			FTryllToolParamDefinition PD;
			PD.Name = P.Key;
			PD.Type = TEXT("string");
			PD.Description = P.Value;
			Def.Parameters.Add(PD);
		}
		Act->Tools.Add(Def);
		Abilities += (Abilities.IsEmpty() ? TEXT("") : TEXT(" ")) + T.Description;
	}

	const FString Llm = USMGameInstance::LlmModel;
	if (bScript)
	{
		// Unmatched speech never triggers an action, but Fud still answers it in character, with the call so far in mind
		// (the agent keeps the conversation), so "Don't worry, it won't" or small talk gets a real reply.
		auto* Clarify = DuplicateObject<UTryllGenerateAndSpeakParams>(Reply, Workflow);
		Clarify->Template = Reply->Template + TEXT(
			"This time the caller did not ask for anything you know how to do. Answer what the caller just said in one or two short "
			"sentences, in character, remembering what was said on this call. Do not say you will go anywhere, touch or do anything. "
			"If the caller seems to want something done, ask them to say plainly what.\n");
		Clarify->Sampling.Temperature = 0.6f;
		Clarify->Sampling.MaxTokens = 48;
		Clarify->DefaultExit = TEXT("");
		// A matched action is a commitment. Route to a per-action grammar so
		// the model can choose phrasing but cannot contradict game state.
		auto* Decision = UTryllNodeParamsFactory::MakeTransformParams(Workflow);
		Decision->Template = TEXT("{{#instructions}}{{text}}{{/instructions}}");
		Decision->DefaultExit = TEXT("reply");
		FTryllGraphBuilder Graph;
		Graph.AddNode(TEXT("gate"), Gate)
			.AddNode(TEXT("eventKind"), EventKind)
			.AddNode(TEXT("question"), Question)
			.AddNode(TEXT("readback"), ReadLine)
			.AddNode(TEXT("readbackVoice"), ReadVoice)
			.AddNode(TEXT("decision"), Decision)
			.AddNode(TEXT("clarify"), Clarify)
			.AddNode(TEXT("classify"), Classify)
			.AddNode(TEXT("trust"), Trust)
			.AddNode(TEXT("hesitate"), Hesitate)
			.AddNode(TEXT("beat"), Beat)
			.AddNode(TEXT("reply"), Reply);
		int32 Choice = 0;
		for (const FFudIntent* I : SMFudScript::ForStage(Stage))
		{
			if (I->Action.IsEmpty() && I->Id != TEXT("s4.persuade")) continue;
			auto AddChoice = [&](const TArray<FString>& Lines)
			{
				if (Lines.IsEmpty()) return;
				const FString Route = FString::Printf(TEXT("check%d"), ++Choice);
				const FString Node = FString::Printf(TEXT("promise%d"), Choice);
				auto* Match = UTryllNodeParamsFactory::MakeBranchParams(Workflow);
				Match->bOverrideInput = true;
				Match->Input = FTryllSlotInput(TEXT("decision"));
				Match->Test = ETryllBranchTest::Contains;
				Match->Values = { Lines[0] };
				Match->ThenExit = Node;
				Match->ElseExit = Decision->DefaultExit;
				Decision->DefaultExit = Route;
				Graph.AddNode(Route, Match);
				if (I->Action == TEXT("pull_lever") || I->Action == TEXT("enter_door_code"))
				{
					// Read back the exact arguments used by the game, including
					// leading zeroes. The agent never guesses a missing digit.
					auto* Echo = UTryllNodeParamsFactory::MakeTransformParams(Workflow);
					Echo->Template = I->Action == TEXT("pull_lever") ? TEXT("{{var.lever}}") : TEXT("{{var.keypad}}");
					Echo->DefaultExit = Node + TEXT("voice");
					auto* VoiceNode = UTryllNodeParamsFactory::MakeSpeakParams(Workflow);
					VoiceNode->bOverrideInput = true;
					VoiceNode->Input = FTryllSlotInput(Node);
					VoiceNode->MinSentenceChars = 400;
					Graph.AddNode(Node, Echo).AddNode(Echo->DefaultExit, VoiceNode);
					return;
				}
				auto* Promise = DuplicateObject<UTryllGenerateAndSpeakParams>(Reply, Workflow);
				Promise->bOverrideGrammar = true;
				TArray<FString> Literals;
				for (const FString& Line : Lines)
				{
					Literals.Add(TEXT("\"") + Line.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("\""), TEXT("\\\"")) + TEXT("\""));
				}
				Promise->Grammar = TEXT("root ::= ") + FString::Join(Literals, TEXT(" | ")) + TEXT("\n");
				Graph.AddNode(Node, Promise);
			};
			AddChoice(I->Lines);
			AddChoice(I->RefuseLines);
		}
		Workflow->Graph = Graph.SetStartNode(TEXT("gate"))
			.SetDefaultModelName(Llm)
			.Build();
	}
	else
	{
		Workflow->Graph = FTryllGraphBuilder()
			.AddNode(TEXT("reply"), Reply)
			.AddNode(TEXT("gate"), Gate)
			.AddNode(TEXT("frame"), Frame)
			.AddNode(TEXT("act"), Act)
			.SetStartNode(TEXT("reply"))
			.SetDefaultModelName(Llm)
			.Build();
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("smttsall")))
	{
		// Voice check: speak each message verbatim (no LLM), exactly as the game's voice pipeline would.
		auto* Say = UTryllNodeParamsFactory::MakeSpeakParams(Workflow);
		Say->MinSentenceChars = 400;
		Workflow->Graph = FTryllGraphBuilder().AddNode(TEXT("say"), Say).SetStartNode(TEXT("say")).SetDefaultModelName(Llm).Build();
	}

	auto MakeVar = [](const TCHAR* Name, const FString& Value)
	{
		FTryllVariableDecl D;
		D.Name = Name;
		D.Type = ETryllVariableType::String;
		D.StringValue = Value;
		return D;
	};
	FString Situation = Info.Situation;
	if (Stage == ESMStage::Control)
	{
		Situation += bPersuaded
			? TEXT(" You trust this caller now. You are brave enough to touch things. Use the willing lines.")
			: TEXT(" You are still too scared to touch Mr. Grubb's things.");
	}
	Workflow->Variables = {
		MakeVar(TEXT("situation"), Situation),
		MakeVar(TEXT("readback"), TEXT("")),
		MakeVar(TEXT("lever"), TEXT("")),
		MakeVar(TEXT("keypad"), TEXT("")),
		MakeVar(TEXT("courage"), Stage == ESMStage::Control && !bPersuaded ? TEXT("afraid") : TEXT("brave")),
		MakeVar(TEXT("memory"), Memory.IsEmpty() ? FString(TEXT("Nothing yet; you just woke up.")) : Memory),
		MakeVar(TEXT("abilities"), Abilities),
	};

	if (!Voice)
	{
		Voice = NewObject<UTryllVoiceProfile>(this, TEXT("FudVoiceProfile"));
		FTryllVoiceProfileData& V = Voice->Voice;
		const FString Model = USMGameInstance::VoiceModel();
		V.TtsModelName = FTryllModelName(Model);
		V.SentenceGapMs = 120.f;
		if (Model.StartsWith(TEXT("Maya1")))
		{
			// Maya1 voices Fud from a description; each mood is a delivery clause on top of it.
			V.VoiceDescription = SMGameData::FudVoiceDescription();
			auto Mode = [](const TCHAR* Name, const TCHAR* Instruction)
			{
				FTryllDeliveryMode M;
				M.Name = Name;
				M.Instruction = Instruction;
				return M;
			};
			V.DeliveryModes = {
				Mode(TEXT("excited"), TEXT("excited")),
				Mode(TEXT("frightened"), TEXT("scared")),
				Mode(TEXT("sleepy"), TEXT("sleepy, drowsy and slow")),
				Mode(TEXT("happy"), TEXT("happy")),
				Mode(TEXT("nervous"), TEXT("nervous")),
			};
		}
		else
		{
			// Pocket TTS clones Fud from a reference clip; each mood is its own clip of the same voice.
			auto Clip = [](const TCHAR* Mood) { FTryllStoragePath P; P.Path = FString::Printf(TEXT("Simpleminded/voices/fud/%s.wav"), Mood); return P; };
			V.ReferenceVoice = Clip(TEXT("neutral"));
			// Pocket TTS or Qwen3-TTS Base: both clone Fud from a reference clip; each mood is its own clip of the same voice.
			const bool bSpeedControl = Model.StartsWith(TEXT("Pocket"));
			auto Mode = [&Clip, bSpeedControl](const TCHAR* Name, float SpeedScale)
			{
				FTryllDeliveryMode M;
				M.Name = Name;
				M.ReferenceVoice = Clip(Name);
				M.SpeedScale = bSpeedControl ? SpeedScale : 1.f; // Qwen3-TTS has no speed control
				return M;
			};
			V.DeliveryModes = {
				Mode(TEXT("excited"), 1.08f),
				Mode(TEXT("frightened"), 1.05f),
				Mode(TEXT("sleepy"), 0.9f),
				Mode(TEXT("happy"), 1.0f),
				Mode(TEXT("nervous"), 1.0f),
			};
		}
	}
	Agent->VoiceProfile = Voice;
	Agent->WorkflowAsset = Workflow;
	PendingSituation = Situation;
	PendingMemory = Memory;

	if (Agent->HasLiveAgent())
	{
		Agent->DestroyAgent();
	}
	OnStatus.Broadcast(TEXT("Fud is waking up his brain..."));
	Agent->CreateAgent();
}

void AFudCharacter::InstallPauseLimiter()
{
	const TSharedPtr<FTryllAgent>& Native = Agent ? Agent->GetAgent() : nullptr;
	if (!Native.IsValid() || FParse::Param(FCommandLine::Get(), TEXT("smrawtts"))) return;
	TWeakObjectPtr<AFudCharacter> Weak(this);
	Native->SetOnTtsAudioFormat([Weak](const FString& NodeName, uint32 SampleRate, uint16 Channels, uint16 Bits)
	{
		if (AFudCharacter* Self = Weak.Get())
		{
			Self->PauseFrame.Reset();
			Self->PauseRunFrames = 0;
			Self->PauseRate = (int32)SampleRate;
			if (Self->Speaker) Self->Speaker->HandleFormat(NodeName, SampleRate, Channels, Bits);
		}
	});
	Native->SetOnTtsAudio([Weak](const FString& NodeName, TArrayView<const int16> Pcm)
	{
		AFudCharacter* Self = Weak.Get();
		if (!Self || !Self->Speaker) return;
		// 10 ms frames; a frame whose peak stays under the noise floor counts as pause.
		const int32 FrameLen = FMath::Max(1, Self->PauseRate / 100);
		const int32 MaxPauseFrames = 26;  // 260 ms: a natural breath between sentences
		const int16 Floor = 150;
		Self->PauseOut.Reset();
		for (const int16 S : Pcm)
		{
			Self->PauseFrame.Add(S);
			if (Self->PauseFrame.Num() < FrameLen) continue;
			int32 Peak = 0;
			for (const int16 X : Self->PauseFrame) Peak = FMath::Max(Peak, FMath::Abs((int32)X));
			Self->PauseRunFrames = Peak < Floor ? Self->PauseRunFrames + 1 : 0;
			if (Self->PauseRunFrames <= MaxPauseFrames) Self->PauseOut.Append(Self->PauseFrame);
			Self->PauseFrame.Reset();
		}
		if (Self->PauseOut.Num() > 0) Self->Speaker->HandleAudio(NodeName, Self->PauseOut);
	});
}

void AFudCharacter::HandleAgentReady()
{
	bAgentReady = true;
	InstallPauseLimiter();
	UE_LOG(LogSimpleminded, Log, TEXT("Fud agent ready for stage %d"), (int32)ConfiguredStage);
	OnStatus.Broadcast(FString());
	if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>())
	{
		GM->OnFudAgentReady();
	}
}

bool AFudCharacter::IsAgentReady() const
{
	return bAgentReady && Agent && Agent->IsAgentReady();
}

void AFudCharacter::Reassure()
{
	const FString Situation = SMGameData::Stage(ESMStage::Control).Situation +
		TEXT(" The caller convinced you it's okay to touch things. You are brave now.");
	PendingSituation = Situation;
	if (UTryllAgentVariables* Vars = Agent->GetVariables())
	{
		Vars->SetStringVariable(TEXT("situation"), Situation);
		Vars->SetStringVariable(TEXT("courage"), TEXT("brave"));
	}
}

void AFudCharacter::SetMemory(const FString& Memory)
{
	PendingMemory = Memory;
	if (UTryllAgentVariables* Vars = Agent->GetVariables())
	{
		Vars->SetStringVariable(TEXT("memory"), Memory);
	}
}

bool AFudCharacter::IsBusyTalking() const
{
	return bTurnInFlight || bSpeaking;
}

static FString Readback(const FString& Action, const FString& Argument)
{
	if (Action == TEXT("pull_lever"))
		return Argument.IsEmpty() ? TEXT("Which lever? Red, blue or yellow?")
			: FString::Printf(TEXT("The %s one? I'll give that lever a tug."), *Argument);
	if (Argument.Len() != 4) return TEXT("Four buttons. Could you tell me all four numbers?");
	FString Digits;
	for (TCHAR Digit : Argument) { Digits.AppendChar(Digit); Digits.AppendChar(' '); }
	return Digits + TEXT("... I'll punch that in by the door.");
}

void AFudCharacter::HearGhost(const FString& Text)
{
	if (!IsAgentReady() || (!IsOnPhone() && !bBenchMode)) return;
	LastIntent.Reset();
	LastAction.Reset();
	if (bTurnInFlight || bSpeaking)
	{
		InterruptSpeech();
	}
	PendingActions.Reset();
	bAwaitingActions = false;
	CurrentLine.Reset();
	ResetSubtitleReveal();
	// Route questions about the conversation around the action classifier.
	FString Query;
	for (TCHAR Ch : Text.ToLower())
		if (FChar::IsAlnum(Ch) || Ch == ' ') Query.AppendChar(Ch);
	Query.TrimStartAndEndInline();
	const bool bRecall = Query.Contains(TEXT("what did i just ask")) || Query.Contains(TEXT("what did i ask"))
		|| Query.Contains(TEXT("what did i say")) || Query.Contains(TEXT("what did i tell"))
		|| Query.Contains(TEXT("what did i just say")) || Query.Contains(TEXT("what did i just tell"))
		|| Query.Contains(TEXT("what i just asked")) || Query.Contains(TEXT("what was my last question"))
		|| Query.Contains(TEXT("what was my last request")) || Query.Contains(TEXT("repeat what i"));
	if (bRecall)
	{
		const FString Previous = LastGhostText.Left(180);
		SendEvent(Previous.IsEmpty() ? TEXT("First question. [SAY] I haven't heard a request yet. What do you need?")
			: FString(TEXT("Recall. [SAY] You said, ")) + Previous);
		return;
	}
	if (Query == TEXT("say again") || Query == TEXT("repeat that") || Query == TEXT("what did you say")
		|| Query == TEXT("what did you just say") || Query == TEXT("can you repeat that"))
	{
		SendEvent(LastSpoken.IsEmpty() ? TEXT("No previous reply. [SAY] Can you hear me now?") :
			FString(TEXT("Repeat. [SAY] ")) + LastSpoken);
		return;
	}
	LastGhostText = Text;
	if ((Query.StartsWith(TEXT("dont ")) || Query.StartsWith(TEXT("do not ")) || Query.StartsWith(TEXT("please dont ")))
		&& !Query.Contains(TEXT("worry")) && !Query.Contains(TEXT("be afraid")) && !Query.Contains(TEXT("be scared"))
		&& !Query.Contains(TEXT("instead")) && !Query.Contains(TEXT("but ")) && !Query.Contains(TEXT("forget")))
	{
		SendEvent(TEXT("Wait. [SAY] Okay. I'll wait."));
		return;
	}
	if (Query.Contains(TEXT("why are you here")) || Query.Contains(TEXT("how did you get here"))
		|| Query.Contains(TEXT("why are you in the factory")) || Query.Contains(TEXT("what happened to you"))
		|| Query.Contains(TEXT("how did you get locked")) || Query.Contains(TEXT("why are you locked")))
	{
		SendEvent(TEXT("Explain your visit. [SAY] I slipped away from the tour, ate a pile of stale candy they'd thrown out and fell asleep. When I woke up the doors were locked."));
		return;
	}
	if (Query.Contains(TEXT("do you work here")) || Query.Contains(TEXT("do you work at"))
		|| Query.Contains(TEXT("are you an employee")) || Query.Contains(TEXT("is grubb your boss")))
	{
		SendEvent(TEXT("Explain your visit. [SAY] No, I'm just here for the tour. I think they left without me."));
		return;
	}
	if (UTryllAgentVariables* Vars = Agent->GetVariables())
	{
		if (ConfiguredStage == ESMStage::Packing)
			Vars->SetStringVariable(TEXT("keypad"), Readback(TEXT("enter_door_code"), SMFudScript::ExtractCode(Text)));
		if (ConfiguredStage == ESMStage::Kettle)
			Vars->SetStringVariable(TEXT("lever"), Readback(TEXT("pull_lever"), SMFudScript::ExtractColor(Text)));
	}
	bTurnInFlight = true;
	SinceTurnComplete = 0.f;
	OnStatus.Broadcast(TEXT("Fud is thinking..."));
	SpeechRequestedAt = FPlatformTime::Seconds(); FirstAudioAt = 0.0;
	Agent->SendMessage(Text);
}

void AFudCharacter::SendEvent(const FString& Text)
{
	if (!IsAgentReady()) return;
	if (bTurnInFlight)
	{
		Agent->Cancel();
		Speaker->StopPlayback();
	}
	CurrentLine.Reset();
	ResetSubtitleReveal();
	bTurnInFlight = true;
	SinceTurnComplete = 0.f;
	LastIntent.Reset();
	LastAction.Reset();
	SpeechRequestedAt = FPlatformTime::Seconds(); FirstAudioAt = 0.0;
	// "<what happened> [SAY] <line>": the game already knows what Fud should say (steering in the dark).
	FString Happened, Line;
	if (Text.Split(TEXT(" [SAY] "), &Happened, &Line))
	{
		UE_LOG(LogSimpleminded, Log, TEXT("[EVENT] id=(given line)"));
		if (SMFudScript::IsLoaded() && Agent->GetVariables())
		{
			CurrentLine = Line;
			Agent->GetVariables()->SetStringVariable(TEXT("readback"), Line);
			Agent->SendMessage(TEXT("[EVENT] readback"));
			return;
		}
		Agent->SendMessage(FString::Printf(TEXT("[EVENT] %s\nSay exactly this and nothing else: %s"), *Happened, *Line));
		return;
	}
	const FString EventId = SMFudScript::EventIdFor(Text);
	UE_LOG(LogSimpleminded, Log, TEXT("[EVENT] id=%s"), EventId.IsEmpty() ? TEXT("(free)") : *EventId);
	Agent->SendMessage(SMFudScript::EventInstruction(Text, SMFudScript::EventLines(EventId)));
}

void AFudCharacter::InterruptSpeech()
{
	if (bTurnInFlight) Agent->Cancel();
	Speaker->StopPlayback();
	bSpeaking = false;
	bTurnInFlight = false;
}

void AFudCharacter::SetMood(const FString& DeliveryMode, float Intensity)
{
	if (IsAgentReady()) Agent->SetDeliveryMode(DeliveryMode, Intensity);
}

void AFudCharacter::HandleAnswerText(const FString& NodeName, const FString& Text, bool bIsFinal)
{
	if (NodeName != TEXT("reply") && NodeName != TEXT("clarify") && !NodeName.StartsWith(TEXT("promise")) && !NodeName.IsEmpty()) return;
	if (!bIsFinal) CurrentLine += Text;
	else if (!Text.IsEmpty()) CurrentLine = Text;
	OnStatus.Broadcast(FString());
	// The subtitle itself is revealed by UpdateSubtitleReveal, in time with the voice.
}

void AFudCharacter::ResetSubtitleReveal()
{
	RevealedChars = 0;
	SpokenSeconds = 0.f;
	AudioSecondsReceived = 0.f;
	SinceSpeechStopped = 0.f;
	FallbackSeconds = 0.f;
}

void AFudCharacter::UpdateSubtitleReveal(float DeltaSeconds)
{
	const int32 Len = CurrentLine.Len();
	if (Len == 0 || RevealedChars >= Len) return;

	if (bSpeaking) { SpokenSeconds += DeltaSeconds; SinceSpeechStopped = 0.f; }
	else SinceSpeechStopped += DeltaSeconds;

	float Target = SpokenSeconds * CharsPerSecond;
	const bool bTextDone = !bTurnInFlight;
	if (AudioSecondsReceived <= 0.f && bTextDone && SinceTurnComplete > 1.f)
	{
		// No voice (model missing or muted): unfold at a comfortable reading pace.
		FallbackSeconds += DeltaSeconds;
		Target = FallbackSeconds * 22.f;
	}
	if (bTextDone && AudioSecondsReceived > 0.f && !bSpeaking && SinceSpeechStopped > 1.5f)
	{
		Target = Len; // the voice has finished: show whatever is left
	}

	int32 N = FMath::Clamp(FMath::FloorToInt(Target), 0, Len);
	if (N > 0 && N < Len)
	{
		// Finish the current word so text never stops mid-word.
		while (N < Len && !FChar::IsWhitespace(CurrentLine[N])) ++N;
	}
	if (N <= RevealedChars) return;
	RevealedChars = N;
	const bool bAll = RevealedChars >= Len && bTextDone;
	if (bAll && AudioSecondsReceived > 0.5f)
	{
		// Learn Fud's real speaking rate for the next lines.
		CharsPerSecond = FMath::Clamp(FMath::Lerp(CharsPerSecond, Len / AudioSecondsReceived, 0.5f), 8.f, 24.f);
	}
	OnLine.Broadcast(CurrentLine.Left(RevealedChars), bAll);
}

void AFudCharacter::HandleToolCall(const FString& ToolName, const FString& ArgumentsJson)
{
	FFudAction A;
	A.Name = ToolName;
	TSharedPtr<FJsonObject> Obj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ArgumentsJson);
	if (FJsonSerializer::Deserialize(Reader, Obj) && Obj.IsValid())
	{
		for (const auto& KV : Obj->Values)
		{
			FString V;
			if (KV.Value->TryGetString(V)) A.Args.Add(FString(KV.Key), V);
			else
			{
				double N;
				if (KV.Value->TryGetNumber(N)) A.Args.Add(FString(KV.Key), FString::Printf(TEXT("%.0f"), N));
			}
		}
	}
	UE_LOG(LogSimpleminded, Log, TEXT("Fud decided: %s %s"), *ToolName, *ArgumentsJson);
	PendingActions.Add(A);
}

void AFudCharacter::HandleIntent(const FTryllIntentClassification& C)
{
	UE_LOG(LogSimpleminded, Log, TEXT("[INTENT] %s status=%s dist=%.3f runner=%s(%.3f) for \"%s\""), *C.Intent, *C.Status, C.Distance,
		*C.RunnerUpIntent, C.RunnerUpDistance, *LastGhostText);
	LastIntent = FString::Printf(TEXT("%s/%s %.2f"), *C.Intent, *C.Status, C.Distance);
	if (C.Status != TEXT("found")) return;
	const FFudIntent* I = SMFudScript::Find(C.Intent);
	if (!I) return;
	ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>();
	if (GM && !GM->OnFudIntent(*I)) return; // e.g. still too scared in the control room
	// "Don't worry, it won't": once talked round he goes and does what he just refused.
	if (I->Action.IsEmpty() && GM)
		if (const FFudIntent* Retry = GM->TakeRetryIntent()) I = Retry;
	if (I->Action.IsEmpty()) return;
	FFudAction A;
	A.Name = I->Action;
	if (A.Name == TEXT("enter_door_code") || A.Name == TEXT("pull_lever"))
	{
		const bool bCode = A.Name == TEXT("enter_door_code");
		const FString Arg = bCode ? SMFudScript::ExtractCode(LastGhostText) : SMFudScript::ExtractColor(LastGhostText);
		// Transform + Speak produces PCM only. Supply the same text to subtitles.
		CurrentLine = Readback(A.Name, Arg);
		OnStatus.Broadcast(FString());
		if (Arg.IsEmpty() || (bCode && Arg.Len() != 4)) return;
		A.Args.Add(bCode ? TEXT("code") : TEXT("color"), Arg);
	}
	else if (A.Name == TEXT("walk_to") || A.Name == TEXT("hide")) A.Args.Add(TEXT("place"), LastGhostText);
	A.Args.Add(TEXT("said"), LastGhostText);
	UE_LOG(LogSimpleminded, Log, TEXT("Fud decided: %s (intent %s)"), *A.Name, *I->Id);
	LastAction = A.Name;
	for (const auto& KV : A.Args) if (KV.Key != TEXT("place") && KV.Key != TEXT("said")) LastAction += FString::Printf(TEXT(" %s=%s"), *KV.Key, *KV.Value);
	PendingActions.Add(A);
}

void AFudCharacter::HandleTurnComplete(ETryllTurnStatus Status, const FString& DebugInfo, int32 Tokens)
{
	bTurnInFlight = false;
	if (Status != ETryllTurnStatus::Success) PendingActions.Reset();
	SinceTurnComplete = 0.f;
	if (!CurrentLine.IsEmpty()) LastSpoken = CurrentLine;
	UE_LOG(LogSimpleminded, Log, TEXT("[TURN] status=%d tokens=%d actions=%d text=%s debug=%s"), (int32)Status, Tokens, PendingActions.Num(), *CurrentLine, *DebugInfo.Left(1500));
	OnStatus.Broadcast(FString());
	if (Status == ETryllTurnStatus::Success && PendingActions.Num() > 0)
	{
		bAwaitingActions = true;
	}
}

void AFudCharacter::HandleAgentError(const FString& Message)
{
	UE_LOG(LogSimpleminded, Error, TEXT("Fud agent error: %s"), *Message);
	bTurnInFlight = false;
	PendingActions.Reset();
	bAwaitingActions = false;
	OnStatus.Broadcast(FString(TEXT("Static on the line... (")) + Message.Left(80) + TEXT(")"));
}

void AFudCharacter::HandleTtsStarted() { bSpeaking = true; }
void AFudCharacter::HandleTtsFinished() { bSpeaking = false; Envelope = 0.f; }

void AFudCharacter::HandlePcm(const TArray<float>& Samples, int32 SampleRate)
{
	double Sum = 0.0;
	for (float S : Samples) Sum += S * S;
	const float Rms = Samples.Num() ? FMath::Sqrt(Sum / Samples.Num()) : 0.f;
	if (SampleRate > 0) AudioSecondsReceived += (float)Samples.Num() / SampleRate;
	if (FirstAudioAt == 0.0) FirstAudioAt = FPlatformTime::Seconds();
	static const bool bDump = FParse::Param(FCommandLine::Get(), TEXT("smwav"));
	if (bDump) { SpeechDump.Append(Samples); SpeechDumpRate = SampleRate; }
	Envelope = FMath::Max(Envelope * 0.6f, FMath::Clamp(Rms * 6.f, 0.f, 1.f));
}

void AFudCharacter::DumpSpeech(const FString& Name)
{
	if (SpeechDump.Num() == 0) return;
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("TtsDump");
	IFileManager::Get().MakeDirectory(*Dir, true);
	TArray<uint8> Bytes;
	const int32 N = SpeechDump.Num();
	auto Put32 = [&Bytes](uint32 V) { Bytes.Append((uint8*)&V, 4); };
	auto Put16 = [&Bytes](uint16 V) { Bytes.Append((uint8*)&V, 2); };
	Bytes.Append((const uint8*)"RIFF", 4); Put32(36 + N * 2); Bytes.Append((const uint8*)"WAVEfmt ", 8);
	Put32(16); Put16(1); Put16(1); Put32(SpeechDumpRate); Put32(SpeechDumpRate * 2); Put16(2); Put16(16);
	Bytes.Append((const uint8*)"data", 4); Put32(N * 2);
	for (float F : SpeechDump) Put16((uint16)(int16)FMath::Clamp(FMath::RoundToInt(F * 32767.f), -32768, 32767));
	FFileHelper::SaveArrayToFile(Bytes, *(Dir / Name + TEXT(".wav")));
	SpeechDump.Reset();
}

void AFudCharacter::TryRunPendingActions()
{
	if (!bAwaitingActions || bTurnInFlight) return;
	if (bBenchMode) { bAwaitingActions = false; PendingActions.Reset(); return; }
	// Let him finish his sentence before he puts the phone down (or give up waiting after a moment).
	if (bSpeaking && SinceTurnComplete < 12.f) return;
	if (RevealedChars < CurrentLine.Len() && SinceTurnComplete < 12.f) return; // let the subtitle finish too
	if (SinceTurnComplete < 0.4f) return;
	bAwaitingActions = false;
	TArray<FFudAction> Actions = MoveTemp(PendingActions);
	PendingActions.Reset();
	if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>())
	{
		GM->ExecuteFudActions(Actions);
	}
}

// ── Body ──────────────────────────────────────────────────────────────────────

bool AFudCharacter::IsIdleForPhone() const
{
	return State == EFudState::Idle && !IsRunningSteps();
}

void AFudCharacter::PlaceAt(const FTransform& T)
{
	const FVector Loc = T.GetLocation() + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f);
	SetActorLocationAndRotation(Loc, FRotator(0.f, T.Rotator().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
}

void AFudCharacter::FallAsleep()
{
	Steps.Reset();
	bStepActive = false;
	State = EFudState::Asleep;
	GetCharacterMovement()->DisableMovement();
	if (UFudAnimInstance* A = FudAnim())
	{
		A->Play(GetAnim(TEXT("SitIdle")), true, 0.3f, 0.f, 0.6f);
		A->HeadTilt = 0.f;
	}
}

void AFudCharacter::WakeUpAndAnswer(ASMPhone* Phone)
{
	if (State != EFudState::Asleep) { AnswerPhone(Phone); return; }
	State = EFudState::Acting;
	if (UFudAnimInstance* A = FudAnim()) A->HeadTilt = 0.f;
	TArray<FFudStep> S;
	// The stand-up animation is root locked: glide the capsule off the seat while he rises,
	// so his feet land on the floor in front of the sofa instead of inside it.
	UAnimSequence* Stand = GetAnim(TEXT("StandUp"));
	S.Add(FFudStep::Do([this, Stand]()
	{
		const float Len = Stand ? Stand->GetPlayLength() : 2.f;
		SlideFrom = GetActorLocation();
		SlideTo = SlideFrom + GetActorForwardVector() * 78.f;
		SlideTime = 0.f;
		SlideDelay = 0.05f;
		SlideDuration = FMath::Max(0.3f, Len * 0.55f);
	}));
	S.Add(FFudStep::PlayAnim(Stand));
	S.Add(FFudStep::Do([this]()
	{
		if (SlideTime >= 0.f) SetActorLocation(SlideTo, false, nullptr, ETeleportType::TeleportPhysics);
		SlideTime = -1.f;
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		State = EFudState::Idle;
	}));
	RunSteps(MoveTemp(S), [this, Phone]() { AnswerPhone(Phone); });
}

void AFudCharacter::AnswerPhone(ASMPhone* Phone)
{
	if (!Phone) return;
	if (State == EFudState::Asleep) { WakeUpAndAnswer(Phone); return; }
	const FTransform Stand = Phone->GetStandTransform();
	TArray<FFudStep> S;
	S.Add(FFudStep::MoveTo(Stand.GetLocation()));
	S.Add(FFudStep::Face(Stand.Rotator()));
	S.Add(FFudStep::Do([this, Phone]()
	{
		HeldPhone = Phone;
		Phone->DetachReceiverTo(GetMesh(), GHandBone);
		Phone->MovingPart->SetRelativeLocation(FVector(4.f, 3.f, 3.f));
		Phone->MovingPart->SetRelativeRotation(FRotator(0.f, 90.f, 160.f));
		State = EFudState::OnPhone;
		UpdatePhoneAnim();
		if (ASMFactoryGameMode* GM = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>())
		{
			GM->OnFudPickedUp(Phone);
		}
	}));
	State = EFudState::Walking;
	RunSteps(MoveTemp(S));
}

void AFudCharacter::HangUp(bool bAnimate)
{
	if (HeldPhone)
	{
		HeldPhone->ReturnReceiver();
		HeldPhone = nullptr;
	}
	InterruptSpeech();
	if (State == EFudState::OnPhone) State = EFudState::Idle;
	if (UFudAnimInstance* A = FudAnim()) A->Play(GetAnim(TEXT("Idle")), true, 0.3f);
}

void AFudCharacter::StartRadio()
{
	bRadio = true;
	if (HeldPhone) { HeldPhone->ReturnReceiver(); HeldPhone = nullptr; }
	State = EFudState::OnPhone;
	UpdatePhoneAnim();
}

void AFudCharacter::StopRadio()
{
	if (!bRadio) return;
	bRadio = false;
	if (State == EFudState::OnPhone) State = EFudState::Idle;
}

void AFudCharacter::LowerRadio()
{
	if (State == EFudState::OnPhone) State = EFudState::Idle;
	if (UFudAnimInstance* A = FudAnim()) A->Play(GetAnim(TEXT("Idle")), true, 0.3f);
}

void AFudCharacter::RunSteps(TArray<FFudStep>&& InSteps, TFunction<void()> OnDone)
{
	if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
	Steps = MoveTemp(InSteps);
	StepsDone = MoveTemp(OnDone);
	bStepActive = false;
	bMoving = false;
	StartNextStep();
}

void AFudCharacter::StartNextStep()
{
	bStepActive = false;
	if (Steps.Num() == 0)
	{
		if (State == EFudState::Walking || State == EFudState::Acting) State = EFudState::Idle;
		if (StepsDone)
		{
			TFunction<void()> Done = MoveTemp(StepsDone);
			StepsDone = nullptr;
			Done();
		}
		return;
	}
	FFudStep& S = Steps[0];
	bStepActive = true;
	StepTimer = 0.f;
	UFudAnimInstance* A = FudAnim();
	static const TCHAR* StepNames[] = { TEXT("MoveTo"), TEXT("Face"), TEXT("Anim"), TEXT("Wait"), TEXT("Call") };
	UE_LOG(LogSimpleminded, Log, TEXT("[FUD] step %s %s (state %d, %d left)"), StepNames[FMath::Clamp((int32)S.Type, 0, 4)],
		S.Anim ? *S.Anim->GetName() : (S.Type == FFudStep::EType::MoveTo ? *S.Location.ToCompactString() : TEXT("")), (int32)State, Steps.Num());
	switch (S.Type)
	{
	case FFudStep::EType::MoveTo:
	{
		State = EFudState::Walking;
		AAIController* AI = Cast<AAIController>(GetController());
		const FVector Target = S.Location;
		UE_LOG(LogSimpleminded, Log, TEXT("[Walk] from %s to %s"), *GetActorLocation().ToString(), *Target.ToString());
		if (!AI || FVector::Dist2D(GetActorLocation(), Target) < 20.f)
		{
			Steps.RemoveAt(0);
			StartNextStep();
			return;
		}
		FAIMoveRequest Req(Target);
		Req.SetAcceptanceRadius(8.f);
		Req.SetUsePathfinding(true);
		Req.SetAllowPartialPath(false);
		Req.SetReachTestIncludesAgentRadius(false);
		Req.SetProjectGoalLocation(true);
		const FPathFollowingRequestResult R = AI->MoveTo(Req);
		if (R.Code == EPathFollowingRequestResult::Failed)
		{
			UE_LOG(LogSimpleminded, Warning, TEXT("Fud could not path to %s; sliding there."), *Target.ToString());
			SetActorLocation(FVector(Target.X, Target.Y, GetActorLocation().Z));
			Steps.RemoveAt(0);
			StartNextStep();
			return;
		}
		if (R.Code == EPathFollowingRequestResult::AlreadyAtGoal)
		{
			Steps.RemoveAt(0);
			StartNextStep();
			return;
		}
		bMoving = true;
		break;
	}
	case FFudStep::EType::Face:
		FaceFrom = GetActorRotation();
		FaceTo = FRotator(0.f, S.Rotation.Yaw, 0.f);
		if (A && A->GetCurrent() != GetAnim(TEXT("Idle")) && State != EFudState::OnPhone) A->Play(GetAnim(TEXT("Idle")), true, 0.25f);
		break;
	case FFudStep::EType::Anim:
		State = State == EFudState::OnPhone ? State : EFudState::Acting;
		if (A && S.Anim)
		{
			const float Len = A->Play(S.Anim, S.bLoop, 0.25f);
			if (S.Duration <= 0.f) S.Duration = Len;
		}
		else
		{
			S.Duration = FMath::Max(S.Duration, 0.5f);
		}
		break;
	case FFudStep::EType::Wait:
		break;
	case FFudStep::EType::Call:
	{
		TFunction<void()> Fn = MoveTemp(S.Fn);
		Steps.RemoveAt(0);
		bStepActive = false; // Fn may start a new step list (which sets this again)
		if (Fn) Fn();
		// Fn may have started a new step list; only continue if not.
		if (!bStepActive) StartNextStep();
		return;
	}
	}
}

void AFudCharacter::OnMoveFinished(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	if (!bMoving) return;
	bMoving = false;
	if (Steps.Num() > 0 && Steps[0].Type == FFudStep::EType::MoveTo)
	{
		UE_LOG(LogSimpleminded, Log, TEXT("[Walk] reached %s remaining=%.0f result=%d"), *GetActorLocation().ToString(),
			FVector::Dist2D(GetActorLocation(), Steps[0].Location), (int32)Result.Code);
		if (!Result.IsSuccess() || FVector::Dist2D(GetActorLocation(), Steps[0].Location) > 80.f)
		{
			// Unreachable spot: get as close as reasonable and carry on (never strand the puzzle).
			const FVector T = Steps[0].Location;
			if (FVector::Dist2D(GetActorLocation(), T) > 80.f)
			{
				SetActorLocation(FVector(T.X, T.Y, GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
		Steps.RemoveAt(0);
		StartNextStep();
	}
}

void AFudCharacter::UpdateLocomotionAnim(float DeltaSeconds)
{
	UFudAnimInstance* A = FudAnim();
	if (!A) return;
	const float Speed = GetVelocity().Size2D();
	if (State == EFudState::Walking || bMoving)
	{
		if (Speed > 10.f)
		{
			A->Play(GetAnim(TEXT("Walk")), true, 0.2f, 0.f, FMath::Clamp(Speed / 105.f, 0.6f, 1.4f));
		}
		else if (A->GetCurrent() == GetAnim(TEXT("Walk")))
		{
			A->Play(GetAnim(TEXT("Idle")), true, 0.25f);
		}
	}
	else if (State == EFudState::Idle && !IsRunningSteps())
	{
		IdleClock += DeltaSeconds;
		if (A->IsFinished() || (A->GetCurrent() != GetAnim(TEXT("Idle")) && A->GetCurrent() != GetAnim(TEXT("Idle2")) && A->GetCurrent() != GetAnim(TEXT("Scratch")) && A->GetCurrent() != GetAnim(TEXT("LookAround"))))
		{
			A->Play(GetAnim(TEXT("Idle")), true, 0.3f);
		}
		if (IdleClock > NextFidget)
		{
			IdleClock = 0.f;
			NextFidget = FMath::FRandRange(7.f, 14.f);
			static const FName Fidgets[] = { TEXT("Scratch"), TEXT("LookAround"), TEXT("Idle2") };
			const FName Pick = Fidgets[FMath::RandRange(0, 2)];
			A->Play(GetAnim(Pick), false, 0.3f);
		}
	}
}

void AFudCharacter::UpdatePhoneAnim()
{
	UFudAnimInstance* A = FudAnim();
	if (!A || State != EFudState::OnPhone || IsRunningSteps()) return;
	UAnimSequence* Want = bSpeaking ? GetAnim(TEXT("PhoneTalk")) : GetAnim(TEXT("PhoneListen"));
	if (Want && A->GetCurrent() != Want) A->Play(Want, true, 0.35f);
}

void AFudCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bTurnInFlight) SinceTurnComplete += DeltaSeconds;
	TryRunPendingActions();

	if (SlideTime >= 0.f)
	{
		SlideTime += DeltaSeconds;
		const float A = FMath::SmoothStep(0.f, 1.f, (SlideTime - SlideDelay) / SlideDuration);
		SetActorLocation(FMath::Lerp(SlideFrom, SlideTo, A), false, nullptr, ETeleportType::TeleportPhysics);
		if (A >= 1.f) SlideTime = -1.f;
	}

	// Step runner.
	if (bStepActive && Steps.Num() > 0)
	{
		FFudStep& S = Steps[0];
		StepTimer += DeltaSeconds;
		switch (S.Type)
		{
		case FFudStep::EType::Face:
		{
			const float Alpha = FMath::Clamp(StepTimer / FMath::Max(S.Duration, 0.01f), 0.f, 1.f);
			SetActorRotation(FMath::Lerp(FaceFrom, FaceTo, FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f)));
			if (Alpha >= 1.f) { Steps.RemoveAt(0); StartNextStep(); }
			break;
		}
		case FFudStep::EType::Anim:
		case FFudStep::EType::Wait:
			if (StepTimer >= S.Duration) { Steps.RemoveAt(0); StartNextStep(); }
			break;
		case FFudStep::EType::MoveTo:
			// Safety net: never walk forever.
			if (StepTimer > 25.f) { bMoving = false; SetActorLocation(FVector(S.Location.X, S.Location.Y, GetActorLocation().Z)); Steps.RemoveAt(0); StartNextStep(); }
			break;
		default: break;
		}
	}

	if (bMoving && GetVelocity().Size2D() > 65.f && FootstepSound)
	{
		FootstepTimer -= DeltaSeconds;
		if (FootstepTimer <= 0.f)
		{
			UGameplayStatics::PlaySound2D(this, FootstepSound, 0.27f, FMath::FRandRange(0.94f, 1.05f));
			FootstepTimer = 0.39f;
		}
	}
	else FootstepTimer = 0.12f;
	UpdateLocomotionAnim(DeltaSeconds);
	UpdatePhoneAnim();
	UpdateSubtitleReveal(DeltaSeconds);

	if (UFudAnimInstance* A = FudAnim())
	{
		A->JawOpen = FMath::FInterpTo(A->JawOpen, bSpeaking ? Envelope : 0.f, DeltaSeconds, 18.f);
		Envelope = FMath::Max(0.f, Envelope - DeltaSeconds * 2.f);
		const float TargetTilt = State == EFudState::Asleep ? 0.f : 0.f;
		A->HeadTilt = FMath::FInterpTo(A->HeadTilt, TargetTilt, DeltaSeconds, 3.f);
	}
}
