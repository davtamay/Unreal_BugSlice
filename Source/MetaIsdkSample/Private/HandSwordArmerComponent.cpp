#include "HandSwordArmerComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Components/SkinnedMeshComponent.h"
#include "TimerManager.h"

#include "SwordBladeTracerComponent.h"
#include "Components/WidgetComponent.h"
#include "SwordStatusWidget.h"

UHandSwordArmerComponent::UHandSwordArmerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UHandSwordArmerComponent::BeginPlay()
{
	Super::BeginPlay();
	ResolveReferencesNextTick();
}

void UHandSwordArmerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelPendingArm();
	CachedWidgetComp = nullptr;
	CachedSwordWidget = nullptr;

	Super::EndPlay(EndPlayReason);
}

void UHandSwordArmerComponent::ResolveReferencesNextTick()
{
	if (!GetWorld()) return;

	GetWorld()->GetTimerManager().SetTimerForNextTick([this]()
		{
			if (!ResolveReferencesNow())
			{
				UE_LOG(LogTemp, Error, TEXT("[SwordArmer %s] Failed to resolve references. HandSide=%s"),
					*GetName(),
					HandSide == EHandSide::Right ? TEXT("Right") : TEXT("Left"));
				return;
			}

			BindPoseIfNeeded();

			if (bKeepActorAlive && SwordActorClass && !SwordActor)
			{
				FActorSpawnParameters Params;
				Params.Owner = GetOwner();
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

				const FVector SpawnLoc = HandMesh->GetComponentLocation() + FVector(0, 0, 50);
				const FRotator SpawnRot = HandMesh->GetComponentRotation();

				SwordActor = GetWorld()->SpawnActor<AActor>(SwordActorClass, SpawnLoc, SpawnRot, Params);
				if (SwordActor)
				{
					SwordActor->SetActorHiddenInGame(true);
					SwordActor->SetActorTickEnabled(false);

					SetBladeTracingEnabled(false);

					CacheSwordWidget();
					InitializeSwordWidget();
				}
			}
		});
}

bool UHandSwordArmerComponent::ResolveReferencesNow()
{
	AActor* Owner = GetOwner();
	if (!Owner) return false;

	if (!PoseDetector)
	{
		TArray<UHandPoseDetectorComponent*> Dets;
		Owner->GetComponents<UHandPoseDetectorComponent>(Dets);
		for (UHandPoseDetectorComponent* D : Dets)
		{
			if (D && D->HandSide == HandSide)
			{
				PoseDetector = D;
				break;
			}
		}
	}

	if (!HandMesh && PoseDetector && PoseDetector->HandMesh)
	{
		HandMesh = PoseDetector->HandMesh;
	}

	const bool bOk = (PoseDetector != nullptr) && (HandMesh != nullptr) && (SwordActorClass != nullptr || bKeepActorAlive);

	UE_LOG(LogTemp, Log, TEXT("[SwordArmer %s] HandSide=%s PoseDetector=%s HandMesh=%s SwordClass=%s"),
		*GetName(),
		HandSide == EHandSide::Right ? TEXT("Right") : TEXT("Left"),
		PoseDetector ? *PoseDetector->GetName() : TEXT("NULL"),
		HandMesh ? *HandMesh->GetName() : TEXT("NULL"),
		SwordActorClass ? *SwordActorClass->GetName() : TEXT("NULL"));

	return bOk;
}

void UHandSwordArmerComponent::BindPoseIfNeeded()
{
	if (bBoundPose || !PoseDetector) return;

	PoseDetector->OnPoseStateChanged.AddDynamic(this, &UHandSwordArmerComponent::OnPoseChanged);
	bBoundPose = true;
}

void UHandSwordArmerComponent::OnPoseChanged(EHandPoseState NewState)
{
	if (NewState == EHandPoseState::Open)
	{
		CancelPendingArm();
		DisarmSwordNow();
		return;
	}

	if (NewState == EHandPoseState::Fist)
	{
		RequestArm();
	}
}

