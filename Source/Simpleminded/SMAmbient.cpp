// Copyright (c) 2026 Coeurnix. MIT License.

#include "SMAmbient.h"
#include "SMFactoryGameMode.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Engine/Light.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

// ── Dust motes ────────────────────────────────────────────────────────────────

ASMDustMotes::ASMDustMotes()
{
	PrimaryActorTick.bCanEverTick = true;
	Motes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Motes"));
	RootComponent = Motes;
	Motes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Motes->SetCastShadow(false);
	Motes->SetMobility(EComponentMobility::Movable);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded()) Motes->SetStaticMesh(Sphere.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Engine/EngineMaterials/DefaultLightFunctionMaterial.DefaultLightFunctionMaterial"));
}

void ASMDustMotes::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_DustMote.M_DustMote"))) Motes->SetMaterial(0, M);
	FRandomStream R(GetUniqueID());
	Pos.SetNum(Count);
	Phase.SetNum(Count);
	TArray<FTransform> Ts;
	const float S = MoteSize / 100.f; // the engine sphere is 100 cm
	for (int32 i = 0; i < Count; ++i)
	{
		Pos[i] = FVector(R.FRandRange(-Extent.X, Extent.X), R.FRandRange(-Extent.Y, Extent.Y), R.FRandRange(-Extent.Z, Extent.Z));
		Phase[i] = FVector(R.FRand(), R.FRand(), R.FRand()) * 6.283f;
		Ts.Add(FTransform(FRotator::ZeroRotator, Pos[i], FVector(S * R.FRandRange(0.6f, 1.4f))));
	}
	Motes->AddInstances(Ts, false);
}

void ASMDustMotes::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	const int32 N = Motes->GetInstanceCount();
	for (int32 i = 0; i < N; ++i)
	{
		const FVector& P = Phase[i];
		// Slow brownian-looking drift: layered sines, a gentle downward settle, wrapping inside the box.
		FVector V(FMath::Sin(Time * 0.31f + P.X) + 0.5f * FMath::Sin(Time * 0.83f + P.Y),
			FMath::Cos(Time * 0.27f + P.Y) + 0.5f * FMath::Sin(Time * 0.71f + P.Z),
			0.6f * FMath::Sin(Time * 0.23f + P.Z) - 0.25f);
		Pos[i] += V * DriftSpeed * DeltaSeconds;
		for (int32 a = 0; a < 3; ++a)
		{
			if (Pos[i][a] > Extent[a]) Pos[i][a] -= 2.f * Extent[a];
			if (Pos[i][a] < -Extent[a]) Pos[i][a] += 2.f * Extent[a];
		}
		FTransform T;
		Motes->GetInstanceTransform(i, T, false);
		T.SetLocation(Pos[i]);
		Motes->UpdateInstanceTransform(i, T, false, false, true);
	}
	Motes->MarkRenderStateDirty();
}

// ── Flies ─────────────────────────────────────────────────────────────────────

ASMFlies::ASMFlies()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

void ASMFlies::BeginPlay()
{
	Super::BeginPlay();
	if (!FlyMesh) FlyMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Env/Stage8_SignsAndLife/SM_Fly/SM_Fly.SM_Fly"));
	FRandomStream R(GetUniqueID() * 7);
	for (int32 i = 0; i < Count; ++i)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(Root);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetMobility(EComponentMobility::Movable);
		if (FlyMesh) C->SetStaticMesh(FlyMesh);
		else
		{
			C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
			C->SetRelativeScale3D(FVector(0.008f));
		}
		C->RegisterComponent();
		FlyComps.Add(C);
		Seeds.Add(FVector(R.FRandRange(0.8f, 1.6f), R.FRandRange(0.f, 6.28f), R.FRandRange(0.6f, 1.2f)));
	}
}

void ASMFlies::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	for (int32 i = 0; i < FlyComps.Num(); ++i)
	{
		const FVector& S = Seeds[i];
		const float t = Time * S.X + S.Y;
		// Figure-eight-ish loops plus a fast jitter; every so often a dart outwards.
		const float Dart = FMath::Pow(FMath::Max(0.f, FMath::Sin(Time * 0.37f * S.Z + S.Y)), 12.f) * 1.8f;
		const float Rad = Radius * S.Z * (1.f + Dart);
		FVector P(FMath::Sin(t * 1.9f) * Rad, FMath::Sin(t * 3.8f) * Rad * 0.55f, FMath::Sin(t * 1.3f) * Rad * 0.35f);
		P += FVector(FMath::Sin(Time * 37.f + i), FMath::Cos(Time * 41.f + i * 2), FMath::Sin(Time * 29.f + i * 3)) * 1.2f;
		const FVector Ahead(FMath::Cos(t * 1.9f) * 1.9f, FMath::Cos(t * 3.8f) * 3.8f * 0.55f, 0.f);
		FlyComps[i]->SetRelativeLocationAndRotation(P, Ahead.IsNearlyZero() ? FRotator::ZeroRotator : Ahead.Rotation());
	}
}

