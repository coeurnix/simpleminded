// Copyright (c) 2026 Coeurnix. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "SMTypes.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogSimpleminded, Log, All);

/** The puzzle stages of the factory, in play order. Patrol and Blackout are phases in the Kettle Room. */
UENUM(BlueprintType)
enum class ESMStage : uint8
{
	BreakRoom = 0,
	Packing   = 1,
	Kettle    = 2,
	Patrol    = 3, // Grubb makes his rounds: hide Fud and keep the line quiet
	Blackout  = 4, // the lights are out: talk Fud to the shutter over Grubb's walkie-talkie
	Control   = 5,
	Count     = 6 UMETA(Hidden)
};

/** What Fud is physically doing right now. */
UENUM(BlueprintType)
enum class EFudState : uint8
{
	Asleep,      // lying on the couch (stage 1 start)
	Idle,        // standing around, not on the phone
	Walking,     // moving to a spot
	OnPhone,     // holding the receiver, listening or talking
	Acting,      // doing an action at a spot (lever, keypad, ...)
	Celebrating,
};

/** One "line" shown in the subtitle area. */
USTRUCT(BlueprintType)
struct FSMSubtitle
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FString Speaker;
	UPROPERTY(BlueprintReadOnly) FString Text;
	UPROPERTY(BlueprintReadOnly) FLinearColor Color = FLinearColor::White;
	/** Voiced lines unfold over this many seconds, in step with the voice. 0 = show at once. */
	float RevealSeconds = 0.f;
};

/** A tool Fud can choose to perform, offered to the Tryll ToolCall node. */
struct FSMToolSpec
{
	FString Name;
	FString Description;
	/** Parameter name -> description. All parameters are strings. */
	TArray<TPair<FString, FString>> Params;
};

/** Static, authored data for one stage. */
struct FSMStageInfo
{
	FString Title;            // shown on the CCTV overlay, e.g. "BREAK ROOM"
	FString HintText;         // the Overseer's hint (subtitle text of the VO)
	FString HintSound;        // /Game path of the VO sound wave
	FString Situation;        // what Fud perceives, fed to the agent each turn
	FString PhoneId;          // the land-line in this stage
	TArray<FString> CameraIds;
	TArray<FSMToolSpec> Tools;
};

/** Authored content for the whole game (prompts, hints, tools). */
namespace SMGameData
{
	const FSMStageInfo& Stage(ESMStage Stage);
	/** The room a stage plays in (1-4): cameras, waypoints and the CAM label follow the room. */
	int32 RoomNumber(ESMStage Stage);
	/** The stage's section of fud_script.json ("s1".."s4", "s3b", "s3c"). */
	FString ScriptKey(ESMStage Stage);
	FString FudPersona();
	/** Maya1 voice description for Fud. */
	FString FudVoiceDescription();
	FString ActionSystemPrompt();
	FString TimeWarningText(int32 MinutesLeft);
	FString TimeWarningSound(int32 MinutesLeft);
	/** Phrases the speech recognizer should favor (one per line). */
	FString Hotwords();
}
