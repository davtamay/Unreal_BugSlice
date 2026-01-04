#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SliceTargetArchetype.h"
#include "Materials/MaterialInterface.h"
#include "Engine/EngineTypes.h"
#include "SliceSpawnConfig.generated.h"

UCLASS(BlueprintType)
class METAISDKSAMPLE_API USliceSpawnConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Targets")
	TArray<TObjectPtr<USliceTargetArchetype>> TargetPool;

	// -------- Placement (base) --------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Placement", meta = (ClampMin = "0.0"))
	float MinSpawnDistance = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Placement", meta = (ClampMin = "0.0"))
	float MaxSpawnDistance = 450.0f;

	// Half-angle of forward cone in degrees
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Placement", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float ForwardConeHalfAngleDeg = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Placement", meta = (ClampMin = "0.0"))
	float MinDistanceBetweenSpawns = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Placement", meta = (ClampMin = "0"))
	int32 MaxCandidateAttempts = 24;

	// If true, tries to ensure it is visible by tracing for obstructions in UE collision world
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Placement")
	bool bRequireLineOfSight = true;

	// Lift spawn point upward to avoid low real-world occluders (tables/couches) hiding targets at distance
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Placement", meta = (ClampMin = "-200.0", ClampMax = "400.0"))
	float SpawnHeightOffsetCm = 40.0f;

	// Prefer points closer to the center of the view (0 = no bias, 1 = strong bias)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Placement", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ViewCenterBias = 0.65f;

	// -------- New: Anti-overlap --------
	// Prevents spawning inside or too close to other actors (including already spawned targets).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|AntiOverlap")
	bool bRejectIfOverlaps = true;

	// Radius used for overlap checks at the candidate spawn location.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|AntiOverlap", meta = (ClampMin = "0.0"))
	float SpawnOverlapRadiusCm = 60.0f;

	// Object types to consider when checking overlaps.
	// (WorldStatic catches walls/floors; WorldDynamic catches moving stuff; Pawn catches players, etc.)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|AntiOverlap")
	TArray<TEnumAsByte<EObjectTypeQuery>> OverlapObjectTypes;

	// -------- New: Anti-occlusion (don’t spawn “in front of” other targets) --------
	// If true, rejects candidates that would be closer to the player along nearly the same direction as an existing target.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|AntiOcclusion")
	bool bRejectIfOccludesExistingTargets = true;

	// How close the directions have to be to count as “same line of sight”.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|AntiOcclusion", meta = (ClampMin = "0.0", ClampMax = "60.0"))
	float OcclusionAngleDeg = 6.0f;

	// Candidate must be this much closer than an existing target (in cm) to count as “in front of it”.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|AntiOcclusion", meta = (ClampMin = "0.0"))
	float OcclusionDistancePaddingCm = 30.0f;

	// -------- Pacing --------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Pacing", meta = (ClampMin = "0.01"))
	float SpawnIntervalSeconds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Pacing", meta = (ClampMin = "1"))
	int32 TargetsPerWave = 10;

	// -------- Debug --------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Debug")
	bool bDebugForceTargetsVisible = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Debug")
	TObjectPtr<UMaterialInterface> DebugAlwaysVisibleMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Debug")
	bool bDebugDrawSpawnPoints = false;

	// Debug visualization for rejection tests
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Debug")
	bool bDebugDrawRejectedCandidates = false;
};
