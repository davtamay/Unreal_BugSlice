#include "SwordBladeTracerComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Components/ShapeComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"

USwordBladeTracerComponent::USwordBladeTracerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void USwordBladeTracerComponent::BeginPlay()
{
	Super::BeginPlay();

	EnsureTraceShapeResolved();

	bHasPrev = false;
	bHasPrevCenter = false;

	HitThisSwing.Reset();
	LastHitTimeByActor.Reset();
}

void USwordBladeTracerComponent::EnsureTraceShapeResolved()
{
	if (TraceShapeComponent) return;

	// Optional fallback: auto-find the first shape component on the owner (useful if you forget to assign in editor).
	if (AActor* Owner = GetOwner())
	{
		TArray<UShapeComponent*> Shapes;
		Owner->GetComponents<UShapeComponent>(Shapes);
		for (UShapeComponent* Shape : Shapes)
		{
			if (!Shape) continue;

			// Skip root if it’s a capsule on a character, etc. You can refine this if needed.
			// For now: pick the first non-null shape.
			TraceShapeComponent = Shape;
			break;
		}
	}
}

void USwordBladeTracerComponent::SetTracingEnabled(bool bEnabled)
{
	bTracingEnabled = bEnabled;

	if (!bTracingEnabled)
	{
		bHasPrev = false;
		bHasPrevCenter = false;

		ClearSwingCache();
		LastHitTimeByActor.Reset();
	}
}

void USwordBladeTracerComponent::ClearSwingCache()
{
	HitThisSwing.Reset();
}

bool USwordBladeTracerComponent::CanHitActor(AActor* Actor, double NowSec) const
{
	if (!Actor) return false;
	if (HitThisSwing.Contains(Actor)) return false;

	if (const double* Last = LastHitTimeByActor.Find(Actor))
	{
		return (NowSec - *Last) >= PerActorCooldownSec;
	}

	return true;
}

void USwordBladeTracerComponent::MarkHitActor(AActor* Actor, double NowSec)
{
	if (!Actor) return;
	HitThisSwing.Add(Actor);
	LastHitTimeByActor.FindOrAdd(Actor) = NowSec;
}

float USwordBladeTracerComponent::ComputeTracerSpeedCmPerSec(const FVector& CurCenter, float DeltaTime) const
{
	if (!bHasPrevCenter || DeltaTime <= KINDA_SMALL_NUMBER) return 0.0f;
	return (CurCenter - PrevCenter).Size() / DeltaTime;
}

FSliceContext USwordBladeTracerComponent::BuildSliceContextFromTracer(
	const FHitResult& HR,
	float SpeedCmPerSec,
	const FVector& CurCenter,
	const FVector& PrevCenterIn,
	const FQuat& CurQuat) const
{
	FSliceContext Ctx;
	Ctx.HitLocation = HR.ImpactPoint;
	Ctx.BladeSpeedCmPerSec = SpeedCmPerSec;
	Ctx.HitComponent = Cast<UPrimitiveComponent>(HR.GetComponent());

	// Tracer "forward" direction: use the component's X axis as blade direction (common for box components)
	const FVector BladeDir = CurQuat.GetAxisX().GetSafeNormal();

	// Velocity direction: center motion direction
	const FVector VelDir = (CurCenter - PrevCenterIn).GetSafeNormal();
	Ctx.BladeVelocityDir = VelDir.IsNearlyZero() ? BladeDir : VelDir;

	// Slice plane normal (still useful for VFX)
	FVector SliceN = FVector::CrossProduct(BladeDir, Ctx.BladeVelocityDir).GetSafeNormal();
	if (SliceN.IsNearlyZero())
	{
		SliceN = FVector::CrossProduct(BladeDir, FVector::UpVector).GetSafeNormal();
		if (SliceN.IsNearlyZero()) SliceN = FVector::UpVector;
	}
	Ctx.SliceNormal = SliceN;

	// ✅ Blade face normal = local Y axis (from your screenshot)
	const FVector FaceN = CurQuat.GetAxisY().GetSafeNormal();
	Ctx.BladeFaceNormal = FaceN.IsNearlyZero() ? SliceN : FaceN;
	return Ctx;
}

