#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "HandPoseDetectorComponent.generated.h"

UENUM(BlueprintType)
enum class EHandPoseState : uint8
{
	Unknown UMETA(DisplayName = "Unknown"),
	Fist    UMETA(DisplayName = "Fist"),
	Open    UMETA(DisplayName = "Open"),
};

UENUM(BlueprintType)
enum class EHandSide : uint8
{
	Left  UMETA(DisplayName = "Left"),
	Right UMETA(DisplayName = "Right"),
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHandPoseStateChanged, EHandPoseState, NewState);

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class METAISDKSAMPLE_API UHandPoseDetectorComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UHandPoseDetectorComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand")
	EHandSide HandSide = EHandSide::Right;

	UPROPERTY(BlueprintAssignable, Category = "Hand Pose")
	FOnHandPoseStateChanged OnPoseStateChanged;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Setup")
	TObjectPtr<USkinnedMeshComponent> HandMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Setup")
	bool bAutoFindHandMeshIfNull = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Bones")
	FName PalmBoneName = TEXT("XRHand_Palm");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Bones")
	FName IndexTipBoneName = TEXT("XRHand_IndexTip");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Bones")
	FName MiddleTipBoneName = TEXT("XRHand_MiddleTip");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Bones")
	FName RingTipBoneName = TEXT("XRHand_RingTip");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Bones")
	FName LittleTipBoneName = TEXT("XRHand_LittleTip");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Tuning", meta = (ClampMin = "1.0", ClampMax = "40.0"))
	float OpenHandReferenceDistanceCm = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Tuning", meta = (ClampMin = "0.1", ClampMax = "60.0"))
	float SmoothingSpeed = 16.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Tuning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FistEnterThreshold = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Tuning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FistExitThreshold = 0.40f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Tuning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpenEnterThreshold = 0.70f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Tuning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OpenExitThreshold = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Debug")
	bool bDebugDraw = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hand Pose|Debug")
	float DebugTextScale = 1.0f;

	UFUNCTION(BlueprintCallable, Category = "Hand Pose")
	float GetOpenness() const { return SmoothedOpenness; }

	UFUNCTION(BlueprintCallable, Category = "Hand Pose")
	EHandPoseState GetPoseState() const { return PoseState; }

private:
	float SmoothedOpenness = 0.5f;
	EHandPoseState PoseState = EHandPoseState::Unknown;

	bool EnsureHandMesh();
	bool HasRequiredBones(USkinnedMeshComponent* Mesh) const;

	float ComputeRawOpenness(USkinnedMeshComponent* Mesh) const;
	void UpdatePoseStateFromOpenness(float Openness01);
	void SetPoseState(EHandPoseState NewState);

	FVector GetBoneWorldLocation(USkinnedMeshComponent* Mesh, const FName& BoneName) const;
};