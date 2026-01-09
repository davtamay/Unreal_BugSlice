#include "RaceConditionTarget.h"

#include "Components/SceneComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SphereComponent.h"

#include "TimerManager.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

#include "NiagaraComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "RaceConditionTargetAnimInstance.h"

#include "SliceHitGateComponent.h"
#include "SliceableVfxComponent.h"

ARaceConditionTarget::ARaceConditionTarget()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->SetupAttachment(Root);

	DriverMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("DriverMesh"));
	DriverMesh->SetupAttachment(Capsule);

	Niagara = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Niagara"));
	Niagara->SetupAttachment(Capsule);

	PunchContactSphere = CreateDefaultSubobject<USphereComponent>(TEXT("PunchContactSphere"));
	PunchContactSphere->SetupAttachment(DriverMesh);
	PunchContactSphere->SetGenerateOverlapEvents(true);

	SliceHitGate = CreateDefaultSubobject<USliceHitGateComponent>(TEXT("SliceHitGate"));
	Vfx = CreateDefaultSubobject<USliceableVfxComponent>(TEXT("Vfx"));

	ConfigureComponents();
	ConfigureCollision();
}

void ARaceConditionTarget::BeginPlay()
{
	Super::BeginPlay();

	State = ERaceConditionState::Unstable;

	bPunching = false;
	bPunchOnCooldown = false;
	bPunchWindowOpen = false;
	bHitAppliedThisPunch = false;

	PrevActorLocation = GetActorLocation();

	// Pipe tuning into gate (same pattern as ShellCoreSliceTarget)
	if (SliceHitGate)
	{
		SliceHitGate->HitCooldownSeconds = HitCooldownSeconds;
		SliceHitGate->bRequireMinSpeed = bRequireMinSpeed;
		SliceHitGate->MinSpeedCmPerSec = MinSpeedCmPerSec;
		SliceHitGate->MinHitSeparationCm = MinHitSeparationCm;
		SliceHitGate->MinNormalDotChange = MinNormalDotChange;
	}

	// Auto-find player if not set
	if (!PlayerActor)
	{
		PlayerActor = UGameplayStatics::GetPlayerPawn(this, 0);
	}

	// Attach punch sphere to socket (must exist on the DriverMesh skeleton)
	if (PunchContactSphere)
	{
		PunchContactSphere->SetSphereRadius(PunchContactRadiusCm);
		PunchContactSphere->AttachToComponent(DriverMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, PunchContactSocket);
		PunchContactSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PunchContactSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
		PunchContactSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		PunchContactSphere->OnComponentBeginOverlap.AddDynamic(this, &ARaceConditionTarget::OnPunchOverlap);
	}

	// Prefer AnimBP path if assigned
	if (DriverMesh && AnimBPClass)
	{
		DriverMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		DriverMesh->SetAnimInstanceClass(AnimBPClass);
	}
	else
	{
		// Legacy fallback: Start in walk anim if provided
		if (DriverMesh && WalkAnim)
		{
			DriverMesh->PlayAnimation(WalkAnim, true);
		}
	}

	EnterState(ERaceConditionState::Unstable);

	// Bone sample → Niagara at 15–20Hz (timer, not Tick)
	if (Niagara && DriverMesh && BoneSampleHz > 1.0f)
	{
		const float Interval = 1.0f / BoneSampleHz;
		GetWorldTimerManager().SetTimer(BoneSampleTimer, this, &ARaceConditionTarget::SampleBonesToNiagara, Interval, true);
	}
}

void ARaceConditionTarget::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (State == ERaceConditionState::Dead) return;

	TickMovement(DeltaSeconds);

	// Punch logic: close-range
	if (!(bSuppressAttackDuringLocked && State == ERaceConditionState::Locked))
	{
		TryPunch();
	}

	UpdateAnimInstance(DeltaSeconds);
}