void USwordBladeTracerComponent::GatherTracerHits(UWorld* World, TArray<FHitResult>& OutHits)
{
	OutHits.Reset();

	EnsureTraceShapeResolved();
	if (!TraceShapeComponent) return;

	const FVector CurLoc = TraceShapeComponent->GetComponentLocation();
	const FQuat   CurQuat = TraceShapeComponent->GetComponentQuat();

	// First frame initialization
	if (!bHasPrev)
	{
		PrevLoc = CurLoc;
		PrevQuat = CurQuat;
		bHasPrev = true;
		return;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(BladeSweepShapeComp), false, GetOwner());
	const FCollisionShape Shape = TraceShapeComponent->GetCollisionShape(0.0f);

	const int32 Steps = FMath::Max(1, SweepSubsteps);
	const float DebugLife = 0.02f;

	for (int32 i = 0; i < Steps; ++i)
	{
		const float A0 = (float)i / (float)Steps;
		const float A1 = (float)(i + 1) / (float)Steps;

		const FVector StepStartLoc = FMath::Lerp(PrevLoc, CurLoc, A0);
		const FVector StepEndLoc = FMath::Lerp(PrevLoc, CurLoc, A1);

		const float AQ = (A0 + A1) * 0.5f;
		const FQuat StepQuat = FQuat::Slerp(PrevQuat, CurQuat, AQ).GetNormalized();

		TArray<FHitResult> StepHits;
		const bool bHit = World->SweepMultiByChannel(
			StepHits,
			StepStartLoc,
			StepEndLoc,
			StepQuat,
			TraceChannel,
			Shape,
			Params
		);

		OutHits.Append(StepHits);

		if (bDebugDraw)
		{
			if (Shape.ShapeType == ECollisionShape::Box)
			{
				DrawDebugBox(World, StepEndLoc, Shape.GetBox(), StepQuat,
					bHit ? FColor::Red : FColor::Green, false, DebugLife);
			}
			else if (Shape.ShapeType == ECollisionShape::Capsule)
			{
				DrawDebugCapsule(World, StepEndLoc, Shape.GetCapsuleHalfHeight(), Shape.GetCapsuleRadius(), StepQuat,
					bHit ? FColor::Red : FColor::Green, false, DebugLife);
			}
			else if (Shape.ShapeType == ECollisionShape::Sphere)
			{
				DrawDebugSphere(World, StepEndLoc, Shape.GetSphereRadius(), 16,
					bHit ? FColor::Red : FColor::Green, false, DebugLife);
			}
		}
	}

	PrevLoc = CurLoc;
	PrevQuat = CurQuat;
}

void USwordBladeTracerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bTracingEnabled) return;

	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown) return;

	EnsureTraceShapeResolved();
	if (!TraceShapeComponent) return;

	const FVector CurCenter = TraceShapeComponent->Bounds.Origin;
	const float Speed = ComputeTracerSpeedCmPerSec(CurCenter, DeltaTime);

	if (!bHasPrevCenter)
	{
		PrevCenter = CurCenter;
		bHasPrevCenter = true;

		// also prime prev pose so the first sweep isn't weird
		PrevLoc = TraceShapeComponent->GetComponentLocation();
		PrevQuat = TraceShapeComponent->GetComponentQuat();
		bHasPrev = true;
		return;
	}

	if (Speed < MinBladeSpeedCmPerSec)
	{
		ClearSwingCache();

		PrevCenter = CurCenter;

		PrevLoc = TraceShapeComponent->GetComponentLocation();
		PrevQuat = TraceShapeComponent->GetComponentQuat();
		bHasPrev = true;

		return;
	}

	TArray<FHitResult> Hits;
	GatherTracerHits(World, Hits);

	const double Now = FPlatformTime::Seconds();
	const FVector PrevCenterCopy = PrevCenter;

	for (const FHitResult& HR : Hits)
	{
		AActor* HitActor = HR.GetActor();
		if (!HitActor || HitActor == GetOwner()) continue;
		if (!CanHitActor(HitActor, Now)) continue;

		if (!HitActor->GetClass()->ImplementsInterface(USliceableInterface::StaticClass()))
		{
			MarkHitActor(HitActor, Now);
			continue;
		}

		MarkHitActor(HitActor, Now);

		const FQuat CurQuat = TraceShapeComponent->GetComponentQuat();
		const FSliceContext Ctx = BuildSliceContextFromTracer(HR, Speed, CurCenter, PrevCenterCopy, CurQuat);
		ISliceableInterface::Execute_OnSliced(HitActor, Ctx);

		UE_LOG(LogTemp, Log, TEXT("[BladeTracer] Sliced %s speed=%.1f comp=%s"),
			*HitActor->GetName(),
			Speed,
			HR.GetComponent() ? *HR.GetComponent()->GetName() : TEXT("NULL"));
	}

	PrevCenter = CurCenter;
}
