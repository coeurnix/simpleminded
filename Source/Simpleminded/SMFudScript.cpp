// Copyright (c) 2026 Coeurnix. MIT License.

#include "SMFudScript.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	struct FScriptBook
	{
		bool bLoaded = false;
		TMap<FString, TArray<FFudIntent>> Stages; // "common", "s1".."s4"
		TMap<FString, TArray<FString>> Events;
	};

	TArray<FString> Strings(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
	{
		TArray<FString> Out;
		const TArray<TSharedPtr<FJsonValue>>* Arr;
		if (O->TryGetArrayField(Field, Arr))
		{
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				FString S;
				if (V->TryGetString(S) && !S.TrimStartAndEnd().IsEmpty()) Out.Add(S.TrimStartAndEnd());
			}
		}
		return Out;
	}

	FScriptBook& Book()
	{
		static FScriptBook B;
		if (B.bLoaded) return B;
		B.bLoaded = true;
		FString Json;
		const FString File = FPaths::ProjectContentDir() / TEXT("Script/fud_script.json");
		if (!FFileHelper::LoadFileToString(Json, *File))
		{
			UE_LOG(LogSimpleminded, Warning, TEXT("Fud script missing: %s"), *File);
			return B;
		}
		TSharedPtr<FJsonObject> Root;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root.IsValid())
		{
			UE_LOG(LogSimpleminded, Error, TEXT("Fud script is not valid JSON: %s"), *File);
			return B;
		}
		const TSharedPtr<FJsonObject>* Stages;
		if (Root->TryGetObjectField(TEXT("stages"), Stages))
		{
			for (const auto& KV : (*Stages)->Values)
			{
				TArray<FFudIntent>& List = B.Stages.FindOrAdd(FString(KV.Key));
				for (const TSharedPtr<FJsonValue>& V : KV.Value->AsArray())
				{
					const TSharedPtr<FJsonObject> O = V->AsObject();
					if (!O) continue;
					FFudIntent I;
					I.Id = O->GetStringField(TEXT("id"));
					O->TryGetStringField(TEXT("action"), I.Action);
					I.Examples = Strings(O, TEXT("examples"));
					I.Lines = Strings(O, TEXT("lines"));
					I.RefuseLines = Strings(O, TEXT("refuse_lines"));
					if (!I.Id.IsEmpty() && I.Examples.Num() && I.Lines.Num()) List.Add(MoveTemp(I));
				}
			}
		}
		const TSharedPtr<FJsonObject>* Events;
		if (Root->TryGetObjectField(TEXT("events"), Events))
		{
			for (const auto& KV : (*Events)->Values)
			{
				TArray<FString> Lines;
				if (KV.Value->Type == EJson::Array)
				{
					for (const TSharedPtr<FJsonValue>& V : KV.Value->AsArray()) Lines.Add(V->AsString());
				}
				else if (KV.Value->Type == EJson::Object)
				{
					Lines = Strings(KV.Value->AsObject(), TEXT("lines"));
				}
				if (Lines.Num()) B.Events.Add(FString(KV.Key), Lines);
			}
		}
		int32 N = 0;
		for (const auto& KV : B.Stages) N += KV.Value.Num();
		UE_LOG(LogSimpleminded, Log, TEXT("Fud script loaded: %d intents, %d events"), N, B.Events.Num());
		return B;
	}

	FString StageKey(ESMStage Stage) { return SMGameData::ScriptKey(Stage); }

	FString Bullets(const TArray<FString>& Lines)
	{
		FString Out;
		for (const FString& L : Lines) Out += TEXT("- ") + L + TEXT("\n");
		return Out;
	}
}

bool SMFudScript::IsLoaded()
{
	return Book().Stages.Num() > 0;
}

