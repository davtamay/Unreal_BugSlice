#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SliceableInterface.h"
#include "RaceConditionTarget.generated.h"

// Native UE
class USceneComponent;
class UCapsuleComponent;
class USkeletalMeshComponent;
class UNiagaraComponent;
class UAnimSequence;
class UAnimMontage;
class UAnimInstance;
class USphereComponent;

// Your custom
class USliceHitGateComponent;
class USliceableVfxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRaceConditionSliceEvent, ARaceConditionTarget*, Target, const FSliceContext&, Context);

UENUM(BlueprintType)
enum class ERaceConditionState : uint8
{
	Unstable UMETA(DisplayName = "Unstable"),
	Aligning UMETA(DisplayName = "Aligning"),
	Locked   UMETA(DisplayName = "Locked"),
	Dead     UMETA(DisplayName = "Dead")
};

UCLASS(Blueprintable)
class METAISDKSAMPLE_API ARaceConditionTarget : public AActor, public ISliceableInterface
{
	GENERATED_BODY()

public:
	ARaceConditionTarget();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual void OnSliced_Implementation(const FSliceContext& Context) override;

	// ---------------- Components ----------------
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RaceCondition|Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RaceCondition|Components")
	TObjectPtr<UCapsuleComponent> Capsule;

	// Hidden driver mesh (Mixamo). Used for animation + socket sampling only.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RaceCondition|Components")
	TObjectPtr<USkeletalMeshComponent> DriverMesh;

	// Optional (recommended) Niagara for your temporal/ghost silhouette.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RaceCondition|Components")
	TObjectPtr<UNiagaraComponent> Niagara;

	// Punch contact sphere (attached to PunchContactSocket). Enabled only during punch window.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RaceCondition|Components")
	TObjectPtr<USphereComponent> PunchContactSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RaceCondition|Slice")
	TObjectPtr<USliceHitGateComponent> SliceHitGate;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RaceCondition|VFX")
	TObjectPtr<USliceableVfxComponent> Vfx;

	// ---------------- Collision ----------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Collision")
	TEnumAsByte<ECollisionChannel> BladeTraceChannel = ECC_GameTraceChannel4;

	// ---------------- HP / Death ----------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Combat", meta = (ClampMin = "1"))
	int32 HP = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Death", meta = (ClampMin = "0.0"))
	float DeathHoldSeconds = 1.6f;

	// ---------------- Gate tuning (piped into SliceHitGate) ----------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Tuning", meta = (ClampMin = "0.0"))
	float HitCooldownSeconds = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Tuning")
	bool bRequireMinSpeed = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Tuning", meta = (ClampMin = "0.0"))
	float MinSpeedCmPerSec = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|AntiSpam", meta = (ClampMin = "0.0"))
	float MinHitSeparationCm = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|AntiSpam", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinNormalDotChange = 0.15f;

	// ---------------- State timing ----------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|State", meta = (ClampMin = "0.01"))
	float UnstableSeconds = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|State", meta = (ClampMin = "0.01"))
	float AligningSeconds = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|State", meta = (ClampMin = "0.01"))
	float LockedSeconds = 0.6f;

	UPROPERTY(BlueprintReadOnly, Category = "RaceCondition|State")
	ERaceConditionState State = ERaceConditionState::Unstable;

	// ---------------- Targeting / Movement ----------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Targeting")
	TObjectPtr<AActor> PlayerActor = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Movement", meta = (ClampMin = "0.0"))
	float MoveSpeedCmPerSec = 170.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Movement", meta = (ClampMin = "0.0"))
	float StopDistanceCm = 105.0f;

	// ---------------- Punch (window-based) ----------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Attack", meta = (ClampMin = "0.0"))
	float PunchRangeCm = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Attack", meta = (ClampMin = "0.0"))
	float PunchCooldownSeconds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Attack", meta = (ClampMin = "0.0"))
	float PunchDamage = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Attack")
	FName PunchContactSocket = TEXT("PunchContactSocket");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Attack", meta = (ClampMin = "1.0"))
	float PunchContactRadiusCm = 12.0f;

	// Fairness: do not punch during Locked window
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Attack")
	bool bSuppressAttackDuringLocked = true;

