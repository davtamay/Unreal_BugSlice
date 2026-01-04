#include "HealthComponent.h"
#include "GameFramework/Actor.h"

UHealthComponent::UHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	// Ensure sane values
	MaxHealth = FMath::Max(1.f, MaxHealth);
	CurrentHealth = FMath::Clamp(CurrentHealth, 0.f, MaxHealth);
}

void UHealthComponent::InitializeHealth(float InMaxHealth, bool bResetToFull)
{
	MaxHealth = FMath::Max(1.f, InMaxHealth);
	if (bResetToFull)
	{
		const float Old = CurrentHealth;
		CurrentHealth = MaxHealth;
		BroadcastChange(Old, nullptr);
			
		SetIgnoreDamage(false);
	}
	else
	{
		CurrentHealth = FMath::Clamp(CurrentHealth, 0.f, MaxHealth);
	}
}

bool UHealthComponent::ApplyHealthDelta(float Delta, AActor* InstigatorActor)
{
	if (!GetOwner())
	{
		return false;
	}

	if (bIgnoreDamage)
	{
		return false;
	}


	UE_LOG(LogTemp, Log, TEXT("Applying health delta: %f"), Delta);
	UE_LOG(LogTemp, Log, TEXT("health delta: %f"), CurrentHealth);

	const float Old = CurrentHealth;
	CurrentHealth = FMath::Clamp(CurrentHealth + Delta, 0.f, MaxHealth);

	if (!FMath::IsNearlyEqual(Old, CurrentHealth))
	{
		BroadcastChange(Old, InstigatorActor);

		if (bCanDie && CurrentHealth <= 0.f)
		{
			SetIgnoreDamage(true);

			OnDied.Broadcast(GetOwner());
		}
		return true;
	}

	return false;
}

void UHealthComponent::BroadcastChange(float OldHealth, AActor* InstigatorActor)
{
	const float Delta = CurrentHealth - OldHealth;
	OnHealthChanged.Broadcast(this, CurrentHealth, Delta, InstigatorActor);
}