TArray<const FFudIntent*> SMFudScript::ForStage(ESMStage Stage)
{
	TArray<const FFudIntent*> Out;
	FScriptBook& B = Book();
	const TArray<FFudIntent>* Own = B.Stages.Find(StageKey(Stage));
	// A stage intent named like a common one ("s3c.surroundings") replaces it in that stage.
	auto Overridden = [Own](const FString& Id)
	{
		if (!Own) return false;
		const FString Suffix = Id.Mid(Id.Find(TEXT(".")));
		for (const FFudIntent& I : *Own) if (I.Id.EndsWith(Suffix)) return true;
		return false;
	};
	if (const TArray<FFudIntent>* L = B.Stages.Find(TEXT("common")))
	{
		for (const FFudIntent& I : *L) if (!Overridden(I.Id)) Out.Add(&I);
	}
	if (Own) for (const FFudIntent& I : *Own) Out.Add(&I);
	return Out;
}

const FFudIntent* SMFudScript::Find(const FString& Id)
{
	for (const auto& KV : Book().Stages)
	{
		for (const FFudIntent& I : KV.Value) if (I.Id == Id) return &I;
	}
	return nullptr;
}

TArray<FString> SMFudScript::EventLines(const FString& EventId)
{
	const TArray<FString>* L = Book().Events.Find(EventId);
	return L ? *L : TArray<FString>();
}

FString SMFudScript::WriteStageKb(ESMStage Stage, const FString& StorageRoot)
{
	const TArray<const FFudIntent*> Intents = ForStage(Stage);
	if (Intents.Num() == 0) return FString();

	TArray<TSharedPtr<FJsonValue>> Records;
	for (const FFudIntent* I : Intents)
	{
		for (int32 i = 0; i < I->Examples.Num(); ++i)
		{
			TSharedPtr<FJsonObject> R = MakeShared<FJsonObject>();
			R->SetStringField(TEXT("id"), FString::Printf(TEXT("%s#%d"), *I->Id, i));
			R->SetStringField(TEXT("text"), I->Examples[i]);
			TSharedPtr<FJsonObject> M = MakeShared<FJsonObject>();
			M->SetStringField(TEXT("intent"), I->Id);
			R->SetObjectField(TEXT("metadata"), M);
			Records.Add(MakeShared<FJsonValueObject>(R));
		}
	}
	FString RecordsJson;
	FJsonSerializer::Serialize(Records, TJsonWriterFactory<>::Create(&RecordsJson));

	const FString Key = StageKey(Stage);
	const FString RelDir = TEXT("Simpleminded/fud_script");
	const FString Dir = FPaths::Combine(StorageRoot, RelDir);
	// The Shipping server can only consume pre-baked indexes. Do not change
	// the serialized records (or require a writable installation) in a package.
	if (FPlatformProperties::RequiresCookedData()) return RelDir / (Key + TEXT(".json"));
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString RecordsName = Key + TEXT(".kb.json");
	const FString ConfigName = Key + TEXT(".json");
	// v0.11: the embedding model and fields live in a schema document the KB config references.
	const FString SchemaName = TEXT("fud_intents.schema.json");
	const FString Schema = TEXT(
		"{\n  \"version\": 1,\n  \"embedding_model\": \"All-MiniLM-L6-v2 (Q4_K_M)\",\n"
		"  \"fields\": [ { \"name\": \"intent\", \"type\": \"string\", \"default\": \"\" } ]\n}\n");
	const FString Config = FString::Printf(TEXT(
		"{\n  \"version\": 1,\n  \"schema\": \"%s\",\n  \"records_file\": \"%s\",\n  \"index_file\": \"%s.index\"\n}\n"), *SchemaName, *RecordsName, *Key);

	// Only rewrite when the content changed, so the server can keep its cached index.
	auto WriteIfChanged = [](const FString& Path, const FString& Text)
	{
		FString Old;
		if (FFileHelper::LoadFileToString(Old, *Path) && Old == Text) return true;
		return FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	};
	if (!WriteIfChanged(Dir / SchemaName, Schema) || !WriteIfChanged(Dir / RecordsName, RecordsJson) || !WriteIfChanged(Dir / ConfigName, Config)) return FString();
	return RelDir / ConfigName;
}

