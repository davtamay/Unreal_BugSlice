#include "ANS_PunchContact.h"

#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

// --- ADD: include your target class so we can call BeginPunchWindow/EndPunchWindow
#include "RaceConditionTarget.h"

TMap<TWeakObjectPtr<UNiagaraComponent>, float> UANS_PunchContact::ElapsedByComponent;

FName UANS_PunchContact::MakeComponentTag(const USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation)
{
	const FString TagStr = FString::Printf(TEXT("ANS_PunchContact_%s_%s"),
		*GetNameSafe(MeshComp),
		*GetNameSafe(Animation));
	return FName(*TagStr);
}

UNiagaraComponent* UANS_PunchContact::FindTaggedNiagara(USkeletalMeshComponent* MeshComp, const FName Tag)
{
	if (!MeshComp) return nullptr;

	TInlineComponentArray<UNiagaraComponent*> NiagaraComps;
	if (AActor* Owner = MeshComp->GetOwner())
	{
		Owner->GetComponents(NiagaraComps);
		for (int32 i = NiagaraComps.Num() - 1; i >= 0; --i)
		{
			UNiagaraComponent* C = NiagaraComps[i];
			if (C && C->ComponentHasTag(Tag))
			{
				return C;
			}
		}
	}
	return nullptr;
}

FVector UANS_PunchContact::GetBoneWorldLocationSafe(USkeletalMeshComponent* MeshComp, const FName BoneName)
{
	if (!MeshComp) return FVector::ZeroVector;

	const int32 BoneIdx = MeshComp->GetBoneIndex(BoneName);
	if (BoneIdx == INDEX_NONE)
	{
		return MeshComp->GetComponentLocation();
	}
	return MeshComp->GetBoneLocation(BoneName);
}

void UANS_PunchContact::PushUserParams(
	UNiagaraComponent* NiagaraComp,
	USkeletalMeshComponent* MeshComp,
	const FName InPelvisBone,
	const FName InHandLBone,
	const FName InHandRBone,
	const FName ParamPelvis,
	const FName ParamHandL,
	const FName ParamHandR)
{
	if (!NiagaraComp || !MeshComp) return;

	const FVector Pelvis = GetBoneWorldLocationSafe(MeshComp, InPelvisBone);
	const FVector HandL = GetBoneWorldLocationSafe(MeshComp, InHandLBone);
	const FVector HandR = GetBoneWorldLocationSafe(MeshComp, InHandRBone);

	NiagaraComp->SetVariableVec3(ParamPelvis, Pelvis);
	NiagaraComp->SetVariableVec3(ParamHandL, HandL);
	NiagaraComp->SetVariableVec3(ParamHandR, HandR);
}

float UANS_PunchContact::GetAndAdvanceElapsed(UNiagaraComponent* NiagaraComp, float DeltaSeconds)
{
	if (!NiagaraComp) return 0.0f;

	const TWeakObjectPtr<UNiagaraComponent> Key(NiagaraComp);
	float& Elapsed = ElapsedByComponent.FindOrAdd(Key);
	Elapsed += FMath::Max(0.0f, DeltaSeconds);
	return Elapsed;
}

void UANS_PunchContact::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration)
{
	if (!MeshComp || !NiagaraSystem)
	{
		return;
	}

	// --- ADD: open the gameplay punch window on the owning target (if applicable)
	if (AActor* Owner = MeshComp->GetOwner())
	{
		if (ARaceConditionTarget* Target = Cast<ARaceConditionTarget>(Owner))
		{
			Target->BeginPunchWindow();
		}
	}

	const FName Tag = MakeComponentTag(MeshComp, Animation);

	// If something is already alive from a previous run, kill it.
	if (UNiagaraComponent* Existing = FindTaggedNiagara(MeshComp, Tag))
	{
		Existing->DeactivateImmediate();
		Existing->DestroyComponent();
		ElapsedByComponent.Remove(Existing);
	}

	UNiagaraComponent* Spawned = nullptr;

	if (bAttachToSocket)
	{
		Spawned = UNiagaraFunctionLibrary::SpawnSystemAttached(
			NiagaraSystem,
			MeshComp,
			AttachSocketOrBone,
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			EAttachLocation::SnapToTarget,
			true,
			true,
			ENCPoolMethod::None,
			true
		);
	}
	else
	{
		const FTransform SocketXform = MeshComp->GetSocketTransform(AttachSocketOrBone, RTS_World);
		Spawned = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			MeshComp->GetWorld(),
			NiagaraSystem,
			SocketXform.GetLocation(),
			SocketXform.Rotator(),
			SocketXform.GetScale3D(),
			true,
			true,
			ENCPoolMethod::None,
			true
		);
	}

	if (!Spawned)
	{
		return;
	}

	Spawned->ComponentTags.Add(Tag);

	// Prime param values immediately (so your system isn’t “empty” on frame 0).
	PushUserParams(Spawned, MeshComp, PelvisBone, HandLBone, HandRBone, UserParam_Pelvis, UserParam_HandL, UserParam_HandR);

	// Initialize alpha at begin.
	const float StartAlpha = bStateAlphaIncrease ? 0.0f : 1.0f;
	Spawned->SetVariableFloat(UserParam_StateAlpha, StartAlpha * StateAlphaScale);

	// Reset elapsed tracking.
	ElapsedByComponent.Add(Spawned, 0.0f);
}

void UANS_PunchContact::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime)
{
	if (!MeshComp || !NiagaraSystem)
	{
		return;
	}

	const FName Tag = MakeComponentTag(MeshComp, Animation);
	UNiagaraComponent* Spawned = FindTaggedNiagara(MeshComp, Tag);
	if (!Spawned)
	{
		return;
	}

	// Keep the user params “live”.
	PushUserParams(Spawned, MeshComp, PelvisBone, HandLBone, HandRBone, UserParam_Pelvis, UserParam_HandL, UserParam_HandR);

	const float Elapsed = GetAndAdvanceElapsed(Spawned, FrameDeltaTime);

	const float Raw = FMath::Clamp(Elapsed, 0.0f, 1.0f);
	const float Eased = Raw * Raw * (3.f - 2.f * Raw);

	const float Alpha = bStateAlphaIncrease ? Eased : (1.0f - Eased);
	Spawned->SetVariableFloat(UserParam_StateAlpha, Alpha * StateAlphaScale);
}

void UANS_PunchContact::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation)
{
	if (!MeshComp) return;

	// --- ADD: close the gameplay punch window on the owning target (if applicable)
	if (AActor* Owner = MeshComp->GetOwner())
	{
		if (ARaceConditionTarget* Target = Cast<ARaceConditionTarget>(Owner))
		{
			Target->EndPunchWindow();
		}
	}

	const FName Tag = MakeComponentTag(MeshComp, Animation);
	if (UNiagaraComponent* Spawned = FindTaggedNiagara(MeshComp, Tag))
	{
		const float EndAlpha = bStateAlphaIncrease ? 1.0f : 0.0f;
		Spawned->SetVariableFloat(UserParam_StateAlpha, EndAlpha * StateAlphaScale);

		Spawned->Deactivate();
		Spawned->DestroyComponent();
		ElapsedByComponent.Remove(Spawned);
	}
}