void UHandSwordArmerComponent::RequestArm()
{
	if (bArmed) return;
	if (!GetWorld() || !HandMesh || !PoseDetector) return;
	if (!SwordActor && !SwordActorClass) return;

	CancelPendingArm();

	const float Debounce = FMath::Max(0.0f, ArmDebounceSeconds);
	if (Debounce <= 0.0f)
	{
		ArmSwordNow();
		return;
	}

	GetWorld()->GetTimerManager().SetTimer(
		ArmDebounceHandle,
		this,
		&UHandSwordArmerComponent::ArmSwordNow,
		Debounce,
		false);
}

void UHandSwordArmerComponent::CancelPendingArm()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ArmDebounceHandle);
	}
}

FName UHandSwordArmerComponent::ResolveAttachName() const
{
	if (!HandMesh) return NAME_None;

	if (!SocketName.IsNone() && HandMesh->DoesSocketExist(SocketName))
	{
		return SocketName;
	}
	return BoneNameFallback;
}

USwordBladeTracerComponent* UHandSwordArmerComponent::GetBladeTracer() const
{
	return SwordActor ? SwordActor->FindComponentByClass<USwordBladeTracerComponent>() : nullptr;
}

void UHandSwordArmerComponent::SetBladeTracingEnabled(bool bEnabled) const
{
	if (USwordBladeTracerComponent* Tracer = GetBladeTracer())
	{
		Tracer->SetTracingEnabled(bEnabled);
	}
}

void UHandSwordArmerComponent::ArmSwordNow()
{
	if (bArmed) return;
	if (!GetWorld() || !HandMesh) return;
	if (!SwordActor && !SwordActorClass) return;

	if (!SwordActor)
	{
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		const FVector SpawnLoc = HandMesh->GetComponentLocation() + FVector(0, 0, 50);
		const FRotator SpawnRot = HandMesh->GetComponentRotation();

		SwordActor = GetWorld()->SpawnActor<AActor>(SwordActorClass, SpawnLoc, SpawnRot, Params);
		if (!SwordActor) return;

		SetBladeTracingEnabled(false);

		CacheSwordWidget();
		InitializeSwordWidget();
	}

	const FName AttachName = ResolveAttachName();

	SwordActor->AttachToComponent(
		HandMesh,
		FAttachmentTransformRules::SnapToTargetNotIncludingScale,
		AttachName);

	SwordActor->SetActorRelativeTransform(LocalOffset);
	SwordActor->SetActorHiddenInGame(false);
	SwordActor->SetActorTickEnabled(true);

	bArmed = true;

	SetBladeTracingEnabled(true);
}

void UHandSwordArmerComponent::DisarmSwordNow()
{
	if (!bArmed && !SwordActor) return;

	bArmed = false;

	if (!SwordActor) return;

	SetBladeTracingEnabled(false);

	SwordActor->SetActorHiddenInGame(true);
	SwordActor->SetActorTickEnabled(false);

	if (!bKeepActorAlive)
	{
		SwordActor->Destroy();
		SwordActor = nullptr;
		CachedWidgetComp = nullptr;
		CachedSwordWidget = nullptr;
	}
}

void UHandSwordArmerComponent::CacheSwordWidget()
{
	CachedWidgetComp = nullptr;
	CachedSwordWidget = nullptr;

	if (!SwordActor) return;

	TArray<UWidgetComponent*> WidgetComps;
	SwordActor->GetComponents<UWidgetComponent>(WidgetComps);
	if (WidgetComps.Num() == 0) return;

	if (!SwordWidgetComponentName.IsNone())
	{
		for (UWidgetComponent* WC : WidgetComps)
		{
			if (WC && WC->GetFName() == SwordWidgetComponentName)
			{
				CachedWidgetComp = WC;
				break;
			}
		}
	}

	if (!CachedWidgetComp)
	{
		CachedWidgetComp = WidgetComps[0];
	}

	if (!CachedWidgetComp) return;

	CachedSwordWidget = Cast<USwordStatusWidget>(CachedWidgetComp->GetUserWidgetObject());
}

void UHandSwordArmerComponent::InitializeSwordWidget()
{
	if (!CachedSwordWidget)
	{
		return;
	}

	// Provide the data source (owner pawn) + which hand this sword is on.
	CachedSwordWidget->InitializeForOwner(GetOwner(), HandSide);

	// If using manually redraw widgets, you can request redraw here.
	if (CachedWidgetComp)
	{
		CachedWidgetComp->RequestRedraw();
	}
}
