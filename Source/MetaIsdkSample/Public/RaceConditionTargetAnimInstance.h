#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "RaceConditionTargetAnimInstance.generated.h"

/**
 * Custom AnimInstance for ARaceConditionTarget.
 *
 * Native UE class: UAnimInstance
 * Custom class: URaceConditionTargetAnimInstance
 *
 * C++ (gameplay) sets these values.
 * AnimBP reads these values to blend locomotion and layer montages.
 */
UCLASS(BlueprintType)
class METAISDKSAMPLE_API URaceConditionTargetAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	// --- Read by AnimBP ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RaceCondition|Anim")
	float Speed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RaceCondition|Anim")
	bool bIsDead = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RaceCondition|Anim")
	bool bIsPunching = false;

	// --- Set by C++ ---
	UFUNCTION(BlueprintCallable, Category = "RaceCondition|Anim")
	void SetSpeed(float InSpeed) { Speed = InSpeed; }

	UFUNCTION(BlueprintCallable, Category = "RaceCondition|Anim")
	void SetDead(bool bDead) { bIsDead = bDead; }

	UFUNCTION(BlueprintCallable, Category = "RaceCondition|Anim")
	void SetPunching(bool bPunching) { bIsPunching = bPunching; }
};
