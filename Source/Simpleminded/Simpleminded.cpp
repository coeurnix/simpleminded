// Copyright Epic Games, Inc. All Rights Reserved.

#include "Simpleminded.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE( FDefaultGameModuleImpl, Simpleminded, "Simpleminded" );

#if WITH_EDITOR
#include "Engine/Texture2D.h"
#include "EditorFramework/AssetImportData.h"
#include "HAL/IConsoleManager.h"

// Called by Tools/ue/portable_textures.py on loose UI and character textures.
// Interchange caches machine-specific absolute node names alongside SourceData.
static FAutoConsoleCommand PortableTexture(TEXT("SM.PortableTexture"),
	TEXT("Retain only the relative source metadata of a loose project texture."),
	FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
	{
		if (Args.Num() != 1) return;
		if (!Args[0].StartsWith(TEXT("/Game/UI/")) && !Args[0].StartsWith(TEXT("/Game/Characters/Fud/Textures/"))) return;
		UTexture2D* Image = LoadObject<UTexture2D>(nullptr, *Args[0]);
		if (!Image || !Image->AssetImportData) return;
		const FString Source = Image->AssetImportData->GetFirstFilename();
		if (!FPaths::FileExists(Source)) return;
		UAssetImportData* Fresh = NewObject<UAssetImportData>(Image);
		Fresh->Update(Source);
		Image->AssetImportData = Fresh;
		Image->MarkPackageDirty();
		UE_LOG(LogTemp, Display, TEXT("Migrated %s"), *Args[0]);
	}));
#endif
