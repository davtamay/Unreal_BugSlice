#include "SliceSpawnSubsystem.h"
#include "ExperienceDirector.h"
#include "SliceTutorialModalIsdkActor.h"

#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Components/MeshComponent.h"
#include "Kismet/KismetSystemLibrary.h"

#include "SliceSpawnConfig.h"
#include "SliceTargetArchetype.h"
#include "PortalVfxActor.h"
#include <SliceHUD.h>

void USliceSpawnSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	RuntimeDebug = FSliceSpawnRuntimeDebugOverrides{};
}

void USliceSpawnSubsystem::Deinitialize()
{
	StopWaves(true);
	Super::Deinitialize();
}

// -------------------- Runtime Debug Overrides --------------------

void USliceSpawnSubsystem::SetRuntimeDebugOverrides(const FSliceSpawnRuntimeDebugOverrides& InOverrides)
{
	RuntimeDebug = InOverrides;

	// QuickStart implies skip tutorials + bypass start gate.
	if (RuntimeDebug.bQuickStart)
	{
		RuntimeDebug.bSkipAllTutorials = true;
		RuntimeDebug.bBypassStartGate = true;
	}

	// Apply visibility override immediately.
	bForceTargetsVisibleRuntime = RuntimeDebug.bForceTargetsVisible || (Config && Config->bDebugForceTargetsVisible);

	// If we were paused for tutorial, and now we're skipping tutorials, resume immediately.
	if (bRunning && bPausedForTutorial && ShouldSkipAllTutorials())
	{
		ResumeAfterTutorial();
	}

	UE_LOG(LogTemp, Warning, TEXT("SliceSpawnSubsystem: SetRuntimeDebugOverrides QuickStart=%s BypassStartGate=%s SkipAllTutorials=%s ForceTargetsVisible=%s"),
		RuntimeDebug.bQuickStart ? TEXT("true") : TEXT("false"),
		RuntimeDebug.bBypassStartGate ? TEXT("true") : TEXT("false"),
		RuntimeDebug.bSkipAllTutorials ? TEXT("true") : TEXT("false"),
		(RuntimeDebug.bForceTargetsVisible ? TEXT("true") : TEXT("false")));
}

// -------------------- Timer --------------------

void USliceSpawnSubsystem::StartSpawnTimer()
{
	if (!Config) return;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			SpawnTimerHandle,
			this,
			&USliceSpawnSubsystem::TickSpawn,
			Config->SpawnIntervalSeconds,
			true,
			0.01f);
	}
}

void USliceSpawnSubsystem::StopSpawnTimer()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SpawnTimerHandle);
	}
}

// -------------------- Waves --------------------

void USliceSpawnSubsystem::StartWaves(USliceSpawnConfig* InConfig)
{
	if (!InConfig)
	{
		UE_LOG(LogTemp, Warning, TEXT("SliceSpawnSubsystem: StartWaves called with null config."));
		return;
	}

	if (bRunning)
	{
		StopWaves(true);
	}

	Config = InConfig;
	bRunning = true;
	CurrentWave = 0;
	SpawnedThisWave = 0;
	RecentSpawnLocations.Reset();
	SpawnedTargets.Reset();

	UnlockedArchetypes.Reset();
	TutorialAlreadyShownFor.Reset();

	StartTimeSeconds = 0.0f;
	TotalPausedSeconds = 0.0f;
	PauseBeginTimeSeconds = 0.0f;
	bPausedForTutorial = false;

	// Keep existing behavior: config-driven debug force visible, AND runtime overrides.
	bForceTargetsVisibleRuntime = (Config->bDebugForceTargetsVisible || RuntimeDebug.bForceTargetsVisible);

	if (UWorld* World = GetWorld())
	{
		StartTimeSeconds = World->GetTimeSeconds();
	}

	// Immediately unlock anything with UnlockAfterSeconds == 0
	UpdateUnlocksAndMaybePause();

	UE_LOG(LogTemp, Warning, TEXT("SliceSpawnSubsystem: StartWaves. Interval=%.2f TargetsPerWave=%d Pool=%d DebugForceVisible=%s"),
		Config->SpawnIntervalSeconds,
		Config->TargetsPerWave,
		Config->TargetPool.Num(),
		bForceTargetsVisibleRuntime ? TEXT("true") : TEXT("false"));

	// Prewarm portal pools if enabled
	PrewarmPortalPools();

	// Only start the timer if not paused by a tutorial right away.
	if (!bPausedForTutorial)
	{
		StartSpawnTimer();
	}
}

