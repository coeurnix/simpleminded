// Copyright (c) 2026 Coeurnix. MIT License.
#include "SMBoothMonitor.h"
#include "SMInteractable.h"
#include "FudCharacter.h"
#include "SMTypes.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

ASMBoothMonitor::ASMBoothMonitor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Multiplexer"));
	SetRootComponent(Capture);
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->CaptureSource = SCS_FinalColorLDR;
	Capture->ShowFlags.SetMotionBlur(false);
	Capture->ShowFlags.SetTemporalAA(false);
}

void ASMBoothMonitor::BeginPlay()
{
	Super::BeginPlay();
	// The streamed map has no game mode of its own. It runs the factory's
	// animated props without starting the clock or creating another agent.
	bool bLoaded = false;
	ULevelStreamingDynamic* Factory = ULevelStreamingDynamic::LoadLevelInstance(this, TEXT("/Game/Maps/L_Factory"),
		FVector(0, 12000, 0), FRotator::ZeroRotator, bLoaded);
	if (bLoaded && Factory) Factory->OnLevelShown.AddDynamic(this, &ASMBoothMonitor::ConnectFeeds);
}

void ASMBoothMonitor::ConnectFeeds()
{
	UStaticMeshComponent* Mesh = nullptr;
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		if (It->ActorHasTag(TEXT("SM_Booth"))) Mesh = It->GetStaticMeshComponent();
	UMaterialInterface* Screen = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_CRT.M_CRT"));
	if (!Mesh || !Screen) return;

	for (TActorIterator<ASMWaypoint> It(GetWorld()); It; ++It)
	{
		if (It->WaypointId != TEXT("s1_start")) continue;
		for (TActorIterator<AFudCharacter> Fud(GetWorld()); Fud; ++Fud)
		{
			Fud->PlaceAt(It->GetActorTransform());
			Fud->FallAsleep();
		}
	}
	static const FName Feeds[] = { TEXT("s4_cam1"), TEXT("s3_cam1"), TEXT("s2_cam1"), TEXT("s1_cam1"),
		TEXT("s1_cam2"), TEXT("s2_cam2"), TEXT("s3_cam2") };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Feeds); ++Index)
	{
		const FString Name = FString::Printf(TEXT("Screen_%d"), Index);
		int32 Slot = Mesh->GetMaterialIndex(*Name);
		if (Slot == INDEX_NONE)
		{
			for (int32 N = 0; N < Mesh->GetNumMaterials(); ++N)
				if (GetNameSafe(Mesh->GetMaterial(N)).StartsWith(Name)) { Slot = N; break; }
		}
		if (Slot == INDEX_NONE) continue;
		for (TActorIterator<ASMSecurityCamera> Cam(GetWorld()); Cam; ++Cam)
		{
			if (Cam->CameraId != Feeds[Index]) continue;
			auto* Display = NewObject<UTextureRenderTarget2D>(this);
			Display->InitCustomFormat(384, 288, PF_B8G8R8A8, false);
			Display->UpdateResourceImmediate(true);
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Screen, this);
			MID->SetTextureParameterValue(TEXT("Signal"), Display);
			Mesh->SetMaterial(Slot, MID);
			Cameras.Add(*Cam);
			Displays.Add(Display);
			break;
		}
	}
	UE_LOG(LogSimpleminded, Log, TEXT("[Booth] connected %d camera feeds"), Cameras.Num());
	SetActorTickEnabled(!Cameras.IsEmpty());
}

void ASMBoothMonitor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SignalTime += DeltaSeconds;
	// One low-resolution capture per update, two scans per screen per second.
	if (SignalTime < 1.f / 14.f || Cameras.IsEmpty()) return;
	SignalTime = 0.f;
	const int32 N = NextFeed++ % Cameras.Num();
	if (!IsValid(Cameras[N])) return;
	UCameraComponent* Lens = Cameras[N]->Camera;
	Capture->SetWorldTransform(Lens->GetComponentTransform());
	Capture->FOVAngle = Lens->FieldOfView;
	if (Cameras[N]->CameraId == TEXT("s1_cam1"))
	{
		const FVector Couch(300.f, 12000.f - 238.f, 70.f);
		Capture->SetWorldRotation((Couch - Lens->GetComponentLocation()).Rotation());
		Capture->FOVAngle = 33.f;
	}
	Capture->PostProcessSettings = Lens->PostProcessSettings;
	Capture->PostProcessSettings.WeightedBlendables.Array.Reset();
	Capture->TextureTarget = Displays[N];
	Capture->CaptureScene();
}
