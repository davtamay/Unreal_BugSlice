#include "SeekPlayerMoveComponent.h"

#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

USeekPlayerMoveComponent::USeekPlayerMoveComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void USeekPlayerMoveComponent::BeginPlay()
{
	Super::BeginPlay();

	CachedTarget = ResolveTargetActor();
}

void USeekPlayerMoveComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (MoveSpeed <= 0.0f)
	{
		return;
	}

	FVector TargetLoc;
	if (!ResolveTargetLocation(TargetLoc))
	{
		return;
	}

	MoveTowardLocation(DeltaTime, TargetLoc);
}

AActor* USeekPlayerMoveComponent::ResolveTargetActor()
{
	if (TargetOverride.IsValid())
	{
		CachedTarget = TargetOverride.Get();
		return CachedTarget.Get();
	}

	if (IsValid(CachedTarget))
	{
		return CachedTarget.Get();
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);
	CachedTarget = PlayerPawn;
	return CachedTarget.Get();
}

bool USeekPlayerMoveComponent::ResolveTargetLocation(FVector& OutTargetLocation) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// Preferred VR/MR path: Player Viewpoint (HMD)
	if (TargetMode == ESeekTargetMode::PlayerViewpoint)
	{
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0))
		{
			FVector ViewLoc;
			FRotator ViewRot;
			PC->GetPlayerViewPoint(ViewLoc, ViewRot);

			OutTargetLocation = ViewLoc + TargetOffset;
			return true;
		}

		// Fallback if no PC (rare)
	}

	// Legacy / fallback: actor location
	AActor* TargetActor = nullptr;

	// We intentionally do NOT mutate CachedTarget here because this function is const.
	// If you want caching behavior, ResolveTargetActor() is called in BeginPlay and by SetTargetActor().
	if (TargetOverride.IsValid())
	{
		TargetActor = TargetOverride.Get();
	}
	else
	{
		TargetActor = CachedTarget.Get();
		if (!IsValid(TargetActor))
		{
			if (APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
			{
				TargetActor = PlayerPawn;
			}
		}
	}

	if (!IsValid(TargetActor))
	{
		return false;
	}

	OutTargetLocation = TargetActor->GetActorLocation() + TargetOffset;
	return true;
}

void USeekPlayerMoveComponent::SetTargetActor(AActor* NewTarget)
{
	CachedTarget = NewTarget;
	TargetOverride.Reset();
}

AActor* USeekPlayerMoveComponent::GetTargetActor() const
{
	return CachedTarget.Get();
}

void USeekPlayerMoveComponent::MoveTowardLocation(float DeltaTime, const FVector& InTargetLoc)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	FVector OwnerLoc = Owner->GetActorLocation();
	FVector TargetLoc = InTargetLoc;

	// --- Vertical behavior ---
	if (bIgnoreZ)
	{
		TargetLoc.Z = OwnerLoc.Z;
	}
	else
	{
		const float VerticalDelta = TargetLoc.Z - OwnerLoc.Z;

		// Comfort/safety clamp
		if (MaxVerticalDelta > 0.0f && FMath::Abs(VerticalDelta) > MaxVerticalDelta)
		{
			TargetLoc.Z = OwnerLoc.Z + FMath::Clamp(VerticalDelta, -MaxVerticalDelta, MaxVerticalDelta);
		}

		if (bHorizontalOnly)
		{
			// Move in XY only, but optionally ease Z toward target for readability/comfort
			const float DesiredZ = TargetLoc.Z;
			TargetLoc.Z = OwnerLoc.Z;

			if (VerticalLerpAlpha > 0.0f)
			{
				OwnerLoc.Z = FMath::Lerp(OwnerLoc.Z, DesiredZ, VerticalLerpAlpha);
			}
		}
	}

	const FVector ToTarget = TargetLoc - OwnerLoc;
	const float DistSq = ToTarget.SizeSquared();

	const float StopDist = FMath::Max(0.0f, StopDistance);
	if (StopDist > 0.0f && DistSq <= FMath::Square(StopDist))
	{
		return;
	}

	const FVector Dir = ToTarget.GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		return;
	}

	const float Step = MoveSpeed * DeltaTime;
	const FVector DeltaMove = Dir * Step;

	FHitResult Hit;
	Owner->AddActorWorldOffset(DeltaMove, bSweep, &Hit, ETeleportType::None);

	if (bFaceMovement)
	{
		FaceDirection(DeltaTime, Dir);
	}
}

void USeekPlayerMoveComponent::FaceDirection(float DeltaTime, const FVector& MoveDir)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const float TargetYaw = MoveDir.Rotation().Yaw;
	const FRotator Current = Owner->GetActorRotation();
	const FRotator Desired(0.0f, TargetYaw, 0.0f);

	const FRotator NewRot = FMath::RInterpConstantTo(Current, Desired, DeltaTime, FaceTurnSpeedDegPerSec);
	Owner->SetActorRotation(NewRot);
}