void USliceSpawnSubsystem::StopWaves(bool bDestroySpawnedTargets)
{
	bRunning = false;

	StopSpawnTimer();

	// Cancel any pending enemy spawns
	if (UWorld* World = GetWorld())
	{
		for (FSlicePendingEnemySpawn& Pending : PendingEnemySpawns)
		{
			World->GetTimerManager().ClearTimer(Pending.TimerHandle);
		}
	}
	PendingEnemySpawns.Reset();

	if (bDestroySpawnedTargets)
	{
		DestroyAllSpawnedTargets();
	}

	// Cleanup portal pools
	CleanupPortalPools();

	Config = nullptr;
	RecentSpawnLocations.Reset();
	SpawnedTargets.Reset();
	UnlockedArchetypes.Reset();
	TutorialAlreadyShownFor.Reset();

	CurrentWave = 0;
	SpawnedThisWave = 0;

	bPausedForTutorial = false;
	StartTimeSeconds = 0.0f;
	TotalPausedSeconds = 0.0f;
	PauseBeginTimeSeconds = 0.0f;

	// Reset gates (keep this subsystem reusable)
	bGate_TutorialFinished = false;
	bGate_EnteredReality = false;
	LastFinishedTutorialKey = NAME_None;
}

void USliceSpawnSubsystem::DestroyAllSpawnedTargets()
{
	for (int32 i = SpawnedTargets.Num() - 1; i >= 0; --i)
	{
		if (!SpawnedTargets[i].IsValid())
		{
			SpawnedTargets.RemoveAt(i);
			continue;
		}

		AActor* A = SpawnedTargets[i].Get();
		if (IsValid(A))
		{
			A->Destroy();
		}
		SpawnedTargets.RemoveAt(i);
	}
}

void USliceSpawnSubsystem::SetDebugForceTargetsVisible(bool bEnabled)
{
	bForceTargetsVisibleRuntime = bEnabled;

	UE_LOG(LogTemp, Warning, TEXT("SliceSpawnSubsystem: SetDebugForceTargetsVisible = %s"),
		bForceTargetsVisibleRuntime ? TEXT("true") : TEXT("false"));

	for (int32 i = SpawnedTargets.Num() - 1; i >= 0; --i)
	{
		if (!SpawnedTargets[i].IsValid())
		{
			SpawnedTargets.RemoveAt(i);
			continue;
		}
		ApplyDebugVisibilityOverride(SpawnedTargets[i].Get());
	}
}

// -------------------- Head Pose --------------------

bool USliceSpawnSubsystem::GetUserHeadTransform(FTransform& OutTransform) const
{
	FVector ViewLoc;
	FRotator ViewRot;
	if (GetFocusViewpoint(ViewLoc, ViewRot))
	{
		OutTransform = FTransform(ViewRot, ViewLoc, FVector::OneVector);
		return true;
	}

	if (const AActor* Focus = GetSpawnFocusActor())
	{
		OutTransform = Focus->GetActorTransform();
		return true;
	}

	return false;
}

FVector USliceSpawnSubsystem::GetUserHeadLocation() const
{
	FTransform T;
	if (GetUserHeadTransform(T))
	{
		return T.GetLocation();
	}
	return FVector::ZeroVector;
}

FRotator USliceSpawnSubsystem::GetUserHeadRotation() const
{
	FTransform T;
	if (GetUserHeadTransform(T))
	{
		return T.Rotator();
	}
	return FRotator::ZeroRotator;
}

// -------------------- Time / Progression --------------------

float USliceSpawnSubsystem::GetElapsedSeconds() const
{
	if (!bRunning) return 0.0f;

	if (UWorld* World = GetWorld())
	{
		const float Now = World->GetTimeSeconds();
		const float ActiveNow = bPausedForTutorial ? PauseBeginTimeSeconds : Now;
		return FMath::Max(0.0f, (ActiveNow - StartTimeSeconds) - TotalPausedSeconds);
	}
	return 0.0f;
}

bool USliceSpawnSubsystem::IsArchetypeUnlockedNow(const USliceTargetArchetype* Archetype, int32 Wave) const
{
	if (!Archetype || !Archetype->TargetClass) return false;

	const bool bWaveOk = (Wave >= Archetype->MinWave);
	const bool bTimeOk = (GetElapsedSeconds() >= FMath::Max(0.0f, Archetype->UnlockAfterSeconds));

	if (Archetype->bRequireWaveAndTime)
	{
		return bWaveOk && bTimeOk;
	}

	return bWaveOk && bTimeOk;
}

// -------------------- Tutorial Pause --------------------

