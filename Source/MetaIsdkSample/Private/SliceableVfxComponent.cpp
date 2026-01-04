#include "SliceableVfxComponent.h"

#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/World.h"

static const FName NAME_UserHitColor(TEXT("User_HitColor"));
static const FName NAME_UserHitIntensity(TEXT("User_HitIntensity"));
static const FName NAME_UserRingScale(TEXT("User_RingScale"));
static const FName NAME_UserSliceNormal(TEXT("User_SliceNormal"));

USliceableVfxComponent::USliceableVfxComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// Sensible defaults so something shows up if your Niagara reads these user params.
	StyleHitAccepted.HitColor = FLinearColor(0.35f, 0.90f, 1.0f, 1.0f);
	StyleHitAccepted.HitIntensity = 1.4f;
	StyleHitAccepted.RingScale = 0.6f;

	StyleHitRejected.HitColor = FLinearColor(1.0f, 0.15f, 0.15f, 1.0f);
	StyleHitRejected.HitIntensity = 0.8f;
	StyleHitRejected.RingScale = 0.45f;

	StyleReturnedHit.HitColor = FLinearColor(1.0f, 0.85f, 0.25f, 1.0f);
	StyleReturnedHit.HitIntensity = 1.8f;
	StyleReturnedHit.RingScale = 0.75f;

	StyleShellBreak.HitColor = FLinearColor(1.0f, 0.35f, 0.15f, 1.0f);
	StyleShellBreak.HitIntensity = 1.9f;
	StyleShellBreak.RingScale = 0.9f;

	StyleDestroyed.HitColor = FLinearColor(0.85f, 0.95f, 1.0f, 1.0f);
	StyleDestroyed.HitIntensity = 2.0f;
	StyleDestroyed.RingScale = 1.0f;
}

UNiagaraSystem* USliceableVfxComponent::SelectSystem(ESliceVfxEvent Event) const
{
	switch (Event)
	{
	case ESliceVfxEvent::HitAccepted: return VfxHitAccepted;
	case ESliceVfxEvent::HitRejected: return VfxHitRejected;
	case ESliceVfxEvent::ReturnedHit: return VfxReturnedHit;
	case ESliceVfxEvent::ShellBreak:  return VfxShellBreak;
	case ESliceVfxEvent::Destroyed:   return VfxDestroyed;
	default: return VfxHitAccepted;
	}
}

const FSliceVfxStyle& USliceableVfxComponent::SelectStyle(ESliceVfxEvent Event) const
{
	switch (Event)
	{
	case ESliceVfxEvent::HitAccepted: return StyleHitAccepted;
	case ESliceVfxEvent::HitRejected: return StyleHitRejected;
	case ESliceVfxEvent::ReturnedHit: return StyleReturnedHit;
	case ESliceVfxEvent::ShellBreak:  return StyleShellBreak;
	case ESliceVfxEvent::Destroyed:   return StyleDestroyed;
	default: return StyleHitAccepted;
	}
}

void USliceableVfxComponent::ApplyUserParams(
	UNiagaraComponent* NiagaraComp,
	const FSliceVfxStyle& Style,
	const FVector& SliceNormal
) const
{
	if (!NiagaraComp) return;

	const FVector N = SliceNormal.IsNearlyZero() ? FVector::UpVector : SliceNormal.GetSafeNormal();

	NiagaraComp->SetVariableLinearColor(NAME_UserHitColor, Style.HitColor);
	NiagaraComp->SetVariableFloat(NAME_UserHitIntensity, Style.HitIntensity);
	NiagaraComp->SetVariableFloat(NAME_UserRingScale, Style.RingScale);
	NiagaraComp->SetVariableVec3(NAME_UserSliceNormal, N);
}

UNiagaraComponent* USliceableVfxComponent::SpawnAndApply(
	UNiagaraSystem* System,
	const FVector& Location,
	const FVector& Normal,
	const FSliceVfxStyle& Style
) const
{
	if (!System) return nullptr;

	UWorld* World = GetWorld();
	if (!World) return nullptr;

	FVector ViewLoc = FVector::ZeroVector;
	FRotator ViewRot = FRotator::ZeroRotator;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0))
	{
		PC->GetPlayerViewPoint(ViewLoc, ViewRot);
	}

	const FVector N = Normal.IsNearlyZero() ? FVector::UpVector : Normal.GetSafeNormal();
	const FVector ToCamera = (ViewLoc - Location).GetSafeNormal();
	const FVector CameraBias = ToCamera.IsNearlyZero() ? FVector::ZeroVector : (ToCamera * Style.CameraPushCm);

	const FVector SpawnLoc = Location + (N * Style.NormalPushCm) + CameraBias;
	const FRotator SpawnRot = N.Rotation();

	UNiagaraComponent* NC = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
		World, System, SpawnLoc, SpawnRot, FVector(1.0f),
		true, true, ENCPoolMethod::AutoRelease
	);

	ApplyUserParams(NC, Style, N);
	return NC;
}

UNiagaraComponent* USliceableVfxComponent::PlaySliceVfx(const FSliceContext& Context, ESliceVfxEvent Event)
{
	const FVector N = Context.SliceNormal.IsNearlyZero() ? FVector::UpVector : Context.SliceNormal.GetSafeNormal();
	return SpawnAndApply(SelectSystem(Event), Context.HitLocation, N, SelectStyle(Event));
}

UNiagaraComponent* USliceableVfxComponent::PlayVfxAtLocation(const FVector& Location, const FVector& Normal, ESliceVfxEvent Event)
{
	return SpawnAndApply(SelectSystem(Event), Location, Normal, SelectStyle(Event));
}
