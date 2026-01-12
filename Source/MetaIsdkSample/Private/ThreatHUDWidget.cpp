#include "ThreatHUDWidget.h"

#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

void UThreatHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	EnsureMID();
	ApplyToMID();
}

void UThreatHUDWidget::SetThreatParams(
	const FVector4& InThreat0,
	const FVector4& InThreat1,
	float Intensity01,
	float Urgency01,
	float Omni01,
	float OmniScale01
)
{
	CachedThreat0 = InThreat0;
	CachedThreat1 = InThreat1;
	CachedIntensity01 = FMath::Clamp(Intensity01, 0.f, 1.f);
	CachedUrgency01 = FMath::Clamp(Urgency01, 0.f, 1.f);
	CachedOmni01 = FMath::Clamp(Omni01, 0.f, 1.f);
	CachedOmniScale01 = FMath::Max(0.f, OmniScale01);

	EnsureMID();
	ApplyToMID();
}

void UThreatHUDWidget::EnsureMID()
{
	if (ThreatRingMID)
	{
		return;
	}

	if (!ThreatRingImage)
	{
		return;
	}

	UMaterialInterface* BaseMat = nullptr;

	// Prefer explicit material assigned in C++
	if (ThreatRingMaterial)
	{
		BaseMat = ThreatRingMaterial;
	}
	else
	{
		// Otherwise, try to pull it from the Image's current brush resource
		UObject* ResObj = ThreatRingImage->GetBrush().GetResourceObject();
		BaseMat = Cast<UMaterialInterface>(ResObj);
	}

	if (!BaseMat)
	{
		return;
	}

	ThreatRingMID = UMaterialInstanceDynamic::Create(BaseMat, this);
	if (!ThreatRingMID)
	{
		return;
	}

	ThreatRingImage->SetBrushFromMaterial(ThreatRingMID);
}

void UThreatHUDWidget::ApplyToMID()
{
	if (!ThreatRingMID)
	{
		UE_LOG(LogTemp, Warning, TEXT("ThreatHUDWidget: ApplyToMID - No MID!"));
		return;
	}

	// Debug log the values being applied
	UE_LOG(LogTemp, Log, TEXT("ThreatHUDWidget: ApplyToMID - T0=(%.2f,%.2f,%.1f,%.2f) T1=(%.2f,%.2f,%.1f,%.2f) I=%.2f U=%.2f O=%.2f OS=%.2f"),
		CachedThreat0.X, CachedThreat0.Y, CachedThreat0.Z, CachedThreat0.W,
		CachedThreat1.X, CachedThreat1.Y, CachedThreat1.Z, CachedThreat1.W,
		CachedIntensity01, CachedUrgency01, CachedOmni01, CachedOmniScale01);

	// These names MUST match your material parameter names exactly.
	static const FName P_Threat0(TEXT("Threat0"));
	static const FName P_Threat1(TEXT("Threat1"));
	static const FName P_Intensity(TEXT("Intensity"));
	static const FName P_Urgency(TEXT("Urgency"));
	static const FName P_Omni(TEXT("Omni"));
	static const FName P_OmniScale(TEXT("OmniScale"));

	ThreatRingMID->SetVectorParameterValue(P_Threat0, FLinearColor(CachedThreat0.X, CachedThreat0.Y, CachedThreat0.Z, CachedThreat0.W));
	ThreatRingMID->SetVectorParameterValue(P_Threat1, FLinearColor(CachedThreat1.X, CachedThreat1.Y, CachedThreat1.Z, CachedThreat1.W));

	ThreatRingMID->SetScalarParameterValue(P_Intensity, CachedIntensity01);
	ThreatRingMID->SetScalarParameterValue(P_Urgency, CachedUrgency01);
	ThreatRingMID->SetScalarParameterValue(P_Omni, CachedOmni01);
	ThreatRingMID->SetScalarParameterValue(P_OmniScale, CachedOmniScale01);
}