void USliceSpawnSubsystem::PauseForTutorial(const USliceTargetArchetype* Archetype)
{
	if (!bRunning || bPausedForTutorial) return;
	if (!Archetype) return;

	const FName Key = Archetype->Tutorial.TutorialKey;
	if (Key.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("PauseForTutorial: Archetype has no TutorialKey, skipping pause."));
		return;
	}

	// NEW: skip all tutorial pauses (debug)
	if (ShouldSkipAllTutorials())
	{
		// Mark as "finished" so any gate logic can proceed.
		NotifyTutorialFinished(Key);
		return;
	}

	bPausedForTutorial = true;
	StopSpawnTimer();

	if (UWorld* World = GetWorld())
	{
		PauseBeginTimeSeconds = World->GetTimeSeconds();
	}

	OnTutorialRequested.Broadcast(Key, Archetype);
}

void USliceSpawnSubsystem::ResumeAfterTutorial()
{
	if (!bRunning || !bPausedForTutorial) return;

	if (UWorld* World = GetWorld())
	{
		const float Now = World->GetTimeSeconds();
		TotalPausedSeconds += FMath::Max(0.0f, Now - PauseBeginTimeSeconds);
	}

	PauseBeginTimeSeconds = 0.0f;
	bPausedForTutorial = false;

	StartSpawnTimer();
}

void USliceSpawnSubsystem::UpdateUnlocksAndMaybePause()
{
	if (!Config || !bRunning) return;

	for (const USliceTargetArchetype* Archetype : Config->TargetPool)
	{
		if (!Archetype || !Archetype->TargetClass) continue;

		const bool bUnlockedNow = IsArchetypeUnlockedNow(Archetype, CurrentWave);
		const bool bWasUnlocked = UnlockedArchetypes.Contains(Archetype);

		if (bUnlockedNow && !bWasUnlocked)
		{
			UnlockedArchetypes.Add(Archetype);
			OnArchetypeUnlocked.Broadcast(Archetype);

			if (Archetype->Tutorial.bShowOnUnlock &&
				!Archetype->Tutorial.TutorialKey.IsNone() &&
				!TutorialAlreadyShownFor.Contains(Archetype))
			{
				TutorialAlreadyShownFor.Add(Archetype);

				// NEW: if skipping tutorials, do NOT pause; just mark gate satisfied.
				if (ShouldSkipAllTutorials())
				{
					NotifyTutorialFinished(Archetype->Tutorial.TutorialKey);
					continue;
				}

				PauseForTutorial(Archetype);
				return;
			}
		}
	}
}

// -------------------- Spawn Loop --------------------

void USliceSpawnSubsystem::TickSpawn()
{
	if (!bRunning || !Config)
	{
		return;
	}

	// Gate check: if you're using start gates to block spawn, enforce here.
	if (!IsStartGateOpen())
	{
		return;
	}

	UpdateUnlocksAndMaybePause();
	if (bPausedForTutorial)
	{
		return;
	}

	if (SpawnedThisWave >= Config->TargetsPerWave)
	{
		CurrentWave++;
		SpawnedThisWave = 0;
		RecentSpawnLocations.Reset();

		UpdateUnlocksAndMaybePause();
		if (bPausedForTutorial)
		{
			return;
		}
	}

	if (SpawnOneNow())
	{
		SpawnedThisWave++;
	}
}

AActor* USliceSpawnSubsystem::GetSpawnFocusActor() const
{
	if (UWorld* World = GetWorld())
	{
		return UGameplayStatics::GetPlayerPawn(World, 0);
	}
	return nullptr;
}

bool USliceSpawnSubsystem::GetFocusViewpoint(FVector& OutLocation, FRotator& OutRotation) const
{
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0))
		{
			PC->GetPlayerViewPoint(OutLocation, OutRotation);
			return true;
		}
	}
	return false;
}

const USliceTargetArchetype* USliceSpawnSubsystem::PickArchetypeForWave(int32 Wave) const
{
	if (!Config)
	{
		return nullptr;
	}

	double TotalWeight = 0.0;

	for (const USliceTargetArchetype* Archetype : Config->TargetPool)
	{
		if (!Archetype || !Archetype->TargetClass) continue;
		if (!UnlockedArchetypes.Contains(Archetype)) continue;

		TotalWeight += FMath::Max(0.0f, Archetype->Weight);
	}

	if (TotalWeight <= 0.0)
	{
		return nullptr;
	}

	const double Pick = FMath::FRandRange(0.0, (float)TotalWeight);
	double Accum = 0.0;

	for (const USliceTargetArchetype* Archetype : Config->TargetPool)
	{
		if (!Archetype || !Archetype->TargetClass) continue;
		if (!UnlockedArchetypes.Contains(Archetype)) continue;

		Accum += FMath::Max(0.0f, Archetype->Weight);
		if (Pick <= Accum)
		{
			return Archetype;
		}
	}

	return nullptr;
}

