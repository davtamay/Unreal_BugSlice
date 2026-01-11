#include "ExperienceDirector.h"

#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

#include "Components/PrimitiveComponent.h"
#include "Components/AudioComponent.h"
#include "Components/ActorComponent.h"

#include "SliceSpawnSubsystem.h"
#include "SliceSpawnConfig.h"

AExperienceDirector::AExperienceDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

void AExperienceDirector::BeginPlay()
{
	Super::BeginPlay();

	State = EExperienceState::VirtualWaiting;
	bLatched = false;

	CancelPendingStart();
	CacheShellSetIfNeeded();

	SetShellFade(1.0f);
	SetShellSetEnabled(true);

	// Enforce non-negotiable: no waves in virtual
	if (UWorld* World = GetWorld())
	{
		if (USliceSpawnSubsystem* Spawn = World->GetSubsystem<USliceSpawnSubsystem>())
		{
			Spawn->StopWaves(true);
			Spawn->ExperienceDir = this;
			Spawn->Config = SpawnConfig;
		}
	}

	BP_OnReturnedToVirtual();

	// Apply single-toggle quick start first (recommended workflow)
	ApplyQuickStartIfEnabled();

	// Legacy workflow (kept): auto-start experience only if SpawnConfig says auto-start waves
	if (!bDebugQuickStart && bDebugAutoStartExperience && SpawnConfig && SpawnConfig->bDebugAutoStartWaves)
	{
		// IMPORTANT: if we auto-start via legacy path, we STILL want to skip tutorials
		// and bypass spawn gates, otherwise tutorial confirmation can stall the experience.
		ApplySpawnRuntimeOverridesForDebug(true, bDebugQuickStartForceTargetsVisible);

		if (bDebugSkipTransition)
		{
			State = EExperienceState::Playing;
			bLatched = true;

			CancelPendingStart();

			SetShellFade(0.0f);
			SetShellSetEnabled(false);

			BP_OnEnteredReality();

			if (UWorld* World = GetWorld())
			{
				if (USliceSpawnSubsystem* Spawn = World->GetSubsystem<USliceSpawnSubsystem>())
				{
					Spawn->NotifyExperienceEnteredReality();
				}
			}

			StartWavesNow();
		}
		else
		{
			RequestStart();
		}
	}
}

void AExperienceDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (State != EExperienceState::TransitionToReality && State != EExperienceState::RecoveringToVirtual)
	{
		return;
	}

	T += DeltaSeconds;

	const float Duration = FMath::Max(0.001f, TransitionSeconds);
	const float Alpha = FMath::Clamp(T / Duration, 0.0f, 1.0f);

	const float Fade = FMath::Lerp(FadeFrom, FadeTo, Alpha);
	SetShellFade(Fade);

	if (Alpha < 1.0f)
	{
		return;
	}

	if (State == EExperienceState::TransitionToReality)
	{
		State = EExperienceState::Playing;

		CancelPendingStart();

		const float Delay = FMath::Max(0.0f, StartWavesDelaySeconds);
		if (Delay <= 0.0f)
		{
			StartWavesNow();
		}
		else if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				StartWavesTimerHandle,
				this,
				&AExperienceDirector::StartWavesNow,
				Delay,
				false);
		}

		BP_OnEnteredReality();

		// Inform spawn subsystem we've entered reality (passthrough latched)
		if (UWorld* World = GetWorld())
		{
			if (USliceSpawnSubsystem* Spawn = World->GetSubsystem<USliceSpawnSubsystem>())
			{
				Spawn->NotifyExperienceEnteredReality();
			}
		}
	}
	else
	{
		State = EExperienceState::VirtualWaiting;
		bLatched = false;

		CancelPendingStart();

		SetShellFade(1.0f);
		SetShellSetEnabled(true);

		BP_OnReturnedToVirtual();
	}
}

void AExperienceDirector::RequestStart()
{
	if (bLatched) return;

	bLatched = true;
	CancelPendingStart();

	BeginTransition(EExperienceState::TransitionToReality, 1.0f, 0.0f);
}

void AExperienceDirector::RequestRecoverToVirtual()
{
	if (State != EExperienceState::Playing && State != EExperienceState::TransitionToReality)
	{
		return;
	}

	CancelPendingStart();

	// Stop + destroy enemies immediately
	if (UWorld* World = GetWorld())
	{
		if (USliceSpawnSubsystem* Spawn = World->GetSubsystem<USliceSpawnSubsystem>())
		{
			Spawn->StopWaves(true);
		}
	}

	CleanupRuntimeTaggedActors();

	BeginTransition(EExperienceState::RecoveringToVirtual, 0.0f, 1.0f);
}

void AExperienceDirector::BeginTransition(EExperienceState NewState, float FromFade, float ToFade)
{
	State = NewState;
	T = 0.0f;
	FadeFrom = FromFade;
	FadeTo = ToFade;
}

