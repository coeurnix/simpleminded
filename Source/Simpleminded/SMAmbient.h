// Copyright (c) 2026 Coeurnix. MIT License.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SMAmbient.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class ULightComponent;

/**
 * Dust motes drifting slowly in a box (typically a lamp's light pool). Tiny emissive-free specks rendered as instances,
 * moved on the CPU: a few hundred instances is negligible and needs no Niagara asset.
 */
UCLASS()
class SIMPLEMINDED_API ASMDustMotes : public AActor
{
	GENERATED_BODY()
public:
	ASMDustMotes();

	/** Half size of the volume (cm), centered on the actor. */
	UPROPERTY(EditAnywhere, Category = "Dust") FVector Extent = FVector(250.f, 250.f, 150.f);
	UPROPERTY(EditAnywhere, Category = "Dust") int32 Count = 140;
	UPROPERTY(EditAnywhere, Category = "Dust") float MoteSize = 0.35f; // cm
	UPROPERTY(EditAnywhere, Category = "Dust") float DriftSpeed = 6.f; // cm/s

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Motes;
	TArray<FVector> Pos, Phase;
	float Time = 0.f;
};

/** A few flies orbiting a point (a lamp), with jittery figure-eight paths and the odd dart. */
UCLASS()
class SIMPLEMINDED_API ASMFlies : public AActor
{
	GENERATED_BODY()
public:
	ASMFlies();

	UPROPERTY(EditAnywhere, Category = "Flies") int32 Count = 3;
	UPROPERTY(EditAnywhere, Category = "Flies") float Radius = 45.f;
	UPROPERTY(EditAnywhere, Category = "Flies") TObjectPtr<UStaticMesh> FlyMesh;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> FlyComps;
	TArray<FVector> Seeds;
	float Time = 0.f;
};

/** Spins a component forever (fan blades). Optional slow oscillation of the whole actor (desk fans). */
UCLASS()
class SIMPLEMINDED_API ASMSpinner : public AActor
{
	GENERATED_BODY()
public:
	ASMSpinner();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Rotor;
	UPROPERTY(EditAnywhere, Category = "Spin") FVector SpinAxis = FVector(0, 0, 1); // rotor local axis
	UPROPERTY(EditAnywhere, Category = "Spin") float DegreesPerSecond = 540.f;
	UPROPERTY(EditAnywhere, Category = "Spin") float OscillateDegrees = 0.f;     // desk fan sweep (yaw), 0 = off
	UPROPERTY(EditAnywhere, Category = "Spin") float OscillatePeriod = 9.f;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	float Angle = 0.f, Time = 0.f, BaseYaw = 0.f;
	FQuat RotorBase;
};

/** A mouse that now and then scurries along a path of floor points, pausing to sniff, then hides again. */
UCLASS()
class SIMPLEMINDED_API ASMMouse : public AActor
{
	GENERATED_BODY()
public:
	ASMMouse();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	/** World-space floor points (cm). The mouse runs from the first to the last (or back). */
	UPROPERTY(EditAnywhere, Category = "Mouse") TArray<FVector> Path;
	UPROPERTY(EditAnywhere, Category = "Mouse") float Speed = 120.f;
	UPROPERTY(EditAnywhere, Category = "Mouse") FVector2D IdleSeconds = FVector2D(25.f, 70.f);
	/** Yaw offset so the mesh's nose points along the direction of travel. */
	UPROPERTY(EditAnywhere, Category = "Mouse") float MeshYawOffset = 90.f;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	void StartRun();
	TArray<FVector> Route;
	int32 Seg = 0;
	float SegT = 0.f, Wait = 0.f, Pause = 0.f, Time = 0.f;
	bool bRunning = false;
};

/** Makes a light flicker like a dying fluorescent tube: steady most of the time, with stuttering bursts. */
UCLASS()
class SIMPLEMINDED_API ASMFlicker : public AActor
{
	GENERATED_BODY()
public:
	ASMFlicker();

	UPROPERTY(EditAnywhere, Category = "Flicker") bool bFlickerEnabled = false;
	UPROPERTY(EditAnywhere, Category = "Flicker") TObjectPtr<AActor> TargetLight;
	UPROPERTY(EditAnywhere, Category = "Flicker") FVector2D QuietSeconds = FVector2D(4.f, 14.f);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY() TObjectPtr<ULightComponent> Light;
	float BaseIntensity = 0.f, Quiet = 0.f, Burst = 0.f, Clock = 0.f;
};

/**
 * Live clock hands showing the game's night time (matches the CCTV timestamp). Placed in front of a wall clock whose painted hands are covered by a
 * face-coloured disc. Local +X is the clock's outward normal; hands point to 12 along local +Z.
 */
UCLASS()
class SIMPLEMINDED_API ASMWallClock : public AActor
{
	GENERATED_BODY()
public:
	ASMWallClock();

	UPROPERTY(EditAnywhere, Category = "Clock") float CoverRadius = 16.8f;      // cm, hides the baked hands
	UPROPERTY(EditAnywhere, Category = "Clock") FLinearColor FaceColor = FLinearColor(0.84f, 0.72f, 0.49f);
	UPROPERTY(EditAnywhere, Category = "Clock") FLinearColor HandColor = FLinearColor(0.025f, 0.029f, 0.033f);
	UPROPERTY(EditAnywhere, Category = "Clock") FLinearColor SecondColor = FLinearColor(0.62f, 0.03f, 0.08f);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	USceneComponent* MakeHand(const TCHAR* Name, float Length, float Width, float Depth, const FLinearColor& Color);
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<USceneComponent> Hour;
	UPROPERTY() TObjectPtr<USceneComponent> Minute;
	UPROPERTY() TObjectPtr<USceneComponent> Second;
};