static bool SliceSpawn_BuildObjectTypeArray(
	const USliceSpawnConfig* Config,
	TArray<TEnumAsByte<EObjectTypeQuery>>& OutObjectTypes)
{
	OutObjectTypes.Reset();

	if (!Config)
	{
		return false;
	}

	if (Config->OverlapObjectTypes.Num() > 0)
	{
		OutObjectTypes = Config->OverlapObjectTypes;
		return true;
	}

	OutObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_WorldStatic));
	OutObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_WorldDynamic));
	return true;
}

bool USliceSpawnSubsystem::IsSpawnOverlappingAnything(const FVector& Candidate, const AActor* FocusActor) const
{
	if (!Config || !Config->bRejectIfOverlaps)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const float R = FMath::Max(0.0f, Config->SpawnOverlapRadiusCm);
	if (R <= 0.0f)
	{
		return false;
	}

	TArray<TEnumAsByte<EObjectTypeQuery>> ObjTypes;
	SliceSpawn_BuildObjectTypeArray(Config, ObjTypes);

	TArray<AActor*> ActorsToIgnore;
	if (FocusActor)
	{
		ActorsToIgnore.Add(const_cast<AActor*>(FocusActor));
	}
	for (const TWeakObjectPtr<AActor>& T : SpawnedTargets)
	{
		if (T.IsValid())
		{
			ActorsToIgnore.Add(T.Get());
		}
	}

	TArray<FHitResult> Hits;
	const bool bHit = UKismetSystemLibrary::SphereTraceMultiForObjects(
		World,
		Candidate,
		Candidate,
		R,
		ObjTypes,
		false,
		ActorsToIgnore,
		Config->bDebugDrawRejectedCandidates ? EDrawDebugTrace::ForDuration : EDrawDebugTrace::None,
		Hits,
		true);

	return bHit && Hits.Num() > 0;
}

bool USliceSpawnSubsystem::WouldSpawnOccludeExistingTargets(const FVector& Candidate, const FVector& FocusLoc) const
{
	if (!Config || !Config->bRejectIfOccludesExistingTargets)
	{
		return false;
	}

	const float AngleDeg = FMath::Max(0.0f, Config->OcclusionAngleDeg);
	const float Padding = FMath::Max(0.0f, Config->OcclusionDistancePaddingCm);

	if (AngleDeg <= 0.0f)
	{
		return false;
	}

	const float CosThreshold = FMath::Cos(FMath::DegreesToRadians(AngleDeg));

	const FVector ToCand = Candidate - FocusLoc;
	const float DistCand = ToCand.Size();
	if (DistCand <= KINDA_SMALL_NUMBER)
	{
		return true;
	}

	const FVector DirCand = ToCand / DistCand;

	for (const TWeakObjectPtr<AActor>& Existing : SpawnedTargets)
	{
		if (!Existing.IsValid())
		{
			continue;
		}

		const FVector ExistingLoc = Existing->GetActorLocation();
		const FVector ToExisting = ExistingLoc - FocusLoc;
		const float DistExisting = ToExisting.Size();
		if (DistExisting <= KINDA_SMALL_NUMBER)
		{
			continue;
		}

		const FVector DirExisting = ToExisting / DistExisting;

		const float CosAngle = FVector::DotProduct(DirCand, DirExisting);
		if (CosAngle >= CosThreshold)
		{
			if (DistCand + Padding < DistExisting)
			{
				return true;
			}
		}
	}

	return false;
}

