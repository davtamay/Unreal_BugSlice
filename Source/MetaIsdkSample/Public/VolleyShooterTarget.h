#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VolleyShooterTarget.generated.h"

// Native UE
class USceneComponent;
class UStaticMeshComponent;
class APlayerController;
class UMaterialInstanceDynamic;

// Your custom
class USliceableVfxComponent;

// Your projectile
class AVolleyProjectile;

UENUM(BlueprintType)
enum class EVolleyFaceType : uint8
{
	PreShoot UMETA(DisplayName = "PreShoot (r1 c1)"),
	Smile    UMETA(DisplayName = "Smile (r2 c1)"),
	Returned UMETA(DisplayName = "Returned (r3 c1)"),
	Hurt     UMETA(DisplayName = "Hurt (r1 c2)"),
	Sad      UMETA(DisplayName = "Sad (r2 c2)"),
	Mad      UMETA(DisplayName = "Mad (r3 c2)")
};

UCLASS()
class METAISDKSAMPLE_API AVolleyShooterTarget : public AActor
{
	GENERATED_BODY()

public:
	AVolleyShooterTarget();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shooter|Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shooter|Components")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shooter|Components")
	TObjectPtr<USceneComponent> Muzzle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shooter|VFX")
	TObjectPtr<USliceableVfxComponent> Vfx;

	// ONLY returned volleys reduce HP
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Combat", meta = (ClampMin = "1"))
	int32 HP = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Combat", meta = (ClampMin = "0.0"))
	float StaggerSecondsOnHit = 0.25f;

	// Projectile
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Volley")
	TSubclassOf<AVolleyProjectile> ProjectileClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Volley", meta = (ClampMin = "1"))
	int32 VolleyCount = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Volley", meta = (ClampMin = "0.01"))
	float ShotIntervalSeconds = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Volley", meta = (ClampMin = "0.0"))
	float VolleyCooldownSeconds = 1.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Volley", meta = (ClampMin = "1.0"))
	float InboundSpeedCmPerSec = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Volley", meta = (ClampMin = "1.0"))
	float ReturnSpeedCmPerSecOverride = 700.0f;

	// Ring around head
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Volley")
	bool bSpawnVolleyRingAroundHead = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Volley", meta = (ClampMin = "0.0"))
	float HeadRingRadiusCm = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Targeting", meta = (ClampMin = "-50.0", ClampMax = "50.0"))
	float HeadHeightOffsetCm = 0.0f;

	// Targeting
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Targeting")
	TObjectPtr<AActor> PlayerActor = nullptr;

	// Called by returned projectile ONLY (reduces HP)
	void OnReturnedVolleyHit(float Damage, const FVector& HitLocation, const FVector& HitNormal);

	// Called when projectile flips to Returned (player successfully returned it)
	void OnVolleyReturnedByPlayer();

	// ---------------- Screen / Face Material ----------------

	// Second material slot by default
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen", meta = (ClampMin = "0"))
	int32 FaceMaterialIndex = 1;

	// Must exist in the face material as a VectorParameter
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen")
	FName FaceUVOffsetParam = TEXT("Face_UVOffset");

	// Optional emissive intensity param (ScalarParameter in material)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen")
	FName ScreenEmissiveParam = TEXT("Screen_EmissiveIntensity");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen", meta = (ClampMin = "0.0"))
	float ScreenEmissiveIdle = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen", meta = (ClampMin = "0.0"))
	float ScreenEmissiveTelegraph = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen", meta = (ClampMin = "0.0"))
	float ScreenEmissiveHitFlash = 3.0f;

	// Authored UV offsets (your exact numbers)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen|AuthoredUV")
	FVector2D UV_PreShoot = FVector2D(0.0f, 0.0f);     // r1 c1

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen|AuthoredUV")
	FVector2D UV_Smile = FVector2D(0.0f, 0.31f);       // r2 c1

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen|AuthoredUV")
	FVector2D UV_Returned = FVector2D(0.0f, 0.604f);   // r3 c1

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen|AuthoredUV")
	FVector2D UV_Hurt = FVector2D(0.48f, 0.0f);        // r1 c2

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen|AuthoredUV")
	FVector2D UV_Sad = FVector2D(0.48f, 0.31f);        // r2 c2

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Screen|AuthoredUV")
	FVector2D UV_Mad = FVector2D(0.48f, 0.604f);       // r3 c2

	// ---------------- Face Timing / Death ----------------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|FaceLogic", meta = (ClampMin = "0.0"))
	float PreVolleyTelegraphSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|FaceLogic", meta = (ClampMin = "0.0"))
	float ReturnedHitFaceHoldSeconds = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Death", meta = (ClampMin = "0.0"))
	float DeathHoldSeconds = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shooter|Death", meta = (ClampMin = "0.0"))
	float DeathMadToSadTime = 1.0f;

private:
	UPROPERTY()
	TObjectPtr<APlayerController> PlayerController = nullptr;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FaceMID = nullptr;

	float TimeUntilNextVolley = 0.0f;
	float TimeUntilNextShot = 0.0f;
	int32 ShotsRemainingInVolley = 0;
	float StaggerRemaining = 0.0f;

	bool bTelegraphing = false;
	bool bDying = false;

	FTimerHandle TelegraphTimer;
	FTimerHandle FaceHoldTimer;
	FTimerHandle DeathSadTimer;
	FTimerHandle DeathDestroyTimer;

	// Flow
	void BeginTelegraphIfNeeded();
	void BeginTelegraph();
	void StartVolley();
	void FireOneShot();

	// Screen material helpers
	void EnsureFaceMID();
	void ApplyScreenEmissive(float Value);
	void SetFace(EVolleyFaceType Face);

	// Targeting
	bool GetFocusViewpoint(FVector& OutLocation, FRotator& OutRotation) const;
	FVector GetHeadLocation() const;
	FVector ComputeInitialDirectionForShot(int32 ShotIndex) const;

	// Projectile delegate handlers
	UFUNCTION()
	void HandlePlayerDamagedByVolley(float DamageAmount);

	UFUNCTION()
	void HandleReturnedVolleyHitTarget(float DamageAmount);

	// Death sequence
	void BeginDeathSequence();

	// Convenience “recipes”
	void Face_SmileIdle();
	void Face_PreShootTelegraph();
	void Face_ReturnedByPlayer();
	void Face_MadHitFlash();
	void Face_HurtNonLethal();
	void Face_SadDeath();
};
