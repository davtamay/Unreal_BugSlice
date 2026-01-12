#include "SlicePlayerController.h"
#include "SliceStereoLayerComponent.h"

#include "Components/SceneComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/TextureRenderTarget2D.h"

#include "ThreatHUDWidget.h"
#include "HealthComponent.h"

static float Clamp01(float v) { return FMath::Clamp(v, 0.0f, 1.0f); }

ASlicePlayerController::ASlicePlayerController()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	ThreatWidgetComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("ThreatWidgetComponent"));
	ThreatWidgetComponent->SetupAttachment(SceneRoot);
	ThreatWidgetComponent->SetWidgetSpace(EWidgetSpace::World);
	ThreatWidgetComponent->SetDrawAtDesiredSize(false);
	ThreatWidgetComponent->SetTwoSided(true);
	ThreatWidgetComponent->SetTickWhenOffscreen(true);
	ThreatWidgetComponent->SetCastShadow(false);
	ThreatWidgetComponent->SetVisibility(true);

	ThreatStereoLayer = CreateDefaultSubobject<USliceStereoLayerComponent>(TEXT("ThreatStereoLayer"));
	ThreatStereoLayer->SetupAttachment(SceneRoot);

	ThreatStereoLayer->bLiveTexture = true;   // we feed the widget RT
	ThreatStereoLayer->bNoAlphaChannel = false;
	ThreatStereoLayer->SetLayerType(SLT_FaceLocked);
}

void ASlicePlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!bThreatUIEnabled)
	{
		if (ThreatStereoLayer) ThreatStereoLayer->SetVisibility(false);
		return;
	}

	ApplyStereoLayerDefaults();
	CreateThreatUIIfNeeded();
	BindToPawnHealth(GetPawn());
}

void ASlicePlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindFromPawnHealth();
	Super::EndPlay(EndPlayReason);
}

void ASlicePlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	BindToPawnHealth(InPawn);
}

void ASlicePlayerController::OnUnPossess()
{
	UnbindFromPawnHealth();
	Super::OnUnPossess();
}

void ASlicePlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bThreatUIEnabled)
	{
		if (ThreatStereoLayer) ThreatStereoLayer->SetVisibility(false);
		return;
	}

	CreateThreatUIIfNeeded();

	// --------------------
	// PREVIEW MODE
	// --------------------
	if (bPreviewThreat)
	{
		PreviewTime += DeltaSeconds;
		PreviewAngleDeg = FMath::Fmod(PreviewAngleDeg + PreviewSpinSpeedDegPerSec * DeltaSeconds, 360.0f);

		const float Rad = FMath::DegreesToRadians(PreviewAngleDeg);

		const FVector2D Dir0(FMath::Sin(Rad), FMath::Cos(Rad));
		const FVector2D Dir1(FMath::Sin(Rad + PI * 0.6f), FMath::Cos(Rad + PI * 0.6f));

		const FVector4 Threat0(Dir0.X, Dir0.Y, PreviewConeHalfAngleDeg, 1.0f);
		const FVector4 Threat1(Dir1.X, Dir1.Y, PreviewConeHalfAngleDeg * 0.6f, 0.6f);

		SetThreatState(
			Threat0,
			Threat1,
			PreviewIntensity,
			PreviewUrgency,
			PreviewOmni,
			PreviewOmniScale
		);

		TickSmoothingAndRedraw(DeltaSeconds);
		return; // IMPORTANT: don't overwrite preview with gameplay state
	}

	// --------------------
	// GAMEPLAY MODE (attack-driven for now)
	// --------------------
	// Attack runtime: decay + rebuild targets each frame (cheap)
	TickAttackLobes(DeltaSeconds);

	FVector4 T0, T1;
	float Urgency01Out = 0.0f;
	BuildThreatFromAttacks(T0, T1, Urgency01Out);

	// Right now proximity isn't implemented, so intensity is 0
	const float Intensity01 = 0.0f;

	// "Threat energy" = anything that should make the ring visible
	const float AttackStrengthMax = FMath::Max(T0.W, T1.W);
	const float ThreatEnergy = FMath::Max3(AttackStrengthMax, Intensity01, Omni01);

	// Track last time we had meaningful threat (for grace fade)
	// Also respect bForceRedrawNextTick as a signal that we should be visible
	if (ThreatEnergy > VisibleThreatThreshold || bForceRedrawNextTick)
	{
		TimeSinceAnyThreat = 0.0f;
	}
	else
	{
		TimeSinceAnyThreat += DeltaSeconds;
	}

	const bool bShouldBeVisibleNow =
		!bAutoHideWhenNoThreat
		|| (TimeSinceAnyThreat <= AutoHideGraceSeconds);

	if (ThreatStereoLayer)
	{
		ThreatStereoLayer->SetVisibility(bShouldBeVisibleNow);
		
		// Debug: log visibility changes
		static bool bLastLoggedVisible = false;
		if (bShouldBeVisibleNow != bLastLoggedVisible)
		{
			UE_LOG(LogTemp, Warning, TEXT("SlicePC: StereoLayer visibility changed to %s (ThreatEnergy=%.3f, TimeSinceAnyThreat=%.2f, bForceRedraw=%d)"),
				bShouldBeVisibleNow ? TEXT("VISIBLE") : TEXT("HIDDEN"),
				ThreatEnergy, TimeSinceAnyThreat, bForceRedrawNextTick ? 1 : 0);
			bLastLoggedVisible = bShouldBeVisibleNow;
		}
	}

	// If we're not visible and not in grace period, stop pushing updates.
	// (Optional) push a single "clear" state when we just turned off.
	// Note: Don't clear bForceRedrawNextTick here - let it persist for when we become visible
	if (!bShouldBeVisibleNow)
	{
		if (bWasVisibleLastTick)
		{
			// Clear once so it doesn't "stick" when it comes back.
			SetThreatState(
				FVector4(0.f, 1.f, AttackConeHalfAngleDeg, 0.f),
				FVector4(0.f, 1.f, AttackConeHalfAngleDeg, 0.f),
				0.0f,
				0.0f,
				0.0f,
				0.0f
			);
			TickSmoothingAndRedraw(DeltaSeconds);
		}

		bWasVisibleLastTick = false;
		// Don't clear bForceRedrawNextTick here - it will be cleared after a successful redraw
		return;
	}

	bWasVisibleLastTick = true;

	// Visible: push state (attacks only for now)
	SetThreatState(T0, T1, Intensity01, Urgency01Out, Omni01, OmniScale01);

	// Redraw pipeline
	TickSmoothingAndRedraw(DeltaSeconds);


}

void ASlicePlayerController::ApplyStereoLayerDefaults()
{
	if (!ThreatStereoLayer) return;

	ThreatStereoLayer->SetVisibility(true);
	ThreatStereoLayer->SetPriority(LayerPriority);
	ThreatStereoLayer->SetQuadSize(LayerQuadSize);
	ThreatStereoLayer->SetRelativeLocation(FVector(LayerDistanceCm, WidgetOffsetYZ.X, WidgetOffsetYZ.Y));
	ThreatStereoLayer->SetRelativeRotation(FRotator::ZeroRotator);
}