bool USliceSpawnSubsystem::SpawnOneNow()
{
	if (!Config)
	{
		return false;
	}

	const USliceTargetArchetype* Archetype = PickArchetypeForWave(CurrentWave);
	if (!Archetype || !Archetype->TargetClass)
	{
		return false;
	}

	FTransform SpawnXform;
	if (!TryFindSpawnTransform(Archetype, SpawnXform))
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	// Track spawn location immediately
	RecentSpawnLocations.Add(SpawnXform.GetLocation());
	if (RecentSpawnLocations.Num() > 16)
	{
		RecentSpawnLocations.RemoveAt(0);
	}

	// Check if we should use portals
	const bool bUsePortal = Config->bEnablePortals && 
							Archetype->Portal.bUsePortal && 
							GetPortalClassForArchetype(Archetype) != nullptr;

	if (!bUsePortal)
	{
		// Direct spawn (no portal)
		AActor* Spawned = World->SpawnActor<AActor>(Archetype->TargetClass, SpawnXform);
		if (!Spawned)
		{
			return false;
		}

		SpawnedTargets.Add(Spawned);
		ApplyDebugVisibilityOverride(Spawned);
		return true;
	}

	// Portal spawn flow
	TSubclassOf<APortalVfxActor> PortalClass = GetPortalClassForArchetype(Archetype);
	APortalVfxActor* Portal = AcquirePortal(PortalClass);

	if (!Portal)
	{
		// Fallback to direct spawn if portal acquisition failed
		AActor* Spawned = World->SpawnActor<AActor>(Archetype->TargetClass, SpawnXform);
		if (Spawned)
		{
			SpawnedTargets.Add(Spawned);
			ApplyDebugVisibilityOverride(Spawned);
		}
		return Spawned != nullptr;
	}

	// Apply portal settings from archetype
	const float DiameterCm = Archetype->Portal.PortalDiameterCm * Config->PortalDiameterGlobalScale;
	const FVector PortalOffset = Archetype->Portal.PortalSpawnOffsetCm;

	FTransform PortalXform = SpawnXform;
	PortalXform.SetLocation(SpawnXform.GetLocation() + PortalOffset);

	Portal->SetActorTransform(PortalXform);
	Portal->SetPortalDiameter(DiameterCm);
	Portal->SetActorHiddenInGame(false);
	Portal->ActivatePortal();

	// Calculate delay for enemy spawn based on portal opening
	const float OpenDuration = Portal->GetOpenDurationSeconds();
	const float SpawnAtAlpha = Archetype->Portal.SpawnAtOpenAlpha;
	const float ExtraDelay = Archetype->Portal.ExtraSpawnDelaySeconds;
	const float TotalDelay = (OpenDuration * SpawnAtAlpha) + ExtraDelay;

	// Create pending spawn entry
	FSlicePendingEnemySpawn& Pending = PendingEnemySpawns.AddDefaulted_GetRef();
	Pending.Portal = Portal;
	Pending.Archetype = Archetype;
	Pending.TargetClass = Archetype->TargetClass;
	Pending.SpawnTransform = SpawnXform;
	Pending.bPortalWasPooled = Config->bUsePortalPooling;

	// Set timer for delayed enemy spawn - use portal pointer as stable key
	FTimerDelegate TimerDelegate;
	TimerDelegate.BindUObject(this, &USliceSpawnSubsystem::FinishPendingEnemySpawn, Portal);
	World->GetTimerManager().SetTimer(Pending.TimerHandle, TimerDelegate, FMath::Max(0.01f, TotalDelay), false);

	return true;
}