	// Called by AnimNotifyState (ANS_PunchContact)
	UFUNCTION(BlueprintCallable, Category = "RaceCondition|Attack")
	void BeginPunchWindow();

	UFUNCTION(BlueprintCallable, Category = "RaceCondition|Attack")
	void EndPunchWindow();

	// ---------------- Animation ----------------
	// Legacy (optional fallback if you don't assign AnimBPClass)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Animation|Legacy")
	TObjectPtr<UAnimSequence> WalkAnim = nullptr;

	// Legacy (optional fallback if you don't assign PunchMontage)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Animation|Legacy")
	TObjectPtr<UAnimSequence> PunchAnim = nullptr;

	// New path: AnimBP + Montage
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Animation")
	TSubclassOf<UAnimInstance> AnimBPClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|Animation")
	TObjectPtr<UAnimMontage> PunchMontage = nullptr;

	// ---------------- Niagara Path B: Bone sampling ----------------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX", meta = (ClampMin = "1.0"))
	float BoneSampleHz = 20.0f; // 15–20 is ideal on Quest

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX")
	FName PelvisSocket = TEXT("Hips");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX")
	FName HandLSocket = TEXT("LeftHand");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX")
	FName HandRSocket = TEXT("RightHand");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX")
	FName FootLSocket = TEXT("LeftFoot");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX")
	FName FootRSocket = TEXT("RightFoot");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX")
	FName ParamPelvis = TEXT("User.Pelvis");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX")
	FName ParamHandL = TEXT("User.HandL");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX")
	FName ParamHandR = TEXT("User.HandR");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX")
	FName ParamFootL = TEXT("User.FootL");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX")
	FName ParamFootR = TEXT("User.FootR");

	// 0=Unstable, 0.5=Aligning, 1=Locked
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RaceCondition|VFX")
	FName ParamStateAlpha = TEXT("User.StateAlpha");

	// ---------------- Events ----------------
	UPROPERTY(BlueprintAssignable, Category = "RaceCondition|Events")
	FRaceConditionSliceEvent OnHitAcceptedLocked;

	UPROPERTY(BlueprintAssignable, Category = "RaceCondition|Events")
	FRaceConditionSliceEvent OnHitRejected;

	UPROPERTY(BlueprintAssignable, Category = "RaceCondition|Events")
	FRaceConditionSliceEvent OnDied;

	UFUNCTION(BlueprintImplementableEvent, Category = "RaceCondition|Events")
	void BP_OnHitAcceptedLocked(const FSliceContext& Context);

	UFUNCTION(BlueprintImplementableEvent, Category = "RaceCondition|Events")
	void BP_OnHitRejected(const FSliceContext& Context);

	UFUNCTION(BlueprintImplementableEvent, Category = "RaceCondition|Events")
	void BP_OnDied(const FSliceContext& Context);

private:
	void DestroySelf();

	FTimerHandle StateTimer;
	FTimerHandle PunchCooldownTimer;
	FTimerHandle ResumeWalkTimer;
	FTimerHandle DeathDestroyTimer;
	FTimerHandle BoneSampleTimer;

	bool bPunching = false;
	bool bPunchOnCooldown = false;

	bool bPunchWindowOpen = false;
	bool bHitAppliedThisPunch = false;

	// Used to compute a reliable Speed value for AnimBP (since we don't have a MovementComponent)
	FVector PrevActorLocation = FVector::ZeroVector;

	void ConfigureComponents();
	void ConfigureCollision();

	// State machine
	void EnterState(ERaceConditionState NewState);
	void AdvanceState();
	float GetStateDuration(ERaceConditionState S) const;
	float GetStateAlpha() const;
	bool IsHittableNow() const;

	// Movement & punch
	void TickMovement(float DeltaSeconds);
	void TryPunch();
	void ResetPunchCooldown();
	void ResumeWalkAnim();

	// AnimInstance sync
	void UpdateAnimInstance(float DeltaSeconds);
	class URaceConditionTargetAnimInstance* GetRCAnimInstance() const;

	// VFX
	void ApplyStateToVFX() const;
	void SampleBonesToNiagara();

	// Punch collision
	UFUNCTION()
	void OnPunchOverlap(UPrimitiveComponent* OverlappedComp,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& Sweep);

	// Death
	void BeginDeath(const FSliceContext& Context);
	void DisableAllCollision() const;
};
