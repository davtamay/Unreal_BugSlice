// ThreatHUDWidget.h
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ThreatHUDWidget.generated.h"

class UImage;
class UMaterialInstanceDynamic;

UCLASS()
class METAISDKSAMPLE_API UThreatHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	// Call this from player/subsystem
	UFUNCTION(BlueprintCallable)
	void SetThreatRing(const FVector2D& ThreatDir, float Intensity, float ConeHalfAngleDeg);

protected:
	// BindWidget is native metadata; ThreatRingImage is your widget variable name in UMG
	UPROPERTY(meta = (BindWidget))
	UImage* ThreatRingImage = nullptr;

private:
	UPROPERTY(Transient)
	UMaterialInstanceDynamic* ThreatRingMID = nullptr;
};
