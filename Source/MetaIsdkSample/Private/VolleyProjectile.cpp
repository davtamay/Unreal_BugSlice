#include "VolleyProjectile.h"

#include "ContactDamageComponent.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Engine/World.h"

#include "SliceHitGateComponent.h"
#include "SliceableVfxComponent.h"
#include "VolleyShooterTarget.h"

// Contact damage
#include "ContactDamageComponent.h"

// Niagara (optional)
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

AVolleyProjectile::AVolleyProjectile()
{
	PrimaryActorTick.bCanEverTick = true;

	// ✅ Mark as "spawned during reality" so ExperienceDirector will destroy it on recover.
	Tags.AddUnique(TEXT("SliceRuntime"));

	// ---- Collision root ----
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);

	Collision->InitSphereRadius(10.0f);
	Collision->SetGenerateOverlapEvents(false);
	Collision->SetNotifyRigidBodyCollision(true);
	Collision->SetSimulatePhysics(false);
	Collision->BodyInstance.bUseCCD = true;

	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);

	// ---- Visual mesh ----
	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(Collision);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetGenerateOverlapEvents(false);
	VisualMesh->SetRelativeScale3D(FVector(0.2f));
	VisualMesh->SetRelativeLocation(FVector::ZeroVector);

	// ---- Movement ----
	Move = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Move"));
	Move->UpdatedComponent = Collision;
	Move->bRotationFollowsVelocity = true;
	Move->bShouldBounce = false;
	Move->ProjectileGravityScale = 0.0f;

	Move->bForceSubStepping = true;
	Move->MaxSimulationTimeStep = 0.016f;
	Move->MaxSimulationIterations = 8;

	Move->InitialSpeed = 900.0f;
	Move->MaxSpeed = 4000.0f;

	Move->BounceVelocityStopSimulatingThreshold = 0.0f;
	Move->bSimulationEnabled = true;
	Move->bSweepCollision = true;

	// ---- Slice/VFX ----
	SliceHitGate = CreateDefaultSubobject<USliceHitGateComponent>(TEXT("SliceHitGate"));
	Vfx = CreateDefaultSubobject<USliceableVfxComponent>(TEXT("Vfx"));

	// ---- Contact Damage ----

	
	ContactDamage = CreateDefaultSubobject<UContactDamageComponent>(TEXT("ContactDamage"));
	//ContactDamage->Mode = EContactDamageMode::OneShotOnHit;
	//ContactDamage->DamagePerHit = PlayerDamage;
	//ContactDamage->bDestroyOwnerOnDamage = true;
	//ContactDamage->bOnlyDamagePlayer0Pawn = true;
	//ContactDamage->bPreferHealthComponent = true;
	ContactDamage->DamageCollider = Collision;
}

void AVolleyProjectile::BeginPlay()
{
	Super::BeginPlay();

	Collision->OnComponentHit.AddDynamic(this, &AVolleyProjectile::OnCollisionHit);

	ReturnDelayRemaining = ReturnEnableDelay;
	EnemyAge = 0.0f;

	ApplyCollisionPolicy(false);

	//ConfigureDamageSensor();
	//ConfigureContactDamageComponent();
	SetContactDamageEnabledForState();

	ApplyVisualState(false);

	if (LifeSeconds > 0.0f)
	{
		GetWorldTimerManager().SetTimer(LifeTimer, this, &AVolleyProjectile::DestroyProjectile, LifeSeconds, false);
	}
}

void AVolleyProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (State == EVolleyProjectileState::Destroyed) return;

	if (ReturnDelayRemaining > 0.0f)
	{
		ReturnDelayRemaining -= DeltaSeconds;
	}

	SetContactDamageEnabledForState();

	if (State == EVolleyProjectileState::Enemy)
	{
		EnemyAge += DeltaSeconds;
		EnemySteer(DeltaSeconds);

		if (bUseLegacyHeadZoneDamage)
		{
			TryDamagePlayerIfInZone();
		}
	}
	else if (State == EVolleyProjectileState::Returned)
	{
		ReturnedSteerHelp(DeltaSeconds);
		TryCatchShooterByRadius();
	}
}

