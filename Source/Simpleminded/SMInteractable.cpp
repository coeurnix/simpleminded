// Copyright (c) 2026 Coeurnix. MIT License.

#include "SMInteractable.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/ArrowComponent.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SMTypes.h"

ASMInteractable::ASMInteractable()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCanEverAffectNavigation(true);

	MovingPart = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MovingPart"));
	MovingPart->SetupAttachment(Root);
	MovingPart->SetMobility(EComponentMobility::Movable);
	MovingPart->SetCanEverAffectNavigation(false);
	MovingPart->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

	StatusLightMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StatusLightMesh"));
	StatusLightMesh->SetupAttachment(Root);
	StatusLightMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StatusLightMesh->SetCanEverAffectNavigation(false);

	StatusLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("StatusLight"));
	StatusLight->SetupAttachment(Root);
	StatusLight->SetIntensity(0.f);
	StatusLight->SetAttenuationRadius(120.f);
	StatusLight->SetCastShadows(false);
	StatusLight->SetIntensityUnits(ELightUnits::Candelas);

	StandPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("StandPoint"));
	StandPoint->SetupAttachment(Root);
	StandPoint->SetRelativeLocation(FVector(60.f, 0.f, 0.f));
	StandPoint->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	StandPoint->ArrowColor = FColor::Yellow;
}

void ASMInteractable::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	MovingPart->SetRelativeTransform(bOn ? OnTransform : OffTransform);
}

void ASMInteractable::BeginPlay()
{
	Super::BeginPlay();
	MoveAlpha = MoveTarget = bOn ? 1.f : 0.f;
	MovingPart->SetRelativeTransform(bOn ? OnTransform : OffTransform);
	ApplyLight();
}

FTransform ASMInteractable::GetStandTransform() const
{
	return StandPoint->GetComponentTransform();
}

void ASMInteractable::SetOn(bool bNewOn, bool bAnimate, bool bPlaySound)
{
	if (bNewOn && bLocked)
	{
		PlayFail();
		return;
	}
	if (bOn == bNewOn) return;
	bOn = bNewOn;
	MoveTarget = bOn ? 1.f : 0.f;
	if (!bAnimate) MoveAlpha = MoveTarget;
	if (bPlaySound)
	{
		if (USoundBase* S = bOn ? OnSound : OffSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, S, GetActorLocation());
		}
	}
	ApplyLight();
}

void ASMInteractable::PlayFail()
{
	if (FailSound) UGameplayStatics::PlaySoundAtLocation(this, FailSound, GetActorLocation());
}

void ASMInteractable::SetLightColor(const FLinearColor& Color, float Intensity)
{
	StatusLight->SetLightColor(Color);
	StatusLight->SetIntensity(Intensity > 0.f ? 6.f * Intensity : 0.f);
	if (StatusLightMesh->GetStaticMesh())
	{
		UMaterialInstanceDynamic* MID = StatusLightMesh->CreateDynamicMaterialInstance(0);
		if (MID)
		{
			MID->SetVectorParameterValue(TEXT("EmissiveColor"), Color * (Intensity > 0.f ? 20.f * Intensity : 0.05f));
			MID->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
}

void ASMInteractable::ApplyLight()
{
	if (!StatusLightMesh->GetStaticMesh() && StatusLight->Intensity <= 0.f && !bBlinkWhenOff && !bOn)
	{
		// Props without a status light keep their light dark.
	}
	SetLightColor(bOn ? OnColor : OffColor, StatusLightMesh->GetStaticMesh() ? 1.f : 0.f);
}

static FTransform LerpRelative(const FTransform& A, const FTransform& B, float Alpha)
{
	// Rotations are interpolated per-axis in Euler space so multi-turn spins (valve wheels) work.
	const FRotator RA = A.Rotator();
	const FRotator RB = B.Rotator();
	const FRotator R(FMath::Lerp(RA.Pitch, RB.Pitch, Alpha), FMath::Lerp(RA.Yaw, RB.Yaw, Alpha), FMath::Lerp(RA.Roll, RB.Roll, Alpha));
	return FTransform(R, FMath::Lerp(A.GetLocation(), B.GetLocation(), Alpha), FMath::Lerp(A.GetScale3D(), B.GetScale3D(), Alpha));
}

void ASMInteractable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!FMath::IsNearlyEqual(MoveAlpha, MoveTarget))
	{
		const float Step = DeltaSeconds / FMath::Max(MoveDuration, 0.01f);
		MoveAlpha = MoveTarget > MoveAlpha ? FMath::Min(MoveAlpha + Step, MoveTarget) : FMath::Max(MoveAlpha - Step, MoveTarget);
		const float A = bEaseMotion ? FMath::InterpEaseInOut(0.f, 1.f, MoveAlpha, 2.f) : MoveAlpha;
		FTransform T = LerpRelative(OffTransform, OnTransform, A);
		if (SpinDegrees != 0.f)
		{
			T.SetRotation(T.GetRotation() * FQuat(SpinAxis.GetSafeNormal(), FMath::DegreesToRadians(SpinDegrees * A)));
		}
		MovingPart->SetRelativeTransform(T);
	}
	if (bBlinkWhenOff && !bOn)
	{
		BlinkTime += DeltaSeconds;
		const bool bLit = FMath::Fmod(BlinkTime, 1.0f) < 0.5f;
		SetLightColor(OffColor, bLit ? 1.f : 0.f);
	}
}