void ASlicePlayerController::CreateThreatUIIfNeeded()
{
	if (!ThreatStereoLayer || !ThreatWidgetComponent) return;

	ThreatStereoLayer->SetVisibility(true);

	if (!ThreatWidget && ThreatWidgetClass)
	{
		ThreatWidget = CreateWidget<UThreatHUDWidget>(this, ThreatWidgetClass);
		if (!ThreatWidget)
		{
			UE_LOG(LogTemp, Warning, TEXT("SlicePC: Failed to create ThreatWidget from %s"), *GetNameSafe(ThreatWidgetClass));
			return;
		}

		ThreatWidgetComponent->SetWidgetSpace(EWidgetSpace::World);
		ThreatWidgetComponent->SetWidget(ThreatWidget);
		ThreatWidgetComponent->SetDrawSize(FVector2D((float)ThreatRTSize.X, (float)ThreatRTSize.Y));

		ThreatWidgetComponent->SetManuallyRedraw(true);
		ThreatWidgetComponent->SetRedrawTime(0.f);
		ThreatWidgetComponent->RequestRedraw();
		ThreatWidgetComponent->MarkRenderStateDirty();

		UE_LOG(LogTemp, Warning, TEXT("SlicePC: ThreatWidget created: %s"), *GetNameSafe(ThreatWidget));
	}

	if (!ThreatRenderTarget)
	{
		ThreatRenderTarget = ThreatWidgetComponent->GetRenderTarget();
		UE_LOG(LogTemp, Warning, TEXT("SlicePC: WidgetComponent RT=%s"), *GetNameSafe(ThreatRenderTarget));

		if (ThreatRenderTarget)
		{
			UE_LOG(LogTemp, Warning, TEXT("SlicePC: RT ready %s (%dx%d)"),
				*GetNameSafe(ThreatRenderTarget), ThreatRenderTarget->SizeX, ThreatRenderTarget->SizeY);

			ThreatStereoLayer->SetTexture(ThreatRenderTarget);
		}
	}
}

void ASlicePlayerController::BindToPawnHealth(APawn* InPawn)
{


	UnbindFromPawnHealth();

	if (!InPawn)
	{
		UE_LOG(LogTemp, Warning, TEXT("SlicePC: BindToPawnHealth - null pawn"));
		return;
	}
	UHealthComponent* HC = InPawn->FindComponentByClass<UHealthComponent>();
	if (!HC)
	{
		UE_LOG(LogTemp, Warning, TEXT("SlicePC: Pawn '%s' has NO HealthComponent!"), *GetNameSafe(InPawn));
		return;
	}
	
	UE_LOG(LogTemp, Warning, TEXT("SlicePC: Bound Health=%s on Pawn=%s"),
		*GetNameSafe(HC), *GetNameSafe(InPawn));

	BoundHealth = HC;
	if (!BoundHealth->OnHealthChanged.IsAlreadyBound(this, &ASlicePlayerController::HandlePawnHealthChanged))
	{
		BoundHealth->OnHealthChanged.AddDynamic(this, &ASlicePlayerController::HandlePawnHealthChanged);
	}
}

void ASlicePlayerController::UnbindFromPawnHealth()
{
	if (!BoundHealth) return;

	if (BoundHealth->OnHealthChanged.IsAlreadyBound(this, &ASlicePlayerController::HandlePawnHealthChanged))
	{
		BoundHealth->OnHealthChanged.RemoveDynamic(this, &ASlicePlayerController::HandlePawnHealthChanged);
	}
	BoundHealth = nullptr;
}

void ASlicePlayerController::HandlePawnHealthChanged(UHealthComponent* HealthComp, float NewHealth, float Delta, AActor* InstigatorActor)
{
	UE_LOG(LogTemp, Warning, TEXT("SlicePC: HealthChanged Delta=%.2f NewHealth=%.2f Instigator=%s bThreatUIEnabled=%d"),
		Delta, NewHealth, *GetNameSafe(InstigatorActor), bThreatUIEnabled ? 1 : 0);

	// Delta is (New - Old). Damage is negative delta.
	if (!bThreatUIEnabled)
	{
		UE_LOG(LogTemp, Warning, TEXT("SlicePC: HealthChanged - bThreatUIEnabled is FALSE, ignoring"));
		return;
	}
	if (Delta >= 0.0f)
	{
		UE_LOG(LogTemp, Warning, TEXT("SlicePC: HealthChanged - Delta >= 0 (healing), ignoring"));
		return;
	}
	if (!InstigatorActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("SlicePC: HealthChanged - No InstigatorActor, ignoring"));
		return;
	}

	// Convert damage magnitude to 0..1. Keep it simple for now:
	// big hits show stronger urgency; small hits still visible.
	const float DmgAbs = FMath::Abs(Delta);
	const float MaxH = (HealthComp && HealthComp->MaxHealth > 0.0f) ? HealthComp->MaxHealth : 100.0f;
	const float Damage01 = Clamp01(DmgAbs / FMath::Max(1.0f, MaxH));

	NotifyAttackedBy(InstigatorActor, Damage01);
}

