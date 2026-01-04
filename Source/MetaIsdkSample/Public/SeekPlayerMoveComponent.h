#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SeekPlayerMoveComponent.generated.h"

UENUM(BlueprintType)
enum class ESeekTargetMode : uint8
{
	// Moves toward TargetOverride / player pawn actor location (legacy behavior)
	ActorLocation UMETA(DisplayName = "Actor Location"),

	// Moves toward the player's camera viewpoint (HMD in VR/MR)
	PlayerViewpoint UMETA(DisplayName = "Player Viewpoint (HMD)")
};

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class METAISDKSAMPLE_API USeekPlayerMoveComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USeekPlayerMoveComponent();

	// ===== Config (editable in Details / Blueprint) =====

	// Units per second (cm/sec in Unreal).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement", meta = (ClampMin = "0.0"))
	float MoveSpeed = 250.0f;

	// If > 0, component stops moving when within this distance to the target.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement", meta = (ClampMin = "0.0"))
	float StopDistance = 80.0f;

	// If true, rotates owner to face movement direction (yaw only).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement")
	bool bFaceMovement = true;

	// Rotation speed (degrees/sec) when facing movement.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement", meta = (EditCondition = "bFaceMovement", ClampMin = "0.0"))
	float FaceTurnSpeedDegPerSec = 540.0f;

	// If true, uses sweep movement (collision) when moving the actor.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement")
	bool bSweep = true;

	// --- NEW: choose how to resolve the target position ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement|Target")
	ESeekTargetMode TargetMode = ESeekTargetMode::PlayerViewpoint;

	// If set, moves toward this actor instead of auto-finding player pawn.
	// Only used when TargetMode == ActorLocation OR when PlayerViewpoint is unavailable.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement|Target")
	TSoftObjectPtr<AActor> TargetOverride;

	// --- NEW: control vertical behavior ---
	// If true, movement is horizontal (XY) but you can optionally still ease toward head height.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement|Vertical")
	bool bHorizontalOnly = false;

	// If true, hard-lock Z to owner's current Z (old bIgnoreZ behavior).
	// Mutually exclusive in intent with bHorizontalOnly; if both are true, this wins.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement|Vertical")
	bool bIgnoreZ = false;

	// When bHorizontalOnly is true, this controls how strongly the actor drifts toward the target Z (0=no drift, 1=match instantly).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement|Vertical", meta = (EditCondition = "bHorizontalOnly", ClampMin = "0.0", ClampMax = "1.0"))
	float VerticalLerpAlpha = 0.15f;

	// Clamp how far up/down the target Z can be considered (comfort + prevents bad tracking origin spikes).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement|Vertical", meta = (ClampMin = "0.0"))
	float MaxVerticalDelta = 250.0f;

	// Optional offset applied to the target position (useful: aim slightly in front of head)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Seek Movement|Target")
	FVector TargetOffset = FVector::ZeroVector;

	// ===== Runtime Control =====

	UFUNCTION(BlueprintCallable, Category = "Seek Movement")
	void SetTargetActor(AActor* NewTarget);

	UFUNCTION(BlueprintCallable, Category = "Seek Movement")
	AActor* GetTargetActor() const;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<AActor> CachedTarget;

	AActor* ResolveTargetActor();
	bool ResolveTargetLocation(FVector& OutTargetLocation) const;

	void MoveTowardLocation(float DeltaTime, const FVector& TargetLoc);
	void FaceDirection(float DeltaTime, const FVector& MoveDir);
};
