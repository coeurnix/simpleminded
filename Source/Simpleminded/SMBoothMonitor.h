// Copyright (c) 2026 Coeurnix. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SMBoothMonitor.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class ASMSecurityCamera;

/** One multiplexed video signal for the seven CRTs on the Overseer's console. */
UCLASS()
class SIMPLEMINDED_API ASMBoothMonitor : public AActor
{
	GENERATED_BODY()
public:
	ASMBoothMonitor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION() void ConnectFeeds();
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Capture;
	UPROPERTY() TArray<TObjectPtr<UTextureRenderTarget2D>> Displays;
	UPROPERTY() TArray<TObjectPtr<ASMSecurityCamera>> Cameras;
	float SignalTime = 0.f;
	int32 NextFeed = 0;
};