bool ASlicePlayerController::GetViewpoint(FVector& OutLoc, FRotator& OutRot) const
{
	FVector L;
	FRotator R;
	GetPlayerViewPoint(L, R);
	OutLoc = L;
	OutRot = R;
	return true;
}

FVector2D ASlicePlayerController::SafeNorm2(const FVector2D& v, const FVector2D& fallback)
{
	FVector2D out = v;
	if (!out.Normalize())
	{
		return fallback;
	}
	return out;
}

FVector2D ASlicePlayerController::WorldDirToRingXY(const FVector& WorldDir, float ViewYawDeg) const
{
	// Convert world direction to ring-space 2D direction
	// HLSL uses: fwd = (0, -1), meaning -Y = forward (bottom of UV = front in VR)
	// So we need to negate Y to match
	const FRotator YawOnly(0.0f, ViewYawDeg, 0.0f);

	const FVector ForwardYaw = YawOnly.RotateVector(FVector::ForwardVector);
	const FVector RightYaw = YawOnly.RotateVector(FVector::RightVector);

	const float X = FVector::DotProduct(WorldDir, RightYaw);
	const float Y = FVector::DotProduct(WorldDir, ForwardYaw);

	// Negate Y to match HLSL convention where -Y = forward
	return SafeNorm2(FVector2D(X, -Y), FVector2D(0.0f, -1.0f));
}

void ASlicePlayerController::NotifyAttackedBy(AActor* Attacker, float Damage01)
{
	if (!Attacker)
	{
		UE_LOG(LogTemp, Warning, TEXT("SlicePC: NotifyAttackedBy - null attacker"));
		return;
	}

	FVector ViewLoc;
	FRotator ViewRot;
	GetViewpoint(ViewLoc, ViewRot);

	const FVector ToAttackerWorld = (Attacker->GetActorLocation() - ViewLoc).GetSafeNormal();
	const FVector2D DirXY = WorldDirToRingXY(ToAttackerWorld, ViewRot.Yaw);

	const float Strength = FMath::Max(AttackMinStrength, Clamp01(Damage01));
	PushAttackLobe(Attacker, DirXY, Strength);

	UE_LOG(LogTemp, Warning, TEXT("SlicePC: NotifyAttackedBy - Attacker=%s Damage01=%.2f Strength=%.2f RingDir=(%.2f,%.2f) [+X=Right, +Y=Front]"),
		*GetNameSafe(Attacker), Damage01, Strength, DirXY.X, DirXY.Y);

	// Critical: guarantee at least one redraw on a hit.
	bForceRedrawNextTick = true;
	TimeSinceAnyThreat = 0.0f;
}


void ASlicePlayerController::PushAttackLobe(AActor* Attacker, const FVector2D& DirXY, float Strength01)
{
	// If same attacker already exists, refresh it.
	if (Attack0.Attacker == Attacker)
	{
		Attack0.DirXY = DirXY;
		Attack0.Strength01 = FMath::Max(Attack0.Strength01, Strength01);
		Attack0.TimeLeft = AttackHoldSeconds;
		return;
	}
	if (Attack1.Attacker == Attacker)
	{
		Attack1.DirXY = DirXY;
		Attack1.Strength01 = FMath::Max(Attack1.Strength01, Strength01);
		Attack1.TimeLeft = AttackHoldSeconds;
		return;
	}

	// Replace the weaker / more expired slot.
	const bool bUseSlot0 = (Attack0.TimeLeft <= Attack1.TimeLeft);
	FAttackLobeRuntime& Slot = bUseSlot0 ? Attack0 : Attack1;

	Slot.Attacker = Attacker;
	Slot.DirXY = DirXY;
	Slot.Strength01 = Strength01;
	Slot.TimeLeft = AttackHoldSeconds;
}

