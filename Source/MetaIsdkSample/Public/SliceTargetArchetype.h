#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "SliceTargetArchetype.generated.h"

class APortalVfxActor;

USTRUCT(BlueprintType)
struct FSlicePlacementOverrides
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement")
	bool bOverridePlacement = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = "0.0", EditCondition = "bOverridePlacement"))
	float MinSpawnDistance = 150.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = "0.0", EditCondition = "bOverridePlacement"))
	float MaxSpawnDistance = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = "0.0", ClampMax = "180.0", EditCondition = "bOverridePlacement"))
	float ForwardConeHalfAngleDeg = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = "-200.0", ClampMax = "400.0", EditCondition = "bOverridePlacement"))
	float SpawnHeightOffsetCm = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (EditCondition = "bOverridePlacement"))
	bool bRequireLineOfSight = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Placement", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bOverridePlacement"))
	float ViewCenterBias = 0.65f;
};

USTRUCT(BlueprintType)
struct FSliceTutorialInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial")
	bool bShowOnUnlock = false;

	// DataTable chain key to play (ex: Intro, Enemy_NewType)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial", meta = (EditCondition = "bShowOnUnlock"))
	FName TutorialKey = NAME_None;

};

USTRUCT(BlueprintType)
struct FSlicePortalSettings
{
	GENERATED_BODY()

	// If true, this archetype will spawn with a portal VFX.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal")
	bool bUsePortal = true;

	// Optional override per archetype. If null, subsystem will use the Config default portal class.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal", meta = (EditCondition = "bUsePortal"))
	TSubclassOf<APortalVfxActor> PortalClassOverride;

	// Portal diameter in centimeters (Unreal units). 100cm = 1m.
	// Tune this per enemy size so the portal reads correctly.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal", meta = (ClampMin = "10.0", EditCondition = "bUsePortal"))
	float PortalDiameterCm = 120.0f;

	// Offset applied to the portal transform relative to the chosen spawn transform.
	// Example: lift slightly so the ring doesn't clip the floor.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal", meta = (EditCondition = "bUsePortal"))
	FVector PortalSpawnOffsetCm = FVector(0.0f, 0.0f, 0.0f);

	// When should the enemy actor actually spawn relative to the portal opening?
	// 0.0 = spawn immediately as the portal begins opening (good for "pushing through" illusion).
	// 1.0 = spawn when portal is fully open.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bUsePortal"))
	float SpawnAtOpenAlpha = 0.35f;

	// Extra delay (seconds) added after the open-alpha moment, if you want a more dramatic beat.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal", meta = (ClampMin = "0.0", EditCondition = "bUsePortal"))
	float ExtraSpawnDelaySeconds = 0.0f;
};

UCLASS(BlueprintType)
class METAISDKSAMPLE_API USliceTargetArchetype : public UDataAsset
{
	GENERATED_BODY()

public:
	// --- Spawn identity ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	TSubclassOf<AActor> TargetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0.0"))
	float Weight = 1.0f;

	// Old wave gating is still useful.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0"))
	int32 MinWave = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0.0"))
	float DifficultyScalar = 1.0f;

	// Per-target placement preferences (optional)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	FSlicePlacementOverrides Placement;

	// --- NEW: progression unlock ---
	// This archetype is not eligible until elapsed time since StartWaves >= UnlockAfterSeconds.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression", meta = (ClampMin = "0.0"))
	float UnlockAfterSeconds = 0.0f;

	// If true, it will only unlock once the wave index >= MinWave AND time >= UnlockAfterSeconds.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression")
	bool bRequireWaveAndTime = false;

	// --- NEW: tutorial payload shown on unlock (pauses the wave) ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression")
	FSliceTutorialInfo Tutorial;

	// --- NEW: portal VFX per archetype ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal")
	FSlicePortalSettings Portal;
};
