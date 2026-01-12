#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ThreatHUDWidget.generated.h"

class UImage;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS()
class METAISDKSAMPLE_API UThreatHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Call from PlayerController (or wherever) to update the ring parameters.
	UFUNCTION(BlueprintCallable, Category = "Threat UI")
	void SetThreatParams(
		const FVector4& InThreat0,
		const FVector4& InThreat1,
		float Intensity01,
		float Urgency01,
		float Omni01,
		float OmniScale01
	);

protected:
	virtual void NativeConstruct() override;

private:
	// ----- UMG -----
	// This Image must exist in your widget blueprint and be named exactly "ThreatRingImage"
	// (or change the meta BindWidget name).
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ThreatRingImage = nullptr;

	// Optional: if you want to assign the material from C++ instead of the widget designer.
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	TObjectPtr<UMaterialInterface> ThreatRingMaterial = nullptr;

	// ----- Runtime -----
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ThreatRingMID = nullptr;

	// Cached values (useful if SetThreatParams is called before NativeConstruct completes)
	FVector4 CachedThreat0 = FVector4(0.f, 1.f, 20.f, 0.f);
	FVector4 CachedThreat1 = FVector4(0.f, 1.f, 20.f, 0.f);
	float CachedIntensity01 = 0.f;
	float CachedUrgency01 = 0.f;
	float CachedOmni01 = 0.f;
	float CachedOmniScale01 = 1.f;

	void EnsureMID();
	void ApplyToMID();
};