void ASlicePlayerController::TickAttackLobes(float DeltaSeconds)
{
	auto TickOne = [&](FAttackLobeRuntime& L)
		{
			if (!L.Attacker.IsValid())
			{
				L.TimeLeft = 0.0f;
				L.Strength01 = 0.0f;
				return;
			}

			L.TimeLeft = FMath::Max(0.0f, L.TimeLeft - DeltaSeconds);

			// Decay strength smoothly
			if (AttackDecaySpeed > 0.0f)
			{
				const float a = 1.0f - FMath::Exp(-AttackDecaySpeed * DeltaSeconds);
				L.Strength01 = FMath::Lerp(L.Strength01, 0.0f, a);
			}
			else
			{
				// Linear to zero over hold time
				const float t = (AttackHoldSeconds > 0.0f) ? (L.TimeLeft / AttackHoldSeconds) : 0.0f;
				L.Strength01 *= t;
			}

			if (L.TimeLeft <= 0.0f || L.Strength01 <= KINDA_SMALL_NUMBER)
			{
				L.Attacker = nullptr;
				L.TimeLeft = 0.0f;
				L.Strength01 = 0.0f;
			}
		};

	TickOne(Attack0);
	TickOne(Attack1);
}

void ASlicePlayerController::BuildThreatFromAttacks(FVector4& OutThreat0, FVector4& OutThreat1, float& OutUrgency01) const
{
	OutThreat0 = FVector4(0.0f, 1.0f, AttackConeHalfAngleDeg, 0.0f);
	OutThreat1 = FVector4(0.0f, 1.0f, AttackConeHalfAngleDeg, 0.0f);

	if (Attack0.Strength01 > 0.0f)
	{
		OutThreat0 = FVector4(Attack0.DirXY.X, Attack0.DirXY.Y, AttackConeHalfAngleDeg, Clamp01(Attack0.Strength01));
	}

	if (Attack1.Strength01 > 0.0f)
	{
		OutThreat1 = FVector4(Attack1.DirXY.X, Attack1.DirXY.Y, AttackConeHalfAngleDeg, Clamp01(Attack1.Strength01));
	}

	const float MaxStrength = FMath::Max(OutThreat0.W, OutThreat1.W);

	// ✅ Urgency is a "mode weight" to favor attack coloring, not the strength itself.
	// If there is any attack lobe at all, bias strongly toward attack color.
	OutUrgency01 = (MaxStrength > 0.0f) ? 1.0f : 0.0f;
}



FVector4 ASlicePlayerController::SanitizeThreatPacked(const FVector4& InPacked)
{
	const FVector2D fwd(0.0f, 1.0f);
	const FVector2D dir = SafeNorm2(FVector2D(InPacked.X, InPacked.Y), fwd);
	const float cone = FMath::Clamp(InPacked.Z, 1.0f, 90.0f);
	const float strength = Clamp01(InPacked.W);
	return FVector4(dir.X, dir.Y, cone, strength);
}

