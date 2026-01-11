#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SlicePlayerController.generated.h"

class USceneComponent;
class USliceStereoLayerComponent;
class UWidgetComponent;
class UTextureRenderTarget2D;
class UTexture2D;

class UThreatHUDWidget;

UCLASS()
class METAISDKSAMPLE_API ASlicePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASlicePlayerController();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Threat UI")
	void SetThreatRing(const FVector2D& ThreatDir, float Intensity, float ConeHalfAngleDeg);

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	FVector2D WidgetOffset = FVector2D(0.f, 0.f);


protected:
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	TSubclassOf<UThreatHUDWidget> ThreatWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	FIntPoint ThreatRTSize = FIntPoint(1024, 1024);

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	FVector2D LayerQuadSize = FVector2D(250.f, 250.f);

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	float LayerDistanceCm = 50.f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	int32 LayerPriority = 999;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	bool bThreatUIEnabled = true;

	// Your old copy path is unused right now, but leaving it in case you want to revisit it.
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	float TextureCopyHz = 30.0f;

	// -------------------------
	// Optional Optimization
	// -------------------------
	// When false (default): behavior stays exactly like your working version (immediate RequestRedraw).
	// When true: SetThreatRing just stores the latest values and Tick redraws at a capped rate.
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Optimization")
	bool bUseRedrawThrottle = false;

	// Redraw cap when throttle is enabled. 10–30 is plenty for a ring.
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Optimization", meta = (ClampMin = "1.0", ClampMax = "90.0"))
	float MaxRedrawHz = 30.0f;

	// -------------------------
	// Preview
	// -------------------------
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview")
	bool bPreviewThreatRing = false;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PreviewIntensity = 0.75f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview", meta = (ClampMin = "1.0", ClampMax = "90.0"))
	float PreviewConeHalfAngleDeg = 20.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview", meta = (ClampMin = "0.0"))
	float PreviewSpinSpeedDegPerSec = 60.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview", meta = (ClampMin = "0.0"))
	float PreviewPulseSpeedHz = 0.8f;

private:
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> SceneRoot = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> ThreatWidgetComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USliceStereoLayerComponent> ThreatStereoLayer = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UThreatHUDWidget> ThreatWidget = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> ThreatRenderTarget = nullptr;

	// Old path (unused currently)
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> ThreatStereoTexture = nullptr;

	float PreviewAngleDeg = 0.0f;
	float PreviewTime = 0.0f;
	float CopyAccumulator = 0.0f;

	// Throttle state (only used when bUseRedrawThrottle is true)
	bool bPendingThreatUpdate = false;
	FVector2D PendingThreatDir = FVector2D(0.0f, 1.0f);
	float PendingIntensity = 0.0f;
	float PendingConeHalfAngleDeg = 20.0f;
	float RedrawAccumulator = 0.0f;

	void CreateThreatUIIfNeeded();

	// Old path (unused currently)
	void EnsureRenderTarget();

	// Helpers
	void ApplyThreatToWidgetAndRedraw(const FVector2D& ThreatDir, float Intensity, float ConeHalfAngleDeg);
};
