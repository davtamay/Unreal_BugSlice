#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HealthComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(
	FOnHealthChanged,
	UHealthComponent*, HealthComp,
	float, NewHealth,
	float, Delta,
	AActor*, InstigatorActor);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnDied,
	AActor*, DeadActor);

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class METAISDKSAMPLE_API UHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHealthComponent();

	// ----- Custom (yours) -----
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
	float MaxHealth = 100.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Health")
	float CurrentHealth = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
	bool bCanDie = true;

	UPROPERTY(BlueprintAssignable, Category = "Health")
	FOnHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Health")
	FOnDied OnDied;

	UFUNCTION(BlueprintCallable, Category = "Health")
	void InitializeHealth(float InMaxHealth, bool bResetToFull = true);

	UFUNCTION(BlueprintCallable, Category = "Health")
	bool IsDead() const { return bCanDie && CurrentHealth <= 0.f; }

	UFUNCTION(BlueprintCallable, Category = "Health")
	float GetHealth01() const { return (MaxHealth <= 0.f) ? 0.f : (CurrentHealth / MaxHealth); }

	// “Damage” as a generic pipeline (works with UE damage and your custom calls)
	UFUNCTION(BlueprintCallable, Category = "Health")
	bool ApplyHealthDelta(float Delta, AActor* InstigatorActor);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
	bool bIgnoreDamage = false;

	UFUNCTION(BlueprintCallable, Category = "Health")
	void SetIgnoreDamage(bool bInIgnore) { bIgnoreDamage = bInIgnore; }

protected:
	virtual void BeginPlay() override;

private:
	void BroadcastChange(float OldHealth, AActor* InstigatorActor);
};