bool ASlicePlayerController::IsMeaningfullyDifferent(
	const FVector4& A0, const FVector4& A1, float AI, float AU, float AO, float AOS,
	const FVector4& B0, const FVector4& B1, float BI, float BU, float BO, float BOS
) const
{
	const FVector2D A0d(A0.X, A0.Y), B0d(B0.X, B0.Y);
	const FVector2D A1d(A1.X, A1.Y), B1d(B1.X, B1.Y);

	if ((A0d - B0d).Size() > EpsilonDir) return true;
	if ((A1d - B1d).Size() > EpsilonDir) return true;

	if (FMath::Abs(A0.Z - B0.Z) > EpsilonAngleDeg) return true;
	if (FMath::Abs(A1.Z - B1.Z) > EpsilonAngleDeg) return true;

	if (FMath::Abs(A0.W - B0.W) > EpsilonStrength) return true;
	if (FMath::Abs(A1.W - B1.W) > EpsilonStrength) return true;

	if (FMath::Abs(AI - BI) > EpsilonStrength) return true;
	if (FMath::Abs(AU - BU) > EpsilonStrength) return true;
	if (FMath::Abs(AO - BO) > EpsilonStrength) return true;
	if (FMath::Abs(AOS - BOS) > EpsilonStrength) return true;

	return false;
}

void ASlicePlayerController::SetThreatState(
	const FVector4& Threat0Packed,
	const FVector4& Threat1Packed,
	float Intensity01,
	float Urgency01,
	float Omni01In,
	float OmniScale01In
)
{
	if (!bThreatUIEnabled) return;

	CreateThreatUIIfNeeded();
	if (!ThreatWidget || !ThreatWidgetComponent) return;

	TargetThreat0 = SanitizeThreatPacked(Threat0Packed);
	TargetThreat1 = SanitizeThreatPacked(Threat1Packed);
	TargetIntensity = Clamp01(Intensity01);
	TargetUrgency = Clamp01(Urgency01);
	TargetOmni = Clamp01(Omni01In);
	TargetOmniScale = FMath::Max(0.0f, OmniScale01In);

	bHasPending = true;

	// If smoothing off and uncapped, we can apply immediately, still epsilon gated.
	if (SmoothingSpeed <= 0.0f && MaxRedrawHz <= 0.0f)
	{
		if (IsMeaningfullyDifferent(
			AppliedThreat0, AppliedThreat1, AppliedIntensity, AppliedUrgency, AppliedOmni, AppliedOmniScale,
			TargetThreat0, TargetThreat1, TargetIntensity, TargetUrgency, TargetOmni, TargetOmniScale))
		{
			AppliedThreat0 = TargetThreat0;
			AppliedThreat1 = TargetThreat1;
			AppliedIntensity = TargetIntensity;
			AppliedUrgency = TargetUrgency;
			AppliedOmni = TargetOmni;
			AppliedOmniScale = TargetOmniScale;

			ApplyToWidgetAndRedraw(AppliedThreat0, AppliedThreat1, AppliedIntensity, AppliedUrgency, AppliedOmni, AppliedOmniScale);
		}
		bHasPending = false;
	}
}