void AExperienceDirector::StartWavesNow()
{
	if (State != EExperienceState::Playing)
	{
		return;
	}

	if (!SpawnConfig)
	{
		UE_LOG(LogTemp, Warning, TEXT("ExperienceDirector: SpawnConfig is null; cannot StartWaves."));
		return;
	}

	if (UWorld* World = GetWorld())
	{
		if (USliceSpawnSubsystem* Spawn = World->GetSubsystem<USliceSpawnSubsystem>())
		{
			Spawn->StartWaves(SpawnConfig);
		}
	}
}

void AExperienceDirector::CancelPendingStart()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StartWavesTimerHandle);
	}
}

// ----------------------------
// NEW: Debug QuickStart plumbing
// ----------------------------

void AExperienceDirector::ApplySpawnRuntimeOverridesForDebug(bool bEnableQuickStart, bool bForceTargetsVisible)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	USliceSpawnSubsystem* Spawn = World->GetSubsystem<USliceSpawnSubsystem>();
	if (!Spawn)
	{
		return;
	}

	FSliceSpawnRuntimeDebugOverrides Overrides;
	Overrides.bQuickStart = bEnableQuickStart;
	Overrides.bBypassStartGate = bEnableQuickStart;
	Overrides.bSkipAllTutorials = bEnableQuickStart;
	Overrides.bForceTargetsVisible = bForceTargetsVisible;

	Spawn->SetRuntimeDebugOverrides(Overrides);

	// Also latch gates so SpawnSubsystem won't wait for tutorial confirmation / passthrough.
	if (bEnableQuickStart)
	{
		Spawn->NotifyExperienceEnteredReality();
		Spawn->NotifyTutorialFinished(TEXT("DebugQuickStart"));
	}
}

void AExperienceDirector::ApplyQuickStartIfEnabled()
{
	if (!bDebugQuickStart)
	{
		return;
	}

	ApplySpawnRuntimeOverridesForDebug(true, bDebugQuickStartForceTargetsVisible);

	// If we want the normal transition animation, use RequestStart().
	if (!bDebugQuickStartSkipTransition)
	{
		RequestStart();
		return;
	}

	// Hard jump to Playing
	State = EExperienceState::Playing;
	bLatched = true;

	CancelPendingStart();

	SetShellFade(0.0f);
	SetShellSetEnabled(false);

	BP_OnEnteredReality();

	StartWavesNow();
}

// ----------------------------
// Shell + lifecycle (unchanged)
// ----------------------------

void AExperienceDirector::SetShellFade(float Fade01)
{
	const float Clamped = FMath::Clamp(Fade01, 0.0f, 1.0f);

	if (!ExperienceMPC)
	{
		UE_LOG(LogTemp, Warning, TEXT("ExperienceDirector: ExperienceMPC is null."));
	}
	else if (UWorld* World = GetWorld())
	{
		if (UMaterialParameterCollectionInstance* Inst = World->GetParameterCollectionInstance(ExperienceMPC))
		{
			Inst->SetScalarParameterValue(ShellFadeParamName, Clamped);
		}
	}

	ApplyShellLifecycleFromFade(Clamped);
}

void AExperienceDirector::ApplyShellLifecycleFromFade(float Fade01)
{
	CacheShellSetIfNeeded();

	if (bShellSetEnabled)
	{
		if (Fade01 <= HideShellAtFadeLE)
		{
			SetShellSetEnabled(false);
			bShellSetEnabled = false;
		}
	}
	else
	{
		if (Fade01 >= ShowShellAtFadeGE)
		{
			SetShellSetEnabled(true);
			bShellSetEnabled = true;
		}
	}
}

