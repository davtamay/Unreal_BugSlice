#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "SliceTargetArchetype.generated.h"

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

	// NEW: DataTable chain key to play (ex: Intro, Enemy_NewType)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial", meta = (EditCondition = "bShowOnUnlock"))
	FName TutorialKey = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial", meta = (EditCondition = "bShowOnUnlock"))
	TSubclassOf<class UUserWidget> TutorialWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial", meta = (EditCondition = "bShowOnUnlock"))
	TObjectPtr<UTexture2D> Icon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial", meta = (EditCondition = "bShowOnUnlock"))
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tutorial", meta = (EditCondition = "bShowOnUnlock", MultiLine = "true"))
	FText Body;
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
};