void ASlicePlayerController::TickSmoothingAndRedraw(float DeltaSeconds)
{
	if (!bHasPending || !ThreatWidget || !ThreatWidgetComponent) return;

	const float Interval = (MaxRedrawHz > 0.0f) ? (1.0f / MaxRedrawHz) : 0.0f;
	// Allow bForceRedrawNextTick to bypass rate limiting
	if (Interval > 0.0f && !bForceRedrawNextTick)
	{
		RedrawAccumulator += DeltaSeconds;
		if (RedrawAccumulator < Interval) return;
		RedrawAccumulator = 0.0f;
	}
	else if (bForceRedrawNextTick)
	{
		RedrawAccumulator = 0.0f; // Reset accumulator when forcing
	}

	FVector4 New0 = TargetThreat0;
	FVector4 New1 = TargetThreat1;
	float NewI = TargetIntensity;
	float NewU = TargetUrgency;
	float NewO = TargetOmni;
	float NewOS = TargetOmniScale;

	if (SmoothingSpeed > 0.0f)
	{
		const float a = 1.0f - FMath::Exp(-SmoothingSpeed * DeltaSeconds);
		const FVector2D fwd(0.0f, 1.0f);

		FVector2D d0 = SafeNorm2(FVector2D(
			FMath::Lerp(AppliedThreat0.X, New0.X, a),
			FMath::Lerp(AppliedThreat0.Y, New0.Y, a)
		), fwd);

		FVector2D d1 = SafeNorm2(FVector2D(
			FMath::Lerp(AppliedThreat1.X, New1.X, a),
			FMath::Lerp(AppliedThreat1.Y, New1.Y, a)
		), fwd);

		New0.X = d0.X; New0.Y = d0.Y;
		New1.X = d1.X; New1.Y = d1.Y;

		New0.Z = FMath::Lerp(AppliedThreat0.Z, New0.Z, a);
		New1.Z = FMath::Lerp(AppliedThreat1.Z, New1.Z, a);
		New0.W = FMath::Lerp(AppliedThreat0.W, New0.W, a);
		New1.W = FMath::Lerp(AppliedThreat1.W, New1.W, a);

		NewI = FMath::Lerp(AppliedIntensity, NewI, a);
		NewU = FMath::Lerp(AppliedUrgency, NewU, a);
		NewO = FMath::Lerp(AppliedOmni, NewO, a);
		NewOS = FMath::Lerp(AppliedOmniScale, NewOS, a);
	}

	// Bypass epsilon check if forcing redraw
	if (!bForceRedrawNextTick && !IsMeaningfullyDifferent(
		AppliedThreat0, AppliedThreat1, AppliedIntensity, AppliedUrgency, AppliedOmni, AppliedOmniScale,
		New0, New1, NewI, NewU, NewO, NewOS))
	{
		// Stop pending once we're within eps of target (important for “avoid redraws entirely” goal)
		if (SmoothingSpeed > 0.0f && !IsMeaningfullyDifferent(
			New0, New1, NewI, NewU, NewO, NewOS,
			TargetThreat0, TargetThreat1, TargetIntensity, TargetUrgency, TargetOmni, TargetOmniScale))
		{
			bHasPending = false;
		}
		return;
	}

	AppliedThreat0 = New0;
	AppliedThreat1 = New1;
	AppliedIntensity = NewI;
	AppliedUrgency = NewU;
	AppliedOmni = NewO;
	AppliedOmniScale = NewOS;

	ApplyToWidgetAndRedraw(AppliedThreat0, AppliedThreat1, AppliedIntensity, AppliedUrgency, AppliedOmni, AppliedOmniScale);

	// Clear the force flag after we've done the redraw
	bForceRedrawNextTick = false;

	if (SmoothingSpeed > 0.0f && !IsMeaningfullyDifferent(
		AppliedThreat0, AppliedThreat1, AppliedIntensity, AppliedUrgency, AppliedOmni, AppliedOmniScale,
		TargetThreat0, TargetThreat1, TargetIntensity, TargetUrgency, TargetOmni, TargetOmniScale))
	{
		bHasPending = false;
	}
}

void ASlicePlayerController::ApplyToWidgetAndRedraw(
	const FVector4& Threat0Packed,
	const FVector4& Threat1Packed,
	float Intensity01,
	float Urgency01,
	float Omni01In,
	float OmniScale01In
)
{
	if (!ThreatWidget)
	{
		UE_LOG(LogTemp, Warning, TEXT("SlicePC: ApplyToWidgetAndRedraw - ThreatWidget is NULL!"));
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("SlicePC: ApplyToWidgetAndRedraw - T0=(%.2f,%.2f,%.1f,%.2f) T1=(%.2f,%.2f,%.1f,%.2f) I=%.2f U=%.2f O=%.2f OS=%.2f"),
		Threat0Packed.X, Threat0Packed.Y, Threat0Packed.Z, Threat0Packed.W,
		Threat1Packed.X, Threat1Packed.Y, Threat1Packed.Z, Threat1Packed.W,
		Intensity01, Urgency01, Omni01In, OmniScale01In);

	ThreatWidget->SetThreatParams(Threat0Packed, Threat1Packed, Intensity01, Urgency01, Omni01In, OmniScale01In);

	if (ThreatWidgetComponent)
	{
		ThreatWidgetComponent->RequestRedraw();
	}
}