void ARaceConditionTarget::OnSliced_Implementation(const FSliceContext& Context)
{
	if (State == ERaceConditionState::Dead) return;

	const UPrimitiveComponent* RequiredComp = Capsule;

	if (!SliceHitGate)
	{
		if (!Context.HitComponent) return;
		if (RequiredComp && Context.HitComponent != RequiredComp) return;

		if (!IsHittableNow())
		{
			if (Vfx) Vfx->PlaySliceVfx(Context, ESliceVfxEvent::HitRejected);
			OnHitRejected.Broadcast(this, Context);
			BP_OnHitRejected(Context);
			return;
		}

		HP = FMath::Max(0, HP - 1);

		if (Vfx) Vfx->PlaySliceVfx(Context, ESliceVfxEvent::HitAccepted);
		OnHitAcceptedLocked.Broadcast(this, Context);
		BP_OnHitAcceptedLocked(Context);

		if (HP <= 0)
		{
			BeginDeath(Context);
		}
		return;
	}

	const FSliceGateDecision D = SliceHitGate->TryAccept(
		Context,
		this,
		RequiredComp,
		/*RedirectFrom*/ nullptr,
		/*RedirectTo*/ nullptr
	);

	if (D.Result != ESliceGateResult::Accepted)
	{
		return;
	}

	const FSliceContext& Accepted = D.AcceptedContext;

	if (!IsHittableNow())
	{
		if (Vfx) Vfx->PlaySliceVfx(Accepted, ESliceVfxEvent::HitRejected);
		OnHitRejected.Broadcast(this, Accepted);
		BP_OnHitRejected(Accepted);
		return;
	}

	HP = FMath::Max(0, HP - 1);

	if (Vfx) Vfx->PlaySliceVfx(Accepted, ESliceVfxEvent::HitAccepted);

	OnHitAcceptedLocked.Broadcast(this, Accepted);
	BP_OnHitAcceptedLocked(Accepted);

	if (HP <= 0)
	{
		BeginDeath(Accepted);
	}
}

void ARaceConditionTarget::ConfigureComponents()
{
	Capsule->SetMobility(EComponentMobility::Movable);
	Capsule->SetGenerateOverlapEvents(false);
	Capsule->SetSimulatePhysics(false);

	// Driver mesh: hidden but ticking for sockets
	DriverMesh->SetMobility(EComponentMobility::Movable);
	DriverMesh->SetHiddenInGame(true);
	DriverMesh->SetVisibility(false, true);
	DriverMesh->SetCastShadow(false);
	DriverMesh->SetGenerateOverlapEvents(false);
	DriverMesh->SetSimulatePhysics(false);
	DriverMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	if (Niagara)
	{
		Niagara->SetAutoActivate(true);
	}

	if (PunchContactSphere)
	{
		PunchContactSphere->SetHiddenInGame(true);
		PunchContactSphere->SetVisibility(false, true);
	}
}

void ARaceConditionTarget::ConfigureCollision()
{
	Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Block);
}

void ARaceConditionTarget::DisableAllCollision() const
{
	auto DisableComp = [&](UPrimitiveComponent* C)
		{
			if (!C) return;
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCollisionResponseToAllChannels(ECR_Ignore);
			C->SetCollisionResponseToChannel(BladeTraceChannel, ECR_Ignore);
		};

	DisableComp(Capsule);

	if (DriverMesh)
	{
		DisableComp(DriverMesh);
	}

	if (PunchContactSphere)
	{
		PunchContactSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PunchContactSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	}
}

void ARaceConditionTarget::EnterState(ERaceConditionState NewState)
{
	if (State == ERaceConditionState::Dead) return;

	State = NewState;

	ApplyStateToVFX();

	GetWorldTimerManager().ClearTimer(StateTimer);

	const float Duration = GetStateDuration(State);
	GetWorldTimerManager().SetTimer(StateTimer, this, &ARaceConditionTarget::AdvanceState, Duration, false);
}

void ARaceConditionTarget::AdvanceState()
{
	if (State == ERaceConditionState::Dead) return;

	switch (State)
	{
	case ERaceConditionState::Unstable:
		EnterState(ERaceConditionState::Aligning);
		break;
	case ERaceConditionState::Aligning:
		EnterState(ERaceConditionState::Locked);
		break;
	case ERaceConditionState::Locked:
		EnterState(ERaceConditionState::Unstable);
		break;
	default:
		break;
	}
}

float ARaceConditionTarget::GetStateDuration(ERaceConditionState S) const
{
	switch (S)
	{
	case ERaceConditionState::Unstable:  return UnstableSeconds;
	case ERaceConditionState::Aligning:  return AligningSeconds;
	case ERaceConditionState::Locked:    return LockedSeconds;
	default:                              return 0.25f;
	}
}

float ARaceConditionTarget::GetStateAlpha() const
{
	switch (State)
	{
	case ERaceConditionState::Unstable: return 0.0f;
	case ERaceConditionState::Aligning: return 0.5f;
	case ERaceConditionState::Locked:   return 1.0f;
	default:                            return 0.0f;
	}
}

