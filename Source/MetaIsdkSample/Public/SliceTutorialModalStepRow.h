#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "SliceTutorialModalStepRow.generated.h"

USTRUCT(BlueprintType)
struct FSliceTutorialModalStepRow : public FTableRowBase
{
	GENERATED_BODY()

	// Groups steps into a chain. Example: "Enemy_NewType", "ParryTutorial", "BossIntro"
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName TutorialKey = NAME_None;

	// Order within the key. 0..N. The system sorts by this.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 StepIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (MultiLine = "true"))
	FText Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UTexture2D> Icon;

};

USTRUCT(BlueprintType)
struct FSliceTutorialModalStepRuntime
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName TutorialKey = NAME_None;

	UPROPERTY(BlueprintReadOnly)
	int32 StepIndex = 0;

	UPROPERTY(BlueprintReadOnly)
	FText Title;

	UPROPERTY(BlueprintReadOnly)
	FText Body;

	UPROPERTY(BlueprintReadOnly)
	UTexture2D* Icon = nullptr;

};
