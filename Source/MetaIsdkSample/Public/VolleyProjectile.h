#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SliceableInterface.h"
#include "VolleyProjectile.generated.h"

// Native UE
class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

// Niagara (optional trail)
class UNiagaraSystem;
class UNiagaraComponent;

// Your custom
class USliceHitGateComponent;
class USliceableVfxComponent;
class UContactDamageComponent;

UENUM(BlueprintType)
enum class EVolleyProjectileState : uint8
{
	Enemy      UMETA(DisplayName = "Enemy"),
	Returned   UMETA(DisplayName = "Returned"),
	Destroyed  UMETA(DisplayName = "Destroyed")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVolleyDamagedPlayer, float, DamageAmount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FVolleyReturnedHitTarget, float, DamageAmount);

UCLASS()
class METAISDKSAMPLE_API AVolleyProjectile : public AActor, public ISliceableInterface
{
	GENERATED_BODY()

public:
	AVolleyProjectile();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual void OnSliced_Implementation(const FSliceContext& Context) override;

	// ---- Components ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volley|Components")
	TObjectPtr<USphereComponent> Collision;

	// New: overlap-only damage sensor. Does NOT affect movement/collision blocking.
	/*UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volley|Components")
	TObjectPtr<USphereComponent> DamageSensor;*/

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volley|Components")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volley|Components")
	TObjectPtr<UProjectileMovementComponent> Move;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volley|Components")
	TObjectPtr<USliceHitGateComponent> SliceHitGate;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volley|Components")
	TObjectPtr<USliceableVfxComponent> Vfx;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volley|Components")
	TObjectPtr<UNiagaraComponent> Trail = nullptr;

	// New: modular damage component (your ContactDamageComponent)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Volley|Components")
	TObjectPtr<UContactDamageComponent> ContactDamage;

	// ---- Gameplay ----
	// Keep your existing “head zone” damage if you want.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Threat", meta = (ClampMin = "0.0"))
	float PlayerHitZoneRadiusCm = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Threat", meta = (ClampMin = "0.0"))
	float PlayerDamage = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Threat")
	bool bUseLegacyHeadZoneDamage = true;

	// Radius for overlap sensor (ContactDamage uses this collider)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Threat", meta = (ClampMin = "0.0"))
	float DamageSensorRadiusCm = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Return", meta = (ClampMin = "0.0"))
	float TargetDamage = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Config", meta = (ClampMin = "0.0"))
	float LifeSeconds = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Config", meta = (ClampMin = "0.0"))
	float ReturnEnableDelay = 0.06f;

	// ---- Speed ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Speed", meta = (ClampMin = "1.0"))
	float InboundSpeedCmPerSec = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Speed", meta = (ClampMin = "1.0"))
	float ReturnSpeedCmPerSec = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Speed", meta = (ClampMin = "0.0"))
	float ReturnSpeedFromBladeMult = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Speed", meta = (ClampMin = "0.0"))
	float ReturnSpeedMaxCmPerSec = 1400.0f;

	// ---- Reflection ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Return")
	bool bUseRelativeVelocityForReflection = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Return", meta = (ClampMin = "0.0"))
	float MinBladeSpeedForReflection = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Return", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float BladeVelocityContribution = 1.0f;

	// ---- Aim Assist (reflection-time) ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Assist", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AssistStrength = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Assist", meta = (ClampMin = "0.0", ClampMax = "89.0"))
	float AssistConeDegrees = 28.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Assist", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AssistMaxBlend = 0.65f;

	// ---- Enemy orbit ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|EnemyOrbit")
	bool bOrbitSometimes = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|EnemyOrbit", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OrbitChance = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|EnemyOrbit", meta = (ClampMin = "0.0"))
	float OrbitRadiusCm = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|EnemyOrbit", meta = (ClampMin = "0.0"))
	float OrbitRevsPerSec = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|EnemyOrbit", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float OrbitStrength = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|EnemyOrbit", meta = (ClampMin = "-100.0", ClampMax = "100.0"))
	float HeadHeightBiasCm = 0.0f;

	// ---- Return help ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|ReturnHelp", meta = (ClampMin = "0.0"))
	float ReturnMagnetRadiusCm = 140.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|ReturnHelp", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ReturnMagnetMinDot = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|ReturnHelp", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ReturnMagnetStrength = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|ReturnHelp", meta = (ClampMin = "0.0"))
	float ShooterCatchRadiusCm = 95.0f;

	// ---- Collision policy ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Collision")
	TEnumAsByte<ECollisionChannel> BladeTraceChannel = ECC_GameTraceChannel4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Collision")
	bool bBlockWorldStatic = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Collision")
	bool bIgnoreWorldDynamic = true;

	// ---- Visual / Material driving ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual")
	int32 VisualMaterialIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual")
	TObjectPtr<UMaterialInterface> PacketBaseMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual")
	FLinearColor EnemyColor = FLinearColor(1.0f, 0.1f, 0.1f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual")
	FLinearColor ReturnedColor = FLinearColor(0.1f, 0.35f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual", meta = (ClampMin = "0.0"))
	float EmissiveEnemy = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual", meta = (ClampMin = "0.0"))
	float EmissiveReturned = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual")
	FName BallColorParam = TEXT("BallColor");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual")
	FName EmissiveParam = TEXT("EmissiveIntensity");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual")
	FName IsReturnedParam = TEXT("IsReturned");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual")
	FName OverlayBlendParam = TEXT("OverlayBlend");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual")
	FName OverlayScaleParam = TEXT("OverlayScale");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Visual")
	FName OverlayCenterParam = TEXT("OverlayCenter");

	// Niagara trail config (optional)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Trail")
	TObjectPtr<UNiagaraSystem> TrailSystem = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley|Trail")
	FName TrailColorParam = TEXT("User.TrailColor");

	// ---- State ----
	UPROPERTY(BlueprintReadOnly, Category = "Volley|State")
	EVolleyProjectileState State = EVolleyProjectileState::Enemy;

	UPROPERTY(BlueprintReadOnly, Category = "Volley|State")
	TObjectPtr<AActor> OwnerShooter = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Volley|State")
	TObjectPtr<AActor> ReturnTarget = nullptr;

	UPROPERTY(BlueprintAssignable, Category = "Volley|Events")
	FVolleyDamagedPlayer OnDamagedPlayer;

	UPROPERTY(BlueprintAssignable, Category = "Volley|Events")
	FVolleyReturnedHitTarget OnReturnedHitTarget;

	UFUNCTION(BlueprintCallable, Category = "Volley")
	void InitEnemyVolley(AActor* InOwnerShooter, AActor* InPlayerActor, const FVector& InitialVelocity, float InOrbitSeed01);

	UFUNCTION(BlueprintCallable, Category = "Volley")
	void NotifyReturnedToShooter();

	void ApplyVisualState(bool bReturned);

private:
	UPROPERTY()
	TObjectPtr<AActor> PlayerActor = nullptr;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> VisualMID = nullptr;

	FTimerHandle LifeTimer;

	float ReturnDelayRemaining = 0.0f;
	float EnemyAge = 0.0f;
	float OrbitSeed01 = 0.0f;
	bool bDoOrbitThisVolley = false;

	void ApplyCollisionPolicy(bool bReturnedState);

	UFUNCTION()
	void OnCollisionHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		FVector NormalImpulse, const FHitResult& Hit);

	bool GetFocusViewpoint(FVector& OutLocation, FRotator& OutRotation) const;
	FVector GetHeadLocation() const;

	void EnemySteer(float DeltaSeconds);
	void TryDamagePlayerIfInZone();

	void ReturnedSteerHelp(float DeltaSeconds);
	bool TryCatchShooterByRadius();

	void MakeReturned(const FSliceContext& Context);
	void DestroyProjectile();

	void EnsureVisualMID();
	void EnsureTrail();

	void ConfigureDamageSensor();
	void ConfigureContactDamageComponent();
	void SetContactDamageEnabledForState();

};
