// Copyright (c) 2026 Coeurnix. MIT License.
// Fud's script book: what the ghost might say (examples, embedded by Tryll's ClassifyIntent) and the menu of lines Fud may
// answer with for each intent. Lives in Content/Script/fud_script.json so writers can tune it without recompiling.
#pragma once

#include "CoreMinimal.h"
#include "SMTypes.h"

struct FFudIntent
{
	FString Id;                 // e.g. "s2.enter_code"
	FString Action;             // game action (tool name) the intent triggers, or empty for talk only
	TArray<FString> Examples;   // things the ghost might say
	TArray<FString> Lines;      // what Fud may say back
	TArray<FString> RefuseLines;// control room: what he says while still too scared to touch things
};

namespace SMFudScript
{
	/** Loads (once) and returns whether a script is available. */
	bool IsLoaded();

	/** Common intents plus the stage's own. */
	TArray<const FFudIntent*> ForStage(ESMStage Stage);
	const FFudIntent* Find(const FString& Id);

	/** Fud's menu of reactions to a game outcome ("keypad_right", ...). Empty when unknown. */
	TArray<FString> EventLines(const FString& EventId);
	/** Every line Fud can be scripted to say (intent lines, refusals, event lines), placeholders filled in. */
	TArray<FString> AllLines();

	/**
	 * Writes the stage's example phrases as a Tryll embedded-string-storage (config + records) under the storage root and
	 * returns the config path relative to that root, or empty on failure.
	 */
	FString WriteStageKb(ESMStage Stage, const FString& StorageRoot);

	/** The directive IntentToInstruction attaches for this intent: "say one of these lines". */
	FString Instruction(const FFudIntent& Intent, bool bAfraid);

	/** Which scripted event a game outcome text is (the last outcome mentioned wins), or empty. */
	FString EventIdFor(const FString& OutcomeText);

	/** Same, for a game event: the outcome plus the menu of reactions. */
	FString EventInstruction(const FString& WhatHappened, const TArray<FString>& Lines);

	/** Fills {code} / {color} style placeholders out of what the ghost said. */
	FString ExtractCode(const FString& GhostText);
	FString ExtractColor(const FString& GhostText);
}
