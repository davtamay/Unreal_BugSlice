#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/DataTable.h"

#include "SliceTutorialModalStepRow.h"
#include "SliceTutorialModalIsdkActor.generated.h"

class UIsdkInteractableWidgetComponent;
class UUserWidget;
class USliceSpawnSubsystem;
class USliceTargetArchetype;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTutorialFinished, FName, TutorialKey);

UCLASS()
class METAISDKSAMPLE_API ASliceTutorialModalIsdkActor : public AActor
{
	GENERATED_BODY()

public:
	ASliceTutorialModalIsdkActor();

	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable, Category = "Slice|Tutorial")
	bool PlayTutorial(FName TutorialKey, const USliceTargetArchetype* InArchetype = nullptr, USliceSpawnSubsystem* InSpawnSubsystem = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Slice|Tutorial")
	void Next();

	UFUNCTION(BlueprintCallable, Category = "Slice|Tutorial")
	void Hide();

	UFUNCTION(BlueprintCallable, Category = "Slice|Tutorial")
	void SetModalVisible(bool bVisible);

	UPROPERTY(BlueprintAssignable, Category = "Slice|Tutorial")
	FOnTutorialFinished OnTutorialFinished;

public:
	UPROPERTY(EditAnywhere, Category = "Slice|Tutorial|Data")
	UDataTable* TutorialStepsTable = nullptr;

	UPROPERTY(EditAnywhere, Category = "Slice|Tutorial|ISDK")
	float VisualYawOffsetDeg = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Tutorial|Startup")
	bool bAutoStartOnBeginPlay = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Tutorial|Startup")
	FName StartingTutorialKey = FName("Intro");

private:
	bool LoadStepsForKey(FName Key);
	void PushStepToWidget();
	void ResolveWidgetInstance();
	void ApplyVisualYawFix();

private:
	UPROPERTY(VisibleAnywhere)
	UIsdkInteractableWidgetComponent* ReusedWidgetRoot = nullptr;

	UPROPERTY(Transient)
	UUserWidget* WidgetInstance = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USliceSpawnSubsystem> SpawnSubsystem = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<const USliceTargetArchetype> Archetype = nullptr;

	UPROPERTY(Transient)
	FName ActiveKey = NAME_None;

	UPROPERTY(Transient)
	int32 StepCursor = 0;

	UPROPERTY(Transient)
	TArray<FSliceTutorialModalStepRuntime> Steps;
};
