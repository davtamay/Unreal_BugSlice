#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SliceableInterface.generated.h"

class UPrimitiveComponent;

USTRUCT(BlueprintType)
struct FSliceContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) FVector HitLocation = FVector::ZeroVector;
	UPROPERTY(BlueprintReadOnly) FVector SliceNormal = FVector::UpVector;
	UPROPERTY(BlueprintReadOnly) float BladeSpeedCmPerSec = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	FVector BladeFaceNormal = FVector::UpVector;

	// Direction the blade was moving (unit vector)
	UPROPERTY(BlueprintReadOnly) FVector BladeVelocityDir = FVector::ForwardVector;

	// Which component was hit (shell vs core gating)
	UPROPERTY(BlueprintReadOnly) TObjectPtr<UPrimitiveComponent> HitComponent = nullptr;
};

UINTERFACE(BlueprintType)
class METAISDKSAMPLE_API USliceableInterface : public UInterface
{
	GENERATED_BODY()
};

class METAISDKSAMPLE_API ISliceableInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Slicing")
	void OnSliced(const FSliceContext& Context);
};