void AExperienceDirector::CacheShellSetIfNeeded()
{
	int32 ValidCount = 0;
	for (const TWeakObjectPtr<AActor>& W : CachedShellActors)
	{
		if (W.IsValid())
		{
			ValidCount++;
		}
	}
	if (ValidCount > 0)
	{
		return;
	}

	CachedShellActors.Reset();
	OriginalCollisionByPrimitive.Reset();
	OriginalOverlapByPrimitive.Reset();
	OriginalStateByComponent.Reset();
	OriginalActorTickEnabled.Reset();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<AActor*> Resolved;

	// Prefer explicit list
	for (AActor* A : ShellActors)
	{
		if (IsValid(A))
		{
			Resolved.AddUnique(A);
		}
	}

	// Fallback tag search
	if (Resolved.Num() == 0 && !ShellActorTag.IsNone())
	{
		TArray<AActor*> Tagged;
		UGameplayStatics::GetAllActorsWithTag(World, ShellActorTag, Tagged);
		for (AActor* A : Tagged)
		{
			if (IsValid(A))
			{
				Resolved.AddUnique(A);
			}
		}
	}

	for (AActor* A : Resolved)
	{
		CachedShellActors.Add(A);

		OriginalActorTickEnabled.Add(A, A->IsActorTickEnabled());

		TArray<UPrimitiveComponent*> PrimComps;
		A->GetComponents<UPrimitiveComponent>(PrimComps);
		for (UPrimitiveComponent* P : PrimComps)
		{
			if (!P) continue;
			OriginalCollisionByPrimitive.Add(P, P->GetCollisionEnabled());
			OriginalOverlapByPrimitive.Add(P, P->GetGenerateOverlapEvents());
		}

		TArray<UActorComponent*> AllComps;
		A->GetComponents(AllComps);
		for (UActorComponent* C : AllComps)
		{
			if (!C) continue;
			if (Cast<UPrimitiveComponent>(C)) continue;

			FComponentStateSnapshot Snap;
			Snap.bWasActive = C->IsActive();
			Snap.bWasTickEnabled = C->IsComponentTickEnabled();
			OriginalStateByComponent.Add(C, Snap);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("ExperienceDirector: Cached shell set: %d actor(s)."), CachedShellActors.Num());
}

void AExperienceDirector::SetShellSetEnabled(bool bEnabled)
{
	for (const TWeakObjectPtr<AActor>& WActor : CachedShellActors)
	{
		AActor* A = WActor.Get();
		if (!A) continue;

		// Render hide
		A->SetActorHiddenInGame(!bEnabled);

		// Actor tick
		if (bDisableActorTickWhenHidden)
		{
			if (!bEnabled)
			{
				A->SetActorTickEnabled(false);
			}
			else
			{
				if (const bool* WasTick = OriginalActorTickEnabled.Find(A))
				{
					A->SetActorTickEnabled(*WasTick);
				}
				else
				{
					A->SetActorTickEnabled(true);
				}
			}
		}

		// Actor collision
		if (bDisableCollisionWhenHidden)
		{
			A->SetActorEnableCollision(bEnabled);
		}

		// Primitive components
		TArray<UPrimitiveComponent*> PrimComps;
		A->GetComponents<UPrimitiveComponent>(PrimComps);

		for (UPrimitiveComponent* P : PrimComps)
		{
			if (!P) continue;

			P->SetVisibility(bEnabled, true);
			P->SetHiddenInGame(!bEnabled, true);
			P->SetComponentTickEnabled(bEnabled);

			if (bDisableCollisionWhenHidden)
			{
				if (!bEnabled)
				{
					P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				}
				else
				{
					if (const TEnumAsByte<ECollisionEnabled::Type>* Saved = OriginalCollisionByPrimitive.Find(P))
					{
						P->SetCollisionEnabled(*Saved);
					}
				}
			}

			if (bDisableOverlapsWhenHidden)
			{
				if (!bEnabled)
				{
					P->SetGenerateOverlapEvents(false);
				}
				else
				{
					if (const bool* SavedOverlap = OriginalOverlapByPrimitive.Find(P))
					{
						P->SetGenerateOverlapEvents(*SavedOverlap);
					}
					else
					{
						P->SetGenerateOverlapEvents(true);
					}
				}
			}
		}

		// Non-primitive components
		if (bDisableNonPrimitiveComponentsWhenHidden)
		{
			TArray<UActorComponent*> AllComps;
			A->GetComponents(AllComps);

			for (UActorComponent* C : AllComps)
			{
				if (!C) continue;
				if (Cast<UPrimitiveComponent>(C)) continue;

				if (UAudioComponent* AC = Cast<UAudioComponent>(C))
				{
					if (bDisableAudioWhenHidden && !bEnabled)
					{
						AC->Stop();
						AC->SetComponentTickEnabled(false);
						AC->Deactivate();
						AC->SetActive(false);
					}
					else if (bEnabled)
					{
						if (const FComponentStateSnapshot* Snap = OriginalStateByComponent.Find(AC))
						{
							AC->SetComponentTickEnabled(Snap->bWasTickEnabled);
							if (Snap->bWasActive) { AC->Activate(true); AC->SetActive(true); }
							else { AC->Deactivate(); AC->SetActive(false); }
						}
						else
						{
							AC->SetComponentTickEnabled(true);
							AC->Activate(true);
							AC->SetActive(true);
						}
					}
					continue;
				}

				if (!bEnabled)
				{
					C->SetComponentTickEnabled(false);
					C->Deactivate();
				}
				else
				{
					if (const FComponentStateSnapshot* Snap = OriginalStateByComponent.Find(C))
					{
						C->SetComponentTickEnabled(Snap->bWasTickEnabled);
						if (Snap->bWasActive) { C->Activate(true); }
						else { C->Deactivate(); }
					}
					else
					{
						C->SetComponentTickEnabled(true);
						C->Activate(true);
					}
				}
			}
		}
	}

	UE_LOG(LogTemp, Log, TEXT("ExperienceDirector: ShellSetEnabled=%s"), bEnabled ? TEXT("true") : TEXT("false"));
}

void AExperienceDirector::CleanupRuntimeTaggedActors()
{
	if (RuntimeCleanupTag.IsNone())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<AActor*> TaggedActors;
	UGameplayStatics::GetAllActorsWithTag(World, RuntimeCleanupTag, TaggedActors);

	for (AActor* A : TaggedActors)
	{
		if (!IsValid(A)) continue;
		if (A == this) continue;
		A->Destroy();
	}

	if (TaggedActors.Num() > 0)
	{
		UE_LOG(LogTemp, Log, TEXT("ExperienceDirector: Destroyed %d actor(s) tagged '%s'."),
			TaggedActors.Num(),
			*RuntimeCleanupTag.ToString());
	}
}