// ── Phone ─────────────────────────────────────────────────────────────────────

ASMPhone::ASMPhone()
{
	bBlinkWhenOff = false;
	OffColor = FLinearColor(1.f, 0.05f, 0.02f);
	OnColor = FLinearColor(1.f, 0.05f, 0.02f);
}

void ASMPhone::StartRinging()
{
	if (bRinging) return;
	bRinging = true;
	RingCount = 0;
	RingClock = 0.f;
}

void ASMPhone::StopRinging()
{
	bRinging = false;
	SetLightColor(OffColor, 0.f);
}

void ASMPhone::DetachReceiverTo(USceneComponent* Hand, FName Socket)
{
	StopRinging();
	if (Hand)
	{
		MovingPart->AttachToComponent(Hand, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
	}
}

void ASMPhone::ReturnReceiver()
{
	MovingPart->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);
	MovingPart->SetRelativeTransform(OffTransform);
}

void ASMPhone::Tick(float DeltaSeconds)
{
	AActor::Tick(DeltaSeconds);
	if (!bRinging) return;
	// North-American cadence: 2 s ring, 4 s silence.
	const float Prev = RingClock;
	RingClock += DeltaSeconds;
	const float Cycle = 6.f;
	if (FMath::Fmod(Prev, Cycle) > FMath::Fmod(RingClock, Cycle) || Prev == 0.f)
	{
		++RingCount;
		if (RingSound) UGameplayStatics::PlaySoundAtLocation(this, RingSound, GetActorLocation(), 0.6f);
	}
	const float Phase = FMath::Fmod(RingClock, Cycle);
	const bool bLit = Phase < 2.f && FMath::Fmod(Phase, 0.2f) < 0.1f;
	SetLightColor(OffColor, bLit ? 1.f : 0.f);
}

// ── Camera ────────────────────────────────────────────────────────────────────

ASMSecurityCamera::ASMSecurityCamera()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* R = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(R);
	Housing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Housing"));
	Housing->SetupAttachment(R);
	Housing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Housing->SetCanEverAffectNavigation(false);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(R);
	Camera->SetFieldOfView(DefaultFOV);
	Camera->SetConstraintAspectRatio(false);
}

void ASMSecurityCamera::BeginPlay()
{
	Super::BeginPlay();
	BaseRotation = Camera->GetRelativeRotation();
	ResetView();
}

void ASMSecurityCamera::ApplyPanTilt(float Pan, float Tilt, float FOV)
{
	Camera->SetRelativeRotation(BaseRotation + FRotator(FMath::Clamp(Tilt, -TiltLimit, TiltLimit), FMath::Clamp(Pan, -PanLimit, PanLimit), 0.f));
	Camera->SetFieldOfView(FMath::Clamp(FOV, MinFOV, DefaultFOV));
}

void ASMSecurityCamera::ResetView()
{
	Camera->SetRelativeRotation(BaseRotation);
	Camera->SetFieldOfView(DefaultFOV);
}

ASMWaypoint::ASMWaypoint()
{
	PrimaryActorTick.bCanEverTick = false;
	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	SetRootComponent(Arrow);
	Arrow->ArrowColor = FColor::Cyan;
	Arrow->bIsScreenSizeScaled = true;
}