bool USliceSpawnSubsystem::TryFindSpawnTransform(const USliceTargetArchetype* Archetype, FTransform& OutXform) const
{
	const AActor* FocusActor = GetSpawnFocusActor();
	if (!FocusActor || !Config || !Archetype)
	{
		return false;
	}

	float MinD = Config->MinSpawnDistance;
	float MaxD = Config->MaxSpawnDistance;
	float HalfAngleDeg = Config->ForwardConeHalfAngleDeg;
	float HeightOffset = Config->SpawnHeightOffsetCm;
	bool bRequireLOS = Config->bRequireLineOfSight;
	float ViewBias = Config->ViewCenterBias;

	if (Archetype->Placement.bOverridePlacement)
	{
		MinD = Archetype->Placement.MinSpawnDistance;
		MaxD = Archetype->Placement.MaxSpawnDistance;
		HalfAngleDeg = Archetype->Placement.ForwardConeHalfAngleDeg;
		HeightOffset = Archetype->Placement.SpawnHeightOffsetCm;
		bRequireLOS = Archetype->Placement.bRequireLineOfSight;
		ViewBias = Archetype->Placement.ViewCenterBias;
	}

	MaxD = FMath::Max(MinD, MaxD);
	const float HalfAngleRad = FMath::DegreesToRadians(HalfAngleDeg);

	FVector ViewLoc;
	FRotator ViewRot;
	const bool bHasView = GetFocusViewpoint(ViewLoc, ViewRot);

	const FVector FocusLoc = bHasView ? ViewLoc : FocusActor->GetActorLocation();
	const FVector Forward = bHasView ? ViewRot.Vector() : FocusActor->GetActorForwardVector();

	const FVector WorldUp = FVector::UpVector;
	const FVector FlatForward = FVector::VectorPlaneProject(Forward, WorldUp).GetSafeNormal();
	const FVector FlatRight = FVector::CrossProduct(WorldUp, FlatForward).GetSafeNormal();

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	float BestScore = -FLT_MAX;
	bool bFound = false;
	FTransform BestXform = FTransform::Identity;

	for (int32 Attempt = 0; Attempt < Config->MaxCandidateAttempts; Attempt++)
	{
		const float Dist = FMath::FRandRange(MinD, MaxD);
		const float Angle = FMath::FRandRange(-HalfAngleRad, HalfAngleRad);

		const FVector Dir = (FlatForward * FMath::Cos(Angle) + FlatRight * FMath::Sin(Angle)).GetSafeNormal();
		FVector Candidate = FocusLoc + Dir * Dist;

		const FVector TraceStart = Candidate + WorldUp * 200.0f;
		const FVector TraceEnd = Candidate - WorldUp * 600.0f;

		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(SliceSpawnFloorTrace), false, FocusActor);

		const bool bHit = World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_WorldStatic, Params);
		if (bHit)
		{
			Candidate = Hit.ImpactPoint;
		}
		else
		{
			Candidate.Z = FocusLoc.Z;
		}

		Candidate.Z += HeightOffset;

		if (FVector::DistSquared(Candidate, FocusLoc) < FMath::Square(MinD))
		{
			if (Config->bDebugDrawRejectedCandidates)
			{
				DrawDebugSphere(World, Candidate, 10.0f, 12, FColor::Red, false, 0.5f);
			}
			continue;
		}

		if (!IsFarEnoughFromRecentSpawns(Candidate))
		{
			if (Config->bDebugDrawRejectedCandidates)
			{
				DrawDebugSphere(World, Candidate, 10.0f, 12, FColor::Orange, false, 0.5f);
			}
			continue;
		}

		if (bRequireLOS && !HasLineOfSightToPlayer(Candidate, FocusActor))
		{
			if (Config->bDebugDrawRejectedCandidates)
			{
				DrawDebugSphere(World, Candidate, 10.0f, 12, FColor::Purple, false, 0.5f);
			}
			continue;
		}

		if (IsSpawnOverlappingAnything(Candidate, FocusActor))
		{
			if (Config->bDebugDrawRejectedCandidates)
			{
				DrawDebugSphere(World, Candidate, 10.0f, 12, FColor::Cyan, false, 0.5f);
			}
			continue;
		}

		if (WouldSpawnOccludeExistingTargets(Candidate, FocusLoc))
		{
			if (Config->bDebugDrawRejectedCandidates)
			{
				DrawDebugSphere(World, Candidate, 10.0f, 12, FColor::Blue, false, 0.5f);
			}
			continue;
		}

		const FVector ToCandidate = (Candidate - FocusLoc).GetSafeNormal();
		const float CenterDot = FVector::DotProduct(
			FlatForward,
			FVector::VectorPlaneProject(ToCandidate, WorldUp).GetSafeNormal());

		const float CenterScore = FMath::Clamp(CenterDot, 0.0f, 1.0f);
		const float Score = FMath::Lerp(FMath::FRandRange(0.0f, 1.0f), CenterScore, ViewBias);

		if (Score > BestScore)
		{
			BestScore = Score;

			const FVector ToPlayer = (FocusLoc - Candidate).GetSafeNormal();
			const FRotator FaceRot = ToPlayer.Rotation();
			BestXform = FTransform(FaceRot, Candidate, FVector::OneVector);
			bFound = true;
		}
	}

	if (!bFound)
	{
		return false;
	}

	OutXform = BestXform;

	if (Config->bDebugDrawSpawnPoints)
	{
		DrawDebugSphere(World, OutXform.GetLocation(), 12.0f, 16, FColor::Green, false, 2.0f);
	}

	return true;
}

bool USliceSpawnSubsystem::HasLineOfSightToPlayer(const FVector& SpawnLoc, const AActor* FocusActor) const
{
	if (!FocusActor)
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	FVector ViewLoc;
	FRotator ViewRot;
	const bool bHasView = GetFocusViewpoint(ViewLoc, ViewRot);
	const FVector FocusLoc = bHasView ? ViewLoc : FocusActor->GetActorLocation();

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SliceSpawnLoSTrace), false, FocusActor);

	const bool bHit = World->LineTraceSingleByChannel(
		Hit,
		SpawnLoc + FVector::UpVector * 40.0f,
		FocusLoc + FVector::UpVector * 40.0f,
		ECC_WorldStatic,
		Params);

	return !bHit;
}

bool USliceSpawnSubsystem::IsFarEnoughFromRecentSpawns(const FVector& SpawnLoc) const
{
	if (!Config)
	{
		return false;
	}

	const float MinSepSq = FMath::Square(Config->MinDistanceBetweenSpawns);
	for (const FVector& Prev : RecentSpawnLocations)
	{
		if (FVector::DistSquared(Prev, SpawnLoc) < MinSepSq)
		{
			return false;
		}
	}
	return true;
}

