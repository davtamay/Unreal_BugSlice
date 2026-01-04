#include "ContactDamageComponent.h"

#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Components/PrimitiveComponent.h"

#include "HealthComponent.h"
#include "ShellCoreSliceTarget.h"

UContactDamageComponent::UContactDamageComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UContactDamageComponent::BeginPlay()
{
	Super::BeginPlay();

	AccumulatedTime = 0.0f;
	bHasAnyOverlap = false;
	DamagedActors.Reset();

	BindIfNeeded();
}

void UContactDamageComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindAll();
	Super::EndPlay(EndPlayReason);
}

void UContactDamageComponent::SetEnabled(bool bEnabled)
{
	bRuntimeEnabled = bEnabled;

	if (!bRuntimeEnabled)
	{
		AccumulatedTime = 0.0f;
		bHasAnyOverlap = false;
		DamagedActors.Reset();
	}

	SetComponentTickEnabled(bRuntimeEnabled && (Mode == EContactDamageMode::ProximityDPS));
}

void UContactDamageComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bRuntimeEnabled) return;

	if (Mode == EContactDamageMode::ProximityDPS)
	{
		TryApplyProximityDPS(DeltaTime);
	}
}

AActor* UContactDamageComponent::ResolveVictimActor() const
{
	if (bUseVictimOverride && VictimOverride.IsValid())
	{
		return VictimOverride.Get();
	}

	if (bOnlyDamagePlayer0Pawn)
	{
		return GetPlayer0Pawn();
	}

	return GetPlayer0Pawn();
}

bool UContactDamageComponent::OwnerIsDeadOrDestroyed() const
{
	if (!bDisableWhenOwnerIsDestroyed)
	{
		return false;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return true;
	}

	if (const AShellCoreSliceTarget* SliceTarget = Cast<AShellCoreSliceTarget>(Owner))
	{
		return SliceTarget->IsDestroyed();
	}

	return Owner->IsActorBeingDestroyed();
}

bool UContactDamageComponent::GetPlayerViewpointLocation(FVector& OutViewLoc) const
{
	UWorld* World = GetWorld();
	if (!World) return false;

	if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0))
	{
		FRotator ViewRot;
		PC->GetPlayerViewPoint(OutViewLoc, ViewRot);
		return true;
	}

	return false;
}

APawn* UContactDamageComponent::GetPlayer0Pawn() const
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;

	return UGameplayStatics::GetPlayerPawn(World, 0);
}

void UContactDamageComponent::TryApplyProximityDPS(float DeltaTime)
{
	if (DamagePerSecond <= 0.0f || DamageRadiusCm <= 0.0f) return;
	if (OwnerIsDeadOrDestroyed()) return;

	AActor* Owner = GetOwner();
	if (!Owner) return;

	AActor* VictimActor = ResolveVictimActor();
	if (!VictimActor) return;

	if (bIgnoreOwner && VictimActor == Owner) return;

	if (bRequireOverlapForDPS && DamageCollider)
	{
		if (!bHasAnyOverlap) return;
	}

	FVector ViewLoc;
	if (!GetPlayerViewpointLocation(ViewLoc))
	{
		ViewLoc = VictimActor->GetActorLocation();
	}

	const FVector OwnerLoc = Owner->GetActorLocation();
	const float DistSq = FVector::DistSquared(OwnerLoc, ViewLoc);

	if (DistSq > FMath::Square(DamageRadiusCm))
	{
		AccumulatedTime = 0.0f;
		return;
	}

	const float Interval = FMath::Max(0.02f, DamageTickInterval);
	AccumulatedTime += DeltaTime;

	if (AccumulatedTime < Interval) return;

	const int32 Steps = FMath::FloorToInt(AccumulatedTime / Interval);
	AccumulatedTime -= (Steps * Interval);

	const float DamageAmount = DamagePerSecond * Interval * Steps;
	if (DamageAmount <= 0.0f) return;

	ApplyDamageToActor(VictimActor, DamageAmount);
}

void UContactDamageComponent::BindIfNeeded()
{
	// Tick only needed for DPS
	SetComponentTickEnabled(bRuntimeEnabled && (Mode == EContactDamageMode::ProximityDPS));

	const bool bNeedsOverlap =
		(Mode == EContactDamageMode::OneShotOnOverlap) ||
		(Mode == EContactDamageMode::ProximityDPS && bRequireOverlapForDPS);

	const bool bNeedsHit = (Mode == EContactDamageMode::OneShotOnHit);

	if (!DamageCollider)
	{
		// No trigger collider -> overlap/hit modes become no-op.
		return;
	}

	if (bNeedsOverlap)
	{
		DamageCollider->SetGenerateOverlapEvents(true);

		if (!DamageCollider->OnComponentBeginOverlap.IsAlreadyBound(this, &UContactDamageComponent::HandleBeginOverlap))
		{
			DamageCollider->OnComponentBeginOverlap.AddDynamic(this, &UContactDamageComponent::HandleBeginOverlap);
		}

		if (!DamageCollider->OnComponentEndOverlap.IsAlreadyBound(this, &UContactDamageComponent::HandleEndOverlap))
		{
			DamageCollider->OnComponentEndOverlap.AddDynamic(this, &UContactDamageComponent::HandleEndOverlap);
		}
	}

	if (bNeedsHit)
	{
		DamageCollider->SetNotifyRigidBodyCollision(true);

		if (!DamageCollider->OnComponentHit.IsAlreadyBound(this, &UContactDamageComponent::HandleHit))
		{
			DamageCollider->OnComponentHit.AddDynamic(this, &UContactDamageComponent::HandleHit);
		}
	}
}

