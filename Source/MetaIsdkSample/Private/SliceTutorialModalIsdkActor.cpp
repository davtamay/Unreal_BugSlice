#include "SliceTutorialModalIsdkActor.h"

#include "Components/WidgetComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Blueprint/UserWidget.h"
#include "Components/WidgetComponent.h"

#include "SliceSpawnSubsystem.h"
#include "SliceTargetArchetype.h"
#include "SliceHUD.h"
#include "SliceTutorialWidgetInterface.h"

// Meta ISDK
#include "IsdkInteractableWidgetComponent.h"
#include "Interaction/IsdkPokeInteractable.h"
#include "Interaction/IsdkRayInteractable.h"

ASliceTutorialModalIsdkActor::ASliceTutorialModalIsdkActor()
{
	PrimaryActorTick.bCanEverTick = false;

	ReusedWidgetRoot = CreateDefaultSubobject<UIsdkInteractableWidgetComponent>(TEXT("IsdkInteractableWidgetRoot"));
	SetRootComponent(ReusedWidgetRoot);
}

void ASliceTutorialModalIsdkActor::BeginPlay()
{
	Super::BeginPlay();


	UWorld* World = GetWorld();
	
		
	SpawnSubsystem = World->GetSubsystem<USliceSpawnSubsystem>();

	

	ResolveWidgetInstance();

	if (WidgetInstance && WidgetInstance->GetClass()->ImplementsInterface(USliceTutorialWidgetInterface::StaticClass()))
	{
		ISliceTutorialWidgetInterface::Execute_SetTutorialData(WidgetInstance, Archetype.Get(), this);
	}

	APlayerController* OwningPC = Cast<APlayerController>(GetOwner());
	if (!OwningPC)
	{
		
		OwningPC = World->GetFirstPlayerController();
	
	}

	if (OwningPC)
	{
		if (ASliceHUD* SliceHUD = OwningPC->GetHUD<ASliceHUD>())
		{
			SliceHUD->RegisterTutorialModal(this);
		}
	}

	ApplyVisualYawFix();
	SetModalVisible(false);

	if (bAutoStartOnBeginPlay && !StartingTutorialKey.IsNone())
	{
		PlayTutorial(StartingTutorialKey, Archetype.Get(), SpawnSubsystem.Get());
	}

}

bool ASliceTutorialModalIsdkActor::PlayTutorial(FName TutorialKey, const USliceTargetArchetype* InArchetype, USliceSpawnSubsystem* InSpawnSubsystem)
{

	if (TutorialKey.IsNone())
	{
		return false;
	}

	if (!TutorialStepsTable)
	{
		UE_LOG(LogTemp, Warning, TEXT("SliceTutorialModalIsdkActor: TutorialStepsTable is null (set it on the actor BP)."));
		return false;
	}

	// ✅ Do NOT clobber cached pointers with nulls.
	if (InArchetype)
	{
		Archetype = InArchetype;
	}
	if (InSpawnSubsystem)
	{
		SpawnSubsystem = InSpawnSubsystem;
	}
	else if (!SpawnSubsystem)
	{
		// attempt resolve if nobody passed one and we don't have one yet
		if (UWorld* World = GetWorld())
		{
			SpawnSubsystem = World->GetSubsystem<USliceSpawnSubsystem>();
		}
	}

	ActiveKey = TutorialKey;
	StepCursor = 0;

	if (!LoadStepsForKey(ActiveKey))
	{
		UE_LOG(LogTemp, Warning, TEXT("SliceTutorialModalIsdkActor: No rows found for key '%s'."), *ActiveKey.ToString());
		return false;
	}

	ResolveWidgetInstance();
	if (!WidgetInstance)
	{
		UE_LOG(LogTemp, Warning, TEXT("SliceTutorialModalIsdkActor: WidgetInstance is null."));
		return false;
	}

	if (WidgetInstance->GetClass()->ImplementsInterface(USliceTutorialWidgetInterface::StaticClass()))
	{
		ISliceTutorialWidgetInterface::Execute_SetTutorialData(WidgetInstance, Archetype.Get(), this);
	}

	PushStepToWidget();
	SetModalVisible(true);

	UE_LOG(LogTemp, Log, TEXT("SliceTutorialModalIsdkActor: Showing tutorial key '%s' (steps=%d)."),
		*ActiveKey.ToString(), Steps.Num());

	return true;
}

void ASliceTutorialModalIsdkActor::Next()
{
	if (Steps.Num() == 0)
	{
		return;
	}

	StepCursor++;

	if (StepCursor >= Steps.Num())
	{
		const FName FinishedKey = ActiveKey;
		OnTutorialFinished.Broadcast(FinishedKey);

		if (SpawnSubsystem)
		{
			SpawnSubsystem->NotifyTutorialFinished(FinishedKey);
		}

		Hide();
		return;
	}

	PushStepToWidget();
}

void ASliceTutorialModalIsdkActor::Hide()
{
	SetModalVisible(false);
	ActiveKey = NAME_None;
	StepCursor = 0;
	Steps.Reset();
}

