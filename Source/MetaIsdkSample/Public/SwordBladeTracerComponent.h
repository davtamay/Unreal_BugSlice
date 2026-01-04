#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SliceableInterface.h"
#include "SwordBladeTracerComponent.generated.h"

class UShapeComponent;
class UPrimitiveComponent;

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class METAISDKSAMPLE_API USwordBladeTracerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USwordBladeTracerComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "Blade")
	void SetTracingEnabled(bool bEnabled);

	// Assign this in the editor: typically a UBoxComponent called "BladeTraceBox"
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blade|Setup")
	TObjectPtr<UShapeComponent> TraceShapeComponent = nullptr;

	// Movement speed threshold of the tracer (cm/s). Below this, we clear the swing cache and do not slice.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blade|Tuning", meta = (ClampMin = "0.0"))
	float MinBladeSpeedCmPerSec = 120.0f;

	// Increase for fast swings and to better capture rotation between frames.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blade|Tuning", meta = (ClampMin = "1", ClampMax = "16"))
	int32 SweepSubsteps = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blade|Tuning", meta = (ClampMin = "0.0"))
	float PerActorCooldownSec = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blade|Tuning")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_GameTraceChannel4; // BladeTrace

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Blade|Debug")
	bool bDebugDraw = false;

private:
	bool bTracingEnabled = false;

	// Previous tracer pose
	FVector PrevLoc = FVector::ZeroVector;
	FQuat   PrevQuat = FQuat::Identity;
	bool    bHasPrev = false;

	// For speed computation (center point velocity)
	FVector PrevCenter = FVector::ZeroVector;
	bool    bHasPrevCenter = false;

	TSet<TWeakObjectPtr<AActor>> HitThisSwing;
	TMap<TWeakObjectPtr<AActor>, double> LastHitTimeByActor;

	bool CanHitActor(AActor* Actor, double NowSec) const;
	void MarkHitActor(AActor* Actor, double NowSec);
	void ClearSwingCache();

	float ComputeTracerSpeedCmPerSec(const FVector& CurCenter, float DeltaTime) const;

	FSliceContext BuildSliceContextFromTracer(
		const FHitResult& HR,
		float SpeedCmPerSec,
		const FVector& CurCenter,
		const FVector& PrevCenter,
		const FQuat& CurQuat) const;

	void GatherTracerHits(
		UWorld* World,
		TArray<FHitResult>& OutHits);

	void EnsureTraceShapeResolved();
};