void UContactDamageComponent::UnbindAll()
{
	if (!DamageCollider) return;

	if (DamageCollider->OnComponentBeginOverlap.IsAlreadyBound(this, &UContactDamageComponent::HandleBeginOverlap))
	{
		DamageCollider->OnComponentBeginOverlap.RemoveDynamic(this, &UContactDamageComponent::HandleBeginOverlap);
	}

	if (DamageCollider->OnComponentEndOverlap.IsAlreadyBound(this, &UContactDamageComponent::HandleEndOverlap))
	{
		DamageCollider->OnComponentEndOverlap.RemoveDynamic(this, &UContactDamageComponent::HandleEndOverlap);
	}

	if (DamageCollider->OnComponentHit.IsAlreadyBound(this, &UContactDamageComponent::HandleHit))
	{
		DamageCollider->OnComponentHit.RemoveDynamic(this, &UContactDamageComponent::HandleHit);
	}
}

void UContactDamageComponent::HandleBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (!bRuntimeEnabled) return;
	if (OwnerIsDeadOrDestroyed()) return;

	if (Mode == EContactDamageMode::ProximityDPS)
	{
		if (!OtherActor) return;

		APawn* PlayerPawn = GetPlayer0Pawn();
		if (bOnlyDamagePlayer0Pawn && OtherActor != PlayerPawn) return;

		bHasAnyOverlap = true;
		return;
	}

	if (Mode != EContactDamageMode::OneShotOnOverlap) return;

	AActor* Victim = (bUseVictimOverride && VictimOverride.IsValid()) ? VictimOverride.Get() : OtherActor;
	HandleOneShotDamage(Victim);
}

void UContactDamageComponent::HandleEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (Mode == EContactDamageMode::ProximityDPS && bRequireOverlapForDPS)
	{
		if (!OtherActor) return;

		APawn* PlayerPawn = GetPlayer0Pawn();
		if (bOnlyDamagePlayer0Pawn && OtherActor != PlayerPawn) return;

		bHasAnyOverlap = false;
	}
}

void UContactDamageComponent::HandleHit(
	UPrimitiveComponent* HitComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	FVector NormalImpulse,
	const FHitResult& Hit)
{
	if (!bRuntimeEnabled) return;
	if (OwnerIsDeadOrDestroyed()) return;
	if (Mode != EContactDamageMode::OneShotOnHit) return;

	AActor* Victim = (bUseVictimOverride && VictimOverride.IsValid()) ? VictimOverride.Get() : OtherActor;
	HandleOneShotDamage(Victim);
}

void UContactDamageComponent::HandleOneShotDamage(AActor* Victim)
{
	if (!ShouldDamageActor(Victim)) return;

	if (bOnlyDamageEachActorOnce)
	{
		if (DamagedActors.Contains(Victim))
		{
			return;
		}
	}

	const float Dmg = FMath::Max(0.0f, DamagePerHit);
	if (Dmg <= 0.0f) return;

	const bool bDidDamage = ApplyDamageToActor(Victim, Dmg);
	if (!bDidDamage) return;

	if (bOnlyDamageEachActorOnce)
	{
		DamagedActors.Add(Victim);
	}

	if (bDestroyOwnerOnDamage)
	{
		if (AActor* Owner = GetOwner())
		{
			Owner->Destroy();
		}
	}
}

bool UContactDamageComponent::ShouldDamageActor(AActor* CandidateVictim) const
{
	if (!CandidateVictim) return false;

	AActor* Owner = GetOwner();
	if (!Owner) return false;

	if (bIgnoreOwner && CandidateVictim == Owner) return false;

	if (bOnlyDamagePlayer0Pawn)
	{
		const APawn* PlayerPawn = GetPlayer0Pawn();
		if (CandidateVictim != PlayerPawn) return false;
	}

	return true;
}

bool UContactDamageComponent::ApplyDamageToActor(AActor* Victim, float DamageAmount)
{
	if (!Victim || DamageAmount <= 0.0f) return false;

	AActor* Owner = GetOwner();
	if (!Owner) return false;

	if (!ShouldDamageActor(Victim)) return false;

	if (bPreferHealthComponent)
	{
		if (UHealthComponent* HC = Victim->FindComponentByClass<UHealthComponent>())
		{
			return HC->ApplyHealthDelta(-DamageAmount, Owner);
		}
	}

	UGameplayStatics::ApplyDamage(
		Victim,
		DamageAmount,
		UGameplayStatics::GetPlayerController(GetWorld(), 0),
		Owner,
		UDamageType::StaticClass()
	);

	return true;
}