void USliceSpawnSubsystem::ApplyDebugVisibilityOverride(AActor* SpawnedActor) const
{
	if (!SpawnedActor || !Config)
	{
		return;
	}

	const bool bShouldForce = bForceTargetsVisibleRuntime;
	UMaterialInterface* DebugMat = Config->DebugAlwaysVisibleMaterial;

	if (!bShouldForce || !DebugMat)
	{
		return;
	}

	TArray<UMeshComponent*> Meshes;
	SpawnedActor->GetComponents<UMeshComponent>(Meshes);

	for (UMeshComponent* Mesh : Meshes)
	{
		if (!Mesh) continue;

		const int32 MatCount = Mesh->GetNumMaterials();
		for (int32 i = 0; i < MatCount; i++)
		{
			Mesh->SetMaterial(i, DebugMat);
		}
	}
}

// -------------------- Gates --------------------

bool USliceSpawnSubsystem::IsStartGateOpen() const
{
	// Runtime override wins (ExperienceDirector can force this).
	if (RuntimeDebug.bBypassStartGate || RuntimeDebug.bQuickStart)
	{
		return true;
	}

	// Keep your existing latch behavior.
	return (bGate_TutorialFinished && bGate_EnteredReality);
}

void USliceSpawnSubsystem::TryOpenTutorialGate()
{
	if (!IsStartGateOpen())
	{
		return;
	}

	// When both gates are satisfied, request the ExperienceDirector to start
	// This triggers the transition to reality and eventually starts waves
	if (ExperienceDir)
	{
		ExperienceDir->RequestStart();
	}

	// If we're paused because of tutorial, resume.
	if (bRunning && bPausedForTutorial)
	{
		ResumeAfterTutorial();
	}
}

void USliceSpawnSubsystem::NotifyTutorialFinished(FName TutorialKey)
{
	bGate_TutorialFinished = true;
	LastFinishedTutorialKey = TutorialKey;
	TryOpenTutorialGate();
}

void USliceSpawnSubsystem::NotifyExperienceEnteredReality()
{
	bGate_EnteredReality = true;

	// IMPORTANT: do NOT call ExperienceDir->RequestStart() here.
	// ExperienceDirector owns its own state machine. This subsystem only latches gates.
	TryOpenTutorialGate();
}

bool USliceSpawnSubsystem::RequestTutorialByKey(FName TutorialKey)
{
	if (!bRunning || !Config)
	{
		return false;
	}

	if (TutorialKey.IsNone())
	{
		return false;
	}

	// If skipping tutorials, treat it as immediately completed and do not pause.
	if (ShouldSkipAllTutorials())
	{
		NotifyTutorialFinished(TutorialKey);
		return true;
	}

	// Already paused? Don't stack modals.
	if (bPausedForTutorial)
	{
		return false;
	}

	bPausedForTutorial = true;
	StopSpawnTimer();

	if (UWorld* World = GetWorld())
	{
		PauseBeginTimeSeconds = World->GetTimeSeconds();
	}

	// Archetype optional here (Death tutorial etc).
	OnTutorialRequested.Broadcast(TutorialKey, nullptr);
	return true;
}

// -------------------- Portal Pooling --------------------

TSubclassOf<APortalVfxActor> USliceSpawnSubsystem::GetPortalClassForArchetype(const USliceTargetArchetype* Archetype) const
{
	if (!Config)
	{
		return nullptr;
	}

	// Use archetype override if set
	if (Archetype && Archetype->Portal.bUsePortal && Archetype->Portal.PortalClassOverride)
	{
		return Archetype->Portal.PortalClassOverride;
	}

	// Fall back to config default
	return Config->DefaultPortalClass;
}

void USliceSpawnSubsystem::PrewarmPortalPools()
{
	if (!Config || !Config->bEnablePortals || !Config->bUsePortalPooling)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const int32 PrewarmCount = FMath::Clamp(Config->PortalPoolPrewarmPerClass, 0, 32);
	if (PrewarmCount <= 0)
	{
		return;
	}

	// Gather unique portal classes from archetypes
	TSet<TSubclassOf<APortalVfxActor>> PortalClasses;

	// Always include default if set
	if (Config->DefaultPortalClass)
	{
		PortalClasses.Add(Config->DefaultPortalClass);
	}

	// Add per-archetype overrides
	for (const USliceTargetArchetype* Archetype : Config->TargetPool)
	{
		if (Archetype && Archetype->Portal.bUsePortal && Archetype->Portal.PortalClassOverride)
		{
			PortalClasses.Add(Archetype->Portal.PortalClassOverride);
		}
	}

	// Prewarm each class
	for (TSubclassOf<APortalVfxActor> PortalClass : PortalClasses)
	{
		if (!PortalClass)
		{
			continue;
		}

		FSlicePortalPool& Pool = PortalPools.FindOrAdd(PortalClass);

		for (int32 i = 0; i < PrewarmCount; ++i)
		{
			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

			APortalVfxActor* Portal = World->SpawnActor<APortalVfxActor>(PortalClass, FTransform::Identity, SpawnParams);
			if (Portal)
			{
				Portal->SetUsePooling(true);
				Portal->DeactivatePortalForPool();
				Pool.Free.Add(Portal);
			}
		}

		UE_LOG(LogTemp, Log, TEXT("SliceSpawnSubsystem: Prewarmed %d portals for class %s"),
			Pool.Free.Num(), *GetNameSafe(PortalClass));
	}
}

