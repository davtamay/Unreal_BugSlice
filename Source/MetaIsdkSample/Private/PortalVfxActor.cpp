#include "PortalVfxActor.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

APortalVfxActor::APortalVfxActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	PortalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalMesh"));
	PortalMesh->SetupAttachment(Root);
	PortalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PortalMesh->SetGenerateOverlapEvents(false);
	PortalMesh->SetCastShadow(false);
	PortalMesh->bReceivesDecals = false;
	PortalMesh->SetTranslucentSortPriority(10);

	RimNiagara = CreateDefaultSubobject<UNiagaraComponent>(TEXT("RimNiagara"));
	RimNiagara->SetupAttachment(Root);
	RimNiagara->SetAutoActivate(false);
	RimNiagara->SetCastShadow(false);
}

void APortalVfxActor::BeginPlay()
{
	Super::BeginPlay();

	TotalLifetime = OpenDuration + HoldOpenDuration + CloseDuration;

	if (PortalMaterial)
	{
		PortalMesh->SetMaterial(0, PortalMaterial);
	}

	EnsureMID();

	if (RimSystem)
	{
		RimNiagara->SetAsset(RimSystem);
	}

	// Start collapsed/off
	ResetVisualState();

	if (bAutoActivate)
	{
		ActivatePortal();
	}
}

void APortalVfxActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bActive || !PortalMID)
	{
		return;
	}

	Age += DeltaSeconds;

	const float TOpenEnd = OpenDuration;
	const float THoldEnd = OpenDuration + HoldOpenDuration;
	const float TCloseEnd = TotalLifetime;

	float Intensity = 0.0f;
	float Collapse = 1.0f; // collapsed by default

	// Forced snap close uses only close curve from OPEN->COLLAPSED (0->1)
	if (bForcedSnap)
	{
		const float T = FMath::Clamp(Age / CloseDuration, 0.0f, 1.0f);
		Collapse = EaseInCubic(T);

		Intensity = FMath::Lerp(IntensityHold, IntensitySnapPeak, EaseOutCubic(FMath::Min(T * 2.5f, 1.0f)));
		Intensity = FMath::Lerp(Intensity, IntensityEnd, EaseInCubic(T));
	}
	else
	{
		if (Age <= TOpenEnd)
		{
			// OPEN: COLLAPSED -> OPEN (1 -> 0)
			const float T = FMath::Clamp(Age / OpenDuration, 0.0f, 1.0f);
			Collapse = 1.0f - EaseOutCubic(T);
			Intensity = FMath::Lerp(IntensityStart, IntensityOpenPeak, EaseOutCubic(T));
		}
		else if (Age <= THoldEnd)
		{
			// HOLD open
			const float T = FMath::Clamp((Age - TOpenEnd) / HoldOpenDuration, 0.0f, 1.0f);
			Collapse = 0.0f;
			Intensity = FMath::Lerp(IntensityOpenPeak, IntensityHold, Smooth01(T));
		}
		else
		{
			// CLOSE: OPEN -> COLLAPSED (0 -> 1)
			const float T = FMath::Clamp((Age - THoldEnd) / CloseDuration, 0.0f, 1.0f);
			Collapse = EaseInCubic(T);

			const float SpikeT = FMath::Clamp(T * 2.5f, 0.0f, 1.0f);
			const float Spike = EaseOutCubic(SpikeT);

			Intensity = FMath::Lerp(IntensityHold, IntensitySnapPeak, Spike);
			Intensity = FMath::Lerp(Intensity, IntensityEnd, EaseInCubic(T));

			// Tiny electric flicker during close (Quest cheap)
			const float Flicker = 1.0f + 0.12f * FMath::Sin(Age * 120.0f) + 0.08f * FMath::Sin(Age * 63.0f);
			Intensity *= Flicker;
		}
	}

	// Drive Niagara
	if (RimNiagara)
	{
		const float RimIntensity = FMath::Clamp(Intensity / 6.0f, 0.0f, 1.25f);
		RimNiagara->SetVariableFloat(NiagaraParamIntensity, RimIntensity);

		// Burst early in close / snap
		if (bForcedSnap)
		{
			const float T = FMath::Clamp(Age / CloseDuration, 0.0f, 1.0f);
			RimNiagara->SetVariableInt(NiagaraParamBurstCount, (T < 0.05f) ? 28 : 0);
		}
		else
		{
			const bool bInClose = (Age > (OpenDuration + HoldOpenDuration));
			if (bInClose)
			{
				const float CloseT = FMath::Clamp((Age - (OpenDuration + HoldOpenDuration)) / CloseDuration, 0.0f, 1.0f);
				RimNiagara->SetVariableInt(NiagaraParamBurstCount, (CloseT > 0.02f && CloseT < 0.06f) ? 24 : 0);
			}
			else
			{
				RimNiagara->SetVariableInt(NiagaraParamBurstCount, 0);
			}
		}
	}

	ApplyParams(Intensity, Collapse);

	if (Age >= TCloseEnd)
	{
		FinishAndDestroyOrPool();
	}
}

