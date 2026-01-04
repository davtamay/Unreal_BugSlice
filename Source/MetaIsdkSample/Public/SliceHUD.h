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
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable, Category = "Tutorial")
	void SetTutorialAnchorComponent(USceneComponent* InAnchor);

	UFUNCTION(BlueprintCallable, Category = "Tutorial")
	void RegisterTutorialModal(ASliceTutorialModalIsdkActor* Modal);

	UFUNCTION(BlueprintCallable, Category = "Tutorial")
	void DestroyActiveModal();

	UPROPERTY(Transient)
	TObjectPtr<ASliceTutorialModalIsdkActor> ActiveModal = nullptr;

protected:
	// If you already set this elsewhere, keep it. Otherwise assign via RegisterTutorialModal().
	// Optional anchor (you already had this)
	TWeakObjectPtr<USceneComponent> TutorialAnchor;

	// Spawn subsystem
	UPROPERTY(Transient)
	TObjectPtr<USliceSpawnSubsystem> SpawnSubsystem = nullptr;

	// ✅ New: which key to play when player dies
	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	FName DeathTutorialKey = TEXT("Death");

private:
	// ✅ Hook the spawner tutorial event → play modal
	UFUNCTION()
	void HandleTutorialRequested(FName TutorialKey, const USliceTargetArchetype* Archetype);

	// ✅ Hook health death event → request tutorial key
	UFUNCTION()
	void HandlePlayerDied(AActor* DeadActor);

	void BindToHealthComponent();
};