// ── Spinner (fans) ────────────────────────────────────────────────────────────

ASMSpinner::ASMSpinner()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Rotor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rotor"));
	Rotor->SetupAttachment(Body);
	Rotor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rotor->SetMobility(EComponentMobility::Movable);
	Body->SetMobility(EComponentMobility::Movable);
}

void ASMSpinner::BeginPlay()
{
	Super::BeginPlay();
	RotorBase = Rotor->GetRelativeRotation().Quaternion();
	BaseYaw = GetActorRotation().Yaw;
	Angle = FMath::FRandRange(0.f, 360.f);
}

void ASMSpinner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	Angle = FMath::Fmod(Angle + DegreesPerSecond * DeltaSeconds, 360.f);
	Rotor->SetRelativeRotation(RotorBase * FQuat(SpinAxis.GetSafeNormal(), FMath::DegreesToRadians(Angle)));
	if (OscillateDegrees > 0.f)
	{
		FRotator R = GetActorRotation();
		R.Yaw = BaseYaw + OscillateDegrees * FMath::Sin(Time * 2.f * PI / FMath::Max(OscillatePeriod, 1.f));
		SetActorRotation(R);
	}
}

// ── Mouse ─────────────────────────────────────────────────────────────────────

ASMMouse::ASMMouse()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCastShadow(true);
}

void ASMMouse::BeginPlay()
{
	Super::BeginPlay();
	SetActorHiddenInGame(true);
	Wait = FMath::FRandRange(6.f, IdleSeconds.X); // first appearance fairly soon
}

void ASMMouse::StartRun()
{
	if (Path.Num() < 2) return;
	Route = Path;
	if (FMath::RandBool()) Algo::Reverse(Route);
	Seg = 0;
	SegT = 0.f;
	Pause = 0.f;
	bRunning = true;
	SetActorLocation(Route[0]);
	SetActorHiddenInGame(false);
}

void ASMMouse::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	if (!bRunning)
	{
		Wait -= DeltaSeconds;
		if (Wait <= 0.f) StartRun();
		return;
	}
	if (Pause > 0.f)
	{
		// Sniffing: tiny twitchy yaw wiggle.
		Pause -= DeltaSeconds;
		FRotator R = GetActorRotation();
		R.Yaw += FMath::Sin(Time * 40.f) * 1.5f;
		SetActorRotation(R);
		return;
	}
	const FVector A = Route[Seg], B = Route[Seg + 1];
	const float Len = FMath::Max(FVector::Dist(A, B), 1.f);
	// Scurry in bursts: speed pulses rather than gliding.
	const float Burst = 0.65f + 0.35f * FMath::Abs(FMath::Sin(Time * 9.f));
	SegT += Speed * Burst * DeltaSeconds / Len;
	const FVector P = FMath::Lerp(A, B, FMath::Min(SegT, 1.f));
	const FVector Dir = (B - A).GetSafeNormal2D();
	const float Hop = FMath::Abs(FMath::Sin(Time * 26.f)) * 0.6f;
	SetActorLocationAndRotation(P + FVector(0, 0, Hop), FRotator(0.f, Dir.Rotation().Yaw + MeshYawOffset, 0.f));
	if (SegT >= 1.f)
	{
		SegT = 0.f;
		if (++Seg >= Route.Num() - 1)
		{
			bRunning = false;
			SetActorHiddenInGame(true);
			Wait = FMath::FRandRange(IdleSeconds.X, IdleSeconds.Y);
			return;
		}
		if (FMath::FRand() < 0.4f) Pause = FMath::FRandRange(0.4f, 1.6f);
	}
}

// ── Flicker ───────────────────────────────────────────────────────────────────

