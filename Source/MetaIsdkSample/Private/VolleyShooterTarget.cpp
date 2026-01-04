#include "VolleyShooterTarget.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "VolleyProjectile.h"
#include "SliceableVfxComponent.h"

AVolleyShooterTarget::AVolleyShooterTarget()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(Root);

	Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(BodyMesh);

	Vfx = CreateDefaultSubobject<USliceableVfxComponent>(TEXT("Vfx"));

	TimeUntilNextVolley = 0.25f;
}

void AVolleyShooterTarget::BeginPlay()
{
	Super::BeginPlay();

	PlayerController = UGameplayStatics::GetPlayerController(GetWorld(), 0);

	if (!PlayerActor)
	{
		PlayerActor = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	}

	EnsureFaceMID();
	Face_SmileIdle();
}

void AVolleyShooterTarget::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bDying) return;
	if (HP <= 0) return;

	if (StaggerRemaining > 0.0f)
	{
		StaggerRemaining -= DeltaSeconds;
		return;
	}

	BeginTelegraphIfNeeded();

	if (bTelegraphing) return;

	if (ShotsRemainingInVolley > 0)
	{
		TimeUntilNextShot -= DeltaSeconds;
		if (TimeUntilNextShot <= 0.0f)
		{
			FireOneShot();
			TimeUntilNextShot = ShotIntervalSeconds;
		}
		return;
	}

	TimeUntilNextVolley -= DeltaSeconds;
	if (TimeUntilNextVolley <= 0.0f)
	{
		TimeUntilNextVolley = 0.0f;
	}
}

void AVolleyShooterTarget::BeginTelegraphIfNeeded()
{
	if (bDying) return;
	if (HP <= 0) return;
	if (ShotsRemainingInVolley > 0) return;
	if (bTelegraphing) return;

	if (TimeUntilNextVolley <= 0.0f)
	{
		BeginTelegraph();
	}
}

void AVolleyShooterTarget::BeginTelegraph()
{
	bTelegraphing = true;

	Face_SmileIdle();

	GetWorldTimerManager().ClearTimer(TelegraphTimer);
	GetWorldTimerManager().SetTimer(
		TelegraphTimer,
		this,
		&AVolleyShooterTarget::StartVolley,
		PreVolleyTelegraphSeconds,
		false
	);
}

void AVolleyShooterTarget::StartVolley()
{
	if (bDying) return;
	if (HP <= 0) return;

	if (!ProjectileClass)
	{
		bTelegraphing = false;
		return;
	}

	bTelegraphing = false;

	Face_PreShootTelegraph();

	ShotsRemainingInVolley = VolleyCount;
	TimeUntilNextShot = 0.0f;
	TimeUntilNextVolley = VolleyCooldownSeconds;
}

bool AVolleyShooterTarget::GetFocusViewpoint(FVector& OutLocation, FRotator& OutRotation) const
{
	if (PlayerController)
	{
		PlayerController->GetPlayerViewPoint(OutLocation, OutRotation);
		return true;
	}

	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0))
		{
			PC->GetPlayerViewPoint(OutLocation, OutRotation);
			return true;
		}
	}

	return false;
}

FVector AVolleyShooterTarget::GetHeadLocation() const
{
	FVector ViewLoc;
	FRotator ViewRot;
	if (GetFocusViewpoint(ViewLoc, ViewRot))
	{
		return ViewLoc + FVector(0, 0, HeadHeightOffsetCm);
	}

	if (PlayerActor)
	{
		return PlayerActor->GetActorLocation() + FVector(0, 0, HeadHeightOffsetCm);
	}

	return FVector::ZeroVector;
}

