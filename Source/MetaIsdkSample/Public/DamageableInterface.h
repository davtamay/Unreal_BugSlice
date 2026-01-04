#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "DamageableInterface.generated.h"

UINTERFACE(BlueprintType)
class METAISDKSAMPLE_API UDamageableInterface : public UInterface
{
	GENERATED_BODY()
};

class METAISDKSAMPLE_API IDamageableInterface
{
	GENERATED_BODY()

public:
	// ----- Custom (yours) -----
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Damage")
	bool ApplyDamage(float DamageAmount, AActor* InstigatorActor, const FHitResult& Hit);
};
