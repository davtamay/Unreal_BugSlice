#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/EngineTypes.h"
#include "Materials/MaterialInterface.h"
#include "SliceTargetArchetype.h"
#include "SliceSpawnConfig.generated.h"

class APortalVfxActor;

/**
 * Central tuning for the slice spawn system.
 * - Placement and pacing defaults
 * - Global debug controls
 * - NEW: Portal defaults + pooling knobs
 * - NEW: Debug bypass for tutorial/passthrough start gating
 */
UCLASS(BlueprintType)
class METAISDKSAMPLE_API USliceSpawnConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	// -------- Targets --------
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

	// -------- Anti-overlap --------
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

	// -------- Anti-occlusion (don’t spawn “in front of” other targets) --------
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

	// -------- NEW: Portal defaults + pooling --------
	// If set, archetypes without PortalClassOverride will use this portal class.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Portal")
	TSubclassOf<APortalVfxActor> DefaultPortalClass;

	// Global toggle: allows you to disable portals everywhere quickly (for perf tests).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Portal")
	bool bEnablePortals = true;

	// If true, subsystem will pool portals instead of spawning/destroying them.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Portal")
	bool bUsePortalPooling = true;

	// How many portal actors to prewarm at StartWaves (per portal class).
	// Keep small on Quest; pooling is mostly about avoiding spikes.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Portal", meta = (ClampMin = "0", ClampMax = "32"))
	int32 PortalPoolPrewarmPerClass = 6;

	// Hard cap to avoid runaway actor counts.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Portal", meta = (ClampMin = "0", ClampMax = "128"))
	int32 PortalPoolMaxPerClass = 24;

	// Optional global scale multiplier applied to per-archetype PortalDiameterCm.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Portal", meta = (ClampMin = "0.1", ClampMax = "5.0"))
	float PortalDiameterGlobalScale = 1.0f;

	// -------- NEW: Start gate / tutorial / passthrough debug overrides --------
	// If true, spawner will ignore any tutorial/passthrough gating and start immediately.
	// This is your “just start spawning right now” switch for iteration.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Debug")
	bool bDebugBypassStartGate = false;

	// If true, subsystem will auto-start waves on BeginPlay when Config is assigned (even if your normal flow waits).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn|Debug")
	bool bDebugAutoStartWaves = false;

	// -------- Debug (existing) --------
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
