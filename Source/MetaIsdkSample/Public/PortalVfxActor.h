#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PortalVfxActor.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UNiagaraSystem;

UCLASS()
class METAISDKSAMPLE_API APortalVfxActor : public AActor
{
	GENERATED_BODY()

public:
	APortalVfxActor();

	UFUNCTION(BlueprintCallable, Category = "Portal")
	void ActivatePortal();

	UFUNCTION(BlueprintCallable, Category = "Portal")
	void SnapCloseNow();

	UFUNCTION(BlueprintCallable, Category = "Portal")
	void SetPortalDiameter(float InDiameterCm);

	// Called by pooling system BEFORE use to ensure we don't Destroy().
	void SetUsePooling(bool bInUsePooling) { bUsePooling = bInUsePooling; }

	// Called by pool when releasing this portal back to pool.
	UFUNCTION(BlueprintCallable, Category = "Portal|Pool")
	void DeactivatePortalForPool();

	// Used by spawner to schedule the enemy spawn moment.
	UFUNCTION(BlueprintPure, Category = "Portal|Timing")
	float GetOpenDurationSeconds() const { return OpenDuration; }

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void EnsureMID();
	void ApplyParams(float Intensity, float Collapse);
	void ResetVisualState();
	void FinishAndDestroyOrPool();

	static float Smooth01(float T);
	static float EaseOutCubic(float T);
	static float EaseInCubic(float T);

private:
	UPROPERTY(VisibleAnywhere, Category = "Portal")
	USceneComponent* Root;

	UPROPERTY(VisibleAnywhere, Category = "Portal")
	UStaticMeshComponent* PortalMesh;

	UPROPERTY(VisibleAnywhere, Category = "Portal")
	UNiagaraComponent* RimNiagara;

	// Material
	UPROPERTY(EditAnywhere, Category = "Portal|Material")
	UMaterialInterface* PortalMaterial;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* PortalMID;

	UPROPERTY(EditDefaultsOnly, Category = "Portal|Material")
	FName ParamIntensity = TEXT("PortalIntensity");

	UPROPERTY(EditDefaultsOnly, Category = "Portal|Material")
	FName ParamCollapse = TEXT("PortalCollapse");

	// Niagara
	UPROPERTY(EditAnywhere, Category = "Portal|Niagara")
	UNiagaraSystem* RimSystem = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Portal|Niagara")
	FName NiagaraParamIntensity = TEXT("User.Intensity");

	UPROPERTY(EditDefaultsOnly, Category = "Portal|Niagara")
	FName NiagaraParamBurstCount = TEXT("User.BurstCount");

	// Timing / feel (seconds)
	UPROPERTY(EditAnywhere, Category = "Portal|Timing")
	bool bAutoActivate = true;

	UPROPERTY(EditAnywhere, Category = "Portal|Timing", meta = (ClampMin = "0.01"))
	float OpenDuration = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Portal|Timing", meta = (ClampMin = "0.01"))
	float HoldOpenDuration = 0.20f;

	UPROPERTY(EditAnywhere, Category = "Portal|Timing", meta = (ClampMin = "0.01"))
	float CloseDuration = 0.15f;

	// Intensity shaping
	UPROPERTY(EditAnywhere, Category = "Portal|Look", meta = (ClampMin = "0.0"))
	float IntensityStart = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Portal|Look", meta = (ClampMin = "0.0"))
	float IntensityOpenPeak = 5.0f;

	UPROPERTY(EditAnywhere, Category = "Portal|Look", meta = (ClampMin = "0.0"))
	float IntensityHold = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Portal|Look", meta = (ClampMin = "0.0"))
	float IntensitySnapPeak = 7.5f;

	UPROPERTY(EditAnywhere, Category = "Portal|Look", meta = (ClampMin = "0.0"))
	float IntensityEnd = 0.0f;

	// Runtime state
	bool bActive = false;
	bool bForcedSnap = false;
	float Age = 0.0f;
	float TotalLifetime = 0.0f;

	// Pool behavior
	bool bUsePooling = false;
};
