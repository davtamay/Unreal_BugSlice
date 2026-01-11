#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SliceSpawnSubsystem.generated.h"

class AActor;
class AExperienceDirector;
class APortalVfxActor;
class USliceSpawnConfig;
class USliceTargetArchetype;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FSliceTutorialRequested,
	FName, TutorialKey,
	const USliceTargetArchetype*, Archetype);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FSliceArchetypeUnlocked,
	const USliceTargetArchetype*, Archetype);

USTRUCT(BlueprintType)
struct FSliceSpawnRuntimeDebugOverrides
{
	GENERATED_BODY()

	// One flag to rule them all (ExperienceDirector sets this).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceSpawn|Debug")
	bool bQuickStart = false;

	// Bypass the "entered reality + tutorial finished" start gate.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceSpawn|Debug")
	bool bBypassStartGate = false;

	// Prevent any tutorial pause/modal requirement from blocking spawning.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceSpawn|Debug")
	bool bSkipAllTutorials = false;

	// Optional: force targets visible via debug material at runtime.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceSpawn|Debug")
	bool bForceTargetsVisible = false;
};

USTRUCT()
struct FSlicePortalPool
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<TObjectPtr<APortalVfxActor>> Free;

	UPROPERTY()
	TArray<TObjectPtr<APortalVfxActor>> InUse;
};

USTRUCT()
struct FSlicePendingEnemySpawn
{
	GENERATED_BODY()

	FTimerHandle TimerHandle;

	TWeakObjectPtr<APortalVfxActor> Portal;
	TWeakObjectPtr<const USliceTargetArchetype> Archetype;

	TSubclassOf<AActor> TargetClass;
	FTransform SpawnTransform;

	bool bPortalWasPooled = false;
};

UCLASS()
class METAISDKSAMPLE_API USliceSpawnSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// -------- Debug runtime overrides (driven by ExperienceDirector) --------
	UFUNCTION(BlueprintCallable, Category = "SliceSpawn|Debug")
	void SetRuntimeDebugOverrides(const FSliceSpawnRuntimeDebugOverrides& InOverrides);

	UFUNCTION(BlueprintPure, Category = "SliceSpawn|Debug")
	FSliceSpawnRuntimeDebugOverrides GetRuntimeDebugOverrides() const { return RuntimeDebug; }

	UFUNCTION(BlueprintPure, Category = "SliceSpawn|Debug")
	bool ShouldSkipAllTutorials() const { return RuntimeDebug.bSkipAllTutorials || RuntimeDebug.bQuickStart; }

	// -------- Existing API (do not remove) --------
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

	UFUNCTION(BlueprintPure, Category = "SliceSpawn|Tutorial")
	bool IsPausedForTutorial() const { return bPausedForTutorial; }

	UFUNCTION(BlueprintCallable, Category = "SliceSpawn|Tutorial")
	void ResumeAfterTutorial();

	// Gate latches (order-independent)
	UFUNCTION(BlueprintCallable, Category = "SliceSpawn|TutorialGate")
	void NotifyTutorialFinished(FName TutorialKey);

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
	// ---- wave state ----
	bool bRunning = false;
	int32 CurrentWave = 0;
	int32 SpawnedThisWave = 0;

	FTimerHandle SpawnTimerHandle;

	UPROPERTY()
	TArray<FVector> RecentSpawnLocations;

	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> SpawnedTargets;

	bool bForceTargetsVisibleRuntime = false;

	// ---- progression/timing ----
	float StartTimeSeconds = 0.0f;
	float TotalPausedSeconds = 0.0f;
	float PauseBeginTimeSeconds = 0.0f;

	bool bPausedForTutorial = false;

	UPROPERTY()
	TSet<TObjectPtr<const USliceTargetArchetype>> UnlockedArchetypes;

	UPROPERTY()
	TSet<TObjectPtr<const USliceTargetArchetype>> TutorialAlreadyShownFor;

	// ---- start gate latches ----
	bool bGate_TutorialFinished = false;
	bool bGate_EnteredReality = false;
	FName LastFinishedTutorialKey = NAME_None;

	// ---- runtime debug overrides ----
	UPROPERTY(Transient)
	FSliceSpawnRuntimeDebugOverrides RuntimeDebug;

	// ---- NEW: portal pooling + delayed spawn (declared; may be implemented later) ----
	UPROPERTY()
	TMap<TObjectPtr<UClass>, FSlicePortalPool> PortalPools;

	UPROPERTY()
	TArray<FSlicePendingEnemySpawn> PendingEnemySpawns;

private:
	void TickSpawn();
	bool SpawnOneNow();

	// Existing helpers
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
	bool IsStartGateOpen() const;

	// ---- Portal pooling helpers ----
	void PrewarmPortalPools();
	void CleanupPortalPools();
	APortalVfxActor* AcquirePortal(TSubclassOf<APortalVfxActor> PortalClass);
	void ReleasePortal(APortalVfxActor* Portal, TSubclassOf<APortalVfxActor> PortalClass);
	TSubclassOf<APortalVfxActor> GetPortalClassForArchetype(const USliceTargetArchetype* Archetype) const;

	// ---- Delayed enemy spawn callback ----
	void FinishPendingEnemySpawn(APortalVfxActor* Portal);
};
