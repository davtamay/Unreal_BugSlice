#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SlicePlayerController.generated.h"

class USceneComponent;
class USliceStereoLayerComponent;
class UWidgetComponent;
class UTextureRenderTarget2D;

class UThreatHUDWidget;
class UHealthComponent;

UCLASS()
class METAISDKSAMPLE_API ASlicePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASlicePlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	// Main API: matches your material parameters.
	UFUNCTION(BlueprintCallable, Category = "Threat UI")
	void SetThreatState(
		const FVector4& Threat0Packed,
		const FVector4& Threat1Packed,
		float Intensity01,
		float Urgency01,
		float Omni01,
		float OmniScale01
	);

	// Attack hook (optional external call if you ever want to bypass HealthComponent)
	UFUNCTION(BlueprintCallable, Category = "Threat UI|Attack")
	void NotifyAttackedBy(AActor* Attacker, float Damage01);


	// -------- Preview (debug only) --------
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview")
	bool bPreviewThreat = false;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PreviewIntensity = 0.75f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PreviewUrgency = 0.75f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PreviewOmni = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float PreviewOmniScale = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview", meta = (ClampMin = "1.0", ClampMax = "90.0"))
	float PreviewConeHalfAngleDeg = 20.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Preview", meta = (ClampMin = "0.0"))
	float PreviewSpinSpeedDegPerSec = 60.0f;


	// -------------------------
// Reactive visibility (attack-only UX)
// -------------------------

// When true: stereo layer only shows while threats are active, then hides.
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Visibility")
	bool bAutoHideWhenNoThreat = true;

	// How long to keep the ring visible after the last threat energy.
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Visibility", meta = (ClampMin = "0.0"))
	float AutoHideGraceSeconds = 0.75f;

	// If threat strength is below this, we treat it as "no threat" for visibility.
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Visibility", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VisibleThreatThreshold = 0.02f;


protected:
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	TSubclassOf<UThreatHUDWidget> ThreatWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	bool bThreatUIEnabled = true;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	FIntPoint ThreatRTSize = FIntPoint(1024, 1024);

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	FVector2D LayerQuadSize = FVector2D(250.f, 250.f);

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	float LayerDistanceCm = 50.f;

	// FaceLocked local space offset (Y/Z)
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	FVector2D WidgetOffsetYZ = FVector2D(0.f, 0.f);

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI")
	int32 LayerPriority = 999;

	// -------------------------
	// Attack visualization tuning
	// -------------------------
	// How long an attack “ping” stays visible before fading out.
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Attack", meta = (ClampMin = "0.05"))
	float AttackHoldSeconds = 1.0f;

	// How quickly the attack strength decays to 0 (higher = faster).
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Attack", meta = (ClampMin = "0.0"))
	float AttackDecaySpeed = 2.0f;

	// Cone used for attack lobes (degrees).
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Attack", meta = (ClampMin = "1.0", ClampMax = "90.0"))
	float AttackConeHalfAngleDeg = 30.0f;

	// Minimum strength so light hits still show something.
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Attack", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AttackMinStrength = 1.0f;

	// -------------------------
	// Update policy (perf)
	// -------------------------
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Optimization", meta = (ClampMin = "0.0"))
	float EpsilonStrength = 0.01f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Optimization", meta = (ClampMin = "0.0"))
	float EpsilonAngleDeg = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Optimization", meta = (ClampMin = "0.0"))
	float EpsilonDir = 0.01f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Optimization", meta = (ClampMin = "0.0"))
	float SmoothingSpeed = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Optimization", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float MaxRedrawHz = 30.0f;

	// -------------------------
	// Baselines (until proximity is implemented)
	// -------------------------
	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Baseline", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Omni01 = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Threat UI|Baseline", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float OmniScale01 = 0.0f;

private:

	float PreviewAngleDeg = 0.0f;
	float PreviewTime = 0.0f;

	// --- Reactive visibility state ---
	float TimeSinceAnyThreat = 999.0f;
	bool bForceRedrawNextTick = false;
	bool bWasVisibleLastTick = false;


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

	// We bind to the pawn’s HealthComponent.
	UPROPERTY(Transient)
	TObjectPtr<UHealthComponent> BoundHealth = nullptr;

	// Two “attack lobes” (most recent / strongest)
	struct FAttackLobeRuntime
	{
		TWeakObjectPtr<AActor> Attacker;
		FVector2D DirXY = FVector2D(0.0f, 1.0f); // ring-space
		float Strength01 = 0.0f;
		float TimeLeft = 0.0f;
	};

	FAttackLobeRuntime Attack0;
	FAttackLobeRuntime Attack1;

	// Applied (post-smoothing) state
	FVector4 AppliedThreat0 = FVector4(0, 1, 20, 0);
	FVector4 AppliedThreat1 = FVector4(0, 1, 20, 0);
	float AppliedIntensity = 0.0f;
	float AppliedUrgency = 0.0f;
	float AppliedOmni = 0.0f;
	float AppliedOmniScale = 0.0f;

	// Target state
	FVector4 TargetThreat0 = FVector4(0, 1, 20, 0);
	FVector4 TargetThreat1 = FVector4(0, 1, 20, 0);
	float TargetIntensity = 0.0f;
	float TargetUrgency = 0.0f;
	float TargetOmni = 0.0f;
	float TargetOmniScale = 0.0f;

	bool bHasPending = false;
	float RedrawAccumulator = 0.0f;

	void CreateThreatUIIfNeeded();
	void ApplyStereoLayerDefaults();

	// Health binding
	UFUNCTION()
	void BindToPawnHealth(APawn* InPawn);

	UFUNCTION()
	void UnbindFromPawnHealth();

	UFUNCTION()
	void HandlePawnHealthChanged(UHealthComponent* HealthComp, float NewHealth, float Delta, AActor* InstigatorActor);


	// Direction helpers
	bool GetViewpoint(FVector& OutLoc, FRotator& OutRot) const;
	FVector2D WorldDirToRingXY(const FVector& WorldDir, float ViewYawDeg) const;

	// Lobe helpers
	void PushAttackLobe(AActor* Attacker, const FVector2D& DirXY, float Strength01);
	void TickAttackLobes(float DeltaSeconds);
	void BuildThreatFromAttacks(FVector4& OutThreat0, FVector4& OutThreat1, float& OutUrgency01) const;

	// Epsilon/smoothing/redraw pipeline
	static FVector2D SafeNorm2(const FVector2D& v, const FVector2D& fallback);
	static FVector4 SanitizeThreatPacked(const FVector4& InPacked);

	bool IsMeaningfullyDifferent(
		const FVector4& A0, const FVector4& A1, float AI, float AU, float AO, float AOS,
		const FVector4& B0, const FVector4& B1, float BI, float BU, float BO, float BOS
	) const;

	void ApplyToWidgetAndRedraw(
		const FVector4& Threat0Packed,
		const FVector4& Threat1Packed,
		float Intensity01,
		float Urgency01,
		float Omni01In,
		float OmniScale01In
	);

	void TickSmoothingAndRedraw(float DeltaSeconds);
};
