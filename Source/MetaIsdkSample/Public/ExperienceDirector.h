#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ExperienceDirector.generated.h"

// Native UE
class UMaterialParameterCollection;
class UPrimitiveComponent;
class UActorComponent;

class USliceSpawnConfig;

UENUM(BlueprintType)
enum class EExperienceState : uint8
{
	VirtualWaiting UMETA(DisplayName = "VirtualWaiting"),
	TransitionToReality UMETA(DisplayName = "TransitionToReality"),
	Playing UMETA(DisplayName = "Playing"),
	RecoveringToVirtual UMETA(DisplayName = "RecoveringToVirtual")
};

UCLASS(BlueprintType, Blueprintable)
class METAISDKSAMPLE_API AExperienceDirector : public AActor
{
	GENERATED_BODY()

public:
	AExperienceDirector();

	UFUNCTION(BlueprintCallable, Category = "Experience")
	void RequestStart();

	UFUNCTION(BlueprintCallable, Category = "Experience")
	void RequestRecoverToVirtual();

	// ----------------------------
	// Debug (legacy)
	// ----------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience|Debug")
	bool bDebugAutoStartExperience = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience|Debug")
	bool bDebugSkipTransition = false;

	// ----------------------------
	// Debug (recommended single-toggle workflow)
	// ----------------------------
	// If true: skips tutorial gating + forces spawn start gate open + starts the experience.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience|Debug")
	bool bDebugQuickStart = false;

	// If true and QuickStart is on: jump straight to Playing (no dissolve).
	// If false: call RequestStart() so your normal transition runs.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience|Debug")
	bool bDebugQuickStartSkipTransition = true;

	// Optional: force targets visible in debug (pushes into SpawnSubsystem runtime overrides).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience|Debug")
	bool bDebugQuickStartForceTargetsVisible = false;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	// ----------------------------
	// Shell dissolve (MPC driven)
	// ----------------------------
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Shell")
	TObjectPtr<UMaterialParameterCollection> ExperienceMPC = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Shell")
	FName ShellFadeParamName = TEXT("ShellFade");

	// 1 = visible, 0 = dissolved
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Shell", meta = (ClampMin = "0.001"))
	float TransitionSeconds = 0.35f;

	// Hysteresis endpoints
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Shell|Lifecycle", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HideShellAtFadeLE = 0.001f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Shell|Lifecycle", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ShowShellAtFadeGE = 0.999f;

	// Prefer explicit actor list
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Experience|Shell|Lifecycle")
	TArray<TObjectPtr<AActor>> ShellActors;

	// Fallback tag search
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Shell|Lifecycle")
	FName ShellActorTag = TEXT("Shell");

	// What “hidden” means beyond rendering
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Shell|Lifecycle")
	bool bDisableCollisionWhenHidden = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Shell|Lifecycle")
	bool bDisableOverlapsWhenHidden = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Shell|Lifecycle")
	bool bDisableActorTickWhenHidden = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Shell|Lifecycle")
	bool bDisableNonPrimitiveComponentsWhenHidden = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Shell|Lifecycle")
	bool bDisableAudioWhenHidden = true;

	// ----------------------------
	// Gameplay pacing
	// ----------------------------
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Gameplay", meta = (ClampMin = "0.0"))
	float StartWavesDelaySeconds = 0.6f;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Experience|Gameplay")
	TObjectPtr<USliceSpawnConfig> SpawnConfig = nullptr;

	// Cleanup tag when returning to virtual
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Experience|Cleanup")
	FName RuntimeCleanupTag = TEXT("SliceRuntime");

	UFUNCTION(BlueprintImplementableEvent, Category = "Experience|Hooks")
	void BP_OnEnteredReality();

	UFUNCTION(BlueprintImplementableEvent, Category = "Experience|Hooks")
	void BP_OnReturnedToVirtual();

private:
	// Shell internals
	void SetShellFade(float Fade01);
	void CacheShellSetIfNeeded();
	void ApplyShellLifecycleFromFade(float Fade01);
	void SetShellSetEnabled(bool bEnabled);
	void CleanupRuntimeTaggedActors();

	// State machine internals
	void BeginTransition(EExperienceState NewState, float FromFade, float ToFade);
	void StartWavesNow();
	void CancelPendingStart();

	// NEW: QuickStart helpers
	void ApplySpawnRuntimeOverridesForDebug(bool bEnableQuickStart, bool bForceTargetsVisible);
	void ApplyQuickStartIfEnabled();

private:
	EExperienceState State = EExperienceState::VirtualWaiting;

	float T = 0.0f;
	float FadeFrom = 1.0f;
	float FadeTo = 1.0f;

	bool bLatched = false;

	FTimerHandle StartWavesTimerHandle;

	// Latch to avoid toggling every tick
	bool bShellSetEnabled = true;

	// Cached shell actor set
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<AActor>> CachedShellActors;

	// State snapshots (C++ only; NOT UPROPERTY)
	struct FComponentStateSnapshot
	{
		bool bWasActive = true;
		bool bWasTickEnabled = true;
	};

	// Original collision state per primitive
	UPROPERTY(Transient)
	TMap<TWeakObjectPtr<UPrimitiveComponent>, TEnumAsByte<ECollisionEnabled::Type>> OriginalCollisionByPrimitive;

	// Original overlap state per primitive
	UPROPERTY(Transient)
	TMap<TWeakObjectPtr<UPrimitiveComponent>, bool> OriginalOverlapByPrimitive;

	// Original actor tick enabled
	UPROPERTY(Transient)
	TMap<TWeakObjectPtr<AActor>, bool> OriginalActorTickEnabled;

	// Non-reflected snapshot map
	TMap<TWeakObjectPtr<UActorComponent>, FComponentStateSnapshot> OriginalStateByComponent;
};
