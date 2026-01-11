// ThreatHUDWidget.cpp
#include "ThreatHUDWidget.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"

void UThreatHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (!ThreatRingImage)
	{
		return;
	}

	// This creates a MID from the brush material and assigns it back to the Image internally.
	ThreatRingMID = ThreatRingImage->GetDynamicMaterial();
}

void UThreatHUDWidget::SetThreatRing(const FVector2D& ThreatDir, float Intensity, float ConeHalfAngleDeg)
{
	if (!ThreatRingMID)
	{
		return;
	}

	// ThreatDir packed in RG (R=X, G=Y)
	const FLinearColor ThreatDirPacked(ThreatDir.X, ThreatDir.Y, 0.0f, 0.0f);

	ThreatRingMID->SetVectorParameterValue(TEXT("ThreatDir"), ThreatDirPacked);
	ThreatRingMID->SetScalarParameterValue(TEXT("Intensity"), FMath::Clamp(Intensity, 0.0f, 1.0f));
	ThreatRingMID->SetScalarParameterValue(TEXT("ConeHalfAngleDeg"), FMath::Max(0.0f, ConeHalfAngleDeg));
}
