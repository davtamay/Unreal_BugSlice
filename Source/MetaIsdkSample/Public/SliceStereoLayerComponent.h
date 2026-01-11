#pragma once

#include "CoreMinimal.h"
#include "Components/StereoLayerComponent.h"
#include "SliceStereoLayerComponent.generated.h"

UCLASS(ClassGroup = "HeadMountedDisplay", meta = (BlueprintSpawnableComponent))
class METAISDKSAMPLE_API USliceStereoLayerComponent : public UStereoLayerComponent
{
	GENERATED_BODY()

public:
	// Expose a safe setter for the protected StereoLayerType
	UFUNCTION(BlueprintCallable, Category = "Components|Stereo Layer")
	void SetLayerType(EStereoLayerType InType)
	{
		StereoLayerType = InType;
		MarkStereoLayerDirty();
	}
};
