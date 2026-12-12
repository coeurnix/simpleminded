// Copyright (c) 2026 Coeurnix. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SMInteractable.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UArrowComponent;
class USoundBase;

/**
 * A factory prop Fud can walk up to and operate. Has a static body, an optional moving part that
 * animates between an "off" and "on" relative transform, an optional status light, and a stand
 * point where Fud stands (facing the arrow) to use it. Puzzle logic lives in ASMGameMode.
 */
UCLASS()
class SIMPLEMINDED_API ASMInteractable : public AActor
{
	GENERATED_BODY()

public:
	ASMInteractable();

	/** Identifier used by game logic and tools, e.g. "door_packing", "lever_blue". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Simpleminded")
	FName InteractId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> MovingPart;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> StatusLightMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UPointLightComponent> StatusLight;
	/** Where Fud stands to use this; X axis = the direction Fud faces. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UArrowComponent> StandPoint;

	UPROPERTY(EditAnywhere, Category = "Simpleminded|Motion") FTransform OffTransform;
	UPROPERTY(EditAnywhere, Category = "Simpleminded|Motion") FTransform OnTransform;
	UPROPERTY(EditAnywhere, Category = "Simpleminded|Motion") float MoveDuration = 0.6f;
	UPROPERTY(EditAnywhere, Category = "Simpleminded|Motion") bool bEaseMotion = true;
	/** Extra spin (degrees, about the part's local axis SpinAxis) applied as the part switches on. */
	UPROPERTY(EditAnywhere, Category = "Simpleminded|Motion") float SpinDegrees = 0.f;
	UPROPERTY(EditAnywhere, Category = "Simpleminded|Motion") FVector SpinAxis = FVector(1, 0, 0);

	UPROPERTY(EditAnywhere, Category = "Simpleminded|Light") FLinearColor OffColor = FLinearColor(1.f, 0.05f, 0.02f);
	UPROPERTY(EditAnywhere, Category = "Simpleminded|Light") FLinearColor OnColor = FLinearColor(0.1f, 1.f, 0.2f);
	UPROPERTY(EditAnywhere, Category = "Simpleminded|Light") bool bBlinkWhenOff = false;

	UPROPERTY(EditAnywhere, Category = "Simpleminded|Audio") TObjectPtr<USoundBase> OnSound;
	UPROPERTY(EditAnywhere, Category = "Simpleminded|Audio") TObjectPtr<USoundBase> OffSound;
	UPROPERTY(EditAnywhere, Category = "Simpleminded|Audio") TObjectPtr<USoundBase> FailSound;

	/** Locked props refuse to switch on (e.g. the keypad door before the code). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simpleminded") bool bLocked = false;

	UFUNCTION(BlueprintCallable) void SetOn(bool bNewOn, bool bAnimate = true, bool bPlaySound = true);
	UFUNCTION(BlueprintPure) bool IsOn() const { return bOn; }
	UFUNCTION(BlueprintCallable) void PlayFail();
	UFUNCTION(BlueprintCallable) void SetLightColor(const FLinearColor& Color, float Intensity = 1.f);

	FTransform GetStandTransform() const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;
	void ApplyLight();

	bool bOn = false;
	float MoveAlpha = 0.f;     // 0 = off, 1 = on
	float MoveTarget = 0.f;
	float BlinkTime = 0.f;
};

/** The land-line phone in each stage. */
UCLASS()
class SIMPLEMINDED_API ASMPhone : public ASMInteractable
{
	GENERATED_BODY()

public:
	ASMPhone();

	UFUNCTION(BlueprintCallable) void StartRinging();
	UFUNCTION(BlueprintCallable) void StopRinging();
	UFUNCTION(BlueprintPure) bool IsRinging() const { return bRinging; }
	UFUNCTION(BlueprintPure) int32 GetRingCount() const { return RingCount; }

	/** The receiver is MovingPart; these hand it to / take it back from a character. */
	void DetachReceiverTo(USceneComponent* Hand, FName Socket);
	void ReturnReceiver();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Simpleminded|Audio") TObjectPtr<USoundBase> RingSound;

private:
	bool bRinging = false;
	int32 RingCount = 0;
	float RingClock = 0.f;
};

/** A security camera the player can look through. */
UCLASS()
class SIMPLEMINDED_API ASMSecurityCamera : public AActor
{
	GENERATED_BODY()

public:
	ASMSecurityCamera();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Simpleminded") FName CameraId;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Simpleminded") FString Label;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Simpleminded") float DefaultFOV = 88.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Simpleminded") float MinFOV = 18.f;
	/** How far the operator can pan/tilt from the authored orientation (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Simpleminded") float PanLimit = 25.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Simpleminded") float TiltLimit = 15.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<class UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Housing;

	void ApplyPanTilt(float Pan, float Tilt, float FOV);
	void ResetView();

protected:
	virtual void BeginPlay() override;
	FRotator BaseRotation;
};

/** A named spot in a stage (places Fud can walk to, stage entry points...). */
UCLASS()
class SIMPLEMINDED_API ASMWaypoint : public AActor
{
	GENERATED_BODY()
public:
	ASMWaypoint();
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Simpleminded") FName WaypointId;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UArrowComponent> Arrow;
};
