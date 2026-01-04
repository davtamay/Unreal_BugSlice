#pragma once


#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SliceSpawnSubsystem.generated.h"

class AExperienceDirector;
class USliceSpawnConfig;
class USliceTargetArchetype;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FSliceTutorialRequested,
	FName, TutorialKey,
	const USliceTargetArchetype*, Archetype);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FSliceArchetypeUnlocked,
	const USliceTargetArchetype*, Archetype);

UCLASS()
class METAISDKSAMPLE_API USliceSpawnSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "SliceSpawn|Tutorial")
	bool RequestTutorialByKey(FName TutorialKey);

	UFUNCTION(BlueprintCallable, Category = "SliceSpawn")
	void StartWaves(USliceSpawnConfig* InConfig);

	UFUNCTION(BlueprintCallable, Category = "SliceSpawn")
	void StopWaves(bool bDestroySpawnedTargets = true);

	UFUNCTION(BlueprintCallable, Category = "SliceSpawn")
	void DestroyAllSpawnedTargets();

	UFUNCTION(BlueprintCallable, Category = "SliceSpawn|Debug")
	void SetDebugForceTargetsVisible(bool bEnabled);

	UFUNCTION(BlueprintCallable, Category = "SliceSpawn")
	FVector GetUserHeadLocation() const;

	UFUNCTION(BlueprintCallable, Category = "SliceSpawn")
	FRotator GetUserHeadRotation() const;

	UFUNCTION(BlueprintPure, Category = "SliceSpawn")
	bool IsRunning() const { return bRunning; }

	// Mid-game unlock tutorial pause state
	UFUNCTION(BlueprintPure, Category = "SliceSpawn|Tutorial")
	bool IsPausedForTutorial() const { return bPausedForTutorial; }

	// Mid-game unlock tutorial resume
	UFUNCTION(BlueprintCallable, Category = "SliceSpawn|Tutorial")
	void ResumeAfterTutorial();

	// ---------
	// NEW: gate latches (order-independent)
	// ---------
	// Called by your tutorial UI when the tutorial is completed (OK/Continue).
	UFUNCTION(BlueprintCallable, Category = "SliceSpawn|TutorialGate")
	void NotifyTutorialFinished(FName TutorialKey);

	// Called by ExperienceDirector when you actually enter reality/passthrough.
	UFUNCTION(BlueprintCallable, Category = "SliceSpawn|TutorialGate")
	void NotifyExperienceEnteredReality();

	UPROPERTY(BlueprintAssignable, Category = "SliceSpawn|Progression")
	FSliceArchetypeUnlocked OnArchetypeUnlocked;

	UPROPERTY(BlueprintAssignable, Category = "SliceSpawn|Progression")
	FSliceTutorialRequested OnTutorialRequested;

	UPROPERTY()
	TObjectPtr<USliceSpawnConfig> Config = nullptr;
	
	UPROPERTY()
	TObjectPtr<AExperienceDirector> ExperienceDir = nullptr;

private:

	bool bRunning = false;
	int32 CurrentWave = 0;
	int32 SpawnedThisWave = 0;

	FTimerHandle SpawnTimerHandle;

	UPROPERTY()
	TArray<FVector> RecentSpawnLocations;

	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> SpawnedTargets;

	bool bForceTargetsVisibleRuntime = false;

	// progression time tracking
	float StartTimeSeconds = 0.0f;
	float TotalPausedSeconds = 0.0f;
	float PauseBeginTimeSeconds = 0.0f;

	// mid-game tutorial pause (ONLY for unlock tutorials)
	bool bPausedForTutorial = false;

	UPROPERTY()
	TSet<TObjectPtr<const USliceTargetArchetype>> UnlockedArchetypes;

	UPROPERTY()
	TSet<TObjectPtr<const USliceTargetArchetype>> TutorialAlreadyShownFor;

	// Gate latches (order independent)
	bool bGate_TutorialFinished = false;
	bool bGate_EnteredReality = false;

	// optional: keep last key for debugging/analytics
	FName LastFinishedTutorialKey = NAME_None;

private:
	void TickSpawn();
	bool SpawnOneNow();

	bool GetUserHeadTransform(FTransform& OutTransform) const;
	AActor* GetSpawnFocusActor() const;
	bool GetFocusViewpoint(FVector& OutLocation, FRotator& OutRotation) const;

	const USliceTargetArchetype* PickArchetypeForWave(int32 Wave) const;
	bool TryFindSpawnTransform(const USliceTargetArchetype* Archetype, FTransform& OutXform) const;

	bool HasLineOfSightToPlayer(const FVector& SpawnLoc, const AActor* FocusActor) const;
	bool IsFarEnoughFromRecentSpawns(const FVector& SpawnLoc) const;

	void ApplyDebugVisibilityOverride(AActor* SpawnedActor) const;

	bool IsSpawnOverlappingAnything(const FVector& Candidate, const AActor* FocusActor) const;
	bool WouldSpawnOccludeExistingTargets(const FVector& Candidate, const FVector& FocusLoc) const;

	float GetElapsedSeconds() const;
	bool IsArchetypeUnlockedNow(const USliceTargetArchetype* Archetype, int32 Wave) const;
	void UpdateUnlocksAndMaybePause();
	void PauseForTutorial(const USliceTargetArchetype* Archetype);

	void StartSpawnTimer();
	void StopSpawnTimer();

	// Gate logic
	void TryOpenTutorialGate();
};
