#include "SliceHUD.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"

#include "SliceSpawnSubsystem.h"
#include "SliceTargetArchetype.h"
#include "SliceTutorialModalIsdkActor.h"
#include "HealthComponent.h"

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

	// Your delegate signature matches: OnDied(AActor* DeadActor)
	Health->OnDied.AddDynamic(this, &ASliceHUD::HandlePlayerDied);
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

void ASliceHUD::HandleTutorialRequested(FName TutorialKey, const USliceTargetArchetype* Archetype)
{
	if (!IsValid(ActiveModal) || !SpawnSubsystem)
	{
		return;
	}

	// ✅ Important fix:
	// Pass the archetype through when you have one (unlock tutorials),
	// but Death tutorial comes through as nullptr and that's fine.
	ActiveModal->PlayTutorial(TutorialKey, Archetype, SpawnSubsystem);
}

void ASliceHUD::HandlePlayerDied(AActor* DeadActor)
{
	if (!SpawnSubsystem)
	{
		return;
	}

	// ✅ This triggers the same DataTable-driven modal system.
	const bool bRequested = SpawnSubsystem->RequestTutorialByKey(DeathTutorialKey);

	UE_LOG(LogTemp, Log, TEXT("SliceHUD: Death tutorial requested (%s) for %s"),
		bRequested ? TEXT("true") : TEXT("false"),
		DeadActor ? *DeadActor->GetName() : TEXT("null"));
}

void ASliceHUD::DestroyActiveModal()
{
	if (ActiveModal)
	{
		ActiveModal->Destroy();
		ActiveModal = nullptr;
	}
}
