#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SliceableInterface.h"
#include "SliceHitGateComponent.generated.h"

// Result is optional, but very handy when debugging why a hit didn't count.
UENUM(BlueprintType)
enum class ESliceGateResult : uint8
{
	Accepted UMETA(DisplayName = "Accepted"),
	Rejected_NoHitComponent UMETA(DisplayName = "Rejected: No Hit Component"),
	Rejected_WrongComponent UMETA(DisplayName = "Rejected: Wrong Component"),
	Rejected_MinSpeed UMETA(DisplayName = "Rejected: Below Min Speed"),
	Rejected_Cooldown UMETA(DisplayName = "Rejected: Cooldown"),
	Rejected_AntiSpam UMETA(DisplayName = "Rejected: Anti-Spam")
};

USTRUCT(BlueprintType)
struct FSliceGateDecision
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	ESliceGateResult Result = ESliceGateResult::Rejected_NoHitComponent;

	UPROPERTY(BlueprintReadOnly)
	FString Reason;

	UPROPERTY(BlueprintReadOnly)
	FSliceContext AcceptedContext;
};

// Internal per-key state (per target, or per component, or per whatever you choose as KeyObject).
USTRUCT()
struct FSliceGateKeyState
{
	GENERATED_BODY()

	double LastAcceptedTimeSec = -1.0;
	bool bHasAccepted = false;

	FVector LastAcceptedHitLocation = FVector::ZeroVector;
	FVector LastAcceptedSliceNormal = FVector::UpVector;
};

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class METAISDKSAMPLE_API USliceHitGateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USliceHitGateComponent();

	// ---- Tuning knobs (generic, reusable) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceGate|Cooldown", meta = (ClampMin = "0.0"))
	float HitCooldownSeconds = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceGate|Speed")
	bool bRequireMinSpeed = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceGate|Speed", meta = (ClampMin = "0.0"))
	float MinSpeedCmPerSec = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceGate|AntiSpam", meta = (ClampMin = "0.0"))
	float MinHitSeparationCm = 18.0f;

	// Larger = stricter requirement for a different swing direction.
	// Logic: reject when (1 - dot(prevNormal, curNormal)) < MinNormalDotChange
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceGate|AntiSpam", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinNormalDotChange = 0.15f;

	// If true, a hit that fails anti-spam does NOT update cooldown timer.
	// Usually you want false: rejected hits don't punish the player.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SliceGate|Behavior")
	bool bStartCooldownOnlyOnAcceptedHit = true;

	// Main entry point.
	// KeyObject: choose how to “bucket” anti-spam/cooldown (commonly: the target actor = this).
	// RequiredHitComponent: optional hard allowlist for current state.
	// RedirectFrom/To: optional routing (e.g. core hit while shell alive -> treat as shell hit).
	UFUNCTION(BlueprintCallable, Category = "SliceGate")
	FSliceGateDecision TryAccept(
		const FSliceContext& InContext,
		const UObject* KeyObject,
		const UPrimitiveComponent* RequiredHitComponent,
		const UPrimitiveComponent* RedirectFromComponent,
		const UPrimitiveComponent* RedirectToComponent
	);

	// Clear all stored key states (useful for resets/waves).
	UFUNCTION(BlueprintCallable, Category = "SliceGate")
	void ResetAll();

	// Clear only one key.
	UFUNCTION(BlueprintCallable, Category = "SliceGate")
	void ResetKey(const UObject* KeyObject);

private:
	// Store per-key history (cooldown + last accepted hit).
	TMap<TWeakObjectPtr<const UObject>, FSliceGateKeyState> KeyStates;

	bool PassesSpeedGate(const FSliceContext& Context, FString& OutReason) const;
	bool PassesCooldownGate(const FSliceGateKeyState& State, double NowSec, FString& OutReason) const;
	bool PassesAntiSpamGate(const FSliceGateKeyState& State, const FSliceContext& Context, FString& OutReason) const;

	static FVector SafeNormal(const FVector& V);
};