FVector AVolleyShooterTarget::ComputeInitialDirectionForShot(int32 ShotIndex) const
{
	const FVector SpawnLoc = Muzzle ? Muzzle->GetComponentLocation() : GetActorLocation();
	const FVector HeadLoc = GetHeadLocation();
	const FVector ToHead = (HeadLoc - SpawnLoc).GetSafeNormal();

	if (!bSpawnVolleyRingAroundHead || VolleyCount <= 1)
	{
		return ToHead;
	}

	const FVector Up = FVector::UpVector;
	const FVector Forward = ToHead;
	const FVector Right = FVector::CrossProduct(Up, Forward).GetSafeNormal();
	const FVector TrueUp = FVector::CrossProduct(Forward, Right).GetSafeNormal();

	const float AngleStep = (2.0f * PI) / FMath::Max(1, VolleyCount);
	const float Angle = (float)ShotIndex * AngleStep;

	const FVector RingOffset =
		Right * FMath::Cos(Angle) * HeadRingRadiusCm +
		TrueUp * FMath::Sin(Angle) * HeadRingRadiusCm;

	const FVector RingPoint = HeadLoc + RingOffset;
	return (RingPoint - SpawnLoc).GetSafeNormal();
}

void AVolleyShooterTarget::FireOneShot()
{
	if (bDying) return;
	if (HP <= 0) return;
	if (!ProjectileClass) return;
	if (!PlayerActor) return;

	const FVector SpawnLoc = Muzzle ? Muzzle->GetComponentLocation() : GetActorLocation();
	const FVector HeadLoc = GetHeadLocation();
	const FRotator SpawnRot = (HeadLoc - SpawnLoc).Rotation();

	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.Instigator = GetInstigator();

	AVolleyProjectile* P = GetWorld()->SpawnActor<AVolleyProjectile>(ProjectileClass, SpawnLoc, SpawnRot, Params);
	if (!P)
	{
		ShotsRemainingInVolley = 0;
		return;
	}

	P->OnDamagedPlayer.AddDynamic(this, &AVolleyShooterTarget::HandlePlayerDamagedByVolley);
	P->OnReturnedHitTarget.AddDynamic(this, &AVolleyShooterTarget::HandleReturnedVolleyHitTarget);

	const int32 ShotIndex = VolleyCount - ShotsRemainingInVolley;
	const FVector Dir = ComputeInitialDirectionForShot(ShotIndex);

	const float Seed01 = (VolleyCount <= 1) ? 0.5f : (float)ShotIndex / (float)FMath::Max(1, VolleyCount - 1);

	P->InboundSpeedCmPerSec = InboundSpeedCmPerSec;
	P->ReturnSpeedCmPerSec = ReturnSpeedCmPerSecOverride;

	P->InitEnemyVolley(this, PlayerActor, Dir * InboundSpeedCmPerSec, Seed01);

	ShotsRemainingInVolley--;
}

void AVolleyShooterTarget::HandlePlayerDamagedByVolley(float DamageAmount)
{
	if (bDying) return;

	Face_SmileIdle();
}

void AVolleyShooterTarget::OnVolleyReturnedByPlayer()
{
	if (bDying) return;

	Face_ReturnedByPlayer();
}

void AVolleyShooterTarget::HandleReturnedVolleyHitTarget(float DamageAmount)
{
	if (bDying) return;

	Face_MadHitFlash();

	GetWorldTimerManager().ClearTimer(FaceHoldTimer);
	GetWorldTimerManager().SetTimer(
		FaceHoldTimer,
		[this]()
		{
			if (bDying) return;
			if (HP <= 0) return;
			Face_HurtNonLethal();
		},
		ReturnedHitFaceHoldSeconds,
		false
	);
}

void AVolleyShooterTarget::OnReturnedVolleyHit(float Damage, const FVector& HitLocation, const FVector& HitNormal)
{
	if (bDying) return;
	if (HP <= 0) return;

	HP = FMath::Max(0, HP - FMath::RoundToInt(Damage));
	StaggerRemaining = FMath::Max(StaggerRemaining, StaggerSecondsOnHit);

	if (Vfx)
	{
		FSliceContext Fake;
		Fake.HitLocation = HitLocation;
		Fake.SliceNormal = HitNormal;
		Vfx->PlaySliceVfx(Fake, ESliceVfxEvent::HitAccepted);
	}

	if (HP <= 0)
	{
		if (Vfx)
		{
			FSliceContext Fake;
			Fake.HitLocation = HitLocation;
			Fake.SliceNormal = HitNormal;
			Vfx->PlaySliceVfx(Fake, ESliceVfxEvent::Destroyed);
		}

		BeginDeathSequence();
		return;
	}
}

