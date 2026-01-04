#include "HandPoseDetectorComponent.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Actor.h"
#include "Components/SkinnedMeshComponent.h"

UHandPoseDetectorComponent::UHandPoseDetectorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UHandPoseDetectorComponent::BeginPlay()
{
	Super::BeginPlay();
	EnsureHandMesh();
}

void UHandPoseDetectorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!EnsureHandMesh())
	{
		SetPoseState(EHandPoseState::Unknown);
		return;
	}

	const float RawOpenness = ComputeRawOpenness(HandMesh);
	if (!FMath::IsFinite(RawOpenness))
	{
		SetPoseState(EHandPoseState::Unknown);
		return;
	}

	const float Alpha = 1.0f - FMath::Exp(-SmoothingSpeed * FMath::Max(DeltaTime, KINDA_SMALL_NUMBER));
	SmoothedOpenness = FMath::Lerp(SmoothedOpenness, RawOpenness, Alpha);
	SmoothedOpenness = FMath::Clamp(SmoothedOpenness, 0.0f, 1.0f);

	UpdatePoseStateFromOpenness(SmoothedOpenness);

	if (bDebugDraw && HandMesh)
	{
		const FVector Palm = GetBoneWorldLocation(HandMesh, PalmBoneName);
		FString StateStr = TEXT("Unknown");
		if (PoseState == EHandPoseState::Fist) StateStr = TEXT("FIST");
		else if (PoseState == EHandPoseState::Open) StateStr = TEXT("OPEN");

		const FString Msg = FString::Printf(TEXT("%s  Openness=%.2f"), *StateStr, SmoothedOpenness);
		DrawDebugString(GetWorld(), Palm + FVector(0, 0, 6), Msg, nullptr, FColor::White, 0.0f, false, DebugTextScale);
	}
}

bool UHandPoseDetectorComponent::EnsureHandMesh()
{
	if (HandMesh && HasRequiredBones(HandMesh))
	{
		return true;
	}

	if (!bAutoFindHandMeshIfNull)
	{
		return false;
	}

	AActor* Owner = GetOwner();
	if (!Owner) return false;

	USceneComponent* SearchRoot = GetAttachParent();
	if (!SearchRoot) SearchRoot = Owner->GetRootComponent();

	TArray<USceneComponent*> Stack;
	Stack.Add(SearchRoot);

	while (Stack.Num() > 0)
	{
		USceneComponent* Node = Stack.Pop(false);
		if (!Node) continue;

		if (USkinnedMeshComponent* Skinned = Cast<USkinnedMeshComponent>(Node))
		{
			if (HasRequiredBones(Skinned))
			{
				HandMesh = Skinned;
				return true;
			}
		}

		for (USceneComponent* Child : Node->GetAttachChildren())
		{
			Stack.Add(Child);
		}
	}

	return HandMesh && HasRequiredBones(HandMesh);
}

bool UHandPoseDetectorComponent::HasRequiredBones(USkinnedMeshComponent* Mesh) const
{
	if (!Mesh) return false;
	return Mesh->GetBoneIndex(PalmBoneName) != INDEX_NONE &&
		Mesh->GetBoneIndex(IndexTipBoneName) != INDEX_NONE &&
		Mesh->GetBoneIndex(MiddleTipBoneName) != INDEX_NONE &&
		Mesh->GetBoneIndex(RingTipBoneName) != INDEX_NONE &&
		Mesh->GetBoneIndex(LittleTipBoneName) != INDEX_NONE;
}

FVector UHandPoseDetectorComponent::GetBoneWorldLocation(USkinnedMeshComponent* Mesh, const FName& BoneName) const
{
	return Mesh->GetBoneLocation(BoneName, EBoneSpaces::WorldSpace);
}

float UHandPoseDetectorComponent::ComputeRawOpenness(USkinnedMeshComponent* Mesh) const
{
	if (!Mesh || !HasRequiredBones(Mesh) || OpenHandReferenceDistanceCm <= KINDA_SMALL_NUMBER)
	{
		return NAN;
	}

	const FVector Palm = GetBoneWorldLocation(Mesh, PalmBoneName);

	const float D0 = FVector::Distance(Palm, GetBoneWorldLocation(Mesh, IndexTipBoneName));
	const float D1 = FVector::Distance(Palm, GetBoneWorldLocation(Mesh, MiddleTipBoneName));
	const float D2 = FVector::Distance(Palm, GetBoneWorldLocation(Mesh, RingTipBoneName));
	const float D3 = FVector::Distance(Palm, GetBoneWorldLocation(Mesh, LittleTipBoneName));

	const float Avg = (D0 + D1 + D2 + D3) * 0.25f;
	return FMath::Clamp(Avg / OpenHandReferenceDistanceCm, 0.0f, 1.0f);
}

void UHandPoseDetectorComponent::UpdatePoseStateFromOpenness(float Openness01)
{
	switch (PoseState)
	{
	case EHandPoseState::Fist:
		if (Openness01 >= FistExitThreshold)
		{
			if (Openness01 >= OpenEnterThreshold) SetPoseState(EHandPoseState::Open);
			else SetPoseState(EHandPoseState::Unknown);
		}
		break;

	case EHandPoseState::Open:
		if (Openness01 <= OpenExitThreshold)
		{
			if (Openness01 <= FistEnterThreshold) SetPoseState(EHandPoseState::Fist);
			else SetPoseState(EHandPoseState::Unknown);
		}
		break;

	case EHandPoseState::Unknown:
	default:
		if (Openness01 <= FistEnterThreshold) SetPoseState(EHandPoseState::Fist);
		else if (Openness01 >= OpenEnterThreshold) SetPoseState(EHandPoseState::Open);
		break;
	}
}

void UHandPoseDetectorComponent::SetPoseState(EHandPoseState NewState)
{
	if (PoseState == NewState) return;
	PoseState = NewState;
	OnPoseStateChanged.Broadcast(PoseState);
}