bool ARaceConditionTarget::IsHittableNow() const
{
	return State == ERaceConditionState::Locked;
}

void ARaceConditionTarget::ApplyStateToVFX() const
{
	if (Niagara)
	{
		Niagara->SetVariableFloat(ParamStateAlpha, GetStateAlpha());
	}
}

void ARaceConditionTarget::SampleBonesToNiagara()
{
	if (State == ERaceConditionState::Dead) return;
	if (!Niagara || !DriverMesh) return;

	auto GetSocketSafe = [&](const FName& SocketName, const FVector& FallbackWorld) -> FVector
		{
			if (SocketName.IsNone()) return FallbackWorld;
			if (!DriverMesh->DoesSocketExist(SocketName)) return FallbackWorld;
			return DriverMesh->GetSocketLocation(SocketName);
		};

	const FVector Base = Capsule ? Capsule->GetComponentLocation() : GetActorLocation();

	const FVector Pelvis = GetSocketSafe(PelvisSocket, Base);
	const FVector HandL = GetSocketSafe(HandLSocket, Base + FVector(0, -15, 20));
	const FVector HandR = GetSocketSafe(HandRSocket, Base + FVector(0, +15, 20));
	const FVector FootL = GetSocketSafe(FootLSocket, Base + FVector(0, -10, -40));
	const FVector FootR = GetSocketSafe(FootRSocket, Base + FVector(0, +10, -40));

	Niagara->SetVariableVec3(ParamPelvis, Pelvis);
	Niagara->SetVariableVec3(ParamHandL, HandL);
	Niagara->SetVariableVec3(ParamHandR, HandR);
	Niagara->SetVariableVec3(ParamFootL, FootL);
	Niagara->SetVariableVec3(ParamFootR, FootR);

	Niagara->SetVariableFloat(ParamStateAlpha, GetStateAlpha());
}

void ARaceConditionTarget::TickMovement(float DeltaSeconds)
{
	if (!PlayerActor) return;
	if (State == ERaceConditionState::Dead) return;

	const FVector MyLoc = GetActorLocation();
	const FVector TargetLoc = PlayerActor->GetActorLocation();
	const FVector ToPlayer = TargetLoc - MyLoc;

	const float Dist = ToPlayer.Size();
	if (Dist <= StopDistanceCm) return;

	const FVector Dir = ToPlayer.GetSafeNormal();
	const FVector Step = Dir * MoveSpeedCmPerSec * DeltaSeconds;

	AddActorWorldOffset(Step, true);

	const FRotator Look = Dir.Rotation();
	SetActorRotation(FRotator(0.f, Look.Yaw, 0.f));
}

URaceConditionTargetAnimInstance* ARaceConditionTarget::GetRCAnimInstance() const
{
	if (!DriverMesh) return nullptr;
	return Cast<URaceConditionTargetAnimInstance>(DriverMesh->GetAnimInstance());
}

void ARaceConditionTarget::UpdateAnimInstance(float DeltaSeconds)
{
	if (DeltaSeconds <= KINDA_SMALL_NUMBER) return;

	// Compute planar speed (cm/s) since we don't have CharacterMovement velocity.
	const FVector Curr = GetActorLocation();
	const FVector Delta = Curr - PrevActorLocation;
	PrevActorLocation = Curr;

	const FVector Planar(Delta.X, Delta.Y, 0.f);
	const float Speed = Planar.Size() / DeltaSeconds;

	if (URaceConditionTargetAnimInstance* Anim = GetRCAnimInstance())
	{
		Anim->SetSpeed(Speed);
		Anim->SetDead(State == ERaceConditionState::Dead);
		Anim->SetPunching(bPunching);
	}
}

