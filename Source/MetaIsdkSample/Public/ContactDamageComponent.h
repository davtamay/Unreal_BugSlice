#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ContactDamageComponent.generated.h"

class UPrimitiveComponent;

UENUM(BlueprintType)
enum class EContactDamageMode : uint8
{
	// Applies damage over time while within DamageRadiusCm of the player's viewpoint (HMD).
	ProximityDPS UMETA(DisplayName = "Proximity DPS"),

	// Applies a single damage hit when DamageCollider overlaps a victim (typically the player pawn).
	OneShotOnOverlap UMETA(DisplayName = "One Shot On Overlap"),

	// Applies a single damage hit when DamageCollider hits (blocks) something (typically the player pawn).
	OneShotOnHit UMETA(DisplayName = "One Shot On Hit")
};

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class METAISDKSAMPLE_API UContactDamageComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UContactDamageComponent();

	// ===== Mode =====
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage")
	EContactDamageMode Mode = EContactDamageMode::ProximityDPS;

	// ===== Shared =====
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage")
	bool bPreferHealthComponent = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage")
	bool bDisableWhenOwnerIsDestroyed = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage")
	bool bIgnoreOwner = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage")
	bool bOnlyDamagePlayer0Pawn = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage|Victim")
	bool bUseVictimOverride = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage|Victim", meta = (EditCondition = "bUseVictimOverride"))
	TSoftObjectPtr<AActor> VictimOverride;

	// ===== Proximity DPS =====
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage|Proximity DPS", meta = (ClampMin = "0.0", EditCondition = "Mode==EContactDamageMode::ProximityDPS"))
	float DamageRadiusCm = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage|Proximity DPS", meta = (ClampMin = "0.0", EditCondition = "Mode==EContactDamageMode::ProximityDPS"))
	float DamagePerSecond = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage|Proximity DPS", meta = (ClampMin = "0.02", EditCondition = "Mode==EContactDamageMode::ProximityDPS"))
	float DamageTickInterval = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage|Proximity DPS", meta = (EditCondition = "Mode==EContactDamageMode::ProximityDPS"))
	bool bRequireOverlapForDPS = false;

	// ===== Trigger Collider =====
	// Used for OneShotOnOverlap / OneShotOnHit / optional DPS-overlap requirement.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage|Trigger",
		meta = (EditCondition = "Mode==EContactDamageMode::OneShotOnOverlap || Mode==EContactDamageMode::OneShotOnHit || (Mode==EContactDamageMode::ProximityDPS && bRequireOverlapForDPS)"))
	TObjectPtr<UPrimitiveComponent> DamageCollider = nullptr;

	// ===== One Shot =====
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage|One Shot", meta = (ClampMin = "0.0", EditCondition = "Mode==EContactDamageMode::OneShotOnOverlap || Mode==EContactDamageMode::OneShotOnHit"))
	float DamagePerHit = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage|One Shot", meta = (EditCondition = "Mode==EContactDamageMode::OneShotOnOverlap || Mode==EContactDamageMode::OneShotOnHit"))
	bool bDestroyOwnerOnDamage = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contact Damage|One Shot", meta = (EditCondition = "Mode==EContactDamageMode::OneShotOnOverlap || Mode==EContactDamageMode::OneShotOnHit"))
	bool bOnlyDamageEachActorOnce = true;

	// ===== Runtime control =====
	UFUNCTION(BlueprintCallable, Category = "Contact Damage")
	void SetEnabled(bool bEnabled);

	UFUNCTION(BlueprintCallable, Category = "Contact Damage")
	bool IsEnabled() const { return bRuntimeEnabled; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY(Transient)
	bool bRuntimeEnabled = true;

	float AccumulatedTime = 0.0f;

	UPROPERTY(Transient)
	bool bHasAnyOverlap = false;

	UPROPERTY(Transient)
	TSet<TWeakObjectPtr<AActor>> DamagedActors;

	AActor* ResolveVictimActor() const;
	bool OwnerIsDeadOrDestroyed() const;

	bool GetPlayerViewpointLocation(FVector& OutViewLoc) const;
	APawn* GetPlayer0Pawn() const;

	void TryApplyProximityDPS(float DeltaTime);

	void BindIfNeeded();
	void UnbindAll();

	UFUNCTION()
	void HandleBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult
	);

	UFUNCTION()
	void HandleEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex
	);

	UFUNCTION()
	void HandleHit(
		UPrimitiveComponent* HitComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		FVector NormalImpulse,
		const FHitResult& Hit
	);

	bool ShouldDamageActor(AActor* CandidateVictim) const;
	bool ApplyDamageToActor(AActor* Victim, float DamageAmount);

	void HandleOneShotDamage(AActor* Victim);
};
