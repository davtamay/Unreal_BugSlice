#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "ANS_PunchContact.generated.h"

UCLASS(DisplayName = "ANS_PunchContact (C++)")
class METAISDKSAMPLE_API UANS_PunchContact : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	// Niagara system to spawn for the duration of the notify.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|Niagara")
	TObjectPtr<UNiagaraSystem> NiagaraSystem = nullptr;

	// Where to attach the Niagara system (socket preferred). If the socket doesn't exist, it will still try to attach by bone name.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|Attach")
	FName AttachSocketOrBone = TEXT("PunchContactSocket");

	// Optional: If you want the effect to follow the mesh but not be stuck to the socket, set this false and we’ll just spawn at socket location.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|Attach")
	bool bAttachToSocket = true;

	// Bones used to drive User.HandL / User.HandR / User.Pelvis.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|UserParams")
	FName PelvisBone = TEXT("Hips");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|UserParams")
	FName HandLBone = TEXT("LeftHand");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|UserParams")
	FName HandRBone = TEXT("RightHand");

	// Niagara user parameter names (must match what your Niagara system expects).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|UserParams")
	FName UserParam_Pelvis = TEXT("User.Pelvis");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|UserParams")
	FName UserParam_HandL = TEXT("User.HandL");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|UserParams")
	FName UserParam_HandR = TEXT("User.HandR");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|UserParams")
	FName UserParam_StateAlpha = TEXT("User.StateAlpha");

	// If true: StateAlpha goes 0->1 across notify. If false: 1->0.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|StateAlpha")
	bool bStateAlphaIncrease = true;

	// Optional multiplier on StateAlpha (lets you keep your material math but adjust final intensity here).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PunchContact|StateAlpha")
	float StateAlphaScale = 1.0f;

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration) override;
	virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation) override;


private:
	static FName MakeComponentTag(const USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation);

	static UNiagaraComponent* FindTaggedNiagara(USkeletalMeshComponent* MeshComp, const FName Tag);

	static FVector GetBoneWorldLocationSafe(USkeletalMeshComponent* MeshComp, const FName BoneName);
	static void PushUserParams(UNiagaraComponent* NiagaraComp, USkeletalMeshComponent* MeshComp,
		const FName PelvisBone, const FName HandLBone, const FName HandRBone,
		const FName ParamPelvis, const FName ParamHandL, const FName ParamHandR);

	// We store elapsed time per spawned component via a lightweight approach:
	// Use NiagaraComponent's CustomTimeDilation as a scratch channel? No.
	// Instead: store elapsed in a component tag "Elapsed=xx" is messy.
	// Best practical approach: accumulate in a transient map keyed by component pointer.
	static TMap<TWeakObjectPtr<UNiagaraComponent>, float> ElapsedByComponent;
	static float GetAndAdvanceElapsed(UNiagaraComponent* NiagaraComp, float DeltaSeconds);
};
