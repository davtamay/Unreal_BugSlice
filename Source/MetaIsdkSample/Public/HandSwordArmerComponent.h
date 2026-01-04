#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HandPoseDetectorComponent.h"
#include "HandSwordArmerComponent.generated.h"

class USkinnedMeshComponent;
class USwordBladeTracerComponent;
class UWidgetComponent;
class USwordStatusWidget;

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class METAISDKSAMPLE_API UHandSwordArmerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHandSwordArmerComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Setup")
	EHandSide HandSide = EHandSide::Right;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Setup")
	TObjectPtr<UHandPoseDetectorComponent> PoseDetector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Setup")
	TObjectPtr<USkinnedMeshComponent> HandMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Setup")
	TSubclassOf<AActor> SwordActorClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Attach")
	FName SocketName = TEXT("S_SwordAnchor");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Attach")
	FName BoneNameFallback = TEXT("XRHand_Palm");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Attach")
	FTransform LocalOffset = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Tuning", meta = (ClampMin = "0.0", ClampMax = "0.25"))
	float ArmDebounceSeconds = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|Tuning")
	bool bKeepActorAlive = true;

	// If set, prefer this widget component by name; otherwise first WidgetComponent found.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sword|UI")
	FName SwordWidgetComponentName = TEXT("HealthWidget");

	UPROPERTY(BlueprintReadOnly, Category = "Sword|Runtime")
	TObjectPtr<AActor> SwordActor;

	UFUNCTION(BlueprintCallable, Category = "Sword")
	bool IsArmed() const { return bArmed; }

private:
	bool bArmed = false;
	bool bBoundPose = false;

	FTimerHandle ArmDebounceHandle;

	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> CachedWidgetComp = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USwordStatusWidget> CachedSwordWidget = nullptr;

	void ResolveReferencesNextTick();
	bool ResolveReferencesNow();
	void BindPoseIfNeeded();

	UFUNCTION()
	void OnPoseChanged(EHandPoseState NewState);

	void RequestArm();
	void CancelPendingArm();
	void ArmSwordNow();
	void DisarmSwordNow();

	FName ResolveAttachName() const;

	USwordBladeTracerComponent* GetBladeTracer() const;
	void SetBladeTracingEnabled(bool bEnabled) const;

	void CacheSwordWidget();
	void InitializeSwordWidget();
};