void APortalVfxActor::ResetVisualState()
{
	// Actor visibility / collision
	SetActorHiddenInGame(false);
	SetActorEnableCollision(false);

	// Mesh visibility
	if (PortalMesh)
	{
		PortalMesh->SetVisibility(true, true);
		PortalMesh->SetHiddenInGame(false, true);
		PortalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PortalMesh->SetGenerateOverlapEvents(false);
		PortalMesh->SetCastShadow(false);
		PortalMesh->bReceivesDecals = false;
		PortalMesh->SetTranslucentSortPriority(10);
	}

	EnsureMID();

	// Fully reset material params to a known “closed/off” state
	if (PortalMID)
	{
		ApplyParams(0.0f, 1.0f); // Intensity=0, Collapse=1 (collapsed)
	}

	// Niagara reset
	if (RimNiagara)
	{
		RimNiagara->DeactivateImmediate();
		RimNiagara->SetVariableFloat(NiagaraParamIntensity, 0.0f);
		RimNiagara->SetVariableInt(NiagaraParamBurstCount, 0);
	}

	// Reset internal timeline state
	bActive = false;
	bForcedSnap = false;
	Age = 0.0f;
}

void APortalVfxActor::ActivatePortal()
{
	ResetVisualState();

	bActive = true;
	bForcedSnap = false;
	Age = 0.0f;

	// Start collapsed and animate open in Tick
	ApplyParams(IntensityStart, 1.0f);

	if (RimNiagara)
	{
		RimNiagara->Activate(true);
	}
}

void APortalVfxActor::DeactivatePortalForPool()
{
	bActive = false;
	bForcedSnap = false;

	// Ensure it’s visually gone
	if (PortalMID)
	{
		ApplyParams(0.0f, 1.0f);
	}

	if (RimNiagara)
	{
		RimNiagara->DeactivateImmediate();
	}

	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

void APortalVfxActor::SnapCloseNow()
{
	EnsureMID();

	bActive = true;
	bForcedSnap = true;
	Age = 0.0f;
}

void APortalVfxActor::SetPortalDiameter(float InDiameterCm)
{
	const float BaseDiameterCm = 100.0f;
	const float S = (BaseDiameterCm > 0.0f) ? (InDiameterCm / BaseDiameterCm) : 1.0f;
	SetActorScale3D(FVector(S, S, S));
}

void APortalVfxActor::EnsureMID()
{
	if (PortalMID)
	{
		return;
	}

	UMaterialInterface* Mat = PortalMaterial ? PortalMaterial : PortalMesh->GetMaterial(0);
	if (!Mat)
	{
		return;
	}

	PortalMID = UMaterialInstanceDynamic::Create(Mat, this);
	PortalMesh->SetMaterial(0, PortalMID);
}

void APortalVfxActor::ApplyParams(float Intensity, float Collapse)
{
	if (!PortalMID)
	{
		return;
	}

	PortalMID->SetScalarParameterValue(ParamIntensity, Intensity);
	PortalMID->SetScalarParameterValue(ParamCollapse, Collapse);
}


void APortalVfxActor::FinishAndDestroyOrPool()
{
	bActive = false;

	// Ensure it's fully gone visually
	ResetVisualState();

	if (bUsePooling)
	{
		// Pool owner will hide/return us; we hide defensively.
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		return;
	}

	Destroy();
}


float APortalVfxActor::Smooth01(float T)
{
	return T * T * (3.0f - 2.0f * T);
}

float APortalVfxActor::EaseOutCubic(float T)
{
	const float U = 1.0f - T;
	return 1.0f - U * U * U;
}

float APortalVfxActor::EaseInCubic(float T)
{
	return T * T * T;
}