ASMFlicker::ASMFlicker()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ASMFlicker::BeginPlay()
{
	Super::BeginPlay();
	// Flicker is off unless asked for: playtesters read flashing lights as a rendering error.
	if (!bFlickerEnabled) { SetActorTickEnabled(false); return; }
	if (TargetLight) Light = TargetLight->FindComponentByClass<ULightComponent>();
	if (Light) BaseIntensity = Light->Intensity;
	Quiet = FMath::FRandRange(QuietSeconds.X, QuietSeconds.Y);
}

void ASMFlicker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Light) return;
	if (Burst > 0.f)
	{
		Burst -= DeltaSeconds;
		Clock += DeltaSeconds;
		if (Clock > 0.045f)
		{
			Clock = 0.f;
			Light->SetIntensity(BaseIntensity * (FMath::FRand() < 0.45f ? FMath::FRandRange(0.f, 0.15f) : FMath::FRandRange(0.7f, 1.05f)));
		}
		if (Burst <= 0.f)
		{
			Light->SetIntensity(BaseIntensity);
			Quiet = FMath::FRandRange(QuietSeconds.X, QuietSeconds.Y);
		}
		return;
	}
	Quiet -= DeltaSeconds;
	if (Quiet <= 0.f) Burst = FMath::FRandRange(0.3f, 1.4f);
}

// ── Wall clock ────────────────────────────────────────────────────────────────

ASMWallClock::ASMWallClock()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

USceneComponent* ASMWallClock::MakeHand(const TCHAR* Name, float Length, float Width, float Depth, const FLinearColor& Color)
{
	USceneComponent* Pivot = NewObject<USceneComponent>(this, Name);
	Pivot->SetupAttachment(Root);
	Pivot->SetRelativeLocation(FVector(Depth, 0, 0));
	Pivot->RegisterComponent();
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
	M->SetupAttachment(Pivot);
	M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetCastShadow(false);
	// The engine cube is 100 cm, centred: shift it so the hand starts slightly behind the pivot and reaches Length.
	M->SetRelativeScale3D(FVector(0.002f, Width / 100.f, (Length + 2.f) / 100.f));
	M->SetRelativeLocation(FVector(0, 0, Length * 0.5f - 1.f));
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, this);
		D->SetVectorParameterValue(TEXT("Color"), Color);
		M->SetMaterial(0, D);
	}
	M->RegisterComponent();
	return Pivot;
}

void ASMWallClock::BeginPlay()
{
	Super::BeginPlay();
	// Face-coloured disc over the painted hands.
	UStaticMeshComponent* Cover = NewObject<UStaticMeshComponent>(this, TEXT("Cover"));
	Cover->SetupAttachment(Root);
	Cover->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	Cover->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cover->SetCastShadow(false);
	Cover->SetRelativeRotation(FRotator(90.f, 0.f, 0.f)); // cylinder axis Z -> X
	Cover->SetRelativeScale3D(FVector(CoverRadius / 50.f, CoverRadius / 50.f, 0.003f));
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, this);
		D->SetVectorParameterValue(TEXT("Color"), FaceColor);
		Cover->SetMaterial(0, D);
	}
	Cover->RegisterComponent();
	Hour = MakeHand(TEXT("Hour"), 9.f, 1.4f, 0.4f, HandColor);
	Minute = MakeHand(TEXT("Minute"), 14.f, 0.9f, 0.6f, HandColor);
	Second = MakeHand(TEXT("Second"), 15.f, 0.3f, 0.8f, SecondColor);
	Tick(0.f);
}

void ASMWallClock::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Hour) return;
	// Same in-world night time as the CCTV timestamp (SSMHud::TimeStamp): 11:42 PM + elapsed run time.
	float Elapsed = 0.f;
	if (const ASMFactoryGameMode* G = GetWorld()->GetAuthGameMode<ASMFactoryGameMode>())
	{
		Elapsed = ASMFactoryGameMode::TotalTime - G->GetTimeRemaining();
	}
	const float Secs = FMath::Fmod(23.f * 3600.f + 42.f * 60.f + Elapsed, 12.f * 3600.f);
	const float S = FMath::Fmod(Secs, 60.f);
	const float M = FMath::Fmod(Secs / 60.f, 60.f);
	const float H = Secs / 3600.f;
	// Clockwise as seen from the front (+X looking back at the wall) is a positive rotation about +X.
	auto Set = [](USceneComponent* C, float Turns) { C->SetRelativeRotation(FQuat(FVector::XAxisVector, Turns * 2.f * PI)); };
	Set(Hour, H / 12.f);
	Set(Minute, M / 60.f);
	Set(Second, FMath::FloorToFloat(S) / 60.f); // ticks once a second
}
