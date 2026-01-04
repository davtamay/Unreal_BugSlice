#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SliceableInterface.h"
#include "SliceableVfxComponent.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;

UENUM(BlueprintType)
enum class ESliceVfxEvent : uint8
{
	HitAccepted UMETA(DisplayName = "Hit Accepted"),
	HitRejected UMETA(DisplayName = "Hit Rejected"),
	ReturnedHit UMETA(DisplayName = "Returned Hit"),
	ShellBreak  UMETA(DisplayName = "Shell Break"),
	Destroyed   UMETA(DisplayName = "Destroyed")
};

USTRUCT(BlueprintType)
struct FSliceVfxStyle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FLinearColor HitColor = FLinearColor(1, 1, 1, 1);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float HitIntensity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float RingScale = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float NormalPushCm = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float CameraPushCm = 2.5f;
};

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class METAISDKSAMPLE_API USliceableVfxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USliceableVfxComponent();

	// Niagara systems per event
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceVFX|Systems")
	TObjectPtr<UNiagaraSystem> VfxHitAccepted = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceVFX|Systems")
	TObjectPtr<UNiagaraSystem> VfxHitRejected = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceVFX|Systems")
	TObjectPtr<UNiagaraSystem> VfxReturnedHit = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceVFX|Systems")
	TObjectPtr<UNiagaraSystem> VfxShellBreak = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceVFX|Systems")
	TObjectPtr<UNiagaraSystem> VfxDestroyed = nullptr;

	// Styles per event (used to drive user params)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceVFX|Style")
	FSliceVfxStyle StyleHitAccepted;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceVFX|Style")
	FSliceVfxStyle StyleHitRejected;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceVFX|Style")
	FSliceVfxStyle StyleReturnedHit;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceVFX|Style")
	FSliceVfxStyle StyleShellBreak;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceVFX|Style")
	FSliceVfxStyle StyleDestroyed;

	UFUNCTION(BlueprintCallable, Category = "SliceVFX")
	UNiagaraComponent* PlaySliceVfx(const FSliceContext& Context, ESliceVfxEvent Event);

	UFUNCTION(BlueprintCallable, Category = "SliceVFX")
	UNiagaraComponent* PlayVfxAtLocation(const FVector& Location, const FVector& Normal, ESliceVfxEvent Event);

private:
	UNiagaraSystem* SelectSystem(ESliceVfxEvent Event) const;
	const FSliceVfxStyle& SelectStyle(ESliceVfxEvent Event) const;

	UNiagaraComponent* SpawnAndApply(
		UNiagaraSystem* System,
		const FVector& Location,
		const FVector& Normal,
		const FSliceVfxStyle& Style
	) const;

	void ApplyUserParams(
		UNiagaraComponent* NiagaraComp,
		const FSliceVfxStyle& Style,
		const FVector& SliceNormal
	) const;
};