void USliceSpawnSubsystem::CleanupPortalPools()
{
	// Cancel any pending spawn timers first
	if (UWorld* World = GetWorld())
	{
		for (FSlicePendingEnemySpawn& Pending : PendingEnemySpawns)
		{
			World->GetTimerManager().ClearTimer(Pending.TimerHandle);
		}
	}
	PendingEnemySpawns.Reset();

	// Destroy all pooled portals
	for (auto& Pair : PortalPools)
	{
		FSlicePortalPool& Pool = Pair.Value;

		for (APortalVfxActor* Portal : Pool.Free)
		{
			if (IsValid(Portal))
			{
				Portal->Destroy();
			}
		}
		Pool.Free.Reset();

		for (APortalVfxActor* Portal : Pool.InUse)
		{
			if (IsValid(Portal))
			{
				Portal->Destroy();
			}
		}
		Pool.InUse.Reset();
	}

	PortalPools.Reset();
}

APortalVfxActor* USliceSpawnSubsystem::AcquirePortal(TSubclassOf<APortalVfxActor> PortalClass)
{
	if (!PortalClass || !Config)
	{
		return nullptr;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FSlicePortalPool& Pool = PortalPools.FindOrAdd(PortalClass);

	APortalVfxActor* Portal = nullptr;

	// Try to get from free pool
	while (Pool.Free.Num() > 0)
	{
		Portal = Pool.Free.Pop();
		if (IsValid(Portal))
		{
			break;
		}
		Portal = nullptr;
	}

	// If none available, spawn a new one (if under cap)
	if (!Portal)
	{
		const int32 TotalInPool = Pool.Free.Num() + Pool.InUse.Num();
		if (TotalInPool < Config->PortalPoolMaxPerClass)
		{
			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

			Portal = World->SpawnActor<APortalVfxActor>(PortalClass, FTransform::Identity, SpawnParams);
			if (Portal)
			{
				Portal->SetUsePooling(Config->bUsePortalPooling);
			}
		}
	}

	if (Portal)
	{
		Pool.InUse.Add(Portal);
	}

	return Portal;
}

void USliceSpawnSubsystem::ReleasePortal(APortalVfxActor* Portal, TSubclassOf<APortalVfxActor> PortalClass)
{
	if (!Portal || !PortalClass)
	{
		return;
	}

	FSlicePortalPool* Pool = PortalPools.Find(PortalClass);
	if (!Pool)
	{
		// No pool for this class, just destroy
		if (IsValid(Portal))
		{
			Portal->Destroy();
		}
		return;
	}

	// Remove from InUse
	Pool->InUse.Remove(Portal);

	if (!IsValid(Portal))
	{
		return;
	}

	// Check pool cap
	if (Config && (Pool->Free.Num() + Pool->InUse.Num()) < Config->PortalPoolMaxPerClass)
	{
		Portal->DeactivatePortalForPool();
		Pool->Free.Add(Portal);
	}
	else
	{
		Portal->Destroy();
	}
}

void USliceSpawnSubsystem::FinishPendingEnemySpawn(APortalVfxActor* Portal)
{
	// Find the pending spawn entry by portal pointer
	int32 FoundIndex = INDEX_NONE;
	for (int32 i = 0; i < PendingEnemySpawns.Num(); ++i)
	{
		if (PendingEnemySpawns[i].Portal.Get() == Portal)
		{
			FoundIndex = i;
			break;
		}
	}

	if (FoundIndex == INDEX_NONE)
	{
		UE_LOG(LogTemp, Warning, TEXT("FinishPendingEnemySpawn: Could not find pending entry for portal %s"), *GetNameSafe(Portal));
		return;
	}

	FSlicePendingEnemySpawn Pending = PendingEnemySpawns[FoundIndex];
	PendingEnemySpawns.RemoveAt(FoundIndex);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Spawn the actual enemy
	AActor* Spawned = World->SpawnActor<AActor>(Pending.TargetClass, Pending.SpawnTransform);
	if (Spawned)
	{
		SpawnedTargets.Add(Spawned);
		ApplyDebugVisibilityOverride(Spawned);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("FinishPendingEnemySpawn: Failed to spawn actor of class %s"), *GetNameSafe(Pending.TargetClass));
	}

	// Portal handles its own lifecycle via FinishAndDestroyOrPool
	// It will auto-return to pool or destroy itself when its animation completes
}
