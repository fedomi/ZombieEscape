// Copyright Epic Games, Inc. All Rights Reserved.

#include "Core/HealthComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

UHealthComponent::UHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	CurrentHealth = MaxHealth;
	bIsDead = false;

	if (AActor* Owner = GetOwner())
	{
		Owner->OnTakeAnyDamage.AddDynamic(this, &UHealthComponent::HandleTakeAnyDamage);
	}
}

void UHealthComponent::HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType,
	AController* InstigatedBy, AActor* DamageCauser)
{
	ApplyDamage(Damage, DamageCauser);
}

bool UHealthComponent::IsInvulnerable() const
{
	const UWorld* World = GetWorld();
	return World != nullptr && World->GetTimeSeconds() < InvulnerableUntil;
}

float UHealthComponent::ApplyDamage(float Amount, AActor* DamageCauser)
{
	Amount *= IncomingDamageMultiplier;
	if (Amount <= 0.f || bIsDead || IsInvulnerable())
	{
		return 0.f;
	}

	const float OldHealth = CurrentHealth;
	CurrentHealth = FMath::Clamp(CurrentHealth - Amount, 0.f, MaxHealth);
	const float Delta = CurrentHealth - OldHealth;

	if (InvulnerabilityAfterHit > 0.f)
	{
		InvulnerableUntil = GetWorld()->GetTimeSeconds() + InvulnerabilityAfterHit;
	}

	OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, Delta);

	if (CurrentHealth <= 0.f)
	{
		Die(DamageCauser);
	}

	return -Delta;
}

float UHealthComponent::Heal(float Amount)
{
	if (Amount <= 0.f || bIsDead)
	{
		return 0.f;
	}

	const float OldHealth = CurrentHealth;
	CurrentHealth = FMath::Min(CurrentHealth + Amount, MaxHealth);
	const float Delta = CurrentHealth - OldHealth;

	if (Delta > 0.f)
	{
		OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, Delta);
	}

	return Delta;
}

void UHealthComponent::Kill(AActor* Killer)
{
	if (bIsDead)
	{
		return;
	}

	const float Delta = -CurrentHealth;
	CurrentHealth = 0.f;
	OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, Delta);
	Die(Killer);
}

void UHealthComponent::SetMaxHealth(float NewMaxHealth, bool bScaleCurrent)
{
	NewMaxHealth = FMath::Max(1.f, NewMaxHealth);
	const float OldHealth = CurrentHealth;

	if (bScaleCurrent && MaxHealth > 0.f)
	{
		CurrentHealth *= NewMaxHealth / MaxHealth;
	}
	MaxHealth = NewMaxHealth;
	CurrentHealth = FMath::Min(CurrentHealth, MaxHealth);

	OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, CurrentHealth - OldHealth);
}

void UHealthComponent::Die(AActor* Killer)
{
	bIsDead = true;
	OnDeath.Broadcast(this, Killer);
}
