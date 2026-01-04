#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SliceTutorialModalStepRow.h"
#include "SliceTutorialWidgetInterface.generated.h"

UINTERFACE(BlueprintType)
class USliceTutorialWidgetInterface : public UInterface
{
	GENERATED_BODY()
};

class ISliceTutorialWidgetInterface
{
	GENERATED_BODY()

public:
	// Existing: keep EXACTLY so your widget keeps working
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Slice|Tutorial")
	void SetTutorialData(const class USliceTargetArchetype* Archetype, class ASliceTutorialModalIsdkActor* ModalActor);

	// New: step-specific UI content from DataTable
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Slice|Tutorial")
	void SetTutorialStep(const FSliceTutorialModalStepRuntime& StepData);
};
