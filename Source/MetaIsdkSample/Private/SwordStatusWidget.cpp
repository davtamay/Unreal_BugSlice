#include "SwordStatusWidget.h"

#include "HealthComponent.h"
#include "ScoreComponent.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"

static const TCHAR* RoleToStr(ESwordUIRole Role)
{
	switch (Role)
	{
	case ESwordUIRole::Health: return TEXT("Health");
	case ESwordUIRole::Score:  return TEXT("Score");
	case ESwordUIRole::Both:   return TEXT("Both");
	case ESwordUIRole::None:   return TEXT("None");
	default:                   return TEXT("Unknown");
	}
}

bool USwordStatusWidget::RoleWantsHealth(ESwordUIRole Role)
{
	return (Role == ESwordUIRole::Health || Role == ESwordUIRole::Both);
}

bool USwordStatusWidget::RoleWantsScore(ESwordUIRole Role)
{
	return (Role == ESwordUIRole::Score || Role == ESwordUIRole::Both);
}

void USwordStatusWidget::NativeConstruct()
{
	Super::NativeConstruct();
//	ResolveOptionalWidgetBindings();

	// Don't force-hide here during debugging; init will enforce.
	// If you want blank-until-init later, we can re-enable it once init is correct.
}

void USwordStatusWidget::InitializeForOwner(AActor* InOwner, EHandSide InHandSide)
{
	UnbindFromOwner();

	OwnerActor = InOwner;
	CachedHandSide = InHandSide;

//	ResolveOptionalWidgetBindings();

	if (!OwnerActor)
	{
		bInitialized = false;
		CachedRole = ESwordUIRole::None;
		ApplyRoleVisibility();
		return;
	}

	CachedRole = ResolveRoleForHand(InHandSide);
	bInitialized = true;

	if (bDebugLogs)
	{
		UE_LOG(LogTemp, Warning, TEXT("SwordStatusWidget Init: Owner=%s Hand=%s Role=%s HasScoreText=%s HasScoreGroup=%s"),
			*OwnerActor->GetName(),
			(InHandSide == EHandSide::Left ? TEXT("Left") : TEXT("Right")),
			RoleToStr(CachedRole),
			(ScoreText ? TEXT("Y") : TEXT("N")),
			(ScoreGroup ? TEXT("Y") : TEXT("N")));
	}

	BP_SetHandSide(InHandSide);
	BP_SetRole(CachedRole);

	BindToOwnerForRole(CachedRole);

	// Enforce AFTER BP.
	ApplyRoleVisibility();

	PushInitialValuesForRole(CachedRole);
}

ESwordUIRole USwordStatusWidget::ResolveRoleForHand(EHandSide InHandSide) const
{
	if (!bUseHandRoleMapping)
	{
		return DefaultRole;
	}

	if (InHandSide == EHandSide::Left)
	{
		return LeftHandRole;
	}
	if (InHandSide == EHandSide::Right)
	{
		return RightHandRole;
	}

	return DefaultRole;
}
//
//void USwordStatusWidget::ResolveOptionalWidgetBindings()
//{
//	if (!Health)
//	{
//		Health = Cast<UProgressBar>(GetWidgetFromName(TEXT("Health")));
//	}
//	if (!ScoreGroup)
//	{
//		ScoreGroup = Cast<UWidget>(GetWidgetFromName(TEXT("ScoreGroup")));
//	}
//	if (!ScoreText)
//	{
//		ScoreText = Cast<UTextBlock>(GetWidgetFromName(TEXT("ScoreText")));
//	}
//}

void USwordStatusWidget::ApplyRoleVisibility()
{
	const bool bShowHealth = bInitialized && RoleWantsHealth(CachedRole);
	const bool bShowScore = bInitialized && RoleWantsScore(CachedRole);

	if (Health)
	{
		Health->SetVisibility(bShowHealth ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	if (ScoreGroup)
	{
		ScoreGroup->SetVisibility(bShowScore ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	else if (ScoreText)
	{
		ScoreText->SetVisibility(bShowScore ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}

	// If score is not supposed to show, clear the text so designer defaults don't linger.
	if (!bShowScore && ScoreText)
	{
		ScoreText->SetText(FText::GetEmpty());
	}
}

void USwordStatusWidget::BindToOwnerForRole(ESwordUIRole RoleToBind)
{
	HealthComp = nullptr;
	ScoreComp = nullptr;

	if (!OwnerActor)
	{
		return;
	}

	if (RoleWantsHealth(RoleToBind))
	{
		HealthComp = OwnerActor->FindComponentByClass<UHealthComponent>();
		if (HealthComp)
		{
			HealthComp->OnHealthChanged.AddDynamic(this, &USwordStatusWidget::OnOwnerHealthChanged);
		}
	}

	if (RoleWantsScore(RoleToBind))
	{
		ScoreComp = OwnerActor->FindComponentByClass<UScoreComponent>();
		if (ScoreComp)
		{
			ScoreComp->OnScoreChanged.AddDynamic(this, &USwordStatusWidget::OnOwnerScoreChanged);
		}
	}
}

void USwordStatusWidget::UnbindFromOwner()
{
	if (HealthComp)
	{
		HealthComp->OnHealthChanged.RemoveDynamic(this, &USwordStatusWidget::OnOwnerHealthChanged);
	}
	if (ScoreComp)
	{
		ScoreComp->OnScoreChanged.RemoveDynamic(this, &USwordStatusWidget::OnOwnerScoreChanged);
	}

	HealthComp = nullptr;
	ScoreComp = nullptr;
	OwnerActor = nullptr;
}

void USwordStatusWidget::PushInitialValuesForRole(ESwordUIRole RoleToPush)
{
	if (RoleWantsHealth(RoleToPush) && HealthComp)
	{
		BP_SetHealth01(HealthComp->GetHealth01());
	}

	if (RoleWantsScore(RoleToPush) && ScoreComp)
	{
		BP_SetScore(ScoreComp->Score);
	}
}

void USwordStatusWidget::OnOwnerHealthChanged(UHealthComponent* InHealthComp, float NewHealth, float Delta, AActor* Instigator)
{
	if (!bInitialized || !HealthComp || !RoleWantsHealth(CachedRole))
	{
		return;
	}

	BP_SetHealth01(HealthComp->GetHealth01());
}

void USwordStatusWidget::OnOwnerScoreChanged(int32 NewScore, int32 Delta)
{
	if (!bInitialized || !RoleWantsScore(CachedRole))
	{
		return;
	}

	BP_SetScore(NewScore);
}

void USwordStatusWidget::BP_SetHealth01_Implementation(float Health01)
{
	if (!bInitialized || !RoleWantsHealth(CachedRole))
	{
		return;
	}

	if (Health)
	{
		Health->SetPercent(FMath::Clamp(Health01, 0.f, 1.f));
	}
}

void USwordStatusWidget::BP_SetScore_Implementation(int32 NewScore)
{
	if (!bInitialized || !RoleWantsScore(CachedRole))
	{
		return;
	}

	if (ScoreText)
	{
		ScoreText->SetText(FText::AsNumber(NewScore));
	}
}

void USwordStatusWidget::NativeDestruct()
{
	UnbindFromOwner();
	Super::NativeDestruct();
}
