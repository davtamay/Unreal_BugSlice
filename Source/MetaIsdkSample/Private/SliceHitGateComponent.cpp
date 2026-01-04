#include "SliceHitGateComponent.h"
#include "Engine/World.h"

USliceHitGateComponent::USliceHitGateComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void USliceHitGateComponent::ResetAll()
{
	KeyStates.Reset();
}

void USliceHitGateComponent::ResetKey(const UObject* KeyObject)
{
	if (!KeyObject) return;
	KeyStates.Remove(KeyObject);
}

FVector USliceHitGateComponent::SafeNormal(const FVector& V)
{
	return V.IsNearlyZero() ? FVector::UpVector : V.GetSafeNormal();
}

bool USliceHitGateComponent::PassesSpeedGate(const FSliceContext& Context, FString& OutReason) const
{
	if (!bRequireMinSpeed) return true;
	if (Context.BladeSpeedCmPerSec >= MinSpeedCmPerSec) return true;

	OutReason = FString::Printf(TEXT("Blade speed %.1f < MinSpeed %.1f"),
		Context.BladeSpeedCmPerSec, MinSpeedCmPerSec);
	return false;
}

bool USliceHitGateComponent::PassesCooldownGate(const FSliceGateKeyState& State, double NowSec, FString& OutReason) const
{
	if (HitCooldownSeconds <= 0.0f) return true;
	if (State.LastAcceptedTimeSec < 0.0) return true;

	const double Elapsed = NowSec - State.LastAcceptedTimeSec;
	if (Elapsed >= HitCooldownSeconds) return true;

	OutReason = FString::Printf(TEXT("Cooldown %.3fs remaining"), (float)(HitCooldownSeconds - Elapsed));
	return false;
}

bool USliceHitGateComponent::PassesAntiSpamGate(const FSliceGateKeyState& State, const FSliceContext& Context, FString& OutReason) const
{
	if (!State.bHasAccepted) return true;

	if (MinHitSeparationCm <= 0.0f) return true;

	const float DistSq = FVector::DistSquared(State.LastAcceptedHitLocation, Context.HitLocation);
	if (DistSq >= FMath::Square(MinHitSeparationCm)) return true;

	const FVector PrevN = SafeNormal(State.LastAcceptedSliceNormal);
	const FVector CurN = SafeNormal(Context.SliceNormal);

	float Dot = FVector::DotProduct(PrevN, CurN);
	Dot = FMath::Clamp(Dot, -1.0f, 1.0f);

	if ((1.0f - Dot) >= MinNormalDotChange) return true;

	OutReason = TEXT("Anti-spam: too close to previous hit with similar swing normal");
	return false;
}

FSliceGateDecision USliceHitGateComponent::TryAccept(
	const FSliceContext& InContext,
	const UObject* KeyObject,
	const UPrimitiveComponent* RequiredHitComponent,
	const UPrimitiveComponent* RedirectFromComponent,
	const UPrimitiveComponent* RedirectToComponent
)
{
	FSliceGateDecision D;

	// 1) Must have some hit component
	if (!InContext.HitComponent)
	{
		D.Result = ESliceGateResult::Rejected_NoHitComponent;
		D.Reason = TEXT("No hit component in context");
		return D;
	}

	// 2) Make a working copy we can redirect
	FSliceContext Working = InContext;

	// Optional redirect (e.g. core -> shell while shell alive)
	if (RedirectFromComponent && RedirectToComponent && Working.HitComponent == RedirectFromComponent)
	{
		Working.HitComponent = const_cast<UPrimitiveComponent*>(RedirectToComponent);
	}

	// 3) Enforce required component if provided
	if (RequiredHitComponent && Working.HitComponent != RequiredHitComponent)
	{
		D.Result = ESliceGateResult::Rejected_WrongComponent;
		D.Reason = FString::Printf(TEXT("Hit %s but required %s"),
			*GetNameSafe(Working.HitComponent),
			*GetNameSafe(RequiredHitComponent));
		return D;
	}

	// Choose key bucket (per-target is typical)
	const UObject* EffectiveKey = KeyObject ? KeyObject : GetOwner();
	TWeakObjectPtr<const UObject> KeyPtr(EffectiveKey);

	FSliceGateKeyState& State = KeyStates.FindOrAdd(KeyPtr);

	const double Now = FPlatformTime::Seconds();

	// 4) Speed gate
	{
		FString Why;
		if (!PassesSpeedGate(Working, Why))
		{
			D.Result = ESliceGateResult::Rejected_MinSpeed;
			D.Reason = Why;
			return D;
		}
	}

	// 5) Cooldown gate (based on last accepted hit)
	{
		FString Why;
		if (!PassesCooldownGate(State, Now, Why))
		{
			D.Result = ESliceGateResult::Rejected_Cooldown;
			D.Reason = Why;
			return D;
		}
	}

	// 6) Anti-spam gate
	{
		FString Why;
		if (!PassesAntiSpamGate(State, Working, Why))
		{
			D.Result = ESliceGateResult::Rejected_AntiSpam;
			D.Reason = Why;
			return D;
		}
	}

	// ✅ ACCEPTED: update stored state
	State.LastAcceptedTimeSec = Now;
	State.LastAcceptedHitLocation = Working.HitLocation;
	State.LastAcceptedSliceNormal = SafeNormal(Working.SliceNormal);
	State.bHasAccepted = true;

	D.Result = ESliceGateResult::Accepted;
	D.Reason = TEXT("Accepted");
	D.AcceptedContext = Working;
	return D;
}