void AVolleyShooterTarget::BeginDeathSequence()
{
	if (bDying) return;
	bDying = true;

	ShotsRemainingInVolley = 0;
	bTelegraphing = false;

	GetWorldTimerManager().ClearTimer(TelegraphTimer);
	GetWorldTimerManager().ClearTimer(FaceHoldTimer);

	SetActorEnableCollision(false);

	// MAD now, SAD at DeathMadToSadTime, destroy at DeathHoldSeconds
	Face_MadHitFlash();

	const float SadTime = FMath::Clamp(DeathMadToSadTime, 0.0f, DeathHoldSeconds);

	GetWorldTimerManager().ClearTimer(DeathSadTimer);
	GetWorldTimerManager().SetTimer(
		DeathSadTimer,
		[this]()
		{
			Face_SadDeath();
		},
		SadTime,
		false
	);

	GetWorldTimerManager().ClearTimer(DeathDestroyTimer);
	GetWorldTimerManager().SetTimer(
		DeathDestroyTimer,
		[this]()
		{
			SetActorHiddenInGame(true);
			Destroy();
		},
		DeathHoldSeconds,
		false
	);
}

// ---------------- Screen / Face Material ----------------

void AVolleyShooterTarget::EnsureFaceMID()
{
	if (!BodyMesh) return;

	if (!FaceMID)
	{
		FaceMID = BodyMesh->CreateAndSetMaterialInstanceDynamic(FaceMaterialIndex);
	}

	ApplyScreenEmissive(ScreenEmissiveIdle);
}

void AVolleyShooterTarget::ApplyScreenEmissive(float Value)
{
	if (!FaceMID) return;

	// If the param doesn't exist in the material, UE just ignores this (safe).
	FaceMID->SetScalarParameterValue(ScreenEmissiveParam, Value);
}

void AVolleyShooterTarget::SetFace(EVolleyFaceType Face)
{
	EnsureFaceMID();
	if (!FaceMID) return;

	FVector2D Offset(0.f, 0.f);

	switch (Face)
	{
	case EVolleyFaceType::PreShoot: Offset = UV_PreShoot; break;
	case EVolleyFaceType::Smile:    Offset = UV_Smile;    break;
	case EVolleyFaceType::Returned: Offset = UV_Returned; break;
	case EVolleyFaceType::Hurt:     Offset = UV_Hurt;     break;
	case EVolleyFaceType::Sad:      Offset = UV_Sad;      break;
	case EVolleyFaceType::Mad:      Offset = UV_Mad;      break;
	default:                        Offset = UV_Smile;    break;
	}

	FaceMID->SetVectorParameterValue(FaceUVOffsetParam, FLinearColor(Offset.X, Offset.Y, 0.f, 0.f));
}

// ---------------- Convenience Face Recipes ----------------

void AVolleyShooterTarget::Face_SmileIdle()
{
	SetFace(EVolleyFaceType::Smile);
	ApplyScreenEmissive(ScreenEmissiveIdle);
}

void AVolleyShooterTarget::Face_PreShootTelegraph()
{
	SetFace(EVolleyFaceType::PreShoot);
	ApplyScreenEmissive(ScreenEmissiveTelegraph);
}

void AVolleyShooterTarget::Face_ReturnedByPlayer()
{
	SetFace(EVolleyFaceType::Mad);
	ApplyScreenEmissive(ScreenEmissiveTelegraph);
}

void AVolleyShooterTarget::Face_MadHitFlash()
{
	SetFace(EVolleyFaceType::Returned);
	ApplyScreenEmissive(ScreenEmissiveHitFlash);
}

void AVolleyShooterTarget::Face_HurtNonLethal()
{
	SetFace(EVolleyFaceType::Hurt);
	ApplyScreenEmissive(ScreenEmissiveIdle);
}

void AVolleyShooterTarget::Face_SadDeath()
{
	SetFace(EVolleyFaceType::Sad);
	ApplyScreenEmissive(ScreenEmissiveIdle);
}