void AVolleyProjectile::InitEnemyVolley(AActor* InOwnerShooter, AActor* InPlayerActor, const FVector& InitialVelocity, float InOrbitSeed01)
{
	OwnerShooter = InOwnerShooter;
	PlayerActor = InPlayerActor;
	ReturnTarget = nullptr;

	State = EVolleyProjectileState::Enemy;
	OrbitSeed01 = FMath::Clamp(InOrbitSeed01, 0.0f, 1.0f);

	EnemyAge = 0.0f;
	ReturnDelayRemaining = ReturnEnableDelay;

	if (bOrbitSometimes)
	{
		bDoOrbitThisVolley = (FMath::FRand() <= OrbitChance);
	}
	else
	{
		bDoOrbitThisVolley = true;
	}

	const FVector Dir = InitialVelocity.IsNearlyZero() ? FVector::ForwardVector : InitialVelocity.GetSafeNormal();
	Move->Velocity = Dir * InboundSpeedCmPerSec;
	Move->InitialSpeed = InboundSpeedCmPerSec;

	ApplyCollisionPolicy(false);
	ApplyVisualState(false);

	ConfigureContactDamageComponent();
	SetContactDamageEnabledForState();
}

void AVolleyProjectile::ApplyCollisionPolicy(bool bReturnedState)
{
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Block);

	// Keep your existing “never block player/camera”
	//Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	//Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	if (!bIgnoreWorldDynamic)
	{
		Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	}

	if (bBlockWorldStatic)
	{
		Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	}

	if (OwnerShooter)
	{
		Collision->IgnoreActorWhenMoving(OwnerShooter, true);
	}

	// Keep ignore to prevent freezing / unintended hit behavior
	//if (PlayerActor)
	//{
	//	//Collision->IgnoreActorWhenMoving(PlayerActor, true);
	//}

	Move->Activate(true);
	Move->UpdateComponentVelocity();
}
//
//void AVolleyProjectile::ConfigureDamageSensor()
//{
//	if (!DamageSensor) return;
//
//	DamageSensor->SetSphereRadius(DamageSensorRadiusCm);
//
//	DamageSensor->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
//	DamageSensor->SetCollisionResponseToAllChannels(ECR_Ignore);
//	DamageSensor->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
//
//	DamageSensor->SetGenerateOverlapEvents(true);
//
//	// Important: do NOT ignore the player on the sensor (we want overlap)
//	if (OwnerShooter)
//	{
//		DamageSensor->IgnoreActorWhenMoving(OwnerShooter, true);
//	}
//}

void AVolleyProjectile::ConfigureContactDamageComponent()
{
	//if (!ContactDamage) return;

	//// Programmatic, so no BP setup needed.
	////ContactDamage->Mode = EContactDamageMode::ProximityDPS;
	////ContactDamage->bPreferHealthComponent = true;
	////ContactDamage->bDisableWhenOwnerIsDestroyed = true;
	////ContactDamage->bIgnoreOwner = true;

	////// We want ONLY the player
	////ContactDamage->bOnlyDamagePlayer0Pawn = true;
	////ContactDamage->bUseVictimOverride = false;

	////ContactDamage->DamagePerHit = PlayerDamage;

	////// Destroy projectile once damage is applied (matches your old behavior)
	////ContactDamage->bDestroyOwnerOnDamage = true;
	////ContactDamage->bOnlyDamageEachActorOnce = true;

	//// The important wiring:
	//ContactDamage->DamageCollider = Collision;
}

void AVolleyProjectile::SetContactDamageEnabledForState()
{
	if (!ContactDamage) return;

	// Only active when Enemy (never hurt player on return)
	const bool bShouldEnable = (State == EVolleyProjectileState::Enemy);
	ContactDamage->SetEnabled(bShouldEnable);
}