FString SMFudScript::Instruction(const FFudIntent& I, bool bAfraid)
{
	// A conversational match is context, never a menu of compulsory catchphrases.
	if (I.Action.IsEmpty() && I.Id.StartsWith(TEXT("common.")))
	{
		return TEXT("Answer the caller's actual question in your own words. Use the conversation and your situation. "
			"Don't promise an action. If you missed the meaning, ask one specific question. Keep it short.");
	}
	FString Out = TEXT("YOUR SCRIPT FOR THIS ANSWER. Choose exactly ONE line below. Copy it verbatim and stop immediately "
		"(only substitute the caller's exact numbers or color where the "
		"line has {code} or {color}). Say nothing else:\n");
	// Offer only lines that agree with the game's decision for this turn.
	Out += Bullets(bAfraid && I.RefuseLines.Num() ? I.RefuseLines : I.Lines);
	return Out;
}

TArray<FString> SMFudScript::AllLines()
{
	TArray<FString> Out;
	auto Fill = [](FString L) { return L.Replace(TEXT("{color}"), TEXT("blue")).Replace(TEXT("{code}"), TEXT("4 7 1 9")); };
	for (const auto& KV : Book().Stages)
		for (const FFudIntent& I : KV.Value)
		{
			for (const FString& L : I.Lines) Out.AddUnique(Fill(L));
			for (const FString& L : I.RefuseLines) Out.AddUnique(Fill(L));
		}
	for (const auto& KV : Book().Events) for (const FString& L : KV.Value) Out.AddUnique(Fill(L));
	return Out;
}

