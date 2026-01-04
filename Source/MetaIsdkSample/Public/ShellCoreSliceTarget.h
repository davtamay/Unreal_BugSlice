#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SliceableInterface.h"
#include "ShellCoreSliceTarget.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UProceduralMeshComponent;
class UMaterialInterface;
class USliceHitGateComponent;
class USliceableVfxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FShellCoreSliceEvent, AShellCoreSliceTarget*, Target, const FSliceContext&, Context);

UENUM(BlueprintType)
enum class EShellCoreState : uint8
{
	ShellAlive UMETA(DisplayName = "Shell Alive"),
	CoreExposed UMETA(DisplayName = "Core Exposed"),
	Destroyed UMETA(DisplayName = "Destroyed")
};

UCLASS(Blueprintable)
class METAISDKSAMPLE_API AShellCoreSliceTarget : public AActor, public ISliceableInterface
{
	GENERATED_BODY()

public:
	AShellCoreSliceTarget();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual void OnSliced_Implementation(const FSliceContext& Context) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ShellCore|Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ShellCore|Components")
	TObjectPtr<UStaticMeshComponent> ShellMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ShellCore|Components")
	TObjectPtr<UStaticMeshComponent> CoreMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ShellCore|Components")
	TObjectPtr<UProceduralMeshComponent> ShellProc;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ShellCore|Components")
	TObjectPtr<UProceduralMeshComponent> ShellProcOtherHalf;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ShellCore|Slice")
	TObjectPtr<USliceHitGateComponent> SliceHitGate;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ShellCore|VFX")
	TObjectPtr<USliceableVfxComponent> ShellVfx;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ShellCore|VFX")
	TObjectPtr<USliceableVfxComponent> CoreVfx;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|Collision")
	TEnumAsByte<ECollisionChannel> BladeTraceChannel = ECC_GameTraceChannel4;

	// HP
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|HP", meta = (ClampMin = "1"))
	int32 ShellHP = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|HP", meta = (ClampMin = "1"))
	int32 CoreHP = 1;

	// Gate tuning (kept for BP compatibility; piped into SliceHitGate)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|Tuning", meta = (ClampMin = "0.0"))
	float HitCooldownSeconds = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|Tuning")
	bool bRequireMinSpeed = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|Tuning", meta = (ClampMin = "0.0"))
	float MinSpeedCmPerSec = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|AntiSpam", meta = (ClampMin = "0.0"))
	float MinHitSeparationCm = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|AntiSpam", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinNormalDotChange = 0.15f;

	// Visual state
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|State")
	bool bShowCoreWhileShellAlive = true;

	// Fracture
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|Fracture", meta = (ClampMin = "0.0"))
	float FractureImpulseStrength = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|Fracture")
	bool bFillSliceCaps = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|Fracture")
	TObjectPtr<UMaterialInterface> CapMaterial = nullptr;

	// Cleanup
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|Cleanup", meta = (ClampMin = "0.0"))
	float DebrisShrinkDelay = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|Cleanup", meta = (ClampMin = "0.01"))
	float DebrisShrinkDuration = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ShellCore|Cleanup")
	bool bDestroyActorAfterShrink = true;

	// Events
	UPROPERTY(BlueprintAssignable, Category = "ShellCore|Events")
	FShellCoreSliceEvent OnShellHit;

	UPROPERTY(BlueprintAssignable, Category = "ShellCore|Events")
	FShellCoreSliceEvent OnShellBroken;

	UPROPERTY(BlueprintAssignable, Category = "ShellCore|Events")
	FShellCoreSliceEvent OnCoreHit;

	UPROPERTY(BlueprintAssignable, Category = "ShellCore|Events")
	FShellCoreSliceEvent OnCoreDestroyed;

	UPROPERTY(BlueprintReadOnly, Category = "ShellCore|State")
	EShellCoreState State = EShellCoreState::ShellAlive;

	UFUNCTION(BlueprintCallable, Category = "ShellCore|State")
	bool IsDestroyed() const { return State == EShellCoreState::Destroyed; }

	UFUNCTION(BlueprintCallable, Category = "ShellCore|State")
	bool IsCoreExposed() const { return State == EShellCoreState::CoreExposed; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "ShellCore|Slicing")
	void PerformFinalSlice(const FSliceContext& Context);
	virtual void PerformFinalSlice_Implementation(const FSliceContext& Context);

	UFUNCTION(BlueprintImplementableEvent, Category = "ShellCore|Slicing")
	void BP_OnShellHit(const FSliceContext& Context);

	UFUNCTION(BlueprintImplementableEvent, Category = "ShellCore|Slicing")
	void BP_OnShellBroken(const FSliceContext& Context);

	UFUNCTION(BlueprintImplementableEvent, Category = "ShellCore|Slicing")
	void BP_OnCoreHit(const FSliceContext& Context);

	UFUNCTION(BlueprintImplementableEvent, Category = "ShellCore|Slicing")
	void BP_OnCoreDestroyed(const FSliceContext& Context);

private:
	void ConfigureComponents();

	void ConfigureCollisionForShell();
	void ConfigureCollisionForCoreHidden();
	void ConfigureCollisionForCoreExposed();
	void SetCoreVisible(bool bVisible);

	void ForceProcKinematicDefaults() const;
	void ForceCoreInvulnerableWhileShellAlive() const;

	void HandleShellHit(const FSliceContext& Context);
	void HandleShellBreak(const FSliceContext& Context);
	void HandleCoreHit(const FSliceContext& Context);
	void HandleCoreDestroyed(const FSliceContext& Context);

	void DisableAllCollision() const;

	// ---- Proc fracture helpers ----
	bool EnsureShellProcHasMesh();
	void FractureShellUsingSlice(const FSliceContext& Context);

	void ApplyProcMaterialsFromStatic(UProceduralMeshComponent* Proc, const UStaticMeshComponent* SrcStatic) const;
	void ApplyProcRenderDefaults(UProceduralMeshComponent* Proc) const;

	void BuildSimpleConvexCollision(UProceduralMeshComponent* Proc) const;
	void EnablePhysicsProper(UProceduralMeshComponent* Proc) const;
	void DisableBladeTraceOnProc(UProceduralMeshComponent* Proc) const;

	void ApplyCapMaterialToLastSection(UProceduralMeshComponent* Proc) const;

	void CopyProcMeshSections(UProceduralMeshComponent* Src, UProceduralMeshComponent* Dst) const;

	void RearmProcPhysicsNextTick();

	// ---- Shrink routine ----
	void StartDebrisShrink();

	bool bShrinking = false;
	float ShrinkT = 0.0f;
	float ShrinkDelayRemaining = 0.0f;
	FVector ShellProcInitialScale = FVector::OneVector;
	FVector ShellProcOtherInitialScale = FVector::OneVector;
};