bool ASliceTutorialModalIsdkActor::LoadStepsForKey(FName Key)
{
	Steps.Reset();

	static const FString Context(TEXT("SliceTutorialModalIsdkActor::LoadStepsForKey"));
	TArray<FSliceTutorialModalStepRow*> Rows;
	TutorialStepsTable->GetAllRows(Context, Rows);

	for (const FSliceTutorialModalStepRow* Row : Rows)
	{
		if (!Row || Row->TutorialKey != Key)
		{
			continue;
		}

		FSliceTutorialModalStepRuntime Step;
		Step.TutorialKey = Row->TutorialKey;
		Step.StepIndex = Row->StepIndex;
		Step.Title = Row->Title;
		Step.Body = Row->Body;
		Step.Icon = Row->Icon.LoadSynchronous();

		Steps.Add(Step);
	}

	Steps.Sort([](const FSliceTutorialModalStepRuntime& A, const FSliceTutorialModalStepRuntime& B)
		{
			return A.StepIndex < B.StepIndex;
		});

	return Steps.Num() > 0;
}

void ASliceTutorialModalIsdkActor::PushStepToWidget()
{
	if (!Steps.IsValidIndex(StepCursor))
	{
		return;
	}

	ResolveWidgetInstance();
	if (!WidgetInstance)
	{
		return;
	}

	if (WidgetInstance->GetClass()->ImplementsInterface(USliceTutorialWidgetInterface::StaticClass()))
	{
		ISliceTutorialWidgetInterface::Execute_SetTutorialStep(WidgetInstance, Steps[StepCursor]);
	}
}

void ASliceTutorialModalIsdkActor::ResolveWidgetInstance()
{
	if (WidgetInstance)
	{
		return;
	}

	if (!ReusedWidgetRoot)
	{
		return;
	}

	if (UWidgetComponent* WC = ReusedWidgetRoot->GetWidget())
	{
		WidgetInstance = Cast<UUserWidget>(WC->GetWidget());
	}
}

void ASliceTutorialModalIsdkActor::ApplyVisualYawFix()
{
	if (!ReusedWidgetRoot)
	{
		return;
	}

	if (UWidgetComponent* WC = ReusedWidgetRoot->GetWidget())
	{
		WC->SetRelativeRotation(FRotator(0.f, VisualYawOffsetDeg, 0.f));
	}
}
void ASliceTutorialModalIsdkActor::SetModalVisible(bool bVisible)
{
	if (!ReusedWidgetRoot)
	{
		return;
	}

	// Visuals
	ReusedWidgetRoot->SetVisibility(bVisible, true);
	ReusedWidgetRoot->SetHiddenInGame(!bVisible);

	// 1) Kill collision/overlaps/ticks on every primitive under the root.
	// This catches WidgetComponent, clipping meshes, proxy planes, etc.
	{
		{
			TArray<USceneComponent*> ChildComponents;
			ReusedWidgetRoot->GetChildrenComponents(true, ChildComponents);

			for (USceneComponent* Child : ChildComponents)
			{
				if (!Child) continue;

				Child->SetComponentTickEnabled(bVisible);

				if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Child))
				{
					Prim->SetCollisionEnabled(bVisible ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
					Prim->SetGenerateOverlapEvents(bVisible);
					Prim->SetNotifyRigidBodyCollision(false);

					if (!bVisible)
					{
						Prim->SetCollisionResponseToAllChannels(ECR_Ignore);
					}
				}
			}
		}

	}

	// 2) Explicitly disable the widget component collision too (belt + suspenders).
	// This finds *any* WidgetComponent attached to this actor (including ones not under ReusedWidgetRoot).
	{
		TArray<UWidgetComponent*> WidgetComps;
		GetComponents<UWidgetComponent>(WidgetComps);

		for (UWidgetComponent* WC : WidgetComps)
		{
			if (!WC) continue;

			WC->SetCollisionEnabled(bVisible ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
			WC->SetGenerateOverlapEvents(bVisible);

			if (!bVisible)
			{
				WC->SetCollisionResponseToAllChannels(ECR_Ignore);
			}
		}
	}

	// 3) ISDK interactables: do NOT rely on "visibility" alone — deactivate them.
	if (UIsdkPokeInteractable* Poke = ReusedWidgetRoot->GetPokeInteractable())
	{
		Poke->SetComponentTickEnabled(bVisible);
		if (bVisible) Poke->Activate(true);
		else Poke->Deactivate();
		Poke->SetVisibility(bVisible);
	}

	if (UIsdkRayInteractable* Ray = ReusedWidgetRoot->GetRayInteractable())
	{
		Ray->SetComponentTickEnabled(bVisible);
		if (bVisible) Ray->Activate(true);
		else Ray->Deactivate();
		Ray->SetVisibility(bVisible);
	}

	// Actor-level
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
	SetActorTickEnabled(bVisible);

	UE_LOG(LogTemp, Log, TEXT("SliceTutorialModalIsdkActor: SetModalVisible(%s)"), bVisible ? TEXT("true") : TEXT("false"));
}