FString SMFudScript::EventIdFor(const FString& Text)
{
	// Keyed on phrases of the outcome reports in ASMFactoryGameMode::DoAction / OnFudPickedUp.
	static const TPair<const TCHAR*, const TCHAR*> Keys[] = {
		{ TEXT("candy nap"), TEXT("woke_up") },
		{ TEXT("picked up the ringing phone. Answer it"), TEXT("picked_up") },
		{ TEXT("You came back to the phone."), TEXT("back_at_phone") },
		{ TEXT("turned GREEN"), TEXT("keypad_right") },
		{ TEXT("BZZZT"), TEXT("keypad_wrong") },
		{ TEXT("didn't know which numbers"), TEXT("keypad_no_code") },
		{ TEXT("locked tight"), TEXT("door_locked") },
		{ TEXT("squinted at the whiteboard"), TEXT("whiteboard") },
		{ TEXT("jelly beans"), TEXT("jelly_beans") },
		{ TEXT("Taffy Twists"), TEXT("candy_got") },
		{ TEXT("nothing came out"), TEXT("candy_empty") },
		{ TEXT("FWOOOSH"), TEXT("lever_red") },
		{ TEXT("stretching pink taffy"), TEXT("lever_yellow") },
		{ TEXT("RRRRATTLE"), TEXT("lever_blue") },
		{ TEXT("way too heavy"), TEXT("shutter_closed") },
		{ TEXT("KA-CHUNK"), TEXT("breaker_on") },
		{ TEXT("silver key"), TEXT("key_found") },
		{ TEXT("don't have a key"), TEXT("alarm_no_key") },
		{ TEXT("panel is all dark"), TEXT("alarm_no_power") },
		{ TEXT("ARMED"), TEXT("alarm_armed") },
		{ TEXT("green light came on and the panel beeped"), TEXT("alarm_armed") },
		{ TEXT("Water gurgled"), TEXT("valve_opened") },
		{ TEXT("real hero"), TEXT("all_done") },
		{ TEXT("every light went out"), TEXT("lights_out") },
		{ TEXT("hot steam hissed"), TEXT("steam_scare") },
		{ TEXT("cold air"), TEXT("shutter_found") },
		{ TEXT("marched you back"), TEXT("caught") },
		{ TEXT("jingling key ring"), TEXT("patrol_turnback") },
		{ TEXT("can't find the big doorway"), TEXT("dark_no_door") },
	};
	FString Best;
	int32 BestPos = INDEX_NONE;
	for (const auto& K : Keys)
	{
		const int32 P = Text.Find(K.Key, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		if (P != INDEX_NONE && P > BestPos && EventLines(K.Value).Num()) { Best = K.Value; BestPos = P; }
	}
	return Best;
}

FString SMFudScript::EventInstruction(const FString& WhatHappened, const TArray<FString>& Lines)
{
	FString Out = FString::Printf(TEXT("[EVENT] %s"), *WhatHappened);
	if (Lines.Num())
	{
		Out += TEXT("\nTell the caller about it with ONE of these lines, word for word or very nearly, and nothing else:\n");
		Out += Bullets(Lines);
	}
	return Out;
}

namespace
{
	TArray<FString> RequestWords(const FString& Text)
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
}

FString SMFudScript::ExtractCode(const FString& GhostText)
{
	static const TCHAR* Names[] = { TEXT("zero"), TEXT("one"), TEXT("two"), TEXT("three"), TEXT("four"), TEXT("five"),
		TEXT("six"), TEXT("seven"), TEXT("eight"), TEXT("nine") };
	auto Number = [](const FString& Word) -> FString
	{
		if (Word == TEXT("oh")) return TEXT("0");
		for (int32 d = 0; d < 10; ++d) if (Word == Names[d]) return FString::FromInt(d);
		for (TCHAR C : Word) if (C < '0' || C > '9') return FString();
		return Word;
	};
	const TArray<FString> Words = RequestWords(GhostText);
	FString Digits, Code;
	for (int32 i = 0; i < Words.Num(); ++i)
	{
		const FString& W = Words[i];
		FString Part = Number(W);
		// Limit STT homophones to the inside of one spoken number.
		if (Part.IsEmpty() && !Digits.IsEmpty() && i + 1 < Words.Num() && !Number(Words[i+1]).IsEmpty())
		{
			if (W == TEXT("for")) Part = TEXT("4");
			if (W == TEXT("to") || W == TEXT("too")) Part = TEXT("2");
			if (W == TEXT("sven")) Part = TEXT("7");   // Parakeet hears a quick "seven" as the name
		}
		if (!Part.IsEmpty()) Digits += Part;
		if (Part.IsEmpty() || i == Words.Num() - 1)
		{
			if (Digits.Len() == 4)
			{
				if (!Code.IsEmpty() && Code != Digits) return FString();
				Code = Digits;
			}
			Digits.Reset();
		}
	}
	return Code;
}

FString SMFudScript::ExtractColor(const FString& GhostText)
{
	FString Choice, Previous;
	bool bAvoid = false;
	for (const FString& W : RequestWords(GhostText))
	{
		// "steam vent", "taffy mixer": two words of one label name one lever.
		const bool bSameLabel = (W == TEXT("vent") && Previous == TEXT("steam")) || (W == TEXT("mixer") && Previous == TEXT("taffy"));
		Previous = W;
		if (bSameLabel) continue;
		if (W == TEXT("not") || W == TEXT("dont") || W == TEXT("never") || W == TEXT("avoid") || W == TEXT("except"))
			bAvoid = true;
		if (W == TEXT("but") || W == TEXT("instead")) bAvoid = false;
		// The plates under the levers read STEAM VENT, SHUTTER and TAFFY MIXER: a label names its lever as well as a color.
		FString C = W;
		if (W == TEXT("steam") || W == TEXT("vent")) C = TEXT("red");
		else if (W == TEXT("shutter") || W == TEXT("shutters")) C = TEXT("blue");
		else if (W == TEXT("taffy") || W == TEXT("mixer")) C = TEXT("yellow");
		if (C != TEXT("red") && C != TEXT("blue") && C != TEXT("yellow")) continue;
		if (!bAvoid)
		{
			if (!Choice.IsEmpty() && Choice != C) return FString();
			Choice = C;
		}
		bAvoid = false;
	}
	return Choice;
}