void ARaceConditionTarget::TryPunch()
{
	if (!PlayerActor) return;
	if (bPunching || bPunchOnCooldown) return;
	if (!DriverMesh) return;

	const float Dist = FVector::Dist(PlayerActor->GetActorLocation(), GetActorLocation());
	if (Dist > PunchRangeCm) return;

	// Fairness rule
	if (bSuppressAttackDuringLocked && State == ERaceConditionState::Locked)
	{
		return;
	}

	bPunching = true;
	bPunchWindowOpen = false;
	bHitAppliedThisPunch = false;

	float PunchLenSeconds = 0.25f;

	// Prefer montage (blended)
	if (UAnimInstance* AnimInst = DriverMesh->GetAnimInstance())
	{
		if (PunchMontage)
		{
			const float PlayedLen = AnimInst->Montage_Play(PunchMontage, 1.0f);
			if (PlayedLen > 0.0f)
			{
				PunchLenSeconds = PlayedLen;
			}
		}
		else if (PunchAnim)
		{
			// Legacy fallback
			DriverMesh->PlayAnimation(PunchAnim, false);
			PunchLenSeconds = FMath::Max(0.05f, PunchAnim->GetPlayLength());
		}
	}
	else if (PunchAnim)
	{
		// Legacy fallback if no anim instance exists
		DriverMesh->PlayAnimation(PunchAnim, false);
		PunchLenSeconds = FMath::Max(0.05f, PunchAnim->GetPlayLength());
	}

	// Resume after animation length (keeps gameplay timing identical)
	GetWorldTimerManager().SetTimer(ResumeWalkTimer, this, &ARaceConditionTarget::ResumeWalkAnim, PunchLenSeconds, false);

	// Cooldown
	bPunchOnCooldown = true;
	GetWorldTimerManager().SetTimer(PunchCooldownTimer, this, &ARaceConditionTarget::ResetPunchCooldown, PunchCooldownSeconds, false);
}

void ARaceConditionTarget::ResetPunchCooldown()
{
	bPunchOnCooldown = false;
}

void ARaceConditionTarget::ResumeWalkAnim()
{
	bPunching = false;
	bPunchWindowOpen = false;

	if (PunchContactSphere)
	{
		PunchContactSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (State == ERaceConditionState::Dead) return;

	// If using AnimBP, locomotion continues automatically via Speed
	if (AnimBPClass)
	{
		return;
	}

	// Legacy fallback
	if (DriverMesh && WalkAnim)
	{
		DriverMesh->PlayAnimation(WalkAnim, true);
	}
}

void ARaceConditionTarget::BeginPunchWindow()
{
	if (State == ERaceConditionState::Dead) return;

	bPunchWindowOpen = true;
	bHitAppliedThisPunch = false;

	if (PunchContactSphere)
	{
		PunchContactSphere->SetSphereRadius(PunchContactRadiusCm);
		PunchContactSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}
}

void ARaceConditionTarget::EndPunchWindow()
{
	bPunchWindowOpen = false;

	if (PunchContactSphere)
	{
		PunchContactSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void ARaceConditionTarget::OnPunchOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& Sweep)
{
	if (!bPunchWindowOpen) return;
	if (bHitAppliedThisPunch) return;
	if (!OtherActor) return;
	if (OtherActor == this) return;

	// Only damage the intended target (player pawn), not random overlaps
	if (PlayerActor && OtherActor != PlayerActor)
	{
		return;
	}

	bHitAppliedThisPunch = true;

	UGameplayStatics::ApplyDamage(
		OtherActor,
		PunchDamage,
		nullptr,
		this,
		nullptr
	);
}

void ARaceConditionTarget::BeginDeath(const FSliceContext& Context)
{
	if (State == ERaceConditionState::Dead) return;

	State = ERaceConditionState::Dead;

	GetWorldTimerManager().ClearTimer(StateTimer);
	GetWorldTimerManager().ClearTimer(PunchCooldownTimer);
	GetWorldTimerManager().ClearTimer(ResumeWalkTimer);
	GetWorldTimerManager().ClearTimer(BoneSampleTimer);

	DisableAllCollision();

	if (Vfx)
	{
		Vfx->PlaySliceVfx(Context, ESliceVfxEvent::Destroyed);
	}

	OnDied.Broadcast(this, Context);
	BP_OnDied(Context);

	if (Niagara)
	{
		Niagara->SetVariableFloat(ParamStateAlpha, 0.0f);
	}

	// Make sure AnimBP knows we're dead (immediate sync)
	if (URaceConditionTargetAnimInstance* Anim = GetRCAnimInstance())
	{
		Anim->SetDead(true);
		Anim->SetPunching(false);
		Anim->SetSpeed(0.0f);
	}

	GetWorldTimerManager().SetTimer(DeathDestroyTimer, this, &ARaceConditionTarget::DestroySelf, DeathHoldSeconds, false);
}

void ARaceConditionTarget::DestroySelf()
{
	Destroy();
}