bool AVolleyProjectile::GetFocusViewpoint(FVector& OutLocation, FRotator& OutRotation) const
{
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

FVector AVolleyProjectile::GetHeadLocation() const
{
	FVector ViewLoc;
	FRotator ViewRot;
	if (GetFocusViewpoint(ViewLoc, ViewRot))
	{
		return ViewLoc;
	}

	if (PlayerActor)
	{
		if (APawn* Pawn = Cast<APawn>(PlayerActor))
		{
			FVector EyeLoc;
			FRotator EyeRot;
			Pawn->GetActorEyesViewPoint(EyeLoc, EyeRot);
			return EyeLoc;
		}
		return PlayerActor->GetActorLocation();
	}

	return FVector::ZeroVector;
}

void AVolleyProjectile::EnemySteer(float DeltaSeconds)
{
	const FVector HeadLocRaw = GetHeadLocation();
	const FVector HeadLoc = HeadLocRaw + FVector::UpVector * HeadHeightBiasCm;

	if (!bDoOrbitThisVolley || OrbitStrength <= 0.0f || OrbitRadiusCm <= 0.0f || OrbitRevsPerSec <= 0.0f)
	{
		const FVector Dir = (HeadLoc - GetActorLocation()).GetSafeNormal();
		if (!Dir.IsNearlyZero())
		{
			Move->Velocity = Dir * InboundSpeedCmPerSec;
			Move->InitialSpeed = InboundSpeedCmPerSec;
		}
		return;
	}

	FVector ViewLoc;
	FRotator ViewRot;
	const bool bHasView = GetFocusViewpoint(ViewLoc, ViewRot);

	const FVector Up = FVector::UpVector;
	FVector Right = FVector::RightVector;

	if (bHasView)
	{
		const FVector ForwardFlat = FVector::VectorPlaneProject(ViewRot.Vector(), Up).GetSafeNormal();
		Right = FVector::CrossProduct(Up, ForwardFlat).GetSafeNormal();
		if (Right.IsNearlyZero()) Right = FVector::RightVector;
	}

	const float Omega = OrbitRevsPerSec * 2.0f * PI;
	const float SeedOffset = OrbitSeed01 * 2.0f * PI;
	const float Angle = (EnemyAge * Omega) + SeedOffset;

	const FVector OrbitOffset = (Right * FMath::Cos(Angle) + Up * FMath::Sin(Angle)).GetSafeNormal();
	const FVector AimPoint = HeadLoc + OrbitOffset * OrbitRadiusCm * OrbitStrength;

	const FVector DirToAim = (AimPoint - GetActorLocation()).GetSafeNormal();
	if (!DirToAim.IsNearlyZero())
	{
		Move->Velocity = DirToAim * InboundSpeedCmPerSec;
		Move->InitialSpeed = InboundSpeedCmPerSec;
	}
}

void AVolleyProjectile::TryDamagePlayerIfInZone()
{
	const FVector HeadLoc = GetHeadLocation();
	const float DistSq = FVector::DistSquared(HeadLoc, GetActorLocation());

	if (DistSq <= FMath::Square(PlayerHitZoneRadiusCm))
	{
		OnDamagedPlayer.Broadcast(PlayerDamage);

		if (Vfx)
		{
			FSliceContext Fake;
			Fake.HitLocation = GetActorLocation();
			Fake.SliceNormal = (HeadLoc - GetActorLocation()).GetSafeNormal();
			Fake.BladeFaceNormal = Fake.SliceNormal;
			Vfx->PlaySliceVfx(Fake, ESliceVfxEvent::Destroyed);
		}

		DestroyProjectile();
	}
}

void AVolleyProjectile::ReturnedSteerHelp(float DeltaSeconds)
{
	if (!OwnerShooter) return;
	if (ReturnMagnetStrength <= 0.0f) return;
	if (ReturnMagnetRadiusCm <= 0.0f) return;

	const FVector ToShooter = (OwnerShooter->GetActorLocation() - GetActorLocation());
	const float Dist = ToShooter.Size();
	if (Dist <= KINDA_SMALL_NUMBER) return;
	if (Dist > ReturnMagnetRadiusCm) return;

	const FVector ToShooterDir = ToShooter / Dist;

	const FVector Vel = Move->Velocity;
	const float Speed = Vel.Size();
	if (Speed <= KINDA_SMALL_NUMBER) return;

	const FVector VelDir = Vel / Speed;

	const float Dot = FVector::DotProduct(VelDir, ToShooterDir);
	if (Dot < ReturnMagnetMinDot) return;

	const float Pull = FMath::Clamp(ReturnMagnetStrength * DeltaSeconds * 6.0f, 0.0f, 1.0f);
	const FVector NewDir = (VelDir * (1.0f - Pull) + ToShooterDir * Pull).GetSafeNormal();

	Move->Velocity = NewDir * Speed;
	Move->InitialSpeed = Speed;
}

bool AVolleyProjectile::TryCatchShooterByRadius()
{
	if (!OwnerShooter) return false;
	if (ShooterCatchRadiusCm <= 0.0f) return false;

	const float DistSq = FVector::DistSquared(OwnerShooter->GetActorLocation(), GetActorLocation());
	if (DistSq > FMath::Square(ShooterCatchRadiusCm)) return false;

	if (AVolleyShooterTarget* Shooter = Cast<AVolleyShooterTarget>(OwnerShooter))
	{
		const FVector HitPoint = GetActorLocation();
		const FVector HitNormal = (OwnerShooter->GetActorLocation() - GetActorLocation()).GetSafeNormal();
		Shooter->OnReturnedVolleyHit(TargetDamage, HitPoint, HitNormal);
		OnReturnedHitTarget.Broadcast(TargetDamage);
	}

	if (Vfx)
	{
		FSliceContext Fake;
		Fake.HitLocation = GetActorLocation();
		Fake.SliceNormal = (OwnerShooter->GetActorLocation() - GetActorLocation()).GetSafeNormal();
		Fake.BladeFaceNormal = Fake.SliceNormal;
		Vfx->PlaySliceVfx(Fake, ESliceVfxEvent::Destroyed);
	}

	DestroyProjectile();
	return true;
}

void AVolleyProjectile::OnSliced_Implementation(const FSliceContext& Context)
{
	if (State != EVolleyProjectileState::Enemy) return;
	if (ReturnDelayRemaining > 0.0f) return;
	if (!OwnerShooter) return;

	if (SliceHitGate)
	{
		const FSliceGateDecision D = SliceHitGate->TryAccept(Context, this, nullptr, nullptr, nullptr);
		if (D.Result != ESliceGateResult::Accepted)
		{
			if (Vfx) Vfx->PlaySliceVfx(Context, ESliceVfxEvent::HitRejected);
			ApplyVisualState(false);
			return;
		}

		MakeReturned(D.AcceptedContext);
		if (Vfx) Vfx->PlaySliceVfx(D.AcceptedContext, ESliceVfxEvent::ReturnedHit);
		ApplyVisualState(true);
		return;
	}

	MakeReturned(Context);
	if (Vfx) Vfx->PlaySliceVfx(Context, ESliceVfxEvent::ReturnedHit);
	ApplyVisualState(true);
}

void AVolleyProjectile::NotifyReturnedToShooter()
{
	if (AVolleyShooterTarget* Shooter = Cast<AVolleyShooterTarget>(OwnerShooter))
	{
		Shooter->OnVolleyReturnedByPlayer();
	}
}

void AVolleyProjectile::MakeReturned(const FSliceContext& Context)
{
	State = EVolleyProjectileState::Returned;
	ReturnTarget = OwnerShooter;

	NotifyReturnedToShooter();

	ApplyCollisionPolicy(true);

	const FVector N = Context.BladeFaceNormal.IsNearlyZero()
		? (Context.SliceNormal.IsNearlyZero() ? FVector::UpVector : Context.SliceNormal.GetSafeNormal())
		: Context.BladeFaceNormal.GetSafeNormal();

	const FVector ProjVel = Move->Velocity;
	FVector IncomingVel = ProjVel;

	if (bUseRelativeVelocityForReflection && Context.BladeSpeedCmPerSec >= MinBladeSpeedForReflection)
	{
		const FVector BladeVel = Context.BladeVelocityDir.GetSafeNormal() * Context.BladeSpeedCmPerSec;
		IncomingVel = ProjVel - (BladeVel * BladeVelocityContribution);
		if (IncomingVel.IsNearlyZero()) IncomingVel = ProjVel;
	}

	const FVector IncomingDir = IncomingVel.IsNearlyZero() ? FVector::ForwardVector : IncomingVel.GetSafeNormal();
	const FVector TrueReflectedDir = (IncomingDir - 2.0f * FVector::DotProduct(IncomingDir, N) * N).GetSafeNormal();

	FVector ToShooterDir = TrueReflectedDir;
	if (ReturnTarget)
	{
		ToShooterDir = (ReturnTarget->GetActorLocation() - GetActorLocation()).GetSafeNormal();
	}

	float AssistBlend = 0.0f;
	if (AssistStrength > 0.0f && ReturnTarget)
	{
		const float Dot = FVector::DotProduct(TrueReflectedDir, ToShooterDir);
		const float CosCone = FMath::Cos(FMath::DegreesToRadians(AssistConeDegrees));

		if (Dot >= CosCone)
		{
			const float Within01 = (Dot - CosCone) / FMath::Max(0.0001f, (1.0f - CosCone));
			const float Shaped = Within01 * Within01;
			AssistBlend = FMath::Clamp(AssistStrength * Shaped, 0.0f, AssistMaxBlend);
		}
	}

	const FVector FinalDir = (TrueReflectedDir * (1.0f - AssistBlend) + ToShooterDir * AssistBlend).GetSafeNormal();

	float FinalReturnSpeed = ReturnSpeedCmPerSec;
	if (ReturnSpeedFromBladeMult > 0.0f)
	{
		FinalReturnSpeed = FMath::Max(FinalReturnSpeed, ReturnSpeedCmPerSec + Context.BladeSpeedCmPerSec * ReturnSpeedFromBladeMult);
	}
	FinalReturnSpeed = FMath::Min(FinalReturnSpeed, ReturnSpeedMaxCmPerSec);

	Move->Velocity = FinalDir * FinalReturnSpeed;
	Move->InitialSpeed = FinalReturnSpeed;

	Move->Activate(true);
	Move->UpdateComponentVelocity();
}

void AVolleyProjectile::OnCollisionHit(
	UPrimitiveComponent* HitComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	if (State == EVolleyProjectileState::Destroyed) return;
	if (!OtherActor || OtherActor == this) return;

	if (bBlockWorldStatic && OtherActor != OwnerShooter && OtherActor != PlayerActor)
	{
		DestroyProjectile();
	}
}

void AVolleyProjectile::DestroyProjectile()
{
	if (State == EVolleyProjectileState::Destroyed) return;

	State = EVolleyProjectileState::Destroyed;

	if (Trail)
	{
		Trail->DeactivateImmediate();
	}

	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
//	DamageSensor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetActorHiddenInGame(true);
	Destroy();
}

// ---------------------
// Visual helpers
// ---------------------

void AVolleyProjectile::EnsureVisualMID()
{
	if (!VisualMesh) return;

	if (PacketBaseMaterial && VisualMesh->GetMaterial(VisualMaterialIndex) != PacketBaseMaterial)
	{
		VisualMesh->SetMaterial(VisualMaterialIndex, PacketBaseMaterial);
	}

	if (!VisualMID)
	{
		VisualMID = VisualMesh->CreateAndSetMaterialInstanceDynamic(VisualMaterialIndex);
	}
}

void AVolleyProjectile::EnsureTrail()
{
	if (!TrailSystem) return;

	if (!Trail)
	{
		Trail = UNiagaraFunctionLibrary::SpawnSystemAttached(
			TrailSystem,
			VisualMesh ? (USceneComponent*)VisualMesh : (USceneComponent*)Collision,
			NAME_None,
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			EAttachLocation::SnapToTarget,
			true);

		if (Trail)
		{
			Trail->SetAutoActivate(true);
		}
	}
}

void AVolleyProjectile::ApplyVisualState(bool bReturned)
{
	EnsureVisualMID();
	EnsureTrail();

	const FLinearColor Color = bReturned ? ReturnedColor : EnemyColor;
	const float Emissive = bReturned ? EmissiveReturned : EmissiveEnemy;

	if (VisualMID)
	{
		VisualMID->SetVectorParameterValue(BallColorParam, Color);
		VisualMID->SetScalarParameterValue(EmissiveParam, Emissive);

		VisualMID->SetScalarParameterValue(OverlayBlendParam, 0.65f);
		VisualMID->SetScalarParameterValue(IsReturnedParam, bReturned ? 1.0f : 0.0f);
		VisualMID->SetScalarParameterValue(OverlayScaleParam, 3.25f);
		VisualMID->SetVectorParameterValue(OverlayCenterParam, FLinearColor(0.5f, 0.55f, 0.0f, 0.0f));
	}

	if (Trail)
	{
		Trail->SetVariableLinearColor(TrailColorParam, Color);
	}
}
