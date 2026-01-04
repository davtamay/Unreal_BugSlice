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
#include <SliceHUD.h>

void USliceSpawnSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void USliceSpawnSubsystem::Deinitialize()
{
	StopWaves(true);
	Super::Deinitialize();
}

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

	bForceTargetsVisibleRuntime = Config->bDebugForceTargetsVisible;

	UnlockedArchetypes.Reset();
	TutorialAlreadyShownFor.Reset();

	StartTimeSeconds = 0.0f;
	TotalPausedSeconds = 0.0f;
	PauseBeginTimeSeconds = 0.0f;
	bPausedForTutorial = false;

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

	if (bDestroySpawnedTargets)
	{
		DestroyAllSpawnedTargets();
	}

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

	// Default: either condition can unlock it (but time is usually what you’ll use).
	return bWaveOk && bTimeOk;
}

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

	//if (UWorld* World = GetWorld())
	//{
	//	if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0))
	//	{
	//		if (ASliceHUD* SliceHUD = PC->GetHUD<ASliceHUD>())
	//		{
	//			SliceHUD->ActiveModal->PlayTutorial(Key, nullptr, nullptr);
	//		}
	//	}
	//}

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

	// Unlock check happens even if we’re paused, but we only PAUSE once per archetype.
	for (const USliceTargetArchetype* Archetype : Config->TargetPool)
	{
		if (!Archetype || !Archetype->TargetClass) continue;

		const bool bUnlockedNow = IsArchetypeUnlockedNow(Archetype, CurrentWave);
		const bool bWasUnlocked = UnlockedArchetypes.Contains(Archetype);

		if (bUnlockedNow && !bWasUnlocked)
		{
			UnlockedArchetypes.Add(Archetype);
			OnArchetypeUnlocked.Broadcast(Archetype);

			// If this archetype wants a tutorial on unlock, pause waves now.
			if (Archetype->Tutorial.bShowOnUnlock &&
				!Archetype->Tutorial.TutorialKey.IsNone() &&
				!TutorialAlreadyShownFor.Contains(Archetype))
			{
				TutorialAlreadyShownFor.Add(Archetype);
				PauseForTutorial(Archetype);
				return; // stop at first tutorial; resume later
			}
		}
	}
}

void USliceSpawnSubsystem::TickSpawn()
{
	if (!bRunning || !Config)
	{
		return;
	}

	// Progression check every tick of the spawn loop (cheap).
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

		// Wave changed => may unlock wave-gated stuff.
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

		// NEW: must be unlocked to be eligible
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

	AActor* Spawned = World->SpawnActor<AActor>(Archetype->TargetClass, SpawnXform);
	if (!Spawned)
	{
		return false;
	}

	RecentSpawnLocations.Add(SpawnXform.GetLocation());
	if (RecentSpawnLocations.Num() > 16)
	{
		RecentSpawnLocations.RemoveAt(0);
	}

	SpawnedTargets.Add(Spawned);
	ApplyDebugVisibilityOverride(Spawned);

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

void USliceSpawnSubsystem::NotifyTutorialFinished(FName TutorialKey)
{
	bGate_TutorialFinished = true;
	TryOpenTutorialGate();

}

void USliceSpawnSubsystem::NotifyExperienceEnteredReality()
{
	bGate_EnteredReality = true;


	if(bGate_TutorialFinished)
	{
		ExperienceDir->RequestStart();
	}
	else
	{
		return;
	}

	TryOpenTutorialGate();

}

void USliceSpawnSubsystem::TryOpenTutorialGate()
{
	// Only open once both latches are satisfied
	if (!bGate_TutorialFinished || !bGate_EnteredReality)
	{
		return;
	}

		//ExperienceDir->RequestStart();
		ResumeAfterTutorial();
	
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

	// Archetype is optional here (Death tutorial has no archetype).
	OnTutorialRequested.Broadcast(TutorialKey, nullptr);
	return true;
}
