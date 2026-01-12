#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SliceHUD.generated.h"

class USceneComponent;
class USliceSpawnSubsystem;
class USliceTargetArchetype;
class ASliceTutorialModalIsdkActor;
class UHealthComponent;

UCLASS()
class METAISDKSAMPLE_API ASliceHUD : public AHUD
{
	GENERATED_BODY()

public:
	ASliceHUD();                 // <-- defined in .cpp
	virtual void BeginPlay() override;

	// -------------------------
	// Tutorial API
	// -------------------------
	UFUNCTION(BlueprintCallable, Category = "Tutorial")
	void SetTutorialAnchorComponent(USceneComponent* InAnchor);

	UFUNCTION(BlueprintCallable, Category = "Tutorial")
	void RegisterTutorialModal(ASliceTutorialModalIsdkActor* Modal);

	UFUNCTION(BlueprintCallable, Category = "Tutorial")
	void DestroyActiveModal();

	UPROPERTY(Transient)
	TObjectPtr<ASliceTutorialModalIsdkActor> ActiveModal = nullptr;

protected:
	TWeakObjectPtr<USceneComponent> TutorialAnchor;

	UPROPERTY(Transient)
	TObjectPtr<USliceSpawnSubsystem> SpawnSubsystem = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	FName DeathTutorialKey = TEXT("Death");

private:
	UFUNCTION()
	void HandleTutorialRequested(FName TutorialKey, const USliceTargetArchetype* Archetype);

	UFUNCTION()
	void HandlePlayerDied(AActor* DeadActor);

	void BindToHealthComponent();
};
