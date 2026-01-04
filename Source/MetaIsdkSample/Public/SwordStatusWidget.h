#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HandPoseDetectorComponent.h"
#include "SwordStatusWidget.generated.h"

class UHealthComponent;
class UScoreComponent;
class UProgressBar;
class UTextBlock;
class UWidget;

UENUM(BlueprintType)
enum class ESwordUIRole : uint8
{
	Health UMETA(DisplayName = "Health"),
	Score  UMETA(DisplayName = "Score"),
	Both   UMETA(DisplayName = "Both"),
	None   UMETA(DisplayName = "None")
};

UCLASS(Abstract, BlueprintType, Blueprintable)
class METAISDKSAMPLE_API USwordStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SwordUI|Role")
	ESwordUIRole LeftHandRole = ESwordUIRole::Health;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SwordUI|Role")
	ESwordUIRole RightHandRole = ESwordUIRole::Score;

	// Good debug fallback: set to Score temporarily if you want to ensure you can see it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SwordUI|Role")
	ESwordUIRole DefaultRole = ESwordUIRole::Both;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SwordUI|Role")
	bool bUseHandRoleMapping = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SwordUI|Debug")
	bool bDebugLogs = false;

	UFUNCTION(BlueprintCallable, Category = "SwordUI")
	void InitializeForOwner(AActor* InOwner, EHandSide InHandSide);

protected:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> Health;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UWidget> ScoreGroup;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ScoreText;

	UFUNCTION(BlueprintNativeEvent, Category = "SwordUI")
	void BP_SetHealth01(float Health01);
	virtual void BP_SetHealth01_Implementation(float Health01);

	UFUNCTION(BlueprintNativeEvent, Category = "SwordUI")
	void BP_SetScore(int32 NewScore);
	virtual void BP_SetScore_Implementation(int32 NewScore);

	UFUNCTION(BlueprintImplementableEvent, Category = "SwordUI")
	void BP_SetHandSide(EHandSide InHandSide);

	UFUNCTION(BlueprintImplementableEvent, Category = "SwordUI")
	void BP_SetRole(ESwordUIRole InRole);

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<AActor> OwnerActor;

	UPROPERTY(Transient)
	TObjectPtr<UHealthComponent> HealthComp;

	UPROPERTY(Transient)
	TObjectPtr<UScoreComponent> ScoreComp;

	UPROPERTY(Transient)
	EHandSide CachedHandSide = EHandSide::Left;

	UPROPERTY(Transient)
	ESwordUIRole CachedRole = ESwordUIRole::None;

	UPROPERTY(Transient)
	bool bInitialized = false;

	UFUNCTION()
	void OnOwnerHealthChanged(UHealthComponent* InHealthComp, float NewHealth, float Delta, AActor* Instigator);

	UFUNCTION()
	void OnOwnerScoreChanged(int32 NewScore, int32 Delta);

	ESwordUIRole ResolveRoleForHand(EHandSide InHandSide) const;

	static bool RoleWantsHealth(ESwordUIRole Role);
	static bool RoleWantsScore(ESwordUIRole Role);

	//void ResolveOptionalWidgetBindings();
	void UnbindFromOwner();
	void BindToOwnerForRole(ESwordUIRole RoleToBind);
	void PushInitialValuesForRole(ESwordUIRole RoleToPush);
	void ApplyRoleVisibility();
};
