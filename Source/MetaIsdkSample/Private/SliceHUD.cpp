#include "SliceHUD.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "SliceSpawnSubsystem.h"
#include "SliceTargetArchetype.h"
#include "SliceTutorialModalIsdkActor.h"
#include "HealthComponent.h"

#include "SlicePlayerController.h"

ASliceHUD::ASliceHUD()
{
	// No ticking needed anymore (threat UI is in PlayerController)
	PrimaryActorTick.bCanEverTick = false;
}

void ASliceHUD::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		SpawnSubsystem = World->GetSubsystem<USliceSpawnSubsystem>();
	}

	if (SpawnSubsystem)
	{
		SpawnSubsystem->OnTutorialRequested.AddDynamic(this, &ASliceHUD::HandleTutorialRequested);
	}

	BindToHealthComponent();
}

void ASliceHUD::SetTutorialAnchorComponent(USceneComponent* InAnchor)
{
	TutorialAnchor = InAnchor;
}

void ASliceHUD::RegisterTutorialModal(ASliceTutorialModalIsdkActor* Modal)
{
	if (!Modal)
	{
		return;
	}

	ActiveModal = Modal;
}

void ASliceHUD::DestroyActiveModal()
{
	if (ActiveModal)
	{
		ActiveModal->Destroy();
		ActiveModal = nullptr;
	}
}

void ASliceHUD::HandleTutorialRequested(FName TutorialKey, const USliceTargetArchetype* Archetype)
{
	if (!IsValid(ActiveModal) || !SpawnSubsystem)
	{
		return;
	}

	ActiveModal->PlayTutorial(TutorialKey, Archetype, SpawnSubsystem);
}

void ASliceHUD::HandlePlayerDied(AActor* DeadActor)
{
	if (!SpawnSubsystem)
	{
		return;
	}

	const bool bRequested = SpawnSubsystem->RequestTutorialByKey(DeathTutorialKey);

	UE_LOG(LogTemp, Log, TEXT("SliceHUD: Death tutorial requested (%s) for %s"),
		bRequested ? TEXT("true") : TEXT("false"),
		DeadActor ? *DeadActor->GetName() : TEXT("null"));
}

void ASliceHUD::BindToHealthComponent()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
	if (!Pawn)
	{
		UE_LOG(LogTemp, Warning, TEXT("SliceHUD: PlayerPawn not found; cannot bind HealthComponent."));
		return;
	}

	UHealthComponent* Health = Pawn->FindComponentByClass<UHealthComponent>();
	if (!Health)
	{
		UE_LOG(LogTemp, Warning, TEXT("SliceHUD: UHealthComponent not found on player pawn."));
		return;
	}

	Health->OnDied.AddDynamic(this, &ASliceHUD::HandlePlayerDied);
}

void ASliceHUD::SetThreatRing(const FVector2D& ThreatDir, float Intensity, float ConeHalfAngleDeg)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
	ASlicePlayerController* SlicePC = Cast<ASlicePlayerController>(PC);
	if (!SlicePC)
	{
		// If you forgot to set your GameMode PlayerControllerClass, you'll land here.
		UE_LOG(LogTemp, Verbose, TEXT("SliceHUD: PlayerController is not ASlicePlayerController (cannot forward threat ring)."));
		return;
	}

	SlicePC->SetThreatRing(ThreatDir, Intensity, ConeHalfAngleDeg);
}
